#include "PluginEditor.h"

namespace Theme
{
// Tokens neutros y de módulo de la familia (copiados de Reanima/Source/Look.h, commit f8f27c4).
const juce::Colour bg { 0xff0c0e12 }, panelTop { 0xff1c2029 }, panel { 0xff151820 }, panelEdge { 0xff2b313d };
const juce::Colour well { 0xff08090c }, text { 0xffe6eaf1 }, dim { 0xff8b94a6 };
const juce::Colour accent { 0xff3fc8ff }, good { 0xff7be08a }, accent2 { 0xffff9a3c }, violet { 0xffb79bff };
const juce::Colour pink { 0xffff86b4 }, silver { 0xffc3cddd }, warning { 0xffffd257 }, danger { 0xffff4d4d };

inline juce::Colour voice (int i)
{
    static const juce::Colour c[] = { accent, good, accent2, violet };
    return c[juce::jlimit (0, 3, i)];
}

inline juce::Font font (float size, bool bold = false)
{
    const int style = bold ? juce::Font::bold : juce::Font::plain;
   #if JUCE_WINDOWS
    return juce::FontOptions ("Segoe UI", size, style);
   #else
    return juce::FontOptions (size, style);
   #endif
}
inline juce::Font caps (float size) { return font (size, true).withExtraKerningFactor (0.08f); }
}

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

juce::String noteName (int n) { return n < 0 ? juce::String (juce::String::fromUTF8 ("—")) : juce::MidiMessage::getMidiNoteName (n, true, true, 4); }
}

VocalChiefEditor::VocalChiefEditor (VocalChiefProcessor& p) : AudioProcessorEditor (p), processor (p)
{
    addChoice (key, "key");
    addChoice (scale, "scale");
    addChoice (reg, "register");
    addChoice (midiMode, "midiMode");
    addChoice (output, "outputMode");
    addSlider (leadLevel, "leadLevel", Theme::silver);
    addSlider (gate, "gate", Theme::silver);
    addSlider (consonants, "consonants", Theme::silver);
    addSlider (glide, "glide", Theme::silver);
    addSlider (natural, "natural", Theme::silver);
    align.box.setButtonText (juce::String::fromUTF8 ("Alinear lead con las armonías"));
    align.box.setColour (juce::ToggleButton::textColourId, Theme::text);
    align.box.setColour (juce::ToggleButton::tickColourId, Theme::accent);
    addAndMakeVisible (align.box);
    align.attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (processor.state, "alignLead", align.box);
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
    setSize (900, 600);
    timerCallback();
    startTimerHz (20);
}

VocalChiefEditor::~VocalChiefEditor() { stopTimer(); }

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
        s.degrees.box.setVisible (mode == (int) vc::VoiceMode::Diatonic);
    }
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
    g.drawText (u8 ("BLACKPANDA  ·  LIVE  ·  ") + juce::String (JucePlugin_VersionString), 20, 40, 400, 14, juce::Justification::centredLeft);
    g.setFont (Theme::font (12.0f));
    g.drawText (juce::AudioProcessor::getWrapperTypeDescription (processor.wrapperType) + u8 ("   ·   ") + juce::String (processor.getSampleRate() / 1000.0, 1)
                    + " kHz", 580, 18, 300, 20, juce::Justification::centredRight);

    // Voz principal: qué está haciendo y qué nota se ha decidido.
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
        row (g, r, "Frecuencia", f0 > 0.0f ? juce::String (f0, 1) + " Hz" : u8 ("—"));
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
        g.drawText ("Nivel", area.getX() + 12, area.getY() + 114, 40, 24, juce::Justification::centredLeft);
        g.drawText ("Pan", area.getX() + 12, area.getY() + 138, 40, 24, juce::Justification::centredLeft);
    }

    drawPanel (g, { 20, 408, 860, 178 }, "AJUSTES", Theme::silver);
    g.setFont (Theme::font (12.0f));
    g.setColour (Theme::dim);
    static const char* left[] = { "Tonalidad", "Tesitura", "MIDI", "Salida" };
    static const char* right[] = { "Nivel lead", "Puerta", "Consonantes", "Glide", "Natural" };
    for (int i = 0; i < 5; ++i)
    {
        if (i < 4) g.drawText (left[i], 32, 440 + i * 29, 78, 24, juce::Justification::centredLeft);
        g.drawText (right[i], 299, 440 + i * 29, 86, 24, juce::Justification::centredLeft);
    }
    auto help = juce::Rectangle<int> (580, 440, 286, 140);
    g.drawFittedText (u8 ("Diatónico: la voz sigue la tonalidad elegida.\n"
                          "Intervalo fijo: siempre los mismos semitonos.\n"
                          "MIDI: canta la nota que tocas.\n\n"
                          "Natural: afinación y timbre propios en cada voz, con dos o más encendidas.\n"
                          "Tesitura: elige la más aguda que cubra tu voz. Grave llega a Re2, Media a La2 y Aguda a Mi3."),
                      help, juce::Justification::topLeft, 9);
}
