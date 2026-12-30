// MIDI Learn: liga mensagens do controlador (PC, CC ou nota) a controles do plugin.
#include "PluginProcessor.h"

namespace
{
juce::File midiFile()
{
    return CoroaAmpProcessor::presetFolder().getParentDirectory().getChildFile ("midi.xml");
}

const char* const kindNames[] = { "CC", "PC", "Nota" };
}

// Thread de audio: so copia as mensagens para a fila.
void CoroaAmpProcessor::readMidi (const juce::MidiBuffer& midi)
{
    bool queued = false;
    for (const auto metadata : midi)
    {
        const auto m = metadata.getMessage();
        MidiEvent e;
        if (m.isController())         e = { 0, m.getChannel(), m.getControllerNumber(), m.getControllerValue() };
        else if (m.isProgramChange()) e = { 1, m.getChannel(), m.getProgramChangeNumber(), 127 };
        else if (m.isNoteOn())        e = { 2, m.getChannel(), m.getNoteNumber(), 127 };
        else continue;
        const auto scope = midiFifo.write (1);
        if (scope.blockSize1 > 0)
        {
            midiQueue[(size_t) scope.startIndex1] = e;
            queued = true;
        }
    }
    if (queued)
        triggerAsyncUpdate();
}

void CoroaAmpProcessor::handleAsyncUpdate()
{
    while (midiFifo.getNumReady() > 0)
    {
        MidiEvent e;
        {
            const auto scope = midiFifo.read (1);
            e = midiQueue[(size_t) scope.startIndex1];
        }
        handleMidi (e);
    }
}

void CoroaAmpProcessor::handleMidi (const MidiEvent& e)
{
    midiStatus = juce::String (kindNames[e.kind]) + " " + juce::String (e.number)
               + (e.kind == 0 ? " = " + juce::String (e.value) : juce::String())
               + " (canal " + juce::String (e.channel) + ")";
    midiStatusTime = juce::Time::getMillisecondCounter();

    auto* param = apvts.getParameter (learnTarget);
    const bool isSwitch = dynamic_cast<juce::AudioParameterBool*> (param) != nullptr
                       || dynamic_cast<juce::AudioParameterChoice*> (param) != nullptr;
    const bool continuous = param != nullptr && ! isSwitch;

    if (learnTarget.isNotEmpty())
    {
        // Botoes aceitam qualquer valor: ha controladores que mandam so 0, ou
        // alternam 127 e 0 a cada pisada. Knobs precisam de CC.
        if (continuous && e.kind != 0)
            return;
        for (auto it = midiMap.begin(); it != midiMap.end();) // uma mensagem, um controle
            if (it->second.kind == e.kind && it->second.channel == e.channel && it->second.number == e.number)
                it = midiMap.erase (it);
            else
                ++it;
        const bool buttonCC = ! continuous && e.kind == 0;
        // aprendeu com 0: cada mensagem e uma pisada. Com 127: falta ver se solta.
        midiMap[learnTarget] = { e.kind, e.channel, e.number, buttonCC && e.value < 64 ? midiAny : midiPress,
                                 buttonCC && e.value >= 64, midiStatusTime };
        midiLearned = learnTarget;
        learnTarget.clear();
        saveMidiMap();
        return;
    }

    midiLearned.clear();
    for (auto& [target, m] : midiMap)
        if (m.kind == e.kind && m.channel == e.channel && m.number == e.number)
        {
            if (m.unsure)
            {   // Um 0 logo depois do 127 e o "soltar". Se so chega bem depois,
                // o botao alterna 127/0 a cada pisada.
                m.unsure = false;
                if (e.value < 64 && midiStatusTime - m.learnedAt > 1500)
                {
                    m.mode = midiAny;
                    saveMidiMap();
                }
            }
            runMidiAction (target, m, e);
            break;
        }
}

void CoroaAmpProcessor::runMidiAction (const juce::String& target, const Mapping& mapping, const MidiEvent& e)
{
    const bool press = e.kind != 0 || mapping.mode == midiAny || e.value >= 64;
    if (target.startsWith ("scene:")) { if (press) applyScene (target.getTrailingIntValue()); return; }
    if (target == "tap")              { if (press) tap(); return; }
    if (target == "tuner")            { if (press) tuning = ! tuning.load(); return; }
    if (target == "mute")             { if (press) muted = ! muted.load(); return; }

    if (target == "delayType")
    {
        if (press) selectDelayType ((juce::roundToInt (this->param ("delayType")) + 1) % 4);
        return;
    }

    if (target == "driveType")
    {
        if (press) selectDriveType ((juce::roundToInt (this->param ("driveType")) + 1) % 4);
        return;
    }

    if (target == "reverbType")
    {
        if (press) selectReverbType ((juce::roundToInt (this->param ("reverbType")) + 1) % 4);
        return;
    }

    auto* param = apvts.getParameter (target);
    if (param == nullptr)
        return;
    auto set = [param] (float normalised)
    {
        param->beginChangeGesture();
        param->setValueNotifyingHost (normalised);
        param->endChangeGesture();
    };
    if (dynamic_cast<juce::AudioParameterBool*> (param) != nullptr)
    {
        if (mapping.mode == midiFollow && e.kind == 0) set (e.value >= 64 ? 1.0f : 0.0f);
        else if (press)                    set (param->getValue() > 0.5f ? 0.0f : 1.0f);
    }
    else if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (param))
    {
        if (press)
            set (param->convertTo0to1 ((float) ((choice->getIndex() + 1) % choice->choices.size())));
    }
    else if (e.kind == 0)
        set ((float) e.value / 127.0f);
}

void CoroaAmpProcessor::midiLearn (const juce::String& target)
{
    learnTarget = target;
    midiStatus.clear();
    midiLearned.clear();
}

void CoroaAmpProcessor::midiForget (const juce::String& target)
{
    midiMap.erase (target);
    saveMidiMap();
}

void CoroaAmpProcessor::midiForgetAll()
{
    midiMap.clear();
    learnTarget.clear();
    saveMidiMap();
}

juce::String CoroaAmpProcessor::midiDescription (const juce::String& target) const
{
    const auto it = midiMap.find (target);
    if (it == midiMap.end())
        return {};
    return juce::String (kindNames[it->second.kind]) + " " + juce::String (it->second.number)
         + ", canal " + juce::String (it->second.channel);
}

bool CoroaAmpProcessor::midiUsesCC (const juce::String& target) const
{
    const auto it = midiMap.find (target);
    return it != midiMap.end() && it->second.kind == 0;
}

int CoroaAmpProcessor::midiMode (const juce::String& target) const
{
    const auto it = midiMap.find (target);
    return it == midiMap.end() ? midiPress : it->second.mode;
}

void CoroaAmpProcessor::setMidiMode (const juce::String& target, int mode)
{
    if (const auto it = midiMap.find (target); it != midiMap.end())
    {
        it->second.mode = mode;
        it->second.unsure = false;
        saveMidiMap();
    }
}

// O mapeamento e do computador (nao do preset): vale para todos os presets.
juce::File CoroaAmpProcessor::midiFolder()
{
    return presetFolder().getParentDirectory().getChildFile ("MIDI");
}

juce::StringArray CoroaAmpProcessor::midiTargets() const
{
    juce::StringArray targets;
    for (const auto& entry : midiMap)
        targets.add (entry.first);
    return targets;
}

bool CoroaAmpProcessor::exportMidiMap (const juce::File& file) const
{
    juce::XmlElement root ("MIDI");
    for (const auto& [target, m] : midiMap)
    {
        auto* e = root.createNewChildElement ("MAP");
        e->setAttribute ("target", target);
        e->setAttribute ("kind", m.kind);
        e->setAttribute ("channel", m.channel);
        e->setAttribute ("number", m.number);
        e->setAttribute ("mode", m.mode);
    }
    file.getParentDirectory().createDirectory();
    return root.writeTo (file);
}

// Troca o mapeamento atual pelo do arquivo; arquivo invalido nao muda nada.
bool CoroaAmpProcessor::importMidiMap (const juce::File& file)
{
    auto root = juce::XmlDocument::parse (file);
    if (root == nullptr || ! root->hasTagName ("MIDI"))
        return false;
    midiMap.clear();
    learnTarget.clear();
    for (auto* e : root->getChildIterator())
        midiMap[e->getStringAttribute ("target")] = { juce::jlimit (0, 2, e->getIntAttribute ("kind")),
            e->getIntAttribute ("channel"), e->getIntAttribute ("number"),
            juce::jlimit (0, 2, e->getIntAttribute ("mode", e->getBoolAttribute ("follow") ? midiFollow : midiPress)) };
    saveMidiMap();
    return true;
}

void CoroaAmpProcessor::saveMidiMap() const
{
    exportMidiMap (midiFile());
}

void CoroaAmpProcessor::loadMidiMap()
{
    if (auto root = juce::XmlDocument::parse (midiFile()))
        for (auto* e : root->getChildIterator())
            midiMap[e->getStringAttribute ("target")] = { juce::jlimit (0, 2, e->getIntAttribute ("kind")),
                e->getIntAttribute ("channel"), e->getIntAttribute ("number"),
                juce::jlimit (0, 2, e->getIntAttribute ("mode", e->getBoolAttribute ("follow") ? midiFollow : midiPress)) };
}
