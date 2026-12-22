#include "infra/configuracion.hpp"

#include <fstream>
#include <stdexcept>

#include <nlohmann/json.hpp>

using json = nlohmann::json;

namespace {

ServicioConfig leer_servicio(const json& datos) {
    ServicioConfig cfg;
    cfg.id = datos.at("id").get<std::string>();
    cfg.nombre = datos.value("nombre", cfg.id);
    cfg.tipo = datos.value("tipo", "web");
    cfg.ruta = datos.value("ruta", "");
    cfg.comando = datos.value("comando", "");
    if (datos.contains("argumentos")) {
        cfg.argumentos = datos.at("argumentos").get<std::vector<std::string>>();
    }
    cfg.puerto = datos.value("puerto", 0);
    cfg.health = datos.value("health", "");
    cfg.abrir_en = datos.value("abrir_en", "");
    cfg.timeout_arranque_s = datos.value("timeout_arranque_s", 60);
    cfg.siempre_encendido = datos.value("siempre_encendido", false);
    return cfg;
}

}  // namespace

Configuracion::Configuracion(const std::filesystem::path& ruta) {
    std::ifstream archivo(ruta);
    if (!archivo) {
        throw std::runtime_error("No se pudo abrir la configuración: " + ruta.string());
    }

    json datos;
    try {
        archivo >> datos;
    } catch (const json::parse_error& error) {
        throw std::runtime_error("JSON inválido en " + ruta.string() + ": " + error.what());
    }

    if (!datos.contains("servicios") || !datos.at("servicios").is_array()) {
        throw std::runtime_error("La configuración no tiene la lista 'servicios'.");
    }

    for (const auto& item : datos.at("servicios")) {
        ServicioConfig cfg = leer_servicio(item);
        if (cfg.id.empty()) {
            throw std::runtime_error("Hay un servicio sin 'id' en la configuración.");
        }
        servicios_.push_back(std::move(cfg));
    }
}

const ServicioConfig* Configuracion::buscar(const std::string& id) const {
    for (const auto& servicio : servicios_) {
        if (servicio.id == id) {
            return &servicio;
        }
    }
    return nullptr;
}
