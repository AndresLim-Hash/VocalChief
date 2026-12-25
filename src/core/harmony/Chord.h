// PoC-6: acordes y escalas del motor armónico (RF-PRG-02, RF-PRG-03). C++20 sin JUCE ni reservas en las consultas.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace vc::harmony
{
using PcMask = uint16_t; // un bit por clase de altura (0 = C)

constexpr int pcOf (int midi) noexcept { return ((midi % 12) + 12) % 12; }
constexpr PcMask bit (int pc) noexcept { return (PcMask) (1u << pcOf (pc)); }
constexpr bool has (PcMask m, int pc) noexcept { return (m & bit (pc)) != 0; }
constexpr PcMask rotate (PcMask m, int by) noexcept
{
    by = pcOf (by);
    return by == 0 ? m : (PcMask) (((m << by) | (m >> (12 - by))) & 0x0FFF);
}
constexpr int countBits (PcMask m) noexcept
{
    int c = 0;
    for (; m != 0; m &= (PcMask) (m - 1))
        ++c;
    return c;
}

enum class ChordFamily : uint8_t { None, Major, Minor, Dominant, HalfDim, Dim, Aug, Sus, Power };

struct Chord
{
    int root = -1; // 0..11; -1 = sin acorde (N.C.)
    int bass = -1;
    int third = -1, fifth = -1, seventh = -1, sus = -1; // intervalos sobre la raíz; -1 = ausente
    PcMask tensions = 0;                                 // tensiones escritas, relativas a la raíz

    bool valid() const noexcept { return root >= 0; }
    bool operator== (const Chord&) const = default;

    PcMask toneIntervals() const noexcept
    {
        PcMask m = bit (0);
        for (int i : { third, fifth, seventh, sus })
            if (i >= 0)
                m |= bit (i);
        return m;
    }
    PcMask tones() const noexcept { return valid() ? rotate (toneIntervals(), root) : 0; }
    PcMask writtenTensions() const noexcept { return valid() ? rotate (tensions, root) : 0; }

    ChordFamily family() const noexcept
    {
        if (! valid())
            return ChordFamily::None;
        if (third == 4)
            return seventh == 10 ? ChordFamily::Dominant : (fifth == 8 ? ChordFamily::Aug : ChordFamily::Major);
        if (third == 3)
            return fifth == 6 ? (seventh == 10 ? ChordFamily::HalfDim : ChordFamily::Dim) : ChordFamily::Minor;
        return sus >= 0 ? ChordFamily::Sus : ChordFamily::Power;
    }

    /** Colores que un estilo puede añadir aunque no estén escritos (absolutos). Nivel 1: 7ª y 9ª; nivel 2: 11ª y 13ª. */
    PcMask availableColours (int level) const noexcept
    {
        if (level <= 0 || ! valid())
            return 0;
        PcMask l1 = 0, l2 = 0;
        switch (family())
        {
            case ChordFamily::Major:    l1 = (seventh < 0 ? bit (11) : 0) | bit (2); l2 = seventh == 9 ? 0 : bit (9); break;
            case ChordFamily::Minor:    l1 = (seventh < 0 ? bit (10) : 0) | bit (2); l2 = bit (5); break;
            case ChordFamily::Dominant: l1 = bit (2); l2 = bit (9); break;
            case ChordFamily::HalfDim:  l1 = bit (5); l2 = bit (8); break;
            case ChordFamily::Dim:      l1 = seventh < 0 ? bit (9) : 0; break;
            case ChordFamily::Aug:      l1 = bit (2); break;
            case ChordFamily::Sus:      l1 = bit (10) | (sus == 5 ? bit (2) : bit (5)); l2 = bit (9); break;
            case ChordFamily::Power:    l1 = bit (2); break;
            case ChordFamily::None:     break;
        }
        const PcMask m = (PcMask) (l1 | (level >= 2 ? l2 : 0));
        return (PcMask) (rotate (m, root) & ~tones() & ~writtenTensions());
    }
};

//==============================================================================
namespace detail
{
    inline bool eat (std::string_view& s, std::string_view p) noexcept
    {
        if (s.substr (0, p.size()) != p)
            return false;
        s.remove_prefix (p.size());
        return true;
    }

    inline bool parseNote (std::string_view& s, int& pc) noexcept
    {
        if (s.empty())
            return false;
        static constexpr int base[] = { 9, 11, 0, 2, 4, 5, 7 }; // A..G
        const char c = s[0];
        if (c < 'A' || c > 'G')
            return false;
        pc = base[c - 'A'];
        s.remove_prefix (1);
        for (;;)
        {
            if (eat (s, "#") || eat (s, "\xE2\x99\xAF"))
                ++pc;
            else if (eat (s, "b") || eat (s, "\xE2\x99\xAD"))
                --pc;
            else
                break;
        }
        pc = pcOf (pc);
        return true;
    }
}

/** Interpreta un acorde escrito: C, Am7, F/A, Cmaj9, G13, Dsus4, Bdim7, Bm7b5, E7b9, C6/9, Fadd9, N.C. */
inline bool parseChord (std::string_view s, Chord& out) noexcept
{
    using detail::eat;
    while (! s.empty() && s.front() == ' ')
        s.remove_prefix (1);
    while (! s.empty() && s.back() == ' ')
        s.remove_suffix (1);
    Chord c;
    if (s == "N.C." || s == "NC" || s == "N")
    {
        out = c;
        return true;
    }
    if (! detail::parseNote (s, c.root))
        return false;
    c.third = 4;
    c.fifth = 7;
    bool majSeventh = false, dim = false, delta = false;

    if (eat (s, "maj") || eat (s, "Maj") || eat (s, "ma"))
        majSeventh = true;
    else if (eat (s, "\xCE\x94")) // Δ
        majSeventh = delta = true;
    else if (! s.empty() && s[0] == 'M' && (s.size() == 1 || (s[1] >= '0' && s[1] <= '9')))
    {
        s.remove_prefix (1);
        majSeventh = true;
    }
    else if (eat (s, "min") || eat (s, "mi") || eat (s, "m") || eat (s, "-"))
    {
        c.third = 3;
        if (eat (s, "(maj") || eat (s, "Maj") || eat (s, "maj") || eat (s, "M"))
            majSeventh = true;
    }
    else if (eat (s, "dim") || eat (s, "\xC2\xB0") || eat (s, "o"))
    {
        c.third = 3;
        c.fifth = 6;
        dim = true;
    }
    else if (eat (s, "\xC3\xB8")) // ø
    {
        c.third = 3;
        c.fifth = 6;
        c.seventh = 10;
        eat (s, "7");
    }
    else if (eat (s, "aug") || eat (s, "+"))
        c.fifth = 8;

    int ext = 0;
    if (eat (s, "69") || eat (s, "6/9"))
    {
        c.seventh = 9;
        c.tensions |= bit (2);
    }
    else if (eat (s, "13"))
        ext = 13;
    else if (eat (s, "11"))
        ext = 11;
    else if (eat (s, "9"))
        ext = 9;
    else if (eat (s, "7"))
        ext = 7;
    else if (eat (s, "6"))
        c.seventh = 9;
    else if (eat (s, "5"))
        c.third = -1;
    if (ext > 0)
    {
        c.seventh = majSeventh ? 11 : (dim ? 9 : 10);
        if (ext >= 9)
            c.tensions |= bit (2);
        if (ext == 11)
        {
            if (c.third == 4 && ! majSeventh)
            {
                c.third = -1; // C11 = C9sus4
                c.sus = 5;
            }
            else
                c.tensions |= bit (5);
        }
        if (ext == 13)
            c.tensions |= bit (9);
    }
    else if (delta)
        c.seventh = 11;

    while (! s.empty() && s.front() != '/')
    {
        if (eat (s, "(") || eat (s, ")") || eat (s, ",") || eat (s, " "))
            continue;
        if (eat (s, "sus2"))
        {
            c.third = -1;
            c.sus = 2;
        }
        else if (eat (s, "sus4") || eat (s, "sus"))
        {
            c.third = -1;
            c.sus = 5;
        }
        else if (eat (s, "add9") || eat (s, "add2"))
            c.tensions |= bit (2);
        else if (eat (s, "add11") || eat (s, "add4"))
            c.tensions |= bit (5);
        else if (eat (s, "add13") || eat (s, "add6"))
            c.tensions |= bit (9);
        else if (eat (s, "maj7") || eat (s, "M7"))
            c.seventh = 11;
        else if (eat (s, "b5") || eat (s, "-5"))
            c.fifth = 6;
        else if (eat (s, "#5") || eat (s, "+5"))
            c.fifth = 8;
        else if (eat (s, "b9") || eat (s, "-9"))
            c.tensions |= bit (1);
        else if (eat (s, "#9") || eat (s, "+9"))
            c.tensions |= bit (3);
        else if (eat (s, "#11") || eat (s, "+11"))
            c.tensions |= bit (6);
        else if (eat (s, "b13") || eat (s, "-13"))
            c.tensions |= bit (8);
        else if (eat (s, "13"))
            c.tensions |= bit (9);
        else if (eat (s, "11"))
            c.tensions |= bit (5);
        else if (eat (s, "9"))
            c.tensions |= bit (2);
        else if (eat (s, "7"))
            c.seventh = 10;
        else if (eat (s, "alt"))
            c.tensions |= bit (1) | bit (3) | bit (8);
        else if (eat (s, "no3"))
            c.third = -1;
        else if (eat (s, "no5"))
            c.fifth = -1;
        else
            return false;
    }
    c.tensions &= (PcMask) ~c.toneIntervals();
    c.bass = c.root;
    if (eat (s, "/") && ! detail::parseNote (s, c.bass))
        return false;
    if (! s.empty())
        return false;
    out = c;
    return true;
}

inline const char* pcName (int pc) noexcept
{
    static const char* names[] = { "C", "Db", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
    return names[pcOf (pc)];
}

inline std::string noteName (int midi)
{
    return std::string (pcName (midi)) + std::to_string (midi / 12 - 1);
}

//==============================================================================
struct Scale
{
    int tonic = -1;
    PcMask mask = 0; // absoluta

    bool valid() const noexcept { return tonic >= 0; }
    bool contains (int pc) const noexcept { return has (mask, pc); }
    bool operator== (const Scale&) const = default;

    static Scale major (int t) noexcept { return { pcOf (t), rotate (0b101010110101, t) }; }        // 0 2 4 5 7 9 11
    static Scale naturalMinor (int t) noexcept { return { pcOf (t), rotate (0b010110101101, t) }; } // 0 2 3 5 7 8 10

    /** Desplaza `steps` grados de la escala. Una nota fuera de la escala se mueve como su vecina diatónica inferior. */
    int diatonicShift (int midi, int steps) const noexcept
    {
        if (! valid() || steps == 0)
            return midi;
        int anchor = midi;
        while (! contains (anchor))
            --anchor;
        int n = anchor;
        for (int k = 0; k < (steps > 0 ? steps : -steps); ++k)
        {
            do
                n += steps > 0 ? 1 : -1;
            while (! contains (n));
        }
        return n + (midi - anchor);
    }
};

/** "C", "Am", "F# minor", "Bb major", "Ebm". */
inline bool parseKey (std::string_view s, Scale& out) noexcept
{
    int t = 0;
    if (! detail::parseNote (s, t))
        return false;
    while (! s.empty() && s.front() == ' ')
        s.remove_prefix (1);
    if (s.empty() || s == "major" || s == "maj" || s == "M")
        out = Scale::major (t);
    else if (s == "m" || s == "minor" || s == "min")
        out = Scale::naturalMinor (t);
    else
        return false;
    return true;
}
}
