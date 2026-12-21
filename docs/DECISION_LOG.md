# VocalChief — Registro de decisiones

Formato: `ID · fecha · fase · decisión · motivo · estado`.
Estados: **Confirmada** (la ha decidido el usuario), **Recomendada** (es mi propuesta y está pendiente de validar), **Revisable** (se revisará con datos en una etapa posterior).

## Fase Cero (20-12-2026)

| ID | Decisión | Motivo | Estado |
|----|----------|--------|--------|
| D-001 | El proyecto es un repo git independiente en `H:\Proyectos de IA\VocalChief`, con su propia copia de JUCE y clap-juce-extensions fijada a una versión. | Aísla el proyecto de ReAnima y apeSCape. El código que se reutilice se copia y se documenta. | Confirmada |
| D-002 | ReAnima y apeSCape son **solo de lectura** para este proyecto. | Protege los productos existentes (sección 22). | Confirmada |
| D-003 | El agente tiene autonomía total dentro de la carpeta de VocalChief y hace commits frecuentes. Antes de borrar archivos o reescribir el historial pide permiso. | Agilidad sin perder recuperabilidad. | Confirmada |
| D-004 | La revisión se hace con el **informe de etapa** de la sección 19. Las demás puertas (builds, demos de audio, ramas) se incluyen cuando aportan evidencia, sin ser obligatorias. | Preferencia del usuario. | Confirmada |
| D-005 | Producto de **uso interno y cerrado**, sin distribución comercial por ahora. | Preferencia del usuario. Esto permite licencias abiertas, GPL incluida. Hay que documentar qué dependencias impedirían pasar a uso comercial más adelante. | Confirmada |
| D-006 | Solo tecnología **gratuita o abierta**. Si una opción de pago tiene una ventaja demostrada, se propone antes de adoptarla. | Preferencia del usuario. | Confirmada |
| D-007 | Latencia añadida en LIVE **≤ 10 ms**, sin contar el buffer de la interfaz. Referencia: 48 kHz / 128 muestras. | Monitorización cómoda para el cantante. Se medirá en la Etapa 4. | Confirmada (revisable con datos) |
| D-008 | Hardware mínimo: **gama media de 2021 en adelante**. Windows: i5 de 11.ª gen / Ryzen 5 5600 con 16 GB. Mac: M1 con 16 GB. | Equilibrio entre alcance y calidad. | Confirmada |
| D-009 | Orden de plataformas: **Windows VST3 + Standalone → CLAP → macOS (AU/VST3/CLAP)**. | Desarrollo en Windows. CLAP se obtiene con clap-juce-extensions. Para Mac se seguirá el flujo de ReAnima (`COMPILAR_EN_MAC.md`): yo preparo y el usuario compila. | Confirmada |
| D-010 | Entrada de la Lead Vocal **mono por defecto**, aceptando pistas estéreo (se suman a mono para el análisis). | Es lo que menos fricción da en los DAW. | Confirmada |
| D-011 | La Lead Vocal pasa **intacta**: no se corrige su afinación. La corrección de la lead queda como posible función futura. | Mantiene el foco del producto. | Confirmada |
| D-012 | En STUDIO / HQ se hacen **las dos cosas**: tiempo real HQ con latencia reportada al DAW y calidad superior en el render offline cuando el host lo indique. | Máxima calidad sin perder la escucha en tiempo real. | Confirmada |
| D-013 | Jerarquía por defecto de las fuentes armónicas, configurable: **Manual > MIDI > Progresión > Auto**. | Las correcciones del usuario siempre ganan y la detección automática rellena los huecos. | Confirmada |
| D-014 | El editor de progresiones empieza con un **timeline de acordes** (nombre + duración). El piano roll se añadirá después si aporta. | Base sencilla y útil. | Confirmada |
| D-015 | MIDI directo: **canales 1–4 = voces 1–4**. Como alternativa, en un solo canal las notas se reparten por altura. | Cubre el uso en estudio y en directo con un solo teclado. | Confirmada |
| D-016 | **4 alternativas** de armonización por acorde. | Variedad suficiente sin hacer lenta la comparación de oído. | Confirmada |
| D-017 | Edición manual **escalonada**. En v1: bloquear o forzar la nota de una voz por acorde, cambiarla de octava, mute y solo. Más adelante, un editor de notas completo. | Primero la automatización inteligente; la edición avanzada después. | Confirmada |
| D-018 | El idioma de la UI es el mismo que en ReAnima y apeSCape: **español, con términos técnicos de audio en inglés** (LIVE, STUDIO, STEMS, Lead Vocal, Sidechain…). | Comprobado en el código de ambos plugins. | Confirmada |
| D-019 | El banco de pruebas vocal se construye **solo con datasets abiertos** (candidatos: VocalSet, MIR-1K, NUS-48E, otros por investigar). | Preferencia del usuario. Hay que verificar en la Etapa 1 las licencias y la cobertura de registros y géneros. | Confirmada |
| D-020 | El sistema de diseño se obtiene **analizando ReAnima y apeSCape** (código, DESIGN.md, builds). No hay elementos obligatorios previos. | Preferencia del usuario. | Confirmada |
| D-021 | Toolchain prevista (la misma que en los proyectos hermanos): C++ / JUCE / CMake + Ninja / MSVC de VS Build Tools 2026. | Ya está instalada y probada. La comparación con alternativas se hará en la Etapa 3. | Recomendada (revisable en Etapa 3) |
| D-022 | Frecuencias de muestreo de referencia: 44.1 y 48 kHz como principales, con soporte hasta 96 kHz. Buffers de prueba: 32, 64, 128, 256 y 512. | Decisión técnica delegada. | Recomendada |
| D-023 | Versionado: git con commits por tarea, **tag por etapa validada** (`v0.N-etapaN`) y rama `experimental/*` para pruebas de concepto. | Cubre el requisito de versiones estables y experimentales separadas (sección 22). | Recomendada |

## Etapa 1: revisiones aprobadas por el usuario (21-12-2026)

Origen de todas ellas: `reports/VocalChief investigación Etapa 1.md`, §5.

| ID | Revisa | Propuesta | Motivo | Estado |
|----|--------|-----------|--------|--------|
| D-024 | D-007 | Medir la latencia de LIVE con **dos métricas**. **(a) Audio:** ≤ 10 ms para leads con nota más grave alrededor de G3 o superior; para voces graves, unos 12–15 ms o latencia variable según el pitch. **(b) Decisión armónica:** se declara aparte. Para notas son decenas de ms; para acordes en modo Auto, de 1/8 a 1/4 de beat. Esta segunda no cuenta como latencia de audio. Se fijará con datos de la PoC-1/3. | La detección del pitch y PSOLA necesitan unos 2 periodos de la nota: unos 24 ms en E2. | Confirmada (21-12-2026) |
| D-025 | D-012 | LIVE↔STUDIO solo cambia **con el transporte parado**. Cada modo tiene una latencia fija. Se añade un **selector manual de calidad de render**. Las funciones neuronales se ejecutan preferiblemente en render offline. | Los hosts gestionan mal los cambios de latencia en caliente, e `isNonRealtime()` no es fiable. | Confirmada (21-12-2026) |
| D-026 | D-019 | Prioridad de datasets: **Vocadito (CC BY), Dagstuhl ChoirSet y ESMUC** (SATB reales), luego M4Singer y GTSinger (no comerciales, solo uso interno) y **audio sintético propio**. Se descartan MIR-1K (sin licencia localizada) y NUS-48E (solo investigación) mientras no se confirme su licencia. | Licencias y cobertura. | Confirmada (21-12-2026) |
| D-027 | D-005/D-006 | Política de **licencias permisivas por defecto**. Rubber Band, aubio, Essentia, NNLS/Chordino y los vocoders de openvpi solo se usan como referencia de laboratorio, nunca en el binario. Se inventarían los **pesos de los modelos** además del código. | Así el trabajo sigue siendo reutilizable si algún día se comercializa. | Confirmada (21-12-2026) |
| D-028 | D-009 | **Adelantar la prueba de host (PoC-9)** al inicio de la Etapa 4. Incluye Logic con `aumf` y los DAW Reaper, Bitwig y Studio One. | El enrutado de MIDI a un efecto y la multisalida condicionan el diseño de buses desde el principio. | Confirmada (21-12-2026) |
| D-029 | D-010/D-015 | En CLAP **no declarar *in-place*** el par de puertos mono→estéreo. El MIDI se trata como fuente "frágil": habrá una guía de enrutado por DAW y la progresión quedará como respaldo visible. | Fallo conocido de `clap-validator` y problemas documentados de MIDI hacia efectos en Cubase, Ableton y FL. | Confirmada (21-12-2026) |
| D-030 | D-021 | Mantener JUCE en su licencia gratuita **Starter**. Fijar la versión, resolviendo la discrepancia 9.0.4/9.0.7 y comprobando el soporte en clap-juce-extensions. Añadir un **preset de compilación con Clang** para RealtimeSanitizer (RTSan), que MSVC no soporta. | Verificación de RT-safety. | Confirmada (21-12-2026) |

## Etapa 2: validada por el usuario (21-12-2026)
Las decisiones de producto P-1 a P-5 de `PRODUCT_REQUIREMENTS.md` §9 se aceptan tal como se recomendaron.

## Etapa 3: registro de decisiones de arquitectura (21-12-2026), aprobadas por el usuario

| ID | Decisión | Motivo | Estado |
|----|----------|--------|--------|
| D-031 | Tres capas: `src/core` (C++20 sin JUCE), `src/plugin` (adaptador JUCE) y `src/ui`. ML opcional en `src/ml`. | Núcleo testable y portable; es el patrón de apeSCape. | Confirmada (21-12-2026) |
| D-032 | **JUCE 9.0.4 y clap-juce-extensions** como submódulos git, fijados a los mismos commits que apeSCape. | La combinación ya está verificada: compila y Reaper la carga. Resuelve la duda de versión de D-030. | Confirmada (21-12-2026) |
| D-033 | Seis hilos: audio, reconocimiento, compositor, ML (pool de anira), mensajes y carga. El hilo de audio solo hace trabajo acotado. | RNF-08; prioridades por hilo, como en ReAnima 0.9.1. | Confirmada (21-12-2026) |
| D-034 | Comunicación sin bloqueo: `SpscFifo` propio y `SnapshotExchange` (puntero atómico). Los snapshots viejos se liberan en el hilo de mensajes. | Sin bloqueos ni liberaciones de memoria en el audio, y sin dependencia externa. | Confirmada (21-12-2026) |
| D-035 | El `Arrangement` es inmutable y se recalcula de forma determinista. Solo se guardan las selecciones y las notas fijadas; la humanización usa semillas por evento y voz. | RF-PRE-02 y RF-ALT-03. | Confirmada (21-12-2026) |
| D-036 | **LIVE reporta latencia 0**: la lead sale sin retardo y las armonías llegan entre 10 y 15 ms más tarde. Hay una opción "Alinear lead". | Resuelve el riesgo R-2 de la Fase Cero. El retardo queda dentro de la asincronía natural de un coro (10–95 ms medidos). | Confirmada (21-12-2026) |
| D-037 | STUDIO reporta una latencia fija `L_studio`, cuyo valor se fijará tras la PoC-4. El cambio de modo o tesitura se aplica desde el hilo de mensajes con el transporte parado. El bypass compensa la latencia. | D-025; lecciones de apeSCape. | Confirmada (21-12-2026) |
| D-038 | Buses: Main In mono/estéreo, Sidechain opcional, Main Out estéreo y H1–H4 auxiliares en estéreo. En STEMS, Main Out lleva la lead; si los auxiliares no están activos, se usa MIX y se avisa. | RF-OUT-01 a 03. | Confirmada (21-12-2026) |
| D-039 | MIDI: bus de eventos en VST3, puerto de notas en CLAP y AU **`aumf`** (`kAudioUnitType_MusicEffect`), como en apeSCape. Sin emular CC con parámetros. | RF-MID-01; el precedente funciona en la familia. | Confirmada (21-12-2026) |
| D-040 | ML detrás de la opción `VC_WITH_ML`, desactivada hasta validar la PoC-7/8. anira + ONNX Runtime (CPU). Los modelos van fuera del binario y se cargan al usarlos. Solo para el render de STUDIO. | D-008 y D-027; LIVE sin dependencias de ML. | Confirmada (21-12-2026) |
| D-041 | Las herramientas de verificación siguen el patrón de la familia: CoreTests, HostTests, RtAllocCheck, ClickCheck, CpuBench, UiSnapshot, Reaper con Lua y el validador de Steinberg. | Están probadas en ReAnima y apeSCape. | Confirmada (21-12-2026) |
| D-042 | **RTSan necesita Clang, que no está instalado.** Opción A: instalar el componente "C++ Clang tools for Windows" de VS Build Tools. Opción B: prescindir de RTSan y usar RtAllocCheck con revisión de código. | D-030; instalar herramientas requiere la decisión del usuario. | **Confirmada: opción A** (21-12-2026). El usuario instala el componente "C++ Clang tools for Windows" |
| D-043 | Dependencias de terceros en `third_party/` o como submódulos, con su LICENSE, inventariadas en `THIRD_PARTY.md`. La licencia (código y pesos) se verifica al importar cada una. | D-027. | Confirmada (21-12-2026) |
| D-044 | UI en un lienzo fijo de 1200×780 escalable con proporción fija, con `Look.h` copiado de ReAnima (`f8f27c4`) y recortado. Colores H1–H4 = azul, verde, naranja y violeta, como las etapas de apeSCape. | `SHARED_DESIGN_SYSTEM.md`. | Confirmada (21-12-2026) |
| D-045 | ESMUC Choir Dataset queda **excluido** mientras no aparezca su licencia. Vocadito y Dagstuhl se confirman en Zenodo al descargarlos. | D-026; la Etapa 3 no encontró la licencia de ESMUC. | Confirmada (21-12-2026) |
| D-046 | Los validadores descargados (pluginval, clap-validator) solo se ejecutan con aprobación expresa del usuario, igual que en apeSCape. | Seguridad del entorno. | Confirmada (21-12-2026) |

| D-047 | **DAW objetivo: Ableton Live 12 Suite** (Windows). Reaper portable se mantiene solo como herramienta de prueba automatizada (Lua), no como objetivo de compatibilidad. Logic, FL Studio y Cubase quedan sin validar mientras no estén disponibles. | Respuesta del usuario (21-12-2026). | Confirmada |

## Etapa 4: decisiones propuestas por las PoC (21-12-2026), pendientes de validación

| ID | Decisión | Motivo | Estado |
|----|----------|--------|--------|
| D-048 | Detector F0 LIVE: NSDF/MPM (**umbral 0,97**) con autocorrelación por FFT, CMND de YIN del mismo cálculo y **voto con continuidad y guarda de octava**. Una decisión cada 2,5 ms. Ventanas por registro: Grave ≥ D2 de 27,8 ms, Media ≥ A2 de 18,5 ms y Aguda ≥ E3 de 12,5 ms. | PoC-1: con voz real, Vocadito da 97,1 % de RPA y 0,33 % de errores de octava, y Dagstuhl DYN 98,0 % y 0,29 % (RNF-10 ✓). Con voz sintética, 100 %. ~2 % de CPU. | Propuesta |
| D-049 | Notas: mediana de 25 ms, sin decisión con más de 0,75 st de dispersión (portamento), umbral de 0,8 st adaptado al vibrato hasta 0,95 y espera de 60 ms sin voz. | PoC-2: 0 cambios espurios con vibrato de 40 y 80 c y 100 % de detección. | Propuesta |
| D-050 | Shifter LIVE: **TD-PSOLA con marcas predictivas y granos incrementales** y un análisis compartido para 4 voces. Ganancia según el modelo de suma de granos parcialmente incoherentes. Elección de marca: **Nearest** (con voz real es mejor en todos los intervalos). | PoC-3: latencia de contenido ≤ 8,5 ms en los 3 registros; error mediano de afinación de 0,3–2 c; formantes conservados; 2,6 % de CPU con 4 voces. | Propuesta |
| D-051 | **Ajuste de requisitos.** RNF-01 se endurece: ≤ 10 ms de latencia de audio **en los tres registros** (incluido Grave ≥ D2). RNF-02 se mide **desde que la F0 llega a la nota**, en mediana: ≤ 40 ms en Media y Aguda y ≤ 50 ms en Grave. El p90 se vigila aparte (KI-006). | La PoC-3 lo permite en RNF-01. En RNF-02, la ventana de 28 ms de Grave impide bajar de ~45 ms sin espurios, y con voz real la mediana es de 40 ms desde la llegada a la nota. | **Confirmada** por el usuario (21-12-2026) |
| D-052 | El motor armónico limita las voces de salida a ≤ C6. | KI-002. | Propuesta |
| D-053 | **Datasets descargados** (autorizado por el usuario el 21-12-2026), en `data/` y fuera de git. **Vocadito** (CC BY 4.0, 58,5 MB, MD5 verificado) y **Dagstuhl ChoirSet v1.2.3**, cuya licencia real es **CC BY-NC-SA 4.0** y no CC BY (5,1 GB, MD5 verificado). Dagstuhl se usa solo para evaluación interna. | Corrige D-026 y D-045 en la licencia de Dagstuhl. | Confirmada |
| D-054 | **Puerta de entrada** como parámetro del usuario: −50 dBFS por defecto, con −40 dBFS recomendado si hay diafonía (coros, directo). | Dagstuhl DYN: las falsas alarmas por diafonía bajan del 25 % al 6,6 % con −40 dBFS, a cambio de un 2 % de recall en voz muy suave. | **Confirmada** por el usuario (21-12-2026); requisito RF-AN-08 |
| D-055 | **Modos por voz** (RF-HAR-02): Intervalo fijo = semitonos constantes; Diatónico = grados de la escala; **Cromático = intervalo genérico cuya especie elige el acorde vigente** (aunque salga de la tonalidad); Nota de acorde = n-ésima nota del acorde; MIDI directo. | El PRD no distinguía "Intervalo fijo" de "Cromático"; así cada modo hace algo distinto y útil. | Propuesta |
| D-056 | **Motor armónico STUDIO**: candidatos por nota de lead + coste de voice leading con pesos por estilo; **Viterbi con haz** (192 candidatos, 32 estados); alternativas B–D locales entre el acorde anterior y el siguiente, con L1 ≥ 3; elegir una alternativa **fija** el acorde (se guardan sus notas) y el resto se recalcula. Determinista. | PoC-6: criterios 2 y 3 cumplidos (0–0,05 % de saltos, todos inevitables; 100 % de alternativas distintas; persistencia exacta). 200 acordes en 0,24–0,43 s. | Propuesta |
| D-057 | **Motor armónico LIVE**: greedy causal desde el voicing que suena, con cada voz a ±7 semitonos de su nota (sin límite si no hay solución); alternativa por tipo de acorde. | PoC-6: máximo 0,59 ms por decisión, 0 reservas, 0,02–0,14 % de saltos. | Propuesta |
| D-058 | Las alternativas A–D se calculan en el **hilo compositor** después de publicar el arreglo, no en el mismo paso. | Con ellas, 200 acordes tardan hasta 0,89 s en la CPU de pruebas: dentro de RNF-07 pero sin margen. | Propuesta |
| D-059 | **Shifter HQ = Signalsmith Stretch 1.4.0** (MIT), una instancia mono por voz, solo transposición, **bloque de 80 ms y salto de 20 ms**. Corrección de formantes de la librería guiada por la F0 de la lead e igualación lenta de nivel. **Aporta 80 ms a `L_studio`** (D-037), a los que se suma el look-ahead de decisión. | PoC-4: latencia declarada = medida; 6,2 % de CPU con 4 voces. 80 ms rinde como el preset de 120 ms; 60 ms pierde afinación. Se descartó una transferencia de envolvente propia (sin mejora en LPC y +46–93 ms). | Propuesta |
| D-060 | **Shifter STUDIO híbrido por voz:** Signalsmith (D-059) si la voz sube ≥ +7; PSOLA Nearest en el resto, retrasado hasta `L_studio`. Fundido al cambiar de método. | PoC-4: a +12, Signalsmith baja los errores > 50 c del 13,5 al 4,8 % (Vocadito) y del 8,2 al 3,2 % (Dagstuhl) con formantes equivalentes. Hacia abajo, PSOLA conserva mejor el timbre (LSD LPC 0,6–0,8 frente a 2,3–2,7 dB). Pendiente de escucha. | Propuesta |
