# PoC-10: modo Pista (retocar una voz grabada para que cante la armonía)

Fecha: 27-12-2026. Estado: medida hecha, **escucha pendiente**. Nada de esto está en el plugin.

## Qué pide el usuario
Duplicar la pista de la lead, poner VocalChief en el duplicado y que esa misma voz, con su timbre y sus matices, cante otras notas: como Melodyne o Autotune, pero hacia una armonía.

| Pregunta | Respuesta (27-12-2026) |
|---|---|
| Entrada | Las dos: reproducir la pista una vez para capturarla, o arrastrar el audio a la ventana |
| Quién decide las notas | El plugin propone la armonía completa y el usuario cambia las notas que quiera |
| Voces | Las dos opciones: una voz por pista duplicada, o hasta 4 en una pista |
| Formato | Un modo más de VocalChief, junto a LIVE |
| Origen de la armonía | Tonalidad e intervalo, acordes de la canción, detección automática y melodía por MIDI |
| Afinación | Natural, con un control hacia una afinación más dura |
| Edición por nota | Vibrato y movimiento, tiempo y duración, cortar y unir, volumen y timbre |
| Orden | Primero esta prueba corta; si convence, se planifica entera |

## Cómo funciona la prueba
1. **Altura de toda la pista**, con cada trama en el centro de su ventana.
2. **Notas** (`src/core/track/NoteSegmenter.h`): Viterbi sobre toda la pista, respecto a la afinación global del cantante. LIVE tiene que decidir sin saber lo que viene; aquí se mira el conjunto.
3. **Nota nueva**: una 3.ª diatónica por encima. Dentro de la nota se conservan vibrato y movimiento, y en los pasos ligados el recorrido se escala al intervalo nuevo.
4. **Voz**: PSOLA o HQ (Signalsmith, 80 ms). Las consonantes y el aire son los del original, sin transponer, y las pausas se callan.

## Medidas
Vocadito, 40 pistas, 2237 notas anotadas. La fila de LIVE es la medida `melismas` repetida el mismo día.

| | Melisma: intervalo mal | Notas largas: mal | Golpes/s en melisma | Golpes/s en notas largas |
|---|---|---|---|---|
| LIVE 0.5.2 | 15,2 % | 12,1 % | 1,95 | 1,15 |
| Modo Pista | 13,2 % | 10,4 % | 0,22 | 0,11 |
| Modo Pista, respecto a la afinación del cantante | 8,4 % | 4,4 % | — | — |

- La medida de siempre redondea las notas anotadas a La = 440, también cuando el cantante va desafinado: parte del «intervalo mal» era de la referencia. LIVE no se ha medido con la referencia corregida, así que la tercera fila no se compara con la primera.
- **Notas detectadas:** F1 del 69,3 % (inicio a 50 ms y altura a 50 cents). La nota detectada no coincide con la anotada en el 21 % del tiempo de los melismas y el 9 % de las notas largas. Por eso hace falta poder corregir notas a mano.
- El coste de cambiar de nota (24) se eligió con estas mismas pistas: con otras voces puede salir algo peor.

| Motor | Error de afinación: mediana | p90 | A más de 50 cents |
|---|---|---|---|
| PSOLA | 5,0 c | 27,2 c | 4,2 % |
| HQ, control en el centro de su ventana | 3,7 c | 14,1 c | 1,5 % |

(10 pistas, los 10 primeros segundos; altura del audio generado frente a la pedida.) El HQ necesita que el control se aplique en el centro de su ventana: con otro desfase, el p90 sube a 36–43 cents.

## Escucha a ciegas (pendiente)
`poc_audio/ESCUCHAR_P10.html`: las seis voces de la E5E, 3.ª arriba, sola y con la lead. LIVE 0.5.2 frente a modo Pista con PSOLA y con HQ. LIVE lleva las consonantes al 70 %, como en el plugin; el modo Pista, las originales enteras.

## Sin probar todavía
Captura desde el DAW, arrastrar audio, editor de notas, mover tiempos, varias voces a la vez, intervalos distintos de la 3.ª y la voz del propio usuario.
