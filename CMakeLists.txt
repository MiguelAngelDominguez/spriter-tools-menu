cmake_minimum_required(VERSION 3.24)
project(SpriterMenu LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

# RTXUI fijado a una versión exacta para evitar cambios inesperados de API.
FetchContent_Declare(
  rtxui
  GIT_REPOSITORY https://github.com/ArthurSonzogni/RTXUI.git
  GIT_TAG        v0.1.5
)
FetchContent_Declare(
  json
  GIT_REPOSITORY https://github.com/nlohmann/json.git
  GIT_TAG        v3.11.3
)
FetchContent_MakeAvailable(rtxui json)

# Lógica compartida entre el menú y los tests.
add_library(spriter-core STATIC
  src/infra/configuracion.cpp
  src/infra/instancia_unica.cpp
  src/infra/rutas.cpp
  src/infra/almacen_pids.cpp
  src/infra/sistema.cpp
  src/infra/texto.cpp
  src/infra/verificador_red.cpp
  src/infra/lanzador_procesos.cpp
  src/modelo/servicio.cpp
  src/modelo/servicio_proceso.cpp
  src/modelo/perfiles.cpp
  src/modelo/gestor_servicios.cpp
)
target_include_directories(spriter-core PUBLIC src)
target_link_libraries(spriter-core PUBLIC nlohmann_json::nlohmann_json winhttp ws2_32 shell32 iphlpapi)

add_executable(spriter-menu src/main.cpp)
target_link_libraries(spriter-menu PRIVATE spriter-core rtxui)

if(MSVC)
  target_compile_options(spriter-menu PRIVATE /utf-8)
endif()

# La configuración y la ayuda viven junto al ejecutable (rutas resueltas desde él).
add_custom_command(TARGET spriter-menu POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory
          ${CMAKE_CURRENT_SOURCE_DIR}/config
          $<TARGET_FILE_DIR:spriter-menu>/config
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          ${CMAKE_CURRENT_SOURCE_DIR}/AYUDA.md
          $<TARGET_FILE_DIR:spriter-menu>/AYUDA.md)

# ---------- tests ----------
enable_testing()

add_executable(spriter-tests tests/test_modelo.cpp)
target_link_libraries(spriter-tests PRIVATE spriter-core rtxui)
add_test(NAME modelo COMMAND spriter-tests)

add_executable(spriter-ui-tests tests/test_ui.cpp)
target_link_libraries(spriter-ui-tests PRIVATE spriter-core rtxui)
add_test(NAME ui_headless COMMAND spriter-ui-tests)
