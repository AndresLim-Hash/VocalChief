# Librerías, frameworks y SDKs open-source/gratuitos para VocalChief (catálogo y licencias, dic. 2026)

> Contexto: plugin de armonías vocales en tiempo real, C++, VST3/AU/CLAP/Standalone, Win 10/11 y macOS Apple Silicon, 100 % local. Proyectos hermanos: JUCE + clap-juce-extensions + CMake/Ninja + MSVC. Producto ahora **cerrado, uso interno**; se señala qué bloquearía una futura venta comercial.
> Nota de método: la investigación se cortó a mitad por un límite de uso. Solo figuran como "Cited Findings" los datos que se verificaron con una fuente en esta sesión. Lo que viene de conocimiento previo y no se verificó está en "Gaps" marcado **[NO VERIFICADO]**.

## 1. Frameworks de plugin: ¿es JUCE la elección correcta?

### Takeaway
JUCE (ahora en la línea 9) sigue siendo la opción más práctica: tiene la misma licencia dual AGPLv3/comercial que JUCE 8 y un tier gratuito Starter hasta 20.000 USD de ingresos, que cubre de sobra el uso interno. CLAP **sigue sin ser nativo** en JUCE 9, así que se mantiene clap-juce-extensions (MIT). La alternativa con ventaja real es iPlug2 (licencia permisiva tipo zlib/MIT, CLAP nativo), pero perder el ecosistema y el código de ReAnima/apeSCape pesa más.

### Cited Findings
- **Licencia JUCE:** la página oficial dice que "JUCE is dual licensed under both the JUCE licence and the AGPLv3". Tiers: **Starter** gratis (ingresos/financiación ≤ 20.000 USD, perpetua, todas las funciones); **Indie** 40 USD/usuario/mes o 800 USD perpetua (≤ 300.000 USD); **Pro** 175 USD/usuario/mes (mínimo 12 meses) o 3.500 USD perpetua (sin límite); **Educational** gratis. La página se refiere al EULA de "JUCE 9" — [juce.com/get-juce](https://juce.com/get-juce/)
- El EULA de JUCE 8 (2024) introdujo un tier "Personal" más generoso y eliminó la obligación del splash screen. "Starter" es el nombre actual de ese tier — [JUCE 8 EULA](https://juce.com/legal/juce-8-licence/), [Foro JUCE: JUCE 8 EULA](https://forum.juce.com/t/archived-juce-8-eula/60947)
- Según un análisis de terceros, el LICENSE.md no cambia entre 8.0.15 y 9.0.4 ("dual-licensed under the AGPLv3 and the commercial JUCE licence") y el anuncio de JUCE 9 dice que precios y licencias son "identical to JUCE 8". La misma fuente afirma que la rama 8.x solo recibe parches de seguridad desde 2026-07-21 y que **JUCE 9 no trae CLAP nativo** pese a lo prometido en los roadmaps de 2024-2025 — [GitHub PR OpenSourcePedal #20](https://github.com/ArthurMateus/OpenSourcePedal/pull/20). Hay conflicto sobre la versión actual: otra fuente cita JUCE 9.0.7 (7 de diciembre) — [monody.ai blog](https://monody.ai/blog/can-claude-make-a-vst-plugin)
- **clap-juce-extensions:** licencia MIT, utilizable en proyectos cerrados; el README cita JUCE 6/7/8 y CLAP 1.0. Se declara "unofficial" y "not supported by the JUCE team", y dice que JUCE no se ha comprometido con CLAP. Sin releases etiquetadas; 190 commits, 14 issues y 5 PR abiertos — [GitHub free-audio/clap-juce-extensions](https://github.com/free-audio/clap-juce-extensions). Una fuente de terceros indica soporte para JUCE 9 desde el PR #178 — [OpenSourcePedal #20](https://github.com/ArthurMateus/OpenSourcePedal/pull/20)
- **VST3 SDK:** desde la versión 3.8 (nota de prensa del 29-10-2025) se distribuye bajo **MIT**; las licencias GPLv3 y la propietaria de Steinberg ya no se ofrecen. No obliga a publicar el código. Usar el nombre o logo "VST" es opcional, pero si se usa hay que seguir las reglas de marca de Steinberg — [Steinberg VST3 License](https://steinbergmedia.github.io/vst3_dev_portal/pages/VST+3+Licensing/VST3+License), [Nota de prensa VST 3.8](https://ocl-steinberg-live.steinberg.net/_storage/asset/819253/storage/master/Press%20Release%20-%202025-10-29%20-%20VST%203.8%20-%20EN.pdf), [Sound On Sound](https://www.soundonsound.com/news/steinberg-adopt-mit-license-vst3), [Steinberg FAQ Licensing](https://steinbergmedia.github.io/vst3_dev_portal/pages/FAQ/Licensing.html). Steinberg también abrió ASIO — [heise](https://heise.de/-10963451), [CDM](https://cdm.link/open-steinberg-vst3-and-asio/)
- **iPlug2:** licencia "liberal zlib-style", apta para código cerrado. Un mirror la lista como MIT, así que las descripciones difieren un poco — [iplug2.github.io](https://iplug2.github.io), [SourceForge mirror](https://sourceforge.net/mirror/iplug-2/). Soporta CLAP — [LibreArts: CLAP two years later](https://librearts.org/2024/11/clap-api-two-years-later/)
- **DPF:** framework C++ minimalista, descrito como ISC, que exporta LADSPA/DSSI/LV2/VST2/VST3/CLAP y JACK/standalone. Está orientado a Linux — [pistack comparativa 2026](https://www.pistack.xyz/posts/2026-09-29-juce-vs-iplug2-vs-dpf-cpp-audio-plugin-framework-comparison/) (fuente de terceros)
- **nih-plug (Rust):** exporta VST3 y CLAP. **No exporta AU**, según su README — [GitHub nih-plug](https://github.com/robbert-vdh/nih-plug)
- CLAP está soportado por iPlug2, CPLUG, DPF y NIH-plug — [LibreArts](https://librearts.org/2024/11/clap-api-two-years-later/)

### Inferences
- Para uso interno cerrado, el tier **Starter** de JUCE basta (no hay ingresos) y evita la AGPLv3. **No usar la vía AGPLv3** porque obligaría a liberar el código. Una venta futura por encima de 20.000 USD exigiría Indie o Pro: no es un bloqueo, solo un coste.
- Fijar la versión: o se sigue en la misma versión de JUCE que ReAnima/apeSCape, o se pasa a JUCE 9 comprobando que la versión fijada de clap-juce-extensions la soporta.
- nih-plug queda descartado: sin AU y obligaría a reescribir en Rust. DPF es poco natural en macOS/AU. iPlug2 solo compensaría si la licencia de JUCE se convirtiera en un problema.
- El VST3 SDK bajo MIT elimina el antiguo dilema GPLv3/acuerdo propietario. Una distribución comercial solo tiene que cuidar el uso de la marca "VST".

### Gaps
- No se confirmó en juce.com la versión exacta más reciente de JUCE 9 (las fuentes dan 9.0.4 y 9.0.7) ni la fecha de lanzamiento. Revisar las [releases en GitHub juce-framework/JUCE](https://github.com/juce-framework/JUCE/releases).
- No se verificó en el repo la fecha del último commit de clap-juce-extensions.
- **[NO VERIFICADO]** Licencia de nih-plug (se cree ISC). CLAP SDK (`free-audio/clap`) bajo MIT. AU SDK de Apple (AudioUnitSDK) bajo Apache-2.0.

## 2. DSP: pitch-shift, time-stretch, detección de pitch, FFT y SIMD

### Takeaway
Para las armonías en tiempo real, el mejor candidato permisivo es **Signalsmith Stretch** (MIT, header-only, preservación de formantes). **Bungee** (MPL-2.0) es una alternativa razonable. **Rubber Band** es GPL y su uso cerrado exige comprar licencia comercial, así que queda excluido bajo "solo gratis/abierto" en cualquier distribución. Para detección de pitch, **Q de cycfi** (MIT) es la opción natural. Hay que medir la latencia frente al objetivo LIVE de ≤ 10 ms: los stretchers por STFT suelen superarlo, y para LIVE probablemente haga falta un shifter propio en el dominio del tiempo (PSOLA/TD-PSOLA).

### Cited Findings
- **Signalsmith Stretch:** MIT, C++11, header-only, pitch-shift y time-stretch. Expone `inputLatency()`/`outputLatency()` y presets `presetDefault()`/`presetCheaper()`, y `configure()` acepta bloque e intervalo propios. Preserva formantes con `setFormantFactor()`/`setFormantBase()`, aunque según el autor es menos nítido que los métodos monofónicos tipo PSOLA y necesita una estimación aproximada de f0. Tiene un flag `splitComputation` para evitar picos de CPU. Depende de Signalsmith Linear y puede usar Accelerate, IPP o PFFFT como backend FFT. No hay versión etiquetada (116 commits) — [GitHub signalsmith-stretch](https://github.com/Signalsmith-Audio/signalsmith-stretch). Qt Multimedia lo usa y lo atribuye como MIT 1.0.0 — [Qt attribution](https://doc.qt.io/QT-6/qtmultimedia-attribution-signalsmith-stretch.html)
- **Bungee:** C++, time-stretch y pitch-shift, licencia **MPL-2.0**. Ofrece modo streaming integrable en JUCE y modo granular de "Lowest latency". Cada commit a main genera una release automática. Existe **Bungee Pro**, comercial y propietario, con optimizaciones NEON/SIMD — [GitHub bungee](https://github.com/bungee-audio-stretch/bungee)
- **Rubber Band Library:** GPL-2.0 o posterior. Distribuirlo con otros términos (código cerrado) exige licencia comercial de Breakfast Quay, que es perpetua y sin royalties, con opción sin atribución. El motor R3 ofrece la mejor calidad en voces pero consume mucha más CPU; R2 es más rápido. Incluye `RubberBandLiveShifter` para pitch-shift bloque a bloque en tiempo real. Las dependencias opcionales incluyen FFTW3 (GPL/comercial) e IPP (propietario) — [GitHub rubberband](https://github.com/breakfastquay/rubberband), [Licencia Rubber Band](https://breakfastquay.com/rubberband/license.html)
- **Q (cycfi):** librería DSP en C++ bajo MIT, en versión 1.0. Retiró el detector BACF (bitstream autocorrelation) y lo sustituyó por un algoritmo nuevo con detección de onset. En 2021 el autor anunció que cerraría el código de pitch, pero no llegó a hacerlo — [GitHub cycfi/q](https://github.com/cycfi/q), [README](https://raw.githubusercontent.com/cycfi/q/master/README.md)

### Inferences
- **Modo LIVE (≤ 10 ms):** Signalsmith Stretch y Bungee trabajan con ventanas STFT y su latencia de entrada más salida probablemente supera 10 ms con los presets por defecto. Hay que medirlo con `inputLatency()`/`outputLatency()`. La vía más probable para LIVE es un pitch-shifter PSOLA propio guiado por el detector de pitch de Q. Este último punto es una deducción que no está verificada.
- **Modo HQ/STUDIO:** Signalsmith Stretch con formantes es el candidato principal. Bungee sirve de segunda opción. MPL-2.0 es compatible con código cerrado siempre que se publiquen las modificaciones hechas a los propios archivos de Bungee.
- **Rubber Band:** bajo GPL no se puede distribuir en cerrado sin comprar la licencia, lo que choca con "solo gratis/abierto". Como mucho se puede usar como referencia de calidad offline en pruebas internas que no se distribuyan.

### Gaps
- No se obtuvieron latencias numéricas de Signalsmith Stretch ni de Bungee. No se confirmó si Signalsmith reserva memoria después de `configure()`.
- **[NO VERIFICADO]** Signalsmith DSP (MIT). SoundTouch (LGPL-2.1: obliga a enlazado dinámico o a entregar objetos re-enlazables; su calidad vocal es inferior). WORLD vocoder (BSD modificada, análisis/síntesis offline, útil en STUDIO). aubio (**GPL-3.0**: bloquea el uso cerrado). Essentia (**AGPL-3.0** con opción comercial: bloquea). KFR (GPL-2+/comercial: bloquea). FFTW (**GPL**/comercial: bloquea). pffft (BSD, recomendable). Apple vDSP/Accelerate (gratuito en macOS). `juce::dsp::FFT` (licencia de JUCE). Eigen (MPL-2.0). xsimd (BSD-3). Google Highway (Apache-2.0 o BSD-3). Todos estos deben comprobarse en sus LICENSE.

## 3. Teoría musical: acordes, escalas, voice leading

### Takeaway
No se encontró en esta sesión ninguna librería C++ madura y permisiva de teoría de acordes y voice leading. Lo previsible es implementar el motor armónico propio, ya que es el núcleo diferencial del producto, y usar herramientas de otros lenguajes solo como referencia o para generar tablas.

### Cited Findings
- No se obtuvieron fuentes en esta sesión, por el corte del límite de uso.

### Inferences
- Implementar en C++ propio: tablas de escalas y acordes, nombrado de acordes, generación de las 4 alternativas y voice leading con coste mínimo. Es poco código y evita dependencias.

### Gaps
- **[NO VERIFICADO]** music21 (Python, BSD-3) para generar tablas o validar offline. tonal (JS, MIT) como referencia de nomenclatura. Parsers de ChordPro. Opciones C++ que no se evaluaron: mx/MusicXML y "libmusictheory". Todo pendiente de verificar.

## 4. Inferencia ML en tiempo real (C++)

### Takeaway
**anira** (Apache-2.0, TU Berlin) es la arquitectura de referencia para inferencia real-time-safe en plugins. Envuelve ONNX Runtime, LibTorch y TFLite en un thread pool estático fuera del callback de audio y trae ejemplos para JUCE y CLAP. Para modelos pequeños, **RTNeural** (BSD-3) corre directamente en el hilo de audio sin reservar memoria.

### Cited Findings
- **anira:** el paper concluye que todos los motores de inferencia generan violaciones de tiempo real, y anira las mitiga desacoplando la inferencia del callback de audio hacia un thread pool estático. Backends: ONNX Runtime, LibTorch y TensorFlow Lite. Ofrece consulta de latencia, modelos stateful y stateless, licencia Apache-2.0 y ejemplos JUCE/VST3 y CLAP — [arXiv 2506.12665](https://arxiv.org/html/2506.12665v1), [Documentación anira](https://anira-project.github.io/anira), [TU Berlin](https://www.tu.berlin/en/go289699/), [JUCE Marketplace](https://marketplace.juce.com/products/anira)
- **RTNeural:** C++ para inferencia a tasa de audio de redes preentrenadas, con prioridad en la seguridad de tiempo real (sin reservas de memoria en el hilo de audio). Licencia BSD-3-Clause según el paper de 2021 — [arXiv 2106.03037](https://arxiv.org/pdf/2106.03037), [CCRMA](https://ccrma.stanford.edu/~jatin/rtneural)
- **ONNX Runtime:** el paquete nativo incluye el CoreML Execution Provider en macOS/iOS, y el paquete DirectML incluye el DirectML EP para Windows (última versión listada: 1.24.4) — [NuGet OnnxRuntime.DirectML](https://feed.nuget.org/packages/Microsoft.ML.OnnxRuntime.DirectML/)
- Un paper de DAFx26 compara anira, BNNSGraph, RTNeural, LibTorch y ONNX Runtime en Apple Silicon bajo carga tipo DAW. Señala que CoreML compila el modelo al cargarlo para el chip concreto y que no observaron uso de AMX en ONNX Runtime — [DAFx26 paper 16](https://www.dafx.de/paper-archive/2026/papers/DAFx26_paper_16.pdf), [DAFx archivo](https://dafx.de/paper-archive/details/rBxXewYH3YxRTiGXqSabwQ)
- Un estudio de 2022 concluye que TFLite, TorchScript, ONNX Runtime y RTNeural pueden ejecutar en tiempo real con buenas prácticas, aunque los tiempos varían — [UniTN](https://iris.unitn.it/retrieve/f13ace94-b39b-4951-b142-36366306a7f8/A_Comparison_of_Deep_Learning_Inference_Engines_for_Embedded_Real-Time_Audio_Classification.pdf)

### Inferences
- **LIVE:** si hay ML (por ejemplo, para detectar pitch o acordes), usar modelos pequeños con RTNeural en el hilo de audio, o anira con latencia declarada.
- **STUDIO:** ONNX Runtime (CPU, o CoreML/DirectML) a través de anira o en un hilo de trabajo propio.
- Las GPU (DirectML/CoreML) añaden jitter y no conviene usarlas en LIVE. Esto es una deducción.

### Gaps
- **[NO VERIFICADO]** ONNX Runtime bajo MIT. LibTorch bajo BSD-3 (con binarios muy pesados, más de 1 GB). LiteRT/TFLite bajo Apache-2.0. Fechas de las últimas releases de anira y RTNeural.

## 5. Utilidades de tiempo real (lock-free, memoria)

### Takeaway
Se confirmó **farbot** (MIT). Las licencias de crill, choc y moodycamel no pudieron verificarse en esta sesión.

### Cited Findings
- **farbot** ("FAbian's Realtime Box o' Tricks", hogliux): C++, licencia MIT según un agregador; hay que confirmarlo en el repo — [Trendshift](https://trendshift.io/repositories/224890)

### Gaps
- **[NO VERIFICADO]** moodycamel readerwriterqueue y concurrentqueue (BSD simplificada o Boost). crill de Timur Doumler (BSL-1.0, primitivas real-time como spin_mutex y seqlock). choc de Tracktion (ISC, header-only, incluye FIFOs y utilidades). `juce::AbstractFifo` (licencia de JUCE). Todo es permisivo y apto para código cerrado, pero falta comprobarlo.

## 6. Testing y validación

### Takeaway
Las herramientas de validación (pluginval, clap-validator, auval, validator de Steinberg) se usan como ejecutables y **no se enlazan** al plugin, así que su licencia (pluginval es GPL-3.0) no afecta al producto. RealtimeSanitizer (RTSan, `-fsanitize=realtime` con `[[clang::nonblocking]]`) es la herramienta clave para comprobar la seguridad de tiempo real, pero requiere Clang.

### Cited Findings
- **RTSan:** sanitizer de LLVM que en tiempo de ejecución detecta llamadas bloqueantes (reservas de memoria, mutex) dentro de funciones marcadas `[[clang::nonblocking]]`. Se activa con `-fsanitize=realtime`, se complementa con Function Effect Analysis en compilación y permite suprimir avisos con `ScopedDisabler` o con archivos de supresión. Su caso de uso típico son los callbacks de audio — [Clang docs RealtimeSanitizer](https://clang.llvm.org/docs/RealtimeSanitizer.html)
- **pluginval** (Tracktion): GPL-3.0 según un agregador — [awesome.ecosyste.ms](https://awesome.ecosyste.ms/projects/97883)
- **clap-validator:** la versión original es de robbert-vdh y hay forks mantenidos con tests del ciclo de vida en DAW (anunciados en KVR). Su licencia no se pudo confirmar — [GitHub clap-validator](https://github.com/robbert-vdh/clap-validator), [KVR fork mantenido](https://www.kvraudio.com/forum/viewtopic.php?p=9274791)

### Inferences
- El build con MSVC no admite RTSan. Para usarlo hay que añadir un preset con clang-cl/LLVM en Windows (si el runtime lo soporta) o ejecutarlo en macOS con Apple Clang o LLVM de Homebrew. No se verificó qué soporta cada plataforma.
- La licencia GPL de pluginval no se transmite al plugin porque es una herramienta externa.

### Gaps
- Falta verificar el soporte de RTSan en Windows y en Apple Clang, y la versión mínima de LLVM (se cree LLVM 20). También la licencia de clap-validator.
- **[NO VERIFICADO]** auval viene con macOS. El validator del VST3 SDK es MIT junto con el SDK. ASan está disponible en MSVC (`/fsanitize=address`).

## Resumen de banderas de licencia (implicaciones para el producto cerrado)
- **Bloquean una distribución cerrada sin pagar** (verificado): Rubber Band (GPL-2+ o comercial). JUCE vía AGPLv3, que se evita usando Starter.
- **Bloquean, pendiente de verificar:** aubio (GPL-3), Essentia (AGPL-3), KFR (GPL), FFTW (GPL).
- **Permisivas, aptas** (verificado): VST3 SDK (MIT, desde oct. 2025), clap-juce-extensions (MIT), Signalsmith Stretch (MIT), Q (MIT), anira (Apache-2.0), RTNeural (BSD-3), farbot (MIT, vía agregador), iPlug2 (tipo zlib).
- **MPL-2.0** (Bungee): copyleft solo a nivel de archivo, compatible con código cerrado si se publican los cambios hechos a sus archivos.
- **Herramientas externas** (pluginval, GPL-3): no afectan al producto.
