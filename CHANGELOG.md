# v0.5.5 — Editor compacto y diagnóstico del temporizador
- Cabecera `PredatorRGB V0.5.5 PHN16-73`, créditos conservados. Segoe UI 12 px, cabecera 16 px, cliente 630×398 a 96 DPI; fondo uniforme y controles compactos. Esquinas DWM conservadas.
- Zona 01–04 (máscaras internas 01/02/04/08 intactas).
- Botón de perfiles 65 sin edición de brillo; byte fijo 100 excepto OPMODE 0. Estático transmite RGB exacto, incluido negro. Preferencias antiguas de brillo 0 ya no significan apagado; seleccionar negro. Observación física del usuario: Operating Mode apaga el LED del botón; propósito no confirmado, sigue experimental.
- Temporizador conserva tramas originales de 65 bytes y añade trazas completas de TX/RX, estado SetFeature y errores Win32. Reintenta GetFeature sin repetir SetFeature; pausa tras init/escritura. No se declara corregido físicamente; comprobar logs.
- Actions solo PredatorRGB.exe. Sin archivos nuevos/eliminados, 26 bibliotecas y backup intactos.

# v0.5.4 — Temporizador y editor RGB
- Orden visual, separación de teclado, iluminación adicional y temporizador, Segoe UI y encabezado con créditos.
- Color editable solo en Static; campos de color ocultos para efectos dinámicos, valores anteriores conservados al cargar; nuevos efectos reciben color fijo 00AEC7 (referencia visual Acer, no modo automático probado).
- Temporizador 0/30 s mediante interruptor GDI/Win32, lectura inicial y escritura puntual en hilo temporal; estado sin verificar si falla; registro `last_timer.log`.
- Espera de respuesta escalonada 20/60/120 ms en consultas de temporizador; verificación posterior aunque falle la respuesta de escritura, sin repetir escrituras. El fallo físico previo aún no está confirmado resuelto.
- Botón 65 en estático a brillo 0: A4 modo 01 si el bit de capacidad 0 se anuncia, RGB negro en caso contrario. No se usa modo 01 en teclado (puede ignorar máscaras). Preferencia de color original conservada. Pendiente validación física PHN16-73.
- Operating Mode 06 se conserva, etiquetado experimental: significado físico no confirmado en este modelo. No se coordina con Hotkeys.
- Actions publica solo PredatorRGB.exe. Sin archivos eliminados ni bibliotecas nuevas.

# v0.5.3 — Interfaz nativa y selector de color
- Cabecera `PredatorRGB Version PHN16-73` y `By Abel Elias Ledo Amachi`.
- Selector Win32 ChooseColorW para zonas estáticas, color global, botón y tapa; edición hexadecimal conservada.
- Dirección solo para Onda; normalización a 0 para otros efectos en edición y restauración. Etiquetas izquierda/derecha pendientes de comprobar físicamente.
- Estilos Common Controls v6 y esquinas de ventana DWM Windows 11; sin frameworks.
- Sin leyenda de casillas ni barra de mensajes ni cuadros modales de éxito/error de guardado. Diagnóstico manual en `last_apply.log` y botones Reintentar en caso de error.
- Preferencias, temporizador independiente, protecciones de hardware, bibliotecas y backup conservados. Actions publica solo PredatorRGB.exe.

# v0.5.2 — Lógica RGB y preferencias

- Teclado con un único selector de efecto y brillo global; colores por máscara 01/02/04/08 solo en Static. Efectos dinámicos emiten un único A4 con máscara 0F. Botón y tapa independientes.
- Carga automática de preferencias al abrir, sin botón Recargar. No se inventa lectura actual del hardware. Preferencias anteriores incompatibles se presentan para revisión y no se restauran automáticamente como efectos parciales.
- Aplicar y guardar RGB independiente del temporizador. Temporizador se aplica y verifica explícitamente, conservando colores guardados. Restauración silenciosa informa ambos resultados independientemente.
- Recuperada consulta inicial de versión COL01 del script original, lecturas de estado con reintentos acotados y cabecera hexadecimal en errores. Sin reintento de escrituras.
- Actions publica solo PredatorRGB.exe, AMD64. Sin comprobación de servicios Acer.

# v0.5.1 — PredatorRGB ejecutable independiente

- Actions compila solo el objetivo PredatorRGB en Release AMD64 y publica solo PredatorRGB.exe; verifica la cabecera PE y calcula SHA-256 en el registro de CI.
- Eliminadas la función require_isolated, la enumeración de servicios/procesos y todas sus llamadas en el código activo. Se mantienen modelo/BIOS, validación HID/WMI, exclusión de transacciones y guardas de alimentación/temperatura existentes.
- No se eliminan ni modifican servicios Acer en el equipo desde el programa. No se garantiza coexistencia con otros escritores del hardware.
- Las 26 bibliotecas, herramientas, pruebas y backup permanecen en el repositorio. No se altera la evidencia histórica.
- MSVC y hardware siguen pendientes de validación.

## v0.5.0

- Primer ejecutable independiente PredatorRGB con editor Win32 y modo silencioso `--restore`.
- Preferencias RGB exclusivas, agrupación de máscaras y prevalidación de capacidades.
- Tarea autónoma al inicio de sesión opcional y disparador de reanudación experimental.
- Se conservan las 26 bibliotecas, diagnóstico y respaldo de monitorización.
- 11 suites portables; MSVC y hardware pendientes.

# v0.4.4 — Respaldo de monitorización

- Código anterior CPU/RAM/GPU preservado en `backup/monitorizacion/v0.4.2/`, con cabeceras, diagnóstico y CMake originales.
- Parser y pruebas históricas WDDM trasladados a un proyecto independiente, fuera de la compilación principal.
- Scripts originales conservados sin cambios. Las 26 bibliotecas activas permanecen intactas.

# v0.4.3 — Recorte de monitorización

- Eliminados PDH, consultas WDDM, DXGI y monitorización CPU/RAM/GPU del binario.
- telemetry conserva únicamente referencias estáticas; graphics verifica NVIDIA solo al seleccionar MUX exclusivo.
- Parser WDDM histórico trasladado a pruebas, sin enlazarlo en producción.
- Se conservan 26 bibliotecas, referencias HWiNFO, temperaturas y RPM, OSD y demás controles.
- Objetivo 2 MiB de RAM privada residente, todavía no medido.

# v0.4.2 — Consolidación de investigación

- 26 bibliotecas sin módulos adicionales. Política de perfiles compartida para selección y ciclo; CA cinco, batería/PD Eco y Equilibrado; comprobaciones de fuente y márgenes conservadores explícitos.
- Catálogo de 33 recursos adicionales originales (19 SVG + 14 logotipos), sin redistribuir archivos Acer.
- Preferencias de hardware tipadas y versionadas, validación de parámetros, sin escrituras de restauración automáticas.
- Runtime reconecta suscripciones y listener HID al reanudar; evento de cambio de alimentación; errores de fuentes aislados.
- Selector auxiliar 0301 optativo y no clasificado. Referencias de HWiNFO conservadas.
- Matriz de 26 bibliotecas, índice de evidencia y novena suite portable. Compilación Windows y validación física pendientes.

# v0.4.1

- Portado de efectos RGB A4 y validación de capacidades por dispositivo.
- Decodificadores Raw Input Predator/Caps/Num/mic y APGeEvent touchpad.
- Setters recuperados de batería, USB y Overdrive; firma BatteryControl corregida.
- Runtime de eventos modular, listener HID cancelable, diagnóstico físico de OSD y activación.
- 26 bibliotecas conservadas. Ver `docs/PORTADO_041.md` para límites y pruebas.

# Changelog

## 0.4.0
- 26 bibliotecas; events, audio, touchpad, resources, config, session, activation y controller.
- Despacho de 13 OSD, cambio de endpoint, estado confirmado de teclado/touchpad, IPC local y notificaciones de sesión.
- Inventario SMBIOS RAM, salud de batería y vista GPU por LUID de solo lectura.
- Firmas candidatas de escritura de batería/USB/Overdrive conservadas, deshabilitadas por defecto al no recuperar evidencia literal.
- 7/7 suites portables; MSVC/PHN16-73 pendientes.

## 0.3.2
- Ciclo V5 completo en CA convencional, incluso Turbo -> Eco. Política separada de set_profile; fuera de CA validada no cambia el perfil.
- Escucha COL06 persistente y descarte de reportes no coincidentes sin reiniciar el plazo.
- Despacho independiente de notificación de perfil/OSD y solicitud de apertura Predator; mecanismo físico Predator pendiente de recuperar.
- Diagnóstico de una pulsación real y simulación explícita del callback Predator.
- Sexta suite de pruebas portables; compilación MSVC y ensayo físico pendientes.

## v0.3.1
- Referencias HWiNFO CPU/RAM y NVIDIA V3/V4 de solo lectura, sin dependencias.
- OSD: 13 mapeos de estado, posición superior central proporcional y 1000 ms como referencia histórica aún sin evidencia original recuperada; protección contra temporizadores antiguos.
- Quinta suite de pruebas portables; sin cambio de protocolos de escritura.


## 0.3.0
- Añadidas bibliotecas power y osd; 18 targets estáticos.
- GetACStatus HID + Win32; clasificación CA/PD/no reconocido.
- Renderer WIC/Win32 con 13 estados y selección de 7 escalas; importación local de recursos originales.
- Core Audio callback de mute, consulta Caps/Num y registro touchpad solo como referencia.
- Matriz de funcionalidades, arquitectura, decisiones, validación y documentación OSD.
- Pruebas portables de power y OSD. Compilación Windows y ensayos físicos pendientes.

## 0.2.0
- 16 bibliotecas, portado de ventiladores manuales, MUX, batería, USB, LCD y teclado. Véase docs/portado_v020.md.
