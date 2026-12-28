// VocalChief: procesador. Dos modos: LIVE (motor del núcleo: tono, notas y cuatro voces PSOLA) y Pista (TrackMode.h).
// La lead pasa intacta. Las armonías salen por la principal (MIX) o por H1-H4 (STEMS). La tesitura y la alineación de la
// lead cambian la latencia, así que solo se aplican con el transporte parado (D-025).
#pragma once

#include "../core/engine/LiveEngine.h"
#include "../core/harmony/ChordRecognizer.h"
#include "HarmonyBook.h"
#include "TrackMode.h"
#include "Presets.h"
#include "Reference.h"
#include "../link/MasterLink.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>

namespace vc
{
inline constexpr int numVoices = LiveEngine::numVoices;
inline constexpr int maxLatencySamples = 4096;

/** Lo que el audio cuenta a la interfaz y a las pruebas. Solo escrituras atómicas desde el hilo de audio. */
struct Telemetry
{
    std::atomic<int> midiNoteOns { 0 }, lastNote { -1 }, lastChannel { 0 };
    std::atomic<int> voiceNote[numVoices] { { -1 }, { -1 }, { -1 }, { -1 } };
    std::atomic<int> leadState { 0 }, leadNote { -1 };
    std::atomic<float> leadF0 { 0.0f }, leadClarity { 0.0f };
    std::atomic<float> leadRms { 0.0f }, sidechainRms { 0.0f };
    std::atomic<int> mainInChannels { 0 }, sidechainChannels { 0 }, activeAuxOutputs { 0 };
    std::atomic<int> voicesOnMain { 0 };                 // máscara: voces que en STEMS salen por la principal
    std::atomic<bool> stemsActive { false }, stemsFallback { false };
    std::atomic<bool> hasTransport { false }, playing { false }, nonRealtime { false };
    std::atomic<double> ppq { 0.0 }, bpm { 0.0 }, barBeats { 0.0 }; // barBeats: pulsos por compás; 0 si el host no lo dice
    std::atomic<int> chordFrom { 0 };                    // la fuente que manda ahora (ChordSource); 0 = la escala
    std::atomic<juce::uint64> chordNow { 0 };            // empaquetado, ver packChord
    std::atomic<float> heardConfidence { 0.0f };
    std::atomic<bool> hearing { false };                 // se está escuchando la entrada lateral
    std::atomic<long long> sample { 0 };                 // posición de la canción, en muestras
    std::atomic<int> maxBlockSeen { 0 }, latencyApplied { 0 };
    std::atomic<bool> latencyPending { false };
    std::atomic<int> arrangedKind { -1 };                // LIVE: tipo del acorde que se están repartiendo las voces
    std::atomic<int> handStep { -1 };                    // acorde escrito al que se ha pasado a mano; -1: ninguno
    std::atomic<long long> blocks { 0 };
};
}

class VocalChiefProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    VocalChiefProcessor();
    ~VocalChiefProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void numChannelsChanged() override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    /** Aplica la tesitura y la latencia pedidas si el transporte está parado (D-025). Lo llama el temporizador en el hilo de mensajes;
        las pruebas lo llaman directamente. Devuelve true si la ha cambiado. */
    bool applyPendingLatency();

    juce::AudioProcessorValueTreeState state;
    vc::Telemetry telemetry;
    const std::shared_ptr<masterlink::Receiver> link = masterlink::Receiver::shared();  // antes que `track`: su hilo lo usa
    vc::HarmonyBook harmony;                              // ídem
    vc::TrackMode track;                                  // después de `state`: su hilo lee los parámetros

    bool trackMode() const { return modeParam->load() > 0.5f; }
    /** Posición de la canción en segundos (la última conocida). */
    double songSeconds() const { return (double) telemetry.sample.load() / std::max (1.0, getSampleRate()); }

    //== Tonalidad de Live, a través de MASTER LINK
    enum class LiveKey { Off, Following, NoSignal, NeverHeard, ScaleModeOff };
    /** NoSignal: se sigue usando la última escala recibida, que se guarda con el proyecto (así exportar no depende de la señal). */
    LiveKey liveKeyStatus() const noexcept;
    /** La escala que se usa: la de Live si se ha pedido y se conoce; si no, la elegida a mano. También desde el hilo de audio. */
    vc::harmony::Scale scaleInUse() const noexcept;
    /** El La4 con el que se decide qué nota se canta en LIVE: el del proyecto con «Tonalidad de Live»; si no, 440. */
    float tuningInUse() const noexcept;
    /** Cómo llama Live a la última escala recibida. */
    juce::String liveScaleName() const { const juce::ScopedLock sl (nameLock); return heldScaleName; }
    /** Recoge la afinación del proyecto. Hilo de mensajes (lo llama el temporizador). */
    void updateTuning();
    /** La escala de Live en la forma que usa la armonía. Los intervalos (3ª, 5ª...) son de escalas de 7 notas: las demás
        (pentatónicas, blues...) pasan a la mayor o a la menor natural, según su tercera. `mask`: relativa a la tónica. */
    static vc::harmony::Scale scaleFromLive (int root, int mask) noexcept;

    //== Reparto (Etapa 7): las voces en Diatónico se reparten el acorde con un estilo. -1: cada una sigue su intervalo.
    int arrangeStyle() const noexcept { return juce::jlimit (0, (int) vc::harmony::StyleId::Count, juce::roundToInt (arrangeParam->load())) - 1; }
    vc::harmony::Height arrangeHeight() const noexcept { return (vc::harmony::Height) juce::jlimit (0, 2, juce::roundToInt (heightParam->load())); }

    //== Alternativas en LIVE (Etapa 8): una por tipo de acorde, para cada vez que suene. -1: la A.
    int liveAlternative (int kind) const noexcept { return liveAlternatives[(size_t) kind].load(); }
    void setLiveAlternative (int kind, int alt);         // hilo de mensajes

    //== Acordes (Etapa 6): las voces diatónicas eligen con ellos la especie de su intervalo.
    vc::ChordSource chordSource() const noexcept { return (vc::ChordSource) juce::jlimit (0, 5, juce::roundToInt (chordsParam->load())); }
    juce::String chordName() const;                      // el que manda ahora; vacío si no hay
    static juce::uint64 packChord (const vc::harmony::Chord&) noexcept;
    static vc::harmony::Chord unpackChord (juce::uint64) noexcept;
    /** Recoge lo recibido y pone al día la armonía de la canción. Hilo de mensajes (lo llama el temporizador). */
    void updateHarmony();
    /** Pone la tonalidad que mejor encaja con los acordes y la voz capturada. Es una estimación; false si no hay datos. */
    bool findKey();
    static constexpr double chordAhead = 0.04;           // s: la voz suele llegar al acorde nuevo un poco antes

    static constexpr int firstDegree = -9;               // índice 0 del parámetro de grados

    /** Pasa a mano por los acordes escritos, con la canción parada y en LIVE (RF-PRG-05): 1 el siguiente, -1 el anterior; antes del
        primero, ninguno. Desde cualquier hilo. */
    void stepChord (int by) noexcept { stepsAsked += by; }

    //== Base de la versión independiente (RF-HOST-06). En un DAW no se usa: la canción es la suya.
    bool standalone = wrapperType == wrapperType_Standalone; // las pruebas lo encienden antes de preparar
    vc::Reference reference;

    vc::Presets presets { state };
    std::atomic<float> windowScale { 1.0f };             // tamaño de la ventana; se guarda con el proyecto

private:
    masterlink::Key liveKey() const noexcept;
    void updateChord (double beat, double seconds);
    void listen (const juce::AudioBuffer<float>&, int n);
    void report (int n);
    // Hilo de audio
    vc::harmony::Chord chord, liveChord, writtenChord, heardChord;
    vc::harmony::ChordListener midiChords;
    vc::harmony::ChordRecognizer recognizer;
    bool liveThere = false;
    std::atomic<int> stepsAsked { 0 };
    int hand = -1;                                       // puesto en la progresión al pasar a mano
    vc::harmony::Chord handChord;
    long long lastStep = -1;                             // `clock` de la última nota que pasó de acorde
    bool pedal = false;
    bool stepping() const noexcept { return stepByMidiParam->load() > 0.5f && ! telemetry.playing.load() && ! trackMode(); }
    long long lastHeard = -1;                            // `clock` del último acorde reconocido en esta pasada; -1: ninguno
    long long clock = 0;                                 // muestras procesadas: los 30 ms de margen valen también parado
    struct { bool open = false; double fromBeat = 0.0, toBeat = 0.0, fromSeconds = 0.0, toSeconds = 0.0; vc::harmony::Chord live, heard; bool hasLive = false, hasHeard = false; } told; // lo que falta por contar a `harmony`
    mutable std::atomic<int> heldKey { 0 };              // última escala de Live: 1 | modo << 1 | tónica << 4 | máscara << 8; 0 = ninguna
    mutable juce::CriticalSection nameLock;
    juce::String heldScaleName;                          // cómo llama Live a esa escala; nunca desde el audio
    std::atomic<float> heldTuning { 440.0f };            // último La4 de Live, en Hz
    static bool saneTuning (float a4) noexcept { return a4 > 300.0f && a4 < 630.0f; }
    std::array<std::atomic<int8_t>, vc::harmony::chordKinds> liveAlternatives;
    void timerCallback() override;
    vc::TrackMode::Settings trackSettings() const;
    struct Setup { int reg = 1; bool align = false; };
    Setup requestedSetup() const;
    int latencyOf (const Setup& s) const { return s.align ? engines[(size_t) s.reg].latencySamples() : 0; }
    void updateBusInfo();
    void readTransport (bool withReference);
    void process (juce::AudioBuffer<float>&, juce::MidiBuffer&, bool bypassed);
    void readParameters (bool bypassed);
    void handleMidi (const juce::MidiMessage&, double beat);
    void assignVoiceNotes();
    void copyLead (const juce::AudioBuffer<float>& mainIn, int pos, int n);
    void writeLead (juce::AudioBuffer<float>& mainOut, int pos, int n);

    static constexpr int chunk = 512;                    // trozo interno: admite bloques del host de cualquier tamaño

    std::array<vc::LiveEngine, 3> engines;               // uno por tesitura, todos preparados: cambiar no reserva memoria
    std::atomic<int> appliedRegister { 1 }, appliedLatency { 0 };
    std::atomic<bool> appliedAlign { false };
    int currentRegister = 1;                             // solo hilo de audio
    bool wasTrack = false;
    std::array<float, vc::numVoices> lastOut {}, step {}; // suaviza los saltos del modo Pista
    float stepKeep = 0.99f;

    juce::AudioBuffer<float> delayLine;                  // lead estéreo, para alinearla con las armonías
    int delayWrite = 0;
    juce::AudioBuffer<float> leadScratch, voiceScratch;  // 0-1 lead estéreo, 2 mono; una pista por voz

    std::array<bool, 128 * 16> held {};                  // nota × canal pulsada
    using Smooth = juce::SmoothedValue<float>;
    struct VoiceGains { Smooth mainL, mainR, aux; };
    std::array<VoiceGains, vc::numVoices> gains;
    Smooth leadGain;
    bool snapGains = true;
    int auxActive = 0;

    struct VoiceParams { std::atomic<float>*mode, *semitones, *degrees, *level, *pan, *timbre, *vibrato, *mute, *solo, *consonants, *breaths; };
    std::array<VoiceParams, vc::numVoices> voiceParams {};
    std::atomic<float>*modeParam = nullptr, *trackLeadParam = nullptr, *hardnessParam = nullptr, *variationParam = nullptr;
    std::atomic<float>*outputModeParam = nullptr, *midiModeParam = nullptr, *registerParam = nullptr, *alignParam = nullptr,
        *leadLevelParam = nullptr, *gateParam = nullptr, *consonantsParam = nullptr, *naturalParam = nullptr, *glideParam = nullptr, *keyParam = nullptr,
        *scaleParam = nullptr, *keyFromLiveParam = nullptr, *chordsParam = nullptr, *latchParam = nullptr,
        *arrangeParam = nullptr, *heightParam = nullptr, *harmonyLevelParam = nullptr, *stepByMidiParam = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalChiefProcessor)
};
