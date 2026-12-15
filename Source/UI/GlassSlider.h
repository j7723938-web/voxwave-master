#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "LookAndFeel.h"

/** Vertical slider in the VoxWave Liquid-Glass style, attached to a parameter.

    Title above, optional range labels at both ends of the track, value below.
    The track is drawn by VoxWaveLookAndFeel::drawLinearSlider: a glass strip
    with an accent bar running from the centre (bipolar, e.g. +-dB) or from the
    bottom to an 18 px glass thumb. Bipolar sliders snap to 0 near the centre;
    double-click returns to the default. */
class GlassSlider final : public juce::Component, private juce::Timer
{
public:
    enum class Style { bipolar, fromBottom };

    GlassSlider (const juce::String& name,
                 juce::AudioProcessorValueTreeState& apvts,
                 const juce::String& paramId,
                 Style style = Style::bipolar,
                 bool showRangeLabels = false);

    void paint (juce::Graphics&) override;
    void resized() override;

    void setTitleFontSize (float px) { titleFontSize = px; repaint(); }
    void setTooltip (const juce::String& text) { slider.setTooltip (text); }

    static constexpr int titleHeight = 14, rangeLabelHeight = 12, valueHeight = 16;

private:
    class SnappingSlider final : public juce::Slider
    {
    public:
        bool snapToCentre = false;

    private:
        double snapValue (double attempted, DragMode) override
        {
            const auto range = getMaximum() - getMinimum();
            const auto centre = getMinimum() + range * 0.5;
            return snapToCentre && std::abs (attempted - centre) < range * 0.025 ? centre : attempted;
        }
    };

    void timerCallback() override;
    void valueChanged();

    const juce::String titleText;
    const bool rangeLabels;
    juce::String topLabel, bottomLabel;
    float titleFontSize = 10.0f;

    SnappingSlider slider;
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;
    double displayPosition = 0.0;
    juce::Rectangle<int> titleArea, topLabelArea, bottomLabelArea, valueArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GlassSlider)
};
