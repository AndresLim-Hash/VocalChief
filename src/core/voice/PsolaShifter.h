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

#include <array>
#include <cmath>
#include <vector>

namespace vc
{
class PsolaShifter
{
public:
    static constexpr int maxVoices = 4;

    enum class MarkChoice
    {
        Causal, // marca de análisis <= marca de síntesis: latencia mínima
        Nearest // marca más cercana (hasta medio periodo máximo por delante): menos desfase temporal
    };

    void prepare (double sampleRate, Register reg, MarkChoice choice = MarkChoice::Nearest, PitchMethod method = PitchMethod::Voted)
    {
        sr = sampleRate;
        tracker.prepare (sr, reg, method);
        tauMax = tracker.maxPeriod();
        look = choice == MarkChoice::Causal ? 0 : tauMax / 2;
        delay = look + 4; // +4: margen de la interpolación cúbica
        unvoicedSpacing = (float) std::round (sr * 0.005);
        int size = 1;
        while (size < 6 * tauMax + 8192)
            size <<= 1;
        ring.assign ((size_t) size, 0.0f);
        mask = size - 1;
        marks.assign ((size_t) markCapacity, {});
        reset();
    }

    void reset() noexcept
    {
        std::fill (ring.begin(), ring.end(), 0.0f);
        tracker.reset();
        now = -1;
        markHead = 0;
        nextMark = 0.0;
        for (auto& v : voices)
        {
            v.ts = (double) -delay;
            v.cursor = 0;
            v.numGrains = 0;
        }
    }

    int latencySamples() const noexcept { return delay; }
    const PitchTracker& pitch() const noexcept { return tracker; }

    void setVoice (int v, bool active, float semitones, float unvoicedGain = 0.25f) noexcept
    {
        auto& vo = voices[(size_t) v];
        vo.active = active;
        vo.ratio = std::pow (2.0f, semitones / 12.0f);
        vo.unvoicedGain = unvoicedGain;
        // Ganancia de los granos sonoros. Granos de 2L cada H = L/r: suma coherente de Hann = r (unísono exacto);
        // con contenido desalineado (cualquier otro intervalo) la suma es casi incoherente, potencia = 0,75·r.
        // Se pasa de una a otra en el primer semitono. Medido en la PoC-3: deja el nivel a ±1 dB.
        const float coherent = 1.0f / vo.ratio;
        const float incoherent = 1.0f / std::sqrt (0.75f * vo.ratio);
        const float blend = std::min (1.0f, std::abs (semitones));
        vo.voicedGain = std::pow (coherent, 1.0f - blend) * std::pow (incoherent, blend);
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
                generateMarks();
                const double o = (double) (now - delay);
                for (int v = 0; v < maxVoices; ++v)
                {
                    const float y = render (voices[(size_t) v], o);
                    if (out[v] != nullptr)
                        out[v][i + k] = y;
                }
            }
            tracker.push (in + i, chunk);
            i += chunk;
        }
    }

private:
    struct Mark
    {
        double pos = 0.0;
        float period = 240.0f;
        bool voiced = false;
    };

    struct Grain
    {
        double ts = 0.0, a = 0.0;
        float L = 1.0f, gain = 0.0f;
    };

    static constexpr int maxGrains = 16;

    struct Voice
    {
        bool active = false;
        float ratio = 1.0f, unvoicedGain = 0.25f, voicedGain = 1.0f;
        double ts = 0.0;
        long long cursor = 0;
        std::array<Grain, maxGrains> grains {};
        int numGrains = 0;
    };

    static constexpr int markCapacity = 2048;
    const Mark& markAt (long long i) const noexcept { return marks[(size_t) (i & (markCapacity - 1))]; }

    void generateMarks() noexcept
    {
        const double horizon = (double) (now + tauMax);
        while (nextMark <= horizon)
        {
            const auto& f = tracker.frame();
            const float p = f.voiced ? f.period : unvoicedSpacing;
            marks[(size_t) (markHead & (markCapacity - 1))] = { nextMark, p, f.voiced };
            ++markHead;
            nextMark += p;
        }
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

        for (;;)
        {
            const double limit = v.ts + look;
            if (v.cursor < markHead - markCapacity + 8)
                v.cursor = markHead - markCapacity + 8;
            if (v.cursor < 0)
                v.cursor = 0;
            while (v.cursor + 1 < markHead && markAt (v.cursor + 1).pos <= limit)
                ++v.cursor;
            const Mark* m = &markAt (v.cursor);
            if (m->pos > v.ts && v.cursor > 0)
            {
                const Mark& prev = markAt (v.cursor - 1);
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
                if (v.numGrains < maxGrains)
                    v.grains[(size_t) v.numGrains++] = { v.ts, m->pos, L, g };
                v.ts += L / r;
            }
            else
                v.ts += L; // aún no hay marca válida (arranque)
        }

        float y = 0.0f;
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
                y += gr.gain * w * read (gr.a + off);
            }
            ++g;
        }
        return y;
    }

    double sr = 48000.0;
    PitchTracker tracker;
    int tauMax = 0, look = 0, delay = 4, mask = 0;
    float unvoicedSpacing = 240.0f;
    std::vector<float> ring;
    std::vector<Mark> marks;
    long long now = -1, markHead = 0;
    double nextMark = 0.0;
    std::array<Voice, maxVoices> voices {};
};
}
