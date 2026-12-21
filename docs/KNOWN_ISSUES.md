# VocalChief: problemas conocidos

| ID | Dónde | Problema | Impacto | Plan |
|---|---|---|---|---|
| KI-001 | PoC-9, esqueleto | Un bloque más de 4 veces mayor que el anunciado en `prepareToPlay` sale en silencio | Solo con hosts que no cumplen el contrato | Etapa 5: trocear internamente |
| KI-002 | PSOLA LIVE | Salida por encima de C6 (1,1 kHz): aparece un subarmónico de la nota de salida | Voces de armonía fuera de cualquier tesitura | El motor armónico limita las voces a ≤ C6 (requisito para la PoC-6) |
| KI-003 | PSOLA LIVE | Bajo con saltos ascendentes de +7 o más: la fundamental de salida baja ~10 dB respecto al 2º armónico | Voz más delgada | Realce de graves por intervalo, o shifter híbrido (PoC-4) |
| KI-004 | PSOLA LIVE | El intervalo +7 queda ~2 dB por debajo del resto tras el modelo de ganancia | Pequeño desequilibrio en la mezcla | Tabla de corrección por intervalo cuando haya medidas con voz real |
| KI-005 | Validación | ~~Las PoC-1/2/3 se midieron solo con voz sintética~~ | **Resuelto** el 21-12-2026 con Vocadito y Dagstuhl: RNF-10 cumplido | — |
| KI-006 | Notas (PoC-2) | Con voz real, la latencia de decisión tiene una cola larga: p90 de 119 ms desde que la F0 llega a la nota (mediana de 40 ms) | Armonía tardía en notas con subida lenta o desafinadas | Etapa 5: criterio de estabilidad relativo a la tendencia y nota provisional para LIVE |
| KI-007 | F0 (PoC-1) | Diafonía de otros cantantes: un 25 % de falsas alarmas de sonoridad con micro de mano en coro | Armonías sobre voces ajenas | Puerta de entrada configurable (D-054) |
