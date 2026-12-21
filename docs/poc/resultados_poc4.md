# PoC-4: resultados completos (21-12-2026)

Generado con `VcPocReal <manifiesto> <etiqueta> poc_audio hq`. Error de afinación medido con el detector de referencia (registro Grave, ventana larga) sobre la salida alineada; LSD = distancia espectral de envolvente frente a la entrada (cepstral y LPC); "LSD LPC remuestreo" es la referencia de no conservar formantes. Claridad = pico NSDF medio de la salida.

## VcPocReal: Vocadito

40 pistas, 13.6 min. Registro natural (percentil 5 de la F0 anotada): Grave 9, Media 7, Aguda 24.

### PoC-4: shifter STUDIO frente a PSOLA (registro natural)

Suelo del medidor (entrada sin desplazar): error mediano 2.2 c, ≤ 20 c 94.0 %, > 50 c 1.8 %, claridad 0.962.

| Método | Intervalo | Error mediano | ≤ 20 c | > 50 c | Nivel | LSD cepstral | LSD LPC | LSD LPC remuestreo | Claridad (armonicidad) | > 50 c: 8ª abajo / 8ª arriba / sin F0 |
|---|---|---|---|---|---|---|---|---|---|---|
| PSOLA (Nearest) | -3 | 2.5 c | 91.3 % | 4.0 % | -0.3 dB | 2.17 dB | 1.11 dB | 4.35 dB | 0.943 | 844 / 210 / 4992 |
| PSOLA (Nearest) | +4 | 2.9 c | 89.7 % | 4.4 % | -0.8 dB | 1.74 dB | 1.80 dB | 5.34 dB | 0.951 | 515 / 330 / 4287 |
| PSOLA (Nearest) | -5 | 2.7 c | 90.7 % | 4.6 % | -0.2 dB | 2.27 dB | 0.98 dB | 5.77 dB | 0.935 | 569 / 215 / 6436 |
| PSOLA (Nearest) | +7 | 3.1 c | 87.3 % | 6.6 % | -1.1 dB | 1.57 dB | 2.27 dB | 7.21 dB | 0.944 | 367 / 2225 / 5101 |
| PSOLA (Nearest) | -7 | 2.8 c | 90.1 % | 5.2 % | -0.2 dB | 2.31 dB | 0.81 dB | 6.82 dB | 0.928 | 626 / 218 / 7635 |
| PSOLA (Nearest) | +9 | 3.1 c | 86.6 % | 7.1 % | -1.5 dB | 1.48 dB | 2.37 dB | 8.07 dB | 0.937 | 2669 / 263 / 6391 |
| PSOLA (Nearest) | +12 | 3.6 c | 81.0 % | 13.5 % | +0.1 dB | 0.99 dB | 2.65 dB | 8.67 dB | 0.942 | 17447 / 360 / 4374 |
| PSOLA (Nearest) | -12 | 3.1 c | 89.5 % | 5.3 % | -0.1 dB | 2.69 dB | 0.81 dB | 7.96 dB | 0.919 | 288 / 609 / 8103 |
| Signalsmith sin formantes | -3 | 2.6 c | 94.3 % | 1.6 % | -0.1 dB | 7.22 dB | 4.48 dB | 4.35 dB | 0.963 | 970 / 348 / 784 |
| Signalsmith sin formantes | +4 | 1.9 c | 94.2 % | 1.7 % | -0.1 dB | 7.42 dB | 5.37 dB | 5.34 dB | 0.967 | 1064 / 307 / 652 |
| Signalsmith sin formantes | -5 | 2.9 c | 94.1 % | 1.7 % | -0.1 dB | 8.58 dB | 5.80 dB | 5.77 dB | 0.962 | 972 / 398 / 825 |
| Signalsmith sin formantes | +7 | 1.8 c | 93.8 % | 1.9 % | -0.2 dB | 8.74 dB | 7.23 dB | 7.21 dB | 0.968 | 1197 / 316 / 699 |
| Signalsmith sin formantes | -7 | 3.2 c | 93.7 % | 1.7 % | -0.1 dB | 9.69 dB | 6.83 dB | 6.82 dB | 0.962 | 906 / 414 / 811 |
| Signalsmith sin formantes | +9 | 1.8 c | 93.5 % | 2.0 % | -0.2 dB | 9.13 dB | 8.06 dB | 8.07 dB | 0.968 | 1159 / 320 / 692 |
| Signalsmith sin formantes | +12 | 1.8 c | 93.1 % | 2.1 % | -0.3 dB | 9.95 dB | 8.64 dB | 8.66 dB | 0.969 | 1180 / 315 / 748 |
| Signalsmith sin formantes | -12 | 4.1 c | 92.0 % | 2.1 % | -0.2 dB | 10.62 dB | 8.00 dB | 7.96 dB | 0.960 | 764 / 445 / 1103 |
| Signalsmith + formantes | -3 | 2.9 c | 91.2 % | 4.9 % | -1.6 dB | 3.87 dB | 1.95 dB | 4.35 dB | 0.939 | 3871 / 26 / 2746 |
| Signalsmith + formantes | +4 | 2.7 c | 90.9 % | 5.6 % | -3.5 dB | 4.26 dB | 2.20 dB | 5.34 dB | 0.956 | 4951 / 92 / 1857 |
| Signalsmith + formantes | -5 | 3.2 c | 90.4 % | 5.2 % | -1.2 dB | 4.39 dB | 2.16 dB | 5.77 dB | 0.930 | 3024 / 22 / 3615 |
| Signalsmith + formantes | +7 | 3.0 c | 89.8 % | 6.2 % | -4.8 dB | 5.07 dB | 2.71 dB | 7.21 dB | 0.962 | 3826 / 901 / 1637 |
| Signalsmith + formantes | -7 | 3.6 c | 89.1 % | 6.2 % | -0.5 dB | 4.80 dB | 2.35 dB | 6.82 dB | 0.921 | 2926 / 14 / 4293 |
| Signalsmith + formantes | +9 | 3.3 c | 88.8 % | 6.7 % | -6.2 dB | 5.47 dB | 2.89 dB | 8.07 dB | 0.962 | 5295 / 78 / 1951 |
| Signalsmith + formantes | +12 | 3.4 c | 87.4 % | 7.5 % | -5.4 dB | 5.62 dB | 3.26 dB | 8.66 dB | 0.973 | 6998 / 60 / 1482 |
| Signalsmith + formantes | -12 | 5.1 c | 84.0 % | 9.6 % | +1.0 dB | 5.17 dB | 2.62 dB | 7.96 dB | 0.878 | 1705 / 4813 / 9997 |
| Signalsmith + formantes guiados por F0 | -3 | 2.7 c | 93.9 % | 2.2 % | -1.2 dB | 4.08 dB | 2.03 dB | 4.35 dB | 0.949 | 1682 / 15 / 1531 |
| Signalsmith + formantes guiados por F0 | +4 | 2.5 c | 93.7 % | 2.9 % | -3.1 dB | 4.42 dB | 2.22 dB | 5.34 dB | 0.966 | 3190 / 73 / 783 |
| Signalsmith + formantes guiados por F0 | -5 | 3.0 c | 93.0 % | 2.6 % | -0.9 dB | 4.65 dB | 2.28 dB | 5.77 dB | 0.939 | 1587 / 3 / 2338 |
| Signalsmith + formantes guiados por F0 | +7 | 2.7 c | 92.4 % | 3.5 % | -4.4 dB | 5.29 dB | 2.78 dB | 7.21 dB | 0.970 | 3394 / 66 / 736 |
| Signalsmith + formantes guiados por F0 | -7 | 3.3 c | 91.9 % | 3.3 % | -0.4 dB | 5.09 dB | 2.47 dB | 6.82 dB | 0.927 | 1443 / 7 / 3466 |
| Signalsmith + formantes guiados por F0 | +9 | 3.0 c | 91.2 % | 4.5 % | -5.6 dB | 5.75 dB | 2.97 dB | 8.07 dB | 0.971 | 4212 / 83 / 1059 |
| Signalsmith + formantes guiados por F0 | +12 | 3.3 c | 88.8 % | 6.1 % | -5.3 dB | 5.94 dB | 3.51 dB | 8.66 dB | 0.975 | 5041 / 99 / 1403 |
| Signalsmith + formantes guiados por F0 | -12 | 4.8 c | 86.9 % | 6.5 % | +1.1 dB | 5.48 dB | 2.85 dB | 7.96 dB | 0.883 | 1276 / 37 / 9198 |
| Signalsmith + formantes guiados + nivel | -3 | 2.7 c | 93.9 % | 2.2 % | -0.1 dB | 4.08 dB | 2.03 dB | 4.35 dB | 0.949 | 1685 / 15 / 1496 |
| Signalsmith + formantes guiados + nivel | +4 | 2.5 c | 93.7 % | 2.8 % | -0.1 dB | 4.42 dB | 2.22 dB | 5.34 dB | 0.966 | 3202 / 74 / 696 |
| Signalsmith + formantes guiados + nivel | -5 | 3.0 c | 93.0 % | 2.6 % | -0.0 dB | 4.65 dB | 2.28 dB | 5.77 dB | 0.939 | 1592 / 3 / 2336 |
| Signalsmith + formantes guiados + nivel | +7 | 2.7 c | 92.5 % | 3.4 % | -0.0 dB | 5.29 dB | 2.78 dB | 7.21 dB | 0.970 | 3411 / 68 / 479 |
| Signalsmith + formantes guiados + nivel | -7 | 3.3 c | 91.9 % | 3.3 % | +0.0 dB | 5.09 dB | 2.47 dB | 6.82 dB | 0.927 | 1449 / 7 / 3484 |
| Signalsmith + formantes guiados + nivel | +9 | 3.0 c | 91.4 % | 4.2 % | -0.2 dB | 5.75 dB | 2.97 dB | 8.07 dB | 0.970 | 4204 / 83 / 494 |
| Signalsmith + formantes guiados + nivel | +12 | 3.3 c | 89.2 % | 5.6 % | -0.4 dB | 5.94 dB | 3.51 dB | 8.66 dB | 0.975 | 5044 / 99 / 561 |
| Signalsmith + formantes guiados + nivel | -12 | 4.8 c | 86.8 % | 6.6 % | +0.1 dB | 5.48 dB | 2.85 dB | 7.96 dB | 0.883 | 1276 / 37 / 9312 |
| Signalsmith corto (80 ms) + guiados + nivel | -3 | 3.0 c | 93.8 % | 2.2 % | -0.0 dB | 3.97 dB | 1.83 dB | 4.35 dB | 0.950 | 1556 / 50 / 1620 |
| Signalsmith corto (80 ms) + guiados + nivel | +4 | 3.4 c | 93.7 % | 2.7 % | -0.1 dB | 4.28 dB | 2.08 dB | 5.34 dB | 0.966 | 3081 / 83 / 702 |
| Signalsmith corto (80 ms) + guiados + nivel | -5 | 3.1 c | 93.1 % | 2.5 % | -0.0 dB | 4.58 dB | 2.13 dB | 5.77 dB | 0.939 | 1326 / 4 / 2357 |
| Signalsmith corto (80 ms) + guiados + nivel | +7 | 3.7 c | 92.8 % | 3.1 % | -0.0 dB | 5.27 dB | 2.63 dB | 7.21 dB | 0.970 | 3091 / 34 / 440 |
| Signalsmith corto (80 ms) + guiados + nivel | -7 | 3.4 c | 92.0 % | 3.3 % | +0.0 dB | 4.92 dB | 2.26 dB | 6.82 dB | 0.927 | 1165 / 4 / 3760 |
| Signalsmith corto (80 ms) + guiados + nivel | +9 | 3.9 c | 91.6 % | 3.7 % | -0.1 dB | 5.73 dB | 2.81 dB | 8.07 dB | 0.971 | 3659 / 64 / 414 |
| Signalsmith corto (80 ms) + guiados + nivel | +12 | 4.1 c | 89.9 % | 4.8 % | -0.3 dB | 5.96 dB | 3.38 dB | 8.66 dB | 0.975 | 4036 / 181 / 368 |
| Signalsmith corto (80 ms) + guiados + nivel | -12 | 4.8 c | 86.3 % | 7.1 % | +0.1 dB | 5.25 dB | 2.70 dB | 7.96 dB | 0.876 | 800 / 45 / 10827 |
| Signalsmith barato + guiados + nivel | -3 | 3.2 c | 93.5 % | 2.4 % | -0.1 dB | 3.98 dB | 2.05 dB | 4.35 dB | 0.944 | 1719 / 20 / 1789 |
| Signalsmith barato + guiados + nivel | +4 | 3.0 c | 93.5 % | 2.8 % | -0.1 dB | 4.08 dB | 2.30 dB | 5.34 dB | 0.962 | 3239 / 63 / 793 |
| Signalsmith barato + guiados + nivel | -5 | 3.4 c | 92.6 % | 2.9 % | -0.0 dB | 4.56 dB | 2.31 dB | 5.77 dB | 0.932 | 1618 / 7 / 2652 |
| Signalsmith barato + guiados + nivel | +7 | 3.3 c | 92.4 % | 3.5 % | -0.1 dB | 4.65 dB | 2.80 dB | 7.21 dB | 0.966 | 3587 / 76 / 521 |
| Signalsmith barato + guiados + nivel | -7 | 3.7 c | 91.3 % | 3.8 % | -0.0 dB | 4.89 dB | 2.46 dB | 6.82 dB | 0.918 | 1605 / 2 / 4187 |
| Signalsmith barato + guiados + nivel | +9 | 3.6 c | 90.9 % | 4.6 % | -0.2 dB | 4.73 dB | 2.94 dB | 8.07 dB | 0.967 | 5006 / 21 / 564 |
| Signalsmith barato + guiados + nivel | +12 | 3.9 c | 88.8 % | 5.8 % | -0.4 dB | 4.77 dB | 3.50 dB | 8.66 dB | 0.972 | 5841 / 83 / 589 |
| Signalsmith barato + guiados + nivel | -12 | 5.0 c | 85.7 % | 7.9 % | +0.1 dB | 5.23 dB | 2.84 dB | 7.96 dB | 0.865 | 1512 / 66 / 11864 |

| Método | Latencia declarada | Latencia medida | CPU 4 voces (% de un núcleo) |
|---|---|---|---|
| PSOLA (Nearest) | 208 muestras (4.7 ms) | 219 muestras (5.0 ms) | 2.4 % |
| Signalsmith sin formantes | 5292 muestras (120.0 ms) | 5292 muestras (120.0 ms) | 5.3 % |
| Signalsmith + formantes | 5292 muestras (120.0 ms) | 5292 muestras (120.0 ms) | 6.2 % |
| Signalsmith + formantes guiados por F0 | 5292 muestras (120.0 ms) | 5292 muestras (120.0 ms) | 6.1 % |
| Signalsmith + formantes guiados + nivel | 5292 muestras (120.0 ms) | 5292 muestras (120.0 ms) | 6.2 % |
| Signalsmith corto (80 ms) + guiados + nivel | 3528 muestras (80.0 ms) | 3528 muestras (80.0 ms) | 6.2 % |
| Signalsmith barato + guiados + nivel | 6174 muestras (140.0 ms) | 6174 muestras (140.0 ms) | 4.8 % |

Escucha (grave, F0 mediana 119 Hz): `poc_audio/PoC4_Vocadito_grave_vocadito_4.wav`
Escucha (media, F0 mediana 227 Hz): `poc_audio/PoC4_Vocadito_media_vocadito_24.wav`
Escucha (aguda, F0 mediana 349 Hz): `poc_audio/PoC4_Vocadito_aguda_vocadito_2.wav`
Orden: original; y para +7, +12, -7 y -12: PSOLA y luego Signalsmith con formantes guiados y nivel (10 s cada uno).

## VcPocReal: Dagstuhl_DYN

8 pistas, 18.8 min. Registro natural (percentil 5 de la F0 anotada): Grave 2, Media 1, Aguda 5.

### PoC-4: shifter STUDIO frente a PSOLA (registro natural)

Suelo del medidor (entrada sin desplazar): error mediano 1.1 c, ≤ 20 c 96.2 %, > 50 c 2.1 %, claridad 0.978.

| Método | Intervalo | Error mediano | ≤ 20 c | > 50 c | Nivel | LSD cepstral | LSD LPC | LSD LPC remuestreo | Claridad (armonicidad) | > 50 c: 8ª abajo / 8ª arriba / sin F0 |
|---|---|---|---|---|---|---|---|---|---|---|
| PSOLA (Nearest) | -3 | 1.2 c | 95.6 % | 2.6 % | -0.2 dB | 2.32 dB | 0.92 dB | 4.88 dB | 0.972 | 2075 / 0 / 2058 |
| PSOLA (Nearest) | +4 | 1.3 c | 95.5 % | 2.5 % | -0.8 dB | 1.92 dB | 1.81 dB | 5.15 dB | 0.975 | 893 / 0 / 1603 |
| PSOLA (Nearest) | -5 | 1.2 c | 95.6 % | 2.8 % | -0.1 dB | 2.10 dB | 0.83 dB | 6.73 dB | 0.969 | 1529 / 0 / 2724 |
| PSOLA (Nearest) | +7 | 1.3 c | 94.3 % | 3.6 % | -1.6 dB | 1.31 dB | 2.71 dB | 7.33 dB | 0.966 | 858 / 559 / 2537 |
| PSOLA (Nearest) | -7 | 1.2 c | 95.6 % | 2.7 % | -0.1 dB | 2.12 dB | 0.58 dB | 7.87 dB | 0.968 | 2001 / 0 / 2961 |
| PSOLA (Nearest) | +9 | 1.4 c | 93.6 % | 4.5 % | -1.5 dB | 1.42 dB | 2.37 dB | 8.23 dB | 0.961 | 2865 / 0 / 4134 |
| PSOLA (Nearest) | +12 | 1.6 c | 90.1 % | 8.2 % | +0.3 dB | 0.62 dB | 2.97 dB | 8.78 dB | 0.960 | 10739 / 0 / 3204 |
| PSOLA (Nearest) | -12 | 1.4 c | 95.9 % | 2.3 % | -0.1 dB | 2.32 dB | 0.59 dB | 8.13 dB | 0.967 | 1439 / 963 / 2548 |
| Signalsmith sin formantes | -3 | 1.7 c | 96.3 % | 2.0 % | -0.1 dB | 7.64 dB | 4.96 dB | 4.88 dB | 0.979 | 2673 / 0 / 425 |
| Signalsmith sin formantes | +4 | 1.4 c | 96.2 % | 2.1 % | -0.1 dB | 7.60 dB | 5.17 dB | 5.15 dB | 0.979 | 2675 / 0 / 336 |
| Signalsmith sin formantes | -5 | 1.8 c | 96.2 % | 2.0 % | -0.1 dB | 9.82 dB | 6.79 dB | 6.73 dB | 0.980 | 2565 / 0 / 423 |
| Signalsmith sin formantes | +7 | 1.3 c | 96.1 % | 2.2 % | -0.2 dB | 9.01 dB | 7.37 dB | 7.33 dB | 0.978 | 2835 / 0 / 316 |
| Signalsmith sin formantes | -7 | 2.0 c | 96.2 % | 2.0 % | -0.1 dB | 11.79 dB | 8.19 dB | 7.87 dB | 0.981 | 2704 / 0 / 419 |
| Signalsmith sin formantes | +9 | 1.3 c | 96.1 % | 2.1 % | -0.2 dB | 9.76 dB | 8.37 dB | 8.23 dB | 0.977 | 2654 / 0 / 282 |
| Signalsmith sin formantes | +12 | 1.4 c | 96.0 % | 2.3 % | -0.2 dB | 10.52 dB | 8.88 dB | 8.78 dB | 0.976 | 2742 / 0 / 285 |
| Signalsmith sin formantes | -12 | 2.5 c | 95.9 % | 1.9 % | -0.1 dB | 11.94 dB | 8.44 dB | 8.13 dB | 0.981 | 2414 / 0 / 533 |
| Signalsmith + formantes | -3 | 2.0 c | 87.1 % | 11.2 % | -2.1 dB | 3.44 dB | 1.81 dB | 4.88 dB | 0.957 | 12044 / 0 / 1552 |
| Signalsmith + formantes | +4 | 2.3 c | 85.7 % | 12.8 % | -4.0 dB | 3.69 dB | 1.70 dB | 5.15 dB | 0.963 | 11461 / 0 / 1522 |
| Signalsmith + formantes | -5 | 2.0 c | 86.0 % | 12.3 % | -1.7 dB | 4.01 dB | 2.32 dB | 6.73 dB | 0.951 | 13746 / 0 / 2047 |
| Signalsmith + formantes | +7 | 2.5 c | 84.8 % | 13.6 % | -5.0 dB | 4.47 dB | 2.57 dB | 7.33 dB | 0.962 | 7101 / 795 / 1682 |
| Signalsmith + formantes | -7 | 2.1 c | 87.2 % | 10.9 % | -0.7 dB | 4.32 dB | 2.32 dB | 7.87 dB | 0.953 | 12683 / 0 / 1651 |
| Signalsmith + formantes | +9 | 2.8 c | 86.2 % | 11.9 % | -6.2 dB | 4.88 dB | 2.62 dB | 8.23 dB | 0.964 | 6746 / 0 / 1858 |
| Signalsmith + formantes | +12 | 2.5 c | 92.1 % | 6.2 % | -4.6 dB | 5.65 dB | 2.89 dB | 8.78 dB | 0.978 | 9267 / 0 / 1010 |
| Signalsmith + formantes | -12 | 3.0 c | 88.1 % | 9.4 % | +0.8 dB | 4.49 dB | 2.12 dB | 8.13 dB | 0.934 | 8500 / 14018 / 2050 |
| Signalsmith + formantes guiados por F0 | -3 | 1.7 c | 94.3 % | 4.0 % | -1.4 dB | 3.64 dB | 1.82 dB | 4.88 dB | 0.968 | 5513 / 0 / 595 |
| Signalsmith + formantes guiados por F0 | +4 | 2.0 c | 93.5 % | 4.9 % | -3.2 dB | 4.03 dB | 1.86 dB | 5.15 dB | 0.974 | 6157 / 0 / 454 |
| Signalsmith + formantes guiados por F0 | -5 | 1.7 c | 92.9 % | 5.3 % | -1.3 dB | 4.39 dB | 2.34 dB | 6.73 dB | 0.963 | 8125 / 0 / 711 |
| Signalsmith + formantes guiados por F0 | +7 | 2.2 c | 92.4 % | 5.9 % | -4.3 dB | 4.74 dB | 2.69 dB | 7.33 dB | 0.974 | 5760 / 0 / 539 |
| Signalsmith + formantes guiados por F0 | -7 | 1.9 c | 93.1 % | 5.0 % | -0.7 dB | 4.68 dB | 2.39 dB | 7.87 dB | 0.958 | 8409 / 0 / 858 |
| Signalsmith + formantes guiados por F0 | +9 | 2.5 c | 92.6 % | 5.6 % | -5.1 dB | 5.37 dB | 2.65 dB | 8.23 dB | 0.976 | 4940 / 0 / 671 |
| Signalsmith + formantes guiados por F0 | +12 | 2.5 c | 94.1 % | 4.2 % | -4.4 dB | 6.27 dB | 3.04 dB | 8.78 dB | 0.980 | 4528 / 0 / 828 |
| Signalsmith + formantes guiados por F0 | -12 | 2.6 c | 93.6 % | 3.9 % | +0.8 dB | 4.93 dB | 2.45 dB | 8.13 dB | 0.940 | 6223 / 0 / 1699 |
| Signalsmith + formantes guiados + nivel | -3 | 1.7 c | 94.3 % | 4.0 % | -0.0 dB | 3.64 dB | 1.82 dB | 4.88 dB | 0.968 | 5514 / 0 / 592 |
| Signalsmith + formantes guiados + nivel | +4 | 2.0 c | 93.5 % | 4.9 % | -0.0 dB | 4.03 dB | 1.86 dB | 5.15 dB | 0.974 | 6159 / 0 / 457 |
| Signalsmith + formantes guiados + nivel | -5 | 1.7 c | 92.9 % | 5.3 % | -0.0 dB | 4.39 dB | 2.34 dB | 6.73 dB | 0.963 | 8119 / 0 / 713 |
| Signalsmith + formantes guiados + nivel | +7 | 2.2 c | 92.4 % | 5.9 % | -0.0 dB | 4.74 dB | 2.69 dB | 7.33 dB | 0.974 | 5758 / 0 / 528 |
| Signalsmith + formantes guiados + nivel | -7 | 1.9 c | 93.1 % | 5.0 % | +0.0 dB | 4.68 dB | 2.39 dB | 7.87 dB | 0.958 | 8401 / 0 / 859 |
| Signalsmith + formantes guiados + nivel | +9 | 2.5 c | 92.6 % | 5.7 % | -0.1 dB | 5.37 dB | 2.65 dB | 8.23 dB | 0.976 | 4942 / 0 / 676 |
| Signalsmith + formantes guiados + nivel | +12 | 2.5 c | 94.1 % | 4.2 % | -0.4 dB | 6.27 dB | 3.04 dB | 8.78 dB | 0.980 | 4525 / 0 / 828 |
| Signalsmith + formantes guiados + nivel | -12 | 2.6 c | 93.6 % | 3.9 % | +0.1 dB | 4.94 dB | 2.45 dB | 8.13 dB | 0.940 | 6235 / 0 / 1683 |
| Signalsmith corto (80 ms) + guiados + nivel | -3 | 2.0 c | 94.7 % | 3.5 % | -0.0 dB | 3.64 dB | 1.75 dB | 4.88 dB | 0.970 | 4910 / 0 / 562 |
| Signalsmith corto (80 ms) + guiados + nivel | +4 | 2.6 c | 94.0 % | 4.3 % | -0.0 dB | 3.87 dB | 1.82 dB | 5.15 dB | 0.975 | 5939 / 0 / 477 |
| Signalsmith corto (80 ms) + guiados + nivel | -5 | 1.8 c | 94.0 % | 4.2 % | -0.0 dB | 4.34 dB | 2.34 dB | 6.73 dB | 0.965 | 6696 / 0 / 642 |
| Signalsmith corto (80 ms) + guiados + nivel | +7 | 3.1 c | 93.2 % | 5.0 % | -0.0 dB | 4.88 dB | 2.53 dB | 7.33 dB | 0.975 | 5011 / 0 / 587 |
| Signalsmith corto (80 ms) + guiados + nivel | -7 | 1.9 c | 93.9 % | 4.2 % | +0.0 dB | 4.54 dB | 2.31 dB | 7.87 dB | 0.961 | 7462 / 0 / 814 |
| Signalsmith corto (80 ms) + guiados + nivel | +9 | 3.5 c | 93.3 % | 4.8 % | -0.1 dB | 5.76 dB | 2.64 dB | 8.23 dB | 0.977 | 4148 / 0 / 679 |
| Signalsmith corto (80 ms) + guiados + nivel | +12 | 3.2 c | 94.8 % | 3.2 % | -0.3 dB | 6.41 dB | 3.00 dB | 8.78 dB | 0.980 | 2099 / 0 / 837 |
| Signalsmith corto (80 ms) + guiados + nivel | -12 | 2.6 c | 93.8 % | 3.4 % | +0.1 dB | 4.92 dB | 2.42 dB | 8.13 dB | 0.937 | 5209 / 0 / 1923 |
| Signalsmith barato + guiados + nivel | -3 | 2.3 c | 94.1 % | 4.1 % | -0.0 dB | 3.74 dB | 1.67 dB | 4.88 dB | 0.965 | 5453 / 0 / 625 |
| Signalsmith barato + guiados + nivel | +4 | 2.5 c | 93.3 % | 5.1 % | -0.0 dB | 3.99 dB | 1.85 dB | 5.15 dB | 0.972 | 6421 / 0 / 482 |
| Signalsmith barato + guiados + nivel | -5 | 2.1 c | 92.8 % | 5.4 % | -0.0 dB | 4.45 dB | 1.96 dB | 6.73 dB | 0.957 | 8228 / 0 / 757 |
| Signalsmith barato + guiados + nivel | +7 | 2.9 c | 92.1 % | 6.1 % | -0.0 dB | 4.40 dB | 2.59 dB | 7.33 dB | 0.971 | 6032 / 0 / 634 |
| Signalsmith barato + guiados + nivel | -7 | 2.2 c | 92.7 % | 5.3 % | +0.0 dB | 4.52 dB | 1.92 dB | 7.87 dB | 0.951 | 8562 / 0 / 1030 |
| Signalsmith barato + guiados + nivel | +9 | 3.3 c | 92.1 % | 5.9 % | -0.2 dB | 4.79 dB | 2.66 dB | 8.23 dB | 0.972 | 5281 / 0 / 782 |
| Signalsmith barato + guiados + nivel | +12 | 3.0 c | 93.8 % | 4.4 % | -0.4 dB | 5.35 dB | 2.90 dB | 8.78 dB | 0.977 | 4838 / 0 / 908 |
| Signalsmith barato + guiados + nivel | -12 | 2.7 c | 92.8 % | 4.6 % | +0.1 dB | 4.65 dB | 2.26 dB | 8.13 dB | 0.926 | 7558 / 21 / 2513 |

| Método | Latencia declarada | Latencia medida | CPU 4 voces (% de un núcleo) |
|---|---|---|---|
| PSOLA (Nearest) | 73 muestras (3.3 ms) | 106 muestras (4.8 ms) | 0.7 % |
| Signalsmith sin formantes | 2646 muestras (120.0 ms) | 2646 muestras (120.0 ms) | 2.1 % |
| Signalsmith + formantes | 2646 muestras (120.0 ms) | 2646 muestras (120.0 ms) | 2.6 % |
| Signalsmith + formantes guiados por F0 | 2646 muestras (120.0 ms) | 2646 muestras (120.0 ms) | 2.5 % |
| Signalsmith + formantes guiados + nivel | 2646 muestras (120.0 ms) | 2646 muestras (120.0 ms) | 2.5 % |
| Signalsmith corto (80 ms) + guiados + nivel | 1764 muestras (80.0 ms) | 1764 muestras (80.0 ms) | 2.4 % |
| Signalsmith barato + guiados + nivel | 3087 muestras (140.0 ms) | 3087 muestras (140.0 ms) | 1.9 % |

Escucha (grave, F0 mediana 127 Hz): `poc_audio/PoC4_Dagstuhl_DYN_grave_QuartetB_Take04_B2.wav`
Escucha (media, F0 mediana 297 Hz): `poc_audio/PoC4_Dagstuhl_DYN_media_QuartetB_Take04_A2.wav`
Escucha (aguda, F0 mediana 373 Hz): `poc_audio/PoC4_Dagstuhl_DYN_aguda_QuartetA_Take04_S2.wav`
Orden: original; y para +7, +12, -7 y -12: PSOLA y luego Signalsmith con formantes guiados y nivel (10 s cada uno).

