# VocalChief es viable: DSP en directo, IA en estudio

*Informe de la Etapa 1 (investigación) · 20 de diciembre de 2026 · Síntesis de ocho cuadernos de notas de investigación en `research_notes/VocalChief investigación Etapa 1/`*

VocalChief se puede construir hoy con tecnología gratuita y abierta, pero solo si se separan con claridad dos productos dentro de uno. El modo **LIVE** debe ser un armonizador **DSP clásico**: un detector de F0 temporal (MPM/YIN) y un **PSOLA propio con análisis compartido** para las 4 voces. Ninguna librería abierta de phase vocoder ni ningún sistema neuronal de conversión de voz publicado baja de 10 ms con calidad, y el mejor caso neuronal de canto documentado ronda los **90–430 ms** con GPU ([README RVC](https://raw.githubusercontent.com/RVC-Project/Retrieval-based-Voice-Conversion-WebUI/main/docs/en/README.en.md); [README Seed-VC](https://raw.githubusercontent.com/Plachtaa/seed-vc/main/README.md)). El modo **STUDIO** es donde caben las funciones avanzadas: phase vocoder con formantes (Signalsmith Stretch, MIT), resíntesis WORLD y, sobre todo, **VOICE CLONE e INDEPENDENT VOICE neuronales**, que hoy solo son realistas offline o con latencia grande compensada por el DAW. La física impone un límite que obliga a revisar la decisión D-007: detectar el pitch de una voz grave necesita unos dos periodos de señal, es decir, **~24 ms para un E2 a 48 kHz**. Por tanto, el objetivo de ≤10 ms solo se cumple "gratis" en voces agudas y exige un diseño de latencia variable o predictiva para las graves. El valor diferencial del producto no está en el procesado de audio, que el mercado ya resuelve, sino en el **motor de armonización simbólico**: fusionar MIDI, progresión y escucha con jerarquía, ofrecer **4 alternativas por acorde con voice leading explícito** y entregar **stems por voz en tiempo real**. Ningún competidor revisado combina esas tres cosas, y todo ello es barato en CPU. Los mayores riesgos no son algorítmicos: el enrutado de MIDI y de multi-salida a un *efecto* varía mucho entre DAW, el reconocimiento de acordes a partir de la voz sola acierta poco y casi todos los datasets y pesos útiles tienen licencias no comerciales.

> **Convención de evidencia.** Se mantiene la distinción de las notas: **[Medido]** = cifra publicada con hardware o condiciones concretas; **[Fabricante]** = afirmación del autor o vendedor sin medición independiente; **[Foro]** = testimonio en foro o lista de correo; **[Inferencia]** = razonamiento propio de los investigadores o de este informe, pendiente de validar en la Etapa 4; **[No verificado]** = conocimiento previo no confirmado con fuente en esta etapa.

---

## Diez milisegundos no alcanzan para oír una voz grave

El requisito más duro del producto choca con una restricción física, no tecnológica. Los detectores de pitch de dominio temporal (autocorrelación, YIN, MPM/NSDF, BACF) necesitan ver **unos dos periodos de la nota más grave** para estimarla. Para detectar ~50 Hz se cita un historial de ~40 ms ([Wikipedia: Pitch detection algorithm](https://wikipedia.com/wiki/Pitch_tracker); [tesis de McLeod](https://www.cs.otago.ac.nz/graphics/Geoff/tartini/papers/Philip_McLeod_PhD.pdf)). Los desarrolladores del foro JUCE añaden un matiz importante: un detector muestra a muestra tiene una **latencia variable que depende del pitch de entrada**, y "las muestras necesarias para detectar no deben confundirse con la latencia" [Foro] ([JUCE forum p.2](https://forum.juce.com/t/lowest-latency-real-time-pitch-detection/51741?page=2)). El pitch-shifter PSOLA hereda la misma regla. Un desarrollador estima **~27,3 ms para un D2** y **~7,7 ms para una soprano con mínimo C4** a 44,1 kHz [Foro] ([JUCE forum, pitch-shifting de baja latencia](https://forum.juce.com/t/looking-for-a-timestretching-pitchshifting-library-that-has-very-low-latency/45404)).

Si se traslada a la referencia del proyecto (48 kHz; 10 ms = 480 muestras) [Inferencia], un bajo con mínimo E2 (82,4 Hz) necesita ~24 ms, un barítono con mínimo A2 (110 Hz) ~18 ms, una voz femenina con mínimo G3 (196 Hz) ~10 ms y una soprano con C4 ~7,6 ms. **El presupuesto de ≤10 ms no se cumple con análisis "completo" para voces masculinas.** El mercado confirma el patrón. Waves Tune Real-Time trabaja con una latencia real de **0–4 ms que depende de la frecuencia de la nota** y declara 0 al host [Medido por la revista] ([Sound On Sound](https://www.soundonsound.com/reviews/waves-tune-real-time)). Neural DSP Mantra llega a **3 ms en su modo Tracking** "desactivando funciones y usando algoritmos más ligeros", y a **56 ms en su modo Mixing** [Medido por la revista en Cubase] ([Sound On Sound: Mantra](https://www.soundonsound.com/reviews/neural-dsp-mantra)). La lectura razonable [Inferencia] es que los productos de directo desplazan el periodo ya detectado de forma síncrona (PSOLA) mientras el análisis sigue en paralelo, y que la decisión de *qué nota* cantar se pone al día después.

De ahí sale la idea arquitectónica más importante del informe: **separar la latencia de audio de la latencia de decisión armónica**. Las armonías deben seguir la **F0 continua** de la lead, aplicando un ratio de transposición igual al intervalo decidido. Lo único que cambia con retardo es el *intervalo*, cuando el motor confirma una nota nueva o un acorde nuevo. Para decidir la "nota intencionada" hace falta histéresis (por ejemplo, cambiar solo si el pitch supera ±50–70 cents durante N ms) y una ventana que cubra un ciclo de vibrato. Esa ventana añade **decenas o cientos de ms de decisión**, pero ni un milisegundo de audio [Inferencia]. La jerarquía Manual > MIDI > Progresión > Auto ya ayuda en este punto: cuando hay MIDI o progresión, la nota objetivo se conoce *antes* de detectarla.

### Los detectores neuronales ganan en precisión y pierden en latencia

Los benchmarks de 2025 son claros en precisión robusta. En el Pitch Benchmark v2.1 (F1@50 cents, 10 corpus × 8 condiciones degradadas), **SwiftF0 0,781 (179,6× tiempo real en un núcleo)** y **RMVPE 0,768 (13,6×)** empatan estadísticamente. Les siguen FCPE 0,728, CREPE 0,689 (0,4×) y PESTO 0,680. Entre los clásicos, SHS 0,657 (1080×) y Praat 0,651 (525×) superan a pYIN 0,506 [Medido, aunque el benchmark lo mantiene el autor de SwiftF0] ([lars76/pitch-benchmark](https://github.com/lars76/pitch-benchmark)). Con ruido a 10 dB SNR, la métrica OA, que penaliza los errores de octava, da **SwiftF0 93,52 frente a pYIN 66,83 y Praat 56,55** [Medido] ([SwiftF0, arXiv 2508.18440](https://arxiv.org/html/2508.18440v1)). El problema es estructural. SwiftF0 usa una ventana de 64 ms y su modo streaming necesita **176 ms de lookahead** [Fabricante] ([swift-f0](https://github.com/lars76/swift-f0)). PESTO, el único modelo diseñado para streaming, declara **~70 ms de retardo teórico** a 48 kHz con la configuración por defecto, reducible a ~h/2 con "buffer refilling". Ese refilling rellena el lado no causal con muestras repetidas, y la precisión resultante en graves no está medida ([PESTO, arXiv 2508.01488](https://arxiv.org/html/2508.01488v2)). Conclusión: en LIVE la red neuronal sirve como **"juez" lento anti-octava** que corre en paralelo, no como detector primario. En STUDIO, SwiftF0 (MIT, ONNX listo) es el candidato más práctico.

---

## PSOLA propio para LIVE; phase vocoder y vocoders para STUDIO

Ninguna librería abierta de pitch-shifting por STFT cumple ≤10 ms con buena calidad vocal. La guía de integración de **Rubber Band** publica sus retardos de inicio: **R2 Short = 512 muestras (~10,7 ms a 48 kHz)**, R3 Short = 1280 (~26,7 ms) y R3 Default = 2048 (~42,7 ms). Además, subir por encima de 48 kHz no mejora el retardo ([Rubber Band integration guide](https://breakfastquay.com/rubberband/integration.html)). Solo el motor R2, el de menor calidad, roza el objetivo, y la librería es **GPL o comercial de pago** ([licencia Rubber Band](https://breakfastquay.com/rubberband/license.html)). El autor de **Bungee** (MPL-2.0) declara **~40 ms entrada-salida** [Foro/Fabricante] ([JUCE forum](https://forum.juce.com/t/looking-for-a-timestretching-pitchshifting-library-that-has-very-low-latency/45404)). **SoundTouch** (LGPL) llega a ~100 ms y no documenta preservación de formantes ([surina.net](https://www.surina.net/soundtouch/)). **Signalsmith Stretch** (MIT, header-only) preserva formantes con `setFormantFactor()` y expone `inputLatency()`/`outputLatency()`, pero no publica cifras. Su propio autor reconoce que su corrección de formantes es "menos nítida" que la de métodos monofónicos tipo PSOLA ([signalsmith-stretch](https://github.com/Signalsmith-Audio/signalsmith-stretch)).

Por eso el modo LIVE apunta a un **TD-PSOLA propio**. Preserva formantes de forma intrínseca, y la literatura de patentes lo describe precisamente como la técnica de remuestreo vocal que mantiene los formantes ([USPTO 8168877](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/8168877)). Su coste es mínimo porque **un único análisis de pitch y de marcas (GCI) puede alimentar a 4 resintetizadores**, idea que también se propone en el foro JUCE. Al armonizar no se cambia la duración, lo que simplifica el algoritmo [Inferencia]. El compromiso es explícito: menos latencia en PSOLA suele implicar formantes más distorsionados [Foro]. Hay además un rango de calidad que las notas sitúan en torno a **±5–7 semitonos**, con degradación cerca de la octava, pero ese dato es [No verificado] y debe medirse. Las quejas de usuarios de la competencia van en la misma dirección: las quintas superiores suenan "robóticas" en Waves Harmony ([Apple Discussions](https://discussions.apple.com/thread/255897655)) y las armonías de Cubase suenan "sintéticas" en saltos grandes ([Steinberg forum](https://forums.steinberg.net/t/cubases-feature-of-making-harmonies-doesnt-sound-good/742216)).

Para STUDIO la caja de herramientas es más rica. El **phase vocoder con phase locking** de Laroche y Dolson (1999) es la base de las librerías modernas. Elimina gran parte de la "phasiness" causada por la pérdida de coherencia vertical de fase ([Laroche & Dolson 1999](https://www.ee.columbia.edu/~dpwe/papers/LaroD99-pvoc.pdf); [Laroche & Dolson 1997](https://www.ee.columbia.edu/~dpwe/papers/LaroD97-phasiness.pdf)), y Röbel resolvió su punto débil en los ataques ([arXiv 2202.07382](https://ar5iv.arxiv.org/html/2202.07382)). Los mismos autores describen un "harmonizing" espectral: copiar cada pico a varias frecuencias. Eso sugiere una **STFT compartida con N síntesis** para abaratar las 4 voces ([Wikipedia: Phase vocoder](https://en.wikipedia.org/wiki/Phase_vocoder)). **WORLD** (Morise) separa F0, envolvente (CheapTrick) y aperiodicidad (D4C), y sintetiza con **RTF < 0,1 en un portátil sin GPU** [Medido, throughput, no latencia] ([APSIPA 2020](https://webdev.apsipa.org/proceedings/2020/pdfs/0000821.pdf); [IEICE 2016](https://www.jstage.jst.go.jp/article/transinf/E99.D/7/E99.D_2015EDP7457/_article)). Es un candidato ideal para el render offline con control fino por voz de formantes, *breathiness* y vibrato, aunque fue diseñado para habla y su robustez en canto está por validar.

### La naturalidad del coro se puede parametrizar con datos

La humanización tiene base cuantitativa. Los oyentes prefieren una dispersión de afinación cercana a cero y toleran hasta **~14 cents de desviación estándar** (Ternström 1993, citado en [Frontiers 2023](https://frontiersin.org/articles/10.3389/fpsyg.2023.1220904/pdf)). En dúos vocales reales, la asincronía de ataque es de **57 ms con contacto visual y 95 ms sin él**, y el umbral perceptivo en ensembles se sitúa entre **~10 y 38 ms**. La literatura clásica sitúa la fusión de sonidos complejos en **hasta ~40 ms** ([D'Amario et al., PLOS ONE](https://pmc.ncbi.nlm.nih.gov/articles/PMC6561579)). De estos datos salen unos valores iniciales razonables [Inferencia]: *scatter* de 3–8 cents con deriva lenta, micro-timing de ataque de 10–30 ms por voz, offset de formantes de ±0,5–2 semitonos (el equivalente al "Throat Length" de Antares) y vibrato resintetizado por voz. En LIVE, retrasar una armonía no añade latencia a la lead, que pasa intacta. Queda un riesgo específico que el mercado no documenta: **4 copias desplazadas a partir del mismo análisis acumulan errores correlacionados** (efecto "robot choir" o *comb filtering*), sobre todo en unísonos y octavas. Hay que decorrelacionarlas a propósito y tratar las consonantes sordas aparte, porque 4 "eses" idénticas suenan a flanger [Inferencia].

---

## La IA vocal sigue a 90–430 ms: VOICE CLONE e INDEPENDENT VOICE son funciones STUDIO

En diciembre de 2026 no hay ningún sistema de conversión de voz cantada documentado que se acerque a 10 ms. El mejor caso en CPU es **LLVC, por debajo de 20 ms**, pero es **habla a 16 kHz** ([arXiv 2311.00873](https://arxiv.org/abs/2311.00873)). En canto, **RVC** declara ~170 ms extremo a extremo, o ~90 ms con ASIO, "según hardware" [Fabricante] ([README RVC](https://raw.githubusercontent.com/RVC-Project/Retrieval-based-Voice-Conversion-WebUI/main/docs/en/README.en.md)). El modelo de tiempo real de **Seed-VC** (25M parámetros) mide **~430 ms de latencia total en una RTX 3060 Laptop**, y su modelo de canto (200M, 44,1 kHz, zero-shot con 1–30 s de referencia) está pensado para uso offline ([README Seed-VC](https://raw.githubusercontent.com/Plachtaa/seed-vc/main/README.md)). Los sistemas de VC en streaming de 2025, Conan (37 ms en una A100) y SynthVC (77,1 ms), son de habla ([arXiv 2507.14534](https://arxiv.org/html/2507.14534v2); [arXiv 2510.09245](https://arxiv.org/abs/2510.09245v1)). El paper de BRAVE señala que la práctica habitual de los plugins neuronales, reportar la latencia al DAW para que la compense, es "incompatible" con el directo ([arXiv 2503.11562](https://arxiv.org/html/2503.11562v2)). El mercado se ha dividido igual: Mantra recurre a "algoritmos más ligeros" para su modo de 3 ms, Kits.ai genera 4 armonías con stems **en la nube por subida de archivo** ([Kits help](https://help.kits.ai/hc/en-us/articles/33741478546195-How-do-I-use-the-Harmony-Generator)), y el único armonizador ML extremo a extremo publicado (AI Harmonizer, NIME 2025) tarda **~6 s por cada 10 s de audio en una RTX 4090** ([arXiv 2506.18143](https://arxiv.org/html/2506.18143v1)).

Esto da a cada carácter vocal un camino distinto. **VOICE CLONE** (el mismo cantante a otra altura) tiene una vía prometedora y *zero-shot*: analizar el mel de la lead, desplazar la F0 a la nota de armonía y resintetizar con un vocoder condicionado por F0 (NSF-HiFiGAN o DDSP). El timbre sale del propio cantante y no hay que entrenar [Inferencia]. El freno es la licencia: el NSF-HiFiGAN comunitario de canto (openvpi/vocoders) es **AGPL-3.0** ([openvpi/vocoders](https://github.com/openvpi/vocoders)). Lo prudente es entrenar un vocoder propio de licencia permisiva. En LIVE, VOICE CLONE es en la práctica el propio PSOLA con formantes preservados: un DDSP puro con una red diminuta (RTNeural) sería una línea de I+D sin ventaja demostrada. **INDEPENDENT VOICE** (otra persona cantando) exige timbres objetivo. En STUDIO puede resolverse con SVC zero-shot (Seed-VC) o con modelos entrenados (DDSP-SVC, MIT, ~1000 clips por cantante, en [GitHub DDSP-SVC](https://github.com/yxlllc/DDSP-SVC)). En LIVE solo cabe su versión "pobre" por DSP: desplazamiento de formantes, cambio de "género", vibrato y timing propios. El problema de fondo es de **derechos de voz**. Kits.ai construye su argumento comercial sobre voces "licenciadas por artistas" ([Kits Harmony Generator](https://www.kits.ai/tools/harmony-generator)), y los datasets abiertos de canto son casi todos no comerciales (ver comparativa de datasets).

El último eslabón es el runtime. **Ningún motor de inferencia es seguro en tiempo real por defecto.** El paper de anira concluye que **todos generan violaciones de tiempo real**. Para modelos sin estado el más rápido es ONNX Runtime, y para modelos con estado, LibTorch. La solución recomendada es un *thread pool* estático desacoplado del callback de audio ([arXiv 2506.12665](https://arxiv.org/abs/2506.12665)). anira es Apache-2.0 e incluye ejemplos JUCE y CLAP ([documentación anira](https://anira-project.github.io/anira)). RTNeural (BSD-3) es seguro en tiempo real, pero solo para redes pequeñas ([arXiv 2106.03037](https://arxiv.org/pdf/2106.03037)). Un paper de DAFx 2026 compara estos motores en Apple Silicon y observa que ONNX Runtime no aprovecha AMX y que CoreML compila el modelo al cargarlo ([DAFx26 paper 16](https://www.dafx.de/paper-archive/2026/papers/DAFx26_paper_16.pdf)). Sus cifras no se pudieron leer.

---

## Los acordes se oyen bien en el instrumental y mal en la voz sola

El reconocimiento automático de acordes (ACE) alcanza un techo conocido incluso offline. **ChordFormer** (2025, 1.217 canciones, vocabulario de 301 acordes) logra **MajMin 84,09 %, Sevenths 72,28 % y Tetrads 65,32 %** WCSR, pero su **precisión por clase es solo del 38,8 %**: los acordes raros casi nunca se aciertan ([arXiv 2502.11840](https://arxiv.org/html/2502.11840v1)). El modelo seq2seq de Kim y Park (abril de 2026) sube a **maj-min 86,7 % y sevenths 78,6 %** en el dataset de BTC ([arXiv 2604.24386](https://arxiv.org/html/2604.24386)). Una tesis de diciembre de 2025 aporta los datos más útiles para un plugin. Las tramas de transición aciertan un **37 % frente al 61 %** del resto. Los modelos **sobresegmentan** (168 cambios por canción predichos frente a 104 reales). Y ampliar el contexto de 5 s a 60 s apenas mejora ~0,5 puntos ([arXiv 2512.22621](https://arxiv.org/html/2512.22621)). Esto último sugiere que un modelo **causal** con pocos segundos de pasado no pierde mucho en la zona estable. La pérdida se concentra en el instante del cambio, justo donde la causalidad no sabe qué viene [Inferencia]. Todos los modelos punteros son bidireccionales, y no se encontró ninguna comparación publicada de WCSR causal frente a offline para el mismo modelo.

La consecuencia práctica es que la decisión de acorde en LIVE debe **sincronizarse al beat con el transporte del DAW**, con histéresis y un retardo configurable. A 120 BPM, un cuarto de beat son ~125 ms. Es compatible con armonías sostenidas porque el audio sale sin retraso y solo la nota objetivo cambia tarde [Inferencia]. El escenario importa mucho. Por **sidechain del instrumental** es el caso fácil y se parece a los datos de evaluación publicados. La **mezcla completa** no está "fuera de distribución", porque los modelos ACE se entrenan con mezclas que incluyen voz, aunque la propia lead contamina el chroma (se podría enmascarar su pitch, que el plugin ya conoce) [Inferencia]. La separación neuronal de fuentes en CPU de gama media no cabe en LIVE: HS-TasNet apunta a 23 ms de latencia con solo 4,65 dB de SDR ([arXiv 2402.17701](https://arxiv.org/html/2402.17701v1)). Con la **voz sola**, el problema es otro: deducir acordes a partir de una melodía es intrínsecamente ambiguo. Los estudios simbólicos rondan el **~50 %** de acierto del acorde original (fuente secundaria: [informahealthcare 2023](https://informahealthcare.com/doi/abs/10.1080/08839514.2023.2185849)). Una melodía admite varias armonizaciones válidas ([Yeh et al., arXiv 2001.02360](https://arxiv.org/pdf/2001.02360.pdf)). Desde la voz sola se puede estimar la **tonalidad/escala**, no la progresión real.

Para la tonalidad, el CNN de Korzeniowski y Widmer acierta entre un **67,9 % (GiantSteps)** y un **95,2 % (clásica)** la clave global. Los propios autores advierten de que los extractos cortos fallan más y de que seguir modulaciones con ventanas cortas "alcanzará un techo" ([arXiv 1808.05340](https://ar5iv.labs.arxiv.org/html/1808.05340)). Los errores típicos (quinta, relativa) apenas importan para armonía vocal, porque relativo mayor y menor comparten el conjunto diatónico [Inferencia]. El panorama de software reutilizable es pobre. **Chordino/NNLS-Chroma es GPL** ([nnls-chroma](https://code.soundsoftware.ac.uk/projects/nnls-chroma)). **Essentia es AGPL** y sus modelos CC BY-NC-ND ([Essentia licensing](https://essentia.upf.edu/licensing_information.html)). Los **modelos de madmom** tienen el uso comercial restringido ([CPJKU/madmom](https://github.com/CPJKU/madmom)). Los **pesos de BTC son CC-BY-NC-SA** ([HF btc-chords-GGUF](https://huggingface.co/cstr/btc-chords-GGUF)). Lo realista es un **front-end propio** (CQT/log-frecuencia + afinación + HPSS causal + chroma de bajo), un **CRNN/GRU unidireccional pequeño** entrenado con audio sintético etiquetado y ejecutado por ONNX fuera del hilo de audio, y un **Krumhansl/Temperley causal** para la tonalidad [Inferencia].

---

## El motor de armonización es barato en CPU y es el verdadero diferenciador

En la parte simbólica, el estado del arte neuronal no sirve para LIVE y tampoco hace falta. DeepBach, Coconet y el Anticipatory Music Transformer del AI Harmonizer son offline y pesados ([DeepBach](https://arxiv.org/pdf/1612.01010); [arXiv 2506.18143](https://arxiv.org/html/2506.18143v1)). Los transformers con restricciones de acorde solo cumplen esas restricciones en un 52–63 % de los casos, o en un 91–99 % con una búsqueda B\* que cuesta **290–1.925 llamadas al modelo**, y sus propios autores los consideran no aptos para uso real ([arXiv 2512.07627](https://arxiv.org/html/2512.07627v1)). En cambio, la geometría de la conducción de voces de **Tymoczko** permite calcular el enlace mínimo (norma L1) con una matriz y *traceback*, en un método apto para "aplicaciones time-critical" ([gist de referencia](https://gist.github.com/xavriley/1ea12a3d319dfcf86152); [Physics Today](https://physicstoday.aip.org/news/good-music-unfolds-in-small-steps)). Hay además precedentes ligeros: la **programación dinámica** de AccoMontage2 ([arXiv 2209.00353](https://arxiv.org/pdf/2209.00353)) y el HMM interpretable de BacHMMachine ([arXiv 2109.07623](https://arxiv.org/abs/2109.07623)).

El diseño recomendado [Inferencia] tiene cuatro capas. La primera es el contexto armónico según la jerarquía D-013. La segunda, un generador de voicings candidatos por acorde y por nota de la lead, del orden de decenas o cientos. La tercera, una **función de coste** que penaliza la distancia L1, los cruces, las paralelas (con peso por estilo, porque en *backing vocals* las 3as, 6as y 8as paralelas son **deseables**: "se funden en un solo timbre", según [Wikipedia: Voice leading](https://en.wikipedia.org/wiki/Voice_leading)), los saltos, el rango y los choques de semitono con la lead. La cuarta es la búsqueda: **greedy o beam causal** en LIVE y **Viterbi con look-ahead completo** en STUDIO. Con unos 200 candidatos, cada cambio de acorde supone unas 40.000 evaluaciones simples, es decir, microsegundos. Las **4 alternativas** se obtienen como cuatro perfiles deterministas de pesos sobre la misma función de coste: A "Segura", B "Color", C "Abierta" y D "Independiente". Se añade una distancia mínima de diversidad entre ellas, en la línea del *hashed beam search* que poda soluciones casi idénticas ([arXiv 1808.05335](https://arxiv.org/pdf/1808.05335)). Las notas ajenas al acorde siguen la distinción documentada por TC-Helicon entre los modos **Scalic** (una armonía por cada nota) y **Chordal** (armonía del acorde) ([VoicePro manual](https://www.manualsdir.com/manuals/713421/tc-helicon-voicepro.html?page=43)): las notas breves o débiles se tratan en paralelo diatónico o con voces quietas según el estilo, y las apoyaturas largas mantienen el voicing.

El análisis de mercado convierte este motor en la tesis del producto. Los plugins de software obtienen la armonía de **tonalidad, intervalo o MIDI**. La escucha de acordes del acompañamiento está madura solo en hardware de directo: TC-Helicon NaturalPlay, con prioridad **INST > MIDI > Aux**, es el único precedente documentado de una jerarquía de fuentes ([manual VoiceLive Play GTX](https://www.adorama.com/col/productManuals/TCE996356005.pdf)), y Boss VE-500 se limita a 2–3 voces ([Boss](https://www.roland.com/us/company/press_releases/2018/BOSS-ANNOUNCES-VE-500-VOCAL-PERFORMER-PEDAL/?lang=en-US)). Ningún producto revisado documenta **voice leading explícito**, **varias alternativas por acorde** o **multi-salida por voz en tiempo real**. Waves Harmony y Nectar Voices entregan una mezcla estéreo con pan por voz ([SOS Waves Harmony](https://www.soundonsound.com/reviews/waves-harmony); [SOS Nectar 4](https://soundonsound.com/reviews/izotope-nectar-4-advanced)), y solo Kits.ai entrega stems, offline. El competidor conceptual más cercano es **RysUpHarmony** (2026, 29,99 $), que anuncia sidechain + MIDI + "song map", pero la única fuente es su propio blog ([RysUp Audio](https://rysupaudio.com/blogs/news/best-vocal-harmony-plugins-2026)). Las quejas recurrentes del mercado son las notas "incorrectas" en los cambios de acorde de los armonizadores diatónicos ([Eventide](https://eventideaudio.com/?p=124722)), el sonido robótico, la CPU ([MusicRadar Waves Harmony](https://musicradar.com/reviews/waves-harmony)) y el enrutado MIDI. Una fuente armónica explícita por acorde ataca directamente la primera.

---

## El DAW, no el algoritmo, es el riesgo de integración

Los tres formatos permiten, sobre el papel, un efecto con sidechain, varios buses de salida y entrada de eventos. El problema está en los hosts. VST3 no tiene un tipo "MIDI effect": el plugin solo recibe eventos si declara un *event input bus* [Foro] ([Steinberg forum](https://forums.steinberg.net/t/how-to-use-midi-input-in-effect-plugins/597858)). En **Cubase**, un VST3 en un insert de audio no recibió MIDI que la versión VST2 sí recibía, y Auto-Tune Pro 11 necesita el MIDI Input Transformer [Foro] ([Steinberg forum](https://forums.steinberg.net/t/no-more-midi-input-on-vst-plugins/856977.md); [SOS Auto-Tune Pro 11](https://www.soundonsound.com/reviews/antares-auto-tune-pro-11)). En **Ableton**, la vía es un track MIDI con "MIDI To" o un puerto virtual [Foro, Live 11] ([Ableton forum](https://forum.ableton.com/viewtopic.php?p=1772160)). En **FL Studio**, "Auto map outputs" manda las salidas de un *efecto* a pistas *send* en lugar de a los buses siguientes [Foro] ([Image-Line forum](https://forum.image-line.com/viewtopic.php?p=2058263)). En **Logic**, recibir MIDI exige publicar un `aumf` en la ranura de instrumento, y la multi-salida desde un insert de efecto no estaba soportada según un hilo de 2007 [Foro, antiguo] ([coreaudio-api](https://lists.apple.com/archives/coreaudio-api/2007/Apr/msg00021.html)). En **CLAP** hay un fallo conocido que afecta de lleno a VocalChief: emparejar una entrada mono con una salida estéreo como par *in-place* hace fallar `clap-validator` ([nice-plug #84](https://codeberg.org/RustAudio/nice-plug/issues/84)). Reaper, Bitwig y Studio One no se investigaron.

La latencia dinámica es igual de frágil. Según los foros de JUCE (casi todos de versiones 4/5), muchos hosts solo aplican una latencia nueva tras parar el transporte o reiniciar el motor. Hay casos documentados de cuelgues en Ableton, de automatización desactivada al llamar a `setLatencySamples`, de silencio en Cubase y de fallos de reporte en Studio One, y en Reaper el cambio en caliente produce clics [Foro] ([JUCE: Ableton crash](https://forum.juce.com/t/bug-setlatencysamples-crashes-ableton-live-10-vst3-fixed/40216); [JUCE: automatización](https://forum.juce.com/t/audioprocessor-setlatencysamples-disables-automation-in-ableton-vst-au/24057); [JUCE: Studio One](https://forum.juce.com/t/vst3-latency-reporting-in-presonus-studio-one-fails/28249); [JUCE: Reaper clics](https://forum.juce.com/t/prevent-click-when-changing-latency-with-setlatencysamples/29846)). El cambio LIVE ↔ STUDIO debe tratarse como un cambio con el transporte parado, y el render de calidad debe tener un **selector manual**, sin depender solo de `isNonRealtime()` [Inferencia]. Hay dos buenas noticias de licencias. El **VST3 SDK pasó a MIT** con la versión 3.8 (29-10-2025), y **ASIO tiene licencia dual GPLv3 o propietaria gratuita**. Un producto cerrado debe usar esta última ([nota de prensa Steinberg](https://ocl-steinberg-live.steinberg.net/_storage/asset/819253/storage/master/Press%20Release%20-%202025-10-29%20-%20VST%203.8%20-%20EN.pdf); [FAQ ASIO](https://forums.steinberg.net/t/asio-sdk-proprietary-licensing-faq/1044024)). JUCE sigue siendo la elección correcta: su tier **Starter es gratuito hasta 20.000 USD** de ingresos ([juce.com/get-juce](https://juce.com/get-juce/)), pero **JUCE 9 sigue sin CLAP nativo**, así que se mantiene clap-juce-extensions (MIT, no oficial, sin releases etiquetadas) ([clap-juce-extensions](https://github.com/free-audio/clap-juce-extensions); [análisis de terceros sobre JUCE 9](https://github.com/ArthurMateus/OpenSourcePedal/pull/20)).

---

## 1. Comparativa tecnológica por área

### 1.1 Detección de F0 y segmentación de notas

| Tecnología | Precisión (fuente) | Latencia / ventana | CPU | Licencia | Papel en VocalChief |
|---|---|---|---|---|---|
| MPM/NSDF (McLeod) | Buena en voz según la comunidad [Foro]; sin benchmark de ventana corta | ~2 periodos (variable con el pitch) | Muy bajo (autocorrelación por FFT) | Algoritmo público; LEAF (MIT [Foro]) | **Detector LIVE primario** |
| YIN / yinfft | No incluido en el benchmark de lars76; RTF 0,0568 [Medido, PESTO] | ~2 periodos | Muy bajo | Algoritmo público; aubio es GPL (evitar su código) | Comparación / confianza (aperiodicidad) |
| BACF / detector nuevo de Q | Sin cifras | Muestra a muestra | Muy bajo | Q: MIT (verificado) | Voto barato anti-octava |
| pYIN (+HMM de notas, Tony) | F1 0,506 en ruido; HM 85,27 limpio [Medido] | Viterbi no causal → versión causal corta | Lento en Python (1420 ms/5 s); C++ sin cifra | Vamp plugin: GPL [No verificado] | Capa de estabilidad y de notas (reimplementar) |
| SHS / Praat / RAPT | F1 0,657 / 0,651 / 0,640, entre 525× y 1277× RT [Medido] | Ventanas de análisis offline | Extremadamente bajo | Varias | Segundo voto espectral barato |
| SwiftF0 (2025) | **F1 0,781; OA en ruido 93,52** [Medido, autor] | Ventana de 64 ms; streaming con 176 ms de lookahead | ~180× RT en 1 núcleo; 96k parámetros | MIT (con duda sobre la herencia NC de los datos) | **STUDIO + juez lento en LIVE** |
| RMVPE | F1 0,768 (13,6×) [Medido] | Offline | Medio (90M parámetros) | Mixta/ambigua (Apache/MIT/"research use") | Referencia de calidad offline |
| FCPE | F1 0,728; RPA MIR-1K 96,79 [Medido] | Offline | 10,6M parámetros | Pesos sin confirmar | Alternativa intermedia |
| PESTO | F1 0,680; RPA MIR-1K 97,7 [Medido] | **Streaming**: ~70 ms por defecto, ~h/2 con refilling [Fabricante] | 130k parámetros; RTF 0,0354 | Sin confirmar | Experimento de streaming |
| CREPE | F1 0,689; 0,4× RT [Medido] | Offline | Muy lento en CPU | MIT | Descartado por CPU |
| Basic Pitch | HM 29,47 en ruido (mal como monofónico) [Medido] | — | — | Apache-2.0 [No verificado] | Descartado |

### 1.2 Acordes y tonalidad

| Tecnología | Precisión | Causalidad | Licencia | Papel |
|---|---|---|---|---|
| ChordFormer (2025) | MajMin 84,09; Sevenths 72,28; por clase 38,8 % [Medido] | Bidireccional | Código/licencia no indicados | Referencia de techo offline |
| Seq2seq Kim & Park (2026) | maj-min 86,7; sevenths 78,6 [Medido] | Autoregresivo por segmentos | Sin licencia indicada | Referencia |
| BTC (2019) | maj-min 82,3 en el mismo dataset [Medido] | Bidireccional | Código MIT, **pesos CC-BY-NC-SA** | Solo referencia interna |
| Chordino / NNLS-Chroma | WCSR no verificado | HMM (Viterbi) | **GPL** (licencia comercial QMUL) | Descartado para el binario |
| madmom CNN-CRF / key CNN | Key: 67,9–95,2 % según el género [Medido] | Offline | Código BSD, **modelos restringidos** | Referencia Python |
| Essentia (HPCP, key, CQT) | — | Configurable | **AGPL** / comercial; modelos NC-ND | Descartado |
| HMM con Viterbi modificado (ICMC 2009) | Sin cifras | **Online** | Paper | Patrón de diseño |
| Front-end propio + CRNN/GRU causal + agregación al beat | Por medir | **Causal**, decisión de 1/8–1/4 de beat | Propia | **Candidato principal Auto** |
| Krumhansl-Schmuckler / Temperley causal | No medida aquí | Causal, constante de 5–20 s | Propia | **Tonalidad en LIVE** |
| Separación HS-TasNet / RT-STT | 4,65 dB SDR, 23 ms [Medido] | Streaming | Por verificar | Descartada en LIVE |

### 1.3 Transformación vocal DSP

| Tecnología | Latencia | Formantes | Calidad / riesgo | Licencia | Papel |
|---|---|---|---|---|---|
| **TD-PSOLA propio** (análisis compartido) | ~1–2 periodos (7,6–24 ms según el registro) [Inferencia] | Intrínsecos | Bueno en intervalos moderados [No verificado]; artefactos en graves y saltos grandes | Propia | **Motor LIVE** |
| Rubber Band R2 / R3 | 512 / 1280 / 2048 muestras (10,7 / 26,7 / 42,7 ms) [Fabricante] | `OptionFormantPreserved` | R3 es la mejor calidad en voz | **GPL** / comercial | Referencia de calidad interna (no distribuir) |
| Signalsmith Stretch | No publicada; hay que medir `inputLatency+outputLatency` | `setFormantFactor` (menos nítido que PSOLA) | CPU pesada; varias octavas | **MIT** | **Motor STUDIO principal** |
| Bungee | ~40 ms [Fabricante/Foro] | No documentados | Picos de CPU [Foro] | MPL-2.0 | Segunda opción STUDIO |
| SoundTouch | ~100 ms | No | Calidad vocal inferior | LGPL | Descartado |
| WORLD (CheapTrick/D4C) | Sin latencia medida; RTF < 0,1 | Control explícito | Diseñado para habla | BSD modificada [No verificado] | **Render STUDIO / offline** |
| PV con phase locking + "harmonizing" espectral | Ventanas de 20–45 ms o más [Inferencia] | Con envolvente (true envelope/LPC) | Muy buena en intervalos amplios | Algoritmo público | Implementación STUDIO propia (alternativa) |

### 1.4 Generación vocal neuronal

| Sistema | Latencia | Hardware | Entrenamiento | Licencia | Veredicto |
|---|---|---|---|---|---|
| LLVC | <20 ms, 16 kHz, **habla** [Fabricante] | CPU | — | — | No válido para canto |
| RVC | ~170 ms (~90 ms con ASIO) [Fabricante] | GPU recomendada | ≥10 min por voz | Sin nombrar en el README | Solo STUDIO |
| Seed-VC RT (25M) | **~430 ms** [Medido, RTX 3060 Laptop] | GPU | Zero-shot | No declarada | No LIVE |
| Seed-VC canto (200M, 44,1 kHz) | Offline | GPU recomendada; CPU lento | Zero-shot, 1–30 s | No declarada | **INDEPENDENT VOICE en STUDIO** |
| DDSP-SVC | Sin cifras; "algo mayor" que RVC [Fabricante] | — | ~1000 clips por cantante | **MIT** | STUDIO, voces entrenadas |
| LHQ-SVC | RTF 0,052 en i7-11370H [Medido, offline] | CPU | — | Sin código enlazado | Indicio de que 4 voces offline caben en CPU |
| Vocoder con F0 (NSF-HiFiGAN / DDSP) | Sin cifras por frame | CPU/GPU | **Zero-shot (timbre de la lead)** | openvpi: **AGPL** | **VOICE CLONE en STUDIO** (vocoder propio) |
| RAVE / BRAVE | RAVE 20× RT en CPU, latencia alta; BRAVE de baja latencia | CPU | Por modelo | — | Línea de I+D |
| Runtimes: anira / ONNX Runtime / RTNeural | anira desacopla; ORT incluye CoreML y DirectML EP | CPU / GPU opcional | — | Apache-2.0 / MIT [No verificado] / BSD-3 | anira + ORT en STUDIO; RTNeural para redes pequeñas |

### 1.5 Motor de armonización

| Enfoque | Coste | Causal | Determinista | Papel |
|---|---|---|---|---|
| **Reglas + coste (L1 de Tymoczko) + greedy/beam** | Microsegundos por cambio | Sí | Sí | **LIVE** |
| **Viterbi / DP sobre el grafo de voicings** (tipo AccoMontage2) | Bajo | Con look-ahead | Sí | **STUDIO** |
| HMM tonalidad-acorde (BacHMMachine) | Bajo (~30× más rápido que Coconet, fuente secundaria) | Adaptable | Sí | Modo Auto desde la voz |
| DeepBach / Coconet / AMT | Alto, GPU | No | No (muestreo) | Descartado (como mucho, ideas offline) |
| Transformers con restricciones + B\* | 290–1.925 llamadas | No | Parcial | Descartado |
| Modos comerciales (intervalo, escala, acorde, MIDI por canal) | — | Sí | Sí | Paridad mínima obligatoria |

### 1.6 Librerías y frameworks

| Componente | Opción recomendada | Licencia | Alternativas / bloqueos |
|---|---|---|---|
| Framework | JUCE (tier Starter) | Dual AGPLv3 / comercial; Starter gratuito ≤ 20k USD | iPlug2 (zlib, CLAP nativo); nih-plug sin AU; DPF orientado a Linux |
| CLAP | clap-juce-extensions | MIT (no oficial) | JUCE 9 sin CLAP nativo |
| VST3 SDK | 3.8+ | **MIT** desde oct. 2025 | — |
| ASIO (standalone) | Licencia propietaria gratuita | Dual GPLv3 / propietaria | WASAPI como alternativa |
| Pitch-shift STUDIO | Signalsmith Stretch | MIT | Bungee (MPL-2.0); Rubber Band (GPL, solo referencia) |
| Pitch | Q (cycfi), LEAF | MIT (Q verificado; LEAF según foro) | aubio GPL, Essentia AGPL (evitar) |
| Inferencia | anira + ONNX Runtime; RTNeural | Apache-2.0; MIT [No verificado]; BSD-3 | LibTorch (binarios de más de 1 GB) |
| FFT / SIMD | pffft, Accelerate, `juce::dsp::FFT` | BSD / Apple / JUCE [No verificado] | FFTW y KFR son GPL (evitar) |
| Lock-free | farbot (MIT, vía agregador); choc, crill, moodycamel [No verificado] | Permisivas | — |
| Teoría musical | **Implementación propia en C++** | Propia | music21/tonal solo como referencia [No verificado] |
| Validación | pluginval, clap-validator, auval, validator del SDK, **RTSan** | Herramientas externas (no se enlazan) | RTSan requiere Clang, no MSVC |

### 1.7 Formatos y DAW

| DAW | Sidechain a efecto | MIDI a efecto de audio | Multi-out desde efecto | Fiabilidad |
|---|---|---|---|---|
| Ableton Live 12 | Sí | Workaround (track MIDI → "MIDI To" / loopMIDI) | Sin pruebas de soporte | Manual + [Foro] |
| FL Studio | Sí | Puerto MIDI del wrapper / Patcher | "Auto map outputs" envía a *sends* | Manual + [Foro] |
| Logic Pro | Sí | Sí como `aumf` en la ranura de instrumento | Solo como `aumf` + auxiliares | [Foro, 2007] |
| Cubase / Nuendo | Sí | Frágil en VST3; workaround con track MIDI | Sin datos | [Foro] |
| Reaper / Bitwig / Studio One | Probable | Probable | Probable (Reaper, Bitwig) | **[No verificado]** |

### 1.8 Datasets abiertos

| Dataset | Uso para VocalChief | Licencia (estado) |
|---|---|---|
| Vocadito | Robustez de F0 y notas | CC BY 4.0 (comprobar en Zenodo) |
| SingStyle111 | Estilos de canto | CC BY 4.0 |
| VocalSet | Técnicas y registros (fonemas aislados) | CC BY 4.0 [No verificado] |
| MIR-1K | F0 de pop chino amateur | **No encontrada** |
| NUS-48E | Canto y habla en inglés | Solo investigación [Secundaria] |
| M4Singer | 20 cantantes SATB, 29,7 h | CC BY-NC-SA 4.0 |
| GTSinger | Técnicas, varios idiomas | CC BY-NC-SA 4.0 |
| Opencpop / OpenSinger | Pop mandarín | NC (fuentes en conflicto) |
| **Dagstuhl ChoirSet / ESMUC Choir** | **Armonías SATB reales separadas**: referencia de naturalidad | Abiertos en Zenodo; licencia exacta sin comprobar |
| MUSDB18 / MoisesDB | Stems de voz de varios géneros | CC BY-NC-SA 4.0 |
| Cambridge-MT | Multipistas por género | Condiciones por contribuidor; sin cláusula de ML |
| Material sintético propio | Acordes etiquetados; géneros sin cubrir | Propia |

---

## 2. Tabla de viabilidad (requisito × modo)

Leyenda: **V** = viable · **VR** = viable con riesgo · **NV** = no viable hoy.

| Requisito | LIVE (≤10 ms, CPU gama media) | STUDIO (latencia reportada + offline) | Justificación |
|---|---|---|---|
| Lead intacta, entrada mono/estéreo | **V** | **V** | Passthrough. El único cuidado es el par mono→estéreo en CLAP (no marcarlo *in-place*). |
| Detección de F0 de la lead, voces agudas (≥G3) | **V** | **V** | 2 periodos ≤ ~10 ms; MPM/YIN muy baratos. |
| Detección de F0 de la lead, voces graves (E2–A2) | **VR** | **V** | 18–24 ms con 2 periodos; hace falta latencia variable, 1 periodo o predicción. En STUDIO, SwiftF0/RMVPE. |
| Errores de octava a baja latencia | **VR** | **V** | Votos múltiples + confianza + juez neuronal lento; en STUDIO, OA de SwiftF0 93,5. |
| 4 voces de armonía en CPU gama media | **V** (PSOLA compartido) | **VR** (PV/WORLD ×4; neuronal en CPU, lento) | PSOLA con análisis único es muy barato [Inferencia]; Signalsmith es "computacionalmente pesado". |
| Calidad en intervalos de ±3ª–6ª | **V** | **V** | Rango cómodo de PSOLA y PV [No verificado, a medir]. |
| Intervalos grandes (≥ octava, 5ª superior en graves) | **VR** | **V** | Queja recurrente de "robótico"; PV con formantes o WORLD en STUDIO. |
| Control por MIDI (canales 1–4 / un canal por altura) | **VR** | **VR** | El algoritmo es trivial; el riesgo está en el enrutado MIDI a un efecto (Cubase, Ableton, FL). |
| Progresión interna (timeline anclado a PPQ) | **V** | **V** | Transporte disponible en los tres formatos; tolerar campos ausentes. |
| Auto: acordes por sidechain instrumental | **VR** | **V** | Causal con decisión al beat (retardo de ~1/8–1/4 de beat); offline ~82–87 % majmin. |
| Auto: acordes desde la mezcla completa | **VR** | **VR** | La lead contamina el chroma; separación neuronal descartada en LIVE. |
| Auto: acordes desde la voz sola | **NV** (acorde exacto) / **V** (escala) | **VR** | ~50 % en estudios simbólicos; tonalidad sí, tras varios compases. |
| Detección de tonalidad / modulación | **VR** | **V** | Krumhansl causal sí; las modulaciones con ventanas cortas tienen techo. |
| Jerarquía Manual > MIDI > Progresión > Auto | **V** | **V** | Lógica simbólica; el precedente es TC-Helicon NaturalPlay. |
| 4 alternativas por acorde, deterministas | **V** | **V** | Perfiles de coste; microsegundos. |
| Voice leading con continuidad | **V** (greedy/beam) | **V** (Viterbi) | Tymoczko L1, DP. |
| Notas de paso / melismas | **VR** | **V** | En vivo no se conoce la nota siguiente; con look-ahead, sí. |
| Edición manual escalonada (lock, octava, mute, solo) | **V** | **V** | UI + restricciones en la búsqueda. |
| Humanización (scatter, timing, formantes, vibrato) | **V** | **V** | Parámetros con base perceptiva. |
| VOICE CLONE | **V** solo como DSP (PSOLA con formantes) / **NV** neuronal | **VR** neuronal (vocoder con F0) | No hay SVC < 50 ms en canto; el vocoder comunitario es AGPL; sin cifras de CPU. |
| INDEPENDENT VOICE | **VR** solo como DSP (formantes/"género") / **NV** neuronal | **VR** (Seed-VC / DDSP-SVC) | GPU recomendada; derechos y licencias de voces objetivo. |
| Salida MIX estéreo | **V** | **V** | Siempre disponible como fallback. |
| 5 stems multi-out (lead + 4 voces) | **VR** | **VR** | Soportado por los formatos; el enrutado desde un efecto depende del DAW (FL, Ableton, Logic). |
| Latencia reportada al DAW (PDC) | — | **V** | Fija y reportada en `prepareToPlay`. |
| Cambio LIVE ↔ STUDIO en caliente | **VR** | **VR** | Cuelgues, clics y automatización desactivada [Foro]; aplicar con el transporte parado. |
| Detección de render offline | — | **VR** | `isNonRealtime()` no es fiable en todos los hosts; hace falta un selector manual. |
| Standalone con multi E/S + MIDI + ASIO | **V** | **V** | ASIO propietario gratuito; límites de canales de JUCE por verificar. |
| VST3 + CLAP (Windows) | **V** | **V** | VST3 MIT; clap-juce-extensions no oficial. |
| AU/VST3/CLAP en Apple Silicon | **VR** | **VR** | Posible doble componente `aufx` + `aumf`; comportamiento de Logic 11/12 sin verificar. |
| Funcionamiento sin GPU | **V** | **VR** | DSP sin GPU; los modelos neuronales de canto recomiendan GPU. |

---

## 3. Riesgos identificados

| # | Riesgo | Impacto | Probabilidad | Mitigación |
|---|---|---|---|---|
| R1 | **El MIDI no llega al efecto** en Cubase (VST3), Ableton y FL | Alto: el modo MIDI directo no funciona sin una configuración que el usuario desconoce | Alta [Foro] | Declarar el *event input bus*; guía de enrutado por DAW; fallback automático a Progresión/Auto (D-013); en AU, componente `aumf`; probar el MIDI Input Transformer de Cubase. |
| R2 | **Multi-out desde un efecto** no enrutado (FL a *sends*, Ableton sin pruebas, Logic solo con `aumf`) | Alto para el valor diferencial "5 stems" | Alta | Salidas auxiliares opcionales; la MIX siempre funciona; modo "solo voz N" para varias instancias; ruta documentada en Reaper, Bitwig y Logic (`aumf`) tras verificarla. |
| R3 | **Latencia dinámica** (LIVE ↔ STUDIO): cuelgues, silencio, clics, automatización desactivada | Medio-alto | Media [Foro, antiguo] | Latencias fijas por modo; cambio solo con el transporte parado; `setLatencySamples` en `prepareToPlay`; matriz de pruebas con JUCE 8/9 por host. |
| R4 | **Errores de octava** y notas "parpadeantes" a baja latencia | Alto: las armonías saltan una octava o desafinan | Alta | Mediana de 3 detectores, histograma de octava, confianza, juez neuronal lento, histéresis y duración mínima; congelar y atenuar en consonantes y respiraciones. |
| R5 | **≤10 ms imposible en voces graves** con análisis de 2 periodos | Alto (incumple D-007 tal como está redactado) | Segura (física) | Latencia por registro; 1 periodo + marcas predictivas; separar latencia de audio y de decisión; revisar D-007 (sección 5). |
| R6 | **Calidad "robótica"** en saltos grandes y "robot choir" por errores correlacionados entre voces | Alto (es la queja nº 1 del mercado) | Media-alta | Limitar rangos e intervalos por voz; humanización decorrelada; tratamiento de partes sordas; mezcla tipo HybridShift; ruta STUDIO con PV/WORLD; MUSHRA interno. |
| R7 | **Acordes desde la voz sola** poco fiables (~50 %) y transiciones lentas en ACE causal | Medio: notas "incorrectas" en los cambios | Alta | Modo diatónico por defecto; decisión al beat; mostrar la confianza; recomendar progresión o MIDI; la jerarquía da prioridad a fuentes explícitas. |
| R8 | **Licencias copyleft** (Rubber Band GPL, aubio GPL, Essentia AGPL, NNLS GPL, openvpi AGPL, JUCE vía AGPL) | Bajo hoy (uso interno, D-005), **bloqueante** si se distribuye | Media | Preferir MIT/BSD/Apache desde el inicio; registro de dependencias con su licencia; JUCE Starter; dejar Rubber Band solo como referencia de laboratorio. |
| R9 | **Pesos y datasets no comerciales** (BTC NC-SA, madmom, Essentia NC-ND, M4Singer/GTSinger NC-SA, herencia NC en SwiftF0) | Medio hoy, alto en una futura venta | Alta | Distinguir código y pesos en el inventario; reentrenar con datos CC BY o sintéticos; no redistribuir audio derivado. |
| R10 | **Huecos de datasets**: R&B, trap, reggaetón, house, amapiano y voz en español sin datos abiertos; MIR-1K y NUS-48E con licencias dudosas | Medio (sesgo de evaluación) | Segura | Cambridge-MT y ccMixter para uso interno (comprobar cada pista); material sintético; voz procesada con autotune generada internamente; etiquetar por género y tesitura. |
| R11 | **Propiedad intelectual / patentes**: familia Sing Trix/Freemode (detección de acordes del acompañamiento + retardo, US8847056 → US10283099), IVL US5301259, US8618402, US7985917 | Bajo en uso interno, a revisar antes de comercializar | Desconocida | Inventario de patentes y de su vigencia antes de cualquier distribución; documentar soluciones propias; asesoría legal si se comercializa (este informe no es asesoramiento legal). |
| R12 | **Derechos de voz** en INDEPENDENT VOICE (timbres objetivo) | Bajo interno / alto comercial | Media | Timbres de datasets con licencia que permita derivados, o voces con consentimiento explícito. |
| R13 | **Tiempo real con ML**: todos los runtimes violan el tiempo real; ORT puede reservar memoria | Medio (dropouts) | Alta si la inferencia va en el hilo de audio | Inferencia fuera del callback (anira); RTNeural solo para redes pequeñas; RTSan en CI (requiere Clang). |
| R14 | **CPU en gama media** con 4 voces + análisis + ACE | Medio (es la queja de Waves Harmony) | Media | Análisis compartido; ACE a la tasa de tramas fuera del hilo de audio; `splitComputation` en Signalsmith; medir en i5-11 / Ryzen 5600 / M1. |
| R15 | **Dependencia de clap-juce-extensions** (no oficial, sin releases) y conflicto de versiones de JUCE 9 | Medio | Media | Fijar commits (D-001); verificar el soporte de JUCE 9 (PR #178) antes de migrar. |
| R16 | **Benchmarks no independientes** (el ranking de F0 lo mantiene el autor de SwiftF0) | Medio (decisiones mal fundadas) | Media | Replicarlos con Vocadito y los datasets corales en la Etapa 4. |

---

## 4. Recomendación técnica inicial y candidatos para las PoC de la Etapa 4

**Arquitectura recomendada.** Se proponen dos motores de audio sobre un núcleo simbólico común. El **núcleo armónico** (fuentes con jerarquía, generador de voicings, función de coste, 4 perfiles, edición manual) es C++ propio sin dependencias, idéntico en LIVE y STUDIO, y solo cambia la búsqueda: greedy/beam causal en LIVE y Viterbi en STUDIO. El **motor LIVE** es 100 % DSP en el hilo de audio: detector temporal con ventana adaptativa → confianza y corrección de octava → PSOLA con análisis compartido → humanización decorrelada. El análisis de acordes y tonalidad corre en un hilo aparte con FIFO lock-free y decisión sincronizada al beat. El **motor STUDIO** tiene latencia fija reportada: phase vocoder con formantes (Signalsmith) o WORLD, F0 neuronal (SwiftF0), Viterbi con look-ahead y, como capa opcional, la neuronal VOICE CLONE / INDEPENDENT VOICE vía anira + ONNX Runtime, preferiblemente en render offline y con selector manual de calidad. **Framework**: JUCE (Starter) + clap-juce-extensions + VST3 SDK MIT, con el plan de plataformas de D-009.

**Candidatos para las pruebas de concepto (Etapa 4):**

| Área | Candidatos | Qué medir |
|---|---|---|
| PoC-1 F0 LIVE | (1) MPM/NSDF propio con ventana adaptativa; (2) YIN/yinfft propio; (3) BACF / detector de Q (MIT) o LEAF; (4) pYIN causal con Viterbi de ventana corta (reimplementado); (5) SwiftF0 ONNX como juez lento; (6) PESTO streaming con refilling (si su licencia lo permite) | RPA/OA frente a la longitud de ventana (10/20/40 ms) por registro; latencia por frame en un hilo; tasa de errores de octava; coste en i5-11 / Ryzen 5600 / M1 |
| PoC-2 Notas | Histéresis en cents + mediana ≥1 ciclo de vibrato + duración mínima; HMM de notas tipo Tony | Latencia de decisión; sub/sobresegmentación en Vocadito |
| PoC-3 Shifter LIVE | TD-PSOLA propio (1 análisis → 4 síntesis), 1 periodo frente a 2 periodos, marcas predictivas; variante HybridShift | Latencia real por registro; calidad por intervalo (2ª, 3ª, 5ª, 8ª) con MUSHRA; CPU por voz |
| PoC-4 Shifter STUDIO | Signalsmith Stretch (formantes); Bungee; Rubber Band R3 `FormantPreserved` (solo referencia interna); WORLD (CheapTrick/D4C); PV propio con STFT compartida | `inputLatency+outputLatency`; artefactos; CPU ×4; calidad en saltos ≥ 5ª |
| PoC-5 Acordes/tonalidad | Front-end propio (CQT + afinación + HPSS causal + chroma de bajo); CRNN/GRU causal pequeño en ONNX entrenado con audio sintético; agregación al beat; Krumhansl/Temperley causal; enmascarado del pitch de la lead | WCSR causal frente a offline; error en transiciones; retardo de decisión; CPU por trama |
| PoC-6 Motor armónico | Coste L1 de Tymoczko + reglas por estilo; greedy/beam (LIVE) y Viterbi (STUDIO); 4 perfiles A–D con distancia mínima; Scalic frente a Chordal | Tiempo por cambio de acorde; diversidad entre alternativas; escucha con los datasets corales SATB como referencia |
| PoC-7 Neuronal STUDIO | Resíntesis mel + F0 con vocoder propio (HiFi-GAN/Vocos permisivo) o DDSP; Seed-VC canto (INDEPENDENT); DDSP-SVC (MIT); RVC como referencia | RTF en CPU sin GPU ×4 voces; similitud de timbre (WavLM/RawNet); MOS interno |
| PoC-8 Runtime | anira + ONNX Runtime (CPU EP; CoreML / DirectML opcionales); RTNeural para el juez de F0 | Violaciones de tiempo real; jitter; primera inferencia |
| PoC-9 Host/DAW | Plugin "esqueleto" con sidechain, *event input*, 1 + 4 salidas aux opcionales y cambio de latencia | Matriz real en Ableton 12, FL, Cubase, Logic (`aumf`/`aufx`), Reaper, Bitwig, Studio One; `clap-validator` con mono→estéreo; pluginval; auval; RTSan |

---

## 5. Decisiones de la Fase Cero que conviene revisar

| Decisión | Qué dice | Qué aconseja la investigación |
|---|---|---|
| **D-007** (≤10 ms LIVE) | ≤10 ms añadidos, 48 kHz / 128 | **Redefinirla en dos métricas**: (a) latencia de audio ≤10 ms garantizada para leads con mínimo ≥ ~G3 y "≤ 1 periodo + margen" (~12–15 ms) para graves, o latencia variable con el pitch como Waves Tune RT (0–4 ms); (b) **latencia de decisión armónica** explícita (nota: decenas de ms; acorde Auto: 1/8–1/4 de beat), que no cuenta como latencia de audio. Validar con datos en la PoC-1/3. |
| **D-012** (STUDIO en tiempo real HQ + offline) | Ambos | Mantener, pero **cambiar de modo solo con el transporte parado**, latencias fijas por modo y **selector manual de calidad de render** porque `isNonRealtime()` no es fiable. Las funciones neuronales, preferiblemente solo en render offline. |
| **D-019** (datasets: VocalSet, MIR-1K, NUS-48E) | Candidatos iniciales | MIR-1K **sin licencia encontrada** y NUS-48E **solo investigación** [Secundaria]. Priorizar **Vocadito (CC BY)**, **Dagstuhl ChoirSet y ESMUC** (armonías SATB reales), M4Singer/GTSinger (NC, uso interno) y **audio sintético propio** para acordes y para los géneros sin cobertura. |
| **D-005 / D-006** (interno; GPL permitido; solo gratis) | GPL aceptable internamente | Adoptar una **política "permisiva por defecto"**: Rubber Band, aubio, Essentia, NNLS y openvpi solo como referencia de laboratorio, nunca en el binario. Inventariar **pesos** además de código. |
| **D-009** (Win VST3 + Standalone → CLAP → Mac) | Orden de plataformas | Mantener, pero **adelantar la prueba de host** (PoC-9) incluyendo Logic con `aumf`: la decisión `aufx` / `aumf` / doble componente condiciona el diseño de buses desde el principio. |
| **D-010** (mono por defecto) | Mono + estéreo | Mantener; en CLAP **no declarar *in-place*** el par mono → estéreo (fallo conocido en clap-validator). |
| **D-015** (MIDI canales 1–4) | MIDI directo | Mantener, pero considerar el MIDI como fuente "frágil" en 3 de los DAW principales: guía de enrutado por DAW y fallback visible a la progresión. |
| **D-021** (toolchain JUCE / MSVC) | Recomendada | Mantener JUCE (Starter); **fijar la versión** comprobando el conflicto 9.0.4 / 9.0.7 y el soporte de JUCE 9 en clap-juce-extensions; añadir un **preset Clang** para RTSan (MSVC no lo soporta). |
| **D-022** (hasta 96 kHz) | Soporte de 44,1–96 kHz | Mantener, sabiendo que las latencias de PSOLA y del análisis se miden en muestras por periodo: a 96 kHz el coste se duplica sin mejorar la latencia en ms (Rubber Band no mejora por encima de 48 kHz). Probar CPU a 96 kHz. |
| **D-008** (sin GPU garantizada) | Gama media 2021+ | Coherente con LIVE DSP; implica que **VOICE CLONE / INDEPENDENT neuronales serán lentos** (render offline en CPU). Medir el RTF real en M1 e i5-11. |
| **D-016 / D-013** (4 alternativas; jerarquía) | Confirmadas | Respaldadas: no hay precedente en el mercado (diferenciador) y TC-Helicon valida la idea de prioridades. Sin cambios. |

---

## 6. Huecos de investigación no cubiertos

Todas las notas registran que la investigación **se interrumpió por un límite de uso** y que varias fuentes (PDF) no se pudieron leer. Los huecos son estos:

| Área | Hueco / dato no verificado |
|---|---|
| F0 | Sin benchmark de **precisión frente a longitud de ventana** (10/20/40 ms) en voz cantada; sin latencia de inferencia **por frame** en CPU; no se leyeron Real-Time SWIPE (CMMR 2025) ni EURASIP 2016 (1,1× periodo); sin benchmarks de voz susurrada o portamento; sin replicación independiente del ranking de lars76; sin sistema abierto de "singing-to-notes" en tiempo real evaluado; cifras de Tony (COnPOff) no obtenidas. |
| F0, licencias | PESTO, Basic Pitch, pesos de FCPE, LEAF (solo según el foro), plugin Vamp pYIN (¿GPL?), RMVPE (ambigua); herencia NC de los pesos de SwiftF0. |
| Acordes | WCSR de Chordino, madmom y autochord sin fuente primaria; **ninguna comparación causal frente a offline** del mismo modelo; ninguna cifra de CPU de modelos ACE en Apple Silicon ni x86 gama media; FifthNet online (EUSIPCO 2023) y el paper de audio sintético (arXiv 2508.05878) no extraídos; el identificador **arXiv 2609.35397** no se verificó de forma independiente; MIREX ACE reciente no encontrado; licencias de GuitarSet, RWC, JAAH e Isophonics. |
| Melodía → acordes | Sin evaluación sobre **audio cantado** (todo es simbólico); sin priors de transición por género publicados. |
| DSP | Sin latencia medida de ningún harmonizer PSOLA; sin fuentes de GCI (DYPSA, SEDREAMS, ZFF); sin calidad cuantitativa de PSOLA frente a PV por intervalo (el rango de ±5–7 semitonos está sin verificar); latencia de Signalsmith y de WORLD sin cifras; licencia de WORLD y de STRAIGHT; Elastique no evaluado; sin estudios sobre la acumulación de artefactos con N voces. |
| Neuronal | Sin cifras de RVC o DDSP-SVC en CPU de gama media ×4; sin SVC de canto en streaming < 50 ms; licencias de RVC, Seed-VC, so-vits-svc, BigVGAN, Vocos, ContentVec/HuBERT/Whisper y VCTK; cifras de Vocoflex (página con 403); números del paper DAFx26 sobre Apple Silicon (timeout); licencia de anira en el repo; licencias de ONNX Runtime y LibTorch [No verificado]. |
| Armonización | No se leyeron los manuales de Antares Harmony Engine ni el texto completo de BacHMMachine; rangos SATB y Huron sin verificar; sin literatura de N-best diverso (Diverse Beam Search, DPP); **sin estudios de escucha** sobre cuántas alternativas son útiles o sobre paralelo frente a estático en notas de paso; reggaetón, techno y amapiano sin fuentes de arreglo. |
| Formatos / DAW | **Reaper, Bitwig y Studio One sin investigar**; Logic 11/12 con `aumf` multi-salida sin confirmar; sin datos de 2025–2026 sobre latencia dinámica (todo es de JUCE 4/5); fiabilidad de `isNonRealtime()` por DAW; cabeceras oficiales de `audio-ports.h` y de los buses VST3 no leídas; acuerdo propietario de ASIO no leído entero; límites de canales de la standalone de JUCE 8. |
| Datasets | Licencias oficiales de VocalSet, MIR-1K, JVS-MuSiC, Dagstuhl, ESMUC, Opencpop y OpenSinger sin confirmar; sin búsqueda de MIR-ST500, PTDB-TUG, MDB-stem-synth, iKala, DAMP, CSD; condiciones de ccMixter y FMA; **ningún dataset de voz en español ni en lenguas sudafricanas**; idoneidad de ViSQOL para canto; sin métricas publicadas de "calidad de armonía". |
| Librerías | Versión exacta de JUCE 9 (conflicto 9.0.4 / 9.0.7); último commit de clap-juce-extensions; licencias de nih-plug, CLAP SDK, AU SDK, Signalsmith DSP, pffft, Eigen, xsimd, Highway, moodycamel, crill, choc, farbot (solo vía agregador) y clap-validator; soporte de RTSan en Windows y en Apple Clang; ninguna librería C++ de teoría musical evaluada. |
| Mercado / IP | Multi-out de Harmony Engine Evo, Waves Harmony y Auto-Tune Pro 11 sin confirmar en manuales; contradicción sobre el disparo por notas MIDI en Auto-Tune Pro 11; afirmaciones de RysUpHarmony sin confirmación independiente; latencia de Antares (0,84 ms) solo como afirmación del fabricante en prensa; Roland VT-4, Melodyne, Little AlterBoy, Manipulator, Vielklang y Logic Pro 12 sin investigar; **vigencia y titularidad de las patentes** (Sing Trix/Freemode, IVL, Antares) sin revisar. |

---

## Conclusión

La investigación cambia la pregunta del proyecto. La duda ya no es *si* se puede generar armonía vocal local en tiempo real (el mercado lo hace desde hace años con DSP), sino **dónde poner la inteligencia**. Para VocalChief la respuesta es colocarla en la capa simbólica, que es barata y causal, y no en la capa de audio neuronal, que hoy es lenta. Separar la latencia de audio de la latencia de decisión es la idea que hace compatible un objetivo LIVE ambicioso con una armonía rica: el audio sigue a la lead al instante y la "inteligencia" llega con unos milisegundos o un beat de retraso, sin que se oiga. También da la vuelta a la mayor debilidad técnica del modo Auto: si la voz sola no permite deducir acordes, la jerarquía de fuentes y la sincronización al beat convierten esa limitación en un comportamiento predecible.

El factor que más condicionará el éxito no es algorítmico, sino de integración y de datos. El enrutado de MIDI y multi-salida en los DAW decidirá si los diferenciadores (MIDI directo, 5 stems) llegan al usuario, y las licencias no comerciales de datasets y pesos determinarán cuánto del trabajo de la Etapa 4 sería reutilizable en un hipotético producto comercial. Conviene, por tanto, que la Etapa 4 empiece por la prueba de host (PoC-9) y el PSOLA/F0 en voces graves (PoC-1/3), porque son las dos piezas capaces de invalidar decisiones de la Fase Cero, mientras que el motor armónico, el verdadero producto, apenas tiene riesgo técnico.

---

## 7. Bibliografía y enlaces

**Detección de F0 y notas**
- SwiftF0 — [arXiv 2508.18440](https://arxiv.org/html/2508.18440v1) · [github.com/lars76/swift-f0](https://github.com/lars76/swift-f0)
- Pitch Benchmark v2.1 — [github.com/lars76/pitch-benchmark](https://github.com/lars76/pitch-benchmark)
- PESTO (TISMIR 2025) — [arXiv 2508.01488](https://arxiv.org/html/2508.01488v2) · [github.com/tpt-adasp/pesto](https://github.com/tpt-adasp/pesto)
- FCPE — [arXiv 2509.15140](https://arxiv.org/html/2509.15140v1) · RMVPE — [Interspeech 2023](https://www.isca-archive.org/interspeech_2023/wei23b_interspeech.pdf)
- McLeod, tesis MPM — [PDF](https://www.cs.otago.ac.nz/graphics/Geoff/tartini/papers/Philip_McLeod_PhD.pdf)
- JUCE forum, "Lowest-latency real-time pitch detection" — [p.1](https://forum.juce.com/t/lowest-latency-real-time-pitch-detection/51741) · [p.2](https://forum.juce.com/t/lowest-latency-real-time-pitch-detection/51741?page=2)
- Real-Time SWIPE (CMMR 2025) — [PDF](https://audiolabs-erlangen.com/content/05_fau/assistant/00_balke/01_publications/2025_MeierSSMB_RealTimeSWIPE_CMMR.pdf)
- Li, Demirel, Proutskova, Dixon (Tony/pYIN) — [PDF](https://webspace.eecs.qmul.ac.uk/s.e.dixon/pub/2021/LiDemirelProutskovaDixon-NLP4MusA2021.pdf) · Transcripción de canto — [arXiv 2405.09940](https://arxiv.org/html/2405.09940v2)
- Waves Tune Real-Time — [Sound On Sound](https://www.soundonsound.com/reviews/waves-tune-real-time)
- aubio — [aubio.org](https://aubio.org/) · cycfi Q — [github.com/cycfi/q](https://github.com/cycfi/q)

**Acordes y tonalidad**
- ChordFormer — [arXiv 2502.11840](https://arxiv.org/html/2502.11840v1) · Kim & Park 2026 — [arXiv 2604.24386](https://arxiv.org/html/2604.24386) · BTC — [arXiv 1907.02698](https://arxiv.org/pdf/1907.02698) · [pesos BTC](https://huggingface.co/cstr/btc-chords-GGUF)
- Tesis "Chord Recognition with Deep Learning" — [arXiv 2512.22621](https://arxiv.org/html/2512.22621)
- NNLS Chroma / Chordino — [code.soundsoftware.ac.uk](https://code.soundsoftware.ac.uk/projects/nnls-chroma) · Essentia licensing — [essentia.upf.edu](https://essentia.upf.edu/licensing_information.html) · madmom — [GitHub](https://github.com/CPJKU/madmom)
- Real-Time Chord Recognition (ICMC 2009) — [enlace](https://quod.lib.umich.edu/i/icmc/bbp2372.2009.019/--real-time-chord-recognition-for-live-performance?view=image) · FifthNet online — [EUSIPCO 2023](https://eurasip.org/Proceedings/Eusipco/Eusipco2023/pdfs/0000141.pdf)
- Key CNN — [arXiv 1808.05340](https://ar5iv.labs.arxiv.org/html/1808.05340) · [arXiv 1706.02921](https://ar5iv.arxiv.org/html/1706.02921)
- Armonización desde melodía — [arXiv 2001.02360](https://arxiv.org/pdf/2001.02360.pdf) · [arXiv 2105.05385](https://arxiv.org/pdf/2105.05385v1.pdf) · [BACHI arXiv 2510.06528](https://arxiv.org/html/2510.06528v1)
- HS-TasNet — [arXiv 2402.17701](https://arxiv.org/html/2402.17701v1) · RT-STT — [arXiv 2511.13146](https://arxiv.org/html/2511.13146v1) · Transcripción de piano en tiempo real — [arXiv 2509.07586](https://arxiv.org/html/2509.07586v1)
- ChoCo — [GitHub](https://github.com/smashub/choco) · McGill Billboard — [DDMAL](https://ddmal.music.mcgill.ca/research/The_McGill_Billboard_Project_(Chord_Analysis_Dataset))

**Transformación vocal DSP**
- Rubber Band — [integration guide](https://breakfastquay.com/rubberband/integration.html) · [licencia](https://breakfastquay.com/rubberband/license.html)
- Signalsmith Stretch — [GitHub](https://github.com/Signalsmith-Audio/signalsmith-stretch) · Bungee — [GitHub](https://github.com/bungee-audio-stretch/bungee) · SoundTouch — [surina.net](https://www.surina.net/soundtouch/)
- JUCE forum, pitch-shifting de baja latencia — [hilo](https://forum.juce.com/t/looking-for-a-timestretching-pitchshifting-library-that-has-very-low-latency/45404)
- Laroche & Dolson 1999 — [PDF](https://www.ee.columbia.edu/~dpwe/papers/LaroD99-pvoc.pdf) · 1997 — [PDF](https://www.ee.columbia.edu/~dpwe/papers/LaroD97-phasiness.pdf) · Phase Vocoder Done Right — [arXiv 2202.07382](https://arxiv.org/pdf/2202.07382)
- WORLD — [IEICE 2016](https://www.jstage.jst.go.jp/article/transinf/E99.D/7/E99.D_2015EDP7457/_article) · [APSIPA 2020](https://webdev.apsipa.org/proceedings/2020/pdfs/0000821.pdf)
- D'Amario et al. (asincronía) — [PLOS ONE / PMC](https://pmc.ncbi.nlm.nih.gov/articles/PMC6561579) · Pitch scatter — [Frontiers 2023](https://frontiersin.org/articles/10.3389/fpsyg.2023.1220904/pdf) · Chandna et al. — [arXiv 2009.09875](https://arxiv.org/abs/2009.09875)
- Patentes — [USPTO 8168877](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/8168877) · [US8618402](https://patents.google.com/patent/US8618402)

**Generación vocal neuronal y runtimes**
- Seed-VC — [README](https://raw.githubusercontent.com/Plachtaa/seed-vc/main/README.md) · RVC — [README](https://raw.githubusercontent.com/RVC-Project/Retrieval-based-Voice-Conversion-WebUI/main/docs/en/README.en.md) · DDSP-SVC — [GitHub](https://github.com/yxlllc/DDSP-SVC)
- LLVC — [arXiv 2311.00873](https://arxiv.org/abs/2311.00873) · Conan — [arXiv 2507.14534](https://arxiv.org/html/2507.14534v2) · SynthVC — [arXiv 2510.09245](https://arxiv.org/abs/2510.09245v1) · StreamVC — [arXiv 2401.03078](https://arxiv.org/abs/2401.03078) · LHQ-SVC — [HF papers](https://huggingface.co/papers/2409.08583)
- RAVE — [arXiv 2111.05011](https://arxiv.org/pdf/2111.05011) · BRAVE — [arXiv 2503.11562](https://arxiv.org/html/2503.11562v2) · openvpi/vocoders — [GitHub](https://github.com/openvpi/vocoders)
- anira — [arXiv 2506.12665](https://arxiv.org/abs/2506.12665) · [docs](https://anira-project.github.io/anira) · RTNeural — [arXiv 2106.03037](https://arxiv.org/pdf/2106.03037) · DAFx26 Apple Silicon — [PDF](https://www.dafx.de/paper-archive/2026/papers/DAFx26_paper_16.pdf) · ONNX Runtime DirectML — [NuGet](https://feed.nuget.org/packages/Microsoft.ML.OnnxRuntime.DirectML/)

**Armonización y teoría**
- Voice leading — [Wikipedia](https://en.wikipedia.org/wiki/Voice_leading) · Nonchord tone — [Wikipedia](https://en.wikipedia.org/wiki/Nonchord_tone) · Tymoczko — [Physics Today](https://physicstoday.aip.org/news/good-music-unfolds-in-small-steps) · [AMS abstract](https://community.ams.org/amsmtgs/2113_abstracts/1001-05-156.pdf) · [gist L1](https://gist.github.com/xavriley/1ea12a3d319dfcf86152)
- AI Harmonizer (NIME 2025) — [arXiv 2506.18143](https://arxiv.org/html/2506.18143v1) · DeepBach — [arXiv 1612.01010](https://arxiv.org/pdf/1612.01010) · Coconet — [coconets.github.io](https://coconets.github.io) · BacHMMachine — [arXiv 2109.07623](https://arxiv.org/abs/2109.07623) · AccoMontage2 — [arXiv 2209.00353](https://arxiv.org/pdf/2209.00353) · Restricciones de acorde — [arXiv 2512.07627](https://arxiv.org/html/2512.07627v1)
- Hashed beam search — [arXiv 1808.05335](https://arxiv.org/pdf/1808.05335) · Beam con diversidad — [arXiv 2511.19342](https://arxiv.org/pdf/2511.19342)
- Arreglo vocal — [Kimbra/Soundfly](https://flypaper.soundfly.com/write/kimbra-7-different-roles-for-background-vocals/) · [Deke Sharon (MIT ESP)](https://esp.mit.edu/download/e2c4cb1a5eefa2578a9e5d4d5cb1d3d2/P753_Deke_Sharons_10_Step_Arranging_Manual.pdf) · [Splice](https://splice.com/blog/vocal-layering-techniques/) · [Music Production Wiki (góspel)](https://musicproductionwiki.com/articles/how-to-make-gospel-music)
- TC-Helicon VoicePro — [manual](https://www.manualsdir.com/manuals/713421/tc-helicon-voicepro.html?page=43) · Antares Harmony Engine — [manual](https://autotune.sfo2.digitaloceanspaces.com/Manuals/Harmony-Engine-User-Guide.pdf)

**Formatos, DAW, licencias de framework**
- VST 3.8 MIT — [nota de prensa](https://ocl-steinberg-live.steinberg.net/_storage/asset/819253/storage/master/Press%20Release%20-%202025-10-29%20-%20VST%203.8%20-%20EN.pdf) · [licencia VST3](https://steinbergmedia.github.io/vst3_dev_portal/pages/VST+3+Licensing/VST3+License) · ASIO — [FAQ](https://forums.steinberg.net/t/asio-sdk-proprietary-licensing-faq/1044024) · [Libre Arts](https://librearts.org/2025/11/steinberg-relicenses-vst3-and-asio/)
- JUCE — [get-juce](https://juce.com/get-juce/) · clap-juce-extensions — [GitHub](https://github.com/free-audio/clap-juce-extensions) · iPlug2 — [iplug2.github.io](https://iplug2.github.io) · nih-plug — [GitHub](https://github.com/robbert-vdh/nih-plug)
- CLAP mono → estéreo — [nice-plug #84](https://codeberg.org/RustAudio/nice-plug/issues/84) · CLAP render — [render.h](https://github.com/free-audio/clap/blob/main/include/clap/ext/render.h) · JUCE AudioProcessor — [docs](https://docs.juce.com/master/classAudioProcessor.html)
- Logic multicanal — [Apple](https://support.apple.com/guide/logicpro/multichannel-effects-overview-lgcp31f8676a/mac) · coreaudio-api 2007 — [hilo](https://lists.apple.com/archives/coreaudio-api/2007/Apr/msg00021.html) · FL multi I/O — [Image-Line](https://www.image-line.com/fl-studio-news/multi-input-output-plugins) · Ableton routing — [manual](https://www.ableton.com/en/live-manual/12/routing-and-i-o)
- Latencia dinámica (JUCE forum) — [crash Ableton](https://forum.juce.com/t/bug-setlatencysamples-crashes-ableton-live-10-vst3-fixed/40216) · [automatización](https://forum.juce.com/t/audioprocessor-setlatencysamples-disables-automation-in-ableton-vst-au/24057) · [Studio One](https://forum.juce.com/t/vst3-latency-reporting-in-presonus-studio-one-fails/28249) · [Reaper](https://forum.juce.com/t/prevent-click-when-changing-latency-with-setlatencysamples/29846)
- RTSan — [Clang docs](https://clang.llvm.org/docs/RealtimeSanitizer.html) · clap-validator — [GitHub](https://github.com/robbert-vdh/clap-validator)

**Datasets y evaluación**
- VocalSet — [Zenodo](https://doi.org/10.5281/zenodo.1193957) · Vocadito — [Zenodo](https://zenodo.org/records/5557945) · M4Singer — [NeurIPS 2022](https://papers.neurips.cc/paper_files/paper/2022/file/2de60892dd329683ec21877a4e7c3091-Paper-Datasets_and_Benchmarks.pdf) · GTSinger — [HF](https://huggingface.co/datasets/YGGYY/GTSinger/blob/main/README.md)
- Dagstuhl ChoirSet — [Zenodo](https://zenodo.org/record/4608395) · ESMUC Choir — [Zenodo](https://zenodo.org/records/5848990) · MUSDB18 — [SigSep](https://sigsep.github.io/datasets/musdb.html) · MoisesDB — [GitHub](https://github.com/moises-ai/moises-db) · Cambridge-MT — [FAQ](https://cambridge-mt.com/ms/mtk-faq)
- Tablas de datasets — [ISMIR 2023](https://archives.ismir.net/ismir2023/paper/000091.pdf) · [SingNet](https://arxiv.org/html/2505.09325v1) · [Synthetic Singers 2026](https://arxiv.org/pdf/2601.13910)
- Métricas — [SVCC 2023](https://arxiv.org/pdf/2306.14422) · [ITU-R BS.1534](https://www.itu.int/rec/R-REC-BS.1534) · [ViSQOL](https://github.com/google/visqol)

**Mercado y propiedad intelectual**
- Waves Harmony — [SOS](https://www.soundonsound.com/reviews/waves-harmony) · [MusicRadar](https://musicradar.com/reviews/waves-harmony) · [Waves forum](https://forum.waves.com/t/intelligent-harmony-from-analog-instrument-input-in-real-time/10634)
- Antares — [KVR Harmony Engine Evo](https://www.kvraudio.com/news/antares_audio_technologies_releases_harmony_engine_evo_vocal_modeling_harmony_generator_12058) · [SOS Auto-Tune Pro 11](https://www.soundonsound.com/reviews/antares-auto-tune-pro-11) · [MusicRadar](https://musicradar.com/news/antares-auto-tune-pro-11)
- iZotope Nectar 4 — [SOS](https://soundonsound.com/reviews/izotope-nectar-4-advanced) · Neural DSP Mantra — [SOS](https://www.soundonsound.com/reviews/neural-dsp-mantra) · Eventide — [Quadravox](https://www.eventideaudio.com/plug-ins/quadravox) · [soporte diatónico](https://eventideaudio.com/?p=124722)
- TC-Helicon VoiceLive Play GTX — [manual](https://www.adorama.com/col/productManuals/TCE996356005.pdf) · Boss VE-500 — [Roland](https://www.roland.com/us/company/press_releases/2018/BOSS-ANNOUNCES-VE-500-VOCAL-PERFORMER-PEDAL/?lang=en-US) · RysUpHarmony — [blog del fabricante](https://rysupaudio.com/blogs/news/best-vocal-harmony-plugins-2026) · Kits.ai — [Harmony Generator](https://kits.ai/tools/harmony-generator)
- Patentes — [IVL (Justia)](https://patents.justia.com/assignee/ivl-technologies-ltd) · [EP0648365](https://data.epo.org/publication-server/rest/v1.2/patents/EP0648365NWA1/document.html) · [US8847056](https://patents.google.com/patent/US8847056) · [US10283099](https://patents.google.com/patent/US10283099) · [US7985917](https://patents.google.com/patent/US7985917)
