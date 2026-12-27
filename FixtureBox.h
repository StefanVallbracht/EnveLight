#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <vector>

#include "ChannelStrip.h"
#include "PluginProcessor.h"

// A fixture group: coloured header with name and solo/mute, plus the channel
// strips that belong to the group. The body either uses the group colour or,
// in live mode, follows the current channel levels.
class FixtureBox : public juce::Component,
                   public juce::SettableTooltipClient
{
public:
    static constexpr int stripWidth = 52;
    static constexpr int stripHeight = 200;
    static constexpr int stripGap = 8;
    static constexpr int boxPadding = 10;
    static constexpr int headerHeight = 30;

    FixtureBox (EnveLightAudioProcessor& processorToUse,
                juce::AudioProcessorValueTreeState& valueTreeState,
                const juce::String& nameToUse,
                int slotToUse);
    ~FixtureBox() override;

    void addChannel (int channel);
    int getChannelCount() const noexcept { return static_cast<int> (strips.size()); }

    int getPreferredColumns (int maxColumns) const noexcept;

    static int widthForColumns (int columns);
    static int heightForChannels (int count, int columns);

    void layoutStrips (int columns);
    void refreshGroupState();
    void updateLiveBackground (const DmxMixState& mixState);

    const juce::String& getGroupName() const noexcept { return groupName; }

    std::function<void()> onPreviewChanged;
    std::function<void (int)> onOpenPatch;
    std::function<void (const juce::String&)> onEditColour;
    std::function<void (FixtureBox&)> onDragStart;
    std::function<void (juce::Point<int>)> onDragMove;
    std::function<void (FixtureBox&)> onDragEnd;

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& event) override;
    void mouseMove (const juce::MouseEvent& event) override;
    void mouseDrag (const juce::MouseEvent& event) override;
    void mouseUp (const juce::MouseEvent& event) override;
    void mouseExit (const juce::MouseEvent& event) override;

private:
    void applyGroupState();
    void updateChildrenColours();
    juce::Colour computeLiveBodyColour (const DmxMixState& mixState);

    EnveLightAudioProcessor& processor;
    juce::AudioProcessorValueTreeState& valueTreeState;
    juce::String groupName;
    int slot = 0;

    juce::Colour groupColour { 0xff351010 };
    juce::Colour bodyColour { 0xff351010 };
    juce::Colour textColour { 0xffffffff };
    bool liveBackground = true;

    std::vector<std::unique_ptr<ChannelStrip>> strips;
    std::vector<FixtureLiveChannel> liveChannels;
    juce::TextButton soloButton { "S" };
    juce::TextButton muteButton { "M" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> soloAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> muteAttachment;
    std::unique_ptr<juce::ParameterAttachment> soloPreviewAttachment;
    std::unique_ptr<juce::ParameterAttachment> mutePreviewAttachment;

    bool dragging = false;
    juce::Point<int> dragStartScreen;
    juce::Rectangle<int> dragStartBounds;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FixtureBox)
};
