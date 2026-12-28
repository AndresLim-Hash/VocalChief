// Etapa 6.4 (RF-VOC-06) y editor (RF-UI-02): datos para calibrar la detección de respiraciones y la confianza de las notas.
//   VcPocNoise aire <lista> <salida>    por trama de cada WAV: altura, nivel, brillo y si es aire para track::breaths() y para BreathDetector (float32)
//   VcPocNoise notas <lista> <salida>   notas detectadas con lo que sirve para juzgarlas (texto)
#include "../../src/core/track/NoteSegmenter.h"
#include "WavRead.h"

#include <cstdio>
#include <fstream>
#include <string>

int main (int argc, char** argv)
{
    if (argc < 4)
        return 1;
    const std::string mode = argv[1];
    std::ifstream in (argv[2]);
    FILE* out = std::fopen (argv[3], mode == "aire" ? "wb" : "w");
    if (out == nullptr)
        return 1;
    std::string path;
    for (int index = 0; std::getline (in, path); ++index)
    {
        std::vector<float> x;
        double sr = 0.0;
        if (! poc::readWavMono (path, x, sr))
        {
            std::printf ("no se lee %s\n", path.c_str());
            continue;
        }
        auto c = vc::track::analyse (x, sr, vc::Register::Grave);
        if (const auto r = vc::track::registerFor (c); r != vc::Register::Grave) c = vc::track::analyse (x, sr, r);
        if (mode == "aire")
        {
            // Brillo: nivel de la primera diferencia frente al de la señal, en 10 ms.
            const int half = (int) (0.005 * sr);
            const float head[6] = { -1.0f, (float) index, (float) c.pitch.size(), (float) c.hop, 0.0f, 0.0f };
            std::fwrite (head, 4, 6, out);
            const auto air = vc::track::breaths (c);
            vc::BreathDetector live;
            live.prepare (1.0 / c.hop);
            for (size_t i = 0; i < c.pitch.size(); ++i)
            {
                const long m = std::lround ((double) i * c.hop * sr);
                double e = 1.0e-12, d = 1.0e-12;
                for (long k = std::max (1L, m - half); k < std::min ((long) x.size(), m + half); ++k)
                {
                    e += x[(size_t) k] * x[(size_t) k];
                    const double q = x[(size_t) k] - x[(size_t) k - 1];
                    d += q * q;
                }
                const float v[6] = { c.pitch[i], c.rms[i], (float) std::sqrt (e / (2.0 * half)), (float) (std::sqrt (d / e) * sr / 6.2832), air[i], live.push (c.pitch[i] > 0.0f, c.rms[i]) ? 1.0f : 0.0f };
                std::fwrite (v, 4, 6, out);
            }
            continue;
        }
        const float tune = vc::track::tuning (c);
        for (const auto& n : vc::track::segment (c))
        {
            double clarity = 0.0, voiced = 0.0, spread = 0.0;
            for (int i = n.first; i <= n.last; ++i)
                if (c.pitch[(size_t) i] > 0.0f)
                {
                    clarity += c.clarity[(size_t) i];
                    spread += std::abs (c.pitch[(size_t) i] - n.centre);
                    ++voiced;
                }
            const double frames = n.last - n.first + 1;
            std::fprintf (out, "%d %.4f %.4f %d %.3f %.3f %.4f %.4f %.4f %.3f\n", index, n.first * c.hop, (n.last + 1) * c.hop, n.midi, n.centre, tune, clarity / voiced, voiced / frames, spread / voiced, vc::track::confidence (c, n, tune));
        }
    }
    std::fclose (out);
    return 0;
}
