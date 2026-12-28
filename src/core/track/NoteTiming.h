// Modo Pista, bloque P4: mover y alargar notas. Una voz se lee con un mapa de tiempo (trama de salida -> trama cantada).
// Lo que no se puede estirar sin que se note (consonantes, ataques, finales) se mueve entero; el cambio de duración
// se reparte por la parte sostenida de la nota y por los silencios. Sin tiempo real.
#pragma once

#include "NoteSegmenter.h"

namespace vc::track
{
/** Cuánto se apartan de lo cantado el principio y el final de una nota, en segundos. */
struct NoteTime
{
    float on = 0.0f, off = 0.0f;
    bool operator== (const NoteTime&) const = default;
};

/** Nivel a partir del cual hay voz y no ruido de fondo. */
inline float noiseFloor (const Contour& c)
{
    if (c.rms.empty())
        return 0.001f;
    std::vector<float> sorted (c.rms);
    const size_t n = sorted.size();
    std::nth_element (sorted.begin(), sorted.begin() + (long) (n / 10), sorted.end());
    return std::clamp (3.0f * sorted[n / 10], 0.001f, 0.01f);
}

/** Qué se puede estirar en una voz con sus notas, y entre qué límites. Todo en tramas. */
class Timeline
{
public:
    enum class Edge { Start, End, Both };

    Timeline (const Contour& c, const std::vector<Note>& notesToUse) : notes (notesToUse), hop (c.hop), frames ((int) c.pitch.size())
    {
        give.assign ((size_t) frames, 0.0f);
        const float floor = noiseFloor (c);
        float loud = 0.0f;
        if (! c.rms.empty())
        {
            std::vector<float> sorted (c.rms);
            const size_t k = sorted.size() * 19 / 20;
            std::nth_element (sorted.begin(), sorted.begin() + (long) k, sorted.end());
            loud = sorted[k];
        }
        for (const auto& a : notes)
        {
            const int length = a.last - a.first + 1;
            std::vector<float> r (c.rms.begin() + a.first, c.rms.begin() + a.last + 1);
            std::nth_element (r.begin(), r.begin() + (long) (r.size() * 4 / 5), r.end());
            const float level = std::max (1.0e-6f, r[r.size() * 4 / 5]);
            // Principio y final casi rígidos: 40 ms y una rampa de otros 40, menos en las notas cortas.
            const float ramp = std::max (1.0f, std::min ((float) (0.04 / hop), (float) length / 6.0f));
            for (int i = a.first; i <= a.last; ++i)
            {
                if (c.pitch[(size_t) i] <= 0.0f)
                    continue; // consonante dentro de la nota: no se estira
                const float edge = std::clamp (((float) std::min (i - a.first, a.last - i) - ramp) / ramp, 0.0f, 1.0f);
                const float full = std::clamp (2.0f * c.rms[(size_t) i] / level - 0.2f, 0.0f, 1.0f); // m, n, l, v: menos que la vocal
                give[(size_t) i] = 0.05f + 0.95f * edge * full;
            }
        }
        for (size_t k = 0; k + 1 < notes.size(); ++k)
        {
            // En el hueco solo cede el silencio; si apenas hay, lo que suene muy flojo.
            const int from = notes[k].last + 1, to = notes[k + 1].first, enough = (int) std::lround (0.04 / hop);
            int quiet = 0;
            // Los primeros 50 ms no se tocan si hay sitio: son la cola de la nota.
            const int tail = (int) std::lround (0.05 / hop);
            for (const auto& [limit, begin] : { std::pair { floor, from + tail }, { floor, from }, { 0.03f * loud, from } })
            {
                quiet = 0;
                for (int i = begin; i < to; ++i) quiet += c.rms[(size_t) i] < limit ? 1 : 0;
                if (quiet < enough)
                    continue;
                for (int i = begin; i < to; ++i) give[(size_t) i] = c.rms[(size_t) i] < limit ? 1.0f : 0.0f;
                break;
            }
            tied.push_back (quiet < enough);
        }
        sum.assign ((size_t) frames + 1, 0.0);
        for (int i = 0; i < frames; ++i) sum[(size_t) i + 1] = sum[(size_t) i] + give[(size_t) i];
    }

    /** La nota `k` y la siguiente van ligadas (o las une solo una consonante): comparten borde. */
    bool linked (int k) const { return k >= 0 && k < (int) tied.size() && tied[(size_t) k]; }

    /** Desplazamiento más cercano a `delta` (segundos) que cabe al mover ese borde de las notas elegidas, y lo aplica. */
    template <typename Chosen>
    double move (std::vector<NoteTime>& t, const Chosen& chosen, Edge edge, double delta) const
    {
        const int n = (int) notes.size();
        if (n == 0 || (int) t.size() != n)
            return 0.0;
        std::vector<char> on ((size_t) n, 0), off ((size_t) n, 0);
        for (int k : chosen)
            if (k >= 0 && k < n)
            {
                if (edge != Edge::End)   { on[(size_t) k] = 1;  if (linked (k - 1)) off[(size_t) k - 1] = 1; }
                if (edge != Edge::Start) { off[(size_t) k] = 1; if (linked (k)) on[(size_t) k + 1] = 1; }
            }
        double lo = -1.0e9, hi = 1.0e9, d = std::round (delta / hop);
        auto segment = [&] (double now, double least, double most, int change) { // la longitud cambia `change` por cada trama movida
            if (change > 0)      { lo = std::max (lo, std::min (0.0, least - now)); hi = std::min (hi, std::max (0.0, most - now)); }
            else if (change < 0) { hi = std::min (hi, std::max (0.0, now - least)); lo = std::max (lo, std::min (0.0, now - most)); }
        };
        for (int k = 0; k < n; ++k)
        {
            const auto l = noteLimits (k);
            segment (endOf (t, k) - startOf (t, k), l.first, l.second, off[(size_t) k] - on[(size_t) k]);
            if (k + 1 < n && ! linked (k))
                segment (startOf (t, k + 1) - endOf (t, k), leastGap (k), 1.0e9, on[(size_t) k + 1] - off[(size_t) k]);
        }
        segment (startOf (t, 0), 0.0, 1.0e9, on.front());
        segment (endOf (t, n - 1), 0.0, frames - 1.0, off.back());
        d = std::clamp (d, std::ceil (lo - 1.0e-6), std::floor (hi + 1.0e-6));
        for (int k = 0; k < n; ++k)
        {
            if (on[(size_t) k])  t[(size_t) k].on  = (float) ((std::round (t[(size_t) k].on / hop) + d) * hop);
            if (off[(size_t) k]) t[(size_t) k].off = (float) ((std::round (t[(size_t) k].off / hop) + d) * hop);
        }
        return d * hop;
    }

    /** Deja los tiempos en tramas enteras, con los bordes ligados iguales y dentro de los límites. */
    void settle (std::vector<NoteTime>& t) const
    {
        t.resize (notes.size());
        if (still (t))
            return;
        double end = 0.0;
        for (int k = 0; k < (int) notes.size(); ++k)
        {
            const auto l = noteLimits (k);
            double s = std::max (0.0, startOf (t, k));
            if (k > 0) s = linked (k - 1) ? end + gap (k - 1) : std::max (s, std::ceil (end + leastGap (k - 1)));
            end = std::clamp (endOf (t, k), std::ceil (s + l.first), std::max (std::ceil (s + l.first), std::floor (s + l.second)));
            t[(size_t) k] = { (float) ((s - notes[(size_t) k].first) * hop), (float) ((end - notes[(size_t) k].last - 1) * hop) };
        }
    }

    static bool still (const std::vector<NoteTime>& t)
    {
        return std::all_of (t.begin(), t.end(), [] (const NoteTime& a) { return a == NoteTime(); });
    }

    /** Mapa de tiempo: para cada trama de salida, la trama cantada que suena. Vacío si nada se mueve. Espera tiempos pasados por settle(). */
    std::vector<double> map (const std::vector<NoteTime>& t) const
    {
        if (notes.empty() || t.size() != notes.size() || still (t))
            return {};
        std::vector<double> out ((size_t) frames + 1); // dónde cae cada trama cantada
        const double head = startOf (t, 0) - notes[0].first;
        for (int i = 0; i <= notes[0].first; ++i) out[(size_t) i] = i + head;
        auto spread = [&] (int from, int to, double a, double b) { // [from, to) ocupa [a, b)
            const double elastic = sum[(size_t) to] - sum[(size_t) from], extra = (b - a) - (to - from), u = elastic > 1.0e-9 ? extra / elastic : 0.0;
            for (int i = from; i <= to; ++i) out[(size_t) i] = a + (i - from) + u * (sum[(size_t) i] - sum[(size_t) from]);
            if (to > from) out[(size_t) to] = b;
        };
        for (int k = 0; k < (int) notes.size(); ++k)
        {
            const auto& a = notes[(size_t) k];
            spread (a.first, a.last + 1, startOf (t, k), endOf (t, k));
            if (k + 1 < (int) notes.size()) spread (a.last + 1, notes[(size_t) k + 1].first, endOf (t, k), startOf (t, k + 1));
        }
        const int tail = notes.back().last + 1;
        for (int i = tail; i <= frames; ++i) out[(size_t) i] = endOf (t, (int) notes.size() - 1) + (i - tail);

        std::vector<double> from ((size_t) frames);
        for (int i = 0, f = 0; i < frames; ++i)
        {
            if (i < out.front())       { from[(size_t) i] = i - out.front(); continue; }
            while (f < frames && out[(size_t) f + 1] <= i) ++f;
            from[(size_t) i] = f >= frames ? frames + (i - out.back()) : f + (i - out[(size_t) f]) / std::max (1.0e-9, out[(size_t) f + 1] - out[(size_t) f]);
        }
        return from;
    }

private:
    double startOf (const std::vector<NoteTime>& t, int k) const { return notes[(size_t) k].first + std::round (t[(size_t) k].on / hop); }
    double endOf (const std::vector<NoteTime>& t, int k) const { return notes[(size_t) k].last + 1 + std::round (t[(size_t) k].off / hop); }
    double gap (int k) const { return notes[(size_t) k + 1].first - notes[(size_t) k].last - 1; }
    double leastGap (int k) const { return gap (k) - 0.95 * (sum[(size_t) notes[(size_t) k + 1].first] - sum[(size_t) notes[(size_t) k].last + 1]); }
    /** La parte sostenida se deja encoger a la quinta parte y crecer hasta cuatro veces. */
    std::pair<double, double> noteLimits (int k) const
    {
        const auto& a = notes[(size_t) k];
        const double length = a.last - a.first + 1, elastic = sum[(size_t) a.last + 1] - sum[(size_t) a.first];
        return { length - 0.8 * elastic, length + 3.0 * elastic };
    }

    std::vector<Note> notes;
    double hop;
    int frames;
    std::vector<float> give;
    std::vector<double> sum;
    std::vector<char> tied;
};

/** Al estirar una nota su vibrato iría más lento. Esto da, en cada trama de salida, cuánto hay que sumar (semitonos, con el
    movimiento al 100 %) para que siga a la velocidad cantada: el movimiento rápido se rehace a trozos solapados. */
inline std::vector<float> steadyMotion (const Contour& c, const std::vector<Note>& notes, const std::vector<double>& map)
{
    const int n = (int) map.size();
    std::vector<float> extra ((size_t) n, 0.0f);
    const int slow = (int) std::lround (0.1 / c.hop), half = (int) std::lround (0.12 / c.hop), search = (int) std::lround (0.11 / c.hop), fade = (int) std::lround (0.05 / c.hop);
    for (const auto& a : notes)
    {
        const int from = (int) (std::lower_bound (map.begin(), map.end(), (double) a.first) - map.begin());
        const int to = (int) (std::lower_bound (map.begin(), map.end(), (double) a.last + 1.0) - map.begin()), length = a.last - a.first + 1;
        if (to - from < 2 * half || length < 2 * half || std::abs (to - from - length) < length / 20)
            continue;
        // Movimiento rápido: la altura menos su media de unos 200 ms.
        std::vector<float> p ((size_t) length), fast;
        float seen = a.centre;
        for (int i = 0; i < length; ++i)
        {
            if (const float v = c.pitch[(size_t) (a.first + i)]; v > 0.0f) seen = v;
            p[(size_t) i] = seen;
        }
        fast = p;
        for (int i = 0; i < length; ++i)
        {
            const int r = std::min ({ slow, i, length - 1 - i });
            double s = 0.0;
            for (int j = i - r; j <= i + r; ++j) s += p[(size_t) j];
            fast[(size_t) i] = p[(size_t) i] - (float) (s / (2 * r + 1));
        }
        auto read = [&] (int i) { return fast[(size_t) std::clamp (i, 0, length - 1)]; };
        std::vector<float> made ((size_t) (to - from), 0.0f);
        int shift = 0;
        for (int centre = 0; centre < to - from + half; centre += half)
        {
            const int k = std::min (centre, to - from - 1), wanted = (int) std::lround (map[(size_t) (from + k)]) - a.first - k;
            int best = wanted;
            if (centre > 0 && centre < to - from - half)
            {
                // El trozo cuya primera mitad más se parece a cómo seguiría el anterior.
                float least = 1.0e30f;
                for (int s = wanted - search; s <= wanted + search; ++s)
                {
                    if (centre + s - half < 0 || centre + s + half >= length)
                        continue;
                    float e = 0.0f;
                    for (int j = centre - half; j < centre; ++j) { const float d = read (j + s) - read (j + shift); e += d * d; }
                    if (e < least) { least = e; best = s; }
                }
            }
            shift = best;
            for (int j = std::max (0, centre - half); j < std::min (to - from, centre + half); ++j)
                made[(size_t) j] += (0.5f + 0.5f * std::cos (3.14159265f * (float) (j - centre) / (float) half)) * read (j + shift);
        }
        for (int i = from; i < to; ++i)
        {
            const int near = (int) std::lround (map[(size_t) i]);
            const float w = std::clamp ((float) std::min (i - from, to - 1 - i) / (float) fade, 0.0f, 1.0f);
            if (near >= a.first && near <= a.last && c.pitch[(size_t) near] > 0.0f)
                extra[(size_t) i] = w * (made[(size_t) (i - from)] - read (near - a.first));
        }
    }
    return extra;
}
}
