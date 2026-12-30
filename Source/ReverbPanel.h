#pragma once
#include "MidiTargets.h"
#include "PluginProcessor.h"

// Tela do pedal de reverb: ROOM, HALL, PLATE ou CLOUD (pedal largo).
class ReverbPanel final : public juce::Component, public MidiTargets
{
public:
    explicit ReverbPanel (CoroaAmpProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    juce::String midiTargetAt (juce::Point<float>) const override;

private:
    juce::Rectangle<float> pedalBounds() const;
    juce::Rectangle<float> onPedal (float x, float y, float w, float h) const;
    juce::Rectangle<float> typeArea (int slot) const;
    bool isOn (const char* id) const;
    void toggle (const char* id);

    CoroaAmpProcessor& processor;
    juce::Image image, lever;
    juce::Slider mix, decay, tone, shimmer, rise, preDelay, duck;
    using Att = juce::AudioProcessorValueTreeState::SliderAttachment;
    std::unique_ptr<Att> mixA, decayA, toneA, shimmerA, riseA, preDelayA, duckA;
};
