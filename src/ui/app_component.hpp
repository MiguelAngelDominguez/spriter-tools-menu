#pragma once

#include <rtxui/rtxui.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <numeric>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "infra/configuracion.hpp"
#include "infra/rutas.hpp"
#include "infra/sistema.hpp"
#include "infra/tarea_asincrona.hpp"
#include "infra/texto.hpp"
#include "infra/verificador_red.hpp"
#include "modelo/derivadas.hpp"
#include "modelo/gestor_servicios.hpp"
#include "modelo/perfiles.hpp"
#include "modelo/servicio.hpp"
// ---------- estructuras expuestas al template ----------

struct FilaServicio {
    std::string id;
    std::string numero;
    std::string nombre;
    std::string puerto;
    std::string marca;        // ● ○ ◌ ✖ (o * o x en modo ASCII)
    std::string estado;       // Encendido / Apagado / ...
    std::string clase_estado; // encendido | apagado | arrancando | error
    std::string mensaje;
    std::string barra;        // barra de texto mientras arranca
    bool arrancando = false;

    bool operator==(const FilaServicio&) const = default;
};

struct Toast {
    int id = 0;
    std::string clase;  // ok | aviso | error
    std::string icono;
    std::string titulo;
    std::string cuerpo;
};

struct Comando {
    std::string titulo;
    std::string accion;
};

struct PuertoEstado {
    std::string puerto;
    std::string marca;   // ● ocupado / ○ libre
    std::string clase;

    bool operator==(const PuertoEstado&) const = default;
};

class AppComponent : public rtxui::Component<AppComponent> {
public:
    // ---------- estado ----------
    std::vector<FilaServicio> filas;
    std::string filtro;
    bool solo_encendidos = false;
    int seleccion = 0;
    std::string mensaje = "Listo.";
    std::string seccion = "servicios";
    bool drawer_abierto = false;

    std::vector<std::string> ids_servicios;
    std::string servicio_log;
    std::string texto_log = "(elige un servicio y pulsa Ver log)";
    std::string comando_log;
    std::vector<PuertoEstado> puertos;

    std::vector<Toast> toasts;
    int ultimo_toast_ = 0;

    bool dialog_abierto = false;
    std::string dialog_titulo;
    std::string dialog_texto;
    std::string accion_pendiente;

    std::vector<Perfil> perfiles;
    std::string perfil_nombre;
    std::string perfil_elegido;
    bool perfil_sprites = false;
    bool perfil_a1111 = false;
    bool perfil_assetsmaker = false;
    bool perfil_comfy = false;

    std::string gpu_texto = "consultando...";
    std::string vram_texto = "";
    std::string disco_texto = "";
    int vram_pct = 0;
    double vram_usada_gb_ = 0.0;
    double vram_total_gb_ = 0.0;
    std::vector<int> historial_vram;
    int intervalo_ms = 1000;  // muestreo del sparkline (0.5-5 s)
    bool escala_fija = false; // true: eje 0-100%; false: autoajustable

    bool paleta_abierta = false;
    std::string consulta_paleta;
    std::vector<Comando> comandos;
    std::vector<Comando> comandos_filtrados;
    int paleta_seleccion = 0;

    std::string ayuda_md;

    explicit AppComponent(Configuracion configuracion) : gestor_(configuracion) {
        for (const auto& servicio : gestor_.servicios()) {
            ids_servicios.push_back(servicio->id());
        }
        if (!ids_servicios.empty()) {
            servicio_log = ids_servicios.front();
        }
        perfiles = AlmacenPerfiles::cargar();
        cargar_ayuda();
        comandos = {
            {"Ir a Servicios", "seccion:servicios"}, {"Ir a Logs", "seccion:logs"},
            {"Ir a Sistema", "seccion:sistema"},     {"Ir a Perfiles", "seccion:perfiles"},
            {"Ir a Ayuda", "seccion:ayuda"},         {"Arrancar seleccionado", "arrancar"},
            {"Apagar seleccionado", "apagar"},       {"Reiniciar seleccionado", "reiniciar"},
            {"Probar seleccionado", "probar"},       {"Actualizar estados", "actualizar"},
            {"Apagar todo", "apagar_todo"},          {"Actualizar repos", "repos"},
            {"Iniciar Ollama", "ollama"},            {"Abrir carpeta de logs", "carpeta_logs"},
            {"Abrir carpeta de config", "carpeta_config"}, {"Salir", "salir"},
        };

        Bind(filas, &AppComponent::CamposFila);
        Bind(filtro);
        Bind(solo_encendidos);
        Bind(seleccion);
        Bind(mensaje);
        Bind(seccion);
        Bind(drawer_abierto);
        Bind(ids_servicios);
        Bind(servicio_log);
        Bind(texto_log);
        Bind(comando_log);
        Bind(puertos, &AppComponent::CamposPuerto);
        Bind(toasts, &AppComponent::CamposToast);
        Bind(dialog_abierto);
        Bind(dialog_titulo);
        Bind(dialog_texto);
        Bind(perfiles, [](const Perfil& perfil, rtxui::FieldSink& out) {
            out("nombre", perfil.nombre);
            out("cantidad", std::to_string(perfil.servicios.size()) + " servicio(s)");
        });
        Bind(perfil_nombre);
        Bind(perfil_elegido);
        Bind(perfil_sprites);
        Bind(perfil_a1111);
        Bind(perfil_assetsmaker);
        Bind(perfil_comfy);
        Bind(nombre_clase);
        Bind(nombre_error);
        Bind(mostrar_error_perfil);
        Bind(gpu_texto);
        Bind(vram_texto);
        Bind(disco_texto);
        Bind(vram_pct);
        Bind(intervalo_ms);
        Bind(escala_fija);
        Bind(vram_sparkline);
        Bind(vram_estadisticas);
        Bind(consultando);
        Bind(DibujarVram);
        Bind(paleta_abierta);
        Bind(consulta_paleta);
        Bind(comandos_filtrados, [](const Comando& comando, rtxui::FieldSink& out) {
            out("titulo", comando.titulo);
            out("accion", comando.accion);
        });
        Bind(paleta_offset);
        Bind(ayuda_md);
        Bind(ollama_marca);
        Bind(ollama_clase);
        Bind(ollama_caido);
        Bind(motor_texto);
        Bind(seleccionado_nombre);
        Bind(seleccionado_detalle);
        Bind(seleccion_offset);
        Bind(clase_drawer);
        Bind(vram_detalle);
        Bind(en_servicios);
        Bind(en_logs);
        Bind(en_sistema);
        Bind(en_perfiles);
        Bind(en_ayuda);
        Bind(nav_servicios);
        Bind(nav_logs);
        Bind(nav_sistema);
        Bind(nav_perfiles);
        Bind(nav_ayuda);

        Bind(CambiarSeccion);
        Bind(Siguiente);
        Bind(Seleccionar);
        Bind(AbrirDrawer);
        Bind(CerrarDrawer);
        Bind(Arrancar);
        Bind(Apagar);
        Bind(Reiniciar);
        Bind(Probar);
        Bind(Actualizar);
        Bind(ActualizarSistema);
        Bind(ActualizarDatosSistema);
        Bind(VerLog);
        Bind(AbrirCarpeta);
        Bind(AbrirLogs);
        Bind(AbrirConfig);
        Bind(PedirApagarTodo);
        Bind(PedirSalir);
        Bind(Confirmar);
        Bind(Cancelar);
        Bind(IniciarOllama);
        Bind(GuardarPerfil);
        Bind(AplicarPerfil);
        Bind(ElegirPerfil);
        Bind(ActualizarRepos);
        Bind(AbrirPaleta);
        Bind(CerrarPaleta);
        Bind(EjecutarComando);
        Bind(CerrarToast);

        gestor_.refrescar_todos();
        actualizar_filas();
        actualizar_sistema();
        comandos_filtrados = comandos;
        EnableHotReload();  // recarga el template al editar app_component.hpp
    }

    virtual ~AppComponent() { vivo_->store(false); }

    // ---------- valores derivados para el template ----------
    std::string ollama_marca() const { return esta_ollama() ? "🟢" : "⚪"; }
    std::string ollama_clase() const { return esta_ollama() ? "pill ok" : "pill warn"; }
    bool ollama_caido() const { return !esta_ollama(); }
    std::string motor_texto() const {
        const std::string motor = gestor_.motor_encendido();
        return motor.empty() ? "ninguno" : motor;
    }
    std::string seleccionado_nombre() const {
        const FilaServicio* fila = fila_seleccionada();
        return fila != nullptr ? fila->nombre : "(ninguno)";
    }
    std::string seleccionado_detalle() const {
        const FilaServicio* fila = fila_seleccionada();
        return fila != nullptr ? fila->estado + " · " + fila->mensaje : "Selecciona un servicio";
    }
    std::string seleccion_offset() const { return std::to_string(seleccion); }
    std::string paleta_offset() const { return std::to_string(paleta_seleccion); }
    std::string clase_drawer() const { return drawer_abierto ? "drawer abierto" : "drawer"; }

    // Leyenda de la barra de VRAM: ocupado vs libre.
    std::string vram_detalle() const {
        char buffer[96];
        std::snprintf(buffer, sizeof(buffer), "ocupado █ %.1f GB   libre ░ %.1f GB",
                      vram_usada_gb_, std::max(0.0, vram_total_gb_ - vram_usada_gb_));
        return buffer;
    }

    bool en_servicios() const { return seccion == "servicios"; }
    bool en_logs() const { return seccion == "logs"; }
    bool en_sistema() const { return seccion == "sistema"; }
    bool en_perfiles() const { return seccion == "perfiles"; }
    bool en_ayuda() const { return seccion == "ayuda"; }
    std::string nav_servicios() const { return nav("servicios"); }
    std::string nav_logs() const { return nav("logs"); }
    std::string nav_sistema() const { return nav("sistema"); }
    std::string nav_perfiles() const { return nav("perfiles"); }
    std::string nav_ayuda() const { return nav("ayuda"); }

    // Validación del nombre de perfil.
    bool nombre_invalido() const { return perfil_nombre.empty() || existe_perfil(perfil_nombre); }
    bool mostrar_error_perfil() const { return intento_guardar_perfil_ && nombre_invalido(); }
    std::string nombre_clase() const { return nombre_invalido() ? "invalido" : ""; }
    std::string nombre_error() const {
        if (perfil_nombre.empty()) {
            return "El nombre no puede estar vacío.";
        }
        return existe_perfil(perfil_nombre) ? "Ya existe un perfil con ese nombre." : "";
    }

    // ---------- acciones ----------
    void CambiarSeccion(const std::string& nueva) {
        seccion = nueva;
        if (seccion == "sistema") {
            RefrescarAsync(false, true);  // datos iniciales en segundo plano
            ProgramarMuestreo();          // sparkline animado
        }
    }
    void Siguiente() {
        if (!filas.empty()) {
            seleccion = (seleccion + 1) % static_cast<int>(filas.size());
        }
    }
    void Seleccionar(int indice) {
        if (indice >= 0 && indice < static_cast<int>(filas.size())) {
            seleccion = indice;
        }
    }
    void AbrirDrawer() { drawer_abierto = true; }
    void CerrarDrawer() { drawer_abierto = false; }
    void Arrancar() {
        const FilaServicio* fila = fila_seleccionada();
        if (fila == nullptr) {
            return;
        }
        const std::string id = fila->id;
        const std::string nombre = fila->nombre;
        std::string error;
        const bool ok = gestor_.arrancar(id, error);
        mensaje = ok ? "Arrancando «" + nombre + "»..." : "No se pudo arrancar: " + error;
        avisar(ok, ok ? "Arrancando" : "Error al arrancar", ok ? nombre : error);
        actualizar_filas();
        if (ok) {
            ProgramarRefresco();
        }
    }
    void Apagar() {
        const FilaServicio* fila = fila_seleccionada();
        if (fila == nullptr) {
            return;
        }
        const std::string id = fila->id;
        const std::string nombre = fila->nombre;
        std::string error;
        const bool ok = gestor_.apagar(id, error);
        mensaje = ok ? "«" + nombre + "» apagado." : "No se pudo apagar: " + error;
        avisar(ok, ok ? "Apagado" : "Error al apagar", ok ? nombre : error);
        actualizar_filas();
    }
    void Reiniciar() {
        const FilaServicio* fila = fila_seleccionada();
        if (fila == nullptr) {
            return;
        }
        const std::string id = fila->id;
        const std::string nombre = fila->nombre;
        const Servicio* servicio = gestor_.buscar(id);
        const int puerto = servicio != nullptr ? servicio->puerto() : 0;
        std::string error;
        if (!gestor_.apagar(id, error)) {
            mensaje = "No se pudo reiniciar: " + error;
            avisar(false, "Error al reiniciar", error);
            return;
        }
        mensaje = "Reiniciando «" + nombre + "»...";
        avisar(true, "Reiniciando", nombre);
        actualizar_filas();
        lanzar_asincrono(
            vivo_,
            [puerto] {
                // Espera (máx. 30 s) a que el puerto quede libre, sin bloquear la UI.
                for (int i = 0; i < 120; ++i) {
                    if (puerto <= 0 || !VerificadorRed::puerto_ocupado(puerto)) {
                        return true;
                    }
                    std::this_thread::sleep_for(std::chrono::milliseconds(250));
                }
                return false;
            },
            [this, id, nombre](bool libre) {
                std::string error;
                const bool ok = libre && gestor_.arrancar(id, error);
                mensaje = ok ? "Reinicio completado: " + nombre
                             : "No se pudo reiniciar: " + (libre ? error : "el puerto no se liberó");
                avisar(ok, ok ? "Reiniciado" : "Error al reiniciar", ok ? nombre : mensaje);
                actualizar_filas();
            });
    }
    void Probar() {
        const FilaServicio* fila = fila_seleccionada();
        if (fila == nullptr) {
            return;
        }
        std::string resultado;
        const bool ok = gestor_.probar(fila->id, resultado);
        mensaje = resultado;
        avisar(ok, ok ? "Prueba OK" : "Prueba fallida", resultado);
    }
    void Actualizar() {
        mensaje = "Actualizando estados...";
        RefrescarAsync(true, false);
    }

    void ActualizarSistema() {
        mensaje = "Actualizando sistema...";
        RefrescarAsync(true, true);
    }

    void ActualizarDatosSistema() {
        mensaje = "Consultando el sistema...";
        MuestrearVram();  // asíncrono: la UI sigue respondiendo
    }
    void VerLog() {
        if (Servicio* servicio = gestor_.buscar(servicio_log)) {
            texto_log = servicio->leer_log(300);
            std::string linea = servicio->config().ruta;
            if (!linea.empty()) {
                linea += "\\";
            }
            linea += servicio->config().comando;
            for (const auto& argumento : servicio->config().argumentos) {
                linea += " " + argumento;
            }
            comando_log = linea;
            mensaje = "Log cargado: " + servicio->nombre();
        }
    }
    void AbrirCarpeta() {
        if (const FilaServicio* fila = fila_seleccionada()) {
            std::string resultado;
            mensaje = gestor_.abrir_carpeta(fila->id, resultado) ? "Carpeta abierta: " + fila->nombre : resultado;
        }
    }
    void AbrirLogs() {
        std::string resultado;
        gestor_.abrir_carpeta("__logs__", resultado);
        mensaje = "Abriendo logs...";
    }
    void AbrirConfig() {
        std::string resultado;
        gestor_.abrir_carpeta("__config__", resultado);
        mensaje = "Abriendo configuración...";
    }
    void ActualizarRepos() {
        empujar_toast("aviso", "🔄", "Actualizando repos", "git pull --ff-only en segundo plano");
        mensaje = "Actualizando repos...";
        lanzar_asincrono(
            vivo_,
            [this] { return gestor_.actualizar_repos(); },
            [this](std::string salida) {
                mensaje = salida;
                empujar_toast("ok", "✅", "Repos actualizados", "Revisa el mensaje de abajo");
            });
    }
    void IniciarOllama() {
        auto* llm = dynamic_cast<LlmService*>(gestor_.buscar("ollama"));
        if (llm != nullptr) {
            llm->iniciar_ollama();
            mensaje = "Iniciando Ollama...";
        }
    }

    void avisar(bool ok, const std::string& titulo, const std::string& cuerpo) {
        empujar_toast(ok ? "ok" : "error", ok ? "✓" : "✕", titulo, cuerpo);
    }

    void GuardarPerfil() {
        intento_guardar_perfil_ = true;
        if (nombre_invalido()) {
            mensaje = "Revisa el nombre del perfil.";
            return;
        }
        Perfil nuevo{perfil_nombre, {}};
        if (perfil_sprites) {
            nuevo.servicios.push_back("sprites");
        }
        if (perfil_a1111) {
            nuevo.servicios.push_back("a1111");
        }
        if (perfil_assetsmaker) {
            nuevo.servicios.push_back("assetsmaker");
        }
        if (perfil_comfy) {
            nuevo.servicios.push_back("comfy_pixel");
        }
        perfiles.push_back(std::move(nuevo));
        AlmacenPerfiles::guardar(perfiles);
        avisar(true, "Perfil guardado", perfil_nombre);
        mensaje = "Perfil guardado.";
        perfil_nombre.clear();
        perfil_sprites = perfil_a1111 = perfil_assetsmaker = perfil_comfy = false;
    }
    void ElegirPerfil() {
        for (const auto& perfil : perfiles) {
            if (perfil.nombre == perfil_elegido) {
                mensaje = "Perfil seleccionado: " + perfil.nombre;
                return;
            }
        }
    }
    void AplicarPerfil() {
        const Perfil* perfil = nullptr;
        for (const auto& item : perfiles) {
            if (item.nombre == perfil_elegido) {
                perfil = &item;
                break;
            }
        }
        if (perfil == nullptr) {
            mensaje = "Elige un perfil primero.";
            return;
        }
        for (const auto& servicio : gestor_.servicios()) {
            const bool en_perfil =
                std::find(perfil->servicios.begin(), perfil->servicios.end(), servicio->id()) != perfil->servicios.end();
            if (en_perfil) {
                std::string error;
                gestor_.arrancar(servicio->id(), error);
            } else if (servicio->estado() == EstadoServicio::Encendido && !servicio->siempre_encendido()) {
                std::string error;
                gestor_.apagar(servicio->id(), error);
            }
        }
        actualizar_filas();
        mensaje = "Perfil aplicado: " + perfil->nombre;
    }

    void Empujar(const std::string& clase, const std::string& titulo, const std::string& cuerpo) {
        empujar_toast(clase, clase == "ok" ? "✓" : clase == "aviso" ? "!" : "✕", titulo, cuerpo);
    }
    void CerrarToast(const std::string& id_texto) {
        const int id = std::atoi(id_texto.c_str());
        toasts.erase(std::remove_if(toasts.begin(), toasts.end(),
                                    [id](const Toast& toast) { return toast.id == id; }),
                     toasts.end());
    }

    // ---------- diálogo de confirmación ----------
    void PedirApagarTodo() {
        dialog_titulo = "¿Apagar todo?";
        dialog_texto = "Se detendrán todos los servicios y se liberará la VRAM.";
        accion_pendiente = "apagar_todo";
        dialog_abierto = true;
    }
    void PedirSalir() {
        if (gestor_.motor_encendido().empty()) {
            Salir();
            return;
        }
        dialog_titulo = "¿Salir con servicios encendidos?";
        dialog_texto = "Hay un motor encendido. Al salir quedará corriendo (podrás apagarlo luego desde el menú).";
        accion_pendiente = "salir";
        dialog_abierto = true;
    }
    void Confirmar() {
        dialog_abierto = false;
        if (accion_pendiente == "apagar_todo") {
            const int apagados = gestor_.apagar_todo();
            mensaje = "Apagados: " + std::to_string(apagados) + " servicio(s).";
            avisar(true, "Apagado", std::to_string(apagados) + " servicio(s) detenido(s)");
            actualizar_filas();
        } else if (accion_pendiente == "salir") {
            Salir();
        }
        accion_pendiente.clear();
    }
    void Cancelar() {
        dialog_abierto = false;
        accion_pendiente.clear();
        mensaje = "Cancelado.";
    }
    void Salir() {
        montado_ = false;
        if (pantalla != nullptr) {
            pantalla->Exit();
        }
    }

    // ---------- paleta de comandos ----------
    void AbrirPaleta() {
        paleta_abierta = true;
        consulta_paleta.clear();
        paleta_seleccion = 0;
        comandos_filtrados = comandos;
    }
    void CerrarPaleta() { paleta_abierta = false; }
    void EjecutarComando(int indice) {
        if (indice < 0 || indice >= static_cast<int>(comandos_filtrados.size())) {
            return;
        }
        const std::string accion = comandos_filtrados[static_cast<size_t>(indice)].accion;
        paleta_abierta = false;
        if (accion.rfind("seccion:", 0) == 0) {
            seccion = accion.substr(8);
        } else if (accion == "arrancar") {
            Arrancar();
        } else if (accion == "apagar") {
            Apagar();
        } else if (accion == "reiniciar") {
            Reiniciar();
        } else if (accion == "probar") {
            Probar();
        } else if (accion == "actualizar") {
            Actualizar();
        } else if (accion == "apagar_todo") {
            PedirApagarTodo();
        } else if (accion == "repos") {
            ActualizarRepos();
        } else if (accion == "ollama") {
            IniciarOllama();
        } else if (accion == "carpeta_logs") {
            AbrirLogs();
        } else if (accion == "carpeta_config") {
            AbrirConfig();
        } else if (accion == "salir") {
            PedirSalir();
        }
    }

    // ---------- dibujo del canvas de VRAM ----------
    std::string etiqueta_escala() const {
        return "escala " + std::to_string(escala_min_) + "–" + std::to_string(escala_max_) + "% " +
               (escala_fija ? "(fija)" : "(auto)");
    }

    int nivel_de(int valor) const {
        const int rango = std::max(1, escala_max_ - escala_min_);
        return std::clamp((valor - escala_min_) * 8 / rango, 0, 7);
    }

    // ---------- sparkline de VRAM ----------
    std::string vram_sparkline() const {
        static const char* niveles[] = {"▁", "▂", "▃", "▄", "▅", "▆", "▇", "█"};
        std::string texto;
        for (const int valor : historial_vram) {
            texto += niveles[nivel_de(valor)];
        }
        return texto.empty() ? "(esperando muestras...)" : texto;
    }

    std::string vram_estadisticas() const {
        if (historial_vram.empty()) {
            return "sin muestras · " + etiqueta_escala();
        }
        const int maximo = *std::max_element(historial_vram.begin(), historial_vram.end());
        const int suma = std::accumulate(historial_vram.begin(), historial_vram.end(), 0);
        const int promedio = suma / static_cast<int>(historial_vram.size());
        return "actual " + std::to_string(vram_pct) + "% · máx " + std::to_string(maximo) +
               "% · prom " + std::to_string(promedio) + "% · " +
               std::to_string(historial_vram.size()) + " muestras · " + etiqueta_escala();
    }

    // Ajusta la escala visible al rango observado, con histéresis.
    void actualizar_escala() {
        if (escala_fija || historial_vram.empty()) {
            if (escala_fija) {
                escala_min_ = 0;
                escala_max_ = 100;
            }
            return;
        }
        const int maximo = *std::max_element(historial_vram.begin(), historial_vram.end());
        const int minimo = *std::min_element(historial_vram.begin(), historial_vram.end());
        int techo = std::min(100, ((maximo + 9) / 10) * 10);
        int piso = std::max(0, (minimo / 10) * 10);
        if (techo - piso < 20) {  // rango mínimo: no amplificar el ruido
            techo = std::min(100, piso + 20);
            if (techo - piso < 20) {
                piso = std::max(0, techo - 20);
            }
        }
        if (techo > escala_max_ || maximo < escala_max_ - 15) {
            escala_max_ = techo;  // sube al instante; baja solo si se alejó
        }
        if (piso < escala_min_ || minimo > escala_min_ + 15) {
            escala_min_ = piso;
        }
    }

    // Gráfico braille: grid con eje Y, curva del historial y marcador actual.
    void DibujarVram(rtxui::Canvas& lienzo) {
        const int ancho_px = lienzo.pixel_width();
        const int alto_px = lienzo.pixel_height();
        const int ancho_celdas = lienzo.width();
        const int alto_celdas = lienzo.height();
        if (ancho_px <= 0 || alto_px <= 0 || alto_celdas <= 1) {
            return;
        }

        const int margen_celdas = std::min(6, std::max(0, ancho_celdas - 10));
        const int margen = margen_celdas * 2;           // braille: 2 puntos por celda de ancho
        const int alto_util = std::max(4, alto_px - 4);  // deja la última fila para el texto
        const int rango = std::max(1, escala_max_ - escala_min_);
        const int ancho_util = std::max(1, ancho_px - margen - 1);

        const auto y_de = [&](int valor) {
            const int acotado = std::clamp(valor, escala_min_, escala_max_);
            return (alto_util - 1) - ((acotado - escala_min_) * (alto_util - 1) / rango);
        };

        // Etiquetas del eje y líneas guía.
        const int niveles_eje[] = {escala_max_, (escala_max_ + escala_min_) / 2, escala_min_};
        for (const int valor : niveles_eje) {
            const int y = y_de(valor);
            const int fila = y / 4;
            char etiqueta[8];
            std::snprintf(etiqueta, sizeof(etiqueta), "%3d%%", valor);
            if (fila >= 0 && fila < alto_celdas - 1) {
                lienzo.Text(0, fila, etiqueta);
            }
            lienzo.Line(margen, y, ancho_px - 1, y, rtxui::Color::RGBA(70, 74, 82, 255));
        }

        // Curva del historial.
        const int total = static_cast<int>(historial_vram.size());
        const int capacidad = std::max(2, ancho_util + 1);
        const int inicio = std::max(0, total - capacidad);
        const int muestras = total - inicio;
        int anterior_x = -1;
        int anterior_y = -1;
        for (int i = inicio; i < total; ++i) {
            const int x = margen + (muestras <= 1 ? 0 : (i - inicio) * (ancho_util - 1) / (muestras - 1));
            const int y = y_de(historial_vram[static_cast<size_t>(i)]);
            if (anterior_x >= 0) {
                lienzo.Line(anterior_x, anterior_y, x, y, rtxui::Color::RGBA(88, 166, 255, 255));
            }
            anterior_x = x;
            anterior_y = y;
        }
        // Marcador del valor actual.
        if (anterior_x >= 0) {
            lienzo.Line(anterior_x, alto_util - 1, anterior_x, anterior_y, rtxui::Color::RGBA(63, 185, 80, 255));
        }

        // Pie con las métricas.
        const int maximo = historial_vram.empty()
                               ? 0
                               : *std::max_element(historial_vram.begin(), historial_vram.end());
        const int suma = std::accumulate(historial_vram.begin(), historial_vram.end(), 0);
        const int promedio = historial_vram.empty() ? 0 : suma / static_cast<int>(historial_vram.size());
        char pie[160];
        std::snprintf(pie, sizeof(pie), "actual %d%% · máx %d%% · prom %d%% · %s · %d muestras",
                      vram_pct, maximo, promedio, etiqueta_escala().c_str(),
                      static_cast<int>(historial_vram.size()));
        lienzo.Text(0, alto_celdas - 1, pie);
    }

    // Muestreo periódico solo mientras la sección Sistema está visible.
    void ProgramarMuestreo() {
        if (!montado_ || muestreo_programado_) {
            return;
        }
        muestreo_programado_ = true;
        rtxui::PostDelayedTask(
            [self = rtxui::Ref<AppComponent>(this)] {
                self->muestreo_programado_ = false;
                if (!self->montado_ || !self->en_sistema()) {
                    return;
                }
                self->MuestrearVram();
                self->ProgramarMuestreo();
            },
            std::chrono::milliseconds(intervalo_ms));
    }

    void MuestrearVram() {
        if (consulta_sistema_en_curso_.exchange(true)) {
            return;
        }
        lanzar_asincrono(
            vivo_,
            [this] { return gestor_.resumen_sistema(); },
            [this](ResumenSistema resumen) {
                consulta_sistema_en_curso_ = false;
                aplicar_resumen(resumen);
            });
    }

    // ---------- refresco automático ----------
    // Refresca estados sin bloquear la UI. El hilo solo hace las consultas
    // (trabajo pesado) y devuelve el resultado; el estado se aplica en el hilo
    // de la interfaz mediante PostTask.
    bool consultando() const { return actualizacion_en_curso_; }

    void RefrescarAsync(bool notificar = true, bool incluir_sistema = false) {
        if (actualizacion_en_curso_) {
            return;
        }
        actualizacion_en_curso_ = true;
        if (notificar) {
            mensaje = "Actualizando estados...";
            empujar_toast("aviso", "🔄", "Actualizando",
                          incluir_sistema ? "Consultando estados y sistema..." : "Consultando estados de los servicios...");
        }
        lanzar_asincrono(
            vivo_,
            [this, incluir_sistema] {
                ResultadoRefresco resultado;
                resultado.incluye_sistema = incluir_sistema;
                for (const auto& servicio : gestor_.servicios()) {
                    resultado.estados.emplace_back(servicio->id(), servicio->saludable());
                }
                if (incluir_sistema && !consulta_sistema_en_curso_.exchange(true)) {
                    resultado.consulto_sistema = true;
                    resultado.resumen = gestor_.resumen_sistema();  // nvidia-smi con timeout
                    for (const auto& servicio : gestor_.servicios()) {
                        if (servicio->puerto() > 0) {
                            resultado.puertos.emplace_back(
                                std::to_string(servicio->puerto()),
                                VerificadorRed::puerto_ocupado(servicio->puerto()));
                        }
                    }
                }
                return resultado;
            },
            [this, notificar](ResultadoRefresco resultado) {
                int sin_respuesta = 0;
                for (const auto& [id, ok] : resultado.estados) {
                    if (Servicio* servicio = gestor_.buscar(id)) {
                        const EstadoServicio antes = servicio->estado();
                        const bool estaba_activo = antes == EstadoServicio::Encendido ||
                                                   antes == EstadoServicio::Arrancando;
                        servicio->marcar_salud(ok);
                        if (!ok && estaba_activo) {
                            ++sin_respuesta;
                        }
                    }
                }
                actualizar_filas();
                if (resultado.consulto_sistema) {
                    consulta_sistema_en_curso_ = false;
                    aplicar_resumen(resultado.resumen);
                    puertos.clear();
                    for (const auto& [numero, ocupado] : resultado.puertos) {
                        puertos.push_back({numero, ocupado ? "●" : "○",
                                           ocupado ? "puerto-ocupado" : "puerto-libre"});
                    }
                }
                actualizacion_en_curso_ = false;
                if (!notificar) {
                    return;
                }
                if (sin_respuesta == 0) {
                    mensaje = "Estados actualizados.";
                    empujar_toast("ok", "✅", "Actualizado", "Estados consultados correctamente.");
                } else {
                    mensaje = "Estados actualizados: " + std::to_string(sin_respuesta) + " servicio(s) sin respuesta.";
                    empujar_toast("aviso", "⚠️", "Actualizado con avisos",
                                  std::to_string(sin_respuesta) + " servicio(s) activos sin respuesta.");
                }
            });
    }

    void ProgramarRefresco() {
        if (!montado_ || refresco_programado_) {
            return;
        }
        refresco_programado_ = true;
        rtxui::PostDelayedTask(
            [self = rtxui::Ref<AppComponent>(this)] {
                self->refresco_programado_ = false;
                if (!self->montado_) {
                    return;
                }
                self->RefrescarAsync(false);  // refresco automático silencioso
                self->ProgramarRefresco();
            },
            std::chrono::seconds(3));
    }

    // ---------- ciclo de vida ----------
    bool Digest() override {
        if (escala_fija != ultima_escala_fija_) {
            ultima_escala_fija_ = escala_fija;
            actualizar_escala();
        }
        // Sanea el filtro y el mensaje: la terminal puede inyectar secuencias de escape como texto.
        const std::string filtro_limpio = limpiar_secuencias(filtro);
        if (filtro_limpio != filtro) {
            filtro = filtro_limpio;
        }
        const std::string mensaje_limpio = limpiar_secuencias(mensaje);
        if (mensaje_limpio != mensaje) {
            mensaje = mensaje_limpio;
        }
        if (filtro != ultimo_filtro_ || solo_encendidos != ultimo_solo_) {
            ultimo_filtro_ = filtro;
            ultimo_solo_ = solo_encendidos;
            actualizar_filas();
        }
        if (consulta_paleta != ultima_consulta_) {
            ultima_consulta_ = consulta_paleta;
            filtrar_comandos();
        }
        if (servicio_log != ultimo_log_) {
            ultimo_log_ = servicio_log;
            VerLog();
        }
        return rtxui::Component<AppComponent>::Digest();
    }

    bool OnEvent(rtxui::Event evento) override {
        if (evento == rtxui::Event::CtrlK()) {
            paleta_abierta ? CerrarPaleta() : AbrirPaleta();
            return true;
        }
        if (evento == rtxui::Event::Escape()) {
            if (paleta_abierta) {
                CerrarPaleta();
                return true;
            }
            if (dialog_abierto) {
                Cancelar();
                return true;
            }
            PedirSalir();
            return true;
        }
        if (paleta_abierta) {
            const int total = static_cast<int>(comandos_filtrados.size());
            if (evento == rtxui::Event::ArrowDown()) {
                if (total > 0) {
                    paleta_seleccion = (paleta_seleccion + 1) % total;
                }
                return true;
            }
            if (evento == rtxui::Event::ArrowUp()) {
                if (total > 0) {
                    paleta_seleccion = (paleta_seleccion - 1 + total) % total;
                }
                return true;
            }
            if (evento == rtxui::Event::Return()) {
                EjecutarComando(paleta_seleccion);
                return true;
            }
        }
        if (auto tecla = evento.get_if<rtxui::Event::Keyboard>()) {
            if (tecla->modifier().alt()) {
                const std::uint32_t codigo = tecla->codepoint();
                if (codigo == U'1') { CambiarSeccion("servicios"); return true; }
                if (codigo == U'2') { CambiarSeccion("logs"); return true; }
                if (codigo == U'3') { CambiarSeccion("sistema"); return true; }
                if (codigo == U'4') { CambiarSeccion("perfiles"); return true; }
                if (codigo == U'5') { CambiarSeccion("ayuda"); return true; }
            }
            if (tecla->special() == rtxui::Event::Keyboard::F5) {
                Actualizar();
                return true;
            }
            if (tecla->special() == rtxui::Event::Keyboard::F8) {
                PedirApagarTodo();
                return true;
            }
        }
        return rtxui::Component<AppComponent>::OnEvent(evento);
    }

    // La pantalla se conecta después de crearla en main().
    rtxui::Screen* pantalla = nullptr;

    std::string_view view = R"html(
      <div class="app">
        <header class="topbar">
          <div class="brand">🎮 SPRITER TOOLS</div>
          <div class="globals">
            <span class="{ollama_clase}">Ollama {ollama_marca}</span>
            <button if="{ollama_caido}" onclick="IniciarOllama" class="mini">Iniciar Ollama</button>
            <span class="pill">Motor: {motor_texto}</span>
          </div>
        </header>

        <div class="cuerpo">
          <nav class="sidebar">
            <div class="{nav_servicios}" onclick="CambiarSeccion(servicios)"><span>📋</span><span class="nav-label">Servicios</span></div>
            <div class="{nav_logs}" onclick="CambiarSeccion(logs)"><span>📄</span><span class="nav-label">Logs</span></div>
            <div class="{nav_sistema}" onclick="CambiarSeccion(sistema)"><span>⚙️</span><span class="nav-label">Sistema</span></div>
            <div class="{nav_perfiles}" onclick="CambiarSeccion(perfiles)"><span>🎨</span><span class="nav-label">Perfiles</span></div>
            <div class="{nav_ayuda}" onclick="CambiarSeccion(ayuda)"><span>❓</span><span class="nav-label">Ayuda</span></div>
          </nav>

          <main class="main">
            <if condition="{en_servicios}">
              <div class="pane pane-servicios">
                <div class="toolbar">
                  <input value="{filtro}" placeholder="Filtrar servicios..." />
                  <checkbox checked="{solo_encendidos}">Solo encendidos</checkbox>
                </div>

                <div class="servicios-fila">
                  <div class="tabla-col">
                    <div class="tabla-wrap">
                      <div class="cursor" style="translate: 0 {seleccion_offset};"></div>
                      <div class="tabla">
                        <div class="thead">
                          <span class="c-num">#</span><span class="c-nombre">Servicio</span><span class="c-puerto">Puerto</span><span class="c-estado">Estado</span><span class="c-msj">Mensaje</span>
                        </div>
                        <for each="{filas}" as="f" key="{f.id}">
                          <div class="fila {f.clase_estado}" onclick="Seleccionar({$index})">
                            <span class="c-num">{f.numero}</span><span class="c-nombre">{f.nombre}</span><span class="c-puerto">{f.puerto}</span><span class="c-estado">{f.marca} {f.estado} {f.barra}</span><span class="c-msj">{f.mensaje}</span>
                          </div>
                        </for>
                      </div>
                    </div>

                    <div class="acciones">
                      <button onclick="Siguiente">➡️ Siguiente</button>
                      <button onclick="AbrirDrawer">🔍 Ver detalle</button>
                      <button onclick="Actualizar">🔄 Actualizar</button>
                      <button class="peligro" onclick="PedirApagarTodo">🗑️ Apagar todo</button>
                    </div>
                  </div>

                  <div class="drawer" if="{drawer_abierto}">
                    <div class="drawer-head">
                      <span class="drawer-titulo">{seleccionado_nombre}</span>
                      <span class="cerrar" onclick="CerrarDrawer">✕</span>
                    </div>
                    <div class="drawer-cuerpo">{seleccionado_detalle}</div>
                    <div class="drawer-acciones">
                      <button onclick="Arrancar">▶️ Arrancar</button>
                      <button onclick="Apagar">⏹️ Apagar</button>
                      <button onclick="Reiniciar">🔁 Reiniciar</button>
                      <button onclick="Probar">🧪 Probar</button>
                      <button onclick="AbrirCarpeta">📂 Carpeta</button>
                      <button onclick="CerrarDrawer">✕ Cerrar</button>
                    </div>
                  </div>
                </div>
              </div>
            </if>

            <elif condition="{en_logs}">
              <div class="pane">
                <div class="toolbar">
                  <span>Servicio:</span>
                  <select value="{servicio_log}">
                    <for each="{ids_servicios}" as="s"><option value="{s}">{s}</option></for>
                  </select>
                  <button onclick="VerLog">Ver log</button>
                  <button onclick="AbrirLogs">Abrir carpeta de logs</button>
                </div>
                <textarea readonly="true" class="log" value="{texto_log}" linenumbers="absolute" />
                <details>
                  <summary>Comando de arranque</summary>
                  <div class="muted">{comando_log}</div>
                </details>
              </div>
            </elif>

            <elif condition="{en_sistema}">
              <div class="pane">
                <div class="seccion-titulo">Sistema</div>
                <div class="grid-dos">
                  <div class="tarjeta"><span class="tarjeta-titulo">GPU</span><div>{gpu_texto}</div></div>
                  <div class="tarjeta">
                    <span class="tarjeta-titulo">VRAM</span>
                    <div>{vram_texto} <if condition="{consultando}"><span class="muted">⟳ consultando...</span></if></div>
                    <progress value="{vram_pct}" max="100" width="28" />
                    <div class="vram-leyenda">{vram_detalle}</div>
                    <div class="sparkline">{vram_sparkline}</div>
                    <div class="vram-leyenda">{vram_estadisticas}</div>
                    <checkbox checked="{escala_fija}">Escala fija 0-100%</checkbox>
                    <div class="muestreo">
                      <span class="muted">Muestreo:</span>
                      <slider value="{intervalo_ms}" min="500" max="5000" step="500" width="24" />
                      <span class="muted">{intervalo_ms} ms</span>
                    </div>
                  </div>
                  <div class="tarjeta">
                    <span class="tarjeta-titulo">Puertos</span>
                    <div class="puertos">
                      <for each="{puertos}" as="p"><span class="{p.clase}">{p.puerto} {p.marca}</span></for>
                    </div>
                  </div>
                  <div class="tarjeta"><span class="tarjeta-titulo">Disco</span><div>{disco_texto}</div></div>
                </div>
                <div class="canvas-panel">
                  <div class="panel-title">Uso de VRAM</div>
                  <canvas class="canvas-vram" ondraw="DibujarVram" />
                </div>
                <div class="acciones">
                  <button onclick="ActualizarSistema">🔄 Actualizar datos</button>
                  <button onclick="AbrirConfig">📂 Abrir configuración</button>
                </div>
              </div>
            </elif>

            <elif condition="{en_perfiles}">
              <div class="pane">
                <div class="toolbar">
                  <input class="{nombre_clase}" value="{perfil_nombre}" placeholder="Nombre del perfil nuevo" />
                  <button onclick="GuardarPerfil">Guardar perfil</button>
                </div>
                <if condition="{mostrar_error_perfil}"><div class="error">{nombre_error}</div></if>
                <div class="checks">
                  <checkbox checked="{perfil_sprites}">sprite-sheet-generator</checkbox>
                  <checkbox checked="{perfil_a1111}">A1111</checkbox>
                  <checkbox checked="{perfil_assetsmaker}">AssetsMaker</checkbox>
                  <checkbox checked="{perfil_comfy}">ComfyUI Pixel Art</checkbox>
                </div>
                <fieldset>
                  <legend>Perfiles guardados</legend>
                  <div class="toolbar">
                    <select value="{perfil_elegido}">
                      <for each="{perfiles}" as="p" key="{p.nombre}"><option value="{p.nombre}">{p.nombre} ({p.cantidad})</option></for>
                    </select>
                    <button onclick="ElegirPerfil">Elegir</button>
                  </div>
                  <div class="acciones">
                    <button onclick="AplicarPerfil">Aplicar perfil seleccionado</button>
                  </div>
                </fieldset>
                <div class="muted">Un perfil guarda qué servicios estaban encendidos. Aplicarlo enciende esos y apaga el resto.</div>
              </div>
            </elif>

            <else>
              <div class="pane">
                <markdown content="{ayuda_md}" />
              </div>
            </else>
          </main>
        </div>

        <footer class="barra">
          <button onclick="PedirSalir">🚪 Salir</button>
          <span class="mensaje">{mensaje}</span>
          <span class="atajo">Ctrl+K comandos · F5 actualizar · F8 apagar todo</span>
        </footer>

        <dialog open="{paleta_abierta}" title="Comandos">
          <if condition="{paleta_abierta}">
            <input value="{consulta_paleta}" placeholder="Buscar comando..." autofocus="" />
            <div class="resultados">
              <div class="cursor-paleta" style="translate: 0 {paleta_offset};"></div>
              <for each="{comandos_filtrados}" as="c" key="{c.titulo}">
                <div class="resultado" onclick="EjecutarComando({$index})">{c.titulo}</div>
              </for>
            </div>
          </if>
          <div class="dialog-acciones"><button onclick="CerrarPaleta">Cerrar</button></div>
        </dialog>

        <dialog open="{dialog_abierto}" title="{dialog_titulo}">
          <p>{dialog_texto}</p>
          <div class="dialog-acciones">
            <button autofocus="" onclick="Cancelar">Cancelar</button>
            <button class="peligro" onclick="Confirmar">Confirmar</button>
          </div>
        </dialog>

        <div class="toasts">
          <for each="{toasts}" as="t" key="{t.id}">
            <div class="toast {t.clase}" onclick="CerrarToast({t.id})">
              <div class="toast-titulo">{t.icono} {t.titulo}</div>
              <div class="toast-cuerpo">{t.cuerpo}</div>
              <div class="toast-timer"></div>
            </div>
          </for>
        </div>
      </div>

      <style>
        self {
          --bg: rgb(13, 17, 23);
          --surface: rgb(22, 27, 34);
          --raised: rgb(31, 38, 47);
          --border: rgb(48, 54, 61);
          --text: rgb(230, 237, 243);
          --muted: rgb(139, 148, 158);
          --accent: rgb(88, 166, 255);
          --success: rgb(63, 185, 80);
          --warning: rgb(210, 153, 34);
          --danger: rgb(248, 81, 73);

          display: block;
          width: 100%;
          height: 100%;
          background-color: var(--bg);
          color: var(--text);
        }
        .app { display: flex; flex-direction: column; height: 100%; }
        .topbar {
          display: flex; justify-content: space-between; align-items: center;
          background-color: var(--surface); border-bottom: solid; border-color: var(--border); padding: 0 1;
        }
        .brand { color: var(--accent); font-weight: bold; }
        .globals { display: flex; gap: 1; align-items: center; }
        .pill { border: round; border-color: var(--border); padding: 0 1; color: var(--muted); }
        .pill.ok { color: var(--success); border-color: var(--success); }
        .pill.warn { color: var(--warning); border-color: var(--warning); }

        .cuerpo { display: flex; flex-grow: 1; overflow: hidden; }
        .sidebar {
          display: flex; flex-direction: column; width: 22; flex-shrink: 0;
          background-color: var(--surface); border-right: solid; border-color: var(--border); padding: 1;
        }
        .nav {
          display: flex; gap: 1; padding: 0 1; color: var(--muted);
          border-left: tall; border-color: var(--surface);
          transition: background-color 150ms, color 150ms, border-color 150ms;
        }
        .nav:hover { background-color: var(--raised); color: var(--text); }
        .nav.activo { color: var(--text); border-color: var(--accent); background-color: var(--raised); }
        .main { flex-grow: 1; overflow-y: scroll; }
        .pane { display: flex; flex-direction: column; padding: 1; gap: 1; }
        .toolbar { display: flex; gap: 1; align-items: center; }
        .toolbar input { width: 30; }

        .tabla-wrap { position: relative; flex-grow: 1; min-height: 8; border: round; border-color: var(--border); overflow-y: auto; }
        .pane-servicios { height: 100%; }
        .servicios-fila { display: flex; gap: 1; flex-grow: 1; min-height: 0; }
        .tabla-col { display: flex; flex-direction: column; flex-grow: 1; min-width: 0; gap: 1; }
        .cursor {
          position: absolute; top: 2; left: 0; width: 100%; height: 1;
          background-color: var(--raised); border-left: heavy var(--accent);
          transition: translate 120ms ease-out;
        }
        .tabla { display: flex; flex-direction: column; }
        .thead, .fila { display: flex; gap: 1; padding: 0 1; white-space: nowrap; }
        .thead { background-color: var(--surface); color: var(--accent); border-bottom: solid; border-color: var(--border); }
        .c-num { width: 3; text-align: right; }
        .c-nombre { width: 26; }
        .c-puerto { width: 7; text-align: right; }
        .c-estado { width: 24; }
        .c-msj { flex-grow: 1; overflow: hidden; }
        .fila { position: relative; z-index: 1; transition: background-color 120ms; }
        .fila:hover { background-color: var(--raised); }
        .encendido { color: var(--success); }
        .apagado { color: var(--muted); }
        .arrancando { color: var(--warning); animation: pulso 500ms ease-in-out infinite alternate; }
        .error { color: var(--danger); }

        .drawer {
          display: flex; flex-direction: column; width: 36; flex-shrink: 0;
          border: tall; border-color: var(--accent); background-color: var(--raised); padding: 0 1;
          overflow-y: auto;
        }
        .drawer-head { display: flex; justify-content: space-between; }
        .drawer-titulo { color: var(--accent); font-weight: bold; }
        .cerrar { color: var(--muted); }
        .cerrar:hover { color: var(--text); }
        .drawer-cuerpo { color: var(--muted); margin-bottom: 1; }
        .drawer-acciones { display: grid; grid-template-columns: 1fr 1fr; gap: 1; }

        .acciones { display: flex; gap: 1; flex-wrap: wrap; }
        .muted { color: var(--muted); }
        button {
          border: tall; border-color: var(--border); background-color: var(--surface);
          color: var(--text); padding: 0 1; transition: border-color 120ms, color 120ms;
        }
        button:hover, button:focus { border-color: var(--accent); color: var(--accent); }
        button.peligro { color: var(--danger); }
        button.peligro:hover, button.peligro:focus { border-color: var(--danger); background-color: var(--danger); color: var(--bg); }
        button.mini { padding: 0; }

        .log { width: 100%; height: 20; border: tall; border-color: var(--border); background-color: var(--surface); }
        .log:focus { border-color: var(--accent); }
        .log::part(gutter) { color: var(--border); }
        .log::part(active) { color: var(--accent); }
        .log::part(current-line) { background-color: var(--raised); }
        .log::part(selection) { background-color: rgb(67, 56, 202); }
        .log::part(cursor) { color: var(--text); }
        .puertos { display: flex; gap: 1; flex-wrap: wrap; }
        .puerto-ocupado { color: var(--success); }
        .puerto-libre { color: var(--muted); }
        .checks { display: flex; gap: 1; flex-wrap: wrap; }
        input.invalido { border-color: var(--danger); }
        .error { color: var(--danger); animation: appear 150ms ease-out; }
        @keyframes appear { from { opacity: 0; } to { opacity: 1; } }

        .grid-dos { display: grid; grid-template-columns: 1fr 1fr; gap: 1; }
        .grid-dos { display: grid; grid-template-columns: 1fr 1fr; gap: 1; }
        .seccion-titulo { color: var(--accent); font-weight: bold; border-bottom: solid; border-color: var(--border); }
        .tarjeta { border: round; border-color: var(--border); padding: 0 1; }
        .tarjeta-titulo { color: var(--accent); }
        .seccion-titulo { color: var(--accent); font-weight: bold; border-bottom: solid; border-color: var(--border); }
        .canvas-panel { border: round; border-color: var(--border); padding: 0 1; }
        .panel-title { color: var(--accent); }
        .canvas-vram { width: 100%; height: 30vh; min-height: 8; }
        .canvas-panel { border: round; border-color: var(--border); padding: 0 1; }
        .panel-title { color: var(--accent); }
        .vram-leyenda { color: var(--muted); }
        .sparkline { color: var(--accent); }
        .muestreo { display: flex; gap: 1; align-items: center; margin-top: 1; }

        fieldset { border: round; border-color: var(--border); padding: 0 1; }
        legend { color: var(--accent); }

        .barra {
          display: flex; align-items: center; gap: 2;
          background-color: var(--surface); border-top: solid; border-color: var(--border); padding: 0 1;
        }
        .mensaje { flex-grow: 1; }
        .atajo { color: var(--muted); }

        .resultados { position: relative; display: flex; flex-direction: column; }
        .cursor-paleta {
          position: absolute; top: 0; left: 0; width: 100%; height: 1;
          background-color: var(--raised); border-left: heavy var(--accent);
          transition: translate 120ms ease-out;
        }
        .resultado { position: relative; z-index: 1; padding: 0 1; }
        .resultado:hover, .resultado:focus { background-color: var(--raised); color: var(--accent); }
        .dialog-acciones { display: flex; gap: 1; justify-content: flex-end; margin-top: 1; }

        .toasts { position: fixed; right: 2; bottom: 1; width: 38; display: flex; flex-direction: column; gap: 1; }
        .toast {
          border: tall; border-color: var(--border); background-color: var(--raised); padding: 0 1;
          animation: slide-in 220ms ease-out;
        }
        .toast.ok { border-color: var(--success); }
        .toast.aviso { border-color: var(--warning); }
        .toast.error { border-color: var(--danger); }
        .toast-titulo { font-weight: bold; }
        .toast-cuerpo { color: var(--muted); }
        .toast-timer { margin-top: 0; border-top: tall; width: 100%; animation: drain 4s linear forwards; }
        .toast.ok .toast-timer { border-color: var(--success); }
        .toast.aviso .toast-timer { border-color: var(--warning); }
        .toast.error .toast-timer { border-color: var(--danger); }

        @keyframes pulso { from { opacity: 1; } to { opacity: 0.35; } }
        @keyframes drain { from { width: 100%; } to { width: 0; } }
        @keyframes slide-in { from { opacity: 0; translate: calc(100% + 2); } to { opacity: 1; translate: 0; } }

        @media (max-width: 99) {
          .sidebar { width: 8; }
          .nav-label, .msj { display: none; }
          .grid-dos { grid-template-columns: 1fr; }
        }
      </style>
    )html";

private:
    bool esta_ollama() const {
        const Servicio* ollama = gestor_.buscar("ollama");
        return ollama != nullptr && ollama->estado() == EstadoServicio::Encendido;
    }
    std::string nav(const std::string& nombre) const {
        return seccion == nombre ? "nav activo" : "nav";
    }
    FilaServicio* fila_seleccionada() {
        if (seleccion < 0 || seleccion >= static_cast<int>(filas.size())) {
            return nullptr;
        }
        return &filas[static_cast<size_t>(seleccion)];
    }
    const FilaServicio* fila_seleccionada() const {
        if (seleccion < 0 || seleccion >= static_cast<int>(filas.size())) {
            return nullptr;
        }
        return &filas[static_cast<size_t>(seleccion)];
    }

    bool glifos_ascii() const { return std::getenv("SPRITER_ASCII") != nullptr; }

    void actualizar_filas() {
        const bool ascii = glifos_ascii();
        std::vector<FilaServicio> nuevas;
        for (const auto& servicio : gestor_.servicios()) {
            if (solo_encendidos && servicio->estado() == EstadoServicio::Apagado) {
                continue;
            }
            if (!filtro.empty()) {
                std::string nombre = servicio->nombre();
                std::string buscado = filtro;
                std::transform(nombre.begin(), nombre.end(), nombre.begin(),
                               [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                std::transform(buscado.begin(), buscado.end(), buscado.begin(),
                               [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                if (nombre.find(buscado) == std::string::npos) {
                    continue;
                }
            }
            FilaServicio fila;
            fila.id = servicio->id();
            fila.numero = std::to_string(nuevas.size() + 1);
            fila.nombre = servicio->nombre();
            fila.puerto = std::to_string(servicio->puerto());
            fila.estado = a_texto(servicio->estado());
            std::string msj = servicio->mensaje();
            if (msj.size() > 46) {
                msj = msj.substr(0, 45) + "…";
            }
            fila.mensaje = msj;
            fila.arrancando = servicio->estado() == EstadoServicio::Arrancando;
            switch (servicio->estado()) {
                case EstadoServicio::Encendido:
                    fila.marca = ascii ? "*" : "🟢"; fila.clase_estado = "encendido"; break;
                case EstadoServicio::Arrancando:
                    fila.marca = ascii ? "o" : "🟡"; fila.clase_estado = "arrancando";
                    fila.barra = ascii ? "[....]" : "▁▃▅▇"; break;
                case EstadoServicio::Error:
                    fila.marca = ascii ? "x" : "🔴"; fila.clase_estado = "error"; break;
                case EstadoServicio::Apagado:
                    fila.marca = ascii ? "." : "⚪"; fila.clase_estado = "apagado"; break;
            }
            nuevas.push_back(std::move(fila));
        }
        filas = std::move(nuevas);
        if (seleccion >= static_cast<int>(filas.size())) {
            seleccion = filas.empty() ? 0 : static_cast<int>(filas.size()) - 1;
        }
    }

    void actualizar_sistema() {
        MuestrearVram();  // asíncrono: nunca bloquea la UI
    }

    void aplicar_resumen(const ResumenSistema& resumen) {
        gpu_texto = resumen.gpu.empty() ? "GPU no disponible"
                                        : abreviar_gpu(resumen.gpu, resumen.vram_total_mb);
        if (resumen.vram_total_mb > 0) {
            char buffer[64];
            std::snprintf(buffer, sizeof(buffer), "%.1f / %.1f GB (%d%% uso)",
                          resumen.vram_usada_mb / 1024.0, resumen.vram_total_mb / 1024.0, resumen.util_pct);
            vram_texto = buffer;
            vram_usada_gb_ = resumen.vram_usada_mb / 1024.0;
            vram_total_gb_ = resumen.vram_total_mb / 1024.0;
            vram_pct = (resumen.vram_usada_mb * 100) / resumen.vram_total_mb;
        } else {
            vram_texto = "sin datos";
            vram_usada_gb_ = 0.0;
            vram_total_gb_ = 0.0;
            vram_pct = 0;
        }
        historial_vram.push_back(vram_pct);
        if (historial_vram.size() > 60) {
            historial_vram.erase(historial_vram.begin());
        }
        actualizar_escala();
        disco_texto = std::to_string(resumen.disco_libre_gb) + " GB libres";
    }

    // "NVIDIA GeForce RTX 3050 6GB Laptop GPU" -> "RTX 3050 Laptop · 6 GB"
    static std::string abreviar_gpu(const std::string& nombre, int vram_total_mb) {
        std::string limpio = nombre;
        for (const std::string quitar : {"NVIDIA ", "GeForce ", "6GB ", "6 GB ", " GPU"}) {
            const auto pos = limpio.find(quitar);
            if (pos != std::string::npos) {
                limpio.erase(pos, quitar.size());
            }
        }
        while (!limpio.empty() && limpio.back() == ' ') {
            limpio.pop_back();
        }
        if (vram_total_mb > 0) {
            limpio += " · " + std::to_string(vram_total_mb / 1024) + " GB";
        }
        return limpio;
    }

    void filtrar_comandos() {
        comandos_filtrados.clear();
        std::string buscado = consulta_paleta;
        std::transform(buscado.begin(), buscado.end(), buscado.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        for (const auto& comando : comandos) {
            std::string titulo = comando.titulo;
            std::transform(titulo.begin(), titulo.end(), titulo.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            if (buscado.empty() || titulo.find(buscado) != std::string::npos) {
                comandos_filtrados.push_back(comando);
            }
        }
        const int total = static_cast<int>(comandos_filtrados.size());
        if (paleta_seleccion >= total) {
            paleta_seleccion = total == 0 ? 0 : total - 1;
        }
    }

    void cargar_ayuda() {
        std::ifstream archivo(rutas::raiz_ejecutable() / "AYUDA.md");
        if (archivo) {
            std::ostringstream contenido;
            contenido << archivo.rdbuf();
            ayuda_md = contenido.str();
        } else {
            ayuda_md = "# Ayuda\nNo se encontró AYUDA.md junto al ejecutable.";
        }
    }

    void empujar_toast(const std::string& clase, const std::string& icono,
                       const std::string& titulo, const std::string& cuerpo) {
        const int id = ++ultimo_toast_;
        toasts.push_back(Toast{id, clase, icono, titulo, cuerpo});
        rtxui::PostDelayedTask(
            [self = rtxui::Ref<AppComponent>(this), id] {
                if (self->montado_) {
                    self->CerrarToast(std::to_string(id));
                }
            },
            std::chrono::seconds(4));
    }

    void CamposFila(const FilaServicio& fila, rtxui::FieldSink& salida) const {
        salida("id", fila.id);
        salida("numero", fila.numero);
        salida("nombre", fila.nombre);
        salida("puerto", fila.puerto);
        salida("marca", fila.marca);
        salida("estado", fila.estado);
        salida("clase_estado", fila.clase_estado);
        salida("mensaje", fila.mensaje);
        salida("barra", fila.barra);
    }
    void CamposToast(const Toast& toast, rtxui::FieldSink& salida) const {
        salida("id", std::to_string(toast.id));
        salida("clase", toast.clase);
        salida("icono", toast.icono);
        salida("titulo", toast.titulo);
        salida("cuerpo", toast.cuerpo);
    }
    void CamposPuerto(const PuertoEstado& puerto, rtxui::FieldSink& salida) const {
        salida("puerto", puerto.puerto);
        salida("marca", puerto.marca);
        salida("clase", puerto.clase);
    }

    bool existe_perfil(const std::string& nombre) const {
        return std::any_of(perfiles.begin(), perfiles.end(),
                           [&nombre](const Perfil& perfil) { return perfil.nombre == nombre; });
    }

    struct ResultadoRefresco {
        std::vector<std::pair<std::string, bool>> estados;
        std::vector<std::pair<std::string, bool>> puertos;  // (número, ocupado)
        ResumenSistema resumen;
        bool incluye_sistema = false;
        bool consulto_sistema = false;
    };

    std::atomic<bool> consulta_sistema_en_curso_{false};
    bool muestreo_programado_ = false;
    int escala_min_ = 0;
    int escala_max_ = 100;
    bool ultima_escala_fija_ = false;
    GestorServicios gestor_;
    bool intento_guardar_perfil_ = false;
    std::shared_ptr<std::atomic<bool>> vivo_ = std::make_shared<std::atomic<bool>>(true);
    bool actualizacion_en_curso_ = false;
    bool montado_ = true;
    bool refresco_programado_ = false;
    std::string ultimo_filtro_;
    bool ultimo_solo_ = false;
    std::string ultima_consulta_;
    std::string ultimo_log_;
};

