#include "StereoWidener.h"

void StereoWidener::prepare (double sampleRate)
{
    width.reset (sampleRate, 0.05);
    reset();
}

void StereoWidener::reset()
{
    width.setCurrentAndTargetValue (width.getTargetValue());
}

void StereoWidener::setWidth (float percent) noexcept
{
    width.setTargetValue (juce::jlimit (0.0f, 2.0f, percent * 0.01f));
}

void StereoWidener::process (float* left, float* right, int numSamples) noexcept
{
    if (! width.isSmoothing() && juce::approximatelyEqual (width.getTargetValue(), 1.0f))
        return;

    for (int i = 0; i < numSamples; ++i)
    {
        const auto w = width.getNextValue();
        const auto mid  = 0.5f * (left[i] + right[i]);
        const auto side = 0.5f * (left[i] - right[i]) * w;
        left[i]  = mid + side;
        right[i] = mid - side;
    }
}
