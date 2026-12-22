#include "infra/almacen_pids.hpp"

#include <filesystem>
#include <fstream>

#include <nlohmann/json.hpp>

#include "infra/rutas.hpp"

using json = nlohmann::json;

namespace {

std::filesystem::path archivo_de(const std::string& id) {
    return rutas::pids_dir() / (id + ".json");
}

}  // namespace

void AlmacenPids::guardar(const std::string& id, const RegistroPid& registro) {
    std::error_code ec;
    std::filesystem::create_directories(rutas::pids_dir(), ec);
    json datos;
    datos["pid"] = registro.pid;
    datos["exe"] = registro.exe;
    datos["iniciado"] = registro.iniciado;
    datos["puerto"] = registro.puerto;
    std::ofstream archivo(archivo_de(id));
    if (archivo) {
        archivo << datos.dump(2) << "\n";
    }
}

std::optional<RegistroPid> AlmacenPids::leer(const std::string& id) {
    std::ifstream archivo(archivo_de(id));
    if (!archivo) {
        return std::nullopt;
    }
    try {
        const json datos = json::parse(archivo);
        RegistroPid registro;
        registro.pid = datos.at("pid").get<unsigned long>();
        registro.exe = datos.value("exe", "");
        registro.iniciado = datos.value("iniciado", "");
        registro.puerto = datos.value("puerto", 0);
        return registro;
    } catch (const json::exception&) {
        return std::nullopt;  // pidfile corrupto: se descarta
    }
}

void AlmacenPids::borrar(const std::string& id) {
    std::error_code ec;
    std::filesystem::remove(archivo_de(id), ec);
}

std::vector<std::pair<std::string, RegistroPid>> AlmacenPids::listar() {
    std::vector<std::pair<std::string, RegistroPid>> registros;
    std::error_code ec;
    if (!std::filesystem::exists(rutas::pids_dir(), ec)) {
        return registros;
    }
    for (const auto& entrada : std::filesystem::directory_iterator(rutas::pids_dir(), ec)) {
        if (entrada.path().extension() != ".json") {
            continue;
        }
        const std::string id = entrada.path().stem().string();
        if (auto registro = leer(id)) {
            registros.emplace_back(id, *registro);
        }
    }
    return registros;
}
