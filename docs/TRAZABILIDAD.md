# Matriz de trazabilidad — 26 bibliotecas

Cada fila vincula el hallazgo o responsabilidad a la API de C++, a las pruebas offline y a la validación restante. P = prueba portable; H = confirmación histórica por archivos o usuario; N = requiere prueba nativa. Las 26 bibliotecas existen, pero el número no equivale a porcentaje de funcionalidad terminada. Se conservan referencias incluso donde el registro bruto no se ha recuperado. Ver EVIDENCIAS.md, ENERGY_REFERENCE.md, PORTADO_041.md y PORTADO_042.md.

| Biblioteca | Investigación / responsabilidad | Código / prueba | Estado y límite |
|---|---|---|---|
| protocol | HID A0, valores WMI, LUID | protocol.cpp; protocols | P; N transporte |
| platform | PHN16-73 / V1.28, siete servicios, mutex | platform.cpp | N guardas Windows; no toca servicios |
| hid | 1025:174B COL01 FF05, COL06 04 85 FF | hid.cpp; protocols/buttons | H/P decodificación; N transporte |
| wmi | ROOT\\WMI, APGe_0, firmas UInt32/64 y BatteryControl | wmi.cpp; recovered/config | H/P tramas; N firmas COM |
| profiles | 5 perfiles, orden V5, PL1/PL2 y GPU; fuente | profiles.cpp, profile_cycle.hpp, profile_reference.hpp; reference/consolidation | H/P; N escritura PD y ciclo integrado |
| buttons | COL06 y Predator E0 75 break 03 | buttons.cpp, input_protocol.cpp; buttons/recovered | H (Predator según registro de conversación)/P; N |
| fans | AUTO/MAX/manual independientes, 50–100% paso 1 | fans.cpp, config_protocol.cpp; config | H/P; N relectura/seguridad |
| sensors | 0101 CPU, 0201 CPU RPM, 0601 GPU RPM, 0A01 GPU temp; 0301 auxiliar optativo | sensors.cpp; protocols | H/P; N auxiliar sin clasificación física |
| telemetry | DDR5 4000/6400, referencias históricas; PDH y RAM activa descartados | telemetry.cpp, memory_reference.hpp; reference/lean_reference | H/P; sin monitorización |
| graphics | DXGI/WDDM histórico (299/299 y 270/270); solo comprobación NVIDIA antes de MUX en producción | graphics.cpp; backup/monitorizacion/tests (parser histórico independiente) | H reposo/P parser; seguimiento de GPU descartado; N comprobación MUX |
| lighting | ENE 0CF2:5130 FF5A A1–A4, 21/65/83, seis zonas, nueve efectos | lighting.cpp, lighting_protocol.cpp; lighting/recovered | H por usuario todos efectos/zonas; P tramas recuperadas; N; Direct/lectura actual y mapa físico bruto no recuperados |
| mux | 0102/0202/0302; 3 modos, relectura, reboot aparte | mux.cpp; config | H/P; N |
| battery | 80/100, BatteryControl firma y estado, salud | battery.cpp; recovered | H escritura/relectura; N; no prueba de umbral físico |
| usb | APGeAction GetFunction(4), 10/20/30%, OFF | usb.cpp; config/recovered | H escritura/relectura; N firma literal y umbrales físicos |
| display | GetGamingProfile(0), SetGamingProfile 0x10/0x1000000000010 | display.cpp; config/recovered | H escritura/relectura; N |
| keyboard | 0/30 s; Caps 3A VK14, Num 45 VK90, mic 66 VK7E | keyboard.cpp; config/recovered/modular | H/P; N estado global en segundo plano |
| power | GetACStatus 00/01/04, PD 65/100 W observado | power.cpp, power_protocol.cpp; power_osd/consolidation | H/P; N cambios fuente |
| osd | 13 estados, WIC, alfa, topmost, no focus, 7 DPI | osd.cpp, osd_protocol.hpp; power_osd/modular/recovered | H recursos/P rutas; N posición/duración exacta |
| events | eventos tipados y despacho | events.cpp; modular | P; N integración |
| audio | Core Audio mute, endpoint eCapture/eConsole | audio.cpp; modular | H eventos/P enrutado; N callbacks |
| touchpad | APGeEvent 01 82 02/00, registro no fiable | touchpad.cpp, input_protocol.cpp; recovered/modular | H por usuario/P parser; N suscripción |
| resources | 91 PNG OSD, 19 SVG, 14 logos locales | resources.cpp; modular/consolidation | P catálogo; N uso visual; no distribución |
| config | OSD, hardware opcional, archivo versionado | config.cpp; modular/consolidation | P codec; N persistencia Windows; sin aplicación automática |
| session | WTS, suspensión/reanudación, cambios CA | session.cpp; modular | P ruta semántica; N reconexión real |
| activation | instancia única y evento de apertura | activation.cpp; modular/buttons | P callback; N IPC y futura ventana |
| controller | Runtime integra fuentes, OSD, perfil, sesión | controller.cpp, runtime.cpp; modular/buttons | P rutas; N Win32, reposo CPU/RAM |

## Política de cierre

No se amplía el número de bibliotecas. No se descarta ninguna validación anterior por falta de portado. No se marca un ensayo físico nuevo como aprobado sin el registro del binario. Se preservan los valores exactos de potencia y RAM en ENERGY_REFERENCE.md. No se modifica BIOS/EC, MSR, tablas térmicas ni drivers; no hay servicios propios, interfaz definitiva, destello RGB de perfil, BlueLight Shield ni persistencia RGB previa a Windows. Los recursos Acer se mantienen en local.
