#pragma once

#include <filesystem>
#include <string>

#include "infra/almacen_pids.hpp"
#include "modelo/servicio.hpp"

// Servicio respaldado por un proceso local (arranca y se apaga de verdad).
class ServicioProceso : public Servicio {
public:
    using Servicio::Servicio;

    void arrancar() override;
    void apagar() override;
    bool saludable() const override;
    void marcar_salud(bool ok) override;
    void refrescar() override;

    // Recupera un proceso de una sesión anterior desde su pidfile.
    void adoptar(const RegistroPid& registro);

    // Últimas líneas del log del servicio.
    std::string leer_log(int max_lineas) const override;

protected:
    unsigned long pid_ = 0;
    std::filesystem::path exe_;
};
