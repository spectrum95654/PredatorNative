# Auditoría técnica — v0.5.73 (fuentes, validación parcial)

Base exacta: `PredatorNative_v0.5.72_source.zip` (120 archivos). La entrega conserva las rutas y todos los archivos anteriores. No se ha producido ni ejecutado un binario Windows en este entorno.

| Punto | Estado en fuentes | Observación |
|---|---|---|
| 73 | Parcial, adaptador implementado; habilitación física bloqueada | `thermal_runtime.hpp` prepara `--thermal`, evento de parada, exclusividad y retorno a AUTO. `hardware_validated=false` bloquea toda ejecución física; el switch muestra el motivo. No se ha validado EC autónomo, pérdida de CA, suspensión, cierre forzado ni recuperación. |
| 74 | Implementado parcialmente | AUTO/MAX: un GET de modo y cero GET de porcentajes al abrir Refrigeración. Manual: una conexión WMI por transacción, relecturas necesarias, omisión de lectura final duplicada al éxito. Adaptador térmico preparado: dos GET de temperatura, caché SET, sin RPM ni lectura rutinaria de modo. Chasquidos, efectos de SET, estabilidad de control y limitación temporal adicional todavía no verificados. |
| 75 | Editor y modelo implementados | Cuatro perfiles; 1 °C/1 %, rango 30–100 °C, extremos fijos horizontalmente, curvas monótonas, alta/baja y movimiento; 1 s–10 min, cuantización ascendente, histéresis. Predeterminados nuevos 5 s/2 %/2 °C. Sin PI/PID. |
| 76 | Implementado en fuentes | Desbloqueo 3 s; reanudación sin bloqueo 10 s. Timer cancelable y fecha límite monotónica; lote de Iluminación general más un reintento separado por destino a 3 s. Conserva CA/50 %. Pendiente de verificar RGB físico. |
| 77 | Implementado en fuentes | Foco azul sólido en navegación y mosaicos de perfiles, sin rectángulo punteado en esas filas. |
| 78 | Implementado en fuentes | Cinco iconos vectoriales GDI con trazos de 2/24 unidades; no se modifica el OSD. |
| 79 | Implementado en fuentes | Título, selector, Guardar perfil y switch; dos filas/dos columnas; nombre temporal por menú contextual. |
| 80 | Implementado en fuentes | Fuente seminegrita existente reutilizada en títulos, Regular en etiquetas. Revisión visual y DPI pendientes. |
| 81 | Implementado en fuentes | Elimina texto redundante y recupera 18 unidades lógicas. Mantiene tarjeta azul, datos y botones. |

## Seguridad y limitaciones

- El control físico no se considera habilitado. El código previo exige CA y batería ≥50 % incluso al intentar restaurar AUTO. Una desconexión podría impedir esa escritura. No se ha retirado la guarda ni se recomienda cambiar `hardware_validated` a `true`.
- Los perfiles nuevos tienen nombres distintos, pero la misma curva inicial de referencia; no se inventan calibraciones de hardware. Los cuatro primeros perfiles anteriores conservan las curvas y sus intervalos en segundos (los valores genéricos se renombran). Los slots 5–8 se conservan como `Archive5`–`Archive8` en el mismo INI cuando se guarda. El selector vuelve al primer perfil si estaba en uno archivado. Restaurar preferencias RGB/Hotkeys conserva los perfiles térmicos.
- Los límites del editor no son límites seguros. En el adaptador, una lectura inválida, GPU dormida o temperatura ≥80 °C solicita salida y retorno a AUTO. No se garantiza que Windows permita completar la recuperación al suspender, apagar, perder alimentación, terminar forzosamente el proceso o cambiar a una fuente no admitida. No hay un watchdog independiente. La exclusión se mantiene si la recuperación falla mientras el proceso siga vivo.
- La estimación de consultas se refiere a las llamadas WMI de modo/porcentaje, no a todo el tráfico del portátil. No se ha probado acústica ni rendimiento en Windows. El intervalo del adaptador se espera después de cada transacción, por lo que su cadencia real incluye latencia WMI.
- La restauración RGB verifica respuestas del protocolo, no el color visual real. No se afirma resuelto el fallo del botón/tapa hasta probar suspensión, desbloqueo y apagado general.

## Validaciones realizadas

- CMake `PREDATOR_PROTOCOL_TESTS_ONLY=ON`, GCC Debug: 12/12 pruebas aprobadas.
- CMake `PREDATOR_PROTOCOL_TESTS_ONLY=ON`, Clang Debug con AddressSanitizer y UndefinedBehaviorSanitizer: 12/12 aprobadas.
- Pruebas portátiles cubren conversión de preferencias, puntos, interpolación, cuantización, histéresis y preservación de slots anteriores, además del conjunto existente. No compilan ni ejecutan Win32, WMI, HID, GDI o instalador. MSVC y Windows SDK no disponibles aquí.

## Validación de aceptación pendiente (equipo físico)

1. Compilar x64 con Visual Studio 2022 y ejecutar las pruebas MSVC del repositorio.
2. Verificar editor, guardado, renombrado, cierre/apertura, navegación con teclado y escalado DPI.
3. Comprobar RGB de teclado, botón y tapa tras bloqueo/desbloqueo y suspensión/reanudación, con iluminación general ON/OFF; comprobar que no se alteran perfiles.
4. Comprobar Refrigeración AUTO/MAX/manual, cambios individuales, retorno a AUTO y chasquidos; registrar resultados antes de utilizar el adaptador térmico.
5. Validar con un protocolo físico supervisado y acotado la protección autónoma y retorno a AUTO, también cuando cambia la alimentación, la sesión se suspende o la aplicación falla. No probar cargas prolongadas o intervalos largos sin esa evidencia. La activación de producción permanece bloqueada.

---

## Auditoría histórica de v0.5.72 (referencia)

# Auditoría técnica — v0.5.72

## Cambios sobre v0.5.71

| Punto | Estado | Observación |
|---:|---|---|
| 66 | Implementado | Inicio en Perfiles. |
| 67 | Implementado en código | Candados abiertos/cerrados y grosor compartido; apariencia Windows pendiente. |
| 68 | Implementado | No se crea ni elimina acceso de escritorio. |
| 69 | Implementado en código | GUI no lanza residente, instancia repetida cierra, IPC y tarea existentes; UAC/ventanas pendientes de prueba. |
| 70 | Implementado | Sistema en ciclo rotatorio de cinco sensores, sin ampliar detección de máscara. |
| 71 | Implementado | Dos campos WMI independientes; comando físico validado previamente, GUI pendiente. |
| 72 | Implementado | Reutiliza estado A0 03 y batería de la evaluación previa, sin A0 02/06. |
| 73 | Parcial | Editor GDI, ocho slots, configuración y guardas de exclusión. Interruptor deshabilitado; no hay instancia térmica ni control físico nuevo. |

### Límites

No se realizó compilación Windows MSVC ni prueba en equipo físico en esta entrega. No se cuantificó consumo residente o chasquidos. No se puede declarar que las curvas sean seguras, ni que el retorno automático se haya probado. Los puntos 30–80 °C son fijos; sus porcentajes se editan verticalmente y son no decrecientes.

---

## Auditoría histórica v0.5.71


Autor y desarrollador: Abel Elias Ledo Amachi. Base: v0.5.70.

La matriz conserva los criterios 1–57 y añade 58–65. La revisión de regresiones comprende la comparación del árbol, la búsqueda de referencias y textos inconsistentes, la inspección de las rutas modificadas y la ejecución de pruebas portables. Los criterios no afectados conservan el estado documentado en la revisión anterior; no se ha demostrado exhaustivamente la ausencia de errores en todo el código Win32. No equivale a una nueva certificación de todos los comportamientos nativos. La compilación y las pruebas físicas de Windows siguen pendientes.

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
| 20 | C | Historial actualizado con v0.5.71; redacción técnica de entradas históricas. |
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
| 31 | C | CMake VERSION 0.5.71 genera versión y recursos. |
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

| 58 | P | Margen lógico de 12 unidades en los bordes del área útil; modelo de posición comprobado con coordenadas negativas y espacios reducidos. Validación visual pendiente. |
| 59 | P | Permiso de activación solicitado antes de reanudar el hijo GUI; `WM_ACTIVATE` y `WM_ACTIVATEAPP`, cierre robusto ante entradas inválidas. Sin hooks ni sondeo. No se detectan necesariamente clics que no cambian activación; verificar Windows. |
| 60 | P | El selector cambia su estado local sin destruir ni recrear el panel, ni redimensionar la GUI. Se invalidan controles del selector y muestras anterior/nueva. La vista previa no aceptada se descarta; comprobar ausencia de parpadeo. |
| 61 | P | Cabecera propia con botón X de 36 × 30 e icono vectorial de 22 unidades. Se conservan Escape y Alt+F4; probar teclado, DPI y accesibilidad en Windows. |
| 62 | P | OSD de 156 × 156, icono centrado de 92 unidades, sin dibujo de texto ni creación de fuente en cada OSD. Duración y no activación conservadas. Verificar estados y representación física. |
| 63 | P | Cuatro geometrías de v0.5.69 escaladas a cuadrícula 48; Equilibrado de v0.5.70. Comparación de secuencia completa de dibujo entre perfiles/OSD y distinción de los 13 estados comprobadas en modelos. Renderizado Win32 pendiente. |
| 64 | P | Modelo de espaciado de restauración sustituye reservas de controles retirados; créditos ajustados al contenido; margen exterior y cabecera coordinados. Pruebas de dimensiones; revisar el conjunto de las secciones en Windows. |
| 65 | P | Revisión de terminología, acentos y mensajes; comprobación de UTF-8, inclusiones locales, enlaces, nombre y ventanas emergentes. Se corrigieron carreras de lanzamiento, cierre abortado por entrada inválida y recreación RGB. Análisis exhaustivo de Win32, concurrencia y hardware pendiente. |

## Pruebas ejecutadas

- GCC Release con `-Wall -Wextra -Wpedantic`: 12/12 suites portables aprobadas, sin advertencias detectadas en la compilación.
- Clang Debug con `-Wall -Wextra -Wpedantic -fsanitize=address,undefined -fno-omit-frame-pointer`: 12/12 suites aprobadas, sin advertencias ni diagnósticos de sanitizadores en las ejecuciones realizadas.
- Las pruebas cubren modelos de protocolo, preferencias, rutas RGB, plan de restauración, geometría y distribución. No ejecutan GDI, Win32, HidD, WMI, COM Task Scheduler ni instalador.
- No se mide CPU/RAM ni se produce un ejecutable PE en esta auditoría.
- Lectura UTF-8 del árbol de fuentes y documentación, inclusiones locales entre los directorios de CMake (excepto cabecera de versión generada), enlaces Markdown internos: sin destinos ausentes detectados.
- Geometría: se comparan coordenadas y operaciones de los cinco perfiles y sus OSD y se distingue cada uno de los 13 estados. Los tests no prueban que el resultado sea visualmente correcto en GDI.

## Decisiones de implementación y límites

- Iluminación es la sección inicial; Perfiles se crea bajo demanda y abrir la GUI no cambia el perfil activo. No se guarda posición. La UI conserva controles hijos; el selector usa un diálogo hijo integrado, no una ventana superior independiente. Si no cabe, se conserva edición HEX.
- Los avisos de la GUI se integran en la cabecera. Los diálogos del instalador independiente se conservan. El cierre automático se basa en pérdida de activación, no en un hook global de clics. Si Windows niega el primer plano al abrir o un clic no cambia la activación, no existe garantía de cierre mediante esos mensajes. La interacción con listas nativas, bandeja y botón físico requiere validación real.
- A0 controla el brillo del teclado; A4 configura colores/efectos del teclado y brillo/color/efecto de auxiliares. La restauración automática intenta cada destino separado, incluso si otro falla. A0 se aplica aparte y puede reaplicarse tras intentar A4 del teclado. Los destinos no disponibles persistentemente producen código de salida de error tras el límite de reintentos, no bloquean los restantes. No se declara reparado físicamente el fallo de restauración.
- Se conservan nombres IPC y tareas anteriores para no duplicarlas. Los nombres comerciales previos permanecen únicamente en la lógica de retirada de una instalación anterior. No se migra el esquema de preferencias. Instalación anterior, actualizaciones parciales y desinstalación necesitan verificación.
- Se conserva la filosofía C++17/Win32 AMD64, sin servicios/controladores propios ni sondeo de compatibilidad. No se introducen nuevas bibliotecas gráficas.

## Validación pendiente en Windows

1. Compilar MSVC x64 Release; revisar advertencias, PE, imports y análisis estático.
2. Verificar apertura/cierre, foco, clic externo, X, Escape, Alt+F4, botón Predator y bandeja; comprobar selector izquierdo al pasar por zonas 1–4 (sin recreación ni parpadeo), listas nativas, confirmaciones, navegación por teclado, DPI, mensajes, OSD de los 13 estados y dimensiones.
3. Verificar restauración física de teclado, botón y tapa en inicio, reinicio, suspensión e hibernación; comprobar independencia y guardas, brillo A0 por Fn y ausencia de destello en cambios de perfil.
4. Verificar todos los modos y sensores de refrigeración, batería, MUX, plan de energía y preferencias.
5. Verificar instalación limpia, actualización desde v0.5.70 y retirada, tareas/IPC y ausencia de procesos huérfanos.
6. Medir CPU, RAM, handles, hilos, tiempo de arranque y tamaño PE; no equiparar tamaño ZIP con memoria residente.

## Resumen de cambios del árbol

- Matriz: 17 C, 43 P, 5 V; 65 criterios. No hay una certificación nativa completa.
- La comparación exacta del árbol se realiza contra el ZIP fuente v0.5.70. No se añaden ni eliminan archivos de código. El paquete diferencial contiene únicamente rutas modificadas.

- Archivos: 118 → 118; 0 nuevos, 18 modificados y 0 eliminados.
- Rutas modificadas: `CHANGELOG.md`, `CMakeLists.txt`, `README.md`, `apps/Installer/setup.cpp`, `apps/PredatorSettings/dark_ui.hpp`, `apps/PredatorSettings/hotkeys_host.cpp`, `apps/PredatorSettings/hotkeys_model.hpp`, `apps/PredatorSettings/hotkeys_panel.hpp`, `apps/PredatorSettings/main.cpp`, `apps/PredatorSettings/profile_geometry.hpp`, `apps/PredatorSettings/settings_model.hpp`, `apps/PredatorSettings/settings_panel.cpp`, `apps/common/color_picker.cpp`, `apps/common/color_picker.hpp`, `docs/ARCHITECTURE.md`, `docs/AUDIT.md`, `docs/USER_GUIDE.md`, `tests/settings_app_tests.cpp`.
