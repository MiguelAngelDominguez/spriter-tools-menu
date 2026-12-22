#include "infra/lanzador_procesos.hpp"

#include <tlhelp32.h>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>

#include <cstdlib>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "infra/recurso.hpp"

namespace {

using HandleWin = Recurso<HANDLE, CloseHandle>;

std::wstring a_ancho(const std::string& texto) {
    if (texto.empty()) {
        return {};
    }
    const int tamano = MultiByteToWideChar(CP_UTF8, 0, texto.c_str(), static_cast<int>(texto.size()), nullptr, 0);
    std::wstring salida(static_cast<size_t>(tamano), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, texto.c_str(), static_cast<int>(texto.size()), salida.data(), tamano);
    return salida;
}

bool es_batch(const std::string& comando) {
    const std::string::size_type punto = comando.find_last_of('.');
    if (punto == std::string::npos) {
        return false;
    }
    std::string extension = comando.substr(punto);
    for (char& c : extension) {
        c = static_cast<char>(::tolower(static_cast<unsigned char>(c)));
    }
    return extension == ".bat" || extension == ".cmd";
}

std::filesystem::path normalizar(const std::filesystem::path& ruta) {
    std::error_code ec;
    auto canonica = std::filesystem::weakly_canonical(ruta, ec);
    if (ec) {
        return ruta.lexically_normal();
    }
    return canonica;
}

}  // namespace

ResultadoLanzamiento LanzadorProcesos::lanzar(const std::string& directorio,
                                              const std::string& comando,
                                              const std::vector<std::string>& argumentos,
                                              const std::string& ruta_log) {
    const std::wstring comando_w = a_ancho(comando);
    std::wstring linea;

    if (es_batch(comando)) {
        // cmd /c ""ruta\script.bat" args"  (el doble comillado es la forma correcta)
        linea = L"cmd.exe /c ";
        if (!argumentos.empty()) {
            linea += L"\"";
        }
        linea += L"\"" + comando_w + L"\"";
        for (const auto& argumento : argumentos) {
            linea += L" " + a_ancho(argumento);
        }
        if (!argumentos.empty()) {
            linea += L"\"";
        }
    } else {
        linea = comando_w;
        for (const auto& argumento : argumentos) {
            linea += L" " + a_ancho(argumento);
        }
    }

    std::error_code ec;
    std::filesystem::path base = directorio;
    if (!base.is_absolute()) {
        // SPRITER_HOME (opcional) resuelve las rutas relativas contra la
        // carpeta de proyectos en vez del directorio actual.
        if (const char* home = std::getenv("SPRITER_HOME"); home != nullptr && *home != '\0') {
            base = std::filesystem::path(home) / base;
        }
    }
    const std::filesystem::path cwd = std::filesystem::absolute(base, ec);
    if (ec) {
        return {0, "Ruta de trabajo inválida: " + directorio};
    }
    const std::wstring cwd_w = cwd.wstring();

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;

    // Redirección opcional de stdout/stderr al archivo de log.
    HandleWin archivo_log;
    if (!ruta_log.empty()) {
        const std::wstring log_w = a_ancho(ruta_log);
        SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};  // handle heredable
        archivo_log = HandleWin(CreateFileW(log_w.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ, &sa,
                                            OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr));
        if (archivo_log.get() != INVALID_HANDLE_VALUE) {
            si.dwFlags |= STARTF_USESTDHANDLES;
            si.hStdOutput = archivo_log.get();
            si.hStdError = archivo_log.get();
        }
    }
    const BOOL heredar = archivo_log.get() != INVALID_HANDLE_VALUE && !ruta_log.empty() ? TRUE : FALSE;

    PROCESS_INFORMATION pi{};
    std::wstring linea_mutable = linea;  // CreateProcessW modifica el buffer
    const BOOL ok = CreateProcessW(nullptr, linea_mutable.data(), nullptr, nullptr, heredar,
                                   CREATE_NO_WINDOW, nullptr, cwd_w.c_str(), &si, &pi);
    if (!ok) {
        return {0, "No se pudo iniciar el proceso (código " + std::to_string(GetLastError()) + ")"};
    }

    HandleWin hilo(pi.hThread);
    HandleWin proceso(pi.hProcess);
    return {pi.dwProcessId, {}};
}

std::vector<DWORD> LanzadorProcesos::hijos_de(DWORD pid) {
    std::vector<DWORD> hijos;
    const HandleWin snapshot(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
    if (snapshot.get() == INVALID_HANDLE_VALUE) {
        return hijos;
    }
    PROCESSENTRY32W entrada{};
    entrada.dwSize = sizeof(entrada);
    if (Process32FirstW(snapshot.get(), &entrada)) {
        do {
            if (entrada.th32ParentProcessID == pid) {
                hijos.push_back(entrada.th32ProcessID);
            }
        } while (Process32NextW(snapshot.get(), &entrada));
    }
    return hijos;
}

std::filesystem::path LanzadorProcesos::imagen_de(DWORD pid) {
    const HandleWin proceso(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid));
    if (!proceso) {
        return {};
    }
    wchar_t buffer[MAX_PATH]{};
    DWORD tamano = MAX_PATH;
    if (!QueryFullProcessImageNameW(proceso.get(), 0, buffer, &tamano)) {
        return {};
    }
    return std::filesystem::path(buffer);
}

bool LanzadorProcesos::proceso_coincide(DWORD pid, const std::filesystem::path& exe_esperado) {
    if (exe_esperado.empty()) {
        return true;
    }
    const auto imagen = imagen_de(pid);
    if (imagen.empty()) {
        return false;
    }
    return normalizar(imagen) == normalizar(exe_esperado);
}

bool LanzadorProcesos::matar_arbol(DWORD pid, const std::filesystem::path& exe_esperado) {
    if (pid == 0) {
        return true;
    }
    if (!proceso_coincide(pid, exe_esperado)) {
        return false;  // PID reciclado por otro proceso: no tocar
    }
    // Post-orden: primero los descendientes, después el padre.
    for (const DWORD hijo : hijos_de(pid)) {
        matar_arbol(hijo);
    }
    const HandleWin proceso(OpenProcess(PROCESS_TERMINATE, FALSE, pid));
    if (!proceso) {
        return false;
    }
    return TerminateProcess(proceso.get(), 1) != 0;
}

bool LanzadorProcesos::sigue_vivo(DWORD pid) {
    const HandleWin proceso(OpenProcess(SYNCHRONIZE, FALSE, pid));
    if (!proceso) {
        return false;
    }
    return WaitForSingleObject(proceso.get(), 0) == WAIT_TIMEOUT;
}

std::optional<DWORD> LanzadorProcesos::pid_por_puerto(int puerto) {
    DWORD tamano = 0;
    GetExtendedTcpTable(nullptr, &tamano, FALSE, AF_INET, TCP_TABLE_OWNER_PID_LISTENER, 0);
    if (tamano == 0) {
        return std::nullopt;
    }
    std::vector<unsigned char> buffer(tamano);
    auto* tabla = reinterpret_cast<MIB_TCPTABLE_OWNER_PID*>(buffer.data());
    if (GetExtendedTcpTable(tabla, &tamano, FALSE, AF_INET, TCP_TABLE_OWNER_PID_LISTENER, 0) != NO_ERROR) {
        return std::nullopt;
    }
    for (DWORD i = 0; i < tabla->dwNumEntries; ++i) {
        const auto& fila = tabla->table[i];
        const auto puerto_local = static_cast<unsigned short>(ntohs(static_cast<unsigned short>(fila.dwLocalPort)));
        if (puerto_local == puerto) {
            return fila.dwOwningPid;
        }
    }
    return std::nullopt;
}
