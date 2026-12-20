# Transformación vocal DSP (no neuronal) para armonías: pitch shifting con preservación de formantes, latencia, CPU y humanización

> Notas de investigación Etapa 1 (dic. 2026). Contexto: VocalChief = generador de 4 armonías a partir de una lead, modo LIVE (≤10 ms de latencia añadida a 48 kHz) y modo HIGH QUALITY/STUDIO (latencia compensada por el DAW + render offline), CPU gama media 2021+, todo local, solo tecnología gratuita/abierta.
> Aviso de método: la sesión de búsqueda se interrumpió por un límite de uso y se completó con un número reducido de consultas. Todo lo que no tiene URL está en "Inferencias" o "Gaps". Lo que procede de conocimiento previo no verificado en esta sesión se marca como tal.

## 1. Métodos de dominio temporal (TD-PSOLA, variantes, WSOLA, detección de pitch marks/GCI) y latencia mínima

### Takeaway
PSOLA es el candidato natural para el modo LIVE: preserva formantes de forma intrínseca y su latencia depende sobre todo del periodo más largo que haya que detectar (regla práctica: unas 2 veces el periodo máximo). Con la regla de 2 periodos, cumplir ≤10 ms solo sale "gratis" para voces agudas. Para voces graves hay que bajar a 1 periodo de lookahead o usar marcas causales/predictivas. WSOLA/SoundTouch no sirve tal cual para LIVE (unos 100 ms).

### Cited Findings
- PSOLA se usa a menudo para remuestrear voz humana por su propiedad inherente de preservar formantes. La patente cita a Keith Lent (1989) como origen — [USPTO, patente 8168877 "Musical harmony generation from polyphonic audio signals"](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/8168877)
- Un proyecto académico de autotune en FPGA (MIT, 2024) describe PSOLA como el algoritmo popular para mantener el timbre al cambiar el pitch. Con ventana de 2048 muestras, el retardo llega a unos 0,09 s a 44,1 kHz. Es una implementación por bloques, no optimizada para latencia — [MIT FPGA 2024, team13 report](https://fpga.mit.edu/videos/2024/team13/report.pdf)
- Estimación (cálculo de un desarrollador, no benchmark): la latencia de PSOLA es de unas 2 veces el periodo máximo detectable. Para D2 (73,42 Hz) da unas 1202 muestras, unos 27,3 ms a 44,1 kHz. Para una soprano con nota mínima C4 (261,63 Hz) da unas 338 muestras, unos 7,7 ms. El mismo hilo propone compartir un único analizador PSOLA entre varios shifters para ahorrar CPU, y advierte que menos latencia suele implicar formantes más distorsionados — [JUCE forum, "Looking for a timestretching/pitchshifting library that has very low latency" (2021–2024)](https://forum.juce.com/t/looking-for-a-timestretching-pitchshifting-library-that-has-very-low-latency/45404)
- En el mismo hilo, otro usuario recomienda para baja latencia snippets enventanados reproducidos a otra velocidad, con correlación de los segmentos solapados para reducir la "phasiness" (es decir, enfoque tipo WSOLA/OLA sincronizado) — [JUCE forum](https://forum.juce.com/t/looking-for-a-timestretching-pitchshifting-library-that-has-very-low-latency/45404)
- SoundTouch: LGPL v2.1, con licencia comercial no-LGPL disponible bajo petición. Latencia de entrada/salida "máx. ~100 ms" (dato del fabricante). Su web no menciona preservación de formantes — [SoundTouch (surina.net)](https://www.surina.net/soundtouch/)
- Varios usuarios midieron latencias de más de 100 ms con SoundTouch y Rubber Band en tiempo real y los consideraron poco adecuados para entradas en vivo. Es un testimonio de 2021 y no especifica la configuración — [JUCE forum](https://forum.juce.com/t/looking-for-a-timestretching-pitchshifting-library-that-has-very-low-latency/45404)

### Inferences
- Cálculo propio a 48 kHz con la regla de 2 periodos:
  - Lead grave masculina con mínimo E2 (82,4 Hz): unos 24 ms.
  - Barítono con mínimo A2 (110 Hz): unos 18 ms.
  - Voz femenina con mínimo G3 (196 Hz): unos 10 ms.

  Por tanto, cumplir ≤10 ms para cualquier lead obliga a un esquema con aproximadamente 1 periodo de lookahead (≤12 ms a 82 Hz, unos 5 ms a 196 Hz) o a colocar las marcas de síntesis de forma causal y predictiva, extrapolando el periodo. Esto es una hipótesis a validar en la PoC.
- Al generar armonías, el pitch shift no cambia la duración. Eso simplifica PSOLA: solo hay que reposicionar granos de 2 periodos con un nuevo espaciado. El intervalo superior está limitado por el solapamiento de granos y el inferior por los huecos entre granos. En la literatura clásica, PSOLA se considera de buena calidad para unos ±5–7 semitonos y empieza a degradarse (formantes "zumbantes", efecto de voz ronca) cerca de la octava. Esto es conocimiento previo no verificado aquí y habría que medirlo en la PoC.
- Una sola detección de pitch y GCI (análisis compartido) alimentando 4 resintetizadores PSOLA es muy barato en CPU. Es probablemente la opción más eficiente para 4 voces en LIVE.
- Las consonantes y la respiración (partes sordas) no tienen periodo. La práctica habitual es pasarlas sin desplazar, o desplazarlas solo con OLA de granos fijos. Hace falta un detector de voicing robusto.
- Sin fuente consultada aquí sobre algoritmos concretos de GCI detection (por ejemplo SEDREAMS/DYPSA/YAGA): hay que buscarlos en una ronda posterior (ver Gaps).

### Gaps
- No encontré ningún plugin o paper con latencia medida de un harmonizer PSOLA en tiempo real. Los números de arriba son cálculos o testimonios.
- No verifiqué en esta sesión papers de GCI detection (DYPSA, SEDREAMS, ZFF), ni su latencia ni su robustez en canto, ni Moulines & Charpentier (1990) como fuente original de TD-PSOLA.
- Falta evidencia cuantitativa de calidad por intervalo (2ª, 3ª, 5ª, octava), con vibrato y portamento, para PSOLA frente a phase vocoder.

## 2. Métodos de dominio frecuencial (phase vocoder, phase locking, transitorios, modelos sinusoidales, envolvente espectral)

### Takeaway
El phase vocoder con phase locking (Laroche-Dolson, 1999) es la base de las librerías modernas (Rubber Band, Signalsmith, Bungee). Da gran calidad en intervalos amplios, pero con ventanas largas: su latencia típica (20–45 ms o más) lo sitúa en el modo STUDIO, no en LIVE. Laroche-Dolson también propusieron trasladar picos individuales a frecuencias arbitrarias, o copiarlos a varias, lo que permite "harmonizing" en el dominio espectral.

### Cited Findings
- Laroche & Dolson, "Improved Phase Vocoder Time-Scale Modification of Audio", IEEE TSAP 7(3), mayo de 1999. Añade dos extensiones al phase vocoder estándar con una mejora de calidad significativa y aproximadamente la mitad de coste computacional. Detecta picos espectrales y bloquea la fase de los bins vecinos a la del pico (identity / scaled phase locking) — [Laroche & Dolson 1999 (PDF, Columbia)](https://www.ee.columbia.edu/~dpwe/papers/LaroD99-pvoc.pdf); [Wikipedia, Phase vocoder](https://en.wikipedia.org/wiki/Phase_vocoder)
- Laroche & Dolson (1997) identificaron la pérdida de coherencia de fase vertical como causa principal del sonido reverberante o "phasy" — [Laroche & Dolson 1997 "phasiness" (PDF)](https://www.ee.columbia.edu/~dpwe/papers/LaroD97-phasiness.pdf); [arXiv 2202.07382 "Phase Vocoder Done Right"](https://arxiv.org/pdf/2202.07382)
- El método de Laroche no conservaba la coherencia vertical en los ataques (onsets). Röbel propuso una solución — [arXiv 2202.07382](https://ar5iv.arxiv.org/html/2202.07382)
- En "New Phase-Vocoder Techniques for Pitch-Shifting, Harmonizing and Other Exotic Effects" (Laroche & Dolson, WASPAA 1999), cada pico puede desplazarse a cualquier frecuencia o copiarse a varias. Esto contrasta con el pitch shift clásico, que multiplica todas las frecuencias por una constante (según un resumen secundario) — [Wikipedia, Phase vocoder](https://en.wikipedia.org/wiki/Phase_vocoder)
- Existe un método de pitch shifting en tiempo real con preservación de formantes basado en phase vocoder (DAFx-07) — [DAFx-07 p007](https://dafx.labri.fr/main/papers/p007.pdf)
- Un plug-in de conversión de voz cantada en tiempo real (DAFx-23) reporta menos de 60 ms de latencia a 44,1 kHz, con post-filtrado que preserva formantes — [DAFx23 paper 21](https://www.dafx.de/paper-archive/2023/DAFx23_paper_21.pdf)

### Inferences
- Para preservar formantes en el dominio frecuencial hay que estimar la envolvente (LPC, cepstrum, true envelope, CheapTrick), dividir el espectro por ella, desplazar y volver a multiplicar por la envolvente original o modificada. Esa misma envolvente permite aplicar offsets de formantes por voz, lo que sirve para diferenciar timbres (ver sección 5).
- Un modelo sinusoidal o armónico+ruido (SMS/HNM) daría control por armónico y tratamiento separado del ruido (respiración, consonantes). Es atractivo para STUDIO y render offline. Es conocimiento previo: no lo verifiqué con fuentes en esta sesión.
- La técnica de "copiar picos a varias frecuencias" sugiere una arquitectura con una STFT compartida y N síntesis, que reduce el coste de las 4 voces en STUDIO.

### Gaps
- No obtuve fuentes primarias verificadas de PVSOLA, true envelope (Röbel & Rodet), SMS (Serra) ni HNM (Stylianou) en esta sesión.
- No hay comparativas medidas de artefactos (metálico, phasy) entre PV con phase locking y PSOLA en voz cantada.

## 3. Vocoders de análisis-síntesis (WORLD, STRAIGHT, HNM): viabilidad en tiempo real y calidad

### Takeaway
WORLD (Morise) es rápido (RTF < 0,1 en síntesis secuencial, sin GPU) y da control explícito de F0, envolvente (CheapTrick) y aperiodicidad (D4C). Es muy adecuado para STUDIO/offline y para manipular formantes y breathiness por voz. No encontré cifras de latencia de extremo a extremo, y sus estimadores trabajan con ventanas largas, así que no es apto para LIVE ≤10 ms sin modificaciones (inferencia).

### Cited Findings
- WORLD es más de 10 veces más rápido que los sistemas anteriores y su RTF indica que es suficiente para procesar en tiempo real (paper original, IEICE 2016) — [IEICE Trans. Inf. & Syst. E99-D(7), Morise et al. 2016](https://www.jstage.jst.go.jp/article/transinf/E99.D/7/E99.D_2015EDP7457/_article)
- Morise (APSIPA 2020) presenta un generador de forma de onda secuencial, que sintetiza a medida que llegan los parámetros. Su RTF fue inferior a 0,1 para voz femenina, en un portátil sin GPU. RTF mide throughput, no latencia — [APSIPA 2020, Morise](https://webdev.apsipa.org/proceedings/2020/pdfs/0000821.pdf)
- La edición D4C de WORLD estima F0, envolvente y aperiodicidad. CheapTrick se describe como un método de envolvente de menor coste que alternativas de alta calidad comparables. Las referencias son CheapTrick (Speech Communication, 2015) y D4C (Speech Communication, 2016) — [IPSJ MUS 2016 (JP)](https://www.isc.meiji.ac.jp/~mmorise/lab/publication/paper/IPSJ-MUS16112020.pdf); [Publicaciones WORLD](https://www.isc.meiji.ac.jp/~mmorise/world/english/publications.html)

### Inferences
- WORLD está diseñado sobre todo para voz hablada. En canto, con vibrato rápido y notas agudas, el estimador de F0 y CheapTrick pueden degradarse (conocimiento general, a validar).
- Rol propuesto en VocalChief: motor de "render STUDIO/offline", con control fino de formantes, aperiodicidad (breathiness) y vibrato re-sintetizado por voz.
- No consulté en esta sesión el estado de licencia de STRAIGHT. WORLD se distribuye como open source (licencia modificada tipo BSD según conocimiento previo, a verificar).

### Gaps
- Latencia medida de WORLD en tiempo real (el informe IPSJ 2016 en japonés puede contenerla, pero no lo leí completo).
- Calidad de WORLD en canto para desplazamientos de más de 5 semitonos.
- No verifiqué la disponibilidad ni la licencia actual de STRAIGHT.

## 4. Librerías disponibles: Rubber Band, Signalsmith Stretch, SoundTouch, Bungee, Elastique y otras

### Takeaway
Ninguna librería abierta de phase vocoder cumple ≤10 ms con buena calidad. Rubber Band R2 con ventana corta (512 muestras, unos 10,7 ms) roza el límite. R3 con ventana corta son 1280 muestras (unos 26,7 ms). Bungee anuncia unos 40 ms. Signalsmith Stretch (MIT, con formantes) y Rubber Band R3 (GPL/comercial) son los candidatos para STUDIO. Para LIVE hará falta un motor propio de tipo PSOLA.

### Cited Findings
- **Rubber Band**:
  - Licencia GPL. Para distribuirlo en una aplicación propietaria hace falta licencia comercial. Última versión v4.0.0, del 25-10-2024, con una nueva API simplificada de pitch shifting — [Rubber Band](https://breakfastquay.com/rubberband/)
  - Engines: `OptionEngineFiner` (R3) y `OptionEngineFaster` (R2). Para voz con CPU limitada recomienda `Finer | ChannelsTogether | WindowShort`. `OptionFormantPreserved` evita el efecto "chipmunk" en voces. Tiene modo `OptionProcessRealTime` — [Rubber Band integration guide](https://breakfastquay.com/rubberband/integration.html)
  - Retardo de inicio (getStartDelay) a 44,1/48 kHz, en muestras:

    | Engine | Ventana | Retardo (muestras) |
    |---|---|---|
    | R2 | Short | 512 |
    | R2 | Default | 1024 |
    | R2 | Long | 2048 |
    | R3 | Short | 1280 |
    | R3 | Default | 2048 |

    Por encima de 48 kHz no se espera mejora — [Rubber Band integration guide](https://breakfastquay.com/rubberband/integration.html)
- **Signalsmith Stretch**:
  - Licencia MIT. Implementa el enfoque final de la charla ADC22 "Four Ways To Write A Pitch-Shifter" (Geraint Luff) — [GitHub signalsmith-stretch](https://github.com/Signalsmith-Audio/signalsmith-stretch); [Charla ADC22](https://classcentral.com/course/youtube-four-ways-to-write-a-pitch-shifter-geraint-luff-adc22-320094); [código de la charla](https://github.com/Signalsmith-Audio/pitch-time-example-code)
  - La latencia se informa con `inputLatency()` y `outputLatency()`. Hay presets `presetDefault`/`presetCheaper` y configuración manual de `blockSamples`/`intervalSamples`. La documentación no da cifras numéricas. `splitComputation` añade un intervalo de latencia a cambio de repartir la CPU — [GitHub](https://github.com/Signalsmith-Audio/signalsmith-stretch)
  - Formantes: `setFormantFactor()` (1,2 equivale a unos 3 semitonos), opción `compensatePitch` y `setFormantBase()`. Según el propio repositorio, esta corrección es menos nítida que métodos monofónicos como PSOLA. Admite desplazamientos de varias octavas. Es computacionalmente pesado y soporta backends FFT IPP, Accelerate y PFFFT — [GitHub](https://github.com/Signalsmith-Audio/signalsmith-stretch)
- **Bungee**:
  - Licencia MPL-2.0. Es un phase vocoder granular, con unos 100 granos por segundo. Su página no da latencia ni menciona formantes. Bungee Pro (comercial) promete mejor timbre vocal y transitorios — [GitHub Bungee](https://github.com/kupix/bungee)
  - Su autor declara unos 20 ms de latencia en los controles y unos 40 ms de entrada a salida. Reducir el paso granular a la mitad reduciría la latencia a la mitad, a costa de los graves y la claridad — [JUCE forum (2024)](https://forum.juce.com/t/looking-for-a-timestretching-pitchshifting-library-that-has-very-low-latency/45404)
  - Un usuario de HISE reporta picos de CPU con Bungee en tiempo real (observación, no benchmark) — [HISE forum](https://forum.hise.audio/post/75912)
- **SoundTouch**: LGPL v2.1, latencia máxima de unos 100 ms y sin preservación de formantes documentada — [SoundTouch](https://www.surina.net/soundtouch/)

### Inferences
- Rubber Band, cálculo a 48 kHz:
  - R2 short: 512 muestras, unos 10,7 ms.
  - R3 short: 1280 muestras, unos 26,7 ms.
  - R3 default: 2048 muestras, unos 42,7 ms.

  Solo R2 short se acerca a 10 ms, y R2 es el engine "Faster", con peor calidad en voz.
- Licencia: el producto es de "uso interno, cerrado". La GPL impone obligaciones sobre todo al distribuir. Usar Rubber Band GPL solo internamente podría ser viable, pero cualquier distribución futura exigiría licencia comercial de pago, incompatible con "solo gratis/abierto". Signalsmith (MIT) y Bungee (MPL-2.0, copyleft por fichero) son más seguros. Esto no es asesoramiento legal.
- Elastique (zplane) es comercial y queda fuera por presupuesto. No lo investigué.
- Propuesta de shortlist para la PoC:
  - LIVE: PSOLA propio con análisis compartido.
  - STUDIO: Signalsmith Stretch con formantes, Rubber Band R3 (`FormantPreserved`) como referencia de calidad, y WORLD para el render offline.

### Gaps
- No hay cifras numéricas de latencia de Signalsmith Stretch con `presetDefault`. Habrá que medir `inputLatency() + outputLatency()` en la PoC.
- No hay benchmarks de CPU comparables (voces por núcleo) para ninguna librería.
- No investigué Elastique, librerías de Rust (timestretch) ni otras alternativas.

## 5. Artefactos: sonido metálico/phasy, chipmunk, consonantes, respiraciones, degradación con varias voces

### Takeaway
Las causas conocidas están bien documentadas:
- **Phasy/reverberante**: pérdida de coherencia de fase vertical. Se mitiga con phase locking.
- **Transitorios emborronados**: phase locking sin tratamiento de onsets. Se mitiga con el método de Röbel.
- **Chipmunk**: falta de preservación de formantes.

En PSOLA, el compromiso latencia/formantes es explícito.

### Cited Findings
- La pérdida de coherencia de fase vertical causa la reverberación o "phasiness" — [Laroche & Dolson 1997](https://www.ee.columbia.edu/~dpwe/papers/LaroD97-phasiness.pdf)
- El phase locking no preserva la coherencia en onsets; Röbel propuso una solución — [arXiv 2202.07382](https://ar5iv.arxiv.org/html/2202.07382)
- `OptionFormantPreserved` evita el chipmunk effect en voces — [Rubber Band integration](https://breakfastquay.com/rubberband/integration.html)
- En PSOLA, menos latencia puede suponer formantes más distorsionados — [JUCE forum](https://forum.juce.com/t/looking-for-a-timestretching-pitchshifting-library-that-has-very-low-latency/45404)
- La corrección de formantes de Signalsmith es menos nítida que la de PSOLA en material monofónico — [GitHub signalsmith-stretch](https://github.com/Signalsmith-Audio/signalsmith-stretch)

### Inferences
- **Consonantes y respiración**: lo recomendable es la detección voiced/unvoiced y pasar sin desplazar (o atenuar) las partes sordas en las voces armónicas. Así se evita la "sibilancia multiplicada" (4 copias de la misma "s" suenan a flanger). Una alternativa es mezclar el ruido solo en 1 voz o sustituirlo por ruido decorrelado.
- **Degradación con varias voces**: si las 4 voces comparten análisis y lo único que cambia es el factor de pitch, sus errores (marcas de pitch mal colocadas, fases) están correlacionados. Al sumarse, esos errores se vuelven audibles como un patrón común (comb filtering, "robot choir"). Conviene introducir variaciones por voz (offset de formantes, micro-timing, jitter de marcas) para decorrelarlas. Es una hipótesis a medir.
- Cuando la armonía cae en unísono u octava respecto de la lead hay riesgo de comb filtering con la lead (inferencia).

### Gaps
- No encontré estudios específicos sobre la acumulación de artefactos al sumar N copias desplazadas de la misma fuente.

## 6. Humanización y diferenciación tímbrica (formantes por voz, vibrato, micro-timing, pitch scatter, breathiness, ADT, síntesis de coro)

### Takeaway
Hay datos citables para parametrizar la humanización:
- **Pitch scatter**: los oyentes prefieren dispersión ~0 y toleran hasta unos 14 cents de desviación estándar (Ternström, 1993).
- **Asincronía**: la medida entre cantantes reales ronda los 50–95 ms en ataques. El umbral perceptivo en ensembles vocales se sitúa entre unos 10 y 38 ms. La fusión de sonidos complejos llega hasta unos 40 ms.

Los productos comerciales documentan formantes o "throat length" por voz y "humanize" de pitch y timing.

### Cited Findings
- Ternström (1993): la mayoría de los oyentes prefieren dispersión de pitch cero y aceptan una desviación estándar de unos 14 cents (citado en D'Amario, Ternström, Goebl & Bishop 2023) — [Frontiers in Psychology 2023, 10.3389/fpsyg.2023.1220904](https://frontiersin.org/articles/10.3389/fpsyg.2023.1220904/pdf)
- Chandna, Cuesta & Gómez (2020) analizan la distribución de F0 de cada cantante en el unísono y sintetizan unísono a partir de una voz a cappella. Describen "ligeras desviaciones de timing y pitch" entre cantantes. Su método es de deep learning, solo como referencia — [arXiv 2009.09875](https://arxiv.org/abs/2009.09875)
- D'Amario, Daffern & Bailes (2019) midieron la asincronía absoluta de ataques en dúos vocales: 57 ms (DE 44,9) con contacto visual y 95 ms (DE 72,5) sin él. En quintetos, la media supera los 49 ms y baja unos 9–10 ms con los ensayos. Proponen un umbral perceptivo en ensembles vocales de entre unos 10 y 38 ms: los oyentes no notaron diferencias de unos 10 ms en quinteto y sí de unos 38 ms en dúo — [PLOS ONE / PMC6561579](https://pmc.ncbi.nlm.nih.gov/articles/PMC6561579)
- Literatura revisada en el mismo artículo:
  - Wallach et al. (1949): fusión de dos sonidos idénticos con retardo de hasta unos 5 ms en clics y hasta unos 40 ms en sonidos complejos (voz y música).
  - Zera & Green (1993): la asincronía de ataque es más fácil de detectar que la de final.
  - Hofmann et al. (2017): los oyentes prefieren asincronías por debajo de unos 19 ms.

  — [PMC6561579](https://pmc.ncbi.nlm.nih.gov/articles/PMC6561579)
- Bonada (2005), "Voice Solo to Unison Choir Transformation": hace un morphing del solo seco con una vocal sostenida de coro grabada, usando un rigid phase-locked vocoder. El pitch y el timbre vienen del solo y el espectro local del coro. Blaauw, Bonada et al. (2006), "Unisong", sintetizan coro por concatenación de fragmentos de coro real. Las dos vías clásicas son la clonación transformada de una voz y la concatenación — [MTG-UPF](https://mtg.upf.edu/node/405); [AES e-library 13767](https://aes.org/publications/elibrary-page/?id=13767); [Frontiers Signal Processing 2022](https://www.frontiersin.org/articles/10.3389/frsip.2022.808594/pdf)
- **Antares Harmony Engine**: "Throat Length" por voz alarga o acorta un modelo digital del tracto vocal (formantes más graves o agudos). "Throat Modeling" pasa cada voz por un modelo físico del tracto vocal. "Humanize" añade variación natural de pitch y timing (Pitch Variation / Timing Variation). La versión Evo promete mejor detección y shifting "artifact-free". Son afirmaciones de marketing o de distribuidores — [KVR, anuncio Harmony Engine](https://www.kvraudio.com/news/antares_audio_technologies_announces_harmony_engine_vocal_modeling_harmony_generator_7450); [mastering.com, Harmony Engine](https://mastering.com/harmony-engine/); [Manual (Scribd)](https://www.scribd.com/document/657457240/Harmony-Engine-User-Guide)
- **TC-Helicon VoiceOne** (descatalogado): modo PureShift con desplazamiento "Instrumental", "Formant Corrected" y "HybridShift", que mezcla en porcentaje el modo instrumental y el corregido. No hay explicación algorítmica pública — [zZounds, VoiceOne](https://www.zzounds.com/item--TCEVOICEONE)

### Inferences
- **Parámetros iniciales propuestos por voz** (a calibrar en escucha):

  | Parámetro | Valor inicial | Base |
  |---|---|---|
  | Pitch scatter | DE 3–8 cents, variación lenta (deriva < 1 Hz) más jitter | Bajo el límite de 14 cents de Ternström; inferencia |
  | Micro-timing de ataque | 10–30 ms aleatorio por voz y por nota | Dentro de la fusión (< 40 ms) y cerca del umbral de 10–38 ms |
  | Offset de formantes | ±0,5–2 semitonos | Equivalente al "throat length" de Antares |
  | Vibrato | Re-sintetizado por voz: aplanar el de la lead y reinyectar uno propio con rate 5–6 Hz y fase/profundidad distintas | Conocimiento previo, sin fuente aquí |
  | Spectral tilt / breathiness | Por voz, mediante envolvente o aperiodicidad (WORLD D4C en STUDIO) | Inferencia |

  Nota sobre el micro-timing: en LIVE, retrasar una armonía no añade latencia a la lead, porque esta no se procesa. Sí cuenta para la percepción de cada armonía.
- **ADT/doubling**: el retardo modulado lento (unos 20–40 ms con modulación de unos pocos ms) es la técnica clásica. Sus números no están verificados aquí y forman parte de la tradición de estudio.
- La literatura de coros (Bonada) sugiere que la "naturalidad de ensemble" viene de la decorrelación espectral local, no solo de detune y delay. Por eso conviene una fase o un ruido distinto por voz en STUDIO.

### Gaps
- No obtuve los valores numéricos del paper de Chandna et al. (PDF no legible) ni la fuente primaria de Ternström 1993.
- No hay estudios específicos sobre backing vocals pop (en contraste con coro o ensemble clásico) ni sobre la percepción del "chorus effect" en armonías no unísonas.
- Vibrato: no verifiqué con fuentes en esta sesión estudios de rate y depth en cantantes ni de su sincronía entre cantantes.

## 7. Qué dicen públicamente los harmonizers comerciales sobre sus algoritmos

### Takeaway
La documentación pública es casi solo de marketing: formantes y throat por voz, humanize de pitch y timing, mezcla instrumental/formant-corrected. Ningún fabricante consultado publica su algoritmo.

### Cited Findings
- Antares: Throat Modeling, Throat Length por voz, Humanize (variación de pitch y timing) y Evo Voice Processing — [KVR](https://www.kvraudio.com/news/antares_audio_technologies_announces_harmony_engine_vocal_modeling_harmony_generator_7450); [mastering.com](https://mastering.com/harmony-engine/)
- TC-Helicon: HybridShift, mezcla porcentual de pitch shift "instrumental" (sin corrección de formantes) y "formant corrected" — [zZounds VoiceOne](https://www.zzounds.com/item--TCEVOICEONE)
- Una patente de generación de armonías a partir de audio polifónico cita PSOLA como técnica de remuestreo vocal que preserva formantes. Según la búsqueda, la patente está asociada a TC-Helicon/TC Group; ver la patente para confirmarlo — [USPTO 8168877](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/8168877); [USPTO 8618402](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/8618402)

### Inferences
- Que los productos hardware de voz en directo (TC-Helicon) usen PSOLA o técnicas time-domain sincronizadas con el pitch es coherente con la baja latencia que exigen, pero es una inferencia: no está documentado por el fabricante en lo consultado.
- HybridShift sugiere que mezclar algo de señal sin corregir formantes con la corregida aporta "presencia" y reduce artefactos. Es una idea barata de probar en la PoC.

### Gaps
- No consulté en esta sesión Waves OVox, iZotope Nectar (Harmony), Eventide (H910/H949, MicroPitch), Melodyne, Vocalign ni Little AlterBoy.
- No verifiqué la titularidad de las patentes citadas.
