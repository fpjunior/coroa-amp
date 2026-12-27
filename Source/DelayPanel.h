#pragma once
#include "MidiTargets.h"
#include "PluginProcessor.h"

// Tela do pedal de delay (pedal largo): tres tipos (digital, analogico e multi
// head), modulacao que se soma a qualquer um e figuras separadas para L e R.
class DelayPanel final : public juce::Component, public MidiTargets
{
public:
    explicit DelayPanel (CoroaAmpProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    juce::String midiTargetAt (juce::Point<float>) const override;

private:
    juce::Rectangle<float> pedalBounds() const;
    juce::Rectangle<float> onPedal (float x, float y, float w, float h) const;
    juce::Rectangle<float> typeArea (int type) const;
    juce::Rectangle<float> figureArea (int side, int figure) const; // side: 0 = L, 1 = R
    int choice (const char* id) const;
    bool isOn (const char* id) const;
    void set (const char* id, float value);

    CoroaAmpProcessor& processor;
    juce::Image image, lever;
    juce::Slider time, division, feedback, tone, mix, depth;
    using Att = juce::AudioProcessorValueTreeState::SliderAttachment;
    std::unique_ptr<Att> timeA, divisionA, feedbackA, toneA, mixA, depthA;
};
