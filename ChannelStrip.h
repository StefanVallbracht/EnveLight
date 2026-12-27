#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <functional>
#include <memory>

#include "ColourUtils.h"
#include "PatchData.h"
#include "PluginProcessor.h"

// One DMX channel: title, solo/mute toggles and the brightness bar.
class ChannelStrip : public juce::Component,
                     public juce::SettableTooltipClient
{
public:
    ChannelStrip (EnveLightAudioProcessor& processorToUse,
                  juce::AudioProcessorValueTreeState& valueTreeState,
                  int channelToUse);
    ~ChannelStrip() override;

    int getChannel() const noexcept { return channel; }

    void setBackdropColour (juce::Colour newBackdrop);
    void setLiveBackdropColour (juce::Colour newBackdrop);
    void refresh();

    float getLevel01() const noexcept { return static_cast<float> (slider.getValue()) / 255.0f; }
    juce::Colour getSignalColour() const noexcept { return titleColour; }
    juce::Colour getBackdropColour() const noexcept { return backdrop; }

    std::function<void (int)> onOpenPatch;
    std::function<void()> onPreviewChanged;

    void paint (juce::Graphics& g) override;
    void paintOverChildren (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& event) override;
    void mouseMove (const juce::MouseEvent& event) override;
    void mouseExit (const juce::MouseEvent& event) override;

private:
    // The tooltip and the drag bubble report the current DMX level instead of a
    // fixed string.
    class LevelSlider : public juce::Slider
    {
    public:
        juce::String getTooltip() override
        {
            return "Level: " + juce::String (static_cast<int> (getValue()));
        }

        juce::String getTextFromValue (double value) override
        {
            return "Level: " + juce::String (juce::roundToInt (value));
        }
    };

    void updateButtonsFromProcessor();

    EnveLightAudioProcessor& processor;
    PatchData& patch;
    const int channel;

    LevelSlider slider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sliderAttachment;
    juce::TextButton soloButton { "S" };
    juce::TextButton muteButton { "M" };

    juce::Colour backdrop { 0xff320A0A };
    juce::Colour titleColour { 0xffffffff };

    static constexpr int titleHeight = 16;
    static constexpr int buttonHeight = 16;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChannelStrip)
};
