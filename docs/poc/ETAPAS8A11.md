# Etapas 8 a 11: alternativas, carácter, interfaz y mezcla (0.13.0, 28-12-2026)

El usuario pidió escribir seguidas las etapas que quedaban y dejar para el final la compilación y las pruebas. Decisiones: D-087 a D-093.

## Qué hay
- **Alternativas** (`Arranger::propose`, `TrackMode::options`, `LiveHarmonizer::setAlternative`, `OptionsPanel`): RF-ALT-01 a 07.
- **Carácter** (`LiveEngine::setCharacter`, `Settings::character`, `CharacterPanel`): RF-VOC-04.
- **Interfaz** (`VoiceMap`, `Presets`, `VocalChiefWindow`): RF-UI-01, 03 y 05.
- **Mezcla:** mute, solo y nivel general; «instancia por voz» con S (RF-OUT-04).

## Medidas
| Qué | Resultado |
|---|---|
| Sonido con todo lo nuevo a cero, frente a la 0.12.1 (3 voces reales; LIVE, Pista y Pista retocada) | idéntico bit a bit |
| Las cuatro alternativas de cada acorde | distintas entre sí en 3 semitonos o más, y repetibles |
| Calcular las de un acorde | 2,7 ms (3,6 ms con el PC cargado) |
| Guardar y reabrir con tres acordes fijados | mismas notas y mismo nivel |
| Timbre a −4, 0 y +4 semitonos (LIVE) | centro del espectro en el armónico 4,5, 5,5 y 6,8; la nota no se mueve más de 0,1 semitonos |
| Vibrato propio al 100 % (LIVE) | 0,9 semitonos de lado a lado, sin moverse al empezar la nota |
| Timbre a −4, 0 y +4 semitonos (Pista) | armónico 4,2, 5,8 y 6,9; misma nota y mismo nivel |
| Vibrato propio al 100 % (Pista) | 0,9 semitonos; al reabrir el proyecto suena igual |
| Banco musical de la PoC-6, frente a la 0.12.1 | mismos resultados musicales; el arreglo gasta los mismos ciclos de CPU, dentro del ruido |
| Cuatro instancias con una voz en solo cada una | suman exactamente lo mismo que una |
| Reservas de memoria en `processBlock` | 0 en 2.000 bloques |
| CPU con 4 voces en LIVE | 1,9 a 3,4 % de un núcleo; hasta 7,5 % con el PC cargado |
| Canción de 4 min en Pista | lista en 22,5 a 32,8 s; retocar una nota, 0,24 a 0,26 s |

Salvo la primera fila, son tonos y melodías sintéticas. **Nadie ha escuchado todavía el timbre ni el vibrato nuevos.** Con el PC al 100 % por otros programas, la canción de 4 minutos llegó a 76 s, y la versión anterior, medida a la vez, a 74 s. En esas condiciones, dos límites de tiempo del banco fallan igual en las dos versiones: 200 acordes con todas sus alternativas (KI-019) y el pico de una decisión en LIVE.

## Fallos encontrados al probar
- La visita guiada tapaba las alternativas que explicaba. Corregido.
- El contador de reservas de las pruebas sumaba las de otros hilos y daba un falso aviso. Ahora cuenta por hilo.

## Instalador
Probado en una carpeta aislada, sobre la 0.11.1: 10 de 10 comprobaciones.

## Ableton Live 12, con la 0.13.0 instalada (28-12-2026)
Proyectos propios de prueba: ocho tonos con un acorde por compás y una voz real, salida STEMS, H1 con timbre +3 y H4 con −3.

| Qué | Resultado |
|---|---|
| Alternativas por acorde (Am: B, Fa: C, Sol: D), LIVE y Pista | cada voz canta la nota mostrada, a ±2 cents, también con el timbre cambiado; sin choques ni cruces |
| Exportar, guardar, reabrir y exportar otra vez, LIVE | idéntico bit a bit en las 4 voces |
| Lo mismo en Pista | mismas notas y elecciones; H1 y H4 idénticas; H2 y H3 difieren a −37 y −44 dB (KI-026) |
| Favorita, soltar todos, deshacer y rehacer | bien |
| Mute, solo, mapa de voces, menú de presets y cargar «Coro soul» | bien |
| Cambiar el tamaño de la ventana | bien, de 1,14 a 0,85 aproximadamente |
| Pista abierta sin haber reproducido nunca con acordes escritos | acordes corridos dos compases hasta el primer Play (KI-025) |

Durante la prueba pareció que «Carácter», «Acordes» y «Alternativas» no se abrían. No era del plugin: otra ventana, invisible en las capturas, tapaba esos botones y recibía los clics.

No se ha probado «Guardar como…» de los presets en Live, ni la 0.13.0 con MASTER LINK conectado y los acordes de Live.

### Con la 0.13.1 (28-12-2026)
| Qué | Resultado |
|---|---|
| El mismo proyecto, abierto sin reproducir y con el cursor en 6.4.3 | acordes en su sitio desde 0:00, y siguen igual tras el Play |
| Mismas alternativas, guardar, reabrir y exportar | H1, H3 y H4 idénticas; H2, idéntica salvo la frase de Sol (otra fase, mismo timbre a 0,01 dB) y un resto a −72 dB en la siguiente |

## Sin hacer
(La primera línea y la auditoría se hicieron en la 0.14.0: `ETAPA12_AUDITORIA.md`.)

- Confianza de cada nota en el editor (RF-UI-02), consonantes por voz (RF-VOC-06), archivo de referencia en el Standalone (RF-HOST-06) y avanzar los acordes a mano sin transporte (RF-PRG-05).
- Comparar 2–3 distribuciones de ventana (D-091).
- Auditoría: sesión de 2 horas, ASan, RTSan y pluginval.
- Otros DAW y macOS.
