#pragma once
#include <map>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "CloudReverb.h"
#include "Compressor.h"
#include "DelayEngine.h"
#include "Modulation.h"
#include "NamSlot.h"
#include "ReverbEngine.h"
#include "Swell.h"
#include "TopBoostAmp.h"
#include "CleanBoutiqueAmp.h"
#include "BritChimeAmp.h"

class CoroaAmpProcessor final : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    CoroaAmpProcessor();
    ~CoroaAmpProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Coroa Amp"; }
    bool acceptsMidi() const override { return true; }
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
    double cpuLoad() const { return loadMeter.getLoadAsProportion(); } // 0..1
    bool liveView = false; // janela no Modo Live (so interface, fora do preset)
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

    // Troca o tipo do delay: cada tipo guarda os proprios ajustes.
    void selectDelayType (int type);
    std::atomic<bool> economy { false };      // menos processamento (tablets fracos)
    // liga/desliga o modo economico, inclusive a versao leve da captura
    void setEconomy (bool on) { economy = on; nam.setLite (on); }
    std::atomic<bool> cleanTest { false };    // diagnostico: entrada direto na saida
    std::atomic<bool> outputEnabled { true }; // o app do tablet comeca mudo
    // Volume geral: vale para todos os presets e cenas, fica guardado no aparelho.
    // 0 = nivel padrao (meio do knob), 8 dB abaixo do ganho cheio para nao sair alto
    static constexpr float minVolumeDb = -40.0f, maxVolumeDb = 12.0f, volumeTrimDb = -8.0f;
    float getVolume() const { return volumeDb.load(); }
    void setVolume (float db);
    // Modo Live: cenas desenhadas como o controlador de pe (preferencia do aparelho)
    bool footswitchView() const;
    void setFootswitchView (bool);
    void selectReverbType (int type);
    void selectDriveType (int type);

    // Arquivos de IR em assets/local e na pasta IRs do usuario
    static juce::File irFolder();
    static juce::File capturesFolder(); // capturas importadas no tablet
    static juce::File volumeFile();
    static juce::Array<juce::File> irFiles();

    // MIDI Learn (chamar na thread da interface). Alvos: id de parametro,
    // "scene:0" a "scene:4", "tap", "tuner" ou "mute".
    void midiLearn (const juce::String& target); // vazio cancela
    juce::String midiLearnTarget() const { return learnTarget; }
    void midiForget (const juce::String& target);
    void midiForgetAll();
    juce::String midiDescription (const juce::String& target) const; // vazio = sem MIDI
    bool midiUsesCC (const juce::String& target) const;
    // Como o botao responde: so no valor alto, em qualquer mensagem, ou seguindo o valor
    enum MidiMode { midiPress, midiAny, midiFollow };
    int midiMode (const juce::String& target) const;
    void setMidiMode (const juce::String& target, int mode);
    juce::String midiLearned;      // alvo que acabou de ser aprendido
    juce::StringArray midiTargets() const; // controles que ja tem MIDI
    static juce::File midiFolder();        // onde ficam os mapeamentos salvos em arquivo
    bool exportMidiMap (const juce::File&) const;
    bool importMidiMap (const juce::File&);
    juce::String midiStatus;       // ultima mensagem recebida
    uint32_t midiStatusTime = 0;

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
    void rotateTails();
    void applyDip (int num);
    void processDelay (int num, bool stereoOut);
    void processReverb (int num);
    void loadOrder();
    void upgradeModState (const juce::XmlElement&);
    void rememberTypeSettings (const char* memoryName, const char* typeId, const juce::StringArray& ids);
    void selectType (const char* memoryName, const char* typeId, const juce::StringArray& ids,
                     int type, const float* firstTime);
    std::vector<float> duckEnvelope;
    float duckLevel = 0.0f;

    struct MidiEvent { int kind = 0, channel = 1, number = 0, value = 0; }; // kind: CC, PC, nota
    struct Mapping { int kind = 0, channel = 1, number = 0, mode = 0; bool unsure = false; uint32_t learnedAt = 0; };
    void readMidi (const juce::MidiBuffer&);
    void handleAsyncUpdate() override;
    void handleMidi (const MidiEvent&);
    void runMidiAction (const juce::String& target, const Mapping&, const MidiEvent&);
    void saveMidiMap() const;
    void loadMidiMap();
    juce::AbstractFifo midiFifo { 64 };
    std::array<MidiEvent, 64> midiQueue {};
    std::map<juce::String, Mapping> midiMap;
    juce::String learnTarget;
    void updateTone();
    void updateDelayTime();
    void ensureScenes();
    juce::Result loadDefaultCapture();
    void setCabEnabled (bool);

    NamSlot nam;
    juce::AudioProcessLoadMeasurer loadMeter;
    TopBoostAmp topBoost;
    CleanBoutiqueAmp cleanBoutique;
    BritChimeAmp britChime;
    static constexpr int tunerSize = 8192;
    std::array<std::atomic<float>, tunerSize> tunerRing {};
    std::atomic<int> tunerWrite { 0 };
    float muteGain = 1.0f, volumeGain = 1.0f;
    std::atomic<float> volumeDb { 0.0f };
    double lastTap = 0.0;
    juce::Array<double> taps;
    juce::dsp::Convolution cab;
    std::atomic<bool> userIR { false };

    juce::dsp::Oversampling<float> oversamplingLite { 1, 1, // modo economico: 2x
        juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR };
    juce::dsp::Oversampling<float> oversampling { 1, 2, // mono, 4x
        juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };
    juce::dsp::IIR::Filter<float> drivePre, drivePost, driveTone, ampTight, ampTone, dcBlock;
    juce::dsp::IIR::Filter<float> cabHP, cabBody, cabBite, cabLP1, cabLP2; // caixa embutida
    juce::dsp::IIR::Filter<float> bassF, midF, trebleF, presenceF;
    // caudas: um motor ativo e os anteriores terminando de soar
    static constexpr int numTails = 3;
    std::array<DelayEngine, numTails> delays;
    std::array<ReverbEngine, numTails> reverbs;
    int activeTail = 0;
    std::atomic<int> switching { 0 };
    std::atomic<uint32_t> switchSerial { 0 };
    uint32_t seenSerial = 0;
    struct Switching // marca uma troca de cena/preset enquanto os ajustes mudam
    {
        CoroaAmpProcessor& owner;
        explicit Switching (CoroaAmpProcessor& o) : owner (o) { ++owner.switching; }
        ~Switching() { ++owner.switchSerial; --owner.switching; }
    };
    std::atomic<bool> loadingFiles { false };
    float dip = 1.0f;
    juce::AudioBuffer<float> timeInput;
    Swell swell;
    Compressor compressor;
    std::array<Modulation, 4> modulation; // chorus, detune, rotary, tremolo
    std::atomic<bool> tapped { false };
    std::atomic<uint32_t> packedOrder { 0x543210u }; // 4 bits por posicao
    juce::AudioBuffer<float> work; // sinal que percorre a cadeia
    bool stereo = false;
    juce::dsp::Limiter<float> limiter;

    juce::SmoothedValue<float> inGain, outGain, driveAmount, levelGain, ampGainS;
    float gateEnv = 0.0f, gateGain = 1.0f;
    int activeInput = 0;
    juce::AudioBuffer<float> cabDry, swellGain;
    double currentSampleRate = 48000.0;
    int maxBlockSize = 512;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CoroaAmpProcessor)
};
