#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
    {
        using P = juce::AudioParameterFloat;
        std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

        params.push_back (std::make_unique<P> (
            juce::ParameterID { "amount", 1 }, "Amount",
            juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.5f));

        params.push_back (std::make_unique<P> (
            juce::ParameterID { "rt", 1 }, "Reverb Time",
            juce::NormalisableRange<float> (0.05f, 2.0f, 0.001f), 0.5f));

        params.push_back (std::make_unique<P> (
            juce::ParameterID { "drywet", 1 }, "Dry / Wet",
            juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 1.0f));

        params.push_back (std::make_unique<P> (
            juce::ParameterID { "outgain", 1 }, "Output Gain",
            juce::NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f));

        return { params.begin(), params.end() };
    }
}

DeReverbAudioProcessor::DeReverbAudioProcessor()
    : AudioProcessor (BusesProperties()
        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "PARAMS", createLayout())
{
    amountParam  = dynamic_cast<juce::AudioParameterFloat*> (parameters.getParameter ("amount"));
    rtParam      = dynamic_cast<juce::AudioParameterFloat*> (parameters.getParameter ("rt"));
    dryWetParam  = dynamic_cast<juce::AudioParameterFloat*> (parameters.getParameter ("drywet"));
    outGainParam = dynamic_cast<juce::AudioParameterFloat*> (parameters.getParameter ("outgain"));

    // Pre-compute a Hann window
    windowFn.resize (fftSize);
    for (int i = 0; i < fftSize; ++i)
        windowFn[i] = 0.5f * (1.0f - std::cos (juce::MathConstants<float>::twoPi
                                               * (float) i / (float) (fftSize - 1)));
}

DeReverbAudioProcessor::~DeReverbAudioProcessor() = default;

void DeReverbAudioProcessor::prepareToPlay (double /*sampleRate*/, int /*samplesPerBlock*/)
{
    setLatencySamples (fftSize);

    channels.assign (2, {});
    for (auto& ch : channels)
    {
        ch.inFIFO.assign         (fftSize, 0.0f);
        ch.outAccum.assign       (fftSize, 0.0f);
        ch.fftBuffer.assign      (2 * fftSize, 0.0f);
        ch.reverbEstimate.assign (numBins, 0.0f);
        ch.inFIFOIndex = inFIFOLatency;
    }
}

void DeReverbAudioProcessor::releaseResources() {}

bool DeReverbAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    auto in  = layouts.getMainInputChannelSet();
    auto out = layouts.getMainOutputChannelSet();

    if (in != out) return false;

    return in == juce::AudioChannelSet::mono()
        || in == juce::AudioChannelSet::stereo();
}

void DeReverbAudioProcessor::processFrame (ChannelState& ch, float amount, float decayCoeff, float floorGain)
{
    auto* fb = ch.fftBuffer.data();

    // 1. Window the input into the FFT workspace
    for (int k = 0; k < fftSize; ++k)
        fb[k] = ch.inFIFO[k] * windowFn[k];

    // 2. Forward real FFT (in-place on the 2*fftSize buffer)
    fft.performRealOnlyForwardTransform (fb);

    // 3. Per-bin spectral subtraction against a smoothed reverb estimate
    for (int k = 0; k < numBins; ++k)
    {
        const float re = fb[2 * k];
        const float im = fb[2 * k + 1];
        const float magSq = re * re + im * im;

        // Subtract `amount` of the smoothed reverb energy, but never below the floor
        float cleanedSq = magSq - amount * ch.reverbEstimate[k];
        const float minSq = floorGain * floorGain * magSq;
        if (cleanedSq < minSq) cleanedSq = minSq;

        const float gain = std::sqrt (cleanedSq / juce::jmax (magSq, 1.0e-20f));

        fb[2 * k]     = re * gain;
        fb[2 * k + 1] = im * gain;

        // Update the smoothed reverb estimate (acts like an exponentially decaying
        // average of past spectral energy, controlled by the Reverb Time knob)
        ch.reverbEstimate[k] = decayCoeff * ch.reverbEstimate[k]
                             + (1.0f - decayCoeff) * magSq;
    }

    // 4. Inverse real FFT
    fft.performRealOnlyInverseTransform (fb);

    // 5. Window again and overlap-add into the output accumulator.
    //    Hann + 75% overlap with double windowing -> sum-of-windows^2 = 1.5,
    //    so the OLA scaling is 2/3. JUCE's real FFT round-trip is scaled by N,
    //    so we also divide by fftSize.
    const float norm = (2.0f / 3.0f) / (float) fftSize;
    for (int k = 0; k < fftSize; ++k)
        ch.outAccum[k] += fb[k] * windowFn[k] * norm;
}

void DeReverbAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numCh      = juce::jmin (buffer.getNumChannels(), (int) channels.size());

    const float amount  = amountParam->get();
    const float rt      = rtParam->get();
    const float drywet  = dryWetParam->get();
    const float outGain = juce::Decibels::decibelsToGain (outGainParam->get());
    const float sr      = (float) getSampleRate();

    // RT60 -> per-frame decay coefficient.
    // Each frame is `hopSize` samples apart, so we want the smoothed energy
    // to fall by 60 dB over `rt` seconds.
    const float hopTime    = (float) hopSize / sr;
    const float decayCoeff = std::pow (10.0f, -3.0f * hopTime / juce::jmax (rt, 0.01f));
    const float floorGain  = 0.1f; // -20 dB spectral floor

    for (int chIdx = 0; chIdx < numCh; ++chIdx)
    {
        auto& ch = channels[chIdx];
        auto* samples = buffer.getWritePointer (chIdx);

        for (int n = 0; n < numSamples; ++n)
        {
            const float inSample = samples[n];

            // Write input into the sliding FIFO
            ch.inFIFO[ch.inFIFOIndex] = inSample;

            // Read the current "ready" output sample
            const float wet = ch.outAccum[ch.inFIFOIndex - inFIFOLatency];

            ch.inFIFOIndex++;

            if (ch.inFIFOIndex >= fftSize)
            {
                // Slide the output accumulator left by one hop and zero the new tail
                std::memmove (ch.outAccum.data(),
                              ch.outAccum.data() + hopSize,
                              (fftSize - hopSize) * sizeof (float));
                std::memset (ch.outAccum.data() + (fftSize - hopSize), 0,
                             hopSize * sizeof (float));

                // Run the STFT frame and overlap-add the result
                processFrame (ch, amount, decayCoeff, floorGain);

                // Slide the input FIFO left by one hop, ready for the next frame
                std::memmove (ch.inFIFO.data(),
                              ch.inFIFO.data() + hopSize,
                              (fftSize - hopSize) * sizeof (float));

                ch.inFIFOIndex = inFIFOLatency;
            }

            samples[n] = (inSample * (1.0f - drywet) + wet * drywet) * outGain;
        }
    }
}

juce::AudioProcessorEditor* DeReverbAudioProcessor::createEditor()
{
    return new DeReverbAudioProcessorEditor (*this);
}

void DeReverbAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto state = parameters.copyState(); state.isValid())
        if (auto xml = state.createXml())
            copyXmlToBinary (*xml, destData);
}

void DeReverbAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (parameters.state.getType()))
            parameters.replaceState (juce::ValueTree::fromXml (*xml));
}

// JUCE plugin entry point
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DeReverbAudioProcessor();
}
