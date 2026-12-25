// Lectura mínima de WAV (PCM 16/24/32 bits y float 32), mezclado a mono.
#pragma once

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace poc
{
inline bool readWavMono (const std::string& path, std::vector<float>& out, double& sampleRate)
{
    FILE* f = std::fopen (path.c_str(), "rb");
    if (f == nullptr)
        return false;
    std::vector<unsigned char> d;
    unsigned char tmp[1 << 16];
    size_t n;
    while ((n = std::fread (tmp, 1, sizeof (tmp), f)) > 0)
        d.insert (d.end(), tmp, tmp + n);
    std::fclose (f);
    if (d.size() < 12 || std::memcmp (d.data(), "RIFF", 4) != 0 || std::memcmp (d.data() + 8, "WAVE", 4) != 0)
        return false;
    auto u16 = [&] (size_t p) { return (uint32_t) d[p] | ((uint32_t) d[p + 1] << 8); };
    auto u32 = [&] (size_t p) { return u16 (p) | (u16 (p + 2) << 16); };
    int format = 0, channels = 0, bits = 0;
    size_t pos = 12, dataPos = 0, dataLen = 0;
    while (pos + 8 <= d.size())
    {
        const uint32_t len = u32 (pos + 4);
        if (std::memcmp (d.data() + pos, "fmt ", 4) == 0)
        {
            format = (int) u16 (pos + 8);
            channels = (int) u16 (pos + 10);
            sampleRate = (double) u32 (pos + 12);
            bits = (int) u16 (pos + 22);
            if (format == 0xFFFE && len >= 26)
                format = (int) u16 (pos + 32); // WAVE_FORMAT_EXTENSIBLE: subformato
        }
        else if (std::memcmp (d.data() + pos, "data", 4) == 0)
        {
            dataPos = pos + 8;
            dataLen = std::min<size_t> (len, d.size() - dataPos);
            break;
        }
        pos += 8 + len + (len & 1);
    }
    if (dataPos == 0 || channels <= 0 || (format != 1 && format != 3))
        return false;
    const int bytes = bits / 8;
    const size_t frames = dataLen / (size_t) (bytes * channels);
    out.assign (frames, 0.0f);
    for (size_t i = 0; i < frames; ++i)
    {
        float s = 0.0f;
        for (int c = 0; c < channels; ++c)
        {
            const size_t p = dataPos + (i * (size_t) channels + (size_t) c) * (size_t) bytes;
            float v = 0.0f;
            if (format == 3 && bits == 32)
                std::memcpy (&v, d.data() + p, 4);
            else if (bits == 16)
                v = (float) (int16_t) u16 (p) / 32768.0f;
            else if (bits == 24)
                v = (float) ((int32_t) ((d[p] << 8) | (d[p + 1] << 16) | (d[p + 2] << 24)) >> 8) / 8388608.0f;
            else if (bits == 32)
                v = (float) (int32_t) u32 (p) / 2147483648.0f;
            s += v;
        }
        out[i] = s / (float) channels;
    }
    return true;
}
}
