// PoC-6: decisión LIVE (RF-HAR-01/07, RF-ALT-07). Greedy causal desde el voicing que suena, solo ante un cambio de nota
// de la lead o de acorde. Apto para el hilo de audio: sin reservas, sin bloqueos, coste acotado.
#pragma once

#include "Voicing.h"

#include <limits>

namespace vc::harmony
{
/** Tipo de acorde: raíz y familia, sin tensiones ni bajo. */
constexpr int chordKinds = 12 * 9;
inline int chordKind (const Chord& c) noexcept { return c.root * 9 + (int) c.family(); }
/** El acorde más sencillo de ese tipo, para nombrarlo. */
inline Chord chordOfKind (int kind) noexcept
{
    Chord c;
    c.root = c.bass = kind / 9;
    const auto f = (ChordFamily) (kind % 9);
    if (f == ChordFamily::Sus) c.sus = 5;
    else if (f != ChordFamily::Power) c.third = f == ChordFamily::Major || f == ChordFamily::Dominant || f == ChordFamily::Aug ? 4 : 3;
    c.fifth = f == ChordFamily::Aug ? 8 : f == ChordFamily::Dim || f == ChordFamily::HalfDim ? 6 : 7;
    if (f == ChordFamily::Dominant || f == ChordFamily::HalfDim) c.seventh = 10;
    return c;
}

class LiveHarmonizer
{
public:
    LiveHarmonizer() { altByChord.fill ((int8_t) -1); }

    void prepare (StyleId s, int nVoices, Tessitura t, Scale sc, Height height = Height::Style, int topNote = 88)
    {
        style = makeStyle (s);
        for (int a = 0; a < 4; ++a)
            profiles[(size_t) a] = makeProfile (style, (Alt) a, nVoices, height);
        top = topNote;
        tess = t;
        scale = sc;
        reset();
    }

    void reset() noexcept
    {
        current = {};
        currentLead = -1;
        chord = {};
        lastEvaluated = 0;
    }

    /** La próxima decisión no parte de lo que suena: una alternativa recién elegida da siempre las mismas notas. */
    void startAgain() noexcept { current = {}; }
    void setScale (const Scale& s) noexcept { scale = s; }
    void setDefaultAlternative (Alt a) noexcept { defaultAlt = a; }

    /** RF-ALT-07: la selección se guarda por tipo de acorde (raíz y familia). */
    void setAlternativeForChord (const Chord& c, Alt a) noexcept
    {
        if (c.valid())
            altByChord[(size_t) chordKind (c)] = (int8_t) a;
    }
    /** Lo mismo por su número; `a` = -1: la de siempre. Devuelve true si es el acorde que suena y su alternativa cambia. */
    bool setAlternative (int kind, int a) noexcept
    {
        auto& was = altByChord[(size_t) kind];
        const bool now = chord.valid() && chordKind (chord) == kind && (was >= 0 ? was : (int) defaultAlt) != (a >= 0 ? a : (int) defaultAlt);
        was = (int8_t) a;
        return now;
    }
    /** El tipo del acorde con el que se ha decidido; -1 si no hay. */
    int kind() const noexcept { return chord.valid() && ! current.empty() ? chordKind (chord) : -1; }

    /** Nuevo acorde (de cualquier fuente). Devuelve true si cambió el voicing. */
    bool setChord (const Chord& c) noexcept
    {
        if (c == chord)
            return false;
        chord = c;
        return currentLead >= 0 ? decide (currentLead, true) : false;
    }

    /** Nueva nota decidida de la lead (-1 = silencio: el voicing se conserva). Devuelve true si cambió el voicing. */
    bool setLeadNote (int midi) noexcept
    {
        if (midi == currentLead)
            return false;
        if (midi < 0)
        {
            currentLead = -1;
            return false;
        }
        return decide (midi, false);
    }

    /** Las dos cosas a la vez: una sola decisión aunque cambien juntas. `again`: decide aunque nada haya cambiado. */
    bool update (const Chord& c, int midi, bool again = false) noexcept
    {
        const bool changed = ! (c == chord);
        if (midi < 0 || (! changed && ! again && midi == currentLead))
            return false;
        chord = c;
        return decide (midi, changed || again);
    }
    bool holds (int lead) const noexcept { return ! current.empty() && canHold (profiles[(size_t) activeAlternative()], current, lead); }

    const Voicing& voicing() const noexcept { return current; }
    int candidatesEvaluated() const noexcept { return lastEvaluated; }
    Alt activeAlternative() const noexcept
    {
        const int a = chord.valid() ? altByChord[(size_t) chordKind (chord)] : -1;
        return a >= 0 ? (Alt) a : defaultAlt;
    }

private:
    bool decide (int lead, bool chordChanged) noexcept
    {
        const int prevLead = currentLead;
        currentLead = lead;
        const Profile& p = profiles[(size_t) activeAlternative()];
        EventCtx e;
        e.chord = chord;
        e.scale = scale;
        e.lead = lead;
        e.prevLead = prevLead;
        e.top = top;
        const PcMask written = (PcMask) (chord.tones() | chord.writtenTensions());
        const bool foreign = chord.valid() && ! has (written, lead);
        // Nota ajena al acorde sin cambio de acorde: en estilos "pad" las voces se quedan si no chocan (RF-HAR-07).
        if (! chordChanged && foreign && ! current.empty())
        {
            if (style.ornamentHold && canHold (p, current, lead))
            {
                lastEvaluated = 0;
                return false;
            }
            e.ornamental = ! style.ornamentHold;
        }
        float best = std::numeric_limits<float>::infinity();
        Voicing arg;
        const Voicing prev = current;
        // Búsqueda acotada: cada voz a ±7 semitonos de su nota actual (coste ≤ 1 ms y sin saltos de más de una 5ª).
        // Si no hay ningún voicing así, se repite sin acotar.
        auto eval = [&] (const Voicing& v) {
            float c = staticCost (p, e, v);
            if (! prev.empty())
                c += transitionCost (p, prev, prevLead >= 0 ? prevLead : lead, v, lead);
            if (c < best || (c == best && v.n < arg.n))
            {
                best = c;
                arg = v;
            }
        };
        e.near = prev.empty() ? nullptr : &prev;
        lastEvaluated = enumerateVoicings (p, e, tess, eval);
        if (arg.empty() && e.near != nullptr)
        {
            e.near = nullptr;
            lastEvaluated += enumerateVoicings (p, e, tess, eval);
        }
        if (arg.empty() || arg == current)
            return false;
        current = arg;
        return true;
    }

    Style style;
    std::array<Profile, 4> profiles;
    Tessitura tess;
    Scale scale;
    Chord chord;
    Voicing current;
    int currentLead = -1;
    int lastEvaluated = 0, top = 88;
    Alt defaultAlt = Alt::A;
    std::array<int8_t, chordKinds> altByChord;
};
}
