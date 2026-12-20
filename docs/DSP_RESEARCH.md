# VocalChief — Investigación DSP, musical y tecnológica

Este documento es el punto de entrada a la investigación. Para no duplicar contenido, el detalle completo está en el informe de la Etapa 1:

- **Informe completo:** [`reports/VocalChief investigación Etapa 1.md`](<../reports/VocalChief investigación Etapa 1.md>). Incluye la comparativa por áreas, la tabla de viabilidad, los riesgos, la recomendación técnica, los candidatos para las pruebas de concepto, las decisiones que conviene revisar, los huecos y la bibliografía.
- **Notas de investigación con fuentes**, en `research_notes/VocalChief investigación Etapa 1/`:
  - `armonizacion_vocal.md`
  - `deteccion_f0.md`
  - `reconocimiento_armonico.md`
  - `transformacion_vocal_dsp.md`
  - `generacion_vocal_neuronal.md`
  - `mercado_armonizadores.md`
  - `librerias_y_licencias.md`
  - `formatos_daw_y_datasets.md`

Etiquetas de evidencia que se usan en todo el material: **Medido**, **Fabricante**, **Foro**, **Inferencia** y **No verificado**.

## Conclusiones vigentes (Etapa 1, 21-12-2026)

1. **LIVE se hace con DSP y STUDIO puede usar IA.** Ninguna conversión de voz cantada neuronal publicada baja de unos 50 ms; las documentadas están entre 90 y 430 ms. Por eso el modo LIVE se construye con detección de pitch temporal (MPM/YIN) y un PSOLA propio que analiza una sola vez la lead y alimenta las 4 voces. En STUDIO entran Signalsmith Stretch (MIT), WORLD, SwiftF0 y, como capa opcional, VOICE CLONE e INDEPENDENT VOICE neuronales.
2. **Límite físico en las voces graves.** Detectar el pitch y aplicar PSOLA requiere unos 2 periodos de la nota: unos 24 ms para un E2. Una latencia ≤ 10 ms solo es natural en registros medios y agudos, así que se propone revisar D-007.
3. **Hay que separar la latencia de audio de la latencia de decisión armónica.** La decisión sobre la nota y el acorde puede llegar decenas de milisegundos o un beat más tarde sin que se oiga.
4. **El motor armónico es el diferenciador y es barato en CPU.** Funciona con una función de coste de voice leading (L1 de Tymoczko y reglas por estilo):
   - búsqueda greedy o beam en LIVE;
   - Viterbi en STUDIO;
   - 4 perfiles deterministas para las alternativas por acorde.

   Ningún competidor revisado ofrece alternativas por acorde ni stems por voz en tiempo real.
5. **Fiabilidad de la detección de acordes.**
   - Con el instrumental por sidechain es razonable: los mejores modelos offline aciertan un 82–87 % en mayor/menor, y en tiempo real la decisión debe tomarse al ritmo del beat.
   - Desde la voz sola no se puede deducir el acorde (en torno al 50 %); la tonalidad sí.
6. **El mayor riesgo es la integración con el DAW, no los algoritmos.** Los puntos delicados son:
   - el MIDI que llega a un efecto de audio;
   - las salidas múltiples;
   - los cambios de latencia en caliente;
   - Logic, que exige un AU de tipo `aumf`;
   - CLAP con entrada mono y salida estéreo.
7. **Licencias: política permisiva por defecto.** Rubber Band, aubio, Essentia, Chordino/NNLS y los vocoders de openvpi solo se usarán como referencia de laboratorio. Los pesos de los modelos y los datasets se inventarían igual que el código.
