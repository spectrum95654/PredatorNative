# Auditoría técnica — v0.5.70

Autor y desarrollador: Abel Elias Ledo Amachi. Base: v0.5.69.

La matriz conserva los 52 criterios anteriores y añade los puntos 53–57. Se revisa el árbol y el alcance de los cambios; los criterios no afectados conservan el estado documentado en la revisión anterior. No equivale a una nueva certificación de todos los comportamientos nativos. La compilación y las pruebas físicas de Windows siguen pendientes.

**C:** conformidad comprobable en el árbol o alcance portable. **P:** implementación o revisión parcial, con comprobaciones pendientes. **V:** verificación no realizada en el entorno necesario.

| N.º | Estado | Evidencia y limitaciones |
|---:|:---:|---|
| 1 | C | Modos GUI, Hotkeys y restauración conservados; lectura A0 independiente. |
| 2 | C | No existe carpeta de herramientas históricas ni llamadas de producción a sus scripts. |
| 3 | C | No existe carpeta de respaldo; las referencias obsoletas se retiraron del historial. |
| 4 | P | Se conservan tareas por SID y nombres IPC; migración de la ruta del ejecutable pendiente de prueba en Windows. |
| 5 | C | CMake AMD64 MSVC para producción y modelos portables separados. Compilación portable verificada; enlace PE pendiente. |
| 6 | C | Cinco documentos activos, redacción técnica y referencias autocontenidas. |
| 7 | C | Doce suites, producción independiente de tests; se añaden casos de geometría y restauración. |
| 8 | P | Retiradas rutas de preferencias y diálogos propios obsoletos; no se garantiza ausencia de código muerto en Win32. |
| 9 | C | `.gitignore` limita salidas de compilación, IDE y configuración local; no excluye las carpetas fuente. |
| 10 | C | README actualizado al nombre y arquitectura vigentes. |
| 11 | P | CI usa nombres de entrega PredatorNative y conserva pruebas e inspección PE; ejecución remota pendiente. |
| 12 | P | Instalador con ruta/nombre nuevos, retirada de archivos y registro conocidos de la instalación anterior. Actualización, desinstalación y recuperación de fallos pendientes de prueba. |
| 13 | C | Esquema 1 estricto; valores predeterminados blanco estático 50 %. Se retira persistencia de posición y se conserva INI válido. |
| 14 | P | Se retiraron despacho de prueba y referencias de RAM sin consumidores de producción; dependencias CMake inspeccionadas. Queda confirmar importaciones/enlace real antes de retirar más bibliotecas. |
| 15 | P | Residente espera eventos y terminación de hilos; controles HID temporales; WMI de eventos APGe permanece por función. No se han medido CPU/RAM. |
| 16 | P | RAII en transporte y recursos, cancelación HID drena OVERLAPPED; existen capturas genéricas de excepciones y llamadas síncronas no acotadas. |
| 17 | P | `src/runtime.cpp` atiende suspensión, reanudación, desbloqueo y llegada HID; `hotkeys_host.cpp` programa recuperación. Sin validación física de carreras ni eventos perdidos. |
| 18 | P | Panel anclado, navegación Perfiles, selector lateral, mensajes y confirmaciones integrados; prueba visual y eventos de foco Windows pendientes. |
| 19 | V | Clang portable con -Wall -Wextra -Wpedantic sin advertencias detectadas; MSVC pendiente. |
| 20 | C | Historial actualizado con v0.5.70; redacción técnica de entradas históricas. |
| 21 | P | Nombre de producto y metadatos PredatorNative; PE pendiente de inspección. |
| 22 | V | 12 suites con GCC y Clang ASan/UBSan aprobadas; validación Win32 y física pendiente. |
| 23 | P | Se conserva separación A0/A4, capacidades y guardas; no se añaden comandos exploratorios. |
| 24 | P | Mutex global de hardware, mutex de INI y puertas de instancia; falta prueba de concurrencia de GUI/Hotkeys/restauración. |
| 25 | P | Perfiles, Refrigeración y Sistema se construyen al abrirlos; Iluminación es sección inicial. Latencia y RAM sin medir. |
| 26 | C | `write_changed` compara representaciones; `save_lighting` comprueba cambios antes de escribir. Regenerar INI inválido es deliberado. |
| 27 | P | WMI invalida caché ante error y HID se abre por operación; listener se recupera por llegada/desbloqueo. No hay garantía de recuperar toda pérdida sin evento posterior. |
| 28 | P | Sin restricción fija modelo/BIOS/fabricante. Se validan interfaces y capacidades. Ausencia de destino RGB no bloquea otros destinos; se devuelve fallo si persiste. GUI de capacidades parciales no certificada. |
| 29 | P | Rechazo de argumentos desconocidos, elevación explícita y /DYNAMICBASE /NXCOMPAT /HIGHENTROPYVA. No se ha auditado exhaustivamente el instalador elevado ni los permisos IPC. |
| 30 | C | Geometría compartida en C++ y recursos nativos; sin PNG de Acer ni biblioteca gráfica adicional. |
| 31 | C | CMake VERSION 0.5.70 genera versión y recursos. |
| 32 | P | Redacción y acentuación revisadas; renderizado y etiquetas Windows pendientes. |
| 33 | P | `apps/common/ipc_names.hpp`, enumeraciones y constantes de protocolo; máscara de destinos centralizada en `led_target_bit`. Otros identificadores locales se conservan. |
| 34 | P | Nombres IPC conservados, cierre y puertas de instancia. Alternancia bandeja/botón y carreras pendientes en Windows. |
| 35 | V | Comparación de archivos realizada; CPU/RAM/handles/hilos/arranque/PE sin medir. |
| 36 | P | Cierre de GUI oculta panel y termina operaciones pendientes antes de destruir; prueba con bloqueo WMI pendiente. |
| 37 | P | Recuperación por eventos conservada y reintentos RGB por destino; prueba física de suspensión e hibernación pendiente. |
| 38 | P | WMI consulta con presupuesto de 10 s, lectura semisíncrona con espera de 5 s, mutex 5 s. Escrituras WMI y llamadas del proveedor aún pueden bloquear; no se introduce reintento ilimitado. |
| 39 | P | Cada destino restaurado en transacción ENE validada; apertura independiente implica más enumeraciones que lote único, a cambio de aislar fallos. |
| 40 | P | Mutex local y archivo temporal con reemplazo, esquema estricto; falta prueba de disco lleno, cierre abrupto y concurrencia entre sesiones. |
| 41 | P | Dimensiones escaladas con DPI del sistema, ajuste al área útil y selector HEX si no hay espacio. DPI por monitor y resoluciones pequeñas requieren pruebas. |
| 42 | V | CI registra DLL mediante dumpbin, pero no hay ejecutables PE generados aquí. No se afirma reducción de DLL. |
| 43 | P | Release /MT /Gy /Gw /OPT:REF /OPT:ICF configurados; LTCG no activado sin medir y validar MSVC. |
| 44 | P | Guardas de alimentación y validaciones preservadas; confirmaciones de calibración y restauración integradas. |
| 45 | P | Inicio y reanudación comparten restauración por destino y A0 independiente. Fallo de un destino no impide intentar los demás; reintentos acotados. Prueba física pendiente. |
| 46 | P | Clang ASan/UBSan y advertencias aprobados para modelos portables; análisis estático Win32 pendiente. |
| 47 | C | Árbol sin herramientas ni respaldos históricos. Se añaden cabeceras de producción para geometría, estado y plan de restauración. |
| 48 | V | Instalación limpia sin servicios Acer requiere equipo Windows; no realizada aquí. |
| 49 | P | Controles nativos conservados; recorrido de foco, teclado, listas y selector hijo pendientes de prueba Windows. |
| 50 | C | Informe y listado de eliminaciones; reconstrucción diferencial comprobada. |
| 51 | C | Sin panel de Información del equipo; modelo real informativo desde registro; batería y sensores conservados. |
| 52 | P | Sin filtros fijos ni sondeo periódico de compatibilidad, interfaces validadas y adquisiciones por operación; no se garantiza funcionamiento universal. |
| 53 | P | Ventana superior única, anclaje inferior derecho, cierre por pérdida de activación/X/Escape/suspensión, selector hijo izquierdo, créditos y confirmaciones integradas, avisos en cabecera. Sin enumeración de ventanas ni temporizador de foco; validación nativa pendiente. |
| 54 | P | Restauración por destino y A0 independiente, hasta cuatro intentos con pausas de 3/6/9 s, preferencias recargadas. No se ha identificado causa física del fallo de tapa/botón ni confirmado recuperación. |
| 55 | P | Geometría de los cinco perfiles y trece estados OSD compartida; navegación Perfiles, mayor tamaño de iconos, texto y botones. Pruebas de geometría portables, no de renderizado GDI. |
| 56 | P | Nombre PredatorNative unificado en interfaz, binarios, recursos, CI y documentación. Nombres anteriores solo para limpieza de instalación e IPC históricos preservados. Verificar actualización real. |
| 57 | C | Redacción impersonal, autoría individual, límites de evidencia conservados; referencias documentales internas revisadas. |

## Pruebas ejecutadas

- GCC Release: 12/12 suites portables aprobadas.
- Clang Debug con `-Wall -Wextra -Wpedantic -fsanitize=address,undefined -fno-omit-frame-pointer`: 12/12 suites aprobadas, sin advertencias ni diagnósticos de sanitizadores en las ejecuciones realizadas.
- Las pruebas cubren modelos de protocolo, preferencias, rutas RGB, plan de restauración, geometría y distribución. No ejecutan GDI, Win32, HidD, WMI, COM Task Scheduler ni instalador.
- No se mide CPU/RAM ni se produce un ejecutable PE en esta auditoría.

## Decisiones de implementación y límites

- Iluminación es la sección inicial; Perfiles se crea bajo demanda y abrir la GUI no cambia el perfil activo. No se guarda posición. La UI conserva controles hijos; el selector usa un diálogo hijo integrado, no una ventana superior independiente. Si no cabe, se conserva edición HEX.
- Los avisos de la GUI se integran en la cabecera. Los diálogos del instalador independiente se conservan. El cierre automático se basa en pérdida de activación, no en un hook global de clics; la interacción con listas nativas y bandeja requiere validación real.
- A0 controla el brillo del teclado; A4 configura colores/efectos del teclado y brillo/color/efecto de auxiliares. La restauración automática intenta cada destino separado, incluso si otro falla. A0 se aplica aparte y puede reaplicarse tras intentar A4 del teclado. Los destinos no disponibles persistentemente producen código de salida de error tras el límite de reintentos, no bloquean los restantes. No se declara reparado físicamente el fallo de restauración.
- Se conservan nombres IPC y tareas anteriores para no duplicarlas. Los nombres comerciales previos permanecen únicamente en la lógica de retirada de una instalación anterior. No se migra el esquema de preferencias. Instalación anterior, actualizaciones parciales y desinstalación necesitan verificación.
- Se conserva la filosofía C++17/Win32 AMD64, sin servicios/controladores propios ni sondeo de compatibilidad. No se introducen nuevas bibliotecas gráficas.

## Validación pendiente en Windows

1. Compilar MSVC x64 Release; revisar advertencias, PE, imports y análisis estático.
2. Verificar apertura/cierre, foco, clic externo, X, Escape, Alt+F4, botón Predator y bandeja; comprobar selector izquierdo, listas nativas, confirmaciones, navegación por teclado, DPI, mensajes y dimensiones.
3. Verificar restauración física de teclado, botón y tapa en inicio, reinicio, suspensión e hibernación; comprobar independencia y guardas, brillo A0 por Fn y ausencia de destello en cambios de perfil.
4. Verificar todos los modos y sensores de refrigeración, batería, MUX, plan energético y preferencias.
5. Verificar instalación limpia, actualización desde v0.5.69 y retirada, tareas/IPC y ausencia de procesos huérfanos.
6. Medir CPU, RAM, handles, hilos, tiempo de arranque y tamaño PE; no equiparar tamaño ZIP con memoria residente.

## Resumen de cambios del árbol

- Matriz: 17 C, 35 P, 5 V; 57 criterios.
- Archivos: 116 → 118; 3 nuevos, 24 modificados y 1 eliminados.
- Archivos nuevos: `apps/PredatorRGB/restore_plan.hpp`, `apps/PredatorSettings/profile_geometry.hpp`, `apps/PredatorSettings/ui_status.hpp`.
- Eliminaciones respecto a v0.5.69: `apps/PredatorSettings/preferences_dialog.hpp`.
