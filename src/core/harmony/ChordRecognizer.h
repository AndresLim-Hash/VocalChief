// PoC-5: reconocimiento causal de acordes (RF-AUTO-01/02, RNF-11). Código propio sin dependencias.
//
// Front-end: STFT (ventana ~170 ms, salto N/8 ≈ 23 ms) → picos con interpolación parabólica → espectro por semitono
// con afinación estimada de forma continua → croma de agudos y croma de bajo.
// Modelo: plantillas con armónicos (1..5) para 9 calidades × 12 raíces + N. Bonificación por bajo en la raíz.
// Decodificación: filtro HMM hacia delante (solo pasado) con probabilidad de cambio por trama; la salida es el
// máximo a posteriori de la trama actual. Sin reservas tras prepare().
#pragma once

#include "../rt/Fft.h"
#include "Chord.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace vc::harmony
{
struct ChordQualityDef
{
    const char* suffix;
    PcMask tones; // intervalos sobre la raíz
    float bias;   // sesgo de puntuación (las cuatríadas compiten en desventaja con las tríadas)
};

constexpr PcMask mask (std::initializer_list<int> l) noexcept
{
    PcMask m = 0;
    for (int i : l)
        m |= bit (i);
    return m;
}

inline constexpr std::array<ChordQualityDef, 9> kChordQualities { {
    { "", mask ({ 0, 4, 7 }), 0.0f },
    { "m", mask ({ 0, 3, 7 }), 0.0f },
    { "7", mask ({ 0, 4, 7, 10 }), -0.02f },
    { "maj7", mask ({ 0, 4, 7, 11 }), -0.03f },
    { "m7", mask ({ 0, 3, 7, 10 }), -0.02f },
    { "dim", mask ({ 0, 3, 6 }), -0.05f },
    { "aug", mask ({ 0, 4, 8 }), -0.08f },
    { "sus4", mask ({ 0, 5, 7 }), -0.06f },
    { "m7b5", mask ({ 0, 3, 6, 10 }), -0.05f },
} };

struct RecognizedChord
{
    int root = -1;    // -1 = N (sin acorde)
    int quality = 0;  // índice en kChordQualities
    float confidence = 0.0f; // probabilidad a posteriori de la decisión
};

struct ChordRecognizerConfig
{
    float switchProb = 0.02f; // probabilidad de cambio por trama (~23 ms)
    float kappa = 20.0f;      // nitidez de la verosimilitud: exp(kappa · puntuación)
    float bassWeight = 0.12f; // bonificación por energía de bajo en la raíz
    float noChordScore = 0.45f;
    float gateDb = -45.0f; // por debajo (respecto al máximo reciente) la trama es silencio → N
    float seventhPenalty = 0.04f; // penalización adicional de las cuatríadas (una raíz errónea cuesta más que perder la 7ª)
    float beatSwitchProb = 0.4f; // probabilidad de cambio por beat en la decisión sincronizada
};

class ChordRecognizer
{
public:
    static constexpr int numQualities = (int) kChordQualities.size();
    static constexpr int numStates = numQualities * 12 + 1; // último = N

    void prepare (double sampleRate, ChordRecognizerConfig c = {})
    {
        sr = sampleRate;
        cfg = c;
        N = 1;
        while (N < (int) (0.17 * sampleRate))
            N <<= 1;
        hop = N / 8;
        fft.prepare (N);
        win.resize ((size_t) N);
        for (int i = 0; i < N; ++i)
            win[(size_t) i] = 0.5f - 0.5f * std::cos (6.2831853f * (float) i / (float) N);
        ring.assign ((size_t) N, 0.0f);
        buf.resize ((size_t) N);
        mag.resize ((size_t) N / 2 + 1);
        kLo = std::max (2, (int) (midiHz (26.0) * N / sr));
        kHi = std::min (N / 2 - 2, (int) (midiHz (100.0) * N / sr));
        buildTemplates();
        reset();
    }

    void reset()
    {
        std::fill (ring.begin(), ring.end(), 0.0f);
        pos = 0;
        filled = 0;
        untilFrame = hop;
        tunRe = tunIm = 0.0;
        tuning = 0.0f;
        tunedFrames = 0;
        peakLevel = 1.0e-6f;
        post.fill (1.0f / (float) numStates);
        beatPost.fill (1.0f / (float) numStates);
        beatStart();
        decision = {};
        frames = 0;
        treble.fill (0.0f);
        bass.fill (0.0f);
    }

    int hopSize() const noexcept { return hop; }
    int fftSize() const noexcept { return N; }
    int samplesUntilFrame() const noexcept { return untilFrame; }
    long long frameCount() const noexcept { return frames; }
    float tuningSemitones() const noexcept { return tuning; }
    const RecognizedChord& current() const noexcept { return decision; }
    const std::array<float, 12>& trebleChroma() const noexcept { return treble; }
    const std::array<float, 12>& bassChroma() const noexcept { return bass; }
    /** Espectro por semitono comprimido (MIDI 26..100, afinación corregida) de la última trama: entrada del modelo. */
    static constexpr int specLo = 26, specBins = 75;
    const std::array<float, specBins>& semitoneSpectrum() const noexcept { return semiLog; }
    const std::array<float, numStates>& posterior() const noexcept { return post; }

    /** Entrada mono. Devuelve true si se ha completado una trama (como mucho una por llamada si n <= samplesUntilFrame()). */
    bool push (const float* x, int n) noexcept
    {
        bool produced = false;
        for (int i = 0; i < n; ++i)
        {
            ring[(size_t) pos] = x[i];
            pos = (pos + 1) % N;
            if (filled < N)
                ++filled;
            if (--untilFrame == 0)
            {
                untilFrame = hop;
                analyse();
                decode();
                ++frames;
                produced = true;
            }
        }
        return produced;
    }

    static int stateOf (int root, int quality) noexcept { return root < 0 ? numStates - 1 : quality * 12 + root; }

private:
    static double midiHz (double m) { return 440.0 * std::pow (2.0, (m - 69.0) / 12.0); }

    void buildTemplates()
    {
        // Cada nota aporta sus 5 primeros armónicos (0,6^(h-1)) a la clase de altura de cada armónico.
        static constexpr int harmPc[5] = { 0, 0, 7, 0, 4 };
        for (int q = 0; q < numQualities; ++q)
            for (int r = 0; r < 12; ++r)
            {
                std::array<float, 12> t {};
                for (int iv = 0; iv < 12; ++iv)
                    if (has (kChordQualities[(size_t) q].tones, iv))
                    {
                        float a = 1.0f;
                        for (int h = 0; h < 5; ++h, a *= 0.6f)
                            t[(size_t) pcOf (r + iv + harmPc[h])] += a;
                    }
                float norm = 0.0f;
                for (float v : t)
                    norm += v * v;
                norm = std::sqrt (norm);
                for (auto& v : t)
                    v /= norm;
                templ[(size_t) stateOf (r, q)] = t;
            }
    }

    void analyse() noexcept
    {
        for (int i = 0; i < N; ++i)
            buf[(size_t) i] = { ring[(size_t) ((pos + i) % N)] * win[(size_t) i], 0.0f };
        fft.transform (buf.data(), false);
        float frameMax = 0.0f;
        for (int k = kLo - 1; k <= kHi + 1; ++k)
        {
            const float m = std::sqrt (buf[(size_t) k].re * buf[(size_t) k].re + buf[(size_t) k].im * buf[(size_t) k].im);
            mag[(size_t) k] = m;
            frameMax = std::max (frameMax, m);
        }
        // Nivel: máximo reciente con caída lenta (~10 s), para la puerta de silencio.
        peakLevel = std::max (frameMax, peakLevel * std::pow (10.0f, -0.05f * ((float) hop / (float) sr)));
        silent = frameMax < peakLevel * std::pow (10.0f, cfg.gateDb / 20.0f) || frameMax < 1.0e-5f;

        std::array<float, 128> semi {};
        const float floorAmp = frameMax * 1.0e-3f; // -60 dB
        double fRe = 0.0, fIm = 0.0;
        for (int k = kLo; k <= kHi; ++k)
        {
            const float b = mag[(size_t) k];
            if (b <= floorAmp || b <= mag[(size_t) k - 1] || b < mag[(size_t) k + 1])
                continue;
            const float a = std::log (mag[(size_t) k - 1] + 1.0e-12f), bb = std::log (b), c = std::log (mag[(size_t) k + 1] + 1.0e-12f);
            const float den = a - 2.0f * bb + c;
            const float d = den < 0.0f ? std::clamp (0.5f * (a - c) / den, -0.5f, 0.5f) : 0.0f;
            const float amp = std::exp (bb - 0.25f * (a - c) * d);
            const double f = ((double) k + d) * sr / (double) N;
            const double p = 69.0 + 12.0 * std::log2 (f / 440.0);
            // Afinación: fase media de la parte fraccionaria, ponderada por amplitud.
            const double ph = 6.283185307179586 * (p - std::floor (p));
            fRe += amp * std::cos (ph);
            fIm += amp * std::sin (ph);
            const int idx = (int) std::lround (p - (double) tuning);
            if (idx >= 0 && idx < 128)
                semi[(size_t) idx] += amp;
        }
        const double decay = std::exp (-(double) hop / (8.0 * sr));
        tunRe = decay * tunRe + fRe / (frameMax + 1.0e-12);
        tunIm = decay * tunIm + fIm / (frameMax + 1.0e-12);
        if (tunRe * tunRe + tunIm * tunIm > 1.0e-12)
        {
            // Desenrollada: sigue la deriva continua (coros a capela) sin saltar de semitono al cruzar ±0,5.
            // Arranque (3 s con señal): valor envuelto en ±0,5. Después, cambio limitado por trama (deriva lenta).
            const float a = (float) (std::atan2 (tunIm, tunRe) / 6.283185307179586);
            if (! silent)
                tunedFrames += 1;
            if ((double) tunedFrames * hop < 3.0 * sr)
                tuning = a;
            else if (! silent)
            {
                float d = a - tuning;
                d -= std::round (d);
                const float maxStep = 0.5f * (float) hop / (float) sr / 10.0f; // como mucho 0,5 st cada 10 s
                tuning += std::clamp (d, -maxStep, maxStep);
            }
        }

        // Compresión logarítmica relativa al máximo de la trama y croma de agudos y de bajo.
        treble.fill (0.0f);
        bass.fill (0.0f);
        float sMax = 0.0f;
        for (float v : semi)
            sMax = std::max (sMax, v);
        semiLog.fill (0.0f);
        if (sMax <= 0.0f || silent)
            return;
        for (int p = 26; p <= 100; ++p)
        {
            const float v = std::log1p (1000.0f * semi[(size_t) p] / sMax);
            semiLog[(size_t) (p - specLo)] = v;
            if (v <= 0.0f)
                continue;
            if (p >= 45)
            {
                const float w = p <= 84 ? 1.0f : std::max (0.0f, 1.0f - (float) (p - 84) / 16.0f);
                treble[(size_t) pcOf (p)] += w * v;
            }
            if (p <= 55)
            {
                const float w = p <= 47 ? 1.0f : 1.0f - (float) (p - 47) / 9.0f;
                bass[(size_t) pcOf (p)] += w * v;
            }
        }
        if (! silent)
        {
            for (int i = 0; i < 12; ++i)
            {
                beatTreble[(size_t) i] += treble[(size_t) i];
                beatBass[(size_t) i] += bass[(size_t) i];
            }
            ++beatFrames;
        }
    }

    void computeScores (const std::array<float, 12>& tr, const std::array<float, 12>& bsChroma, bool isSilent,
                        std::array<float, numStates>& score) const noexcept
    {
        float tn = 0.0f, bs = 0.0f;
        for (int i = 0; i < 12; ++i)
        {
            tn += tr[(size_t) i] * tr[(size_t) i];
            bs += bsChroma[(size_t) i];
        }
        tn = std::sqrt (tn);
        if (isSilent || tn <= 0.0f)
        {
            score.fill (0.0f);
            score[numStates - 1] = 1.0f;
            return;
        }
        for (int q = 0; q < numQualities; ++q)
            for (int r = 0; r < 12; ++r)
            {
                const int s = stateOf (r, q);
                float dot = 0.0f;
                for (int i = 0; i < 12; ++i)
                    dot += templ[(size_t) s][(size_t) i] * tr[(size_t) i];
                const float bassTerm = bs > 0.0f ? bsChroma[(size_t) r] / bs : 0.0f;
                score[(size_t) s] = dot / tn + cfg.bassWeight * bassTerm + kChordQualities[(size_t) q].bias
                                    - (countBits (kChordQualities[(size_t) q].tones) == 4 ? cfg.seventhPenalty : 0.0f);
            }
        score[numStates - 1] = cfg.noChordScore;
    }

    /** Filtro hacia delante sobre `p` con la verosimilitud exp(kappa·score). Devuelve el estado más probable. */
    int forward (std::array<float, numStates>& p, const std::array<float, numStates>& score, float switchProb) const noexcept
    {
        const float stay = 1.0f - switchProb, move = switchProb / (float) (numStates - 1);
        float best = -1.0e30f;
        for (float s : score)
            best = std::max (best, s);
        float total = 0.0f;
        for (int s = 0; s < numStates; ++s)
        {
            const float prior = stay * p[(size_t) s] + move * (1.0f - p[(size_t) s]);
            p[(size_t) s] = prior * std::exp (cfg.kappa * (score[(size_t) s] - best));
            total += p[(size_t) s];
        }
        int arg = numStates - 1;
        for (int s = 0; s < numStates; ++s)
        {
            p[(size_t) s] /= total;
            if (p[(size_t) s] > p[(size_t) arg])
                arg = s;
        }
        return arg;
    }

    static RecognizedChord toChord (int arg, float conf) noexcept
    {
        RecognizedChord c;
        c.confidence = conf;
        if (arg != numStates - 1)
        {
            c.root = arg % 12;
            c.quality = arg / 12;
        }
        return c;
    }

public:
    /** Decisión sincronizada con el beat: beatStart() al empezar cada beat; decideBeat() cuando se quiera decidir
        (p. ej. 150 ms después). Usa el croma acumulado desde el inicio del beat y un filtro a escala de beat. */
    void beatStart() noexcept
    {
        beatTreble.fill (0.0f);
        beatBass.fill (0.0f);
        beatFrames = 0;
    }

    RecognizedChord decideBeat() noexcept
    {
        std::array<float, numStates> score {};
        computeScores (beatTreble, beatBass, beatFrames == 0, score);
        const int arg = forward (beatPost, score, cfg.beatSwitchProb);
        beatDecision = toChord (arg, beatPost[(size_t) arg]);
        return beatDecision;
    }

private:

    void decode() noexcept
    {
        std::array<float, numStates> score {};
        computeScores (treble, bass, silent, score);
        const int arg = forward (post, score, cfg.switchProb);
        decision = toChord (arg, post[(size_t) arg]);
    }

    double sr = 48000.0;
    ChordRecognizerConfig cfg;
    int N = 8192, hop = 1024, pos = 0, filled = 0, untilFrame = 1024, kLo = 2, kHi = 100;
    Fft fft;
    std::vector<float> win, ring, mag;
    std::vector<Cpx> buf;
    std::array<std::array<float, 12>, numStates> templ {};
    std::array<float, numStates> post {};
    std::array<float, 12> treble {}, bass {}, beatTreble {}, beatBass {};
    std::array<float, specBins> semiLog {};
    std::array<float, numStates> beatPost {};
    RecognizedChord beatDecision;
    int beatFrames = 0;
    double tunRe = 0.0, tunIm = 0.0;
    float tuning = 0.0f, peakLevel = 1.0e-6f;
    long long tunedFrames = 0;
    bool silent = true;
    RecognizedChord decision;
    long long frames = 0;
};
}
