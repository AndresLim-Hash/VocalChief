# Mercado de armonizadores vocales y generadores de armonía (posicionamiento de VocalChief)

> Notas de investigación (dic. 2026). La sesión se interrumpió por límite de uso y luego se retomó, así que la cobertura es parcial: ver "Gaps" en cada sección. Todo lo que no tiene URL está marcado como inferencia o gap.

## 1. ¿Cómo obtiene cada producto la información armónica? ¿Cuántas voces tiene y cómo las reparte?

### Takeaway
Casi todos los plugins de software sacan la armonía de tres sitios: una tonalidad/escala fija, intervalos fijos o MIDI tocado por el usuario. La detección de acordes a partir del instrumento (escuchando la guitarra o el teclado) es casi exclusiva del hardware de directo (TC-Helicon, Boss VE-500). En plugins solo la anuncia un producto pequeño de 2026 (RysUpHarmony), por sidechain. Ningún producto documentado combina MIDI + progresión + escucha automática con una jerarquía de prioridades, ni ofrece varias alternativas de voicing por acorde.

### Cited Findings

**Antares Harmony Engine / Harmony Engine Evo**
- 4 voces de armonía independientes. Cada una tiene su propio carácter vocal, vibrato y pan, y se le corrigen los formantes. Modos: intervalo fijo, intervalo de escala, grado de acorde o nombre de acorde. — [MusicRadar review](https://www.musicradar.com/reviews/tech/antares-harmony-engine-78547); [KVR noticia de lanzamiento](https://www.kvraudio.com/news/antares_audio_technologies_announces_harmony_engine_vocal_modeling_harmony_generator_7450)
- Modo MIDI Omni (las 4 voces se tocan como un sintetizador), MIDI Channel (un canal MIDI por voz) y "Chord-by-MIDI" (los acordes se definen en directo o desde una pista grabada). Si el host no enruta MIDI al plugin, las funciones MIDI no funcionan. — [Musician's Friend](https://www.musiciansfriend.com/pro-audio/antares-harmony-engine-vocal-modeling-harmony-generator); [Thomann (Evo)](https://www.thomann.de/be/antares_harmony_engine_evo.htm)
- Los acordes admiten inversiones y rangos vocales variables. Esto es un voice leading básico basado en rango, no un algoritmo de conducción de voces documentado. — [resumen de búsqueda sobre listados de tienda; ver KVR](https://www.kvraudio.com/product/harmony-engine-by-antares-audio-technologies/details)
- La versión Evo añade el motor de pitch "Evo" y CHOIR, que multiplica cada voz de armonía en 2/4/8/16 voces al unísono. — [KVR Evo](https://www.kvraudio.com/news/antares_audio_technologies_releases_harmony_engine_evo_vocal_modeling_harmony_generator_12058); [Avid Marketplace](https://www.avid.com/plugins/harmony-engine-evo)
- Fuente del fabricante de un competidor (sesgada): integración con Auto-Key 2 para detectar la tonalidad y controles Humanize. Precio de 150 $ (antes 250 $) o 17,50 $/mes. — [RysUp Audio blog](https://rysupaudio.com/blogs/news/best-vocal-harmony-plugins-2026)

**Antares Auto-Tune Pro 11 (abril 2024): "Harmony Player"**
- Superpone hasta 4 notas armonizadas como respuesta a MIDI en tiempo real. Cada parte tiene pan, nivel y formante; el bus master tiene EQ, envolvente, gate y anchura. — [MusicRadar noticia](https://musicradar.com/news/antares-auto-tune-pro-11)
- **Contradicción documentada:** Sound On Sound dice que solo responde a MIDI CC y que no se pueden disparar las armonías con notas MIDI de forma nativa (en Cubase hace falta el MIDI Input Transformer). Gearnews y Antares dicen que se dispara "vía MIDI sin latencia". — [SOS review Auto-Tune Pro 11](https://www.soundonsound.com/reviews/antares-auto-tune-pro-11); [Gearnews](https://www.gearnews.com/antares-auto-tune-pro-11); [Antares blog](https://www.antarestech.com/blog/introducing-auto-tune-pro-11)

**Waves Harmony**
- Hasta 8 voces de armonía a partir de una sola voz. — [SOS review](https://www.soundonsound.com/reviews/waves-harmony); [MusicRadar review](https://musicradar.com/reviews/waves-harmony)
- Tres formas de generar la armonía: modo automático ("Generate Notes", que sigue el pitch de la voz y se ajusta a la tonalidad, escala y tipo de acorde elegidos; el menú de acordes está agrupado por géneros, EDM incluido), entrada manual en un gráfico "radar" e intervalos por voz. También hay note map personalizado y entrada por teclado o pista MIDI, que sobrescribe la armonía automática. — [SOS](https://www.soundonsound.com/reviews/waves-harmony); [MusicRadar](https://musicradar.com/reviews/waves-harmony)
- No detecta acordes a partir de un instrumento ni por sidechain. En enero de 2025 un usuario lo pidió en el foro oficial y las respuestas solo proponen automatizar la tonalidad o cambiarla por MIDI (otro usuario recomienda el pedal TC-Helicon como alternativa). — [Waves Forum](https://forum.waves.com/t/intelligent-harmony-from-analog-instrument-input-in-real-time/10634)
- Más de 450 presets. Por voz: pitch, formante, pan, delay, filtros y modulación (según el fabricante de un competidor). — [RysUp Audio blog](https://rysupaudio.com/blogs/news/best-vocal-harmony-plugins-2026)

**iZotope Nectar 4 (módulos Voices y Backer)**
- Voices sustituye al antiguo módulo Harmony. Primero se confirma la tonalidad (manual o con el botón "Detect", que escucha y sugiere una). Luego los presets fijan los intervalos: fijos (unísono, octavas, terceras) o por "estilo" (moody, uplifting, lush). La armonía puede ir encima o debajo de la lead, se toca por MIDI con el botón MIDI, y el número de armonías y sus alturas se editan con el lápiz. — [SOS review Nectar 4 Advanced](https://soundonsound.com/reviews/izotope-nectar-4-advanced)
- iZotope dice que Voices crea capas "sin necesidad de aprender voice-leading y movimiento armónico". Hay 11 estilos de auto-armonía; las ediciones Standard/Advanced añaden "Direction & Octave Snap" y edición de estilos personalizados. — [iZotope features](https://www.izotope.com/en/products/nectar/features)
- Backer vuelve a cantar la línea de la lead con otra voz (unísono u octava), con 8 "personas" y la opción de crear personas propias analizando un audio. El revisor cree que Voices podría usar en el futuro las personas de Backer, pero hoy no lo hace. — [SOS](https://soundonsound.com/reviews/izotope-nectar-4-advanced)

**Eventide**
- Quadravox (plugin): pitch shifter diatónico de 4 voces con delay. Cada voz tiene nivel, pan, delay e intervalo, y cualquiera se puede apagar. Hay fuentes contradictorias sobre su origen (H8000FW según Eventide; Orville/Eclipse según B&H). — [Eventide Quadravox](https://www.eventideaudio.com/plug-ins/quadravox); [B&H](https://www.bhphotovideo.com/c/product/1360343-REG/eventide_1204_004_quadravox_plug_in.html/overview)
- No hay fuente que confirme que Quadravox tenga control por MIDI. Eventide presenta Octavox (8 voces diatónicas, basado en el H8000) como la evolución con control MIDI. — [B&H Octavox](https://www.bhphotovideo.com/c/product/1728466-REG/eventide_1196_000_octavox_8_voice_diatonic_pitch_shifter.html)
- H90 (hardware): VocalShiftMIDI ofrece 4 voces de armonía + la voz original. Se toca desde un teclado MIDI, con Hold/Freeze, pitch bend, velocidad, gate, vibrato, delay y formante. Quadravox+ son 4 voces con pitch y formante, ritmos "ABCD" y glide. — [Eventide blog H90](https://www.eventideaudio.com/?p=191004)
- El modelo de Eventide es diatónico por intervalo, y el propio soporte reconoce que las notas "incorrectas" suelen ser correctas según el modo diatónico elegido; recomienda cambiar el intervalo con un pedal de expresión. — [Eventide forum/soporte](https://eventideaudio.com/?p=124722)
- MicroPitch: es un detune/pitch sutil, no un armonizador inteligente. Su control MIDI se limita a que el ribbon responde a la rueda de modulación. — [Gearnews](https://www.gearnews.com/eventide-releases-new-micropitch-plug-in-for-its-h9-series)

**TC-Helicon (VoiceLive Play / Play GTX / Play Acoustic), la referencia en directo**
- NaturalPlay busca la tonalidad/escala en este orden de prioridad: 1) entrada INST (guitarra o teclado), 2) entrada MIDI, 3) entrada Aux y micrófonos RoomSense. También se puede fijar la tonalidad a mano. — [Manual VoiceLive Play GTX (Adorama PDF)](https://www.adorama.com/col/productManuals/TCE996356005.pdf)
- Las tiendas describen "auto chord detection" a partir de la guitarra y una detección de pitch que analiza "cada nota y acorde". — [zZounds Play Acoustic](https://zzounds.com/item--TCEVLPLAYAC); [Guitar Center VoiceLive Play](https://guitarcenter.com/TC-Helicon/VoiceLive-Play.gc)
- Consejo del manual cuando no se conoce la tonalidad: usar el último acorde de la canción como KEY y "Major 2" como SCALE. Esto deja ver que el modo por escala es frágil. — [Manual (Adorama PDF)](https://www.adorama.com/col/productManuals/TCE996356005.pdf)

**Boss VE-500 (y VE-2)**
- Detecta los acordes y la tonalidad que se tocan en la guitarra y genera armonías de 2 y 3 voces en tiempo real. Tiene modos de armonía para canciones con estructuras de tonalidad complejas. Precio: 499 $ / 349 £ / 419 €. — [Boss press release](https://www.roland.com/us/company/press_releases/2018/BOSS-ANNOUNCES-VE-500-VOCAL-PERFORMER-PEDAL/?lang=en-US); [MusicRadar](https://musicradar.com/news/boss-unveils-ve-500-vocal-performer-pedal)
- SOS confirma que hay un "chord detector" en la entrada de instrumento que alimenta el modo Auto. — [SOS VE-500](https://www.soundonsound.com/node/4919291)
- Las opiniones de usuarios son mixtas: unos dicen que no sigue bien la armonía inteligente y otros que funciona bien en canciones sencillas. — [Guitar Center VE-500](https://www.guitarcenter.com/Boss/VE-500-Vocal-Performer-Effects-Stompbox.gc)

**RysUpHarmony (plugin, 2026, información del propio fabricante)**
- 8 voces. Cada voz toma un "rol" dentro del acorde que oye, y el acorde puede venir del sidechain, de MIDI o de un "song map" propio. Rejilla de intervalos por voz. Por voz: nivel, pan, formante, tono, deriva de timing y de pitch. 125 stacks de fábrica. AU/VST3/AAX, pago único de 29,99 $, sin iLok. — [RysUp Audio blog](https://rysupaudio.com/blogs/news/best-vocal-harmony-plugins-2026)

**DAWs**
- Ableton Live 12.1 incorpora Auto Shift (corrección de pitch en tiempo real y armonía). El tutorial oficial construye las armonías con racks paralelos y formante/desafinación por capa, no con un motor de armonía dedicado. — [Ableton blog Auto Shift](https://www.ableton.com/en/blog/side-brain-auto-shift/)
- Logic Pro 11 añadió Session Players y Chord Track. No se encontró ningún armonizador vocal nativo; los usuarios recurren a plugins de terceros. — [CDM Logic Pro 12](https://cdm.link/logic-pro-12-hands-on/); [Apple Community](https://discussions.apple.com/thread/251642281)
- Cubase: un usuario se queja de que la función de crear armonías desde audio suena "robótica" (ver sección 3). — [Steinberg forum](https://forums.steinberg.net/t/cubases-feature-of-making-harmonies-doesnt-sound-good/742216)

**Synchro Arts Revoice Pro 5**
- No escribe armonías nuevas: hace SmartPitch (ajusta el pitch de dobles y armonías a una guía y sabe cuándo no hacerlo), doubler, SmartAlign y Shaper (heredado de RePitch). Es standalone y se integra con ARA o Revoice Link. — [SOS news Revoice Pro 5](https://www.soundonsound.com/news/synchro-arts-unveil-revoice-pro-5); [KVR](https://www.kvraudio.com/news/synchro-arts-releases-revoice-pro-5-59574)

**Kits.ai Harmony Generator (IA, en el navegador)**
- Armonías de hasta 4 partes, o dobles, a partir de cualquier audio. Las voces salen de una biblioteca de más de 150 (o más de 200, según la página) voces "royalty-free". El usuario fija la tonalidad y recibe la mezcla master + los stems individuales. Pide voz seca y limpia. — [Kits.ai tool](https://kits.ai/tools/harmony-generator); [Kits help](https://help.kits.ai/hc/en-us/articles/33741478546195-How-do-I-use-the-Harmony-Generator); [Kits blog](https://www.kits.ai/blog/kits-ai-harmony-generator)

**Investigación académica**
- NIME 2025, "AI Harmonizer": genera armonías a 4 voces a partir de una melodía vocal sin que el usuario dé información armónica. — [NIME 2025 PDF](https://nime.org/proceedings/2025/nime2025_84.pdf)

### Inferences
- El mercado de plugins está partido en dos. Por un lado, los armonizadores en tiempo real (Waves, Antares, Eventide, Nectar), que usan tonalidad, intervalo o MIDI. Por otro, los generadores offline con IA (Kits), que sí entregan stems pero no funcionan en tiempo real ni dentro del DAW. La "escucha" de acordes del acompañamiento solo está madura en el hardware de directo (TC-Helicon, Boss), y ahí está limitada a 2-3 voces o a la entrada de guitarra.
- Ningún producto documentado ofrece **varias alternativas de arreglo/voicing por acorde** para elegir. Lo más cercano son los "estilos" de Nectar Voices y los menús de acordes por género de Waves, que son presets globales y no alternativas por acorde.
- Ningún producto documenta un **voice leading** explícito (minimizar el movimiento entre acordes, evitar quintas paralelas, etc.). Antares habla de inversiones y rangos; iZotope vende "no necesitas saber voice-leading", sin explicar el algoritmo.
- La jerarquía de NaturalPlay (INST > MIDI > Aux/mics) es el único precedente documentado de una prioridad entre fuentes armónicas. Es parecida a la que pide VocalChief (Manual > MIDI > Progresión > Auto).

### Gaps
- No se pudo verificar en manuales primarios: los detalles de voice leading de Harmony Engine (no se pudo cargar la página de Avid, HTTP 403), si Quadravox tiene MIDI, y la tecnología del Harmony Player de Auto-Tune Pro 11.
- No se investigaron por límite de tiempo: Roland VT-4 (no salieron resultados sobre su armonía), TC-Helicon Harmony Singer 2 / Harmony-M / VoiceTone (solo menciones de pasada), Celemony Melodyne (flujo manual; un snippet menciona "chord track recognition" en Melodyne 5 sin fuente primaria verificada), Soundtoys Little AlterBoy, Polyverse Manipulator, Mixed In Key Captain, BandLab/Soundtrap, zplane Vielklang, Bleass Voices y Logic Pro 12.
- No hay confirmación independiente de las afirmaciones de RysUpHarmony: la única fuente es su propio blog.

## 2. Latencia, reputación de calidad y CPU

### Takeaway
Casi nadie publica cifras de latencia. Las reseñas hablan de "sin retardo perceptible" (Waves) o "sin latencia" (marketing de Antares). La CPU es la queja recurrente en Waves Harmony. La calidad se considera "convincente a nivel de mezcla" cuando hay corrección de formantes, y se degrada con saltos grandes de pitch y con voces con mucho ruido no tonal.

### Cited Findings
- Waves Harmony: SOS no notó retardo perceptible en ningún modo y lo considera apto para directo. En su lista de contras pone "ninguno", pero avisa de que un formant shift fuerte suena procesado y de que las voces con mucho ruido de garganta no tonal suenan más artificiales. Precio: 149 $ (39,99 $ en oferta). — [SOS](https://www.soundonsound.com/reviews/waves-harmony)
- Waves Harmony: MusicRadar señala como contra "takes a toll on the CPU" (128 £). Requiere AVX en Windows y entre 8 y 16 GB de RAM. — [MusicRadar](https://musicradar.com/reviews/waves-harmony)
- Production Expert dice que Waves mejoró el sonido, la interfaz y la carga de CPU antes del lanzamiento. — [Production Expert](https://www.pro-tools-expert.com/production-expert-1/waves-harmony-first-look-review)
- Auto-Tune Pro 11: SOS considera que la calidad de las voces es buena "dado que se generan en tiempo real". Gearnews afirma que el disparo por MIDI no tiene latencia (sin medición). — [SOS](https://www.soundonsound.com/reviews/antares-auto-tune-pro-11); [Gearnews](https://www.gearnews.com/antares-auto-tune-pro-11)
- Precio de Auto-Tune Pro 11: perpetuo 459 $, o Unlimited a 24,99 $/mes o 174,99 $/año. — [MusicRadar](https://musicradar.com/news/antares-auto-tune-pro-11)
- Nectar 4 Voices: las armonías son "genuinely convincing" a un nivel de mezcla adecuado. Backer "funciona notablemente bien", aunque no imita a cantantes concretos. Advanced cuesta 299 $; también está dentro de NI Music Production Suite 6 (599 $). — [SOS](https://soundonsound.com/reviews/izotope-nectar-4-advanced)
- Waves explica que el pitch shifting cambia el timbre por los formantes (efecto "ardilla" o voz apagada). — [Waves artículo](https://www.waves.com/how-to-correct-vocal-pitch-more-naturally)

### Inferences
- La ausencia general de cifras de latencia publicadas es una oportunidad: un objetivo documentado y medible (≤ 10 ms en modo LIVE) sería un argumento diferenciador y verificable.
- Por lo que se ve en el mercado, la corrección de formantes y la humanización por voz (deriva de timing y de pitch: Antares Humanize, RysUp drift, Nectar pitch/timing variation) son ya funciones básicas. No diferencian.

### Gaps
- No se encontraron mediciones independientes de latencia (ms) ni de CPU (%) para ningún plugin. Habría que medirlas en un banco de pruebas propio.

## 3. Salidas (¿estéreo o stems multi-salida?) y quejas comunes de usuarios

### Takeaway
Ningún plugin de tiempo real revisado documenta salidas multi-out por voz: todos entregan una mezcla estéreo con pan y nivel por voz. Solo la herramienta offline de Kits.ai entrega stems individuales. Las quejas típicas son el sonido robótico en saltos grandes, las notas "incorrectas" por el modelo diatónico o de escala cuando cambia el acorde, la carga de CPU y la configuración del enrutado MIDI.

### Cited Findings
- Waves Harmony coloca las voces en el campo estéreo con un gráfico radar y un control Spreader, con niveles separados para la señal original y las armonías. No se menciona multi-out. — [SOS](https://www.soundonsound.com/reviews/waves-harmony); [MusicRadar](https://musicradar.com/reviews/waves-harmony)
- Nectar Voices tiene un "Mixer" visual de posición estéreo y nivel. No se menciona multi-out. — [SOS](https://soundonsound.com/reviews/izotope-nectar-4-advanced)
- Kits.ai entrega la mezcla master + stems individuales de cada voz (offline, en el navegador). — [Kits.ai](https://kits.ai/tools/harmony-generator)
- Queja: un usuario de Waves Harmony dice que una quinta superior sobre una voz afinada sale desafinada y robótica, y que tocar los ajustes no la arregla. — [Apple Discussions](https://discussions.apple.com/thread/255897655)
- Queja: las armonías de Cubase suenan "robóticas y sintéticas", y se atribuye a los cambios grandes de pitch. — [Steinberg forum](https://forums.steinberg.net/t/cubases-feature-of-making-harmonies-doesnt-sound-good/742216)
- Queja: las armonías de Vielklang suenan robóticas por cuantizar las voces extra. — [Bedroom Producers Blog](https://bedroomproducersblog.com/2015/11/24/zplane-vielklang-instant-harmony-2-review/)
- Queja: notas "incorrectas" cuando cambia el acorde en armonizadores diatónicos. El soporte de Eventide responde que suelen ser correctas para el modo y propone cambiar el intervalo a mano con un pedal. — [Eventide](https://eventideaudio.com/?p=124722)
- Queja: Boss VE-500 "no es genial" siguiendo la armonía inteligente, aunque va bien en canciones simples. — [Guitar Center](https://www.guitarcenter.com/Boss/VE-500-Vocal-Performer-Effects-Stompbox.gc)
- Complejidad de configuración: las funciones MIDI de Harmony Engine no funcionan si el host no enruta MIDI al plugin. En Auto-Tune Pro 11 hace falta un MIDI transformer en Cubase según SOS. — [Musician's Friend](https://www.musiciansfriend.com/pro-audio/antares-harmony-engine-vocal-modeling-harmony-generator); [SOS](https://www.soundonsound.com/reviews/antares-auto-tune-pro-11)
- Demanda no cubierta: en enero de 2025 un usuario pide en el foro de Waves armonía guiada por guitarra en tiempo real, un modo dual (tonalidad + audio), tolerancia al vibrato y control manos libres. — [Waves Forum](https://forum.waves.com/t/intelligent-harmony-from-analog-instrument-input-in-real-time/10634)

### Inferences
- Unas 5 salidas separadas (lead + 4 voces) + la mezcla estéreo parecen no estar cubiertas en los plugins de tiempo real revisados. Sería un diferenciador claro para mezcla en estudio. Requiere confirmar en manuales que Harmony Engine Evo y Waves Harmony no tienen multi-out.
- Las quejas por "wrong notes on chord changes" vienen del modelo por escala o diatónico. Una fuente armónica explícita por acorde (MIDI, progresión o escucha del acompañamiento) ataca directamente ese problema.

### Gaps
- No se verificó en manuales PDF si Harmony Engine Evo, Waves Harmony o Auto-Tune Pro 11 ofrecen salidas multicanal.
- No se recogieron hilos de Reddit ni Gearspace: la búsqueda no los devolvió.

## 4. ¿Qué se sabe públicamente (frente a lo que se infiere) sobre la tecnología interna?

### Takeaway
La tecnología interna casi nunca está documentada. Lo público son patentes antiguas (IVL, Sing Trix/Freemode) y frases de marketing ("vocal modeling", "Evo engine", "AI-powered").

### Cited Findings
- IVL Technologies (origen de TC-Helicon): patente US 5301259, que analiza la voz de entrada para producir señales de armonía que se combinan con ella. Solicitud europea EP0648365, "Method and apparatus for generating vocal harmonies". — [Justia IVL](https://patents.justia.com/assignee/ivl-technologies-ltd); [EPO](https://data.epo.org/publication-server/rest/v1.2/patents/EP0648365NWA1/document.html)
- Familia Sing Trix / Freemode ("Vocal processing with accompaniment music input", de US8847056B2 a US10283099B2): reivindica un circuito de detección de acordes sobre la señal de acompañamiento y un retardo que mantiene el acompañamiento sincronizado con la armonía. Los inventores Hilderman aparecen vinculados a TC-Helicon en los documentos citados. — [US8847056](https://patents.google.com/patent/US8847056); [US10283099](https://patents.google.com/patent/US10283099)
- Otras patentes: Microsoft US7985917B2 (acompañamiento automático para melodías vocales) y US8618402 (generación de armonía a partir de audio polifónico). — [US7985917](https://patents.google.com/patent/US7985917); [US8618402](https://patents.google.com/patent/US8618402)
- Antares describe Harmony Engine como "vocal modeling" con corrección de formantes, y Evo como su motor de pitch. No detalla el algoritmo. — [KVR](https://www.kvraudio.com/news/antares_audio_technologies_releases_harmony_engine_evo_vocal_modeling_harmony_generator_12058)
- iZotope habla de "AI" en Nectar 4 sin describir los métodos. — [SOS](https://soundonsound.com/reviews/izotope-nectar-4-advanced)

### Inferences
- Lo más probable es que los armonizadores en tiempo real usen pitch shifting en el dominio del tiempo con preservación de formantes (tipo PSOLA o variantes). Es una inferencia, no un hecho documentado.
- Las patentes de detección de acordes en el acompañamiento (Sing Trix/Freemode, hasta 2019 y con posibles continuaciones) son un riesgo de propiedad intelectual a revisar si VocalChief se comercializa. Al ser de uso interno y cerrado el riesgo es menor, pero conviene anotarlo.

### Gaps
- No se revisaron patentes de Antares sobre armonía ni el estado legal o caducidad de las patentes Sing Trix/Freemode.

## 5. Huecos y oportunidades: ¿qué diferenciaría claramente a VocalChief?

### Takeaway
VocalChief puede diferenciarse en cuatro frentes: (1) combinar fuentes armónicas con jerarquía (Manual > MIDI > Progresión > Auto), (2) ofrecer varias alternativas de voicing por acorde con voice leading explícito, (3) stems separados de las 4 voces en tiempo real y (4) latencia LIVE documentada (≤ 10 ms). Ninguno de los productos revisados cubre estos cuatro puntos a la vez.

### Cited Findings (base de cada oportunidad)
- Escucha de acordes desde el instrumento: madura en hardware (TC-Helicon, Boss VE-500) y ausente en Waves Harmony, como muestra la petición del foro. — [Manual TC-Helicon](https://www.adorama.com/col/productManuals/TCE996356005.pdf); [Boss](https://www.roland.com/us/company/press_releases/2018/BOSS-ANNOUNCES-VE-500-VOCAL-PERFORMER-PEDAL/?lang=en-US); [Waves Forum](https://forum.waves.com/t/intelligent-harmony-from-analog-instrument-input-in-real-time/10634)
- Un único plugin anuncia sidechain + MIDI + song map (RysUpHarmony, información del propio fabricante). Es el competidor conceptual más cercano, a 29,99 $. — [RysUp Audio](https://rysupaudio.com/blogs/news/best-vocal-harmony-plugins-2026)
- Los stems por voz solo existen offline (Kits.ai). — [Kits.ai](https://kits.ai/tools/harmony-generator)
- Las notas erróneas en los cambios de acorde se deben al modelo diatónico. — [Eventide](https://eventideaudio.com/?p=124722)

### Inferences
- **Diferenciador 1, fusión de fuentes armónicas con prioridad configurable.** Hoy cada producto usa una sola fuente a la vez (Waves: auto o MIDI que sobrescribe; TC-Helicon: prioridad fija por entradas).
- **Diferenciador 2, 4 alternativas de arreglo por acorde** (close/open/drop-2, por encima o por debajo, etc.) que se pueden elegir y editar, con voice leading que minimice el salto entre acordes. No hay precedente documentado.
- **Diferenciador 3, salida multicanal** (stereo mix + 5 stems: lead + 4 voces) en VST3/AU/CLAP. No está documentado en los plugins de tiempo real revisados. Además, CLAP no aparece en ningún competidor revisado (inferencia: no se verificó formato a formato).
- **Diferenciador 4, modo LIVE de baja latencia (cifra publicada) + modo STUDIO de alta calidad** (offline o look-ahead) en el mismo producto. Los competidores son o bien tiempo real (Waves, Antares) o bien offline (Kits, Revoice).
- **Diferenciador 5, "lead intacta"** (solo armonías). Simplifica el uso frente a suites como Auto-Tune o Nectar, que mezclan corrección y armonía.
- **Paridad mínima obligatoria:** corrección de formantes, humanización por voz (timing y pitch), pan/nivel por voz, detección de tonalidad y modo MIDI por canal (como Harmony Engine).
- **Riesgos:** reputación de sonido "robótico" en saltos grandes, CPU (la queja de Waves) y complejidad del enrutado MIDI y sidechain en DAWs (Harmony Engine, Auto-Tune en Cubase). La UX de enrutado debería ser una prioridad.

### Gaps
- Faltan precios y formatos verificados (CLAP, standalone) de cada competidor, y una tabla comparativa completa.
- Faltan datos de los productos no investigados de 2024–2026 (Roland VT-4, Melodyne, Little AlterBoy, Manipulator, BandLab/Soundtrap, otros plugins de IA).
