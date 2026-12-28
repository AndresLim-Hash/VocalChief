# VocalChief — Hoja de ruta y plan de integración

Versión 0.1 (Etapa 3), 21-12-2026.

## Estado de las etapas
| Etapa | Estado |
|---|---|
| 0 Fase Cero | ✅ validada |
| 1 Investigación | ✅ validada |
| 2 Especificación | ✅ validada |
| 3 Arquitectura | ✅ validada |
| 4 PoC | ✅ validada (25-12-2026): PoC-9: MIDI, sidechain y salidas H1–H4, latencia, exportación y guardado funcionan en Ableton Live 12; PoC-1/2/3 validadas con voz real en las medidas; de oído, LIVE queda en «Regular» (KI-018); PoC-6 supera su criterio y los 8 estilos están validados de oído; PoC-4: latencia fijada (80 ms) y HQ elegido como único motor de STUDIO (D-073); PoC-5: RNF-11 cumplido en sintético, no con audio real (GuitarSet 66 %, coro 61 %); CRNN entrenado: GuitarSet 72,4 %, aún bajo el 75 %; PoC-7: CLONE neuronal descartado, INDEPENDENT aprobado sobre el HQ; PoC-8 supera su criterio |
| 5–12 | 🔶 programadas (0.14.0); pendientes de la validación del usuario |
| 13 Versiones finales | pendiente |

## Etapa 4: pruebas de concepto (orden propuesto)

Cada PoC es un target independiente en `poc/`, en una rama `experimental/poc-N`. Se integra en `main` solo cuando supera su criterio de aceptación. Si no lo supera, se descarta la tecnología, como manda el brief.

| Orden | PoC | Puede invalidar | Criterio de aceptación |
|---|---|---|---|
| 1 | **PoC-9 Host/DAW**: plugin esqueleto con sidechain, MIDI, H1–H4 auxiliares y latencia | D-036 a D-039 (buses, MIDI, `aumf`) | Matriz real de Reaper y Ableton 12 (los dos disponibles), más FL Studio y Cubase si están instalados. Para cada DAW: ¿llega el MIDI?, ¿funcionan las salidas auxiliares?, ¿funciona el sidechain?, ¿la latencia declarada coincide con la medida? |
| 2 | **PoC-1 F0 LIVE** + **PoC-2 Notas** | D-024 (latencia por registro) | RNF-10 en las voces disponibles y señales sintéticas (E2–C6); latencia por trama; tasa de errores de octava |
| 3 | **PoC-3 PSOLA LIVE** (1 análisis → 4 voces) | D-024, RNF-01, RNF-04 | Latencia real por registro; CPU ×4 ≤ 15 % de un núcleo; escucha de 2ª, 3ª, 5ª y 8ª |
| 4 | **PoC-6 Motor armónico** | — (riesgo bajo) | RNF-07; criterios de aceptación 2 y 3 del producto (continuidad y alternativas) |
| 5 | **PoC-4 Shifter STUDIO** | D-037 (`L_studio`) | Latencia medida; calidad con saltos ≥ 5ª frente a PSOLA |
| 6 | **PoC-5 Acordes/tonalidad** | — | RNF-11 con el conjunto sintético + Dagstuhl |
| 7 | **PoC-8 Runtime** + **PoC-7 Neuronal** | D-040 | Ninguna violación de tiempo real con el audio en marcha; RTF en CPU; MOS interno |
| 8 | **PoC-10 Modo Pista** (añadida el 27-12-2026, D-079) | Alcance de la v1 y orden de las etapas | Escucha a ciegas del usuario: el duplicado retocado suena mejor que LIVE y le vale |

## Plan de integración tras la Etapa 4
1. **Etapa 5:** motor de audio y análisis. Integra PoC-9 (esqueleto), PoC-1/2 y PoC-3. Primer build funcional en VST3 y Standalone.
2. **Etapa 6:** fuentes armónicas (MIDI, progresión, Auto con PoC-5) y HybridController. Programada en la 0.11.0 como bloque P5 del modo Pista (28-12-2026); falta la validación del usuario.
3. **Etapa 7:** motor de armonización (PoC-6) en LIVE y STUDIO. Programada en la 0.12.0 para LIVE y Pista (28-12-2026); faltan la escucha y la validación del usuario.
4. **Etapa 8:** alternativas, persistencia y determinismo. Programada en la 0.13.0 (28-12-2026); falta la validación del usuario.
5. **Etapa 9:** calidad vocal: HQ (PoC-4), carácter, humanización y ML opcional (PoC-7/8). Carácter por voz en la 0.13.0; sin voces neuronales (D-073). Falta la escucha.
6. **Etapa 10:** interfaz: 2–3 distribuciones según `SHARED_DESIGN_SYSTEM.md` §9. En la 0.13.0 se ha hecho una sola distribución (D-091): falta que el usuario la valide.
7. **Etapa 11:** salidas e integración con DAW (matriz completa), CLAP. Mezcla, solo por voz y avisos en la 0.13.0. Solo se ha probado Ableton Live (0.13.1, 28-12-2026).
8. **Etapa 12:** auditoría (CPU, estabilidad de 2 h, ASan, RTSan si D-042 = A). Hecha en la 0.14.0 (28-12-2026), junto con las cuatro funciones que faltaban: `docs/poc/ETAPA12_AUDITORIA.md`. Faltan pluginval, otros DAW y la validación del usuario.
9. **Etapa 13:** builds internos para Windows y, después, macOS (D-009).

## Reglas de integración
- `main` siempre compila y pasa CoreTests y HostTests.
- Cada etapa validada lleva un tag `v0.N-etapaN` (D-023).
- Antes de cambiar un módulo validado hay que pasar las pruebas de regresión (§22 del brief).
