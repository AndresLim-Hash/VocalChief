#include "VoiceMap.h"
#include "Theme.h"

void VoiceMap::refresh()
{
    const auto& t = processor.telemetry;
    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
    Moment m { now, -1.0f, {}, processor.chordName() };
    const float f0 = t.leadF0.load();
    if (processor.trackMode())              m.lead = (float) t.leadNote.load();
    else if (t.leadNote.load() >= 0 && f0 > 0.0f) m.lead = 69.0f + 12.0f * std::log2 (f0 / processor.tuningInUse());
    for (int v = 0; v < vc::numVoices; ++v) m.voice[(size_t) v] = t.voiceNote[v].load();
    past.push_back (std::move (m));
    while (! past.empty() && past.front().at < now - seconds) past.pop_front();

    float lo = 200.0f, hi = -1.0f;
    for (const auto& p : past)
    {
        if (p.lead >= 0.0f) { lo = std::min (lo, p.lead); hi = std::max (hi, p.lead); }
        for (int n : p.voice)
            if (n >= 0) { lo = std::min (lo, (float) n); hi = std::max (hi, (float) n); }
    }
    if (hi >= 0.0f)
    {
        // Al menos dos octavas, y se mueve poco a poco para que no salte.
        const float middle = 0.5f * (lo + hi), half = std::max (12.0f, 0.5f * (hi - lo) + 2.0f);
        low += 0.15f * (middle - half - low);
        high += 0.15f * (middle + half - high);
    }
    repaint();
}

void VoiceMap::paint (juce::Graphics& g)
{
    const auto all = getLocalBounds().toFloat();
    g.setColour (Theme::well);
    g.fillRoundedRectangle (all, 4.0f);
    g.reduceClipRegion (getLocalBounds());
    const auto roll = all.withTrimmedTop (15.0f).withTrimmedLeft (26.0f).reduced (0.0f, 2.0f);
    const auto y = [&] (float note) { return roll.getBottom() - (note - low) / (high - low) * roll.getHeight(); };
    g.setFont (Theme::font (10.0f));
    for (int n = (int) std::ceil (low); n <= (int) high; ++n)
        if (n % 12 == 0)
        {
            g.setColour (Theme::panelEdge);
            g.fillRect (roll.getX(), y ((float) n), roll.getWidth(), 1.0f);
            g.setColour (Theme::dim);
            g.drawText (Theme::noteName (n), 3, (int) y ((float) n) - 7, 24, 14, juce::Justification::centredLeft);
        }
    if (past.empty())
        return;
    const double now = past.back().at;
    const auto x = [&] (double at) { return roll.getRight() - (float) ((now - at) / seconds) * roll.getWidth(); };
    bool any = false;
    const auto line = [&] (juce::Colour colour, float thick, bool steps, auto&& note) {
        juce::Path p;
        float before = -1.0f;
        for (const auto& m : past)
        {
            const float n = note (m);
            if (n >= 0.0f)
            {
                any = true;
                if (before < 0.0f) p.startNewSubPath (x (m.at), y (n));
                else
                {
                    if (steps && ! juce::exactlyEqual (n, before)) p.lineTo (x (m.at), y (before));
                    p.lineTo (x (m.at), y (n));
                }
            }
            before = n;
        }
        g.setColour (colour);
        g.strokePath (p, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };
    for (int v = 0; v < vc::numVoices; ++v)
        line (Theme::voice (v), 3.0f, true, [v] (const Moment& m) { return (float) m.voice[(size_t) v]; });
    line (Theme::text, 1.6f, processor.trackMode(), [] (const Moment& m) { return m.lead; });

    // Los acordes, donde cambian.
    juce::String last;
    float free = roll.getX();
    g.setFont (Theme::font (11.0f, true));
    g.setColour (Theme::text);
    for (const auto& m : past)
    {
        if (m.chord == last) continue;
        last = m.chord;
        if (const float at = std::max (free, x (m.at)); m.chord.isNotEmpty() && at < roll.getRight() - 10.0f)
        {
            g.drawText (m.chord, juce::Rectangle<float> (at, 1.0f, 50.0f, 13.0f), juce::Justification::centredLeft);
            free = at + 34.0f;
        }
    }
    if (! any)
    {
        g.setFont (Theme::font (13.0f));
        g.setColour (Theme::dim);
        g.drawText (Theme::u8 (processor.trackMode() ? "Reproduce la canción para ver las voces" : "Canta para ver las voces"), roll, juce::Justification::centred);
    }
}
