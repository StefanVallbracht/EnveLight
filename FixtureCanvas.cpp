#include "FixtureCanvas.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <vector>

namespace
{
    constexpr int canvasMargin = 16;
    constexpr juce::uint32 canvasBackground = 0xff320A0A;
}

FixtureCanvas::FixtureCanvas (EnveLightAudioProcessor& processorToUse,
                              juce::AudioProcessorValueTreeState& valueTreeStateToUse)
    : processor (processorToUse),
      valueTreeState (valueTreeStateToUse)
{
    // The editor paints the rounded canvas background behind the viewport, so
    // the canvas itself only draws the dot grid.
    setOpaque (false);
}

FixtureCanvas::~FixtureCanvas()
{
    cancelPendingUpdate();
}

void FixtureCanvas::setHideUnpatched (bool shouldHide)
{
    if (hideUnpatched == shouldHide)
        return;

    hideUnpatched = shouldHide;
    rebuild();
}

void FixtureCanvas::setAvailableWidth (int width)
{
    availableWidth = juce::jmax (300, width);
    layoutContent();
}

void FixtureCanvas::rebuild()
{
    freeStrips.clear();
    boxes.clear();
    draggedBox = nullptr;
    removeAllChildren();

    auto& patch = processor.getPatch();

    std::map<juce::String, FixtureBox*> boxByName;

    for (int index = 0; index < patch.getNumGroups(); ++index)
    {
        const auto& group = patch.getGroups()[static_cast<size_t> (index)];

        if (group.name.isEmpty())
            continue;

        const auto slot = index + 1;
        auto box = std::make_unique<FixtureBox> (processor, valueTreeState,
                                                 group.name, slot);

        box->onOpenPatch = [this] (int channel)
        {
            if (onOpenPatch != nullptr)
                onOpenPatch (channel);
        };

        box->onEditColour = [this] (const juce::String& name)
        {
            if (onEditGroupColour != nullptr)
                onEditGroupColour (name);
        };

        box->onPreviewChanged = [this]
        {
            scheduleLiveBackgroundRefresh();
        };

        box->onDragStart = [this] (FixtureBox& dragged)
        {
            draggedBox = &dragged;
        };

        box->onDragEnd = [this] (FixtureBox& dragged)
        {
            finishBoxDrag (dragged);
        };

        addAndMakeVisible (*box);
        boxByName[group.name] = box.get();
        boxes.push_back (std::move (box));
    }

    for (int channel = 1; channel <= PatchData::numChannels; ++channel)
    {
        const auto& info = patch.getChannel (channel);

        if (hideUnpatched && ! info.hasMetadata())
            continue;

        if (info.group.isNotEmpty())
        {
            const auto found = boxByName.find (info.group);

            if (found != boxByName.end())
            {
                found->second->addChannel (channel);
                continue;
            }
        }

        auto strip = std::make_unique<ChannelStrip> (processor, valueTreeState, channel);
        strip->setBackdropColour (juce::Colour (canvasBackground));
        strip->onOpenPatch = [this] (int changedChannel)
        {
            if (onOpenPatch != nullptr)
                onOpenPatch (changedChannel);
        };

        addAndMakeVisible (*strip);
        freeStrips.push_back (std::move (strip));
    }

    layoutContent();
    refreshLiveBackgrounds();
}

void FixtureCanvas::refreshLiveBackgrounds()
{
    // Resolve solo/mute once for the whole burst of parameter updates, then
    // refresh every group from the same snapshot.
    const auto mixState = processor.getMixState();

    for (auto& box : boxes)
        box->updateLiveBackground (mixState);
}

void FixtureCanvas::scheduleLiveBackgroundRefresh()
{
    // Coalesce level, solo and mute updates into one shared UI update: even if
    // dozens of channels change in one audio block, all groups are computed
    // once before the next repaint.
    triggerAsyncUpdate();
}

void FixtureCanvas::handleAsyncUpdate()
{
    refreshLiveBackgrounds();
}

void FixtureCanvas::layoutContent()
{
    if (layingOut)
        return;

    const juce::ScopedValueSetter<bool> guard (layingOut, true);

    const auto baseWidth = juce::jmax (availableWidth, 800);
    const auto gap = FixtureBox::stripGap;
    const auto stripWidth = FixtureBox::stripWidth;
    const auto stripHeight = FixtureBox::stripHeight;

    const auto columns = juce::jmax (1,
        (baseWidth - canvasMargin * 2 + gap) / (stripWidth + gap));

    // Group boxes add their own padding, so they get slightly fewer columns
    // than the free-channel grid to avoid overflowing the canvas.
    const auto maxBoxColumns = juce::jmax (1,
        (baseWidth - canvasMargin * 2 - FixtureBox::boxPadding * 2 + gap)
            / (stripWidth + gap));

    int contentRight = baseWidth;
    int contentBottom = canvasMargin;

    // Groups (patched fixtures) come first.
    int flowX = canvasMargin;
    int flowY = canvasMargin;
    int flowRowHeight = 0;

    for (auto& box : boxes)
    {
        const auto boxColumns = box->getPreferredColumns (maxBoxColumns);
        const auto width = FixtureBox::widthForColumns (boxColumns);
        const auto height = FixtureBox::heightForChannels (box->getChannelCount(),
                                                           boxColumns);

        if (flowX > canvasMargin && flowX + width > baseWidth - canvasMargin)
        {
            flowX = canvasMargin;
            flowY += flowRowHeight + gap;
            flowRowHeight = 0;
        }

        box->setBounds (flowX, flowY, width, height);
        box->layoutStrips (boxColumns);

        flowX += width + gap;
        flowRowHeight = juce::jmax (flowRowHeight, height);

        contentRight = juce::jmax (contentRight, flowX - gap + canvasMargin);
    }

    if (! boxes.empty())
        contentBottom = flowY + flowRowHeight;

    // Ungrouped channels follow in a responsive grid.
    const int freeTop = contentBottom + canvasMargin;

    for (int index = 0; index < static_cast<int> (freeStrips.size()); ++index)
    {
        const auto column = index % columns;
        const auto row = index / columns;

        freeStrips[static_cast<size_t> (index)]->setBounds (
            canvasMargin + column * (stripWidth + gap),
            freeTop + row * (stripHeight + gap),
            stripWidth, stripHeight);
    }

    if (! freeStrips.empty())
    {
        const auto rows = (static_cast<int> (freeStrips.size()) + columns - 1) / columns;
        contentBottom = freeTop + rows * (stripHeight + gap) - gap;
    }

    setSize (contentRight, juce::jmax (contentBottom + canvasMargin, 320));
}

void FixtureCanvas::finishBoxDrag (FixtureBox& box)
{
    if (draggedBox == &box)
        draggedBox = nullptr;

    const auto centre = box.getBounds().getCentre();

    juce::StringArray visibleNames;

    for (const auto& other : boxes)
        visibleNames.add (other->getGroupName());

    int before = 0;

    for (const auto& other : boxes)
    {
        if (other.get() == &box)
            continue;

        const auto otherCentre = other->getBounds().getCentre();
        const auto sameRow = std::abs (otherCentre.y - centre.y)
                             < FixtureBox::stripHeight / 3;

        const auto isBefore = sameRow ? otherCentre.x < centre.x
                                      : otherCentre.y < centre.y;

        if (isBefore)
            ++before;
    }

    auto& patch = processor.getPatch();
    auto patchIndex = patch.getNumGroups();

    if (before < visibleNames.size())
        patchIndex = patch.getGroupIndex (visibleNames[before]);

    if (patch.moveGroup (box.getGroupName(), patchIndex))
    {
        processor.patchChanged();
    }
    else
    {
        // Dropped onto its own slot: snap back to the computed position.
        layoutContent();
    }
}

void FixtureCanvas::paint (juce::Graphics& g)
{
    // A faint dot grid makes the canvas easier to read.
    g.setColour (juce::Colours::white.withAlpha (0.05f));

    for (int y = canvasMargin; y < getHeight(); y += 24)
        for (int x = canvasMargin; x < getWidth(); x += 24)
            g.fillRect (x, y, 1, 1);
}

void FixtureCanvas::resized()
{
    layoutContent();
}
