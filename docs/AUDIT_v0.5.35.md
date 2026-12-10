# Auditoría estática — PredatorSense Native v0.5.35

Base: ZIP completo v0.5.34 (155 archivos), no una reconstrucción. Objetivo: mantener C++17/Win32 AMD64, comportamiento de hardware y bajo consumo. No se modificaron tramas HID/WMI, límites de seguridad, perfiles disponibles, persistencia, ni frecuencias de monitorización de producción.

## Hallazgos y acciones

| Hallazgo | Acción |
|---|---|
| `BS_AUTOCHECKBOX` cuadrado en instalador y ciclo de perfiles | Dibujo GDI compartido con `SetWindowSubclass`, radio de esquinas de 3 px lógicos y marca de verificación; se mantiene control real, BM_GETCHECK/SETCHECK, clic, tecla Espacio, foco y accesibilidad del control. No hilos, timers ni frameworks nuevos. Si el subclass no se instala, conserva control estándar. |
| Instalador sin escalado explícito | Conciencia DPI de sistema y tamaños/Segoe UI escalados. No se incorpora manejo dinámico per-monitor; probar 100/125/150/200 %. |
| Redeclaración de `p` dentro del bloque `--uninstall-copy` | Renombrar el handle de proceso a `previous`; capturar errores de creación de controles en WM_CREATE. |
| CMake declaraba 12 ejecutables de prueba siempre | `tests/CMakeLists.txt`, opciones explícitas y OFF por defecto en producción. Las pruebas no se enlazaban con el ejecutable original; la corrección evita compilaciones accidentales y contaminación futura. |
| `predator_controller` declaraba una dependencia del OSD PNG histórico aunque el residente dibuja su propio OSD | Quitar esa dependencia y cambiar el include del host a `osd_protocol.hpp`. OSD PNG/WIC, catálogo de recursos, telemetría histórica y módulo de diagnóstico de energía se habilitan según opciones de desarrollo. No se elimina el código de investigación. |
| Funciones de diagnóstico del botón mezcladas con el listener de producción | `src/button_diagnostics.cpp` y `button_logic.cpp` solo se incorporan a la biblioteca Windows si se pide diagnóstico. Tests portables siguen compilando su lógica independiente. El dispatcher histórico que exige el siguiente perfil AC ahora llama `cycle_profile_on_ac`, en vez del ciclo con filtros que podía saltar perfiles y fallar después de escribir. El residente conserva su ciclo por máscara. |
| XML de tareas, SID, conexión COM y escapado duplicados | `apps/common/task_scheduler.*` utilizado por instalador y GUI. Tareas conservan nombres por SID, token interactivo, nivel elevado, delay RGB de 10 s, límite RGB de 2 min, Hotkeys sin límite, inicio con batería y política IgnoreNew. Los scripts existentes son herramientas manuales, no dependencias. |
| Versión repetida en código y CI | CMake genera `predator_version.hpp`. GUI, bandeja, créditos, diagnóstico e instalador toman la misma versión; CI lee cabecera para nombrar artefactos. README/CHANGELOG conservan referencias históricas. |
| Reintentos de teclado delimitados implícitamente con índice mágico | Límite derivado del tamaño del arreglo de demoras. Se conserva un único SetFeature y hasta tres GetFeature; 20/40/60 ms. |
| Redibujados y visibilidad redundantes de las casillas y controles plegados | Actualizar casilla solo si cambia su estado o habilitación. Evitar mostrar hijos de secciones que se ocultarían inmediatamente. |
| Temporizador de transición del residente podía dejar botón bloqueado si SetTimer fallaba | Estado de transición depende del éxito de SetTimer; se conserva la notificación del residente. Usar constante de mensaje del panel en lugar de repetir WM_APP+2. |
| Separador adicional superpuesto a encabezado Batería | Retirar divisor en y=282; el encabezado ocupa y=256..286. |

## Dependencias y bucles

Revisión estática de 105 archivos .cpp/.hpp/.h en apps/src/include/tests/tools (no respaldo histórico) y de 41 nodos del grafo textual de enlaces declarados (incluye pruebas y diagnóstico). No se encontraron ciclos de inclusión local resolubles ni dependencias cíclicas en el grafo declarado. Esto no sustituye un análisis exhaustivo de todos los caminos de ejecución o dependencias del SDK. Producción alcanza 22 bibliotecas propias; los cuatro módulos de investigación quedan excluidos de la configuración normal. Las 26 bibliotecas siguen en las fuentes.

- Bucle de ventana GUI y receptor Hotkeys: `MsgWaitForMultipleObjectsEx(INFINITE)`; en reposo esperan mensajes o handles. No se reemplazó por sondeo.
- COL06: lectura overlapped, espera bloqueante cancelable. Raw Input, audio y touchpad reaccionan a eventos.
- Cooling: un sensor por turno, intervalo 1000 ms, solamente con módulo visible y no minimizado; conserva la rotación de cuatro canales. Sin supervisor térmico añadido.
- Batería: refresco por eventos y sección visible, agrupado a 500 ms. RGB: agrupación de ediciones 300 ms. OSD: duración 1000 ms. Temporizadores de una sola operación; no son sondeo permanente.
- Instalador: espera cooperativa acotada (100 x 100 ms) para cerrar GUI/residente. No permanece residente. No se elimina la espera porque destruir instancias en plena operación puede perder preferencias.
- WMI y HID: enumeraciones terminan por fin de elementos o error; los retardos existentes de verificación y guardas de hardware se mantienen. WMI ExecMethod puede bloquear según proveedor; no se promete timeout global ni ausencia de bloqueos bajo fallo del driver.
- Mutex global de hardware: adquisiciones anidadas desde el mismo hilo son recursivas en Win32; preservan atomicidad de las operaciones agrupadas. No se eliminan sin verificar todas las transacciones.

## Validación y alcance

- GNU C++ 14.2.0, Linux, CMake, Release: 12/12 pruebas portables pasadas (0 fallos). Resultado en TEST_RESULTS.txt.
- Verificación estática: graph CMake, inclusiones locales, aislamiento de los tests/diagnóstico, comprobación de ZIP diferencial byte a byte.
- No se dispone de MSVC/Windows ni del PHN16-73 en este entorno. No se ha compilado ni ejecutado el instalador o la GUI, ni medido tamaño PE, CPU, RAM o latencia. El porcentaje de reducción de binario es desconocido; el enlazador ya podía descartar objetos no referenciados en v0.5.34. No afirmar reducción medida.
- Pendiente: compilar GitHub Actions, validar casillas (mouse/teclado/lector de pantalla/estado deshabilitado/DPI), instalación limpia, actualización y desinstalación, tareas e inicio de sesión, perfiles, RGB, Cooling, CPU y batería. Persisten pendientes anteriores: Copilot, POST sonoro, MHz y comportamiento físico tras suspensión. Mantener las guardas de hardware.
- El instalador continúa siendo no transaccional. No se refactorizaron masivamente protocolos comprobados ni se borraron archivos históricos; se prioriza reducir riesgo de regresión.

## Compilación

Producción: `cmake -S . -B build -G "Visual Studio 17 2022" -A x64` y `cmake --build build --config Release --target PredatorSenseNative_Setup_x64 --parallel`.

Pruebas portables: `cmake -S . -B portable -DPREDATOR_PROTOCOL_TESTS_ONLY=ON -DCMAKE_BUILD_TYPE=Release`, `cmake --build portable --parallel`, `ctest --test-dir portable --output-on-failure`.

Diagnóstico opcional en Windows: configurar un directorio distinto con `-DPREDATOR_BUILD_DIAGNOSTICS=ON`; compilar `--target predator_diag`. Para pruebas junto con Windows usar `-DPREDATOR_BUILD_TESTS=ON` y ejecutar `ctest --test-dir build -C Release`. Ningún binario de prueba o diagnóstico se incluye en los artefactos de distribución.
