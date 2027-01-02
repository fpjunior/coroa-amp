#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#if COROA_HAS_LOCAL
 #include "LocalData.h"
#endif

namespace
{
// Parametros que cada cena guarda (o tempo do delay e global).
const char* const sceneIds[] = { "inputGain", "drive", "driveTone", "driveLevel", "driveType", "ampGain", "bass", "mid",
    "treble", "presence", "delayMix", "delayFeedback", "delayTone", "delaySync", "delayDiv", "delayPing", "delayType",
    "delayMod", "delayModDepth", "delayDivL", "delayDivR", "delayDivC", "delayTriple",
    "reverbMix", "reverbSize", "reverbTone", "outputGain", "driveOn", "delayOn", "reverbOn", "cabOn", "ampOn", "cabMix",
    "reverbType", "reverbShimmer", "reverbPreDelay", "reverbDuck", "ampModel", "cut",
    "reverbSwell", "swellTime",
    "compOn", "compSustain", "compAttack", "compLevel", "compBlend",
    "modOn",
    "chorusOn", "chorusRate", "chorusDepth", "chorusMix", "chorusSync", "chorusDiv",
    "detuneOn", "detuneRate", "detuneDepth", "detuneMix", "detuneSync", "detuneDiv",
    "rotaryOn", "rotaryRate", "rotaryDepth", "rotaryMix", "rotarySync", "rotaryDiv",
    "tremoloOn", "tremoloRate", "tremoloDepth", "tremoloMix", "tremoloSync", "tremoloDiv" };

struct FactoryScene { float input, drive, bass, mid, treble, presence, delay, reverb, output; };
const char* const modPrefixes[] = { "chorus", "detune", "rotary", "tremolo" };
const char* const modNames[] = { "Chorus", "Detune", "Rotary", "Tremolo" };
// ponto de partida de cada efeito: rate, depth, mix, figura
constexpr float modStart[4][4] = { { 35.0f, 50.0f, 70.0f, 2.0f }, { 35.0f, 35.0f, 70.0f, 2.0f },
                                   { 30.0f, 60.0f, 100.0f, 2.0f }, { 55.0f, 60.0f, 100.0f, 3.0f } };

const char* const blockNames[] = { "comp", "drive", "amp", "mod", "delay", "reverb" };

// On, Rate, Depth, Mix, Sync, Div de cada efeito
const char* const modIds[4][6] = {
    { "chorusOn", "chorusRate", "chorusDepth", "chorusMix", "chorusSync", "chorusDiv" },
    { "detuneOn", "detuneRate", "detuneDepth", "detuneMix", "detuneSync", "detuneDiv" },
    { "rotaryOn", "rotaryRate", "rotaryDepth", "rotaryMix", "rotarySync", "rotaryDiv" },
    { "tremoloOn", "tremoloRate", "tremoloDepth", "tremoloMix", "tremoloSync", "tremoloDiv" },
};

constexpr FactoryScene factory[] = {
    { 0.0f,  5.0f, 2.0f,  0.0f, 3.0f, 2.0f, 25.0f, 35.0f,  0.0f },  // CLEAN
    { 2.0f, 28.0f, 1.0f,  2.0f, 2.0f, 1.0f, 12.0f, 18.0f, -2.0f },  // CRUNCH
    { 3.0f, 45.0f, 1.0f,  3.0f, 2.0f, 2.0f, 15.0f, 20.0f, -3.0f },  // DRIVE
    { 0.0f,  8.0f, 2.0f, -1.0f, 3.0f, 3.0f, 45.0f, 60.0f, -1.0f },  // AMBIENTE
    { 6.0f, 65.0f, 0.0f,  5.0f, 3.0f, 3.0f, 35.0f, 25.0f, -4.0f },  // SOLO
};

struct Embedded { juce::String name; const char* data = nullptr; int size = 0; };

juce::Array<Embedded> embeddedFiles (const juce::String& extension)
{
    juce::Array<Embedded> found;
   #if COROA_HAS_LOCAL
    for (int i = 0; i < LocalData::namedResourceListSize; ++i)
    {
        Embedded e;
        e.name = juce::String::fromUTF8 (LocalData::originalFilenames[i]);
        e.data = LocalData::getNamedResource (LocalData::namedResourceList[i], e.size);
        if (e.name.endsWithIgnoreCase (extension))
            found.add (e);
    }
   #else
    juce::ignoreUnused (extension);
   #endif
    return found;
}
}

CoroaAmpProcessor::CoroaAmpProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    // Ja abre com a captura embutida, se houver
    if (loadDefaultCapture().wasOk())
        setCabEnabled (! nam.includesCab());
    ensureScenes();
    loadMidiMap();
    const auto saved = volumeFile().loadFileAsString();
    if (saved.isNotEmpty())
        volumeDb = juce::jlimit (minVolumeDb, maxVolumeDb, saved.getFloatValue());
    volumeGain = juce::Decibels::decibelsToGain (volumeDb.load() + volumeTrimDb);
}

juce::File CoroaAmpProcessor::volumeFile()
{
    return presetFolder().getParentDirectory().getChildFile ("volume2.txt");
}

void CoroaAmpProcessor::setVolume (float db)
{
    volumeDb = juce::jlimit (minVolumeDb, maxVolumeDb, db);
    volumeFile().getParentDirectory().createDirectory();
    volumeFile().replaceWithText (juce::String (volumeDb.load(), 1));
}

bool CoroaAmpProcessor::footswitchView() const
{
    return volumeFile().getSiblingFile ("footswitch.txt").loadFileAsString() != "0"; // padrao: o controlador
}

void CoroaAmpProcessor::setFootswitchView (bool on)
{
    const auto file = volumeFile().getSiblingFile ("footswitch.txt");
    file.getParentDirectory().createDirectory();
    file.replaceWithText (on ? "1" : "0");
}

CoroaAmpProcessor::~CoroaAmpProcessor()
{
    cancelPendingUpdate();
}

// Cria as cenas de fabrica quando o estado (novo ou antigo) nao tem cenas.
void CoroaAmpProcessor::ensureScenes()
{
    auto existing = apvts.state.getChildWithName ("SCENES");
    if (existing.isValid())
    {
        // cenas salvas antes do reverb cloud: a AMBIENTE passa a usar o cloud
        for (int i = 0; i < existing.getNumChildren(); ++i)
        {
            auto scene = existing.getChild (i);
            if (! scene.hasProperty ("reverbType"))
            {
                scene.setProperty ("reverbType", i == 3 ? 1.0f : 0.0f, nullptr);
                scene.setProperty ("reverbShimmer", 30.0f, nullptr);
            }
            if (! scene.hasProperty ("chorusOn") && scene.hasProperty ("modType"))
            {   // cena salva quando o MOD tinha um efeito por vez
                const int type = juce::jlimit (0, 3, (int) scene.getProperty ("modType"));
                for (int t = 0; t < 4; ++t)
                    scene.setProperty (juce::String (modPrefixes[t]) + "On", t == type ? 1.0f : 0.0f, nullptr);
                for (auto* control : { "Rate", "Depth", "Mix", "Sync", "Div" })
                    if (scene.hasProperty (juce::String ("mod") + control))
                        scene.setProperty (juce::String (modPrefixes[type]) + control,
                                           scene.getProperty (juce::String ("mod") + control), nullptr);
            }
            if (! scene.hasProperty ("delayMod") && juce::roundToInt ((float) scene.getProperty ("delayType")) == 2)
            {
                scene.setProperty ("delayType", 0.0f, nullptr);
                scene.setProperty ("delayMod", 1.0f, nullptr);
            }
            for (auto* id : sceneIds) // controles criados depois: entram no valor padrao
                if (! scene.hasProperty (id))
                    if (auto* p = apvts.getParameter (id))
                        scene.setProperty (id, p->convertFrom0to1 (p->getDefaultValue()), nullptr);
        }
        return;
    }
    juce::ValueTree scenes ("SCENES");
    for (const auto& f : factory)
    {
        juce::ValueTree scene ("SCENE");
        for (auto* id : sceneIds)
        {
            auto* p = apvts.getParameter (id);
            scene.setProperty (id, p->convertFrom0to1 (p->getDefaultValue()), nullptr);
        }
        const std::pair<const char*, float> values[] = { { "inputGain", f.input }, { "drive", f.drive },
            { "bass", f.bass }, { "mid", f.mid }, { "treble", f.treble }, { "presence", f.presence },
            { "delayMix", f.delay }, { "reverbMix", f.reverb }, { "outputGain", f.output },
            { "cabOn", nam.includesCab() ? 0.0f : 1.0f } };
        for (const auto& v : values)
            scene.setProperty (v.first, v.second, nullptr);
        if (&f == &factory[3]) // AMBIENTE: cloud longo para worship
        {
            scene.setProperty ("reverbType", 1.0f, nullptr);
            scene.setProperty ("reverbSize", 65.0f, nullptr);
        }
        scenes.appendChild (scene, nullptr);
    }
    apvts.state.appendChild (scenes, nullptr);
}

int CoroaAmpProcessor::getCurrentScene() const
{
    return juce::jlimit (0, numScenes - 1, (int) apvts.state.getProperty ("scene", 0));
}

namespace
{
// O que cada tipo guarda. O TIME do delay fica de fora: e o tempo da musica (TAP).
const juce::StringArray delayMemoryIds { "delayDiv", "delayFeedback", "delayMix", "delayTone", "delaySync",
                                         "delayPing", "delayMod", "delayModDepth", "delayDivL", "delayDivR",
                                         "delayDivC", "delayTriple" };
const juce::StringArray reverbMemoryIds { "reverbMix", "reverbSize", "reverbTone", "reverbShimmer",
                                          "reverbPreDelay", "reverbDuck" };
const juce::StringArray driveMemoryIds { "drive", "driveTone", "driveLevel" };
// ponto de partida de cada drive (mesma ordem): overdrive, boost, distortion, fuzz
constexpr float driveStart[4][3] = { { 45.0f, 56.0f, 0.0f }, { 40.0f, 75.0f, 0.0f },
                                     { 55.0f, 55.0f, 0.0f }, { 65.0f, 45.0f, 0.0f } };
// ponto de partida do hall e do plate (mesma ordem da lista acima)
constexpr float hallStart[]  = { 35.0f, 65.0f, 55.0f, 30.0f, 60.0f, 55.0f };
constexpr float plateStart[] = { 30.0f, 60.0f, 70.0f, 30.0f, 35.0f, 45.0f };
}

void CoroaAmpProcessor::rememberTypeSettings (const char* memoryName, const char* typeId, const juce::StringArray& ids)
{
    const int type = juce::roundToInt (param (typeId));
    auto memory = apvts.state.getOrCreateChildWithName (memoryName, nullptr);
    while (memory.getNumChildren() < 4)
        memory.appendChild (juce::ValueTree ("TYPE"), nullptr);
    auto entry = memory.getChild (type);
    for (const auto& id : ids)
        entry.setProperty (id, apvts.getRawParameterValue (id)->load(), nullptr);
}

void CoroaAmpProcessor::selectType (const char* memoryName, const char* typeId, const juce::StringArray& ids,
                                    int type, const float* firstTime)
{
    auto set = [this] (const juce::String& id, float value)
    {
        if (auto* p = apvts.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (value));
            p->endChangeGesture();
        }
    };
    type = juce::jlimit (0, 3, type);
    if (type == juce::roundToInt (param (typeId)))
        return;
    rememberTypeSettings (memoryName, typeId, ids);
    const auto entry = apvts.state.getChildWithName (memoryName).getChild (type);
    const Switching change (*this); // a cauda do tipo anterior termina como estava
    set (typeId, (float) type);
    for (int i = 0; i < ids.size(); ++i) // primeira vez: ponto de partida, ou knobs como estao
        if (entry.hasProperty (ids[i]))
            set (ids[i], (float) entry.getProperty (ids[i]));
        else if (firstTime != nullptr)
            set (ids[i], firstTime[i]);
}

void CoroaAmpProcessor::selectDelayType (int type)
{
    selectType ("DELAYMEM", "delayType", delayMemoryIds, type, nullptr);
}

void CoroaAmpProcessor::selectDriveType (int type)
{
    selectType ("DRIVEMEM", "driveType", driveMemoryIds, type, driveStart[juce::jlimit (0, 3, type)]);
}

void CoroaAmpProcessor::selectReverbType (int type)
{
    selectType ("REVMEM", "reverbType", reverbMemoryIds, type,
                type == ReverbEngine::hall ? hallStart : type == ReverbEngine::plate ? plateStart : nullptr);
}

void CoroaAmpProcessor::applyScene (int index)
{
    ensureScenes();
    rememberTypeSettings ("DELAYMEM", "delayType", delayMemoryIds);
    rememberTypeSettings ("REVMEM", "reverbType", reverbMemoryIds);
    rememberTypeSettings ("DRIVEMEM", "driveType", driveMemoryIds);
    const Switching change (*this);
    const auto scene = apvts.state.getChildWithName ("SCENES").getChild (index);
    apvts.state.setProperty ("scene", index, nullptr);
    for (auto* id : sceneIds)
        if (scene.hasProperty (id))
            if (auto* p = apvts.getParameter (id))
                p->setValueNotifyingHost (p->convertTo0to1 ((float) scene.getProperty (id)));
}

void CoroaAmpProcessor::storeScene (int index)
{
    ensureScenes();
    auto scene = apvts.state.getChildWithName ("SCENES").getChild (index);
    for (auto* id : sceneIds)
        scene.setProperty (id, param (id), nullptr);
}

juce::File CoroaAmpProcessor::presetFolder()
{
    auto root = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #if JUCE_MAC
    root = root.getChildFile ("Application Support");
   #endif
    return root.getChildFile ("Kralinfo/Coroa Amp/Presets");
}

juce::Array<juce::File> CoroaAmpProcessor::presetFiles()
{
    auto files = presetFolder().findChildFiles (juce::File::findFiles, false, "*.coroa");
    files.sort();
    return files;
}

juce::Result CoroaAmpProcessor::savePreset (const juce::String& name)
{
    const auto clean = juce::File::createLegalFileName (name.trim());
    if (clean.isEmpty())
        return juce::Result::fail ("Digite um nome para o preset.");
    if (presetFolder().createDirectory().failed())
        return juce::Result::fail ("Nao consegui criar a pasta de presets.");
    storeScene (getCurrentScene());
    apvts.state.setProperty ("presetName", clean, nullptr);
    juce::MemoryBlock data;
    getStateInformation (data);
    if (! presetFolder().getChildFile (clean + ".coroa").replaceWithData (data.getData(), data.getSize()))
        return juce::Result::fail ("Nao consegui salvar o preset.");
    return juce::Result::ok();
}

juce::Result CoroaAmpProcessor::loadPreset (const juce::File& file)
{
    juce::MemoryBlock data;
    if (! file.loadFileAsData (data) || getXmlFromBinary (data.getData(), (int) data.getSize()) == nullptr)
        return juce::Result::fail ("Preset invalido: " + file.getFileName());
    setStateInformation (data.getData(), (int) data.getSize());
    apvts.state.setProperty ("presetName", file.getFileNameWithoutExtension(), nullptr);
    return juce::Result::ok();
}

// Media dos ultimos toques; cada toque vale uma seminima.
void CoroaAmpProcessor::tap()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    tapped = true;
    const double gap = now - lastTap;
    lastTap = now;
    if (gap > 2000.0) { taps.clear(); return; }
    taps.add (gap);
    if (taps.size() > 3) taps.remove (0);
    double sum = 0.0;
    for (auto t : taps) sum += t;
    if (auto* p = apvts.getParameter ("delayTime"))
        p->setValueNotifyingHost (p->convertTo0to1 ((float) juce::jlimit (60.0, 1200.0, sum / taps.size())));
}

// Afinador: metodo YIN sobre o sinal limpo de entrada (roda na thread da interface).
float CoroaAmpProcessor::detectPitch() const
{
    const int step = currentSampleRate > 60000.0 ? 2 : 1;
    const double rate = currentSampleRate / step;
    constexpr int window = 2048;
    const int maxLag = juce::jmin (900, (int) (rate / 60.0)), minLag = (int) (rate / 1000.0);
    std::vector<float> x ((size_t) (window + maxLag));
    int read = tunerWrite.load() - (int) x.size() * step;
    double energy = 0.0;
    for (auto& v : x)
    {
        v = tunerRing[(size_t) (read & (tunerSize - 1))].load (std::memory_order_relaxed);
        read += step;
        energy += v * v;
    }
    if (std::sqrt (energy / (double) x.size()) < 0.004)
        return 0.0f;

    std::vector<double> d ((size_t) maxLag + 1, 1.0);
    double running = 0.0;
    for (int lag = 1; lag <= maxLag; ++lag)
    {
        double sum = 0.0;
        for (int i = 0; i < window; ++i)
        {
            const double diff = x[(size_t) i] - x[(size_t) (i + lag)];
            sum += diff * diff;
        }
        running += sum;
        d[(size_t) lag] = running > 0.0 ? sum * lag / running : 1.0;
    }
    for (int lag = juce::jmax (2, minLag); lag < maxLag; ++lag)
        if (d[(size_t) lag] < 0.15)
        {
            while (lag + 1 < maxLag && d[(size_t) lag + 1] < d[(size_t) lag])
                ++lag;
            const double a = d[(size_t) lag - 1], b = d[(size_t) lag], c = d[(size_t) lag + 1];
            const double bend = a - 2.0 * b + c;
            const double shift = std::abs (bend) > 1.0e-12 ? 0.5 * (a - c) / bend : 0.0;
            return (float) (rate / (lag + shift));
        }
    return 0.0f;
}

juce::StringArray CoroaAmpProcessor::embeddedIRs()
{
    juce::StringArray names;
    for (const auto& e : embeddedFiles (".wav"))
        names.add (e.name);
    names.sort (true);
    return names;
}

juce::String CoroaAmpProcessor::embeddedCapture()
{
    const auto files = embeddedFiles (".nam");
    return files.isEmpty() ? juce::String() : files.getReference (0).name;
}

juce::Result CoroaAmpProcessor::loadDefaultCapture()
{
    const auto files = embeddedFiles (".nam");
    if (files.isEmpty())
    {
        // app sem captura embutida (Android): usa a primeira importada
        auto imported = capturesFolder().findChildFiles (juce::File::findFiles, false, "*.nam");
        imported.sort();
        if (! imported.isEmpty() && nam.load (imported.getFirst()).wasOk())
            return juce::Result::ok();
        nam.clear();
        return juce::Result::fail ("Sem captura embutida.");
    }
    return nam.loadFromMemory (files.getReference (0).data, files.getReference (0).size);
}

void CoroaAmpProcessor::setCabEnabled (bool on)
{
    if (auto* p = apvts.getParameter ("cabOn"))
        p->setValueNotifyingHost (on ? 1.0f : 0.0f);
}

juce::Result CoroaAmpProcessor::useEmbeddedIR (const juce::String& name)
{
    for (const auto& e : embeddedFiles (".wav"))
        if (e.name == name)
        {
            cab.loadImpulseResponse (e.data, (size_t) e.size, juce::dsp::Convolution::Stereo::no,
                                     juce::dsp::Convolution::Trim::yes, 0,
                                     juce::dsp::Convolution::Normalise::yes);
            userIR = true;
            apvts.state.setProperty ("irPath", "embutido:" + name, nullptr);
            return juce::Result::ok();
        }
    const auto imported = irFolder().getChildFile (name); // preset feito em outro aparelho
    if (imported.existsAsFile())
        return loadCabIR (imported);
    return juce::Result::fail ("IR embutido nao encontrado: " + name);
}

juce::AudioProcessorValueTreeState::ParameterLayout CoroaAmpProcessor::createLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "inputGain", 1 }, "Input",
        juce::NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "drive", 1 }, "Drive",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "bass", 1 }, "Bass",
        juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "mid", 1 }, "Mid",
        juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "treble", 1 }, "Treble",
        juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "delayMix", 1 }, "Delay",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "reverbMix", 1 }, "Reverb",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "outputGain", 1 }, "Output",
        juce::NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "presence", 1 }, "Presence",
        juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "driveOn", 1 }, "Drive On", true));
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "delayOn", 1 }, "Delay On", true));
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "reverbOn", 1 }, "Reverb On", true));
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "cabOn", 1 }, "Cab On", true));
    // Veio da main (bloco CAB): mistura seco/molhado da caixa.
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "cabMix", 1 }, "Cab Mix",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "gate", 1 }, "Gate",
        juce::NormalisableRange<float> (-90.0f, -30.0f, 0.5f), -65.0f));
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "gateOn", 1 }, "Gate On", true));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "delayTime", 1 }, "Delay Time",
        juce::NormalisableRange<float> (60.0f, 1200.0f, 1.0f), 375.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "delayFeedback", 1 }, "Delay Feedback",
        juce::NormalisableRange<float> (0.0f, 90.0f, 1.0f), 38.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "delayTone", 1 }, "Delay Tone",
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 60.0f));
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "delaySync", 1 }, "Delay Sync", false));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "delayDiv", 1 }, "Delay Division",
        juce::StringArray { "1/8", "1/8.", "1/4", "1/4.", "1/2" }, 1));
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "delayPing", 1 }, "Ping Pong", false));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "delayType", 1 }, "Delay Type",
        juce::StringArray { "Digital", "Analogico", "Multi Head", "Reverse" }, 0));
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "delayMod", 1 }, "Delay Mod", false));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "delayModDepth", 1 },
        "Delay Mod Depth", juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f));
    // multi head: uma figura para cada lado
    const juce::StringArray figures { "1/16", "1/8T", "1/8", "1/8.", "1/4", "1/4.", "1/2" };
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "delayDivL", 1 }, "Delay Left", figures, 3));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "delayDivR", 1 }, "Delay Right", figures, 4));
    params.push_back (std::make_unique<juce::AudioParameterChoice> ( // terceira cabeca (centro)
        juce::ParameterID { "delayDivC", 1 }, "Delay Center", figures, 2));
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "delayTriple", 1 }, "Delay 3 Heads", false));
    auto knob = [&params] (const char* id, const char* name, float low, float high, float initial)
    {
        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { id, 1 }, name, juce::NormalisableRange<float> (low, high, 0.1f), initial));
    };
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "ampOn", 1 }, "Amp On", true));
    knob ("ampGain", "Amp Gain", -12.0f, 12.0f, 0.0f);
    knob ("driveTone", "Drive Tone", 0.0f, 100.0f, 56.0f);
    knob ("driveLevel", "Drive Level", -12.0f, 12.0f, 0.0f);
    params.push_back (std::make_unique<juce::AudioParameterChoice> ( // o 0 e o drive de sempre
        juce::ParameterID { "driveType", 1 }, "Drive Type",
        juce::StringArray { "Overdrive", "Boost", "Distortion", "Fuzz" }, 0));
    knob ("reverbSize", "Reverb Size", 0.0f, 100.0f, 50.0f);
    knob ("reverbTone", "Reverb Tone", 0.0f, 100.0f, 55.0f);
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "reverbType", 1 }, "Reverb Type", juce::StringArray { "Room", "Cloud", "Hall", "Plate" }, 0));
    knob ("reverbShimmer", "Reverb Shimmer", 0.0f, 100.0f, 30.0f);
    knob ("reverbPreDelay", "Reverb Pre-Delay", 0.0f, 200.0f, 0.0f);
    knob ("reverbDuck", "Reverb Frente", 0.0f, 100.0f, 0.0f);
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "reverbSwell", 1 }, "Swell", false));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "swellTime", 1 }, "Swell Time",
        juce::NormalisableRange<float> (100.0f, 3000.0f, 10.0f, 0.6f), 700.0f));
    // compressor entra desligado para nao mudar o som de quem ja usa
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "compOn", 1 }, "Comp On", false));
    knob ("compSustain", "Comp Sustain", 0.0f, 100.0f, 45.0f);
    knob ("compAttack", "Comp Attack", 1.0f, 50.0f, 12.0f);
    knob ("compLevel", "Comp Level", -12.0f, 12.0f, 0.0f);
    knob ("compBlend", "Comp Blend", 0.0f, 100.0f, 100.0f);
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "modOn", 1 }, "Mod On", false));
    // cada efeito do MOD tem os proprios controles e pode ser somado aos outros
    for (int t = 0; t < 4; ++t)
    {
        const juce::String id (modPrefixes[t]), name (modNames[t]);
        params.push_back (std::make_unique<juce::AudioParameterBool> (
            juce::ParameterID { id + "On", 1 }, name, t == 0));
        auto percent = [&] (const char* control, float initial)
        {
            params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id + control, 1 },
                name + " " + control, juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), initial));
        };
        percent ("Rate", modStart[t][0]);
        percent ("Depth", modStart[t][1]);
        percent ("Mix", modStart[t][2]);
        params.push_back (std::make_unique<juce::AudioParameterBool> (
            juce::ParameterID { id + "Sync", 1 }, name + " Sync", false));
        params.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id + "Div", 1 },
            name + " Division", juce::StringArray { "1/1", "1/2", "1/4", "1/8", "1/8T", "1/16" }, (int) modStart[t][3]));
    }
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "ampModel", 1 }, "Amp Model", juce::StringArray { "Captura", "Top Boost", "Clean Boutique", "Brit Chime" }, 0));
    knob ("cut", "Cut", 0.0f, 100.0f, 30.0f);
    return { params.begin(), params.end() };
}

void CoroaAmpProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    using Coefs = juce::dsp::IIR::Coefficients<float>;
    loadMeter.reset (sampleRate, samplesPerBlock);
    currentSampleRate = sampleRate;
    maxBlockSize = juce::jmax (16, samplesPerBlock);
    work.setSize (2, maxBlockSize);
    cabDry.setSize (1, maxBlockSize);
    swellGain.setSize (1, maxBlockSize);
    swell.prepare (sampleRate);
    compressor.prepare (sampleRate);
    for (auto& m : modulation)
        m.prepare (sampleRate);

    const juce::dsp::ProcessSpec monoSpec { sampleRate, (juce::uint32) maxBlockSize, 1 };
    const juce::dsp::ProcessSpec stereoSpec { sampleRate, (juce::uint32) maxBlockSize, 2 };

    oversampling.initProcessing ((size_t) maxBlockSize);
    oversampling.reset();
    oversamplingLite.initProcessing ((size_t) maxBlockSize);
    oversamplingLite.reset();
    setLatencySamples (juce::roundToInt (oversampling.getLatencyInSamples()));

    // Todos os filtros recebem coeficientes antes do reset (define a ordem do estado)
    drivePre.coefficients  = Coefs::makeFirstOrderHighPass (sampleRate * 4.0, 140.0f);
    drivePost.coefficients = Coefs::makeFirstOrderHighPass (sampleRate * 4.0, 25.0f); // tira o DC do fuzz
    driveTone.coefficients = Coefs::makeLowPass (sampleRate * 4.0, 5500.0f);
    ampTight.coefficients  = Coefs::makeHighPass (sampleRate, 80.0f);
    ampTone.coefficients   = Coefs::makeLowPass (sampleRate, 7000.0f);
    dcBlock.coefficients   = Coefs::makeHighPass (sampleRate, 20.0f);
    cabHP.coefficients     = Coefs::makeHighPass (sampleRate, 85.0f);
    cabBody.coefficients   = Coefs::makePeakFilter (sampleRate, 450.0f, 0.8f, 0.7f);
    cabBite.coefficients   = Coefs::makePeakFilter (sampleRate, 2400.0f, 1.0f, 1.5f);
    cabLP1.coefficients    = Coefs::makeLowPass (sampleRate, 4800.0f, 0.54f);
    cabLP2.coefficients    = Coefs::makeLowPass (sampleRate, 4800.0f, 1.31f);
    bassF.coefficients     = Coefs::makeLowShelf (sampleRate, 120.0f, 0.707f, 1.0f);
    midF.coefficients      = Coefs::makePeakFilter (sampleRate, 750.0f, 0.7f, 1.0f);
    trebleF.coefficients   = Coefs::makeHighShelf (sampleRate, 2500.0f, 0.707f, 1.0f);
    presenceF.coefficients = Coefs::makeHighShelf (sampleRate, 4500.0f, 0.707f, 1.0f);
    updateTone();

    for (auto* f : { &drivePre, &drivePost, &driveTone, &ampTight, &ampTone, &dcBlock, &cabHP, &cabBody,
                     &cabBite, &cabLP1, &cabLP2, &bassF, &midF, &trebleF, &presenceF })
        f->reset();

    nam.prepare (sampleRate, maxBlockSize);
    topBoost.prepare (sampleRate, maxBlockSize, 1);
    cleanBoutique.prepare (sampleRate);
    britChime.prepare (sampleRate, maxBlockSize);
    cab.prepare (monoSpec);

    for (int i = 0; i < numTails; ++i)
    {
        delays[(size_t) i].prepare (sampleRate, maxBlockSize);
        reverbs[(size_t) i].prepare (sampleRate, maxBlockSize);
    }
    timeInput.setSize (2, maxBlockSize);
    duckEnvelope.assign ((size_t) maxBlockSize, 0.0f);
    duckLevel = 0.0f;
    seenSerial = switchSerial.load();
    dip = 1.0f;
    limiter.prepare (stereoSpec);
    limiter.setThreshold (-1.0f);
    limiter.setRelease (80.0f);

    for (auto* v : { &inGain, &outGain, &driveAmount, &levelGain })
        v->reset (sampleRate, 0.03);
    ampGainS.reset (sampleRate, 0.03);
    ampGainS.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (param ("ampGain")));
    inGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (param ("inputGain")));
    outGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (param ("outputGain")));
    driveAmount.setCurrentAndTargetValue (param ("drive") / 100.0f);
    levelGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (
        param ("driveOn") > 0.5f ? param ("driveLevel") : 0.0f));
    updateDelayTime();
    gateEnv = 0.0f;
    gateGain = 1.0f;
}

// Sem SYNC: o tempo e o do knob/tap. Com SYNC: divisao do andamento da DAW
// (no app sozinho, do andamento marcado no tap tempo).
void CoroaAmpProcessor::updateDelayTime()
{
    const double tapMs = param ("delayTime");
    double bpm = 60000.0 / tapMs;
    double ms = tapMs;
    if (auto* head = getPlayHead()) // dentro da DAW vale o andamento dela
        if (auto position = head->getPosition())
            if (auto host = position->getBpm())
                bpm = juce::jlimit (30.0, 300.0, *host);
    currentBpm = bpm;
    const bool multiHead = juce::roundToInt (param ("delayType")) == 2;
    if (multiHead) // aqui o tempo e a batida; cada lado aplica a sua figura
        ms = param ("delaySync") > 0.5f ? 60000.0 / bpm : tapMs;
    else if (param ("delaySync") > 0.5f)
    {
        constexpr double beats[] = { 0.5, 0.75, 1.0, 1.5, 2.0 };
        ms = juce::jmin (2400.0, 60000.0 / bpm * beats[juce::jlimit (0, 4, (int) param ("delayDiv"))]);
    }
    currentDelayMs = ms;
}

// ArrayCoefficients atualiza os filtros sem alocar memoria na thread de audio.
void CoroaAmpProcessor::updateTone()
{
    using A = juce::dsp::IIR::ArrayCoefficients<float>;
    const auto sr = currentSampleRate;
    auto db = [this] (const char* id) { return juce::Decibels::decibelsToGain (param (id)); };
    *bassF.coefficients     = A::makeLowShelf (sr, 120.0f, 0.707f, db ("bass"));
    *midF.coefficients      = A::makePeakFilter (sr, 750.0f, 0.7f, db ("mid"));
    *trebleF.coefficients   = A::makeHighShelf (sr, 2500.0f, 0.707f, db ("treble"));
    *presenceF.coefficients = A::makeHighShelf (sr, 4500.0f, 0.707f, db ("presence"));
}

bool CoroaAmpProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& in  = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();
    return (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo())
        && (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo());
}

void CoroaAmpProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    const juce::AudioProcessLoadMeasurer::ScopedTimer timer (loadMeter, buffer.getNumSamples());
    if (cleanTest.load()) // nada de amp nem efeitos: se estalar aqui, o problema e o audio do aparelho
    {
        const int total = buffer.getNumSamples();
        if (buffer.getNumChannels() > 1) // a guitarra pode estar em qualquer um dos dois canais
        {
            buffer.addFrom (0, 0, buffer, 1, 0, total);
            buffer.copyFrom (1, 0, buffer, 0, 0, total);
        }
        buffer.applyGain (outputEnabled.load() ? juce::Decibels::decibelsToGain (volumeDb.load() + volumeTrimDb) : 0.0f);
        return;
    }
    juce::ScopedNoDenormals noDenormals;
    readMidi (midi);
    const int total = buffer.getNumSamples();
    if (total == 0 || buffer.getNumChannels() == 0)
        return;

    // Guitarra e mono: usa o canal que tem sinal (ex.: entrada 2 da Scarlett Solo).
    const int inputs = juce::jmin (2, getTotalNumInputChannels(), buffer.getNumChannels());
    if (inputs > 1)
    {
        const float p0 = buffer.getMagnitude (0, 0, total);
        const float p1 = buffer.getMagnitude (1, 0, total);
        if (p1 > 0.003f && p1 > p0 * 4.0f)      activeInput = 1;
        else if (p0 > 0.003f && p0 > p1 * 4.0f) activeInput = 0;
    }
    else
        activeInput = 0;

    inputLevel.store (buffer.getMagnitude (activeInput, 0, total));
    {
        const auto* in = buffer.getReadPointer (activeInput);
        int w = tunerWrite.load (std::memory_order_relaxed);
        for (int i = 0; i < total; ++i)
            tunerRing[(size_t) (w++ & (tunerSize - 1))].store (in[i], std::memory_order_relaxed);
        tunerWrite.store (w & (tunerSize - 1));
    }
    updateTone();
    updateDelayTime();

    // Alguns hosts mandam blocos maiores que o prometido: processa em fatias.
    for (int start = 0; start < total; start += maxBlockSize)
        processChunk (buffer, start, juce::jmin (maxBlockSize, total - start));

    // mute (e afinador): rampa curta para nao estalar
    const float target = muted.load() || tuning.load() || ! outputEnabled.load() ? 0.0f : 1.0f;
    const float end = muteGain + juce::jlimit (-0.25f, 0.25f, target - muteGain);
    buffer.applyGainRamp (0, total, muteGain, end);
    muteGain = end;

    const float volume = juce::Decibels::decibelsToGain (volumeDb.load() + volumeTrimDb);
    buffer.applyGainRamp (0, total, volumeGain, volume);
    volumeGain = volume;
    if (volumeDb.load() > 0.0f) // acima do padrao: arredonda os picos em vez de estourar
        for (int c = 0; c < buffer.getNumChannels(); ++c)
        {
            auto* x = buffer.getWritePointer (c);
            for (int i = 0; i < total; ++i)
                if (const float level = std::abs (x[i]); level > 0.9f)
                    x[i] = std::copysign (0.9f + 0.1f * std::tanh ((level - 0.9f) / 0.1f), x[i]);
        }

    float peak = buffer.getMagnitude (0, 0, total);
    if (buffer.getNumChannels() > 1)
        peak = juce::jmax (peak, buffer.getMagnitude (1, 0, total));
    outputLevel.store (peak);
}

CoroaAmpProcessor::Order CoroaAmpProcessor::getOrder() const
{
    const auto packed = packedOrder.load();
    Order order {};
    for (int i = 0; i < numBlocks; ++i)
        order[(size_t) i] = (int) ((packed >> (4 * i)) & 15u);
    return order;
}

void CoroaAmpProcessor::setOrder (const Order& order)
{
    uint32_t packed = 0;
    juce::StringArray names;
    for (int i = 0; i < numBlocks; ++i)
    {
        packed |= (uint32_t) order[(size_t) i] << (4 * i);
        names.add (blockNames[order[(size_t) i]]);
    }
    packedOrder = packed;
    apvts.state.setProperty ("chainOrder", names.joinIntoString (","), nullptr);
}

// Le a ordem salva; se faltar ou estiver errada, usa a ordem padrao.
void CoroaAmpProcessor::loadOrder()
{
    const auto names = juce::StringArray::fromTokens (apvts.state.getProperty ("chainOrder").toString(), ",", "");
    Order order { compBlock, driveBlock, ampBlock, modBlock, delayBlock, reverbBlock };
    uint32_t seen = 0, packed = 0;
    if (names.size() == numBlocks)
        for (int i = 0; i < numBlocks; ++i)
            for (int b = 0; b < numBlocks; ++b)
                if (names[i] == blockNames[b] && (seen & (1u << b)) == 0)
                {
                    seen |= 1u << b;
                    packed |= (uint32_t) b << (4 * i);
                }
    if (seen != (1u << numBlocks) - 1)
    {
        packed = 0;
        for (int i = 0; i < numBlocks; ++i)
            packed |= (uint32_t) order[(size_t) i] << (4 * i);
    }
    packedOrder = packed;
}

void CoroaAmpProcessor::makeMono (int num)
{
    if (! stereo)
        return;
    auto* l = work.getWritePointer (0);
    const auto* r = work.getReadPointer (1);
    for (int i = 0; i < num; ++i)
        l[i] = 0.5f * (l[i] + r[i]);
    stereo = false;
}

void CoroaAmpProcessor::makeStereo (int num)
{
    if (! stereo)
        work.copyFrom (1, 0, work, 0, 0, num);
    stereo = true;
}

// Drive com oversampling 4x, ou 2x no modo economico (pedal mono).
void CoroaAmpProcessor::processDrive (int num)
{
    makeMono (num);
    auto* x = work.getWritePointer (0);
    const bool driveOn = param ("driveOn") > 0.5f;
    driveAmount.setTargetValue (driveOn ? param ("drive") / 100.0f : 0.0f);
    const bool lite = economy.load();
    const int factor = lite ? 2 : 4;
    auto& sampler = lite ? oversamplingLite : oversampling;
    if (! driveOn && driveAmount.getCurrentValue() == 0.0f && ! driveAmount.isSmoothing())
    {
        levelGain.setTargetValue (juce::Decibels::decibelsToGain (driveOn ? param ("driveLevel") : 0.0f));
        for (int i = 0; i < num; ++i)
            x[i] *= levelGain.getNextValue();
        return; // drive desligado: nem passa pelo oversampling
    }
    *driveTone.coefficients = juce::dsp::IIR::ArrayCoefficients<float>::makeLowPass (
        currentSampleRate * factor, (float) (1500.0 * std::pow (10.0, param ("driveTone") / 100.0)));
    const int type = juce::roundToInt (param ("driveType"));
    enum { overdrive, boost, distortion, fuzz };
    constexpr float lowCutHz[] = { 140.0f, 90.0f, 220.0f, 45.0f };
    *drivePre.coefficients = juce::dsp::IIR::ArrayCoefficients<float>::makeFirstOrderHighPass (
        currentSampleRate * factor, lowCutHz[type]);
    *drivePost.coefficients = juce::dsp::IIR::ArrayCoefficients<float>::makeFirstOrderHighPass (
        currentSampleRate * factor, 25.0f);
    float* channels[] = { x };
    juce::dsp::AudioBlock<float> block (channels, 1, (size_t) num);
    auto up = sampler.processSamplesUp (block);
    auto* u = up.getChannelPointer (0);
    float amount = driveAmount.getCurrentValue();
    for (size_t i = 0; i < up.getNumSamples(); ++i)
    {
        if (i % (size_t) factor == 0)
            amount = driveAmount.getNextValue();
        const float clean = u[i];
        const float tight = drivePre.processSample (clean);
        float shaped;
        if (type == boost) // so ganho, ate +20 dB, arredondando os picos
            shaped = 1.4f * std::tanh (tight * (1.0f + amount * 9.0f) / 1.4f);
        else if (type == distortion) // dois estagios, corte mais duro e apertado
        {
            const float first = std::tanh (tight * (1.0f + amount * 120.0f));
            shaped = 0.42f * juce::jlimit (-0.8f, 0.8f, 1.6f * first) / (1.0f + 0.25f * amount);
        }
        else if (type == fuzz) // muito ganho e bem assimetrico
        {
            auto curve = [] (float z) { return z > 0.0f ? 1.0f - std::exp (-z) : -0.55f * (1.0f - std::exp (z / 0.55f)); };
            shaped = 0.42f * (curve (tight * (1.0f + amount * 260.0f) + 0.25f) - curve (0.25f));
        }
        else // overdrive: leve assimetria = harmonicos pares; volume compensado
        {
            const float pre = 1.0f + amount * 40.0f;
            shaped = (std::tanh (tight * pre + 0.15f) - std::tanh (0.15f)) / std::sqrt (1.0f + amount * 6.0f);
        }
        shaped = driveTone.processSample (drivePost.processSample (shaped));
        const float blend = juce::jmin (1.0f, amount * 6.0f); // drive 0 = limpo
        u[i] = clean + (shaped - clean) * blend;
    }
    sampler.processSamplesDown (block);

    levelGain.setTargetValue (juce::Decibels::decibelsToGain (driveOn ? param ("driveLevel") : 0.0f));
    for (int i = 0; i < num; ++i)
        x[i] *= levelGain.getNextValue();
}

// Amp + caixa + EQ (um bloco so, mono).
void CoroaAmpProcessor::processAmp (int num)
{
    makeMono (num);
    auto* x = work.getWritePointer (0);
    float* channels[] = { x };
    juce::dsp::AudioBlock<float> block (channels, 1, (size_t) num);
    const int ampModel = juce::roundToInt (param ("ampModel"));
    const bool useTopBoost = param ("ampOn") > 0.5f && ampModel == 1;
    ampGainS.setTargetValue (juce::Decibels::decibelsToGain (useTopBoost ? 0.0f : param ("ampGain")));
    for (int i = 0; i < num; ++i)
        x[i] *= ampGainS.getNextValue();

    // ---------- amp: Top Boost, captura NAM ou pre-amp embutido ----------
    if (useTopBoost) // GAIN (-12..12) vira 0..1; o tone stack fica dentro do amp
        topBoost.process (block, { 0.0f, (param ("ampGain") + 12.0f) / 24.0f, param ("bass"), param ("mid"),
                                   param ("treble"), param ("cut") / 100.0f, param ("presence") });
    else if (param ("ampOn") > 0.5f && ampModel == 2) // linear: os knobs de EQ somam depois
        cleanBoutique.process (x, num);
    else if (param ("ampOn") > 0.5f && ampModel == 3) // GAIN muda o nivel de entrada (saturacao)
        britChime.process (x, num);
    else if (param ("ampOn") > 0.5f && ! nam.process (x, num))
        for (int i = 0; i < num; ++i)
        {
            const float s = ampTight.processSample (x[i]);
            x[i] = ampTone.processSample (std::tanh (s * 1.6f) * 0.7f);
        }
    for (int i = 0; i < num; ++i)
        x[i] = dcBlock.processSample (x[i]);

    // ---------- caixa: IR do usuario ou caixa embutida ----------
    // Merge main+nam-e-ir: uma unica convolucao (a da nam-e-ir, com IR
    // embutido/carregado); da main veio o CAB MIX seco/molhado. O IR
    // sintetico da main nao entra: a caixa embutida daqui ja faz esse papel.
    if (param ("cabOn") > 0.5f)
    {
        const float mix = param ("cabMix") / 100.0f;
        auto* dry = cabDry.getWritePointer (0);
        if (mix < 0.999f)
            juce::FloatVectorOperations::copy (dry, x, num);
        if (userIR.load())
        {
            juce::dsp::ProcessContextReplacing<float> ctx (block);
            cab.process (ctx);
            // A normalizacao do JUCE deixa o IR bem baixo; compensa o volume.
            juce::FloatVectorOperations::multiply (x, 5.0f, num);
        }
        else
            for (int i = 0; i < num; ++i)
                x[i] = cabLP2.processSample (cabLP1.processSample (cabBite.processSample (
                           cabBody.processSample (cabHP.processSample (x[i])))));
        if (mix < 0.999f)
            for (int i = 0; i < num; ++i)
                x[i] = dry[i] * (1.0f - mix) + x[i] * mix;
    }

    // ---------- EQ (no Top Boost ja foi aplicado no amp) ----------
    for (int i = 0; ! useTopBoost && i < num; ++i)
        x[i] = presenceF.processSample (trebleF.processSample (midF.processSample (bassF.processSample (x[i]))));
}

// Delay estereo; as repeticoes vao escurecendo.
// Ao trocar de cena ou preset, passa para o motor seguinte: o anterior para de
// receber som e termina a cauda com os ajustes que tinha.
void CoroaAmpProcessor::rotateTails()
{
    const auto serial = switchSerial.load();
    if (switching.load() > 0 || serial == seenSerial)
        return;
    seenSerial = serial;
    activeTail = (activeTail + 1) % numTails;
    delays[(size_t) activeTail].clear();
    reverbs[(size_t) activeTail].clear();
}

void CoroaAmpProcessor::processDelay (int num, bool stereoOut)
{
    const bool stereoIn = stereo;
    makeStereo (num);
    auto& active = delays[(size_t) activeTail];
    if (switching.load() == 0) // no meio de uma troca os ajustes ainda estao mudando
    {
        constexpr double figures[] = { 0.25, 1.0 / 3.0, 0.5, 0.75, 1.0, 1.5, 2.0 };
        const int type = juce::roundToInt (param ("delayType"));
        auto samplesFor = [this, type, &figures] (const char* side)
        {
            double ms = currentDelayMs.load();
            if (type == DelayEngine::multiHead)
                ms = juce::jmin (2400.0, ms * figures[juce::jlimit (0, 6, juce::roundToInt (param (side)))]);
            return (float) (ms * 0.001 * currentSampleRate);
        };
        auto& d = active.settings;
        d.type = type;
        d.mod = param ("delayMod") > 0.5f;
        d.depth = param ("delayModDepth") / 100.0f;
        d.ping = param ("delayPing") > 0.5f && stereoOut;
        d.tone = param ("delayTone") / 100.0f;
        d.feedback = param ("delayFeedback") / 100.0f;
        d.level = param ("delayOn") > 0.5f ? param ("delayMix") / 100.0f * 0.8f : 0.0f;
        d.timeL = samplesFor ("delayDivL");
        d.timeR = samplesFor ("delayDivR");
        d.timeC = samplesFor ("delayDivC");
        d.triple = param ("delayTriple") > 0.5f;
    }
    timeInput.setSize (2, maxBlockSize, false, false, true);
    for (int c = 0; c < 2; ++c)
        timeInput.copyFrom (c, 0, work, c, 0, num);
    for (int i = 0; i < numTails; ++i)
        delays[(size_t) i].process (timeInput.getReadPointer (0), timeInput.getReadPointer (1),
                                    work.getWritePointer (0), work.getWritePointer (1), num, i == activeTail, stereoIn);
}

void CoroaAmpProcessor::processReverb (int num)
{
    makeStereo (num);
    if (switching.load() == 0)
    {
        auto& r = reverbs[(size_t) activeTail].settings;
        r.on = param ("reverbOn") > 0.5f;
        r.type = juce::roundToInt (param ("reverbType"));
        r.preDelayMs = param ("reverbPreDelay");
        r.duck = param ("reverbDuck") / 100.0f;
        r.mix = param ("reverbMix") / 100.0f;
        r.size = param ("reverbSize") / 100.0f;
        r.tone = param ("reverbTone") / 100.0f;
        r.shimmer = param ("reverbShimmer") / 100.0f;
    }
    for (int c = 0; c < 2; ++c)
        timeInput.copyFrom (c, 0, work, c, 0, num);
    for (int i = 0; i < numTails; ++i)
        reverbs[(size_t) i].process (timeInput.getReadPointer (0), timeInput.getReadPointer (1),
                                     work.getWritePointer (0), work.getWritePointer (1), num, i == activeTail,
                                     duckEnvelope.data());
}

// Abaixa o som antes do delay/reverb enquanto a captura ou o IR sao trocados,
// para nao estalar; as caudas continuam.
void CoroaAmpProcessor::applyDip (int num)
{
    const float target = loadingFiles.load() ? 0.0f : 1.0f;
    const float down = (float) (1.0 - std::exp (-1.0 / (0.004 * currentSampleRate)));
    const float up   = (float) (1.0 - std::exp (-1.0 / (0.030 * currentSampleRate)));
    for (int i = 0; i < num; ++i)
    {
        dip += (target - dip) * (target < dip ? down : up);
        for (int c = 0; c < (stereo ? 2 : 1); ++c)
            work.getWritePointer (c)[i] *= dip;
    }
}

void CoroaAmpProcessor::processChunk (juce::AudioBuffer<float>& buffer, int start, int num)
{
    stereo = false;
    rotateTails();
    auto* x = work.getWritePointer (0);
    juce::FloatVectorOperations::copy (x, buffer.getReadPointer (activeInput, start), num);

    inGain.setTargetValue (juce::Decibels::decibelsToGain (param ("inputGain")));

    // ---------- noise gate (detecta a guitarra limpa) ----------
    const bool gateOn = param ("gateOn") > 0.5f;
    const float threshold = juce::Decibels::decibelsToGain (param ("gate"));
    const float envFall = (float) std::exp (-1.0 / (0.050 * currentSampleRate));
    const float open    = (float) (1.0 - std::exp (-1.0 / (0.001 * currentSampleRate)));
    const float close   = (float) (1.0 - std::exp (-1.0 / (0.120 * currentSampleRate)));
    for (int i = 0; i < num; ++i)
    {
        gateEnv = juce::jmax (std::abs (x[i]), gateEnv * envFall);
        const float target = ! gateOn || gateEnv > threshold ? 1.0f : 0.0f;
        gateGain += (target - gateGain) * (target > gateGain ? open : close);
        x[i] *= gateGain * inGain.getNextValue();
    }

    // envelope da guitarra limpa (FRENTE do reverb): sobe rapido, solta devagar
    {
        const float up   = (float) (1.0 - std::exp (-1.0 / (0.005 * currentSampleRate)));
        const float down = (float) (1.0 - std::exp (-1.0 / (0.300 * currentSampleRate)));
        const auto* guitar = work.getReadPointer (0);
        for (int i = 0; i < num; ++i)
        {
            const float level = std::abs (guitar[i]);
            duckLevel += (level - duckLevel) * (level > duckLevel ? up : down);
            duckEnvelope[(size_t) i] = duckLevel;
        }
    }

    // o swell escuta a guitarra limpa; o ganho entra antes do primeiro delay/reverb
    swell.process (x, swellGain.getWritePointer (0), num,
                   param ("reverbOn") > 0.5f && param ("reverbSwell") > 0.5f, param ("swellTime"));

    const int outs = juce::jmin (2, buffer.getNumChannels());
    bool swelled = false;
    for (int block : getOrder())
    {
        if (! swelled && (block == delayBlock || block == reverbBlock))
        {
            applyDip (num);
            for (int ch = 0; ch < (stereo ? 2 : 1); ++ch)
                juce::FloatVectorOperations::multiply (work.getWritePointer (ch), swellGain.getReadPointer (0), num);
            swelled = true;
        }
        switch (block)
        {
            case compBlock:
                compressor.process (work.getWritePointer (0), stereo ? work.getWritePointer (1) : nullptr, num,
                                    param ("compOn") > 0.5f, param ("compSustain") / 100.0f,
                                    param ("compAttack"), param ("compLevel"), param ("compBlend") / 100.0f);
                break;
            case driveBlock: processDrive (num); break;
            case ampBlock:   processAmp (num); break;
            case modBlock:
            {
                makeStereo (num);
                const bool pedal = param ("modOn") > 0.5f;
                const bool restart = tapped.exchange (false);
                constexpr double beats[] = { 4.0, 2.0, 1.0, 0.5, 1.0 / 3.0, 0.25 }; // um ciclo por figura
                for (int t : { 1, 0, 2, 3 }) // detune, chorus, rotary, tremolo
                {
                    const auto& ids = modIds[(size_t) t];
                    const bool sync = param (ids[4]) > 0.5f;
                    if (restart && sync)
                        modulation[(size_t) t].restartCycle();
                    const float syncHz = sync ? (float) (currentBpm.load() / 60.0
                                                   / beats[juce::jlimit (0, 5, juce::roundToInt (param (ids[5])))]) : 0.0f;
                    modulation[(size_t) t].process (work.getWritePointer (0), outs > 1 ? work.getWritePointer (1) : nullptr, num,
                                                    pedal && param (ids[0]) > 0.5f, t, param (ids[1]) / 100.0f,
                                                    param (ids[2]) / 100.0f, param (ids[3]) / 100.0f, syncHz);
                }
                break;
            }
            case delayBlock:  processDelay (num, outs > 1); break;
            case reverbBlock: processReverb (num); break;
            default: break;
        }
    }

    if (! swelled)
        applyDip (num);

    // ---------- saida e limiter ----------
    makeStereo (num);
    for (int ch = 0; ch < outs; ++ch)
        buffer.copyFrom (ch, start, work, ch, 0, num);
    for (int ch = 2; ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, start, num);

    auto out = juce::dsp::AudioBlock<float> (buffer).getSubsetChannelBlock (0, (size_t) outs)
                   .getSubBlock ((size_t) start, (size_t) num);
    juce::dsp::ProcessContextReplacing<float> ctx (out);
    outGain.setTargetValue (juce::Decibels::decibelsToGain (param ("outputGain")));
    for (int i = 0; i < num; ++i)
    {
        const float g = outGain.getNextValue();
        for (int ch = 0; ch < outs; ++ch)
            out.getChannelPointer ((size_t) ch)[i] *= g;
    }
    limiter.process (ctx);
}

juce::Result CoroaAmpProcessor::loadCapture (const juce::File& file)
{
    auto result = nam.load (file);
    if (result.wasOk())
    {
        apvts.state.setProperty ("namPath", file.getFullPathName(), nullptr);
        if (auto* p = apvts.getParameter ("ampModel"))
            p->setValueNotifyingHost (0.0f); // carregou captura: passa a ouvi-la
        setCabEnabled (! nam.includesCab());
    }
    return result;
}

juce::Result CoroaAmpProcessor::loadCabIR (const juce::File& file)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (std::unique_ptr<juce::InputStream> (file.createInputStream())));
    if (reader == nullptr || reader->lengthInSamples < 1)
        return juce::Result::fail ("Nao consegui abrir o IR (use um .wav ou .aif).");
    if ((double) reader->lengthInSamples / reader->sampleRate > 2.0)
        return juce::Result::fail ("IR muito longo para ser de caixa (maximo 2 s).");

    cab.loadImpulseResponse (file, juce::dsp::Convolution::Stereo::no,
                             juce::dsp::Convolution::Trim::yes, 0,
                             juce::dsp::Convolution::Normalise::yes);
    userIR = true;
    apvts.state.setProperty ("irPath", file.getFullPathName(), nullptr);
    return juce::Result::ok();
}

void CoroaAmpProcessor::clearCapture()
{
    apvts.state.removeProperty ("namPath", nullptr);
    setCabEnabled (loadDefaultCapture().failed() || ! nam.includesCab());
}

void CoroaAmpProcessor::clearCabIR()
{
    userIR = false;
    apvts.state.removeProperty ("irPath", nullptr);
}

namespace
{
// Um preset vindo de outro aparelho guarda o caminho de la: procura pelo nome aqui.
juce::File fileFromState (const juce::String& path, const juce::File& folder)
{
    if (path.isEmpty() || path.startsWith ("embutido:"))
        return {};
    if (juce::File::isAbsolutePath (path) && juce::File (path).existsAsFile())
        return juce::File (path);
    const auto name = path.replaceCharacter ('\\', '/').fromLastOccurrenceOf ("/", false, false);
    // a importacao no Android tira caracteres como # do nome
    for (const auto& candidate : { name, juce::File::createLegalFileName (name) })
        if (folder.getChildFile (candidate).existsAsFile())
            return folder.getChildFile (candidate);
    return juce::File::isAbsolutePath (path) ? juce::File (path) : juce::File();
}
}

juce::File CoroaAmpProcessor::capturesFolder()
{
    return presetFolder().getSiblingFile ("Capturas");
}

juce::File CoroaAmpProcessor::getCaptureFile() const
{
    return fileFromState (apvts.state.getProperty ("namPath").toString(), capturesFolder());
}

juce::File CoroaAmpProcessor::getCabIRFile() const
{
    return fileFromState (apvts.state.getProperty ("irPath").toString(), irFolder());
}

juce::AudioProcessorEditor* CoroaAmpProcessor::createEditor()
{
    return new CoroaAmpEditor (*this);
}

void CoroaAmpProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void CoroaAmpProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            const Switching change (*this);
            const auto oldCapture = getCaptureFile();
            const auto oldChoice = getCabChoice();
            const bool hadIR = userIR.load();
            apvts.replaceState (juce::ValueTree::fromXml (*xml));

            // Reabre os arquivos do projeto so se mudaram (recarregar estala).
            // Se sumiram, o caminho fica salvo e o som usa o amp/caixa embutidos.
            const auto capture = getCaptureFile();
            const auto ir = getCabIRFile();
            const auto choice = getCabChoice();
            const bool newCapture = capture != oldCapture || ! nam.isLoaded();
            const bool newIR = choice != oldChoice || (choice.isNotEmpty() && ! hadIR);
            loadingFiles = (newCapture && capture != oldCapture) || (newIR && choice.isNotEmpty());
            if (newCapture && (capture == juce::File() || nam.load (capture).failed()))
                loadDefaultCapture();
            if (newIR)
            {
                if (choice.startsWith ("embutido:"))
                {
                    if (useEmbeddedIR (choice.fromFirstOccurrenceOf (":", false, false)).failed())
                        userIR = false;
                }
                else if (ir == juce::File() || loadCabIR (ir).failed())
                    userIR = false;
            }
            loadingFiles = false;
            upgradeModState (*xml);
            ensureScenes();
            loadOrder();
        }
}

// Projeto ou preset salvo quando o MOD tinha um efeito por vez.
void CoroaAmpProcessor::upgradeModState (const juce::XmlElement& xml)
{
    auto find = [&xml] (const juce::String& id) -> const juce::XmlElement*
    {
        for (auto* child : xml.getChildWithTagNameIterator ("PARAM"))
            if (child->getStringAttribute ("id") == id)
                return child;
        return nullptr;
    };
    if (const auto* delay = find ("delayType"); delay != nullptr && find ("delayMod") == nullptr
                                                && juce::roundToInt (delay->getDoubleAttribute ("value")) == 2)
    {
        apvts.getParameter ("delayType")->setValueNotifyingHost (0.0f);
        apvts.getParameter ("delayMod")->setValueNotifyingHost (1.0f);
    }
    const auto* oldType = find ("modType");
    if (oldType == nullptr || find ("chorusOn") != nullptr)
        return;
    const int type = juce::jlimit (0, 3, juce::roundToInt (oldType->getDoubleAttribute ("value")));
    auto set = [this] (const juce::String& id, float value)
    {
        if (auto* p = apvts.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
    };
    for (int t = 0; t < 4; ++t)
        set (juce::String (modPrefixes[t]) + "On", t == type ? 1.0f : 0.0f);
    for (auto* control : { "Rate", "Depth", "Mix", "Sync", "Div" })
        if (const auto* old = find (juce::String ("mod") + control))
            set (juce::String (modPrefixes[type]) + control, (float) old->getDoubleAttribute ("value"));
    apvts.state.setProperty ("modView", type, nullptr);
}

// Pastas onde a caixa procura IRs: a do projeto (assets/local) e a do usuario.
juce::File CoroaAmpProcessor::irFolder()
{
    return presetFolder().getParentDirectory().getChildFile ("IRs");
}

juce::Array<juce::File> CoroaAmpProcessor::irFiles()
{
    juce::Array<juce::File> folders { irFolder() };
   #ifdef COROA_LOCAL_DIR
    folders.insert (0, juce::File (juce::String::fromUTF8 (COROA_LOCAL_DIR)));
   #endif
    const auto embedded = embeddedIRs();
    juce::Array<juce::File> found;
    for (const auto& folder : folders)
    {
        auto files = folder.findChildFiles (juce::File::findFiles, true, "*.wav;*.aif;*.aiff;*.ir");
        files.sort();
        for (const auto& f : files)
            if (! embedded.contains (f.getFileName()))
                found.add (f);
    }
    return found;
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new CoroaAmpProcessor();
}
