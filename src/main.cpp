#include <rtxui/rtxui.hpp>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <chrono>
#include <iostream>
#include <string>
#include <thread>

#include "infra/configuracion.hpp"
#include "infra/instancia_unica.hpp"
#include "infra/rutas.hpp"
#include "modelo/gestor_servicios.hpp"
#include "modelo/servicio.hpp"
#include "ui/app_component.hpp"

namespace {

// Modo no interactivo para validar arranque/apagado real sin la TUI.
int ejecutar_prueba() {
    Configuracion configuracion(rutas::config_dir() / "servicios.json");
    GestorServicios gestor(configuracion);

    const auto imprimir = [&gestor]() {
        for (const auto& servicio : gestor.servicios()) {
            std::cout << "  " << servicio->nombre() << " :" << servicio->puerto()
                      << " [" << a_texto(servicio->estado()) << "] " << servicio->mensaje() << "\n";
        }
    };

    gestor.refrescar_todos();
    std::cout << "== Estado inicial ==\n";
    imprimir();

    std::string error;

    std::cout << "\n== Arrancar un motor (AssetsMaker) ==\n";
    if (!gestor.arrancar("assetsmaker", error)) {
        std::cout << "ERROR: " << error << "\n";
    }

    std::cout << "\n== Intentar arrancar otro motor (debe rechazarlo) ==\n";
    if (!gestor.arrancar("comfy_pixel", error)) {
        std::cout << "  Rechazado correctamente: " << error << "\n";
    } else {
        std::cout << "  PROBLEMA: no aplicó la regla de un motor a la vez\n";
    }

    std::cout << "\n== Apagar el motor ==\n";
    if (!gestor.apagar("assetsmaker", error)) {
        std::cout << "ERROR: " << error << "\n";
    }

    std::cout << "\n== Arrancar el servicio web y comprobar health ==\n";
    if (!gestor.arrancar("sprites", error)) {
        std::cout << "ERROR: " << error << "\n";
    }
    std::this_thread::sleep_for(std::chrono::seconds(4));
    gestor.refrescar("sprites");
    imprimir();

    std::cout << "\n== Apagar el servicio web ==\n";
    if (!gestor.apagar("sprites", error)) {
        std::cout << "ERROR: " << error << "\n";
    }
    std::this_thread::sleep_for(std::chrono::seconds(1));

    std::cout << "\n== Estado final ==\n";
    imprimir();
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    // La UI usa UTF-8 (glifos y acentos): fuerza el code page de la consola.
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    try {
        if (argc > 1 && std::string(argv[1]) == "--probar") {
            return ejecutar_prueba();
        }
        // Una sola instancia del menú interactivo a la vez.
        InstanciaUnica instancia;
        if (instancia.ya_existe()) {
            std::cout << "Ya hay otra instancia del menú abierta.\n";
            return 0;
        }
        Configuracion configuracion(rutas::config_dir() / "servicios.json");
        auto componente = rtxui::Ref<AppComponent>::New(configuracion);
        rtxui::Screen screen(componente);
        componente->pantalla = &screen;
        screen.SetInline(false);
        screen.Loop();
    } catch (const std::exception& error) {
        std::cerr << "\nError: " << error.what() << "\n";
        std::cerr << "Ruta de configuración esperada: " << (rutas::config_dir() / "servicios.json") << "\n";
        std::cerr << "Presiona Enter para salir...";
        std::cin.get();
        return 1;
    }
    return 0;
}
