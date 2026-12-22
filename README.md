# Spriter Tools Menu

Menú de terminal en C++ (C++23 + [RTXUI](https://github.com/ArthurSonzogni/RTXUI)) para arrancar y apagar los proyectos de Spriter Tools desde un solo lugar: un motor de imagen a la vez, Ollama siempre disponible y apagado completo de cada herramienta.

*Es un orquestador: para encender algo necesita los proyectos de la sección [Instalación](#4-instalación) instalados y configurados.*

![C++23](https://img.shields.io/badge/C%2B%2B-23-blue) ![CMake](https://img.shields.io/badge/CMake-3.24%2B-informational) ![Windows](https://img.shields.io/badge/Windows-10%2F11-lightgrey) ![Tests](https://img.shields.io/badge/tests-2%2F2-brightgreen) ![License](https://img.shields.io/badge/license-MIT-green)

```
 🎮 SPRITER TOOLS                                   Ollama 🟢   ⚡ Motor: ninguno
──────────────────────────────────────────────────────────────────────────────────
 📋 Servicios  │  Filtrar servicios...          ☐ Solo encendidos
 📄 Logs       │  ┌──┬──────────────────────────┬────────┬────────────────────┐
 ⚙️ Sistema    │  │# │ Servicio                 │ Puerto │ Estado             │
 🎨 Perfiles   │  ├──┼──────────────────────────┼────────┼────────────────────┤
 ❓ Ayuda      │  │> │ ● sprite-sheet-generator │  5173  │ Encendido          │
               │  │  │ ○ A1111 (difusión)       │  7860  │ Apagado            │
               │  │  │ ◌ AssetsMaker            │  8188  │ Arrancando         │
               │  │  │ ✖ ComfyUI Pixel Art      │  8189  │ Error              │
               │  │  │ ● Ollama (LLM local)     │ 11434  │ Encendido          │
               │  └──┴──────────────────────────┴────────┴────────────────────┘
               │  [Siguiente] [Ver detalle] [🔄 Actualizar] [🗑️ Apagar todo]
──────────────────────────────────────────────────────────────────────────────────
 🚪 Salir   Estados actualizados.                      Ctrl+K comandos · F5 · F8
```

## Tabla de contenidos

1.  [La idea](#1-la-idea)
2.  [Cómo funciona (lógica)](#2-c%C3%B3mo-funciona-l%C3%B3gica)
3.  [Arquitectura](#3-arquitectura)
4.  [Instalación](#4-instalaci%C3%B3n)
5.  [Uso](#5-uso)
6.  [Configuración](#6-configuraci%C3%B3n)
7.  [Ejemplos paso a paso](#7-ejemplos-paso-a-paso)
8.  [Posibles errores y cómo abordarlos](#8-posibles-errores-y-c%C3%B3mo-abordarlos)
9.  [Tests](#9-tests)
10.  [Licencia y créditos](#10-licencia-y-cr%C3%A9ditos)

---

## 1. La idea

Tenemos tres proyectos locales de generación de assets con IA:

*   **sprite-sheet-generator**: hojas de sprites a partir de una imagen (Node + difusión local + LLM de visión).
*   **ComfyUI Pixel Art**: pixel art nativo 32×32 con los modelos Solstice/Nyx.
*   **AssetsMaker**: pipeline de assets de juego sobre ComfyUI.

Cada uno levanta sus servidores, ocupa puertos y, sobre todo, **consume VRAM**. Con una sola GPU de 6 GB no pueden correr dos motores de imagen a la vez, y arrancar cada herramienta a mano (una consola para A1111, otra para ComfyUI, otra para Ollama…) es lento y propenso a dejar procesos huérfanos.

Este menú resuelve eso:

*   **Un lugar** para arrancar y apagar cada herramienta con todo lo que necesita.
*   **Un motor de imagen a la vez** (regla estricta).
*   **Ollama siempre encendido**: es ligero y lo usan las comprobaciones de calidad; si está caído, el menú ofrece iniciarlo.
*   **Apagado completo**: termina el árbol de procesos, libera el puerto y la VRAM.
*   **Nada se bloquea**: las esperas (health checks, `nvidia-smi`, `git pull`, reinicio) corren en hilos y vuelven a la UI por `PostTask`.

Todo corre en tu máquina, sin servicios en la nube ni coste por uso.

## 2. Cómo funciona (lógica)

Modelo mental en una frase:

> Cada herramienta es un **Servicio**; el menú es un **Gestor** que los arranca, los vigila y los apaga; debajo hay **Procesos** y **Red**.

### Diagrama de capas

```
AppComponent (UI RTXUI: HTML/CSS + bindings)
   │
GestorServicios ──> Servicio (abstracta)
   │                  ├── ServicioProceso ──> WebService
   │                  │                    ├── DiffusionService
   │                  │                    └── ComfyService
   │                  └── LlmService (Ollama: siempre encendido)
   │
   ├── LanzadorProcesos   Win32: CreateProcess, árbol de procesos, identidad de PID
   ├── VerificadorRed     Winsock (puertos) · WinHTTP (health)
   ├── AlmacenPids        pidfiles JSON en pids/<id>.json
   ├── Configuracion      servicios.json / perfiles.json
   └── TareaAsincrona     hilo de trabajo → PostTask (hilo UI)
```

### Flujo de una acción (ejemplo: pulsar Arrancar)

1.  El botón dispara el método `Arrancar()` en el **hilo de la UI**.
2.  `GestorServicios` valida la regla (si hay otro motor encendido, rechaza) y lanza el proceso con la API de Win32.
3.  Se guarda el **pidfile** y la fila pasa a "Arrancando".
4.  Un **timer** lanza en un hilo aparte la consulta de health (HTTP al puerto).
5.  El resultado vuelve al hilo UI con `PostTask`, se actualiza el estado y la tabla se repinta.

### Reglas del sistema

*   Un motor de imagen a la vez (A1111, ComfyUI AssetsMaker o ComfyUI Pixel Art).
*   Ollama nunca se apaga desde el menú.
*   El apagado termina el árbol completo de procesos del servicio.
*   Todo lo externo tiene timeout; ningún hilo toca la UI.

## 3. Arquitectura

### 3.1 Árbol de archivos

```
menu-cpp/
├── CMakeLists.txt          C++23, RTXUI v0.1.5 y nlohmann/json por FetchContent
├── README.md · AYUDA.md · LICENSE
├── config/
│   ├── servicios.example.json  catálogo de ejemplo (puertos, rutas, health)
│   └── servicios.json          tu configuración local (ignorada por git)
├── src/
│   ├── main.cpp            arranque, mutex de instancia única, modo --probar
│   ├── ui/
│   │   └── app_component.hpp  dashboard RTXUI (estado + template + bindings)
│   ├── modelo/
│   │   ├── servicio.hpp/.cpp        interfaz abstracta
│   │   ├── servicio_proceso.hpp/.cpp proceso: arrancar, apagar, pidfiles, logs
│   │   ├── derivadas.hpp           WebService, DiffusionService, ComfyService, LlmService
│   │   ├── gestor_servicios.hpp/.cpp dueño, regla estricta, perfiles, sistema
│   │   └── perfiles.hpp/.cpp       Perfil + persistencia JSON
│   └── infra/
│       ├── configuracion.hpp/.cpp  lectura y validación de servicios.json
│       ├── rutas.hpp/.cpp          raíz del ejecutable → config/logs/pids
│       ├── lanzador_procesos.hpp/.cpp  CreateProcess, árbol, identidad de PID
│       ├── verificador_red.hpp/.cpp    puertos (Winsock) y health (WinHTTP)
│       ├── almacen_pids.hpp/.cpp   pidfiles persistentes
│       ├── sistema.hpp/.cpp       nvidia-smi, disco, abrir carpetas, ejecutar comandos
│       ├── texto.hpp/.cpp         limpieza de secuencias ANSI
│       ├── tarea_asincrona.hpp    helper hilo → PostTask
│       ├── recurso.hpp            RAII genérico (templates)
│       └── instancia_unica.hpp/.cpp mutex de una instancia
└── tests/
    ├── test_modelo.cpp     rutas, pidfiles, PID, configuración, ANSI, async, timeout
    └── test_ui.cpp         render headless (Servicios y Sistema)
```

### 3.2 Diagrama de capas

```mermaid
flowchart TB
  UI["AppComponent<br/>Dashboard RTXUI: estado + template + eventos"]
  G["GestorServicios<br/>Dueño de servicios, regla estricta, perfiles, sistema"]
  S["Servicio (abstracta)<br/>Contrato: arrancar/apagar/health/refrescar/log"]
  SP["ServicioProceso<br/>Proceso real: pidfile, árbol de procesos, log"]
  W["WebService<br/>Servicio web (no motor)"]
  D["DiffusionService<br/>A1111 (motor)"]
  C["ComfyService<br/>ComfyUI (motor)"]
  L["LlmService<br/>Ollama: siempre encendido, solo health"]
  P["LanzadorProcesos<br/>Win32: lanzar, árbol, identidad de PID, puerto→PID"]
  R["VerificadorRed<br/>Winsock: puerto ocupado · WinHTTP: health"]
  A["AlmacenPids<br/>pids/id.json: guardar, leer, borrar, listar"]
  F["Configuracion<br/>servicios.json → ServicioConfig (validado)"]
  T["TareaAsincrona<br/>hilo de trabajo → PostTask al hilo UI"]
  M["InstanciaUnica<br/>mutex: una sola ventana del menú"]

  UI --> G
  G --> S
  S --> SP
  SP --> W
  SP --> D
  SP --> C
  S --> L
  G --> P
  G --> R
  G --> A
  G --> F
  G --> T
  UI --> M
```

### 3.3 Componentes en detalle

#### 1) AppComponent (UI)

*   **Qué hace**: dashboard reactivo. Tiene la plantilla HTML/CSS, los miembros `Bind()`eados y los métodos que disparan las acciones. No implementa lógica de negocio: delega en `GestorServicios`.
*   **Archivos**: `src/ui/app_component.hpp`, `src/main.cpp`.
*   **API clave**: `Bind()`, `OnEvent()`, `Digest()`, `<for>`/`<if>`/`<dialog>`/`<toast>` en el template.

```mermaid
flowchart LR
  T[Template HTML/CSS] <--> B["Miembros bound (filas, mensaje, sección...)"]
  B --> M[Métodos de acción]
  M --> G[GestorServicios]
  G --> B
```

#### 2) GestorServicios

*   **Qué hace**: es el dueño de todos los servicios y el coordinador: aplica la regla de un motor a la vez, resume/apagado, perfiles y consultas del sistema.
*   **Archivos**: `src/modelo/gestor_servicios.hpp/.cpp`.
*   **API clave**: `arrancar()`, `apagar()`, `reiniciar()`, `probar()`, `apagar_todo()`, `motor_encendido()`.

```mermaid
flowchart TB
  G[GestorServicios]
  G -->|"vector&lt;unique_ptr&gt;"| S[Servicio]
  G -->|"resumen_sistema"| SIS["sistema (nvidia-smi)"]
  G -->|"cargar/guardar"| P["perfiles.json"]
  G -->|"git pull"| R["ejecutar_comando (pipe seguro)"]
```

#### 3) Servicio (abstracta)

*   **Qué hace**: define el contrato común de todo lo que el menú puede gestionar. Es una interfaz: no sabe si hay un proceso detrás o un servicio del sistema.
*   **Archivos**: `src/modelo/servicio.hpp/.cpp`.

```mermaid
flowchart LR
  S["Servicio (abstracta)"] --> C1["config · id · nombre · puerto"]
  S --> C2["estado · mensaje"]
  S --> C3["es_motor() = 0"]
  S --> C4["arrancar() · apagar() = 0"]
  S --> C5["saludable() · marcar_salud() · refrescar() = 0"]
  S --> C6["leer_log()"]
```

#### 4) ServicioProceso

*   **Qué hace**: un servicio respaldado por un proceso local. Lanza con log redirigido, guarda el pidfile, mata el árbol completo y adopta procesos de sesiones anteriores.
*   **Archivos**: `src/modelo/servicio_proceso.hpp/.cpp`.

```mermaid
flowchart TB
  A[arrancar] --> P1{¿puerto ocupado?}
  P1 -- sí --> E1[Error visible]
  P1 -- no --> P2["LanzadorProcesos::lanzar + log"]
  P2 --> P3[Guarda pidfile · Arrancando]
  AP[apagar] --> A1[Busca pidfile o puerto]
  A1 --> A2{¿PID vivo y coincide?}
  A2 -- sí --> A3[Termina árbol · borra pidfile]
  A2 -- no --> A4[Limpia pidfile y avisa]
  RF[refrescar] --> R1[Adopta pidfile · consulta health]
```

#### 5) Derivadas (WebService, DiffusionService, ComfyService)

*   **Qué hace**: solo la política de cada servicio (si es motor) y su identidad. Toda la mecánica está en `ServicioProceso`.
*   **Archivos**: `src/modelo/derivadas.hpp`.

```mermaid
flowchart LR
  SP[ServicioProceso] --> W["WebService · no motor"]
  SP --> D["DiffusionService · motor (A1111)"]
  SP --> C["ComfyService · motor (ComfyUI)"]
```

#### 6) LlmService (Ollama)

*   **Qué hace**: representa a Ollama. Nunca se apaga desde el menú; solo se consulta su salud y, si está caído, se puede iniciar.
*   **Archivos**: `src/modelo/derivadas.hpp`.

```mermaid
flowchart LR
  L[LlmService] --> H["saludable → /api/tags"]
  L --> N["nunca se apaga desde el menú"]
  L --> I["iniciar_ollama → ollama.exe serve"]
```

#### 7) LanzadorProcesos

*   **Qué hace**: habla con Win32. Lanza procesos ocultos con redirección de salida, recorre el árbol de procesos en post-orden, protege contra PIDs reciclados y mapea puerto → PID.
*   **Archivos**: `src/infra/lanzador_procesos.hpp/.cpp`.

```mermaid
flowchart TB
  L[LanzadorProcesos] --> LA["lanzar: CreateProcessW + log"]
  L --> MA["matar_arbol: hijos_de (recursivo) → TerminateProcess"]
  L --> ID["imagen_de / proceso_coincide: PIDs reciclados"]
  L --> PP["pid_por_puerto: GetExtendedTcpTable"]
```

#### 8) VerificadorRed

*   **Qué hace**: dos comprobaciones de red: si un puerto local está ocupado (Winsock) y si un endpoint HTTP responde (WinHTTP).
*   **Archivos**: `src/infra/verificador_red.hpp/.cpp`.

```mermaid
flowchart LR
  V[VerificadorRed] --> P["puerto_ocupado: connect 127.0.0.1:puerto"]
  V --> H["responde: GET con timeout"]
```

#### 9) AlmacenPids

*   **Qué hace**: guarda en disco qué proceso arrancó cada servicio, para apagarlo incluso tras cerrar el menú.
*   **Archivos**: `src/infra/almacen_pids.hpp/.cpp`.

```mermaid
flowchart LR
  A[AlmacenPids] --> G[guardar]
  A --> L[leer]
  A --> B[borrar]
  A --> LS[listar]
  G --> F["pids/&lt;id&gt;.json"]
  L --> F
  B --> F
  LS --> F
```

#### 10) Configuracion

*   **Qué hace**: lee y valida `servicios.json` y lo convierte en objetos `ServicioConfig`.
*   **Archivos**: `src/infra/configuracion.hpp/.cpp`.

```mermaid
flowchart LR
  F["config/servicios.json"] --> P[parse JSON]
  P --> V["validación: id y lista servicios"]
  V --> C["vector&lt;ServicioConfig&gt;"]
  P -- error --> E[excepción con la ruta]
```

#### 11) TareaAsincrona

*   **Qué hace**: el patrón de todo lo lento: corre en un hilo y entrega el resultado al hilo de la UI con `PostTask`.
*   **Archivos**: `src/infra/tarea_asincrona.hpp`.

```mermaid
sequenceDiagram
  participant U as Hilo UI
  participant T as Hilo de trabajo
  U->>T: lanzar_asincrono(trabajo)
  T->>T: trabajo() (HTTP, nvidia-smi, espera, git pull)
  T-->>U: PostTask(entrega(resultado))
  U->>U: aplica estado y repinta
```

#### 12) InstanciaUnica

*   **Qué hace**: impide dos ventanas del menú a la vez (mutex con nombre global).
*   **Archivos**: `src/infra/instancia_unica.hpp/.cpp`.

```mermaid
flowchart TD
  A[main] --> C["CreateMutexW Global\\SpriterToolsMenu"]
  C --> Q{¿ya existe?}
  Q -- sí --> X[Mensaje y salir]
  Q -- no --> Y[Continúa con la UI]
```

### 3.4 Máquina de estados de un Servicio

```
Apagado ──arrancar()──> Arrancando ──health OK──> Encendido
   ^                        │                        │
   │                        └──fallo/proceso muerto──┤
   └──────────── apagar() ───────────────────────────┘   (Error registra el motivo)
```

### 3.5 Concurrencia

| Hilo | Qué hace | Qué NO hace |
| --- | --- | --- |
| Hilo UI | eventos, bindings, mutaciones de estado, repintado | esperas de red o de procesos |
| Hilo de trabajo | HTTP health, `nvidia-smi`, espera de puerto, `git pull` | tocar la UI (solo `PostTask`) |

### 3.6 Persistencia

| Archivo | Contenido |
| --- | --- |
| `pids/<id>.json` | `pid`, imagen del ejecutable, hora de inicio, puerto |
| `logs/<id>.log` | stdout/stderr de cada servicio |
| `config/perfiles.json` | perfiles guardados `{nombre, servicios[]}` |

## 4. Instalación

> Los ejemplos usan `C:\dev\spriter-tools` como carpeta de instalación. Puedes usar cualquier otra: el menú no depende de ninguna ruta concreta.

### 4.1 Requisitos del sistema

*   **Windows 10/11** (Windows Terminal recomendado).
*   **GPU NVIDIA** con el driver más reciente: los modelos de IA corren ahí.
*   **6 GB de VRAM** recomendados: los motores de imagen no corren a la vez.
*   **Git**.
*   Para compilar el menú: **C++23** (GCC 15 probado), **CMake 3.24+** y **Ninja**.

Verifica el entorno:

```
g++ --version
cmake --version
ninja --version
```

Si falta alguno:

```
winget install Kitware.CMake
winget install Ninja-build.Ninja
# GCC/MSYS2: instalar MSYS2 y en su terminal:
#   pacman -S mingw-w64-ucrt-x86_64-gcc
```

Asegúrate de que `g++` esté en el `PATH`.

### 4.2 Paso 1 · Instalar los proyectos base

El menú es un orquestador: enciende y apaga estos proyectos, así que deben estar instalados y funcionando.

```mermaid
flowchart LR
  M["Spriter Tools Menu"] --> S1["sprite-sheet-generator :5173"]
  M --> S2["A1111 :7860"]
  M --> S3["ComfyUI AssetsMaker :8188"]
  M --> S4["ComfyUI Pixel Art :8189"]
  M --> S5["Ollama :11434"]
```

| # | Proyecto | Para qué | Puerto |
|---|---|---|---|
| 1 | [ComfyUI](https://github.com/comfyanonymous/ComfyUI) + [comfyui-pixel-art-nodes](https://github.com/thalismind/comfyui-pixel-art-nodes) | pixel art nativo | 8189 |
| 2 | [AssetsMaker](https://github.com/caioross/AssetsMaker) | assets de juego | 8188 |
| 3 | [A1111 (stable-diffusion-webui)](https://github.com/AUTOMATIC1111/stable-diffusion-webui) | difusión para sprites | 7860 |
| 4 | [Ollama](https://github.com/ollama/ollama) + [moondream](https://huggingface.co/vikhyatk/moondream2) | LLM local | 11434 |
| 5 | [sprite-sheet-generator](https://github.com/Aelof3/sprite-sheet-generator) | hojas de sprites | 5173 |

#### 1) ComfyUI + comfyui-pixel-art-nodes (8189)

```
# 1. Descarga ComfyUI portable (nvidia) desde GitHub Releases y extráelo:
#    https://github.com/comfyanonymous/ComfyUI/releases
#    -> C:\dev\spriter-tools\ComfyUI_windows_portable
# 2. Instala el pack de pixel art:
git clone https://github.com/thalismind/comfyui-pixel-art-nodes ComfyUI\custom_nodes\comfyui-pixel-art-nodes
.\python_embeded\python.exe -m pip install -r ComfyUI\custom_nodes\comfyui-pixel-art-nodes\requirements.txt
# 3. Arranca:
.\run_nvidia_gpu.bat --port 8189
```

Los modelos (Solstice/Nyx/Prism) se descargan solos al ejecutar el primer workflow.

#### 2) AssetsMaker (8188)

```
git clone https://github.com/caioross/AssetsMaker.git
cd AssetsMaker
Set-ExecutionPolicy -Scope CurrentUser RemoteSigned
.\setup.ps1        # Python 3.11 + ComfyUI + venv + extensiones + modelos + smoke test
.\start_pipeline.ps1
```

Requiere ~35 GB libres y GPU NVIDIA. La primera instalación tarda ~1 hora.

#### 3) A1111 · stable-diffusion-webui (7860)

```
git clone https://github.com/AUTOMATIC1111/stable-diffusion-webui.git
# coloca un checkpoint SD 1.5 en stable-diffusion-webui\models\Stable-diffusion\
```

Edita `webui-user.bat`:

```
set PYTHON=C:\ruta\a\python311\python.exe
set COMMANDLINE_ARGS=--api --medvram --port 7860
```

Y arranca:

```
.\webui-user.bat
```

Si CLIP falla al instalarse: `pip install "setuptools<81"` y luego instala CLIP con `--no-build-isolation`.

#### 4) Ollama + moondream (11434)

```
# instala Ollama desde https://ollama.com/download
ollama pull moondream
ollama list
```

#### 5) sprite-sheet-generator (5173)

```
git clone https://github.com/Aelof3/sprite-sheet-generator.git
cd sprite-sheet-generator
npm start          # http://localhost:5173
```

Requiere Node 18+. No tiene dependencias npm. Si A1111 y Ollama están arriba, la app los usa para difusión y verificación.

> Cada proyecto instala sus propias dependencias siguiendo su README: AssetsMaker instala su ComfyUI y custom nodes, A1111 clona sus repositorios internos, ComfyUI trae su entorno Python, etc.

### 4.3 Paso 2 · Configurar `servicios.json`

El menú lee el catálogo de servicios desde `servicios.json`. El repo trae un ejemplo ya escrito con los 5 servicios; solo hay que copiarlo y cambiar las rutas:

```
Copy-Item config\servicios.example.json config\servicios.json
```

| Campo | Qué es | Ejemplo |
|---|---|---|
| `id` | identificador único | `sprites` |
| `nombre` | nombre mostrado | `sprite-sheet-generator` |
| `tipo` | `web`, `motor` o `llm` | `motor` |
| `ruta` | carpeta de trabajo del proceso | `C:/dev/spriter-tools/sprite-sheet-generator` |
| `comando` | ejecutable (ruta absoluta si no está en PATH) | `node` |
| `argumentos` | argumentos del comando | `["server.js"]` |
| `puerto` | puerto que usa | `5173` |
| `health` | URL que se consulta para saber si responde | `http://127.0.0.1:5173/` |
| `abrir_en` | URL que se abre en el navegador | `http://127.0.0.1:5173` |
| `timeout_arranque_s` | espera máxima sugerida | `60` |
| `siempre_encendido` | solo Ollama: nunca se apaga desde el menú | `true` |

**Reglas de las rutas:**

1.  Prefiere rutas **absolutas**: `C:\\dev\\spriter-tools\\...` en JSON (doble barra) o `C:/dev/spriter-tools/...` (barra normal, también válida).
2.  Si usas rutas **relativas**, se resuelven contra el directorio desde donde ejecutas el menú, no contra la carpeta del `.exe`. Para evitar sorpresas, usa absolutas.
3.  La `ruta` debe ser la carpeta donde vive lo que se ejecuta:
    *   sprites → carpeta del repo (donde está `server.js`).
    *   a1111 → carpeta del webui (donde está `webui-user.bat`).
    *   assetsmaker → `AssetsMaker\ComfyUI` (donde está `main.py`), con `comando` apuntando a `AssetsMaker\venv\Scripts\python.exe`.
    *   comfy_pixel → `ComfyUI_windows_portable` (donde está `run_nvidia_gpu.bat`).
    *   ollama → sin ruta (servicio del sistema).
4.  La ruta debe existir: si no, el arranque falla.
5.  Si defines la variable de entorno `SPRITER_HOME` (la carpeta donde están los proyectos), las rutas relativas se resuelven contra ella:

    ```
    $env:SPRITER_HOME = 'C:\dev\spriter-tools'
    .\build\spriter-menu.exe
    ```

Extracto del ejemplo (el archivo completo está en `config/servicios.example.json`):

```
{
  "id": "sprites",
  "nombre": "sprite-sheet-generator",
  "tipo": "web",
  "ruta": "C:/ruta/a/sprite-sheet-generator",
  "comando": "node",
  "argumentos": ["server.js"],
  "puerto": 5173,
  "health": "http://127.0.0.1:5173/",
  "abrir_en": "http://127.0.0.1:5173"
}
```

Si `config/servicios.json` no existe al arrancar, el menú muestra la ruta esperada y termina.

### 4.4 Paso 3 · Compilar el menú

```
cd C:\dev\spriter-tools\menu-cpp
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

La primera vez tarda: descarga RTXUI v0.1.5 y [nlohmann/json](https://github.com/nlohmann/json) y compila RTXUI.

### 4.5 Verificación rápida

```
.\build\spriter-menu.exe --probar
```

Deberías ver Ollama conectado y un arranque/apagado real de un servicio.

### 4.6 Si algo falla

*   **`No CMAKE_CXX_COMPILER could be found`** → no hay compilador en el PATH; instala GCC/MSYS2 y reabre la terminal.
*   **Error de red al configurar** → FetchContent necesita internet la primera vez; verifica la conexión o usa una copia local de RTXUI.
*   **`ninja: command not found`** → instala Ninja o cambia `-G Ninja` por `-G "MinGW Makefiles"`.
*   **`No se pudo abrir la configuración`** → falta `config/servicios.json`; cópialo del ejemplo (paso 4.3).

## 5. Uso

```
.\build\spriter-menu.exe            # menú interactivo
.\build\spriter-menu.exe --probar    # prueba automática de arranque/apagado
```

Secciones:

*   **Servicios**: tabla de servicios con su estado; fila seleccionable y drawer de detalle (arrancar, apagar, reiniciar, probar, carpeta).
*   **Logs**: la salida de cada servicio (se recarga al cambiar de servicio o pulsar Ver log).
*   **Sistema**: GPU, VRAM con gráfico dinámico, puertos y disco.
*   **Perfiles**: guarda y aplica combinaciones de servicios.
*   **Ayuda**: guía integrada.

### Atajos

| Tecla | Acción |
| --- | --- |
| Tab / Shift-Tab | mover el foco |
| Flechas / h j k l | navegación espacial |
| Enter / Espacio | activar |
| **Ctrl+K** | paleta de comandos |
| **F5** | actualizar estados |
| **F8** | apagar todo (con confirmación) |
| **Alt+1…5** | saltar de sección |
| **Esc** | cerrar diálogo/paleta o salir |

> En la consola clásica (conhost) los emojis/glifos pueden no verse bien. Usa **Windows Terminal** o ejecuta con `SPRITER_ASCII=1` para marcas ASCII.

## 6. Configuración

`config/servicios.json` (se copia junto al ejecutable en `build\config`):

| Campo | Tipo | Descripción |
| --- | --- | --- |
| `id` | string | identificador único (`sprites`, `a1111`, `assetsmaker`, `comfy_pixel`, `ollama`) |
| `nombre` | string | nombre mostrado |
| `tipo` | string | `web`, `motor` o `llm` |
| `ruta` | string | carpeta de trabajo del proceso |
| `comando` | string | ejecutable (`node`, `python.exe`, `cmd`, `run_nvidia_gpu.bat`…) |
| `argumentos` | string\[\] | argumentos del comando |
| `puerto` | int | puerto que usa |
| `health` | string | URL que se consulta para saber si responde |
| `abrir_en` | string | URL que se abre en el navegador |
| `timeout_arranque_s` | int | espera máxima sugerida |
| `siempre_encendido` | bool | (Ollama) nunca se apaga desde el menú |

Ejemplo:

```
{
  "id": "sprites",
  "nombre": "sprite-sheet-generator",
  "tipo": "web",
  "ruta": "C:\\dev\\spriter-tools\\sprite-sheet-generator",
  "comando": "node",
  "argumentos": ["server.js"],
  "puerto": 5173,
  "health": "http://127.0.0.1:5173/",
  "abrir_en": "http://127.0.0.1:5173"
}
```

Ajusta las rutas a tu instalación; los ejemplos usan `C:\dev\spriter-tools`. Si prefieres rutas relativas, define `SPRITER_HOME` (ver las reglas de rutas en la sección 4.3).

Puertos usados: **5173** (sprites), **7860** (A1111), **8188** (ComfyUI AssetsMaker), **8189** (ComfyUI Pixel Art), **11434** (Ollama).

## 7. Ejemplos paso a paso

**Arrancar ComfyUI Pixel Art**

1.  Entra a Servicios.
2.  Selecciona la fila (clic o Siguiente).
3.  Pulsa Arrancar (o Ver detalle → ▶️ Arrancar).
4.  Mira el estado pasar de Arrancando a Encendido tras el health.

**Apagar todo y liberar VRAM**

1.  Pulsa F8 (o 🗑️ Apagar todo).
2.  Confirma en el diálogo.
3.  En Sistema verás caer la VRAM del gráfico.

**Crear un perfil**

1.  Enciende los servicios que quieras incluir.
2.  Ve a Perfiles, marca los servicios, escribe un nombre.
3.  Guardar perfil. Aparecerá en la lista.
4.  Para restaurarlo: selecciónalo y Aplicar.

**Agregar un servicio nuevo**

1.  Añade su objeto a `config/servicios.json` (con `id` único y su puerto).
2.  Recompila (CMake copia la config al build).
3.  Aparecerá en la tabla.

**Cambiar el intervalo del gráfico**

1.  Ve a Sistema.
2.  Mueve el slider de muestreo (0.5–5 s).

## 8. Posibles errores y cómo abordarlos

| Síntoma | Causa | Solución |
| --- | --- | --- |
| `No se pudo abrir la configuración` | falta `servicios.json` junto al exe | revisa `build\config\servicios.json`; recompila para que CMake lo copie |
| `El puerto X ya está ocupado por otro proceso` | otro programa escucha ahí | `Get-NetTCPConnection -LocalPort X` para ver el PID; ciérralo o cambia el puerto |
| `Primero apaga «X»` | regla de un motor a la vez | apaga el motor activo desde el menú |
| `El PID ya pertenece a otro proceso: no se tocó` | PID reciclado o pidfile obsoleto | el menú limpia el pidfile; verifica en `pids/` |
| Estado `Proceso vivo, aún sin respuesta` | el servicio tarda o falló al iniciar | revisa `logs\<id>.log` |
| Caracteres raros (`â–`, `Ã³`) | UTF-8 mal interpretado | usa Windows Terminal; o `$env:SPRITER_ASCII='1'` |
| `Ya hay otra instancia del menú abierta` | mutex de instancia única | cierra la otra ventana |
| La UI se ve congelada | operación larga | ya no ocurre: todo lo lento corre en hilos; si pasa, manda el log |
| No compila: falta RTXUI | sin red en el primer configure | conecta a internet o usa una copia local |
| Emojis como cajas | la fuente de la terminal no los tiene | Windows Terminal / otra fuente |

## 9. Tests

```
ctest --test-dir build --output-on-failure
```

Para correr solo un grupo:

```
ctest --test-dir build -R modelo
```

*   **modelo**: rutas del ejecutable, pidfiles (guardar/leer/borrar), identidad de PID, configuración válida e inválida, limpieza de secuencias ANSI, helper asíncrono (no bloquea), timeout de comandos y resolución de `SPRITER_HOME`.
*   **ui\_headless**: renderiza la UI sin terminal y verifica el texto de las vistas Servicios y Sistema (contenido esperado, sin secuencias ESC ni mojibake).

## 10. Licencia y créditos

Licencia **MIT** (ver [LICENSE](LICENSE)).

*   [RTXUI](https://github.com/ArthurSonzogni/RTXUI) de Arthur Sonzogni: motor de UI en terminal (HTML/CSS en C++).
*   [Solstice / Nyx](https://huggingface.co/ThalisAI) de ThalisAI: modelos de pixel art.
*   [nlohmann/json](https://github.com/nlohmann/json): JSON para C++.
