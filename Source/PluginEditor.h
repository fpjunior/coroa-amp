#pragma once
#include "PluginProcessor.h"

// Interface v3: presets no topo, cadeia com miniaturas, tela do bloco no centro,
// cenas, tap tempo e afinador embaixo.
class CoroaAmpEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    void openMidiMenuAt (juce::Point<int>); // app do tablet: mapear tocando na tela
    enum class View { tuner, comp, drive, amp, cab, mod, delay, reverb };

    explicit CoroaAmpEditor (CoroaAmpProcessor&);
    ~CoroaAmpEditor() override;
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void showView (View);
    void tick() { timerCallback(); }

private:
    struct Impl;
    void timerCallback() override;
    void refresh();
    void chooseFile (bool capture);
    void chooseCab();
    void midiMenu (juce::Component*, juce::Point<float>);
    void midiMapMenu();
    void midiFile (bool saving);
    juce::String midiName (const juce::String& target) const;
    void layoutChain();
    void dropBlock (int tile);
    void previewDrag (int tile);
    CoroaAmpProcessor::Order orderForDrag (int tile) const;
    void moveBlock (int step);
    void stepPreset (int delta);
    void presetMenu();
    void importPreset();
    void save (bool askName);
    void loadPreset (const juce::File&);
    void showError (const juce::Result&);

    CoroaAmpProcessor& processor;
    std::unique_ptr<Impl> impl;
    View view = View::amp;
    float pitch = 0.0f;
    int ticks = 0;

    juce::Rectangle<int> headerArea, chainArea, titleArea, mainArea, ioArea, scenesArea;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CoroaAmpEditor)
};
