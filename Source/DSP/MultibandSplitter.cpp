#include "MultibandSplitter.h"

void MultibandSplitter::prepare (double sampleRate, int maxBlockSize)
{
    const juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) juce::jmax (1, maxBlockSize), (juce::uint32) maxChannels };

    lowCrossover.prepare (spec);
    lowCrossover.setCutoffFrequency (lowCrossoverHz);

    highCrossover.prepare (spec);
    highCrossover.setCutoffFrequency (highCrossoverHz);

    subAllpass.prepare (spec);
    subAllpass.setType (juce::dsp::LinkwitzRileyFilterType::allpass);
    subAllpass.setCutoffFrequency (highCrossoverHz);

    reset();
}

void MultibandSplitter::reset()
{
    lowCrossover.reset();
    highCrossover.reset();
    subAllpass.reset();
}

void MultibandSplitter::process (int channel, const float* input, std::array<float*, numBands> bands, int numSamples) noexcept
{
    for (int i = 0; i < numSamples; ++i)
    {
        float low = 0.0f, rest = 0.0f, mid = 0.0f, high = 0.0f;
        lowCrossover.processSample (channel, input[i], low, rest);
        highCrossover.processSample (channel, rest, mid, high);

        bands[sub][i]   = subAllpass.processSample (channel, low);
        bands[punch][i] = mid;
        bands[air][i]   = high;
    }
}
