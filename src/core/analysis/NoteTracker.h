// PoC-2: nota decidida (RF-AN-04). Mediana de las últimas tramas (duración mínima), histéresis en semitonos para que el
// vibrato no cambie la nota (umbral que crece con la amplitud de vibrato medida), sin decisiones mientras la altura se mueve (portamento) y una espera breve sin voz antes
// de soltarla (consonantes dentro de un legato).
#pragma once

#include "PitchTracker.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace vc
{
class NoteTracker
{
public:
    struct Params
    {
        float hysteresis = 0.3f;     // semitonos por encima de 0,5 para cambiar de nota
        float minDurationMs = 25.0f; // tramas de la mediana
        float releaseMs = 60.0f;     // sin voz durante este tiempo: no hay nota
        float centreTauMs = 80.0f;   // suavizado del centro de afinación de la nota
        float maxSpread = 0.75f;     // semitonos: con más dispersión en la ventana (portamento) no se decide
        float maxThreshold = 0.95f;  // tope del umbral adaptado al vibrato (un semitono real debe seguir cambiando)
        float extentDecayMs = 300.0f;
    };

    void prepare (double frameRate, Params p = {})
    {
        params = p;
        k = std::clamp ((int) std::lround (p.minDurationMs * frameRate / 1000.0), 1, (int) history.size());
        releaseFrames = std::max (1, (int) std::lround (p.releaseMs * frameRate / 1000.0));
        alpha = (float) (1.0 - std::exp (-1000.0 / (p.centreTauMs * frameRate)));
        extentDecay = (float) std::exp (-1000.0 / (p.extentDecayMs * frameRate));
        reset();
    }

    void reset() noexcept
    {
        current = -1;
        filled = 0;
        pos = 0;
        unvoiced = 0;
        centreValue = 0.0f;
        extent = 0.0f;
        isSettled = false;
    }

    /** Afinación de la canción respecto a La = 440, en semitonos: a 432 es -0,32. Las notas se cuentan desde ella. */
    void setTuning (float semitones) noexcept { reference = 69.0f - semitones; }

    /** Nota MIDI decidida (-1 = ninguna) y centro de afinación en semitonos fraccionarios. */
    int note() const noexcept { return current; }
    float centre() const noexcept { return centreValue; }
    /** false mientras la altura se mueve (portamento, ataque) o no hay voz. */
    bool settled() const noexcept { return isSettled; }

    void push (const PitchFrame& f) noexcept
    {
        if (! f.voiced || f.f0 <= 0.0f)
        {
            if (++unvoiced >= releaseFrames)
                current = -1;
            filled = 0;
            isSettled = false;
            return;
        }
        unvoiced = 0;
        const float s = reference + 12.0f * std::log2 (f.f0 / 440.0f);
        history[(size_t) pos] = s;
        pos = (pos + 1) % k;
        filled = std::min (filled + 1, k);
        if (filled < k)
            return;

        std::copy (history.begin(), history.begin() + k, scratch.begin());
        std::nth_element (scratch.begin(), scratch.begin() + k / 2, scratch.begin() + k);
        const float median = scratch[(size_t) (k / 2)];
        const auto [lo, hi] = std::minmax_element (scratch.begin(), scratch.begin() + k);
        isSettled = *hi - *lo <= params.maxSpread;
        if (! isSettled)
            return; // la voz se está moviendo (portamento, ataque): se mantiene la nota anterior
        if (current < 0)
        {
            current = (int) std::lround (median);
            centreValue = median;
            return;
        }
        // Umbral adaptado al vibrato: la desviación máxima reciente respecto a la nota (envolvente con caída lenta).
        const float threshold = std::clamp (extent + 0.12f, 0.5f + params.hysteresis, params.maxThreshold);
        if (std::abs (median - (float) current) > threshold && (int) std::lround (median) != current)
        {
            current = (int) std::lround (median);
            centreValue = median;
            extent = 0.0f;
        }
        else
        {
            centreValue += alpha * (s - centreValue);
            extent = std::max (std::abs (s - (float) current), extent * extentDecay);
        }
    }

private:
    Params params;
    std::array<float, 64> history {}, scratch {};
    int k = 10, releaseFrames = 24, filled = 0, pos = 0, unvoiced = 0, current = -1;
    bool isSettled = false;
    float reference = 69.0f;
    float alpha = 0.03f, centreValue = 0.0f, extent = 0.0f, extentDecay = 0.99f;
};
}
