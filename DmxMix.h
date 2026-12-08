#pragma once

#include <juce_core/juce_core.h>

#include <array>
#include <atomic>
#include <cmath>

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

// Effective solo/mute: a channel is soloed/muted when either its channel flag
// or its group flag is set. If any effective solo exists, only solos pass and
// mute always wins.
inline void mixDmxChannels (const std::array<std::atomic<float>*, DmxMixControls::numChannels>& levels,
                            const DmxMixControls& controls,
                            std::array<juce::uint8, DmxMixControls::numChannels + 1>& destination)
{
    std::array<bool, DmxMixControls::numChannels> solo {};
    std::array<bool, DmxMixControls::numChannels> mute {};
    bool anySolo = false;

    for (size_t index = 0; index < solo.size(); ++index)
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
                const auto groupIndex = slot - 1;

                if (controls.groupSolo != nullptr)
                    channelSoloState = channelSoloState
                                     || isGroupToggleOn (*controls.groupSolo, groupIndex);

                if (controls.groupMute != nullptr)
                    channelMuteState = channelMuteState
                                     || isGroupToggleOn (*controls.groupMute, groupIndex);
            }
        }

        solo[index] = channelSoloState;
        mute[index] = channelMuteState;
        anySolo = anySolo || channelSoloState;
    }

    for (size_t index = 0; index < solo.size(); ++index)
    {
        float value = 0.0f;

        if (const auto* parameter = levels[index])
            value = parameter->load();

        const bool audible = ! mute[index] && (! anySolo || solo[index]);
        const auto dmxValue = audible
                                ? static_cast<juce::uint8> (juce::jlimit (0.0f, 255.0f,
                                                                          std::round (value)))
                                : static_cast<juce::uint8> (0);

        destination[index + 1] = dmxValue;
    }

    destination[0] = 0;
}
