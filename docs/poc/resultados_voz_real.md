# Resultados con voz real (21-12-2026)

Generado con `VcPocReal`. La parte F0/notas usa el umbral MPM definitivo (0,97). La parte PSOLA se midió con el umbral inicial (0,88): las marcas solo usan el periodo, y en el resto del rango el detector no cambia de forma relevante.

## VcPocReal: Vocadito

40 pistas, 13.6 min. Registro natural (percentil 5 de la F0 anotada): Grave 9, Media 7, Aguda 24.

### PoC-1: F0

| Registro | Método | RPA | RCA | Octava | RPA interior | Octava interior | Recall sonoro | Falsa alarma | Peor pista (RPA) |
|---|---|---|---|---|---|---|---|---|---|
| Natural | MPM | 97.2 % | 97.4 % | 0.25 % | 98.6 % | 0.20 % | 97.8 % | 11.0 % | vocadito_9 (92.2 %) |
| Natural | YIN | 95.5 % | 96.8 % | 1.33 % | 96.8 % | 1.37 % | 98.0 % | 11.0 % | vocadito_21 (86.9 %) |
| Natural | Votado | 97.1 % | 97.5 % | 0.33 % | 98.5 % | 0.30 % | 97.8 % | 10.8 % | vocadito_27 (92.2 %) |
| Grave para todas | MPM | 97.4 % | 99.0 % | 1.59 % | 98.0 % | 1.39 % | 98.7 % | 12.9 % | vocadito_34 (64.4 %) |
| Grave para todas | YIN | 96.6 % | 98.5 % | 1.89 % | 97.2 % | 1.69 % | 98.7 % | 12.6 % | vocadito_34 (82.9 %) |
| Grave para todas | Votado | 98.1 % | 99.1 % | 1.07 % | 98.7 % | 0.84 % | 98.7 % | 12.5 % | vocadito_34 (80.8 %) |

### PoC-2: notas (anotador 1)

| Notas | Detectadas (exacta) | Detectadas (±1 st) | Decisiones | Decisiones sin nota anotada (±1 st) |
|---|---|---|---|---|
| 2010 | 82.4 % | 95.2 % | 3123 | 158 (5.1 %) |

| Latencia medida desde | Mediana | p75 | p90 |
|---|---|---|---|
| Inicio de nota anotado | 51 ms | 90 ms | 157 ms |
| Inicio de la sonoridad | 49 ms | 90 ms | 157 ms |
| F0 ya a ±50 c de la nota | 40 ms | 59 ms | 119 ms |

## VcPocReal: Dagstuhl_DYN

8 pistas, 18.8 min. Registro natural (percentil 5 de la F0 anotada): Grave 2, Media 1, Aguda 5.

### PoC-1: F0 (umbral MPM 0,88; con 0,97, Votado natural: RPA 98,0 %, octava 0,29 %)

| Registro | Método | RPA | RCA | Octava | RPA interior | Octava interior | Recall sonoro | Falsa alarma | Peor pista (RPA) |
|---|---|---|---|---|---|---|---|---|---|
| Natural | MPM | 98.1 % | 98.3 % | 0.22 % | 99.0 % | 0.19 % | 98.7 % | 25.4 % | QuartetA_Take04_T1 (95.4 %) |
| Natural | YIN | 97.9 % | 98.1 % | 0.28 % | 98.8 % | 0.23 % | 98.8 % | 26.1 % | QuartetA_Take04_T1 (95.5 %) |
| Natural | Votado | 98.1 % | 98.3 % | 0.22 % | 99.0 % | 0.19 % | 98.7 % | 25.1 % | QuartetA_Take04_T1 (95.4 %) |
| Grave para todas | MPM | 98.3 % | 98.9 % | 0.65 % | 98.9 % | 0.61 % | 99.4 % | 30.6 % | QuartetA_Take04_T1 (94.3 %) |
| Grave para todas | YIN | 97.9 % | 98.8 % | 0.80 % | 98.6 % | 0.72 % | 99.4 % | 31.2 % | QuartetA_Take04_T1 (93.2 %) |
| Grave para todas | Votado | 98.3 % | 98.9 % | 0.62 % | 98.9 % | 0.57 % | 99.4 % | 30.1 % | QuartetA_Take04_T1 (94.4 %) |

### PoC-3: PSOLA (registro natural)

| Marca | Intervalo | Error mediano | ≤ 20 c | > 50 c | Nivel | LSD PSOLA | LSD remuestreo | Tramas | Segmentos | > C6 |
|---|---|---|---|---|---|---|---|---|---|---|
| Nearest | +2 | 1.2 c | 96.3 % | 1.7 % | +0.5 dB | 2.35 dB | 5.66 dB | 304692 | 24 | 0 |
| Nearest | +4 | 1.3 c | 96.1 % | 1.8 % | -0.9 dB | 1.94 dB | 7.47 dB | 304692 | 24 | 0 |
| Nearest | +7 | 1.3 c | 94.0 % | 3.7 % | -1.6 dB | 1.37 dB | 8.80 dB | 303496 | 23 | 1196 |
| Nearest | +12 | 1.6 c | 91.9 % | 6.1 % | +0.3 dB | 0.61 dB | 9.79 dB | 289158 | 16 | 15534 |
| Nearest | -3 | 1.2 c | 96.1 % | 2.1 % | -0.2 dB | 2.43 dB | 7.61 dB | 304692 | 24 | 0 |
| Nearest | -5 | 1.2 c | 96.1 % | 2.2 % | -0.2 dB | 2.28 dB | 9.68 dB | 304692 | 24 | 0 |
| Nearest | -7 | 1.2 c | 96.1 % | 2.2 % | -0.1 dB | 2.10 dB | 11.69 dB | 304692 | 24 | 0 |
| Nearest | -12 | 1.4 c | 96.2 % | 2.0 % | -0.1 dB | 2.39 dB | 12.03 dB | 304692 | 24 | 0 |
| Causal | +2 | 1.5 c | 95.9 % | 1.9 % | +0.5 dB | 2.47 dB | 5.66 dB | 304712 | 24 | 0 |
| Causal | +4 | 1.6 c | 95.6 % | 2.0 % | -0.9 dB | 2.01 dB | 7.47 dB | 304712 | 24 | 0 |
| Causal | +7 | 1.6 c | 93.7 % | 3.8 % | -1.6 dB | 1.33 dB | 8.80 dB | 303514 | 23 | 1198 |
| Causal | +12 | 1.7 c | 91.8 % | 6.1 % | +0.3 dB | 0.62 dB | 9.79 dB | 289175 | 16 | 15537 |
| Causal | -3 | 1.4 c | 95.7 % | 2.2 % | -0.2 dB | 2.45 dB | 7.61 dB | 304712 | 24 | 0 |
| Causal | -5 | 1.5 c | 95.6 % | 2.3 % | -0.2 dB | 2.12 dB | 9.68 dB | 304712 | 24 | 0 |
| Causal | -7 | 1.6 c | 95.6 % | 2.3 % | -0.1 dB | 2.14 dB | 11.69 dB | 304712 | 24 | 0 |
| Causal | -12 | 1.6 c | 95.8 % | 2.1 % | -0.1 dB | 2.25 dB | 12.03 dB | 304712 | 24 | 0 |

Escucha (grave, F0 mediana 127 Hz, registro Grave): `poc_audio/Dagstuhl_DYN_grave_QuartetB_Take04_B2.wav`
Escucha (media, F0 mediana 297 Hz, registro Aguda): `poc_audio/Dagstuhl_DYN_media_QuartetB_Take04_A2.wav`
Escucha (aguda, F0 mediana 373 Hz, registro Aguda): `poc_audio/Dagstuhl_DYN_aguda_QuartetA_Take04_S2.wav`
Orden en cada WAV: original, +4, +7, +12, -5, -12, acorde (lead + 3ª M + 5ª + octava abajo; en la grave, 4ª abajo).

## VcPocReal: Dagstuhl_LRX

8 pistas, 18.8 min. Registro natural (percentil 5 de la F0 anotada): Grave 2, Media 1, Aguda 5.

### PoC-1: F0 (umbral MPM 0,88; micro de laringe, no representativo de la entrada de un armonizador)

| Registro | Método | RPA | RCA | Octava | RPA interior | Octava interior | Recall sonoro | Falsa alarma | Peor pista (RPA) |
|---|---|---|---|---|---|---|---|---|---|
| Natural | MPM | 91.7 % | 97.7 % | 5.96 % | 92.3 % | 6.06 % | 99.2 % | 5.8 % | QuartetA_Take04_T1 (81.7 %) |
| Natural | YIN | 87.8 % | 96.2 % | 8.45 % | 88.2 % | 8.63 % | 99.2 % | 6.0 % | QuartetA_Take04_T1 (73.6 %) |
| Natural | Votado | 90.2 % | 97.3 % | 7.05 % | 90.8 % | 7.18 % | 99.1 % | 5.6 % | QuartetA_Take04_T1 (78.1 %) |
| Grave para todas | MPM | 92.5 % | 98.5 % | 5.99 % | 92.6 % | 6.07 % | 99.6 % | 6.5 % | QuartetA_Take04_T1 (85.1 %) |
| Grave para todas | YIN | 89.2 % | 97.1 % | 7.93 % | 89.1 % | 8.09 % | 99.6 % | 6.7 % | QuartetA_Take04_T1 (78.9 %) |
| Grave para todas | Votado | 91.2 % | 98.1 % | 6.93 % | 91.2 % | 7.05 % | 99.6 % | 6.4 % | QuartetA_Take04_T1 (81.7 %) |

### PoC-3: PSOLA (registro natural)

| Marca | Intervalo | Error mediano | ≤ 20 c | > 50 c | Nivel | LSD PSOLA | LSD remuestreo | Tramas | Segmentos | > C6 |
|---|---|---|---|---|---|---|---|---|---|---|
| Nearest | +2 | 1.3 c | 87.0 % | 11.8 % | +0.7 dB | 2.59 dB | 4.85 dB | 304692 | 24 | 0 |
| Nearest | +4 | 1.4 c | 86.6 % | 12.0 % | -0.5 dB | 2.37 dB | 6.52 dB | 304692 | 24 | 0 |
| Nearest | +7 | 1.6 c | 81.6 % | 16.9 % | -1.6 dB | 1.98 dB | 7.82 dB | 303496 | 23 | 1196 |
| Nearest | +12 | 1.6 c | 82.1 % | 16.5 % | -0.8 dB | 1.09 dB | 10.07 dB | 289158 | 16 | 15534 |
| Nearest | -3 | 1.1 c | 89.5 % | 9.4 % | -0.1 dB | 2.85 dB | 6.56 dB | 304692 | 24 | 0 |
| Nearest | -5 | 1.2 c | 88.3 % | 10.6 % | -0.1 dB | 2.50 dB | 8.18 dB | 304692 | 24 | 0 |
| Nearest | -7 | 1.2 c | 89.3 % | 9.6 % | -0.1 dB | 2.50 dB | 9.04 dB | 304692 | 24 | 0 |
| Nearest | -12 | 1.4 c | 89.4 % | 9.5 % | -0.0 dB | 2.64 dB | 11.57 dB | 304692 | 24 | 0 |
| Causal | +2 | 1.8 c | 86.6 % | 11.8 % | +0.7 dB | 2.48 dB | 4.85 dB | 304712 | 24 | 0 |
| Causal | +4 | 1.9 c | 86.3 % | 12.1 % | -0.5 dB | 2.37 dB | 6.52 dB | 304712 | 24 | 0 |
| Causal | +7 | 2.0 c | 81.4 % | 17.0 % | -1.6 dB | 1.91 dB | 7.82 dB | 303514 | 23 | 1198 |
| Causal | +12 | 1.7 c | 82.0 % | 16.5 % | -0.8 dB | 1.08 dB | 10.07 dB | 289175 | 16 | 15537 |
| Causal | -3 | 1.5 c | 89.1 % | 9.5 % | -0.1 dB | 2.83 dB | 6.56 dB | 304712 | 24 | 0 |
| Causal | -5 | 1.7 c | 87.9 % | 10.8 % | -0.1 dB | 2.51 dB | 8.18 dB | 304712 | 24 | 0 |
| Causal | -7 | 1.7 c | 88.8 % | 9.8 % | -0.1 dB | 2.62 dB | 9.04 dB | 304712 | 24 | 0 |
| Causal | -12 | 1.8 c | 89.1 % | 9.5 % | -0.0 dB | 2.79 dB | 11.57 dB | 304712 | 24 | 0 |

Escucha (grave, F0 mediana 127 Hz, registro Grave): `poc_audio/Dagstuhl_LRX_grave_QuartetB_Take04_B2.wav`
Escucha (media, F0 mediana 297 Hz, registro Aguda): `poc_audio/Dagstuhl_LRX_media_QuartetB_Take04_A2.wav`
Escucha (aguda, F0 mediana 373 Hz, registro Aguda): `poc_audio/Dagstuhl_LRX_aguda_QuartetA_Take04_S2.wav`
Orden en cada WAV: original, +4, +7, +12, -5, -12, acorde (lead + 3ª M + 5ª + octava abajo; en la grave, 4ª abajo).

## Vocadito: PSOLA
### PoC-3: PSOLA (registro natural)

| Marca | Intervalo | Error mediano | ≤ 20 c | > 50 c | Nivel | LSD PSOLA | LSD remuestreo | Tramas | Segmentos | > C6 |
|---|---|---|---|---|---|---|---|---|---|---|
| Nearest | +2 | 2.7 c | 90.7 % | 4.1 % | +0.2 dB | 1.94 dB | 5.47 dB | 194413 | 120 | 0 |
| Nearest | +4 | 3.0 c | 89.2 % | 5.0 % | -0.7 dB | 1.78 dB | 7.36 dB | 194413 | 120 | 0 |
| Nearest | +7 | 3.2 c | 85.8 % | 8.0 % | -1.2 dB | 1.53 dB | 8.64 dB | 194413 | 119 | 0 |
| Nearest | +12 | 3.6 c | 82.6 % | 11.4 % | -0.0 dB | 1.04 dB | 9.53 dB | 194413 | 103 | 0 |
| Nearest | -3 | 2.6 c | 90.9 % | 4.4 % | -0.2 dB | 2.20 dB | 7.14 dB | 194413 | 120 | 0 |
| Nearest | -5 | 2.8 c | 90.1 % | 5.1 % | -0.2 dB | 2.27 dB | 8.52 dB | 194413 | 120 | 0 |
| Nearest | -7 | 2.8 c | 89.6 % | 5.7 % | -0.2 dB | 2.34 dB | 9.61 dB | 194413 | 120 | 0 |
| Nearest | -12 | 3.1 c | 88.9 % | 5.9 % | -0.1 dB | 2.74 dB | 10.65 dB | 194413 | 120 | 0 |
| Causal | +2 | 3.7 c | 88.2 % | 4.7 % | +0.2 dB | 2.01 dB | 5.47 dB | 194420 | 120 | 0 |
| Causal | +4 | 3.8 c | 86.9 % | 5.6 % | -0.7 dB | 1.78 dB | 7.36 dB | 194420 | 120 | 0 |
| Causal | +7 | 4.1 c | 84.0 % | 8.6 % | -1.2 dB | 1.58 dB | 8.64 dB | 194420 | 119 | 0 |
| Causal | +12 | 3.9 c | 81.8 % | 11.8 % | -0.0 dB | 1.08 dB | 9.53 dB | 194420 | 103 | 0 |
| Causal | -3 | 3.4 c | 88.7 % | 4.9 % | -0.2 dB | 2.13 dB | 7.14 dB | 194420 | 120 | 0 |
| Causal | -5 | 3.7 c | 87.8 % | 5.7 % | -0.2 dB | 2.30 dB | 8.52 dB | 194420 | 120 | 0 |
| Causal | -7 | 3.8 c | 87.1 % | 6.3 % | -0.2 dB | 2.35 dB | 9.61 dB | 194420 | 120 | 0 |
| Causal | -12 | 4.0 c | 86.6 % | 6.5 % | -0.1 dB | 2.76 dB | 10.65 dB | 194420 | 120 | 0 |

Escucha (grave, F0 mediana 119 Hz, registro Grave): `poc_audio/Vocadito_grave_vocadito_4.wav`
Escucha (media, F0 mediana 227 Hz, registro Aguda): `poc_audio/Vocadito_media_vocadito_24.wav`
Escucha (aguda, F0 mediana 349 Hz, registro Aguda): `poc_audio/Vocadito_aguda_vocadito_2.wav`
Orden en cada WAV: original, +4, +7, +12, -5, -12, acorde (lead + 3ª M + 5ª + octava abajo; en la grave, 4ª abajo).
