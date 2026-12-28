// PoC-6: modos por voz (RF-HAR-02). Definiciones propuestas (D-055):
//  - Intervalo fijo: semitonos constantes (desplazamiento puro, ignora acorde y tonalidad).
//  - Diatónico: grados de la escala del proyecto (3ª diatónica = 2 grados).
//  - Cromático: el intervalo genérico (3ª, 5ª…) cuya especie elige el acorde vigente: usa sus notas y tensiones, aunque
//    salgan de la tonalidad (dominantes secundarias, préstamos); si ninguna encaja, la escala; si no, la especie mayor/justa.
//  - Nota de acorde: n-ésima nota del acorde por encima (n > 0) o por debajo (n < 0) de la lead.
//  - MIDI directo: la nota llega de fuera (no se calcula aquí).
#pragma once

#include "Chord.h"

#include <cstdlib>

namespace vc::harmony
{
inline int fixedInterval (int lead, int semitones) noexcept { return lead + semitones; }

inline int diatonic (int lead, int steps, const Scale& s) noexcept
{
    return s.valid() ? s.diatonicShift (lead, steps) : lead;
}

/** `generic`: intervalo genérico menos uno, con signo: 2 = 3ª, 4 = 5ª, 5 = 6ª, 7 = octava, 9 = 10ª. */
inline int chromatic (int lead, int generic, const Chord& c, const Scale& s) noexcept
{
    // Especies por orden de preferencia para cada intervalo genérico (unísono … 7ª).
    static constexpr int species[7][3] = { { 0, 0, 0 }, { 2, 1, 3 }, { 4, 3, 3 }, { 5, 6, 4 }, { 7, 6, 8 }, { 9, 8, 8 }, { 10, 11, 9 } };
    const int g = std::abs (generic) % 7, oct = std::abs (generic) / 7, dir = generic < 0 ? -1 : 1;
    const PcMask chordPcs = c.valid() ? (PcMask) (c.tones() | c.writtenTensions()) : 0;
    const PcMask scalePcs = s.valid() ? s.mask : (PcMask) 0;
    auto at = [&] (int q) { return lead + dir * (q + 12 * oct); };
    // 4ª y 5ª: la especie justa gana si está en el acorde o en la escala (evita 5ª aumentadas por una 7ª del acorde).
    if ((g == 3 || g == 4) && has ((PcMask) (chordPcs | scalePcs), at (species[g][0])))
        return at (species[g][0]);
    for (PcMask m : { chordPcs, scalePcs })
        for (int q : species[g])
            if (m != 0 && has (m, at (q)))
                return at (q);
    return lead + dir * (species[g][0] + 12 * oct);
}

/** Acorde que se supone cuando nadie da ninguno: tríada de la escala con la nota de la lead. Se queda la anterior mientras valga;
    si no, por orden de uso: I, IV, V, vi, ii, iii, vii. Con una nota de fuera de la escala no cambia. */
inline Chord impliedChord (int lead, const Scale& s, const Chord& before) noexcept
{
    static constexpr int order[] = { 0, 3, 4, 5, 1, 2, 6 };
    if (lead < 0 || ! s.valid())
        return before;
    if (before.valid() && has (before.tones(), lead) && (before.tones() & ~s.mask) == 0)
        return before;
    const int tonic = 60 + s.tonic;
    for (int degree : order)
    {
        const int root = s.diatonicShift (tonic, degree), third = s.diatonicShift (tonic, degree + 2), fifth = s.diatonicShift (tonic, degree + 4);
        const PcMask m = (PcMask) (bit (root) | bit (third) | bit (fifth));
        if (has (m, lead))
            return chordFrom (pcOf (root), pcOf (root), m);
    }
    return before;
}

inline int chordTone (int lead, int index, const Chord& c) noexcept
{
    if (! c.valid() || index == 0)
        return lead;
    const PcMask m = c.tones();
    int n = lead, k = 0;
    const int dir = index > 0 ? 1 : -1;
    while (k < std::abs (index))
    {
        n += dir;
        if (has (m, n) && pcOf (n) != pcOf (lead))
            ++k;
    }
    return n;
}
}
