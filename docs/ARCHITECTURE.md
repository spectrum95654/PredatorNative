# Arquitectura

PredatorNative utiliza C++17, Win32 y bibliotecas estáticas. El ejecutable AMD64 tiene interfaz temporal, `--hotkeys` residente, `--restore` y `--restore-unlock` temporales, y el adaptador `--thermal` con barrera de seguridad cerrada. El instalador es independiente. No requiere servicios ni controladores propios, .NET ni recursos originales de Acer.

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

## Térmico: implementación parcial con seguridad

El editor se crea bajo demanda; no consulta ni escribe el EC. El modelo compila cada curva a una tabla de 71 bytes; la salida se cuantiza hacia arriba y la reducción de velocidad consulta T+h para aplicar histéresis. La curva es monótona y los extremos horizontales se mantienen en 30/100 °C. El adaptador `--thermal` está incluido en el código fuente, pero `thermal_model::hardware_validated=false` impide su ejecución física, incluso invocado directamente. El switch responde con el motivo de bloqueo. No se debe cambiar esta constante sin pruebas de aceptación.

El adaptador previsto utiliza el mutex de presencia `Local\PredatorNative.Thermal.Active` adquirido bajo el mutex de hardware, `WM_APP+125` y un evento de parada. Conserva una conexión WMI durante la sesión, consulta dos temperaturas por muestra y guarda en RAM únicamente los últimos SET aceptados. Comprueba entrada manual y recupera AUTO en salida. Un error de recuperación retiene la exclusión y espera un evento de parada/alimentación, no un bucle periódico. No se garantiza recuperación si Windows termina el proceso, si el equipo pierde alimentación válida, o si el firmware deja de obedecer el modo manual. El código existente de CA/50 % no se ha relajado. La validación de esos casos es un requisito para producción. La GPU dormida o una lectura térmica inválida cancela el controlador previsto, y el límite de 80 °C no se sustituye por el rango gráfico de 100 °C. No se añade PI/PID ni se crea una tarea nueva.

Refrigeración no lee porcentajes en AUTO/MAX; en manual se conserva la verificación esencial, una conexión WMI por transacción y relectura de recuperación ante error. No se ha medido todavía el efecto acústico.
