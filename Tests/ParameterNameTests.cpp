#include "../ParameterNames.h"

#include <atomic>
#include <iostream>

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

    void testParameterNames()
    {
        PatchData patch;
        patch.createGroup ("Front");
        auto channel = patch.getChannel (1);
        channel.label = "Spot Left";
        channel.group = "Front";
        patch.setChannel (1, channel);

        std::atomic<unsigned int> generation { 0 };
        ChannelLevelParameter level (1, patch, generation);
        GroupToggleParameter solo (1, true, patch, generation);
        GroupToggleParameter mute (1, false, patch, generation);

        expect (level.getName (128) == "Front: Spot Left",
                "channel names include their group prefix");
        expect (solo.getName (128) == "Front: Solo",
                "group solo names follow the group list");
        expect (mute.getName (128) == "Front: Mute",
                "group mute names follow the group list");

        expect (level.getLabel().isEmpty() && solo.getLabel().isEmpty()
                    && mute.getLabel().isEmpty(),
                "the default dummy unit is empty");

        generation.fetch_add (1);
        expect (level.getLabel() == " " && solo.getLabel() == " "
                    && mute.getLabel() == " ",
                "an odd refresh generation toggles the invisible dummy unit");

        expect (level.getLabel() != "" && solo.getLabel() != "",
                "the toggled unit differs from the cached clean unit so the host re-reads titles");

        generation.fetch_add (1);
        expect (level.getLabel().isEmpty() && solo.getLabel().isEmpty()
                    && mute.getLabel().isEmpty(),
                "an even refresh generation restores the clean empty unit");
    }
}

int main()
{
    testParameterNames();

    if (failures != 0)
    {
        std::cerr << failures << " test(s) failed\n";
        return 1;
    }

    std::cout << "All parameter name tests passed\n";
    return 0;
}
