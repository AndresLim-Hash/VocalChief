# INFORME DE ETAPA — Etapa 3: Arquitectura técnica y selección de tecnologías

Fecha de cierre: 21-12-2026 · Estado: **validada por el usuario** (D-042 = instalar Clang; DAW objetivo = Ableton Live 12, D-047)

## 1. Objetivos iniciales
Diseñar la arquitectura antes de implementar nada. Los entregables son:
- diagrama general y diagrama de comunicación entre módulos;
- selección tecnológica;
- estructura inicial del proyecto;
- especificaciones de audio;
- sistema de diseño compartido;
- plan de integración;
- registro de decisiones de arquitectura.

## 2. Trabajo realizado
- **Estudio de ReAnima y apeSCape** (solo lectura). Revisé el código de UI de los dos `Look.h`, el sistema de colores por módulo de ReAnima, la fase de interfaz y la de compatibilidad de apeSCape, las capturas, sus CMakeLists y sus herramientas de prueba.
- **Verificación de licencias** de las dependencias que pasan a la arquitectura y de los datasets prioritarios.
- **Inventario del entorno:** JUCE 9.0.4 en los dos proyectos hermanos, sin Clang instalado, con Ableton Live 12 Suite y Reaper portable disponibles.
- **Documentos nuevos:**
  - `TECHNICAL_ARCHITECTURE.md`
  - `AUDIO_ROUTING_SPEC.md`
  - `SHARED_DESIGN_SYSTEM.md`
  - `DEVELOPMENT_ROADMAP.md`
  - decisiones D-031 a D-046 añadidas a `DECISION_LOG.md`

No se ha escrito código.

## 3. Resultados
| Entregable | Dónde |
|---|---|
| Diagrama general | `TECHNICAL_ARCHITECTURE.md` §2 |
| Comunicación entre módulos e hilos | `TECHNICAL_ARCHITECTURE.md` §3–4 |
| Selección tecnológica y licencias | `TECHNICAL_ARCHITECTURE.md` §8 |
| Estructura del proyecto | `TECHNICAL_ARCHITECTURE.md` §9 |
| Especificación de audio, buses y latencia | `AUDIO_ROUTING_SPEC.md` |
| Sistema de diseño compartido + personalidad de VocalChief | `SHARED_DESIGN_SYSTEM.md` |
| Plan de integración y orden de las PoC | `DEVELOPMENT_ROADMAP.md` |
| Registro de decisiones de arquitectura | `DECISION_LOG.md`, D-031 a D-046 |

**Hallazgos que reducen el riesgo:**
- **apeSCape ya es un efecto con entrada MIDI y AU `aumf`**, verificado en Reaper. Es el precedente directo del riesgo de MIDI hacia efectos.
- **La combinación JUCE 9.0.4 + clap-juce-extensions ya está verificada** en apeSCape, lo que resuelve la duda de versión de D-030.
- **apeSCape aportó 4 lecciones de host:**
  - aplicar el cambio de latencia desde el hilo de mensajes;
  - compensar la latencia también en bypass;
  - tolerar tempos inválidos;
  - el CLAP en Reaper aplica la latencia antigua en el primer render.
- **Sistema de diseño:** las dos UI comparten los mismos tokens neutros, fuente, radios, paneles con barra de color y knobs. Los 4 colores de etapa de apeSCape encajan con las voces H1–H4.

**Resolución del riesgo R-2:** LIVE reporta latencia 0. La lead sale sin retardo y las armonías llegan entre 10 y 15 ms más tarde, dentro de la asincronía natural de un grupo vocal. STUDIO reporta una latencia fija compensada (D-036 y D-037).

## 4. Problemas encontrados
- **No hay Clang**, así que no se puede usar RTSan (D-042, decisión tuya).
- **Solo hay 2 DAW disponibles para la PoC-9:** Ableton Live 12 Suite y Reaper portable, este con licencia de evaluación. No están FL Studio, Cubase, Studio One ni Bitwig, y Logic depende de tu Mac. La matriz de compatibilidad quedará incompleta si no hay acceso a más DAW.
- **Licencias:**
  - ESMUC no tiene licencia localizada y queda excluido.
  - En Vocadito y Dagstuhl falta confirmar el campo de licencia de Zenodo.
  - En ONNX Runtime y WORLD hay que leer el LICENSE al importarlos.
  - Falta comprobar qué versión del SDK VST3 trae JUCE 9.0.4.
- **Conflicto de colores en mi primer borrador:** los colores de voz coincidían con los de los módulos. Lo corregí con una regla explícita: los 4 colores identifican a las voces y los módulos que no son de voz no los usan.

## 5. Mediciones
No aplica. Las cifras de latencia y CPU se medirán en la Etapa 4.

## 6. Decisiones adoptadas
D-031 a D-046 están propuestas (ver `DECISION_LOG.md`). Las más importantes:
- núcleo sin JUCE;
- comunicación sin bloqueos mediante snapshots inmutables;
- LIVE con latencia 0 reportada;
- buses H1–H4 auxiliares con respaldo a MIX;
- AU `aumf`;
- ML desactivado por defecto;
- `Look.h` copiado de ReAnima.

## 7. Cambios de arquitectura
Esta es la primera arquitectura, así que no hay cambios respecto a otra anterior. Respeta D-001 a D-030 y P-1 a P-5.

## 8. Documentación actualizada
- `TECHNICAL_ARCHITECTURE.md`, `AUDIO_ROUTING_SPEC.md`, `SHARED_DESIGN_SYSTEM.md` y `DEVELOPMENT_ROADMAP.md` (nuevos)
- `DECISION_LOG.md`
- `CHANGELOG.md`
- `PROJECT_OVERVIEW.md`

## 9. Criterios de aceptación
| Entregable | Estado |
|---|---|
| Diagramas general y de comunicación | ✅ |
| Selección tecnológica con licencias | ✅ (con verificaciones pendientes al importar, listadas en el §4) |
| Estructura del proyecto | ✅ definida (se crea al empezar la Etapa 4) |
| Especificaciones de audio | ✅ |
| Sistema de diseño compartido | ✅ (personalidad propia a validar en la Etapa 10) |
| Plan de integración | ✅ |
| Registro de decisiones | ✅ |
| Validación del usuario y decisión D-042 | ⏳ |

## 10. Próxima etapa
La siguiente es la **Etapa 4: pruebas de concepto**, empezando por la PoC-9 (host/DAW) y la PoC-1/3 (F0 y PSOLA en voces graves).

Antes de empezar:
1. Crear la estructura del repo.
2. Añadir los submódulos de JUCE y clap-juce-extensions.
3. Preparar el build con CMake/Ninja.

Dependencias:
- tu validación;
- la decisión sobre Clang (D-042);
- qué DAW puedes usar para las pruebas.
