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
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "cabOn", 1 }, "Cab On", true));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "cabMix", 1 }, "Cab Mix",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f));
    return { params.begin(), params.end() };
}

void CoroaAmpProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    for (auto& buffer : delayBuffers)
        buffer.assign ((size_t) (sampleRate * 2.0), 0.0f); // 2 s por canal
    delayWrite = { 0, 0 };
    for (auto& f : filters) f.reset();

    // CAB: carrega o IR antes do prepare para ele ja estar ativo no 1o bloco.
    const auto numChannels = (juce::uint32) juce::jlimit (1, 2, getTotalNumOutputChannels());
    cabDryBuffer.setSize ((int) numChannels, juce::jmax (1, samplesPerBlock));
    loadCurrentCabIR();
    cabConvolution.prepare ({ sampleRate, (juce::uint32) juce::jmax (1, samplesPerBlock), numChannels });
    cabConvolution.reset();
}

// IR sintetico padrao: NAO e captura de caixa real. E um impulso gerado em
// codigo (cascata de biquads) com a curva tipica de caixa de guitarra:
// corta graves abaixo de ~85 Hz, leve ressonancia em 110 Hz e 2,6 kHz,
// vale em 420 Hz e queda forte acima de ~5 kHz (mata o "fizz" direto).
// Placeholder honesto ate existir IR real capturado/licenciado.
juce::AudioBuffer<float> CoroaAmpProcessor::makeSyntheticCabIR (double sampleRate)
{
    struct Biquad
    {
        double b0, b1, b2, a1, a2;
        double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
        double process (double x)
        {
            const double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
            x2 = x1; x1 = x; y2 = y1; y1 = y;
            return y;
        }
    };
    auto makeBiquad = [sampleRate] (int kind, double freq, double q, double gainDb)
    {
        // kind: 0=highpass, 1=lowpass, 2=peaking (receitas RBJ)
        const double A = std::pow (10.0, gainDb / 40.0);
        const double w = juce::MathConstants<double>::twoPi * freq / sampleRate;
        const double alpha = std::sin (w) / (2.0 * q);
        const double cw = std::cos (w);
        double b0, b1, b2, a0, a1, a2;
        if (kind == 0)      { b0 = (1 + cw) / 2; b1 = -(1 + cw); b2 = (1 + cw) / 2; a0 = 1 + alpha; a1 = -2 * cw; a2 = 1 - alpha; }
        else if (kind == 1) { b0 = (1 - cw) / 2; b1 = 1 - cw;    b2 = (1 - cw) / 2; a0 = 1 + alpha; a1 = -2 * cw; a2 = 1 - alpha; }
        else                { b0 = 1 + alpha * A; b1 = -2 * cw;  b2 = 1 - alpha * A; a0 = 1 + alpha / A; a1 = -2 * cw; a2 = 1 - alpha / A; }
        return Biquad { b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0 };
    };

    Biquad stages[] = {
        makeBiquad (0,   85.0, 0.707,  0.0),
        makeBiquad (2,  110.0, 1.0,    3.0),
        makeBiquad (2,  420.0, 1.2,   -3.5),
        makeBiquad (2,  900.0, 1.0,    2.0),
        makeBiquad (2, 2600.0, 1.4,    3.5),
        makeBiquad (1, 5200.0, 0.707,  0.0),
        makeBiquad (1, 6500.0, 0.707,  0.0),
    };

    const int length = (int) (sampleRate * 0.15); // ~150 ms
    juce::AudioBuffer<float> ir (1, length);
    auto* data = ir.getWritePointer (0);
    for (int i = 0; i < length; ++i)
    {
        double x = (i == 0 ? 1.0 : 0.0);
        for (auto& stage : stages)
            x = stage.process (x);
        const double t = (double) i / sampleRate;
        if (t > 0.004)
            x *= std::exp (-t / 0.045); // cauda curta, sem "sala"
        if (i > length - 240)
            x *= (double) (length - i) / 240.0;
        data[i] = (float) x;
    }

    // Normaliza pelo nivel medio na faixa da guitarra (200 Hz-2 kHz),
    // para ligar/desligar o CAB nao mudar o volume drasticamente.
    double ref = 0.0;
    for (double f : { 200.0, 500.0, 1000.0, 2000.0 })
    {
        std::complex<double> sum { 0.0, 0.0 };
        for (int i = 0; i < length; ++i)
            sum += (double) data[i] * std::exp (std::complex<double> (0.0, -juce::MathConstants<double>::twoPi * f * i / sampleRate));
        ref += std::abs (sum);
    }
    ref /= 4.0;
    if (ref > 0.0)
        ir.applyGain ((float) (1.0 / ref));
    return ir;
}

void CoroaAmpProcessor::loadCurrentCabIR()
{
    const juce::File file (cabIRPath);
    if (cabIRPath.isNotEmpty() && file.existsAsFile())
    {
        cabConvolution.loadImpulseResponse (file, juce::dsp::Convolution::Stereo::yes,
                                            juce::dsp::Convolution::Trim::yes, 0,
                                            juce::dsp::Convolution::Normalise::yes);
        cabIRName = file.getFileName();
    }
    else
    {
        cabConvolution.loadImpulseResponse (makeSyntheticCabIR (currentSampleRate),
                                            currentSampleRate,
                                            juce::dsp::Convolution::Stereo::yes,
                                            juce::dsp::Convolution::Trim::no,
                                            juce::dsp::Convolution::Normalise::no);
        cabIRName = "sintetico (padrao)";
    }
}

bool CoroaAmpProcessor::loadCabIRFile (const juce::File& file)
{
    // Valida antes: se nao for audio legivel, mantem o IR atual.
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr || reader->lengthInSamples <= 0)
        return false;

    cabIRPath = file.getFullPathName();
    apvts.state.setProperty ("cabIRPath", cabIRPath, nullptr);
    loadCurrentCabIR();
    return true;
}

void CoroaAmpProcessor::resetCabIRToSynthetic()
{
    cabIRPath.clear();
    apvts.state.setProperty ("cabIRPath", "", nullptr);
    loadCurrentCabIR();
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
    const bool cabOn    = apvts.getRawParameterValue ("cabOn")->load() > 0.5f;
    const float cabMix  = apvts.getRawParameterValue ("cabMix")->load() / 100.0f;
    const bool delayOn  = apvts.getRawParameterValue ("delayOn")->load() > 0.5f;
    const bool reverbOn = apvts.getRawParameterValue ("reverbOn")->load() > 0.5f;
    const float reverbMix = reverbOn ? apvts.getRawParameterValue ("reverbMix")->load() / 100.0f * 0.6f : 0.0f;
    const float delayMix  = delayOn  ? apvts.getRawParameterValue ("delayMix")->load() / 100.0f * 0.5f : 0.0f;
    const int delaySamples = (int) (currentSampleRate * 0.375); // colcheia pontuada a 80bpm aprox.

    // EQ simples de 1 polo por banda (low/high shelf aprox. + presenca)
    const float bassGain = juce::Decibels::decibelsToGain (bassDb);
    const float midGain = juce::Decibels::decibelsToGain (midDb);
    const float trebleGain = juce::Decibels::decibelsToGain (trebleDb);

    // Estagio 1: input -> drive -> EQ -> presence (o "amplificador")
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
            data[i] = x;
        }
    }

    // Estagio 2: CAB (convolucao com IR, latencia zero). Sempre processa
    // (bypass quando desligado) para o estado nao ficar velho ao religar.
    {
        const int numCh = juce::jmin (buffer.getNumChannels(), 2);
        const int numSamples = buffer.getNumSamples();
        if (cabOn && cabMix < 0.999f)
            for (int ch = 0; ch < numCh; ++ch)
                cabDryBuffer.copyFrom (ch, 0, buffer, ch, 0,
                                       juce::jmin (numSamples, cabDryBuffer.getNumSamples()));

        juce::dsp::AudioBlock<float> block (buffer);
        juce::dsp::ProcessContextReplacing<float> context (block);
        context.isBypassed = ! cabOn;
        cabConvolution.process (context);

        if (cabOn && cabMix < 0.999f)
        {
            const int n = juce::jmin (numSamples, cabDryBuffer.getNumSamples());
            for (int ch = 0; ch < numCh; ++ch)
            {
                auto* wet = buffer.getWritePointer (ch);
                const auto* dry = cabDryBuffer.getReadPointer (ch);
                for (int i = 0; i < n; ++i)
                    wet[i] = dry[i] * (1.0f - cabMix) + wet[i] * cabMix;
            }
        }
    }

    // Estagio 3: delay -> reverb -> output
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
    {
        auto* data = buffer.getWritePointer (ch);
        auto& st = filters[(size_t) juce::jmin (ch, 1)];
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            float x = data[i];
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
    apvts.state.setProperty ("cabIRPath", cabIRPath, nullptr);
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void CoroaAmpProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            cabIRPath = apvts.state.getProperty ("cabIRPath", "").toString();
            loadCurrentCabIR(); // se o arquivo sumiu, volta ao sintetico
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new CoroaAmpProcessor();
}
