#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "pro_driver.h"
#include "ConnectionPolicy.h"
#include "DmxMix.h"

#include <array>
#include <atomic>
#include <cstring>
#include <vector>

// Enttec DMX USB Pro support via the FTDI D2XX driver.
class UsbDmxPro : public juce::Timer
{
public:
    static constexpr int dmxChannels = 512;
    static constexpr int dmxDataLength = dmxChannels + 1; // includes the start code

    using ChannelParams = std::array<std::atomic<float>*, dmxChannels>;

    UsbDmxPro (const ChannelParams& params, const DmxMixControls& controls,
               std::atomic<bool>& blackoutFlag)
        : channelParams (params), mixControls (controls), blackout (blackoutFlag)
    {
        myDmx.fill (0);
        blackoutDmx.fill (0);
        // Arm auto-connect from startup: connect immediately if a compatible
        // interface is already present, otherwise keep polling once a second.
        connect();
    }

    ~UsbDmxPro() override
    {
        autoReconnect = false;
        stopTimer();

        if (deviceHandle != nullptr)
        {
            purgeBuffers();
            closePort();
        }

        connected.store (false);
    }

    // Explicit connect request (also used for the startup attempt).
    void connect()
    {
        autoReconnect = true;
        failedWrites = 0;
        refreshDevices();

        if (connected.load())
            return;

        const auto decision = ConnectionPolicy::decideConnection (
            devices, selectedDeviceKey, autoReconnect, true, forceSelectionPrompt);

        applyDecision (decision);
    }

    // Manual disconnect: stay offline until Connect is clicked again. The next
    // Connect asks for an interface again when several FTDI devices are found.
    void disconnect()
    {
        autoReconnect = false;
        forceSelectionPrompt = true;
        connectionLost.store (false);
        selectionNeeded.store (false);
        failedWrites = 0;

        if (deviceHandle != nullptr)
        {
            purgeBuffers();
            closePort();
        }

        connected.store (false);
        refreshDevices();

        // Keep polling the device list so the UI can show when a compatible
        // interface is plugged in or removed, without auto-reconnecting.
        startTimer (1000);
    }

    // Called by the selection popup. Returns whether the device opened.
    bool selectDevice (const juce::String& deviceKey)
    {
        refreshDevices();

        const auto index = ConnectionPolicy::findDeviceIndex (devices, deviceKey);

        if (index < 0)
        {
            selectionNeeded.store (true);
            return false;
        }

        forceSelectionPrompt = false;
        autoReconnect = true;
        failedWrites = 0;
        selectionNeeded.store (false);

        if (openDevice (index))
        {
            connected.store (true);
            connectionLost.store (false);
            failedWrites = 0;
            startTimerHz (40);
            return true;
        }

        // A wrong (non-DMX) interface was picked: keep the failure visible in
        // the console instead of reopening the popup in a loop. The next
        // Connect click offers the selection again.
        if (devices.size() > 1)
        {
            autoReconnect = false;
            forceSelectionPrompt = true;
        }

        startTimer (1000);
        return false;
    }

    // Dismissed the selection popup without choosing an interface.
    void cancelSelection()
    {
        selectionNeeded.store (false);
        autoReconnect = false;
        forceSelectionPrompt = true;
        startTimer (1000);
    }

    // Restores the remembered interface from the loaded plugin state.
    void restoreSelection (const juce::String& deviceKey)
    {
        forceSelectionPrompt = false;
        selectionNeeded.store (false);

        if (connected.load() && deviceKey.isNotEmpty() && selectedDeviceKey != deviceKey)
        {
            refreshDevices();

            const auto index = ConnectionPolicy::findDeviceIndex (devices, deviceKey);

            if (index >= 0 && openDevice (index))
            {
                startTimerHz (40);
                return;
            }

            // The remembered interface is not available: release the current
            // one and wait for (or ask for) the saved interface.
            purgeBuffers();
            closePort();
            connected.store (false);
            connectionLost.store (false);
            failedWrites = 0;
        }

        selectedDeviceKey = deviceKey;

        if (! connected.load())
            connect();
    }

    bool isConnected() const noexcept { return connected.load(); }
    bool hasConnectionLost() const noexcept { return connectionLost.load(); }
    bool isAutoReconnectArmed() const noexcept { return autoReconnect; }
    int getDeviceCount() const noexcept { return static_cast<int> (devices.size()); }

    const std::vector<ConnectionPolicy::DeviceInfo>& getDevices() const noexcept
    {
        return devices;
    }

    // True while several interfaces are present and the editor should show
    // the selection popup.
    bool isSelectionNeeded() const noexcept { return selectionNeeded.load(); }

    juce::String getSelectedDeviceKey() const { return selectedDeviceKey; }

    juce::String getConnectionInfoString() const
    {
        return "Connected. - Firmware: "
             + juce::String (static_cast<int> (versionMSB)) + "."
             + juce::String (static_cast<int> (versionLSB))
             + "\nLatency: " + juce::String (static_cast<int> (latencyTimer)) + " ms"
             + " - Refresh Rate: " + juce::String (refreshRate) + " Hz";
    }

private:
    static constexpr int lostConnectionThreshold = 4;

    void timerCallback() override
    {
        if (! connected.load())
        {
            refreshDevices();

            const auto decision = ConnectionPolicy::decideConnection (
                devices, selectedDeviceKey, autoReconnect, false, forceSelectionPrompt);

            applyDecision (decision);
            return;
        }

        // Poll the APVTS atomics and the patch-derived solo/mute atomics so
        // automation changes are picked up without a listener. During blackout
        // the fixed zero frame is sent, so the mix can be skipped.
        if (! blackout.load())
            mixDmxChannels (channelParams, mixControls, myDmx);

        if (sendDmx())
        {
            failedWrites = 0;
            return;
        }

        // A handful of failed frames means the cable is gone; a single glitch
        // should not drop the connection.
        if (++failedWrites >= lostConnectionThreshold)
            handleConnectionLost();
    }

    void applyDecision (const ConnectionPolicy::DeviceDecision& decision)
    {
        switch (decision.action)
        {
            case ConnectionPolicy::DeviceAction::Idle:
                selectionNeeded.store (false);
                return;

            case ConnectionPolicy::DeviceAction::Wait:
                // Without any interface there is nothing to choose. Otherwise
                // leave selectionNeeded untouched so an open popup stays open
                // while the list is polled, and automatic polling does not pop
                // up unasked.
                if (devices.empty())
                    selectionNeeded.store (false);

                return;

            case ConnectionPolicy::DeviceAction::AskUser:
                selectionNeeded.store (true);
                startTimer (1000);
                return;

            case ConnectionPolicy::DeviceAction::Connect:
                selectionNeeded.store (false);

                if (openDevice (decision.deviceIndex))
                {
                    connected.store (true);
                    connectionLost.store (false);
                    failedWrites = 0;
                    startTimerHz (40);
                }
                else if (devices.size() > 1)
                {
                    // Do not spin on a saved interface that fails the
                    // handshake; ask again on the next explicit Connect.
                    autoReconnect = false;
                    forceSelectionPrompt = true;
                    startTimer (1000);
                }
                return;
        }
    }

    void handleConnectionLost()
    {
        failedWrites = 0;
        connected.store (false);
        connectionLost.store (true);
        blackout.store (false);
        selectionNeeded.store (false);

        if (deviceHandle != nullptr)
        {
            purgeBuffers();
            closePort();
        }

        refreshDevices();

        // Keep polling so a replugged interface reconnects by itself.
        startTimer (1000);
    }

    bool openDevice (int deviceIndex)
    {
        if (deviceIndex < 0 || deviceIndex >= static_cast<int> (devices.size()))
            return false;

        const auto& info = devices[static_cast<size_t> (deviceIndex)];

        if (! openAndHandshake (info))
            return false;

        selectedDeviceKey = info.getKey();
        forceSelectionPrompt = false;
        selectionNeeded.store (false);
        return true;
    }

    bool isSerialUnique (const juce::String& serial) const
    {
        int matches = 0;

        for (const auto& device : devices)
            if (device.serialNumber == serial)
                ++matches;

        return matches == 1;
    }

    bool openAndHandshake (const ConnectionPolicy::DeviceInfo& info)
    {
        if (connected.load())
            return true;

        closePort();

        bool opened = false;

        if (info.serialNumber.isNotEmpty() && isSerialUnique (info.serialNumber))
        {
            char serial[64] {};
            info.serialNumber.copyToUTF8 (serial, static_cast<int> (sizeof (serial)));

            if (FT_OpenEx (serial, FT_OPEN_BY_SERIAL_NUMBER, &deviceHandle) == FT_OK
                && deviceHandle != nullptr)
            {
                opened = true;
            }
            else
            {
                deviceHandle = nullptr;
            }
        }

        if (! opened)
        {
            // Fall back to the enumeration index for interfaces without a
            // unique serial number (some clones ship empty/identical serials).
            if (FT_Open (static_cast<DWORD> (info.index), &deviceHandle) != FT_OK
                || deviceHandle == nullptr)
            {
                deviceHandle = nullptr;
                return false;
            }
        }

        FT_GetLatencyTimer (deviceHandle, reinterpret_cast<PUCHAR> (&latencyTimer));
        FT_SetTimeouts (deviceHandle, 120, 100);
        FT_Purge (deviceHandle, FT_PURGE_RX);

        constexpr int size = 0;
        int response = sendData (GET_WIDGET_PARAMS,
                                 reinterpret_cast<const juce::uint8*> (&size), 2);

        if (response == NO_RESPONSE)
        {
            FT_Purge (deviceHandle, FT_PURGE_TX);
            response = sendData (GET_WIDGET_PARAMS,
                                 reinterpret_cast<const juce::uint8*> (&size), 2);
        }

        if (response == NO_RESPONSE)
        {
            closePort();
            return false;
        }

        response = receiveData (GET_WIDGET_PARAMS_REPLY,
                                reinterpret_cast<juce::uint8*> (&widgetParams),
                                sizeof (widgetParams));

        if (response == NO_RESPONSE)
        {
            response = receiveData (GET_WIDGET_PARAMS_REPLY,
                                    reinterpret_cast<juce::uint8*> (&widgetParams),
                                    sizeof (widgetParams));
        }

        if (response == NO_RESPONSE)
        {
            closePort();
            return false;
        }

        versionMSB = widgetParams.FirmwareMSB;
        versionLSB = widgetParams.FirmwareLSB;
        breakTime = static_cast<int> (widgetParams.BreakTime * 10.67) + 100;
        mabTime = static_cast<int> (widgetParams.MaBTime * 10.67);
        refreshRate = widgetParams.RefreshRate;

        return true;
    }

    bool sendDmx()
    {
        const auto* data = blackout.load() ? blackoutDmx.data() : myDmx.data();
        return sendData (SET_DMX_TX_MODE, data, dmxDataLength) != NO_RESPONSE;
    }

    int sendData (int label, const juce::uint8* data, int length)
    {
        constexpr auto maxPayload = static_cast<int> (txPacket.size())
                                    - DMX_HEADER_LENGTH - 1;

        if (deviceHandle == nullptr || length < 0 || length > maxPayload)
            return NO_RESPONSE;

        txPacket[0] = DMX_START_CODE;
        txPacket[1] = static_cast<juce::uint8> (label);
        txPacket[2] = static_cast<juce::uint8> (length & OFFSET);
        txPacket[3] = static_cast<juce::uint8> (length >> BYTE_LENGTH);

        if (length > 0)
            std::memcpy (txPacket.data() + DMX_HEADER_LENGTH, data,
                         static_cast<size_t> (length));

        txPacket[static_cast<size_t> (DMX_HEADER_LENGTH + length)] = DMX_END_CODE;

        // Send header, payload and end code in one USB transfer so the frame
        // cannot be split and only one transfer per DMX frame is needed.
        const auto total = static_cast<DWORD> (DMX_HEADER_LENGTH + length + 1);
        DWORD written = 0;
        const auto result = FT_Write (deviceHandle, txPacket.data(), total, &written);

        if (result != FT_OK || written != total)
            return NO_RESPONSE;

        return TRUE;
    }

    int receiveData (int label, juce::uint8* data, size_t expectedLength)
    {
        if (deviceHandle == nullptr || expectedLength > 600)
            return NO_RESPONSE;

        juce::uint8 byte = 0;
        DWORD read = 0;
        juce::uint8 buffer[600] {};

        while (byte != label)
        {
            while (byte != DMX_START_CODE)
            {
                if (FT_Read (deviceHandle, &byte, ONE_BYTE, &read) != FT_OK || read == 0)
                    return NO_RESPONSE;
            }

            if (FT_Read (deviceHandle, &byte, ONE_BYTE, &read) != FT_OK || read == 0)
                return NO_RESPONSE;
        }

        if (FT_Read (deviceHandle, &byte, ONE_BYTE, &read) != FT_OK || read == 0)
            return NO_RESPONSE;

        size_t length = byte;

        if (FT_Read (deviceHandle, &byte, ONE_BYTE, &read) != FT_OK || read == 0)
            return NO_RESPONSE;

        length += static_cast<size_t> (byte) << BYTE_LENGTH;

        if (length > DMX_PACKET_SIZE || length > sizeof (buffer))
            return NO_RESPONSE;

        if (FT_Read (deviceHandle, buffer, static_cast<DWORD> (length), &read) != FT_OK
            || read != static_cast<DWORD> (length))
        {
            return NO_RESPONSE;
        }

        if (FT_Read (deviceHandle, &byte, ONE_BYTE, &read) != FT_OK || read == 0)
            return NO_RESPONSE;

        if (byte != DMX_END_CODE)
            return NO_RESPONSE;

        std::memcpy (data, buffer, expectedLength);
        return TRUE;
    }

    void refreshDevices()
    {
        devices.clear();

        DWORD count = 0;

        // Build the device-info list before querying details. Some drivers do
        // not populate detail records for the older number-only list call.
        if (FT_CreateDeviceInfoList (&count) != FT_OK)
        {
            if (FT_ListDevices (reinterpret_cast<PVOID> (&count), nullptr,
                                FT_LIST_NUMBER_ONLY) != FT_OK)
                return;
        }

        for (DWORD i = 0; i < count; ++i)
        {
            DWORD flags = 0;
            DWORD type = 0;
            DWORD id = 0;
            DWORD locationId = 0;
            char serialNumber[64] {};
            char description[128] {};
            FT_HANDLE infoHandle = nullptr;

            ConnectionPolicy::DeviceInfo info;
            info.index = static_cast<int> (i);
            info.description = "FTDI device " + juce::String (static_cast<int> (i) + 1);

            if (FT_GetDeviceInfoDetail (i, &flags, &type, &id, &locationId,
                                        serialNumber, description, &infoHandle) == FT_OK)
            {
                const auto detailDescription = juce::String::fromUTF8 (description).trim();
                const auto detailSerial = juce::String::fromUTF8 (serialNumber).trim();

                if (detailDescription.isNotEmpty())
                    info.description = detailDescription;

                info.serialNumber = detailSerial;
                info.location = juce::String::formatted ("%lu",
                                                         static_cast<unsigned long> (locationId));
            }

            // Keep the index even when details are unavailable so the device can
            // still be opened by index (the old single-device path did this).
            devices.push_back (std::move (info));
        }
    }

    void purgeBuffers()
    {
        if (deviceHandle == nullptr)
            return;

        FT_Purge (deviceHandle, FT_PURGE_TX);
        FT_Purge (deviceHandle, FT_PURGE_RX);
    }

    void closePort()
    {
        if (deviceHandle != nullptr)
        {
            FT_Close (deviceHandle);
            deviceHandle = nullptr;
        }
    }

    const ChannelParams& channelParams;
    DmxMixControls mixControls;
    std::atomic<bool>& blackout;

    FT_HANDLE deviceHandle = nullptr;
    std::atomic<bool> connected { false };
    std::atomic<bool> connectionLost { false };
    std::atomic<bool> selectionNeeded { false };
    bool autoReconnect = false;
    bool forceSelectionPrompt = false;
    int failedWrites = 0;

    std::vector<ConnectionPolicy::DeviceInfo> devices;
    juce::String selectedDeviceKey;

    uint8_t latencyTimer = 0;
    uint8_t versionMSB = 0;
    uint8_t versionLSB = 0;
    int breakTime = 0;
    int mabTime = 0;
    int refreshRate = 0;

    DMXUSBPROParamsType widgetParams {};
    std::array<juce::uint8, dmxDataLength> myDmx {};
    std::array<juce::uint8, dmxDataLength> blackoutDmx {};
    std::array<juce::uint8, DMX_HEADER_LENGTH + dmxDataLength + 1> txPacket {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (UsbDmxPro)
};
