#pragma once

// Garantiza una sola instancia del menú a la vez.
class InstanciaUnica {
public:
    InstanciaUnica();
    ~InstanciaUnica();

    InstanciaUnica(const InstanciaUnica&) = delete;
    InstanciaUnica& operator=(const InstanciaUnica&) = delete;

    bool ya_existe() const { return ya_existe_; }

private:
    void* handle_ = nullptr;
    bool ya_existe_ = false;
};
