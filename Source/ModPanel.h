#pragma once
#include "PluginProcessor.h"

// Tela do pedal de modulacoes: escolhe chorus, detune, rotary ou tremolo.
class ModPanel final : public juce::Component
{
public:
    explicit ModPanel (CoroaAmpProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    juce::Rectangle<float> pedalBounds() const;
    juce::Rectangle<float> onPedal (float x, float y, float w, float h) const;
    static juce::Rectangle<float> modeArea (int type); // na imagem 600x820

    CoroaAmpProcessor& processor;
    juce::Image image, lever;
    juce::Slider rate, division, depth, mix;
    using Att = juce::AudioProcessorValueTreeState::SliderAttachment;
    std::unique_ptr<Att> rateA, divisionA, depthA, mixA;
};
