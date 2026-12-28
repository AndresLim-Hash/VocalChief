// Modo Pista (D-079): guarda una voz grabada, la analiza y genera sus armonías en un hilo propio. El hilo de audio solo
// captura en memoria ya reservada y reproduce lo calculado en la posición de la canción: sin latencia y sin reservas.
#pragma once

#include "../core/engine/LiveEngine.h"
#include "../core/harmony/Arranger.h"
#include "../core/harmony/SongHarmony.h"
#include "../core/track/TrackRetuner.h"

#include <juce_audio_formats/juce_audio_formats.h>
#include <array>
#include <atomic>
#include <functional>
#include <memory>
#include <set>
#include <vector>

namespace vc
{
/** Cambio de frecuencia de muestreo con sinc y ventana de Hann, sin retraso. */
std::vector<float> resampled (const std::vector<float>&, double from, double to);

class TrackMode : private juce::Thread
{
public:
    static constexpr int numVoices = LiveEngine::numVoices;
    static constexpr double maxSeconds = 600.0;

    /** Una alternativa elegida: se guardan sus notas, así no cambia aunque cambie lo de alrededor (D-056). */
    struct Pick
    {
        int first = 0, last = 0, lead = 0;  // tramas de la voz cantada y nota cantada
        harmony::Chord chord;
        int alt = 0, count = 0;
        harmony::Voicing v;
        bool operator== (const Pick&) const = default;
    };
    /** Reparto calculado para una lista de notas: lo que canta cada voz en cada trozo de nota. */
    struct Arranged
    {
        struct Note { int first, last, midi; std::vector<Pick> picks; bool operator== (const Note&) const = default; };
        struct Event { int first, last; harmony::Voicing v; }; // tramas de la voz cantada, ambas incluidas
        /** Notas seguidas con el mismo acorde: lo que se elige de una vez. */
        struct Group { int begin, end; harmony::Chord chord; int alt = -1; }; // `alt`: la letra fijada; -1 = libre
        int style = -1, count = 0;
        harmony::Height height = harmony::Height::Style;
        harmony::Scale scale;
        std::shared_ptr<const harmony::SongHarmony> harmony;
        double start = 0.0;
        std::vector<Note> notes;   // de qué salió: si nada de esto cambia, vale el mismo
        std::vector<Event> events; // en orden
        std::vector<Group> groups; // ídem, sobre `events`
        int waiting = 0;           // elecciones guardadas que ya no encajan con los acordes o las voces
        harmony::ArrangerConfig config;
        std::vector<harmony::LeadEvent> leads; // uno por evento
        std::vector<harmony::ChordEvent> chords;
    };

    struct Settings
    {
        bool enabled = false;
        harmony::Scale scale = harmony::Scale::major (0);
        float hardness = 0.0f, variation = 0.0f; // 0-1
        std::array<VoiceSetup, (size_t) numVoices> voices {};
        struct Character { float formants = 0.0f, vibrato = 0.0f, consonants = 1.0f, breaths = 1.0f; bool operator== (const Character&) const = default; };
        std::array<Character, (size_t) numVoices> character {}; // formantes en semitonos; lo demás, 0-1
        std::shared_ptr<const harmony::SongHarmony> harmony; // acordes y melodías, en segundos de la canción; nullptr: solo la escala
        double start = 0.0;                                  // dónde empieza la voz en la canción (lo pone TrackMode)
        int style = -1;                                      // reparto de las voces en Diatónico; -1: cada una, su intervalo
        harmony::Height height = harmony::Height::Style;
        std::shared_ptr<const Arranged> arranged;            // lo pone TrackMode; no cuenta al comparar: sale de lo demás
        bool operator== (const Settings&) const;
    };
    enum class Status { Empty, Armed, Capturing, Loading, Analysing, Rendering, Ready };
    enum class Problem { None, Silence, BadFile, TooLong };

    /** `reader` se llama desde cualquier hilo menos el de audio. */
    explicit TrackMode (std::function<Settings()> reader);
    ~TrackMode() override;

    //== Hilo de mensajes
    void prepare (double sampleRate);
    void arm();                          // empieza a capturar en cuanto suene la canción
    void stopCapture();                  // termina la captura (o la anula si no ha empezado)
    void loadFile (const juce::File&, double startSeconds);
    void setStart (double seconds);
    void clear();                        // quita la voz; se puede recuperar mientras el plugin siga abierto
    void recover();                      // devuelve la última voz quitada
    bool canRecover() const noexcept { return removed.getSize() > 0; }
    void save (juce::MemoryBlock& dest) const;                 // añade la voz al final; nada si no hay
    void restore (const void* data, size_t size);              // vacío: quita la voz
    bool takeChanged() noexcept { return changed.exchange (false); } // hay algo nuevo que guardar en el proyecto

    Status status() const noexcept;
    Problem problem() const noexcept { return (Problem) trouble.load(); }
    bool mismatch() const noexcept { return differs.load(); }  // lo que suena en la pista no es lo capturado
    struct Overview { std::vector<float> peaks; double start = 0.0, seconds = 0.0; int notes = 0; };
    std::shared_ptr<const Overview> overview() const;

    //== Notas (hilo de mensajes). La lista es la propuesta por el análisis más los retoques del usuario.
    struct VoiceEdit
    {
        int note = -1;         // nota fijada a mano; -1 = la que toque por tonalidad e intervalo
        float vibrato = 1.0f;  // movimiento propio: 0 = plana, 1 = el cantado, 2 = el doble
        float gain = 0.0f;     // dB
        float timbre = 0.0f;   // semitonos de formantes: negativo, más grave
        bool mute = false;
        track::NoteTime time;  // principio y final movidos, en segundos
        bool operator== (const VoiceEdit&) const = default;
    };
    struct EditNote
    {
        track::Note sung;
        bool corrected = false; // la nota cantada la ha corregido el usuario
        std::array<VoiceEdit, (size_t) numVoices> voice {};
        std::vector<Pick> picks; // alternativas elegidas para los acordes que suenan en ella
        bool operator== (const EditNote&) const = default;
    };
    using NoteList = std::vector<EditNote>;
    struct Score { track::Contour contour; float tuning = 0.0f; NoteList automatic; };
    static constexpr float minGain = -24.0f, maxGain = 12.0f, maxTimbre = 6.0f;

    std::shared_ptr<const Score> score() const;    // nullptr mientras no haya notas
    std::shared_ptr<const NoteList> notes() const;
    bool edited() const;                           // hay retoques
    bool edit (NoteList);                          // un paso de deshacer; false si no cambia nada
    bool canUndo() const;
    bool canRedo() const;
    void undo();
    void redo();
    Settings settings() const;

    /** Lo que canta una voz en un trozo de una nota: si el acorde (o la nota MIDI) cambia a mitad, hay más de uno. */
    struct Piece { int first = 0, last = 0, note = -1; }; // tramas de la voz cantada, ambas incluidas; -1 = calla
    static std::vector<Piece> pieces (const Settings&, const Score&, int voice, const EditNote&, const std::vector<double>& map = {}, bool automatic = false);
    /** La nota de su trozo más largo, con los retoques (no mira el silencio); -1 si no canta. `automatic`: sin la fijada a mano. */
    static int noteFor (const Settings&, const Score&, int voice, const EditNote&, const std::vector<double>& map = {}, bool automatic = false);
    /** Parte la nota `index` en la trama `frame` (la primera de la segunda mitad). */
    static bool cut (NoteList&, const Score&, int index, int frame);
    /** Une las notas de `first` a `last` en una. */
    static bool join (NoteList&, const Score&, int first, int last);
    /** Mueve el principio, el final o la nota entera en una voz (-1 = todas), hasta donde quepa. Devuelve lo movido, en segundos.
        Dos notas ligadas comparten borde: si se mueve, una se alarga y la otra se acorta. */
    static double moveTime (NoteList&, const Score&, const std::set<int>& chosen, int voice, track::Timeline::Edge, double seconds);
    /** Devuelve esas notas a su sitio y duración (voz -1 = todas). */
    static void resetTime (NoteList&, const Score&, const std::set<int>& chosen, int voice);
    /** Mapa de tiempo de una voz: vacío si nada se mueve. */
    static std::vector<double> timeMap (const NoteList&, const Score&, int voice);

    //== Alternativas A-D del reparto (Etapa 8)
    using Options = harmony::Arranger::Options;
    /** Las cuatro de un grupo. `avoid`: primeros voicings ya propuestos, para pedir otras. Calcula en el momento. */
    static Options options (const Arranged&, int group, const std::vector<harmony::Voicing>& avoid = {});
    /** Fija en la lista esa alternativa del grupo, o lo deja libre si `notes` está vacío. */
    static void choose (NoteList&, const Arranged&, int group, int alt, const std::vector<harmony::Voicing>& notes);
    /** Pone la alternativa del grupo en los demás con el mismo acorde que estén libres: las mismas notas donde se canta lo
        mismo y, si no, la misma letra. Devuelve cuántos cambia y cuántos ya tenían otra elección. */
    static std::pair<int, int> repeatChoice (NoteList&, const Arranged&, int group, int alt, const std::vector<harmony::Voicing>& notes);
    static std::vector<Pick> picksOf (const NoteList&);
    /** Sustituye todas las elecciones de la lista. Cada una va a las notas sobre las que cae. */
    static void setPicks (NoteList&, const std::vector<Pick>&);

    /** Combinación guardada: el estilo, la altura y las elecciones de toda la voz. */
    struct Favourite { int style = -1, height = 0; std::vector<Pick> picks; };
    static constexpr int numFavourites = 4;
    std::shared_ptr<const Favourite> favourite (int slot) const; // nullptr: hueco vacío
    void setFavourite (int slot, std::shared_ptr<const Favourite>);

    //== Hilo de audio
    struct Position { bool playing = false; long long sample = 0; };
    /** Captura y reproduce. Devuelve true si la salida da un salto (cursor movido, parada o voces nuevas) y hay que suavizarlo. */
    bool process (const float* mono, float* const* out, int n, Position, bool nonRealtime) noexcept;
    /** Sin reproducir: la canción sigue, pero el modo está apagado. */
    void idle() noexcept { expected = -1; }
    bool capturing() const noexcept { return writing.load(); }
    int leadNote() const noexcept { return nowLead; }
    int voiceNote (int v) const noexcept { return nowVoice[(size_t) v]; }

    /** Espera a que las voces estén al día (pruebas y exportación). */
    bool waitUntilReady (int milliseconds) const;

private:
    struct Capture { std::vector<float> data; long long start = 0; int written = 0; double rate = 48000.0; bool done = false; };
    struct Source { std::vector<float> x; double rate = 48000.0; };
    struct Span { long long from, to; int note; };
    struct Made // cómo se hizo una voz, para rehacer solo lo que cambie
    {
        track::VoicePlan plan;
        track::Method method = track::Method::Hq;
        float human = 0.0f;
        bool patched = false;         // rehecha por frases: su tono viene de un cálculo anterior
        std::vector<float> tone, raw; // `raw`: a la frecuencia de lo capturado, si no es la del host
    };
    /** Corrección de tono de una voz rehecha por frases: no es la que saldría al calcularla entera, así que se guarda con el proyecto.
        `plan` identifica el cálculo; si no coincide, no se usa. */
    struct Tone { juce::uint64 plan = 0; std::vector<float> taps; };
    using Tones = std::array<Tone, (size_t) numVoices>;
    struct Rendered
    {
        Settings settings;
        long long start = 0;
        std::array<std::shared_ptr<const std::vector<float>>, (size_t) numVoices> voice;
        std::array<std::shared_ptr<const Made>, (size_t) numVoices> made;
        std::shared_ptr<const std::vector<float>> reference;
        std::array<std::vector<Span>, (size_t) numVoices + 1> spans; // la voz cantada y las cuatro armonías
    };

    void run() override;
    bool takeInput();
    void useSource (Source&&, double start, bool isNew);
    void analyseSource();
    track::VoicePlan planFor (const Settings&, const NoteList&, int voice) const;
    void setNotes (std::shared_ptr<const NoteList>);           // con inputLock tomado
    NoteList readStored();                                     // ídem: vacía si no hay retoques; pone los favoritos y los tonos
    bool hasFavourites() const;
    void useStoredNotes();                                     // con inputLock tomado
    void travel (std::vector<std::shared_ptr<const NoteList>>& from, std::vector<std::shared_ptr<const NoteList>>& to);
    static juce::uint64 signature (const Made&);
    static juce::MemoryBlock packTones (const Tones&);
    static Tones unpackTones (const juce::MemoryBlock& notes);
    void renderVoices (const Settings&);
    void publish (std::unique_ptr<Rendered>);
    const Rendered* acquire() noexcept;
    bool upToDate() const;

    static int proposal (const Settings&, int voice, int sung, double seconds);
    std::shared_ptr<const Arranged> arrange (const Settings&, const Score&, const NoteList&) const; // nullptr si no hay reparto

    std::function<Settings()> read;
    juce::MemoryBlock removed;                         // solo el hilo de mensajes
    std::atomic<double> rate { 48000.0 };

    juce::SpinLock captureLock;                        // el audio solo lo intenta; los demás lo tienen un instante
    std::unique_ptr<Capture> capture;
    std::atomic<bool> armed { false }, writing { false };

    mutable juce::CriticalSection inputLock;           // peticiones y lo guardado: nunca desde el audio
    juce::File fileToLoad;
    std::shared_ptr<const juce::MemoryBlock> blobToLoad;
    bool clearRequested = false;
    int clears = 0; // veces que se ha pedido quitar la voz
    double startWanted = -1.0, savedStart = 0.0;
    std::shared_ptr<const juce::MemoryBlock> savedAudio;
    std::shared_ptr<const Overview> view;
    std::shared_ptr<const Score> tune;
    std::shared_ptr<const NoteList> list;
    std::shared_ptr<const Arranged> arranged;
    std::array<std::shared_ptr<const Favourite>, (size_t) numFavourites> favourites;
    Tones tones;
    juce::MemoryBlock storedNotes;                     // retoques leídos de un proyecto, hasta que haya análisis
    std::vector<std::shared_ptr<const NoteList>> past, future;
    std::atomic<int> notesAsked { 0 }, notesDone { 0 };

    // Solo el hilo de trabajo
    Source source;
    double start = 0.0, renderedRate = 0.0, renderedStart = 0.0;

    std::atomic<int> stage { (int) Status::Empty }, trouble { 0 };
    std::atomic<int> pending { 0 };                    // peticiones sin atender
    mutable std::atomic<int> waiting { 0 };            // turnos de waitUntilReady() y último que el hilo ha atendido
    std::atomic<int> answered { 0 };
    std::atomic<bool> hasSource { false }, cancel { false }, changed { false }, differs { false };

    std::atomic<Rendered*> current { nullptr }, inUse { nullptr };
    std::vector<std::unique_ptr<Rendered>> kept;       // el actual y los que el audio aún pueda estar leyendo

    // Solo el hilo de audio
    const Rendered* last = nullptr;
    long long expected = -1;
    bool wasPlaying = false, waited = false;
    int nowLead = -1;
    std::array<int, (size_t) numVoices> nowVoice { -1, -1, -1, -1 };
    double xx = 0.0, yy = 0.0, xy = 0.0;
    int counted = 0, wrong = 0;
};
}
