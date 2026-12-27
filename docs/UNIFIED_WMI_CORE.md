# PredatorNative Unified WMI Core

Versión 0.6.20. Estado: implementado y revisado estáticamente. **No se ha compilado ni probado.**

## Capas

    Módulos (fans, sensors, battery, mux, display, usb, graphics, touchpad, paneles, térmico)
        |                         |
        |                 predator/wmi/acer.hpp   protocolo APGe y BatteryControl, sin COM
        |                         |
    predator/wmi/wmi.hpp          única API pública WMI
        |
    src/wmi/worker.cpp          hilos, colas, apartamentos, ciclo de vida, métricas
    src/wmi/session.cpp       conexiones, WQL, métodos, caché, reconexión
    src/wmi/events.cpp        suscripciones y sinks

`src/wmi/wmi_internal.hpp` es privado. Ningún módulo fuera de `src/wmi` ve un `IWbem*`.

## Hilos

| Cola | Uso |
|---|---|
| Lane::Cooling | ventiladores y control térmico |
| Lane::Sensors | lecturas de sensores |
| Lane::Platform | batería, MUX, overdrive, bloqueo, POST, USB |
| Lane::Display | brillo (consultas y escrituras) |
| Lane::System | ROOT\CIMV2 (detección NVIDIA) |
| eventos (interno) | alta, baja y reconexión de suscripciones |
| TaskQueue::Telemetry | muestreo asíncrono de los paneles |
| TaskQueue::Brightness | escrituras del deslizador |

Cada hilo se crea al primer uso, tiene su apartamento MTA, sus conexiones y su caché,
y termina tras 30 s inactivo (el de eventos sigue vivo mientras haya suscripciones).

## Decisiones

1. **Carriles separados**: una operación lenta no retrasa a las de otro carril.
   `OperationLock` sigue serializando el acceso al hardware entre hilos y procesos.
2. **Ejecución anidada en línea**: una llamada WMI hecha desde un hilo del Core se ejecuta
   en ese mismo hilo, así un carril nunca espera a otro.
3. **Lane y TaskQueue son tipos distintos**: un trabajo asíncrono que espera `OperationLock`
   no puede ocupar el carril que necesita quien tiene el bloqueo.
   Regla: código ejecutado en un Lane (`wmi::run`) no debe tomar `OperationLock`.
4. **Tiempo de espera en cola (15 s)**: un trabajo no iniciado se abandona, de modo que una
   escritura atrasada no se ejecuta tras liberar el bloqueo. Uno ya iniciado se espera.
5. **Reintentos**: solo lecturas, una vez, y solo si se perdió la conexión.
   Las escrituras nunca se reintentan.
6. **Límites**: resultado de lectura 5 s, enumeración 10 s, conexión con
   `WBEM_FLAG_CONNECT_USE_MAX_WAIT`.
7. **Caché**: clases, firmas de métodos y rutas de instancia. Nunca estado de hardware.
   Se invalida ante error.
8. **Suscripciones**: al destruir `Subscription` el handler queda desactivado de inmediato;
   la cancelación en WMI es asíncrona. Si WMI notifica un fallo, se reintenta con espera
   exponencial (máximo 5 veces acumuladas). El handler debe ser breve y no destruir su
   propia suscripción.
9. **Cierre**: `wmi::ShutdownGuard` en `wWinMain` drena colas y une hilos.
   `Panel::flush_tasks()` aplica antes el último valor de brillo.
10. **Procesos**: interfaz, `--hotkeys`, `--thermal` y los modos de restauración enlazan el
    mismo Core; cada proceso tiene sus propios hilos y objetos COM.

## Funcionalidades migradas

Brillo y sus eventos, ventiladores, control térmico, temperaturas y sensores, límite,
calibración, salud y temperatura de batería, MUX, detección NVIDIA, overdrive, bloqueo de
tecla Windows, animación POST, carga USB y eventos del touchpad.

## COM que queda fuera del Core (no es WMI)

Core Audio (`src/devices/audio/audio.cpp`, `controls/connectivity/audio/audio.cpp`, `advanced_audio.hpp`, `spatial_audio.hpp`),
Programador de tareas (`apps/common/task_scheduler.cpp`) e instalador (`apps/Installer`).
`--hotkeys` y el registro de tareas usan `wmi::ComApartment` en lugar del antiguo `ComSession`.

## Limitaciones

- Los hilos de orquestación de `main.cpp`, `settings_panel.cpp` y `display_worker` siguen
  siendo `std::thread` por operación. Ya no inicializan COM; sus llamadas WMI van al Core.
- Un proveedor colgado bloquea su carril; los demás llamantes de ese carril reciben error
  de cola. No se crea un hilo de sustitución.
- Si el proveedor WMI se reinicia mientras hay una conexión en caché, una escritura directa
  puede fallar una vez; la siguiente usa una conexión nueva.
- En el control térmico, un WMI inaccesible a mitad de ciclo se ve como temperaturas
  ausentes (vuelta a AUTO por la lógica existente), ya no como fallo al conectar.
- `wmi::metrics()` expone contadores, pero ninguna pantalla los muestra todavía.
  Los errores HRESULT salen por `OutputDebugString` con el prefijo "PredatorNative WMI".

## Cambios en archivos

Nuevos: `include/predator/wmi/acer.hpp`, `src/wmi/acer.cpp`, `src/wmi/{wmi_internal.hpp,worker.cpp,session.cpp,events.cpp}`,
este documento.
Reescrito: `include/predator/wmi/wmi.hpp`. Eliminado: `src/wmi.cpp`.
Modificados: `CMakeLists.txt`, `README.md`, `CHANGELOG.md`; `src/{battery,display,fans,graphics,mux,runtime,sensors,touchpad,usb}.cpp`;
`apps/PredatorSettings/{controls_panel.hpp,hotkeys_host.cpp,hotkeys_task.cpp,main.cpp,settings_panel.cpp,thermal_panel.hpp,thermal_runtime.hpp}`.

`brightness_model.hpp` no usa WMI y no cambia.

## Para compilar y probar

- Compilar Release x64 como siempre; `predator_wmi` ahora incluye cuatro `.cpp`. Reconfigurar CMake.
- Brillo: arrastrar rápido, teclas de brillo con el panel abierto, cerrar la app en mitad del arrastre.
- Ventiladores: Auto, Max y manual; con el panel de brillo moviéndose a la vez.
- Térmico: arrancar, detener, suspender y reanudar, cerrar sesión; confirmar la vuelta a AUTO.
- `--hotkeys`: touchpad antes y después de suspender.
- Batería, MUX (sin reiniciar hasta verificar la lectura), USB, overdrive, bloqueo, POST.
- Recuperación: con la app abierta, `Restart-Service winmgmt -Force` y repetir lecturas y eventos.
- Salida: comprobar en el Administrador de tareas que cada proceso termina.
