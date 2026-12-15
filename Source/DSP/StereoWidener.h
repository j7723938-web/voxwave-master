#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

/** Mid/side width: 0 % = mono, 100 % = unchanged, 200 % = side doubled. */
class StereoWidener
{
public:
    static constexpr float monoWarningPercent = 150.0f;

    void prepare (double sampleRate);
    void reset();

    void setWidth (float percent) noexcept;
    void process (float* left, float* right, int numSamples) noexcept;

private:
    juce::SmoothedValue<float> width { 1.0f };
};
