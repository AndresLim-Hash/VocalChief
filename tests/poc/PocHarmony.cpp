// PoC-6: banco de medida del motor armónico. Comprueba RNF-07 y los criterios de aceptación 2 (continuidad, sin cruces)
// y 3 (alternativas distintas, persistentes y deterministas) sobre un corpus de progresiones con melodías generadas, y
// escribe MIDI y WAV de escucha. Uso: VcPocHarmony [dirAudio]. Devuelve 0 si todos los criterios se cumplen.
#include "core/harmony/Arranger.h"
#include "core/harmony/LiveHarmonizer.h"
#include "core/harmony/VoiceModes.h"

#include "Wav.h"

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <new>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

static std::atomic<long> g_allocs { 0 };
static std::atomic<bool> g_countAllocs { false };
void* operator new (std::size_t n)
{
    if (g_countAllocs.load (std::memory_order_relaxed))
        g_allocs.fetch_add (1, std::memory_order_relaxed);
    if (void* p = std::malloc (n == 0 ? 1 : n))
        return p;
    throw std::bad_alloc();
}
void operator delete (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }

using namespace vc::harmony;

namespace
{
int g_fail = 0, g_checks = 0;
void check (bool ok, const std::string& what)
{
    ++g_checks;
    if (! ok)
    {
        ++g_fail;
        std::printf ("- **FALLO**: %s\n", what.c_str());
    }
}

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

std::string transposeText (const std::string& t, int k)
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

const ProgDef kProgs[] = {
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

const Tessitura kTess[] = { { 45, 62 }, { 50, 67 }, { 55, 72 }, { 62, 79 } };
const char* kTessName[] = { "Bajo", "Tenor", "Alto", "Soprano" };

// Patrones rítmicos por acorde (en negras); los de 0,25 crean adornos breves a 110 BPM (136 ms).
const std::vector<std::vector<double>> kRhythms = {
    { 4 }, { 2, 2 }, { 2, 1, 1 }, { 1, 1, 1, 1 }, { 1, 0.5, 0.5, 2 }, { 1, 0.25, 0.25, 0.5, 2 }, { 1.5, 0.5, 1, 1 }, { 0.5, 0.5, 1, 0.25, 0.25, 1.5 },
};

Song makeSong (const ProgDef& p, int transpose, int tessIdx, int nChords, uint64_t seed, double bpm = 110.0)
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

//==============================================================================
// Métricas
struct Stats
{
    long boundaries = 0, boundaryLeaps = 0, innerTransitions = 0, innerLeaps = 0, crossings = 0, clashes = 0, unisons = 0;
    long headEvents = 0, thirdMissing = 0, harmonyNotes = 0, outsideChord = 0, outsideScale = 0;
    long transitions = 0, par58 = 0, par36 = 0, voiceMoves = 0, held = 0;
    double movement = 0.0;
    void add (const Stats& o)
    {
        boundaries += o.boundaries; boundaryLeaps += o.boundaryLeaps; innerTransitions += o.innerTransitions; innerLeaps += o.innerLeaps;
        crossings += o.crossings; clashes += o.clashes; unisons += o.unisons; headEvents += o.headEvents; thirdMissing += o.thirdMissing;
        harmonyNotes += o.harmonyNotes; outsideChord += o.outsideChord; outsideScale += o.outsideScale; transitions += o.transitions;
        par58 += o.par58; par36 += o.par36; voiceMoves += o.voiceMoves; held += o.held; movement += o.movement;
    }
};

/** `exempt[j]`: el acorde j usa la alternativa D (sus saltos no cuentan para el criterio 2). */
Stats measure (const Song& s, const std::vector<Voicing>& path, int nv, const std::vector<bool>* exempt = nullptr)
{
    Stats st;
    for (size_t i = 0; i < path.size(); ++i)
    {
        const Voicing& v = path[i];
        const LeadEvent& e = s.notes[i];
        const Chord& ch = s.chords[(size_t) e.chord].chord;
        for (int k = 0; k + 1 < nv; ++k)
            st.crossings += v.n[(size_t) k] <= v.n[(size_t) k + 1];
        PcMask present = bit (e.lead);
        for (int k = 0; k < nv; ++k)
        {
            const int x = v.n[(size_t) k];
            const int d = std::abs (x - e.lead);
            st.unisons += d == 0;
            st.clashes += d % 12 == 1;
            ++st.harmonyNotes;
            st.outsideChord += ! has ((PcMask) (ch.tones() | ch.writtenTensions()), x);
            st.outsideScale += ! s.scale.contains (x) && ! has (ch.tones(), x);
            present |= bit (x);
        }
        const bool head = i == 0 || s.notes[i - 1].chord != e.chord;
        if (head)
        {
            ++st.headEvents;
            const int need = ch.third >= 0 ? ch.root + ch.third : (ch.sus >= 0 ? ch.root + ch.sus : -1);
            st.thirdMissing += need >= 0 && ! has (present, need);
        }
        if (i == 0)
            continue;
        const Voicing& a = path[i - 1];
        const bool ex = exempt != nullptr && ((*exempt)[(size_t) e.chord] || (*exempt)[(size_t) s.notes[i - 1].chord]);
        int leaps = 0;
        for (int k = 0; k < nv; ++k)
        {
            const int d = std::abs (v.n[(size_t) k] - a.n[(size_t) k]);
            leaps += d > 7;
            st.movement += d;
            st.voiceMoves += 1;
            st.held += d == 0;
        }
        if (head)
        {
            ++st.boundaries;
            st.boundaryLeaps += ex ? 0 : leaps;
        }
        else
        {
            ++st.innerTransitions;
            st.innerLeaps += ex ? 0 : leaps;
        }
        ++st.transitions;
        const int la = s.notes[i - 1].lead, lb = e.lead;
        auto at = [&] (const Voicing& w, int lead, int idx) { return idx == nv ? lead : (int) w.n[(size_t) idx]; };
        for (int p = 0; p <= nv; ++p)
            for (int q = p + 1; q <= nv; ++q)
            {
                const int ap = at (a, la, p), aq = at (a, la, q), bp = at (v, lb, p), bq = at (v, lb, q);
                const int dp = bp - ap, dq = bq - aq;
                if (dp == 0 || dq == 0 || (dp > 0) != (dq > 0))
                    continue;
                const int i0 = std::abs (ap - aq) % 12, i1 = std::abs (bp - bq) % 12;
                if (i0 == i1 && (i0 == 7 || i0 == 0))
                    ++st.par58;
                else if (isThirdOrSixth (i0) && isThirdOrSixth (i1))
                    ++st.par36;
            }
    }
    return st;
}

uint64_t fnv (uint64_t h, int x)
{
    h ^= (uint64_t) (uint32_t) x;
    return h * 1099511628211ULL;
}

uint64_t hashArrangement (const Arrangement& a)
{
    uint64_t h = 1469598103934665603ULL;
    for (const auto& v : a.path)
        for (auto x : v.n)
            h = fnv (h, x);
    for (const auto& o : a.options)
        for (const auto& seq : o)
            for (const auto& v : seq)
                for (auto x : v.n)
                    h = fnv (h, x);
    return h;
}

//==============================================================================
// Persistencia del proyecto (texto versionado): progresión, notas, estilo, voces, tonalidad y selecciones fijadas.
std::string serialize (const Song& s, StyleId style, int nv, const std::vector<Pin>& pins)
{
    std::ostringstream o;
    o.precision (17);
    o << "VCARR 1\nstyle " << (int) style << "\nvoices " << nv << "\nkey " << s.scale.tonic << ' ' << s.scale.mask << "\ntess " << s.tess.lo << ' '
      << s.tess.hi << '\n';
    for (const auto& c : s.chordText)
        o << "chord " << c << '\n';
    for (const auto& n : s.notes)
        o << "note " << n.start << ' ' << n.dur << ' ' << n.lead << ' ' << n.chord << '\n';
    for (const auto& p : pins)
    {
        o << "pin " << p.chord << ' ' << altLetter (p.alt);
        for (const auto& v : p.voicings)
            for (auto x : v.n)
                o << ' ' << (int) x;
        o << '\n';
    }
    return o.str();
}

bool deserialize (const std::string& text, Song& s, StyleId& style, int& nv, std::vector<Pin>& pins)
{
    std::istringstream is (text);
    std::string line, tag;
    s = {};
    pins.clear();
    std::getline (is, line);
    if (line != "VCARR 1")
        return false;
    while (std::getline (is, line))
    {
        std::istringstream ls (line);
        ls >> tag;
        if (tag == "style") { int v; ls >> v; style = (StyleId) v; }
        else if (tag == "voices") ls >> nv;
        else if (tag == "key") { int m; ls >> s.scale.tonic >> m; s.scale.mask = (PcMask) m; }
        else if (tag == "tess") ls >> s.tess.lo >> s.tess.hi;
        else if (tag == "chord")
        {
            std::string c;
            ls >> c;
            ChordEvent ce;
            if (! parseChord (c, ce.chord))
                return false;
            s.chordText.push_back (c);
            s.chords.push_back (ce);
        }
        else if (tag == "note")
        {
            LeadEvent e;
            ls >> e.start >> e.dur >> e.lead >> e.chord;
            s.notes.push_back (e);
        }
        else if (tag == "pin")
        {
            Pin p;
            char a;
            ls >> p.chord >> a;
            p.alt = (Alt) (a - 'A');
            int x;
            std::vector<int> xs;
            while (ls >> x)
                xs.push_back (x);
            for (size_t i = 0; i + kMaxVoices <= xs.size(); i += kMaxVoices)
            {
                Voicing v;
                for (int k = 0; k < kMaxVoices; ++k)
                    v.n[(size_t) k] = (int8_t) xs[i + (size_t) k];
                p.voicings.push_back (v);
            }
            pins.push_back (p);
        }
    }
    for (size_t i = 0; i < s.notes.size(); ++i)
    {
        auto& ce = s.chords[(size_t) s.notes[i].chord];
        if (ce.count == 0)
            ce.first = (int) i;
        ++ce.count;
    }
    return true;
}

Arrangement runArranger (Song& s, StyleId style, int nv, const std::vector<Pin>& pins, int beam = 32, int candidates = 192, float* cost = nullptr,
                         bool options = true)
{
    Arranger ar;
    ArrangerConfig cfg;
    cfg.style = style;
    cfg.nVoices = nv;
    cfg.scale = s.scale;
    cfg.tessitura = s.tess;
    cfg.beam = beam;
    cfg.candidates = candidates;
    cfg.computeOptions = options;
    ar.configure (cfg);
    ar.classify (s.notes, s.chords);
    Arrangement a = ar.arrange (s.notes, s.chords, pins);
    if (cost != nullptr)
        *cost = ar.pathCost (s.notes, s.chords, a.path, Alt::A);
    return a;
}

//==============================================================================
// MIDI (SMF tipo 1) y WAV de escucha
void writeVarLen (std::vector<uint8_t>& b, uint32_t v)
{
    uint8_t tmp[5];
    int n = 0;
    tmp[n++] = (uint8_t) (v & 0x7F);
    while ((v >>= 7) != 0)
        tmp[n++] = (uint8_t) ((v & 0x7F) | 0x80);
    while (n > 0)
        b.push_back (tmp[--n]);
}

struct NoteOut
{
    double start, dur;
    int pitch, vel;
};

std::vector<std::vector<NoteOut>> voiceNotes (const Song& s, const std::vector<Voicing>& path, int nv)
{
    std::vector<std::vector<NoteOut>> tracks ((size_t) nv + 1);
    for (size_t i = 0; i < s.notes.size(); ++i)
    {
        const auto& e = s.notes[i];
        tracks[0].push_back ({ e.start, e.dur, e.lead, 100 });
        for (int k = 0; k < nv; ++k)
        {
            auto& tr = tracks[(size_t) k + 1];
            const int x = path[i].n[(size_t) k];
            if (! tr.empty() && tr.back().pitch == x && std::abs (tr.back().start + tr.back().dur - e.start) < 1e-6)
                tr.back().dur += e.dur; // nota mantenida: una sola nota
            else
                tr.push_back ({ e.start, e.dur, x, 80 });
        }
    }
    return tracks;
}

bool writeMidi (const std::string& path, const Song& s, const std::vector<Voicing>& pathV, int nv, double bpm, const std::vector<std::string>& marks)
{
    const int ppq = 480;
    const double tps = ppq * bpm / 60.0;
    auto tracks = voiceNotes (s, pathV, nv);
    std::vector<std::vector<uint8_t>> chunks;
    {
        std::vector<uint8_t> b;
        writeVarLen (b, 0);
        const uint32_t us = (uint32_t) std::lround (60000000.0 / bpm);
        b.insert (b.end(), { 0xFF, 0x51, 0x03, (uint8_t) (us >> 16), (uint8_t) (us >> 8), (uint8_t) us });
        // Nombres de acorde como marcadores.
        uint32_t last = 0;
        for (size_t j = 0; j < s.chords.size(); ++j)
        {
            const uint32_t tick = (uint32_t) std::lround (s.notes[(size_t) s.chords[j].first].start * tps);
            std::string txt = s.chordText[j] + (j < marks.size() ? marks[j] : std::string());
            writeVarLen (b, tick - last);
            last = tick;
            b.push_back (0xFF);
            b.push_back (0x06);
            writeVarLen (b, (uint32_t) txt.size());
            b.insert (b.end(), txt.begin(), txt.end());
        }
        writeVarLen (b, 0);
        b.insert (b.end(), { 0xFF, 0x2F, 0x00 });
        chunks.push_back (b);
    }
    const char* names[] = { "Lead", "H1", "H2", "H3", "H4" };
    for (size_t t = 0; t < tracks.size(); ++t)
    {
        struct Ev { uint32_t tick; int on; int pitch, vel; };
        std::vector<Ev> evs;
        for (const auto& n : tracks[t])
        {
            evs.push_back ({ (uint32_t) std::lround (n.start * tps), 1, n.pitch, n.vel });
            evs.push_back ({ (uint32_t) std::lround ((n.start + n.dur) * tps), 0, n.pitch, 0 });
        }
        std::stable_sort (evs.begin(), evs.end(), [] (const Ev& a, const Ev& b) { return a.tick < b.tick || (a.tick == b.tick && a.on < b.on); });
        std::vector<uint8_t> b;
        writeVarLen (b, 0);
        const std::string nm = names[t];
        b.push_back (0xFF);
        b.push_back (0x03);
        writeVarLen (b, (uint32_t) nm.size());
        b.insert (b.end(), nm.begin(), nm.end());
        uint32_t last = 0;
        const uint8_t ch = (uint8_t) t;
        for (const auto& e : evs)
        {
            writeVarLen (b, e.tick - last);
            last = e.tick;
            b.push_back ((uint8_t) ((e.on ? 0x90 : 0x80) | ch));
            b.push_back ((uint8_t) e.pitch);
            b.push_back ((uint8_t) e.vel);
        }
        writeVarLen (b, 0);
        b.insert (b.end(), { 0xFF, 0x2F, 0x00 });
        chunks.push_back (b);
    }
    FILE* f = std::fopen (path.c_str(), "wb");
    if (f == nullptr)
        return false;
    auto be32 = [f] (uint32_t v) { uint8_t x[4] = { (uint8_t) (v >> 24), (uint8_t) (v >> 16), (uint8_t) (v >> 8), (uint8_t) v }; std::fwrite (x, 1, 4, f); };
    auto be16 = [f] (uint16_t v) { uint8_t x[2] = { (uint8_t) (v >> 8), (uint8_t) v }; std::fwrite (x, 1, 2, f); };
    std::fwrite ("MThd", 1, 4, f);
    be32 (6);
    be16 (1);
    be16 ((uint16_t) chunks.size());
    be16 ((uint16_t) ppq);
    for (const auto& c : chunks)
    {
        std::fwrite ("MTrk", 1, 4, f);
        be32 ((uint32_t) c.size());
        std::fwrite (c.data(), 1, c.size(), f);
    }
    std::fclose (f);
    return true;
}

void renderWav (const std::string& path, const Song& s, const std::vector<Voicing>& pathV, int nv)
{
    const int sr = 44100;
    auto tracks = voiceNotes (s, pathV, nv);
    const double total = s.notes.back().start + s.notes.back().dur + 0.5;
    std::vector<float> out ((size_t) (total * sr) * 2, 0.0f);
    const float pans[] = { 0.5f, 0.2f, 0.8f, 0.35f, 0.65f };
    for (size_t t = 0; t < tracks.size(); ++t)
    {
        const float gain = t == 0 ? 0.22f : 0.11f;
        for (const auto& n : tracks[t])
        {
            const double f0 = 440.0 * std::pow (2.0, (n.pitch - 69) / 12.0);
            const int a = (int) (n.start * sr), len = (int) (n.dur * sr), rel = (int) (0.06 * sr);
            double ph = 0.0;
            for (int i = 0; i < len + rel && (size_t) (a + i) * 2 + 1 < out.size(); ++i)
            {
                const double tt = (double) i / sr;
                const double env = std::min (1.0, tt / 0.03) * (i < len ? 1.0 : std::max (0.0, 1.0 - (double) (i - len) / rel));
                const double vib = 1.0 + 0.004 * std::sin (2.0 * 3.14159265 * 5.5 * tt) * std::min (1.0, tt / 0.3);
                ph += 2.0 * 3.14159265 * f0 * vib / sr;
                double x = 0.0;
                for (int h = 1; h <= 6; ++h)
                    x += std::sin (ph * h) / std::pow ((double) h, 1.6) * (h == 2 ? 0.7 : 1.0);
                const float y = (float) (x * env) * gain;
                out[(size_t) (a + i) * 2] += y * (1.0f - pans[t]);
                out[(size_t) (a + i) * 2 + 1] += y * pans[t];
            }
        }
    }
    poc::writeWav (path, out, 2, sr);
}

Song corpus0 (int q)
{
    return makeSong (kProgs[(size_t) q % 19], (q * 5) % 12, q % 4, 16, 500 + (uint64_t) q);
}

double ms (std::chrono::steady_clock::duration d) { return std::chrono::duration<double, std::milli> (d).count(); }

double pct (long a, long b) { return b > 0 ? 100.0 * (double) a / (double) b : 0.0; }

double percentile (std::vector<double> v, double q)
{
    if (v.empty())
        return 0.0;
    std::sort (v.begin(), v.end());
    return v[(size_t) std::min ((double) v.size() - 1.0, q * (double) (v.size() - 1) + 0.5)];
}
}

//==============================================================================
int main (int argc, char** argv)
{
    const std::string audioDir = argc > 1 ? argv[1] : "";
    if (audioDir == "leaps")
    {
        // Diagnóstico: en cada salto > 5ª del arreglo base, ¿cuánto se movió la lead y quedaba algún candidato sin salto?
        for (int si : { (int) StyleId::Close, (int) StyleId::Natural, (int) StyleId::Pop })
        {
            std::map<int, long> byLead;
            long leaps = 0, reachable = 0;
            for (size_t c = 0; c < 304; c += 3)
            {
                Song s = makeSong (kProgs[(c / 16) % 19], (int) ((c / 4) % 4) * 3, (int) (c % 4), 16, c + 1);
                const Arrangement a = runArranger (s, (StyleId) si, 4, {});
                const Profile pr = makeProfile (makeStyle ((StyleId) si), Alt::A, 4);
                for (size_t i = 1; i < a.path.size(); ++i)
                {
                    int worst = 0;
                    for (int k = 0; k < 4; ++k)
                        worst = std::max (worst, std::abs (a.path[i].n[(size_t) k] - a.path[i - 1].n[(size_t) k]));
                    if (worst <= 7)
                        continue;
                    ++leaps;
                    byLead[std::min (12, std::abs (s.notes[i].lead - s.notes[i - 1].lead))]++;
                    EventCtx e;
                    e.chord = s.chords[(size_t) s.notes[i].chord].chord;
                    e.scale = s.scale;
                    e.lead = s.notes[i].lead;
                    e.prevLead = s.notes[i - 1].lead;
                    bool any = false;
                    enumerateVoicings (pr, e, s.tess, [&] (const Voicing& v) {
                        bool ok = true;
                        for (int k = 0; k < 4; ++k)
                            ok = ok && std::abs (v.n[(size_t) k] - a.path[i - 1].n[(size_t) k]) <= 7;
                        any = any || ok;
                    });
                    reachable += any;
                }
            }
            std::printf ("%s: %ld saltos; con algún candidato sin salto desde el voicing anterior: %ld. Salto de la lead:", std::string (makeStyle ((StyleId) si).name).c_str(), leaps, reachable);
            for (auto [k, v] : byLead)
                std::printf (" %d→%ld", k, v);
            std::printf ("\n");
        }
        return 0;
    }
    if (audioDir == "perf")
    {
        // Diagnóstico de coste: candidatos por evento y tiempo de un arreglo de 16 acordes por estilo.
        for (int si = 0; si < (int) StyleId::Count; ++si)
        {
            Song s = makeSong (kProgs[14], 2, 2, 16, 99);
            const Style st = makeStyle ((StyleId) si);
            long cnt[4] = {};
            for (int a = 0; a < 4; ++a)
            {
                const Profile pr = makeProfile (st, (Alt) a, 4);
                for (const auto& e : s.notes)
                {
                    EventCtx c;
                    c.chord = s.chords[(size_t) e.chord].chord;
                    c.scale = s.scale;
                    c.lead = e.lead;
                    cnt[a] += enumerateVoicings (pr, c, s.tess, [] (const Voicing&) {});
                }
            }
            std::printf ("%s: %zu notas; candidatos medios A %ld B %ld C %ld D %ld\n", std::string (st.name).c_str(), s.notes.size(),
                         cnt[0] / (long) s.notes.size(), cnt[1] / (long) s.notes.size(), cnt[2] / (long) s.notes.size(), cnt[3] / (long) s.notes.size());
            float ref = 0.0f;
            for (int cands : { 192 })
                for (int beam : { 16, 32, 64 })
                {
                    // Frente al Viterbi exacto (todos los candidatos y todos los estados), en 16 canciones distintas.
                    double sumRel = 0.0, worstRel = 0.0, tsum = 0.0;
                    for (int q = 0; q < 16; ++q)
                    {
                        Song s2 = corpus0 (q);
                        float cx = 0.0f, c = 0.0f;
                        runArranger (s2, (StyleId) si, 4, {}, 0, 100000, &cx);
                        const auto t0 = std::chrono::steady_clock::now();
                        runArranger (s2, (StyleId) si, 4, {}, beam, cands, &c);
                        tsum += ms (std::chrono::steady_clock::now() - t0);
                        const double rel = (c - cx) / std::max (1.0f, std::abs (cx));
                        sumRel += rel;
                        worstRel = std::max (worstRel, rel);
                    }
                    std::printf ("  candidatos %3d, haz %2d: coste +%.2f %% de media (peor +%.2f %%) frente al exacto; %.1f ms por arreglo de 16 acordes con alternativas\n",
                                 cands, beam, 100.0 * sumRel / 16.0, 100.0 * worstRel, tsum / 16.0);
                }
            (void) ref;
        }
        return 0;
    }
    std::printf ("# VcPocHarmony: motor armónico (PoC-6)\n\n");

    //--------------------------------------------------------------------------
    std::printf ("## Pruebas unitarias\n\n");
    {
        struct Case { const char* txt; int root, third, fifth, seventh, sus; PcMask tens; int bass; ChordFamily fam; };
        const Case cases[] = {
            { "C", 0, 4, 7, -1, -1, 0, 0, ChordFamily::Major },
            { "Am7", 9, 3, 7, 10, -1, 0, 9, ChordFamily::Minor },
            { "F/A", 5, 4, 7, -1, -1, 0, 9, ChordFamily::Major },
            { "Cmaj9", 0, 4, 7, 11, -1, bit (2), 0, ChordFamily::Major },
            { "G13", 7, 4, 7, 10, -1, (PcMask) (bit (2) | bit (9)), 7, ChordFamily::Dominant },
            { "Dsus4", 2, -1, 7, -1, 5, 0, 2, ChordFamily::Sus },
            { "Bdim7", 11, 3, 6, 9, -1, 0, 11, ChordFamily::Dim },
            { "Bm7b5", 11, 3, 6, 10, -1, 0, 11, ChordFamily::HalfDim },
            { "E7b9", 4, 4, 7, 10, -1, bit (1), 4, ChordFamily::Dominant },
            { "C6/9", 0, 4, 7, 9, -1, bit (2), 0, ChordFamily::Major },
            { "Fadd9", 5, 4, 7, -1, -1, bit (2), 5, ChordFamily::Major },
            { "Ebm(maj7)", 3, 3, 7, 11, -1, 0, 3, ChordFamily::Minor },
            { "Caug", 0, 4, 8, -1, -1, 0, 0, ChordFamily::Aug },
            { "G7sus4", 7, -1, 7, 10, 5, 0, 7, ChordFamily::Sus },
            { "C11", 0, -1, 7, 10, 5, bit (2), 0, ChordFamily::Sus },
            { "C#m7", 1, 3, 7, 10, -1, 0, 1, ChordFamily::Minor },
            { "Bb7#9", 10, 4, 7, 10, -1, bit (3), 10, ChordFamily::Dominant },
            { "Gb5", 6, -1, 7, -1, -1, 0, 6, ChordFamily::Power },
            { "Am7/G", 9, 3, 7, 10, -1, 0, 7, ChordFamily::Minor },
            { "CΔ", 0, 4, 7, 11, -1, 0, 0, ChordFamily::Major },
            { "F#ø", 6, 3, 6, 10, -1, 0, 6, ChordFamily::HalfDim },
        };
        for (const auto& c : cases)
        {
            Chord ch;
            const bool ok = parseChord (c.txt, ch);
            check (ok && ch.root == c.root && ch.third == c.third && ch.fifth == c.fifth && ch.seventh == c.seventh && ch.sus == c.sus
                       && ch.tensions == c.tens && ch.bass == c.bass && ch.family() == c.fam,
                   std::string ("acorde ") + c.txt);
        }
        Chord bad;
        check (! parseChord ("H7", bad) && ! parseChord ("Cxyz", bad), "acordes inválidos rechazados");
        Chord nc;
        check (parseChord ("N.C.", nc) && ! nc.valid(), "N.C.");
        Scale sc;
        check (parseKey ("Am", sc) && sc == Scale::naturalMinor (9) && parseKey ("F# major", sc) && sc.tonic == 6, "tonalidades");

        // Modos por voz.
        const Scale cMaj = Scale::major (0);
        Chord cmaj, a7, g7;
        parseChord ("C", cmaj);
        parseChord ("A7", a7);
        parseChord ("G7", g7);
        check (diatonic (64, 2, cMaj) == 67 && diatonic (65, 2, cMaj) == 69 && diatonic (71, 2, cMaj) == 74 && diatonic (60, -2, cMaj) == 57,
               "Diatónico: 3ª de la escala");
        check (diatonic (61, 2, cMaj) == 65, "Diatónico: nota fuera de la escala");
        check (chromatic (64, 2, cmaj, cMaj) == 67 && chromatic (61, 2, a7, cMaj) == 64 && chromatic (64, 2, a7, cMaj) == 67,
               "Cromático: la especie la elige el acorde");
        check (chromatic (69, 4, g7, cMaj) == 76 && chromatic (60, -7, cmaj, cMaj) == 48, "Cromático: 5ª y octava");
        check (chordTone (64, 1, cmaj) == 67 && chordTone (64, 2, cmaj) == 72 && chordTone (64, -1, cmaj) == 60 && chordTone (65, 1, cmaj) == 67,
               "Nota de acorde");
        check (fixedInterval (60, 7) == 67, "Intervalo fijo");
        std::printf ("%d comprobaciones de acordes, tonalidades y modos por voz.\n", g_checks);
    }

    //--------------------------------------------------------------------------
    // Corpus: 19 progresiones × 4 tonalidades × 4 tesituras, 16 acordes cada una.
    std::vector<Song> corpus;
    {
        uint64_t seed = 1;
        for (const auto& p : kProgs)
            for (int tr : { 0, 3, 7, 10 })
                for (int ti = 0; ti < 4; ++ti)
                    corpus.push_back (makeSong (p, tr, ti, 16, seed++));
    }
    long totalNotes = 0;
    for (const auto& s : corpus)
        totalNotes += (long) s.notes.size();
    std::printf ("\n## Corpus\n\n%zu canciones de 16 acordes (19 progresiones × 4 tonalidades × 4 tesituras), %ld notas de lead "
                 "(1–6 por acorde, con adornos de 136 ms y saltos ocasionales de hasta una 6ª).\n",
                 corpus.size(), totalNotes);

    //--------------------------------------------------------------------------
    std::printf ("\n## Criterio 2: continuidad y cruces (STUDIO, arreglo base = A)\n\n");
    std::printf ("| Estilo | Voces | Saltos > 5ª en cambio de acorde | Saltos > 5ª dentro del acorde | Cruces | Choques con la lead | 3ª ausente | "
                 "Notas fuera del acorde | Fuera de tonalidad | Mov. medio (st) | Notas mantenidas | 5ª/8ª paralelas | 3ª/6ª paralelas |\n"
                 "|---|---|---|---|---|---|---|---|---|---|---|---|---|\n");
    struct AltStats
    {
        long chords = 0, distinct = 0, fallback = 0;
        double minDist = 1e9, sumDist = 0;
        long pairs = 0;
        void add (const AltStats& o)
        {
            chords += o.chords; distinct += o.distinct; fallback += o.fallback; minDist = std::min (minDist, o.minDist); sumDist += o.sumDist; pairs += o.pairs;
        }
    };
    struct StyleResult
    {
        Stats base[2], mixed;
        AltStats alt;
    };
    std::vector<StyleResult> results ((size_t) StyleId::Count);
    {
        // Un hilo por estilo; cada hilo usa sus propios Arranger, así que el resultado no depende del reparto.
        std::vector<std::thread> pool;
        for (int si = 0; si < (int) StyleId::Count; ++si)
            pool.emplace_back ([&, si] {
                StyleResult& R = results[(size_t) si];
                for (int vi = 0; vi < 2; ++vi)
                {
                    const int nv = vi == 0 ? 4 : 2;
                    for (auto s : corpus)
                    {
                        const Arrangement a = runArranger (s, (StyleId) si, nv, {});
                        R.base[vi].add (measure (s, a.path, nv));
                        if (nv != 4)
                            continue;
                        for (size_t j = 0; j < s.chords.size(); ++j)
                        {
                            const auto& o = a.options[j];
                            ++R.alt.chords;
                            bool d = true;
                            for (int x = 0; x < 4; ++x)
                                for (int y = x + 1; y < 4; ++y)
                                {
                                    const int dd = distance (o[(size_t) x][0], o[(size_t) y][0]);
                                    d = d && dd >= 3;
                                    R.alt.minDist = std::min (R.alt.minDist, (double) dd);
                                    R.alt.sumDist += dd;
                                    ++R.alt.pairs;
                                }
                            R.alt.distinct += d;
                        }
                        R.alt.fallback += (long) a.fallbackOptions.size();
                        // Selección mixta, acorde a acorde como un usuario: fija el acorde j a la alternativa (j mod 4) del
                        // arreglo vigente (que ya incluye las fijaciones anteriores) y recalcula. Uno de cada cuatro temas.
                        if (s.notes.size() % 4 != 0)
                            continue;
                        std::vector<Pin> pins;
                        std::vector<bool> exempt (s.chords.size(), false);
                        Arrangement cur = a;
                        for (size_t j = 0; j < s.chords.size(); ++j)
                        {
                            const Alt al = (Alt) (j % 4);
                            if (al == Alt::A)
                                continue;
                            pins.push_back ({ (int) j, al, cur.options[j][(size_t) al] });
                            exempt[j] = al == Alt::D;
                            cur = runArranger (s, (StyleId) si, nv, pins);
                        }
                        const Arrangement& m = cur;
                        R.mixed.add (measure (s, m.path, nv, &exempt));
                    }
                }
            });
        for (auto& th : pool)
            th.join();
    }
    AltStats alt;
    long mixedBoundaryLeaps = 0, mixedBoundaries = 0;
    for (int si = 0; si < (int) StyleId::Count; ++si)
        for (int vi = 0; vi < 2; ++vi)
        {
            const int nv = vi == 0 ? 4 : 2;
            const Stats& tot = results[(size_t) si].base[vi];
            if (vi == 0)
                alt.add (results[(size_t) si].alt);
            const Style st = makeStyle ((StyleId) si);
            std::printf ("| %s | %d | %ld de %ld (%.2f %%) | %ld de %ld (%.2f %%) | %ld | %ld | %.1f %% | %.1f %% | %.1f %% | %.2f | %.0f %% | %.1f %% | %.1f %% |\n",
                         std::string (st.name).c_str(), nv, tot.boundaryLeaps, tot.boundaries * nv, pct (tot.boundaryLeaps, tot.boundaries * nv), tot.innerLeaps,
                         tot.innerTransitions * nv, pct (tot.innerLeaps, tot.innerTransitions * nv), tot.crossings, tot.clashes + tot.unisons,
                         pct (tot.thirdMissing, tot.headEvents), pct (tot.outsideChord, tot.harmonyNotes), pct (tot.outsideScale, tot.harmonyNotes),
                         tot.movement / std::max (1L, tot.voiceMoves), pct (tot.held, tot.voiceMoves), pct (tot.par58, tot.transitions), pct (tot.par36, tot.transitions));
            check (tot.crossings == 0, std::string ("sin cruces en ") + std::string (st.name));
            check (tot.clashes + tot.unisons == 0, std::string ("sin choques con la lead en ") + std::string (st.name));
            check (pct (tot.boundaryLeaps, tot.boundaries * nv) < 1.0, std::string ("saltos > 5ª en cambio de acorde < 1 % en ") + std::string (st.name));
        }
    std::printf ("\nPorcentajes de transiciones (5ª/8ª y 3ª/6ª paralelas: por transición, todas las parejas con la lead incluida).\n");

    std::printf ("\n### Selección mixta (A, B, C, D fijadas por turno, acorde a acorde, en un cuarto del corpus; los saltos dentro y alrededor de D no cuentan)\n\n"
                 "| Estilo | Saltos > 5ª en cambio de acorde | Saltos > 5ª dentro del acorde | Cruces | Choques |\n|---|---|---|---|---|\n");
    for (int si = 0; si < (int) StyleId::Count; ++si)
    {
        const Stats& m = results[(size_t) si].mixed;
        const std::string name (makeStyle ((StyleId) si).name);
        std::printf ("| %s | %ld de %ld (%.2f %%) | %ld (%.2f %%) | %ld | %ld |\n", name.c_str(), m.boundaryLeaps, m.boundaries * 4, pct (m.boundaryLeaps, m.boundaries * 4),
                     m.innerLeaps, pct (m.innerLeaps, m.innerTransitions * 4), m.crossings, m.clashes + m.unisons);
        mixedBoundaryLeaps += m.boundaryLeaps;
        mixedBoundaries += m.boundaries * 4;
        check (m.crossings == 0 && m.clashes + m.unisons == 0, "selección mixta sin cruces ni choques en " + name);
    }

    //--------------------------------------------------------------------------
    std::printf ("\n## Criterio 3: alternativas distintas, persistentes y deterministas\n\n");
    std::printf ("- Acordes con las 4 alternativas distintas (L1 ≥ 3 semitonos entre cabeceras): %ld de %ld (%.2f %%). Distancia media entre pares %.1f st, mínima %.0f.\n",
                 alt.distinct, alt.chords, pct (alt.distinct, alt.chords), alt.sumDist / std::max (1L, alt.pairs), alt.minDist);
    std::printf ("- Alternativas que necesitaron relajar la distancia: %ld.\n", alt.fallback);
    check (alt.distinct == alt.chords, "las 4 alternativas son distintas en todos los acordes");
    {
        long same = 0, total = 0, roundTrip = 0, pinnedKept = 0, pinnedTotal = 0;
        for (size_t c = 0; c < corpus.size(); c += 7)
            for (int si = 0; si < (int) StyleId::Count; ++si)
            {
                Song s = corpus[c];
                const Arrangement a1 = runArranger (s, (StyleId) si, 4, {});
                Song s2 = corpus[c];
                const Arrangement a2 = runArranger (s2, (StyleId) si, 4, {});
                same += hashArrangement (a1) == hashArrangement (a2);
                // Fija tres acordes con alternativas distintas, guarda, "reabre" y recalcula.
                std::vector<Pin> pins = { { 3, Alt::B, a1.options[3][1] }, { 7, Alt::D, a1.options[7][3] }, { 12, Alt::C, a1.options[12][2] } };
                const Arrangement p1 = runArranger (s, (StyleId) si, 4, pins);
                const std::string saved = serialize (s, (StyleId) si, 4, pins);
                Song r;
                StyleId rs = StyleId::Natural;
                int rnv = 0;
                std::vector<Pin> rp;
                const bool ok = deserialize (saved, r, rs, rnv, rp);
                const Arrangement p2 = runArranger (r, rs, rnv, rp);
                roundTrip += ok && hashArrangement (p1) == hashArrangement (p2) && serialize (r, rs, rnv, rp) == saved;
                for (const auto& pin : pins)
                {
                    const auto& ce = s.chords[(size_t) pin.chord];
                    ++pinnedTotal;
                    bool kept = true;
                    for (int k = 0; k < ce.count; ++k)
                        kept = kept && p2.path[(size_t) (ce.first + k)] == pin.voicings[(size_t) k];
                    pinnedKept += kept;
                }
                ++total;
            }
        std::printf ("- Determinismo (dos instancias, mismo proyecto): %ld de %ld arreglos idénticos bit a bit (camino y alternativas).\n", same, total);
        std::printf ("- Guardar → reabrir → recalcular con 3 acordes fijados (B, D, C): %ld de %ld idénticos; el texto guardado se reproduce igual.\n", roundTrip, total);
        std::printf ("- Acordes fijados que suenan exactamente como la alternativa elegida tras reabrir: %ld de %ld.\n", pinnedKept, pinnedTotal);
        check (same == total && roundTrip == total && pinnedKept == pinnedTotal, "determinismo y persistencia");
    }

    //--------------------------------------------------------------------------
    std::printf ("\n## RNF-07: tiempo\n\n");
    {
        // STUDIO: 200 acordes (progresiones encadenadas), arreglo base + alternativas A–D de cada acorde.
        std::printf ("| Estilo | Acordes | Notas de lead | Arreglo (Viterbi) | Arreglo + alternativas A–D de cada acorde |\n|---|---|---|---|---|\n");
        double worst = 0.0, worstAll = 0.0;
        for (int si = 0; si < (int) StyleId::Count; ++si)
        {
            Song big = makeSong (kProgs[14], 2, 2, 200, 777);
            Song big2 = big;
            auto t0 = std::chrono::steady_clock::now();
            runArranger (big, (StyleId) si, 4, {}, 32, 192, nullptr, false);
            const double t1 = ms (std::chrono::steady_clock::now() - t0);
            t0 = std::chrono::steady_clock::now();
            runArranger (big2, (StyleId) si, 4, {});
            const double t2 = ms (std::chrono::steady_clock::now() - t0);
            worst = std::max (worst, t1);
            worstAll = std::max (worstAll, t2);
            std::printf ("| %s | 200 | %zu | %.0f ms | %.0f ms |\n", std::string (makeStyle ((StyleId) si).name).c_str(), big.notes.size(), t1, t2);
        }
        std::printf ("\nCPU de referencia del banco: Intel de muestra de ingeniería a 2,6 GHz, un hilo.\n");
        check (worstAll <= 1000.0, "STUDIO: 200 acordes con alternativas en ≤ 1 s");
        check (worst <= 1000.0, "STUDIO: arreglo de 200 acordes en ≤ 1 s");

        // LIVE: greedy causal sobre todo el corpus.
        std::vector<double> times;
        long maxCands = 0, decisions = 0;
        Stats live;
        std::map<std::string, Stats> liveBy;
        g_allocs = 0;
        for (int si = 0; si < (int) StyleId::Count; ++si)
            for (const auto& s : corpus)
            {
                LiveHarmonizer h;
                h.prepare ((StyleId) si, 4, s.tess, s.scale);
                std::vector<Voicing> path;
                path.reserve (s.notes.size());
                g_countAllocs = true;
                for (const auto& e : s.notes)
                {
                    const auto t0 = std::chrono::steady_clock::now();
                    h.setChord (s.chords[(size_t) e.chord].chord);
                    h.setLeadNote (e.lead);
                    const double t = ms (std::chrono::steady_clock::now() - t0);
                    g_countAllocs = false;
                    times.push_back (t);
                    maxCands = std::max (maxCands, (long) h.candidatesEvaluated());
                    ++decisions;
                    path.push_back (h.voicing());
                    g_countAllocs = true;
                }
                g_countAllocs = false;
                const Stats st = measure (s, path, 4);
                liveBy[std::string (makeStyle ((StyleId) si).name)].add (st);
                live.add (st);
            }
        std::printf ("\nLIVE (greedy causal, 4 voces): %ld decisiones. Tiempo por decisión: mediana %.3f ms, p99 %.3f ms, máximo %.3f ms. "
                     "Máximo de candidatos evaluados: %ld. Reservas de memoria en la ruta de decisión: **%ld**.\n",
                     decisions, percentile (times, 0.5), percentile (times, 0.99), percentile (times, 1.0), maxCands, g_allocs.load());
        check (percentile (times, 1.0) <= 1.0, "LIVE: ≤ 1 ms por decisión (máximo)");
        check (g_allocs.load() == 0, "LIVE sin reservas de memoria");

        std::printf ("\n| Estilo (LIVE) | Saltos > 5ª en cambio de acorde | Saltos > 5ª dentro del acorde | Cruces | Choques | 3ª ausente | Mov. medio (st) | 5ª/8ª paralelas |\n|---|---|---|---|---|---|---|---|\n");
        for (auto& [name, t] : liveBy)
            std::printf ("| %s | %.2f %% | %.2f %% | %ld | %ld | %.1f %% | %.2f | %.1f %% |\n", name.c_str(), pct (t.boundaryLeaps, t.boundaries * 4),
                         pct (t.innerLeaps, t.innerTransitions * 4), t.crossings, t.clashes + t.unisons, pct (t.thirdMissing, t.headEvents),
                         t.movement / std::max (1L, t.voiceMoves), pct (t.par58, t.transitions));
        check (live.crossings == 0 && live.clashes + live.unisons == 0, "LIVE sin cruces ni choques");
    }

    //--------------------------------------------------------------------------
    if (! audioDir.empty())
    {
        struct Demo { StyleId st; int prog, tess, tr; };
        const Demo demos[] = {
            { StyleId::Natural, 0, 1, 7 }, { StyleId::Pop, 2, 2, 5 }, { StyleId::RnB, 4, 2, 5 }, { StyleId::Soul, 15, 1, 0 },
            { StyleId::Close, 3, 3, 5 }, { StyleId::Open, 9, 1, 2 }, { StyleId::Counterpoint, 7, 2, 7 }, { StyleId::Electronic, 1, 2, 3 },
        };
        std::printf ("\n## Escucha\n\nEn `%s/`: un MIDI (pistas Lead, H1–H4 y marcadores de acorde) y un WAV por estilo. Cada uno toca la progresión dos veces: "
                     "la primera con el arreglo base (A) y la segunda con las alternativas B, C y D fijadas por turno (marcadas en el MIDI).\n\n",
                     audioDir.c_str());
        for (const auto& d : demos)
        {
            const ProgDef& p = kProgs[d.prog];
            const int len = std::max (8, (int) std::count (p.chords, p.chords + std::strlen (p.chords), ' ') + 1);
            Song s = makeSong (p, d.tr, d.tess, len * 2, 4242 + (uint64_t) d.st, 92.0);
            const Arrangement a = runArranger (s, d.st, 4, {});
            std::vector<Pin> pins;
            std::vector<std::string> marks (s.chords.size());
            for (int j = len; j < len * 2; ++j)
            {
                const Alt al = (Alt) (1 + (j - len) % 3);
                pins.push_back ({ j, al, a.options[(size_t) j][(size_t) al] });
                marks[(size_t) j] = std::string (" [") + altLetter (al) + "]";
            }
            const Arrangement m = runArranger (s, d.st, 4, pins);
            std::string nm = std::string (makeStyle (d.st).name);
            for (auto& ch : nm)
                if (ch == '&')
                    ch = 'n';
            if (nm == "Electrónico")
                nm = "Electronico";
            const std::string base = audioDir + "/PoC6_" + nm;
            writeMidi (base + ".mid", s, m.path, 4, 92.0, marks);
            renderWav (base + ".wav", s, m.path, 4);
            std::printf ("- `PoC6_%s`: %s, %s, tonalidad %s.\n", nm.c_str(), p.name, kTessName[d.tess], pcName (s.scale.tonic));
        }
    }

    std::printf ("\n## Resultado\n\n%d comprobaciones, **%d fallos**.\n", g_checks, g_fail);
    return g_fail == 0 ? 0 : 1;
}
