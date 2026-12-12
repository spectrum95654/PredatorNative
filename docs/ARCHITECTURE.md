# Arquitectura

PredatorNative utiliza C++17, Win32 y bibliotecas estáticas. El ejecutable AMD64 tiene interfaz temporal, `--hotkeys` residente, `--restore` y `--restore-unlock` temporales, y la instancia temporal `--thermal`. El instalador es independiente. No requiere servicios ni controladores propios, .NET ni recursos originales de Acer.

## Componentes

- `src/` e `include/predator/`: transporte HID, WMI, protocolos puros, alimentación, perfiles, refrigeración, sensores, iluminación, batería, pantalla y eventos.
- `apps/PredatorSettings/`: interfaz principal y host de Hotkeys, OSD y preferencias.
- `apps/PredatorRGB/`: modelo de preferencias RGB y codificación de sus operaciones.
- `apps/common/`: recursos comunes, identificación de instancias, versión generada y Task Scheduler.
- `apps/Installer/`: instalación, actualización y retirada nativas.
- `tests/`: pruebas independientes sin acceso físico al hardware; producción no enlaza ejecutables de prueba.

## Ejecución y seguridad

La GUI procesa solicitudes mediante operaciones temporales serializadas. Un mutex interproceso protege las transacciones de hardware. Los identificadores IPC históricos se conservan para coordinar la actualización de instalaciones anteriores; no son restricciones de compatibilidad. El residente escucha eventos Windows, Raw Input y la interfaz HID de perfiles. No ejecuta un sondeo periódico de compatibilidad. Las lecturas funcionales de la GUI se conservan cuando corresponden. Las conexiones se adquieren por operación; se reutilizan durante una transacción y se liberan al terminar. Las llamadas WMI síncronas dependen del proveedor y no tienen una garantía global de tiempo máximo.

La detección del modelo es informativa. Las escrituras requieren protocolos reconocidos, parámetros válidos y las guardas de alimentación existentes. Las capacidades de ENE se comprueban antes de A4. No se ejecutan comandos exploratorios. La detección de dispositivos adicionales no constituye certificación de compatibilidad física.

## Preferencias

`%LOCALAPPDATA%\PredatorNative\settings.ini` es el único archivo propio de preferencias. `[General] SchemaVersion=1`. No se migra un esquema anterior: se crean preferencias predeterminadas si falta o resulta inválido. RGB: blanco estático, 50 % para teclado, botón y tapa. Se usa un mutex local y reemplazo del archivo temporal; se evitan escrituras sin cambio. Los valores de firmware de Sistema, perfiles y ventiladores no se restablecen al recrear el INI. `[Thermal]` almacena cuatro slots visibles, nombres, puntos variables (30–100 °C), intervalo, cuantización, histéresis y selección. La lectura acepta los registros válidos de v0.5.72; conserva los slots 5–8 en `Archive5`–`Archive8`. Si falta en un INI de esquema 1 se utilizan valores predeterminados; no se almacena ningún estado de activación.

Inicio utiliza `--restore`; reanudación/desbloqueo utiliza `--restore-unlock` (RGB exclusivamente). Hotkeys cancela el temporizador al bloquear y reprograma a 3 s desde desbloqueo; si no se observó bloqueo, el respaldo de reanudación espera 10 s. La primera tentativa usa el lote de Iluminación general para los tres destinos; si falla, se espera 3 s y se intenta cada destino independiente con A0 por separado. Las operaciones explícitas siguen siendo estrictas. El receptor de eventos HID permanece abierto mientras escucha, a diferencia de las conexiones de control temporales. El cambio de perfil no ejecuta restauración ni cambia RGB. Las tareas de inicio se gestionan por COM, no por scripts PowerShell.

La GUI utiliza una ventana superior y controles hijos, con confirmaciones integradas, selector RGB lateral y mensajes de estado en cabecera. El cierre por pérdida de activación usa `WM_ACTIVATE` y `WM_ACTIVATEAPP`, sin enumerar ventanas ni instalar hooks de foco. El lanzamiento desde Hotkeys concede permiso de activación antes de reanudar el proceso gráfico. Windows puede denegar el primer plano; no se promete detectar clics externos que no cambien la activación. El selector reutiliza sus controles al cambiar de zona. La geometría de los perfiles se comparte entre la GUI, la bandeja y los OSD; los OSD no pintan texto y su tamaño lógico es de 156 × 156, con un icono de 92 unidades. Las secciones Perfiles, Refrigeración, Térmico y Sistema se crean al acceder por primera vez.

## Térmico: control y seguridad (aceptación física pendiente)

El editor se crea bajo demanda y no consulta ni escribe el EC cuando está OFF. Las curvas monótonas se compilan a tablas de 71 bytes, con cuantización ascendente e histéresis referida al último porcentaje aceptado. Los extremos del gráfico permanecen en 30/100 °C. El intervalo de curva configurado controla los descensos; las subidas se evalúan en cada muestra de seguridad de 1 s. No se introduce retardo artificial para aumentar ventilación ni PI/PID. Un intervalo largo no aplaza la detección de temperatura elevada.

El switch inicia `PredatorNative.exe --thermal` desde AUTO, con ambos sensores válidos y por debajo de 65 °C. Exige que el residente Hotkeys existente confirme la vigilancia de la instancia antes de cualquier SET. El mutex de presencia se crea bajo el mutex de hardware y bloquea Refrigeración (lectura y escritura) hasta la salida confirmada. La GUI puede cerrarse sin detener la sesión. Se reutiliza WMI en el mismo hilo. Se comprueba modo y porcentajes al entrar, y solo el modo antes de una escritura modificada; no hay GET rutinario de modo/porcentajes/RPM ni retransmisión SET. Si el modo ha cambiado, no se reentra en Personalizado. Un AUTO observado no se reescribe. La caché solo representa SET aceptados, no RPM reales.

La guarda de seguridad utiliza 75 °C, invalidez (incluido 0 °C) y antigüedad superior a 2 s. La CPU se evalúa antes de esperar por GPU. Una muestra tardía o un error solicitan AUTO, sin restricciones de alimentación, batería o perfil. Se conserva la exclusión y se reintenta cada 3 s únicamente mientras una recuperación no se confirme. El mismo residente vigila un handle de proceso por eventos; si la instancia finaliza sin indicar recuperación limpia, intenta AUTO y retiene la exclusión mientras falle. El trabajador vigila asimismo el handle del residente; no se crea servicio, tarea ni proceso residente adicional. En suspensión, reanudación y cierre de sesión se solicita parada y se intenta AUTO; el control no se reactiva automáticamente. No se garantiza que WMI, Windows o el firmware permitan completar una recuperación antes de apagar o suspender, ni ante la caída simultánea de ambos procesos, bloqueo del proveedor o pérdida de energía.

Refrigeración no lee porcentajes en AUTO/MAX. Un ajuste de un ventilador consulta y escribe solo ese canal, con verificación de modo y lectura del canal afectado; los cambios de modo mantienen las verificaciones de entrada. Se elimina toda dependencia de perfil y CA/batería para ventiladores, también en recuperación. El modo AUTO puede solicitarse aunque no se haya podido leer el estado inicial; una respuesta fallida no se presenta como confirmada. Las restricciones de Perfiles, RGB y Sistema no cambian.

El recurso ICO 101 es el archivo original elegido (17 entradas, 13 resoluciones distintas, 16–256 px); el residente carga una sola imagen al tamaño de bandeja del DPI de sistema y la conserva hasta salir. El mismo recurso se incorpora al ejecutable y al instalador. No se crean nuevas imágenes dinámicas ni accesos directos.
