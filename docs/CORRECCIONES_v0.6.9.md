# PredatorNative v0.6.9 — Correcciones y P20 experimental

Base: PredatorNative v0.6.8 y GDIEngine v0.9.17 (ZIP local). FetchContent conserva `https://github.com/spectrum95654/GDIEngine.git`, `GIT_TAG main`. No se modifica GDIEngine.

## Suspender

La rama de suspensión llamaba a `SetSuspendState` antes de habilitar `SeShutdownPrivilege`. Se comparte ahora el bloque temporal de autorización de apagado/reinicio, se captura el código de error Win32 y se restaura el privilegio anterior. La llamada solicita suspensión, no hibernación, sin forzar ni impedir eventos de reactivación. No se cambia la política de energía del sistema.

Referencia: https://learn.microsoft.com/windows/win32/api/powrprof/nf-powrprof-setsuspendstate

## Energía CPU

- Ámbar: los seis valores dinámicos ya definidos por `cpu_presets::dynamic` (EPP y los dos mínimos de E-Core); continúan bloqueados en todos los perfiles y se leen con el mecanismo existente.
- Azul: valores del perfil predefinido no editables. Los dos perfiles personalizados conservan controles y stepper para sus campos editables.
- La presentación bloqueada no dibuja flechas ni steppers que no se pueden usar. La lectura y escritura mantienen los HWND originales; los valores bloqueados se presentan con `DrawContext`, `paint_rounded_frame` y `paint_frame` del motor. No se modifica el renderizador ni la paleta global. En alto contraste se emplean colores del sistema.
- La leyenda se ubica entre Restablecer y Aplicar cambios. El panel conserva sus dimensiones.

## P20: Sonido espacial experimental

Basado en PredatorNative_P20_SonidoEspacial.md y SpatialAudioWriteTest.ps1/txt. No hay llamadas a PowerShell, .NET, SoundVolumeView ni escritura de registro en ejecución. Se utiliza un ComboBox redondeado de GDIEngine en Audio avanzado y el worker COM MTA que ya existe. No se añade polling ni servicio. `IMMNotificationClient::OnPropertyValueChanged` solicita una actualización de la configuración; la cobertura real de esta notificación para sonido espacial debe probarse. Se relee al abrir y cambiar dispositivo; las notificaciones ordinarias del mezclador no provocan una lectura espacial.

Se comprueban las cuatro huellas SHA-256 exactas registradas antes de crear el lector privado y antes de cada escritura. Si el lector o ABI no están disponibles, la interfaz queda bloqueada. El endpoint de salida multimedia se obtiene de IMMDeviceEnumerator. El identificador del endpoint capturado forma parte de cada orden. Los nombres proceden de los descriptores, no de una lista codificada; se filtran licencia válida y visibilidad. La escritura se limita al endpoint Realtek registrado, sin política activa y a formatos/estados del escenario probado (DTS Virtual:X y Windows Sonic). Se permiten las siguientes acciones:

1. DTS Virtual:X activo → Windows Sonic.
2. Windows Sonic activo → Desactivado.
3. Restaurar la configuración original exacta capturada en el mismo popup (incluido después de desactivar).

Los formatos licenciados no comprobados se enumeran pero una selección no autorizada se rechaza y vuelve a mostrar el estado leído. No se habilita Dolby sin licencia ni se usa el GUID de otro endpoint. El estado OFF sin copia original, otros endpoints y otros estados de política no se escriben. La copia original solo vive mientras está abierto el popup; si se cierra en OFF, usar Configuración de Windows para reactivar hasta validar OFF → cualquier proveedor. El selector informa lectura, error o verificación. Tras una escritura se espera una única vez 1500 ms en el worker existente y se relee con nuevo lector. Si falla la confirmación, se intenta restaurar la configuración previa y se bloquean nuevas escrituras en ese contexto; la restauración ante error también es experimental.

## Validación realizada

```sh
cmake -S . -B build-portable -DPREDATOR_PROTOCOL_TESTS_ONLY=ON -DFETCHCONTENT_SOURCE_DIR_GDIENGINE=/ruta/GDIEngine -DCMAKE_BUILD_TYPE=Release
cmake --build build-portable
ctest --test-dir build-portable --output-on-failure
```

Resultado en Linux, GNU C++ 14.2: 15/15 pruebas aprobadas. Nueva prueba `spatial_audio_model` cubre tamaños, filtros, offsets, copia de GUID, activación, desactivación, normalización y política. No prueba la ABI COM, suspensión, GUI ni hardware. No se compiló con MSVC en este entorno.

## Validación pendiente en Windows x64

- Compilar con GitHub Actions/MSVC usando GDIEngine `main` que contenga al menos las APIs del ZIP v0.9.17.
- Suspender y reanudar con el menú Controles; verificar error Win32 si vuelve a fallar, y conservar apagado/reinicio.
- Cambiar tema y perfil CPU; verificar valores dinámicos, predefinidos, editables, centrado, alto contraste y ausencia de parpadeos.
- Abrir Audio avanzado: confirmar nombre activo y lista de formatos, luego probar DTS Virtual:X → Windows Sonic → Desactivado → restauración en el mismo popup. No realizar cambios automáticos.
- Confirmar error y bloqueo con hash incompatible, cambio de endpoint, evento externo y pérdida de foco; verificar que no se afecta otra salida ni se agregan tareas residentes.
- Quedan pendientes las transiciones directas no validadas, activación desde OFF sin copia original y DTS Headphone:X, otros endpoints y compilaciones de Windows. Conservar la restauración manual desde Windows.

Archivos eliminados: ninguno.
