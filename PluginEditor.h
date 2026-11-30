#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <memory>

#include "GuiParams.h"
#include "PatchEditor.h"
#include "PluginProcessor.h"

class GarageLightsAudioProcessorEditor : public juce::AudioProcessorEditor,
                                         private juce::Button::Listener
{
public:
    explicit GarageLightsAudioProcessorEditor (GarageLightsAudioProcessor& p,
                                               juce::AudioProcessorValueTreeState& vts);
    ~GarageLightsAudioProcessorEditor() override;

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& event) override;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;

    void buttonClicked (juce::Button* button) override;
    void pageChange (int direction);
    void updateConnectionStatus();
    void openPatchEditor (int channel);

    GarageLightsAudioProcessor& processor;
    juce::AudioProcessorValueTreeState& valueTreeState;

    GuiParams gp;
    MyLookAndFeel myLookAndFeel;

    std::array<juce::Slider, NUMBER_CHANNELS> dmxLevelSlider;
    std::array<std::unique_ptr<SliderAttachment>, NUMBER_CHANNELS> dmxLevelSliderAttachment;

    juce::TextButton connectUsbButton { "Connect USB" };
    juce::TextButton disconnectButton { "Disconnect" };
    juce::TextButton blackoutButton { "Blackout" };
    juce::TextButton patchButton { "Patch" };
    juce::ArrowButton pageRightButton { "pageRightButton", 0.0f, juce::Colours::white };
    juce::ArrowButton pageLeftButton { "pageLeftButton", 0.5f, juce::Colours::white };
    juce::OwnedArray<juce::ShapeButton> colorSelectButtons;

    PatchEditor patchEditor;
    juce::String consoleText;
    bool connectAttempt = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GarageLightsAudioProcessorEditor)
};
