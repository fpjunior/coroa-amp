#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

// Guarda uma captura NAM (.nam) e troca de captura sem travar o audio.
// load/clear/prepare: chamar fora da thread de audio. process: thread de audio.
class NamSlot
{
public:
    NamSlot();
    ~NamSlot();

    juce::Result load (const juce::File& file);
    juce::Result loadFromMemory (const void* data, int size); // captura embutida
    bool includesCab() const { return hasCab.load(); }         // captura ja tem caixa
    void clear();
    // versao leve da captura (so nas que trazem os dois tamanhos, como as A2)
    void setLite (bool shouldBeLite);
    bool hasLiteVersion() const { return slimmable.load(); }
    void prepare (double sampleRate, int maxBlock);

    // Processa mono no proprio buffer. Retorna false se nao ha captura ativa.
    bool process (float* data, int numSamples);

    double getModelSampleRate() const { return modelRate.load(); } // -1 = desconhecida
    bool isLoaded() const { return loaded.load(); }

private:
    struct Model;
    juce::Result install (std::unique_ptr<Model>);
    std::unique_ptr<Model> model;
    std::vector<float> scratch;
    juce::CriticalSection setupLock; // load/prepare/clear entre si
    juce::SpinLock swapLock;         // troca do ponteiro x audio
    double hostRate = 48000.0;
    int hostBlock = 512;
    bool lite = false; // protegido por setupLock
    std::atomic<double> modelRate { -1.0 };
    std::atomic<bool> loaded { false }, hasCab { false }, slimmable { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NamSlot)
};
