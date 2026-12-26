#pragma once
#include <juce_audio_basics/juce_audio_basics.h>

// Compressor de pedal (antes do drive): SUSTAIN aumenta a compressao,
// ATTACK deixa a palhetada passar, BLEND mistura o som sem compressao.
class Compressor
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        reset();
    }

    void reset()
    {
        envelope = reductionDb = 0.0f;
        amount = 0.0f;
    }

    // sustain e blend: 0..1
    void process (float* x, float* right, int num, bool on, float sustain, float attackMs, float levelDb, float blend)
    {
        if (! on && amount < 1.0e-4f)
        {
            amount = envelope = reductionDb = 0.0f;
            return;
        }
        auto coefficient = [this] (double ms) { return (float) (1.0 - std::exp (-1.0 / (ms * 0.001 * sr))); };
        const float fall = (float) std::exp (-1.0 / (0.020 * sr));
        const float attack = coefficient (attackMs), release = coefficient (180.0), fade = coefficient (8.0);
        const float threshold = -14.0f - sustain * 32.0f;    // -14 a -46 dB
        const float slope = 1.0f - 1.0f / (2.0f + sustain * 8.0f); // 2:1 a 10:1
        // compensa o que a compressao tira (referencia: guitarra em -12 dB)
        const float makeup = juce::jmax (0.0f, -12.0f - threshold) * slope * 0.8f + levelDb;

        for (int i = 0; i < num; ++i)
        {
            const float peak = right != nullptr ? juce::jmax (std::abs (x[i]), std::abs (right[i])) : std::abs (x[i]);
            envelope = juce::jmax (peak, envelope * fall);
            const float over = juce::Decibels::gainToDecibels (envelope) - threshold;
            const float target = over > 0.0f ? over * slope : 0.0f;
            reductionDb += (target > reductionDb ? attack : release) * (target - reductionDb);
            const float gain = juce::Decibels::decibelsToGain (makeup - reductionDb);
            amount += fade * ((on ? blend : 0.0f) - amount);
            x[i] += (x[i] * gain - x[i]) * amount;
            if (right != nullptr)
                right[i] += (right[i] * gain - right[i]) * amount;
        }
    }

private:
    double sr = 48000.0;
    float envelope = 0.0f, reductionDb = 0.0f, amount = 0.0f;
};
