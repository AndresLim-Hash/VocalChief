// PoC-6: voicings candidatos y función de coste (RF-HAR-03/04/05/06/08). Sin reservas de memoria: la enumeración
// llama a una función por candidato, así sirve tanto para la búsqueda greedy de LIVE como para la de STUDIO.
#pragma once

#include "Chord.h"
#include "Style.h"

#include <array>
#include <cstdint>
#include <cstdlib>

namespace vc::harmony
{
/** Notas MIDI de H1..Hn, de agudo a grave; -1 = voz inactiva. */
struct Voicing
{
    std::array<int8_t, kMaxVoices> n { -1, -1, -1, -1 };
    bool operator== (const Voicing&) const = default;
    bool empty() const noexcept { return n[0] < 0; }
};

inline int distance (const Voicing& a, const Voicing& b) noexcept
{
    int d = 0;
    for (int k = 0; k < kMaxVoices; ++k)
        if (a.n[(size_t) k] >= 0 && b.n[(size_t) k] >= 0)
            d += std::abs (a.n[(size_t) k] - b.n[(size_t) k]);
    return d;
}

/** Rango absoluto de la lead (tesitura del cantante); los rangos de las voces se derivan de él (RF-HAR-04). */
struct Tessitura
{
    int lo = 55, hi = 74;
};

struct EventCtx
{
    Chord chord;
    Scale scale;
    int lead = -1;
    int prevLead = -1;       // lead de la nota anterior: la ventana de cada voz la cubre, así una voz puede quedarse quieta cuando la lead salta
    bool ornamental = false; // nota de adorno armonizada por escala (estilos sin "hold")
    const struct Voicing* near = nullptr; // LIVE: si se da, cada voz se busca a ±nearRadius de su nota actual
    int nearRadius = 7;
    int top = 88;            // nota más aguda permitida
};

/** Intervalo prohibido con la lead: unísono y choques de semitono (2ª menor, 9ª menor y compuestas) (RF-HAR-08). */
inline bool clashesWithLead (int note, int lead) noexcept
{
    const int d = std::abs (note - lead);
    return d == 0 || d % 12 == 1;
}

inline bool compatibleWithLead (const Voicing& v, int lead) noexcept
{
    if (lead < 0)
        return true;
    for (int8_t x : v.n)
        if (x >= 0 && clashesWithLead (x, lead))
            return false;
    return true;
}

/** ¿Puede seguir sonando este voicing con otra nota de la lead? */
inline bool canHold (const Profile& p, const Voicing& v, int lead) noexcept
{
    if (! compatibleWithLead (v, lead))
        return false;
    if (! p.strict || lead < 0)
        return true;
    int above = 0;
    for (int8_t x : v.n)
        above += x > lead;
    return above == p.above;
}

/** Clases de altura que el voicing puede usar en este evento, con dos niveles de respaldo si el primero se queda vacío. */
inline PcMask allowedPcs (const Weights& w, const EventCtx& e, int tier) noexcept
{
    PcMask m = 0;
    if (e.chord.valid())
    {
        m = (PcMask) (e.chord.tones() | e.chord.writtenTensions());
        PcMask colours = e.chord.availableColours (w.colourLevel);
        if (e.scale.valid())
            colours &= e.scale.mask;
        m |= colours;
        if (e.ornamental && e.scale.valid())
            m |= e.scale.mask;
    }
    else if (e.scale.valid())
        m = e.scale.mask;
    else if (e.lead >= 0)
        m = (PcMask) (bit (e.lead) | bit (e.lead + 7) | bit (e.lead + 5));
    if (tier >= 1 && e.scale.valid())
        m |= e.scale.mask;
    if (tier >= 2)
        m = 0x0FFF;
    return m;
}

/** Enumera los voicings válidos (orden estricto de agudo a grave, sin choque con la lead). Devuelve cuántos encontró. */
template <class F>
int enumerateVoicings (const Profile& p, const EventCtx& e, const Tessitura& t, F&& f)
{
    const int lead = e.lead >= 0 ? e.lead : (t.lo + t.hi) / 2;
    // Último recurso (3): junto a la lead, a cualquier lado. Con voces muy graves o muy agudas no caben donde pide el estilo.
    for (int tier = 0; tier < 4; ++tier)
    {
        const PcMask allowed = allowedPcs (p.w, e, tier == 3 ? 1 : tier);
        std::array<std::array<int8_t, 64>, kMaxVoices> pitch {};
        std::array<int, kMaxVoices> count {};
        for (int k = 0; k < p.nVoices; ++k)
        {
            const int l0 = e.prevLead >= 0 ? std::min (lead, e.prevLead) : lead, l1 = e.prevLead >= 0 ? std::max (lead, e.prevLead) : lead;
            int lo = std::max ({ l0 + p.offsets[(size_t) k] - p.w.window, t.lo + p.offsets[(size_t) k] - 7, 33 });
            int hi = std::min ({ l1 + p.offsets[(size_t) k] + p.w.window, t.hi + p.offsets[(size_t) k] + 7, e.top });
            if (e.near != nullptr && e.near->n[(size_t) k] >= 0)
            {
                // LIVE: la vecindad de la nota actual sustituye a la ventana alrededor de la lead (el coste de registro
                // sigue tirando hacia la lead), dentro del rango absoluto de la voz.
                lo = std::max ({ (int) e.near->n[(size_t) k] - e.nearRadius, t.lo + p.offsets[(size_t) k] - 7, 33 });
                hi = std::min ({ (int) e.near->n[(size_t) k] + e.nearRadius, t.hi + p.offsets[(size_t) k] + 7, e.top });
            }
            if (tier == 3)
            {
                lo = std::max (33, lead - 16);
                hi = std::min (e.top, lead + 16);
            }
            for (int x = hi; x >= lo && count[(size_t) k] < 64; --x)
                if (has (allowed, x) && (e.lead < 0 || ! clashesWithLead (x, e.lead)))
                    pitch[(size_t) k][(size_t) count[(size_t) k]++] = (int8_t) x;
        }
        int found = 0;
        Voicing v;
        // Recorrido en profundidad con orden estricto: H1 > H2 > H3 > H4 (sin cruces ni unísonos entre voces).
        auto rec = [&] (auto& self, int k, int below) -> void {
            if (k == p.nVoices)
            {
                // Poda de lo que nunca se elegiría: dos o más voces de diferencia con el número preferido sobre la lead.
                if (e.lead >= 0 && tier < 3)
                {
                    int above = 0;
                    for (int q = 0; q < p.nVoices; ++q)
                        above += v.n[(size_t) q] > e.lead;
                    if (std::abs (above - p.above) > (p.strict ? 0 : 1))
                        return;
                }
                ++found;
                f (v);
                return;
            }
            for (int i = 0; i < count[(size_t) k]; ++i)
            {
                const int x = pitch[(size_t) k][(size_t) i];
                if (x >= below)
                    continue;
                if (k > 0 && below - x > 19) // hueco de más de una 12ª entre voces vecinas: nunca es la mejor opción
                    break;
                v.n[(size_t) k] = (int8_t) x;
                self (self, k + 1, x);
            }
            v.n[(size_t) k] = -1;
        };
        rec (rec, 0, 1000);
        if (found > 0 || e.near != nullptr) // con búsqueda acotada no se baja de nivel: lo decide quien llama
            return found;
    }
    return 0;
}

//==============================================================================
inline float staticCost (const Profile& p, const EventCtx& e, const Voicing& v) noexcept
{
    const Weights& w = p.w;
    const int nv = p.nVoices;
    float c = 0.0f;
    const int lead = e.lead;
    PcMask present = 0;
    int notes = 0, dupes = 0;
    auto addPc = [&] (int x) {
        if (has (present, x))
            ++dupes;
        present |= bit (x);
        ++notes;
    };
    if (lead >= 0)
        addPc (lead);
    int above = 0;
    for (int k = 0; k < nv; ++k)
    {
        const int x = v.n[(size_t) k];
        if (lead >= 0)
        {
            c += w.reg * (float) std::abs (x - (lead + p.offsets[(size_t) k]));
            above += x > lead;
        }
        addPc (x);
    }
    c += w.doubling * (float) dupes;
    if (lead >= 0)
        c += w.aboveCount * (float) std::abs (above - std::min (p.above, nv));

    const Chord& ch = e.chord;
    if (ch.valid() && ! e.ornamental)
    {
        if (ch.third >= 0 && ! has (present, ch.root + ch.third))
            c += w.noThird;
        if (ch.sus >= 0 && ! has (present, ch.root + ch.sus))
            c += w.noThird;
        if (ch.seventh >= 0 && ! has (present, ch.root + ch.seventh))
            c += w.noSeventh;
        if (! has (present, ch.root))
            c += w.noRoot;
        const PcMask written = (PcMask) (ch.tones() | ch.writtenTensions());
        int colours = 0;
        for (int k = 0; k < nv; ++k)
            colours += ! has (written, v.n[(size_t) k]);
        c += w.colour < 0.0f ? w.colour * (float) std::min (colours, 2) : w.colour * (float) colours;
    }

    // Intervalos entre voces de armonía y espaciado (lead incluida, en su sitio).
    for (int k = 0; k + 1 < nv; ++k)
        if (v.n[(size_t) k] - v.n[(size_t) k + 1] == 1)
            c += w.cluster;
    for (int a = 0; a < nv; ++a)
        for (int b = a + 1; b < nv; ++b)
            if (v.n[(size_t) a] - v.n[(size_t) b] == 13)
                c += w.b9;
    {
        int prev = 1000, lowest = 1000;
        bool leadPlaced = lead < 0;
        auto step = [&] (int x) {
            if (prev < 1000 && prev - x > 12)
                c += w.spacing * (float) (prev - x - 12);
            prev = x;
            lowest = x;
        };
        for (int k = 0; k < nv; ++k)
        {
            if (! leadPlaced && lead > v.n[(size_t) k])
            {
                step (lead);
                leadPlaced = true;
            }
            step (v.n[(size_t) k]);
        }
        if (! leadPlaced)
            step (lead);
        if (ch.valid() && ! e.ornamental)
        {
            const bool slash = ch.bass != ch.root;
            if (slash)
                c -= pcOf (lowest) == ch.bass ? 3.0f * std::abs (w.bass) : 0.0f;
            else if (w.bass >= 0.0f)
                c -= pcOf (lowest) == ch.bass ? w.bass : 0.0f;
            else
                c += pcOf (lowest) == ch.root ? -w.bass : 0.0f;
        }
    }
    if (nv > 1)
    {
        const float span = (float) (v.n[0] - v.n[(size_t) nv - 1]);
        c += w.span * std::abs (span - w.spanTarget);
        if (span > w.maxSpan)
            c += w.spanHard * (span - w.maxSpan);
    }
    return c;
}

inline int sgn (int x) noexcept { return (x > 0) - (x < 0); }
inline bool isThirdOrSixth (int i) noexcept { return i == 3 || i == 4 || i == 8 || i == 9; }

inline float transitionCost (const Profile& p, const Voicing& a, int leadA, const Voicing& b, int leadB) noexcept
{
    const Weights& w = p.w;
    const int nv = p.nVoices;
    float c = 0.0f;
    const int dl = (leadA >= 0 && leadB >= 0) ? leadB - leadA : 0;
    int va[kMaxVoices + 1], vb[kMaxVoices + 1], dv[kMaxVoices + 1];
    int m = 0;
    for (int k = 0; k < nv; ++k)
    {
        const int x0 = a.n[(size_t) k], x1 = b.n[(size_t) k];
        if (x0 < 0 || x1 < 0)
            continue;
        const int d = x1 - x0, ad = d < 0 ? -d : d;
        c += w.move * (float) ad;
        if (ad > 4)
            c += w.leap * (float) (ad - 4) + (ad > 7 ? w.hugeLeap : 0.0f);
        if (d == 0)
            c -= w.common + (dl != 0 ? w.oblique : 0.0f);
        else if (dl != 0 && (d > 0) != (dl > 0))
            c -= w.contrary;
        va[m] = x0;
        vb[m] = x1;
        dv[m++] = d;
    }
    if (leadA >= 0 && leadB >= 0)
    {
        va[m] = leadA;
        vb[m] = leadB;
        dv[m++] = dl;
    }
    // Paralelas entre todas las parejas de voces, lead incluida: mismo sentido y misma clase de intervalo.
    static constexpr uint8_t kind[12] = { 2, 0, 0, 1, 1, 0, 0, 2, 1, 1, 0, 0 }; // 2: 8ª/unísono o 5ª; 1: 3ª/6ª
    for (int i = 0; i < m; ++i)
    {
        if (dv[i] == 0)
            continue;
        for (int j = i + 1; j < m; ++j)
        {
            if (dv[j] == 0 || (dv[i] > 0) != (dv[j] > 0))
                continue;
            const int ia = va[i] > va[j] ? va[i] - va[j] : va[j] - va[i];
            const int ib = vb[i] > vb[j] ? vb[i] - vb[j] : vb[j] - vb[i];
            const int i0 = ia % 12, i1 = ib % 12;
            const int k0 = kind[i0], k1 = kind[i1];
            if (k0 == 2 && i0 == i1)
                c += w.par58;
            else if (k0 == 1 && k1 == 1)
                c += w.par36;
        }
    }
    return c;
}
}
