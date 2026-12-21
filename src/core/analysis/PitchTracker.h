// PoC-1: detector de F0 para LIVE (RF-AN-01/02/03/07).
// NSDF de McLeod (MPM) con autocorrelación por FFT sobre una ventana de 2 periodos de la nota más grave del registro.
// Del mismo cálculo sale la diferencia acumulada normalizada de YIN. En modo Voted se vota entre MPM, YIN y la
// continuidad con el periodo anterior, y un salto grande solo se acepta si persiste unas tramas (guarda de octava).
// Sin reservas de memoria fuera de prepare().
#pragma once

#include "../rt/Fft.h"
#include "Register.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace vc
{
enum class PitchMethod
{
    Mpm,
    Yin,
    Voted
};

struct PitchFrame
{
    long long centre = 0; // muestra de entrada en el centro de la ventana analizada
    float f0 = 0.0f;      // Hz (0 si no hay candidato)
    float period = 0.0f;  // muestras
    float clarity = 0.0f; // NSDF en el periodo elegido (0..1)
    float rms = 0.0f;
    bool voiced = false;
};

class PitchTracker
{
public:
    void prepare (double sampleRate, Register reg, PitchMethod m = PitchMethod::Voted, float maxF0 = 1100.0f)
    {
        prepare (sampleRate, registerMinF0 (reg), m, maxF0);
    }

    void prepare (double sampleRate, float minF0, PitchMethod m, float maxF0)
    {
        sr = sampleRate;
        method = m;
        tauMax = (int) std::ceil (sr / minF0);
        tauMin = std::max (2, (int) std::floor (sr / maxF0));
        window = 2 * tauMax;
        hop = std::max (32, (int) std::lround (sr * 0.0025)); // una decisión cada 2,5 ms
        int nfft = 1;
        while (nfft < window + tauMax + 2)
            nfft <<= 1;
        fft.prepare (nfft);
        buf.assign ((size_t) nfft, {});
        ring.assign ((size_t) window, 0.0f);
        x.assign ((size_t) window, 0.0f);
        prefix.assign ((size_t) window + 1, 0.0);
        nsdf.assign ((size_t) tauMax + 2, 0.0f);
        diff.assign ((size_t) tauMax + 2, 0.0f);
        cmnd.assign ((size_t) tauMax + 2, 1.0f);
        keys.assign (2048, {});
        reset();
    }

    void reset() noexcept
    {
        std::fill (ring.begin(), ring.end(), 0.0f);
        ringPos = 0;
        sinceFrame = 0;
        total = 0;
        current = {};
        prevPeriod = 0.0f;
        framesSinceVoiced = 1 << 20;
        jumpFrames = 0;
    }

    /** Umbral de MPM (fracción del máximo para aceptar el primer pico) y puerta de nivel (RMS lineal). */
    void setMpmThreshold (float k) noexcept { mpmThreshold = k; }
    void setGate (float rmsLinear) noexcept { gate = rmsLinear; }

    int samplesUntilFrame() const noexcept { return hop - sinceFrame; }
    int windowSize() const noexcept { return window; }
    int hopSize() const noexcept { return hop; }
    int maxPeriod() const noexcept { return tauMax; }
    const PitchFrame& frame() const noexcept { return current; }

    /** n <= samplesUntilFrame(). Devuelve true si al final del trozo se ha calculado una trama nueva. */
    bool push (const float* in, int n) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            ring[(size_t) ringPos] = in[i];
            if (++ringPos == window)
                ringPos = 0;
        }
        total += n;
        sinceFrame += n;
        if (sinceFrame < hop)
            return false;
        sinceFrame = 0;
        analyse();
        return true;
    }

private:
    struct Key
    {
        float tau = 0.0f, value = 0.0f;
    };

    static float parabolicOffset (float a, float b, float c) noexcept
    {
        const float den = a - 2.0f * b + c;
        return std::abs (den) > 1.0e-12f ? 0.5f * (a - c) / den : 0.0f;
    }

    float nsdfAt (float tau) const noexcept
    {
        const int i = std::clamp ((int) tau, 0, tauMax);
        const float t = tau - (float) i;
        return nsdf[(size_t) i] + t * (nsdf[(size_t) i + 1] - nsdf[(size_t) i]);
    }

    static bool same (float a, float b) noexcept
    {
        return a > 0.0f && b > 0.0f && std::abs (std::log2 (a / b)) < 0.04f; // ±48 cents
    }

    void addKey (int best) noexcept
    {
        if (best < tauMin || best > tauMax || numKeys >= (int) keys.size())
            return;
        const float a = nsdf[(size_t) best - 1], b = nsdf[(size_t) best], c = nsdf[(size_t) best + 1];
        const float d = parabolicOffset (a, b, c);
        keys[(size_t) numKeys++] = { (float) best + d, b - 0.25f * (a - c) * d };
    }

    float yinPeriod() const noexcept
    {
        constexpr float threshold = 0.15f;
        int tau = tauMin;
        for (; tau <= tauMax; ++tau)
            if (cmnd[(size_t) tau] < threshold)
                break;
        if (tau > tauMax)
        {
            tau = tauMin;
            for (int t = tauMin; t <= tauMax; ++t)
                if (cmnd[(size_t) t] < cmnd[(size_t) tau])
                    tau = t;
            if (cmnd[(size_t) tau] > 0.4f)
                return 0.0f;
        }
        else
            while (tau + 1 <= tauMax && cmnd[(size_t) tau + 1] < cmnd[(size_t) tau])
                ++tau;
        if (tau <= 1 || tau > tauMax)
            return (float) tau;
        return (float) tau + parabolicOffset (cmnd[(size_t) tau - 1], cmnd[(size_t) tau], cmnd[(size_t) tau + 1]);
    }

    void analyse() noexcept
    {
        for (int i = 0; i < window; ++i)
        {
            int j = ringPos + i;
            if (j >= window)
                j -= window;
            x[(size_t) i] = ring[(size_t) j];
        }
        prefix[0] = 0.0;
        for (int i = 0; i < window; ++i)
            prefix[(size_t) i + 1] = prefix[(size_t) i] + (double) x[(size_t) i] * x[(size_t) i];

        PitchFrame f;
        f.centre = total - window / 2;
        f.rms = (float) std::sqrt (prefix[(size_t) window] / window);

        if (f.rms < 1.0e-5f)
        {
            finish (f, 0.0f, 0.0f);
            return;
        }

        // Autocorrelación lineal: |FFT|² con relleno de ceros.
        const int nfft = fft.size();
        for (int i = 0; i < nfft; ++i)
            buf[(size_t) i] = { i < window ? x[(size_t) i] : 0.0f, 0.0f };
        fft.transform (buf.data(), false);
        for (auto& c : buf)
            c = { c.re * c.re + c.im * c.im, 0.0f };
        fft.transform (buf.data(), true);
        const float inv = 1.0f / (float) nfft;

        double running = 0.0;
        cmnd[0] = 1.0f;
        for (int tau = 0; tau <= tauMax + 1; ++tau)
        {
            const double r = (double) buf[(size_t) tau].re * inv;
            const double m = prefix[(size_t) (window - tau)] + (prefix[(size_t) window] - prefix[(size_t) tau]);
            nsdf[(size_t) tau] = m > 0.0 ? (float) (2.0 * r / m) : 0.0f;
            const double d = std::max (0.0, m - 2.0 * r);
            diff[(size_t) tau] = (float) d;
            if (tau > 0)
            {
                running += d;
                cmnd[(size_t) tau] = running > 0.0 ? (float) (d * tau / running) : 1.0f;
            }
        }

        // Máximos clave de MPM: el mayor de cada lóbulo positivo tras el primer cruce por cero.
        numKeys = 0;
        int tau = 1;
        while (tau <= tauMax && nsdf[(size_t) tau] > 0.0f)
            ++tau;
        bool inLobe = false;
        int best = 0;
        for (; tau <= tauMax; ++tau)
        {
            if (nsdf[(size_t) tau] > 0.0f)
            {
                if (! inLobe)
                {
                    inLobe = true;
                    best = tau;
                }
                else if (nsdf[(size_t) tau] > nsdf[(size_t) best])
                    best = tau;
            }
            else if (inLobe)
            {
                inLobe = false;
                addKey (best);
            }
        }
        if (inLobe && best < tauMax)
            addKey (best);

        if (numKeys == 0)
        {
            finish (f, 0.0f, 0.0f);
            return;
        }

        float nmax = 0.0f;
        for (int i = 0; i < numKeys; ++i)
            nmax = std::max (nmax, keys[(size_t) i].value);
        int iMpm = 0;
        while (keys[(size_t) iMpm].value < mpmThreshold * nmax)
            ++iMpm;
        const float tauMpm = keys[(size_t) iMpm].tau;

        float chosen = tauMpm;
        if (method == PitchMethod::Yin)
        {
            const float ty = yinPeriod();
            chosen = ty > 0.0f ? ty : tauMpm;
        }
        else if (method == PitchMethod::Voted)
        {
            const float tauYin = yinPeriod();
            float tauCont = 0.0f;
            if (prevPeriod > 0.0f && framesSinceVoiced <= continuityFrames)
            {
                float bestDist = 0.1f; // ±1,2 semitonos
                for (int i = 0; i < numKeys; ++i)
                {
                    const float dist = std::abs (std::log2 (keys[(size_t) i].tau / prevPeriod));
                    if (dist < bestDist && keys[(size_t) i].value >= 0.6f * nmax)
                    {
                        bestDist = dist;
                        tauCont = keys[(size_t) i].tau;
                    }
                }
            }
            if (same (tauMpm, tauYin))
                chosen = tauMpm;
            else if (same (tauYin, tauCont))
                chosen = tauYin;
            else
                chosen = tauMpm;

            // Guarda de octava: un salto de más de ~6,5 semitonos con alternativa continua solo se acepta si dura.
            if (tauCont > 0.0f && ! same (chosen, tauCont) && std::abs (std::log2 (chosen / prevPeriod)) > 0.55f)
            {
                if (++jumpFrames < confirmFrames)
                    chosen = tauCont;
                else
                    jumpFrames = 0;
            }
            else
                jumpFrames = 0;
        }
        finish (f, chosen, nsdfAt (chosen));
    }

    void finish (PitchFrame& f, float period, float clarity) noexcept
    {
        f.period = period;
        f.f0 = period > 0.0f ? (float) (sr / period) : 0.0f;
        f.clarity = clarity;
        const bool wasVoiced = current.voiced;
        f.voiced = period > 0.0f
                && (wasVoiced ? (clarity >= 0.5f && f.rms >= gate * 0.7f) : (clarity >= 0.75f && f.rms >= gate));
        if (f.voiced)
        {
            prevPeriod = period;
            framesSinceVoiced = 0;
        }
        else
            ++framesSinceVoiced;
        current = f;
    }

    static constexpr int continuityFrames = 20; // ~50 ms
    static constexpr int confirmFrames = 3;     // ~7,5 ms

    float mpmThreshold = 0.97f; // PoC-1 con voz real: 0,88 dejaba 1,05 % de errores de octava hacia arriba en Vocadito
    float gate = 0.003f; // -50 dBFS
    double sr = 48000.0;
    PitchMethod method = PitchMethod::Voted;
    int tauMin = 2, tauMax = 0, window = 0, hop = 120;
    Fft fft;
    std::vector<Cpx> buf;
    std::vector<float> ring, x, nsdf, diff, cmnd;
    std::vector<double> prefix;
    std::vector<Key> keys;
    int numKeys = 0;
    int ringPos = 0, sinceFrame = 0;
    long long total = 0;
    PitchFrame current;
    float prevPeriod = 0.0f;
    int framesSinceVoiced = 0, jumpFrames = 0;
};
}
