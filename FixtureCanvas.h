#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <vector>

#include "ChannelStrip.h"
#include "FixtureBox.h"
#include "PluginProcessor.h"

// The scrollable canvas. Fixture groups flow first (in their saved order and
// can be reordered by dragging their header); ungrouped channels follow in a
// responsive grid.
class FixtureCanvas : public juce::Component,
                      private juce::AsyncUpdater
{
public:
    FixtureCanvas (EnveLightAudioProcessor& processorToUse,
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
    void handleAsyncUpdate() override;
    void layoutContent();
    void finishBoxDrag (FixtureBox& box);
    void refreshLiveBackgrounds();
    void scheduleLiveBackgroundRefresh();

    EnveLightAudioProcessor& processor;
    juce::AudioProcessorValueTreeState& valueTreeState;

    std::vector<std::unique_ptr<ChannelStrip>> freeStrips;
    std::vector<std::unique_ptr<FixtureBox>> boxes;
    FixtureBox* draggedBox = nullptr;

    int availableWidth = 900;
    bool hideUnpatched = false;
    bool layingOut = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FixtureCanvas)
};
