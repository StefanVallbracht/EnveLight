#include "PluginEditor.h"

GarageLightsAudioProcessorEditor::GarageLightsAudioProcessorEditor (
        GarageLightsAudioProcessor& p, juce::AudioProcessorValueTreeState& vts)
    : juce::AudioProcessorEditor (&p),
      processor (p),
      valueTreeState (vts),
      patchEditor (processor.getPatch())
{
    setSize (gp.width, gp.height);
    setLookAndFeel (&myLookAndFeel);

    addAndMakeVisible (connectUsbButton);
    connectUsbButton.setBounds (gp.consoleWidth + gp.padding * 3 + gp.connectButtonWidth,
                                 gp.consoleY, gp.connectButtonWidth,
                                 (gp.consoleHeight - gp.padding) / 2);
    connectUsbButton.addListener (this);

    addAndMakeVisible (disconnectButton);
    disconnectButton.setBounds (gp.consoleWidth + gp.padding * 3 + gp.connectButtonWidth,
                                 gp.consoleY + (gp.consoleHeight + gp.padding) / 2,
                                 gp.connectButtonWidth,
                                 (gp.consoleHeight - gp.padding) / 2);
    disconnectButton.addListener (this);

    addAndMakeVisible (blackoutButton);
    blackoutButton.setBounds (gp.padding, gp.consoleY,
                               gp.connectButtonWidth, gp.consoleHeight);
    blackoutButton.addListener (this);

    addAndMakeVisible (patchButton);
    patchButton.setBounds (gp.width - gp.padding - 90, gp.channelSelectorY,
                            90, gp.sliderLabelHeight);
    patchButton.addListener (this);

    addAndMakeVisible (pageLeftButton);
    pageLeftButton.setSize (gp.arrowButtonWidth, gp.arrowButtonWidth);
    pageLeftButton.setBounds (gp.width * 23 / 60 - gp.arrowButtonWidth / 2,
                               gp.channelSelectorY + gp.sliderLabelHeight / 2 - gp.arrowButtonWidth / 2,
                               gp.arrowButtonWidth, gp.arrowButtonWidth);
    pageLeftButton.addListener (this);

    addAndMakeVisible (pageRightButton);
    pageRightButton.setSize (gp.arrowButtonWidth, gp.arrowButtonWidth);
    pageRightButton.setBounds (gp.width * 37 / 60 - gp.arrowButtonWidth / 2,
                                gp.channelSelectorY + gp.sliderLabelHeight / 2 - gp.arrowButtonWidth / 2,
                                gp.arrowButtonWidth, gp.arrowButtonWidth);
    pageRightButton.addListener (this);

    juce::Path square;
    square.addRectangle (0.0f, 0.0f, static_cast<float> (gp.arrowButtonWidth),
                         static_cast<float> (gp.arrowButtonWidth));

    for (int i = 0; i < NUMBER_COLORS; ++i)
    {
        auto* button = new juce::ShapeButton ("colour" + juce::String (i),
                                              gp.pluginFaceColours[i],
                                              gp.pluginFaceColours[i],
                                              gp.pluginFaceColours[i]);
        colorSelectButtons.add (button);
        addAndMakeVisible (button);
        button->setShape (square, true, true, true);
        button->addListener (this);

        const int x = gp.width - gp.padding * (NUMBER_COLORS + 1)
                    - gp.arrowButtonWidth * NUMBER_COLORS
                    + gp.arrowButtonWidth * i + gp.padding * i;
        button->setBounds (x, gp.titleHeight / 2 - gp.arrowButtonWidth / 2,
                           gp.arrowButtonWidth, gp.arrowButtonWidth);
    }

    for (int slider = 0; slider < NUMBER_CHANNELS; ++slider)
    {
        addChildComponent (dmxLevelSlider[static_cast<size_t> (slider)]);
        dmxLevelSlider[static_cast<size_t> (slider)].setSliderStyle (
            juce::Slider::LinearBarVertical);
        dmxLevelSlider[static_cast<size_t> (slider)].setTextBoxStyle (
            juce::Slider::NoTextBox, false, 0, 0);

        dmxLevelSliderAttachment[static_cast<size_t> (slider)] =
            std::make_unique<SliderAttachment> (
                valueTreeState, juce::String (slider + 1),
                dmxLevelSlider[static_cast<size_t> (slider)]);

        const int x = gp.padding * (slider % 16 + 1) + gp.sliderWidth * (slider % 16);
        const int y = (slider % 32 < gp.numSliderColumns) ? gp.sliderRow1Y : gp.sliderRow2Y;
        dmxLevelSlider[static_cast<size_t> (slider)].setBounds (
            x, y, gp.sliderWidth, gp.sliderHeight);
    }

    addChildComponent (patchEditor);
    pageChange (0);
    resized();
}

GarageLightsAudioProcessorEditor::~GarageLightsAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
    connectUsbButton.removeListener (this);
    disconnectButton.removeListener (this);
    blackoutButton.removeListener (this);
    patchButton.removeListener (this);
    pageLeftButton.removeListener (this);
    pageRightButton.removeListener (this);

    for (auto* button : colorSelectButtons)
        button->removeListener (this);
}

void GarageLightsAudioProcessorEditor::paint (juce::Graphics& g)
{
    gp.drawBackground (g, processor.colourId);
    gp.drawStaticText (g);
    updateConnectionStatus();
    gp.drawConsoleText (g, consoleText);
    gp.drawChannelLabels (g, processor.channelPage, processor.getPatch());
}

void GarageLightsAudioProcessorEditor::resized()
{
    patchEditor.setBounds ((getWidth() - patchEditor.getWidth()) / 2,
                           (getHeight() - patchEditor.getHeight()) / 2,
                           patchEditor.getWidth(), patchEditor.getHeight());
}

void GarageLightsAudioProcessorEditor::buttonClicked (juce::Button* button)
{
    auto& usb = processor.getUsbDmxPro();

    if (button == &connectUsbButton)
    {
        if (! usb.isConnected())
        {
            usb.connect();
            connectAttempt = true;
        }
    }
    else if (button == &disconnectButton)
    {
        usb.disconnect();
        connectAttempt = false;
    }
    else if (button == &pageLeftButton)
    {
        pageChange (-1);
    }
    else if (button == &pageRightButton)
    {
        pageChange (1);
    }
    else if (button == &blackoutButton)
    {
        const bool nowBlackout = ! blackoutButton.getToggleState();
        blackoutButton.setToggleState (nowBlackout, juce::dontSendNotification);
        processor.blackout.store (nowBlackout);
    }
    else if (button == &patchButton)
    {
        if (patchEditor.isVisible())
            patchEditor.setVisible (false);
        else
            openPatchEditor ((processor.channelPage - 1) * NUMBER_SLIDERS + 1);
    }
    else
    {
        for (int i = 0; i < NUMBER_COLORS; ++i)
        {
            if (button == colorSelectButtons[i])
                processor.colourId = i;
        }
    }

    repaint();
}

void GarageLightsAudioProcessorEditor::mouseDown (const juce::MouseEvent& event)
{
    if (patchEditor.isVisible() && patchEditor.getBounds().contains (event.getPosition()))
        return;

    const int channel = gp.channelAt (event.getPosition(), processor.channelPage);

    if (channel > 0)
        openPatchEditor (channel);
}

void GarageLightsAudioProcessorEditor::pageChange (int direction)
{
    const int oldStart = (processor.channelPage - 1) * NUMBER_SLIDERS + 1;

    for (int channel = oldStart; channel < oldStart + NUMBER_SLIDERS; ++channel)
        dmxLevelSlider[static_cast<size_t> (channel - 1)].setVisible (false);

    processor.channelPage += direction;

    if (processor.channelPage < 1)
        processor.channelPage = 16;
    else if (processor.channelPage > 16)
        processor.channelPage = 1;

    const int newStart = (processor.channelPage - 1) * NUMBER_SLIDERS + 1;

    for (int channel = newStart; channel < newStart + NUMBER_SLIDERS; ++channel)
        dmxLevelSlider[static_cast<size_t> (channel - 1)].setVisible (true);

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
            consoleText = "Connection failed.\nMake sure you have an Enttec DMX USB Pro compatible device.\nTry disconnecting, then connecting again.";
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
        consoleText = "No connection.\nCould not find any compatible devices.\nConnect a USB DMX Pro compatible device and retry.\nMake sure the FTDI driver is installed.";
    }
    else if (usb.getDeviceCount() == 1)
    {
        connectUsbButton.setButtonText ("Connect USB");
        consoleText = "No connection.\nFound a compatible device!\nClick 'Connect USB' to attempt connection.";
    }
    else
    {
        connectUsbButton.setButtonText ("Connect USB");
        consoleText = "No connection.\nFound " + juce::String (usb.getDeviceCount())
                    + " compatible devices.\nDisconnect all devices except the one you wish to use.";
    }
}

void GarageLightsAudioProcessorEditor::openPatchEditor (int channel)
{
    patchEditor.setChannel (channel);
    patchEditor.setVisible (true);
    patchEditor.toFront (true);
    repaint();
}
