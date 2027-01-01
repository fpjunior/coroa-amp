#include "NamSlot.h"

#if COROA_WITH_NAM
 #include <NAM/get_dsp.h>
 #include <NAM/slimmable.h>
 #include <json.hpp>

struct NamSlot::Model
{
    std::unique_ptr<nam::DSP> dsp;
    float gain = 1.0f; // nivela o volume entre capturas
    bool cab = false;
};
#else
struct NamSlot::Model {};
#endif

#if COROA_WITH_NAM
static bool jsonSaysCab (const juce::String& text)
{
    const auto type = juce::JSON::parse (text).getProperty ("metadata", {}).getProperty ("gear_type", {}).toString();
    return type == "amp_cab" || type == "amp_pedal_cab" || type == "full-rig";
}
#endif

NamSlot::NamSlot() = default;
NamSlot::~NamSlot() = default;

juce::Result NamSlot::load (const juce::File& file)
{
    if (! file.existsAsFile())
        return juce::Result::fail ("Arquivo nao encontrado: " + file.getFullPathName());
    juce::MemoryBlock bytes;
    if (! file.loadFileAsData (bytes))
        return juce::Result::fail ("Nao consegui ler a captura.");
    return loadFromMemory (bytes.getData(), (int) bytes.getSize());
}

juce::Result NamSlot::loadFromMemory (const void* data, int size)
{
   #if COROA_WITH_NAM
    const juce::ScopedLock setup (setupLock);
    try
    {
        const auto* text = static_cast<const char*> (data);
        auto next = std::make_unique<Model>();
        next->dsp = nam::get_dsp (nlohmann::json::parse (text, text + size));
        next->cab = jsonSaysCab (juce::String::fromUTF8 (text, size));
        return install (std::move (next));
    }
    catch (const std::exception& e)
    {
        return juce::Result::fail ("Nao consegui abrir a captura: " + juce::String (e.what()));
    }
   #else
    juce::ignoreUnused (data, size);
    return juce::Result::fail ("Plugin compilado sem suporte a NAM (COROA_WITH_NAM=OFF).");
   #endif
}

juce::Result NamSlot::install (std::unique_ptr<Model> next)
{
   #if COROA_WITH_NAM
    if (next->dsp == nullptr || next->dsp->NumInputChannels() != 1 || next->dsp->NumOutputChannels() != 1)
        return juce::Result::fail ("Essa captura nao e mono (1 entrada, 1 saida).");

    auto* sizes = dynamic_cast<nam::SlimmableModel*> (next->dsp.get());
    next->dsp->Reset (hostRate, hostBlock);
    if (sizes != nullptr)
        sizes->SetSlimmableSize (lite ? 0.0 : 1.0);
    if (next->dsp->HasLoudness())
        next->gain = juce::Decibels::decibelsToGain (juce::jlimit (-24.0f, 24.0f,
                         -18.0f - (float) next->dsp->GetLoudness()));

    const double rate = next->dsp->GetExpectedSampleRate();
    const bool cab = next->cab;
    {
        const juce::SpinLock::ScopedLockType swap (swapLock);
        model.swap (next);
    }
    modelRate = rate;
    hasCab = cab;
    slimmable = sizes != nullptr;
    loaded = true;
    return juce::Result::ok(); // o modelo antigo e destruido aqui, fora do audio
   #else
    juce::ignoreUnused (next);
    return juce::Result::fail ("Sem suporte a NAM.");
   #endif
}

void NamSlot::clear()
{
    const juce::ScopedLock setup (setupLock);
    std::unique_ptr<Model> old;
    {
        const juce::SpinLock::ScopedLockType swap (swapLock);
        model.swap (old);
    }
    loaded = false;
    slimmable = false;
    hasCab = false;
    modelRate = -1.0;
}

void NamSlot::setLite (bool shouldBeLite)
{
    const juce::ScopedLock setup (setupLock);
    lite = shouldBeLite;
   #if COROA_WITH_NAM
    // model so muda com setupLock; o NAM troca de tamanho sem parar o audio
    if (model != nullptr)
        if (auto* sizes = dynamic_cast<nam::SlimmableModel*> (model->dsp.get()))
            sizes->SetSlimmableSize (lite ? 0.0 : 1.0);
   #endif
}

void NamSlot::prepare (double sampleRate, int maxBlock)
{
    const juce::ScopedLock setup (setupLock);
    hostRate = sampleRate;
    hostBlock = maxBlock;
    scratch.assign ((size_t) maxBlock, 0.0f);
   #if COROA_WITH_NAM
    const juce::SpinLock::ScopedLockType swap (swapLock);
    if (model != nullptr)
        model->dsp->Reset (hostRate, hostBlock);
   #endif
}

bool NamSlot::process (float* data, int numSamples)
{
   #if COROA_WITH_NAM
    const juce::SpinLock::ScopedTryLockType swap (swapLock);
    if (! swap.isLocked() || model == nullptr || numSamples > (int) scratch.size())
        return false;

    float* in[1]  = { data };
    float* out[1] = { scratch.data() };
    model->dsp->process (in, out, numSamples);
    juce::FloatVectorOperations::copyWithMultiply (data, scratch.data(), model->gain, numSamples);
    return true;
   #else
    juce::ignoreUnused (data, numSamples);
    return false;
   #endif
}
