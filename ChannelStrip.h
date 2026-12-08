#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <functional>
#include <memory>

#include "ColourUtils.h"
#include "PatchData.h"
#include "PluginProcessor.h"

// One DMX channel: title, solo/mute toggles and the brightness bar.
class ChannelStrip : public juce::Component
{
public:
    ChannelStrip (GarageLightsAudioProcessor& processorToUse,
                  juce::AudioProcessorValueTreeState& valueTreeState,
                  int channelToUse);
    ~ChannelStrip() override;

    int getChannel() const noexcept { return channel; }

    void setBackdropColour (juce::Colour newBackdrop);
    void refresh();

    std::function<void (int)> onOpenPatch;

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& event) override;

private:
    void updateButtonsFromProcessor();

    GarageLightsAudioProcessor& processor;
    PatchData& patch;
    const int channel;

    juce::Slider slider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sliderAttachment;
    juce::TextButton soloButton { "S" };
    juce::TextButton muteButton { "M" };

    juce::Colour backdrop { 0xff5c6868 };
    juce::Colour titleColour { 0xffffffff };
    juce::Colour outlineColour { 0xd9ffffff };

    static constexpr int titleHeight = 16;
    static constexpr int buttonHeight = 16;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChannelStrip)
};
