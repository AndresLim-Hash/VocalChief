// Corpus de progresiones y melodías generadas (PoC-6), compartido con la PoC-5.
#pragma once

#include "core/harmony/Arranger.h"

#include <algorithm>
#include <cstdint>
#include <sstream>
#include <string>
#include <vector>

namespace corpus
{
using namespace vc::harmony;

//==============================================================================
// Corpus
struct Song
{
    std::string name;
    Scale scale;
    Tessitura tess;
    std::vector<std::string> chordText;
    std::vector<ChordEvent> chords;
    std::vector<LeadEvent> notes;
};

struct Rng
{
    uint64_t s;
    uint32_t next() { s = s * 6364136223846793005ULL + 1442695040888963407ULL; return (uint32_t) (s >> 33); }
    int below (int n) { return (int) (next() % (uint32_t) n); }
    double unit() { return (double) next() / 4294967296.0; }
};

inline std::string transposeText (const std::string& t, int k)
{
    auto note = [&] (std::string_view s, size_t& used) {
        int pc = 0;
        std::string_view r = s;
        vc::harmony::detail::parseNote (r, pc);
        used = s.size() - r.size();
        return std::string (pcName (pc + k));
    };
    size_t used = 0;
    std::string out = note (t, used);
    std::string rest = t.substr (used);
    const size_t slash = rest.find ('/');
    if (slash != std::string::npos && slash + 1 < rest.size() && rest[slash + 1] >= 'A' && rest[slash + 1] <= 'G')
    {
        size_t u2 = 0;
        const std::string bass = note (std::string_view (rest).substr (slash + 1), u2);
        rest = rest.substr (0, slash + 1) + bass + rest.substr (slash + 1 + u2);
    }
    return out + rest;
}

struct ProgDef
{
    const char* name;
    const char* key; // en C / Am
    const char* chords;
};

inline const ProgDef kProgs[] = {
    { "I-V-vi-IV", "C", "C G Am F" },
    { "vi-IV-I-V", "Am", "Am F C G" },
    { "I-vi-IV-V", "C", "C Am F G" },
    { "ii-V-I", "C", "Dm7 G7 Cmaj7 Cmaj7" },
    { "R&B ext", "C", "Cmaj9 Am11 Dm9 G13" },
    { "menor i-iv-V", "Am", "Am Dm E7 Am" },
    { "blues", "C", "C7 F7 C7 G7 F7 C7 G7 C7" },
    { "dominantes sec.", "C", "C A7 Dm G7" },
    { "préstamo", "C", "C Fm C Bb" },
    { "bajo con barra", "C", "C G/B Am G F C/E Dm G" },
    { "sus", "C", "Csus4 C Gsus4 G7" },
    { "dim de paso", "C", "C C#dim7 Dm7 G7" },
    { "ii-V menor", "Am", "Bm7b5 E7b9 Am Am" },
    { "aumentado", "C", "C Caug Am F" },
    { "jazz turnaround", "C", "Cmaj7 Am7 Dm7 G7 Em7 A7 Dm7 G7" },
    { "góspel", "C", "C C/E F F#dim7 C/G A7 Dm7 G7" },
    { "pop color", "C", "Cadd9 G Am7 Fmaj7" },
    { "jazz en G", "G", "Am7 D9 Gmaj7 Cmaj7 F#m7b5 B7 Em Em" },
    { "sexta y sus", "C", "C6 Am7 Dm9 G7sus4" },
};

inline const Tessitura kTess[] = { { 45, 62 }, { 50, 67 }, { 55, 72 }, { 62, 79 } };
inline const char* kTessName[] = { "Bajo", "Tenor", "Alto", "Soprano" };

// Patrones rítmicos por acorde (en negras); los de 0,25 crean adornos breves a 110 BPM (136 ms).
inline const std::vector<std::vector<double>> kRhythms = {
    { 4 }, { 2, 2 }, { 2, 1, 1 }, { 1, 1, 1, 1 }, { 1, 0.5, 0.5, 2 }, { 1, 0.25, 0.25, 0.5, 2 }, { 1.5, 0.5, 1, 1 }, { 0.5, 0.5, 1, 0.25, 0.25, 1.5 },
};

inline Song makeSong (const ProgDef& p, int transpose, int tessIdx, int nChords, uint64_t seed, double bpm = 110.0)
{
    Song s;
    s.name = std::string (p.name) + " +" + std::to_string (transpose) + " " + kTessName[tessIdx];
    Scale key;
    parseKey (p.key, key);
    key = key.mask == Scale::major (key.tonic).mask ? Scale::major (key.tonic + transpose) : Scale::naturalMinor (key.tonic + transpose);
    s.scale = key;
    s.tess = kTess[tessIdx];
    std::vector<std::string> prog;
    {
        std::istringstream is (p.chords);
        std::string c;
        while (is >> c)
            prog.push_back (transposeText (c, transpose));
    }
    Rng rng { seed * 2654435761ULL + 12345 };
    const double beat = 60.0 / bpm;
    double t = 0.0;
    int prevNote = (s.tess.lo + s.tess.hi) / 2;
    for (int j = 0; j < nChords; ++j)
    {
        const std::string& txt = prog[(size_t) j % prog.size()];
        ChordEvent ce;
        parseChord (txt, ce.chord);
        ce.first = (int) s.notes.size();
        const PcMask tones = ce.chord.tones();
        const auto& rh = kRhythms[(size_t) rng.below ((int) kRhythms.size())];
        for (size_t k = 0; k < rh.size(); ++k)
        {
            int n = prevNote;
            if (k == 0 || rng.unit() < 0.35)
            {
                // Nota del acorde más cercana (a veces la segunda más cercana); a veces un salto mayor.
                std::vector<int> cands;
                for (int x = s.tess.lo; x <= s.tess.hi; ++x)
                    if (has (tones, x))
                        cands.push_back (x);
                std::sort (cands.begin(), cands.end(), [&] (int a, int b) { return std::abs (a - prevNote) < std::abs (b - prevNote) || (std::abs (a - prevNote) == std::abs (b - prevNote) && a < b); });
                const int pick = rng.unit() < 0.06 ? std::min ((int) cands.size() - 1, 3 + rng.below (2)) : rng.below (std::min (2, (int) cands.size()));
                n = cands[(size_t) pick];
            }
            else
            {
                const int dir = (prevNote > s.tess.hi - 3) ? -1 : (prevNote < s.tess.lo + 3 ? 1 : (rng.below (2) ? 1 : -1));
                n = key.diatonicShift (prevNote, dir);
                n = std::clamp (n, s.tess.lo, s.tess.hi);
            }
            LeadEvent e;
            e.start = t;
            e.dur = rh[k] * beat;
            e.lead = n;
            e.chord = j;
            s.notes.push_back (e);
            t += e.dur;
            prevNote = n;
        }
        ce.count = (int) s.notes.size() - ce.first;
        s.chords.push_back (ce);
        s.chordText.push_back (txt);
    }
    return s;
}
}
