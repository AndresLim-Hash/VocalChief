// Banco de voz cantada sintética con verdad de referencia por muestra (PoC-1/2/3).
// Fuente armónica limitada en banda (-6 dB/oct), formantes de las cinco vocales (Peterson-Barney, escalados para voz
// femenina), vibrato con entrada retardada, jitter y shimmer, ligados con portamento, ataques y caídas, respiración,
// fricativas y silencios. No sustituye a la voz real (Vocadito/Dagstuhl): sirve para medir con verdad exacta.
#pragma once

#include "../../src/core/analysis/Register.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
#include <vector>

namespace poc
{
constexpr double twoPi = 6.283185307179586;

struct Formants
{
    float f[4], b[4];
};

inline Formants vowel (char v, bool female)
{
    static const float table[5][4] = { { 730, 1090, 2440, 3400 },   // a
                                       { 530, 1840, 2480, 3500 },   // e
                                       { 270, 2290, 3010, 3500 },   // i
                                       { 570, 840, 2410, 3400 },    // o
                                       { 300, 870, 2240, 3300 } };  // u
    static const float bw[4] = { 80, 100, 140, 180 };
    const int i = v == 'a' ? 0 : v == 'e' ? 1 : v == 'i' ? 2 : v == 'o' ? 3 : 4;
    Formants F {};
    for (int k = 0; k < 4; ++k)
    {
        F.f[k] = table[i][k] * (female ? 1.17f : 1.0f);
        F.b[k] = bw[k];
    }
    return F;
}

inline double formantGain (const Formants& F, double f)
{
    double g = 1.0;
    for (int k = 0; k < 4; ++k)
    {
        const double fk2 = (double) F.f[k] * F.f[k];
        g *= fk2 / std::sqrt ((fk2 - f * f) * (fk2 - f * f) + (f * F.b[k]) * (f * F.b[k]));
    }
    return g;
}

enum class Kind
{
    Note,
    Fricative,
    Silence
};

struct Event
{
    Kind kind;
    float midi, dur;
    char vowelChar;
    bool legato;
};

struct VoiceType
{
    const char* name;
    int lo, hi;
    bool female;
    vc::Register reg;
};

struct Span
{
    long long start, end, ref; // ref: momento de referencia del cambio (mitad del portamento)
    int note;
    bool legato;
};

struct Rendered
{
    std::vector<float> audio, f0;
    std::vector<uint8_t> voiced, stable;
    std::vector<int16_t> note;
    std::vector<Span> spans;
};

struct SynthOptions
{
    float vibratoCents = 40.0f, vibratoRate = 5.5f, breathDb = -32.0f;
    unsigned seed = 1;
};

inline std::vector<Event> makePhrase (const VoiceType& vt, float seconds, unsigned seed)
{
    std::mt19937 rng (seed);
    std::uniform_real_distribution<float> u (0.0f, 1.0f);
    std::vector<int> pool;
    for (int m = vt.lo; m <= vt.hi; ++m)
    {
        const int pc = m % 12;
        if (pc == 0 || pc == 2 || pc == 4 || pc == 5 || pc == 7 || pc == 9 || pc == 11)
            pool.push_back (m);
    }
    int idx = (int) pool.size() / 2;
    std::vector<Event> ev { { Kind::Silence, 0, 0.25f, 'a', false } };
    float t = 0.25f;
    bool prevNote = false;
    const char vowels[] = "aeiou";
    static const int steps[] = { -3, -2, -1, -1, 1, 1, 2, 3, 0 };
    while (t < seconds)
    {
        const float p = u (rng);
        if (prevNote && p < 0.08f)
        {
            ev.push_back ({ Kind::Fricative, 0, 0.1f, 's', false });
            t += 0.1f;
            prevNote = false;
            continue;
        }
        if (prevNote && p < 0.15f)
        {
            ev.push_back ({ Kind::Silence, 0, 0.15f, 'a', false });
            t += 0.15f;
            prevNote = false;
            continue;
        }
        const int step = u (rng) < 0.06f ? (u (rng) < 0.5f ? -7 : 7) : steps[rng() % 9]; // 7 grados = octava
        idx = std::clamp (idx + step, 0, (int) pool.size() - 1);
        const float r = u (rng);
        const float d = r < 0.1f ? 0.11f : r < 0.35f ? 0.25f : r < 0.6f ? 0.4f : r < 0.85f ? 0.65f : 1.0f;
        const bool legato = prevNote && u (rng) < 0.55f;
        ev.push_back ({ Kind::Note, (float) pool[(size_t) idx], d, vowels[rng() % 5], legato });
        t += d;
        prevNote = true;
    }
    ev.push_back ({ Kind::Silence, 0, 0.3f, 'a', false });
    return ev;
}

inline Rendered render (const std::vector<Event>& ev, const VoiceType& vt, double sr, const SynthOptions& opt)
{
    std::mt19937 rng (opt.seed);
    std::normal_distribution<float> gauss (0.0f, 1.0f);
    std::uniform_real_distribution<float> u (0.0f, 1.0f);

    long long total = 0;
    for (const auto& e : ev)
        total += std::llround (e.dur * sr);
    Rendered R;
    R.audio.assign ((size_t) total, 0.0f);
    R.f0.assign ((size_t) total, 0.0f);
    R.voiced.assign ((size_t) total, 0);
    R.stable.assign ((size_t) total, 0);
    R.note.assign ((size_t) total, -1);

    constexpr int maxH = 256;
    std::vector<double> amp (maxH + 1, 0.0), theta (maxH + 1, 0.0);
    for (auto& t : theta)
        t = u (rng) * twoPi;
    int numH = 0;
    double phase = 0.0, jitter = 0.0, shimmer = 0.0, scale = 0.0;
    double hpState = 0.0, hpPrev = 0.0, fr1 = 0.0, fr1p = 0.0, fr2 = 0.0, fr2p = 0.0;
    const double breathLevel = std::pow (10.0, opt.breathDb / 20.0);
    Formants cur = vowel ('a', vt.female);
    float prevMidi = -1.0f;
    long long pos = 0;

    auto highpass = [] (double x, double& state, double& prev, double a)
    {
        state = a * (state + x - prev);
        prev = x;
        return state;
    };

    for (size_t e = 0; e < ev.size(); ++e)
    {
        const Event& E = ev[e];
        const long long len = std::llround (E.dur * sr);
        const bool nextLegato = e + 1 < ev.size() && ev[e + 1].kind == Kind::Note && ev[e + 1].legato;

        if (E.kind == Kind::Note)
        {
            const Formants from = cur, target = vowel (E.vowelChar, vt.female);
            const double glide = (E.legato && prevMidi > 0.0f) ? 0.06 * sr : 0.0;
            const double attack = E.legato ? 0.0 : 0.03 * sr, release = nextLegato ? 0.0 : 0.04 * sr;
            R.spans.push_back ({ pos, pos + len, pos + (long long) (glide * 0.5), (int) E.midi, E.legato });
            const bool vib = E.dur >= 0.35f;
            const double vibPhase = u (rng) * twoPi;
            for (long long i = 0; i < len; ++i)
            {
                const double tn = (double) i / sr;
                double midi = E.midi;
                if (i < glide)
                {
                    double a = (double) i / glide;
                    a = a * a * (3.0 - 2.0 * a);
                    midi = prevMidi + (E.midi - prevMidi) * a;
                }
                if (vib)
                    midi += opt.vibratoCents / 100.0 * std::clamp ((tn - 0.15) / 0.2, 0.0, 1.0)
                          * std::sin (twoPi * opt.vibratoRate * tn + vibPhase);
                jitter = 0.995 * jitter + 0.005 * 20.0 * gauss (rng);
                shimmer = 0.998 * shimmer + 0.002 * 20.0 * gauss (rng);
                const double f0 = 440.0 * std::pow (2.0, (midi - 69.0) / 12.0) * (1.0 + 0.003 * jitter);

                double env = 1.0;
                if (i < attack)
                    env = (double) i / attack;
                if (release > 0.0 && (double) (len - i) < release)
                    env = std::min (env, (double) (len - i) / release);

                if ((i & 15) == 0)
                {
                    const double a = std::min (1.0, (double) i / (0.05 * sr));
                    for (int k = 0; k < 4; ++k)
                    {
                        cur.f[k] = (float) (from.f[k] + (target.f[k] - from.f[k]) * a);
                        cur.b[k] = target.b[k];
                    }
                    numH = 0;
                    double power = 0.0;
                    for (int k = 1; k <= maxH; ++k)
                    {
                        const double fk = k * f0;
                        if (fk > std::min (8000.0, 0.45 * sr))
                            break;
                        amp[(size_t) k] = formantGain (cur, fk) / k;
                        power += amp[(size_t) k] * amp[(size_t) k];
                        numH = k;
                    }
                    scale = power > 0.0 ? 0.12 / std::sqrt (power * 0.5) : 0.0;
                }
                phase += f0 / sr;
                phase -= std::floor (phase);
                double s = 0.0;
                for (int k = 1; k <= numH; ++k)
                    s += amp[(size_t) k] * std::sin (twoPi * k * phase + theta[(size_t) k]);
                const double breath = highpass (gauss (rng), hpState, hpPrev, 0.82) * breathLevel * 0.12;
                const size_t n = (size_t) (pos + i);
                R.audio[n] = (float) (env * ((1.0 + 0.004 * shimmer) * s * scale + breath));
                R.voiced[n] = env >= 0.2 ? 1 : 0;
                R.f0[n] = R.voiced[n] ? (float) f0 : 0.0f;
                const bool settled = i >= (long long) glide && env >= 0.5;
                R.note[n] = settled ? (int16_t) E.midi : (int16_t) -1;
                R.stable[n] = settled && tn >= 0.08 && i >= (long long) (glide + 0.04 * sr)
                                && (double) (len - i) > release + 0.03 * sr ? 1 : 0;
            }
            prevMidi = E.midi;
        }
        else if (E.kind == Kind::Fricative)
        {
            for (long long i = 0; i < len; ++i)
            {
                double env = std::min (1.0, (double) i / (0.015 * sr));
                env = std::min (env, (double) (len - i) / (0.025 * sr));
                const double x = highpass (highpass (gauss (rng), fr1, fr1p, 0.6), fr2, fr2p, 0.6);
                R.audio[(size_t) (pos + i)] = (float) (env * 0.04 * x);
            }
            prevMidi = -1.0f;
        }
        else
        {
            for (long long i = 0; i < len; ++i)
                R.audio[(size_t) (pos + i)] = 1.0e-4f * gauss (rng);
            prevMidi = -1.0f;
        }
        pos += len;
    }
    return R;
}
}
