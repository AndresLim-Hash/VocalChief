# INFORME DE ETAPA — Etapa 4: Pruebas de concepto

Fecha de cierre: 25-12-2026 · Estado: **validada por el usuario** el 25-12-2026, con todas las decisiones del §6

## 1. Objetivos iniciales
Comprobar con pruebas pequeñas e independientes las tecnologías que podían invalidar la arquitectura, y descartar las que no superen su criterio.

## 2. Trabajo realizado
- **PoC-9, plugin en el DAW:** esqueleto con MIDI, sidechain, salidas H1–H4 y latencia, probado en Ableton Live 12.
- **PoC-1/2/3, modo LIVE:** detector de tono, detector de notas y transposición PSOLA para 4 voces.
- **PoC-6, motor armónico:** 8 estilos, alternativas A–D y modos por voz.
- **PoC-4, modo STUDIO:** transposición HQ con Signalsmith Stretch.
- **PoC-5, acordes y tonalidad** desde audio, más un modelo entrenado (CRNN).
- **PoC-7, voces neuronales:** CLONE e INDEPENDENT, entrenados con 60 voces.
- **PoC-8, modelos dentro de C++** con ONNX Runtime en CPU.

## 3. Resultados
| PoC | Resultado | Criterio |
|---|---|---|
| 9 Ableton | Las 11 pruebas manuales y las 42 automáticas, correctas | ✅ en Ableton (Windows, VST3) |
| 1 Tono | 97–98 % de aciertos; errores de octava ≤ 0,33 % | ✅ RNF-10 |
| 2 Notas | Mediana de 40 ms; en 1 de cada 10 notas, 119 ms o más | ✅ mediana / ⚠️ cola larga (KI-006) |
| 3 LIVE | ≤ 8,5 ms, 2,6 % de CPU con 4 voces. **De oído, «Regular» en las 6 voces** | ✅ latencia y CPU / ⚠️ calidad (KI-018) |
| 6 Armonía | Sin cruces, alternativas siempre distintas; los 8 estilos «Bien» de oído | ✅, con dos excepciones: saltos inevitables (KI-008) y tiempo con alternativas (KI-019) |
| 4 STUDIO | Latencia fija de 80 ms, 6,2 % de CPU con 4 voces | ✅, salvo a −12: se prefiere PSOLA (D-074) |
| 5 Acordes | Sintético 92 %; guitarra real 72,4 %; coro 61,4 % (objetivo: 75 %) | ❌ con audio real (RNF-11) |
| 7 Neuronal | CLONE descartado; INDEPENDENT aprobado sobre el HQ | ✅ INDEPENDENT / ❌ CLONE |
| 8 Modelos en C++ | Mismo resultado que en Python; 0 de 2067 bloques de audio tarde | ✅ |

## 4. Problemas encontrados
- **LIVE suena «Regular».** No se sabe aún qué defecto pesa más. Las medidas señalan los saltos de +7 y +12.
- **El modo Auto no es fiable con cualquier música.** Va bien en pop y rock, y mal en jazz, funk y coros. MIDI, Progresión y Manual no dependen de él.
- **En STEMS, las voces sin pista propia no suenan** en Ableton (KI-017).
- **La comprobación de tiempo del motor armónico falla hoy:** 200 acordes con alternativas tardan hasta 1,06 s, con un límite de 1 s (KI-019). Sin alternativas, 0,50 s.
- **INDEPENDENT usa hasta 1,8 GB de memoria** al renderizar. RNF-12 solo limita la memoria sin modelos cargados.
- **Averías del PC durante el entrenamiento** (KI-016): los modelos afectados se retomaron desde copias anteriores.

## 5. Mediciones
Detalle en `docs/poc/`. CPU de pruebas: Intel de 8 núcleos a 2,6 GHz.

| Medida | Valor |
|---|---|
| Decisión armónica en LIVE | máximo 0,75 ms, 0 reservas de memoria |
| Reconocer un acorde con el modelo | 0,04 ms por trama |
| Render de INDEPENDENT, 4 voces | 8,2 veces más rápido que el tiempo real con 4 hilos |
| Compensación de latencia en Ableton, a 4096 | 0 muestras de desfase |
| Escucha PSOLA/HQ en 24 casos | HQ 6, PSOLA 6, Igual 12; a −12, PSOLA 4 de 6 |

**No se ha medido:**
- el hardware de referencia (i5-11, Ryzen 5600, M1);
- RTSan, porque Clang no está instalado;
- otros DAW, CLAP en un DAW y macOS;
- conmutar el bypass mientras suena;
- la escucha a ciegas: las valoraciones son de una persona que veía el nombre del método.

## 6. Decisiones adoptadas
**Aprobadas en esta etapa:** D-047, D-051, D-054, D-059, D-065, D-067, D-070, D-071 y D-073.

**Aprobadas con este informe:**

| Decisión | En pocas palabras |
|---|---|
| D-048, D-049, D-050 | Detector de tono, detector de notas y PSOLA para LIVE, tal como se han medido |
| D-052 | Las armonías no pasan de C6 |
| D-055 | Cinco modos por voz: fijo, diatónico, cromático, nota de acorde y MIDI |
| D-056, D-057, D-058 | Motor armónico de STUDIO y de LIVE; las alternativas se calculan después del arreglo |
| D-061, D-062 | Reconocedor de acordes por plantillas y tonalidad mostrada como estimación |
| D-066, D-069 | Modelo entrenado para acompañamiento y plantillas para coro; RNF-11 queda como no cumplido |
| D-072 | ONNX Runtime en CPU, fuera del hilo de audio |
| **D-074** | **STUDIO usa PSOLA cerca de la octava abajo y HQ en el resto. Cambia D-073** |

## 7. Cambios de arquitectura
- STUDIO añade 80 ms de latencia por el HQ.
- El render neuronal es un filtro sobre el HQ, no un vocoder (D-071).
- ONNX Runtime se usa directamente, sin anira (D-072).
- Los buses, el MIDI y H1–H4 se mantienen: Ableton los admite (D-038, D-039).

## 8. Documentación actualizada
`docs/poc/` (seis informes y sus tablas), `DECISION_LOG.md`, `KNOWN_ISSUES.md`, `DEVELOPMENT_ROADMAP.md`, `ENTRENAMIENTOS.md` y `CHANGELOG.md`.

## 9. Criterios de aceptación
| Criterio | Estado |
|---|---|
| Cada tecnología crítica, probada | ✅ |
| Descartado lo que no convence | ✅ CLONE |
| Host: MIDI, sidechain, salidas y latencia | ✅ Ableton / ⏳ resto de DAW (Etapa 11) |
| Calidad de LIVE | ⚠️ «Regular»: primer trabajo de la Etapa 5 |
| Acordes ≥ 75 % con audio real | ❌ 72,4 % en guitarra |
| Validación del usuario | ✅ |

## 10. Próxima etapa
**Etapa 5: motor de audio y análisis.** Primer VocalChief que transpone tu voz en tiempo real, en VST3 y Standalone.

1. Localizar qué falla en LIVE con una escucha separada por intervalos, y mejorarlo sin pasar de 10 ms.
2. Integrar en el plugin el detector de tono, las notas y PSOLA.
3. Corregir las voces que se pierden en STEMS (KI-017) y los bloques grandes (KI-001).
4. Reducir la cola de latencia de las notas (KI-006).

Al empezar, si se valida esta etapa: integrar la rama `experimental/poc-8` en `main` y crear el tag `v0.4-etapa4`.

Dependencias: tu validación y las decisiones del §6.
