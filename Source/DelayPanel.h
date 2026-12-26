#pragma once
#include "PluginProcessor.h"

// Tela do pedal de delay: imagem renderizada + controles desenhados por cima.
class DelayPanel final : public juce::Component
{
public:
    explicit DelayPanel (CoroaAmpProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    juce::Rectangle<float> pedalBounds() const;
    juce::Rectangle<float> onPedal (float x, float y, float w, float h) const;
    bool isOn (const char* id) const;
    void set (const char* id, float value);
    void tap();

    CoroaAmpProcessor& processor;
    juce::Image image;
    juce::Slider time, division, feedback, tone, mix;
    using Att = juce::AudioProcessorValueTreeState::SliderAttachment;
    std::unique_ptr<Att> timeA, divisionA, feedbackA, toneA, mixA;
    double lastTap = 0.0;
    juce::Array<double> taps;
};
