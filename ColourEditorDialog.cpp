#include "ColourEditorDialog.h"

#include <array>

namespace
{
    void configureColourEditor (juce::TextEditor& editor, int maxCharacters)
    {
        editor.setMultiLine (false);
        editor.setJustification (juce::Justification::centred);
        editor.setInputRestrictions (maxCharacters);
        editor.setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff2A0A0A));
        editor.setColour (juce::TextEditor::textColourId, juce::Colours::white);
        editor.setColour (juce::TextEditor::outlineColourId, juce::Colours::white.withAlpha (0.2f));
        editor.setFont (juce::FontOptions { 15.0f });
    }
}

ColourEditorDialog::ColourEditorDialog()
{
    setOpaque (false);
    setAlwaysOnTop (true);

    selector.addChangeListener (this);
    selector.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    addAndMakeVisible (selector);

    addAndMakeVisible (hexLabel);
    addAndMakeVisible (rgbLabel);
    hexLabel.setFont (juce::FontOptions { 14.0f, juce::Font::bold });
    rgbLabel.setFont (juce::FontOptions { 14.0f, juce::Font::bold });
    hexLabel.setColour (juce::Label::textColourId, juce::Colours::white);
    rgbLabel.setColour (juce::Label::textColourId, juce::Colours::white);

    addChildComponent (nameLabel);
    addChildComponent (nameEditor);
    addChildComponent (backgroundLabel);
    nameLabel.setFont (juce::FontOptions { 14.0f, juce::Font::bold });
    nameLabel.setColour (juce::Label::textColourId, juce::Colours::white);
    backgroundLabel.setFont (juce::FontOptions { 14.0f, juce::Font::bold });
    backgroundLabel.setColour (juce::Label::textColourId,
                               juce::Colours::white.withAlpha (0.85f));

    nameEditor.setMultiLine (false);
    nameEditor.setJustification (juce::Justification::centredLeft);
    nameEditor.setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff2A0A0A));
    nameEditor.setColour (juce::TextEditor::textColourId, juce::Colours::white);
    nameEditor.setColour (juce::TextEditor::outlineColourId,
                          juce::Colours::white.withAlpha (0.2f));
    nameEditor.setFont (juce::FontOptions { 15.0f });
    nameEditor.onTextChange = [this] { updateGroupNameFeedback(); };
    nameEditor.onReturnKey = [this] { accept(); };

    configureColourEditor (hexEditor, 6);
    configureColourEditor (redEditor, 3);
    configureColourEditor (greenEditor, 3);
    configureColourEditor (blueEditor, 3);

    const auto enDash = juce::String::fromUTF8 ("\xe2\x80\x93");
    hexEditor.setTooltip ("Hex colour, e.g. #FF0000");
    redEditor.setTooltip ("Red (0" + enDash + "255)");
    greenEditor.setTooltip ("Green (0" + enDash + "255)");
    blueEditor.setTooltip ("Blue (0" + enDash + "255)");

    const std::array<juce::TextEditor*, 3> components { &redEditor, &greenEditor,
                                                        &blueEditor };

    for (auto* editor : components)
    {
        editor->setInputRestrictions (3, "0123456789");
        addAndMakeVisible (editor);
        editor->onTextChange = [this] { applyRgbFields(); };
    }

    hexEditor.onTextChange = [this] { applyHexField(); };
    addAndMakeVisible (hexEditor);

    addAndMakeVisible (resetButton);
    addChildComponent (deleteButton);
    addAndMakeVisible (cancelButton);
    addAndMakeVisible (okButton);

    resetButton.setTooltip ("Reset to the original colour");
    deleteButton.setTooltip ("Delete this group and ungroup its channels");
    cancelButton.setTooltip ("Close without applying");
    okButton.setTooltip ("Apply this colour and close");

    for (auto* button : { &resetButton, &deleteButton, &cancelButton, &okButton })
    {
        button->setColour (juce::TextButton::buttonColourId, juce::Colour (0xff3A0D0D));
        button->setColour (juce::TextButton::textColourOffId, juce::Colour (0xffD8BEBE));
        button->setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    okButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff960019));
    okButton.setColour (juce::TextButton::textColourOffId, juce::Colours::white);

    addChildComponent (liveMixButton);
    liveMixButton.setColour (juce::ToggleButton::textColourId, juce::Colours::white);
    liveMixButton.setColour (juce::ToggleButton::tickColourId, juce::Colour (0xff960019));
    liveMixButton.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    liveMixButton.setTooltip ("Background follows the channel levels (solo/mute "
                              "included); off uses the colour above.");

    resetButton.onClick = [this]
    {
        selector.setCurrentColour (fallback, juce::sendNotification);
    };

    deleteButton.onClick = [this]
    {
        setVisible (false);

        if (onDelete != nullptr)
            onDelete();
    };

    cancelButton.onClick = [this] { setVisible (false); };
    okButton.onClick = [this] { accept(); };

    updateEditorColours();
}

ColourEditorDialog::~ColourEditorDialog()
{
    selector.removeChangeListener (this);
}

void ColourEditorDialog::open (const juce::String& headingText,
                               juce::Colour initialColour,
                               juce::Colour fallbackColour,
                               AcceptCallback callback)
{
    heading = headingText;
    fallback = fallbackColour;
    onAccept = std::move (callback);
    onGroupAccept = nullptr;
    onDelete = nullptr;
    groupMode = false;
    liveMixButton.setVisible (false);
    nameLabel.setVisible (false);
    nameEditor.setVisible (false);
    backgroundLabel.setVisible (false);
    deleteButton.setVisible (false);
    okButton.setEnabled (true);
    okButton.setAlpha (1.0f);
    okButton.setTooltip ("Apply this colour and close");

    selector.setCurrentColour (initialColour, juce::dontSendNotification);
    updateFieldsFromColour();
    setSize (380, 430);
    resized();
    setVisible (true);
    toFront (true);
    repaint();
}

void ColourEditorDialog::openGroup (const juce::String& headingText,
                                    const juce::String& groupName,
                                    juce::Colour initialColour,
                                    juce::Colour fallbackColour,
                                    bool liveMix,
                                    const juce::StringArray& otherNames,
                                    GroupAcceptCallback callback,
                                    DeleteCallback deleteCallback)
{
    heading = headingText;
    fallback = fallbackColour;
    onAccept = nullptr;
    onGroupAccept = std::move (callback);
    onDelete = std::move (deleteCallback);
    groupMode = true;
    otherGroupNames = otherNames;
    liveMixButton.setToggleState (liveMix, juce::dontSendNotification);
    liveMixButton.setVisible (true);
    nameLabel.setVisible (true);
    nameEditor.setVisible (true);
    backgroundLabel.setVisible (true);
    deleteButton.setVisible (true);
    nameEditor.setText (groupName, false);
    updateGroupNameFeedback();
    okButton.setTooltip ("Apply the group name and colour and close");

    selector.setCurrentColour (initialColour, juce::dontSendNotification);
    updateFieldsFromColour();
    setSize (380, 460);
    resized();
    setVisible (true);
    toFront (true);
    repaint();
}

void ColourEditorDialog::paint (juce::Graphics& g)
{
    g.setColour (juce::Colour (0xff220707).withAlpha (0.98f));
    g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (1.0f), 8.0f);

    g.setColour (juce::Colours::white.withAlpha (0.35f));
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1.0f), 8.0f, 1.0f);

    // Group the colour settings on the same dark-red surface as the main view.
    if (groupMode && backgroundLabel.isVisible())
    {
        auto panel = backgroundLabel.getBounds()
                         .getUnion (selector.getBounds())
                         .getUnion (hexEditor.getBounds())
                         .getUnion (redEditor.getBounds())
                         .getUnion (blueEditor.getBounds())
                         .getUnion (liveMixButton.getBounds())
                         .expanded (8, 6)
                         .toFloat();

        g.setColour (juce::Colour (0xff320A0A));
        g.fillRoundedRectangle (panel, 6.0f);
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.drawRoundedRectangle (panel, 6.0f, 1.0f);
    }

    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions { 18.0f, juce::Font::bold });
    g.drawFittedText (heading, 14, 8, getWidth() - 28, 26,
                      juce::Justification::centredLeft, 1);
}

void ColourEditorDialog::mouseDown (const juce::MouseEvent& event)
{
    // Drag the overlay by its header.
    if (event.y < 34)
        dragger.startDraggingComponent (this, event);
}

void ColourEditorDialog::mouseMove (const juce::MouseEvent& event)
{
    setMouseCursor (event.y < 34 ? juce::MouseCursor::DraggingHandCursor
                                 : juce::MouseCursor::NormalCursor);
}

void ColourEditorDialog::mouseDrag (const juce::MouseEvent& event)
{
    dragger.dragComponent (this, event, &constrainer);
}

void ColourEditorDialog::mouseExit (const juce::MouseEvent&)
{
    setMouseCursor (juce::MouseCursor::NormalCursor);
}

void ColourEditorDialog::resized()
{
    auto area = getLocalBounds().reduced (14);
    area.removeFromTop (30);

    if (groupMode)
    {
        auto nameRow = area.removeFromTop (28);
        nameLabel.setBounds (nameRow.removeFromLeft (52));
        nameEditor.setBounds (nameRow);
        area.removeFromTop (8);

        backgroundLabel.setBounds (area.removeFromTop (20));
        area.removeFromTop (6);
        selector.setBounds (area.removeFromTop (190));
        area.removeFromTop (10);
    }
    else
    {
        selector.setBounds (area.removeFromTop (238));
        area.removeFromTop (10);
    }

    auto hexRow = area.removeFromTop (28);
    hexLabel.setBounds (hexRow.removeFromLeft (44));
    hexEditor.setBounds (hexRow.removeFromLeft (120));
    hexRow.removeFromLeft (12);
    rgbLabel.setBounds (hexRow.removeFromLeft (52));

    area.removeFromTop (8);

    auto rgbRow = area.removeFromTop (28);
    constexpr int fieldWidth = 52;
    redEditor.setBounds (rgbRow.removeFromLeft (fieldWidth));
    rgbRow.removeFromLeft (6);
    greenEditor.setBounds (rgbRow.removeFromLeft (fieldWidth));
    rgbRow.removeFromLeft (6);
    blueEditor.setBounds (rgbRow.removeFromLeft (fieldWidth));

    auto buttonRow = area.removeFromBottom (32);

    if (groupMode)
    {
        const auto buttonWidth = 76;
        resetButton.setBounds (buttonRow.removeFromLeft (buttonWidth));
        buttonRow.removeFromLeft (8);
        deleteButton.setBounds (buttonRow.removeFromLeft (buttonWidth));
        okButton.setBounds (buttonRow.removeFromRight (buttonWidth));
        buttonRow.removeFromRight (8);
        cancelButton.setBounds (buttonRow.removeFromRight (buttonWidth));
    }
    else
    {
        resetButton.setBounds (buttonRow.removeFromLeft (84));
        okButton.setBounds (buttonRow.removeFromRight (84));
        buttonRow.removeFromRight (8);
        cancelButton.setBounds (buttonRow.removeFromRight (84));
    }

    if (groupMode)
        liveMixButton.setBounds (area.removeFromTop (26).withTrimmedTop (10));
}

void ColourEditorDialog::changeListenerCallback (juce::ChangeBroadcaster* source)
{
    if (source == &selector && ! updatingFields)
    {
        updateFieldsFromColour();
        repaint();
    }
}

void ColourEditorDialog::updateFieldsFromColour()
{
    const juce::ScopedValueSetter<bool> guard (updatingFields, true);
    const auto colour = selector.getCurrentColour();

    hexEditor.setText (ColourUtils::toHex (colour), false);
    redEditor.setText (juce::String (static_cast<int> (colour.getRed())), false);
    greenEditor.setText (juce::String (static_cast<int> (colour.getGreen())), false);
    blueEditor.setText (juce::String (static_cast<int> (colour.getBlue())), false);
}

void ColourEditorDialog::applyHexField()
{
    if (updatingFields)
        return;

    const auto normalised = PatchData::normaliseColourHex (hexEditor.getText());

    if (normalised.isEmpty())
        return;

    selector.setCurrentColour (ColourUtils::fromHex (normalised), juce::sendNotification);
}

void ColourEditorDialog::applyRgbFields()
{
    if (updatingFields)
        return;

    const auto parse = [] (juce::TextEditor& editor)
    {
        return juce::jlimit (0, 255, editor.getText().getIntValue());
    };

    const auto colour = juce::Colour::fromRGB (
        static_cast<juce::uint8> (parse (redEditor)),
        static_cast<juce::uint8> (parse (greenEditor)),
        static_cast<juce::uint8> (parse (blueEditor)));

    selector.setCurrentColour (colour, juce::sendNotification);
}

void ColourEditorDialog::accept()
{
    if (groupMode && ! isGroupNameValid())
        return;

    const auto colour = selector.getCurrentColour();
    const auto liveMix = liveMixButton.getToggleState();
    const auto name = nameEditor.getText().trim();
    setVisible (false);

    if (groupMode)
    {
        if (onGroupAccept != nullptr)
            onGroupAccept (name, colour, liveMix);

        return;
    }

    if (onAccept != nullptr)
        onAccept (colour);
}

bool ColourEditorDialog::isGroupNameValid() const
{
    const auto name = nameEditor.getText().trim();
    return name.isNotEmpty() && ! otherGroupNames.contains (name);
}

void ColourEditorDialog::updateGroupNameFeedback()
{
    if (! groupMode)
        return;

    const auto name = nameEditor.getText().trim();
    const auto valid = isGroupNameValid();

    nameEditor.setColour (juce::TextEditor::outlineColourId,
                          valid ? juce::Colours::white.withAlpha (0.2f)
                                : juce::Colour (0xff960019));
    nameEditor.repaint();

    if (name.isEmpty())
        nameEditor.setTooltip ("Enter a group name");
    else if (! valid)
        nameEditor.setTooltip ("A group with this name already exists");
    else
        nameEditor.setTooltip ({});

    okButton.setEnabled (valid);
    okButton.setAlpha (valid ? 1.0f : 0.4f);
}

void ColourEditorDialog::updateEditorColours()
{
    for (auto* editor : { &hexEditor, &redEditor, &greenEditor, &blueEditor })
        editor->setFont (juce::FontOptions { 15.0f });
}
