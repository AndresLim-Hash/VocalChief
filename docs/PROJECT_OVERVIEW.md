# VocalChief — LET YOUR VOICE LEAD.

**Intelligent Vocal Harmony Generator.** Un plugin que convierte una sola interpretación vocal en un arreglo de hasta 4 voces armónicas adicionales. Lo hace componiendo: tiene en cuenta la melodía, los acordes y la conducción de voces, en lugar de aplicar intervalos fijos.

- Brief original: [`docs/source/VOCALCHIEF_master_prompt.docx`](source/VOCALCHIEF_master_prompt.docx). Es la fuente de los requisitos confirmados (sección 2 del brief).
- Decisiones de la Fase Cero: [`DECISION_LOG.md`](DECISION_LOG.md).
- Estado actual: **Etapa 1 validada. Etapa 2 (especificación) entregada y pendiente de validación**: `docs/PRODUCT_REQUIREMENTS.md` e informe en `docs/stage_reports/ETAPA_2_INFORME.md`. Aún no hay código.

## Requisitos confirmados en el brief (resumen)

- Escenarios **LIVE** (cantar con monitorización) y **STUDIO** (pista grabada durante la reproducción).
- **4 voces armónicas**, configurables y procesables por separado.
- Dos caracteres de voz, combinables por voz: **VOICE CLONE** e **INDEPENDENT VOICE**.
- Tres fuentes armónicas combinadas en un motor híbrido: teclado MIDI o MIDI del DAW (modo acordes y modo asignación directa), editor de progresiones sincronizado con el transporte, y detección automática (sidechain, mezcla completa o solo la voz).
- Motor con varias filosofías de armonización (intervalos, diatónica, cromática, notas del acorde, extensiones, voicings abiertos y cerrados, Voice Leading, paralelo, contrapunto).
- **Propuestas alternativas por acorde**: se pueden escuchar, comparar y conservar, y son deterministas al guardar.
- Modos de procesamiento **LOW LATENCY / LIVE** y **HIGH QUALITY / STUDIO**.
- Salidas **MIX** (estéreo con Dry/Wet) y **MULTI OUTPUT / STEMS** (Lead + H1–H4).
- Formatos VST3, AU, CLAP y Standalone. Plataformas Windows 10/11 y macOS Apple Silicon. Funciona 100 % en local.
- Prioridades: calidad sonora > coherencia musical > CPU/memoria > latencia > sencillez > flexibilidad.
- Interfaz de la misma familia visual que **ReAnima** y **apeSCape**, con personalidad propia.

## Alcance inicial (v1)

Entra en la v1:
- Windows con VST3 y Standalone. CLAP justo después.
- 4 voces con los dos caracteres. El carácter VOICE CLONE en LIVE se limita a lo que permita una latencia ≤ 10 ms (ver riesgo R-1).
- Las tres fuentes armónicas y la jerarquía Manual > MIDI > Progresión > Auto.
- Timeline de acordes. MIDI directo por canales 1–4 o con reparto por altura.
- 4 alternativas por acorde, con persistencia en el proyecto.
- Edición manual básica: bloquear nota, octava, mute y solo.
- Salidas MIX y STEMS.

Queda para después de la v1:
- macOS (AU, VST3, CLAP), mediante el flujo de compilación en Mac de ReAnima.
- Piano roll y editor de notas completo.
- Corrección de afinación de la Lead Vocal.
- Instaladores y licencias comerciales. Mientras el uso sea interno, la Etapa 13 se reduce a builds internos documentados.

## Criterio de éxito

Se resume en el punto 23 del brief: el usuario consigue un buen arreglo de 4 voces **sin programar las notas a mano**, con calidad de producción profesional y una interfaz que se reconoce como de la familia ReAnima/apeSCape. Las métricas concretas de latencia, CPU, precisión y calidad se fijarán en la Etapa 2 con lo que salga de la investigación.

## Contradicciones y riesgos detectados

| ID | Tema | Por qué importa | Propuesta |
|----|------|-----------------|-----------|
| R-1 | **VOICE CLONE / modelos neuronales y ≤ 10 ms en LIVE** | Los modelos de conversión vocal de buena calidad suelen necesitar ventanas de análisis de bastante más de 10 ms y mucha CPU. | Hipótesis para validar en la Etapa 4: LIVE con DSP (familia PSOLA y preservación de formantes) y neuronal solo en STUDIO/HQ y render offline. No se dará por buena sin medirla. |
| R-2 | **Lead intacta y latencia** | Si el plugin reporta latencia, el DAW retrasa también la lead. En LIVE interesa que la lead salga sin retardo y que solo las armonías lleguen ≤ 10 ms tarde. | Decidir en la Etapa 3 cómo se reporta la latencia en cada modo y cómo afecta a MIX y STEMS. |
| R-3 | **Solo datasets abiertos y géneros prioritarios** | Los datasets vocales abiertos son sobre todo de canto clásico, pop o karaoke. Hay poco o nada específico de reggaetón, trap o amapiano. | En la Etapa 1, inventariar los datasets y su cobertura. Si hay huecos, cubrirlos con progresiones y melodías MIDI sintéticas para evaluar el motor armónico. La calidad tímbrica se evaluaría con las voces disponibles. |
| R-4 | **Detección de acordes solo desde la voz** | Una melodía monofónica no determina los acordes sin ambigüedad. El propio brief lo reconoce. | Tratarla como modo de "estimación" con indicador de confianza, no como fuente fiable. |
| R-5 | **Uso interno frente a la Etapa 13** | El brief contempla instaladores, licencias y distribución, pero el producto será de uso interno. | Reducir la Etapa 13 a builds internos reproducibles y llevar desde ya un registro de licencias de terceros, por si más adelante se decide comercializar. |
| R-6 | **Multi-output según el formato** | El soporte de salidas múltiples varía entre VST3, CLAP, AU y cada DAW. | Investigar en la Etapa 1 y validar en la Etapa 11. MIX siempre disponible como respaldo. |

## Recursos y accesos comprobados

| Recurso | Estado |
|---------|--------|
| ReAnima (`H:\Proyectos de IA\Reanima`): repo git, JUCE, CLAP, DESIGN.md | Disponible, solo lectura |
| apeSCape (`H:\Proyectos de IA\apeSCape`): repo git, JUCE, CLAP, `src/ui`, `docs` | Disponible, solo lectura |
| Toolchain Windows: VS Build Tools 2026 (MSVC 14.51), CMake + Ninja (incluidos en VS), git, Python 3.15 | Disponible (usada por ReAnima) |
| Mac Apple Silicon | Disponible a través del usuario, con el flujo de ReAnima |
| Material vocal de prueba | Se buscará en la Etapa 1 (datasets abiertos) |
| DAW de pruebas | **Pendiente de confirmar** cuáles usa el usuario |

## Plan de etapas

Las etapas siguen el brief (secciones 5 a 19). Cada una termina con un **informe de etapa** y no se avanza sin aprobación.

0. Fase Cero: preguntas y alcance (este documento)
1. Investigación científica, musical y tecnológica (sin código)
2. Especificación del producto
3. Arquitectura técnica y sistema de diseño compartido
4. Pruebas de concepto
5. Motor de audio y análisis vocal
6. Control armónico (MIDI, progresión, auto, híbrido)
7. Motor de armonización y Voice Leading
8. Motor de alternativas
9. Generación vocal y calidad
10. Interfaz
11. Salidas y DAW
12. Optimización y auditoría
13. Distribución (builds internos)
