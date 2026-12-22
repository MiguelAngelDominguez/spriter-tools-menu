// Test headless de la UI: renderiza sin terminal y verifica el texto de dos vistas.
#include <rtxui/rtxui.hpp>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

#include "infra/configuracion.hpp"
#include "ui/app_component.hpp"

int main() {
    const auto temporal = std::filesystem::temp_directory_path() / "spriter_ui_test.json";
    {
        std::ofstream salida(temporal);
        salida << R"json({"servicios":[
          {"id":"ollama","nombre":"Ollama (LLM local)","tipo":"llm","puerto":11434,
           "health":"http://127.0.0.1:11434/api/tags","siempre_encendido":true},
          {"id":"sprites","nombre":"sprite-sheet-generator","tipo":"web",
           "ruta":"C:\\dev\\spriter-tools\\sprite-sheet-generator","comando":"node",
           "argumentos":["server.js"],"puerto":5173,"health":"http://127.0.0.1:5173/"}
        ]})json";
    }

    Configuracion configuracion(temporal);
    auto app = rtxui::Ref<AppComponent>::New(configuracion);

    int fallos = 0;
    const auto contiene = [&fallos](const std::string& texto, const std::string& aguja) {
        if (texto.find(aguja) == std::string::npos) {
            std::cout << "FALLO: no aparece '" << aguja << "'\n";
            ++fallos;
        } else {
            std::cout << "OK: aparece '" << aguja << "'\n";
        }
    };

    // Vista 1: Servicios (inicial).
    {
        rtxui::HeadlessScreen pantalla(app, 120, 40);
        const std::string texto = pantalla.Text();
        contiene(texto, "SPRITER TOOLS");
        contiene(texto, "Servicios");
        contiene(texto, "Logs");
        contiene(texto, "Sistema");
        contiene(texto, "Perfiles");
        contiene(texto, "Ayuda");
        contiene(texto, "Ollama");
        contiene(texto, "sprite-sheet-generator");
        contiene(texto, "5173");
        if (texto.find('\x1b') != std::string::npos) {
            std::cout << "FALLO: hay secuencias ESC en el render\n";
            ++fallos;
        } else {
            std::cout << "OK: sin secuencias ESC\n";
        }
        if (texto.find("â") != std::string::npos) {
            std::cout << "FALLO: hay mojibake en el render\n";
            ++fallos;
        } else {
            std::cout << "OK: sin mojibake\n";
        }
    }

    // Vista 2: Sistema.
    app->CambiarSeccion("sistema");
    {
        rtxui::HeadlessScreen pantalla(app, 120, 40);
        const std::string texto = pantalla.Text();
        contiene(texto, "VRAM");
        contiene(texto, "Puertos");
        contiene(texto, "escala");
    }

    std::filesystem::remove(temporal);
    return fallos == 0 ? 0 : 1;
}
