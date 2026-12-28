// Base para la versión independiente (RF-HOST-06): un archivo de audio que suena con la voz y hace de canción, con su
// posición y su tempo. Así, sin DAW, avanzan los acordes escritos, se oyen los de la base y funciona el modo Pista.
#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <memory>
#include <vector>

namespace vc
{
class Reference : private juce::Thread
{
public:
    enum class Status { Empty, Loading, Ready, BadFile, TooLong };
    static constexpr double maxSeconds = 900.0;

    Reference() : juce::Thread ("VocalChief base") {}
    ~Reference() override { signalThreadShouldExit(); notify(); stopThread (-1); }

    //== Hilo de mensajes
    void prepare (double sampleRate);
    void load (const juce::File&);
    void remove();
    void play (bool on) noexcept { if (! on || status() == Status::Ready) wanted = on; }
    bool playing() const noexcept { return wanted.load(); }
    void seek (double seconds) noexcept { jump = juce::jlimit (0.0, maxSeconds, seconds); }
    double seconds() const noexcept;                       // dónde está
    Status status() const noexcept { return (Status) state.load(); }
    juce::File file() const { const juce::ScopedLock sl (lock); return current; }
    struct Overview { std::vector<float> peaks; double seconds = 0.0; };
    std::shared_ptr<const Overview> overview() const { const juce::ScopedLock sl (lock); return view; }
    std::atomic<float> level { 0.0f }, tempo { 120.0f };    // dB y pulsos por minuto

    //== Hilo de audio
    /** Entre begin() y end() el archivo no cambia. false si no hay ninguno. */
    bool begin() noexcept;
    void end() noexcept;
    long long position() const noexcept { return at; }      // muestra de la canción
    /** Lo que va a sonar, sin el nivel: para reconocer sus acordes. Vacío si está parado. */
    juce::AudioBuffer<float> ahead (int n) noexcept;
    void mix (juce::AudioBuffer<float>& out, int pos, int n) noexcept;

private:
    struct Clip { juce::AudioBuffer<float> data; double rate = 48000.0; };
    void run() override;

    mutable juce::CriticalSection lock;                    // nunca desde el audio
    juce::File current;
    std::shared_ptr<const Overview> view;
    std::atomic<int> state { 0 }, asked { 0 };
    std::atomic<double> rate { 48000.0 }, jump { -1.0 }, where { 0.0 };
    std::atomic<bool> wanted { false };

    juce::SpinLock clipLock;                               // el audio solo lo intenta
    std::unique_ptr<Clip> clip;
    long long at = 0;                                      // solo el audio, o con clipLock
    float fade = 0.0f, gain = 0.0f;
};
}
