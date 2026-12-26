#pragma once
#include "PluginProcessor.h"

class CoroaAmpEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit CoroaAmpEditor (CoroaAmpProcessor&);
    ~CoroaAmpEditor() override = default;
    void paint (juce::Graphics&) override;
    void resized() override;
    void timerCallback() override { repaint(); }

private:
    CoroaAmpProcessor& processor;
    juce::Slider inputSlider, driveSlider, bassSlider, midSlider, trebleSlider, delaySlider, reverbSlider, outputSlider;
    juce::Label inputLabel, driveLabel, bassLabel, midLabel, trebleLabel, delayLabel, reverbLabel, outputLabel;
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    std::unique_ptr<SliderAttachment> inputAtt, driveAtt, bassAtt, midAtt, trebleAtt, delayAtt, reverbAtt, outputAtt;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CoroaAmpEditor)
};
