#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <vector>

#include "ColourEditorDialog.h"
#include "DeviceSelectionDialog.h"
#include "FixtureCanvas.h"
#include "GuiParams.h"
#include "PatchEditor.h"
#include "PluginProcessor.h"

class EnveLightAudioProcessorEditor : public juce::AudioProcessorEditor,
                                         private juce::ChangeListener,
                                         private juce::Timer
{
public:
    EnveLightAudioProcessorEditor (EnveLightAudioProcessor& p,
                                      juce::AudioProcessorValueTreeState& vts);
    ~EnveLightAudioProcessorEditor() override;

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent& event) override;
    void mouseUp (const juce::MouseEvent& event) override;
    void mouseExit (const juce::MouseEvent& event) override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster* source) override;
    void timerCallback() override;

    void updateConnectionStatus();
    void maybeShowDeviceDialog();
    void syncConnectionTrackers();
    void openPatchEditor (int channel);
    void togglePatchEditor();
    void editGroupColour (const juce::String& groupName);
    void showColourDialog (const juce::String& heading,
                           juce::Colour initial,
                           juce::Colour fallback,
                           std::function<void (juce::Colour)> onAccept);
    void showPatchMenu();
    void exportJson();
    void importJson();
    void deleteAllPatches();

    EnveLightAudioProcessor& processor;
    juce::AudioProcessorValueTreeState& valueTreeState;

    GuiParams gp;
    MyLookAndFeel myLookAndFeel;
    juce::Typeface::Ptr airmanTypeface;
    juce::MouseCursor titleHoverCursor = juce::MouseCursor::NormalCursor;

    juce::Viewport viewport;
    FixtureCanvas canvas;

    juce::TextButton patchButton { "Patch" };
    juce::TextButton hideUnpatchedButton { "Hide unpatched" };
    juce::TextButton patchesButton { "Patches" };
    juce::TextButton connectButton { "Connect" };
    juce::TextButton blackoutButton { "Blackout" };

    PatchEditor patchEditor;
    ColourEditorDialog colourDialog;
    DeviceSelectionDialog deviceDialog;

    // One instance is enough for the whole editor; it forwards to the
    // look-and-feel for the actual drawing.
    juce::TooltipWindow tooltipWindow { this, 700 };

    juce::Rectangle<int> titleArea;
    juce::Rectangle<int> toolbarArea;
    juce::Rectangle<int> consoleArea;
    juce::Rectangle<int> footerArea;

    juce::String consoleText;
    bool connectAttempt = false;
    bool connectionFailed = false;
    bool lastConnected = false;
    bool lastConnectionLost = false;
    bool lastAutoReconnectArmed = false;
    bool lastSelectionNeeded = false;
    juce::String lastSelectedDeviceKey;
    juce::String lastDeviceSignature;
    int lastDeviceCount = -1;
    int lastPatchChannel = 1;
    int hoveredTitleGlyph = -1;
    int hoveredFooterLink = -1;
    double lastConnectionCheckMs = 0.0;

    GuiParams::TitleLayout titleLayout;

    std::unique_ptr<juce::FileChooser> fileChooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EnveLightAudioProcessorEditor)
};
