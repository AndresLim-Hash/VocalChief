// Respiraciones (RF-VOC-06): qué sonido sin altura es aire y cuál es consonante, trama a trama y sin mirar hacia delante.
// Umbrales medidos con las etiquetas de 200 fragmentos de 20 cantantes (M4Singer). La versión de Pista, que ve la pista
// entera, es track::breaths().
#pragma once

#include <algorithm>
#include <cmath>

namespace vc
{
class BreathDetector
{
public:
    static constexpr float below = -10.0f; // dB respecto a lo cantado

    void prepare (double frameRate) noexcept
    {
        wait = std::max (1, (int) std::lround (0.10 * frameRate));
        const float k = (float) (400.0 / frameRate); // las constantes se midieron a 2,5 ms por trama
        up = std::min (1.0f, 0.02f * k);
        down = std::min (1.0f, 0.005f * k);
        reset();
    }
    void reset() noexcept { since = 1 << 20; known = false; level = -20.0f; }

    /** true si la trama es una respiración: una décima después de la última nota y bastante más débil que lo cantado. */
    bool push (bool voiced, float rms) noexcept
    {
        const float db = 20.0f * std::log10 (std::max (rms, 1.0e-6f));
        if (voiced)
        {
            level = known ? level + (db - level) * (db > level ? up : down) : db;
            known = true;
            since = 0;
            return false;
        }
        since = std::min (since + 1, 1 << 20);
        return since > wait && db < level + below;
    }

private:
    int since = 0, wait = 40;
    float level = -20.0f, up = 0.02f, down = 0.005f;
    bool known = false;
};
}
