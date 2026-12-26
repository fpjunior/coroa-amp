#pragma once
#include "MidiTargets.h"
#include "PluginProcessor.h"

// Tela do pedal de delay: imagem renderizada + controles desenhados por cima.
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
    bool isOn (const char* id) const;
    void set (const char* id, float value);

    CoroaAmpProcessor& processor;
    juce::Image image, lever;
    juce::Slider time, division, feedback, tone, mix;
    using Att = juce::AudioProcessorValueTreeState::SliderAttachment;
    std::unique_ptr<Att> timeA, divisionA, feedbackA, toneA, mixA;
};
