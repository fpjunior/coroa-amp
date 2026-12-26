#pragma once
#include <juce_audio_basics/juce_audio_basics.h>

// Pedal de modulacoes: chorus, detune, rotary e tremolo. Entrada estereo (ou a
// mesma coisa nos dois canais) e saida estereo.
class Modulation
{
public:
    enum Type { chorus, detune, rotary, tremolo };

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        for (auto& l : lines)
            l.assign ((size_t) (0.08 * sr) + 4, 0.0f);
        amount.reset (sr, 0.03);
        speed.reset (sr, 0.9); // inercia do rotary ao mudar a velocidade
        reset();
    }

    void reset()
    {
        for (auto& l : lines)
            std::fill (l.begin(), l.end(), 0.0f);
        write = 0;
        phase = drumPhase = shift[0] = shift[1] = 0.0;
        low = {};
        current = -1;
        amount.setCurrentAndTargetValue (0.0f);
        speed.setCurrentAndTargetValue (1.0f);
    }

    // rate, depth e mix: 0..1. right pode ser nullptr (saida mono).
    void process (float* left, float* right, int num, bool on, int type, float rate, float depth, float mix)
    {
        amount.setTargetValue (on ? 1.0f : 0.0f);
        if (type != current) // troca de efeito: entra suave
        {
            current = type;
            amount.setCurrentAndTargetValue (0.0f);
            amount.setTargetValue (on ? 1.0f : 0.0f);
        }
        const float hz = type == chorus ? 0.1f * std::pow (50.0f, rate)    // 0,1 a 5 Hz
                       : type == rotary ? 0.7f * std::pow (10.0f, rate)    // lento a rapido
                                        : 1.0f * std::pow (12.0f, rate);   // tremolo: 1 a 12 Hz
        speed.setTargetValue (hz);
        const float crossover = (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * 800.0 / sr));
        constexpr double twoPi = juce::MathConstants<double>::twoPi;

        for (int i = 0; i < num; ++i)
        {
            const float inL = left[i], inR = right != nullptr ? right[i] : left[i];
            lines[0][write] = inL;
            lines[1][write] = inR;
            const float wet = amount.getNextValue();
            const double frequency = speed.getNextValue();
            phase += frequency / sr;
            drumPhase += frequency * 0.83 / sr; // o tambor gira um pouco mais devagar
            phase -= std::floor (phase);
            drumPhase -= std::floor (drumPhase);
            float outL = inL, outR = inR;

            if (type == chorus)
            {
                const float wobble = 1.0f + 5.0f * depth;
                const float a = read (0, ms (13.0f + wobble * (float) std::sin (twoPi * phase)));
                const float b = read (1, ms (13.0f + wobble * (float) std::cos (twoPi * phase)));
                outL += 0.5f * mix * (a - inL);
                outR += 0.5f * mix * (b - inR);
            }
            else if (type == detune)
            {
                const double cents = 4.0 + 26.0 * depth; // esquerda sobe, direita desce
                const float window = ms (45.0f);
                float voice[2];
                for (int c = 0; c < 2; ++c)
                {
                    const double ratio = std::pow (2.0, (c == 0 ? cents : -cents) / 1200.0);
                    shift[c] += (1.0 - ratio) / window;
                    shift[c] -= std::floor (shift[c]);
                    float v = 0.0f;
                    for (int head = 0; head < 2; ++head)
                    {
                        const double p = shift[c] + 0.5 * head - std::floor (shift[c] + 0.5 * head);
                        const double fade = std::sin (juce::MathConstants<double>::pi * p);
                        v += read (c, (float) p * window + 2.0f) * (float) (fade * fade);
                    }
                    voice[c] = v;
                }
                outL += 0.5f * mix * (voice[0] - inL);
                outR += 0.5f * mix * (voice[1] - inR);
            }
            else if (type == rotary)
            {
                // corneta (agudos) e tambor (graves): doppler + volume, um lado oposto ao outro
                float rotor[2];
                for (int c = 0; c < 2; ++c)
                {
                    const double side = c * 0.3;
                    const float horn = (float) std::sin (twoPi * (phase + side));
                    const float drum = (float) std::sin (twoPi * (drumPhase + side));
                    const float moved = read (c, ms (3.0f + 0.9f * depth * horn));
                    const float slow  = read (c, ms (3.0f + 0.35f * depth * drum));
                    low[(size_t) c] += crossover * (slow - low[(size_t) c]);
                    low[(size_t) c + 2] += crossover * (moved - low[(size_t) c + 2]);
                    const float high = moved - low[(size_t) c + 2];
                    rotor[c] = high * (1.0f + 0.55f * depth * horn) + low[(size_t) c] * (1.0f + 0.25f * depth * drum);
                }
                outL += mix * (rotor[0] - inL);
                outR += mix * (rotor[1] - inR);
            }
            else
            {
                const float dip = 0.5f - 0.5f * (float) std::cos (twoPi * phase);
                const float gain = (1.0f - depth * dip) * (1.0f + 0.3f * depth);
                outL *= gain;
                outR *= gain;
            }

            left[i] = inL + (outL - inL) * wet;
            if (right != nullptr)
                right[i] = inR + (outR - inR) * wet;
            if (++write == lines[0].size())
                write = 0;
        }
    }

private:
    float ms (float milliseconds) const { return (float) (milliseconds * 0.001 * sr); }

    float read (int channel, float delay) const // 0 = a amostra que acabou de entrar
    {
        const auto& line = lines[(size_t) channel];
        const float size = (float) line.size();
        float position = (float) write - juce::jlimit (0.0f, size - 2.0f, delay);
        if (position < 0.0f)
            position += size;
        auto i = (size_t) position;
        const float frac = position - (float) i;
        if (i >= line.size())
            i = 0;
        const size_t j = i + 1 == line.size() ? 0 : i + 1;
        return line[i] + (line[j] - line[i]) * frac;
    }

    double sr = 48000.0, phase = 0.0, drumPhase = 0.0;
    double shift[2] { 0.0, 0.0 };
    std::array<std::vector<float>, 2> lines;
    size_t write = 0;
    std::array<float, 4> low {};
    int current = -1;
    juce::SmoothedValue<float> amount, speed;
};
