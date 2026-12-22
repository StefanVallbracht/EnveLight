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
    using GroupAcceptCallback = std::function<void (juce::String name,
                                                    juce::Colour,
                                                    bool liveMix)>;
    using DeleteCallback = std::function<void()>;

    ColourEditorDialog();
    ~ColourEditorDialog() override;

    void open (const juce::String& headingText,
               juce::Colour initialColour,
               juce::Colour fallbackColour,
               AcceptCallback onAccept);

    // Group variant: adds the group name field and the "Live colour mix"
    // switch. otherNames holds the other group names so duplicates can be
    // rejected before renaming.
    void openGroup (const juce::String& headingText,
                    const juce::String& groupName,
                    juce::Colour initialColour,
                    juce::Colour fallbackColour,
                    bool liveMix,
                    const juce::StringArray& otherNames,
                    GroupAcceptCallback onAccept,
                    DeleteCallback onDelete = nullptr);

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& event) override;
    void mouseMove (const juce::MouseEvent& event) override;
    void mouseDrag (const juce::MouseEvent& event) override;
    void mouseExit (const juce::MouseEvent& event) override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster* source) override;

    void updateFieldsFromColour();
    void applyHexField();
    void applyRgbFields();
    void accept();
    void updateEditorColours();
    bool isGroupNameValid() const;
    void updateGroupNameFeedback();

    juce::String heading;
    juce::Colour fallback;
    AcceptCallback onAccept;
    GroupAcceptCallback onGroupAccept;
    DeleteCallback onDelete;
    bool groupMode = false;
    bool updatingFields = false;

    juce::ColourSelector selector { juce::ColourSelector::showColourAtTop
                                  | juce::ColourSelector::showSliders
                                  | juce::ColourSelector::showColourspace };

    juce::Label nameLabel { {}, "Name" };
    juce::TextEditor nameEditor;
    juce::Label backgroundLabel { {}, "Background Colour" };

    juce::Label hexLabel { {}, "Hex" };
    juce::TextEditor hexEditor;
    juce::Label rgbLabel { {}, "RGB" };
    juce::TextEditor redEditor;
    juce::TextEditor greenEditor;
    juce::TextEditor blueEditor;

    juce::TextButton resetButton { "Reset" };
    juce::TextButton deleteButton { "Delete" };
    juce::TextButton cancelButton { "Cancel" };
    juce::TextButton okButton { "OK" };

    juce::ToggleButton liveMixButton { "Live colour mix (follows channel levels)" };
    juce::StringArray otherGroupNames;

    juce::ComponentDragger dragger;
    juce::ComponentBoundsConstrainer constrainer;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ColourEditorDialog)
};
