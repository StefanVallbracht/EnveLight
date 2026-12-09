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
        info.outlineColour = "B40A5B";
        info.notes = "Hangs on bar 2";
        return info;
    }

    PatchData::GroupInfo makeGroup()
    {
        PatchData::GroupInfo info;
        info.name = "Front";
        info.x = 240;
        info.y = 120;
        info.backgroundColour = "013243";
        info.collapsed = true;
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
        expect (patch.getNumGroups() == 0, "no groups by default");
    }

    void testSetAndClear()
    {
        PatchData patch;
        patch.setChannel (7, makeInfo());

        expect (patch.getChannel (7).label == "Front left", "label was stored");
        expect (patch.getChannel (7).fixture == "PAR 64", "fixture was stored");
        expect (patch.getChannel (7).group == "Front", "group was stored");
        expect (patch.getChannel (7).colour == "446CB3", "title colour was stored");
        expect (patch.getChannel (7).outlineColour == "B40A5B",
                "outline colour was stored");
        expect (patch.getChannel (7).notes == "Hangs on bar 2", "notes were stored");

        // A group is created implicitly by the channel's Group field.
        expect (patch.getNumGroups() == 1, "setting a channel creates its group");
        expect (patch.getGroupNames().contains ("Front"), "the group is named Front");

        patch.clearChannel (7);
        expect (patch.getChannel (7).isEmpty(), "clearChannel empties the channel");

        auto soloed = makeInfo();
        soloed.solo = true;
        patch.setChannel (1, soloed);
        expect (! patch.getChannel (1).isEmpty(), "solo state keeps a channel alive");

        patch.setChannel (2, makeInfo());
        patch.clearAll();

        expect (patch.getChannel (1).isEmpty(), "clearAll empties channel 1");
        expect (patch.getChannel (2).isEmpty(), "clearAll empties channel 2");
        expect (patch.getNumGroups() == 0, "clearAll removes the groups");
    }

    void testGroupManagement()
    {
        PatchData patch;

        auto* front = patch.createGroup (" Front ");
        expect (front != nullptr, "createGroup returns a group");
        expect (patch.getNumGroups() == 1, "createGroup adds one group");
        expect (patch.getGroupNames()[0] == "Front", "group names are trimmed");

        auto group = makeGroup();
        group.y = 200;
        patch.touchGroup (group);

        const auto* stored = patch.findGroup ("Front");
        expect (stored != nullptr, "touchGroup finds the existing group");
        expect (stored->y == 200, "touchGroup updates the position");
        expect (stored->collapsed, "touchGroup updates the collapse state");

        patch.setChannel (3, makeInfo());
        patch.setChannel (4, makeInfo());
        patch.setChannel (5, makeInfo());

        expect (patch.renameGroup ("Front", "Stage"), "groups can be renamed");
        expect (patch.getChannel (3).group == "Stage", "rename updates channel 3");
        expect (patch.getChannel (5).group == "Stage", "rename updates channel 5");
        expect (patch.findGroup ("Front") == nullptr, "the old group name is gone");
        expect (patch.findGroup ("Stage") != nullptr, "the new group exists");
        expect (patch.getGroupNames().size() == 1, "rename keeps one group");
    }

    void testValueTreeRoundTrip()
    {
        PatchData original;
        original.setChannel (12, makeInfo());
        original.touchGroup (makeGroup());

        auto soloed = makeInfo();
        soloed.solo = true;
        soloed.mute = true;
        original.setChannel (13, soloed);

        const auto tree = original.toValueTree();
        expect (tree.getType().toString() == "Patch", "tree root is Patch");
        expect (tree.getNumChildren() == 3, "channels and groups are written");

        PatchData restored;
        restored.fromValueTree (tree);

        expect (restored.getChannel (12).label == "Front left",
                "ValueTree keeps the label");
        expect (restored.getChannel (12).outlineColour == "B40A5B",
                "ValueTree keeps the outline colour");
        expect (restored.getChannel (12).notes == "Hangs on bar 2",
                "ValueTree keeps the notes");
        expect (restored.getChannel (13).solo, "ValueTree keeps solo");
        expect (restored.getChannel (13).mute, "ValueTree keeps mute");

        const auto* group = restored.findGroup ("Front");
        expect (group != nullptr, "ValueTree keeps the group");
        expect (group->x == 240 && group->y == 120, "ValueTree keeps the position");
        expect (group->backgroundColour == "013243",
                "ValueTree keeps the background colour");
        expect (group->collapsed, "ValueTree keeps the collapse state");

        restored.fromValueTree (juce::ValueTree());
        expect (restored.getChannel (12).isEmpty(),
                "an invalid tree clears the patch");
        expect (restored.getNumGroups() == 0, "an invalid tree clears the groups");
    }

    void testJsonRoundTrip()
    {
        PatchData original;
        original.setChannel (1, makeInfo());
        original.setChannel (PatchData::numChannels, makeInfo());
        original.touchGroup (makeGroup());

        auto soloed = makeInfo();
        soloed.solo = true;
        soloed.mute = true;
        original.setChannel (2, soloed);

        const auto json = original.toJson();
        expect (json.contains ("envelight-patch"), "JSON contains the format marker");
        expect (! json.contains ("garage-lights-patch"),
                "JSON no longer writes the legacy format marker");
        expect (json.contains ("\"version\": 2"), "JSON is version 2");
        expect (json.contains ("outlineColour"), "JSON contains the outline colour");
        expect (json.contains ("\"groups\""), "JSON contains the groups");
        expect (! json.contains ("\"solo\""), "JSON never exports solo");
        expect (! json.contains ("\"mute\""), "JSON never exports mute");

        PatchData restored;
        expect (restored.fromJson (json), "valid JSON is accepted");

        expect (restored.getChannel (1).label == "Front left",
                "JSON keeps the first channel");
        expect (restored.getChannel (1).outlineColour == "B40A5B",
                "JSON keeps the outline colour");
        expect (restored.getChannel (PatchData::numChannels).fixture == "PAR 64",
                "JSON keeps the last channel");
        expect (! restored.getChannel (1).solo, "JSON import leaves solo alone");

        const auto* group = restored.findGroup ("Front");
        expect (group != nullptr, "JSON keeps the group");
        expect (group->backgroundColour == "013243",
                "JSON keeps the group colour");
        expect (group->collapsed, "JSON keeps the collapse state");

        PatchData untouched;
        untouched.setChannel (3, makeInfo());

        expect (! untouched.fromJson ("{}"), "JSON without a format marker is rejected");
        expect (! untouched.fromJson ("not json"), "malformed JSON is rejected");
        expect (! untouched.fromJson ("{\"format\":\"garage-lights-patch\"}"),
                "legacy JSON without channels is rejected");

        expect (untouched.getChannel (3).label == "Front left",
                "a rejected import leaves the patch unchanged");

        const auto legacyJson = juce::String (R"({
            "format": "garage-lights-patch",
            "version": 2,
            "channels": [ { "channel": 4, "label": "Legacy" } ]
        })");
        PatchData legacy;
        expect (legacy.fromJson (legacyJson),
                "legacy garage-lights-patch files remain importable");
        expect (legacy.getChannel (4).label == "Legacy",
                "legacy JSON is imported into the new patch");
    }

    void testVersionOneImport()
    {
        const auto json = juce::String (R"({
            "format": "garage-lights-patch",
            "version": 1,
            "channels": [
                { "channel": 2, "label": "Old", "colour": "446CB3", "group": "Legacy" }
            ]
        })");

        PatchData patch;
        expect (patch.fromJson (json), "version 1 JSON is accepted");
        expect (patch.getChannel (2).label == "Old", "version 1 label is imported");
        expect (patch.getChannel (2).colour == "446CB3",
                "version 1 title colour is imported");
        expect (patch.getChannel (2).outlineColour.isEmpty(),
                "version 1 has no outline colour");
        expect (patch.findGroup ("Legacy") != nullptr,
                "version 1 group is recreated from the channel");
    }

    void testJsonFiltering()
    {
        const auto json = juce::String (R"({
            "format": "garage-lights-patch",
            "version": 2,
            "channels": [
                { "channel": 2, "label": "Valid" },
                { "channel": 0, "label": "Too small" },
                { "channel": 513, "label": "Too large" },
                "not an object"
            ],
            "groups": [
                { "name": "Keep", "x": 10, "y": 20 },
                { "name": "", "x": 0, "y": 0 },
                { "name": "Keep", "x": 99, "y": 99 }
            ]
        })");

        PatchData patch;
        expect (patch.fromJson (json), "JSON with mixed entries is accepted");
        expect (patch.getChannel (2).label == "Valid", "valid entry is imported");
        expect (patch.getChannel (1).isEmpty(), "out-of-range entries are ignored");
        expect (patch.getNumGroups() == 1, "empty/duplicate groups are ignored");
        expect (patch.getGroupNames()[0] == "Keep", "the valid group is imported");
    }

    void testGroupLimit()
    {
        PatchData patch;

        for (int channel = 1; channel <= PatchData::maxGroups + 8; ++channel)
        {
            auto info = makeInfo();
            info.group = "Group " + juce::String (channel);
            patch.setChannel (channel, info);
        }

        expect (patch.getNumGroups() == PatchData::maxGroups,
                "groups are capped at maxGroups");
    }

    void testColourPalette()
    {
        const auto names = PatchData::getColourNames();
        const auto hexes = PatchData::getColourHexes();

        expect (names.size() == hexes.size(), "colour names and hexes have equal size");
        expect (hexes[0].isEmpty(), "the first colour is none");
        expect (hexes.size() == 10, "palette size is stable");

        expect (PatchData::normaliseColourHex ("#a1b2c3") == "A1B2C3",
                "six-digit hex is normalised");
        expect (PatchData::normaliseColourHex ("a1b2c3d4") == "A1B2C3D4",
                "eight-digit hex keeps its alpha");
        expect (PatchData::normaliseColourHex ("12345").isEmpty(),
                "short hex is rejected");
        expect (PatchData::normaliseColourHex ("zzzzzz").isEmpty(),
                "non-hex characters are rejected");
        expect (PatchData::isValidColourHex ("#008B8B"), "hash prefix is accepted");
    }
}

int main()
{
    testDefaults();
    testSetAndClear();
    testGroupManagement();
    testValueTreeRoundTrip();
    testJsonRoundTrip();
    testVersionOneImport();
    testJsonFiltering();
    testGroupLimit();
    testColourPalette();

    if (failures != 0)
    {
        std::cerr << failures << " test(s) failed\n";
        return 1;
    }

    std::cout << "All PatchData tests passed\n";
    return 0;
}
