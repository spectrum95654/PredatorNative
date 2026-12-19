# PredatorNative v0.6.10 — correcciones de campo

Base: v0.6.9. GDIEngine v0.9.17 como referencia local; FetchContent continúa en main. Motor gráfico sin modificaciones.

## Suspender

El usuario observó Win32 50 (ERROR_NOT_SUPPORTED). Es compatible con el comportamiento de SetSuspendState en equipos Modern Standby, pero se debe confirmar con `powercfg /a`.

La rama AoAc utiliza GetPwrCapabilities y solicita SC_MONITORPOWER con parámetro 2 a la ventana raíz. Esta es una petición de pantalla apagada, no una garantía de entrada en bajo consumo. Windows gestiona la transición S0; no se fuerza S3, no se hiberna y no se cambia la configuración energética. Si no se detecta AoAc, se conserva la ruta de suspensión previa y su diagnóstico Win32. No se incorporan ejecutables externos. La documentación de PsShutdown describe un mecanismo de pantalla apagada que inicia Modern Standby cuando está soportado: https://learn.microsoft.com/en-us/sysinternals/downloads/psshutdown .

Validar: ejecutar `powercfg /a`; pulsar Suspender sin mover ratón, esperar y despertar; comprobar que el informe `powercfg /sleepstudy /output "%TEMP%\PredatorSleepStudy.html"` contiene una sesión S0 con tiempo en Sleep, no solo Screen Off. Si no se alcanza S0, investigar solicitudes de energía (`powercfg /requests`) y la ruta interna de suspensión de Windows. No interpretar el éxito de PostMessage como prueba de suspensión.

## Audio espacial

El bloqueo de v0.6.9 era deliberado y dependía de una captura original. Se elimina esa dependencia. Ahora se lee el estado real al aplicar, se permite construir el formato desde OFF normalizado o un estado activo coherente, se exige proveedor con licencia y visible en el descriptor actual. Se mantiene el endpoint Realtek verificado, los cuatro hashes SHA-256, PolicyFlags=0, lectura de comprobación tras 1500 ms, y restauración exacta ante cambios no confirmados. Si la lectura posterior demuestra que nada cambió, no se realiza una escritura de restauración innecesaria. Un fallo bloquea más escrituras en esa instancia del controlador. No hay polling nuevo ni escritura directa de registro. Activaciones desde OFF y DTS Headphone:X son experimentales: los registros originales no las verificaron.

Pruebas manuales: OFF → DTS Virtual:X, DTS Virtual:X → OFF, OFF → Windows Sonic, Sonic → DTS Headphone:X, cambio entre proveedores, cerrar/reabrir el popup con OFF, comparar cada selección con Windows. Probar solo en el endpoint verificado; en caso de error comprobar el estado en Windows. No cambiar licencias ni binarios del sistema.

## Validación

15/15 pruebas portables C++ pasaron con GDIEngine local. Se amplió spatial_audio_model para OFF → DTS, DTS → Sonic, activo → OFF y rechazo de proveedor incorrecto, sin licencia o estado bajo política. No se compiló MSVC ni se ejecutaron llamadas Win32/COM en Windows en este entorno.

Archivos eliminados: ninguno.
