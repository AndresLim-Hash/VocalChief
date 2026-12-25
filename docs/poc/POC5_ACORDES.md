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

**GuitarSet v1.1.0** (CC BY 4.0, D-063): los 180 acompañamientos de guitarra, 91 min, grabados con micro.
- 6 guitarristas y 5 estilos: bossa nova (BN), funk, jazz, rock y cantautor (SS).
- La referencia son los **acordes tocados** que anota el dataset (y, aparte, los de la partitura), reducidos a majmin.
- Es el conjunto **real instrumental** de RNF-11.
- `kappa` se eligió mirando también este conjunto, así que el 66 % es ligeramente optimista (con el valor anterior era un 63 %).

## Resultados

Parámetros finales: penalización de 7ª 0,04, cambio 0,02 por trama, kappa 20 y bajo 0,12. Salen de un barrido de 36 combinaciones con los cuatro conjuntos (`resultados_poc5.md`).

| Conjunto | WCSR majmin **causal** | + 100 ms | + 250 ms | Al beat | Raíz | CPU |
|---|---|---|---|---|---|---|
| Sintético, acompañamiento | **92,3 %** ✅ | 95,7 % | 93,2 % | 79,5 % | 94,3 % | 1,0 % |
| Sintético, mezcla con voz | **89,1 %** ✅ | 92,6 % | 90,2 % | 78,9 % | 93,0 % | 1,0 % |
| **GuitarSet** (acordes tocados) | **66,0 %** ❌ | 66,4 % | 64,2 % | 62,3 % | 72,6 % | 1,0 % |
| GuitarSet (acordes de la partitura) | 63,0 % | 63,3 % | 61,2 % | 59,3 % | 71,8 % | 1,0 % |
| Dagstuhl, coro a capela | **61,4 %** ❌ | 66,8 % | 70,6 % | 44,8 % | 73,1 % | 0,5 % |

**GuitarSet por estilo:**

| Rock | Cantautor | Bossa nova | Jazz | Funk |
|---|---|---|---|---|
| **80,8 %** ✅ | **80,4 %** ✅ | 61,3 % | 55,4 % | 44,7 % |

- "+ 100/250 ms": se permite que la decisión llegue ese tiempo tarde. Es lo que costaría a STUDIO, que puede mirar adelante.
- **El sintético era optimista** (KI-014). Con guitarra real, la media cae al 66 %.
  - En pop, rock y cantautor, que son el uso principal de un armonizador vocal, se supera el 80 %.
  - Bossa, jazz y funk usan voicings sin raíz, tensiones, acordes de 2–3 notas apagadas y cambios cada 2 beats.
  - Hay mucha diferencia entre guitarristas: el guitarrista 03 se queda por debajo del 35 % en jazz y en funk.
- **Es un techo del método, no de ajuste.** Ninguna de las 36 combinaciones pasa del 66 % en GuitarSet ni del 64 % en el coro.
- **Coro:**
  - Errores principales: confusión con el relativo (m → +3), con el acorde de 3ª (M → +4m) y del modo (M → 0m).
  - Causas: vibrato, reverberación de sala y notas de paso.
  - *Tebe poem* (≈ 50 %) es más cromático que *Locus iste* (55–68 %).
- **Deriva de afinación:**
  - Sin seguimiento, dos tomas del coro caían al 25 % y al 31 %: el coro sube o baja hasta un semitono en la toma.
  - Con el seguimiento quedan en el 59 % y el 51 %.
- **Al beat:** decidir con lo acumulado desde el beat es peor en todos los conjuntos. El beat sirve para *aplicar* el cambio.

### Tonalidad

| Entrada | Exacta | MIREX (5ª 0,5 · relativa 0,3 · paralela 0,2) |
|---|---|---|
| Acompañamiento sintético, al final de la canción | 84/114 (74 %) | — |
| Acompañamiento sintético, a lo largo del tiempo (tras 8 s) | — | **87,9 %** |
| Coro Dagstuhl, al final | 14/20 | 69,8 % en el tiempo |
| GuitarSet, al final | 138/180 (77 %) | 72,1 % en el tiempo |
| **Solo la voz** (RF-AUTO-03), notas simbólicas, Temperley | 59,6 % | 75,0 % |
| **Solo la voz**, F0 del detector LIVE, Temperley | 54,4 % | 70,9 % |
| Solo la voz, F0, Krumhansl | 47,4 % | 64,6 % |

Temperley es mejor que Krumhansl. Desde la voz sola, la tonalidad es una **estimación**, como ya dice RF-AUTO-03, y la UI debe presentarla así. Una melodía corta de notas del acorde deja muchas tonalidades vecinas posibles.

## Conclusión

- **RNF-11 no se cumple con audio real** en general:
  - GuitarSet: 66 %; coro: 61 %.
  - Solo se cumple en el sintético (92 %) y, dentro de GuitarSet, en **rock y cantautor (80–81 %)**.
- **El método de plantillas y HMM está en su techo.** Para pasar del 75 % en estilos con tensiones hace falta un modelo entrenado.
- **CRNN propio:** ahora sí se justifica, y GuitarSet (CC BY 4.0) **permite entrenarlo**.
  - Protocolo (D-066): validación cruzada por guitarrista y por progresión, más el sintético como aumento de datos. Todos los guitarristas tocan las mismas progresiones, así que la segunda es la que cuenta.
  - Entrenar requiere un entorno de aprendizaje automático (Python con PyTorch, exportado a ONNX). Instalarlo es tu decisión.
  - Encaja con las PoC-7/8 (motor ONNX en tiempo real).
- **Mientras tanto** (D-061 sigue valiendo como base causal y barata):
  - la fuente Auto muestra la **confianza**;
  - con poca confianza, mantiene el acorde anterior;
  - se recomiendan las fuentes MIDI o Progresión, o capturar y corregir (flujos C y D), en jazz, funk y coros (KI-013, KI-014).

## Modelo entrenado (22-12-2026)

CRNN causal de `tools/train_chords.py`: 216 761 parámetros, 0,85 MB en ONNX, 4000 pasos por partición, una sola semilla. WCSR majmin causal estricto, con las mismas etiquetas y exclusiones que las plantillas:

| Conjunto | Plantillas | CRNN, **progresiones no vistas** (RNF-11) | CRNN, guitarristas no vistos |
|---|---|---|---|
| **GuitarSet** | 66,0 % | **72,4 %** ❌ | 82,4 % |
| Rock | 80,8 % | 82,1 % | 89,3 % |
| Cantautor | 80,4 % | 82,9 % | 90,0 % |
| Bossa nova | 61,3 % | 72,8 % | 85,0 % |
| Jazz | 55,4 % | 62,4 % | 75,8 % |
| Funk | 44,7 % | 57,5 % | 69,4 % |
| Coro Dagstuhl, obra no vista | **61,4 %** | (55,8 %) | 58,7 % |

- **RNF-11 sigue sin cumplirse:** faltan 2,6 puntos. La mejora sobre las plantillas es de 6,4 puntos, concentrada en funk, bossa y jazz.
- **El 82,4 % no cuenta para RNF-11.** Los guitarristas de prueba tocan progresiones que el modelo ya ha visto. Los 10 puntos de diferencia indican que aprende en parte las progresiones: 15 distintas son pocas.
- **En el coro es algo peor que las plantillas.** La cifra comparable es 58,7 %, con cada obra una vez; en la validación por progresión, *una de las obras* cuenta doble (3 particiones, 2 obras).
- **Sin medir:** el sintético (está siempre en el entrenamiento), la variación entre semillas y el coste en CPU con ONNX Runtime (PoC-8).
- El modelo final (`data/models/acordes.onnx`) usa todos los datos, así que no tiene cifra propia. El ONNX es válido y funciona trama a trama.

## Decisiones propuestas

D-061 (reconocedor de acordes) y D-062 (tonalidad), en `DECISION_LOG.md`.
