#include "../ConnectionPolicy.h"
#include "../GroupSlotMap.h"

#include <initializer_list>
#include <iostream>
#include <vector>

namespace
{
    int failures = 0;

    void expect (bool condition, const juce::String& message)
    {
        if (! condition)
        {
            ++failures;
            std::cerr << "FAIL: " << message << '\n';
        }
    }

    std::vector<juce::String> names (std::initializer_list<const char*> list)
    {
        std::vector<juce::String> result;

        for (const auto* name : list)
            result.push_back (juce::String (name));

        return result;
    }

    void testConnectionPolicy()
    {
        using namespace ConnectionPolicy;

        const std::vector<DeviceInfo> none;
        const std::vector<DeviceInfo> single = {
            { 0, "DMX USB Pro", "EN123456", "1" }
        };
        const std::vector<DeviceInfo> multiple = {
            { 0, "DMX USB Pro", "EN123456", "1" },
            { 1, "USB Serial Converter", "FT987654", "2" },
            { 2, "DMXKing ultraDMX Micro", "DK555555", "3" }
        };

        const auto noSerial = DeviceInfo { 4, "USB Serial Converter", "", "7" };
        expect (noSerial.getKey() == "location:USB Serial Converter:7",
                "devices without a serial fall back to description and location");
        expect (noSerial.getDisplayName().contains ("no serial"),
                "devices without a serial are labelled in the popup");
        expect (multiple[2].getKey() == "serial:DK555555",
                "devices with a serial are keyed by serial number");

        expect (findDeviceIndex (multiple, "serial:DK555555") == 2,
                "a remembered serial finds the matching device");
        expect (findDeviceIndex (multiple, "serial:GONE") == -1,
                "a missing serial does not match another device");
        expect (findDeviceIndex (multiple, "") == -1,
                "an empty key never matches");

        const auto idle = decideConnection (multiple, "serial:EN123456", false, false, false);
        expect (idle.action == DeviceAction::Idle,
                "manual disconnect stays idle until Connect is clicked");

        const auto noDevices = decideConnection (none, "", true, false, false);
        expect (noDevices.action == DeviceAction::Wait,
                "auto-connect waits when no device is present");

        const auto singleAuto = decideConnection (single, "", true, false, false);
        expect (singleAuto.action == DeviceAction::Connect && singleAuto.deviceIndex == 0,
                "a single device connects automatically without a popup");

        const auto singlePrompt = decideConnection (single, "", true, true, true);
        expect (singlePrompt.action == DeviceAction::Connect && singlePrompt.deviceIndex == 0,
                "a single device connects directly even after a manual disconnect");

        const auto multipleUnknown = decideConnection (multiple, "", true, false, false);
        expect (multipleUnknown.action == DeviceAction::AskUser
                    && multipleUnknown.deviceCount == 3,
                "several devices without a remembered choice ask the user");

        const auto remembered = decideConnection (multiple, "serial:DK555555",
                                                  true, false, false);
        expect (remembered.action == DeviceAction::Connect && remembered.deviceIndex == 2,
                "the remembered device connects automatically");

        const auto rememberedUser = decideConnection (multiple, "serial:DK555555",
                                                      true, true, false);
        expect (rememberedUser.action == DeviceAction::Connect
                    && rememberedUser.deviceIndex == 2,
                "an explicit Connect reuses the remembered device");

        const auto afterManualDisconnect = decideConnection (multiple, "serial:DK555555",
                                                             true, true, true);
        expect (afterManualDisconnect.action == DeviceAction::AskUser,
                "after a manual disconnect Connect asks again with several devices");

        const auto missingAuto = decideConnection (multiple, "serial:GONE",
                                                   true, false, false);
        expect (missingAuto.action == DeviceAction::Wait,
                "automatic polling waits for the remembered device without popping up");

        const auto missingUser = decideConnection (multiple, "serial:GONE",
                                                   true, true, false);
        expect (missingUser.action == DeviceAction::AskUser,
                "Connect lets the user pick another device when the remembered one is missing");
    }

    void testGroupSlotMap()
    {
        using GroupSlotMap::mapPreviousSlots;

        const auto unchanged = mapPreviousSlots (names ({ "A", "B", "C" }),
                                                 names ({ "A", "B", "C" }));
        expect (unchanged[0] == 0 && unchanged[1] == 1 && unchanged[2] == 2
                    && unchanged[3] == -1,
                "unchanged groups keep their slots");

        const auto removedMiddle = mapPreviousSlots (names ({ "A", "B", "C" }),
                                                     names ({ "A", "C" }));
        expect (removedMiddle[0] == 0 && removedMiddle[1] == 2 && removedMiddle[2] == -1,
                "groups after a removed group move up and keep their state");

        const auto removedFirst = mapPreviousSlots (names ({ "A", "B", "C" }),
                                                    names ({ "B", "C" }));
        expect (removedFirst[0] == 1 && removedFirst[1] == 2 && removedFirst[2] == -1,
                "removing the first group shifts the rest");

        const auto removedSeveral = mapPreviousSlots (names ({ "A", "B", "C", "D" }),
                                                      names ({ "A", "D" }));
        expect (removedSeveral[0] == 0 && removedSeveral[1] == 3 && removedSeveral[2] == -1,
                "several removed groups drop their state");
        expect (removedSeveral[4] == -1 && removedSeveral[31] == -1,
                "freed slots start with state off");

        const auto inserted = mapPreviousSlots (names ({ "A", "C" }),
                                                names ({ "A", "New", "C" }));
        expect (inserted[0] == 0 && inserted[1] == -1 && inserted[2] == 1,
                "a new group starts off and later groups keep their state");

        const auto reordered = mapPreviousSlots (names ({ "A", "B", "C" }),
                                                 names ({ "C", "A", "B" }));
        expect (reordered[0] == 2 && reordered[1] == 0 && reordered[2] == 1,
                "dragged groups keep their own state");

        const auto renamed = mapPreviousSlots (names ({ "A", "B" }),
                                               names ({ "A2", "B" }));
        expect (renamed[0] == 0 && renamed[1] == 1,
                "a renamed group keeps its state");

        const auto cleared = mapPreviousSlots (names ({ "A", "B" }),
                                               {});
        expect (cleared[0] == -1, "clearing all groups drops every state");

        const auto fresh = mapPreviousSlots ({}, names ({ "A" }));
        expect (fresh[0] == -1, "a group created from scratch starts off");
    }
}

int main()
{
    testConnectionPolicy();
    testGroupSlotMap();

    if (failures != 0)
    {
        std::cerr << failures << " test(s) failed\n";
        return 1;
    }

    std::cout << "All state policy tests passed\n";
    return 0;
}
