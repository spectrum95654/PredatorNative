# Portado modular v0.4.0 — PHN16-73 / V1.28

Esta versión conserva la matriz de validación de Abel. Las pruebas históricas de HID/WMI no son una prueba del portado C++. No se repite investigación por el mero hecho de migrar.

## Módulos añadidos

- events: tipos de evento y despachador síncrono; sin polling ni worker.
- controller: enrutamiento de cinco perfiles, ocho estados de periféricos, activación y sesión; solo estados confirmados. El host ejecuta callbacks en su hilo.
- audio: extraído de osd_events; monitor mute eConsole y aviso de cambio de endpoint. Reinstalar monitor en hilo del host cuando recibe aviso; no asumir mute al cambiar dispositivo.
- keyboard: lectura estado del hilo, deduplicación, Raw Input opcional de liberación Caps/Num; el host confirma el estado. Raw Input es único por clase/proceso; no coexistir con otro registro teclado de la aplicación. Procesar WM_INPUT y DefWindowProc cuando corresponda. No se interceptan ni guardan otras teclas.
- touchpad: registro solo referencia, estado confirmado deduplicado, invalidación tras resume; no detector físico fiable recuperado.
- resources: comprobación de 91 archivos locales de Acer (presencia, no integridad criptográfica). El renderizador conserva PNG/DPI/posición provisional (2%, 1000 ms); no redistribución de recursos propietarios.
- config: preferencias OSD versionadas, solo archivo explícito y un escritor; no restauración automática de hardware.
- session: WTS para sesión actual y WM_POWERBROADCAST; host aporta HWND de ventana superior con bomba de mensajes. No servicio ni hilo nuevo.
- activation: mutex/evento Local de sesión; callback de apertura/restore y petición IPC. No detecta tecla física, no arranca ejecutables arbitrarios. El host debe mantener la instancia primaria viva y esperar su evento. Foreground puede ser denegado por Windows.

## Ampliaciones

- telemetry: inventario SMBIOS, referencias HWiNFO intactas; reloj PDH reportado no efectivo.
- graphics: correlación DXGI/WDDM LUID, conserva filas sin correspondencia, temperatura WMI opt-in. Sin certificar D3cold; si parser descarta filas no publica actividad como fiable.
- battery: consulta de capacidad diseño/carga completa en WMI, coincidencia por instancia; no cambia hardware. Salud es estimación; clases ausentes pueden producir error de diagnóstico.

## Evidencia y límites

- `AcerEC_Prueba_Boton_Ciclo_V5.ps1`: CA, 5 perfiles, COL06 04 85 FF. Se conserva.
- `AcerEC_Prueba_Persistencia_Completa_V3.ps1`: lecturas USB, Overdrive, BatteryControl y teclado, no escritura literal completa de esos tres ajustes.
- `Texto pegado(20261208-234324).txt`: Core Audio mute; touchpad cambió realmente sin que el registro Enabled cambiara. No inferir estado de ese registro.
- `Texto pegado(20261208-191611).txt`, `...192523`, `...193236`: referencias de energía y memoria (ENERGY_REFERENCE.md).
- El usuario confirmó botón Predator, seis zonas LED, batería, USB y Overdrive ya probados. No se ha localizado el detector físico exacto ni todas las firmas de escritura. No marcar la investigación como no realizada. Las escrituras candidatas de batería/USB/Overdrive quedan bloqueadas en build por defecto; no activar la opción experimental hasta recuperar las firmas originales. Efectos RGB dinámicos y teclas especiales: faltan parámetros literales; no enviar tramas inventadas.
- No hay cambios en BIOS/EC, límites de potencia, tablas térmicas, reloj RAM, servicios Acer ni inicio automático.

## Validación

7/7 suites CTest portables ejecutadas con GCC en Linux Release; no ejecutan Win32, ni hardware. GitHub Actions Windows x64 compilará 26 bibliotecas y el diagnóstico. MSVC/validación física pendiente. No se ha ejecutado GitHub Actions desde este entorno.
