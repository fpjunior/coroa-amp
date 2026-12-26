#pragma once
#include "PluginProcessor.h"

// Pedal simples: imagem, ate 3 knobs na faixa dourada e um footswitch.
class PedalPanel final : public juce::Component
{
public:
    struct Knob { const char* paramId; const char* name; };

    PedalPanel (CoroaAmpProcessor&, const juce::Image&, const juce::String& title,
                const char* onParamId, const std::array<Knob, 3>&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    juce::Rectangle<float> pedalBounds() const;
    juce::Rectangle<float> onPedal (float x, float y, float w, float h) const;

    CoroaAmpProcessor& processor;
    juce::Image image;
    juce::String title;
    const char* onId;
    std::array<Knob, 3> info;
    std::array<juce::Slider, 3> knobs;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 3> attachments;
};
