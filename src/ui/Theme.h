// Colores y letra de la familia, para todas las ventanas del plugin.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_basics/juce_audio_basics.h>

namespace Theme
{
// Tokens neutros y de módulo de la familia (copiados de Reanima/Source/Look.h, commit f8f27c4).
inline const juce::Colour bg { 0xff0c0e12 }, panelTop { 0xff1c2029 }, panel { 0xff151820 }, panelEdge { 0xff2b313d };
inline const juce::Colour well { 0xff08090c }, text { 0xffe6eaf1 }, dim { 0xff8b94a6 };
inline const juce::Colour accent { 0xff3fc8ff }, good { 0xff7be08a }, accent2 { 0xffff9a3c }, violet { 0xffb79bff };
inline const juce::Colour pink { 0xffff86b4 }, silver { 0xffc3cddd }, warning { 0xffffd257 }, danger { 0xffff4d4d };

inline juce::Colour voice (int i)
{
    static const juce::Colour c[] = { accent, good, accent2, violet };
    return c[juce::jlimit (0, 3, i)];
}

inline juce::Font font (float size, bool bold = false)
{
    const int style = bold ? juce::Font::bold : juce::Font::plain;
   #if JUCE_WINDOWS
    return juce::FontOptions ("Segoe UI", size, style);
   #else
    return juce::FontOptions (size, style);
   #endif
}
inline juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }
/** Tamaño en píxeles de letra, como en WAVIDI (font() mide la línea entera). */
inline juce::Font letra (float px, bool bold = false) { return font (px, bold).withPointHeight (px); }
inline juce::Font mayus (float px) { return letra (px, true).withExtraKerningFactor (0.06f); }
inline juce::Font caps (float size) { return font (size, true).withExtraKerningFactor (0.08f); }
inline juce::String noteName (int n) { return n < 0 ? juce::String (juce::String::fromUTF8 ("—")) : juce::MidiMessage::getMidiNoteName (n, true, true, 4); }
}
