// VcHostTests: el plugin real sometido a lo que hacen los DAW (patrón de apeSCape/tests/HostTests.cpp, D-041).
// Etapa 5: buses, lead intacta, latencia declarada = medida (también en bypass), análisis de la voz, afinación de las
// voces en cada modo, MIDI a su muestra, STEMS sin perder voces, clics, independencia del troceo, ninguna reserva de
// memoria en el audio, frecuencias de muestreo, CPU y estado.
#include "../src/core/track/TrackRetuner.h"
#include "../src/plugin/PluginProcessor.h"
#include "../src/ui/PluginEditor.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <random>
#include <set>
#include <vector>

// --- Contador de reservas de memoria (solo se arma alrededor de processBlock).
static thread_local bool g_armed = false; // cada hilo lo suyo: solo cuenta lo que reserva processBlock
static std::atomic<long> g_allocs { 0 };
void* operator new (std::size_t n)
{
    if (g_armed)
        g_allocs.fetch_add (1, std::memory_order_relaxed);
    if (void* p = std::malloc (n ? n : 1))
        return p;
    throw std::bad_alloc();
}
void operator delete (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }

#if JUCE_WINDOWS
// Sin windows.h: define nombres que usamos aquí (Chord, small).
struct ProcessMemory { unsigned long size, faults; std::size_t others[8], own; };
extern "C" __declspec (dllimport) void* __stdcall GetCurrentProcess();
extern "C" __declspec (dllimport) void* __stdcall GetCurrentThread();
extern "C" __declspec (dllimport) int __stdcall QueryThreadCycleTime (void*, unsigned long long*);
extern "C" __declspec (dllimport) int __stdcall K32GetProcessMemoryInfo (void*, ProcessMemory*, unsigned long);
#endif

namespace
{
int failures = 0, passes = 0;

// AddressSanitizer lo hace todo unas veinte veces más despacio y retiene lo liberado: ahí no se juzgan ni tiempos ni memoria.
#ifdef __SANITIZE_ADDRESS__
constexpr bool sanitized = true;
#else
constexpr bool sanitized = false;
#endif
constexpr int patient (int milliseconds) { return sanitized ? 2400000 : std::max (milliseconds, 180000); } // los cálculos van con prioridad baja: con el PC lleno, esperan
constexpr int longWait = patient (120000);

/** Ciclos que ha gastado este hilo: no cuentan los ratos en que Windows atiende a otros programas. */
double threadCycles()
{
   #if JUCE_WINDOWS
    unsigned long long c = 0;
    QueryThreadCycleTime (GetCurrentThread(), &c);
    return (double) c;
   #else
    return (double) juce::Time::getHighResolutionTicks();
   #endif
}

/** Memoria propia del proceso. */
double privateMegabytes()
{
   #if JUCE_WINDOWS
    ProcessMemory c {};
    c.size = sizeof c;
    if (K32GetProcessMemoryInfo (GetCurrentProcess(), &c, sizeof c)) return (double) c.own / 1048576.0;
   #endif
    return 0.0;
}

/** Texto UTF-8 del código: juce::String (const char*) lo leería como Latin-1. */
juce::String operator""_u (const char* s, size_t) { return juce::String::fromUTF8 (s); }

void check (bool ok, const juce::String& name)
{
    std::printf ("%s  %s\n", ok ? "[ OK ]" : "[FAIL]", name.toRawUTF8());
    (ok ? passes : failures)++;
}

struct FakeHead : juce::AudioPlayHead
{
    bool playing = false;
    long long sample = -1; // -1: el host no la da
    bool song = false;     // da también el pulso y el compás (4/4)
    double rate = 48000.0, tempo = 120.0;
    double cursor = -1.0;  // parado, el pulso del cursor aunque `sample` diga otra cosa, como Live recién abierto
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setIsPlaying (playing);
        p.setBpm (tempo);
        p.setPpqPosition (song ? tempo / 60.0 * (double) std::max (0LL, sample) / rate : 0.0);
        if (! playing && cursor >= 0.0) p.setPpqPosition (cursor);
        if (song) p.setTimeSignature (TimeSignature { 4, 4 });
        if (sample >= 0) p.setTimeInSamples ((juce::int64) sample);
        return p;
    }
};

constexpr double sr = 48000.0;
constexpr int block = 256;

/** Valor real de cualquier parámetro (índice en los de lista). */
void set (VocalChiefProcessor& p, const juce::String& id, float value)
{
    auto* param = p.state.getParameter (id);
    jassert (param != nullptr);
    param->setValueNotifyingHost (param->convertTo0to1 (value));
}

void allModes (VocalChiefProcessor& p, vc::VoiceMode m)
{
    for (int v = 1; v <= vc::numVoices; ++v)
        set (p, "h" + juce::String (v) + "Mode", (float) (int) m);
}

std::unique_ptr<VocalChiefProcessor> make (int auxMask, bool sidechainOn = false, bool stereoIn = false, double rate = sr)
{
    auto p = std::make_unique<VocalChiefProcessor>();
    auto layout = p->getBusesLayout();
    layout.inputBuses.getReference (0) = stereoIn ? juce::AudioChannelSet::stereo() : juce::AudioChannelSet::mono();
    layout.inputBuses.getReference (1) = sidechainOn ? juce::AudioChannelSet::stereo() : juce::AudioChannelSet::disabled();
    for (int i = 1; i < layout.outputBuses.size(); ++i)
        layout.outputBuses.getReference (i) = ((auxMask >> (i - 1)) & 1) ? juce::AudioChannelSet::stereo() : juce::AudioChannelSet::disabled();
    const bool ok = p->setBusesLayout (layout);
    jassert (ok);
    juce::ignoreUnused (ok);
    p->setRateAndBufferSizeDetails (rate, block);
    p->prepareToPlay (rate, block);
    return p;
}

int channelsFor (VocalChiefProcessor& p) { return std::max (p.getTotalNumInputChannels(), p.getTotalNumOutputChannels()); }

/** Procesa `input` (mono, en la lead) y devuelve toda la salida. `song` lleva los eventos en muestras absolutas. */
juce::AudioBuffer<float> run (VocalChiefProcessor& p, const std::vector<float>& input, const std::vector<int>& blocks,
                              const juce::MidiBuffer& song = {}, bool bypassed = false)
{
    const int ch = channelsFor (p);
    juce::AudioBuffer<float> out (ch, (int) input.size());
    juce::AudioBuffer<float> buf (ch, 16384);
    int pos = 0;
    size_t bi = 0;
    while (pos < (int) input.size())
    {
        const int n = std::min (blocks[bi++ % blocks.size()], (int) input.size() - pos);
        buf.setSize (ch, n, false, false, true);
        buf.clear();
        auto in = p.getBusBuffer (buf, true, 0);
        for (int c = 0; c < in.getNumChannels(); ++c)
            in.copyFrom (c, 0, input.data() + pos, n);
        juce::MidiBuffer midi;
        midi.addEvents (song, pos, n, -pos);
        if (bypassed) p.processBlockBypassed (buf, midi);
        else          p.processBlock (buf, midi);
        for (int c = 0; c < ch; ++c)
            out.copyFrom (c, pos, buf, c, 0, n);
        pos += n;
    }
    return out;
}

int peakIndex (const float* x, int n)
{
    int best = 0;
    for (int i = 1; i < n; ++i)
        if (std::abs (x[i]) > std::abs (x[best])) best = i;
    return best;
}

float rms (const float* x, int from, int n)
{
    double s = 0;
    for (int i = from; i < from + n; ++i) s += (double) x[i] * x[i];
    return (float) std::sqrt (s / std::max (1, n));
}

/** Voz sintética: armónicos 1/k hasta 5 kHz, con la fase continua aunque cambie la nota. `f0At(s)` = 0 → silencio. */
template <typename F>
std::vector<float> voice (double seconds, F f0At, double rate = sr)
{
    std::vector<float> x ((size_t) (seconds * rate), 0.0f);
    double phase = 0.0, env = 0.0;
    double f = 220.0;
    for (size_t i = 0; i < x.size(); ++i)
    {
        const double want = f0At ((double) i / rate);
        if (want > 0.0) f = want;
        env += juce::jlimit (-1.0, 1.0, (want > 0.0 ? 1.0 : 0.0) - env) * std::min (1.0, 200.0 / rate);
        phase += f / rate;
        phase -= std::floor (phase);
        double s = 0.0;
        for (int k = 1; k * f < 5000.0; ++k) s += std::cos (juce::MathConstants<double>::twoPi * k * phase) / k;
        x[i] = (float) (0.12 * env * s);
    }
    return x;
}
std::vector<float> steady (double seconds, double f0, double rate = sr) { return voice (seconds, [f0] (double) { return f0; }, rate); }
double hz (double midi) { return 440.0 * std::pow (2.0, (midi - 69.0) / 12.0); }

/** Nota MIDI (con decimales) mediana de un tramo; -1 si no tiene altura. */
double heard (const float* x, int from, int n, double rate = sr)
{
    vc::PitchTracker t;
    t.prepare (rate, 50.0f, vc::PitchMethod::Voted, 1200.0f);
    std::vector<double> notes;
    int pos = from, frames = 0;
    while (pos < from + n)
    {
        const int c = std::min (t.samplesUntilFrame(), from + n - pos);
        const bool ready = t.push (x + pos, c);
        pos += c;
        if (! ready || pos - from < t.windowSize()) continue;
        ++frames;
        if (t.frame().voiced) notes.push_back (69.0 + 12.0 * std::log2 (t.frame().f0 / 440.0));
    }
    if (notes.empty() || (int) notes.size() * 2 < frames) return -1.0;
    std::nth_element (notes.begin(), notes.begin() + (long) notes.size() / 2, notes.end());
    return notes[notes.size() / 2];
}

// Índice del canal izquierdo del bus de salida `bus` dentro del buffer completo.
int outChannel (VocalChiefProcessor& p, int bus)
{
    return p.getChannelIndexInProcessBlockBuffer (false, bus, 0);
}

//==============================================================================
void testLayouts()
{
    VocalChiefProcessor p;
    using S = juce::AudioChannelSet;
    auto base = p.getBusesLayout();
    auto with = [&] (auto fn) { auto l = base; fn (l); return p.checkBusesLayoutSupported (l); };

    check (with ([] (auto& l) { l.inputBuses.getReference (0) = S::mono(); }), "Lead mono aceptada");
    check (with ([] (auto& l) { l.inputBuses.getReference (0) = S::stereo(); }), "Lead estéreo aceptada"_u);
    check (! with ([] (auto& l) { l.inputBuses.getReference (0) = S::create5point1(); }), "Lead 5.1 rechazada");
    check (with ([] (auto& l) { l.inputBuses.getReference (1) = S::disabled(); }), "Sidechain ausente aceptado");
    check (with ([] (auto& l) { l.inputBuses.getReference (1) = S::mono(); }), "Sidechain mono aceptado");
    check (! with ([] (auto& l) { l.outputBuses.getReference (0) = S::mono(); }), "Salida principal mono rechazada");
    check (with ([] (auto& l) { for (int i = 1; i < 5; ++i) l.outputBuses.getReference (i) = S::stereo(); }), "H1-H4 estéreo aceptadas"_u);
    check (! with ([] (auto& l) { l.outputBuses.getReference (1) = S::mono(); }), "H1 mono rechazada");
}

void testLeadIntact()
{
    // Estéreo con canales distintos: tienen que salir exactos y sin retraso.
    auto p = make (0, false, true);
    allModes (*p, vc::VoiceMode::Off);
    std::mt19937 rng (5);
    std::uniform_real_distribution<float> d (-0.9f, 0.9f);
    juce::AudioBuffer<float> buf (channelsFor (*p), 700);
    juce::MidiBuffer midi;
    float diff = 0.0f;
    for (int k = 0; k < 50; ++k)
    {
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 700; ++i) buf.setSample (c, i, d (rng));
        juce::AudioBuffer<float> copy (buf);
        p->processBlock (buf, midi);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 700; ++i) diff = std::max (diff, std::abs (buf.getSample (c, i) - copy.getSample (c, i)));
    }
    check (diff < 1.0e-6f, "La lead estéreo sale intacta y sin retraso: diferencia "_u + juce::String (diff));
}

void testLatency()
{
    std::vector<float> impulse (12000, 0.0f);
    impulse[100] = 1.0f;
    static const char* names[] = { "Grave", "Media", "Aguda" };
    for (int reg = 0; reg < 3; ++reg)
        for (int align = 0; align < 2; ++align)
        {
            const juce::String what = juce::String (names[reg]) + (align ? ", lead alineada" : ", lead directa");
            auto p = make (0);
            allModes (*p, vc::VoiceMode::Off);
            set (*p, "register", (float) reg);
            set (*p, "alignLead", (float) align);
            p->applyPendingLatency();
            const int L = p->getLatencySamples();
            check (align ? L > 0 && L <= 0.010 * sr : L == 0, what + ": latencia declarada " + juce::String (L) + " (máx. 10 ms)"_u);
            const auto out = run (*p, impulse, { block });
            const auto byp = run (*p, impulse, { block }, {}, true);
            check (peakIndex (out.getReadPointer (0), out.getNumSamples()) == 100 + L
                       && peakIndex (byp.getReadPointer (0), byp.getNumSamples()) == 100 + L,
                   what + ": medida = declarada, también en bypass"_u);
        }
}

void testLatencyOnlyWhenStopped()
{
    auto p = make (0);
    FakeHead head;
    p->setPlayHead (&head);
    head.playing = true;
    std::vector<float> silence (block, 0.0f);
    run (*p, silence, { block });
    set (*p, "alignLead", 1.0f);
    check (! p->applyPendingLatency() && p->getLatencySamples() == 0, "Con el transporte en marcha la latencia no cambia");
    check (p->telemetry.latencyPending.load(), "…y queda marcada como pendiente"_u);
    head.playing = false;
    run (*p, silence, { block });
    check (p->applyPendingLatency() && p->getLatencySamples() > 0, "Al parar el transporte se aplica");
    p->setPlayHead (nullptr);
}

void testAnalysis()
{
    auto p = make (0);
    set (*p, "natural", 0.0f); // aquí se comprueba la nota exacta
    auto state = [&] { return (vc::LeadState) p->telemetry.leadState.load(); };
    run (*p, steady (0.5, hz (57)), { block });
    check (state() == vc::LeadState::Note && p->telemetry.leadNote.load() == 57, "Análisis: La3 sostenido = nota estable La3"_u);
    check (std::abs (p->telemetry.leadF0.load() - 220.0f) < 1.0f && p->telemetry.leadClarity.load() > 0.9f,
           "Análisis: "_u + juce::String (p->telemetry.leadF0.load(), 2) + " Hz, confianza " + juce::String (p->telemetry.leadClarity.load(), 2));
    std::mt19937 rng (9);
    std::normal_distribution<float> d (0.0f, 0.05f);
    std::vector<float> noise (24000);
    for (auto& x : noise) x = d (rng);
    run (*p, noise, { block });
    check (state() == vc::LeadState::Unvoiced, "Análisis: el ruido (consonante) no tiene altura"_u);
    const auto out = run (*p, std::vector<float> (24000, 0.0f), { block });
    check (state() == vc::LeadState::Silence, "Análisis: silencio"_u);
    check (rms (out.getReadPointer (0), 4800, 19200) < 1.0e-6f, "Con la lead en silencio no sale nada");
    run (*p, voice (0.3, [] (double s) { return hz (55.0 + 36.0 * s); }), { block });
    check (state() == vc::LeadState::Transition, "Análisis: un portamento se reconoce como movimiento"_u);
}

void checkVoices (VocalChiefProcessor& p, const juce::AudioBuffer<float>& out, const std::array<int, 4>& expected, const juce::String& name, double rate = sr)
{
    juce::String detail;
    bool ok = true;
    const int from = (int) (0.4 * rate);
    for (int v = 0; v < vc::numVoices; ++v)
    {
        const double note = heard (out.getReadPointer (outChannel (p, v + 1)), from, out.getNumSamples() - from, rate);
        ok &= std::abs (note - expected[(size_t) v]) < 0.08 && p.telemetry.voiceNote[v].load() == expected[(size_t) v];
        detail << " " << juce::String (note, 2);
    }
    check (ok, name + ":" + detail);
}

void testVoiceModes()
{
    const auto la3 = steady (1.0, hz (57));
    {
        auto p = make (15);
        set (*p, "natural", 0.0f); // aquí se comprueba la nota exacta
        set (*p, "outputMode", 1);                                 // por defecto: diatónico, Do mayor
        checkVoices (*p, run (*p, la3, { block }), { 64, 60, 52, 45 }, "Diatónico sobre La3 en Do mayor (Mi4 Do4 Mi3 La2)"_u);
        set (*p, "key", 9.0f);                                     // La mayor: la 3ª pasa a Do#
        checkVoices (*p, run (*p, la3, { block }), { 64, 61, 52, 45 }, "Al pasar a La mayor la 3ª es Do#4"_u);
    }
    {
        auto p = make (15);
        set (*p, "natural", 0.0f); // aquí se comprueba la nota exacta
        set (*p, "outputMode", 1);
        allModes (*p, vc::VoiceMode::Fixed);
        checkVoices (*p, run (*p, la3, { block }), { 64, 61, 52, 45 }, "Intervalo fijo +7 +4 −5 −12"_u);
    }
    for (int mode = 0; mode < 2; ++mode)
    {
        auto p = make (15);
        set (*p, "natural", 0.0f); // aquí se comprueba la nota exacta
        set (*p, "outputMode", 1);
        set (*p, "midiMode", (float) mode);
        allModes (*p, vc::VoiceMode::Midi);
        juce::MidiBuffer midi;
        const int notes[] = { 65, 62, 53, 50 };
        for (int v = 0; v < 4; ++v)
            midi.addEvent (juce::MidiMessage::noteOn (mode == 0 ? v + 1 : 1, notes[v], (juce::uint8) 100), 0);
        checkVoices (*p, run (*p, la3, { block }, midi), { 65, 62, 53, 50 },
                     mode == 0 ? "MIDI por canales 1-4" : "MIDI en un canal, de aguda a grave");
        juce::MidiBuffer off;
        off.addEvent (juce::MidiMessage::allNotesOff (1), 0);
        const auto out = run (*p, la3, { block }, off);
        check (rms (out.getReadPointer (outChannel (*p, 1)), 24000, 24000) < 1.0e-6f, "…y al soltar las notas las voces callan"_u);
    }
    {
        // Una sola voz en MIDI: la nota es para ella, no para H1.
        auto p = make (15);
        set (*p, "natural", 0.0f); // aquí se comprueba la nota exacta
        set (*p, "outputMode", 1);
        set (*p, "h3Mode", 3);
        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::noteOn (1, 53, (juce::uint8) 100), 0);
        checkVoices (*p, run (*p, la3, { block }, midi), { 64, 60, 53, 45 }, "Solo H3 en MIDI: recibe la nota tocada");
    }
    {
        // Nota absoluta: aunque el cantante cambie de nota, la voz MIDI se queda en la suya.
        auto p = make (15);
        set (*p, "natural", 0.0f); // aquí se comprueba la nota exacta
        set (*p, "outputMode", 1);
        allModes (*p, vc::VoiceMode::Midi);
        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::noteOn (1, 64, (juce::uint8) 100), 0);
        const auto out = run (*p, voice (1.5, [] (double s) { return hz (s < 0.5 ? 57 : 60); }), { block }, midi);
        const auto* h1 = out.getReadPointer (outChannel (*p, 1));
        const double a = heard (h1, 9600, 13000), b = heard (h1, 36000, 30000);
        check (std::abs (a - 64.0) < 0.08 && std::abs (b - 64.0) < 0.08, "MIDI: la voz mantiene Mi4 al cambiar la lead: " + juce::String (a, 2) + " " + juce::String (b, 2));
    }
}

void testConsonants()
{
    std::mt19937 rng (9);
    std::normal_distribution<float> d (0.0f, 0.05f);
    std::vector<float> noise (24000);
    for (auto& x : noise) x = d (rng);
    float level[2];
    for (int k = 0; k < 2; ++k)
    {
        auto p = make (15);
        set (*p, "outputMode", 1);
        allModes (*p, vc::VoiceMode::Fixed);
        set (*p, "consonants", k ? 100.0f : 0.0f);
        set (*p, "h1Level", 0.0f);
        const auto out = run (*p, noise, { block });
        level[k] = rms (out.getReadPointer (outChannel (*p, 1)), 4800, 19200);
    }
    check (level[0] < 1.0e-4f && level[1] > 0.02f, "Consonantes: 0 % las calla, 100 % las deja (" + juce::String (level[0], 5) + " / " + juce::String (level[1], 3) + ")");
}

void testStems()
{
    const auto la3 = steady (1.0, hz (57));
    {
        auto p = make (15);
        set (*p, "natural", 0.0f); // aquí se comprueba la nota exacta
        set (*p, "outputMode", 1);
        const auto out = run (*p, la3, { block });
        float diff = 0.0f;
        for (int i = 0; i < out.getNumSamples(); ++i) diff = std::max (diff, std::abs (out.getSample (0, i) - la3[(size_t) i]));
        check (diff < 1.0e-6f && p->telemetry.stemsActive.load() && p->telemetry.voicesOnMain.load() == 0,
               "STEMS: por la principal sale solo la lead");
    }
    {
        // Solo H1 y H3 conectadas: H2 y H4 tienen que oírse por la principal (KI-017).
        auto p = make (0b0101);
        set (*p, "natural", 0.0f); // aquí se comprueba la nota exacta
        set (*p, "outputMode", 1);
        const auto out = run (*p, la3, { block });
        std::vector<float> rest ((size_t) out.getNumSamples());
        for (int i = 0; i < out.getNumSamples(); ++i) rest[(size_t) i] = out.getSample (0, i) - la3[(size_t) i];
        check (p->telemetry.voicesOnMain.load() == 0b1010 && rms (rest.data(), 24000, 24000) > 0.01f,
               "STEMS a medias: H2 y H4 salen por la principal");
        check (std::abs (heard (out.getReadPointer (outChannel (*p, 1)), 24000, 24000) - 64.0) < 0.08
                   && std::abs (heard (out.getReadPointer (outChannel (*p, 3)), 24000, 24000) - 52.0) < 0.08,
               "…y H1 y H3 por sus salidas"_u);
    }
    {
        auto p = make (0);
        set (*p, "natural", 0.0f); // aquí se comprueba la nota exacta
        set (*p, "outputMode", 1);
        const auto out = run (*p, la3, { block });
        auto mix = make (0);
        set (*mix, "natural", 0.0f); // aquí se comprueba la nota exacta
        const auto ref = run (*mix, la3, { block });
        check (p->telemetry.stemsFallback.load() && std::abs (rms (out.getReadPointer (0), 24000, 24000) - rms (ref.getReadPointer (0), 24000, 24000)) < 1.0e-6f,
               "STEMS sin H1-H4 conectadas: suena igual que MIX y se avisa");
    }
}

void testClicks()
{
    // Lead senoidal: cualquier salto se ve en la diferencia entre muestras. Se mueven modos, notas, niveles y salida.
    std::vector<float> sine ((size_t) (4.0 * sr));
    for (size_t i = 0; i < sine.size(); ++i)
        sine[i] = 0.3f * (float) std::sin (juce::MathConstants<double>::twoPi * 220.0 * (double) i / sr) * (float) std::min (1.0, (double) i / 2400.0);
    auto step = [&] (bool moving) {
        auto p = make (15);
        for (int v = 1; v <= 4; ++v) set (*p, "h" + juce::String (v) + "Level", 0.0f);
        std::mt19937 rng (21);
        float worst = 0.0f, lastL = 0.0f, lastAux = 0.0f;
        for (size_t pos = 0, k = 0; pos + 480 <= sine.size(); pos += 480, ++k)
        {
            juce::MidiBuffer midi;
            if (moving && k % 5 == 0)
            {
                const juce::String id = "h" + juce::String (1 + (int) (rng() % 4));
                switch (rng() % 5)
                {
                    case 0: set (*p, id + "Mode", (float) (rng() % 4)); break;
                    case 1: set (*p, id + "Level", rng() % 2 ? 0.0f : -60.0f); break;
                    case 2: set (*p, "outputMode", (float) (rng() % 2)); break;
                    case 3: set (*p, "key", (float) (rng() % 12)); break;
                    default:
                        midi.addEvent (juce::MidiMessage::allNotesOff (1), 10);
                        for (int n = 0; n < 4; ++n) midi.addEvent (juce::MidiMessage::noteOn (1, 48 + (int) (rng() % 16), (juce::uint8) 90), 11);
                }
            }
            const std::vector<float> in (sine.begin() + (long) pos, sine.begin() + (long) pos + 480);
            const auto out = run (*p, in, { 480 }, midi);
            const auto* aux = out.getReadPointer (outChannel (*p, 1));
            for (int i = 0; i < 480; ++i)
            {
                worst = std::max ({ worst, std::abs (out.getSample (0, i) - lastL), std::abs (aux[i] - lastAux) });
                lastL = out.getSample (0, i);
                lastAux = aux[i];
            }
        }
        return worst;
    };
    const float still = step (false), moving = step (true);
    // Las notas MIDI llegan hasta +6 semitonos por encima de la voz diatónica más aguda: pendiente ×1,5 como mucho.
    check (moving < 1.6f * still, "Sin clics al cambiar modos, notas, niveles y salidas: salto máximo "_u + juce::String (moving, 4) + " (en reposo " + juce::String (still, 4) + ")");
}

void testBypass()
{
    // Con la lead en senoide, el bypass conmutado cada 100 ms no puede dar saltos mayores que las propias voces.
    std::vector<float> sine ((size_t) (3.0 * sr));
    for (size_t i = 0; i < sine.size(); ++i)
        sine[i] = 0.3f * (float) std::sin (juce::MathConstants<double>::twoPi * 220.0 * (double) i / sr) * (float) std::min (1.0, (double) i / 2400.0);
    auto step = [&] (bool toggling) {
        auto p = make (0);
        set (*p, "leadLevel", -6.0f);
        for (int v = 1; v <= 4; ++v) set (*p, "h" + juce::String (v) + "Level", 0.0f);
        float worst = 0.0f, last = 0.0f;
        for (size_t pos = 0, k = 0; pos + 480 <= sine.size(); pos += 480, ++k)
        {
            const std::vector<float> in (sine.begin() + (long) pos, sine.begin() + (long) pos + 480);
            const auto out = run (*p, in, { 480 }, {}, toggling && (k / 10) % 2 == 1);
            for (int i = 0; i < 480; ++i)
            {
                worst = std::max (worst, std::abs (out.getSample (0, i) - last));
                last = out.getSample (0, i);
            }
        }
        return worst;
    };
    const float still = step (false), moving = step (true);
    check (moving < 1.2f * still, "Sin clics al conmutar el bypass en marcha: salto máximo "_u + juce::String (moving, 4) + " (sin conmutar " + juce::String (still, 4) + ")");

    auto p = make (15);
    set (*p, "outputMode", 1);
    set (*p, "leadLevel", -12.0f);
    const auto la3 = steady (0.5, hz (57));
    run (*p, la3, { block });
    run (*p, la3, { block }, {}, true);
    const auto out = run (*p, la3, { block }, {}, true);
    float diff = 0.0f, aux = 0.0f;
    for (int i = 0; i < out.getNumSamples(); ++i)
    {
        diff = std::max (diff, std::abs (out.getSample (0, i) - la3[(size_t) i]));
        for (int v = 1; v <= 4; ++v) aux = std::max (aux, std::abs (out.getSample (outChannel (*p, v), i)));
    }
    check (diff == 0.0f && aux == 0.0f, "En bypass sale la lead original y H1-H4 callan");
}

/** Modo Pista: encuentra las notas de una voz sintética y la lleva a las pedidas, con los dos métodos. */
void testTrackMode()
{
    // La3 y Do4 ligadas, y Mi4 tras una pausa.
    auto x = voice (1.2, [] (double t) { return hz (t < 0.6 ? 57 : 60); });
    x.resize (x.size() + (size_t) (0.2 * sr), 0.0f);
    const auto tail = steady (0.6, hz (64));
    x.insert (x.end(), tail.begin(), tail.end());
    const auto c = vc::track::analyse (x, sr, vc::Register::Media);
    const auto notes = vc::track::segment (c);
    check (notes.size() == 3 && notes[0].midi == 57 && notes[1].midi == 60 && notes[2].midi == 64
               && std::abs (notes[1].first * c.hop - 0.6) < 0.03 && std::abs (notes[2].first * c.hop - 1.4) < 0.03,
           "Pista: encuentra las tres notas y sus inicios");
    const auto curve = vc::track::shiftCurve (c, notes, [] (const vc::track::Note& n) { return (float) (n.midi == 57 ? 60 : n.midi == 60 ? 65 : 59); });
    for (auto method : { vc::track::Method::Psola, vc::track::Method::Hq })
    {
        const auto y = vc::track::render (x, sr, c, curve, { method });
        const auto out = vc::track::segment (vc::track::analyse (y, sr, vc::Register::Media));
        const juce::String name = method == vc::track::Method::Psola ? "PSOLA" : "HQ";
        check (y.size() == x.size() && out.size() == 3 && out[0].midi == 60 && out[1].midi == 65 && out[2].midi == 59, "Pista: " + name + " canta las notas pedidas");
        float rest = 0.0f;
        for (size_t i = (size_t) (1.27 * sr); i < (size_t) (1.33 * sr); ++i) rest = std::max (rest, std::abs (y[i]));
        check (rest < 0.001f, "Pista: " + name + " deja la pausa en silencio");
    }
    check (vc::track::segment (vc::track::analyse (std::vector<float> (4800, 0.0f), sr, vc::Register::Media)).empty(), "Pista: en silencio no hay notas");
    const auto none = vc::track::analyse (std::vector<float> (4800, 0.0f), sr, vc::Register::Media);
    check (vc::track::render (std::vector<float> (4800, 0.0f), sr, none, vc::track::shiftCurve (none, {}, [] (auto&) { return 0.0f; })).size() == 4800, "Pista: una pista vacía no rompe"_u);
}

/** Reproduce la canción desde `from` con `song` en la pista a partir de la muestra 0, como haría un DAW. */
juce::AudioBuffer<float> playSong (VocalChiefProcessor& p, FakeHead& head, const std::vector<float>& song, long long from, int n, int size = block)
{
    juce::AudioBuffer<float> out (2, n), buf (channelsFor (p), size);
    head.playing = true;
    juce::MidiBuffer midi;
    for (int pos = 0; pos < n;)
    {
        const int m = std::min (size, n - pos);
        buf.setSize (channelsFor (p), m, false, false, true);
        buf.clear();
        head.sample = from + pos;
        auto in = p.getBusBuffer (buf, true, 0);
        for (int i = 0; i < m; ++i)
            if (from + pos + i < (long long) song.size()) in.setSample (0, i, song[(size_t) (from + pos + i)]);
        p.processBlock (buf, midi);
        for (int c = 0; c < 2; ++c) out.copyFrom (c, pos, buf, c, 0, m);
        pos += m;
    }
    return out;
}

void stopSong (VocalChiefProcessor& p, FakeHead& head)
{
    head.playing = false;
    juce::AudioBuffer<float> buf (channelsFor (p), block);
    juce::MidiBuffer midi;
    for (int i = 0; i < 20; ++i) { buf.clear(); p.processBlock (buf, midi); }
}

/** Canción: 0,5 s de silencio, La3 (1 s), pausa (0,3 s), Do4 (1 s). */
std::vector<float> testSong (double rate = sr)
{
    std::vector<float> x ((size_t) (0.5 * rate), 0.0f);
    const auto a = steady (1.0, hz (57), rate), b = steady (1.0, hz (60), rate);
    x.insert (x.end(), a.begin(), a.end());
    x.insert (x.end(), (size_t) (0.3 * rate), 0.0f);
    x.insert (x.end(), b.begin(), b.end());
    x.insert (x.end(), (size_t) (0.2 * rate), 0.0f);
    return x;
}

/** Nota (MIDI, con decimales) que suena entre dos instantes del canal izquierdo. */
float noteIn (const juce::AudioBuffer<float>& b, double from, double to, double rate = sr)
{
    const std::vector<float> x (b.getReadPointer (0) + (int) (from * rate), b.getReadPointer (0) + (int) (to * rate));
    auto c = vc::track::analyse (x, rate, vc::Register::Grave);
    std::vector<float> v;
    for (float p : c.pitch) if (p > 0.0f) v.push_back (p);
    if (v.size() < c.pitch.size() / 2) return 0.0f;
    std::nth_element (v.begin(), v.begin() + (long) (v.size() / 2), v.end());
    return v[v.size() / 2];
}

std::unique_ptr<VocalChiefProcessor> makeTrack (FakeHead& head, double rate = sr)
{
    auto p = make (0, false, false, rate);
    p->setPlayHead (&head);
    set (*p, "mode", 1.0f);
    allModes (*p, vc::VoiceMode::Off);
    set (*p, "h1Mode", 1.0f); // intervalo fijo, 5ª arriba
    set (*p, "h1Semitones", 7.0f);
    return p;
}

float maxStep (const juce::AudioBuffer<float>& b)
{
    float m = 0.0f;
    for (int i = 1; i < b.getNumSamples(); ++i) m = std::max (m, std::abs (b.getSample (0, i) - b.getSample (0, i - 1)));
    return m;
}

void testTrackPlugin()
{
    using Status = vc::TrackMode::Status;
    const auto song = testSong();
    const int all = (int) song.size();
    FakeHead head;
    auto p = makeTrack (head);
    head.sample = 0;
    check (p->track.status() == Status::Empty && playSong (*p, head, song, 0, all).getMagnitude (0, all) < 1.0e-6f, "Pista vacía: silencio, sin la voz original"_u);
    stopSong (*p, head);

    p->track.arm();
    stopSong (*p, head);
    check (p->track.status() == Status::Armed, "Pista: armada, espera a que suene la canción"_u);
    const auto heard = playSong (*p, head, song, 0, all);
    check (p->track.status() == Status::Capturing && rms (heard.getReadPointer (0), all / 4, 9600) > 0.01f, "Pista: captura mientras suena y se oye la voz");
    stopSong (*p, head);
    check (p->track.waitUntilReady (patient (20000)) && p->track.overview() != nullptr && p->track.overview()->notes == 2, "Pista: al parar, analiza y encuentra las dos notas");

    const auto out = playSong (*p, head, song, 0, all);
    check (std::abs (noteIn (out, 0.7, 1.4) - 64.0f) < 0.15f && std::abs (noteIn (out, 2.0, 2.7) - 67.0f) < 0.15f, "Pista: canta la 5ª de cada nota en su sitio"_u);
    check (out.getMagnitude (0, (int) (0.45 * sr)) < 1.0e-3f && rms (out.getReadPointer (0), (int) (0.55 * sr), 4800) > 0.01f, "Pista: entra a tiempo");
    check (! p->track.mismatch(), "Pista: reconoce que la voz es la capturada");

    const auto half = playSong (*p, head, song, all / 2, all / 2, 333);
    float diff = 0.0f;
    for (int i = 2400; i < all / 2 - 1; ++i) diff = std::max (diff, std::abs (half.getSample (0, i) - out.getSample (0, all / 2 + i)));
    check (diff < 1.0e-5f, "Pista: desde la mitad y con otro bloque suena lo mismo");

    // Salto de cursor en plena nota, como un bucle del DAW.
    juce::AudioBuffer<float> loop (2, 48000);
    const auto a = playSong (*p, head, song, 30000, 24001), b = playSong (*p, head, song, 90000, 23999);
    for (int c = 0; c < 2; ++c) { loop.copyFrom (c, 0, a, c, 0, 24001); loop.copyFrom (c, 24001, b, c, 0, 23999); }
    check (maxStep (loop) < 1.3f * maxStep (out) + 0.003f, "Pista: saltar de sitio no hace clic (" + juce::String (maxStep (loop), 3) + " / " + juce::String (maxStep (out), 3) + ")");

    check (sanitized || privateMegabytes() < 100.0, "Pista: la captura devuelve la memoria que reservó ("_u + juce::String (privateMegabytes(), 0) + " MB)");
    set (*p, "trackLead", 1.0f);
    stopSong (*p, head);
    set (*p, "h1Mode", 0.0f);
    p->track.waitUntilReady (patient (20000));
    const auto lead = playSong (*p, head, song, 0, all);
    float leadDiff = 0.0f;
    for (int i = 4800; i < all; ++i) leadDiff = std::max (leadDiff, std::abs (lead.getSample (0, i) - song[(size_t) i]));
    check (leadDiff < 1.0e-5f, "Pista: con «incluir la voz original», pasa intacta"_u);
    set (*p, "trackLead", 0.0f);
    set (*p, "h1Mode", 1.0f);

    // Otra voz en la pista: se avisa.
    std::vector<float> other (song.size());
    for (size_t i = 0; i < other.size(); ++i) other[i] = 0.3f * (float) std::sin (0.031 * (double) i);
    playSong (*p, head, other, 0, all);
    check (p->track.mismatch(), "Pista: avisa si la pista ha cambiado");

    p->track.waitUntilReady (patient (20000));
    playSong (*p, head, song, 0, 9600);
    g_allocs = 0;
    p->track.arm();
    stopSong (*p, head);
    juce::Thread::sleep (300);
    juce::AudioBuffer<float> buf (channelsFor (*p), block);
    juce::MidiBuffer midi;
    head.playing = true;
    g_armed = true;
    for (int i = 0; i < 400; ++i) { buf.clear(); head.sample = i * block; p->processBlock (buf, midi); }
    g_armed = false;
    check (g_allocs.load() == 0, "Pista: capturar y reproducir no reserva memoria (" + juce::String (g_allocs.load()) + ")");
    p->track.stopCapture();
    p->track.waitUntilReady (patient (20000));
    check (p->track.problem() == vc::TrackMode::Problem::Silence && p->track.overview() != nullptr && p->track.overview()->notes == 2,
           "Pista: una captura en silencio avisa y no borra la anterior"_u);
    p->setPlayHead (nullptr);
}

void testTrackState()
{
    const auto song = testSong();
    const int all = (int) song.size();
    FakeHead head;
    auto p = makeTrack (head);
    p->track.arm();
    playSong (*p, head, song, 0, all);
    stopSong (*p, head);
    p->track.waitUntilReady (patient (20000));
    const auto before = playSong (*p, head, song, 0, all);
    stopSong (*p, head);
    juce::MemoryBlock saved;
    p->getStateInformation (saved);
    check (saved.getSize() < song.size() * 3, "Proyecto: la voz ocupa " + juce::String ((double) saved.getSize() / 1024.0, 0) + " KB (" + juce::String ((double) all / sr, 1) + " s)");

    // Abrir y exportar enseguida, sin dar tiempo a calcular.
    FakeHead head2;
    auto q = makeTrack (head2);
    set (*q, "h1Semitones", 0.0f);
    q->setStateInformation (saved.getData(), (int) saved.getSize());
    juce::MemoryBlock early;
    q->getStateInformation (early);
    check (early.getSize() > saved.getSize() / 2, "Proyecto: guardar justo después de abrir no pierde la voz"_u);
    q->setNonRealtime (true);
    const auto exported = playSong (*q, head2, song, 0, all);
    float diff = 0.0f;
    for (int i = 4800; i < all; ++i) diff = std::max (diff, std::abs (exported.getSample (0, i) - before.getSample (0, i)));
    check (diff < 0.01f && rms (exported.getReadPointer (0), all / 4, 9600) > 0.01f, "Proyecto: abrir y exportar enseguida da el mismo audio (diferencia " + juce::String (diff, 5) + ")");
    q->setNonRealtime (false);

    // El mismo proyecto a otra frecuencia de muestreo.
    q->setRateAndBufferSizeDetails (44100.0, block);
    q->prepareToPlay (44100.0, block);
    q->track.waitUntilReady (patient (20000));
    const auto low = playSong (*q, head2, testSong (44100.0), 0, (int) (3.0 * 44100.0));
    check (std::abs (noteIn (low, 0.7, 1.4, 44100.0) - 64.0f) < 0.15f && std::abs (noteIn (low, 2.0, 2.7, 44100.0) - 67.0f) < 0.15f, "Proyecto: a 44,1 kHz sigue en su nota y en su sitio");

    // Voz dañada, cortada o ausente.
    juce::MemoryBlock bad (saved);
    for (size_t i = bad.getSize() / 2; i < bad.getSize(); i += 7) bad[i] = (char) (i * 31);
    q->setStateInformation (bad.getData(), (int) bad.getSize());
    q->track.waitUntilReady (patient (20000));
    q->setStateInformation (saved.getData(), (int) saved.getSize() / 2);
    q->track.waitUntilReady (patient (20000));
    playSong (*q, head2, song, 0, 9600);
    check (true, "Proyecto: una voz dañada o cortada no rompe"_u);
    p->track.clear();
    p->track.waitUntilReady (patient (5000));
    juce::MemoryBlock empty;
    p->getStateInformation (empty);
    check (empty.getSize() < 20000 && p->track.overview() == nullptr, "Proyecto: al quitar la voz deja de guardarse");
    p->track.takeChanged();
    p->track.recover();
    p->track.waitUntilReady (patient (20000));
    juce::MemoryBlock again;
    p->getStateInformation (again);
    check (again.getSize() == saved.getSize() && p->track.overview() != nullptr && p->track.takeChanged() && ! p->track.canRecover(), "Proyecto: la voz quitada se recupera entera y se vuelve a guardar");
    bool kept = true;
    for (int i = 0; i < 40; ++i) // sin esperar, y en momentos distintos de la vuelta del hilo de trabajo
    {
        p->track.clear();
        if (i % 4 == 3) juce::Thread::yield();
        p->track.recover();
        if (i % 2) juce::Thread::sleep (i % 7);
        else       { p->track.waitUntilReady (patient (20000)); kept = kept && p->track.overview() != nullptr && p->track.overview()->notes == 2; }
    }
    p->track.clear();
    p->track.recover();
    p->track.clear();
    p->track.waitUntilReady (patient (20000));
    kept = kept && p->track.overview() == nullptr && p->track.canRecover(); // y si lo último es quitar, se quita
    p->track.recover();
    p->track.waitUntilReady (patient (20000));
    check (kept && p->track.overview() != nullptr && p->track.overview()->notes == 2 && p->track.status() == vc::TrackMode::Status::Ready, "Proyecto: quitar y recuperar seguido no pierde la voz");
    p->setStateInformation (saved.getData(), (int) saved.getSize());
    p->track.waitUntilReady (patient (20000));
    p->setStateInformation (empty.getData(), (int) empty.getSize());
    p->track.waitUntilReady (patient (5000));
    check (p->track.overview() == nullptr, "Proyecto: abrir uno sin voz quita la que había"_u);
    p->setPlayHead (nullptr);
    q->setPlayHead (nullptr);
}

/** Editor de notas (P3): retoques, deshacer, guardado y recálculo por frases. */
void testNoteEditing()
{
    using Track = vc::TrackMode;
    const auto song = testSong();
    const int all = (int) song.size();
    const std::vector<float> none;
    FakeHead head;
    auto p = makeTrack (head);
    p->track.arm();
    playSong (*p, head, song, 0, all);
    stopSong (*p, head);
    p->track.waitUntilReady (patient (20000));
    auto listen = [&] { p->track.waitUntilReady (patient (20000)); auto b = playSong (*p, head, none, 0, all); stopSong (*p, head); return b; };
    auto rmsAt = [] (const juce::AudioBuffer<float>& b, double t) { return rms (b.getReadPointer (0), (int) (t * sr), 14400); };
    auto same = [] (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b, double from, double to) {
        float d = 0.0f;
        for (int i = (int) (from * sr); i < (int) (to * sr); ++i) d = std::max (d, std::abs (a.getSample (0, i) - b.getSample (0, i)));
        return d;
    };
    const auto before = listen();
    const auto score = p->track.score();
    check (score != nullptr && p->track.notes()->size() == 2 && ! p->track.edited() && ! p->track.canUndo(), "Editor: parte de las dos notas detectadas, sin retoques");

    // Mover una nota de H1: solo cambia su frase.
    auto l = *p->track.notes();
    l[1].voice[0].note = 65;
    check (p->track.edit (l) && ! p->track.edit (l), "Editor: un cambio cuenta una vez");
    const auto moved = listen();
    check (std::abs (noteIn (moved, 2.0, 2.7) - 65.0f) < 0.15f, "Editor: la nota movida canta la nueva ("_u + juce::String (noteIn (moved, 2.0, 2.7), 2) + ")");
    check (same (before, moved, 0.1, 1.6) == 0.0f, "Editor: las demás frases quedan idénticas"_u);
    set (*p, "h1Semitones", 4.0f);
    const auto third = listen();
    check (std::abs (noteIn (third, 0.7, 1.4) - 61.0f) < 0.15f && std::abs (noteIn (third, 2.0, 2.7) - 65.0f) < 0.15f, "Editor: al cambiar el intervalo, la nota fijada a mano no se mueve");
    set (*p, "h1Semitones", 7.0f);
    listen();

    // Deshacer y rehacer.
    p->track.undo();
    const auto undone = listen();
    check (! p->track.edited() && std::abs (noteIn (undone, 2.0, 2.7) - 67.0f) < 0.15f && p->track.canRedo(), "Editor: deshacer vuelve a la propuesta");
    check (std::abs (rmsAt (undone, 2.2) / rmsAt (before, 2.2) - 1.0f) < 0.05f, "Editor: rehacer solo una frase deja el mismo nivel");
    p->track.redo();
    check (p->track.edited() && std::abs (noteIn (listen(), 2.0, 2.7) - 65.0f) < 0.15f, "Editor: rehacer");

    // Volumen, silencio y corrección de la nota cantada.
    l = *p->track.notes();
    l[0].voice[0].gain = -12.0f;
    l[1].voice[0].mute = true;
    p->track.edit (l);
    const auto quiet = listen();
    check (std::abs (juce::Decibels::gainToDecibels (rmsAt (quiet, 0.9) / rmsAt (before, 0.9)) + 12.0f) < 0.3f && rmsAt (quiet, 2.2) < 1.0e-5f, "Editor: volumen y silencio por nota");
    check (maxStep (quiet) < 1.3f * maxStep (before), "Editor: el volumen entra sin clics");
    l[0].voice[0] = {};
    l[1].voice[0] = {};
    l[0].sung.midi = 59;
    l[0].corrected = true;
    p->track.edit (l);
    check (std::abs (noteIn (listen(), 0.7, 1.4) - 66.0f) < 0.15f, "Editor: corregir la nota cantada mueve su armonía"_u);

    // Cortar una nota y mover solo la segunda mitad: pasa de una a otra sin salto.
    l = score->automatic;
    const int middle = (l[0].sung.first + l[0].sung.last) / 2;
    check (Track::cut (l, *score, 0, middle) && l.size() == 3 && l[0].sung.last + 1 == l[1].sung.first && l[1].sung.midi == 57 && ! Track::cut (l, *score, 0, l[0].sung.first + 1),
           "Editor: cortar da dos notas seguidas y no deja trozos ridículos"_u);
    l[1].voice[0].note = 66;
    p->track.edit (l);
    const auto split = listen();
    check (std::abs (noteIn (split, 0.6, 0.92) - 64.0f) < 0.15f && std::abs (noteIn (split, 1.08, 1.4) - 66.0f) < 0.15f && maxStep (split) < 1.4f * maxStep (before),
           "Editor: cada mitad canta la suya, sin clics");
    auto joined = l;
    check (Track::join (joined, *score, 0, 1) && joined.size() == 2 && joined[0].sung.first == score->automatic[0].sung.first && joined[0].sung.last == score->automatic[0].sung.last
               && ! Track::join (joined, *score, 1, 2), "Editor: unir devuelve la nota entera");

    // Guardar y abrir: justo después de abrir y con todo calculado.
    l[2].voice[0] = { 69, 0.5f, -3.0f, 2.0f, false };
    p->track.edit (l);
    listen();
    juce::MemoryBlock saved, early, later;
    p->getStateInformation (saved);
    FakeHead head2;
    auto q = makeTrack (head2);
    q->setStateInformation (saved.getData(), (int) saved.getSize());
    bool kept = true;
    for (int i = 0; i < 60; ++i) // en cualquier momento de la carga, guardar no pierde los retoques
    {
        q->getStateInformation (early);
        kept = kept && early.getSize() == saved.getSize();
        juce::Thread::sleep (3);
    }
    q->track.waitUntilReady (patient (20000));
    const auto back = q->track.notes();
    check (kept && back != nullptr && *back == *p->track.notes(), "Editor: el proyecto guarda los retoques y vuelven iguales");
    const auto reopened = playSong (*q, head2, none, 0, all);
    check (std::abs (noteIn (reopened, 2.0, 2.7) - 69.0f) < 0.2f && std::abs (noteIn (reopened, 1.08, 1.4) - 66.0f) < 0.15f, "Editor: al reabrir canta lo mismo");
    p->track.clear();
    p->track.recover();
    p->track.waitUntilReady (patient (20000));
    check (*p->track.notes() == *back, "Editor: «Recuperar voz» devuelve también los retoques"_u);
    q->track.edit (score->automatic);
    q->setStateInformation (saved.getData(), (int) saved.getSize());
    q->track.waitUntilReady (patient (20000));
    check (*q->track.notes() == *back, "Editor: volver a un estado con la misma voz recupera sus retoques");

    // Datos dañados en la zona de los retoques: se usa la propuesta.
    auto bad = saved;
    for (size_t i = bad.getSize() - 200; i < bad.getSize(); ++i) bad[i] = '\xff';
    q->setStateInformation (bad.getData(), (int) bad.getSize());
    q->track.waitUntilReady (patient (20000));
    check (q->track.notes() != nullptr && ! q->track.notes()->empty(), "Editor: unos retoques dañados no rompen el proyecto"_u);
    q->track.edit (l);
    q->track.arm();
    playSong (*q, head2, song, 0, all);
    stopSong (*q, head2);
    q->track.waitUntilReady (patient (20000));
    check (! q->track.edited() && ! q->track.canUndo() && q->track.notes()->size() == 2, "Editor: una captura nueva empieza sin retoques");

    // Ratón en la ventana: arrastrar una nota dos semitonos y deshacer con el teclado.
    {
        NoteEditor ed (q->track, [] { return 0.0; }, [] { return false; });
        ed.setSize (900, 540);
        ed.setLayer (1);
        ed.refresh();
        auto find = [&] (int note) { // busca la nota pulsando en la vista: devuelve dónde está
            for (int y = 60; y < 410; y += 5)
                for (int x = 70; x < 850; x += 10)
                {
                    const juce::Point<float> at ((float) x, (float) y);
                    auto source = juce::Desktop::getInstance().getMainMouseSource();
                    const auto now = juce::Time::getCurrentTime();
                    ed.mouseDown ({ source, at, juce::ModifierKeys::leftButtonModifier, 1, 0, 0, 0, 0, &ed, &ed, now, at, now, 1, false });
                    const juce::Point<float> to (at.x, at.y - 30.0f);
                    ed.mouseDrag ({ source, to, juce::ModifierKeys::leftButtonModifier, 1, 0, 0, 0, 0, &ed, &ed, now, at, now, 1, true });
                    ed.mouseUp ({ source, to, juce::ModifierKeys(), 1, 0, 0, 0, 0, &ed, &ed, now, at, now, 1, true });
                    if (q->track.edited()) return (*q->track.notes())[0].voice[0].note == note || (*q->track.notes())[1].voice[0].note == note + 3;
                }
            return false;
        };
        check (find (66), "Editor: arrastrar con el ratón mueve la nota dos semitonos"_u);
        ed.keyPressed (juce::KeyPress ('Z', juce::ModifierKeys::commandModifier, 0));
        check (! q->track.edited(), "Editor: Ctrl+Z la devuelve");
        ed.select ({ 0, 1 });
        ed.keyPressed (juce::KeyPress (juce::KeyPress::downKey));
        check ((*q->track.notes())[0].voice[0].note == 63 && (*q->track.notes())[1].voice[0].note == 66, "Editor: la flecha baja las notas elegidas");
        ed.keyPressed (juce::KeyPress (juce::KeyPress::upKey));
        check (! q->track.edited(), "Editor: de vuelta en su sitio, la nota deja de estar fijada");
    }
    p->setPlayHead (nullptr);
    q->setPlayHead (nullptr);
}

/** Mover y alargar notas (P4): dónde empieza y acaba cada una, qué queda igual y guardado. */
void testNoteTiming()
{
    using Track = vc::TrackMode;
    using Edge = vc::track::Timeline::Edge;
    const auto song = testSong();
    const int all = (int) song.size();
    const std::vector<float> none;
    FakeHead head;
    auto p = makeTrack (head);
    p->track.arm();
    playSong (*p, head, song, 0, all);
    stopSong (*p, head);
    p->track.waitUntilReady (patient (20000));
    auto listen = [&] (VocalChiefProcessor& who, FakeHead& h) { who.track.waitUntilReady (patient (20000)); auto b = playSong (who, h, none, 0, all); stopSong (who, h); return b; };
    auto level = [] (const juce::AudioBuffer<float>& b, double t) { return rms (b.getReadPointer (0), (int) (t * sr), 960); };
    auto edge = [&] (const juce::AudioBuffer<float>& b, double from, double to) { // primer instante en que cruza la mitad del nivel de la nota
        const float half = 0.5f * std::max (level (b, from), level (b, to));
        const bool up = level (b, from) < half;
        for (double t = from; t < to; t += 0.001) if ((level (b, t) > half) == up) return t;
        return -1.0;
    };
    const auto before = listen (*p, head);
    const auto score = p->track.score();
    const auto& a0 = score->automatic[0].sung;
    const auto& b0 = score->automatic[1].sung;
    const double hop = score->contour.hop, end0 = (a0.last + 1) * hop, start1 = b0.first * hop, end1 = (b0.last + 1) * hop;

    // Mover la segunda nota entera hacia atrás: la primera no cambia y la movida es la misma, desplazada.
    auto l = score->automatic;
    const double back = Track::moveTime (l, *score, { 1 }, 0, Edge::Both, -0.1);
    check (std::abs (back + 0.1) < 1.0e-6 && p->track.edit (l), "Tiempo: la nota se mueve lo pedido");
    const auto moved = listen (*p, head);
    const double was = edge (before, start1 - 0.12, start1 + 0.2), now = edge (moved, start1 - 0.22, start1 + 0.1);
    check (std::abs (now - was + 0.1) < 0.005, "Tiempo: la nota movida entra 100 ms antes ("_u + juce::String (1000.0 * (now - was), 1) + ")");
    float d = 0.0f;
    for (int i = 0; i < (int) ((end0 - 0.1) * sr); ++i) d = std::max (d, std::abs (moved.getSample (0, i) - before.getSample (0, i)));
    check (d == 0.0f, "Tiempo: la frase anterior queda idéntica"_u);
    check (std::abs (noteIn (moved, start1, start1 + 0.4) - 67.0f) < 0.1f && std::abs (level (moved, start1 + 0.2) / level (before, start1 + 0.3) - 1.0f) < 0.06f && maxStep (moved) < 1.3f * maxStep (before),
           "Tiempo: movida, conserva altura y nivel, sin clics");
    p->track.undo();
    check (! p->track.edited(), "Tiempo: mover es un paso de deshacer");
    listen (*p, head);

    // Acortar y alargar.
    for (const double change : { -0.25, 0.2 })
    {
        l = score->automatic;
        const double done = Track::moveTime (l, *score, { 0 }, 0, Edge::End, change);
        p->track.edit (l);
        const auto y = listen (*p, head);
        const double from = edge (before, end0 - 0.3, end0 + 0.15), to = edge (y, end0 + done - 0.15, end0 + done + 0.15);
        check (std::abs (done - change) < 0.0026 && std::abs (to - from - done) < 0.01 && std::abs (noteIn (y, a0.first * hop + 0.1, end0 + done - 0.1) - 64.0f) < 0.1f && maxStep (y) < 1.35f * maxStep (before),
               "Tiempo: nota "_u + (change < 0 ? "acortada" : "alargada") + " en su sitio, afinada y sin clics (" + juce::String (1000.0 * (to - from), 1) + " ms)");
    }

    // Límites: no se solapan, no salen de la voz y siguen siendo coherentes.
    l = score->automatic;
    const double most = Track::moveTime (l, *score, { 0 }, 0, Edge::End, 5.0);
    check (most > 0.0 && end0 + most < start1, "Tiempo: una nota no se come a la siguiente"_u);
    l = score->automatic;
    const double late = Track::moveTime (l, *score, { 1 }, 0, Edge::Both, 60.0);
    check (end1 + late <= all / sr + hop, "Tiempo: una nota no sale de lo capturado");

    // Notas ligadas: el borde es de las dos, y unir o cortar lo respeta.
    l = score->automatic;
    Track::cut (l, *score, 0, (a0.first + a0.last) / 2);
    l[1].voice[0].note = 66;
    const double tie = Track::moveTime (l, *score, { 1 }, 0, Edge::Start, 0.15);
    check (tie > 0.14 && l[0].voice[0].time.off == l[1].voice[0].time.on && l[1].voice[0].time.off == 0.0f && l[0].voice[1].time.off == 0.0f, "Tiempo: mover un paso ligado alarga una nota y acorta la otra, solo en esa voz");
    p->track.edit (l);
    const auto tied = listen (*p, head);
    const double mid = (a0.first + a0.last) / 2 * hop + tie;
    check (std::abs (noteIn (tied, mid - 0.25, mid - 0.06) - 64.0f) < 0.15f && std::abs (noteIn (tied, mid + 0.06, mid + 0.25) - 66.0f) < 0.15f && maxStep (tied) < 1.4f * maxStep (before),
           "Tiempo: el paso de nota suena donde se ha puesto");
    auto again = l;
    Track::resetTime (again, *score, { 1 }, 0);
    check (again[0].voice[0].time == vc::track::NoteTime() && again[1].voice[0].time == vc::track::NoteTime() && again[1].voice[0].note == 66, "Tiempo: restaurar el tiempo no toca lo demás"_u);

    // Guardar, abrir y datos imposibles.
    Track::moveTime (l, *score, { 2 }, -1, Edge::Both, -0.05);
    p->track.edit (l);
    const auto last = listen (*p, head);
    juce::MemoryBlock saved;
    p->getStateInformation (saved);
    FakeHead head2;
    auto q = makeTrack (head2);
    q->setStateInformation (saved.getData(), (int) saved.getSize());
    const auto reopened = listen (*q, head2);
    check (q->track.notes() != nullptr && *q->track.notes() == *p->track.notes(), "Tiempo: el proyecto guarda los tiempos y vuelven iguales");
    check (std::abs (edge (reopened, start1 - 0.17, start1 + 0.15) - edge (last, start1 - 0.17, start1 + 0.15)) < 0.004, "Tiempo: al reabrir, las entradas caen en el mismo sitio");
    l = score->automatic;
    l[0].voice[0].time = { -50.0f, 80.0f };
    l[1].voice[0].time = { -3.0f, -4.0f };
    q->track.edit (l);
    const auto odd = listen (*q, head2);
    const auto& t = *q->track.notes();
    check (odd.getMagnitude (0, all) < 1.5f && t[0].sung.first * hop + t[0].voice[0].time.on > -1.0e-4 && t[0].voice[0].time.off + end0 <= t[1].voice[0].time.on + start1 + 1.0e-4, "Tiempo: unos valores imposibles se corrigen");

    // Ratón y teclado.
    q->track.edit (score->automatic);
    {
        NoteEditor ed (q->track, [] { return 0.0; }, [] { return false; });
        ed.setSize (900, 540);
        ed.setLayer (1);
        ed.refresh();
        auto dragFrom = [&] (float x, float y, float dx) {
            auto source = juce::Desktop::getInstance().getMainMouseSource();
            const auto now2 = juce::Time::getCurrentTime();
            const juce::Point<float> at (x, y), to (x + dx, y);
            ed.mouseDown ({ source, at, juce::ModifierKeys::leftButtonModifier, 1, 0, 0, 0, 0, &ed, &ed, now2, at, now2, 1, false });
            ed.mouseDrag ({ source, to, juce::ModifierKeys::leftButtonModifier, 1, 0, 0, 0, 0, &ed, &ed, now2, at, now2, 1, true });
            ed.mouseUp ({ source, to, juce::ModifierKeys(), 1, 0, 0, 0, 0, &ed, &ed, now2, at, now2, 1, true });
        };
        vc::track::NoteTime whole, right;
        for (int y = 60; y < 410 && ! q->track.edited(); y += 5)
            for (int x = 70; x < 850 && ! q->track.edited(); x += 10) dragFrom ((float) x, (float) y, 9.0f);
        for (const auto& n : *q->track.notes()) if (! (n.voice[0].time == vc::track::NoteTime())) whole = n.voice[0].time;
        check (whole != vc::track::NoteTime() && (*q->track.notes())[0].voice[0].note == -1, "Tiempo: arrastrar a los lados mueve la nota sin cambiar su altura"_u);
        ed.keyPressed (juce::KeyPress ('Z', juce::ModifierKeys::commandModifier, 0));
        check (! q->track.edited(), "Tiempo: Ctrl+Z la devuelve");
        ed.select ({ 1 });
        ed.keyPressed (juce::KeyPress (juce::KeyPress::leftKey));
        const auto& n = (*q->track.notes())[1].voice[0].time;
        check (std::abs (n.on + 0.01f) < 1.0e-4f && std::abs (n.off + 0.01f) < 1.0e-4f, "Tiempo: la flecha izquierda adelanta la nota 10 ms");
    }
    p->setPlayHead (nullptr);
    q->setPlayHead (nullptr);
}

void testTrackFile()
{
    // Archivo estéreo a 44,1 kHz colocado en el segundo 2 de una canción a 48 kHz.
    const auto x = testSong (44100.0);
    const auto file = juce::File::createTempFile (".wav");
    {
        std::unique_ptr<juce::OutputStream> os = file.createOutputStream();
        juce::WavAudioFormat wav;
        auto w = wav.createWriterFor (os, juce::AudioFormatWriterOptions().withSampleRate (44100.0).withNumChannels (2).withBitsPerSample (24));
        const float* ch[2] = { x.data(), x.data() };
        w->writeFromFloatArrays (ch, 2, (int) x.size());
    }
    FakeHead head;
    auto p = makeTrack (head);
    p->track.loadFile (file, 2.0);
    const bool ready = p->track.waitUntilReady (patient (20000));
    const std::vector<float> none;
    const auto out = playSong (*p, head, none, 0, (int) (5.0 * sr));
    check (ready && std::abs (noteIn (out, 2.7, 3.4) - 64.0f) < 0.15f && std::abs (noteIn (out, 4.0, 4.7) - 67.0f) < 0.15f && out.getMagnitude (0, (int) (2.45 * sr)) < 1.0e-3f,
           "Archivo: se coloca en su segundo y canta la 5ª"_u);
    p->track.setStart (0.0);
    p->track.waitUntilReady (patient (20000));
    check (std::abs (noteIn (playSong (*p, head, none, 0, (int) (2.0 * sr)), 0.7, 1.4) - 64.0f) < 0.15f, "Archivo: «colocar en el cursor» lo mueve"_u);
    file.replaceWithText ("esto no es audio");
    p->track.loadFile (file, 0.0);
    p->track.waitUntilReady (patient (5000));
    check (p->track.problem() == vc::TrackMode::Problem::BadFile && p->track.overview() != nullptr, "Archivo: uno ilegible avisa y conserva la voz anterior");
    file.deleteFile();

    // Cuatro minutos: tiempo de cálculo, y cerrar a mitad no espera.
    std::vector<float> longSong;
    while (longSong.size() < (size_t) (240.0 * sr)) { const auto s = testSong(); longSong.insert (longSong.end(), s.begin(), s.end()); }
    allModes (*p, vc::VoiceMode::Diatonic);
    head.sample = 0;
    p->track.arm();
    playSong (*p, head, longSong, 0, (int) longSong.size(), 4096);
    stopSong (*p, head);
    auto t0 = juce::Time::getMillisecondCounterHiRes();
    p->track.waitUntilReady (longWait);
    const double first = (juce::Time::getMillisecondCounterHiRes() - t0) * 0.001;
    t0 = juce::Time::getMillisecondCounterHiRes();
    set (*p, "h1Degrees", (float) (5 - VocalChiefProcessor::firstDegree));
    p->track.waitUntilReady (longWait);
    const double again = (juce::Time::getMillisecondCounterHiRes() - t0) * 0.001;
    juce::MemoryBlock state;
    p->getStateInformation (state);
    check (sanitized || first < 60.0, "Canción de 4 min, 4 voces: lista en "_u + juce::String (first, 1) + " s; cambiar una voz, " + juce::String (again, 1) + " s; ocupa "
                             + juce::String ((double) state.getSize() / 1048576.0, 1) + " MB");
    auto edits = *p->track.notes();
    edits[edits.size() / 2].voice[0].note = 70;
    t0 = juce::Time::getMillisecondCounterHiRes();
    p->track.edit (edits);
    p->track.waitUntilReady (longWait);
    const double touch = (juce::Time::getMillisecondCounterHiRes() - t0) * 0.001;
    check (sanitized || touch < 3.0, "Canción de 4 min: retocar una nota tarda "_u + juce::String (touch, 2) + " s");
    set (*p, "key", 5.0f);
    juce::Thread::sleep (600);
    p->setPlayHead (nullptr);
    t0 = juce::Time::getMillisecondCounterHiRes();
    p.reset();
    const double closing = juce::Time::getMillisecondCounterHiRes() - t0;
    check (closing < 1000.0, "Cerrar el plugin a mitad del cálculo tarda "_u + juce::String (closing, 0) + " ms");
}

/** Un paquete /ml/key como los de MASTER LINK. */
bool sendKey (masterlink::Receiver& r, int mode, int root, int mask)
{
    juce::MemoryOutputStream m;
    auto text = [&] (const char* s) { m.writeString (s); while (m.getDataSize() % 4 != 0) m.writeByte (0); };
    text ("/ml/key");
    text (",iiiiis");
    for (int v : { 1, 7, mode, root, mask }) m.writeIntBigEndian (v);
    text ("x");
    return r.handle (static_cast<const char*> (m.getData()), m.getDataSize());
}

/** La afinación del proyecto: su La4 en Hz. */
bool sendTuning (masterlink::Receiver& r, float a4)
{
    juce::MemoryOutputStream m;
    auto text = [&] (const char* s) { m.writeString (s); while (m.getDataSize() % 4 != 0) m.writeByte (0); };
    text ("/ml/tuning");
    text (",iifs");
    m.writeIntBigEndian (1);
    m.writeIntBigEndian (7);
    m.writeFloatBigEndian (a4);
    text ("x");
    return r.handle (static_cast<const char*> (m.getData()), m.getDataSize());
}

/** Un acorde de MASTER LINK que vale desde el pulso 0. */
void sendChord (masterlink::Receiver& r, int revision, int root, int mask)
{
    juce::MemoryOutputStream a, b;
    auto text = [] (juce::MemoryOutputStream& m, const char* s) { m.writeString (s); while (m.getDataSize() % 4 != 0) m.writeByte (0); };
    text (a, "/ml/pattern");
    text (a, ",iiiiiiiiiis");
    for (int v : { 1, 7, revision, 0, 1, 0, 0, mask, root, root }) a.writeIntBigEndian (v);
    text (a, "x");
    text (b, "/ml/play");
    text (b, ",iiiiiiis");
    for (int v : { 1, 7, 0, revision, 0, 0, 0 }) b.writeIntBigEndian (v);
    text (b, "Teclas");
    r.handle (static_cast<const char*> (a.getData()), a.getDataSize());
    r.handle (static_cast<const char*> (b.getData()), b.getDataSize());
}

/** Acordes de Live: la especie del intervalo la elige el acorde; sin él, la escala. */
void testLiveChords()
{
    const auto bits = [] (std::initializer_list<int> pcs) { int m = 0; for (int p : pcs) m |= 1 << p; return m; };
    const auto dom = vc::harmony::chordFrom (2, 6, (vc::harmony::PcMask) bits ({ 2, 6, 9, 0 }));
    check (dom.family() == vc::harmony::ChordFamily::Dominant && dom.bass == 6 && dom.tones() == bits ({ 2, 6, 9, 0 }), "Acordes de Live: Re7/Fa# llega entero");
    check (vc::harmony::chordFrom (11, 11, (vc::harmony::PcMask) bits ({ 11, 2, 5, 8 })).family() == vc::harmony::ChordFamily::Dim, "Acordes de Live: Si disminuido");
    check (! vc::harmony::chordFrom (-1, 0, 7).valid(), "Acordes de Live: un grupo sin nombre no es un acorde");

    FakeHead head;
    head.playing = true;
    const auto la3 = steady (1.0, hz (57));
    auto p = make (15);
    p->setPlayHead (&head);
    set (*p, "natural", 0.0f);
    set (*p, "outputMode", 1);
    sendChord (*p->link, 1, 9, bits ({ 9, 1, 4 }));
    checkVoices (*p, run (*p, la3, { block }), { 64, 60, 52, 45 }, "Acordes de Live: sin pedirlos no cambia nada");
    set (*p, "chords", (float) (int) vc::ChordSource::Live);
    sendChord (*p->link, 1, 9, bits ({ 9, 1, 4 }));
    checkVoices (*p, run (*p, la3, { block }), { 64, 61, 52, 45 }, "Acordes de Live: La mayor en Do mayor, la 3\u00aa sube a Do#4"_u);
    sendChord (*p->link, 2, 5, bits ({ 5, 9, 0 }));
    checkVoices (*p, run (*p, la3, { block }), { 64, 60, 52, 45 }, "Acordes de Live: con Fa mayor, la 3\u00aa es Do4"_u);
    sendChord (*p->link, 3, 9, bits ({ 9, 1, 4 }));
    head.playing = false;
    checkVoices (*p, run (*p, la3, { block }), { 64, 60, 52, 45 }, "Acordes de Live: con la canci\u00f3n parada, la escala"_u);
    p->setPlayHead (nullptr);
}

//==============================================================================
/** Piezas de la Etapa 6, sin plugin: nombres, acordes tocados, texto, tempo. */
void testHarmonyCore()
{
    using namespace vc::harmony;
    const auto parse = [] (const char* s) { Chord c; return parseChord (s, c) ? c : Chord {}; };
    int wrong = 0, tried = 0;
    juce::String first;
    const auto same = [&] (const Chord& got, const Chord& want, const std::string& what) {
        ++tried;
        if (got == want) return;
        if (wrong++ == 0) first = " (" + juce::String (what) + " -> " + juce::String (chordName (got)) + ")";
    };
    static const char* kinds[] = { "", "m", "7", "maj7", "m7", "dim", "aug", "sus4", "sus2", "m7b5", "dim7", "6", "m6", "add9", "9", "maj9", "m9", "7sus4", "mMaj7", "5", "7b9", "7#9" };
    for (int root = 0; root < 12; ++root)
        for (const auto* k : kinds)
        {
            const auto c = parse ((std::string (pcName (root)) + k).c_str());
            same (identify ((PcMask) (c.tones() | c.writtenTensions()), root), c, std::string (pcName (root)) + k);
        }
    check (wrong == 0, "Acordes tocados: 22 tipos en las 12 ra\u00edces, "_u + juce::String (tried - wrong) + "/" + juce::String (tried) + first);

    wrong = tried = 0;
    first = {};
    for (int root = 0; root < 12; ++root)
        for (const auto* k : { "", "m", "7", "maj7", "m7", "dim" })
        {
            const auto c = parse ((std::string (pcName (root)) + k).c_str());
            for (int pc = 0; pc < 12; ++pc)
                if (has (c.tones(), pc) && ! (k == std::string ("m7") && pc == pcOf (root + 3))) // Lam7/Do es Do6: las mismas notas
                {
                    auto w = c;
                    w.bass = pc;
                    same (identify (c.tones(), pc), w, chordName (w));
                }
        }
    check (wrong == 0, "Acordes tocados: inversiones, " + juce::String (tried - wrong) + "/" + juce::String (tried) + first);
    check (! identify (bit (0) | bit (4), 0).valid() && ! identify (bit (5), 5).valid(), "Acordes tocados: una o dos notas sueltas no son un acorde");

    wrong = tried = 0;
    first = {};
    for (int m = 1; m < 4096; ++m)
        for (int bass = 0; bass < 12; ++bass)
            if (const auto c = identify ((PcMask) m, bass); has ((PcMask) m, bass) && c.valid() && (c.tensions & (bit (4) | bit (7) | bit (10) | bit (11))) == 0)
                same (parse (chordName (c).c_str()), c, chordName (c));
    check (tried > 1000 && wrong == 0, "Nombres de acorde: se vuelven a leer igual, " + juce::String (tried - wrong) + "/" + juce::String (tried) + first);

    const auto text = [] (const Progression& p) {
        juce::String s;
        for (const auto& c : p.chords) s << juce::String (chordName (c.chord)) << "@" << juce::String (c.from) << "-" << juce::String (c.to) << " ";
        return s + "= " + juce::String (p.length);
    };
    const auto reads = [&] (const char* what, double bar, const juce::String& want) {
        const auto got = text (parseProgression (what, bar));
        check (got == want, "Progresi\u00f3n \u00ab"_u + juce::String::fromUTF8 (what).replace ("\n", "/") + "\u00bb: "_u + got);
    };
    reads ("Am F C G", 4, "Am@0-4 F@4-8 C@8-12 G@12-16 = 16");
    reads ("Lam7/Sol | Fa Sol7 | Do:3 Rem |\n% | - ", 4, "Am7/G@0-4 F@4-6 G7@6-8 C@8-11 Dm@11-12 C@12-15 Dm@15-16 = 20");
    reads ("| Bb | Eb/G F# |", 3, "Bb@0-3 Eb/G@3-4.5 F#@4.5-6 = 6");
    check (parseProgression ("Am | Fa Hola", 4).wrong == "Hola" && parseProgression ("C:0", 4).wrong == "C:0" && ! parseProgression ("", 4).valid(), "Progresi\u00f3n: dice qu\u00e9 no entiende"_u);
    const auto loop = parseProgression ("Am F", 4);
    check (*loop.at (13.0, 4.0, true) == parse ("Am") && loop.at (13.0, 4.0, false) == nullptr && loop.at (1.0, 4.0, true) == nullptr, "Progresi\u00f3n: empieza en su comp\u00e1s y se repite o no"_u);
    const auto original = parseProgression ("Am | F G | C:3 G7 | Dm", 4);
    const auto again = parseProgression (writeProgression (original.chords, 4, 0, 4), 4);
    check (again.valid() && again.chords == original.chords, "Progresi\u00f3n: escribir unos tramos y volver a leerlos da lo mismo"_u);

    std::vector<ChordSpan> spans;
    overwrite (spans, 0, 8, parse ("Am"));
    overwrite (spans, 2, 4, parse ("F"));
    overwrite (spans, 3, 5, {});
    overwrite (spans, 5, 6, parse ("Am"));
    check (spans.size() == 3 && spans[0].to == 2 && spans[1].to == 3 && spans[2].from == 5 && spans[2].to == 8, "Tramos: lo nuevo sustituye solo su sitio");

    // Tempo que sube de 90 a 150 en 30 s.
    TempoMap t;
    const auto beat = [] (double s) { return s < 10 ? 1.5 * s : s < 40 ? 1.5 * s + (s - 10) * (s - 10) / 60.0 : 1.5 * s + 15 + (s - 40); };
    for (double s = 0; s < 60; s += 0.1) t.learn (s, beat (s), s + 0.1, beat (s + 0.1));
    TempoMap u;
    u.restore (t.essential());
    double worst = 0;
    for (double s = 0; s < 60; s += 0.37) worst = std::max ({ worst, std::abs (t.secondsAt (beat (s)) - s), std::abs (u.secondsAt (beat (s)) - s), std::abs (t.beatAt (s) - beat (s)) });
    check (worst < 0.004, "Tempo variable: error m\u00e1ximo "_u + juce::String (1000 * worst, 2) + " ms, con " + juce::String ((int) t.essential().size()) + " puntos guardados");
    t.learn (20, 40, 21, 42);
    check (std::abs (t.beatAt (25) - 50) < 1.0e-6, "Tempo: si cambia, se olvida el anterior");

    // Un acorde rasgueado y otro que se suelta nota a nota.
    std::vector<PlayedNote> notes;
    for (int i = 0; i < 4; ++i) notes.push_back ({ 0.02 * i, 1.5 - 0.1 * i, std::array { 45, 60, 64, 69 }[(size_t) i], 1 });
    for (int i = 0; i < 3; ++i) notes.push_back ({ 4.0, 1.0 + 0.3 * i, std::array { 53, 57, 60 }[(size_t) i], 1 });
    const auto kept = chordsOf (notes, 0.5, true, 100), pressed = chordsOf (notes, 0.5, false, 100);
    check (kept.size() == 2 && kept[0].chord == parse ("Am") && kept[0].from == 0.0 && std::abs (kept[0].to - 4) < 1.0e-9 && kept[1].chord == parse ("F") && kept[1].to == 100, "Acordes por MIDI: rasgueado y suelto nota a nota, dos acordes");
    check (pressed.size() == 2 && std::abs (pressed[0].to - 1.5) < 0.01 && std::abs (pressed[1].to - 5.6) < 0.01, "Acordes por MIDI: sin mantener, duran lo pulsado");
    const auto top = melodyOf (notes, 0, 0), second = melodyOf (notes, 0, 1);
    check (top.back().note == 60 && second.back().note == 57 && melodyOf (notes, 2, 0).empty(), "Melod\u00eda por MIDI: reparto por altura y por canal"_u);
}

juce::MidiBuffer chordMidi (std::initializer_list<int> notes, int at, int length, int channel = 1)
{
    juce::MidiBuffer m;
    for (int n : notes)
    {
        m.addEvent (juce::MidiMessage::noteOn (channel, n, (juce::uint8) 100), at);
        m.addEvent (juce::MidiMessage::noteOff (channel, n), at + length);
    }
    return m;
}

/** Piano sencillo: cada nota, seis arm\u00f3nicos que se apagan. */
std::vector<float> piano (const std::vector<std::pair<double, std::vector<int>>>& chords, double seconds)
{
    std::vector<float> x ((size_t) (seconds * sr), 0.0f);
    for (size_t c = 0; c < chords.size(); ++c)
    {
        const double end = c + 1 < chords.size() ? chords[c + 1].first : seconds;
        for (int n : chords[c].second)
            for (int h = 1; h <= 6; ++h)
                for (size_t i = (size_t) (chords[c].first * sr); i < (size_t) (end * sr); ++i)
                {
                    const double t = (double) i / sr - chords[c].first;
                    x[i] += (float) (0.05 / h * std::exp (-1.2 * t) * std::min (1.0, t * 200) * std::sin (juce::MathConstants<double>::twoPi * h * hz (n) * t));
                }
    }
    return x;
}

/** Fuentes de armon\u00eda en LIVE. */
void testHarmonyLive()
{
    using vc::ChordSource;
    FakeHead head;
    head.song = head.playing = true;
    const auto la3 = steady (1.0, hz (57));
    auto p = make (15);
    p->setPlayHead (&head);
    set (*p, "natural", 0.0f);
    set (*p, "outputMode", 1);
    // Con La mayor, la 3\u00aa de La sube a Do#; con Fa mayor es Do.
    const auto major = chordMidi ({ 45, 57, 61, 64 }, 0, 9600);
    checkVoices (*p, run (*p, la3, { block }, major), { 64, 60, 52, 45 }, "Acordes por MIDI: sin pedirlos no cambia nada");
    set (*p, "chords", (float) (int) ChordSource::Midi);
    checkVoices (*p, run (*p, la3, { block }, major), { 64, 61, 52, 45 }, "Acordes por MIDI: La mayor, la 3\u00aa sube a Do#4 y se mantiene"_u);
    check (p->chordName() == "A" && p->telemetry.chordFrom.load() == (int) ChordSource::Midi, "Acordes por MIDI: la ventana dice qu\u00e9 acorde y de d\u00f3nde"_u);
    set (*p, "chordLatch", 0.0f);
    checkVoices (*p, run (*p, la3, { block }, major), { 64, 60, 52, 45 }, "Acordes por MIDI: sin mantener, al soltar vuelve la escala");

    p->harmony.setText ("F | A");
    set (*p, "chords", (float) (int) ChordSource::Written);
    head.sample = (long long) (2.0 * sr); // pulso 4: segundo comp\u00e1s
    checkVoices (*p, run (*p, la3, { block }), { 64, 61, 52, 45 }, "Acordes escritos: segundo comp\u00e1s, La mayor"_u);
    head.sample = (long long) (4.0 * sr);
    checkVoices (*p, run (*p, la3, { block }), { 64, 60, 52, 45 }, "Acordes escritos: al repetir vuelve Fa mayor");
    p->harmony.setLoop (false);
    head.sample = (long long) (6.0 * sr);
    run (*p, la3, { block });
    check (p->telemetry.chordFrom.load() == 0, "Acordes escritos: sin repetir, al acabar manda la escala");

    // El mejor disponible: el MIDI gana a lo escrito, y al soltarlo se vuelve a lo escrito.
    set (*p, "chords", (float) (int) ChordSource::Best);
    p->harmony.setText ("F");
    p->harmony.setLoop (true);
    checkVoices (*p, run (*p, la3, { block }, chordMidi ({ 45, 57, 61, 64 }, 0, 96000)), { 64, 61, 52, 45 }, "El mejor disponible: el MIDI manda sobre lo escrito");
    run (*p, la3, { block }, [] { juce::MidiBuffer m; m.addEvent (juce::MidiMessage::allNotesOff (1), 0); return m; }());
    check (p->telemetry.chordFrom.load() == (int) ChordSource::Written && p->chordName() == "F", "El mejor disponible: sin MIDI, vuelve a lo escrito");

    // Un canal por voz: la nota de H1 no cuenta como acorde.
    set (*p, "chords", (float) (int) ChordSource::Midi);
    set (*p, "midiMode", 0.0f);
    set (*p, "h1Mode", 3.0f);
    auto both = chordMidi ({ 45, 57, 61, 64 }, 0, 96000, 5);
    both.addEvents (chordMidi ({ 62 }, 0, 96000, 1), 0, -1, 0);
    checkVoices (*p, run (*p, la3, { block }, both), { 62, 61, 52, 45 }, "MIDI: melod\u00eda por el canal 1 y acordes por el 5, a la vez"_u);
    p->setPlayHead (nullptr);

    // De o\u00eddo, por la entrada lateral.
    p = make (15, true);
    head.sample = 0;
    p->setPlayHead (&head);
    set (*p, "natural", 0.0f);
    set (*p, "outputMode", 1);
    set (*p, "chords", (float) (int) ChordSource::Heard);
    const auto band = piano ({ { 0.0, { 45, 57, 61, 64 } } }, 2.0), sung = steady (2.0, hz (57));
    juce::AudioBuffer<float> buf (channelsFor (*p), block);
    for (int pos = 0; pos + block <= (int) band.size(); pos += block)
    {
        buf.clear();
        head.sample = pos;
        p->getBusBuffer (buf, true, 0).copyFrom (0, 0, sung.data() + pos, block);
        for (int c = 0; c < 2; ++c) p->getBusBuffer (buf, true, 1).copyFrom (c, 0, band.data() + pos, block);
        juce::MidiBuffer none;
        p->processBlock (buf, none);
    }
    check (p->chordName() == "A" && p->telemetry.voiceNote[1].load() == 61, "Acordes de o\u00eddo: La mayor por la entrada lateral, la 3\u00aa es Do#4 ("_u + p->chordName() + ", " + juce::String (juce::roundToInt (100 * p->telemetry.heardConfidence.load())) + " %)");
    p->setPlayHead (nullptr);
}

/** Reproduce con MIDI y entrada lateral. */
juce::AudioBuffer<float> playWith (VocalChiefProcessor& p, FakeHead& head, const std::vector<float>& song, const juce::MidiBuffer& midi, const std::vector<float>& side = {})
{
    juce::AudioBuffer<float> out (2, (int) song.size()), buf (channelsFor (p), block);
    head.playing = true;
    for (int pos = 0; pos + block <= (int) song.size(); pos += block)
    {
        buf.clear();
        head.sample = pos;
        p.getBusBuffer (buf, true, 0).copyFrom (0, 0, song.data() + pos, block);
        if (! side.empty())
            for (int c = 0; c < 2; ++c) p.getBusBuffer (buf, true, 1).copyFrom (c, 0, side.data() + pos, block);
        juce::MidiBuffer m;
        m.addEvents (midi, pos, block, -pos);
        p.processBlock (buf, m);
        for (int c = 0; c < 2; ++c) out.copyFrom (c, pos, buf, c, 0, block);
    }
    out.clear ((int) song.size() / block * block, (int) song.size() % block);
    stopSong (p, head);
    p.updateHarmony();
    p.updateHarmony();
    return out;
}

/** Fuentes de armon\u00eda en Pista. La canci\u00f3n va a 120: el comp\u00e1s dura 2 s. */
void testHarmonyTrack()
{
    using vc::ChordSource;
    FakeHead head;
    head.song = true;
    // Una sola nota, La3, de 0,5 a 3,5 s: el segundo comp\u00e1s empieza a mitad.
    std::vector<float> song ((size_t) (4.0 * sr), 0.0f);
    const auto la3 = steady (3.0, hz (57));
    std::copy (la3.begin(), la3.end(), song.begin() + (long) (0.5 * sr));
    auto p = makeTrack (head);
    set (*p, "h1Mode", 2.0f);
    set (*p, "h1Degrees", (float) (2 - VocalChiefProcessor::firstDegree)); // 3\u00aa arriba
    p->track.arm();
    playWith (*p, head, song, {});
    auto hear = [&] {
        p->updateHarmony();
        const bool ready = p->track.waitUntilReady (patient (20000));
        const auto out = playWith (*p, head, song, {});
        const float a = noteIn (out, 0.7, 1.8), b = noteIn (out, 2.2, 3.3);
        return ready ? juce::String (juce::roundToInt (a * 5) * 0.2, 1) + " " + juce::String (juce::roundToInt (b * 5) * 0.2, 1) : juce::String ("sin acabar");
    };
    auto got = hear();
    check (got == "60.0 60.0", "Pista sin acordes: la 3\u00aa sigue la escala, "_u + got);
    const auto plain = playWith (*p, head, song, {});

    p->harmony.setText ("F | A");
    set (*p, "chords", (float) (int) ChordSource::Written);
    got = hear();
    check (got == "60.0 61.0", "Pista con Fa | La: la nota larga cambia con el acorde, " + got);
    const auto changed = playWith (*p, head, song, {});
    check (maxStep (changed) < 1.3f * maxStep (plain) + 0.003f, "Pista con acordes: el cambio a mitad de nota no hace clic (" + juce::String (maxStep (changed), 3) + " / " + juce::String (maxStep (plain), 3) + ")");
    const auto settings = p->track.settings();
    const auto list = *p->track.notes();
    const auto parts = vc::TrackMode::pieces (settings, *p->track.score(), 0, list[0]);
    check (list.size() == 1 && parts.size() == 2 && std::abs (parts[1].first * p->track.score()->contour.hop - 2.0) < 0.01, "Pista con acordes: el corte cae en el comp\u00e1s"_u);

    juce::MemoryBlock saved;
    p->getStateInformation (saved);
    auto edited = list;
    edited[0].voice[0].note = 64;
    p->track.edit (edited);
    got = hear();
    check (got == "64.0 64.0", "Pista con acordes: la nota corregida a mano manda, " + got);
    p->track.undo();
    set (*p, "chords", 0.0f);
    got = hear();
    check (got == "60.0 60.0", "Pista: al quitar los acordes vuelve la escala, " + got);

    // Proyecto guardado, abierto en otro plugin.
    p->setPlayHead (nullptr);
    p = makeTrack (head);
    p->setStateInformation (saved.getData(), (int) saved.getSize());
    got = hear();
    check (got == "60.0 61.0" && p->harmony.text() == "F | A", "Pista con acordes: al abrir el proyecto suena igual, " + got);

    // Melod\u00eda por MIDI: Mi4 hasta 1,5 s, silencio y Sol4 de 2 a 3,6 s.
    set (*p, "h1Mode", 3.0f);
    auto tune = chordMidi ({ 64 }, 0, (int) (1.5 * sr));
    tune.addEvents (chordMidi ({ 67 }, (int) (2.0 * sr), (int) (1.6 * sr)), 0, -1, 0);
    p->updateHarmony();
    p->track.waitUntilReady (patient (20000));
    check (playWith (*p, head, song, tune).getMagnitude (0, (int) song.size()) < 1.0e-4f, "Pista, voz por MIDI: la primera vez solo escucha");
    got = hear();
    check (got == "64.0 67.0", "Pista, voz por MIDI: canta la melod\u00eda tocada, "_u + got);
    const auto sings = playWith (*p, head, song, {});
    check (rms (sings.getReadPointer (0), (int) (1.6 * sr), (int) (0.3 * sr)) < 1.0e-4f && rms (sings.getReadPointer (0), (int) (1.0 * sr), 4800) > 0.01f, "Pista, voz por MIDI: calla donde no hay nota");
    p->track.waitUntilReady (patient (20000));
    p->setNonRealtime (true);
    playWith (*p, head, song, chordMidi ({ 60 }, 0, (int) (3.0 * sr)));
    p->setNonRealtime (false);
    got = hear();
    check (got == "64.0 67.0", "Pista, voz por MIDI: exportar no cambia lo aprendido, " + got);
    playWith (*p, head, song, chordMidi ({ 62 }, 0, (int) (3.8 * sr)));
    got = hear();
    check (got == "62.0 62.0", "Pista, voz por MIDI: otra pasada sustituye a la anterior, " + got);
    p->harmony.forget();
    p->updateHarmony();
    p->track.waitUntilReady (patient (20000));
    check (playWith (*p, head, song, {}).getMagnitude (0, (int) song.size()) < 1.0e-4f, "Pista, voz por MIDI: al borrar lo recibido, calla");

    // Archivo MIDI, y de ah\u00ed a texto.
    juce::MidiMessageSequence s;
    for (const auto& [notes, at] : std::initializer_list<std::pair<std::array<int, 3>, int>> { { { 53, 57, 60 }, 0 }, { { 57, 61, 64 }, 4 } })
        for (int n : notes)
        {
            s.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) 90), at * 960.0);
            s.addEvent (juce::MidiMessage::noteOff (1, n), (at + 3.9) * 960.0);
        }
    juce::MidiFile mf;
    mf.setTicksPerQuarterNote (960);
    mf.addTrack (s);
    juce::TemporaryFile temp (".mid");
    {
        juce::FileOutputStream os (temp.getFile());
        mf.writeTo (os);
    }
    set (*p, "h1Mode", 2.0f);
    set (*p, "chords", (float) (int) ChordSource::Midi);
    check (p->harmony.importMidi (temp.getFile(), 0.0), "Archivo MIDI: se lee");
    got = hear();
    check (got == "60.0 61.0", "Archivo MIDI con Fa y La: la 3\u00aa los sigue, "_u + got);
    check (p->harmony.writeReceived() && p->harmony.text() == "F | A" && p->harmony.start() == 1, "Escribir lo recibido: " + p->harmony.text());
    p->setPlayHead (nullptr);

    // De o\u00eddo en Pista.
    {
        auto layout = makeTrack (head)->getBusesLayout();
        p = makeTrack (head);
        layout.inputBuses.getReference (1) = juce::AudioChannelSet::stereo();
        p->setBusesLayout (layout);
        p->prepareToPlay (sr, block);
    }
    set (*p, "h1Mode", 2.0f);
    set (*p, "h1Degrees", (float) (2 - VocalChiefProcessor::firstDegree));
    set (*p, "chords", (float) (int) ChordSource::Heard);
    p->track.arm();
    const auto band = piano ({ { 0.0, { 41, 53, 57, 60 } }, { 2.0, { 45, 57, 61, 64 } } }, 4.0);
    playWith (*p, head, song, {}, band);
    got = hear();
    const auto heardSpans = p->harmony.view (0.0, 8.0).heard;
    juce::String spans;
    for (const auto& c : heardSpans) spans << juce::String (vc::harmony::chordName (c.chord)) << "@" << juce::String (c.from, 2) << " ";
    check (got == "60.0 61.0" && heardSpans.size() == 2 && std::abs (heardSpans[1].from - 4.0) < 0.3, "Pista de o\u00eddo: Fa y La por la entrada lateral, "_u + got + " \u00b7 "_u + spans);
    p->setPlayHead (nullptr);
    {
        auto q = make (0);
        check (! q->findKey(), "Buscar tonalidad: sin datos no propone nada");
        juce::String found;
        for (const auto* t : { "Bm | G | D | A", "Eb | Cm | Ab | Bb7 | Eb", "Em C | G D | Am B7 | Em" })
        {
            q->harmony.setText (t);
            q->findKey();
            found << (int) q->state.getRawParameterValue ("key")->load() << (q->state.getRawParameterValue ("scale")->load() > 0.5f ? "m " : " ");
        }
        check (found == "2 3 4m " || found == "11m 3 4m ", "Buscar tonalidad: Re (o su relativa Sim), Mib y Mim: " + found);
    }

    // Un proyecto de la 0.10, con su interruptor.
    p = make (15);
    p->getStateInformation (saved);
    auto xml = juce::AudioProcessor::getXmlFromBinary (saved.getData(), (int) saved.getSize());
    if (auto* c = xml->getChildByAttribute ("id", "chords")) c->setAttribute ("id", "chordsFromLive"), c->setAttribute ("value", 1.0);
    if (auto* c = xml->getChildByName ("HARMONY")) xml->removeChildElement (c, true);
    saved.reset();
    juce::AudioProcessor::copyXmlToBinary (*xml, saved);
    p = make (15);
    p->harmony.setText ("C");
    p->setStateInformation (saved.getData(), (int) saved.getSize());
    check (p->chordSource() == ChordSource::Live && p->harmony.text().isEmpty(), "Proyecto de la 0.10: \u00abAcordes de Live\u00bb sigue encendido y nada se hereda"_u);
}

/** Tonalidad de Live a través de MASTER LINK. Los paquetes se entregan al receptor sin pasar por la red. */
void testMasterLink()
{
    using Live = VocalChiefProcessor::LiveKey;
    constexpr int major = 0b101010110101, minor = 0b010110101101, harmonic = 0b100110101101, pentaMinor = 0b010010101001;
    const auto la3 = steady (1.0, hz (57));
    auto p = make (15);
    set (*p, "natural", 0.0f);
    set (*p, "outputMode", 1);
    check (p->liveKeyStatus() == Live::Off && sendKey (*p->link, 1, 9, major), "MASTER LINK: llega la escala");
    checkVoices (*p, run (*p, la3, { block }), { 64, 60, 52, 45 }, "MASTER LINK: sin pedirla, manda la elegida a mano (Do mayor)");
    set (*p, "keyFromLive", 1.0f);
    sendKey (*p->link, 1, 9, major);
    checkVoices (*p, run (*p, la3, { block }), { 64, 61, 52, 45 }, "MASTER LINK: La mayor de Live, la 3\u00aa es Do#4"_u);
    sendKey (*p->link, 1, 9, minor);
    checkVoices (*p, run (*p, la3, { block }), { 64, 60, 52, 45 }, "MASTER LINK: Live pasa a La menor, la 3\u00aa es Do4"_u);
    sendKey (*p->link, 0, 9, major);
    check (p->liveKeyStatus() == Live::ScaleModeOff && p->scaleInUse() == vc::harmony::Scale::major (0), "MASTER LINK: con la escala de Live apagada, la elegida a mano");
    const auto h = VocalChiefProcessor::scaleFromLive (9, harmonic);
    check (h.contains (8) && ! h.contains (7) && h.contains (0), "MASTER LINK: la menor arm\u00f3nica llega con su sensible"_u);
    check (VocalChiefProcessor::scaleFromLive (9, pentaMinor) == vc::harmony::Scale::naturalMinor (9), "MASTER LINK: la pentat\u00f3nica menor usa la menor"_u);

    juce::MemoryBlock saved, old;
    sendKey (*p->link, 1, 2, minor);
    p->getStateInformation (saved);
    p.reset(); // se cierra también el receptor: el nuevo nace sin señal
    p = make (15);
    check (! p->link->alive() && ! p->link->key().received, "MASTER LINK: el receptor nuevo empieza sin se\u00f1al"_u);
    set (*p, "keyFromLive", 1.0f);
    check (p->liveKeyStatus() == Live::NeverHeard && p->scaleInUse() == vc::harmony::Scale::major (0), "MASTER LINK: sin dispositivo, la elegida a mano");
    p->getStateInformation (old);
    p->setStateInformation (saved.getData(), (int) saved.getSize());
    check (p->liveKeyStatus() == Live::NoSignal && p->scaleInUse() == vc::harmony::Scale::naturalMinor (2), "MASTER LINK: al abrir sin se\u00f1al sigue la guardada (Re menor)"_u);
    p->setStateInformation (old.getData(), (int) old.getSize());
    check (p->liveKeyStatus() == Live::NeverHeard, "MASTER LINK: otro proyecto no hereda la escala");

    // Modo Pista: al cambiar la escala de Live se recalculan las voces.
    p.reset();
    FakeHead head;
    const auto song = testSong();
    p = makeTrack (head);
    set (*p, "h1Mode", 2.0f);
    set (*p, "h1Degrees", (float) (2 - VocalChiefProcessor::firstDegree)); // 3ª arriba
    set (*p, "keyFromLive", 1.0f);
    sendKey (*p->link, 1, 9, minor);
    p->track.arm();
    stopSong (*p, head);
    playSong (*p, head, song, 0, (int) song.size());
    stopSong (*p, head);
    bool ready = p->track.waitUntilReady (patient (20000));
    const float before = noteIn (playSong (*p, head, song, 0, (int) song.size()), 0.7, 1.4);
    stopSong (*p, head);
    sendKey (*p->link, 1, 9, major);
    ready = p->track.waitUntilReady (patient (20000)) && ready;
    const float after = noteIn (playSong (*p, head, song, 0, (int) song.size()), 0.7, 1.4);
    check (ready && std::abs (before - 60.0f) < 0.15f && std::abs (after - 61.0f) < 0.15f,
           "MASTER LINK en Pista: de La menor a La mayor, " + juce::String (before, 2) + " a " + juce::String (after, 2));
}

/** La afinación del proyecto decide qué nota se canta: una voz humana (cada nota algo desafinada, con vibrato) en un proyecto a `a4`. */
void testTuning()
{
    constexpr int major = 0b101010110101;
    static constexpr int melody[] = { 60, 62, 64, 65, 67, 69, 71, 72, 71, 69, 67, 65, 64, 62 };
    constexpr double len = 0.4;
    constexpr int count = 112;
    std::mt19937 rng (20271228);
    std::normal_distribution<double> off (0.0, 0.18);
    std::vector<double> detune;
    for (int i = 0; i < count; ++i) detune.push_back (juce::jlimit (-0.4, 0.4, off (rng)));
    // Devuelve el % del tiempo (sin los 120 ms primeros de cada nota) en que la nota y la 3ª son las que tocan.
    auto right = [&] (double sung, float told, bool follow) {
        auto p = make (15);
        set (*p, "natural", 0.0f);
        set (*p, "h1Mode", (float) (int) vc::VoiceMode::Diatonic);
        set (*p, "h1Degrees", (float) (2 - VocalChiefProcessor::firstDegree));
        set (*p, "keyFromLive", follow ? 1.0f : 0.0f);
        sendKey (*p->link, 1, 0, major);
        sendTuning (*p->link, told);
        p->updateTuning();
        const auto x = voice (count * len, [&] (double s) {
            const int i = std::min (count - 1, (int) (s / len));
            return hz (melody[i % 14] + detune[(size_t) i] + 0.25 * std::sin (34.6 * s)) * sung / 440.0; });
        const auto scale = vc::harmony::Scale::major (0);
        int good = 0, all = 0;
        for (int pos = 0; pos + block <= (int) x.size(); pos += block)
        {
            if (pos % (block * 64) == 0) sendKey (*p->link, 1, 0, major);
            run (*p, { x.begin() + pos, x.begin() + pos + block }, { block });
            const double s = (pos + block) / sr, in = s - len * std::floor (s / len);
            if (in < 0.12) continue;
            const int note = melody[std::min (count - 1, (int) (s / len)) % 14];
            ++all;
            good += p->telemetry.leadNote.load() == note && p->telemetry.voiceNote[0].load() == vc::harmony::diatonic (note, 2, scale);
        }
        return 100.0 * good / all;
    };
    const double normal = right (440.0, 440.0f, true), before = right (432.0, 440.0f, true), after = right (432.0, 432.0f, true), off432 = right (432.0, 432.0f, false),
                 old415 = right (415.3, 440.0f, true), now415 = right (415.3, 415.3f, true);
    check (after > before + 3.0 && std::abs (after - normal) < 1.5, "Afinaci\u00f3n: a 432 acierta el "_u + juce::String (after, 1) + " % (contando desde 440, " + juce::String (before, 1) + " %; a 440, " + juce::String (normal, 1) + " %)");
    check (std::abs (off432 - before) < 0.01, "Afinaci\u00f3n: sin \u00abTonalidad de Live\u00bb no cambia nada"_u);
    check (std::abs (now415 - normal) < 1.5 && old415 < 50.0, "Afinaci\u00f3n: a 415 acierta el "_u + juce::String (now415, 1) + " % (contando desde 440, " + juce::String (old415, 1) + " %)");

    // La armonía sigue a la voz: afinada con ella, no con 440 ni con el La del proyecto.
    auto p = make (15);
    set (*p, "natural", 0.0f);
    set (*p, "outputMode", 1);
    set (*p, "keyFromLive", 1.0f);
    sendKey (*p->link, 1, 9, major);
    sendTuning (*p->link, 432.0f);
    p->updateTuning();
    const auto out = run (*p, steady (1.0, 216.0), { block });
    const double third = heard (out.getReadPointer (outChannel (*p, 2)), 20000, 28000);
    check (std::abs (third - (61.0 - 0.3177)) < 0.08, "Afinaci\u00f3n: la 3\u00aa suena a 432, como la voz: "_u + juce::String (third, 2));

    // Se guarda con el proyecto; los valores sin sentido y las afinaciones sin 12 notas valen 440.
    juce::MemoryBlock saved;
    p->getStateInformation (saved);
    sendTuning (*p->link, 0.0f);
    p->updateTuning();
    check (p->tuningInUse() == 440.0f, "Afinaci\u00f3n: sin 12 notas, 440"_u);
    p.reset();
    p = make (15);
    check (p->tuningInUse() == 440.0f, "Afinaci\u00f3n: de f\u00e1brica, 440"_u);
    p->setStateInformation (saved.getData(), (int) saved.getSize());
    p->updateTuning();
    check (p->tuningInUse() == 432.0f, "Afinaci\u00f3n: al abrir sin se\u00f1al sigue la guardada"_u);
    set (*p, "keyFromLive", 0.0f);
    check (p->tuningInUse() == 440.0f, "Afinaci\u00f3n: con \u00abTonalidad de Live\u00bb apagada, 440"_u);
}

/** Variación natural: acotada, distinta en cada voz y sin efecto con una sola voz encendida. */
void testNatural()
{
    const auto x = steady (4.0, hz (57));
    auto render = [&] (float natural, int voicesOn, std::array<float, 4>& low, std::array<float, 4>& high) {
        vc::LiveEngine e;
        e.prepare (sr, vc::Register::Media, vc::LiveEngine::naturalLookahead (sr));
        e.setNatural (natural);
        for (int v = 0; v < voicesOn; ++v) e.setVoice (v, { vc::VoiceMode::Fixed, 4, 0 });
        std::vector<std::vector<float>> out (4, std::vector<float> (x.size()));
        low.fill (100.0f);
        high.fill (-100.0f);
        for (size_t pos = 0; pos + 120 <= x.size(); pos += 120)
        {
            float* o[4] = { out[0].data() + pos, out[1].data() + pos, out[2].data() + pos, out[3].data() + pos };
            e.process (x.data() + pos, o, 120);
            for (int v = 0; v < 4; ++v)
            {
                low[(size_t) v] = std::min (low[(size_t) v], e.voiceDetune (v));
                high[(size_t) v] = std::max (high[(size_t) v], e.voiceDetune (v));
            }
        }
        return out;
    };
    std::array<float, 4> lo, hi, l2, h2;
    const auto many = render (1.0f, 4, lo, hi), again = render (1.0f, 4, l2, h2);
    bool bounded = true, moves = true;
    for (size_t v = 0; v < 4; ++v)
    {
        bounded = bounded && lo[v] >= -0.25f && hi[v] <= 0.25f;
        moves = moves && hi[v] - lo[v] > 0.1f;
    }
    check (bounded && moves, "Natural: cada voz se mueve, nunca m\u00e1s de 25 cents"_u);
    check (many[0] != many[1] && many[1] != many[2] && many == again, "Natural: las voces son distintas entre s\u00ed y el resultado se repite igual"_u);
    check (render (1.0f, 1, lo, hi)[0] == render (0.0f, 1, l2, h2)[0], "Natural: con una sola voz no cambia nada");
}

/** Motor con seguimiento de melismas y claridad (KI-018). */
void testRunsAndClarity()
{
    // Un segundo de escala Do-Re-Mi-Fa-Sol en notas de 100 ms, medio de La y uno de ruido de fondo a -50 dBFS.
    const int scale[] = { 60, 62, 64, 65, 67, 65, 64, 62, 60, 62 };
    std::vector<float> in ((size_t) (2.5 * sr));
    juce::Random random (5);
    double phase = 0.0, midi = 60.0;
    for (size_t i = 0; i < in.size(); ++i)
    {
        const double t = (double) i / sr, goal = t < 1.0 ? scale[(int) (t * 10.0)] : 69.0;
        midi += (goal - midi) * (1.0 - std::exp (-1.0 / (0.008 * sr)));
        phase += 440.0 * std::pow (2.0, (midi - 69.0) / 12.0) / sr;
        double y = 0.0;
        for (int h = 1; h <= 8; ++h) y += std::sin (juce::MathConstants<double>::twoPi * phase * h) / h;
        in[i] = (float) ((t < 1.5 ? 0.2 * y : 0.0)) + 0.0055f * (random.nextFloat() * 2.0f - 1.0f);
    }
    auto render = [&] (bool on, int size, float& worstJump) {
        vc::LiveEngine e;
        e.prepare (sr, vc::Register::Media);
        e.setScale (vc::harmony::Scale::major (0));
        e.setFollowRuns (on);
        e.setClarity (on);
        for (int v = 0; v < 4; ++v) e.setVoice (v, { vc::VoiceMode::Diatonic, 0, v < 2 ? 2 + 2 * v : -v });
        std::vector<std::vector<float>> out (4, std::vector<float> (in.size()));
        float last = 0.0f;
        worstJump = 0.0f;
        for (size_t pos = 0; pos < in.size(); pos += (size_t) size)
        {
            float* o[4] = { out[0].data() + pos, out[1].data() + pos, out[2].data() + pos, out[3].data() + pos };
            e.process (in.data() + pos, o, (int) std::min ((size_t) size, in.size() - pos));
            if (pos > (size_t) (0.2 * sr) && pos < (size_t) sr) worstJump = std::max (worstJump, std::abs (e.voiceShift (0) - last));
            last = e.voiceShift (0);
        }
        return out;
    };
    float jumpA = 0.0f, jumpB = 0.0f, unused = 0.0f;
    const auto off = render (false, 120, jumpA), a = render (true, 120, jumpB), b = render (true, 977, unused);
    check (a == b, "Melismas y claridad: el resultado no depende del tama\u00f1o de bloque"_u);
    bool finite = true;
    for (auto& v : a) for (float s : v) finite = finite && std::isfinite (s) && std::abs (s) < 2.0f;
    check (finite, "Melismas y claridad: salida acotada");
    check (jumpB > 0.0f && jumpB <= jumpA, "Melismas: el intervalo no cambia m\u00e1s bruscamente que sin seguimiento ("_u + juce::String (jumpB, 3) + " / " + juce::String (jumpA, 3) + " st)");
    double noise = 1.0e-12, ref = 1.0e-12;
    for (size_t i = (size_t) (2.0 * sr); i < in.size(); ++i)
    {
        noise += a[0][i] * a[0][i];
        ref += in[i] * in[i];
    }
    const double dB = 10.0 * std::log10 (noise / ref);
    check (dB < -30.0, "Claridad: en las pausas la armon\u00eda no repite el ruido de fondo ("_u + juce::String (dB, 1) + " dB)");
}

void testChunking()
{
    std::mt19937 rng (7);
    auto input = voice (2.0, [] (double s) { return s < 0.2 ? 0.0 : s < 0.8 ? hz (57) : s < 0.9 ? 0.0 : hz (60.0 + 0.3 * std::sin (35.0 * s)); });
    std::uniform_real_distribution<float> d (-0.01f, 0.01f);
    for (auto& x : input) x += d (rng);
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (1, 64, (juce::uint8) 100), 1003);
    midi.addEvent (juce::MidiMessage::noteOff (1, 64), 50001);
    midi.addEvent (juce::MidiMessage::noteOn (1, 67, (juce::uint8) 100), 50001);
    std::vector<int> random;
    std::uniform_int_distribution<int> s (1, 700);
    for (int i = 0; i < 400; ++i) random.push_back (s (rng));
    auto render = [&] (const std::vector<int>& sizes) {
        auto p = make (0);
        set (*p, "alignLead", 1.0f);
        set (*p, "h1Mode", 3.0f);
        p->applyPendingLatency();
        return run (*p, input, sizes, midi);
    };
    const auto ref = render ({ 64 });
    int k = 0;
    static const char* names[] = { "al azar (1-700)", "de 16384 (64 veces lo anunciado)", "de 1" };
    for (const auto& sizes : { random, std::vector<int> { 16384 }, std::vector<int> { 1 } })
    {
        const auto out = render (sizes);
        float diff = 0.0f;
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < ref.getNumSamples(); ++i) diff = std::max (diff, std::abs (ref.getSample (c, i) - out.getSample (c, i)));
        check (diff == 0.0f, "Mismo resultado con bloques de 64 y " + juce::String::fromUTF8 (names[k++]) + ": diferencia " + juce::String (diff));
    }
}

void testRates()
{
    for (double rate : { 44100.0, 88200.0, 96000.0, 192000.0 })
    {
        auto p = make (15, false, false, rate);
        set (*p, "natural", 0.0f); // aquí se comprueba la nota exacta
        set (*p, "outputMode", 1);
        checkVoices (*p, run (*p, steady (1.0, hz (57), rate), { block }), { 64, 60, 52, 45 }, juce::String (rate / 1000.0, 1) + " kHz", rate);
    }
}

void testCpu()
{
    static const char* names[] = { "Grave", "Media", "Aguda" };
    const auto x = steady (10.0, hz (57));
    for (int reg = 0; reg < 3; ++reg)
    {
        auto p = make (15);
        set (*p, "register", (float) reg);
        p->applyPendingLatency();
        const auto t0 = std::chrono::steady_clock::now();
        run (*p, x, { 128 });
        const double load = 10.0 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(); // % de 10 s
        check (load < 15.0, juce::String ("CPU con 4 voces, ") + names[reg] + ": " + juce::String (load, 2) + " % de un núcleo (máx. 15 %)"_u);
    }
    FakeHead head;
    head.song = head.playing = true;
    auto p = make (15, true);
    p->setPlayHead (&head);
    set (*p, "chords", 5.0f);
    juce::AudioBuffer<float> b (channelsFor (*p), 128);
    juce::MidiBuffer none;
    const auto t0 = std::chrono::steady_clock::now();
    for (int pos = 0; pos + 128 <= (int) x.size(); pos += 128)
    {
        head.sample = pos;
        for (int bus = 0; bus < 2; ++bus)
            for (int c = 0; c < p->getChannelCountOfBus (true, bus); ++c)
                p->getBusBuffer (b, true, bus).copyFrom (c, 0, x.data() + pos, 128);
        p->processBlock (b, none);
    }
    const double load = 10.0 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    check (load < 15.0 && p->telemetry.hearing.load(), "CPU con 4 voces y acordes de oído: "_u + juce::String (load, 2) + " % de un núcleo (máx. 15 %)"_u);
    p->setPlayHead (nullptr);
}

/** Melodía de ocho compases a 120, con notas de paso, para «C | Am | F | G7». */
const std::vector<int>& tuneNotes()
{
    static const std::vector<int> n { 60, 62, 64, 67, 69, 67, 64, 60, 65, 69, 72, 69, 67, 71, 74, 71, 72, 72, 67, 64, 60, 64, 69, 71, 72, 69, 65, 64, 62, 59, 62, 67 };
    return n;
}
std::vector<float> tuneSong()
{
    return voice (16.0, [] (double s) { return hz (tuneNotes()[std::min ((size_t) (s * 2.0), tuneNotes().size() - 1)]); });
}

/** Fallos de un reparto: cruces, choques con la voz, voces en el lado equivocado o notas ajenas al acorde y a la escala. */
juce::String wrongWith (const std::vector<int>& notes, int lead, int height)
{
    juce::String bad;
    for (size_t i = 0; i < notes.size(); ++i)
    {
        const int d = std::abs (notes[i] - lead);
        if (notes[i] < 0) bad << "calla ";
        if (i > 0 && notes[i] >= notes[i - 1]) bad << "cruce ";
        if (d == 0 || d % 12 == 1) bad << "choque ";
        if ((height == 1 && notes[i] < lead) || (height == 2 && notes[i] > lead)) bad << "lado ";
        if (! vc::harmony::Scale::major (0).contains (notes[i])) bad << "fuera ";
    }
    return bad;
}

/** El motor de reparto en todas las tesituras: siempre hay algo que cantar y nada se rompe. */
void testArrangeLimits()
{
    using namespace vc::harmony;
    const auto scale = Scale::major (0);
    const auto tri = chordFrom (0, 0, bit (0) | bit (4) | bit (7)), seventh = chordFrom (7, 7, bit (7) | bit (11) | bit (2) | bit (5));
    int silent = 0, wrong = 0, total = 0, silentTrack = 0;
    for (int style = 0; style < (int) StyleId::Count; ++style)
        for (int height = 0; height < 3; ++height)
            for (int n = 1; n <= 4; ++n)
            {
                LiveHarmonizer h;
                h.prepare ((StyleId) style, n, { 36, 84 }, scale, (Height) height, 84);
                std::vector<LeadEvent> ev;
                std::vector<ChordEvent> chords;
                for (int k = 0; k < 53; ++k) // de Do2 a Mi6, a saltos
                {
                    const int lead = 36 + (k * 23) % 53;
                    const auto& c = k % 2 ? tri : seventh;
                    h.update (c, lead);
                    const auto v = h.voicing();
                    ++total;
                    for (int i = 0; i < n; ++i)
                    {
                        silent += v.n[(size_t) i] < 0;
                        wrong += clashesWithLead (v.n[(size_t) i], lead) || v.n[(size_t) i] > 84 || (i > 0 && v.n[(size_t) i] >= v.n[(size_t) i - 1]);
                    }
                    ev.push_back ({ k * 0.5, 0.5, lead, k, false });
                    chords.push_back ({ c, k, 1 });
                }
                Arranger a;
                ArrangerConfig cfg;
                cfg.style = (StyleId) style;
                cfg.height = (Height) height;
                cfg.nVoices = n;
                cfg.scale = scale;
                cfg.tessitura = { 36, 88 };
                cfg.top = 84;
                cfg.computeOptions = false;
                a.configure (cfg);
                a.classify (ev, chords);
                const auto path = a.arrange (ev, chords, {}).path;
                for (size_t k = 0; k < path.size(); ++k)
                    for (int i = 0; i < n; ++i)
                    {
                        silentTrack += path[k].n[(size_t) i] < 0;
                        wrong += path[k].n[(size_t) i] >= 0 && clashesWithLead (path[k].n[(size_t) i], ev[k].lead);
                    }
            }
    check (silent == 0 && silentTrack == 0 && wrong == 0, "Reparto en los extremos: "_u + juce::String (total) + " notas de Do2 a Mi6 con saltos, voces calladas "_u + juce::String (silent) + "/" + juce::String (silentTrack) + ", errores " + juce::String (wrong));

    // Un tope imposible no debe romper nada: sin candidatos en medio de la melodía.
    Arranger a;
    ArrangerConfig cfg;
    cfg.nVoices = 4;
    cfg.scale = scale;
    cfg.top = 40;
    cfg.tessitura = { 36, 88 };
    cfg.computeOptions = false;
    a.configure (cfg);
    std::vector<LeadEvent> ev { { 0, 1, 40, 0, false }, { 1, 1, 90, 0, false }, { 2, 1, 90, 0, false }, { 3, 1, 38, 0, false } };
    a.arrange (ev, { { tri, 0, 4 } }, {});
    check (true, "Reparto en los extremos: sin ninguna salida posible, el cálculo termina"_u);
}

/** Reparto por estilos en LIVE. */
void testArrangeLive()
{
    const auto song = tuneSong();
    FakeHead head;
    head.song = true;
    std::vector<double> fastest; // de cada bloque, en varias pasadas: así no cuenta lo que hagan otros programas
    static const char* heights[] = { "estilo", "encima", "debajo" };
    for (int height = 0; height < 3; ++height)
    {
        juce::String bad;
        int looked = 0, thirds = 0;
        std::set<juce::String> different;
        for (int style = 1; style <= 8; ++style)
        {
            auto p = make (0);
            p->setPlayHead (&head);
            set (*p, "chords", (float) (int) vc::ChordSource::Written);
            p->harmony.setText ("C | Am | F | G7");
            set (*p, "arrange", (float) style);
            set (*p, "arrangeHeight", (float) height);
            juce::AudioBuffer<float> b (channelsFor (*p), block);
            juce::MidiBuffer none;
            juce::String line;
            head.playing = true;
            for (int pos = 0, same = 0, before = -1, passes = 0; pos + block <= (int) song.size(); pos += block)
            {
                b.clear();
                b.copyFrom (0, 0, song.data() + pos, block);
                head.sample = pos;
                const auto t0 = std::chrono::steady_clock::now();
                p->processBlock (b, none);
                if (height == 0 && style == 6) // Open: el que más combinaciones prueba
                {
                    const size_t at = (size_t) (pos / block);
                    const double ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
                    if (at < fastest.size()) fastest[at] = std::min (fastest[at], ms);
                    else                     fastest.push_back (ms);
                    if (pos + 2 * block > (int) song.size() && passes++ < 4) { pos = -block; p->reset(); p->prepareToPlay (sr, block); continue; }
                }
                const int lead = p->telemetry.leadNote.load();
                same = lead == before && p->telemetry.leadState.load() == (int) vc::LeadState::Note ? same + 1 : 0;
                before = lead;
                if (same != 30) continue; // 160 ms de nota estable
                std::vector<int> notes;
                for (int v = 0; v < 4; ++v) notes.push_back (p->telemetry.voiceNote[v].load());
                if (const auto w = wrongWith (notes, lead, height); w.isNotEmpty()) bad << style << ":" << lead << " " << w;
                const auto c = VocalChiefProcessor::unpackChord (p->telemetry.chordNow.load());
                auto all = notes;
                all.push_back (lead);
                thirds += std::any_of (all.begin(), all.end(), [&] (int n) { return vc::harmony::pcOf (n) == vc::harmony::pcOf (c.root + c.third); });
                ++looked;
                for (int n : notes) line << n << " ";
            }
            head.playing = false;
            different.insert (line);
            p->setPlayHead (nullptr);
        }
        check (bad.isEmpty() && looked > 200, "Reparto en LIVE ("_u + heights[height] + "): 8 estilos, " + juce::String (looked) + " notas sin cruces, choques ni notas ajenas " + bad.substring (0, 200));
        check (thirds >= looked * 9 / 10, "Reparto en LIVE: la 3ª del acorde está en "_u + juce::String (100.0 * thirds / looked, 1) + " % (mín. 90 %)"_u);
        // A un solo lado los estilos solo se distinguen por la separación: algunos coinciden.
        check ((int) different.size() >= (height == 0 ? 8 : 5), "Reparto en LIVE: estilos que cantan distinto, "_u + juce::String ((int) different.size()) + " de 8");
    }
    const double slowest = *std::max_element (fastest.begin(), fastest.end());
    check (slowest < 0.5 * 1000.0 * block / sr, "Reparto en LIVE: el bloque más lento, "_u + juce::String (slowest, 2) + " ms de los 5,33 que dura");

    // Suena lo que dice la ventana, y una voz a intervalo fijo no entra en el reparto.
    auto p = make (15);
    set (*p, "natural", 0.0f);
    set (*p, "outputMode", 1);
    set (*p, "arrange", 2.0f);
    set (*p, "h2Mode", 1.0f);
    set (*p, "h2Semitones", 12.0f);
    const auto out = run (*p, steady (1.0, hz (60)), { block });
    const auto& n = p->telemetry.voiceNote;
    checkVoices (*p, out, { n[0].load(), 72, n[2].load(), n[3].load() }, "Reparto en LIVE: suena lo que se ve, y H2 sigue a su octava");
    check (wrongWith ({ n[0].load(), n[2].load(), n[3].load() }, 60, 0).isEmpty(), "Reparto en LIVE: con tres voces y sin acordes, se deduce uno");
}

/** Reparto por estilos en Pista. */
void testArrangeTrack()
{
    const auto song = tuneSong();
    FakeHead head;
    head.song = true;
    auto p = makeTrack (head);
    allModes (*p, vc::VoiceMode::Diatonic);
    set (*p, "chords", (float) (int) vc::ChordSource::Written);
    p->harmony.setText ("C | Am | F | G7");
    set (*p, "arrange", 2.0f);
    p->track.arm();
    playWith (*p, head, song, {});
    const auto ready = [&] { p->updateHarmony(); p->track.waitUntilReady (patient (30000)); p->updateHarmony(); return p->track.waitUntilReady (patient (30000)); };
    const auto line = [&] (juce::String* bad = nullptr, int height = 0) {
        const auto s = p->track.settings();
        const auto list = *p->track.notes();
        juce::String text;
        for (const auto& n : list)
        {
            std::vector<int> notes;
            for (int v = 0; v < 4; ++v)
            {
                const auto parts = vc::TrackMode::pieces (s, *p->track.score(), v, n);
                for (const auto& q : parts) text << q.note << (parts.size() > 1 ? "/" : " ");
                notes.push_back (parts.back().note);
            }
            if (bad != nullptr)
                if (const auto w = wrongWith (notes, n.sung.midi, height); w.isNotEmpty()) *bad << n.sung.midi << " " << w;
        }
        return text;
    };
    std::set<juce::String> different;
    juce::String bad;
    for (int style = 1; style <= 8; ++style)
    {
        set (*p, "arrange", (float) style);
        if (! ready()) bad << "sin acabar ";
        different.insert (line (&bad));
    }
    for (int height = 1; height < 3; ++height)
    {
        set (*p, "arrangeHeight", (float) height);
        if (! ready()) bad << "sin acabar ";
        line (&bad, height);
    }
    check (bad.isEmpty() && different.size() == 8 && p->track.notes()->size() >= 28, "Reparto en Pista: 8 estilos distintos y 2 alturas, sin cruces, choques ni notas ajenas " + bad.substring (0, 200));

    set (*p, "arrangeHeight", 0.0f);
    set (*p, "arrange", 2.0f);
    ready();
    const auto text = line();
    const auto out = playWith (*p, head, song, {});
    juce::MemoryBlock saved;
    p->getStateInformation (saved);

    // Lo que se ve es lo que suena: se comprueba voz a voz, a solas en la primera nota larga.
    const auto s = p->track.settings();
    const auto list = *p->track.notes();
    const auto longest = *std::max_element (list.begin(), list.end(), [] (const auto& a, const auto& b) { return a.sung.last - a.sung.first < b.sung.last - b.sung.first; });
    const double hop = p->track.score()->contour.hop, from = longest.sung.first * hop + 0.1, to = longest.sung.last * hop - 0.05;
    juce::String sounds;
    bool same = true;
    for (int v = 0; v < 4; ++v)
    {
        for (int k = 0; k < 4; ++k) set (*p, "h" + juce::String (k + 1) + "Level", k == v ? 0.0f : -60.0f);
        stopSong (*p, head);
        const auto one = playWith (*p, head, song, {});
        const float note = noteIn (one, from, to);
        const auto parts = vc::TrackMode::pieces (s, *p->track.score(), v, longest);
        sounds << juce::String (note, 1) << "/" << parts[0].note << " ";
        same = same && parts.size() == 1 && std::abs (note - (float) parts[0].note) < 0.2f;
    }
    check (same, "Reparto en Pista: cada voz canta la nota que se ve, " + sounds);
    for (int k = 0; k < 4; ++k) set (*p, "h" + juce::String (k + 1) + "Level", -6.0f);

    // Una nota fijada a mano manda, y las demás no se mueven.
    auto edited = list;
    const int fixed = vc::TrackMode::noteFor (s, *p->track.score(), 0, list[5]) + 1;
    edited[5].voice[0].note = fixed;
    p->track.edit (edited);
    ready();
    check (vc::TrackMode::noteFor (p->track.settings(), *p->track.score(), 0, (*p->track.notes())[5]) == fixed, "Reparto en Pista: la nota fijada a mano manda"_u);
    p->track.undo();
    ready();
    check (line() == text, "Reparto en Pista: al deshacer vuelve la misma");

    // Corregir la voz cantada rehace el reparto; cortar una nota no lo rompe.
    edited = list;
    edited[8].sung.midi += 2;
    edited[8].corrected = true;
    vc::TrackMode::cut (edited, *p->track.score(), 12, (edited[12].sung.first + edited[12].sung.last) / 2);
    p->track.edit (edited);
    ready();
    bad.clear();
    line (&bad);
    check (bad.isEmpty(), "Reparto en Pista: al corregir la voz y cortar, sigue sin choques " + bad);

    p->setPlayHead (nullptr);
    p = makeTrack (head);
    p->setStateInformation (saved.getData(), (int) saved.getSize());
    ready();
    const auto again = playWith (*p, head, song, {});
    float diff = 0.0f;
    for (int i = 0; i < out.getNumSamples(); ++i) diff = std::max (diff, std::abs (out.getSample (0, i) - again.getSample (0, i)));
    check (line() == text && diff < 1.0e-3f, "Reparto en Pista: al abrir el proyecto suena igual (diferencia " + juce::String (diff, 6) + ")");
    // Cambiar un solo acorde rehace un trozo: tiene que quedar igual que calculado de una vez.
    p->harmony.setText ("C | Am | F | G7 | C | Am | F | Em");
    ready();
    const auto touched = playWith (*p, head, song, {});
    p->getStateInformation (saved);
    auto fresh = makeTrack (head);
    fresh->setStateInformation (saved.getData(), (int) saved.getSize());
    std::swap (p, fresh);
    ready();
    const auto whole = playWith (*p, head, song, {});
    diff = 0.0f;
    for (int i = 0; i < whole.getNumSamples(); ++i) diff = std::max (diff, std::abs (whole.getSample (0, i) - touched.getSample (0, i)));
    check (diff < 1.0e-3f, "Reparto en Pista: cambiar un acorde suena igual que calcularlo entero (diferencia " + juce::String (diff, 6) + ")");
    fresh->setPlayHead (nullptr);

    set (*p, "arrange", 0.0f);
    ready();
    check (vc::TrackMode::noteFor (p->track.settings(), *p->track.score(), 0, (*p->track.notes())[0]) == 67, "Reparto en Pista: al quitarlo vuelven los intervalos");
    p->setPlayHead (nullptr);
}

void testNoAllocations()
{
    auto p = make (15, true, true);
    FakeHead head;
    head.playing = true;
    p->setPlayHead (&head);
    set (*p, "chords", (float) (int) vc::ChordSource::Best); // todas las fuentes a la vez
    p->harmony.setText ("Am F | G7sus4 C/E");
    sendChord (*p->link, 1, 9, 1 << 9 | 1 << 1 | 1 << 4);
    const int ch = channelsFor (*p);
    const auto sung = steady (1.0, hz (57));
    juce::AudioBuffer<float> buf (ch, 1024);
    juce::MidiBuffer midi;
    midi.ensureSize (4096);
    std::mt19937 rng (3);
    long allocs = 0;
    size_t at = 0;
    for (int i = 0; i < 2000; ++i)
    {
        const int n = 1 + (int) (rng() % 1024);
        buf.setSize (ch, n, false, false, true);
        const bool noise = i % 50 > 40;
        for (int k = 0; k < n; ++k, at = (at + 1) % sung.size())
            for (int c = 0; c < ch; ++c)
                buf.setSample (c, k, noise ? (float) ((int) (rng() % 2001) - 1000) * 0.0001f : sung[at]);
        midi.clear();
        if (i % 7 == 0) midi.addEvent (juce::MidiMessage::noteOn (1 + (int) (rng() % 4), 40 + (int) (rng() % 40), (juce::uint8) 90), n / 2);
        if (i % 11 == 0) midi.addEvent (juce::MidiMessage::allNotesOff (1), 0);
        if (i % 13 == 0) set (*p, "h" + juce::String (1 + (int) (rng() % 4)) + "Mode", (float) (rng() % 4));
        if (i % 17 == 0) { set (*p, "arrange", (float) (rng() % 9)); set (*p, "arrangeHeight", (float) (rng() % 3)); }
        if (i % 97 == 0) { set (*p, "register", (float) (rng() % 3)); set (*p, "outputMode", (float) (rng() % 2)); p->applyPendingLatency(); }
        g_allocs = 0;
        g_armed = true;
        p->processBlock (buf, midi);
        g_armed = false;
        allocs += g_allocs.load();
    }
    check (allocs == 0, "Ninguna reserva de memoria en processBlock (2000 bloques; voz, ruido, MIDI, modos, tesituras, STEMS): " + juce::String (allocs));
}

// KI-029: un interruptor que recibe un valor intermedio (pluginval, automatización) enseña y recupera solo 0 o 1.
void testSwitches()
{
    auto p = make (0);
    int switches = 0;
    bool snapped = true, restored = true;
    for (auto* param : p->getParameters())
    {
        if (! param->isBoolean()) continue;
        ++switches;
        for (const float on : { 0.0f, 1.0f })
        {
            param->setValueNotifyingHost (on);
            juce::MemoryBlock mb;
            p->getStateInformation (mb);
            for (const float x : { 0.18f, 0.42f, 0.58f, 0.93f })
            {
                param->setValueNotifyingHost (x);
                snapped = snapped && juce::exactlyEqual (param->getValue(), x < 0.5f ? 0.0f : 1.0f);
                p->setStateInformation (mb.getData(), (int) mb.getSize());
                restored = restored && juce::exactlyEqual (param->getValue(), on);
            }
        }
    }
    check (switches == 13 && snapped, "Los interruptores enseñan solo 0 o 1 aunque reciban valores intermedios ("_u + juce::String (switches) + ")");
    check (restored, "Los interruptores recuperan el valor exacto al abrir un estado"_u);
}

void testState()
{
    auto a = make (0);
    std::mt19937 rng (12);
    for (auto* param : a->getParameters())
        param->setValueNotifyingHost ((float) (rng() % 1001) * 0.001f);
    juce::MemoryBlock mb;
    a->getStateInformation (mb);
    auto b = make (0);
    b->setStateInformation (mb.getData(), (int) mb.getSize());
    bool same = a->getParameters().size() > 25;
    for (auto* param : a->getParameters())
    {
        const auto id = dynamic_cast<juce::AudioProcessorParameterWithID*> (param)->paramID;
        const float x = a->state.getRawParameterValue (id)->load(), y = b->state.getRawParameterValue (id)->load();
        if (std::abs (x - y) > 1.0e-3f)
        {
            same = false;
            std::printf ("        %s: %f / %f\n", id.toRawUTF8(), x, y);
        }
    }
    check (same, "El estado guardado se recupera igual en otra instancia (" + juce::String (a->getParameters().size()) + " parámetros)"_u);
    // Un estado antiguo sin algunos parámetros (como los de la 0.0.9) debe volver a guardarse con todos los valores.
    juce::XmlElement old ("vacio");
    if (auto xml = juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize()))
        old = *xml;
    old.deleteAllChildElements();
    juce::MemoryBlock oldState, saved;
    juce::AudioProcessor::copyXmlToBinary (old, oldState);
    auto migrated = make (0);
    migrated->setStateInformation (oldState.getData(), (int) oldState.getSize());
    migrated->getStateInformation (saved);
    int withValue = 0;
    if (auto xml = juce::AudioProcessor::getXmlFromBinary (saved.getData(), (int) saved.getSize()))
        for (auto* e : xml->getChildIterator()) withValue += e->hasAttribute ("value");
    check (withValue == migrated->getParameters().size(), "Un estado antiguo se vuelve a guardar con los valores de f\u00e1brica ("_u + juce::String (withValue) + ")");
    b->setStateInformation ("basura", 6);
    check (true, "Estado corrupto: no rompe");
}

void testOddBlocks()
{
    auto p = make (0);
    juce::AudioBuffer<float> empty (channelsFor (*p), 0);
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (1, 64, (juce::uint8) 100), 0);
    p->processBlock (empty, midi);
    check (p->telemetry.lastNote.load() == 64, "Bloque de 0 muestras: no rompe y no pierde el MIDI");
}
}

/** Ayuda: todo control a la vista tiene su texto, y la visita señala cosas que se ven, sin taparlas. */
void testHelp()
{
    for (const int kind : { 0, 1, 2 })
    {
        const bool tracking = kind == 1;
        FakeHead head;
        auto p = tracking ? makeTrack (head) : make (0b1111);
        p->standalone = kind == 2;
        if (tracking)
        {
            const auto song = testSong();
            p->track.arm();
            playSong (*p, head, song, 0, (int) song.size());
            stopSong (*p, head);
            p->track.waitUntilReady (patient (20000));
        }
        std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
        auto& window = dynamic_cast<VocalChiefWindow&> (*ed).content();
        auto& guide = window.helpGuide();
        const juce::String mode = tracking ? "Pista" : kind == 2 ? "independiente" : "LIVE";
        juce::StringArray mute;
        std::function<void (juce::Component&)> look = [&] (juce::Component& c) {
            for (auto* child : c.getChildren())
            {
                if (! child->isVisible() || child == &guide) continue;
                const bool control = dynamic_cast<juce::Button*> (child) || dynamic_cast<juce::ComboBox*> (child) || dynamic_cast<juce::Slider*> (child);
                if (control && dynamic_cast<juce::SettableTooltipClient*> (child)->getTooltip().isEmpty())
                    mute.add (child->getBounds().toString());
                if (! control && dynamic_cast<juce::ScrollBar*> (child) == nullptr) look (*child);
            }
        };
        using Topic = VocalChiefEditor::Topic;
        auto topics = std::vector<Topic> { Topic::Tour, Topic::Live, Topic::Options, Topic::Character, Topic::Chords };
        set (*p, "arrange", 2.0f);
        look (window);
        window.showOptions (true);
        look (window);
        window.showCharacter (true);
        look (window);
        window.showChords (true);
        look (window);
        window.showChords (false);
        if (kind == 2)
        {
            window.showReference (true);
            look (window);
            window.showReference (false);
        }
        if (tracking)
        {
            window.showNotes (true);
            look (window);
            topics.insert (topics.begin(), Topic::Notes);
        }
        check (mute.isEmpty(), "Ayuda (" + mode + "): todos los controles tienen su texto " + mute.joinIntoString (" | "));
        int bad = 0, total = 0, link = 0;
        for (auto topic : topics)
        {
            window.showHelp (topic);
            for (int i = 0; i < guide.stepCount(); ++i, ++total)
            {
                guide.showStep (i);
                const bool good = ! guide.targetArea().isEmpty() && window.getLocalBounds().contains (guide.targetArea())
                               && window.getLocalBounds().toFloat().contains (guide.bubbleArea()) && ! guide.bubbleArea().intersects (guide.spotArea());
                if (! good) { ++bad; std::printf ("    paso mal colocado: %s\n", guide.step (i).title.toRawUTF8()); }
                link += guide.step (i).action.contains ("MASTER LINK");
            }
            guide.stop();
        }
        check (bad == 0 && link > 0, "Ayuda (" + mode + "): " + juce::String (total) + " pasos sobre su control, sin taparlo, y MASTER LINK explicado");
        ed.reset();
        p->setPlayHead (nullptr);
    }
    // Con la visita abierta, el control iluminado se puede usar.
    auto p = make (0b1111);
    std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
    auto& window = dynamic_cast<VocalChiefWindow&> (*ed).content();
    window.showHelp (VocalChiefEditor::Topic::Live);
    const auto spot = window.helpGuide().targetArea().getCentre();
    check (! window.helpGuide().hitTest (spot.x, spot.y) && window.helpGuide().hitTest (30, 590), "Ayuda: el control iluminado responde y el resto espera");
}

/** Alternativas en Pista (Etapa 8): elegir, comparar, repetir, pedir otras, guardar y volver a abrir. */
void testOptionsTrack()
{
    const auto song = tuneSong();
    FakeHead head;
    head.song = true;
    auto p = makeTrack (head);
    allModes (*p, vc::VoiceMode::Diatonic);
    set (*p, "chords", (float) (int) vc::ChordSource::Written);
    p->harmony.setText ("C | Am | F | G7");
    set (*p, "arrange", 2.0f);
    p->track.arm();
    playWith (*p, head, song, {});
    using Track = vc::TrackMode;
    const auto ready = [] (VocalChiefProcessor& q) { q.updateHarmony(); q.track.waitUntilReady (patient (30000)); q.updateHarmony(); q.track.waitUntilReady (patient (30000)); return q.track.settings().arranged; };
    const auto path = [] (const Track::Arranged& a, int g) { std::vector<vc::harmony::Voicing> v; for (int i = a.groups[(size_t) g].begin; i < a.groups[(size_t) g].end; ++i) v.push_back (a.events[(size_t) i].v); return v; };
    const auto all = [] (const Track::Arranged& a) { std::vector<vc::harmony::Voicing> v; for (const auto& e : a.events) v.push_back (e.v); return v; };
    auto a = ready (*p);
    check (a != nullptr && a->groups.size() >= 4, "Alternativas: la voz queda dividida en " + juce::String (a != nullptr ? (int) a->groups.size() : 0) + " acordes");
    if (a == nullptr || a->groups.size() < 4) return;
    const auto original = all (*a);
    const int groups = (int) a->groups.size();

    int near = 0, unstable = 0, few = 0, wrongLetter = 0;
    double slowest = 0.0;
    std::vector<Track::Options> options;
    for (int g = 0; g < groups; ++g)
    {
        const double t0 = juce::Time::getMillisecondCounterHiRes();
        options.push_back (Track::options (*a, g));
        slowest = std::max (slowest, juce::Time::getMillisecondCounterHiRes() - t0);
        const auto& o = options.back();
        for (int x = 0; x < 4; ++x)
            for (int y = 0; y < x; ++y) near += vc::harmony::distance (o[(size_t) x][0], o[(size_t) y][0]) < 3;
        unstable += o != Track::options (*a, g);
        wrongLetter += o[0] != path (*a, g);
        std::vector<vc::harmony::Voicing> seen;
        for (const auto& v : o) seen.push_back (v[0]);
        const auto more = Track::options (*a, g, seen);
        for (const auto& v : more)
            if (! v.empty()) { ++few; for (const auto& s : seen) near += vc::harmony::distance (v[0], s) < 3; }
    }
    check (near == 0 && unstable == 0 && wrongLetter == 0, "Alternativas: las 4 de cada acorde son distintas, repetibles, y la A es la que suena; " + juce::String (few) + " propuestas más al pedir otras"_u);
    check (slowest < 100.0, "Alternativas: un acorde se calcula en " + juce::String (slowest, 1) + " ms como mucho");

    // Se eligen tres y suenan tal cual.
    const int which[] = { 1, 2, groups - 1 }, letter[] = { 1, 3, 2 };
    for (int k = 0; k < 3; ++k)
    {
        auto list = *p->track.notes();
        Track::choose (list, *a, which[k], letter[k], options[(size_t) which[k]][(size_t) letter[k]]);
        p->track.edit (list);
        a = ready (*p);
    }
    const auto kept = [&] (const Track::Arranged& now) {
        bool good = true;
        for (int k = 0; k < 3; ++k) good = good && now.groups[(size_t) which[k]].alt == letter[k] && path (now, which[k]) == options[(size_t) which[k]][(size_t) letter[k]];
        return good && now.waiting == 0;
    };
    check (kept (*a), "Alternativas: las tres elegidas suenan con sus notas exactas");
    set (*p, "arrange", 4.0f);
    a = ready (*p);
    check (kept (*a), "Alternativas: siguen al cambiar de estilo");
    p->harmony.setText ("C | Em | F | G7");
    a = ready (*p);
    const int waiting = a->waiting;
    p->harmony.setText ("C | Am | F | G7");
    a = ready (*p);
    check (waiting > 0 && kept (*a), "Alternativas: si cambia el acorde esperan, y vuelven con él"_u);
    set (*p, "arrange", 2.0f);
    a = ready (*p);

    // Favorita, guardar y volver a abrir.
    p->track.setFavourite (1, std::make_shared<Track::Favourite> (Track::Favourite { 1, 0, Track::picksOf (*p->track.notes()) }));
    const auto before = playWith (*p, head, song, {});
    juce::MemoryBlock saved;
    p->getStateInformation (saved);
    {
        FakeHead other;
        other.song = true;
        auto q = makeTrack (other);
        q->setStateInformation (saved.getData(), (int) saved.getSize());
        const auto b = ready (*q);
        const auto f = q->track.favourite (1);
        check (b != nullptr && kept (*b) && all (*b) == all (*a) && *q->track.notes() == *p->track.notes(), "Alternativas: al reabrir el proyecto, las mismas notas");
        check (f != nullptr && f->style == 1 && f->picks == Track::picksOf (*p->track.notes()) && q->track.favourite (0) == nullptr, "Alternativas: la favorita se guarda con el proyecto");
        const auto after = playWith (*q, other, song, {});
        juce::MemoryBlock again;
        q->getStateInformation (again);
        float worst = 0.0f;
        for (int c = 0; c < std::min (before.getNumChannels(), after.getNumChannels()); ++c)
            worst = std::max (worst, std::abs (before.getRMSLevel (c, 0, before.getNumSamples()) - after.getRMSLevel (c, 0, after.getNumSamples())));
        check (worst < 0.002f, "Alternativas: y suena al mismo nivel (diferencia " + juce::String (worst, 5) + ")");
        q->setPlayHead (nullptr);
    }

    // Cortar una nota elegida no la cambia; deshacer todo vuelve al principio.
    {
        auto list = *p->track.notes();
        const auto& e = a->events[(size_t) a->groups[1].begin];
        const int at = (int) (std::find_if (list.begin(), list.end(), [&] (const auto& n) { return n.sung.first == e.first; }) - list.begin());
        const auto notes = all (*a);
        if (Track::cut (list, *p->track.score(), at, (e.first + e.last) / 2))
        {
            p->track.edit (list);
            const auto b = ready (*p);
            check (b->events[(size_t) a->groups[1].begin].v == e.v, "Alternativas: al cortar una nota elegida, sigue la elección"_u);
            p->track.undo();
            a = ready (*p);
        }
        auto freed = *p->track.notes();
        Track::setPicks (freed, {});
        p->track.edit (freed);
        a = ready (*p);
        check (all (*a) == original, "Alternativas: al soltarlas todas vuelve el arreglo del estilo");
    }

    // La ventana: elegir, comparar, otras y repetir.
    std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
    auto& window = dynamic_cast<VocalChiefWindow&> (*ed).content();
    window.showOptions (true);
    auto& panel = window.optionsPanel();
    panel.select (1);
    const int first = panel.lit();
    panel.choose (2);
    const int atOnce = panel.lit();
    a = ready (*p);
    panel.refresh();
    const bool stays = panel.lit() == 2 && a->groups[1].alt == 2;
    panel.choose (0);
    a = ready (*p);
    panel.refresh();
    const auto heardA = path (*a, 1);
    check (first == 0 && atOnce == 2 && stays && panel.lit() == 0 && heardA == options[1][0], "Alternativas: en la ventana se cambia de una a otra y se vuelve a la primera, igual");
    panel.another();
    panel.choose (1);
    a = ready (*p);
    panel.refresh();
    check (panel.lit() == 1 && path (*a, 1) != heardA, "Alternativas: una propuesta nueva se puede elegir");
    auto list = *p->track.notes();
    int equal = 0;
    for (const auto& g : a->groups) equal += g.chord == a->groups[1].chord;
    const auto [done, held] = Track::repeatChoice (list, *a, 1, 1, path (*a, 1));
    p->track.edit (list);
    a = ready (*p);
    int same = 0;
    for (const auto& g : a->groups) same += g.chord == a->groups[1].chord && g.alt == 1;
    check (same == equal && done == equal - 1 && held == 0, "Alternativas: repetir llega a los " + juce::String (done) + " acordes iguales que quedaban"_u);
    ed.reset();
    p->setPlayHead (nullptr);
}

/** Alternativas en LIVE: por tipo de acorde, al momento, y guardadas. */
void testOptionsLive()
{
    auto p = make (0b1111);
    allModes (*p, vc::VoiceMode::Diatonic);
    set (*p, "arrange", 2.0f);
    const auto notesNow = [] (VocalChiefProcessor& q) { std::array<int, 4> n; for (int v = 0; v < 4; ++v) n[(size_t) v] = q.telemetry.voiceNote[v].load(); return n; };
    const auto tone = steady (0.4, hz (64));
    run (*p, tone, { block });
    const int kind = p->telemetry.arrangedKind.load();
    std::set<std::array<int, 4>> different;
    juce::String bad;
    std::array<std::array<int, 4>, 4> letters;
    for (int a = 0; a < 4; ++a)
    {
        p->setLiveAlternative (kind, a);
        run (*p, tone, { block });
        letters[(size_t) a] = notesNow (*p);
        different.insert (letters[(size_t) a]);
        bad << wrongWith ({ letters[(size_t) a].begin(), letters[(size_t) a].end() }, 64, 0);
    }
    check (kind >= 0 && different.size() == 4 && bad.isEmpty(), "Alternativas en LIVE: cuatro distintas sin parar de cantar " + bad);
    p->setLiveAlternative (kind, 1);
    run (*p, tone, { block });
    const bool repeats = notesNow (*p) == letters[1];
    juce::MemoryBlock saved;
    p->getStateInformation (saved);
    auto q = make (0b1111);
    q->setStateInformation (saved.getData(), (int) saved.getSize());
    int others = 0;
    for (int k = 0; k < vc::harmony::chordKinds; ++k) others += k != kind && q->liveAlternative (k) != -1;
    check (repeats && q->liveAlternative (kind) == 1 && others == 0, "Alternativas en LIVE: volver a una da las mismas notas, y se guardan"_u);
    bool names = true;
    for (int k = 0; k < vc::harmony::chordKinds; ++k)
        if (k % 9 != 0) names = names && vc::harmony::chordKind (vc::harmony::chordOfKind (k)) == k;
    check (names, "Alternativas en LIVE: cada tipo de acorde tiene su nombre");
}

/** Carácter, mute, solo y nivel de las armonías (Etapas 9 y 11). */
void testCharacter()
{
    const auto solo = [] (float timbre, float vibrato, int alone = 0) {
        auto p = make (0b1111);
        allModes (*p, vc::VoiceMode::Off);
        set (*p, "h1Mode", 1.0f);
        set (*p, "h1Semitones", 4.0f);
        set (*p, "h1Pan", 0.0f);
        set (*p, "natural", 0.0f);
        set (*p, "leadLevel", -60.0f);
        set (*p, "h1Timbre", timbre);
        set (*p, "h1Vibrato", vibrato);
        juce::ignoreUnused (alone);
        return run (*p, steady (2.0, hz (55)), { block });
    };
    // Centro de gravedad del espectro: sube con una voz más pequeña. La nota no cambia.
    const auto centre = [] (const juce::AudioBuffer<float>& b) {
        const auto* x = b.getReadPointer (0) + 48000;
        double sum = 0.0, weighted = 0.0;
        for (int k = 1; k * 246.94 < 9000.0; ++k)
        {
            const double w = juce::MathConstants<double>::twoPi * k * hz (59) / sr;
            double re = 0.0, im = 0.0;
            for (int i = 0; i < 24000; ++i) { re += x[i] * std::cos (w * i); im += x[i] * std::sin (w * i); }
            const double a = std::sqrt (re * re + im * im);
            sum += a;
            weighted += a * k;
        }
        return weighted / sum;
    };
    const auto small = solo (4.0f, 0.0f), plain = solo (0.0f, 0.0f), big = solo (-4.0f, 0.0f), shaky = solo (0.0f, 100.0f);
    const double c1 = centre (big), c2 = centre (plain), c3 = centre (small);
    const double n1 = heard (big.getReadPointer (0), 48000, 24000), n2 = heard (plain.getReadPointer (0), 48000, 24000), n3 = heard (small.getReadPointer (0), 48000, 24000);
    check (c1 < c2 * 0.97 && c3 > c2 * 1.03, "Carácter: el timbre va de oscuro a claro ("_u + juce::String (c1, 2) + ", " + juce::String (c2, 2) + ", " + juce::String (c3, 2) + ")");
    check (std::abs (n1 - 59.0) < 0.1 && std::abs (n2 - 59.0) < 0.1 && std::abs (n3 - 59.0) < 0.1, "Carácter: y la nota no cambia"_u);
    double lo = 200.0, hi = 0.0, early = 0.0;
    for (int i = 48000; i < 90000; i += 1500)
        if (const double n = heard (shaky.getReadPointer (0), i, 3000); n > 0.0) { lo = std::min (lo, n); hi = std::max (hi, n); }
    early = heard (shaky.getReadPointer (0), 4800, 6000);
    check (hi - lo > 0.4 && hi - lo < 1.3 && std::abs (early - 59.0) < 0.15, "Carácter: el vibrato propio mueve "_u + juce::String (hi - lo, 2) + " semitonos, y no al empezar la nota");

    // Mute, solo y nivel general; un solo por voz suma lo mismo que todas juntas (instancia por voz).
    auto make4 = [] { auto p = make (0b1111); set (*p, "leadLevel", -60.0f); return p; };
    const auto tone = steady (1.0, hz (60));
    auto p = make4();
    const auto full = run (*p, tone, { block });
    juce::AudioBuffer<float> sum (full.getNumChannels(), full.getNumSamples());
    sum.clear();
    for (int v = 1; v <= 4; ++v)
    {
        auto q = make4();
        set (*q, "h" + juce::String (v) + "Solo", 1.0f);
        const auto one = run (*q, tone, { block });
        for (int c = 0; c < 2; ++c) sum.addFrom (c, 0, one, c, 0, one.getNumSamples());
    }
    float worst = 0.0f;
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < full.getNumSamples(); ++i) worst = std::max (worst, std::abs (full.getSample (c, i) - sum.getSample (c, i)));
    check (worst < 1.0e-5f, "Mezcla: cuatro instancias, cada una con su voz en solo, suman lo mismo que una ("_u + juce::String (worst, 7) + ")");
    auto q = make4();
    for (int v = 1; v <= 4; ++v) set (*q, "h" + juce::String (v) + "Mute", 1.0f);
    const auto silent = run (*q, tone, { block });
    auto low = make4();
    set (*low, "harmonyLevel", -20.0f);
    const auto soft = run (*low, tone, { block });
    check (silent.getMagnitude (0, 0, silent.getNumSamples()) == 0.0f && std::abs (soft.getRMSLevel (0, 24000, 24000) / full.getRMSLevel (0, 24000, 24000) - 0.1f) < 0.002f, "Mezcla: mute calla y el nivel de las armonías baja las cuatro"_u);
}

/** Carácter en Pista: cambia timbre y vibrato, no la nota ni el nivel, y vuelve igual al reabrir. */
void testCharacterTrack()
{
    FakeHead head;
    const auto song = testSong();
    const std::vector<float> none (song.size(), 0.0f);
    auto p = makeTrack (head);
    allModes (*p, vc::VoiceMode::Off);
    set (*p, "h1Mode", 1.0f);
    set (*p, "h1Semitones", 4.0f);
    p->track.arm();
    playSong (*p, head, song, 0, (int) song.size());
    stopSong (*p, head);
    const auto with = [&] (VocalChiefProcessor& q, float timbre, float vibrato) {
        set (q, "h1Timbre", timbre);
        set (q, "h1Vibrato", vibrato);
        q.track.waitUntilReady (patient (30000));
        return playSong (q, head, none, 0, (int) song.size());
    };
    // Reparto de la energía por armónicos de la nota cantada (La3 + 4 = Do#4).
    const auto centre = [] (const juce::AudioBuffer<float>& b) {
        const auto* x = b.getReadPointer (0) + (int) (0.8 * sr);
        double sum = 0.0, weighted = 0.0;
        for (int k = 1; k * hz (61) < 9000.0; ++k)
        {
            const double w = juce::MathConstants<double>::twoPi * k * hz (61) / sr;
            double re = 0.0, im = 0.0;
            for (int i = 0; i < 24000; ++i) { re += x[i] * std::cos (w * i); im += x[i] * std::sin (w * i); }
            const double a = std::sqrt (re * re + im * im);
            sum += a;
            weighted += a * k;
        }
        return weighted / sum;
    };
    const auto level = [] (const juce::AudioBuffer<float>& b) { return juce::Decibels::gainToDecibels (b.getRMSLevel (0, (int) (0.7 * sr), (int) (0.7 * sr))); };
    const auto plain = with (*p, 0.0f, 0.0f), small = with (*p, 4.0f, 0.0f), big = with (*p, -4.0f, 0.0f);
    const double c0 = centre (plain), c1 = centre (small), c2 = centre (big);
    check (c2 < c0 * 0.97 && c1 > c0 * 1.03, "Carácter en Pista: de oscuro a claro ("_u + juce::String (c2, 2) + ", " + juce::String (c0, 2) + ", " + juce::String (c1, 2) + ")");
    const float n0 = noteIn (plain, 0.7, 1.4), n1 = noteIn (small, 0.7, 1.4), n2 = noteIn (big, 0.7, 1.4);
    const float d1 = level (small) - level (plain), d2 = level (big) - level (plain);
    check (std::abs (n1 - n0) < 0.1f && std::abs (n2 - n0) < 0.1f && std::abs (d1) < 3.0f && std::abs (d2) < 3.0f,
           "Carácter en Pista: misma nota, y el nivel se mueve "_u + juce::String (d2, 2) + " y " + juce::String (d1, 2) + " dB");
    const auto shaky = with (*p, 0.0f, 100.0f);
    double lo = 200.0, hi = 0.0;
    for (int i = (int) (0.95 * sr); i < (int) (1.4 * sr); i += 1200)
        if (const double n = heard (shaky.getReadPointer (0), i, 3000); n > 0.0) { lo = std::min (lo, n); hi = std::max (hi, n); }
    check (hi - lo > 0.4 && hi - lo < 1.3, "Carácter en Pista: el vibrato mueve "_u + juce::String (hi - lo, 2) + " semitonos");
    const auto both = with (*p, 2.0f, 50.0f);
    juce::MemoryBlock saved;
    p->getStateInformation (saved);
    auto q = makeTrack (head);
    q->setStateInformation (saved.getData(), (int) saved.getSize());
    q->track.waitUntilReady (patient (30000));
    const auto again = playSong (*q, head, none, 0, (int) song.size());
    float worst = 0.0f;
    for (int i = 0; i < both.getNumSamples(); ++i) worst = std::max (worst, std::abs (both.getSample (0, i) - again.getSample (0, i)));
    check (worst < 1.0e-5f, "Carácter en Pista: al reabrir suena igual (diferencia "_u + juce::String (worst, 6) + ")");
    p->setPlayHead (nullptr);
    q->setPlayHead (nullptr);
}

void testPresets()
{
    auto p = make (0b1111);
    p->presets.folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("vc_presets", "");
    set (*p, "key", 7.0f);
    set (*p, "h1Mute", 1.0f);
    const auto text = [&] { juce::String t; for (auto* q : p->getParameters()) t << q->getValue() << " "; return t; };
    std::set<juce::String> different;
    for (int i = 0; i < vc::Presets::factory().size(); ++i) { p->presets.loadFactory (i); different.insert (text()); }
    check ((int) different.size() == vc::Presets::factory().size() && p->state.getRawParameterValue ("key")->load() == 7.0f && p->state.getRawParameterValue ("h1Mute")->load() == 1.0f,
           "Presets: " + juce::String ((int) different.size()) + " de fábrica, distintos, sin tocar la tonalidad"_u);
    set (*p, "h2Timbre", 1.7f);
    set (*p, "h3Level", -13.5f);
    set (*p, "arrange", 3.0f);
    const auto mine = text();
    const bool saved = p->presets.save ("Mi coro ñ"_u);
    p->presets.loadFactory (0);
    const bool loaded = p->presets.user().size() == 1 && p->presets.loadUser (p->presets.user()[0]);
    check (saved && loaded && text() == mine, "Presets: uno propio se guarda y se recupera igual");
    p->presets.folder.getChildFile ("roto.vcpreset").replaceWithText ("arrange=nan h1Level=1e30 =3 h2Mode= x=1");
    p->presets.loadUser ("roto");
    bool sane = ! p->presets.save ("..\\fuera") && ! p->presets.save ("");
    for (auto* q : p->getParameters()) sane = sane && std::isfinite (q->getValue()) && q->getValue() >= 0.0f && q->getValue() <= 1.0f;
    check (sane, "Presets: un archivo estropeado o un nombre no válido no hacen daño"_u);
    p->presets.folder.deleteRecursively();

    // La ventana se amplía sin deformarse y recuerda su tamaño.
    std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
    ed->setSize (1350, 900);
    ed.reset();
    juce::MemoryBlock state;
    p->getStateInformation (state);
    auto q = make (0);
    q->setStateInformation (state.getData(), (int) state.getSize());
    ed.reset (q->createEditor());
    auto& inside = dynamic_cast<VocalChiefWindow&> (*ed).content();
    check (ed->getWidth() == 1350 && ed->getHeight() == 900 && inside.getWidth() == 900 && inside.getHeight() == 600, "Ventana: se amplía y recuerda su tamaño"_u);
    ed.reset();
}

/** Reabrir un proyecto con frases rehechas: suena igual, también con timbre propio (KI-026). Solo se admite el residuo que deja
    una frase cambiada al entrar la siguiente: el método arrastra algo de memoria al calcular la voz entera. */
void testReopenPatched()
{
    using Track = vc::TrackMode;
    // Ocho notas sueltas, una por compás: cada una es una frase y se puede rehacer sola.
    std::vector<float> song ((size_t) (16.5 * sr), 0.0f);
    const int tune[] = { 64, 60, 65, 67, 60, 64, 57, 62 };
    for (int k = 0; k < 8; ++k)
    {
        const auto note = steady (1.4, hz (tune[k]));
        std::copy (note.begin(), note.end(), song.begin() + (long) ((k * 2 + 0.2) * sr));
    }
    FakeHead head;
    head.song = true;
    auto p = makeTrack (head);
    allModes (*p, vc::VoiceMode::Diatonic);
    set (*p, "chords", (float) (int) vc::ChordSource::Written);
    p->harmony.setText ("C | Am | F | G7");
    set (*p, "arrange", 2.0f);
    set (*p, "h1Timbre", 3.0f);
    p->track.arm();
    playWith (*p, head, song, {});
    const auto ready = [] (VocalChiefProcessor& q) { for (int i = 0; i < 2; ++i) { q.updateHarmony(); q.track.waitUntilReady (patient (30000)); } return q.track.settings().arranged; };
    const auto a = ready (*p);
    if (a == nullptr || a->groups.size() < 4) { check (false, "Reabrir: sin reparto"); return; }
    auto list = *p->track.notes();
    Track::choose (list, *a, 1, 3, Track::options (*a, 1)[3]);
    for (auto& n : list) if (n.sung.first >= a->events[(size_t) a->groups[2].begin].first) { n.voice[0].note = 72; break; } // H1, con timbre, también cambia
    p->track.edit (list);
    ready (*p);
    const auto before = playWith (*p, head, song, {});
    juce::MemoryBlock saved;
    p->getStateInformation (saved);
    p->setPlayHead (nullptr);
    const auto find = [] (const juce::MemoryBlock& b) {
        const std::string all (static_cast<const char*> (b.getData()), b.getSize());
        return all.rfind ("VCTONOS1");
    };
    const auto reopened = [&] (const juce::MemoryBlock& state, juce::MemoryBlock* again) {
        FakeHead other;
        other.song = true;
        auto q = makeTrack (other);
        q->setStateInformation (state.getData(), (int) state.getSize());
        ready (*q);
        const auto after = playWith (*q, other, song, {});
        if (again != nullptr) q->getStateInformation (*again);
        q->setPlayHead (nullptr);
        float worst = 0.0f;
        for (int ch = 0; ch < before.getNumChannels(); ++ch)
            for (int i = 0; i < std::min (before.getNumSamples(), after.getNumSamples()); ++i)
                worst = std::max (worst, std::abs (before.getSample (ch, i) - after.getSample (ch, i)));
        return worst;
    };
    juce::MemoryBlock again;
    const auto at = find (saved);
    const float same = reopened (saved, &again);
    check (at != std::string::npos && same < 0.001f, "Reabrir: con frases rehechas suena igual (diferencia "_u + juce::String (same, 7) + ")");
    check (find (again) != std::string::npos && reopened (again, nullptr) < 0.001f, "Reabrir: y también al guardarlo y abrirlo otra vez"_u);
    if (at == std::string::npos) return;
    // Sin ese dato (proyecto de la 0.13.0) o estropeado, se abre como siempre.
    auto old = saved;
    static_cast<char*> (old.getData())[at] = 'x';
    const float without = reopened (old, nullptr);
    auto broken = saved;
    std::memset (static_cast<char*> (broken.getData()) + at + 16, 0xff, 600);
    const float bad = reopened (broken, nullptr);
    check (without > 5.0f * same && without < 0.05f && bad < 0.05f, "Reabrir: sin el dato o estropeado, se calcula de nuevo ("_u + juce::String (without, 5) + ", " + juce::String (bad, 5) + ")");
}

/** Archivo arrastrado y acordes escritos sin haber reproducido, con el cursor lejos (KI-025). */
void testChordsBeforePlaying()
{
    std::vector<float> song ((size_t) (4.0 * sr), 0.0f);
    const auto la3 = steady (3.0, hz (57));
    std::copy (la3.begin(), la3.end(), song.begin() + (long) (0.5 * sr));
    const auto file = juce::File::createTempFile ("wav");
    {
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::OutputStream> os = file.createOutputStream();
        auto w = wav.createWriterFor (os, juce::AudioFormatWriterOptions().withSampleRate (sr).withNumChannels (1).withBitsPerSample (24));
        const float* ch[1] = { song.data() };
        w->writeFromFloatArrays (ch, 1, (int) song.size());
    }
    FakeHead head;
    head.song = true;
    head.sample = 0;
    head.cursor = 22.5;
    auto p = makeTrack (head);
    set (*p, "h1Mode", 2.0f);
    set (*p, "h1Degrees", (float) (2 - VocalChiefProcessor::firstDegree));
    set (*p, "chords", (float) (int) vc::ChordSource::Written);
    p->harmony.setText ("F | A");
    juce::AudioBuffer<float> b (p->getTotalNumOutputChannels(), block);
    b.clear();
    juce::MidiBuffer m;
    p->processBlock (b, m);
    p->track.loadFile (file, 0.0);
    for (int i = 0; i < 3; ++i) { p->updateHarmony(); p->track.waitUntilReady (patient (20000)); }
    const auto cut = [&] {
        const auto list = *p->track.notes();
        if (list.size() != 1) return -1.0;
        const auto parts = vc::TrackMode::pieces (p->track.settings(), *p->track.score(), 0, list[0]);
        return parts.size() == 2 ? parts[1].first * p->track.score()->contour.hop : -1.0;
    };
    const double still = cut();
    playWith (*p, head, song, {});
    for (int i = 0; i < 2; ++i) { p->updateHarmony(); p->track.waitUntilReady (patient (20000)); }
    const double played = cut();
    check (std::abs (still - 2.0) < 0.01 && std::abs (played - 2.0) < 0.01, "Pista sin reproducir, con el cursor lejos: el acorde cambia en el segundo "_u + juce::String (still, 2) + ", y tras reproducir en el " + juce::String (played, 2));
    p->setPlayHead (nullptr);
    file.deleteFile();
}

/** Pasar a mano por los acordes escritos, con la canción parada (RF-PRG-05). */
void testPanels()
{
    auto p = make (0);
    set (*p, "arrange", 1.0f); // con reparto, también está el botón de las alternativas
    std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
    auto& inside = dynamic_cast<VocalChiefWindow&> (*ed).content();
    const auto press = [&] (const juce::String& start) {
        for (auto* c : inside.getChildren())
            if (auto* b = dynamic_cast<juce::TextButton*> (c); b != nullptr && b->isVisible() && b->getButtonText().startsWith (start)) { b->onClick(); return true; }
        return false;
    };
    // Lo que asoma: lo que esté por delante del panel abierto y encima de él, salvo su «Volver».
    const auto showing = [&] {
        juce::String s;
        int panel = -1;
        for (int i = 0; i < inside.getNumChildComponents(); ++i)
            if (auto* c = inside.getChildComponent (i); c->isVisible() && c->getWidth() * c->getHeight() > 300000) panel = i;
        if (panel < 0) return juce::String ("sin panel");
        for (int i = panel + 1; i < inside.getNumChildComponents(); ++i)
            if (auto* c = inside.getChildComponent (i); c->isVisible() && c->getBounds().intersects (inside.getChildComponent (panel)->getBounds()))
                if (auto* b = dynamic_cast<juce::TextButton*> (c); b == nullptr || b->getButtonText() != "Volver")
                    s << (b != nullptr ? b->getButtonText() : c->getName()) << " ";
        return s;
    };
    const juce::String names[] = { "Acordes", "Alternativas", "Carácter"_u };
    juce::String bad;
    for (const auto& first : names)
        for (const auto& second : names)
            for (const auto& n : { first, second })
            {
                if (! press (n)) bad << "falta " << n << "; ";
                if (const auto s = showing(); s.isNotEmpty()) bad << first << " > " << second << ": " << s << "; ";
                press ("Volver");
            }
    check (bad.isEmpty(), "Ventana: al abrir un panel tras otro no asoma ningún botón de detrás "_u + bad);
}

void testHandSteps()
{
    auto p = make (0);
    allModes (*p, vc::VoiceMode::Off);
    set (*p, "h1Mode", 2.0f);
    set (*p, "h1Degrees", (float) (2 - VocalChiefProcessor::firstDegree));
    set (*p, "natural", 0.0f);
    set (*p, "chords", (float) (int) vc::ChordSource::Best);
    p->harmony.setText ("Am | A A | - | F");
    const auto tone = steady (0.4, hz (57));
    const auto sung = [&] { run (*p, tone, { block }); return p->telemetry.voiceNote[0].load(); };
    juce::String names = p->chordName();
    const int n0 = sung();
    p->stepChord (1);
    const int n1 = sung();
    names << p->chordName() << " ";
    p->stepChord (1);
    const int n2 = sung();
    names << p->chordName() << " ";
    p->stepChord (1);
    sung();
    names << p->chordName() << " ";
    p->stepChord (1);
    sung();
    names << p->chordName();
    check (names == "Am A F Am" && n0 == 60 && n1 == 60 && n2 == 61, "A mano: pasa por los acordes escritos, sin repetidos, y la voz los sigue ("_u + names + ", " + juce::String (n2) + ")");
    p->harmony.setLoop (false);
    p->stepChord (5);
    sung();
    const auto last = p->chordName();
    p->stepChord (-3);
    sung();
    check (last == "F" && p->chordName().isEmpty() && p->telemetry.handStep.load() == -1, "A mano: sin repetir se queda en el último, y hacia atrás deja de mandar"_u);

    set (*p, "stepByMidi", 1.0f);
    juce::MidiBuffer m;
    for (int k = 0; k < 3; ++k) m.addEvent (juce::MidiMessage::noteOn (1, 48 + 4 * k, (juce::uint8) 90), 1000 + 200 * k); // un acorde tocado cuenta una vez
    m.addEvent (juce::MidiMessage::controllerEvent (1, 64, 127), 12000);
    m.addEvent (juce::MidiMessage::controllerEvent (1, 64, 127), 12100);
    m.addEvent (juce::MidiMessage::controllerEvent (1, 64, 0), 12200);
    run (*p, tone, { block }, m);
    check (p->telemetry.handStep.load() == 1 && p->chordName() == "A" && p->telemetry.chordFrom.load() == (int) vc::ChordSource::Written, "A mano: una nota o un acorde MIDI pasa uno, y el pedal otro");

    FakeHead head;
    head.song = true;
    p->setPlayHead (&head);
    playSong (*p, head, tone, 0, 9600);
    check (p->telemetry.handStep.load() == -1 && p->chordName() == "Am", "A mano: al reproducir manda la canción"_u);
    p->setPlayHead (nullptr);
}

/** Vocal, consonante de 80 ms, vocal, respiración de 0,5 s y vocal. */
std::vector<float> breathySong()
{
    auto x = voice (2.4, [] (double t) { return t < 0.5 || (t > 0.58 && t < 1.1) || t > 1.7 ? hz (57) : 0.0; });
    std::mt19937 rng (3);
    std::normal_distribution<float> white;
    for (size_t i = 0; i < x.size(); ++i)
    {
        const double t = (double) i / sr;
        x[i] *= 2.0f;
        if (t > 0.51 && t < 0.57) x[i] += 0.08f * white (rng);
        if (t > 1.15 && t < 1.65) x[i] += 0.045f * white (rng);
    }
    return x;
}

/** Consonantes y respiraciones de cada voz (RF-VOC-06). */
void testNoises()
{
    const auto song = breathySong();
    struct Levels { float consonant, breath, vowel; };
    const auto measure = [] (const juce::AudioBuffer<float>& b, double late = 0.0) {
        const auto at = [&b] (double from, double to) { return b.getRMSLevel (0, (int) (from * sr), (int) ((to - from) * sr)); };
        return Levels { at (0.525 + late, 0.55 + late), at (1.3, 1.62), at (0.7, 1.0) };
    };
    const auto live = [&] (float consonants, float breaths) {
        auto p = make (0);
        allModes (*p, vc::VoiceMode::Off);
        set (*p, "h1Mode", 1.0f);
        set (*p, "h1Pan", 0.0f);
        set (*p, "leadLevel", -60.0f);
        set (*p, "h1Consonants", consonants);
        set (*p, "h1Breaths", breaths);
        return run (*p, song, { block });
    };
    const auto near1 = [] (float a, float b) { return std::abs (a / b - 1.0f) < 0.02f; };
    const auto a = measure (live (100, 100), 0.018), b = measure (live (100, 0), 0.018), c = measure (live (0, 100), 0.018); // en LIVE se oye un poco después
    check (a.breath > 0.001f && b.breath < 0.05f * a.breath && near1 (b.consonant, a.consonant) && near1 (b.vowel, a.vowel),
           "Ruidos en LIVE: sin respiraciones, siguen las consonantes ("_u + juce::String (a.breath, 4) + " a " + juce::String (b.breath, 5) + ")");
    check (c.consonant < 0.2f * a.consonant && near1 (c.breath, a.breath) && near1 (c.vowel, a.vowel),
           "Ruidos en LIVE: sin consonantes, siguen las respiraciones ("_u + juce::String (a.consonant, 4) + " a " + juce::String (c.consonant, 5) + ")");

    FakeHead head;
    const std::vector<float> none (song.size(), 0.0f);
    auto p = makeTrack (head);
    p->track.arm();
    playSong (*p, head, song, 0, (int) song.size());
    stopSong (*p, head);
    const auto track = [&] (VocalChiefProcessor& q, float consonants, float breaths) {
        set (q, "h1Consonants", consonants);
        set (q, "h1Breaths", breaths);
        q.track.waitUntilReady (patient (30000));
        stopSong (q, head); // que todas entren desde parado
        return playSong (q, head, none, 0, (int) song.size());
    };
    const auto whole = track (*p, 100, 100), quiet = track (*p, 100, 0), soft = track (*p, 0, 100);
    const auto d = measure (whole), e = measure (quiet), f = measure (soft);
    check (d.breath > 0.001f && e.breath < 0.02f * d.breath && near1 (e.consonant, d.consonant) && near1 (e.vowel, d.vowel),
           "Ruidos en Pista: sin respiraciones, siguen las consonantes ("_u + juce::String (d.breath, 4) + " a " + juce::String (e.breath, 5) + ")");
    check (f.consonant < 0.1f * d.consonant && near1 (f.breath, d.breath) && near1 (f.vowel, d.vowel), "Ruidos en Pista: sin consonantes, siguen las respiraciones ("_u + juce::String (d.consonant, 4) + " a " + juce::String (f.consonant, 5) + ")");
    const auto back = track (*p, 100, 100), some = track (*p, 60, 20);
    const auto worst = [] (const juce::AudioBuffer<float>& x, const juce::AudioBuffer<float>& y) {
        float w = 0.0f;
        for (int i = 0; i < x.getNumSamples(); ++i) w = std::max (w, std::abs (x.getSample (0, i) - y.getSample (0, i)));
        return w;
    };
    juce::MemoryBlock saved;
    p->getStateInformation (saved);
    auto q = makeTrack (head);
    q->setStateInformation (saved.getData(), (int) saved.getSize());
    q->track.waitUntilReady (patient (30000));
    const auto again = playSong (*q, head, none, 0, (int) song.size());
    check (worst (whole, back) < 1.0e-5f && worst (some, again) < 1.0e-5f, "Ruidos en Pista: al volver al 100 % y al reabrir suena igual ("_u + juce::String (worst (whole, back), 6) + ", " + juce::String (worst (some, again), 6) + ")");
    p->setPlayHead (nullptr);
    q->setPlayHead (nullptr);
}

/** Confianza de las notas detectadas y botón «Dudosas» (RF-UI-02). */
void testConfidence()
{
    // La3 larga, un gallo de 45 ms a otra altura, y Do4 larga.
    std::vector<float> song = steady (0.8, hz (57));
    song.insert (song.end(), 6000, 0.0f);
    const auto blip = voice (0.045, [] (double t) { return hz (66.0 + 40.0 * t); }), tail = steady (0.8, hz (60));
    song.insert (song.end(), blip.begin(), blip.end());
    song.insert (song.end(), 6000, 0.0f);
    song.insert (song.end(), tail.begin(), tail.end());
    FakeHead head;
    auto p = makeTrack (head);
    p->track.arm();
    playSong (*p, head, song, 0, (int) song.size());
    stopSong (*p, head);
    p->track.waitUntilReady (patient (30000));
    const auto s = p->track.score();
    const auto l = p->track.notes();
    juce::String all;
    int sure = 0, doubts = 0;
    for (const auto& n : *l)
    {
        const float k = vc::track::confidence (s->contour, n.sung, s->tuning);
        all << juce::roundToInt (100.0f * k) << " ";
        ((n.sung.last - n.sung.first) * s->contour.hop > 0.5 ? sure += k > 0.9f : doubts += k < vc::track::doubtful);
    }
    check (l->size() >= 3 && sure == 2 && doubts == (int) l->size() - 2, "Confianza: segura en las largas y con dudas en el gallo ("_u + all.trim() + ")");
    std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
    auto& window = dynamic_cast<VocalChiefWindow&> (*ed).content();
    window.showNotes (true);
    int before = -1, after = -1;
    for (auto* child : window.getChildren())
        if (auto* notes = dynamic_cast<NoteEditor*> (child))
        {
            before = notes->doubtful();
            auto next = *p->track.notes();
            for (auto& n : next) if ((n.sung.last - n.sung.first) * s->contour.hop < 0.5) n.corrected = true;
            p->track.edit (next);
            notes->refresh();
            after = notes->doubtful();
        }
    check (before == doubts && after == 0, "Confianza: el editor las cuenta, y una corregida deja de serlo"_u);
    ed.reset();
    p->setPlayHead (nullptr);
}

/** Base de la versión independiente (RF-HOST-06). */
void testReference()
{
    // 3 s de Do mayor a 44,1 kHz, en mono.
    const auto file = juce::File::createTempFile (".wav");
    {
        const double rate = 44100.0;
        juce::AudioBuffer<float> b (1, (int) (3.0 * rate));
        b.clear();
        for (int note : { 48, 60, 64, 67 })
        {
            const auto x = steady (3.0, hz (note), rate);
            for (int i = 0; i < b.getNumSamples(); ++i) b.addSample (0, i, 0.5f * x[(size_t) i]);
        }
        std::unique_ptr<juce::OutputStream> os = std::make_unique<juce::FileOutputStream> (file);
        juce::WavAudioFormat format;
        if (auto w = format.createWriterFor (os, juce::AudioFormatWriterOptions().withSampleRate (rate).withNumChannels (1).withBitsPerSample (24)))
            w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    }
    using Status = vc::Reference::Status;
    const auto loaded = [] (VocalChiefProcessor& p) {
        for (int i = 0; i < 1000 && (p.reference.status() == Status::Loading || p.reference.status() == Status::Empty); ++i) juce::Thread::sleep (10);
        return p.reference.status() == Status::Ready;
    };
    auto p = make (0);
    p->standalone = true;
    allModes (*p, vc::VoiceMode::Off);
    set (*p, "chords", (float) (int) vc::ChordSource::Written);
    p->harmony.setText ("Am | F");
    p->reference.tempo = 240.0f; // un compás por segundo
    const std::vector<float> none (24000, 0.0f);
    p->reference.load (file);
    const bool ready = loaded (*p);
    const auto stopped = run (*p, none, { block });
    p->reference.play (true);
    const auto first = run (*p, none, { 480 });
    const auto chord1 = p->chordName();
    const double beat = p->telemetry.ppq.load();
    run (*p, none, { 100, 1000 });
    run (*p, none, { 480 });
    const auto chord2 = p->chordName();
    check (ready && stopped.getMagnitude (0, stopped.getNumSamples()) == 0.0f && first.getRMSLevel (0, 12000, 12000) > 0.05f && std::abs (noteIn (first, 0.1, 0.5) - 48.0f) < 0.3f,
           "Base: se lee, espera parada y suena a su altura");
    check (chord1 == "Am" && chord2 == "F" && std::abs (beat - 2.0) < 0.05, "Base: hace de canción: "_u + chord1 + ", " + chord2 + " en el pulso " + juce::String (beat, 2));
    p->reference.play (false);
    const auto fading = run (*p, none, { block });
    const double at = p->reference.seconds();
    p->reference.seek (0.25);
    run (*p, none, { block });
    check (fading.getMagnitude (0, 0, 400) > 0.01f && fading.getMagnitude (0, 600, 20000) == 0.0f && maxStep (fading) < 1.3f * maxStep (first) && std::abs (at - 1.51) < 0.01
               && std::abs (p->reference.seconds() - 0.25) < 0.001,
           "Base: para en 10 ms sin clic y salta donde se le pide");

    // De oído, sin sidechain.
    set (*p, "chords", (float) (int) vc::ChordSource::Heard);
    p->reference.seek (0.0);
    p->reference.play (true);
    run (*p, std::vector<float> (96000, 0.0f), { 512 });
    const auto byEar = p->chordName();
    g_allocs = 0;
    juce::AudioBuffer<float> buf (channelsFor (*p), block);
    juce::MidiBuffer midi;
    g_armed = true;
    for (int i = 0; i < 100; ++i) { buf.clear(); p->processBlock (buf, midi); }
    g_armed = false;
    check (byEar == "C" && g_allocs.load() == 0, "Base: reconoce sus acordes de oído ("_u + byEar + ") y no reserva memoria en el audio (" + juce::String (g_allocs.load()) + ")");
    run (*p, std::vector<float> (96000, 0.0f), { 512 });
    check (! p->reference.playing() && p->reference.seconds() == 0.0, "Base: al acabar, para y vuelve al principio");

    // Modo Pista sin DAW: la base hace de canción.
    set (*p, "mode", 1.0f);
    set (*p, "h1Mode", 1.0f);
    set (*p, "h1Semitones", 7.0f);
    p->reference.level = -60.0f;
    p->track.arm();
    p->reference.play (true);
    const auto song = testSong();
    run (*p, song, { block });
    p->reference.play (false);
    run (*p, none, { block });
    p->track.waitUntilReady (patient (30000));
    p->reference.seek (0.0);
    run (*p, none, { block });
    p->reference.play (true);
    const auto harmonies = run (*p, std::vector<float> (song.size(), 0.0f), { block });
    check (p->track.overview() != nullptr && std::abs (noteIn (harmonies, 0.7, 1.4) - 64.0f) < 0.2f, "Base: el modo Pista captura y canta sin DAW");

    // Se guarda en la versión independiente; en un DAW no existe.
    p->reference.level = -7.0f;
    juce::MemoryBlock state;
    p->getStateInformation (state);
    auto q = make (0), daw = make (0);
    q->standalone = true;
    q->setStateInformation (state.getData(), (int) state.getSize());
    daw->setStateInformation (state.getData(), (int) state.getSize());
    const bool back = loaded (*q);
    check (back && q->reference.file() == file && q->reference.level.load() == -7.0f && q->reference.tempo.load() == 240.0f && daw->reference.status() == Status::Empty, "Base: se recupera al abrir, y en un DAW no aparece"_u);
    q->prepareToPlay (96000.0, block);
    juce::Thread::sleep (50);
    const bool rated = loaded (*q);
    check (rated && std::abs (q->reference.overview()->seconds - 3.0) < 0.001, "Base: cambia con la frecuencia de la interfaz");
    const auto junk = juce::File::createTempFile (".wav");
    junk.replaceWithText ("no es audio");
    q->reference.load (junk);
    for (int i = 0; i < 500 && q->reference.status() == Status::Loading; ++i) juce::Thread::sleep (10);
    run (*q, none, { block });
    check (q->reference.status() == Status::BadFile && ! q->reference.playing(), "Base: un archivo estropeado avisa y no rompe nada");
    q->reference.remove();
    p->reference.remove();
    file.deleteFile();
    junk.deleteFile();
}

/** Auditoría: `minutes` de sesión seguida, más deprisa que en directo: transporte, saltos, parámetros, tamaños de bloque, guardar y
    abrir, ventana y capturas. Memoria, tiempos y salida en cada décima parte. Devuelve true si todo va bien. */
bool endurance (double minutes, bool track, int seed)
{
    std::mt19937 rng ((unsigned) seed);
    const auto pick = [&rng] (int n) { return (int) (rng() % (unsigned) n); };
    const auto song = tuneSong();
    FakeHead head;
    head.song = true;
    auto p = track ? makeTrack (head) : make (0b1111, true);
    p->setPlayHead (&head);
    allModes (*p, vc::VoiceMode::Diatonic);
    set (*p, "chords", 1.0f);
    p->harmony.setText ("C | Am | F | G7");
    const long long total = (long long) (minutes * 60.0 * sr);
    const std::set<juce::String> fixed { "mode", "chords" };
    std::vector<juce::RangedAudioParameter*> params;
    for (auto* q : p->getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (q); r != nullptr && fixed.count (r->paramID) == 0) params.push_back (r);
    juce::AudioBuffer<float> buf (channelsFor (*p), 2048);
    std::unique_ptr<juce::AudioProcessorEditor> ed;
    juce::MemoryBlock initial;
    p->getStateInformation (initial);
    // Siempre lo mismo: los ajustes del principio y ocho segundos de canción. Lo mejor de tres.
    const auto probe = [&] (VocalChiefProcessor& q) {
        juce::MemoryBlock now;
        q.getStateInformation (now);
        if (! track) q.setStateInformation (initial.getData(), (int) initial.getSize());
        const bool was = head.playing;
        head.playing = true;
        double best = 1.0e30;
        for (int turn = 0; turn < 3; ++turn)
        {
            double sum = 0.0;
            for (int pos = 0; pos + 256 <= (int) (8.0 * sr); pos += 256)
            {
                buf.setSize (channelsFor (q), 256, false, false, true);
                buf.clear();
                head.sample = pos;
                q.getBusBuffer (buf, true, 0).copyFrom (0, 0, song.data() + pos, 256);
                juce::MidiBuffer none;
                const double c = threadCycles();
                q.processBlock (buf, none);
                sum += threadCycles() - c;
            }
            best = std::min (best, sum / (8.0 * sr));
        }
        head.playing = was;
        if (! track) q.setStateInformation (now.getData(), (int) now.getSize());
        return best;
    };
    long long done = 0, at = 0, bad = 0, allocations = 0;
    double firstMemory = 0.0, lastMemory = 0.0, firstTime = 0.0, lastTime = 0.0, loudest = 0.0;
    int lap = 0;
    head.playing = true;
    if (track) p->track.arm();
    for (int tenth = 0; tenth < 10; ++tenth)
    {
        double busy = 0.0;
        const long long from = done;
        while (done < total * (tenth + 1) / 10)
        {
            static constexpr int sizes[] = { 32, 64, 128, 256, 441, 512, 1024, 2048 };
            const int n = sizes[pick (8)];
            buf.setSize (channelsFor (*p), n, false, false, true);
            buf.clear();
            head.sample = at;
            auto in = p->getBusBuffer (buf, true, 0);
            for (int i = 0; i < n; ++i) in.setSample (0, i, song[(size_t) ((at + i) % (long long) song.size())]);
            if (! track)
            {
                auto side = p->getBusBuffer (buf, true, 1);
                for (int i = 0; i < n; ++i) side.setSample (0, i, song[(size_t) ((at + i + 9000) % (long long) song.size())]);
            }
            juce::MidiBuffer midi;
            if (pick (20) == 0) midi.addEvent (juce::MidiMessage::noteOn (1 + pick (4), 48 + pick (24), (juce::uint8) 90), pick (n));
            if (pick (20) == 0) midi.addEvent (juce::MidiMessage::allNotesOff (1), pick (n));
            const auto t = juce::Time::getHighResolutionTicks();
            g_allocs = 0;
            g_armed = true;
            p->processBlock (buf, midi);
            g_armed = false;
            allocations += g_allocs.load();
            busy += juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t);
            for (int c = 0; c < buf.getNumChannels(); ++c)
                for (int i = 0; i < n; ++i)
                {
                    const float x = buf.getSample (c, i);
                    bad += ! std::isfinite (x) || std::abs (x) > 8.0f;
                    if (std::isfinite (x)) loudest = std::max (loudest, (double) std::abs (x));
                }
            at += head.playing ? n : 0;
            done += n;
            if (at >= (long long) song.size()) at = 0;
            const int what = pick (4000);
            if (what < 40) { auto* q = params[(size_t) pick ((int) params.size())]; q->setValueNotifyingHost ((float) pick (1000) / 999.0f); }
            else if (what < 44) head.playing = ! head.playing;
            else if (what < 48) at = pick ((int) song.size());
            else if (what < 49) p->stepChord (pick (3) - 1);
            else if (what < 50) { juce::MemoryBlock s; p->getStateInformation (s); p->setStateInformation (s.getData(), (int) s.getSize()); }
            else if (what < 51) { ed.reset(); if (pick (2)) ed.reset (p->createEditor()); }
            else if (what < 52 && track && pick (4) == 0) p->track.arm();
            else if (what < 53 && track) { p->updateHarmony(); p->track.waitUntilReady (patient (3000)); }
            else if (what < 54) { p->updateHarmony(); p->applyPendingLatency(); }
            if (++lap % 512 == 0) juce::MessageManager::getInstance()->runDispatchLoopUntil (1);
        }
        // En igualdad de condiciones: sin ventana y con las voces al día.
        ed.reset();
        if (track) p->track.waitUntilReady (patient (30000));
        juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
        const double memory = privateMegabytes(), load = probe (*p);
        std::printf ("  %3d %%  memoria %.1f MB  CPU %.2f %%  ciclos por muestra, a igualdad de ajustes: %.0f\n", 10 * (tenth + 1), memory, 100.0 * busy * sr / (double) (done - from), load);
        if (tenth == 1) firstMemory = memory;
        lastMemory = memory;
    }
    // Contra una instancia recién creada, por turnos: así la carga del PC afecta a las dos por igual.
    auto fresh = track ? makeTrack (head) : make (0b1111, true);
    fresh->setPlayHead (&head);
    if (track) { juce::MemoryBlock s; p->getStateInformation (s); fresh->setStateInformation (s.getData(), (int) s.getSize()); fresh->track.waitUntilReady (longWait); }
    firstTime = lastTime = 1.0e30;
    for (int turn = 0; turn < 8; ++turn)
    {
        firstTime = std::min (firstTime, probe (*fresh));
        lastTime = std::min (lastTime, probe (*p));
    }
    fresh->setPlayHead (nullptr);
    p->setPlayHead (nullptr);
    check (bad == 0 && allocations == 0, juce::String (minutes, 0) + " min en " + (track ? "Pista" : "LIVE") + ": salida siempre válida (pico "_u + juce::String (loudest, 2) + "), " + juce::String (allocations) + " reservas en el audio");
    check (sanitized || lastMemory - firstMemory < 15.0, "Memoria estable: " + juce::String (firstMemory, 1) + " a " + juce::String (lastMemory, 1) + " MB");
    check (lastTime < 1.25 * firstTime, "Sin perder velocidad: " + juce::String (lastTime, 0) + " ciclos por muestra; una instancia nueva, " + juce::String (firstTime, 0));
    return failures == 0;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juce;
    if (argc > 1 && juce::String (argv[1]).startsWith ("--snapshot")) // las capturas van a la guía: que ponga VST3
        juce::AudioProcessor::setTypeOfNextNewPlugin (juce::AudioProcessor::wrapperType_VST3);
    if (argc > 2 && juce::String (argv[1]) == "--snapshot")
    {
        // Captura de la ventana cantando La3: H1-H2 diatónicas, H3 por MIDI, H4 a intervalo fijo.
        auto p = make (0b0101);
        set (*p, "outputMode", 1);
        set (*p, "h3Mode", 3);
        set (*p, "h4Mode", 1);
        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::noteOn (1, 53, (juce::uint8) 100), 0);
        if (argc > 3 && juce::String (argv[3]) == "reparto")
        {
            allModes (*p, vc::VoiceMode::Diatonic);
            set (*p, "arrange", 2.0f);
        }
        else if (argc > 3) // «live»: siguiendo la escala de Ableton
        {
            set (*p, "keyFromLive", 1.0f);
            sendKey (*p->link, 1, 9, 0b010110101101);
        }
        run (*p, steady (0.5, hz (57)), { block }, midi);
        std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        juce::File out (juce::String::fromUTF8 (argv[2]));
        out.deleteFile();
        juce::FileOutputStream os (out);
        juce::PNGImageFormat().writeImageToStream (img, os);
        ed.reset();
        return 0;
    }
    if (argc > 2 && (juce::String (argv[1]) == "--snapshot-alternativas" || juce::String (argv[1]) == "--snapshot-caracter" || juce::String (argv[1]) == "--snapshot-mapa"))
    {
        // Las ventanas nuevas y el mapa con ocho segundos de canción: <png> [live]
        const auto what = juce::String (argv[1]).fromLastOccurrenceOf ("-", false, false);
        const auto song = tuneSong();
        FakeHead head;
        head.song = true;
        const bool live = argc > 3 || what == "mapa";
        auto p = live ? make (0b1111) : makeTrack (head);
        allModes (*p, vc::VoiceMode::Diatonic);
        set (*p, "chords", (float) (int) vc::ChordSource::Written);
        p->harmony.setText ("C | Am | F | G7");
        set (*p, "arrange", 2.0f);
        p->setPlayHead (&head);
        if (! live)
        {
            p->track.arm();
            playWith (*p, head, song, {});
            p->updateHarmony();
            p->track.waitUntilReady (patient (30000));
        }
        std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
        auto& window = dynamic_cast<VocalChiefWindow&> (*ed).content();
        if (what == "alternativas")
        {
            if (live) { p->setLiveAlternative (9 * 9 + 2, 1); run (*p, steady (0.4, hz (64)), { block }); }
            window.showOptions (true);
            if (! live)
            {
                window.optionsPanel().select (1);
                window.optionsPanel().choose (1);
                p->track.waitUntilReady (patient (30000));
                p->track.setFavourite (0, std::make_shared<vc::TrackMode::Favourite> (vc::TrackMode::Favourite { 1, 0, vc::TrackMode::picksOf (*p->track.notes()) }));
            }
        }
        if (what == "caracter") { window.showCharacter (true); window.characterPanel().choose (1); }
        if (what == "mapa")
        {
            // En tiempo real, para que el mapa se llene como en el DAW.
            head.playing = true;
            const auto start = juce::Time::getMillisecondCounterHiRes();
            for (int pos = 0; pos < (int) (8.5 * sr) && pos + 480 <= (int) song.size(); pos += 480)
            {
                head.sample = pos;
                juce::AudioBuffer<float> b (channelsFor (*p), 480);
                b.clear();
                b.copyFrom (0, 0, song.data() + pos, 480);
                juce::MidiBuffer m;
                p->processBlock (b, m);
                while (juce::Time::getMillisecondCounterHiRes() - start < 1000.0 * pos / sr) juce::MessageManager::getInstance()->runDispatchLoopUntil (5);
            }
        }
        if (what != "mapa") juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        juce::File out (juce::String::fromUTF8 (argv[2]));
        out.deleteFile();
        juce::FileOutputStream os (out);
        juce::PNGImageFormat().writeImageToStream (img, os);
        ed.reset();
        p->setPlayHead (nullptr);
        return 0;
    }
    if (argc > 2 && juce::String (argv[1]) == "--snapshot-acordes")
    {
        // Ventana de acordes: <png> [de oído]
        FakeHead head;
        head.song = head.playing = true;
        auto p = make (0b0101);
        p->setPlayHead (&head);
        set (*p, "chords", argc > 3 ? 5.0f : 1.0f);
        p->harmony.setText ("Am | F G | C:3 G7 | %\nAm | Dm7 | E7sus4 E7 | Am");
        auto notes = chordMidi ({ 45, 57, 60, 64 }, 0, 90000);
        notes.addEvents (chordMidi ({ 41, 57, 60, 65 }, 96000, 90000), 0, -1, 0);
        for (int pos = 0; pos < 240000; pos += 480)
        {
            head.sample = pos;
            juce::AudioBuffer<float> b (channelsFor (*p), 480);
            b.clear();
            juce::MidiBuffer m;
            m.addEvents (notes, pos, 480, -pos);
            p->processBlock (b, m);
        }
        p->updateHarmony();
        std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
        dynamic_cast<VocalChiefWindow*> (ed.get())->content().showChords (true);
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        juce::File out (juce::String::fromUTF8 (argv[2]));
        out.deleteFile();
        juce::FileOutputStream os (out);
        juce::PNGImageFormat().writeImageToStream (img, os);
        ed.reset();
        p->setPlayHead (nullptr);
        return 0;
    }
    if (argc > 3 && juce::String (argv[1]) == "--resistencia") // <minutos> <0 LIVE, 1 Pista> [semilla]
    {
        std::setvbuf (stdout, nullptr, _IONBF, 0);
        return endurance (juce::String (argv[2]).getDoubleValue(), juce::String (argv[3]).getIntValue() == 1, argc > 4 ? juce::String (argv[4]).getIntValue() : 1) ? 0 : 1;
    }
    if (argc > 2 && juce::String (argv[1]) == "--memoria") // <segundos de voz>: RNF-12 y RNF-13
    {
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        const double empty = privateMegabytes();
        FakeHead head;
        auto p = makeTrack (head);
        const double open = privateMegabytes(), took = juce::Time::getMillisecondCounterHiRes() - t0;
        std::printf ("abrir: %.1f MB, %.0f ms\n", open - empty, took);
        const auto one = tuneSong();
        std::vector<float> song;
        while (song.size() < (size_t) (juce::String (argv[2]).getDoubleValue() * sr)) song.insert (song.end(), one.begin(), one.end());
        allModes (*p, vc::VoiceMode::Diatonic);
        p->track.arm();
        playSong (*p, head, song, 0, (int) song.size(), 1024);
        stopSong (*p, head);
        double peak = 0.0;
        const auto wait = [&] (const char* what) {
            for (int i = 0; i < 60000 && ! p->track.waitUntilReady (400); ++i) peak = std::max (peak, privateMegabytes());
            juce::Thread::sleep (300);
            std::printf ("%s: %.1f MB, pico %.1f MB\n", what, privateMegabytes() - empty, peak - empty);
        };
        wait ("voz lista");
        for (int k = 0; k < 6; ++k) { set (*p, "h1Degrees", (float) (k + 2)); set (*p, "h2Timbre", (float) k * 0.3f); wait ("cambio"); }
        std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
        wait ("con ventana");
        ed.reset();
        p->setPlayHead (nullptr);
        return 0;
    }
    if (argc > 2 && juce::String (argv[1]) == "--snapshot-base")
    {
        // Versión independiente con una base: <png> <wav> [ventana principal]
        auto p = make (0);
        p->standalone = true;
        p->reference.load (juce::File (juce::String::fromUTF8 (argv[3])));
        for (int i = 0; i < 1000 && p->reference.status() == vc::Reference::Status::Loading; ++i) juce::Thread::sleep (10);
        p->reference.play (true);
        run (*p, steady (3.0, hz (57)), { block });
        std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
        if (argc < 5) dynamic_cast<VocalChiefWindow&> (*ed).content().showReference (true);
        juce::File out (juce::String::fromUTF8 (argv[2]));
        out.deleteFile();
        juce::FileOutputStream os (out);
        juce::PNGImageFormat().writeImageToStream (ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f), os);
        ed.reset();
        return 0;
    }
    if (argc > 2 && juce::String (argv[1]) == "--huella")
    {
        // Resumen exacto del sonido con un audio real, en Pista (con retoques) y en LIVE: dos versiones que suenan igual dan lo mismo.
        const auto digest = [] (const juce::AudioBuffer<float>& b) {
            juce::uint64 h = 1469598103934665603ull;
            for (int c = 0; c < b.getNumChannels(); ++c)
                for (int i = 0; i < b.getNumSamples(); ++i)
                {
                    juce::uint32 v;
                    const float x = b.getSample (c, i);
                    std::memcpy (&v, &x, 4);
                    h = (h ^ v) * 1099511628211ull;
                }
            return juce::String::toHexString ((juce::int64) h) + " " + juce::String (b.getRMSLevel (0, 0, b.getNumSamples()), 5);
        };
        const juce::File file (juce::String::fromUTF8 (argv[2]));
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
        juce::AudioBuffer<float> audio (1, (int) reader->lengthInSamples);
        reader->read (&audio, 0, audio.getNumSamples(), 0, true, false);
        const std::vector<float> x (audio.getReadPointer (0), audio.getReadPointer (0) + audio.getNumSamples());
        FakeHead head;
        auto p = makeTrack (head);
        allModes (*p, vc::VoiceMode::Diatonic);
        set (*p, "h2Mode", 1.0f);
        set (*p, "key", 9.0f);
        set (*p, "hardness", 30.0f);
        p->track.loadFile (file, 0.0);
        p->track.waitUntilReady (longWait);
        std::printf ("pista %s\n", digest (playSong (*p, head, x, 0, (int) x.size())).toRawUTF8());
        auto l = *p->track.notes();
        for (size_t i = 0; i < l.size(); ++i)
        {
            auto& v = l[i].voice[i % 4];
            if (i % 5 == 0) v.note = l[i].sung.midi + 4;
            if (i % 7 == 1) v.mute = true;
            if (i % 5 == 2) v.gain = -6.0f;
            if (i % 5 == 3) v.vibrato = 1.6f;
        }
        for (int i = 1; i < (int) l.size(); i += 4) vc::TrackMode::moveTime (l, *p->track.score(), { i }, i % 4, vc::track::Timeline::Edge::End, 0.08);
        p->track.edit (l);
        p->track.waitUntilReady (longWait);
        std::printf ("retocada %s\n", digest (playSong (*p, head, x, 0, (int) x.size())).toRawUTF8());
        p->setPlayHead (nullptr);
        p = make (15);
        set (*p, "h3Mode", 3.0f);
        juce::MidiBuffer midi;
        for (int i = 0; i < 10; ++i)
        {
            midi.addEvent (juce::MidiMessage::noteOn (1, 52 + i, (juce::uint8) 90), i * 20000 + 137);
            midi.addEvent (juce::MidiMessage::noteOff (1, 52 + i), i * 20000 + 15137);
        }
        std::printf ("live %s\n", digest (run (*p, x, { block }, midi)).toRawUTF8());
        return 0;
    }
    if (argc > 4 && juce::String (argv[1]) == "--medir-acordes")
    {
        // Acordes de oído sobre GuitarSet, con el plugin entero: <carpeta> <parte> <partes>. Una línea por canción:
        // nombre, segundos comparados, aciertos mayor/menor, aciertos tras escribirlos por pulsos, tonalidad.
        const juce::File root (juce::String::fromUTF8 (argv[2]));
        const int part = juce::String (argv[3]).getIntValue(), of = juce::String (argv[4]).getIntValue();
        const auto keys = juce::StringArray::fromLines (root.getChildFile ("csv/tonalidades.csv").loadFileAsString());
        for (int k = part; k < keys.size(); k += of)
        {
            const auto info = juce::StringArray::fromTokens (keys[k], ",", "");
            if (info.size() < 4) continue;
            juce::AudioFormatManager formats;
            formats.registerBasicFormats();
            std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (root.getChildFile ("audio_mono-mic/" + info[0] + "_mic.wav")));
            if (reader == nullptr) continue;
            const int size = (int) reader->lengthInSamples;
            juce::AudioBuffer<float> audio (1, size);
            reader->read (&audio, 0, size, 0, true, false);
            const double rate = reader->sampleRate;
            FakeHead head;
            head.song = head.playing = true;
            head.rate = rate;
            head.tempo = info[0].fromFirstOccurrenceOf ("-", false, false).getDoubleValue();
            auto p = make (0, true, false, rate);
            allModes (*p, vc::VoiceMode::Off);
            set (*p, "chords", 5.0f);
            p->setPlayHead (&head);
            juce::AudioBuffer<float> buf (channelsFor (*p), 512);
            juce::MidiBuffer none;
            for (int pos = 0; pos + 512 <= size; pos += 512)
            {
                buf.clear();
                head.sample = pos;
                for (int c = 0; c < 2; ++c) p->getBusBuffer (buf, true, 1).copyFrom (c, 0, audio, 0, pos, 512);
                p->processBlock (buf, none);
                if (pos % 51200 == 0) p->updateHarmony();
            }
            head.playing = false;
            for (int i = 0; i < 3; ++i) { buf.clear(); p->processBlock (buf, none); p->updateHarmony(); }
            const double bps = head.tempo / 60.0;
            const auto direct = p->harmony.view (0.0, 1.0e5).heard;
            p->findKey();
            const bool keyOk = (int) p->state.getRawParameterValue ("key")->load() == info[1].getIntValue() && (int) p->state.getRawParameterValue ("scale")->load() == info[2].getIntValue();
            p->harmony.writeReceived();
            const auto start = (p->harmony.start() - 1) * 4.0;
            const auto written = p->harmony.progression();
            double total = 0.0, ok = 0.0, okWritten = 0.0;
            for (const auto& line : juce::StringArray::fromLines (root.getChildFile ("csv/" + info[0] + ".csv").loadFileAsString()))
            {
                const auto f = juce::StringArray::fromTokens (line, ",", "");
                if (f.size() < 4 || (f[3] != "M" && f[3] != "m")) continue;
                const auto right = [&] (const vc::harmony::Chord* c) { return c != nullptr && c->root == f[2].getIntValue() && c->third == (f[3] == "M" ? 4 : 3) && c->fifth != 6; };
                for (double t = f[0].getDoubleValue() + 0.005; t < f[1].getDoubleValue(); t += 0.01)
                {
                    total += 0.01;
                    const auto* s = vc::harmony::spanAt (direct, t * bps);
                    ok += right (s != nullptr ? &s->chord : nullptr) ? 0.01 : 0.0;
                    okWritten += right (written.at (t * bps, start, false)) ? 0.01 : 0.0;
                }
            }
            std::printf ("%s %.2f %.2f %.2f %d\n", info[0].toRawUTF8(), total, ok, okWritten, keyOk ? 1 : 0);
            p->setPlayHead (nullptr);
        }
        return 0;
    }
    if (argc > 3 && juce::String (argv[1]) == "--reparto")
    {
        // Una voz real con acompañamiento: <wav> <prefijo>. Escribe la mezcla con varios repartos y cuenta sus problemas.
        const juce::File file (juce::String::fromUTF8 (argv[2]));
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
        FakeHead head;
        head.song = true;
        head.tempo = 60.0;
        const double rate = reader->sampleRate;
        head.rate = rate;
        juce::AudioBuffer<float> audio (1, (int) reader->lengthInSamples);
        reader->read (&audio, 0, audio.getNumSamples(), 0, true, false);
        const std::vector<float> x (audio.getReadPointer (0), audio.getReadPointer (0) + audio.getNumSamples());
        auto p = makeTrack (head, rate);
        allModes (*p, vc::VoiceMode::Diatonic);
        p->track.loadFile (file, 0.0);
        const auto ready = [&] { for (int i = 0; i < 2; ++i) { stopSong (*p, head); p->updateHarmony(); p->track.waitUntilReady (patient (60000)); } };
        ready();
        p->findKey();
        // Acordes: cada dos segundos, la tríada de la escala que más cubre lo cantado, con preferencia por las habituales.
        const auto scale = p->scaleInUse();
        const auto notes = *p->track.notes();
        const double hop = p->track.score()->contour.hop;
        std::vector<vc::harmony::Chord> chords;
        for (double t = 0.0; t < 8.0; t += 2.0)
        {
            vc::harmony::Chord best;
            double most = -1.0;
            for (int d : { 0, 3, 4, 5, 1, 2 })
            {
                const int tonic = 60 + scale.tonic, a = scale.diatonicShift (tonic, d), b = scale.diatonicShift (tonic, d + 2), c = scale.diatonicShift (tonic, d + 4);
                const auto mask = (vc::harmony::PcMask) (vc::harmony::bit (a) | vc::harmony::bit (b) | vc::harmony::bit (c));
                double sum = d == 0 ? 0.15 : d >= 3 ? 0.1 : 0.0;
                for (const auto& n : notes)
                    if (vc::harmony::has (mask, n.sung.midi)) sum += std::max (0.0, std::min (t + 2.0, (n.sung.last + 1) * hop) - std::max (t, n.sung.first * hop));
                if (sum > most) { most = sum; best = vc::harmony::chordFrom (vc::harmony::pcOf (a), vc::harmony::pcOf (a), mask); }
            }
            chords.push_back (best);
        }
        juce::String text;
        for (const auto& c : chords) text << juce::String (vc::harmony::chordName (c)) << ":2 ";
        set (*p, "chords", (float) (int) vc::ChordSource::Written);
        p->harmony.setText (text);
        set (*p, "trackLead", 1.0f);
        std::vector<float> band (x.size(), 0.0f);
        for (size_t c = 0; c < chords.size(); ++c)
            for (int n = 48; n < 65; ++n)
                if (vc::harmony::has (chords[c].tones(), n) || (n < 60 && vc::harmony::pcOf (n) == chords[c].root))
                    for (int h = 1; h <= 5; ++h)
                        for (size_t i = (size_t) (c * 2.0 * rate); i < std::min (x.size(), (size_t) ((c + 1) * 2.0 * rate)); ++i)
                        {
                            const double t = (double) i / rate - c * 2.0;
                            band[i] += (float) (0.02 / h * std::exp (-1.5 * t) * std::min ({ 1.0, t * 200.0, (2.0 - t) * 50.0 }) * std::sin (juce::MathConstants<double>::twoPi * h * hz (n) * t));
                        }
        std::printf ("%s | %s %s | %s\n", file.getFileNameWithoutExtension().toRawUTF8(), vc::harmony::chordName (vc::harmony::Chord { scale.tonic, scale.tonic, 4, 7 }).c_str(),
                     scale == vc::harmony::Scale::major (scale.tonic) ? "mayor" : "menor", text.toRawUTF8());
        for (int style = 0; style <= 8; ++style)
        {
            set (*p, "arrange", (float) style);
            ready();
            // Segundos cantados con choque (semitono o unísono con la voz), con dos voces en la misma nota o cruzadas, y con notas ajenas al acorde.
            const auto s = p->track.settings();
            double sung = 0.0, clash = 0.0, cross = 0.0, foreign = 0.0;
            for (const auto& n : notes)
            {
                std::array<std::vector<vc::TrackMode::Piece>, 4> parts;
                for (int v = 0; v < 4; ++v) parts[(size_t) v] = vc::TrackMode::pieces (s, *p->track.score(), v, n);
                for (int f = n.sung.first; f <= n.sung.last; ++f)
                {
                    int note[4];
                    for (int v = 0; v < 4; ++v)
                        for (const auto& q : parts[(size_t) v]) if (f >= q.first && f <= q.last) note[v] = q.note;
                    const auto& c = chords[std::min (chords.size() - 1, (size_t) (f * hop / 2.0))];
                    bool a = false, b = false;
                    int d = 0;
                    for (int v = 0; v < 4; ++v)
                    {
                        a |= vc::harmony::clashesWithLead (note[v], n.sung.midi);
                        d += ! vc::harmony::has (c.tones(), note[v]);
                        for (int w = 0; w < v; ++w) b |= note[w] <= note[v];
                    }
                    sung += hop; clash += a ? hop : 0.0; cross += b ? hop : 0.0; foreign += d * 0.25 * hop;
                }
            }
            std::printf ("  estilo %d: choque %.1f %%, cruce o repetida %.1f %%, fuera del acorde %.1f %%\n", style, 100 * clash / sung, 100 * cross / sung, 100 * foreign / sung);
            if (style > 2) continue;
            auto out = playSong (*p, head, x, 0, (int) x.size());
            stopSong (*p, head);
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < out.getNumSamples(); ++i) out.addSample (c, i, band[(size_t) i]);
            juce::File wav (juce::String::fromUTF8 (argv[3]) + juce::String (style) + ".wav");
            wav.deleteFile();
            std::unique_ptr<juce::OutputStream> os = std::make_unique<juce::FileOutputStream> (wav);
            juce::WavAudioFormat format;
            if (auto w = format.createWriterFor (os, juce::AudioFormatWriterOptions().withSampleRate (rate).withNumChannels (2).withBitsPerSample (24)))
                w->writeFromAudioSampleBuffer (out, 0, out.getNumSamples());
        }
        p->setPlayHead (nullptr);
        return 0;
    }
    if (argc > 3 && juce::String (argv[1]) == "--snapshot-notas")
    {
        // Editor con un audio real: <png> <wav> [capa] [acordes]
        FakeHead head;
        auto p = makeTrack (head);
        allModes (*p, vc::VoiceMode::Diatonic);
        set (*p, "h1Degrees", (float) (2 - VocalChiefProcessor::firstDegree));
        head.song = true;
        if (argc > 5) // acordes escritos
        {
            set (*p, "chords", 2.0f);
            p->harmony.setText (juce::String::fromUTF8 (argv[5]));
        }
        p->track.loadFile (juce::File (juce::String::fromUTF8 (argv[3])), 0.0);
        juce::AudioBuffer<float> still (channelsFor (*p), block);
        still.clear();
        juce::MidiBuffer none;
        p->processBlock (still, none); // el DAW, parado, ya da el tempo
        for (int i = 0; i < 2; ++i)    // como el temporizador: la segunda vez ya se sabe cuánto dura la voz
        {
            p->updateHarmony();
            p->track.waitUntilReady (patient (60000));
        }
        auto l = *p->track.notes();
        if (l.size() > 6)
        {
            l[2].voice[0].note = vc::TrackMode::noteFor (p->track.settings(), *p->track.score(), 0, l[2]) + 2;
            l[4].voice[0].mute = true;
            vc::TrackMode::moveTime (l, *p->track.score(), { 2 }, 0, vc::track::Timeline::Edge::End, 0.12);
            p->track.edit (l);
            p->track.waitUntilReady (patient (60000));
        }
        std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
        auto* window = &dynamic_cast<VocalChiefWindow&> (*ed).content();
        window->showNotes (true);
        for (auto* child : window->getChildren())
            if (auto* notes = dynamic_cast<NoteEditor*> (child))
            {
                notes->setLayer (argc > 4 ? juce::String (argv[4]).getIntValue() : 1);
                notes->select ({ 2 });
            }
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        juce::File out (juce::String::fromUTF8 (argv[2]));
        out.deleteFile();
        juce::FileOutputStream os (out);
        juce::PNGImageFormat().writeImageToStream (img, os);
        ed.reset();
        p->setPlayHead (nullptr);
        return 0;
    }
    if (argc > 3 && juce::String (argv[1]) == "--snapshot-ayuda")
    {
        // Todos los pasos de una visita: <prefijo png> <0 visita LIVE, 1 visita Pista, 2 editor de notas, 3 acordes>
        const int which = juce::String (argv[3]).getIntValue();
        FakeHead head;
        const bool track = which == 1 || which == 2;
        auto p = track ? makeTrack (head) : make (0b0101);
        if (track)
        {
            const auto song = testSong();
            p->track.arm();
            playSong (*p, head, song, 0, (int) song.size());
            stopSong (*p, head);
            p->track.waitUntilReady (patient (20000));
        }
        else run (*p, steady (0.5, hz (57)), { block }, {});
        std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
        auto& window = dynamic_cast<VocalChiefWindow&> (*ed).content();
        if (which == 2) window.showNotes (true);
        if (which == 3) window.showChords (true);
        window.showHelp (which == 3 ? VocalChiefEditor::Topic::Chords : which == 2 ? VocalChiefEditor::Topic::Notes : VocalChiefEditor::Topic::Tour);
        for (int i = 0; i < window.helpGuide().stepCount(); ++i)
        {
            window.helpGuide().showStep (i);
            juce::File out (juce::String::fromUTF8 (argv[2]) + juce::String (i + 1).paddedLeft ('0', 2) + ".png");
            out.deleteFile();
            juce::FileOutputStream os (out);
            juce::PNGImageFormat().writeImageToStream (ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f), os);
        }
        ed.reset();
        p->setPlayHead (nullptr);
        return 0;
    }
    if (argc > 2 && juce::String (argv[1]) == "--snapshot-pista")
    {
        FakeHead head;
        auto p = makeTrack (head);
        allModes (*p, vc::VoiceMode::Diatonic);
        const auto song = testSong();
        p->track.arm();
        playSong (*p, head, song, 0, (int) song.size());
        stopSong (*p, head);
        p->track.waitUntilReady (patient (20000));
        playSong (*p, head, song, 0, 48000);
        std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        juce::File out (juce::String::fromUTF8 (argv[2]));
        out.deleteFile();
        juce::FileOutputStream os (out);
        juce::PNGImageFormat().writeImageToStream (img, os);
        ed.reset();
        p->setPlayHead (nullptr);
        return 0;
    }
    std::setvbuf (stdout, nullptr, _IONBF, 0); // si algo se cae, que se vea dónde
    std::printf ("VcHostTests: modos LIVE y Pista\n\n");
    // Sin argumentos, todas. Con --part 0, 1 o 2 se reparten en tres procesos; la 2 mide tiempos y va mejor sola.
    const int part = argc > 2 && juce::String (argv[1]) == "--part" ? juce::String (argv[2]).getIntValue() : -1;
    const std::vector<std::vector<void (*)()>> parts {
        { testLayouts, testLeadIntact, testLatency, testLatencyOnlyWhenStopped, testAnalysis, testVoiceModes, testConsonants, testStems, testClicks, testBypass,
          testNatural, testRunsAndClarity, testChunking, testRates, testMasterLink, testTuning, testLiveChords, testHarmonyCore, testHarmonyLive, testArrangeLimits, testArrangeLive, testHelp, testNoAllocations, testState, testOddBlocks, testOptionsLive, testCharacter, testPresets, testCharacterTrack, testReopenPatched, testChordsBeforePlaying, testPanels, testHandSteps, testNoises, testConfidence, testReference, testSwitches },
        { testOptionsTrack, testArrangeTrack, testHarmonyTrack, testTrackMode, testTrackPlugin, testTrackState, testNoteEditing, testNoteTiming },
        { testTrackFile, testCpu } };
    for (int i = 0; i < (int) parts.size(); ++i)
        if (part < 0 || part == i)
            for (size_t k = argc > 3 && part == i ? (size_t) juce::String (argv[3]).getIntValue() : 0; k < (argc > 4 && part == i ? std::min (parts[(size_t) i].size(), (size_t) juce::String (argv[4]).getIntValue()) : parts[(size_t) i].size()); ++k) parts[(size_t) i][k](); // «--part 0 21 25»: de la 21 a la 24
    std::printf ("\n%d correctas, %d fallos\n", passes, failures);
    return failures == 0 ? 0 : 1;
}
