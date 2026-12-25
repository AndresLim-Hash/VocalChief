// VocalChief: ventana de diagnóstico de la PoC-9. No es la interfaz final (Etapa 10): muestra lo que llega del host
// para rellenar la matriz de compatibilidad en Ableton. Usa los tokens de la familia (SHARED_DESIGN_SYSTEM.md §2).
#pragma once

#include "../plugin/PluginProcessor.h"

class VocalChiefEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit VocalChiefEditor (VocalChiefProcessor&);
    ~VocalChiefEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override { repaint(); }

    VocalChiefProcessor& processor;
    juce::ComboBox outputMode, midiMode, latency;
    juce::ToggleButton tones { "Tonos de prueba" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> outputAtt, midiAtt, latencyAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> tonesAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalChiefEditor)
};
