#pragma once

#include <juce_core/juce_core.h>
#include <juce_data_structures/juce_data_structures.h>

#include <array>
#include <vector>

// Non-automation metadata for the 512 DMX channels. The values themselves live
// in the APVTS parameters; this class only stores labels, grouping and colours.
class PatchData
{
public:
    static constexpr int numChannels = 512;
    static constexpr int maxGroups = 32;

    struct ChannelInfo
    {
        juce::String label;
        juce::String fixture;
        juce::String group;
        juce::String colour; // "" or RRGGBB; drives the title and bar
        juce::String notes;

        // Marks the single brightness master for the channel's group. It dims the
        // live background but does not take part in the colour mix.
        bool master = false;

        // Effect channels (e.g. strobe or gobo) can be left out of the live
        // background calculation entirely. DMX output is not affected.
        bool ignoreForLiveBackground = false;

        // Performance state. Stored in the plugin state, but never exported to
        // the patch JSON, because it describes the show, not the patch.
        bool solo = false;
        bool mute = false;

        bool hasMetadata() const noexcept
        {
            return label.isNotEmpty() || fixture.isNotEmpty() || group.isNotEmpty()
                || colour.isNotEmpty() || notes.isNotEmpty() || master
                || ignoreForLiveBackground;
        }

        bool isEmpty() const noexcept
        {
            return ! hasMetadata() && ! solo && ! mute;
        }
    };

    struct GroupInfo
    {
        juce::String name;
        int order = -1;                // -1 means "append at the end"
        juce::String backgroundColour; // "" or RRGGBB / RRGGBBAA
        bool liveBackground = true;    // body follows the channel levels
    };

    PatchData();

    const ChannelInfo& getChannel (int channel) const noexcept;
    void setChannel (int channel, const ChannelInfo& info);
    void clearChannel (int channel);
    void clearAll();

    int getNumGroups() const noexcept { return static_cast<int> (groups.size()); }
    const std::vector<GroupInfo>& getGroups() const noexcept { return groups; }

    GroupInfo* findGroup (const juce::String& name) noexcept;
    const GroupInfo* findGroup (const juce::String& name) const noexcept;
    GroupInfo* createGroup (const juce::String& name);
    bool renameGroup (const juce::String& oldName, const juce::String& newName);
    // Removes a group and ungroups its channels. Returns the removed index, or -1.
    int removeGroup (const juce::String& name);
    void touchGroup (const GroupInfo& info);
    bool moveGroup (const juce::String& name, int newIndex);
    int getGroupIndex (const juce::String& name) const noexcept;
    void pruneEmptyGroups();
    juce::StringArray getGroupNames() const;
    juce::StringArray getFixtureNames() const;

    // Returns the next channel in the given direction (+1 or -1), or -1 when
    // there is none. onlyPatched skips channels without patch metadata (label,
    // fixture, group, colour or notes), which is the same rule the grid uses
    // for "Hide unpatched".
    int findAdjacentChannel (int from, int direction, bool onlyPatched) const;

    // Parses "12", "12-19" or "12,14,20-22" into a sorted, duplicate-free
    // channel list. Returns an empty vector when the text is empty or invalid.
    static std::vector<int> parseChannelList (const juce::String& text);

    juce::ValueTree toValueTree() const;
    void fromValueTree (const juce::ValueTree& tree);

    juce::String toJson() const;
    bool fromJson (const juce::String& json);

    static juce::StringArray getColourNames();
    static juce::StringArray getColourHexes();

    // String helpers shared by the colour dialog and tests. They only deal
    // with hex text, so PatchData stays independent of juce_graphics.
    static juce::String normaliseColourHex (const juce::String& hex);
    static bool isValidColourHex (const juce::String& hex);

private:
    void ensureGroup (const juce::String& name);
    void renumberGroups();

    std::array<ChannelInfo, numChannels> channels {};
    std::vector<GroupInfo> groups;
};
