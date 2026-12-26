#pragma once
#include <juce_audio_basics/juce_audio_basics.h>

// Swell automatico: a cada palhetada o volume volta a zero e sobe aos poucos,
// como um pedal de volume. Detecta o ataque no sinal limpo da guitarra e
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
        fast = slow = 0.0f;
        position = 0.0;
        gain = 1.0f;
        hold = 0;
    }

    void process (const float* guitar, float* gains, int num, bool on, float riseMs)
    {
        auto coefficient = [this] (double ms) { return (float) (1.0 - std::exp (-1.0 / (ms * 0.001 * sr))); };
        const float release = (float) std::exp (-1.0 / (0.015 * sr));
        const float follow = coefficient (50.0), down = coefficient (3.0), bypass = coefficient (8.0);
        const double step = 1.0 / (juce::jmax (50.0f, riseMs) * 0.001 * sr);

        for (int i = 0; i < num; ++i)
        {
            fast = juce::jmax (std::abs (guitar[i]), fast * release);
            if (hold > 0)
                --hold;
            // ataque = o nivel salta bem acima do que vinha soando
            if (hold == 0 && fast > 0.012f && fast > slow * 1.7f)
            {
                position = 0.0;
                hold = (int) (0.12 * sr);
                slow = fast;
            }
            slow += follow * (fast - slow);

            if (fast < 0.004f) // silencio: a proxima nota comeca do zero
                position = 0.0;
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
    float fast = 0.0f, slow = 0.0f, gain = 1.0f;
    int hold = 0;
};
