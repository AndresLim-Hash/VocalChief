// PoC-5: acordes y tonalidad desde audio (RF-AUTO-01/02/03, RNF-11: WCSR majmin causal ≥ 75 %).
//
// Conjuntos:
//  - Sintético: las progresiones de la PoC-6 renderizadas con piano, piano eléctrico, pad u órgano, bajo, batería
//    opcional y desafinación global; en dos versiones: acompañamiento solo (sidechain) y mezcla con voz cantada.
//  - Dagstuhl ChoirSet (CC BY-NC-SA, evaluación interna): 20 tomas de coro con micro de sala y partitura alineada por
//    voz; los acordes de referencia se derivan de las notas que suenan a la vez.
//
// Uso: VcPocChords <dir dagstuhl o "-"> [full|quick|diag|sweep] [dir guitarset o "-"]
#include "core/analysis/PitchTracker.h"
#include "core/harmony/ChordRecognizer.h"
#include "core/harmony/KeyEstimator.h"

#include "HarmonyCorpus.h"
#include "VoiceSynth.h"
#include "WavRead.h"

#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

using namespace vc::harmony;
namespace fs = std::filesystem;

namespace
{
constexpr double kSr = 44100.0;
constexpr double kTwoPi = 6.283185307179586;

//==============================================================================
// Etiquetas de referencia
enum class Triad : int8_t { Excluded = -2, N = -1, Maj = 0, Min = 1, Other = 2 };

struct RefLabel
{
    int root = -1;
    Triad triad = Triad::N;
    int quality = -1; // índice en kChordQualities si la etiqueta cae en el vocabulario; -1 si no
};

struct Segment
{
    double start, end;
    RefLabel label;
};

struct Item
{
    std::string name;
    std::vector<float> audio;
    double sr = kSr;
    std::vector<Segment> ref;
    std::vector<double> beats;
    int keyTonic = -1;
    bool keyMinor = false;
    std::vector<corpus::LeadEvent> melody; // solo sintético: melodía simbólica (tiempo en s desde el inicio del audio)
    std::vector<float> leadAudio;          // solo sintético: voz aislada
};

Triad triadOfQuality (int q)
{
    switch (q)
    {
        case 0: case 2: case 3: return Triad::Maj;
        case 1: case 4: return Triad::Min;
        default: return Triad::Other;
    }
}

RefLabel labelFromChord (const Chord& c)
{
    RefLabel r;
    if (! c.valid())
        return r;
    r.root = c.root;
    if (c.third == 4 && c.fifth == 7)
        r.triad = Triad::Maj;
    else if (c.third == 3 && c.fifth == 7)
        r.triad = Triad::Min;
    else
        r.triad = Triad::Excluded;
    const PcMask iv = c.toneIntervals();
    for (int q = 0; q < (int) kChordQualities.size(); ++q)
        if (kChordQualities[(size_t) q].tones == iv)
            r.quality = q;
    return r;
}

/** Etiqueta para un conjunto de clases de altura que suenan a la vez (coro). Se exige ≥ 3 clases contenidas en una
    plantilla del vocabulario; con varias candidatas, la de raíz en el bajo y después la de menos notas. */
RefLabel labelFromPcs (PcMask pcs, int bassPc)
{
    RefLabel r;
    if (pcs == 0)
        return r;
    r.triad = Triad::Excluded;
    if (countBits (pcs) < 3)
        return r;
    int bestScore = -1;
    for (int q = 0; q < (int) kChordQualities.size(); ++q)
        for (int root = 0; root < 12; ++root)
        {
            const PcMask t = rotate (kChordQualities[(size_t) q].tones, root);
            if ((pcs & t) != pcs || ! has (pcs, root))
                continue;
            const int score = (root == bassPc ? 100 : 0) + (10 - countBits (t)) * 5 + (pcs == t ? 3 : 0) + (q < 2 ? 1 : 0);
            if (score > bestScore)
            {
                bestScore = score;
                r.root = root;
                r.quality = q;
                r.triad = triadOfQuality (q);
                if (r.triad == Triad::Other)
                    r.triad = Triad::Excluded;
            }
        }
    if (bestScore < 0)
        r.root = -1;
    return r;
}

//==============================================================================
// Síntesis del acompañamiento
struct Table
{
    std::array<std::vector<float>, 9> oct; // una tabla por octava de f0 (limitada en banda para su nota más aguda)
};

constexpr int kTableSize = 2048;

Table makeTable (const std::vector<float>& amps)
{
    Table t;
    for (int o = 0; o < 9; ++o)
    {
        const double fTop = 32.70 * std::pow (2.0, o + 1); // C1·2^(o+1)
        auto& v = t.oct[(size_t) o];
        v.assign (kTableSize + 1, 0.0f);
        for (size_t h = 1; h <= amps.size(); ++h)
        {
            if (fTop * (double) h > 0.45 * kSr)
                break;
            for (int i = 0; i <= kTableSize; ++i)
                v[(size_t) i] += amps[h - 1] * (float) std::sin (kTwoPi * (double) h * i / kTableSize);
        }
    }
    return t;
}

struct Timbre
{
    const char* name;
    Table table;
    double attack, decay, release; // decay <= 0: sostenido
};

std::vector<Timbre> makeTimbres()
{
    std::vector<Timbre> t;
    std::vector<float> a;
    for (int h = 1; h <= 20; ++h)
        a.push_back ((float) (1.0 / std::pow (h, 1.3)) * (h % 7 == 0 ? 0.3f : 1.0f));
    t.push_back ({ "piano", makeTable (a), 0.003, 1.1, 0.06 });
    t.push_back ({ "piano eléctrico", makeTable ({ 1.0f, 0.35f, 0.12f, 0.05f, 0.02f }), 0.004, 1.8, 0.08 });
    a.clear();
    for (int h = 1; h <= 24; ++h)
        a.push_back ((float) (1.0 / h) * (float) std::exp (-0.08 * h));
    t.push_back ({ "pad", makeTable (a), 0.12, 0.0, 0.2 });
    t.push_back ({ "órgano", makeTable ({ 1.0f, 0.7f, 0.0f, 0.5f, 0.0f, 0.3f, 0.0f, 0.25f }), 0.01, 0.0, 0.05 });
    return t;
}

void addNote (std::vector<float>& out, const Table& tab, double midi, double t0, double dur, double attack, double decay, double release,
              float gain)
{
    const double f = 440.0 * std::pow (2.0, (midi - 69.0) / 12.0);
    const int o = std::clamp ((int) std::floor (std::log2 (f / 32.70)), 0, 8);
    const auto& v = tab.oct[(size_t) o];
    const double inc = f * kTableSize / kSr;
    const long long s0 = (long long) (t0 * kSr), n = (long long) ((dur + release) * kSr);
    double ph = 0.0;
    for (long long i = 0; i < n && s0 + i < (long long) out.size(); ++i)
    {
        const double t = (double) i / kSr;
        double env = std::min (1.0, t / attack);
        if (decay > 0.0)
            env *= std::exp (-t / decay);
        if (t > dur)
            env *= std::max (0.0, 1.0 - (t - dur) / release);
        const int k = (int) ph;
        const float fr = (float) (ph - k);
        out[(size_t) (s0 + i)] += gain * (float) env * (v[(size_t) k] + fr * (v[(size_t) k + 1] - v[(size_t) k]));
        ph += inc;
        if (ph >= kTableSize)
            ph -= kTableSize;
    }
}

struct Lcg
{
    uint64_t s;
    double unit() { s = s * 6364136223846793005ULL + 1442695040888963407ULL; return (double) (s >> 11) / 9007199254740992.0; }
    int below (int n) { return std::min (n - 1, (int) (unit() * n)); }
};

float rms (const std::vector<float>& v)
{
    double s = 0.0;
    for (float x : v)
        s += (double) x * x;
    return (float) std::sqrt (s / (double) std::max<size_t> (1, v.size()));
}

Item renderSynthetic (const std::vector<Timbre>& timbres, int progIdx, int transpose, int idx)
{
    Lcg rng { (uint64_t) (idx * 7919 + 17) };
    const double bpm = 75.0 + 60.0 * rng.unit();
    const int tessIdx = idx % 4;
    const auto& pd = corpus::kProgs[(size_t) progIdx];
    corpus::Song song = corpus::makeSong (pd, transpose, tessIdx, 16, (uint64_t) idx + 1000, bpm);
    const double lead = 0.5, beat = 60.0 / bpm;
    const double songEnd = song.notes.back().start + song.notes.back().dur;
    const double detune = (double) std::array<int, 5> { 0, 0, 20, -25, 35 }[(size_t) rng.below (5)] / 100.0;

    Item it;
    it.name = std::string (pd.name) + " +" + std::to_string (transpose);
    it.audio.assign ((size_t) ((lead + songEnd + 1.0) * kSr), 0.0f);
    it.keyTonic = song.scale.tonic;
    it.keyMinor = song.scale.mask == Scale::naturalMinor (song.scale.tonic).mask;
    it.ref.push_back ({ 0.0, lead, {} });
    for (double b = lead; b < lead + songEnd - 1e-6; b += beat)
        it.beats.push_back (b);

    const Timbre& tb = timbres[(size_t) rng.below ((int) timbres.size())];
    const int pattern = rng.below (4); // 0 redonda, 1 blancas, 2 negras, 3 arpegio en corcheas
    const bool drums = rng.unit() < 0.5;
    const bool walking = rng.unit() < 0.3;
    std::vector<float> keys (it.audio.size(), 0.0f), bassV (it.audio.size(), 0.0f), drumV (it.audio.size(), 0.0f);

    for (size_t j = 0; j < song.chords.size(); ++j)
    {
        const auto& ce = song.chords[j];
        const double t0 = lead + song.notes[(size_t) ce.first].start;
        const double t1 = j + 1 < song.chords.size() ? lead + song.notes[(size_t) song.chords[j + 1].first].start : lead + songEnd;
        it.ref.push_back ({ t0, t1, labelFromChord (ce.chord) });
        // Voicing cerrado del teclado (notas del acorde + tensiones escritas) entre G3 y F#4.
        std::vector<int> notes;
        const PcMask pcs = (PcMask) (ce.chord.tones() | ce.chord.writtenTensions());
        for (int m = 55; m < 67; ++m)
            if (has (pcs, m))
                notes.push_back (m);
        const double len = t1 - t0;
        auto strike = [&] (double s, double d) {
            for (int m : notes)
                addNote (keys, tb.table, m + detune, s, d, tb.attack, tb.decay, tb.release, 0.18f);
        };
        if (pattern == 0)
            strike (t0, len);
        else if (pattern == 1)
            for (double s = t0; s < t1 - 1e-6; s += 2 * beat)
                strike (s, std::min (2 * beat, t1 - s));
        else if (pattern == 2)
            for (double s = t0; s < t1 - 1e-6; s += beat)
                strike (s, std::min (0.8 * beat, t1 - s));
        else
        {
            int k = 0;
            for (double s = t0; s < t1 - 1e-6; s += beat / 2, ++k)
            {
                const int m = notes[(size_t) (k % (int) notes.size())] + (k / (int) notes.size() % 2 == 1 ? 12 : 0);
                addNote (keys, tb.table, m + detune, s, std::min (beat, t1 - s), tb.attack, tb.decay, tb.release, 0.3f);
            }
        }
        // Bajo: nota del bajo escrito (o la raíz) en E1-D#2; negras o blancas; a veces la 5ª en el tercer tiempo.
        const int bpc = ce.chord.bass >= 0 ? ce.chord.bass : ce.chord.root;
        const int bassMidi = 28 + pcOf (bpc - 4);
        int k = 0;
        for (double s = t0; s < t1 - 1e-6; s += walking ? beat : 2 * beat, ++k)
        {
            int m = bassMidi;
            if (k % 2 == 1 && ce.chord.bass < 0 && ce.chord.fifth >= 0 && rng.unit() < 0.5)
                m = bassMidi + ce.chord.fifth;
            addNote (bassV, timbres[1].table, m + detune, s, std::min ((walking ? 1.0 : 2.0) * beat * 0.9, t1 - s), 0.004, 0.7, 0.05, 0.5f);
        }
    }
    it.ref.push_back ({ lead + songEnd, (double) it.audio.size() / kSr, {} });
    if (drums)
    {
        Lcg nz { (uint64_t) idx + 99 };
        for (size_t b = 0; b < it.beats.size(); ++b)
        {
            const long long s0 = (long long) (it.beats[b] * kSr);
            if (b % 2 == 0) // bombo
                for (int i = 0; i < (int) (0.15 * kSr) && s0 + i < (long long) drumV.size(); ++i)
                {
                    const double t = i / kSr;
                    drumV[(size_t) (s0 + i)] += 0.8f * (float) (std::sin (kTwoPi * (50.0 * t + 70.0 * 0.03 * (1.0 - std::exp (-t / 0.03)))) * std::exp (-t / 0.06));
                }
            else // caja
                for (int i = 0; i < (int) (0.12 * kSr) && s0 + i < (long long) drumV.size(); ++i)
                    drumV[(size_t) (s0 + i)] += 0.35f * (float) ((2.0 * nz.unit() - 1.0) * std::exp (-(i / kSr) / 0.04));
            for (int h = 0; h < 2; ++h) // charles en corcheas
            {
                const long long s1 = s0 + (long long) (h * beat / 2 * kSr);
                float prev = 0.0f;
                for (int i = 0; i < (int) (0.03 * kSr) && s1 + i < (long long) drumV.size(); ++i)
                {
                    const float w = (float) (2.0 * nz.unit() - 1.0);
                    drumV[(size_t) (s1 + i)] += 0.12f * (w - prev) * (float) std::exp (-(i / kSr) / 0.008);
                    prev = w;
                }
            }
        }
    }
    const float rk = rms (keys) + 1e-9f, rb = rms (bassV) + 1e-9f;
    const float gb = 0.6f * rk / rb; // bajo ~4 dB por debajo del teclado
    for (size_t i = 0; i < it.audio.size(); ++i)
        it.audio[i] = keys[i] + gb * bassV[i];
    if (drums)
    {
        const float rd = rms (drumV) + 1e-9f;
        for (size_t i = 0; i < it.audio.size(); ++i)
            it.audio[i] += 0.7f * rk / rd * drumV[i];
    }
    it.name += std::string (" · ") + tb.name + (drums ? " + batería" : "") + (detune != 0.0 ? " · desafinado" : "");

    // Voz cantada con la melodía (para la mezcla completa y la tonalidad desde la voz).
    static const poc::VoiceType vts[4] = { { "Bajo", 40, 64, false, vc::Register::Grave }, { "Tenor", 48, 69, false, vc::Register::Media },
                                           { "Alto", 53, 76, true, vc::Register::Aguda }, { "Soprano", 60, 84, true, vc::Register::Aguda } };
    std::vector<poc::Event> ev { { poc::Kind::Silence, 0, (float) lead, 'a', false } };
    const char vowels[] = "aeiou";
    for (const auto& n : song.notes)
    {
        ev.push_back ({ poc::Kind::Note, (float) n.lead + (float) detune, (float) n.dur, vowels[rng.below (5)], false });
        corpus::LeadEvent e = n;
        e.start += lead;
        it.melody.push_back (e);
    }
    ev.push_back ({ poc::Kind::Silence, 0, 1.0f, 'a', false });
    poc::SynthOptions so;
    so.seed = (unsigned) idx + 5;
    auto R = poc::render (ev, vts[tessIdx], kSr, so);
    it.leadAudio = std::move (R.audio);
    it.leadAudio.resize (it.audio.size(), 0.0f);
    return it;
}

//==============================================================================
// Dagstuhl
bool loadCsv (const fs::path& p, std::vector<std::array<double, 3>>& rows)
{
    std::ifstream f (p);
    if (! f)
        return false;
    std::string line;
    while (std::getline (f, line))
    {
        std::array<double, 3> r {};
        if (std::sscanf (line.c_str(), "%lf,%lf,%lf", &r[0], &r[1], &r[2]) >= 1)
            rows.push_back (r);
    }
    return true;
}

std::vector<Item> loadDagstuhl (const fs::path& root)
{
    std::vector<Item> items;
    const fs::path sc = root / "annotations_csv_scorerepresentation", au = root / "audio_wav_22050_mono", bt = root / "annotations_csv_beat";
    if (! fs::exists (sc))
        return items;
    std::vector<std::string> takes;
    for (const auto& e : fs::directory_iterator (sc))
    {
        const std::string n = e.path().stem().string();
        if (n.size() > 2 && n.substr (n.size() - 2) == "_S")
            takes.push_back (n.substr (0, n.size() - 2));
    }
    std::sort (takes.begin(), takes.end());
    for (const auto& t : takes)
    {
        Item it;
        it.name = t.substr (4, t.size() - 15); // sin "DCS_" ni "_Stereo_STM"
        if (! poc::readWavMono ((au / (t + ".wav")).string(), it.audio, it.sr))
            continue;
        // Notas de las 4 voces; los límites de segmento son todos los inicios y finales.
        struct N { double s, e; int m; };
        std::vector<N> notes;
        std::vector<double> cuts { 0.0, (double) it.audio.size() / it.sr };
        for (const char* v : { "_S", "_A", "_T", "_B" })
        {
            std::vector<std::array<double, 3>> rows;
            loadCsv (sc / (t + v + ".csv"), rows);
            for (const auto& r : rows)
            {
                notes.push_back ({ r[0], r[1], (int) r[2] });
                cuts.push_back (r[0]);
                cuts.push_back (r[1]);
            }
        }
        std::sort (cuts.begin(), cuts.end());
        cuts.erase (std::unique (cuts.begin(), cuts.end(), [] (double a, double b) { return std::abs (a - b) < 1e-4; }), cuts.end());
        std::array<double, 12> pcDur {};
        for (size_t i = 0; i + 1 < cuts.size(); ++i)
        {
            const double a = cuts[i], b = cuts[i + 1], mid = 0.5 * (a + b);
            PcMask pcs = 0;
            int low = 999;
            for (const auto& n : notes)
                if (n.s <= mid && mid < n.e)
                {
                    pcs |= bit (n.m);
                    low = std::min (low, n.m);
                    pcDur[(size_t) pcOf (n.m)] += b - a;
                }
            it.ref.push_back ({ a, b, labelFromPcs (pcs, low < 999 ? pcOf (low) : -1) });
        }
        std::vector<std::array<double, 3>> beats;
        loadCsv (bt / (t + ".csv"), beats);
        for (const auto& b : beats)
            it.beats.push_back (b[0]);
        // Tonalidad de referencia: Locus iste en Do mayor; Tebe poem en Sol mayor (acorde final G-B-D en la partitura).
        it.keyTonic = t.find ("_LI_") != std::string::npos ? 0 : 7;
        it.keyMinor = false;
        items.push_back (std::move (it));
    }
    return items;
}

//==============================================================================
// GuitarSet (CC BY 4.0): acompañamientos de guitarra (micro), con los acordes tocados convertidos por
// tools/guitarset_to_csv.py. Uso: tercer argumento = carpeta raíz con audio_mono-mic/ y csv/.
std::vector<Item> loadGuitarSet (const fs::path& root, bool partitura)
{
    std::vector<Item> items;
    const fs::path au = root / "audio_mono-mic", cs = root / "csv";
    if (! fs::exists (cs))
        return items;
    std::map<std::string, std::pair<int, bool>> keys;
    {
        std::ifstream f (cs / "tonalidades.csv");
        std::string line;
        while (std::getline (f, line))
        {
            std::stringstream ss (line);
            std::string id, t, m;
            std::getline (ss, id, ',');
            std::getline (ss, t, ',');
            std::getline (ss, m, ',');
            if (! t.empty())
                keys[id] = { std::stoi (t), m == "1" };
        }
    }
    for (const auto& [id, key] : keys)
    {
        Item it;
        it.name = id;
        if (! poc::readWavMono ((au / (id + "_mic.wav")).string(), it.audio, it.sr))
            continue;
        std::ifstream f (cs / (id + (partitura ? "_partitura.csv" : ".csv")));
        std::string line;
        double lastEnd = 0.0;
        while (std::getline (f, line))
        {
            double a = 0, b = 0;
            int r = -1;
            char tri[8] = {};
            if (std::sscanf (line.c_str(), "%lf,%lf,%d,%7[^,]", &a, &b, &r, tri) < 4)
                continue;
            RefLabel lab;
            lab.root = r;
            lab.triad = tri[0] == 'M' ? Triad::Maj : tri[0] == 'm' ? Triad::Min : tri[0] == 'N' ? Triad::N : Triad::Excluded;
            if (lab.triad == Triad::N)
                lab.root = -1;
            it.ref.push_back ({ a, b, lab });
            lastEnd = std::max (lastEnd, b);
        }
        std::vector<std::array<double, 3>> beats;
        loadCsv (cs / (id + "_beats.csv"), beats);
        for (const auto& b : beats)
            it.beats.push_back (b[0]);
        it.keyTonic = key.first;
        it.keyMinor = key.second;
        if (! it.ref.empty())
            items.push_back (std::move (it));
    }
    return items;
}

//==============================================================================
// Evaluación
struct Decision
{
    double t;
    int root, quality;
};

/** beats/beatOut: si se dan, además de la decisión por trama se produce la sincronizada con el beat: el croma se
    acumula desde que la ventana se centra en el beat y se decide `beatDelay` segundos después; la decisión se
    mantiene hasta la del beat siguiente (beatOut tiene una entrada por trama). */
std::vector<Decision> runRecognizer (const std::vector<float>& x, double sr, const ChordRecognizerConfig& cfg, std::vector<KeyResult>* keys = nullptr,
                                     double* cpuSeconds = nullptr, const std::vector<double>* beats = nullptr,
                                     std::vector<Decision>* beatOut = nullptr, double beatDelay = 0.15)
{
    ChordRecognizer rec;
    rec.prepare (sr, cfg);
    KeyEstimator key;
    key.prepare();
    std::vector<Decision> out;
    out.reserve (x.size() / (size_t) rec.hopSize() + 2);
    const auto c0 = std::chrono::steady_clock::now();
    const double half = 0.5 * rec.fftSize() / sr;
    size_t bStart = 0, bDecide = 0;
    RecognizedChord held;
    held.root = -1;
    size_t pos = 0;
    while (pos < x.size())
    {
        const int n = (int) std::min<size_t> ((size_t) rec.samplesUntilFrame(), x.size() - pos);
        if (rec.push (x.data() + pos, n))
        {
            const auto& d = rec.current();
            const double tNow = (double) (pos + (size_t) n) / sr;
            out.push_back ({ tNow, d.root, d.quality });
            if (beats && beatOut)
            {
                while (bStart < beats->size() && (*beats)[bStart] + half <= tNow)
                {
                    rec.beatStart();
                    ++bStart;
                }
                while (bDecide < beats->size() && (*beats)[bDecide] + half + beatDelay <= tNow)
                {
                    held = rec.decideBeat();
                    ++bDecide;
                }
                beatOut->push_back ({ tNow, held.root, held.quality });
            }
            if (keys)
            {
                std::array<float, 12> w {};
                float s = 0.0f;
                for (int i = 0; i < 12; ++i)
                    s += rec.trebleChroma()[(size_t) i] + rec.bassChroma()[(size_t) i];
                if (s > 0.0f)
                    for (int i = 0; i < 12; ++i)
                        w[(size_t) i] = (rec.trebleChroma()[(size_t) i] + rec.bassChroma()[(size_t) i]) / s;
                key.add (w, (float) rec.hopSize() / (float) sr);
                keys->push_back (key.current());
            }
        }
        pos += (size_t) n;
    }
    if (cpuSeconds)
        *cpuSeconds += std::chrono::duration<double> (std::chrono::steady_clock::now() - c0).count();
    return out;
}

const RefLabel* refAt (const std::vector<Segment>& ref, double t)
{
    for (const auto& s : ref)
        if (t >= s.start && t < s.end)
            return &s.label;
    return nullptr;
}

struct Score
{
    double evalDur = 0, majminOk = 0, rootDur = 0, rootOk = 0, vocabDur = 0, vocabOk = 0;
    void add (const Score& o)
    {
        evalDur += o.evalDur; majminOk += o.majminOk; rootDur += o.rootDur; rootOk += o.rootOk; vocabDur += o.vocabDur; vocabOk += o.vocabOk;
    }
    double wcsr() const { return evalDur > 0 ? 100.0 * majminOk / evalDur : 0.0; }
    double root() const { return rootDur > 0 ? 100.0 * rootOk / rootDur : 0.0; }
    double vocab() const { return vocabDur > 0 ? 100.0 * vocabOk / vocabDur : 0.0; }
};

/** lag: la decisión que sale en t se compara con la referencia en t - lag (latencia de decisión permitida). */
Score evaluate (const Item& it, const std::vector<Decision>& dec, double lag)
{
    Score sc;
    if (dec.size() < 2)
        return sc;
    const double dt = dec[1].t - dec[0].t;
    for (const auto& use : dec)
    {
        const RefLabel* r = refAt (it.ref, use.t - lag);
        if (r == nullptr || r->triad == Triad::Excluded)
            continue;
        sc.evalDur += dt;
        if (r->triad == Triad::N)
            sc.majminOk += use.root < 0 ? dt : 0.0;
        else
        {
            const bool ok = use.root == r->root && triadOfQuality (use.quality) == r->triad;
            sc.majminOk += ok ? dt : 0.0;
            sc.rootDur += dt;
            sc.rootOk += use.root == r->root ? dt : 0.0;
            if (r->quality >= 0)
            {
                sc.vocabDur += dt;
                sc.vocabOk += (use.root == r->root && use.quality == r->quality) ? dt : 0.0;
            }
        }
    }
    return sc;
}

struct KeyScore
{
    double n = 0, exact = 0, mirex = 0;
    void add (int tonic, bool minor, int refT, bool refM)
    {
        n += 1;
        if (tonic < 0)
            return;
        double s = 0.0;
        if (tonic == refT && minor == refM)
            s = 1.0;
        else if (minor == refM && (pcOf (tonic - refT) == 7 || pcOf (tonic - refT) == 5))
            s = 0.5;
        else if (minor != refM && ((refM && pcOf (tonic - refT) == 3) || (! refM && pcOf (tonic - refT) == 9)))
            s = 0.3;
        else if (tonic == refT)
            s = 0.2;
        exact += s == 1.0;
        mirex += s;
    }
};

std::string chordName (int root, int quality)
{
    return root < 0 ? "N" : std::string (pcName (root)) + kChordQualities[(size_t) quality].suffix;
}

//==============================================================================
struct SetResult
{
    std::string name;
    Score strict, lag100, lag250, beat;
    KeyScore keyEnd, keyTime;
    double audioSeconds = 0, cpu = 0;
    std::vector<std::pair<std::string, double>> perItem;
};

SetResult runSet (const std::string& name, const std::vector<Item>& items, const ChordRecognizerConfig& cfg, bool withVoice)
{
    SetResult R;
    R.name = name;
    std::mutex mx;
    std::atomic<size_t> next { 0 };
    std::vector<std::thread> pool;
    const unsigned nt = std::max (2u, std::thread::hardware_concurrency());
    for (unsigned w = 0; w < nt; ++w)
        pool.emplace_back ([&] {
            for (size_t i; (i = next++) < items.size();)
            {
                const Item& it = items[i];
                std::vector<float> x = it.audio;
                if (withVoice && ! it.leadAudio.empty())
                {
                    const float g = 1.4f * rms (it.audio) / (rms (it.leadAudio) + 1e-9f);
                    for (size_t k = 0; k < x.size(); ++k)
                        x[k] += g * it.leadAudio[k];
                }
                std::vector<KeyResult> keys;
                double cpu = 0.0;
                std::vector<Decision> bdec;
                const auto dec = runRecognizer (x, it.sr, cfg, &keys, &cpu, &it.beats, &bdec);
                const Score s0 = evaluate (it, dec, 0.0), s1 = evaluate (it, dec, 0.1), s2 = evaluate (it, dec, 0.25);
                const Score sb = evaluate (it, bdec, 0.0);
                KeyScore ke, kt;
                if (! keys.empty())
                    ke.add (keys.back().tonic, keys.back().minor, it.keyTonic, it.keyMinor);
                for (size_t k = 0; k < keys.size(); ++k)
                    if (dec[k].t > 8.0)
                        kt.add (keys[k].tonic, keys[k].minor, it.keyTonic, it.keyMinor);
                std::lock_guard<std::mutex> lk (mx);
                R.strict.add (s0);
                R.lag100.add (s1);
                R.lag250.add (s2);
                R.beat.add (sb);
                R.keyEnd.n += ke.n; R.keyEnd.exact += ke.exact; R.keyEnd.mirex += ke.mirex;
                R.keyTime.n += kt.n; R.keyTime.exact += kt.exact; R.keyTime.mirex += kt.mirex;
                R.audioSeconds += (double) x.size() / it.sr;
                R.cpu += cpu;
                R.perItem.push_back ({ it.name, s0.wcsr() });
            }
        });
    for (auto& t : pool)
        t.join();
    std::sort (R.perItem.begin(), R.perItem.end(), [] (const auto& a, const auto& b) { return a.second < b.second; });
    return R;
}

void printSets (const std::vector<SetResult>& sets)
{
    std::printf ("| Conjunto | Audio | WCSR majmin causal estricto | + 100 ms | + 250 ms | Al beat (estricto) | Raíz (estricto) | Vocabulario 9×12 | Tonalidad final | Tonalidad en el tiempo (MIREX) | CPU |\n");
    std::printf ("|---|---|---|---|---|---|---|---|---|---|---|\n");
    for (const auto& r : sets)
        std::printf ("| %s | %.1f min | **%.1f %%** | %.1f %% | %.1f %% | %.1f %% | %.1f %% | %.1f %% | %.0f/%.0f | %.1f %% | %.2f %% |\n", r.name.c_str(),
                     r.audioSeconds / 60.0, r.strict.wcsr(), r.lag100.wcsr(), r.lag250.wcsr(), r.beat.wcsr(), r.strict.root(), r.strict.vocab(),
                     r.keyEnd.exact, r.keyEnd.n, r.keyTime.n > 0 ? 100.0 * r.keyTime.mirex / r.keyTime.n : 0.0, 100.0 * r.cpu / r.audioSeconds);
}

/** Tonalidad desde la voz sola: notas simbólicas (cota superior) y F0 de la voz sintética (audio), con los dos perfiles. */
void keyFromVoice (const std::vector<Item>& items)
{
    std::printf ("\n### Tonalidad desde la voz sola (RF-AUTO-03), al final de cada canción\n\n| Entrada | Perfil | Exacta | MIREX |\n|---|---|---|---|\n");
    for (KeyProfile prof : { KeyProfile::Temperley, KeyProfile::Krumhansl })
    {
        KeyScore sym, aud;
        for (const auto& it : items)
        {
            KeyEstimator k;
            k.prepare (prof, 30.0f);
            for (const auto& n : it.melody)
                k.addNote (n.lead, (float) n.dur);
            sym.add (k.current().tonic, k.current().minor, it.keyTonic, it.keyMinor);

            vc::PitchTracker pt;
            pt.prepare (it.sr, vc::Register::Media, vc::PitchMethod::Voted);
            KeyEstimator ka;
            ka.prepare (prof, 30.0f);
            size_t pos = 0;
            while (pos < it.leadAudio.size())
            {
                const int n = (int) std::min<size_t> ((size_t) pt.samplesUntilFrame(), it.leadAudio.size() - pos);
                if (pt.push (it.leadAudio.data() + pos, n) && pt.frame().voiced && pt.frame().f0 > 0.0f)
                    ka.addNote ((int) std::lround (69.0 + 12.0 * std::log2 (pt.frame().f0 / 440.0)), (float) n / (float) it.sr);
                pos += (size_t) n;
            }
            aud.add (ka.current().tonic, ka.current().minor, it.keyTonic, it.keyMinor);
        }
        const char* pn = prof == KeyProfile::Temperley ? "Temperley" : "Krumhansl";
        std::printf ("| Notas de la melodía (simbólico, cota superior) | %s | %.1f %% | %.1f %% |\n", pn, 100.0 * sym.exact / sym.n, 100.0 * sym.mirex / sym.n);
        std::printf ("| F0 de la voz sintética (detector LIVE) | %s | %.1f %% | %.1f %% |\n", pn, 100.0 * aud.exact / aud.n, 100.0 * aud.mirex / aud.n);
    }
}
}

int main (int argc, char** argv)
{
    const std::string dag = argc > 1 ? argv[1] : "-";
    const std::string mode = argc > 2 ? argv[2] : "full";

    std::printf ("# VcPocChords: acordes y tonalidad (PoC-5)\n\n");
    const auto t0 = std::chrono::steady_clock::now();
    const auto timbres = makeTimbres();
    std::vector<Item> syn;
    {
        const int transposes[] = { 0, 3, 5, 7, 9, 10 };
        const int nProg = (int) std::size (corpus::kProgs);
        std::vector<std::pair<int, int>> jobs;
        for (int p = 0; p < nProg; ++p)
            for (int t : transposes)
                jobs.push_back ({ p, t });
        if (mode == "quick" || mode == "sweep")
        {
            std::vector<std::pair<int, int>> sub;
            for (size_t i = 0; i < jobs.size(); i += 5)
                sub.push_back (jobs[i]);
            jobs = sub;
            std::printf ("(modo rápido: 1 de cada 5 canciones, %zu)\n\n", jobs.size());
        }
        syn.resize (jobs.size());
        std::atomic<size_t> next { 0 };
        std::vector<std::thread> pool;
        for (unsigned w = 0; w < std::max (2u, std::thread::hardware_concurrency()); ++w)
            pool.emplace_back ([&] {
                for (size_t i; (i = next++) < jobs.size();)
                    syn[i] = renderSynthetic (timbres, jobs[i].first, jobs[i].second, (int) i);
            });
        for (auto& t : pool)
            t.join();
    }
    const auto dagItems = dag != "-" ? loadDagstuhl (dag) : std::vector<Item> {};
    const std::string gsDir = argc > 3 ? argv[3] : "-";
    const auto gsItems = gsDir != "-" ? loadGuitarSet (gsDir, false) : std::vector<Item> {};
    const auto gsScore = gsDir != "-" ? loadGuitarSet (gsDir, true) : std::vector<Item> {};
    std::printf ("Render del conjunto sintético: %zu canciones en %.1f s. Dagstuhl: %zu tomas.\n\n", syn.size(),
                 std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), dagItems.size());

    ChordRecognizerConfig cfg;
    if (mode == "export")
    {
        // Características para entrenar el modelo de acordes (PoC-7/8): por pieza, <nombre>.f32 (tramas × 75, espectro
        // por semitono del front-end en C++) y <nombre>.lab (int16 por trama: 0-11 mayor, 12-23 menor, 24 N, -1 excluida),
        // etiqueta = referencia en el instante en que sale la decisión de la trama. Índice en index.csv.
        const std::string outDir = argc > 4 ? argv[4] : "data/features";
        fs::create_directories (outDir);
        std::ofstream idx (fs::path (outDir) / "index.csv");
        idx << "nombre,conjunto,grupo,tramas,hop_s\n";
        auto dump = [&] (const Item& it, const std::string& set, const std::string& group, const std::vector<float>& x, const std::string& name) {
            ChordRecognizer rec;
            rec.prepare (it.sr, cfg);
            std::vector<float> feats;
            std::vector<int16_t> labs;
            size_t pos = 0;
            while (pos < x.size())
            {
                const int n = (int) std::min<size_t> ((size_t) rec.samplesUntilFrame(), x.size() - pos);
                if (rec.push (x.data() + pos, n))
                {
                    const auto& s = rec.semitoneSpectrum();
                    feats.insert (feats.end(), s.begin(), s.end());
                    const RefLabel* r = refAt (it.ref, (double) (pos + (size_t) n) / it.sr);
                    int16_t l = -1;
                    if (r != nullptr && r->triad == Triad::N)
                        l = 24;
                    else if (r != nullptr && (r->triad == Triad::Maj || r->triad == Triad::Min))
                        l = (int16_t) (r->root + (r->triad == Triad::Min ? 12 : 0));
                    labs.push_back (l);
                }
                pos += (size_t) n;
            }
            std::ofstream (fs::path (outDir) / (name + ".f32"), std::ios::binary).write ((const char*) feats.data(), (std::streamsize) (feats.size() * sizeof (float)));
            std::ofstream (fs::path (outDir) / (name + ".lab"), std::ios::binary).write ((const char*) labs.data(), (std::streamsize) (labs.size() * sizeof (int16_t)));
            idx << name << "," << set << "," << group << "," << labs.size() << "," << (double) rec.hopSize() / it.sr << "\n";
        };
        for (const auto& it : gsItems) // grupo = guitarrista (validación cruzada)
            dump (it, "guitarset", it.name.substr (0, 2), it.audio, "gs_" + it.name);
        for (size_t i = 0; i < syn.size(); ++i)
        {
            dump (syn[i], "sintetico", "syn", syn[i].audio, "syn_" + std::to_string (i));
            std::vector<float> mix = syn[i].audio;
            const float g = 1.4f * rms (syn[i].audio) / (rms (syn[i].leadAudio) + 1e-9f);
            for (size_t k = 0; k < mix.size(); ++k)
                mix[k] += g * syn[i].leadAudio[k];
            dump (syn[i], "sintetico_voz", "syn", mix, "synv_" + std::to_string (i));
        }
        for (const auto& it : dagItems) // CC BY-NC-SA: solo evaluación, nunca entrenamiento
            dump (it, "dagstuhl_solo_eval", "dag", it.audio, "dag_" + it.name);
        std::printf ("Exportadas %zu piezas de GuitarSet, %zu sintéticas (×2) y %zu de Dagstuhl en %s.\n", gsItems.size(), syn.size(), dagItems.size(), outDir.c_str());
        return 0;
    }
    if (mode == "diag")
    {
        std::map<std::string, double> confusion;
        double errTotal = 0.0;
        // Por toma: WCSR con la raíz desplazada ±1 semitono (deriva de afinación del coro), afinación final y beats.
        std::printf ("| Toma | Duración | Último beat | WCSR | raíz −1 | raíz +1 | Afinación estimada (inicio → final) |\n|---|---|---|---|---|---|---|\n");
        std::map<std::string, std::pair<double, int>> byStyle;
        for (const auto& it : (gsItems.empty() ? dagItems : gsItems))
        {
            ChordRecognizer rec;
            rec.prepare (it.sr, cfg);
            std::vector<Decision> dec;
            float tunStart = 0.0f;
            size_t pos = 0;
            while (pos < it.audio.size())
            {
                const int n = (int) std::min<size_t> ((size_t) rec.samplesUntilFrame(), it.audio.size() - pos);
                if (rec.push (it.audio.data() + pos, n))
                {
                    dec.push_back ({ (double) (pos + (size_t) n) / it.sr, rec.current().root, rec.current().quality });
                    if (dec.size() == (size_t) (10.0 * it.sr / rec.hopSize()))
                        tunStart = rec.tuningSemitones();
                }
                pos += (size_t) n;
            }
            auto shifted = [&] (int k) {
                auto d2 = dec;
                for (auto& d : d2)
                    if (d.root >= 0)
                        d.root = pcOf (d.root + k);
                return evaluate (it, d2, 0.0).wcsr();
            };
            for (const auto& d : dec)
            {
                const RefLabel* r = refAt (it.ref, d.t);
                if (r == nullptr || r->triad == Triad::Excluded || r->triad == Triad::N)
                    continue;
                const bool ok = d.root == r->root && triadOfQuality (d.quality) == r->triad;
                if (ok)
                    continue;
                const int iv = d.root < 0 ? -1 : pcOf (d.root - r->root);
                const std::string key = std::string (r->triad == Triad::Maj ? "M" : "m") + " → " + (d.root < 0 ? "N" : std::string ("+") + std::to_string (iv) + kChordQualities[(size_t) d.quality].suffix);
                confusion[key] += (double) rec.hopSize() / it.sr;
                errTotal += (double) rec.hopSize() / it.sr;
            }
            {
                const size_t a = it.name.find ('_'), b = it.name.find_first_of ("0123456789", a + 1);
                auto& st = byStyle[it.name.substr (a + 1, b - a - 1)];
                st.first += shifted (0);
                st.second += 1;
            }
            std::printf ("| %s | %.0f s | %.0f s | %.1f %% | %.1f %% | %.1f %% | %+.2f → %+.2f st |\n", it.name.c_str(), (double) it.audio.size() / it.sr,
                         it.beats.empty() ? 0.0 : it.beats.back(), shifted (0), shifted (-1), shifted (1), tunStart, rec.tuningSemitones());
        }
        std::printf ("\nMedia por estilo:");
        for (auto& [k, v2] : byStyle)
            std::printf (" %s %.1f %% (%d);", k.c_str(), v2.first / v2.second, v2.second);
        std::printf ("\n");
        std::vector<std::pair<double, std::string>> v;
        for (auto& [k, d] : confusion)
            v.push_back ({ d, k });
        std::sort (v.rbegin(), v.rend());
        std::printf ("\nErrores más frecuentes (referencia → estimación relativa a la raíz de referencia):");
        for (size_t i = 0; i < std::min<size_t> (14, v.size()); ++i)
            std::printf (" %s %.0f %%;", v[i].second.c_str(), 100.0 * v[i].first / errTotal);
        std::printf ("\n");
        return 0;
    }
    if (mode == "sweep")
    {
        std::printf ("| 7ª | cambio/trama | kappa | bajo | Sint. acomp. | Sint. mezcla | Dagstuhl | GuitarSet | Media |\n|---|---|---|---|---|---|---|---|---|\n");
        for (float sev : { 0.0f, 0.04f, 0.08f })
            for (float sw : { 0.02f, 0.06f })
                for (float ka : { 20.0f, 40.0f, 80.0f })
                    for (float bw : { 0.0f, 0.12f })
                    {
                        ChordRecognizerConfig c;
                        c.seventhPenalty = sev;
                        c.switchProb = sw;
                        c.kappa = ka;
                        c.bassWeight = bw;
                        const auto a = runSet ("a", syn, c, false), b = runSet ("b", syn, c, true), d = runSet ("d", dagItems, c, false),
                                   g = runSet ("g", gsItems, c, false);
                        std::printf ("| %.2f | %.2f | %.0f | %.2f | %.1f %% | %.1f %% | %.1f %% | %.1f %% | %.1f %% |\n", sev, sw, ka, bw, a.strict.wcsr(),
                                     b.strict.wcsr(), d.strict.wcsr(), g.strict.wcsr(),
                                     (a.strict.wcsr() + b.strict.wcsr() + d.strict.wcsr() + g.strict.wcsr()) / 4.0);
                        std::fflush (stdout);
                    }
        return 0;
    }
    std::vector<SetResult> sets;
    sets.push_back (runSet ("Sintético, acompañamiento (sidechain)", syn, cfg, false));
    sets.push_back (runSet ("Sintético, mezcla con voz", syn, cfg, true));
    if (! dagItems.empty())
        sets.push_back (runSet ("Dagstuhl, coro (micro de sala)", dagItems, cfg, false));
    if (! gsItems.empty())
    {
        sets.push_back (runSet ("GuitarSet, acompañamiento (acordes tocados)", gsItems, cfg, false));
        sets.push_back (runSet ("GuitarSet, acompañamiento (acordes de la partitura)", gsScore, cfg, false));
    }
    std::printf ("## Resultados\n\n");
    printSets (sets);
    keyFromVoice (syn);

    std::printf ("\n### Peores piezas (WCSR estricto)\n\n");
    for (const auto& s : sets)
    {
        std::printf ("- %s:", s.name.c_str());
        for (size_t i = 0; i < std::min<size_t> (5, s.perItem.size()); ++i)
            std::printf (" %s (%.0f %%)%s", s.perItem[i].first.c_str(), s.perItem[i].second, i + 1 < std::min<size_t> (5, s.perItem.size()) ? ";" : "\n");
    }
    // Diagnóstico de la referencia de Dagstuhl: cuánto tiempo queda excluido.
    if (! dagItems.empty())
    {
        double tot = 0, excl = 0, nn = 0;
        std::map<std::string, double> hist;
        for (const auto& it : dagItems)
            for (const auto& s : it.ref)
            {
                const double d = s.end - s.start;
                tot += d;
                if (s.label.triad == Triad::Excluded)
                    excl += d;
                else if (s.label.triad == Triad::N)
                    nn += d;
                else
                    hist[chordName (s.label.root, s.label.quality)] += d;
            }
        std::printf ("\nReferencia Dagstuhl: %.0f %% del tiempo evaluable (excluido %.0f %%: < 3 notas o fuera del vocabulario; silencio %.0f %%). Acordes más frecuentes:",
                     100.0 * (tot - excl) / tot, 100.0 * excl / tot, 100.0 * nn / tot);
        std::vector<std::pair<double, std::string>> v;
        for (auto& [k, d] : hist)
            v.push_back ({ d, k });
        std::sort (v.rbegin(), v.rend());
        for (size_t i = 0; i < std::min<size_t> (8, v.size()); ++i)
            std::printf (" %s %.0f %%%s", v[i].second.c_str(), 100.0 * v[i].first / tot, i + 1 < std::min<size_t> (8, v.size()) ? "," : ".\n");
    }
    return 0;
}
