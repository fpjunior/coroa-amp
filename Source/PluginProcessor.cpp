#include "PluginProcessor.h"
#include "PluginEditor.h"

CoroaAmpProcessor::CoroaAmpProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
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
    return { params.begin(), params.end() };
}

void CoroaAmpProcessor::prepareToPlay (double sampleRate, int)
{
    currentSampleRate = sampleRate;
    for (auto& buffer : delayBuffers)
        buffer.assign ((size_t) (sampleRate * 2.0), 0.0f); // 2 s por canal
    delayWrite = { 0, 0 };
    for (auto& f : filters) f.reset();
}

bool CoroaAmpProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& in  = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();
    return (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo())
        && (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo());
}

void CoroaAmpProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    // Guitarra entra mono num canal so (ex.: entrada 2 da Scarlett Solo).
    // Se um lado esta mudo e o outro tem sinal, duplica o lado com sinal.
    if (buffer.getNumChannels() > 1)
    {
        float peak[2] = { 0.0f, 0.0f };
        for (int ch = 0; ch < 2; ++ch)
        {
            const auto* d = buffer.getReadPointer (ch);
            for (int i = 0; i < buffer.getNumSamples(); ++i)
                peak[ch] = juce::jmax (peak[ch], std::abs (d[i]));
        }
        inputLevel.store (juce::jmax (peak[0], peak[1]));
        if (peak[0] > 0.0001f && peak[1] <= peak[0] * 0.01f)
            buffer.copyFrom (1, 0, buffer, 0, 0, buffer.getNumSamples());
        else if (peak[1] > 0.0001f && peak[0] <= peak[1] * 0.01f)
            buffer.copyFrom (0, 0, buffer, 1, 0, buffer.getNumSamples());
    }
    else if (buffer.getNumChannels() == 1)
    {
        float peak = 0.0f;
        const auto* d = buffer.getReadPointer (0);
        for (int i = 0; i < buffer.getNumSamples(); ++i)
            peak = juce::jmax (peak, std::abs (d[i]));
        inputLevel.store (peak);
    }
    for (int ch = getTotalNumInputChannels(); ch < buffer.getNumChannels(); ++ch)
        if (ch > 1)
            buffer.clear (ch, 0, buffer.getNumSamples());

    const float inGain  = juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("inputGain")->load());
    const bool driveOn  = apvts.getRawParameterValue ("driveOn")->load() > 0.5f;
    const float drive   = driveOn ? apvts.getRawParameterValue ("drive")->load() / 100.0f : 0.0f; // 0..1
    const float outGain = juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("outputGain")->load());
    const float driveAmt = 1.0f + drive * 20.0f;

    const float bassDb = apvts.getRawParameterValue ("bass")->load();
    const float midDb = apvts.getRawParameterValue ("mid")->load();
    const float trebleDb = apvts.getRawParameterValue ("treble")->load();
    const float presenceDb = apvts.getRawParameterValue ("presence")->load();
    const bool delayOn  = apvts.getRawParameterValue ("delayOn")->load() > 0.5f;
    const bool reverbOn = apvts.getRawParameterValue ("reverbOn")->load() > 0.5f;
    const float reverbMix = reverbOn ? apvts.getRawParameterValue ("reverbMix")->load() / 100.0f * 0.6f : 0.0f;
    const float delayMix  = delayOn  ? apvts.getRawParameterValue ("delayMix")->load() / 100.0f * 0.5f : 0.0f;
    const int delaySamples = (int) (currentSampleRate * 0.375); // colcheia pontuada a 80bpm aprox.

    // EQ simples de 1 polo por banda (low/high shelf aprox. + presenca)
    const float bassGain = juce::Decibels::decibelsToGain (bassDb);
    const float midGain = juce::Decibels::decibelsToGain (midDb);
    const float trebleGain = juce::Decibels::decibelsToGain (trebleDb);

    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
    {
        auto* data = buffer.getWritePointer (ch);
        auto& st = filters[(size_t) juce::jmin (ch, 1)];
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            float x = data[i] * inGain;
            // Drive em 0 = clean de verdade; sobe misturando o saturado.
            const float driven = std::tanh (x * driveAmt) / std::tanh (driveAmt);
            x = x * (1.0f - drive) + driven * drive;
            // lowpass lento = graves; resto = medios/agudos
            st.low += 0.02f * (x - st.low);
            st.high += 0.35f * (x - st.high);
            float low = st.low;
            float high = x - st.high;
            float mid = x - low - high;
            x = low * bassGain + mid * midGain + high * trebleGain;
            // Presence: brilho pos-EQ (realca a faixa mais alta, tipo presence de amp)
            st.pres += 0.55f * (x - st.pres);
            x += (x - st.pres) * (juce::Decibels::decibelsToGain (presenceDb) - 1.0f) * 0.7f;
            // delay simples com realimentacao, buffer proprio de cada canal
            auto& delayBuffer = delayBuffers[(size_t) juce::jmin (ch, 1)];
            auto& writePos = delayWrite[(size_t) juce::jmin (ch, 1)];
            if (! delayBuffer.empty())
            {
                size_t readPos = (writePos + delayBuffer.size() - (size_t) juce::jmax (1, delaySamples)) % delayBuffer.size();
                float delayed = delayBuffer[readPos];
                delayBuffer[writePos] = x + delayed * 0.35f;
                writePos = (writePos + 1) % delayBuffer.size();
                x = x * (1.0f - delayMix) + delayed * delayMix;
            }
            // reverb simples: rede de realimentacao com lowpass (ambiente de igreja)
            st.verb += 0.08f * (x - st.verb);
            float wet = st.verb * 0.7f + st.verb2 * 0.3f;
            st.verb2 += 0.03f * (st.verb - st.verb2);
            x = x * (1.0f - reverbMix) + wet * reverbMix;
            data[i] = x * outGain;
        }
    }
    float outPeak = 0.0f;
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
    {
        const auto* d = buffer.getReadPointer (ch);
        for (int i = 0; i < buffer.getNumSamples(); ++i)
            outPeak = juce::jmax (outPeak, std::abs (d[i]));
    }
    outputLevel.store (outPeak);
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
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new CoroaAmpProcessor();
}
