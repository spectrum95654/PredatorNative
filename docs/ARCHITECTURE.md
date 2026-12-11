# Arquitectura

PredatorNative utiliza C++17, Win32 y bibliotecas estáticas. El ejecutable AMD64 tiene tres modos de ejecución: interfaz temporal, `--hotkeys` residente y `--restore` temporal. El instalador es independiente. No requiere servicios ni controladores propios, .NET ni recursos originales de Acer.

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

`%LOCALAPPDATA%\PredatorNative\settings.ini` es el único archivo propio de preferencias. `[General] SchemaVersion=1`. No se migra un esquema anterior: se crean preferencias predeterminadas si falta o resulta inválido. RGB: blanco estático, 50 % para teclado, botón y tapa. Se usa un mutex local y reemplazo del archivo temporal; se evitan escrituras sin cambio. Los valores de firmware de Sistema, perfiles y ventiladores no se restablecen al recrear el INI. `[Thermal]` almacena ocho slots, nombres, curvas de seis puntos (30–80 °C), intervalo por perfil y selección. Si falta en un INI de esquema 1 se utilizan valores predeterminados; no se almacena ningún estado de activación.

Inicio y reanudación comparten `--restore` (RGB exclusivamente). La restauración procesa cada destino ENE independientemente y reintenta fallos de manera acotada; A0 se ejecuta por separado. Las operaciones explícitas siguen siendo estrictas. El receptor de eventos HID permanece abierto mientras escucha, a diferencia de las conexiones de control temporales. El cambio de perfil no ejecuta restauración ni cambia RGB. Las tareas de inicio se gestionan por COM, no por scripts PowerShell.

La GUI utiliza una ventana superior y controles hijos, con confirmaciones integradas, selector RGB lateral y mensajes de estado en cabecera. El cierre por pérdida de activación usa `WM_ACTIVATE` y `WM_ACTIVATEAPP`, sin enumerar ventanas ni instalar hooks de foco. El lanzamiento desde Hotkeys concede permiso de activación antes de reanudar el proceso gráfico. Windows puede denegar el primer plano; no se promete detectar clics externos que no cambien la activación. El selector reutiliza sus controles al cambiar de zona. La geometría de los perfiles se comparte entre la GUI, la bandeja y los OSD; los OSD no pintan texto y su tamaño lógico es de 156 × 156, con un icono de 92 unidades. Las secciones Perfiles, Refrigeración, Térmico y Sistema se crean al acceder por primera vez.

## Térmico: implementación parcial con seguridad

El editor nativo se crea únicamente al abrir su apartado y no accede al EC. El interruptor queda deshabilitado, no se admite todavía `--thermal` ni se crea un proceso nuevo: falta validar que el EC conserva regulación autónoma mientras se aplican las curvas, que no se impone una velocidad insuficiente durante intervalos de hasta diez minutos y que el retorno a AUTO es seguro aun si falla el proceso o cambia la alimentación. La exclusión de Refrigeración está preparada mediante el mutex de presencia `Local\PredatorNative.Thermal.Active` y notificación IPC `WM_APP+125`; si hay propietario, la pestaña queda bloqueada, se cancelan las solicitudes pendientes y las operaciones se verifican bajo el mutex de hardware antes de emitir consultas/escrituras. La futura instancia debe adquirir la exclusividad bajo ese mismo mutex, conservarla hasta restaurar AUTO de forma confirmada y notificar a la GUI al cambiar de estado. No existe un propietario térmico de producción en esta versión. No se sustituye la lógica de perfiles ni se crean servicios o tareas nuevas.
