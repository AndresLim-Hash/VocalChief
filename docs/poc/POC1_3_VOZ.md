# PoC-1/2/3: detector de F0, notas y PSOLA LIVE

Rama `experimental/poc-1-3` (sale de `experimental/poc-9`). Fecha: 21-12-2026.
- Código del núcleo, sin JUCE: `src/core/analysis/PitchTracker.h`, `NoteTracker.h`, `src/core/voice/PsolaShifter.h` y `src/core/rt/Fft.h`.
- Banco de medida: `tests/poc/PocVoice.cpp` (target `VcPocVoice`).
- Tablas completas: [resultados_poc1_3.md](resultados_poc1_3.md).

## Material y límites de la medida
- En este equipo no hay grabaciones de voz. Se mide con un **banco de voz cantada sintética** con verdad exacta por muestra:
  - fuente armónica de −6 dB/oct;
  - formantes de las 5 vocales, femeninos ×1,17;
  - vibrato de 5,5 Hz con entrada retardada, de 40 c y una variante de 80 c;
  - jitter de 0,3 % y shimmer;
  - portamentos de 60 ms en ligados, ataques y caídas;
  - respiración de −32 dB y una variante de −16 dB;
  - fricativas y silencios;
  - saltos de octava.
- Hay 4 voces de 14 s cada una: bajo (E2–E4), tenor (C3–A4), contralto (F3–E5) y soprano (C4–C6).
- **Este material es más limpio que una voz real.** Sirve para medir latencia, afinación de salida, estabilidad de notas, CPU y la mecánica de PSOLA. **No sirve para afirmar RNF-10 en voz real** ni para elegir entre MPM, YIN y Votado: los tres dan ~100 %. Esa validación necesita Vocadito o Dagstuhl, que hay que descargar con tu permiso.
- CPU: una muestra de ingeniería de Intel a 2,6 GHz cuyo modelo no se puede identificar. Las cifras de CPU son orientativas.

## PoC-1: F0 LIVE
**Diseño:**
- NSDF (MPM) con autocorrelación por FFT sobre una ventana de 2 periodos de la nota más grave del registro, con una decisión cada 2,5 ms.
- Del mismo cálculo sale la CMND de YIN.
- El modo **Votado** decide entre MPM, YIN y la continuidad con el periodo anterior. Además, una **guarda de octava** solo acepta un salto de más de ~6,5 semitonos si dura 7,5 ms.
- La sonoridad se decide por claridad y nivel, con histéresis.

| Registro (nota mínima) | Ventana | Retraso del centro de la ventana | CPU por trama |
|---|---|---|---|
| Grave (D2) | 27,8 ms | 13,9 ms | ~46 µs (1,9 % de un núcleo) |
| Media (A2) | 18,5 ms | 9,3 ms | ~43 µs |
| Aguda (E3) | 12,5 ms | 6,3 ms | ~21 µs |

**Resultados con voz sintética:**
- RPA estable del 100 % en todas las voces y registros.
- Errores de octava ≤ 0,06 % de las tramas sonoras.
- Recall de sonoridad ≥ 99,4 % y 0 % de falsas alarmas.
- Lo mismo con vibrato de 80 c y con respiración a −16 dB.
- Usar el registro Grave para una voz aguda también funciona, con más latencia.

**Conclusión:** la mecánica cumple, y la CPU es despreciable. Con voz real (ver abajo) se elige Votado con umbral 0,97, y RNF-10 se cumple.

## PoC-2: notas
**Diseño:**
- Mediana de 25 ms.
- **Sin decisión si la dispersión en la ventana supera 0,75 semitonos**, es decir, durante un portamento.
- Umbral de cambio de 0,8 semitonos, que crece con la **amplitud de vibrato medida** en la nota actual hasta 0,95.
- Espera de 60 ms sin voz antes de soltar la nota.

| | Bajo | Tenor | Contralto | Soprano |
|---|---|---|---|---|
| Cambios detectados (40 c / 80 c) | 100 % / 100 % | 100 % / 100 % | 100 % / 100 % | 100 % / 100 % |
| Cambios espurios (40 c / 80 c) | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| Notas < 150 ms detectadas | 6/6 | 3/3 | 2/2 | 1/1 |
| Latencia de decisión, mediana (p90) | 45–48 ms (52) | 38 ms (48) | 32 ms (45–48) | 32 ms (48) |

Proceso de ajuste:
1. La primera versión daba entre 17 y 54 cambios espurios por frase, todos en los portamentos, porque se anunciaban las notas intermedias del glissando.
2. El criterio de dispersión eliminó los espurios con vibrato de 40 c.
3. El umbral adaptado al vibrato eliminó los de 80 c.
4. Una mediana de 20 ms baja la latencia unos 4 ms pero devuelve de 2 a 4 espurios por frase, así que se descarta.

La latencia se mide desde la mitad del portamento o desde el inicio del ataque, el criterio más estricto. **RNF-02 (≤ 40 ms) se cumple en mediana en Media y Aguda, pero no en Grave (45–48 ms)**, porque su ventana es de 28 ms. D-051 (confirmada) ajusta RNF-02 a ≤ 50 ms en Grave.

## PoC-3: PSOLA LIVE, 1 análisis → 4 voces
**Diseño:**
- **Marcas de análisis predictivas**: una por periodo estimado, hasta un periodo por delante de la entrada.
- Cada voz coloca granos Hann de 2 periodos cada T/ratio y los **suma de forma incremental**: cada grano solo lee la entrada que ya ha llegado.
- Se comparan dos formas de elegir la marca: *Causal* (marca ≤ síntesis, latencia algorítmica de 4 muestras) y *Nearest* (marca más cercana, hasta medio periodo máximo por delante).
- En los tramos sin voz hay granos fijos de 5 ms sin desplazamiento, a −12 dB (RF-AN-05).
- Ganancia: la suma de granos de otro intervalo es casi incoherente, con potencia ≈ 0,75·r. Se compensa con la ganancia `1/√(0,75·r)`, que pasa a la coherente `1/r` cerca del unísono.

**Latencia de contenido**, medida con un escalón de amplitud y la envolvente RMS de un periodo:

| Registro | Causal: algorítmica / contenido (+4, +7, +12, −5) | Nearest: algorítmica / contenido |
|---|---|---|
| Grave | 0,08 ms / 4,2 · 5,7 · 2,6 · **8,5** ms | 7,0 ms / 4,2 · 5,6 · 7,2 · 8,4 ms |
| Media | 0,08 ms / 2,3 · 4,3 · 2,6 · 3,5 ms | 4,7 ms / 6,9 · 4,7 · 2,6 · 4,0 ms |
| Aguda | 0,08 ms / 0,3 · 1,4 · 0,4 · 3,0 ms | 3,2 ms / 2,5 · 3,4 · 3,0 · 1,1 ms |

→ **≤ 8,5 ms en los tres registros, también en Grave**, por debajo de los ~12–15 ms que D-024 preveía para los graves. A esto se suma el buffer del host.

**Calidad (intervalos +2, +4, +7, +12, −3, −5, −7 y −12, en todas las voces):**
- **Afinación de la salida:** error mediano de 0,3–2 cents. En casi todo, el 100 % de las tramas queda a ≤ 20 c.
- **Formantes:** distancia entre envolventes cepstrales de entrada y salida de 1–4,3 dB, frente a 2,5–11 dB si se remuestrea. Por ejemplo, el bajo a +12: 1,4 dB frente a 11,0 dB. Los formantes se conservan.
- **Nivel:** ±1 dB tras el modelo de ganancia (antes había entre −1 y −8,5 dB). La excepción es +7, que queda a −2 dB.
- **CPU del análisis + 4 voces: 2,6 % de un núcleo** (RNF-04: ≤ 15 %). Hay **0 reservas de memoria** en `process()`.
- Causal frente a Nearest (tenor, 8 intervalos): la misma calidad medible, con un error mediano de 0,8–2,0 c frente a 0,5–1,3 c. La diferencia de latencia solo importa en Media y Aguda. **La elección queda para la escucha.**

**Límites encontrados (ver KNOWN_ISSUES):**
1. **Salida por encima de C6** (por ejemplo, soprano +12 hasta B6): PSOLA genera un subarmónico, porque la fundamental de salida cae donde la envolvente del grano es nula. Ninguna tesitura de armonía llega ahí. El motor armónico (PoC-6) debe limitar las voces a ≤ C6.
2. **Bajo con saltos ascendentes de +7 o más:** la fundamental de salida baja unos 10 dB respecto al 2º armónico, así que la voz suena más delgada. El 5–8 % de las tramas se miden una octava arriba por este motivo. Se puede compensar con un realce de graves por intervalo, o pasar a la PoC-4 (shifter STUDIO e híbrido).
3. +7 queda 2 dB por debajo del resto.

## Validación con voz real (21-12-2026)
Material:
- **Vocadito**: 40 voces solistas, 13,6 min, 44,1 kHz, con F0 y notas anotadas. CC BY 4.0.
- **Dagstuhl ChoirSet v1.2.3**: 8 cantantes de dos cuartetos SATB con **F0 anotada a mano**, 18,8 min, 22,05 kHz. Licencia CC BY-NC-SA 4.0, solo para evaluación interna.
  - Se mide con el **micro de mano (DYN)**, que recoge diafonía de los demás cantantes.
  - El micro de laringe (LRX) aparece solo como referencia; es una señal atípica.

Tablas completas en [resultados_voz_real.md](resultados_voz_real.md).

### PoC-1 con voz real
**Ajuste hecho con estos datos:** el umbral de MPM pasa de 0,88 a **0,97**. Con 0,88, Vocadito tenía un 1,05 % de errores de octava, el 95 % hacia arriba y la mitad en una sola voz aguda.

Barrido sobre el registro natural:

| Método / umbral | Vocadito RPA · octava | Dagstuhl DYN RPA · octava |
|---|---|---|
| MPM 0,88 | 96,2 % · 1,00 % | 98,1 % · 0,22 % |
| MPM 0,97 | 97,2 % · 0,25 % | 97,2 % · **0,83 %** (errores hacia abajo) |
| Votado 0,88 | 96,1 % · 1,05 % | 98,1 % · 0,22 % |
| **Votado 0,97 (adoptado)** | **97,1 % · 0,33 %** | **98,0 % · 0,29 %** |

- **RNF-10 se cumple** en los dos conjuntos: RPA ≥ 90 % y errores de octava < 1 %. Con un umbral alto, el voto con continuidad evita los errores hacia abajo que sí tiene MPM solo. YIN solo es peor siempre. La peor pista queda en un 92 % de RPA.
- **El registro importa:** "Grave para todas" sube los errores de octava (1,07 % en Vocadito y 0,95 % en Dagstuhl). El parámetro de registro (RF-AN-07) es necesario.
- **Falsas alarmas de sonoridad:**
  - En Vocadito, el 11 %, de las que el 85 % está a menos de 60 ms de voz anotada: son colas de nota.
  - En Dagstuhl DYN, el 25 %, por diafonía: el 71 % está por debajo de −40 dBFS. **Una puerta a −40 dBFS las baja al 6,6 %**, con un 2 % menos de recall en voz muy suave. Debe ser un parámetro (D-054).
- Con la voz sintética nada cambia con el umbral 0,97: sigue en 100 % de RPA.

### PoC-2 con voz real (Vocadito, 2010 notas del anotador 1)
- Se detecta el **95,2 % de las notas con ±1 semitono** y el 82,4 % con la nota exacta. La diferencia viene de cantantes desafinados y de cómo redondea el anotador.
- Un 5,1 % de las decisiones no coincide con ninguna nota anotada.
- Latencia de decisión:

| Medida desde | Mediana | p75 | p90 |
|---|---|---|---|
| Inicio de nota anotado (incluye consonantes) | 51 ms | 90 ms | 157 ms |
| Inicio de la sonoridad | 49 ms | 90 ms | 157 ms |
| F0 ya a ±50 c de la nota | **40 ms** | 59 ms | 119 ms |

→ La mediana cumple RNF-02 contada desde que la voz llega a la nota, pero **la cola es larga**. Probablemente se debe a notas que se acercan poco a poco o se mueven sin pasar el criterio de estabilidad. Se ajustará en la Etapa 5 (KI-006). El motor armónico no debe depender de esa cola: en LIVE puede usar la nota provisional y corregirla.

### PoC-3 con voz real (registro natural, 8 intervalos)
Para separar lo que añade PSOLA de los errores del propio medidor, se midió también la entrada sin desplazar ("suelo"):

| Conjunto | Suelo (entrada) ≤ 20 c · > 50 c | PSOLA Nearest ≤ 20 c · > 50 c | Error mediano | Nivel | Formantes: PSOLA frente a remuestreo |
|---|---|---|---|---|---|
| Vocadito | 93,3 % · 2,4 % | 82,6–90,9 % · 4,1–11,4 % | 2,6–3,6 c | −1,2 a +0,2 dB | 1,0–2,7 dB frente a 5,5–10,7 dB |
| Dagstuhl DYN | 96,7 % · 1,6 % | 91,9–96,3 % · 1,7–6,1 % | 1,2–1,6 c | −1,6 a +0,5 dB | 0,6–2,4 dB frente a 5,7–12,0 dB |

- Con intervalos de hasta una 5ª descendente o una 3ª ascendente, PSOLA está prácticamente en el suelo del medidor. **+7 y +12 añaden del 2 al 9 % de tramas desafinadas**, sobre todo en Vocadito. Es coherente con KI-003: la fundamental de salida se debilita y el medidor sube una octava.
- **Nearest es algo mejor que Causal en todos los casos**: de 0,3 a 1 cent de error mediano y de 1 a 2,5 puntos más de tramas a ≤ 20 c. Se recomienda **Nearest**, con una latencia algorítmica de 3,2 / 4,7 / 7,0 ms y una latencia de contenido medida de ≤ 8,5 ms (ver arriba).
- Nivel y formantes se confirman con voz real.

## Escucha
Con voz real, en `poc_audio/`:
- `Vocadito_{grave,media,aguda}_*.wav`
- `Dagstuhl_DYN_{grave,media,aguda}_*.wav`

Cada uno tiene los primeros 15 s en este orden: original, +4, +7, +12, −5, −12 y un acorde.

Con voz sintética hay un WAV por tipo de voz con este orden: original, +2, +4, +7, +12, −5, −12 y un acorde. El acorde es lead + 3ª M + 5ª + octava abajo; en el bajo, 4ª abajo. Es un intervalo paralelo fijo, no armonía real. Hay que escuchar:
- la naturalidad;
- la "fase" o metalización en los intervalos grandes;
- clics en ataques y consonantes;
- el bajo a +7/+12.

## Pendiente para cerrar las PoC-1/2/3
- [x] **Voz real:** Vocadito y Dagstuhl ChoirSet (ver arriba).
- [x] **Escucha de LIVE** (usuario, 25-12-2026): **«Regular» en las 6 voces** (solista y coro; grave, media y aguda). Valoración global de cada archivo, sin separar intervalos ni anotar qué molesta (KI-018). No se comparó Nearest con Causal; se mantiene Nearest por las medidas.
- [ ] Ajuste de la cola de latencia de notas (KI-006): Etapa 5.
- [ ] Medida en el hardware de referencia (i5-11 / Ryzen 5600 / M1).
- [ ] RTSan cuando esté instalado Clang (D-042).
