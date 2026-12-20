# Sistema de diseño compartido — familia BlackPanda (ReAnima · apeSCape · VocalChief)

Versión 0.1 (Etapa 3), 21-12-2026.

Base del estudio: el código de `Reanima/Source/Look.h` (1136 líneas), `apeSCape/src/ui/Look.h` (339 líneas), `Reanima/docs/colores_modulos.md`, `apeSCape/docs/06-fase9-interfaz.md` y las capturas `Reanima/6_inicio.png` y `apeSCape/docs/capturas/1_inicio.png`.

Todo lo que sigue sale de lo inspeccionado; nada es inventado. Lo que es propio de VocalChief va marcado como **[VC]**.

---

## 1. Personalidad común (qué hace reconocible a la familia)

1. **Estudio oscuro y técnico.** Fondo casi negro azulado y paneles con un degradado vertical muy suave. No hay texturas, sombras grandes ni skeuomorfismo.
2. **Una gran visualización arriba.** Cada plugin abre con un lienzo grande donde se ve lo que hace el motor: la envolvente del sample en ReAnima, la forma de ducking sobre el kick en apeSCape. Está en un "pozo" (`well`) más oscuro, con rejilla fina y curvas de color con relleno translúcido.
3. **Módulos en tarjetas.** Debajo, una fila de paneles redondeados (radio 7). Cada uno tiene una **barrita vertical de color de 3×12 px** y un **título en MAYÚSCULAS** en negrita con tracking (+8 %).
4. **Un color por módulo.** El color de cada sección tiñe solo sus controles: el arco de los knobs, los botones encendidos, las flechas de los menús y las curvas. Fondos, textos y controles apagados siguen neutros.
5. **Knobs oscuros con arco luminoso.** Tapa con degradado gris-negro, línea indicadora blanca y arco de valor en el color del módulo con un "glow" (el mismo arco al 16 % de alfa y 2,6 veces más ancho). Nombre encima (gris tenue) y valor debajo (blanco).
6. **Cabecera de producto.** A la izquierda, el logotipo con una letra o grupo en el color de acento y debajo `BLACKPANDA · <subtítulo o versión>`. Le siguen la barra de presets, A / B (/ A→B), Deshacer y Rehacer, y el botón **?** de la guía. A la derecha, la medición: la columna SALIDA (ReAnima) o las barras KICK/SALIDA (apeSCape) y la latencia declarada.
7. **Ayuda integrada en español.** Todos los controles tienen tooltip. Hay un **?** por panel y una guía por niveles: Fundamentos en verde, Práctica en azul y Avanzado en naranja.
8. **Lienzo fijo que se escala entero.** apeSCape usa 1200 × 780 con la proporción fija, de 600 × 390 a 3600 × 2340, y el tamaño se guarda en el proyecto. El texto nunca baja de 9,5 px reales.

## 2. Paleta

### 2.1 Neutros (idénticos en ambos plugins)
| Token | Valor | Uso |
|---|---|---|
| `bg` | `#0c0e12` | fondo de la ventana |
| `panelTop` | `#1c2029` | parte alta del degradado de panel |
| `panel` | `#151820` | parte baja del degradado de panel |
| `panelEdge` | `#2b313d` | bordes de paneles y controles |
| `well` | `#08090c` | pozos: lienzos, menús, botones apagados, pista de los knobs |
| `text` | `#e6eaf1` | texto principal y valores |
| `dim` | `#8b94a6` | etiquetas, texto secundario, botones apagados |

### 2.2 Colores de módulo y estado
| Token | Valor | Familia en ReAnima / apeSCape |
|---|---|---|
| `accent` (azul) | `#3fc8ff` | fuente o tratamiento principal, acento de la marca, selección |
| `good` (verde) | `#7be08a` | timbre, macros; "On"; guía Fundamentos |
| `accent2` (naranja) | `#ff9a3c` | envolventes; guía Avanzado |
| `violet` | `#b79bff` | voz y afinación |
| `teal` | `#4fd8c4` | módulo secundario (Drone Maker, LFO 2) |
| `warning` (amarillo) | `#ffd257` | módulo terciario / aviso suave |
| `pink` | `#ff86b4` | expresión MIDI, entrada lateral (SIDECHAIN) |
| `silver` | `#c3cddd` | SALIDA (siempre visible) |
| `danger` (rojo) | `#ff4d4d` | **reservado** a avisos y saturación |

Regla de la familia: un color no se repite dentro de una misma pestaña, y el rojo nunca se usa como color de módulo.

## 3. Tipografía
- **Fuente:** Segoe UI en Windows y la sans del sistema en macOS (`Theme::font`).
- **Títulos de panel:** `caps(12)`, que es bold con kerning +0,08.
- **Etiquetas de control:** 11,5–12 px en `dim`. **Valores:** 12–12,5 px en `text`.
- **Botones:** bold, `min(12,5; 0,58·alto)`. **Menús desplegables:** 12,5–13 px. **Popups:** 14 px. **Tooltips:** 13,5 px, con líneas equilibradas a un ancho de 320 px.
- **Mínimo legible:** 9,5 px en pantalla (`Theme::onScreen` y `uiScale`). Si una etiqueta no cabe, se comprime hasta el 70–75 % en horizontal en vez de cortarse.

## 4. Espaciado, bordes y radios
- **Paneles:** radio 7, borde de 1 px `panelEdge`, título a 7 px del borde superior. El contenido empieza a 30–31 px y deja un margen interior de 9 px. Separación entre controles de 6 px.
- **Controles** (botones, menús y pistas de slider): radio 4. Menús de 24 px de alto como máximo. La barra del título del panel mide 3 × 12 con radio 1,5.
- **Knob:** etiqueta de 14 px arriba y caja de valor de 76 × 16 debajo. El grosor de pista es `max(2,5; 0,11·radio)`.
- **Distribución por filas y pesos** (`Section::row/add`): cada fila tiene un alto fijo o un peso, y los controles se reparten por peso.

## 5. Componentes (catálogo reutilizable)
| Componente | Origen | Comportamiento |
|---|---|---|
| `Knob` | ambos | Rotativo ligado a un parámetro. El doble clic lo devuelve a su valor por defecto. Si el rango es bipolar, el arco se dibuja desde el centro. Su ID es el del parámetro, que es como lo encuentran las guías. En ReAnima admite el anillo de modulación. |
| `Choice` / `ChoiceBox` | ambos | Menú ligado a un parámetro, con etiqueta opcional encima. La flecha toma el color del módulo. |
| `Toggle` / `ParamButton` | ambos | Botón de encendido: con fondo `color·0,18α` y texto en el color del módulo cuando está activo. |
| `Section` / `Panel` | ReAnima / apeSCape | Tarjeta con título, barra de color y tinte automático de sus hijos (`tintWith`). Permite controles en la línea del título (`addToTitle`). |
| `SectionPower` | ReAnima | Icono de encendido en pestañas y secciones. |
| `LockToggle` | ReAnima | Candado que protege valores ante cambios de modo o de preset. |
| `GuideOverlay` | ambos | Guía por pasos con niveles, resaltado del panel y "Pruébalo". Nunca cambia un parámetro. |
| `DiceButton` | ReAnima | Aleatorizar. En VocalChief equivaldría a "Regenerar". |
| Medidores | ambos | Columna vertical por segmentos verde → amarillo con marca de pico (ReAnima); barras horizontales en plata y amarillo (apeSCape). |
| Tooltips | ambos | Fondo `panelTop`, borde `accent`·0,6α y texto de 13,5 px. Se colocan lejos del puntero según el cuadrante. |

## 6. Interacción y estados
- **Hover:** la tapa del knob se aclara (`#303744` → `#3a4252`) y el borde de los botones pasa a `dim`.
- **Pulsado:** el color se aclara un 30 %. **Deshabilitado:** el arco queda al 35 % de alfa y el texto al 40 %.
- **Encendido:** fondo del color al 16–18 % y texto en el color. Apagado: fondo `well` y texto `dim`.
- **Animaciones:** mínimas. Solo hay un pulso suave en la guía (temporizador de 30 Hz mientras está abierta) y refresco de las visualizaciones a 30 Hz desde buffers de tamaño fijo. El audio nunca espera a la interfaz.
- **A/B:** ReAnima iguala el nivel con BS.1770. Cambiar entre A y B cuenta como un paso de Deshacer.

## 7. Recursos y herramientas compartidos
- **`UiSnapshot`:** consola que renderiza la ventana a PNG sin DAW y valida reglas automáticamente: tooltips presentes, controles sin cortar, escalado correcto.
- **Pruebas de escalado** al 60–150 %.
- **Presets** en `Documentos/Blackpanda/<plugin>/Presets`.

## 8. Reutilización en VocalChief (decisión de la Etapa 3)
- **Se copia** (D-001: copia documentada, sin enlazar a los otros repos) `Reanima/Source/Look.h` como base de `src/ui/family/Look.h`. Es la versión más evolucionada: legibilidad mínima, `Section` con filas y `tintWith`. Se recorta lo que es exclusivo de ReAnima (anillo de modulación, `ModDrag`, `LimiterModeButton`, `ModSourceChip`). Cada archivo copiado lleva en la cabecera su origen y su commit (ReAnima `f8f27c4`).
- **Se adapta** el patrón de `GuideOverlay` y la herramienta `UiSnapshot`.
- **No se reutiliza** nada del contenido funcional de las vistas (envolventes, matriz, scope): VocalChief tiene sus propias visualizaciones.
- **Prefijo de tokens nuevo** (`Theme::voice(i)`, `Theme::source(s)`), que no colisiona con los existentes.

---

## 9. Personalidad propia de VocalChief [VC] (propuesta para validar en la Etapa 10)

### 9.1 Marca
- Logotipo: `VOCALCHIEF` con **"CHIEF"** en `accent`, al estilo de "SC" en apeSCape. Debajo, `BLACKPANDA · LET YOUR VOICE LEAD`.

### 9.2 Colores semánticos (dentro de la paleta de la familia)
| Elemento | Color | Motivo |
|---|---|---|
| **Lead Vocal** | `text` / `silver` (blanco) | La lead es la referencia neutra: "manda" y no se tiñe |
| **H1** | `accent` azul | Los 4 colores de etapa de apeSCape (`Theme::stage`) |
| **H2** | `good` verde | son ya la convención de la familia para "4 cosas paralelas" |
| **H3** | `accent2` naranja | |
| **H4** | `violet` | |
| Fuente **Manual** | `text` blanco | Es lo que has decidido tú |
| Fuente **MIDI** | `pink` | Igual que la expresión MIDI de ReAnima |
| Fuente **Progresión** | `teal` | |
| Fuente **Auto** | `warning` amarillo | Su confianza se muestra con la opacidad |
| **SALIDA** | `silver` | Igual que en ReAnima |
| Avisos (no llega MIDI, multi-out sin enrutar, recorte) | `danger` | Rojo reservado, como en la familia |

### 9.3 Visualización principal: "Mapa de voces"
Ocupa el lienzo grande superior, siguiendo la convención de la familia:
- **Eje vertical en notas**, con un mini-teclado a la izquierda (guiño al teclado de ReAnima) y **eje horizontal en tiempo** con desplazamiento.
- La **curva de F0 de la lead** en blanco y las **4 líneas de armonía** en sus colores, con relleno translúcido entre la lead y cada voz al 8–10 % (el lenguaje de las curvas rellenas de la familia).
- **Banda de acordes** arriba del lienzo: el nombre de cada acorde en una cápsula teñida con el color de su fuente, con una marca de confianza. El acorde actual queda resaltado.
- En la zona de la lead, los momentos en que una voz está congelada (consonante o respiración) se muestran como un trazo discontinuo.

### 9.4 Alternativas A–D
- Cuatro botones grandes `A Segura · B Color · C Abierta · D Independiente`. Cada uno lleva una **mini-vista del voicing**: 4 puntos con los colores de las voces sobre un pentagrama simplificado.
- La alternativa seleccionada usa el estilo "encendido" de la familia. Las fijadas llevan un `LockToggle`. El botón "Regenerar" reutiliza la iconografía del dado de ReAnima.

### 9.5 Módulos previstos y sus colores (orientativo)
**Adaptación de la regla de la familia.** En VocalChief, los colores azul, verde, naranja y violeta **identifican a las voces H1–H4** en toda la interfaz: el mapa, las tiras, los stems y los voicings A–D. Para no repetirlos, los módulos que no son de una voz no los usan:
- **FUENTE ARMÓNICA:** toma el color de la fuente activa (blanco, rosa, turquesa o amarillo).
- **ESTILO · ALTERNATIVAS:** neutro, con barra `text` blanca. El único color dentro de él es el de las voces en las mini-vistas.
- **VOCES H1–H4:** 4 tiras, cada una en su color. El **carácter** (CLONE / INDEPENDENT, formantes, humanización) vive dentro de cada tira, en el color de esa voz, y no en un módulo aparte.
- **SALIDA:** plata, en la columna derecha (igual que ReAnima), con la indicación MIX/STEMS y la latencia declarada (igual que apeSCape).
- **Cabecera:** LIVE/STUDIO como conmutador grande. En STUDIO, el selector "Render HQ".

Las distribuciones concretas (2–3 propuestas) y su validación corresponden a la Etapa 10 (sección 15.4 del brief).
