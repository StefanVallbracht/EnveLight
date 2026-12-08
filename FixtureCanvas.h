#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <vector>

#include "ChannelStrip.h"
#include "FixtureBox.h"
#include "PluginProcessor.h"

// The 2D scrollable canvas. Ungrouped channels flow in a responsive grid at
// the top; fixture boxes are absolutely positioned and can be dragged.
class FixtureCanvas : public juce::Component
{
public:
    FixtureCanvas (GarageLightsAudioProcessor& processorToUse,
                   juce::AudioProcessorValueTreeState& valueTreeStateToUse);
    ~FixtureCanvas() override;

    void rebuild();
    void setHideUnpatched (bool shouldHide);
    bool getHideUnpatched() const noexcept { return hideUnpatched; }
    void setAvailableWidth (int width);

    std::function<void (int)> onOpenPatch;
    std::function<void (const juce::String&)> onEditGroupColour;

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    void layoutContent();

    GarageLightsAudioProcessor& processor;
    juce::AudioProcessorValueTreeState& valueTreeState;

    std::vector<std::unique_ptr<ChannelStrip>> freeStrips;
    std::vector<std::unique_ptr<FixtureBox>> boxes;

    int availableWidth = 900;
    bool hideUnpatched = false;
    bool layingOut = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FixtureCanvas)
};
