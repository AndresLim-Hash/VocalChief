#include "PluginEditor.h"
#include "Theme.h"

namespace
{
void drawPanel (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& title, juce::Colour colour)
{
    const auto r = area.toFloat().reduced (0.5f);
    g.setGradientFill (juce::ColourGradient (Theme::panelTop, 0.0f, r.getY(), Theme::panel, 0.0f, r.getY() + 120.0f, false));
    g.fillRoundedRectangle (r, 7.0f);
    g.setColour (Theme::panelEdge);
    g.drawRoundedRectangle (r, 7.0f, 1.0f);
    g.setColour (colour);
    g.fillRoundedRectangle (r.getX() + 11.0f, r.getY() + 10.0f, 3.0f, 12.0f, 1.5f);
    g.setColour (Theme::text);
    g.setFont (Theme::caps (12.0f));
    g.drawText (title, area.getX() + 20, area.getY() + 7, area.getWidth() - 28, 18, juce::Justification::centredLeft);
}

void row (juce::Graphics& g, juce::Rectangle<int>& area, const juce::String& name, const juce::String& value,
          juce::Colour valueColour = Theme::text)
{
    auto line = area.removeFromTop (20);
    g.setFont (Theme::font (12.0f));
    g.setColour (Theme::dim);
    g.drawText (name, line.removeFromLeft (130), juce::Justification::centredLeft);
    g.setColour (valueColour);
    g.drawText (value, line, juce::Justification::centredLeft);
}

juce::String u8Text (const char* s) { return juce::String::fromUTF8 (s); }
using Theme::noteName;
}

VocalChiefEditor::VocalChiefEditor (VocalChiefProcessor& p) : AudioProcessorEditor (p), processor (p), noteEditor (p.track, [&p] { return p.songSeconds(); }, [&p] { return p.telemetry.playing.load(); }), chords (p), options (p)
{
    addChoice (engineMode, "mode");
    addChoice (key, "key");
    addChoice (scale, "scale");
    addChoice (reg, "register");
    addChoice (midiMode, "midiMode");
    addChoice (output, "outputMode");
    addChoice (arrange, "arrange");
    addChoice (arrangeHeight, "arrangeHeight");
    addSlider (leadLevel, "leadLevel", Theme::silver);
    addSlider (gate, "gate", Theme::silver);
    addSlider (consonants, "consonants", Theme::silver);
    addSlider (glide, "glide", Theme::silver);
    addSlider (natural, "natural", Theme::silver);
    addSlider (hardness, "hardness", Theme::silver);
    addSlider (variation, "variation", Theme::silver);
    auto toggle = [this] (Toggle& t, const char* text, const char* id) {
        t.box.setButtonText (juce::String::fromUTF8 (text));
        t.box.setColour (juce::ToggleButton::textColourId, Theme::text);
        t.box.setColour (juce::ToggleButton::tickColourId, Theme::accent);
        addAndMakeVisible (t.box);
        t.attachment = std::make_unique<State::ButtonAttachment> (processor.state, id, t.box);
    };
    toggle (align, "Alinear lead con las armonías", "alignLead");
    toggle (trackLead, "Incluir la voz original", "trackLead");
    toggle (keyFromLive, "Tonalidad de Live", "keyFromLive");
    auto button = [this] (juce::TextButton& b, const char* text, std::function<void()> f) {
        b.setButtonText (juce::String::fromUTF8 (text));
        b.setColour (juce::TextButton::buttonColourId, Theme::well);
        b.setColour (juce::TextButton::textColourOffId, Theme::text);
        b.setColour (juce::ComboBox::outlineColourId, Theme::panelEdge);
        b.onClick = std::move (f);
        addAndMakeVisible (b);
    };
    button (captureButton, "Capturar", [this] {
        const auto s = processor.track.status();
        if (s == vc::TrackMode::Status::Armed || s == vc::TrackMode::Status::Capturing) processor.track.stopCapture();
        else if (processor.track.edited() && juce::Time::getMillisecondCounter() > confirmUntil)
            confirmUntil = juce::Time::getMillisecondCounter() + 4000;
        else
        {
            confirmUntil = 0;
            processor.track.arm();
        }
    });
    button (placeButton, "Colocar en el cursor", [this] { processor.track.setStart (processor.songSeconds()); });
    button (clearButton, "Quitar voz", [this] {
        if (processor.track.overview() != nullptr) processor.track.clear();
        else                                       processor.track.recover();
    });
    button (notesButton, "Editar notas", [this] { showNotes (! noteEditor.isVisible()); });
    button (chordsButton, "Acordes", [this] { showChords (! chords.isVisible()); });
    button (optionsButton, "Alternativas A-D", [this] { showOptions (! options.isVisible()); });
    for (int v = 0; v < vc::numVoices; ++v)
    {
        auto& s = strips[(size_t) v];
        const juce::String id = "h" + juce::String (v + 1);
        addChoice (s.mode, id + "Mode");
        addChoice (s.degrees, id + "Degrees");
        addSlider (s.semitones, id + "Semitones", Theme::voice (v));
        addSlider (s.level, id + "Level", Theme::voice (v));
        addSlider (s.pan, id + "Pan", Theme::voice (v));
    }
    button (helpButton, "?", [this] { helpMenu(); });
    addChildComponent (chords);
    addChildComponent (options);
    addChildComponent (noteEditor); // tapa el resto cuando se abre
    addChildComponent (guide);      // el último: explica cualquier cosa de la ventana
    addTooltips();
    setSize (900, 600);
    timerCallback();
    startTimerHz (20);
}

VocalChiefEditor::~VocalChiefEditor() { stopTimer(); }

void VocalChiefEditor::showChords (bool on)
{
    if (on) { noteEditor.setVisible (false); options.setVisible (false); }
    chords.setVisible (on);
    resized();
    if (on) chordsButton.toFront (false);
    guide.toFront (false);
    timerCallback();
}

void VocalChiefEditor::showOptions (bool on)
{
    if (on) { noteEditor.setVisible (false); chords.setVisible (false); }
    options.setVisible (on);
    resized();
    if (on) optionsButton.toFront (false);
    guide.toFront (false);
    timerCallback();
}

void VocalChiefEditor::showNotes (bool on)
{
    if (on && chords.isVisible()) showChords (false);
    if (on && options.isVisible()) showOptions (false);
    noteEditor.setVisible (on);
    if (on)
    {
        noteEditor.refresh();
        noteEditor.grabKeyboardFocus();
    }
    timerCallback();
}

void VocalChiefEditor::addChoice (Choice& c, const juce::String& id)
{
    if (auto* param = dynamic_cast<juce::AudioParameterChoice*> (processor.state.getParameter (id)))
        c.box.addItemList (param->choices, 1);
    c.box.setColour (juce::ComboBox::backgroundColourId, Theme::well);
    c.box.setColour (juce::ComboBox::outlineColourId, Theme::panelEdge);
    c.box.setColour (juce::ComboBox::textColourId, Theme::text);
    addAndMakeVisible (c.box);
    c.attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (processor.state, id, c.box);
}

void VocalChiefEditor::addSlider (Fader& f, const juce::String& id, juce::Colour colour)
{
    f.box.setSliderStyle (juce::Slider::LinearHorizontal);
    f.box.setTextBoxStyle (juce::Slider::TextBoxRight, false, 62, 20);
    f.box.setColour (juce::Slider::trackColourId, colour.withAlpha (0.7f));
    f.box.setColour (juce::Slider::backgroundColourId, Theme::well);
    f.box.setColour (juce::Slider::thumbColourId, colour);
    f.box.setColour (juce::Slider::textBoxTextColourId, Theme::text);
    f.box.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    addAndMakeVisible (f.box);
    f.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (processor.state, id, f.box);
    if (auto* param = processor.state.getParameter (id); param != nullptr && param->getLabel().isNotEmpty())
        f.box.setTextValueSuffix (" " + param->getLabel());
}

void VocalChiefEditor::timerCallback()
{
    // Cada modo enseña solo su control de intervalo.
    for (auto& s : strips)
    {
        const int mode = s.mode.box.getSelectedItemIndex();
        s.semitones.box.setVisible (mode == (int) vc::VoiceMode::Fixed);
        s.degrees.box.setVisible (mode == (int) vc::VoiceMode::Diatonic && processor.arrangeStyle() < 0);
    }
    arrangeHeight.box.setVisible (processor.arrangeStyle() >= 0);
    using Live = VocalChiefProcessor::LiveKey;
    const auto live = processor.liveKeyStatus();
    const bool fromLive = live == Live::Following || live == Live::NoSignal;
    key.box.setVisible (! fromLive);
    scale.box.setVisible (! fromLive);
    keyFromLive.box.setButtonText (u8Text (live == Live::NeverHeard ? "Tonalidad de Live: falta MASTER LINK"
                                           : live == Live::ScaleModeOff ? "Tonalidad de Live: escala apagada en Live"
                                           : live == Live::NoSignal ? "Tonalidad de Live: sin señal, sigue la última" : "Tonalidad de Live"));
    const auto chord = processor.chordName();
    chordsButton.setButtonText (chords.isVisible() ? juce::String ("Volver") : processor.chordSource() == vc::ChordSource::Off ? juce::String ("Acordes") : "Acordes: " + (chord.isEmpty() ? u8Text ("—") : chord));
    if (chords.isVisible()) chords.refresh();
    if (options.isVisible()) options.refresh();
    optionsButton.setVisible (options.isVisible() || processor.arrangeStyle() >= 0);
    optionsButton.setButtonText (options.isVisible() ? "Volver" : "Alternativas A-D");
    // Y cada motor, solo los suyos.
    const bool tracking = processor.trackMode();
    for (auto* c : std::initializer_list<juce::Component*> { &reg.box, &gate.box, &consonants.box, &glide.box, &natural.box, &align.box })
        c->setVisible (! tracking);
    for (auto* c : std::initializer_list<juce::Component*> { &hardness.box, &variation.box, &trackLead.box, &captureButton, &placeButton, &clearButton })
        c->setVisible (tracking);
    const auto s = processor.track.status();
    const bool busy = s == vc::TrackMode::Status::Armed || s == vc::TrackMode::Status::Capturing, has = processor.track.overview() != nullptr;
    captureButton.setButtonText (s == vc::TrackMode::Status::Armed ? "Cancelar" : busy ? "Terminar captura" : juce::Time::getMillisecondCounter() < confirmUntil ? juce::String::fromUTF8 ("¿Borrar retoques?") : has ? "Capturar de nuevo" : "Capturar");
    captureButton.setColour (juce::TextButton::buttonColourId, busy ? Theme::danger.darker (0.4f) : Theme::well);
    placeButton.setEnabled (has && ! busy);
    const bool recoverable = ! has && processor.track.canRecover();
    clearButton.setButtonText (recoverable ? "Recuperar voz" : "Quitar voz");
    clearButton.setEnabled ((has || recoverable) && ! busy);
    if (! tracking && noteEditor.isVisible()) noteEditor.setVisible (false);
    notesButton.setVisible (tracking);
    notesButton.setEnabled (noteEditor.isVisible() || processor.track.score() != nullptr);
    notesButton.setButtonText (noteEditor.isVisible() ? "Volver" : "Editar notas");
    if (noteEditor.isVisible()) noteEditor.refresh();
    repaint();
}

juce::Rectangle<int> VocalChiefEditor::stripArea (int v) const { return { 20 + v * 217, 218, 209, 178 }; }

void VocalChiefEditor::resized()
{
    for (int v = 0; v < vc::numVoices; ++v)
    {
        auto& s = strips[(size_t) v];
        auto r = stripArea (v).reduced (10, 0).withTrimmedTop (56);
        s.mode.box.setBounds (r.removeFromTop (24));
        r.removeFromTop (5);
        const auto interval = r.removeFromTop (24);
        s.degrees.box.setBounds (interval);
        s.semitones.box.setBounds (interval);
        r.removeFromTop (5);
        s.level.box.setBounds (r.removeFromTop (24).withTrimmedLeft (34));
        s.pan.box.setBounds (r.removeFromTop (24).withTrimmedLeft (34));
    }
    auto cell = [] (int x, int row) { return juce::Rectangle<int> (x, 440 + row * 29, 165, 24); };
    key.box.setBounds (cell (110, 0).withWidth (80));
    scale.box.setBounds (cell (195, 0).withWidth (80));
    reg.box.setBounds (cell (110, 1));
    midiMode.box.setBounds (cell (110, 2));
    output.box.setBounds (cell (110, 3));
    leadLevel.box.setBounds (cell (385, 0));
    gate.box.setBounds (cell (385, 1));
    consonants.box.setBounds (cell (385, 2));
    glide.box.setBounds (cell (385, 3));
    natural.box.setBounds (cell (385, 4));
    align.box.setBounds (28, 556, 250, 24);
    engineMode.box.setBounds (300, 18, 146, 26);
    keyFromLive.box.setBounds (106, 414, 290, 22);
    chordsButton.setBounds (chords.isVisible() ? 20 : 400, chords.isVisible() ? 72 : 412, chords.isVisible() ? 70 : 160, 25);
    trackLead.box.setBounds (28, 556, 250, 24);
    arrange.box.setBounds (cell (656, 0).withWidth (210));
    arrangeHeight.box.setBounds (cell (656, 1).withWidth (210));
    optionsButton.setBounds (options.isVisible() ? juce::Rectangle<int> (20, 72, 70, 25) : cell (656, 2).withWidth (210));
    hardness.box.setBounds (cell (385, 1));
    variation.box.setBounds (cell (385, 2));
    captureButton.setBounds (34, 174, 130, 24);
    placeButton.setBounds (172, 174, 150, 24);
    clearButton.setBounds (330, 174, 102, 24);
    notesButton.setBounds (454, 18, 110, 26);
    helpButton.setBounds (852, 18, 28, 26);
    guide.setBounds (getLocalBounds());
    noteEditor.setBounds (0, 60, 900, 540);
    chords.setBounds (0, 60, 900, 540);
    options.setBounds (0, 60, 900, 540);
}

void VocalChiefEditor::paint (juce::Graphics& g)
{
    const auto u8 = [] (const char* s) { return juce::String::fromUTF8 (s); };
    auto& t = processor.telemetry;
    g.fillAll (Theme::bg);

    // Cabecera de la familia: logotipo con «CHIEF» en el acento y la línea BLACKPANDA debajo.
    g.setFont (Theme::font (26.0f, true));
    g.setColour (Theme::text);
    g.drawText ("VOCAL", 20, 10, 120, 32, juce::Justification::centredLeft);
    const int vocalWidth = (int) std::ceil (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), "VOCAL"));
    g.setColour (Theme::accent);
    g.drawText ("CHIEF", 20 + vocalWidth, 10, 120, 32, juce::Justification::centredLeft);
    g.setFont (Theme::caps (10.0f));
    g.setColour (Theme::dim);
    g.drawText (u8 ("BLACKPANDA  ·  ") + (processor.trackMode() ? "PISTA" : "LIVE") + u8 ("  ·  ") + juce::String (JucePlugin_VersionString), 20, 40, 400, 14, juce::Justification::centredLeft);
    g.setFont (Theme::font (12.0f));
    g.drawText (juce::AudioProcessor::getWrapperTypeDescription (processor.wrapperType) + u8 ("   ·   ") + juce::String (processor.getSampleRate() / 1000.0, 1)
                    + " kHz", 580, 21, 262, 20, juce::Justification::centredRight);

    // Voz principal: qué está haciendo y qué nota se ha decidido.
    if (processor.trackMode())
        paintTrack (g);
    else
    {
        auto area = juce::Rectangle<int> (20, 66, 426, 140);
        drawPanel (g, area, "VOZ PRINCIPAL", Theme::accent);
        static const char* names[] = { "Silencio", "Sin altura (consonante o aire)", "En movimiento", "Nota estable" };
        const juce::Colour colours[] = { Theme::dim, Theme::warning, Theme::accent2, Theme::good };
        const int state = juce::jlimit (0, 3, t.leadState.load());
        g.setFont (Theme::font (44.0f, true));
        g.setColour (state == 3 ? Theme::text : Theme::dim);
        g.drawText (noteName (t.leadNote.load()), area.getX() + 14, area.getY() + 40, 110, 60, juce::Justification::centred);
        auto r = area.withTrimmedLeft (140).withTrimmedTop (32);
        const float f0 = t.leadF0.load(), rms = t.leadRms.load();
        row (g, r, "Estado", u8 (names[state]), colours[state]);
        const float a4 = processor.trackMode() ? 440.0f : processor.tuningInUse();
        row (g, r, "Frecuencia", (f0 > 0.0f ? juce::String (f0, 1) + " Hz" : u8 ("—"))
                                     + (std::abs (a4 - 440.0f) > 0.05f ? "  (La = " + juce::String (a4, std::abs (a4 - std::round (a4)) < 0.05f ? 0 : 1) + ")" : juce::String()));
        row (g, r, "Confianza", juce::String (juce::roundToInt (100.0f * juce::jlimit (0.0f, 1.0f, t.leadClarity.load()))) + " %");
        row (g, r, "Nivel", rms > 1.0e-5f ? juce::String (juce::Decibels::gainToDecibels (rms), 1) + " dBFS" : juce::String ("silencio"));
    }

    // Conexiones con el DAW.
    {
        auto area = juce::Rectangle<int> (454, 66, 426, 140);
        drawPanel (g, area, "CONEXIONES", Theme::pink);
        auto r = area.reduced (14, 0).withTrimmedTop (32);
        const int count = t.midiNoteOns.load();
        row (g, r, "MIDI", count > 0 ? juce::String (count) + u8 (" notas · última ") + noteName (t.lastNote.load()) + " (canal " + juce::String (t.lastChannel.load()) + ")"
                                     : u8 ("no llega"), count > 0 ? Theme::good : Theme::dim);
        row (g, r, "Sidechain", t.sidechainChannels.load() > 0 ? juce::String ("conectado") : juce::String ("sin conectar"),
             t.sidechainChannels.load() > 0 ? Theme::good : Theme::dim);
        const int aux = t.activeAuxOutputs.load(), onMain = t.voicesOnMain.load();
        juce::String outText = t.stemsActive.load() ? "STEMS" : "MIX";
        juce::Colour outColour = Theme::text;
        if (t.stemsFallback.load())
        {
            outText = u8 ("MIX: ninguna pista usa H1-H4 todavía");
            outColour = Theme::warning;
        }
        else if (onMain != 0)
        {
            outText = "STEMS; por la principal:";
            for (int v = 0; v < vc::numVoices; ++v)
                if ((onMain >> v) & 1)
                    outText << " H" << (v + 1);
            outColour = Theme::warning;
        }
        row (g, r, "Salida", outText, outColour);
        row (g, r, "Salidas H1-H4", juce::String (aux) + " de 4 conectadas", aux > 0 ? Theme::good : Theme::dim);
        row (g, r, "Latencia", t.latencyPending.load() ? u8 ("se aplicará al parar el transporte") : juce::String (t.latencyApplied.load()) + " muestras",
             t.latencyPending.load() ? Theme::warning : Theme::text);
    }

    // Voces H1-H4 (colores de voz, D-044).
    for (int v = 0; v < vc::numVoices; ++v)
    {
        const auto area = stripArea (v);
        const auto colour = Theme::voice (v);
        drawPanel (g, area, "H" + juce::String (v + 1), colour);
        const int note = t.voiceNote[v].load();
        g.setFont (Theme::font (22.0f, true));
        g.setColour (note >= 0 ? colour : Theme::panelEdge);
        g.drawText (noteName (note), area.getX() + 60, area.getY() + 14, area.getWidth() - 72, 30, juce::Justification::centredRight);
        g.setFont (Theme::font (12.0f));
        g.setColour (Theme::dim);
        if (strips[(size_t) v].mode.box.getSelectedItemIndex() == (int) vc::VoiceMode::Midi)
            g.drawText (u8 ("Canta la nota MIDI"), area.getX() + 12, area.getY() + 85, 180, 24, juce::Justification::centredLeft);
        else if (strips[(size_t) v].mode.box.getSelectedItemIndex() == (int) vc::VoiceMode::Diatonic && processor.arrangeStyle() >= 0)
            g.drawText ("Reparto: " + arrange.box.getText(), area.getX() + 12, area.getY() + 85, 180, 24, juce::Justification::centredLeft);
        g.drawText ("Nivel", area.getX() + 12, area.getY() + 114, 40, 24, juce::Justification::centredLeft);
        g.drawText ("Pan", area.getX() + 12, area.getY() + 138, 40, 24, juce::Justification::centredLeft);
    }

    drawPanel (g, { 20, 408, 860, 178 }, "AJUSTES", Theme::silver);
    g.setFont (Theme::font (12.0f));
    g.setColour (Theme::dim);
    static const char* left[] = { "Tonalidad", "Tesitura", "MIDI", "Salida" };
    static const char* right[] = { "Nivel lead", "Puerta", "Consonantes", "Glide", "Natural" };
    static const char* trackLeft[] = { "Tonalidad", "", "MIDI", "Salida" };
    static const char* trackRight[] = { "Nivel lead", "Afin. dura", "Variación", "", "" };
    const bool tracking = processor.trackMode();
    for (int i = 0; i < 5; ++i)
    {
        if (tracking)
        {
            if (i < 4) g.drawText (trackLeft[i], 32, 440 + i * 29, 78, 24, juce::Justification::centredLeft);
            g.drawText (u8 (trackRight[i]), 299, 440 + i * 29, 86, 24, juce::Justification::centredLeft);
            continue;
        }
        if (i < 4) g.drawText (left[i], 32, 440 + i * 29, 78, 24, juce::Justification::centredLeft);
        g.drawText (right[i], 299, 440 + i * 29, 86, 24, juce::Justification::centredLeft);
    }
    g.drawText ("Reparto", 580, 440, 76, 24, juce::Justification::centredLeft);
    if (processor.arrangeStyle() >= 0) g.drawText ("Altura", 580, 469, 76, 24, juce::Justification::centredLeft);
    if (! key.box.isVisible())
    {
        const auto inUse = processor.scaleInUse();
        const auto known = [&] (const vc::harmony::Scale& s) { return s == inUse; };
        const auto name = known (vc::harmony::Scale::major (inUse.tonic)) ? juce::String ("mayor")
                        : known (vc::harmony::Scale::naturalMinor (inUse.tonic)) ? juce::String ("menor")
                        : processor.liveScaleName().isNotEmpty() ? processor.liveScaleName() : juce::String ("escala de Live");
        g.setColour (processor.link->alive() ? Theme::good : Theme::warning);
        g.setFont (Theme::font (13.0f, true));
        g.drawFittedText (key.box.getItemText (inUse.tonic) + " " + name, 110, 440, 165, 24, juce::Justification::centredLeft, 1);
        g.setFont (Theme::font (12.0f));
        g.setColour (Theme::dim);
    }
    auto help = juce::Rectangle<int> (580, 528, 286, 56);
    if (tracking)
    {
        g.drawFittedText (u8 ("1. Pulsa «Capturar» y reproduce la canción, o arrastra un archivo de audio.\n"
                              "2. Elige tonalidad, acordes y reparto. 3. «Editar notas»."), help, juce::Justification::topLeft, 4);
        return;
    }
    g.drawFittedText (u8 ("Tesitura: la más aguda que cubra tu voz. Grave llega a Re2, Media a La2 y Aguda a Mi3."),
                      help, juce::Justification::topLeft, 4);
}

/** Panel del modo Pista: estado, forma de onda capturada y cursor de la canción. */
void VocalChiefEditor::paintTrack (juce::Graphics& g)
{
    const auto u8 = [] (const char* s) { return juce::String::fromUTF8 (s); };
    using Status = vc::TrackMode::Status;
    using Problem = vc::TrackMode::Problem;
    const auto area = juce::Rectangle<int> (20, 66, 426, 140);
    drawPanel (g, area, "PISTA", dragging ? Theme::good : Theme::accent);
    const auto view = processor.track.overview();
    const auto status = processor.track.status();
    const auto clock = [] (double s) {
        const int total = (int) std::max (0.0, s);
        return juce::String (total / 60) + ":" + juce::String (total % 60).paddedLeft ('0', 2);
    };

    juce::String text;
    auto colour = Theme::text;
    switch (status)
    {
        case Status::Empty:     text = u8 ("Sin voz: captura esta pista o arrastra un audio"); break;
        case Status::Armed:     text = u8 ("Reproduce la canción para empezar a capturar"); colour = Theme::warning; break;
        case Status::Capturing: text = "Capturando..."; colour = Theme::danger; break;
        case Status::Loading:   text = "Leyendo el audio..."; colour = Theme::accent2; break;
        case Status::Analysing: text = "Buscando las notas..."; colour = Theme::accent2; break;
        case Status::Rendering: text = u8 ("Calculando las armonías..."); colour = Theme::accent2; break;
        case Status::Ready:
            text = "Lista";
            if (view != nullptr) text << u8 (" · ") << clock (view->seconds) << " desde " << clock (view->start) << u8 (" · ") << view->notes << " notas";
            colour = Theme::good;
            if (processor.track.mismatch()) { text = u8 ("La pista ya no coincide con la voz capturada"); colour = Theme::warning; }
            break;
    }
    if (status == Status::Empty || status == Status::Ready)
        switch (processor.track.problem())
        {
            case Problem::None:    break;
            case Problem::Silence: text = u8 ("No ha llegado voz: no se ha capturado nada"); colour = Theme::danger; break;
            case Problem::BadFile: text = u8 ("No se puede leer ese audio"); colour = Theme::danger; break;
            case Problem::TooLong: text = u8 ("Audio demasiado largo (máximo, 10 minutos)"); colour = Theme::danger; break;
        }
    if (! processor.telemetry.hasTransport.load())
    {
        text = u8 ("Este modo necesita un DAW: aquí no hay canción que seguir");
        colour = Theme::warning;
    }
    g.setFont (Theme::font (13.0f));
    g.setColour (dragging ? Theme::good : colour);
    g.drawText (dragging ? (processor.track.edited() ? u8 ("Suelta el audio: sustituye la voz y borra los retoques") : u8 ("Suelta el audio: se coloca en el cursor de la canción")) : text, area.getX() + 90, area.getY() + 7, area.getWidth() - 104, 18, juce::Justification::centredRight);

    const auto wave = juce::Rectangle<float> (34.0f, 98.0f, 398.0f, 68.0f);
    g.setColour (Theme::well);
    g.fillRoundedRectangle (wave, 4.0f);
    if (view == nullptr || view->seconds <= 0.0)
        return;
    float peak = 1.0e-4f;
    for (float p : view->peaks) peak = std::max (peak, p);
    g.setColour (Theme::accent.withAlpha (0.75f));
    for (size_t i = 0; i < view->peaks.size(); ++i)
    {
        const float h = std::max (1.0f, 60.0f * view->peaks[i] / peak);
        g.fillRect (wave.getX() + wave.getWidth() * (float) i / (float) view->peaks.size(), wave.getCentreY() - h * 0.5f, 1.0f, h);
    }
    const double at = (processor.songSeconds() - view->start) / view->seconds;
    if (at >= 0.0 && at <= 1.0)
    {
        g.setColour (Theme::text);
        g.fillRect (wave.getX() + wave.getWidth() * (float) at, wave.getY(), 1.5f, wave.getHeight());
    }
}

bool VocalChiefEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    if (files.size() != 1)
        return false;
    return juce::File (files[0]).hasFileExtension ("mid;midi") || (processor.trackMode() && juce::File (files[0]).hasFileExtension ("wav;aif;aiff;flac;ogg;mp3"));
}

void VocalChiefEditor::filesDropped (const juce::StringArray& files, int, int)
{
    dragging = false;
    if (files.size() == 1 && juce::File (files[0]).hasFileExtension ("mid;midi"))
    {
        // Se coloca en el compás del cursor; si no había fuente de acordes, se enciende.
        const double bar = processor.harmony.view (0.0, 0.0).barBeats;
        if (processor.harmony.importMidi (juce::File (files[0]), std::floor (std::max (0.0, processor.telemetry.ppq.load()) / bar + 1.0e-6) * bar) && processor.chordSource() == vc::ChordSource::Off)
            if (auto* p = processor.state.getParameter ("chords")) p->setValueNotifyingHost (p->convertTo0to1 ((float) (int) vc::ChordSource::Best));
        showChords (true);
        return;
    }
    if (files.size() == 1)
        processor.track.loadFile (juce::File (files[0]), processor.songSeconds());
}
