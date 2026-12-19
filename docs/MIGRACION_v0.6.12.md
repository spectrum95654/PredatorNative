# PredatorNative v0.6.12 — migración al motor gráfico

Base: PredatorNative v0.6.11 y GDIEngine v0.9.18 (ZIP de referencia). Publicar primero GDIEngine en main; el consumidor conserva FetchContent de main, sin incorporar una copia del motor. El módulo estático `composite` se añade a la selección existente. No se modifica GDIEngine en esta versión.

## Cambios

1. CPU: `paint_readonly_value` y `readonly_value_colors` sustituyen la paleta, el marco y el pintado local. Los estados y lecturas se determinan en la aplicación. Se conservan los HWND ocultos y la lógica de presets.
2. Mezclador: `create_slider_row`, `slider_row_layout`, `layout_slider_row` y `paint_slider_row`; IDs originales, seis slots como máximo, geometría de 56 DIP por fila. Los recursos HICON propios se gestionan mediante `IconOwner`; la adquisición por ruta sigue en el host. Sin caché global.
3. Actualización: `sync_native_slider`, `set_native_text`, `set_native_enabled` y `set_native_visible` sustituyen los setters redundantes de los paneles migrados. El popup invalida filas y valor del micrófono solo cuando cambian. No se introducen temporizadores.
4. Lista: `audio_visual::plan` adapta identificadores de sesión nuevos a identidades visuales usando la misma función de coincidencia que la recuperación de audio; llama `reconcile_list_rows` de GDIEngine. Aplica el orden, ancla y foco conservables; no restaura volúmenes cacheados. Un cambio de endpoint reinicia el ancla. La recuperación temporal de 3 s y las notificaciones COM de v0.6.11 se mantienen. El foco se restaura solo para una fila visible y habilitada; el slider con captura se libera si cambia su destino o deja de ser editable.
5. Tarjetas: `DrawContext::panel(r,8)` conserva superficie y diámetro de esquinas de Controles. Las posiciones de los hijos y textos propios siguen siendo responsabilidad de PredatorNative.
6. Créditos: `show_about_popup` recibe textos y callback del emblema. El motor administra fuentes, composición, cierre y dimensiones; la altura y colores del emblema pueden diferir ligeramente de la composición anterior. Se mantiene el ancho de 373 DIP y el título con versión.
7. PCM: la etiqueta STATIC mantiene el fondo de la tarjeta mediante `native_control_colors` y `SS_CENTER` con `set_native_text`. No se añade una subclase pintada con fondo general de ventana, para evitar un rectángulo de color distinto en el tema oscuro.
8. Compatibilidad: Controles utiliza `NativeHostKind` directamente y Audio avanzado y créditos usan cabeceras explícitas. `dark_ui.hpp` se conserva para los demás paneles que aún usan sus adaptadores y selección de tema; no se fuerza una migración ajena a estos nueve puntos.

## Validación y límites

17/17 pruebas portables C++ con GCC Release, incluido el nuevo test de reconciliación visual por identidad real de GDIEngine: sustitución de instancia, coincidencia exacta antes de alias, ancla eliminada, foco, lista vacía y claves duplicadas. Pruebas de formato PCM, recuperación y modelo espacial existentes conservadas. La compilación MSVC, ajuste de fuentes y DPI, comportamiento de foco/captura, consumo y repintado real requieren Windows. Sin pruebas reales de hardware ni cambios publicados a GitHub.

Pruebas sugeridas en PHN16-73: CPU bloqueado claro/oscuro, PCM alineado, cambios OFF/Sonic/DTS, desplazamiento del mezclador con más de seis sesiones, iconos y volumen reales, cierre de popup y créditos, suspensión y reanudación. No forzar cambios de hardware para validar la interfaz.

Archivos eliminados: ninguno.
