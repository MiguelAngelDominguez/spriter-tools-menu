#pragma once

#include <filesystem>
#include <string>

// Datos del hardware y utilidades del sistema operativo.
struct ResumenSistema {
    std::string gpu;
    int vram_usada_mb = 0;
    int vram_total_mb = 0;
    int util_pct = 0;
    unsigned long long disco_libre_gb = 0;
};

ResumenSistema resumen_sistema();

// Abre una carpeta o archivo con la aplicación predeterminada de Windows.
bool abrir_ruta(const std::filesystem::path& ruta);

// Ejecuta un comando capturando su salida, con timeout. El proceso hijo
// nunca escribe en la consola que controla la UI.
std::string ejecutar_comando(const std::string& comando, int timeout_ms = 5000);
