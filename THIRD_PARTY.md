# VocalChief: dependencias de terceros (D-043)

Cada dependencia lleva su LICENSE en su carpeta. La licencia se comprueba al importarla.

| Dependencia | Versión | Ubicación | Licencia | Uso | Verificado |
|---|---|---|---|---|---|
| JUCE | 9.0.4 | `external/JUCE` (submódulo, mismo commit que apeSCape) | AGPLv3 / comercial; uso interno con plan Starter | Framework del plugin y la Standalone | Etapa 3 |
| Steinberg ASIO SDK (cabeceras) | la de JUCE 9.0.4 | `external/JUCE/modules/juce_audio_devices/native/asio` | Steinberg ASIO o GPLv3 | Interfaces ASIO en el programa independiente (0.14.0) | `LICENSE.txt` leído el 28-12-2026 |
| clap-juce-extensions | commit de apeSCape | `external/clap-juce-extensions` (submódulo) | MIT | Formato CLAP | Etapa 1 |
| Signalsmith Stretch | 1.4.0 | `external/signalsmith-stretch-1.4.0` | MIT (© 2022 Geraint Luff / Signalsmith Audio Ltd.) | Shifter STUDIO (`src/core/voice/HqShifter.h`, PoC-4) | `LICENSE.txt` leído el 21-12-2026 |
| Signalsmith Linear | 0.6.4 | `external/signalsmith-linear-0.6.4` | MIT (© 2025 Signalsmith Audio) | FFT/STFT que usa Signalsmith Stretch | `LICENSE.txt` leído el 21-12-2026 |
| ONNX Runtime | 1.32.0 | `data/onnxruntime` (fuera de git) | MIT (© Microsoft Corporation) | Modelos de acordes e INDEPENDENT en CPU (PoC-8); el plugin aún no lo enlaza | SHA-256 de la descarga oficial comprobado el 25-12-2026 |

Signalsmith se copió de la copia publicada en ReAnima (`Reanima/external/`, solo lectura), la misma versión que usa ese proyecto.

## Entrenamiento (fuera de git; no va en el binario)

| Recurso | Licencia | Uso | Verificado |
|---|---|---|---|
| GuitarSet v1.1.0 | CC BY 4.0 | Modelo de acordes | Zenodo 3371780, 21-12-2026 |
| Dagstuhl ChoirSet v1.2.3 | CC BY-NC-SA 4.0 | Modelo de acordes, evaluación | Zenodo 4618287 |
| GTSinger (canto) | CC BY-NC-SA 4.0 y condiciones propias (D-067) | CLONE e INDEPENDENT | Tarjeta y `dataset_license.md`, 22-12-2026 |
| M4Singer | CC BY-NC-SA 4.0 y condiciones propias (D-067) | CLONE e INDEPENDENT | Repositorio oficial, 22-12-2026; CRC del zip |
| VocalSet | CC BY 4.0 | CLONE e INDEPENDENT | Zenodo 10200775, 22-12-2026 |
| Choral Singing Dataset | CC BY-NC 4.0 | Evaluación de armonías reales; no se entrena con ellos (diafonía entre micros) | Zenodo 2649950, 22-12-2026 |
| ESMUC Choir Dataset v1.0.0 | CC BY-NC 4.0 | Evaluación de armonías reales; no se entrena con ellos (diafonía entre micros) | Zenodo 5848990, 22-12-2026 |
| Cantoría v1.0.0 | CC BY-NC 4.0 | Evaluación de armonías reales; no se entrena con ellos (diafonía entre micros) | Zenodo 5878677, 22-12-2026 |
| ContentVec (`lengyue233/content-vec-best`) | MIT según su tarjeta | Contenido de INDEPENDENT; **iría con el plugin** | 22-12-2026 |

Los modelos entrenados con datos NC son para uso privado (D-065).
