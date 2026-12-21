# PoC-5: acordes y tonalidad desde audio

**Rama:** `experimental/poc-5` · **Código:** `src/core/harmony/ChordRecognizer.h`, `src/core/harmony/KeyEstimator.h`, `tests/poc/PocChords.cpp` · **Datos completos:** `resultados_poc5.md`

**Criterio (roadmap):** RNF-11, WCSR majmin causal ≥ 75 % en el conjunto de prueba interno (sintético + Dagstuhl).

## Qué se ha construido

Todo es código propio y sin dependencias (D-027: Chordino/NNLS es GPL y no se usa).

**`ChordRecognizer`** (RF-AUTO-01/02):
- **Análisis:** ventana de ~170 ms, decisión cada ~23 ms. Picos del espectro con interpolación, mapeados a semitonos.
- **Afinación:** se estima en continuo. Los 3 primeros segundos fijan la referencia en ±0,5 semitonos; después sigue la deriva con un máximo de 0,5 semitonos cada 10 s. Esto evita que un coro que baja medio semitono cambie todas las notas de nombre.
- **Croma:** de agudos (E3–C7) y de bajo (D1–G3), con compresión logarítmica.
- **Plantillas:** 9 calidades × 12 raíces + N. Calidades: mayor, menor, 7, maj7, m7, dim, aug, sus4 y m7b5. Cada nota aporta sus 5 primeros armónicos. Hay una bonificación por bajo en la raíz y una penalización a las cuatríadas: una raíz errónea cuesta más que perder la 7ª.
- **Decisión:** filtro HMM solo hacia delante (causal), con probabilidad de cambio de 0,02 por trama.
- **Coste:** 0,5–1 % de un núcleo, sin reservas tras `prepare()`.

**`KeyEstimator`** (RF-AUTO-01/03, RF-PRG-03): histograma de clases de altura con olvido exponencial, correlacionado con los perfiles de Temperley o de Krumhansl, con histéresis. Se alimenta del croma del acompañamiento o de las notas de la voz.

**Decisión sincronizada con el beat** (`beatStart`/`decideBeat`): se probó y es **peor** que la decisión por trama en todos los conjuntos (tabla). El beat debe servir para *aplicar* el cambio en LIVE, no para *decidirlo*.

## Conjuntos de prueba

**Sintético**: 114 canciones, 75 min.
- Las 19 progresiones de la PoC-6 en 6 tonalidades, de 75 a 135 BPM.
- Instrumentos: piano, piano eléctrico, pad u órgano, con 4 patrones (redondas, blancas, negras y arpegio), más un bajo con 5ª de paso.
- La mitad lleva batería, y un 60 % está desafinado globalmente (entre −25 y +35 c).
- Dos versiones: **acompañamiento** (sidechain, RF-AUTO-01) y **mezcla** con la voz cantada sintética 3 dB por encima (RF-AUTO-02).
- La referencia son los acordes escritos reducidos a majmin. Se excluyen sus, dim, aug y m7b5, como en mir_eval.

**Dagstuhl ChoirSet** (CC BY-NC-SA, solo evaluación interna): 20 tomas de *Locus iste* y *Tebe poem*, 41 min, a capela, con micro de sala.
- La referencia se deriva de la **partitura alineada** de las 4 voces: en cada instante, las clases de altura que suenan.
- Un segmento solo se etiqueta si tiene ≥ 3 notas contenidas en una plantilla. El 36 % del tiempo queda excluido (notas de paso, dos voces, unísonos).
- Es una referencia aproximada, hecha aquí; no son anotaciones de acordes del dataset.

## Resultados

| Conjunto | WCSR majmin **causal** | + 100 ms | + 250 ms | Al beat | Raíz | Vocabulario completo | CPU |
|---|---|---|---|---|---|---|---|
| Sintético, acompañamiento | **92,7 %** ✅ | 95,6 % | 92,0 % | 83,8 % | 94,8 % | 79,0 % | 1,0 % |
| Sintético, mezcla con voz | **89,3 %** ✅ | 92,4 % | 88,9 % | 83,7 % | 93,3 % | 78,4 % | 1,0 % |
| Dagstuhl, coro a capela | **62,0 %** ❌ | 66,6 % | 68,3 % | 45,7 % | 74,1 % | 62,9 % | 0,5 % |

- "+ 100/250 ms": se permite que la decisión llegue ese tiempo tarde. Es lo que costaría a STUDIO, que puede mirar adelante.
- **Sintético:** cumple RNF-11 con margen, también con la voz en la mezcla. Los peores casos son las progresiones con sextas y sus (C6 = Am7) y los turnarounds de jazz desafinados.
- **Coro:**
  - No cumple. El barrido de 54 combinaciones de parámetros (`resultados_poc5.md`) no pasa del 63 % causal ni del 72 % con 250 ms. Es un **techo del método** con este material, no un problema de ajuste.
  - Errores principales: confusión con el relativo (m → +3), con el acorde de 3ª (M → +4m) y del modo (M → 0m).
  - Causas: voces con vibrato, reverberación de sala que arrastra el acorde anterior y notas de paso.
  - Las tomas de *Tebe poem* (≈ 50 %) son más cromáticas que las de *Locus iste* (55–68 %).
- **Deriva de afinación:**
  - Sin seguimiento, dos tomas caían al 25 % y al 31 %: el coro sube o baja hasta un semitono en la toma.
  - Con el seguimiento quedan en el 59 % y el 51 %.
  - Esto también protege la armonía de un coro que baja de afinación.

### Tonalidad

| Entrada | Exacta | MIREX (5ª 0,5 · relativa 0,3 · paralela 0,2) |
|---|---|---|
| Acompañamiento sintético, al final de la canción | 84/114 (74 %) | — |
| Acompañamiento sintético, a lo largo del tiempo (tras 8 s) | — | **87,9 %** |
| Coro Dagstuhl, al final | 14/20 | 69,8 % en el tiempo |
| **Solo la voz** (RF-AUTO-03), notas simbólicas, Temperley | 59,6 % | 75,0 % |
| **Solo la voz**, F0 del detector LIVE, Temperley | 54,4 % | 70,9 % |
| Solo la voz, F0, Krumhansl | 47,4 % | 64,6 % |

Temperley es mejor que Krumhansl. Desde la voz sola, la tonalidad es una **estimación**, como ya dice RF-AUTO-03, y la UI debe presentarla así. Una melodía corta de notas del acorde deja muchas tonalidades vecinas posibles.

## Conclusión

- **RNF-11 se cumple en acompañamiento instrumental**, con sidechain (92,7 %) y con la mezcla completa (89,3 %). **No se cumple en coro a capela** (62 %).
- **Límite de la evidencia:** el conjunto sintético lo genera este mismo proyecto. Es optimista: timbres sencillos y acordes exactamente escritos. Falta un conjunto **real instrumental** con acordes anotados y licencia abierta.
  - Candidato: **GuitarSet** (guitarra acompañando, con anotaciones de acordes). Su licencia **no está verificada**: la Etapa 1 la dejó como hueco y habría que confirmarla en Zenodo antes de descargar.
  - Descargarlo requiere tu aprobación, igual que con Vocadito y Dagstuhl.
- **CRNN propio:** no se justifica todavía. No tenemos datos reales con licencia abierta para entrenarlo, y el método actual ya cumple donde RNF-11 aplica (el sidechain). Se reconsidera si GuitarSet muestra una caída grande.
- **Para coros a capela** (KI-013): recomendar las fuentes MIDI o Progresión, o capturar la detección y corregirla (flujos C y D), que es justo para lo que existen.

## Decisiones propuestas

D-061 (reconocedor de acordes) y D-062 (tonalidad), en `DECISION_LOG.md`.
