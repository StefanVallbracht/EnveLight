#pragma once

#include <juce_gui_extra/juce_gui_extra.h>

#include "ColourUtils.h"

#include <functional>

// Small in-editor colour dialog with a colour field, a hex box and RGBA boxes.
class ColourEditorDialog : public juce::Component,
                           private juce::ChangeListener
{
public:
    using AcceptCallback = std::function<void (juce::Colour)>;
    using GroupAcceptCallback = std::function<void (juce::Colour, bool liveMix)>;

    ColourEditorDialog();
    ~ColourEditorDialog() override;

    void open (const juce::String& headingText,
               juce::Colour initialColour,
               juce::Colour fallbackColour,
               AcceptCallback onAccept);

    // Group variant: adds the "Live colour mix" switch and reports its state.
    void openGroup (const juce::String& headingText,
                    juce::Colour initialColour,
                    juce::Colour fallbackColour,
                    bool liveMix,
                    GroupAcceptCallback onAccept);

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster* source) override;

    void updateFieldsFromColour();
    void applyHexField();
    void applyRgbaFields();
    void accept();
    void updateEditorColours();

    juce::String heading;
    juce::Colour fallback;
    AcceptCallback onAccept;
    GroupAcceptCallback onGroupAccept;
    bool groupMode = false;
    bool updatingFields = false;

    juce::ColourSelector selector { juce::ColourSelector::showAlphaChannel
                                  | juce::ColourSelector::showColourAtTop
                                  | juce::ColourSelector::showSliders
                                  | juce::ColourSelector::showColourspace };

    juce::Label hexLabel { {}, "Hex" };
    juce::TextEditor hexEditor;
    juce::Label rgbaLabel { {}, "RGBA" };
    juce::TextEditor redEditor;
    juce::TextEditor greenEditor;
    juce::TextEditor blueEditor;
    juce::TextEditor alphaEditor;

    juce::TextButton resetButton { "Reset" };
    juce::TextButton cancelButton { "Cancel" };
    juce::TextButton okButton { "OK" };

    juce::ToggleButton liveMixButton { "Live colour mix" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ColourEditorDialog)
};
