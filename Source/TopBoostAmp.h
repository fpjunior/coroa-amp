#pragma once
#include <juce_dsp/juce_dsp.h>

// Amp original INSPIRADO no som "Top Boost" (classe A britanico). E uma
// aproximacao por blocos, nao uma simulacao de circuito nem captura.
// Todo o trecho nao linear roda em 4x oversampling.
class TopBoostAmp
{
public:
    struct Params { float drive, gain, bass, mid, treble, cut, presence; }; // drive/gain/cut: 0..1, resto em dB

    void prepare (double sampleRate, int maxBlock, int channels)
    {
        numChannels = juce::jlimit (1, 2, channels);
        blockSize = juce::jmax (1, maxBlock);
        os = std::make_unique<juce::dsp::Oversampling<float>> (
            (size_t) numChannels, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
        os->initProcessing ((size_t) blockSize);
        rate = sampleRate * 4.0;
        for (auto* s : all())
            s->reset (rate, 0.03);
        for (auto& c : ch) c = {};
        first = true;
    }

    int latency() const { return os != nullptr ? juce::roundToInt (os->getLatencyInSamples()) : 0; }

    void process (juce::dsp::AudioBlock<float> block, const Params& p)
    {
        const float values[] = { p.drive, p.gain, p.bass, p.mid, p.treble, p.cut, p.presence };
        auto smoothers = all();
        for (size_t i = 0; i < smoothers.size(); ++i)
        {
            if (first) smoothers[i]->setCurrentAndTargetValue (values[i]);
            else       smoothers[i]->setTargetValue (values[i]);
        }
        first = false;

        for (size_t start = 0; start < block.getNumSamples(); start += (size_t) blockSize)
        {
            auto part = block.getSubBlock (start, juce::jmin ((size_t) blockSize, block.getNumSamples() - start));
            auto up = os->processSamplesUp (part);
            render (up);
            os->processSamplesDown (part);
        }
    }

private:
    struct Biquad
    {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
        float process (float x, float (&z)[2]) const
        {
            const float y = b0 * x + z[0];
            z[0] = b1 * x - a1 * y + z[1];
            z[1] = b2 * x - a2 * y;
            return y;
        }
    };

    enum class Type { highpass, lowpass, peak, lowShelf, highShelf };

    Biquad design (Type type, float freq, float q, float db) const // formulas RBJ
    {
        const float A = std::pow (10.0f, db / 40.0f);
        const float w = juce::MathConstants<float>::twoPi * freq / (float) rate;
        const float c = std::cos (w), al = std::sin (w) / (2.0f * q), r = 2.0f * std::sqrt (A) * al;
        float b0, b1, b2, a0, a1, a2;
        switch (type)
        {
            case Type::highpass:  b0 = (1 + c) / 2; b1 = -(1 + c); b2 = b0; a0 = 1 + al; a1 = -2 * c; a2 = 1 - al; break;
            case Type::lowpass:   b0 = (1 - c) / 2; b1 = 1 - c;    b2 = b0; a0 = 1 + al; a1 = -2 * c; a2 = 1 - al; break;
            case Type::peak:      b0 = 1 + al * A; b1 = -2 * c; b2 = 1 - al * A; a0 = 1 + al / A; a1 = -2 * c; a2 = 1 - al / A; break;
            case Type::lowShelf:
                b0 = A * ((A + 1) - (A - 1) * c + r); b1 = 2 * A * ((A - 1) - (A + 1) * c); b2 = A * ((A + 1) - (A - 1) * c - r);
                a0 = (A + 1) + (A - 1) * c + r;       a1 = -2 * ((A - 1) + (A + 1) * c);    a2 = (A + 1) + (A - 1) * c - r; break;
            case Type::highShelf:
            default:
                b0 = A * ((A + 1) + (A - 1) * c + r); b1 = -2 * A * ((A - 1) + (A + 1) * c); b2 = A * ((A + 1) + (A - 1) * c - r);
                a0 = (A + 1) - (A - 1) * c + r;       a1 = 2 * ((A - 1) - (A + 1) * c);      a2 = (A + 1) - (A - 1) * c - r; break;
        }
        return { b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0 };
    }

    struct Channel
    {
        float tight[2] {}, couple[2] {}, low[2] {}, scoop[2] {}, high[2] {}, mids[2] {},
              cut[2] {}, pres[2] {}, dc[2] {};
        float envelope = 0.0f;
    };

    void render (juce::dsp::AudioBlock<float>& up)
    {
        const float attack  = 1.0f - std::exp (-1.0f / (float) (0.005 * rate));
        const float release = 1.0f - std::exp (-1.0f / (float) (0.120 * rate));
        const auto tight  = design (Type::highpass, 70.0f, 0.707f, 0.0f);
        const auto couple = design (Type::highpass, 110.0f, 0.707f, 0.0f);
        const auto dc     = design (Type::highpass, 25.0f, 0.707f, 0.0f);

        for (size_t start = 0; start < up.getNumSamples(); start += 32) // coeficientes a cada 32 amostras
        {
            const int n = (int) juce::jmin ((size_t) 32, up.getNumSamples() - start);
            const float bass = bassS.skip (n), mid = midS.skip (n), treble = trebleS.skip (n);
            const float cut = cutS.skip (n), presence = presenceS.skip (n);

            // Tone stack interativo: subir grave/agudo cava mais os medios.
            const float scoopDb = -2.0f - 0.2f * (juce::jmax (0.0f, bass) + juce::jmax (0.0f, treble));
            const auto low   = design (Type::lowShelf, 180.0f, 0.707f, bass);
            const auto scoop = design (Type::peak, 650.0f, 0.7f, scoopDb);
            const auto high  = design (Type::highShelf, 2200.0f, 0.707f, treble + 3.0f);
            const auto mids  = design (Type::peak, 800.0f, 0.8f, mid);
            const auto cutF  = design (Type::lowpass, 12000.0f * std::pow (0.2f, cut), 0.707f, 0.0f);
            const auto pres  = design (Type::highShelf, 4000.0f, 0.707f, presence);

            for (int i = 0; i < n; ++i)
            {
                const float drive = driveS.getNextValue();
                const float gain = gainS.getNextValue();
                const float pedalAmt = 1.0f + drive * 20.0f;
                const float preGain = std::pow (10.0f, gain * 1.5f);          // 0..30 dB
                const float stage2 = 1.0f + gain * 3.0f;

                for (int c = 0; c < numChannels; ++c)
                {
                    auto& s = ch[(size_t) c];
                    auto* data = up.getChannelPointer ((size_t) c);
                    float x = data[start + (size_t) i];

                    // pedal de drive (0 = fora do caminho)
                    x += drive * (std::tanh (x * pedalAmt) / std::tanh (pedalAmt) - x);

                    // 1o estagio: saturacao assimetrica (harmonicos pares)
                    x = tight.process (x, s.tight);
                    x = std::tanh (x * preGain + 0.2f) - std::tanh (0.2f);
                    x = couple.process (x, s.couple);

                    x = low.process (x, s.low);
                    x = scoop.process (x, s.scoop);
                    x = high.process (x, s.high);
                    x = mids.process (x, s.mids);

                    // 2o estagio
                    x = std::tanh (x * stage2);

                    // power amp: compressao (sag) que segue a dinamica da palhetada
                    const float level = std::abs (x);
                    s.envelope += (level > s.envelope ? attack : release) * (level - s.envelope);
                    const float sag = 1.0f / (1.0f + 0.6f * s.envelope);
                    x = std::tanh (x * 1.4f * sag);

                    x = cutF.process (x, s.cut);
                    x = pres.process (x, s.pres);
                    x = dc.process (x, s.dc);

                    // compensa o volume conforme o ganho sobe
                    data[start + (size_t) i] = x * 0.6f / std::pow (preGain, 0.3f);
                }
            }
        }
    }

    using Smoother = juce::SmoothedValue<float>;
    std::array<Smoother*, 7> all() { return { &driveS, &gainS, &bassS, &midS, &trebleS, &cutS, &presenceS }; }

    std::unique_ptr<juce::dsp::Oversampling<float>> os;
    std::array<Channel, 2> ch;
    Smoother driveS, gainS, bassS, midS, trebleS, cutS, presenceS;
    double rate = 176400.0;
    int numChannels = 2, blockSize = 512;
    bool first = true;
};
