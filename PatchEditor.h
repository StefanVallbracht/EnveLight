#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <vector>

#include "PatchData.h"

// Small overlay for editing the patch metadata of one channel or a range of
// channels (the Channels field accepts "12", "12-19" or "12,14,20-22").
class PatchEditor : public juce::Component,
                    private juce::Button::Listener
{
public:
    using ColourRequest = std::function<void (const juce::String& heading,
                                              juce::Colour initial,
                                              juce::Colour fallback,
                                              std::function<void (juce::Colour)> onAccept)>;
    using HideUnpatchedProvider = std::function<bool()>;

    PatchEditor (PatchData& patchData,
                 ColourRequest colourRequest,
                 std::function<void()> patchChanged,
                 HideUnpatchedProvider hideUnpatchedProvider,
                 std::function<void (int)> channelChanged);
    ~PatchEditor() override;

    void setChannel (int channel);
    int getChannel() const noexcept { return channel; }

    // Re-evaluates the previous/next arrow states, e.g. after "Hide unpatched"
    // changed while the dialog is open.
    void refreshNavigation();

    // Rebuilds the fixture and group lists after a patch change. If a group
    // was renamed, the group field follows it unless the user edited it.
    void refreshLists();

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& event) override;
    void mouseMove (const juce::MouseEvent& event) override;
    void mouseDrag (const juce::MouseEvent& event) override;
    void mouseExit (const juce::MouseEvent& event) override;

private:
    void buttonClicked (juce::Button* button) override;
    void loadFields();
    void refreshGroupBox();
    void refreshFixtureBox();
    void commit();
    void applyColour (juce::Colour colour);
    void clearFields();
    void updateColourButton();
    void goToAdjacentChannel (int direction);
    bool canGoToAdjacentChannel (int direction) const;
    void updateNavigationButtons();
    std::vector<int> getTargetChannels() const;
    void updateRangeFeedback();

    PatchData& patch;
    int channel = 1;

    ColourRequest colourRequest;
    std::function<void()> onPatchChanged;
    HideUnpatchedProvider hideUnpatched;
    std::function<void (int)> onChannelChanged;

    juce::TextEditor channelsEditor;
    juce::TextEditor labelEditor;
    juce::TextEditor fixtureEditor;
    juce::TextEditor groupEditor;
    juce::ComboBox fixtureBox;
    juce::ComboBox groupBox;
    juce::TextEditor notesEditor;
    juce::ComboBox colourBox;
    juce::TextButton previousButton { "<" };
    juce::TextButton nextButton { ">" };
    juce::TextButton colourButton { "Colour..." };
    juce::TextButton clearButton { "Clear" };
    juce::TextButton cancelButton { "Cancel" };
    juce::TextButton applyButton { "Apply" };
    juce::ToggleButton masterButton { "Master dimmer" };
    juce::ToggleButton ignoreForLiveBackgroundButton { "Exclude from live background mix" };

    juce::String colourHex;
    juce::String loadedGroup;
    bool updatingFields = false;

    juce::ComponentDragger dragger;
    juce::ComponentBoundsConstrainer constrainer;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PatchEditor)
};
