#pragma once
#include "CloudReverb.h"

// Room + cloud juntos. Como no delay, o processador troca de motor a cada cena
// ou preset para a cauda antiga terminar do jeito que estava.
class ReverbEngine
{
public:
    struct Settings
    {
        bool on = false, useCloud = false;
        float mix = 0.0f, size = 0.5f, tone = 0.55f, shimmer = 0.3f; // 0..1
    };

    void prepare (double sampleRate, int maxBlock)
    {
        sr = sampleRate;
        room.setSampleRate (sr);
        cloud.prepare (sr);
        scratch.setSize (2, maxBlock);
        cloudWet.setSize (2, maxBlock);
        feed.reset (sr, 0.015);
        clear();
    }

    void clear()
    {
        room.reset();
        cloud.reset();
        feed.setCurrentAndTargetValue (0.0f);
        fresh = true;
        quiet = 0;
    }

    Settings settings;

    void process (const float* inL, const float* inR, float* outL, float* outR, int num, bool fed)
    {
        if (! fed && quiet > (int) (2.0 * sr))
            return;
        const auto& s = settings;
        if (fresh)
        {
            feed.setCurrentAndTargetValue (fed ? 1.0f : 0.0f);
            fresh = false;
        }
        feed.setTargetValue (fed ? 1.0f : 0.0f);

        auto* l = scratch.getWritePointer (0);
        auto* r = scratch.getWritePointer (1);
        float loudest = 0.0f;
        for (int i = 0; i < num; ++i)
        {
            const float in = feed.getNextValue();
            l[i] = inL[i] * in;
            r[i] = inR[i] * in;
            loudest = juce::jmax (loudest, std::abs (l[i]));
        }

        // cloud: soma no proprio buffer so o som molhado
        for (int c = 0; c < 2; ++c)
            cloudWet.copyFrom (c, 0, scratch, c, 0, num);
        auto* cl = cloudWet.getWritePointer (0);
        auto* cr = cloudWet.getWritePointer (1);
        cloud.process (cl, cr, num, fed && s.useCloud && s.on, s.mix, s.size, s.tone, s.shimmer);
        juce::FloatVectorOperations::subtract (cl, l, num);
        juce::FloatVectorOperations::subtract (cr, r, num);

        juce::Reverb::Parameters rv;
        rv.roomSize = 0.45f + s.size * 0.5f;
        rv.damping  = 1.0f - s.tone;
        rv.width    = 1.0f;
        rv.wetLevel = s.useCloud || ! s.on ? 0.0f : s.mix * 0.35f;
        rv.dryLevel = 0.0f;
        room.setParameters (rv);
        room.processStereo (l, r, num);

        for (int i = 0; i < num; ++i)
        {
            const float wl = l[i] + cl[i], wr = r[i] + cr[i];
            outL[i] += wl;
            outR[i] += wr;
            loudest = juce::jmax (loudest, std::abs (wl), std::abs (wr));
        }
        quiet = loudest > 1.0e-5f ? 0 : quiet + num;
    }

private:
    juce::Reverb room;
    CloudReverb cloud;
    juce::AudioBuffer<float> scratch, cloudWet;
    juce::SmoothedValue<float> feed;
    double sr = 48000.0;
    bool fresh = true;
    int quiet = 0;
};
