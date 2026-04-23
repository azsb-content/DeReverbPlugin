#include "PluginProcessor.h"
#include "PluginEditor.h"

// ── Palette ──────────────────────────────────────────────────────────────────
static const juce::Colour kBgDark   { 0xff1a1d22 };
static const juce::Colour kBgPanel  { 0xff22262e };
static const juce::Colour kAccent   { 0xff00b4d8 };
static const juce::Colour kBorder   { 0xff3a3f4a };
static const juce::Colour kTextDim  { 0xff8899aa };

// ── DeReverbLookAndFeel ───────────────────────────────────────────────────────

DeReverbLookAndFeel::DeReverbLookAndFeel()
{
    setColour (juce::Slider::thumbColourId,               kAccent);
    setColour (juce::Slider::rotarySliderFillColourId,    kAccent);
    setColour (juce::Slider::rotarySliderOutlineColourId, kBorder);
    setColour (juce::Slider::textBoxTextColourId,         juce::Colours::white);
    setColour (juce::Slider::textBoxOutlineColourId,      kBorder);
    setColour (juce::Slider::textBoxBackgroundColourId,   kBgDark);
    setColour (juce::Slider::textBoxHighlightColourId,    kAccent.withAlpha (0.35f));
    setColour (juce::Label::textColourId,                 kTextDim);
}

// ── Editor ───────────────────────────────────────────────────────────────────

DeReverbAudioProcessorEditor::DeReverbAudioProcessorEditor (DeReverbAudioProcessor& p)
    : juce::AudioProcessorEditor (&p), processorRef (p)
{
    setLookAndFeel (&customLF);

    auto setupKnob = [this] (juce::Slider& s, juce::Label& l, const juce::String& name)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 72, 18);
        addAndMakeVisible (s);

        l.setText (name, juce::dontSendNotification);
        l.setJustificationType (juce::Justification::centred);
        l.setFont (juce::Font (10.0f, juce::Font::bold));
        addAndMakeVisible (l);
    };

    setupKnob (reductionSlider,   reductionLabel,   "REDUCTION");
    setupKnob (sensitivitySlider, sensitivityLabel, "SENSITIVITY");
    setupKnob (rtSlider,          rtLabel,          "REVERB TIME");
    setupKnob (highFreqSlider,    highFreqLabel,    "HIGH FREQ");
    setupKnob (dryWetSlider,      dryWetLabel,      "DRY / WET");
    setupKnob (outGainSlider,     outGainLabel,     "OUTPUT GAIN");

    reductionAttach   = std::make_unique<SliderAttachment> (processorRef.parameters, "reduction",   reductionSlider);
    sensitivityAttach = std::make_unique<SliderAttachment> (processorRef.parameters, "sensitivity", sensitivitySlider);
    rtAttach          = std::make_unique<SliderAttachment> (processorRef.parameters, "rt",          rtSlider);
    highFreqAttach    = std::make_unique<SliderAttachment> (processorRef.parameters, "highfreq",    highFreqSlider);
    dryWetAttach      = std::make_unique<SliderAttachment> (processorRef.parameters, "drywet",      dryWetSlider);
    outGainAttach     = std::make_unique<SliderAttachment> (processorRef.parameters, "outgain",     outGainSlider);

    setSize (564, 330);
}

DeReverbAudioProcessorEditor::~DeReverbAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void DeReverbAudioProcessorEditor::paint (juce::Graphics& g)
{
    // Background
    g.fillAll (kBgDark);

    // Header bar
    const int headerH = 44;
    g.setColour (kBgPanel);
    g.fillRect (0, 0, getWidth(), headerH);

    // Accent line under header
    g.setColour (kAccent);
    g.fillRect (0, headerH - 2, getWidth(), 2);

    // Plugin name
    g.setColour (kAccent);
    g.setFont (juce::Font (18.0f, juce::Font::bold));
    g.drawText ("DeReverb", { 14, 0, 180, headerH }, juce::Justification::centredLeft);

    // Version + author
    g.setColour (kTextDim);
    g.setFont (juce::Font (11.0f));
    g.drawText ("v1.0  |  Dylan Heckert",
                { 0, 0, getWidth() - 12, headerH }, juce::Justification::centredRight);

    // Section labels and divider
    const int row1Y   = headerH + 20;       // where the first knob row starts
    const int rowH    = 120;
    const int dividerY = row1Y + rowH + 4;

    g.setColour (kBorder);
    g.drawHorizontalLine (dividerY, 12.0f, (float) getWidth() - 12);

    g.setColour (kAccent.withAlpha (0.65f));
    g.setFont (juce::Font (10.0f, juce::Font::bold));
    g.drawText ("PROCESSING",
                { 14, headerH + 4, 160, 14 }, juce::Justification::centredLeft);
    g.drawText ("OUTPUT",
                { 14, dividerY + 6, 160, 14 }, juce::Justification::centredLeft);
}

void DeReverbAudioProcessorEditor::resized()
{
    const int headerH  = 44;
    const int secLblH  = 20;   // space reserved for section label above each row
    const int rowH     = 120;
    const int knobW    = getWidth() / 3;

    const int row1Y = headerH + secLblH;                 // y=64
    const int row2Y = row1Y + rowH + secLblH + 6;        // y=64+120+26=210

    auto placeKnob = [&] (int col, int rowY, juce::Slider& s, juce::Label& l)
    {
        juce::Rectangle<int> cell (col * knobW, rowY, knobW, rowH);
        l.setBounds (cell.removeFromTop (18).reduced (4, 0));
        s.setBounds (cell.reduced (6, 2));
    };

    placeKnob (0, row1Y, reductionSlider,   reductionLabel);
    placeKnob (1, row1Y, sensitivitySlider, sensitivityLabel);
    placeKnob (2, row1Y, rtSlider,          rtLabel);

    placeKnob (0, row2Y, highFreqSlider,    highFreqLabel);
    placeKnob (1, row2Y, dryWetSlider,      dryWetLabel);
    placeKnob (2, row2Y, outGainSlider,     outGainLabel);
}
