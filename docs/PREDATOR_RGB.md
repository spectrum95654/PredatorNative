# PredatorRGB — v0.5.0 (primer ejecutable)

Autor: Abel Elias Ledo Amachi. PHN16-73, BIOS V1.28, Windows AMD64. La suite mantiene 26 bibliotecas estáticas y el diagnóstico original. RGB es la primera aplicación independiente; Cooling, Hotkeys y Settings aún no tienen ejecutables definitivos. No se crean servicios ni controladores, ni se depende de los otros ejecutables.

## Uso

- `PredatorRGB.exe`: editor Win32 de preferencias. Seleccione cada zona que quiere controlar, el efecto, brillo, velocidad, dirección y color hexadecimal RRGGBB. Pulse **Aplicar y guardar** para validar, transmitir y persistir. Desmarcar una zona deja de restaurarla; no la apaga. Para apagarla seleccione Estático con brillo 0 (comprobar físicamente).
- `PredatorRGB.exe --restore`: sin ventana ni consola; lee exclusivamente sus preferencias RGB y el temporizador opcional; si no hay archivo, termina sin escribir. Exit 0: sin configuración o comandos aceptados; exit 2: error, posible aplicación parcial. Escribe el último resultado en `last_restore.log` (sobrescrito, no crece). No sondea ni permanece residente.
- Preferencias: `%LOCALAPPDATA%\PredatorNative\RGB\settings.ini`. Se guardan por reemplazo atómico después de aplicar; si falla la aplicación, queda el archivo anterior. Si falla la escritura a disco después de aplicar, hardware y preferencias pueden diferir. No hay rollback RGB porque falta recuperar la lectura de estado. Una zona no seleccionada no genera escritura. No se importan automáticamente otras preferencias.
- Abrir la interfaz y recargar solo leen el archivo local, no cambian el hardware. El editor presenta los valores guardados, no una lectura actual del controlador. Se usa un mutex de instancia de GUI y el mutex global de transacciones existente; restauración puede ejecutarse aunque el editor esté abierto. No cambia los campos que el usuario esté editando. No se registran teclas ni se interceptan perfiles.

## Protocolo y límites

ENE5130 0CF2:5130, usage page FF5A, usage 1, FeatureReportByteLength 11. A1 valida destinos, A2 selecciona, A3 lee capacidades, A4 transmite efecto. Destinos 21 (bits 01/02/04/08), 65 (botón), 83 (tapa). La correspondencia física exacta de los bits y las tramas de Direct se validaron según el usuario, pero todavía no se ha recuperado el registro bruto en esta rama; no se inventa su mapa ni se implementa Direct en esta versión. La interfaz indica las máscaras, no posiciones físicas. Los nueve efectos A4 se conservan; botón y tapa solo muestran los cuatro permitidos por el protocolo actual. Static requiere velocidad/dirección cero; Operating Mode requiere brillo/velocidad/dirección cero; los otros efectos tienen velocidad 1–9 (teclado) o 1–5 (botón/tapa). Se agrupan máscaras con parámetros iguales; todas las capacidades de destino se comprueban antes del primer A4. No se afirma lectura de color actual ni persistencia de efectos independientes por zona desde esta aplicación hasta ensayar. No se envían tramas a Cooling, Profiles, Settings ni se implementa destello de cambio de perfil. Temporizador 0/30 s: lectura, modificación conservando brillo reportado, y relectura en HID Acer COL01.

## Restauración autónoma

Copie el ejecutable a un directorio estable. En PowerShell (la misma cuenta de Windows que configuró RGB), ejecute `Install-PredatorRGBTask.ps1 -Exe 'C:\ruta\PredatorRGB.exe'` para registrar una tarea por usuario al iniciar sesión, con demora de 10 s. No se ejecuta antes del inicio de sesión. No instale automáticamente desde el editor. No se inicia ningún proceso auxiliar permanente. Puede usar `Remove-PredatorRGBTask.ps1` para eliminar la tarea sin borrar preferencias.

La opción `-EnableResume` añade un disparador experimental de registro System, Microsoft-Windows-Power-Troubleshooter, EventID 1, con demora de 5 s. **No activarlo hasta verificar el evento y la necesidad de restauración**. Modern Standby puede necesitar otro disparador. La tarea usa token interactivo de la cuenta y privilegios mínimos; verificar permisos de HID y WMI en el equipo. No se ejecuta como SYSTEM. Si falla, revisar el último log; no se reintenta periódicamente.

Se conservan modelo/BIOS verificados, Windows AC online y batería 50–100%. Desde v0.5.1 se elimina la detección de servicios y procesos Acer/OpenRGB: no constituye un requisito de ejecución. No se garantiza coexistencia con otros programas que escriban simultáneamente en el controlador. Esta última es la condición de seguridad de las pruebas, no una restricción oficial del controlador RGB, y no identifica por sí sola el cargador convencional. Por tanto la restauración en batería o debajo del umbral aún no está habilitada. No se modifican servicios ni se elevan privilegios automáticamente. El arranque en batería, la reanudación y el funcionamiento físico del nuevo ejecutable siguen pendientes de validación. El editor es sin framework y de DPI del sistema; aún no se han ensayado DPI o interacción en Windows. El objetivo de memoria residente es cero para RGB tras salir, no una medición durante la ejecución.

## Prueba física inicial

1. Compilar con MSVC x64 vía Actions; no ejecutar en otro modelo/BIOS. Usar CA original y batería >=50%. No modificar firmware.
2. Abrir editor, marcar solo una máscara de teclado, color fácilmente distinguible, Static 50%. Aplicar, verificar visualmente, cerrar y volver a abrir; comprobar preferencias. Repetir para otras zonas. Usar el registro original para etiquetar su ubicación física.
3. Verificar `--restore` manual con los seis elementos; comprobar log y desaparición del proceso. Probar Operating Mode del botón con Hotkeys/otros programas cerrados, sin afirmar que el perfil se refleje autónomamente hasta observarlo.
4. Registrar tarea de inicio de sesión solo si paso 3 funciona. Reiniciar y verificar. Luego probar suspensión sin restauración (deshabilitar tarea experimental); identificar si se pierde color/efecto y qué evento aparece. Solo después habilitar disparador correcto. Comprobar los errores de alimentación sin escribir.

## Pruebas de código

`rgb_app_tests` valida preferencias exclusivas RGB, agrupación, máscaras, roundtrip y rechazo de preferencias ajenas. Las pruebas portables no compilan ni ejecutan la interfaz ni el transporte Win32. GitHub Actions compila exclusivamente el objetivo PredatorRGB y sus dependencias, verifica el formato AMD64 PE32+ y publica solo PredatorRGB.exe. Las pruebas portables se ejecutan por separado. Los scripts de tareas se conservan en tools/ en el repositorio. No se ejecutan pruebas de hardware en CI.
