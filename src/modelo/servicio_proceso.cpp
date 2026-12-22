#include "modelo/servicio_proceso.hpp"

#include <algorithm>
#include <chrono>
#include <ctime>
#include <deque>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include "infra/almacen_pids.hpp"
#include "infra/lanzador_procesos.hpp"
#include "infra/rutas.hpp"
#include "infra/texto.hpp"
#include "infra/verificador_red.hpp"

namespace {

std::string ahora_iso() {
    const auto ahora = std::chrono::system_clock::now();
    const std::time_t t = std::chrono::system_clock::to_time_t(ahora);
    std::tm tm{};
    localtime_s(&tm, &t);
    char buffer[32]{};
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%S", &tm);
    return buffer;
}

}  // namespace

void ServicioProceso::arrancar() {
    if (estado_ == EstadoServicio::Encendido) {
        cambiar_estado(EstadoServicio::Encendido, "Ya está encendido");
        return;
    }
    if (pid_ != 0 && LanzadorProcesos::sigue_vivo(static_cast<DWORD>(pid_))) {
        cambiar_estado(EstadoServicio::Encendido, "Ya está corriendo (PID " + std::to_string(pid_) + ")");
        return;
    }
    if (config_.puerto > 0 && VerificadorRed::puerto_ocupado(config_.puerto)) {
        cambiar_estado(EstadoServicio::Error,
                       "El puerto " + std::to_string(config_.puerto) + " ya está ocupado por otro proceso");
        return;
    }

    cambiar_estado(EstadoServicio::Arrancando, "Arrancando...");
    std::error_code ec;
    std::filesystem::create_directories(rutas::logs_dir(), ec);
    const std::string ruta_log = (rutas::logs_dir() / (id() + ".log")).string();
    const ResultadoLanzamiento resultado =
        LanzadorProcesos::lanzar(config_.ruta, config_.comando, config_.argumentos, ruta_log);
    if (!resultado.ok()) {
        cambiar_estado(EstadoServicio::Error, resultado.error);
        return;
    }
    pid_ = resultado.pid;
    exe_ = LanzadorProcesos::imagen_de(static_cast<DWORD>(pid_));
    AlmacenPids::guardar(id(), RegistroPid{pid_, exe_.string(), ahora_iso(), config_.puerto});
    cambiar_estado(EstadoServicio::Arrancando,
                   "Proceso lanzado (PID " + std::to_string(pid_) + "), esperando respuesta...");
}

void ServicioProceso::apagar() {
    if (pid_ == 0) {
        if (const auto registro = AlmacenPids::leer(id())) {
            pid_ = registro->pid;
            exe_ = registro->exe;
        }
    }
    if (pid_ == 0 && config_.puerto > 0) {
        // Adopta un proceso desacoplado que siga escuchando en el puerto.
        if (const auto pid_puerto = LanzadorProcesos::pid_por_puerto(config_.puerto)) {
            pid_ = *pid_puerto;
            exe_ = LanzadorProcesos::imagen_de(static_cast<DWORD>(pid_));
        }
    }
    if (pid_ == 0) {
        cambiar_estado(EstadoServicio::Apagado, "No había ningún proceso registrado");
        return;
    }

    const DWORD pid = static_cast<DWORD>(pid_);
    if (!LanzadorProcesos::sigue_vivo(pid)) {
        AlmacenPids::borrar(id());
        pid_ = 0;
        exe_.clear();
        cambiar_estado(EstadoServicio::Apagado, "El proceso ya no existía");
        return;
    }
    if (!LanzadorProcesos::proceso_coincide(pid, exe_)) {
        AlmacenPids::borrar(id());
        pid_ = 0;
        exe_.clear();
        cambiar_estado(EstadoServicio::Error, "El PID ya pertenece a otro proceso: no se tocó");
        return;
    }

    const bool ok = LanzadorProcesos::matar_arbol(pid);
    AlmacenPids::borrar(id());
    pid_ = 0;
    exe_.clear();
    if (ok) {
        cambiar_estado(EstadoServicio::Apagado, "Apagado completo");
    } else {
        cambiar_estado(EstadoServicio::Error, "No se pudo terminar el proceso");
    }
}

bool ServicioProceso::saludable() const {
    if (config_.health.empty()) {
        return false;
    }
    return VerificadorRed::responde(config_.health, 3000);
}

void ServicioProceso::marcar_salud(bool ok) {
    if (pid_ == 0) {
        if (estado_ != EstadoServicio::Error) {
            cambiar_estado(EstadoServicio::Apagado, "Apagado");
        }
        return;
    }
    if (ok) {
        cambiar_estado(EstadoServicio::Encendido, "Respondiendo en el puerto " + std::to_string(puerto()));
    } else {
        cambiar_estado(EstadoServicio::Arrancando, "Proceso vivo, aún sin respuesta...");
    }
}

void ServicioProceso::refrescar() {
    // Adoptar un proceso de una sesión anterior si existe pidfile válido.
    if (pid_ == 0) {
        if (const auto registro = AlmacenPids::leer(id())) {
            const DWORD pid = static_cast<DWORD>(registro->pid);
            if (LanzadorProcesos::sigue_vivo(pid) && LanzadorProcesos::proceso_coincide(pid, registro->exe)) {
                adoptar(*registro);
            } else {
                AlmacenPids::borrar(id());
            }
        }
    }

    if (pid_ == 0) {
        if (estado_ != EstadoServicio::Error) {
            cambiar_estado(EstadoServicio::Apagado, "Apagado");
        }
        return;
    }
    if (!LanzadorProcesos::sigue_vivo(static_cast<DWORD>(pid_))) {
        AlmacenPids::borrar(id());
        pid_ = 0;
        cambiar_estado(EstadoServicio::Apagado, "El proceso terminó");
        return;
    }
    if (saludable()) {
        cambiar_estado(EstadoServicio::Encendido, "Respondiendo en el puerto " + std::to_string(puerto()));
    } else {
        cambiar_estado(EstadoServicio::Arrancando, "Proceso vivo, aún sin respuesta...");
    }
}

void ServicioProceso::adoptar(const RegistroPid& registro) {
    pid_ = registro.pid;
    exe_ = registro.exe;
}

std::string ServicioProceso::leer_log(int max_lineas) const {
    const auto ruta = rutas::logs_dir() / (id() + ".log");
    std::ifstream archivo(ruta, std::ios::binary);
    if (!archivo) {
        return "(sin log todavía)";
    }
    archivo.seekg(0, std::ios::end);
    const std::streamoff tamano = archivo.tellg();
    constexpr std::streamoff kBloque = 64 * 1024;
    const std::streamoff inicio = std::max<std::streamoff>(0, tamano - kBloque);
    archivo.seekg(inicio);
    std::string contenido(static_cast<size_t>(tamano - inicio), '\0');
    archivo.read(contenido.data(), static_cast<std::streamsize>(contenido.size()));

    std::deque<std::string> lineas;
    std::istringstream flujo(contenido);
    std::string linea;
    bool primera = true;
    while (std::getline(flujo, linea)) {
        if (primera && inicio > 0) {
            primera = false;
            continue;  // la primera línea puede estar cortada
        }
        primera = false;
        lineas.push_back(linea);
        if (static_cast<int>(lineas.size()) > max_lineas) {
            lineas.pop_front();
        }
    }
    std::string salida;
    for (const auto& l : lineas) {
        salida += l + "\n";
    }
    return limpiar_secuencias(salida);
}
