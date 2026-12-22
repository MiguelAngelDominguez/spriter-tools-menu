#pragma once

#include <string>
#include <vector>

// Un perfil de arranque: un nombre y los servicios que incluye.
struct Perfil {
    std::string nombre;
    std::vector<std::string> servicios;

    bool operator==(const Perfil&) const = default;
};

// Persistencia de perfiles en config/perfiles.json.
class AlmacenPerfiles {
public:
    static std::vector<Perfil> cargar();
    static void guardar(const std::vector<Perfil>& perfiles);
};
