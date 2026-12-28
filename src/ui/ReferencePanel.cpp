#include "ReferencePanel.h"
#include "Theme.h"

using Theme::u8;
using Status = vc::Reference::Status;

ReferencePanel::ReferencePanel (VocalChiefProcessor& p) : processor (p)
{
    setOpaque (true);
    const auto button = [this] (juce::TextButton& b, const char* text, const char* tip, std::function<void()> f) {
        b.setButtonText (u8 (text));
        b.setTooltip (u8 (tip));
        b.setColour (juce::TextButton::buttonColourId, Theme::well);
        b.setColour (juce::TextButton::textColourOffId, Theme::text);
        b.setColour (juce::ComboBox::outlineColourId, Theme::panelEdge);
        b.onClick = std::move (f);
        addAndMakeVisible (b);
    };
    button (fileButton, "Elegir audio...", "Un archivo WAV, AIFF, FLAC, OGG o MP3 de hasta 15 minutos. También puedes soltarlo en esta ventana.", [this] { choose(); });
    button (playButton, "Reproducir", "Pone la base en marcha o la para.", [this] { processor.reference.play (! processor.reference.playing()); refresh(); });
    button (startButton, "Al principio", "Vuelve al principio de la base.", [this] { processor.reference.seek (0.0); });
    button (removeButton, "Quitar", "Quita la base. El archivo no se toca.", [this] { processor.reference.remove(); refresh(); });
    const auto slider = [this] (juce::Slider& s, double lo, double hi, double step, double normal, const char* unit, const char* tip, std::atomic<float>& value) {
        s.setSliderStyle (juce::Slider::LinearHorizontal);
        s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 80, 20);
        s.setRange (lo, hi, step);
        s.setValue (value.load(), juce::dontSendNotification);
        s.setDoubleClickReturnValue (true, normal);
        s.setTextValueSuffix (u8 (unit));
        s.setTooltip (u8 (tip));
        s.setColour (juce::Slider::trackColourId, Theme::silver.withAlpha (0.7f));
        s.setColour (juce::Slider::backgroundColourId, Theme::well);
        s.setColour (juce::Slider::thumbColourId, Theme::silver);
        s.setColour (juce::Slider::textBoxTextColourId, Theme::text);
        s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        s.onValueChange = [&s, &value] { value = (float) s.getValue(); };
        addAndMakeVisible (s);
    };
    slider (level, -60.0, 6.0, 0.1, 0.0, " dB", "Volumen de la base. No cambia el de tu voz ni el de las armonías.", p.reference.level);
    slider (tempo, 30.0, 300.0, 0.1, 120.0, " BPM", "El tempo de la canción. Con él avanzan los acordes escritos: el compás 1 empieza donde empieza el archivo.", p.reference.tempo);
    refresh();
}

void ReferencePanel::choose()
{
    chooser = std::make_unique<juce::FileChooser> ("Elige la base", processor.reference.file(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [w = juce::Component::SafePointer<ReferencePanel> (this)] (const juce::FileChooser& c) {
        if (w != nullptr && c.getResult() != juce::File()) w->open (c.getResult());
    });
}

void ReferencePanel::refresh()
{
    const auto& r = processor.reference;
    const bool ready = r.status() == Status::Ready;
    playButton.setButtonText (r.playing() ? "Parar" : "Reproducir");
    playButton.setEnabled (ready);
    startButton.setEnabled (ready);
    removeButton.setEnabled (r.status() != Status::Empty);
    if (! level.isMouseButtonDown() && ! level.hasKeyboardFocus (true)) level.setValue (r.level.load(), juce::dontSendNotification);
    if (! tempo.isMouseButtonDown() && ! tempo.hasKeyboardFocus (true)) tempo.setValue (r.tempo.load(), juce::dontSendNotification);
    repaint();
}

void ReferencePanel::mouseDown (const juce::MouseEvent& e)
{
    if (const auto v = processor.reference.overview(); v != nullptr && wave.contains (e.getMouseDownPosition()))
        processor.reference.seek (v->seconds * juce::jlimit (0.0, 1.0, (e.position.x - (double) wave.getX()) / wave.getWidth()));
}

void ReferencePanel::resized()
{
    fileButton.setBounds (20, 60, 150, 28);
    playButton.setBounds (180, 60, 120, 28);
    startButton.setBounds (310, 60, 120, 28);
    removeButton.setBounds (440, 60, 90, 28);
    level.setBounds (110, 320, 300, 24);
    tempo.setBounds (510, 320, 300, 24);
}

void ReferencePanel::paint (juce::Graphics& g)
{
    g.fillAll (Theme::bg);
    const auto& r = processor.reference;
    const auto view = r.overview();
    const auto clock = [] (double s) { const int t = (int) std::max (0.0, s); return juce::String (t / 60) + ":" + juce::String (t % 60).paddedLeft ('0', 2); };
    g.setFont (Theme::caps (12.0f));
    g.setColour (Theme::text);
    g.drawText ("BASE", 100, 15, 400, 18, juce::Justification::centredLeft);

    juce::String text;
    auto colour = Theme::dim;
    switch (r.status())
    {
        case Status::Empty:   text = u8 ("Elige un audio, o suéltalo aquí, para cantar encima"); break;
        case Status::Loading: text = "Leyendo " + r.file().getFileName() + "..."; colour = Theme::accent2; break;
        case Status::Ready:   text = r.file().getFileName() + u8 ("  ·  ") + clock (r.seconds()) + " de " + clock (view != nullptr ? view->seconds : 0.0); colour = Theme::good; break;
        case Status::BadFile: text = "No se puede leer " + r.file().getFileName(); colour = Theme::danger; break;
        case Status::TooLong: text = u8 ("Demasiado largo: el máximo son 15 minutos"); colour = Theme::danger; break;
    }
    g.setFont (Theme::font (14.0f));
    g.setColour (colour);
    g.drawText (text, 20, 112, 860, 24, juce::Justification::centredLeft);

    const auto area = wave.toFloat();
    g.setColour (Theme::well);
    g.fillRoundedRectangle (area, 5.0f);
    if (view != nullptr && ! view->peaks.empty())
    {
        float peak = 1.0e-4f;
        for (float p : view->peaks) peak = std::max (peak, p);
        g.setColour (Theme::silver.withAlpha (0.7f));
        for (int x = 0; x < wave.getWidth(); ++x)
        {
            const float h = std::max (1.0f, 0.92f * area.getHeight() * view->peaks[(size_t) x * view->peaks.size() / (size_t) wave.getWidth()] / peak);
            g.fillRect (area.getX() + (float) x, area.getCentreY() - 0.5f * h, 1.0f, h);
        }
        g.setColour (Theme::text);
        g.fillRect (area.getX() + area.getWidth() * (float) juce::jlimit (0.0, 1.0, r.seconds() / std::max (0.001, view->seconds)), area.getY(), 1.5f, area.getHeight());
    }
    g.setFont (Theme::font (12.0f));
    g.setColour (Theme::dim);
    g.drawText ("Volumen", 20, 320, 90, 24, juce::Justification::centredLeft);
    g.drawText ("Tempo", 440, 320, 70, 24, juce::Justification::centredLeft);
    g.setFont (Theme::font (13.0f));
    g.drawFittedText (u8 ("Mientras suena, avanzan los acordes que hayas escrito en «Acordes», según el tempo. Si no sabes los acordes, elige ahí «De oído»: se reconocen escuchando la base.\n"
                          "Con la base también funciona el modo Pista: elígelo arriba, pulsa Capturar y reproduce.\nUsa auriculares: si la base sale por altavoces, entra por el micrófono y confunde las armonías."),
                      { 20, 366, 860, 90 }, juce::Justification::topLeft, 5);
}
