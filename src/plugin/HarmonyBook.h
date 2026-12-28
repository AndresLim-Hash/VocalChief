// Fuentes de armonía (Etapa 6): lo que se escribe, lo que llega por MIDI, lo que manda MASTER LINK y lo que se oye por la
// entrada lateral. El hilo de audio solo deja avisos en una cola fija y consulta la progresión sin esperar nunca.
#pragma once

#include "../core/harmony/SongHarmony.h"

#include <juce_data_structures/juce_data_structures.h>
#include <array>
#include <atomic>
#include <memory>

namespace vc
{
/** Valores del parámetro «chords». */
enum class ChordSource { Off, Best, Written, Midi, Live, Heard };

class HarmonyBook
{
public:
    static constexpr int numVoices = 4;
    using Spans = std::vector<harmony::ChordSpan>;

    //== Hilo de audio
    /** Una nota, con la fuente encendida y la canción en marcha. */
    void note (int number, int channel, bool on, double beat) noexcept;
    /** Un tramo reproducido. `live` y `heard`: el acorde que sonaba, o nullptr si esa fuente no está. */
    void played (double fromBeat, double toBeat, double fromSeconds, double toSeconds, const harmony::Chord* live, const harmony::Chord* heard) noexcept;
    /** Acorde escrito en ese pulso. Si la progresión se está cambiando, devuelve `before`. */
    harmony::Chord written (double beat, const harmony::Chord& before) const noexcept;

    /** A mano, con la canción parada (RF-PRG-05): mueve el puesto en la progresión escrita. -1: ninguno; `busy` si no se puede
        ahora. Avanzar tras el último vuelve al primero si se repite, y si no se queda. */
    int advance (int from, int by) const noexcept;
    harmony::Chord step (int index, const harmony::Chord& before) const noexcept;
    static constexpr int busy = -2;

    //== Fuera del audio
    struct Context
    {
        ChordSource source = ChordSource::Off;
        bool latch = true, byChannel = false, playing = false;
        std::array<bool, (size_t) numVoices> midiVoice {};
        double barBeats = 0.0;                              // 0: el host no lo dice
        double seconds = 0.0, beat = 0.0, beatsPerSecond = 0.0; // dónde está la canción; 0: sin transporte
        double until = 0.0;                                 // segundos hasta donde hace falta la armonía
        bool known = true;                                  // `until` es firme; si no, vale también lo guardado
        bool operator== (const Context&) const = default;
    };
    /** Recoge lo que ha dejado el audio y rehace la armonía si algo ha cambiado. Devuelve true si hay algo nuevo que guardar. */
    bool update (const Context&);

    void setText (const juce::String&);
    void setStart (int bar);                                // 1 = el primer compás
    void setLoop (bool);
    juce::String text() const;
    int start() const;
    bool loop() const;
    harmony::Progression progression() const;
    std::vector<harmony::Chord> steps() const;              // los acordes por los que se pasa a mano: sin repetir el que ya suena
    /** Notas de un archivo MIDI, a partir de un pulso: sustituyen a las recibidas en ese tramo. */
    bool importMidi (const juce::File&, double atBeat);
    void forget();                                          // borra lo recibido (no lo escrito)
    /** Escribe como progresión los acordes recibidos de la fuente en uso, para corregirlos a mano. */
    bool writeReceived();

    struct View { Spans written, midi, live, heard, used; double barBeats = 4.0; size_t notes = 0; };
    View view (double fromBeat, double toBeat) const;
    /** Tonalidad que mejor encaja con los acordes y con unas notas (número MIDI, segundos). Sin datos, no válida. */
    harmony::Scale guessKey (const std::vector<std::pair<int, double>>& sung) const;

    /** Para el modo Pista; nullptr si no hay ninguna fuente en uso. */
    std::shared_ptr<const harmony::SongHarmony> song() const;

    juce::ValueTree save() const;
    void restore (const juce::ValueTree&);
    static const juce::Identifier treeType;

private:
    struct Event
    {
        enum class Kind { On, Off, Played } kind = Kind::Played;
        int note = 0, channel = 1;
        double from = 0.0, to = 0.0, fromSeconds = 0.0, toSeconds = 0.0;
        harmony::Chord live, heard;
        bool hasLive = false, hasHeard = false;
    };
    struct Snapshot { harmony::Progression progression; double start = 0.0; bool loop = true; std::vector<harmony::Chord> steps; };
    struct Taken : harmony::PlayedNote { int pass = 0; bool open = false; };

    void push (const Event&) noexcept;
    void take (const Event&);
    void endPass();
    void publish();
    void rebuild();
    Spans resolved (double fromBeat, double toBeat, ChordSource) const;
    std::vector<harmony::PlayedNote> plain() const;
    double receivedEnd() const;                             // pulso en que acaba lo recibido
    Spans writtenSpans (double fromBeat, double toBeat) const;

    static constexpr int capacity = 4096;
    juce::AbstractFifo fifo { capacity };
    std::vector<Event> events { (size_t) capacity };

    mutable juce::SpinLock snapshotLock;                    // el audio solo lo intenta
    std::unique_ptr<Snapshot> snapshot;

    mutable juce::CriticalSection lock;                     // nunca desde el audio
    juce::String typed;
    int firstBar = 1;
    bool looping = true;
    double barBeats = 4.0;
    harmony::Progression parsed;
    std::vector<Taken> notes;
    Spans live, heard, midi;                                // `midi`: calculados de `notes`
    harmony::TempoMap tempo;
    double needed = 0.0;                                    // último Context::until conocido
    int pass = 0;
    double passFrom = 0.0, passTo = -1.0;
    bool passHasNotes = false, dirty = true, altered = false;
    Context context;
    std::shared_ptr<const harmony::SongHarmony> current;
};
}
