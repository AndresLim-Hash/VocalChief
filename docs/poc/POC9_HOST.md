# PoC-9: Host/DAW (Ableton Live 12 Suite, Windows)

Rama `experimental/poc-9`. Objetivo: comprobar en el DAW objetivo (D-047), antes de construir nada encima, los riesgos de host:
- R1: MIDI hacia un efecto de audio;
- R2: sidechain;
- R3: salidas H1–H4;
- latencia declarada.

El plugin esqueleto no armoniza todavía. Cada voz Hn suena como un **tono senoidal de prueba** en la nota MIDI que le corresponde, y la ventana muestra en vivo lo que llega del host.

## Parte automática (VcHostTests)
`build.bat VcHostTests` y después `build\VcHostTests_artefacts\Release\VcHostTests.exe`. Cubre:
- layouts aceptados y rechazados;
- latencia declarada = medida para 0/480/1024/2048/4096, también en bypass;
- la latencia solo cambia con el transporte parado;
- canal MIDI n → Hn y modo "un canal por altura";
- STEMS con H1–H4 y respaldo a MIX sin ellas;
- independencia del troceo (bloques de 1 a 700);
- 0 reservas de memoria en `processBlock`;
- estado guardado y recuperado;
- bloques de 0 muestras y mayores que el anunciado.

## Parte manual en Ableton (rellenar)
Instalación: copia `build\VocalChief_artefacts\Release\VST3\VocalChief.vst3` en `C:\Program Files\Common Files\VST3\` y pulsa *Rescan* en Ableton.

| # | Prueba | Cómo | Esperado | Resultado |
|---|---|---|---|---|
| A1 | Carga | Pon VocalChief en una pista de audio con voz | Se abre la ventana de diagnóstico y el formato aparece como VST3 | ✅ Carga como VST3 a 48 kHz y bloque de 256; la lead llega en estéreo |
| A2 | MIDI hacia el efecto | Crea una pista MIDI, "MIDI To" → la pista de audio → VocalChief. Toca un acorde | "Notas recibidas" sube; suenan tonos en H1–H4 | ✅ Pista MIDI → VocalChief: 32 notas recibidas. suenan las cuatro voces |
| A3 | Canales 1–4 | Cuatro clips MIDI en los canales 1–4 (o un clip MPE) | Cada canal enciende su Hn | ✅ El mismo acorde enviado al canal 1, 2, 3 y 4 enciende solo H1, H2, H3 y H4 |
| A4 | Un canal por altura | Prueba → MIDI directo = "Un canal por altura". Toca un acorde de 4 notas | H1 = la nota más aguda … H4 = la más grave | ✅ Do–Mi–Sol–Si: H1 = Si4, H2 = Sol4, H3 = Mi4, H4 = Do4 |
| A5 | Sidechain | ¿Aparece un selector de sidechain en el dispositivo? Si aparece, envía otra pista | "Sidechain" muestra canales y nivel | ✅ Aparece el selector. Con otra pista: 2 canales y señal a −25 dBFS |
| A6 | Salidas H1–H4 | Salida = STEMS. En otra pista de audio, "Audio From" → la pista con VocalChief → ¿aparecen H1…H4? | Si aparecen, cada pista recibe su voz y la principal solo la lead. Si no aparecen, la ventana avisa del respaldo a MIX | ✅ H1–H4 aparecen en «Audio From». Con H1 elegida, la pista recibe el tono (−18 dB). **Live activa cada salida solo cuando una pista la usa** (0 de 4 → MIX con aviso; 1 de 4 → STEMS): KI-017. Con las cuatro conectadas (4 de 4), cada pista recibe solo su nota (−18 dB) y la principal, solo la lead (diferencia −96 dB) |
| A7 | Latencia | Latencia = 2048 con el transporte en marcha | Aviso "Se aplicará al parar"; al parar cambia la latencia declarada | ✅ Con 4096 (no 2048): aviso «Se aplicará al parar» en marcha; al parar declara 4096 y Live lo muestra (85,3 ms) |
| A8 | Compensación | Duplica la pista sin plugin y comprueba la fase o el clic contra la que tiene VocalChief a 2048 | Las dos alineadas (PDC) | ✅ Medido en el audio exportado: 0 muestras de diferencia con la pista sin plugin, a 4096 |
| A9 | Bypass | Desactiva el dispositivo con latencia 2048 | No hay salto de tiempo de la lead | ✅ Exportado con el dispositivo desactivado a 4096: idéntico a la pista sin plugin. No se probó conmutarlo en marcha |
| A10 | Exportar | Exporta el audio | "Render offline" = sí durante la exportación; los tonos aparecen en el archivo | ✅ «Render offline» = sí al exportar; los cuatro tonos están en el archivo |
| A11 | Guardar | Guarda el proyecto, ciérralo y ábrelo | Salida, MIDI y latencia se recuperan | ✅ Guardado, cerrado y reabierto: salida, MIDI, latencia, sidechain y las pistas de H1–H4 se recuperan |

Lo que salga de A2, A5 y A6 decide D-038/D-039. Si Ableton no expone las salidas H1–H4 o el sidechain en VST3, la Etapa 11 usará la alternativa prevista en `AUDIO_ROUTING_SPEC.md`: instancias por voz con determinismo.

## Estado (21-12-2026)
- Compilan VST3, CLAP y Standalone (MSVC 14.51, Release, JUCE 9.0.4).
- `VcHostTests`: **42 correctas, 0 fallos**.
- Ventana de diagnóstico revisada con captura (`VcHostTests --snapshot <png>`).
- **Limitación conocida del esqueleto:** un bloque más de 4 veces mayor que el anunciado en `prepareToPlay` sale en silencio, porque no se reserva memoria en el audio. El motor real (Etapa 5) troceará internamente.
- **25-12-2026, Ableton Live 12:** A1, A2, A5 y A6 correctas, vistas en la pantalla del usuario. MIDI, sidechain y multisalida funcionan en VST3: D-038 y D-039 se mantienen y en Live no hace falta la alternativa de una instancia por voz.
- **A1–A11 completas en Ableton Live 12 (VST3).** Proyecto y audios de la prueba en `data/ableton_prueba` (fuera de git). Sin probar: conmutar el bypass en marcha y otros DAW.
