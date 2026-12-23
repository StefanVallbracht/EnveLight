#include "DeviceSelectionDialog.h"

DeviceSelectionDialog::DeviceSelectionDialog()
{
    setOpaque (false);
    setAlwaysOnTop (true);
    setWantsKeyboardFocus (true);

    deviceBox.setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff2A0A0A));
    deviceBox.setColour (juce::ComboBox::textColourId, juce::Colours::white);
    deviceBox.setColour (juce::ComboBox::outlineColourId, juce::Colours::white.withAlpha (0.25f));
    deviceBox.setColour (juce::ComboBox::focusedOutlineColourId, juce::Colour (0xff960019));
    deviceBox.setColour (juce::ComboBox::arrowColourId, juce::Colour (0xffE6C4C4));
    deviceBox.setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff220707));
    deviceBox.setColour (juce::PopupMenu::textColourId, juce::Colours::white);
    deviceBox.setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff960019));
    deviceBox.setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    deviceBox.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    deviceBox.setTooltip ("Select the FTDI interface to use for DMX output");
    deviceBox.onChange = [this]
    {
        if (! updatingSelection)
            updateSelectionDetails();
    };
    addAndMakeVisible (deviceBox);

    detailLabel.setFont (juce::FontOptions { 12.5f });
    detailLabel.setColour (juce::Label::textColourId, juce::Colour (0xffB08C8C));
    detailLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (detailLabel);

    for (auto* button : { &cancelButton, &connectButton })
    {
        button->setColour (juce::TextButton::buttonColourId, juce::Colour (0xff3A0D0D));
        button->setColour (juce::TextButton::textColourOffId, juce::Colour (0xffD8BEBE));
        button->setMouseCursor (juce::MouseCursor::PointingHandCursor);
        addAndMakeVisible (button);
    }

    cancelButton.setTooltip ("Stay disconnected");
    connectButton.setTooltip ("Connect to the selected DMX interface");
    connectButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff960019));
    connectButton.setColour (juce::TextButton::textColourOffId, juce::Colours::white);

    cancelButton.onClick = [this] { cancelSelection(); };
    connectButton.onClick = [this] { acceptSelection(); };

    setSize (484, 300);
}

void DeviceSelectionDialog::open (const std::vector<ConnectionPolicy::DeviceInfo>& foundDevices,
                                  const juce::String& preselectedKey,
                                  AcceptCallback acceptCallback,
                                  CancelCallback cancelCallback)
{
    onAccept = std::move (acceptCallback);
    onCancel = std::move (cancelCallback);

    refreshItems (foundDevices, preselectedKey, false);
    resized();
    setVisible (true);
    toFront (true);
    repaint();
}

void DeviceSelectionDialog::updateDevices (
    const std::vector<ConnectionPolicy::DeviceInfo>& foundDevices,
    const juce::String& preselectedKey)
{
    bool sameKeys = keys.size() == static_cast<int> (foundDevices.size());

    if (sameKeys)
        for (size_t i = 0; i < foundDevices.size(); ++i)
            if (keys[static_cast<int> (i)] != foundDevices[i].getKey())
            {
                sameKeys = false;
                break;
            }

    if (sameKeys)
        return;

    refreshItems (foundDevices, preselectedKey, true);
}

void DeviceSelectionDialog::refreshItems (
    const std::vector<ConnectionPolicy::DeviceInfo>& foundDevices,
    const juce::String& preferredKey,
    bool keepCurrentSelection)
{
    const auto currentKey = keepCurrentSelection ? getSelectedKey() : juce::String();

    devices = foundDevices;
    keys.clear();

    const juce::ScopedValueSetter<bool> guard (updatingSelection, true);
    deviceBox.clear (juce::dontSendNotification);

    for (size_t i = 0; i < devices.size(); ++i)
    {
        keys.add (devices[i].getKey());
        deviceBox.addItem (devices[i].getDisplayName(), static_cast<int> (i) + 1);
    }

    int selected = keys.indexOf (currentKey);

    if (selected < 0)
        selected = keys.indexOf (preferredKey);

    if (selected < 0 && ! keys.isEmpty())
        selected = 0;

    if (selected >= 0)
        deviceBox.setSelectedId (selected + 1, juce::dontSendNotification);
    else
        deviceBox.setSelectedId (0, juce::dontSendNotification);

    connectButton.setEnabled (! keys.isEmpty());
    connectButton.setAlpha (keys.isEmpty() ? 0.4f : 1.0f);

    updateSelectionDetails();
}

void DeviceSelectionDialog::updateSelectionDetails()
{
    const auto index = deviceBox.getSelectedItemIndex();

    if (index < 0 || index >= static_cast<int> (devices.size()))
    {
        detailLabel.setText ("No interface available", juce::dontSendNotification);
        return;
    }

    const auto& device = devices[static_cast<size_t> (index)];

    if (device.serialNumber.isNotEmpty())
        detailLabel.setText ("Serial number: " + device.serialNumber, juce::dontSendNotification);
    else
        detailLabel.setText ("No serial number - matched by USB location "
                                 + device.location,
                             juce::dontSendNotification);
}

juce::String DeviceSelectionDialog::getSelectedKey() const
{
    const auto index = deviceBox.getSelectedItemIndex();

    if (index < 0 || index >= keys.size())
        return {};

    return keys[index];
}

void DeviceSelectionDialog::paint (juce::Graphics& g)
{
    const auto outer = getLocalBounds().toFloat();
    const auto panel = outer.reduced (12.0f);

    // Soft drop shadow so the popup lifts off the editor behind it.
    const juce::DropShadow shadow (juce::Colours::black.withAlpha (0.55f), 16, { 0, 6 });
    shadow.drawForRectangle (g, getLocalBounds().reduced (12));

    g.setColour (juce::Colour (0xff220707).withAlpha (0.98f));
    g.fillRoundedRectangle (panel, 10.0f);

    g.setColour (juce::Colours::white.withAlpha (0.35f));
    g.drawRoundedRectangle (panel.reduced (0.5f), 10.0f, 1.0f);

    // Red accent bar next to the heading.
    const auto accent = juce::Rectangle<float> (static_cast<float> (headingArea.getX()),
                                                 static_cast<float> (headingArea.getY() + 3),
                                                 4.0f,
                                                 static_cast<float> (headingArea.getHeight() - 6));
    g.setColour (juce::Colour (0xff960019));
    g.fillRoundedRectangle (accent, 2.0f);

    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions { 19.0f, juce::Font::bold });
    g.drawFittedText ("Select DMX interface",
                      headingArea.withTrimmedLeft (12),
                      juce::Justification::centredLeft, 1);

    g.setColour (juce::Colour (0xffE6C4C4));
    g.setFont (juce::FontOptions { 14.0f });
    g.drawFittedText (juce::String (static_cast<int> (devices.size()))
                          + " FTDI devices found. Choose the interface EnveLight should use "
                            "for DMX output.",
                      infoArea, juce::Justification::topLeft, 2);

    g.setColour (juce::Colour (0xffB08C8C));
    g.setFont (juce::FontOptions { 13.0f });
    g.drawFittedText ("EnveLight remembers this interface and reconnects automatically. "
                      "After a manual disconnect, Connect lets you choose again.",
                      noticeArea, juce::Justification::centredLeft, 3);
}

void DeviceSelectionDialog::resized()
{
    auto area = getLocalBounds().reduced (12).reduced (20, 16);

    headingArea = area.removeFromTop (26);
    area.removeFromTop (4);
    infoArea = area.removeFromTop (40);
    area.removeFromTop (8);

    deviceBox.setBounds (area.removeFromTop (34));
    area.removeFromTop (6);
    detailLabel.setBounds (area.removeFromTop (18));
    area.removeFromTop (8);

    auto buttonRow = area.removeFromBottom (32);
    connectButton.setBounds (buttonRow.removeFromRight (100));
    buttonRow.removeFromRight (8);
    cancelButton.setBounds (buttonRow.removeFromRight (84));

    noticeArea = area.reduced (0, 2);
}

void DeviceSelectionDialog::mouseDown (const juce::MouseEvent& event)
{
    // Drag the popup by its header.
    if (event.y < 50)
        dragger.startDraggingComponent (this, event);
}

void DeviceSelectionDialog::mouseMove (const juce::MouseEvent& event)
{
    setMouseCursor (event.y < 50 ? juce::MouseCursor::DraggingHandCursor
                                 : juce::MouseCursor::NormalCursor);
}

void DeviceSelectionDialog::mouseDrag (const juce::MouseEvent& event)
{
    dragger.dragComponent (this, event, &constrainer);
}

void DeviceSelectionDialog::mouseExit (const juce::MouseEvent&)
{
    setMouseCursor (juce::MouseCursor::NormalCursor);
}

bool DeviceSelectionDialog::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey)
    {
        cancelSelection();
        return true;
    }

    if (key == juce::KeyPress::returnKey)
    {
        acceptSelection();
        return true;
    }

    return false;
}

void DeviceSelectionDialog::acceptSelection()
{
    const auto key = getSelectedKey();

    if (key.isEmpty())
        return;

    setVisible (false);

    if (onAccept != nullptr)
        onAccept (key);
}

void DeviceSelectionDialog::cancelSelection()
{
    setVisible (false);

    if (onCancel != nullptr)
        onCancel();
}
