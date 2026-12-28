#include "Reference.h"
#include "TrackMode.h"

#include <juce_audio_formats/juce_audio_formats.h>

namespace vc
{
void Reference::prepare (double sampleRate)
{
    if (std::abs (rate.exchange (sampleRate) - sampleRate) < 0.5 || file() == juce::File())
        return;
    load (file()); // está a otra frecuencia
}

void Reference::load (const juce::File& f)
{
    {
        const juce::ScopedLock sl (lock);
        if (f != current) { wanted = false; jump = 0.0; }
        current = f;
        state = (int) Status::Loading;
    }
    ++asked;
    startThread();
    notify();
}

void Reference::remove()
{
    wanted = false;
    std::unique_ptr<Clip> old;
    {
        const juce::ScopedLock sl (lock);
        current = juce::File();
        view.reset();
        state = (int) Status::Empty;
        ++asked;
        const juce::SpinLock::ScopedLockType cl (clipLock);
        std::swap (old, clip);
        at = 0;
    }
    where = 0.0;
}

double Reference::seconds() const noexcept
{
    const double j = jump.load();
    return j >= 0.0 ? j : where.load();
}

void Reference::run()
{
    int done = 0;
    while (! threadShouldExit())
    {
        const int now = asked.load();
        if (now == done) { wait (-1); continue; }
        done = now;
        const auto f = file();
        if (f == juce::File()) continue;
        const double to = rate.load();
        auto next = std::make_unique<Clip>();
        auto shape = std::make_shared<Overview>();
        auto result = Status::BadFile;
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        if (std::unique_ptr<juce::AudioFormatReader> r (formats.createReaderFor (f)); r != nullptr && r->lengthInSamples > 0 && r->numChannels > 0 && r->sampleRate >= 8000.0)
        {
            if ((double) r->lengthInSamples > maxSeconds * r->sampleRate) result = Status::TooLong;
            else
            {
                juce::AudioBuffer<float> raw (2, (int) r->lengthInSamples);
                if (r->read (&raw, 0, raw.getNumSamples(), 0, true, true)) // un archivo mono va a los dos lados
                {
                    next->rate = to;
                    for (int c = 0; c < 2; ++c)
                    {
                        if (std::abs (r->sampleRate - to) < 0.5) { next->data = std::move (raw); break; }
                        const auto y = resampled ({ raw.getReadPointer (c), raw.getReadPointer (c) + raw.getNumSamples() }, r->sampleRate, to);
                        if (c == 0) next->data.setSize (2, (int) y.size());
                        next->data.copyFrom (c, 0, y.data(), (int) y.size());
                    }
                    const int n = next->data.getNumSamples(), points = 1200;
                    shape->seconds = n / to;
                    for (int i = 0; i < points; ++i)
                    {
                        const int from = (int) ((long long) n * i / points), until = std::max (from + 1, (int) ((long long) n * (i + 1) / points));
                        shape->peaks.push_back (from < n ? next->data.getMagnitude (from, std::min (n, until) - from) : 0.0f);
                    }
                    result = n > 0 ? Status::Ready : Status::BadFile;
                }
            }
        }
        std::unique_ptr<Clip> old;
        {
            const juce::ScopedLock sl (lock);
            if (asked.load() != now) continue; // ya se ha pedido otra cosa
            const juce::SpinLock::ScopedLockType cl (clipLock);
            old = std::exchange (clip, result == Status::Ready ? std::move (next) : nullptr);
            if (old != nullptr && clip != nullptr) at = (long long) ((double) at * clip->rate / old->rate);
            at = clip != nullptr ? juce::jlimit (0LL, (long long) clip->data.getNumSamples() - 1, at) : 0;
            view = result == Status::Ready ? shape : nullptr;
            if (result != Status::Ready) wanted = false;
            state = (int) result;
        }
    }
}

//==============================================================================
bool Reference::begin() noexcept
{
    if (! clipLock.tryEnter())
        return false;
    if (clip == nullptr)
    {
        clipLock.exit();
        return false;
    }
    if (fade <= 0.0f)
        if (const double j = jump.exchange (-1.0); j >= 0.0)
            at = juce::jlimit (0LL, (long long) clip->data.getNumSamples() - 1, (long long) std::llround (j * clip->rate));
    where = (double) at / clip->rate;
    return true;
}

void Reference::end() noexcept
{
    where = (double) at / clip->rate;
    clipLock.exit();
}

juce::AudioBuffer<float> Reference::ahead (int n) noexcept
{
    n = (int) std::min ((long long) n, clip->data.getNumSamples() - at);
    if (! wanted.load() || n <= 0)
        return {};
    // Solo se lee: son punteros al archivo, sin copiar ni reservar.
    float* channels[] = { const_cast<float*> (clip->data.getReadPointer (0, (int) at)), const_cast<float*> (clip->data.getReadPointer (1, (int) at)) };
    return { channels, 2, n };
}

void Reference::mix (juce::AudioBuffer<float>& out, int pos, int n) noexcept
{
    const float goal = level.load() <= -59.9f ? 0.0f : juce::Decibels::decibelsToGain (level.load());
    const float step = (float) (1.0 / (0.01 * clip->rate));
    const int size = clip->data.getNumSamples();
    const auto *l = clip->data.getReadPointer (0), *r = clip->data.getReadPointer (1);
    auto *outL = out.getWritePointer (0, pos), *outR = out.getWritePointer (1, pos);
    for (int i = 0; i < n; ++i)
    {
        // Al parar o al saltar se apaga en 10 ms y solo entonces se mueve.
        const bool on = wanted.load (std::memory_order_relaxed) && jump.load (std::memory_order_relaxed) < 0.0;
        if (! on && fade <= 0.0f)
            break;
        fade = juce::jlimit (0.0f, 1.0f, fade + (on ? step : -step));
        gain += (goal - gain) * 0.002f;
        outL[i] += l[at] * fade * gain;
        outR[i] += r[at] * fade * gain;
        if (++at >= size)
        {
            at = 0;
            fade = 0.0f;
            wanted = false;
            break;
        }
    }
}
}
