// Registro de la voz principal (RF-AN-07, D-024): fija la nota más grave que se analiza y, con ella, la ventana y la latencia.
#pragma once

namespace vc
{
enum class Register
{
    Grave, // desde D2 (73 Hz): bajos y barítonos
    Media, // desde A2 (110 Hz): tenores y barítonos agudos
    Aguda  // desde E3 (165 Hz): contraltos, mezzos y sopranos
};

inline float registerMinF0 (Register r) noexcept
{
    switch (r)
    {
        case Register::Grave: return 72.0f;
        case Register::Media: return 108.0f;
        case Register::Aguda: break;
    }
    return 160.0f;
}

inline const char* registerName (Register r) noexcept
{
    switch (r)
    {
        case Register::Grave: return "Grave";
        case Register::Media: return "Media";
        case Register::Aguda: break;
    }
    return "Aguda";
}
}
