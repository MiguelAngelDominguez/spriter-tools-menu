#include "modelo/perfiles.hpp"

#include <filesystem>
#include <fstream>
#include <utility>

#include <nlohmann/json.hpp>

#include "infra/rutas.hpp"

using json = nlohmann::json;

std::vector<Perfil> AlmacenPerfiles::cargar() {
    std::vector<Perfil> perfiles;
    std::ifstream archivo(rutas::config_dir() / "perfiles.json");
    if (!archivo) {
        return perfiles;
    }
    try {
        const json datos = json::parse(archivo);
        for (const auto& item : datos.at("perfiles")) {
            Perfil perfil;
            perfil.nombre = item.at("nombre").get<std::string>();
            perfil.servicios = item.value("servicios", std::vector<std::string>{});
            perfiles.push_back(std::move(perfil));
        }
    } catch (const json::exception&) {
        return {};  // archivo corrupto: se ignora
    }
    return perfiles;
}

void AlmacenPerfiles::guardar(const std::vector<Perfil>& perfiles) {
    std::error_code ec;
    std::filesystem::create_directories(rutas::config_dir(), ec);
    json datos;
    datos["perfiles"] = json::array();
    for (const auto& perfil : perfiles) {
        datos["perfiles"].push_back({{"nombre", perfil.nombre}, {"servicios", perfil.servicios}});
    }
    std::ofstream archivo(rutas::config_dir() / "perfiles.json");
    if (archivo) {
        archivo << datos.dump(2) << "\n";
    }
}
