#include "PluginProcessor.h"
#include "PluginEditor.h"

DeReverbAudioProcessorEditor::DeReverbAudioProcessorEditor (DeReverbAudioProcessor& p)
    : juce::AudioProcessorEditor (&p), processorRef (p)
{
    auto setupKnob = [this] (juce::Slider& s, juce::Label& l, const juce::String& name)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 20);
        addAndMakeVisible (s);

        l.setText (name, juce::dontSendNotification);
        l.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (l);
    };

    setupKnob (amountSlider,  amountLabel,  "Amount");
    setupKnob (rtSlider,      rtLabel,      "Reverb Time");
    setupKnob (dryWetSlider,  dryWetLabel,  "Dry / Wet");
    setupKnob (outGainSlider, outGainLabel, "Output");

    amountAttach  = std::make_unique<SliderAttachment> (processorRef.parameters, "amount",  amountSlider);
    rtAttach      = std::make_unique<SliderAttachment> (processorRef.parameters, "rt",      rtSlider);
    dryWetAttach  = std::make_unique<SliderAttachment> (processorRef.parameters, "drywet",  dryWetSlider);
    outGainAttach = std::make_unique<SliderAttachment> (processorRef.parameters, "outgain", outGainSlider);

    setSize (520, 240);
}

DeReverbAudioProcessorEditor::~DeReverbAudioProcessorEditor() = default;

void DeReverbAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff202428));
    g.setColour (juce::Colours::white);
    g.setFont (20.0f);
    g.drawFittedText ("DeReverb v0.1",
                      getLocalBounds().removeFromTop (32),
                      juce::Justification::centred, 1);
}

void DeReverbAudioProcessorEditor::resized()
{
    auto bounds = getLocalBounds().reduced (10);
    bounds.removeFromTop (32); // header

    const int numKnobs = 4;
    const int knobW = bounds.getWidth() / numKnobs;

    auto laneFor = [&] (int idx, juce::Slider& s, juce::Label& l)
    {
        auto lane = juce::Rectangle<int> (bounds.getX() + idx * knobW,
                                          bounds.getY(),
                                          knobW,
                                          bounds.getHeight());
        l.setBounds (lane.removeFromTop (20));
        s.setBounds (lane.reduced (8));
    };

    laneFor (0, amountSlider,  amountLabel);
    laneFor (1, rtSlider,      rtLabel);
    laneFor (2, dryWetSlider,  dryWetLabel);
    laneFor (3, outGainSlider, outGainLabel);
}
