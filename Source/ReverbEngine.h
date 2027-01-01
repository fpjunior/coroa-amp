#pragma once
#include "CloudReverb.h"

// Room, hall, plate e cloud. Como no delay, o processador troca de motor a cada cena
// ou preset para a cauda antiga terminar do jeito que estava.
class ReverbEngine
{
public:
    enum Type { room, cloud, hall, plate }; // mesma ordem do parametro reverbType

    struct Settings
    {
        bool on = false;
        int type = room;
        float mix = 0.0f, size = 0.5f, tone = 0.55f, shimmer = 0.3f, duck = 0.0f; // 0..1
        float preDelayMs = 0.0f;
    };

    void prepare (double sampleRate, int maxBlock)
    {
        sr = sampleRate;
        roomVerb.setSampleRate (sr);
        tank.prepare (sr);
        scratch.setSize (2, maxBlock);
        cloudWet.setSize (2, maxBlock);
        feed.reset (sr, 0.015);
        preBuffer.setSize (2, (int) (sr * 0.25) + 4);
        clear();
    }

    void clear()
    {
        roomVerb.reset();
        tank.reset();
        feed.setCurrentAndTargetValue (0.0f);
        preBuffer.clear();
        preWrite = 0;
        fresh = true;
        quiet = 0;
        asleep = false;
        roomIdle = tankQuiet = 0;
    }

    Settings settings;

    void process (const float* inL, const float* inR, float* outL, float* outR, int num, bool fed, const float* guitar)
    {
        const auto& s = settings;
        // cauda acabou e o reverb esta desligado (ou sem guitarra): nao processa
        if ((! fed || ! s.on) && quiet > (int) (2.0 * sr))
        {
            asleep = true;
            return;
        }
        if (asleep) // religado: sem som velho no pre-delay
        {
            preBuffer.clear();
            asleep = false;
            quiet = 0;
        }
        if (fresh)
        {
            feed.setCurrentAndTargetValue (fed ? 1.0f : 0.0f);
            fresh = false;
        }
        feed.setTargetValue (fed ? 1.0f : 0.0f);

        auto* l = scratch.getWritePointer (0);
        auto* r = scratch.getWritePointer (1);
        float loudest = 0.0f;
        const int preSize = preBuffer.getNumSamples();
        const int pre = juce::jlimit (0, preSize - 1, (int) (s.preDelayMs * 0.001 * sr));
        auto* pl = preBuffer.getWritePointer (0);
        auto* pr = preBuffer.getWritePointer (1);
        for (int i = 0; i < num; ++i)
        {
            const float in = feed.getNextValue();
            pl[preWrite] = inL[i] * in;
            pr[preWrite] = inR[i] * in;
            const int read = (preWrite - pre + preSize) % preSize;
            l[i] = pl[read];
            r[i] = pr[read];
            preWrite = (preWrite + 1) % preSize;
            if (s.on) // desligado, so a cauda conta
                loudest = juce::jmax (loudest, std::abs (inL[i] * in), std::abs (l[i]));
        }

        // cloud: soma no proprio buffer so o som molhado
        for (int c = 0; c < 2; ++c)
            cloudWet.copyFrom (c, 0, scratch, c, 0, num);
        auto* cl = cloudWet.getWritePointer (0);
        auto* cr = cloudWet.getWritePointer (1);
        const int voice = s.type == hall ? CloudReverb::hall : s.type == plate ? CloudReverb::plate : CloudReverb::cloud;
        // cada reverb so roda quando e o escolhido ou ainda tem cauda
        const bool tankFed = fed && s.type != room && s.on;
        if (tankFed)
            tankQuiet = 0;
        if (tankQuiet <= (int) (2.0 * sr))
        {
            tank.process (cl, cr, num, tankFed, s.mix, s.size, s.tone,
                          s.type == cloud ? s.shimmer : 0.0f, voice);
            juce::FloatVectorOperations::subtract (cl, l, num);
            juce::FloatVectorOperations::subtract (cr, r, num);
            const float tail = juce::jmax (cloudWet.getMagnitude (0, 0, num), cloudWet.getMagnitude (1, 0, num));
            tankQuiet = tankFed || tail > 1.0e-5f ? 0 : tankQuiet + num;
        }
        else
        {
            juce::FloatVectorOperations::clear (cl, num);
            juce::FloatVectorOperations::clear (cr, num);
        }

        juce::Reverb::Parameters rv;
        rv.roomSize = 0.45f + s.size * 0.5f;
        rv.damping  = 1.0f - s.tone;
        rv.width    = 1.0f;
        rv.wetLevel = s.type != room || ! s.on ? 0.0f : s.mix * 0.35f;
        rv.dryLevel = 0.0f;
        if (rv.wetLevel > 0.0f)
        {
            if (roomIdle > (int) (0.1 * sr))
                roomVerb.reset();
            roomIdle = 0;
        }
        else
            roomIdle = juce::jmin (roomIdle + num, 1 << 24);
        if (roomIdle <= (int) (0.1 * sr)) // o tempo de baixar o volume sem estalo
        {
            roomVerb.setParameters (rv);
            roomVerb.processStereo (l, r, num);
        }
        else
        {
            juce::FloatVectorOperations::clear (l, num);
            juce::FloatVectorOperations::clear (r, num);
        }

        for (int i = 0; i < num; ++i)
        {
            // FRENTE: enquanto a guitarra toca, o reverb recua; na pausa, a cauda cresce
            const float level = 1.0f - s.duck * 0.85f * juce::jlimit (0.0f, 1.0f, guitar[i] / 0.06f);
            const float wl = l[i] + cl[i], wr = r[i] + cr[i];
            outL[i] += wl * level;
            outR[i] += wr * level;
            loudest = juce::jmax (loudest, std::abs (wl), std::abs (wr));
        }
        quiet = loudest > 1.0e-5f ? 0 : quiet + num;
    }

private:
    juce::Reverb roomVerb;
    CloudReverb tank;
    juce::AudioBuffer<float> scratch, cloudWet, preBuffer;
    juce::SmoothedValue<float> feed;
    double sr = 48000.0;
    bool fresh = true, asleep = false;
    int quiet = 0, preWrite = 0, roomIdle = 0, tankQuiet = 0;
};
