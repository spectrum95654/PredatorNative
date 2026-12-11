# Segunda auditoría — v0.5.69

Base: código fuente v0.5.68. Autor: Abel Elias Ledo Amachi. Se revisan los 52 requisitos ya acordados, sin incorporar nuevas funciones de usuario. Esta auditoría distingue cambios verificables del árbol, pruebas portables y verificaciones nativas pendientes. No certifica compatibilidad física ni ausencia absoluta de errores.

## Hallazgos y correcciones

- La documentación referenciaba archivos de investigación ausentes, un índice de hashes no verificables desde el árbol y documentos históricos retirados. Se eliminaron sus nombres, rutas y enlaces; se conservan las tablas técnicas autocontenidas, con límites de evidencia explícitos. Se sustituyó la descripción de APIs de monitorización ya retiradas por un enlace a la cabecera real de perfiles.
- La restauración RGB automática rechazaba toda la operación A4 si faltaba un destino. Ahora omite únicamente los destinos ausentes de una lista A1 válida. Se conserva una sola apertura ENE y la prevalidación de todos los destinos seleccionados presentes antes de escribir. Las operaciones explícitas siguen exigiendo todos los destinos solicitados. Una respuesta A1/A3 inválida sigue siendo error. Si falla ENE/A0, sigue vigente el reintento global acotado; no se ha resuelto toda la independencia entre transportes ni la GUI de capacidades parciales.
- El receptor Raw Input tenía un analizador duplicado sin llamadores. El módulo histórico de despacho de botones solo lo ejecutaban sus pruebas y no modelaba el ciclo configurable real. Se retiraron ambos y se probaron el ciclo real, máscara, guardas de alimentación y reportes HID. Se eliminaron las referencias de RAM del código (las mediciones se conservan en documentación) y dos envoltorios RGB usados únicamente por pruebas. No se eliminó ninguna validación del transporte.
- El modo `--restore` ya no calcula la ruta de preferencias destinada exclusivamente a la GUI antes de cargar el INI. CI incorpora ejecución de pruebas portables bajo MSVC y registro de DLL importadas; el flujo se ha modificado, no ejecutado en este entorno.

## Matriz de 52 puntos

**C**: conformidad verificable en el árbol o prueba portable dentro del alcance descrito (no implica aceptación física). **P**: revisión parcial, con limitación concreta. **V**: requiere verificación aún no ejecutada.

| N.º | Estado | Evidencia y observaciones de la segunda auditoría |
|---:|:---:|---|
| 1 | C | `wWinMain` solo admite GUI, `--hotkeys`, `--stop-hotkeys`, `--restore`; lectura A0 en `src/keyboard.cpp`. |
| 2 | C | No existe carpeta de herramientas históricas ni llamadas de producción a sus scripts. |
| 3 | C | No existe carpeta de respaldo; las referencias obsoletas se retiraron del historial. |
| 4 | P | `apps/common/task_scheduler.cpp` registra dos tareas por SID, IgnoreNew, demora RGB y límites; no se ha comprobado el historial del Task Scheduler ni duplicados de instalaciones reales. |
| 5 | C | CMake separa modelos portables y Win32, exige AMD64 MSVC para producción; se retira la compilación del módulo de despacho ficticio. El enlace nativo aún requiere ejecución. |
| 6 | C | Cinco documentos activos, enlaces relativos existentes y tablas autocontenidas; sin nombres/rutas a archivos externos de investigación. |
| 7 | C | Producción no depende de `tests/`; pruebas de botón y RGB pasan a usar la lógica efectiva. Doce suites conservadas. |
| 8 | P | Retirados tres archivos solo de pruebas y funciones históricas sin consumidores; no se certifica ausencia absoluta de código muerto, especialmente rutas Win32 indirectas. |
| 9 | C | `.gitignore` limita salidas de compilación, IDE y configuración local; no excluye las carpetas fuente. |
| 10 | C | README actualizado con alcance, compatibilidad, requisitos y enlaces internos; no se inventa licencia. |
| 11 | P | CI Ubuntu y Windows; MSVC ejecutará pruebas y `dumpbin /dependents`, comprobación PE/versiones conservada. No ejecutado aquí. |
| 12 | P | Instalador nativo cierra procesos, usa tareas compartidas, reemplaza binario y elimina rutas conocidas. No se verificó recuperación tras error a mitad de instalación ni retirada física; preferencias se conservan intencionalmente. |
| 13 | C | `preferences_model.hpp`: esquema 1 estricto, no migración; `preferences_store.hpp`: regeneración de inválido; pruebas confirman blanco estático al 50 % y rechazo de formatos previos. Persistencia en disco requiere Windows. |
| 14 | P | Se retiraron despacho de prueba y referencias de RAM sin consumidores de producción; dependencias CMake inspeccionadas. Queda confirmar importaciones/enlace real antes de retirar más bibliotecas. |
| 15 | P | Residente espera eventos y terminación de hilos; controles HID temporales; WMI de eventos APGe permanece por función. No se han medido CPU/RAM. |
| 16 | P | RAII en transporte y recursos, cancelación HID drena OVERLAPPED; existen capturas genéricas de excepciones y llamadas síncronas no acotadas. |
| 17 | P | `src/runtime.cpp` atiende suspensión, reanudación, desbloqueo y llegada HID; `hotkeys_host.cpp` programa recuperación. Sin validación física de carreras ni eventos perdidos. |
| 18 | P | Información del equipo retirada, controles nativos; no se ha inspeccionado visualmente la GUI. |
| 19 | V | GCC Release y Clang con advertencias: sin advertencias en compilación portable; no acredita cero advertencias MSVC. |
| 20 | C | CHANGELOG versionado, referencias rotas a documentos retirados eliminadas; entradas históricas identificadas. |
| 21 | P | CMake genera versión y recursos, autor coherente, icono conservado. Metadatos PE por verificar en CI. |
| 22 | V | Pruebas portables y sanitizadores aprobados. Pruebas funcionales nativas y físicas pendientes. |
| 23 | P | Se retiraron envoltorios RGB de diagnóstico y se mantienen A0/A1–A4 y validación WMI. No se certifica compatibilidad de cada método en otros modelos. |
| 24 | P | Mutex global de hardware, mutex de INI y puertas de instancia; falta prueba de concurrencia de GUI/Hotkeys/restauración. |
| 25 | P | Eliminada una consulta de ruta innecesaria en restauración, conexiones bajo demanda; Hotkeys requiere suscripciones iniciales y registro de tareas. Sin perfil de arranque real. |
| 26 | C | `write_changed` compara representaciones; `save_lighting` comprueba cambios antes de escribir. Regenerar INI inválido es deliberado. |
| 27 | P | WMI invalida caché ante error y HID se abre por operación; listener se recupera por llegada/desbloqueo. No hay garantía de recuperar toda pérdida sin evento posterior. |
| 28 | P | Sin filtro de modelo/BIOS/fabricante; VID/PID, Usage, tamaño y capacidades conservados. A1 parcial mejora restauración; todavía faltan adaptación completa de GUI y validación física. |
| 29 | P | Rechazo de argumentos desconocidos, elevación explícita y /DYNAMICBASE /NXCOMPAT /HIGHENTROPYVA. No se ha auditado exhaustivamente el instalador elevado ni los permisos IPC. |
| 30 | C | Único icono de aplicación y recursos nativos activos; no se repusieron catálogos gráficos antiguos. |
| 31 | C | `project(... VERSION 0.5.69)` genera versión de binarios y recursos. README y CHANGELOG son documentación de la entrega. |
| 32 | P | UTF-8 en compilador y recurso RC; se corrigió «Saturación». No se ha revisado cada etiqueta ni validado su renderizado Windows. |
| 33 | P | `apps/common/ipc_names.hpp`, enumeraciones y constantes de protocolo; máscara de destinos centralizada en `led_target_bit`. Otros identificadores locales se conservan. |
| 34 | P | Mutex de instancias, mensajes y evento de parada; nombres IPC históricos preservados para actualizar. No se probó ausencia de huérfanos en Windows. |
| 35 | V | Comparación real de archivos y tamaños de ZIP incluida en esta auditoría. CPU/RAM/handles/hilos/arranque/PE sin medir. |
| 36 | P | Hilos temporales unidos y manejadores liberados en rutas observadas; cierre real con WMI bloqueado pendiente. |
| 37 | P | Recuperación por eventos de HID/WMI/sesión; falta verificar hibernación y reanudación repetidas en el portátil. |
| 38 | P | WMI consulta con presupuesto de 10 s, lectura semisíncrona con espera de 5 s, mutex 5 s. Escrituras WMI y llamadas del proveedor aún pueden bloquear; no se introduce reintento ilimitado. |
| 39 | C | ENE abierto una vez por lote; A1 una vez, A3 por destino solicitado disponible, selección por grupo. Pruebas de máscara A1 parcial. El transporte nativo requiere validación. |
| 40 | P | Mutex local y archivo temporal con reemplazo, esquema estricto; falta prueba de disco lleno, cierre abrupto y concurrencia entre sesiones. |
| 41 | P | Escalado inicial con DPI del sistema y `MulDiv`; no hay certificación DPI por monitor ni revisión visual en resoluciones pequeñas. |
| 42 | V | CI registra DLL mediante dumpbin, pero no hay ejecutables PE generados aquí. No se afirma reducción de DLL. |
| 43 | P | Release /MT /Gy /Gw /OPT:REF /OPT:ICF configurados; LTCG no activado sin medir y validar MSVC. |
| 44 | P | Guardas de alimentación y validación de respuestas preservadas; la omisión de destinos ausentes solo ocurre tras A1 válida. Firmware distinto no certificado. |
| 45 | P | Inicio y reanudación usan `--restore`; mejora destinos A4 ausentes. A0 continúa siendo una operación separada; error ENE puede impedir A0, y reinicio/importación explícitos conservan semántica estricta. |
| 46 | P | GCC y Clang con advertencias, ASan/UBSan en pruebas portables; análisis estático MSVC y revisión de Win32 pendientes. |
| 47 | C | Árbol sin respaldos/herramientas históricas; tres archivos huérfanos retirados. No se reintrodujeron recursos de Acer. |
| 48 | V | Instalación limpia sin servicios Acer requiere equipo Windows; no realizada aquí. |
| 49 | P | WS_TABSTOP, IsDialogMessage y desplazamiento a foco en Sistema existentes; comprobación del recorrido, lector de pantalla y controles personalizados pendiente. |
| 50 | C | Este informe, listado de eliminaciones y verificación diferencial. |
| 51 | C | Sin panel de Información del equipo; modelo real informativo desde registro; batería y sensores conservados. |
| 52 | P | Sin restricciones fijas, detección bajo demanda, comprobaciones de protocolo conservadas y sin sondeo periódico de compatibilidad. Se mantiene listener HID y suscripción WMI funcional; restauración parcial A4 mejorada. No se promete compatibilidad universal ni ocultación completa de módulos. |

## Pruebas ejecutadas

- Base v0.5.68: GCC Release con `-Wall -Wextra -Wpedantic`, 12/12 suites, sin advertencias detectadas.
- v0.5.69: GCC Release con las mismas opciones, 12/12 suites, sin advertencias detectadas.
- v0.5.69: Clang Debug con `-Wall -Wextra -Wpedantic -fsanitize=address,undefined -fno-omit-frame-pointer`, 12/12 suites, sin advertencias ni fallos reportados por los sanitizadores en esas ejecuciones.
- Se ejercitan las siete máscaras A1 válidas, máscaras inválidas y destino inválido, el ciclo efectivo de perfiles y máscaras de usuario. Las suites portables no ejecutan HidD, WMI, Win32, instalador ni tareas reales.

## Verificación pendiente en Windows

1. CI/MSVC x64 Release, revisar advertencias, imports, versión e icono PE. Ejecutar análisis estático de código Win32.
2. Instalar/actualizar/desinstalar sin PredatorSense original; revisar tareas por SID, cierre y ausencia de huérfanos.
3. Medir CPU, memoria privada y working set, hilos, handles, latencia de arranque y tamaño PE en ambas versiones bajo condiciones iguales. No equiparar tamaño ZIP con RAM.
4. Verificar suspensión, hibernación, desbloqueo, botón físico y restauración RGB de los tres destinos, sin destello por cambio de perfil. Probar errores de conexión y recuperación.
5. Confirmar control y lecturas de ventiladores en Eco/Silencioso, y ajustes de Sistema; probar capacidades parciales sin escrituras desconocidas. PHN16-72 y PHN16S-73 no se declaran verificados.
6. Probar INI ausente/inválido, guardado concurrente, fallo de almacenamiento, DPI y navegación por teclado.

## Resumen de verificación del árbol

- 17 puntos C, 30 P y 5 V.
- 9 enlaces Markdown internos comprobados; sin rutas externas o referencias documentales ausentes según la revisión y búsqueda de extensiones.
- Archivos: 119 → 116; 0 nuevos, 21 modificados, 3 eliminados.
- Archivos C/C++ y recursos de producción: 93 → 90; líneas físicas: 3840 → 3783.
- Eliminaciones respecto de v0.5.68:
  - `include/predator/button_logic.hpp` (retirado; no es una dependencia activa).
  - `include/predator/memory_reference.hpp` (retirado; no es una dependencia activa).
  - `src/button_logic.cpp` (retirado; no es una dependencia activa).
