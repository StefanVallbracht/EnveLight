#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <vector>

#include "ChannelStrip.h"
#include "PluginProcessor.h"

// A movable fixture box: title row with solo/mute and collapse, plus the
// channel strips that belong to the group.
class FixtureBox : public juce::Component
{
public:
    static constexpr int stripWidth = 52;
    static constexpr int stripHeight = 200;
    static constexpr int stripGap = 8;
    static constexpr int boxPadding = 10;
    static constexpr int headerHeight = 30;

    FixtureBox (GarageLightsAudioProcessor& processorToUse,
                juce::AudioProcessorValueTreeState& valueTreeState,
                const juce::String& nameToUse,
                int slotToUse);
    ~FixtureBox() override;

    void addChannel (int channel);
    int getChannelCount() const noexcept { return static_cast<int> (strips.size()); }

    int getPreferredColumns() const noexcept;

    static int widthForColumns (int columns);
    static int heightForChannels (int count, int columns, bool isCollapsed);

    void layoutStrips (int columns);
    void setCollapsed (bool shouldBeCollapsed);
    bool isCollapsed() const noexcept { return collapsed; }

    const juce::String& getGroupName() const noexcept { return groupName; }

    std::function<void (int)> onOpenPatch;
    std::function<void (const juce::String&)> onEditColour;

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& event) override;
    void mouseDrag (const juce::MouseEvent& event) override;
    void mouseUp (const juce::MouseEvent& event) override;

private:
    void applyGroupState();
    void updateChildrenColours();

    GarageLightsAudioProcessor& processor;
    juce::AudioProcessorValueTreeState& valueTreeState;
    juce::String groupName;
    int slot = 0;

    bool collapsed = false;
    juce::Colour background { 0xff353535 };
    juce::Colour textColour { 0xffffffff };

    std::vector<std::unique_ptr<ChannelStrip>> strips;
    juce::TextButton collapseButton;
    juce::TextButton soloButton { "S" };
    juce::TextButton muteButton { "M" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> soloAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> muteAttachment;

    bool dragging = false;
    juce::Point<int> dragStartScreen;
    juce::Rectangle<int> dragStartBounds;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FixtureBox)
};
