#include "GlassSlider.h"

namespace
{
    juce::String rangeText (double v)
    {
        const auto rounded = juce::roundToInt (v);
        return rounded > 0 ? "+" + juce::String (rounded) : juce::String (rounded);
    }
}

GlassSlider::GlassSlider (const juce::String& name, juce::AudioProcessorValueTreeState& apvts,
                          const juce::String& paramId, Style style, bool showRangeLabels)
    : titleText (name.toUpperCase()),
      rangeLabels (showRangeLabels),
      attachment (apvts, paramId, slider)
{
    slider.setSliderStyle (juce::Slider::LinearVertical);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setSliderSnapsToMousePosition (false);   // relative drag: no jumps on click
    slider.setMouseDragSensitivity (320);
    slider.setTitle (name);
    slider.getProperties().set ("vwGlassSlider", true);

    if (style == Style::bipolar)
    {
        slider.getProperties().set ("vwBipolar", true);
        slider.snapToCentre = true;
    }

    if (auto* parameter = apvts.getParameter (paramId))
        slider.setDoubleClickReturnValue (true, parameter->convertFrom0to1 (parameter->getDefaultValue()));

    topLabel = rangeText (slider.getMaximum());
    bottomLabel = style == Style::bipolar ? rangeText (slider.getMinimum()) : juce::String ("-inf");

    addAndMakeVisible (slider);

    displayPosition = slider.valueToProportionOfLength (slider.getValue());
    slider.getProperties().set ("vwDisplayPos", displayPosition);
    slider.onValueChange = [this] { valueChanged(); };
}

void GlassSlider::valueChanged()
{
    startTimerHz (60);
    repaint (valueArea);
}

void GlassSlider::resized()
{
    auto r = getLocalBounds();
    titleArea = r.removeFromTop (titleHeight);
    valueArea = r.removeFromBottom (valueHeight);

    if (rangeLabels)
    {
        topLabelArea = r.removeFromTop (rangeLabelHeight);
        bottomLabelArea = r.removeFromBottom (rangeLabelHeight);
    }

    slider.setBounds (r.reduced (0, 2));
}

void GlassSlider::paint (juce::Graphics& g)
{
    using namespace juce;
    const auto& t = VoxWaveLookAndFeel::theme (*this);

    g.setColour (t.textSecondary);
    g.setFont (VoxWaveLookAndFeel::font (titleFontSize, true, titleFontSize >= 10.0f ? 2.0f : 1.0f));
    g.drawFittedText (titleText, titleArea.withWidth (titleArea.getWidth() + 2), Justification::centredTop, 1, 0.8f);

    if (rangeLabels)
    {
        g.setColour (t.textInactive.interpolatedWith (t.textSecondary, 0.5f));
        g.setFont (VoxWaveLookAndFeel::font (9.0f));
        g.drawText (topLabel, topLabelArea, Justification::centred);
        g.drawText (bottomLabel, bottomLabelArea, Justification::centred);
    }

    // "+2.5 dB" -> "+2.5"; the unit is implied by the range labels
    auto value = slider.getTextFromValue (slider.getValue());
    value = value.upToFirstOccurrenceOf (" dB", false, false);
    g.setColour (slider.isMouseOverOrDragging() ? t.accent : t.textPrimary);
    g.setFont (VoxWaveLookAndFeel::font (11.0f, true));
    g.drawFittedText (value, valueArea, Justification::centred, 1, 0.8f);
}

void GlassSlider::timerCallback()
{
    const auto target = slider.valueToProportionOfLength (slider.getValue());
    displayPosition += 0.35 * (target - displayPosition);

    if (std::abs (target - displayPosition) < 0.001)
    {
        displayPosition = target;
        stopTimer();
    }

    slider.getProperties().set ("vwDisplayPos", displayPosition);
    slider.repaint();
}
