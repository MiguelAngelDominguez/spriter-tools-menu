#pragma once

#include <filesystem>
#include <string>
#include <vector>

// Un servicio gestionado por el menú (se carga de config/servicios.json).
struct ServicioConfig {
    std::string id;
    std::string nombre;
    std::string tipo;                 // "motor" | "web" | "llm"
    std::string ruta;
    std::string comando;
    std::vector<std::string> argumentos;
    int puerto = 0;
    std::string health;
    std::string abrir_en;
    int timeout_arranque_s = 60;
    bool siempre_encendido = false;
};

// Lee y valida la configuración del menú.
class Configuracion {
public:
    explicit Configuracion(const std::filesystem::path& ruta);

    const std::vector<ServicioConfig>& servicios() const { return servicios_; }
    const ServicioConfig* buscar(const std::string& id) const;

private:
    std::vector<ServicioConfig> servicios_;
};
