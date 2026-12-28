#include "Presets.h"

#include <cmath>
#include <map>

namespace vc
{
namespace
{
// Los intervalos van por su índice en la lista: 9 es el unísono, 11 la 3ª arriba, 13 la 5ª arriba, 2 la 8ª abajo.
constexpr struct { const char *name, *text; } made[] = {
    { "De fábrica", "" },
    { "Tercera arriba", "h1Degrees=11 h1Pan=0 h2Mode=0 h3Mode=0 h4Mode=0" },
    { "Tercera y quinta", "h1Degrees=13 h1Pan=-35 h2Degrees=11 h2Pan=35 h3Mode=0 h4Mode=0" },
    { "Octava grave", "h1Mode=1 h1Semitones=-12 h1Pan=0 h1Timbre=-1 h2Mode=0 h3Mode=0 h4Mode=0" },
    { "Coro pop", "arrange=2 variation=40 h1Pan=-60 h2Pan=60 h3Pan=-30 h4Pan=30" },
    { "Coro soul", "arrange=4 variation=50 h1Vibrato=20 h2Vibrato=15 h3Vibrato=20 h4Vibrato=10" },
    { "Voces de apoyo agudas", "arrange=5 arrangeHeight=1 variation=30 harmonyLevel=-3" },
    { "Coro grande", "arrange=6 variation=60 h1Pan=-80 h2Pan=80 h3Pan=-45 h4Pan=45 h1Timbre=0.6 h2Timbre=-0.6 h3Timbre=0.9 h4Timbre=-0.9 h1Vibrato=20 h2Vibrato=25 h3Vibrato=15 h4Vibrato=20" },
    { "Electrónica dura", "arrange=8 natural=0 glide=0 hardness=100 variation=0" } };
}

juce::StringArray Presets::ids()
{
    juce::StringArray all { "arrange", "arrangeHeight", "harmonyLevel", "consonants", "natural", "glide", "hardness", "variation" };
    for (int v = 1; v <= 4; ++v)
        for (const char* what : { "Mode", "Semitones", "Degrees", "Level", "Pan", "Timbre", "Vibrato", "Consonants", "Breaths" }) all.add ("h" + juce::String (v) + what);
    return all;
}

juce::StringArray Presets::factory()
{
    juce::StringArray names;
    for (const auto& p : made) names.add (juce::String::fromUTF8 (p.name));
    return names;
}

juce::StringArray Presets::user() const
{
    juce::StringArray names;
    for (const auto& f : folder.findChildFiles (juce::File::findFiles, false, "*.vcpreset")) names.add (f.getFileNameWithoutExtension());
    names.sortNatural();
    return names;
}

void Presets::apply (const juce::String& text)
{
    std::map<juce::String, float> wanted;
    for (const auto& item : juce::StringArray::fromTokens (text, " \r\n\t", ""))
        if (item.containsChar ('='))
            wanted[item.upToFirstOccurrenceOf ("=", false, false)] = item.fromFirstOccurrenceOf ("=", false, false).getFloatValue();
    for (const auto& id : ids())
        if (auto* p = state.getParameter (id))
        {
            const auto it = wanted.find (id);
            const float value = it != wanted.end() && std::isfinite (it->second) ? juce::jlimit (0.0f, 1.0f, p->convertTo0to1 (it->second)) : p->getDefaultValue();
            if (std::abs (value - p->getValue()) < 1.0e-6f) continue;
            p->beginChangeGesture();
            p->setValueNotifyingHost (value);
            p->endChangeGesture();
        }
}

void Presets::loadFactory (int index)
{
    if (juce::isPositiveAndBelow (index, (int) std::size (made))) apply (made[index].text);
}

bool Presets::loadUser (const juce::String& name)
{
    const auto f = fileOf (name);
    if (! validName (name) || ! f.existsAsFile() || f.getSize() > 65536)
        return false;
    apply (f.loadFileAsString());
    return true;
}

bool Presets::validName (const juce::String& name)
{
    return name.trim().isNotEmpty() && name.length() <= 60 && ! name.startsWithChar ('.') && juce::File::createLegalFileName (name) == name;
}

bool Presets::save (const juce::String& name)
{
    if (! validName (name) || ! folder.createDirectory())
        return false;
    juce::StringArray lines;
    for (const auto& id : ids())
        if (const auto* value = state.getRawParameterValue (id)) lines.add (id + "=" + juce::String (value->load()));
    return fileOf (name).replaceWithText (lines.joinIntoString ("\n"));
}
}
