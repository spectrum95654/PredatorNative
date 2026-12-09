# PredatorNative v0.4.1 — consolidación de protocolos recuperados

Modelo validado históricamente: Acer Predator Helios Neo 16 PHN16-73, BIOS V1.28. Se conserva la base de v0.4.0 con 26 bibliotecas estáticas C++17, Windows AMD64, Win32, sin nuevos controladores, frameworks o servicios. Este documento sustituye los estados de pendientes de v0.4.0; los documentos históricos se conservan para trazabilidad.

## Evidencias históricas recuperadas y portadas

- Botón Predator: captura confirmada por el usuario en la conversación original, teclado `ACPI\10251749`, `E0 75`, `VKey=FF`, `Flags=02` make, `03` break; 10 pulsaciones / 10 liberaciones. El decodificador filtra dispositivo, scan, VK y liberación. La ruta no toca el perfil.
- Touchpad: confirmación original del usuario, `ROOT\WMI`, `APGeEvent`, instancia `ACPI\PNP0C14\APGe_0`. `01 82 02 00 00 00 00 00` ON, `01 82 00 00 00 00 00 00` OFF; una notificación por pulsación; prueba 4/4 también sin los siete servicios. Suscripción asíncrona nativa y deduplicación. El registro PrecisionTouchPad no es fuente de estado real. El primer evento válido se muestra aunque no se conozca el estado inicial.
- Caps / Num / micrófono: registro `Texto pegado(20261208-233155).txt`, scans 3A / 45 / 66, VK 14 / 90 / 7E, flags 0 / 1. Caps/Num se consultan después del evento, no se simula la pulsación. La lectura Win32 pertenece al hilo de mensajes: verificar comportamiento en segundo plano con el binario nativo; la ventana diagnóstica debe tener foco para esta prueba. Micrófono se obtiene mediante Core Audio eConsole; no se invierte el mute por software al pulsar.
- BatteryControl: firma recuperada de la conversación original: `SetBatteryHealthControl(uBatteryNo:UInt8=1,uFunctionMask:UInt8=1,uFunctionStatus:UInt8=0/1,uReservedIn:UInt8[5]={0,0,0,0,0})`; salidas UInt16 `uReturn=0`, `uReservedOut=0`. Lectura original mantiene `uReserved` de 2 bytes y los arrays `uReturn` de 2 y `uFunctionStatus` de 5. Se valida firma y relectura.
- USB apagado, `APGeAction.SetFunction`, comandos 0A0F04 / 140F04 / 1E0F04 para 10/20/30%; 1E1F04 desactivado (umbral canónico 30). `GetFunction(4)` devuelve los mismos valores con último byte 00. Se comprueba la firma en runtime; solo UInt32/UInt64 de un parámetro. No se ha recuperado el tipo literal de la entrada del setter original. Escritura/relectura histórica no equivale a ensayo físico de cada umbral.
- LCD Overdrive: `AcerGamingFunction.SetGamingProfile`, OFF 0x10, ON 0x0001000000000010. Relectura `GetGamingProfile(0)` OFF 0x0000000001000000, ON 0x0001000001000000. Firma UInt64 y retorno 0 comprobados en el portado antes de considerar éxito.
- Eco con CA: probado en el ciclo V5 y en Energía V3/V4/V5. Se permite también en selección directa dentro del sobre conservador CA convencional y >=50%, con identificación HID de la alimentación; no se extrapola a PD.

## RGB dinámico

Confirmado por el usuario como probado históricamente en zonas, botón y tapa. Se recuperaron los IDs y la serialización del análisis anterior y las capacidades/rangos del archivo original `LightingProfile.ini`. No se recuperó la traza bruta de cada ensayo físico. No se presenta una prueba de hardware nueva.

ENE HID VID 0CF2 PID 5130, Usage Page FF5A, Usage 1. A1 enumera destinos, A2 selecciona, A3 comprueba capacidades; A4: `A4 device mode brightness speed direction R G B maskLo maskHi`. Teclado 21, cuatro bits de zona 1/2/4/8, máscara 0F. Botón 65 y tapa 83, máscara 01. Capacidades históricas 07FB (teclado) y 003B (botón/tapa); se consulta la máscara real antes de cada escritura. No se presupone el orden físico de los cuatro bits. La animación la ejecuta el controlador ENE, no se transmite una secuencia de colores desde Windows.

| Efecto | ID software Acer | ID HID | Teclado | Botón / tapa |
|---|---|---|---|---|
| Static | 00 | 02 | sí | sí |
| Breathing | 01 | 04 | sí | sí |
| Neon | 02 | 05 | sí | sí |
| Operating mode | 22 | 06 | si anunciado | si anunciado |
| Wave | 03 | 07 | sí | no |
| Shifting | 04 | 08 | sí | no |
| Zoom | 05 | 09 | sí | no |
| Meteor | 06 | 0A | sí | no |
| Twinkling | 07 | 0B | sí | no |

Brillo 0–100, velocidad 1–9 teclado y 1–5 botón/tapa para efectos animados; dirección 0/1. Static usa velocidad/dirección 0; Operating mode 0/0/0, elección explícita, nunca se activa automáticamente. No se reproduce el destello RGB en cambios de perfil. Se conserva el modo estático para las cuatro zonas independientes. Los datos de capacidad no son lectura de color o efecto actual. Los reportes de modo Direct no se recuperaron y no se exponen como comando separado.

## Integración modular y diagnóstico

`Runtime` (`predator_controller`) recibe un HWND del host y callbacks para OSD, activación y sesión. Raw Input, Core Audio y WMI notifican por eventos. El listener COL06 opcional bloquea en E/S overlapped cancelable con un único hilo durante la vida del runtime, y publica únicamente el perfil verificado. El host conserva el bucle de mensajes; no se crea interfaz definitiva. Se usan los trece OSD originales y sus siete escalas. La activación del botón físico se entrega al callback, que la aplicación futura conectará a `predator_activation` para restaurar ventana / IPC. No se abre PredatorSense desde el código. No se incluyen los PNG propietarios en este ZIP.

Comandos después de compilar con MSVC: `event-monitor <carpeta OSD>` (sin escrituras de perfiles), `event-monitor <carpeta OSD> --confirm` (habilita ciclo físico CA, requiere aislamiento), `led-effect <keyboard|button|lid> <mask> <ID HID decimal> <brightness> <speed> <direction> <R> <G> <B> --confirm`. Ejemplo teclado Wave: `led-effect keyboard 15 7 50 5 0 255 0 0 --confirm`. Ejemplo botón Breathing: `led-effect button 1 4 50 3 0 255 0 0 --confirm`. Tapa Neon: `led-effect lid 1 5 50 3 1 0 0 255 --confirm`. Para restaurar colores, usar los valores elegidos anteriormente; no se dispone de lectura del efecto actual.

## Límites y validación

- Los ocho tests portables CTest ejecutan las codificaciones, validación de entradas, rutas de OSD y lógica pura. No ejecutan el código Win32 ni el hardware. La compilación MSVC y ensayo físico del nuevo portado están pendientes.
- Caps/Num en segundo plano y reanudación real, suscripción WMI nativa, detector Raw Input y renderizado automático requieren validación del nuevo binario, no repetición de ingeniería inversa.
- CPU: se conserva el reloj reportado por PDH y porcentaje de performance/utility. No se ha recuperado un método probado para reloj efectivo por núcleo sin controlador adicional; no se publica como dato efectivo. RAM e HWiNFO conservados como referencias históricas.
- GPU: DXGI/WDDM por LUID, memoria y temperatura opcional; falta prueba del binario con NVIDIA activa. No se despierta deliberadamente la dGPU por defecto. No se certifica D3cold.
- OSD: parámetros de duración 1000 ms y margen superior 2% de altura provienen de la referencia previa, no se ha recuperado el registro bruto de la medición/desensamblado. No cambiar estética ni escalar más allá de los recursos originales.
- Sin escrituras automáticas al arranque, sin modificación BIOS/EC o tablas térmicas. La selección de efectos y ajustes exige confirmación y guardas originales.
