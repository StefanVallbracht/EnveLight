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
    addAndMakeVisible (selector);

    addAndMakeVisible (hexLabel);
    addAndMakeVisible (rgbaLabel);
    hexLabel.setFont (juce::FontOptions { 14.0f, juce::Font::bold });
    rgbaLabel.setFont (juce::FontOptions { 14.0f, juce::Font::bold });
    hexLabel.setColour (juce::Label::textColourId, juce::Colours::white);
    rgbaLabel.setColour (juce::Label::textColourId, juce::Colours::white);

    configureColourEditor (hexEditor, 8);
    configureColourEditor (redEditor, 3);
    configureColourEditor (greenEditor, 3);
    configureColourEditor (blueEditor, 3);
    configureColourEditor (alphaEditor, 3);

    const auto enDash = juce::String::fromUTF8 ("\xe2\x80\x93");
    hexEditor.setTooltip ("Hex colour, e.g. #FF0000 or #FF0000FF");
    redEditor.setTooltip ("Red (0" + enDash + "255)");
    greenEditor.setTooltip ("Green (0" + enDash + "255)");
    blueEditor.setTooltip ("Blue (0" + enDash + "255)");
    alphaEditor.setTooltip ("Alpha (0" + enDash + "255)");

    const std::array<juce::TextEditor*, 4> components { &redEditor, &greenEditor,
                                                        &blueEditor, &alphaEditor };

    for (auto* editor : components)
    {
        editor->setInputRestrictions (3, "0123456789");
        addAndMakeVisible (editor);
        editor->onTextChange = [this] { applyRgbaFields(); };
    }

    hexEditor.onTextChange = [this] { applyHexField(); };
    addAndMakeVisible (hexEditor);

    addAndMakeVisible (resetButton);
    addAndMakeVisible (cancelButton);
    addAndMakeVisible (okButton);

    resetButton.setTooltip ("Reset to the original colour");
    cancelButton.setTooltip ("Close without applying");
    okButton.setTooltip ("Apply this colour and close");

    for (auto* button : { &resetButton, &cancelButton })
    {
        button->setColour (juce::TextButton::buttonColourId, juce::Colour (0xff3A0D0D));
        button->setColour (juce::TextButton::textColourOffId, juce::Colour (0xffD8BEBE));
    }

    okButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff960019));
    okButton.setColour (juce::TextButton::textColourOffId, juce::Colours::white);

    addChildComponent (liveMixButton);
    liveMixButton.setColour (juce::ToggleButton::textColourId, juce::Colours::white);
    liveMixButton.setColour (juce::ToggleButton::tickColourId, juce::Colour (0xff960019));
    liveMixButton.setTooltip ("Follow the current channel levels instead of the manual colour");

    resetButton.onClick = [this]
    {
        selector.setCurrentColour (fallback, juce::sendNotification);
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
    groupMode = false;
    liveMixButton.setVisible (false);

    selector.setCurrentColour (initialColour, juce::dontSendNotification);
    updateFieldsFromColour();
    resized();
    setVisible (true);
    toFront (true);
    repaint();
}

void ColourEditorDialog::openGroup (const juce::String& headingText,
                                    juce::Colour initialColour,
                                    juce::Colour fallbackColour,
                                    bool liveMix,
                                    GroupAcceptCallback callback)
{
    heading = headingText;
    fallback = fallbackColour;
    onAccept = nullptr;
    onGroupAccept = std::move (callback);
    groupMode = true;
    liveMixButton.setToggleState (liveMix, juce::dontSendNotification);
    liveMixButton.setVisible (true);

    selector.setCurrentColour (initialColour, juce::dontSendNotification);
    updateFieldsFromColour();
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

    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions { 18.0f, juce::Font::bold });
    g.drawFittedText (heading, 14, 8, getWidth() - 28, 26,
                      juce::Justification::centredLeft, 1);
}

void ColourEditorDialog::resized()
{
    auto area = getLocalBounds().reduced (14);
    area.removeFromTop (30);

    selector.setBounds (area.removeFromTop (groupMode ? 196 : 238));
    area.removeFromTop (10);

    auto hexRow = area.removeFromTop (28);
    hexLabel.setBounds (hexRow.removeFromLeft (44));
    hexEditor.setBounds (hexRow.removeFromLeft (120));
    hexRow.removeFromLeft (12);
    rgbaLabel.setBounds (hexRow.removeFromLeft (52));

    area.removeFromTop (8);

    auto rgbaRow = area.removeFromTop (28);
    constexpr int fieldWidth = 52;
    redEditor.setBounds (rgbaRow.removeFromLeft (fieldWidth));
    rgbaRow.removeFromLeft (6);
    greenEditor.setBounds (rgbaRow.removeFromLeft (fieldWidth));
    rgbaRow.removeFromLeft (6);
    blueEditor.setBounds (rgbaRow.removeFromLeft (fieldWidth));
    rgbaRow.removeFromLeft (6);
    alphaEditor.setBounds (rgbaRow.removeFromLeft (fieldWidth));

    auto buttonRow = area.removeFromBottom (32);
    resetButton.setBounds (buttonRow.removeFromLeft (84));
    okButton.setBounds (buttonRow.removeFromRight (84));
    buttonRow.removeFromRight (8);
    cancelButton.setBounds (buttonRow.removeFromRight (84));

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
    alphaEditor.setText (juce::String (static_cast<int> (colour.getAlpha())), false);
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

void ColourEditorDialog::applyRgbaFields()
{
    if (updatingFields)
        return;

    const auto parse = [] (juce::TextEditor& editor)
    {
        return juce::jlimit (0, 255, editor.getText().getIntValue());
    };

    const auto colour = juce::Colour::fromRGBA (
        static_cast<juce::uint8> (parse (redEditor)),
        static_cast<juce::uint8> (parse (greenEditor)),
        static_cast<juce::uint8> (parse (blueEditor)),
        static_cast<juce::uint8> (parse (alphaEditor)));

    selector.setCurrentColour (colour, juce::sendNotification);
}

void ColourEditorDialog::accept()
{
    const auto colour = selector.getCurrentColour();
    const auto liveMix = liveMixButton.getToggleState();
    setVisible (false);

    if (groupMode)
    {
        if (onGroupAccept != nullptr)
            onGroupAccept (colour, liveMix);

        return;
    }

    if (onAccept != nullptr)
        onAccept (colour);
}

void ColourEditorDialog::updateEditorColours()
{
    for (auto* editor : { &hexEditor, &redEditor, &greenEditor, &blueEditor, &alphaEditor })
        editor->setFont (juce::FontOptions { 15.0f });
}
