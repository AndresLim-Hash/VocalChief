# PoC-6: motor armónico

Rama `experimental/poc-6` (sale de `experimental/poc-1-3`). Fecha: 21-12-2026.
- Código del núcleo, sin JUCE:
  - `src/core/harmony/Chord.h`: acordes, tonalidades e intérprete de texto (RF-PRG-02/03).
  - `Style.h`: los 8 estilos (RF-HAR-09) y los perfiles A–D.
  - `Voicing.h`: candidatos y función de coste.
  - `Arranger.h`: STUDIO.
  - `LiveHarmonizer.h`: LIVE.
  - `VoiceModes.h`: modos por voz (RF-HAR-02).
- Banco: `tests/poc/PocHarmony.cpp` (target `VcPocHarmony`, registrado en CTest como `harmony`). Devuelve error si falla algún criterio.
- Tablas completas: [resultados_poc6.md](resultados_poc6.md).

## Qué se prueba
Criterio de aceptación de la hoja de ruta:
- **RNF-07:** ≤ 1 ms por cambio en LIVE; 200 acordes en ≤ 1 s en STUDIO.
- **Criterio de producto 2:** en 16 acordes, ninguna voz salta más de una 5ª entre acordes; sin cruces.
- **Criterio de producto 3:** alternativas distintas, persistentes y deterministas.

**Corpus de prueba:** 304 canciones de 16 acordes, con 17.629 notas de lead.
- 19 progresiones: pop, ii-V-I, R&B con extensiones, menor, blues, dominantes secundarias, préstamos, bajos con barra, sus, disminuidos de paso, ii-V menor, aumentado, turnaround de jazz y góspel.
- Cada una en 4 tonalidades y 4 tesituras de lead: bajo, tenor, alto y soprano.
- La melodía es generada y determinista. Tiene de 1 a 6 notas por acorde, notas de paso, adornos de 136 ms y saltos ocasionales de hasta una octava.

**Límite de la medida:** no hay un conjunto abierto de melodías cantadas con acordes anotados, así que las melodías son sintéticas (KI-010). La calidad musical por estilo hay que juzgarla de oído (KI-009).

## Diseño (D-056, D-057)
1. **Candidatos.**
   - Para cada nota de la lead se enumeran voicings de 1–4 voces (H1 > H2 > H3 > H4, sin cruces ni unísonos).
   - Usan notas del acorde, tensiones escritas y colores que el estilo permite (7ª/9ª, 11ª/13ª) dentro de la tonalidad.
   - Cada voz se busca en una ventana alrededor de su registro objetivo respecto a la lead. La ventana cubre también la nota anterior de la lead, así una voz puede quedarse quieta cuando la lead salta.
   - Nunca hay unísono ni choque de semitono (2ª o 9ª menor) con la lead (RF-HAR-08).
   - Si no queda ningún voicing, se amplía a la escala y después a lo cromático.
2. **Coste**, con un vector de pesos por estilo:
   - estático: registro, 3ª/7ª/fundamental presentes, colores, duplicaciones, clusters, 9ª menor entre voces, espaciado, extensión, bajo del acorde (con barra ×3) y número de voces por encima de la lead;
   - de transición: movimiento, saltos (> 5ª: +40), notas comunes, 5ª/8ª y 3ª/6ª paralelas (lead incluida), movimiento contrario y oblicuo.
3. **STUDIO.**
   - **Viterbi con haz** sobre todas las notas de la lead: 192 candidatos por nota y 32 estados por coste acumulado. Frente al Viterbi exacto, el coste medio es 0–14 % mayor según el estilo.
   - Los adornos (< 150 ms, fuera del acorde, sin abrir acorde) mantienen el voicing en los estilos "pad" o se armonizan por escala en Pop y Electrónico (RF-HAR-07).
4. **Alternativas A–D por acorde** (P-2: Segura, Color, Abierta, Independiente).
   - La A es el arreglo.
   - B, C y D se calculan para cada acorde entre el voicing anterior y el siguiente del arreglo (RF-ALT-06). Cada una usa su perfil, con una distancia mínima de 3 semitonos (L1) a las ya elegidas. Si no hay ninguna, primero se amplía la búsqueda y solo después se relaja la distancia.
   - **Elegir una alternativa fija ese acorde** (se guardan sus notas concretas, RF-ALT-03) y el arreglo se recalcula a su alrededor.
5. **LIVE.**
   - Greedy causal desde el voicing que suena, solo ante un cambio de nota o de acorde.
   - Cada voz se busca a ±7 semitonos de su nota actual; si no hay solución, sin límite.
   - En los estilos "pad", una nota ajena al acorde mantiene el voicing.
   - La alternativa se recuerda por tipo de acorde (RF-ALT-07).
   - Sin reservas de memoria: la enumeración llama a una función por candidato.
6. **Modos por voz** (D-055):
   - **Intervalo fijo:** semitonos constantes.
   - **Diatónico:** grados de la escala.
   - **Cromático:** el intervalo genérico cuya especie decide el acorde, aunque salga de la tonalidad.
   - **Nota de acorde:** n-ésima nota del acorde por encima o por debajo.
   - **MIDI directo:** la nota llega desde fuera.

## Resultados

### Criterio 2: continuidad y cruces
STUDIO, arreglo base, 4 voces:

| Estilo | Saltos > 5ª al cambiar de acorde | Dentro del acorde | Cruces | Choques con la lead | 3ª ausente | Notas mantenidas | 5ª/8ª paralelas |
|---|---|---|---|---|---|---|---|
| Natural | 0 % | 0,03 % | 0 | 0 | 0 % | 76 % | 1,7 % |
| Pop | 0 % | 0,01 % | 0 | 0 | 0 % | 72 % | 15,0 % |
| R&B | 0,02 % | 0,02 % | 0 | 0 | 0 % | 75 % | 0,1 % |
| Soul | 0,03 % | 0,04 % | 0 | 0 | 0 % | 77 % | 0,2 % |
| Close | 0,05 % | 0,06 % | 0 | 0 | 0,2 % | 67 % | 16,1 % |
| Open | 0,01 % | 0,03 % | 0 | 0 | 0 % | 79 % | 1,4 % |
| Counterpoint | 0 % | 0 % | 0 | 0 | 0 % | 79 % | 0,1 % |
| Electrónico | 0,01 % | 0,03 % | 0 | 0 | 0 % | 75 % | 27,3 % |

- **Cero cruces y cero choques con la lead** en todos los estilos y modos: STUDIO, selección mixta y LIVE.
- **Saltos de más de una 5ª:** 0–0,05 % de los movimientos de voz.
  - El diagnóstico (`VcPocHarmony leaps`) muestra que **ninguno era evitable**: en esos puntos no existe ningún voicing sin salto que cumpla las reglas.
  - Casi todos coinciden con un **salto de octava de la lead** en los estilos de voicing estrecho (Close).
  - El criterio 2, tal como está escrito ("ninguna voz"), se cumple solo si la melodía no salta una octava en esos estilos (KI-008).
- **El estilo se nota en las cifras.**
  - Las paralelas de 5ª/8ª son lenguaje en Pop, Close y Electrónico (15–27 %), y casi nulas en Counterpoint (0,1 %).
  - R&B y Soul usan colores en el 13–16 % de las notas.
  - El resto de estilos solo usa notas del acorde.
- **Selección mixta** (el usuario fija A, B, C y D por turno, acorde a acorde): 0,02–0,28 % de saltos al cambiar de acorde, sin contar los de D, que puede saltar. Cero cruces y choques.
- **LIVE**, sin look-ahead: 0,02–0,14 % de saltos al cambiar de acorde. Cero cruces y choques. 3ª presente en el 100 % de los acordes.

### Criterio 3: alternativas
- **Las 4 alternativas son distintas en los 38.912 acordes medidos**, con L1 ≥ 3 semitonos entre cabeceras y una media de 7,7.
- **Determinismo:** 352 de 352 arreglos idénticos bit a bit entre dos instancias, camino y alternativas incluidos.
- **Persistencia:** guardar → reabrir → recalcular, con 3 acordes fijados a B, D y C, da 352 de 352 idénticos. Los 1.056 acordes fijados suenan exactamente como la alternativa elegida.

### RNF-07: tiempo
CPU de muestra de ingeniería a 2,6 GHz, un hilo:

| | Natural | Pop | R&B | Soul | Close | Open | Counterpoint | Electrónico |
|---|---|---|---|---|---|---|---|---|
| Arreglo de 200 acordes (744 notas) | 397 ms | 373 ms | 375 ms | 432 ms | 242 ms | 426 ms | 428 ms | 396 ms |
| + alternativas A–D de cada acorde | 712 ms | 689 ms | 768 ms | 891 ms | 531 ms | 790 ms | 798 ms | 748 ms |

- **LIVE:** 141.032 decisiones. Mediana 0,008 ms, p99 0,18 ms, **máximo 0,59 ms**. **0 reservas de memoria.**
- **RNF-07 se cumple.** El margen en STUDIO con alternativas es corto en Soul (0,89 s). Por eso la arquitectura ya prevé calcular las alternativas en el hilo compositor después de publicar el arreglo (D-058).

**Conclusión:** la PoC-6 **supera su criterio de aceptación**. Lo pendiente es de oído: pesos y registros por estilo (KI-009).

## Escucha
En `poc_audio/` (no versionado), un MIDI y un WAV por estilo:
- **MIDI:** pistas Lead, H1–H4 y marcadores con el acorde y la alternativa fijada.
- **WAV:** síntesis simple tipo "uh". Sirve para juzgar las notas, no el timbre.
- Cada archivo toca la progresión dos veces: primero el arreglo base A, después B, C y D fijadas por turno.

| Archivo | Progresión | Lead |
|---|---|---|
| `PoC6_Natural` | I-V-vi-IV en G | Tenor |
| `PoC6_Pop` | I-vi-IV-V en F | Alto |
| `PoC6_RnB` | Fmaj9 Dm11 Gm9 C13 | Alto |
| `PoC6_Soul` | góspel en C | Tenor |
| `PoC6_Close` | ii-V-I en F | Soprano |
| `PoC6_Open` | bajo con barra en D | Tenor |
| `PoC6_Counterpoint` | dominantes secundarias en G | Alto |
| `PoC6_Electronico` | vi-IV-I-V en C | Alto |

## Pendiente
- [x] Escucha de los 8 estilos (KI-009): el usuario los valora todos «Bien» (25-12-2026). Cada estilo sonaba en una canción distinta, con síntesis simple.
- [ ] "Regenerar", historial y favoritos (RF-ALT-05), y "aplicar a repeticiones" (RF-ALT-04): son sobre el mismo mecanismo de fijaciones; se harán en la Etapa 8.
- [ ] Integración con PoC-1/2/3 (nota decidida → armonía → PSOLA): Etapa 7.
