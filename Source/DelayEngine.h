#pragma once
#include <juce_dsp/juce_dsp.h>

// Um delay estereo completo. O processador usa mais de um: ao trocar de cena ou
// preset, o antigo para de receber som e termina a cauda com os ajustes dele.
class DelayEngine
{
public:
    enum Type { digital, analog, multiHead, reverse };

    struct Settings
    {
        int type = digital;
        bool mod = false, ping = false, triple = false; // triple = 3 cabecas
        float depth = 0.5f, tone = 0.6f, feedback = 0.38f, level = 0.0f; // 0..1
        float timeL = 18000.0f, timeR = 18000.0f, timeC = 12000.0f;      // amostras
    };

    void prepare (double sampleRate, int maxBlock)
    {
        sr = sampleRate;
        line.setMaximumDelayInSamples ((int) (sr * 2.5));
        line.prepare ({ sr, (juce::uint32) maxBlock, 2 });
        timeL.reset (sr, 0.25);
        timeR.reset (sr, 0.25);
        timeC.reset (sr, 0.25);
        level.reset (sr, 0.02);
        feed.reset (sr, 0.015);
        clear();
    }

    // Esvazia a memoria; os proximos ajustes entram direto, sem deslizar.
    void clear()
    {
        line.reset();
        damp = {};
        toneState = {};
        high = {};
        phase = spin = 0.0;
        fresh = true;
        asleep = false;
        quiet = 0;
        level.setCurrentAndTargetValue (0.0f);
        feed.setCurrentAndTargetValue (0.0f);
    }

    Settings settings;

    // Soma o som repetido em outL/outR. fed = este e o delay que recebe a guitarra.
    void process (const float* inL, const float* inR, float* outL, float* outR, int num, bool fed, bool stereoIn)
    {
        if (! fed && quiet > (int) (3.0 * sr)) // cauda acabou
            return;
        const auto& s = settings;
        // delay desligado: nao gasta processador nem guarda repeticoes
        if (s.level <= 0.0f && level.getCurrentValue() == 0.0f && ! level.isSmoothing())
        {
            asleep = true;
            return;
        }
        if (asleep) // religado: comeca com a fita vazia
            clear();
        if (fresh)
        {
            timeL.setCurrentAndTargetValue (s.timeL);
            timeR.setCurrentAndTargetValue (s.timeR);
            timeC.setCurrentAndTargetValue (s.timeC);
            feed.setCurrentAndTargetValue (fed ? 1.0f : 0.0f);
            fresh = false;
        }
        timeL.setTargetValue (s.timeL);
        timeR.setTargetValue (s.timeR);
        timeC.setTargetValue (s.timeC);
        level.setTargetValue (s.level);
        feed.setTargetValue (fed ? 1.0f : 0.0f);

        const bool isAnalog = s.type == analog, multi = s.type == multiHead, backwards = s.type == reverse;
        auto coefficient = [this] (double hz)
        {
            return (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * juce::jmin (hz, 0.45 * sr) / sr));
        };
        // analogico: cada volta escurece um pouco (BBD). Os outros repetem fieis:
        // o TONE age so na saida, sem acumular.
        const float top = isAnalog ? coefficient (900.0 * std::pow (6.0, (double) s.tone))
                                   : coefficient (2000.0 * std::pow (10.0, (double) s.tone));
        const float lowCut = coefficient (55.0);
        const double wobbleHz = s.mod ? 0.7 : 1.1;
        const float wobble = (float) ((s.mod ? 0.0064 * s.depth : isAnalog ? 0.0003 : 0.0) * sr);
        constexpr double twoPi = juce::MathConstants<double>::twoPi;

        for (int i = 0; i < num; ++i)
        {
            const float tl = timeL.getNextValue(), tr = timeR.getNextValue(), tc = timeC.getNextValue();
            spin += wobbleHz / sr;
            spin -= std::floor (spin);
            const float moveL = wobble * (float) std::sin (twoPi * spin);
            const float moveR = wobble * (float) std::cos (twoPi * spin);
            float wetL, wetR, again0 = 0.0f, again1 = 0.0f; // again = o que volta no multi head
            if (backwards)
            {
                // duas cabecas lendo para tras, uma entra enquanto a outra sai
                const float length = juce::jlimit (64.0f, (float) (1.2 * sr), tl);
                phase += 1.0 / length;
                phase -= std::floor (phase);
                const double other = phase < 0.5 ? phase + 0.5 : phase - 0.5;
                const float a = (float) std::sin (juce::MathConstants<double>::pi * phase);
                const float b = (float) std::sin (juce::MathConstants<double>::pi * other);
                auto read = [&] (int c, double p, float move, bool last)
                {
                    const float delay = juce::jmax (1.0f, (float) (2.0 * p * length) + move + wobble);
                    return line.popSample (c, delay, last);
                };
                wetL = a * a * read (0, phase, moveL, false);
                wetL += b * b * read (0, other, moveL, true);
                wetR = a * a * read (1, phase, moveR, false);
                wetR += b * b * read (1, other, moveR, true);
            }
            else if (multi)
            {
                // duas cabecas na MESMA fita: cada uma toca a sua nota, num lado;
                // so a mais longa realimenta, entao o desenho ritmico se repete limpo
                const float longest = s.triple ? juce::jmax (tl, tr, tc) : juce::jmax (tl, tr);
                const float a0 = line.popSample (0, tl + moveL, false), b0 = line.popSample (0, tr + moveL, false);
                const float a1 = line.popSample (1, tl + moveL, false), b1 = line.popSample (1, tr + moveL, false);
                // terceira cabeca, no meio
                const float centre = s.triple ? 0.9f * (line.popSample (0, tc + moveL, false) + line.popSample (1, tc + moveL, false)) : 0.0f;
                again0 = line.popSample (0, longest + moveL, true);
                again1 = line.popSample (1, longest + moveL, true);
                // PING: a cada volta o desenho troca de lado
                wetL = 1.3f * (a0 + b1) + centre;
                wetR = 1.3f * (b0 + a1) + centre;
            }
            else
            {
                wetL = line.popSample (0, tl + moveL);
                wetR = line.popSample (1, tr + moveR);
            }

            auto shape = [&] (float x, size_t c)
            {
                if (! isAnalog)
                {
                    toneState[c] += top * (x - toneState[c]);
                    return toneState[c];
                }
                damp[c] += top * (x - damp[c]);
                high[c] += lowCut * (damp[c] - high[c]);
                return std::tanh (1.15f * (damp[c] - high[c])) / 1.15f;
            };
            const float heardL = shape (wetL, 0), heardR = shape (wetR, 1);
            const float loopL = isAnalog ? heardL : wetL, loopR = isAnalog ? heardR : wetR;

            const float in = feed.getNextValue();
            const float l = inL[i] * in, r = inR[i] * in;
            if (multi)
            {
                const float mono = stereoIn ? 0.5f * (l + r) : l;
                line.pushSample (0, mono + (s.ping ? again1 : again0) * s.feedback);
                line.pushSample (1, s.ping ? again0 * s.feedback : 0.0f);
            }
            else if (backwards) // PING cruza as repeticoes
            {
                line.pushSample (0, l + (s.ping ? loopR : loopL) * s.feedback);
                line.pushSample (1, r + (s.ping ? loopL : loopR) * s.feedback);
            }
            else // ping pong: entra na esquerda e as repeticoes cruzam de lado
            {
                line.pushSample (0, (s.ping && stereoIn ? 0.5f * (l + r) : l) + (s.ping ? loopR : loopL) * s.feedback);
                line.pushSample (1, s.ping ? loopL : r + loopR * s.feedback);
            }
            const float gain = level.getNextValue();
            outL[i] += heardL * gain;
            outR[i] += heardR * gain;
            quiet = std::abs (wetL) + std::abs (wetR) + std::abs (l) + std::abs (r) > 1.0e-5f ? 0 : quiet + 1;
        }
    }

private:
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> line;
    juce::SmoothedValue<float> timeL, timeR, timeC, level, feed;
    std::array<float, 2> damp {}, toneState {}, high {};
    double sr = 48000.0, phase = 0.0, spin = 0.0;
    bool fresh = true, asleep = false;
    int quiet = 0;
};
