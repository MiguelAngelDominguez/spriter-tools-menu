#pragma once

#include <filesystem>

// Rutas absolutas del proyecto, resueltas contra la carpeta del ejecutable
// (no contra el directorio de trabajo).
namespace rutas {

std::filesystem::path raiz_ejecutable();
std::filesystem::path config_dir();
std::filesystem::path logs_dir();
std::filesystem::path pids_dir();

}  // namespace rutas
