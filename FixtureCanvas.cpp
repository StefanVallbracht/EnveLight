#include "FixtureCanvas.h"

#include <algorithm>
#include <map>

namespace
{
    constexpr int canvasMargin = 16;
    constexpr juce::uint32 canvasBackground = 0xff5c6868;
}

FixtureCanvas::FixtureCanvas (GarageLightsAudioProcessor& processorToUse,
                              juce::AudioProcessorValueTreeState& valueTreeStateToUse)
    : processor (processorToUse),
      valueTreeState (valueTreeStateToUse)
{
    setOpaque (true);
}

FixtureCanvas::~FixtureCanvas() = default;

void FixtureCanvas::setHideUnpatched (bool shouldHide)
{
    if (hideUnpatched == shouldHide)
        return;

    hideUnpatched = shouldHide;
    rebuild();
}

void FixtureCanvas::setAvailableWidth (int width)
{
    const auto safeWidth = juce::jmax (300, width);

    if (availableWidth == safeWidth)
    {
        layoutContent();
        return;
    }

    availableWidth = safeWidth;
    layoutContent();
}

void FixtureCanvas::rebuild()
{
    freeStrips.clear();
    boxes.clear();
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

        addAndMakeVisible (*box);
        boxByName[group.name] = box.get();
        boxes.push_back (std::move (box));
    }

    for (int channel = 1; channel <= PatchData::numChannels; ++channel)
    {
        const auto& info = patch.getChannel (channel);

        if (hideUnpatched && info.label.trim().isEmpty())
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

    if (hideUnpatched)
    {
        boxes.erase (std::remove_if (boxes.begin(), boxes.end(),
                                     [] (const std::unique_ptr<FixtureBox>& box)
                                     {
                                         return box->getChannelCount() == 0;
                                     }),
                     boxes.end());
    }

    layoutContent();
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

    int contentRight = baseWidth;
    int contentBottom = canvasMargin;

    for (int index = 0; index < static_cast<int> (freeStrips.size()); ++index)
    {
        const auto column = index % columns;
        const auto row = index / columns;

        freeStrips[static_cast<size_t> (index)]->setBounds (
            canvasMargin + column * (stripWidth + gap),
            canvasMargin + row * (stripHeight + gap),
            stripWidth, stripHeight);
    }

    if (! freeStrips.empty())
    {
        const auto rows = (static_cast<int> (freeStrips.size()) + columns - 1) / columns;
        contentBottom = canvasMargin + rows * (stripHeight + gap) - gap;
    }

    int flowX = canvasMargin;
    int flowY = contentBottom + canvasMargin;
    int flowRowHeight = 0;

    auto& patch = processor.getPatch();

    for (auto& box : boxes)
    {
        const auto boxColumns = box->getPreferredColumns();
        const auto width = FixtureBox::widthForColumns (boxColumns);
        const auto height = FixtureBox::heightForChannels (box->getChannelCount(),
                                                           boxColumns,
                                                           box->isCollapsed());

        int x = -1;
        int y = -1;

        if (const auto* group = patch.findGroup (box->getGroupName()))
        {
            x = group->x;
            y = group->y;
        }

        if (x < 0 || y < 0)
        {
            if (flowX > canvasMargin && flowX + width > baseWidth - canvasMargin)
            {
                flowX = canvasMargin;
                flowY += flowRowHeight + gap;
                flowRowHeight = 0;
            }

            x = flowX;
            y = flowY;
            flowX += width + gap;
            flowRowHeight = juce::jmax (flowRowHeight, height);
        }

        box->setBounds (x, y, width, height);
        box->layoutStrips (boxColumns);

        contentRight = juce::jmax (contentRight, x + width + canvasMargin);
        contentBottom = juce::jmax (contentBottom, y + height + canvasMargin);
    }

    setSize (contentRight, juce::jmax (contentBottom, 320));
}

void FixtureCanvas::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (canvasBackground));

    // A faint dot grid makes the draggable canvas easier to read.
    g.setColour (juce::Colours::white.withAlpha (0.05f));

    for (int y = canvasMargin; y < getHeight(); y += 24)
        for (int x = canvasMargin; x < getWidth(); x += 24)
            g.fillRect (x, y, 1, 1);
}

void FixtureCanvas::resized()
{
    layoutContent();
}
