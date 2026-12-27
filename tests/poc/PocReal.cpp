// VcPocReal: PoC-1/2/3 con voz real anotada (Vocadito, Dagstuhl ChoirSet...).
// Uso: VcPocReal <manifiesto> <etiqueta> [carpeta_de_audio]
// Manifiesto: una pista por línea, "nombre|audio.wav|f0.csv|notas.csv" (notas opcional). F0 en CSV: tiempo_s,f0_Hz[,...]
// (0 = sin voz). Notas: inicio_s,altura_Hz,duración_s.
#include "../../src/core/analysis/NoteTracker.h"
#include "../../src/core/analysis/PitchTracker.h"
#include "../../src/core/engine/LiveEngine.h"
#include "../../src/core/voice/PsolaShifter.h"
#include "../../src/core/voice/HqShifter.h"
#include "../../src/core/track/TrackRetuner.h"
#include "Wav.h"
#include "WavRead.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <array>
#include <chrono>
#include <thread>
#include <sstream>
#include <string>
#include <vector>

namespace
{
constexpr double twoPi = 6.283185307179586;

struct Note
{
    double on, hz, dur;
};

struct Track
{
    std::string name;
    double sr = 44100.0;
    std::vector<float> x;
    std::vector<double> t, f0;
    std::vector<Note> notes;
    vc::Register reg = vc::Register::Grave;
    double medianF0 = 0.0;

    double gt (double sec) const
    {
        if (t.empty() || sec < t.front() || sec > t.back())
            return 0.0;
        const auto it = std::lower_bound (t.begin(), t.end(), sec);
        size_t i = (size_t) (it - t.begin());
        if (i > 0 && (i == t.size() || std::abs (t[i - 1] - sec) < std::abs (t[i] - sec)))
            --i;
        return f0[i];
    }
    bool voicedOver (double a, double b) const
    {
        if (a < t.front() || b > t.back())
            return false;
        auto it = std::lower_bound (t.begin(), t.end(), a);
        for (; it != t.end() && *it <= b; ++it)
            if (f0[(size_t) (it - t.begin())] <= 0.0)
                return false;
        return true;
    }
    double meanCentsOver (double a, double b) const
    {
        double s = 0.0;
        int n = 0;
        for (auto it = std::lower_bound (t.begin(), t.end(), a); it != t.end() && *it <= b; ++it)
        {
            s += 1200.0 * std::log2 (f0[(size_t) (it - t.begin())] / 440.0);
            ++n;
        }
        return n > 0 ? s / n : 0.0;
    }
};

std::vector<std::vector<double>> readCsv (const std::string& path)
{
    std::vector<std::vector<double>> rows;
    std::ifstream in (path);
    std::string line;
    while (std::getline (in, line))
    {
        std::replace (line.begin(), line.end(), ';', ',');
        std::replace (line.begin(), line.end(), '\t', ',');
        std::stringstream ss (line);
        std::string cell;
        std::vector<double> row;
        bool ok = true;
        while (std::getline (ss, cell, ','))
        {
            try
            {
                row.push_back (std::stod (cell));
            }
            catch (...)
            {
                ok = false;
                break;
            }
        }
        if (ok && row.size() >= 2)
            rows.push_back (row);
    }
    return rows;
}

std::vector<std::string> split (const std::string& s, char c)
{
    std::vector<std::string> out;
    std::stringstream ss (s);
    std::string p;
    while (std::getline (ss, p, c))
        out.push_back (p);
    return out;
}

double cents (double f, double ref) { return 1200.0 * std::log2 (f / ref); }

bool isOctaveError (double c)
{
    const double k = std::round (c / 1200.0);
    return k != 0.0 && std::abs (c - 1200.0 * k) <= 50.0;
}

double percentile (std::vector<double> v, double p)
{
    if (v.empty())
        return 0.0;
    std::sort (v.begin(), v.end());
    return v[(size_t) std::clamp ((int) std::lround (p * (double) (v.size() - 1)), 0, (int) v.size() - 1)];
}

vc::Register naturalRegister (double p5)
{
    if (p5 < vc::registerMinF0 (vc::Register::Media))
        return vc::Register::Grave;
    if (p5 < vc::registerMinF0 (vc::Register::Aguda))
        return vc::Register::Media;
    return vc::Register::Aguda;
}

//==============================================================================
struct F0Acc
{
    long long voiced = 0, hit = 0, chroma = 0, oct = 0, rec = 0, inVoiced = 0, inHit = 0, inOct = 0, unv = 0, fa = 0;
    double worstRpa = 100.0;
    std::string worstName;
};

void evalTrackF0 (const Track& tr, vc::Register reg, vc::PitchMethod m, F0Acc& acc, std::vector<vc::PitchFrame>* frames = nullptr,
                  int* hopOut = nullptr, int* windowOut = nullptr, float mpmK = 0.97f, float gate = 0.003f)
{
    vc::PitchTracker t;
    t.prepare (tr.sr, reg, m);
    t.setMpmThreshold (mpmK);
    t.setGate (gate);
    long long pos = 0, n = (long long) tr.x.size(), voiced = 0, hit = 0;
    while (pos < n)
    {
        const int c = (int) std::min<long long> (t.samplesUntilFrame(), n - pos);
        const bool fr = t.push (tr.x.data() + pos, c);
        pos += c;
        if (! fr)
            continue;
        const auto& f = t.frame();
        if (frames != nullptr)
            frames->push_back (f);
        const double sec = (double) f.centre / tr.sr;
        if (sec < 0.0)
            continue;
        const double g = tr.gt (sec);
        const bool boundary = (tr.gt (sec - 0.02) > 0.0) != (g > 0.0) || (tr.gt (sec + 0.02) > 0.0) != (g > 0.0);
        if (g > 0.0)
        {
            ++acc.voiced;
            ++voiced;
            acc.rec += f.voiced;
            const double e = f.f0 > 0.0f ? cents (f.f0, g) : 99999.0;
            const bool h = std::abs (e) <= 50.0;
            const bool o = isOctaveError (e);
            acc.hit += h;
            hit += h;
            acc.oct += o;
            acc.chroma += h || o;
            if (! boundary)
            {
                ++acc.inVoiced;
                acc.inHit += h;
                acc.inOct += o;
            }
        }
        else if (! boundary)
        {
            ++acc.unv;
            acc.fa += f.voiced;
        }
    }
    const double rpa = 100.0 * (double) hit / (double) std::max (1LL, voiced);
    if (rpa < acc.worstRpa)
    {
        acc.worstRpa = rpa;
        acc.worstName = tr.name;
    }
    if (hopOut != nullptr)
        *hopOut = t.hopSize();
    if (windowOut != nullptr)
        *windowOut = t.windowSize();
}

//==============================================================================
struct NoteAcc
{
    int flips = 0; // A → B → A en menos de 150 ms: la armonía daría un tirón
    int notes = 0, detected = 0, detectedTol = 0, spurious = 0, decisions = 0;
    std::vector<double> lat, latVoiced, latStable;
};

void evalTrackNotes (const Track& tr, const std::vector<vc::PitchFrame>& frames, int hop, int window, NoteAcc& acc, vc::NoteTracker::Params params = {})
{
    if (tr.notes.empty())
        return;
    vc::NoteTracker nt;
    nt.prepare (tr.sr / hop, params);
    std::vector<std::pair<double, int>> dec;
    int last = -2;
    for (const auto& f : frames)
    {
        nt.push (f);
        if (nt.note() != last)
        {
            dec.push_back ({ (double) (f.centre + window / 2) / tr.sr, nt.note() });
            last = nt.note();
        }
    }
    auto noteAt = [&] (double s)
    {
        int n = -1;
        for (const auto& d : dec)
        {
            if (d.first > s)
                break;
            n = d.second;
        }
        return n;
    };
    for (size_t i = 0; i < tr.notes.size(); ++i)
    {
        const Note& nn = tr.notes[i];
        const int midi = (int) std::lround (69.0 + 12.0 * std::log2 (nn.hz / 440.0));
        if (i > 0)
        {
            const Note& p = tr.notes[i - 1];
            const int pm = (int) std::lround (69.0 + 12.0 * std::log2 (p.hz / 440.0));
            if (pm == midi && nn.on - (p.on + p.dur) < 0.05)
                continue; // misma nota sin pausa: no es un cambio
        }
        ++acc.notes;
        double found = -1.0;
        bool tol = false;
        const double end = nn.on + nn.dur + 0.03;
        if (noteAt (nn.on) == midi)
            found = nn.on;
        for (const auto& d : dec)
        {
            if (d.first < nn.on || d.first > end)
                continue;
            if (found < 0.0 && d.second == midi)
                found = d.first;
            if (std::abs (d.second - midi) <= 1)
                tol = true;
        }
        if (found >= 0.0)
        {
            ++acc.detected;
            acc.lat.push_back ((found - nn.on) * 1000.0);
            // Referencias alternativas: inicio de la sonoridad anotada, y primer momento en que la F0 anotada queda a
            // menos de 50 cents de la nota (fin del ataque o de la subida de afinación).
            double voicedOn = -1.0, stableOn = -1.0;
            for (auto it = std::lower_bound (tr.t.begin(), tr.t.end(), nn.on - 0.05); it != tr.t.end() && *it <= nn.on + nn.dur; ++it)
            {
                const double g = tr.f0[(size_t) (it - tr.t.begin())];
                if (g <= 0.0)
                    continue;
                if (voicedOn < 0.0 && *it >= nn.on - 0.05)
                    voicedOn = *it;
                if (std::abs (69.0 + 12.0 * std::log2 (g / 440.0) - midi) <= 0.5)
                {
                    stableOn = *it;
                    break;
                }
            }
            if (voicedOn >= 0.0)
                acc.latVoiced.push_back ((found - std::max (voicedOn, nn.on)) * 1000.0);
            if (stableOn >= 0.0)
                acc.latStable.push_back ((found - stableOn) * 1000.0);
        }
        acc.detectedTol += found >= 0.0 || tol || std::abs (noteAt (nn.on) - midi) <= 1;
    }
    for (size_t i = 2; i < dec.size(); ++i)
        acc.flips += dec[i].second >= 0 && dec[i - 1].second >= 0 && dec[i].second == dec[i - 2].second && dec[i].first - dec[i - 1].first < 0.15;
    for (const auto& d : dec)
    {
        if (d.second < 0)
            continue;
        ++acc.decisions;
        bool ok = false;
        for (const auto& nn : tr.notes)
        {
            const int midi = (int) std::lround (69.0 + 12.0 * std::log2 (nn.hz / 440.0));
            if (std::abs (midi - d.second) <= 1 && d.first >= nn.on - 0.01 && d.first <= nn.on + nn.dur + 0.08)
                ok = true;
        }
        acc.spurious += ! ok;
    }
}

//==============================================================================
void cepstralEnvelope (const std::vector<float>& seg, int qc, std::vector<float>& envDb)
{
    thread_local vc::Fft fft;
    thread_local bool ready = false;
    constexpr int N = 4096;
    if (! ready)
    {
        fft.prepare (N);
        ready = true;
    }
    std::vector<vc::Cpx> b (N);
    for (int i = 0; i < N; ++i)
        b[(size_t) i] = { seg[(size_t) i] * (0.5f - 0.5f * std::cos ((float) (twoPi * i / (N - 1)))), 0.0f };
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
        envDb[(size_t) k] = b[(size_t) k].re * 8.685889638f;
}

/** Envolvente LPC (autocorrelación + Levinson) en dB sobre N/2 bins: segunda medida de formantes, independiente del
    cepstro que usa el corrector. */
void lpcEnvelope (const std::vector<float>& seg, int order, std::vector<float>& envDb)
{
    constexpr int N = 4096;
    thread_local vc::Fft fft;
    thread_local bool ready = false;
    if (! ready)
    {
        fft.prepare (N);
        ready = true;
    }
    std::vector<double> w (N), r ((size_t) order + 1, 0.0), a ((size_t) order + 1, 0.0), tmp ((size_t) order + 1);
    for (int i = 0; i < N; ++i)
        w[(size_t) i] = seg[(size_t) i] * (0.5 - 0.5 * std::cos (twoPi * i / (N - 1)));
    for (int l = 0; l <= order; ++l)
        for (int i = l; i < N; ++i)
            r[(size_t) l] += w[(size_t) i] * w[(size_t) i - (size_t) l];
    r[0] *= 1.0 + 1e-9;
    a[0] = 1.0;
    double err = r[0] + 1e-20;
    for (int i = 1; i <= order; ++i)
    {
        double acc = r[(size_t) i];
        for (int j = 1; j < i; ++j)
            acc += a[(size_t) j] * r[(size_t) (i - j)];
        const double k = -acc / err;
        tmp = a;
        for (int j = 1; j < i; ++j)
            a[(size_t) j] = tmp[(size_t) j] + k * tmp[(size_t) (i - j)];
        a[(size_t) i] = k;
        err *= (1.0 - k * k);
    }
    std::vector<vc::Cpx> b (N, { 0.0f, 0.0f });
    for (int i = 0; i <= order; ++i)
        b[(size_t) i].re = (float) a[(size_t) i];
    fft.transform (b.data(), false);
    envDb.resize (N / 2);
    for (int k = 0; k < N / 2; ++k)
        envDb[(size_t) k] = (float) (-10.0 * std::log10 (b[(size_t) k].re * b[(size_t) k].re + b[(size_t) k].im * b[(size_t) k].im + 1e-20));
}

double lsd (const std::vector<float>& a, const std::vector<float>& b, double sr)
{
    const int k0 = (int) (200.0 * 4096 / sr), k1 = (int) (4000.0 * 4096 / sr);
    double mean = 0.0, s = 0.0;
    for (int k = k0; k <= k1; ++k)
        mean += a[(size_t) k] - b[(size_t) k];
    mean /= (k1 - k0 + 1);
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

struct ShiftAcc
{
    std::vector<double> errs;
    long long gross = 0, outOfRange = 0, octDown = 0, octUp = 0, unvoicedOut = 0;
    double ein = 0, eout = 0, lsdP = 0, lsdR = 0;
    double lpcP = 0, lpcR = 0; // LSD con envolvente LPC
    double clar = 0; // claridad (pico NSDF) media de la salida en las tramas medidas: armonicidad
    long long clarN = 0;
    int segs = 0;
};

void runShift (const Track& tr, vc::PsolaShifter::MarkChoice ch, const float semis[4], std::vector<float> (&out)[4], int& delay)
{
    vc::PsolaShifter ps;
    ps.prepare (tr.sr, tr.reg, ch);
    for (int v = 0; v < 4; ++v)
        ps.setVoice (v, true, semis[v]);
    delay = ps.latencySamples();
    for (auto& o : out)
        o.assign (tr.x.size(), 0.0f);
    for (size_t pos = 0; pos < tr.x.size(); pos += 128)
    {
        const int n = (int) std::min<size_t> (128, tr.x.size() - pos);
        float* outs[4] = { out[0].data() + pos, out[1].data() + pos, out[2].data() + pos, out[3].data() + pos };
        ps.process (tr.x.data() + pos, outs, n);
    }
}

void evalShift (const Track& tr, const std::vector<float>& y, float semis, int delay, ShiftAcc& acc)
{
    const double ratio = std::pow (2.0, semis / 12.0);
    const double sr = tr.sr;
    vc::PitchTracker ref;
    ref.prepare (sr, 38.0f, vc::PitchMethod::Voted, 2300.0f);
    const double halfW = ref.windowSize() / 2.0 / sr;
    const long long n = (long long) y.size();
    long long pos = 0;
    while (pos < n)
    {
        const int c = (int) std::min<long long> (ref.samplesUntilFrame(), n - pos);
        const bool fr = ref.push (y.data() + pos, c);
        pos += c;
        if (! fr)
            continue;
        const double ti = (double) (ref.frame().centre - delay) / sr;
        if (! tr.voicedOver (ti - halfW, ti + halfW))
            continue;
        const double expected = tr.meanCentsOver (ti - halfW, ti + halfW) + 100.0 * semis;
        if (440.0 * std::pow (2.0, expected / 1200.0) > 1100.0)
        {
            ++acc.outOfRange;
            continue;
        }
        const auto& f = ref.frame();
        acc.clar += f.clarity;
        ++acc.clarN;
        const double e = f.voiced && f.f0 > 0.0f ? cents (f.f0, 440.0) - expected : 99999.0;
        acc.errs.push_back (std::abs (e));
        acc.gross += std::abs (e) > 50.0;
        if (e > 50000.0)
            ++acc.unvoicedOut;
        else if (std::abs (e + 1200.0) < 100.0)
            ++acc.octDown;
        else if (std::abs (e - 1200.0) < 100.0)
            ++acc.octUp;
    }
    for (long long i = 0; i + delay < n; i += 4)
        if (tr.gt ((double) i / sr) > 0.0)
        {
            acc.ein += (double) tr.x[(size_t) i] * tr.x[(size_t) i];
            acc.eout += (double) y[(size_t) (i + delay)] * y[(size_t) (i + delay)];
        }

    // Formantes en hasta 3 tramos sonoros largos.
    constexpr int N = 4096;
    const double need = (N * std::max (1.0, ratio) + 0.04 * sr) / sr;
    std::vector<std::pair<double, double>> runs;
    double start = -1.0;
    for (size_t i = 0; i < tr.t.size(); ++i)
    {
        const bool v = tr.f0[i] > 0.0;
        if (v && start < 0.0)
            start = tr.t[i];
        if ((! v || i + 1 == tr.t.size()) && start >= 0.0)
        {
            if (tr.t[i] - start >= need)
                runs.push_back ({ start, tr.t[i] });
            start = -1.0;
        }
    }
    std::sort (runs.begin(), runs.end(), [] (auto& a, auto& b) { return a.second - a.first > b.second - b.first; });
    std::vector<float> si (N), so (N), sres (N), ei, eo, er;
    int used = 0;
    for (const auto& r : runs)
    {
        if (used >= 3)
            break;
        const double mid = 0.5 * (r.first + r.second);
        const double f0 = tr.gt (mid);
        if (f0 <= 0.0 || f0 > 420.0 || f0 * ratio > 420.0)
            continue;
        const long long c = (long long) (mid * sr);
        if (c - N < 0 || c + delay + N >= n)
            continue;
        const int qc = (int) (0.5 * std::min (sr / f0, sr / (f0 * ratio)));
        if (qc < 8)
            continue;
        for (int i = 0; i < N; ++i)
        {
            si[(size_t) i] = tr.x[(size_t) (c - N / 2 + i)];
            so[(size_t) i] = y[(size_t) (c + delay - N / 2 + i)];
            sres[(size_t) i] = interp (tr.x, (double) c + (i - N / 2) * ratio);
        }
        cepstralEnvelope (si, qc, ei);
        cepstralEnvelope (so, qc, eo);
        cepstralEnvelope (sres, qc, er);
        acc.lsdP += lsd (ei, eo, sr);
        acc.lsdR += lsd (ei, er, sr);
        const int order = std::clamp ((int) (sr / 2000.0) + 4, 10, 30);
        lpcEnvelope (si, order, ei);
        lpcEnvelope (so, order, eo);
        lpcEnvelope (sres, order, er);
        acc.lpcP += lsd (ei, eo, sr);
        acc.lpcR += lsd (ei, er, sr);
        ++acc.segs;
        ++used;
    }
}


//==============================================================================
// PoC-4: shifter STUDIO (Signalsmith Stretch) frente a PSOLA, con saltos de hasta una octava.
struct HqConfig
{
    const char* name;
    bool psola;
    vc::HqShifter::Quality q;
    vc::HqShifter::Formants f;
    bool level;
};

using HQ = vc::HqShifter;
const HqConfig kHq[] = {
    { "PSOLA (Nearest)", true, HQ::Quality::Default, HQ::Formants::Off, false },
    { "Signalsmith sin formantes", false, HQ::Quality::Default, HQ::Formants::Off, false },
    { "Signalsmith + formantes", false, HQ::Quality::Default, HQ::Formants::Compensate, false },
    { "Signalsmith + formantes guiados por F0", false, HQ::Quality::Default, HQ::Formants::CompensateWithF0, false },
    { "Signalsmith + formantes guiados + nivel", false, HQ::Quality::Default, HQ::Formants::CompensateWithF0, true },
    { "Signalsmith corto (80 ms) + guiados + nivel", false, HQ::Quality::Short, HQ::Formants::CompensateWithF0, true },
    { "Signalsmith barato + guiados + nivel", false, HQ::Quality::Cheaper, HQ::Formants::CompensateWithF0, true },
};
constexpr int kHqChosen = 4;

/** Procesa una pista con 4 voces. Devuelve el retardo que hay que compensar (latencia declarada). */
int runAny (const HqConfig& c, const Track& tr, const float semis[4], std::vector<float> (&out)[4], size_t maxLen = 0)
{
    const size_t len = maxLen > 0 ? std::min (maxLen, tr.x.size()) : tr.x.size();
    for (auto& o : out)
        o.assign (len, 0.0f);
    if (c.psola)
    {
        vc::PsolaShifter ps;
        ps.prepare (tr.sr, tr.reg, vc::PsolaShifter::MarkChoice::Nearest);
        for (int v = 0; v < 4; ++v)
            ps.setVoice (v, true, semis[v]);
        for (size_t pos = 0; pos < len; pos += 128)
        {
            const int n = (int) std::min<size_t> (128, len - pos);
            float* outs[4] = { out[0].data() + pos, out[1].data() + pos, out[2].data() + pos, out[3].data() + pos };
            ps.process (tr.x.data() + pos, outs, n);
        }
        return ps.latencySamples();
    }
    vc::HqShifter hq;
    hq.prepare (tr.sr, c.q, c.f, c.level);
    for (int v = 0; v < 4; ++v)
        hq.setVoice (v, true, semis[v]);
    vc::PitchTracker pt; // F0 causal de la lead para guiar los formantes
    pt.prepare (tr.sr, tr.reg, vc::PitchMethod::Voted);
    for (size_t pos = 0; pos < len; pos += 128)
    {
        const int n = (int) std::min<size_t> (128, len - pos);
        int done = 0;
        while (done < n)
        {
            const int k = std::min (n - done, pt.samplesUntilFrame());
            if (pt.push (tr.x.data() + pos + done, k) && pt.frame().voiced)
                hq.setF0Hint (pt.frame().f0);
            done += k;
        }
        float* outs[4] = { out[0].data() + pos, out[1].data() + pos, out[2].data() + pos, out[3].data() + pos };
        hq.process (tr.x.data() + pos, outs, n);
    }
    return hq.latencySamples();
}

/** Retardo real (correlación cruzada con la entrada, desplazamiento 0). */
int measuredDelay (const HqConfig& c, const Track& tr)
{
    const float zero[4] = { 0, 0, 0, 0 };
    std::vector<float> out[4];
    const size_t len = std::min (tr.x.size(), (size_t) (8.0 * tr.sr));
    runAny (c, tr, zero, out, len);
    int best = 0;
    double bestC = -1e30;
    for (int lag = 0; lag < 12000 && (size_t) lag < len / 2; ++lag)
    {
        double s = 0.0;
        for (size_t i = 0; i + (size_t) lag < len; i += 2)
            s += (double) tr.x[i] * out[0][i + (size_t) lag];
        if (s > bestC)
        {
            bestC = s;
            best = lag;
        }
    }
    return best;
}

void runHq (const std::vector<Track>& tracks, const std::string& label, const std::string& audioDir)
{
    const float setA[4] = { 4.0f, 7.0f, 12.0f, -5.0f }, setB[4] = { -7.0f, -12.0f, -3.0f, 9.0f };
    const int nCfg = (int) std::size (kHq);
    std::vector<std::array<ShiftAcc, 8>> acc ((size_t) nCfg);
    ShiftAcc base;
    for (const auto& tr : tracks)
        evalShift (tr, tr.x, 0.0f, 0, base);
    {
        std::vector<std::thread> pool;
        for (int c = 0; c < nCfg; ++c)
            pool.emplace_back ([&, c] {
                for (const auto& tr : tracks)
                {
                    std::vector<float> A[4], B[4];
                    const int dA = runAny (kHq[c], tr, setA, A);
                    const int dB = runAny (kHq[c], tr, setB, B);
                    for (int s = 0; s < 8; ++s)
                        evalShift (tr, s < 4 ? A[s] : B[s - 4], s < 4 ? setA[s] : setB[s - 4], s < 4 ? dA : dB, acc[(size_t) c][(size_t) s]);
                }
            });
        for (auto& th : pool)
            th.join();
    }
    std::printf ("## PoC-4: shifter STUDIO frente a PSOLA (registro natural)\n\n");
    long long bw = 0;
    for (double e : base.errs)
        bw += e <= 20.0;
    std::printf ("Suelo del medidor (entrada sin desplazar): error mediano %.1f c, ≤ 20 c %.1f %%, > 50 c %.1f %%, claridad %.3f.\n\n",
                 percentile (base.errs, 0.5), 100.0 * (double) bw / (double) std::max<size_t> (1, base.errs.size()),
                 100.0 * (double) base.gross / (double) std::max<size_t> (1, base.errs.size()), base.clar / (double) std::max (1LL, base.clarN));
    std::printf ("| Método | Intervalo | Error mediano | ≤ 20 c | > 50 c | Nivel | LSD cepstral | LSD LPC | LSD LPC remuestreo | Claridad (armonicidad) | > 50 c: 8ª abajo / 8ª arriba / sin F0 |\n|---|---|---|---|---|---|---|---|---|---|---|\n");
    const int order[8] = { 6, 0, 3, 1, 4, 7, 2, 5 }; // -3, +4, -5, +7, -7, +9, +12, -12
    for (int c = 0; c < nCfg; ++c)
        for (int oi = 0; oi < 8; ++oi)
        {
            const int s = order[oi];
            const auto& a = acc[(size_t) c][(size_t) s];
            long long w20 = 0;
            for (double e : a.errs)
                w20 += e <= 20.0;
            std::printf ("| %s | %+g | %.1f c | %.1f %% | %.1f %% | %+.1f dB | %.2f dB | %.2f dB | %.2f dB | %.3f | %lld / %lld / %lld |\n", kHq[c].name, s < 4 ? setA[s] : setB[s - 4],
                         percentile (a.errs, 0.5), 100.0 * (double) w20 / (double) std::max<size_t> (1, a.errs.size()),
                         100.0 * (double) a.gross / (double) std::max<size_t> (1, a.errs.size()), 10.0 * std::log10 ((a.eout + 1e-20) / (a.ein + 1e-20)),
                         a.segs ? a.lsdP / a.segs : 0.0, a.segs ? a.lpcP / a.segs : 0.0, a.segs ? a.lpcR / a.segs : 0.0, a.clar / (double) std::max (1LL, a.clarN), a.octDown, a.octUp, a.unvoicedOut);
        }

    // Latencia (declarada y medida) y CPU de 4 voces, en un hilo.
    std::printf ("\n| Método | Latencia declarada | Latencia medida | CPU 4 voces (%% de un núcleo) |\n|---|---|---|---|\n");
    const Track& tr0 = tracks[0];
    for (int c = 0; c < nCfg; ++c)
    {
        std::vector<float> out[4];
        const size_t len = std::min (tr0.x.size(), (size_t) (20.0 * tr0.sr));
        const auto t0 = std::chrono::steady_clock::now();
        const int decl = runAny (kHq[c], tr0, setA, out, len);
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        const int meas = measuredDelay (kHq[c], tr0);
        std::printf ("| %s | %d muestras (%.1f ms) | %d muestras (%.1f ms) | %.1f %% |\n", kHq[c].name, decl, 1000.0 * decl / tr0.sr, meas,
                     1000.0 * meas / tr0.sr, 100.0 * secs / ((double) len / tr0.sr));
    }

    // Escucha: PSOLA frente a Signalsmith guiado, en saltos de 5ª y 8ª.
    std::vector<size_t> ord (tracks.size());
    for (size_t i = 0; i < ord.size(); ++i)
        ord[i] = i;
    std::sort (ord.begin(), ord.end(), [&] (size_t a, size_t b) { return tracks[a].medianF0 < tracks[b].medianF0; });
    const size_t pick[3] = { ord.front(), ord[ord.size() / 2], ord.back() };
    const char* tag[3] = { "grave", "media", "aguda" };
    const float L[4] = { 7.0f, 12.0f, -7.0f, -12.0f };
    for (int p = 0; p < 3; ++p)
    {
        const auto& tr = tracks[pick[p]];
        const size_t len = std::min (tr.x.size(), (size_t) (10.0 * tr.sr));
        std::vector<float> ps[4], hq[4];
        const int dP = runAny (kHq[0], tr, L, ps, len + 8192);
        const int dH = runAny (kHq[kHqChosen], tr, L, hq, len + 8192);
        std::vector<float> all;
        auto add = [&] (const std::vector<float>& v, int d) {
            for (size_t i = 0; i < len; ++i)
                all.push_back ((size_t) d + i < v.size() ? v[(size_t) d + i] : 0.0f);
            all.insert (all.end(), (size_t) (0.6 * tr.sr), 0.0f);
        };
        add (tr.x, 0);
        for (int k = 0; k < 4; ++k)
        {
            add (ps[k], dP);
            add (hq[k], dH);
        }
        const std::string path = audioDir + "/PoC4_" + label + "_" + tag[p] + "_" + tr.name + ".wav";
        poc::writeWav (path, all, 1, (int) tr.sr);
        std::printf ("\nEscucha (%s, F0 mediana %.0f Hz): `%s`", tag[p], tr.medianF0, path.c_str());
    }
    std::printf ("\nOrden: original; y para +7, +12, -7 y -12: PSOLA y luego Signalsmith con formantes guiados y nivel (10 s cada uno).\n");
}

//==============================================================================
/** Etapa 5: ajustes del seguidor de notas con la misma F0 (KI-006). */
void runNotes (const std::vector<Track>& tracks)
{
    struct Pre { std::vector<vc::PitchFrame> frames; int hop = 0, window = 0; };
    std::vector<Pre> pre (tracks.size());
    std::atomic<size_t> next { 0 };
    std::vector<std::thread> pool;
    for (int w = 0; w < 6; ++w)
        pool.emplace_back ([&] {
            for (size_t i; (i = next++) < tracks.size();)
            {
                F0Acc dummy;
                evalTrackF0 (tracks[i], tracks[i].reg, vc::PitchMethod::Voted, dummy, &pre[i].frames, &pre[i].hop, &pre[i].window);
            }
        });
    for (auto& t : pool)
        t.join();
    std::printf ("| Histéresis | Ventana | Exactas | Decisiones | Sin nota | Tirones | Desde ±50 c: mediana | p75 | p90 | Desde el inicio: mediana | p90 |\n|---|---|---|---|---|---|---|---|---|---|---|\n");
    for (float window : { 25.0f, 35.0f })
        for (float h : { 0.0f, 0.1f, 0.2f, 0.3f, 0.4f })
        {
            vc::NoteTracker::Params p;
            p.hysteresis = h;
            p.minDurationMs = window;
            NoteAcc a;
            for (size_t i = 0; i < tracks.size(); ++i)
                evalTrackNotes (tracks[i], pre[i].frames, pre[i].hop, pre[i].window, a, p);
            std::printf ("| %.1f | %.0f ms | %.1f %% | %d | %.1f %% | %d | %.0f | %.0f | %.0f ms | %.0f | %.0f ms |\n", h, window,
                         100.0 * a.detected / std::max (1, a.notes), a.decisions, 100.0 * a.spurious / std::max (1, a.decisions), a.flips,
                         percentile (a.latStable, 0.5), percentile (a.latStable, 0.75), percentile (a.latStable, 0.9), percentile (a.lat, 0.5), percentile (a.lat, 0.9));
        }
}

/** Etapa 5: variantes de grano de PSOLA LIVE sobre los primeros 20 s de cada pista. */
struct LabConfig { const char* name; float align, narrow; };

void runLabConfig (const LabConfig& c, const Track& tr, const float semis[4], std::vector<float> (&out)[4], int& delay)
{
    vc::PsolaShifter ps;
    ps.prepare (tr.sr, tr.reg, vc::PsolaShifter::MarkChoice::Nearest);
    ps.setGrainOptions (c.align, c.narrow);
    for (int v = 0; v < 4; ++v)
        ps.setVoice (v, true, semis[v]);
    delay = ps.latencySamples();
    for (auto& o : out)
        o.assign (tr.x.size(), 0.0f);
    for (size_t pos = 0; pos < tr.x.size(); pos += 128)
    {
        const int n = (int) std::min<size_t> (128, tr.x.size() - pos);
        float* outs[4] = { out[0].data() + pos, out[1].data() + pos, out[2].data() + pos, out[3].data() + pos };
        ps.process (tr.x.data() + pos, outs, n);
    }
}

void runLab (std::vector<Track> tracks)
{
    static const LabConfig cfg[] = { { "PoC-3", 0.0f, 0.0f }, { "Etapa 5", 0.1f, 0.6f } };
    // Como mucho 14 pistas repartidas por tesitura y 10 s de cada una: ~1 min.
    std::sort (tracks.begin(), tracks.end(), [] (auto& a, auto& b) { return a.medianF0 < b.medianF0; });
    std::vector<Track> pick;
    const size_t want = std::min<size_t> (14, tracks.size());
    for (size_t i = 0; i < want; ++i)
        pick.push_back (tracks[i * tracks.size() / want]);
    for (auto& tr : pick)
        tr.x.resize (std::min (tr.x.size(), (size_t) (10.0 * tr.sr)));
    const float sets[2][4] = { { 4.0f, 7.0f, 12.0f, 3.0f }, { -3.0f, -5.0f, -7.0f, -12.0f } };
    const int order[8] = { 7, 6, 5, 4, 3, 0, 1, 2 };
    const int nCfg = (int) std::size (cfg);
    std::vector<std::array<ShiftAcc, 8>> acc ((size_t) nCfg);
    std::vector<std::thread> pool;
    for (int c = 0; c < nCfg; ++c)
        for (int k = 0; k < 2; ++k)
            pool.emplace_back ([&, c, k] {
                for (const auto& tr : pick)
                {
                    std::vector<float> out[4];
                    int delay = 0;
                    runLabConfig (cfg[c], tr, sets[k], out, delay);
                    for (int v = 0; v < 4; ++v)
                        evalShift (tr, out[v], sets[k][v], delay, acc[(size_t) c][(size_t) (k * 4 + v)]);
                }
            });
    for (auto& t : pool)
        t.join();
    std::printf ("| Variante | Intervalo | Error mediano | > 50 c | 8ª abajo | Nivel | LSD LPC | Claridad |\n|---|---|---|---|---|---|---|---|\n");
    for (int c = 0; c < nCfg; ++c)
        for (int s : order)
        {
            const auto& a = acc[(size_t) c][(size_t) s];
            const double n = (double) std::max<size_t> (1, a.errs.size());
            std::printf ("| %s | %+g | %.1f c | %.1f %% | %.1f %% | %+.1f dB | %.2f dB | %.3f |\n", cfg[c].name, sets[s / 4][s % 4], percentile (a.errs, 0.5),
                         100.0 * (double) a.gross / n, 100.0 * (double) a.octDown / n, 10.0 * std::log10 ((a.eout + 1e-20) / (a.ein + 1e-20)),
                         a.segs ? a.lpcP / a.segs : 0.0, a.clar / (double) std::max (1LL, a.clarN));
        }
}

/** Tonalidad que mejor encaja con las notas anotadas. */
vc::harmony::Scale bestKey (const Track& tr)
{
    // Tonalidad: la mayor o menor con más tiempo cantado dentro, a igualdad la que más canta su tónica y su 5ª.
    std::array<double, 12> pc {};
    for (double f : tr.f0)
        if (f > 0.0) pc[(size_t) ((((int) std::lround (69.0 + 12.0 * std::log2 (f / 440.0))) % 12 + 12) % 12)] += 1.0;
    vc::harmony::Scale key;
    double best = -1.0;
    for (int k = 0; k < 24; ++k)
    {
        const auto s = k < 12 ? vc::harmony::Scale::major (k) : vc::harmony::Scale::naturalMinor (k - 12);
        double score = 0.3 * pc[(size_t) (k % 12)] + 0.15 * pc[(size_t) ((k + 7) % 12)];
        for (int c = 0; c < 12; ++c) if (s.contains (c)) score += pc[(size_t) c];
        if (score > best) { best = score; key = s; }
    }
    return key;
}

//==============================================================================
// KI-018: ¿es la latencia lo que limita el sonido de LIVE? El mismo PSOLA con más adelanto, y el HQ con bloques cortos.
struct TrioConfig { const char* name; double totalMs; HQ::Quality q; }; // totalMs < 0 = HQ; 0 = LIVE tal cual

const TrioConfig kLive { "LIVE", 0.0, HQ::Quality::Short };
const TrioConfig kHq80 { "HQ 80 ms", -1.0, HQ::Quality::Short };

int lookaheadFor (const TrioConfig& c, const Track& tr)
{
    vc::PsolaShifter ps;
    ps.prepare (tr.sr, tr.reg);
    return c.totalMs > 0.0 ? std::max (0, (int) (c.totalMs * 0.001 * tr.sr) - ps.latencySamples()) : 0;
}

/** Cuatro voces con los modos dados. El HQ recibe en cada trama las mismas transposiciones que decide el motor LIVE, y la
    misma atenuación de consonantes (25 %), alineada con su latencia. */
int runTrio (const TrioConfig& c, const Track& tr, const std::array<vc::VoiceSetup, 4>& setup, const vc::harmony::Scale& key,
             std::vector<float> (&out)[4])
{
    const size_t len = tr.x.size();
    vc::LiveEngine e;
    e.prepare (tr.sr, tr.reg, lookaheadFor (c, tr));
    e.setScale (key);
    e.setGate (0.00316f);
    for (int v = 0; v < 4; ++v) e.setVoice (v, setup[(size_t) v]);
    for (auto& o : out) o.assign (len, 0.0f);
    if (c.totalMs >= 0.0)
    {
        float* outs[4] = { out[0].data(), out[1].data(), out[2].data(), out[3].data() };
        e.process (tr.x.data(), outs, (int) len);
        return e.latencySamples();
    }
    vc::HqShifter hq;
    hq.prepare (tr.sr, c.q);
    vc::PitchTracker pt;
    pt.prepare (tr.sr, tr.reg, vc::PitchMethod::Voted);
    const int hop = pt.hopSize(), half = pt.windowSize() / 2, lat = hq.latencySamples();
    std::vector<float> scratch ((size_t) hop), voiced (len, 0.25f);
    float* trash[4] = { scratch.data(), scratch.data(), scratch.data(), scratch.data() };
    for (size_t pos = 0; pos < len; pos += (size_t) hop)
    {
        const int n = (int) std::min<size_t> ((size_t) hop, len - pos);
        for (int v = 0; v < 4; ++v) hq.setVoice (v, true, e.voiceShift (v));
        float* outs[4] = { out[0].data() + pos, out[1].data() + pos, out[2].data() + pos, out[3].data() + pos };
        hq.process (tr.x.data() + pos, outs, n);
        e.process (tr.x.data() + pos, trash, n);
        if (e.pitch().voiced)
        {
            hq.setF0Hint (e.pitch().f0);
            const long long at = (long long) pos + n - half;
            for (long long i = std::max (0LL, at - hop / 2); i < std::min ((long long) len, at + hop / 2 + 1); ++i) voiced[(size_t) i] = 1.0f;
        }
    }
    float g = 0.25f;
    const float k = (float) std::exp (-1.0 / (0.004 * tr.sr));
    for (size_t i = (size_t) lat; i < len; ++i)
    {
        g = k * g + (1.0f - k) * voiced[i - (size_t) lat];
        for (auto& o : out) o[i] *= g;
    }
    return lat;
}

void runTrioLab (std::vector<Track> tracks)
{
    static const TrioConfig cfg[] = { kLive, { "PSOLA 15 ms", 15.0, HQ::Quality::Short }, { "PSOLA 25 ms", 25.0, HQ::Quality::Short },
                                      { "PSOLA 35 ms", 35.0, HQ::Quality::Short }, { "HQ 30 ms", -1.0, HQ::Quality::Tiny },
                                      { "HQ 45 ms", -1.0, HQ::Quality::Mid }, kHq80 };
    std::sort (tracks.begin(), tracks.end(), [] (auto& a, auto& b) { return a.medianF0 < b.medianF0; });
    std::vector<Track> pick;
    const size_t want = std::min<size_t> (10, tracks.size());
    for (size_t i = 0; i < want; ++i) pick.push_back (tracks[i * tracks.size() / want]);
    for (auto& tr : pick) tr.x.resize (std::min (tr.x.size(), (size_t) (10.0 * tr.sr)));
    constexpr int nCfg = (int) std::size (cfg);
    const int semis[4] = { 4, 7, -5, -12 };
    std::array<vc::VoiceSetup, 4> setup;
    for (int v = 0; v < 4; ++v) setup[(size_t) v] = { vc::VoiceMode::Fixed, semis[v], 0 };
    std::array<std::array<ShiftAcc, 4>, nCfg> acc;
    std::array<std::vector<double>, nCfg> onset;
    std::array<double, nCfg> ms {};
    std::atomic<int> next { 0 };
    std::vector<std::thread> pool;
    for (int th = 0; th < 4; ++th) // el PC está compartido
        pool.emplace_back ([&] {
            for (int c; (c = next++) < nCfg;)
                for (const auto& tr : pick)
                {
                    std::vector<float> out[4];
                    const int delay = runTrio (cfg[c], tr, setup, {}, out);
                    ms[(size_t) c] = std::max (ms[(size_t) c], 1000.0 * delay / tr.sr);
                    for (int v = 0; v < 4; ++v) evalShift (tr, out[v], (float) semis[v], delay, acc[(size_t) c][(size_t) v]);
                    // Entradas: nivel de los primeros 40 ms de cada tramo sonoro frente a la lead, respecto al resto del tramo.
                    for (size_t i = 1; i + 1 < tr.t.size(); ++i)
                    {
                        if (tr.f0[i] <= 0.0 || tr.f0[i - 1] > 0.0 || ! tr.voicedOver (tr.t[i], tr.t[i] + 0.25)) continue;
                        auto level = [&] (double a, double b) {
                            double in = 1e-9, o = 1e-9;
                            for (size_t s = (size_t) (a * tr.sr); s < (size_t) (b * tr.sr) && s + (size_t) delay < tr.x.size(); ++s)
                            {
                                in += (double) tr.x[s] * tr.x[s];
                                o += (double) out[0][s + (size_t) delay] * out[0][s + (size_t) delay];
                            }
                            return 10.0 * std::log10 (o / in);
                        };
                        if (tr.t[i] + 0.25 < (double) (tr.x.size() - (size_t) delay) / tr.sr)
                            onset[(size_t) c].push_back (level (tr.t[i], tr.t[i] + 0.04) - level (tr.t[i] + 0.08, tr.t[i] + 0.25));
                    }
                }
        });
    for (auto& t : pool) t.join();
    std::printf ("| Variante | Latencia máx. | Intervalo | Error mediano | > 50 c | LSD LPC | Claridad | Nivel de las entradas (mediana) |\n|---|---|---|---|---|---|---|---|\n");
    for (int c = 0; c < nCfg; ++c)
        for (int v = 0; v < 4; ++v)
        {
            const auto& a = acc[(size_t) c][(size_t) v];
            std::printf ("| %s | %.1f ms | %+d | %.1f c | %.1f %% | %.2f dB | %.3f | %+.1f dB |\n", cfg[c].name, ms[(size_t) c], semis[v], percentile (a.errs, 0.5),
                         100.0 * (double) a.gross / (double) std::max<size_t> (1, a.errs.size()), a.segs ? a.lpcP / a.segs : 0.0,
                         a.clar / (double) std::max (1LL, a.clarN), onset[(size_t) c].empty() ? 0.0 : percentile (onset[(size_t) c], 0.5));
        }
}

//==============================================================================
// KI-018, «robótico o metálico»: ¿se vuelve periódico el ruido de la voz (aire, roce) al transponer?
struct BenchPass
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    static BenchPass pass (double sr, double fc, bool high)
    {
        const double w = twoPi * fc / sr, c = std::cos (w), al = std::sin (w) * 0.70710678, a0 = 1.0 + al;
        BenchPass q;
        q.b0 = q.b2 = (high ? 1.0 + c : 1.0 - c) * 0.5 / a0;
        q.b1 = (high ? -(1.0 + c) : 1.0 - c) / a0;
        q.a1 = -2.0 * c / a0;
        q.a2 = (1.0 - al) / a0;
        return q;
    }
    float operator() (float x)
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return (float) y;
    }
};

/** Linkwitz-Riley de 4º orden: dos Butterworth en serie. La suma de grave y agudo es plana. */
std::vector<float> lr4 (const std::vector<float>& x, double sr, double fc, bool high)
{
    auto a = BenchPass::pass (sr, fc, high), b = a;
    std::vector<float> y (x.size());
    for (size_t i = 0; i < x.size(); ++i) y[i] = b (a (x[i]));
    return y;
}

constexpr double kBands[][2] = { { 1500, 3000 }, { 3000, 5000 }, { 5000, 8000 }, { 8000, 12000 } };

/** Parecido de cada banda consigo misma un periodo después (1 = zumbido perfecto, 0 = ruido), mediana de las tramas sonoras. */
std::array<double, 4> periodicity (const Track& tr, const std::vector<float>& y, double ratio, int delay)
{
    std::array<double, 4> res {};
    for (int b = 0; b < 4; ++b)
    {
        const auto z = lr4 (lr4 (y, tr.sr, kBands[b][0], true), tr.sr, kBands[b][1], false);
        std::vector<double> all;
        const int W = (int) (0.03 * tr.sr);
        for (double t = 0.1; (t + 0.1) * tr.sr + delay < (double) y.size(); t += 0.02)
        {
            if (! tr.voicedOver (t - 0.05, t + 0.08)) continue;
            const double T = tr.sr / (tr.gt (t + 0.02) * ratio);
            const size_t s = (size_t) (t * tr.sr) + (size_t) delay;
            double best = 0.0;
            for (int lag = (int) (T * 0.98); lag <= (int) (T * 1.02) + 1; ++lag)
            {
                double xy = 0, xx = 1e-12, yy = 1e-12;
                for (int i = 0; i < W; ++i)
                {
                    const double p = z[s + (size_t) i], q = z[s + (size_t) (i + lag)];
                    xy += p * q; xx += p * p; yy += q * q;
                }
                best = std::max (best, xy / std::sqrt (xx * yy));
            }
            all.push_back (best);
        }
        res[(size_t) b] = all.empty() ? 0.0 : percentile (all, 0.5);
    }
    return res;
}

void runMetal (std::vector<Track> tracks)
{
    std::sort (tracks.begin(), tracks.end(), [] (auto& a, auto& b) { return a.medianF0 < b.medianF0; });
    const size_t want = std::min<size_t> (8, tracks.size());
    const int semis[4] = { 4, 7, -5, -12 };
    std::array<vc::VoiceSetup, 4> setup;
    for (int v = 0; v < 4; ++v) setup[(size_t) v] = { vc::VoiceMode::Fixed, semis[v], 0 };
    std::vector<std::array<std::array<double, 4>, 9>> rows (want);
    std::atomic<size_t> next { 0 };
    std::vector<std::thread> pool;
    for (int th = 0; th < 3; ++th)
        pool.emplace_back ([&] {
            for (size_t k; (k = next++) < want;)
            {
                Track tr = tracks[k * tracks.size() / want];
                tr.x.resize (std::min (tr.x.size(), (size_t) (10.0 * tr.sr)));
                rows[k][0] = periodicity (tr, tr.x, 1.0, 0);
                int r = 1;
                for (const auto& c : { kLive, kHq80 })
                {
                    std::vector<float> out[4];
                    const int d = runTrio (c, tr, setup, {}, out);
                    for (int v = 0; v < 4; ++v) rows[k][(size_t) r++] = periodicity (tr, out[v], std::pow (2.0, semis[v] / 12.0), d);
                }
            }
        });
    for (auto& t : pool) t.join();
    std::printf ("| Señal | 1,5-3 kHz | 3-5 kHz | 5-8 kHz | 8-12 kHz |\n|---|---|---|---|---|\n");
    for (int r = 0; r < 9; ++r)
    {
        if (r == 0) std::printf ("| Original |");
        else std::printf ("| %s %+d |", r < 5 ? "LIVE" : "HQ", semis[(r - 1) % 4]);
        for (size_t b = 0; b < 4; ++b)
        {
            double s = 0;
            for (auto& x : rows) s += x[(size_t) r][b];
            std::printf (" %.2f |", s / (double) want);
        }
        std::printf ("\n");
    }
}

/** KI-018: cortes de nivel por cambios sonoro/sordo del detector dentro de tramos anotados como sonoros. */
void runCuts (const std::vector<Track>& tracks)
{
    double voicedS = 0, lostS = 0, edgeS = 0, shiftJumps = 0;
    int cuts = 0;
    for (const auto& tr : tracks)
    {
        vc::LiveEngine e;
        e.prepare (tr.sr, tr.reg);
        e.setGate (0.00316f);
        e.setScale (bestKey (tr));
        e.setVoice (1, { vc::VoiceMode::Diatonic, 0, 2 });
        vc::PitchTracker pt;
        pt.prepare (tr.sr, tr.reg, vc::PitchMethod::Voted);
        const int hop = pt.hopSize();
        const size_t len = std::min (tr.x.size(), (size_t) (20.0 * tr.sr));
        std::vector<float> scratch ((size_t) hop);
        float* o[4] = { scratch.data(), scratch.data(), scratch.data(), scratch.data() };
        bool was = false;
        int note = -1;
        for (size_t pos = 0; pos + (size_t) hop <= len; pos += (size_t) hop)
        {
            e.process (tr.x.data() + pos, o, hop);
            // Instante de audio al que se aplica la decisión: lo que está saliendo ahora.
            const double t = ((double) (pos + (size_t) hop) - e.latencySamples()) / tr.sr;
            const bool v = e.pitch().voiced;
            if (tr.gt (t) > 0.0)
            {
                voicedS += hop / tr.sr;
                if (! v) (tr.voicedOver (t - 0.05, t + 0.05) ? lostS : edgeS) += hop / tr.sr;
                if (was && ! v && tr.voicedOver (t - 0.05, t + 0.05)) ++cuts;
                const int target = (int) std::lround (e.voiceShift (1));
                if (v && note >= 0 && target != note) ++shiftJumps;
                note = target;
            }
            else note = -1;
            was = v;
        }
    }
    std::printf ("| Tiempo sonoro | Atenuado en mitad de la nota | Atenuado en los bordes | Cortes en mitad de la nota | Cambios de intervalo |\n|---|---|---|---|---|\n"
                 "| %.0f s | %.1f %% | %.1f %% | %.2f por segundo | %.2f por segundo |\n", voicedS, 100 * lostS / voicedS, 100 * edgeS / voicedS, cuts / voicedS, shiftJumps / voicedS);
}

const vc::LiveEngine::RunParams kRuns {};

/** KI-018, melismas: notas anotadas de menos de 250 ms ligadas a otra. Compara el intervalo que suena con el diatónico de la
    nota anotada, y cuenta los golpes: la armonía se mueve más de 0,7 semitonos en 20 ms y la lead menos de 0,35. */
void runRuns (const std::vector<Track>& tracks, bool everything)
{
    using RP = vc::LiveEngine::RunParams;
    struct Cfg { const char* name; int mode; RP p; }; // 0 = actual, 1 = continuo, 2 = notas anotadas (techo de la medida)
    std::vector<Cfg> cfg { { "Notas anotadas, glide 30 ms", 2, {} }, { "Actual", 0, {} } };
    static std::vector<std::string> names;
    names.reserve (64);
    if (everything)
        cfg.push_back ({ "Continuo (elegido)", 1, kRuns });
    else
        for (float hold : { 0.3f, 0.15f, 0.0f })
            for (float leave : { 0.6f, 0.9f })
                for (float blend : { 0.0f, 30.0f })
                    for (float glide : { 15.0f, 30.0f })
                    {
                        char b[96];
                        std::snprintf (b, sizeof b, "hold %.2f leave %.1f blend %.0f glide %.0f", hold, leave, blend, glide);
                        names.push_back (b);
                        cfg.push_back ({ names.back().c_str(), 1, { hold, leave, blend, glide } });
                    }
    struct Res { double bad[2] {}, tot[2] {}; int hits[2] {}, runs = 0, all = 0; };
    std::vector<Res> res (cfg.size());
    std::atomic<size_t> next { 0 };
    std::vector<std::thread> pool;
    for (int th = 0; th < 6; ++th)
        pool.emplace_back ([&] {
            for (size_t c; (c = next++) < cfg.size();)
                for (size_t ti = 0; ti < tracks.size(); ti += everything ? 1 : 4)
                {
                    const auto& tr = tracks[ti];
                    auto& r = res[c];
                    if (tr.notes.empty()) continue;
                    const auto key = bestKey (tr);
                    vc::LiveEngine e;
                    e.prepare (tr.sr, tr.reg);
                    e.setGate (0.00316f);
                    e.setScale (key);
                    e.setFollowRuns (cfg[c].mode == 1);
                    e.setRunParams (cfg[c].p);
                    e.setVoice (0, { vc::VoiceMode::Diatonic, 0, 2 });
                    auto nominal = [&] (const Note& n) {
                        const int m = (int) std::lround (69.0 + 12.0 * std::log2 (n.hz / 440.0));
                        return (double) (vc::harmony::diatonic (m, 2, key) - m);
                    };
                    const int hop = (int) std::lround (tr.sr * 0.0025);
                    const size_t len = std::min (tr.x.size(), (size_t) ((everything ? 1000.0 : 10.0) * tr.sr));
                    std::vector<float> s ((size_t) hop);
                    float* o[4] = { s.data(), s.data(), s.data(), s.data() };
                    std::vector<double> t, shift;
                    double cur = 3.0;
                    size_t ni = 0;
                    for (size_t pos = 0; pos + (size_t) hop <= len; pos += (size_t) hop)
                    {
                        if (cfg[c].mode != 2) e.process (tr.x.data() + pos, o, hop);
                        t.push_back (((double) (pos + (size_t) hop) - e.latencySamples()) / tr.sr);
                        while (ni + 1 < tr.notes.size() && tr.notes[ni + 1].on <= t.back()) ++ni;
                        cur += (nominal (tr.notes[ni]) - cur) * 0.25;
                        shift.push_back (cfg[c].mode == 2 ? cur : e.voiceShift (0));
                    }
                    for (size_t n = 0; n < tr.notes.size(); ++n)
                    {
                        const auto& a = tr.notes[n];
                        if (a.on + a.dur > t.back()) break;
                        const bool tied = (n > 0 && a.on - tr.notes[n - 1].on - tr.notes[n - 1].dur < 0.03)
                                       || (n + 1 < tr.notes.size() && tr.notes[n + 1].on - a.on - a.dur < 0.03);
                        const int k = a.dur < 0.25 && tied ? 0 : 1;
                        r.runs += k == 0;
                        ++r.all;
                        const double want = nominal (a);
                        double lastHit = -1.0;
                        for (size_t i = std::max<size_t> (8, (size_t) (std::lower_bound (t.begin(), t.end(), a.on) - t.begin())); i < t.size() && t[i] <= a.on + a.dur; ++i)
                        {
                            const double f1 = tr.gt (t[i]), f0 = tr.gt (t[i - 8]);
                            if (f1 <= 0.0 || f0 <= 0.0) continue;
                            r.tot[k] += 1.0;
                            r.bad[k] += std::abs (shift[i] - want) > 0.5;
                            const double lead = 12.0 * std::log2 (f1 / f0), mov = lead + shift[i] - shift[i - 8];
                            if (std::abs (mov) > 0.7 && std::abs (lead) < 0.35 && t[i] - lastHit > 0.05) { ++r.hits[k]; lastHit = t[i]; }
                        }
                    }
                }
        });
    for (auto& t : pool) t.join();
    std::printf ("%d notas, %d de melisma\n\n| Seguimiento | Melisma: tiempo a > 0,5 st | Notas largas: tiempo a > 0,5 st | Golpes/s en melisma | Golpes/s en notas largas |\n|---|---|---|---|---|\n", res[0].all, res[0].runs);
    for (size_t c = 0; c < cfg.size(); ++c)
    {
        const auto& r = res[c];
        std::printf ("| %s | %.1f %% | %.1f %% | %.2f | %.2f |\n", cfg[c].name, 100 * r.bad[0] / r.tot[0], 100 * r.bad[1] / r.tot[1],
                     r.hits[0] / (r.tot[0] * 0.0025), r.hits[1] / (r.tot[1] * 0.0025));
    }
}

//==============================================================================
/** KI-018, escucha a ciegas de tres versiones: LIVE, PSOLA con 25 ms en total y HQ de 80 ms. Mismas notas y consonantes, mismo
    nivel y retardo compensado: solo se compara el sonido. */
void runTrioListen (std::vector<Track>& tracks, const std::string& label, const std::string& audioDir)
{
    std::sort (tracks.begin(), tracks.end(), [] (auto& a, auto& b) { return a.medianF0 < b.medianF0; });
    const char* tag[3] = { "grave", "media", "aguda" };
    const size_t pick[3] = { 0, tracks.size() / 2, tracks.size() - 1 };
    const TrioConfig cfg[3] = { kLive, { "PSOLA 25 ms", 25.0, HQ::Quality::Short }, kHq80 };
    const char* names[3] = { "live", "intermedia", "hq" };
    const float pans[4] = { -0.5f, 0.5f, -0.2f, 0.2f };
    const int degrees[4] = { 4, 2, -3, -7 };
    for (int p = 0; p < 3; ++p)
    {
        Track tr = tracks[pick[p]];
        const auto first = std::find_if (tr.f0.begin(), tr.f0.end(), [] (double f) { return f > 0.0; });
        const size_t from = (size_t) (std::max (0.0, tr.t[(size_t) (first - tr.f0.begin())] - 0.3) * tr.sr);
        const size_t len = std::min (tr.x.size() - from, (size_t) (8.0 * tr.sr));
        tr.x.resize (std::min (tr.x.size(), from + len));
        tr.x.resize (from + len + (size_t) (0.2 * tr.sr), 0.0f);
        const std::string base = audioDir + "/E5B_" + label + "_" + tag[p];
        double eIn = 1e-9;
        for (size_t i = 0; i < len; ++i) eIn += (double) tr.x[from + i] * tr.x[from + i];
        std::vector<std::vector<float>> solo (3), mix (3);
        for (int c = 0; c < 3; ++c)
        {
            std::array<vc::VoiceSetup, 4> dia;
            for (int v = 0; v < 4; ++v) dia[(size_t) v] = { vc::VoiceMode::Diatonic, 0, degrees[v] };
            std::vector<float> h[4];
            const size_t delay = (size_t) runTrio (cfg[c], tr, dia, bestKey (tr), h);
            solo[(size_t) c].assign (len, 0.0f);
            mix[(size_t) c].assign (2 * len, 0.0f);
            for (int v = 0; v < 4; ++v)
            {
                double e = 1e-9;
                for (size_t i = 0; i < len; ++i) e += (double) h[v][from + i + delay] * h[v][from + i + delay];
                const float g = (float) std::sqrt (eIn / e), angle = (pans[v] * 0.5f + 0.5f) * 1.5707963f;
                for (size_t i = 0; i < len; ++i)
                {
                    const float y = g * h[v][from + i + delay];
                    if (v == 1) solo[(size_t) c][i] = 0.8f * y;
                    mix[(size_t) c][2 * i] += 0.5f * y * std::cos (angle);
                    mix[(size_t) c][2 * i + 1] += 0.5f * y * std::sin (angle);
                }
            }
            for (size_t i = 0; i < 2 * len; ++i) mix[(size_t) c][i] += tr.x[from + i / 2];
        }
        // Una sola ganancia por grupo: si una versión pica más, no puede quedar más baja que las otras.
        for (auto* group : { &solo, &mix })
        {
            // Mismo volumen total: al sumar las voces, las fases lo mueven hasta 1 dB.
            for (auto& y : *group)
            {
                double e = 1e-9, ref = 1e-9;
                for (float v : y) e += (double) v * v;
                for (float v : (*group)[0]) ref += (double) v * v;
                if (&y != &(*group)[0]) for (auto& v : y) v *= (float) std::sqrt (ref / e);
            }
            float peak = 1e-6f;
            for (auto& y : *group) for (float v : y) peak = std::max (peak, std::abs (v));
            const float g = std::min (1.0f, 0.95f / peak);
            for (int c = 0; c < 3; ++c)
            {
                for (auto& v : (*group)[(size_t) c]) v *= g;
                poc::writeWav (base + (group == &solo ? "_tercera_" : "_armonia_") + names[c] + ".wav", (*group)[(size_t) c], group == &solo ? 1 : 2, (int) tr.sr);
            }
        }
        std::vector<float> dry (tr.x.begin() + (long) from, tr.x.begin() + (long) (from + len));
        poc::writeWav (base + "_original.wav", dry, 1, (int) tr.sr);
        std::printf ("%s: %s, %s, %.1f s\n", base.c_str(), tr.name.c_str(), vc::registerName (tr.reg), (double) len / tr.sr);
    }
}

//==============================================================================
/** KI-018, «robótico»: LIVE, con seguimiento de melismas, y además con voz natural (consonantes completas, afinación y timbre
    propios). Seis pistas distintas, dos por tesitura, en sus 8 s con más notas de melisma. */
void runHumanListen (std::vector<Track>& tracks, const std::string& label, const std::string& audioDir)
{
    struct Pick { size_t track; double from; int runs; };
    std::sort (tracks.begin(), tracks.end(), [] (auto& a, auto& b) { return a.medianF0 < b.medianF0; });
    std::vector<Pick> best;
    for (size_t k = 0; k < tracks.size(); ++k)
    {
        const auto& tr = tracks[k];
        std::vector<double> on;
        for (size_t n = 1; n < tr.notes.size(); ++n)
            if (tr.notes[n].dur < 0.25 && tr.notes[n].on - tr.notes[n - 1].on - tr.notes[n - 1].dur < 0.03) on.push_back (tr.notes[n].on);
        Pick p { k, 0.0, -1 };
        for (double s : on)
        {
            const double from = std::max (0.0, s - 0.3);
            const int c = (int) std::count_if (on.begin(), on.end(), [&] (double x) { return x >= from && x < from + 8.0; });
            if (c > p.runs && (from + 8.0) * tr.sr < (double) tr.x.size()) p = { k, from, c };
        }
        best.push_back (p);
    }
    std::vector<Pick> picks;
    for (size_t g = 0; g < 3; ++g)
    {
        std::vector<Pick> part (best.begin() + (long) (g * best.size() / 3), best.begin() + (long) ((g + 1) * best.size() / 3));
        std::sort (part.begin(), part.end(), [] (auto& a, auto& b) { return a.runs > b.runs; });
        picks.push_back (part[0]);
        picks.push_back (part[1]);
    }
    const char* tag[6] = { "grave1", "grave2", "media1", "media2", "aguda1", "aguda2" };
    const char* names[3] = { "melismas", "clara", "claranatural" };
    const float pans[4] = { -0.5f, 0.5f, -0.2f, 0.2f };
    const int degrees[4] = { 4, 2, -3, -7 };
    auto energy = [] (const std::vector<float>& y) { double e = 1e-9; for (float s : y) e += (double) s * s; return e; };
    for (size_t p = 0; p < 6; ++p)
    {
        Track tr = tracks[picks[p].track];
        const size_t from = (size_t) (picks[p].from * tr.sr), len = std::min (tr.x.size() - from, (size_t) (8.0 * tr.sr));
        const auto key = bestKey (tr);
        tr.x.resize (from + len);
        tr.x.resize (from + len + (size_t) (0.2 * tr.sr), 0.0f);
        const std::vector<float> dry (tr.x.begin() + (long) from, tr.x.begin() + (long) (from + len));
        const std::string base = audioDir + "/E5E_" + label + "_" + tag[p];
        std::vector<std::vector<float>> solo (3), mix (3);
        double worstMs = 0.0;
        for (int c = 0; c < 3; ++c)
        {
            const bool full = c > 0, human = c == 2;
            vc::LiveEngine e;
            e.prepare (tr.sr, tr.reg, human ? (int) std::ceil (0.001 * tr.sr) : 0);
            e.setGate (0.00316f);
            e.setScale (key);
            e.setFollowRuns (true);
            e.setClarity (c > 0);
            e.setUnvoicedGain (full ? 0.7f : 0.25f);
            for (int v = 0; v < 4; ++v)
            {
                e.setVoice (v, { vc::VoiceMode::Diatonic, 0, degrees[v] });
            }
            const size_t delay = (size_t) e.latencySamples();
            worstMs = std::max (worstMs, 1000.0 * (double) delay / tr.sr);
            std::vector<float> h[4];
            for (auto& y : h) y.assign (tr.x.size(), 0.0f);
            e.setNatural (human ? 1.0f : 0.0f);
            float* o[4] = { h[0].data(), h[1].data(), h[2].data(), h[3].data() };
            e.process (tr.x.data(), o, (int) tr.x.size());
            solo[(size_t) c].assign (len, 0.0f);
            mix[(size_t) c].assign (2 * len, 0.0f);
            for (int v = 0; v < 4; ++v)
            {
                const std::vector<float> y (h[v].begin() + (long) (from + delay), h[v].begin() + (long) (from + delay + len));
                const float g = (float) std::sqrt (energy (dry) / energy (y)), angle = (pans[v] * 0.5f + 0.5f) * 1.5707963f;
                for (size_t i = 0; i < len; ++i)
                {
                    if (v == 1) solo[(size_t) c][i] = 0.8f * g * y[i];
                    mix[(size_t) c][2 * i] += 0.5f * g * y[i] * std::cos (angle);
                    mix[(size_t) c][2 * i + 1] += 0.5f * g * y[i] * std::sin (angle);
                }
            }
            for (size_t i = 0; i < 2 * len; ++i) mix[(size_t) c][i] += dry[i / 2];
        }
        for (auto* group : { &solo, &mix })
        {
            float peak = 1e-6f;
            for (auto& y : *group)
            {
                const float g = (float) std::sqrt (energy ((*group)[0]) / energy (y));
                for (float& s : y) peak = std::max (peak, std::abs (s *= g));
            }
            for (int c = 0; c < 3; ++c)
            {
                for (auto& s : (*group)[(size_t) c]) s *= std::min (1.0f, 0.95f / peak);
                poc::writeWav (base + (group == &solo ? "_tercera_" : "_armonia_") + names[c] + ".wav", (*group)[(size_t) c], group == &solo ? 1 : 2, (int) tr.sr);
            }
        }
        poc::writeWav (base + "_original.wav", dry, 1, (int) tr.sr);
        std::printf ("%s: %s, %s, desde %.1f s, %d notas de melisma, latencia maxima %.1f ms\n", base.c_str(), tr.name.c_str(), vc::registerName (tr.reg),
                     picks[p].from, picks[p].runs, worstMs);
    }
}

//==============================================================================
// PoC-10, modo Pista: la voz grabada pasa a cantar la armonía, nota a nota, conociendo la pista entera.
enum class TrackVoice { Psola, Hq };

/** Voz retocada, alineada con la entrada. Consonantes y aire son los del original, sin transponer; las pausas se callan. */
std::vector<float> renderTrackVoice (const Track& tr, const vc::track::Contour& c, const std::vector<float>& curve, TrackVoice how, double leadScale = 1.0)
{
    const int step = 64, hop = (int) std::lround (c.hop * tr.sr), last = (int) curve.size() - 1;
    auto at = [&] (const std::vector<float>& a, double sample) { return a[(size_t) std::clamp ((int) std::lround (sample / hop), 0, last)]; };
    const size_t len = tr.x.size();
    std::vector<float> x (tr.x), y;
    int delay = 0;
    if (how == TrackVoice::Psola)
    {
        vc::PsolaShifter s;
        s.prepare (tr.sr, tr.reg, vc::PsolaShifter::MarkChoice::Nearest, vc::PitchMethod::Voted, (int) std::ceil (0.01 * tr.sr));
        s.setGate (0.00316f);
        s.setClarity (true);
        delay = s.latencySamples();
        x.resize (len + (size_t) (delay + step), 0.0f);
        y.assign (x.size(), 0.0f);
        for (size_t p = 0; p + (size_t) step <= x.size(); p += (size_t) step)
        {
            s.setVoice (0, true, at (curve, (double) p + step / 2 - delay), 1.0f);
            float* o[4] = { y.data() + p, nullptr, nullptr, nullptr };
            s.process (x.data() + p, o, step);
        }
    }
    else
    {
        HQ s;
        s.prepare (tr.sr, HQ::Quality::Short);
        delay = s.latencySamples();
        const double lead = leadScale * s.controlLead();
        x.resize (len + (size_t) (delay + step), 0.0f);
        y.assign (x.size(), 0.0f);
        for (size_t p = 0; p + (size_t) step <= x.size(); p += (size_t) step)
        {
            const double when = (double) p + step / 2 - lead;
            const float m = at (c.pitch, when);
            s.setVoice (0, true, at (curve, when));
            s.setF0Hint (m > 0.0f ? 440.0f * std::pow (2.0f, (m - 69.0f) / 12.0f) : 0.0f);
            float* o[4] = { y.data() + p, nullptr, nullptr, nullptr };
            s.process (x.data() + p, o, step);
        }
    }
    // Máscaras por trama: sonoro (huecos de menos de 15 ms incluidos) y presente (por encima del ruido de la pista).
    const size_t n = curve.size();
    std::vector<float> voiced (n, 0.0f), present (n, 0.0f), sorted (c.rms);
    std::nth_element (sorted.begin(), sorted.begin() + (long) (n / 10), sorted.end());
    const float floor = std::clamp (3.0f * sorted[n / 10], 0.001f, 0.01f);
    const int gap = (int) std::lround (0.015 / c.hop);
    for (int i = 0, seen = -1000; i < (int) n; ++i)
    {
        if (c.pitch[(size_t) i] > 0.0f)
        {
            for (int j = i - seen <= gap ? seen + 1 : i; j <= i; ++j) voiced[(size_t) j] = 1.0f;
            seen = i;
        }
        present[(size_t) i] = c.rms[(size_t) i] > floor || c.pitch[(size_t) i] > 0.0f ? 1.0f : 0.0f;
    }
    auto smooth = [&] (std::vector<float>& a, double seconds) {
        const int r = std::max (1, (int) std::lround (0.5 * seconds / c.hop));
        std::vector<float> b (a);
        for (int i = 0; i < (int) n; ++i)
        {
            float s = 0.0f;
            for (int j = -r; j <= r; ++j) s += b[(size_t) std::clamp (i + j, 0, (int) n - 1)];
            a[(size_t) i] = s / (float) (2 * r + 1);
        }
    };
    smooth (voiced, 0.01);
    smooth (present, 0.04);
    std::vector<float> out (len);
    for (size_t i = 0; i < len; ++i)
    {
        const double f = (double) i / hop;
        const size_t k = std::min ((size_t) f, n - 1), k1 = std::min (k + 1, n - 1);
        const float u = (float) (f - (double) k), w = voiced[k] + u * (voiced[k1] - voiced[k]), g = present[k] + u * (present[k1] - present[k]);
        out[i] = std::min (1.0f, g) * (std::sqrt (w) * y[i + (size_t) delay] + std::sqrt (1.0f - std::min (1.0f, w)) * tr.x[i]);
    }
    return out;
}

/** Notas detectadas frente a las anotadas, intervalo de la armonía (misma medida que `melismas`) y afinación del resultado. */
void runTrackLab (const std::vector<Track>& tracks)
{
    const float costs[] = { 12.0f, 18.0f, 24.0f, 32.0f };
    struct Res { int ref = 0, est = 0, hit = 0, runs = 0, hits[2] {}; double bad[2] {}, tot[2] {}, tuned[2] {}, other[2] {}; };
    struct Pitch { std::vector<double> err; };
    std::vector<Res> res (std::size (costs));
    const char* names[] = { "PSOLA con la pista entera", "HQ, control al llegar la muestra", "HQ, control en el centro", "HQ, control con toda la latencia" };
    std::vector<Pitch> pitch (4);
    std::mutex lock;
    std::atomic<size_t> next { 0 };
    std::vector<std::thread> pool;
    for (int th = 0; th < 6; ++th)
        pool.emplace_back ([&] {
            for (size_t ti; (ti = next++) < tracks.size();)
            {
                const auto& tr = tracks[ti];
                if (tr.notes.empty()) continue;
                const auto key = bestKey (tr);
                auto midiOf = [] (double hz) { return 69.0 + 12.0 * std::log2 (hz / 440.0); };
                auto third = [&] (const vc::track::Note& a) { return (float) vc::harmony::diatonic (a.midi, 2, key); };
                const auto c = vc::track::analyse (tr.x, tr.sr, tr.reg);
                const float tune = vc::track::tuning (c);
                for (size_t k = 0; k < std::size (costs); ++k)
                {
                    const auto notes = vc::track::segment (c, costs[k]);
                    const auto curve = vc::track::shiftCurve (c, notes, third, 1.0f, 0.0f);
                    Res r;
                    r.ref = (int) tr.notes.size();
                    r.est = (int) notes.size();
                    std::vector<bool> used (notes.size(), false);
                    for (const auto& a : tr.notes)
                        for (size_t j = 0; j < notes.size(); ++j)
                            if (! used[j] && std::abs (notes[j].first * c.hop - a.on) <= 0.05 && std::abs (notes[j].centre - midiOf (a.hz)) <= 0.5)
                            {
                                used[j] = true;
                                ++r.hit;
                                break;
                            }
                    for (size_t n = 0; n < tr.notes.size(); ++n)
                    {
                        const auto& a = tr.notes[n];
                        const bool tied = (n > 0 && a.on - tr.notes[n - 1].on - tr.notes[n - 1].dur < 0.03)
                                       || (n + 1 < tr.notes.size() && tr.notes[n + 1].on - a.on - a.dur < 0.03);
                        const int g = a.dur < 0.25 && tied ? 0 : 1, m = (int) std::lround (midiOf (a.hz));
                        const double want = vc::harmony::diatonic (m, 2, key) - m;
                        const int mt = (int) std::lround (midiOf (a.hz) - tune); // nota anotada, respecto a la afinación del cantante
                        const double wantT = vc::harmony::diatonic (mt, 2, key) - mt;
                        double lastHit = -1.0;
                        for (size_t i = std::max<size_t> (8, (size_t) std::ceil (a.on / c.hop)); i < curve.size() && (double) i * c.hop <= a.on + a.dur; ++i)
                        {
                            const double now = (double) i * c.hop, f1 = tr.gt (now), f0 = tr.gt (now - 8 * c.hop);
                            if (f1 <= 0.0 || f0 <= 0.0) continue;
                            r.tot[g] += 1.0;
                            r.bad[g] += std::abs (curve[i] - want) > 0.5;
                            r.tuned[g] += std::abs (curve[i] - wantT) > 0.5;
                            bool same = false; // ¿la nota detectada en este instante es la anotada?
                            for (const auto& q : notes)
                                if (q.first <= (int) i && (int) i <= q.last) { same = q.midi == mt; break; }
                            r.other[g] += ! same;
                            const double lead = 12.0 * std::log2 (f1 / f0), mov = lead + curve[i] - curve[i - 8];
                            if (std::abs (mov) > 0.7 && std::abs (lead) < 0.35 && now - lastHit > 0.05) { ++r.hits[g]; lastHit = now; }
                        }
                    }
                    const std::lock_guard<std::mutex> hold (lock);
                    auto& s = res[k];
                    s.ref += r.ref; s.est += r.est; s.hit += r.hit;
                    for (int g = 0; g < 2; ++g) { s.bad[g] += r.bad[g]; s.tuned[g] += r.tuned[g]; s.other[g] += r.other[g]; s.tot[g] += r.tot[g]; s.hits[g] += r.hits[g]; }
                }
                if (ti % 4 != 0) continue;
                // Afinación real del resultado: se vuelve a analizar el audio generado (10 s) y se compara con lo pedido.
                Track part = tr;
                part.x.resize (std::min (part.x.size(), (size_t) (10.0 * tr.sr)));
                const auto pc = vc::track::analyse (part.x, tr.sr, tr.reg);
                const auto curve = vc::track::shiftCurve (pc, vc::track::segment (pc), third);
                for (int v = 0; v < 4; ++v)
                {
                    const auto y = renderTrackVoice (part, pc, curve, v == 0 ? TrackVoice::Psola : TrackVoice::Hq, v == 1 ? 0.0 : v == 3 ? 2.0 : 1.0);
                    const auto oc = vc::track::analyse (y, tr.sr, tr.reg);
                    std::vector<double> e;
                    for (size_t i = 4; i + 4 < curve.size(); ++i)
                        if (pc.pitch[i] > 0.0f && oc.pitch[i] > 0.0f) e.push_back (100.0 * std::abs (oc.pitch[i] - pc.pitch[i] - curve[i]));
                    const std::lock_guard<std::mutex> hold (lock);
                    pitch[(size_t) v].err.insert (pitch[(size_t) v].err.end(), e.begin(), e.end());
                }
            }
        });
    for (auto& t : pool) t.join();
    std::printf ("| Coste de cambiar | Notas anotadas / detectadas | F1 (inicio 50 ms, altura 50 c) | Melisma: intervalo mal | Notas largas: mal | Golpes/s melisma | Golpes/s largas | Mal con la afinación del cantante (melisma / largas) | Otra nota (melisma / largas) |\n|---|---|---|---|---|---|---|---|---|\n");
    for (size_t k = 0; k < res.size(); ++k)
    {
        const auto& r = res[k];
        std::printf ("| %.0f | %d / %d | %.1f %% | %.1f %% | %.1f %% | %.2f | %.2f | %.1f / %.1f %% | %.1f / %.1f %% |\n", costs[k], r.ref, r.est, 200.0 * r.hit / std::max (1, r.ref + r.est),
                     100 * r.bad[0] / r.tot[0], 100 * r.bad[1] / r.tot[1], r.hits[0] / (r.tot[0] * 0.0025), r.hits[1] / (r.tot[1] * 0.0025),
                     100 * r.tuned[0] / r.tot[0], 100 * r.tuned[1] / r.tot[1], 100 * r.other[0] / r.tot[0], 100 * r.other[1] / r.tot[1]);
    }
    std::printf ("\n| Motor | Error de afinación: mediana | p90 | A más de 50 c |\n|---|---|---|---|\n");
    for (size_t v = 0; v < 4; ++v)
    {
        const auto& e = pitch[v].err;
        std::printf ("| %s | %.1f c | %.1f c | %.1f %% |\n", names[v], percentile (e, 0.5), percentile (e, 0.9),
                     100.0 * (double) std::count_if (e.begin(), e.end(), [] (double x) { return x > 50.0; }) / std::max<double> (1.0, (double) e.size()));
    }
}

/** Las seis voces de la escucha: etiqueta, pista y segundo inicial (duran 8 s). */
const char* const kPick[6][2] = { { "grave1", "vocadito_26" }, { "grave2", "vocadito_21" }, { "media1", "vocadito_5" }, { "media2", "vocadito_30" }, { "aguda1", "vocadito_6" }, { "aguda2", "vocadito_39" } };
const double kFrom[6] = { 1.6, 13.1, 0.5, 5.0, 1.9, 12.1 };

/** Qué pasa en cada una de las seis voces: altura perdida a mitad de nota, intervalos y fluctuación rápida del nivel. */
void runTrackVoices (const std::vector<Track>& tracks)
{
    std::array<std::string, 6> rows;
    std::vector<std::thread> pool;
    for (int p = 0; p < 6; ++p)
        pool.emplace_back ([&, p] {
            const auto& tr = *std::find_if (tracks.begin(), tracks.end(), [&] (auto& t) { return t.name == kPick[p][1]; });
            const auto key = bestKey (tr);
            const auto c = vc::track::analyse (tr.x, tr.sr, tr.reg);
            const auto notes = vc::track::segment (c);
            const float tune = vc::track::tuning (c);
            const auto curve = vc::track::shiftCurve (c, notes, [&] (const vc::track::Note& n) { return (float) vc::harmony::diatonic (n.midi, 2, key); });
            const size_t a = (size_t) (kFrom[p] / c.hop), b = std::min (curve.size() - 9, (size_t) ((kFrom[p] + 8.0) / c.hop));
            const auto t0 = std::chrono::steady_clock::now();
            const auto ps = vc::track::render (tr.x, tr.sr, c, curve, { vc::track::Method::Psola });
            const auto t1 = std::chrono::steady_clock::now();
            const auto hq = vc::track::render (tr.x, tr.sr, c, curve, { vc::track::Method::Hq });
            const auto t2 = std::chrono::steady_clock::now();
            const auto cp = vc::track::analyse (ps, tr.sr, tr.reg), ch = vc::track::analyse (hq, tr.sr, tr.reg);
            int voiced = 0, lost = 0, gaps = 0, octave = 0, wrong = 0, inNote = 0;
            std::vector<double> ep, eh, fo, fp, fh;
            bool was = false;
            for (size_t i = std::max<size_t> (a, 9); i < b; ++i)
            {
                const double g = tr.gt ((double) i * c.hop);
                const bool gone = g > 0.0 && c.pitch[i] <= 0.0f;
                gaps += gone && ! was;
                was = gone;
                if (g <= 0.0) continue;
                ++voiced;
                lost += gone;
                const double m = 69.0 + 12.0 * std::log2 (g / 440.0);
                if (gone) continue;
                octave += std::abs (c.pitch[i] - m) > 1.0;
                for (const auto& n : tr.notes)
                    if (n.on <= (double) i * c.hop && (double) i * c.hop < n.on + n.dur)
                    {
                        const int q = (int) std::lround (69.0 + 12.0 * std::log2 (n.hz / 440.0) - tune);
                        ++inNote;
                        wrong += std::abs (curve[i] - (float) (vc::harmony::diatonic (q, 2, key) - q)) > 0.7f;
                        break;
                    }
                const double want = c.pitch[i] + curve[i];
                ep.push_back (cp.pitch[i] > 0.0f ? 100.0 * std::abs (cp.pitch[i] - want) : 1200.0);
                eh.push_back (ch.pitch[i] > 0.0f ? 100.0 * std::abs (ch.pitch[i] - want) : 1200.0);
                // Fluctuación rápida: nivel de esta trama frente a la media de las de 5 ms antes y después.
                auto wob = [&] (const vc::track::Contour& k) { return 20.0 * std::abs (std::log10 ((k.rms[i] + 1e-6) / (0.5 * (k.rms[i - 4] + k.rms[i + 4]) + 1e-6))); };
                fo.push_back (wob (c)); fp.push_back (wob (cp)); fh.push_back (wob (ch));
            }
            char s[400];
            std::snprintf (s, sizeof s, "| %s | %.1f %% (%d huecos) | %.1f %% | %.1f %% | %.0f / %.0f c | %.0f / %.0f c | %.2f / %.2f / %.2f dB | %.1f / %.1f s de %.0f s |", kPick[p][0], 100.0 * lost / voiced, gaps,
                           100.0 * octave / voiced, 100.0 * wrong / std::max (1, inNote), percentile (ep, 0.5), percentile (ep, 0.95), percentile (eh, 0.5), percentile (eh, 0.95),
                           percentile (fo, 0.9), percentile (fp, 0.9), percentile (fh, 0.9),
                           std::chrono::duration<double> (t1 - t0).count(), std::chrono::duration<double> (t2 - t1).count(), (double) tr.x.size() / tr.sr);
            rows[(size_t) p] = s;
        });
    for (auto& t : pool) t.join();
    std::printf ("| Voz | Altura perdida en zona sonora | A más de 1 st de la anotada | Intervalo mal | PSOLA: error mediana / p95 | HQ: error | Fluctuación p90: original / PSOLA / HQ | Cálculo PSOLA / HQ |\n|---|---|---|---|---|---|---|---|\n");
    for (auto& s : rows) std::printf ("%s\n", s.c_str());
}

/** PoC-10, escucha: las seis voces de la E5E con una 3.ª arriba. LIVE 0.5.2 frente al modo Pista con PSOLA y con HQ. */
void runTrackListen (std::vector<Track>& tracks, const std::string& label, const std::string& audioDir)
{
    const char* names[3] = { "live", "pistapsola", "pistahq" };
    auto energy = [] (const std::vector<float>& y) { double e = 1e-9; for (float s : y) e += (double) s * s; return e; };
    std::vector<std::thread> pool;
    for (int p = 0; p < 6; ++p)
        pool.emplace_back ([&, p] {
            const auto it = std::find_if (tracks.begin(), tracks.end(), [&] (auto& t) { return t.name == kPick[p][1]; });
            if (it == tracks.end()) { std::printf ("falta %s\n", kPick[p][1]); return; }
            const Track& tr = *it;
            const size_t a = (size_t) (kFrom[p] * tr.sr), len = std::min (tr.x.size() - a, (size_t) (8.0 * tr.sr));
            const auto key = bestKey (tr);
            const auto c = vc::track::analyse (tr.x, tr.sr, tr.reg);
            const auto notes = vc::track::segment (c);
            const auto curve = vc::track::shiftCurve (c, notes, [&] (const vc::track::Note& n) { return (float) vc::harmony::diatonic (n.midi, 2, key); });
            std::vector<float> y[3];
            {
                vc::LiveEngine e;
                e.prepare (tr.sr, tr.reg, vc::LiveEngine::naturalLookahead (tr.sr));
                e.setGate (0.00316f);
                e.setScale (key);
                e.setFollowRuns (true);
                e.setClarity (true);
                e.setUnvoicedGain (0.7f);
                e.setVoice (0, { vc::VoiceMode::Diatonic, 0, 2 });
                std::vector<float> x (tr.x), o1 (tr.x.size() + 4096, 0.0f), o2 (o1), o3 (o1), o4 (o1);
                x.resize (o1.size(), 0.0f);
                float* o[4] = { o1.data(), o2.data(), o3.data(), o4.data() };
                e.process (x.data(), o, (int) x.size());
                y[0].assign (o1.begin() + e.latencySamples(), o1.begin() + e.latencySamples() + (long) tr.x.size());
            }
            y[1] = renderTrackVoice (tr, c, curve, TrackVoice::Psola);
            y[2] = renderTrackVoice (tr, c, curve, TrackVoice::Hq);
            const std::vector<float> dry (tr.x.begin() + (long) a, tr.x.begin() + (long) (a + len));
            const std::string base = audioDir + "/P10_" + label + "_" + kPick[p][0];
            float peak = 1e-6f;
            for (auto& s : y)
            {
                s = std::vector<float> (s.begin() + (long) a, s.begin() + (long) (a + len));
                const float g = (float) std::sqrt (energy (dry) / energy (s));
                for (size_t i = 0; i < len; ++i) { s[i] *= g; peak = std::max (peak, std::abs (s[i])); peak = std::max (peak, std::abs (dry[i]) + 0.7f * std::abs (s[i])); }
            }
            const float g = std::min (1.0f, 0.95f / peak);
            for (int v = 0; v < 3; ++v)
            {
                std::vector<float> solo (len), mix (2 * len);
                for (size_t i = 0; i < len; ++i)
                {
                    solo[i] = g * y[v][i];
                    mix[2 * i] = g * (dry[i] * 0.85f + 0.35f * y[v][i]);      // lead al centro, armonía algo a la derecha
                    mix[2 * i + 1] = g * (dry[i] * 0.85f + 0.65f * y[v][i]);
                }
                poc::writeWav (base + "_sola_" + names[v] + ".wav", solo, 1, (int) tr.sr);
                poc::writeWav (base + "_conlead_" + names[v] + ".wav", mix, 2, (int) tr.sr);
            }
            poc::writeWav (base + "_original.wav", dry, 1, (int) tr.sr);
            std::printf ("%s: %s, %d notas en la pista\n", base.c_str(), tr.name.c_str(), (int) notes.size());
        });
    for (auto& t : pool) t.join();
}

/** Bloque P1, escucha: las voces en «Casi» y una aguda nueva (3.ª arriba; sola: antes, PSOLA nuevo y HQ nuevo; con la lead:
    PSOLA, HQ y HQ con variación propia), y otros intervalos con la lead (PSOLA y HQ). */
void runTrackListen2 (std::vector<Track>& tracks, const std::string& label, const std::string& audioDir)
{
    struct Job { std::string tag, track; double from; int degrees; bool full; };
    std::vector<Job> jobs;
    for (int p : { 3, 4, 5 }) jobs.push_back ({ kPick[p][0], kPick[p][1], kFrom[p], 2, true });
    // Voz aguda nueva: la de F0 más alta que no se ha oído, en sus 8 s con más notas cortas.
    const Track* top = nullptr;
    for (const auto& tr : tracks)
        if (std::none_of (std::begin (kPick), std::end (kPick), [&] (auto& k) { return tr.name == k[1]; }) && (! top || tr.medianF0 > top->medianF0)) top = &tr;
    double from = 0.0;
    int most = -1;
    for (const auto& n : top->notes)
    {
        const double s = std::max (0.0, n.on - 0.3);
        const int c = (int) std::count_if (top->notes.begin(), top->notes.end(), [&] (auto& q) { return q.dur < 0.25 && q.on >= s && q.on < s + 8.0; });
        if (c > most && (s + 8.0) * top->sr < (double) top->x.size()) { most = c; from = s; }
    }
    jobs.push_back ({ "aguda3", top->name, from, 2, true });
    const int degrees[6] = { 4, 7, 5, -2, -3, -7 };
    for (int p = 0; p < 6; ++p) jobs.push_back ({ kPick[p][0], kPick[p][1], kFrom[p], degrees[p], false });
    auto energy = [] (const std::vector<float>& y) { double e = 1e-9; for (float s : y) e += (double) s * s; return e; };
    std::atomic<size_t> next { 0 };
    std::vector<std::thread> pool;
    for (int th = 0; th < 6; ++th)
        pool.emplace_back ([&] {
            for (size_t j; (j = next++) < jobs.size();)
            {
                const auto& job = jobs[j];
                const Track& tr = *std::find_if (tracks.begin(), tracks.end(), [&] (auto& t) { return t.name == job.track; });
                const size_t a = (size_t) (job.from * tr.sr), len = std::min (tr.x.size() - a, (size_t) (8.0 * tr.sr));
                const auto key = bestKey (tr);
                const auto c = vc::track::analyse (tr.x, tr.sr, tr.reg);
                const auto curve = vc::track::shiftCurve (c, vc::track::segment (c), [&] (const vc::track::Note& n) { return (float) vc::harmony::diatonic (n.midi, job.degrees, key); });
                using vc::track::Method;
                std::vector<std::pair<std::string, std::vector<float>>> out;
                out.push_back ({ "psola", vc::track::render (tr.x, tr.sr, c, curve, { Method::Psola }) });
                out.push_back ({ "hq", vc::track::render (tr.x, tr.sr, c, curve, { Method::Hq }) });
                if (job.full)
                {
                    out.push_back ({ "hqpropia", vc::track::render (tr.x, tr.sr, c, curve, { Method::Hq, 0.96f, 1.0f, 7u }) });
                    out.push_back ({ "antes", renderTrackVoice (tr, c, curve, TrackVoice::Psola) });
                }
                const std::vector<float> dry (tr.x.begin() + (long) a, tr.x.begin() + (long) (a + len));
                float peak = 1e-6f;
                for (auto& [name, s] : out)
                {
                    s = std::vector<float> (s.begin() + (long) a, s.begin() + (long) (a + len));
                    const float g = (float) std::sqrt (energy (dry) / energy (s));
                    for (size_t i = 0; i < len; ++i) { s[i] *= g; peak = std::max ({ peak, std::abs (s[i]), 0.85f * std::abs (dry[i]) + 0.65f * std::abs (s[i]) }); }
                }
                const float g = std::min (1.0f, 0.95f / peak);
                const std::string base = audioDir + "/P11_" + label + "_" + job.tag + (job.full ? "" : "_int");
                for (auto& [name, s] : out)
                {
                    std::vector<float> solo (len), mix (2 * len);
                    for (size_t i = 0; i < len; ++i)
                    {
                        solo[i] = g * s[i];
                        mix[2 * i] = g * (0.85f * dry[i] + 0.35f * s[i]);
                        mix[2 * i + 1] = g * (0.85f * dry[i] + 0.65f * s[i]);
                    }
                    poc::writeWav (base + "_sola_" + name + ".wav", solo, 1, (int) tr.sr);
                    poc::writeWav (base + "_conlead_" + name + ".wav", mix, 2, (int) tr.sr);
                }
                poc::writeWav (base + "_original.wav", dry, 1, (int) tr.sr);
                std::printf ("%s: %s, desde %.1f s, %d grados, F0 mediana %.0f Hz\n", base.c_str(), tr.name.c_str(), job.from, job.degrees, tr.medianF0);
            }
        });
    for (auto& t : pool) t.join();
}

//==============================================================================
/** Etapa 5, escucha a ciegas: original, versión PoC-3 y versión nueva de cada intervalo (8 s, mismo nivel), y la armonía
    completa del motor LIVE en la tonalidad que mejor encaja con las notas anotadas. */
void runListen (std::vector<Track>& tracks, const std::string& label, const std::string& audioDir)
{
    std::sort (tracks.begin(), tracks.end(), [] (auto& a, auto& b) { return a.medianF0 < b.medianF0; });
    const char* tag[3] = { "grave", "media", "aguda" };
    const size_t pick[3] = { 0, tracks.size() / 2, tracks.size() - 1 };
    for (int p = 0; p < 3; ++p)
    {
        Track tr = tracks[pick[p]];
        const auto first = std::find_if (tr.f0.begin(), tr.f0.end(), [] (double f) { return f > 0.0; });
        const size_t from = (size_t) (std::max (0.0, tr.t[(size_t) (first - tr.f0.begin())] - 0.3) * tr.sr);
        const size_t len = std::min (tr.x.size() - from, (size_t) (8.0 * tr.sr));
        const std::string base = audioDir + "/E5_" + label + "_" + tag[p];
        auto save = [&] (const std::string& name, std::vector<float> y, int channels) {
            float peak = 1.0e-6f;
            for (float v : y) peak = std::max (peak, std::abs (v));
            if (peak > 0.95f) for (auto& v : y) v *= 0.95f / peak;
            poc::writeWav (base + "_" + name + ".wav", y, channels, (int) tr.sr);
        };
        auto cut = [&] (const std::vector<float>& v) { return std::vector<float> (v.begin() + (long) from, v.begin() + (long) (from + len)); };
        auto energy = [] (const std::vector<float>& v) { double e = 1.0e-12; for (float x : v) e += (double) x * x; return e; };
        const auto dry = cut (tr.x);
        save ("original", dry, 1);

        const float semis[4] = { 3.0f, 4.0f, 7.0f, 12.0f };
        std::vector<float> before[4], after[4];
        int delay = 0;
        runLabConfig ({ "", 0.0f, 0.0f }, tr, semis, before, delay);
        runLabConfig ({ "", 0.1f, 0.6f }, tr, semis, after, delay);
        for (int v = 0; v < 4; ++v)
            for (auto* o : { &before[v], &after[v] })
            {
                auto y = cut (*o);
                const float g = 0.8f * (float) std::sqrt (energy (dry) / energy (y)); // sin ventaja por volumen
                for (auto& s : y) s *= g;
                save (std::to_string ((int) semis[v]) + (o == &before[v] ? "_antes" : "_nueva"), y, 1);
            }

        const auto key = bestKey (tr);
        vc::LiveEngine engine;
        engine.prepare (tr.sr, tr.reg);
        engine.setScale (key);
        engine.setGate (0.00316f);
        const int degrees[4] = { 4, 2, -3, -7 };
        const float pans[4] = { -0.5f, 0.5f, -0.2f, 0.2f };
        for (int v = 0; v < 4; ++v) engine.setVoice (v, { vc::VoiceMode::Diatonic, 0, degrees[v] });
        std::vector<float> h[4];
        float* outs[4];
        for (int v = 0; v < 4; ++v) { h[v].assign (tr.x.size(), 0.0f); outs[v] = h[v].data(); }
        engine.process (tr.x.data(), outs, (int) tr.x.size());
        std::vector<float> mix (2 * len);
        for (size_t i = 0; i < len; ++i)
        {
            mix[2 * i] = mix[2 * i + 1] = tr.x[from + i];
            for (int v = 0; v < 4; ++v)
            {
                const float angle = (pans[v] * 0.5f + 0.5f) * 1.5707963f;
                mix[2 * i] += 0.5f * h[v][from + i] * std::cos (angle);
                mix[2 * i + 1] += 0.5f * h[v][from + i] * std::sin (angle);
            }
        }
        save ("armonia", mix, 2);
        std::printf ("%s: %s, F0 mediana %.0f Hz, registro %s, tonalidad %d (0 = Do) con %s, %.1f s\n", base.c_str(), tr.name.c_str(), tr.medianF0,
                     vc::registerName (tr.reg), key.tonic, key == vc::harmony::Scale::major (key.tonic) ? "mayor" : "menor", (double) len / tr.sr);
    }
}

//==============================================================================
// Diagnóstico: dirección y causa de los errores de octava, naturaleza de las falsas alarmas y suelo del medidor de PSOLA.
void diagnose (const std::vector<Track>& tracks)
{
    long long up = 0, down = 0, belowMin = 0, total = 0, faN = 0, faQuiet = 0, faBorder = 0;
    double clarOct = 0, clarOk = 0, okN = 0;
    std::vector<double> faRms, faClar;
    std::map<std::string, long long> perTrack;
    for (const auto& tr : tracks)
    {
        vc::PitchTracker t;
        t.prepare (tr.sr, tr.reg, vc::PitchMethod::Voted);
        const float minF0 = vc::registerMinF0 (tr.reg);
        long long pos = 0, n = (long long) tr.x.size();
        while (pos < n)
        {
            const int c = (int) std::min<long long> (t.samplesUntilFrame(), n - pos);
            const bool fr = t.push (tr.x.data() + pos, c);
            pos += c;
            if (! fr)
                continue;
            const auto& f = t.frame();
            const double sec = (double) f.centre / tr.sr;
            if (sec < 0)
                continue;
            const double g = tr.gt (sec);
            if (g > 0.0)
            {
                ++total;
                const double e = f.f0 > 0.0f ? cents (f.f0, g) : 99999.0;
                if (isOctaveError (e))
                {
                    (e > 0 ? up : down)++;
                    belowMin += g < minF0;
                    clarOct += f.clarity;
                    perTrack[tr.name]++;
                }
                else if (std::abs (e) <= 50.0)
                {
                    clarOk += f.clarity;
                    ++okN;
                }
            }
            else if (f.voiced)
            {
                ++faN;
                faRms.push_back (20.0 * std::log10 (f.rms + 1e-9));
                faClar.push_back (f.clarity);
                faQuiet += f.rms < 0.01f; // < -40 dBFS
                faBorder += tr.gt (sec - 0.06) > 0.0 || tr.gt (sec + 0.06) > 0.0;
            }
        }
    }
    const long long oct = up + down;
    std::printf ("## Diagnóstico\n\n- Errores de octava: %lld de %lld tramas sonoras (%.2f %%). Hacia arriba %lld, hacia abajo %lld. "
                 "Con la F0 real por debajo del mínimo del registro: %lld (%.0f %% de los errores).\n",
                 oct, total, 100.0 * oct / std::max (1LL, total), up, down, belowMin, 100.0 * belowMin / std::max (1LL, oct));
    std::printf ("- Claridad media: tramas con error de octava %.2f, tramas correctas %.2f.\n", clarOct / std::max (1LL, oct), clarOk / std::max (1.0, okN));
    std::vector<std::pair<long long, std::string>> worst;
    for (auto& [k, v] : perTrack)
        worst.push_back ({ v, k });
    std::sort (worst.rbegin(), worst.rend());
    std::printf ("- Pistas con más errores de octava:");
    for (size_t i = 0; i < std::min<size_t> (5, worst.size()); ++i)
        std::printf (" %s (%lld)", worst[i].second.c_str(), worst[i].first);
    std::printf ("\n- Falsas alarmas: %lld tramas. Nivel mediano %.1f dBFS (%.0f %% por debajo de -40 dBFS). Claridad mediana %.2f. "
                 "A menos de 60 ms de voz anotada: %.0f %%.\n",
                 faN, percentile (faRms, 0.5), 100.0 * faQuiet / std::max (1LL, faN), percentile (faClar, 0.5), 100.0 * faBorder / std::max (1LL, faN));

    // Barrido del umbral de MPM y de la puerta de nivel (registro natural).
    std::printf ("\n| Método | Umbral MPM | Puerta | RPA | Octava | Recall sonoro | Falsa alarma | Peor pista |\n|---|---|---|---|---|---|---|---|\n");
    for (auto m : { vc::PitchMethod::Mpm, vc::PitchMethod::Voted })
        for (float k : { 0.88f, 0.91f, 0.94f, 0.97f })
            for (float g : { 0.003f, 0.01f })
            {
                F0Acc a;
                for (const auto& tr : tracks)
                    evalTrackF0 (tr, tr.reg, m, a, nullptr, nullptr, nullptr, k, g);
                auto pc = [] (long long x, long long y) { return 100.0 * (double) x / (double) std::max (1LL, y); };
                std::printf ("| %s | %.2f | %.0f dBFS | %.1f %% | %.2f %% | %.1f %% | %.1f %% | %s (%.1f %%) |\n", m == vc::PitchMethod::Mpm ? "MPM" : "Votado", k,
                             20.0 * std::log10 (g), pc (a.hit, a.voiced), pc (a.oct, a.voiced), pc (a.rec, a.voiced), pc (a.fa, a.unv), a.worstName.c_str(), a.worstRpa);
            }

    // Suelo del medidor: la misma medida aplicada a la entrada sin desplazar.
    ShiftAcc base;
    for (const auto& tr : tracks)
        evalShift (tr, tr.x, 0.0f, 0, base);
    long long w20 = 0;
    for (double e : base.errs)
        w20 += e <= 20.0;
    std::printf ("- Suelo del medidor de afinación (entrada sin desplazar): error mediano %.1f c, ≤ 20 c %.1f %%, > 50 c %.1f %% (%zu tramas).\n",
                 percentile (base.errs, 0.5), 100.0 * (double) w20 / std::max<size_t> (1, base.errs.size()),
                 100.0 * (double) base.gross / std::max<size_t> (1, base.errs.size()), base.errs.size());
}
}

int main (int argc, char** argv)
{
    if (argc < 3)
    {
        std::printf ("Uso: VcPocReal <manifiesto> <etiqueta> [carpeta_de_audio]\n");
        return 2;
    }
    const std::string label = argv[2];
    const std::string audioDir = argc > 3 ? argv[3] : "poc_audio";
    std::filesystem::create_directories (audioDir);

    std::vector<Track> tracks;
    {
        std::ifstream man (argv[1]);
        std::string line;
        while (std::getline (man, line))
        {
            const auto p = split (line, '|');
            if (p.size() < 3)
                continue;
            Track tr;
            tr.name = p[0];
            if (! poc::readWavMono (p[1], tr.x, tr.sr))
            {
                std::printf ("No se pudo leer %s\n", p[1].c_str());
                continue;
            }
            for (const auto& r : readCsv (p[2]))
            {
                tr.t.push_back (r[0]);
                tr.f0.push_back (std::max (0.0, r[1]));
            }
            if (p.size() > 3 && ! p[3].empty())
                for (const auto& r : readCsv (p[3]))
                    if (r.size() >= 3)
                        tr.notes.push_back ({ r[0], r[1], r[2] });
            std::vector<double> v;
            for (double f : tr.f0)
                if (f > 0.0)
                    v.push_back (f);
            if (v.size() < 50)
                continue;
            tr.reg = naturalRegister (percentile (v, 0.05));
            tr.medianF0 = percentile (v, 0.5);
            tracks.push_back (std::move (tr));
        }
    }
    double seconds = 0.0;
    std::map<std::string, int> regCount;
    for (const auto& tr : tracks)
    {
        seconds += (double) tr.x.size() / tr.sr;
        regCount[vc::registerName (tr.reg)]++;
    }
    std::printf ("# VcPocReal: %s\n\n%zu pistas, %.1f min. Registro natural (percentil 5 de la F0 anotada): Grave %d, Media %d, Aguda %d.\n\n",
                 label.c_str(), tracks.size(), seconds / 60.0, regCount["Grave"], regCount["Media"], regCount["Aguda"]);

    if (argc > 4 && std::string (argv[4]) == "diag")
    {
        diagnose (tracks);
        return 0;
    }
    if (argc > 4 && std::string (argv[4]) == "escucha")
    {
        runListen (tracks, label, audioDir);
        return 0;
    }
    if (argc > 4 && std::string (argv[4]) == "notas")
    {
        runNotes (tracks);
        return 0;
    }
    if (argc > 4 && std::string (argv[4]) == "lab")
    {
        runLab (tracks);
        return 0;
    }
    if (argc > 4 && std::string (argv[4]) == "escucha3")
    {
        runTrioListen (tracks, label, audioDir);
        return 0;
    }
    if (argc > 4 && std::string (argv[4]) == "metal")
    {
        runMetal (tracks);
        return 0;
    }
    if (argc > 4 && std::string (argv[4]) == "cortes")
    {
        runCuts (tracks);
        return 0;
    }
    if (argc > 4 && std::string (argv[4]) == "humana")
    {
        if (! tracks[0].notes.empty()) runHumanListen (tracks, label, audioDir);
        return 0;
    }
    if (argc > 4 && std::string (argv[4]) == "pista")
    {
        if (! tracks[0].notes.empty()) runTrackLab (tracks);
        return 0;
    }
    if (argc > 4 && std::string (argv[4]) == "escuchap1")
    {
        runTrackListen2 (tracks, label, audioDir);
        return 0;
    }
    if (argc > 4 && std::string (argv[4]) == "vocespista")
    {
        runTrackVoices (tracks);
        return 0;
    }
    if (argc > 4 && std::string (argv[4]) == "escuchapista")
    {
        if (! tracks[0].notes.empty()) runTrackListen (tracks, label, audioDir);
        return 0;
    }
    if (argc > 4 && std::string (argv[4]) == "melismas")
    {
        if (! tracks[0].notes.empty()) runRuns (tracks, argc > 5);
        return 0;
    }
    if (argc > 4 && std::string (argv[4]) == "trio")
    {
        runTrioLab (tracks);
        return 0;
    }
    if (argc > 4 && std::string (argv[4]) == "hq")
    {
        runHq (tracks, label, audioDir);
        return 0;
    }

    //--------------------------------------------------------------------------
    std::printf ("## PoC-1: F0\n\n| Registro | Método | RPA | RCA | Octava | RPA interior | Octava interior | Recall sonoro | Falsa alarma | Peor pista (RPA) |\n|---|---|---|---|---|---|---|---|---|---|\n");
    for (int policy = 0; policy < 2; ++policy)
        for (auto m : { vc::PitchMethod::Mpm, vc::PitchMethod::Yin, vc::PitchMethod::Voted })
        {
            F0Acc a;
            for (const auto& tr : tracks)
                evalTrackF0 (tr, policy == 0 ? tr.reg : vc::Register::Grave, m, a);
            auto pc = [] (long long x, long long y) { return 100.0 * (double) x / (double) std::max (1LL, y); };
            std::printf ("| %s | %s | %.1f %% | %.1f %% | %.2f %% | %.1f %% | %.2f %% | %.1f %% | %.1f %% | %s (%.1f %%) |\n",
                         policy == 0 ? "Natural" : "Grave para todas", m == vc::PitchMethod::Mpm ? "MPM" : m == vc::PitchMethod::Yin ? "YIN" : "Votado",
                         pc (a.hit, a.voiced), pc (a.chroma, a.voiced), pc (a.oct, a.voiced), pc (a.inHit, a.inVoiced), pc (a.inOct, a.inVoiced),
                         pc (a.rec, a.voiced), pc (a.fa, a.unv), a.worstName.c_str(), a.worstRpa);
        }

    //--------------------------------------------------------------------------
    {
        NoteAcc na;
        for (const auto& tr : tracks)
        {
            std::vector<vc::PitchFrame> frames;
            int hop = 0, window = 0;
            F0Acc dummy;
            evalTrackF0 (tr, tr.reg, vc::PitchMethod::Voted, dummy, &frames, &hop, &window);
            evalTrackNotes (tr, frames, hop, window, na);
        }
        if (na.notes > 0)
        {
            std::printf ("\n## PoC-2: notas (anotador 1)\n\n| Notas | Detectadas (exacta) | Detectadas (±1 st) | Decisiones | Decisiones sin nota anotada (±1 st) |\n|---|---|---|---|---|\n"
                         "| %d | %.1f %% | %.1f %% | %d | %d (%.1f %%) |\n",
                         na.notes, 100.0 * na.detected / na.notes, 100.0 * na.detectedTol / na.notes, na.decisions, na.spurious,
                         100.0 * na.spurious / std::max (1, na.decisions));
            std::printf ("\n| Latencia medida desde | Mediana | p75 | p90 |\n|---|---|---|---|\n");
            std::printf ("| Inicio de nota anotado | %.0f ms | %.0f ms | %.0f ms |\n", percentile (na.lat, 0.5), percentile (na.lat, 0.75), percentile (na.lat, 0.9));
            std::printf ("| Inicio de la sonoridad | %.0f ms | %.0f ms | %.0f ms |\n", percentile (na.latVoiced, 0.5), percentile (na.latVoiced, 0.75), percentile (na.latVoiced, 0.9));
            std::printf ("| F0 ya a ±50 c de la nota | %.0f ms | %.0f ms | %.0f ms |\n", percentile (na.latStable, 0.5), percentile (na.latStable, 0.75), percentile (na.latStable, 0.9));
        }
    }

    if (argc > 4 && std::string (argv[4]) == "f0")
        return 0; // solo PoC-1/2

    //--------------------------------------------------------------------------
    std::printf ("\n## PoC-3: PSOLA (registro natural)\n\n| Marca | Intervalo | Error mediano | ≤ 20 c | > 50 c | Nivel | LSD PSOLA | LSD remuestreo | Tramas | Segmentos | > C6 |\n|---|---|---|---|---|---|---|---|---|---|---|\n");
    const float setA[4] = { 2.0f, 4.0f, 7.0f, 12.0f }, setB[4] = { -3.0f, -5.0f, -7.0f, -12.0f };
    std::map<int, std::vector<float>> listen[3]; // pistas de escucha: grave, media, aguda
    std::vector<size_t> order (tracks.size());
    for (size_t i = 0; i < order.size(); ++i)
        order[i] = i;
    std::sort (order.begin(), order.end(), [&] (size_t a, size_t b) { return tracks[a].medianF0 < tracks[b].medianF0; });
    const size_t pick[3] = { order.front(), order[order.size() / 2], order.back() };

    for (auto ch : { vc::PsolaShifter::MarkChoice::Nearest, vc::PsolaShifter::MarkChoice::Causal })
    {
        ShiftAcc acc[8];
        for (size_t k = 0; k < tracks.size(); ++k)
        {
            const auto& tr = tracks[k];
            std::vector<float> A[4], B[4];
            int delay = 0;
            runShift (tr, ch, setA, A, delay);
            runShift (tr, ch, setB, B, delay);
            for (int s = 0; s < 8; ++s)
                evalShift (tr, s < 4 ? A[s] : B[s - 4], s < 4 ? setA[s] : setB[s - 4], delay, acc[s]);
            if (ch == vc::PsolaShifter::MarkChoice::Nearest)
                for (int p = 0; p < 3; ++p)
                    if (pick[p] == k)
                    {
                        listen[p][0] = tr.x;
                        listen[p][4] = A[1];
                        listen[p][7] = A[2];
                        listen[p][12] = A[3];
                        listen[p][-5] = B[1];
                        listen[p][-12] = B[3];
                    }
        }
        for (int s = 0; s < 8; ++s)
        {
            auto& a = acc[s];
            long long w20 = 0;
            for (double e : a.errs)
                w20 += e <= 20.0;
            std::printf ("| %s | %+g | %.1f c | %.1f %% | %.1f %% | %+.1f dB | %.2f dB | %.2f dB | %zu | %d | %lld |\n",
                         ch == vc::PsolaShifter::MarkChoice::Causal ? "Causal" : "Nearest", s < 4 ? setA[s] : setB[s - 4],
                         percentile (a.errs, 0.5), 100.0 * (double) w20 / (double) std::max<size_t> (1, a.errs.size()),
                         100.0 * (double) a.gross / (double) std::max<size_t> (1, a.errs.size()), 10.0 * std::log10 ((a.eout + 1e-20) / (a.ein + 1e-20)),
                         a.segs ? a.lsdP / a.segs : 0.0, a.segs ? a.lsdR / a.segs : 0.0, a.errs.size(), a.segs, a.outOfRange);
        }
    }

    // Escucha: los primeros 15 s de una pista grave, una media y una aguda.
    const char* tag[3] = { "grave", "media", "aguda" };
    for (int p = 0; p < 3; ++p)
    {
        const auto& tr = tracks[pick[p]];
        const size_t len = std::min (tr.x.size(), (size_t) (15.0 * tr.sr));
        auto cut = [&] (const std::vector<float>& v) { return std::vector<float> (v.begin(), v.begin() + (long) len); };
        std::vector<float> chord (len);
        const auto& low = listen[p][p == 0 ? -5 : -12];
        for (size_t i = 0; i < len; ++i)
            chord[i] = tr.x[i] + 0.7f * (listen[p][4][i] + listen[p][7][i] + low[i]);
        float peak = 1.0e-6f, peakIn = 1.0e-6f;
        for (float v : chord)
            peak = std::max (peak, std::abs (v));
        for (size_t i = 0; i < len; ++i)
            peakIn = std::max (peakIn, std::abs (tr.x[i]));
        for (auto& v : chord)
            v *= peakIn / peak;
        std::vector<float> all;
        for (const auto& part : { cut (tr.x), cut (listen[p][4]), cut (listen[p][7]), cut (listen[p][12]), cut (listen[p][-5]), cut (listen[p][-12]), chord })
        {
            all.insert (all.end(), part.begin(), part.end());
            all.insert (all.end(), (size_t) (0.6 * tr.sr), 0.0f);
        }
        const std::string path = audioDir + "/" + label + "_" + tag[p] + "_" + tr.name + ".wav";
        poc::writeWav (path, all, 1, (int) tr.sr);
        std::printf ("\nEscucha (%s, F0 mediana %.0f Hz, registro %s): `%s`", tag[p], tr.medianF0, vc::registerName (tr.reg), path.c_str());
    }
    std::printf ("\nOrden en cada WAV: original, +4, +7, +12, -5, -12, acorde (lead + 3ª M + 5ª + octava abajo; en la grave, 4ª abajo).\n");
    return 0;
}
