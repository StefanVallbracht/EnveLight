#include "FixtureBox.h"

#include "ColourUtils.h"
#include "PatchData.h"

namespace
{
    int columnsForWidth (int width)
    {
        const auto usable = width - FixtureBox::boxPadding * 2 + FixtureBox::stripGap;
        return juce::jmax (1, usable / (FixtureBox::stripWidth + FixtureBox::stripGap));
    }
}

FixtureBox::FixtureBox (EnveLightAudioProcessor& processorToUse,
                        juce::AudioProcessorValueTreeState& valueTreeStateToUse,
                        const juce::String& nameToUse,
                        int slotToUse)
    : processor (processorToUse),
      valueTreeState (valueTreeStateToUse),
      groupName (nameToUse),
      slot (slotToUse)
{
    soloButton.setClickingTogglesState (true);
    soloButton.setTooltip ("Solo this fixture group");
    soloButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff2b3131));
    soloButton.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffe0ae32));
    soloButton.setColour (juce::TextButton::textColourOffId, juce::Colour (0xffcfd8d8));
    soloButton.setColour (juce::TextButton::textColourOnId, juce::Colour (0xff141414));
    addAndMakeVisible (soloButton);

    muteButton.setClickingTogglesState (true);
    muteButton.setTooltip ("Mute this fixture group");
    muteButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff2b3131));
    muteButton.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffd34b4b));
    muteButton.setColour (juce::TextButton::textColourOffId, juce::Colour (0xffcfd8d8));
    muteButton.setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    addAndMakeVisible (muteButton);

    if (slot >= 1 && slot <= PatchData::maxGroups)
    {
        soloAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
            valueTreeState, "g" + juce::String (slot) + "s", soloButton);
        muteAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
            valueTreeState, "g" + juce::String (slot) + "m", muteButton);
    }

    applyGroupState();
    setSize (widthForColumns (1), heightForChannels (0, 1));

    setTooltip (juce::String::fromUTF8 ("Drag to reorder \xc2\xb7 double-click for the group colour"));

    startTimerHz (24);
}

FixtureBox::~FixtureBox() = default;

void FixtureBox::addChannel (int channel)
{
    auto strip = std::make_unique<ChannelStrip> (processor, valueTreeState, channel);
    strip->onOpenPatch = [this] (int changedChannel)
    {
        if (onOpenPatch != nullptr)
            onOpenPatch (changedChannel);
    };
    strip->setBackdropColour (bodyColour);
    addAndMakeVisible (*strip);
    strips.push_back (std::move (strip));
}

int FixtureBox::getPreferredColumns (int maxColumns) const noexcept
{
    return juce::jlimit (1, juce::jmax (1, maxColumns), juce::jmax (1, getChannelCount()));
}

int FixtureBox::widthForColumns (int columns)
{
    const auto content = boxPadding * 2 + columns * stripWidth
                       + (columns - 1) * stripGap;
    // Keep room for the header (name + S/M). 1-channel groups still get a bit
    // more space so the name stays readable.
    constexpr int headerMin = 120;
    return juce::jmax (content, headerMin);
}

int FixtureBox::heightForChannels (int count, int columns)
{
    const auto safeColumns = juce::jmax (1, columns);
    const auto rows = juce::jmax (1, (count + safeColumns - 1) / safeColumns);

    return headerHeight + boxPadding * 2
         + rows * stripHeight + (rows - 1) * stripGap;
}

void FixtureBox::layoutStrips (int columns)
{
    const auto safeColumns = juce::jmax (1, columns);
    const auto bodyTop = headerHeight + boxPadding;
    const auto blockWidth = safeColumns * stripWidth + (safeColumns - 1) * stripGap;
    const auto startX = juce::jmax (boxPadding, (getWidth() - blockWidth) / 2);

    int index = 0;

    for (auto& strip : strips)
    {
        const auto column = index % safeColumns;
        const auto row = index / safeColumns;

        strip->setBounds (startX + column * (stripWidth + stripGap),
                          bodyTop + row * (stripHeight + stripGap),
                          stripWidth, stripHeight);
        ++index;
    }
}

void FixtureBox::refreshGroupState()
{
    applyGroupState();
    resized();
    repaint();
}

void FixtureBox::applyGroupState()
{
    const auto* group = processor.getPatch().findGroup (groupName);

    if (group != nullptr)
    {
        liveBackground = group->liveBackground;
        groupColour = group->backgroundColour.isNotEmpty()
                        ? ColourUtils::fromHex (group->backgroundColour,
                                                juce::Colour (0xff351010))
                        : juce::Colour (0xff351010);
    }
    else
    {
        liveBackground = true;
        groupColour = juce::Colour (0xff351010);
    }

    bodyColour = liveBackground ? computeLiveBodyColour (processor.getMixState())
                                : groupColour;
    textColour = ColourUtils::readableTextColour (groupColour.withAlpha (1.0f));
    updateChildrenColours();
}

juce::Colour FixtureBox::computeLiveBodyColour (const DmxMixState& mixState) const
{
    if (strips.empty())
        return juce::Colours::black;

    // Add the colour-channel light additively (DMX mix), then scale against the
    // fixture's colour capacity. A fully lit single red channel stays full red,
    // fully lit RGB becomes white, and one of seven white segments becomes 1/7.
    // A channel flagged as master dimmer is excluded from the colour mix and
    // instead scales the overall brightness. Solo/mute apply exactly as they do
    // to the DMX output, so inaudible channels count as dark.
    float red = 0.0f;
    float green = 0.0f;
    float blue = 0.0f;
    float maxRed = 0.0f;
    float maxGreen = 0.0f;
    float maxBlue = 0.0f;
    float masterLevel = 1.0f;
    bool hasMaster = false;

    for (const auto& strip : strips)
    {
        const auto channelIndex = strip->getChannel() - 1;
        const auto audible = channelIndex >= 0
                             && channelIndex < DmxMixState::numChannels
                             && isChannelAudible (mixState,
                                                  static_cast<size_t> (channelIndex));
        const auto level = audible
                             ? juce::jlimit (0.0f, 1.0f, strip->getLevel01())
                             : 0.0f;
        const auto colour = strip->getSignalColour();

        if (channelIndex >= 0
            && processor.getPatch().getChannel (strip->getChannel()).master)
        {
            hasMaster = true;
            masterLevel = level;
            continue;
        }

        red += colour.getFloatRed() * level;
        green += colour.getFloatGreen() * level;
        blue += colour.getFloatBlue() * level;

        maxRed += colour.getFloatRed();
        maxGreen += colour.getFloatGreen();
        maxBlue += colour.getFloatBlue();
    }

    const auto capacity = juce::jmax (maxRed, juce::jmax (maxGreen, maxBlue));
    const auto dimmer = hasMaster ? masterLevel : 1.0f;

    if (capacity <= 0.0f || dimmer <= 0.0f)
        return juce::Colours::black;

    const auto scale = dimmer / capacity;

    return juce::Colour::fromFloatRGBA (juce::jlimit (0.0f, 1.0f, red * scale),
                                        juce::jlimit (0.0f, 1.0f, green * scale),
                                        juce::jlimit (0.0f, 1.0f, blue * scale),
                                        1.0f);
}

void FixtureBox::updateChildrenColours()
{
    for (auto& strip : strips)
        strip->setBackdropColour (bodyColour);
}

void FixtureBox::timerCallback()
{
    if (! liveBackground)
        return;

    const auto nextBody = computeLiveBodyColour (processor.getMixState());

    if (nextBody == bodyColour)
        return;

    bodyColour = nextBody;
    updateChildrenColours();
    repaint();
}

void FixtureBox::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced (0.5f);

    // Body: the group colour, or black with the live mix of the channels.
    g.setColour (liveBackground ? bodyColour : groupColour);
    g.fillRoundedRectangle (bounds, 8.0f);

    // Header band keeps the group colour, which gives the colour a purpose.
    auto header = getLocalBounds().removeFromTop (headerHeight).toFloat();
    g.setColour (groupColour);
    g.fillRoundedRectangle (header.reduced (0.5f), 8.0f);
    g.fillRect (header.withTop (header.getBottom() - 8.0f));

    g.setColour (groupColour.contrasting (0.5f).withAlpha (0.45f));
    g.drawRoundedRectangle (bounds, 8.0f, 1.0f);

    auto textArea = getLocalBounds().removeFromTop (headerHeight);
    textArea.removeFromRight (soloButton.getWidth() + muteButton.getWidth() + 12);

    g.setColour (textColour);
    g.setFont (juce::FontOptions { 15.0f, juce::Font::bold });
    g.drawFittedText (groupName, textArea.reduced (10, 0),
                      juce::Justification::centredLeft, 1);
}

void FixtureBox::resized()
{
    auto header = getLocalBounds().removeFromTop (headerHeight).reduced (4, 4);

    muteButton.setBounds (header.removeFromRight (24));
    header.removeFromRight (3);
    soloButton.setBounds (header.removeFromRight (24));

    layoutStrips (columnsForWidth (getWidth()));
}

void FixtureBox::mouseDown (const juce::MouseEvent& event)
{
    if (event.y >= headerHeight)
        return;

    if (event.mods.isPopupMenu() || event.getNumberOfClicks() >= 2)
    {
        if (onEditColour != nullptr)
            onEditColour (groupName);

        return;
    }

    dragging = true;
    dragStartScreen = event.getScreenPosition();
    dragStartBounds = getBounds();
    toFront (false);

    if (onDragStart != nullptr)
        onDragStart (*this);
}

void FixtureBox::mouseDrag (const juce::MouseEvent& event)
{
    if (! dragging)
        return;

    const auto delta = event.getScreenPosition() - dragStartScreen;
    auto newBounds = dragStartBounds.translated (delta.x, delta.y);

    if (newBounds.getX() < 0)
        newBounds.setX (0);

    if (newBounds.getY() < 0)
        newBounds.setY (0);

    setBounds (newBounds);

    if (onDragMove != nullptr)
        onDragMove (event.getScreenPosition());
}

void FixtureBox::mouseUp (const juce::MouseEvent&)
{
    if (! dragging)
        return;

    dragging = false;

    if (onDragEnd != nullptr)
        onDragEnd (*this);
}
