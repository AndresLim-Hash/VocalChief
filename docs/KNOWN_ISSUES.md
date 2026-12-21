# VocalChief: problemas conocidos

| ID | Dónde | Problema | Impacto | Plan |
|---|---|---|---|---|
| KI-001 | PoC-9, esqueleto | Un bloque más de 4 veces mayor que el anunciado en `prepareToPlay` sale en silencio | Solo con hosts que no cumplen el contrato | Etapa 5: trocear internamente |
| KI-002 | PSOLA LIVE | Salida por encima de C6 (1,1 kHz): aparece un subarmónico de la nota de salida. **Con voz real (PoC-4) también a +12 en cualquier registro:** 8–13 % de tramas leídas una octava abajo | Voces de armonía fuera de cualquier tesitura; octavas arriba ásperas en LIVE | El motor armónico limita las voces a ≤ C6; STUDIO usa Signalsmith al subir ≥ +7 (D-060) |
| KI-003 | PSOLA LIVE | Bajo con saltos ascendentes de +7 o más: la fundamental de salida baja ~10 dB respecto al 2º armónico | Voz más delgada | Realce de graves por intervalo, o shifter híbrido (PoC-4) |
| KI-004 | PSOLA LIVE | El intervalo +7 queda ~2 dB por debajo del resto tras el modelo de ganancia | Pequeño desequilibrio en la mezcla | Tabla de corrección por intervalo cuando haya medidas con voz real |
| KI-005 | Validación | ~~Las PoC-1/2/3 se midieron solo con voz sintética~~ | **Resuelto** el 21-12-2026 con Vocadito y Dagstuhl: RNF-10 cumplido | — |
| KI-006 | Notas (PoC-2) | Con voz real, la latencia de decisión tiene una cola larga: p90 de 119 ms desde que la F0 llega a la nota (mediana de 40 ms) | Armonía tardía en notas con subida lenta o desafinadas | Etapa 5: criterio de estabilidad relativo a la tendencia y nota provisional para LIVE |
| KI-007 | F0 (PoC-1) | Diafonía de otros cantantes: un 25 % de falsas alarmas de sonoridad con micro de mano en coro | Armonías sobre voces ajenas | Puerta de entrada configurable (D-054) |
| KI-008 | Armonía (PoC-6) | 0–0,05 % de saltos de más de una 5ª, todos inevitables: coinciden con saltos de octava de la lead en voicings estrechos | El criterio 2 ("ninguna voz") no se cumple al pie de la letra con esas melodías | Aceptar la excepción "salto de octava de la lead" en el criterio 2, o permitir que una voz cambie de lado de la lead |
| KI-009 | Armonía (PoC-6) | Registros, colores y pesos de los 8 estilos son hipótesis sin validar de oído | Estilos que no suenen a su nombre | Escucha de los MIDI/WAV de la PoC-6 y ajuste de los pesos |
| KI-010 | Validación | No hay un conjunto abierto de melodías cantadas con acordes anotados: la PoC-6 usa melodías generadas | Casos reales no cubiertos (melismas, blue notes) | Sesiones de prueba de referencia (criterio 1) en la Etapa 7 |
| KI-011 | HQ (PoC-4) | Con la corrección de formantes de Signalsmith, los errores de afinación > 50 c pasan del 2 % (sin ella, el suelo del medidor) al 3–7 %, casi todos leídos una octava abajo | Puede ser un subharmónico audible o un sesgo del medidor | Escucha de los WAV de la PoC-4; si se oye, probar `setFormantBase` con más margen o la corrección solo por encima de F0 |
| KI-012 | HQ (PoC-4) | Signalsmith desplazado hacia abajo pierde timbre frente a PSOLA (LSD LPC 2,3–2,7 dB frente a 0,6–0,8 dB) y claridad en −12 | Voces graves menos naturales en STUDIO | Híbrido por intervalo (D-060) |
