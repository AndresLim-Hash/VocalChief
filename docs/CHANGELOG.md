# Changelog

## Próxima versión (sin instalar)
- Los interruptores (mute, solo, «Alinear lead»…) enseñan solo encendido o apagado, aunque el programa de música les mande un valor intermedio (KI-029). El sonido y los proyectos guardados no cambian.
- VcHostTests: 308 comprobaciones, 0 fallos. pluginval: niveles 5 y 10, bien.

## [0.14.1] 29-12-2026
- Corregido: tras abrir y cerrar «Acordes», «Alternativas A-D» o «Base», su botón asomaba encima de los demás paneles (KI-028).
- 306 pruebas, 0 fallos. Instalador probado aislado. Instalada y comprobada en Ableton Live 12 el mismo día.

## [0.14.0] 28-12-2026: las cuatro funciones que faltaban y auditoría (Etapa 12, D-094 a D-098)
- **Acordes a mano:** con la canción parada, en LIVE, «Siguiente acorde» y «‹» pasan por los acordes escritos. También con una nota MIDI o el pedal.
- **Carácter:** Consonantes y Respiraciones de cada armonía, en LIVE y en Pista.
- **Editor de notas:** las dudosas, en amarillo; el botón «Dudosas» va de una a otra.
- **Programa independiente:** «Base», un audio para cantar encima que hace de canción; interfaces ASIO; y ahora va en el instalador.
- Corregido: en Pista, quitar la voz y recuperarla al instante, o abrir otra mientras se cargaba la anterior, podía dejarla sin notas.
- Corregido: con el PC muy cargado, exportar en Pista podía empezar antes de tener las voces.
- Corregido: tras capturar, Pista se quedaba con 115 MB de más.
- Con lo nuevo sin tocar, el sonido es idéntico bit a bit al de la 0.13.1 (3 voces reales; LIVE, Pista y Pista con retoques).
- Medidas y límites de la auditoría en `docs/poc/ETAPA12_AUDITORIA.md`. Instalada y probada en Ableton Live 12 el 29-12-2026.

## [0.13.1] 28-12-2026: dos arreglos en Pista
- **Acordes corridos (KI-025):** con una voz arrastrada y los acordes escritos sin haber reproducido nunca, los acordes ya salen en su sitio, sin esperar al primer Play.
- **Reabrir con acordes o notas retocados (KI-026):** las voces rehechas por frases conservan su corrección de tono en el proyecto y vuelven a sonar igual. Son unos 4 KB más, solo si hay retoques. Los proyectos de la 0.13.0 se abren como antes.
- El sonido sin retoques no cambia: idéntico bit a bit a la 0.12.1 con 3 voces reales, en LIVE y Pista.
- 282 pruebas de host y 10 del instalador. Instalada y comprobada en Ableton Live 12 el mismo día.

## [0.13.0] 28-12-2026: alternativas, carácter, mapa de voces y presets (Etapas 8 a 11, D-087 a D-093)
- **Alternativas A–D.** En Pista, cuatro soluciones por acorde: la elegida queda fijada nota a nota, se puede deshacer, pedir otras, repetir en los acordes iguales y guardar hasta cuatro versiones favoritas. En LIVE, una letra por tipo de acorde. Se guardan con el proyecto.
- **Carácter:** timbre y vibrato propios de cada armonía, en LIVE y en Pista, sin añadir latencia.
- **Mezcla:** M y S en cada armonía, y un nivel para las cuatro.
- **Presets:** nueve de fábrica y los del usuario, en `%APPDATA%/Blackpanda/VocalChief/Presets`. No cambian tonalidad ni acordes.
- **Ventana:** mapa de voces con los últimos 8 s, y tamaño del 75 al 250 %. Visita guiada, ayudas y guía ampliadas.
- Corregido: «Re dórica» de Live se veía como «Re escala de Live» al reabrir el proyecto.
- Con los controles nuevos a cero, el sonido es idéntico bit a bit al de la 0.12.1 (3 voces reales; LIVE, Pista y Pista con retoques).
- VcHostTests: 278 comprobaciones. Detalle en `docs/poc/ETAPAS8A11.md`. Sin instalar ni probar en Ableton.

## [0.12.1] 28-12-2026: une la 0.12.0 y la 0.11.1
- Lleva el reparto de voces y la afinación del proyecto de Live. Las dos versiones salieron en paralelo de la 0.11.0.
- VcHostTests: 248 comprobaciones. Instalada y probada en Ableton Live 12.4.5 el 28-12-2026, en LIVE y en Pista (`docs/poc/ETAPA7_REPARTO.md`).
- El reparto por estilos pasa a ser la D-086: la D-085 es la afinación del proyecto.

## [0.12.0] 28-12-2026: reparto de voces por estilos (Etapa 7, D-086)
- Control «Reparto», en LIVE y en Pista: con un estilo (Natural, Pop, R&B, Soul, Close, Open, Counterpoint o Electrónico), las voces en Diatónico se reparten las notas del acorde. H1 es la más aguda, no se cruzan y no chocan con la voz. Por defecto, «Por intervalos», como hasta ahora.
- «Altura»: donde diga el estilo, o todas por encima o por debajo de la voz.
- Sin acordes, se deducen de la tonalidad.
- Se puede mezclar con voces a intervalo fijo o por MIDI, y en Pista las notas fijadas a mano mandan.
- Corregido antes de publicarse: con voces muy graves o muy agudas, el motor de la PoC-6 podía cerrar el programa.
- Corregido: un proyecto de Pista no sonaba exactamente igual al reabrirlo, porque la primera vez no se usaba el audio de 24 bits que se guarda.
- Por intervalos (4 voces reales): LIVE es idéntico bit a bit a la 0.11.0. En Pista cambia solo por usar el audio de 24 bits: mismas notas, la fase de las armonías varía y el nivel por octavas se mueve hasta 0,5 dB en una voz y 0,02 dB en las otras tres. Sin ese paso, también es idéntico.
- VcHostTests: 240 comprobaciones. Sin instalar ni probar en Ableton; escucha a ciegas preparada, sin responder.

## [0.11.1] 28-12-2026: afinación del proyecto de Live en LIVE (D-085)
- Con «Tonalidad de Live», LIVE cuenta las notas desde el La del proyecto (MASTER LINK), no siempre desde 440. Así elige bien el intervalo cuando se canta a 432 o a 415. La afinación de las armonías no cambia: ya seguían a la voz.
- Voz sintética, cada nota desafinada unos 18 cents y con vibrato: a 432 acierta la nota y su 3ª el 90,9 % del tiempo (antes 70,5 %), y a 415, el 90,9 % (antes 3,4 %). A 440, 90,9 %, sin cambios.
- Se guarda con el proyecto. El modo Pista no cambia: ya se ajusta a la afinación de la voz grabada.
- Sin probar en Ableton ni con una voz real a 432.

## [0.11.0] 28-12-2026: acordes y melodía para las armonías (P5, D-084)
- Botón «Acordes»: las voces en Diatónico se ajustan al acorde, en LIVE y en Pista. Fuentes: escritos, MIDI, Live (MASTER LINK) y de oído por el sidechain. «El mejor disponible» usa MIDI, escritos, Live y oído, en ese orden. Sustituye al interruptor «Acordes de Live»; los proyectos anteriores se convierten solos.
- Progresión escrita: un acorde por compás o varios entre barras, duración en pulsos, repetición, y nombres ingleses o españoles. También se puede soltar un archivo .mid en la ventana.
- «Escribir lo recibido» pasa a texto lo que ha llegado, para corregirlo. «Buscar tonalidad» la propone a partir de los acordes y las notas.
- En Pista, una nota larga cambia a mitad si cambia el acorde, y las voces en modo MIDI cantan la melodía de un clip. Lo que llega por MIDI, Live o de oído se usa después de reproducir la canción una vez.
- Corregido: una nota estirada más del doble no sonaba exactamente igual en cada cálculo.
- Sin acordes, el sonido es idéntico bit a bit al de la 0.10.0 (Pista sin retoques y LIVE, 6 voces reales).
- VcHostTests: 218 comprobaciones. Sin instalar, sin probar en Ableton y sin escucha.

## [0.10.0] 28-12-2026: mover y alargar notas en Pista (P4, D-083)
- En el editor de notas: arrastrar una nota a los lados la mueve; por un extremo, la alarga o la acorta. Las flechas izquierda y derecha la mueven 10 ms (50 con Mayús); con Ctrl, solo su final.
- Las notas ligadas comparten borde: al mover el paso, una se alarga y la otra se acorta.
- Consonantes, ataques y finales no se estiran, y el vibrato conserva su velocidad.
- Los tiempos se guardan en el proyecto. Las versiones anteriores los ignoran y los pierden si vuelven a guardarlo.
- Sin mover nada, el sonido es idéntico bit a bit al de la 0.9.0.
- VcHostTests: 170 comprobaciones. Escucha a ciegas del usuario (28-12-2026): 24 de 24 «Natural». Sin instalar ni probar en Ableton.

## [0.9.0] 28-12-2026: ayuda, guía e instalador, con MASTER LINK (D-082)
- Botón «?»: visita guiada del modo elegido, ayuda de MASTER LINK, ayuda del editor de notas y guía en PDF.
- Texto de ayuda al dejar el ratón sobre cualquier control.
- Guía en PDF de 8 páginas (`docs/manual/`), también dentro del VST3.
- Instalador de Windows (`empaquetar.ps1`): VST3, CLAP, guía y MASTER LINK. Pasa el VST3 a `VST3\Blackpanda` y retira el de la raíz, después de guardar una copia.
- Las pruebas usan otros puertos para MASTER LINK: ya no hablan con un Live abierto.
- El sonido no cambia. VcHostTests: 152 comprobaciones; la prueba del instalador es `tests/instalador.ps1`. Sin probar en Ableton.

## [0.8.0] 27-12-2026: tonalidad y acordes de Live (MASTER LINK)
- «Tonalidad de Live»: sigue la escala de Ableton a través del dispositivo MASTER LINK, en LIVE y en Pista. Desactivada por defecto.
- Admite cualquier escala de 7 notas; las demás pasan a mayor o menor natural según su tercera.
- Sin señal mantiene la última escala, que se guarda con el proyecto. Con la escala de Live apagada, manda la elegida a mano.
- «Acordes de Live» (modo LIVE): las voces diatónicas eligen con el acorde la especie de su intervalo (modo cromático de D-055). Desactivado por defecto; con la canción parada o sin acorde, manda la escala.
- VcHostTests: 147 comprobaciones. Sin probar en Ableton.

## [0.7.0] 27-12-2026: editor de notas en Pista (P3, D-081)
- «Editar notas»: la voz cantada y cada armonía sobre un teclado. Mover, cortar, unir y silenciar notas; vibrato, volumen y timbre por nota; deshacer y rehacer.
- Un retoque solo recalcula su frase. Sin retoques, el sonido es idéntico bit a bit al de la 0.6.1.
- Los retoques se guardan en el proyecto. Las versiones 0.6.x los ignoran y los pierden si vuelven a guardarlo.
- «Capturar de nuevo» pide confirmación si hay retoques.
- VcHostTests: 128 comprobaciones, repartibles en procesos con `--part 0|1|2`.
- Instalada y probada en Ableton Live 12.4.5 el 27-12-2026 con un proyecto propio, sin fallos del plugin.

## [0.6.1] 27-12-2026: Pista probada en Ableton
- La 0.6.0 se probó en Ableton Live 12.4.5: captura, bucles, exportar, cerrar y reabrir, deshacer y arrastrar un clip (`docs/poc/POC10_MODO_PISTA.md`).
- «Quitar voz» pasa a «Recuperar voz» después de quitarla: el Ctrl+Z de Live no la devuelve (KI-023).
- VcHostTests: 103 comprobaciones. Instalada; «Recuperar voz» no se ha probado dentro de Ableton.

## [0.6.0] 27-12-2026: modo Pista (D-079, D-080)
- Selector LIVE / Pista. En Pista, el plugin captura la voz de la pista (o se arrastra un audio), encuentra las notas y la hace cantar hasta cuatro armonías, sin latencia.
- Controles nuevos: afinación dura, variación propia e incluir la voz original.
- La voz capturada se guarda dentro del proyecto.
- VcHostTests: 101 comprobaciones. Sin probar aún en Ableton.

## [0.5.2] 27-12-2026: armonías más naturales (KI-018, D-078)
- Melismas: mientras la voz se mueve, la armonía recorre la escala con ella en vez de esperar a la nota.
- Claridad: consonantes sin golpe grave, agudo repuesto en las notas y puerta según el ruido de fondo.
- Control «Natural»: afinación (tope de 25 cents) y timbre propios en cada voz, con dos o más encendidas.
- «Consonantes» al 70 % por defecto. Latencia de las armonías: 1 ms más (máximo, 8,0 ms).
- VcHostTests: 69 comprobaciones. Sin probar aún en Ableton.

## [0.5.1] 27-12-2026: correcciones tras Ableton
- El bypass propio funde las armonías en vez de cortarlas (KI-020); el motor sigue analizando en bypass.
- El estado guarda siempre todos los valores (KI-021).
- VcHostTests: 62 comprobaciones; las nuevas de salto en bypass y de estado antiguo fallan con el código anterior.
- Instalado en la carpeta VST3. No se ha vuelto a probar en Ableton.
- D-075, D-076 y D-077 aprobadas por el usuario.
- KI-018: `PsolaShifter` admite adelanto de análisis (0 en el plugin, sin cambios de sonido) y bancos `trio` y `escucha3` para comparar LIVE, 25 ms y HQ. `docs/poc/ETAPA5_LATENCIA_Y_CALIDAD.md`.

## [Etapa 5] 25-12-2026: motor de audio y análisis (0.5.0, pendiente de validar)
- Nuevo `src/core/engine/LiveEngine.h`: un análisis, notas y cuatro voces PSOLA; modos Intervalo fijo, Diatónico y MIDI por voz; glide, puerta y nivel de consonantes.
- Plugin: la lead estéreo pasa intacta; niveles, panorama, tonalidad, tesitura y alineación de la lead; ventana de trabajo con el análisis de la voz.
- Corregidos KI-001 (bloques grandes) y KI-017 (voces perdidas en STEMS). KI-006 estudiado sin mejora.
- PSOLA: granos alineados con los pulsos en las voces que suben (D-075).
- VcHostTests reescrito para el motor real: 59 comprobaciones. VcPocReal: modos `lab`, `notas` y `escucha`.
- Los estados guardados con el esqueleto 0.0.9 conservan solo «Salida» y «MIDI directo».
- Probado en Ableton Live 12 (27-12-2026): resultados en el informe; KI-020 y KI-021.
- Informe en `docs/stage_reports/ETAPA_5_INFORME.md`.

## [Etapa 4] 25-12-2026: pruebas de concepto (validada)
- PoC-9 (`experimental/poc-9`): plugin esqueleto con buses, MIDI, sidechain, H1–H4 y latencia; VcHostTests 42/42. Protocolo de Ableton en `docs/poc/POC9_HOST.md`.
- PoC-1/2/3 (`experimental/poc-1-3`): detector F0 votado, notas con umbral adaptado al vibrato y PSOLA de latencia mínima para 4 voces. Medidos con voz sintética en `docs/poc/POC1_3_VOZ.md`.
- Nuevo `KNOWN_ISSUES.md` (KI-001 a KI-005) y decisiones propuestas D-048 a D-052 (D-051, cambio de requisitos, confirmada después).
- Validación con voz real (Vocadito, Dagstuhl ChoirSet): umbral MPM 0,97, RNF-10 cumplido; KI-006 y KI-007.
- PoC-6 (`experimental/poc-6`): motor armónico en el núcleo (acordes, 8 estilos, Viterbi con haz, alternativas A–D fijables, LIVE greedy, modos por voz). Criterios 2 y 3 y RNF-07 cumplidos; `docs/poc/POC6_ARMONIA.md`. Decisiones propuestas D-055 a D-058; KI-008 a KI-010.
- PoC-4 (`experimental/poc-4`): `HqShifter` sobre Signalsmith Stretch 1.4.0 (MIT, en `external/`, inventario en `THIRD_PARTY.md`) con formantes guiados por F0 e igualación de nivel; bloque de 80 ms (latencia medida = declarada). Frente a PSOLA con voz real: mejor en saltos ascendentes grandes y peor hacia abajo. Propuesta de shifter híbrido. `docs/poc/POC4_STUDIO.md`; D-059 y D-060; KI-011 y KI-012.
- PoC-5 (`experimental/poc-5`): `ChordRecognizer` (croma propio, plantillas y HMM causal, seguimiento de la deriva de afinación) y `KeyEstimator` (Temperley). RNF-11 cumplido en sintético (92,3 % sidechain, 89,1 % mezcla) pero no con audio real: GuitarSet 66 % (rock y cantautor 80 %), coro a capela 61 %. GuitarSet v1.1.0 (CC BY 4.0) descargado (D-063). `docs/poc/POC5_ACORDES.md`; D-061 a D-063; KI-013 a KI-015. Conversor `tools/guitarset_to_csv.py`. El corpus de la PoC-6 pasa a `tests/poc/HarmonyCorpus.h`.
- Preparación del modelo de acordes (PoC-7/8): entorno `.venv-ml` (Python 3.15, PyTorch 2.16 + CUDA 13.2, numpy, onnx; instalado con aprobación del usuario) y modo `export` de VcPocChords (espectro por semitono + etiqueta por trama, en `data/features`). Entrenamiento pendiente de la orden del usuario.
- D-065: proyecto de uso privado, se admiten recursos GPL y NC. Script `tools/train_chords.py` preparado, sin entrenar. Corregido el número de combinaciones del barrido de la PoC-5 (36, no 72).
- Entrenamientos de acordes, CLONE e INDEPENDENT preparados y comprobados sin entrenar (`entrenar.bat`, `docs/ENTRENAMIENTOS.md`). Datos de voz: 112,5 h y 60 cantantes. D-067 y D-068.
- Modelo de acordes (CRNN) entrenado por orden del usuario: 72,4 % en GuitarSet con progresiones no vistas (plantillas 66,0 %, RNF-11 75 %), 82,4 % con guitarristas no vistos y 58,7 % en coro (plantillas 61,4 %). D-069 propuesta.
- CLONE neuronal entrenado y descartado tras la escucha (D-070); INDEPENDENT entrenado y aprobado sobre el HQ (D-071).
- PoC-8 (`experimental/poc-8`): acordes e INDEPENDENT en C++ con ONNX Runtime 1.32 en CPU; mismo resultado que en Python, 0 bloques de audio perdidos. `docs/poc/POC8_RUNTIME.md` y D-072 (propuesta).
- PoC-9 completa en Ableton Live 12 (A1–A11): MIDI, sidechain, H1–H4, latencia, bypass, exportación y guardado.
- Escuchas del usuario: los 8 estilos «Bien», LIVE «Regular», y PSOLA preferido al HQ a −12 (D-074, propuesta). KI-017 a KI-019.
- Informe en `docs/stage_reports/ETAPA_4_INFORME.md`.
- Confirmadas por el usuario: D-051 (RNF-01 ≤ 10 ms en todos los registros; RNF-02 por registro desde la llegada a la nota) y D-054 (puerta de entrada configurable, nuevo RF-AN-08).

## [Etapa 3] 21-12-2026 — Arquitectura (validada)
- Nuevos `TECHNICAL_ARCHITECTURE.md`, `AUDIO_ROUTING_SPEC.md`, `SHARED_DESIGN_SYSTEM.md` y `DEVELOPMENT_ROADMAP.md`.
- Decisiones de arquitectura D-031 a D-046 (D-042, Clang/RTSan, pendiente del usuario).
- Estudio de ReAnima y apeSCape (solo lectura) y verificación de licencias.
- Informe en `docs/stage_reports/ETAPA_3_INFORME.md`.

## [Etapa 2] 21-12-2026 — Especificación (validada)
- Nuevo `docs/PRODUCT_REQUIREMENTS.md` v0.2: glosario, 14 bloques funcionales, flujos A–G, 77 RF + 17 RNF, mapa de versiones, criterios de aceptación de la v1.0 y decisiones abiertas P-1 a P-5.
- Informe de etapa en `docs/stage_reports/ETAPA_2_INFORME.md`.
- Etapa 1 validada; D-024 a D-030 confirmadas.

## [Etapa 1] 21-12-2026 — Investigación (validada)
- Informe de investigación: `reports/VocalChief investigación Etapa 1.md`.
- 8 notas de investigación con fuentes en `research_notes/`.
- Nuevo `docs/DSP_RESEARCH.md` con las conclusiones vigentes.
- Informe de etapa en `docs/stage_reports/ETAPA_1_INFORME.md`.
- Revisiones de decisiones propuestas D-024 a D-030.

## [Fase Cero] 20-12-2026
- Repo creado, brief original archivado y decisiones D-001 a D-023 registradas.
