#include "FixtureBox.h"

#include "ColourUtils.h"
#include "PatchData.h"

namespace
{
    int columnsForWidth (int width)
    {
        const auto usable = width - FixtureBox::boxPadding * 2 + FixtureBox::stripGap;
        return juce::jlimit (1, 6,
                             usable / (FixtureBox::stripWidth + FixtureBox::stripGap));
    }
}

FixtureBox::FixtureBox (GarageLightsAudioProcessor& processorToUse,
                        juce::AudioProcessorValueTreeState& valueTreeStateToUse,
                        const juce::String& nameToUse,
                        int slotToUse)
    : processor (processorToUse),
      valueTreeState (valueTreeStateToUse),
      groupName (nameToUse),
      slot (slotToUse)
{
    collapseButton.setClickingTogglesState (false);
    collapseButton.setButtonText ("-");
    collapseButton.setTooltip ("Collapse or expand this fixture");
    collapseButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0x33000000));
    collapseButton.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    collapseButton.onClick = [this]
    {
        setCollapsed (! collapsed);

        if (auto* group = processor.getPatch().findGroup (groupName))
        {
            auto copy = *group;
            copy.collapsed = collapsed;
            processor.getPatch().touchGroup (copy);
            processor.patchChanged();
        }
    };
    addAndMakeVisible (collapseButton);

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
    setSize (widthForColumns (getPreferredColumns()),
             heightForChannels (0, getPreferredColumns(), false));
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
    strip->setBackdropColour (background);
    addAndMakeVisible (*strip);
    strips.push_back (std::move (strip));
}

int FixtureBox::getPreferredColumns() const noexcept
{
    return juce::jlimit (1, 6, juce::jmax (1, getChannelCount()));
}

int FixtureBox::widthForColumns (int columns)
{
    const auto content = boxPadding * 2 + columns * stripWidth
                       + (columns - 1) * stripGap;
    return juce::jmax (170, content);
}

int FixtureBox::heightForChannels (int count, int columns, bool isCollapsed)
{
    if (isCollapsed)
        return headerHeight;

    const auto safeColumns = juce::jmax (1, columns);
    const auto rows = juce::jmax (1, (count + safeColumns - 1) / safeColumns);

    return headerHeight + boxPadding * 2
         + rows * stripHeight + (rows - 1) * stripGap;
}

void FixtureBox::layoutStrips (int columns)
{
    const auto safeColumns = juce::jmax (1, columns);
    const auto bodyTop = headerHeight + boxPadding;

    int index = 0;

    for (auto& strip : strips)
    {
        const auto column = index % safeColumns;
        const auto row = index / safeColumns;

        strip->setBounds (boxPadding + column * (stripWidth + stripGap),
                          bodyTop + row * (stripHeight + stripGap),
                          stripWidth, stripHeight);
        strip->setVisible (! collapsed);
        ++index;
    }
}

void FixtureBox::setCollapsed (bool shouldBeCollapsed)
{
    collapsed = shouldBeCollapsed;

    for (auto& strip : strips)
        strip->setVisible (! collapsed);

    collapseButton.setButtonText (collapsed ? "+" : "-");
    resized();
    repaint();
}

void FixtureBox::applyGroupState()
{
    const auto* group = processor.getPatch().findGroup (groupName);

    if (group != nullptr)
    {
        collapsed = group->collapsed;
        background = group->backgroundColour.isNotEmpty()
                       ? ColourUtils::fromHex (group->backgroundColour, juce::Colour (0xff353535))
                       : juce::Colour (0xff353535);
    }
    else
    {
        collapsed = false;
        background = juce::Colour (0xff353535);
    }

    textColour = ColourUtils::readableTextColour (background.withAlpha (1.0f));
    collapseButton.setButtonText (collapsed ? "+" : "-");
    collapseButton.setColour (juce::TextButton::textColourOffId, textColour);

    updateChildrenColours();
}

void FixtureBox::updateChildrenColours()
{
    for (auto& strip : strips)
        strip->setBackdropColour (background);
}

void FixtureBox::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced (0.5f);

    g.setColour (background);
    g.fillRoundedRectangle (bounds, 8.0f);

    // Slightly lighter header band.
    auto header = getLocalBounds().removeFromTop (headerHeight).toFloat();
    g.setColour (background.brighter (0.12f));
    g.fillRoundedRectangle (header.reduced (0.5f), 8.0f);
    g.fillRect (header.withTop (header.getBottom() - 8.0f));

    g.setColour (background.contrasting (0.5f).withAlpha (0.45f));
    g.drawRoundedRectangle (bounds, 8.0f, 1.0f);

    auto textArea = getLocalBounds().removeFromTop (headerHeight);
    textArea.removeFromLeft (collapseButton.getWidth() + 6);
    textArea.removeFromRight (soloButton.getWidth() + muteButton.getWidth() + 10);

    g.setColour (textColour);
    g.setFont (juce::FontOptions { 15.0f, juce::Font::bold });
    g.drawFittedText (groupName, textArea, juce::Justification::centredLeft, 1);

    if (collapsed)
    {
        g.setColour (textColour.withAlpha (0.55f));
        g.setFont (juce::FontOptions { 12.0f });
        g.drawFittedText (juce::String (getChannelCount()) + " fixture(s)",
                          getLocalBounds().reduced (10, 0).withTrimmedTop (headerHeight),
                          juce::Justification::centred, 1);
    }
}

void FixtureBox::resized()
{
    auto header = getLocalBounds().removeFromTop (headerHeight).reduced (4, 4);

    collapseButton.setBounds (header.removeFromLeft (22));
    header.removeFromRight (4);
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
}

void FixtureBox::mouseUp (const juce::MouseEvent&)
{
    if (! dragging)
        return;

    dragging = false;

    if (auto* group = processor.getPatch().findGroup (groupName))
    {
        auto copy = *group;
        copy.x = getX();
        copy.y = getY();
        processor.getPatch().touchGroup (copy);
        processor.patchChanged();
    }
}
