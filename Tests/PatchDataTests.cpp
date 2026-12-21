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
        info.colour = "FF0000";
        info.notes = "Hangs on bar 2";
        return info;
    }

    PatchData::GroupInfo makeGroup()
    {
        PatchData::GroupInfo info;
        info.name = "Front";
        info.backgroundColour = "351010";
        info.liveBackground = false;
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
        expect (patch.getChannel (7).colour == "FF0000", "colour was stored");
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

        auto excluded = makeInfo();
        excluded.ignoreForLiveBackground = true;
        patch.setChannel (2, excluded);
        expect (! patch.getChannel (2).isEmpty(), "an exclusion-only patch stays alive");

        patch.clearAll();

        expect (patch.getChannel (1).isEmpty(), "clearAll empties channel 1");
        expect (patch.getChannel (2).isEmpty(), "clearAll empties channel 2");
        expect (! patch.getChannel (2).ignoreForLiveBackground,
                "clearAll resets the background exclusion");
        expect (patch.getNumGroups() == 0, "clearAll removes the groups");
    }

    void testGroupManagement()
    {
        PatchData patch;

        auto* front = patch.createGroup (" Front ");
        expect (front != nullptr, "createGroup returns a group");
        expect (patch.getNumGroups() == 1, "createGroup adds one group");
        expect (patch.getGroupNames()[0] == "Front", "group names are trimmed");
        expect (front->order == 0, "the first group gets order 0");

        auto group = makeGroup();
        group.liveBackground = true;
        patch.touchGroup (group);

        const auto* stored = patch.findGroup ("Front");
        expect (stored != nullptr, "touchGroup finds the existing group");
        expect (stored->liveBackground, "touchGroup updates the live mode");
        expect (stored->order == 0, "touchGroup keeps the order");

        patch.setChannel (3, makeInfo());
        patch.setChannel (4, makeInfo());
        patch.setChannel (5, makeInfo());

        expect (patch.renameGroup ("Front", "Stage"), "groups can be renamed");
        expect (patch.getChannel (3).group == "Stage", "rename updates channel 3");
        expect (patch.getChannel (5).group == "Stage", "rename updates channel 5");
        expect (patch.findGroup ("Front") == nullptr, "the old group name is gone");
        expect (patch.findGroup ("Stage") != nullptr, "the new group exists");
        expect (patch.getGroupNames().size() == 1, "rename keeps one group");

        expect (! patch.renameGroup ("Stage", "  "), "empty new names are rejected");
        expect (patch.findGroup ("Stage") != nullptr, "the group survives a rejected rename");

        PatchData removable;
        removable.setChannel (1, makeInfo());
        removable.setChannel (2, makeInfo());
        removable.setChannel (3, makeInfo());
        PatchData::ChannelInfo back = makeInfo();
        back.group = "Back";
        removable.setChannel (4, back);
        removable.setChannel (5, back);

        expect (removable.getGroupIndex ("Front") == 0, "Front is the first group");
        expect (removable.getGroupIndex ("Back") == 1, "Back is the second group");
        expect (removable.removeGroup ("Front") == 0, "removeGroup returns the old index");
        expect (removable.findGroup ("Front") == nullptr, "the removed group is gone");
        expect (removable.getGroupIndex ("Back") == 0, "later groups move up one slot");
        expect (removable.getChannel (1).group.isEmpty(), "channel 1 was ungrouped");
        expect (removable.getChannel (2).group.isEmpty(), "channel 2 was ungrouped");
        expect (removable.getChannel (3).group.isEmpty(), "channel 3 was ungrouped");
        expect (removable.getChannel (4).group == "Back", "other groups keep their channels");
        expect (removable.removeGroup ("Missing") == -1, "removing a missing group fails");
    }

    void testMasterDimmer()
    {
        PatchData patch;

        auto first = makeInfo();
        first.master = true;
        patch.setChannel (1, first);

        auto otherGroup = makeInfo();
        otherGroup.group = "Back";
        otherGroup.master = true;
        patch.setChannel (3, otherGroup);

        // The patch editor enforces one master per group when applying a
        // channel; the data model stores whatever group/channel combination it
        // is given so imports stay lossless.
        expect (patch.getChannel (1).master, "the first channel is a master");
        expect (patch.getChannel (3).master, "another group can have its own master");

        auto masterOnly = PatchData::ChannelInfo();
        masterOnly.master = true;
        patch.setChannel (4, masterOnly);
        expect (patch.getChannel (4).hasMetadata(), "master counts as patch metadata");
        expect (! patch.getChannel (4).isEmpty(), "a master-only channel is not empty");

        auto soloedMaster = makeInfo();
        soloedMaster.master = true;
        soloedMaster.solo = true;
        patch.setChannel (6, soloedMaster);
        expect (! patch.getChannel (6).solo,
                "setting a master clears its channel solo");

        PatchData restored;
        restored.fromValueTree (patch.toValueTree());
        expect (restored.getChannel (1).master, "ValueTree keeps the master flag");
        expect (restored.getChannel (3).master, "ValueTree keeps the second group's master");

        PatchData imported;
        expect (imported.fromJson (patch.toJson()), "master JSON is accepted");
        expect (imported.getChannel (1).master, "JSON keeps the master flag");
        expect (imported.getChannel (3).master, "JSON keeps the second group's master");
    }

    void testLiveBackgroundExclusion()
    {
        PatchData patch;

        auto effect = makeInfo();
        effect.ignoreForLiveBackground = true;
        patch.setChannel (5, effect);

        expect (patch.getChannel (5).hasMetadata(),
                "the exclusion counts as patch metadata");
        expect (! patch.getChannel (5).isEmpty(), "an excluded channel is not empty");

        PatchData restored;
        restored.fromValueTree (patch.toValueTree());
        expect (restored.getChannel (5).ignoreForLiveBackground,
                "ValueTree keeps the background exclusion");

        PatchData imported;
        expect (imported.fromJson (patch.toJson()), "exclusion JSON is accepted");
        expect (imported.getChannel (5).ignoreForLiveBackground,
                "JSON keeps the background exclusion");

        PatchData legacy;
        expect (legacy.fromJson (R"({
            "format": "envelight-patch",
            "version": 2,
            "channels": [ { "channel": 8, "label": "Legacy" } ]
        })"), "legacy JSON without the exclusion is accepted");
        expect (! legacy.getChannel (8).ignoreForLiveBackground,
                "old patches default to no exclusion");
    }

    void testGroupOrder()
    {
        PatchData patch;

        for (int index = 0; index < 4; ++index)
        {
            patch.createGroup ("G" + juce::String (index));
            auto info = makeInfo();
            info.group = "G" + juce::String (index);
            patch.setChannel (index + 1, info);
        }

        expect (patch.getGroupNames().joinIntoString (",") == "G0,G1,G2,G3",
                "groups start in creation order");

        expect (patch.moveGroup ("G3", 0), "a group can move to the front");
        expect (patch.getGroupNames().joinIntoString (",") == "G3,G0,G1,G2",
                "the other groups move back");

        expect (patch.getGroupIndex ("G1") == 2, "getGroupIndex follows the order");
        expect (! patch.moveGroup ("G1", 2), "moving onto the same slot is a no-op");

        expect (patch.moveGroup ("G0", 99), "out-of-range targets are clamped");
        expect (patch.getGroupNames().joinIntoString (",") == "G3,G1,G2,G0",
                "the group is appended at the end");

        for (int index = 0; index < patch.getNumGroups(); ++index)
            expect (patch.getGroups()[static_cast<size_t> (index)].order == index,
                    "orders stay sequential");
    }

    void testPruneEmptyGroups()
    {
        PatchData patch;
        patch.setChannel (1, makeInfo());

        expect (patch.getNumGroups() == 1, "a grouped channel creates its group");

        patch.clearChannel (1);
        expect (patch.getNumGroups() == 1, "clearing the channel keeps the group");

        patch.pruneEmptyGroups();
        expect (patch.getNumGroups() == 0, "prune removes the empty group");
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
        expect (! tree.getChild (2).hasProperty ("x"), "positions are no longer stored");
        expect (! tree.getChild (2).hasProperty ("collapsed"),
                "collapse state is no longer stored");

        PatchData restored;
        restored.fromValueTree (tree);

        expect (restored.getChannel (12).label == "Front left",
                "ValueTree keeps the label");
        expect (restored.getChannel (12).notes == "Hangs on bar 2",
                "ValueTree keeps the notes");
        expect (restored.getChannel (13).solo, "ValueTree keeps solo");
        expect (restored.getChannel (13).mute, "ValueTree keeps mute");

        const auto* group = restored.findGroup ("Front");
        expect (group != nullptr, "ValueTree keeps the group");
        expect (group->backgroundColour == "351010",
                "ValueTree keeps the background colour");
        expect (! group->liveBackground, "ValueTree keeps the live mode");
        expect (group->order == 0, "ValueTree keeps the order");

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
        expect (! json.contains ("outlineColour"), "JSON no longer stores an outline colour");
        expect (json.contains ("\"liveBackground\""), "JSON contains the live mode");
        expect (json.contains ("\"order\""), "JSON contains the group order");
        expect (json.contains ("\"groups\""), "JSON contains the groups");
        expect (! json.contains ("\"solo\""), "JSON never exports solo");
        expect (! json.contains ("\"mute\""), "JSON never exports mute");

        PatchData restored;
        expect (restored.fromJson (json), "valid JSON is accepted");

        expect (restored.getChannel (1).label == "Front left",
                "JSON keeps the first channel");
        expect (restored.getChannel (PatchData::numChannels).fixture == "PAR 64",
                "JSON keeps the last channel");
        expect (! restored.getChannel (1).solo, "JSON import leaves solo alone");

        const auto* group = restored.findGroup ("Front");
        expect (group != nullptr, "JSON keeps the group");
        expect (group->backgroundColour == "351010", "JSON keeps the group colour");
        expect (! group->liveBackground, "JSON keeps the live mode");

        PatchData untouched;
        untouched.setChannel (3, makeInfo());

        expect (! untouched.fromJson ("{}"), "JSON without a format marker is rejected");
        expect (! untouched.fromJson ("not json"), "malformed JSON is rejected");

        expect (! untouched.fromJson (R"({
            "format": "garage-lights-patch",
            "version": 2,
            "channels": [ { "channel": 4, "label": "Legacy" } ]
        })"), "the legacy format marker is rejected");

        expect (untouched.getChannel (3).label == "Front left",
                "a rejected import leaves the patch unchanged");
    }

    void testJsonFiltering()
    {
        const auto json = juce::String (R"({
            "format": "envelight-patch",
            "version": 2,
            "channels": [
                { "channel": 2, "label": "Valid", "group": "Keep" },
                { "channel": 0, "label": "Too small" },
                { "channel": 513, "label": "Too large" },
                "not an object"
            ],
            "groups": [
                { "name": "Keep", "order": 0 },
                { "name": "", "order": 1 },
                { "name": "Keep", "order": 2 },
                { "name": "Empty", "order": 3 }
            ]
        })");

        PatchData patch;
        expect (patch.fromJson (json), "JSON with mixed entries is accepted");
        expect (patch.getChannel (2).label == "Valid", "valid entry is imported");
        expect (patch.getChannel (1).isEmpty(), "out-of-range entries are ignored");
        expect (patch.getNumGroups() == 1, "empty, duplicate and unused groups are dropped");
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

    void testFixtureNames()
    {
        PatchData patch;

        auto first = makeInfo();
        first.fixture = "PAR 64";
        patch.setChannel (1, first);

        auto second = makeInfo();
        second.fixture = "par 64";
        patch.setChannel (2, second);

        auto third = makeInfo();
        third.fixture = "Moving Head";
        patch.setChannel (3, third);

        auto fourth = makeInfo();
        fourth.fixture.clear();
        patch.setChannel (4, fourth);

        const auto names = patch.getFixtureNames();
        expect (names.size() == 2, "fixture names are unique");
        expect (names[0] == "Moving Head", "fixture names are sorted alphabetically");
        expect (names[1] == "PAR 64", "fixture names keep their first spelling");
    }

    void testFindAdjacentChannel()
    {
        PatchData patch;

        // Without the "only patched" rule every step visits the next channel.
        expect (patch.findAdjacentChannel (1, 1, false) == 2,
                "forward step from channel 1");
        expect (patch.findAdjacentChannel (5, -1, false) == 4,
                "backward step from channel 5");
        expect (patch.findAdjacentChannel (1, -1, false) == -1,
                "no channel before the first");
        expect (patch.findAdjacentChannel (PatchData::numChannels, 1, false) == -1,
                "no channel after the last");
        expect (patch.findAdjacentChannel (10, 0, false) == -1,
                "no direction means no move");

        auto first = makeInfo();
        first.label = "Key light";
        patch.setChannel (10, first);

        auto second = makeInfo();
        second.label = "Back light";
        patch.setChannel (20, second);

        // A channel that only has group metadata counts as patched too, so a
        // group patched without labels still stays reachable from the dialog.
        PatchData::ChannelInfo grouped;
        grouped.group = "Front";
        patch.setChannel (30, grouped);

        // Skipping unpatched channels lands on the next patched one.
        expect (patch.findAdjacentChannel (5, 1, true) == 10,
                "skips empty channels forward");
        expect (patch.findAdjacentChannel (10, 1, true) == 20,
                "finds the next patched channel");
        expect (patch.findAdjacentChannel (20, 1, true) == 30,
                "a channel with only a group is patched");
        expect (patch.findAdjacentChannel (15, -1, true) == 10,
                "skips empty channels backward");
        expect (patch.findAdjacentChannel (30, 1, true) == -1,
                "no patched channel after the group-only channel");
        expect (patch.findAdjacentChannel (10, -1, true) == -1,
                "no patched channel before the first");
    }

    void testChannelListParsing()
    {
        const auto parse = [] (const juce::String& text)
        {
            return PatchData::parseChannelList (text);
        };

        expect (parse ("12") == std::vector<int> { 12 }, "single channel");
        expect (parse ("12-15") == std::vector<int> { 12, 13, 14, 15 },
                "ranges include both ends");
        expect (parse (" 12, 14 , 20-22 ") == std::vector<int> { 12, 14, 20, 21, 22 },
                "mixed lists and ranges are accepted");
        expect (parse ("12 - 14") == std::vector<int> { 12, 13, 14 },
                "spaces around the dash are accepted");
        expect (parse ("12,12,11") == std::vector<int> { 11, 12 },
                "duplicates are removed and the list is sorted");
        expect (parse ("12,,14") == std::vector<int> { 12, 14 },
                "empty entries are ignored");
        expect (parse ("0").empty(), "channel 0 is rejected");
        expect (parse ("513").empty(), "channel 513 is rejected");
        expect (parse ("15-12").empty(), "reversed ranges are rejected");
        expect (parse ("12-x").empty(), "non-numeric ranges are rejected");
        expect (parse ("").empty(), "empty text is rejected");
        expect (parse ("1-512").size() == PatchData::numChannels,
                "the full range is accepted");
    }

    void testColourPalette()
    {
        const auto names = PatchData::getColourNames();
        const auto hexes = PatchData::getColourHexes();

        expect (names.size() == hexes.size(), "colour names and hexes have equal size");
        expect (hexes[0].isEmpty(), "the first colour is none");
        expect (hexes.size() == 15, "palette size is None plus 14 colours");
        expect (names[1] == "Red" && hexes[1] == "FF0000", "red comes first");
        expect (names[2] == "Green" && hexes[2] == "00FF00", "green comes second");
        expect (names[3] == "Blue" && hexes[3] == "0000FF", "blue comes third");
        expect (names[4] == "White" && hexes[4] == "FFFFFF", "white comes fourth");
        expect (names[5] == "Grey" && hexes[5] == "808080", "grey comes fifth");
        expect (names[6] == "Light Grey" && hexes[6] == "C0C0C0",
                "light grey follows grey");
        expect (names[7] == "Azure", "remaining colours start alphabetically");
        expect (names[names.size() - 1] == "Yellow", "remaining colours end with yellow");
        expect (! hexes.contains ("000000"), "black is not part of the palette");
        expect (hexes.contains ("FFFF00"), "yellow is part of the palette");
        expect (hexes.contains ("FFFFFF"), "white is part of the palette");
        expect (hexes.contains ("808080"), "grey is part of the palette");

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
    testMasterDimmer();
    testLiveBackgroundExclusion();
    testGroupOrder();
    testPruneEmptyGroups();
    testValueTreeRoundTrip();
    testJsonRoundTrip();
    testJsonFiltering();
    testGroupLimit();
    testFixtureNames();
    testFindAdjacentChannel();
    testChannelListParsing();
    testColourPalette();

    if (failures != 0)
    {
        std::cerr << failures << " test(s) failed\n";
        return 1;
    }

    std::cout << "All PatchData tests passed\n";
    return 0;
}
