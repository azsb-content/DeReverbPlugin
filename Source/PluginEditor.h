#pragma once

#include "PluginProcessor.h"

class DeReverbAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit DeReverbAudioProcessorEditor (DeReverbAudioProcessor&);
    ~DeReverbAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    DeReverbAudioProcessor& processorRef;

    juce::Slider amountSlider, rtSlider, dryWetSlider, outGainSlider;
    juce::Label  amountLabel,  rtLabel,  dryWetLabel,  outGainLabel;

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    std::unique_ptr<SliderAttachment> amountAttach, rtAttach, dryWetAttach, outGainAttach;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DeReverbAudioProcessorEditor)
};
