# Generación vocal neuronal para armonías (VOICE CLONE / INDEPENDENT VOICE): viabilidad local en tiempo real (dic. 2026)

> Nota de método: la búsqueda se interrumpió una vez por límite de uso y se rehízo con unas 15 consultas o lecturas. Cada dato lleva su URL. "Medido" significa que la fuente da un número con hardware o condiciones concretas. "Afirmado" significa que es una declaración del autor o del fabricante sin medición publicada. Lo que no se pudo comprobar está en "Gaps".

## 1. Singing Voice Conversion (SVC) y VC en streaming: latencia y coste reales

### Takeaway
Ningún sistema SVC/VC neuronal documentado se acerca a ≤10 ms de latencia añadida. El mejor caso publicado en CPU está por debajo de 20 ms y es de habla a 16 kHz (LLVC). Los sistemas de canto de calidad funcionan a unos 90–430 ms en tiempo real con GPU (RVC, Seed-VC), o bien offline. La SVC neuronal solo es viable en el modo STUDIO/offline, o en un modo "live" con unos 100+ ms y GPU, que no cumple el objetivo.

### Cited Findings
- **LLVC (2023):** latencia por debajo de 20 ms a 16 kHz y unas 2,8x más rápido que tiempo real en una "consumer CPU" sin especificar. Es habla, no canto. El abstract no da el tamaño del modelo — [arXiv 2311.00873](https://arxiv.org/abs/2311.00873)
- **Seed-VC, modelo real-time `seed-uvit-tat-xlsr-tiny`:** 25M parámetros, 22 050 Hz, vocoder HIFT.
  - Medido en una RTX 3060 Laptop: block time 0,18 s, contexto izquierdo 2,5 s, unos 150 ms de inferencia por chunk y 430 ms de latencia total.
  - El README recomienda GPU y exige que el tiempo de inferencia sea menor que el block time.
  - Las cifras de retardo del propio README son incoherentes: dice unos 300 ms de algoritmo más 100 ms de dispositivo, pero su fórmula da unos 380 ms.
  - — [README Seed-VC](https://raw.githubusercontent.com/Plachtaa/seed-vc/main/README.md); [PyPI seed-vc](https://pypi.org/project/seed-vc/)
- **Seed-VC, modelo de canto `seed-uvit-whisper-base`:** 200M parámetros, 44,1 kHz, BigVGAN, con `--f0-condition` para canto y `--semi-tone-shift` para transponer. Es zero-shot con una referencia de 1–30 s, y el README lo destina a uso offline, no a tiempo real — [README Seed-VC](https://raw.githubusercontent.com/Plachtaa/seed-vc/main/README.md)
- **Seed-VC V2 (`hubert-bsqvae-small`):** 67M (CFM) + 90M (AR) parámetros. Según el README es el mejor para suprimir los rasgos del hablante fuente. La evaluación y el paper de V2 seguían "pendientes" en el TODO del repo — [README Seed-VC](https://raw.githubusercontent.com/Plachtaa/seed-vc/main/README.md)
- **RVC WebUI:** declara unos 170 ms de latencia extremo a extremo en tiempo real, y unos 90 ms con entrada y salida ASIO, "dependiendo del hardware". Recomienda al menos 10 min de voz limpia para entrenar. Usa RMVPE como extractor de F0, y en Windows con AMD o Intel va por DirectML con `rmvpe.onnx` — [RVC README (en)](https://raw.githubusercontent.com/RVC-Project/Retrieval-based-Voice-Conversion-WebUI/main/docs/en/README.en.md)
- **DDSP-SVC:**
  - Arquitectura: DDSP (armónicos + ruido) mejorado con rectified flow (antes con shallow diffusion), encoder ContentVec/HubertSoft, vocoder NSF-HiFiGAN y F0 con RMVPE.
  - El tiempo real usa ventana deslizante, crossfade y SOLA.
  - Afirma un consumo en tiempo real "significativamente menor" que so-vits-svc y "probablemente algo mayor" que RVC, pero no publica cifras de latencia.
  - Requiere entrenamiento por cantante, con unos 1000 clips de al menos 2 s. Licencia MIT.
  - — [GitHub DDSP-SVC](https://github.com/yxlllc/DDSP-SVC)
- **LHQ-SVC (2024):** 67,89 MB (unos 53 MB la versión móvil). Medido en un i7-11370H: RTF ≈ 0,052 en la versión optimizada (11 s para 210 s de audio). Las cifras de GPU del paper son internamente incoherentes. No da latencia de streaming y el texto no enlaza código. Dice superar a RVC y SoVITS en PESQ y N-MOS (4,02) — [HF papers 2409.08583](https://huggingface.co/papers/2409.08583)
- **Conan (2025):** VC zero-shot por chunks con Emformer, latencia de hasta 37 ms en una GPU A100. **SynthVC (2025):** VC en streaming extremo a extremo con 77,1 ms. Ambos son de habla — [arXiv 2507.14534](https://arxiv.org/html/2507.14534v2); [arXiv 2510.09245](https://arxiv.org/abs/2510.09245v1)
- **StreamVC (Google, 2024):** VC de baja latencia "incluso en plataforma móvil". Usa F0 "whitened" para la estabilidad de pitch sin filtrar el timbre de la fuente. El abstract no da cifras ni repositorio — [arXiv 2401.03078](https://arxiv.org/abs/2401.03078)
- **Otros trabajos de 2026 sobre VC zero-shot en streaming (MeanVC 2, X-VC):** existen. La búsqueda no encontró ningún paper de 2025 específico de SVC (canto) en streaming — [arXiv 2606.09050](https://arxiv.org/html/2606.09050v1); [arXiv 2604.12456](https://arxiv.org/html/2604.12456v2)
- **CSSinger:** síntesis de canto (SVS, desde partitura) en streaming por chunks, no conversión — [arXiv 2412.08918](https://arxiv.org/html/2412.08918v2)

### Inferences
- La latencia de la SVC en streaming está dominada por el block size más el contexto derecho más el crossfade/SOLA, no solo por la inferencia. Incluso los mejores diseños de habla quedan en 20–80 ms. Llegar a ≤10 ms exigiría modelos causales con frames de 2–5 ms, que no existen documentados para canto a 44,1/48 kHz.
- Con 4 voces, el coste se multiplica por cerca de 4 si cada voz es una conversión independiente. Los RTF de CPU del orden de 0,05 (LHQ-SVC, offline) permitirían 4 voces offline en CPU de gama media. En streaming, el overhead por chunk y el contexto hacen poco probable que se cumpla sin GPU.
- **Recomendación para VocalChief:** en LIVE, usar DSP clásico (PSOLA/fase-vocoder con preservación de formantes), y dejar la SVC neuronal para STUDIO/offline (render). Es coherente con el mercado: el modo Tracking de Neural DSP Mantra baja a 3 ms usando "algoritmos más ligeros" (ver sección 5).

### Gaps
- No hay cifras medidas de RVC o DDSP-SVC en CPU de gama media (i5-11xxx, Ryzen 5 5600, M1) con 4 instancias simultáneas.
- No se encontró ningún paper de SVC de canto en streaming con latencia por debajo de 50 ms medida.
- No se pudo comprobar el estado y la licencia actuales de so-vits-svc, Diff-SVC, FreeVC, kNN-VC ni SoulX-Singer/SoulX-VC (no se consultaron sus repos en esta sesión). Por conocimiento previo no verificado aquí: so-vits-svc fue archivado y su licencia sería AGPL/BSD según la versión. Hay que verificarlo.

## 2. Vocoders neuronales para resíntesis con F0 (VOICE CLONE = mismo cantante a otra altura)

### Takeaway
La vía técnicamente más prometedora para VOICE CLONE es analizar la voz lead (mel/features más F0) y resintetizarla con un vocoder condicionado por F0 (NSF-HiFiGAN o DDSP) con la F0 desplazada. Conserva la identidad porque el timbre viene del propio mel, sin entrenar. No se encontraron mediciones públicas de latencia y CPU para este uso concreto. La familia DDSP es la única con perfil claro de bajo coste en CPU. El NSF-HiFiGAN comunitario (openvpi) es AGPL-3.0.

### Cited Findings
- DDSP-SVC usa NSF-HiFiGAN como vocoder y DDSP (síntesis armónica + ruido diferenciable) como base. El DDSP "en bruto no suena muy bien" y necesita un enhancer (diffusion o rectified flow) — [GitHub DDSP-SVC](https://github.com/yxlllc/DDSP-SVC)
- El repo de vocoders comunitarios de DiffSinger (openvpi/vocoders), de donde suele venir el NSF-HiFiGAN de canto, está bajo **AGPL-3.0**. La página no aclara si la licencia cubre también los pesos — [GitHub openvpi/vocoders](https://github.com/openvpi/vocoders)
- Seed-VC usa BigVGAN (modelos offline) y HIFT (modelo real-time de 25M) como vocoders, y ofrece transposición en semitonos para canto — [README Seed-VC](https://raw.githubusercontent.com/Plachtaa/seed-vc/main/README.md)
- **RAVE:** genera audio a 48 kHz unas 20x más rápido que tiempo real en una CPU de portátil (985 kHz de síntesis en CPU con descomposición multibanda). Sin embargo, "suelen sufrir alta latencia", y por eso se propuso BRAVE, de baja latencia, con mejor seguimiento de pitch y loudness, publicado como plugin de prueba de concepto — [arXiv 2111.05011](https://arxiv.org/pdf/2111.05011); [arXiv 2503.11562](https://arxiv.org/html/2503.11562v2)
- El paper de BRAVE señala que la práctica habitual en plugins neuronales es reportar la latencia al DAW para compensarla, lo que es "incompatible" con el uso en directo — [arXiv 2503.11562](https://arxiv.org/html/2503.11562v2)
- nn~ (Max/PD) requiere el modo streaming de RAVE para evitar clics. Neutone SDK envuelve modelos PyTorch como plugins en tiempo real y offline — [PyPI acids-rave](https://pypi.org/project/acids-rave/2.2.0/)

### Inferences
- **VOICE CLONE en STUDIO:** pipeline de mel de la lead + F0 objetivo (de la nota de armonía) hacia NSF-HiFiGAN o DDSP más enhancer. Es zero-shot respecto al timbre porque reutiliza la envolvente del propio cantante. Con desplazamientos grandes (más de ±5 semitonos), la envolvente espectral fija en el mel puede sonar a "formante preservado pero artificial". Desplazar o reescalar el mel según el intervalo es una opción de diseño que habría que validar con datasets abiertos.
- **VOICE CLONE en LIVE:** un sintetizador DDSP armónico + ruido sin enhancer neuronal (o con una red muy pequeña vía RTNeural) es la única opción neuronal plausible por debajo de 10 ms. En la práctica es casi un vocoder clásico de fuente-filtro. La mejora sobre un PSOLA con formantes no está demostrada.
- Para un producto cerrado, la AGPL de openvpi/vocoders es incompatible con la distribución sin liberar el código. Para uso interno no hay problema inmediato, pero conviene entrenar un vocoder propio (HiFi-GAN/Vocos con licencia permisiva) sobre datasets abiertos con licencia compatible.

### Gaps
- No se obtuvieron cifras de CPU ni latencia de HiFi-GAN, NSF-HiFiGAN, BigVGAN, Vocos o RefineGAN en streaming por frames, ni las licencias exactas de BigVGAN y Vocos (no consultadas en esta sesión).
- No se encontró literatura sobre "neural formant-preserving pitch shift" como término establecido. Quedaría como línea propia de I+D.

## 3. Zero-shot frente a entrenamiento por cantante; timbres de INDEPENDENT VOICE

### Takeaway
- **VOICE CLONE:** puede funcionar sin entrenar (con resíntesis por vocoder, o con Seed-VC usando la propia lead como referencia). RVC y DDSP-SVC sí requieren entrenar por cantante, con 10 min o unos 1000 clips.
- **INDEPENDENT VOICE:** necesita voces objetivo preentrenadas o referencias. Los modelos zero-shot (Seed-VC) aceptan una referencia de 1–30 s, pero el problema real es el derecho sobre esas voces de referencia: deben ser de datasets con licencia que permita el uso, o licenciadas a cantantes, como hace Kits.ai.

### Cited Findings
- Seed-VC clona una voz "sin entrenamiento" a partir de 1–30 s de referencia. El fine-tuning opcional necesita al menos 100 pasos (unos 2 min en una T4) — [README Seed-VC](https://raw.githubusercontent.com/Plachtaa/seed-vc/main/README.md)
- El modo `--anonymization-only` de Seed-VC V2 convierte a una "voz media" sin referencia. Es un posible mecanismo para "otra voz" genérica — [README Seed-VC](https://raw.githubusercontent.com/Plachtaa/seed-vc/main/README.md)
- El preentrenamiento base de RVC usa unas 50 h de VCTK. Recomienda al menos 10 min por voz objetivo. No declara la licencia de los pesos preentrenados — [RVC README](https://raw.githubusercontent.com/RVC-Project/Retrieval-based-Voice-Conversion-WebUI/main/docs/en/README.en.md)
- DDSP-SVC: unos 1000 clips de al menos 2 s por cantante, con soporte multi-hablante — [GitHub DDSP-SVC](https://github.com/yxlllc/DDSP-SVC)
- Kits.ai afirma voces "fully licensed and cleared" y modelos licenciados directamente con artistas. Su página del Harmony Generator habla de voces "royalty-free" y cita bibliotecas de 75+ o 150+ voces según la página (discrepancia). Es marketing — [Kits Harmony Generator](https://www.kits.ai/tools/harmony-generator); [Kits blog choir](https://www.kits.ai/blog/ai-choir-generator-build-rich-vocal-harmonies-with-ai)
- Las voces de Synthesizer V son licencias oficiales de cantantes profesionales — [resumen Slashdot](https://slashdot.org/software/p/Dreamtonics-Synthesizer-V/)

### Inferences
- **INDEPENDENT VOICE** requiere, para VocalChief, un pequeño banco de 4–8 timbres objetivo procedentes de datasets abiertos de canto con licencia que permita derivados. El timbre se aplicaría con SVC zero-shot (en STUDIO) o con modelos entrenados por voz. Para uso interno el riesgo legal es bajo. Para un producto comercial hacen falta voces con consentimiento explícito.
- Una alternativa "pobre" en LIVE es INDEPENDENT VOICE por DSP: desplazamiento de formantes, variación de vibrato y timing, y cambio de "género" del formante. Es lo que hacen los armonizadores clásicos.

### Gaps
- No se verificaron licencias concretas de datasets de canto abiertos (p. ej. OpenSinger, M4Singer, Opencpop, NUS-48E, VocalSet). Deberían cubrirlo otros investigadores o una consulta posterior.
- No se verificaron las licencias de ContentVec/HuBERT/Whisper usados como encoders.

## 4. Runtimes de inferencia para plugins y seguridad en tiempo real

### Takeaway
No hay un runtime "seguro" por defecto. ONNX Runtime es el más rápido para modelos sin estado y LibTorch para modelos con estado, pero todos presentan violaciones de tiempo real en el hilo de audio. La práctica recomendada (anira) es inferir en un thread pool estático desacoplado del callback, con gestión de latencia. RTNeural es la opción realmente real-time-safe, pero solo para redes pequeñas (MLP/GRU/LSTM/conv), no para SVC grande.

### Cited Findings
- **anira:** librería C++ open source y multiplataforma que soporta ONNX Runtime, LibTorch y TFLite. Ejecuta la inferencia en un pool estático separado del audio callback, con gestión de latencia y benchmarking. Resultados:
  - Para modelos sin estado, ONNX Runtime es el más rápido.
  - Para modelos con estado, LibTorch es el más rápido.
  - Todos los motores tienen violaciones de tiempo real, y las primeras inferencias son más lentas.
  - — [arXiv 2506.12665](https://arxiv.org/abs/2506.12665); repo [anira-project/anira](https://github.com/anira-project/anira)
- **RTNeural:** librería C++ diseñada para tiempo real duro. La API en tiempo de ejecución preasigna memoria al configurar — [RTNeural CCRMA](https://ccrma.stanford.edu/~jatin/rtneural); [arXiv 2106.03037](https://arxiv.org/pdf/2106.03037.pdf)
- Un paper de 2026 (DAFx26) afirma que motores generales como ONNX llevan thread pools incontrolables y pueden asignar memoria durante el forward. Es una afirmación del autor, no una medición independiente — [DAFx26 paper 16](https://www.dafx.de/paper-archive/2026/papers/DAFx26_paper_16.pdf)
- **DAFx 2026, "Real-Time Neural Audio on Apple Silicon":** compara BNNSGraph, RTNeural, LibTorch, ONNX Runtime y anira bajo carga realista de DAW. No se pudieron leer sus números porque la página dio timeout — [DAFx archive](https://dafx.de/paper-archive/details/rBxXewYH3YxRTiGXqSabwQ)
- En Windows, RVC usa DirectML para AMD e Intel con modelos ONNX (`rmvpe.onnx`) — [RVC README](https://raw.githubusercontent.com/RVC-Project/Retrieval-based-Voice-Conversion-WebUI/main/docs/en/README.en.md)

### Inferences
- **Arquitectura recomendada:**
  - DSP en LIVE dentro del hilo de audio.
  - Motor neuronal STUDIO vía anira u ONNX Runtime en hilos dedicados con latencia reportada al DAW, o render offline.
  - En Mac, considerar CoreML/BNNSGraph tras leer el paper DAFx26.
  - En Windows, ONNX Runtime con CPU EP por defecto y DirectML opcional, ya que la GPU no está garantizada.
- RTNeural solo encaja si se diseña una red pequeña propia (p. ej. un post-filtro neuronal sobre la síntesis DSP).

### Gaps
- No se obtuvieron cifras del paper DAFx26 de Apple Silicon (timeout) ni de la latencia de CoreML/DirectML/TFLite en plugins.
- No se verificó la licencia de anira (el repo no se consultó). RTNeural es BSD-3 según conocimiento previo no verificado aquí.

## 5. Productos y evidencia de armonías/backing vocals neuronales (2024–2026)

### Takeaway
Los productos de armonía en tiempo real que sí se documentan (Antares Harmony Engine, Neural DSP Mantra) no se describen como neuronales en la síntesis. Las voces se generan por desplazamiento de pitch con intervalos de escala o MIDI. Los productos "AI harmony" con voces distintas (Kits.ai, SoundID VoiceAI) funcionan offline, en la nube o como render, no en directo. La división LIVE = DSP / STUDIO = neuronal coincide con el estado del mercado.

### Cited Findings
- **Neural DSP Mantra (review SOS, nov. 2025):**
  - Hasta 8 voces, por intervalos de escala o MIDI.
  - Mixing mode con 56 ms medidos en Cubase. Tracking mode con un mínimo de 3 ms "desactivando funciones y usando algoritmos más ligeros", y unos 13 ms con Tune activo.
  - Según el revisor, las armonías tienen artefactos "sintéticos" solo audibles en solo.
  - El review no describe el motor de armonías como neuronal.
  - — [Sound On Sound: Neural DSP Mantra](https://www.soundonsound.com/reviews/neural-dsp-mantra)
- **Antares Harmony Engine:** plugin de armonía en tiempo real que genera arreglos desde una voz monofónica (marketing del fabricante) — [Antares Harmony Engine](https://www.antarestech.com/products/creative-vocal-effects/harmony-engine)
- **Kits.ai Harmony Generator:** se sube la voz, se elige tonalidad, modelos de voz y pitch, y genera hasta 4 armonías con stems individuales. Funciona en la nube/web, por subida de archivo — [Kits help](https://help.kits.ai/hc/en-us/articles/33741478546195-How-do-I-use-the-Harmony-Generator); [Kits blog](https://kits.ai/blog/kits-ai-harmony-generator)
- **SoundID VoiceAI (Sonarworks):** procesamiento local con licencia perpetua o en la nube con pago por uso, más una biblioteca de presets vocales. El blog no da detalles técnicos y otra página de Sonarworks indica que no es un procesador en tiempo real (fuente de marketing) — [Sonarworks blog](https://www.sonarworks.com/blog/learn/how-do-ai-powered-backing-vocals-work)
- **Dreamtonics Vocoflex:** "voice morphing" en tiempo real. Según su FAQ funciona totalmente offline en CPU (solo necesita conexión para la licencia), conserva la pronunciación, el ritmo y la entonación del cantante, y no está pensado para entradas con distorsión, coro o música de fondo. La disponibilidad pública no está clara. No se obtuvo cifra de latencia (la página dio 403) — [resumen de búsqueda / Dreamtonics](https://dreamtonics.com/?p=1409); [anuncio Vocoflex](https://dreamtonics.com/?p=1379)
- **ACE Studio 2:** render en la nube, más un modo local "Turbo" en equipos con CPU o GPU adecuadas (SOS, mar. 2026). Es síntesis desde partitura, no conversión de la voz de entrada — [Sound On Sound: ACE Studio 2](https://www.soundonsound.com/reviews/ace-studio-2)

### Inferences
- Vocoflex es la prueba más cercana de que un morphing neuronal de timbre en CPU local y en tiempo real es comercialmente factible. Sin cifras de latencia ni de CPU no se puede saber si cumpliría ≤10 ms con 4 voces. Probablemente no: los productos neuronales tienden a decenas de ms.
- Que Mantra (de una empresa con experiencia en ML) use algoritmos "más ligeros" para llegar a 3 ms en tracking refuerza la idea de que el directo por debajo de 10 ms es territorio DSP.

### Gaps
- No hay documentación técnica de iZotope, Antares ni Synplant/Vochlea sobre inferencia neuronal en tiempo real para voz. No se consultaron en esta sesión.
- No se consultaron NAM (Neural Amp Modeler) ni sus cifras, como ejemplo de red pequeña en tiempo real dentro de un plugin.

## 6. Licencias (modelos y datos)

### Takeaway
Hay licencias mixtas: MIT en DDSP-SVC y AGPL-3.0 en los vocoders comunitarios de openvpi. La licencia de RVC y Seed-VC no se pudo confirmar en las páginas leídas, y los pesos preentrenados a menudo no tienen licencia explícita. Para uso interno es asumible. Para comercializar habría que reentrenar sobre datos con licencia clara y evitar AGPL.

### Cited Findings
- DDSP-SVC: licencia MIT — [GitHub DDSP-SVC](https://github.com/yxlllc/DDSP-SVC)
- openvpi/vocoders: AGPL-3.0, sin aclarar el alcance sobre los pesos — [GitHub openvpi/vocoders](https://github.com/openvpi/vocoders)
- RVC: el README remite a un archivo LICENSE sin nombrarla. El preentrenamiento usa VCTK y anuncia "datasets de canciones licenciados" futuros — [RVC README](https://raw.githubusercontent.com/RVC-Project/Retrieval-based-Voice-Conversion-WebUI/main/docs/en/README.en.md)
- Seed-VC: el README leído no declara licencia — [README Seed-VC](https://raw.githubusercontent.com/Plachtaa/seed-vc/main/README.md)
- Varios papers de VC de 2026 se publican con CC BY-NC-SA 4.0, que impide el uso comercial del texto y los materiales del paper — [arXiv 2606.09050](https://arxiv.org/html/2606.09050v1)
- Kits.ai basa su argumento comercial en voces licenciadas por artistas, lo que indica que el mercado trata el derecho de voz como un requisito — [Kits Harmony Generator](https://www.kits.ai/tools/harmony-generator)

### Inferences
- Si VocalChief llega a comercializarse: evitar dependencias AGPL en el binario, verificar la licencia de los pesos (no solo del código) y la de los datasets de entrenamiento (VCTK es CC BY 4.0 según conocimiento previo no verificado aquí), y usar voces objetivo con consentimiento.

### Gaps
- Las licencias concretas de RVC (código y pesos), Seed-VC, so-vits-svc, BigVGAN (NVIDIA), Vocos, ContentVec, RMVPE y los datasets de canto abiertos no se verificaron en esta sesión.

---

## Respuesta resumida: qué funciona en LIVE y qué en STUDIO (dic. 2026)

| Enfoque | LIVE (≤10 ms, CPU, 4 voces) | STUDIO / offline |
|---|---|---|
| DSP (PSOLA/fase-vocoder + formantes) | **Sí**: es lo que usan Mantra (3 ms) y Harmony Engine | Sí |
| Resíntesis por vocoder con F0 (NSF-HiFiGAN/DDSP), VOICE CLONE zero-shot | Improbable (sin cifras publicadas por debajo de 10 ms); DDSP puro + red pequeña (RTNeural) como I+D | **Sí, prometedor** (la licencia del vocoder es a vigilar) |
| SVC zero-shot (Seed-VC), INDEPENDENT VOICE | No (unos 430 ms en GPU) | **Sí** (modelo de canto de 200M, 44,1 kHz; GPU recomendada, CPU lento) |
| SVC entrenado (RVC/DDSP-SVC) | No (90–170 ms con GPU/ASIO) | Sí, pero requiere entrenar por voz |
| VC de habla en CPU (LLVC) | Más cerca (por debajo de 20 ms), pero a 16 kHz y de habla, no válido para canto | — |

Todas las cifras proceden de las fuentes citadas arriba. Las celdas "Improbable/No" son inferencias basadas en esas cifras.
