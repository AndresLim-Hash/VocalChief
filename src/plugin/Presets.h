// Presets (RF-PRE-01): cómo son y cómo se reparten las voces. No tocan la canción (tonalidad, acordes, tesitura, salida ni modo).
// Los de fábrica y los del usuario son el mismo texto: «parámetro=valor», con lo que falte en su valor de fábrica.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace vc
{
class Presets
{
public:
    explicit Presets (juce::AudioProcessorValueTreeState& s) : state (s) {}

    static juce::StringArray factory();
    juce::StringArray user() const;
    void loadFactory (int index);
    bool loadUser (const juce::String& name);
    /** false si el nombre no vale o no se puede escribir. Sustituye al que se llame igual. */
    bool save (const juce::String& name);
    static bool validName (const juce::String& name);

    juce::File folder = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Blackpanda/VocalChief/Presets");

private:
    static juce::StringArray ids();
    void apply (const juce::String& text);
    juce::File fileOf (const juce::String& name) const { return folder.getChildFile (name + ".vcpreset"); }

    juce::AudioProcessorValueTreeState& state;
};
}
