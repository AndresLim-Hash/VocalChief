#include "OptionsPanel.h"
#include "Theme.h"

using Theme::u8;
namespace harmony = vc::harmony;

namespace
{
constexpr double pageSeconds = 24.0;
const char* const names[] = { "Segura", "Color", "Abierta", "Independiente" };
const char* const about[] = { "Notas del acorde, juntas y con poco movimiento.", "Añade séptimas o novenas.",
                              "Voces más separadas y otra inversión.", "Cada voz se mueve a su aire y puede saltar." };

juce::String clockOf (double s)
{
    const int total = (int) std::max (0.0, s);
    return juce::String (total / 60) + ":" + juce::String (total % 60).paddedLeft ('0', 2);
}
}

OptionsPanel::OptionsPanel (VocalChiefProcessor& p) : processor (p)
{
    setOpaque (true);
    auto button = [this] (juce::TextButton& b, const char* text, const char* tip, std::function<void()> f) {
        b.setButtonText (u8 (text));
        b.setTooltip (u8 (tip));
        b.setColour (juce::TextButton::buttonColourId, Theme::well);
        b.setColour (juce::TextButton::textColourOffId, Theme::text);
        b.setColour (juce::ComboBox::outlineColourId, Theme::panelEdge);
        b.onClick = std::move (f);
        addAndMakeVisible (b);
    };
    button (againButton, "Otras propuestas", "Busca cuatro soluciones distintas para este acorde. Lo que ya has elegido no cambia.", [this] { another(); });
    button (backButton, "<", "Propuestas anteriores.", [this] { turn (-1); });
    button (nextButton, ">", "Propuestas siguientes.", [this] { turn (1); });
    button (freeButton, "Soltar", "Este acorde vuelve a decidirse solo.", [this] { free (false); });
    button (repeatButton, "Repetir", "Pone esta elección en los demás acordes iguales que sigan libres.", [this] { repeat(); });
    button (freeAllButton, "Soltar todos", "Quita todas las elecciones.", [this] { free (true); });
    button (undoButton, "Deshacer", "Deshace el último cambio de las notas o de las alternativas.", [this] { processor.track.undo(); });
    button (redoButton, "Rehacer", "Vuelve a hacer lo deshecho.", [this] { processor.track.redo(); });
    for (int i = 0; i < Track::numFavourites; ++i)
        button (favourites[(size_t) i], "", "Guarda aquí el estilo, la altura y las alternativas de toda la voz, para volver a ellas o compararlas.", [this, i] { favourite (i); });
    follow.setButtonText (u8 ("Seguir la canción"));
    follow.setTooltip (u8 ("Enseña siempre el acorde que suena. Si eliges uno a mano, se apaga."));
    follow.setColour (juce::ToggleButton::textColourId, Theme::text);
    follow.setColour (juce::ToggleButton::tickColourId, Theme::accent);
    follow.onClick = [this] { following = follow.getToggleState(); refresh(); };
    addAndMakeVisible (follow);
}

void OptionsPanel::say (const juce::String& s, bool good)
{
    notice = s;
    noticeGood = good;
    noticeUntil = juce::Time::getMillisecondCounter() + 6000;
}

void OptionsPanel::resized()
{
    song = { 20, 52, getWidth() - 40, 46 };
    follow.setBounds (700, 106, 180, 24);
    undoButton.setBounds (700, 12, 86, 25);
    redoButton.setBounds (794, 12, 86, 25);
    againButton.setBounds (20, 374, 150, 26);
    backButton.setBounds (178, 374, 30, 26);
    nextButton.setBounds (214, 374, 30, 26);
    freeButton.setBounds (262, 374, 90, 26);
    repeatButton.setBounds (360, 374, 240, 26);
    freeAllButton.setBounds (760, 374, 120, 26);
    for (int i = 0; i < Track::numFavourites; ++i) favourites[(size_t) i].setBounds (120 + i * 192, 418, 184, 26);
}

//==============================================================================
std::vector<int> OptionsPanel::keyOf (int group) const
{
    const auto& g = arranged->groups[(size_t) group];
    const auto& c = g.chord;
    std::vector<int> key { arranged->style, (int) arranged->height, arranged->count, arranged->scale.tonic, (int) arranged->scale.mask, c.root, c.bass, c.third, c.fifth, c.seventh, c.sus, (int) c.tensions };
    for (int i = g.begin; i < g.end; ++i)
        for (int x : { arranged->events[(size_t) i].first, arranged->events[(size_t) i].last, arranged->leads[(size_t) i].lead }) key.push_back (x);
    return key;
}

bool OptionsPanel::same (int group, const std::vector<harmony::Voicing>& notes) const
{
    const auto& g = arranged->groups[(size_t) group];
    if ((int) notes.size() != g.end - g.begin)
        return false;
    for (int i = g.begin; i < g.end; ++i)
        if (! (arranged->events[(size_t) i].v == notes[(size_t) (i - g.begin)])) return false;
    return true;
}

OptionsPanel::Sets* OptionsPanel::current()
{
    if (! tracking || arranged == nullptr || ! juce::isPositiveAndBelow (shown, (int) arranged->groups.size()))
        return nullptr;
    auto& s = sets[arranged->events[(size_t) arranged->groups[(size_t) shown].begin].first];
    auto key = keyOf (shown);
    // Se conservan mientras se comparan. Se rehacen si cambian las notas o el acorde, o si lo que suena ya no está entre ellas.
    const auto here = [&] (const Track::Options& o) { return std::any_of (o.begin(), o.end(), [&] (const auto& x) { return same (shown, x); }); };
    if (s.key != key || (clicked != arranged && std::none_of (s.rounds.begin(), s.rounds.end(), here)))
    {
        s = {};
        s.key = std::move (key);
        s.rounds.push_back (Track::options (*arranged, shown));
    }
    return &s;
}

void OptionsPanel::refresh()
{
    const bool was = tracking;
    tracking = processor.trackMode();
    if (was != tracking) { shown = frame = -1; following = true; }
    for (auto* c : std::initializer_list<juce::Component*> { &againButton, &backButton, &nextButton, &freeButton, &repeatButton, &undoButton, &redoButton })
        c->setVisible (tracking);
    for (auto& f : favourites) f.setVisible (tracking);
    follow.setToggleState (following, juce::dontSendNotification);
    blocks.clear();
    on = -1;
    if (tracking) refreshTrack();
    else          refreshLive();
    repaint();
}

void OptionsPanel::refreshTrack()
{
    auto& track = processor.track;
    const auto s = track.settings();
    const auto score = track.score();
    const auto list = track.notes();
    arranged = score != nullptr && list != nullptr && s.style >= 0 && s.arranged != nullptr && s.arranged->style == s.style ? s.arranged : nullptr;
    if (arranged != clicked) clicked = nullptr, pressed = -1;
    undoButton.setEnabled (track.canUndo());
    redoButton.setEnabled (track.canRedo());
    for (int i = 0; i < Track::numFavourites; ++i)
    {
        const auto f = track.favourite (i);
        const auto* styles = dynamic_cast<juce::AudioParameterChoice*> (processor.state.getParameter ("arrange"));
        favourites[(size_t) i].setButtonText (juce::String (i + 1) + ": " + (f == nullptr ? u8 ("guardar aquí") : styles->choices[f->style + 1] + u8 (" · ") + juce::String ((int) f->picks.size()) + (f->picks.size() == 1 ? " nota fijada" : " notas fijadas")));
        favourites[(size_t) i].setEnabled (arranged != nullptr);
    }
    shown = -1;
    if (arranged != nullptr && ! arranged->groups.empty())
    {
        hop = score->contour.hop;
        const auto& events = arranged->events;
        const auto& groups = arranged->groups;
        if (following && (processor.telemetry.playing.load() || frame < 0))
            frame = (int) ((processor.songSeconds() - arranged->start) / hop);
        shown = 0; // el último que haya empezado
        for (int g = 0; g < (int) groups.size(); ++g)
            if (events[(size_t) groups[(size_t) g].begin].first <= frame) shown = g;
        const double at = events[(size_t) groups[(size_t) shown].begin].first * hop;
        pageFrom = std::floor (at / pageSeconds) * pageSeconds;
        pageTo = pageFrom + pageSeconds;
        for (int g = 0; g < (int) groups.size(); ++g)
        {
            const double from = events[(size_t) groups[(size_t) g].begin].first * hop, to = (events[(size_t) groups[(size_t) g].end - 1].last + 1) * hop;
            if (to <= pageFrom || from >= pageTo) continue;
            const auto x = [&] (double t) { return (float) song.getX() + (float) ((juce::jlimit (pageFrom, pageTo, t) - pageFrom) / pageSeconds) * (float) song.getWidth(); };
            blocks.push_back ({ { x (from), (float) song.getY() + 16.0f, std::max (4.0f, x (to) - x (from) - 1.0f), 30.0f }, g, juce::String (harmony::chordName (groups[(size_t) g].chord)), groups[(size_t) g].alt });
        }
    }
    auto* s2 = current();
    if (s2 != nullptr)
        for (int a = 0; a < 4; ++a)
            if (on < 0 && same (shown, s2->rounds[s2->round][(size_t) a])) on = a;
    if (pressed >= 0) on = pressed;
    const bool fixed = s2 != nullptr && arranged->groups[(size_t) shown].alt >= 0;
    againButton.setEnabled (s2 != nullptr);
    backButton.setEnabled (s2 != nullptr && s2->round > 0);
    nextButton.setEnabled (s2 != nullptr && s2->round + 1 < s2->rounds.size());
    freeButton.setEnabled (fixed);
    int equals = 0;
    if (s2 != nullptr)
        for (const auto& g : arranged->groups) equals += g.chord == arranged->groups[(size_t) shown].chord;
    repeatButton.setButtonText (s2 != nullptr ? "Repetir en los " + juce::String (harmony::chordName (arranged->groups[(size_t) shown].chord)) + " libres" : juce::String ("Repetir"));
    repeatButton.setEnabled (fixed && equals > 1);
    freeAllButton.setEnabled (list != nullptr && std::any_of (list->begin(), list->end(), [] (const auto& n) { return ! n.picks.empty(); }));
}

void OptionsPanel::refreshLive()
{
    arranged = nullptr;
    const int now = processor.telemetry.arrangedKind.load();
    if (following && now >= 0) shown = now;
    if (shown >= harmony::chordKinds) shown = -1;
    // Los elegidos, los de la progresión escrita y el que suena.
    std::vector<int> kinds;
    const auto add = [&kinds] (int k) { if (k >= 0 && std::find (kinds.begin(), kinds.end(), k) == kinds.end()) kinds.push_back (k); };
    for (const auto& c : processor.harmony.progression().chords)
        if (c.chord.valid()) add (harmony::chordKind (c.chord));
    for (int k = 0; k < harmony::chordKinds; ++k)
        if (processor.liveAlternative (k) >= 0) add (k);
    add (now);
    add (shown);
    float x = (float) song.getX(), y = (float) song.getY();
    for (int k : kinds)
    {
        const Block b { { x, y, 62.0f, 21.0f }, k, juce::String (harmony::chordName (harmony::chordOfKind (k))), processor.liveAlternative (k) };
        if (y + 21.0f > (float) song.getBottom()) break;
        blocks.push_back (b);
        x += 66.0f;
        if (x + 62.0f > (float) song.getRight()) { x = (float) song.getX(); y += 24.0f; }
    }
    if (shown >= 0) on = std::max (0, processor.liveAlternative (shown));
    freeAllButton.setEnabled (std::any_of (blocks.begin(), blocks.end(), [] (const auto& b) { return b.alt >= 0; }));
}

//==============================================================================
void OptionsPanel::select (int id)
{
    following = false;
    if (! tracking) shown = id;
    else if (arranged != nullptr && juce::isPositiveAndBelow (id, (int) arranged->groups.size()))
        frame = arranged->events[(size_t) arranged->groups[(size_t) id].begin].first;
    refresh();
}

void OptionsPanel::choose (int alt)
{
    if (! tracking)
    {
        if (shown >= 0) processor.setLiveAlternative (shown, alt == 0 ? -1 : alt);
        refresh();
        return;
    }
    auto* s = current();
    if (s == nullptr || s->rounds[s->round][(size_t) alt].empty())
        return;
    // Elegida una, la ventana se queda en ese acorde para poder comparar.
    following = false;
    frame = arranged->events[(size_t) arranged->groups[(size_t) shown].begin].first;
    auto list = *processor.track.notes();
    Track::choose (list, *arranged, shown, alt, s->rounds[s->round][(size_t) alt]);
    if (processor.track.edit (std::move (list)))
    {
        clicked = arranged;
        pressed = alt;
    }
    refresh();
}

void OptionsPanel::another()
{
    auto* s = current();
    if (s == nullptr)
        return;
    std::vector<harmony::Voicing> seen;
    for (const auto& r : s->rounds)
        for (const auto& o : r)
            if (! o.empty()) seen.push_back (o[0]);
    auto next = Track::options (*arranged, shown, seen);
    if (std::all_of (next.begin(), next.end(), [] (const auto& o) { return o.empty(); }))
        say (u8 ("No quedan soluciones distintas para este acorde"), false);
    else
    {
        s->rounds.push_back (std::move (next));
        s->round = s->rounds.size() - 1;
    }
    following = false;
    refresh();
}

void OptionsPanel::turn (int step)
{
    if (auto* s = current()) s->round = (size_t) juce::jlimit (0, (int) s->rounds.size() - 1, (int) s->round + step);
    refresh();
}

void OptionsPanel::free (bool all)
{
    if (! tracking)
    {
        for (int k = 0; k < harmony::chordKinds; ++k) processor.setLiveAlternative (k, -1);
        refresh();
        return;
    }
    const auto notes = processor.track.notes();
    if (notes == nullptr || (! all && current() == nullptr))
        return;
    auto list = *notes;
    if (all) Track::setPicks (list, {});
    else     Track::choose (list, *arranged, shown, -1, {});
    processor.track.edit (std::move (list));
    if (all) say (u8 ("Sin elecciones: decide el estilo. «Deshacer» las devuelve"));
    refresh();
}

void OptionsPanel::repeat()
{
    if (current() == nullptr || arranged->groups[(size_t) shown].alt < 0)
        return;
    const auto& g = arranged->groups[(size_t) shown];
    std::vector<harmony::Voicing> notes;
    for (int i = g.begin; i < g.end; ++i) notes.push_back (arranged->events[(size_t) i].v);
    auto list = *processor.track.notes();
    const auto [done, kept] = Track::repeatChoice (list, *arranged, shown, g.alt, notes);
    processor.track.edit (std::move (list));
    say ((done == 0 ? u8 ("No quedaba ninguno libre") : "Puesta en " + juce::String (done) + (done == 1 ? u8 (" acorde más") : u8 (" acordes más")))
         + (kept > 0 ? "; " + juce::String (kept) + (kept == 1 ? u8 (" conserva su elección") : u8 (" conservan su elección")) : juce::String()), done > 0);
    refresh();
}

void OptionsPanel::favourite (int slot)
{
    auto& track = processor.track;
    const auto store = [this, slot] {
        const auto notes = processor.track.notes();
        if (notes == nullptr) return;
        processor.track.setFavourite (slot, std::make_shared<Track::Favourite> (Track::Favourite { processor.arrangeStyle(), (int) processor.arrangeHeight(), Track::picksOf (*notes) }));
        say ("Guardada en la " + juce::String (slot + 1));
    };
    if (track.favourite (slot) == nullptr)
    {
        store();
        return;
    }
    juce::PopupMenu m;
    m.addItem (1, "Recuperar");
    m.addItem (2, "Guardar lo de ahora encima");
    m.addItem (3, "Vaciar");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (favourites[(size_t) slot]), [w = juce::Component::SafePointer<OptionsPanel> (this), slot, store] (int r) {
        if (w == nullptr) return;
        if (r == 2) store();
        if (r == 3) w->processor.track.setFavourite (slot, nullptr);
        if (r == 1) w->recall (slot);
    });
}

void OptionsPanel::recall (int slot)
{
    const auto f = processor.track.favourite (slot);
    const auto notes = processor.track.notes();
    if (f == nullptr || notes == nullptr)
        return;
    const auto put = [this] (const char* id, int value) {
        auto* p = processor.state.getParameter (id);
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 ((float) value));
        p->endChangeGesture();
    };
    put ("arrange", f->style + 1);
    put ("arrangeHeight", f->height);
    auto list = *notes;
    Track::setPicks (list, f->picks);
    processor.track.edit (std::move (list));
    say ("Recuperada la " + juce::String (slot + 1));
}

void OptionsPanel::mouseDown (const juce::MouseEvent& e)
{
    for (const auto& b : blocks)
        if (b.area.contains (e.position))
        {
            select (b.id);
            return;
        }
    for (int a = 0; a < 4; ++a)
        if (card (a).contains (e.getPosition()))
        {
            choose (a);
            return;
        }
}

//==============================================================================
void OptionsPanel::paint (juce::Graphics& g)
{
    g.fillAll (Theme::bg);
    g.setFont (Theme::caps (12.0f));
    g.setColour (Theme::text);
    g.drawText ("ALTERNATIVAS", 100, 15, 300, 18, juce::Justification::centredLeft);

    // Los acordes: en Pista, sobre el tiempo de la voz; en LIVE, uno por tipo.
    if (tracking)
    {
        g.setColour (Theme::well);
        g.fillRect (song.withTrimmedTop (16));
        g.setFont (Theme::font (11.0f));
        g.setColour (Theme::dim);
        for (int i = 0; i < 6 && arranged != nullptr; ++i)
            g.drawText (clockOf (arranged->start + pageFrom + i * pageSeconds / 6), song.getX() + i * song.getWidth() / 6 + 2, song.getY(), 60, 14, juce::Justification::centredLeft);
    }
    for (const auto& b : blocks)
    {
        const bool chosen = b.id == shown;
        g.setColour ((b.alt >= 0 ? Theme::accent : Theme::silver).withAlpha (chosen ? 0.45f : 0.2f));
        g.fillRoundedRectangle (b.area, 3.0f);
        if (chosen)
        {
            g.setColour (Theme::text);
            g.drawRoundedRectangle (b.area.reduced (0.5f), 3.0f, 1.0f);
        }
        g.setColour (Theme::text);
        g.setFont (Theme::font (12.0f, chosen));
        const auto label = b.name + (b.alt >= 0 ? "  " + juce::String::charToString ((juce::juce_wchar) ('A' + b.alt)) : juce::String());
        if (b.area.getWidth() > 16.0f) g.drawFittedText (label, b.area.toNearestInt().reduced (4, 0), juce::Justification::centredLeft, 1, 0.75f);
    }
    if (tracking && arranged != nullptr)
        if (const double at = processor.songSeconds() - arranged->start; at >= pageFrom && at <= pageTo)
        {
            g.setColour (Theme::text);
            g.fillRect ((float) song.getX() + (float) ((at - pageFrom) / pageSeconds) * (float) song.getWidth(), (float) song.getY(), 1.5f, (float) song.getHeight());
        }

    // Qué acorde se ve.
    const auto* set = current();
    juce::String title;
    const auto& t = processor.telemetry;
    if (set != nullptr)
    {
        const auto& group = arranged->groups[(size_t) shown];
        const double from = arranged->start + arranged->events[(size_t) group.begin].first * hop, to = arranged->start + (arranged->events[(size_t) group.end - 1].last + 1) * hop;
        title = juce::String (harmony::chordName (group.chord)) + u8 ("  ·  ") + clockOf (from) + " a " + clockOf (to) + u8 ("  ·  ")
              + (group.alt >= 0 ? "Fijado" : "Libre: decide el estilo") + (set->rounds.size() > 1 ? u8 ("  ·  Propuestas ") + juce::String ((int) set->round + 1) + " de " + juce::String ((int) set->rounds.size()) : juce::String());
    }
    else if (! tracking && shown >= 0)
        title = "Cada vez que suene " + juce::String (harmony::chordName (harmony::chordOfKind (shown)));
    g.setColour (Theme::text);
    g.setFont (Theme::font (15.0f, true));
    g.drawText (title, 20, 106, 670, 24, juce::Justification::centredLeft);

    // Qué voz es cada una de las repartidas.
    std::vector<int> who;
    for (int v = 0; v < vc::numVoices; ++v)
        if (juce::roundToInt (processor.state.getRawParameterValue ("h" + juce::String (v + 1) + "Mode")->load()) == (int) vc::VoiceMode::Diatonic) who.push_back (v);

    int low = 127, high = 0;
    if (set != nullptr)
    {
        const auto& group = arranged->groups[(size_t) shown];
        for (int i = group.begin; i < group.end; ++i)
        {
            low = std::min (low, arranged->leads[(size_t) i].lead);
            high = std::max (high, arranged->leads[(size_t) i].lead);
        }
        for (const auto& o : set->rounds[set->round])
            for (const auto& v : o)
                for (int n : v.n)
                    if (n >= 0) { low = std::min (low, n); high = std::max (high, n); }
    }
    const bool usable = set != nullptr || (! tracking && shown >= 0);
    for (int a = 0; a < 4; ++a)
    {
        auto r = card (a);
        const std::vector<harmony::Voicing>* notes = set != nullptr ? &set->rounds[set->round][(size_t) a] : nullptr;
        const bool there = usable && (notes == nullptr || ! notes->empty()), active = there && on == a;
        g.setColour (Theme::panel);
        g.fillRoundedRectangle (r.toFloat().reduced (0.5f), 7.0f);
        g.setColour (active ? Theme::accent : Theme::panelEdge);
        g.drawRoundedRectangle (r.toFloat().reduced (1.0f), 7.0f, active ? 2.0f : 1.0f);
        g.setFont (Theme::font (26.0f, true));
        g.setColour (active ? Theme::accent : there ? Theme::text : Theme::dim);
        g.drawText (juce::String::charToString ((juce::juce_wchar) ('A' + a)), r.getX() + 12, r.getY() + 6, 26, 32, juce::Justification::centredLeft);
        g.setFont (Theme::font (14.0f, true));
        g.drawText (u8 (names[a]), r.getX() + 40, r.getY() + 7, 160, 30, juce::Justification::centredLeft);
        g.setFont (Theme::font (12.0f));
        g.setColour (Theme::dim);
        g.drawFittedText (u8 (about[a]), r.getX() + 12, r.getY() + 38, r.getWidth() - 24, 30, juce::Justification::topLeft, 2);
        const auto roll = juce::Rectangle<float> ((float) r.getX() + 10.0f, (float) r.getY() + 74.0f, (float) r.getWidth() - 20.0f, 112.0f);
        const auto line = juce::Rectangle<int> (r.getX() + 10, r.getY() + 192, r.getWidth() - 20, 22);
        std::array<int, 4> first { -1, -1, -1, -1 };
        if (notes != nullptr && notes->empty())
        {
            g.drawFittedText ("No hay otra distinta", roll.toNearestInt(), juce::Justification::centred, 2);
            continue;
        }
        if (notes != nullptr)
        {
            const auto& group = arranged->groups[(size_t) shown];
            const int from = arranged->events[(size_t) group.begin].first, to = arranged->events[(size_t) group.end - 1].last + 1;
            g.setColour (Theme::well);
            g.fillRoundedRectangle (roll, 4.0f);
            const float row = (roll.getHeight() - 8.0f) / (float) std::max (12, high - low + 1);
            const auto bar = [&] (int i, int note, juce::Colour c) {
                const auto& e = arranged->events[(size_t) i];
                const float x0 = roll.getX() + 4.0f + (roll.getWidth() - 8.0f) * (float) (e.first - from) / (float) (to - from), x1 = roll.getX() + 4.0f + (roll.getWidth() - 8.0f) * (float) (e.last + 1 - from) / (float) (to - from);
                g.setColour (c);
                g.fillRoundedRectangle (x0, roll.getBottom() - 4.0f - (float) (note - low + 1) * row, std::max (2.0f, x1 - x0 - 1.0f), std::max (2.5f, row - 1.0f), 1.0f);
            };
            for (int i = group.begin; i < group.end; ++i)
            {
                bar (i, arranged->leads[(size_t) i].lead, Theme::silver.withAlpha (0.6f));
                const auto& v = (*notes)[(size_t) (i - group.begin)];
                for (size_t k = 0; k < who.size(); ++k)
                    if (v.n[k] >= 0) bar (i, v.n[k], Theme::voice (who[k]));
            }
            for (size_t k = 0; k < 4; ++k) first[k] = (*notes)[0].n[k];
        }
        else if (active && t.arrangedKind.load() == shown) // en LIVE se ve lo que cantan ahora
            for (size_t k = 0; k < who.size(); ++k) first[k] = t.voiceNote[who[k]].load();
        g.setFont (Theme::font (12.0f, true));
        for (size_t k = 0; k < who.size(); ++k)
            if (first[k] >= 0)
            {
                g.setColour (Theme::voice (who[k]));
                g.drawFittedText ("H" + juce::String (who[k] + 1) + " " + Theme::noteName (first[k]), line.getX() + (int) k * line.getWidth() / 4, line.getY(), line.getWidth() / 4, line.getHeight(), juce::Justification::centredLeft, 1, 0.8f);
            }
    }
    if (tracking)
    {
        g.setFont (Theme::caps (12.0f));
        g.setColour (Theme::text);
        g.drawText ("FAVORITAS", 20, 418, 96, 26, juce::Justification::centredLeft);
    }

    // Qué hacer, o qué falta.
    juce::String advice;
    auto colour = Theme::dim;
    if (juce::Time::getMillisecondCounter() < noticeUntil) { advice = notice; colour = noticeGood ? Theme::good : Theme::warning; }
    else if (processor.arrangeStyle() < 0) { advice = u8 ("Elige un estilo en «Reparto»: por intervalos no hay alternativas."); colour = Theme::warning; }
    else if (who.empty()) { advice = u8 ("Pon alguna voz en Diatónico: son las que se reparten el acorde."); colour = Theme::warning; }
    else if (! tracking)
        advice = shown < 0 ? u8 ("Canta, o elige un acorde de arriba. La letra vale para cada vez que suene ese acorde.")
                           : u8 ("Pulsa una letra: vale para cada vez que suene ese acorde. La A es la de siempre.");
    else if (arranged == nullptr) advice = processor.track.overview() == nullptr ? u8 ("Captura una voz para ver sus acordes.") : u8 ("Calculando...");
    else
    {
        const auto list = processor.track.notes();
        const auto& group = arranged->groups[(size_t) std::max (0, shown)];
        const int from = arranged->events[(size_t) group.begin].first, to = arranged->events[(size_t) group.end - 1].last;
        const bool byHand = list != nullptr && std::any_of (list->begin(), list->end(), [&] (const auto& n) {
            return n.sung.last >= from && n.sung.first <= to && std::any_of (n.voice.begin(), n.voice.end(), [] (const auto& v) { return v.note >= 0; });
        });
        if (arranged->waiting > 0)
        {
            advice = juce::String (arranged->waiting) + (arranged->waiting == 1 ? u8 (" nota fijada no encaja") : u8 (" notas fijadas no encajan")) + u8 (" con el acorde o las voces de ahora. Vuelven si los pones como estaban.");
            colour = Theme::warning;
        }
        else if (byHand) advice = u8 ("En este acorde hay notas puestas a mano en «Editar notas»: esas no cambian.");
        else advice = u8 ("Pulsa una alternativa para oírla: queda fijada en ese acorde y lo demás se ajusta alrededor. Sin parar la canción.");
    }
    g.setFont (Theme::font (13.0f));
    g.setColour (colour);
    g.drawText (advice, 20, 462, 860, 22, juce::Justification::centredLeft);
}
