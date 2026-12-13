# Auditoría técnica — PredatorNative v0.5.85

Base exacta: ZIP completo v0.5.84. Cuatro puntos incorporados en código. No se alteran protocolos de hardware ni mecanismos de seguridad térmica.

## Implementación y auditoría posterior

- Apertura: `WM_SHOWWINDOW` puede ocurrir antes de que `IsWindowVisible` sea cierto. Se difiere el trabajo dependiente de visibilidad a un mensaje Win32 propio, también solicitado al finalizar `ShowWindow`. Se agrupan solicitudes pendientes, no se crean temporizadores. Se conserva el temporizador de Refrigeración; primera lectura de estado antes de habilitar operaciones. Se elimina el salto prematuro cuando el apartado inicial es RGB y la segunda solicitud inicial de brillo. La recuperación desde Hotkeys sigue en RAM.
- Reloj: sustituye los ComboBox del rango, incluido el que no tenía despacho de `WM_DRAWITEM` en Refrigeración. Ambos paneles comparten menú, icono, formato de rango y búfer. Menú nativo marcado (ocho intervalos, 5 min por defecto). El reloj directo ocupa la fila de la leyenda y recupera 30 px de gráfica; en Térmico permanece accesible con ambas vistas. El menú no cambia la altura ni el control de ventiladores.
- Historial: 3602 entradas por sensor, marcas monotónicas de 32 bits relativas y valores de 16 bits; tres series, aproximadamente 63.5 KiB en total, sin asignaciones por muestra. Se busca el inicio visible por búsqueda binaria. En el dibujo se agrupan muestras de la misma columna, conservando primera, última, mínimo y máximo en orden temporal; no se conectan tramos separados por datos ausentes. Diez divisiones si las etiquetas caben, cinco en caso contrario. Los rangos largos muestran solo los datos realmente disponibles. No se aumenta el sondeo. Se conserva el tiempo real de cada lectura (en modos directos se alternan cinco canales, por lo que no hay una muestra por segundo de cada sensor).
- Foco: `[Cooling] CloseOnBlur=0/1`, por defecto 0. Se actualiza al importar preferencias y se preserva al guardar otros ajustes. La normalización inicial del INI antiguo puede escribir la nueva clave una vez con respaldo; no se escribe por cada muestra o cambio de foco. Se agrupan WM_ACTIVATE y WM_ACTIVATEAPP y se comprueba nuevamente el foco antes de cerrar; se excluye el menú del reloj y los diálogos protegidos. El resto de apartados conserva cierre al perder el foco. No se deshabilitan cierre explícito (incluido Alt+F4, cierre por acción del residente) ni suspensión/seguridad. Se conserva el estilo topmost anterior.
- X D: área 44x34, contorno visible 34x32, radio 8, trazo 1.5–1.6 px, colores aprobados normal/hover/presionado. TrackMouseEvent y subclass nativo; ningún timer nuevo. Sin modificación del ICO/trayicon.
- Limpieza: retiradas `fill_ranges`, `select_range`, `read_range`, sincronizaciones repetidas de ComboBox y wrapper `settings_panel::cooling_interval_ms` (se usa el modelo directamente). Se evita reescribir ayudas cuando no cambian. Se revisaron referencias textuales de encabezados y usos del selector antiguo; no se encontró archivo completo cuya retirada estuviera justificada. No es una prueba exhaustiva de código muerto a nivel de binario/linker Windows.

## Validación

GNU C++ 14.2.0, CMake con `PREDATOR_PROTOCOL_TESTS_ONLY=ON`: 13/13 suites CTest aprobadas. Pruebas ampliadas: capacidad/rotación de historial, búsqueda temporal, rangos y política de foco por apartado, persistencia y recuperación de preferencia inválida. La UI Win32/GDI y el hardware requieren compilación MSVC x64 y pruebas físicas. Probar apertura directa desde cada apartado guardado, menú y clic externo con preferencia en ambos estados, cambio de rango y comportamiento de X. No se han medido CPU/RAM del proceso en Windows. Se conserva limitación de normalización de claves INI desconocidas de la versión base.

---

# Auditoría técnica — PredatorNative v0.5.84

Base: ZIP completo v0.5.83. Se han incorporado cuatro puntos. No se han cambiado los comandos del EC ni la semántica de control térmico o perfiles de energía.

- Brillo del botón de perfiles: eliminado bloqueo incondicional de los controles; los cuatro efectos admitidos se envían por A4. El protocolo ya trata Directo/Estático a cero como apagado y conserva el color guardado. Los niveles intermedios de esos dos efectos requieren confirmación física.
- Navegación: un entero en el proceso residente, consultado al abrir la interfaz y actualizado al cambiar de apartado principal. No se escribe en disco; si no responde el residente en el límite de 150 ms se conserva la apertura normal. No se restauran acciones de hardware.
- Refrigeración: 513 px lógicos de panel (40 de selector + 446 de contenido térmico + 27 de área de mensajes). Se conserva el espacio de avisos sin alterar la altura al cambiar de estado. Historial de 1/5/10/15 minutos, 902 entradas por sensor, marcas temporales monotónicas con offsets de 32 bits y temperaturas de 16 bits. Capacidad aproximada 16 KiB, propiedad de la GUI; se pierde al cerrarla. Las temperaturas se registran únicamente cuando hay resultados de los monitores existentes. En Térmico se utiliza la marca publicada por el trabajador para evitar duplicados y se conserva el monitor de seguridad de 1 s ya existente (el intervalo de curva gobierna la reducción de velocidad, no el periodo de seguridad). No se añaden lecturas ni temporizadores. Los periodos interrumpidos o muestras ausentes producen discontinuidades. La gráfica de curvas sigue mostrando consignas, no RPM inferidas. El selector de vista es exclusivamente visual.
- Iluminación: 540 px lógicos de altura cliente (ver modelo `rgb_height`); la vista previa ocupa el espacio no utilizado por filas de velocidad, dirección o color. Se conserva el selector lateral. Se usa la geometría del emblema de `app.svg`, sin modificar el ICO. Colores de efectos sin selector son ilustrativos y estáticos, no lectura del LED.

## Limpieza posterior

- Eliminadas las etiquetas/campos de temperatura de las tarjetas directas y su caché `cooling_readings`; la temperatura se registra directamente en el historial. Las RPM solo actualizan su propio control cuando llega una nueva lectura de ese canal.
- Eliminada la función antigua `cooling::panel_height(bool)` y su prueba de altura variable; ahora el layout se calcula con constantes compartidas.
- Eliminada la lógica anterior de cambiar la altura térmica según el texto de estado; los avisos conservan un área fija. Retirada la inclusión innecesaria de `settings_panel.hpp` en el panel térmico.
- Eliminada la segunda llamada de ajuste de ventana al navegar a RGB, la reconstrucción del layout RGB en `fit_window` y la notificación de apartado al residente al cambiar únicamente de destino RGB. No se reinicia el monitor térmico si ya está armado. Se evita actualizar el historial con la misma marca de tiempo; las líneas se agrupan por tramos GDI, sin asignación de memoria por muestra.
- Se revisaron las referencias de encabezados y el manifiesto CMake. No hay eliminación de archivos completos justificada en esta revisión. Se conservan recursos de iconos y rutas de recuperación/seguridad.

## Validación

CMake `PREDATOR_PROTOCOL_TESTS_ONLY=ON`, GNU C++ 14.2.0: 13/13 suites CTest aprobadas. Pruebas nuevas/ampliadas: geometría RGB constante en combinaciones de controles, tamaño y desbordamiento del búfer, muestras repetidas y discontinuidades, y codificación del brillo del botón en los cuatro efectos. El entorno no contiene MSVC ni Windows SDK, por lo que la UI GDI, IPC y hardware no se han compilado o ejecutado aquí. Se requiere compilación x64 y validación física en PHN16-73, incluida la altura real a 96 DPI, el brillo intermedio, las transiciones térmicas y la medición de CPU/RAM. En pantallas con área de trabajo insuficiente se mantiene el límite de altura de Windows existente. La limitación anterior de normalización de claves INI desconocidas con respaldo permanece sin cambios.

---

# Auditoría técnica — PredatorNative v0.5.83

## Alcance y resultados

Base: ZIP fuente v0.5.82. Fusión del panel de refrigeración y térmico, no del protocolo ni del trabajador bajo demanda. Se mantienen protecciones, curva estrictamente ordenada, temperaturas, cuantización, histéresis, persistencia y exclusión del hardware. El cuarto modo abre el editor; Iniciar/Detener son acciones explícitas dentro de los ajustes, como medida de continuidad con el comportamiento anterior. La gráfica se adapta al espacio, mantiene los ejes y muestra las consignas aceptadas. El paso de térmico activo a otro modo espera la parada y verifica AUTO una vez; si no se confirma no aplica ese cambio. La vista RGB representa los colores configurados y no requiere lecturas nuevas.

## Limpieza

- Retirado `include/predator/osd_events.hpp`: encabezado agrupador sin consumidores en código, pruebas o CMake.
- Eliminado el parser, estructura y serialización de posición de ventana que se descartaba al cargar/guardar; se reconoce e ignora la sección antigua `[Window]` sin cambiar el esquema 2.
- Eliminados los parámetros de layout de CPU obsoletos en Sistema y funciones de prueba duplicadas de modos/propiedad térmica, sustituidas por los modelos usados en producción.
- Eliminada la rama de estado térmico 5 del panel, sin emisión en el trabajador actual; se preservan los avisos reales y la recuperación AUTO.
- Reducidas actualizaciones repetidas de navegación, controles de brillo, sincronización de teclado RGB y visibilidad de Refrigeración. Conservadas las esperas bloqueantes, los monitores necesarios y el ciclo de seguridad térmica.
- Se conserva `app.svg` como diseño editable y `app.ico` sin cambios; no se eliminan módulos de hardware por falta de referencias estáticas suficientes.

## Verificación y límites

CMake con `PREDATOR_PROTOCOL_TESTS_ONLY=ON`, GNU C++ 14.2.0, Release: 13/13 pruebas CTest aprobadas. Se comprobaron la geometría adaptable y las guardas del monitor y salida térmica, además de la normalización de coordenadas antiguas. Las pruebas portátiles no compilan ni ejecutan los controles Win32, ni validan WMI/HID físico. Pendientes: MSVC x64, apariencia DPI, transición real desde Térmico, curvas, RGB, medición CPU/RAM. No se han añadido temporizadores, residentes ni consultas periódicas; existe una única verificación de AUTO al salir de control térmico activo. Se mantiene la limitación previa del INI: normaliza claves desconocidas con respaldo.

---

# Auditoría técnica — PredatorNative v0.5.82

Base comprobada: PredatorNative_v0.5.81_source.zip. Autor: Abel Elias Ledo Amachi.

## Implementación de los 13 puntos

| Punto | Cambio en código |
|---:|---|
| 1 | Cliente de 618 y contenido de 586 px; modelo compartido; Perfiles y Refrigeración ampliados, Térmico y RGB ajustados; Sistema y Energía CPU ya eran de ancho completo. |
| 2 | `[Cooling]` en esquema 2: CpuSpeed, GpuSpeed, ManualMask; guardado tras aceptación WMI y recuperación al seleccionar Personalizado. Exportación/importación por el INI único. |
| 3 | Tarjetas CPU/GPU en paralelo; temperatura/RPM en una fila, velocidad y edición inline, AUTO independiente. |
| 4 | Térmico en dos columnas, controles inline y gráfica de 586 px (eje útil ampliado de 420 a 518 px). Conserva transformación inversa del ratón y límites de curvas. |
| 5 | Eliminado mensaje normal de desactivación y reserva vertical; altura de estado solo si hay texto. |
| 6 | Efecto/brillo en paralelo, velocidad/dirección condicionales y zonas horizontales; sin cambiar efectos. |
| 7 | Navegación 40 px, botones 96 x 66 px. |
| 8 | Geometrías GDI C (velocímetro, ventilador, termómetro, sol, chip, sliders). |
| 9 | Ciclo fijo, una fila de cinco casillas y Eco automático en línea. |
| 10 | Tarjeta de 96 px con icono de 36, fuentes 22/20, iconos técnicos de 32 y origen CA/PD/batería. Referencias GPU no medidas en batería/PD: guion; sin inferir carga efectiva. |
| 11 | Perfil U, botones 114 x 60 px y símbolo 34 px. |
| 12 | Fuentes GDI compartidas Segoe UI 13 px, encabezados seminegrita; ayuda gris 11 px; indicadores 22 px y batería 20 px. Menús del sistema conservados. |
| 13 | OSD U/H, dibujo vectorial común. Dimensiones, tiempos, posición, comportamiento y recurso ICO sin cambios. Curvas SVG de prototipo aproximadas con curvas/polígonos GDI enteros. |

## Auditoría posterior

- CPU: retirado el lector/escritor legado de cuatro campos; solo se mantiene la ruta de 26 campos, con orden seguro de límites compartido y arreglos fijos en lugar de dos vectores dinámicos. Se sustituyó la prueba del camino obsoleto por la del orden real.
- Perfiles: eliminado estado, mapa, contenedores y manejador del encabezado expandible; referencias numéricas centralizadas en un único modelo comprobable; retirados formateadores textuales antiguos.
- Refrigeración: eliminada creación duplicada de fuentes; solo se modifica el texto de temperatura cuando cambia y se recalcula la altura si cambia el modo. Rama de errores de lectura que exigía simultáneamente `request` y `!request` retirada. No se altera el muestreo secuencial de sensores.
- RGB: las lecturas A0 de brillo/temporizador no copian la configuración RGB completa ni sustituyen las preferencias; la lectura de brillo no actualiza sliders si el valor no cambia; no se reescribe el INI al cerrar si todas las operaciones fueron guardadas. Se conserva reintento de persistencia tras fallo y el guardado antes de exportar si hay cambios pendientes.
- Térmico: no reinicia monitor en llamadas duplicadas al mostrar un panel ya visible; no reescribe el mismo mensaje ni reserva espacio de estado vacío. Se mantienen supervisión y recuperación de seguridad, incluso ante datos inválidos.
- Sistema: no actualiza controles ocultos por cada cambio de disponibilidad de un trabajo de otro apartado. Conserva eventos de batería y confirmaciones.
- Archivos: no se elimina ningún archivo completo. `app.svg` no está enlazado al ejecutable pero es el original editable del icono; se conserva. `app.ico`, `hotkeys_host.cpp`, todos los módulos de protocolos/firmware y el instalador se conservan. No se detectó evidencia suficiente para retirar bibliotecas enlazadas a los objetivos de CMake.
- Ciclos conservados: residente bloquea en `MsgWaitForMultipleObjectsEx(INFINITE)`; no es espera activa. Brillo cada segundo únicamente en teclado visible; lectura refrigeración solo en vista visible; Térmico usa el intervalo configurado y protecciones, y el monitor visual solo con su panel visible. No se añaden temporizadores ni consultas hardware.

## Decisiones y límites

- Si no hay preferencias Cooling antiguas se preserva el valor inicial previo de 100/100 y ambos manuales; no se escribe firmware al migrar. Si ambos switches de canal pasan a AUTO el firmware entra en AUTO global y se conserva el último ajuste personalizado no vacío. Las velocidades aceptadas por WMI no constituyen lectura física de RPM ni confirmación independiente del EC.
- La tarjeta muestra rangos GPU de referencia a una decimal para caber en el diseño compacto; datos experimentales originales mantienen toda su precisión en `profile_reference.hpp`. El porcentaje no afirma que la batería se esté cargando; el modelo de perfil no proporciona ese estado.
- La migración existente de INI normaliza secciones conocidas y respalda el original; la preservación literal de claves/secciones desconocidas **no está implementada** en el decodificador heredado. No se modificó esa política en esta revisión visual y de limpieza.
- No se ha compilado con MSVC/Windows SDK en este entorno Linux. No hay pruebas de interfaz real, medición de RAM/CPU, ni aceptación en el PHN16-73. La geometría y tamaños propuestos deben comprobarse físicamente, incluidos los estados de ambos AUTO, RGB, OSD y DPI. No se certifica el funcionamiento del hardware.
- Pruebas portátiles: CMake Release con `PREDATOR_PROTOCOL_TESTS_ONLY=ON`; 13/13 CTest aprobadas (incluyen persistencia Cooling, geometría común OSD/perfiles, orden CPU, layout RGB y seguridad térmica). Estas pruebas no compilan ni ejecutan código Win32.

## Auditoría histórica v0.5.81

# Auditoría técnica — PredatorNative v0.5.81

Base: ZIP completo v0.5.80. Autor Abel Elias Ledo Amachi.

| Punto | Implementación / decisión |
|---|---|
| 1 | Temporizador booleano; trama A0 conserva campos exigidos por protocolo, confirma solo el campo solicitado. |
| 2 | Brillo cada 1 s solo teclado visible, conserva último dato válido. |
| 3 | Sin detección específica de cambios externos RGB/fans; conserva mutex y recuperación AUTO. |
| 4 | Cancelado: temperaturas estrictamente crecientes. |
| 5 | Límite 80 % sin precondición de calibración. |
| 6 | USB OFF/10/20/30; OFF conserva byte de trama conocido 30, no umbral de configuración. |
| 7 | NVIDIA sin Device ID fijo; detección operativa. |
| 8 | Energía CPU, nueve perfiles, 26 parámetros, API Windows, dos personalizados. |
| 9 | INI sin topes artificiales, esquema global 2 y migración. |
| 10 | Conserva excepción RGB manual; restauración silenciosa y lectura conserva último valor. |
| 11 | A2/A4 directo con capacidades conocidas; pendiente prueba física. |
| 12 | Cerrado sin cambios: MUX capacidades 7. |
| 13 | Perfil: una lectura tras escritura; ACK desconocido no invalida estado correcto. |
| 14 | Recuperación tolerante, respaldo de original antes de regenerar. |
| 15 | MUX: una lectura de modo tras escritura. |
| 16 | Esperas largas 100 ms, restauración y esperas cortas conservadas. |
| 17 | Calibración sin mínimo energético ni bloqueo por límite, EC administra; CA recomendado. |
| 18 | Eliminación de relecturas y validaciones redundantes, conserva límites básicos. |
| 19 | Cliente 618 px a 96 DPI. |
| 20 | Cancelado: menú tray intacto. |
| 21 | Sexta pestaña compacta; elimina antiguo bloque CPU de Sistema. |
| 22 | Sistema dos columnas y telemetría compacta. |
| 23 | Exportación/importación INI y respaldo; no escribe hardware automáticamente. |
| 24 | Iconos vectoriales GDI reutilizados en botones/encabezados. |

## Validación y límites

13/13 pruebas portables CTest. No se dispone de MSVC/Windows SDK ni PHN16-73 para aceptación. Probar compilación x64, navegación y DPI, importación/respaldos, A0 y los tres destinos RGB, confirmaciones a 100 ms, USB OFF, calibración con Cargador CA y control térmico. Los presets CPU son experimentales; verificar clases de eficiencia reales, persistencia y consumo. Clase 2 no se modifica. No se afirma que el firmware acepte todas las escrituras. Si A2/A4 directo falla, recuperar solo consultas necesarias. Los archivos con esquema 2 pueden ser incompatibles con versiones previas. Sin cambios en la interpolación de curva ni comandos del tray. No se agregan procesos residentes.

## Auditoría anterior (histórica)

# Auditoría técnica — PredatorNative v0.5.80

Base: ZIP completo v0.5.79 aportado por el autor Abel Elias Ledo Amachi.

## Alcance

Ocho puntos de revisión energética: RGB (incluidos brillo/temporizador A0 y restauración), Overdrive, MUX, POST, límite 80 %, configuración USB, perfiles y fuentes de alimentación. Retiradas todas las referencias de producción a require_ac50 y la función auxiliar de política anterior profile_allowed. Se conservan los mutex, comprobaciones de HID/WMI, confirmaciones de escritura, calibración y umbrales de funcionamiento de carga USB.

La política usa únicamente AC, Battery y UsbPd. EC 00 con Windows conectado se interpreta como USB-C PD no reconocido; confirmar físicamente. Valores de lectura inválidos se tratan como error, no como un cuarto estado. No se permite Turbo si no se confirma CA. Eco automático por eventos en el residente Hotkeys, sin proceso ni polling adicional; temporizador de una ejecución para agrupar eventos y worker breve existente. El umbral se guarda en el INI, 60 por defecto; 0 desactiva. Eco permanece al superar el umbral; selección manual Equilibrado bajo el umbral puede ser reemplazada en un evento posterior. El perfil incompatible al cambiar fuente se corrige a Eco o Equilibrado. El cambio de perfil no altera otros módulos.

## Validación

Compilación portable GCC mediante CMake y 13/13 pruebas CTest aprobadas. Se verificó decodificación de 65 536 combinaciones de bytes EC/Windows, política de perfiles, umbral Eco, preferencias anteriores/nuevas y pruebas existentes. No se compiló el ejecutable Win32 con MSVC ni se realizó aceptación física. No se ha confirmado que la retirada de restricciones resuelva el fallo RGB. No se alteraron las validaciones ENE ni los protocolos de ventiladores.

## Pruebas físicas pendientes

1. Compilar VS 2022 x64; verificar UI y selección de umbral, conservar INI previo.
2. RGB/A0 y restauración con batería, USB-C PD y Cargador CA; comprobar tres destinos, efectos y temporizador.
3. Probar Overdrive, POST, USB, límite y MUX (sin carga exigente y respetando reinicio); comprobar aceptación del firmware.
4. Verificar perfiles en las tres fuentes, Turbo con CA por debajo de 50 %, Eco a 59/60 % y umbral personalizado; transición y reanudación; no modificar RGB/ventiladores. Confirmar EC 00 con Windows conectado, y transiciones CA/PD.
5. Comprobar consumo y ausencia de actividad periódica nueva; validar errores de lectura y eventos rápidos.

## Diferencias exactas respecto a v0.5.79

Total: 123 archivos. Modificados: 30. Nuevos: 0. Eliminados: 0.

- `CHANGELOG.md`
- `CMakeLists.txt`
- `README.md`
- `apps/PredatorSettings/hotkeys_host.cpp`
- `apps/PredatorSettings/hotkeys_model.hpp`
- `apps/PredatorSettings/hotkeys_panel.hpp`
- `docs/ARCHITECTURE.md`
- `docs/AUDIT.md`
- `docs/USER_GUIDE.md`
- `include/predator/platform.hpp`
- `include/predator/power_protocol.hpp`
- `include/predator/profile_cycle.hpp`
- `include/predator/profiles.hpp`
- `include/predator/protocol.hpp`
- `src/battery.cpp`
- `src/display.cpp`
- `src/keyboard.cpp`
- `src/lighting.cpp`
- `src/mux.cpp`
- `src/platform.cpp`
- `src/power_protocol.cpp`
- `src/profiles.cpp`
- `src/protocol.cpp`
- `src/usb.cpp`
- `tests/button_tests.cpp`
- `tests/consolidation_tests.cpp`
- `tests/power_osd_tests.cpp`
- `tests/preferences_tests.cpp`
- `tests/protocol_tests.cpp`
- `tests/settings_app_tests.cpp`
