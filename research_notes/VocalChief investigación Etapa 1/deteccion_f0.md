# Detección de F0 (pitch) y segmentación de notas en voz cantada para VocalChief (LIVE ≤ 10 ms, 48 kHz / 128 muestras, CPU gama media 2021+)

> Notas de investigación, diciembre 2026. Se distingue entre **medido** (benchmark con números publicados) y **afirmado** (claims de autores o vendedores sin medida independiente). La investigación se interrumpió una vez por límite de uso; algunas fuentes (p. ej. el PDF de Real-Time SWIPE, el artículo de Springer sobre baja latencia, el paper de Tony) no se pudieron leer y quedan en "Gaps".

---

## 1. Métodos clásicos (autocorrelación, AMDF, YIN, pYIN, MPM, SWIPE, cepstrum, armónicos/SHS): precisión, ventana mínima, CPU y aptitud en tiempo real

### Takeaway
Los métodos de dominio temporal (YIN/MPM/autocorrelación/BACF) son los únicos que pueden acercarse a 10 ms de latencia añadida, pero **físicamente necesitan ~2 periodos de la nota más grave** (≈25 ms para 80 Hz), así que el presupuesto de ≤10 ms no se cumple para voces graves con ventana fija; hace falta una arquitectura de latencia variable / "ventana según pitch" y post-procesado (anti-octava, confianza). En benchmarks offline con ruido, pYIN y Praat siguen siendo los clásicos más robustos; SHS/RAPT/Praat son extremadamente baratos en CPU.

### Cited Findings
- Regla práctica: los métodos tipo autocorrelación necesitan al menos ~2 periodos de señal; para detectar ~50 Hz se cita un historial de ~40 ms (resumen de resultados de búsqueda, apunta al Wikipedia "Pitch detection algorithm" y a la tesis de McLeod) — [Wikipedia: Pitch detection algorithm](https://wikipedia.com/wiki/Pitch_tracker); [Tesis McLeod "Fast, Accurate Pitch Detection"](https://www.cs.otago.ac.nz/graphics/Geoff/tartini/papers/Philip_McLeod_PhD.pdf)
- Foro JUCE (2023, opinión de desarrolladores, no benchmark): para autocorrelación en dominio temporal las muestras mínimas son P + p (P = periodo máximo detectable, p = periodo real); un detector por bloques necesita bloques ≥ 2× el periodo máximo; un detector muestra-a-muestra tiene **latencia variable que depende del pitch de entrada** — [JUCE forum, "Lowest-latency real-time pitch detection" p.2](https://forum.juce.com/t/lowest-latency-real-time-pitch-detection/51741?page=2)
- Mismo hilo: "las muestras necesarias para detectar no deben confundirse con la latencia"; los métodos FFT tienen latencia constante, los no-FFT pueden aprovechar menor latencia en notas agudas (usuario stenzel). Julius O. Smith (jos-ccrma): ignorar estimaciones durante los dos primeros periodos máximos es razonable; un tracker Kalman puede actualizar cada muestra pero en condiciones estacionarias solo gana unos dB frente a autocorrelación — [JUCE forum p.2](https://forum.juce.com/t/lowest-latency-real-time-pitch-detection/51741?page=2)
- Mismo hilo (anecdótico): MPM es de los mejores probados y barato si la autocorrelación se hace por FFT; funciona "razonablemente bien" en voz cantada; se sugiere añadir capa probabilística tipo pYIN para estabilidad; en investigación offline NSDF con buen peak-picking habría superado a pYIN; un usuario afirma que MPM rinde mal por debajo de 80 Hz (sin verificar) — [JUCE forum p.2](https://forum.juce.com/t/lowest-latency-real-time-pitch-detection/51741?page=2); [JUCE forum p.1](https://forum.juce.com/t/lowest-latency-real-time-pitch-detection/51741)
- Origen de MPM: McLeod & Wyvill, "A smarter way to find pitch", ICMC 2005 — [Tesis McLeod](https://www.cs.otago.ac.nz/graphics/Geoff/tartini/papers/Philip_McLeod_PhD.pdf)
- Un trabajo de pitch tracking de bajo eléctrico (EURASIP JASMP 2016) reporta una latencia algorítmica de **1,1× el periodo fundamental**, mejor que YIN a igual latencia (según resumen del buscador; no se pudo leer el texto completo) — [EURASIP J. Audio Speech Music Process. 10.1186/s13636-016-0095-8](https://link.springer.com/10.1186/s13636-016-0095-8)
- **Medido (SwiftF0 paper, media de Vocadito + Bach10-mf0-synth + SpeechSynth)**, métrica HM (media armónica de RPA, CA, precisión, recall, OA, GEA). Limpio: Praat 90,13; pYIN 85,27; RAPT 82,53; SWIPE 81,33; YAAPT 78,80. Con ruido 10 dB SNR: pYIN 79,99; Praat 76,10; RAPT 74,70; SWIPE 71,43; YAAPT 65,30. RPA en ruido: pYIN 86,97; Praat 83,57; SWIPE 81,47 — [SwiftF0, arXiv 2508.18440](https://arxiv.org/html/2508.18440v1)
- **Medido (CPU, fichero de 5 s, "ordenador de sobremesa estándar")**: Praat 7,0 ms; RAPT 13,6 ms; SWIPE 133,3 ms; pYIN 1420,6 ms (implementación Python/librosa probable, no especificado) — [SwiftF0, arXiv 2508.18440](https://arxiv.org/html/2508.18440v1)
- **Medido (Pitch Benchmark v2.1, F1@50 cents, 10 corpus × 8 condiciones degradadas, sin audio limpio)**: SHS 0,657 (1080× tiempo real en un núcleo); Praat 0,651 (525×); RAPT 0,640 (1277×); SWIPE 0,610 (50×); Harvest 0,600; YAAPT 0,560; DIO 0,560 (212×); pYIN 0,506 (9,6×). YIN no está incluido — [lars76/pitch-benchmark](https://github.com/lars76/pitch-benchmark)
- **Medido (PESTO paper, CPU i9-12900H)**: YIN RTF 0,0568 (≈17,6× tiempo real) — [PESTO, arXiv 2508.01488](https://arxiv.org/html/2508.01488v2)
- Existe un trabajo "Real-Time SWIPE" (Meier et al., CMMR 2025, AudioLabs Erlangen) dedicado a adaptar SWIPE a tiempo real (contenido no extraíble en esta sesión) — [PDF CMMR 2025](https://audiolabs-erlangen.com/content/05_fau/assistant/00_balke/01_publications/2025_MeierSSMB_RealTimeSWIPE_CMMR.pdf)
- yinfft (variante de YIN con diferencia ponderada espectralmente vía FFT) es el método por defecto de aubio — [aubio docs / manpage aubiopitch](https://manpages.debian.org/jessie/aubio-tools/aubiopitch.1.en.html); [aubio about](https://aubio.readthedocs.io/en/latest/about.html)

### Inferences
- Cálculo propio: a 48 kHz, 10 ms = 480 muestras. Periodo de 80 Hz = 12,5 ms (600 muestras) → 2 periodos = 25 ms (1200 muestras). **Para voz grave masculina el requisito de ≤10 ms no es alcanzable con detección "completa"**; para 200 Hz (periodo 5 ms) 2 periodos = 10 ms sí. Por tanto VocalChief LIVE debe: (a) usar ventana adaptativa al último pitch estimado (latencia variable como Waves Tune RT, ver §5), (b) mantener la última nota fiable mientras se confirma la nueva, y (c) desacoplar "pitch instantáneo para el pitch-shifter" de "nota musical decidida para la armonía".
- Candidatos clásicos para PoC en C++: **MPM/NSDF** (barato vía FFT, buen comportamiento en voz según comunidad), **YIN/yinfft** con umbral de aperiodicidad como confianza, y un **pYIN causal** (Viterbi con ventana de decodificación corta) como capa de estabilidad. SHS/Praat-like como segundo "voto" barato anti-octava.
- pYIN es lento en las mediciones porque se mide la versión Python; en C++ (Vamp plugin original) el coste debería ser menor, pero no hay número.

### Gaps
- No se obtuvo un benchmark que mida **precisión en función de la longitud de ventana** (p. ej. RPA con 10/20/40 ms) para YIN/MPM en voz cantada; habrá que medirlo en el PoC.
- No se pudo leer el paper Real-Time SWIPE (PDF no extraíble sin herramientas) ni el artículo EURASIP 2016 completo (redirección a login).
- AMDF y cepstrum: no se encontraron benchmarks recientes en voz cantada en esta sesión.

---

## 2. Métodos neuronales (CREPE, SPICE, SwiftF0, RMVPE, FCPE, PESTO, Basic Pitch, otros 2024–2026): tamaño, hop, latencia, CPU, causalidad, precisión, licencias

### Takeaway
En precisión robusta los mejores en 2025–2026 son **SwiftF0 ≈ RMVPE > FCPE > CREPE ≈ PESTO** (benchmark independiente-ish de lars76, autor de SwiftF0). Pero **ninguno cumple ≤10 ms de latencia tal cual**: SwiftF0 usa ventana de 64 ms y su modo streaming tiene 176 ms de lookahead; PESTO, el único diseñado para streaming, declara un retardo teórico de media ventana VQT (~70 ms con su configuración por defecto a 48 kHz) que solo baja a ~h/2 con "buffer refilling". Los modelos neuronales sirven para el modo HQ/STUDIO y como "juez" lento anti-octava en LIVE, no como detector principal de latencia baja.

### Cited Findings
**SwiftF0 (2025)**
- 95.842 parámetros; entrada STFT a 16 kHz, ventana Hann N=1024, hop 256 (16 ms); banda 46,875–2093,75 Hz; salida softmax en 200 bins log (~33 cents/bin) + confianza (masa de probabilidad local, umbral ~90 %) — [SwiftF0 arXiv 2508.18440](https://arxiv.org/html/2508.18440v1)
- Medido (paper del propio autor): HM 91,80 con ruido 10 dB vs CREPE 78,97, pYIN 79,99; limpio 94,07; ~42× más rápido que CREPE en CPU (132,6 ms vs 5508,3 ms para 5 s de audio) — [SwiftF0 arXiv](https://arxiv.org/html/2508.18440v1); [abstract](https://arxiv.org/abs/2508.18440v1)
- README: código y pesos (`model.onnx`) bajo **MIT**, uso comercial permitido; advierte que parte de los datos de entrenamiento no permiten uso comercial y que no está claro si los pesos heredan esa restricción. ~180× tiempo real en un núcleo; **streaming con 176 ms de lookahead** (un frame es final cuando han llegado 176 ms posteriores); streaming ~16× RT con chunks de 20 ms — [github.com/lars76/swift-f0](https://github.com/lars76/swift-f0)
- Changelog: versiones posteriores mejoran puntuación (0,778 → 0,781) y ~2× velocidad — [CHANGELOG](https://raw.githubusercontent.com/lars76/swift-f0/main/CHANGELOG.md)

**Pitch Benchmark v2.1 (lars76, 19 trackers, F1@50c, condiciones degradadas, velocidad en 1 núcleo de CPU; hardware Ryzen 9 8945HS)** — medido, pero mantenido por el autor de SwiftF0
- SwiftF0 0,781 (179,6× RT); RMVPE 0,768 (13,6×) — empate estadístico; FCPE 0,728 (27,8×); TorchCREPE 0,691 (0,4×); CREPE 0,689 (0,4×); PESTO 0,680 (20,0×); HarmoF0 0,639 (4,1×); SPICE 0,602 (86,2×); PENN 0,560 (4,7×); BasicPitch 0,557 (59,7×) — [lars76/pitch-benchmark](https://github.com/lars76/pitch-benchmark)
- El dataset de evaluación es CC BY-NC-SA 4.0 (solo investigación) — [pitch-benchmark](https://github.com/lars76/pitch-benchmark)

**PESTO (TISMIR 2025)**
- ~130k parámetros (CREPE 22,2M, PENN 8,9M, SPICE 2,38M); VQT en streaming con convoluciones cacheadas; retardo teórico = w/(2fs) + τ; con la config por defecto a 48 kHz la ventana mayor es 8192 muestras → **~70 ms de retardo**, que los autores reconocen perceptible; con buffer refilling máximo (m=0,5) baja a ≈ h/(2fs) + τ; τ (forward) "típicamente < 10 ms" (la conclusión dice < 5 ms: inconsistencia interna) — [PESTO arXiv 2508.01488v2](https://arxiv.org/html/2508.01488v2)
- Medido (CPU i9-12900H, 5 s a 16 kHz, hop 10 ms): RTF PESTO 0,0354, PENN 0,1706, YIN 0,0568 — [PESTO arXiv](https://arxiv.org/html/2508.01488v2)
- Medido RPA/RCA: MIR-1K PESTO 97,7/98,0 vs CREPE 97,5/98,0; MDB-stem-synth 97,0 (PESTO-MDB) vs CREPE 97,3; PTDB 89,7 (PESTO-PTDB) vs CREPE 87,1; SPICE 90,6 RPA en MIR-1K — [PESTO arXiv](https://arxiv.org/html/2508.01488v2)
- Repo PyTorch, step por defecto 10 ms; ~12× RT en i7-1185G7 (fichero completo); sin API streaming documentada en el README ni export ONNX mencionado; licencia en LICENSE.md (tipo no confirmado) — [github.com/tpt-adasp/pesto](https://github.com/tpt-adasp/pesto); claim "<10 ms" también en [abstract arXiv](https://arxiv.org/abs/2508.01488)

**FCPE (2025)**
- 10,64M parámetros vs RMVPE 90,42M; RPA MIR-1K 96,79 % (RMVPE 97,77 en la misma tabla); RTF 0,0062 en **GPU RTX 4090** (RMVPE 0,0329, PESTO 0,0164, CREPE 0,4775). Ojo: RMVPE/CREPE/PESTO entrenados con MIR-1K — [FCPE arXiv 2509.15140](https://arxiv.org/html/2509.15140v1)
- Existe export ONNX de terceros (Scicom) para FCPE y RMVPE — [FCPE ONNX](https://huggingface.co/Scicom-intl/fcpe-onnx); [RMVPE ONNX](https://huggingface.co/Scicom-intl/rmvpe-onnx)

**RMVPE (Interspeech 2023)**
- Pensado para voz en música polifónica — [Wei et al., Interspeech 2023](https://www.isca-archive.org/interspeech_2023/wei23b_interspeech.pdf); [arXiv 2306.15412](https://arxiv.org/html/2306.15412v1)
- Licencia mixta: repo original Dream-High/RMVPE citado como Apache-2.0; pesos distribuidos por RVC como MIT; otra fuente menciona cláusula de "research use" — [RMVPE ONNX (Scicom)](https://huggingface.co/Scicom-intl/rmvpe-onnx); [Dream-High/RMVPE](https://github.com/Dream-High/RMVPE); [mirbox/RMVPE README](https://huggingface.co/mirbox/RMVPE/blob/main/README.md)

**CREPE**
- Pesos en repo marl/crepe bajo MIT; torchcrepe MIT — [crepe-GGUF (HF)](https://huggingface.co/cstr/crepe-GGUF)
- Muy lento en CPU: 0,4× tiempo real en un núcleo (benchmark lars76); 5,5 s para 5 s de audio (paper SwiftF0) — [pitch-benchmark](https://github.com/lars76/pitch-benchmark); [SwiftF0](https://arxiv.org/html/2508.18440v1)

**Basic Pitch**
- Diseñado para transcripción polifónica; rinde mal como tracker monofónico de F0 (HM 29,47 con ruido, RPA 22,87) — [SwiftF0](https://arxiv.org/html/2508.18440v1)

### Inferences
- Para LIVE: el coste de CPU de SwiftF0 (~180× RT en un núcleo, ~96k parámetros) es perfectamente asumible para 1 voz de entrada en un i5-11/Ryzen 5600/M1, **pero su latencia estructural (ventana 64 ms, streaming 176 ms) lo excluye como detector primario**. Podría reentrenarse una variante con ventana corta/causal (código de entrenamiento público, MIT) — tarea de I+D, no plug-and-play.
- PESTO es el único con diseño explícito de streaming causal; con refilling y buffers de 128 muestras el retardo teórico sería ~1,3 ms + τ, pero el refilling rellena el lado no causal con muestras repetidas, lo que previsiblemente degrada la precisión en graves: hay que medirlo. Licencia por confirmar antes de usar.
- Para HQ/STUDIO (offline o con latencia reportada grande): **SwiftF0 (MIT, ONNX listo)** es el candidato más práctico; RMVPE como referencia de calidad pero licencia ambigua y 13,6× RT; FCPE intermedio.
- ONNX Runtime en C++ dentro de un plugin JUCE es la vía de integración natural (todos los anteriores tienen ONNX oficial o de terceros).

### Gaps
- No hay mediciones de latencia de inferencia **por frame** en CPU (todas son RTF de fichero completo). Hay que medir en el PoC con frames individuales y un hilo.
- No se confirmaron: licencia de PESTO, licencia de Basic Pitch, licencia de los pesos de FCPE, precisión de modelos "tiny" de CREPE, DeepF0, ni modelos 2026 nuevos (las búsquedas no los devolvieron).
- No se encontraron benchmarks independientes (no del autor de SwiftF0) que repliquen el ranking.

---

## 3. Comportamiento en vibrato, portamento, consonantes, respiraciones, voz susurrada, notas débiles, ruido/bleed, errores de octava, desafinación; mitigaciones

### Takeaway
Los errores de octava son el problema dominante a baja latencia; las mitigaciones documentadas son voting entre detectores, histograma/peso de octava, umbral de confianza, Viterbi/HMM (pYIN) y mantener el pitch hasta silencio. Los modelos neuronales recientes reducen mucho los errores con ruido (OA de SwiftF0 93,52 vs Praat 56,55 a 10 dB).

### Cited Findings
- Octava difícil de evitar a baja latencia; propuestas: peso de octava a partir de un histograma de pitch, mantener la pista hasta silencio, **mediana de tres detectores (MPM, FFT peak-picking, BACF)**; capa probabilística tipo pYIN para estabilidad — [JUCE forum p.2](https://forum.juce.com/t/lowest-latency-real-time-pitch-detection/51741?page=2)
- El error de predicción de un tracker Kalman puede señalar pérdida de enganche (confianza) — [JUCE forum p.2](https://forum.juce.com/t/lowest-latency-real-time-pitch-detection/51741?page=2)
- Medido (10 dB SNR) métrica OA (penaliza errores de octava; mayor = mejor): SwiftF0 93,52; CREPE 91,66; pYIN 66,83; RAPT 60,65; Praat 56,55; SWIPE 47,71; YAAPT 36,54. RCA puede inflarse con predicciones de octava equivocada — [SwiftF0 arXiv](https://arxiv.org/html/2508.18440v1)
- Diferencia RPA–RCA pequeña en PESTO (97,7 vs 98,0 en MIR-1K) → pocos errores de octava — [PESTO arXiv](https://arxiv.org/html/2508.01488v2)
- SwiftF0 usa como voicing/confianza la masa de probabilidad local con umbral ~90 % — [SwiftF0 arXiv](https://arxiv.org/html/2508.18440v1)
- Consonantes sordas al inicio de palabra retrasan el inicio del pitch; vibrato y apoyaturas complican localizar límites de nota — [Robust Singing Voice Transcription Serves Synthesis, arXiv 2405.09940](https://arxiv.org/html/2405.09940v2)
- Onsets como "valles" del contorno de pitch que deben distinguirse de mínimos locales del vibrato (flamenco) — [arXiv 1510.04039](https://arxiv.org/pdf/1510.04039)
- Sugerencia (no probada) de separar transitorios con filtro de mediana antes de detectar — [JUCE forum p.2](https://forum.juce.com/t/lowest-latency-real-time-pitch-detection/51741?page=2)

### Inferences
- Pipeline LIVE propuesto para PoC: detector temporal rápido (MPM/YIN) → confianza (claridad NSDF / aperiodicidad YIN) → corrección de octava contra la nota previa y contra un segundo estimador (SHS espectral barato o red pequeña a ritmo más lento) → histéresis. Durante consonantes/respiraciones (baja confianza) **congelar la nota armónica** y atenuar las armonías en lugar de seguir un pitch basura.
- Bleed de monitores/instrumentos: los modelos entrenados con ruido (SwiftF0, RMVPE) son mucho más robustos que los clásicos; un "juez" neuronal lento puede validar decisiones del detector rápido.

### Gaps
- No se encontraron benchmarks específicos de voz susurrada/aireada ni de portamento para estos trackers.
- No se encontraron cifras de precisión con desafinación ligera (no aplica tanto a F0 sino a la cuantización: ver §4).

---

## 4. De F0 continuo a notas: onset/offset, cuantización a escala, vibrato, latencia de decisión

### Takeaway
La referencia clásica es pYIN + HMM de notas (Tony, 2015) con estados ataque/estable/silencio, que tiende a **sub-segmentar** notas consecutivas sin cambio de fonema. No se encontró ningún sistema publicado de "singing-to-notes" en tiempo real con latencia de decisión medida; habrá que diseñarlo (histéresis + mediana de pitch en cents + duración mínima).

### Cited Findings
- pYIN: la transcripción de notas es un post-proceso con Viterbi de un HMM sobre la pista de pitch; Tony (2015) añade un segundo HMM con estados ataque/estable/silencio por nota — [Li, Demirel, Proutskova, Dixon, NLP4MusA 2021](https://webspace.eecs.qmul.ac.uk/s.e.dixon/pub/2021/LiDemirelProutskovaDixon-NLP4MusA2021.pdf); [pyin en SoundSoftware](https://code.soundsoftware.ac.uk/projects/pyin)
- Tony sub-segmenta notas sucesivas separadas solo por cambios de pitch/amplitud (sin cambio de fonema); la segmentación de notas en voz es intrínsecamente ambigua (los humanos discrepan) — [Li et al. 2021](https://webspace.eecs.qmul.ac.uk/s.e.dixon/pub/2021/LiDemirelProutskovaDixon-NLP4MusA2021.pdf)
- Referencia Tony: Mauch et al., "Computer-aided Melody Note Transcription Using the Tony Software: Accuracy and Efficiency", TENOR 2015 — [ISMIR 2015 tutorial singing (Mauch)](https://www.ismir2015.uma.es/docs/ISMIR2015tutorial_Singing.pdf)
- Note tracking con HMM: Cheng, Dixon, Mauch, EUSIPCO 2015 — [PDF](https://webspace.eecs.qmul.ac.uk/s.e.dixon/pub/2015/ChengDixonMauch-EUSIPCO2015-NoteTracking.pdf)
- Enfoque con YIN + histéresis sobre la curva pitch-tiempo para separar regiones estables/no sonoras en transcripción monofónica — citado en [arXiv 2405.09940](https://arxiv.org/html/2405.09940v2)
- Un método monofónico que separa detección de onset y estimación de pitch con dos modelos pequeños, "adaptable fácilmente" a tiempo real (claim) — [arXiv 2203.09893](https://arxiv.org/pdf/2203.09893)
- Los onsets vocales son "borrosos"; se propone modelar cada nota como bounding box onset/offset — resultado de búsqueda sobre transcripción coral — [par.nsf.gov 10534053](https://par.nsf.gov//servlets/purl/10534053)
- Modelos note-level con información fonémica — [arXiv 2304.05917](https://ar5iv.labs.arxiv.org/html/2304.05917)

### Inferences
- Para VocalChief la "nota intencionada" debe calcularse sobre el pitch en cents promediado/mediana en una ventana que cubra al menos un ciclo de vibrato (vibrato típico ~5–7 Hz → ~150–200 ms; dato de conocimiento general, no verificado en esta sesión), con **histéresis** (p. ej. cambiar de nota solo si se supera ±50–70 cents respecto al centro de la nota actual durante N ms). Esto implica latencia de decisión de nota de decenas de ms, inevitable; por eso las armonías deben seguir el **pitch continuo** del lead (ratio de transposición = intervalo armónico decidido) y solo el *intervalo* cambia con la decisión de nota.
- La cuantización a escala/acorde (de la progresión o MIDI) reduce el problema: con la armonía definida por el acorde activo, un error de semitono del lead solo cambia el intervalo si cruza grados de escala.

### Gaps
- No se obtuvieron cifras de precisión de Tony (COnPOff, etc.) ni latencias de decisión de nota de sistemas en tiempo real.
- No se encontró un detector de notas cantadas en tiempo real open source con evaluación publicada.

---

## 5. Trucos de predicción/look-ahead y cómo lo resuelven los harmonizers comerciales

### Takeaway
Los vendedores no publican la latencia de detección de sus harmonizers. Lo único documentado es que productos de corrección en tiempo real tienen latencia de 0–4 ms variable con la nota (Waves Tune Real-Time) y declaran 0 de latencia al host, lo que sugiere procesamiento síncrono con el periodo y sin esperar a "confirmar" la nota.

### Cited Findings
- Waves Tune Real-Time: latencia real **0–4 ms dependiente de la frecuencia de la nota**, reporta 0 latencia al host; el revisor bajó el buffer a 64 muestras a 44,1 kHz; Auto-Tune Live también cumple tiempo real (sin cifras) — [Sound On Sound review](https://www.soundonsound.com/reviews/waves-tune-real-time)
- Antares declara 0,84 ms de latencia de plugin a 44,1 kHz para Auto-Tune Advanced (2026; claim del fabricante vía prensa) — [Magnetic Mag](https://magneticmag.com/2026/09/autotune-advanced-preserves-vibrato-under-pressure/)
- Harmony Engine Evo: solo "detección de pitch más rápida y precisa" sin cifras — [KVR Harmony Engine](https://www.kvraudio.com/product/harmony-engine-by-antares-audio-technologies)
- PESTO "buffer refilling": rellenar el lado no causal de la ventana con muestras recientes repetidas para reducir el retardo de w/2 a ~h/2 — [PESTO arXiv](https://arxiv.org/html/2508.01488v2)
- Detector muestra-a-muestra: emite estimación en cuanto tiene datos suficientes; latencia variable con el pitch — [JUCE forum p.2](https://forum.juce.com/t/lowest-latency-real-time-pitch-detection/51741?page=2)

### Inferences
- Una latencia de 0–4 ms con voz no puede incluir 2 periodos de análisis de notas graves; implica que el pitch-shift se aplica sobre el periodo ya detectado (PSOLA síncrona) mientras el análisis corre en paralelo, y que la decisión de nota se "pone al día" después (inferencia, no documentado). Para VocalChief: latencia de audio ≤10 ms (shifter) + latencia de decisión armónica mayor y aceptada (fundido suave de la armonía al inicio de cada frase/nota).
- Trucos aplicables: arrancar la armonía con la nota prevista por la progresión/MIDI (la jerarquía Manual > MIDI > Progresión > Auto ya da la nota objetivo antes de detectar), fade-in de 20–40 ms en los onsets, y ventana de análisis adaptada al último periodo.

### Gaps
- No hay documentación pública de TC-Helicon/Antares/Eventide sobre cómo gestionan el retardo de detección en harmonizers.

---

## 6. Librerías C++ utilizables y licencias

### Takeaway
Dado "uso interno cerrado" + "solo gratis/abierto", evitar GPL/AGPL (aubio, Essentia) salvo para prototipos de laboratorio; preferir MIT/BSD/Apache: LEAF (MIT, incluye SNAC/McLeod y BACF), Q de Cycfi (MIT, detector nuevo con onset), ONNX Runtime + pesos MIT (SwiftF0, CREPE).

### Cited Findings
- aubio: GNU GPL v3+, "no es MIT ni BSD"; para producto comercial contactar al autor; yinfft por defecto — [aubio.org](https://aubio.org/); [aubio about](https://aubio.readthedocs.io/en/latest/about.html)
- Essentia: AGPLv3 para uso no comercial, licencia comercial vía MTG-UPF; modelos preentrenados CC BY-NC-ND 4.0; algunos algoritmos dependen de librerías GPL/LGPL — [Essentia licensing](https://essentia.upf.edu/licensing_information.html)
- LEAF (C, MIT) incluye Helmholtz (SNAC/McLeod, de Katja Vetter) y Bitstream Autocorrelation, más modo combinado; procesa muestra a muestra — [JUCE forum p.2](https://forum.juce.com/t/lowest-latency-real-time-pitch-detection/51741?page=2)
- Cycfi Q (C++): el detector BACF ha sido retirado y sustituido por un algoritmo nuevo que incluye detección de onset; historial de mensajes contradictorios sobre BACF — [github.com/cycfi/q](https://github.com/cycfi/Q)
- Implementación independiente de BACF — [gcardi/PitchDetector](https://github.com/gcardi/PitchDetector/blob/main/README.md)
- SwiftF0: código y `model.onnx` MIT — [swift-f0](https://github.com/lars76/swift-f0)
- CREPE pesos MIT (marl/crepe), torchcrepe MIT — [crepe-GGUF](https://huggingface.co/cstr/crepe-GGUF)
- ONNX de FCPE y RMVPE (terceros) — [FCPE ONNX](https://huggingface.co/Scicom-intl/fcpe-onnx); [RMVPE ONNX](https://huggingface.co/Scicom-intl/rmvpe-onnx)
- pyin original (Vamp plugin C++, QMUL) — [code.soundsoftware.ac.uk/projects/pyin](https://code.soundsoftware.ac.uk/projects/pyin)

### Inferences
- Shortlist para PoC (Etapa 1):
  1. **MPM/NSDF propio en C++** (o adaptado de LEAF, MIT) con ventana adaptativa — detector LIVE primario.
  2. **YIN/yinfft propio** (algoritmo público; no usar código aubio si se quiere evitar GPL) — comparación.
  3. **BACF** (LEAF o Q, MIT) — voto barato anti-octava.
  4. **pYIN causal / HMM corto** como capa de estabilidad y notas (portar la lógica; el plugin Vamp original es GPL — verificar antes de copiar código).
  5. **SwiftF0 ONNX (MIT)** para HQ/STUDIO y como "juez" lento en LIVE; **PESTO streaming** como experimento si su licencia lo permite.
  6. RMVPE/FCPE solo como referencia de calidad offline (licencia/tamaño).
- Aunque el uso sea interno, el uso de GPL en un binario no distribuido no obliga a liberar código; pero si algún día se distribuye el plugin, GPL/AGPL obligaría. Recomendación conservadora: MIT/BSD/Apache desde el inicio.

### Gaps
- No se verificó la licencia exacta de LEAF ni de Cycfi Q directamente en sus repos (LEAF MIT según foro; Q MIT no confirmado en esta sesión).
- No se verificó la licencia del plugin Vamp pYIN (se cree GPL; sin fuente en esta sesión).
- Licencia de Basic Pitch (se cree Apache-2.0) no confirmada.
