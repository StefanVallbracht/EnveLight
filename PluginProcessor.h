#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <atomic>
#include <memory>
#include <vector>

#include "DmxMix.h"
#include "PatchData.h"
#include "UsbDmxPro.h"

class EnveLightAudioProcessor : public juce::AudioProcessor,
                                   private juce::AsyncUpdater,
                                   private juce::Timer
{
public:
    EnveLightAudioProcessor();
    ~EnveLightAudioProcessor() override;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}

   #ifndef JucePlugin_PreferredChannelConfigurations
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
   #endif

    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override;
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getParameterState() noexcept { return parameters; }
    PatchData& getPatch() noexcept { return patch; }
    UsbDmxPro& getUsbDmxPro() noexcept { return *usbDmxPro; }

    // Called after anything in the patch changed. Keeps the slot-based group
    // solo/mute states aligned with the group list, rebuilds the DMX group
    // mapping, publishes the new host parameter names and tells the editor.
    void patchChanged();

    // Resets all group solo/mute host parameters to off.
    void resetGroupMixStates();

    // Resets all channel level parameters to 0.
    void resetChannelLevels();

    void setChannelSolo (int channel, bool state);
    void setChannelMute (int channel, bool state);
    bool isChannelSolo (int channel) const noexcept;
    bool isChannelMute (int channel) const noexcept;

    // Effective solo/mute state, e.g. for the live group background.
    DmxMixState getMixState() const noexcept { return resolveDmxMixState (mixControls); }

    juce::ChangeBroadcaster& getPatchBroadcaster() noexcept { return patchBroadcaster; }

    // UI state. Only touched on the message thread.
    int colourId = 0;
    std::atomic<bool> blackout { false };

private:
    juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    void timerCallback() override;
    void handleAsyncUpdate() override;
    void notifyHostParameterInfo();
    void startHostNameRefresh();
    void cancelHostNameRefresh();
    void applyPatchState();
    void reconcileGroupMixStates();
    void resetGroupMixOrder();
    void refreshGroupMapping();
    void syncChannelPerformance();

    static constexpr int numGroups = PatchData::maxGroups;

    // The patch has to outlive the parameters because their host-visible names
    // are derived from it during construction.
    PatchData patch;

    // Constructed before the parameters and read by their getLabel() override.
    std::atomic<unsigned int> hostLabelRefreshGeneration { 0 };
    juce::AudioProcessorValueTreeState parameters;

    std::array<std::atomic<float>*, UsbDmxPro::dmxChannels> channelParams {};
    std::array<std::atomic<float>*, numGroups> groupSoloParams {};
    std::array<std::atomic<float>*, numGroups> groupMuteParams {};

    std::array<std::atomic<bool>, UsbDmxPro::dmxChannels> channelSolo {};
    std::array<std::atomic<bool>, UsbDmxPro::dmxChannels> channelMute {};
    std::array<std::atomic<juce::uint8>, UsbDmxPro::dmxChannels> channelGroupSlot {};

    DmxMixControls mixControls;
    std::unique_ptr<UsbDmxPro> usbDmxPro;
    juce::ChangeBroadcaster patchBroadcaster;

    // Group names in slot order that the current g<n>s/m parameter values belong to.
    std::vector<juce::String> groupMixOrder;

    // Ableton Live ignores kParamTitlesChanged while recalling a session, so a
    // state load retries the name refresh on a delayed schedule, forcing the
    // VST3 wrapper to re-emit the notification on each attempt.
    static constexpr int maxHostNameRefreshAttempts = 4;
    static constexpr int hostNameRefreshIntervalsMs [maxHostNameRefreshAttempts] =
        { 500, 500, 1000, 1500 };
    int hostNameRefreshAttempt = 0;
    bool hostNameRefreshCleanupDue = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EnveLightAudioProcessor)
};
