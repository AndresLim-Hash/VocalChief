// Etapa 6: armonía a lo largo de la canción. Progresión escrita, acordes tocados por MIDI, tramos de acorde y mapa de tempo.
// Todo en pulsos (negras) de la canción; el modo Pista lo recibe ya en segundos. C++20 sin JUCE.
#pragma once

#include "Chord.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <string>
#include <vector>

namespace vc::harmony
{
struct ChordSpan
{
    double from = 0.0, to = 0.0;
    Chord chord;
    bool operator== (const ChordSpan&) const = default;
};
struct NoteSpan
{
    double from = 0.0, to = 0.0;
    int note = -1;
    bool operator== (const NoteSpan&) const = default;
};
/** Una nota MIDI recibida. */
struct PlayedNote
{
    double beat = 0.0, length = 0.0;
    int note = 60, channel = 1;
    bool operator== (const PlayedNote&) const = default;
};

/** El tramo que contiene `at`, o nullptr. Los tramos van en orden y sin solapes. */
template <class Span>
const Span* spanAt (const std::vector<Span>& spans, double at) noexcept
{
    auto i = std::upper_bound (spans.begin(), spans.end(), at, [] (double t, const Span& s) { return t < s.from; });
    if (i == spans.begin())
        return nullptr;
    --i;
    return at < i->to ? &*i : nullptr;
}

/** Sustituye lo que hubiera entre `from` y `to`; sin acorde, lo deja vacío. */
inline void overwrite (std::vector<ChordSpan>& spans, double from, double to, const Chord& c)
{
    if (! (to > from))
        return;
    constexpr double joint = 0.01; // pulsos: los restos más cortos son redondeos, no acordes
    std::vector<ChordSpan> tail;
    auto first = std::partition_point (spans.begin(), spans.end(), [&] (const ChordSpan& s) { return s.to <= from + joint; });
    auto last = first;
    for (; last != spans.end() && last->from < to - joint; ++last)
    {
        if (last->to > to + joint) tail.push_back ({ to, last->to, last->chord });
        if (last->from < from - joint) { last->to = from; first = last + 1; }
    }
    if (c.valid()) tail.insert (tail.begin(), { from, to, c });
    auto at = spans.erase (first, last);
    at = spans.insert (at, tail.begin(), tail.end());
    // Une los vecinos iguales alrededor de lo insertado.
    size_t i = (size_t) (at - spans.begin());
    i = i > 0 ? i - 1 : 0;
    for (size_t k = 0; k <= tail.size() + 1 && i + 1 < spans.size(); ++k)
        if (spans[i].chord == spans[i + 1].chord && spans[i + 1].from - spans[i].to < joint)
        {
            spans[i].to = std::max (spans[i].to, spans[i + 1].to);
            spans.erase (spans.begin() + (std::ptrdiff_t) i + 1);
        }
        else ++i;
}

//==============================================================================
/** Progresión escrita (RF-PRG-01/02). Un acorde por compás, o varios repartidos entre barras: «Am F | C G | % | Dm7:3 G7».
    `:n` da la duración en pulsos; `%` repite lo anterior; `-` o `N.C.`, sin acorde. También con nombres en español (Lam, Sol7). */
struct Progression
{
    std::vector<ChordSpan> chords; // desde el pulso 0 de la propia progresión
    double length = 0.0;
    std::string wrong;             // lo primero que no se entiende; vacío si todo está bien

    bool valid() const noexcept { return wrong.empty() && length > 0.0; }
    /** Acorde en un pulso de la canción; nullptr fuera de la progresión. */
    const Chord* at (double beat, double start, bool loop) const noexcept
    {
        double b = beat - start;
        if (! valid() || b < 0.0 || (! loop && b >= length))
            return nullptr;
        const auto* s = spanAt (chords, std::fmod (b, length));
        return s != nullptr ? &s->chord : nullptr;
    }
};

/** Nombres en español al cifrado inglés: «Lam7/Sol» → «Am7/G». */
inline std::string toLetters (const std::string& word)
{
    static constexpr struct { const char* name; char letter; } names[] = { { "Sol", 'G' }, { "Do", 'C' }, { "Re", 'D' }, { "Mi", 'E' }, { "Fa", 'F' }, { "La", 'A' }, { "Si", 'B' } };
    std::string out;
    for (size_t i = 0; i < word.size();)
    {
        bool found = false;
        if (i == 0 || word[i - 1] == '/')
            for (const auto& n : names)
                if (const std::string name = n.name; word.compare (i, name.size(), name) == 0 && word.compare (i, 4, "Fadd") != 0)
                {
                    out += n.letter;
                    i += name.size();
                    found = true;
                    break;
                }
        if (! found) out += word[i++];
    }
    return out;
}

inline Progression parseProgression (const std::string& text, double barBeats)
{
    struct Item { Chord chord; double beats = 0.0; }; // 0: lo que le toque
    Progression p;
    std::vector<std::vector<Item>> bars (1);
    const bool barred = text.find ('|') != std::string::npos;
    std::string word;
    auto flush = [&] {
        if (word.empty() || ! p.wrong.empty())
            return;
        auto name = word;
        Item item;
        if (const auto colon = name.find (':'); colon != std::string::npos)
        {
            const auto digits = name.substr (colon + 1);
            const bool number = ! digits.empty() && digits.size() < 7 && digits.find_first_not_of ("0123456789.") == std::string::npos
                             && std::count (digits.begin(), digits.end(), '.') <= 1 && digits != ".";
            item.beats = number ? std::strtod (digits.c_str(), nullptr) : 0.0;
            name.resize (colon);
            if (item.beats < 0.25) // también evita progresiones diminutas repetidas miles de veces
            {
                p.wrong = word;
                return;
            }
        }
        if (name == "%")
        {
            // Entre barras, un compás que solo es «%» copia el anterior; si no, repite el último acorde.
            if (barred && bars.back().empty() && item.beats == 0.0 && bars.size() > 1) bars.back() = bars[bars.size() - 2];
            else
            {
                const Item* last = nullptr;
                for (const auto& b : bars)
                    if (! b.empty()) last = &b.back();
                if (last == nullptr) { p.wrong = word; return; }
                item.chord = last->chord;
                bars.back().push_back (item);
            }
        }
        else if (name == "-" || parseChord (toLetters (name), item.chord)) bars.back().push_back (item);
        else p.wrong = word;
        word.clear();
        if (! barred && ! bars.back().empty()) bars.emplace_back();
    };
    for (const char c : text)
    {
        if (c == '|' || (barred && c == '\n'))
        {
            flush();
            if (! bars.back().empty()) bars.emplace_back();
        }
        else if (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == ',') flush();
        else word += c;
    }
    flush();
    if (! p.wrong.empty())
        return p;
    for (const auto& bar : bars)
    {
        double told = 0.0;
        int open = 0;
        for (const auto& i : bar)
        {
            told += i.beats;
            open += i.beats <= 0.0;
        }
        // Lo que quede del compás se reparte; si las duraciones escritas ya lo llenan, un compás más.
        const double left = barBeats - told > 1.0e-6 ? barBeats - told : barBeats;
        for (const auto& i : bar)
        {
            const double beats = i.beats > 0.0 ? i.beats : left / open;
            if (i.chord.valid())
            {
                if (! p.chords.empty() && p.chords.back().chord == i.chord && p.length - p.chords.back().to < 1.0e-9) p.chords.back().to = p.length + beats;
                else p.chords.push_back ({ p.length, p.length + beats, i.chord });
            }
            p.length += beats;
        }
    }
    return p;
}

/** Acordes oídos, ajustados al pulso: en cada uno, el que más dura, y sin islas de un solo pulso. Acierta más que la
    decisión instantánea (GuitarSet, ver POC5), pero necesita conocer lo que viene: solo para Pista. */
inline std::vector<ChordSpan> byBeats (const std::vector<ChordSpan>& spans)
{
    std::map<long, std::pair<Chord, double>> beats;
    for (const auto& s : spans)
        for (long b = (long) std::floor (s.from); b < s.to; ++b)
        {
            const double d = std::min (s.to, b + 1.0) - std::max (s.from, (double) b);
            auto& most = beats[b];
            if (d > most.second + 1.0e-6) most = { s.chord, d };
        }
    for (auto& [b, c] : beats)
    {
        const auto before = beats.find (b - 1), after = beats.find (b + 1);
        if (before != beats.end() && after != beats.end() && before->second.first == after->second.first) c.first = before->second.first;
    }
    std::vector<ChordSpan> out;
    for (const auto& [b, c] : beats)
        if (! out.empty() && out.back().to == (double) b && out.back().chord == c.first) out.back().to = b + 1.0;
        else out.push_back ({ (double) b, b + 1.0, c.first });
    return out;
}

/** Lo contrario: escribe unos tramos como texto por compases, ajustados al pulso, desde el compás `firstBar` (0 = el primero). */
inline std::string writeProgression (const std::vector<ChordSpan>& spans, double barBeats, int firstBar, int bars)
{
    const int beats = std::max (1, (int) std::lround (barBeats));
    std::string out;
    Chord last;
    for (int b = 0; b < bars; ++b)
    {
        // El acorde que más dura en cada pulso.
        std::vector<Chord> heard;
        for (int k = 0; k < beats; ++k)
        {
            const double from = (firstBar + b) * barBeats + k * barBeats / beats, to = from + barBeats / beats;
            Chord best;
            double most = 0.0;
            for (const auto& s : spans)
                if (const double d = std::min (to, s.to) - std::max (from, s.from); d > most + 1.0e-6)
                {
                    most = d;
                    best = s.chord;
                }
            heard.push_back (best.valid() ? best : last); // un hueco sigue con lo que sonaba
            last = heard.back();
        }
        if (b > 0) out += b % 4 == 0 ? " |\n" : " | ";
        std::vector<std::pair<Chord, int>> runs;
        for (const auto& c : heard)
            if (! runs.empty() && runs.back().first == c) ++runs.back().second;
            else runs.push_back ({ c, 1 });
        const bool even = std::all_of (runs.begin(), runs.end(), [&] (const auto& r) { return r.second == runs.front().second; });
        for (size_t i = 0; i < runs.size(); ++i)
        {
            if (i > 0) out += ' ';
            out += runs[i].first.valid() ? chordName (runs[i].first) : "-";
            if (! even) out += ":" + std::to_string (runs[i].second);
        }
    }
    return out;
}

//==============================================================================
/** Reconoce los acordes que se tocan (RF-MID-02). Espera 30 ms desde la última nota: los dedos no caen a la vez. Soltar notas
    nunca da un acorde nuevo. Con `latch`, el acorde sigue hasta el siguiente. Apto para el hilo de audio. */
class ChordListener
{
public:
    static constexpr double settle = 0.03; // segundos

    void reset() noexcept { *this = {}; }
    void on (int note, double seconds) noexcept
    {
        if (! pending)
        {
            onset = seconds;
            struck.fill (false);
        }
        pending = true;
        lastOn = seconds;
        ++held[(size_t) (note & 127)];
        struck[(size_t) (note & 127)] = true;
    }
    void off (int note) noexcept
    {
        if (auto& h = held[(size_t) (note & 127)]; h > 0) --h;
    }
    void allOff() noexcept { held.fill (0); }

    /** Pone el acorde al día. Devuelve true si ha cambiado. */
    bool update (double seconds, bool latch) noexcept
    {
        const auto before = now;
        if (pending && seconds - lastOn >= settle - 1.0e-9)
        {
            pending = false;
            PcMask notes = 0;
            int bass = -1;
            for (int n = 0; n < 128; ++n)
                if (held[(size_t) n] > 0 || struck[(size_t) n])
                {
                    if (bass < 0) bass = n;
                    notes |= bit (n);
                }
            if (const auto c = identify (notes, bass); c.valid())
            {
                now = c;
                since = onset;
            }
        }
        if (! latch && ! pending && std::all_of (held.begin(), held.end(), [] (int h) { return h == 0; }))
            now = {};
        return ! (now == before);
    }
    const Chord& chord() const noexcept { return now; }
    double start() const noexcept { return since; } // cuándo empezó a tocarse

private:
    std::array<int, 128> held {};
    std::array<bool, 128> struck {};
    bool pending = false;
    double onset = 0.0, lastOn = 0.0, since = 0.0;
    Chord now;
};

/** Los acordes de unas notas ya recibidas, con las mismas reglas. `secondsPerBeat`: para los 30 ms de margen. */
inline std::vector<ChordSpan> chordsOf (const std::vector<PlayedNote>& notes, double secondsPerBeat, bool latch, double end)
{
    struct Event { double beat; bool on; int note; };
    std::vector<Event> events;
    for (const auto& n : notes)
    {
        events.push_back ({ n.beat, true, n.note });
        events.push_back ({ n.beat + n.length, false, n.note });
    }
    std::sort (events.begin(), events.end(), [] (const Event& a, const Event& b) { return a.beat != b.beat ? a.beat < b.beat : a.on < b.on; });
    ChordListener l;
    std::vector<ChordSpan> out;
    const double wait = ChordListener::settle / secondsPerBeat;
    auto take = [&] (double beat) { // beat: cuándo se mira
        if (! l.update (beat * secondsPerBeat, latch))
            return;
        const double from = l.chord().valid() ? l.start() / secondsPerBeat : beat;
        if (! out.empty()) out.back().to = std::min (out.back().to, from);
        if (l.chord().valid()) out.push_back ({ from, 1.0e9, l.chord() });
    };
    double lastOn = -1.0e9;
    for (size_t i = 0; i < events.size(); ++i)
    {
        const auto& e = events[i];
        if (lastOn > -1.0e8 && e.beat >= lastOn + wait) { take (lastOn + wait); lastOn = -1.0e9; }
        if (e.on) { l.on (e.note, e.beat * secondsPerBeat); lastOn = e.beat; }
        else      l.off (e.note);
        if (i + 1 == events.size() || events[i + 1].beat > e.beat) take (e.beat);
    }
    if (lastOn > -1.0e8) take (lastOn + wait);
    for (auto& s : out) s.to = std::min (s.to, end);
    std::erase_if (out, [] (const ChordSpan& s) { return s.to - s.from < 1.0e-6; });
    return out;
}

/** Notas para una voz, como en directo. `channel` 1-4: la más aguda de ese canal. 0: la `rank`-ésima más aguda de todas (0 = la primera). */
inline std::vector<NoteSpan> melodyOf (const std::vector<PlayedNote>& notes, int channel, int rank)
{
    std::vector<std::pair<double, const PlayedNote*>> edges;
    for (const auto& n : notes)
        if (channel == 0 || n.channel == channel)
        {
            edges.push_back ({ n.beat, &n });
            edges.push_back ({ n.beat + n.length, &n });
        }
    std::sort (edges.begin(), edges.end(), [] (const auto& a, const auto& b) { return a.first < b.first; });
    std::vector<NoteSpan> out;
    std::array<int, 128> held {};
    for (size_t i = 0; i < edges.size(); ++i)
    {
        const auto& [beat, n] = edges[i];
        held[(size_t) (n->note & 127)] += beat == n->beat && n->length > 0.0 ? 1 : -1;
        if (i + 1 == edges.size() || edges[i + 1].first - beat < 1.0e-9)
            continue;
        int note = -1;
        for (int k = 127, left = channel == 0 ? rank : 0; k >= 0 && note < 0; --k)
            if (held[(size_t) k] > 0 && left-- == 0) note = k;
        if (note < 0)
            continue;
        if (! out.empty() && out.back().note == note && beat - out.back().to < 1.0e-9
            && std::none_of (edges.begin(), edges.end(), [&] (const auto& e) { return e.first == beat && e.second->beat == beat && e.second->note == note; }))
            out.back().to = edges[i + 1].first;
        else out.push_back ({ beat, edges[i + 1].first, note });
    }
    return out;
}

//==============================================================================
/** Pulso de cada segundo de la canción, aprendido al reproducir (un punto cada medio segundo). Fuera de lo conocido, tempo constante. */
class TempoMap
{
public:
    static constexpr double step = 0.5;

    /** Lo que se sabe sin haber reproducido: un punto y el tempo. */
    void setAnchor (double seconds, double beat, double beatsPerSecond) noexcept
    {
        if (beatsPerSecond > 0.0) { anchorSeconds = seconds; anchorBeat = beat; slope = beatsPerSecond; }
    }
    /** Un tramo reproducido, de `s0` a `s1` segundos. Si contradice lo aprendido, el tempo ha cambiado: se empieza de nuevo. */
    void learn (double s0, double b0, double s1, double b1)
    {
        if (! (s1 > s0) || ! (b1 > b0))
            return;
        for (auto k = (long) std::ceil (s0 / step); k * step <= s1; ++k)
        {
            const double beat = b0 + (k * step - s0) * (b1 - b0) / (s1 - s0);
            if (const auto i = points.find (k); i != points.end() && std::abs (i->second - beat) < 0.02)
                continue;
            else if (i != points.end()) points.clear();
            const auto after = points.lower_bound (k);
            if ((after != points.end() && after->second <= beat) || (after != points.begin() && std::prev (after)->second >= beat)) points.clear();
            points[k] = beat;
        }
    }
    double beatAt (double seconds) const noexcept
    {
        if (points.empty()) return anchorBeat + (seconds - anchorSeconds) * slope;
        const auto after = points.upper_bound ((long) std::floor (seconds / step));
        if (after == points.begin()) return after->second + (seconds - after->first * step) * edge (true);
        const auto before = std::prev (after);
        const double from = before->first * step;
        if (after == points.end()) return before->second + (seconds - from) * edge (false);
        return before->second + (seconds - from) * (after->second - before->second) / (after->first * step - from);
    }
    double secondsAt (double beat) const noexcept
    {
        if (points.empty()) return anchorSeconds + (beat - anchorBeat) / slope;
        auto after = points.begin();
        while (after != points.end() && after->second <= beat) ++after;
        if (after == points.begin()) return after->first * step + (beat - after->second) / edge (true);
        const auto before = std::prev (after);
        const double from = before->first * step;
        if (after == points.end()) return from + (beat - before->second) / edge (false);
        return from + (beat - before->second) * (after->first * step - from) / (after->second - before->second);
    }
    double beatsPerSecond() const noexcept { return slope; }
    void clear() noexcept { points.clear(); }

    /** Los puntos imprescindibles para rehacer el mapa (con tempo constante, dos). */
    std::vector<std::pair<long, double>> essential() const
    {
        std::vector<std::pair<long, double>> all (points.begin(), points.end()), out;
        for (size_t i = 0; i < all.size();)
        {
            out.push_back (all[i]);
            size_t j = i + 1;
            while (j + 1 < all.size())
            {
                const double rate = (all[j + 1].second - all[i].second) / (double) (all[j + 1].first - all[i].first);
                bool straight = true;
                for (size_t k = i + 1; k <= j && straight; ++k)
                    straight = std::abs (all[i].second + rate * (double) (all[k].first - all[i].first) - all[k].second) < 0.002;
                if (! straight) break;
                ++j;
            }
            if (j >= all.size()) break;
            i = j;
        }
        return out;
    }
    void restore (const std::vector<std::pair<long, double>>& p) { points = { p.begin(), p.end() }; }

private:
    /** Pulsos por segundo al principio o al final de lo aprendido. */
    double edge (bool front) const noexcept
    {
        if (points.size() < 2) return slope;
        const auto a = front ? points.begin() : std::prev (points.end(), 2);
        const auto b = std::next (a);
        return (b->second - a->second) / ((double) (b->first - a->first) * step);
    }
    std::map<long, double> points;
    double anchorSeconds = 0.0, anchorBeat = 0.0, slope = 2.0;
};

//==============================================================================
/** Lo que recibe el modo Pista, en segundos de la canción. */
struct SongHarmony
{
    std::vector<ChordSpan> chords;
    std::array<std::vector<NoteSpan>, 4> melody;

    /** Iguales salvo diferencias que no se oyen: así un redondeo del tempo no obliga a calcular de nuevo. */
    bool sameAs (const SongHarmony& o) const noexcept
    {
        const auto near = [] (const auto& a, const auto& b, auto&& what) {
            return a.size() == b.size() && std::equal (a.begin(), a.end(), b.begin(), [&] (const auto& x, const auto& y) {
                return std::abs (x.from - y.from) < 0.005 && std::abs (x.to - y.to) < 0.005 && what (x, y);
            });
        };
        if (! near (chords, o.chords, [] (const auto& x, const auto& y) { return x.chord == y.chord; }))
            return false;
        for (size_t v = 0; v < melody.size(); ++v)
            if (! near (melody[v], o.melody[v], [] (const auto& x, const auto& y) { return x.note == y.note; })) return false;
        return true;
    }
};

/** Junta varias fuentes: en cada momento manda la primera de la lista que tenga acorde (RF-HYB-01/03). */
inline std::vector<ChordSpan> firstOf (const std::vector<const std::vector<ChordSpan>*>& sources)
{
    std::vector<ChordSpan> out;
    for (auto s = sources.rbegin(); s != sources.rend(); ++s)
        for (const auto& c : **s) overwrite (out, c.from, c.to, c.chord);
    return out;
}
}
