#include "modelo/servicio.hpp"

#include <utility>

std::string a_texto(EstadoServicio estado) {
    switch (estado) {
        case EstadoServicio::Apagado:
            return "Apagado";
        case EstadoServicio::Arrancando:
            return "Arrancando";
        case EstadoServicio::Encendido:
            return "Encendido";
        case EstadoServicio::Error:
            return "Error";
    }
    return "?";
}

Servicio::Servicio(ServicioConfig config) : config_(std::move(config)) {}

void Servicio::cambiar_estado(EstadoServicio nuevo, std::string mensaje) {
    estado_ = nuevo;
    mensaje_ = std::move(mensaje);
}
