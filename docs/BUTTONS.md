# Botones físicos PHN16-73

## Evidencia anterior

Fuente: `AcerEC_Prueba_Boton_Ciclo_V5.ps1` y registro `Texto pegado(20261208-172757).txt` (8 de diciembre de 2026). El script usa una lectura asíncrona persistente de COL06 y filtra exactamente `04 85 FF`; verifica el modo previo antes de escribir, espera 1 s, relee, espera 1.5 s y relee otra vez. Se realizó el ciclo sin los siete servicios Acer: Equilibrado (02) -> Rendimiento (01) -> Turbo (00) -> Eco (04) -> Silencioso (03) -> Equilibrado (02). No era una transición automática del firmware en esa prueba: el script solicitaba cada cambio tras el evento. Se conservan las comprobaciones de modelo/BIOS y respuesta. La comprobación de servicios/procesos se retiró en v0.5.1. En v0.4.2 el puerto usa una política compartida de HID GetACStatus y Win32: CA convencional cinco perfiles; batería y PD Eco/Equilibrado. Se conservan márgenes de escritura de Turbo (50%) y Eco sin CA convencional (30%) como protecciones propias, no umbrales OEM. `cycle_profile_on_ac` conserva exclusivamente la envolvente V5 original. `cycle_profile` es la ruta normal, y `set_profile` comparte las restricciones. Si el perfil cambia entre la primera y segunda lectura, se cancela en vez de volver a escribir. La exclusión entre operaciones propias se conserva con OperationLock. No se promete una transacción atómica frente a firmware o procesos externos ni rollback automático si falla una relectura.

## API del host

- `ProfileButtonListener::wait(timeout_ms)` solo escucha. Conserva el handle COL06 entre llamadas, omite reportes no coincidentes; `INFINITE` permite espera bloqueante por eventos. Un único consumidor, en un hilo inicializado COM. El host elige la vida útil y política de parada; usar timeout finito si necesita cierre cooperativo. No llamar a wait concurrentemente. No hay hilo de fondo propio.
- `ProfileButtonListener::wait_and_dispatch(timeout_ms, callbacks)` ejecuta el ciclo de perfiles y emite `profile_changed(ProfileTransition, OsdState)` solo tras relectura confirmada. Si la alimentación no está validada retorna `ProfileBlocked`. Si hay excepción, no se reintenta automáticamente y no se anuncia éxito. El OSD es responsabilidad del callback, que puede publicar un mensaje al hilo de UI. El estado de perfil confirmado no se revierte si falla el renderizado.
- `dispatch_predator_activation(callbacks)` solo emite `open_application()` ante un evento semántico suministrado por un proveedor externo. No se atribuye al reporte 04 85 FF. El comportamiento observado anteriormente era apertura de PredatorSense aun con servicios detenidos; no se recuperó un reporte ni mecanismo inequívoco de lanzamiento. Esto era el estado de v0.3.2. En v0.4.1 se recuperó Raw Input E0 75, VK FF, break 03, y se portó en keyboard/runtime. Ver PORTADO_041.md. La futura aplicación administra instancia única, apertura y foco; no se ejecuta ninguna aplicación desde la biblioteca.
- `dispatch_button` es la lógica independiente del hardware y admite inyección de ciclo para pruebas. No simula éxito físico. La ruta Predator jamás llama al ciclo de perfiles.

## Diagnóstico

`button`: escucha sin escritura durante 30 segundos. `button-cycle --confirm [asset folder]`: una pulsación real, cambio verificado, nombre OSD y opcionalmente renderer original. Mantener ventiladores AUTO y equipo en reposo; consultar `profile-available` para la política actual. Para reproducir V5 exactamente, usar CA convencional y batería >=50%. No es la aplicación final y no se instala nada. Deja el modo confirmado activo; para volver a Equilibrado `profile-set 2 --confirm`. Si ocurre un fallo después de la escritura, consultar estado antes de otra acción. `button-predator-test`: prueba exclusivamente el callback de apertura, marcado SIMULATED.

## Estado

Lógica y pruebas offline completadas; compilación Windows x64 y ensayo del código nativo pendientes. No se han perdido los 13 OSD, referencias HWiNFO ni los demás módulos. No se modifica RGB al cambiar perfil.
