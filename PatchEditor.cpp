#include "PatchEditor.h"

#include "ColourUtils.h"

namespace
{
    constexpr int rowHeight = 26;
    constexpr int rowGap = 6;
    constexpr int groupBoxWidth = 140;

    void configureEditor (juce::TextEditor& editor, bool multiLine,
                          const juce::String& placeholder)
    {
        editor.setMultiLine (multiLine);
        editor.setReturnKeyStartsNewLine (multiLine);
        editor.setFont (juce::FontOptions { 15.0f });
        editor.setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff2A0A0A));
        editor.setColour (juce::TextEditor::textColourId, juce::Colours::white);
        editor.setColour (juce::TextEditor::outlineColourId, juce::Colours::white.withAlpha (0.18f));
        editor.setColour (juce::TextEditor::highlightColourId, juce::Colour (0xff960019));
        editor.setTextToShowWhenEmpty (placeholder, juce::Colours::white.withAlpha (0.35f));
    }

    void configureBox (juce::ComboBox& box)
    {
        box.setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff2A0A0A));
        box.setColour (juce::ComboBox::textColourId, juce::Colours::white);
        box.setColour (juce::ComboBox::outlineColourId, juce::Colours::white.withAlpha (0.2f));
        box.setColour (juce::ComboBox::arrowColourId, juce::Colours::white.withAlpha (0.7f));
    }
}

PatchEditor::PatchEditor (PatchData& patchData,
                          ColourRequest colourRequestToUse,
                          std::function<void()> patchChanged)
    : patch (patchData),
      colourRequest (std::move (colourRequestToUse)),
      onPatchChanged (std::move (patchChanged))
{
    configureEditor (labelEditor, false, "e.g. Color, Fog");
    configureEditor (fixtureEditor, false, "e.g. PAR 64");
    configureEditor (groupEditor, false, "Group Name");
    configureEditor (notesEditor, true, "Notes for this channel...");

    configureBox (colourBox);
    colourBox.addItemList (PatchData::getColourNames(), 1);
    colourBox.setSelectedId (1, juce::dontSendNotification);
    colourBox.setTooltip ("Quick colour from the patch palette");
    colourBox.onChange = [this]
    {
        if (updatingFields)
            return;

        const auto hexes = PatchData::getColourHexes();
        const auto selected = colourBox.getSelectedId();

        colourHex = (selected > 1 && selected <= hexes.size())
                      ? hexes[selected - 1]
                      : juce::String();

        updateColourButton();

        if (colourHex.isEmpty())
        {
            auto info = patch.getChannel (channel);
            info.colour.clear();
            patch.setChannel (channel, info);

            if (onPatchChanged != nullptr)
                onPatchChanged();
        }
        else
        {
            applyColour (ColourUtils::fromHex (colourHex, juce::Colours::white));
        }
    };

    configureBox (fixtureBox);
    fixtureBox.setTooltip ("Pick a fixture already used in the patch");
    fixtureBox.onChange = [this]
    {
        if (updatingFields)
            return;

        fixtureEditor.setText (fixtureBox.getText().trim(), false);
    };

    configureBox (groupBox);
    groupBox.setTooltip ("Pick an existing group");
    groupBox.onChange = [this]
    {
        if (updatingFields)
            return;

        const auto name = groupBox.getText().trim();
        groupEditor.setText (name, false);
    };

    addAndMakeVisible (labelEditor);
    addAndMakeVisible (fixtureEditor);
    addAndMakeVisible (groupEditor);
    addAndMakeVisible (fixtureBox);
    addAndMakeVisible (groupBox);
    addAndMakeVisible (notesEditor);
    addAndMakeVisible (colourBox);
    addAndMakeVisible (colourButton);
    addAndMakeVisible (clearButton);
    addAndMakeVisible (cancelButton);
    addAndMakeVisible (applyButton);

    colourButton.setTooltip ("Choose the colour for the title and brightness bar");
    colourButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff960019));
    colourButton.setColour (juce::TextButton::textColourOffId, juce::Colours::white);

    for (auto* button : { &clearButton, &cancelButton, &applyButton })
    {
        button->setColour (juce::TextButton::buttonColourId, juce::Colour (0xff3A0D0D));
        button->setColour (juce::TextButton::textColourOffId, juce::Colour (0xffD8BEBE));
    }

    colourButton.addListener (this);
    clearButton.addListener (this);
    cancelButton.addListener (this);
    applyButton.addListener (this);

    setSize (440, 400);
    loadFields();
}

PatchEditor::~PatchEditor()
{
    colourButton.removeListener (this);
    clearButton.removeListener (this);
    cancelButton.removeListener (this);
    applyButton.removeListener (this);
}

void PatchEditor::setChannel (int newChannel)
{
    channel = juce::jlimit (1, PatchData::numChannels, newChannel);
    loadFields();
    repaint();
}

void PatchEditor::paint (juce::Graphics& g)
{
    g.setColour (juce::Colour (0xff220707).withAlpha (0.98f));
    g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (1.0f), 8.0f);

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

    labelEditor.setBounds (area.removeFromTop (rowHeight));
    area.removeFromTop (rowGap);
    auto fixtureRow = area.removeFromTop (rowHeight);
    fixtureEditor.setBounds (fixtureRow.removeFromLeft (fixtureRow.getWidth()
                                                        - groupBoxWidth - 8));
    fixtureRow.removeFromLeft (8);
    fixtureBox.setBounds (fixtureRow);

    area.removeFromTop (rowGap);

    auto groupRow = area.removeFromTop (rowHeight);
    groupEditor.setBounds (groupRow.removeFromLeft (groupRow.getWidth()
                                                    - groupBoxWidth - 8));
    groupRow.removeFromLeft (8);
    groupBox.setBounds (groupRow);

    area.removeFromTop (rowGap);
    notesEditor.setBounds (area.removeFromTop (104));

    area.removeFromTop (rowGap);
    auto colourRow = area.removeFromTop (rowHeight);
    const auto paletteWidth = 156;
    colourButton.setBounds (colourRow.removeFromLeft (colourRow.getWidth()
                                                      - paletteWidth - 8));
    colourRow.removeFromLeft (8);
    colourBox.setBounds (colourRow);

    auto buttons = area.removeFromBottom (30);
    const auto buttonWidth = (buttons.getWidth() - 16) / 3;
    clearButton.setBounds (buttons.removeFromLeft (buttonWidth));
    buttons.removeFromLeft (8);
    cancelButton.setBounds (buttons.removeFromLeft (buttonWidth));
    buttons.removeFromLeft (8);
    applyButton.setBounds (buttons);
}

void PatchEditor::buttonClicked (juce::Button* button)
{
    if (button == &applyButton)
    {
        commit();
        setVisible (false);
    }
    else if (button == &cancelButton)
    {
        loadFields();
        setVisible (false);
    }
    else if (button == &clearButton)
    {
        clearFields();
    }
    else if (button == &colourButton)
    {
        if (colourRequest == nullptr)
            return;

        const auto initial = colourHex.isEmpty()
                               ? juce::Colours::white
                               : ColourUtils::fromHex (colourHex, juce::Colours::white);

        juce::Component::SafePointer<PatchEditor> safeThis (this);

        colourRequest ("Patch colour", initial, juce::Colours::white,
                       [safeThis] (juce::Colour colour) mutable
                       {
                           if (safeThis == nullptr)
                               return;

                           safeThis->colourHex = ColourUtils::toHex (colour);
                           safeThis->updateColourButton();
                           safeThis->applyColour (colour);
                       });
    }
}

void PatchEditor::loadFields()
{
    const juce::ScopedValueSetter<bool> guard (updatingFields, true);
    const auto info = patch.getChannel (channel);

    labelEditor.setText (info.label, false);
    fixtureEditor.setText (info.fixture, false);
    groupEditor.setText (info.group, false);
    notesEditor.setText (info.notes, false);

    colourHex = info.colour;

    refreshFixtureBox();
    refreshGroupBox();

    const auto hexes = PatchData::getColourHexes();
    int selectedId = 1;

    for (int i = 1; i < hexes.size(); ++i)
    {
        if (hexes[i] == colourHex)
        {
            selectedId = i + 1;
            break;
        }
    }

    colourBox.setSelectedId (selectedId, juce::dontSendNotification);
    updateColourButton();
}

void PatchEditor::refreshGroupBox()
{
    const juce::ScopedValueSetter<bool> guard (updatingFields, true);
    groupBox.clear (juce::dontSendNotification);

    const auto names = patch.getGroupNames();
    groupBox.addItemList (names, 1);

    const auto current = groupEditor.getText().trim();
    groupBox.setSelectedId (names.indexOf (current) + 1, juce::dontSendNotification);

    if (current.isEmpty())
        groupBox.setText ("", juce::dontSendNotification);
}

void PatchEditor::refreshFixtureBox()
{
    const juce::ScopedValueSetter<bool> guard (updatingFields, true);
    fixtureBox.clear (juce::dontSendNotification);

    const auto names = patch.getFixtureNames();
    fixtureBox.addItemList (names, 1);

    const auto current = fixtureEditor.getText().trim();
    fixtureBox.setSelectedId (names.indexOf (current, true) + 1,
                              juce::dontSendNotification);

    if (current.isEmpty())
        fixtureBox.setText ("", juce::dontSendNotification);
}

void PatchEditor::applyColour (juce::Colour colour)
{
    auto info = patch.getChannel (channel);
    info.colour = ColourUtils::toHex (colour);
    colourHex = info.colour;

    patch.setChannel (channel, info);

    if (onPatchChanged != nullptr)
        onPatchChanged();
}

void PatchEditor::commit()
{
    auto info = patch.getChannel (channel);

    info.label = labelEditor.getText().trim();
    info.fixture = fixtureEditor.getText().trim();
    info.group = groupEditor.getText().trim();
    info.notes = notesEditor.getText().trim();
    info.colour = colourHex;

    patch.setChannel (channel, info);
    patch.pruneEmptyGroups();

    if (onPatchChanged != nullptr)
        onPatchChanged();
}

void PatchEditor::clearFields()
{
    const juce::ScopedValueSetter<bool> guard (updatingFields, true);

    labelEditor.clear();
    fixtureEditor.clear();
    groupEditor.clear();
    notesEditor.clear();
    colourHex.clear();
    colourBox.setSelectedId (1, juce::dontSendNotification);
    fixtureBox.setSelectedId (0, juce::dontSendNotification);
    groupBox.setSelectedId (0, juce::dontSendNotification);
    updateColourButton();
}

void PatchEditor::updateColourButton()
{
    const auto colour = colourHex.isEmpty()
                          ? juce::Colours::white
                          : ColourUtils::fromHex (colourHex, juce::Colours::white);

    colourButton.setColour (juce::TextButton::buttonColourId, colour.darker (0.45f));
    colourButton.setColour (juce::TextButton::textColourOffId,
                            ColourUtils::readableTextColour (colour.darker (0.45f)));
    colourButton.setButtonText (colourHex.isEmpty() ? "Colour: default"
                                                    : "Colour: " + colourHex);
}
