// Transpone fragmentos con el HQ de la PoC-4 para compararlos con CLONE (tools/ml/compare_clone.py).
// Uso: VcHqRender <carpeta> <nombre>... Lee <nombre>.s16 y <nombre>.f0 (44,1 kHz, F0 cada 256 muestras) y escribe
// hq_<nombre>_<semitonos>.s16 con la latencia compensada.
#include "../../src/core/voice/HqShifter.h"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

template <typename T>
std::vector<T> readAll (const fs::path& p)
{
    std::vector<T> v ((size_t) fs::file_size (p) / sizeof (T));
    std::ifstream (p, std::ios::binary).read ((char*) v.data(), (std::streamsize) (v.size() * sizeof (T)));
    return v;
}

int main (int argc, char** argv)
{
    if (argc < 3)
    {
        std::printf ("Uso: VcHqRender <carpeta> <nombre>...\n");
        return 1;
    }
    const fs::path dir (argv[1]);
    constexpr int kHop = 256;
    for (int a = 2; a < argc; ++a)
    {
        const std::string name = argv[a];
        const auto in = readAll<int16_t> (dir / (name + ".s16"));
        const auto f0 = readAll<float> (dir / (name + ".f0"));
        const int sets[2][4] = { { -12, -7, -3, 0 }, { 3, 7, 12, 0 } };
        for (int g = 0; g < 2; ++g)
        {
            vc::HqShifter hq;
            hq.prepare (44100.0, vc::HqShifter::Quality::Short);
            for (int v = 0; v < 4; ++v)
                hq.setVoice (v, sets[g][v] != 0, (float) sets[g][v]);
            const size_t lat = (size_t) hq.latencySamples(), total = (in.size() + lat + kHop) / kHop * kHop;
            std::vector<float> x (total, 0.0f);
            for (size_t i = 0; i < in.size(); ++i)
                x[i] = (float) in[i] / 32768.0f;
            std::vector<std::vector<float>> y (4, std::vector<float> (total));
            for (size_t pos = 0; pos < total; pos += kHop)
            {
                if (pos / kHop < f0.size())
                    hq.setF0Hint (f0[pos / kHop]);
                float* outs[4] = { y[0].data() + pos, y[1].data() + pos, y[2].data() + pos, y[3].data() + pos };
                hq.process (x.data() + pos, outs, kHop);
            }
            for (int v = 0; v < 4; ++v)
            {
                if (sets[g][v] == 0)
                    continue;
                std::vector<int16_t> o (in.size());
                for (size_t i = 0; i < o.size(); ++i)
                    o[i] = (int16_t) std::lround (32767.0f * std::clamp (y[(size_t) v][i + lat], -1.0f, 1.0f));
                std::ofstream (dir / ("hq_" + name + "_" + std::to_string (sets[g][v]) + ".s16"), std::ios::binary)
                    .write ((const char*) o.data(), (std::streamsize) (o.size() * 2));
            }
        }
    }
    return 0;
}
