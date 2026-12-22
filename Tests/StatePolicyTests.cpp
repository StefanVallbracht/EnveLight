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
        expect (! ConnectionPolicy::canOpenInterface (0), "no device cannot be opened");
        expect (ConnectionPolicy::canOpenInterface (1), "a single device can be opened");
        expect (! ConnectionPolicy::canOpenInterface (2), "several devices are not opened");
        expect (! ConnectionPolicy::canOpenInterface (-1), "negative counts are rejected");

        expect (ConnectionPolicy::shouldAutoConnect (true, 1),
                "armed auto-reconnect connects a single device");
        expect (! ConnectionPolicy::shouldAutoConnect (false, 1),
                "manual disconnect stays disconnected");
        expect (! ConnectionPolicy::shouldAutoConnect (true, 0),
                "auto-reconnect waits without a device");
        expect (! ConnectionPolicy::shouldAutoConnect (true, 2),
                "auto-reconnect ignores ambiguous device counts");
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
