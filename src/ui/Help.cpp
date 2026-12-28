// La ayuda de la ventana: textos emergentes, menú «?» y visita guiada. La guía en PDF se escribe en docs/manual/.
#include "PluginEditor.h"
#include "Theme.h"

using Theme::u8;

void VocalChiefEditor::addTooltips()
{
    tooltips.setColour (juce::TooltipWindow::backgroundColourId, Theme::panelTop);
    tooltips.setColour (juce::TooltipWindow::textColourId, Theme::text);
    tooltips.setColour (juce::TooltipWindow::outlineColourId, Theme::panelEdge);

    engineMode.box.setTooltip (u8 ("LIVE: armoniza lo que cantas en el momento. Pista: armoniza una voz ya grabada, y sus notas se pueden corregir."));
    key.box.setTooltip (u8 ("La nota principal de la canción. La siguen las voces en modo Diatónico."));
    scale.box.setTooltip (u8 ("Mayor o menor. La siguen las voces en modo Diatónico."));
    keyFromLive.box.setTooltip (u8 ("Sigue la tonalidad, la escala y la afinación de Ableton Live. Necesita MASTER LINK en una pista MIDI del proyecto: "
                                    "se instala con VocalChief, búscalo en el navegador de Live."));
    chordsButton.setTooltip (u8 ("Las voces en modo Diatónico se ajustan a los acordes: escritos, por MIDI, de Live o de oído."));
    arrange.box.setTooltip (u8 ("Por intervalos: cada voz en Diatónico sigue el suyo. Con un estilo, se reparten entre ellas las notas del acorde: H1 es la más aguda."));
    arrangeHeight.box.setTooltip (u8 ("Dónde van las voces del reparto: donde diga el estilo, o todas por encima o por debajo de la tuya."));
    optionsButton.setTooltip (u8 ("Cuatro soluciones para cada acorde: segura, con color, abierta e independiente. Elige la que más te guste en cada uno."));
    characterButton.setTooltip (u8 ("El timbre, el vibrato, las consonantes y las respiraciones de cada armonía, para que parezcan personas distintas."));
    baseButton.setTooltip (u8 ("El audio que suena de acompañamiento mientras cantas. También hace avanzar los acordes escritos."));
    playButton.setTooltip (u8 ("Pone la base en marcha o la para."));
    presetsButton.setTooltip (u8 ("Voces ya preparadas, y las que guardes tú. No cambian la tonalidad ni los acordes."));
    harmonyLevel.box.setTooltip (u8 ("Volumen de las cuatro armonías a la vez."));
    reg.box.setTooltip (u8 ("Elige la más aguda que cubra tu voz: cuanto más aguda, antes llegan las armonías. Cambia al parar la canción."));
    midiMode.box.setTooltip (u8 ("Para las voces en modo MIDI. Un canal por altura: la nota más aguda va a la primera voz. "
                                 "Canales 1-4: cada canal lleva una voz."));
    output.box.setTooltip (u8 ("MIX: todo sale por la pista. STEMS: cada armonía sale también por separado, para llevarla a otra pista."));
    leadLevel.box.setTooltip (u8 ("Volumen de tu voz. No cambia el de las armonías."));
    gate.box.setTooltip (u8 ("Por debajo de este nivel no hay armonías. Súbela si se cuela ruido u otro cantante."));
    consonants.box.setTooltip (u8 ("Cuánto se oyen las consonantes y el aire en las armonías."));
    glide.box.setTooltip (u8 ("Lo que tarda cada armonía en pasar de una nota a otra."));
    natural.box.setTooltip (u8 ("Afinación y timbre propios en cada voz, para que no suenen a copias. Actúa con dos o más encendidas."));
    align.box.setTooltip (u8 ("Retrasa tu voz unas milésimas para que suene a la vez que las armonías. Añade latencia."));
    trackLead.box.setTooltip (u8 ("Apagado, esta pista canta solo las armonías. Encendido, suena también la voz capturada."));
    hardness.box.setTooltip (u8 ("0 %: conserva tu vibrato. 100 %: clava cada nota."));
    variation.box.setTooltip (u8 ("Cada voz entra y afina un poco a su aire. A 0, todas van exactas."));
    captureButton.setTooltip (u8 ("Púlsalo y reproduce la canción: guarda la voz de esta pista hasta que pares."));
    placeButton.setTooltip (u8 ("Mueve la voz para que empiece donde está el cursor de la canción."));
    clearButton.setTooltip (u8 ("Quita la voz capturada. Mientras no cierres el proyecto, la puedes recuperar aquí mismo."));
    notesButton.setTooltip (u8 ("Abre las notas de la voz y de cada armonía, para corregirlas una a una."));
    helpButton.setTooltip (u8 ("Visita guiada y guía en PDF."));
    for (size_t v = 0; v < strips.size(); ++v)
    {
        auto& s = strips[v];
        const auto name = "H" + juce::String ((int) v + 1);
        s.mode.box.setTooltip (name + u8 (": apagada, a intervalo fijo, siguiendo la tonalidad (Diatónico) o cantando las notas que tocas (MIDI)."));
        s.degrees.box.setTooltip (name + u8 (": distancia a tu voz dentro de la escala."));
        s.semitones.box.setTooltip (name + u8 (": distancia a tu voz en semitonos, siempre la misma."));
        s.level.box.setTooltip ("Volumen de " + name + ".");
        s.mute.box.setTooltip ("Calla " + name + ".");
        s.solo.box.setTooltip (u8 ("Deja sonar solo ") + name + u8 (" y las demás que tengan la S. Tu voz no se calla: baja «Nivel lead»."));
        s.pan.box.setTooltip (name + u8 (": izquierda o derecha. A 0, en el centro."));
    }
}

juce::File VocalChiefEditor::manual()
{
    using juce::File;
    const auto here = File::getSpecialLocation (File::currentExecutableFile).getParentDirectory();
    // Dentro del VST3, junto al programa suelto y donde lo deja el instalador (el CLAP es un archivo suelto).
    for (const auto& folder : { here.getSiblingFile ("Resources"), here.getChildFile ("Manual"),
                                File::getSpecialLocation (File::globalApplicationsDirectory).getChildFile ("Blackpanda/VocalChief/Manual") })
        if (const auto f = folder.getChildFile ("VocalChief-Guia.pdf"); f.existsAsFile())
            return f;
    return {};
}

void VocalChiefEditor::helpMenu()
{
    if (guide.isRunning())
    {
        guide.stop();
        return;
    }
    juce::PopupMenu m;
    m.addItem (1, "Visita guiada");
    m.addItem (2, "Ableton Live y MASTER LINK");
    m.addItem (3, "Editor de notas", noteEditor.isVisible());
    m.addItem (6, "Acordes");
    m.addItem (7, "Alternativas A-D");
    m.addItem (8, u8 ("Carácter"));
    m.addSeparator();
    m.addItem (4, u8 ("Guía (PDF)"), manual() != juce::File());
    m.addSeparator();
    m.addItem (5, "VocalChief " + juce::String (JucePlugin_VersionString), false);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (helpButton), [w = juce::Component::SafePointer<VocalChiefEditor> (this)] (int r) {
        if (w == nullptr) return;
        if (r >= 1 && r <= 3) w->showHelp (r == 1 ? Topic::Tour : r == 2 ? Topic::Live : Topic::Notes);
        if (r == 6) w->showHelp (Topic::Chords);
        if (r == 7) w->showHelp (Topic::Options);
        if (r == 8) w->showHelp (Topic::Character);
        if (r == 4) manual().startAsProcess();
    });
}

void VocalChiefEditor::showHelp (Topic topic)
{
    if (topic != Topic::Notes && noteEditor.isVisible())
        showNotes (false);
    if (base.isVisible())
        showReference (false);
    if ((topic == Topic::Character) != character.isVisible())
        showCharacter (topic == Topic::Character);
    if ((topic == Topic::Options) != options.isVisible())
        showOptions (topic == Topic::Options);
    if ((topic == Topic::Chords) != chords.isVisible())
        showChords (topic == Topic::Chords);
    guide.start (steps (topic), topic == Topic::Tour ? "Visita" : "Ayuda", topic == Topic::Live ? Theme::good : Theme::accent);
}

std::vector<Guide::Step> VocalChiefEditor::steps (Topic topic)
{
    using R = juce::Rectangle<int>;
    const auto zone = [] (R r) { return [r] { return r; }; };
    const auto step = [] (const char* title, const char* text, std::function<R()> where, const char* action = "", const char* tip = "") {
        return Guide::Step { u8 (title), u8 (text), std::move (where), u8 (action), u8 (tip), {} };
    };
    const bool tracking = processor.trackMode();
    const auto keyStep = step ("TONALIDAD DE LIVE", "Con este botón, VocalChief sigue la tonalidad y la escala que tengas puestas en Ableton Live: no hay que repetirlas aquí.",
                               [this] { return keyFromLive.box.getBounds(); },
                               "Busca MASTER LINK en el navegador de Live, ponlo en una pista MIDI y enciende este botón.",
                               "MASTER LINK se instala con VocalChief y necesita Max for Live. La escala tiene que estar encendida en Live. Si el proyecto no está afinado a La = 440, LIVE también lo tiene en cuenta.");
    const auto chordStep = step ("ACORDES DE LIVE", "Las voces en modo Diatónico se ajustan además al acorde que suena en cada momento.",
                                 [this] { return chordsButton.getBounds(); },
                                 "Pulsa Acordes y elige De Live. En MASTER LINK, elige en ACORDES la pista MIDI que los toca; en Auto, la busca por su nombre.",
                                 "Con la canción parada, o donde no hay acorde, manda la escala.");
    if (topic == Topic::Live)
        return { keyStep, chordStep };
    if (topic == Topic::Chords)
        return {
            step ("DE DÓNDE SALEN", "Elige una fuente, o El mejor disponible: manda la primera que tenga acorde, en el orden de las filas de abajo.", [this] { return chords.sourceArea() + chords.getPosition(); }),
            step ("ESCRIBIRLOS", "Un acorde por compás, o varios entre barras. Valen Am7 y Lam7.", [this] { return chords.writeArea() + chords.getPosition(); },
                  "Escribe Am | F | C | G", "«:2» da la duración en pulsos y «%» repite. Con la canción parada, «Siguiente acorde» pasa por ellos a mano, o con un pedal."),
            step ("EN LA CANCIÓN", "Una fila por fuente y, al final, los acordes que se usan.", [this] { return chords.songArea() + chords.getPosition(); },
                  "", "En Pista, reproduce la canción una vez para que lleguen."),
            step ("CORREGIR", "Escribir lo recibido los pasa a texto para que cambies los que no estén bien.", [this] { return chords.toolsArea() + chords.getPosition(); },
                  "", "De oído se equivoca más que por MIDI: conviene revisarlo.")
        };
    if (topic == Topic::Character)
        return {
            step ("COMBINACIONES", "Cuatro puntos de partida: todas como tú, un coro, tú doblado o voces muy distintas.", [this] { return character.quickArea() + character.getPosition(); },
                  "Elige Coro y compáralo con Natural."),
            step ("VOZ A VOZ", "Timbre hace la voz más grande o más pequeña sin cambiar la nota. Vibrato propio entra en las notas largas. Consonantes y Respiraciones, cuánto se oyen en esa voz.", [this] { return character.voicesArea().withWidth (212) + character.getPosition(); },
                  "", "Con más de 2 o 3 semitonos de timbre, el cambio deja de sonar natural.")
        };
    if (topic == Topic::Options)
    {
        const auto at = [this] (R (OptionsPanel::*area)() const) { return [this, area] { return (options.*area)() + options.getPosition(); }; };
        std::vector<Guide::Step> s;
        s.push_back (step ("EL ACORDE", tracking ? "Los acordes de la voz. En azul y con su letra, los que ya has fijado." : "Los acordes de tu progresión y el que suena ahora, con la letra que tengan puesta.", at (&OptionsPanel::songArea),
                           "Pulsa uno para verlo.", "Con «Seguir la canción», enseña siempre el que suena."));
        s.push_back (step ("CUATRO SOLUCIONES", tracking ? "A, segura; B, con más color; C, abierta; D, independiente. Al pulsar una, queda fijada en ese acorde y lo demás se ajusta alrededor."
                                                         : "A, segura; B, con más color; C, abierta; D, independiente. La que pulses vale para cada vez que suene ese acorde.", at (&OptionsPanel::cardsArea),
                           tracking ? "Pulsa B mientras suena la canción: no hace falta parar." : "Pulsa B mientras cantas."));
        if (tracking)
        {
            s.push_back (step ("OTRAS, SOLTAR, REPETIR", "Busca cuatro soluciones más, devuelve el acorde al estilo o lleva tu elección a los demás acordes iguales.", at (&OptionsPanel::toolsArea),
                               "", "Nunca cambian lo que ya habías fijado en otro acorde."));
            s.push_back (step ("FAVORITAS", "Cuatro huecos para guardar el estilo y todas tus elecciones, y comparar versiones enteras.", at (&OptionsPanel::favouritesArea),
                               "", "Se guardan con el proyecto."));
        }
        return s;
    }
    if (topic == Topic::Notes)
        return {
            step ("QUÉ NOTAS VES", "Voz enseña lo que has cantado; H1 a H4, lo que canta cada armonía.", zone ({ 20, 64, 236, 26 }),
                  "", "En amarillo, las notas dudosas. Corrígelas en Voz y se corrigen todas las armonías."),
            step ("LAS NOTAS", "Arrástrala arriba o abajo para cambiar su altura, a los lados para moverla y por un extremo para alargarla. Doble clic: la parte en dos.", zone ({ 56, 100, 796, 220 }),
                  "Con una nota seleccionada, las flechas también valen: arriba y abajo, un semitono; a los lados, 10 ms."),
            step ("CORTAR, UNIR, RESTAURAR", "Parte una nota, junta las seleccionadas o les quita los retoques.", [this] { return noteEditor.toolsArea() + noteEditor.getPosition(); },
                  "", "Deshacer y Rehacer son de este editor: el Ctrl+Z de tu DAW no ve estos cambios."),
            step ("LA NOTA ELEGIDA", "Vibrato, volumen y timbre de las notas seleccionadas, o silencio si alguna sobra.", [this] { return noteEditor.inspectorArea() + noteEditor.getPosition(); },
                  "", "Los retoques se guardan con el proyecto.")
        };

    std::vector<Guide::Step> t;
    t.push_back (step ("DOS MODOS", "LIVE armoniza lo que cantas en el momento. Pista trabaja con una voz ya grabada: sin retraso y con las notas editables.",
                       [this] { return engineMode.box.getBounds(); }, "", "La visita explica el modo que tengas elegido."));
    if (tracking)
    {
        t.push_back (step ("LA VOZ", "Aquí entra la voz que se va a armonizar.", zone ({ 20, 66, 426, 140 }),
                           "Pulsa Capturar y reproduce la canción; al parar, se calculan las armonías. También puedes soltar aquí un archivo de audio.",
                           "Úsalo en un duplicado de la pista: por defecto, esta canta solo las armonías."));
        t.push_back (step ("EDITAR NOTAS", "Cuando la voz esté lista, abre sus notas y las de cada armonía para corregir las que no te gusten.",
                           [this] { return notesButton.getBounds(); }));
    }
    else
        t.push_back (step ("TU VOZ", "Lo que VocalChief está oyendo: la nota, la afinación y el nivel. En verde, la nota es segura.", zone ({ 20, 66, 426, 140 }),
                           "Canta una nota larga y mira si la reconoce.", "Funciona con una voz sola: si en la pista suena algo más, las armonías fallan."));
    t.push_back (step ("MAPA DE VOCES", "En blanco, tu voz; en su color, cada armonía. Arriba, los acordes.", zone ({ 454, 66, 426, 140 })));
    t.push_back (step ("CADA ARMONÍA", "Cuatro voces, de H1 a H4. Cada una tiene su modo, su distancia a tu voz, su volumen y su sitio en el estéreo.",
                       [this] { return stripArea (0); },
                       "Pon H1 en Diatónico y elige «3ª arriba».",
                       tracking ? "Diatónico sigue la tonalidad; Intervalo fijo sube o baja siempre lo mismo. MIDI canta la melodía de un clip."
                                : "Diatónico sigue la tonalidad; Intervalo fijo sube o baja siempre lo mismo; MIDI canta las notas que tocas."));
    t.push_back (step ("TONALIDAD", "La tonalidad de tu canción. Es lo primero que hay que poner: sin ella, las voces en Diatónico cantan notas que no son.", zone ({ 28, 438, 250, 28 })));
    t.push_back (keyStep);
    if (! tracking) t.push_back (chordStep);
    t.push_back (step ("REPARTO", "Por intervalos, cada voz en Diatónico sigue el suyo. Con un estilo, las voces se reparten el acorde como en un coro, sin chocar con la tuya.",
                       [this] { return arrange.box.getBounds().withLeft (576); },
                       "Elige Pop y compáralo con Por intervalos.", "Con acordes acierta más: sin ellos, los deduce de la tonalidad."));
    t.push_back (tracking ? step ("SALIDA", "MIX lo saca todo por esta pista. STEMS da una salida a cada armonía, para mezclarlas por separado.", [this] { return output.box.getBounds(); })
                          : step ("TESITURA, MIDI Y SALIDA", "Tesitura: la más aguda que cubra tu voz. Salida: en MIX sale todo por esta pista; en STEMS, cada armonía tiene la suya.",
                                  [this] { return reg.box.getBounds().getUnion (output.box.getBounds()); }));
    t.push_back (tracking ? step ("AFINACIÓN", "Afinación dura: a 0 conserva tu vibrato; a 100 clava las notas. Variación: cada voz entra y afina un poco a su aire.",
                                  [this] { return leadLevel.box.getBounds().getUnion (variation.box.getBounds()).withLeft (295); })
                          : step ("CÓMO SUENAN", "Puerta corta las armonías en los silencios. Consonantes y Natural las hacen más claras o más humanas. Glide las hace resbalar entre notas.",
                                  [this] { return leadLevel.box.getBounds().getUnion (natural.box.getBounds()).withLeft (295); }));
    t.push_back (step ("CONEXIONES", "Lo que llega de tu DAW y por dónde salen las voces. En amarillo, lo que necesita tu atención.", zone ({ 576, 550, 292, 34 })));
    if (processor.standalone)
        t.push_back (step ("LA BASE", "Un audio que suena mientras cantas y hace de canción: con él avanzan los acordes escritos o se reconocen de oído.",
                           [this] { return baseButton.getBounds(); }, "Elige un archivo y pon su tempo."));
    t.push_back (step ("PRESETS Y CARÁCTER", "Presets trae voces ya preparadas y guarda las tuyas. Carácter da a cada armonía su timbre, su vibrato y su aire.",
                       [this] { return presetsButton.getBounds().getUnion (characterButton.getBounds()); }));
    t.push_back (step ("AYUDA", "Aquí vuelves a abrir esta visita y la guía en PDF. Y si dejas el ratón quieto sobre un control, te dice qué hace.",
                       [this] { return helpButton.getBounds(); }));
    return t;
}
