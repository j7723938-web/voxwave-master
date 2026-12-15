#include "MasterCompressor.h"

#include <cmath>

namespace
{
    float timeToCoeff (double sampleRate, float ms) noexcept
    {
        return (float) std::exp (-1.0 / (juce::jmax (0.01, (double) ms) * 0.001 * sampleRate));
    }

    float levelToDb (float level) noexcept
    {
        return 20.0f * std::log10 (juce::jmax (level, 1.0e-6f)); // floor at -120 dB
    }
}

//==============================================================================
void Compressor::prepare (double newSampleRate)
{
    sampleRate = newSampleRate;
    setAttackMs = setReleaseMs = -1.0f;
    reset();
}

void Compressor::setTimes (float attackMs, float releaseMs) noexcept
{
    if (! juce::exactlyEqual (attackMs, setAttackMs))
    {
        setAttackMs = attackMs;
        attackCoeff = timeToCoeff (sampleRate, attackMs);
    }

    if (! juce::exactlyEqual (releaseMs, setReleaseMs))
    {
        setReleaseMs = releaseMs;
        releaseCoeff = timeToCoeff (sampleRate, releaseMs);
    }
}

float Compressor::computeReductionDb (float detectorLevel, float thresholdDb, float ratio, float kneeDb) noexcept
{
    const auto overDb = levelToDb (detectorLevel) - thresholdDb;
    const auto slope = 1.0f - 1.0f / ratio;
    float targetDb = 0.0f;

    if (2.0f * overDb >= kneeDb)
        targetDb = slope * overDb;
    else if (kneeDb > 0.0f && 2.0f * overDb > -kneeDb)
        targetDb = slope * (overDb + kneeDb * 0.5f) * (overDb + kneeDb * 0.5f) / (2.0f * kneeDb);

    const auto coeff = targetDb > reductionDb ? attackCoeff : releaseCoeff;
    reductionDb = targetDb + coeff * (reductionDb - targetDb);
    return reductionDb;
}

float Compressor::process (float* left, float* right, int numSamples, const Settings& s) noexcept
{
    setTimes (s.attackMs, s.releaseMs);
    float maxReduction = 0.0f;

    for (int i = 0; i < numSamples; ++i)
    {
        const auto level = right != nullptr ? juce::jmax (std::abs (left[i]), std::abs (right[i])) : std::abs (left[i]);
        const auto reduction = computeReductionDb (level, s.thresholdDb, s.ratio, s.kneeDb);
        maxReduction = juce::jmax (maxReduction, reduction);

        const auto gain = juce::Decibels::decibelsToGain (-reduction);
        left[i] *= gain;
        if (right != nullptr)
            right[i] *= gain;
    }

    return maxReduction;
}

//==============================================================================
void MasterCompressor::prepare (double newSampleRate, int)
{
    sampleRate = newSampleRate;
    core.prepare (sampleRate);
    core.setTimes (attackMs, releaseMs);
    smoothedDrive.reset (sampleRate, 0.05);
    peakReleaseCoeff = timeToCoeff (sampleRate, 2000.0f);
    makeUpRiseCoeff = timeToCoeff (sampleRate, 300.0f);
    makeUpFallCoeff = timeToCoeff (sampleRate, 1500.0f);
    reset();
}

void MasterCompressor::reset()
{
    core.reset();
    inputPeak = compressedPeak = makeUpDb = blockReductionDb = 0.0f;
}

void MasterCompressor::process (float* left, float* right, int numSamples, float drive) noexcept
{
    smoothedDrive.setTargetValue (juce::jlimit (0.0f, 1.0f, drive));
    blockReductionDb = 0.0f;

    for (int i = 0; i < numSamples; ++i)
    {
        const auto d = smoothedDrive.getNextValue();
        const auto thresholdDb = -maxThresholdDropDb * d;

        const auto level = right != nullptr ? juce::jmax (std::abs (left[i]), std::abs (right[i])) : std::abs (left[i]);

        // Fade the compressor in over the first 5 % so that 0 % really means "off".
        const auto amount = juce::jmin (1.0f, d * 20.0f);
        const auto reduction = core.computeReductionDb (level, thresholdDb, ratio, 6.0f) * amount;
        blockReductionDb = juce::jmax (blockReductionDb, reduction);

        // Peak-matched make-up, frozen while the input is near silence so that
        // breaks do not make the next drop jump in level.
        if (level > 1.0e-3f) // -60 dBFS
        {
            const auto compressed = level * juce::Decibels::decibelsToGain (-reduction);
            inputPeak      = juce::jmax (level,      inputPeak * peakReleaseCoeff);
            compressedPeak = juce::jmax (compressed, compressedPeak * peakReleaseCoeff);

            const auto targetDb = juce::jlimit (0.0f, maxThresholdDropDb * d * (1.0f - 1.0f / ratio),
                                                juce::Decibels::gainToDecibels (inputPeak / juce::jmax (compressedPeak, 1.0e-6f)));
            makeUpDb = targetDb + (targetDb > makeUpDb ? makeUpRiseCoeff : makeUpFallCoeff) * (makeUpDb - targetDb);
        }

        const auto gain = juce::Decibels::decibelsToGain (makeUpDb - reduction);
        left[i] *= gain;
        if (right != nullptr)
            right[i] *= gain;
    }
}
