#pragma once

#include "PluginProcessor.h"
#include "UI/GRMeter.h"
#include "UI/LevelMeter.h"

#include <voxwave_liquid_glass/voxwave_liquid_glass.h>

/** Preferences shared by all instances, independent of the host session. */
struct UserSettings
{
    UserSettings();

    juce::PropertiesFile file;
};

/** Modal sheet inside the plugin window that asks for a preset name. */
class SavePresetSheet final : public juce::Component
{
public:
    SavePresetSheet();

    void open (const juce::String& suggestedName);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

    std::function<void (const juce::File&)> onSave;

private:
    void updateState();
    void confirm();
    void close();
    juce::Rectangle<int> getSheetBounds() const { return getLocalBounds().withSizeKeepingCentre (320, 156); }

    juce::TextEditor nameField;
    juce::TextButton cancelButton { "CANCEL" }, saveButton { "SAVE" };
    juce::String hint;
};

/** The whole interface at its design size; the editor scales it to the window.
    Glass bodies (panels, knobs, faders, buttons) are rendered by the editor's LiquidGlass. */
class MasterView final : public juce::Component, private juce::Timer
{
public:
    static constexpr int designWidth = 840, designHeight = 496; // 8 px grid

    explicit MasterView (VoxWaveMasterProcessor&);
    ~MasterView() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    /** Called with the current (cross-faded) theme whenever it changes. */
    std::function<void (const VoxWaveTheme&)> onThemeChanged;
    void applyTheme();

private:
    void timerCallback() override;

    void toggleTheme();
    bool isLightMode() const;
    void updateWidthWarning();

    void refreshPresetList();
    void presetSelected();
    void stepPreset (int delta);
    void loadPresetFromFile();
    void showError (const juce::String& message);

    VoxWaveMasterProcessor& processor;
    juce::SharedResourcePointer<UserSettings> settings;
    VoxWaveLookAndFeel lookAndFeel;

    voxwave::GlassPanel panelBands { "Bands" }, panelLoudness, panelEq { "EQ" }, panelExtras, panelOutput { "Output" }, panelFooter;
    voxwave::GlassLogo logo { "Master" };
    voxwave::GlassPresetBar presetBar;
    juce::ComboBox& presetBox = presetBar.presetBox;

    voxwave::GlassSlider sub, punch, air;
    voxwave::GlassKnob drive;
    voxwave::GlassSlider eqLow, eqLoMid, eqHiMid, eqHigh;
    voxwave::GlassKnob width, ceiling;
    voxwave::GlassButton clip { "CLIP" };
    juce::AudioProcessorValueTreeState::ButtonAttachment clipAttachment;
    voxwave::GlassSlider volume;
    VerticalLevelMeter levelMeter;
    GRMeter grMeter;

    ThemeToggle themeButton;
    SavePresetSheet saveSheet;
    juce::TooltipWindow tooltipWindow { this, 600 };
    std::unique_ptr<juce::FileChooser> fileChooser;

    juce::Array<juce::File> userPresets;
    juce::String shownPresetName;

    juce::Rectangle<int> statusArea, loudnessLabelArea, eqRangeArea;

    LinearAnimation themeBlend { 200.0 };
    int presetSyncCounter = 0;
    bool widthWarning = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MasterView)
};

class VoxWaveMasterEditor final : public juce::AudioProcessorEditor
{
public:
    explicit VoxWaveMasterEditor (VoxWaveMasterProcessor&);
    ~VoxWaveMasterEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    juce::SharedResourcePointer<UserSettings> settings;
    voxwave::LiquidGlass glass;
    MasterView view;
    bool rememberSize = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoxWaveMasterEditor)
};
