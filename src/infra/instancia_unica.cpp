#include "infra/instancia_unica.hpp"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

InstanciaUnica::InstanciaUnica() {
    handle_ = CreateMutexW(nullptr, TRUE, L"Global\\SpriterToolsMenu");
    // GetLastError debe leerse justo después de la creación.
    ya_existe_ = (handle_ != nullptr) && (GetLastError() == ERROR_ALREADY_EXISTS);
}

InstanciaUnica::~InstanciaUnica() {
    if (handle_ != nullptr) {
        CloseHandle(static_cast<HANDLE>(handle_));
    }
}
