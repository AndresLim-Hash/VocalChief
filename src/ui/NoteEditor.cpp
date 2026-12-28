#include "NoteEditor.h"
#include "Theme.h"

#include <cmath>

using Track = vc::TrackMode;

namespace
{
juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }
constexpr int keysWidth = 46, rulerHeight = 18, barSize = 12, inspectorTop = 442;
}

NoteEditor::NoteEditor (Track& t, std::function<double()> now, std::function<bool()> playing)
    : track (t), songSeconds (std::move (now)), isPlaying (std::move (playing))
{
    setOpaque (true);
    setWantsKeyboardFocus (true);
    auto button = [this] (juce::TextButton& b, const char* text, std::function<void()> f) {
        b.setButtonText (u8 (text));
        b.setColour (juce::TextButton::buttonColourId, Theme::well);
        b.setColour (juce::TextButton::textColourOffId, Theme::text);
        b.setColour (juce::TextButton::textColourOnId, Theme::bg);
        b.setColour (juce::ComboBox::outlineColourId, Theme::panelEdge);
        b.setWantsKeyboardFocus (false); // las teclas son siempre del editor
        b.onClick = std::move (f);
        addAndMakeVisible (b);
    };
    static const char* names[] = { "Voz", "H1", "H2", "H3", "H4" };
    for (int i = 0; i < 5; ++i)
    {
        button (layers[(size_t) i], names[i], [this, i] { setLayer (i); });
        layers[(size_t) i].setColour (juce::TextButton::buttonOnColourId, i == 0 ? Theme::silver : Theme::voice (i - 1));
    }
    button (undoButton, "Deshacer", [this] { track.undo(); refresh(); });
    button (redoButton, "Rehacer", [this] { track.redo(); refresh(); });
    button (cutButton, "Cortar", [this] { cutting = ! cutting; updateControls(); repaint(); });
    cutButton.setColour (juce::TextButton::buttonOnColourId, Theme::warning);
    button (joinButton, "Unir", [this] { joinSelection(); });
    button (resetButton, "Restaurar", [this] { resetSelection(); });
    button (doubtButton, "Dudosas", [this] { nextDoubtful(); });
    button (wider, "–", [this] { zoom (1.0 / 1.5, viewStart + 0.5 * roll.getWidth() / scale); });
    button (closer, "+", [this] { zoom (1.5, viewStart + 0.5 * roll.getWidth() / scale); });
    button (muteButton, "Silenciar", [this] { toggleMute(); });
    muteButton.setColour (juce::TextButton::buttonOnColourId, Theme::danger);

    addSlider (vibrato, 0.0, 200.0, 1.0, 100.0, " %", [] (Track::VoiceEdit& e, float v) { e.vibrato = v * 0.01f; });
    addSlider (gain, Track::minGain, Track::maxGain, 0.5, 0.0, " dB", [] (Track::VoiceEdit& e, float v) { e.gain = v; });
    addSlider (timbre, -Track::maxTimbre, Track::maxTimbre, 0.1, 0.0, "", [] (Track::VoiceEdit& e, float v) { e.timbre = v; });
    layers[0].setTooltip (u8 ("Las notas que has cantado. Corregir una aquí cambia todas las armonías."));
    for (int i = 1; i < 5; ++i) layers[(size_t) i].setTooltip (u8 ("Lo que canta H") + juce::String (i) + u8 (". Corregir una nota aquí solo cambia esta voz."));
    undoButton.setTooltip (u8 ("Deshace el último retoque (Ctrl+Z)."));
    redoButton.setTooltip (u8 ("Rehace el retoque deshecho (Ctrl+Y)."));
    cutButton.setTooltip (u8 ("Pulsa después sobre una nota para partirla en dos. También con doble clic en la nota."));
    joinButton.setTooltip (u8 ("Une las notas seleccionadas en una. Con una sola, la une a la siguiente."));
    resetButton.setTooltip (u8 ("Quita los retoques de las notas seleccionadas. Sin selección, los quita todos."));
    doubtButton.setTooltip (u8 ("Va a la siguiente nota que puede estar mal reconocida, de las marcadas en amarillo. Escúchala y, si hace falta, corrígela en «Voz»."));
    wider.setTooltip ("Aleja la vista.");
    closer.setTooltip ("Acerca la vista.");
    muteButton.setTooltip (u8 ("Calla las notas seleccionadas en esta voz (Supr)."));
    vibrato.setTooltip (u8 ("Vibrato y movimiento de las notas seleccionadas. 100 %: como lo cantaste. Doble clic: valor normal."));
    gain.setTooltip (u8 ("Volumen de las notas seleccionadas. Doble clic: valor normal."));
    timbre.setTooltip (u8 ("Timbre de las notas seleccionadas: a la derecha, más claro; a la izquierda, más oscuro. Doble clic: valor normal."));
    for (auto* b : { &horizontal, &vertical })
    {
        b->setAutoHide (false);
        b->setColour (juce::ScrollBar::thumbColourId, Theme::panelEdge.brighter (0.3f));
        b->addListener (this);
        addAndMakeVisible (*b);
    }
}

void NoteEditor::addSlider (juce::Slider& s, double lo, double hi, double step, double middle, const char* suffix, std::function<void (Track::VoiceEdit&, float)> set)
{
    s.setSliderStyle (juce::Slider::LinearHorizontal);
    s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 58, 20);
    s.setRange (lo, hi, step);
    s.setValue (middle, juce::dontSendNotification);
    s.setDoubleClickReturnValue (true, middle);
    s.setTextValueSuffix (u8 (suffix));
    s.setScrollWheelEnabled (false);
    s.setColour (juce::Slider::trackColourId, Theme::silver.withAlpha (0.7f));
    s.setColour (juce::Slider::backgroundColourId, Theme::well);
    s.setColour (juce::Slider::thumbColourId, Theme::silver);
    s.setColour (juce::Slider::textBoxTextColourId, Theme::text);
    s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    // Un arrastre es un solo paso de deshacer; el doble clic y el texto escrito, también.
    auto apply = [this, &s, set] { change ([&] (Track::VoiceEdit& e) { set (e, (float) s.getValue()); }); };
    s.onDragEnd = apply;
    s.onValueChange = [&s, apply] { if (! s.isMouseButtonDown()) apply(); };
    addAndMakeVisible (s);
}

void NoteEditor::resized()
{
    auto top = juce::Rectangle<int> (20, 4, getWidth() - 40, 26);
    for (auto& b : layers) { b.setBounds (top.removeFromLeft (44)); top.removeFromLeft (4); }
    top.removeFromLeft (14);
    for (auto* b : { &undoButton, &redoButton }) { b->setBounds (top.removeFromLeft (78)); top.removeFromLeft (4); }
    top.removeFromLeft (14);
    cutButton.setBounds (top.removeFromLeft (66));
    top.removeFromLeft (4);
    joinButton.setBounds (top.removeFromLeft (56));
    top.removeFromLeft (4);
    resetButton.setBounds (top.removeFromLeft (84));
    top.removeFromLeft (14);
    doubtButton.setBounds (top.removeFromLeft (110));
    closer.setBounds (top.removeFromRight (30));
    top.removeFromRight (4);
    wider.setBounds (top.removeFromRight (30));

    roll = { 20 + keysWidth, 36 + rulerHeight, getWidth() - 40 - keysWidth - barSize - 4, inspectorTop - 10 - barSize - 4 - 36 - rulerHeight };
    horizontal.setBounds (roll.getX(), roll.getBottom() + 4, roll.getWidth(), barSize);
    vertical.setBounds (roll.getRight() + 4, roll.getY(), barSize, roll.getHeight());

    vibrato.setBounds (190, inspectorTop + 34, 190, 24);
    gain.setBounds (400, inspectorTop + 34, 190, 24);
    timbre.setBounds (610, inspectorTop + 34, 170, 24);
    muteButton.setBounds (794, inspectorTop + 34, 74, 24);
}

//==============================================================================
void NoteEditor::refresh()
{
    const auto s = track.score();
    const auto l = track.notes();
    const auto view = track.overview();
    settings = track.settings();
    if (view != nullptr) takeStart = view->start;
    if (s != score)
    {
        score = s;
        list = l;
        chosen.clear();
        drag = Drag::None;
        length = view != nullptr ? view->seconds : 0.0;
        if (score != nullptr) showAll();
    }
    else if (l != list && drag != Drag::Move && drag != Drag::Time)
    {
        if (l == nullptr || list == nullptr || l->size() != list->size()) chosen.clear();
        list = l;
    }
    updateMap();
    // Con la canción en marcha, la vista sigue al cursor salvo que se esté tocando.
    if (score != nullptr && isPlaying() && drag == Drag::None && juce::Time::getMillisecondCounter() - lastTouch > 3000)
    {
        const double at = songSeconds() - takeStart, width = roll.getWidth() / scale;
        if (at >= 0.0 && at <= length && (at < viewStart || at > viewStart + width)) viewStart = at - 0.05 * width;
    }
    clampView();
    updateControls();
    repaint();
}

void NoteEditor::updateMap()
{
    if (mappedList == list && mappedLayer == layer)
        return;
    if (mappedList != list)
    {
        sure.clear();
        doubts = 0;
        if (list != nullptr && score != nullptr)
            for (const auto& n : *list)
            {
                sure.push_back (vc::track::confidence (score->contour, n.sung, score->tuning));
                doubts += ! n.corrected && sure.back() < vc::track::doubtful;
            }
    }
    map = mapShown();
    mappedList = list;
    mappedLayer = layer;
}

void NoteEditor::setLayer (int l)
{
    layer = juce::jlimit (0, 4, l);
    updateMap();
    centreOnNotes();
    updateControls();
    repaint();
}

void NoteEditor::select (std::set<int> s)
{
    chosen = std::move (s);
    updateControls();
    repaint();
}

bool NoteEditor::isDoubtful (int i) const
{
    return list != nullptr && sure.size() == list->size() && juce::isPositiveAndBelow (i, (int) sure.size()) && ! (*list)[(size_t) i].corrected && sure[(size_t) i] < vc::track::doubtful;
}

void NoteEditor::nextDoubtful()
{
    if (list == nullptr || list->empty()) return;
    const int n = (int) list->size(), from = chosen.empty() ? -1 : *chosen.begin();
    for (int k = 1; k <= n; ++k)
        if (const int i = (from + k + n) % n; isDoubtful (i))
        {
            if (layer != 0) setLayer (0); // se corrigen en la voz cantada
            select ({ i });
            const auto& s = (*list)[(size_t) i].sung;
            const double at = s.first * score->contour.hop, width = roll.getWidth() / scale;
            if (at < viewStart || at > viewStart + 0.9 * width) viewStart = at - 0.3 * width;
            const double rows = roll.getHeight() / noteHeight;
            if (s.midi > viewTop - 1.0 || s.midi < viewTop - rows + 1.0) viewTop = s.midi + 0.5 * rows;
            lastTouch = juce::Time::getMillisecondCounter();
            clampView();
            repaint();
            return;
        }
}

void NoteEditor::showAll()
{
    scale = juce::jlimit (4.0, 400.0, roll.getWidth() / juce::jlimit (1.0, 12.0, length + 0.2));
    viewStart = list != nullptr && ! list->empty() ? list->front().sung.first * score->contour.hop - 0.3 : 0.0;
    centreOnNotes();
}

void NoteEditor::centreOnNotes()
{
    if (list == nullptr || list->empty())
        return;
    // Primero, las notas a la vista; si no hay, todas.
    std::vector<int> v;
    for (int pass = 0; pass < 2 && v.empty(); ++pass)
        for (const auto& n : *list)
        {
            const double at = n.sung.first * score->contour.hop + timeShown (n).on;
            const int note = shownNote (n);
            if (pass == 0 && (at < viewStart || at > viewStart + roll.getWidth() / scale)) continue;
            v.push_back (note >= 0 ? note : n.sung.midi);
        }
    const auto [lo, hi] = std::minmax_element (v.begin(), v.end());
    viewTop = 0.5 * (*lo + *hi) + 0.5 * roll.getHeight() / noteHeight;
    clampView();
}

void NoteEditor::clampView()
{
    const double width = roll.getWidth() / scale, height = roll.getHeight() / noteHeight;
    viewStart = juce::jlimit (-0.5, std::max (-0.5, length + 0.5 - width), viewStart);
    viewTop = juce::jlimit (20.0 + height, 110.0, viewTop);
    horizontal.setRangeLimits (-0.5, std::max (length + 0.5, width - 0.5), juce::dontSendNotification);
    horizontal.setCurrentRange (viewStart, width, juce::dontSendNotification);
    vertical.setRangeLimits (-110.0, -20.0, juce::dontSendNotification);
    vertical.setCurrentRange (-viewTop, height, juce::dontSendNotification);
}

void NoteEditor::zoom (double factor, double around)
{
    const double old = scale;
    scale = juce::jlimit (4.0, 1200.0, scale * factor);
    viewStart = around - (around - viewStart) * old / scale;
    lastTouch = juce::Time::getMillisecondCounter();
    clampView();
    repaint();
}

void NoteEditor::scrollBarMoved (juce::ScrollBar* bar, double start)
{
    (bar == &horizontal ? viewStart : viewTop) = bar == &horizontal ? start : -start;
    lastTouch = juce::Time::getMillisecondCounter();
    repaint();
}

void NoteEditor::updateControls()
{
    for (int i = 0; i < 5; ++i) layers[(size_t) i].setToggleState (i == layer, juce::dontSendNotification);
    undoButton.setEnabled (track.canUndo());
    redoButton.setEnabled (track.canRedo());
    doubtButton.setButtonText (doubts > 0 ? "Dudosas: " + juce::String (doubts) : juce::String ("Sin dudas"));
    doubtButton.setEnabled (doubts > 0);
    cutButton.setToggleState (cutting, juce::dontSendNotification);
    const bool any = list != nullptr && ! chosen.empty() && *chosen.rbegin() < (int) list->size();
    const bool sings = any && shownNote ((*list)[(size_t) *chosen.begin()]) >= 0;
    joinButton.setEnabled (any && (chosen.size() > 1 || *chosen.begin() + 1 < (int) list->size()));
    resetButton.setEnabled (track.edited());
    resetButton.setButtonText (any ? "Restaurar" : "Rest. todo");
    for (auto* c : std::initializer_list<juce::Component*> { &vibrato, &gain, &timbre, &muteButton }) c->setEnabled (sings);
    for (auto* s : { &vibrato, &gain, &timbre })
        if (s->isMouseButtonDown() || s->hasKeyboardFocus (true)) return;
    const auto e = any ? (*list)[(size_t) *chosen.begin()].voice[(size_t) std::max (0, layer - 1)] : Track::VoiceEdit();
    vibrato.setValue (100.0 * e.vibrato, juce::dontSendNotification);
    gain.setValue (e.gain, juce::dontSendNotification);
    timbre.setValue (e.timbre, juce::dontSendNotification);
    muteButton.setToggleState (e.mute, juce::dontSendNotification);
}

//==============================================================================
int NoteEditor::shownNote (const Track::EditNote& n) const { return layer == 0 ? n.sung.midi : Track::noteFor (settings, *score, layer - 1, n, map); }

bool NoteEditor::touched (const Track::EditNote& n) const
{
    if (layer > 0) return n.voice[(size_t) (layer - 1)] != Track::VoiceEdit();
    return n.corrected || timeShown (n) != vc::track::NoteTime();
}

vc::track::NoteTime NoteEditor::timeShown (const Track::EditNote& n) const
{
    if (layer > 0) return n.voice[(size_t) (layer - 1)].time;
    for (const auto& v : n.voice)
        if (! (v.time == n.voice[0].time)) return {};
    return n.voice[0].time;
}

/** Mapa de la capa a la vista. En «Voz» sale de la primera armonía, si todas llevan los mismos tiempos. */
std::vector<double> NoteEditor::mapShown() const
{
    if (list == nullptr || score == nullptr)
        return {};
    if (layer == 0)
        for (const auto& n : *list)
            for (const auto& v : n.voice)
                if (! (v.time == n.voice[0].time)) return {};
    return Track::timeMap (*list, *score, std::max (0, layer - 1));
}

/** Los extremos de la nota cambian su duración; el centro la mueve. */
NoteEditor::Edge NoteEditor::edgeAt (int index, float x) const
{
    const auto box = boxOf (index);
    const float reach = std::min (7.0f, box.getWidth() * 0.25f);
    return x < box.getX() + reach ? Edge::Start : x > box.getRight() - reach ? Edge::End : Edge::Both;
}

juce::Rectangle<float> NoteEditor::boxOf (int index, int shift) const
{
    const auto& n = (*list)[(size_t) index];
    const int note = shownNote (n);
    const auto t = timeShown (n);
    const float x0 = xOf (n.sung.first * score->contour.hop + t.on), x1 = xOf ((n.sung.last + 1) * score->contour.hop + t.off);
    return { x0, yOf ((note >= 0 ? note : n.sung.midi) + shift + 0.5), std::max (3.0f, x1 - x0 - 1.0f), (float) noteHeight };
}

int NoteEditor::noteAt (juce::Point<float> p) const
{
    if (list == nullptr || score == nullptr || ! roll.toFloat().contains (p))
        return -1;
    for (int i = 0; i < (int) list->size(); ++i)
        if (shownNote ((*list)[(size_t) i]) >= 0 && boxOf (i).expanded (1.0f, 2.0f).contains (p)) return i;
    if (layer > 0) // los demás trozos de una nota partida por un cambio de acorde
    {
        const double frame = secondsAt (p.x) / score->contour.hop;
        const int there = (int) (map.empty() ? frame : vc::track::detail::at (map, frame));
        for (int i = 0; i < (int) list->size(); ++i)
            for (const auto& piece : Track::pieces (settings, *score, layer - 1, (*list)[(size_t) i], map))
                if (piece.note >= 0 && there >= piece.first && there <= piece.last && std::abs (p.y - yOf (piece.note)) < 0.5f * (float) noteHeight + 2.0f) return i;
    }
    return -1;
}

void NoteEditor::commit (List next, bool keepSelection)
{
    if (! keepSelection) chosen.clear();
    track.edit (std::move (next));
    list = track.notes();
    updateMap();
    lastTouch = juce::Time::getMillisecondCounter();
    updateControls();
    repaint();
}

void NoteEditor::change (const std::function<void (Track::VoiceEdit&)>& f)
{
    if (list == nullptr || chosen.empty())
        return;
    auto next = *list;
    for (int i : chosen)
        if (juce::isPositiveAndBelow (i, (int) next.size()))
            for (int v = 0; v < Track::numVoices; ++v)
                if (layer == 0 || v == layer - 1) f (next[(size_t) i].voice[(size_t) v]);
    commit (std::move (next));
}

void NoteEditor::moveSelection (int semitones)
{
    if (list == nullptr || score == nullptr || semitones == 0)
        return;
    auto next = *list;
    for (int i : chosen)
    {
        if (! juce::isPositiveAndBelow (i, (int) next.size()))
            continue;
        auto& n = next[(size_t) i];
        const int note = shownNote (n);
        if (note < 0)
            continue;
        const int to = juce::jlimit (24, 96, note + semitones);
        if (layer == 0)
        {
            n.sung.midi = to;
            n.corrected = to != juce::roundToInt (n.sung.centre - score->tuning);
        }
        else // de vuelta en la nota propuesta, deja de estar fijada y vuelve a seguir a la tonalidad y al intervalo
            n.voice[(size_t) (layer - 1)].note = to == Track::noteFor (settings, *score, layer - 1, n, map, true) ? -1 : to;
    }
    commit (std::move (next));
}

void NoteEditor::moveTime (Edge edge, double seconds)
{
    if (list == nullptr || score == nullptr || chosen.empty())
        return;
    auto next = *list;
    if (std::abs (Track::moveTime (next, *score, chosen, layer - 1, edge, seconds)) > 1.0e-6)
        commit (std::move (next));
}

void NoteEditor::cutAt (int index, double at)
{
    if (list == nullptr || score == nullptr)
        return;
    auto next = *list;
    const auto times = mapShown();
    const double frame = at / score->contour.hop;
    if (Track::cut (next, *score, index, juce::roundToInt (times.empty() ? frame : vc::track::detail::at (times, frame))))
    {
        chosen = { index + 1 };
        commit (std::move (next));
    }
}

void NoteEditor::joinSelection()
{
    if (list == nullptr || score == nullptr || chosen.empty())
        return;
    const int first = *chosen.begin(), last = chosen.size() > 1 ? *chosen.rbegin() : first + 1;
    auto next = *list;
    if (Track::join (next, *score, first, last))
    {
        chosen = { first };
        commit (std::move (next));
    }
}

/** Las notas elegidas vuelven a la propuesta en la capa a la vista; sin selección, vuelve todo. */
void NoteEditor::resetSelection()
{
    if (list == nullptr || score == nullptr)
        return;
    if (chosen.empty())
    {
        auto all = score->automatic;
        Track::setPicks (all, Track::picksOf (*list)); // las alternativas elegidas no son retoques de notas
        commit (std::move (all), false);
        return;
    }
    auto next = *list;
    Track::resetTime (next, *score, chosen, layer - 1);
    for (int i : chosen)
    {
        if (! juce::isPositiveAndBelow (i, (int) next.size()))
            continue;
        auto& n = next[(size_t) i];
        if (layer > 0) { n.voice[(size_t) (layer - 1)] = {}; continue; }
        n.voice = {};
        n.sung.midi = juce::roundToInt (n.sung.centre - score->tuning);
        n.corrected = false;
        for (const auto& a : score->automatic) // sin cortes ni uniones, la nota original exacta
            if (a.sung.first == n.sung.first && a.sung.last == n.sung.last) { const auto picks = n.picks; n = a; n.picks = picks; }
    }
    commit (std::move (next));
}

void NoteEditor::toggleMute()
{
    if (list == nullptr || chosen.empty() || *chosen.begin() >= (int) list->size())
        return;
    const bool on = ! (*list)[(size_t) *chosen.begin()].voice[(size_t) std::max (0, layer - 1)].mute;
    change ([on] (Track::VoiceEdit& e) { e.mute = on; });
}

//==============================================================================
void NoteEditor::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();
    lastTouch = juce::Time::getMillisecondCounter();
    drag = Drag::None;
    if (list == nullptr || ! roll.contains (e.getPosition()))
        return;
    dragFrom = dragNow = e.position;
    dragShift = 0;
    dragTime = 0.0;
    const int hit = noteAt (e.position);
    if (hit >= 0) dragEdge = edgeAt (hit, e.position.x);
    if (hit >= 0 && cutting)
    {
        cutAt (hit, secondsAt (e.position.x));
        return;
    }
    const bool add = e.mods.isShiftDown() || e.mods.isCommandDown();
    if (hit < 0)
    {
        if (! add) chosen.clear();
        chosenBefore = chosen;
        drag = Drag::Box;
    }
    else
    {
        if (add && chosen.count (hit) > 0) chosen.erase (hit);
        else
        {
            if (! add && chosen.count (hit) == 0) chosen.clear();
            chosen.insert (hit);
            drag = Drag::Pending;
        }
    }
    updateControls();
    repaint();
}

void NoteEditor::mouseDrag (const juce::MouseEvent& e)
{
    dragNow = e.position;
    lastTouch = juce::Time::getMillisecondCounter();
    if (drag == Drag::Pending)
    {
        // El primer movimiento decide: en horizontal, tiempo; en vertical, nota. En los extremos, siempre tiempo.
        const int dx = std::abs (e.getDistanceFromDragStartX()), dy = std::abs (e.getDistanceFromDragStartY());
        if (dx > 4 && (dx > dy || dragEdge != Edge::Both))
        {
            drag = Drag::Time;
            dragList = list;
        }
        else if (dy > 4 && (dragEdge == Edge::Both || dy > 2 * dx + 8)) drag = Drag::Move;
    }
    if (drag == Drag::Time && dragList != nullptr && score != nullptr)
    {
        auto next = std::make_shared<List> (*dragList);
        dragTime = Track::moveTime (*next, *score, chosen, layer - 1, dragEdge, (dragNow.x - dragFrom.x) / scale);
        list = next;
    }
    if (drag == Drag::Move) dragShift = juce::roundToInt ((dragFrom.y - dragNow.y) / noteHeight);
    if (drag == Drag::Box)
    {
        const auto box = juce::Rectangle<float> (dragFrom, dragNow);
        chosen = chosenBefore;
        for (int i = 0; i < (int) list->size(); ++i)
            if (shownNote ((*list)[(size_t) i]) >= 0 && boxOf (i).intersects (box)) chosen.insert (i);
        updateControls();
    }
    repaint();
}

void NoteEditor::mouseUp (const juce::MouseEvent& e)
{
    const auto was = std::exchange (drag, Drag::None);
    const int shift = std::exchange (dragShift, 0);
    if (was == Drag::Time && dragList != nullptr)
    {
        auto next = *list;
        list = std::exchange (dragList, nullptr);
        if (std::abs (dragTime) > 1.0e-6) commit (std::move (next));
    }
    else if (was == Drag::Move)
        moveSelection (shift);
    else if (was == Drag::Pending && ! e.mods.isShiftDown() && ! e.mods.isCommandDown())
    {
        // Un clic sin mover, sobre una de varias elegidas, deja solo esa.
        if (const int hit = noteAt (e.position); hit >= 0) select ({ hit });
    }
    repaint();
}

void NoteEditor::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (! cutting)
        if (const int hit = noteAt (e.position); hit >= 0) cutAt (hit, secondsAt (e.position.x));
}

void NoteEditor::mouseMove (const juce::MouseEvent& e)
{
    const int hit = noteAt (e.position);
    setMouseCursor (hit < 0 ? juce::MouseCursor::NormalCursor : cutting ? juce::MouseCursor::IBeamCursor
                    : edgeAt (hit, e.position.x) != Edge::Both ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::UpDownLeftRightResizeCursor);
}

void NoteEditor::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (e.mods.isCommandDown())
        zoom (std::pow (2.0, 2.0 * w.deltaY), secondsAt (e.position.x));
    else
    {
        const bool sideways = e.mods.isShiftDown();
        viewStart -= (sideways ? w.deltaY + w.deltaX : w.deltaX) * 300.0 / scale;
        if (! sideways) viewTop += w.deltaY * 12.0;
        lastTouch = juce::Time::getMillisecondCounter();
        clampView();
        repaint();
    }
}

bool NoteEditor::keyPressed (const juce::KeyPress& k)
{
    const bool command = k.getModifiers().isCommandDown(), shift = k.getModifiers().isShiftDown();
    const int code = k.getKeyCode();
    if (command && (code == 'Z' || code == 'z')) { if (shift) track.redo(); else track.undo(); refresh(); return true; }
    if (command && (code == 'Y' || code == 'y')) { track.redo(); refresh(); return true; }
    if (command && (code == 'A' || code == 'a'))
    {
        std::set<int> all;
        for (int i = 0; list != nullptr && i < (int) list->size(); ++i) all.insert (i);
        select (std::move (all));
        return true;
    }
    if (chosen.empty())
        return false;
    if (code == juce::KeyPress::upKey)   { moveSelection (shift ? 12 : 1); return true; }
    if (code == juce::KeyPress::downKey) { moveSelection (shift ? -12 : -1); return true; }
    if (code == juce::KeyPress::leftKey || code == juce::KeyPress::rightKey)
    {
        const double way = code == juce::KeyPress::leftKey ? -1.0 : 1.0;
        moveTime (command ? Edge::End : Edge::Both, way * (shift ? 0.05 : 0.01));
        return true;
    }
    if (code == juce::KeyPress::deleteKey || code == juce::KeyPress::backspaceKey) { toggleMute(); return true; }
    if (code == juce::KeyPress::escapeKey) { select ({}); return true; }
    return false;
}

//==============================================================================
void NoteEditor::paint (juce::Graphics& g)
{
    g.fillAll (Theme::bg);
    const auto colour = layer == 0 ? Theme::silver : Theme::voice (layer - 1);
    const auto area = roll.toFloat();
    g.setColour (Theme::well);
    g.fillRect (area);
    const bool has = list != nullptr && score != nullptr;
    const double hop = has ? score->contour.hop : 0.0025, viewEnd = viewStart + roll.getWidth() / scale;

    // Teclado y filas; las teclas negras, más oscuras, y los do, marcados.
    {
        juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (roll.withLeft (20));
        g.setFont (Theme::font (10.0f));
        for (int n = (int) std::floor (viewTop - roll.getHeight() / noteHeight) - 1; n <= (int) std::ceil (viewTop) + 1; ++n)
        {
            const float y = yOf (n + 0.5);
            const bool black = juce::MidiMessage::isMidiNoteBlack (n);
            if (! black)
            {
                g.setColour (Theme::panel);
                g.fillRect (area.getX(), y, area.getWidth(), (float) noteHeight - 1.0f);
            }
            g.setColour (black ? Theme::well : Theme::silver.withAlpha (0.85f));
            g.fillRect (20.0f, y, (float) keysWidth - 2.0f, (float) noteHeight - 1.0f);
            g.setColour (black ? Theme::dim : Theme::bg);
            g.drawText (Theme::noteName (n), 24, (int) y, keysWidth - 8, (int) noteHeight - 1, juce::Justification::centredLeft);
            if (n % 12 == 0)
            {
                g.setColour (Theme::panelEdge);
                g.fillRect (area.getX(), y + (float) noteHeight - 1.0f, area.getWidth(), 1.0f);
            }
        }
    }

    // Tiempo de la canción.
    {
        const double steps[] = { 0.1, 0.25, 0.5, 1, 2, 5, 10, 30, 60 };
        double step = 60.0;
        for (double s : steps) if (s * scale >= 70.0) { step = s; break; }
        g.setFont (Theme::font (10.0f));
        for (double t = std::ceil ((takeStart + viewStart) / step) * step; t < takeStart + viewEnd; t += step)
        {
            const float x = xOf (t - takeStart);
            g.setColour (Theme::panelEdge.withAlpha (0.7f));
            g.fillRect (x, area.getY(), 1.0f, area.getHeight());
            if (t < -1.0e-6) continue;
            g.setColour (Theme::dim);
            const int minutes = (int) (t + 1.0e-6) / 60;
            const double rest = std::max (0.0, t - minutes * 60);
            g.drawText (juce::String (minutes) + ":" + (rest < 9.9995 ? "0" : "") + juce::String (rest, step < 1.0 ? (step < 0.5 ? 2 : 1) : 0),
                        (int) x + 3, roll.getY() - rulerHeight, 60, rulerHeight, juce::Justification::centredLeft);
        }
    }

    juce::String notice;
    if (has)
    {
        juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (roll);
        updateMap();
        bool sings = list->empty();
        for (int i = 0; i < (int) list->size(); ++i)
        {
            const auto& n = (*list)[(size_t) i];
            const int note = shownNote (n);
            sings = sings || note >= 0;
            const double from = n.sung.first * hop, to = (n.sung.last + 1) * hop;
            const auto time = timeShown (n);
            if (std::max (to, to + time.off) < viewStart || std::min (from, from + time.on) > viewEnd)
                continue;
            if (layer > 0 || time != vc::track::NoteTime()) // la voz cantada, de fondo
            {
                g.setColour (Theme::dim.withAlpha (0.35f));
                g.drawRoundedRectangle (juce::Rectangle<float> (xOf (from), yOf (n.sung.midi + 0.5), std::max (3.0f, (float) ((to - from) * scale) - 1.0f), (float) noteHeight).reduced (0.5f), 3.0f, 1.0f);
            }
            if (note < 0)
                continue;
            const auto& e = n.voice[(size_t) std::max (0, layer - 1)];
            const bool on = chosen.count (i) > 0;
            const int shift = on && drag == Drag::Move ? dragShift : 0;
            // Donde el acorde cambia a mitad de la nota, se ve cada trozo en su altura.
            const auto parts = layer == 0 || shift != 0 ? std::vector<Track::Piece> { { n.sung.first, n.sung.last, note } }
                                                        : Track::pieces (settings, *score, layer - 1, n, map);
            const auto whole = boxOf (i, shift).reduced (0.5f);
            for (size_t part = 0; part < parts.size(); ++part)
            {
            const auto& piece = parts[part];
            if (piece.note < 0)
                continue;
            const auto placed = [&] (int frame) { return (map.empty() ? frame : vc::track::detail::outOf (map, frame)) * hop; };
            const double partFrom = part == 0 ? from + time.on : placed (piece.first), partTo = part + 1 == parts.size() ? to + time.off : placed (piece.last + 1);
            const auto box = parts.size() == 1 ? whole
                                               : juce::Rectangle<float> (xOf (partFrom), yOf (piece.note + 0.5), std::max (3.0f, (float) ((partTo - partFrom) * scale) - 1.0f), (float) noteHeight).reduced (0.5f);
            if (e.mute && layer > 0)
            {
                g.setColour (colour.withAlpha (0.5f));
                g.drawRoundedRectangle (box, 3.0f, 1.0f);
                g.drawLine (box.getX(), box.getCentreY(), box.getRight(), box.getCentreY(), 1.0f);
            }
            else
            {
                g.setColour (colour.withAlpha (on ? 0.75f : 0.38f));
                g.fillRoundedRectangle (box, 3.0f);
            }
            if (on)
            {
                g.setColour (Theme::text);
                g.drawRoundedRectangle (box, 3.0f, 1.5f);
            }
            if (layer == 0 && ! on && isDoubtful (i))
            {
                g.setColour (Theme::warning);
                g.drawRoundedRectangle (box, 3.0f, 1.5f);
            }
            if (touched (n) && part == 0) // retocada: esquina marcada
            {
                g.setColour (Theme::warning);
                g.fillEllipse (box.getX() + 2.0f, box.getY() + 2.0f, 4.0f, 4.0f);
            }

            // Altura dentro de la nota, con su vibrato.
            const float keep = layer == 0 ? 1.0f : (1.0f - settings.hardness) * e.vibrato;
            const float base = layer == 0 ? 0.0f : (float) (piece.note + shift) - n.sung.centre + score->tuning + (n.corrected ? 0.0f : (0.5f - 0.5f * settings.hardness) * (n.sung.centre - (float) n.sung.midi - score->tuning));
            const int jump = std::max (1, (int) (1.0 / (hop * scale)));
            juce::Path line;
            bool open = false;
            const int begin = juce::roundToInt (partFrom / hop), end = juce::roundToInt (partTo / hop);
            for (int f = std::max ({ 0, begin, (int) (viewStart / hop) }); f < end && f * hop <= viewEnd; f += jump)
            {
                const int source = map.empty() || f >= (int) map.size() ? f : juce::roundToInt (map[(size_t) f]);
                const float p = juce::isPositiveAndBelow (source, (int) score->contour.pitch.size()) ? score->contour.pitch[(size_t) source] : 0.0f;
                if (p <= 0.0f) { open = false; continue; }
                const float y = yOf (layer == 0 ? p : n.sung.centre + base + keep * (p - n.sung.centre)), x = xOf (f * hop);
                if (open) line.lineTo (x, y);
                else      line.startNewSubPath (x, y);
                open = true;
            }
            g.setColour (Theme::text.withAlpha (e.mute && layer > 0 ? 0.25f : 0.9f));
            g.strokePath (line, juce::PathStrokeType (1.2f));
            if (on && drag == Drag::Time && part == 0)
            {
                g.setFont (Theme::font (12.0f, true));
                g.setColour (Theme::text);
                g.drawText ((dragTime < 0.0 ? u8 ("−") : "+") + juce::String (juce::roundToInt (1000.0 * std::abs (dragTime))) + " ms",
                            (int) box.getX(), (int) box.getY() - 16, 80, 15, juce::Justification::centredLeft);
            }
            if (on && drag == Drag::Move)
            {
                g.setFont (Theme::font (12.0f, true));
                g.setColour (Theme::text);
                g.drawText (Theme::noteName (note + shift), (int) box.getX(), (int) box.getY() - 16, 60, 15, juce::Justification::centredLeft);
            }
            }
        }
        if (drag == Drag::Box)
        {
            const auto box = juce::Rectangle<float> (dragFrom, dragNow);
            g.setColour (Theme::accent.withAlpha (0.15f));
            g.fillRect (box);
            g.setColour (Theme::accent);
            g.drawRect (box, 1.0f);
        }
        const double at = songSeconds() - takeStart;
        if (at >= viewStart && at <= viewEnd)
        {
            g.setColour (Theme::text);
            g.fillRect (xOf (at), area.getY(), 1.5f, area.getHeight());
        }
        if (! sings)
            notice = "H" + juce::String (layer) + u8 (" no canta: vuelve y elige su modo. En MIDI, reproduce la canción una vez para que lleguen sus notas");
        else if (list->empty())
            notice = u8 ("No se han encontrado notas en esta voz");
    }
    else
        notice = u8 (track.status() == Track::Status::Empty ? "Sin voz: vuelve y captura esta pista o arrastra un audio" : "Buscando las notas...");
    if (notice.isNotEmpty())
    {
        g.setFont (Theme::font (14.0f));
        g.setColour (Theme::warning);
        g.drawText (notice, roll, juce::Justification::centred);
    }
    g.setColour (Theme::panelEdge);
    g.drawRect (roll.expanded (1));

    // Nota elegida.
    const auto panel = juce::Rectangle<float> (20.0f, (float) inspectorTop, (float) getWidth() - 40.0f, 88.0f).reduced (0.5f);
    g.setColour (Theme::panel);
    g.fillRoundedRectangle (panel, 7.0f);
    g.setColour (Theme::panelEdge);
    g.drawRoundedRectangle (panel, 7.0f, 1.0f);
    const bool any = has && ! chosen.empty() && *chosen.rbegin() < (int) list->size();
    juce::String title = "Elige una nota", detail;
    if (any)
    {
        const auto& n = (*list)[(size_t) *chosen.begin()];
        if (chosen.size() > 1) title = juce::String (chosen.size()) + " notas";
        else
        {
            title = Theme::noteName (shownNote (n));
            detail = layer == 0 ? (n.corrected ? juce::String ("corregida") : sure.size() == list->size() ? "segura al " + juce::String (juce::roundToInt (100.0f * sure[(size_t) *chosen.begin()])) + " %" : juce::String())
                                : u8 ("cantas ") + Theme::noteName (n.sung.midi);
            if (const auto t = timeShown (n); t != vc::track::NoteTime())
            {
                const double sung = (n.sung.last + 1 - n.sung.first) * hop;
                const int late = juce::roundToInt (1000.0 * t.on), size = juce::roundToInt (100.0 * (sung + t.off - t.on) / sung);
                if (layer > 0) detail = Theme::noteName (n.sung.midi); // sin «cantas», para que quepa
                detail << u8 (" · ") << (late < 0 ? u8 ("−") : juce::String ("+")) << std::abs (late) << " ms";
                if (size != 100) detail << u8 (" · ") << size << " %";
            }
        }
    }
    g.setFont (Theme::font (any ? 24.0f : 15.0f, true));
    g.setColour (any ? colour : Theme::dim);
    g.drawText (title, 36, inspectorTop + 12, 145, 30, juce::Justification::centredLeft);
    g.setFont (Theme::font (12.0f));
    g.setColour (Theme::dim);
    g.drawText (detail, 36, inspectorTop + 40, 145, 18, juce::Justification::centredLeft);
    g.drawText (u8 ("Vibrato y movimiento"), 196, inspectorTop + 14, 180, 18, juce::Justification::centredLeft);
    g.drawText ("Volumen", 406, inspectorTop + 14, 180, 18, juce::Justification::centredLeft);
    g.drawText ("Timbre (grave / agudo)", 616, inspectorTop + 14, 170, 18, juce::Justification::centredLeft);
    const bool working = track.status() == Track::Status::Rendering;
    g.setColour (working ? Theme::accent2 : Theme::dim);
    g.setFont (Theme::font (11.0f));
    g.drawText (working ? u8 ("Calculando...") : cutting ? u8 ("Haz clic en una nota para partirla ahí. Pulsa otra vez «Cortar» para terminar.")
                : layer == 0 ? u8 ("«Voz»: corrige aquí las notas mal detectadas; en amarillo, las dudosas. Vale para todas las armonías. Doble clic: cortar. Ctrl + rueda: zoom.")
                             : u8 ("Arrastra una nota: arriba o abajo cambia la altura; a los lados, la mueve; por un extremo, la alarga. Doble clic: cortar. Mayús + clic: varias. Supr: silenciar."),
                36, inspectorTop + 64, getWidth() - 72, 18, juce::Justification::centredLeft);
}
