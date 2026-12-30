#pragma once
#include <juce_dsp/juce_dsp.h>

// Reverbs de cauda longa (cloud, hall e plate): pre-delay, difusao, 8 linhas
// realimentadas e moduladas (cauda longa e lisa) e shimmer (oitava acima).
// Soma so o som molhado no buffer; desligado, a cauda termina sozinha.
class CloudReverb
{
public:
    enum Voice { cloud, hall, plate };

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        auto samples = [this] (double ms) { return (int) (ms * 0.001 * sr) + 4; };
        preDelay.resize (samples (45.0));
        for (size_t c = 0; c < 2; ++c)
            for (size_t i = 0; i < 4; ++i)
                diffusers[c][i].resize (samples (diffusionMs[i] * (c == 0 ? 1.0 : 1.13)));
        for (size_t i = 0; i < N; ++i)
            lines[i].resize (samples (lineMs[i] * 1.4 + 2.0));
        shifter.resize (samples (shiftWindowMs + 2.0));
        wetGain.reset (sr, 0.08);
        inGain.reset (sr, 0.05);
        reset();
    }

    void reset()
    {
        preDelay.clear();
        for (auto& c : diffusers) for (auto& d : c) d.clear();
        for (auto& l : lines) l.clear();
        shifter.clear();
        damp = {};
        low = {};
        lfo = 0.0;
        shiftPhase = 0.0;
        shiftTone = shiftOut = inputLow = 0.0f;
        wetGain.setCurrentAndTargetValue (0.0f);
        inGain.setCurrentAndTargetValue (0.0f);
    }

    // decay, tone e shimmer: 0..1. active = o pedal esta ligado no modo cloud.
    void process (float* left, float* right, int num, bool active,
                  float mix, float decay, float tone, float shimmer, int voiceIndex = cloud)
    {
        // linhas, cauda minima/maxima (s), pre-delay (ms), difusao, balanco, brilho, volume
        static constexpr Voicing voicings[] = {
            { 1.0,  1.5, 24.0, 40.0, 0.62f, 0.0009,  1800.0, 1.0f },
            { 1.38, 2.0, 22.0, 18.0, 0.55f, 0.00035, 1500.0, 1.0f },
            { 0.52, 0.8, 12.0,  0.0, 0.72f, 0.0002,  3000.0, 0.8f } };
        const auto& v = voicings[juce::jlimit (0, 2, voiceIndex)];
        inGain.setTargetValue (active ? 1.0f : 0.0f);
        if (active) // desligado: mantem o volume da cauda que ficou
            wetGain.setTargetValue (mix * 1.2f * v.gain);

        const double seconds = v.shortest * std::pow (v.longest / v.shortest, (double) decay);
        std::array<float, N> feedback {};
        for (size_t i = 0; i < N; ++i)
            feedback[i] = (float) std::pow (10.0, -3.0 * lineMs[i] * v.scale * 0.001 / seconds);
        auto onePole = [this] (double hz) { return (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * hz / sr)); };
        const float highCut = onePole (v.bright * std::pow (7.0, (double) tone));
        const float lowCut  = onePole (25.0);    // na realimentacao: so tira o grave sub
        const float inputCut = onePole (180.0); // na entrada: tira o embolo dos graves
        const float shimmerCut = onePole (4500.0);
        const float window = (float) (shiftWindowMs * 0.001 * sr);
        // cauda longa acumula mais energia: o shimmer entra proporcionalmente menor
        const float shimmerGain = shimmer * 0.9f * std::sqrt (1.0f - feedback[3] * feedback[3]);

        for (int s = 0; s < num; ++s)
        {
            const float input = inGain.getNextValue();
            const float dryL = left[s], dryR = right != nullptr ? right[s] : left[s];

            preDelay.push ((dryL + dryR) * 0.5f * input);
            float delayed = preDelay.read ((float) (v.preDelayMs * 0.001 * sr));
            inputLow += inputCut * (delayed - inputLow);
            delayed -= inputLow;
            float a = delayed + shiftOut * shimmerGain, b = a;
            for (size_t i = 0; i < 4; ++i)
            {
                a = allpass (diffusers[0][i], a, (float) (diffusionMs[i] * 0.001 * sr), v.diffusion);
                b = allpass (diffusers[1][i], b, (float) (diffusionMs[i] * 1.13 * 0.001 * sr), v.diffusion);
            }

            lfo += juce::MathConstants<double>::twoPi * 0.37 / sr;
            if (lfo > juce::MathConstants<double>::twoPi * 100.0)
                lfo -= juce::MathConstants<double>::twoPi * 100.0;

            std::array<float, N> out {};
            float sum = 0.0f;
            for (size_t i = 0; i < N; ++i)
            {
                const float wobble = (float) (std::sin (lfo * (1.0 + 0.11 * (double) i) + (double) i) * v.wobble * sr);
                const float x = lines[i].read ((float) (lineMs[i] * v.scale * 0.001 * sr) + wobble);
                damp[i] += highCut * (x - damp[i]);
                low[i] += lowCut * (damp[i] - low[i]);
                out[i] = damp[i] - low[i];
                sum += out[i];
            }
            // matriz de Householder: espalha a energia entre as linhas sem ganho
            const float spread = sum * (2.0f / (float) N);
            for (size_t i = 0; i < N; ++i)
                lines[i].push ((i % 2 == 0 ? a : b) * 0.35f + (out[i] - spread) * feedback[i]);

            const float wetL = (out[0] - out[2] + out[4] - out[6]) * 0.6f;
            const float wetR = (out[1] - out[3] + out[5] - out[7]) * 0.6f;

            // shimmer: duas cabecas lendo ao dobro da velocidade (uma oitava acima)
            shiftTone += shimmerCut * ((wetL + wetR) * 0.5f - shiftTone);
            shifter.push (shiftTone);
            shiftPhase += 1.0 / window;
            if (shiftPhase >= 1.0)
                shiftPhase -= 1.0;
            float shifted = 0.0f;
            for (int head = 0; head < 2; ++head)
            {
                const double p = std::fmod (shiftPhase + 0.5 * head, 1.0);
                const double fade = std::sin (juce::MathConstants<double>::pi * p);
                shifted += shifter.read ((float) ((1.0 - p) * window) + 1.0f) * (float) (fade * fade);
            }
            shiftOut = std::tanh (shifted); // limita para nunca disparar

            const float level = wetGain.getNextValue();
            left[s] += wetL * level;
            if (right != nullptr)
                right[s] += wetR * level;
        }
    }

private:
    struct Line
    {
        std::vector<float> data;
        size_t write = 0;
        void resize (int size) { data.assign ((size_t) size, 0.0f); write = 0; }
        void clear() { std::fill (data.begin(), data.end(), 0.0f); }
        void push (float v) { data[write] = v; if (++write == data.size()) write = 0; }
        float read (float delay) const // 1 = a ultima amostra gravada
        {
            const float size = (float) data.size();
            float position = (float) write - juce::jlimit (1.0f, size - 2.0f, delay);
            if (position < 0.0f)
                position += size;
            auto i = (size_t) position;
            const float frac = position - (float) i;
            if (i >= data.size())
                i = 0;
            const size_t j = i + 1 == data.size() ? 0 : i + 1;
            return data[i] + (data[j] - data[i]) * frac;
        }
    };

    struct Voicing { double scale, shortest, longest, preDelayMs; float diffusion; double wobble, bright; float gain; };

    static float allpass (Line& line, float x, float delay, float amount)
    {
        const float old = line.read (delay);
        const float v = x + old * amount;
        line.push (v);
        return old - v * amount;
    }

    static constexpr size_t N = 8;
    static constexpr double lineMs[N] = { 41.3, 53.9, 67.1, 79.7, 89.3, 101.9, 113.1, 127.7 };
    static constexpr double diffusionMs[4] = { 4.7, 7.9, 12.3, 18.1 };
    static constexpr double shiftWindowMs = 90.0;

    double sr = 48000.0, lfo = 0.0, shiftPhase = 0.0;
    float shiftTone = 0.0f, shiftOut = 0.0f, inputLow = 0.0f;
    Line preDelay, shifter;
    std::array<std::array<Line, 4>, 2> diffusers;
    std::array<Line, N> lines;
    std::array<float, N> damp {}, low {};
    juce::SmoothedValue<float> wetGain, inGain;
};
