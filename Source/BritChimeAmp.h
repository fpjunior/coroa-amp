#pragma once
#include <juce_dsp/juce_dsp.h>

// Amp original britanico de agudos brilhantes, saturado. Dois estagios de
// distorcao entre filtros, ajustados por medicao. Sem caixa. 4x oversampling.
class BritChimeAmp
{
public:
    void prepare (double sampleRate, int maxBlock)
    {
        blockSize = juce::jmax (1, maxBlock);
        os.initProcessing ((size_t) blockSize);
        os.reset();
        const double rate = sampleRate * 4.0;
        constexpr Spec specs[13] = {
            { Type::highpass, 44.913, 1.64524, 0.0000 },
            { Type::lowShelf, 306.626, 0.52236, -11.5375 },
            { Type::peak, 775.701, 0.47412, -2.6376 },
            { Type::highShelf, 3478.832, 0.56948, 17.9461 },
            { Type::highpass, 32.127, 0.30000, 0.0000 },
            { Type::lowpass, 19976.004, 1.39082, 0.0000 },
            { Type::highpass, 20.000, 2.00000, 0.0000 },
            { Type::lowShelf, 88.688, 1.99999, 1.5981 },
            { Type::peak, 315.829, 0.85736, -0.3533 },
            { Type::peak, 805.702, 1.13613, 1.0498 },
            { Type::peak, 3201.100, 0.83975, -2.6192 },
            { Type::highShelf, 4434.131, 0.87376, -2.6906 },
            { Type::lowpass, 19927.233, 0.49871, 0.0000 } };
        for (size_t i = 0; i < filters.size(); ++i)
            filters[i] = design (specs[i], rate);
    }

    void process (float* data, int num) // num <= maxBlock
    {
        float* channels[] = { data };
        juce::dsp::AudioBlock<float> block (channels, 1, (size_t) num);
        auto up = os.processSamplesUp (block);
        auto* u = up.getChannelPointer (0);
        const double drive1 = 52.238533, bias = 0.053850, drive2 = 0.480083, level = 0.519992;
        const double offset = std::tanh (bias);

        for (size_t i = 0; i < up.getNumSamples(); ++i)
        {
            double x = u[i];
            for (size_t f = 0; f < 4; ++f) x = filters[f].process (x);
            x = std::tanh (x * drive1 + bias) - offset;
            for (size_t f = 4; f < 6; ++f) x = filters[f].process (x);
            x = std::tanh (x * drive2);
            for (size_t f = 6; f < filters.size(); ++f) x = filters[f].process (x);
            u[i] = (float) (x * level);
        }
        os.processSamplesDown (block);
    }

private:
    enum class Type { highpass, lowpass, peak, lowShelf, highShelf };
    struct Spec { Type type; double hz, q, db; };

    struct Biquad // double: graves a 4x a taxa pedem precisao
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        double process (double x)
        {
            const double y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
    };

    static Biquad design (const Spec& s, double rate) // formulas RBJ
    {
        const double A = std::pow (10.0, s.db / 40.0);
        const double w = juce::MathConstants<double>::twoPi * juce::jmin (s.hz, rate * 0.45) / rate;
        const double c = std::cos (w), al = std::sin (w) / (2.0 * s.q), r = 2.0 * std::sqrt (A) * al;
        double b0 = 1, b1 = 0, b2 = 0, a0 = 1, a1 = 0, a2 = 0;
        switch (s.type)
        {
            case Type::highpass: b0 = (1 + c) / 2; b1 = -(1 + c); b2 = b0; a0 = 1 + al; a1 = -2 * c; a2 = 1 - al; break;
            case Type::lowpass:  b0 = (1 - c) / 2; b1 = 1 - c;    b2 = b0; a0 = 1 + al; a1 = -2 * c; a2 = 1 - al; break;
            case Type::peak:     b0 = 1 + al * A; b1 = -2 * c; b2 = 1 - al * A; a0 = 1 + al / A; a1 = -2 * c; a2 = 1 - al / A; break;
            case Type::lowShelf:
                b0 = A * ((A + 1) - (A - 1) * c + r); b1 = 2 * A * ((A - 1) - (A + 1) * c); b2 = A * ((A + 1) - (A - 1) * c - r);
                a0 = (A + 1) + (A - 1) * c + r;       a1 = -2 * ((A - 1) + (A + 1) * c);    a2 = (A + 1) + (A - 1) * c - r; break;
            case Type::highShelf:
                b0 = A * ((A + 1) + (A - 1) * c + r); b1 = -2 * A * ((A - 1) + (A + 1) * c); b2 = A * ((A + 1) + (A - 1) * c - r);
                a0 = (A + 1) - (A - 1) * c + r;       a1 = 2 * ((A - 1) - (A + 1) * c);      a2 = (A + 1) - (A - 1) * c - r; break;
        }
        return { b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0 };
    }

    juce::dsp::Oversampling<float> os { 1, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };
    std::array<Biquad, 13> filters;
    int blockSize = 512;
};
