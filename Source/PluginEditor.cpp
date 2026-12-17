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
      sub     ("Sub",    p.apvts, ParamID::subLevel,   GlassSlider::Style::bipolar, true),
      punch   ("Punch",  p.apvts, ParamID::punchLevel, GlassSlider::Style::bipolar, true),
      air     ("Air",    p.apvts, ParamID::airLevel,   GlassSlider::Style::bipolar, true),
      drive   ("Drive",  p.apvts, ParamID::drive),
      eqLow   ("Low",    p.apvts, ParamID::eqLow,   GlassSlider::Style::bipolar, true),
      eqLoMid ("Lo-Mid", p.apvts, ParamID::eqLoMid, GlassSlider::Style::bipolar, true),
      eqHiMid ("Hi-Mid", p.apvts, ParamID::eqHiMid, GlassSlider::Style::bipolar, true),
      eqHigh  ("High",   p.apvts, ParamID::eqHigh,  GlassSlider::Style::bipolar, true),
      width   ("Width",   p.apvts, ParamID::width, 100.0),
      ceiling ("Ceiling", p.apvts, ParamID::clipCeiling),
      clipAttachment (p.apvts, ParamID::clipOn, clip),
      volume  ("Volume", p.apvts, ParamID::volume, GlassSlider::Style::fromBottom, true),
      levelMeter ([&p] (int channel) { return p.readOutputPeak (channel); },
                  [&p] (int channel) { return p.readOutputRms (channel); },
                  [&p] { return p.getMainBusNumOutputChannels(); }),
      grMeter ([&p] { return p.readGainReductionDb(); })
{
    setOpaque (true);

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

    previousButton.setConnectedEdges (juce::Button::ConnectedOnRight);
    nextButton.setConnectedEdges (juce::Button::ConnectedOnLeft);
    previousButton.setTitle ("Previous preset");
    nextButton.setTitle ("Next preset");
    previousButton.onClick = [this] { stepPreset (-1); };
    nextButton.onClick     = [this] { stepPreset (+1); };
    loadButton.onClick     = [this] { loadPresetFromFile(); };
    themeButton.onClick    = [this] { toggleTheme(); };

    saveButton.onClick = [this]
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

    for (auto* c : std::initializer_list<juce::Component*> { &sub, &punch, &air, &drive, &eqLow, &eqLoMid, &eqHiMid, &eqHigh,
                                                            &width, &clip, &ceiling, &volume, &levelMeter, &grMeter,
                                                            &presetBox, &previousButton, &nextButton, &saveButton, &loadButton, &themeButton })
        addAndMakeVisible (c);

    addChildComponent (saveSheet);

    // After adding the children, so that all of them are notified
    setLookAndFeel (&lookAndFeel);
    themeBlend.jumpTo (isLightMode() ? 1.0f : 0.0f);
    applyTheme();

    refreshPresetList();
    updateWidthWarning();
    addMouseListener (this, true); // panel hover, also while the mouse is over a control

    setSize (designWidth, designHeight);
    startTimerHz (60);
}

MasterView::~MasterView()
{
    removeMouseListener (this);
    setLookAndFeel (nullptr);
}

//==============================================================================
void MasterView::resized()
{
    auto area = getLocalBounds();
    headerArea = area.removeFromTop (72);
    const auto footerArea = area.removeFromBottom (48);

    {
        auto h = headerArea.reduced (16, 20);
        previousButton.setBounds (h.removeFromLeft (24));
        presetBox.setBounds (h.removeFromLeft (118));
        nextButton.setBounds (h.removeFromLeft (24));
        h.removeFromLeft (8);
        saveButton.setBounds (h.removeFromLeft (48));
        h.removeFromLeft (4);
        loadButton.setBounds (h.removeFromLeft (48));
        themeButton.setBounds (h.removeFromRight (h.getHeight()));
    }

    {
        panels[panelFooter] = footerArea.toFloat().reduced (16.0f, 4.0f);
        auto f = footerArea.reduced (32, 12);
        grMeter.setBounds (f.removeFromLeft (300));
        f.removeFromLeft (24);
        statusArea = f;
    }

    // Five panels: BANDS | LOUDNESS | EQ | EXTRAS | OUTPUT
    const auto body = area.toFloat().reduced (16.0f, 8.0f);
    constexpr std::array<float, 5> panelWidths { 156.0f, 184.0f, 164.0f, 156.0f, 128.0f };
    constexpr float gap = 10.0f;
    {
        auto x = body.getX();
        for (size_t i = 0; i < panelWidths.size(); ++i)
        {
            panels[i] = body.withX (x).withWidth (panelWidths[i]);
            x += panelWidths[i] + gap;
        }
    }

    const auto top = juce::roundToInt (body.getY());
    const auto bottom = juce::roundToInt (body.getBottom());
    constexpr int headingHeight = 30;

    for (size_t i = 0; i < headingAreas.size(); ++i)
        headingAreas[i] = panels[i].toNearestInt().withHeight (headingHeight).withTrimmedTop (12);

    const auto placeSliders = [&] (std::initializer_list<GlassSlider*> sliders, int panel, int sliderWidth, int bottomMargin)
    {
        const auto r = panels[(size_t) panel];
        const auto step = r.getWidth() / (float) sliders.size();
        auto x = r.getX() + step * 0.5f;

        for (auto* s : sliders)
        {
            s->setBounds (juce::roundToInt (x) - sliderWidth / 2, top + headingHeight, sliderWidth,
                          bottom - bottomMargin - (top + headingHeight));
            x += step;
        }
    };

    placeSliders ({ &sub, &punch, &air }, panelBands, 48, 12);
    placeSliders ({ &eqLow, &eqLoMid, &eqHiMid, &eqHigh }, panelEq, 40, 28);

    // LOUDNESS: one big DRIVE knob, label below
    {
        const auto r = panels[panelLoudness];
        constexpr int knobSize = 170;
        const auto knobTop = juce::roundToInt (r.getCentreY()) - (knobSize + GlassKnob::titleHeight) / 2 - 16;
        drive.place ({ juce::roundToInt (r.getCentreX()), knobTop }, knobSize);
        loudnessLabelArea = juce::Rectangle<int> (0, 0, (int) r.getWidth(), 20)
                                .withCentre ({ juce::roundToInt (r.getCentreX()), drive.getBottom() + 14 });
    }

    // EXTRAS: WIDTH on top, CLIP + CEILING below
    {
        const auto r = panels[panelExtras];
        const auto cx = juce::roundToInt (r.getCentreX());
        width.place ({ cx, top + 12 }, 132);
        clip.setBounds (cx - 40, width.getBottom() + 12, 80, 26);
        ceiling.place ({ cx, clip.getBottom() + 12 }, 116);
    }

    // OUTPUT: VOLUME slider + meter
    {
        const auto r = panels[panelOutput].toNearestInt().withTrimmedTop (headingHeight).withTrimmedBottom (12).reduced (8, 0);
        volume.setBounds (r.getX(), r.getY(), 52, r.getHeight());
        // Starts below the VOLUME title, which is wider than the slider
        levelMeter.setBounds (r.withTrimmedLeft (56).withTrimmedTop (GlassSlider::titleHeight + 2)
                               .withTrimmedBottom (GlassSlider::valueHeight - 14));
    }

    saveSheet.setBounds (getLocalBounds());
    staticLayer = {};
}

void MasterView::renderStaticLayer (float scale)
{
    using namespace juce;
    const auto& t = lookAndFeel.getTheme();

    staticLayer = Image (Image::RGB, jmax (1, roundToInt ((float) getWidth() * scale)),
                         jmax (1, roundToInt ((float) getHeight() * scale)), false);
    staticLayerScale = scale;
    staticLayerBlend = themeBlend.getValue();

    Graphics g (staticLayer);
    g.addTransform (AffineTransform::scale (scale));
    const auto bounds = getLocalBounds().toFloat();

    g.setGradientFill (ColourGradient (t.backgroundTop, 0.0f, 0.0f, t.backgroundBottom, bounds.getWidth(), bounds.getHeight(), false));
    g.fillAll();

    {
        const auto frame = bounds.reduced (1.0f);
        g.setColour (t.panelBorder);
        g.drawRoundedRectangle (frame.reduced (0.5f), 16.0f, 1.0f);

        ColourGradient edge (t.glassHighlight.withAlpha (0.0f), frame.getX() + 16.0f, 0.0f,
                             t.glassHighlight.withAlpha (0.0f), frame.getRight() - 16.0f, 0.0f, false);
        edge.addColour (0.5, t.glassHighlight.withMultipliedAlpha (0.6f));
        g.setGradientFill (edge);
        g.fillRect (Rectangle<float> (frame.getX() + 16.0f, frame.getY() + 1.0f, frame.getWidth() - 32.0f, 1.0f));
    }

    for (const auto& panel : panels)
        VoxWaveLookAndFeel::drawPanelShadow (g, t, panel, VoxWaveLookAndFeel::panelRadius);

    for (const auto& panel : panels)
        VoxWaveLookAndFeel::drawGlassPanel (g, t, panel);

    for (const auto* knob : { &drive, &width, &ceiling })
    {
        Path body;
        body.addEllipse (knob->getGeometryInParent().body());
        VoxWaveLookAndFeel::drawShadowOutside (g, body, DropShadow (t.shadow.withMultipliedAlpha (1.2f),
                                                                    roundToInt (t.shadowRadius * 1.4f), { 0, 3 }));
    }
}

void MasterView::paint (juce::Graphics& g)
{
    using namespace juce;
    const auto& t = lookAndFeel.getTheme();

    const auto scale = jmax (1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());

    if (staticLayer.isNull() || ! exactlyEqual (scale, staticLayerScale) || ! exactlyEqual (themeBlend.getValue(), staticLayerBlend))
        renderStaticLayer (scale);

    g.drawImageTransformed (staticLayer, AffineTransform::scale (1.0f / scale));

    for (size_t i = 0; i < panels.size(); ++i)
    {
        const auto h = panelHover[i].eased();

        if (h <= 0.0f)
            continue;

        const auto r = panels[i];
        const auto radius = VoxWaveLookAndFeel::panelRadius;
        const auto highlight = t.glassHighlightStrong.withMultipliedAlpha (h);

        g.setGradientFill (ColourGradient (highlight.withMultipliedAlpha (0.35f), r.getX(), r.getY(),
                                           highlight.withAlpha (0.0f), r.getX(), r.getY() + r.getHeight() * 0.35f, false));
        g.fillRoundedRectangle (r, radius);
        g.setColour (highlight.withMultipliedAlpha (0.35f));
        g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
    }

    paintLogo (g);

    g.setColour (t.textSecondary);
    g.setFont (VoxWaveLookAndFeel::font (10.0f, true, 2.0f));
    g.drawText ("BANDS",  headingAreas[panelBands],  Justification::centredTop);
    g.drawText ("EQ",     headingAreas[panelEq],     Justification::centredTop);
    g.drawText ("OUTPUT", headingAreas[panelOutput], Justification::centredTop);

    g.setColour (t.textPrimary);
    g.setFont (VoxWaveLookAndFeel::font (12.0f, true, 3.0f));
    g.drawText ("LOUDNESS", loudnessLabelArea, Justification::centred);

    g.setFont (VoxWaveLookAndFeel::font (9.0f, false, 1.0f));
    g.setColour (t.textSecondary);
    g.drawText (juce::CharPointer_UTF8 ("\xc2\xb1" "6 dB"),
                panels[panelEq].toNearestInt().removeFromBottom (24).withTrimmedBottom (8), Justification::centred);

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

void MasterView::paintLogo (juce::Graphics& g) const
{
    using namespace juce;
    const auto& t = lookAndFeel.getTheme();
    const auto cx = (float) headerArea.getCentreX();

    // Identical metrics to the 808 logo
    g.setFont (VoxWaveLookAndFeel::font (14.0f, true, 4.0f));
    g.setColour (t.accent);
    g.drawText ("VOXWAVE", Rectangle<float> (cx - 100.0f, 10.0f, 204.0f, 20.0f), Justification::centred);

    g.setFont (VoxWaveLookAndFeel::font (26.0f, true));
    g.setColour (t.textPrimary);
    g.drawText ("MASTER", Rectangle<float> (cx - 100.0f, 27.0f, 200.0f, 32.0f), Justification::centred);

    g.setColour (t.accent);
    g.fillRoundedRectangle (Rectangle<float> (cx - 30.0f, 61.0f, 60.0f, 2.0f), 1.0f);
}

//==============================================================================
void MasterView::setHoveredPanel (int index)
{
    if (std::exchange (hoveredPanel, index) != index)
        for (int i = 0; i < numPanels; ++i)
            panelHover[(size_t) i].setTarget (i == index ? 1.0f : 0.0f);
}

void MasterView::mouseMove (const juce::MouseEvent& e)
{
    const auto position = e.getEventRelativeTo (this).position;
    int index = -1;

    if (! saveSheet.isVisible())
        for (int i = 0; i < numPanels; ++i)
            if (panels[(size_t) i].contains (position))
                index = i;

    setHoveredPanel (index);
}

void MasterView::mouseEnter (const juce::MouseEvent& e) { mouseMove (e); }

void MasterView::mouseExit (const juce::MouseEvent& e)
{
    // Moving onto a child control also ends up here; only leaving the window clears the hover.
    if (getLocalBounds().reduced (1).contains (e.getEventRelativeTo (this).getPosition()))
        mouseMove (e);
    else
        setHoveredPanel (-1);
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
    repaint();
}

void MasterView::timerCallback()
{
    // Polling the shared setting keeps every open instance in step.
    themeBlend.setTarget (isLightMode() ? 1.0f : 0.0f);

    if (themeBlend.tick())
        applyTheme();

    for (size_t i = 0; i < panels.size(); ++i)
        if (panelHover[i].tick())
            repaint (panels[i].expanded (2.0f).getSmallestIntegerContainer());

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
    setOpaque (true);
    addAndMakeVisible (view);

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
    resizableCorner->setLookAndFeel (nullptr); // it outlives the view
}

void VoxWaveMasterEditor::resized()
{
    const auto scaleX = (float) getWidth() / (float) MasterView::designWidth;
    const auto scaleY = (float) getHeight() / (float) MasterView::designHeight;
    view.setTransform (juce::AffineTransform::scale (scaleX, scaleY));

    if (rememberSize) // setting the resize limits already resizes the window
        settings->file.setValue (editorWidthKey, getWidth());
}
