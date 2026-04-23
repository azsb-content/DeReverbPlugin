#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>

class DeReverbAudioProcessor : public juce::AudioProcessor
{
public:
    DeReverbAudioProcessor();
    ~DeReverbAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "DeReverb"; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override                             { return 1; }
    int getCurrentProgram() override                          { return 0; }
    void setCurrentProgram (int) override                     {}
    const juce::String getProgramName (int) override          { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState parameters;

private:
    // 4096-point FFT: ~11.7 Hz/bin @ 48 kHz, 75% overlap gives ~85 ms latency
    static constexpr int fftOrder      = 12;
    static constexpr int fftSize       = 1 << fftOrder; // 4096
    static constexpr int hopSize       = fftSize / 4;   // 1024
    static constexpr int inFIFOLatency = fftSize - hopSize;
    static constexpr int numBins       = fftSize / 2 + 1;

    juce::dsp::FFT fft { fftOrder };
    std::vector<float> windowFn;

    struct ChannelState
    {
        std::vector<float> inFIFO;
        std::vector<float> outAccum;
        std::vector<float> fftBuffer;       // 2 * fftSize FFT workspace
        std::vector<float> reverbEstimate;  // per-bin smoothed reverb energy
        std::vector<float> gainBuffer;      // raw per-bin suppression gains
        std::vector<float> smoothedGain;    // spectrally-smoothed gains (reduces musical noise)
        int inFIFOIndex = 0;
    };

    std::vector<ChannelState> channels;

    void processFrame (ChannelState& ch, float reduction, float attackAlpha,
                       float decayCoeff, int highFreqBin, float floorGain);

    juce::AudioParameterFloat* reductionParam   = nullptr;
    juce::AudioParameterFloat* sensitivityParam = nullptr;
    juce::AudioParameterFloat* rtParam          = nullptr;
    juce::AudioParameterFloat* highFreqParam    = nullptr;
    juce::AudioParameterFloat* dryWetParam      = nullptr;
    juce::AudioParameterFloat* outGainParam     = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DeReverbAudioProcessor)
};
