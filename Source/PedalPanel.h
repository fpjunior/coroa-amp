#pragma once
#include "MidiTargets.h"
#include "PluginProcessor.h"

// Pedal stompbox (drive e compressor): imagem 600x820, knobs e um footswitch.
class PedalPanel final : public juce::Component, public MidiTargets
{
public:
    struct Knob { const char* paramId; const char* name; float x, y; }; // centro na imagem

    PedalPanel (CoroaAmpProcessor&, const juce::Image&, const juce::String& title,
                juce::Colour accent, const char* onParamId, const std::vector<Knob>&);
    // botoes no alto do pedal; o primeiro knob muda de nome conforme o tipo
    struct Type { const char* name; int value; const char* gainName; };
    void setTypes (const char* paramId, std::vector<Type>, std::function<void (int)> select);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    juce::String midiTargetAt (juce::Point<float>) const override;

private:
    juce::Rectangle<float> pedalBounds() const;
    juce::Rectangle<float> typeArea (int slot) const;
    const char* typeId = nullptr;
    std::vector<Type> types;
    std::function<void (int)> selectType;
    juce::Rectangle<float> onPedal (float x, float y, float w, float h) const;

    CoroaAmpProcessor& processor;
    juce::Image image;
    juce::String title;
    juce::Colour accent;
    const char* onId;
    std::vector<Knob> info;
    juce::OwnedArray<juce::Slider> knobs;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::SliderAttachment> attachments;
};
