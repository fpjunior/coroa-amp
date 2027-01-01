// Uso: CoroaNamTest arquivo.nam
#include "../Source/NamSlot.h"
#include <iostream>

int main (int argc, char** argv)
{
    if (argc < 2) return 2;
    NamSlot slot;
    slot.prepare (48000.0, 256);
    const auto result = slot.load (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]));
    if (result.failed()) { std::cerr << result.getErrorMessage() << "\n"; return 1; }

    // processa nos dois tamanhos (completa e leve) e mostra o tempo de cada um
    for (const bool lite : { false, true })
    {
        slot.setLite (lite);
        double energy = 0.0;
        std::vector<float> block (256);
        const auto start = juce::Time::getMillisecondCounterHiRes();
        for (int b = 0, n = 0; b < 1000; ++b)
        {
            for (auto& s : block) s = 0.2f * std::sin (6.2831853f * 220.0f * (float) n++ / 48000.0f);
            if (! slot.process (block.data(), 256)) return 1;
            for (auto s : block) { if (! std::isfinite (s)) return 1; energy += s * s; }
        }
        const double spent = juce::Time::getMillisecondCounterHiRes() - start;
        std::cout << "captura ok (" << (lite ? "leve" : "completa") << "), rms=" << std::sqrt (energy / (1000 * 256))
                  << ", " << 100.0 * spent / (1000.0 * 256.0 / 48.0) << "% do tempo real" << std::endl;
        if (! (energy > 0.0)) return 1;
        if (! slot.hasLiteVersion()) break;
    }
    return 0;
}
