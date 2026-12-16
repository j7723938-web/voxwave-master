#include "PluginEditor.h"

namespace
{
    constexpr auto lightModeKey = "lightMode", editorWidthKey = "editorWidth";
    constexpr int userPresetIdOffset = 1000;

    const VoxWaveTheme& darkTheme()  { static const auto t = VoxWaveTheme::dark();  return t; }
    const VoxWaveTheme& lightTheme() { static const auto t = VoxWaveTheme::light(); return t; }

    juce::PropertiesFile::Options settingsOptions()
    {
        juce::PropertiesFile::Options options;
        options.applicationName = "VoxWave Master";
        options.filenameSuffix = "settings";
        options.folderName = "VoxWave";
        options.osxLibrarySubFolder = "Application Support";
        options.millisecondsBeforeSaving = 500;
        return options;
    }
}

UserSettings::UserSettings() : file (settingsOptions()) {}

//==============================================================================
SavePresetSheet::SavePresetSheet()
{
    nameField.setFont (VoxWaveLookAndFeel::font (13.0f));
    nameField.setJustification (juce::Justification::centredLeft);
    nameField.setIndents (10, 0);
    nameField.setInputRestrictions (60);
    nameField.setTitle ("Preset name");
    nameField.onTextChange = [this] { updateState(); };
    nameField.onReturnKey  = [this] { confirm(); };
    nameField.onEscapeKey  = [this] { close(); };
    cancelButton.onClick   = [this] { close(); };
    saveButton.onClick     = [this] { confirm(); };

    for (auto* c : std::initializer_list<juce::Component*> { &nameField, &cancelButton, &saveButton })
        addAndMakeVisible (c);
}

void SavePresetSheet::open (const juce::String& suggestedName)
{
    nameField.applyFontToAllText (nameField.getFont());
    nameField.applyColourToAllText (findColour (juce::TextEditor::textColourId));
    nameField.setText (suggestedName, juce::dontSendNotification);
    updateState();
    setVisible (true);
    toFront (false);
    nameField.grabKeyboardFocus();
    nameField.selectAll();
}

void SavePresetSheet::updateState()
{
    const auto file = PresetManager::getFileForName (nameField.getText());
    const auto isFactory = PresetManager::getFactoryNames().contains (file.getFileNameWithoutExtension(), true);
    const auto exists = file.existsAsFile();

    hint = isFactory ? "This name belongs to a factory preset" : exists ? "Replaces the existing preset" : "";
    saveButton.setButtonText (exists && ! isFactory ? "REPLACE" : "SAVE");
    saveButton.setEnabled (file != juce::File() && ! isFactory);
    saveButton.setAlpha (saveButton.isEnabled() ? 1.0f : 0.4f);
    repaint();
}

void SavePresetSheet::confirm()
{
    if (! saveButton.isEnabled())
        return;

    const auto file = PresetManager::getFileForName (nameField.getText());
    close();
    onSave (file);
}

void SavePresetSheet::close()
{
    setVisible (false);
}

void SavePresetSheet::mouseDown (const juce::MouseEvent& e)
{
    if (! getSheetBounds().contains (e.getPosition()))
        close();
}

void SavePresetSheet::paint (juce::Graphics& g)
{
    const auto& t = VoxWaveLookAndFeel::theme (*this);
    const auto sheet = getSheetBounds().toFloat();

    g.fillAll (juce::Colours::black.withAlpha (0.45f));
    g.setColour (t.popupBackground);
    g.fillRoundedRectangle (sheet, VoxWaveLookAndFeel::panelRadius);
    g.setColour (t.panelBorder);
    g.drawRoundedRectangle (sheet.reduced (0.5f), VoxWaveLookAndFeel::panelRadius, 1.0f);

    auto text = getSheetBounds().reduced (20, 14);
    g.setColour (t.textSecondary);
    g.setFont (VoxWaveLookAndFeel::font (10.0f, true, 2.0f));
    g.drawText ("SAVE PRESET", text.removeFromTop (16), juce::Justification::centred);

    g.setFont (VoxWaveLookAndFeel::font (10.0f));
    g.drawText (hint, text.withTop (nameField.getBottom() + 2).withHeight (16), juce::Justification::centredLeft);
}

void SavePresetSheet::resized()
{
    auto area = getSheetBounds().reduced (20, 14);
    area.removeFromTop (24);
    nameField.setBounds (area.removeFromTop (32));

    auto buttons = area.removeFromBottom (32);
    cancelButton.setBounds (buttons.removeFromLeft (buttons.getWidth() / 2 - 4));
    saveButton.setBounds (buttons.withTrimmedLeft (8));
}

//==============================================================================
MasterView::MasterView (VoxWaveMasterProcessor& p)
    : processor (p),
      sub     ("Sub",    p.apvts, ParamID::subLevel,   voxwave::GlassSlider::Style::bipolar, true),
      punch   ("Punch",  p.apvts, ParamID::punchLevel, voxwave::GlassSlider::Style::bipolar, true),
      air     ("Air",    p.apvts, ParamID::airLevel,   voxwave::GlassSlider::Style::bipolar, true),
      drive   ("Drive",  p.apvts, ParamID::drive),
      eqLow   ("Low",    p.apvts, ParamID::eqLow,   voxwave::GlassSlider::Style::bipolar, true),
      eqLoMid ("Lo-Mid", p.apvts, ParamID::eqLoMid, voxwave::GlassSlider::Style::bipolar, true),
      eqHiMid ("Hi-Mid", p.apvts, ParamID::eqHiMid, voxwave::GlassSlider::Style::bipolar, true),
      eqHigh  ("High",   p.apvts, ParamID::eqHigh,  voxwave::GlassSlider::Style::bipolar, true),
      width   ("Width",   p.apvts, ParamID::width, 100.0),
      ceiling ("Ceiling", p.apvts, ParamID::clipCeiling),
      clipAttachment (p.apvts, ParamID::clipOn, clip),
      volume  ("Volume", p.apvts, ParamID::volume, voxwave::GlassSlider::Style::fromBottom, true),
      levelMeter ([&p] (int channel) { return p.readOutputPeak (channel); },
                  [&p] (int channel) { return p.readOutputRms (channel); },
                  [&p] { return p.getMainBusNumOutputChannels(); }),
      grMeter ([&p] { return p.readGainReductionDb(); })
{
    // Transparent: the Liquid Glass layer underneath draws background and glass.
    setOpaque (false);

    drive.setLarge (true);
    drive.setTooltip ("Loudness: compression with automatic make-up and gentle saturation. With CLIP on, DRIVE also pushes up to +12 dB into the clipper: the beat gets audibly louder while the peaks stay at the ceiling.");
    sub.setTooltip ("Sub band (below 120 Hz)");
    punch.setTooltip ("Punch band (120 Hz - 4.5 kHz): kick, snare, body");
    air.setTooltip ("Air band (above 4.5 kHz): hats, melody, presence");
    eqLow.setTooltip ("80 Hz low shelf");
    eqLoMid.setTooltip ("500 Hz bell");
    eqHiMid.setTooltip ("3 kHz bell");
    eqHigh.setTooltip ("10 kHz high shelf");
    ceiling.setTooltip ("Soft clipper ceiling: the output never goes above it while CLIP is on");
    volume.setTooltip ("Output volume (after the clipper)");

    for (auto* s : { &eqLow, &eqLoMid, &eqHiMid, &eqHigh })
        s->setTitleFontSize (9.0f);

    clip.setClickingTogglesState (true);
    clip.setTooltip ("Soft clipper (4x oversampled). Needed for real loudness: DRIVE pushes into it, the ceiling holds the peaks.");

    presetBox.setJustificationType (juce::Justification::centred);
    presetBox.setTitle ("Preset");
    presetBox.onChange = [this] { presetSelected(); };

    presetBar.previousButton.setTitle ("Previous preset");
    presetBar.nextButton.setTitle ("Next preset");
    presetBar.onStep = [this] (int delta) { stepPreset (delta); };
    presetBar.onLoad = [this] { loadPresetFromFile(); };
    themeButton.onClick = [this] { toggleTheme(); };

    presetBar.onSave = [this]
    {
        const auto isFactory = PresetManager::getFactoryNames().contains (shownPresetName);
        saveSheet.open (isFactory ? juce::String ("My Preset") : shownPresetName);
    };

    saveSheet.onSave = [this] (const juce::File& file)
    {
        if (! processor.presets.save (file))
            showError ("The preset could not be saved to\n" + file.getFullPathName());

        refreshPresetList();
    };

    for (auto* panel : { &panelBands, &panelEq, &panelOutput })
        panel->setTitleCentred (true);

    for (auto* c : std::initializer_list<juce::Component*> { &panelBands, &panelLoudness, &panelEq, &panelExtras, &panelOutput, &panelFooter,
                                                            &logo, &presetBar,
                                                            &sub, &punch, &air, &drive, &eqLow, &eqLoMid, &eqHiMid, &eqHigh,
                                                            &width, &clip, &ceiling, &volume, &levelMeter, &grMeter, &themeButton })
        addAndMakeVisible (c);

    addChildComponent (saveSheet);

    // After adding the children, so that all of them are notified
    setLookAndFeel (&lookAndFeel);
    themeBlend.jumpTo (isLightMode() ? 1.0f : 0.0f);
    applyTheme();

    refreshPresetList();
    updateWidthWarning();

    setSize (designWidth, designHeight);
    startTimerHz (60);
}

MasterView::~MasterView()
{
    setLookAndFeel (nullptr);
}

//==============================================================================
void MasterView::resized()
{
    // 8 px grid. Header 72 px, body 72..424, status bar 432..480.
    logo.setBounds (getWidth() / 2 - 64, 8, 128, 56);
    presetBar.setBounds (16, 20, 288, 32);
    themeButton.setBounds (getWidth() - 48, 22, 32, 28);

    // Five panels: BANDS | LOUDNESS | EQ | EXTRAS | OUTPUT
    constexpr int top = 72, bottom = 424, gap = 8;
    {
        int x = 16;
        const std::array<std::pair<voxwave::GlassPanel*, int>, 5> layout { { { &panelBands, 152 }, { &panelLoudness, 184 },
                                                                            { &panelEq, 160 }, { &panelExtras, 152 }, { &panelOutput, 128 } } };
        for (auto [panel, w] : layout)
        {
            panel->setBounds (x, top, w, bottom - top);
            x += w + gap;
        }
    }

    panelFooter.setBounds (16, 432, getWidth() - 32, 48);
    {
        auto f = panelFooter.getBounds().reduced (16, 8);
        grMeter.setBounds (f.removeFromLeft (304));
        f.removeFromLeft (24);
        statusArea = f;
    }

    constexpr int headingHeight = voxwave::GlassPanel::titleHeight;

    const auto placeSliders = [&] (std::initializer_list<voxwave::GlassSlider*> sliders, const voxwave::GlassPanel& panel,
                                   int sliderWidth, int bottomMargin)
    {
        const auto r = panel.getBounds().toFloat();
        const auto step = r.getWidth() / (float) sliders.size();
        auto x = r.getX() + step * 0.5f;

        for (auto* s : sliders)
        {
            s->setBounds (juce::roundToInt (x) - sliderWidth / 2, top + headingHeight, sliderWidth,
                          bottom - bottomMargin - (top + headingHeight));
            x += step;
        }
    };

    placeSliders ({ &sub, &punch, &air }, panelBands, 48, 8);
    placeSliders ({ &eqLow, &eqLoMid, &eqHiMid, &eqHigh }, panelEq, 40, 24);
    eqRangeArea = panelEq.getBounds().removeFromBottom (24).withTrimmedBottom (8);

    // LOUDNESS: one big DRIVE knob, label below
    {
        const auto r = panelLoudness.getBounds();
        constexpr int knobSize = 168;
        const auto knobTop = r.getCentreY() - (knobSize + voxwave::GlassKnob::titleHeight) / 2 - 16;
        drive.place ({ r.getCentreX(), knobTop }, knobSize);
        loudnessLabelArea = juce::Rectangle<int> (0, 0, r.getWidth(), 24).withCentre ({ r.getCentreX(), drive.getBottom() + 16 });
    }

    // EXTRAS: WIDTH on top, CLIP + CEILING below
    {
        const auto cx = panelExtras.getBounds().getCentreX();
        width.place ({ cx, top + 16 }, 128);
        clip.setBounds (cx - 40, width.getBottom() + 8, 80, 32);
        ceiling.place ({ cx, clip.getBottom() + 8 }, 112);
    }

    // OUTPUT: VOLUME slider + meter
    {
        const auto r = panelOutput.getBounds().withTrimmedTop (headingHeight).withTrimmedBottom (8).reduced (8, 0);
        volume.setBounds (r.getX(), r.getY(), 56, r.getHeight());
        // Starts below the VOLUME title, which is wider than the slider
        levelMeter.setBounds (r.withTrimmedLeft (64).withTrimmedTop (voxwave::GlassSlider::titleHeight + 2)
                               .withTrimmedBottom (voxwave::GlassSlider::valueHeight - 14));
    }

    saveSheet.setBounds (getLocalBounds());
}

void MasterView::paint (juce::Graphics& g)
{
    using namespace juce;
    const auto& t = lookAndFeel.getTheme();

    g.setColour (t.textPrimary);
    g.setFont (VoxWaveLookAndFeel::font (12.0f, true, 3.0f));
    g.drawText ("LOUDNESS", loudnessLabelArea, Justification::centred);

    g.setFont (VoxWaveLookAndFeel::font (9.0f, false, 1.0f));
    g.setColour (t.textSecondary);
    g.drawText (juce::CharPointer_UTF8 ("\xc2\xb1" "6 dB"), eqRangeArea, Justification::centred);

    g.setFont (VoxWaveLookAndFeel::font (11.0f));
    if (widthWarning)
    {
        g.setColour (t.meterYellow);
        g.drawText ("Width above 150 %: check mono compatibility", statusArea, Justification::centredRight);
    }
    else
    {
        g.setColour (t.textSecondary);
        g.drawText (String (CharPointer_UTF8 ("4x oversampled clipper  \xc2\xb7  latency ")) + String (processor.getLatencySamples()) + " samples",
                    statusArea, Justification::centredRight);
    }
}

//==============================================================================
void MasterView::updateWidthWarning()
{
    const auto warn = processor.apvts.getRawParameterValue (ParamID::width)->load() > StereoWidener::monoWarningPercent;

    if (std::exchange (widthWarning, warn) != warn || ! width.isShowing())
    {
        width.setTooltip (warn ? "Width above 150 %: side signal is strongly boosted, check the mix in mono"
                               : "Stereo width: 0 % = mono, 100 % = unchanged, 200 % = extra wide");
        repaint (statusArea);
    }
}

bool MasterView::isLightMode() const
{
    return settings->file.getBoolValue (lightModeKey, false);
}

void MasterView::toggleTheme()
{
    settings->file.setValue (lightModeKey, ! isLightMode());
}

void MasterView::applyTheme()
{
    const auto blend = themeBlend.eased();
    lookAndFeel.setTheme (VoxWaveTheme::lerp (darkTheme(), lightTheme(), blend));
    themeButton.setBlend (blend);
    themeButton.setTooltip (isLightMode() ? "Dark Mode" : "Light Mode");
    presetBox.sendLookAndFeelChange(); // the ComboBox caches its text colour

    if (onThemeChanged)
        onThemeChanged (lookAndFeel.getTheme());

    repaint();
}

void MasterView::timerCallback()
{
    // Polling the shared setting keeps every open instance in step.
    themeBlend.setTarget (isLightMode() ? 1.0f : 0.0f);

    if (themeBlend.tick())
        applyTheme();

    updateWidthWarning();

    // The host may restore a session while the editor is open.
    if (++presetSyncCounter >= 6)
    {
        presetSyncCounter = 0;

        if (processor.presets.getCurrentName() != shownPresetName)
            refreshPresetList();
    }
}

//==============================================================================
void MasterView::refreshPresetList()
{
    const auto factory = PresetManager::getFactoryNames();
    userPresets = PresetManager::getUserPresets();
    shownPresetName = processor.presets.getCurrentName();

    auto selectedId = factory.indexOf (shownPresetName) + 1; // 0 if it is not a factory preset

    presetBox.clear (juce::dontSendNotification);
    presetBox.addSectionHeading ("Factory");
    presetBox.addItemList (factory, 1);

    if (! userPresets.isEmpty())
    {
        presetBox.addSeparator();
        presetBox.addSectionHeading ("User");

        for (int i = 0; i < userPresets.size(); ++i)
        {
            const auto name = userPresets[i].getFileNameWithoutExtension();
            presetBox.addItem (name, userPresetIdOffset + i);

            if (selectedId == 0 && name == shownPresetName)
                selectedId = userPresetIdOffset + i;
        }
    }

    if (selectedId != 0)
        presetBox.setSelectedId (selectedId, juce::dontSendNotification);
    else
        presetBox.setText (shownPresetName, juce::dontSendNotification);
}

void MasterView::presetSelected()
{
    const auto id = presetBox.getSelectedId();

    if (id >= userPresetIdOffset)
    {
        if (! processor.presets.load (userPresets[id - userPresetIdOffset]))
        {
            showError ("This preset could not be read.");
            refreshPresetList();
        }
    }
    else if (id > 0)
    {
        processor.presets.loadFactory (id - 1);
    }

    shownPresetName = processor.presets.getCurrentName();
}

void MasterView::stepPreset (int delta)
{
    const auto count = presetBox.getNumItems();
    const auto current = presetBox.getSelectedItemIndex();
    const auto next = current < 0 ? (delta > 0 ? 0 : count - 1) : (current + delta + count) % count;
    presetBox.setSelectedItemIndex (next, juce::sendNotificationSync);
}

void MasterView::loadPresetFromFile()
{
    const auto directory = PresetManager::getUserDirectory();
    directory.createDirectory();

    fileChooser = std::make_unique<juce::FileChooser> ("Load VoxWave Master preset", directory,
                                                       juce::String ("*") + PresetManager::fileExtension);

    fileChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& chooser)
                              {
                                  const auto file = chooser.getResult();

                                  if (file == juce::File())
                                      return;

                                  if (! processor.presets.load (file))
                                      showError ("This is not a VoxWave Master preset.");

                                  refreshPresetList();
                              });
}

void MasterView::showError (const juce::String& message)
{
    juce::NativeMessageBox::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "VoxWave Master", message, this);
}

//==============================================================================
VoxWaveMasterEditor::VoxWaveMasterEditor (VoxWaveMasterProcessor& p)
    : AudioProcessorEditor (p), view (p)
{
    setOpaque (false);
    addAndMakeVisible (view);

    view.onThemeChanged = [this] (const VoxWaveTheme& t)
    {
        glass.setTheme (t, 0.5f);
        repaint();
    };
    view.applyTheme();
    glass.attachTo (*this);

    constexpr auto width = MasterView::designWidth, height = MasterView::designHeight;
    const auto saved = juce::jlimit (width * 3 / 4, width * 2, settings->file.getIntValue (editorWidthKey, width));

    setResizable (true, true);
    setResizeLimits (width * 3 / 4, height * 3 / 4, width * 2, height * 2);
    getConstrainer()->setFixedAspectRatio ((double) width / height);

    resizableCorner->setLookAndFeel (&view.getLookAndFeel());
    setSize (saved, juce::roundToInt ((double) saved * height / width));
    rememberSize = true;
}

VoxWaveMasterEditor::~VoxWaveMasterEditor()
{
    glass.detach();
    view.onThemeChanged = nullptr;
    resizableCorner->setLookAndFeel (nullptr); // it outlives the view
}

void VoxWaveMasterEditor::paint (juce::Graphics& g)
{
    // Software stand-in while OpenGL isn't (yet) rendering
    if (! glass.isRendering())
        glass.paintFallback (g);
}

void VoxWaveMasterEditor::resized()
{
    const auto scaleX = (float) getWidth() / (float) MasterView::designWidth;
    const auto scaleY = (float) getHeight() / (float) MasterView::designHeight;
    view.setTransform (juce::AffineTransform::scale (scaleX, scaleY));

    if (rememberSize) // setting the resize limits already resizes the window
        settings->file.setValue (editorWidthKey, getWidth());
}
