#include "PluginEditor.h"

#include <BinaryData.h>

#include "ColourUtils.h"

GarageLightsAudioProcessorEditor::GarageLightsAudioProcessorEditor (
        GarageLightsAudioProcessor& p, juce::AudioProcessorValueTreeState& vts)
    : juce::AudioProcessorEditor (&p),
      processor (p),
      valueTreeState (vts),
      canvas (p, vts),
      patchEditor (p.getPatch(),
                   [this] (const juce::String& heading,
                           juce::Colour initial,
                           juce::Colour fallback,
                           std::function<void (juce::Colour)> onAccept)
                   {
                       showColourDialog (heading, initial, fallback, std::move (onAccept));
                   },
                   [this] { processor.patchChanged(); })
{
    setLookAndFeel (&myLookAndFeel);
    setResizable (true, true);
    setResizeLimits (760, 560, 4096, 4096);
    setSize (910, 760);

    airmanTypeface = juce::Typeface::createSystemTypefaceFor (BinaryData::airman_ttf,
                                                              BinaryData::airman_ttfSize);

    if (airmanTypeface != nullptr)
    {
        const juce::FontOptions options (airmanTypeface);
        gp.fontTitle = juce::Font (options.withHeight (46.0f));
        gp.fontFooter = juce::Font (options.withHeight (18.0f));
    }

    addAndMakeVisible (viewport);
    viewport.setViewedComponent (&canvas, false);
    viewport.setScrollBarsShown (true, true);
    viewport.setScrollBarThickness (12);

    canvas.onOpenPatch = [this] (int channel) { openPatchEditor (channel); };
    canvas.onEditGroupColour = [this] (const juce::String& name) { editGroupColour (name); };

    for (auto* button : { &patchButton, &hideUnpatchedButton, &exportButton, &importButton,
                          &connectUsbButton, &disconnectButton, &blackoutButton })
        addAndMakeVisible (button);

    hideUnpatchedButton.setClickingTogglesState (true);
    hideUnpatchedButton.setTooltip ("Hide channels that have no patch label");
    hideUnpatchedButton.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff446CB3));
    hideUnpatchedButton.setColour (juce::TextButton::textColourOnId, juce::Colours::white);

    blackoutButton.setClickingTogglesState (true);
    blackoutButton.setTooltip ("Send zero to every DMX channel");
    blackoutButton.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffd34b4b));
    blackoutButton.setColour (juce::TextButton::textColourOnId, juce::Colours::white);

    patchButton.onClick = [this] { togglePatchEditor(); };
    hideUnpatchedButton.onClick = [this]
    {
        canvas.setHideUnpatched (hideUnpatchedButton.getToggleState());
    };
    exportButton.onClick = [this] { exportJson(); };
    importButton.onClick = [this] { importJson(); };
    connectUsbButton.onClick = [this]
    {
        auto& usb = processor.getUsbDmxPro();

        if (! usb.isConnected())
        {
            usb.connect();
            connectAttempt = true;
            repaint();
        }
    };
    disconnectButton.onClick = [this]
    {
        processor.getUsbDmxPro().disconnect();
        connectAttempt = false;
        repaint();
    };
    blackoutButton.onClick = [this]
    {
        processor.blackout.store (blackoutButton.getToggleState());
    };

    addChildComponent (patchEditor);
    addChildComponent (colourDialog);
    colourDialog.setSize (380, 430);

    processor.getPatchBroadcaster().addChangeListener (this);

    canvas.rebuild();
    updateConnectionStatus();
    resized();
}

GarageLightsAudioProcessorEditor::~GarageLightsAudioProcessorEditor()
{
    processor.getPatchBroadcaster().removeChangeListener (this);
    setLookAndFeel (nullptr);
}

void GarageLightsAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (gp.windowBackground);

    updateConnectionStatus();

    gp.drawTitle (g, titleArea.reduced (14, 0), "Garage Lights 2");
    gp.drawConsoleText (g, consoleArea, consoleText);
    gp.drawFooter (g, footerArea.reduced (14, 0));
}

void GarageLightsAudioProcessorEditor::resized()
{
    auto area = getLocalBounds();

    titleArea = area.removeFromTop (76);
    toolbarArea = area.removeFromTop (74);
    footerArea = area.removeFromBottom (34);

    auto bar = toolbarArea.reduced (12, 6);

    auto firstRow = bar.removeFromTop (28);
    patchButton.setBounds (firstRow.removeFromLeft (80));
    firstRow.removeFromLeft (8);
    hideUnpatchedButton.setBounds (firstRow.removeFromLeft (132));
    firstRow.removeFromLeft (8);
    exportButton.setBounds (firstRow.removeFromLeft (108));
    firstRow.removeFromLeft (8);
    importButton.setBounds (firstRow.removeFromLeft (108));

    bar.removeFromTop (6);

    auto secondRow = bar.removeFromTop (28);
    connectUsbButton.setBounds (secondRow.removeFromLeft (118));
    secondRow.removeFromLeft (8);
    disconnectButton.setBounds (secondRow.removeFromLeft (102));
    secondRow.removeFromLeft (8);
    blackoutButton.setBounds (secondRow.removeFromLeft (96));
    secondRow.removeFromLeft (10);
    consoleArea = secondRow;

    viewport.setBounds (area.reduced (12, 4));
    canvas.setAvailableWidth (viewport.getMaximumVisibleWidth());

    const auto centreX = [this] (const juce::Component& component)
    {
        return (getWidth() - component.getWidth()) / 2;
    };
    const auto centreY = [this] (const juce::Component& component)
    {
        return (getHeight() - component.getHeight()) / 2;
    };

    patchEditor.setBounds (centreX (patchEditor), centreY (patchEditor),
                           patchEditor.getWidth(), patchEditor.getHeight());
    colourDialog.setBounds (centreX (colourDialog), centreY (colourDialog),
                            colourDialog.getWidth(), colourDialog.getHeight());
}

void GarageLightsAudioProcessorEditor::changeListenerCallback (juce::ChangeBroadcaster* source)
{
    if (source != &processor.getPatchBroadcaster())
        return;

    canvas.rebuild();
    repaint();
}

void GarageLightsAudioProcessorEditor::updateConnectionStatus()
{
    auto& usb = processor.getUsbDmxPro();

    if (connectAttempt)
    {
        if (usb.isConnected())
            connectUsbButton.setButtonText ("Connected");
        else
            consoleText = "Connection failed. Check the Enttec DMX USB Pro device and its FTDI driver.";
    }

    connectAttempt = false;

    if (usb.isConnected())
    {
        connectUsbButton.setButtonText ("Connected");
        consoleText = usb.getConnectionInfoString();
    }
    else if (usb.getDeviceCount() == 0)
    {
        connectUsbButton.setButtonText ("Connect USB");
        consoleText = "No connection. Connect a USB DMX Pro compatible device and retry.";
    }
    else if (usb.getDeviceCount() == 1)
    {
        connectUsbButton.setButtonText ("Connect USB");
        consoleText = "No connection. Found a compatible device - click Connect USB.";
    }
    else
    {
        connectUsbButton.setButtonText ("Connect USB");
        consoleText = "No connection. Found " + juce::String (usb.getDeviceCount())
                    + " devices; disconnect all but one.";
    }
}

void GarageLightsAudioProcessorEditor::openPatchEditor (int channel)
{
    lastPatchChannel = juce::jlimit (1, PatchData::numChannels, channel);
    patchEditor.setChannel (lastPatchChannel);
    patchEditor.setVisible (true);
    patchEditor.toFront (true);
    repaint();
}

void GarageLightsAudioProcessorEditor::togglePatchEditor()
{
    if (patchEditor.isVisible())
    {
        patchEditor.setVisible (false);
        return;
    }

    openPatchEditor (lastPatchChannel);
}

void GarageLightsAudioProcessorEditor::editGroupColour (const juce::String& groupName)
{
    auto& patch = processor.getPatch();
    const auto* group = patch.findGroup (groupName);

    if (group == nullptr)
        return;

    const auto initial = group->backgroundColour.isEmpty()
                           ? juce::Colour (0xff353535)
                           : ColourUtils::fromHex (group->backgroundColour,
                                                   juce::Colour (0xff353535));

    juce::Component::SafePointer<GarageLightsAudioProcessorEditor> safeThis (this);

    showColourDialog ("Group: " + groupName, initial, juce::Colour (0xff353535),
                      [safeThis, groupName] (juce::Colour colour) mutable
                      {
                          if (safeThis == nullptr)
                              return;

                          auto& currentPatch = safeThis->processor.getPatch();

                          if (auto* currentGroup = currentPatch.findGroup (groupName))
                          {
                              auto copy = *currentGroup;
                              copy.backgroundColour = ColourUtils::toHex (colour);
                              currentPatch.touchGroup (copy);
                              safeThis->processor.patchChanged();
                          }
                      });
}

void GarageLightsAudioProcessorEditor::showColourDialog (
        const juce::String& heading, juce::Colour initial, juce::Colour fallback,
        std::function<void (juce::Colour)> onAccept)
{
    colourDialog.open (heading, initial, fallback, std::move (onAccept));
    colourDialog.setBounds ((getWidth() - colourDialog.getWidth()) / 2,
                            (getHeight() - colourDialog.getHeight()) / 2,
                            colourDialog.getWidth(), colourDialog.getHeight());
    colourDialog.toFront (true);
}

void GarageLightsAudioProcessorEditor::exportJson()
{
    fileChooser = std::make_unique<juce::FileChooser> (
        "Export patch as JSON",
        juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
            .getChildFile ("garage-lights-patch.json"),
        "*.json");

    juce::Component::SafePointer<GarageLightsAudioProcessorEditor> safeThis (this);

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

            if (! file.replaceWithText (safeThis->processor.getPatch().toJson()))
            {
                juce::AlertWindow::showMessageBoxAsync (
                    juce::MessageBoxIconType::WarningIcon,
                    "Export failed",
                    "Could not write:\n" + file.getFullPathName());
            }
        });
}

void GarageLightsAudioProcessorEditor::importJson()
{
    fileChooser = std::make_unique<juce::FileChooser> (
        "Import patch JSON",
        juce::File::getSpecialLocation (juce::File::userDocumentsDirectory),
        "*.json");

    juce::Component::SafePointer<GarageLightsAudioProcessorEditor> safeThis (this);

    fileChooser->launchAsync (juce::FileBrowserComponent::openMode
                                | juce::FileBrowserComponent::canSelectFiles,
        [safeThis] (const juce::FileChooser& chooser)
        {
            if (safeThis == nullptr)
                return;

            const auto file = chooser.getResult();

            if (! file.existsAsFile())
                return;

            if (! safeThis->processor.getPatch().fromJson (file.loadFileAsString()))
            {
                juce::AlertWindow::showMessageBoxAsync (
                    juce::MessageBoxIconType::WarningIcon,
                    "Import failed",
                    "The selected file is not a Garage Lights patch JSON file.");
                return;
            }

            safeThis->patchEditor.setChannel (safeThis->patchEditor.getChannel());
            safeThis->processor.patchChanged();
        });
}
