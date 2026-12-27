# KI-018: ¿es la latencia lo que limita el sonido de LIVE?

Fecha: 27-12-2026. Banco: `VcPocReal <manifiesto> <etiqueta> poc_audio trio` (medidas) y `escucha3` (audios).

El usuario valora LIVE «Regular» con todos los intervalos. Se compara con versiones que usan más tiempo:

- **PSOLA con adelanto:** el mismo método; el análisis va por delante de la síntesis hasta sumar 15, 25 o 35 ms (`lookahead` en `prepare`, 0 en el plugin).
- **HQ con bloque corto:** Signalsmith con 30 y 45 ms, en vez de 80 ms.

Todas cantan las notas que decide el motor LIVE, con las consonantes al 25 %. «Nivel de las entradas»: primeros 40 ms de cada tramo sonoro, frente al resto del tramo.

## Vocadito (10 pistas, hasta 10 s de cada una)
| Variante | Latencia máx. | Intervalo | Error mediano | > 50 c | LSD LPC | Claridad | Nivel de las entradas (mediana) |
|---|---|---|---|---|---|---|---|
| LIVE | 7.0 ms | +4 | 4.3 c | 4.4 % | 1.35 dB | 0.952 | -2.7 dB |
| LIVE | 7.0 ms | +7 | 4.2 c | 5.3 % | 1.61 dB | 0.952 | -2.7 dB |
| LIVE | 7.0 ms | -5 | 2.4 c | 4.6 % | 0.99 dB | 0.934 | -2.7 dB |
| LIVE | 7.0 ms | -12 | 2.9 c | 5.2 % | 0.84 dB | 0.917 | -2.7 dB |
| PSOLA 15 ms | 15.0 ms | +4 | 3.9 c | 3.0 % | 1.40 dB | 0.963 | -1.6 dB |
| PSOLA 15 ms | 15.0 ms | +7 | 3.7 c | 3.2 % | 1.65 dB | 0.964 | -1.6 dB |
| PSOLA 15 ms | 15.0 ms | -5 | 2.4 c | 3.3 % | 1.05 dB | 0.943 | -1.6 dB |
| PSOLA 15 ms | 15.0 ms | -12 | 2.9 c | 4.5 % | 0.82 dB | 0.923 | -1.6 dB |
| PSOLA 25 ms | 25.0 ms | +4 | 3.7 c | 2.6 % | 1.38 dB | 0.964 | -1.0 dB |
| PSOLA 25 ms | 25.0 ms | +7 | 3.6 c | 2.9 % | 1.61 dB | 0.966 | -1.0 dB |
| PSOLA 25 ms | 25.0 ms | -5 | 2.4 c | 2.7 % | 1.07 dB | 0.945 | -1.0 dB |
| PSOLA 25 ms | 25.0 ms | -12 | 3.0 c | 4.6 % | 0.88 dB | 0.922 | -1.0 dB |
| PSOLA 35 ms | 35.0 ms | +4 | 3.7 c | 2.4 % | 1.35 dB | 0.961 | -0.9 dB |
| PSOLA 35 ms | 35.0 ms | +7 | 3.5 c | 2.9 % | 1.58 dB | 0.962 | -0.9 dB |
| PSOLA 35 ms | 35.0 ms | -5 | 2.3 c | 2.6 % | 1.12 dB | 0.944 | -0.9 dB |
| PSOLA 35 ms | 35.0 ms | -12 | 3.3 c | 4.7 % | 0.92 dB | 0.920 | -0.9 dB |
| HQ 30 ms | 30.0 ms | +4 | 11.3 c | 19.4 % | 2.19 dB | 0.912 | -0.5 dB |
| HQ 30 ms | 30.0 ms | +7 | 12.5 c | 14.1 % | 2.32 dB | 0.921 | -0.5 dB |
| HQ 30 ms | 30.0 ms | -5 | 12.7 c | 31.6 % | 2.14 dB | 0.837 | -0.5 dB |
| HQ 30 ms | 30.0 ms | -12 | 7.2 c | 13.5 % | 2.69 dB | 0.824 | -0.5 dB |
| HQ 45 ms | 45.0 ms | +4 | 7.1 c | 1.6 % | 2.05 dB | 0.960 | -0.5 dB |
| HQ 45 ms | 45.0 ms | +7 | 7.3 c | 2.6 % | 2.26 dB | 0.963 | -0.5 dB |
| HQ 45 ms | 45.0 ms | -5 | 4.8 c | 11.8 % | 2.03 dB | 0.898 | -0.5 dB |
| HQ 45 ms | 45.0 ms | -12 | 6.7 c | 12.6 % | 2.58 dB | 0.830 | -0.5 dB |
| HQ 80 ms | 80.0 ms | +4 | 3.1 c | 0.8 % | 2.19 dB | 0.968 | -0.4 dB |
| HQ 80 ms | 80.0 ms | +7 | 3.3 c | 1.1 % | 2.39 dB | 0.972 | -0.4 dB |
| HQ 80 ms | 80.0 ms | -5 | 2.8 c | 1.5 % | 2.22 dB | 0.941 | -0.4 dB |
| HQ 80 ms | 80.0 ms | -12 | 4.7 c | 6.7 % | 2.83 dB | 0.869 | -0.4 dB |

## Dagstuhl ChoirSet (8 pistas)
| Variante | Latencia máx. | Intervalo | Error mediano | > 50 c | LSD LPC | Claridad | Nivel de las entradas (mediana) |
|---|---|---|---|---|---|---|---|
| LIVE | 7.1 ms | +4 | 1.9 c | 2.5 % | 1.88 dB | 0.978 | -1.5 dB |
| LIVE | 7.1 ms | +7 | 1.9 c | 2.1 % | 1.62 dB | 0.980 | -1.5 dB |
| LIVE | 7.1 ms | -5 | 1.2 c | 3.7 % | 1.26 dB | 0.971 | -1.5 dB |
| LIVE | 7.1 ms | -12 | 1.5 c | 3.5 % | 0.97 dB | 0.972 | -1.5 dB |
| PSOLA 15 ms | 15.0 ms | +4 | 1.8 c | 2.2 % | 1.88 dB | 0.979 | -0.4 dB |
| PSOLA 15 ms | 15.0 ms | +7 | 1.7 c | 1.8 % | 1.60 dB | 0.982 | -0.4 dB |
| PSOLA 15 ms | 15.0 ms | -5 | 1.2 c | 3.7 % | 1.27 dB | 0.974 | -0.4 dB |
| PSOLA 15 ms | 15.0 ms | -12 | 1.4 c | 3.2 % | 0.96 dB | 0.974 | -0.4 dB |
| PSOLA 25 ms | 25.0 ms | +4 | 1.7 c | 2.2 % | 1.86 dB | 0.979 | -0.3 dB |
| PSOLA 25 ms | 25.0 ms | +7 | 1.6 c | 1.9 % | 1.61 dB | 0.981 | -0.3 dB |
| PSOLA 25 ms | 25.0 ms | -5 | 1.2 c | 2.9 % | 1.43 dB | 0.975 | -0.3 dB |
| PSOLA 25 ms | 25.0 ms | -12 | 1.5 c | 3.3 % | 1.03 dB | 0.973 | -0.3 dB |
| PSOLA 35 ms | 35.0 ms | +4 | 1.6 c | 2.2 % | 1.86 dB | 0.979 | -0.3 dB |
| PSOLA 35 ms | 35.0 ms | +7 | 1.5 c | 1.5 % | 1.63 dB | 0.981 | -0.3 dB |
| PSOLA 35 ms | 35.0 ms | -5 | 1.2 c | 3.4 % | 1.36 dB | 0.974 | -0.3 dB |
| PSOLA 35 ms | 35.0 ms | -12 | 1.6 c | 3.5 % | 1.05 dB | 0.973 | -0.3 dB |
| HQ 30 ms | 30.0 ms | +4 | 11.6 c | 21.0 % | 2.60 dB | 0.926 | +0.1 dB |
| HQ 30 ms | 30.0 ms | +7 | 15.0 c | 16.3 % | 2.46 dB | 0.944 | +0.1 dB |
| HQ 30 ms | 30.0 ms | -5 | 5.4 c | 16.0 % | 2.74 dB | 0.900 | +0.1 dB |
| HQ 30 ms | 30.0 ms | -12 | 4.8 c | 5.6 % | 3.60 dB | 0.919 | +0.1 dB |
| HQ 45 ms | 45.0 ms | +4 | 6.5 c | 7.4 % | 2.33 dB | 0.971 | +0.0 dB |
| HQ 45 ms | 45.0 ms | +7 | 7.4 c | 8.6 % | 2.34 dB | 0.971 | +0.0 dB |
| HQ 45 ms | 45.0 ms | -5 | 3.9 c | 3.9 % | 2.75 dB | 0.940 | +0.0 dB |
| HQ 45 ms | 45.0 ms | -12 | 3.6 c | 3.4 % | 3.54 dB | 0.914 | +0.0 dB |
| HQ 80 ms | 80.0 ms | +4 | 2.9 c | 9.1 % | 2.36 dB | 0.973 | +0.1 dB |
| HQ 80 ms | 80.0 ms | +7 | 2.8 c | 10.2 % | 2.35 dB | 0.972 | +0.1 dB |
| HQ 80 ms | 80.0 ms | -5 | 2.0 c | 6.8 % | 2.80 dB | 0.970 | +0.1 dB |
| HQ 80 ms | 80.0 ms | -12 | 2.6 c | 2.2 % | 3.59 dB | 0.949 | +0.1 dB |

## Lectura
- **HQ de 30 y 45 ms, descartado:** el error mediano sube a 4–15 cents y, con 30 ms, hasta el 32 % de las tramas se desvía más de 50.
- **PSOLA de 25 ms, elegido como intermedia:** en Vocadito, los errores > 50 c bajan del 4,4–5,3 % al 2,6–4,6 % y las entradas pierden 1,0 dB en vez de 2,7. En Dagstuhl la mejora es menor. El timbre queda igual.
- 35 ms apenas mejora a 25 ms.
- Las medidas no deciden: D-075 también medía mejor y no se oía. Decide la escucha (`poc_audio/ESCUCHAR_E5B.html`, fuera de git), a ciegas, con volumen y retardo igualados.

## Escucha del usuario (27-12-2026, a ciegas)
| Versión | Con cuatro armonías (6 voces) | Una armonía, 3.ª arriba (6 voces) |
|---|---|---|
| Original | 6 Bien | — |
| LIVE | 6 Regular | 6 Regular |
| Intermedia, 25 ms | 6 Regular | 5 Regular, 1 Mal |
| HQ, 80 ms | 5 Regular, 1 Mal | 6 Regular |

- **Más latencia no mejora el resultado percibido.** Ni la intermedia ni el HQ superan a LIVE en ninguna fila.
- Las grabaciones no son la causa: los originales son «Bien» en las 6.
- La causa debe de estar en algo común a las tres. Sin comprobar: consonantes al 25 %, copia exacta del vibrato y del tiempo de la lead, sonido seco o el transporte de la misma voz en sí.
- La escala de tres valores es gruesa: no dice si hay preferencias pequeñas entre versiones.

## Origen de lo «robótico» (27-12-2026, a medias)
El usuario lo describe como «robótico o metálico», con voces poco reales y, sobre todo, **melismas robóticos en todas las versiones**.

- **Zumbido en agudos, descartado** (modo `metal`): a +4 y +7, la periodicidad por bandas es casi la de la voz original.
- **Cortes por detección sonoro/sordo, descartado** (modo `cortes`): 0,13 por segundo en Vocadito y 0,01 en Dagstuhl.
- **Melismas** (modo `melismas`, Vocadito, 1167 notas ligadas de menos de 250 ms): `NoteTracker` no decide mientras la altura se mueve y la armonía conserva el intervalo anterior.

| Seguimiento | Melisma: tiempo a > 0,5 st del intervalo | Notas largas | Golpes/s en melisma | Golpes/s en notas largas |
|---|---|---|---|---|
| Actual | 20,4 % | 15,9 % | 3,01 | 1,58 |
| Continuo (`setFollowRuns`) | 14,4 % | 11,9 % | 3,66 | 2,68 |

Esa primera versión acertaba más el intervalo, pero daba más golpes. Un barrido de 24 ajustes dejó este: paso gradual de 30 ms, sin zona fija entre notas y glide de 30 ms (`RunParams`). En las 40 pistas completas:

| Seguimiento | Melisma: tiempo a > 0,5 st | Notas largas | Golpes/s en melisma | Golpes/s en notas largas |
|---|---|---|---|---|
| Techo: notas anotadas | 1,3 % | 0,3 % | 1,42 | 0,60 |
| Actual | 20,4 % | 15,9 % | 3,00 | 1,58 |
| **Continuo, elegido** | **15,2 %** | **12,1 %** | **1,95** | **1,15** |

Mejora las dos cosas sin añadir latencia, pero queda lejos del techo en el intervalo. Sigue desactivado en el plugin (`setFollowRuns`) hasta la escucha.

**Escucha a ciegas:** `poc_audio/ESCUCHAR_E5D.html`, 6 pistas de Vocadito en sus 8 s con más melismas. Compara LIVE, melismas (seguimiento continuo) y natural (seguimiento, consonantes completas, y afinación y timbre propios por voz; 1 ms más, 8,0 ms como máximo).

Resultado (27-12-2026, 12 filas): melismas 5, natural 2, LIVE 1, iguales 4. Todas «Casi»: ninguna le vale todavía. Defectos que describe: voces opacas a veces, falta de agudo, mucho ruido de fondo, falta de pronunciación y plosivas feas en el grave.

## Claridad (27-12-2026)
Los defectos aparecen en las medidas de los mismos audios (3.ª arriba, 6 pistas, dB frente al original por bandas). Arreglo (`setClarity`, sin latencia):

- granos de consonante con paso alto de 250 Hz (24 dB/oct), y consonantes al 70 % en vez del 25 %;
- estante de +2,5 dB desde 5 kHz en los granos de nota;
- puerta de las armonías según el ruido de fondo: se abre 14 dB por encima del mínimo de los últimos 3-4 s sin altura.

| | Notas, 6-10 kHz | Consonantes, 3-6 kHz | Consonantes, 40-150 Hz | Pausas, 3-6 kHz |
|---|---|---|---|---|
| Melismas (consonantes al 25 %) | -1,5 | -3,7 | -5,2 | -10,8 |
| Natural (consonantes al 100 %) | -1,1 | -0,7 | -0,1 | -0,3 |
| **Clara** | +1,0 | -0,9 | -6,4 | -4,5 |
| **Clara y natural** | +0,4 | -1,3 | -5,7 | -4,9 |

Límite: en los momentos más callados la armonía baja 15-21 dB en 3 pistas, pero solo 2-6 dB en las otras 3, que casi no tienen pausas limpias. Ahí hay más ruido que con las consonantes al 25 % (-11 dB).

VcHostTests: 66 de 66, 4 de ellas nuevas para melismas y claridad. Ambas siguen desactivadas en el plugin.

**Escucha a ciegas (27-12-2026):** `poc_audio/ESCUCHAR_E5E.html`, «¿cuál suena más real?»

| | Clara | Clara y natural | Melismas | Iguales |
|---|---|---|---|---|
| Una armonía (6 voces) | 4 | 1 | 0 | 1 |
| Cuatro armonías (6 voces) | 0 | 3 | 1 | 2 |

Las 12 filas siguen en «Casi». Se adopta en la 0.5.2 (D-078): claridad y melismas siempre; variación natural solo con dos o más voces encendidas.
