# Reconocimiento automático de acordes, tonalidad y escala desde audio (VocalChief, Etapa 1)

Notas de investigación (diciembre 2026). Convención: "Cited Findings" = dato con fuente; "Inferences" = razonamiento propio (no medido); "Gaps" = lo que no se pudo verificar. Nota de proceso: la investigación se interrumpió por un límite de uso y varias fuentes PDF (EUSIPCO 2023, ISMIR 2018 PDF) no pudieron leerse como texto; donde falta una cifra se indica explícitamente.

## 1. Front-ends de características (chroma STFT/CQT/NNLS, HPSS, bajo, afinación)

### Takeaway
El front-end clásico (log-espectro o CQT → NNLS-chroma/HPCP con estimación de afinación, más un chroma de bajo) sigue siendo la base de los sistemas ligeros; los modelos profundos actuales consumen directamente CQT/log-espectro. Para un plugin cerrado, NNLS-Chroma/Chordino es GPL y por tanto no integrable; Essentia ofrece CQT y HPCP nativos como alternativa, pero bajo AGPL o licencia comercial.

### Cited Findings
- La librería NNLS Chroma (QMUL, Matthias Mauch) es un conjunto de plugins Vamp para extracción de armonía y acordes que incluye tres plugins: Chordino, NNLS Chroma y Tuning — [code.soundsoftware.ac.uk nnls-chroma](https://code.soundsoftware.ac.uk/projects/nnls-chroma)
- Chordino hace una transcripción de acordes "simple" basada en NNLS Chroma; los perfiles de acorde vienen de un fichero editable `chord.dict` usado para calcular similitudes trama a trama — [nnls-chroma project page](https://code.soundsoftware.ac.uk/projects/nnls-chroma)
- Los valores por defecto de NNLS Chroma son los de las entregas MIREX 2010 de Mauch; el método se describe en "Approximate Note Transcription for the Improved Identification of Difficult Chords" (ISMIR 2010) — [nnls-chroma project page](https://code.soundsoftware.ac.uk/projects/nnls-chroma)
- Licencia de NNLS Chroma/Chordino: GPL (metadatos del plugin en el repositorio MIREX 2013 y paquete Arch) — [MIREX2013 changeset](https://code.soundsoftware.ac.uk/hg/mirex2013/rev/e8d3c68863f9); [AUR nnls-chroma](https://aur.archlinux.org/pkgbase/nnls-chroma). QMUL también ofrece licencia comercial — [QMUL eshop Chordino and NNLS Chroma](https://eshop.qmul.ac.uk/product-catalogue/special-offers/special-offers/chordino-and-nnls-chroma)
- Essentia usa NNLS Chroma como dependencia de sus algoritmos LogSpectrum y NNLSChroma, y la propia UPF sugiere sus algoritmos nativos ConstantQ y HPCP como alternativas que "deberían dar resultados equivalentes" — [Essentia licensing](https://essentia.upf.edu/licensing_information.html)
- FifthNet (reconocedor de acordes) no puede ejecutarse en tiempo real porque su extractor (synchrosqueezing con spectral reassignment) necesita tramas futuras (look-ahead); el trabajo de EUSIPCO 2023 lo modifica para hacerlo online — [EUSIPCO 2023 paper 0000141](https://eurasip.org/Proceedings/Eusipco/Eusipco2023/pdfs/0000141.pdf) (vía snippet de búsqueda; PDF no legible)
- Los modelos profundos del estado del arte usan como entrada espectrogramas tipo CQT/log (ChordFormer: input_dim 256) — [ChordFormer arXiv 2502.11840](https://arxiv.org/html/2502.11840v1)

### Inferences
- Un front-end propio (CQT o log-frecuencia + estimación de afinación global/lenta + HPSS por filtrado de mediana + chroma de bajo por rango 30–250 Hz) es implementable en C++ con licencia propia y coste de CPU bajo (orden de pocos % de un núcleo); no requiere dependencias GPL/AGPL.
- HPSS por filtrado de mediana es intrínsecamente no causal en el eje temporal (ventana centrada); en versión causal hay que usar ventanas sólo hacia el pasado o aceptar retardo igual a la mitad de la ventana. Esto es razonamiento propio, no medido.
- El chroma de bajo es especialmente útil para inversiones y para desambiguar acordes en mezclas; en el escenario "sólo voz" no existe.

### Gaps
- No se obtuvieron cifras comparativas recientes CQT vs NNLS-chroma vs HPCP en el mismo modelo.
- No se verificó el comportamiento ni el coste del front-end de FifthNet online (PDF no legible).

## 2. Modelos y precisión (template, HMM, CRF, CNN/CRNN, BTC, Chordino, madmom, ChordFormer, 2023–2026) y vocabulario grande

### Takeaway
En mayor/menor (majmin) los mejores modelos offline publicados están en ~82–87 % WCSR; al pasar a sevenths baja a ~72–79 % y a tetrads a ~65–73 %. La precisión por clase en vocabularios grandes es muy baja (acordes raros casi nunca se aciertan). Todos los modelos punteros son bidireccionales/no causales.

### Cited Findings
- ChordFormer (Conformer, feb 2025), dataset Humphrey&Bello de 1.217 canciones (Isophonics, Billboard, MARL), vocabulario de 301 acordes, WCSR (%): Root 84.69, Thirds 81.75, MajMin 84.09, Triads 77.55, Sevenths 72.28, Tetrads 65.32, MIREX 83.62. Baseline CNN+BLSTM: MajMin 82.62, Sevenths 69.78, Tetrads 62.87. Precisión frame 78.8 % pero precisión por clase sólo 38.8 % (44 % con re-weighting) — [ChordFormer arXiv 2502.11840](https://arxiv.org/html/2502.11840v1)
- ChordFormer no reporta nº de parámetros ni licencia de código; no declara causalidad — [ChordFormer](https://arxiv.org/html/2502.11840v1)
- Kim & Park (abr 2026), modelo seq2seq basado en eventos pTE-DS, dataset BTC de 471 canciones pop, WCSR (%): root 87.4, maj-min 86.7, triads 81.5, sevenths 78.6, tetrads 73.2, mirex 85.7; BTC en el mismo dataset: maj-min 82.3, sevenths 71.8, tetrads 65.5. Decodificación autoregresiva por segmentos; causalidad no declarada; código en github.com/KimLeekyung/ACR_seq2seq (licencia no indicada) — [arXiv 2604.24386](https://arxiv.org/html/2604.24386)
- BTC (Park et al., ISMIR 2019) es un transformer de self-attention bidireccional que depende del contexto de tramas circundantes; código con opción `voca` para vocabulario grande — [arXiv 1907.02698](https://arxiv.org/pdf/1907.02698); [GitHub BTC-ISMIR19](https://github.com/qf6101/BTC-ISMIR19)
- Una conversión comunitaria GGUF de BTC indica que los pesos son CC-BY-NC-SA 4.0 y entrenados con datasets que prohíben uso comercial, aunque el código sea MIT — [HF cstr/btc-chords-GGUF](https://huggingface.co/cstr/btc-chords-GGUF)
- BMACE (Mamba bidireccional, 2026) reporta WCSR con vocabulario de 170 etiquetas comparado con BTC; las cifras extraídas (~0.65 sevenths, ~0.56 tetrads) no se pudieron verificar por texto corrupto — [arXiv 2601.02101](https://arxiv.org/pdf/2601.02101)
- Tesis "Chord Recognition with Deep Learning" (dic 2025), 1.213 canciones pop, vocabulario 170: CRNN acc 59.7, root 78.3, third 75.0, seventh 62.0, mirex 79.8, pero acc por clase 19.6 y mediana por clase 2.3 %; logistic regression acc 43.0 / mirex 60.9. Recall de majmin7 = 0; sus y maj7 se confunden con mayor. Precisión en tramas de transición 37 % vs 61 % en el resto. El CRNN predice ~168 cambios/canción frente a 104 reales (sobresegmentación). Cita un "glass ceiling" de ~66 % de accuracy en literatura (Park, Akram) y que más complejidad de modelo da poca ganancia; vocabulario 26 clases rinde parecido al de 170 — [arXiv 2512.22621](https://arxiv.org/html/2512.22621)
- Chordino (basado en NNLS-chroma + perfiles + HMM) es la referencia clásica de Mauch para MIREX — [nnls-chroma](https://code.soundsoftware.ac.uk/projects/nnls-chroma); no se encontró su WCSR en las fuentes consultadas.
- madmom implementa reconocimiento de acordes (DeepChroma, CNN+CRF) con código BSD pero modelos/datos bajo licencia distinta; el uso comercial de los modelos exige contactar a Gerhard Widmer — [GitHub CPJKU/madmom](https://github.com/CPJKU/madmom); el fork pkmital indica CC BY-NC-SA 4.0 para modelos — [pkmital/madmom](https://github.com/pkmital/madmom)

### Inferences
- Para VocalChief (generar armonías vocales) el vocabulario relevante es fundamentalmente raíz + calidad (maj/min/dim/aug/sus) + séptima; las extensiones e inversiones aportan poco a la elección de notas de armonía y son las que peor se detectan. Recomendación propia: vocabulario majmin + 7ª (dom7/maj7/min7) + sus/dim, con fallback a tríada cuando la confianza de la séptima es baja.
- La caída de ~12 puntos majmin→sevenths y ~19 puntos majmin→tetrads (ChordFormer) es una medida offline; en causal será mayor (ver sección 3).
- Las cifras de diferentes papers no son directamente comparables (datasets y splits distintos: 1.217 vs 471 canciones).

### Gaps
- WCSR de Chordino, madmom CNN-CRF y autochord no se verificaron con fuente primaria en esta sesión.
- Ningún modelo SOTA reporta tamaño/latencia de inferencia en CPU.
- No se verificaron resultados MIREX ACE recientes (la campaña MIREX ACE no se encontró actualizada en las búsquedas).

## 3. Reconocimiento de acordes en tiempo real / causal

### Takeaway
Casi toda la literatura ACE es offline y bidireccional. Hay poca investigación publicada con cifras de latencia de decisión para acordes; los sistemas online existentes usan Viterbi modificado/ventana deslizante. La estrategia práctica para un plugin es decisión sincronizada con el beat/compás usando el tempo y transporte del DAW, con retardo de decisión de una fracción de beat.

### Cited Findings
- El Viterbi estándar asume acceso a tramas futuras; un sistema HMM en tiempo real (ICMC 2009) usa Viterbi modificado para minimizar latencia y concluye que el decodificado no causal tradicional no es óptimo en tiempo real — [Real-Time Chord Recognition for Live Performance, ICMC 2009](https://quod.lib.umich.edu/i/icmc/bbp2372.2009.019/--real-time-chord-recognition-for-live-performance?view=image); [Real Time Implementation of HMM Based Chord Estimation](https://www.academia.edu/68181932/Real_Time_Implementation_of_HMM_Based_Chord_Estimation_in_Musical_Audio)
- FifthNet online (EUSIPCO 2023): se eliminó el look-ahead del extractor para permitir ejecución en tiempo real — [EUSIPCO 2023](https://eurasip.org/Proceedings/Eusipco/Eusipco2023/pdfs/0000141.pdf) (cifras de latencia/precisión no extraídas)
- Referencia de tarea vecina (transcripción de piano en tiempo real, ISMIR 2025): 30 ms como requisito mínimo y 10 ms como objetivo imperceptible; fuentes de latencia: buffering, preprocesado, inferencia, postprocesado; reportan caída de precisión por procesado estrictamente causal y trade-off entre latencia de preprocesado y precisión; sistemas online previos tenían 128–320 ms de retardo — [arXiv 2509.07586](https://arxiv.org/html/2509.07586v1)
- Las tramas de transición entre acordes son las peores (37 % vs 61 %), y los modelos sobresegmentan (168 vs 104 cambios/canción) — [arXiv 2512.22621](https://arxiv.org/html/2512.22621)
- Ampliar el contexto de evaluación de 5 s a 60 s sólo mejora ~0.5 puntos en un CRNN — [arXiv 2512.22621](https://arxiv.org/html/2512.22621)

### Inferences
- El último dato sugiere que un modelo causal con algunos segundos de contexto pasado no debería perder mucho frente a contextos largos; la pérdida principal está en la frontera (cuándo cambia el acorde), justo donde la causalidad no sabe lo que viene.
- Diseño recomendado (propio): (1) modelo de frame causal (CNN/CRNN unidireccional/GRU) produciendo probabilidades cada ~23–46 ms; (2) agregación sincronizada a beat usando PPQ/tempo del host (las armonías cambian típicamente en beat 1 o 3); (3) histéresis/umbral de confianza: mantener acorde anterior hasta que el nuevo supere un margen; (4) "decision delay" configurable (p.ej. 1/8–1/4 de beat). A 120 BPM un beat = 500 ms, por lo que 1/4 de beat ≈ 125 ms de retardo de decisión: compatible con armonías vocales sostenidas pero no con el objetivo ≤10 ms de latencia de audio — por eso la latencia de audio y la latencia de decisión armónica deben separarse: el audio de las voces sale sin retraso y la nota objetivo cambia con un pequeño retardo tras el cambio de acorde.
- En modo estudio (no LIVE) se puede pre-analizar la pista (offline, bidireccional) o usar look-ahead grande, recuperando la precisión de las cifras offline.
- El retardo de decisión del orden de 100–300 ms causará notas "erróneas" breves al principio de cada cambio de acorde en modo LIVE; mitigación propia: bloquear la armonía hasta el beat y/o usar la progresión manual/MIDI (jerarquía Manual > MIDI > Progresión > Auto ya decidida).

### Gaps
- No se encontró ninguna medida publicada de WCSR causal vs offline para el mismo modelo de acordes, ni latencias de decisión cuantificadas específicas de ACE.

## 4. Detección de tonalidad/escala (Krumhansl-Schmuckler, Temperley, CNN) y modulaciones

### Takeaway
El CNN de Korzeniowski & Widmer (madmom) alcanza ~68–95 % de acierto exacto según género (peor en electrónica/rock, mejor en clásica), pero para la clave global de toda la pieza; extractos cortos fallan más y el seguimiento de modulaciones con ventanas cortas tiene un techo reconocido.

### Cited Findings
- Métrica MIREX ponderada: w = r_correct + 0.5·r_fifth + 0.3·r_relative + 0.2·r_parallel — [Korzeniowski & Widmer 2017, arXiv 1706.02921](https://ar5iv.arxiv.org/html/1706.02921)
- "Genre-Agnostic Key Classification with CNNs" (ISMIR 2018), AllConv: GiantSteps weighted 74.6 / correct 67.9; Billboard 85.1 / 79.9; Classical 96.6 / 95.2; KeyFinder 76.1 / 70.0; Isophonics 82.5 / 76.3 (baseline BD1 75.1 / 66.0); Rock 74.3 / 69.3 — [arXiv 1808.05340](https://ar5iv.labs.arxiv.org/html/1808.05340)
- "Cuanto más corto el extracto, más probable que se clasifique mal" (Rock: mediana 131 s en aciertos vs 51 s en fallos); los autores sostienen que detectar modulaciones clasificando extractos cortos "alcanzará un techo" — [arXiv 1808.05340](https://ar5iv.labs.arxiv.org/html/1808.05340)
- madmom `CNNKeyRecognitionProcessor` implementa ese modelo (ensemble), clave global — [madmom docs key](https://madmom.readthedocs.io/en/v0.16.1/modules/features/key.html); modelos con restricción comercial — [CPJKU/madmom](https://github.com/CPJKU/madmom)
- Essentia incluye extractores de tonalidad basados en perfiles (HPCP + perfiles); la librería es AGPLv3 para uso no comercial o licencia comercial bajo contrato, y sus modelos preentrenados son CC BY-NC-ND 4.0 — [Essentia licensing](https://essentia.upf.edu/licensing_information.html)

### Inferences
- Krumhansl-Schmuckler/Temperley sobre un chroma acumulado con decaimiento exponencial es trivial de implementar en C++ propio (24 correlaciones por actualización, coste despreciable) y causal; permite seguimiento de modulación con constante de tiempo de 5–20 s. Precisión esperable inferior al CNN (no medido aquí).
- Para VocalChief la tonalidad sirve sobre todo como prior: restringir acordes y escala de armonía, y desambiguar la voz sola (sección 5). Se recomienda permitir fijarla manualmente y mostrar la confianza.
- Errores típicos son quinta y relativa: para armonía vocal, confundir relativo mayor/menor apenas cambia el conjunto de notas de escala (mismo conjunto diatónico), por lo que el impacto práctico es menor que el que sugiere la métrica.

### Gaps
- No se obtuvieron cifras directas de Krumhansl/Temperley en los mismos datasets ni de detectores de modulación locales (MIREX no tiene tarea de tonalidad local estable).

## 5. Acordes a partir sólo de la melodía monofónica (lead vocal)

### Takeaway
Inferir acordes desde la melodía es un problema intrínsecamente ambiguo: los trabajos de armonización generan acordes "plausibles", no "los correctos", y las precisiones publicadas de reproducción del acorde original son bajas (~50 % en estudios BLSTM). Es viable estimar tonalidad/escala desde la voz, pero no la progresión real del tema con fiabilidad.

### Cited Findings
- Yeh et al., "Automatic Melody Harmonization with Triad Chords: A Comparative Study": comparan template matching, HMM, algoritmo genético y deep learning sobre 9.226 pares melodía/acorde, hasta 48 tríadas, con métricas objetivas y test de escucha con 202 participantes — [arXiv 2001.02360](https://arxiv.org/pdf/2001.02360.pdf)
- Lim & Lee (2017), BLSTM sobre datos simbólicos de canciones reales, ~50 % de precisión según un resumen secundario — [informahealthcare 2023 (secundario)](https://informahealthcare.com/doi/abs/10.1080/08839514.2023.2185849)
- Predicción de notas del acorde desde rasgos melódicos (TAVERN): regresión logística 75.33 % vs baseline mayoritario 70.30 % (mejora modesta) — [arXiv 2105.05385](https://arxiv.org/pdf/2105.05385v1.pdf)
- Hooktheory es prácticamente el único dataset grande con melodía + acordes alineados (sin arreglo completo); se publica POP909-CL con etiquetas corregidas — [BACHI arXiv 2510.06528](https://arxiv.org/html/2510.06528v1)

### Inferences
- Precisión realista (inferencia propia): estimar la tonalidad/escala desde la voz tras varios compases es alcanzable con perfiles de pitch-class ponderados por duración; acertar el acorde exacto por compás no lo es (probablemente < 60 % en majmin, en línea con el ~50 % citado), porque una misma melodía admite varias armonizaciones válidas.
- Estrategia recomendada para el escenario (c): modo "diatónico/escala" por defecto (armonías en terceras/sextas diatónicas según tonalidad detectada), más un modo "acorde inferido" con HMM de acordes diatónicos (priors de transición por género, p.ej. I–V–vi–IV en pop) usando las notas largas/acentuadas en beats fuertes como evidencia; y recomendar al usuario usar progresión manual o MIDI cuando importa la exactitud.
- Hace falta un pitch tracker monofónico (ya necesario para el harmonizer); su salida alimenta tanto el pitch shifting como la estimación tonal, con coste marginal casi nulo.

### Gaps
- No se encontraron evaluaciones de "acorde original desde melodía de audio cantado" (todas son simbólicas); tampoco priors por género publicados listos para usar.

## 6. Mezcla completa vs instrumental aislado; separación de fuentes en tiempo real en CPU

### Takeaway
Analizar el instrumental por sidechain es el caso fácil (equivalente a los datasets de evaluación, que son mezclas de pop sin la complicación añadida de interpretar la voz como parte del acorde). Para la mezcla completa, la separación en tiempo real de baja latencia existe en investigación (~23 ms), pero HT-Demucs en streaming sólo es más rápido que tiempo real en GPU; en CPU sólo modelos ligeros dedicados (HS-TasNet, RT-STT) son candidatos, y aun así añaden carga significativa a un plugin que ya hace 4 voces de pitch shifting.

### Cited Findings
- HS-TasNet (ICASSP 2024): latencia objetivo 23 ms, SDR 4.65 dB en MUSDB; criterio de diseño: inferencia media en 4 núcleos CPU < 50 % del hop — [arXiv 2402.17701](https://arxiv.org/html/2402.17701v1)
- RT-STT (nov 2025): modelo ligero basado en DTTNet, con cuantización para reducir tiempo de inferencia; menos parámetros y menor tiempo que SOTA — [arXiv 2511.13146](https://arxiv.org/html/2511.13146v1)
- Un enfoque MMDenseNet de separación "real-time" tenía ~1 s de latencia — [arXiv 2407.00657](https://arxiv.org/pdf/2407.00657) (según resumen de RT-STT)
- "Adapting offline models to a streaming context": modelos offline sin reentrenar pueden ir en streaming con latencia de un hop STFT (23 ms) y calidad comparable a modelos dedicados; sólo HT-Demucs corre más rápido que tiempo real en GPU — [arXiv 2609.35397](https://arxiv.org/pdf/2609.35397) (identificador no verificado de forma independiente; tratar con cautela)

### Inferences
- Para reconocimiento de acordes no hace falta separación de alta calidad: basta con atenuar voz y percusión. HPSS + chroma de bajo + un modelo entrenado con mezclas completas (los datasets ACE son mezclas con voz) probablemente da mejor relación precisión/CPU que un separador neuronal. Los modelos ACE ya se entrenan sobre mezclas con voz, de modo que la mezcla completa no es un escenario "fuera de distribución".
- Riesgo específico de VocalChief: en la mezcla completa la lead vocal (y potencialmente las armonías ya generadas si hay realimentación) contaminan el chroma; se puede restar/enmascarar el pitch conocido de la lead (que el plugin ya rastrea) en el espectro de análisis — técnica propia, no validada.
- Separación neuronal en CPU: dejarla como opción "Studio/offline" (o descartarla); no compatible con el presupuesto de CPU en modo LIVE en gama media.

### Gaps
- No se encontró benchmark de CPU (x86 gama media o Apple Silicon) de HT-Demucs en streaming ni de HS-TasNet en hardware concreto.
- No se encontró medición directa de cuánto empeora el WCSR al pasar de instrumental aislado a mezcla completa.

## 7. Datasets de evaluación y licencias

### Takeaway
Las anotaciones (Isophonics, Billboard, JAAH, ChoCo) están disponibles, pero el audio casi nunca se distribuye por copyright; esto choca con la decisión del proyecto de usar sólo datasets abiertos y además los pesos entrenados con ellos suelen heredar restricciones no comerciales.

### Cited Findings
- McGill Billboard: anotaciones y features de audio de ~1.000 entradas de la muestra Billboard; audio no distribuido — [McGill Billboard Project](https://ddmal.music.mcgill.ca/research/The_McGill_Billboard_Project_(Chord_Analysis_Dataset))
- ChoCo: integra Isophonics (300 anotaciones pop/rock) y JAAH (113 jazz) en notación Harte, entre otros; 2.283 de las particiones con audio — [GitHub smashub/choco](https://github.com/smashub/choco); [ChoCo Scientific Data](https://www.nature.com/articles/s41597-023-02410-w.pdf)
- Billboard, Isophonics, RWC-Pop y USPop se combinan habitualmente pero sin audio disponible; el audio se consigue por contacto con autores — [arXiv 2512.22621](https://arxiv.org/html/2512.22621)
- Dataset de 471 canciones del paper BTC usado como benchmark en 2026 — [arXiv 2604.24386](https://arxiv.org/html/2604.24386)
- Pesos BTC: CC-BY-NC-SA, datasets con términos no comerciales — [HF cstr/btc-chords-GGUF](https://huggingface.co/cstr/btc-chords-GGUF)
- Existe investigación de 2025 sobre entrenar reconocedores de acordes con audio generado artificialmente — [arXiv 2508.05878](https://arxiv.org/html/2508.05878v1) (no se pudieron extraer cifras)

### Inferences
- Opción viable con "sólo datos abiertos": generar audio sintético propio (MIDI con progresiones + soundfonts/instrumentos libres) con etiquetas exactas para entrenar/validar, y evaluar en GuitarSet u otros conjuntos con audio abierto; usar Isophonics/Billboard sólo para validación interna si se obtiene audio legalmente.
- Aunque el producto sea de uso interno, usar pesos CC-BY-NC-SA/NC-ND es más seguro de evitar si alguna vez se comercializa.

### Gaps
- No se verificaron licencias concretas de GuitarSet, RWC, JAAH ni de las anotaciones Isophonics en esta sesión.
- Resultados de 2508.05878 (sintético) no extraídos.

## 8. Implementaciones utilizables desde C++ y licencias

### Takeaway
No hay ninguna librería lista "gratis y sin copyleft" que resuelva acordes con calidad SOTA: Chordino/NNLS = GPL, Essentia = AGPL/comercial y modelos NC-ND, madmom = Python con modelos de uso comercial restringido, BTC = pesos NC-SA. Lo realista es implementación propia en C++ (front-end + modelo pequeño entrenado con datos propios/sintéticos) ejecutado con ONNX Runtime o inferencia propia.

### Cited Findings
- Essentia: AGPLv3 para uso no comercial; licencia comercial de la UPF; modelos CC BY-NC-ND 4.0 (licencia propietaria bajo petición); algunas dependencias (p.ej. NNLS Chroma, GPL) no sublicenciables; se puede compilar sin dependencias indeseadas — [Essentia licensing](https://essentia.upf.edu/licensing_information.html)
- NNLS Chroma / Chordino: GPL, Vamp plugin C++ — [nnls-chroma](https://code.soundsoftware.ac.uk/projects/nnls-chroma); [AUR](https://aur.archlinux.org/pkgbase/nnls-chroma)
- madmom: Python; código BSD, modelos con licencia separada, uso comercial vía Gerhard Widmer — [CPJKU/madmom](https://github.com/CPJKU/madmom)
- BTC: código MIT, pesos CC-BY-NC-SA 4.0 (según conversión GGUF) — [HF cstr/btc-chords-GGUF](https://huggingface.co/cstr/btc-chords-GGUF); [BTC-ISMIR19](https://github.com/qf6101/BTC-ISMIR19)
- ACR_seq2seq (Kim & Park 2026) tiene código público, licencia no indicada — [arXiv 2604.24386](https://arxiv.org/html/2604.24386)

### Inferences
- El proyecto es de uso interno y cerrado: GPL/AGPL implican obligaciones si se distribuye el binario; para mantener la opción cerrada conviene evitarlas desde el inicio.
- Un CRNN pequeño (decenas a cientos de miles de parámetros) con GRU unidireccional es exportable a ONNX y su coste por trama en CPU moderna es muy bajo (estimación propia: < 1 ms por trama de ~46 ms), compatible con 4 voces de pitch shifting en gama media 2021+. Debe ejecutarse fuera del hilo de audio (thread de análisis con FIFO lock-free), ya que las decisiones armónicas toleran decenas de ms.
- Tabla resumen por escenario (inferencia propia basada en las cifras citadas):
  - (a) Instrumental por sidechain: el mejor caso. Offline SOTA ~82–87 % majmin; causal con decisión al beat esperable algo inferior (no medido). Sevenths sensiblemente peor (~70–78 % offline). Recomendado como modo "Auto" principal.
  - (b) Mezcla completa: similar a (a) en precisión de acordes (los modelos se entrenan con mezclas), con riesgo de contaminación por la propia lead; separación neuronal no viable en LIVE en CPU media.
  - (c) Sólo lead vocal: tonalidad/escala sí (tras varios segundos/compases); acordes exactos no fiables (~50 % en estudios simbólicos), deben tratarse como sugerencias diatónicas.

### Gaps
- No se verificaron licencias de autochord ni de checkpoints ONNX de acordes disponibles públicamente.
- Ninguna fuente aporta mediciones de CPU de modelos ACE en Apple Silicon o x86 gama media.
