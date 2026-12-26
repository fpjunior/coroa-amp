#include "NamSlot.h"

#if COROA_WITH_NAM
 #include <NAM/get_dsp.h>

struct NamSlot::Model
{
    std::unique_ptr<nam::DSP> dsp;
    float gain = 1.0f; // nivela o volume entre capturas
};
#else
struct NamSlot::Model {};
#endif

NamSlot::NamSlot() = default;
NamSlot::~NamSlot() = default;

juce::Result NamSlot::load (const juce::File& file)
{
   #if COROA_WITH_NAM
    const juce::ScopedLock setup (setupLock);
    if (! file.existsAsFile())
        return juce::Result::fail ("Arquivo nao encontrado: " + file.getFullPathName());

    try
    {
        auto next = std::make_unique<Model>();
        next->dsp = nam::get_dsp (std::filesystem::u8path (file.getFullPathName().toStdString()));

        if (next->dsp == nullptr || next->dsp->NumInputChannels() != 1 || next->dsp->NumOutputChannels() != 1)
            return juce::Result::fail ("Essa captura nao e mono (1 entrada, 1 saida).");

        next->dsp->Reset (hostRate, hostBlock);
        if (next->dsp->HasLoudness())
            next->gain = juce::Decibels::decibelsToGain (juce::jlimit (-24.0f, 24.0f,
                             -18.0f - (float) next->dsp->GetLoudness()));

        const double rate = next->dsp->GetExpectedSampleRate();
        {
            const juce::SpinLock::ScopedLockType swap (swapLock);
            model.swap (next);
        }
        modelRate = rate;
        loaded = true;
        return juce::Result::ok(); // o modelo antigo e destruido aqui, fora do audio
    }
    catch (const std::exception& e)
    {
        return juce::Result::fail ("Nao consegui abrir a captura: " + juce::String (e.what()));
    }
   #else
    juce::ignoreUnused (file);
    return juce::Result::fail ("Plugin compilado sem suporte a NAM (COROA_WITH_NAM=OFF).");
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
    modelRate = -1.0;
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
