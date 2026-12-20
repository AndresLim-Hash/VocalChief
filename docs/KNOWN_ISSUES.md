# VocalChief: problemas conocidos

| ID | Dónde | Problema | Impacto | Plan |
|---|---|---|---|---|
| KI-001 | PoC-9, esqueleto | Un bloque más de 4 veces mayor que el anunciado en `prepareToPlay` sale en silencio | Solo con hosts que no cumplen el contrato | Etapa 5: trocear internamente |
| KI-002 | PSOLA LIVE | Salida por encima de C6 (1,1 kHz): aparece un subarmónico de la nota de salida | Voces de armonía fuera de cualquier tesitura | El motor armónico limita las voces a ≤ C6 (requisito para la PoC-6) |
| KI-003 | PSOLA LIVE | Bajo con saltos ascendentes de +7 o más: la fundamental de salida baja ~10 dB respecto al 2º armónico | Voz más delgada | Realce de graves por intervalo, o shifter híbrido (PoC-4) |
| KI-004 | PSOLA LIVE | El intervalo +7 queda ~2 dB por debajo del resto tras el modelo de ganancia | Pequeño desequilibrio en la mezcla | Tabla de corrección por intervalo cuando haya medidas con voz real |
| KI-005 | Validación | Las PoC-1/2/3 se midieron con voz sintética: los detectores no se distinguen entre sí | RNF-10 sin demostrar | Vocadito/Dagstuhl o grabaciones del usuario |
