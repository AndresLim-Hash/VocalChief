# VocalChief: entrenamientos (PoC-7/8)

Preparado y comprobado el 22-12-2026. **Acordes: entrenado** el 22-12-2026 (72,4 % en progresiones no vistas; `poc/POC5_ACORDES.md`). **CLONE: entrenado** (200 000 pasos, 24-12-2026) y **descartado** tras la escucha del usuario: el HQ es mejor (D-070). **INDEPENDENT: entrenado** (100 000 pasos, 24-12-2026) y **aprobado por el usuario** aplicado sobre el HQ (D-071).

Desde la carpeta del proyecto, en PowerShell:

| Orden | Qué hace | Tiempo en la RTX 3060 |
|---|---|---|
| `.\entrenar.bat comprobar` | Comprueba datos, modelos y exportación, sin entrenar | ~2 min |
| `.\entrenar.bat gpu` | Prueba de estabilidad de la gráfica: debe dar 0 errores | ~1 min |
| `.\entrenar.bat acordes` | Validación por progresión y por guitarrista, y modelo final | ~20 min |
| `.\entrenar.bat clone` | Vocoder CLONE, 200 000 pasos | ~21 h |
| `.\entrenar.bat independent` | Banco de voces, 100 000 pasos. Después de CLONE | ~3,5 h |
| `.\entrenar.bat todo` | Los tres, en ese orden | ~25 h |
| `.\entrenar.bat preparar` | Convierte datos de voz nuevos (solo lo que falte) | según los datos |

Los tiempos salen de medir unos pocos pasos sin actualizar los pesos. CLONE guarda cada 1000 pasos e INDEPENDENT cada 2000, y continúan solos; acordes empieza de nuevo si se corta.

## Datos

| Modelo | Entrenamiento | Prueba |
|---|---|---|
| Acordes | GuitarSet, sintético con y sin voz, Dagstuhl (`data/features`) | Progresiones no vistas (cifra de RNF-11, D-066) y guitarristas no vistos |
| CLONE | 104,2 h, 56 cantantes (GTSinger, M4Singer, VocalSet) | 8,3 h de 4 cantantes que el modelo no ve |
| INDEPENDENT | 107,0 h, 60 cantantes | 5,6 h de canciones no vistas |

- 51 577 archivos comprobados (tamaños de audio, F0 y ContentVec); 0,07 % de tramas de VocalSet con una F0 imposible, sin corregir.
- Los coros (CSD, ESMUC, Cantoría, Dagstuhl) no entran en los modelos de voz por la diafonía entre micros.
- Añadir cantantes cambia el banco: hay que hacerlo **antes** de entrenar INDEPENDENT.

## Qué se decide al terminar

- **Acordes:** WCSR majmin frente al 66 % de las plantillas y al 75 % de RNF-11.
- **CLONE:** escucha de `data/models/clone/escucha` (de −12 a +12 semitonos) frente al HQ de la PoC-4.
- **INDEPENDENT:** escucha de `data/models/independent/escucha`. Si el timbre suena promediado, el siguiente paso sería un modelo generativo (flow matching) en lugar de la pérdida L1.
- Todos: coste en CPU con ONNX Runtime en C++ (PoC-8), que aún no se ha medido.

## CLONE a mitad de entrenamiento (paso 98 000, 23-12-2026)

La distancia espectral en cantantes no vistos está plana: 0,560 / 0,560 / 0,559 / 0,560 en los pasos 20 000 a 80 000 y 0,555 en el 98 000.

`tools/ml/compare_clone.py` compara CLONE con el HQ de la PoC-4 en un fragmento de 6 s de cada uno de los 4 cantantes no vistos (WAV en `data/models/clone/comparacion`: original, CLONE y HQ seguidos):

| Intervalo | Error de tono mediano, CLONE / HQ (cents) | Nivel, CLONE / HQ (dB) | Diferencia de timbre, CLONE / HQ (dB) |
|---|---|---|---|
| −12 | 1,5 / 2,7 | −0,8 / +0,1 | 3,3 / 5,7 |
| −7 | 1,4 / 1,5 | −0,8 / 0,0 | 2,9 / 5,3 |
| −3 | 1,4 / 1,5 | −0,5 / −0,1 | 2,4 / 3,8 |
| +3 | 1,4 / 1,8 | −0,4 / −0,1 | 2,9 / 3,8 |
| +7 | 1,3 / 2,3 | −2,4 / 0,0 | 4,7 / 6,0 |
| +12 | 1,7 / 3,1 | −0,9 / −0,1 | 6,6 / 8,5 |

- La diferencia de timbre usa la misma envolvente que CLONE recibe como entrada, así que **le favorece**. La muestra es pequeña (4 fragmentos). Nada de esto mide naturalidad: decide la escucha.
- A +12, CLONE conserva el tono en el 97,0 % de las tramas (HQ 99,8 %).
- **Escucha del usuario (23-12-2026): CLONE suena mejor que el HQ.** Es el criterio de D-068, a falta de medir la CPU (PoC-8).

## CLONE final (paso 200 000, 24-12-2026)

Distancia espectral en cantantes no vistos: 0,551 (140 000), 0,549 (160 000) y 0,546–0,547 al final (0,555 en el 98 000). Mismos 4 fragmentos:

| Intervalo | Error de tono mediano, final / HQ (cents) | Nivel, final / HQ (dB) | Diferencia de timbre, final / HQ (dB) |
|---|---|---|---|
| −12 | 1,4 / 2,7 | −0,7 / +0,1 | 3,2 / 5,7 |
| −7 | 1,3 / 1,5 | −0,8 / 0,0 | 2,9 / 5,3 |
| −3 | 1,2 / 1,5 | −0,6 / −0,1 | 2,4 / 3,8 |
| +3 | 1,3 / 1,8 | −0,5 / −0,1 | 2,9 / 3,8 |
| +7 | 1,5 / 2,3 | −2,8 / 0,0 | 4,6 / 6,0 |
| +12 | 2,4 / 3,1 | −1,1 / −0,1 | 6,0 / 8,5 |

- **A +12 ha empeorado respecto al 98 000.** El detector de F0 lee una octava por debajo del objetivo en el 37,5 % de las tramas del tenor (17,0 % en el 98 000) y en el 18,4 % de la soprano (9,8 %); en los otros dos, 0–2,5 %. El HQ, 0 % en los cuatro. Puede ser un salto real o energía entre armónicos que confunde al detector: decide la escucha. Hasta +7, como mucho el 1,6 %.
- Escucha: `data/models/clone/comparacion_final` (original, final, 98 000 y HQ seguidos). El 98 000 se conserva en `paso_98000`.
- **Escucha del usuario (24-12-2026): el HQ es claramente el mejor; ninguno de los dos CLONE vale** (D-070).

## INDEPENDENT sobre HQ, sin CLONE (prueba parcial, paso 8000, 24-12-2026)

`tools/ml/test_independent_hq.py`: el HQ transpone y un filtro por trama (máximo ±12 dB) lleva su envolvente a la que predice INDEPENDENT para otra voz. 4 leads de canciones no vistas, −3/+3/+7 y 2 timbres por lead.

- Tono: igual que el HQ solo (error mediano 1,8–2,5 frente a 1,5–2,2 cents; saltos de más de media octava, 0,6–1,1 % en ambos).
- Distancia al timbre medio real de la voz de destino: de 6,4 a 4,1 dB; mejora en 24 de 24. Mide el color medio, no el parecido ni la naturalidad.
- El modelo lleva el 8 % de los pasos. Falta la escucha del usuario (`data/models/independent/prueba_hq/audios`).

### Modelo final (paso 100 000)

- Error de envolvente en canciones no vistas: 3,80 dB (60 fragmentos). Sin caídas; 4 h 36 min.
- Mismos fragmentos sobre el HQ: tono sin cambios apreciables (1,7–2,6 cents; saltos de más de media octava, 0,6–1,4 % frente a 0,6–1,0 % del HQ solo). Distancia al timbre medio real, 4,2 dB (4,1 en el paso 8000): **esa medida no mejoró con el resto del entrenamiento**. La diferencia de audio entre ambos es de −14,7 dB.
- Audios: `prueba_hq/audios` (final) y `prueba_hq/audios_paso8000`. Los de `independent/escucha` usan el vocoder CLONE descartado (D-070).
- **Escucha del usuario (25-12-2026): le convence como otra voz** (D-071).
