#include "SoftClipper.h"

void SoftClipper::prepare (double sampleRate)
{
    smoothedCeiling.reset (sampleRate, 0.05);
    smoothedMix.reset (sampleRate, 0.02);
    reset();
}

void SoftClipper::reset()
{
    smoothedCeiling.setCurrentAndTargetValue (smoothedCeiling.getTargetValue());
    smoothedMix.setCurrentAndTargetValue (smoothedMix.getTargetValue());
    advance();
}

void SoftClipper::setCeiling (float ceilingDb) noexcept
{
    smoothedCeiling.setTargetValue (juce::Decibels::decibelsToGain (juce::jlimit (-6.0f, 0.0f, ceilingDb)));
}

void SoftClipper::setEnabled (bool enabled) noexcept
{
    smoothedMix.setTargetValue (enabled ? 1.0f : 0.0f);
}
