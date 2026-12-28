#include "HarmonyBook.h"
#include "../core/harmony/KeyEstimator.h"

#include <juce_audio_basics/juce_audio_basics.h>

namespace vc
{
using namespace harmony;

const juce::Identifier HarmonyBook::treeType { "HARMONY" };

namespace
{
constexpr size_t maxNotes = 20000, maxSpans = 20000;
constexpr double forever = 1.0e6; // pulsos

juce::String pack (const std::vector<ChordSpan>& spans)
{
    juce::StringArray out;
    for (const auto& s : spans)
    {
        const auto& c = s.chord;
        out.add (juce::String (s.from, 4) + " " + juce::String (s.to, 4) + " " + juce::String (c.root) + " " + juce::String (c.bass) + " " + juce::String (c.third) + " "
                 + juce::String (c.fifth) + " " + juce::String (c.seventh) + " " + juce::String (c.sus) + " " + juce::String ((int) c.tensions));
    }
    return out.joinIntoString (";");
}

/** Los números de cada entrada; las que no tienen los que tocan se descartan. */
std::vector<std::vector<double>> numbers (const juce::String& s, int each, size_t most)
{
    std::vector<std::vector<double>> out;
    for (const auto& item : juce::StringArray::fromTokens (s, ";", ""))
    {
        const auto words = juce::StringArray::fromTokens (item, " ", "");
        std::vector<double> v;
        for (const auto& w : words) v.push_back (w.getDoubleValue());
        if ((int) v.size() == each && out.size() < most && std::all_of (v.begin(), v.end(), [] (double x) { return std::isfinite (x) && std::abs (x) < 1.0e8; }))
            out.push_back (std::move (v));
    }
    return out;
}

std::vector<ChordSpan> unpack (const juce::String& s)
{
    std::vector<ChordSpan> out;
    for (const auto& v : numbers (s, 9, maxSpans))
    {
        Chord c;
        const auto within = [] (double x, int lo) { return juce::jlimit (lo, 11, (int) x); };
        c.root = within (v[2], 0);
        c.bass = within (v[3], -1);
        c.third = within (v[4], -1);
        c.fifth = within (v[5], -1);
        c.seventh = within (v[6], -1);
        c.sus = within (v[7], -1);
        c.tensions = (PcMask) ((int) v[8] & 0xfff);
        overwrite (out, v[0], v[1], c);
    }
    return out;
}
}

//==============================================================================
void HarmonyBook::push (const Event& e) noexcept
{
    // Llena, se pierde el aviso: solo pasa si nadie atiende al plugin durante mucho rato.
    int a, na, b, nb;
    fifo.prepareToWrite (1, a, na, b, nb);
    if (na + nb < 1)
        return;
    events[(size_t) (na > 0 ? a : b)] = e;
    fifo.finishedWrite (1);
}

void HarmonyBook::note (int number, int channel, bool on, double beat) noexcept
{
    Event e;
    e.kind = on ? Event::Kind::On : Event::Kind::Off;
    e.note = number;
    e.channel = channel;
    e.from = beat;
    push (e);
}

void HarmonyBook::played (double fromBeat, double toBeat, double fromSeconds, double toSeconds, const Chord* l, const Chord* h) noexcept
{
    Event e;
    e.from = fromBeat;
    e.to = toBeat;
    e.fromSeconds = fromSeconds;
    e.toSeconds = toSeconds;
    e.hasLive = l != nullptr;
    e.hasHeard = h != nullptr;
    if (l != nullptr) e.live = *l;
    if (h != nullptr) e.heard = *h;
    push (e);
}

Chord HarmonyBook::written (double beat, const Chord& before) const noexcept
{
    const juce::SpinLock::ScopedTryLockType sl (snapshotLock);
    if (! sl.isLocked())
        return before;
    if (snapshot == nullptr)
        return {};
    const auto* c = snapshot->progression.at (beat, snapshot->start, snapshot->loop);
    return c != nullptr ? *c : Chord {};
}

int HarmonyBook::advance (int from, int by) const noexcept
{
    const juce::SpinLock::ScopedTryLockType sl (snapshotLock);
    if (! sl.isLocked())
        return busy;
    const int n = snapshot != nullptr ? (int) snapshot->steps.size() : 0;
    if (n == 0)
        return -1;
    for (; by > 0; --by) from = from + 1 < n ? from + 1 : snapshot->loop ? 0 : n - 1;
    return std::min (n - 1, std::max (-1, from + by));
}

Chord HarmonyBook::step (int index, const Chord& before) const noexcept
{
    const juce::SpinLock::ScopedTryLockType sl (snapshotLock);
    if (! sl.isLocked())
        return before;
    return snapshot != nullptr && juce::isPositiveAndBelow (index, (int) snapshot->steps.size()) ? snapshot->steps[(size_t) index] : Chord {};
}

//==============================================================================
void HarmonyBook::endPass()
{
    for (auto& n : notes)
        if (n.open)
        {
            n.open = false;
            n.length = std::max (0.01, passTo - n.beat);
        }
    if (passTo > passFrom) dirty = true;
    passTo = -1.0;
    passHasNotes = false;
}

void HarmonyBook::take (const Event& given)
{
    auto e = given;
    if (e.kind == Event::Kind::Off)
    {
        for (auto& n : notes)
            if (n.open && n.note == e.note && n.channel == e.channel)
            {
                n.open = false;
                n.length = std::max (0.01, e.from - n.beat);
                break;
            }
        return;
    }
    // Las notas llegan antes que el tramo que las contiene: también pueden abrir una pasada.
    if (passTo < 0.0 || std::abs (e.from - passTo) > (e.kind == Event::Kind::On ? 1.0 : 0.02))
    {
        endPass();
        ++pass;
        passFrom = passTo = e.from;
    }
    if (e.kind == Event::Kind::Played && ! (e.to > e.from)) // solo avisa de que empieza una pasada
        return;
    if (e.kind == Event::Kind::On)
    {
        passHasNotes = true;
        if (notes.size() < maxNotes)
        {
            Taken n;
            n.beat = e.from;
            n.note = e.note;
            n.channel = e.channel;
            n.pass = pass;
            n.open = true;
            notes.push_back (n);
            altered = true;
        }
        return;
    }
    if (std::abs (e.from - passTo) < 0.02) e.from = passTo; // el host redondea: sin huecos entre tramos
    if (! (e.to > e.from))
        return;
    // Lo que suena sustituye a lo que había en ese tramo; una fuente que no llega no borra nada.
    if (passHasNotes)
        std::erase_if (notes, [&] (const Taken& n) { return n.pass != pass && n.beat >= passFrom - 1.0e-3 && n.beat < e.to - 1.0e-3; });
    const auto put = [this] (Spans& spans, double from, double to, const Chord& c) {
        const auto* there = spanAt (spans, 0.5 * (from + to));
        if (there != nullptr && there->chord == c && there->from <= from && there->to >= to)
            return;
        if (there == nullptr && ! c.valid())
            return;
        if (spans.size() < maxSpans) overwrite (spans, from, to, c);
        altered = true;
    };
    if (e.hasLive) put (live, e.from, e.to, e.live);
    if (e.hasHeard)
    {
        const double late = 0.1 * (e.to - e.from) / std::max (1.0e-6, e.toSeconds - e.fromSeconds); // lo que tarda en reconocerse
        put (heard, e.from - late, e.to - late, e.heard);
    }
    tempo.learn (e.fromSeconds, e.from, e.toSeconds, e.to);
    passTo = e.to;
}

bool HarmonyBook::update (const Context& c)
{
    const juce::ScopedLock sl (lock);
    int a, na, b, nb;
    const int ready = fifo.getNumReady();
    fifo.prepareToRead (ready, a, na, b, nb);
    for (int i = 0; i < na; ++i) take (events[(size_t) (a + i)]);
    for (int i = 0; i < nb; ++i) take (events[(size_t) (b + i)]);
    fifo.finishedRead (na + nb);
    // Lo recibido se usa al parar o al volver atrás, no a cada instante: calcular las voces lleva unos segundos.
    if (! c.playing && ready == 0 && passTo >= 0.0)
        endPass();

    if (c.barBeats > 0.0 && c.barBeats != barBeats)
    {
        barBeats = c.barBeats;
        parsed = parseProgression (typed.toStdString(), barBeats);
        publish();
        dirty = true;
    }
    auto same = c;
    same.until = std::max (c.until, c.known ? 0.0 : needed); // proyecto recién abierto: su voz aún no se ha leído
    same.playing = context.playing;
    same.seconds = context.seconds;
    same.beat = context.beat;
    same.barBeats = context.barBeats;
    if (! (same == context) || (! c.playing && (c.seconds != context.seconds || c.beat != context.beat)))
        dirty = true;
    context = c;
    needed = context.until = same.until;
    if (dirty)
    {
        dirty = false;
        // Recién abierto y parado, Live da el pulso del cursor con el segundo 0 (KI-025). Hasta que suene, vale más suponer que la canción empieza en 0.
        const bool loose = ! c.playing && c.seconds == 0.0;
        tempo.setAnchor (c.seconds, loose ? 0.0 : c.beat, c.beatsPerSecond);
        rebuild();
    }
    return passTo < 0.0 && std::exchange (altered, false);
}

std::vector<PlayedNote> HarmonyBook::plain() const { return { notes.begin(), notes.end() }; }

/** La progresión, repetida si hace falta, entre dos pulsos. */
HarmonyBook::Spans HarmonyBook::writtenSpans (double from, double to) const
{
    Spans out;
    if (! parsed.valid())
        return out;
    const double begin = (firstBar - 1) * barBeats;
    for (double at = begin + (looping ? parsed.length * std::max (0.0, std::floor ((from - begin) / parsed.length)) : 0.0); at < to; at += parsed.length)
    {
        for (const auto& s : parsed.chords)
            if (at + s.to > from && at + s.from < to) out.push_back ({ at + s.from, at + s.to, s.chord });
        if (! looping) break;
    }
    return out;
}

HarmonyBook::Spans HarmonyBook::resolved (double from, double to, ChordSource source) const
{
    const auto w = writtenSpans (from, to);
    switch (source)
    {
        case ChordSource::Off:     return {};
        case ChordSource::Best:
        {
            const auto h = byBeats (heard);
            return firstOf ({ &midi, &w, &live, &h });
        }
        case ChordSource::Written: return w;
        case ChordSource::Midi:    return midi;
        case ChordSource::Live:    return live;
        case ChordSource::Heard:   return byBeats (heard);
    }
    return {};
}

void HarmonyBook::rebuild()
{
    // Las notas que cantan directamente una voz no cuentan como acordes cuando cada una tiene su canal.
    auto played = plain();
    auto forChords = played;
    if (context.byChannel)
        std::erase_if (forChords, [this] (const PlayedNote& n) { return n.channel <= numVoices && context.midiVoice[(size_t) (n.channel - 1)]; });
    midi = chordsOf (forChords, 1.0 / std::max (0.1, tempo.beatsPerSecond()), context.latch, forever);

    const bool singing = std::any_of (context.midiVoice.begin(), context.midiVoice.end(), [] (bool b) { return b; });
    if (context.source == ChordSource::Off && ! singing)
    {
        current.reset();
        return;
    }
    auto next = std::make_shared<SongHarmony>();
    const double end = tempo.beatAt (context.until);
    auto inSeconds = [&] (auto spans) {
        std::erase_if (spans, [&] (const auto& s) { return s.to <= 0.0 || s.from >= end; });
        for (auto& s : spans)
        {
            s.from = tempo.secondsAt (s.from);
            s.to = tempo.secondsAt (std::min (s.to, end));
        }
        return spans;
    };
    if (context.until > 0.0)
    {
        next->chords = inSeconds (resolved (0.0, end, context.source));
        for (int v = 0, rank = 0; v < numVoices; ++v)
            if (context.midiVoice[(size_t) v])
                next->melody[(size_t) v] = inSeconds (melodyOf (played, context.byChannel ? v + 1 : 0, rank++));
    }
    if (current == nullptr || ! current->sameAs (*next))
        current = std::move (next);
}

//==============================================================================
void HarmonyBook::publish()
{
    std::unique_ptr<Snapshot> next;
    if (parsed.valid())
    {
        next = std::make_unique<Snapshot> (Snapshot { parsed, (firstBar - 1) * barBeats, looping, {} });
        for (const auto& s : parsed.chords)
            if (s.chord.valid() && (next->steps.empty() || ! (next->steps.back() == s.chord))) next->steps.push_back (s.chord);
        if (looping && next->steps.size() > 1 && next->steps.front() == next->steps.back()) next->steps.pop_back();
    }
    const juce::SpinLock::ScopedLockType sl (snapshotLock);
    std::swap (snapshot, next);
}

void HarmonyBook::setText (const juce::String& t)
{
    const juce::ScopedLock sl (lock);
    if (t == typed)
        return;
    typed = t;
    parsed = parseProgression (t.toStdString(), barBeats);
    publish();
    dirty = altered = true;
}

void HarmonyBook::setStart (int bar)
{
    const juce::ScopedLock sl (lock);
    bar = juce::jlimit (1, 999, bar);
    if (bar == firstBar)
        return;
    firstBar = bar;
    publish();
    dirty = altered = true;
}

void HarmonyBook::setLoop (bool on)
{
    const juce::ScopedLock sl (lock);
    if (on == looping)
        return;
    looping = on;
    publish();
    dirty = altered = true;
}

juce::String HarmonyBook::text() const { const juce::ScopedLock sl (lock); return typed; }
int HarmonyBook::start() const { const juce::ScopedLock sl (lock); return firstBar; }
bool HarmonyBook::loop() const { const juce::ScopedLock sl (lock); return looping; }
std::vector<Chord> HarmonyBook::steps() const
{
    const juce::ScopedLock sl (lock); // `snapshot` solo se cambia con este cierre: leerlo aquí no estorba al audio
    return snapshot != nullptr ? snapshot->steps : std::vector<Chord> {};
}
Progression HarmonyBook::progression() const { const juce::ScopedLock sl (lock); return parsed; }

bool HarmonyBook::importMidi (const juce::File& f, double atBeat)
{
    juce::FileInputStream in (f);
    juce::MidiFile file;
    if (! in.openedOk() || ! file.readFrom (in) || file.getTimeFormat() <= 0) // sin pulsos (SMPTE) no se puede colocar
        return false;
    std::vector<Taken> found;
    const double tick = 1.0 / file.getTimeFormat();
    double last = 0.0;
    for (int t = 0; t < file.getNumTracks(); ++t)
    {
        juce::MidiMessageSequence s (*file.getTrack (t));
        s.updateMatchedPairs();
        for (const auto* e : s)
            if (e->message.isNoteOn() && e->noteOffObject != nullptr && e->message.getChannel() != 10 && found.size() < maxNotes) // el 10 es la batería
            {
                Taken n;
                n.beat = atBeat + e->message.getTimeStamp() * tick;
                n.length = std::max (0.01, (e->noteOffObject->message.getTimeStamp() - e->message.getTimeStamp()) * tick);
                n.note = e->message.getNoteNumber();
                n.channel = e->message.getChannel();
                last = std::max (last, n.beat + n.length);
                found.push_back (n);
            }
    }
    if (found.empty())
        return false;
    const juce::ScopedLock sl (lock);
    std::erase_if (notes, [&] (const Taken& n) { return n.beat >= atBeat - 1.0e-3 && n.beat < last; });
    notes.insert (notes.end(), found.begin(), found.end());
    dirty = altered = true;
    return true;
}

void HarmonyBook::forget()
{
    const juce::ScopedLock sl (lock);
    notes.clear();
    live.clear();
    heard.clear();
    midi.clear();
    dirty = altered = true;
}

double HarmonyBook::receivedEnd() const
{
    double end = 0.0;
    for (const auto& n : notes) end = std::max (end, n.beat + n.length);
    for (const auto* s : { &live, &heard })
        if (! s->empty()) end = std::max (end, s->back().to);
    return end;
}

bool HarmonyBook::writeReceived()
{
    const juce::ScopedLock sl (lock);
    const auto beats = byBeats (heard);
    const auto source = context.source == ChordSource::Best || context.source == ChordSource::Written || context.source == ChordSource::Off
                          ? firstOf ({ &midi, &live, &beats }) : resolved (0.0, forever, context.source);
    // Lo último puede quedar sonando «para siempre»: acaba con lo recibido.
    const double end = receivedEnd();
    if (source.empty() || end <= 0.0)
        return false;
    const int first = std::max (0, (int) std::floor (source.front().from / barBeats + 0.1));
    const int bars = juce::jlimit (1, 400, (int) std::ceil ((end - first * barBeats) / barBeats - 0.1));
    const auto t = juce::String (writeProgression (source, barBeats, first, bars));
    setText (t);
    setStart (first + 1);
    setLoop (false);
    return true;
}

HarmonyBook::View HarmonyBook::view (double from, double to) const
{
    const juce::ScopedLock sl (lock);
    const auto cut = [&] (Spans s) {
        std::erase_if (s, [&] (const ChordSpan& c) { return c.to <= from || c.from >= to; });
        return s;
    };
    return { cut (writtenSpans (from, to)), cut (midi), cut (live), cut (heard), cut (resolved (from, to, context.source)), barBeats, notes.size() };
}

Scale HarmonyBook::guessKey (const std::vector<std::pair<int, double>>& sung) const
{
    const juce::ScopedLock sl (lock);
    KeyEstimator k;
    k.prepare (KeyProfile::Temperley, 1.0e6f, 0.0f); // toda la canción pesa igual
    double amount = 0.0, chordSeconds = 0.0;
    for (const auto& [note, seconds] : sung)
    {
        k.addNote (note, (float) seconds);
        amount += seconds;
    }
    const double end = std::max ({ parsed.valid() ? (firstBar - 1) * barBeats + parsed.length : 0.0, receivedEnd(), context.until > 0.0 ? tempo.beatAt (context.until) : 0.0 });
    auto chords = resolved (0.0, end, context.source == ChordSource::Off ? ChordSource::Best : context.source);
    for (const auto& s : chords)
    {
        std::array<float, 12> w {};
        for (int pc = 0; pc < 12; ++pc)
            if (has (s.chord.tones(), pc)) w[(size_t) pc] = pc == s.chord.root ? 1.5f : 1.0f;
        const double seconds = (std::min (s.to, end) - s.from) / std::max (0.1, tempo.beatsPerSecond());
        if (seconds <= 0.0) continue;
        k.add (w, (float) seconds);
        amount += seconds;
        chordSeconds += seconds;
    }
    if (amount < 1.0)
        return {};
    // Tonalidades vecinas comparten casi todas las notas: desempata la tónica, que suele durar más y abrir o cerrar la canción.
    Scale best;
    float most = -10.0f;
    for (int t = 0; t < 12; ++t)
        for (const bool minor : { false, true })
        {
            const auto isTonic = [&] (const Chord& c) { return c.root == t && c.third == (minor ? 3 : 4); };
            float s = k.score (t, minor);
            if (! chords.empty())
            {
                s += (isTonic (chords.front().chord) ? 0.05f : 0.0f) + (isTonic (chords.back().chord) ? 0.1f : 0.0f);
                for (const auto& c : chords)
                    if (isTonic (c.chord)) s += 0.2f * (float) ((std::min (c.to, end) - c.from) / std::max (0.1, tempo.beatsPerSecond()) / std::max (0.1, chordSeconds));
            }
            if (s > most)
            {
                most = s;
                best = minor ? Scale::naturalMinor (t) : Scale::major (t);
            }
        }
    return best;
}

std::shared_ptr<const SongHarmony> HarmonyBook::song() const
{
    const juce::ScopedLock sl (lock);
    return current;
}

//==============================================================================
juce::ValueTree HarmonyBook::save() const
{
    const juce::ScopedLock sl (lock);
    juce::ValueTree t (treeType);
    t.setProperty ("text", typed, nullptr);
    t.setProperty ("firstBar", firstBar, nullptr);
    t.setProperty ("loop", looping, nullptr);
    t.setProperty ("barBeats", barBeats, nullptr);
    t.setProperty ("needed", needed, nullptr);
    juce::StringArray n, m;
    for (const auto& x : notes)
        n.add (juce::String (x.beat, 4) + " " + juce::String (x.open ? std::max (0.01, passTo - x.beat) : x.length, 4) + " " + juce::String (x.note) + " " + juce::String (x.channel));
    for (const auto& [k, beat] : tempo.essential()) m.add (juce::String (k) + " " + juce::String (beat, 5));
    t.setProperty ("midi", n.joinIntoString (";"), nullptr);
    t.setProperty ("tempo", m.joinIntoString (";"), nullptr);
    t.setProperty ("live", pack (live), nullptr);
    t.setProperty ("heard", pack (heard), nullptr);
    return t;
}

void HarmonyBook::restore (const juce::ValueTree& t)
{
    const juce::ScopedLock sl (lock);
    fifo.finishedRead (fifo.getNumReady()); // lo que quedara de otro proyecto
    typed = t.getProperty ("text", "").toString();
    firstBar = juce::jlimit (1, 999, (int) t.getProperty ("firstBar", 1));
    looping = t.getProperty ("loop", true);
    barBeats = juce::jlimit (0.5, 32.0, (double) t.getProperty ("barBeats", 4.0));
    parsed = parseProgression (typed.toStdString(), barBeats);
    notes.clear();
    for (const auto& v : numbers (t.getProperty ("midi", "").toString(), 4, maxNotes))
    {
        Taken n;
        n.beat = v[0];
        n.length = std::max (0.01, v[1]);
        n.note = juce::jlimit (0, 127, (int) v[2]);
        n.channel = juce::jlimit (1, 16, (int) v[3]);
        notes.push_back (n);
    }
    std::vector<std::pair<long, double>> points;
    for (const auto& v : numbers (t.getProperty ("tempo", "").toString(), 2, 100000))
        if (points.empty() || ((long) v[0] > points.back().first && v[1] > points.back().second)) points.push_back ({ (long) v[0], v[1] });
    tempo.restore (points);
    live = unpack (t.getProperty ("live", "").toString());
    heard = unpack (t.getProperty ("heard", "").toString());
    needed = juce::jlimit (0.0, 1.0e5, (double) t.getProperty ("needed", 0.0));
    passTo = -1.0;
    passHasNotes = false;
    altered = false;
    publish();
    dirty = true;
}
}
