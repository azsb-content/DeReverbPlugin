#pragma once

#include "PluginProcessor.h"

// Custom colour scheme — applied once to each editor instance so it doesn't
// bleed into other plugins loaded in the same host process.
class DeReverbLookAndFeel : public juce::LookAndFeel_V4
{
public:
    DeReverbLookAndFeel();
};

class DeReverbAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit DeReverbAudioProcessorEditor (DeReverbAudioProcessor&);
    ~DeReverbAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    DeReverbAudioProcessor& processorRef;

    DeReverbLookAndFeel customLF;

    // Row 1 — processing controls
    juce::Slider reductionSlider, sensitivitySlider, rtSlider;
    juce::Label  reductionLabel,  sensitivityLabel,  rtLabel;

    // Row 2 — output controls
    juce::Slider highFreqSlider, dryWetSlider, outGainSlider;
    juce::Label  highFreqLabel,  dryWetLabel,  outGainLabel;

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    std::unique_ptr<SliderAttachment> reductionAttach, sensitivityAttach, rtAttach;
    std::unique_ptr<SliderAttachment> highFreqAttach,  dryWetAttach,      outGainAttach;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DeReverbAudioProcessorEditor)
};
