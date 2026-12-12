# Auditoría técnica — PredatorNative v0.5.74

Base exacta: `PredatorNative_v0.5.73_source.zip`, 121 archivos. Esta entrega contiene fuentes, no ejecutables Windows. Activación física de Térmico disponible para aceptación supervisada, no certificada como protección autónoma del equipo.

## Alcance

| Punto | Estado en fuentes | Observación |
|---|---|---|
| 73 | Implementado para aceptación | `--thermal` temporal, switch ON/OFF, exclusión de Refrigeración, supervisión del proceso en el residente Hotkeys existente, recuperación y reintentos a AUTO sin guardas de energía. Sin autoactivación ni tarea adicional. |
| 74 | Implementado para aceptación | Sesión WMI reutilizada, caché de SET aceptados, sin retransmisiones ni GET periódico de modo/porcentajes. Comprobación de modo antes de escribir un porcentaje distinto; al cambiar de modo fuera del controlador no se reentra en Personalizado. Ajuste manual individual no consulta el otro porcentaje. |
| 75–81 | Conservados | No se rediseña editor ni navegación, no se modifica OSD, RGB ni perfiles. Se clarifica «Intervalo de curva», dado que la seguridad se vigila por separado. |
| 82 | Integrado en fuentes | ICO original de 233537 bytes, 17 entradas y 13 tamaños distintos (16, 20, 24, 32, 40, 48, 60, 64, 72, 80, 96, 128, 256). Recurso 101 compartido por aplicación e instalador; un HICON de bandeja al DPI de sistema, destruido al salir. |

## Evidencia experimental que motivó los cambios

- `Predator_Audio_Velocidad_20261211-193257-217.txt`: 876 GET, 8 SET, recuperación a AUTO confirmada, secuencia completa. Modo Personalizado y 70 % en ambos ventiladores confirmados tras 40 s sin SET. Las marcas acústicas manuales cercanas a comandos apoyan minimizar comunicaciones; las tardías son dudosas (posible música). No se afirma un mecanismo de interferencia eléctrica ni DPC probado.
- `Predator_Termico_Recuperacion_20261211-194433-085.txt`: persistencia adicional de 53,46 s antes de superar el límite de prueba. Se registra CPU 86 °C, envío de AUTO 7 ms después de la lectura y relectura 0x41 a los 1,061 s. La prueba termina por una condición de seguridad; no llega a la inyección de pérdida de telemetría ni a 120 s. Se observa también una pausa de 5,852 s entre consultas, no explicada por sus latencias individuales. No se afirma que el EC haya cambiado autónomamente a AUTO en ese registro.
- El usuario confirmó previamente operación manual con las distintas fuentes de alimentación y observó que los ventiladores vuelven a funcionar aunque los haya apagado manualmente cuando aumenta la temperatura. No se identifica de manera concluyente qué componente interviene; no se depende de esa observación como única protección.

## Decisiones de integración y límites

- Se separa la cadencia de seguridad (1 s) del intervalo de curva (1 s–10 min). Las subidas se evalúan en cada muestra; los descensos respetan el intervalo y la histéresis. Valores iniciales de perfil 5 s / 2 % / 2 °C; ajustes existentes se preservan. No se crean rampas software ni PI/PID.
- Inicio exclusivamente desde AUTO con ambas temperaturas válidas y menores de 65 °C. Recuperación a AUTO a 75 °C, temperatura inválida (incluido 0 °C), antigüedad mayor a 2 s o excepción. Estos límites son conservadores de aceptación, no límites del fabricante. La temperatura puede variar entre muestras. Los GET WMI pueden tardar hasta el presupuesto del proveedor; una detección de antigüedad es posterior a la espera, no un timeout físico garantizado.
- Se vigila el proceso mediante un handle en el residente ya existente. Si Hotkeys no está activo o no acepta la vigilancia, no se inicia Personalizado. Se intenta recuperación al terminar inesperadamente el trabajador; si cae Hotkeys, el trabajador observa su terminación y solicita AUTO. No hay nuevos servicios, tareas programadas ni dependencias. Las ventanas y el mutex de presencia mantienen exclusión durante recuperación. Reintento cada 3 s solo si no se confirmó AUTO.
- Si el EC modifica modo a AUTO, se respeta la lectura de modo antes de una nueva escritura; sin cambios solicitados no se sondea continuamente el modo, así que el indicador puede permanecer activo hasta la próxima decisión. Si el firmware aumenta RPM sin modificar modo, no se impone de nuevo un porcentaje ya aceptado. No se afirma conocer toda intervención térmica del firmware.
- Suspensión, reanudación, hibernación y cierre de sesión solicitan parada y recuperación. No se puede garantizar ejecución antes de dormir/apagar si Windows o WMI bloquean, ni recuperación ante fallo simultáneo de ambos procesos o pérdida de energía. No reactivar automáticamente. Si no se recupera AUTO, se avisa y se mantiene exclusión mientras sea posible. No se validó la protección autónoma con cargas deliberadamente altas.
- Refrigeración se mantiene independiente de perfiles, CA y batería; AUTO no exige una lectura inicial válida. Se conservan guardas térmicas de las operaciones manuales y comprobaciones de resultado. Se comprueba ReturnValue booleano cuando está presente para los métodos de ventilación/sensores; no cambia la lógica de protocolos ajenos.
- El ICO conserva todas las entradas sin conversión. La memoria de recursos de Windows se debe medir en el equipo; el tamaño del archivo no equivale a RAM residente. Las rutas de accesos directos y el registro del desinstalador siguen apuntando al mismo ejecutable. Windows puede conservar iconos en caché.

## Validaciones efectuadas

- CMake con `PREDATOR_PROTOCOL_TESTS_ONLY=ON`, GCC Debug: 13/13 pruebas aprobadas.
- CMake con `PREDATOR_PROTOCOL_TESTS_ONLY=ON`, Clang Debug, AddressSanitizer + UndefinedBehaviorSanitizer: 13/13 aprobadas.
- Nueva prueba portable `thermal_safety`: umbrales, cero, antigüedad, omisión de SET idénticos, subidas inmediatas, descensos diferidos e histéresis respecto al último valor aceptado.
- Comparación binaria con v0.5.73: fuentes de perfil, RGB, protocolo energético, almacenamiento de preferencias e instalador sin cambios. ICO idéntico al archivo original elegido. No se eliminan archivos.
- Las pruebas portables no compilan el adaptador Win32, WMI, HID ni recursos RC. MSVC/Windows SDK no están disponibles en este entorno. La compilación AMD64, el uso real, la recuperación tras terminar procesos, la restauración RGB, la acústica y la RAM/CPU requieren aceptación en Windows. No se han publicado binarios ni ejecutado pruebas físicas de v0.5.74.

## Aceptación en el PHN16-73

1. Compilar y ejecutar las 13 pruebas con la acción CI existente, instalada v0.5.74 con Hotkeys activo. Verificar icono de exe, bandeja, instalador y acceso existente.
2. Comprobar Refrigeración AUTO/MAX/manual con la alimentación ya validada, sin cambiar restricciones de perfiles. Dejar AUTO antes de iniciar Térmico.
3. Con GPU activa y ambas temperaturas moderadas, seleccionar curvas conservadoras y activar Térmico. Verificar que no se crea otro residente, Refrigeración queda inaccesible y cerrar GUI mantiene el trabajador. Comprobar OFF y AUTO confirmado. No provocar calentamiento ni apagar ventiladores en esta aceptación inicial.
4. Comprobar rechazo de activación cuando GPU no tiene telemetría, parada por pérdida natural de telemetría, reacción ante latencia, y recuperación supervisada ante suspensión/reanudación. No usar cargas exigentes ni intervalos largos hasta validar la recuperación nativa. Verificar que el estado OFF no se persiste como ON.
5. Validar restauración RGB de teclado, botón y tapa, sin cambiar perfiles. Medir Working Set y Private Bytes del residente con Térmico OFF, y por separado la instancia activa. Comparar con v0.5.73; no estimar resultados de RAM sin medición.

## Diferencias exactas respecto a v0.5.73

- Completo: 122 archivos.
- Actualización: 21 archivos (1 nuevo, 20 modificados).
- Eliminados: 0 (ninguno).

### Nuevos
- `tests/thermal_safety_tests.cpp`

### Modificados
- `CHANGELOG.md`
- `CMakeLists.txt`
- `README.md`
- `apps/PredatorSettings/app.ico`
- `apps/PredatorSettings/cooling_panel.hpp`
- `apps/PredatorSettings/hotkeys_host.cpp`
- `apps/PredatorSettings/main.cpp`
- `apps/PredatorSettings/thermal_model.hpp`
- `apps/PredatorSettings/thermal_panel.hpp`
- `apps/PredatorSettings/thermal_runtime.hpp`
- `apps/common/ipc_names.hpp`
- `docs/ARCHITECTURE.md`
- `docs/AUDIT.md`
- `docs/HARDWARE_PROTOCOL.md`
- `docs/USER_GUIDE.md`
- `include/predator/wmi.hpp`
- `src/fans.cpp`
- `src/wmi.cpp`
- `tests/CMakeLists.txt`
- `tests/preferences_tests.cpp`
