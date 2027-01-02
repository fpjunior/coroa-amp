#pragma once
#include "PluginProcessor.h"

// Mostrador do afinador (usado no STUDIO e no LIVE).
void drawTuner (juce::Graphics&, juce::Rectangle<float> box, bool tuning, float pitch);

class LivePedal;

// Modo Live: os pedais lado a lado num pedalboard, na ordem da cadeia.
class LiveView final : public juce::Component
{
public:
    struct Actions
    {
        std::function<void (int)> stepPreset;        // -1 / +1
        std::function<void()> presets, menu, studio; // listas e volta ao STUDIO
        std::function<void (int)> edit;              // bloco: abre no STUDIO (-1 = caixa)
    };

    LiveView (CoroaAmpProcessor&, Actions);
    ~LiveView() override;
    void refresh (float pitch); // chamado pelo timer do editor
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    struct Key;  // botao pintado (com LED opcional)
    struct Tuner;
    void layoutPedals();
    void paintBoard (juce::Graphics&);
    bool isOn (const char* id) const;
    void toggle (const char* id);

    CoroaAmpProcessor& processor;
    Actions actions;
    juce::Image logo, amp, cab, board; // board: fundo desenhado uma vez por tamanho
    std::array<std::unique_ptr<LivePedal>, 5> pedals;
    std::unique_ptr<Key> prev, next, preset, tap, menu, studio, live, ampKey, cabKey, tuner, tempo, footPreset;
    std::unique_ptr<Tuner> tunerBox;
    juce::Slider input, gate, volume;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> inputA, gateA;
    std::unique_ptr<Key> gateKey;
    juce::Rectangle<int> header, strip, boardArea, footer, ampThumb, cabThumb, meterArea;
    juce::String status;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LiveView)
};
