#pragma once
#include "MidiTargets.h"
#include "PluginProcessor.h"

// Tela do pedal MOD: chorus, detune, rotary e tremolo podem ser somados. A luz
// de cada um liga/desliga; o nome escolhe qual os knobs ajustam.
class ModPanel final : public juce::Component, public MidiTargets
{
public:
    explicit ModPanel (CoroaAmpProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    juce::String midiTargetAt (juce::Point<float>) const override;
    int selectedType() const;

private:
    juce::Rectangle<float> pedalBounds() const;
    juce::Rectangle<float> onPedal (float x, float y, float w, float h) const;
    static juce::Rectangle<float> modeArea (int type); // na imagem 600x820
    juce::String id (const char* control) const;       // parametro do efeito escolhido
    bool isOn (const juce::String& id) const;
    void toggle (const juce::String& id);
    void attach();

    CoroaAmpProcessor& processor;
    juce::Image image, lever;
    juce::Slider rate, division, depth, mix;
    using Att = juce::AudioProcessorValueTreeState::SliderAttachment;
    std::unique_ptr<Att> rateA, divisionA, depthA, mixA;
    int attached = -1;
};
