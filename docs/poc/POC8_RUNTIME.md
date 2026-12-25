# PoC-8: modelos neuronales con ONNX Runtime (CPU)

Rama `experimental/poc-8`. Fecha: 25-12-2026. **Resultado: supera su criterio** (ningún bloque de audio perdido con los modelos en marcha) y fija la velocidad del render neuronal (RNF-06).

- ONNX Runtime 1.32.0 (MIT), descarga oficial de Microsoft con SHA-256 verificado, en `data/onnxruntime` (fuera de git). El plugin todavía no lo enlaza (D-040).
- CPU de pruebas: Intel de 8 núcleos y 16 hilos a 2,6 GHz. Sin GPU.
- Reproducir: `python tools/ml/poc8_reference.py`, `build.bat VcPocRuntime` y `build\VcPocRuntime.exe data\poc8` (~1 min).

## Mismo resultado que en Python

| Modelo | Diferencia |
|---|---|
| Acordes, 1000 tramas de GuitarSet | 4,3e-6 como máximo; mismo acorde en 1000 de 1000 |
| ContentVec, 32 s de voz | 1,6e-5 relativa |
| INDEPENDENT, 32 s | menos de 0,001 dB en la envolvente |

## Coste

**Acordes** (una trama cada ~23 ms, 1 hilo): mediana 0,041 ms, p99 0,084 y máximo 0,36. Carga en 12 ms y ocupa 4 MB. No incluye el cálculo del espectro.

**INDEPENDENT, 32 s de voz y 4 armonías.** ContentVec se calcula una vez y la envolvente, una por voz:

| Hilos | ContentVec | Envolvente, por voz | Total 4 voces | Frente al tiempo real |
|---|---|---|---|---|
| 1 | 5,66 s | 1,27 s | 10,75 s | 3,0 veces más rápido |
| 4 | 2,05 s | 0,45 s | 3,83 s | 8,4 |
| 8 | 1,58 s | 0,33 s | 2,90 s | 11,0 |

**HQ, 4 voces, 1 hilo:** 1,40 s para los mismos 32 s (22,8 veces más rápido). Con 4 hilos, INDEPENDENT + HQ salen a unos 5,2 s: una canción de 4 minutos, unos 40 s (extrapolado).

**Memoria:** 1,1 GB con 1 hilo y 1,8 GB con 4 u 8, con trozos de 32 s. Es el punto débil.

## Hilo de audio

HQ a 4 voces en bloques de 256 muestras (5,8 ms) a ritmo real, 12 s por caso, con los modelos en hilos de menor prioridad:

| Caso | p99,9 | Máximo | Bloques tarde |
|---|---|---|---|
| Sin modelos | 1,11 ms | 1,18 ms | 0 de 2067 |
| Con acordes | 1,27 ms | 1,28 ms | 0 de 2067 |
| Con INDEPENDENT, 4 hilos | 2,71 ms | 2,80 ms | 0 de 2067 |

INDEPENDENT más que duplica el peor bloque, pero queda por debajo de la mitad del plazo.

## Límites

- Una sola CPU y sin un DAW real cargado. Con búferes menores de 256 no está medido.
- El filtro que aplica el timbre al HQ y la envolvente de entrada siguen solo en Python; son unas pocas FFT por trama.
- ContentVec normaliza sobre el trozo entero: hay que mantener los trozos de 30 s con 1 s de contexto a cada lado, los del entrenamiento, o comprobar otros más cortos. Reducir la memoria pasa por ahí.
- El modelo ContentVec ocupa 378 MB en disco e INDEPENDENT, 41 MB. Van fuera del binario (D-040).
