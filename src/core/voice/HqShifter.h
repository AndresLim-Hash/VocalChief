// PoC-4: shifter STUDIO de alta calidad (RF-VOC-07) sobre Signalsmith Stretch 1.4 (MIT). Una instancia mono por voz,
// solo transposición (sin estirar el tiempo), con corrección de formantes de la propia librería guiada por la F0 de
// la lead, e igualación lenta de nivel frente a la entrada (la corrección de formantes pierde 3-6 dB al subir).
// Latencia fija = inputLatency + outputLatency (D-037: L_studio). Sin reservas tras prepare().
#pragma once

#include <signalsmith-stretch.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace vc
{
class HqShifter
{
public:
    enum class Formants { Off, Compensate, CompensateWithF0 };
    enum class Quality
    {
        Default, // bloque 120 ms, salto 30 ms
        Cheaper, // bloque 100 ms, salto 40 ms, cálculo repartido (más latencia, menos CPU de pico)
        Short,   // bloque 80 ms, salto 20 ms: menos latencia, peor resolución en graves
        Mid,     // bloque 45 ms: solo para comparar (KI-018)
        Tiny     // bloque 30 ms: solo para comparar (KI-018)
    };

    void prepare (double sampleRate, Quality q = Quality::Default, Formants f = Formants::CompensateWithF0, bool matchLevel = true)
    {
        sr = sampleRate;
        formants = f;
        levelMatch = matchLevel;
        for (auto& s : st)
        {
            if (q == Quality::Default)
                s.presetDefault (1, (float) sampleRate);
            else if (q == Quality::Cheaper)
                s.presetCheaper (1, (float) sampleRate);
            else
            {
                const double block = q == Quality::Short ? 0.08 : q == Quality::Mid ? 0.045 : 0.03;
                s.configure (1, (int) (sampleRate * block), (int) (sampleRate * block * 0.25));
            }
            s.setFormantFactor (1.0f, f != Formants::Off);
        }
        latency = st[0].inputLatency() + st[0].outputLatency();
        delay.assign ((size_t) latency + 1, 0.0f);
        aligned.assign ((size_t) kChunk, 0.0f);
        // Seguidores de potencia de ~250 ms; la ganancia se suaviza 50 ms más para no modular la voz.
        powCoef = (float) std::exp (-1.0 / (0.25 * sampleRate));
        gainCoef = (float) std::exp (-1.0 / (0.05 * sampleRate));
        reset();
    }

    void reset()
    {
        for (auto& s : st)
            s.reset();
        std::fill (delay.begin(), delay.end(), 0.0f);
        delayPos = 0;
        pIn = 0.0f;
        pOut.fill (0.0f);
        gain.fill (1.0f);
    }

    void setVoice (int v, bool on, float semitones)
    {
        active[(size_t) v] = on;
        st[(size_t) v].setTransposeSemitones (semitones);
    }

    /** F0 estimada de la lead (Hz; <= 0 = sin voz, se mantiene la anterior). */
    void setF0Hint (float hz) noexcept
    {
        if (formants != Formants::CompensateWithF0 || hz <= 0.0f)
            return;
        for (auto& s : st)
            s.setFormantBase (hz / (float) sr);
    }

    /** Escala de formantes de una voz (1 = la original). Llamar tras prepare(). */
    void setTimbre (int v, float scale) { st[(size_t) v].setFormantFactor (scale, formants != Formants::Off); }

    int latencySamples() const noexcept { return latency; }
    /** Cuánto va por delante la entrada del instante al que se aplica la transposición de setVoice(). */
    int controlLead() const { return st[0].inputLatency(); }

    int outputLead() const { return st[0].outputLatency(); }

    /** Solo la voz 0, con distinta duración a la entrada y a la salida, sin igualar el nivel. No mezclar con process(). */
    void stretch (const float* in, int nIn, float* out, int nOut) { st[0].process (&in, nIn, &out, nOut); }

    /** out[v] puede ser nullptr para no escribir esa voz. */
    void process (const float* in, float* const* out, int n)
    {
        for (int done = 0; done < n; done += kChunk)
        {
            const int m = std::min (kChunk, n - done);
            float* o[4] = { out[0] ? out[0] + done : nullptr, out[1] ? out[1] + done : nullptr, out[2] ? out[2] + done : nullptr,
                            out[3] ? out[3] + done : nullptr };
            processChunk (in + done, o, m);
        }
    }

private:
    static constexpr int kChunk = 1024;

    void processChunk (const float* in, float* const* out, int n)
    {
        // Entrada retrasada la latencia, alineada con la salida: referencia de nivel.
        const int len = (int) delay.size();
        for (int i = 0; i < n; ++i)
        {
            delay[(size_t) delayPos] = in[i];
            delayPos = (delayPos + 1) % len;
            aligned[(size_t) i] = delay[(size_t) delayPos]; // la más antigua: hace `latency` muestras
        }
        const float pInStart = pIn;
        float pInEnd = pIn;
        const float* ins[1] = { in };
        for (int v = 0; v < 4; ++v)
        {
            if (out[v] == nullptr)
                continue;
            if (! active[(size_t) v])
            {
                std::fill (out[v], out[v] + n, 0.0f);
                continue;
            }
            float* outs[1] = { out[v] };
            st[(size_t) v].process (ins, n, outs, n);
            if (! levelMatch)
                continue;
            float pi = pInStart, po = pOut[(size_t) v], g = gain[(size_t) v];
            for (int i = 0; i < n; ++i)
            {
                pi = powCoef * pi + (1.0f - powCoef) * aligned[(size_t) i] * aligned[(size_t) i];
                po = powCoef * po + (1.0f - powCoef) * out[v][i] * out[v][i];
                // Solo se corrige con señal presente; en silencio se mantiene la ganancia.
                if (pi > 1.0e-7f && po > 1.0e-9f)
                {
                    const float target = std::clamp (std::sqrt (pi / po), 0.5f, 2.0f);
                    g = gainCoef * g + (1.0f - gainCoef) * target;
                }
                out[v][i] *= g;
            }
            pOut[(size_t) v] = po;
            gain[(size_t) v] = g;
            pInEnd = pi;
        }
        pIn = pInEnd;
    }

    using Stretch = signalsmith::stretch::SignalsmithStretch<float>;
    // Por encima de 2x usa fases al azar: semilla fija, para que un proyecto suene siempre igual (RF-PRE-02).
    std::array<Stretch, 4> st { Stretch (1L), Stretch (2L), Stretch (3L), Stretch (4L) };
    std::array<bool, 4> active {};
    std::vector<float> delay, aligned;
    std::array<float, 4> pOut {}, gain {};
    float pIn = 0.0f, powCoef = 0.999f, gainCoef = 0.999f;
    int delayPos = 0, latency = 0;
    Formants formants = Formants::CompensateWithF0;
    bool levelMatch = true;
    double sr = 48000.0;
};
}
