#include "ChordPanel.h"
#include "Theme.h"

using Theme::u8;
using vc::ChordSource;

namespace
{
constexpr int barsShown = 8, nameWidth = 84, rowHeight = 25;
}

juce::String ChordPanel::sourceName (int s)
{
    static const char* names[] = { "la escala", "", "lo escrito", "MIDI", "Live", "lo que se oye" };
    return u8 (names[juce::jlimit (0, 5, s)]);
}

ChordPanel::ChordPanel (VocalChiefProcessor& p) : processor (p)
{
    setOpaque (true);
    auto box = [this] (juce::Component& c, const char* tip) {
        if (auto* t = dynamic_cast<juce::SettableTooltipClient*> (&c)) t->setTooltip (u8 (tip));
        addAndMakeVisible (c);
    };
    if (auto* param = dynamic_cast<juce::AudioParameterChoice*> (p.state.getParameter ("chords")))
        source.addItemList (param->choices, 1);
    source.setColour (juce::ComboBox::backgroundColourId, Theme::well);
    source.setColour (juce::ComboBox::outlineColourId, Theme::panelEdge);
    source.setColour (juce::ComboBox::textColourId, Theme::text);
    box (source, "De dónde salen los acordes. El mejor disponible: MIDI, lo escrito, Live y lo que se oye, en ese orden.");
    sourceLink = std::make_unique<State::ComboBoxAttachment> (p.state, "chords", source);

    for (auto* t : { &latch, &repeat, &byMidi })
    {
        t->setColour (juce::ToggleButton::textColourId, Theme::text);
        t->setColour (juce::ToggleButton::tickColourId, Theme::accent);
    }
    latch.setButtonText ("Mantener el acorde MIDI");
    box (latch, "Encendido, un acorde tocado sigue valiendo hasta el siguiente. Apagado, solo mientras lo tengas pulsado.");
    latchLink = std::make_unique<State::ButtonAttachment> (p.state, "chordLatch", latch);
    repeat.setButtonText ("Repetir hasta el final");
    repeat.onClick = [this] { processor.harmony.setLoop (repeat.getToggleState()); };
    box (repeat, "La progresión vuelve a empezar cuando se acaba.");

    byMidi.setButtonText (u8 ("Pasar con MIDI o pedal"));
    box (byMidi, "Con la canción parada, cada nota MIDI (o el pedal) pasa al siguiente acorde escrito, en vez de tocar un acorde.");
    byMidiLink = std::make_unique<State::ButtonAttachment> (p.state, "stepByMidi", byMidi);

    written.setMultiLine (true);
    written.setReturnKeyStartsNewLine (true);
    written.setFont (Theme::font (17.0f));
    written.setColour (juce::TextEditor::backgroundColourId, Theme::well);
    written.setColour (juce::TextEditor::textColourId, Theme::text);
    written.setColour (juce::TextEditor::outlineColourId, Theme::panelEdge);
    written.setColour (juce::TextEditor::focusedOutlineColourId, Theme::accent);
    written.setTextToShowWhenEmpty (u8 ("Am | F | C | G"), Theme::dim);
    written.setText (p.harmony.text(), false);
    written.onTextChange = [this] {
        // Al escribir el primer acorde se enciende la fuente: si no, no se oiría nada.
        const bool first = processor.harmony.text().trim().isEmpty() && written.getText().trim().isNotEmpty();
        processor.harmony.setText (written.getText());
        if (first && processor.chordSource() == ChordSource::Off) source.setSelectedItemIndex ((int) ChordSource::Best);
        refresh();
    };
    written.onEscapeKey = [this] { written.giveAwayKeyboardFocus(); };
    box (written, "Un acorde por compás, o varios entre barras. También en español: Lam | Fa Sol | Do.");

    firstBar.setSliderStyle (juce::Slider::IncDecButtons);
    firstBar.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 44, 22);
    firstBar.setRange (1.0, 999.0, 1.0);
    firstBar.setColour (juce::Slider::textBoxTextColourId, Theme::text);
    firstBar.setColour (juce::Slider::textBoxOutlineColourId, Theme::panelEdge);
    firstBar.onValueChange = [this] { processor.harmony.setStart ((int) firstBar.getValue()); };
    box (firstBar, "Compás de la canción en el que empieza la progresión.");

    auto button = [&] (juce::TextButton& b, const char* text, const char* tip, std::function<void()> f) {
        b.setButtonText (u8 (text));
        b.setColour (juce::TextButton::buttonColourId, Theme::well);
        b.setColour (juce::TextButton::textColourOffId, Theme::text);
        b.setColour (juce::ComboBox::outlineColourId, Theme::panelEdge);
        b.onClick = std::move (f);
        box (b, tip);
    };
    button (backButton, "‹", "Vuelve al acorde anterior. Antes del primero, deja de mandar lo escrito.", [this] { step (-1); });
    button (nextButton, "Siguiente acorde", "Sin canción en marcha, pasa a mano por los acordes escritos. Solo en LIVE; al reproducir, manda la canción.", [this] { step (1); });
    button (copyButton, "Escribir lo recibido", "Pasa a texto los acordes que han llegado, para corregirlos a mano.", [this] {
        if (processor.harmony.text().trim().isNotEmpty() && juce::Time::getMillisecondCounter() > confirmUntil)
        {
            confirmUntil = juce::Time::getMillisecondCounter() + 4000; // hay algo escrito: pide un segundo clic
            return;
        }
        confirmUntil = 0;
        if (! processor.harmony.writeReceived())
        {
            say (u8 ("Todavía no ha llegado ningún acorde: elige una fuente y reproduce la canción"), false);
            return;
        }
        source.setSelectedItemIndex ((int) ChordSource::Written);
        written.setText (processor.harmony.text(), false);
        say ("Escritos. Corrige lo que haga falta: ahora mandan estos", true);
    });
    button (keyButton, "Buscar tonalidad", "Propone la tonalidad que mejor encaja con los acordes y con la voz capturada. Es una estimación: compruébala.", [this] {
        if (processor.findKey())
        {
            const auto k = processor.scaleInUse();
            static const char* notes[] = { "Do", "Do#", "Re", "Mib", "Mi", "Fa", "Fa#", "Sol", "Lab", "La", "Sib", "Si" };
            say ("Tonalidad probable: " + juce::String (notes[k.tonic]) + (k == vc::harmony::Scale::major (k.tonic) ? " mayor" : " menor") + u8 (". Compruébala de oído"), true);
        }
        else say ("Hacen falta acordes o una voz capturada", false);
    });
    button (forgetButton, "Borrar lo recibido", "Olvida las notas y los acordes que han llegado. Lo escrito no se toca.", [this] {
        processor.harmony.forget();
        say ("Borrado", true);
    });
    refresh();
}

void ChordPanel::step (int by)
{
    if (const auto s = processor.chordSource(); s != ChordSource::Written && s != ChordSource::Best)
        source.setSelectedItemIndex ((int) ChordSource::Best); // si no, no se oiría nada
    processor.stepChord (by);
}

void ChordPanel::say (const juce::String& s, bool good)
{
    notice = s;
    noticeGood = good;
    noticeUntil = juce::Time::getMillisecondCounter() + 6000;
    repaint();
}

void ChordPanel::refresh()
{
    const auto& h = processor.harmony;
    if (! written.hasKeyboardFocus (true) && written.getText() != h.text()) written.setText (h.text(), false); // proyecto abierto o deshacer
    if (! firstBar.hasKeyboardFocus (true)) firstBar.setValue (h.start(), juce::dontSendNotification);
    repeat.setToggleState (h.loop(), juce::dontSendNotification);
    copyButton.setButtonText (juce::Time::getMillisecondCounter() < confirmUntil ? u8 ("¿Sustituir lo escrito?") : u8 ("Escribir lo recibido"));
    keyButton.setEnabled (processor.liveKeyStatus() == VocalChiefProcessor::LiveKey::Off);
    const auto s = processor.chordSource();
    const bool hand = ! processor.trackMode() && ! processor.telemetry.playing.load() && ! h.steps().empty();
    nextButton.setEnabled (hand);
    backButton.setEnabled (hand && processor.telemetry.handStep.load() >= 0);
    byMidi.setEnabled (! processor.trackMode());
    latch.setEnabled (s == ChordSource::Midi || s == ChordSource::Best);
    repaint();
}

void ChordPanel::resized()
{
    source.setBounds (190, 14, 200, 26);
    latch.setBounds (402, 14, 200, 26);
    written.setBounds (20, 82, 620, 96);
    firstBar.setBounds (740, 84, 110, 24);
    repeat.setBounds (654, 114, 200, 24);
    backButton.setBounds (654, 150, 34, 26);
    nextButton.setBounds (694, 150, 156, 26);
    byMidi.setBounds (654, 393, 220, 24);
    song = { 20, 222, getWidth() - 40, 22 + 5 * rowHeight };
    copyButton.setBounds (20, 392, 170, 26);
    keyButton.setBounds (198, 392, 150, 26);
    forgetButton.setBounds (356, 392, 160, 26);
}

void ChordPanel::paint (juce::Graphics& g)
{
    g.fillAll (Theme::bg);
    const auto& t = processor.telemetry;
    const auto wanted = processor.chordSource();
    const auto caption = [&g] (const char* text, int x, int y) {
        g.setFont (Theme::caps (12.0f));
        g.setColour (Theme::text);
        g.drawText (u8 (text), x, y, 400, 18, juce::Justification::centredLeft);
    };
    caption ("ACORDES", 100, 18);

    // El acorde que manda ahora.
    const auto now = processor.chordName();
    const int from = t.chordFrom.load();
    g.setFont (Theme::font (22.0f, true));
    g.setColour (now.isEmpty() ? Theme::dim : Theme::text);
    g.drawText (now.isEmpty() ? u8 ("—") : now, 612, 10, 120, 32, juce::Justification::centredRight);
    g.setFont (Theme::font (12.0f));
    g.setColour (from > 0 ? Theme::good : Theme::dim);
    g.drawText ("Manda " + sourceName (from), 740, 14, 140, 26, juce::Justification::centredLeft);

    caption ("PROGRESIÓN ESCRITA", 20, 60);
    g.setFont (Theme::font (12.0f));
    g.setColour (Theme::dim);
    g.drawText (u8 ("Desde el compás"), 654, 84, 90, 24, juce::Justification::centredLeft);
    const auto p = processor.harmony.progression();
    const auto view = processor.harmony.view (0.0, 0.0);
    juce::String state;
    auto colour = Theme::dim;
    if (! p.wrong.empty()) { state = u8 ("No entiendo «") + juce::String::fromUTF8 (p.wrong.c_str()) + u8 ("»: hasta corregirlo, lo escrito no suena"); colour = Theme::danger; }
    else if (p.length > 0.0) { state = juce::String ((int) p.chords.size()) + " acordes en " + juce::String (p.length / view.barBeats, std::abs (p.length / view.barBeats - std::round (p.length / view.barBeats)) < 0.01 ? 0 : 1) + u8 (" compases"); colour = Theme::good; }
    else state = u8 ("Un acorde por compás, o varios entre barras:  Am | F G | C:3 G7 | %     «:3» son tres pulsos; «%» repite; «-» es sin acorde");
    g.setColour (colour);
    g.drawText (state, 20, 180, 630, 20, juce::Justification::centredLeft);
    if (const int hand = t.handStep.load(); hand >= 0)
        if (const auto steps = processor.harmony.steps(); hand < (int) steps.size())
        {
            g.setColour (Theme::good);
            g.drawText ("A mano: " + juce::String (vc::harmony::chordName (steps[(size_t) hand])) + "  (" + juce::String (hand + 1) + " de " + juce::String (steps.size()) + ")", 654, 180, 226, 20, juce::Justification::centredLeft);
        }

    // Ocho compases alrededor del cursor, una fila por fuente.
    const double bar = view.barBeats, at = t.ppq.load();
    const double begin = std::max (0.0, std::floor (at / bar / (barsShown - 1)) * (barsShown - 1)) * bar, end = begin + barsShown * bar;
    const auto shown = processor.harmony.view (begin, end);
    auto area = song;
    const auto ruler = area.removeFromTop (22);
    const auto grid = area.withTrimmedLeft (nameWidth);
    const auto x = [&] (double beat) { return (float) grid.getX() + (float) ((beat - begin) / (end - begin)) * (float) grid.getWidth(); };
    g.setFont (Theme::font (11.0f));
    for (int b = 0; b < barsShown; ++b)
    {
        g.setColour (Theme::dim);
        g.drawText (juce::String (juce::roundToInt (begin / bar) + b + 1), (int) x (begin + b * bar) + 3, ruler.getY(), 40, ruler.getHeight(), juce::Justification::centredLeft);
    }
    const struct { const char* name; const vc::HarmonyBook::Spans& spans; ChordSource source; juce::Colour colour; } rows[] = {
        { "MIDI", shown.midi, ChordSource::Midi, Theme::accent },       { "Escritos", shown.written, ChordSource::Written, Theme::good },
        { "Live", shown.live, ChordSource::Live, Theme::accent2 },      { "De oído", shown.heard, ChordSource::Heard, Theme::violet },
        { "Se usan", shown.used, ChordSource::Off, Theme::text } };
    for (int r = 0; r < 5; ++r)
    {
        const auto line = area.removeFromTop (rowHeight).reduced (0, 1);
        const bool on = r == 4 || wanted == ChordSource::Best || wanted == rows[r].source;
        g.setColour (Theme::well);
        g.fillRect (line.withTrimmedLeft (nameWidth));
        g.setFont (Theme::font (12.0f, r == 4));
        g.setColour (on ? Theme::text : Theme::dim);
        g.drawText (u8 (rows[r].name), line.withWidth (nameWidth - 6), juce::Justification::centredLeft);
        for (const auto& s : rows[r].spans)
        {
            const float x0 = x (std::max (begin, s.from)), x1 = x (std::min (end, s.to));
            const auto block = juce::Rectangle<float> (x0, (float) line.getY() + 1.0f, std::max (2.0f, x1 - x0 - 1.0f), (float) line.getHeight() - 2.0f);
            g.setColour (rows[r].colour.withAlpha (on ? (r == 4 ? 0.25f : 0.35f) : 0.12f));
            g.fillRoundedRectangle (block, 3.0f);
            g.setColour (on ? Theme::text : Theme::dim);
            if (block.getWidth() > 18.0f)
                g.drawFittedText (juce::String (vc::harmony::chordName (s.chord)), block.toNearestInt().reduced (4, 0), juce::Justification::centredLeft, 1, 0.8f);
        }
    }
    g.setColour (Theme::panelEdge);
    for (int b = 0; b <= barsShown; ++b) g.fillRect (x (begin + b * bar), (float) grid.getY(), 1.0f, 5.0f * rowHeight);
    if (t.hasTransport.load() && at >= begin && at <= end)
    {
        g.setColour (Theme::text);
        g.fillRect (x (at), (float) grid.getY(), 1.5f, 5.0f * rowHeight);
    }

    // Qué le falta a la fuente elegida.
    juce::String advice;
    colour = Theme::dim;
    if (juce::Time::getMillisecondCounter() < noticeUntil) { advice = notice; colour = noticeGood ? Theme::good : Theme::warning; }
    else switch (wanted)
    {
        case ChordSource::Off:     advice = u8 ("Sin acordes, las voces en modo Diatónico siguen solo la tonalidad."); break;
        case ChordSource::Best:    advice = u8 ("En cada momento manda la primera fila que tenga acorde, de arriba abajo."); break;
        case ChordSource::Written: advice = u8 ("Mandan los acordes escritos. Donde no hay, la tonalidad."); break;
        case ChordSource::Midi:    advice = u8 ("Envía a esta pista un canal MIDI con los acordes, o suelta aquí un archivo .mid."); break;
        case ChordSource::Live:
            advice = processor.link->alive() ? u8 ("En MASTER LINK, elige en ACORDES la pista MIDI que los toca.") : u8 ("No llega MASTER LINK: ponlo en una pista MIDI de Live.");
            if (! processor.link->alive()) colour = Theme::warning;
            break;
        case ChordSource::Heard:
            if (processor.standalone) { advice = t.hasTransport.load() ? "Seguridad: " + juce::String (juce::roundToInt (100.0f * t.heardConfidence.load())) + u8 (" %. Reproduce la base para que los reconozca.") : u8 ("Elige una base en la ventana principal: los acordes se reconocen escuchándola."); }
            else if (t.sidechainChannels.load() == 0) { advice = u8 ("Conecta el acompañamiento a la entrada lateral (sidechain) de este plugin."); colour = Theme::warning; }
            else advice = "Seguridad: " + juce::String (juce::roundToInt (100.0f * t.heardConfidence.load())) + u8 (" %. Acierta más en pop y rock que en jazz o funk: revísalo con «Escribir lo recibido».");
            break;
    }
    g.setFont (Theme::font (13.0f));
    g.setColour (colour);
    g.drawText (advice, 20, 428, 860, 22, juce::Justification::centredLeft);
    if (processor.trackMode())
    {
        g.setColour (Theme::dim);
        g.drawText (u8 ("En Pista, reproduce la canción una vez para que lleguen el MIDI, Live o el audio. Las armonías se calculan al parar."), 20, 450, 860, 22, juce::Justification::centredLeft);
    }
}
