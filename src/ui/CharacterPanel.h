// Ventana de carácter (Etapa 9): timbre, vibrato, consonantes y respiraciones de cada armonía, y cuatro combinaciones hechas.
#pragma once

#include "../plugin/PluginProcessor.h"

class CharacterPanel : public juce::Component
{
public:
    explicit CharacterPanel (VocalChiefProcessor&);
    void refresh();
    void choose (int combination);          // 0 Natural, 1 Coro, 2 Doble, 3 Contraste
    juce::Rectangle<int> quickArea() const { return quick.front().getBounds().getUnion (quick.back().getBounds()); }
    juce::Rectangle<int> voicesArea() const { return column (0).getUnion (column (3)); }

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using Link = juce::AudioProcessorValueTreeState::SliderAttachment;
    static juce::Rectangle<int> column (int v) { return { 20 + v * 217, 106, 209, 268 }; }
    VocalChiefProcessor& processor;
    std::array<juce::TextButton, 4> quick;
    std::array<juce::Slider, (size_t) vc::numVoices> timbre, vibrato, consonants, breaths;
    std::vector<std::unique_ptr<Link>> links; // después de los mandos: se destruyen antes
};
