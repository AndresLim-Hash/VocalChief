# VocalChief — Arquitectura técnica

Versión 0.1 (Etapa 3), 21-12-2026 · Estado: **validada** (21-12-2026)

Implementa `PRODUCT_REQUIREMENTS.md` v0.2. Las decisiones de arquitectura están en `DECISION_LOG.md` (D-031 y siguientes); el enrutado y la latencia, en `AUDIO_ROUTING_SPEC.md`.

---

## 1. Principios

1. **Núcleo sin framework.** Todo el DSP, el análisis y la armonía viven en `src/core`, en C++20 puro y sin JUCE. Así es testable y portable, y sobrevive a un cambio de framework (patrón de apeSCape, `apescape_dsp`).
2. **El hilo de audio solo hace trabajo acotado:**
   - no reserva memoria, no bloquea y no hace E/S;
   - todo lo pesado (reconocimiento de acordes, búsqueda Viterbi, ML, carga de modelos) va en otros hilos;
   - el audio consume sus resultados ya hechos.
3. **Determinismo.** El arreglo es función pura de cuatro cosas: la progresión, las notas de la lead, el estilo y una semilla por evento. Lo aleatorio (humanización) usa semillas derivadas del ID del evento y de la voz.
4. **Lo que funciona primero.** LIVE es 100 % DSP. Lo neuronal es una capa opcional (`VC_WITH_ML`) que nunca es imprescindible.
5. **Respaldo siempre:** la salida MIX funciona aunque el host ignore los buses auxiliares, y la jerarquía de fuentes baja de nivel cuando una fuente no tiene datos.

---

## 2. Diagrama general (capas)

```
┌──────────────────────────────────────── Host (DAW / Standalone) ───────────────────────────────────────┐
│  VST3 · AU(aumf) · CLAP (clap-juce-extensions) · Standalone (JUCE: ASIO/WASAPI/CoreAudio + MIDI)          │
└───────────────┬───────────────────────────────────────────────────────────────────────┬────────────────┘
                │ audio, MIDI, transporte, parámetros, estado                           │ ventana
┌───────────────▼──────────────────── src/plugin (JUCE) ───────────────┐   ┌────────────▼───────────── src/ui (JUCE) ─────────────┐
│ VcProcessor · BusLayout · Params (APVTS) · TransportReader           │   │ family/Look · VoiceMap · ChordLane · AltPad · Strips  │
│ StateIO (ValueTree + stateVersion) · LatencyManager · Telemetry      │◄──┤ Guide · lee la Telemetry a 30 Hz, envía comandos      │
└───────────────┬──────────────────────────────────────────────────────┘   └───────────────────────────────────────────────────────┘
                │ API C++ del núcleo (sin JUCE)
┌───────────────▼─────────────────────────────── src/core ────────────────────────────────────────────────┐
│ analysis/   VAD · PitchTracker (MPM adaptativo + votos de octava) · NoteTracker                         │
│ recognition/ ChromaFrontEnd · ChordEstimator · KeyEstimator · BeatAggregator                            │
│ harmony/    ChordModel · Sources (Midi/Progression/Auto/Manual) · HybridController · StyleProfiles       │
│             VoicingGenerator · CostModel · Search (Greedy/Beam/Viterbi) · Alternatives · Arrangement     │
│ voice/      SharedAnalysis (marcas de pitch) · PsolaVoice ×4 · HqShifter (Signalsmith/WORLD) · Humanizer │
│             Character (CLONE/INDEPENDENT DSP) · VoiceRouter                                             │
│ state/      Project (Progression, Selections, Overrides, VoiceConfig) · Serialización · Versionado       │
│ rt/         SpscFifo · SnapshotExchange · ScratchArena · RtAssert                                       │
└───────────────┬─────────────────────────────────────────────────────────────────────────────────────────┘
                │ opcional (VC_WITH_ML)
┌───────────────▼───────── src/ml ─────────┐
│ anira + ONNX Runtime (CPU EP)            │
│ F0 neuronal · Vocoder CLONE · VC INDEP.  │
└──────────────────────────────────────────┘
```

---

## 3. Hilos y comunicación

| Hilo | Prioridad | Qué hace | Nunca hace |
|---|---|---|---|
| **Audio** (host) | tiempo real | Análisis de la lead, F0, nota, fusión de fuentes, decisión LIVE (greedy) o lectura del arreglo STUDIO, síntesis ×4, mezcla y enrutado, escritura de telemetría | reservar memoria, bloquear, E/S, esperar a otro hilo |
| **Reconocimiento** | alta | Chroma, acordes y tonalidad del sidechain o de la mezcla, a ritmo de tramas; agregación al beat | tocar el audio de salida |
| **Compositor** | normal | Viterbi sobre la progresión, cálculo de las alternativas A–D, regeneración, "aplicar a repeticiones" | ejecutarse durante el bloque de audio |
| **ML** (pool de anira) | normal/alta | Inferencia neuronal (STUDIO / render) | estar en la ruta LIVE |
| **Mensajes** (JUCE) | UI | UI, edición de la progresión, aviso de cambio de latencia (por temporizador; aprendizaje de apeSCape), guardar y cargar | procesar audio |
| **Carga** | baja | Cargar modelos y presets, decodificar recursos | — |

### Canales entre hilos (todos sin bloqueo para el audio)

| De → a | Mecanismo | Contenido |
|---|---|---|
| Audio → Reconocimiento | `SpscFifo<float>` (anillo fijo) | Tramas del sidechain o de la mezcla + PPQ |
| Reconocimiento → Audio | `SpscFifo<ChordEvent>` | Acorde/tonalidad detectados con confianza y PPQ de validez |
| Compositor → Audio | `SnapshotExchange<Arrangement>` | Arreglo inmutable publicado con un intercambio atómico de puntero. El snapshot viejo se libera en el hilo de mensajes (retiro diferido), nunca en el de audio |
| UI → Audio | Parámetros APVTS (atómicos) + `SpscFifo<Command>` | Selección de alternativa, fijar nota, audición |
| Audio → UI | `Telemetry` (buffers fijos, escritura sin bloqueo) | F0, notas H1–H4, acorde, fuente, confianza y medidores, leídos a 30 Hz |
| Audio → Mensajes | Atómico "latencia pedida" | El hilo de mensajes la aplica cuando el transporte está parado (D-025) |

El `SnapshotExchange` garantiza que un cambio de alternativa o una regeneración **nunca produzca un arreglo a medias**: el audio ve el snapshot anterior o el nuevo completo.

---

## 4. Ruta de audio por bloque

### LIVE
```
lead (mono/estéreo→mono)
  → Ring de análisis
  → VAD + zonas sordas
  → PitchTracker
      · MPM con ventana adaptativa al último periodo
      · votos de octava + confianza
  → NoteTracker
      · histéresis en cents, mediana ≥ 1 ciclo de vibrato, duración mínima
  → HybridController
      · eventos MIDI del bloque
      · último ChordEvent de Auto
      · progresión en el PPQ actual
      · overrides manuales
  → Decisión LIVE (solo ante un cambio de nota o de acorde)
      · Greedy/Beam sobre los candidatos precalculados del estilo y de la alternativa activa
      · ≤ 1 ms (RNF-07)
  → notas objetivo H1–H4 (+ glide)
  → SharedAnalysis: marcas de pitch, una vez
  → PsolaVoice ×4: síntesis desde las marcas compartidas, formantes conservados, carácter
  → Humanizer: dispersión, desfase y vibrato decorrelados por voz
  → VoiceRouter: MIX (Dry/Wet, nivel, pan) o STEMS
  → Telemetry
```
- Latencia reportada al host: **0**. La lead sale sin retardo y las armonías llegan con la latencia de análisis (D-036).

### STUDIO (tiempo real HQ)
- Se reporta una latencia fija `L_studio` (look-ahead de decisión + latencia del shifter HQ), que se fijará tras las PoC.
- La decisión de nota usa la nota siguiente, y el arreglo viene del snapshot Viterbi.
- El shifter de cada voz es `HqShifter` (Signalsmith Stretch con formantes, 80 ms) si sube ≥ +7, y PSOLA retrasado en el resto (D-059/D-060, PoC-4). WORLD queda como alternativa sin evaluar.

### STUDIO, render HQ (offline)
- Se activa si el usuario marca "Render HQ" o si el host avisa de forma fiable de que está renderizando offline.
- Permite tareas más caras: F0 neuronal, vocoder CLONE y conversión INDEPENDENT. La inferencia se ejecuta en el pool de anira, pero el bloque puede **esperar** su resultado, porque en render offline no hay plazo de tiempo real. Sin ML, se usa el DSP HQ.

---

## 5. Modelo de datos del núcleo (resumen)

```
Project
 ├─ key, scale, style, mode(LIVE/STUDIO), outputMode(MIX/STEMS)
 ├─ Progression: [ChordEvent { id, ppqStart, ppqLength, symbol, source, confidence, locked }]
 ├─ Selections: map<eventId, { alt: A–D, pinnedNotes[4]?, octave[4], lockedAt }>, history, favourites
 ├─ TypeSelections (LIVE sin progresión): map<chordType, alt>
 ├─ VoiceConfig[4]: { mode, range, character, formant, humanize, level, pan, mute, solo, output }
 └─ SourceHierarchy: orden + habilitadas
Arrangement (inmutable, del compositor)
 └─ por evento: alternatives[4] → voicing { notes[4] } + coste + metadatos; por defecto, alt seleccionada
```
- El estado se guarda en un ValueTree con `stateVersion` (patrón de ReAnima), con conversión de versiones antiguas.
- El `Arrangement` **no se guarda**: se recalcula de forma determinista desde el `Project`. Lo único que persiste son las selecciones y las notas fijadas (RF-PRE-02).

---

## 6. Arquitectura de ML (opcional)

- **Activación:** `VC_WITH_ML` es una opción de CMake desactivada mientras no la validen la PoC-7 y la PoC-8. Sin ella, el binario no lleva ONNX Runtime.
- **Pila:** anira (Apache-2.0) + ONNX Runtime con el proveedor de ejecución de CPU. CoreML y DirectML se probarán, pero no son obligatorios (D-008: no hay GPU garantizada).
- **Modelos:** se guardan en `Documentos/Blackpanda/VocalChief/Models`, fuera del binario, y los carga el hilo de carga cuando se usan por primera vez. Cada modelo está registrado en `THIRD_PARTY.md` con la licencia del código y la de los pesos (D-027).
- **Uso:** solo en el render offline de STUDIO, y opcionalmente como "juez" lento de octava en STUDIO. Si el modelo no está listo, se usa el DSP HQ sin cortes.

---

## 7. Adaptadores de formato

| Formato | Mecanismo | Particularidades |
|---|---|---|
| VST3 | Wrapper de JUCE 9.0.4 | Bus de eventos de entrada para MIDI; `JUCE_VST3_EMULATE_MIDI_CC_WITH_PARAMETERS=0` (igual que apeSCape) |
| AU | Wrapper de JUCE, `kAudioUnitType_MusicEffect` (**aumf**) | Igual que apeSCape. En Logic recibe MIDI (efecto controlado por MIDI); se verifica en la PoC-9 |
| CLAP | clap-juce-extensions (commit fijado, verificado en apeSCape con JUCE 9.0.4 y Reaper 7.86) | No declarar *in-place* el par mono→estéreo (D-029). En Reaper, preferir VST3: el primer render puede usar la latencia antigua tras un cambio (hallazgo de apeSCape) |
| Standalone | `juce_add_plugin` STANDALONE | Selección de dispositivo, E/S y MIDI. Opción de reproducir un archivo de referencia (RF-HOST-06) |

---

## 8. Selección tecnológica y licencias

| Pieza | Elección | Licencia | Verificación |
|---|---|---|---|
| Framework | **JUCE 9.0.4** (submódulo, el mismo commit que apeSCape) | AGPLv3 / comercial; uso interno con plan Starter | ✅ versión local verificada (resuelve el conflicto 9.0.4/9.0.7 de la Etapa 1) |
| CLAP | **clap-juce-extensions** (submódulo, commit de apeSCape) | MIT | ✅ Etapa 1; compila con JUCE 9.0.4 (apeSCape) |
| VST3 / ASIO | Incluidos en JUCE / SDK de Steinberg | MIT (VST3 ≥ 3.8); ASIO propietario gratuito o GPLv3 | ⚠️ Comprobar qué versión del SDK VST3 trae JUCE 9.0.4. ASIO solo afecta a la Standalone; aceptar su licencia propietaria |
| Shifter LIVE | **PSOLA propio** | propia | — |
| F0 LIVE | **MPM/NSDF + YIN + votos, propios** | propia | — |
| Shifter STUDIO | **Signalsmith Stretch 1.4.0** (+ Linear 0.6.4) en `external/`, híbrido con PSOLA (D-060) | MIT | ✅ LICENSE leído al importarlo (`THIRD_PARTY.md`); latencia medida en la PoC-4: 80 ms con bloque de 80 ms (D-059) |
| Vocoder STUDIO (candidato) | **WORLD** | BSD modificada | ✅ según el sitio oficial ([descarga](https://www.isc.meiji.ac.jp/~mmorise/world/english/download.html)); revisar LICENSE.txt al importarlo |
| Acordes / tonalidad | **Front-end, plantillas y HMM causal propios** (D-061) + perfiles de Temperley (D-062); CRNN aplazado (PoC-5) | propia | — |
| Motor armónico | **Propio** | propia | — |
| ML runtime | **anira + ONNX Runtime** | Apache-2.0 / MIT | ✅ anira ([docs](https://anira-project.github.io/anira)); ⚠️ ONNX Runtime: confirmar en el repo al importarlo |
| Red pequeña en tiempo real | RTNeural (solo si hace falta) | BSD-3 | Etapa 1 (fuente secundaria) |
| F0 neuronal STUDIO | SwiftF0 (ONNX) | Código MIT; **datos parcialmente no comerciales** | ⚠️ Válido para uso interno; si se comercializara, reentrenarlo (R9) |
| FIFO / snapshot | **Propios** (`rt/`), sin dependencia | propia | — |
| Disponibles para uso privado (D-065; antes excluidos por D-027) | Rubber Band, aubio, Essentia, NNLS/Chordino, vocoders openvpi | GPL/AGPL/NC | Utilizables mientras el plugin no se distribuya |

Datasets (D-026):

| Dataset | Licencia | Estado |
|---|---|---|
| Vocadito | Creative Commons, sin versión confirmada ([Zenodo](https://zenodo.org/records/5557945)) | ⚠️ Comprobar el campo de licencia de Zenodo al descargarlo |
| Dagstuhl ChoirSet | **CC BY-NC-SA 4.0** según el campo de licencia de Zenodo (v1.2.3, registro 4618287); no CC BY como decían las fuentes secundarias | ✅ Válida para evaluación y entrenamiento en uso privado (D-065). ❌ No se pueden incluir sus datos ni modelos entrenados con ella en un producto comercial |
| Vocadito | CC BY 4.0 (Zenodo, registro 5578807) | ✅ Verificada al descargar (21-12-2026) |
| GuitarSet v1.1.0 | **CC BY 4.0** (campo de licencia de Zenodo, registro 3371780) | ✅ Verificada al descargar (21-12-2026): anotaciones y audio de micro (696 MB, MD5 verificado). Permite incluso uso comercial con atribución |
| ESMUC Choir, Cantoría, Choral Singing Dataset | **CC BY-NC 4.0** (campo de licencia de Zenodo) | ✅ Verificadas al descargar (22-12-2026). Uso privado (D-065) |
| GTSinger, VocalSet | CC BY-NC-SA 4.0 y CC BY 4.0 | ✅ Verificadas al descargar (22-12-2026); condiciones en D-067 |

---

## 9. Estructura del proyecto

```
VocalChief/
├─ CMakeLists.txt · CMakePresets.json (release, debug, asan[, clang-rtsan])
├─ external/                 submódulos fijados: JUCE (9.0.4), clap-juce-extensions
├─ third_party/              copias con LICENSE: signalsmith-stretch, world, (anira, onnxruntime con VC_WITH_ML)
├─ src/
│  ├─ core/                  C++20 sin JUCE: analysis/ recognition/ harmony/ voice/ state/ rt/
│  ├─ plugin/                VcProcessor, BusLayout, Params, Transport, StateIO, LatencyManager, Telemetry
│  ├─ ui/                    family/ (Look copiado de ReAnima), views/, guide/
│  └─ ml/                    (opcional) adaptador de anira
├─ tests/                    CoreTests (armonía, determinismo, F0 sintético), HostTests, UiSnapshot,
│                            ClickCheck, CpuBench, RtAllocCheck
├─ poc/                      Prototipos de la Etapa 4 (targets independientes; rama experimental/*)
├─ tools/                    reaper/ (Lua, modelo apeSCape), datasets/ (descarga + manifiesto), scripts/
├─ data/                     (ignorado por git) audio de datasets y renders
├─ research/ · research_notes/ · reports/
└─ docs/
```

---

## 10. Verificación integrada (patrón de la familia)

| Herramienta | Qué valida | Origen |
|---|---|---|
| `CoreTests` | Armonía (sin cruces, saltos, distancia entre alternativas), determinismo bit a bit, F0 con señales sintéticas | nuevo |
| `HostTests` | Buses, frecuencias de muestreo, tamaños de bloque (incluidos 0 y mayores de lo anunciado), troceo, latencia declarada igual a la medida (también en bypass), estado, parámetros al azar, transporte extremo, instancias en paralelo | patrón de apeSCape (122 comprobaciones) |
| `RtAllocCheck` | Ninguna reserva de memoria en el hilo de audio (contador de `new`/`malloc`) | patrón de ReAnima y apeSCape |
| `ClickCheck`, `CpuBench` | Discontinuidades y CPU por configuración | patrón de ReAnima |
| `UiSnapshot` | Capturas sin DAW, tooltips, escalado de 60 a 150 % | patrón de ambos |
| Reaper portable + Lua | Carga, latencia, render, estado en VST3 y CLAP | `apeSCape/tools/reaper` |
| Validador VST3 de Steinberg | Conformidad VST3 | ya usado en apeSCape |
| pluginval / clap-validator / auval | Conformidad | ⚠️ Ejecutar binarios descargados requiere aprobación del usuario |
| RTSan (Clang) | Violaciones de tiempo real | ⚠️ **Clang no está instalado** (D-042) |
