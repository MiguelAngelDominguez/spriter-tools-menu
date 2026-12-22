#include "modelo/gestor_servicios.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <string>
#include <thread>

#include "infra/rutas.hpp"
#include "infra/sistema.hpp"
#include "infra/verificador_red.hpp"
#include "modelo/derivadas.hpp"

GestorServicios::GestorServicios(const Configuracion& configuracion) {
    for (const auto& cfg : configuracion.servicios()) {
        servicios_.push_back(crear(cfg));
    }
}

std::unique_ptr<Servicio> GestorServicios::crear(const ServicioConfig& configuracion) {
    if (configuracion.tipo == "llm" || configuracion.siempre_encendido) {
        return std::make_unique<LlmService>(configuracion);
    }
    if (configuracion.tipo == "web") {
        return std::make_unique<WebService>(configuracion);
    }
    if (configuracion.id.rfind("a1111", 0) == 0) {
        return std::make_unique<DiffusionService>(configuracion);
    }
    return std::make_unique<ComfyService>(configuracion);
}

Servicio* GestorServicios::buscar(const std::string& id) {
    const auto it = std::find_if(servicios_.begin(), servicios_.end(),
                                [&id](const std::unique_ptr<Servicio>& servicio) {
                                    return servicio->id() == id;
                                });
    return it == servicios_.end() ? nullptr : it->get();
}

const Servicio* GestorServicios::buscar(const std::string& id) const {
    const auto it = std::find_if(servicios_.begin(), servicios_.end(),
                                [&id](const std::unique_ptr<Servicio>& servicio) {
                                    return servicio->id() == id;
                                });
    return it == servicios_.end() ? nullptr : it->get();
}

bool GestorServicios::arrancar(const std::string& id, std::string& error) {
    Servicio* servicio = buscar(id);
    if (servicio == nullptr) {
        error = "No existe el servicio: " + id;
        return false;
    }
    if (servicio->siempre_encendido()) {
        servicio->arrancar();
        return true;
    }
    if (servicio->es_motor()) {
        const std::string activo = motor_encendido();
        if (!activo.empty() && activo != servicio->nombre()) {
            error = "Primero apaga «" + activo + "» (solo un motor de imagen a la vez).";
            return false;
        }
    }
    servicio->arrancar();
    return true;
}

bool GestorServicios::apagar(const std::string& id, std::string& error) {
    Servicio* servicio = buscar(id);
    if (servicio == nullptr) {
        error = "No existe el servicio: " + id;
        return false;
    }
    if (servicio->siempre_encendido()) {
        error = "«" + servicio->nombre() + "» siempre está encendido y no se apaga desde el menú.";
        return false;
    }
    servicio->apagar();
    return true;
}

int GestorServicios::apagar_todo() {    int apagados = 0;
    for (auto& servicio : servicios_) {
        if (servicio->siempre_encendido()) {
            continue;
        }
        const EstadoServicio estado = servicio->estado();
        if (estado == EstadoServicio::Encendido || estado == EstadoServicio::Arrancando) {
            servicio->apagar();
            ++apagados;
        }
    }
    return apagados;
}

void GestorServicios::refrescar_todos() {
    for (auto& servicio : servicios_) {
        servicio->refrescar();
    }
}

void GestorServicios::refrescar(const std::string& id) {
    if (Servicio* servicio = buscar(id)) {
        servicio->refrescar();
    }
}

std::string GestorServicios::motor_encendido() const {
    for (const auto& servicio : servicios_) {
        if (!servicio->es_motor()) {
            continue;
        }
        const EstadoServicio estado = servicio->estado();
        if (estado == EstadoServicio::Encendido || estado == EstadoServicio::Arrancando) {
            return servicio->nombre();
        }
    }
    return {};
}

bool GestorServicios::reiniciar(const std::string& id, std::string& error) {
    if (!apagar(id, error)) {
        return false;
    }
    const Servicio* servicio = buscar(id);
    const int puerto = servicio != nullptr ? servicio->puerto() : 0;
    for (int i = 0; i < 30 && puerto > 0 && VerificadorRed::puerto_ocupado(puerto); ++i) {
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
    return arrancar(id, error);
}

bool GestorServicios::probar(const std::string& id, std::string& resultado) {
    Servicio* servicio = buscar(id);
    if (servicio == nullptr) {
        resultado = "No existe el servicio: " + id;
        return false;
    }
    if (servicio->saludable()) {
        resultado = servicio->nombre() + ": OK (responde correctamente)";
        return true;
    }
    resultado = servicio->nombre() + ": FALLO (no responde en el puerto " +
                std::to_string(servicio->puerto()) + ")";
    return false;
}

ResumenSistema GestorServicios::resumen_sistema() const {
    return ::resumen_sistema();
}

std::string GestorServicios::actualizar_repos() {
    std::string salida;
    for (const auto& servicio : servicios_) {
        const std::string ruta = servicio->config().ruta;
        if (ruta.empty() || !std::filesystem::exists(std::filesystem::path(ruta) / ".git")) {
            continue;
        }
        // Pipe propio y timeout: el hijo no toca la consola de la UI.
        const std::string respuesta =
            ejecutar_comando("git -C \"" + ruta + "\" pull --ff-only 2>&1", 120000);
        salida += "== " + servicio->nombre() + " ==\n" + respuesta;
    }
    return salida.empty() ? "No hay repos que actualizar." : salida;
}

bool GestorServicios::abrir_carpeta(const std::string& id, std::string& resultado) {
    if (id == "__logs__") {
        return abrir_ruta(rutas::logs_dir());
    }
    if (id == "__config__") {
        return abrir_ruta(rutas::config_dir());
    }
    const Servicio* servicio = buscar(id);
    if (servicio == nullptr) {
        resultado = "No existe el servicio: " + id;
        return false;
    }
    const std::string ruta = servicio->config().ruta;
    if (ruta.empty() || !std::filesystem::exists(ruta)) {
        resultado = "La carpeta no existe: " + (ruta.empty() ? "(sin ruta)" : ruta);
        return false;
    }
    return abrir_ruta(ruta);
}
