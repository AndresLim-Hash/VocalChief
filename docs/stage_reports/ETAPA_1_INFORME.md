# INFORME DE ETAPA — Etapa 1: Investigación científica, musical y tecnológica

Fecha de cierre: 21-12-2026 · Estado: **validada por el usuario** (D-024..D-030 aprobadas)

## 1. Objetivos iniciales
Conocer el estado actual (diciembre de 2026) de las tecnologías necesarias para VocalChief, sin programar, y entregar lo siguiente:
- informe de investigación;
- comparativa tecnológica;
- bibliografía;
- tabla de viabilidad;
- riesgos;
- recomendación técnica inicial.

El criterio de aceptación es que el usuario entienda qué tecnologías existen, cuáles son apropiadas y qué producto se puede construir realmente.

## 2. Trabajo realizado
Se investigaron 8 áreas en paralelo, cada una con sus fuentes:
1. Armonización vocal, práctica por géneros y algoritmos.
2. Detección de F0 y de notas.
3. Reconocimiento de acordes y tonalidad.
4. Transformación vocal DSP y humanización.
5. Generación vocal neuronal.
6. Mercado de armonizadores y patentes.
7. Librerías, frameworks y licencias.
8. Formatos de plugin, DAW y datasets.

Todo se reunió en un único informe. No se ha escrito código.

## 3. Resultados
Los entregables están completos y se encuentran aquí:
- Informe: `reports/VocalChief investigación Etapa 1.md`. Contiene la comparativa (§1), la tabla de viabilidad (§2), los riesgos (§3), la recomendación y las 9 pruebas de concepto (§4), las decisiones a revisar (§5), los huecos (§6) y la bibliografía (§7).
- Notas con fuentes: `research_notes/VocalChief investigación Etapa 1/`.
- Resumen vigente: `docs/DSP_RESEARCH.md`.

Esta etapa no incluye nada que deba "funcionar". Las afirmaciones del informe se clasifican en Medido, Fabricante, Foro, Inferencia y No verificado.

## 4. Problemas encontrados
- **Investigación interrumpida por el límite de uso.** Las 8 líneas se interrumpieron una vez y se retomaron con menos búsquedas de las previstas, así que la cobertura es parcial. Los huecos están listados en el §6 del informe. Los más importantes:
  - Reaper, Bitwig y Studio One no se investigaron.
  - Hay muchas licencias por confirmar: PESTO, LEAF, WORLD, RVC, Seed-VC, varios datasets y pesos.
  - No hay cifras de CPU de modelos neuronales en hardware de gama media.
  - No se revisó la vigencia de las patentes.
- **Fuentes que no se pudieron leer.** Algunas eran PDF ilegibles y otras devolvieron error 403 o timeout. Además, un identificador de arXiv (2609.35397) no está verificado.
- **Benchmark de F0 no independiente.** El ranking procede de un benchmark que mantiene el autor de SwiftF0.

## 5. Mediciones
En esta etapa no se ha medido nada propio. Las cifras del informe proceden de fuentes externas, y las de latencia por registro son cálculos teóricos. Las mediciones propias corresponden a la Etapa 4.

## 6. Decisiones adoptadas
No se ha adoptado ninguna decisión nueva de forma unilateral. Se proponen revisiones de la Fase Cero (ver el §7 de este informe y `DECISION_LOG.md`, D-024 a D-030).

Decisión de proceso: **no se hizo una segunda ronda de investigación.** Los huecos que quedan son sobre todo de dos tipos:
- licencias, que deben verificarse antes de adoptar cada dependencia (Etapa 3);
- cifras de latencia y CPU, que deben medirse igualmente en las pruebas de concepto (Etapa 4).

## 7. Cambios de arquitectura (propuestos, pendientes de aprobación)
- **Dos motores de audio sobre un núcleo armónico común:**
  - LIVE: 100 % DSP en el hilo de audio.
  - STUDIO: latencia fija; DSP de alta calidad más una capa neuronal opcional, ejecutada fuera del hilo de audio mediante anira y ONNX Runtime.
- **Latencia en dos métricas** (revisión de D-007): latencia de audio ≤ 10 ms para leads con nota más grave alrededor de G3 o superior, objetivo de unos 12–15 ms (o latencia variable) para graves, y una latencia de decisión armónica explícita.
- **Cambio LIVE↔STUDIO solo con el transporte parado**, más un selector manual de calidad de render (revisión de D-012).
- **Política de licencias permisiva por defecto** (revisión de D-005/D-006).
- **Prueba de host adelantada al inicio de la Etapa 4**, incluida la elección entre `aufx` y `aumf` en Logic (revisión de D-009).
- **Datasets:** prioridad a Vocadito, Dagstuhl ChoirSet, ESMUC y audio sintético propio. MIR-1K no tiene licencia localizada y NUS-48E es solo para investigación (revisión de D-019).

## 8. Documentación actualizada
- `docs/DSP_RESEARCH.md` (nuevo)
- `docs/DECISION_LOG.md` (revisiones propuestas D-024 a D-030)
- `docs/PROJECT_OVERVIEW.md` (estado)
- `docs/CHANGELOG.md` (nuevo)
- `reports/` y `research_notes/` (nuevos)

## 9. Criterios de aceptación

| Criterio | Estado |
|---|---|
| Informe de investigación | ✅ |
| Comparativa tecnológica | ✅ |
| Bibliografía y enlaces | ✅ |
| Tabla de viabilidad | ✅ |
| Riesgos identificados | ✅ |
| Recomendación técnica inicial | ✅ |
| Cobertura completa de todas las áreas | ⚠️ Parcial: los huecos están documentados en el §6 del informe |
| El usuario entiende qué se puede construir | ⏳ Pendiente de tu validación |

## 10. Próxima etapa
La siguiente es la **Etapa 2: definición del producto y especificaciones funcionales**. Convertirá esta investigación en el documento de especificaciones, el mapa de funcionalidades, los flujos A–G, la matriz de requisitos (imprescindible, importante, deseable, experimental, futuro) y los criterios de aceptación medibles.

Dependencia: antes hay que aprobar o rechazar las revisiones propuestas D-024 a D-030, porque cambian los requisitos de latencia, modos y datasets.
