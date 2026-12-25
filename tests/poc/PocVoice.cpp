// VcPocVoice: medidas de la PoC-1 (F0 LIVE), PoC-2 (notas) y PoC-3 (PSOLA de 4 voces) sobre voz cantada sintética
// con verdad exacta. Escribe las tablas en Markdown por la salida estándar y los WAV de escucha en la carpeta indicada.
// Uso: VcPocVoice [carpeta_de_audio]
#include "../../src/core/analysis/NoteTracker.h"
#include "../../src/core/analysis/PitchTracker.h"
#include "../../src/core/voice/PsolaShifter.h"
#include "VoiceSynth.h"
#include "Wav.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <new>
#include <string>

using namespace poc;

// Contador de reservas: se arma solo alrededor de process() del detector y de PSOLA.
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
using Clock = std::chrono::steady_clock;
constexpr double sr = 48000.0;
constexpr int block = 128;

const VoiceType voiceTypes[] = {
    { "Bajo", 40, 64, false, vc::Register::Grave },    // E2-E4
    { "Tenor", 48, 69, false, vc::Register::Media },   // C3-A4
    { "Alto", 53, 76, true, vc::Register::Aguda },     // F3-E5
    { "Soprano", 60, 84, true, vc::Register::Aguda },  // C4-C6
};

const char* methodName (vc::PitchMethod m)
{
    return m == vc::PitchMethod::Mpm ? "MPM" : m == vc::PitchMethod::Yin ? "YIN" : "Votado";
}

double cents (double f, double ref) { return 1200.0 * std::log2 (f / ref); }

bool isOctaveError (double c)
{
    const double k = std::round (c / 1200.0);
    return k != 0.0 && std::abs (c - 1200.0 * k) <= 50.0;
}

double ms (double samples) { return samples * 1000.0 / sr; }

double percentile (std::vector<double> v, double p)
{
    if (v.empty())
        return 0.0;
    std::sort (v.begin(), v.end());
    return v[(size_t) std::clamp ((int) std::lround (p * (double) (v.size() - 1)), 0, (int) v.size() - 1)];
}

bool stableAt (const Rendered& r, long long i)
{
    return i >= 0 && i < (long long) r.audio.size() && r.stable[(size_t) i];
}

//==============================================================================
// PoC-1
struct F0Stats
{
    double rpaStable = 0, rpaVoiced = 0, octStable = 0, octVoiced = 0, recall = 0, falseAlarm = 0, usPerFrame = 0;
    double windowMs = 0, availMs = 0;
};

F0Stats evalTracker (const Rendered& r, vc::Register reg, vc::PitchMethod m, std::vector<vc::PitchFrame>* framesOut = nullptr,
                     int* hopOut = nullptr, int* windowOut = nullptr)
{
    vc::PitchTracker t;
    t.prepare (sr, reg, m);
    const long long n = (long long) r.audio.size();
    long long pos = 0, frames = 0;
    long long voicedN = 0, voicedHit = 0, voicedOct = 0, recallHit = 0;
    long long stableN = 0, stableHit = 0, stableOct = 0, unvN = 0, fa = 0;
    double ns = 0.0;
    const int w = t.windowSize();
    while (pos < n)
    {
        const int c = (int) std::min<long long> (t.samplesUntilFrame(), n - pos);
        const auto t0 = Clock::now();
        const bool fr = t.push (r.audio.data() + pos, c);
        ns += (double) std::chrono::duration_cast<std::chrono::nanoseconds> (Clock::now() - t0).count();
        pos += c;
        if (! fr)
            continue;
        ++frames;
        const auto& f = t.frame();
        if (framesOut != nullptr)
            framesOut->push_back (f);
        const long long ci = f.centre;
        if (ci < 0 || ci >= n)
            continue;
        if (r.voiced[(size_t) ci])
        {
            ++voicedN;
            if (f.voiced)
                ++recallHit;
            const double c0 = f.f0 > 0.0f ? cents (f.f0, r.f0[(size_t) ci]) : 99999.0;
            const bool hit = std::abs (c0) <= 50.0, oct = isOctaveError (c0);
            voicedHit += hit;
            voicedOct += oct;
            if (stableAt (r, ci) && stableAt (r, ci - w / 4) && stableAt (r, ci + w / 4))
            {
                ++stableN;
                stableHit += hit;
                stableOct += oct;
            }
        }
        else if (! stableAt (r, ci))
        {
            // Sin voz: se excluyen 20 ms alrededor de los bordes de sonoridad.
            const long long margin = (long long) (0.02 * sr);
            bool nearVoiced = false;
            for (long long k : { ci - margin, ci + margin })
                if (k >= 0 && k < n && r.voiced[(size_t) k])
                    nearVoiced = true;
            if (! nearVoiced)
            {
                ++unvN;
                fa += f.voiced;
            }
        }
    }
    F0Stats s;
    s.rpaStable = 100.0 * (double) stableHit / std::max<long long> (1, stableN);
    s.rpaVoiced = 100.0 * (double) voicedHit / std::max<long long> (1, voicedN);
    s.octStable = 100.0 * (double) stableOct / std::max<long long> (1, stableN);
    s.octVoiced = 100.0 * (double) voicedOct / std::max<long long> (1, voicedN);
    s.recall = 100.0 * (double) recallHit / std::max<long long> (1, voicedN);
    s.falseAlarm = 100.0 * (double) fa / std::max<long long> (1, unvN);
    s.usPerFrame = ns / 1000.0 / (double) std::max<long long> (1, frames);
    s.windowMs = ms (w);
    s.availMs = ms (w / 2.0); // el centro de la ventana llega con media ventana de retraso
    if (hopOut != nullptr)
        *hopOut = t.hopSize();
    if (windowOut != nullptr)
        *windowOut = w;
    return s;
}

//==============================================================================
// PoC-2
struct NoteStats
{
    int changes = 0, detected = 0, missed = 0, spurious = 0, shortChanges = 0, shortDetected = 0;
    double medLatMs = 0, p90LatMs = 0;
};

NoteStats evalNotes (const Rendered& r, const std::vector<vc::PitchFrame>& frames, int hop, int window, float minDurMs = 25.0f)
{
    vc::NoteTracker nt;
    vc::NoteTracker::Params np;
    np.minDurationMs = minDurMs;
    nt.prepare (sr / hop, np);
    std::vector<std::pair<long long, int>> decisions; // (disponible en la muestra, nota)
    int last = -2;
    for (const auto& f : frames)
    {
        nt.push (f);
        if (nt.note() != last)
        {
            decisions.push_back ({ f.centre + window / 2, nt.note() });
            last = nt.note();
        }
    }
    auto noteAt = [&] (long long t)
    {
        int n = -1;
        for (const auto& d : decisions)
        {
            if (d.first > t)
                break;
            n = d.second;
        }
        return n;
    };

    NoteStats s;
    std::vector<double> lat;
    for (size_t i = 0; i < r.spans.size(); ++i)
    {
        const Span& sp = r.spans[i];
        const bool adjacentSame = i > 0 && r.spans[i - 1].end == sp.start && r.spans[i - 1].note == sp.note;
        if (adjacentSame)
            continue;
        const bool isShort = (double) (sp.end - sp.start) / sr < 0.15;
        ++s.changes;
        s.shortChanges += isShort;
        long long found = -1;
        const long long until = sp.end + (long long) (0.03 * sr);
        if (noteAt (sp.ref) == sp.note)
            found = sp.ref;
        else
            for (const auto& d : decisions)
                if (d.first >= sp.ref && d.first <= until && d.second == sp.note)
                {
                    found = d.first;
                    break;
                }
        if (found >= 0)
        {
            ++s.detected;
            s.shortDetected += isShort;
            lat.push_back (ms ((double) (found - sp.ref)));
        }
        else
            ++s.missed;
    }
    for (const auto& d : decisions)
    {
        if (d.second < 0)
            continue;
        bool ok = false;
        for (const auto& sp : r.spans)
            if (sp.note == d.second && d.first >= sp.ref - (long long) (0.01 * sr) && d.first <= sp.end + (long long) (0.08 * sr))
                ok = true;
        s.spurious += ! ok;
    }
    s.medLatMs = percentile (lat, 0.5);
    s.p90LatMs = percentile (lat, 0.9);
    return s;
}

//==============================================================================
// PoC-3
struct ShiftRun
{
    std::vector<float> out[4];
    double cpuPercent = 0.0;
    int delay = 0;
};

ShiftRun runShifter (const std::vector<float>& in, vc::Register reg, vc::PsolaShifter::MarkChoice choice, const float semis[4], int repeats = 1)
{
    vc::PsolaShifter ps;
    ps.prepare (sr, reg, choice);
    for (int v = 0; v < 4; ++v)
        ps.setVoice (v, true, semis[v]);
    ShiftRun R;
    R.delay = ps.latencySamples();
    for (auto& o : R.out)
        o.assign (in.size(), 0.0f);
    double ns = 0.0;
    for (int rep = 0; rep < repeats; ++rep)
        for (size_t pos = 0; pos < in.size(); pos += block)
        {
            const int n = (int) std::min<size_t> (block, in.size() - pos);
            float* outs[4] = { R.out[0].data() + pos, R.out[1].data() + pos, R.out[2].data() + pos, R.out[3].data() + pos };
            const auto t0 = Clock::now();
            g_armed = true;
            ps.process (in.data() + pos, outs, n);
            g_armed = false;
            ns += (double) std::chrono::duration_cast<std::chrono::nanoseconds> (Clock::now() - t0).count();
        }
    R.cpuPercent = 100.0 * ns * 1.0e-9 / ((double) in.size() * repeats / sr);
    return R;
}

/** Envolvente cepstral (dB) de 4096 muestras; quefrencia de corte qc. */
void cepstralEnvelope (const std::vector<float>& seg, int qc, std::vector<float>& envDb)
{
    static vc::Fft fft;
    static bool ready = false;
    constexpr int N = 4096;
    if (! ready)
    {
        fft.prepare (N);
        ready = true;
    }
    std::vector<vc::Cpx> b (N);
    for (int i = 0; i < N; ++i)
    {
        const float w = 0.5f - 0.5f * std::cos ((float) (twoPi * i / (N - 1)));
        b[(size_t) i] = { seg[(size_t) i] * w, 0.0f };
    }
    fft.transform (b.data(), false);
    for (auto& c : b)
        c = { std::log (c.re * c.re + c.im * c.im + 1.0e-12f) * 0.5f, 0.0f };
    fft.transform (b.data(), true);
    for (int q = 0; q < N; ++q)
    {
        const int dq = std::min (q, N - q);
        b[(size_t) q].re = dq <= qc ? b[(size_t) q].re / N : 0.0f;
        b[(size_t) q].im = 0.0f;
    }
    fft.transform (b.data(), false);
    envDb.resize (N / 2);
    for (int k = 0; k < N / 2; ++k)
        envDb[(size_t) k] = b[(size_t) k].re * 8.685889638f; // ln → dB
}

double lsd (const std::vector<float>& a, const std::vector<float>& b)
{
    const int k0 = (int) (200.0 * 4096 / sr), k1 = (int) (4000.0 * 4096 / sr);
    double mean = 0.0;
    for (int k = k0; k <= k1; ++k)
        mean += a[(size_t) k] - b[(size_t) k];
    mean /= (k1 - k0 + 1);
    double s = 0.0;
    for (int k = k0; k <= k1; ++k)
    {
        const double d = a[(size_t) k] - b[(size_t) k] - mean;
        s += d * d;
    }
    return std::sqrt (s / (k1 - k0 + 1));
}

float interp (const std::vector<float>& x, double idx)
{
    const long long i = (long long) std::floor (idx);
    if (i < 0 || i + 1 >= (long long) x.size())
        return 0.0f;
    const float t = (float) (idx - (double) i);
    return x[(size_t) i] + t * (x[(size_t) i + 1] - x[(size_t) i]);
}

struct ShiftStats
{
    double medAbs = 0, within20 = 0, gross = 0, levelDb = 0, lsdPsola = 0, lsdResample = 0;
    int frames = 0, segments = 0, outOfRange = 0;
};

ShiftStats evalShift (const Rendered& r, const std::vector<float>& y, float semis, int delay)
{
    ShiftStats s;
    const double ratio = std::pow (2.0, semis / 12.0);
    const long long n = (long long) r.audio.size();

    // Afinación: detector de referencia de ventana larga sobre la salida, frente a la verdad promediada en la ventana.
    std::vector<double> prefC (r.audio.size() + 1, 0.0);
    for (size_t i = 0; i < r.audio.size(); ++i)
        prefC[i + 1] = prefC[i] + (r.f0[i] > 0.0f ? cents (r.f0[i], 440.0) : 0.0);
    vc::PitchTracker ref;
    ref.prepare (sr, 38.0f, vc::PitchMethod::Voted, 2300.0f);
    const int w = ref.windowSize();
    std::vector<double> errs;
    long long pos = 0, gross = 0;
    while (pos < n)
    {
        const int c = (int) std::min<long long> (ref.samplesUntilFrame(), n - pos);
        const bool fr = ref.push (y.data() + pos, c);
        pos += c;
        if (! fr)
            continue;
        const long long ti = ref.frame().centre - delay;
        const long long a = ti - w / 2, b = ti + w / 2;
        if (a < 0 || b >= n || ! stableAt (r, a) || ! stableAt (r, ti) || ! stableAt (r, b))
            continue;
        if (r.note[(size_t) a] != r.note[(size_t) b])
            continue;
        const double expected = (prefC[(size_t) b] - prefC[(size_t) a]) / (double) (b - a) + 100.0 * semis;
        if (440.0 * std::pow (2.0, expected / 1200.0) > 1100.0)
        {
            ++s.outOfRange; // salida por encima de C6: fuera de la tesitura de cualquier voz de armonía
            continue;
        }
        const auto& f = ref.frame();
        const double e = f.voiced && f.f0 > 0.0f ? cents (f.f0, 440.0) - expected : 99999.0;
        errs.push_back (std::abs (e));
        gross += std::abs (e) > 50.0;
    }
    s.frames = (int) errs.size();
    s.medAbs = percentile (errs, 0.5);
    long long w20 = 0;
    for (double e : errs)
        w20 += e <= 20.0;
    s.within20 = 100.0 * (double) w20 / std::max<size_t> (1, errs.size());
    s.gross = 100.0 * (double) gross / std::max<size_t> (1, errs.size());

    // Nivel en las zonas estables.
    double ein = 0, eout = 0;
    for (long long i = 0; i + delay < n; ++i)
        if (r.stable[(size_t) i])
        {
            ein += (double) r.audio[(size_t) i] * r.audio[(size_t) i];
            eout += (double) y[(size_t) (i + delay)] * y[(size_t) (i + delay)];
        }
    s.levelDb = 10.0 * std::log10 ((eout + 1e-20) / (ein + 1e-20));

    // Formantes: envolvente cepstral de entrada frente a PSOLA y frente a remuestreo (desplaza los formantes).
    constexpr int N = 4096;
    double sumP = 0, sumR = 0;
    std::vector<float> segIn (N), segOut (N), segRes (N), eIn, eOut, eRes;
    for (const auto& sp : r.spans)
    {
        if ((double) (sp.end - sp.start) / sr < 0.35)
            continue;
        const long long c = (sp.start + sp.end) / 2;
        const double f0 = r.f0[(size_t) c];
        if (f0 <= 0.0 || f0 > 420.0 || f0 * ratio > 420.0 || ! r.stable[(size_t) c])
            continue;
        if (c - N / 2 * std::max (1.0, ratio) < sp.start || c + N / 2 * std::max (1.0, ratio) > sp.end || c + delay + N / 2 >= n)
            continue;
        const int qc = (int) (0.5 * std::min (sr / f0, sr / (f0 * ratio)));
        if (qc < 8)
            continue;
        for (int i = 0; i < N; ++i)
        {
            segIn[(size_t) i] = r.audio[(size_t) (c - N / 2 + i)];
            segOut[(size_t) i] = y[(size_t) (c + delay - N / 2 + i)];
            segRes[(size_t) i] = interp (r.audio, (double) c + (i - N / 2) * ratio);
        }
        cepstralEnvelope (segIn, qc, eIn);
        cepstralEnvelope (segOut, qc, eOut);
        cepstralEnvelope (segRes, qc, eRes);
        sumP += lsd (eIn, eOut);
        sumR += lsd (eIn, eRes);
        ++s.segments;
    }
    if (s.segments > 0)
    {
        s.lsdPsola = sumP / s.segments;
        s.lsdResample = sumR / s.segments;
    }
    return s;
}

/** Latencia de contenido: escalón de amplitud ×4 en una vocal fija; cruce de la envolvente RMS de un periodo. */
double stepLatencyMs (vc::Register reg, vc::PsolaShifter::MarkChoice choice, float semis, float f0)
{
    const VoiceType vt { "escalon", 0, 127, false, reg };
    std::vector<Event> ev { { Kind::Note, 69.0f + 12.0f * std::log2 (f0 / 440.0f), 0.6f, 'a', false },
                            { Kind::Note, 69.0f + 12.0f * std::log2 (f0 / 440.0f), 0.6f, 'a', true } };
    SynthOptions opt;
    opt.vibratoCents = 0.0f;
    opt.breathDb = -60.0f;
    Rendered r = render (ev, vt, sr, opt);
    const long long t0 = (long long) (0.6 * sr);
    for (long long i = t0; i < (long long) r.audio.size(); ++i)
        r.audio[(size_t) i] *= (float) (1.0 + 3.0 * std::min (1.0, (double) (i - t0) / (0.002 * sr)));
    const float s[4] = { semis, semis, semis, semis };
    const auto run = runShifter (r.audio, reg, choice, s);
    const int win = (int) std::ceil (sr / vc::registerMinF0 (reg));

    auto crossing = [&] (const std::vector<float>& x) -> double
    {
        std::vector<double> e (x.size(), 0.0);
        double acc = 0.0;
        for (size_t i = 0; i < x.size(); ++i)
        {
            acc += (double) x[i] * x[i];
            if (i >= (size_t) win)
                acc -= (double) x[i - (size_t) win] * x[i - (size_t) win];
            e[i] = std::sqrt (std::max (0.0, acc) / win);
        }
        const double pre = e[(size_t) (t0 - (long long) (0.1 * sr))], post = e[(size_t) (t0 + (long long) (0.2 * sr))];
        const double level = std::sqrt (pre * post);
        for (long long i = t0 - (long long) (0.005 * sr); i < (long long) x.size(); ++i)
            if (e[(size_t) i] >= level)
                return (double) i;
        return -1.0;
    };
    return ms (crossing (run.out[0]) - crossing (r.audio));
}

std::vector<float> concat (const std::vector<std::vector<float>>& parts, double gapSec)
{
    std::vector<float> out;
    for (const auto& p : parts)
    {
        out.insert (out.end(), p.begin(), p.end());
        out.insert (out.end(), (size_t) (gapSec * sr), 0.0f);
    }
    return out;
}

//==============================================================================
// Diagnóstico: decisiones de nota espurias y tramas desafinadas de un intervalo.
void diagnose (const std::vector<Rendered>& phrase)
{
    for (int i : { 1, 3 })
    {
        const auto& r = phrase[(size_t) i];
        std::vector<vc::PitchFrame> frames;
        int hop = 0, window = 0;
        evalTracker (r, voiceTypes[i].reg, vc::PitchMethod::Voted, &frames, &hop, &window);
        vc::NoteTracker nt;
        nt.prepare (sr / hop);
        int last = -2, shown = 0;
        for (const auto& f : frames)
        {
            nt.push (f);
            if (nt.note() == last)
                continue;
            last = nt.note();
            const long long t = f.centre + window / 2;
            if (last < 0)
                continue;
            bool ok = false;
            for (const auto& sp : r.spans)
                if (sp.note == last && t >= sp.ref - (long long) (0.01 * sr) && t <= sp.end + (long long) (0.08 * sr))
                    ok = true;
            if (ok || shown++ > 12)
                continue;
            std::printf ("%s espuria: t=%.3f s nota %d |", voiceTypes[i].name, t / sr, last);
            for (const auto& sp : r.spans)
                if (sp.end > t - (long long) (0.3 * sr) && sp.start < t + (long long) (0.1 * sr))
                    std::printf (" [%.3f-%.3f n%d%s]", sp.start / sr, sp.end / sr, sp.note, sp.legato ? " lig" : "");
            std::printf ("\n");
        }
    }
    for (auto [i, st] : { std::pair<int, float> { 3, 12.0f }, std::pair<int, float> { 0, 7.0f } })
    {
        const auto& r = phrase[(size_t) i];
        const float s[4] = { st, st, st, st };
        const auto run = runShifter (r.audio, voiceTypes[i].reg, vc::PsolaShifter::MarkChoice::Nearest, s);
        vc::PitchTracker ref;
        ref.prepare (sr, 38.0f, vc::PitchMethod::Voted, 2300.0f);
        const long long n = (long long) r.audio.size();
        long long pos = 0;
        int shown = 0;
        while (pos < n && shown < 6)
        {
            const int c = (int) std::min<long long> (ref.samplesUntilFrame(), n - pos);
            const bool fr = ref.push (run.out[0].data() + pos, c);
            pos += c;
            if (! fr)
                continue;
            const long long ti = ref.frame().centre - run.delay;
            if (ti < 0 || ti >= n || ! r.stable[(size_t) ti])
                continue;
            const double exp = r.f0[(size_t) ti] * std::pow (2.0, st / 12.0);
            const double e = cents (ref.frame().f0, exp);
            if (std::abs (e) > 50.0 && (pos / 2400) % 4 == 0)
            {
                // Goertzel: fundamental y 2º armónico en la salida y en la entrada (¿artefacto o error del medidor?).
                auto power = [&] (const std::vector<float>& x, long long c0, double f)
                {
                    const double w = twoPi * f / sr, cw = 2.0 * std::cos (w);
                    double s1 = 0, s2 = 0;
                    for (long long k = c0 - 2048; k < c0 + 2048; ++k)
                    {
                        const double win = 0.5 - 0.5 * std::cos (twoPi * (double) (k - c0 + 2048) / 4096.0);
                        const double s0 = x[(size_t) k] * win + cw * s1 - s2;
                        s2 = s1;
                        s1 = s0;
                    }
                    return 10.0 * std::log10 (s1 * s1 + s2 * s2 - cw * s1 * s2 + 1e-20);
                };
                const long long co = ti + run.delay;
                if (ti > 2048 && co + 2048 < n)
                    std::printf ("   salida: f0 %.1f dB, 2f0 %.1f dB | entrada: f0 %.1f dB, 2f0 %.1f dB\n",
                                 power (run.out[0], co, exp), power (run.out[0], co, 2 * exp),
                                 power (r.audio, ti, r.f0[(size_t) ti]), power (r.audio, ti, 2 * r.f0[(size_t) ti]));
                std::printf ("%s %+g: t=%.3f s esperado %.1f Hz medido %.1f Hz (%+.0f c) claridad %.2f sonora %d\n", voiceTypes[i].name, st,
                             ti / sr, exp, ref.frame().f0, e, ref.frame().clarity, (int) ref.frame().voiced);
                ++shown;
            }
        }
    }
}
}

int main (int argc, char** argv)
{
    const std::string audioDir = argc > 1 ? argv[1] : "poc_audio";
    std::filesystem::create_directories (audioDir);
    std::printf ("# VcPocVoice: resultados (voz sintética, 48 kHz, bloques de %d)\n\n", block);

    // Material: frase de 14 s por tipo de voz, vibrato de 40 cents. Variantes: vibrato ancho (80 c) y voz aireada.
    std::vector<Rendered> phrase, wide, breathy;
    for (int i = 0; i < 4; ++i)
    {
        const auto ev = makePhrase (voiceTypes[i], 14.0f, 100u + (unsigned) i);
        SynthOptions o;
        o.seed = 7u + (unsigned) i;
        phrase.push_back (render (ev, voiceTypes[i], sr, o));
        SynthOptions ow = o;
        ow.vibratoCents = 80.0f;
        wide.push_back (render (ev, voiceTypes[i], sr, ow));
        SynthOptions ob = o;
        ob.breathDb = -16.0f;
        breathy.push_back (render (ev, voiceTypes[i], sr, ob));
    }
    if (argc > 2 && std::string (argv[2]) == "diag")
    {
        diagnose (phrase);
        return 0;
    }

    //--------------------------------------------------------------------------
    std::printf ("## PoC-1: F0 LIVE\n\n");
    std::printf ("| Voz | Registro | Ventana | Método | RPA estable | RPA sonoro | Octava (estable) | Octava (sonoro) | Sonoridad: recall | Falsa alarma | µs/trama |\n");
    std::printf ("|---|---|---|---|---|---|---|---|---|---|---|\n");
    for (int i = 0; i < 4; ++i)
    {
        std::vector<vc::Register> regs { voiceTypes[i].reg };
        if (voiceTypes[i].reg != vc::Register::Grave)
            regs.push_back (vc::Register::Grave);
        for (auto reg : regs)
            for (auto m : { vc::PitchMethod::Mpm, vc::PitchMethod::Yin, vc::PitchMethod::Voted })
            {
                const auto s = evalTracker (phrase[(size_t) i], reg, m);
                std::printf ("| %s | %s | %.1f ms | %s | %.1f %% | %.1f %% | %.2f %% | %.2f %% | %.1f %% | %.1f %% | %.1f |\n",
                             voiceTypes[i].name, vc::registerName (reg), s.windowMs, methodName (m), s.rpaStable, s.rpaVoiced,
                             s.octStable, s.octVoiced, s.recall, s.falseAlarm, s.usPerFrame);
            }
    }
    std::printf ("\nRobustez (registro natural, Votado):\n\n| Voz | Variante | RPA estable | RPA sonoro | Octava (sonoro) | Recall | Falsa alarma |\n|---|---|---|---|---|---|---|\n");
    for (int i = 0; i < 4; ++i)
        for (int variant = 0; variant < 2; ++variant)
        {
            const auto& r = variant == 0 ? wide[(size_t) i] : breathy[(size_t) i];
            const auto s = evalTracker (r, voiceTypes[i].reg, vc::PitchMethod::Voted);
            std::printf ("| %s | %s | %.1f %% | %.1f %% | %.2f %% | %.1f %% | %.1f %% |\n", voiceTypes[i].name,
                         variant == 0 ? "vibrato 80 c" : "respiración -16 dB", s.rpaStable, s.rpaVoiced, s.octVoiced, s.recall, s.falseAlarm);
        }

    //--------------------------------------------------------------------------
    std::printf ("\n## PoC-2: notas\n\n| Voz | Vibrato | Mediana | Cambios de nota | Detectados | Omitidos | Espurios | Notas < 150 ms detectadas | Latencia mediana | Latencia p90 |\n|---|---|---|---|---|---|---|---|---|---|\n");
    for (float minDur : { 25.0f, 20.0f })
    for (int i = 0; i < 4; ++i)
        for (int variant = 0; variant < 2; ++variant)
        {
            const auto& r = variant == 0 ? phrase[(size_t) i] : wide[(size_t) i];
            std::vector<vc::PitchFrame> frames;
            int hop = 0, window = 0;
            evalTracker (r, voiceTypes[i].reg, vc::PitchMethod::Voted, &frames, &hop, &window);
            const auto s = evalNotes (r, frames, hop, window, minDur);
            std::printf ("| %s | %s | %.0f ms | %d | %.1f %% | %d | %d | %d/%d | %.0f ms | %.0f ms |\n", voiceTypes[i].name,
                         variant == 0 ? "40 c" : "80 c", minDur, s.changes, 100.0 * s.detected / std::max (1, s.changes), s.missed,
                         s.spurious, s.shortDetected, s.shortChanges, s.medLatMs, s.p90LatMs);
        }

    //--------------------------------------------------------------------------
    std::printf ("\n## PoC-3: PSOLA LIVE (1 análisis → 4 voces)\n\n### Latencia\n\n");
    std::printf ("| Registro | Elección de marca | Latencia algorítmica | Contenido +4 | +7 | +12 | -5 |\n|---|---|---|---|---|---|---|\n");
    const float stepF0[3] = { 110.0f, 165.0f, 247.0f };
    const vc::Register regs[3] = { vc::Register::Grave, vc::Register::Media, vc::Register::Aguda };
    for (int k = 0; k < 3; ++k)
        for (auto ch : { vc::PsolaShifter::MarkChoice::Causal, vc::PsolaShifter::MarkChoice::Nearest })
        {
            vc::PsolaShifter p;
            p.prepare (sr, regs[k], ch);
            std::printf ("| %s | %s | %.2f ms |", vc::registerName (regs[k]), ch == vc::PsolaShifter::MarkChoice::Causal ? "Causal" : "Nearest",
                         ms (p.latencySamples()));
            for (float st : { 4.0f, 7.0f, 12.0f, -5.0f })
                std::printf (" %.1f ms |", stepLatencyMs (regs[k], ch, st, stepF0[k]));
            std::printf ("\n");
        }

    const float setA[4] = { 2.0f, 4.0f, 7.0f, 12.0f };
    const float setB[4] = { -3.0f, -5.0f, -7.0f, -12.0f };
    std::printf ("\n### Calidad (registro natural)\n\nAfinación medida en la salida con un detector de referencia de ventana larga. "
                 "LSD: distancia espectral (dB) entre envolventes cepstrales de entrada y salida, 200-4000 Hz; "
                 "\"remuestreo\" es la referencia que desplaza los formantes.\n\n");
    std::printf ("| Voz | Marca | Intervalo | Error mediano | ≤ 20 cents | > 50 cents | Nivel | LSD PSOLA | LSD remuestreo | Tramas / segmentos | Tramas > C6 (excluidas) |\n|---|---|---|---|---|---|---|---|---|---|---|\n");
    std::vector<std::vector<float>> wavParts[4];
    for (int i = 0; i < 4; ++i)
    {
        const auto& r = phrase[(size_t) i];
        for (auto ch : { vc::PsolaShifter::MarkChoice::Nearest, vc::PsolaShifter::MarkChoice::Causal })
        {
            if (ch == vc::PsolaShifter::MarkChoice::Causal && i != 1)
                continue; // la comparación de elección de marca se hace solo con el tenor
            const auto A = runShifter (r.audio, voiceTypes[i].reg, ch, setA);
            const auto B = runShifter (r.audio, voiceTypes[i].reg, ch, setB);
            for (int s = 0; s < 8; ++s)
            {
                const float st = s < 4 ? setA[s] : setB[s - 4];
                const auto& y = s < 4 ? A.out[s] : B.out[s - 4];
                const auto q = evalShift (r, y, st, A.delay);
                std::printf ("| %s | %s | %+g | %.1f c | %.1f %% | %.1f %% | %+.1f dB | %.2f dB | %.2f dB | %d / %d | %d |\n", voiceTypes[i].name,
                             ch == vc::PsolaShifter::MarkChoice::Causal ? "Causal" : "Nearest", st, q.medAbs, q.within20, q.gross,
                             q.levelDb, q.lsdPsola, q.lsdResample, q.frames, q.segments, q.outOfRange);
            }
            if (ch != vc::PsolaShifter::MarkChoice::Nearest)
                continue;
            // Escucha: original, +2, +4, +7, +12, -5, -12 y un acorde (lead + 3ª M + 5ª + octava abajo o 4ª abajo).
            const bool bass = i == 0;
            std::vector<float> chord (r.audio.size(), 0.0f);
            const auto& low = bass ? B.out[1] : B.out[3];
            for (size_t k = 0; k < chord.size(); ++k)
                chord[k] = r.audio[k] + 0.7f * (A.out[1][k] + A.out[2][k] + low[k]);
            float peak = 0.0f;
            for (float v : chord)
                peak = std::max (peak, std::abs (v));
            for (auto& v : chord)
                v *= 0.7f / std::max (peak, 1.0e-6f);
            wavParts[i] = { r.audio, A.out[0], A.out[1], A.out[2], A.out[3], B.out[1], B.out[3], chord };
        }
    }

    //--------------------------------------------------------------------------
    std::printf ("\n### CPU (bajo, registro Grave, 4 voces +4 +7 +12 -12, 5 pasadas de la frase)\n\n");
    {
        const float s[4] = { 4.0f, 7.0f, 12.0f, -12.0f };
        double best = 1.0e9;
        for (int k = 0; k < 3; ++k)
            best = std::min (best, runShifter (phrase[0].audio, vc::Register::Grave, vc::PsolaShifter::MarkChoice::Nearest, s, 5).cpuPercent);
        const auto t = evalTracker (phrase[0], vc::Register::Grave, vc::PitchMethod::Voted);
        std::printf ("- Análisis + 4 voces: **%.2f %%** de un núcleo (mejor de 3).\n", best);
        std::printf ("- Reservas de memoria dentro de process() en todas las pasadas de PSOLA de este programa: **%ld**.\n", g_allocs.load());
        std::printf ("- Solo el detector: %.1f µs por trama de 2,5 ms = %.2f %% de un núcleo.\n", t.usPerFrame, t.usPerFrame / 2500.0 * 100.0);
    }

    // WAV de escucha.
    for (int i = 0; i < 4; ++i)
    {
        const std::string path = audioDir + "/PoC3_" + voiceTypes[i].name + ".wav";
        writeWav (path, concat (wavParts[i], 0.6), 1, (int) sr);
    }
    std::printf ("\nWAV de escucha en `%s/` (por voz: original, +2, +4, +7, +12, -5, -12, acorde).\n", audioDir.c_str());
    return 0;
}
