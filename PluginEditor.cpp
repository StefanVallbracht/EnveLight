#include "PluginEditor.h"

#include <BinaryData.h>

#include "ColourUtils.h"

EnveLightAudioProcessorEditor::EnveLightAudioProcessorEditor (
        EnveLightAudioProcessor& p, juce::AudioProcessorValueTreeState& vts)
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
    setSize (960, 820);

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

    for (auto* bar : { &viewport.getVerticalScrollBar(), &viewport.getHorizontalScrollBar() })
    {
        bar->setColour (juce::ScrollBar::backgroundColourId, juce::Colours::transparentBlack);
        bar->setColour (juce::ScrollBar::thumbColourId, gp.panelOutlineColour);
        bar->setColour (juce::ScrollBar::trackColourId, juce::Colours::transparentBlack);
    }

    canvas.onOpenPatch = [this] (int channel) { openPatchEditor (channel); };
    canvas.onEditGroupColour = [this] (const juce::String& name) { editGroupColour (name); };

    for (auto* button : { &patchButton, &hideUnpatchedButton, &exportButton, &importButton,
                          &connectUsbButton, &disconnectButton, &blackoutButton })
        addAndMakeVisible (button);

    for (auto* button : { &patchButton, &hideUnpatchedButton, &exportButton, &importButton,
                          &connectUsbButton, &disconnectButton })
    {
        button->setColour (juce::TextButton::buttonColourId, gp.buttonOffColour);
        button->setColour (juce::TextButton::buttonOnColourId, gp.buttonOnColour);
        button->setColour (juce::TextButton::textColourOffId, gp.buttonTextOffColour);
        button->setColour (juce::TextButton::textColourOnId, gp.buttonTextOnColour);
    }

    exportButton.setButtonText ("Export Patch Settings");
    importButton.setButtonText ("Import Patch Settings");

    hideUnpatchedButton.setClickingTogglesState (true);
    hideUnpatchedButton.setTooltip ("Hide channels that have no patch label");

    blackoutButton.setClickingTogglesState (true);
    blackoutButton.setTooltip ("Send zero to every DMX channel");
    blackoutButton.setColour (juce::TextButton::buttonColourId, juce::Colours::black);
    blackoutButton.setColour (juce::TextButton::buttonOnColourId, gp.buttonOnColour);
    blackoutButton.setColour (juce::TextButton::textColourOffId, gp.buttonTextOffColour);
    blackoutButton.setColour (juce::TextButton::textColourOnId, gp.buttonTextOnColour);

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

EnveLightAudioProcessorEditor::~EnveLightAudioProcessorEditor()
{
    processor.getPatchBroadcaster().removeChangeListener (this);
    setLookAndFeel (nullptr);
}

void EnveLightAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (gp.windowBackground);

    updateConnectionStatus();

    // Rounded canvas behind the transparent viewport.
    const auto canvasBounds = viewport.getBounds().toFloat();
    g.setColour (gp.canvasBackgroundColour);
    g.fillRoundedRectangle (canvasBounds, 10.0f);
    g.setColour (gp.canvasOutlineColour);
    g.drawRoundedRectangle (canvasBounds.reduced (0.5f), 10.0f, 1.0f);

    // Black connection console.
    if (! consoleArea.isEmpty())
    {
        g.setColour (gp.consoleBackgroundColour);
        g.fillRoundedRectangle (consoleArea.toFloat(), 4.0f);
        g.setColour (gp.canvasOutlineColour);
        g.drawRoundedRectangle (consoleArea.toFloat(), 4.0f, 1.0f);
    }

    gp.drawTitle (g, titleArea.reduced (14, 0), "EnveLight 2");
    gp.drawConsoleText (g, consoleArea, consoleText);
    gp.drawFooter (g, footerArea.reduced (14, 0));
}

void EnveLightAudioProcessorEditor::resized()
{
    auto area = getLocalBounds();

    titleArea = area.removeFromTop (76);
    toolbarArea = area.removeFromTop (88);
    footerArea = area.removeFromBottom (34);

    auto bar = toolbarArea.reduced (12, 8);

    // Left: double-height blackout plus stacked Patch / Hide unpatched.
    auto left = bar.removeFromLeft (268);
    blackoutButton.setBounds (left.removeFromLeft (120));
    left.removeFromLeft (8);

    const auto stackHeight = (left.getHeight() - 6) / 2;
    patchButton.setBounds (left.removeFromTop (stackHeight));
    left.removeFromTop (6);
    hideUnpatchedButton.setBounds (left.removeFromTop (stackHeight));

    // Right: import above export.
    bar.removeFromLeft (12);
    auto right = bar.removeFromRight (176);
    importButton.setBounds (right.removeFromTop (28));
    right.removeFromTop (6);
    exportButton.setBounds (right.removeFromTop (28));

    // Middle: console with centred connect/disconnect underneath.
    bar.removeFromLeft (12);
    consoleArea = bar.removeFromTop (38);
    bar.removeFromTop (6);

    auto connRow = bar.removeFromTop (28);
    constexpr int connectWidth = 112;
    constexpr int disconnectWidth = 96;
    constexpr int connGap = 8;
    const auto connWidth = connectWidth + connGap + disconnectWidth;
    const auto connX = connRow.getX() + (connRow.getWidth() - connWidth) / 2;

    connectUsbButton.setBounds (connX, connRow.getY(), connectWidth, connRow.getHeight());
    disconnectButton.setBounds (connX + connectWidth + connGap, connRow.getY(),
                                disconnectWidth, connRow.getHeight());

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

void EnveLightAudioProcessorEditor::changeListenerCallback (juce::ChangeBroadcaster* source)
{
    if (source != &processor.getPatchBroadcaster())
        return;

    canvas.rebuild();
    repaint();
}

void EnveLightAudioProcessorEditor::updateConnectionStatus()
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

void EnveLightAudioProcessorEditor::openPatchEditor (int channel)
{
    lastPatchChannel = juce::jlimit (1, PatchData::numChannels, channel);
    patchEditor.setChannel (lastPatchChannel);
    patchEditor.setVisible (true);
    patchEditor.toFront (true);
    repaint();
}

void EnveLightAudioProcessorEditor::togglePatchEditor()
{
    if (patchEditor.isVisible())
    {
        patchEditor.setVisible (false);
        return;
    }

    openPatchEditor (lastPatchChannel);
}

void EnveLightAudioProcessorEditor::editGroupColour (const juce::String& groupName)
{
    auto& patch = processor.getPatch();
    const auto* group = patch.findGroup (groupName);

    if (group == nullptr)
        return;

    const auto fallback = juce::Colour (0xff351010);
    const auto initial = group->backgroundColour.isEmpty()
                           ? fallback
                           : ColourUtils::fromHex (group->backgroundColour, fallback);
    const auto liveBackground = group->liveBackground;

    juce::Component::SafePointer<EnveLightAudioProcessorEditor> safeThis (this);

    colourDialog.openGroup ("Group: " + groupName, initial, fallback, liveBackground,
                            [safeThis, groupName] (juce::Colour colour, bool liveMix) mutable
                            {
                                if (safeThis == nullptr)
                                    return;

                                auto& currentPatch = safeThis->processor.getPatch();

                                if (auto* currentGroup = currentPatch.findGroup (groupName))
                                {
                                    auto copy = *currentGroup;
                                    copy.backgroundColour = ColourUtils::toHex (colour);
                                    copy.liveBackground = liveMix;
                                    currentPatch.touchGroup (copy);
                                    safeThis->processor.patchChanged();
                                }
                            });

    colourDialog.setBounds ((getWidth() - colourDialog.getWidth()) / 2,
                            (getHeight() - colourDialog.getHeight()) / 2,
                            colourDialog.getWidth(), colourDialog.getHeight());
    colourDialog.toFront (true);
}

void EnveLightAudioProcessorEditor::showColourDialog (
        const juce::String& heading, juce::Colour initial, juce::Colour fallback,
        std::function<void (juce::Colour)> onAccept)
{
    colourDialog.open (heading, initial, fallback, std::move (onAccept));
    colourDialog.setBounds ((getWidth() - colourDialog.getWidth()) / 2,
                            (getHeight() - colourDialog.getHeight()) / 2,
                            colourDialog.getWidth(), colourDialog.getHeight());
    colourDialog.toFront (true);
}

void EnveLightAudioProcessorEditor::exportJson()
{
    fileChooser = std::make_unique<juce::FileChooser> (
        "Export patch as JSON",
        juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
            .getChildFile ("envelight-patch.json"),
        "*.json");

    juce::Component::SafePointer<EnveLightAudioProcessorEditor> safeThis (this);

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

void EnveLightAudioProcessorEditor::importJson()
{
    fileChooser = std::make_unique<juce::FileChooser> (
        "Import patch JSON",
        juce::File::getSpecialLocation (juce::File::userDocumentsDirectory),
        "*.json");

    juce::Component::SafePointer<EnveLightAudioProcessorEditor> safeThis (this);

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
                    "The selected file is not an EnveLight patch JSON file.");
                return;
            }

            safeThis->patchEditor.setChannel (safeThis->patchEditor.getChannel());
            safeThis->processor.patchChanged();
        });
}
