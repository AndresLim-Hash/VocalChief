// Ventana de acordes (Etapa 6): de dónde salen, la progresión escrita y lo que ha ido llegando.
#pragma once

#include "../plugin/PluginProcessor.h"

class ChordPanel : public juce::Component
{
public:
    explicit ChordPanel (VocalChiefProcessor&);

    /** Lo llama la ventana 20 veces por segundo mientras se ve. */
    void refresh();
    juce::Rectangle<int> sourceArea() const { return source.getBounds(); }
    juce::Rectangle<int> writeArea() const { return written.getBounds(); }
    juce::Rectangle<int> songArea() const { return song; }
    juce::Rectangle<int> toolsArea() const { return copyButton.getBounds().getUnion (forgetButton.getBounds()); }
    static juce::String sourceName (int); // cómo se nombra cada fuente

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using State = juce::AudioProcessorValueTreeState;
    void step (int by);
    void say (const juce::String&, bool good);

    VocalChiefProcessor& processor;
    juce::ComboBox source;
    juce::ToggleButton latch, repeat, byMidi;
    juce::TextEditor written;
    juce::Slider firstBar;
    juce::TextButton copyButton, keyButton, forgetButton, backButton, nextButton;
    std::unique_ptr<State::ComboBoxAttachment> sourceLink;
    std::unique_ptr<State::ButtonAttachment> latchLink, byMidiLink;

    juce::Rectangle<int> song;
    juce::String notice;
    bool noticeGood = true;
    juce::uint32 noticeUntil = 0, confirmUntil = 0;
};
