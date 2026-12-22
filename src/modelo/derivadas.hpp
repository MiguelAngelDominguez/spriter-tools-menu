#pragma once

#include "modelo/servicio.hpp"
#include "modelo/servicio_proceso.hpp"
#include "infra/lanzador_procesos.hpp"
#include "infra/verificador_red.hpp"

#include <cstdlib>
#include <filesystem>

// Servicio web (ej. sprite-sheet-generator): no es un motor de imagen.
class WebService final : public ServicioProceso {
public:
    using ServicioProceso::ServicioProceso;
    bool es_motor() const override { return false; }
};

// A1111: motor de difusión.
class DiffusionService final : public ServicioProceso {
public:
    using ServicioProceso::ServicioProceso;
    bool es_motor() const override { return true; }
};

// ComfyUI: motor de imagen.
class ComfyService final : public ServicioProceso {
public:
    using ServicioProceso::ServicioProceso;
    bool es_motor() const override { return true; }
};

// Ollama: LLM local del sistema. Nunca se apaga desde el menú.
class LlmService final : public Servicio {
public:
    using Servicio::Servicio;

    bool es_motor() const override { return false; }
    bool siempre_encendido() const override { return true; }

    void arrancar() override {
        cambiar_estado(EstadoServicio::Encendido, "Servicio del sistema (siempre encendido)");
    }
    void apagar() override {
        cambiar_estado(EstadoServicio::Encendido, "No se puede apagar: siempre encendido");
    }
    bool saludable() const override {
        return !config_.health.empty() && VerificadorRed::responde(config_.health, 3000);
    }
    void marcar_salud(bool ok) override {
        if (ok) {
            cambiar_estado(EstadoServicio::Encendido, "LLM local disponible");
        } else {
            cambiar_estado(EstadoServicio::Error, "Ollama no responde en el puerto " + std::to_string(puerto()));
        }
    }
    void refrescar() override {
        marcar_salud(saludable());
    }

    // Inicia el servicio de Ollama si está caído (nunca se apaga desde el menú).
    void iniciar_ollama() {
        const char* local = std::getenv("LOCALAPPDATA");
        if (local == nullptr) {
            cambiar_estado(EstadoServicio::Error, "No se encontró LOCALAPPDATA");
            return;
        }
        const std::filesystem::path exe =
            std::filesystem::path(local) / "Programs" / "Ollama" / "ollama.exe";
        const ResultadoLanzamiento resultado =
            LanzadorProcesos::lanzar(exe.parent_path().string(), exe.string(), {"serve"});
        if (resultado.ok()) {
            cambiar_estado(EstadoServicio::Arrancando, "Iniciando Ollama...");
        } else {
            cambiar_estado(EstadoServicio::Error, resultado.error);
        }
    }
};
