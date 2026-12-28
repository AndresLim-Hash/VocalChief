// PoC-3: TD-PSOLA para LIVE (RF-VOC, RNF-01/04). Un análisis compartido (detector + marcas) y cuatro síntesis.
//
// Marcas de análisis predictivas: se colocan una por periodo, con el último periodo estimado y hasta un periodo
// por delante de la entrada, así que no hay que esperar a ver la forma de onda. Lo que importa en PSOLA es que el
// espaciado coincida con el periodo real, no la fase. Cada voz coloca granos Hann de 2 periodos de análisis cada
// T/ratio y los suma de forma incremental: un grano solo lee la entrada que ya ha llegado. Así la latencia
// algorítmica es de unas pocas muestras (Causal) o de medio periodo máximo (Nearest, marca más cercana).
// Tramos sin voz: granos fijos de 5 ms sin desplazamiento, atenuados (RF-AN-05).
#pragma once

#include "../analysis/PitchTracker.h"
#include "Biquad.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace vc
{
class PsolaShifter
{
public:
    static constexpr int maxVoices = 4;
    static constexpr int markCapacity = 2048;

    enum class MarkChoice
    {
        Causal, // marca de análisis <= marca de síntesis: latencia mínima
        Nearest // marca más cercana (hasta medio periodo máximo por delante): menos desfase temporal
    };

    void prepare (double sampleRate, Register reg, MarkChoice choice = MarkChoice::Nearest, PitchMethod method = PitchMethod::Voted,
                  int lookahead = 0)
    {
        ahead = std::max (0, lookahead);
        sr = sampleRate;
        tracker.prepare (sr, reg, method);
        tauMax = tracker.maxPeriod();
        look = choice == MarkChoice::Causal ? 0 : tauMax / 2;
        delay = look + 4 + ahead; // +4: margen de la interpolación cúbica
        unvoicedSpacing = (float) std::round (sr * 0.005);
        int size = 1;
        while (size < 6 * tauMax + 8192 + ahead)
            size <<= 1;
        ring.assign ((size_t) size, 0.0f);
        mask = size - 1;
        for (auto& s : streams)
            s.marks.assign ((size_t) markCapacity, {});
        for (auto& v : voices)
        {
            v.low1 = v.low2 = Biquad::highPass (sr, consonantLowCut);
            v.air = Biquad::highShelf (sr, std::min (airHz, 0.4 * sr), airDb);
        }
        reset();
    }

    void reset() noexcept
    {
        std::fill (ring.begin(), ring.end(), 0.0f);
        tracker.reset();
        now = -1;
        phaseValid = false;
        for (auto& s : streams)
        {
            s.head = 0;
            s.next = s.last = 0.0;
            s.lastVoiced = false;
        }
        for (auto& v : voices)
        {
            v.ts = (double) -delay;
            v.cursor = 0;
            v.numGrains = 0;
            v.low1.reset();
            v.low2.reset();
            v.air.reset();
        }
    }

    /** Incluye el adelanto (`lookahead` de prepare): el análisis va esas muestras por delante de la síntesis. 0 en LIVE. */
    int latencySamples() const noexcept { return delay; }

    /** Solo para las voces que suben (Etapa 5, medido con voz real). `align`: corrección de fase de las marcas hacia el
        centro de energía de cada periodo (0 = sin alinear, como en la PoC-3). `narrow`: exponente con el que se estrechan
        los granos (0 = siempre 2 periodos). Las voces que bajan usan marcas sin alinear: ahí afinan mejor. */
    void setGrainOptions (float align, float narrow) noexcept
    {
        alignRate = align;
        narrowing = narrow;
    }
    /** Claridad (KI-018): quita el golpe grave de las consonantes de las armonías y repone el agudo que pierden los granos
        en las notas. Se aplica a cada tipo de grano por separado, así que no hay que adivinar dónde empieza cada uno. */
    void setClarity (bool on) noexcept { clarity = on; }
    /** Timbre de una voz: escala sus formantes (1 = los de la lead; > 1, más pequeña y clara). Lee como mucho
        |1 - escala| semigranos por delante. Lo que no quepa en el `lookahead` de prepare() se gana tomando un periodo algo
        más antiguo, solo en esa voz: la latencia no cambia. */
    void setTimbre (int v, float formantScale) noexcept { voices[(size_t) v].timbre = formantScale; }
    const PitchTracker& pitch() const noexcept { return tracker; }
    int samplesUntilFrame() const noexcept { return tracker.samplesUntilFrame(); }
    void setGate (float rmsLinear) noexcept { tracker.setGate (rmsLinear); }

    void setVoice (int v, bool active, float semitones, float unvoicedGain = 0.25f) noexcept
    {
        auto& vo = voices[(size_t) v];
        vo.active = active;
        vo.ratio = std::pow (2.0f, semitones / 12.0f);
        const int stream = semitones > 0.0f && alignRate > 0.0f ? 1 : 0;
        if (stream != vo.stream)
        {
            vo.stream = stream;
            vo.cursor = std::max (0LL, streams[(size_t) stream].head - 64);
        }
        vo.unvoicedGain = unvoicedGain;
        // Ganancia de los granos sonoros. Granos de 2L cada H = L/r: suma coherente de Hann = r (unísono exacto);
        // con contenido desalineado (cualquier otro intervalo) la suma es casi incoherente, potencia = 0,75·r.
        // Se pasa de una a otra en el primer semitono. Medido en la PoC-3: deja el nivel a ±1 dB.
        const float coherent = 1.0f / vo.ratio;
        const float incoherent = 1.0f / std::sqrt (0.75f * vo.ratio);
        const float blend = std::min (1.0f, std::abs (semitones));
        vo.voicedGain = std::pow (coherent, 1.0f - blend) * std::pow (incoherent, blend);
        // Los granos estrechos pierden nivel al subir: +0,5 dB a +7 y +1,5 dB a +12 (medido).
        if (stream == 1)
            vo.voicedGain *= std::pow (10.0f, 0.075f * std::min (1.0f, semitones * semitones / 144.0f));
    }

    /** out[v] puede ser nullptr para no escribir esa voz. */
    void process (const float* in, float* const* out, int numSamples) noexcept
    {
        int i = 0;
        while (i < numSamples)
        {
            const int chunk = std::min (numSamples - i, tracker.samplesUntilFrame());
            for (int k = 0; k < chunk; ++k)
            {
                ++now;
                ring[(size_t) (now & mask)] = in[i + k];
                generateMarks (streams[0], false);
                if (alignRate > 0.0f)
                    generateMarks (streams[1], true);
                const double o = (double) (now - delay);
                for (int v = 0; v < maxVoices; ++v)
                {
                    const float y = render (voices[(size_t) v], o);
                    if (out[v] != nullptr)
                        out[v][i + k] = y;
                }
            }
            if (tracker.push (in + i, chunk) && alignRate > 0.0f)
                updatePhase();
            i += chunk;
        }
    }

private:
    struct Mark
    {
        double pos = 0.0;
        float period = 240.0f; // semianchura del grano
        float step = 240.0f;   // avance: distancia real entre marcas (con las marcas alineadas sigue a la voz sin retraso)
        bool voiced = false;
    };

    struct Stream
    {
        std::vector<Mark> marks;
        long long head = 0;
        double next = 0.0, last = 0.0;
        bool lastVoiced = false;
        const Mark& at (long long i) const noexcept { return marks[(size_t) (i & (markCapacity - 1))]; }
    };

    struct Grain
    {
        double ts = 0.0, a = 0.0;
        float L = 1.0f, gain = 0.0f;
        bool voiced = false;
    };

    static constexpr int maxGrains = 16;

    struct Voice
    {
        bool active = false;
        float timbre = 1.0f;
        float ratio = 1.0f, unvoicedGain = 0.25f, voicedGain = 1.0f;
        double ts = 0.0;
        long long cursor = 0;
        int stream = 0;
        std::array<Grain, maxGrains> grains {};
        int numGrains = 0;
        Biquad low1, low2, air;
    };

    void generateMarks (Stream& st, bool aligned) noexcept
    {
        const double horizon = (double) (now - ahead + tauMax);
        while (st.next <= horizon)
        {
            const auto& f = tracker.frame();
            float p = f.voiced ? f.period : unvoicedSpacing;
            if (aligned && f.voiced && phaseValid)
            {
                // Distancia de la marca al centro de energía más cercano. Al empezar la voz se corrige de golpe; después,
                // poco a poco, para que el timbre no se mueva.
                float d = (float) std::fmod (phaseAnchor - st.next, (double) p);
                if (d > 0.5f * p)
                    d -= p;
                else if (d < -0.5f * p)
                    d += p;
                st.next += st.lastVoiced ? std::clamp (alignRate * d, -0.1f * p, 0.1f * p) : d;
            }
            const float step = f.voiced && st.lastVoiced && aligned ? (float) (st.next - st.last) : p;
            st.last = st.next;
            st.lastVoiced = f.voiced;
            st.marks[(size_t) (st.head & (markCapacity - 1))] = { st.next, p, step, f.voiced };
            ++st.head;
            st.next += p;
        }
    }

    /** Centro de energía del periodo: fase del primer armónico de x² en los 3 últimos periodos. Es suave y no depende de
        encontrar un pico concreto. Si la energía es casi plana (voz muy aguda), no hay fase fiable y no se corrige. */
    void updatePhase() noexcept
    {
        const auto& f = tracker.frame();
        phaseValid = false;
        if (! f.voiced || f.period < 8.0f)
            return;
        const int n = (int) (3.0f * f.period);
        const double w = 6.283185307179586 / f.period, h = 6.283185307179586 / n;
        // Osciladores por recurrencia: n puede pasar de 2000 muestras.
        double c = 1.0, s = 0.0, hc = 1.0, hs = 0.0;
        const double cw = std::cos (w), sw = std::sin (w), ch = std::cos (h), sh = std::sin (h);
        double re = 0.0, im = 0.0, sum = 0.0;
        for (int i = 0; i < n; ++i)
        {
            const double x = ring[(size_t) ((now - ahead - i) & mask)];
            const double e = x * x * (0.5 - 0.5 * hc);
            sum += e;
            re += e * c;
            im += e * s; // exp(+i·w·i): i crece hacia el pasado
            const double c2 = c * cw - s * sw, h2 = hc * ch - hs * sh;
            s = s * cw + c * sw;
            c = c2;
            hs = hs * ch + hc * sh;
            hc = h2;
        }
        if (sum <= 0.0 || re * re + im * im < 0.01 * sum * sum)
            return;
        phaseAnchor = (double) (now - ahead) - std::atan2 (im, re) / w;
        phaseValid = true;
    }

    float read (double idx) const noexcept
    {
        const double fl = std::floor (idx);
        const long long i0 = (long long) fl;
        const float t = (float) (idx - fl);
        const float xm1 = ring[(size_t) ((i0 - 1) & mask)], x0 = ring[(size_t) (i0 & mask)];
        const float x1 = ring[(size_t) ((i0 + 1) & mask)], x2 = ring[(size_t) ((i0 + 2) & mask)];
        const float c1 = 0.5f * (x1 - xm1);
        const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * t + c2) * t + c1) * t + x0;
    }

    float render (Voice& v, double o) noexcept
    {
        if (! v.active)
        {
            v.ts = o;
            v.numGrains = 0;
            return 0.0f;
        }

        const Stream& st = streams[(size_t) v.stream];
        double back = 0.0;
        if (v.timbre > 1.0f)
        {
            const auto& f = tracker.frame();
            back = std::max (0.0, 1.1 * (v.timbre - 1.0) * std::max (f.voiced ? f.period : 0.0f, unvoicedSpacing) - ahead);
        }
        const double newest = (double) (now - 2);
        for (;;)
        {
            const double limit = v.ts + look - back;
            if (v.cursor < st.head - markCapacity + 8)
                v.cursor = st.head - markCapacity + 8;
            if (v.cursor < 0)
                v.cursor = 0;
            while (v.cursor + 1 < st.head && st.at (v.cursor + 1).pos <= limit)
                ++v.cursor;
            const Mark* m = &st.at (v.cursor);
            if (m->pos > v.ts && v.cursor > 0)
            {
                const Mark& prev = st.at (v.cursor - 1);
                if (v.ts - prev.pos < m->pos - v.ts)
                    m = &prev;
            }
            const float L = m->period;
            if (v.ts - L > o)
                break;
            if (m->pos <= limit)
            {
                const float r = m->voiced ? v.ratio : 1.0f;
                const float g = m->voiced ? v.voicedGain : v.unvoicedGain;
                const float width = m->voiced && v.ratio > 1.0f && narrowing > 0.0f ? L * std::pow (v.ratio, -narrowing) : L;
                if (v.numGrains < maxGrains)
                    v.grains[(size_t) v.numGrains++] = { v.ts, m->pos, width, g, m->voiced };
                v.ts += m->step / r;
            }
            else
                v.ts += L; // aún no hay marca válida (arranque)
        }

        float y = 0.0f, consonant = 0.0f;
        for (int g = 0; g < v.numGrains;)
        {
            Grain& gr = v.grains[(size_t) g];
            const double off = o - gr.ts;
            if (off >= gr.L)
            {
                gr = v.grains[(size_t) --v.numGrains];
                continue;
            }
            if (off > -gr.L)
            {
                const float w = 0.5f + 0.5f * std::cos ((float) (3.14159265358979323846 * off / gr.L));
                (gr.voiced ? y : consonant) += gr.gain * w * read (back > 0.0 ? std::min (gr.a + off * v.timbre, newest) : gr.a + off * v.timbre);
            }
            ++g;
        }
        return clarity ? v.air (y) + v.low2 (v.low1 (consonant)) : y + consonant;
    }

    double sr = 48000.0;
    PitchTracker tracker;
    int tauMax = 0, look = 0, delay = 4, ahead = 0, mask = 0;
    float unvoicedSpacing = 240.0f;
    std::vector<float> ring;
    std::array<Stream, 2> streams; // 0: por predicción; 1: alineadas con los pulsos
    long long now = -1;
    double phaseAnchor = 0.0;
    bool phaseValid = false, clarity = false;
    static constexpr double consonantLowCut = 250.0, airHz = 5000.0, airDb = 2.5;
    float alignRate = 0.1f, narrowing = 0.6f;
    std::array<Voice, maxVoices> voices {};
};
}
