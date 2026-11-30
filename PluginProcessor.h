#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <atomic>
#include <memory>

#include "PatchData.h"
#include "UsbDmxPro.h"

class GarageLightsAudioProcessor : public juce::AudioProcessor
{
public:
    GarageLightsAudioProcessor();
    ~GarageLightsAudioProcessor() override;

    void prepareToPlay (double, int) override {}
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

    // UI state. Only touched on the message thread.
    int channelPage = 1;
    int colourId = 0;
    std::atomic<bool> blackout { false };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    juce::AudioProcessorValueTreeState parameters;
    std::array<std::atomic<float>*, UsbDmxPro::dmxChannels> channelParams {};
    std::unique_ptr<UsbDmxPro> usbDmxPro;
    PatchData patch;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GarageLightsAudioProcessor)
};
