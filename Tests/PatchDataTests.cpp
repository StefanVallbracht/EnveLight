#include "../PatchData.h"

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

    PatchData::ChannelInfo makeInfo()
    {
        PatchData::ChannelInfo info;
        info.label = "Front left";
        info.fixture = "PAR 64";
        info.group = "Front";
        info.colour = "446CB3";
        info.notes = "Hangs on bar 2";
        return info;
    }

    void testDefaults()
    {
        const PatchData patch;

        expect (patch.getChannel (1).isEmpty(), "channel 1 starts empty");
        expect (patch.getChannel (PatchData::numChannels).isEmpty(),
                "last channel starts empty");
        expect (patch.getChannel (0).isEmpty(), "channel 0 is out of range");
        expect (patch.getChannel (PatchData::numChannels + 1).isEmpty(),
                "channel 513 is out of range");
    }

    void testSetAndClear()
    {
        PatchData patch;
        patch.setChannel (7, makeInfo());

        expect (patch.getChannel (7).label == "Front left", "label was stored");
        expect (patch.getChannel (7).fixture == "PAR 64", "fixture was stored");
        expect (patch.getChannel (7).group == "Front", "group was stored");
        expect (patch.getChannel (7).colour == "446CB3", "colour was stored");
        expect (patch.getChannel (7).notes == "Hangs on bar 2", "notes were stored");

        patch.clearChannel (7);
        expect (patch.getChannel (7).isEmpty(), "clearChannel empties the channel");

        patch.setChannel (1, makeInfo());
        patch.setChannel (7, makeInfo());
        patch.clearAll();

        expect (patch.getChannel (1).isEmpty(), "clearAll empties channel 1");
        expect (patch.getChannel (7).isEmpty(), "clearAll empties channel 7");
    }

    void testValueTreeRoundTrip()
    {
        PatchData original;
        original.setChannel (12, makeInfo());

        const auto tree = original.toValueTree();
        expect (tree.getType().toString() == "Patch", "tree root is Patch");
        expect (tree.getNumChildren() == 1, "only customised channels are written");

        PatchData restored;
        restored.fromValueTree (tree);

        expect (restored.getChannel (12).label == "Front left",
                "ValueTree keeps the label");
        expect (restored.getChannel (12).notes == "Hangs on bar 2",
                "ValueTree keeps the notes");

        restored.fromValueTree (juce::ValueTree());
        expect (restored.getChannel (12).isEmpty(),
                "an invalid tree clears the patch");
    }

    void testJsonRoundTrip()
    {
        PatchData original;
        original.setChannel (1, makeInfo());
        original.setChannel (PatchData::numChannels, makeInfo());

        const auto json = original.toJson();
        expect (json.contains ("garage-lights-patch"), "JSON contains the format marker");

        PatchData restored;
        expect (restored.fromJson (json), "valid JSON is accepted");

        expect (restored.getChannel (1).label == "Front left",
                "JSON keeps the first channel");
        expect (restored.getChannel (PatchData::numChannels).fixture == "PAR 64",
                "JSON keeps the last channel");

        PatchData untouched;
        untouched.setChannel (3, makeInfo());

        expect (! untouched.fromJson ("{}"), "JSON without a format marker is rejected");
        expect (! untouched.fromJson ("not json"), "malformed JSON is rejected");
        expect (! untouched.fromJson ("{\"format\":\"garage-lights-patch\"}"),
                "JSON without channels is rejected");
        expect (untouched.getChannel (3).label == "Front left",
                "a rejected import leaves the patch unchanged");
    }

    void testJsonFiltering()
    {
        const auto json = juce::String (R"({
            "format": "garage-lights-patch",
            "version": 1,
            "channels": [
                { "channel": 2, "label": "Valid" },
                { "channel": 0, "label": "Too small" },
                { "channel": 513, "label": "Too large" },
                "not an object"
            ]
        })");

        PatchData patch;
        expect (patch.fromJson (json), "JSON with mixed entries is accepted");
        expect (patch.getChannel (2).label == "Valid", "valid entry is imported");
        expect (patch.getChannel (1).isEmpty(), "out-of-range entries are ignored");
    }

    void testColourPalette()
    {
        const auto names = PatchData::getColourNames();
        const auto hexes = PatchData::getColourHexes();

        expect (names.size() == hexes.size(), "colour names and hexes have equal size");
        expect (hexes[0].isEmpty(), "the first colour is none");
        expect (hexes.size() == 10, "palette size is stable");
    }
}

int main()
{
    testDefaults();
    testSetAndClear();
    testValueTreeRoundTrip();
    testJsonRoundTrip();
    testJsonFiltering();
    testColourPalette();

    if (failures != 0)
    {
        std::cerr << failures << " test(s) failed\n";
        return 1;
    }

    std::cout << "All PatchData tests passed\n";
    return 0;
}
