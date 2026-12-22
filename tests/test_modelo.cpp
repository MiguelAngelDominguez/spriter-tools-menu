// Tests del modelo: rutas, pidfiles, identidad de PID, configuración y estados.
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <thread>

#include "infra/almacen_pids.hpp"
#include "infra/configuracion.hpp"
#include "infra/lanzador_procesos.hpp"
#include "infra/rutas.hpp"
#include "infra/sistema.hpp"
#include "infra/tarea_asincrona.hpp"
#include "infra/texto.hpp"
#include "modelo/servicio.hpp"

namespace {

int fallos = 0;
int ejecutados = 0;

void registrar(bool ok, const std::string& nombre, const std::string& ubicacion) {
    ++ejecutados;
    if (!ok) {
        ++fallos;
        std::cout << "FALLO: " << nombre << "  (" << ubicacion << ")\n";
    } else {
        std::cout << "OK: " << nombre << "\n";
    }
}

}  // namespace

#define ASSERT_TRUE(expr) \
    registrar(static_cast<bool>(expr), #expr, std::string(__FILE__) + ":" + std::to_string(__LINE__))
#define ASSERT_EQ(a, b) \
    registrar((a) == (b), #a " == " #b, std::string(__FILE__) + ":" + std::to_string(__LINE__))

int main() {
    // 1. Rutas absolutas junto al ejecutable.
    ASSERT_TRUE(!rutas::raiz_ejecutable().empty());
    ASSERT_EQ(rutas::config_dir(), rutas::raiz_ejecutable() / "config");

    // 2. Almacén de pids: guardar, leer, listar, borrar.
    const std::string id = "__test_pid__";
    AlmacenPids::borrar(id);
    ASSERT_TRUE(!AlmacenPids::leer(id).has_value());
    AlmacenPids::guardar(id, RegistroPid{4242, "C:\\x\\prog.exe", "2026-12-15T10:00:00", 9999});
    const auto leido = AlmacenPids::leer(id);
    ASSERT_TRUE(leido.has_value());
    ASSERT_EQ(leido->pid, 4242ul);
    ASSERT_EQ(leido->puerto, 9999);
    ASSERT_EQ(leido->exe, std::string("C:\\x\\prog.exe"));
    ASSERT_TRUE(!AlmacenPids::listar().empty());
    AlmacenPids::borrar(id);
    ASSERT_TRUE(!AlmacenPids::leer(id).has_value());

    // 3. Identidad de PID: la imagen propia coincide consigo misma y no con otra ruta.
    const auto propia = LanzadorProcesos::imagen_de(GetCurrentProcessId());
    ASSERT_TRUE(!propia.empty());
    ASSERT_TRUE(LanzadorProcesos::proceso_coincide(GetCurrentProcessId(), propia));
    ASSERT_TRUE(!LanzadorProcesos::proceso_coincide(GetCurrentProcessId(), "C:\\no\\existe.exe"));

    // 4. Configuración: válida e inválida.
    const auto temporal = std::filesystem::temp_directory_path() / "spriter_config_test.json";
    {
        std::ofstream salida(temporal);
        salida << R"({"servicios":[{"id":"uno","nombre":"Uno","puerto":1234},{"id":"dos","nombre":"Dos","puerto":5678}]})";
    }
    Configuracion valida(temporal);
    ASSERT_EQ(valida.servicios().size(), 2u);
    ASSERT_TRUE(valida.buscar("dos") != nullptr);
    ASSERT_TRUE(valida.buscar("noexiste") == nullptr);
    {
        std::ofstream salida(temporal);
        salida << "{ esto no es json ";
    }
    bool lanzo = false;
    try {
        Configuracion invalida(temporal);
    } catch (const std::exception&) {
        lanzo = true;
    }
    ASSERT_TRUE(lanzo);
    std::filesystem::remove(temporal);

    // 5. Estados a texto.
    ASSERT_EQ(a_texto(EstadoServicio::Encendido), std::string("Encendido"));
    ASSERT_EQ(a_texto(EstadoServicio::Error), std::string("Error"));

    // 6. Limpieza de secuencias ANSI/CSI (colores, mouse, OSC).
    ASSERT_EQ(limpiar_secuencias("\x1b[32mHola\x1b[0m"), std::string("Hola"));
    ASSERT_EQ(limpiar_secuencias("\x1b[<0;4;5M"), std::string(""));
    ASSERT_EQ(limpiar_secuencias("linea 1\nlinea 2"), std::string("linea 1\nlinea 2"));
    ASSERT_EQ(limpiar_secuencias("a\x1b]0;titulo\x07" "b"), std::string("ab"));

    // 7. Helper asíncrono: no bloquea y el trabajo corre en otro hilo.
    {
        std::atomic<int> contador{0};
        auto vivo = std::make_shared<std::atomic<bool>>(true);
        const auto inicio = std::chrono::steady_clock::now();
        lanzar_asincrono(vivo, [&contador] { contador = 1; return 0; }, [](int) {});
        const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                            std::chrono::steady_clock::now() - inicio).count();
        ASSERT_TRUE(ms < 200);  // el lanzamiento no bloquea
        for (int i = 0; i < 40 && contador.load() == 0; ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        ASSERT_EQ(contador.load(), 1);  // el trabajo se ejecutó
    }

    // 8. ejecutar_comando respeta el timeout (ping tardaría ~19 s sin él).
    {
        const auto inicio = std::chrono::steady_clock::now();
        const std::string salida = ejecutar_comando("ping -n 20 127.0.0.1", 500);
        const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                            std::chrono::steady_clock::now() - inicio).count();
        ASSERT_TRUE(ms < 6000);
        (void)salida;
    }

    // 9. SPRITER_HOME resuelve rutas relativas al lanzar.
    {
        _putenv_s("SPRITER_HOME", "C:\\godot\\spriter-tools");
        const auto resultado = LanzadorProcesos::lanzar("sprite-sheet-generator", "cmd", {"/c", "exit", "0"});
        ASSERT_TRUE(resultado.ok());
        if (resultado.ok()) {
            LanzadorProcesos::matar_arbol(resultado.pid);
        }
        _putenv_s("SPRITER_HOME", "");
    }

    std::cout << "\nEjecutados: " << ejecutados << " · Fallos: " << fallos << "\n";
    return fallos == 0 ? 0 : 1;
}
