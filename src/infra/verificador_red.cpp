#include "infra/verificador_red.hpp"

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <winhttp.h>

#include <string>

#include "infra/recurso.hpp"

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

// RAII sobre el handle de sesión/conexión/petición de WinHTTP.
using HandleWinHttp = Recurso<HINTERNET, WinHttpCloseHandle>;

}  // namespace

bool VerificadorRed::puerto_ocupado(int puerto) {
    WSADATA wsa{};
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        return false;
    }
    bool ocupado = false;
    SOCKET socket_cliente = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (socket_cliente != INVALID_SOCKET) {
        sockaddr_in destino{};
        destino.sin_family = AF_INET;
        destino.sin_port = htons(static_cast<u_short>(puerto));
        inet_pton(AF_INET, "127.0.0.1", &destino.sin_addr);
        ocupado = connect(socket_cliente, reinterpret_cast<sockaddr*>(&destino), sizeof(destino)) == 0;
        closesocket(socket_cliente);
    }
    WSACleanup();
    return ocupado;
}

bool VerificadorRed::responde(const std::string& url, int timeout_ms) {
    const std::wstring url_ancha = a_ancho(url);

    URL_COMPONENTS partes{};
    partes.dwStructSize = sizeof(partes);
    partes.dwSchemeLength = static_cast<DWORD>(-1);
    partes.dwHostNameLength = static_cast<DWORD>(-1);
    partes.dwUrlPathLength = static_cast<DWORD>(-1);
    partes.dwExtraInfoLength = static_cast<DWORD>(-1);
    if (!WinHttpCrackUrl(url_ancha.c_str(), 0, 0, &partes)) {
        return false;
    }

    const std::wstring host(partes.lpszHostName, partes.dwHostNameLength);
    std::wstring ruta(partes.lpszUrlPath, partes.dwUrlPathLength);
    if (partes.dwExtraInfoLength > 0 && partes.lpszExtraInfo != nullptr) {
        ruta.append(partes.lpszExtraInfo, partes.dwExtraInfoLength);
    }
    if (ruta.empty()) {
        ruta = L"/";
    }

    HandleWinHttp sesion(WinHttpOpen(L"SpriterMenu/1.0", WINHTTP_ACCESS_TYPE_NO_PROXY,
                                     WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
    if (!sesion) {
        return false;
    }
    WinHttpSetTimeouts(sesion.get(), timeout_ms, timeout_ms, timeout_ms, timeout_ms);

    HandleWinHttp conexion(WinHttpConnect(sesion.get(), host.c_str(), partes.nPort, 0));
    if (!conexion) {
        return false;
    }

    const DWORD banderas = partes.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0;
    HandleWinHttp peticion(WinHttpOpenRequest(conexion.get(), L"GET", ruta.c_str(), nullptr,
                                              WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, banderas));
    if (!peticion) {
        return false;
    }

    if (!WinHttpSendRequest(peticion.get(), WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                            WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(peticion.get(), nullptr)) {
        return false;
    }

    DWORD codigo = 0;
    DWORD tamano = sizeof(codigo);
    if (!WinHttpQueryHeaders(peticion.get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                             WINHTTP_HEADER_NAME_BY_INDEX, &codigo, &tamano, WINHTTP_NO_HEADER_INDEX)) {
        return false;
    }
    return codigo >= 200 && codigo < 400;
}
