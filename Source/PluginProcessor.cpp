#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
    {
        using P   = juce::AudioParameterFloat;
        using NR  = juce::NormalisableRange<float>;
        std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

        // How much reverb energy to subtract (0 = off, 1 = full)
        params.push_back (std::make_unique<P> (
            juce::ParameterID { "reduction", 1 }, "Reduction",
            NR (0.0f, 1.0f, 0.001f), 0.6f));

        // How quickly the reverb estimator tracks signal rises:
        // low = gentle / preserves transients, high = aggressive / catches more reverb
        params.push_back (std::make_unique<P> (
            juce::ParameterID { "sensitivity", 1 }, "Sensitivity",
            NR (0.0f, 1.0f, 0.001f), 0.5f));

        // Estimated RT60 of the reverb being suppressed (seconds)
        params.push_back (std::make_unique<P> (
            juce::ParameterID { "rt", 1 }, "Reverb Time",
            NR (0.05f, 3.0f, 0.01f), 0.5f));

        // Frequency above which de-reverb is gradually rolled off (preserves air/HF detail)
        params.push_back (std::make_unique<P> (
            juce::ParameterID { "highfreq", 1 }, "High Freq",
            NR (2000.0f, 20000.0f, 1.0f, 0.3f), 8000.0f));

        params.push_back (std::make_unique<P> (
            juce::ParameterID { "drywet", 1 }, "Dry / Wet",
            NR (0.0f, 1.0f, 0.001f), 1.0f));

        params.push_back (std::make_unique<P> (
            juce::ParameterID { "outgain", 1 }, "Output Gain",
            NR (-24.0f, 24.0f, 0.1f), 0.0f));

        return { params.begin(), params.end() };
    }
}

DeReverbAudioProcessor::DeReverbAudioProcessor()
    : AudioProcessor (BusesProperties()
        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "PARAMS", createLayout())
{
    reductionParam   = dynamic_cast<juce::AudioParameterFloat*> (parameters.getParameter ("reduction"));
    sensitivityParam = dynamic_cast<juce::AudioParameterFloat*> (parameters.getParameter ("sensitivity"));
    rtParam          = dynamic_cast<juce::AudioParameterFloat*> (parameters.getParameter ("rt"));
    highFreqParam    = dynamic_cast<juce::AudioParameterFloat*> (parameters.getParameter ("highfreq"));
    dryWetParam      = dynamic_cast<juce::AudioParameterFloat*> (parameters.getParameter ("drywet"));
    outGainParam     = dynamic_cast<juce::AudioParameterFloat*> (parameters.getParameter ("outgain"));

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
        ch.gainBuffer.assign     (numBins, 1.0f);
        ch.smoothedGain.assign   (numBins, 1.0f);
        ch.inFIFOIndex = inFIFOLatency;
    }
}

void DeReverbAudioProcessor::releaseResources() {}

bool DeReverbAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    auto in  = layouts.getMainInputChannelSet();
    auto out = layouts.getMainOutputChannelSet();
    if (in != out) return false;
    return in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
}

void DeReverbAudioProcessor::processFrame (ChannelState& ch, float reduction,
                                            float attackAlpha, float decayCoeff,
                                            int highFreqBin, float floorGain)
{
    auto* fb = ch.fftBuffer.data();

    // 1. Apply Hann window to the current input frame
    for (int k = 0; k < fftSize; ++k)
        fb[k] = ch.inFIFO[k] * windowFn[k];

    // 2. Forward real FFT (in-place; JUCE uses interleaved re/im layout)
    fft.performRealOnlyForwardTransform (fb);

    // 3. Per-bin reverb suppression
    for (int k = 0; k < numBins; ++k)
    {
        const float re    = fb[2 * k];
        const float im    = fb[2 * k + 1];
        const float magSq = re * re + im * im;

        // Asymmetric reverb energy tracker:
        //   Rising signal  → track upward at attackAlpha speed (sensitivity-controlled)
        //   Falling signal → exponential decay at RT60 rate
        // This lets the estimate capture reverb build-up while decaying naturally with the tail.
        float& revEst = ch.reverbEstimate[k];
        if (magSq > revEst)
            revEst += (magSq - revEst) * attackAlpha;
        else
            revEst *= decayCoeff;

        // Clamp to tiny positive floor so the estimate is never exactly zero
        revEst = juce::jmax (revEst, 1.0e-30f);

        // Wiener-inspired suppression gain:
        //   gain = 1 - reduction * (revEst / magSq)  clamped to [floorGain, 1]
        const float denom      = juce::jmax (magSq, 1.0e-20f);
        const float reverbRatio = revEst / denom;
        float gain = 1.0f - reduction * reverbRatio;
        gain = juce::jmax (gain, floorGain);

        // High-frequency rolloff: above highFreqBin, linearly blend suppression back to 1.
        // This preserves HF air and avoids over-processing bright transients.
        if (k >= highFreqBin)
        {
            const int span = juce::jmax (numBins - highFreqBin, 1);
            const float t  = juce::jmin ((float) (k - highFreqBin) / (float) span, 1.0f);
            gain += t * (1.0f - gain);
        }

        ch.gainBuffer[k] = gain;
    }

    // 4. Spectral gain smoothing (3-tap weighted average across bins).
    //    Reduces "musical noise" — the metallic chirping artifacts typical of
    //    spectral subtraction with rapidly varying per-bin gains.
    ch.smoothedGain[0]         = ch.gainBuffer[0];
    ch.smoothedGain[numBins-1] = ch.gainBuffer[numBins - 1];
    for (int k = 1; k < numBins - 1; ++k)
        ch.smoothedGain[k] = 0.25f * ch.gainBuffer[k - 1]
                           + 0.50f * ch.gainBuffer[k]
                           + 0.25f * ch.gainBuffer[k + 1];

    // 5. Apply smoothed gains to the complex spectrum
    for (int k = 0; k < numBins; ++k)
    {
        fb[2 * k]     *= ch.smoothedGain[k];
        fb[2 * k + 1] *= ch.smoothedGain[k];
    }

    // 6. Inverse real FFT
    fft.performRealOnlyInverseTransform (fb);

    // 7. Window and overlap-add into output accumulator.
    //    Hann + 75% overlap with double-windowing → OLA normalisation = (2/3) / N.
    const float norm = (2.0f / 3.0f) / (float) fftSize;
    for (int k = 0; k < fftSize; ++k)
        ch.outAccum[k] += fb[k] * windowFn[k] * norm;
}

void DeReverbAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numCh      = juce::jmin (buffer.getNumChannels(), (int) channels.size());

    const float reduction   = reductionParam->get();
    const float sensitivity = sensitivityParam->get();
    const float rt          = rtParam->get();
    const float highFreqHz  = highFreqParam->get();
    const float drywet      = dryWetParam->get();
    const float outGain     = juce::Decibels::decibelsToGain (outGainParam->get());
    const float sr          = (float) getSampleRate();

    // attackAlpha: how fast the reverb estimate tracks signal rises.
    //   sensitivity=0 → alpha=0.05  (~20 hops to settle, preserves transients)
    //   sensitivity=1 → alpha=0.80  (~1-2 hops, aggressive reverb capture)
    const float attackAlpha = 0.05f + sensitivity * 0.75f;

    // decayCoeff derived from RT60: energy falls by 60 dB over `rt` seconds.
    const float hopTime    = (float) hopSize / sr;
    const float decayCoeff = std::pow (10.0f, -3.0f * hopTime / juce::jmax (rt, 0.01f));

    // -20 dB spectral floor prevents over-suppression and total silence artefacts
    const float floorGain = 0.1f;

    // Convert high-freq cutoff from Hz to the nearest FFT bin
    const int highFreqBin = juce::jlimit (
        1, numBins - 1,
        juce::roundToInt (highFreqHz * (float) fftSize / sr));

    for (int chIdx = 0; chIdx < numCh; ++chIdx)
    {
        auto& ch      = channels[chIdx];
        auto* samples = buffer.getWritePointer (chIdx);

        for (int n = 0; n < numSamples; ++n)
        {
            const float inSample = samples[n];

            // Feed input into the sliding FIFO
            ch.inFIFO[ch.inFIFOIndex] = inSample;

            // Read the de-reverbed output aligned to current input position
            const float wet = ch.outAccum[ch.inFIFOIndex - inFIFOLatency];

            ch.inFIFOIndex++;

            if (ch.inFIFOIndex >= fftSize)
            {
                // Slide the output accumulator left by one hop, zeroing the tail
                std::memmove (ch.outAccum.data(),
                              ch.outAccum.data() + hopSize,
                              (fftSize - hopSize) * sizeof (float));
                std::memset (ch.outAccum.data() + (fftSize - hopSize), 0,
                             hopSize * sizeof (float));

                // Process the full 4096-sample STFT frame
                processFrame (ch, reduction, attackAlpha, decayCoeff, highFreqBin, floorGain);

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

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DeReverbAudioProcessor();
}
