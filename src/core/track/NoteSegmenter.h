// PoC-10, modo Pista: notas de una voz grabada, conociendo la pista entera, y curva de transposición hacia otras notas.
// Sin tiempo real: reserva memoria con libertad.
#pragma once

#include "../analysis/Breath.h"
#include "../analysis/PitchTracker.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <functional>
#include <vector>

namespace vc::track
{
struct Contour
{
    double hop = 0.0025;       // segundos entre tramas
    std::vector<float> pitch;  // semitonos MIDI; 0 = sin altura
    std::vector<float> rms;
    std::vector<float> clarity; // seguridad de la altura, 0-1
};

struct Note
{
    int first = 0, last = 0; // tramas, ambas incluidas
    int midi = 60;
    float centre = 60.0f;    // altura cantada (mediana), con su desafinación
    bool operator== (const Note&) const = default;
};

/** Altura cantada (mediana) entre dos tramas, ambas incluidas; 0 si no hay voz. */
inline float centreOf (const Contour& c, int first, int last)
{
    std::vector<float> p;
    for (int i = std::max (0, first); i <= last && i < (int) c.pitch.size(); ++i)
        if (c.pitch[(size_t) i] > 0.0f) p.push_back (c.pitch[(size_t) i]);
    if (p.empty())
        return 0.0f;
    std::nth_element (p.begin(), p.begin() + (long) (p.size() / 2), p.end());
    return p[p.size() / 2];
}

/** Altura de toda la pista, con cada trama en el centro de su ventana. */
inline Contour analyse (const std::vector<float>& x, double sr, Register reg, float gate = 0.00316f,
                        const std::atomic<bool>* cancel = nullptr)
{
    PitchTracker pt;
    pt.prepare (sr, reg, PitchMethod::Voted);
    pt.setGate (gate);
    const int hop = pt.hopSize(), half = pt.windowSize() / 2;
    Contour c;
    c.hop = hop / sr;
    const int frames = (int) (x.size() / (size_t) hop) + 1;
    c.pitch.assign ((size_t) frames, 0.0f);
    c.rms.assign ((size_t) frames, 0.0f);
    c.clarity.assign ((size_t) frames, 0.0f);
    std::vector<float> padded (x);
    padded.resize (x.size() + (size_t) (half + 2 * hop), 0.0f);
    for (size_t pos = 0; pos + (size_t) hop <= padded.size(); pos += (size_t) hop)
    {
        if (cancel != nullptr && cancel->load (std::memory_order_relaxed))
            break;
        pt.push (padded.data() + pos, hop);
        const int i = (int) std::lround (((double) pos + hop - half) / hop);
        if (i < 0 || i >= frames)
            continue;
        const auto& f = pt.frame();
        c.rms[(size_t) i] = f.rms;
        c.clarity[(size_t) i] = f.clarity;
        c.pitch[(size_t) i] = f.voiced && f.f0 > 0.0f ? 69.0f + 12.0f * std::log2 (f.f0 / 440.0f) : 0.0f;
    }
    return c;
}

/** Dónde se respira: 1 en el aire, 0 en lo demás. Hueco sin altura de más de 0,2 s, bastante más débil que lo cantado y sin
    contar lo pegado a las notas, que son consonantes. */
inline std::vector<float> breaths (const Contour& c)
{
    const int n = (int) c.pitch.size();
    std::vector<float> air ((size_t) n, 0.0f), sung;
    for (int i = 0; i < n; ++i)
        if (c.pitch[(size_t) i] > 0.0f) sung.push_back (c.rms[(size_t) i]);
    if (sung.empty())
        return air;
    std::nth_element (sung.begin(), sung.begin() + (long) (sung.size() / 2), sung.end());
    const float most = sung[sung.size() / 2] * std::pow (10.0f, BreathDetector::below / 20.0f);
    const int gap = (int) std::lround (0.2 / c.hop), after = (int) std::lround (0.04 / c.hop), before = (int) std::lround (0.06 / c.hop);
    for (int i = 0; i < n;)
    {
        if (c.pitch[(size_t) i] > 0.0f) { ++i; continue; }
        int e = i;
        while (e < n && c.pitch[(size_t) e] <= 0.0f) ++e;
        if (e - i > gap || i == 0 || e == n)
            for (int k = i == 0 ? 0 : i + after; k < (e == n ? n : e - before); ++k)
                air[(size_t) k] = c.rms[(size_t) k] < most ? 1.0f : 0.0f;
        i = e;
    }
    return air;
}

/** Desafinación global respecto a La = 440, en semitonos (-0,5 a 0,5). */
inline float tuning (const Contour& c)
{
    double re = 0.0, im = 0.0;
    for (float p : c.pitch)
        if (p > 0.0f)
        {
            re += std::cos (6.283185307179586 * p);
            im += std::sin (6.283185307179586 * p);
        }
    return (float) (std::atan2 (im, re) / 6.283185307179586);
}

/** Tesitura que cubre la voz: la más aguda cuyo límite queda por debajo del percentil 5 de lo cantado. */
inline Register registerFor (const Contour& c)
{
    std::vector<float> p;
    for (float v : c.pitch)
        if (v > 0.0f) p.push_back (v);
    if (p.empty())
        return Register::Media;
    std::nth_element (p.begin(), p.begin() + (long) (p.size() / 20), p.end());
    const float low = 440.0f * std::pow (2.0f, (p[p.size() / 20] - 69.0f) / 12.0f);
    return low < registerMinF0 (Register::Media) ? Register::Grave : low < registerMinF0 (Register::Aguda) ? Register::Media : Register::Aguda;
}

/** Notas por Viterbi: cada trama paga la distancia a su nota (al cuadrado, con tope) y cada cambio de nota paga `change`
    (en tramas a un semitono de distancia). Los huecos sin altura de más de 60 ms separan notas. */
inline std::vector<Note> segment (const Contour& c, float change = 24.0f)
{
    constexpr int lowest = 30, states = 66;
    const float tune = tuning (c);
    const int maxGap = (int) std::lround (0.06 / c.hop), n = (int) c.pitch.size();
    std::vector<Note> notes;
    int i = 0;
    while (i < n)
    {
        if (c.pitch[(size_t) i] <= 0.0f) { ++i; continue; }
        std::vector<int> idx;
        for (int j = i, gap = 0; j < n && gap <= maxGap; ++j)
            if (c.pitch[(size_t) j] > 0.0f) { idx.push_back (j); gap = 0; }
            else ++gap;
        std::vector<float> cost (states, 0.0f);
        std::vector<short> from (idx.size() * states);
        for (size_t t = 0; t < idx.size(); ++t)
        {
            const int best = (int) (std::min_element (cost.begin(), cost.end()) - cost.begin());
            const float jump = cost[(size_t) best] + change;
            for (int s = 0; s < states; ++s)
            {
                const bool move = t > 0 && jump < cost[(size_t) s];
                from[t * states + (size_t) s] = (short) (move ? best : s);
                const float d = std::min (1.5f, std::abs (c.pitch[(size_t) idx[t]] - tune - (float) (lowest + s)));
                cost[(size_t) s] = (move ? jump : cost[(size_t) s]) + d * d;
            }
        }
        std::vector<int> path (idx.size());
        int s = (int) (std::min_element (cost.begin(), cost.end()) - cost.begin());
        for (size_t t = idx.size(); t-- > 0;)
        {
            path[t] = s;
            s = from[t * states + (size_t) s];
        }
        for (size_t t = 0; t < idx.size();)
        {
            size_t e = t;
            std::vector<float> p;
            for (; e < idx.size() && path[e] == path[t]; ++e) p.push_back (c.pitch[(size_t) idx[e]]);
            std::nth_element (p.begin(), p.begin() + (long) (p.size() / 2), p.end());
            notes.push_back ({ idx[t], idx[e - 1], lowest + path[t], p[p.size() / 2] });
            t = e;
        }
        i = idx.back() + 1;
    }
    return notes;
}

/** Probabilidad de que una nota esté bien reconocida, 0-1. Regresión ajustada con las notas anotadas a mano de Vocadito (40
    canciones, 2.206 notas): dudan las cortas, las que se mueven mucho y las de altura poco clara. */
inline float confidence (const Contour& c, const Note& a, float tune)
{
    double clear = 0.0, moves = 0.0;
    int count = 0;
    for (int i = std::max (0, a.first); i <= a.last && i < (int) c.pitch.size(); ++i)
        if (const float p = c.pitch[(size_t) i]; p > 0.0f)
        {
            clear += c.clarity[(size_t) i];
            moves += std::abs (p - a.centre);
            ++count;
        }
    if (count == 0)
        return 0.0f;
    const double seconds = std::clamp ((a.last - a.first + 1) * c.hop, 0.02, 0.4);
    const double s = 4.163 + 1.815 * std::log (seconds) + 0.083 * std::abs (a.centre - tune - (float) a.midi) - 0.546 * std::log (1.02 - std::min (1.0, clear / count))
                     - 1.829 * std::min (1.0, moves / count);
    return (float) (1.0 / (1.0 + std::exp (-s)));
}
constexpr float doubtful = 0.6f; // por debajo, conviene revisarla

/** Lo que debe cantar una nota. */
struct Goal
{
    float midi = 60.0f;
    float keep = 1.0f;    // movimiento propio: 1 = el cantado, 0 = plana, 2 = el doble
    float correct = 0.5f; // lleva el centro cantado hacia la nota exacta (0 = conserva la desafinación)
    bool glide = false;   // retocada a mano: si la vecina ligada se cantó a la misma altura, se pasa de una a otra en rampa
};

/** Primera trama de cada nota y el final de la última: los huecos se reparten por la mitad. */
inline std::vector<int> borders (const std::vector<Note>& notes, int frames)
{
    std::vector<int> b { 0 };
    for (size_t k = 1; k < notes.size(); ++k) b.push_back ((notes[k - 1].last + notes[k].first + 1) / 2);
    b.push_back (frames);
    return b;
}

/** Transposición de cada trama para que cada nota cantada pase a su objetivo. Dentro de la nota se conserva el movimiento
    propio; en el paso de una a otra, el recorrido se escala al nuevo intervalo. */
inline std::vector<float> shiftCurve (const Contour& c, const std::vector<Note>& notes, const std::vector<Goal>& goals)
{
    const size_t n = c.pitch.size();
    std::vector<float> curve (n, 0.0f);
    if (notes.empty() || goals.size() != notes.size())
        return curve;
    const float tune = tuning (c);
    auto wanted = [&] (size_t k) {
        const auto& a = notes[k];
        const auto& g = goals[k];
        return g.midi + (1.0f - g.correct) * (a.centre - (float) a.midi) + g.correct * tune;
    };
    const auto border = borders (notes, (int) n);
    for (size_t k = 0; k < notes.size(); ++k)
    {
        const auto& a = notes[k];
        const float keep = goals[k].keep;
        const int half = (int) std::lround (0.04 * std::min (1.0f, keep) / c.hop); // paso entre notas ligadas: hasta 40 ms a cada lado
        for (int i = border[k]; i < border[k + 1]; ++i)
        {
            const float p = c.pitch[(size_t) i];
            float out = wanted (k) + (p > 0.0f ? keep * (p - a.centre) : 0.0f), in = p > 0.0f ? p : a.centre;
            for (int side = -1; side <= 1; side += 2)
            {
                const size_t o = k + (size_t) side;
                if (o >= notes.size() || p <= 0.0f)
                    continue;
                const auto& b = notes[o];
                const int gap = side < 0 ? a.first - b.last : b.first - a.last, dist = side < 0 ? i - a.first : a.last - i;
                const int reach = std::min (half, (a.last - a.first) / 2 + 1);
                if (gap > 2 || dist >= reach)
                    continue;
                if (std::abs (b.centre - a.centre) < 0.3f)
                {
                    if (goals[k].glide || goals[o].glide)
                        out += 0.5f * (1.0f - ((float) std::max (0, dist) + 0.5f) / (float) reach) * ((wanted (o) - b.centre) - (wanted (k) - a.centre));
                    continue;
                }
                // Recorrido hacia la otra nota: 0 en el centro de esta, 1 en el de la otra.
                const float u = (p - a.centre) / (b.centre - a.centre);
                if (u > 0.0f)
                    out = wanted (k) + std::min (u, 1.0f) * (wanted (o) - wanted (k)) + keep * (u > 1.0f ? (u - 1.0f) * (b.centre - a.centre) : 0.0f);
            }
            curve[(size_t) i] = out - in;
        }
    }
    // 10 ms de suavizado centrado: quita escalones entre tramas sin retrasar nada.
    std::vector<float> smooth (n);
    const int r = std::max (1, (int) std::lround (0.005 / c.hop));
    for (int i = 0; i < (int) n; ++i)
    {
        float s = 0.0f;
        for (int j = -r; j <= r; ++j) s += curve[(size_t) std::clamp (i + j, 0, (int) n - 1)];
        smooth[(size_t) i] = s / (float) (2 * r + 1);
    }
    return smooth;
}

/** Los mismos `keep` y `correct` para todas las notas, con la altura que diga `target`. */
inline std::vector<float> shiftCurve (const Contour& c, const std::vector<Note>& notes, const std::function<float (const Note&)>& target,
                                      float keep = 1.0f, float correct = 0.5f)
{
    std::vector<Goal> goals;
    for (const auto& a : notes) goals.push_back ({ target (a), keep, correct, false });
    return shiftCurve (c, notes, goals);
}
}
