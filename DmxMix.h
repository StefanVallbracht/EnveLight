#pragma once

#include <juce_core/juce_core.h>

#include <array>
#include <atomic>
#include <cmath>
#include <vector>

// Solo/mute resolution for the DMX output. Channel controls are UI-only
// atomics, group controls point at the automatable APVTS parameters.
struct DmxMixControls
{
    static constexpr int numChannels = 512;
    static constexpr int maxGroups = 32;

    const std::array<std::atomic<bool>, numChannels>* channelSolo = nullptr;
    const std::array<std::atomic<bool>, numChannels>* channelMute = nullptr;
    const std::array<std::atomic<juce::uint8>, numChannels>* channelGroupSlot = nullptr;
    const std::array<std::atomic<float>*, maxGroups>* groupSolo = nullptr;
    const std::array<std::atomic<float>*, maxGroups>* groupMute = nullptr;
};

inline bool isGroupToggleOn (const std::array<std::atomic<float>*, DmxMixControls::maxGroups>& values,
                             int index)
{
    const auto* parameter = values[static_cast<size_t> (index)];
    return parameter != nullptr && parameter->load() >= 0.5f;
}

// Resolved solo/mute state for the whole universe. Shared by the DMX output
// and the live group preview so both agree on what is audible.
struct DmxMixState
{
    static constexpr int numChannels = DmxMixControls::numChannels;

    std::array<bool, numChannels> solo {};
    std::array<bool, numChannels> mute {};
    bool anySolo = false;
};

// Effective solo/mute: a channel is soloed/muted when either its channel flag
// or its group flag is set. If any effective solo exists, only solos pass and
// mute always wins.
inline DmxMixState resolveDmxMixState (const DmxMixControls& controls) noexcept
{
    DmxMixState state;

    // Read the group parameters once per frame instead of once per channel.
    std::array<bool, DmxMixControls::maxGroups> groupSoloStates {};
    std::array<bool, DmxMixControls::maxGroups> groupMuteStates {};

    for (int group = 0; group < DmxMixControls::maxGroups; ++group)
    {
        if (controls.groupSolo != nullptr)
            groupSoloStates[static_cast<size_t> (group)]
                = isGroupToggleOn (*controls.groupSolo, group);

        if (controls.groupMute != nullptr)
            groupMuteStates[static_cast<size_t> (group)]
                = isGroupToggleOn (*controls.groupMute, group);
    }

    for (size_t index = 0; index < state.solo.size(); ++index)
    {
        bool channelSoloState = false;
        bool channelMuteState = false;

        if (controls.channelSolo != nullptr)
            channelSoloState = (*controls.channelSolo)[index].load();

        if (controls.channelMute != nullptr)
            channelMuteState = (*controls.channelMute)[index].load();

        if (controls.channelGroupSlot != nullptr)
        {
            const auto slot = static_cast<int> ((*controls.channelGroupSlot)[index].load());

            if (slot >= 1 && slot <= DmxMixControls::maxGroups)
            {
                const auto groupIndex = static_cast<size_t> (slot - 1);
                channelSoloState = channelSoloState || groupSoloStates[groupIndex];
                channelMuteState = channelMuteState || groupMuteStates[groupIndex];
            }
        }

        state.solo[index] = channelSoloState;
        state.mute[index] = channelMuteState;
        state.anySolo = state.anySolo || channelSoloState;
    }

    return state;
}

// zeroBasedChannel must be within [0, numChannels).
inline bool isChannelAudible (const DmxMixState& state, size_t zeroBasedChannel) noexcept
{
    return ! state.mute[zeroBasedChannel]
           && (! state.anySolo || state.solo[zeroBasedChannel]);
}

// One strip's contribution to the fixture's live background preview. Levels
// are already normalised to 0..1 and the colour channels are the strip's signal
// colour, not the DMX bytes.
struct FixtureLiveChannel
{
    size_t channel = 0; // zero-based DMX channel
    float level = 0.0f;
    float red = 0.0f;
    float green = 0.0f;
    float blue = 0.0f;
    bool master = false;
    bool ignoreForLiveBackground = false;
};

// Resolves the additive fixture colour, then applies the group's master dimmer.
// Ignored effect channels disappear completely, including from the capacity
// used for scaling. A master that is muted blacks out the preview, while a
// master that is merely not soloed is ignored so a soloed channel still lights.
// Returns clamped RGB in 0..1.
inline std::array<float, 3> resolveFixtureBackground (
    const std::vector<FixtureLiveChannel>& channels,
    const DmxMixState& state)
{
    float red = 0.0f;
    float green = 0.0f;
    float blue = 0.0f;
    float maxRed = 0.0f;
    float maxGreen = 0.0f;
    float maxBlue = 0.0f;
    float masterLevel = 1.0f;
    bool hasMaster = false;
    bool masterMuted = false;

    for (const auto& channel : channels)
    {
        if (channel.ignoreForLiveBackground || channel.channel >= state.solo.size())
            continue;

        const auto audible = isChannelAudible (state, channel.channel);
        const auto level = audible
                             ? juce::jlimit (0.0f, 1.0f, channel.level)
                             : 0.0f;

        if (channel.master)
        {
            if (state.mute[channel.channel])
            {
                // Mute always wins, even for the master.
                hasMaster = true;
                masterMuted = true;
                masterLevel = 0.0f;
            }
            else if (! (state.anySolo && ! state.solo[channel.channel]))
            {
                // A master blocked only by somebody else's solo must not drag
                // the soloed channel down to black.
                hasMaster = true;
                masterLevel = level;
            }

            continue;
        }

        red += channel.red * level;
        green += channel.green * level;
        blue += channel.blue * level;

        maxRed += channel.red;
        maxGreen += channel.green;
        maxBlue += channel.blue;
    }

    if (masterMuted)
        return { 0.0f, 0.0f, 0.0f };

    const auto capacity = juce::jmax (maxRed, juce::jmax (maxGreen, maxBlue));
    const auto dimmer = hasMaster ? masterLevel : 1.0f;

    if (capacity <= 0.0f || dimmer <= 0.0f)
        return { 0.0f, 0.0f, 0.0f };

    const auto scale = dimmer / capacity;

    return { juce::jlimit (0.0f, 1.0f, red * scale),
             juce::jlimit (0.0f, 1.0f, green * scale),
             juce::jlimit (0.0f, 1.0f, blue * scale) };
}

inline void mixDmxChannels (const std::array<std::atomic<float>*, DmxMixControls::numChannels>& levels,
                            const DmxMixControls& controls,
                            std::array<juce::uint8, DmxMixControls::numChannels + 1>& destination)
{
    const auto state = resolveDmxMixState (controls);

    for (size_t index = 0; index < state.solo.size(); ++index)
    {
        float value = 0.0f;

        if (const auto* parameter = levels[index])
            value = parameter->load();

        const auto dmxValue = isChannelAudible (state, index)
                                ? static_cast<juce::uint8> (juce::jlimit (0.0f, 255.0f,
                                                                          std::round (value)))
                                : static_cast<juce::uint8> (0);

        destination[index + 1] = dmxValue;
    }

    destination[0] = 0;
}
