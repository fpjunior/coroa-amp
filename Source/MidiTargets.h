#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

// Telas com botoes desenhados informam qual controle esta em um ponto, para o
// menu de MIDI Learn (botao direito).
struct MidiTargets
{
    virtual ~MidiTargets() = default;
    virtual juce::String midiTargetAt (juce::Point<float>) const = 0;
};
