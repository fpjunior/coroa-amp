#pragma once
#include "PluginProcessor.h"

class CoroaAmpEditor final : public juce::AudioProcessorEditor
{
public:
    explicit CoroaAmpEditor (CoroaAmpProcessor&);
    ~CoroaAmpEditor() override = default;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    CoroaAmpProcessor& processor;
    juce::Slider inputSlider, driveSlider, bassSlider, midSlider, trebleSlider, delaySlider, outputSlider;
    juce::Label inputLabel, driveLabel, bassLabel, midLabel, trebleLabel, delayLabel, outputLabel;
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    std::unique_ptr<SliderAttachment> inputAtt, driveAtt, bassAtt, midAtt, trebleAtt, delayAtt, outputAtt;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CoroaAmpEditor)
};
