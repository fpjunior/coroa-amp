#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <juce_audio_formats/juce_audio_formats.h>

class CoroaAmpProcessor final : public juce::AudioProcessor
{
public:
    CoroaAmpProcessor();
    ~CoroaAmpProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Coroa Amp"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Bloco CAB: carrega IR .wav do usuario ou volta ao IR sintetico padrao.
    // Retorna false (mantendo o IR atual) se o arquivo nao for audio legivel.
    bool loadCabIRFile (const juce::File& file);
    void resetCabIRToSynthetic();
    juce::String getCabIRName() const { return cabIRName; }

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> inputLevel { 0.0f };  // pico de entrada p/ medidor
    std::atomic<float> outputLevel { 0.0f }; // pico de saida p/ medidor

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    struct FilterState { float low = 0.0f, high = 0.0f, pres = 0.0f, verb = 0.0f, verb2 = 0.0f; void reset() { low = high = pres = verb = verb2 = 0.0f; } };
    std::array<FilterState, 2> filters;
    std::array<std::vector<float>, 2> delayBuffers; // um por canal, sem misturar L/R
    std::array<size_t, 2> delayWrite { 0, 0 };
    double currentSampleRate = 44100.0;
    // Convolucao do CAB: latencia zero (algoritmo particionado padrao do JUCE).
    juce::dsp::Convolution cabConvolution;
    juce::AudioBuffer<float> cabDryBuffer; // pre-alocado em prepareToPlay
    juce::String cabIRPath;                // vazio = IR sintetico padrao
    juce::String cabIRName { "sintetico (padrao)" };
    void loadCurrentCabIR();               // (re)carrega a fonte atual do IR
    static juce::AudioBuffer<float> makeSyntheticCabIR (double sampleRate);
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CoroaAmpProcessor)
};
