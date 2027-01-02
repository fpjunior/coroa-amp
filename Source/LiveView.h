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
        // tela completa de um bloco para ampliar (-1 = caixa), com a proporcao dela
        std::function<std::unique_ptr<juce::Component> (int, float& aspect)> zoom;
        juce::StringArray sceneNames;
    };

    LiveView (CoroaAmpProcessor&, Actions);
    ~LiveView() override;
    void refresh (float pitch); // chamado pelo timer do editor
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;
    void openZoom (int block); // -1 = caixa
    void closeZoom();

private:
    struct Key;  // botao pintado (com LED opcional)
    struct Tuner;
    struct Zoom;
    struct Switch; // chave de alavanca (cabecote e gabinete)
    struct Scenes; // cenas no board: botoes ou o desenho do controlador
    void layoutPedals (bool animate = false);
    std::vector<int> shownKinds() const; // pedais no board, na ordem da cadeia
    bool isRemoved (int block) const;
    void setRemoved (int block, bool);
    std::function<void()> removeLater (int block); // seguro para chamar de um menu
    void restoreMenu();
    void dragPedal (int kind, int dx, int dy);
    bool draggedAway (int kind) const;
    void dropPedal (int kind);
    void paintVu (juce::Graphics&, juce::Rectangle<float>) const;
    juce::AffineTransform toScreen() const;
    void paintWiring (juce::Graphics&);
    bool isOn (const char* id) const;
    void toggle (const char* id);

    CoroaAmpProcessor& processor;
    Actions actions;
    juce::Image logo, amp, cab;
    std::array<std::unique_ptr<LivePedal>, 5> pedals;
    std::unique_ptr<Key> preset, tap, menu, modeSwitch, tuner, tempo, restore;
    std::unique_ptr<Switch> ampKey, cabKey;
    std::unique_ptr<Tuner> tunerBox;
    std::unique_ptr<Scenes> sceneBar;
    std::unique_ptr<Key> sceneStyle;
    bool footswitch = false;
    std::unique_ptr<Zoom> zoomBox;
    juce::ComponentAnimator animator;
    int dragKind = -1;
    juce::Point<int> dragHome;
    std::vector<int> dragOrder; // pedais na ordem em que cairiam
    juce::Slider input, gate, volume;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> inputA, gateA;
    std::unique_ptr<Key> gateKey;
    juce::Rectangle<int> header, strip, boardArea, footer, ampThumb, cabThumb, meterArea, tabArea, presetLine, vuArea, bpmArea, cpuArea;
    float vu = 0.0f;
    juce::String status;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LiveView)
};
