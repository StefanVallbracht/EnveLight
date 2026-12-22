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
                   [this] { processor.patchChanged(); },
                   [this] { return hideUnpatchedButton.getToggleState(); },
                   [this] (int channel) { lastPatchChannel = channel; })
{
    setLookAndFeel (&myLookAndFeel);
    setResizable (true, true);
    setResizeLimits (760, 560, 4096, 4096);

    // 750 px keeps the standalone window (plus its ~60 px title/menu chrome)
    // inside a 816 px work area and still shows two stacked group boxes
    // (2 * 250 px + gap + canvas margins = 540 px of canvas).
    setSize (960, 750);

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

    for (auto* button : { &patchButton, &hideUnpatchedButton, &patchesButton,
                          &connectButton, &blackoutButton })
        addAndMakeVisible (button);

    for (auto* button : { &patchButton, &hideUnpatchedButton, &patchesButton,
                          &connectButton })
    {
        button->setColour (juce::TextButton::buttonColourId, gp.buttonOffColour);
        button->setColour (juce::TextButton::buttonOnColourId, gp.buttonOnColour);
        button->setColour (juce::TextButton::textColourOffId, gp.buttonTextOffColour);
        button->setColour (juce::TextButton::textColourOnId, gp.buttonTextOnColour);
    }

    patchButton.setTooltip ("Show or hide the patch editor");
    patchesButton.setTooltip ("Import, export, or delete all patch settings");

    hideUnpatchedButton.setClickingTogglesState (true);
    hideUnpatchedButton.setTooltip ("Hide channels with no patch details");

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
        patchEditor.refreshNavigation();
    };
    patchesButton.onClick = [this] { showPatchMenu(); };
    connectButton.onClick = [this]
    {
        auto& usb = processor.getUsbDmxPro();

        connectionFailed = false;

        if (usb.isConnected())
        {
            usb.disconnect();
            processor.blackout.store (false);
            blackoutButton.setToggleState (false, juce::dontSendNotification);
        }
        else
        {
            usb.connect();
            connectAttempt = true;
        }

        lastConnected = usb.isConnected();
        lastConnectionLost = usb.hasConnectionLost();
        lastAutoReconnectArmed = usb.isAutoReconnectArmed();
        lastDeviceCount = usb.getDeviceCount();
        repaint();
    };
    blackoutButton.onClick = [this]
    {
        if (! processor.getUsbDmxPro().isConnected())
        {
            blackoutButton.setToggleState (false, juce::dontSendNotification);
            processor.blackout.store (false);
            return;
        }

        processor.blackout.store (blackoutButton.getToggleState());
    };

    blackoutButton.setToggleState (processor.blackout.load(), juce::dontSendNotification);

    addChildComponent (patchEditor);
    addChildComponent (colourDialog);
    colourDialog.setSize (380, 430);

    processor.getPatchBroadcaster().addChangeListener (this);

    canvas.rebuild();
    updateConnectionStatus();

    auto& usb = processor.getUsbDmxPro();
    lastConnected = usb.isConnected();
    lastConnectionLost = usb.hasConnectionLost();
    lastAutoReconnectArmed = usb.isAutoReconnectArmed();
    lastDeviceCount = usb.getDeviceCount();

    startTimerHz (5);
    resized();
}

EnveLightAudioProcessorEditor::~EnveLightAudioProcessorEditor()
{
    stopTimer();
    processor.getPatchBroadcaster().removeChangeListener (this);
    setLookAndFeel (nullptr);
}

void EnveLightAudioProcessorEditor::timerCallback()
{
    const auto nowMs = juce::Time::getMillisecondCounterHiRes();
    const bool animating = gp.updateTitleAnimations (titleLayout, nowMs);

    if (animating)
        repaint (titleArea);

    if (nowMs - lastConnectionCheckMs < 200.0)
    {
        if (! animating)
            startTimerHz (5);
        return;
    }

    lastConnectionCheckMs = nowMs;

    auto& usb = processor.getUsbDmxPro();
    const auto connected = usb.isConnected();
    const auto connectionLost = usb.hasConnectionLost();
    const auto autoReconnectArmed = usb.isAutoReconnectArmed();
    const auto deviceCount = usb.getDeviceCount();

    if (connected == lastConnected
        && connectionLost == lastConnectionLost
        && autoReconnectArmed == lastAutoReconnectArmed
        && deviceCount == lastDeviceCount)
    {
        if (! animating)
            startTimerHz (5);
        return;
    }

    lastConnected = connected;
    lastConnectionLost = connectionLost;
    lastAutoReconnectArmed = autoReconnectArmed;
    lastDeviceCount = deviceCount;
    updateConnectionStatus();
    repaint();

    if (! animating)
        startTimerHz (5);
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

    gp.ensureTitleLayout (titleLayout, titleArea.reduced (14, 0), "EnveLight 2");
    gp.drawTitle (g, titleLayout);
    gp.drawConsoleText (g, consoleArea, consoleText);
    gp.drawFooter (g, footerArea.reduced (14, 0));
}

void EnveLightAudioProcessorEditor::resized()
{
    auto area = getLocalBounds();

    const bool narrow = getWidth() < 920;
    constexpr int controlHeight = 33;

    titleArea = area.removeFromTop (76);
    gp.ensureTitleLayout (titleLayout, titleArea.reduced (14, 0), "EnveLight 2");
    hoveredTitleGlyph = -1;
    toolbarArea = area.removeFromTop (narrow ? 104 : 88);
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

    if (narrow)
    {
        // Compact fallback: console full width, with Patches on the Connect row.
        bar.removeFromLeft (12);

        auto right = bar.removeFromRight (128);

        bar.removeFromRight (12);
        consoleArea = bar.removeFromTop (49);
        bar.removeFromTop (6);

        const auto connRow = bar.removeFromTop (controlHeight);
        connectButton.setBounds (connRow.getCentreX() - 56, connRow.getY(),
                                 112, controlHeight);
        patchesButton.setBounds (right.getX(), connRow.getY(),
                                 right.getWidth(), controlHeight);
    }
    else
    {
        // Wide: console next to bottom-aligned Patches and Connect buttons.
        bar.removeFromLeft (24);

        auto right = bar.removeFromRight (128);
        patchesButton.setBounds (right.removeFromBottom (controlHeight));

        bar.removeFromRight (24);

        auto connectArea = bar.removeFromRight (112);
        connectButton.setBounds (connectArea.removeFromBottom (controlHeight));

        bar.removeFromRight (12);
        consoleArea = bar;
    }

    viewport.setBounds (area.reduced (12, 4));
    canvas.setAvailableWidth (viewport.getMaximumVisibleWidth());

    const auto placeOverlay = [this] (juce::Component& component)
    {
        auto bounds = component.getBounds();

        // Centre on first placement; afterwards keep the user's position but
        // clamp it so the overlay stays reachable after a window resize.
        if (bounds.getX() == 0 && bounds.getY() == 0)
            bounds.setPosition ((getWidth() - bounds.getWidth()) / 2,
                                (getHeight() - bounds.getHeight()) / 2);

        const auto maxX = juce::jmax (0, getWidth() - bounds.getWidth());
        const auto maxY = juce::jmax (0, getHeight() - bounds.getHeight());
        bounds.setPosition (juce::jlimit (0, maxX, bounds.getX()),
                            juce::jlimit (0, maxY, bounds.getY()));
        component.setBounds (bounds);
    };

    placeOverlay (patchEditor);
    placeOverlay (colourDialog);
}

void EnveLightAudioProcessorEditor::changeListenerCallback (juce::ChangeBroadcaster* source)
{
    if (source != &processor.getPatchBroadcaster())
        return;

    canvas.rebuild();
    patchEditor.refreshLists();
    repaint();
}

void EnveLightAudioProcessorEditor::updateConnectionStatus()
{
    auto& usb = processor.getUsbDmxPro();
    const auto connected = usb.isConnected();
    const auto deviceCount = juce::jmax (0, usb.getDeviceCount());

    if (connectAttempt)
    {
        connectAttempt = false;
        // Only a real failure if a device was present; otherwise we are
        // waiting for one and will connect automatically when it appears.
        connectionFailed = ! connected && deviceCount > 0;
    }

    if (connected || deviceCount == 0)
        connectionFailed = false;

    // Blackout only makes sense while connected: drop it and grey the button
    // out whenever the device is gone.
    if (! connected)
    {
        processor.blackout.store (false);
        blackoutButton.setToggleState (false, juce::dontSendNotification);
    }

    blackoutButton.setEnabled (connected);
    blackoutButton.setAlpha (connected ? 1.0f : 0.45f);

    if (connected)
    {
        connectButton.setButtonText ("Connected");
        connectButton.setTooltip (juce::String::fromUTF8 ("Connected \xe2\x80\x93 click to disconnect"));
        connectButton.setColour (juce::TextButton::buttonColourId, gp.buttonConnectedColour);
        connectButton.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
        consoleText = usb.getConnectionInfoString();
    }
    else
    {
        connectButton.setButtonText ("Connect");
        connectButton.setTooltip ("Click to connect to the USB DMX interface");
        connectButton.setColour (juce::TextButton::buttonColourId, gp.buttonOffColour);
        connectButton.setColour (juce::TextButton::textColourOffId, gp.buttonTextOffColour);

        if (usb.hasConnectionLost())
        {
            if (deviceCount == 0)
                consoleText = "Connection lost. Waiting for the USB device to reconnect automatically.";
            else if (deviceCount == 1)
                consoleText = "Connection lost. Reconnecting...";
            else
                consoleText = "Connection lost. Found " + juce::String (deviceCount)
                            + " devices; disconnect all but one.";
        }
        else if (connectionFailed)
            consoleText = "Connection failed. Check the Enttec DMX USB Pro device and its FTDI driver.";
        else if (deviceCount == 0)
            consoleText = usb.isAutoReconnectArmed()
                ? "No connection. Waiting for a compatible device to connect automatically."
                : "No connection. Connect a USB DMX Pro compatible device and retry.";
        else if (deviceCount == 1)
            consoleText = "No connection. Found a compatible device - click Connect.";
        else
            consoleText = "No connection. Found " + juce::String (deviceCount)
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

    auto otherNames = patch.getGroupNames();
    otherNames.removeString (groupName);

    juce::Component::SafePointer<EnveLightAudioProcessorEditor> safeThis (this);

    colourDialog.openGroup ("Group", groupName, initial, fallback, liveBackground, otherNames,
                            [safeThis, groupName] (juce::String newName, juce::Colour colour,
                                                   bool liveMix)
                            {
                                if (safeThis == nullptr)
                                    return;

                                auto& currentPatch = safeThis->processor.getPatch();

                                if (newName != groupName
                                    && ! currentPatch.renameGroup (groupName, newName))
                                    return;

                                if (auto* currentGroup = currentPatch.findGroup (newName))
                                {
                                    auto copy = *currentGroup;
                                    copy.backgroundColour = ColourUtils::toHex (colour);
                                    copy.liveBackground = liveMix;
                                    currentPatch.touchGroup (copy);
                                    safeThis->processor.patchChanged();
                                }
                            },
                            [safeThis, groupName]
                            {
                                if (safeThis == nullptr)
                                    return;

                                const auto removedIndex =
                                    safeThis->processor.getPatch().removeGroup (groupName);

                                if (removedIndex < 0)
                                    return;

                                // Move slot-based solo/mute states with the groups so the
                                // next group up does not inherit the removed slot's state.
                                safeThis->processor.shiftGroupStatesAfterRemoval (removedIndex);
                                safeThis->processor.patchChanged();
                            });

    // Keep the user's position, but centre a brand-new/stray dialog.
    auto bounds = colourDialog.getBounds();
    if (bounds.getX() <= 0 && bounds.getY() <= 0)
        bounds.setPosition ((getWidth() - bounds.getWidth()) / 2,
                            (getHeight() - bounds.getHeight()) / 2);
    colourDialog.setBounds (bounds);
    colourDialog.toFront (true);
}

void EnveLightAudioProcessorEditor::mouseMove (const juce::MouseEvent& event)
{
    gp.ensureTitleLayout (titleLayout, titleArea.reduced (14, 0), "EnveLight 2");

    const auto glyphIndex = gp.hitTestTitleGlyph (titleLayout, event.position);

    if (glyphIndex == hoveredTitleGlyph)
        return;

    hoveredTitleGlyph = glyphIndex;

    if (glyphIndex < 0)
        return;

    if (gp.startTitleGlyphHover (titleLayout, glyphIndex, juce::Time::getMillisecondCounterHiRes()))
    {
        startTimerHz (60);
        repaint (titleArea);
    }
}

void EnveLightAudioProcessorEditor::mouseExit (const juce::MouseEvent&)
{
    hoveredTitleGlyph = -1;
}

void EnveLightAudioProcessorEditor::showColourDialog (
        const juce::String& heading, juce::Colour initial, juce::Colour fallback,
        std::function<void (juce::Colour)> onAccept)
{
    colourDialog.open (heading, initial, fallback, std::move (onAccept));

    auto bounds = colourDialog.getBounds();
    if (bounds.getX() <= 0 && bounds.getY() <= 0)
        bounds.setPosition ((getWidth() - bounds.getWidth()) / 2,
                            (getHeight() - bounds.getHeight()) / 2);
    colourDialog.setBounds (bounds);
    colourDialog.toFront (true);
}

void EnveLightAudioProcessorEditor::showPatchMenu()
{
    juce::PopupMenu menu;
    menu.addItem (1, "Import patch settings...");
    menu.addItem (2, "Export patch settings...");
    menu.addSeparator();
    menu.addItem (3, "Delete all patches...");

    juce::Component::SafePointer<EnveLightAudioProcessorEditor> safeThis (this);

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&patchesButton),
        [safeThis] (int result)
        {
            if (safeThis == nullptr || result == 0)
                return;

            if (result == 1)
                safeThis->importJson();
            else if (result == 2)
                safeThis->exportJson();
            else if (result == 3)
                safeThis->deleteAllPatches();
        });
}

void EnveLightAudioProcessorEditor::deleteAllPatches()
{
    juce::Component::SafePointer<EnveLightAudioProcessorEditor> safeThis (this);

    juce::AlertWindow::showAsync (
        juce::MessageBoxOptions()
            .withIconType (juce::MessageBoxIconType::WarningIcon)
            .withTitle ("Delete all patch settings?")
            .withMessage ("This removes all channel and group patch data and cannot be undone.")
            .withButton ("Delete", 1)
            .withButton ("Cancel", 0)
            .withAssociatedComponent (safeThis.getComponent()),
        [safeThis] (int result)
        {
            if (safeThis == nullptr || result != 1)
                return;

            safeThis->processor.getPatch().clearAll();
            safeThis->processor.resetGroupMixStates();
            safeThis->processor.resetChannelLevels();
            safeThis->patchEditor.setChannel (safeThis->lastPatchChannel);
            safeThis->processor.patchChanged();
        });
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
