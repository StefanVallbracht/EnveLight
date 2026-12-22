#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "pro_driver.h"
#include "DmxMix.h"

#include <array>
#include <atomic>
#include <cstring>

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

    void connect()
    {
        autoReconnect = true;
        failedWrites = 0;
        refreshDeviceCount();

        if (connected.load())
            return;

        if (openAndHandshake())
        {
            connected.store (true);
            connectionLost.store (false);
            startTimerHz (40);
        }
        else
        {
            // No device (or the handshake failed): keep polling once a second
            // so the interface is picked up when it becomes available.
            startTimer (1000);
        }
    }

    void disconnect()
    {
        autoReconnect = false;
        connectionLost.store (false);
        failedWrites = 0;

        if (deviceHandle != nullptr)
        {
            purgeBuffers();
            closePort();
        }

        connected.store (false);
        refreshDeviceCount();

        // Keep polling the device list so the UI can show when a compatible
        // interface is plugged in or removed, without auto-reconnecting.
        startTimer (1000);
    }

    bool isConnected() const noexcept { return connected.load(); }
    bool hasConnectionLost() const noexcept { return connectionLost.load(); }
    bool isAutoReconnectArmed() const noexcept { return autoReconnect; }
    int getDeviceCount() const noexcept { return numDevices; }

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
            refreshDeviceCount();

            // Only reconnect automatically after an unexpected loss or an
            // explicit connect request; a manual disconnect stays disconnected.
            if (autoReconnect && numDevices == 1 && openAndHandshake())
            {
                connected.store (true);
                connectionLost.store (false);
                failedWrites = 0;
                startTimerHz (40);
            }

            return;
        }

        // Poll the APVTS atomics and the patch-derived solo/mute atomics so
        // automation changes are picked up without a listener.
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

    void handleConnectionLost()
    {
        failedWrites = 0;
        connected.store (false);
        connectionLost.store (true);
        blackout.store (false);

        if (deviceHandle != nullptr)
        {
            purgeBuffers();
            closePort();
        }

        refreshDeviceCount();

        // Keep polling so a replugged interface reconnects by itself.
        startTimer (1000);
    }

    bool openAndHandshake()
    {
        if (connected.load())
            return true;

        closePort();

        if (FT_Open (0, &deviceHandle) != FT_OK)
        {
            deviceHandle = nullptr;
            return false;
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
        if (deviceHandle == nullptr)
            return NO_RESPONSE;

        const juce::uint8 header[DMX_HEADER_LENGTH] = {
            DMX_START_CODE,
            static_cast<juce::uint8> (label),
            static_cast<juce::uint8> (length & OFFSET),
            static_cast<juce::uint8> (length >> BYTE_LENGTH)
        };
        const juce::uint8 endCode = DMX_END_CODE;
        DWORD written = 0;
        FT_STATUS result = FT_OK;

        result = FT_Write (deviceHandle, const_cast<juce::uint8*> (header),
                           DMX_HEADER_LENGTH, &written);

        if (result != FT_OK || written != DMX_HEADER_LENGTH)
            return NO_RESPONSE;

        result = FT_Write (deviceHandle, const_cast<juce::uint8*> (data),
                           static_cast<DWORD> (length), &written);

        if (result != FT_OK || written != static_cast<DWORD> (length))
            return NO_RESPONSE;

        result = FT_Write (deviceHandle, const_cast<juce::uint8*> (&endCode),
                           ONE_BYTE, &written);

        if (result != FT_OK || written != ONE_BYTE)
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

    void refreshDeviceCount()
    {
        DWORD count = 0;
        numDevices = (FT_ListDevices (reinterpret_cast<PVOID> (&count), nullptr,
                                      FT_LIST_NUMBER_ONLY) == FT_OK)
                   ? static_cast<int> (count)
                   : NO_RESPONSE;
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
    bool autoReconnect = false;
    int failedWrites = 0;
    int numDevices = 0;

    uint8_t latencyTimer = 0;
    uint8_t versionMSB = 0;
    uint8_t versionLSB = 0;
    int breakTime = 0;
    int mabTime = 0;
    int refreshRate = 0;

    DMXUSBPROParamsType widgetParams {};
    std::array<juce::uint8, dmxDataLength> myDmx {};
    std::array<juce::uint8, dmxDataLength> blackoutDmx {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (UsbDmxPro)
};
