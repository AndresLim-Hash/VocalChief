// VocalChief: ventana de trabajo de la Etapa 5. No es la interfaz final (Etapa 10): da acceso a todos los parámetros y
// muestra el análisis de la voz. Usa los tokens de la familia (SHARED_DESIGN_SYSTEM.md §2).
#pragma once

#include "../plugin/PluginProcessor.h"
#include "NoteEditor.h"

class VocalChiefEditor : public juce::AudioProcessorEditor, private juce::Timer, public juce::FileDragAndDropTarget
{
public:
    explicit VocalChiefEditor (VocalChiefProcessor&);
    ~VocalChiefEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dragging = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dragging = false; repaint(); }
    void filesDropped (const juce::StringArray&, int, int) override;
    void showNotes (bool);

private:
    // El control se declara antes que su conexión: así la conexión se destruye primero.
    template <typename Box, typename Attachment>
    struct Control
    {
        Box box;
        std::unique_ptr<Attachment> attachment;
    };
    using State = juce::AudioProcessorValueTreeState;
    using Choice = Control<juce::ComboBox, State::ComboBoxAttachment>;
    using Fader = Control<juce::Slider, State::SliderAttachment>;
    using Toggle = Control<juce::ToggleButton, State::ButtonAttachment>;
    struct Strip { Choice mode, degrees; Fader semitones, level, pan; };

    void timerCallback() override;
    void addChoice (Choice&, const juce::String& id);
    void addSlider (Fader&, const juce::String& id, juce::Colour);
    juce::Rectangle<int> stripArea (int v) const;
    void paintTrack (juce::Graphics&);

    VocalChiefProcessor& processor;
    Choice engineMode, key, scale, reg, midiMode, output;
    Fader leadLevel, gate, consonants, glide, natural, hardness, variation;
    Toggle align, trackLead, keyFromLive, chordsFromLive;
    juce::TextButton captureButton, placeButton, clearButton, notesButton;
    NoteEditor noteEditor;
    juce::uint32 confirmUntil = 0; // capturar de nuevo borra los retoques: pide un segundo clic
    bool dragging = false;
    std::array<Strip, vc::numVoices> strips;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalChiefEditor)
};
