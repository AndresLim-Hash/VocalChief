// FFT compleja radix-2 iterativa, sin dependencias. Tablas calculadas en prepare(); transform() no reserva memoria.
#pragma once

#include <cmath>
#include <utility>
#include <vector>

namespace vc
{
struct Cpx
{
    float re = 0.0f, im = 0.0f;
};

class Fft
{
public:
    /** size: potencia de dos. */
    void prepare (int size)
    {
        n = size;
        int bits = 0;
        while ((1 << bits) < n)
            ++bits;
        rev.assign ((size_t) n, 0);
        for (int i = 0; i < n; ++i)
        {
            int r = 0;
            for (int b = 0; b < bits; ++b)
                if (i & (1 << b))
                    r |= 1 << (bits - 1 - b);
            rev[(size_t) i] = r;
        }
        tw.resize ((size_t) (n / 2));
        for (int k = 0; k < n / 2; ++k)
        {
            const double a = -2.0 * 3.14159265358979323846 * k / n;
            tw[(size_t) k] = { (float) std::cos (a), (float) std::sin (a) };
        }
    }

    int size() const noexcept { return n; }

    /** Transformada in situ. La inversa no normaliza (dividir por size()). */
    void transform (Cpx* d, bool inverse) const noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            const int j = rev[(size_t) i];
            if (i < j)
                std::swap (d[i], d[j]);
        }
        for (int len = 2; len <= n; len <<= 1)
        {
            const int half = len >> 1, step = n / len;
            for (int i = 0; i < n; i += len)
                for (int k = 0; k < half; ++k)
                {
                    const Cpx w = tw[(size_t) (k * step)];
                    const float wi = inverse ? -w.im : w.im;
                    Cpx& a = d[i + k];
                    Cpx& b = d[i + k + half];
                    const float tr = b.re * w.re - b.im * wi;
                    const float ti = b.re * wi + b.im * w.re;
                    b.re = a.re - tr;
                    b.im = a.im - ti;
                    a.re += tr;
                    a.im += ti;
                }
        }
    }

private:
    int n = 0;
    std::vector<int> rev;
    std::vector<Cpx> tw;
};
}
