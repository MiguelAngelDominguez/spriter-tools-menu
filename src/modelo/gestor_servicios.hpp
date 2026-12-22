#pragma once

#include <memory>
#include <string>
#include <vector>

#include "infra/configuracion.hpp"
#include "infra/sistema.hpp"
#include "modelo/servicio.hpp"

// Dueño y coordinador de todos los servicios del menú.
class GestorServicios {
public:
    explicit GestorServicios(const Configuracion& configuracion);

    const std::vector<std::unique_ptr<Servicio>>& servicios() const noexcept { return servicios_; }

    Servicio* buscar(const std::string& id);
    const Servicio* buscar(const std::string& id) const;

    // Arranca respetando la regla "un motor de imagen a la vez".
    bool arrancar(const std::string& id, std::string& error);
    bool apagar(const std::string& id, std::string& error);
    bool reiniciar(const std::string& id, std::string& error);

    // Smoke test: comprueba que el servicio responde.
    bool probar(const std::string& id, std::string& resultado);

    // Apaga todo lo apagable. Devuelve cuántos apagó.
    int apagar_todo();

    void refrescar_todos();
    void refrescar(const std::string& id);

    // Nombre del motor de imagen activo, o "" si ninguno.
    std::string motor_encendido() const;

    // Estado del hardware y utilidades del sistema.
    ResumenSistema resumen_sistema() const;
    std::string actualizar_repos();
    bool abrir_carpeta(const std::string& id, std::string& resultado);

private:
    static std::unique_ptr<Servicio> crear(const ServicioConfig& configuracion);

    std::vector<std::unique_ptr<Servicio>> servicios_;
};
