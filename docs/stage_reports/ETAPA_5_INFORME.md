# INFORME DE ETAPA — Etapa 5: Motor de audio y análisis vocal

Fecha: 25-12-2026 · Versión: 0.5.2 (medidas de Ableton hechas con la 0.5.0) · Estado: **pendiente de validación del usuario**

## 1. Objetivos iniciales
Primera versión funcional de VocalChief: recibe la voz, la analiza y canta hasta cuatro armonías en tiempo real, en VST3 y Standalone, sin clics, pérdidas de audio ni bloqueos.

## 2. Trabajo realizado
- **Motor LIVE** en el núcleo: detector de tono, notas, estado de la voz y cuatro voces PSOLA con un solo análisis.
- **Tres modos por voz:** intervalo fijo, diatónico (tonalidad mayor o menor) y MIDI.
- **Controles:** nivel y panorama por voz, nivel de la lead, puerta, consonantes, glide, tesitura y alineación de la lead.
- **La lead pasa intacta**, en estéreo y sin retraso.
- **Mejora de PSOLA** en las voces que suben (D-075).
- **Corregidos** los bloques grandes (KI-001) y las voces perdidas en STEMS (KI-017).
- **Ventana de trabajo** con la nota, la frecuencia, la confianza y el estado de la voz. La interfaz final es de la Etapa 10.

## 3. Resultados
| Función pedida | Estado |
|---|---|
| Recepción y paso transparente de la lead | ✅ muestra a muestra |
| Tono, notas, actividad vocal, confianza, silencios y transiciones | ✅ |
| Cuatro voces y gestión de parámetros | ✅ 30 parámetros, se guardan y recuperan |
| Procesamiento estable | ✅ en las pruebas automáticas |
| Calidad de LIVE | ⚠️ mejora en las medidas; falta tu escucha |
| Cola de latencia de las notas (KI-006) | ❌ sin mejora |

## 4. Problemas encontrados
- **Causa probable del sonido «Regular»:** los granos de PSOLA no coincidían con los pulsos de la voz. Alinearlos mejora las voces que suben y empeora la afinación de las que bajan, así que solo se aplica al subir.
- **La octava arriba sigue siendo el punto débil:** entre el 7 y el 10 % de las tramas se desvían más de 50 cents (antes, 12 %).
- **La cola de latencia no se ha reducido.** Más de 20 ajustes probados con 40 voces dan entre 112 y 124 ms en 1 de cada 10 notas, y los más rápidos doblan los tirones entre notas. Todo apunta a cómo llega el cantante a la nota.

## 5. Mediciones
Voz real: 14 pistas de Vocadito y 8 de Dagstuhl, 10 s de cada una.

| Voces que suben | Errores > 50 cents | Distancia de timbre |
|---|---|---|
| +3 | 3,0–4,8 % → 2,3–4,5 % | 1,5–1,8 → 1,1–1,6 dB |
| +4 | 4,6–5,2 % → 1,9–4,4 % | 1,8–2,2 → 1,3–1,9 dB |
| +7 | 6,4–6,9 % → 1,8–4,3 % | 2,1–2,3 → 1,6 dB |
| +12 | 11,9–12,1 % → 7,4–9,6 % | 3,0–3,2 → 1,9–2,0 dB |

A cambio, el error mediano al subir pasa de 1,3–3,4 a 1,9–4,8 cents.

| Plugin | Valor |
|---|---|
| Pruebas automáticas | 69 de 69 (0.5.2) |
| CPU con 4 voces | 1,7–2,9 % de un núcleo en la 0.5.0; 3,7–6,0 % en la 0.5.2 (límite, 15 %) |
| Latencia de las armonías | 4,2 ms Aguda, 5,7 ms Media, 8,0 ms Grave (límite, 10 ms; 0.5.2) |
| Reservas de memoria al procesar | 0 en 2000 bloques |
| Cambios de modo, nota, nivel y salida | sin saltos por encima del reposo |
| Frecuencias de muestreo | 44,1 a 192 kHz |

**Ableton Live 12, 27-12-2026** (VST3, 48 kHz; audio exportado y medido, con 8 notas sintéticas conocidas y 15 s de voz real):

| Prueba | Resultado |
|---|---|
| Set guardado con la versión 0.0.9 | ✅ se abre en STEMS; el resto, valores de fábrica |
| Diatónico en Do mayor, H1–H4 en cuatro pistas | ✅ las 32 notas, exactas |
| MIDI, un canal por altura | ✅ cada voz mantiene su nota mientras cambia la lead |
| Lead | ✅ idéntica a la pista sin plugin, también alineada (226 muestras): 0 de desfase |
| STEMS con solo H1 y H2 conectadas | ✅ H3 y H4 salen por la principal |
| Cambios en marcha: modo, tonalidad, nivel y alineación | ✅ la latencia espera a parar |
| Guardar y reabrir | ✅ |
| 55 s en bucle | ✅ memoria estable, sin errores en el registro de Live |
| Encender y apagar el plugin en marcha | ⚠️ salto en 3 de 20 cambios; Live funde en 1 ms (KI-020). El bypass propio se corrigió en la 0.5.1 |

**No se ha medido:** otros DAW, micrófono real, sesiones largas, RTSan ni el hardware de referencia. Tampoco se ha pasado pluginval.

## 6. Decisiones adoptadas
Aprobadas por el usuario el 27-12-2026:

| Decisión | En pocas palabras |
|---|---|
| D-075 | PSOLA con granos alineados y más estrechos en las voces que suben |
| D-076 | En STEMS, una voz sin salida activa suena por la principal |
| D-077 | La tesitura se elige a mano y se aplica con el transporte parado |

## 7. Cambios de arquitectura
- `LiveEngine` reúne análisis, notas y voces en el núcleo, sin JUCE. El plugin solo traduce parámetros, MIDI y buses.
- Hay un motor por tesitura, todos preparados de antemano: cambiar no reserva memoria.
- Las decisiones se toman por trama de análisis: el resultado no depende del tamaño de bloque del DAW.

## 8. Documentación actualizada
`DECISION_LOG.md`, `KNOWN_ISSUES.md`, `DEVELOPMENT_ROADMAP.md`, `PROJECT_OVERVIEW.md` y `CHANGELOG.md`.

## 9. Criterios de aceptación
| Criterio | Estado |
|---|---|
| Versión compilable y funcional, VST3 y Standalone | ✅ |
| Sin clics, discontinuidades ni pérdida de audio | ✅ en pruebas automáticas y en Ableton, salvo al conmutar el bypass (KI-020) |
| Sin bloqueos ni fugas de memoria | ✅ en pruebas automáticas / ⏳ sesiones largas |
| Calidad «buena» de 3ª a 6ª (RNF-09) | ❌ «Regular» con la 0.5.0; «Casi» en las 12 filas con los arreglos de la 0.5.2 (KI-018, D-078) |
| Validación del usuario | ⏳ |

**Fuera de esta etapa:** el botón de solo por voz (RF-OUT-01), los modos cromático y nota de acorde, y las fuentes Progresión y Auto.

## 10. Próxima etapa
**Etapa 6: fuentes de control armónico.** MIDI, progresión de acordes y Auto dirigen las voces, con prioridad Manual > MIDI > Progresión > Auto.

Dependencias: decidir qué se hace con la calidad de LIVE (KI-018) y la validación de esta etapa.
