#pragma once

#include <juce_dsp/juce_dsp.h>

#include <array>

/** Four-band master EQ, +-6 dB per band:
      LOW    80 Hz low shelf
      LO-MID 500 Hz bell, Q 1.0
      HI-MID 3 kHz bell, Q 1.0
      HIGH   10 kHz high shelf

    Gains are smoothed; while they move, the coefficients are recalculated every
    32 samples (allocation-free, via ArrayCoefficients). */
class MasterEQ
{
public:
    enum Band { low, loMid, hiMid, high, numBands };
    static constexpr int maxChannels = 2;
    static constexpr float maxGainDb = 6.0f;

    void prepare (double sampleRate, int maxBlockSize);
    void reset();

    void setGainDb (int band, float gainDb) noexcept;

    /** channels[1] may be nullptr. */
    void process (float* const* channels, int numChannels, int numSamples) noexcept;

private:
    void updateCoefficients (int band, float gainDb) noexcept;

    using Filter = juce::dsp::IIR::Filter<float>;

    double sampleRate = 44100.0;
    std::array<juce::dsp::IIR::Coefficients<float>::Ptr, numBands> coefficients;
    std::array<std::array<Filter, maxChannels>, numBands> filters;
    std::array<juce::SmoothedValue<float>, numBands> gains;
    std::array<float, numBands> appliedGainDb {};
};
