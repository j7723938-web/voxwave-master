#include "MasterEQ.h"

namespace
{
    constexpr int updateInterval = 32;
}

void MasterEQ::prepare (double newSampleRate, int)
{
    sampleRate = newSampleRate;

    for (int b = 0; b < numBands; ++b)
    {
        // Allocate once here, the audio thread only overwrites the values.
        coefficients[(size_t) b] = new juce::dsp::IIR::Coefficients<float> (1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f);

        for (auto& filter : filters[(size_t) b])
            filter.coefficients = coefficients[(size_t) b];

        auto& gain = gains[(size_t) b];
        gain.reset (sampleRate, 0.05);
        gain.setCurrentAndTargetValue (gain.getTargetValue());
        updateCoefficients (b, gain.getCurrentValue());
    }

    reset();
}

void MasterEQ::reset()
{
    for (auto& band : filters)
        for (auto& filter : band)
            filter.reset();
}

void MasterEQ::setGainDb (int band, float gainDb) noexcept
{
    gains[(size_t) band].setTargetValue (juce::jlimit (-maxGainDb, maxGainDb, gainDb));
}

void MasterEQ::updateCoefficients (int band, float gainDb) noexcept
{
    using Array = juce::dsp::IIR::ArrayCoefficients<float>;
    const auto gain = juce::Decibels::decibelsToGain (gainDb);

    switch (band)
    {
        case low:   *coefficients[(size_t) band] = Array::makeLowShelf  (sampleRate, 80.0f,    0.707f, gain); break;
        case loMid: *coefficients[(size_t) band] = Array::makePeakFilter (sampleRate, 500.0f,  1.0f,   gain); break;
        case hiMid: *coefficients[(size_t) band] = Array::makePeakFilter (sampleRate, 3000.0f, 1.0f,   gain); break;
        case high:  *coefficients[(size_t) band] = Array::makeHighShelf (sampleRate, juce::jmin (10000.0f, (float) sampleRate * 0.45f), 0.707f, gain); break;
        default: break;
    }

    appliedGainDb[(size_t) band] = gainDb;
}

void MasterEQ::process (float* const* channels, int numChannels, int numSamples) noexcept
{
    numChannels = juce::jmin (numChannels, maxChannels);

    for (int start = 0; start < numSamples; start += updateInterval)
    {
        const auto count = juce::jmin (updateInterval, numSamples - start);

        for (int b = 0; b < numBands; ++b)
        {
            auto& gain = gains[(size_t) b];

            if (gain.isSmoothing())
            {
                gain.skip (count);
                updateCoefficients (b, gain.getCurrentValue());
            }
            else if (! juce::exactlyEqual (appliedGainDb[(size_t) b], gain.getTargetValue()))
            {
                updateCoefficients (b, gain.getTargetValue());
            }

            // A flat band is skipped entirely
            if (std::abs (appliedGainDb[(size_t) b]) < 1.0e-4f && ! gain.isSmoothing())
                continue;

            for (int ch = 0; ch < numChannels; ++ch)
            {
                auto& filter = filters[(size_t) b][(size_t) ch];
                auto* data = channels[ch] + start;

                for (int i = 0; i < count; ++i)
                    data[i] = filter.processSample (data[i]);
            }
        }
    }
}
