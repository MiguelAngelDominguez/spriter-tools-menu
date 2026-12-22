#pragma once

#include <optional>
#include <string>
#include <utility>
#include <vector>

// Un proceso arrancado por el menú, tal como queda guardado en disco.
struct RegistroPid {
    unsigned long pid = 0;
    std::string exe;
    std::string iniciado;
    int puerto = 0;
};

// Persistencia de PID por servicio en pids/<id>.json.
class AlmacenPids {
public:
    static void guardar(const std::string& id, const RegistroPid& registro);
    static std::optional<RegistroPid> leer(const std::string& id);
    static void borrar(const std::string& id);
    static std::vector<std::pair<std::string, RegistroPid>> listar();
};
