// VocalChief: procesador. Etapa 4, PoC-9 (esqueleto de host).
// Comprueba en el DAW real los riesgos R1-R3 de la Etapa 1: MIDI hacia un efecto, sidechain, salidas auxiliares H1-H4 y
// latencia declarada (cambio solo con el transporte parado, bypass compensado). No hay todavía análisis ni armonía:
// cada voz Hn suena como un tono de prueba en la nota MIDI que le corresponde.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>

namespace vc
{
inline constexpr int numVoices = 4;
inline constexpr int maxLatencySamples = 4096;          // mayor latencia de prueba seleccionable

/** Lo que el audio cuenta a la interfaz y a las pruebas. Solo escrituras atómicas desde el hilo de audio. */
struct Telemetry
{
    std::atomic<int> midiNoteOns { 0 }, lastNote { -1 }, lastChannel { 0 };
    std::atomic<int> voiceNote[numVoices] { { -1 }, { -1 }, { -1 }, { -1 } };
    std::atomic<float> leadRms { 0.0f }, sidechainRms { 0.0f };
    std::atomic<int> mainInChannels { 0 }, sidechainChannels { 0 }, activeAuxOutputs { 0 };
    std::atomic<bool> stemsActive { false }, stemsFallback { false };
    std::atomic<bool> hasTransport { false }, playing { false }, nonRealtime { false };
    std::atomic<double> ppq { 0.0 }, bpm { 0.0 };
    std::atomic<int> maxBlockSeen { 0 }, latencyRequested { 0 }, latencyApplied { 0 };
    std::atomic<bool> latencyPending { false };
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

    /** Aplica la latencia pedida si el transporte está parado (D-025). Lo llama el temporizador en el hilo de mensajes;
        las pruebas lo llaman directamente. Devuelve true si la ha cambiado. */
    bool applyPendingLatency();

    juce::AudioProcessorValueTreeState state;
    vc::Telemetry telemetry;

    static constexpr int latencyChoices[] = { 0, 480, 1024, 2048, 4096 };

private:
    void timerCallback() override { applyPendingLatency(); }
    void updateBusInfo();
    void assignVoiceNotes (const juce::MidiBuffer&);
    int requestedLatency() const;

    // Línea de retardo de la lead (latencia declarada), reservada en prepareToPlay.
    juce::AudioBuffer<float> delayLine;
    int delayWrite = 0;
    std::atomic<int> appliedLatency { 0 };

    juce::AudioBuffer<float> leadScratch;              // copia de la entrada antes de escribir en el mismo buffer
    std::array<bool, 128 * 16> held {};                // nota × canal pulsada
    std::array<int, vc::numVoices> voiceNote {};      // -1 = sin nota
    std::array<double, vc::numVoices> phase {}, gain {};
    double sampleRate = 48000.0;
    int auxActive = 0;

    std::atomic<float>* outputModeParam = nullptr;   // 0 MIX, 1 STEMS
    std::atomic<float>* midiModeParam = nullptr;     // 0 canales 1-4, 1 un canal por altura
    std::atomic<float>* latencyParam = nullptr;      // índice en latencyChoices
    std::atomic<float>* tonesParam = nullptr;        // tonos de prueba encendidos

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalChiefProcessor)
};
