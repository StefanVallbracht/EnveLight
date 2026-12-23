#pragma once

#include <juce_core/juce_core.h>

#include <vector>

// Connection decisions for the FTDI DMX interface, kept separate from the
// hardware driver so the rules can be unit-tested.
namespace ConnectionPolicy
{
    struct DeviceInfo
    {
        int index = 0;
        juce::String description;
        juce::String serialNumber;
        juce::String location;

        // Stable identity used to remember the user's interface across
        // sessions. The FTDI serial number is preferred because the device
        // index can change when interfaces are plugged in or removed.
        juce::String getKey() const
        {
            if (serialNumber.isNotEmpty())
                return "serial:" + serialNumber;

            return "location:" + description + ":" + location;
        }

        juce::String getDisplayName() const
        {
            if (serialNumber.isNotEmpty())
                return description + "  (" + serialNumber + ")";

            return description + "  (no serial, USB " + location + ")";
        }
    };

    enum class DeviceAction
    {
        Idle,     // manual disconnect: do nothing until Connect is clicked
        Wait,     // armed, but the wanted interface is not available yet
        Connect,  // open deviceIndex
        AskUser   // several interfaces, let the user choose one
    };

    struct DeviceDecision
    {
        DeviceAction action = DeviceAction::Idle;
        int deviceIndex = -1;
        int deviceCount = 0;
    };

    inline int findDeviceIndex (const std::vector<DeviceInfo>& devices,
                                const juce::String& key)
    {
        if (key.isEmpty())
            return -1;

        for (size_t i = 0; i < devices.size(); ++i)
            if (devices[i].getKey() == key)
                return static_cast<int> (i);

        return -1;
    }

    // Decides what to do with the current device list.
    // - A single interface always connects automatically.
    // - With several interfaces a saved selection connects automatically.
    // - A missing saved selection waits during automatic polling, while an
    //   explicit Connect click (or a manual disconnect before it) asks the
    //   user to choose an interface.
    inline DeviceDecision decideConnection (const std::vector<DeviceInfo>& devices,
                                            const juce::String& selectedKey,
                                            bool autoReconnect,
                                            bool userRequested,
                                            bool forcePrompt)
    {
        DeviceDecision decision;
        decision.deviceCount = static_cast<int> (devices.size());

        if (! autoReconnect && ! userRequested)
            return decision;

        if (devices.empty())
        {
            decision.action = DeviceAction::Wait;
            return decision;
        }

        if (devices.size() == 1)
        {
            decision.action = DeviceAction::Connect;
            decision.deviceIndex = 0;
            return decision;
        }

        if (! forcePrompt && selectedKey.isNotEmpty())
        {
            const auto index = findDeviceIndex (devices, selectedKey);

            if (index >= 0)
            {
                decision.action = DeviceAction::Connect;
                decision.deviceIndex = index;
                return decision;
            }

            // The remembered interface is temporarily gone: keep waiting for
            // it instead of popping up unasked or picking another device.
            if (! userRequested)
            {
                decision.action = DeviceAction::Wait;
                return decision;
            }
        }

        decision.action = DeviceAction::AskUser;
        return decision;
    }
}
