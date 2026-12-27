// Filtro de segundo orden (fórmulas RBJ), forma directa II traspuesta. Sin latencia ni reservas.
#pragma once

#include <cmath>

namespace vc
{
struct Biquad
{
    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f, z1 = 0.0f, z2 = 0.0f;

    static Biquad highPass (double sr, double hz) noexcept
    {
        const double w = 6.283185307179586 * hz / sr, c = std::cos (w), al = std::sin (w) * 0.7071067811865476, a0 = 1.0 + al;
        Biquad q;
        q.b0 = q.b2 = (float) ((1.0 + c) * 0.5 / a0);
        q.b1 = (float) (-(1.0 + c) / a0);
        q.a1 = (float) (-2.0 * c / a0);
        q.a2 = (float) ((1.0 - al) / a0);
        return q;
    }

    static Biquad highShelf (double sr, double hz, double dB) noexcept
    {
        const double A = std::pow (10.0, dB / 40.0), w = 6.283185307179586 * hz / sr, c = std::cos (w);
        const double k = 2.0 * std::sqrt (A) * std::sin (w) * 0.7071067811865476;
        const double a0 = (A + 1.0) - (A - 1.0) * c + k;
        Biquad q;
        q.b0 = (float) (A * ((A + 1.0) + (A - 1.0) * c + k) / a0);
        q.b1 = (float) (-2.0 * A * ((A - 1.0) + (A + 1.0) * c) / a0);
        q.b2 = (float) (A * ((A + 1.0) + (A - 1.0) * c - k) / a0);
        q.a1 = (float) (2.0 * ((A - 1.0) - (A + 1.0) * c) / a0);
        q.a2 = (float) (((A + 1.0) - (A - 1.0) * c - k) / a0);
        return q;
    }

    void reset() noexcept { z1 = z2 = 0.0f; }

    float operator() (float x) noexcept
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
};
}
