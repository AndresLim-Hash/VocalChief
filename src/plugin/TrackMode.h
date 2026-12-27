// Modo Pista (D-079): guarda una voz grabada, la analiza y genera sus armonías en un hilo propio. El hilo de audio solo
// captura en memoria ya reservada y reproduce lo calculado en la posición de la canción: sin latencia y sin reservas.
#pragma once

#include "../core/engine/LiveEngine.h"
#include "../core/track/TrackRetuner.h"

#include <juce_audio_formats/juce_audio_formats.h>
#include <array>
#include <atomic>
#include <functional>
#include <memory>

namespace vc
{
class TrackMode : private juce::Thread
{
public:
    static constexpr int numVoices = LiveEngine::numVoices;
    static constexpr double maxSeconds = 600.0;

    struct Settings
    {
        bool enabled = false;
        harmony::Scale scale = harmony::Scale::major (0);
        float hardness = 0.0f, variation = 0.0f; // 0-1
        std::array<VoiceSetup, (size_t) numVoices> voices {};
        bool operator== (const Settings&) const;
    };
    enum class Status { Empty, Armed, Capturing, Loading, Analysing, Rendering, Ready };
    enum class Problem { None, Silence, BadFile, TooLong };

    /** `reader` se llama desde cualquier hilo: solo puede leer valores atómicos. */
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
    struct Span { long long from, to; int lead; std::array<int, (size_t) numVoices> note; };
    struct Rendered
    {
        Settings settings;
        long long start = 0;
        std::array<std::shared_ptr<const std::vector<float>>, (size_t) numVoices> voice;
        std::shared_ptr<const std::vector<float>> reference;
        std::vector<Span> spans;
    };

    void run() override;
    bool takeInput();
    void useSource (Source&&, double start, bool isNew);
    void analyseSource();
    void renderVoices (const Settings&);
    void publish (std::unique_ptr<Rendered>);
    const Rendered* acquire() noexcept;
    bool upToDate() const;

    std::function<Settings()> read;
    juce::MemoryBlock removed;                         // solo el hilo de mensajes
    std::atomic<double> rate { 48000.0 };

    juce::SpinLock captureLock;                        // el audio solo lo intenta; los demás lo tienen un instante
    std::unique_ptr<Capture> capture;
    std::atomic<bool> armed { false }, writing { false };

    mutable juce::CriticalSection inputLock;           // peticiones y lo guardado: nunca desde el audio
    juce::File fileToLoad;
    std::unique_ptr<juce::MemoryBlock> blobToLoad;
    bool clearRequested = false;
    double startWanted = -1.0, savedStart = 0.0;
    std::shared_ptr<const juce::MemoryBlock> savedAudio;
    std::shared_ptr<const Overview> view;

    // Solo el hilo de trabajo
    Source source;
    double start = 0.0, renderedRate = 0.0, renderedStart = 0.0;
    track::Contour contour;
    std::vector<track::Note> notes;

    std::atomic<int> stage { (int) Status::Empty }, trouble { 0 };
    std::atomic<int> pending { 0 };                    // peticiones sin atender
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
