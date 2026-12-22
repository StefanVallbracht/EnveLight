#pragma once

#include <juce_core/juce_core.h>

#include <array>
#include <vector>

// Keeps slot-addressed group solo/mute state attached to its group when the
// patch's group list changes (removal, pruning, reordering, rename).
namespace GroupSlotMap
{
    inline constexpr int maxGroups = 32;

    // For every new slot, returns the previous slot whose state it should keep,
    // or -1 when the new slot starts with solo/mute off.
    inline std::array<int, maxGroups> mapPreviousSlots (
        const std::vector<juce::String>& oldNames,
        const std::vector<juce::String>& newNames)
    {
        std::array<int, maxGroups> result;
        result.fill (-1);

        std::array<bool, maxGroups> oldClaimed {};
        const auto oldCount = juce::jmin (maxGroups, static_cast<int> (oldNames.size()));
        const auto newCount = juce::jmin (maxGroups, static_cast<int> (newNames.size()));

        // Prefer matching by name so a dragged group keeps its state and
        // removed groups drop theirs.
        for (int newSlot = 0; newSlot < newCount; ++newSlot)
        {
            for (int oldSlot = 0; oldSlot < oldCount; ++oldSlot)
            {
                if (! oldClaimed[static_cast<size_t> (oldSlot)]
                    && oldNames[static_cast<size_t> (oldSlot)]
                           == newNames[static_cast<size_t> (newSlot)])
                {
                    result[static_cast<size_t> (newSlot)] = oldSlot;
                    oldClaimed[static_cast<size_t> (oldSlot)] = true;
                    break;
                }
            }
        }

        // A same-length list with unmatched entries at the same index is a
        // rename; keep the state with the renamed group.
        if (oldCount == newCount)
        {
            for (int slot = 0; slot < newCount; ++slot)
            {
                if (result[static_cast<size_t> (slot)] < 0
                    && ! oldClaimed[static_cast<size_t> (slot)])
                {
                    result[static_cast<size_t> (slot)] = slot;
                    oldClaimed[static_cast<size_t> (slot)] = true;
                }
            }
        }

        return result;
    }
}
