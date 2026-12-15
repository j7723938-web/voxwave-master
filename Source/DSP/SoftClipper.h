#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <cmath>

/** Output soft clipper with an adjustable ceiling (-6..0 dBFS).

    Extension of the VoxWave Glue clipper: bit-transparent up to 3 dB below the
    ceiling, then a tanh curve with matching slope that approaches the ceiling
    and never exceeds it. The knee keeps the curve continuous (a plain
    ceiling * tanh(x / ceiling) jumps by 2.4 dB where it switches in).

    The processor runs it inside a 4x oversampled section.
*/
class SoftClipper
{
public:
    static constexpr float kneeDb = 3.0f;

    void prepare (double sampleRate);
    void reset();

    void setCeiling (float ceilingDb) noexcept;   // -6..0 dB
    void setEnabled (bool enabled) noexcept;

    /** Call once per sample, before process(), to advance the smoothers. */
    void advance() noexcept
    {
        ceiling = smoothedCeiling.getNextValue();
        threshold = ceiling * kneeGain;
        range = ceiling - threshold;
        mix = smoothedMix.getNextValue();
    }

    float process (float x) const noexcept
    {
        if (mix <= 0.0f)
            return x;

        const auto clipped = shape (x);
        return mix >= 1.0f ? clipped : x + mix * (clipped - x);
    }

    float getCeilingGain() const noexcept { return ceiling; }
    bool isActive() const noexcept { return mix > 0.0f || smoothedMix.isSmoothing(); }

private:
    float shape (float x) const noexcept
    {
        const auto magnitude = std::abs (x);

        if (magnitude <= threshold)
            return x;

        return std::copysign (threshold + range * std::tanh ((magnitude - threshold) / range), x);
    }

    static inline const float kneeGain = juce::Decibels::decibelsToGain (-kneeDb);

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> smoothedCeiling { 1.0f };
    juce::SmoothedValue<float> smoothedMix;   // crossfade for the on/off switch, no clicks
    float ceiling = 1.0f, threshold = 1.0f, range = 0.0f, mix = 0.0f;
};
