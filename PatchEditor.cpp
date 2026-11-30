#include "PatchEditor.h"

PatchEditor::PatchEditor (PatchData& patchData) : patch (patchData)
{
    labelEditor.setMultiLine (false);
    labelEditor.setTooltip ("Label shown above the fader");
    fixtureEditor.setMultiLine (false);
    fixtureEditor.setTooltip ("Fixture or device name");
    groupEditor.setMultiLine (false);
    groupEditor.setTooltip ("Fixture group");
    notesEditor.setMultiLine (true);
    notesEditor.setReturnKeyStartsNewLine (true);
    notesEditor.setTooltip ("Notes");

    colourBox.addItemList (PatchData::getColourNames(), 1);
    colourBox.setSelectedId (1, juce::dontSendNotification);

    addAndMakeVisible (labelEditor);
    addAndMakeVisible (fixtureEditor);
    addAndMakeVisible (groupEditor);
    addAndMakeVisible (notesEditor);
    addAndMakeVisible (colourBox);
    addAndMakeVisible (applyButton);
    addAndMakeVisible (clearButton);
    addAndMakeVisible (closeButton);
    addAndMakeVisible (exportButton);
    addAndMakeVisible (importButton);

    applyButton.addListener (this);
    clearButton.addListener (this);
    closeButton.addListener (this);
    exportButton.addListener (this);
    importButton.addListener (this);

    setSize (360, 360);
    loadFields();
}

PatchEditor::~PatchEditor()
{
    applyButton.removeListener (this);
    clearButton.removeListener (this);
    closeButton.removeListener (this);
    exportButton.removeListener (this);
    importButton.removeListener (this);
}

void PatchEditor::setChannel (int newChannel)
{
    channel = juce::jlimit (1, PatchData::numChannels, newChannel);
    loadFields();
    repaint();
}

void PatchEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (28, 28, 30).withAlpha (0.96f));
    g.setColour (juce::Colours::white.withAlpha (0.35f));
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1.0f), 6.0f, 1.0f);

    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions { 18.0f, juce::Font::bold });
    g.drawFittedText ("Patch - Channel " + juce::String (channel),
                      8, 8, getWidth() - 16, 28,
                      juce::Justification::centredLeft, 1);
}

void PatchEditor::resized()
{
    constexpr int labelWidth = 78;
    constexpr int rowHeight = 26;
    constexpr int padding = 10;

    auto area = getLocalBounds().reduced (padding);
    area.removeFromTop (32);

    auto row = area.removeFromTop (rowHeight);
    labelEditor.setBounds (row.removeFromLeft (getWidth() - padding * 2 - labelWidth - padding));
    row.removeFromLeft (padding);
    colourBox.setBounds (row);

    area.removeFromTop (6);
    fixtureEditor.setBounds (area.removeFromTop (rowHeight));
    area.removeFromTop (6);
    groupEditor.setBounds (area.removeFromTop (rowHeight));
    area.removeFromTop (6);
    notesEditor.setBounds (area.removeFromTop (110));

    auto buttons = area.removeFromBottom (30);
    const int buttonWidth = (buttons.getWidth() - padding * 2) / 3;
    applyButton.setBounds (buttons.removeFromLeft (buttonWidth));
    buttons.removeFromLeft (padding);
    clearButton.setBounds (buttons.removeFromLeft (buttonWidth));
    buttons.removeFromLeft (padding);
    closeButton.setBounds (buttons);

    area.removeFromBottom (6);
    auto fileButtons = area.removeFromBottom (30);
    const int fileButtonWidth = (fileButtons.getWidth() - padding) / 2;
    exportButton.setBounds (fileButtons.removeFromLeft (fileButtonWidth));
    fileButtons.removeFromLeft (padding);
    importButton.setBounds (fileButtons);
}

void PatchEditor::buttonClicked (juce::Button* button)
{
    if (button == &applyButton)
    {
        commit();
    }
    else if (button == &clearButton)
    {
        patch.clearChannel (channel);
        loadFields();

        if (auto* parent = getParentComponent())
            parent->repaint();
    }
    else if (button == &closeButton)
    {
        setVisible (false);
    }
    else if (button == &exportButton)
    {
        exportJson();
    }
    else if (button == &importButton)
    {
        importJson();
    }
}

void PatchEditor::loadFields()
{
    const auto info = patch.getChannel (channel);

    labelEditor.setText (info.label, false);
    fixtureEditor.setText (info.fixture, false);
    groupEditor.setText (info.group, false);
    notesEditor.setText (info.notes, false);

    const auto hexes = PatchData::getColourHexes();
    int selectedId = 1;

    for (int i = 1; i < hexes.size(); ++i)
    {
        if (hexes[i] == info.colour)
        {
            selectedId = i + 1;
            break;
        }
    }

    colourBox.setSelectedId (selectedId, juce::dontSendNotification);
}

void PatchEditor::commit()
{
    PatchData::ChannelInfo info;
    info.label = labelEditor.getText().trim();
    info.fixture = fixtureEditor.getText().trim();
    info.group = groupEditor.getText().trim();
    info.notes = notesEditor.getText().trim();

    const auto hexes = PatchData::getColourHexes();
    const int selected = colourBox.getSelectedId();

    if (selected > 1 && selected <= hexes.size())
        info.colour = hexes[selected - 1];

    patch.setChannel (channel, info);

    if (auto* parent = getParentComponent())
        parent->repaint();
}

void PatchEditor::exportJson()
{
    fileChooser = std::make_unique<juce::FileChooser> (
        "Export patch as JSON",
        juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
            .getChildFile ("garage-lights-patch.json"),
        "*.json");

    const juce::Component::SafePointer<PatchEditor> safeThis (this);

    fileChooser->launchAsync (juce::FileBrowserComponent::saveMode
                                | juce::FileBrowserComponent::canSelectFiles
                                | juce::FileBrowserComponent::warnAboutOverwriting,
        [safeThis] (const juce::FileChooser& chooser)
        {
            if (safeThis == nullptr)
                return;

            auto file = chooser.getResult();

            if (file == juce::File())
                return;

            if (! file.hasFileExtension ("json"))
                file = file.withFileExtension ("json");

            if (! file.replaceWithText (safeThis->patch.toJson()))
            {
                juce::AlertWindow::showMessageBoxAsync (
                    juce::MessageBoxIconType::WarningIcon,
                    "Export failed",
                    "Could not write:\n" + file.getFullPathName());
            }
        });
}

void PatchEditor::importJson()
{
    fileChooser = std::make_unique<juce::FileChooser> (
        "Import patch JSON",
        juce::File::getSpecialLocation (juce::File::userDocumentsDirectory),
        "*.json");

    const juce::Component::SafePointer<PatchEditor> safeThis (this);

    fileChooser->launchAsync (juce::FileBrowserComponent::openMode
                                | juce::FileBrowserComponent::canSelectFiles,
        [safeThis] (const juce::FileChooser& chooser)
        {
            if (safeThis == nullptr)
                return;

            const auto file = chooser.getResult();

            if (! file.existsAsFile())
                return;

            if (! safeThis->patch.fromJson (file.loadFileAsString()))
            {
                juce::AlertWindow::showMessageBoxAsync (
                    juce::MessageBoxIconType::WarningIcon,
                    "Import failed",
                    "The selected file is not a Garage Lights patch JSON file.");
                return;
            }

            safeThis->loadFields();

            if (auto* parent = safeThis->getParentComponent())
                parent->repaint();
        });
}
