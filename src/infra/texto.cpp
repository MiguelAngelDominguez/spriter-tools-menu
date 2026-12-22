#include "infra/texto.hpp"

std::string limpiar_secuencias(const std::string& texto) {
    std::string salida;
    salida.reserve(texto.size());
    for (std::size_t i = 0; i < texto.size(); ++i) {
        const unsigned char actual = static_cast<unsigned char>(texto[i]);
        if (actual == 0x1b) {  // ESC: inicio de una secuencia
            std::size_t j = i + 1;
            if (j >= texto.size()) {
                break;
            }
            const char tipo = texto[j];
            if (tipo == '[') {  // CSI: ESC [ ... byte final (0x40-0x7e)
                ++j;
                while (j < texto.size()) {
                    const unsigned char c = static_cast<unsigned char>(texto[j]);
                    if (c >= 0x40 && c <= 0x7e) {
                        break;
                    }
                    ++j;
                }
                i = j;
                continue;
            }
            if (tipo == ']') {  // OSC: ESC ] ... BEL o ESC \
                ++j;
                while (j < texto.size() && texto[j] != '\a' && texto[j] != '\x1b') {
                    ++j;
                }
                if (j < texto.size() && texto[j] == '\x1b') {
                    ++j;
                }
                i = j;
                continue;
            }
            i = j;  // ESC seguido de un solo carácter
            continue;
        }
        if (actual < 0x20 && actual != '\n' && actual != '\t') {
            continue;  // otros caracteres de control
        }
        salida += texto[i];
    }
    return salida;
}
