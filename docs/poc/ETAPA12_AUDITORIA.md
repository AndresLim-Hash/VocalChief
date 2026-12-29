# Etapa 12: funciones pendientes y auditoría (0.14.0, 28-12-2026)

Antes de auditar se programaron las cuatro funciones que faltaban (D-094 a D-097). **Sin instalar ni probar en Ableton, y sin escucha del usuario.**

## Las cuatro funciones
| Requisito | Qué hay | Comprobación |
|---|---|---|
| RF-PRG-05 | «Siguiente acorde», «‹» y «Pasar con MIDI o pedal», en LIVE y con la canción parada | `testHandSteps` |
| RF-VOC-06 | Consonantes y Respiraciones de cada voz, en LIVE y en Pista | `testNoises` y calibración con voces reales |
| RF-UI-02 (notas) | Notas dudosas en amarillo, botón «Dudosas» y seguridad de cada una | `testConfidence` y calibración con anotaciones humanas |
| RF-HOST-06 | «Base»: un audio que hace de canción, y ASIO, en el programa independiente | `testReference` |

De RF-UI-02 sigue sin verse la confianza de cada **acorde** en la línea de tiempo.

### Respiraciones: 200 fragmentos de 20 cantantes (M4Singer), con el código del plugin
| | Respiraciones reconocidas (tramas / energía) | Consonantes tomadas por aire (tramas / energía) |
|---|---|---|
| Pista | 93 % / 85 % | 14 % / 1,4 % |
| LIVE | 86 % / 75 % | 27 % / 5,3 % |

Los umbrales se eligieron con estos mismos fragmentos: con otras voces puede acertar algo menos.

### Confianza de las notas: 40 canciones de Vocadito, 2.206 notas
| Confianza | Notas | Bien reconocidas |
|---|---|---|
| menos de 30 % | 178 | 17 % |
| 30–60 % | 296 | 43 % |
| 60–80 % | 355 | 70 % |
| 80–90 % | 339 | 92 % |
| más de 90 % | 1.038 | 95 % |

Marca como dudosas el 21 % de las notas, y ahí están el 63 % de las equivocadas. La tabla usa las canciones del ajuste; en canciones apartadas, el área bajo la curva es 0,854.

## Auditoría
| Prueba | Resultado |
|---|---|
| Batería de host | 305 bien, 0 fallos (28-12-2026) |
| Sonido con lo nuevo sin tocar, frente a la 0.13.1 (3 voces reales; LIVE, Pista y Pista retocada) | idéntico bit a bit |
| AddressSanitizer, batería completa | ningún error de memoria. Cinco comprobaciones de tiempo no se cumplen, como es normal: va unas diez veces más lento |
| Dos horas seguidas en LIVE | salida siempre válida, 0 reservas en el audio, 13,8 a 14,4 MB. Velocidad: 4.071 ciclos por muestra; una instancia recién creada, 4.096 |
| Dos horas seguidas en Pista | salida siempre válida, 0 reservas en el audio, 33,1 a 30,7 MB. Velocidad: 77,5 ciclos por muestra; una instancia recién creada, 77,0 |
| CPU con 4 voces en LIVE (máx. 15 % de un núcleo) | 4,3 a 6,7 %; con acordes de oído, 7,6 % |
| Canción de 4 min con 4 voces en Pista (máx. 60 s) | 14,1 s con el PC libre; cambiar una voz, 5,8 s; retocar una nota, 0,3 s. Con el PC al 100 %, 60 a 75 s |
| Memoria en Pista (RNF-12: 150 MB) | 28 MB con 16 s de voz; 121 MB mientras captura |
| Crear el plugin (RNF-13: 1 s) | 8 a 25 ms |

**Las dos horas son de sesión, no de reloj:** el programa de prueba procesa 120 minutos de audio más deprisa que en directo (unos 11 minutos), con bloques de 32 a 2.048 muestras, transporte, saltos, MIDI, todos los controles al azar, guardar y abrir, ventana y capturas. No equivale a dos horas dentro de un DAW. Los cambios de frecuencia de muestreo se prueban aparte.

**Dos pruebas se ajustaron tras fallar con el PC al 100 %** (el plugin no cambió):
- La espera mínima de Pista pasa a 3 minutos: los cálculos van con prioridad baja a propósito, y con el PC lleno esperan.
- La velocidad tras dos horas se compara por turnos con una instancia recién creada; antes, con la del principio, y la carga del PC falseaba el resultado (3.065 a 4.275 ciclos en una pasada).

### Lo que no se ha podido hacer
- **RTSan** no existe para Windows. En su lugar: contador de reservas en el hilo de audio y revisión de los cerrojos del código. El audio solo hace intentos que no esperan.
- Otros DAW y macOS.

## pluginval (0.14.1 instalada, VST3, 29-12-2026)
pluginval 1.0.4, de la página oficial de Tracktion, con permiso del usuario.

| Pasada | Resultado |
|---|---|
| Nivel 5 (recomendado) | SUCCESS |
| Nivel 10 (máximo) | SUCCESS |
| Nivel 10, orden aleatorio, 2 repeticiones, semillas 7919, 15838 y 23757 | FAILURE en las tres: 36 avisos, todos en «Plugin state restoration» (KI-029) |

En todas las pasadas, sin cierres inesperados y sin fallos en audio, ventana, automatización, hilos, buses ni valores al azar. Los 36 avisos son de interruptores (y «Modo», que tiene dos opciones): el valor intermedio que mete la prueba no vuelve exacto, pero el interruptor queda en la misma posición en los 36.

**Tras corregir KI-029** (compilación del 29-12-2026, sin instalar): niveles 5 y 10, SUCCESS. Con las mismas tres semillas, de 36 avisos a 2: una pasada termina bien y dos avisan solo de «Modo», por cómo compara pluginval el primer parámetro (KI-029). Batería de host: 308 bien, 0 fallos.

No se ha pasado el «vst3 validator» de Steinberg (pluginval lo salta si no se le indica dónde está), ni el CLAP, que pluginval no admite.

## Fallos encontrados y corregidos
1. **Una voz podía perderse** al quitarla y recuperarla al instante, o al abrir otra mientras se cargaba la anterior. Salió una vez, con el PC cargado, y la prueba reforzada lo repetía siempre. Ahora, 40 repeticiones en 14 procesos a la vez salen bien.
2. **Exportar podía empezar antes de tiempo** con el PC muy cargado: la espera miraba el reloj. Ahora espera a que el cálculo confirme que ha terminado.
3. **La captura no devolvía su memoria:** reservaba 10 minutos y se los quedaba. De 134 a 28 MB con 16 s de voz.
4. **El programa independiente no iba en el instalador** (D-098).

## En Ableton Live 12 (0.14.0 instalada, 29-12-2026)
| Qué | Resultado |
|---|---|
| Proyecto LIVE hecho con la 0.13.0, exportado con los valores de fábrica en lo nuevo | las 4 armonías, idénticas bit a bit a las de la 0.13.0 |
| Proyecto de Pista, igual | las 4 armonías, idénticas bit a bit a las de la 0.13.1 (segunda exportación, tras reabrir) |
| Consonantes de H1 y Respiraciones de H2 a cero | cambian solo H1 (−24 dB de diferencia) y H2 (−33 dB); se conservan al guardar y reabrir |
| Acordes a mano con la canción parada | Am, F, y «‹» vuelve a Am; al dar al Play manda la canción |
| Notas dudosas | marca 5 de 44; el botón salta de una a otra (vistas dos: 36 % y 56 %) |
| Paneles | un botón asomaba encima (KI-028): corregido en la 0.14.1, instalada y comprobada en Live el mismo día |

No se ha probado en Live el paso de acordes con MIDI o pedal, ni el programa independiente instalado, ni ASIO.

## Queda abierto
- KI-027: el programa independiente puede tardar 10 o más segundos en abrirse la primera vez.
