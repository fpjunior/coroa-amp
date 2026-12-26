#pragma once
#include "PluginProcessor.h"

// Interface v2 do Coroa Amp: cadeia de sinal no topo, amplificador desenhado
// no centro, cenas embaixo. Identidade propria (verde escuro/dourado,
// estrada/culto), tudo desenhado em vetor com JUCE Graphics.
class CoroaAmpEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit CoroaAmpEditor (CoroaAmpProcessor&);
    ~CoroaAmpEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void timerCallback() override { repaint(); }

private:
    struct Scene
    {
        const char* letter;
        const char* name;
        float input, drive, bass, mid, treble, presence, delay, reverb, output;
    };
    static constexpr Scene scenes[5] = {
        { "A", "CLEAN",    0.0f,  5.0f, 2.0f,  0.0f, 3.0f, 2.0f, 25.0f, 35.0f,  0.0f },
        { "B", "CRUNCH",   2.0f, 28.0f, 1.0f,  2.0f, 2.0f, 1.0f, 12.0f, 18.0f, -2.0f },
        { "C", "DRIVE",    3.0f, 45.0f, 1.0f,  3.0f, 2.0f, 2.0f, 15.0f, 20.0f, -3.0f },
        { "D", "AMBIENTE", 0.0f,  8.0f, 2.0f, -1.0f, 3.0f, 3.0f, 45.0f, 60.0f, -1.0f },
        { "E", "SOLO",     6.0f, 65.0f, 0.0f,  5.0f, 3.0f, 3.0f, 35.0f, 25.0f, -4.0f },
    };

    void applyScene (int index);
    void chooseFile (bool capture);
    void refreshFileLabels();
    void chooseCab();
    enum class View { amp, drive, delay, reverb };
    void showView (View);
    View view = View::amp;
    void setParam (const char* id, float value);
    bool getBoolParam (const char* id) const;
    void toggleBoolParam (const char* id);

    CoroaAmpProcessor& processor;
    struct Impl;
    std::unique_ptr<Impl> impl;
    int currentScene = 0;

    juce::Rectangle<int> headerArea, chainArea, ampArea, scenesArea;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CoroaAmpEditor)
};
