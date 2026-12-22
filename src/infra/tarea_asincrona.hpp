#pragma once

#include <atomic>
#include <memory>
#include <thread>
#include <utility>

#include <rtxui/rtxui.hpp>

// Ejecuta `trabajo` en un hilo y entrega su resultado al hilo de la UI con
// PostTask, solo si el componente sigue vivo. La UI nunca se bloquea.
//
// Uso:
//   lanzar_asincrono(vivo_,
//       [this] { return gestor_.resumen_sistema(); },
//       [this](ResumenSistema r) { aplicar_resumen(r); });
template <typename Trabajo, typename Entrega>
void lanzar_asincrono(std::shared_ptr<std::atomic<bool>> vivo, Trabajo trabajo, Entrega entrega) {
    std::thread([vivo, trabajo = std::move(trabajo), entrega = std::move(entrega)]() mutable {
        auto resultado = trabajo();  // trabajo pesado, fuera del hilo UI
        if (!vivo->load()) {
            return;
        }
        rtxui::PostTask(
            [vivo, entrega = std::move(entrega), resultado = std::move(resultado)]() mutable {
                if (vivo->load()) {
                    entrega(std::move(resultado));  // de vuelta en el hilo UI
                }
            });
    }).detach();
}
