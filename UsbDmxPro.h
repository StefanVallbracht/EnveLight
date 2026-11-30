#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "pro_driver.h"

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

    UsbDmxPro (const ChannelParams& params, const std::atomic<bool>& blackoutFlag)
        : channelParams (params), blackout (blackoutFlag)
    {
        myDmx.fill (0);
        blackoutDmx.fill (0);
        refreshDeviceCount();
    }

    ~UsbDmxPro() override
    {
        stopTimer();
        disconnect();
    }

    void connect()
    {
        if (connected.load())
            return;

        const auto status = FT_Open (0, &deviceHandle);

        if (status != FT_OK)
        {
            deviceHandle = nullptr;
            connected.store (false);
            return;
        }

        connected.store (true);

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
            connected.store (false);
            return;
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
            connected.store (false);
            return;
        }

        versionMSB = widgetParams.FirmwareMSB;
        versionLSB = widgetParams.FirmwareLSB;
        breakTime = static_cast<int> (widgetParams.BreakTime * 10.67) + 100;
        mabTime = static_cast<int> (widgetParams.MaBTime * 10.67);
        refreshRate = widgetParams.RefreshRate;

        startTimerHz (40);
    }

    void disconnect()
    {
        stopTimer();

        if (deviceHandle != nullptr)
        {
            purgeBuffers();
            closePort();
        }

        connected.store (false);
        refreshDeviceCount();
    }

    bool isConnected() const noexcept { return connected.load(); }
    int getDeviceCount() const noexcept { return numDevices; }

    juce::String getConnectionInfoString() const
    {
        return "Connection Successful!!! Firmware Version: "
             + juce::String (static_cast<int> (versionMSB)) + "."
             + juce::String (static_cast<int> (versionLSB))
             + "\nConnection Latency: " + juce::String (static_cast<int> (latencyTimer))
             + "\nRefresh Rate: " + juce::String (refreshRate);
    }

private:
    void timerCallback() override
    {
        if (! connected.load())
            return;

        // Poll the APVTS atomics so automation changes are picked up without a listener.
        for (int channel = 1; channel <= dmxChannels; ++channel)
        {
            const auto* raw = channelParams[static_cast<size_t> (channel - 1)];

            if (raw != nullptr)
                myDmx[static_cast<size_t> (channel)] =
                    static_cast<juce::uint8> (juce::jlimit (0.0f, 255.0f, raw->load()));
        }

        sendDmx();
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
    const std::atomic<bool>& blackout;

    FT_HANDLE deviceHandle = nullptr;
    std::atomic<bool> connected { false };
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
