#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <atomic>

#include "PatchData.h"

// Host-visible names are derived from the patch, so Ableton Live and other
// DAWs show the user's channel/group labels instead of "Channel 1" etc.
namespace ParameterNames
{
    // The VST3 wrapper caches parameter units and only emits
    // kParamTitlesChanged when a cached field actually changes. Flipping this
    // invisible unit lets a delayed refresh notify the host even if an earlier
    // title-change restart was ignored during session recall.
    inline juce::String refreshUnit (const std::atomic<unsigned int>& generation)
    {
        return (generation.load() & 1u) != 0 ? " " : "";
    }

    inline juce::String channelName (int channel, const PatchData& patch)
    {
        const auto& info = patch.getChannel (channel);
        const auto label = info.label.trim();
        const auto base = label.isNotEmpty() ? label
                                             : "Channel " + juce::String (channel);
        const auto group = info.group.trim();

        if (group.isEmpty() || base.startsWith (group + ": "))
            return base;

        return group + ": " + base;
    }

    inline juce::String groupName (int slot, const PatchData& patch)
    {
        const auto& groups = patch.getGroups();
        const auto index = slot - 1;

        if (index >= 0 && index < static_cast<int> (groups.size()))
        {
            const auto name = groups[static_cast<size_t> (index)].name.trim();

            if (name.isNotEmpty())
                return name;
        }

        return "Group " + juce::String (slot);
    }

    inline juce::String groupSoloName (int slot, const PatchData& patch)
    {
        return groupName (slot, patch) + ": Solo";
    }

    inline juce::String groupMuteName (int slot, const PatchData& patch)
    {
        return groupName (slot, patch) + ": Mute";
    }
}

// A float parameter whose host name follows the patch label of its channel.
class ChannelLevelParameter : public juce::AudioParameterFloat
{
public:
    ChannelLevelParameter (int channelToUse, const PatchData& patchToUse,
                           const std::atomic<unsigned int>& labelGenerationToUse)
        : juce::AudioParameterFloat (juce::ParameterID { juce::String (channelToUse), 1 },
                                     ParameterNames::channelName (channelToUse, patchToUse),
                                     juce::NormalisableRange<float> (0.0f, 255.0f, 1.0f),
                                     0.0f),
          channel (channelToUse),
          patch (patchToUse),
          labelGeneration (labelGenerationToUse)
    {
    }

    juce::String getName (int maximumStringLength) const override
    {
        return ParameterNames::channelName (channel, patch)
                    .substring (0, juce::jmax (0, maximumStringLength));
    }

    juce::String getLabel() const override
    {
        return ParameterNames::refreshUnit (labelGeneration);
    }

private:
    int channel;
    const PatchData& patch;
    const std::atomic<unsigned int>& labelGeneration;
};

// A boolean parameter whose host name follows the group that currently
// occupies its slot.
class GroupToggleParameter : public juce::AudioParameterBool
{
public:
    GroupToggleParameter (int slotToUse, bool soloToggle, const PatchData& patchToUse,
                          const std::atomic<unsigned int>& labelGenerationToUse)
        : juce::AudioParameterBool (
              juce::ParameterID {
                  "g" + juce::String (slotToUse) + (soloToggle ? "s" : "m"), 1 },
              soloToggle ? ParameterNames::groupSoloName (slotToUse, patchToUse)
                         : ParameterNames::groupMuteName (slotToUse, patchToUse),
              false),
          slot (slotToUse),
          solo (soloToggle),
          patch (patchToUse),
          labelGeneration (labelGenerationToUse)
    {
    }

    juce::String getName (int maximumStringLength) const override
    {
        const auto parameterName = solo ? ParameterNames::groupSoloName (slot, patch)
                                        : ParameterNames::groupMuteName (slot, patch);

        return parameterName.substring (0, juce::jmax (0, maximumStringLength));
    }

    juce::String getLabel() const override
    {
        return ParameterNames::refreshUnit (labelGeneration);
    }

private:
    int slot;
    bool solo;
    const PatchData& patch;
    const std::atomic<unsigned int>& labelGeneration;
};
