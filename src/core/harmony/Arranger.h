// PoC-6: arreglo STUDIO (RF-HAR-01/05/07, RF-ALT-01/03/06). Viterbi con el perfil A sobre todos los eventos de lead,
// con los acordes fijados por el usuario como restricciones; alternativas B–D por acorde, calculadas localmente
// entre el voicing anterior y el siguiente del arreglo, con una distancia mínima entre ellas. Todo determinista.
#pragma once

#include "Voicing.h"

#include <algorithm>
#include <atomic>
#include <limits>
#include <vector>

namespace vc::harmony
{
struct LeadEvent
{
    double start = 0.0, dur = 0.0; // segundos
    int lead = -1;                 // nota MIDI de la lead
    int chord = -1;                // índice del acorde (evento de acorde) al que pertenece
    bool ornamental = false;       // lo calcula el arreglista
};

struct ChordEvent
{
    Chord chord;
    int first = 0, count = 0; // eventos de lead que cubre
};

/** Selección del usuario para un acorde: la alternativa y sus voicings concretos (lo que se guarda en el proyecto). */
struct Pin
{
    int chord = -1;
    Alt alt = Alt::A;
    std::vector<Voicing> voicings; // uno por evento de lead del acorde
};

struct ArrangerConfig
{
    StyleId style = StyleId::Pop;
    Height height = Height::Style;
    int nVoices = 4;
    Scale scale;
    Tessitura tessitura;
    int candidates = 192;      // candidatos por evento (los de menor coste estático)
    int beam = 32;             // estados que sobreviven por evento en el Viterbi con haz (por coste acumulado)
    int optionCandidates = 96; // ídem para las alternativas B–D de cada acorde
    int optionBeam = 16;
    int minDistance = 3; // semitonos (L1) entre los voicings de cabecera de dos alternativas
    int top = 88;              // nota más aguda permitida
    const std::atomic<bool>* stop = nullptr; // si se pone a true, termina cuanto antes y el resultado no vale
    bool computeOptions = true; // las alternativas pueden calcularse aparte (hilo compositor) después del arreglo
};

struct Arrangement
{
    std::vector<Voicing> path;                                       // lo que suena: un voicing por evento de lead
    std::vector<std::array<std::vector<Voicing>, 4>> options;        // por acorde: A–D, un voicing por evento de lead
    std::vector<int> fallbackOptions;                                // acordes donde alguna alternativa no alcanzó la distancia mínima
};

class Arranger
{
public:
    void configure (const ArrangerConfig& c)
    {
        cfg = c;
        style = makeStyle (c.style);
        for (int a = 0; a < 4; ++a)
            profiles[(size_t) a] = makeProfile (style, (Alt) a, c.nVoices, c.height);
    }

    const Style& getStyle() const noexcept { return style; }
    const Profile& profile (Alt a) const noexcept { return profiles[(size_t) a]; }

    /** Marca como adorno las notas breves que no son del acorde y no abren acorde (RF-HAR-07, con look-ahead de duración). */
    void classify (std::vector<LeadEvent>& ev, const std::vector<ChordEvent>& chords) const
    {
        for (size_t i = 0; i < ev.size(); ++i)
        {
            auto& e = ev[i];
            const Chord& ch = chords[(size_t) e.chord].chord;
            const bool head = i == 0 || ev[i - 1].chord != e.chord;
            const PcMask written = (PcMask) (ch.tones() | ch.writtenTensions());
            e.ornamental = ! head && ch.valid() && e.dur * 1000.0 < style.ornamentMs && ! has (written, e.lead);
        }
    }

    Arrangement arrange (const std::vector<LeadEvent>& ev, const std::vector<ChordEvent>& chords, const std::vector<Pin>& pins)
    {
        Arrangement out;
        const int n = (int) ev.size();
        std::vector<int> altOf (chords.size(), -1);
        std::vector<Voicing> fixed (pins.empty() ? 0 : (size_t) n);
        for (const auto& p : pins)
            if (p.chord >= 0 && p.chord < (int) chords.size() && (int) p.voicings.size() == chords[(size_t) p.chord].count)
            {
                altOf[(size_t) p.chord] = (int) p.alt;
                std::copy (p.voicings.begin(), p.voicings.end(), fixed.begin() + chords[(size_t) p.chord].first);
            }
        out.path = arrangePath (ev, chords, fixed);
        if (! cfg.computeOptions || stopped())
            return out;
        // Alternativas por acorde, con el arreglo como contexto (acorde anterior y siguiente).
        out.options.resize (chords.size());
        for (size_t j = 0; j < chords.size(); ++j)
        {
            int loose = 0;
            out.options[j] = propose (ev, chords, out.path, chords[j].first, chords[j].first + chords[j].count, altOf[j], {}, &loose);
            out.fallbackOptions.insert (out.fallbackOptions.end(), (size_t) loose, (int) j);
        }
        return out;
    }

    /** Lo que suena: un voicing por nota de la lead. `fixed`, vacío o uno por nota: los que no estén vacíos se respetan. */
    std::vector<Voicing> arrangePath (const std::vector<LeadEvent>& ev, const std::vector<ChordEvent>& chords, const std::vector<Voicing>& fixed)
    {
        const int n = (int) ev.size();
        std::vector<Voicing> path ((size_t) n);
        buildCandidates (profiles[0], ev, chords, 0, n, fixed, candA);
        if (! stopped())
            solveChain (profiles[0], ev, candA, 0, n, nullptr, -1, nullptr, -1, path.data(), 0, cfg.beam);
        return path;
    }

    using Options = std::array<std::vector<Voicing>, 4>; // A–D, un voicing por nota del tramo

    /** Las cuatro alternativas de las notas [b, e), entre lo que suena antes y después. `chosen`: la letra que ya suena ahí, o -1.
        `avoid`: primeros voicings ya propuestos. Con ellos, una letra que no encuentre nada distinto queda vacía; sin ellos
        se relaja la distancia y, en último caso, repite lo que suena (`loose` los cuenta). */
    Options propose (const std::vector<LeadEvent>& ev, const std::vector<ChordEvent>& chords, const std::vector<Voicing>& path, int b, int e,
                     int chosen, const std::vector<Voicing>& avoid, int* loose = nullptr)
    {
        const int n = (int) ev.size();
        const Voicing* left = b > 0 ? &path[(size_t) b - 1] : nullptr;
        const Voicing* right = e < n ? &path[(size_t) e] : nullptr;
        const int leftLead = b > 0 ? ev[(size_t) b - 1].lead : -1, rightLead = e < n ? ev[(size_t) e].lead : -1;
        const std::vector<Voicing> now (path.begin() + b, path.begin() + e);
        Options opts;
        std::vector<Voicing> heads = avoid;
        if (avoid.empty()) // lo que suena ocupa su letra
        {
            opts[(size_t) std::max (0, chosen)] = now;
            heads.push_back (now[0]);
        }
        for (int a = 0; a < 4; ++a)
        {
            if (! opts[(size_t) a].empty())
                continue;
            // Si no hay ningún voicing a la distancia mínima, primero se amplía la búsqueda (ventana +6, más candidatos)
            // y solo después se relaja la distancia.
            bool ok = false;
            Profile wide = profiles[(size_t) a];
            wide.w.window += 6;
            const Profile* used = &profiles[(size_t) a];
            for (int minD = cfg.minDistance; minD >= (avoid.empty() ? 1 : cfg.minDistance) && ! ok; --minD)
                for (int widen = 0; widen < 2 && ! ok; ++widen)
                {
                    used = widen ? &wide : &profiles[(size_t) a];
                    buildCandidates (*used, ev, chords, b, e, {}, local, &heads, minD, cfg.optionCandidates * (widen ? 4 : 1));
                    if (stopped())
                        return opts;
                    if (! local[0].empty())
                    {
                        ok = true;
                        if (minD < cfg.minDistance && loose != nullptr) ++*loose;
                    }
                }
            if (! ok)
            {
                if (avoid.empty())
                {
                    opts[(size_t) a] = opts[0].empty() ? now : opts[0];
                    if (loose != nullptr) ++*loose;
                }
                continue;
            }
            std::vector<Voicing> seg ((size_t) (e - b));
            solveChain (*used, ev, local, b, e, left, leftLead, right, rightLead, seg.data(), b, cfg.optionBeam);
            heads.push_back (seg[0]);
            opts[(size_t) a] = std::move (seg);
        }
        return opts;
    }

    /** Coste total de un camino con el perfil dado (para comparar tamaños de haz). */
    float pathCost (const std::vector<LeadEvent>& ev, const std::vector<ChordEvent>& chords, const std::vector<Voicing>& path, Alt a) const
    {
        const Profile& p = profiles[(size_t) a];
        float c = 0.0f;
        for (int i = 0; i < (int) ev.size(); ++i)
        {
            const bool hold = ev[(size_t) i].ornamental && style.ornamentHold && i > 0 && path[(size_t) i] == path[(size_t) i - 1];
            if (! hold)
                c += staticCost (p, ctx (ev, chords, i), path[(size_t) i]);
            if (i > 0)
                c += transitionCost (p, path[(size_t) i - 1], ev[(size_t) i - 1].lead, path[(size_t) i], ev[(size_t) i].lead);
        }
        return c;
    }

private:
    struct Cand
    {
        Voicing v;
        float cost = 0.0f;
        int hold = -1; // en eventos de adorno con "hold": índice del candidato del evento anterior que se mantiene
    };

    bool stopped() const noexcept { return cfg.stop != nullptr && cfg.stop->load(); }
    int cheapest (int t) const noexcept
    {
        int arg = alive[(size_t) t].front();
        for (int c : alive[(size_t) t])
            if (dp[(size_t) t][(size_t) c] < dp[(size_t) t][(size_t) arg]) arg = c;
        return arg;
    }
    static bool lexLess (const Voicing& a, const Voicing& b) noexcept { return a.n < b.n; }

    EventCtx ctx (const std::vector<LeadEvent>& ev, const std::vector<ChordEvent>& chords, int i) const
    {
        EventCtx c;
        c.chord = chords[(size_t) ev[(size_t) i].chord].chord;
        c.scale = cfg.scale;
        c.lead = ev[(size_t) i].lead;
        c.prevLead = i > 0 ? ev[(size_t) i - 1].lead : -1;
        c.ornamental = ev[(size_t) i].ornamental && ! style.ornamentHold;
        c.top = cfg.top;
        return c;
    }

    /** Candidatos de los eventos [b, e). `local` se indexa desde b. Las notas fijadas solo tienen su voicing. */
    void buildCandidates (const Profile& p, const std::vector<LeadEvent>& ev, const std::vector<ChordEvent>& chords, int b, int e,
                          const std::vector<Voicing>& fixed, std::vector<std::vector<Cand>>& out,
                          const std::vector<Voicing>* excludeHeads = nullptr, int minD = 0, int beamSize = 0) const
    {
        out.resize ((size_t) (e - b));
        for (int i = b; i < e; ++i)
        {
            if (stopped())
                return;
            auto& cs = out[(size_t) (i - b)];
            cs.clear();
            const LeadEvent& le = ev[(size_t) i];
            if (! fixed.empty() && ! fixed[(size_t) i].empty())
            {
                cs.push_back ({ fixed[(size_t) i], 0.0f, -1 });
                continue;
            }
            const EventCtx c = ctx (ev, chords, i);
            if (le.ornamental && style.ornamentHold && i > b)
            {
                const auto& prev = out[(size_t) (i - b - 1)];
                for (int k = 0; k < (int) prev.size(); ++k)
                    if (canHold (p, prev[(size_t) k].v, le.lead))
                        cs.push_back ({ prev[(size_t) k].v, 0.0f, k }); // se mantiene: el coste ya se pagó en la nota anterior
                if (! cs.empty())
                    continue;
            }
            const bool head = i == b && excludeHeads != nullptr;
            enumerateVoicings (p, c, cfg.tessitura, [&] (const Voicing& v) {
                if (head)
                    for (const auto& h : *excludeHeads)
                        if (distance (v, h) < minD)
                            return;
                cs.push_back ({ v, staticCost (p, c, v), -1 });
            });
            const size_t keep = std::min (cs.size(), (size_t) (beamSize > 0 ? beamSize : cfg.candidates));
            std::partial_sort (cs.begin(), cs.begin() + (std::ptrdiff_t) keep, cs.end(), [] (const Cand& x, const Cand& y) {
                return x.cost < y.cost || (x.cost == y.cost && lexLess (x.v, y.v));
            });
            cs.resize (keep);
        }
    }

    /** Viterbi con haz sobre [b, e): en cada evento solo los `beamK` estados de menor coste acumulado siguen como
        predecesores (empate: índice menor, así es determinista). Voicings fijos opcionales a izquierda y derecha.
        `cands` se indexa desde `base`. */
    void solveChain (const Profile& p, const std::vector<LeadEvent>& ev, const std::vector<std::vector<Cand>>& cands, int b, int e,
                     const Voicing* left, int leftLead, const Voicing* right, int rightLead, Voicing* out, int base, int beamK)
    {
        constexpr float inf = std::numeric_limits<float>::infinity();
        const int len = e - b;
        if (len <= 0)
            return;
        dp.resize ((size_t) len);
        bp.resize ((size_t) len);
        alive.resize ((size_t) len);
        for (int t = 0; t < len; ++t)
        {
            if (stopped())
                return;
            const int i = b + t;
            const auto& cs = cands[(size_t) (i - base)];
            auto& d = dp[(size_t) t];
            auto& back = bp[(size_t) t];
            d.assign (cs.size(), inf);
            back.assign (cs.size(), -1);
            for (size_t c = 0; c < cs.size(); ++c)
            {
                float best = inf;
                int arg = -1;
                if (t == 0)
                    best = left != nullptr ? transitionCost (p, *left, leftLead, cs[c].v, ev[(size_t) i].lead) : 0.0f;
                else if (alive[(size_t) t - 1].empty()) // la nota anterior no tuvo ningún voicing posible: se empieza de nuevo
                    best = 0.0f;
                else if (cs[c].hold >= 0)
                {
                    best = dp[(size_t) t - 1][(size_t) cs[c].hold];
                    arg = cs[c].hold;
                }
                else
                {
                    const auto& prevC = cands[(size_t) (i - 1 - base)];
                    const auto& pd = dp[(size_t) t - 1];
                    for (int q : alive[(size_t) t - 1])
                    {
                        const float v = pd[(size_t) q] + transitionCost (p, prevC[(size_t) q].v, ev[(size_t) i - 1].lead, cs[c].v, ev[(size_t) i].lead);
                        if (v < best || (v == best && q < arg))
                        {
                            best = v;
                            arg = q;
                        }
                    }
                }
                d[c] = best + cs[c].cost;
                back[c] = arg;
            }
            // Supervivientes: los beamK de menor coste acumulado. Un evento de "hold" no se poda: refleja el anterior.
            auto& al = alive[(size_t) t];
            al.clear();
            for (size_t c = 0; c < cs.size(); ++c)
                if (d[c] < inf)
                    al.push_back ((int) c);
            const bool anyHold = ! cs.empty() && cs[0].hold >= 0;
            if (! anyHold && beamK > 0 && (int) al.size() > beamK)
            {
                std::nth_element (al.begin(), al.begin() + beamK - 1, al.end(), [&] (int x, int y) { return d[(size_t) x] < d[(size_t) y] || (d[(size_t) x] == d[(size_t) y] && x < y); });
                al.resize ((size_t) beamK);
                std::sort (al.begin(), al.end());
            }
        }
        // Final, con el enlace al voicing fijo de la derecha.
        const auto& lastC = cands[(size_t) (e - 1 - base)];
        float best = inf;
        int arg = 0;
        for (int c : alive[(size_t) len - 1])
        {
            float v = dp[(size_t) len - 1][(size_t) c];
            if (right != nullptr)
                v += transitionCost (p, lastC[(size_t) c].v, ev[(size_t) e - 1].lead, *right, rightLead);
            if (v < best)
            {
                best = v;
                arg = c;
            }
        }
        for (int t = len - 1; t >= 0; --t)
        {
            const auto& cs = cands[(size_t) (b + t - base)];
            out[t] = cs.empty() ? Voicing {} : cs[(size_t) arg].v;
            if (t > 0)
            {
                const int before = cs.empty() ? -1 : bp[(size_t) t][(size_t) arg];
                arg = before >= 0 || alive[(size_t) t - 1].empty() ? std::max (0, before) : cheapest (t - 1);
            }
        }
    }

    ArrangerConfig cfg;
    Style style;
    std::array<Profile, 4> profiles;
    std::vector<std::vector<Cand>> candA, local;
    std::vector<std::vector<float>> dp;
    std::vector<std::vector<int>> bp;
    std::vector<std::vector<int>> alive;
};
}
