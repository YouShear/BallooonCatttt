#pragma once

#include "PluginProcessor.h"

namespace Palette
{
    inline const juce::Colour pink       { 0xffff4fd8 };
    inline const juce::Colour hotPink    { 0xffff4f8b };
    inline const juce::Colour purple     { 0xff8a3dff };
    inline const juce::Colour deepPurple { 0xff1b0a30 };
}

class CatLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                           juce::Slider&) override;

    void drawToggleButton (juce::Graphics&, juce::ToggleButton&,
                           bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;
};

class BalloonCatAudioProcessorEditor : public juce::AudioProcessorEditor,
                                       private juce::Timer
{
public:
    explicit BalloonCatAudioProcessorEditor (BalloonCatAudioProcessor&);
    ~BalloonCatAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void drawCat (juce::Graphics&, juce::Rectangle<float> area, float anger, bool awake);
    void drawMeter (juce::Graphics&, juce::Rectangle<float> area);

    BalloonCatAudioProcessor& proc;

    CatLookAndFeel laf;
    juce::Slider drive;
    juce::ToggleButton power;

    juce::AudioProcessorValueTreeState::SliderAttachment driveAtt;
    juce::AudioProcessorValueTreeState::ButtonAttachment powerAtt;

    float angry = 0.0f;   // smoothed 0..1
    float level = 0.0f;   // smoothed output peak (linear)
    float phase = 0.0f;   // animation clock (seconds)

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BalloonCatAudioProcessorEditor)
};
