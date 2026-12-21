#include "../DmxMix.h"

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

    struct MixFixture
    {
        MixFixture()
        {
            for (size_t i = 0; i < levels.size(); ++i)
            {
                levelStorage[i].store (200.0f);
                levels[i] = &levelStorage[i];
                channelSolo[i].store (false);
                channelMute[i].store (false);
                groupSlot[i].store (0);
            }

            for (size_t i = 0; i < groupSolo.size(); ++i)
            {
                groupSoloStorage[i].store (0.0f);
                groupMuteStorage[i].store (0.0f);
                groupSolo[i] = &groupSoloStorage[i];
                groupMute[i] = &groupMuteStorage[i];
            }

            controls.channelSolo = &channelSolo;
            controls.channelMute = &channelMute;
            controls.channelGroupSlot = &groupSlot;
            controls.groupSolo = &groupSolo;
            controls.groupMute = &groupMute;
        }

        void run()
        {
            destination.fill (0);
            mixDmxChannels (levels, controls, destination);
        }

        DmxMixState state() const
        {
            return resolveDmxMixState (controls);
        }

        std::array<std::atomic<float>, DmxMixControls::numChannels> levelStorage;
        std::array<std::atomic<float>*, DmxMixControls::numChannels> levels;
        std::array<std::atomic<bool>, DmxMixControls::numChannels> channelSolo;
        std::array<std::atomic<bool>, DmxMixControls::numChannels> channelMute;
        std::array<std::atomic<juce::uint8>, DmxMixControls::numChannels> groupSlot;

        std::array<std::atomic<float>, DmxMixControls::maxGroups> groupSoloStorage;
        std::array<std::atomic<float>, DmxMixControls::maxGroups> groupMuteStorage;
        std::array<std::atomic<float>*, DmxMixControls::maxGroups> groupSolo;
        std::array<std::atomic<float>*, DmxMixControls::maxGroups> groupMute;

        DmxMixControls controls;
        std::array<juce::uint8, DmxMixControls::numChannels + 1> destination {};
    };

    void testPassThrough()
    {
        MixFixture mix;
        mix.run();

        expect (mix.destination[0] == 0, "DMX start code stays zero");
        expect (mix.destination[1] == 200, "channel 1 passes through");
        expect (mix.destination[512] == 200, "channel 512 passes through");
    }

    void testChannelMute()
    {
        MixFixture mix;
        mix.channelMute[2].store (true);
        mix.run();

        expect (mix.destination[3] == 0, "muted channel 3 is zero");
        expect (mix.destination[2] == 200, "unmuted channel 2 still passes");
    }

    void testChannelSolo()
    {
        MixFixture mix;
        mix.channelSolo[6].store (true);
        mix.run();

        expect (mix.destination[7] == 200, "soloed channel 7 passes");
        expect (mix.destination[1] == 0, "non-soloed channel 1 is zero");
        expect (mix.destination[6] == 0, "non-soloed channel 6 is zero");
    }

    void testGroupSolo()
    {
        MixFixture mix;
        mix.groupSlot[9].store (2);
        mix.groupSoloStorage[1].store (1.0f);
        mix.run();

        expect (mix.destination[10] == 200, "channel in soloed group passes");
        expect (mix.destination[9] == 0, "channel outside soloed group is zero");
    }

    void testMuteBeatsSolo()
    {
        MixFixture mix;
        mix.groupSlot[9].store (2);
        mix.groupMuteStorage[1].store (1.0f);
        mix.channelSolo[9].store (true);
        mix.channelSolo[10].store (true);
        mix.run();

        expect (mix.destination[10] == 0, "group mute beats solo");
        expect (mix.destination[11] == 200, "other soloed channel still passes");
    }

    void testRounding()
    {
        MixFixture mix;
        mix.levelStorage[0].store (127.6f);
        mix.levelStorage[1].store (254.4f);
        mix.run();

        expect (mix.destination[1] == 128, "DMX values are rounded");
        expect (mix.destination[2] == 254, "DMX values are clamped to a byte");
    }

    void testMixState()
    {
        MixFixture mix;
        mix.channelMute[2].store (true);
        mix.groupSlot[5].store (3);
        mix.groupSoloStorage[2].store (1.0f);
        mix.channelSolo[9].store (true);

        const auto state = mix.state();

        expect (state.anySolo, "the state reports an active solo");
        expect (! isChannelAudible (state, 2), "muted channels are not audible");
        expect (isChannelAudible (state, 5), "channels in a soloed group are audible");
        expect (! isChannelAudible (state, 0), "channels outside every solo are not audible");
        expect (isChannelAudible (state, 9), "soloed channels are audible");
    }

    void testMuteBeatsSoloInState()
    {
        MixFixture mix;
        mix.groupSlot[7].store (1);
        mix.groupMuteStorage[0].store (1.0f);
        mix.channelSolo[7].store (true);

        const auto state = mix.state();

        expect (state.anySolo, "the channel solo still counts as a solo");
        expect (! isChannelAudible (state, 7), "group mute beats the channel solo");
    }

    void testStateMatchesOutput()
    {
        MixFixture mix;
        mix.channelMute[1].store (true);
        mix.channelSolo[3].store (true);
        mix.groupSlot[7].store (1);
        mix.groupMuteStorage[0].store (1.0f);
        mix.run();

        const auto state = mix.state();

        for (size_t index = 0; index < state.solo.size(); ++index)
            expect ((mix.destination[index + 1] != 0) == isChannelAudible (state, index),
                    "audibility matches the output at channel "
                        + juce::String (static_cast<int> (index) + 1));
    }

    void testFixtureBackgroundMasterNotDimmedByOtherSolo()
    {
        DmxMixState state;
        state.anySolo = true;
        state.solo[1] = true; // channel 2 is the only soloed channel

        const std::vector<FixtureLiveChannel> channels {
            { 0, 1.0f, 1.0f, 0.0f, 0.0f, true, false },  // channel 1 master
            { 1, 1.0f, 1.0f, 0.0f, 0.0f, false, false }, // soloed red
        };

        const auto rgb = resolveFixtureBackground (channels, state);

        expect (rgb[0] > 0.9f && rgb[1] < 0.1f,
                "a channel solo lights up instead of being dimmed by its master");
    }

    void testFixtureBackgroundMutedMasterBlacksOut()
    {
        DmxMixState state;
        state.mute[0] = true; // channel 1 master is muted

        const std::vector<FixtureLiveChannel> channels {
            { 0, 1.0f, 1.0f, 0.0f, 0.0f, true, false },
            { 1, 1.0f, 0.0f, 1.0f, 0.0f, false, false },
        };

        const auto rgb = resolveFixtureBackground (channels, state);

        expect (rgb[0] == 0.0f && rgb[1] == 0.0f && rgb[2] == 0.0f,
                "a muted master still blacks out the group preview");
    }

    void testFixtureBackgroundGroupSoloKeepsMaster()
    {
        DmxMixState state;
        state.anySolo = true;
        state.solo[0] = true;
        state.solo[1] = true;

        const std::vector<FixtureLiveChannel> channels {
            { 0, 0.5f, 1.0f, 0.0f, 0.0f, true, false },
            { 1, 1.0f, 0.0f, 1.0f, 0.0f, false, false },
        };

        const auto rgb = resolveFixtureBackground (channels, state);

        expect (rgb[0] < 0.1f && rgb[1] > 0.4f && rgb[1] < 0.6f,
                "a master in the soloed group still scales the preview");
    }

    void testFixtureBackgroundExcludedChannel()
    {
        const DmxMixState state;

        const std::vector<FixtureLiveChannel> channels {
            { 0, 1.0f, 1.0f, 0.0f, 0.0f, true, false },  // master at full
            { 1, 1.0f, 1.0f, 0.0f, 0.0f, false, true },  // strobe, excluded
            { 2, 1.0f, 0.0f, 0.0f, 1.0f, false, false }, // blue
        };

        const auto rgb = resolveFixtureBackground (channels, state);

        expect (rgb[0] < 0.1f && rgb[2] > 0.9f,
                "an excluded channel adds no colour and no capacity");
    }

    void testFixtureBackgroundExclusionBeatsMaster()
    {
        const DmxMixState state;

        const std::vector<FixtureLiveChannel> channels {
            { 0, 0.0f, 1.0f, 0.0f, 0.0f, true, true },   // both flags set
            { 1, 1.0f, 1.0f, 0.0f, 0.0f, false, false },
        };

        const auto rgb = resolveFixtureBackground (channels, state);

        expect (rgb[0] > 0.9f,
                "an excluded master does not dim the remaining colour");
    }
}

int main()
{
    testPassThrough();
    testChannelMute();
    testChannelSolo();
    testGroupSolo();
    testMuteBeatsSolo();
    testRounding();
    testMixState();
    testMuteBeatsSoloInState();
    testStateMatchesOutput();
    testFixtureBackgroundMasterNotDimmedByOtherSolo();
    testFixtureBackgroundMutedMasterBlacksOut();
    testFixtureBackgroundGroupSoloKeepsMaster();
    testFixtureBackgroundExcludedChannel();
    testFixtureBackgroundExclusionBeatsMaster();

    if (failures != 0)
    {
        std::cerr << failures << " test(s) failed\n";
        return 1;
    }

    std::cout << "All DmxMix tests passed\n";
    return 0;
}
