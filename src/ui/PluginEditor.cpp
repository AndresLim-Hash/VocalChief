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
    g.drawText (name, line.removeFromLeft (170), juce::Justification::centredLeft);
    g.setColour (valueColour);
    g.drawText (value, line, juce::Justification::centredLeft);
}

juce::String yesNo (bool b) { return b ? juce::String::fromUTF8 ("sí") : "no"; }

juce::String noteName (int n) { return n < 0 ? juce::String (juce::String::fromUTF8 ("—")) : juce::MidiMessage::getMidiNoteName (n, true, true, 4); }
}

VocalChiefEditor::VocalChiefEditor (VocalChiefProcessor& p) : AudioProcessorEditor (p), processor (p)
{
    auto setup = [this] (juce::ComboBox& box, const juce::String& id,
                         std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>& att)
    {
        if (auto* param = dynamic_cast<juce::AudioParameterChoice*> (processor.state.getParameter (id)))
            box.addItemList (param->choices, 1);
        box.setColour (juce::ComboBox::backgroundColourId, Theme::well);
        box.setColour (juce::ComboBox::outlineColourId, Theme::panelEdge);
        box.setColour (juce::ComboBox::textColourId, Theme::text);
        addAndMakeVisible (box);
        att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (processor.state, id, box);
    };
    setup (outputMode, "outputMode", outputAtt);
    setup (midiMode, "midiMode", midiAtt);
    setup (latency, "testLatency", latencyAtt);
    tones.setColour (juce::ToggleButton::textColourId, Theme::text);
    tones.setColour (juce::ToggleButton::tickColourId, Theme::accent);
    addAndMakeVisible (tones);
    tonesAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (processor.state, "testTones", tones);

    setSize (820, 520);
    startTimerHz (15);
}

VocalChiefEditor::~VocalChiefEditor() { stopTimer(); }

void VocalChiefEditor::resized()
{
    auto controls = juce::Rectangle<int> (20 + 9 + 170, 354, 380 - 9 - 170 - 20, 24);
    outputMode.setBounds (controls);
    midiMode.setBounds (controls.translated (0, 34));
    latency.setBounds (controls.translated (0, 68));
    tones.setBounds (controls.translated (0, 102));
}

void VocalChiefEditor::paint (juce::Graphics& g)
{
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
    g.drawText (juce::String::fromUTF8 ("BLACKPANDA  ·  POC-9 HOST / DAW  ·  ") + juce::String (JucePlugin_VersionString), 20, 40, 400, 14,
                juce::Justification::centredLeft);
    g.setFont (Theme::font (12.0f));
    g.drawText (juce::String ("Formato: ") + juce::AudioProcessor::getWrapperTypeDescription (processor.wrapperType)
                    + juce::String::fromUTF8 ("   ·   ") + juce::String (processor.getSampleRate() / 1000.0, 1) + juce::String::fromUTF8 (" kHz   ·   bloque máx. ")
                    + juce::String (t.maxBlockSeen.load()),
                420, 18, 380, 20, juce::Justification::centredRight);

    // MIDI (rosa: expresión MIDI en la familia).
    {
        auto area = juce::Rectangle<int> (20, 66, 380, 150);
        drawPanel (g, area, "MIDI", Theme::pink);
        auto r = area.reduced (9, 0).withTrimmedTop (32);
        const bool any = t.midiNoteOns.load() > 0;
        row (g, r, "Notas recibidas", juce::String (t.midiNoteOns.load()), any ? Theme::good : Theme::danger);
        row (g, r, juce::String::fromUTF8 ("Última nota / canal"), noteName (t.lastNote.load()) + "  /  " + juce::String (t.lastChannel.load()));
        if (! any)
            row (g, r, "", juce::String::fromUTF8 ("No llega MIDI: enruta una pista MIDI a VocalChief"), Theme::danger);
    }

    // Entradas.
    {
        auto area = juce::Rectangle<int> (420, 66, 380, 150);
        drawPanel (g, area, "ENTRADAS", Theme::silver);
        auto r = area.reduced (9, 0).withTrimmedTop (32);
        const auto db = [] (float rms) { return rms > 1.0e-6f ? juce::String (juce::Decibels::gainToDecibels (rms), 1) + " dBFS" : juce::String ("silencio"); };
        row (g, r, "Lead (canales)", juce::String (t.mainInChannels.load()) + juce::String::fromUTF8 ("   ·   ") + db (t.leadRms.load()));
        const int sc = t.sidechainChannels.load();
        row (g, r, "Sidechain (canales)", sc > 0 ? juce::String (sc) + juce::String::fromUTF8 ("   ·   ") + db (t.sidechainRms.load()) : juce::String ("no conectado"),
             sc > 0 ? Theme::good : Theme::dim);
        row (g, r, "Transporte", t.hasTransport.load() ? (t.playing.load() ? juce::String ("en marcha") : juce::String ("parado"))
                                                      : juce::String (juce::String::fromUTF8 ("sin información")));
        row (g, r, "PPQ / BPM", juce::String (t.ppq.load(), 2) + "  /  " + juce::String (t.bpm.load(), 1));
    }

    // Voces H1-H4 (colores de voz, D-044).
    {
        auto area = juce::Rectangle<int> (20, 228, 780, 80);
        drawPanel (g, area, "VOCES (TONOS DE PRUEBA)", Theme::text);
        for (int v = 0; v < vc::numVoices; ++v)
        {
            auto cell = juce::Rectangle<int> (29 + v * 192, 260, 180, 38);
            g.setColour (Theme::well);
            g.fillRoundedRectangle (cell.toFloat(), 4.0f);
            const int note = t.voiceNote[v].load();
            g.setColour (note >= 0 ? Theme::voice (v) : Theme::panelEdge);
            g.drawRoundedRectangle (cell.toFloat().reduced (0.5f), 4.0f, 1.0f);
            g.setFont (Theme::caps (11.5f));
            g.drawText ("H" + juce::String (v + 1), cell.withTrimmedLeft (10), juce::Justification::centredLeft);
            g.setFont (Theme::font (13.0f, true));
            g.setColour (note >= 0 ? Theme::text : Theme::dim);
            g.drawText (noteName (note), cell.withTrimmedRight (10), juce::Justification::centredRight);
        }
    }

    // Ajustes de la prueba.
    {
        auto area = juce::Rectangle<int> (20, 320, 380, 180);
        drawPanel (g, area, "PRUEBA", Theme::accent);
        g.setFont (Theme::font (12.0f));
        g.setColour (Theme::dim);
        const char* names[] = { "Salida", "MIDI directo", "Latencia (muestras)", "" };
        for (int i = 0; i < 4; ++i)
            g.drawText (juce::String::fromUTF8 (names[i]), 29, 354 + i * 34, 170, 24, juce::Justification::centredLeft);
    }

    // Salidas y latencia (plata: SALIDA en la familia).
    {
        auto area = juce::Rectangle<int> (420, 320, 380, 180);
        drawPanel (g, area, "SALIDA", Theme::silver);
        auto r = area.reduced (9, 0).withTrimmedTop (32);
        row (g, r, "Salidas H1-H4 activas", juce::String (t.activeAuxOutputs.load()) + " de 4",
             t.activeAuxOutputs.load() > 0 ? Theme::good : Theme::dim);
        row (g, r, "Modo efectivo", t.stemsActive.load() ? juce::String ("STEMS") : juce::String ("MIX"));
        if (t.stemsFallback.load())
            row (g, r, "", juce::String::fromUTF8 ("El DAW no conectó H1-H4: se usa MIX"), Theme::danger);
        row (g, r, "Latencia declarada", juce::String (t.latencyApplied.load()) + " muestras");
        if (t.latencyPending.load())
            row (g, r, "", juce::String::fromUTF8 ("Se aplicará al parar el transporte: ") + juce::String (t.latencyRequested.load()),
                 Theme::warning);
        row (g, r, "Render offline (host)", yesNo (t.nonRealtime.load()));
    }
}
