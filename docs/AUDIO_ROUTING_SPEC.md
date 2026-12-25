# VocalChief — Especificación de audio, enrutado y latencia

Versión 0.1 (Etapa 3), 21-12-2026 · Estado: **validada** (21-12-2026)

## 1. Formatos de audio
- **Frecuencias de muestreo:** de 44,1 a 96 kHz; la referencia es 48 kHz (RNF-16). A 96 kHz el coste se duplica sin bajar la latencia en ms, porque el análisis se mide en periodos.
- **Bloques:** el plugin acepta cualquier tamaño, incluido 0 y bloques mayores que el anunciado (como hace FL Studio). El procesamiento interno no depende del troceo del host: dos tamaños de bloque distintos deben dar el mismo resultado (prueba de HostTests).
- **Precisión:** float32 en el audio. Las posiciones de lectura usan parte entera y fracción por separado, para no perder precisión en sesiones largas (lección de ReAnima).

## 2. Buses

| Bus | Tipo | Canales | Obligatorio |
|---|---|---|---|
| **Main In** | entrada | mono o estéreo (estéreo → suma mono para el análisis) | sí |
| **Sidechain** | entrada | mono o estéreo | no (solo Auto) |
| **Main Out** | salida | estéreo | sí |
| **H1 Out … H4 Out** | salida auxiliar | estéreo | no (solo STEMS) |
| **MIDI In** | eventos | VST3: bus de eventos; CLAP: puerto de notas; AU: `aumf` | no (solo MIDI) |

Disposiciones rechazadas: salida mono y canales envolventes (5.1 o más).

## 3. Modos de salida

| Modo | Main Out | H1–H4 Out |
|---|---|---|
| **MIX** | Lead (Dry) + armonías (Wet) con nivel y pan por voz | silencio |
| **STEMS** (buses auxiliares activos) | **Lead sola**, alineada | cada armonía en su bus. El pan por voz solo se aplica si "Pan en stems" está activado; por defecto, centrada |
| **STEMS** sin buses auxiliares activos en el host | se comporta como **MIX** | — |

En el último caso la UI avisa: «El DAW no ha conectado las salidas H1–H4: se usa MIX» (RF-OUT-03, RF-UI-06).

- **Mono:** la suma L+R de MIX no puede cancelar ninguna voz. La humanización estéreo se limita para mantener la correlación L/R ≥ 0,3 (regla de ReAnima).
- **Alternativa "Instancia por voz"** (RF-OUT-04): varias instancias del plugin, cada una con su parámetro "Voz única = Hn", producen la misma armonía porque el motor es determinista. No hace falta comunicar las instancias entre sí, solo darles el mismo estado.

## 4. Latencia

| Modo | Latencia reportada al host | Latencia real de las armonías | Lead |
|---|---|---|---|
| **LIVE** | **0** | Análisis PSOLA/F0. Objetivo: ≤ 10 ms en los tres registros, Grave incluido (RNF-01, D-024, D-051) | sin retardo |
| **LIVE + "Alinear lead"** (opción) | = latencia de las armonías | igual | retrasada lo mismo, alineada con las armonías |
| **STUDIO** | **`L_studio` fija** (look-ahead de decisión + shifter HQ; valor tras la PoC-4) | compensada por el host | retrasada `L_studio`, compensada |

Reglas:
1. **Latencia fija por modo.** Solo cambia al cambiar de modo o de tesitura, y únicamente con el transporte parado (D-025). El hilo de mensajes la aplica por temporizador, nunca desde el hilo de audio (lección de apeSCape).
2. **El bypass del host respeta la latencia:** `processBlockBypassed` retrasa la entrada lo mismo que declara el plugin (fallo encontrado y corregido en apeSCape).
3. **Tesitura de la lead:** el parámetro *Registro* (Aguda/Media/Grave, o Auto mientras el transporte está parado) fija la ventana máxima de análisis y, con ella, la latencia de LIVE.
4. **Por qué LIVE reporta 0:** la lead debe sonar al instante en los auriculares del cantante. Que las armonías lleguen entre 10 y 15 ms más tarde queda dentro de la asincronía natural de un grupo vocal: la investigación de la Etapa 1 midió de 10 a 95 ms entre cantantes reales y un umbral de fusión de unos 40 ms.
5. **Decisión armónica:** la nota se decide en ≤ 40 ms en mediana desde que la voz llega a ella, ≤ 50 ms en Grave (RNF-02, D-051) y el acorde de Auto en ≤ 1/4 de beat (RNF-03). Ese retardo no es latencia de audio: la voz sigue sonando con la decisión anterior hasta que llega la nueva.

## 5. Transporte
- **Datos que se leen del host:** PPQ, tempo, compás, estado de reproducción, bucle y posición del inicio del compás.
- **Si faltan datos** (tempo 0, negativo o ausente, posición negativa o lejana, retrocesos): se conserva el último valor válido, con 120 BPM al empezar (lección de apeSCape).
- **Sin transporte** (Standalone o DAW parado): la progresión avanza manualmente o con disparo MIDI (RF-PRG-05), y la decisión de Auto se toma por tiempo, no por beat.

## 6. Standalone
- **Audio:** ASIO o WASAPI en Windows y CoreAudio en macOS, con selección de entradas (lead y sidechain) y salidas. Si la interfaz tiene suficientes canales, se ofrecen las 10 salidas de STEMS.
- **MIDI:** selección del dispositivo MIDI de entrada.
- **Reproductor:** un archivo de referencia opcional que alimenta el sidechain, para practicar sin DAW.
