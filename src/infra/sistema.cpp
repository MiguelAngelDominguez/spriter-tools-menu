#include "infra/sistema.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shellapi.h>

#include <algorithm>
#include <filesystem>
#include <sstream>
#include <string>

#include "infra/rutas.hpp"
#include "infra/texto.hpp"

namespace {

std::wstring a_ancho(const std::string& texto) {
    if (texto.empty()) {
        return {};
    }
    const int tamano = MultiByteToWideChar(CP_UTF8, 0, texto.c_str(), static_cast<int>(texto.size()), nullptr, 0);
    std::wstring salida(static_cast<size_t>(tamano), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, texto.c_str(), static_cast<int>(texto.size()), salida.data(), tamano);
    return salida;
}

}  // namespace

// Ejecuta un comando capturando su salida, sin que el hijo pueda escribir en la
// consola que controla la UI: stdout/stderr van a un pipe propio y stdin a NUL.
// La lectura tiene timeout: si el hijo se cuelga, se termina y se devuelve lo leído.
std::string ejecutar_comando(const std::string& comando, int timeout_ms) {
    SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};  // handles heredables
    HANDLE lectura = nullptr;
    HANDLE escritura = nullptr;
    if (!CreatePipe(&lectura, &escritura, &sa, 0)) {
        return {};
    }
    SetHandleInformation(lectura, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = escritura;
    si.hStdError = escritura;
    si.hStdInput = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                              &sa, OPEN_EXISTING, 0, nullptr);

    std::wstring linea = L"cmd.exe /c " + a_ancho(comando);
    PROCESS_INFORMATION pi{};
    std::string salida;
    if (CreateProcessW(nullptr, linea.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr,
                       nullptr, &si, &pi)) {
        CloseHandle(escritura);
        escritura = nullptr;

        char buffer[256];
        const DWORD limite = GetTickCount() + static_cast<DWORD>(timeout_ms);
        bool terminado = false;
        while (!terminado) {
            DWORD disponibles = 0;
            if (!PeekNamedPipe(lectura, nullptr, 0, nullptr, &disponibles, nullptr)) {
                break;
            }
            if (disponibles > 0) {
                DWORD leidos = 0;
                const DWORD pedir = std::min<DWORD>(sizeof(buffer) - 1, disponibles);
                if (!ReadFile(lectura, buffer, pedir, &leidos, nullptr) || leidos == 0) {
                    break;
                }
                buffer[leidos] = '\0';
                salida += buffer;
                continue;
            }
            if (WaitForSingleObject(pi.hProcess, 50) == WAIT_OBJECT_0) {
                terminado = true;
            } else if (GetTickCount() > limite) {
                TerminateProcess(pi.hProcess, 1);
                terminado = true;
            }
        }
        // Drena lo que haya quedado en el pipe.
        for (;;) {
            DWORD disponibles = 0;
            if (!PeekNamedPipe(lectura, nullptr, 0, nullptr, &disponibles, nullptr) || disponibles == 0) {
                break;
            }
            DWORD leidos = 0;
            const DWORD pedir = std::min<DWORD>(sizeof(buffer) - 1, disponibles);
            if (!ReadFile(lectura, buffer, pedir, &leidos, nullptr) || leidos == 0) {
                break;
            }
            buffer[leidos] = '\0';
            salida += buffer;
        }
        WaitForSingleObject(pi.hProcess, 2000);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }

    if (si.hStdInput != INVALID_HANDLE_VALUE) {
        CloseHandle(si.hStdInput);
    }
    if (escritura != nullptr) {
        CloseHandle(escritura);
    }
    CloseHandle(lectura);
    return limpiar_secuencias(salida);
}

ResumenSistema resumen_sistema() {
    ResumenSistema resumen;
    const std::string salida = ejecutar_comando(
        "nvidia-smi --query-gpu=name,memory.used,memory.total,utilization.gpu --format=csv,noheader");
    std::istringstream flujo(salida);
    std::string linea;
    if (std::getline(flujo, linea) && !linea.empty()) {
        // formato: "NVIDIA GeForce RTX 3050 6GB Laptop GPU, 1234 MiB, 6144 MiB, 10 %"
        std::istringstream campos(linea);
        std::string gpu, usada, total, util;
        std::getline(campos, gpu, ',');
        std::getline(campos, usada, ',');
        std::getline(campos, total, ',');
        std::getline(campos, util, ',');
        resumen.gpu = gpu;
        try {
            resumen.vram_usada_mb = std::stoi(usada);
            resumen.vram_total_mb = std::stoi(total);
            resumen.util_pct = std::stoi(util);
        } catch (...) {
            // valores no numéricos: se dejan en cero
        }
    }

    std::error_code ec;
    const auto espacio = std::filesystem::space(rutas::raiz_ejecutable(), ec);
    if (!ec) {
        resumen.disco_libre_gb = espacio.available / (1024ull * 1024ull * 1024ull);
    }
    return resumen;
}

bool abrir_ruta(const std::filesystem::path& ruta) {
    const std::wstring ruta_w = ruta.wstring();
    const HINSTANCE resultado =
        ShellExecuteW(nullptr, L"open", ruta_w.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    return reinterpret_cast<std::intptr_t>(resultado) > 32;
}
