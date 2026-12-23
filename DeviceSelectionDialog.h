#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "ConnectionPolicy.h"

#include <functional>
#include <vector>

// In-editor popup shown when several FTDI devices are attached and EnveLight
// needs the user to pick the DMX interface. The choice is remembered and
// reconnects automatically; after a manual disconnect, Connect asks again.
class DeviceSelectionDialog : public juce::Component
{
public:
    using AcceptCallback = std::function<void (const juce::String& deviceKey)>;
    using CancelCallback = std::function<void()>;

    DeviceSelectionDialog();
    ~DeviceSelectionDialog() override = default;

    void open (const std::vector<ConnectionPolicy::DeviceInfo>& foundDevices,
               const juce::String& preselectedKey,
               AcceptCallback acceptCallback,
               CancelCallback cancelCallback);

    // Refreshes the list while the popup stays open (devices plugged/unplugged).
    void updateDevices (const std::vector<ConnectionPolicy::DeviceInfo>& foundDevices,
                        const juce::String& preselectedKey);

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& event) override;
    void mouseMove (const juce::MouseEvent& event) override;
    void mouseDrag (const juce::MouseEvent& event) override;
    void mouseExit (const juce::MouseEvent& event) override;
    bool keyPressed (const juce::KeyPress& key) override;

private:
    void refreshItems (const std::vector<ConnectionPolicy::DeviceInfo>& foundDevices,
                       const juce::String& preferredKey,
                       bool keepCurrentSelection);
    void updateSelectionDetails();
    void acceptSelection();
    void cancelSelection();
    juce::String getSelectedKey() const;

    std::vector<ConnectionPolicy::DeviceInfo> devices;
    juce::StringArray keys;
    AcceptCallback onAccept;
    CancelCallback onCancel;
    bool updatingSelection = false;

    juce::ComboBox deviceBox;
    juce::Label detailLabel;

    juce::TextButton cancelButton { "Cancel" };
    juce::TextButton connectButton { "Connect" };

    juce::Rectangle<int> headingArea;
    juce::Rectangle<int> infoArea;
    juce::Rectangle<int> noticeArea;

    juce::ComponentDragger dragger;
    juce::ComponentBoundsConstrainer constrainer;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DeviceSelectionDialog)
};
