#include "PluginProcessor.h"
#include "../ui/PluginEditor.h"

#include <cmath>

namespace
{
juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "outputMode", 1 }, "Salida",
                                                        StringArray { "MIX", "STEMS" }, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "midiMode", 1 }, "MIDI directo",
                                                        StringArray { String::fromUTF8 ("Canales 1-4"), String::fromUTF8 ("Un canal por altura") }, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "testLatency", 1 }, "Latencia de prueba",
                                                        StringArray { "0", "480", "1024", "2048", "4096" }, 0));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "testTones", 1 }, "Tonos de prueba", true));
    return layout;
}

constexpr float toneLevel = 0.125f;                  // -18 dBFS por voz
constexpr float panPositions[vc::numVoices] = { -0.6f, -0.2f, 0.2f, 0.6f };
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
      state (*this, nullptr, "VocalChief", createLayout())
{
    outputModeParam = state.getRawParameterValue ("outputMode");
    midiModeParam = state.getRawParameterValue ("midiMode");
    latencyParam = state.getRawParameterValue ("testLatency");
    tonesParam = state.getRawParameterValue ("testTones");
    voiceNote.fill (-1);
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

int VocalChiefProcessor::requestedLatency() const
{
    const int index = juce::jlimit (0, (int) std::size (latencyChoices) - 1, (int) latencyParam->load());
    return latencyChoices[index];
}

void VocalChiefProcessor::prepareToPlay (double newSampleRate, int samplesPerBlock)
{
    sampleRate = newSampleRate;
    const int block = std::max (samplesPerBlock, 1);
    // Algunos hosts (FL Studio) envían bloques mayores que el anunciado: margen ×4, y processBlock trocea si aun así no cabe.
    leadScratch.setSize (1, block * 4, false, true, false);
    delayLine.setSize (2, vc::maxLatencySamples + 1, false, true, false);
    delayLine.clear();
    delayWrite = 0;
    phase.fill (0.0);
    gain.fill (0.0);
    held.fill (false);
    voiceNote.fill (-1);
    updateBusInfo();

    // La latencia inicial se aplica aquí (fuera del audio): es el valor que el host leerá tras preparar.
    const int initial = requestedLatency();
    appliedLatency = initial;
    setLatencySamples (initial);
    telemetry.latencyApplied = initial;
    telemetry.latencyRequested = initial;
    telemetry.latencyPending = false;
}

bool VocalChiefProcessor::applyPendingLatency()
{
    const int wanted = requestedLatency();
    telemetry.latencyRequested = wanted;
    if (wanted == appliedLatency.load())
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
    appliedLatency = wanted;
    setLatencySamples (wanted);               // hilo de mensajes: el aviso al host nunca sale del audio (lección de apeSCape)
    telemetry.latencyApplied = wanted;
    telemetry.latencyPending = false;
    return true;
}

void VocalChiefProcessor::assignVoiceNotes (const juce::MidiBuffer& midi)
{
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        const int ch = juce::jlimit (1, 16, m.getChannel());
        if (m.isNoteOn())
        {
            held[(size_t) ((ch - 1) * 128 + m.getNoteNumber())] = true;
            telemetry.midiNoteOns.fetch_add (1);
            telemetry.lastNote = m.getNoteNumber();
            telemetry.lastChannel = ch;
        }
        else if (m.isNoteOff())
            held[(size_t) ((ch - 1) * 128 + m.getNoteNumber())] = false;
        else if (m.isAllNotesOff() || m.isAllSoundOff())
            held.fill (false);
    }

    voiceNote.fill (-1);
    if (midiModeParam->load() < 0.5f)
    {
        // Canales 1-4 → H1-H4: la nota más aguda pulsada en cada canal.
        for (int v = 0; v < vc::numVoices; ++v)
            for (int n = 127; n >= 0; --n)
                if (held[(size_t) (v * 128 + n)]) { voiceNote[(size_t) v] = n; break; }
    }
    else
    {
        // Un canal (cualquiera) por altura: la más aguda → H1, la siguiente → H2...
        int v = 0;
        for (int n = 127; n >= 0 && v < vc::numVoices; --n)
        {
            bool any = false;
            for (int ch = 0; ch < 16 && ! any; ++ch)
                any = held[(size_t) (ch * 128 + n)];
            if (any)
                voiceNote[(size_t) v++] = n;
        }
    }
    for (int v = 0; v < vc::numVoices; ++v)
        telemetry.voiceNote[v] = voiceNote[(size_t) v];
}

void VocalChiefProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    telemetry.blocks.fetch_add (1);
    if (numSamples > telemetry.maxBlockSeen.load())
        telemetry.maxBlockSeen = numSamples;

    // Transporte (los campos pueden faltar: se conserva lo último válido).
    bool playing = false;
    if (auto* head = getPlayHead())
        if (auto pos = head->getPosition())
        {
            telemetry.hasTransport = true;
            playing = pos->getIsPlaying();
            if (auto p = pos->getPpqPosition()) telemetry.ppq = *p;
            if (auto b = pos->getBpm(); b && *b > 0.0) telemetry.bpm = *b;
        }
    telemetry.playing = playing;
    telemetry.nonRealtime = isNonRealtime();
    telemetry.latencyPending = requestedLatency() != appliedLatency.load();

    assignVoiceNotes (midi);

    // 1. Entradas antes de escribir nada (los buffers de entrada y salida comparten canales).
    auto mainIn = getBusBuffer (buffer, true, 0);
    if (leadScratch.getNumSamples() < numSamples)
    {
        // Bloque mayor que el reservado: no se reserva en el audio. Se deja pasar en silencio y se marca.
        buffer.clear();
        return;
    }
    auto* lead = leadScratch.getWritePointer (0);
    const int inCh = mainIn.getNumChannels();
    if (inCh > 0)
    {
        juce::FloatVectorOperations::copy (lead, mainIn.getReadPointer (0), numSamples);
        if (inCh > 1)
        {
            juce::FloatVectorOperations::add (lead, mainIn.getReadPointer (1), numSamples);
            juce::FloatVectorOperations::multiply (lead, 0.5f, numSamples);
        }
    }
    else
        juce::FloatVectorOperations::clear (lead, numSamples);

    float leadSum = 0.0f;
    for (int i = 0; i < numSamples; ++i)
        leadSum += lead[i] * lead[i];
    telemetry.leadRms = numSamples > 0 ? std::sqrt (leadSum / (float) numSamples) : 0.0f;

    if (getBusCount (true) > 1 && getChannelCountOfBus (true, 1) > 0)
    {
        auto sc = getBusBuffer (buffer, true, 1);
        float s = 0.0f;
        for (int c = 0; c < sc.getNumChannels(); ++c)
            for (int i = 0; i < numSamples; ++i)
                s += sc.getSample (c, i) * sc.getSample (c, i);
        telemetry.sidechainRms = std::sqrt (s / (float) std::max (1, numSamples * sc.getNumChannels()));
    }
    else
        telemetry.sidechainRms = 0.0f;

    // 2. Salidas.
    const bool wantStems = outputModeParam->load() > 0.5f;
    const bool stems = wantStems && auxActive > 0;
    telemetry.stemsActive = stems;
    telemetry.stemsFallback = wantStems && ! stems;      // STEMS pedido pero el host no conectó H1-H4: MIX y aviso

    for (int b = 0; b < getBusCount (false); ++b)
        getBusBuffer (buffer, false, b).clear();
    auto mainOut = getBusBuffer (buffer, false, 0);

    // Lead retrasada la latencia declarada (dry alineado).
    const int latency = appliedLatency.load();
    const int dlSize = delayLine.getNumSamples();
    auto* dl = delayLine.getWritePointer (0);
    for (int i = 0; i < numSamples; ++i)
    {
        dl[delayWrite] = lead[i];
        int r = delayWrite - latency;
        if (r < 0) r += dlSize;
        const float dry = dl[r];
        mainOut.setSample (0, i, dry);
        mainOut.setSample (1, i, dry);
        if (++delayWrite >= dlSize) delayWrite = 0;
    }

    // Tonos de prueba: Hn suena en su nota MIDI; rampa de 5 ms para no hacer clic.
    const bool tones = tonesParam->load() > 0.5f;
    const double ramp = 1.0 / (0.005 * sampleRate);
    for (int v = 0; v < vc::numVoices; ++v)
    {
        const int note = voiceNote[(size_t) v];
        const double target = (tones && note >= 0) ? 1.0 : 0.0;
        if (note < 0 && gain[(size_t) v] <= 0.0)
            continue;
        const double freq = note >= 0 ? 440.0 * std::pow (2.0, (note - 69) / 12.0) : 0.0;
        const double inc = freq / sampleRate;

        float* outL;
        float* outR;
        float panL = 1.0f, panR = 1.0f;
        if (stems)
        {
            if (v + 1 >= getBusCount (false) || getChannelCountOfBus (false, v + 1) == 0)
            {
                phase[(size_t) v] = 0.0; gain[(size_t) v] = 0.0;
                continue;                                   // ese bus no está conectado
            }
            auto aux = getBusBuffer (buffer, false, v + 1);
            outL = aux.getWritePointer (0);
            outR = aux.getWritePointer (1);
        }
        else
        {
            outL = mainOut.getWritePointer (0);
            outR = mainOut.getWritePointer (1);
            const float p = (panPositions[v] + 1.0f) * 0.5f;          // ley de potencia constante
            panL = std::cos (p * juce::MathConstants<float>::halfPi);
            panR = std::sin (p * juce::MathConstants<float>::halfPi);
        }

        double ph = phase[(size_t) v], g = gain[(size_t) v];
        for (int i = 0; i < numSamples; ++i)
        {
            g += juce::jlimit (-ramp, ramp, target - g);
            const float s = (float) (std::sin (juce::MathConstants<double>::twoPi * ph) * g) * toneLevel;
            outL[i] += s * panL;
            outR[i] += s * panR;
            ph += inc;
            if (ph >= 1.0) ph -= 1.0;
        }
        phase[(size_t) v] = ph;
        gain[(size_t) v] = g;
    }
}

void VocalChiefProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    // El bypass respeta la latencia declarada (fallo encontrado en apeSCape): la lead sale con el mismo retraso.
    const int numSamples = buffer.getNumSamples();
    auto mainIn = getBusBuffer (buffer, true, 0);
    if (leadScratch.getNumSamples() < numSamples)
    {
        buffer.clear();
        return;
    }
    auto* lead = leadScratch.getWritePointer (0);
    if (mainIn.getNumChannels() > 0)
    {
        juce::FloatVectorOperations::copy (lead, mainIn.getReadPointer (0), numSamples);
        if (mainIn.getNumChannels() > 1)
        {
            juce::FloatVectorOperations::add (lead, mainIn.getReadPointer (1), numSamples);
            juce::FloatVectorOperations::multiply (lead, 0.5f, numSamples);
        }
    }
    else
        juce::FloatVectorOperations::clear (lead, numSamples);

    for (int b = 0; b < getBusCount (false); ++b)
        getBusBuffer (buffer, false, b).clear();
    auto mainOut = getBusBuffer (buffer, false, 0);
    const int latency = appliedLatency.load();
    const int dlSize = delayLine.getNumSamples();
    auto* dl = delayLine.getWritePointer (0);
    for (int i = 0; i < numSamples; ++i)
    {
        dl[delayWrite] = lead[i];
        int r = delayWrite - latency;
        if (r < 0) r += dlSize;
        mainOut.setSample (0, i, dl[r]);
        mainOut.setSample (1, i, dl[r]);
        if (++delayWrite >= dlSize) delayWrite = 0;
    }
}

void VocalChiefProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto tree = state.copyState();
    tree.setProperty ("stateVersion", 1, nullptr);
    if (auto xml = tree.createXml())
        copyXmlToBinary (*xml, dest);
}

void VocalChiefProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* VocalChiefProcessor::createEditor() { return new VocalChiefEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VocalChiefProcessor(); }
