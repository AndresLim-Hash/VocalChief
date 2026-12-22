// F0 de los datos de entrenamiento de voz con el mismo detector que el plugin (PoC-1).
// Uso: VcF0Export <carpeta con index.csv>. Lee <archivo>.s16 (44,1 kHz mono) y escribe <archivo>.f0: float32 cada 256
// muestras, 0 = sin tono. La trama i corresponde a la muestra i*256 (se usa la trama del detector con el centro más cercano).
#include "../../src/core/analysis/PitchTracker.h"

#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

namespace fs = std::filesystem;

int main (int argc, char** argv)
{
    if (argc < 2)
    {
        std::printf ("Uso: VcF0Export <carpeta>\n");
        return 1;
    }
    const fs::path dir (argv[1]);
    std::ifstream idx (dir / "index.csv");
    std::string line;
    std::getline (idx, line);
    std::vector<std::string> names;
    while (std::getline (idx, line))
        if (! line.empty())
            names.push_back (line.substr (0, line.find (',')));
    idx.close(); // si queda abierto, Windows impide que prepare.py lo actualice

    std::atomic<size_t> next { 0 }, done { 0 }, failed { 0 };
    auto work = [&] {
        for (size_t i; (i = next++) < names.size();)
        {
            const fs::path in = dir / (names[i] + ".s16"), out = dir / (names[i] + ".f0");
            std::error_code ec;
            const auto bytes = fs::file_size (in, ec);
            if (ec)
            {
                ++failed;
                continue;
            }
            const size_t n = (size_t) bytes / 2, frames = n / 256 + 1;
            if (fs::exists (out, ec) && fs::file_size (out, ec) == frames * 4)
            {
                ++done;
                continue;
            }
            std::vector<int16_t> s (n);
            std::ifstream (in, std::ios::binary).read ((char*) s.data(), (std::streamsize) (n * 2));
            std::vector<float> x (n + 8192, 0.0f), f0 (frames, 0.0f), dist (frames, 1.0e9f);
            for (size_t k = 0; k < n; ++k)
                x[k] = (float) s[k] / 32768.0f;
            vc::PitchTracker t;
            t.prepare (44100.0, 60.0f, vc::PitchMethod::Voted, 1400.0f);
            size_t pos = 0;
            while (pos < x.size())
            {
                const int c = (int) std::min<size_t> ((size_t) t.samplesUntilFrame(), x.size() - pos);
                const bool fr = t.push (x.data() + pos, c);
                pos += (size_t) c;
                if (! fr)
                    continue;
                const auto& f = t.frame();
                const long long j = std::llround ((double) f.centre / 256.0);
                if (j < 0 || j >= (long long) frames)
                    continue;
                const float d = std::abs ((float) ((double) f.centre - (double) j * 256.0));
                if (d < dist[(size_t) j])
                {
                    dist[(size_t) j] = d;
                    f0[(size_t) j] = f.voiced ? f.f0 : 0.0f;
                }
            }
            std::ofstream (out, std::ios::binary).write ((const char*) f0.data(), (std::streamsize) (frames * 4));
            ++done;
        }
    };
    std::vector<std::thread> pool;
    for (unsigned k = 0; k < std::max (1u, std::thread::hardware_concurrency() * 3 / 4); ++k)
        pool.emplace_back (work);
    for (auto& t : pool)
        t.join();
    std::printf ("F0: %zu de %zu archivos, %zu sin audio.\n", done.load(), names.size(), failed.load());
    return failed.load() == 0 ? 0 : 2;
}
