// Ventana de alternativas (Etapa 8). En Pista, las cuatro soluciones de cada acorde de la canción: elegir una la fija.
// En LIVE, una letra por tipo de acorde.
#pragma once

#include "../plugin/PluginProcessor.h"

#include <map>

class OptionsPanel : public juce::Component
{
public:
    explicit OptionsPanel (VocalChiefProcessor&);

    /** Lo llama la ventana 20 veces por segundo mientras se ve. */
    void refresh();
    void select (int);                      // Pista: el grupo de notas; LIVE: el tipo de acorde
    void choose (int alt);
    void another();                         // cuatro propuestas nuevas para el acorde a la vista
    int selected() const noexcept { return shown; }
    int lit() const noexcept { return on; } // la letra que suena; -1: ninguna de las que se ven
    juce::Rectangle<int> songArea() const { return song; }
    juce::Rectangle<int> cardsArea() const { return card (0).getUnion (card (1)); } // la visita necesita sitio al lado
    juce::Rectangle<int> toolsArea() const { return againButton.getBounds().getUnion (freeAllButton.getBounds()); }
    juce::Rectangle<int> favouritesArea() const { return favourites.front().getBounds().getUnion (favourites.back().getBounds()); }

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    using Track = vc::TrackMode;
    struct Sets { std::vector<int> key; std::vector<Track::Options> rounds; size_t round = 0; }; // lo propuesto para un grupo
    struct Block { juce::Rectangle<float> area; int id = 0; juce::String name; int alt = -1; };

    static juce::Rectangle<int> card (int alt) { return { 20 + alt * 217, 138, 209, 222 }; }
    void refreshTrack();
    void refreshLive();
    void turn (int step);
    void free (bool all);
    void repeat();
    void favourite (int slot);
    void recall (int slot);
    void say (const juce::String&, bool good = true);
    std::vector<int> keyOf (int group) const;
    Sets* current();
    bool same (int group, const std::vector<vc::harmony::Voicing>&) const; // es lo que suena

    VocalChiefProcessor& processor;
    juce::ToggleButton follow;
    juce::TextButton againButton, backButton, nextButton, freeButton, repeatButton, freeAllButton, undoButton, redoButton;
    std::array<juce::TextButton, (size_t) Track::numFavourites> favourites;

    bool tracking = false, following = true;
    std::shared_ptr<const Track::Arranged> arranged, clicked; // `clicked`: el reparto que había al pulsar una letra
    std::map<int, Sets> sets;
    std::vector<Block> blocks;
    double pageFrom = 0.0, pageTo = 0.0, hop = 0.0;
    int shown = -1, frame = -1, on = -1, pressed = -1; // `frame`: por dónde se reconoce el grupo aunque cambie el reparto
    juce::Rectangle<int> song;
    juce::String notice;
    bool noticeGood = true;
    juce::uint32 noticeUntil = 0;
};
