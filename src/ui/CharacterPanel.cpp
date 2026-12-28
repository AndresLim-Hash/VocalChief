#include "CharacterPanel.h"
#include "Theme.h"

using Theme::u8;

namespace
{
constexpr struct { const char *name, *tip; float timbre[4], vibrato[4]; } made[] = {
    { "Natural", "Todas con tu timbre.", { 0.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } },
    { "Coro", "Cuatro personas parecidas, cada una con algo de vibrato.", { 0.6f, -0.6f, 0.9f, -0.9f }, { 20.0f, 25.0f, 15.0f, 20.0f } },
    { "Doble", "Tú varias veces, con diferencias mínimas.", { 0.2f, -0.2f, 0.3f, -0.3f }, { 0.0f, 0.0f, 0.0f, 0.0f } },
    { "Contraste", "Voces claramente distintas: de la más pequeña a la más grande.", { 2.5f, 1.0f, -1.5f, -3.0f }, { 35.0f, 20.0f, 20.0f, 10.0f } } };
}

CharacterPanel::CharacterPanel (VocalChiefProcessor& p) : processor (p)
{
    setOpaque (true);
    for (int i = 0; i < 4; ++i)
    {
        auto& b = quick[(size_t) i];
        b.setButtonText (u8 (made[i].name));
        b.setTooltip (u8 (made[i].tip));
        b.setColour (juce::TextButton::buttonColourId, Theme::well);
        b.setColour (juce::TextButton::buttonOnColourId, Theme::accent.darker (0.6f));
        b.setColour (juce::TextButton::textColourOffId, Theme::text);
        b.setColour (juce::TextButton::textColourOnId, Theme::text);
        b.setColour (juce::ComboBox::outlineColourId, Theme::panelEdge);
        b.onClick = [this, i] { choose (i); };
        addAndMakeVisible (b);
    }
    const auto add = [this] (juce::Slider& s, const juce::String& id, juce::Colour colour, const juce::String& tip) {
        s.setSliderStyle (juce::Slider::LinearHorizontal);
        s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 56, 20);
        s.setColour (juce::Slider::trackColourId, colour.withAlpha (0.7f));
        s.setColour (juce::Slider::backgroundColourId, Theme::well);
        s.setColour (juce::Slider::thumbColourId, colour);
        s.setColour (juce::Slider::textBoxTextColourId, Theme::text);
        s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        s.setTooltip (tip);
        addAndMakeVisible (s);
        links.push_back (std::make_unique<Link> (processor.state, id, s));
        if (const auto* param = processor.state.getParameter (id)) s.setTextValueSuffix (" " + param->getLabel());
    };
    for (int v = 0; v < vc::numVoices; ++v)
    {
        const auto name = "H" + juce::String (v + 1), id = "h" + juce::String (v + 1);
        add (timbre[(size_t) v], id + "Timbre", Theme::voice (v), name + u8 (": a la izquierda, una voz más grande y oscura; a la derecha, más pequeña y clara. La nota no cambia."));
        add (vibrato[(size_t) v], id + "Vibrato", Theme::voice (v), name + u8 (": vibrato propio en las notas largas, además del tuyo."));
        add (consonants[(size_t) v], id + "Consonants", Theme::voice (v), name + u8 (": cuánto se oyen sus consonantes. Bajarlas en alguna voz evita que las eses se amontonen."));
        add (breaths[(size_t) v], id + "Breaths", Theme::voice (v), name + u8 (": cuánto se oyen sus respiraciones. A 0, solo respiras tú."));
    }
}

void CharacterPanel::choose (int c)
{
    const auto put = [this] (const juce::String& id, float value) {
        auto* p = processor.state.getParameter (id);
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (value));
        p->endChangeGesture();
    };
    for (int v = 0; v < vc::numVoices; ++v)
    {
        put ("h" + juce::String (v + 1) + "Timbre", made[c].timbre[v]);
        put ("h" + juce::String (v + 1) + "Vibrato", made[c].vibrato[v]);
    }
    refresh();
}

void CharacterPanel::refresh()
{
    for (int i = 0; i < 4; ++i)
    {
        bool same = true;
        for (int v = 0; v < vc::numVoices; ++v)
            same = same && std::abs (processor.state.getRawParameterValue ("h" + juce::String (v + 1) + "Timbre")->load() - made[i].timbre[v]) < 0.05f
                        && std::abs (processor.state.getRawParameterValue ("h" + juce::String (v + 1) + "Vibrato")->load() - made[i].vibrato[v]) < 0.5f;
        quick[(size_t) i].setToggleState (same, juce::dontSendNotification);
    }
}

void CharacterPanel::resized()
{
    for (int i = 0; i < 4; ++i) quick[(size_t) i].setBounds (20 + i * 217, 56, 209, 30);
    for (int v = 0; v < vc::numVoices; ++v)
    {
        auto r = column (v).reduced (12, 0).withTrimmedTop (62);
        for (auto* s : { &timbre[(size_t) v], &vibrato[(size_t) v], &consonants[(size_t) v], &breaths[(size_t) v] })
        {
            s->setBounds (r.removeFromTop (24));
            r.removeFromTop (28);
        }
    }
}

void CharacterPanel::paint (juce::Graphics& g)
{
    g.fillAll (Theme::bg);
    g.setFont (Theme::caps (12.0f));
    g.setColour (Theme::text);
    g.drawText (u8 ("CARÁCTER DE LAS VOCES"), 100, 15, 400, 18, juce::Justification::centredLeft);
    for (int v = 0; v < vc::numVoices; ++v)
    {
        const auto r = column (v);
        g.setColour (Theme::panel);
        g.fillRoundedRectangle (r.toFloat().reduced (0.5f), 7.0f);
        g.setColour (Theme::panelEdge);
        g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 7.0f, 1.0f);
        g.setColour (Theme::voice (v));
        g.setFont (Theme::font (18.0f, true));
        g.drawText ("H" + juce::String (v + 1), r.getX() + 14, r.getY() + 8, 60, 24, juce::Justification::centredLeft);
        g.setFont (Theme::font (12.0f));
        g.setColour (Theme::dim);
        static const char* names[] = { "Timbre", "Vibrato propio", "Consonantes", "Respiraciones" };
        for (int i = 0; i < 4; ++i) g.drawText (names[i], r.getX() + 14, r.getY() + 42 + 52 * i, 120, 20, juce::Justification::centredLeft);
    }
    g.setFont (Theme::font (13.0f));
    g.setColour (Theme::dim);
    g.drawFittedText (u8 (processor.trackMode() ? "El timbre hace la voz más grande o más pequeña sin cambiar la nota. Se suma al timbre de cada nota en «Editar notas». Cada cambio vuelve a calcular la voz.\nPara que además entren y afinen a su aire, sube Variación en la ventana principal.\nLas consonantes y las respiraciones se reconocen solas: si alguna se confunde, ajusta el volumen de la nota de al lado."
                                                : "El timbre hace la voz más grande o más pequeña sin cambiar la nota. El vibrato propio entra en las notas largas.\nPara que además afinen a su aire, sube Natural en la ventana principal.\nConsonantes y Respiraciones se suman al control Consonantes de la ventana principal, que vale para todas. En directo, una respiración tarda una décima en reconocerse."),
                      { 20, 390, 860, 90 }, juce::Justification::topLeft, 5);
}
