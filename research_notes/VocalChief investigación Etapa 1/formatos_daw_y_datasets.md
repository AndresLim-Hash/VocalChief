# Formatos de plugin, capacidades de DAW y datasets abiertos de voz cantada (VocalChief, Etapa 1)

> Notas de investigación, diciembre de 2026. La sesión se cortó por un límite de uso y solo se pudieron hacer unas 15 búsquedas web. Por eso muchas afirmaciones vienen de **foros** o de **fuentes secundarias**, y así se marcan:
> - **[FORO]**: afirmación de un foro o lista de correo, sin confirmación oficial.
> - **[SECUNDARIA]**: viene de una tabla o artículo de terceros, no de la página oficial del dataset.
> - **[NO VERIFICADO]**: conocimiento previo del investigador que no se confirmó con una búsqueda en esta sesión. La URL es la página canónica donde comprobarlo. Hay que validarlo antes de tomar decisiones.

## A1. Multi-salida, sidechain y entrada MIDI en un efecto: soporte por formato (VST3 / AU / CLAP)

### Takeaway
Los tres formatos permiten, sobre el papel, un efecto con varios buses de audio de entrada y salida y con entrada de eventos o notas. El límite real está en el host: muchos DAW no enrutan las salidas auxiliares de un *efecto*, y algunos no le pasan MIDI. En AU hay que publicar el plugin como `aumf` (efecto controlado por MIDI) para recibir MIDI en Logic.

### Cited Findings
- VST3 no tiene un tipo propio de "MIDI effect". Algunos desarrolladores JUCE lo resuelven publicando un sintetizador con salida MIDI **[FORO]**. — [JUCE forum: MIDI generator plugin VST3 MIDI effect](https://forum.juce.com/t/midi-generator-plugin-im-distributing-a-vst3i-could-i-distribute-a-vst3-midi-effect-too-for-ableton-cubase-fl-studio/65814); [JUCE forum: SOLVED VST MIDI Effect Plugin](https://forum.juce.com/t/solved-vst-midi-effect-plugin/51475)
- En VST3 el host convierte el MIDI en eventos VST3. El plugin solo recibe eventos si declara un *event input bus* **[FORO]**. — [Steinberg forum: how to use MIDI input in effect plugins](https://forums.steinberg.net/t/how-to-use-midi-input-in-effect-plugins/597858)
- VST3 define buses de audio de tipo `kMain` y `kAux`. El sidechain se declara como bus de entrada `kAux`, y las salidas auxiliares como buses de salida `kAux` adicionales. El host decide si los activa (`activateBus`) **[NO VERIFICADO]**. — [VST3 Developer Portal: Bus arrangement / Complex plug-in structures](https://steinbergmedia.github.io/vst3_dev_portal/pages/Technical+Documentation/Complex+Structures/Index.html)
- El SDK de VST 3.8 pasó a licencia MIT, en lugar de la antigua licencia dual GPLv3/propietaria (comunicado del 29-10-2025). — [Steinberg press release VST 3.8 (PDF)](https://ocl-steinberg-live.steinberg.net/_storage/asset/819253/storage/master/Press%20Release%20-%202025-10-29%20-%20VST%203.8%20-%20EN.pdf); [Libre Arts](https://librearts.org/2025/11/steinberg-relicenses-vst3-and-asio/)
- AU: según una respuesta de 2007 en coreaudio-api, Logic no soporta salidas múltiples en ranuras de *insert* de efecto. Un efecto con MIDI (`aumf`) sí puede cargarse en la ranura de instrumento, y desde ahí sí ofrece salidas múltiples **[FORO, antiguo]**. — [coreaudio-api 2007: NxM-Effects in Logic](https://lists.apple.com/archives/coreaudio-api/2007/Apr/msg00021.html)
- AU `aumf`: en 2019 se informó de un problema de visibilidad. El plugin se cargaba como efecto pero no aparecía en la ranura de instrumento como "MIDI-controlled". El hilo cita un aviso de `auval` relacionado con `@executable_path` **[FORO]**. — [coreaudio-api 2019](https://lists.apple.com/archives/coreaudio-api/2019/Nov/msg00004.html)
- CLAP: el puerto de audio se describe en la extensión `audio-ports` y las notas en `note-ports` (`clap.note-ports`). Hay extensiones aparte para configurar y activar puertos (`audio-ports-config`, `audio-ports-activation`, `configurable-audio-ports`) y una extensión en borrador (`extensible-audio-ports`) para que el host añada puertos. — [clap-wrapper README (copia del README de CLAP)](https://docs.rs/crate/clap-wrapper/0.1.0/source/external/clap/README.md); [clap-sys note_ports](https://docs.rs/crate/clap-sys/0.5.0/source/src/ext/note_ports.rs)
- Problema conocido en CLAP: si la entrada principal es mono y la salida estéreo, emparejarlas como par *in-place* hace fallar `clap-validator`. Es justo el caso de VocalChief (lead mono, mezcla estéreo). — [nice-plug issue #84](https://codeberg.org/RustAudio/nice-plug/issues/84)
- CLAP admite eventos MIDI en varios puertos. — [u-he: CLAP](https://u-he.com/fwd/clap/)

### Inferences
- Para VocalChief conviene declarar en todos los formatos: bus principal de entrada (mono o estéreo), bus auxiliar de sidechain estéreo, bus principal de salida estéreo (MIX) y 4 buses auxiliares de salida (armonías), además de la entrada de eventos o notas. Las salidas auxiliares deben ser **opcionales**: si el host no las activa, el plugin sigue funcionando con la salida MIX.
- En AU habría que plantearse publicar **dos componentes**: un `aufx`, para hosts sin `aumf` y sin MIDI, y un `aumf`, para tener MIDI y multi-salida en Logic. Esta inferencia sale de foros antiguos y hay que comprobarla en Logic 11.x.
- En CLAP, no marcar como *in-place* el par entrada mono / salida estéreo.

### Gaps
- No se leyó directamente la cabecera oficial de `audio-ports.h` ni la documentación de buses de VST3 (lo cual habría confirmado `kAux` y `activateBus`).
- No se confirmó cómo trata Logic Pro 11 (2024–2026) un `aumf` con varias salidas.

## A2. Comportamiento en los DAW principales (multi-out desde un efecto, sidechain, MIDI a un efecto)

### Takeaway
La entrada MIDI a un efecto de audio es el punto más frágil. Funciona de forma nativa en Reaper, Bitwig y Logic (`aumf`). En Cubase, Ableton y FL Studio hay que recurrir a workarounds. La multi-salida desde un efecto está aún menos soportada que desde un instrumento.

### Matriz de compatibilidad (provisional)

| DAW | Sidechain a efecto | MIDI a efecto de audio | Multi-out desde efecto | Fiabilidad de la fuente |
|---|---|---|---|---|
| Ableton Live 12 | Sí ("Audio From", Compressor/Gate) | Workaround: un track MIDI con "MIDI To" hacia el track del efecto, o un puerto virtual (loopMIDI) | No hay pruebas de que se enruten salidas aux de efectos | Manual + [FORO] |
| FL Studio 2024/2025 | Sí (sidechain en mezclador) | Mediante "MIDI input port" del wrapper / Patcher | "Auto map outputs" en efectos manda a pistas *send*, no a las siguientes [FORO] | Manual + [FORO] |
| Logic Pro | Sí (menú sidechain) | Sí con `aumf` en la ranura de instrumento | Solo como `aumf` en la ranura de instrumento + auxiliares [FORO 2007] | [FORO] |
| Cubase/Nuendo | Sí (VST3 sidechain) | Un VST3 en insert de audio no recibió MIDI y el mismo plugin en VST2 sí [FORO]; workaround con un track MIDI que envía al insert | Sin datos | [FORO] |
| Studio One | [NO VERIFICADO] sí | [NO VERIFICADO] | [NO VERIFICADO] | — |
| Reaper | [NO VERIFICADO] sí, multicanal libre por *pin connector* | [NO VERIFICADO] sí, el MIDI del ítem/envío llega a cualquier FX | [NO VERIFICADO] sí, vía *pin connector* y canales del track | — |
| Bitwig | [NO VERIFICADO] sí | [NO VERIFICADO] sí, con "Note FX"/"Note Receiver" | [NO VERIFICADO] sí, cadenas por salida | — |
| Pro Tools | AAX no es objetivo; no aplica | — | — | — |

### Cited Findings
- Ableton Live 12: el sidechain de Compressor/Gate usa el desplegable "Audio From". — [Ableton Live 12 Manual: Routing and I/O](https://www.ableton.com/en/live-manual/12/routing-and-i-o); [Magnetic Mag: sidechaining in Ableton 12](https://magneticmag.com/2025/12/sidechaining-in-ableton-12/)
- Ableton: según un hilo de Live 11, solo se puede enrutar un track MIDI a un track de audio concreto. El workaround propuesto usa un puerto virtual loopMIDI que el plugin escucha **[FORO, Live 11]**. — [Ableton forum](https://forum.ableton.com/viewtopic.php?p=1772160)
- FL Studio: un desarrollador que probaba un efecto multi-salida vio que "Auto Map Outputs" mandaba las salidas a pistas *send* en lugar de a los buses siguientes, como sí pasa con los generadores. La respuesta del hilo sugiere usar el sidechain **[FORO]**. — [Image-Line forum p=2058263](https://forum.image-line.com/viewtopic.php?p=2058263); [p=2058299](https://forum.image-line.com/viewtopic.php?p=2058299)
- FL Studio, método oficial para plugins multi-salida: en el wrapper, pestaña Processing, activar "Auto map outputs". Patcher permite activar nodos de entrada/salida y MIDI. — [Image-Line: Multi Input/Output Plugins](https://www.image-line.com/fl-studio-news/multi-input-output-plugins); [FL Manual: Patcher](https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/plugins/Patcher.htm); [FL Manual: Mixer](https://www.image-line.com/support/FLHelp/html/mixer.htm)
- Cubase: un VST3 en insert de pista de audio no recibía MIDI y la versión VST2 sí. Otro usuario de VST Live perdió el selector de entrada MIDI en un plugin de armonizador **[FORO]**. — [Steinberg forum: No more MIDI input on VST plugins?](https://forums.steinberg.net/t/no-more-midi-input-on-vst-plugins/856977.md); [How to get realtime MIDI to a VST effect](https://forums.steinberg.net/t/how-to-get-realtime-midi-to-a-vst-effect/677153); [Cubase 15 MIDI PC to plugin on audio track](https://forums.steinberg.net/t/how-to-set-cubase-15-to-pass-midi-pc-messages-to-a-plugin-on-an-audio-track/1035922)
- Logic: las 2 primeras salidas de un instrumento multi-salida van a su canal; las siguientes (3-4, 5-6…) se reciben en canales aux. Logic soporta multi-salida en AU Extensions (guía de iPad). — [Logic Pro for iPad User Guide](https://support.apple.com/guide/logicpro-ipad/lpipd169b435/ipados); [Logic Pro Mac: multichannel effects overview](https://support.apple.com/guide/logicpro/multichannel-effects-overview-lgcp31f8676a/mac)

### Inferences
- En Cubase, Live y FL el modo "MIDI directo" debe tener una **alternativa sin MIDI**: el timeline de progresiones interno y la detección automática. La jerarquía Manual > MIDI > Progresión > Auto ya lo contempla.
- Para el modo MULTI-OUT, documentar como ruta principal **Reaper, Bitwig y Logic (`aumf`)**. En Ableton y FL, recomendar una instancia por voz con selector "solo voz N" (fallback de salida única) o la mezcla estéreo.
- Un armonizador conocido como referencia (por ejemplo, la forma en que otros armonizadores comerciales guían al usuario por DAW) serviría para la guía de usuario. No se investigó en esta sesión.

### Gaps
- No hubo búsquedas para Studio One, Reaper ni Bitwig. Las filas marcadas [NO VERIFICADO] hay que confirmarlas probando en cada DAW o en sus manuales.
- No se confirmó si FL Studio 2025 o Ableton Live 12.x cambiaron el soporte de salidas aux de efectos.

## A3. Latencia (PDC), cambios dinámicos de latencia y detección de render offline

### Takeaway
Cambiar la latencia en caliente (LIVE ↔ STUDIO) es frágil. Según los foros, muchos hosts solo aplican el nuevo valor tras parar el transporte o reiniciar el motor, y algunos han fallado (cuelgue, silencio, automatización desactivada). Lo más seguro es tratar el cambio de modo como un cambio "con el transporte parado" y reportar la latencia en `prepareToPlay`.

### Cited Findings
- JUCE (foros, versiones 4/5): durante la reproducción, el host suele aplicar la nueva latencia solo tras un cambio de sample rate o buffer, o tras reiniciar el motor **[FORO, antiguo]**. — [JUCE: Reporting a changed latency](https://forum.juce.com/t/reporting-a-changed-latency/5084); [JUCE: Reporting a changed latency in VST plug-ins](https://forum.juce.com/t/reporting-a-changed-latency-in-vst-plug-ins/9315)
- Ableton Live 10 + VST3 (JUCE 5.4.7): `setLatencySamples` provocaba un cuelgue al restaurar la sesión; se corrigió después **[FORO]**. — [JUCE: setLatencySamples crashes Ableton Live 10 (VST3) [FIXED]](https://forum.juce.com/t/bug-setlatencysamples-crashes-ableton-live-10-vst3-fixed/40216)
- Ableton: llamar a `setLatencySamples` desactivaba la automatización (VST y AU) **[FORO]**. — [JUCE forum](https://forum.juce.com/t/audioprocessor-setlatencysamples-disables-automation-in-ableton-vst-au/24057)
- Cubase: un VST2 se quedaba en silencio tras `ioChanged()`, y hubo cuelgues al llamar a `ioChanged` en `prepareToPlay` **[FORO, VST2]**. — [Muted VST2 outputs in Cubase](https://forum.juce.com/t/muted-vst2-outputs-in-cubase-after-iochanged-call/17228); [Cubase hangs on ioChanged](https://forum.juce.com/t/cubase-hangs-on-call-to-audioeffectx-iochanged/12478)
- Studio One: falló el reporte de latencia VST3 **[FORO]**. — [JUCE: VST3 latency reporting in Studio One fails](https://forum.juce.com/t/vst3-latency-reporting-in-presonus-studio-one-fails/28249)
- Reaper: cambiar la latencia en caliente produce clics. Se recomienda alternar solo entre 0 y la latencia máxima **[FORO]**. — [JUCE: Prevent click when changing latency](https://forum.juce.com/t/prevent-click-when-changing-latency-with-setlatencysamples/29846)
- Llamar a `setLatencySamples` en `prepareToPlay` es el patrón habitual. — [JUCE: Calling setLatencySamples in prepareToPlay](https://forum.juce.com/t/calling-setlatencysamples-in-preparetoplay/48131)
- Detección de render offline: en VST3 llega como `ProcessSetup::processMode == kOffline`; en CLAP, con la extensión `render` (`clap_plugin_render`, modo `CLAP_RENDER_OFFLINE`); en AU, con `kAudioUnitProperty_OfflineRender`. JUCE lo expone como `AudioProcessor::isNonRealtime()` **[NO VERIFICADO]**. — [JUCE AudioProcessor docs](https://docs.juce.com/master/classAudioProcessor.html); [VST3 ProcessSetup](https://steinbergmedia.github.io/vst3_doc/vstinterfaces/structSteinberg_1_1Vst_1_1ProcessSetup.html); [CLAP render.h](https://github.com/free-audio/clap/blob/main/include/clap/ext/render.h)

### Inferences
- Diseño recomendado: **LIVE con latencia fija baja** (≤10 ms) y **STUDIO con latencia fija mayor**. El cambio de modo se aplica solo con el transporte parado y se reporta con `setLatencySamples()` seguido de la notificación del wrapper. Opción alternativa: reportar siempre la latencia máxima y añadir retardo interno en LIVE, aunque eso anula el objetivo de baja latencia en directo.
- El modo STUDIO "offline" no debe depender solo de `isNonRealtime()`: varios hosts renderizan en tiempo real o no avisan de forma fiable. Hace falta un selector manual "calidad de render".

### Gaps
- No hay datos actuales (2025–2026) por DAW sobre cambios dinámicos de latencia. Toda la evidencia es de foros antiguos (JUCE 4/5). Hay que probarlo con JUCE 8 en cada host.
- No se verificó la fiabilidad de `isNonRealtime()` en cada DAW.

## A4. Información de transporte, tempo y compás

### Takeaway
Los tres formatos exponen tempo, posición PPQ, compás, inicio de compás y loop. JUCE lo unifica en `AudioPlayHead::PositionInfo` con campos `Optional`. No todos los hosts rellenan todos los campos.

### Cited Findings
- JUCE `AudioPlayHead::PositionInfo` ofrece `getBpm`, `getPpqPosition`, `getPpqPositionOfLastBarStart`, `getTimeSignature`, `getLoopPoints`, `getIsPlaying`, `getIsLooping` (todos `Optional`) **[NO VERIFICADO]**. — [JUCE AudioPlayHead::PositionInfo](https://docs.juce.com/master/classAudioPlayHead_1_1PositionInfo.html)
- VST3 `ProcessContext`: `projectTimeMusic`, `barPositionMusic`, `cycleStartMusic`/`cycleEndMusic`, `tempo`, `timeSigNumerator/Denominator`, con flags de validez **[NO VERIFICADO]**. — [VST3 ProcessContext](https://steinbergmedia.github.io/vst3_doc/vstinterfaces/structSteinberg_1_1Vst_1_1ProcessContext.html)
- CLAP `clap_event_transport`: `song_pos_beats`, `bar_start`, `bar_number`, `loop_start_beats`/`loop_end_beats`, `tempo`, `tsig_num/denom`, con flags **[NO VERIFICADO]**. — [CLAP events.h](https://github.com/free-audio/clap/blob/main/include/clap/events.h)

### Inferences
- El timeline de progresiones debe anclarse a la PPQ. Si falta el inicio de compás, debe calcularlo a partir de la PPQ y el compás, y tolerar hosts sin loop info.

### Gaps
- Falta saber qué DAW concretos omiten `ppqPositionOfLastBarStart` o los loop points.

## A5. Standalone: multi-E/S, MIDI, ASIO y CoreAudio

### Takeaway
ASIO tiene licencia dual desde octubre de 2025: GPLv3 o propietaria, esta última gratuita y sin royalties. VocalChief es un producto **cerrado**, así que debe usar la **licencia propietaria de ASIO**. La licencia GPLv3 obliga a publicar el código fuente.

### Cited Findings
- Steinberg ofrece ASIO con licencia dual (GPLv3 + propietaria) desde octubre de 2025. — [Libre Arts](https://librearts.org/2025/11/steinberg-relicenses-vst3-and-asio/); [heise](https://heise.de/-10963451); [CDM](https://cdm.link/open-steinberg-vst3-and-asio/); [Wikipedia: ASIO](https://en.wikipedia.org/wiki/Audio_Stream_Input/Output)
- Según la FAQ de Steinberg, la licencia propietaria es libre de royalties; los productos cerrados deben usarla y pasar a GPLv3 exige publicar el código. El nombre o logotipo "ASIO" solo puede usarse según las reglas de marca. — [Steinberg forum: ASIO SDK Proprietary Licensing FAQ](https://forums.steinberg.net/t/asio-sdk-proprietary-licensing-faq/1044024)
- Hay dudas abiertas en el foro de Steinberg sobre apps comerciales que usan el SDK **[FORO]**. — [ASIO SDK Licensing Agreement Question](https://forums.steinberg.net/t/asio-sdk-licensing-agreement-question/1040137.md)
- La standalone de JUCE usa `StandaloneFilterWindow`/`AudioDeviceManager`, con selección de dispositivo, canales de entrada/salida y entradas MIDI. ASIO se activa con `JUCE_ASIO=1` y la ruta al SDK **[NO VERIFICADO]**. — [JUCE StandalonePluginHolder](https://docs.juce.com/master/classStandalonePluginHolder.html)

### Inferences
- Para uso interno cerrado: firmar o aceptar la licencia propietaria de ASIO (gratuita) o compilar en Windows solo con WASAPI. En macOS CoreAudio no necesita licencia.
- La standalone debe permitir mapear las 5 salidas (Lead + 4 voces) a canales físicos y elegir la entrada MIDI del dispositivo.

### Gaps
- No se leyó el texto completo del acuerdo propietario de ASIO; habría que revisar si exige registro como desarrollador.
- No se verificó la cobertura de multi-salida de la standalone de JUCE 8 (por ejemplo, el límite de canales del selector).

## B1. Catálogo de datasets abiertos de voz cantada

### Takeaway
Casi todos los datasets útiles son **no comerciales (NC)**: CC BY-NC-SA o solo investigación. Para un uso interno y cerrado como banco de pruebas, eso suele ser compatible, pero no permite redistribuir el material ni, probablemente, entrenar modelos que se vayan a distribuir. Solo se confirmaron con licencia abierta (CC BY) Vocadito y SingStyle111.

### Catálogo

| Dataset | Contenido / tamaño | Cantantes, estilos | Anotaciones | Licencia | Fuente |
|---|---|---|---|---|---|
| VocalSet | 10,1 h, voz mono, técnicas estándar y extendidas, 5 vocales | Cantantes profesionales (20 [NO VERIFICADO]), clásico/técnico | Etiquetas de técnica | [NO VERIFICADO] CC BY 4.0 | [Zenodo](https://doi.org/10.5281/zenodo.1193957); [ISMIR 2023 tabla](https://archives.ismir.net/ismir2023/paper/000091.pdf) |
| MIR-1K | 2,22 h, karaoke pop chino, 19 cantantes | Pop chino amateur | Pitch, voz/acompañamiento separados | No encontrada | [ISMIR 2023 tabla](https://archives.ismir.net/ismir2023/paper/000091.pdf) |
| NUS-48E | 1,9 h, 12 cantantes, inglés, canto + habla | Pop en inglés | Fonemas | Solo investigación [SECUNDARIA] | [SingNet (tabla)](https://arxiv.org/html/2505.09325v1) |
| Opencpop | 5,2 h, 1 cantante femenina, chino | Pop mandarín | Notas, fonemas, partitura | CC-NC-ND [SECUNDARIA]; TCSinger 2 lo cita como CC BY-NC-SA 4.0 (conflicto) | [arXiv 2401.17619](https://arxiv.org/pdf/2401.17619); [TCSinger 2](https://arxiv.org/pdf/2505.14910) |
| ACE-Opencpop / ACE-KiSing | Derivados de Opencpop/KiSing | — | — | CC BY-NC 4.0 | [arXiv 2401.17619](https://arxiv.org/pdf/2401.17619) |
| M4Singer | 29,7 h, 20 cantantes, 4 tesituras SATB | Pop mandarín | Partitura MIDI, fonemas | CC BY-NC-SA 4.0 (oficial); una copia en HF dice MIT (descartar) | [NeurIPS 2022](https://papers.neurips.cc/paper_files/paper/2022/file/2de60892dd329683ec21877a4e7c3091-Paper-Datasets_and_Benchmarks.pdf); [Codec-SUPERB](https://arxiv.org/pdf/2402.13071) |
| OpenSinger | Cantantes chinos (multi) | Pop | — | CC BY-NC-SA 2.0 o "CC-NC" [SECUNDARIA, conflicto] | [Codec-SUPERB](https://arxiv.org/pdf/2402.13071); [arXiv 2401.17619](https://arxiv.org/pdf/2401.17619) |
| GTSinger | Multi-idioma, multi-técnica, partitura realista | Varios idiomas, técnicas (falsete, mixed, breathy, vibrato…) | Partituras, técnica, F0 | CC BY-NC-SA 4.0 | [HF README](https://huggingface.co/datasets/YGGYY/GTSinger/blob/main/README.md); [arXiv 2409.13832](https://arxiv.org/abs/2409.13832v7) |
| SingStyle111 | Estilos de canto | — | — | CC BY 4.0 | [ISMIR 2023](https://archives.ismir.net/ismir2023/paper/000091.pdf) |
| Vocadito | Voz solista, varias lenguas | Amateur | F0, notas, letra | CC BY 4.0 (comprobar en Zenodo) | [arXiv 2110.05580](https://arxiv.org/abs/2110.05580); [Zenodo 5557945](https://zenodo.org/records/5557945) |
| JVS-MuSiC | 100 cantantes, canción infantil japonesa común | Japonés | — | No encontrada (ver README) | [arXiv 2001.07044](https://arxiv.org/abs/2001.07044); [Web](https://sites.google.com/site/shinnosuketakamichi/research-topics/jvs_music) |
| Dagstuhl ChoirSet | Multipista coral a capela, coro amateur, coro completo y cuarteto; 5,1 GB | SATB | F0, notas, sincronización con partitura | Abierto en Zenodo; licencia exacta no comprobada | [Zenodo 4608395](https://zenodo.org/record/4608395); [TISMIR 10.5334/tismir.48](https://cris.fau.de/publications/318619373) |
| ESMUC Choir Dataset | Multipista, 12 cantantes (estudiantes de canto ESMUC); 2,3 GB | Coral occidental | F0, notas | Abierto en Zenodo; licencia exacta no comprobada | [Zenodo 5848990](https://zenodo.org/records/5848990) |
| Choral Singing Dataset / Cantoría | Coral SATB | Coral | F0 | No encontrada | [Tesis H. Cuesta (descripción)](https://zenodo.org/record/6389642) |
| MUSDB18 | 150 temas, stems vocals/drums/bass/other | Pop/rock varios | — | CC BY-NC-SA 4.0 / uso educativo | [Zenodo 1117372](https://zenodo.org/records/1117372); [SigSep](https://sigsep.github.io/datasets/musdb.html) |
| MoisesDB | 240 multipistas, stems de voz | Varios géneros | Taxonomía de stems | CC BY-NC-SA 4.0 (README); otra copia dice "NC-RCL" (conflicto) | [GitHub](https://github.com/moises-ai/moises-db); [ISMIR 2023](https://archives.ismir.net/ismir2023/paper/000073.pdf) |

### Cited Findings
- La review "Synthetic Singers" (2026) y SingNet (2025) recopilan tablas comparativas de datasets de canto con horas, idioma y licencia. — [arXiv 2601.13910](https://arxiv.org/pdf/2601.13910); [SingNet](https://arxiv.org/html/2505.09325)
- VocalSet registra sobre todo fonemas aislados, por lo que no sirve para SVS natural. — [ISMIR 2023](https://archives.ismir.net/ismir2023/paper/000091.pdf)

### Inferences
- Para evaluar las armonías, lo más valioso es: (1) **ESMUC y Dagstuhl ChoirSet**, que tienen voces SATB reales separadas y sirven como referencia de lo que es una armonía natural; (2) **M4Singer y GTSinger**, con muchos timbres y tesituras; (3) **Vocadito y VocalSet**, para pruebas de robustez del pitch tracking.
- No redistribuir audio derivado fuera del equipo interno (NC/ND/SA).

### Gaps
- No hubo búsquedas para MIR-ST500, PTDB-TUG, MDB-stem-synth, iKala, DAMP, CSD (Children's Song Dataset), el "Acapella" dataset ni datasets publicados en 2025–2026 más allá de SingNet. Quedan pendientes.
- Licencias sin confirmar en la fuente oficial: VocalSet, MIR-1K, JVS-MuSiC, Dagstuhl, ESMUC, Opencpop y OpenSinger.

## B2. Huecos de cobertura por género y cómo cubrirlos

### Takeaway
Los datasets abiertos se concentran en pop mandarín, clásico/coral y técnica vocal. Para **R&B, soul, urban, trap, reggaetón, house/electrónica y amapiano** no se encontró ningún dataset abierto de voces aisladas. Para estos géneros habrá que recurrir a stems multipista con licencia restrictiva y a material sintético.

### Cited Findings
- Cambridge-MT (Mixing Secrets) ofrece unas 300 multipistas gratuitas, presentadas como uso académico. Sus condiciones se pactan con cada contribuidor; por ejemplo, usar las mezclas en un portafolio requiere permiso del artista. No se encontró ninguna cláusula específica sobre machine learning. — [Cambridge-MT FAQ](https://cambridge-mt.com/ms/mtk-faq); [Gururani & Lerch 2017](https://musicinformatics.gatech.edu/wp-content_nondefault/uploads/2017/10/Gururani_Lerch_2017_Mixing-Secrets.pdf)
- Terceros que usan Cambridge-MT lo redistribuyen bajo CC BY-NC y remiten a las limitaciones de la librería **[SECUNDARIA]**. — [HF MixologyDB](https://huggingface.co/datasets/mclemcrew/MixologyDB/blob/main/README.md)
- MUSDB18 y MoisesDB contienen stems de voz de varios géneros, siempre NC. — [SigSep MUSDB](https://sigsep.github.io/datasets/musdb.html); [MoisesDB](https://github.com/moises-ai/moises-db)

### Inferences
- Plan para cubrir los huecos: (1) extraer voces de Cambridge-MT por género (R&B, soul, hip-hop, electrónica) para uso interno; (2) usar acapellas de ccMixter, con licencias CC por pista que hay que comprobar una a una; (3) generar material **sintético** con modelos SVS de licencia abierta sobre melodías típicas de cada género, sin redistribuirlo; (4) etiquetar el banco por género, tesitura y técnica (melisma, ad-libs, autotune duro).
- Material con autotune o fuertemente procesado, típico de trap, reggaetón y amapiano, casi no aparece en datasets de investigación. Hay que crearlo internamente procesando voces limpias.

### Gaps
- No se verificaron las condiciones de ccMixter ni de Free Music Archive para acapellas.
- No se encontraron datasets de voz en español (reggaetón/urbano) ni en lenguas sudafricanas (amapiano).

## B3. Métricas para evaluar la calidad de las voces armonizadas

### Takeaway
La combinación estándar en conversión de voz cantada es: **objetivas** (MCD, F0 RMSE en cents, correlación de F0, similitud de embeddings de hablante) más **subjetivas** (MOS de naturalidad y similitud, MUSHRA o AB). PESQ y otras métricas pensadas para voz hablada telefónica no son adecuadas para canto.

### Cited Findings
- El SVC Challenge 2023 usó MCD, F0 RMSE + CORR y similitud con embeddings RawNet-3. — [SVCC 2023](https://arxiv.org/pdf/2306.14422)
- SingNet calcula el RMSE del log-F0 en cents y la similitud de timbre con WavLM. — [SingNet](https://arxiv.org/pdf/2505.09325)
- La evaluación subjetiva habitual usa MOS, MUSHRA o tests AB, porque las métricas objetivas no capturan bien la naturalidad. — [Review VC](https://arxiv.org/pdf/2311.08104)
- DiffSVC usó MOS de calidad y de similitud. — [DiffSVC](https://arxiv.org/pdf/2105.13871)
- El protocolo MUSHRA es ITU-R BS.1534 y ViSQOL v3 tiene un modo audio (no solo speech) **[NO VERIFICADO]**. — [ITU-R BS.1534](https://www.itu.int/rec/R-REC-BS.1534); [ViSQOL GitHub](https://github.com/google/visqol)

### Inferences
- Métricas propuestas para VocalChief:
  - **Precisión de afinación**: error en cents frente a la nota objetivo, sobre frames con voz.
  - **Timing y onset**: desfase respecto a la lead.
  - **Artefactos y formantes**: MCD frente a una voz real a esa altura cuando exista (con los multipistas corales SATB) y ViSQOL en modo audio como indicador grueso.
  - **Identidad**: similitud de embeddings entre la lead y la armonía.
  - **Escucha**: MUSHRA interno con ancla de baja calidad.
- Ninguna fuente fija un umbral de "bueno" para F0 RMSE o MCD. Hay que definirlo internamente con referencias.

### Gaps
- No se encontraron métricas publicadas específicamente para "calidad de armonía" (consonancia, voice leading). Habrá que diseñarlas.
- No se verificó la idoneidad de ViSQOL para canto.
