#pragma once

#include <utility>

// Envoltorio RAII genérico: cierra el recurso en el destructor.
// Practica: templates, move semantics y eliminación de copia.
template <typename Handle, auto Cerrar>
class Recurso {
public:
    explicit Recurso(Handle handle = Handle{}) : handle_(handle) {}

    ~Recurso() {
        if (handle_ != Handle{}) {
            Cerrar(handle_);
        }
    }

    Recurso(const Recurso&) = delete;
    Recurso& operator=(const Recurso&) = delete;

    Recurso(Recurso&& otro) noexcept : handle_(std::exchange(otro.handle_, Handle{})) {}

    Recurso& operator=(Recurso&& otro) noexcept {
        if (this != &otro) {
            if (handle_ != Handle{}) {
                Cerrar(handle_);
            }
            handle_ = std::exchange(otro.handle_, Handle{});
        }
        return *this;
    }

    Handle get() const noexcept { return handle_; }
    explicit operator bool() const noexcept { return handle_ != Handle{}; }

private:
    Handle handle_;
};
