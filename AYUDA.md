# Spriter Tools

Menú para arrancar y apagar los proyectos de `C:\dev\spriter-tools` desde una sola terminal.

## Secciones

- **Servicios**: lista de servicios con su estado, puerto y mensaje. Selecciona una fila y usa los botones (o el drawer) para arrancar, apagar, reiniciar o probar.
- **Logs**: elige un servicio y mira su salida en vivo.
- **Sistema**: GPU, VRAM y espacio en disco.
- **Perfiles**: guarda qué servicios estaban encendidos con un nombre y restáuralos después con un click.
- **Ayuda**: este documento.

## Atajos

| Tecla | Acción |
|---|---|
| Tab / Shift-Tab | mover el foco |
| Flechas / h j k l | navegación espacial |
| Enter / Espacio | activar |
| Ctrl+K | paleta de comandos |
| F5 | actualizar estados |
| F8 | apagar todo |
| Esc | cerrar diálogo/paleta o salir |

## Reglas

- Solo un motor de imagen encendido a la vez (A1111, ComfyUI AssetsMaker o ComfyUI Pixel Art).
- Ollama nunca se apaga desde el menú; si está caído aparece el botón para iniciarlo.
- Cada apagado termina el árbol completo de procesos del servicio.
- Los servicios ya encendidos se recuperan al reabrir el menú (pidfiles en `pids/`).

## Puertos

| Servicio | Puerto |
|---|---|
| sprite-sheet-generator | 5173 |
| A1111 | 7860 |
| ComfyUI AssetsMaker | 8188 |
| ComfyUI Pixel Art | 8189 |
| Ollama | 11434 |
