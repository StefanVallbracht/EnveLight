#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>

#include "PatchData.h"

// Small overlay for editing the patch metadata of one channel.
class PatchEditor : public juce::Component,
                    private juce::Button::Listener
{
public:
    using ColourRequest = std::function<void (const juce::String& heading,
                                              juce::Colour initial,
                                              juce::Colour fallback,
                                              std::function<void (juce::Colour)> onAccept)>;

    PatchEditor (PatchData& patchData,
                 ColourRequest colourRequest,
                 std::function<void()> patchChanged);
    ~PatchEditor() override;

    void setChannel (int channel);
    int getChannel() const noexcept { return channel; }

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    void buttonClicked (juce::Button* button) override;
    void loadFields();
    void commit();
    void clearCurrent();
    void updateColourButtons();
    void chooseTitleColour();
    void chooseOutlineColour();

    PatchData& patch;
    int channel = 1;

    ColourRequest colourRequest;
    std::function<void()> onPatchChanged;

    juce::TextEditor labelEditor;
    juce::TextEditor fixtureEditor;
    juce::TextEditor groupEditor;
    juce::TextEditor notesEditor;
    juce::ComboBox colourBox;
    juce::TextButton titleColourButton { "Title colour..." };
    juce::TextButton outlineColourButton { "Outline colour..." };
    juce::TextButton applyButton { "Apply" };
    juce::TextButton clearButton { "Clear" };
    juce::TextButton closeButton { "Close" };

    juce::String titleHex;
    juce::String outlineHex;
    bool updatingFields = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PatchEditor)
};
