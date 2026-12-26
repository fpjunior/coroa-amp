#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "CloudReverb.h"
#include "Compressor.h"
#include "Modulation.h"
#include "NamSlot.h"
#include "Swell.h"
#include "TopBoostAmp.h"
#include "CleanBoutiqueAmp.h"
#include "BritChimeAmp.h"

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
    double getTailLengthSeconds() const override { return 20.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<double> currentDelayMs { 375.0 }; // tempo em uso, para o pedal de delay
    std::atomic<double> currentBpm { 160.0 };     // andamento: da DAW ou do TAP
    std::atomic<float> inputLevel { 0.0f };  // pico de entrada p/ medidor
    std::atomic<float> outputLevel { 0.0f }; // pico de saida p/ medidor

    // Arquivos do usuario (chamar fora da thread de audio)
    juce::Result loadCapture (const juce::File&);
    juce::Result loadCabIR (const juce::File&);
    void clearCapture();
    void clearCabIR();
    juce::File getCaptureFile() const;
    juce::File getCabIRFile() const;
    double getCaptureSampleRate() const { return nam.getModelSampleRate(); }
    bool captureIncludesCab() const { return nam.includesCab(); }

    // Arquivos embutidos na compilacao (pasta assets/local)
    static juce::StringArray embeddedIRs();
    static juce::String embeddedCapture(); // vazio se nao houver
    juce::Result useEmbeddedIR (const juce::String& name);
    juce::String getCabChoice() const { return apvts.state.getProperty ("irPath").toString(); }

    // Cenas A-E (ficam no estado: vao junto no projeto e no preset)
    static constexpr int numScenes = 5;
    void applyScene (int);
    void storeScene (int);
    int getCurrentScene() const;

    // Presets em arquivo
    static juce::File presetFolder();
    static juce::Array<juce::File> presetFiles();
    juce::Result savePreset (const juce::String& name);
    juce::Result loadPreset (const juce::File&);
    juce::String getPresetName() const { return apvts.state.getProperty ("presetName").toString(); }

    // Ordem da cadeia (fica no estado: vai no preset). Amp e cab andam juntos.
    enum Block { compBlock, driveBlock, ampBlock, modBlock, delayBlock, reverbBlock, numBlocks };
    using Order = std::array<int, numBlocks>;
    Order getOrder() const;
    void setOrder (const Order&);

    // Troca o efeito do pedal MOD: cada um guarda os proprios ajustes.
    void selectModType (int type);

    void tap();                    // tap tempo do delay
    float detectPitch() const;     // Hz, ou 0 sem nota clara
    std::atomic<bool> muted { false }, tuning { false };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    float param (const char* id) const { return apvts.getRawParameterValue (id)->load(); }
    void processChunk (juce::AudioBuffer<float>&, int start, int num);
    void makeMono (int num);
    void makeStereo (int num);
    void processDrive (int num);
    void processAmp (int num);
    void processDelay (int num, bool stereoOut);
    void processReverb (int num);
    void loadOrder();
    void rememberModSettings();
    void updateTone();
    void updateDelayTime();
    void ensureScenes();
    juce::Result loadDefaultCapture();
    void setCabEnabled (bool);

    NamSlot nam;
    TopBoostAmp topBoost;
    CleanBoutiqueAmp cleanBoutique;
    BritChimeAmp britChime;
    static constexpr int tunerSize = 8192;
    std::array<std::atomic<float>, tunerSize> tunerRing {};
    std::atomic<int> tunerWrite { 0 };
    float muteGain = 1.0f;
    double lastTap = 0.0;
    juce::Array<double> taps;
    juce::dsp::Convolution cab;
    std::atomic<bool> userIR { false };

    juce::dsp::Oversampling<float> oversampling { 1, 2, // mono, 4x
        juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };
    juce::dsp::IIR::Filter<float> drivePre, driveTone, ampTight, ampTone, dcBlock;
    juce::dsp::IIR::Filter<float> cabHP, cabBody, cabBite, cabLP1, cabLP2; // caixa embutida
    juce::dsp::IIR::Filter<float> bassF, midF, trebleF, presenceF;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> delayLine; // 2 canais
    juce::dsp::Reverb reverb;
    CloudReverb cloud;
    Swell swell;
    Compressor compressor;
    Modulation modulation;
    std::atomic<bool> tapped { false };
    std::atomic<uint32_t> packedOrder { 0x543210u }; // 4 bits por posicao
    juce::AudioBuffer<float> work; // sinal que percorre a cadeia
    bool stereo = false;
    juce::dsp::Limiter<float> limiter;

    juce::SmoothedValue<float> inGain, outGain, driveAmount, delayMixS, delaySamples, levelGain, ampGainS;
    float gateEnv = 0.0f, gateGain = 1.0f;
    std::array<float, 2> delayDamp {};
    int activeInput = 0;
    juce::AudioBuffer<float> cabDry, swellGain;
    double currentSampleRate = 48000.0;
    int maxBlockSize = 512;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CoroaAmpProcessor)
};
