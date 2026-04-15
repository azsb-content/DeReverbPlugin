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

    int getNumPrograms() override                            { return 1; }
    int getCurrentProgram() override                         { return 0; }
    void setCurrentProgram (int) override                    {}
    const juce::String getProgramName (int) override         { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState parameters;

private:
    static constexpr int fftOrder      = 11;            // 2048-point FFT
    static constexpr int fftSize       = 1 << fftOrder; // 2048
    static constexpr int hopSize       = fftSize / 4;   // 75% overlap (512)
    static constexpr int inFIFOLatency = fftSize - hopSize;
    static constexpr int numBins       = fftSize / 2 + 1;

    juce::dsp::FFT fft { fftOrder };
    std::vector<float> windowFn;

    struct ChannelState
    {
        std::vector<float> inFIFO;          // sliding input window
        std::vector<float> outAccum;        // overlap-add accumulator
        std::vector<float> fftBuffer;       // 2 * fftSize workspace for FFT
        std::vector<float> reverbEstimate;  // per-bin smoothed magnitude^2
        int inFIFOIndex = 0;
    };

    std::vector<ChannelState> channels;

    void processFrame (ChannelState& ch, float amount, float decayCoeff, float floorGain);

    juce::AudioParameterFloat* amountParam  = nullptr;
    juce::AudioParameterFloat* rtParam      = nullptr;
    juce::AudioParameterFloat* dryWetParam  = nullptr;
    juce::AudioParameterFloat* outGainParam = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DeReverbAudioProcessor)
};
