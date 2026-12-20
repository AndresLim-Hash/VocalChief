# Armonización vocal: teoría, práctica por géneros y algoritmos (para el motor de VocalChief)

> Notas de investigación, Etapa 1 (fecha: 2026-12-20). La sesión se cortó por un límite de uso y luego siguió con pocas llamadas. Por eso varias fuentes primarias (manuales en PDF, papers completos) no se pudieron leer enteras. Cada caso se indica en "Gaps".
> Convención: **Cited Findings** = hecho con fuente verificada en esta sesión. **Inferences** = deducción propia o conocimiento general de teoría musical sin fuente verificada aquí. Hay que tratarlas como hipótesis de diseño.

## 1. Teoría básica para armonizar voces cantadas (escalas, acordes, voicings, conducción de voces, contrapunto, rangos)

### Takeaway
Las reglas que más pesan en armonías **cantadas** son estas. Líneas por grado conjunto y fáciles de cantar. Conservar las notas comunes y moverse la distancia mínima. Evitar cruces de voces. Evitar paralelas de unísono, 5ª y 8ª cuando se busca independencia. Tratar bien las notas de tendencia. El propio medio vocal hace los saltos más caros que en un instrumento. Para un motor de armonías de *backing vocals*, además, las paralelas (3as, 6as, 8as) suelen ser **deseables**: buscan fusión, no independencia contrapuntística.

### Cited Findings
- La conducción de voces de práctica común pide líneas "primarily conjunct (stepwise)". Pide evitar saltos difíciles de cantar, compensar un salto con movimiento contrario y resolver bien las notas de tendencia, sobre todo la sensible. — [Wikipedia: Voice leading](https://en.wikipedia.org/wiki/Voice_leading)
- "Ley del camino más corto" (Dürrnberger): conservar las notas comunes y mover cada voz la menor distancia posible. Si no hay nota común, usar movimiento contrario. — [Wikipedia: Voice leading](https://en.wikipedia.org/wiki/Voice_leading)
- Regla de fluidez melódica (Schenker): tras un salto viene un paso o un cambio de dirección. — [Wikipedia: Voice leading](https://en.wikipedia.org/wiki/Voice_leading)
- El cruce de voces se evita salvo para crear interés melódico. Se evitan las paralelas de unísono, 5ª y 8ª, y las "ocultas", sobre todo cuando la voz superior salta. Las voces paralelas tienden a **fundirse en un solo timbre**: por eso el contrapunto las evita y la orquestación o el registro de órgano las aprovecha. — [Wikipedia: Voice leading](https://en.wikipedia.org/wiki/Voice_leading)
- En el estilo barroco las voces externas saltan más y las internas se mueven por grado o repiten notas comunes. — [Wikipedia: Voice leading](https://en.wikipedia.org/wiki/Voice_leading)
- El medio de interpretación importa: "singing a large leap may be harder than playing it on piano". — [Wikipedia: Voice leading](https://en.wikipedia.org/wiki/Voice_leading)
- Tymoczko modela los acordes como puntos de un espacio geométrico (orbifold) y la conducción de voces como un desplazamiento entre puntos. Los acordes de 2 notas viven en una banda de Möbius, y eso permite cuantificar la "eficiencia" de cualquier enlace. — [Physics Today: "Good music unfolds in small steps"](https://physicstoday.aip.org/news/good-music-unfolds-in-small-steps)
- Las conducciones de voces mínimas conservan el orden escalar, es decir, no tienen cruces de voces en el espacio de clases de altura (Tymoczko, resumen AMS). — [AMS abstract](https://community.ams.org/amsmtgs/2113_abstracts/1001-05-156.pdf)
- Manuales y cursos de arreglo a cappella (Sharon y Bell, *A Cappella Arranging*) tratan rangos, conducción de voces, voicings, líneas de bajo y fondos detrás de un solista. Berklee incluye "guide tone lines and voice leading" y "thickening the harmonic texture" en su curso de arreglo vocal contemporáneo. — [Singers.com: A Cappella Arranging](https://singers.com/7809b/Deke-Sharon-and-Dylan-Bell/A-Cappella-Arranging); [Berklee Online: Contemporary Vocal Arranging](https://online.berklee.edu/courses/contemporary-vocal-arranging)
- Una guía de arreglo coral recomienda variar el espaciado entre voces y pasar de espaciados homogéneos a heterogéneos para destacar una voz. — [NAU: Choral Arranging and Composition](https://jan.ucc.nau.edu/krr2/choralcomp.html)
- Sharon (10 pasos) desaconseja más de dos partes por pentagrama, porque a los cantantes les cuesta seguir su parte dentro de un cluster. Indicio de que la legibilidad de cada línea importa. — [Deke Sharon's 10 Step Arranging Manual (MIT ESP)](https://esp.mit.edu/download/e2c4cb1a5eefa2578a9e5d4d5cb1d3d2/P753_Deke_Sharons_10_Step_Arranging_Manual.pdf)

### Inferences
- **Diatónico frente a cromático.** Para un armonizador en vivo, la base es la armonización diatónica por escala (3as y 6as diatónicas sobre la melodía). Es la que menos riesgo tiene. La armonización por acorde (cada voz toma un tono del acorde vigente) es la que suena "correcta" cuando se conoce la progresión. Las alteraciones cromáticas (dominantes secundarias, intercambio modal) solo deben aparecer si las impone la fuente armónica (MIDI, progresión o manual), no inventadas por el modo Auto.
- **Tonos del acorde frente a extensiones.** Para tríadas, usar fundamental, 3ª y 5ª. Para un "color" mayor, añadir 7ª o 9ª en una voz interna y nunca en la voz más grave de las armonías. Conviene omitir primero la 5ª (es la menos informativa) y no doblar la 3ª en acordes mayores con función dominante (sensible). La 11ª natural sobre un acorde mayor choca con la 3ª: se evita o se convierte en sus4.
- **Voicing cerrado frente a abierto.** Close (todas las voces dentro de una octava) da el sonido clásico de "stack" pop/R&B y funde mejor. Open/drop-2 da más aire y claridad con 4 voces o en registros graves.
- **Rangos.** Hay que limitar cada voz generada a un rango cantable relativo al lead (por ejemplo ±1 octava) y a la tesitura absoluta del cantante. Los saltos >5ª en voces internas tienen coste alto. Rangos SATB de referencia habituales (sin fuente verificada en esta sesión): S ≈ C4–G5, A ≈ G3–C5 (o F3–D5), T ≈ C3–G4, B ≈ E2–C4. Espaciado: ≤ 8ª entre voces adyacentes superiores, el bajo puede alejarse más.
- **Para armonías cantadas detrás de un lead (no coral independiente).** Las paralelas de 3ª, 6ª y 8ª son el lenguaje del género. Las 5as paralelas se aceptan como color (power-chord vocal o estilo electrónico). La regla de "evitar paralelas" debe ser un **peso configurable** por estilo, no una restricción dura.
- **Notas comunes.** Mantenerlas en la misma voz es la mayor fuente de continuidad entre acordes y la base natural de la función de coste.

### Gaps
- No pude leer un texto con rangos SATB y reglas de espaciado exactas (Open Music Theory devolvió 403). Los rangos de arriba son conocimiento general y conviene verificarlos con un texto de armonía.
- No pude verificar los principios perceptivos de Huron (*Voice Leading: The Science Behind a Musical Art*: toneness, minimum masking, tonal fusion, pitch proximity). Solo aparece citado como lectura en la Wikipedia.
- No se consultó directamente *A Geometry of Music* ni el paper de *Science* de 2006.

## 2. Cómo se arreglan los coros y armonías en pop, R&B/soul, urbano/hip-hop/trap, reggaetón, house/electrónica y amapiano

### Takeaway
La práctica documentada es sobre todo de productores, no académica. R&B y góspel trabajan con stacks densos (3–4 partes clásicas, 6+ en góspel contemporáneo, hasta 20+ capas en R&B/pop moderno) y llamada-respuesta. Hip-hop y trap usan dobles al unísono y a la octava, más ad-libs, más que armonías por terceras. En amapiano y house dominan los *vocal chops* afinados y los cantos tipo grupo. Para reggaetón no encontré fuentes sobre arreglo de coros. VocalChief necesita "estilos" que cambien densidad, intervalos y rol, no solo el acorde.

### Cited Findings
- **Funciones de los coros (Kimbra).** (1) enfatizar momentos, (2) crear "acordes vocales" tipo pad, (3) ostinato repetido, (4) rellenos y contramelodías en los huecos del lead, (5) moverse en bloque con el lead y la misma letra, (6) atmósfera procesada, (7) frases habladas o rítmicas para subir la energía. — [Soundfly Flypaper: Kimbra's 7 Different Roles for Background Vocals](https://flypaper.soundfly.com/write/kimbra-7-different-roles-for-background-vocals/)
- **Góspel.** El tradicional usa armonía a 3–4 partes, a menudo en movimiento paralelo (S/A/T). El contemporáneo usa stacks de 6 o más partes con efecto coro. La llamada-respuesta es típica: el lead canta una frase y los coros responden. — [Music Production Wiki: How to make gospel music](https://musicproductionwiki.com/articles/how-to-make-gospel-music)
- **Góspel/R&B, armonía de base.** Progresiones con acordes extendidos (7as, 9as, 11as), por ejemplo Cmaj9–Am11–Dm9–G13 (I–vi–ii–V). Ojo: describe el teclado, no las voces. — [Music Production Wiki](https://musicproductionwiki.com/articles/how-to-make-gospel-music)
- **R&B/pop moderno.** "often twenty or more layers, sometimes with intricate counterpoint". — [Audio Masterclass: Background vocals made easy](https://www.audiomasterclass.com/blog/background-vocals-made-easy-really)
- **Contraste de timbre.** Tres o cuatro stacks con el mismo brillo saturan, así que conviene contrastar timbres. — [Sweetwater inSync](https://www.sweetwater.com/insync/?p=229177)
- **Tratar los coros como una sección de cuerdas** y tener claro su propósito (Emmavie). — [Audient: Don't Sleep On The Magic of Vocal Arranging](https://audient.com/tutorial/emmavie-vocal-arrangement/)
- **Hip-hop/trap.** Dobles a la octava superior o inferior, grabados o generados con pitch-shift. — [Splice: vocal layering techniques](https://splice.com/blog/vocal-layering-techniques/). En trap los dobles se generan a menudo con plugin doubler. — [Unison Audio](https://unison.audio/?p=914). Capa una octava abajo en palabras clave para dar peso, octava arriba con moderación. — [BChill Mix: Mix vocals like Gunna](https://bchillmix.com/blogs/news/mix-vocals-like-gunna)
- **Dobles frente a ad-libs.** Los dobles se graban dos veces y se apilan. Los ad-libs se graban una sola vez. — [Splice](https://splice.com/blog/?p=31875). Los ad-libs refuerzan el esquema de rima repitiendo el final del verso. — [Production Expert](https://www.production-expert.com/production-expert-1/modern-vocal-recording-techniques-for-rap-pop-and-commercial-music). Los dobles funcionan como ensanchamiento, no compiten con el lead. — [Native Instruments: vocal layering](https://www.native-instruments.com/blogs/blog/vocal-layering)
- **Amapiano.** Chops con afinación ligera y procesados, apilados para sugerir un canto de grupo. — [RouteNote: How to make an amapiano beat](https://create.routenote.com/blog/beatmakers-guide-how-to-make-an-amapiano-beat/). Frases cortas afinadas y hooks de una palabra. Armonía heredada de deep house, kwaito y jazz, con acordes extendidos en Rhodes. — [Violet Recording: How to make amapiano beats](https://violetrecording.com/how-to-make-amapiano-beats/). Unos 110 BPM, con piano eléctrico, cuerdas y synth chords. — [Native Instruments: amapiano](https://www.native-instruments.com/blogs/blog/amapiano-music)
- **House.** Chops vocales estilo bassline house como recurso rítmico-melódico. — [MusicRadar: bassline house vocal chops](https://musicradar.com/how-to/how-to-create-bassline-house-style-vocal-chops)
- **Reggaetón.** Solo encontré material de mezcla (de-essing multibanda, afinación, compresión), nada sobre arreglo de coros. — [Class Central: Waves reggaeton vocals](https://classcentral.com/course/youtube-how-to-mix-vocals-with-extra-reggaeton-flavor-309016)

### Inferences
- **Presets de estilo propuestos** (hipótesis para validar a oído):
  - *Pop*: 3ª arriba y 6ª o 3ª abajo diatónicas, más octava, voicing cerrado, paralelas permitidas, entrar en estribillos.
  - *R&B/Soul/Góspel*: stack cerrado de 3–4 voces con extensiones (add9, 7ª, 11ª en m7 y sus), un cluster con 2ª en voces internas, llamada-respuesta (con retardo y repetición de frase si hay transporte).
  - *Hip-hop/Trap*: unísono doblado (variación de tiempo y afinación), octava -1 en palabras clave, como mucho una 5ª o 3ª, densidad baja.
  - *Reggaetón/urbano latino*: (inferencia, sin fuente) dobles y octavas en el lead, 3as paralelas en estribillos, coros tipo "chant" al unísono.
  - *House/Techno/Electrónica*: 4as y 5as paralelas (sonido "quartal" o "power"), octavas, voicing abierto, posible modo "chord pad" que no sigue el ritmo silábico.
  - *Amapiano*: voces apiladas tipo canto de grupo con acordes extendidos de jazz/deep house (m9, maj7), poca separación de tiempo y vibrato limitado.
- **Densidad y rol** (en bloque, pad, respuesta, doble) son dimensiones tan importantes como la elección de notas. El motor debería exponer "rol" por voz.

### Gaps
- No encontré fuentes que documenten coros en **reggaetón**, **techno** ni **amapiano** con detalle de intervalos. Son prácticas inferidas.
- No encontré entrevistas primarias que detallen voicings de 9ª y 11ª en stacks R&B. Las fuentes hablan del acompañamiento.
- El vídeo de PBS "How do R&B singers create background vocals? ft. Linda Diaz" apareció en la búsqueda pero no se pudo revisar: [PBS](https://www.pbs.org/video/how-do-rb-singers-create-background-vocals-ft-linda-diaz-u1ytjw).

## 3. Enfoques algorítmicos (reglas, restricciones, DP/Viterbi, HMM, geometría de Tymoczko, modelos neuronales) y su idoneidad causal o con look-ahead

### Takeaway
Los modelos neuronales de corales (DeepBach, Coconet, BachBot, AI Harmonizer con Anticipatory Music Transformer) funcionan **offline** y son pesados. El único armonizador vocal ML completo publicado (NIME 2025) tarda unos 6 s por 10 s de audio en una RTX 4090. Para el modo LIVE (≤10 ms), lo adecuado es un motor **simbólico basado en reglas y costes**: candidatos de voicing por acorde más coste de conducción de voces (distancia mínima tipo Tymoczko) y decisión greedy o con un beam pequeño causal. En STUDIO, con progresión conocida, ese mismo grafo se resuelve con **Viterbi/DP con look-ahead**. Los productos comerciales (Antares Harmony Engine, TC-Helicon) usan modos explícitos: intervalo fijo, intervalo de escala, acorde (grados o nombre) y notas MIDI por canal.

### Cited Findings
- **AI Harmonizer (Blanchard, Holt y Paradiso, NIME 2025).** Basic Pitch transcribe el lead a MIDI. Un Anticipatory Music Transformer, afinado sobre 382 corales JSB (base music-medium-800k, anticipación δ = 5 s), genera A, T y B. RMVPE extrae f0 y RVC sintetiza las voces. Cada voz produce una nota por cada nota del lead (mismo onset y duración, solo se muestrea la altura). Funciona offline: menos de 6 s de media para 10 s de entrada en RTX 4090, y mucho más lento en M3 Max. No condiciona por acordes. Limitado a corales de estilo Bach, a canto limpio y a tonalidad occidental. Requiere entrenar un modelo de voz del usuario. Sin métricas cuantitativas de calidad. — [arXiv 2506.18143](https://arxiv.org/html/2506.18143v1); [NIME 2025](https://nime.org/proc/nime2025_84/)
- El mismo paper afirma (según su conocimiento) que no existía un sistema ML extremo a extremo de armonización vocal. Señala que los pedales TC-Helicon requieren fijar la tonalidad a mano y que el harmonizer de Jacob Collier usa un teclado para dictar la armonía. — [arXiv 2506.18143](https://arxiv.org/html/2506.18143v1)
- **DeepBach.** Red de dependencias con muestreo tipo Gibbs. Admite restricciones del usuario (notas, ritmos o cadencias impuestas) y genera reharmonizaciones variadas. **BachBot**: LSTM. En su test de escucha, los oyentes distinguieron BachBot de Bach solo un 1 % por encima del azar. **Coconet**: modelo convolucional de completado de partitura parcial. — [DeepBach arXiv 1612.01010](https://arxiv.org/pdf/1612.01010); [Coconet](https://coconets.github.io); [Tesis BachBot (Liang)](https://www.mlmi.eng.cam.ac.uk/files/feynman_liang_8224771_assignsubmission_file_liangfeynmanthesis.pdf)
- **BacHMMachine (Zhu, Hahn, Mak, Jiang y Rudin, 2021/22).** HMM de transiciones de tonalidad y acorde, combinado con principios de composición ("theory-driven"). Es interpretable y de bajo coste, con calidad comparable según tests de Turing. Un resumen secundario indica que es unas 30 veces más rápido que Coconet. — [arXiv 2109.07623](https://arxiv.org/abs/2109.07623)
- **AccoMontage2 (Yi et al., ISMIR 2022).** Armonización con **programación dinámica** sobre progresiones candidatas y tres niveles de pérdida. A nivel micro mide la disonancia nota a nota entre melodía y acorde (intervalo con la fundamental) y además premia el ajuste de la longitud a las frases. Librería de acordes hasta 9ª con voice leading. Código: github.com/billyblu2000/accomontage2. — [arXiv 2209.00353](https://arxiv.org/pdf/2209.00353)
- **Transformers con restricciones de acorde (2025).** BART y GPT-2 de unos 50M de parámetros, entrenados con 17.476 lead sheets de HookTheory. Las restricciones blandas se cumplen en un 52–63 % de los casos. Con la búsqueda B\* (beam + A\* con backtracking) se llega al 91–99 %, pero con 290–1.925 llamadas al modelo de media y coste exponencial en el peor caso. Los autores lo consideran **no apto para uso real**. Las restricciones reducen la diversidad. — [arXiv 2512.07627](https://arxiv.org/html/2512.07627v1)
- **Chuan (ISMIR 2011).** Comparación de modelos estadísticos y basados en reglas para armonización con estilo de artista. — [ISMIR 2011](https://archives.ismir.net/ismir2011/paper/000073.pdf)
- **Voice leading mínimo (Tymoczko).** La norma L1 ("taxicab") mide el tamaño del enlace. Se rellena una matriz y se recupera el enlace mínimo con *traceback*. El método es fácil de implementar y apto para "time-critical applications such as interactive computer music". Existe un algoritmo de tiempo polinómico para enlaces mínimos (no necesariamente biyectivos) entre acordes arbitrarios. — [Gist xavriley (README cita *The Geometry of Musical Chords*)](https://gist.github.com/xavriley/1ea12a3d319dfcf86152). Nota: el código Ruby del gist usa un mapeo posicional simplificado y no la matriz completa.
- **Antares Harmony Engine.** Tres familias de modos: intervalo (Fixed Interval, Scale Interval), acorde (Chord Degrees, Chord Name) y MIDI (Chord Via MIDI, MIDI Omni, MIDI Channels). En los modos de acorde el usuario elige el acorde y rasgos generales del voicing, y el motor asigna una altura a cada voz. "Inversion" decide qué tono va en la voz grave. "Spread" y "Register" controlan el espaciado y el rango. — [Manual Harmony Engine](https://autotune.sfo2.digitaloceanspaces.com/Manuals/Harmony-Engine-User-Guide.pdf) (contenido según el resumen del buscador, el PDF no se pudo leer)
- **TC-Helicon.** Modos Scalic, Chordal, Shift, (Thicken) y MIDI Notes. Scalic es "más dinámico" porque cada nota de entrada tiene su propia nota de armonía. Chordal da armonías diatónicas "musicalmente correctas" (ejemplo: C mayor, voicing "Up1"). En Notes 4Ch cada voz de armonía se asigna a un canal MIDI. — [VoicePro manual p.43](https://www.manualsdir.com/manuals/713421/tc-helicon-voicepro.html?page=43); [VoicePro p.69](https://www.manualsdir.com/manuals/713421/tc-helicon-voicepro.html?page=69); [Harmony4 Poco manual](https://service-tcgroup.tcelectronic.com/media/Harmony4_Poco_US_v1.1.pdf); [Quintet](https://manualmachine.com/tchelicon/quintet/1803713-user-manual)

### Inferences
- **Arquitectura recomendada (inferencia de diseño).**
  1. **Contexto armónico** por jerarquía Manual > MIDI > Progresión > Auto, que da tonalidad, acorde vigente y escala por segmento.
  2. **Generador de candidatos**: para el acorde y la nota del lead, enumerar voicings de 1–4 voces dentro de los rangos (tonos del acorde más extensiones permitidas por el estilo). El conjunto es pequeño: decenas o cientos de candidatos.
  3. **Función de coste**: distancia L1 de voice leading respecto al voicing anterior, penalización de cruces y de cruce con el lead, paralelas 5ª/8ª con peso según estilo, saltos grandes, voces fuera de rango, extensiones no permitidas, choque de semitono con el lead y premio por notas comunes.
  4. **Búsqueda**: en LIVE, greedy o beam corto **causal** (solo pasado y acorde actual), recalculando solo en el cambio de acorde o de nota del lead. En STUDIO, **Viterbi** sobre todo el grafo de candidatos de la progresión conocida (look-ahead completo), lo que permite preparar resoluciones.
- **Coste computacional.** Con unos 200 candidatos por acorde, la transición candidata a candidata cuesta unas 40.000 evaluaciones simples por cambio de acorde: microsegundos en una CPU 2021+. Cabe sobrado en ≤10 ms y no añade latencia de audio, porque la latencia la domina el pitch-shift y la detección de f0.
- **Los modelos neuronales** (DeepBach, Coconet, AMT) no sirven para LIVE. Como mucho podrían usarse offline en STUDIO para proponer alternativas "estilo coral", con licencia abierta. Para el modo Auto (inferir acordes desde la voz), un HMM o DP tipo BacHMMachine o AccoMontage2 es más ligero que un transformer.
- **Riesgo de ida y vuelta audio→MIDI→audio** (enfoque del AI Harmonizer): para LIVE es mejor desplazar la f0 real del lead por un intervalo (como hacen TC-Helicon y Antares) que resintetizar.

### Gaps
- No pude leer el texto completo de BacHMMachine ni el manual de Antares (los PDF salieron binarios). Faltan los detalles de estados del HMM y de las reglas de voicing internas de Antares (no está claro si hay suavizado de voice leading entre acordes).
- No encontré papers ISMIR específicos sobre **armonización de coros pop en tiempo real**. El AI Harmonizer afirma que no hay un precedente ML completo.
- No se verificó el paper de Huang et al. sobre Coconet (Counterpoint by Convolution, ISMIR 2017). Solo se vio la página del proyecto.

## 4. Generar N alternativas distintas y válidas por acorde con determinismo y continuidad

### Takeaway
No encontré literatura específica sobre "N-best diverso" en armonización. Lo más cercano son técnicas de beam search con poda de soluciones parecidas (hashed beam search) y beam search con un criterio de diversidad. La propuesta para VocalChief es **N-best determinista con restricción de diversidad**: Viterbi o k-best sobre el grafo de voicings, con la condición de que cada alternativa difiera de las anteriores en al menos un eje (tensión, densidad, registro, inversión, movimiento) y desempate por un orden fijo.

### Cited Findings
- El beam search normal tiende a saturarse con soluciones casi idénticas. *Hashed beam search* poda las soluciones similares de menor probabilidad con una función hash propia de la tarea (aplicado a reconocimiento de acordes). — [arXiv 1808.05335](https://arxiv.org/pdf/1808.05335)
- Beam search de dos niveles que ordena candidatos por probabilidad y diversidad y conserva los top-K (generación simbólica con tensión tonal explícita). — [arXiv 2511.19342](https://arxiv.org/pdf/2511.19342)
- El beam search en música tiende a salidas de entropía local baja (repetir una o dos notas). Existe una variante estocástica que elige qué beams conservar según su log-verosimilitud. — [arXiv 1612.00092](https://arxiv.org/pdf/1612.00092)
- Las restricciones duras de acorde reducen la diversidad de las salidas en transformers de armonización. — [arXiv 2512.07627](https://arxiv.org/html/2512.07627v1)
- DeepBach genera reharmonizaciones variadas por muestreo con restricciones. Es una forma de diversidad estocástica, no determinista. — [DeepBach arXiv 1612.01010](https://arxiv.org/pdf/1612.01010)

### Inferences
- **Las 4 alternativas por acorde**, definidas como "perfiles" deterministas, no como muestras aleatorias:
  - **A "Segura"**: solo tonos del acorde, cerrado, mínimo movimiento.
  - **B "Color"**: introduce 7ª o 9ª (o sus2/4) en una voz interna.
  - **C "Abierta"**: drop-2 o voicing abierto, otro registro u otra inversión.
  - **D "Independiente"**: más movimiento contrario y oblicuo, una voz con nota pedal o común sostenida.
  Cada perfil es un vector de pesos distinto en la misma función de coste, así que el resultado es determinista y explicable.
- **Diversidad mínima garantizada.** Tras elegir A, se descartan los candidatos B..D cuya distancia (L1 de alturas más diferencia en el conjunto de clases de altura) a las ya elegidas no supere un umbral. Si no queda ninguno, se relaja el umbral en un orden fijo.
- **Continuidad entre acordes.** Cada alternativa se calcula por Viterbi a lo largo de la progresión con su propio perfil, en STUDIO. En LIVE, desde el voicing que suena en ese momento. Así, al cambiar de alternativa en mitad de la canción, la transición también se puntúa (coste de enlace desde el voicing actual).
- **Determinismo.** Sin aleatoriedad en la selección. Desempate estable (por ejemplo, orden lexicográfico de las alturas MIDI). Si hay "humanización", debe ser sembrada y aplicarse solo a timing y micro-afinación, nunca a la elección de notas.

### Gaps
- No verifiqué el paper original de *Diverse Beam Search* (Vijayakumar et al.) ni literatura sobre DPP (Determinantal Point Processes) para armonía. Faltan fuentes para la diversidad formal.
- Ninguna fuente evaluó con oyentes cuántas alternativas son útiles ni cuán distintas deben ser.

## 5. Tratamiento de notas extrañas al acorde en el lead en vivo (notas de paso, apoyaturas, blue notes, melismas)

### Takeaway
La teoría clasifica las notas extrañas por su posición métrica (acentuadas o no acentuadas) y su resolución. En vivo no se conoce la nota siguiente, así que el motor no puede saber si una nota es de paso. Lo práctico es esto: armonizar por **escala** (paralelismo diatónico) las notas breves o no acentuadas, mantener el **voicing del acorde** (las voces se quedan quietas) ante notas inestables y "suavizar" en el tiempo las decisiones. TC-Helicon documenta precisamente la diferencia entre el modo Scalic (cada nota del lead tiene su armonía, más dinámico) y el modo Chordal (armonías de acorde).

### Cited Findings
- **Tipos de notas extrañas.** No acentuadas: nota de paso, bordadura, escapada, anticipación. Acentuadas: nota de paso o bordadura acentuada, suspensión (4–3, 7–6, 9–8; retardo si resuelve hacia arriba), apoyatura (llega por salto y resuelve por paso). También las dobles bordaduras y el pedal. — [Wikipedia: Nonchord tone](https://en.wikipedia.org/wiki/Nonchord_tone)
- **Scalic frente a Chordal (TC-Helicon).** Scalic genera una armonía única por cada nota de entrada (más dinámico). Chordal da armonías diatónicas correctas según el acorde. — [TC-Helicon VoicePro manual](https://www.manualsdir.com/manuals/713421/tc-helicon-voicepro.html?page=43); [VoiceWorks manual](https://manualmachine.com/tchelicon/voiceworks/1803697-user-manual)
- **AI Harmonizer.** Genera una nota de armonía por cada nota del lead, con el mismo onset y duración, y ese supuesto falla con melismas y canto no limpio (limitación declarada: "cleanly sung input"). — [arXiv 2506.18143](https://arxiv.org/html/2506.18143v1)

### Inferences
- **Clasificación causal aproximada.** Una nota del lead que (a) no es del acorde, (b) dura menos que un umbral (por ejemplo < 1/8 a tempo o < 120–150 ms) o (c) cae en parte débil se trata como **ornamental**. Para ella hay dos opciones: las voces de armonía siguen en paralelo diatónico (estilo Scalic) o se quedan quietas en su tono del acorde (estilo "pad"). Debe ser un parámetro de estilo.
- **Notas largas acentuadas no del acorde** (apoyatura o suspensión): mantener el voicing del acorde vigente y dejar que el lead "resuelva". Si la armonía se moviera en paralelo, los choques se multiplicarían.
- **Blue notes** (b3 o b7 sobre acorde mayor, curvas de f0): cuantizar la detección a la clase de altura más cercana con histéresis, sin transponer la armonía por desviaciones microtonales. Los *bends* del lead se replican en las voces como desplazamiento relativo de f0, no como cambio de nota.
- **Melismas y vibrato.** Hacen falta histéresis y tiempo mínimo de nota antes de cambiar la nota objetivo de la armonía. Si no, las voces "parpadean". En LIVE esto aporta estabilidad sin latencia de audio: el desplazamiento sigue la f0 continua del lead y solo el intervalo objetivo cambia con retardo.
- **Choque de semitono con el lead.** Si la nota del lead cae a un semitono de una voz de armonía (por ejemplo, lead en la 4ª sobre una voz en la 3ª), se mueve temporalmente esa voz (por ejemplo a la 5ª) o se silencia. Es una regla clave para el modo chordal.
- En STUDIO con look-ahead (análisis offline del lead), se puede clasificar correctamente notas de paso y bordaduras viendo la nota siguiente y aplicar resoluciones de suspensión.

### Gaps
- No encontré documentación técnica pública de cómo resuelven los armonizadores comerciales (Antares, TC-Helicon, Eventide) las notas de paso o los umbrales de estabilidad temporal.
- No encontré estudios perceptivos sobre qué estrategia (paralelo frente a estática) prefieren los oyentes con notas de paso en coros pop.
