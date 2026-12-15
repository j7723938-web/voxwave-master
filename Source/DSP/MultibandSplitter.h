#pragma once

#include <juce_dsp/juce_dsp.h>

#include <array>

/** Three-band Linkwitz-Riley (LR4, 24 dB/oct) crossover.

    SUB   : below 120 Hz
    PUNCH : 120 Hz - 4.5 kHz
    AIR   : above 4.5 kHz

    The sub band also runs through an LR4 all-pass at the upper crossover, so
    all three bands share the same phase response and sum back to a flat
    magnitude response (the sum is an all-pass, not a delay).
*/
class MultibandSplitter
{
public:
    static constexpr float lowCrossoverHz  = 120.0f;
    static constexpr float highCrossoverHz = 4500.0f;
    static constexpr int maxChannels = 2;

    enum Band { sub, punch, air, numBands };

    void prepare (double sampleRate, int maxBlockSize);
    void reset();

    /** Splits `numSamples` samples of `channel` into the three band buffers. */
    void process (int channel, const float* input, std::array<float*, numBands> bands, int numSamples) noexcept;

private:
    juce::dsp::LinkwitzRileyFilter<float> lowCrossover, highCrossover, subAllpass;
};
