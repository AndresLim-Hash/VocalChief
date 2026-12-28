#include "TrackMode.h"

#include <cmath>

namespace vc
{
namespace
{
constexpr char blobTag[8] = { 'V', 'C', 'P', 'I', 'S', 'T', 'A', '1' };
struct BlobHeader { double start, scale; juce::int64 bytes; };
constexpr char notesTag[8] = { 'V', 'C', 'N', 'O', 'T', 'A', 'S', '1' }; // detrás del audio; la 0.6.x lo ignora
constexpr char timesTag[8] = { 'V', 'C', 'T', 'I', 'E', 'M', 'P', '1' }; // detrás de las notas y solo si hay tiempos movidos; antes de la 0.10 se ignora
constexpr char picksTag[8] = { 'V', 'C', 'E', 'L', 'I', 'G', 'E', '1' }; // detrás y solo si hay alternativas elegidas o favoritas; antes de la 0.13 se ignora
constexpr char tonesTag[8] = { 'V', 'C', 'T', 'O', 'N', 'O', 'S', '1' }; // los últimos bytes y solo si hay voces rehechas por frases; antes de la 0.13.1 se ignora
constexpr size_t noteBytes = 24 + 20 * (size_t) TrackMode::numVoices, maxHistory = 200;

std::vector<track::Note> sungNotes (const TrackMode::NoteList& l)
{
    std::vector<track::Note> notes;
    for (const auto& n : l) notes.push_back (n.sung);
    return notes;
}

std::vector<track::NoteTime> timesOf (const TrackMode::NoteList& l, int voice)
{
    std::vector<track::NoteTime> t;
    for (const auto& n : l) t.push_back (n.voice[(size_t) voice].time);
    return t;
}

void setTimes (TrackMode::NoteList& l, int voice, const std::vector<track::NoteTime>& t)
{
    for (size_t i = 0; i < l.size(); ++i) l[i].voice[(size_t) voice].time = t[i];
}

bool anyTime (const TrackMode::NoteList& l)
{
    return std::any_of (l.begin(), l.end(), [] (const auto& n) {
        return std::any_of (n.voice.begin(), n.voice.end(), [] (const auto& v) { return v.time != track::NoteTime(); });
    });
}

/** Tiempos coherentes: bordes ligados iguales, sin solapes y dentro de lo que se puede estirar. */
void settle (TrackMode::NoteList& l, const track::Contour& c)
{
    if (! anyTime (l))
        return;
    const track::Timeline line (c, sungNotes (l));
    for (int v = 0; v < TrackMode::numVoices; ++v)
    {
        auto t = timesOf (l, v);
        line.settle (t);
        setTimes (l, v, t);
    }
}

using Favourites = std::array<std::shared_ptr<const TrackMode::Favourite>, (size_t) TrackMode::numFavourites>;
constexpr int pickBytes = 56, maxPicks = 100000;

void writePicks (juce::OutputStream& o, const std::vector<TrackMode::Pick>& picks, double hop)
{
    o.writeInt ((int) picks.size());
    for (const auto& p : picks)
    {
        o.writeDouble (p.first * hop);
        o.writeDouble ((p.last + 1) * hop);
        for (int x : { p.lead, p.alt, p.count, p.chord.root, p.chord.bass }) o.writeInt (x);
        for (int x : { p.chord.third, p.chord.fifth, p.chord.seventh, p.chord.sus }) o.writeByte ((char) x);
        o.writeInt ((int) p.chord.tensions);
        for (auto x : p.v.n) o.writeByte ((char) x);
        o.writeInt (0);
        o.writeInt (0);
    }
}

/** false si los datos no son válidos. */
bool readPicks (juce::InputStream& in, std::vector<TrackMode::Pick>& picks, const track::Contour& c)
{
    const int count = in.readInt(), frames = (int) c.pitch.size();
    if (count < 0 || count > maxPicks || in.getNumBytesRemaining() < (juce::int64) count * pickBytes)
        return false;
    for (int i = 0; i < count; ++i)
    {
        TrackMode::Pick p;
        const double from = in.readDouble() / c.hop, to = in.readDouble() / c.hop;
        for (int* x : { &p.lead, &p.alt, &p.count, &p.chord.root, &p.chord.bass }) *x = in.readInt();
        for (int* x : { &p.chord.third, &p.chord.fifth, &p.chord.seventh, &p.chord.sus }) *x = (int) (signed char) in.readByte();
        p.chord.tensions = (harmony::PcMask) (in.readInt() & 0xfff);
        for (auto& x : p.v.n) x = (int8_t) in.readByte();
        in.readInt();
        in.readInt();
        if (! std::isfinite (from) || ! std::isfinite (to) || from < -0.5 || to > frames + 1.0 || to <= from)
            return false;
        p.first = juce::roundToInt (from);
        p.last = std::min (juce::roundToInt (to), frames) - 1;
        bool good = p.last >= p.first && p.lead >= 0 && p.lead < 128 && p.alt >= 0 && p.alt < 4 && p.count >= 1 && p.count <= TrackMode::numVoices && p.chord.root >= 0 && p.chord.root < 12 && p.chord.bass >= -1 && p.chord.bass < 12;
        for (int x : { p.chord.third, p.chord.fifth, p.chord.seventh, p.chord.sus }) good = good && x >= -1 && x < 12;
        for (int v = 0; v < TrackMode::numVoices; ++v) good = good && (v < p.count ? p.v.n[(size_t) v] >= 0 : p.v.n[(size_t) v] == -1);
        if (good) picks.push_back (p);
    }
    return true;
}

/** Retoques en segundos, para que no dependan del paso del análisis. */
juce::MemoryBlock packNotes (const TrackMode::NoteList& list, const Favourites& favourites, double hop)
{
    juce::MemoryBlock b;
    juce::MemoryOutputStream o (b, false);
    o.write (notesTag, sizeof notesTag);
    o.writeInt ((int) list.size());
    for (const auto& n : list)
    {
        o.writeDouble (n.sung.first * hop);
        o.writeDouble ((n.sung.last + 1) * hop);
        o.writeInt (n.sung.midi);
        o.writeInt (n.corrected ? 1 : 0);
        for (const auto& v : n.voice)
        {
            o.writeInt (v.note);
            o.writeFloat (v.vibrato);
            o.writeFloat (v.gain);
            o.writeFloat (v.timbre);
            o.writeInt (v.mute ? 1 : 0);
        }
    }
    if (anyTime (list))
    {
        o.write (timesTag, sizeof timesTag);
        for (const auto& n : list)
            for (const auto& v : n.voice)
            {
                o.writeFloat (v.time.on);
                o.writeFloat (v.time.off);
            }
    }
    const auto picks = TrackMode::picksOf (list);
    if (! picks.empty() || std::any_of (favourites.begin(), favourites.end(), [] (const auto& f) { return f != nullptr; }))
    {
        o.write (picksTag, sizeof picksTag);
        writePicks (o, picks, hop);
        for (const auto& f : favourites)
        {
            o.writeInt (f != nullptr ? 1 : 0);
            if (f == nullptr) continue;
            o.writeInt (f->style);
            o.writeInt (f->height);
            writePicks (o, f->picks, hop);
        }
    }
    o.flush();
    return b;
}

float within (float v, float lo, float hi, float otherwise) { return std::isfinite (v) ? juce::jlimit (lo, hi, v) : otherwise; }

/** Vacía si los datos no son válidos o no encajan con el audio. */
TrackMode::NoteList unpackNotes (const juce::MemoryBlock& b, const track::Contour& c, Favourites& favourites)
{
    favourites = {};
    TrackMode::NoteList list;
    if (b.getSize() < sizeof notesTag + 4 || std::memcmp (b.getData(), notesTag, sizeof notesTag) != 0)
        return list;
    juce::MemoryInputStream in (b, false);
    in.setPosition ((juce::int64) sizeof notesTag);
    const int count = in.readInt();
    if (count <= 0 || (size_t) count > (b.getSize() - sizeof notesTag - 4) / noteBytes)
        return list;
    int previous = -1;
    for (int i = 0; i < count; ++i)
    {
        TrackMode::EditNote n;
        const double from = in.readDouble() / c.hop, to = in.readDouble() / c.hop;
        if (! std::isfinite (from) || ! std::isfinite (to) || from < 0.0 || to > (double) c.pitch.size() + 1.0)
            return {};
        n.sung.first = juce::roundToInt (from);
        n.sung.last = std::min (juce::roundToInt (to), (int) c.pitch.size()) - 1;
        n.sung.midi = juce::jlimit (0, 127, in.readInt());
        n.corrected = (in.readInt() & 1) != 0;
        n.sung.centre = track::centreOf (c, n.sung.first, n.sung.last);
        if (n.sung.first <= previous || n.sung.last < n.sung.first)
            return {};
        if (n.sung.centre <= 0.0f) n.sung.centre = (float) n.sung.midi;
        previous = n.sung.last;
        for (auto& v : n.voice)
        {
            v.note = juce::jlimit (-1, 127, in.readInt());
            v.vibrato = within (in.readFloat(), 0.0f, 2.0f, 1.0f);
            v.gain = within (in.readFloat(), TrackMode::minGain, TrackMode::maxGain, 0.0f);
            v.timbre = within (in.readFloat(), -TrackMode::maxTimbre, TrackMode::maxTimbre, 0.0f);
            v.mute = (in.readInt() & 1) != 0;
        }
        list.push_back (n);
    }
    const auto next = [&in] (const char (&wanted)[8]) {
        char tag[8] = {};
        const auto at = in.getPosition();
        if (in.read (tag, sizeof tag) == (int) sizeof tag && std::memcmp (tag, wanted, sizeof tag) == 0)
            return true;
        in.setPosition (at);
        return false;
    };
    if (in.getNumBytesRemaining() >= (juce::int64) (8 + (size_t) count * TrackMode::numVoices * 8) && next (timesTag))
    {
        const float most = (float) TrackMode::maxSeconds;
        for (auto& n : list)
            for (auto& v : n.voice)
            {
                v.time.on = within (in.readFloat(), -most, most, 0.0f);
                v.time.off = within (in.readFloat(), -most, most, 0.0f);
            }
        settle (list, c);
    }
    if (std::vector<TrackMode::Pick> picks; next (picksTag) && readPicks (in, picks, c))
    {
        TrackMode::setPicks (list, picks);
        for (auto& f : favourites)
        {
            if (in.getNumBytesRemaining() < 4) break;
            if (in.readInt() != 1) continue;
            auto one = std::make_shared<TrackMode::Favourite>();
            one->style = juce::jlimit (-1, (int) harmony::StyleId::Count - 1, in.readInt());
            one->height = juce::jlimit (0, 2, in.readInt());
            if (! readPicks (in, one->picks, c)) break;
            f = one;
        }
    }
    return list;
}

/** Retoques que haya detrás del audio en lo guardado. */
juce::MemoryBlock notesIn (const void* data, size_t size)
{
    BlobHeader h;
    std::memcpy (&h, static_cast<const char*> (data) + sizeof blobTag, sizeof h);
    const size_t offset = sizeof blobTag + sizeof h;
    if (h.bytes <= 0 || (juce::uint64) h.bytes >= size - offset)
        return {};
    return { static_cast<const char*> (data) + offset + (size_t) h.bytes, size - offset - (size_t) h.bytes };
}

}

std::vector<float> resampled (const std::vector<float>& x, double from, double to)
{
    if (std::abs (from - to) < 0.5 || x.empty())
        return x;
    constexpr int phases = 512;
    const double ratio = from / to, cut = 0.96 * std::min (1.0, to / from);
    const int half = (int) std::ceil (32.0 / cut), taps = 2 * half;
    std::vector<float> table ((size_t) ((phases + 1) * taps));
    for (int p = 0; p <= phases; ++p)
        for (int k = 0; k < taps; ++k)
        {
            const double d = k - half + 1 - (double) p / phases, a = juce::MathConstants<double>::pi * d * cut;
            const double w = std::abs (d) < half ? 0.5 + 0.5 * std::cos (juce::MathConstants<double>::pi * d / half) : 0.0;
            table[(size_t) (p * taps + k)] = (float) (cut * w * (std::abs (a) < 1e-9 ? 1.0 : std::sin (a) / a));
        }
    std::vector<float> y ((size_t) ((double) x.size() / ratio));
    const auto n = (long long) x.size();
    for (size_t i = 0; i < y.size(); ++i)
    {
        const double at = (double) i * ratio, f = (at - std::floor (at)) * phases;
        const auto base = (long long) at - half + 1;
        const int p = (int) f;
        const float u = (float) (f - p), *a = table.data() + p * taps, *b = a + taps;
        float s = 0.0f;
        for (int k = 0; k < taps; ++k)
            if (base + k >= 0 && base + k < n)
                s += x[(size_t) (base + k)] * (a[k] + u * (b[k] - a[k]));
        y[i] = s;
    }
    return y;
}

namespace
{
float peakOf (const std::vector<float>& x)
{
    const auto r = juce::FloatVectorOperations::findMinAndMax (x.data(), (int) x.size());
    return std::max (-r.getStart(), r.getEnd());
}

struct Worker : juce::Thread
{
    explicit Worker (std::function<void()> f) : juce::Thread ("VocalChief voz"), job (std::move (f)) { startThread (Priority::low); }
    ~Worker() override { waitForThreadToExit (-1); }
    void run() override { job(); }
    std::function<void()> job;
};
}

bool TrackMode::Settings::operator== (const Settings& o) const
{
    if (enabled != o.enabled || ! (scale == o.scale) || hardness != o.hardness || variation != o.variation || harmony != o.harmony || start != o.start || style != o.style || height != o.height || character != o.character)
        return false;
    for (size_t v = 0; v < voices.size(); ++v)
        if (voices[v].mode != o.voices[v].mode || voices[v].semitones != o.voices[v].semitones || voices[v].degrees != o.voices[v].degrees)
            return false;
    return true;
}

TrackMode::TrackMode (std::function<Settings()> reader) : juce::Thread ("VocalChief pista"), read (std::move (reader)) {}

TrackMode::~TrackMode()
{
    cancel = true;
    signalThreadShouldExit();
    notify();
    stopThread (-1);
}

//==============================================================================
void TrackMode::prepare (double sampleRate)
{
    if (std::abs (rate.exchange (sampleRate) - sampleRate) > 0.5)
        stopCapture(); // una captura no puede mezclar frecuencias
    expected = -1;
    if (! isThreadRunning())
        startThread (Priority::low);
}

void TrackMode::arm()
{
    auto c = std::make_unique<Capture>();
    c->rate = rate.load();
    c->data.assign ((size_t) (maxSeconds * c->rate), 0.0f);
    trouble = 0;
    {
        const juce::SpinLock::ScopedLockType sl (captureLock);
        std::swap (capture, c);
        armed = true;
        writing = false;
    }
}

void TrackMode::stopCapture()
{
    std::unique_ptr<Capture> unused;
    {
        const juce::SpinLock::ScopedLockType sl (captureLock);
        if (capture != nullptr && capture->written > 0) capture->done = true;
        else std::swap (unused, capture);
        armed = writing = false;
    }
    notify();
}

void TrackMode::loadFile (const juce::File& f, double startSeconds)
{
    {
        const juce::ScopedLock sl (inputLock);
        fileToLoad = f;
        startWanted = std::max (0.0, startSeconds);
        ++pending;
    }
    trouble = 0;
    notify();
}

void TrackMode::setStart (double seconds)
{
    {
        const juce::ScopedLock sl (inputLock);
        startWanted = std::max (0.0, seconds);
        ++pending;
    }
    notify();
}

void TrackMode::clear()
{
    // El deshacer del host no ve esta voz (no es un parámetro): se guarda aquí para poder recuperarla.
    juce::MemoryBlock now;
    save (now);
    if (now.getSize() > 0)
        removed = std::move (now);
    stopCapture();
    {
        const juce::ScopedLock sl (inputLock);
        clearRequested = true;
        ++clears;
        blobToLoad.reset(); // lo que estuviera por abrir tampoco se quiere ya
        fileToLoad = juce::File();
        ++pending;
        cancel = true; // con el cerrojo: solo corta lo que ya estaba en marcha, nunca lo que se pida después
    }
    trouble = 0;
    notify();
}

void TrackMode::recover()
{
    if (! canRecover())
        return;
    restore (removed.getData(), removed.getSize());
    removed.reset();
    trouble = 0;
    changed = true;
}

void TrackMode::save (juce::MemoryBlock& dest) const
{
    const juce::ScopedLock sl (inputLock);
    // Un proyecto recién abierto puede guardarse antes de que el hilo haya leído su voz: se devuelve tal cual llegó.
    if (blobToLoad != nullptr)
    {
        dest.append (blobToLoad->getData(), blobToLoad->getSize());
        return;
    }
    if (savedAudio == nullptr || clearRequested)
        return;
    dest.append (blobTag, sizeof blobTag);
    dest.append (&savedStart, sizeof savedStart);
    dest.append (savedAudio->getData(), savedAudio->getSize());
    if (tune == nullptr || list == nullptr)
        dest.append (storedNotes.getData(), storedNotes.getSize()); // aún sin analizar: tal como llegaron
    else if (const auto extra = packTones (tones); *list != tune->automatic || hasFavourites() || extra.getSize() > 0)
    {
        const auto packed = packNotes (*list, favourites, tune->contour.hop);
        dest.append (packed.getData(), packed.getSize());
        dest.append (extra.getData(), extra.getSize());
    }
}

//==============================================================================
std::shared_ptr<const TrackMode::Score> TrackMode::score() const
{
    const juce::ScopedLock sl (inputLock);
    return tune;
}

std::shared_ptr<const TrackMode::NoteList> TrackMode::notes() const
{
    const juce::ScopedLock sl (inputLock);
    return list;
}

bool TrackMode::edited() const
{
    const juce::ScopedLock sl (inputLock);
    return tune != nullptr && list != nullptr && *list != tune->automatic;
}

bool TrackMode::canUndo() const { const juce::ScopedLock sl (inputLock); return ! past.empty(); }
bool TrackMode::canRedo() const { const juce::ScopedLock sl (inputLock); return ! future.empty(); }

void TrackMode::setNotes (std::shared_ptr<const NoteList> l)
{
    list = std::move (l);
    ++notesAsked;
}

bool TrackMode::edit (NoteList next)
{
    {
        const juce::ScopedLock sl (inputLock);
        if (tune == nullptr || list == nullptr || clearRequested)
            return false;
        settle (next, tune->contour);
        if (next == *list)
            return false;
        past.push_back (list);
        if (past.size() > maxHistory) past.erase (past.begin());
        future.clear();
        setNotes (std::make_shared<const NoteList> (std::move (next)));
    }
    changed = true;
    notify();
    return true;
}

void TrackMode::travel (std::vector<std::shared_ptr<const NoteList>>& from, std::vector<std::shared_ptr<const NoteList>>& to)
{
    {
        const juce::ScopedLock sl (inputLock);
        if (from.empty() || list == nullptr)
            return;
        to.push_back (list);
        setNotes (from.back());
        from.pop_back();
    }
    changed = true;
    notify();
}

void TrackMode::undo() { travel (past, future); }
void TrackMode::redo() { travel (future, past); }

bool TrackMode::hasFavourites() const { return std::any_of (favourites.begin(), favourites.end(), [] (const auto& f) { return f != nullptr; }); }

std::shared_ptr<const TrackMode::Favourite> TrackMode::favourite (int slot) const
{
    const juce::ScopedLock sl (inputLock);
    return favourites[(size_t) slot];
}

void TrackMode::setFavourite (int slot, std::shared_ptr<const Favourite> f)
{
    {
        const juce::ScopedLock sl (inputLock);
        if (tune == nullptr || list == nullptr || clearRequested)
            return;
        favourites[(size_t) slot] = std::move (f);
    }
    changed = true;
}

TrackMode::NoteList TrackMode::readStored()
{
    auto saved = unpackTones (storedNotes);
    for (size_t v = 0; v < saved.size(); ++v)
        if (! saved[v].taps.empty()) tones[v] = std::move (saved[v]);
    return unpackNotes (storedNotes, tune->contour, favourites);
}

juce::uint64 TrackMode::signature (const Made& m)
{
    juce::uint64 h = 14695981039346656037ull;
    const auto add = [&h] (const void* data, size_t bytes) {
        for (size_t i = 0; i < bytes; ++i) h = (h ^ static_cast<const unsigned char*> (data)[i]) * 1099511628211ull;
    };
    const auto all = [&add] (const auto& v) {
        const auto n = (juce::uint64) v.size();
        add (&n, sizeof n);
        add (v.data(), v.size() * sizeof v[0]);
    };
    all (m.plan.shift);
    all (m.plan.timbre);
    all (m.plan.gain);
    all (m.plan.map);
    if (! m.plan.air.empty()) all (m.plan.air); // vacía no cuenta: lo guardado antes de la 0.14 sigue valiendo
    const int method = (int) m.method;
    add (&method, sizeof method);
    add (&m.human, sizeof m.human);
    return h;
}

// Tamaño fijo y al final del todo: se encuentra sin leer lo que hay delante.
constexpr size_t toneBytes = sizeof tonesTag + (size_t) TrackMode::numVoices * (8 + 4 * (size_t) track::detail::toneTaps);

juce::MemoryBlock TrackMode::packTones (const Tones& t)
{
    juce::MemoryBlock b;
    if (std::all_of (t.begin(), t.end(), [] (const auto& x) { return x.taps.empty(); }))
        return b;
    juce::MemoryOutputStream o (b, false);
    o.write (tonesTag, sizeof tonesTag);
    for (const auto& x : t)
    {
        const bool there = x.taps.size() == (size_t) track::detail::toneTaps;
        o.writeInt64 (there ? (juce::int64) x.plan : 0);
        for (int i = 0; i < track::detail::toneTaps; ++i) o.writeFloat (there ? x.taps[(size_t) i] : 0.0f);
    }
    o.flush();
    return b;
}

TrackMode::Tones TrackMode::unpackTones (const juce::MemoryBlock& notes)
{
    Tones t;
    if (notes.getSize() < toneBytes)
        return t;
    const auto* at = static_cast<const char*> (notes.getData()) + notes.getSize() - toneBytes;
    if (std::memcmp (at, tonesTag, sizeof tonesTag) != 0)
        return t;
    juce::MemoryInputStream in (at + sizeof tonesTag, toneBytes - sizeof tonesTag, false);
    for (auto& x : t)
    {
        x.plan = (juce::uint64) in.readInt64();
        x.taps.resize ((size_t) track::detail::toneTaps);
        float most = 0.0f;
        bool good = true;
        for (auto& f : x.taps)
        {
            f = in.readFloat();
            good = good && std::isfinite (f) && std::abs (f) < 16.0f;
            most = std::max (most, std::abs (f));
        }
        if (! good || most <= 0.0f) x = {}; // todo a cero: esa voz no lo lleva
    }
    return t;
}

void TrackMode::useStoredNotes()
{
    auto l = readStored();
    storedNotes.reset();
    past.clear();
    future.clear();
    setNotes (std::make_shared<const NoteList> (l.empty() ? tune->automatic : std::move (l)));
}

TrackMode::Settings TrackMode::settings() const
{
    auto s = read();
    const juce::ScopedLock sl (inputLock);
    s.start = savedStart;
    s.arranged = arranged;
    return s;
}

int TrackMode::proposal (const Settings& s, int voice, int sung, double seconds)
{
    const auto& u = s.voices[(size_t) voice];
    switch (u.mode)
    {
        case VoiceMode::Off:   return -1;
        case VoiceMode::Fixed: return sung + u.semitones;
        case VoiceMode::Diatonic:
        {
            // Como en LIVE: con acorde, él decide la especie del intervalo; sin acorde, la escala.
            const auto* c = s.harmony != nullptr ? harmony::spanAt (s.harmony->chords, seconds) : nullptr;
            return c != nullptr ? harmony::chromatic (sung, u.degrees, c->chord, s.scale) : harmony::diatonic (sung, u.degrees, s.scale);
        }
        case VoiceMode::Midi:
        {
            const auto* n = s.harmony != nullptr ? harmony::spanAt (s.harmony->melody[(size_t) voice], seconds) : nullptr;
            if (n == nullptr) return -1;
            int note = n->note;
            while (note - sung > 24) note -= 12; // más de dos octavas ya no suena a voz
            while (sung - note > 24) note += 12;
            return note;
        }
    }
    return -1;
}

namespace
{
/** Une los trozos iguales, y los de menos de 120 ms pasan al vecino más largo: quien canta se adelanta o se retrasa un poco al acorde. */
template <class Length>
void mergeShort (std::vector<TrackMode::Piece>& out, Length&& length)
{
    for (;;)
    {
        for (size_t i = 1; i < out.size();)
            if (out[i].note == out[i - 1].note)
            {
                out[i - 1].last = out[i].last;
                out.erase (out.begin() + (long) i);
            }
            else ++i;
        const auto least = std::min_element (out.begin(), out.end(), [&] (const auto& a, const auto& b) { return length (a) < length (b); });
        if (out.size() < 2 || length (*least) >= 0.12)
            return;
        const bool right = least == out.begin() || (least + 1 != out.end() && length (*(least + 1)) > length (*(least - 1)));
        least->note = right ? (least + 1)->note : (least - 1)->note;
    }
}

int arrangedVoices (const TrackMode::Settings& s)
{
    return (int) std::count_if (s.voices.begin(), s.voices.end(), [] (const auto& v) { return v.mode == VoiceMode::Diatonic; });
}
}

/** Reparte las notas entre las voces en Diatónico, con toda la melodía a la vista (D-056). Hilo de trabajo. */
std::shared_ptr<const TrackMode::Arranged> TrackMode::arrange (const Settings& s, const Score& score, const NoteList& l) const
{
    const int count = arrangedVoices (s);
    if (s.style < 0 || count == 0 || l.empty())
        return nullptr;
    auto a = std::make_shared<Arranged>();
    a->style = s.style;
    a->count = count;
    a->height = s.height;
    a->scale = s.scale;
    a->harmony = s.harmony;
    a->start = s.start;
    for (const auto& n : l) a->notes.push_back ({ n.sung.first, n.sung.last, n.sung.midi, n.picks });
    if (const auto& o = s.arranged; o != nullptr && o->style == a->style && o->count == count && o->height == a->height && o->scale == a->scale
                                    && o->harmony == a->harmony && o->start == a->start && o->notes == a->notes)
        return o;

    const double hop = score.contour.hop;
    const auto when = [&] (int frame) { return s.start + frame * hop; };
    auto& events = a->leads;
    auto& chords = a->chords;
    std::vector<harmony::Voicing> fixed;
    harmony::Chord implied;
    auto& cfg = a->config;
    size_t used = 0, saved = 0;
    cfg.tessitura = { 127, 0 };
    for (const auto& n : a->notes)
    {
        std::vector<Piece> parts { { n.first, n.last, -1 } }; // aquí `note` es el índice del acorde
        if (s.harmony != nullptr)
        {
            const auto& spans = s.harmony->chords;
            const double from = when (n.first), to = when (n.last + 1);
            std::vector<int> cuts { n.first };
            for (auto i = std::partition_point (spans.begin(), spans.end(), [&] (const auto& c) { return c.to <= from; }); i != spans.end() && i->from < to; ++i)
                for (double t : { i->from, i->to })
                    if (const int f = juce::roundToInt ((t - s.start) / hop); f > n.first && f <= n.last) cuts.push_back (f);
            std::sort (cuts.begin(), cuts.end());
            cuts.erase (std::unique (cuts.begin(), cuts.end()), cuts.end());
            parts.clear();
            for (size_t i = 0; i < cuts.size(); ++i)
            {
                const int end = i + 1 < cuts.size() ? cuts[i + 1] - 1 : n.last;
                const auto* c = harmony::spanAt (spans, 0.5 * (when (cuts[i]) + when (end + 1)));
                parts.push_back ({ cuts[i], end, c != nullptr ? (int) (c - spans.data()) : -1 });
            }
            mergeShort (parts, [&] (const Piece& p) { return (p.last - p.first + 1) * hop; });
        }
        for (const auto& p : parts)
        {
            if (p.note < 0) implied = harmony::impliedChord (n.midi, s.scale, implied);
            const auto& chord = p.note >= 0 ? s.harmony->chords[(size_t) p.note].chord : implied;
            if (chords.empty() || ! (chords.back().chord == chord)) chords.push_back ({ chord, (int) events.size(), 0 });
            ++chords.back().count;
            events.push_back ({ when (p.first), (p.last - p.first + 1) * hop, n.midi, (int) chords.size() - 1, false });
            a->events.push_back ({ p.first, p.last, {} });

            // La alternativa elegida para esta nota y este acorde, si la hay y aún encaja.
            const Pick* pick = nullptr;
            for (const auto& q : n.picks)
                if (q.lead == n.midi && q.count == count && q.chord == chord
                    && 2 * (std::min (p.last, q.last) - std::max (p.first, q.first) + 1) > std::max (p.last - p.first, q.last - q.first) + 1) pick = &q;
            fixed.push_back (pick != nullptr ? pick->v : harmony::Voicing {});
            used += pick != nullptr;

            // Un grupo acaba con el acorde y, si dura mucho, en la primera pausa: elegir de una vez media canción no sirve.
            auto& groups = a->groups;
            bool open = groups.empty() || groups.back().chord != chord;
            if (! open && p.first == n.first)
            {
                const auto& before = a->events[a->events.size() - 2];
                const double length = (p.first - a->events[(size_t) groups.back().begin].first) * hop;
                open = length >= 10.0 || (length >= 4.0 && (p.first - before.last - 1) * hop >= 0.25);
            }
            if (open) groups.push_back ({ (int) a->events.size() - 1, 0, chord });
            groups.back().end = (int) a->events.size();
            if (pick != nullptr && groups.back().alt < 0) groups.back().alt = pick->alt;
        }
        saved += n.picks.size();
        cfg.tessitura.lo = std::min (cfg.tessitura.lo, n.midi);
        cfg.tessitura.hi = std::max (cfg.tessitura.hi, n.midi);
    }
    cfg.style = (harmony::StyleId) s.style;
    cfg.height = s.height;
    cfg.nVoices = count;
    cfg.scale = s.scale;
    cfg.top = LiveEngine::highestNote;
    cfg.computeOptions = false;
    cfg.stop = &cancel;
    harmony::Arranger arranger;
    arranger.configure (cfg);
    arranger.classify (events, chords);
    if (used == 0) fixed.clear();
    const auto path = arranger.arrangePath (events, chords, fixed);
    for (size_t i = 0; i < a->events.size(); ++i) a->events[i].v = path[i];
    a->waiting = (int) (saved - std::min (saved, used));
    cfg.stop = nullptr; // `options` lo usa después, desde otro hilo
    return a;
}

//==============================================================================
TrackMode::Options TrackMode::options (const Arranged& a, int group, const std::vector<harmony::Voicing>& avoid)
{
    std::vector<harmony::Voicing> path;
    for (const auto& e : a.events) path.push_back (e.v);
    const auto& g = a.groups[(size_t) group];
    harmony::Arranger arranger;
    arranger.configure (a.config);
    return arranger.propose (a.leads, a.chords, path, g.begin, g.end, g.alt, avoid);
}

void TrackMode::choose (NoteList& l, const Arranged& a, int group, int alt, const std::vector<harmony::Voicing>& notes)
{
    const auto& g = a.groups[(size_t) group];
    for (int i = g.begin; i < g.end; ++i)
    {
        const auto& e = a.events[(size_t) i];
        const auto n = std::partition_point (l.begin(), l.end(), [&] (const auto& x) { return x.sung.last < e.first; });
        if (n == l.end() || n->sung.first > e.first)
            continue;
        std::erase_if (n->picks, [&] (const Pick& p) { return p.first <= e.last && p.last >= e.first; });
        if ((size_t) (i - g.begin) < notes.size() && ! notes[(size_t) (i - g.begin)].empty())
        {
            n->picks.push_back ({ e.first, e.last, a.leads[(size_t) i].lead, g.chord, alt, a.count, notes[(size_t) (i - g.begin)] });
            std::sort (n->picks.begin(), n->picks.end(), [] (const Pick& x, const Pick& y) { return x.first < y.first; });
        }
    }
}

std::pair<int, int> TrackMode::repeatChoice (NoteList& l, const Arranged& a, int group, int alt, const std::vector<harmony::Voicing>& notes)
{
    int done = 0, kept = 0;
    const auto& from = a.groups[(size_t) group];
    for (int k = 0; k < (int) a.groups.size(); ++k)
    {
        const auto& g = a.groups[(size_t) k];
        if (k == group || g.chord != from.chord) continue;
        if (g.alt >= 0) { ++kept; continue; }
        const bool same = g.end - g.begin == from.end - from.begin
                       && std::equal (a.leads.begin() + g.begin, a.leads.begin() + g.end, a.leads.begin() + from.begin, [] (const auto& x, const auto& y) { return x.lead == y.lead; });
        choose (l, a, k, alt, same ? notes : options (a, k)[(size_t) alt]);
        ++done;
    }
    return { done, kept };
}

std::vector<TrackMode::Pick> TrackMode::picksOf (const NoteList& l)
{
    std::vector<Pick> all;
    for (const auto& n : l) all.insert (all.end(), n.picks.begin(), n.picks.end());
    return all;
}

void TrackMode::setPicks (NoteList& l, const std::vector<Pick>& picks)
{
    for (auto& n : l)
    {
        n.picks.clear();
        for (auto p : picks)
        {
            p.first = std::max (p.first, n.sung.first);
            p.last = std::min (p.last, n.sung.last);
            if (p.first <= p.last) n.picks.push_back (p);
        }
    }
}

std::vector<TrackMode::Piece> TrackMode::pieces (const Settings& s, const Score& score, int voice, const EditNote& n, const std::vector<double>& map, bool automatic)
{
    const int first = n.sung.first, last = n.sung.last, fixed = n.voice[(size_t) voice].note;
    const auto mode = s.voices[(size_t) voice].mode;
    if (mode == VoiceMode::Off)
        return { { first, last, -1 } };
    if (fixed >= 0 && ! automatic)
        return { { first, last, fixed } };
    if (mode == VoiceMode::Diatonic && s.style >= 0 && s.arranged != nullptr && s.arranged->count == arrangedVoices (s))
    {
        // Su puesto entre las voces del reparto: la primera es la más aguda.
        size_t rank = 0;
        for (int v = 0; v < voice; ++v) rank += s.voices[(size_t) v].mode == VoiceMode::Diatonic;
        std::vector<Piece> out;
        const auto& events = s.arranged->events;
        for (auto e = std::partition_point (events.begin(), events.end(), [&] (const auto& x) { return x.last < first; }); e != events.end() && e->first <= last; ++e)
            out.push_back ({ std::max (first, e->first), std::min (last, e->last), e->v.n[rank] });
        // Recién partida o unida, la nota puede no coincidir con el reparto: hasta que se rehaga se ve su intervalo.
        if (! out.empty() && out.front().first == first && out.back().last == last && std::none_of (out.begin(), out.end(), [] (const auto& p) { return p.note < 0; }))
        {
            mergeShort (out, [] (const Piece&) { return 1.0; });
            return out;
        }
    }
    // Los acordes van con la canción: en una nota movida cuenta dónde suena, no dónde se cantó.
    const double hop = score.contour.hop;
    auto when = [&] (double sung) { return s.start + (map.empty() ? sung : track::detail::outOf (map, sung)) * hop; };
    const double from = when (first), to = when (last + 1);
    std::vector<int> cuts { first };
    auto cutAt = [&] (double seconds) {
        if (seconds <= from || seconds >= to) return;
        const double there = (seconds - s.start) / hop;
        const int f = juce::roundToInt (map.empty() ? there : (double) track::detail::at (map, there));
        if (f > first && f <= last) cuts.push_back (f);
    };
    auto cutSpans = [&] (const auto& spans) {
        auto i = std::partition_point (spans.begin(), spans.end(), [&] (const auto& c) { return c.to <= from; });
        for (; i != spans.end() && i->from < to; ++i) { cutAt (i->from); cutAt (i->to); }
    };
    if (s.harmony != nullptr && mode == VoiceMode::Diatonic) cutSpans (s.harmony->chords);
    if (s.harmony != nullptr && mode == VoiceMode::Midi)     cutSpans (s.harmony->melody[(size_t) voice]);
    std::sort (cuts.begin(), cuts.end());
    cuts.erase (std::unique (cuts.begin(), cuts.end()), cuts.end());

    std::vector<Piece> out;
    for (size_t i = 0; i < cuts.size(); ++i)
    {
        const int end = i + 1 < cuts.size() ? cuts[i + 1] - 1 : last;
        out.push_back ({ cuts[i], end, proposal (s, voice, n.sung.midi, 0.5 * (when (cuts[i]) + when (end + 1))) });
    }
    mergeShort (out, [&] (const Piece& p) { return when (p.last + 1) - when (p.first); });
    return out;
}

int TrackMode::noteFor (const Settings& s, const Score& score, int voice, const EditNote& n, const std::vector<double>& map, bool automatic)
{
    int note = -1, most = 0;
    for (const auto& p : pieces (s, score, voice, n, map, automatic))
        if (p.note >= 0 && p.last - p.first + 1 > most)
        {
            note = p.note;
            most = p.last - p.first + 1;
        }
    return note;
}

bool TrackMode::cut (NoteList& l, const Score& s, int index, int frame)
{
    if (! juce::isPositiveAndBelow (index, (int) l.size()))
        return false;
    // Ninguna mitad más corta de 30 ms.
    const auto whole = l[(size_t) index];
    const int least = std::max (1, juce::roundToInt (0.03 / s.contour.hop));
    if (frame - whole.sung.first < least || whole.sung.last + 1 - frame < least)
        return false;
    auto a = whole, b = whole;
    a.sung.last = frame - 1;
    b.sung.first = frame;
    NoteList halves { a, b };
    setPicks (halves, whole.picks);
    a.picks = halves[0].picks;
    b.picks = halves[1].picks;
    for (int v = 0; v < numVoices; ++v) // en una nota movida, el corte queda donde sonaba
        if (const auto map = timeMap (l, s, v); ! map.empty())
            a.voice[(size_t) v].time.off = b.voice[(size_t) v].time.on = (float) ((track::detail::outOf (map, frame) - frame) * s.contour.hop);
    for (auto* n : { &a, &b })
    {
        const float centre = track::centreOf (s.contour, n->sung.first, n->sung.last);
        if (centre <= 0.0f)
            continue;
        n->sung.centre = centre;
        if (! whole.corrected) n->sung.midi = juce::roundToInt (centre - s.tuning);
    }
    l[(size_t) index] = a;
    l.insert (l.begin() + index + 1, b);
    return true;
}

bool TrackMode::join (NoteList& l, const Score& s, int first, int last)
{
    if (first < 0 || last <= first || last >= (int) l.size())
        return false;
    // Manda la más larga.
    int best = first;
    for (int i = first; i <= last; ++i)
        if (l[(size_t) i].sung.last - l[(size_t) i].sung.first > l[(size_t) best].sung.last - l[(size_t) best].sung.first) best = i;
    auto n = l[(size_t) best];
    n.sung.first = l[(size_t) first].sung.first;
    n.sung.last = l[(size_t) last].sung.last;
    for (size_t v = 0; v < (size_t) numVoices; ++v) n.voice[v].time = { l[(size_t) first].voice[v].time.on, l[(size_t) last].voice[v].time.off };
    if (const float centre = track::centreOf (s.contour, n.sung.first, n.sung.last); centre > 0.0f) n.sung.centre = centre;
    n.picks = picksOf ({ l.begin() + first, l.begin() + last + 1 });
    l.erase (l.begin() + first, l.begin() + last + 1);
    l.insert (l.begin() + first, n);
    return true;
}

double TrackMode::moveTime (NoteList& l, const Score& s, const std::set<int>& chosen, int voice, track::Timeline::Edge edge, double seconds)
{
    const track::Timeline line (s.contour, sungNotes (l));
    // En todas las voces a la vez, manda la que menos sitio tenga.
    for (int pass = 0; pass < 2; ++pass)
        for (int v = 0; v < numVoices; ++v)
            if (voice < 0 || v == voice)
            {
                auto t = timesOf (l, v);
                seconds = line.move (t, chosen, edge, seconds);
                if (pass == 1) setTimes (l, v, t);
            }
    return seconds;
}

void TrackMode::resetTime (NoteList& l, const Score& s, const std::set<int>& chosen, int voice)
{
    const track::Timeline line (s.contour, sungNotes (l));
    for (int v = 0; v < numVoices; ++v)
        for (int k : chosen)
            if ((voice < 0 || v == voice) && juce::isPositiveAndBelow (k, (int) l.size()))
            {
                l[(size_t) k].voice[(size_t) v].time = {};
                if (line.linked (k - 1)) l[(size_t) k - 1].voice[(size_t) v].time.off = 0.0f;
                if (line.linked (k))     l[(size_t) k + 1].voice[(size_t) v].time.on = 0.0f;
            }
}

std::vector<double> TrackMode::timeMap (const NoteList& l, const Score& s, int voice)
{
    auto t = timesOf (l, voice);
    if (track::Timeline::still (t))
        return {};
    const track::Timeline line (s.contour, sungNotes (l));
    line.settle (t);
    return line.map (t);
}

void TrackMode::restore (const void* data, size_t size)
{
    const juce::ScopedLock sl (inputLock);
    const bool valid = size > sizeof blobTag + sizeof (BlobHeader) && std::memcmp (data, blobTag, sizeof blobTag) == 0;
    if (valid && blobToLoad == nullptr && savedAudio != nullptr && ! clearRequested)
    {
        // Deshacer en el host devuelve a menudo la misma voz: no se vuelve a calcular.
        const auto* audio = static_cast<const char*> (data) + sizeof blobTag + sizeof (double);
        const size_t bytes = size - sizeof blobTag - sizeof (double);
        if (bytes >= savedAudio->getSize() && std::memcmp (audio, savedAudio->getData(), savedAudio->getSize()) == 0)
        {
            std::memcpy (&startWanted, static_cast<const char*> (data) + sizeof blobTag, sizeof startWanted);
            storedNotes = notesIn (data, size);
            if (tune != nullptr) // si no, los recoge el análisis en marcha
            {
                auto l = readStored();
                if (l.empty()) l = tune->automatic;
                if (list == nullptr || l != *list) useStoredNotes();
                storedNotes.reset();
            }
            ++pending;
            notify();
            return;
        }
    }
    if (valid)
    {
        blobToLoad = std::make_shared<const juce::MemoryBlock> (data, size);
        clearRequested = false;
        ++pending;
    }
    else if (savedAudio != nullptr || blobToLoad != nullptr)
    {
        blobToLoad.reset();
        clearRequested = true;
        ++clears;
        ++pending;
    }
    notify();
}

TrackMode::Status TrackMode::status() const noexcept
{
    if (writing.load()) return Status::Capturing;
    if (armed.load())   return Status::Armed;
    return (Status) stage.load();
}

std::shared_ptr<const TrackMode::Overview> TrackMode::overview() const
{
    const juce::ScopedLock sl (inputLock);
    return view;
}

//==============================================================================
void TrackMode::run()
{
    Settings seen;
    while (! threadShouldExit())
    {
        cancel = false;
        if (threadShouldExit())
            break;
        const int asked = pending.load(), ticket = waiting.load();
        const bool worked = takeInput();
        if (asked > 0 && ! cancel.load())
            pending -= asked;

        const auto s = settings();
        const auto* now = current.load();
        const bool stale = s.enabled && hasSource.load()
                        && (now == nullptr || ! (now->settings == s) || notesDone.load() != notesAsked.load() || renderedRate != rate.load() || renderedStart != start);
        if (stale) stage = (int) Status::Rendering;
        // Mientras se mueve un control se espera a que pare; lo recién capturado se calcula ya.
        if (stale && (worked || seen == s))
            renderVoices (s);
        else if (hasSource.load() && ! stale)
            stage = (int) Status::Ready;
        if (! stale && pending.load() == 0) answered = ticket; // una vuelta entera, empezada después de preguntar, sin nada que hacer
        seen = s;

        // Lo que el audio ya no usa se libera aquí.
        const auto* cur = current.load();
        const auto* used = inUse.load();
        std::erase_if (kept, [&] (auto& r) { return r.get() != cur && r.get() != used; });
        if (pending.load() == 0)
            wait (s.enabled ? 40 : 100);
    }
}

/** Atiende lo pedido: quitar, abrir proyecto o archivo, captura terminada y cambio de sitio. */
bool TrackMode::takeInput()
{
    std::unique_ptr<Capture> taken;
    {
        const juce::SpinLock::ScopedLockType sl (captureLock);
        if (capture != nullptr && capture->done)
        {
            stage = (int) Status::Loading; // antes de soltarla: así nadie cree que ya está todo listo
            std::swap (taken, capture);
        }
    }
    std::shared_ptr<const juce::MemoryBlock> blob;
    int cleared;
    juce::File file;
    double wanted;
    bool remove;
    {
        const juce::ScopedLock sl (inputLock);
        cancel = false;
        if (threadShouldExit()) cancel = true;
        blob = blobToLoad;
        std::swap (file, fileToLoad);
        wanted = std::exchange (startWanted, -1.0);
        remove = clearRequested;
        cleared = clears;
    }

    if (remove)
    {
        source = {};
        hasSource = false;
        publish (nullptr);
        stage = (int) Status::Empty;
        const juce::ScopedLock sl (inputLock);
        savedAudio.reset();
        view.reset();
        tune.reset();
        list.reset();
        favourites = {};
        tones = {};
        past.clear();
        future.clear();
        if (clears == cleared) clearRequested = false; // si no, han vuelto a pedirlo entretanto
        changed = true;
    }
    if (blob != nullptr)
    {
        stage = (int) Status::Loading;
        BlobHeader h;
        std::memcpy (&h, static_cast<const char*> (blob->getData()) + sizeof blobTag, sizeof h);
        const size_t offset = sizeof blobTag + sizeof h;
        Source s;
        if (h.bytes > 0 && (juce::uint64) h.bytes <= blob->getSize() - offset && std::isfinite (h.scale) && std::isfinite (h.start))
        {
            juce::FlacAudioFormat flac;
            std::unique_ptr<juce::AudioFormatReader> r (flac.createReaderFor (
                new juce::MemoryInputStream (static_cast<const char*> (blob->getData()) + offset, (size_t) h.bytes, false), true));
            if (r != nullptr && r->numChannels == 1 && r->lengthInSamples > 0 && r->sampleRate >= 8000.0 && (double) r->lengthInSamples <= 1.01 * maxSeconds * r->sampleRate)
            {
                s.rate = r->sampleRate;
                juce::AudioBuffer<float> b (1, (int) r->lengthInSamples);
                r->read (&b, 0, b.getNumSamples(), 0, true, false);
                b.applyGain ((float) h.scale);
                s.x.assign (b.getReadPointer (0), b.getReadPointer (0) + b.getNumSamples());
            }
        }
        const bool ok = ! s.x.empty();
        {
            const juce::ScopedLock sl (inputLock);
            if (ok)
                savedAudio = std::make_shared<juce::MemoryBlock> (static_cast<const char*> (blob->getData()) + sizeof blobTag + sizeof (double),
                                                                  sizeof h - sizeof (double) + (size_t) h.bytes);
            if (ok)
            {
                tune.reset(); // desde aquí, guardar devuelve los retoques tal como llegaron
                list.reset();
                tones = {};
                storedNotes = notesIn (blob->getData(), blob->getSize());
            }
            if (blobToLoad == blob) blobToLoad.reset(); // si ha llegado otra mientras, queda para la vuelta siguiente
        }
        if (ok) useSource (std::move (s), h.start, false);
        else { trouble = (int) Problem::BadFile; stage = (int) (hasSource.load() ? Status::Ready : Status::Empty); }
        return true;
    }
    if (file != juce::File())
    {
        stage = (int) Status::Loading;
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> r (formats.createReaderFor (file));
        Source s;
        if (r == nullptr || r->lengthInSamples <= 0 || r->numChannels == 0 || r->sampleRate < 8000.0) trouble = (int) Problem::BadFile;
        else if ((double) r->lengthInSamples > maxSeconds * r->sampleRate) trouble = (int) Problem::TooLong;
        else
        {
            juce::AudioBuffer<float> b ((int) std::min (2u, r->numChannels), (int) r->lengthInSamples);
            r->read (&b, 0, b.getNumSamples(), 0, true, true);
            if (b.getNumChannels() == 2)
            {
                b.addFrom (0, 0, b, 1, 0, b.getNumSamples());
                b.applyGain (0, 0, b.getNumSamples(), 0.5f);
            }
            s.rate = r->sampleRate;
            s.x.assign (b.getReadPointer (0), b.getReadPointer (0) + b.getNumSamples());
            if (peakOf (s.x) < 0.001f) { trouble = (int) Problem::Silence; s.x.clear(); }
        }
        if (s.x.empty()) { stage = (int) (hasSource.load() ? Status::Ready : Status::Empty); return false; }
        useSource (std::move (s), std::max (0.0, wanted), true);
        return true;
    }
    if (taken != nullptr)
    {
        taken->data.resize ((size_t) taken->written);
        if (taken->written < (int) (0.2 * taken->rate) || peakOf (taken->data) < 0.001f)
        {
            trouble = (int) Problem::Silence;
            stage = (int) (hasSource.load() ? Status::Ready : Status::Empty);
            return false;
        }
        useSource ({ std::move (taken->data), taken->rate }, (double) taken->start / taken->rate, true);
        return true;
    }
    if (wanted >= 0.0 && hasSource.load())
    {
        start = wanted;
        const juce::ScopedLock sl (inputLock);
        savedStart = start;
        if (view != nullptr)
        {
            auto o = std::make_shared<Overview> (*view);
            o->start = start;
            view = o;
        }
        changed = true;
        return true;
    }
    return false;
}

void TrackMode::useSource (Source&& s, double at, bool isNew)
{
    source = std::move (s);
    source.x.shrink_to_fit(); // la captura reserva 10 minutos (115 MB): se queda solo lo cantado
    start = at;
    auto o = std::make_shared<Overview>();
    o->start = at;
    o->seconds = (double) source.x.size() / source.rate;
    o->peaks.assign (400, 0.0f);
    for (size_t i = 0; i < source.x.size(); ++i)
    {
        auto& p = o->peaks[i * o->peaks.size() / source.x.size()];
        p = std::max (p, std::abs (source.x[i]));
    }
    if (isNew)
    {
        // FLAC de 24 bits: sin pérdidas audibles y bastante menos espacio en el proyecto.
        const float peak = std::max (1.0f, peakOf (source.x) * 1.0001f);
        std::vector<float> scaled (source.x);
        juce::FloatVectorOperations::multiply (scaled.data(), 1.0f / peak, (int) scaled.size());
        juce::MemoryBlock audio;
        {
            juce::FlacAudioFormat flac;
            std::unique_ptr<juce::OutputStream> os = std::make_unique<juce::MemoryOutputStream> (audio, false);
            const auto options = juce::AudioFormatWriterOptions().withSampleRate (source.rate).withNumChannels (1).withBitsPerSample (24);
            if (auto w = flac.createWriterFor (os, options))
            {
                const float* ch[1] = { scaled.data() };
                w->writeFromFloatArrays (ch, 1, (int) scaled.size());
            }
        }
        // Desde aquí se trabaja con lo que se guarda: así un proyecto suena exactamente igual al volver a abrirlo.
        {
            juce::FlacAudioFormat flac;
            std::unique_ptr<juce::AudioFormatReader> back (flac.createReaderFor (new juce::MemoryInputStream (audio, false), true));
            if (back != nullptr && back->lengthInSamples == (juce::int64) source.x.size())
            {
                juce::AudioBuffer<float> b (1, (int) back->lengthInSamples);
                back->read (&b, 0, b.getNumSamples(), 0, true, false);
                b.applyGain ((float) (double) peak);
                source.x.assign (b.getReadPointer (0), b.getReadPointer (0) + b.getNumSamples());
            }
        }
        auto block = std::make_shared<juce::MemoryBlock>();
        const double scale = peak;
        const auto bytes = (juce::int64) audio.getSize();
        block->append (&scale, sizeof scale);
        block->append (&bytes, sizeof bytes);
        block->append (audio.getData(), audio.getSize());
        const juce::ScopedLock sl (inputLock);
        savedAudio = block;
        storedNotes.reset();
        tones = {};
        changed = true;
    }
    {
        const juce::ScopedLock sl (inputLock);
        savedStart = at;
        view = o;
        tune.reset();
        list.reset();
        past.clear();
        future.clear();
    }
    publish (nullptr);
    analyseSource();
    if (! cancel.load())
    {
        auto done = std::make_shared<Overview> (*o);
        const juce::ScopedLock sl (inputLock);
        done->notes = tune != nullptr ? (int) tune->automatic.size() : 0;
        view = done;
    }
}

void TrackMode::analyseSource()
{
    stage = (int) Status::Analysing;
    differs = false;
    auto s = std::make_shared<Score>();
    s->contour = track::analyse (source.x, source.rate, Register::Grave, 0.00316f, &cancel);
    if (const auto reg = track::registerFor (s->contour); reg != Register::Grave)
        s->contour = track::analyse (source.x, source.rate, reg, 0.00316f, &cancel);
    s->tuning = track::tuning (s->contour);
    for (const auto& n : track::segment (s->contour)) s->automatic.push_back ({ n, false, {} });
    {
        const juce::ScopedLock sl (inputLock);
        tune = s;
        useStoredNotes();
    }
    hasSource = true;
}

/** Curvas de una voz con los ajustes generales y los retoques de cada nota. */
track::VoicePlan TrackMode::planFor (const Settings& s, const NoteList& l, int voice) const
{
    const auto& contour = tune->contour;
    const int frames = (int) contour.pitch.size();
    std::vector<track::Note> sung;
    std::vector<track::Goal> goals;
    std::vector<VoiceEdit> edits; // de cada trozo
    const auto own = s.character[(size_t) voice];
    bool gains = false, timbres = own.formants != 0.0f;
    track::VoicePlan p;
    p.map = timeMap (l, *tune, voice);
    for (const auto& n : l)
    {
        const auto& e = n.voice[(size_t) voice];
        const auto parts = pieces (s, *tune, voice, n, p.map);
        const bool touched = n.corrected || (e.note >= 0 && e.note != noteFor (s, *tune, voice, n, p.map, true));
        for (size_t i = 0; i < parts.size(); ++i)
        {
            // Un trozo callado lleva la altura del vecino, para que el paso a él no se oiga.
            int note = parts[i].note;
            if (note < 0 && i > 0) note = parts[i - 1].note;
            if (note < 0 && i + 1 < parts.size()) note = parts[i + 1].note;
            auto part = n.sung;
            part.first = parts[i].first;
            part.last = parts[i].last;
            sung.push_back (part);
            goals.push_back ({ (float) (note >= 0 ? note : n.sung.midi), (1.0f - s.hardness) * e.vibrato, n.corrected ? 1.0f : 0.5f + 0.5f * s.hardness, touched || parts.size() > 1 });
            edits.push_back (e);
            edits.back().mute = e.mute || parts[i].note < 0;
            gains = gains || e.gain != 0.0f || edits.back().mute;
            timbres = timbres || e.timbre != 0.0f;
        }
    }
    p.shift = track::shiftCurve (contour, sung, goals);
    const auto border = track::borders (sung, frames);
    const int ramp = std::max (1, juce::roundToInt (0.01 / contour.hop));
    auto fill = [&] (std::vector<float>& out, auto&& value) {
        out.assign ((size_t) frames, 1.0f);
        for (size_t k = 0; k < edits.size(); ++k)
            std::fill (out.begin() + border[k], out.begin() + border[k + 1], value (edits[k]));
        track::detail::boxSmooth (out, ramp);
    };
    if (gains)   fill (p.gain, [] (const VoiceEdit& e) { return e.mute ? 0.0f : std::pow (10.0f, e.gain / 20.0f); });
    if (timbres) fill (p.timbre, [&] (const VoiceEdit& e) { return std::pow (2.0f, (e.timbre + own.formants) / 12.0f); });

    if (own.consonants != 1.0f || own.breaths != 1.0f)
    {
        p.air = track::breaths (contour);
        for (float& a : p.air) a = own.consonants + a * (own.breaths - own.consonants);
        track::detail::boxSmooth (p.air, ramp);
    }

    if (! p.map.empty())
    {
        // Todo pasa a tramas de salida, y el vibrato de las notas estiradas conserva su velocidad.
        for (auto* curve : { &p.shift, &p.gain, &p.timbre, &p.air })
            if (! curve->empty())
            {
                auto there = *curve;
                for (int i = 0; i < frames; ++i) there[(size_t) i] = track::detail::at (*curve, p.map[(size_t) i]);
                *curve = std::move (there);
            }
        const auto extra = track::steadyMotion (contour, sungNotes (l), p.map);
        for (int i = 0, k = 0; i < frames; ++i)
        {
            while (k + 1 < (int) goals.size() && p.map[(size_t) i] >= border[(size_t) k + 1]) ++k;
            p.shift[(size_t) i] += goals[(size_t) k].keep * extra[(size_t) i];
        }
    }
    if (own.vibrato > 0.0f)
        // Como en LIVE: entra tras un cuarto de segundo en cada nota y se va antes de que acabe.
        for (size_t k = 0; k < sung.size(); ++k)
        {
            const double from = p.map.empty() ? sung[k].first : track::detail::outOf (p.map, sung[k].first), to = p.map.empty() ? sung[k].last + 1 : track::detail::outOf (p.map, sung[k].last + 1);
            for (int i = std::max (0, (int) std::ceil (from)); i < std::min ((double) frames, to); ++i)
            {
                const double t = (i - from) * contour.hop, left = (to - i) * contour.hop;
                const double depth = std::clamp ((t - 0.25) / 0.3, 0.0, 1.0) * std::clamp (left / 0.08, 0.0, 1.0);
                p.shift[(size_t) i] += LiveEngine::vibratoDepth * own.vibrato * (float) (depth * std::sin (juce::MathConstants<double>::twoPi * LiveEngine::vibratoHz[voice] * t));
            }
        }
    return p;
}

void TrackMode::renderVoices (const Settings& wanted)
{
    auto s = wanted;
    stage = (int) Status::Rendering;
    std::shared_ptr<const NoteList> now;
    std::shared_ptr<const Score> sc;
    Tones saved;
    int asked;
    {
        const juce::ScopedLock sl (inputLock);
        now = list;
        sc = tune;
        saved = tones;
        asked = notesAsked.load();
    }
    if (now == nullptr || sc == nullptr)
        return;
    s.arranged = arrange (s, *sc, *now);
    if (cancel.load())
        return;
    {
        const juce::ScopedLock sl (inputLock);
        arranged = s.arranged;
    }
    const auto& contour = sc->contour;
    const double to = rate.load();
    const bool sameRate = std::abs (source.rate - to) < 0.5;
    const auto* old = current.load();
    const bool sameSource = old != nullptr && renderedRate == to;
    auto next = std::make_unique<Rendered>();
    next->settings = s;
    next->start = std::llround (start * to);
    next->reference = sameSource ? old->reference : std::make_shared<const std::vector<float>> (resampled (source.x, source.rate, to));

    auto sings = [&] (size_t v) {
        if (s.voices[v].mode != VoiceMode::Midi)
            return s.voices[v].mode != VoiceMode::Off;
        return (s.harmony != nullptr && ! s.harmony->melody[v].empty())
            || std::any_of (now->begin(), now->end(), [v] (const auto& n) { return n.voice[v].note >= 0; });
    };
    auto sample = [&] (double seconds) { return next->start + std::llround (seconds * to); };
    for (const auto& n : *now)
        next->spans[0].push_back ({ sample (n.sung.first * contour.hop), sample ((n.sung.last + 1) * contour.hop), n.sung.midi });
    for (size_t v = 0; v < (size_t) numVoices; ++v)
    {
        const auto map = timeMap (*now, *sc, (int) v);
        for (const auto& n : *now)
        {
            const auto parts = pieces (s, *sc, (int) v, n, map);
            for (size_t i = 0; i < parts.size(); ++i)
            {
                // Los extremos, de los retoques; los cortes de dentro, del mapa.
                const double from = i == 0 ? n.sung.first * contour.hop + n.voice[v].time.on : (map.empty() ? parts[i].first : track::detail::outOf (map, parts[i].first)) * contour.hop;
                const double until = i + 1 == parts.size() ? (n.sung.last + 1) * contour.hop + n.voice[v].time.off
                                                           : (map.empty() ? parts[i].last + 1 : track::detail::outOf (map, parts[i].last + 1)) * contour.hop;
                next->spans[v + 1].push_back ({ sample (from), sample (until), sings (v) && ! n.voice[v].mute ? parts[i].note : -1 });
            }
        }
    }

    std::atomic<int> left { 0 };
    std::vector<std::unique_ptr<Worker>> workers;
    for (size_t v = 0; v < (size_t) numVoices; ++v)
    {
        if (! sings (v))
            continue;
        // El método depende de la propuesta, no de los retoques: mover una nota no cambia el sonido de las demás.
        double mean = 0.0, length = 1e-9;
        for (const auto& n : sc->automatic)
            for (const auto& p : pieces (s, *sc, (int) v, n))
                if (p.note >= 0)
                {
                    const double frames = p.last - p.first + 1;
                    mean += (p.note - n.sung.midi) * frames;
                    length += frames;
                }
        auto made = std::make_shared<Made>();
        made->plan = planFor (s, *now, (int) v);
        made->method = mean / length <= -9.5 ? track::Method::Psola : track::Method::Hq; // D-080
        made->human = s.variation;

        // Solo se rehacen las frases que cambian, salvo que sean casi todas.
        const int frames = (int) contour.pitch.size();
        std::vector<std::pair<int, int>> parts { { 0, frames } };
        const Made* was = sameSource ? old->made[v].get() : nullptr;
        // Con un proyecto recién abierto, el tono con el que se guardó.
        const bool known = ! saved[v].taps.empty() && saved[v].plan == signature (*made);
        const bool again = known && (was == nullptr || was->tone != saved[v].taps);
        if (again)
        {
            made->tone = saved[v].taps;
            made->patched = true;
        }
        bool whole = again || was == nullptr || old->voice[v] == nullptr || was->method != made->method || was->human != made->human;
        if (! whole)
        {
            parts = track::changedPhrases (contour, was->plan, made->plan);
            int total = 0;
            for (const auto& p : parts) total += p.second - p.first;
            whole = total > frames * 6 / 10;
            if (total == 0)
            {
                next->voice[v] = old->voice[v];
                next->made[v] = old->made[v];
                continue;
            }
        }
        ++left;
        workers.push_back (std::make_unique<Worker> ([&, v, made, was, whole, parts] {
            static constexpr float timbres[numVoices] = { 1.04f, 0.96f, 0.95f, 1.03f };
            track::RenderOptions o;
            o.method = made->method;
            o.human = s.variation;
            o.timbre = 1.0f + s.variation * (timbres[v] - 1.0f);
            o.seed = 7u + (unsigned) v;
            o.cancel = &cancel;
            const size_t size = source.x.size();
            std::vector<float> y;
            if (whole && made->tone.empty() && s.character[v].formants != 0.0f)
            {
                // El tono se iguala con la voz antes de cambiarle el timbre: después, igualarlo desharía el cambio.
                auto plain = made->plan;
                plain.timbre.clear();
                track::renderRange (source.x, source.rate, contour, plain, o, made->tone, 0, size);
            }
            if (whole)
                y = track::renderRange (source.x, source.rate, contour, made->plan, o, made->tone, 0, size);
            else
            {
                y = sameRate ? *old->voice[v] : was->raw;
                made->tone = was->tone;
                made->patched = true;
                for (const auto& p : parts)
                {
                    auto sample = [&] (int f) { return f >= (int) contour.pitch.size() ? size : std::min (size, (size_t) std::llround (f * contour.hop * source.rate)); };
                    const size_t from = sample (p.first), until = sample (p.second);
                    if (until <= from || cancel.load())
                        continue;
                    const auto piece = track::renderRange (source.x, source.rate, contour, made->plan, o, made->tone, from, until);
                    std::copy (piece.begin(), piece.end(), y.begin() + (long) from);
                }
            }
            if (! cancel.load())
            {
                if (sameRate)
                    next->voice[v] = std::make_shared<const std::vector<float>> (std::move (y));
                else
                {
                    next->voice[v] = std::make_shared<const std::vector<float>> (resampled (y, source.rate, to));
                    made->raw = std::move (y);
                }
                next->made[v] = made;
            }
            --left;
        }));
    }
    // Si algo cambia a mitad, el cálculo ya no sirve: se abandona y se vuelve a empezar.
    while (left.load() > 0)
    {
        if (threadShouldExit() || pending.load() > 0 || notesAsked.load() != asked || ! (settings() == s) || rate.load() != to)
            cancel = true;
        sleep (left.load() > 0 ? 5 : 0);
    }
    workers.clear();
    if (cancel.load())
        return;
    {
        const juce::ScopedLock sl (inputLock);
        for (size_t v = 0; v < (size_t) numVoices; ++v)
            if (next->made[v] != nullptr && next->made[v]->patched && next->made[v]->tone.size() == (size_t) track::detail::toneTaps)
                tones[v] = { signature (*next->made[v]), next->made[v]->tone };
    }
    renderedRate = to;
    renderedStart = start;
    publish (std::move (next));
    notesDone = asked;
    stage = (int) Status::Ready;
}

void TrackMode::publish (std::unique_ptr<Rendered> r)
{
    auto* p = r.get();
    if (r != nullptr)
        kept.push_back (std::move (r));
    current = p;
}

const TrackMode::Rendered* TrackMode::acquire() noexcept
{
    // Puntero de riesgo: se anuncia antes de usarlo y se comprueba que sigue siendo el actual.
    for (;;)
    {
        auto* p = current.load();
        inUse = p;
        if (current.load() == p)
            return p;
    }
}

bool TrackMode::upToDate() const
{
    if (pending.load() > 0 || (hasSource.load() && notesDone.load() != notesAsked.load()))
        return false;
    {
        const juce::SpinLock::ScopedTryLockType sl (captureLock);
        if (! sl.isLocked() || (capture != nullptr && capture->done))
            return false;
    }
    const auto st = (Status) stage.load();
    if (st == Status::Empty)
        return true;
    return st == Status::Ready && current.load() != nullptr;
}

bool TrackMode::waitUntilReady (int milliseconds) const
{
    const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) milliseconds;
    // El hilo tiene que haber dado una vuelta entera desde ahora, por cargado que vaya el equipo, y después seguir al día un rato:
    // un cambio de ajustes tarda en notarse.
    const int ticket = ++waiting;
    notify();
    for (int good = 0; juce::Time::getMillisecondCounter() < end;)
    {
        good = answered.load() - ticket >= 0 && upToDate() ? good + 1 : 0;
        if (good >= 35)
            return true;
        juce::Thread::sleep (5);
    }
    return false;
}

//==============================================================================
bool TrackMode::process (const float* mono, float* const* out, int n, Position p, bool nonRealtime) noexcept
{
    // Al exportar no hay prisa: se espera una vez a que las voces estén calculadas, para no exportar silencio.
    if (! nonRealtime) waited = false;
    else if (! waited)
    {
        waitUntilReady (120000);
        waited = true;
    }

    bool jump = p.playing != wasPlaying;
    if (p.playing && expected >= 0 && std::abs (p.sample - expected) <= 64)
        p.sample = expected; // el host redondea la posición: se sigue la cuenta propia
    else if (p.playing)
        jump = true;
    wasPlaying = p.playing;
    expected = p.playing ? p.sample + n : -1;

    if (armed.load())
    {
        const juce::SpinLock::ScopedTryLockType sl (captureLock);
        if (sl.isLocked() && capture != nullptr && ! capture->done)
        {
            auto& c = *capture;
            if (c.written == 0 && p.playing)
            {
                c.start = p.sample;
                writing = true;
            }
            if (writing.load())
            {
                const int room = (int) c.data.size() - c.written;
                // Parada, bucle o memoria llena: la captura termina con lo que hay.
                if (! p.playing || p.sample != c.start + c.written || room <= 0)
                {
                    c.done = true;
                    armed = writing = false;
                }
                else
                {
                    const int m = std::min (n, room);
                    std::copy (mono, mono + m, c.data.begin() + c.written);
                    c.written += m;
                }
            }
        }
    }

    const auto* r = acquire();
    jump = jump || r != last;
    last = r;
    nowLead = -1;
    nowVoice.fill (-1);
    const bool sound = r != nullptr && p.playing && r->reference != nullptr;
    const long long from = sound ? p.sample - r->start : 0;
    for (int v = 0; v < numVoices; ++v)
    {
        const auto* y = sound ? r->voice[(size_t) v].get() : nullptr;
        for (int i = 0; i < n; ++i)
        {
            const long long k = from + i;
            out[v][i] = y != nullptr && k >= 0 && k < (long long) y->size() ? (*y)[(size_t) k] : 0.0f;
        }
    }
    if (! sound)
        return jump;

    for (size_t v = 0; v < r->spans.size(); ++v)
    {
        const auto& spans = r->spans[v];
        const auto it = std::upper_bound (spans.begin(), spans.end(), p.sample, [] (long long s, const Span& a) { return s < a.from; });
        if (it != spans.begin() && p.sample < std::prev (it)->to)
            (v == 0 ? nowLead : nowVoice[v - 1]) = std::prev (it)->note;
    }

    // ¿Sigue siendo la misma voz? Parecido entre lo que llega y lo capturado, cada medio segundo.
    if (jump) { xx = yy = xy = 0.0; counted = 0; }
    const auto& ref = *r->reference;
    for (int i = 0; i < n; ++i)
    {
        const long long k = from + i;
        const double a = mono[i], b = k >= 0 && k < (long long) ref.size() ? ref[(size_t) k] : 0.0f;
        xx += a * a;
        yy += b * b;
        xy += a * b;
    }
    if ((counted += n) >= (int) (0.5 * rate.load()))
    {
        const double loud = 1.0e-5 * counted; // −50 dBFS
        if (xx > loud)
        {
            const double like = xy / std::sqrt (xx * yy + 1.0e-20);
            wrong = like < 0.5 ? wrong + 1 : 0;
            if (wrong >= 2) differs = true;
            else if (like > 0.8) differs = false;
        }
        xx = yy = xy = 0.0;
        counted = 0;
    }
    return jump;
}
}
