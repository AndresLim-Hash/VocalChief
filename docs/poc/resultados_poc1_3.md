# VcPocVoice: resultados (voz sintética, 48 kHz, bloques de 128)

## PoC-1: F0 LIVE

| Voz | Registro | Ventana | Método | RPA estable | RPA sonoro | Octava (estable) | Octava (sonoro) | Sonoridad: recall | Falsa alarma | µs/trama |
|---|---|---|---|---|---|---|---|---|---|---|
| Bajo | Grave | 27.8 ms | MPM | 100.0 % | 99.9 % | 0.00 % | 0.00 % | 99.4 % | 0.0 % | 45.6 |
| Bajo | Grave | 27.8 ms | YIN | 100.0 % | 100.0 % | 0.00 % | 0.00 % | 99.4 % | 0.0 % | 46.2 |
| Bajo | Grave | 27.8 ms | Votado | 100.0 % | 99.9 % | 0.00 % | 0.00 % | 99.4 % | 0.0 % | 46.4 |
| Tenor | Media | 18.5 ms | MPM | 100.0 % | 100.0 % | 0.00 % | 0.02 % | 100.0 % | 0.0 % | 44.6 |
| Tenor | Media | 18.5 ms | YIN | 100.0 % | 100.0 % | 0.00 % | 0.02 % | 100.0 % | 0.0 % | 43.9 |
| Tenor | Media | 18.5 ms | Votado | 100.0 % | 100.0 % | 0.00 % | 0.00 % | 100.0 % | 0.0 % | 44.1 |
| Tenor | Grave | 27.8 ms | MPM | 100.0 % | 100.0 % | 0.00 % | 0.00 % | 100.0 % | 0.0 % | 45.9 |
| Tenor | Grave | 27.8 ms | YIN | 100.0 % | 100.0 % | 0.00 % | 0.02 % | 100.0 % | 0.0 % | 46.8 |
| Tenor | Grave | 27.8 ms | Votado | 100.0 % | 100.0 % | 0.00 % | 0.00 % | 100.0 % | 0.0 % | 46.1 |
| Alto | Aguda | 12.5 ms | MPM | 100.0 % | 100.0 % | 0.00 % | 0.02 % | 100.0 % | 0.0 % | 20.6 |
| Alto | Aguda | 12.5 ms | YIN | 100.0 % | 100.0 % | 0.00 % | 0.00 % | 100.0 % | 0.0 % | 20.9 |
| Alto | Aguda | 12.5 ms | Votado | 100.0 % | 100.0 % | 0.00 % | 0.04 % | 100.0 % | 0.0 % | 20.6 |
| Alto | Grave | 27.8 ms | MPM | 100.0 % | 99.8 % | 0.00 % | 0.00 % | 99.8 % | 0.0 % | 46.5 |
| Alto | Grave | 27.8 ms | YIN | 100.0 % | 99.7 % | 0.00 % | 0.00 % | 99.8 % | 0.0 % | 45.9 |
| Alto | Grave | 27.8 ms | Votado | 100.0 % | 99.8 % | 0.00 % | 0.04 % | 99.8 % | 0.0 % | 46.0 |
| Soprano | Aguda | 12.5 ms | MPM | 100.0 % | 100.0 % | 0.00 % | 0.00 % | 100.0 % | 0.0 % | 20.5 |
| Soprano | Aguda | 12.5 ms | YIN | 100.0 % | 100.0 % | 0.00 % | 0.00 % | 100.0 % | 0.0 % | 20.5 |
| Soprano | Aguda | 12.5 ms | Votado | 100.0 % | 100.0 % | 0.00 % | 0.00 % | 100.0 % | 0.0 % | 20.8 |
| Soprano | Grave | 27.8 ms | MPM | 100.0 % | 99.8 % | 0.00 % | 0.00 % | 99.7 % | 0.0 % | 47.4 |
| Soprano | Grave | 27.8 ms | YIN | 100.0 % | 99.7 % | 0.00 % | 0.00 % | 99.7 % | 0.0 % | 45.8 |
| Soprano | Grave | 27.8 ms | Votado | 100.0 % | 99.7 % | 0.00 % | 0.06 % | 99.7 % | 0.0 % | 46.2 |

Robustez (registro natural, Votado):

| Voz | Variante | RPA estable | RPA sonoro | Octava (sonoro) | Recall | Falsa alarma |
|---|---|---|---|---|---|---|
| Bajo | vibrato 80 c | 100.0 % | 99.9 % | 0.00 % | 99.4 % | 0.0 % |
| Bajo | respiración -16 dB | 100.0 % | 99.9 % | 0.00 % | 99.4 % | 0.0 % |
| Tenor | vibrato 80 c | 100.0 % | 100.0 % | 0.00 % | 100.0 % | 0.0 % |
| Tenor | respiración -16 dB | 100.0 % | 100.0 % | 0.00 % | 100.0 % | 0.0 % |
| Alto | vibrato 80 c | 100.0 % | 100.0 % | 0.04 % | 100.0 % | 0.0 % |
| Alto | respiración -16 dB | 100.0 % | 100.0 % | 0.04 % | 100.0 % | 0.0 % |
| Soprano | vibrato 80 c | 100.0 % | 100.0 % | 0.02 % | 100.0 % | 0.0 % |
| Soprano | respiración -16 dB | 100.0 % | 100.0 % | 0.00 % | 100.0 % | 0.0 % |

## PoC-2: notas

| Voz | Vibrato | Mediana | Cambios de nota | Detectados | Omitidos | Espurios | Notas < 150 ms detectadas | Latencia mediana | Latencia p90 |
|---|---|---|---|---|---|---|---|---|---|
| Bajo | 40 c | 25 ms | 23 | 100.0 % | 0 | 0 | 6/6 | 48 ms | 52 ms |
| Bajo | 80 c | 25 ms | 23 | 100.0 % | 0 | 0 | 6/6 | 45 ms | 52 ms |
| Tenor | 40 c | 25 ms | 21 | 100.0 % | 0 | 0 | 3/3 | 38 ms | 48 ms |
| Tenor | 80 c | 25 ms | 21 | 100.0 % | 0 | 0 | 3/3 | 38 ms | 48 ms |
| Alto | 40 c | 25 ms | 26 | 100.0 % | 0 | 0 | 2/2 | 32 ms | 45 ms |
| Alto | 80 c | 25 ms | 26 | 100.0 % | 0 | 0 | 2/2 | 32 ms | 48 ms |
| Soprano | 40 c | 25 ms | 24 | 100.0 % | 0 | 0 | 1/1 | 32 ms | 48 ms |
| Soprano | 80 c | 25 ms | 24 | 100.0 % | 0 | 0 | 1/1 | 32 ms | 48 ms |
| Bajo | 40 c | 20 ms | 23 | 100.0 % | 0 | 4 | 6/6 | 45 ms | 52 ms |
| Bajo | 80 c | 20 ms | 23 | 100.0 % | 0 | 3 | 6/6 | 42 ms | 52 ms |
| Tenor | 40 c | 20 ms | 21 | 100.0 % | 0 | 2 | 3/3 | 30 ms | 45 ms |
| Tenor | 80 c | 20 ms | 21 | 100.0 % | 0 | 2 | 3/3 | 30 ms | 45 ms |
| Alto | 40 c | 20 ms | 26 | 100.0 % | 0 | 2 | 2/2 | 28 ms | 40 ms |
| Alto | 80 c | 20 ms | 26 | 100.0 % | 0 | 2 | 2/2 | 28 ms | 40 ms |
| Soprano | 40 c | 20 ms | 24 | 100.0 % | 0 | 2 | 1/1 | 25 ms | 45 ms |
| Soprano | 80 c | 20 ms | 24 | 100.0 % | 0 | 3 | 1/1 | 28 ms | 45 ms |

## PoC-3: PSOLA LIVE (1 análisis → 4 voces)

### Latencia

| Registro | Elección de marca | Latencia algorítmica | Contenido +4 | +7 | +12 | -5 |
|---|---|---|---|---|---|---|
| Grave | Causal | 0.08 ms | 4.2 ms | 5.7 ms | 2.6 ms | 8.5 ms |
| Grave | Nearest | 7.02 ms | 4.2 ms | 5.6 ms | 7.2 ms | 8.4 ms |
| Media | Causal | 0.08 ms | 2.3 ms | 4.3 ms | 2.6 ms | 3.5 ms |
| Media | Nearest | 4.71 ms | 6.9 ms | 4.7 ms | 2.6 ms | 4.0 ms |
| Aguda | Causal | 0.08 ms | 0.3 ms | 1.4 ms | 0.4 ms | 3.0 ms |
| Aguda | Nearest | 3.21 ms | 2.5 ms | 3.4 ms | 3.0 ms | 1.1 ms |

### Calidad (registro natural)

Afinación medida en la salida con un detector de referencia de ventana larga. LSD: distancia espectral (dB) entre envolventes cepstrales de entrada y salida, 200-4000 Hz; "remuestreo" es la referencia que desplaza los formantes.

| Voz | Marca | Intervalo | Error mediano | ≤ 20 cents | > 50 cents | Nivel | LSD PSOLA | LSD remuestreo | Tramas / segmentos | Tramas > C6 (excluidas) |
|---|---|---|---|---|---|---|---|---|---|---|
| Bajo | Nearest | +2 | 1.2 c | 100.0 % | 0.0 % | -0.1 dB | 2.25 dB | 4.77 dB | 3331 / 19 | 0 |
| Bajo | Nearest | +4 | 1.2 c | 100.0 % | 0.0 % | -0.2 dB | 2.44 dB | 6.58 dB | 3331 / 19 | 0 |
| Bajo | Nearest | +7 | 1.4 c | 92.3 % | 7.7 % | -0.6 dB | 2.14 dB | 9.00 dB | 3331 / 19 | 0 |
| Bajo | Nearest | +12 | 1.3 c | 95.3 % | 4.7 % | +0.5 dB | 1.40 dB | 11.03 dB | 3331 / 19 | 0 |
| Bajo | Nearest | -3 | 1.1 c | 100.0 % | 0.0 % | +0.0 dB | 3.06 dB | 5.49 dB | 3331 / 19 | 0 |
| Bajo | Nearest | -5 | 1.2 c | 100.0 % | 0.0 % | -0.0 dB | 3.28 dB | 6.74 dB | 3331 / 19 | 0 |
| Bajo | Nearest | -7 | 1.1 c | 100.0 % | 0.0 % | +0.0 dB | 3.64 dB | 8.02 dB | 3331 / 19 | 0 |
| Bajo | Nearest | -12 | 1.5 c | 100.0 % | 0.0 % | +0.0 dB | 4.16 dB | 9.74 dB | 3331 / 19 | 0 |
| Tenor | Nearest | +2 | 0.7 c | 100.0 % | 0.0 % | +0.8 dB | 2.56 dB | 3.24 dB | 3660 / 12 | 0 |
| Tenor | Nearest | +4 | 1.3 c | 97.8 % | 2.2 % | -1.1 dB | 2.40 dB | 4.96 dB | 3660 / 9 | 0 |
| Tenor | Nearest | +7 | 1.3 c | 100.0 % | 0.0 % | -2.1 dB | 1.89 dB | 7.28 dB | 3660 / 6 | 0 |
| Tenor | Nearest | +12 | 0.8 c | 99.6 % | 0.4 % | +0.7 dB | 0.97 dB | 11.13 dB | 3660 / 1 | 0 |
| Tenor | Nearest | -3 | 0.6 c | 100.0 % | 0.0 % | -0.2 dB | 3.19 dB | 4.02 dB | 3660 / 14 | 0 |
| Tenor | Nearest | -5 | 0.5 c | 100.0 % | 0.0 % | -0.1 dB | 3.44 dB | 5.10 dB | 3660 / 14 | 0 |
| Tenor | Nearest | -7 | 0.6 c | 100.0 % | 0.0 % | -0.1 dB | 3.69 dB | 6.10 dB | 3660 / 14 | 0 |
| Tenor | Nearest | -12 | 0.7 c | 100.0 % | 0.0 % | -0.0 dB | 3.93 dB | 7.23 dB | 3660 / 14 | 0 |
| Tenor | Causal | +2 | 1.7 c | 100.0 % | 0.0 % | +0.8 dB | 2.44 dB | 3.24 dB | 3660 / 12 | 0 |
| Tenor | Causal | +4 | 2.0 c | 97.8 % | 2.2 % | -1.1 dB | 2.37 dB | 4.96 dB | 3660 / 9 | 0 |
| Tenor | Causal | +7 | 1.3 c | 99.5 % | 0.0 % | -2.1 dB | 1.77 dB | 7.28 dB | 3660 / 6 | 0 |
| Tenor | Causal | +12 | 0.8 c | 99.6 % | 0.4 % | +0.7 dB | 1.02 dB | 11.13 dB | 3660 / 1 | 0 |
| Tenor | Causal | -3 | 0.9 c | 100.0 % | 0.0 % | -0.2 dB | 3.42 dB | 4.02 dB | 3660 / 14 | 0 |
| Tenor | Causal | -5 | 1.4 c | 100.0 % | 0.0 % | -0.1 dB | 3.58 dB | 5.10 dB | 3660 / 14 | 0 |
| Tenor | Causal | -7 | 1.3 c | 100.0 % | 0.0 % | -0.1 dB | 3.72 dB | 6.10 dB | 3660 / 14 | 0 |
| Tenor | Causal | -12 | 1.7 c | 100.0 % | 0.0 % | -0.1 dB | 4.09 dB | 7.23 dB | 3660 / 14 | 0 |
| Alto | Nearest | +2 | 0.4 c | 100.0 % | 0.0 % | +1.0 dB | 2.07 dB | 2.53 dB | 3194 / 10 | 0 |
| Alto | Nearest | +4 | 0.8 c | 100.0 % | 0.0 % | -0.2 dB | 1.75 dB | 3.86 dB | 3194 / 5 | 0 |
| Alto | Nearest | +7 | 0.9 c | 99.9 % | 0.0 % | -2.1 dB | 0.00 dB | 0.00 dB | 3194 / 0 | 0 |
| Alto | Nearest | +12 | 0.9 c | 99.1 % | 0.9 % | -1.1 dB | 0.00 dB | 0.00 dB | 2672 / 0 | 522 |
| Alto | Nearest | -3 | 0.4 c | 100.0 % | 0.0 % | +0.0 dB | 2.69 dB | 3.28 dB | 3194 / 14 | 0 |
| Alto | Nearest | -5 | 0.4 c | 100.0 % | 0.0 % | -0.0 dB | 3.07 dB | 4.15 dB | 3194 / 14 | 0 |
| Alto | Nearest | -7 | 0.4 c | 100.0 % | 0.0 % | +0.0 dB | 3.44 dB | 5.03 dB | 3194 / 14 | 0 |
| Alto | Nearest | -12 | 0.5 c | 100.0 % | 0.0 % | +0.0 dB | 3.93 dB | 6.05 dB | 3194 / 14 | 0 |
| Soprano | Nearest | +2 | 0.3 c | 100.0 % | 0.0 % | +1.2 dB | 1.82 dB | 3.04 dB | 2680 / 2 | 670 |
| Soprano | Nearest | +4 | 0.6 c | 100.0 % | 0.0 % | +0.2 dB | 2.09 dB | 6.01 dB | 1957 / 1 | 1393 |
| Soprano | Nearest | +7 | 1.0 c | 100.0 % | 0.0 % | -2.7 dB | 0.00 dB | 0.00 dB | 987 / 0 | 2363 |
| Soprano | Nearest | +12 | 0.8 c | 100.0 % | 0.0 % | -4.2 dB | 0.00 dB | 0.00 dB | 897 / 0 | 2453 |
| Soprano | Nearest | -3 | 0.6 c | 100.0 % | 0.0 % | +0.1 dB | 2.71 dB | 2.99 dB | 3350 / 3 | 0 |
| Soprano | Nearest | -5 | 0.3 c | 100.0 % | 0.0 % | -0.1 dB | 3.26 dB | 3.66 dB | 3350 / 3 | 0 |
| Soprano | Nearest | -7 | 0.3 c | 100.0 % | 0.0 % | -0.1 dB | 3.66 dB | 4.33 dB | 3350 / 3 | 0 |
| Soprano | Nearest | -12 | 0.3 c | 100.0 % | 0.0 % | -0.0 dB | 4.27 dB | 5.37 dB | 3350 / 3 | 0 |

### CPU (bajo, registro Grave, 4 voces +4 +7 +12 -12, 5 pasadas de la frase)

- Análisis + 4 voces: **2.56 %** de un núcleo (mejor de 3).
- Reservas de memoria dentro de process() en todas las pasadas de PSOLA de este programa: **0**.
- Solo el detector: 46.9 µs por trama de 2,5 ms = 1.88 % de un núcleo.

WAV de escucha en `poc_audio/` (por voz: original, +2, +4, +7, +12, -5, -12, acorde).
