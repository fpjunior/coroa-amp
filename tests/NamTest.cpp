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

    double energy = 0.0;
    std::vector<float> block (256);
    for (int b = 0, n = 0; b < 200; ++b)
    {
        for (auto& s : block) s = 0.2f * std::sin (6.2831853f * 220.0f * (float) n++ / 48000.0f);
        if (! slot.process (block.data(), 256)) return 1;
        for (auto s : block) { if (! std::isfinite (s)) return 1; energy += s * s; }
    }
    std::cout << "captura ok, rms=" << std::sqrt (energy / (200 * 256)) << "\n";
    return energy > 0.0 ? 0 : 1;
}
