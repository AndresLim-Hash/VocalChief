# Etapa 7: reparto de voces por estilos (0.12.0, 28-12-2026)

Lleva al plugin el motor de la [PoC-6](POC6_ARMONIA.md) (D-086). Requisitos cubiertos: RF-HAR-01, 03 a 09 y, en parte, 02 y 11.

- **LIVE** (`LiveEngine::arrange`): decide al cambiar la nota, el acorde, la escala o las voces que participan. Al empezar una frase, mientras la nota no está decidida, las voces esperan si las de antes valen.
- **Pista** (`TrackMode::arrange`): Viterbi con toda la melodía, en el hilo de trabajo. Solo se repite si cambian las notas cantadas, los acordes, la escala o el estilo.
- **Altura:** «Por encima» y «Por debajo» conservan la separación entre voces del estilo, limitada a 15 semitonos.

## Medidas
Seis voces reales de Vocadito, 8 s cada una, cuatro voces en Pista. Los acordes los puso un programa a partir de lo cantado, uno cada 2 s. Porcentaje del tiempo cantado, media de las seis:

| Reparto | Choque con la voz | Cruce o nota repetida | Notas fuera del acorde |
|---|---|---|---|
| Por intervalos (5.ª, 3.ª, -4.ª, -8.ª) | 0 % | 0 % | 48,2 % |
| Natural | 0 % | 0 % | 1,7 % |
| Pop | 0 % | 0 % | 5,5 % |
| R&B | 0 % | 0 % | 19,6 % |
| Soul | 0 % | 0 % | 20,2 % |
| Close | 0 % | 0 % | 1,5 % |
| Open | 0 % | 0 % | 2,5 % |
| Counterpoint | 0 % | 0 % | 1,3 % |
| Electrónico | 0 % | 0 % | 5,2 % |

R&B y Soul añaden 7.ª y 9.ª a propósito. Una nota fuera del acorde no es por sí sola un error: decide la escucha.

- **Extremos:** 5.088 notas de Do2 a Mi6, a saltos, con 1 a 4 voces, 8 estilos y 3 alturas: ninguna voz calla, se cruza ni choca.
- **Tiempo en LIVE:** el bloque más lento, 0,37 ms de los 5,33 ms que dura (mínimo de cinco pasadas, para no contar la carga de otros programas). Sin reservas de memoria.

## Fallo encontrado en el motor
Con voces graves (los estilos R&B a Electrónico en una de las seis voces), el motor se quedaba sin candidatos y leía fuera de rango: el programa se cerraba. El corpus de la PoC-6 no llegaba a esas notas. Ahora hay un último nivel de búsqueda junto a la voz, a cualquier lado, y el cálculo admite que una nota no tenga salida.

El banco de la PoC-6 da los mismos resultados con el motor de antes y con el corregido, y tarda lo mismo. El arreglo de 200 acordes con las alternativas A–D en Soul ronda el límite de 1 s (0,99–1,03 s, con el PC cargado y los dos motores a la vez): falla a ratos con ambos. Las alternativas no se usan hasta la Etapa 8.

## Reabrir un proyecto de Pista
La primera vez se calculaba con el audio original y, al reabrir, con el de 24 bits guardado. El redondeo basta para que Signalsmith cambie la fase de las armonías. Ahora se usa siempre el de 24 bits y la diferencia al reabrir es 0.

## Escucha a ciegas
`poc_audio/ESCUCHAR_P13.html`: seis voces con piano, y tres versiones de cada una: por intervalos, Natural y Pop. Criterio: Natural y Pop se valoran igual o mejor que por intervalos en la mayoría de las voces.

## Prueba en Ableton Live 12.4.5 (0.12.1, 28-12-2026)
Proyectos propios en `data/ableton_prueba/reparto/` (fuera de git): 16 s de notas sintéticas y 15 s de voz real, acordes escritos, cuatro voces en Diatónico, en STEMS y a 48 kHz.

| Prueba | Resultado |
|---|---|
| LIVE, estilo Close exportado por pistas | 8 de 8 acordes: notas del acorde, en orden, sin choques, a 2 cents o menos |
| LIVE, cambiar de estilo y de altura en marcha | cambia al momento; «Por encima» se cumple |
| Pista, abrir una voz capturada con la 0.6 | conserva la voz y sus 44 notas |
| Pista, estilo Pop exportado | 8 de 8 acordes, a 2 cents o menos; la nota fijada a mano se respeta |
| Guardar, cerrar, reabrir y exportar sin reproducir | H2 a H4, idénticas; H1, que tenía un retoque, mismo nivel (0,00 dB) y mismas notas, con otra fase |

En Pista, los acordes escritos no se aplican hasta reproducir la canción una vez si el proyecto no tenía guardado el tempo; hasta entonces se deducen de la tonalidad.
La voz real se ha medido solo en nivel y en presencia de altura, no de oído.

## Límites
- El reparto no tiene en cuenta las notas fijadas a mano ni las voces a intervalo fijo o por MIDI: pueden chocar con ellas.
- Si se mueve una nota en el tiempo, su acorde sigue siendo el de donde se cantó.
- En voces muy graves o agudas, «Por encima» y «Por debajo» pueden no cumplirse, porque no caben.
- Fuera de esta etapa: alternativas A–D y edición por acorde (Etapa 8), y el modo de voz «Nota de acorde».
