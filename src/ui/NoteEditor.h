// Editor de notas del modo Pista (bloque P3): la voz cantada y cada armonía sobre un teclado, con retoques por nota.
#pragma once

#include "../plugin/TrackMode.h"

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <array>
#include <memory>
#include <set>

class NoteEditor : public juce::Component, private juce::ScrollBar::Listener
{
public:
    NoteEditor (vc::TrackMode&, std::function<double()> songSeconds, std::function<bool()> playing);

    /** Lo llama la ventana 20 veces por segundo mientras se ve. */
    void refresh();
    void setLayer (int);                    // 0 = voz cantada, 1-4 = armonías
    void select (std::set<int>);
    int doubtful() const noexcept { return doubts; }
    /** Para la visita guiada: los botones de arriba y los mandos de la nota elegida. */
    juce::Rectangle<int> toolsArea() const { return undoButton.getBounds().getUnion (resetButton.getBounds()); }
    juce::Rectangle<int> inspectorArea() const { return vibrato.getBounds().getUnion (muteButton.getBounds()); }

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    using List = vc::TrackMode::NoteList;
    using Edge = vc::track::Timeline::Edge;
    enum class Drag { None, Pending, Move, Time, Box };

    void scrollBarMoved (juce::ScrollBar*, double start) override;
    void addSlider (juce::Slider&, double lo, double hi, double step, double middle, const char* suffix, std::function<void (vc::TrackMode::VoiceEdit&, float)>);
    void change (const std::function<void (vc::TrackMode::VoiceEdit&)>&); // en las notas elegidas y la capa a la vista
    void commit (List, bool keepSelection = true);
    void moveSelection (int semitones);
    void moveTime (Edge, double seconds);
    std::vector<double> mapShown() const;
    void updateMap();
    vc::track::NoteTime timeShown (const vc::TrackMode::EditNote&) const; // en «Voz», solo si todas las armonías coinciden
    Edge edgeAt (int index, float x) const;
    void cutAt (int index, double seconds);
    void joinSelection();
    void resetSelection();
    void toggleMute();
    void nextDoubtful();
    bool isDoubtful (int index) const; // detectada con poca seguridad y sin corregir
    void zoom (double factor, double around);
    void showAll();
    void centreOnNotes();
    void updateControls();
    void clampView();

    int shownNote (const vc::TrackMode::EditNote&) const; // -1 si esa voz no canta
    bool touched (const vc::TrackMode::EditNote&) const;
    int noteAt (juce::Point<float>) const;
    juce::Rectangle<float> boxOf (int index, int shift = 0) const;
    float xOf (double seconds) const { return (float) roll.getX() + (float) ((seconds - viewStart) * scale); }
    double secondsAt (float x) const { return viewStart + (x - (float) roll.getX()) / scale; }
    float yOf (double note) const { return (float) roll.getY() + (float) ((viewTop - note) * noteHeight); }

    vc::TrackMode& track;
    std::function<double()> songSeconds;
    std::function<bool()> isPlaying;
    std::shared_ptr<const vc::TrackMode::Score> score;
    std::shared_ptr<const List> list;
    vc::TrackMode::Settings settings;
    double takeStart = 0.0, length = 0.0;

    int layer = 1;
    std::set<int> chosen, chosenBefore;
    bool cutting = false;

    juce::Rectangle<int> roll;
    double viewStart = 0.0, scale = 80.0, viewTop = 72.0; // segundos, píxeles por segundo, semitono del borde superior
    static constexpr double noteHeight = 15.0;
    juce::uint32 lastTouch = 0;

    Drag drag = Drag::None;
    juce::Point<float> dragFrom, dragNow;
    int dragShift = 0;
    Edge dragEdge = Edge::Both;
    double dragTime = 0.0;                 // segundos que caben de lo arrastrado
    std::shared_ptr<const List> dragList;  // cómo estaba todo al empezar a mover en el tiempo; `list` es la vista previa
    std::shared_ptr<const List> mappedList;
    std::vector<double> map;               // mapa de tiempo de la capa a la vista
    int mappedLayer = -1;
    std::vector<float> sure;               // confianza de cada nota de `list`
    int doubts = 0;

    std::array<juce::TextButton, 5> layers;
    juce::TextButton undoButton, redoButton, cutButton, joinButton, resetButton, doubtButton, closer, wider, muteButton;
    juce::Slider vibrato, gain, timbre;
    juce::ScrollBar horizontal { false }, vertical { true };
};
