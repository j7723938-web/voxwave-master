#pragma once

#include "DSP/MasterCompressor.h"
#include "DSP/MasterEQ.h"
#include "DSP/MultibandSplitter.h"
#include "DSP/SoftClipper.h"
#include "DSP/StereoWidener.h"
#include "PresetManager.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

#include <array>
#include <atomic>
#include <memory>

namespace ParamID
{
    // Band levels
    inline constexpr auto subLevel    = "sublevel";     // +-12 dB
    inline constexpr auto punchLevel  = "punchlevel";   // +-12 dB
    inline constexpr auto airLevel    = "airlevel";     // +-12 dB

    // Master compressor
    inline constexpr auto drive       = "drive";        // 0-100 %

    // EQ
    inline constexpr auto eqLow       = "eqlow";        // +-6 dB
    inline constexpr auto eqLoMid     = "eqlomid";      // +-6 dB
    inline constexpr auto eqHiMid     = "eqhimid";      // +-6 dB
    inline constexpr auto eqHigh      = "eqhigh";       // +-6 dB

    // Stereo
    inline constexpr auto width       = "width";        // 0-200 %

    // Soft clipper
    inline constexpr auto clipOn      = "clipon";       // bool
    inline constexpr auto clipCeiling = "clipceiling";  // -6..0 dB

    // Output
    inline constexpr auto volume      = "volume";       // -inf..+6 dB
}

class VoxWaveMasterProcessor final : public juce::AudioProcessor
{
public:
    /** The VOLUME parameter's bottom end, shown and applied as -inf. */
    static constexpr float volumeMinDb = -60.0f;

    VoxWaveMasterProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    /** Maxima since the last call; meant for the editor's meter timers. */
    float readGainReductionDb() noexcept          { return gainReduction.exchange (0.0f, std::memory_order_relaxed); }
    float readOutputPeak (int channel) noexcept   { return outputPeak[(size_t) channel].exchange (0.0f, std::memory_order_relaxed); }
    float readOutputRms (int channel) noexcept    { return outputRms[(size_t) channel].exchange (0.0f, std::memory_order_relaxed); }

    juce::AudioProcessorValueTreeState apvts;
    PresetManager presets { apvts };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void processChunk (float* left, float* right, int numSamples) noexcept;
    float clipPushTarget() const noexcept;

    MultibandSplitter splitter;
    std::array<Compressor, MultibandSplitter::numBands> bandCompressors;
    std::array<juce::SmoothedValue<float>, MultibandSplitter::numBands> bandGains;
    juce::AudioBuffer<float> bandBuffer; // 3 bands x 2 channels

    MasterEQ eq;
    StereoWidener widener;
    MasterCompressor masterCompressor;
    SoftClipper clipper;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;
    juce::SmoothedValue<float> saturation;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> clipPush { 1.0f };
    juce::SmoothedValue<float> outputGain;

    int maxChunkSize = 512;

    std::atomic<float>& subLevel;
    std::atomic<float>& punchLevel;
    std::atomic<float>& airLevel;
    std::atomic<float>& drive;
    std::atomic<float>& eqLow;
    std::atomic<float>& eqLoMid;
    std::atomic<float>& eqHiMid;
    std::atomic<float>& eqHigh;
    std::atomic<float>& width;
    std::atomic<float>& clipOn;
    std::atomic<float>& clipCeiling;
    std::atomic<float>& volume;

    std::atomic<float> gainReduction { 0.0f };
    std::array<std::atomic<float>, 2> outputPeak {}, outputRms {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoxWaveMasterProcessor)
};
