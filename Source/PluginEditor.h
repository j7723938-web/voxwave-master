#pragma once

#include "PluginProcessor.h"
#include "UI/GRMeter.h"
#include "UI/GlassKnob.h"
#include "UI/GlassSlider.h"
#include "UI/LevelMeter.h"
#include "UI/LookAndFeel.h"
#include "UI/ThemeToggle.h"

#include <array>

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

/** The whole interface at its design size; the editor scales it to the window. */
class MasterView final : public juce::Component, private juce::Timer
{
public:
    static constexpr int designWidth = 860, designHeight = 520;

    explicit MasterView (VoxWaveMasterProcessor&);
    ~MasterView() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    void mouseEnter (const juce::MouseEvent&) override;
    void mouseMove  (const juce::MouseEvent&) override;
    void mouseExit  (const juce::MouseEvent&) override;

private:
    enum { panelBands, panelLoudness, panelEq, panelExtras, panelOutput, panelFooter, numPanels };

    void timerCallback() override;

    void renderStaticLayer (float scale);
    void paintLogo (juce::Graphics&) const;
    void setHoveredPanel (int index);
    void toggleTheme();
    void applyTheme();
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

    GlassSlider sub, punch, air;
    GlassKnob drive;
    GlassSlider eqLow, eqLoMid, eqHiMid, eqHigh;
    GlassKnob width, ceiling;
    juce::TextButton clip { "CLIP" };
    juce::AudioProcessorValueTreeState::ButtonAttachment clipAttachment;
    GlassSlider volume;
    VerticalLevelMeter levelMeter;
    GRMeter grMeter;

    juce::ComboBox presetBox;
    juce::TextButton previousButton { "<" }, nextButton { ">" }, saveButton { "SAVE" }, loadButton { "LOAD" };
    ThemeToggle themeButton;
    SavePresetSheet saveSheet;
    juce::TooltipWindow tooltipWindow { this, 600 };
    std::unique_ptr<juce::FileChooser> fileChooser;

    juce::Array<juce::File> userPresets;
    juce::String shownPresetName;

    juce::Rectangle<int> headerArea, statusArea, loudnessLabelArea;
    std::array<juce::Rectangle<int>, numPanels> headingAreas;
    std::array<juce::Rectangle<float>, numPanels> panels;

    std::array<LinearAnimation, numPanels> panelHover;
    LinearAnimation themeBlend { 200.0 };
    int hoveredPanel = -1, presetSyncCounter = 0;
    bool widthWarning = false;

    // Background, panels and shadows, re-rendered on size or theme changes only
    juce::Image staticLayer;
    float staticLayerScale = 0.0f, staticLayerBlend = -1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MasterView)
};

class VoxWaveMasterEditor final : public juce::AudioProcessorEditor
{
public:
    explicit VoxWaveMasterEditor (VoxWaveMasterProcessor&);
    ~VoxWaveMasterEditor() override;

    void resized() override;

private:
    juce::SharedResourcePointer<UserSettings> settings;
    MasterView view;
    bool rememberSize = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoxWaveMasterEditor)
};
