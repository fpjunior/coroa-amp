#pragma once
#include <juce_audio_basics/juce_audio_basics.h>

// Swell automatico: a cada nota nova o volume volta a zero e sobe aos poucos,
// como um pedal de volume. Notas tocadas em cima de outra nao reiniciam (senao
// o volume fica pulsando como um tremolo). Detecta o ataque no sinal limpo da guitarra e
// entrega o ganho a aplicar, amostra por amostra.
class Swell
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        reset();
    }

    void reset()
    {
        fast = peak = floor = 0.0f;
        low = 0;
        armed = false;
        position = 0.0;
        gain = 1.0f;
    }

    void process (const float* guitar, float* gains, int num, bool on, float riseMs)
    {
        auto coefficient = [this] (double ms) { return (float) (1.0 - std::exp (-1.0 / (ms * 0.001 * sr))); };
        const float release = (float) std::exp (-1.0 / (0.030 * sr));
        const float hang = (float) std::exp (-1.0 / (1.500 * sr)); // memoria da nota que soa
        const float down = coefficient (3.0), bypass = coefficient (8.0);
        const double step = 1.0 / (juce::jmax (50.0f, riseMs) * 0.001 * sr);

        for (int i = 0; i < num; ++i)
        {
            fast = juce::jmax (std::abs (guitar[i]), fast * release);
            // So reinicia numa palhetada depois de um respiro: a nota anterior teve
            // de cair bastante. Notas por cima de outras (e o batimento entre
            // cordas) nao reiniciam, senao o volume fica pulsando.
            peak = juce::jmax (fast, peak * hang);
            low = fast < 0.45f * peak ? low + 1 : 0;
            if (low > (int) (0.02 * sr) && ! armed)
            {
                armed = true;
                floor = fast;
            }
            if (armed)
            {
                floor = juce::jmin (floor, fast);
                if (fast > 0.012f && fast > floor * 2.5f)
                {
                    if (position >= 0.99)
                        position = 0.0;
                    armed = false;
                    peak = fast;
                }
            }

            if (fast < 0.004f) // silencio: a proxima nota comeca do zero
            {
                position = 0.0;
                peak = 0.0f;
                armed = false;
            }
            else
                position = juce::jmin (1.0, position + step);

            const float target = on ? (float) (position * position) : 1.0f;
            if (! on)
                gain += bypass * (target - gain);
            else if (target < gain)
                gain += down * (target - gain); // desce rapido, sem estalo
            else
                gain = target;
            gains[i] = gain;
        }
    }

private:
    double sr = 48000.0, position = 0.0;
    float fast = 0.0f, peak = 0.0f, floor = 0.0f, gain = 1.0f;
    int low = 0;
    bool armed = false;
};
