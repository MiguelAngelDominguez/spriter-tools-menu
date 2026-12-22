#pragma once

#include <string>

// Elimina secuencias de escape ANSI/CSI (colores, reportes de mouse, OSC, etc.)
// y caracteres de control no imprimibles, conservando saltos de línea y tabs.
std::string limpiar_secuencias(const std::string& texto);
