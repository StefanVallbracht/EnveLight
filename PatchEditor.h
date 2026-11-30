#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

#include "PatchData.h"

// Small overlay for editing the patch metadata of one channel.
class PatchEditor : public juce::Component,
                    private juce::Button::Listener
{
public:
    explicit PatchEditor (PatchData& patchData);
    ~PatchEditor() override;

    void setChannel (int channel);
    int getChannel() const noexcept { return channel; }

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    void buttonClicked (juce::Button* button) override;
    void loadFields();
    void commit();
    void exportJson();
    void importJson();

    PatchData& patch;
    int channel = 1;

    juce::TextEditor labelEditor;
    juce::TextEditor fixtureEditor;
    juce::TextEditor groupEditor;
    juce::TextEditor notesEditor;
    juce::ComboBox colourBox;
    juce::TextButton applyButton { "Apply" };
    juce::TextButton clearButton { "Clear" };
    juce::TextButton closeButton { "Close" };
    juce::TextButton exportButton { "Export JSON" };
    juce::TextButton importButton { "Import JSON" };
    std::unique_ptr<juce::FileChooser> fileChooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PatchEditor)
};
