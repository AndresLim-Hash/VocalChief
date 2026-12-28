// PoC-5: tonalidad causal por perfiles (RF-AUTO-01/03, RF-PRG-03). Acumula un histograma de clases de altura con
// olvido exponencial (croma del acompañamiento o notas de la voz ponderadas por duración) y lo correlaciona con los
// perfiles de las 24 tonalidades. Histéresis para no oscilar. Sin reservas.
#pragma once

#include "Chord.h"

#include <array>
#include <cmath>

namespace vc::harmony
{
enum class KeyProfile { Krumhansl, Temperley };

struct KeyResult
{
    int tonic = -1; // -1 = sin datos
    bool minor = false;
    float correlation = 0.0f, margin = 0.0f; // margen frente a la segunda tonalidad
};

class KeyEstimator
{
public:
    void prepare (KeyProfile p = KeyProfile::Temperley, float timeConstantSeconds = 12.0f, float hysteresis = 0.03f)
    {
        static constexpr float kMaj[12] = { 6.35f, 2.23f, 3.48f, 2.33f, 4.38f, 4.09f, 2.52f, 5.19f, 2.39f, 3.66f, 2.29f, 2.88f };
        static constexpr float kMin[12] = { 6.33f, 2.68f, 3.52f, 5.38f, 2.60f, 3.53f, 2.54f, 4.75f, 3.98f, 2.69f, 3.34f, 3.17f };
        static constexpr float tMaj[12] = { 0.748f, 0.060f, 0.488f, 0.082f, 0.670f, 0.460f, 0.096f, 0.715f, 0.104f, 0.366f, 0.057f, 0.400f };
        static constexpr float tMin[12] = { 0.712f, 0.084f, 0.474f, 0.618f, 0.049f, 0.460f, 0.105f, 0.747f, 0.404f, 0.067f, 0.133f, 0.330f };
        for (int i = 0; i < 12; ++i)
        {
            maj[(size_t) i] = p == KeyProfile::Krumhansl ? kMaj[i] : tMaj[i];
            minP[(size_t) i] = p == KeyProfile::Krumhansl ? kMin[i] : tMin[i];
        }
        center (maj);
        center (minP);
        tau = timeConstantSeconds;
        hyst = hysteresis;
        reset();
    }

    void reset() noexcept
    {
        hist.fill (0.0f);
        result = {};
    }

    /** Añade `seconds` de evidencia con pesos por clase de altura (p. ej. croma normalizado o una nota). */
    void add (const std::array<float, 12>& w, float seconds) noexcept
    {
        const float d = std::exp (-seconds / tau);
        for (int i = 0; i < 12; ++i)
            hist[(size_t) i] = d * hist[(size_t) i] + seconds * w[(size_t) i];
        update();
    }

    void addNote (int midi, float seconds) noexcept
    {
        std::array<float, 12> w {};
        w[(size_t) pcOf (midi)] = 1.0f;
        add (w, seconds);
    }

    void decay (float seconds) noexcept
    {
        const float d = std::exp (-seconds / tau);
        for (auto& h : hist)
            h *= d;
    }

    const KeyResult& current() const noexcept { return result; }
    /** Parecido (-1 a 1) de lo acumulado con una tonalidad concreta. */
    float score (int tonic, bool minor) const noexcept { return corr (hist, minor ? minP : maj, tonic); }
    const std::array<float, 12>& histogram() const noexcept { return hist; }

private:
    static void center (std::array<float, 12>& v) noexcept
    {
        float m = 0.0f, s = 0.0f;
        for (float x : v)
            m += x;
        m /= 12.0f;
        for (auto& x : v)
        {
            x -= m;
            s += x * x;
        }
        s = std::sqrt (s);
        for (auto& x : v)
            x /= s;
    }

    float corr (const std::array<float, 12>& h, const std::array<float, 12>& prof, int tonic) const noexcept
    {
        float m = 0.0f;
        for (float x : h)
            m += x;
        m /= 12.0f;
        float num = 0.0f, den = 0.0f;
        for (int i = 0; i < 12; ++i)
        {
            const float x = h[(size_t) pcOf (i + tonic)] - m;
            num += x * prof[(size_t) i];
            den += x * x;
        }
        return den > 0.0f ? num / std::sqrt (den) : 0.0f;
    }

    void update() noexcept
    {
        float best = -2.0f, second = -2.0f, cur = -2.0f;
        int bt = -1;
        bool bm = false;
        for (int t = 0; t < 12; ++t)
            for (int m = 0; m < 2; ++m)
            {
                const float c = corr (hist, m ? minP : maj, t);
                if (result.tonic == t && result.minor == (m == 1))
                    cur = c;
                if (c > best)
                {
                    second = best;
                    best = c;
                    bt = t;
                    bm = m == 1;
                }
                else if (c > second)
                    second = c;
            }
        if (bt < 0)
            return;
        // Histéresis: solo se cambia si la nueva supera a la vigente por un margen.
        if (result.tonic < 0 || best > cur + hyst)
        {
            result.tonic = bt;
            result.minor = bm;
            result.correlation = best;
        }
        else
            result.correlation = cur;
        result.margin = best - second;
    }

    std::array<float, 12> maj {}, minP {}, hist {};
    float tau = 12.0f, hyst = 0.03f;
    KeyResult result;
};
}
