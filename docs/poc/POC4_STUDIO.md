# PoC-4: shifter STUDIO de alta calidad

**Rama:** `experimental/poc-4` · **Código:** `src/core/voice/HqShifter.h`, modo `hq` de `tests/poc/PocReal.cpp` · **Datos completos:** `resultados_poc4.md`

**Criterio (roadmap):** latencia medida y calidad con saltos ≥ 5ª frente a PSOLA. Fija la parte del shifter en `L_studio` (D-037).

## Qué se ha construido

`HqShifter` es una instancia mono de **Signalsmith Stretch 1.4.0** (MIT) por voz. Solo transpone, sin estirar el tiempo. Tiene tres piezas:

- **Formantes:** la corrección propia de la librería (`setFormantFactor(1, true)`), guiada con la F0 de la lead (`setFormantBase(f0/sr)`, desde el detector LIVE causal).
- **Nivel:** la corrección de formantes pierde de 3 a 6 dB al subir (medido). Una igualación lenta de potencia frente a la entrada retrasada (250 ms, ganancia entre ×0,5 y ×2 y suavizada) deja el nivel en ±0,4 dB.
- **Bloque:** 80 ms con salto de 20 ms (`Quality::Short`). Hay presets de 120 ms (por defecto de la librería) y de 140 ms (barato) para comparar.

La latencia es fija y la declarada coincide con la medida por correlación (tabla de latencias).

Se probó también una corrección propia por **transferencia de envolvente cepstral** después de Signalsmith y **se descartó**. Con la métrica LPC independiente no mejoraba la corrección de la librería, y añadía de 46 a 93 ms de latencia, duplicaba la CPU y producía errores de nivel de hasta −12 dB. Su ventaja aparente en la LSD cepstral se debía a que mide con el mismo estimador que usa.

## Material y medida

- Voz real: **Vocadito** (40 pistas, 13,6 min, 44,1 kHz) y **Dagstuhl DYN** (8 pistas, 18,8 min, 22,05 kHz).
- Para cada pista y método se generan 8 intervalos: −3, +4, −5, +7, −7, +9, +12 y −12, con 4 voces a la vez.
- **Afinación:** detector de referencia sobre la salida alineada. El "suelo" es la entrada sin desplazar: tiene un 1,8–2,1 % de errores de más de 50 c que no se deben al shifter.
- **Formantes:** LSD de envolvente frente a la entrada, en dos versiones:
  - cepstral;
  - **LPC**, independiente de cualquier método probado. Es la que se usa para las conclusiones.

  "Remuestreo" es la LSD de no conservar formantes, es decir, el efecto ardilla.
- **Claridad:** pico NSDF medio de la salida, como medida aproximada de armonicidad o limpieza.
- **CPU:** un hilo, 4 voces, en la CPU de pruebas.

## Resultados (registro natural, formantes guiados y nivel)

### Latencia y CPU

| Método | Latencia declarada = medida | CPU 4 voces, 44,1 kHz |
|---|---|---|
| PSOLA Nearest (LIVE) | 4,7–5,0 ms | 2,4 % |
| Signalsmith 120 ms (preset por defecto) | 120,0 ms | 6,2 % |
| **Signalsmith 80 ms (elegido)** | **80,0 ms** | **6,2 %** |
| Signalsmith barato | 140,0 ms | 4,8 % |
| Signalsmith 60 ms (prueba aparte, 6 pistas) | 60,0 ms | 6,2 % |

Con 60 ms empieza a perder afinación (mediana de 3–5 c y de 1 a 2 puntos menos en ≤ 20 c). 80 ms queda igual o mejor que 120 ms en formantes y > 50 c, con una mediana algo mayor (de 3 a 4 c, inaudible).

### Afinación: tramas con más de 50 c de error (suelo del medidor: 1,8 % / 2,1 %)

| Intervalo | PSOLA Vocadito | **SS 80 Vocadito** | PSOLA Dagstuhl | **SS 80 Dagstuhl** |
|---|---|---|---|---|
| −3 | 4,0 % | 2,2 % | 2,6 % | 3,5 % |
| +4 | 4,4 % | 2,7 % | 2,5 % | 4,3 % |
| −5 | 4,6 % | 2,5 % | 2,8 % | 4,2 % |
| +7 | 6,6 % | 3,1 % | 3,6 % | 5,0 % |
| −7 | 5,2 % | 3,3 % | 2,7 % | 4,2 % |
| +9 | 7,1 % | 3,7 % | 4,5 % | 4,8 % |
| **+12** | **13,5 %** | **4,8 %** | **8,2 %** | **3,2 %** |
| −12 | 5,3 % | 7,1 % | 2,3 % | 3,4 % |

- **Hacia arriba**, PSOLA empeora con el intervalo. A +12, sus errores son casi todos "octava abajo" (17 447 tramas en Vocadito): el subharmónico de PSOLA (KI-002), que ahora se ve con voz real a partir de una octava. Signalsmith se mantiene estable.
- En Dagstuhl (voces de coro muy limpias, sin efectos), PSOLA es mejor que Signalsmith en los intervalos pequeños y hacia abajo.
- Sin corrección de formantes, Signalsmith está en el suelo del medidor en todos los intervalos (1,6–2,3 %). Con la corrección, sube al 3,2–5,0 % en Dagstuhl, casi todo en lecturas "octava abajo" (KI-011).

### Formantes (LSD LPC frente a la entrada; menos es mejor)

| Intervalo | PSOLA | **SS 80 + formantes** | SS sin formantes (≈ remuestreo) |
|---|---|---|---|
| −12 | 0,59–0,81 dB | 2,42–2,70 dB | 8,0–8,4 dB |
| −7 | 0,58–0,81 dB | 2,26–2,31 dB | 6,8–8,2 dB |
| +7 | 2,27–2,71 dB | 2,53–2,63 dB | 7,2–7,4 dB |
| +12 | 2,65–2,97 dB | 3,00–3,38 dB | 8,6–8,9 dB |

- Hacia arriba, PSOLA y Signalsmith conservan el timbre igual de bien.
- Hacia abajo, PSOLA es claramente mejor: conserva la forma de onda de cada periodo.
- Sin la corrección, Signalsmith es una voz ardilla o de gigante.

### Claridad (armonicidad de la salida)

Hacia arriba, Signalsmith da 0,966–0,980 frente a 0,937–0,975 de PSOLA. En −12 baja a 0,88–0,94, peor que PSOLA (0,92–0,97).

## Conclusión

- **Criterio de latencia: cumplido.** Medida = declarada en todas las variantes. Signalsmith 80 ms aporta **80 ms a `L_studio`**, a la que se suma el look-ahead de decisión.
- **Criterio de calidad con saltos ≥ 5ª: cumplido en parte.**
  - Signalsmith gana claramente en los saltos ascendentes grandes (+9 y +12): reduce a la mitad o a un tercio los errores de afinación, conserva los formantes igual que PSOLA y suena más armónico.
  - En los saltos descendentes, PSOLA conserva mejor el timbre y, en voces limpias, también la afinación.
  - **Ninguno es mejor en todo.**
- **Resultado (25-12-2026, D-073):** el usuario elige el HQ como único motor de STUDIO. La propuesta siguiente queda descartada.
- **Propuesta (D-060, descartada):** un shifter STUDIO **híbrido por voz** según el intervalo:
  - Signalsmith cuando la voz sube ≥ +7;
  - PSOLA Nearest en el resto, retrasado hasta `L_studio` para que todas las voces queden alineadas.

  Cambiar de método dentro de una nota se hace con un fundido (Etapa 9). Hay que **validarlo de oído** con los WAV.
- **WORLD no se ha evaluado:** no está en local y descargarlo requiere aprobación. Solo sería necesario si la escucha descarta ambos métodos en algún caso.

## Escucha

WAV en `poc_audio/PoC4_<dataset>_<grave|media|aguda>_<pista>.wav`, 6 archivos. Orden de cada archivo:

1. Original.
2. Para cada intervalo +7, +12, −7 y −12: PSOLA y después Signalsmith 80 ms con formantes y nivel.

Cada fragmento dura 10 s, separado por 0,6 s de silencio. Conviene fijarse en:

- PSOLA a +12: aspereza o subharmónico;
- Signalsmith a −7 y −12: timbre y "fase";
- ataques: Signalsmith los suaviza a escala de 20 ms.

### Resultado de la escucha (usuario, 25-12-2026)
STUDIO, PSOLA frente a HQ. Un solo oyente, sin ocultar el método y un fragmento por voz:

| Voz | +7 | +12 | −7 | −12 |
|---|---|---|---|---|
| Solista grave | Igual | Igual | Igual | **PSOLA** |
| Solista media | Igual | Igual | Igual | Igual |
| Solista aguda | Igual | **HQ** | **HQ** | **PSOLA** |
| Coro grave | Igual | Igual | Igual | **PSOLA** |
| Coro media | **PSOLA** | Igual | **PSOLA** | **PSOLA** |
| Coro aguda | **HQ** | **HQ** | **HQ** | **HQ** |

- Total: HQ 6, PSOLA 6, Igual 12.
- **A −12 gana PSOLA** (4 de 6; HQ 1, Igual 1). Coincide con la medida de timbre (KI-012).
- En el resto de saltos: HQ 5, PSOLA 2, Igual 11. El HQ destaca en las voces agudas.
- Consecuencia: D-074 (propuesta) matiza D-073 solo para la octava abajo.
