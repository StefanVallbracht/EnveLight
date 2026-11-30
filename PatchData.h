#pragma once

#include <juce_core/juce_core.h>
#include <juce_data_structures/juce_data_structures.h>

#include <array>

// Non-automation metadata for the 512 DMX channels. The values themselves live
// in the APVTS parameters; this class only stores labels, grouping and colours.
class PatchData
{
public:
    static constexpr int numChannels = 512;

    struct ChannelInfo
    {
        juce::String label;
        juce::String fixture;
        juce::String group;
        juce::String colour; // "" or 6-digit RRGGBB
        juce::String notes;

        bool isEmpty() const noexcept
        {
            return label.isEmpty() && fixture.isEmpty() && group.isEmpty()
                && colour.isEmpty() && notes.isEmpty();
        }
    };

    PatchData();

    const ChannelInfo& getChannel (int channel) const noexcept;
    void setChannel (int channel, const ChannelInfo& info);
    void clearChannel (int channel);
    void clearAll();

    juce::ValueTree toValueTree() const;
    void fromValueTree (const juce::ValueTree& tree);

    juce::String toJson() const;
    bool fromJson (const juce::String& json);

    static juce::StringArray getColourNames();
    static juce::StringArray getColourHexes();

private:
    std::array<ChannelInfo, numChannels> channels {};
};
