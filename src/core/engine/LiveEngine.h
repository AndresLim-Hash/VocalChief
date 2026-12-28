// Etapa 5: motor LIVE. Une detector de F0, notas, modo de cada voz y transposición PSOLA (un análisis, cuatro voces).
// Sin JUCE y sin reservas fuera de prepare(). El resultado no depende de cómo trocee el host los bloques: todas las
// decisiones se toman al completar una trama de análisis (cada 2,5 ms) o cuando cambian las notas MIDI.
#pragma once

#include "../analysis/Breath.h"
#include "../analysis/NoteTracker.h"
#include "../harmony/LiveHarmonizer.h"
#include "../harmony/VoiceModes.h"
#include "../voice/PsolaShifter.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <utility>

namespace vc
{
enum class VoiceMode
{
    Off,
    Fixed,    // semitonos constantes
    Diatonic, // grados de la tonalidad
    Midi      // nota absoluta recibida por MIDI
};

/** Lo que hace la voz principal en este momento. */
enum class LeadState
{
    Silence,    // por debajo de la puerta
    Unvoiced,   // hay sonido sin altura: consonantes, respiración
    Transition, // hay altura, pero se mueve o aún no hay nota
    Note        // nota estable
};

struct VoiceSetup
{
    VoiceMode mode = VoiceMode::Off;
    int semitones = 0; // Fixed
    int degrees = 0;   // Diatonic: 2 = 3ª arriba, -7 = 8ª abajo

    bool operator== (const VoiceSetup&) const = default;
};

class LiveEngine
{
public:
    static constexpr int numVoices = PsolaShifter::maxVoices;
    static constexpr int highestNote = 84; // C6 (D-052)

    void prepare (double sampleRate, Register reg, int lookahead = 0)
    {
        shifter.prepare (sampleRate, reg, PsolaShifter::MarkChoice::Nearest, PitchMethod::Voted, lookahead);
        sr = sampleRate;
        notes.prepare (sr / shifter.pitch().hopSize());
        breath.prepare (sr / shifter.pitch().hopSize());
        framesPerBlock = std::max (1, (int) (sr / shifter.pitch().hopSize()));
        envStep = (float) (1.0 / (0.010 * sr));
        const double frame = shifter.pitch().hopSize() / sr;
        slowKeep = (float) std::exp (-6.2832 * 0.5 * frame);
        fastKeep = (float) std::exp (-6.2832 * 5.0 * frame);
        gateOpen = (float) (1.0 - std::exp (-1.0 / (0.002 * sr)));
        gateClose = (float) (1.0 - std::exp (-1.0 / (0.020 * sr)));
        reset();
    }

    void reset() noexcept
    {
        shifter.reset();
        notes.reset();
        breath.reset();
        airy = 0.0f;
        lead = -1;
        decided = false;
        arranged = 0;
        implied = {};
        follow = 0.0f;
        gateGain = gateGoal = 0.0f;
        floorBlocks.fill (highestFloor); // baja a su sitio en la primera pausa
        floorFrames = 0;
        detune.fill (0.0f);
        slow.fill (0.0f);
        fast.fill (0.0f);
        naturalNow = held = swell = 0.0f;
        heldNote = -1;
        for (auto& c : character) c.phase = 0.0f;
        seed = 20271227u;
        leadState = LeadState::Silence;
        for (auto& v : voices)
        {
            const auto setup = v.setup;
            v = {};
            v.setup = setup;
        }
    }

    int latencySamples() const noexcept { return shifter.latencySamples(); }

    void setGate (float rmsLinear) noexcept
    {
        gate = rmsLinear;
        shifter.setGate (rmsLinear);
    }
    void setScale (const harmony::Scale& s) noexcept { scale = s; }
    /** Afinación de la canción respecto a La = 440, en semitonos. Solo decide qué nota se canta: las armonías siguen a la voz. */
    void setTuning (float semitones) noexcept
    {
        reference = 69.0f - semitones;
        notes.setTuning (semitones);
    }
    /** Con un acorde válido, las voces diatónicas toman de él la especie de su intervalo (modo cromático de D-055). */
    void setChord (const harmony::Chord& c) noexcept { chord = c; }
    /** Alternativa A-D para cada tipo de acorde del reparto; -1: la A. */
    void setAlternatives (const std::array<std::atomic<int8_t>, harmony::chordKinds>& wanted) noexcept
    {
        for (int k = 0; k < harmony::chordKinds; ++k)
            if (const int a = wanted[(size_t) k].load (std::memory_order_relaxed); a != alternatives[(size_t) k])
            {
                alternatives[(size_t) k] = (int8_t) a;
                if (harmonizer.setAlternative (k, a)) rethink = retarget = true;
            }
    }
    /** El tipo de acorde con el que se reparten ahora las voces; -1 si no se reparten. */
    int arrangedKind() const noexcept { return arrangeStyle >= 0 && arranged > 0 ? harmonizer.kind() : -1; }
    /** Reparto (RF-HAR-01): las voces en Diatónico se reparten las notas del acorde con un estilo, en vez de seguir cada una
        su intervalo. Sin acorde se deduce de la escala. `style` < 0: apagado. */
    void setArrange (int style, harmony::Height height) noexcept
    {
        if (style == arrangeStyle && height == arrangeHeight)
            return;
        arrangeStyle = style;
        arrangeHeight = height;
        arranged = 0;
        retarget = true;
    }
    void setGlide (float ms) noexcept { glideMs = ms; }
    void setUnvoicedGain (float g) noexcept { unvoicedGain = g; }
    /** Melismas (KI-018): mientras la lead se mueve, la armonía recorre la escala con ella (o mantiene su nota MIDI) sin
        esperar a que se decida la nota. En las notas estables no cambia nada. */
    void setFollowRuns (bool on) noexcept { followRuns = on; }
    struct RunParams
    {
        float hold = 0.0f;    // fracción de la distancia entre dos notas de la escala en que se mantiene el intervalo
        float leave = 0.6f;   // semitonos de la lead respecto a su nota para dejar de fiarse de ella
        float blendMs = 30.0f; // paso gradual entre la nota decidida y el seguimiento
        float glideMs = 30.0f;
    };
    void setRunParams (const RunParams& p) noexcept { run = p; }
    /** Claridad: ver PsolaShifter::setClarity. Además cierra las armonías cuando la lead baja de la puerta, para no multiplicar
        por cuatro el ruido de fondo. */
    void setClarity (bool on) noexcept
    {
        clarity = on;
        shifter.setClarity (on);
    }
    /** Variación natural (0-1): afinación que se mueve por su cuenta y timbre propio en cada voz. Con una sola voz encendida
        no actúa: a solas se prefiere sin ella (escucha del 27-12-2026). Necesita naturalLookahead() en prepare(). */
    void setNatural (float amount) noexcept { natural = amount; }
    static int naturalLookahead (double sampleRate) noexcept { return (int) std::ceil (0.001 * sampleRate); }
    void setVoice (int v, const VoiceSetup& s) noexcept { voices[(size_t) v].setup = s; }
    /** Carácter de una voz (RF-VOC-04): formantes en semitonos (negativo, más grande y oscura) y vibrato propio (0-1). */
    void setCharacter (int v, float formants, float vibrato) noexcept
    {
        if (formants != character[(size_t) v].formants)
            character[(size_t) v].scale = std::pow (2.0f, formants / 12.0f);
        character[(size_t) v].formants = formants;
        character[(size_t) v].vibrato = vibrato;
    }

    /** Cuánto se oyen en una voz las consonantes y las respiraciones (0-1), sobre setUnvoicedGain(). */
    void setNoises (int v, float consonants, float breaths) noexcept { noises[(size_t) v] = { consonants, breaths }; }

    /** Nota MIDI de cada voz (-1 = ninguna). Vale desde la muestra siguiente. */
    void setMidiNote (int v, int note) noexcept
    {
        auto& vo = voices[(size_t) v];
        if (vo.midi != note)
        {
            vo.midi = note;
            retarget = true;
        }
    }

    /** `in` y `out[v]` no pueden ser el mismo buffer. */
    void process (const float* in, float* const* out, int numSamples) noexcept
    {
        if (retarget)
            updateTargets (0.0f);
        int i = 0;
        while (i < numSamples)
        {
            const int left = shifter.samplesUntilFrame();
            const int n = std::min (numSamples - i, left);
            float* o[numVoices];
            for (int v = 0; v < numVoices; ++v)
                o[v] = out[v] + i;
            shifter.process (in + i, o, n);
            for (int v = 0; v < numVoices; ++v)
                applyEnvelope (voices[(size_t) v], o[v], n);
            if (clarity)
                applyGate (o, n);
            if (n == left)
                onFrame();
            i += n;
        }
    }

    //--- Para la interfaz y las pruebas.
    LeadState state() const noexcept { return leadState; }
    int leadNote() const noexcept { return leadState == LeadState::Silence ? -1 : lead; }
    const PitchFrame& pitch() const noexcept { return shifter.pitch().frame(); }
    /** Transposición actual de la voz v en semitonos, con el glide aplicado. */
    float voiceShift (int v) const noexcept { return voices[(size_t) v].current; }
    float voiceDetune (int v) const noexcept { return detune[(size_t) v]; }
    /** Apertura de la puerta de las armonías (0-1), con claridad activada. */
    float harmonyGate() const noexcept { return gateGain; }
    /** Nota que canta la voz v (-1 = callada). */
    int voiceNote (int v) const noexcept
    {
        const auto& vo = voices[(size_t) v];
        return vo.on && leadNote() >= 0 ? lead + (int) std::lround (vo.target) : -1;
    }

    static constexpr float vibratoHz[numVoices] = { 5.6f, 5.2f, 5.0f, 4.7f }, vibratoDepth = 0.5f; // semitonos con el vibrato al máximo

private:
    struct Noises { float consonants = 1.0f, breaths = 1.0f; };
    std::array<Noises, (size_t) numVoices> noises {};
    BreathDetector breath;
    float airy = 0.0f; // 0: consonante; 1: respiración
    struct Character { float formants = 0.0f, scale = 1.0f, vibrato = 0.0f, phase = 0.0f; };
    std::array<Character, (size_t) numVoices> character {};
    float held = 0.0f, swell = 0.0f;
    int heldNote = -1;
    struct VoiceState
    {
        VoiceSetup setup;
        int midi = -1;
        bool on = false;       // tiene una nota que cantar
        float target = 0.0f;   // semitonos respecto a la lead
        float current = 0.0f;  // tras el glide
        float env = 0.0f;
    };

    void applyEnvelope (VoiceState& v, float* o, int n) noexcept
    {
        const float goal = v.on ? 1.0f : 0.0f;
        if (v.env == goal)
        {
            if (goal == 0.0f)
                std::fill (o, o + n, 0.0f);
            return;
        }
        for (int i = 0; i < n; ++i)
        {
            v.env += std::clamp (goal - v.env, -envStep, envStep);
            o[i] *= v.env;
        }
    }

    void applyGate (float* const* o, int n) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            gateGain += (gateGoal - gateGain) * (gateGoal > gateGain ? gateOpen : gateClose);
            for (int v = 0; v < numVoices; ++v)
                o[v][i] *= gateGain;
        }
    }

    void onFrame() noexcept
    {
        const auto& f = shifter.pitch().frame();
        // Ruido de fondo: el nivel más bajo de los últimos 3-4 s sin altura, sin contar el silencio digital. La puerta se abre 14 dB por encima de él,
        // nunca por debajo de la del usuario ni por encima de -28 dBFS, y está cerrada del todo 6 dB antes.
        if (! f.voiced && f.rms > 1.0e-4f)
        {
            floorBlocks[0] = std::min (floorBlocks[0], f.rms);
            if (++floorFrames >= framesPerBlock)
            {
                floorFrames = 0;
                std::rotate (floorBlocks.begin(), floorBlocks.end() - 1, floorBlocks.end());
                floorBlocks[0] = highestFloor;
            }
        }
        const float noiseFloor = *std::min_element (floorBlocks.begin(), floorBlocks.end());
        const float threshold = std::max (gate, 5.0f * noiseFloor);
        gateGoal = f.voiced ? 1.0f : std::clamp (1.0f + 20.0f * std::log10 (std::max (f.rms, 1.0e-7f) / std::max (threshold, 1.0e-6f)) / 6.0f, 0.0f, 1.0f);
        notes.push (f);
        if (f.voiced && f.f0 > 0.0f)
        {
            // Al empezar una frase la nota decidida tarda unos 25 ms: mientras, vale la altura redondeada.
            leadPitch = reference + 12.0f * std::log2 (f.f0 / 440.0f);
            lead = notes.note() >= 0 ? notes.note() : (int) std::lround (leadPitch);
            decided = notes.note() >= 0;
            leadState = notes.note() >= 0 && notes.settled() ? LeadState::Note : LeadState::Transition;
            const bool moving = followRuns && (leadState != LeadState::Note || std::abs (leadPitch - (float) lead) > run.leave);
            const float step = run.blendMs > 0.0f ? (float) (1000.0 * shifter.pitch().hopSize() / sr) / run.blendMs : 1.0f;
            follow = std::clamp (follow + (moving ? step : -step), 0.0f, 1.0f);
        }
        else
            leadState = f.rms >= gate ? LeadState::Unvoiced : LeadState::Silence;
        const float air = breath.push (f.voiced, f.rms) ? 1.0f : 0.0f;
        airy += std::clamp (air - airy, -0.25f, 0.25f); // 10 ms
        updateNatural();
        updateTargets ((float) (1000.0 * shifter.pitch().hopSize() / sr));
    }

    /** Ruido casi gaussiano de varianza 1: suma de 12 uniformes. */
    float noise() noexcept
    {
        float s = -6.0f;
        for (int i = 0; i < 12; ++i)
        {
            seed = seed * 1664525u + 1013904223u;
            s += (float) (seed >> 8) * (1.0f / 16777216.0f);
        }
        return s;
    }

    /** Deriva lenta (< 1 Hz, 12 cents eficaces) y temblor (unos 5 Hz, 4 cents), distintos en cada voz. */
    void updateNatural() noexcept
    {
        int used = 0;
        for (const auto& v : voices)
            used += v.setup.mode != VoiceMode::Off;
        const float goal = used > 1 ? natural : 0.0f;
        naturalNow = std::abs (goal - naturalNow) < 0.001f ? goal : naturalNow + 0.03f * (goal - naturalNow);
        // El vibrato propio entra cuando la nota lleva un cuarto de segundo quieta, como al cantar.
        const float frame = (float) (shifter.pitch().hopSize() / sr);
        const bool still = leadState == LeadState::Note && lead == heldNote;
        heldNote = lead;
        held = still ? held + frame : 0.0f;
        const float entry = std::clamp ((held - 0.25f) / 0.3f, 0.0f, 1.0f);
        swell += std::clamp (entry - swell, -frame / 0.05f, frame / 0.05f);
        for (int v = 0; v < numVoices; ++v)
        {
            const auto i = (size_t) v;
            slow[i] = slowKeep * slow[i] + std::sqrt (1.0f - slowKeep * slowKeep) * noise();
            fast[i] = fastKeep * fast[i] + std::sqrt (1.0f - fastKeep * fastKeep) * noise();
            detune[i] = naturalNow * std::clamp (0.12f * slow[i] + 0.04f * fast[i], -0.25f, 0.25f);
            auto& c = character[i];
            c.phase += vibratoHz[v] * frame;
            c.phase -= std::floor (c.phase);
            if (c.vibrato > 0.0f) detune[i] += vibratoDepth * c.vibrato * swell * std::sin (6.2831853f * c.phase);
            shifter.setTimbre (v, (1.0f + naturalNow * (timbres[v] - 1.0f)) * c.scale);
        }
    }

    int shiftFor (int note, int degrees) const noexcept
    {
        return (chord.valid() ? harmony::chromatic (note, degrees, chord, scale) : harmony::diatonic (note, degrees, scale)) - note;
    }

    /** Transposición diatónica para una altura entre dos notas de la escala: el intervalo de cada una cerca de ella y una transición suave en medio. */
    float runShift (int degrees) const noexcept
    {
        if (! scale.valid())
            return 0.0f;
        int lo = (int) std::floor (leadPitch), hi = lo + 1;
        while (! scale.contains (lo)) --lo;
        while (! scale.contains (hi)) ++hi;
        const float a = (float) shiftFor (lo, degrees), b = (float) shiftFor (hi, degrees);
        const float u = std::clamp (((leadPitch - (float) lo) / (float) (hi - lo) - run.hold) / (1.0f - 2.0f * run.hold), 0.0f, 1.0f);
        return a + (b - a) * u * u * (3.0f - 2.0f * u);
    }

    /** Pone al día el reparto; solo calcula si cambian la nota, el acorde, la escala o las voces que participan. */
    void arrange() noexcept
    {
        int n = 0;
        for (const auto& v : voices)
            n += v.setup.mode == VoiceMode::Diatonic;
        if (arrangeStyle < 0 || n == 0 || lead < 0)
            return;
        bool again = std::exchange (rethink, false);
        if (again) harmonizer.startAgain();
        if (n != arranged)
        {
            harmonizer.prepare ((harmony::StyleId) arrangeStyle, n, { 36, highestNote }, scale, arrangeHeight, highestNote);
            arrangedScale = scale;
            arranged = n;
        }
        else if (! (arrangedScale == scale))
        {
            harmonizer.setScale (arrangedScale = scale);
            again = true;
        }
        // Al empezar una frase la nota aún se está buscando: si las voces de antes valen, esperan a la decidida.
        if (! decided && ! again && harmonizer.holds (lead))
            return;
        if (! chord.valid())
            implied = harmony::impliedChord (lead, scale, implied);
        harmonizer.update (chord.valid() ? chord : implied, lead, again);
    }

    void updateTargets (float elapsedMs) noexcept
    {
        retarget = false;
        arrange();
        int rank = 0; // puesto entre las voces del reparto: H1 es la más aguda
        for (int i = 0; i < numVoices; ++i)
        {
            auto& v = voices[(size_t) i];
            const bool was = v.on;
            switch (v.setup.mode)
            {
                case VoiceMode::Off:
                    v.on = false;
                    break;
                case VoiceMode::Fixed:
                    v.on = true;
                    v.target = (float) v.setup.semitones;
                    break;
                case VoiceMode::Diatonic:
                    v.on = lead >= 0;
                    if (const int note = v.on && arrangeStyle >= 0 ? harmonizer.voicing().n[(size_t) rank++] : -1; note >= 0)
                        v.target = (float) note - ((float) lead + follow * (leadPitch - (float) lead));
                    else if (v.on)
                    {
                        v.target = (float) shiftFor (lead, v.setup.degrees);
                        if (follow > 0.0f)
                            v.target += follow * (runShift (v.setup.degrees) - v.target);
                    }
                    break;
                case VoiceMode::Midi:
                    v.on = lead >= 0 && v.midi >= 0;
                    if (v.on)
                        v.target = (float) v.midi - ((float) lead + follow * (leadPitch - (float) lead));
                    break;
            }
            if (v.on && lead >= 0)
                while (lead + v.target > (float) highestNote)
                    v.target -= 12.0f;

            // Glide: recorre la distancia en `glideMs`. Si la voz entra desde el silencio, empieza ya en su nota.
            if ((v.on && ! was && v.env <= 0.0f) || glideMs <= 0.0f)
                v.current = v.target;
            else if (v.on)
            {
                const float d = v.target - v.current;
                v.current = std::abs (d) < 0.02f ? v.target : v.current + d * std::min (1.0f, 3.0f * elapsedMs / (follow > 0.0f ? std::min (glideMs, run.glideMs) : glideMs));
            }
            const auto& own = noises[(size_t) i];
            shifter.setVoice (i, v.on || v.env > 0.0f, v.current + detune[(size_t) i], unvoicedGain * (own.consonants + airy * (own.breaths - own.consonants)));
        }
    }

    PsolaShifter shifter;
    NoteTracker notes;
    harmony::Scale scale = harmony::Scale::major (0);
    harmony::Chord chord, implied;
    harmony::LiveHarmonizer harmonizer;
    harmony::Scale arrangedScale;
    harmony::Height arrangeHeight = harmony::Height::Style;
    int arrangeStyle = -1, arranged = 0; // `arranged`: voces con que se preparó; 0 = hay que prepararlo
    bool decided = false, rethink = false; // `rethink`: ha cambiado la alternativa del acorde que suena
    std::array<int8_t, harmony::chordKinds> alternatives = [] { std::array<int8_t, harmony::chordKinds> a; a.fill ((int8_t) -1); return a; }();
    std::array<VoiceState, numVoices> voices {};
    std::array<float, numVoices> detune {}, slow {}, fast {};
    static constexpr float timbres[numVoices] = { 1.05f, 0.95f, 0.94f, 1.04f };
    float natural = 0.0f, naturalNow = 0.0f, slowKeep = 0.0f, fastKeep = 0.0f;
    unsigned seed = 1;
    double sr = 48000.0;
    float envStep = 0.002f, gate = 0.003f, glideMs = 30.0f, unvoicedGain = 0.25f;
    int lead = -1;
    LeadState leadState = LeadState::Silence;
    RunParams run;
    float reference = 69.0f, leadPitch = 60.0f, follow = 0.0f;
    static constexpr float highestFloor = 0.00794f; // -42 dBFS
    std::array<float, 4> floorBlocks {};
    int floorFrames = 0, framesPerBlock = 400;
    float gateGain = 0.0f, gateGoal = 0.0f, gateOpen = 0.01f, gateClose = 0.001f;
    bool retarget = false, followRuns = false, clarity = false;
};
}
