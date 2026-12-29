#include "PluginProcessor.h"
#include "../ui/PluginEditor.h"

#include <cmath>

namespace
{
juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }

juce::StringArray degreeNames()
{
    juce::StringArray names;
    static const char* interval[] = { "Unísono", "2ª", "3ª", "4ª", "5ª", "6ª", "7ª", "8ª", "9ª", "10ª" };
    for (int d = VocalChiefProcessor::firstDegree; d <= -VocalChiefProcessor::firstDegree; ++d)
        names.add (u8 (interval[std::abs (d)]) + (d > 0 ? " arriba" : d < 0 ? " abajo" : ""));
    return names;
}

// JUCE guarda tal cual el valor que recibe un interruptor (0,42) y así lo enseña. Aquí, solo 0 o 1 (KI-029).
struct Switch final : juce::AudioParameterBool
{
    using juce::AudioParameterBool::AudioParameterBool;
    float getValue() const override { return get() ? 1.0f : 0.0f; }
};

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    auto choice = [&] (const String& id, const String& name, StringArray items, int def) {
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, std::move (items), def));
    };
    auto real = [&] (const String& id, const String& name, float lo, float hi, float step, float def, const String& unit) {
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi, step), def,
                                                           AudioParameterFloatAttributes().withLabel (unit)));
    };
    choice ("mode", "Modo", { "LIVE", "Pista" }, 0);
    choice ("outputMode", "Salida", { "MIX", "STEMS" }, 0);
    choice ("register", "Tesitura", { "Grave", "Media", "Aguda" }, 1);
    layout.add (std::make_unique<Switch> (ParameterID { "alignLead", 1 }, "Alinear lead", false));
    real ("leadLevel", "Nivel lead", -60.0f, 6.0f, 0.1f, 0.0f, "dB");
    real ("gate", "Puerta", -70.0f, -30.0f, 1.0f, -50.0f, "dB");
    real ("consonants", "Consonantes", 0.0f, 100.0f, 1.0f, 70.0f, "%");
    real ("natural", "Natural", 0.0f, 100.0f, 1.0f, 100.0f, "%");
    layout.add (std::make_unique<Switch> (ParameterID { "trackLead", 1 }, "Pista: incluir la voz original", false));
    real ("hardness", u8 ("Pista: afinación dura"), 0.0f, 100.0f, 1.0f, 0.0f, "%");
    real ("variation", u8 ("Pista: variación propia"), 0.0f, 100.0f, 1.0f, 0.0f, "%");
    real ("glide", "Glide", 0.0f, 300.0f, 1.0f, 30.0f, "ms");
    choice ("key", "Tonalidad", { "Do", "Do#", "Re", "Mib", "Mi", "Fa", "Fa#", "Sol", "Lab", "La", "Sib", "Si" }, 0);
    choice ("scale", "Escala", { "Mayor", "Menor" }, 0);
    layout.add (std::make_unique<Switch> (ParameterID { "keyFromLive", 1 }, "Tonalidad de Live", false));
    choice ("chords", "Acordes", { "Sin acordes", u8 ("El mejor disponible"), "Escritos", "MIDI", "De Live (MASTER LINK)", u8 ("De oído (sidechain)") }, 0);
    layout.add (std::make_unique<Switch> (ParameterID { "chordLatch", 1 }, "Mantener el acorde MIDI", true));
    layout.add (std::make_unique<Switch> (ParameterID { "stepByMidi", 1 }, "Pasar de acorde con MIDI", false));
    choice ("arrange", "Reparto", { "Por intervalos", "Natural", "Pop", "R&B", "Soul", "Close", "Open", "Counterpoint", u8 ("Electrónico") }, 0);
    choice ("arrangeHeight", "Reparto: altura", { u8 ("Según el estilo"), "Por encima", "Por debajo" }, 0);
    real ("harmonyLevel", u8 ("Nivel armonías"), -60.0f, 6.0f, 0.1f, 0.0f, "dB");
    choice ("midiMode", "MIDI directo", { "Canales 1-4", "Un canal por altura" }, 1);

    // Por defecto: 5ª y 3ª por encima, 4ª y 8ª por debajo, abiertas en el estéreo.
    static constexpr int degrees[] = { 4, 2, -3, -7 }, semis[] = { 7, 4, -5, -12 };
    static constexpr float pans[] = { -50.0f, 50.0f, -20.0f, 20.0f };
    for (int v = 0; v < vc::numVoices; ++v)
    {
        const String id = "h" + String (v + 1), name = "H" + String (v + 1) + " ";
        choice (id + "Mode", name + "modo", { "Apagada", "Intervalo fijo", u8 ("Diatónico"), "MIDI" }, 2);
        layout.add (std::make_unique<AudioParameterInt> (ParameterID { id + "Semitones", 1 }, name + "semitonos", -24, 24, semis[v]));
        choice (id + "Degrees", name + "intervalo", degreeNames(), degrees[v] - VocalChiefProcessor::firstDegree);
        real (id + "Level", name + "nivel", -60.0f, 6.0f, 0.1f, -6.0f, "dB");
        real (id + "Pan", name + "pan", -100.0f, 100.0f, 1.0f, pans[v], "");
        real (id + "Timbre", name + "timbre", -5.0f, 5.0f, 0.1f, 0.0f, "st");
        real (id + "Vibrato", name + "vibrato", 0.0f, 100.0f, 1.0f, 0.0f, "%");
        real (id + "Consonants", name + "consonantes", 0.0f, 100.0f, 1.0f, 100.0f, "%");
        real (id + "Breaths", name + "respiraciones", 0.0f, 100.0f, 1.0f, 100.0f, "%");
        layout.add (std::make_unique<Switch> (ParameterID { id + "Mute", 1 }, name + "mute", false));
        layout.add (std::make_unique<Switch> (ParameterID { id + "Solo", 1 }, name + "solo", false));
    }
    return layout;
}

float gainOf (float dB) { return dB <= -59.9f ? 0.0f : juce::Decibels::decibelsToGain (dB); }
}

VocalChiefProcessor::VocalChiefProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Lead", juce::AudioChannelSet::mono(), true)
                          .withInput ("Sidechain", juce::AudioChannelSet::stereo(), false)
                          .withOutput ("Main", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("H1", juce::AudioChannelSet::stereo(), false)
                          .withOutput ("H2", juce::AudioChannelSet::stereo(), false)
                          .withOutput ("H3", juce::AudioChannelSet::stereo(), false)
                          .withOutput ("H4", juce::AudioChannelSet::stereo(), false)),
      state (*this, nullptr, "VocalChief", createLayout()),
      track ([this] { return trackSettings(); })
{
    auto get = [this] (const juce::String& id) { auto* p = state.getRawParameterValue (id); jassert (p != nullptr); return p; };
    modeParam = get ("mode");
    trackLeadParam = get ("trackLead");
    hardnessParam = get ("hardness");
    variationParam = get ("variation");
    outputModeParam = get ("outputMode");
    midiModeParam = get ("midiMode");
    registerParam = get ("register");
    alignParam = get ("alignLead");
    leadLevelParam = get ("leadLevel");
    gateParam = get ("gate");
    consonantsParam = get ("consonants");
    naturalParam = get ("natural");
    glideParam = get ("glide");
    keyParam = get ("key");
    scaleParam = get ("scale");
    keyFromLiveParam = get ("keyFromLive");
    chordsParam = get ("chords");
    latchParam = get ("chordLatch");
    arrangeParam = get ("arrange");
    heightParam = get ("arrangeHeight");
    harmonyLevelParam = get ("harmonyLevel");
    stepByMidiParam = get ("stepByMidi");
    for (auto& a : liveAlternatives) a = (int8_t) -1;
    for (int v = 0; v < vc::numVoices; ++v)
    {
        const juce::String id = "h" + juce::String (v + 1);
        voiceParams[(size_t) v] = { get (id + "Mode"), get (id + "Semitones"), get (id + "Degrees"), get (id + "Level"), get (id + "Pan"),
                                     get (id + "Timbre"), get (id + "Vibrato"), get (id + "Mute"), get (id + "Solo"), get (id + "Consonants"), get (id + "Breaths") };
    }
    startTimerHz (10);
}

VocalChiefProcessor::~VocalChiefProcessor() { stopTimer(); }

bool VocalChiefProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    using juce::AudioChannelSet;
    const auto mainIn = layouts.getMainInputChannelSet();
    if (mainIn != AudioChannelSet::mono() && mainIn != AudioChannelSet::stereo())
        return false;
    if (layouts.getMainOutputChannelSet() != AudioChannelSet::stereo())
        return false;

    if (layouts.inputBuses.size() > 1)
    {
        const auto sc = layouts.inputBuses[1];
        if (! sc.isDisabled() && sc != AudioChannelSet::mono() && sc != AudioChannelSet::stereo())
            return false;
    }
    for (int i = 1; i < layouts.outputBuses.size(); ++i)
    {
        const auto aux = layouts.outputBuses[i];
        if (! aux.isDisabled() && aux != AudioChannelSet::stereo())
            return false;
    }
    return true;
}

void VocalChiefProcessor::updateBusInfo()
{
    auxActive = 0;
    for (int i = 1; i < getBusCount (false); ++i)
        if (getChannelCountOfBus (false, i) > 0)
            ++auxActive;
    telemetry.activeAuxOutputs = auxActive;
    telemetry.mainInChannels = getChannelCountOfBus (true, 0);
    telemetry.sidechainChannels = getBusCount (true) > 1 ? getChannelCountOfBus (true, 1) : 0;
}

void VocalChiefProcessor::numChannelsChanged() { updateBusInfo(); }

VocalChiefProcessor::Setup VocalChiefProcessor::requestedSetup() const
{
    return { juce::jlimit (0, 2, juce::roundToInt (registerParam->load())), alignParam->load() > 0.5f && ! trackMode() };
}

/** Lo llama el hilo del modo Pista. */
vc::TrackMode::Settings VocalChiefProcessor::trackSettings() const
{
    vc::TrackMode::Settings s;
    s.enabled = trackMode();
    s.scale = scaleInUse();
    s.hardness = hardnessParam->load() * 0.01f;
    s.variation = variationParam->load() * 0.01f;
    s.harmony = harmony.song();
    s.style = arrangeStyle();
    s.height = arrangeHeight();
    for (size_t v = 0; v < s.voices.size(); ++v)
        s.character[v] = { voiceParams[v].timbre->load(), voiceParams[v].vibrato->load() * 0.01f, voiceParams[v].consonants->load() * 0.01f, voiceParams[v].breaths->load() * 0.01f };
    for (size_t v = 0; v < s.voices.size(); ++v)
        s.voices[v] = { (vc::VoiceMode) juce::roundToInt (voiceParams[v].mode->load()), juce::roundToInt (voiceParams[v].semitones->load()),
                        juce::roundToInt (voiceParams[v].degrees->load()) + firstDegree };
    return s;
}

masterlink::Key VocalChiefProcessor::liveKey() const noexcept
{
    if (link->alive())
        if (const auto k = link->key(); k.received)
        {
            heldKey = 1 | (k.scaleMode ? 2 : 0) | (k.root << 4) | (k.mask << 8);
            return k;
        }
    const int h = heldKey.load();
    return { (h & 1) != 0, (h & 2) != 0, (h >> 4) & 15, (h >> 8) & 0xfff };
}

float VocalChiefProcessor::tuningInUse() const noexcept { return keyFromLiveParam->load() > 0.5f ? heldTuning.load() : 440.0f; }

void VocalChiefProcessor::updateTuning()
{
    if (! link->alive()) return;                          // sin señal sigue la última, como la escala
    const auto a4 = (float) link->info().a4;              // 0: afinación sin 12 notas, que no tiene un La
    heldTuning = saneTuning (a4) ? a4 : 440.0f;
    if (const auto name = juce::String::fromUTF8 (link->info().scaleName.c_str()); name.isNotEmpty())
    {
        const juce::ScopedLock sl (nameLock);
        heldScaleName = name;
    }
}

VocalChiefProcessor::LiveKey VocalChiefProcessor::liveKeyStatus() const noexcept
{
    if (keyFromLiveParam->load() < 0.5f)
        return LiveKey::Off;
    const auto k = liveKey();
    if (! k.received)  return LiveKey::NeverHeard;
    if (! k.scaleMode) return LiveKey::ScaleModeOff;
    return link->alive() ? LiveKey::Following : LiveKey::NoSignal;
}

vc::harmony::Scale VocalChiefProcessor::scaleFromLive (int root, int mask) noexcept
{
    using vc::harmony::Scale;
    int notes = 0;
    for (int i = 0; i < 12; ++i)
        notes += (mask >> i) & 1;
    if (notes == 7)
        return { root, vc::harmony::rotate ((vc::harmony::PcMask) mask, root) };
    const bool minorThird = (mask & (1 << 3)) != 0, majorThird = (mask & (1 << 4)) != 0;
    return minorThird && ! majorThird ? Scale::naturalMinor (root) : Scale::major (root);
}

juce::uint64 VocalChiefProcessor::packChord (const vc::harmony::Chord& c) noexcept
{
    juce::uint64 p = c.tensions;
    for (int i : { c.root, c.bass, c.third, c.fifth, c.seventh, c.sus }) p = (p << 4) | (juce::uint64) (i + 1);
    return p;
}

vc::harmony::Chord VocalChiefProcessor::unpackChord (juce::uint64 p) noexcept
{
    vc::harmony::Chord c;
    for (int* i : { &c.sus, &c.seventh, &c.fifth, &c.third, &c.bass, &c.root })
    {
        *i = (int) (p & 15) - 1;
        p >>= 4;
    }
    c.tensions = (vc::harmony::PcMask) p;
    return c;
}

juce::String VocalChiefProcessor::chordName() const
{
    const auto c = unpackChord (telemetry.chordNow.load());
    return c.valid() ? juce::String (vc::harmony::chordName (c)) : juce::String();
}

vc::harmony::Scale VocalChiefProcessor::scaleInUse() const noexcept
{
    using vc::harmony::Scale;
    if (keyFromLiveParam->load() > 0.5f)
        if (const auto k = liveKey(); k.received && k.scaleMode)
            return scaleFromLive (k.root, k.mask);
    const int key = juce::roundToInt (keyParam->load());
    return scaleParam->load() < 0.5f ? Scale::major (key) : Scale::naturalMinor (key);
}

void VocalChiefProcessor::timerCallback()
{
    applyPendingLatency();
    updateTuning();
    updateHarmony();
    if (track.takeChanged()) // la voz capturada no es un parámetro: hay que decirle al host que el proyecto ha cambiado
        updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
}

void VocalChiefProcessor::setLiveAlternative (int kind, int alt)
{
    if (liveAlternatives[(size_t) kind].exchange ((int8_t) alt) != alt)
        updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true)); // no es un parámetro: hay que decírselo al host
}

void VocalChiefProcessor::updateHarmony()
{
    vc::HarmonyBook::Context c;
    c.source = chordSource();
    c.latch = latchParam->load() > 0.5f;
    c.byChannel = midiModeParam->load() < 0.5f;
    for (size_t v = 0; v < c.midiVoice.size(); ++v)
        c.midiVoice[v] = juce::roundToInt (voiceParams[v].mode->load()) == (int) vc::VoiceMode::Midi;
    c.playing = telemetry.playing.load();
    if (telemetry.hasTransport.load())
    {
        c.barBeats = telemetry.barBeats.load();
        c.seconds = songSeconds();
        c.beat = telemetry.ppq.load();
        c.beatsPerSecond = telemetry.bpm.load() / 60.0;
    }
    if (trackMode())
    {
        const auto o = track.overview();
        c.until = (o != nullptr ? o->start + o->seconds : songSeconds()) + 1.0; // recién capturada, acaba en el cursor
        c.known = o != nullptr;
    }
    if (harmony.update (c))
        updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
}

bool VocalChiefProcessor::findKey()
{
    std::vector<std::pair<int, double>> sung;
    if (const auto s = track.score(); s != nullptr && trackMode())
        if (const auto l = track.notes())
            for (const auto& n : *l) sung.push_back ({ n.sung.midi, (n.sung.last - n.sung.first + 1) * s->contour.hop });
    const auto k = harmony.guessKey (sung);
    if (! k.valid())
        return false;
    const auto put = [this] (const char* id, float value) {
        auto* p = state.getParameter (id);
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (value));
        p->endChangeGesture();
    };
    put ("key", (float) k.tonic);
    put ("scale", k == vc::harmony::Scale::major (k.tonic) ? 0.0f : 1.0f);
    return true;
}

void VocalChiefProcessor::prepareToPlay (double newSampleRate, int)
{
    for (int r = 0; r < 3; ++r)
    {
        // El margen de «Natural» va siempre incluido: así la latencia no depende de ese control.
        engines[(size_t) r].prepare (newSampleRate, (vc::Register) r, vc::LiveEngine::naturalLookahead (newSampleRate));
        engines[(size_t) r].setFollowRuns (true);
        engines[(size_t) r].setClarity (true);
    }
    leadScratch.setSize (3, chunk, false, true, false);
    voiceScratch.setSize (vc::numVoices, chunk, false, true, false);
    delayLine.setSize (2, vc::maxLatencySamples + 1, false, true, false);
    delayLine.clear();
    delayWrite = 0;
    held.fill (false);
    recognizer.prepare (newSampleRate);
    midiChords.reset();
    chord = liveChord = writtenChord = heardChord = {};
    told = {};
    hand = -1;
    lastStep = -1;
    pedal = false;
    telemetry.handStep = -1;
    if (standalone) reference.prepare (newSampleRate);
    for (auto& g : gains)
        for (auto* s : { &g.mainL, &g.mainR, &g.aux })
            s->reset (newSampleRate, 0.02);
    leadGain.reset (newSampleRate, 0.02);
    snapGains = true;
    lastOut.fill (0.0f);
    step.fill (0.0f);
    stepKeep = (float) std::exp (-1.0 / (0.002 * newSampleRate));
    track.prepare (newSampleRate);
    updateBusInfo();

    // La latencia inicial se aplica aquí (fuera del audio): es el valor que el host leerá tras preparar.
    const auto s = requestedSetup();
    appliedRegister = currentRegister = s.reg;
    appliedAlign = s.align;
    appliedLatency = latencyOf (s);
    setLatencySamples (appliedLatency);
    telemetry.latencyApplied = appliedLatency.load();
    telemetry.latencyPending = false;
}

bool VocalChiefProcessor::applyPendingLatency()
{
    const auto s = requestedSetup();
    if (s.reg == appliedRegister.load() && s.align == appliedAlign.load())
    {
        telemetry.latencyPending = false;
        return false;
    }
    // D-025: solo con el transporte parado (o sin transporte, como en la Standalone).
    if (telemetry.playing.load())
    {
        telemetry.latencyPending = true;
        return false;
    }
    appliedRegister = s.reg;
    appliedAlign = s.align;
    appliedLatency = latencyOf (s);
    setLatencySamples (appliedLatency);       // hilo de mensajes: el aviso al host nunca sale del audio (lección de apeSCape)
    telemetry.latencyApplied = appliedLatency.load();
    telemetry.latencyPending = false;
    return true;
}

void VocalChiefProcessor::handleMidi (const juce::MidiMessage& m, double beat)
{
    const int ch = juce::jlimit (1, 16, m.getChannel());
    // Con un canal por voz, las notas de las voces en modo MIDI no son acordes.
    const bool melody = midiModeParam->load() < 0.5f && ch <= vc::numVoices && juce::roundToInt (voiceParams[(size_t) (ch - 1)].mode->load()) == (int) vc::VoiceMode::Midi;
    // Al exportar no se aprende nada: lo que suena es lo que ya estaba calculado.
    if (telemetry.playing.load() && ! isNonRealtime() && m.isNoteOnOrOff())
        harmony.note (m.getNoteNumber(), ch, m.isNoteOn(), beat);
    const double now = (double) clock / getSampleRate();
    const bool steps = stepping();
    if (m.isController() && m.getControllerNumber() == 64)
    {
        const bool down = m.getControllerValue() >= 64;
        if (steps && down && ! pedal) ++stepsAsked;
        pedal = down;
    }
    if (m.isNoteOn())
    {
        held[(size_t) ((ch - 1) * 128 + m.getNoteNumber())] = true;
        telemetry.midiNoteOns.fetch_add (1);
        telemetry.lastNote = m.getNoteNumber();
        telemetry.lastChannel = ch;
        if (steps && ! melody)
        {
            // Las notas de un mismo acorde llegan casi juntas: cuentan una vez.
            if (lastStep < 0 || (double) (clock - lastStep) > 0.08 * getSampleRate()) ++stepsAsked;
            lastStep = clock;
        }
        else if (! melody) midiChords.on (m.getNoteNumber(), now);
    }
    else if (m.isNoteOff())
    {
        held[(size_t) ((ch - 1) * 128 + m.getNoteNumber())] = false;
        if (! melody) midiChords.off (m.getNoteNumber());
    }
    else if (m.isAllNotesOff() || m.isAllSoundOff())
    {
        held.fill (false);
        midiChords.allOff();
    }
}

/** Elige el acorde que manda: MIDI, lo escrito, Live y lo oído, en ese orden, o solo la fuente pedida. */
void VocalChiefProcessor::updateChord (double beat, double seconds)
{
    using Source = vc::ChordSource;
    const auto wanted = chordSource();
    const bool playing = telemetry.playing.load();
    midiChords.update (seconds, latchParam->load() > 0.5f);
    writtenChord = playing ? harmony.written (beat + chordAhead * telemetry.bpm.load() / 60.0, writtenChord) : vc::harmony::Chord {};
    if (playing || trackMode())
    {
        stepsAsked = 0;
        hand = -1;
    }
    else if (const int by = stepsAsked.exchange (0); by != 0)
    {
        if (const int next = harmony.advance (hand, by); next != vc::HarmonyBook::busy) hand = next;
        else stepsAsked += by; // la progresión se está cambiando: en el trozo siguiente
    }
    handChord = hand >= 0 ? harmony.step (hand, handChord) : vc::harmony::Chord {};
    telemetry.handStep = hand;
    chord = {};
    int from = 0;
    const auto offer = [&] (Source s, const vc::harmony::Chord& c) {
        if (from == 0 && c.valid() && (wanted == s || wanted == Source::Best))
        {
            chord = c;
            from = (int) s;
        }
    };
    offer (Source::Written, handChord); // lo pasado a mano gana siempre
    if (! stepping()) offer (Source::Midi, midiChords.chord());
    offer (Source::Written, writtenChord);
    offer (Source::Live, liveChord);
    offer (Source::Heard, heardChord);
    telemetry.chordFrom = from;
    telemetry.chordNow = packChord (chord);
}

/** Acordes de oído (RF-AUTO-01): solo se calcula si se ha pedido y hay algo conectado a la entrada lateral. */
void VocalChiefProcessor::listen (const juce::AudioBuffer<float>& bus, int n)
{
    const auto wanted = chordSource();
    const bool on = (wanted == vc::ChordSource::Heard || wanted == vc::ChordSource::Best) && bus.getNumChannels() > 0;
    if (! on)
    {
        if (telemetry.hearing.load()) { recognizer.reset(); heardChord = {}; telemetry.heardConfidence = 0.0f; }
        telemetry.hearing = false;
        return;
    }
    telemetry.hearing = true;
    float mono[chunk];
    for (int pos = 0; pos < n; pos += chunk)
    {
        const int m = std::min (chunk, n - pos);
        juce::FloatVectorOperations::copy (mono, bus.getReadPointer (0, pos), m);
        if (bus.getNumChannels() > 1)
        {
            juce::FloatVectorOperations::add (mono, bus.getReadPointer (1, pos), m);
            juce::FloatVectorOperations::multiply (mono, 0.5f, m);
        }
        if (! recognizer.push (mono, m))
            continue;
        // Con dudas o en silencio se queda el acorde anterior.
        const auto& c = recognizer.current();
        telemetry.heardConfidence = c.root >= 0 ? c.confidence : 0.0f;
        if (c.root >= 0 && c.confidence >= 0.5f)
        {
            heardChord = vc::harmony::chordFrom (c.root, c.root, vc::harmony::rotate (vc::harmony::kChordQualities[(size_t) c.quality].tones, c.root));
            lastHeard = clock;
        }
    }
}

/** Cuenta a `harmony` lo que ha sonado en este bloque: un aviso por cambio de acorde o cada décima de segundo. */
void VocalChiefProcessor::report (int n)
{
    const double rate = getSampleRate(), bps = telemetry.bpm.load() / 60.0;
    const double beat = telemetry.ppq.load(), seconds = songSeconds(), end = beat + n / rate * bps;
    const auto flush = [this] {
        if (told.open && told.toBeat > told.fromBeat)
            harmony.played (told.fromBeat, told.toBeat, told.fromSeconds, told.toSeconds, told.hasLive ? &told.live : nullptr, told.hasHeard ? &told.heard : nullptr);
        told.open = false;
    };
    if (! telemetry.playing.load() || bps <= 0.0 || isNonRealtime())
    {
        flush();
        return;
    }
    const bool jump = ! told.open || std::abs (beat - told.toBeat) > 0.01;
    if (jump)
    {
        flush();
        lastHeard = -1;
        if (trackMode()) recognizer.reset(); // que lo de antes del salto no se apunte aquí
        harmony.played (beat, beat, seconds, seconds, nullptr, nullptr); // empieza una pasada: antes que sus notas
    }
    // Tras dos segundos sin oír nada claro no se apunta nada: así, sin acompañamiento no se borra lo aprendido.
    const bool hears = telemetry.hearing.load() && lastHeard >= 0 && (double) (clock - lastHeard) < 2.0 * rate;
    if (! jump && (liveThere != told.hasLive || ! (liveChord == told.live) || hears != told.hasHeard || ! (heardChord == told.heard) || seconds - told.fromSeconds >= 0.1))
        flush();
    if (! told.open)
        told = { true, beat, beat, seconds, seconds, liveChord, heardChord, liveThere, hears };
    told.toBeat = end;
    told.toSeconds = seconds + n / rate;
}

void VocalChiefProcessor::assignVoiceNotes()
{
    std::array<int, vc::numVoices> note;
    note.fill (-1);
    if (midiModeParam->load() < 0.5f)
    {
        // Canales 1-4 → H1-H4: la nota más aguda pulsada en cada canal.
        for (int v = 0; v < vc::numVoices; ++v)
            for (int n = 127; n >= 0; --n)
                if (held[(size_t) (v * 128 + n)]) { note[(size_t) v] = n; break; }
    }
    else
    {
        // Un canal (cualquiera) por altura: la más aguda a la primera voz en modo MIDI, la siguiente a la segunda...
        int n = 127;
        for (int v = 0; v < vc::numVoices; ++v)
        {
            if (juce::roundToInt (voiceParams[(size_t) v].mode->load()) != (int) vc::VoiceMode::Midi)
                continue;
            for (; n >= 0 && note[(size_t) v] < 0; --n)
                for (int ch = 0; ch < 16; ++ch)
                    if (held[(size_t) (ch * 128 + n)]) { note[(size_t) v] = n; break; }
        }
    }
    auto& engine = engines[(size_t) currentRegister];
    for (int v = 0; v < vc::numVoices; ++v)
        engine.setMidiNote (v, note[(size_t) v]);
}

void VocalChiefProcessor::readTransport (bool withReference)
{
    // Los campos pueden faltar: se conserva lo último válido.
    bool playing = false;
    if (auto* head = getPlayHead())
        if (auto pos = head->getPosition())
        {
            telemetry.hasTransport = true;
            playing = pos->getIsPlaying();
            if (auto p = pos->getPpqPosition()) telemetry.ppq = *p;
            if (auto b = pos->getBpm(); b && *b > 0.0) telemetry.bpm = *b;
            if (auto t = pos->getTimeSignature(); t && t->numerator > 0 && t->denominator > 0) telemetry.barBeats = t->numerator * 4.0 / t->denominator;
            if (auto s = pos->getTimeInSamples()) telemetry.sample = *s;
            else if (telemetry.bpm.load() > 0.0) telemetry.sample = std::llround (telemetry.ppq.load() * 60.0 / telemetry.bpm.load() * getSampleRate());
        }
    if (withReference)
    {
        // Sin DAW, la canción es la base.
        const double bpm = juce::jlimit (30.0, 300.0, (double) reference.tempo.load());
        playing = reference.playing();
        telemetry.hasTransport = true;
        telemetry.bpm = bpm;
        telemetry.barBeats = 4.0;
        telemetry.sample = reference.position();
        telemetry.ppq = (double) reference.position() / getSampleRate() * bpm / 60.0;
    }
    telemetry.playing = playing;
    telemetry.nonRealtime = isNonRealtime();
}

void VocalChiefProcessor::readParameters (bool bypassed)
{
    const auto wanted = requestedSetup();
    telemetry.latencyPending = wanted.reg != appliedRegister.load() || wanted.align != appliedAlign.load();
    const int reg = appliedRegister.load();
    if (reg != currentRegister)
    {
        currentRegister = reg;
        engines[(size_t) reg].reset();
    }

    auto& engine = engines[(size_t) currentRegister];
    engine.setGate (juce::Decibels::decibelsToGain (gateParam->load()));
    engine.setUnvoicedGain (consonantsParam->load() * 0.01f);
    engine.setNatural (naturalParam->load() * 0.01f);
    engine.setGlide (glideParam->load());
    engine.setScale (scaleInUse());
    engine.setArrange (arrangeStyle(), arrangeHeight());
    engine.setAlternatives (liveAlternatives);
    engine.setTuning (12.0f * std::log2 (tuningInUse() / 440.0f));
    const auto wantedChords = chordSource();
    liveThere = (wantedChords == vc::ChordSource::Live || wantedChords == vc::ChordSource::Best) && telemetry.playing.load() && link->alive();
    if (! liveThere)
        liveChord = {};
    else if (const auto now = link->at (masterlink::Source::Chords, telemetry.ppq.load() + chordAhead * telemetry.bpm.load() / 60.0); ! now.busy)
        liveChord = now.hasNow ? vc::harmony::chordFrom (now.now.root, now.now.bass, (vc::harmony::PcMask) (now.now.mask & 0xfff)) : vc::harmony::Chord {};

    const bool wantStems = outputModeParam->load() > 0.5f;
    const bool stems = wantStems && auxActive > 0;
    telemetry.stemsActive = stems;
    telemetry.stemsFallback = wantStems && ! stems;      // STEMS pedido pero el host no conectó H1-H4: MIX y aviso
    int onMain = 0;
    const bool anySolo = std::any_of (voiceParams.begin(), voiceParams.end(), [] (const auto& p) { return p.solo->load() > 0.5f; });
    const float harmonies = bypassed ? 0.0f : gainOf (harmonyLevelParam->load());
    auto aim = [this] (Smooth& s, float target) {
        if (snapGains) s.setCurrentAndTargetValue (target);
        else           s.setTargetValue (target);
    };
    for (int v = 0; v < vc::numVoices; ++v)
    {
        const auto& p = voiceParams[(size_t) v];
        engine.setVoice (v, { (vc::VoiceMode) juce::roundToInt (p.mode->load()), juce::roundToInt (p.semitones->load()),
                              juce::roundToInt (p.degrees->load()) + firstDegree });
        engine.setCharacter (v, p.timbre->load(), p.vibrato->load() * 0.01f);
        engine.setNoises (v, p.consonants->load() * 0.01f, p.breaths->load() * 0.01f);
        const bool heard = p.mute->load() < 0.5f && (! anySolo || p.solo->load() > 0.5f);
        const float level = heard ? harmonies * gainOf (p.level->load()) : 0.0f;
        // Una voz sale por su Hn solo si el host la ha conectado; si no, por la principal: nunca se pierde (KI-017).
        const bool toAux = stems && v + 1 < getBusCount (false) && getChannelCountOfBus (false, v + 1) > 0;
        const float angle = (p.pan->load() * 0.005f + 0.5f) * juce::MathConstants<float>::halfPi;   // potencia constante
        auto& g = gains[(size_t) v];
        aim (g.mainL, toAux ? 0.0f : level * std::cos (angle));
        aim (g.mainR, toAux ? 0.0f : level * std::sin (angle));
        aim (g.aux, toAux ? level : 0.0f);
        if (stems && ! toAux && p.mode->load() > 0.5f)
            onMain |= 1 << v;
    }
    telemetry.voicesOnMain = onMain;
    // En Pista la voz original se calla (el duplicado canta solo la armonía), salvo que se pida; al capturar se oye siempre.
    const bool leadOn = ! trackMode() || trackLeadParam->load() > 0.5f || track.capturing();
    aim (leadGain, bypassed ? 1.0f : leadOn ? gainOf (leadLevelParam->load()) : 0.0f);
    snapGains = false;
}

void VocalChiefProcessor::copyLead (const juce::AudioBuffer<float>& mainIn, int pos, int n)
{
    using Ops = juce::FloatVectorOperations;
    const int channels = mainIn.getNumChannels();
    for (int c = 0; c < 2; ++c)
    {
        auto* d = leadScratch.getWritePointer (c);
        if (channels > 0) Ops::copy (d, mainIn.getReadPointer (std::min (c, channels - 1), pos), n);
        else              Ops::clear (d, n);
    }
    auto* mono = leadScratch.getWritePointer (2);
    Ops::copy (mono, leadScratch.getReadPointer (0), n);
    Ops::add (mono, leadScratch.getReadPointer (1), n);
    Ops::multiply (mono, 0.5f, n);
}

void VocalChiefProcessor::writeLead (juce::AudioBuffer<float>& mainOut, int pos, int n)
{
    const int latency = appliedLatency.load(), size = delayLine.getNumSamples();
    auto* outL = mainOut.getWritePointer (0, pos);
    auto* outR = mainOut.getWritePointer (1, pos);
    auto* dl = delayLine.getWritePointer (0);
    auto* dr = delayLine.getWritePointer (1);
    const auto* inL = leadScratch.getReadPointer (0);
    const auto* inR = leadScratch.getReadPointer (1);
    for (int i = 0; i < n; ++i)
    {
        dl[delayWrite] = inL[i];
        dr[delayWrite] = inR[i];
        int r = delayWrite - latency;
        if (r < 0) r += size;
        const float g = leadGain.getNextValue();
        outL[i] = dl[r] * g;
        outR[i] = dr[r] * g;
        if (++delayWrite >= size) delayWrite = 0;
    }
}

void VocalChiefProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) { process (buffer, midi, false); }

void VocalChiefProcessor::process (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi, bool bypassed)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    telemetry.blocks.fetch_add (1);
    if (numSamples > telemetry.maxBlockSeen.load())
        telemetry.maxBlockSeen = numSamples;
    const bool withReference = standalone && reference.begin();
    readTransport (withReference);
    readParameters (bypassed);

    // Sidechain: antes de escribir, porque comparte canales con la salida.
    double sc = 0.0;
    if (getBusCount (true) > 1 && getChannelCountOfBus (true, 1) > 0 && numSamples > 0)
    {
        const auto bus = getBusBuffer (buffer, true, 1);
        for (int c = 0; c < bus.getNumChannels(); ++c)
            sc += juce::square ((double) bus.getRMSLevel (c, 0, numSamples)) / bus.getNumChannels();
        listen (bus, numSamples);
    }
    else if (withReference)
    {
        const auto base = reference.ahead (numSamples);
        listen (base, base.getNumSamples());
    }
    else listen ({}, 0);
    report (numSamples);
    const double beatsPerSample = telemetry.bpm.load() / 60.0 / getSampleRate(), blockBeat = telemetry.ppq.load();
    telemetry.sidechainRms = (float) std::sqrt (sc);

    const auto mainIn = getBusBuffer (buffer, true, 0);
    auto mainOut = getBusBuffer (buffer, false, 0);
    auto& engine = engines[(size_t) currentRegister];
    double leadSum = 0.0;
    const bool tracking = trackMode(), switched = tracking != wasTrack;
    wasTrack = tracking;
    if (switched && ! tracking)
    {
        engine.reset();
        track.idle();
    }

    // Se trocea en los eventos MIDI (a su muestra exacta) y cada `chunk` muestras.
    auto event = midi.cbegin();
    int pos = 0;
    for (;;)
    {
        bool changed = pos == 0; // el modo de reparto puede haber cambiado
        while (event != midi.cend() && ((*event).samplePosition <= pos || pos >= numSamples))
        {
            handleMidi ((*event).getMessage(), blockBeat + (*event).samplePosition * beatsPerSample);
            ++event;
            changed = true;
        }
        if (changed)
            assignVoiceNotes();
        if (pos >= numSamples)
            break;
        int n = std::min (chunk, numSamples - pos);
        if (event != midi.cend())
            n = std::min (n, (*event).samplePosition - pos);

        updateChord (blockBeat + pos * beatsPerSample, (double) clock / getSampleRate());
        engine.setChord (chord);
        clock += n;

        copyLead (mainIn, pos, n);
        for (int b = 0; b < getBusCount (false); ++b)
        {
            auto bus = getBusBuffer (buffer, false, b);
            for (int c = 0; c < bus.getNumChannels(); ++c)
                bus.clear (c, pos, n);
        }
        const auto* mono = leadScratch.getReadPointer (2);
        for (int i = 0; i < n; ++i)
            leadSum += (double) mono[i] * mono[i];

        float* voices[vc::numVoices];
        for (int v = 0; v < vc::numVoices; ++v)
            voices[v] = voiceScratch.getWritePointer (v);
        bool jump = switched && pos == 0;
        if (tracking) jump = track.process (mono, voices, n, { telemetry.playing.load(), telemetry.sample.load() + pos }, isNonRealtime()) || jump;
        else          engine.process (mono, voices, n);
        for (int v = 0; v < vc::numVoices; ++v)
        {
            auto& s = step[(size_t) v];
            if (jump) s = lastOut[(size_t) v] - voices[v][0]; // el salto se reparte en unos milisegundos
            if (std::abs (s) > 1.0e-6f)
                for (int i = 0; i < n; ++i)
                {
                    voices[v][i] += s;
                    s *= stepKeep;
                }
            lastOut[(size_t) v] = voices[v][n - 1];
        }
        writeLead (mainOut, pos, n);

        for (int v = 0; v < vc::numVoices; ++v)
        {
            auto& g = gains[(size_t) v];
            auto* outL = mainOut.getWritePointer (0, pos);
            auto* outR = mainOut.getWritePointer (1, pos);
            for (int i = 0; i < n; ++i)
            {
                outL[i] += voices[v][i] * g.mainL.getNextValue();
                outR[i] += voices[v][i] * g.mainR.getNextValue();
            }
            if (v + 1 < getBusCount (false) && getChannelCountOfBus (false, v + 1) > 1)
            {
                auto aux = getBusBuffer (buffer, false, v + 1);
                auto* auxL = aux.getWritePointer (0, pos);
                auto* auxR = aux.getWritePointer (1, pos);
                for (int i = 0; i < n; ++i)
                    auxL[i] = auxR[i] = voices[v][i] * g.aux.getNextValue();
            }
        }
        if (withReference) reference.mix (mainOut, pos, n);
        pos += n;
    }
    if (withReference) reference.end();

    telemetry.leadRms = numSamples > 0 ? (float) std::sqrt (leadSum / numSamples) : 0.0f;
    telemetry.leadState = (int) engine.state();
    telemetry.leadNote = engine.leadNote();
    telemetry.leadF0 = engine.pitch().voiced ? engine.pitch().f0 : 0.0f;
    telemetry.leadClarity = engine.pitch().clarity;
    for (int v = 0; v < vc::numVoices; ++v)
        telemetry.voiceNote[v] = tracking ? track.voiceNote (v) : engine.voiceNote (v);
    if (tracking)
        telemetry.leadNote = track.leadNote();
    telemetry.arrangedKind = tracking ? -1 : engine.arrangedKind();
}

void VocalChiefProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    // Mismo camino que en marcha: la lead respeta la latencia declarada y las armonías se funden en vez de cortarse (KI-020).
    // El motor sigue analizando, así que al volver las voces entran ya en su nota.
    process (buffer, midi, true);
}

void VocalChiefProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto tree = state.copyState();
    tree.setProperty ("stateVersion", 2, nullptr);
    juce::ignoreUnused (liveKey()); // pone al día heldKey
    tree.setProperty ("liveKey", heldKey.load(), nullptr);
    tree.setProperty ("liveTuning", heldTuning.load(), nullptr);
    tree.setProperty ("windowScale", windowScale.load(), nullptr);
    tree.setProperty ("liveScaleName", liveScaleName(), nullptr);
    juce::StringArray chosen;
    for (int k = 0; k < vc::harmony::chordKinds; ++k)
        if (const int a = liveAlternative (k); a >= 0) chosen.add (juce::String (k) + ":" + juce::String (a));
    if (chosen.isEmpty()) tree.removeProperty ("alternatives", nullptr);
    else                  tree.setProperty ("alternatives", chosen.joinIntoString (" "), nullptr);
    // JUCE deja sin valor los parámetros que siguen en el de fábrica: se escriben todos, para que cambiar un valor de
    // fábrica en otra versión no altere los proyectos guardados (KI-021).
    for (auto child : tree)
        if (auto* value = state.getRawParameterValue (child["id"].toString()))
            child.setProperty ("value", value->load(), nullptr);
    tree.removeChild (tree.getChildWithName (vc::HarmonyBook::treeType), nullptr);
    tree.appendChild (harmony.save(), nullptr);
    tree.removeChild (tree.getChildWithName ("REFERENCE"), nullptr);
    if (standalone)
        tree.appendChild ({ "REFERENCE", { { "file", reference.file().getFullPathName() }, { "level", reference.level.load() }, { "tempo", reference.tempo.load() } } }, nullptr);
    if (auto xml = tree.createXml())
        copyXmlToBinary (*xml, dest);
    track.save (dest); // detrás del XML: las versiones anteriores lo ignoran
}

void VocalChiefProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (state.state.getType()))
        {
            const int live = xml->getIntAttribute ("liveKey", 0);
            const bool sane = (live & 1) != 0 && ((live >> 4) & 15) < 12 && ((live >> 8) & 1) != 0 && (live >> 20) == 0;
            heldKey = sane ? live : 0;
            const auto a4 = (float) xml->getDoubleAttribute ("liveTuning", 440.0);
            heldTuning = saneTuning (a4) ? a4 : 440.0f;
            if (const auto z = (float) xml->getDoubleAttribute ("windowScale", 1.0); z >= 0.5f && z <= 3.0f) windowScale = z;
            {
                const juce::ScopedLock sl (nameLock);
                heldScaleName = xml->getStringAttribute ("liveScaleName").substring (0, 60);
            }
            std::array<int, vc::harmony::chordKinds> chosen;
            chosen.fill (-1);
            for (const auto& item : juce::StringArray::fromTokens (xml->getStringAttribute ("alternatives"), " ", ""))
                if (const int k = item.upToFirstOccurrenceOf (":", false, false).getIntValue(), a = item.fromFirstOccurrenceOf (":", false, false).getIntValue();
                    item.containsChar (':') && k >= 0 && k < vc::harmony::chordKinds && a >= 0 && a < 4) chosen[(size_t) k] = a;
            for (size_t k = 0; k < chosen.size(); ++k) liveAlternatives[k] = (int8_t) chosen[k];
            auto tree = juce::ValueTree::fromXml (*xml);
            const auto book = tree.getChildWithName (vc::HarmonyBook::treeType);
            tree.removeChild (book, nullptr);
            if (const auto base = tree.getChildWithName ("REFERENCE"); standalone && base.isValid())
            {
                const auto number = [&base] (const char* id, float lo, float hi, float otherwise) {
                    const float x = base.getProperty (id, otherwise);
                    return std::isfinite (x) ? juce::jlimit (lo, hi, x) : otherwise;
                };
                reference.level = number ("level", -60.0f, 6.0f, 0.0f);
                reference.tempo = number ("tempo", 30.0f, 300.0f, 120.0f);
                if (const auto path = base["file"].toString(); juce::File::isAbsolutePath (path) && juce::File (path).existsAsFile() && juce::File (path) != reference.file())
                    reference.load (juce::File (path));
            }
            // Hasta la 0.10 solo había un interruptor «Acordes de Live».
            const auto old = tree.getChildWithProperty ("id", "chordsFromLive");
            if (old.isValid() && (float) old.getProperty ("value", 0.0f) > 0.5f && ! tree.getChildWithProperty ("id", "chords").isValid())
                tree.appendChild ({ "PARAM", { { "id", "chords" }, { "value", (float) (int) vc::ChordSource::Live } } }, nullptr);
            state.replaceState (tree);
            harmony.restore (book);
            updateHarmony();
            // Formato de copyXmlToBinary: 8 bytes de cabecera, el texto y un cero.
            const size_t used = 9 + (size_t) juce::ByteOrder::littleEndianInt (static_cast<const char*> (data) + 4);
            if ((size_t) size > used) track.restore (static_cast<const char*> (data) + used, (size_t) size - used);
            else                      track.restore (nullptr, 0);
        }
}

juce::AudioProcessorEditor* VocalChiefProcessor::createEditor() { return new VocalChiefWindow (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VocalChiefProcessor(); }
