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

**Conclusión:** la mecánica cumple, y la CPU es despreciable. La elección del método y el cumplimiento de RNF-10 **quedan pendientes de voz real**.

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

La latencia se mide desde la mitad del portamento o desde el inicio del ataque, el criterio más estricto. **RNF-02 (≤ 40 ms) se cumple en mediana en Media y Aguda, pero no en Grave (45–48 ms)**, porque su ventana es de 28 ms. Ver la propuesta D-051.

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

## Escucha
En `poc_audio/` (no versionado) hay un WAV por voz con este orden: original, +2, +4, +7, +12, −5, −12 y un acorde. El acorde es lead + 3ª M + 5ª + octava abajo; en el bajo, 4ª abajo. Es un intervalo paralelo fijo, no armonía real. Hay que escuchar:
- la naturalidad;
- la "fase" o metalización en los intervalos grandes;
- clics en ataques y consonantes;
- el bajo a +7/+12.

## Pendiente para cerrar las PoC-1/2/3
- [ ] **Voz real:** Vocadito (CC BY) y Dagstuhl ChoirSet (CC BY 4.0). Requiere descargar con tu permiso, o grabaciones tuyas.
- [ ] Escucha de los WAV y elección Causal/Nearest.
- [ ] Medida en el hardware de referencia (i5-11 / Ryzen 5600 / M1).
- [ ] RTSan cuando esté instalado Clang (D-042).
