#pragma once
#include <juce_dsp/juce_dsp.h>

// Amp limpo original, com o equilibrio de frequencias ajustado de ouvido e
// medicao (equalizacao linear, sem saturacao propria). Sem caixa.
class CleanBoutiqueAmp
{
public:
    void prepare (double sr)
    {
        using A = juce::dsp::IIR::ArrayCoefficients<float>;
        auto g = [] (float db) { return juce::Decibels::decibelsToGain (db); };
        constexpr float b[7][3] = { // Hz, Q, dB
            { 83.28f, 0.3030f, -15.751f },
            { 176.63f, 2.5000f, -0.504f },
            { 203.17f, 1.4289f, -2.799f },
            { 330.44f, 0.8273f, -1.992f },
            { 2091.19f, 0.3086f, -15.872f },
            { 1326.11f, 0.6372f, 17.673f },
            { 11515.50f, 0.5223f, -17.997f } };
        auto safe = [sr] (float hz) { return juce::jmin (hz, (float) sr * 0.45f); };
        *f[0].coefficients = A::makeHighPass (sr, b[0][0], b[0][1]);
        *f[1].coefficients = A::makeLowShelf (sr, b[1][0], b[1][1], g (b[1][2]));
        for (int i = 2; i < 5; ++i)
            *f[i].coefficients = A::makePeakFilter (sr, safe (b[i][0]), b[i][1], g (b[i][2]));
        for (int i = 5; i < 7; ++i)
            *f[i].coefficients = A::makeHighShelf (sr, safe (b[i][0]), b[i][1], g (b[i][2]));
        for (auto& filter : f) filter.reset();
    }

    void process (float* data, int num)
    {
        const float level = juce::Decibels::decibelsToGain (12.266f);
        for (int i = 0; i < num; ++i)
        {
            float x = data[i] * level;
            for (auto& filter : f) x = filter.processSample (x);
            data[i] = x;
        }
    }

private:
    juce::dsp::IIR::Filter<float> f[7];
};
