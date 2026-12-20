# INFORME DE ETAPA — Etapa 2: Definición del producto y especificaciones funcionales

Fecha de cierre propuesta: 21-12-2026 · Estado: **pendiente de validación del usuario**

## 1. Objetivos iniciales
Convertir la investigación en una especificación de producto detallada. Entregables:
- Documento de especificaciones.
- Mapa de funcionalidades.
- Flujos de usuario A–G.
- Matriz de requisitos, clasificados como imprescindible, importante, deseable, experimental y futuro.
- Criterios de aceptación.

## 2. Trabajo realizado
Se redactó `docs/PRODUCT_REQUIREMENTS.md` (v0.2) a partir de tres fuentes: el brief, las decisiones D-001 a D-030 y la tabla de viabilidad y los riesgos de la Etapa 1. Contiene:
- Glosario funcional (§2), que separa **Estilo** (global) de **Alternativa A–D** (por acorde) y **Modo de voz** de **Carácter**.
- Arquitectura funcional con los 14 bloques del brief, con responsabilidades y entradas/salidas (§3).
- Flujos A–G paso a paso, con resultado esperado y requisitos asociados (§4).
- Comportamiento por modo LIVE/STUDIO (§5).
- Matriz de **77 requisitos funcionales y 17 no funcionales**, con prioridad, modo y dependencias (§6).
- Mapa de versiones v0.x → v1.0 → v1.1 → v1.2 → experimental → futuro (§7).
- 8 criterios de aceptación de la v1.0 (§8).
- 5 decisiones de producto abiertas, cada una con recomendación (§9).

No se ha escrito código.

## 3. Resultados
Todos los entregables están en un único documento. Cada requisito tiene un ID (RF-xxx / RNF-xx), para trazarlo en las etapas siguientes y en las pruebas.

## 4. Problemas encontrados
- **Objetivos no funcionales provisionales.** Varios valores de CPU, precisión y memoria (RNF-04, 05, 10, 11, 12) son objetivos iniciales razonados, no medidos. Se confirmarán o ajustarán en la Etapa 4. Por eso van marcados como "objetivo inicial".
- **Estilos de género sin material de evaluación.** Reggaetón, amapiano y trap no tienen datos de prueba abiertos (riesgo R10 de la Etapa 1), así que se proponen para v1.1.
- **Funciones que dependen de la prueba en los DAW (PoC-9).** El MIDI directo y los STEMS en ciertos DAW se han especificado con alternativas de respaldo obligatorias: RF-HYB-03, RF-OUT-03 y RF-OUT-04.

## 5. Mediciones
No aplica en esta etapa.

## 6. Decisiones adoptadas (propuestas en la especificación)
- **Alcance de la v1.0:** todos los requisitos imprescindibles (IMP), en VST3 + Standalone para Windows. CLAP y los IMPT van en v1.1, y macOS en v1.2, conforme a D-009.
- **Funciones neuronales:** CLONE e INDEPENDENT neuronales quedan como **experimentales**, solo en render offline de STUDIO.
- **Edición manual de nivel 1** (fijar nota, octava, mute y solo) en v1. El editor completo y el piano roll quedan para el futuro.
- **Comportamiento con fuentes ausentes:** respaldo automático entre fuentes y aviso visible cuando no llega MIDI o el multi-out no está enrutado.

## 7. Cambios de arquitectura
Ninguno respecto a la Etapa 1. La especificación respeta las revisiones aprobadas D-024 a D-030.

## 8. Documentación actualizada
- `docs/PRODUCT_REQUIREMENTS.md` (nuevo)
- `docs/stage_reports/ETAPA_2_INFORME.md`
- `docs/CHANGELOG.md`
- `docs/PROJECT_OVERVIEW.md` (estado)
- `docs/DECISION_LOG.md` (aprobación de la Etapa 1)

## 9. Criterios de aceptación de la etapa

| Entregable | Estado |
|---|---|
| Documento de especificaciones | ✅ |
| Mapa de funcionalidades | ✅ |
| Flujos de usuario A–G | ✅ |
| Matriz de requisitos | ✅ |
| Criterios de aceptación | ✅ |
| Validación del usuario y decisiones P-1 a P-5 | ⏳ |

## 10. Próxima etapa
La siguiente es la **Etapa 3: arquitectura técnica y selección de tecnologías**. Incluye:
- módulos e hilos;
- arquitectura de audio y de ML;
- adaptadores de formato;
- verificación de las licencias pendientes antes de adoptar cada dependencia;
- **estudio de ReAnima y apeSCape** para el sistema de diseño compartido (`SHARED_DESIGN_SYSTEM.md`);
- estructura inicial del proyecto y registro de decisiones de arquitectura.

Dependencias: validar esta especificación y las decisiones P-1 a P-5.
