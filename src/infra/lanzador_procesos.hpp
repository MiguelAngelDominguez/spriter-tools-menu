#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#ifdef RGB
#undef RGB  // choca con rtxui::Color::RGB
#endif

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

struct ResultadoLanzamiento {
    DWORD pid = 0;
    std::string error;

    bool ok() const { return pid != 0; }
};

// Lanza procesos y los termina por árbol completo.
class LanzadorProcesos {
public:
    // Si ruta_log no está vacía, la salida del proceso se agrega a ese archivo.
    static ResultadoLanzamiento lanzar(const std::string& directorio,
                                       const std::string& comando,
                                       const std::vector<std::string>& argumentos,
                                       const std::string& ruta_log = "");

    // Mata el proceso y todos sus descendientes (recursivo).
    // Con exe_esperado no vacío, solo actúa si el PID corresponde a esa imagen
    // (protege contra PIDs reciclados).
    static bool matar_arbol(DWORD pid, const std::filesystem::path& exe_esperado = {});

    static bool sigue_vivo(DWORD pid);

    // Ruta de la imagen del proceso, o vacía si no se puede consultar.
    static std::filesystem::path imagen_de(DWORD pid);

    static bool proceso_coincide(DWORD pid, const std::filesystem::path& exe_esperado);

    // Proceso que escucha en un puerto TCP local, si hay alguno.
    static std::optional<DWORD> pid_por_puerto(int puerto);

private:
    static std::vector<DWORD> hijos_de(DWORD pid);
};
