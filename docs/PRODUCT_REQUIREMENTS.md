# VocalChief — Especificación de producto y requisitos

Versión 0.2 (Etapa 2), 21-12-2026 · Estado: **validada por el usuario** (P-1 a P-5 aceptadas según recomendación)

Fuentes:
- Brief original (`docs/source/`).
- Decisiones D-001 a D-030 (`DECISION_LOG.md`).
- Investigación de la Etapa 1 (`reports/VocalChief investigación Etapa 1.md`).

Este documento define **qué** hace VocalChief. El **cómo** (arquitectura, hilos, librerías) corresponde a la Etapa 3 y a `TECHNICAL_ARCHITECTURE.md`.

---

## 1. Visión en una frase

VocalChief escucha una voz principal y, con la información armónica disponible (MIDI, una progresión o escucha automática), **compone y canta 4 voces armónicas** con conducción de voces coherente. Para cada acorde ofrece **4 alternativas** para escuchar, elegir y guardar. Funciona en directo (**LIVE**) y en estudio (**STUDIO**).

**Principio rector:** el usuario no programa notas. El motor decide; el usuario elige entre propuestas y, solo si quiere, corrige.

---

## 2. Conceptos del producto (glosario funcional)

| Concepto | Definición |
|---|---|
| **Lead Vocal** | Señal de entrada. Es mono por defecto; si llega en estéreo se suma a mono para el análisis. **Nunca se modifica** (D-011). |
| **Voz H1–H4** | Cada una de las 4 armonías generadas. Tienen configuración, procesamiento y salida independientes. |
| **Fuente armónica** | Origen de la información de acordes. Hay cuatro: **Manual** (correcciones del usuario), **MIDI**, **Progresión** (timeline interno) y **Auto** (escucha). |
| **Contexto armónico** | Lo que el motor sabe en cada instante: tonalidad, escala, acorde actual, acorde siguiente si se conoce, fuente activa y confianza. |
| **Evento de acorde** | Acorde con posición y duración en el tiempo de la canción (PPQ del DAW). Es la unidad a la que se asignan las alternativas. |
| **Estilo** | Perfil global del arreglo: Natural, Pop, R&B, Soul, Close, Open, Counterpoint, Electrónico, Jazz… Define rangos, densidad, tensiones permitidas y reglas de movimiento. |
| **Alternativa A–D** | Las 4 soluciones que calcula el motor para cada evento de acorde dentro del estilo elegido: **A Segura**, **B Color**, **C Abierta** y **D Independiente**. Son deterministas y siempre se diferencian entre sí en una distancia mínima. |
| **Modo de voz** | Cómo decide su nota cada voz: **Arreglo** (el motor asigna las notas con voice leading; es el modo por defecto), **Intervalo fijo**, **Diatónico**, **Cromático**, **Nota de acorde** o **MIDI directo**. |
| **Carácter** | Cómo suena cada voz. **CLONE**: extensión de la propia lead. **INDEPENDENT**: otra identidad vocal. Se elige por voz. |
| **Modo de procesamiento** | **LIVE** (baja latencia, solo DSP) o **STUDIO** (alta calidad, latencia fija reportada y render offline mejorado). |
| **Modo de salida** | **MIX** (estéreo con Dry/Wet) o **STEMS** (Lead + H1–H4 por separado). |
| **Latencia de audio** | Retardo entre la lead que entra y las armonías que salen. |
| **Latencia de decisión** | Tiempo hasta que el motor decide qué nota o acorde corresponde. Se mide aparte (D-024). |

---

## 3. Arquitectura funcional (bloques)

```
                 ┌──────────── MIDI Control ─────────────┐
                 │  (acordes / directo por canal)        │
 Lead ─► Audio Input ─► Vocal Analysis ─► Pitch Tracking ─┤
                                │                         ▼
 Sidechain/Mix ─► Harmonic Recognition (Auto) ─► Hybrid Control ◄─ Chord Progression (timeline)
                                                          │        ◄─ Manual overrides
                                                          ▼
                                 Harmony Composition + Voice Leading
                                                          │
                                         Harmony Alternatives (A–D por acorde)
                                                          │ notas objetivo H1–H4
                                                          ▼
                              Vocal Processing (×4) ─► Humanization ─► Audio Output (MIX / STEMS)
                                                          ▲
                                     Preset Management / estado del proyecto
```

| Bloque | Responsabilidad funcional | Entradas → salidas |
|---|---|---|
| **Audio Input** | Recibir la lead (mono o estéreo) y el sidechain opcional. Passthrough transparente de la lead. | Audio → buffers de análisis + lead dry |
| **Vocal Analysis** | Actividad vocal, zonas sonoras y sordas (consonantes, respiraciones), energía y transiciones. | Lead → segmentación y máscaras |
| **Pitch Tracking** | F0 continuo con confianza, corrección de octava y **nota decidida** (con histéresis y vibrato). | Lead → F0(t), confianza, nota actual |
| **Harmonic Recognition** | Tonalidad, escala y acorde a partir del sidechain, la mezcla o la voz, con su confianza. Decisión sincronizada con el beat. | Audio + transporte → acorde, tonalidad, confianza |
| **MIDI Control** | Modo Acordes (las notas tocadas forman el acorde) y modo Directo (canales 1–4 → H1–H4, o un solo canal repartido por altura). | MIDI → acorde o notas por voz |
| **Chord Progression** | Timeline de acordes (nombre + duración) anclado al transporte del DAW. Edición, importación desde la detección y desde MIDI. | Edición → eventos de acorde |
| **Hybrid Control** | Resolver en cada instante qué fuente manda según la jerarquía (por defecto Manual > MIDI > Progresión > Auto), con cambios sin cortes. | Fuentes → contexto armónico único |
| **Harmony Composition** | Generar voicings candidatos para la nota de la lead y el contexto, según el estilo y los modos de voz. | Contexto + nota lead → candidatos |
| **Voice Leading** | Elegir la secuencia de voicings con continuidad: causal en LIVE, con look-ahead en STUDIO. | Candidatos → notas H1–H4 |
| **Harmony Alternatives** | Calcular las 4 alternativas por evento de acorde y guardar la elegida sin cambios silenciosos. | Evento → A–D + selección |
| **Vocal Processing** | Transformar la lead en cada voz: pitch, formantes y carácter CLONE o INDEPENDENT. | Lead + notas → 4 señales |
| **Humanization** | Dispersión de afinación, desfases de timing, vibrato propio por voz, formantes y respiración, sin errores correlacionados entre voces. | 4 señales → 4 señales humanizadas |
| **Audio Output** | MIX (Dry/Wet, nivel y pan por voz) y STEMS (Lead + 4 buses), con informe de latencia al DAW. | Señales → buses |
| **Preset Management** | Presets de fábrica y de usuario, estado del proyecto (progresión, selecciones, overrides) y determinismo. | Estado ↔ disco / DAW |

---

## 4. Flujos de usuario

Cada flujo indica sus pasos y el resultado esperado. Los números entre corchetes remiten a los requisitos (§6).

### Flujo A: pista vocal + MIDI
1. El usuario inserta VocalChief en la pista vocal y enruta un teclado o una pista MIDI hacia el plugin. La UI muestra el estado **"MIDI recibido ✓/✗"** y, si no llega MIDI, una guía de enrutado para ese DAW [RF-MID-05].
2. **Modo Acordes:** toca acordes. El motor reparte las 4 voces con voice leading alrededor de la melodía. Al soltar las teclas, el acorde se mantiene hasta el siguiente (*latch*, configurable).
3. **Modo Directo:** cada canal 1–4 (o cada nota por altura en un solo canal) fija la nota de H1–H4. Las voces sin nota quedan en silencio o en modo Arreglo, según la configuración.
4. **Resultado:** las armonías siguen los acordes tocados sin corregir nada a mano.

### Flujo B: cargar una progresión y generar el arreglo
1. Abre el timeline, escribe o pega una progresión (`Am F C G`, con duraciones en compases o beats) o la importa desde MIDI o desde un preset.
2. Elige un estilo (p. ej. R&B). El motor calcula el arreglo completo con look-ahead (Viterbi) y las alternativas A–D de cada acorde.
3. Pulsa Play en el DAW: el arreglo sigue el transporte, los loops y los saltos de posición.
4. **Resultado:** un arreglo completo y coherente de principio a fin en segundos.

### Flujo C: detección automática desde una instrumental
1. Enruta la instrumental al sidechain y activa **Auto → Sidechain**.
2. Durante la reproducción, el plugin muestra el acorde y la tonalidad detectados, su **confianza** y una línea de acordes provisionales en el timeline.
3. Opción **"Capturar en progresión"**: convierte lo detectado en eventos de acorde editables.
4. **Resultado:** armonías correctas sin escribir acordes. En LIVE, los cambios de acorde se deciden al ritmo del beat.

### Flujo D: detección automática + corrección manual
1. Tras capturar la detección (Flujo C), el usuario ve los acordes de baja confianza resaltados.
2. Corrige un acorde con un clic: el editor le propone los 3 acordes alternativos más probables o le deja escribir uno nuevo. La corrección pasa a ser fuente **Manual** y gana a todas las demás.
3. **Resultado:** precisión total con una edición mínima y sin perder lo que funcionaba.

### Flujo E: alternativas por acorde
1. Con el transporte en marcha o en bucle sobre una sección, selecciona un acorde en el timeline. Aparecen los botones **A B C D** con una mini-vista de las notas de cada uno.
2. Al pulsar una alternativa, la **audición es inmediata** y no interrumpe la reproducción.
3. La elección queda guardada en ese evento de acorde. Opción: **"aplicar a todas las repeticiones"** de ese acorde en la misma sección o en toda la canción.
4. **Regenerar** crea nuevas propuestas para los huecos no fijados, sin tocar las elecciones existentes. **Historial** permite volver a una selección anterior y **Favoritos** guarda combinaciones.
5. **Resultado:** cada acorde suena como quiere el usuario y se mantiene así al guardar y recargar el proyecto.

### Flujo F: carácter tímbrico de las voces
1. En la tira de cada voz: **CLONE** o **INDEPENDENT**, formantes (±), "edad/género", vibrato propio, humanización y nivel de respiración.
2. Opción **"Carácter rápido"** con macros: Natural, Coro, Doble y Contraste.
3. En STUDIO hay una opción experimental de calidad neuronal para render offline [RF-VOC-08].
4. **Resultado:** 4 voces que suenan a cantantes distintos o a la misma persona, sin sonar a robot.

### Flujo G: monitorizar en estéreo y obtener stems
1. Trabaja en **MIX**: Dry/Wet, nivel y pan por voz, solo y mute.
2. Para la producción final cambia a **STEMS** y enruta las salidas Lead y H1–H4 a pistas del DAW (guía por DAW). Si el DAW no admite multi-salida desde un efecto, usa la alternativa **"Instancia por voz"**: varias instancias sincronizadas, cada una con una sola voz [RF-OUT-04].
3. Imprime cada stem con la calidad STUDIO y el selector de render HQ activado.
4. **Resultado:** 5 pistas separadas y alineadas con el proyecto.

---

## 5. Comportamientos por modo

| Aspecto | LIVE | STUDIO |
|---|---|---|
| Objetivo | Cantar con monitorización | Máxima calidad sobre pista grabada |
| Procesamiento vocal | Solo DSP (PSOLA con formantes, análisis compartido) | DSP HQ (phase vocoder con formantes / WORLD) + neuronal opcional (experimental) |
| Latencia de audio | ≤ 10 ms con lead de nota mínima ≥ G3; ≤ 15 ms con voces graves (objetivo, D-024) | Fija y reportada al DAW (compensada); valor según la PoC |
| Decisión de nota | Causal, con histéresis | Con look-ahead (conoce la nota siguiente) |
| Voice leading | Greedy/beam causal | Viterbi sobre la progresión conocida |
| Acordes Auto | Decisión al beat (1/8–1/4 de beat de retardo) | Análisis anticipado de la sección |
| Render offline | — | Selector manual **"Render HQ"** + detección del host cuando sea fiable |
| Cambio de modo | Solo con el transporte parado (D-025), con aviso en la UI | |

---

## 6. Matriz de requisitos

Prioridades:
- **IMP** = imprescindible para la v1.
- **IMPT** = importante (v1 si es posible).
- **DES** = deseable.
- **EXP** = experimental, detrás de una opción.
- **FUT** = futuro, fuera de la v1.

La columna "Modo" indica en qué modos aplica: **L** = LIVE, **S** = STUDIO.

### 6.1 Entrada y análisis
| ID | Requisito | Prioridad | Modo | Depende de |
|---|---|---|---|---|
| RF-IN-01 | Lead mono por defecto; estéreo aceptado (suma a mono para el análisis) | IMP | L/S | — |
| RF-IN-02 | Passthrough de la lead bit a bit en el modo MIX con Dry al 100 % y Wet a 0 (alineado con la latencia del modo) | IMP | L/S | — |
| RF-IN-03 | Entrada sidechain estéreo opcional para Auto | IMP | L/S | RF-AUTO-01 |
| RF-AN-01 | Detección de actividad vocal y de zonas sonoras/sordas | IMP | L/S | — |
| RF-AN-02 | F0 continuo con confianza por trama | IMP | L/S | — |
| RF-AN-03 | Corrección de errores de octava (varios detectores con votación + confianza) | IMP | L/S | RF-AN-02 |
| RF-AN-04 | Nota decidida con histéresis, tolerancia a vibrato y duración mínima | IMP | L/S | RF-AN-02 |
| RF-AN-05 | Consonantes y respiraciones: las voces no se desplazan de forma artificial (pass-through atenuado o congelado, configurable) | IMP | L/S | RF-AN-01 |
| RF-AN-06 | F0 neuronal de alta precisión en STUDIO | IMPT | S | Runtime ML |
| RF-AN-07 | Ventana de análisis adaptada al registro detectado | IMP | L | RF-AN-02 |
| RF-AN-08 | Puerta de entrada configurable por el usuario: −50 dBFS por defecto, −40 dBFS recomendado con diafonía (coro, directo) (D-054) | IMP | L/S | RF-AN-01 |

### 6.2 Control armónico
| ID | Requisito | Prioridad | Modo | Depende de |
|---|---|---|---|---|
| RF-MID-01 | Entrada MIDI desde el teclado o el DAW (event input en VST3/CLAP; `aumf` en AU) | IMP | L/S | — |
| RF-MID-02 | Modo **Acordes**: reconoce el acorde tocado (tríadas, cuatriadas, sus, add, inversiones) con latch opcional | IMP | L/S | RF-MID-01 |
| RF-MID-03 | Modo **Directo** por canales 1–4 → H1–H4 | IMP | L/S | RF-MID-01 |
| RF-MID-04 | Modo **Directo** en un canal, repartido por altura (la nota más aguda va a H1) | IMP | L/S | RF-MID-01 |
| RF-MID-05 | Indicador "MIDI recibido" y guía de enrutado por DAW | IMP | L/S | — |
| RF-PRG-01 | Timeline de acordes (nombre + duración) anclado a PPQ, con loop, saltos y cambios de tempo | IMP | L/S | Transporte |
| RF-PRG-02 | Entrada de texto de acordes (`Am7 F/A C G`) con validación | IMP | L/S | RF-PRG-01 |
| RF-PRG-03 | Tonalidad y escala del proyecto, manuales o detectadas | IMP | L/S | — |
| RF-PRG-04 | Importar una progresión desde MIDI (archivo o grabación) y desde la detección | IMPT | S | RF-AUTO |
| RF-PRG-05 | Funcionamiento sin transporte (standalone o DAW parado): avanzar la progresión manualmente o con disparo MIDI | IMPT | L | — |
| RF-PRG-06 | Piano roll especializado | FUT | — | — |
| RF-AUTO-01 | Acordes y tonalidad desde el sidechain, con confianza; decisión al beat | IMP | L/S | Transporte |
| RF-AUTO-02 | Acordes desde la mezcla completa (incluida la voz), con confianza | IMPT | L/S | RF-AUTO-01 |
| RF-AUTO-03 | Escala y tonalidad desde la voz sola; sugerencias de acorde marcadas como "estimación" | IMPT | L/S | RF-AN-04 |
| RF-AUTO-04 | Capturar la detección en la progresión (Flujo C) | IMP | S | RF-PRG-01 |
| RF-HYB-01 | Jerarquía configurable; por defecto Manual > MIDI > Progresión > Auto | IMP | L/S | Todas las fuentes |
| RF-HYB-02 | Cambio de fuente sin cortes ni notas colgadas | IMP | L/S | RF-HYB-01 |
| RF-HYB-03 | Respaldo automático: si la fuente activa no tiene datos (no llega MIDI, no hay progresión), baja a la siguiente y lo indica | IMP | L/S | RF-HYB-01 |
| RF-HYB-04 | Corrección manual sobre cualquier acorde (gana siempre) | IMP | L/S | RF-PRG-01 |

### 6.3 Motor de armonización y alternativas
| ID | Requisito | Prioridad | Modo | Depende de |
|---|---|---|---|---|
| RF-HAR-01 | Modo **Arreglo**: asigna las notas a H1–H4 interpretando melodía, tonalidad, escala y acorde | IMP | L/S | Contexto |
| RF-HAR-02 | Modos por voz: Intervalo fijo, Diatónico, Cromático, Nota de acorde, MIDI directo | IMP | L/S | — |
| RF-HAR-03 | Extensiones y tensiones (7ª, 9ª, 11ª, 13ª) según el estilo | IMP | L/S | RF-HAR-01 |
| RF-HAR-04 | Voicings cerrados y abiertos; rangos por voz automáticos según la tesitura de la lead y ajustables | IMP | L/S | — |
| RF-HAR-05 | Voice leading con continuidad entre acordes: notas comunes, movimiento mínimo, sin cruces salvo que el estilo los permita | IMP | L/S | RF-HAR-01 |
| RF-HAR-06 | Movimiento paralelo, contrario y oblicuo como reglas ponderadas por estilo | IMP | L/S | RF-HAR-05 |
| RF-HAR-07 | Notas de paso y adornos: no cambiar la armonía por notas breves; en STUDIO, clasificación con look-ahead | IMP | L/S | RF-AN-04 |
| RF-HAR-08 | Sin choque de semitono con la lead (salvo un estilo que lo pida) | IMP | L/S | — |
| RF-HAR-09 | Estilos de v1: Natural, Pop, R&B, Soul, Close, Open, Counterpoint, Electrónico | IMP | L/S | — |
| RF-HAR-10 | Estilos adicionales (Jazz, Gospel, Urbano/Trap, Reggaetón, Amapiano, House) | IMPT | L/S | Validación por escucha |
| RF-HAR-11 | Combinaciones personalizadas (modo por voz + estilo + reglas) guardables | IMPT | L/S | — |
| RF-ALT-01 | 4 alternativas A–D por evento de acorde, distintas entre sí con una distancia mínima | IMP | L/S | RF-HAR-01 |
| RF-ALT-02 | Audición instantánea al cambiar de alternativa sin parar la reproducción | IMP | L/S | — |
| RF-ALT-03 | Selección persistente por evento, guardada en el proyecto | IMP | L/S | Estado |
| RF-ALT-04 | "Aplicar a todas las repeticiones" (sección o canción) | IMPT | S | RF-PRG-01 |
| RF-ALT-05 | Regenerar sin modificar las selecciones fijadas; historial y favoritos | IMP | L/S | RF-ALT-03 |
| RF-ALT-06 | Las alternativas tienen en cuenta el acorde anterior y el siguiente (continuidad) | IMP | S | RF-HAR-05 |
| RF-ALT-07 | En LIVE sin progresión conocida, la selección se aplica por **tipo de acorde** (p. ej. "cada vez que suene Am") | IMPT | L | RF-ALT-01 |
| RF-EDT-01 | Edición nivel 1: fijar o forzar la nota de una voz en un acorde, cambiarla de octava, mute y solo por voz | IMP | L/S | — |
| RF-EDT-02 | Editor de notas completo por voz | FUT | — | — |

### 6.4 Generación vocal
| ID | Requisito | Prioridad | Modo | Depende de |
|---|---|---|---|---|
| RF-VOC-01 | 4 voces simultáneas con un solo análisis compartido | IMP | L/S | — |
| RF-VOC-02 | Preservación de formantes (sin efecto "chipmunk") | IMP | L/S | — |
| RF-VOC-03 | Carácter **CLONE** por DSP | IMP | L/S | RF-VOC-02 |
| RF-VOC-04 | Carácter **INDEPENDENT** por DSP (desplazamiento de formantes, "edad/género", tilt espectral, vibrato propio) | IMP | L/S | — |
| RF-VOC-05 | Humanización basada en datos: dispersión de afinación (3–8 cents), desfase de ataques (10–30 ms), vibrato por voz; decorrelada entre voces | IMP | L/S | — |
| RF-VOC-06 | Control de respiraciones y consonantes por voz | IMPT | L/S | RF-AN-05 |
| RF-VOC-07 | Calidad HQ en STUDIO (phase vocoder con formantes / WORLD) | IMP | S | — |
| RF-VOC-08 | CLONE neuronal (resíntesis con vocoder condicionado por F0) en render offline | EXP | S | Runtime ML |
| RF-VOC-09 | INDEPENDENT neuronal (conversión de voz con un banco de timbres con licencia) en render offline | EXP | S | Runtime ML, datasets |
| RF-VOC-10 | Glide (portamento) configurable entre notas de cada voz | IMP | L/S | — |

### 6.5 Salidas, host y estado
| ID | Requisito | Prioridad | Modo | Depende de |
|---|---|---|---|---|
| RF-OUT-01 | **MIX**: estéreo con Dry/Wet, nivel, pan, solo y mute por voz | IMP | L/S | — |
| RF-OUT-02 | **STEMS**: salidas Lead + H1–H4 (buses auxiliares opcionales) | IMP | L/S | — |
| RF-OUT-03 | La MIX funciona siempre, aunque el host ignore los buses auxiliares | IMP | L/S | — |
| RF-OUT-04 | Alternativa "Instancia por voz" con sincronización entre instancias | IMPT | S | Estado compartido |
| RF-HOST-01 | Latencia fija por modo, reportada al DAW; cambio de modo solo con el transporte parado | IMP | L/S | — |
| RF-HOST-02 | Selector manual "Render HQ" + uso del flag offline del host cuando sea fiable | IMP | S | — |
| RF-HOST-03 | Restauración completa del estado (progresión, selecciones, overrides, voces) | IMP | L/S | — |
| RF-HOST-04 | Parámetros automatizables (niveles, Dry/Wet, estilo, modos) sin clics | IMP | L/S | — |
| RF-HOST-05 | Formatos: VST3 + Standalone (Windows) → CLAP → AU/VST3/CLAP en macOS (D-009) | IMP | — | — |
| RF-HOST-06 | Standalone con selección de interfaz (ASIO/WASAPI/CoreAudio), E/S y dispositivo MIDI, y reproducción de un archivo de referencia opcional | IMP | L | — |
| RF-PRE-01 | Presets de fábrica por estilo y uso (LIVE/STUDIO) y presets de usuario | IMP | L/S | — |
| RF-PRE-02 | Determinismo: el mismo proyecto guardado produce las mismas notas | IMP | L/S | RF-ALT-03 |

### 6.6 Interfaz (nivel funcional; el diseño corresponde a la Etapa 10)
| ID | Requisito | Prioridad |
|---|---|---|
| RF-UI-01 | Pantalla principal con: nota de la lead, notas de H1–H4, acorde actual, fuente activa y confianza, estilo, alternativas A–D del acorde actual y modo LIVE/STUDIO | IMP |
| RF-UI-02 | Timeline de progresión con alternativa seleccionada y confianza por evento | IMP |
| RF-UI-03 | Funciones avanzadas en paneles secundarios, no en la pantalla principal | IMP |
| RF-UI-04 | Identidad visual de la familia ReAnima/apeSCape; idioma español con términos de audio en inglés | IMP |
| RF-UI-05 | Interfaz redimensionable | IMP |
| RF-UI-06 | Avisos claros: no llega MIDI, multi-out no enrutado, latencia aplicada tras parar el transporte | IMP |

### 6.7 Requisitos no funcionales
| ID | Requisito | Objetivo inicial (se confirma en la Etapa 4) | Prioridad |
|---|---|---|---|
| RNF-01 | Latencia de audio en LIVE | ≤ 10 ms en los tres registros, incluido Grave (nota mínima ≥ D2) (48 kHz, sin contar el buffer del host) (D-051) | IMP |
| RNF-02 | Latencia de decisión de nota | Mediana medida desde que la F0 llega a la nota: ≤ 40 ms en Media y Aguda, ≤ 50 ms en Grave. El p90 se vigila aparte (KI-006) (D-051) | IMP |
| RNF-03 | Latencia de decisión de acorde (Auto) | ≤ 1/4 de beat tras el cambio real | IMPT |
| RNF-04 | CPU en LIVE, 4 voces + análisis | ≤ 15 % de un núcleo en i5-11 / Ryzen 5600 / M1, a 48 kHz y 128 muestras | IMP |
| RNF-05 | CPU en STUDIO en tiempo real, 4 voces HQ | ≤ 50 % de un núcleo | IMP |
| RNF-06 | Render neuronal offline | Velocidad que se fijará con la PoC-7; sin GPU obligatoria | EXP |
| RNF-07 | Motor armónico | ≤ 1 ms por cambio de acorde en LIVE; arreglo completo de 200 acordes en STUDIO en ≤ 1 s | IMP |
| RNF-08 | Seguridad en tiempo real | Sin reservas de memoria, bloqueos ni E/S en el hilo de audio (verificado con RTSan/pruebas) | IMP |
| RNF-09 | Calidad | Sin clics ni discontinuidades (detector automático, como el ClickCheck de ReAnima); calidad MUSHRA interna ≥ "buena" en intervalos de 3ª a 6ª | IMP |
| RNF-10 | Precisión de F0 (LIVE) | Tasa de errores de octava < 1 % de las tramas sonoras en Vocadito y en los coros; RPA ≥ 90 % | IMP |
| RNF-11 | Precisión de acordes (sidechain, causal) | WCSR majmin ≥ 75 % en el conjunto de prueba interno | IMPT |
| RNF-12 | Memoria | ≤ 150 MB sin modelos neuronales cargados; los modelos se cargan solo cuando se usan | IMPT |
| RNF-13 | Carga | Instancia lista en ≤ 1 s (sin ML) | IMPT |
| RNF-14 | Estabilidad | Sesión de 2 h sin fugas ni degradación; cambios de buffer y de frecuencia de muestreo sin cuelgues | IMP |
| RNF-15 | Funcionamiento local | Sin red ni servicios externos | IMP |
| RNF-16 | Frecuencias de muestreo | 44,1–96 kHz; referencia 48 kHz | IMP |
| RNF-17 | Licencias | Permisivas por defecto (D-027); inventario de código, pesos y datos | IMP |

---

## 7. Mapa de funcionalidades por versión

| Versión | Contenido |
|---|---|
| **v0.x (PoC, Etapa 4)** | Pruebas aisladas: host/DAW, F0 en voces graves, PSOLA, shifter STUDIO, acordes, motor armónico, neuronal y runtime |
| **v1.0** | Todo lo IMP: LIVE + STUDIO DSP, 3 fuentes + jerarquía, modo Arreglo y modos por voz, 8 estilos, alternativas A–D persistentes, edición de nivel 1, CLONE/INDEPENDENT por DSP, MIX + STEMS, VST3 + Standalone en Windows |
| **v1.1** | IMPT: CLAP, mezcla completa, estimación desde la voz, estilos de género adicionales, aplicar a repeticiones, instancia por voz, importación desde MIDI |
| **v1.2** | macOS (AU `aumf`/`aufx`, VST3, CLAP) |
| **Experimental** | CLONE/INDEPENDENT neuronales en render offline |
| **Futuro** | Piano roll, editor de notas completo, corrección de la lead, más de 4 voces |

---

## 8. Criterios de aceptación del producto v1.0

1. **Sin programar notas:** en los flujos A, B y C, un usuario obtiene un arreglo de 4 voces musicalmente correcto sin editar ninguna nota. Se verifica con las sesiones de prueba de referencia y escucha interna.
2. **Continuidad:** en una progresión de 16 acordes, ninguna voz salta más de una 5ª entre acordes consecutivos, salvo que lo pida el estilo o la alternativa D, y no hay cruces de voces en los estilos que los prohíben (test automático del motor).
3. **Alternativas:** las 4 alternativas de cada acorde son distintas, persistentes y deterministas. Guardar, cerrar y reabrir el proyecto produce exactamente las mismas notas (test automático).
4. **LIVE:** la latencia medida cumple RNF-01 y la CPU cumple RNF-04 en el hardware de referencia.
5. **Calidad:** RNF-09 y RNF-10 cumplidos; ningún stem presenta clics.
6. **Host:** el plugin funciona en la matriz de DAW validada en la PoC-9. MIX funciona en todos los DAW; las limitaciones de MIDI y multi-out están documentadas y avisadas en la UI.
7. **Estado:** RF-HOST-03 y RNF-14 cumplidos.
8. **Identidad visual:** la UI es reconocible como parte de la familia ReAnima/apeSCape (validación del usuario).

---

## 9. Decisiones abiertas de producto (con recomendación)

| # | Cuestión | Recomendación |
|---|---|---|
| P-1 | ¿A qué se asocia la alternativa elegida: al evento concreto, a todas las repeticiones del acorde o a la sección? | Por defecto al **evento**, con el botón "aplicar a repeticiones" (RF-ALT-04). En LIVE sin progresión, por tipo de acorde (RF-ALT-07). |
| P-2 | Nombres de las alternativas | A Segura · B Color · C Abierta · D Independiente (internamente son pesos de coste); en la UI, letra + etiqueta corta. |
| P-3 | Comportamiento de voces sin nota en MIDI directo | Silencio por defecto; opción "rellenar con Arreglo". |
| P-4 | Estilos de v1 | Los 8 de RF-HAR-09; los de género (reggaetón, amapiano, trap) en v1.1 por falta de material de evaluación (R10). |
| P-5 | Latch en el modo Acordes | Activado por defecto (el acorde se mantiene hasta el siguiente). |
