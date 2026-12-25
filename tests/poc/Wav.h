// Escritura mínima de WAV PCM de 16 bits (entrelazado).
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace poc
{
inline bool writeWav (const std::string& path, const std::vector<float>& interleaved, int channels, int sampleRate)
{
    FILE* f = std::fopen (path.c_str(), "wb");
    if (f == nullptr)
        return false;
    const uint32_t dataBytes = (uint32_t) (interleaved.size() * 2);
    auto u32 = [f] (uint32_t v) { std::fwrite (&v, 4, 1, f); };
    auto u16 = [f] (uint16_t v) { std::fwrite (&v, 2, 1, f); };
    std::fwrite ("RIFF", 1, 4, f);
    u32 (36 + dataBytes);
    std::fwrite ("WAVEfmt ", 1, 8, f);
    u32 (16);
    u16 (1);
    u16 ((uint16_t) channels);
    u32 ((uint32_t) sampleRate);
    u32 ((uint32_t) (sampleRate * channels * 2));
    u16 ((uint16_t) (channels * 2));
    u16 (16);
    std::fwrite ("data", 1, 4, f);
    u32 (dataBytes);
    for (float s : interleaved)
    {
        const auto v = (int16_t) std::lround (std::clamp (s, -1.0f, 1.0f) * 32767.0f);
        std::fwrite (&v, 2, 1, f);
    }
    std::fclose (f);
    return true;
}
}
