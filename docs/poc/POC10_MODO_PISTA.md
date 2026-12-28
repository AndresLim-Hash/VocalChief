# PoC-10: modo Pista (retocar una voz grabada para que cante la armonía)

Fecha: 27-12-2026. Estado: medida y escucha hechas; **plan aprobado el 27-12-2026**, P1 cumplido, P2 programado y pendiente de Ableton. Nada de esto está en el plugin.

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

## Escucha a ciegas (27-12-2026)
`poc_audio/ESCUCHAR_P10.html`: las seis voces de la E5E, 3.ª arriba, sola y con la lead. LIVE 0.5.2 frente a modo Pista con PSOLA y con HQ. LIVE lleva las consonantes al 70 %, como en el plugin; el modo Pista, las originales enteras.

| Voz | Sola | ¿Vale? | Con la lead | ¿Vale? |
|---|---|---|---|---|
| Grave 1 | LIVE | Sí | HQ | Sí |
| Grave 2 | PSOLA | Sí | Iguales | Sí |
| Media 1 | LIVE | Sí | PSOLA | Sí |
| Media 2 | PSOLA | Casi | HQ | Casi |
| Aguda 1 | LIVE | Casi | HQ | Casi |
| Aguda 2 | PSOLA | Casi | PSOLA | Casi |

- **Con la lead**, que es el uso real, el modo Pista gana 5 de 6 filas (HQ 3, PSOLA 2) y LIVE ninguna. A solas empatan LIVE y Pista con PSOLA (3 y 3); el HQ, ninguna.
- «Sí» en 6 de 12 filas, las primeras del proyecto. Depende de la voz, no del método: sí en las dos graves y la media 1; casi en la media 2 y las dos agudas.
- Seis voces y un solo oyente: no decide entre PSOLA y HQ. Solo se ha oído la 3.ª arriba.

## Plan (aprobado el 27-12-2026)
Una etapa propia, por bloques. Cada bloque termina con algo que el usuario puede probar y necesita su visto bueno.

| Bloque | Qué incluye | Se da por bueno cuando |
|---|---|---|
| **P1. Sonido** | Voces agudas y media 2, intervalos de 4.ª, 5.ª, 6.ª y 8.ª arriba y abajo, y elección del método (PSOLA, HQ o según el caso) | «Sí» en la mayoría de las voces, también las agudas |
| **P2. Modo Pista en el plugin** | Capturar reproduciendo y arrastrar audio; armonía por tonalidad e intervalo; una voz o hasta 4; control natural/dura; todo guardado en el proyecto | Funciona en Ableton: sincronizado al mover el cursor, en bucle, al exportar y al reabrir el proyecto |
| **P3. Editor de notas** | Ver las notas sobre la voz; moverlas, cortarlas y unirlas; vibrato, volumen y timbre por nota; deshacer | El usuario corrige una pista entera sin salir del plugin |
| **P4. Tiempo** | Mover entradas y alargar notas | Escucha a ciegas: el cambio de duración no se nota |
| **P5. Más fuentes de armonía** | Acordes escritos o por MIDI, melodía por MIDI y detección automática. Es la Etapa 6 prevista, compartida con LIVE | Los criterios ya fijados para la Etapa 6 |

**Funcionamiento:** el plugin calcula la voz nueva fuera del hilo de audio, la guarda en memoria y la reproduce en sincronía con el DAW. No añade latencia ni depende de LIVE.

**Riesgos a resolver en P2:** dónde guardar el audio capturado (dentro del proyecto pesa; fuera se puede perder), avisar cuando la pista cambia después de capturarla, y los proyectos con cambios de tempo.

**LIVE:** la Etapa 5 queda como está (0.5.2, sin instalar) hasta que el usuario la pruebe.

## P1. Sonido (criterio cumplido, 27-12-2026)
**Qué distingue a las voces en «Casi».** Medido en los mismos 8 s de la escucha:
- La altura se detecta bien en las dos agudas: se pierde en el 0,5 % de la zona sonora. No era la causa.
- PSOLA y LIVE perdían de 2,0 a 2,6 dB entre 1 y 2 kHz en las dos agudas; el HQ, unos 2,5 dB por encima de 6 kHz (mediana por trama).
- El PSOLA de la prueba usaba por dentro el detector causal de LIVE: error p95 de 402 cents en la grave 1 y 1200 en la grave 2 y la media 2.
- Las grabaciones de las agudas y la grave 2 tienen más ruido de fondo (−41 a −46 dB en las pausas). La media 2 no.
- No está demostrado cuál de estos fallos es el que oye el usuario.

**Cambios** (`src/core/track/TrackRetuner.h`): PSOLA propio para pistas, con marcas encadenadas por correlación y precisión de fracción de muestra; en los dos métodos, el nivel (ventanas de unos 30 ms) y el tono medio desde 800 Hz (máximo 6 dB) siguen a la voz original. Opción «variación propia»: entra unos 14 ms más tarde, con tiempo y afinación que se mueven despacio y un timbre un 4 % más grave.

| Voz | PSOLA antes: mediana / p95 | PSOLA ahora | HQ ahora |
|---|---|---|---|
| Grave 1 | 13 / 402 c | 5 / 38 c | 6 / 33 c |
| Grave 2 | 7 / 1200 c | 3 / 17 c | 4 / 16 c |
| Media 1 | 6 / 37 c | 4 / 17 c | 3 / 18 c |
| Media 2 | 7 / 1200 c | 3 / 38 c | 4 / 31 c |
| Aguda 1 | 4 / 33 c | 4 / 16 c | 3 / 19 c |
| Aguda 2 | 3 / 20 c | 3 / 12 c | 2 / 12 c |

(1200 = no se reconoce la altura.) Cálculo: de 13 a 32 s de voz en 0,6–2,2 s, con seis pistas a la vez. VcHostTests: 76 de 76, siete de ellas del modo Pista.

**Escucha a ciegas (27-12-2026):** `poc_audio/ESCUCHAR_P11.html`, 14 filas: 3.ª arriba sola (PSOLA de antes, PSOLA y HQ nuevos) y con la lead (PSOLA, HQ y HQ con variación propia) en la media 2, las dos agudas y una aguda nueva (`vocadito_2`); y 5.ª, 6.ª y 8.ª arriba, 3.ª, 4.ª y 8.ª abajo con la lead.

**Resultado: «Sí» en las 14 filas.**

| Parte | Elegidas |
|---|---|
| Sola, 3.ª arriba | HQ 2 (media 2, aguda 3), PSOLA nuevo 1 (aguda 1), PSOLA de antes 1 (aguda 2) |
| Con la lead, 3.ª arriba | Iguales 3, HQ 1 (aguda 3) |
| Otros intervalos, con la lead | Iguales 5, PSOLA 1 (aguda 2, 8.ª abajo) |

- Con la lead, en 8 de 10 filas no se distinguen los métodos. **Método propuesto (D-080):** HQ, y PSOLA cerca de la 8.ª abajo, igual que en STUDIO (D-074).
- La variación propia no gana ninguna fila: queda como opción, apagada por defecto. Con varias armonías a la vez no se ha probado.
- Las voces en «Casi» pasan a «Sí», pero en la aguda 2 sola se eligió la versión de antes: el cambio de nota no se debe solo a los arreglos.
- Un solo oyente, siete voces de Vocadito y, en los otros intervalos, una voz por intervalo.

**A vigilar:** en la aguda nueva, la zona de 2,5 kHz sube 5–6 dB con todos los métodos, también el de antes; el usuario no la ha señalado como estridente.

## P2. Modo Pista en el plugin (0.6.0, 27-12-2026; falta Ableton)
**Qué hace** (`src/plugin/TrackMode.{h,cpp}`):
- **Entrada:** «Capturar» graba la voz de la pista mientras suena la canción (hasta 10 minutos) y termina al parar, al saltar de sitio o en un bucle. También se puede arrastrar un archivo (WAV, AIFF, FLAC, OGG o MP3): se coloca en el cursor, y «Colocar en el cursor» lo mueve.
- **Cálculo:** en un hilo propio de baja prioridad, una tarea por voz. Mientras se recalcula sigue sonando lo anterior; solo se repiten las voces que cambian. La tesitura se elige sola.
- **Reproducción:** cada voz se lee en la posición de la canción que da el DAW. Latencia 0. Los saltos se suavizan en unos 2 ms.
- **Voz original:** callada por defecto (el duplicado canta solo la armonía); se puede incluir. Mientras se captura, se oye.
- **Controles:** tonalidad, escala, modo e intervalo de cada voz, «Afin. dura» (0 % conserva el vibrato; 100 % lo quita) y «Variación» (apagada por defecto).
- **Avisos:** captura en silencio, archivo ilegible o demasiado largo, y pista que ya no coincide con lo capturado.
- **Proyecto:** la voz va dentro, en FLAC de 24 bits, detrás del estado de siempre: las versiones anteriores la ignoran. Si una de ellas vuelve a guardar el proyecto, la voz se pierde.
- **Exportar:** si el DAW avisa de que no va en tiempo real, se espera a que las voces estén calculadas (máximo, 2 minutos).

| Medida (este PC, 48 kHz) | Resultado |
|---|---|
| VcHostTests | 101 de 101, 25 nuevas |
| Canción de 4 min con 4 voces | lista en 27 s tras capturar |
| Cambiar una voz de esa canción | 9 s |
| Lo que ocupa en el proyecto | 9,1 MB (voz sintética; una real puede ocupar más) |
| Memoria reservada en el hilo de audio | ninguna |

**Límites conocidos:** no funciona en la Standalone (no hay canción que seguir); las voces en modo MIDI callan hasta P5; si cambia el tempo después de capturar, hay que volver a capturar.

### Prueba en Ableton Live 12.4.5 (0.6.0, 27-12-2026)
Proyecto propio en `data/ableton_prueba/pista/` (fuera de git): 16 s de notas sintéticas y 15 s de voz real, a 48 kHz y 120 bpm, en STEMS, con intervalos +7, +4, −5 y −12.

| Prueba | Resultado |
|---|---|
| Capturar | el bucle de la canción cierra la captura; 0:32 y 44 notas |
| Exportar por pistas | voces a 0 ms de la lead; error p95 de 2 cents en las notas sintéticas y de 26 a 28 en la voz real |
| Original de la pista | en silencio, como debe con «Incluir la voz original» apagado |
| Bucle de 3,5 s grabado en tiempo real | 0 muestras de desfase; uniones de 3 a 10 ms, con escalones menores que los de la propia voz; fuera de ellas, igual que lo exportado (−108 dB o mejor) |
| Guardar, cerrar, reabrir y exportar | mismas voces: H2 a H4, −92 dB o mejor; H1, −44 dB, por el redondeo a 24 bits al guardar |
| Tamaño del proyecto | 1,1 MB con 32 s de voz |
| Deshacer un ajuste | vuelve el valor y se conserva la voz |
| Deshacer «Quitar voz» | **no funcionaba**: Live deshace otra cosa. Corregido en 0.6.1 con «Recuperar voz» (KI-023) |
| Arrastrar un clip de Live a la ventana | funciona; se coloca en el cursor |

**Sin probar en Ableton:** el botón «Recuperar voz», saltos con clic de ratón durante la reproducción, clips con warp arrastrados (se espera que llegue el archivo original, sin el warp), arrastrar desde el explorador y otras frecuencias de muestreo.

## P3. Editor de notas (0.7.0, 27-12-2026; falta la prueba del usuario)
`src/ui/NoteEditor.*` y `src/plugin/TrackMode.*`. Se abre con «Editar notas», arriba, y ocupa la ventana.

- **Capas:** «Voz» muestra las notas cantadas y sirve para corregir las mal detectadas: sus cambios valen para todas las armonías. H1 a H4 muestran lo que canta cada una, con la voz de fondo.
- **Notas:** arrastrar o flechas (con Mayús, una octava); doble clic o «Cortar»; «Unir»; Supr o «Silenciar»; selección con Mayús, recuadro o Ctrl+A.
- **Por nota:** vibrato y movimiento (0 a 200 %), volumen (−24 a +12 dB) y timbre (±6 semitonos de formantes).
- **Nota fijada a mano:** no cambia al tocar la tonalidad o el intervalo. Si se devuelve a la nota propuesta, vuelve a seguirlos.
- **Deshacer:** propio del editor (200 pasos), porque el DAW no ve estos cambios. No sobrevive a cerrar el proyecto; los retoques, sí.
- **Cálculo:** se comparan las curvas de antes y de ahora y se rehacen solo las frases distintas, cortando donde suena el original (60 ms o más sin altura). El filtro de tono es el de la voz entera.

| Medida | Resultado |
|---|---|
| Sin retoques, frente a la 0.6.1 (2 voces reales, 8 casos cada una) | idéntico bit a bit |
| Retocar una nota en una canción de 4 min con 4 voces | 0,3 a 0,5 s |
| Rehacer una frase sin cambiarla (voz real) | nivel ±0,32 dB; afinación p99, 8 cents |
| Frase más larga rehecha en esas voces | 8,4 s de audio |
| VcHostTests | 128 de 128; 25 del editor |

**Límites:** no hay escucha de la nota al arrastrarla (se oye al reproducir la canción). El sonido de los retoques extremos (saltos grandes, vibrato al 200 %, timbre a ±6) no se ha escuchado.

### Prueba en Ableton Live 12.4.5 (0.7.0, 27-12-2026)
`P4_editor.als`, copia del proyecto de la 0.6.0; se exportó sin retoques, con ellos y tras cerrar y reabrir.

| Prueba | Resultado |
|---|---|
| Abrir un proyecto de la 0.6.0 | conserva la voz y muestra sus notas |
| Mover (+2), cortar y bajar media nota (−1), corregir la cantada (+1) | altura exacta, a 2 cents o menos; la corregida cambia en las cuatro armonías |
| Volumen −6 dB, silenciar, vibrato al doble | −6,0 dB; silencio; 12 cents en vez de 6 |
| Notas y voces sin tocar | iguales que antes (−152 dB) |
| Ctrl+Z y flechas con el editor abierto | actúan en el plugin |
| Retocar con la canción en marcha | funciona; la vista sigue al cursor |
| Guardar, cerrar y reabrir | vuelven todos los retoques; misma altura y vibrato, nivel a ±0,4 dB por ventana |

Al reabrir se calcula la voz entera y no por frases: cambia la fase, y el filtro de tono se vuelve a medir (hasta 0,6 dB por encima de 800 Hz).

Al cerrar, Live avisó de que no podía borrar su carpeta `Preferences\Undo`, en uso por otro proceso. Su registro tiene el mismo aviso el 23-12-2026: no viene de este modo. No se sabe qué proceso la retiene.

## P4. Mover y alargar notas (0.10.0, 28-12-2026; escucha cumplida; faltan Ableton y la prueba del usuario)
Cada voz lleva un mapa de tiempo: qué trama cantada suena en cada trama de salida (`src/core/track/NoteTiming.h`).

- Cede la parte sostenida de la nota y el silencio. Consonantes, ataques y finales van enteros o casi. La parte sostenida puede quedarse en la quinta parte o crecer hasta cuatro veces.
- HQ cambia tono y duración en la misma pasada; PSOLA repite o salta ciclos.
- Si entre dos notas no hay 40 ms de silencio, comparten borde.
- El movimiento rápido de la altura se rehace a su velocidad. Con un vibrato sintético de 5,6 Hz: 5,6 al alargar un 35 % y al acortar un 30 %; sin esa corrección, 4,1 y 8,2.

Seis voces de Vocadito, 8 s cada una, 3.ª arriba con HQ. Se cambian todas las notas de 180 ms o más (9 a 19 por voz), así que es más de lo que se hará al retocar. Afinación: distancia a lo pedido.

| Caso | Afinación, mediana | Afinación, p95 | Nivel, p95 |
|---|---|---|---|
| Sin tocar | 2,3–6,4 cents | 13–50 cents | – |
| Movidas 50 ms | 2,5–7,0 | 20–75 | 0,7–1,4 dB |
| Alargadas un 35 % | 3,4–7,6 | 22–61 | 0,7–1,3 dB |
| Acortadas un 30 % | 3,5–7,7 | 20–65 | 0,8–1,6 dB |

El peor p95 es de la voz media 2, que ya es la peor sin tocar. PSOLA sigue mejor los movimientos rápidos (p95 de 13 a 44 cents), pero HQ fue el elegido en la P11; la escucha compara los dos al alargar.

Recalcular solo la frase cambiada (20 retoques en 4 voces, HQ y PSOLA, con y sin variación): empalmes exactos y, como mucho, el 29 % del trozo de 12 s. En una canción de 4 min, retocar la altura de una nota sigue en 0,25 s.

**Escucha a ciegas:** `poc_audio/ESCUCHAR_P12.html`, 8 filas con una versión sin tocar en cada una. Criterio: las cambiadas se califican de «Rara» como las que no se han tocado.

**Resultado (28-12-2026): cumplido.** «Natural» en las 24 versiones: 8 sin tocar, 4 alargadas con HQ, 4 alargadas con PSOLA, 4 acortadas y 4 movidas. HQ y PSOLA empatan al alargar, así que el método sigue como en D-080. No se escucharon cambios mayores del 35 % ni otros intervalos.

**Límites:** «Incluir la voz original» no se mueve; una nota no puede salir de lo capturado; el temblor de volumen y timbre que acompaña al vibrato sí se estira con la nota.

## P5. Acordes y melodía (0.11.0, 28-12-2026; programado y medido; faltan escucha, Ableton y la prueba del usuario)
Común a LIVE y Pista (`src/core/harmony/SongHarmony.h`, `src/plugin/HarmonyBook.h`). Todo se guarda en pulsos, y el paso a segundos se aprende al reproducir, también con cambios de tempo (error máximo medido: 1,04 ms).

- El acorde decide la especie del intervalo diatónico (modo cromático de D-055). Donde no hay acorde, manda la escala. Una nota fijada a mano gana siempre.
- En Pista, una nota cantada se parte donde cambia el acorde o la nota MIDI; los trozos de menos de 120 ms se suman al vecino. En los huecos del MIDI, la voz calla.
- Lo que llega por MIDI, Live o sidechain se aplica en Pista al terminar la pasada. Exportar no aprende nada nuevo.

**Acordes de oído**, con el plugin completo y 180 acompañamientos reales de guitarra (GuitarSet). Porcentaje del tiempo con la raíz y mayor/menor correctos:

| Estilo | LIVE | Pista, ajustado al pulso | Tonalidad acertada |
|---|---|---|---|
| Rock | 81,3 % | 88,8 % | 35 de 36 |
| Cantautor | 81,3 % | 88,3 % | 34 de 36 |
| Bossa | 63,5 % | 69,8 % | 31 de 36 |
| Jazz | 57,1 % | 63,7 % | 25 de 36 |
| Funk | 46,8 % | 54,7 % | 22 de 36 |
| **Total** | **67,2 %** | **74,4 %** | **147 de 180** |

- RNF-11 pide un 75 %: no se cumple en el conjunto; en rock y cantautor, sí.
- El tempo se dio exacto, como lo da el DAW. Los pesos de la tonalidad se eligieron con los acordes de estas mismas canciones: en otras puede acertar menos.
- Solo guitarra: sin medir con piano real, banda ni mezcla completa.

CPU de LIVE con cuatro voces y el detector: 3,2 % de un núcleo (límite, 15 %).

**Fuera de este bloque:** el modo de voz «Nota de acorde» y las alternativas (Etapas 7 y 8); avanzar la progresión sin transporte (RF-PRG-05); acordes sacados de la mezcla con voz o de la voz sola (RF-AUTO-02 y 03).

## Sin probar todavía
Varias voces a la vez y la voz del propio usuario.
