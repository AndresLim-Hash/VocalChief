# VocalChief: dependencias de terceros (D-043)

Cada dependencia lleva su LICENSE en su carpeta. La licencia se comprueba al importarla.

| Dependencia | Versión | Ubicación | Licencia | Uso | Verificado |
|---|---|---|---|---|---|
| JUCE | 9.0.4 | `external/JUCE` (submódulo, mismo commit que apeSCape) | AGPLv3 / comercial; uso interno con plan Starter | Framework del plugin y la Standalone | Etapa 3 |
| clap-juce-extensions | commit de apeSCape | `external/clap-juce-extensions` (submódulo) | MIT | Formato CLAP | Etapa 1 |
| Signalsmith Stretch | 1.4.0 | `external/signalsmith-stretch-1.4.0` | MIT (© 2022 Geraint Luff / Signalsmith Audio Ltd.) | Shifter STUDIO (`src/core/voice/HqShifter.h`, PoC-4) | `LICENSE.txt` leído el 21-12-2026 |
| Signalsmith Linear | 0.6.4 | `external/signalsmith-linear-0.6.4` | MIT (© 2025 Signalsmith Audio) | FFT/STFT que usa Signalsmith Stretch | `LICENSE.txt` leído el 21-12-2026 |

Signalsmith se copió de la copia publicada en ReAnima (`Reanima/external/`, solo lectura), la misma versión que usa ese proyecto.
