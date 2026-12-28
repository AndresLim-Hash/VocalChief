// PoC-6: estilos (RF-HAR-09) y perfiles de alternativa A–D (RF-ALT-01, P-2). Cada estilo es un vector de pesos de la
// misma función de coste; cada alternativa modifica esos pesos de forma determinista.
#pragma once

#include <algorithm>
#include <array>
#include <string_view>

namespace vc::harmony
{
constexpr int kMaxVoices = 4;

struct Weights
{
    // Estáticos (un voicing frente al acorde y la lead)
    float reg = 0.15f;        // por semitono de distancia al registro objetivo de cada voz (lead + desplazamiento)
    float noThird = 6.0f;     // falta la 3ª (o la nota sus) en lead + voces
    float noSeventh = 1.5f;   // falta la 7ª escrita
    float noRoot = 0.8f;      // falta la fundamental
    float colour = 0.6f;      // por color añadido (no escrito); negativo = premio (máx. 2)
    float doubling = 0.7f;    // por clase de altura repetida (lead incluida)
    float cluster = 0.8f;     // 2ª menor entre voces de armonía adyacentes
    float b9 = 2.5f;          // 9ª menor (13 semitonos) entre dos voces de armonía
    float spacing = 0.3f;     // por semitono por encima de una octava entre voces adyacentes (lead incluida)
    float span = 0.05f;       // por semitono de diferencia con spanTarget (H1–Hn)
    float spanTarget = 12.0f;
    float maxSpan = 99.0f;    // por encima: +spanHard por semitono (Close: dentro de la octava)
    float spanHard = 3.0f;
    float bass = 0.8f;        // premio si la voz más grave lleva el bajo del acorde (×3 en acordes con barra); negativo = evitarlo
    float aboveCount = 1.5f;  // por voz de diferencia con el número preferido de voces por encima de la lead

    // De transición (de un voicing al siguiente)
    float move = 0.35f;       // por semitono de movimiento
    float leap = 0.8f;        // por semitono por encima de 4
    float hugeLeap = 40.0f;   // por voz que salta más de una 5ª (criterio de aceptación 2)
    float common = 0.6f;      // premio por nota común mantenida en la misma voz
    float par58 = 3.0f;       // 5ª u 8ª paralelas (lead incluida)
    float par36 = 0.0f;       // 3ª o 6ª paralelas (negativo = premio, lenguaje de coros)
    float contrary = 0.3f;    // premio por movimiento contrario a la lead
    float oblique = 0.15f;    // premio por voz quieta mientras la lead se mueve

    int colourLevel = 0;      // 0: solo lo escrito; 1: + 7ª y 9ª; 2: + 11ª y 13ª
    int window = 9;           // semitonos alrededor del registro objetivo de cada voz
};

enum class StyleId : int { Natural, Pop, RnB, Soul, Close, Open, Counterpoint, Electronic, Count };

struct Style
{
    StyleId id = StyleId::Natural;
    std::string_view name;
    std::array<int, kMaxVoices> offsets {}; // registro objetivo respecto a la lead, por prioridad de voz
    int above = 1;                           // voces preferidas por encima de la lead (con 4 voces)
    bool ornamentHold = true;                // notas de adorno: las voces se quedan (pad) o siguen por escala
    float ornamentMs = 150.0f;
    Weights w;
};

inline Style makeStyle (StyleId id)
{
    Style s;
    s.id = id;
    Weights& w = s.w;
    switch (id)
    {
        case StyleId::Natural:
            s.name = "Natural";
            s.offsets = { 4, -5, -9, -12 };
            w.par36 = -0.2f;
            break;
        case StyleId::Pop:
            s.name = "Pop";
            s.offsets = { 4, -3, -8, -12 };
            s.ornamentHold = false;
            w.par36 = -0.4f;
            w.par58 = 0.4f; // la octava bajo la lead en paralelo es idiomática
            w.reg = 0.22f;
            break;
        case StyleId::RnB:
            s.name = "R&B";
            s.offsets = { 3, -3, -5, -9 };
            w.colourLevel = 1;
            w.colour = -0.4f;
            w.cluster = 0.0f;
            w.spanTarget = 10.0f;
            w.noRoot = 0.3f;
            break;
        case StyleId::Soul:
            s.name = "Soul";
            s.offsets = { 4, -4, -9, -14 };
            w.colourLevel = 1;
            w.colour = 0.0f;
            w.par36 = -0.2f;
            break;
        case StyleId::Close:
            s.name = "Close";
            s.offsets = { 3, -3, -7, -10 };
            w.spanTarget = 9.0f;
            w.maxSpan = 12.0f;
            w.span = 0.1f;
            w.window = 8;
            break;
        case StyleId::Open:
            s.name = "Open";
            s.offsets = { 7, -7, -14, -19 };
            w.spanTarget = 24.0f;
            w.span = 0.08f;
            w.window = 10;
            break;
        case StyleId::Counterpoint:
            s.name = "Counterpoint";
            s.offsets = { 5, -5, -10, -16 };
            w.par58 = 8.0f;
            w.contrary = 0.8f;
            w.oblique = 0.4f;
            w.doubling = 1.2f;
            w.common = 0.9f;
            w.reg = 0.1f;
            w.window = 10;
            break;
        case StyleId::Electronic:
            s.name = "Electrónico";
            s.offsets = { 7, -5, -12, -17 };
            s.ornamentHold = false;
            w.par58 = -0.3f;
            w.doubling = 0.1f;
            w.reg = 0.25f;
            break;
        case StyleId::Count:
            break;
    }
    return s;
}

//==============================================================================
enum class Alt : int { A, B, C, D, Count };
inline char altLetter (Alt a) noexcept { return (char) ('A' + (int) a); }

/** Dónde van las voces respecto a la lead: donde diga el estilo, o todas a un lado (RF-HAR-04). */
enum class Height : int { Style, Above, Below };

/** Perfil de una alternativa: los pesos del estilo modificados y los desplazamientos de registro de cada voz. */
struct Profile
{
    Weights w;
    std::array<int, kMaxVoices> offsets {}; // ya ordenados de agudo a grave, solo las voces activas
    int nVoices = 4;
    int above = 1;
    bool strict = false;     // todas a un lado: el número de voces por encima de la lead no es una preferencia, es obligatorio
    bool leapLimited = true; // la alternativa D puede saltar más de una 5ª (criterio 2)
};

inline Profile makeProfile (const Style& s, Alt alt, int nVoices, Height height = Height::Style)
{
    Profile p;
    p.w = s.w;
    p.nVoices = std::clamp (nVoices, 1, kMaxVoices);
    std::array<int, kMaxVoices> o = s.offsets;
    Weights& w = p.w;
    switch (alt)
    {
        case Alt::A: // Segura: tonos del acorde, cerrada, movimiento mínimo
            w.colour = std::max (w.colour, 0.6f);
            w.move *= 1.2f;
            break;
        case Alt::B: // Color: 7ª/9ª en una voz interna
            w.colourLevel = std::min (2, w.colourLevel + 1);
            w.colour = -0.9f;
            w.noSeventh *= 0.5f;
            w.cluster *= 0.5f;
            break;
        case Alt::C: // Abierta: drop-2 y otra inversión
            o[1] -= 12;
            w.spanTarget += 10.0f;
            w.maxSpan = 99.0f;
            w.window += 3;
            w.bass = -0.6f;
            break;
        case Alt::D: // Independiente: movimiento contrario y oblicuo, notas comunes, saltos permitidos
            w.contrary = 1.0f;
            w.oblique = 0.6f;
            w.common = 1.5f;
            w.par36 = std::max (0.5f, w.par36);
            w.leap = 0.3f;
            w.hugeLeap = 0.0f;
            w.reg *= 0.5f;
            w.window += 4;
            p.leapLimited = false;
            break;
        case Alt::Count:
            break;
    }
    std::array<int, kMaxVoices> active {};
    for (int i = 0; i < p.nVoices; ++i)
        active[(size_t) i] = o[(size_t) i];
    std::sort (active.begin(), active.begin() + p.nVoices, [] (int a, int b) { return a > b; });
    if (height != Height::Style)
    {
        // Se conserva la separación del estilo, sin alejar ninguna voz de la lead más de lo que suena natural.
        const int top = active[0], low = active[(size_t) p.nVoices - 1], nearest = 4;
        const float span = (float) (top - low), room = std::clamp (w.spanTarget, 9.0f, 15.0f), scale = span > room ? room / span : 1.0f;
        for (int i = 0; i < p.nVoices; ++i)
        {
            auto& a = active[(size_t) i];
            a = height == Height::Above ? nearest + (int) (scale * (float) (a - low) + 0.5f) : -nearest - (int) (scale * (float) (top - a) + 0.5f);
        }
        p.strict = true;
    }
    p.offsets = active;
    p.above = 0;
    for (int i = 0; i < p.nVoices; ++i)
        p.above += active[(size_t) i] > 0;
    return p;
}
}
