# VocalChief: entrenamientos (PoC-7/8)

Preparado y comprobado el 22-12-2026. **No se ha entrenado nada**: espera la orden del usuario.

Desde la carpeta del proyecto, en PowerShell:

| Orden | Qué hace | Tiempo en la RTX 3060 |
|---|---|---|
| `.\entrenar.bat comprobar` | Comprueba datos, modelos y exportación, sin entrenar | ~2 min |
| `.\entrenar.bat acordes` | Validación por progresión y por guitarrista, y modelo final | ~20 min |
| `.\entrenar.bat clone` | Vocoder CLONE, 200 000 pasos | ~21 h |
| `.\entrenar.bat independent` | Banco de voces, 100 000 pasos. Después de CLONE | ~3,5 h |
| `.\entrenar.bat todo` | Los tres, en ese orden | ~25 h |
| `.\entrenar.bat preparar` | Convierte datos de voz nuevos (por ejemplo, M4Singer) | según los datos |

Los tiempos salen de medir unos pocos pasos sin actualizar los pesos. CLONE e INDEPENDENT guardan cada 2000 pasos y continúan solos; acordes empieza de nuevo si se corta.

## Datos

| Modelo | Entrenamiento | Prueba |
|---|---|---|
| Acordes | GuitarSet, sintético con y sin voz, Dagstuhl (`data/features`) | Progresiones no vistas (cifra de RNF-11, D-066) y guitarristas no vistos |
| CLONE | 75,2 h, 36 cantantes (GTSinger, VocalSet) | 8,3 h de 4 cantantes que el modelo no ve |
| INDEPENDENT | 79,3 h, 40 cantantes | 4,2 h de canciones no vistas |

- 30 686 archivos comprobados (tamaños de audio, F0 y ContentVec); 0,07 % de tramas de VocalSet con una F0 imposible, sin corregir.
- Los coros (CSD, ESMUC, Cantoría, Dagstuhl) no entran en los modelos de voz por la diafonía entre micros.
- M4Singer pendiente por la cuota de Google Drive. Añadirlo cambia el banco: hay que hacerlo **antes** de entrenar INDEPENDENT.

## Qué se decide al terminar

- **Acordes:** WCSR majmin frente al 66 % de las plantillas y al 75 % de RNF-11.
- **CLONE:** escucha de `data/models/clone/escucha` (de −12 a +12 semitonos) frente al HQ de la PoC-4.
- **INDEPENDENT:** escucha de `data/models/independent/escucha`. Si el timbre suena promediado, el siguiente paso sería un modelo generativo (flow matching) en lugar de la pérdida L1.
- Todos: coste en CPU con ONNX Runtime en C++ (PoC-8), que aún no se ha medido.
