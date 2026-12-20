// VcHostTests: el plugin real sometido a lo que hacen los DAW (patrón de apeSCape/tests/HostTests.cpp, D-041).
// PoC-9: buses, latencia declarada = medida (también en bypass y con el transporte en marcha), MIDI → H1-H4,
// STEMS con y sin salidas auxiliares, independencia del troceo, ninguna reserva de memoria en el audio, estado.
#include "../src/plugin/PluginProcessor.h"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <random>

// --- Contador de reservas de memoria (solo se arma alrededor de processBlock).
static std::atomic<bool> g_armed { false };
static std::atomic<long> g_allocs { 0 };
void* operator new (std::size_t n)
{
    if (g_armed.load (std::memory_order_relaxed))
        g_allocs.fetch_add (1, std::memory_order_relaxed);
    if (void* p = std::malloc (n ? n : 1))
        return p;
    throw std::bad_alloc();
}
void operator delete (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }

namespace
{
int failures = 0, passes = 0;

void check (bool ok, const juce::String& name)
{
    std::printf ("%s  %s\n", ok ? "[ OK ]" : "[FAIL]", name.toRawUTF8());
    (ok ? passes : failures)++;
}

struct FakeHead : juce::AudioPlayHead
{
    bool playing = false;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setIsPlaying (playing);
        p.setBpm (120.0);
        p.setPpqPosition (0.0);
        return p;
    }
};

constexpr double sr = 48000.0;
constexpr int block = 256;

void setChoice (VocalChiefProcessor& p, const char* id, int index)
{
    auto* param = p.state.getParameter (id);
    param->setValueNotifyingHost (param->convertTo0to1 ((float) index));
}

std::unique_ptr<VocalChiefProcessor> make (bool auxOn, bool sidechainOn = false, bool stereoIn = false)
{
    auto p = std::make_unique<VocalChiefProcessor>();
    auto layout = p->getBusesLayout();
    layout.inputBuses.getReference (0) = stereoIn ? juce::AudioChannelSet::stereo() : juce::AudioChannelSet::mono();
    layout.inputBuses.getReference (1) = sidechainOn ? juce::AudioChannelSet::stereo() : juce::AudioChannelSet::disabled();
    for (int i = 1; i < layout.outputBuses.size(); ++i)
        layout.outputBuses.getReference (i) = auxOn ? juce::AudioChannelSet::stereo() : juce::AudioChannelSet::disabled();
    const bool ok = p->setBusesLayout (layout);
    jassert (ok);
    juce::ignoreUnused (ok);
    p->setRateAndBufferSizeDetails (sr, block);
    p->prepareToPlay (sr, block);
    return p;
}

int channelsFor (VocalChiefProcessor& p) { return std::max (p.getTotalNumInputChannels(), p.getTotalNumOutputChannels()); }

/** Procesa `input` (mono, en la lead) y devuelve el buffer completo de salida concatenado por bloques. */
juce::AudioBuffer<float> run (VocalChiefProcessor& p, const std::vector<float>& input, const std::vector<int>& blocks,
                              juce::MidiBuffer firstMidi = {}, bool bypassed = false)
{
    const int ch = channelsFor (p);
    juce::AudioBuffer<float> out (ch, (int) input.size());
    juce::AudioBuffer<float> buf (ch, 8192);
    int pos = 0;
    size_t bi = 0;
    bool first = true;
    while (pos < (int) input.size())
    {
        const int n = std::min (blocks[bi++ % blocks.size()], (int) input.size() - pos);
        buf.setSize (ch, n, false, false, true);
        buf.clear();
        auto in = p.getBusBuffer (buf, true, 0);
        for (int c = 0; c < in.getNumChannels(); ++c)
            in.copyFrom (c, 0, input.data() + pos, n);
        juce::MidiBuffer midi;
        if (first) { midi = firstMidi; first = false; }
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

/** Cruces por cero ascendentes por segundo ≈ frecuencia. */
double zeroCrossFreq (const float* x, int from, int n)
{
    int c = 0;
    for (int i = from + 1; i < from + n; ++i)
        if (x[i - 1] < 0.0f && x[i] >= 0.0f) ++c;
    return c * sr / n;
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
    check (with ([] (auto& l) { l.inputBuses.getReference (0) = S::stereo(); }), "Lead estéreo aceptada");
    check (! with ([] (auto& l) { l.inputBuses.getReference (0) = S::create5point1(); }), "Lead 5.1 rechazada");
    check (with ([] (auto& l) { l.inputBuses.getReference (1) = S::disabled(); }), "Sidechain ausente aceptado");
    check (with ([] (auto& l) { l.inputBuses.getReference (1) = S::mono(); }), "Sidechain mono aceptado");
    check (! with ([] (auto& l) { l.outputBuses.getReference (0) = S::mono(); }), "Salida principal mono rechazada");
    check (with ([] (auto& l) { for (int i = 1; i < 5; ++i) l.outputBuses.getReference (i) = S::stereo(); }), "H1-H4 estéreo aceptadas");
    check (! with ([] (auto& l) { l.outputBuses.getReference (1) = S::mono(); }), "H1 mono rechazada");
}

void testLatency()
{
    std::vector<float> impulse (12000, 0.0f);
    impulse[100] = 1.0f;
    for (int i = 0; i < (int) std::size (VocalChiefProcessor::latencyChoices); ++i)
    {
        auto p = make (false);
        setChoice (*p, "testLatency", i);
        p->applyPendingLatency();
        const int L = VocalChiefProcessor::latencyChoices[i];
        check (p->getLatencySamples() == L, "Latencia declarada = " + juce::String (L));
        auto out = run (*p, impulse, { block });
        check (peakIndex (out.getReadPointer (0), out.getNumSamples()) == 100 + L, "Latencia medida = declarada (" + juce::String (L) + ")");

        auto pb = make (false);
        setChoice (*pb, "testLatency", i);
        pb->applyPendingLatency();
        auto outB = run (*pb, impulse, { block }, {}, true);
        check (peakIndex (outB.getReadPointer (0), outB.getNumSamples()) == 100 + L, "Bypass compensa la latencia (" + juce::String (L) + ")");
    }
}

void testLatencyOnlyWhenStopped()
{
    auto p = make (false);
    FakeHead head;
    p->setPlayHead (&head);
    head.playing = true;
    std::vector<float> silence (block, 0.0f);
    run (*p, silence, { block });
    setChoice (*p, "testLatency", 3);
    check (! p->applyPendingLatency() && p->getLatencySamples() == 0, "Con el transporte en marcha la latencia no cambia");
    check (p->telemetry.latencyPending.load(), "…y queda marcada como pendiente");
    head.playing = false;
    run (*p, silence, { block });
    check (p->applyPendingLatency() && p->getLatencySamples() == 2048, "Al parar el transporte se aplica");
    p->setPlayHead (nullptr);
}

void testMidiStems()
{
    auto p = make (true);
    setChoice (*p, "outputMode", 1);              // STEMS
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (2, 69, (juce::uint8) 100), 0);    // canal 2 → H2, La4
    std::vector<float> silence (9600, 0.0f);
    auto out = run (*p, silence, { block }, midi);
    const int n = out.getNumSamples(), from = 2400;
    for (int v = 0; v < vc::numVoices; ++v)
    {
        const float e = rms (out.getReadPointer (outChannel (*p, v + 1)), from, n - from);
        if (v == 1)
        {
            check (e > 0.05f, "STEMS: H2 recibe su tono (canal 2)");
            const double f = zeroCrossFreq (out.getReadPointer (outChannel (*p, 2)), from, n - from);
            check (std::abs (f - 440.0) < 10.0, "STEMS: H2 en La4 (" + juce::String (f, 1) + " Hz)");
        }
        else
            check (e < 1.0e-6f, "STEMS: H" + juce::String (v + 1) + " en silencio");
    }
    check (rms (out.getReadPointer (0), from, n - from) < 1.0e-6f, "STEMS: la salida principal solo lleva la lead (silencio)");
    check (p->telemetry.stemsActive.load() && ! p->telemetry.stemsFallback.load(), "STEMS activo, sin aviso");
}

void testStemsFallback()
{
    auto p = make (false);
    setChoice (*p, "outputMode", 1);              // STEMS pedido, pero sin salidas auxiliares
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
    std::vector<float> silence (9600, 0.0f);
    auto out = run (*p, silence, { block }, midi);
    check (rms (out.getReadPointer (0), 2400, 7200) > 0.02f, "Sin H1-H4 conectadas, la armonía va a la salida principal (MIX)");
    check (p->telemetry.stemsFallback.load(), "…y se avisa");
}

void testPitchOrder()
{
    auto p = make (false);
    setChoice (*p, "midiMode", 1);
    juce::MidiBuffer midi;
    for (int n : { 60, 64, 67, 72 })
        midi.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) 100), 0);
    run (*p, std::vector<float> (block, 0.0f), { block }, midi);
    const int expected[] = { 72, 67, 64, 60 };
    bool ok = true;
    for (int v = 0; v < 4; ++v) ok &= p->telemetry.voiceNote[v].load() == expected[v];
    check (ok, "Un canal por altura: la más aguda a H1 … la más grave a H4");
}

void testChunking()
{
    std::mt19937 rng (7);
    std::vector<float> input (48000);
    std::uniform_real_distribution<float> d (-0.5f, 0.5f);
    for (auto& x : input) x = d (rng);
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (1, 64, (juce::uint8) 100), 0);
    midi.addEvent (juce::MidiMessage::noteOn (3, 52, (juce::uint8) 100), 0);

    auto a = make (false);
    setChoice (*a, "testLatency", 1); a->applyPendingLatency();
    auto outA = run (*a, input, { 64 }, midi);
    auto b = make (false);
    setChoice (*b, "testLatency", 1); b->applyPendingLatency();
    std::vector<int> sizes;
    std::uniform_int_distribution<int> s (1, 700);
    for (int i = 0; i < 400; ++i) sizes.push_back (s (rng));
    auto outB = run (*b, input, sizes, midi);
    float diff = 0.0f;
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < outA.getNumSamples(); ++i)
            diff = std::max (diff, std::abs (outA.getSample (c, i) - outB.getSample (c, i)));
    check (diff == 0.0f, "Mismo resultado con bloques de 64 y al azar (1-700): diferencia " + juce::String (diff));
}

void testNoAllocations()
{
    auto p = make (true, true, true);
    setChoice (*p, "outputMode", 1);
    const int ch = channelsFor (*p);
    juce::AudioBuffer<float> buf (ch, 1024);
    juce::MidiBuffer midi;
    midi.ensureSize (4096);
    std::mt19937 rng (3);
    long allocs = 0;
    for (int i = 0; i < 2000; ++i)
    {
        const int n = 1 + (int) (rng() % 1024);
        buf.setSize (ch, n, false, false, true);
        for (int c = 0; c < ch; ++c)
            for (int k = 0; k < n; ++k) buf.setSample (c, k, (float) ((rng() % 2001) - 1000) * 0.0005f);
        midi.clear();
        if (i % 7 == 0) midi.addEvent (juce::MidiMessage::noteOn (1 + (int) (rng() % 4), 40 + (int) (rng() % 40), (juce::uint8) 90), 0);
        if (i % 11 == 0) midi.addEvent (juce::MidiMessage::allNotesOff (1), 0);
        g_allocs = 0;
        g_armed = true;
        p->processBlock (buf, midi);
        g_armed = false;
        allocs += g_allocs.load();
    }
    check (allocs == 0, "Ninguna reserva de memoria en processBlock (2000 bloques, MIDI, sidechain, STEMS): " + juce::String (allocs));
}

void testState()
{
    auto a = make (false);
    setChoice (*a, "outputMode", 1);
    setChoice (*a, "midiMode", 1);
    setChoice (*a, "testLatency", 2);
    juce::MemoryBlock mb;
    a->getStateInformation (mb);
    auto b = make (false);
    b->setStateInformation (mb.getData(), (int) mb.getSize());
    bool same = true;
    for (auto* id : { "outputMode", "midiMode", "testLatency", "testTones" })
        same &= a->state.getRawParameterValue (id)->load() == b->state.getRawParameterValue (id)->load();
    check (same, "El estado guardado se recupera igual en otra instancia");
    b->setStateInformation ("basura", 6);
    check (true, "Estado corrupto: no rompe");
}

void testOddBlocks()
{
    auto p = make (false);
    const int ch = channelsFor (*p);
    juce::AudioBuffer<float> empty (ch, 0);
    juce::MidiBuffer midi;
    p->processBlock (empty, midi);
    check (true, "Bloque de 0 muestras");
    juce::AudioBuffer<float> huge (ch, block * 8);
    huge.clear();
    p->processBlock (huge, midi);
    check (true, "Bloque 8 veces mayor que el anunciado: no rompe");
}
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juce;
    if (argc > 2 && juce::String (argv[1]) == "--snapshot")
    {
        // Captura de la ventana de diagnóstico con una nota en H1 y H3 (revisión visual, patrón UiSnapshot).
        auto p = make (true);
        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::noteOn (1, 64, (juce::uint8) 100), 0);
        midi.addEvent (juce::MidiMessage::noteOn (3, 57, (juce::uint8) 100), 0);
        run (*p, std::vector<float> (4800, 0.1f), { block }, midi);
        std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        juce::File out (juce::String::fromUTF8 (argv[2]));
        out.deleteFile();
        juce::FileOutputStream os (out);
        juce::PNGImageFormat().writeImageToStream (img, os);
        ed.reset();
        return 0;
    }
    std::printf ("VcHostTests: PoC-9\n\n");
    testLayouts();
    testLatency();
    testLatencyOnlyWhenStopped();
    testMidiStems();
    testStemsFallback();
    testPitchOrder();
    testChunking();
    testNoAllocations();
    testState();
    testOddBlocks();
    std::printf ("\n%d correctas, %d fallos\n", passes, failures);
    return failures == 0 ? 0 : 1;
}
