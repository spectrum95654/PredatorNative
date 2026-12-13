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
