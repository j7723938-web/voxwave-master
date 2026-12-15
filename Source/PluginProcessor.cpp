#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    void storeMax (std::atomic<float>& target, float value) noexcept
    {
        if (value > target.load (std::memory_order_relaxed))
            target.store (value, std::memory_order_relaxed);
    }

    // Internal band compression, not user adjustable (spec 3.3)
    const std::array<Compressor::Settings, MultibandSplitter::numBands> bandSettings {{
        { -20.0f, 2.0f, 30.0f, 100.0f, 6.0f },   // SUB:   slow attack, controls the bass energy
        { -20.0f, 3.0f,  5.0f,  80.0f, 6.0f },   // PUNCH: fast attack, catches drum transients
        { -24.0f, 2.0f, 10.0f,  60.0f, 6.0f },   // AIR:   smooths the top end
    }};

    constexpr size_t oversamplingFactor = 2; // 2^2 = 4x
}

VoxWaveMasterProcessor::VoxWaveMasterProcessor()
    : AudioProcessor (BusesProperties().withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "VoxWaveMaster", createLayout()),
      subLevel    (*apvts.getRawParameterValue (ParamID::subLevel)),
      punchLevel  (*apvts.getRawParameterValue (ParamID::punchLevel)),
      airLevel    (*apvts.getRawParameterValue (ParamID::airLevel)),
      drive       (*apvts.getRawParameterValue (ParamID::drive)),
      eqLow       (*apvts.getRawParameterValue (ParamID::eqLow)),
      eqLoMid     (*apvts.getRawParameterValue (ParamID::eqLoMid)),
      eqHiMid     (*apvts.getRawParameterValue (ParamID::eqHiMid)),
      eqHigh      (*apvts.getRawParameterValue (ParamID::eqHigh)),
      width       (*apvts.getRawParameterValue (ParamID::width)),
      clipOn      (*apvts.getRawParameterValue (ParamID::clipOn)),
      clipCeiling (*apvts.getRawParameterValue (ParamID::clipCeiling)),
      volume      (*apvts.getRawParameterValue (ParamID::volume))
{
    oversampling = std::make_unique<juce::dsp::Oversampling<float>> (
        2, oversamplingFactor, juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, true);
}

juce::AudioProcessorValueTreeState::ParameterLayout VoxWaveMasterProcessor::createLayout()
{
    using namespace juce;
    using Attributes = AudioParameterFloatAttributes;

    const auto id = [] (const char* name) { return ParameterID { name, 1 }; };

    const auto signedDecibels = Attributes().withLabel ("dB").withStringFromValueFunction (
        [] (float v, int) { return std::abs (v) < 0.05f ? String ("0.0 dB") : (v > 0.0f ? "+" : "") + String (v, 1) + " dB"; });
    const auto decibels = Attributes().withLabel ("dB").withStringFromValueFunction (
        [] (float v, int) { return String (std::abs (v) < 0.05f ? 0.0f : v, 1) + " dB"; });
    const auto volumeText = Attributes().withLabel ("dB").withStringFromValueFunction (
        [] (float v, int) { return v <= volumeMinDb + 0.05f ? String ("-inf") : (v > 0.05f ? "+" : "") + String (std::abs (v) < 0.05f ? 0.0f : v, 1) + " dB"; });
    const auto percent = Attributes().withLabel ("%").withStringFromValueFunction (
        [] (float v, int) { return String (roundToInt (v)) + " %"; });

    NormalisableRange<float> bandRange (-12.0f, 12.0f, 0.1f);
    NormalisableRange<float> eqRange (-6.0f, 6.0f, 0.1f);
    NormalisableRange<float> volumeRange (volumeMinDb, 6.0f, 0.1f);
    volumeRange.setSkewForCentre (-12.0f);

    AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<AudioParameterFloat> (id (ParamID::subLevel),    "Sub",     bandRange, 0.0f, signedDecibels),
                std::make_unique<AudioParameterFloat> (id (ParamID::punchLevel),  "Punch",   bandRange, 0.0f, signedDecibels),
                std::make_unique<AudioParameterFloat> (id (ParamID::airLevel),    "Air",     bandRange, 0.0f, signedDecibels),
                std::make_unique<AudioParameterFloat> (id (ParamID::drive),       "Drive",   NormalisableRange<float> (0.0f, 100.0f, 0.1f), 25.0f, percent),
                std::make_unique<AudioParameterFloat> (id (ParamID::eqLow),       "EQ Low",    eqRange, 0.0f, signedDecibels),
                std::make_unique<AudioParameterFloat> (id (ParamID::eqLoMid),     "EQ Lo-Mid", eqRange, 0.0f, signedDecibels),
                std::make_unique<AudioParameterFloat> (id (ParamID::eqHiMid),     "EQ Hi-Mid", eqRange, 0.0f, signedDecibels),
                std::make_unique<AudioParameterFloat> (id (ParamID::eqHigh),      "EQ High",   eqRange, 0.0f, signedDecibels),
                std::make_unique<AudioParameterFloat> (id (ParamID::width),       "Width",   NormalisableRange<float> (0.0f, 200.0f, 1.0f), 100.0f, percent),
                std::make_unique<AudioParameterBool>  (id (ParamID::clipOn),      "Clip",    true),
                std::make_unique<AudioParameterFloat> (id (ParamID::clipCeiling), "Ceiling", NormalisableRange<float> (-6.0f, 0.0f, 0.1f), -1.0f, decibels),
                std::make_unique<AudioParameterFloat> (id (ParamID::volume),      "Volume",  volumeRange, 0.0f, volumeText));

    return layout;
}

void VoxWaveMasterProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    maxChunkSize = juce::jlimit (32, 2048, samplesPerBlock);

    splitter.prepare (sampleRate, maxChunkSize);
    bandBuffer.setSize (MultibandSplitter::numBands * 2, maxChunkSize, false, true, false);

    for (size_t b = 0; b < bandCompressors.size(); ++b)
    {
        bandCompressors[b].prepare (sampleRate);
        bandGains[b].reset (sampleRate, 0.05);
    }

    eq.prepare (sampleRate, maxChunkSize);
    widener.prepare (sampleRate);
    masterCompressor.prepare (sampleRate, maxChunkSize);

    const auto oversampledRate = sampleRate * (double) (1 << oversamplingFactor);
    oversampling->initProcessing ((size_t) maxChunkSize);
    clipper.prepare (oversampledRate);
    saturation.reset (oversampledRate, 0.05);
    clipPush.reset (oversampledRate, 0.05);
    outputGain.reset (sampleRate, 0.05);

    setLatencySamples (juce::roundToInt (oversampling->getLatencyInSamples()));
    reset();
}

void VoxWaveMasterProcessor::reset()
{
    splitter.reset();

    for (auto& c : bandCompressors)
        c.reset();

    eq.reset();
    widener.reset();
    masterCompressor.reset();
    clipper.reset();
    oversampling->reset();

    const auto bandParams = std::array<std::atomic<float>*, 3> { &subLevel, &punchLevel, &airLevel };
    for (size_t b = 0; b < bandGains.size(); ++b)
        bandGains[b].setCurrentAndTargetValue (juce::Decibels::decibelsToGain (bandParams[b]->load()));

    saturation.setCurrentAndTargetValue (drive.load() * 0.01f * 0.3f);
    clipPush.setCurrentAndTargetValue (clipPushTarget());
    const auto v = volume.load();
    outputGain.setCurrentAndTargetValue (v <= volumeMinDb ? 0.0f : juce::Decibels::decibelsToGain (v));
}

bool VoxWaveMasterProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == layouts.getMainInputChannelSet()
        && (out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono());
}

void VoxWaveMasterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const auto numSamples = buffer.getNumSamples();
    const auto stereo = getMainBusNumOutputChannels() > 1 && buffer.getNumChannels() > 1;

    if (numSamples == 0 || buffer.getNumChannels() == 0)
        return;

    // Parameters -> smoothers (read once per block from the atomics)
    const auto bandParams = std::array<float, 3> { subLevel.load(), punchLevel.load(), airLevel.load() };
    for (size_t b = 0; b < bandGains.size(); ++b)
        bandGains[b].setTargetValue (juce::Decibels::decibelsToGain (bandParams[b]));

    eq.setGainDb (MasterEQ::low,   eqLow.load());
    eq.setGainDb (MasterEQ::loMid, eqLoMid.load());
    eq.setGainDb (MasterEQ::hiMid, eqHiMid.load());
    eq.setGainDb (MasterEQ::high,  eqHigh.load());
    widener.setWidth (width.load());
    clipper.setEnabled (clipOn.load() > 0.5f);
    clipper.setCeiling (clipCeiling.load());
    saturation.setTargetValue (drive.load() * 0.01f * 0.3f);
    clipPush.setTargetValue (clipPushTarget());

    const auto v = volume.load();
    outputGain.setTargetValue (v <= volumeMinDb ? 0.0f : juce::Decibels::decibelsToGain (v));

    auto* left  = buffer.getWritePointer (0);
    auto* right = stereo ? buffer.getWritePointer (1) : nullptr;

    for (int start = 0; start < numSamples; start += maxChunkSize)
        processChunk (left + start, right != nullptr ? right + start : nullptr, juce::jmin (maxChunkSize, numSamples - start));

    for (int ch = stereo ? 2 : 1; ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);

    // Metering
    const auto peakL = buffer.getMagnitude (0, 0, numSamples);
    const auto rmsL  = buffer.getRMSLevel (0, 0, numSamples);
    storeMax (outputPeak[0], peakL);
    storeMax (outputRms[0], rmsL);
    storeMax (outputPeak[1], stereo ? buffer.getMagnitude (1, 0, numSamples) : peakL);
    storeMax (outputRms[1],  stereo ? buffer.getRMSLevel (1, 0, numSamples) : rmsL);
}

void VoxWaveMasterProcessor::processChunk (float* left, float* right, int numSamples) noexcept
{
    const auto numChannels = right != nullptr ? 2 : 1;
    float* io[2] = { left, right };

    // 1. Split into SUB / PUNCH / AIR
    for (int ch = 0; ch < numChannels; ++ch)
        splitter.process (ch, io[ch], { bandBuffer.getWritePointer (ch),
                                        bandBuffer.getWritePointer (2 + ch),
                                        bandBuffer.getWritePointer (4 + ch) }, numSamples);

    // 2. Band levels, 3. band compression (stereo-linked)
    for (int b = 0; b < MultibandSplitter::numBands; ++b)
    {
        auto* bl = bandBuffer.getWritePointer (b * 2);
        auto* br = numChannels > 1 ? bandBuffer.getWritePointer (b * 2 + 1) : nullptr;
        auto& gain = bandGains[(size_t) b];

        for (int i = 0; i < numSamples; ++i)
        {
            const auto g = gain.getNextValue();
            bl[i] *= g;
            if (br != nullptr)
                br[i] *= g;
        }

        bandCompressors[(size_t) b].process (bl, br, numSamples, bandSettings[(size_t) b]);
    }

    // 4. Recombine
    for (int ch = 0; ch < numChannels; ++ch)
    {
        const auto* s = bandBuffer.getReadPointer (ch);
        const auto* p = bandBuffer.getReadPointer (2 + ch);
        const auto* a = bandBuffer.getReadPointer (4 + ch);
        auto* out = io[ch];

        for (int i = 0; i < numSamples; ++i)
            out[i] = s[i] + p[i] + a[i];
    }

    // 5. EQ, 6. width
    eq.process (io, numChannels, numSamples);

    if (right != nullptr)
        widener.process (left, right, numSamples);

    // 7. Glue compressor (DRIVE)
    masterCompressor.process (left, right, numSamples, drive.load() * 0.01f);
    storeMax (gainReduction, masterCompressor.getBlockGainReduction());

    // 8. Loudness push + saturation + soft clipper at 4x
    {
        juce::dsp::AudioBlock<float> block (io, (size_t) numChannels, (size_t) numSamples);
        auto up = oversampling->processSamplesUp (block);
        const auto upSamples = (int) up.getNumSamples();
        auto* ul = up.getChannelPointer (0);
        auto* ur = numChannels > 1 ? up.getChannelPointer (1) : nullptr;

        for (int i = 0; i < upSamples; ++i)
        {
            const auto amount = saturation.getNextValue();
            const auto push = clipPush.getNextValue();
            clipper.advance();

            ul[i] = clipper.process (MasterCompressor::saturate (ul[i] * push, amount));
            if (ur != nullptr)
                ur[i] = clipper.process (MasterCompressor::saturate (ur[i] * push, amount));
        }

        oversampling->processSamplesDown (block);
    }

    // The down-sampling filter can overshoot by a fraction of a dB; keep the ceiling a ceiling.
    if (clipOn.load() > 0.5f)
    {
        const auto ceiling = clipper.getCeilingGain();

        for (int ch = 0; ch < numChannels; ++ch)
            juce::FloatVectorOperations::clip (io[ch], io[ch], -ceiling, ceiling, numSamples);
    }

    // 9. Output volume
    for (int i = 0; i < numSamples; ++i)
    {
        const auto g = outputGain.getNextValue();
        left[i] *= g;
        if (right != nullptr)
            right[i] *= g;
    }
}

float VoxWaveMasterProcessor::clipPushTarget() const noexcept
{
    // Only with the clipper on: without it the push would raise the peaks.
    return clipOn.load() > 0.5f ? juce::Decibels::decibelsToGain (MasterCompressor::pushDb (drive.load() * 0.01f)) : 1.0f;
}

juce::AudioProcessorEditor* VoxWaveMasterProcessor::createEditor()
{
    return new VoxWaveMasterEditor (*this);
}

void VoxWaveMasterProcessor::getStateInformation (juce::MemoryBlock& destination)
{
    if (const auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destination);
}

void VoxWaveMasterProcessor::setStateInformation (const void* data, int size)
{
    if (const auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            presets.stateRestored();
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VoxWaveMasterProcessor();
}
