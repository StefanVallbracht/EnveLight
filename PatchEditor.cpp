#include "PatchEditor.h"

#include "ColourUtils.h"

namespace
{
    constexpr int rowHeight = 26;
    constexpr int rowGap = 6;

    void configureEditor (juce::TextEditor& editor, bool multiLine,
                          const juce::String& placeholder)
    {
        editor.setMultiLine (multiLine);
        editor.setReturnKeyStartsNewLine (multiLine);
        editor.setFont (juce::FontOptions { 15.0f });
        editor.setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff202022));
        editor.setColour (juce::TextEditor::textColourId, juce::Colours::white);
        editor.setColour (juce::TextEditor::outlineColourId, juce::Colours::white.withAlpha (0.18f));
        editor.setColour (juce::TextEditor::highlightColourId, juce::Colour (0xff446CB3));
        editor.setTextToShowWhenEmpty (placeholder, juce::Colours::white.withAlpha (0.35f));
    }
}

PatchEditor::PatchEditor (PatchData& patchData,
                          ColourRequest colourRequestToUse,
                          std::function<void()> patchChanged)
    : patch (patchData),
      colourRequest (std::move (colourRequestToUse)),
      onPatchChanged (std::move (patchChanged))
{
    configureEditor (labelEditor, false, "e.g. Front left");
    configureEditor (fixtureEditor, false, "e.g. PAR 64");
    configureEditor (groupEditor, false, "e.g. Front truss");
    configureEditor (notesEditor, true, "Notes for this channel...");

    colourBox.addItemList (PatchData::getColourNames(), 1);
    colourBox.setSelectedId (1, juce::dontSendNotification);
    colourBox.setTooltip ("Quick title colour from the patch palette");
    colourBox.onChange = [this]
    {
        if (updatingFields)
            return;

        const auto hexes = PatchData::getColourHexes();
        const auto selected = colourBox.getSelectedId();

        titleHex = (selected > 1 && selected <= hexes.size())
                     ? hexes[selected - 1]
                     : juce::String();

        updateColourButtons();
    };

    addAndMakeVisible (labelEditor);
    addAndMakeVisible (fixtureEditor);
    addAndMakeVisible (groupEditor);
    addAndMakeVisible (notesEditor);
    addAndMakeVisible (colourBox);
    addAndMakeVisible (titleColourButton);
    addAndMakeVisible (outlineColourButton);
    addAndMakeVisible (applyButton);
    addAndMakeVisible (clearButton);
    addAndMakeVisible (closeButton);

    titleColourButton.setTooltip ("Choose any title colour with hex and RGBA input");
    outlineColourButton.setTooltip ("Choose the colour of the brightness bar frame");

    titleColourButton.addListener (this);
    outlineColourButton.addListener (this);
    applyButton.addListener (this);
    clearButton.addListener (this);
    closeButton.addListener (this);

    setSize (420, 396);
    loadFields();
}

PatchEditor::~PatchEditor()
{
    titleColourButton.removeListener (this);
    outlineColourButton.removeListener (this);
    applyButton.removeListener (this);
    clearButton.removeListener (this);
    closeButton.removeListener (this);
}

void PatchEditor::setChannel (int newChannel)
{
    channel = juce::jlimit (1, PatchData::numChannels, newChannel);
    loadFields();
    repaint();
}

void PatchEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (28, 28, 30).withAlpha (0.98f));
    g.setColour (juce::Colours::white.withAlpha (0.35f));
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1.0f), 8.0f, 1.0f);

    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions { 18.0f, juce::Font::bold });
    g.drawFittedText ("Patch - Channel " + juce::String (channel),
                      14, 8, getWidth() - 28, 26,
                      juce::Justification::centredLeft, 1);
}

void PatchEditor::resized()
{
    auto area = getLocalBounds().reduced (14);
    area.removeFromTop (32);

    auto labelRow = area.removeFromTop (rowHeight);
    const auto colourWidth = 116;
    labelEditor.setBounds (labelRow.removeFromLeft (labelRow.getWidth() - colourWidth - 8));
    labelRow.removeFromLeft (8);
    colourBox.setBounds (labelRow);

    area.removeFromTop (rowGap);
    fixtureEditor.setBounds (area.removeFromTop (rowHeight));
    area.removeFromTop (rowGap);
    groupEditor.setBounds (area.removeFromTop (rowHeight));
    area.removeFromTop (rowGap);
    notesEditor.setBounds (area.removeFromTop (104));

    area.removeFromTop (rowGap);
    auto colourRow = area.removeFromTop (rowHeight);
    const auto half = (colourRow.getWidth() - 8) / 2;
    titleColourButton.setBounds (colourRow.removeFromLeft (half));
    colourRow.removeFromLeft (8);
    outlineColourButton.setBounds (colourRow.removeFromLeft (half));

    auto buttons = area.removeFromBottom (30);
    const auto buttonWidth = (buttons.getWidth() - 16) / 3;
    applyButton.setBounds (buttons.removeFromLeft (buttonWidth));
    buttons.removeFromLeft (8);
    clearButton.setBounds (buttons.removeFromLeft (buttonWidth));
    buttons.removeFromLeft (8);
    closeButton.setBounds (buttons);
}

void PatchEditor::buttonClicked (juce::Button* button)
{
    if (button == &applyButton)
        commit();
    else if (button == &clearButton)
        clearCurrent();
    else if (button == &closeButton)
        setVisible (false);
    else if (button == &titleColourButton)
        chooseTitleColour();
    else if (button == &outlineColourButton)
        chooseOutlineColour();
}

void PatchEditor::loadFields()
{
    const juce::ScopedValueSetter<bool> guard (updatingFields, true);
    const auto info = patch.getChannel (channel);

    labelEditor.setText (info.label, false);
    fixtureEditor.setText (info.fixture, false);
    groupEditor.setText (info.group, false);
    notesEditor.setText (info.notes, false);

    titleHex = info.colour;
    outlineHex = info.outlineColour;

    const auto hexes = PatchData::getColourHexes();
    int selectedId = 1;

    for (int i = 1; i < hexes.size(); ++i)
    {
        if (hexes[i] == titleHex)
        {
            selectedId = i + 1;
            break;
        }
    }

    colourBox.setSelectedId (selectedId, juce::dontSendNotification);
    updateColourButtons();
}

void PatchEditor::commit()
{
    auto info = patch.getChannel (channel);

    info.label = labelEditor.getText().trim();
    info.fixture = fixtureEditor.getText().trim();
    info.group = groupEditor.getText().trim();
    info.notes = notesEditor.getText().trim();
    info.colour = titleHex;
    info.outlineColour = outlineHex;

    patch.setChannel (channel, info);

    if (onPatchChanged != nullptr)
        onPatchChanged();
}

void PatchEditor::clearCurrent()
{
    patch.clearChannel (channel);

    if (onPatchChanged != nullptr)
        onPatchChanged();

    loadFields();
}

void PatchEditor::updateColourButtons()
{
    const auto titleColour = titleHex.isEmpty()
                               ? juce::Colours::white
                               : ColourUtils::fromHex (titleHex, juce::Colours::white);
    const auto outlineColour = outlineHex.isEmpty()
                                 ? juce::Colours::white.withAlpha (0.55f)
                                 : ColourUtils::fromHex (outlineHex,
                                                         juce::Colours::white.withAlpha (0.55f));

    titleColourButton.setColour (juce::TextButton::buttonColourId, titleColour.darker (0.55f));
    titleColourButton.setColour (juce::TextButton::textColourOffId,
                                 ColourUtils::readableTextColour (titleColour.darker (0.55f)));
    titleColourButton.setButtonText (titleHex.isEmpty() ? "Title: default" : "Title: " + titleHex);

    outlineColourButton.setColour (juce::TextButton::buttonColourId, outlineColour.darker (0.6f));
    outlineColourButton.setColour (juce::TextButton::textColourOffId,
                                   ColourUtils::readableTextColour (outlineColour.darker (0.6f)));
    outlineColourButton.setButtonText (outlineHex.isEmpty() ? "Outline: default"
                                                           : "Outline: " + outlineHex);
}

void PatchEditor::chooseTitleColour()
{
    if (colourRequest == nullptr)
        return;

    const auto initial = titleHex.isEmpty() ? juce::Colours::white
                                            : ColourUtils::fromHex (titleHex, juce::Colours::white);

    juce::Component::SafePointer<PatchEditor> safeThis (this);

    colourRequest ("Title colour", initial, juce::Colours::white,
                   [safeThis] (juce::Colour colour) mutable
                   {
                       if (safeThis == nullptr)
                           return;

                       safeThis->titleHex = ColourUtils::toHex (colour);
                       safeThis->updateColourButtons();
                       safeThis->commit();
                   });
}

void PatchEditor::chooseOutlineColour()
{
    if (colourRequest == nullptr)
        return;

    const auto initial = outlineHex.isEmpty()
                           ? juce::Colours::white.withAlpha (0.55f)
                           : ColourUtils::fromHex (outlineHex,
                                                   juce::Colours::white.withAlpha (0.55f));

    juce::Component::SafePointer<PatchEditor> safeThis (this);

    colourRequest ("Brightness bar outline", initial, juce::Colours::white,
                   [safeThis] (juce::Colour colour) mutable
                   {
                       if (safeThis == nullptr)
                           return;

                       safeThis->outlineHex = ColourUtils::toHex (colour);
                       safeThis->updateColourButtons();
                       safeThis->commit();
                   });
}
