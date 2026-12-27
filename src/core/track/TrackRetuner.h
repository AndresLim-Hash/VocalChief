// PoC-10, modo Pista: genera la voz retocada de una pista entera, fuera de tiempo real. Dos métodos (PSOLA con marcas sobre
// toda la pista y HQ) y un acabado común: consonantes y aire originales, nivel y tono de la voz original.
#pragma once

#include "NoteSegmenter.h"
#include "../voice/HqShifter.h"

#include <random>
#include <utility>

namespace vc::track
{
enum class Method { Psola, Hq };

struct RenderOptions
{
    Method method = Method::Psola;
    float timbre = 1.0f;  // escala de formantes
    float human = 0.0f;   // 0-1: afinación y tiempo que se mueven por su cuenta
    unsigned seed = 1;
    bool tone = true;     // iguala el tono al de la voz original
    const std::atomic<bool>* cancel = nullptr; // si pasa a true, el resultado no vale y se vuelve cuanto antes
};

/** Lo que hace una voz en cada trama. `timbre` (escala de formantes) y `gain` vacíos = 1. */
struct VoicePlan
{
    std::vector<float> shift, timbre, gain;
};

namespace detail
{
inline bool stopped (const std::atomic<bool>* c) noexcept { return c != nullptr && c->load (std::memory_order_relaxed); }

inline float cubic (const std::vector<float>& x, double idx) noexcept
{
    const auto i = (long) std::floor (idx);
    if (i < 1 || i + 2 >= (long) x.size())
        return 0.0f;
    const float t = (float) (idx - (double) i), a = x[(size_t) i - 1], b = x[(size_t) i], c = x[(size_t) i + 1], d = x[(size_t) i + 2];
    return (((0.5f * (d - a) + 1.5f * (b - c)) * t + a - 2.5f * b + 2.0f * c - 0.5f * d) * t + 0.5f * (c - a)) * t + b;
}

/** Media móvil centrada de anchura 2r + 1. */
inline void boxSmooth (std::vector<float>& a, int r)
{
    const int n = (int) a.size();
    std::vector<double> sum ((size_t) n + 1, 0.0);
    for (int i = 0; i < n; ++i) sum[(size_t) i + 1] = sum[(size_t) i] + a[(size_t) i];
    for (int i = 0; i < n; ++i)
    {
        const int lo = std::max (0, i - r), hi = std::min (n, i + r + 1);
        a[(size_t) i] = (float) ((sum[(size_t) hi] - sum[(size_t) lo]) / (hi - lo));
    }
}

/** Valor por trama llevado a una muestra, con interpolación lineal. */
inline float at (const std::vector<float>& a, double frame) noexcept
{
    const double f = std::clamp (frame, 0.0, (double) a.size() - 1.0);
    const size_t k = (size_t) f, k1 = std::min (k + 1, a.size() - 1);
    return a[k] + (float) (f - (double) k) * (a[k1] - a[k]);
}

/** Altura sin huecos cortos (hasta 15 ms), interpolada; 0 donde no hay voz. */
inline std::vector<float> filled (const Contour& c)
{
    std::vector<float> p (c.pitch);
    const int gap = (int) std::lround (0.015 / c.hop);
    for (int i = 0, seen = -1000; i < (int) p.size(); ++i)
        if (p[(size_t) i] > 0.0f)
        {
            if (i - seen > 1 && i - seen <= gap + 1)
                for (int j = seen + 1; j < i; ++j)
                    p[(size_t) j] = p[(size_t) seen] + (p[(size_t) i] - p[(size_t) seen]) * (float) (j - seen) / (float) (i - seen);
            seen = i;
        }
    return p;
}

/** PSOLA: marcas de periodo encadenadas por correlación con precisión de fracción de muestra. */
inline std::vector<float> psola (const std::vector<float>& x, double sr, const Contour& c, const std::vector<float>& pitch,
                                 const std::vector<float>& curve, const std::vector<float>& timbres, const std::atomic<bool>* cancel)
{
    const double hop = c.hop * sr;
    std::vector<float> y (x.size(), 0.0f);
    const int n = (int) pitch.size();
    for (int i = 0; i < n && ! stopped (cancel);)
    {
        if (pitch[(size_t) i] <= 0.0f) { ++i; continue; }
        int e = i;
        while (e < n && pitch[(size_t) e] > 0.0f) ++e;
        const double from = i * hop, to = std::min ((double) x.size() - 1.0, (e - 1) * hop);
        const double first = i, last = e - 1;
        auto period = [&] (double s) { return sr / (440.0 * std::pow (2.0, (at (pitch, std::clamp (s / hop, first, last)) - 69.0) / 12.0)); };
        i = e;
        if (to - from < 2.0 * period (from))
            continue;
        // Desfase del centro de energía del ciclo respecto a `m`, en muestras.
        auto offCentre = [&] (double m, double T) {
            double re = 0.0, im = 0.0;
            for (int k = (int) (-T / 2); k <= (int) (T / 2); ++k)
            {
                const double v = cubic (x, m + k), a = 6.283185307179586 * k / T;
                re += v * v * std::cos (a);
                im += v * v * std::sin (a);
            }
            return std::atan2 (im, re) * T / 6.283185307179586;
        };
        std::vector<double> marks;
        double m = from + period (from);
        m += offCentre (m, period (m));
        marks.push_back (m);
        while (m + period (m) < to && ! stopped (cancel))
        {
            const double T = period (m);
            const int half = (int) (0.6 * T), search = std::max (2, (int) std::ceil (0.12 * T));
            auto score = [&] (int lag) {
                double ab = 0.0, bb = 1e-12;
                for (int k = -half; k <= half; ++k)
                {
                    const double a = cubic (x, m + k), b = cubic (x, m + T + lag + k);
                    ab += a * b;
                    bb += b * b;
                }
                return ab / std::sqrt (bb);
            };
            std::vector<double> s;
            for (int lag = -search - 1; lag <= search + 1; ++lag) s.push_back (score (lag));
            const int k = (int) (std::max_element (s.begin() + 1, s.end() - 1) - s.begin());
            const double d = s[(size_t) k - 1] - 2.0 * s[(size_t) k] + s[(size_t) k + 1];
            const double frac = d < -1e-12 ? std::clamp (0.5 * (s[(size_t) k - 1] - s[(size_t) k + 1]) / d, -0.5, 0.5) : 0.0;
            m += T + (k - search - 1) + frac;
            m += 0.02 * offCentre (m, T);
            marks.push_back (m);
        }
        size_t k = 0;
        for (double ts = marks.front(); ts < to;)
        {
            while (k + 1 < marks.size() && std::abs (marks[k + 1] - ts) <= std::abs (marks[k] - ts)) ++k;
            const double r = std::pow (2.0, at (curve, ts / hop) / 12.0), T = period (ts);
            const double L = r > 1.0 ? period (marks[k]) * std::pow (r, -0.6) : period (marks[k]);
            const float timbre = at (timbres, ts / hop);
            for (int j = std::max (0, (int) std::ceil (ts - L)); j <= std::min ((int) x.size() - 1, (int) (ts + L)); ++j)
                y[(size_t) j] += (float) (0.5 + 0.5 * std::cos (3.141592653589793 * (j - ts) / L)) * cubic (x, marks[k] + (j - ts) * timbre);
            ts += T / r;
        }
    }
    return y;
}

inline std::vector<float> hq (const std::vector<float>& x, double sr, const Contour& c, const std::vector<float>& pitch,
                              const std::vector<float>& curve, const std::vector<float>& timbres, const std::atomic<bool>* cancel)
{
    const int step = 64;
    const double hop = c.hop * sr;
    HqShifter s;
    s.prepare (sr, HqShifter::Quality::Short);
    const int delay = s.latencySamples(), lead = s.controlLead();
    std::vector<float> in (x), y;
    in.resize ((x.size() + (size_t) delay) / step * step + 2 * step, 0.0f);
    y.assign (in.size(), 0.0f);
    for (size_t p = 0; p < in.size() && ! stopped (cancel); p += step)
    {
        const double f = ((double) p + step / 2 - lead) / hop;
        const float m = pitch[(size_t) std::clamp ((int) std::lround (f), 0, (int) pitch.size() - 1)];
        s.setVoice (0, true, at (curve, f));
        s.setTimbre (0, at (timbres, f));
        s.setF0Hint (m > 0.0f ? 440.0f * std::pow (2.0f, (m - 69.0f) / 12.0f) : 0.0f);
        float* o[4] = { y.data() + p, nullptr, nullptr, nullptr };
        s.process (in.data() + p, o, step);
    }
    return { y.begin() + delay, y.begin() + delay + (long) x.size() };
}

/** Lleva la envolvente de nivel de `y` a la de `x` en ventanas de unos 30 ms. */
inline void matchLevel (std::vector<float>& y, const std::vector<float>& x, double sr)
{
    std::vector<float> a (x), b (y);
    for (auto* v : { &a, &b })
    {
        for (float& s : *v) s *= s;
        for (int k = 0; k < 2; ++k) boxSmooth (*v, (int) (0.008 * sr));
    }
    for (size_t i = 0; i < y.size(); ++i) a[i] = std::clamp (std::sqrt ((a[i] + 1e-9f) / (b[i] + 1e-9f)), 0.25f, 4.0f);
    boxSmooth (a, (int) (0.004 * sr));
    for (size_t i = 0; i < y.size(); ++i) y[i] *= a[i];
}

constexpr int toneTaps = 255;

/** Filtro (FIR de fase lineal) que iguala el espectro medio de `y` al de `x` donde hay `pitch`, desde 800 Hz y con un máximo de 6 dB. */
inline std::vector<float> toneFilter (const std::vector<float>& y, const std::vector<float>& x, double sr, const Contour& c, const std::vector<float>& pitch,
                       const std::atomic<bool>* cancel)
{
    constexpr double twoPi = 6.283185307179586;
    std::vector<double> centre, gain;
    for (double f = 1000.0; f < std::min (14000.0, 0.42 * sr); f *= 1.26) centre.push_back (f);
    const int len = (int) (0.02 * sr);
    for (double f : centre)
    {
        // Potencia de la banda: correlación con tres senos por banda y ventana, en una de cada 8 tramas sonoras.
        double px = 1e-12, py = 1e-12;
        for (double g : { f / 1.08, f, f * 1.08 })
            for (size_t i = 0; i < pitch.size() && ! stopped (cancel); i += 8)
            {
                const long a = std::lround ((double) i * c.hop * sr) - len / 2;
                if (pitch[i] <= 0.0f || a < 0 || a + len > (long) x.size())
                    continue;
                const double w = twoPi * g / sr, cw = std::cos (w), sw = std::sin (w);
                double re = 1.0, im = 0.0, xr = 0.0, xi = 0.0, yr = 0.0, yi = 0.0;
                for (int k = 0; k < len; ++k)
                {
                    const double u = (double) k / len, h = u * (1.0 - u);
                    const double vx = h * x[(size_t) (a + k)], vy = h * y[(size_t) (a + k)];
                    xr += vx * re; xi += vx * im; yr += vy * re; yi += vy * im;
                    const double t = re * cw - im * sw;
                    im = re * sw + im * cw;
                    re = t;
                }
                px += xr * xr + xi * xi;
                py += yr * yr + yi * yi;
            }
        gain.push_back (std::clamp (10.0 * std::log10 (px / py), -6.0, 6.0));
    }
    auto wanted = [&] (double f) { // dB
        if (f <= 800.0) return 0.0;
        if (f <= centre.front()) return gain.front() * (f - 800.0) / (centre.front() - 800.0);
        for (size_t i = 1; i < centre.size(); ++i)
            if (f <= centre[i]) return gain[i - 1] + (gain[i] - gain[i - 1]) * (f - centre[i - 1]) / (centre[i] - centre[i - 1]);
        return gain.back();
    };
    constexpr int taps = toneTaps, mid = taps / 2, bins = 512;
    std::vector<float> h (taps);
    for (int k = 0; k < taps; ++k)
    {
        double s = 0.0;
        for (int b = 0; b <= bins; ++b)
            s += (b == 0 || b == bins ? 0.5 : 1.0) * std::pow (10.0, wanted (0.5 * sr * b / bins) / 20.0) * std::cos (3.141592653589793 * b * (k - mid) / bins);
        h[(size_t) k] = (float) (s / bins * (0.5 + 0.5 * std::cos (3.141592653589793 * (k - mid) / (mid + 1))));
    }
    return h;
}

inline void applyTone (std::vector<float>& y, const std::vector<float>& h, const std::atomic<bool>* cancel)
{
    constexpr int taps = toneTaps, mid = taps / 2;
    std::vector<float> in ((size_t) mid, 0.0f);
    in.insert (in.end(), y.begin(), y.end());
    in.resize (in.size() + (size_t) mid + 1, 0.0f);
    for (size_t i = 0; i < y.size(); ++i)
    {
        if ((i & 0xffff) == 0 && stopped (cancel))
            return;
        float s = 0.0f;
        for (int k = 0; k < taps; ++k) s += h[(size_t) k] * in[i + (size_t) k];
        y[i] = s;
    }
}
}

/** Trozo [from, to) de la voz de `x` según `plan`, alineado con la entrada. `tone` es el filtro de tono: si llega vacío se calcula
    con ese trozo y se devuelve. Los cortes deben caer donde dice changedPhrases(): ahí suena el original y los trozos empalman. */
inline std::vector<float> renderRange (const std::vector<float>& x, double sr, const Contour& c, const VoicePlan& plan, const RenderOptions& o,
                                       std::vector<float>& tone, size_t from, size_t to)
{
    const size_t n = plan.shift.size();
    const double hop = c.hop * sr;
    const auto pitch = detail::filled (c);
    auto curve = plan.shift;

    std::vector<float> late (n, 0.0f); // retraso propio, en muestras
    if (o.human > 0.0f)
    {
        std::mt19937 rng (o.seed);
        std::normal_distribution<float> white;
        auto drift = [&] (double hz) { // ruido lento de valor eficaz 1
            const float k = (float) std::exp (-6.283185307179586 * hz * c.hop);
            std::vector<float> v (n);
            float a = white (rng), b = white (rng);
            double e = 1e-9;
            for (auto& s : v)
            {
                a = k * a + std::sqrt (1.0f - k * k) * white (rng);
                b = k * b + (1.0f - k) * a;
                s = b;
                e += s * s;
            }
            for (auto& s : v) s = std::clamp (s / (float) std::sqrt (e / (double) n), -2.0f, 2.0f);
            return v;
        };
        const auto tune = drift (0.8), time = drift (0.15);
        for (size_t i = 0; i < n; ++i)
        {
            curve[i] += o.human * 0.08f * tune[i];
            late[i] = o.human * (float) (sr * std::max (0.0, 0.014 + 0.006 * time[i]));
        }
    }

    // Sonoro y presente (por encima del ruido de la pista).
    std::vector<float> voiced (n), present (n), sorted (c.rms);
    std::nth_element (sorted.begin(), sorted.begin() + (long) (n / 10), sorted.end());
    const float floor = std::clamp (3.0f * sorted[n / 10], 0.001f, 0.01f);
    for (size_t i = 0; i < n; ++i)
    {
        voiced[i] = pitch[i] > 0.0f ? 1.0f : 0.0f;
        present[i] = c.rms[i] > floor || pitch[i] > 0.0f ? 1.0f : 0.0f;
    }
    detail::boxSmooth (voiced, std::max (1, (int) std::lround (0.005 / c.hop)));
    detail::boxSmooth (present, std::max (1, (int) std::lround (0.02 / c.hop)));

    // Se calcula con 0,4 s de más a cada lado, para que los métodos lleguen ya en marcha.
    const size_t pad = (size_t) std::lround (0.4 / c.hop), f0 = (size_t) ((double) from / hop), f1 = (size_t) std::ceil ((double) to / hop);
    const size_t fa = f0 > pad ? f0 - pad : 0, fb = std::min (n, f1 + pad);
    const size_t a = std::min (x.size(), (size_t) std::llround ((double) fa * hop)), b = fb >= n ? x.size() : std::min (x.size(), (size_t) std::llround ((double) fb * hop));
    auto part = [&] (const std::vector<float>& v) { return std::vector<float> (v.begin() + (long) fa, v.begin() + (long) fb); };
    const std::vector<float> xs (x.begin() + (long) a, x.begin() + (long) b);
    const auto ps = part (pitch), cs = part (curve);
    std::vector<float> ts (fb - fa, o.timbre);
    if (plan.timbre.size() == n)
        for (size_t i = 0; i < ts.size(); ++i) ts[i] *= plan.timbre[fa + i];

    auto y = o.method == Method::Psola ? detail::psola (xs, sr, c, ps, cs, ts, o.cancel) : detail::hq (xs, sr, c, ps, cs, ts, o.cancel);
    if (o.tone && ! detail::stopped (o.cancel))
    {
        if (tone.size() != (size_t) detail::toneTaps)
        {
            // Las notas con timbre propio no cuentan: igualarlas desharía el cambio.
            auto plain = ps;
            if (plan.timbre.size() == n)
                for (size_t i = 0; i < plain.size(); ++i)
                    if (std::abs (plan.timbre[fa + i] - 1.0f) > 1.0e-4f) plain[i] = 0.0f;
            tone = detail::toneFilter (y, xs, sr, c, plain, o.cancel);
        }
        detail::applyTone (y, tone, o.cancel);
    }
    if (detail::stopped (o.cancel))
        return std::vector<float> (to - from, 0.0f);
    detail::matchLevel (y, xs, sr);

    for (size_t i = 0; i < y.size(); ++i)
    {
        const double f = (double) (a + i) / hop;
        const float w = std::clamp (detail::at (voiced, f), 0.0f, 1.0f);
        y[i] = detail::at (present, f) * (std::sqrt (w) * y[i] + std::sqrt (1.0f - w) * xs[i]);
    }
    std::vector<float> z (to - from);
    for (size_t i = 0; i < z.size(); ++i)
    {
        const size_t k = from + i;
        const double f = (double) k / hop;
        z[i] = o.human > 0.0f ? detail::cubic (y, (double) (k - a) - detail::at (late, f)) : y[k - a];
        if (plan.gain.size() == n) z[i] *= detail::at (plan.gain, f);
    }
    return z;
}

/** Tramos de tramas [primera, última) que hay que volver a calcular para pasar de un plan a otro. Empiezan y acaban justo antes de
    una frase, tras 60 ms o más sin altura: ahí la voz es el original tal cual, también con la variación propia. */
inline std::vector<std::pair<int, int>> changedPhrases (const Contour& c, const VoicePlan& was, const VoicePlan& now)
{
    const auto pitch = detail::filled (c);
    const int n = (int) pitch.size(), gap = (int) std::lround (0.06 / c.hop);
    if (was.shift.size() != now.shift.size() || (int) now.shift.size() != n)
        return { { 0, n } };
    auto value = [] (const std::vector<float>& v, int i) { return v.empty() ? 1.0f : v[(size_t) i]; };
    std::vector<std::pair<int, int>> out;
    int start = 0, silent = 0;
    bool dirty = false;
    auto close = [&] (int end) {
        if (dirty && end > start)
        {
            if (! out.empty() && out.back().second == start) out.back().second = end;
            else                                             out.push_back ({ start, end });
        }
        start = end;
        dirty = false;
    };
    // Los 3 últimos del hueco ya son de la frase siguiente, así que se revisan con ella.
    auto differs = [&] (int i) {
        return std::abs (value (was.gain, i) - value (now.gain, i)) > 1.0e-5f
            || (pitch[(size_t) i] > 0.0f && (std::abs (was.shift[(size_t) i] - now.shift[(size_t) i]) > 1.0e-4f
                                             || std::abs (value (was.timbre, i) - value (now.timbre, i)) > 1.0e-5f));
    };
    int checked = 0;
    for (int i = 0; i < n; ++i)
    {
        if (pitch[(size_t) i] > 0.0f)
        {
            if (silent >= gap)
            {
                for (; checked <= i - 3; ++checked) dirty = dirty || differs (checked);
                close (i - 3);
                dirty = differs (i - 3); // compartida: la interpolación llega a la trama siguiente
            }
            silent = 0;
        }
        else ++silent;
    }
    for (; checked < n; ++checked) dirty = dirty || differs (checked);
    close (n);
    return out;
}

/** Voz de `x` con la transposición `curve` (semitonos por trama), alineada con la entrada. */
inline std::vector<float> render (const std::vector<float>& x, double sr, const Contour& c, std::vector<float> curve, const RenderOptions& o = {})
{
    std::vector<float> tone;
    return renderRange (x, sr, c, { std::move (curve), {}, {} }, o, tone, 0, x.size());
}
}
