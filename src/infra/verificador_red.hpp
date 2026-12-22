#pragma once

#include <string>

// Comprobaciones de red: puertos y endpoints HTTP locales.
class VerificadorRed {
public:
    // true si algo está escuchando en 127.0.0.1:<puerto>.
    static bool puerto_ocupado(int puerto);

    // true si la URL responde con un código HTTP 2xx/3xx dentro del timeout.
    static bool responde(const std::string& url, int timeout_ms = 3000);
};
