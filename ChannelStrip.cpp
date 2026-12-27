#include "ChannelStrip.h"

ChannelStrip::ChannelStrip (EnveLightAudioProcessor& processorToUse,
                            juce::AudioProcessorValueTreeState& valueTreeState,
                            int channelToUse)
    : processor (processorToUse),
      patch (processorToUse.getPatch()),
      channel (channelToUse)
{
    slider.setSliderStyle (juce::Slider::LinearBarVertical);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setColour (juce::Slider::backgroundColourId, juce::Colours::black);
    slider.setColour (juce::Slider::trackColourId, juce::Colours::white);
    slider.setColour (juce::Slider::thumbColourId, juce::Colours::white);
    slider.setColour (juce::TooltipWindow::textColourId, juce::Colour (0xffE6C4C4));
    // Show the level in a bubble while the bar is dragged. The hover tooltip is
    // suppressed by JUCE while a mouse button is down, so it cannot be reused.
    slider.setPopupDisplayEnabled (true, false, nullptr);
    // Touchpad and mouse wheel should not change a DMX level by accident.
    slider.setScrollWheelEnabled (false);
    slider.setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    addAndMakeVisible (slider);

    sliderAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        valueTreeState, juce::String (channel), slider);

    // Fires for both local drags and host parameter updates (after the APVTS
    // attachment has written the new value), so the group preview can follow
    // immediately instead of waiting for the next poll.
    slider.onValueChange = [this]
    {
        if (onPreviewChanged != nullptr)
            onPreviewChanged();
    };

    soloButton.setClickingTogglesState (true);
    muteButton.setClickingTogglesState (true);
    soloButton.setTooltip ("Solo: only soloed channels and groups are sent to DMX");
    muteButton.setTooltip ("Mute: this channel is not sent to DMX");

    soloButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff2b3131));
    soloButton.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffe0ae32));
    soloButton.setColour (juce::TextButton::textColourOffId, juce::Colour (0xffcfd8d8));
    soloButton.setColour (juce::TextButton::textColourOnId, juce::Colour (0xff141414));

    muteButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff2b3131));
    muteButton.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffd34b4b));
    muteButton.setColour (juce::TextButton::textColourOffId, juce::Colour (0xffcfd8d8));
    muteButton.setColour (juce::TextButton::textColourOnId, juce::Colours::white);

    soloButton.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    muteButton.setMouseCursor (juce::MouseCursor::PointingHandCursor);

    addAndMakeVisible (soloButton);
    addAndMakeVisible (muteButton);

    soloButton.onClick = [this]
    {
        processor.setChannelSolo (channel, soloButton.getToggleState());

        if (onPreviewChanged != nullptr)
            onPreviewChanged();
    };

    muteButton.onClick = [this]
    {
        processor.setChannelMute (channel, muteButton.getToggleState());

        if (onPreviewChanged != nullptr)
            onPreviewChanged();
    };

    refresh();
}

ChannelStrip::~ChannelStrip() = default;

void ChannelStrip::setBackdropColour (juce::Colour newBackdrop)
{
    backdrop = newBackdrop;
    refresh();
}

void ChannelStrip::setLiveBackdropColour (juce::Colour newBackdrop)
{
    if (backdrop == newBackdrop)
        return;

    // Live automation only changes the card backdrop: no tooltip, buttons or
    // title colours to refresh, just repaint the strip.
    backdrop = newBackdrop;
    repaint();
}

void ChannelStrip::refresh()
{
    const auto& info = patch.getChannel (channel);

    // A master's channel solo would isolate only the dimmer. The group header
    // already has the meaningful Solo control for the whole fixture.
    soloButton.setVisible (! info.master);

    // The chosen colour is used verbatim: title, bar fill and bar frame all
    // share it, so a single colour selector is enough.
    titleColour = ColourUtils::fromHex (info.colour, juce::Colours::white);

    slider.setColour (juce::Slider::trackColourId, titleColour);
    slider.setColour (juce::Slider::thumbColourId, titleColour);

    juce::String tip ("Ch ");
    tip << channel;

    if (info.label.isNotEmpty())
        tip << juce::String::fromUTF8 (" \xe2\x80\x93 ") << info.label;

    tip << juce::String::fromUTF8 (" \xc2\xb7 click to open the patch editor");
    setTooltip (tip);

    updateButtonsFromProcessor();
    repaint();
}

void ChannelStrip::updateButtonsFromProcessor()
{
    soloButton.setToggleState (processor.isChannelSolo (channel),
                               juce::dontSendNotification);
    muteButton.setToggleState (processor.isChannelMute (channel),
                               juce::dontSendNotification);
}

void ChannelStrip::paint (juce::Graphics& g)
{
    const auto& info = patch.getChannel (channel);

    auto area = getLocalBounds();

    // Card background, slightly darker than the surrounding fixture box.
    g.setColour (backdrop.darker (0.25f).withAlpha (0.55f));
    g.fillRoundedRectangle (area.toFloat(), 4.0f);

    auto titleArea = area.removeFromTop (titleHeight);

    // A small dark plaque keeps the label readable over bright live
    // backgrounds (for example a fully lit red channel).
    const auto labelBounds = titleArea.reduced (1, 1).toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillRoundedRectangle (labelBounds, 3.0f);

    g.setColour (titleColour);
    g.setFont (juce::FontOptions { 11.0f, juce::Font::bold });

    const auto label = info.label.isNotEmpty() ? info.label
                                               : "Ch " + juce::String (channel);
    g.drawFittedText (label, titleArea.reduced (2, 0),
                      juce::Justification::centred, 2);
}

void ChannelStrip::paintOverChildren (juce::Graphics& g)
{
    if (slider.getWidth() <= 0 || slider.getHeight() <= 0)
        return;

    const auto bar = slider.getBounds().toFloat();

    // 4 evenly spaced guide lines across the bar (20/40/60/80 %). Drawn over
    // the slider so they remain visible in both the dark and filled areas.
    g.setColour (juce::Colour (0xff3a3a3a));
    for (int i = 1; i <= 4; ++i)
    {
        const auto y = bar.getY() + bar.getHeight() * (float) i / 5.0f;
        g.fillRect (bar.getX(), y, bar.getWidth(), 1.0f);
    }

    // Frame around the brightness bar: black outer line, coloured inner line.
    // One pixel thicker than before so the control stands out in the group mix.
    g.setColour (titleColour.withAlpha (0.75f));
    g.drawRoundedRectangle (bar.expanded (1.0f), 3.0f, 2.0f);

    g.setColour (juce::Colours::black);
    g.drawRoundedRectangle (bar.expanded (3.0f), 4.0f, 2.0f);
}

void ChannelStrip::resized()
{
    auto area = getLocalBounds();

    area.removeFromTop (titleHeight);
    auto buttonRow = area.removeFromTop (buttonHeight);

    const bool showSolo = ! patch.getChannel (channel).master;
    const int buttonWidth = showSolo ? (buttonRow.getWidth() - 3) / 2
                                     : buttonRow.getWidth();

    if (showSolo)
    {
        soloButton.setBounds (buttonRow.removeFromLeft (buttonWidth));
        buttonRow.removeFromLeft (3);
    }

    muteButton.setBounds (buttonRow.removeFromLeft (buttonWidth));

    // Leave room for the 2 px coloured + 2 px black frame drawn around the bar.
    area.removeFromTop (4);
    slider.setBounds (area.reduced (4, 3));
}

void ChannelStrip::mouseDown (const juce::MouseEvent& event)
{
    if (event.y < titleHeight && onOpenPatch != nullptr)
        onOpenPatch (channel);
}

void ChannelStrip::mouseMove (const juce::MouseEvent& event)
{
    setMouseCursor (event.y < titleHeight ? juce::MouseCursor::PointingHandCursor
                                          : juce::MouseCursor::NormalCursor);
}

void ChannelStrip::mouseExit (const juce::MouseEvent&)
{
    setMouseCursor (juce::MouseCursor::NormalCursor);
}
