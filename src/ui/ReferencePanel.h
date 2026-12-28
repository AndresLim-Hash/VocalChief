// Ventana de la base (solo en la versión independiente): el archivo que suena de acompañamiento y hace de canción.
#pragma once

#include "../plugin/PluginProcessor.h"

class ReferencePanel : public juce::Component
{
public:
    explicit ReferencePanel (VocalChiefProcessor&);
    void refresh();
    void open (const juce::File& f) { processor.reference.load (f); }
    static bool accepts (const juce::File& f) { return f.hasFileExtension ("wav;aif;aiff;flac;ogg;mp3"); }

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent& e) override { mouseDown (e); }

private:
    void choose();
    VocalChiefProcessor& processor;
    juce::TextButton fileButton, playButton, startButton, removeButton;
    juce::Slider level, tempo;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Rectangle<int> wave { 20, 150, 860, 150 };
};
