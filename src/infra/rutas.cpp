#include "infra/rutas.hpp"

#include <windows.h>

namespace rutas {

std::filesystem::path raiz_ejecutable() {
    wchar_t buffer[MAX_PATH]{};
    const DWORD tamano = GetModuleFileNameW(nullptr, buffer, MAX_PATH);
    if (tamano == 0) {
        return std::filesystem::current_path();
    }
    return std::filesystem::path(buffer).parent_path();
}

std::filesystem::path config_dir() { return raiz_ejecutable() / "config"; }
std::filesystem::path logs_dir() { return raiz_ejecutable() / "logs"; }
std::filesystem::path pids_dir() { return raiz_ejecutable() / "pids"; }

}  // namespace rutas
