// VocalChief: contenido de la ventana, siempre a 900 x 600; VocalChiefWindow lo amplía o lo reduce. Usa los tokens de la familia (SHARED_DESIGN_SYSTEM.md §2).
#pragma once

#include "../plugin/PluginProcessor.h"
#include "CharacterPanel.h"
#include "ChordPanel.h"
#include "NoteEditor.h"
#include "OptionsPanel.h"
#include "ReferencePanel.h"
#include "Guide.h"
#include "VoiceMap.h"

class VocalChiefEditor : public juce::Component, private juce::Timer, public juce::FileDragAndDropTarget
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
    void showChords (bool);
    void showOptions (bool);
    void showCharacter (bool);
    void showReference (bool);              // solo en la versión independiente
    CharacterPanel& characterPanel() noexcept { return character; }
    static constexpr int width = 900, height = 600;
    OptionsPanel& optionsPanel() noexcept { return options; }
    ChordPanel& chordPanel() noexcept { return chords; }
    enum class Topic { Tour, Live, Notes, Chords, Options, Character };
    void showHelp (Topic);                  // la visita entera, MASTER LINK o el editor de notas
    Guide& helpGuide() noexcept { return guide; }
    static juce::File manual();             // el PDF, o un archivo vacío si no está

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
    struct Strip { Choice mode, degrees; Fader semitones, level, pan; Control<juce::TextButton, State::ButtonAttachment> mute, solo; };

    void timerCallback() override;
    void addChoice (Choice&, const juce::String& id);
    void addSlider (Fader&, const juce::String& id, juce::Colour);
    juce::Rectangle<int> stripArea (int v) const;
    void paintTrack (juce::Graphics&);
    void addTooltips();
    void helpMenu();
    void presetsMenu();
    void savePreset();
    void closePanels();
    static void raise (juce::Component& panel, juce::Component* button);
    bool panelOpen() const { return chords.isVisible() || options.isVisible() || character.isVisible() || base.isVisible(); }
    std::vector<Guide::Step> steps (Topic);

    VocalChiefProcessor& processor;
    Choice engineMode, key, scale, reg, midiMode, output, arrange, arrangeHeight;
    Fader harmonyLevel, leadLevel, gate, consonants, glide, natural, hardness, variation;
    Toggle align, trackLead, keyFromLive;
    juce::TextButton captureButton, placeButton, clearButton, notesButton, chordsButton, optionsButton, characterButton, presetsButton, helpButton, baseButton, playButton;
    NoteEditor noteEditor;
    ChordPanel chords;
    OptionsPanel options;
    CharacterPanel character;
    ReferencePanel base;
    VoiceMap map;
    Guide guide;
    juce::TooltipWindow tooltips { this, 600 };
    juce::uint32 confirmUntil = 0; // capturar de nuevo borra los retoques: pide un segundo clic
    bool dragging = false;
    juce::String presetName;
    std::unique_ptr<juce::AlertWindow> asking;
    std::array<Strip, vc::numVoices> strips;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalChiefEditor)
};

/** La ventana del plugin: el contenido, ampliado o reducido sin deformarse. El tamaño se guarda con el proyecto. */
class VocalChiefWindow : public juce::AudioProcessorEditor
{
public:
    explicit VocalChiefWindow (VocalChiefProcessor&);
    VocalChiefEditor& content() noexcept { return inside; }
    void resized() override;

private:
    VocalChiefProcessor& processor;
    VocalChiefEditor inside;
    bool ready = false;
};
