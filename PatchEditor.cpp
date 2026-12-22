#include "PatchEditor.h"

#include "ColourUtils.h"

namespace
{
    constexpr int rowHeight = 26;
    constexpr int rowGap = 6;
    constexpr int groupBoxWidth = 140;
    constexpr int navButtonWidth = 30;
    constexpr int navButtonGap = 6;
    constexpr int navGroupWidth = navButtonWidth * 2 + navButtonGap;

    void configureEditor (juce::TextEditor& editor, bool multiLine,
                          const juce::String& placeholder)
    {
        editor.setMultiLine (multiLine);
        editor.setReturnKeyStartsNewLine (multiLine);
        editor.setFont (juce::FontOptions { 15.0f });
        editor.setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff2A0A0A));
        editor.setColour (juce::TextEditor::textColourId, juce::Colours::white);
        editor.setColour (juce::TextEditor::outlineColourId, juce::Colours::white.withAlpha (0.18f));
        editor.setColour (juce::TextEditor::highlightColourId, juce::Colour (0xff960019));
        editor.setTextToShowWhenEmpty (placeholder, juce::Colours::white.withAlpha (0.35f));
    }

    void configureBox (juce::ComboBox& box)
    {
        box.setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff2A0A0A));
        box.setColour (juce::ComboBox::textColourId, juce::Colours::white);
        box.setColour (juce::ComboBox::outlineColourId, juce::Colours::white.withAlpha (0.2f));
        box.setColour (juce::ComboBox::arrowColourId, juce::Colours::white.withAlpha (0.7f));
        box.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    juce::String describeChannelList (const std::vector<int>& channels)
    {
        if (channels.empty())
            return "Invalid channel range";

        if (channels.size() == 1)
            return "Channel " + juce::String (channels.front());

        bool contiguous = true;

        for (size_t index = 1; index < channels.size(); ++index)
            if (channels[index] != channels[index - 1] + 1)
            {
                contiguous = false;
                break;
            }

        juce::String range;

        if (contiguous)
        {
            range = juce::String (channels.front()) + "-"
                  + juce::String (channels.back());
        }
        else
        {
            juce::StringArray parts;

            for (size_t index = 0; index < channels.size() && index < 3; ++index)
                parts.add (juce::String (channels[index]));

            if (channels.size() > 3)
                parts.add ("...");

            range = parts.joinIntoString (", ");
        }

        return "Channels " + range + " (" + juce::String (static_cast<int> (channels.size()))
             + ")";
    }

    // "Front 1" becomes "Front" so applying a numbered range again does not
    // produce "Front 1 1", but names such as "PAR64" stay untouched.
    juce::String stripTrailingNumber (const juce::String& text)
    {
        const auto trimmed = text.trim();
        auto end = trimmed.length();

        while (end > 0 && juce::CharacterFunctions::isDigit (trimmed[end - 1]))
            --end;

        if (end == trimmed.length() || end == 0)
            return trimmed;

        if (! juce::CharacterFunctions::isWhitespace (trimmed[end - 1]))
            return trimmed;

        return trimmed.substring (0, end - 1).trimEnd();
    }
}

PatchEditor::PatchEditor (PatchData& patchData,
                          ColourRequest colourRequestToUse,
                          std::function<void()> patchChanged,
                          HideUnpatchedProvider hideUnpatchedProvider,
                          std::function<void (int)> channelChanged)
    : patch (patchData),
      colourRequest (std::move (colourRequestToUse)),
      onPatchChanged (std::move (patchChanged)),
      hideUnpatched (std::move (hideUnpatchedProvider)),
      onChannelChanged (std::move (channelChanged))
{
    configureEditor (channelsEditor, false, "e.g. 12-19");
    channelsEditor.setTooltip ("One channel, a range (12-19) or a list (12, 14, 20-22)");
    channelsEditor.onTextChange = [this] { updateRangeFeedback(); };
    configureEditor (labelEditor, false, "e.g. Color, Fog");
    labelEditor.setTooltip ("Name shown above the channel's brightness bar");
    configureEditor (fixtureEditor, false, "e.g. PAR 64");
    fixtureEditor.setTooltip ("Fixture type, e.g. PAR 64");
    configureEditor (groupEditor, false, "Group Name");
    groupEditor.setTooltip ("Group name; leave empty to keep the channel ungrouped");
    configureEditor (notesEditor, true, "Notes for this channel...");
    notesEditor.setTooltip ("Notes for this channel (stored in the patch only)");

    configureBox (colourBox);
    colourBox.addItemList (PatchData::getColourNames(), 1);
    colourBox.setSelectedId (1, juce::dontSendNotification);
    colourBox.setTooltip ("Quick colour from the patch palette");
    colourBox.onChange = [this]
    {
        if (updatingFields)
            return;

        const auto hexes = PatchData::getColourHexes();
        const auto selected = colourBox.getSelectedId();

        colourHex = (selected > 1 && selected <= hexes.size())
                      ? hexes[selected - 1]
                      : juce::String();

        updateColourButton();

        if (colourHex.isEmpty())
        {
            for (auto target : getTargetChannels())
            {
                auto info = patch.getChannel (target);
                info.colour.clear();
                patch.setChannel (target, info);
            }

            if (onPatchChanged != nullptr)
                onPatchChanged();
        }
        else
        {
            applyColour (ColourUtils::fromHex (colourHex, juce::Colours::white));
        }
    };

    configureBox (fixtureBox);
    fixtureBox.setTooltip ("Pick a fixture already used in the patch");
    fixtureBox.onChange = [this]
    {
        if (updatingFields)
            return;

        fixtureEditor.setText (fixtureBox.getText().trim(), false);
    };

    configureBox (groupBox);
    groupBox.setTooltip ("Pick an existing group");
    groupBox.onChange = [this]
    {
        if (updatingFields)
            return;

        const auto name = groupBox.getText().trim();
        groupEditor.setText (name, false);
    };

    addAndMakeVisible (channelsEditor);
    addAndMakeVisible (labelEditor);
    addAndMakeVisible (fixtureEditor);
    addAndMakeVisible (groupEditor);
    addAndMakeVisible (fixtureBox);
    addAndMakeVisible (groupBox);
    addAndMakeVisible (notesEditor);
    addAndMakeVisible (colourBox);
    addAndMakeVisible (colourButton);
    addAndMakeVisible (masterButton);
    addAndMakeVisible (ignoreForLiveBackgroundButton);
    addAndMakeVisible (clearButton);
    addAndMakeVisible (cancelButton);
    addAndMakeVisible (applyButton);
    addAndMakeVisible (previousButton);
    addAndMakeVisible (nextButton);

    masterButton.setColour (juce::ToggleButton::textColourId, juce::Colours::white);
    masterButton.setColour (juce::ToggleButton::tickColourId, juce::Colour (0xff960019));
    masterButton.setTooltip ("Use this channel as the group's brightness master (scales the live background, not the colour mix). Only one master per group. Cannot be combined with 'Exclude from live background mix'.");

    ignoreForLiveBackgroundButton.setColour (juce::ToggleButton::textColourId,
                                             juce::Colours::white);
    ignoreForLiveBackgroundButton.setColour (juce::ToggleButton::tickColourId,
                                             juce::Colour (0xff960019));
    ignoreForLiveBackgroundButton.setTooltip ("Leave this channel out of the group's live background colour, e.g. for strobe or effect channels. DMX output and its own brightness bar are unaffected. Cannot be combined with 'Master dimmer'.");

    colourButton.setTooltip ("Choose the colour for the title and brightness bar");
    colourButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff960019));
    colourButton.setColour (juce::TextButton::textColourOffId, juce::Colours::white);

    previousButton.setTooltip ("Previous patch");
    nextButton.setTooltip ("Next patch");
    clearButton.setTooltip ("Clear all fields (then Apply to save)");
    cancelButton.setTooltip ("Discard changes and close");
    applyButton.setTooltip ("Save this channel's patch and close");

    for (juce::Button* button : { static_cast<juce::Button*> (&colourButton),
                                  static_cast<juce::Button*> (&masterButton),
                                  static_cast<juce::Button*> (&ignoreForLiveBackgroundButton),
                                  static_cast<juce::Button*> (&clearButton),
                                  static_cast<juce::Button*> (&cancelButton),
                                  static_cast<juce::Button*> (&applyButton),
                                  static_cast<juce::Button*> (&previousButton),
                                  static_cast<juce::Button*> (&nextButton) })
        button->setMouseCursor (juce::MouseCursor::PointingHandCursor);

    for (auto* button : { &clearButton, &cancelButton, &applyButton,
                          &previousButton, &nextButton })
    {
        button->setColour (juce::TextButton::buttonColourId, juce::Colour (0xff3A0D0D));
        button->setColour (juce::TextButton::textColourOffId, juce::Colour (0xffD8BEBE));
    }

    colourButton.addListener (this);
    masterButton.addListener (this);
    ignoreForLiveBackgroundButton.addListener (this);
    clearButton.addListener (this);
    cancelButton.addListener (this);
    applyButton.addListener (this);
    previousButton.addListener (this);
    nextButton.addListener (this);

    setSize (440, 430);
    loadFields();
    updateNavigationButtons();
}

PatchEditor::~PatchEditor()
{
    colourButton.removeListener (this);
    masterButton.removeListener (this);
    ignoreForLiveBackgroundButton.removeListener (this);
    clearButton.removeListener (this);
    cancelButton.removeListener (this);
    applyButton.removeListener (this);
    previousButton.removeListener (this);
    nextButton.removeListener (this);
}

void PatchEditor::setChannel (int newChannel)
{
    channel = juce::jlimit (1, PatchData::numChannels, newChannel);
    loadFields();
    updateNavigationButtons();
    repaint();
}

void PatchEditor::refreshLists()
{
    const auto currentGroup = groupEditor.getText().trim();
    const auto channelGroup = patch.getChannel (channel).group;

    // A rename updates the channel's group name. Follow it if the field still
    // shows the name it was loaded with; a name typed by the user stays.
    if (currentGroup == loadedGroup && currentGroup != channelGroup)
    {
        const juce::ScopedValueSetter<bool> guard (updatingFields, true);
        groupEditor.setText (channelGroup, false);
        loadedGroup = channelGroup;
    }

    refreshGroupBox();
    refreshFixtureBox();
}

void PatchEditor::refreshNavigation()
{
    updateNavigationButtons();
}

void PatchEditor::paint (juce::Graphics& g)
{
    g.setColour (juce::Colour (0xff220707).withAlpha (0.98f));
    g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (1.0f), 8.0f);

    g.setColour (juce::Colours::white.withAlpha (0.35f));
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1.0f), 8.0f, 1.0f);

    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions { 18.0f, juce::Font::bold });
    g.drawFittedText ("Patch - " + describeChannelList (getTargetChannels()),
                      14, 8, getWidth() - 28 - navGroupWidth - 10, 26,
                      juce::Justification::centredLeft, 1);
}

void PatchEditor::resized()
{
    auto navRow = juce::Rectangle<int> (0, 8, getWidth() - 14, 26);
    nextButton.setBounds (navRow.removeFromRight (navButtonWidth));
    navRow.removeFromRight (navButtonGap);
    previousButton.setBounds (navRow.removeFromRight (navButtonWidth));

    auto area = getLocalBounds().reduced (14);
    area.removeFromTop (32);

    auto rangeRow = area.removeFromTop (rowHeight);
    channelsEditor.setBounds (rangeRow);

    area.removeFromTop (rowGap);

    labelEditor.setBounds (area.removeFromTop (rowHeight));
    area.removeFromTop (rowGap);
    auto fixtureRow = area.removeFromTop (rowHeight);
    fixtureEditor.setBounds (fixtureRow.removeFromLeft (fixtureRow.getWidth()
                                                        - groupBoxWidth - 8));
    fixtureRow.removeFromLeft (8);
    fixtureBox.setBounds (fixtureRow);

    area.removeFromTop (rowGap);

    auto groupRow = area.removeFromTop (rowHeight);
    groupEditor.setBounds (groupRow.removeFromLeft (groupRow.getWidth()
                                                    - groupBoxWidth - 8));
    groupRow.removeFromLeft (8);
    groupBox.setBounds (groupRow);

    area.removeFromTop (rowGap);
    notesEditor.setBounds (area.removeFromTop (104));

    area.removeFromTop (rowGap);
    auto colourRow = area.removeFromTop (rowHeight);
    const auto paletteWidth = 156;
    colourButton.setBounds (colourRow.removeFromLeft (colourRow.getWidth()
                                                      - paletteWidth - 8));
    colourRow.removeFromLeft (8);
    colourBox.setBounds (colourRow);

    auto masterRow = area.removeFromTop (rowHeight);
    masterButton.setBounds (masterRow);

    auto excludeRow = area.removeFromTop (rowHeight);
    ignoreForLiveBackgroundButton.setBounds (excludeRow);

    auto buttons = area.removeFromBottom (30);
    const auto buttonWidth = (buttons.getWidth() - 16) / 3;
    clearButton.setBounds (buttons.removeFromLeft (buttonWidth));
    buttons.removeFromLeft (8);
    cancelButton.setBounds (buttons.removeFromLeft (buttonWidth));
    buttons.removeFromLeft (8);
    applyButton.setBounds (buttons);
}

void PatchEditor::buttonClicked (juce::Button* button)
{
    if (button == &applyButton)
    {
        commit();
        setVisible (false);
    }
    else if (button == &cancelButton)
    {
        loadFields();
        setVisible (false);
    }
    else if (button == &clearButton)
    {
        clearFields();
    }
    else if (button == &masterButton)
    {
        // The two background flags are mutually exclusive for new edits.
        if (masterButton.getToggleState())
            ignoreForLiveBackgroundButton.setToggleState (false,
                                                          juce::dontSendNotification);
    }
    else if (button == &ignoreForLiveBackgroundButton)
    {
        if (ignoreForLiveBackgroundButton.getToggleState())
            masterButton.setToggleState (false, juce::dontSendNotification);
    }
    else if (button == &previousButton)
    {
        goToAdjacentChannel (-1);
    }
    else if (button == &nextButton)
    {
        goToAdjacentChannel (1);
    }
    else if (button == &colourButton)
    {
        if (colourRequest == nullptr)
            return;

        const auto initial = colourHex.isEmpty()
                               ? juce::Colours::white
                               : ColourUtils::fromHex (colourHex, juce::Colours::white);

        juce::Component::SafePointer<PatchEditor> safeThis (this);

        colourRequest ("Patch colour", initial, juce::Colours::white,
                       [safeThis] (juce::Colour colour) mutable
                       {
                           if (safeThis == nullptr)
                               return;

                           safeThis->applyColour (colour);
                       });
    }
}

void PatchEditor::loadFields()
{
    {
        const juce::ScopedValueSetter<bool> guard (updatingFields, true);
        const auto info = patch.getChannel (channel);

        channelsEditor.setText (juce::String (channel), false);
        labelEditor.setText (info.label, false);
        fixtureEditor.setText (info.fixture, false);
        groupEditor.setText (info.group, false);
        loadedGroup = info.group;
        notesEditor.setText (info.notes, false);
        // Imported patches can contain both flags. Ignore wins, so show only
        // the exclusion and let Apply clean up the master flag.
        const auto exclude = info.ignoreForLiveBackground;
        masterButton.setToggleState (info.master && ! exclude,
                                     juce::dontSendNotification);
        ignoreForLiveBackgroundButton.setToggleState (exclude,
                                                      juce::dontSendNotification);

        colourHex = info.colour;

        refreshFixtureBox();
        refreshGroupBox();

        updateColourButton();
    }

    updateRangeFeedback();
}

void PatchEditor::mouseDown (const juce::MouseEvent& event)
{
    // Drag the overlay by its header, but let the nav buttons handle clicks.
    if (event.y < 34 && ! previousButton.getBounds().contains (event.position.toInt())
        && ! nextButton.getBounds().contains (event.position.toInt()))
        dragger.startDraggingComponent (this, event);
}

void PatchEditor::mouseMove (const juce::MouseEvent& event)
{
    const auto inDragHeader = event.y < 34
        && ! previousButton.getBounds().contains (event.position.toInt())
        && ! nextButton.getBounds().contains (event.position.toInt());
    setMouseCursor (inDragHeader ? juce::MouseCursor::DraggingHandCursor
                                 : juce::MouseCursor::NormalCursor);
}

void PatchEditor::mouseDrag (const juce::MouseEvent& event)
{
    dragger.dragComponent (this, event, &constrainer);
}

void PatchEditor::mouseExit (const juce::MouseEvent&)
{
    setMouseCursor (juce::MouseCursor::NormalCursor);
}

std::vector<int> PatchEditor::getTargetChannels() const
{
    return PatchData::parseChannelList (channelsEditor.getText());
}

void PatchEditor::updateRangeFeedback()
{
    if (updatingFields)
        return;

    const auto targets = getTargetChannels();
    const auto valid = ! targets.empty();

    channelsEditor.setColour (juce::TextEditor::outlineColourId,
                              valid ? juce::Colours::white.withAlpha (0.18f)
                                    : juce::Colour (0xff960019));
    channelsEditor.repaint();

    if (targets.empty())
        applyButton.setTooltip ("Enter a valid channel range first");
    else if (targets.size() == 1)
        applyButton.setTooltip ("Save this channel's patch and close");
    else
        applyButton.setTooltip ("Save these channels' patches and close");

    applyButton.setEnabled (valid);
    applyButton.setAlpha (valid ? 1.0f : 0.4f);

    // A master is a single channel per group, so it can only be edited for a
    // one-channel selection. For ranges the existing value is left untouched.
    masterButton.setEnabled (targets.size() == 1);
    masterButton.setAlpha (masterButton.isEnabled() ? 1.0f : 0.4f);
    repaint();
}

void PatchEditor::refreshGroupBox()
{
    const juce::ScopedValueSetter<bool> guard (updatingFields, true);
    groupBox.clear (juce::dontSendNotification);

    const auto names = patch.getGroupNames();
    groupBox.addItemList (names, 1);

    const auto current = groupEditor.getText().trim();
    groupBox.setSelectedId (names.indexOf (current) + 1, juce::dontSendNotification);

    if (current.isEmpty())
        groupBox.setText ("", juce::dontSendNotification);
}

void PatchEditor::refreshFixtureBox()
{
    const juce::ScopedValueSetter<bool> guard (updatingFields, true);
    fixtureBox.clear (juce::dontSendNotification);

    const auto names = patch.getFixtureNames();
    fixtureBox.addItemList (names, 1);

    const auto current = fixtureEditor.getText().trim();
    fixtureBox.setSelectedId (names.indexOf (current, true) + 1,
                              juce::dontSendNotification);

    if (current.isEmpty())
        fixtureBox.setText ("", juce::dontSendNotification);
}

void PatchEditor::applyColour (juce::Colour colour)
{
    const auto targets = getTargetChannels();

    if (targets.empty())
        return;

    colourHex = ColourUtils::toHex (colour);

    for (auto target : targets)
    {
        auto info = patch.getChannel (target);
        info.colour = colourHex;
        patch.setChannel (target, info);
    }

    updateColourButton();

    if (onPatchChanged != nullptr)
        onPatchChanged();
}

void PatchEditor::commit()
{
    const auto targets = getTargetChannels();

    if (targets.empty())
        return;

    const auto baseLabel = labelEditor.getText().trim();
    const auto fixture = fixtureEditor.getText().trim();
    const auto group = groupEditor.getText().trim();
    const auto notes = notesEditor.getText().trim();
    const auto singleTarget = targets.size() == 1;
    const auto master = singleTarget && masterButton.getToggleState();
    const auto exclude = ignoreForLiveBackgroundButton.getToggleState();

    juce::String labelStem = baseLabel;
    bool numbered = false;

    if (targets.size() > 1)
    {
        if (baseLabel.isNotEmpty())
        {
            numbered = true;
            labelStem = stripTrailingNumber (baseLabel);
        }
        else
        {
            // No explicit label: fall back to the group or fixture name so
            // multi-channel patches still get distinct, readable titles.
            const auto derived = group.isNotEmpty() ? group : fixture;
            numbered = derived.isNotEmpty();
            labelStem = derived;
        }
    }

    for (size_t index = 0; index < targets.size(); ++index)
    {
        auto info = patch.getChannel (targets[index]);

        info.label = numbered
                       ? labelStem + " " + juce::String (static_cast<int> (index) + 1)
                       : baseLabel;
        info.fixture = fixture;
        info.group = group;
        info.notes = notes;
        info.colour = colourHex;

        // The exclusion is per channel, so it also applies to ranges and lists.
        // It wins over a master flag, including one loaded from an older patch.
        info.ignoreForLiveBackground = exclude;

        // Ranges leave an existing master flag alone; only a single-channel
        // edit can explicitly set or clear it.
        if (exclude)
            info.master = false;
        else if (singleTarget)
            info.master = master;

        patch.setChannel (targets[index], info);

        // At most one master per group. Only a single-channel edit can set it,
        // so clear the flag on all other channels of this group.
        if (master && group.isNotEmpty())
        {
            for (int candidate = 1; candidate <= PatchData::numChannels; ++candidate)
            {
                if (candidate == targets[index])
                    continue;

                auto other = patch.getChannel (candidate);

                if (other.master && other.group == group)
                {
                    other.master = false;
                    patch.setChannel (candidate, other);
                }
            }
        }
    }

    patch.pruneEmptyGroups();

    if (onPatchChanged != nullptr)
        onPatchChanged();
}

void PatchEditor::clearFields()
{
    const juce::ScopedValueSetter<bool> guard (updatingFields, true);

    labelEditor.clear();
    fixtureEditor.clear();
    groupEditor.clear();
    notesEditor.clear();
    colourHex.clear();
    fixtureBox.setSelectedId (0, juce::dontSendNotification);
    groupBox.setSelectedId (0, juce::dontSendNotification);
    masterButton.setToggleState (false, juce::dontSendNotification);
    ignoreForLiveBackgroundButton.setToggleState (false, juce::dontSendNotification);
    updateColourButton();
}

void PatchEditor::updateColourButton()
{
    const auto colour = colourHex.isEmpty()
                          ? juce::Colours::white
                          : ColourUtils::fromHex (colourHex, juce::Colours::white);

    // Keep the palette dropdown in sync: a colour that is not one of the
    // palette entries (custom pick, or an eight-digit value) shows as None.
    const auto hexes = PatchData::getColourHexes();
    int selectedId = 1;

    for (int i = 1; i < hexes.size(); ++i)
    {
        if (colourHex.isNotEmpty() && hexes[i] == colourHex)
        {
            selectedId = i + 1;
            break;
        }
    }

    colourBox.setSelectedId (selectedId, juce::dontSendNotification);

    colourButton.setColour (juce::TextButton::buttonColourId, colour.darker (0.45f));
    colourButton.setColour (juce::TextButton::textColourOffId,
                            ColourUtils::readableTextColour (colour.darker (0.45f)));
    colourButton.setButtonText (colourHex.isEmpty() ? "Colour: default"
                                                    : "Colour: " + colourHex);
}

void PatchEditor::goToAdjacentChannel (int direction)
{
    const auto onlyPatched = hideUnpatched != nullptr && hideUnpatched();
    const auto target = patch.findAdjacentChannel (channel, direction, onlyPatched);

    if (target < 0)
        return;

    // Paging applies the current fields like "Apply" so nothing is lost.
    commit();
    setChannel (target);

    if (onChannelChanged != nullptr)
        onChannelChanged (target);
}

bool PatchEditor::canGoToAdjacentChannel (int direction) const
{
    const auto onlyPatched = hideUnpatched != nullptr && hideUnpatched();
    return patch.findAdjacentChannel (channel, direction, onlyPatched) >= 0;
}

void PatchEditor::updateNavigationButtons()
{
    const auto canGoBack = canGoToAdjacentChannel (-1);
    const auto canGoForward = canGoToAdjacentChannel (1);

    previousButton.setEnabled (canGoBack);
    previousButton.setAlpha (canGoBack ? 1.0f : 0.4f);
    nextButton.setEnabled (canGoForward);
    nextButton.setAlpha (canGoForward ? 1.0f : 0.4f);
}
