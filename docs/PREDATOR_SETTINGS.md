> Desde v0.5.33 el ejecutable y objetivo de compilación se llaman `PredatorSenseNative.exe` y `PredatorSenseNative`. Las referencias anteriores a PredatorSettings y recursos OSD de Acer son históricas; v0.5.33 usa OSD propios. Actualizar las tareas existentes al nuevo ejecutable.

# PredatorSettings — v0.5.31

Autor: Abel Elias Ledo Amachi. Acer Predator Helios Neo 16 PHN16-73, BIOS V1.28; Windows AMD64, C++17 / Win32 / MSVC /MT. Aplicación unificada con iluminación RGB. No se utiliza PredatorSense, OpenRGB, ni otras aplicaciones PredatorNative como intermediarios.

## Uso

Abrir `PredatorSettings.exe` manualmente y seleccionar la pestaña Sistema. La primera consulta recupera cada ajuste del hardware; no se escribe en la apertura. Los campos desconocidos quedan ocultos. No hay botón Releer; si falla una consulta, reabrir la aplicación permite repetirla. La salud de batería es una estimación basada en FullChargedCapacity/DesignedCapacity; si no hay datos válidos no se muestra un número.

| Ajuste | Valores | Biblioteca |
|---|---|---|
| MUX configurado | Optimus, Solo NVIDIA, Automático | predator_mux + predator_graphics |
| Límite de carga | 100 %, 80 % | predator_battery |
| Carga USB apagado | Desactivada o corte al 10/20/30 % | predator_usb |
| LCD Overdrive | Desactivado, Activado | predator_display |
| Animación de arranque (POST) | Desactivada / Activada | predator_display |
| Temporizador del teclado | Desactivado (0 s), activado (30 s) | predator_keyboard |

Seleccionar el valor deseado (MUX/USB) o pulsar el interruptor (batería/Overdrive/temporizador/animación POST). Se aplica automáticamente, sin botón Aplicar. El panel usa selectores a ancho completo y filas con interruptores a la derecha. No hay etiquetas de progreso, confirmación, diagnóstico ni barra de estado. Durante una operación los controles conocidos conservan su última posición confirmada y están deshabilitados; los desconocidos permanecen ocultos. La lectura posterior actualiza el valor observado, o lo oculta si no se puede confirmar. No se envían cambios a otras filas. Si el estado no se puede leer o la capacidad MUX no es 7 se bloquea la escritura. Se reconsulta el ajuste antes de escribir y después de la operación; no hay reintento automático. MUX indica el modo configurado, no el efectivo; puede requerir reiniciar manualmente. No se reinicia ni apaga el equipo por software.

## Restricciones y arquitectura

Se preserva el guard de PHN16-73/V1.28 y el requisito conservador existente de CA y batería >=50 % antes de escribir; seleccionar NVIDIA requiere que su adaptador esté disponible. Este guard no mide potencia del cargador. El ejecutable solicita elevación mediante UAC. Se conservan los protocolos existentes y se añade únicamente el selector POST 0x06 ya observado en el equipo; no se introducen escrituras exploratorias. Los ajustes se conservan en el hardware según su persistencia; MUX, batería, USB, Overdrive y animación POST no se restauran desde un INI; el temporizador también se gestiona exclusivamente desde el hardware. El apartado Sistema no registra nuevas tareas ni servicios. El modo --restore se limita a RGB. Todas las operaciones RGB, Cooling y de Configuración comparten un único turno de ejecución, con un hilo temporal MTA con espera Win32 bloqueante por mensajes o finalización; no hay hilo permanente; solo Cooling visible programa lecturas periódicas de sensores. El cierre espera una operación en curso, sin cancelarla a mitad de una escritura. Las llamadas WMI síncronas existentes pueden demorar según el proveedor; no se garantiza un límite estricto de finalización de ExecMethod. El mutex global existente serializa transacciones entre procesos, incluido el modo --restore.

## Validación

12 suites portables Release; consultar TEST_RESULTS.txt para resultados. La suite settings_app cubre conversiones de selección a protocolos MUX/USB, estado desconocido, índices fuera de rango, operaciones redundantes, ocupación y capacidad no compatible. No ejecuta Win32 ni WMI; queda pendiente compilar con MSVC en Actions y comprobar lectura y cambios físicos en PHN16-73. Ejecutar con alimentación adecuada. Probar primero lectura y cambios de batería, USB y Overdrive; comprobar MUX solo si se desea cambiarlo y reiniciar manualmente cuando corresponda.

Sistema es un módulo principal desde v0.5.27. El temporizador HID se consulta antes de mostrar la ventana, y su interruptor aparece únicamente con un valor confirmado. La primera lectura de Sistema comienza tras el temporizador inicial, aunque la pestaña siga oculta. No hay botón Releer ni sondeo periódico. Cambiar entre pestañas no modifica ajustes del equipo.

## v0.5.16: presentación y persistencia

Tema claro con GDI y controles nativos, cuatro pestañas iguales, sin casillas RGB, sin textos de verificación y sin archivos de registro. Se conserva el diálogo de color nativo de Windows. El ejecutable mantiene elevación UAC y seguridad del enumerador WMI introducidas en v0.5.15. No se alteran permisos globales de WMI. Las lecturas y escrituras físicas y la interfaz MSVC siguen pendientes de prueba en Windows.

## v0.5.17: datos de batería

Ciclos y temperatura se consultan mediante SetupAPI y los IOCTL de consulta de batería de Windows (BatteryInformation, BatteryTemperature), sin software de Acer. Temperatura en décimas de kelvin convertida a °C. Ciclos cero (ambiguo: no soportado o nueva batería), temperaturas fuera de rango y errores se muestran como —. Se acepta una única batería de sistema no UPS identificada. Se conserva la lectura WMI de salud. Lecturas únicamente con Batería expandida en Sistema, sin guardar en INI ni generar registros. Compatibilidad física pendiente.

## v0.5.18: animación POST y altura

GetGamingMiscSetting(0x06) devuelve 0 o 0x100; SetGamingMiscSetting usa 0x0006/0x0106. La desactivación de la animación se confirmó físicamente en el equipo del usuario; la reactivación y persistencia deben verificarse. No se utiliza 0x11 ni se altera NVRAM directamente. El ajuste no se guarda en INI ni se restaura al inicio. Altura lógica del cliente: 273 para efectos sin parámetros adicionales, 352 para Onda, 376 para Estático y 446 para Sistema. Escalado DPI existente y ajuste de posición cuando cabe en el área de trabajo. No se añade desplazamiento para pantallas excepcionalmente pequeñas.

## v0.5.21: temperatura de batería alternativa

Se conserva BatteryInformation para ciclos y BatteryTemperature como primera lectura. Si la temperatura nativa no está disponible, se usa BatteryControl.GetBattInfoInterface en la instancia APGe activa, con uBatteryNo=1 y uBatteryInfoIndex=0x08 (UInt32), ReturnValue booleano verdadero y uReturn en décimas de kelvin. La consulta PowerShell del usuario devolvió 2963 (23,15 °C). No se enmascaran bits altos ni se aceptan valores fuera de rango. Un fallo de WMI no invalida los ciclos ya obtenidos. Sin escritura, sondeo, logs ni cambios de persistencia. La integración en el ejecutable queda pendiente de prueba MSVC y física.

## v0.5.23: sección desplegable Batería

Dentro de Sistema, el encabezado Batería permite expandir y contraer únicamente las trece filas informativas. El límite del 80 % permanece visible después de Carga USB apagado, independientemente de la expansión (si se confirmó su estado). No se añade una pestaña ni se persiste la expansión. Altura cliente lógica: 405 px contraída y 703 px expandida; ancho 520 px. La telemetría se consulta únicamente con la sección expandida en Sistema. Se añaden IOCTL_BATTERY_QUERY_STATUS (Timeout=0) y BatteryManufactureName a la misma sesión de lectura de batería, sin cambiar el método WMI alternativo de temperatura. Se muestran energía y capacidades en Wh, tensión en V, potencia con signo en W y corriente calculada con signo en A. Se omiten magnitudes energéticas relativas y sentinelas desconocidos. CA indica alimentación externa según BATTERY_POWER_ON_LINE, no distingue adaptador convencional de USB-C PD. No se cambia ningún protocolo de escritura ni persistencia RGB. Valores no disponibles: —. No hay refresco periódico. Sin scroll para áreas de trabajo excepcionalmente pequeñas.

## v0.5.24: compatibilidad de temperatura WMI COM/DCOM

La prueba Get-WmiObject/InvokeMethod del usuario devolvió únicamente uReturn (UInt32=2964), sin ReturnValue. Tras un ExecMethod exitoso se admite ReturnValue ausente, vacío o nulo; si existe como booleano debe ser TRUE. Otros tipos, errores de consulta y datos fuera del rango se rechazan. La conversión y prioridad de lectura nativa se conservan. Sin cambios de interfaz ni persistencia.

## v0.5.25: actualización por eventos de alimentación

En v0.5.25 se conservaba la lectura inicial, eliminada en v0.5.26. Al expandir Batería o volver a Sistema con Batería expandida, se obtiene una nueva instantánea. Con la sección visible, WM_POWERBROADCAST (PBT_APMPOWERSTATUSCHANGE, reanudación y notificaciones AC/DC y porcentaje de batería) dispara una lectura de telemetría tras 500 ms de agrupación de eventos. El temporizador se cancela antes de efectuar la lectura; no es periódico. Si el hilo está ocupado se conserva una petición pendiente hasta finalizar, sin repetir escrituras ni leer otros ajustes. El resto de Sistema no se consulta nuevamente. El hilo existente realiza la lectura y se libera al acabar. Sin logs ni cambios al INI. Las variaciones de tensión, potencia o temperatura que no produzcan eventos no son monitorización continua. Si Windows o el controlador demora una notificación, puede existir retraso; reexpandir fuerza una nueva instantánea.

## v0.5.26: telemetría bajo demanda

Al abrir se leen solo los seis ajustes persistentes (incluido el temporizador y límite de carga), con verificación individual de las escrituras. La telemetría se consulta únicamente cuando Sistema está activo y Batería expandida. Las suscripciones AC/DC y porcentaje y el temporizador de agrupación se cancelan al contraer, cambiar de pestaña o cerrar. Las peticiones pendientes se descartan; una llamada de hardware ya iniciada puede finalizar sin generar otra. Al reabrir el desplegable se solicita una instantánea nueva.

## v0.5.27: navegación por módulos

Tres botones nativos con iconos monocromáticos GDI y fondo azul suave al seleccionar. Sistema conserva sus controles y la sección Batería; no lee telemetría al minimizar. Altura lógica de Sistema: 431 px contraída / 729 px expandida. PredatorRGB conserva tres subpestañas y el INI de cierre; PredatorCooling usa un panel separado. --restore sigue siendo exclusivamente RGB.

## v0.5.30: intervalo de consulta Cooling

Sistema permite elegir 1 o 2 segundos entre consultas individuales de sensores (2 por defecto). El selector es una preferencia de sesión en RAM; settings.ini y --restore permanecen exclusivamente RGB. Cooling consulta modo y consignas al entrar y al modificar, y alterna cuatro sensores en lecturas separadas; cada sensor se actualiza como mínimo cada 4 u 8 segundos respectivamente. El temporizador de un disparo se rearma después de la finalización; no hay ráfagas periódicas de cuatro sensores ni consultas fuera de Cooling visible. Las guardas de escritura se conservan. Altura cliente de Sistema 466/764 px, contraído/expandido, a 96 DPI; no se añade desplazamiento.

## v0.5.31: PredatorHotkeys y Cooling

Cuatro módulos con iconos GDI. Cooling utiliza un intervalo fijo de 1000 ms entre consultas individuales (al menos cuatro segundos por vuelta); sin selector en Sistema. La interfaz mantiene su ciclo de vida temporal. `PredatorSettings.exe --hotkeys` ejecuta un receptor oculto independiente con escucha de COL06, Raw Input, notificaciones de micrófono y panel táctil. No carga preferencias RGB, controles de GUI ni sondeo de sensores. El botón Predator abre o restaura la interfaz; el botón de perfiles conserva la política de alimentación y no cambia RGB, Cooling ni Sistema. Los indicadores OSD son nativos de texto por defecto; si existe una carpeta OSD de recursos originales importados junto al EXE, intenta usar esos recursos. Los botones Iniciar/Detener escucha controlan la sesión; no instalan tareas. Inicio opcional con tools/Install-PredatorHotkeysTask.ps1, eliminación con tools/Remove-PredatorHotkeysTask.ps1. --restore permanece exclusivamente RGB; no se modifica settings.ini. Se recomienda probar con los servicios Acer aislados para evitar doble procesamiento de teclas. No se afirma validación física ni consumo medido de la nueva instancia residente.
