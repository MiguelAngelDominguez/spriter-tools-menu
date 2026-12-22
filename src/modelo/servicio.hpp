#pragma once

#include <string>

#include "infra/configuracion.hpp"

enum class EstadoServicio { Apagado, Arrancando, Encendido, Error };

std::string a_texto(EstadoServicio estado);

// Interfaz común de todo lo que el menú puede gestionar.
// Es abstracta: define el contrato y delega la implementación en las derivadas.
class Servicio {
public:
    explicit Servicio(ServicioConfig config);
    virtual ~Servicio() = default;

    // Los servicios son dueños de procesos: no se copian.
    Servicio(const Servicio&) = delete;
    Servicio& operator=(const Servicio&) = delete;

    const ServicioConfig& config() const noexcept { return config_; }
    const std::string& id() const noexcept { return config_.id; }
    const std::string& nombre() const noexcept { return config_.nombre; }
    int puerto() const noexcept { return config_.puerto; }
    EstadoServicio estado() const noexcept { return estado_; }
    const std::string& mensaje() const noexcept { return mensaje_; }

    // Interfaz polimórfica.
    virtual bool es_motor() const = 0;
    virtual bool siempre_encendido() const { return false; }
    virtual void arrancar() = 0;
    virtual void apagar() = 0;
    virtual bool saludable() const = 0;
    virtual void marcar_salud(bool ok) = 0;
    virtual void refrescar() = 0;
    virtual std::string leer_log(int max_lineas = 200) const { return "(este servicio no tiene log)"; }

protected:
    void cambiar_estado(EstadoServicio nuevo, std::string mensaje);

    ServicioConfig config_;
    EstadoServicio estado_ = EstadoServicio::Apagado;
    std::string mensaje_ = "Apagado";
};
