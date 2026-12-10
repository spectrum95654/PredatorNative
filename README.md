# PredatorNative v0.5.28

Bibliotecas C++17 / Win32 para Acer Predator Helios Neo 16 PHN16-73 (BIOS V1.28), AMD64 exclusivamente. Aplicación Win32 unificada PredatorSettings (módulos PredatorRGB, PredatorCooling y Sistema); PredatorHotkeys sigue pendiente. Sin servicio propio, drivers adicionales ni dependencia del software de usuario Acer. Restauración RGB autónoma mediante tarea opcional; los ajustes del equipo son exclusivamente manuales. PowerShell se utiliza para compilación/diagnóstico y registro opcional de tareas, no es dependencia de las bibliotecas. Desde v0.5.1 no existe detección de servicios ni procesos Acer en producción. Los registros históricos conservan las condiciones originales de ensayo.

## Compilar en GitHub

Subir todo el contenido de este directorio, incluyendo `.github/workflows/build.yml`, a la raíz del repositorio. Actions > Build PredatorSettings x64. El workflow compila PredatorSettings y sus dependencias, verifica AMD64 PE32+ y publica un solo artefacto: `PredatorSettings-v0.5.24-x64` con PredatorSettings.exe. Las demás bibliotecas y el diagnóstico se conservan en el código fuente. No instala nada ni realiza pruebas de hardware en CI.

Compilación local equivalente (Visual Studio 2022, CMake):

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target PredatorSettings --parallel
```

Actions ejecuta las doce suites portables antes de compilar los ejecutables. Las pruebas se pueden ejecutar también sin Windows con `-DPREDATOR_PROTOCOL_TESTS_ONLY=ON`. Esas suites no validan el transporte Windows.

## PredatorSettings — iluminación RGB

`PredatorSettings.exe` abre el editor Win32 con teclado estático por zonas o efecto dinámico global, botón y tapa; `PredatorSettings.exe --restore` aplica preferencias guardadas y finaliza.  Carga automática de preferencias al abrir; aplicación automática por dispositivo tras 300 ms sin cambios; preferencias RGB en RAM y guardado único al cierre si hay cambios efectivos, sin botón Aplicar; operaciones HID y temporizador serializadas en un hilo temporal, sin bloquear la GUI durante la comunicación; selector de color nativo, dirección exclusiva de Onda, cabecera con créditos y ventana con esquinas nativas de Windows 11. Color editable exclusivamente en Estático para los seis elementos. Brillo 0–100 mediante barra para los tres elementos (salvo Operating Mode), incluido el botón de perfiles tras la nueva observación del usuario con OpenRGB. Brillo y velocidad editables también por teclado (Enter o perder foco; fuera de rango se restaura el valor anterior). Velocidad por barra: teclado 1–9, botón y tapa 1–5. Color negro 000000 para apagar en Estático; la respuesta física al brillo del botón debe comprobarse en PredatorSettings. Zonas numeradas 01–04, máscaras sin cambios. Altura automática según pestaña y efecto, ancho fijo de 520 px lógicos. Tres módulos principales con iconos GDI: PredatorRGB (tres pestañas de iluminación), PredatorCooling y Sistema; selectores y barras a ancho completo, cuatro zonas de color en una fila, sin casillas de activación, Segoe UI 12/13 px. Operating Mode experimental. Temporizador en Sistema, interruptor de 0/30 s con lectura inicial, operación asíncrona, reconocimiento de respuesta de escritura FF y relectura obligatoria; sin cuadros de confirmación/error de aplicación, sin barra de estado ni generación de archivos de registro (incluido --restore). Ver [manual, condiciones y pruebas](docs/PREDATOR_RGB.md). Inicio de sesión mediante tarea opcional; suspensión experimental deshabilitada por defecto. No depende de Hotkeys ni de un ejecutable Cooling separado; el modo --restore no consulta ni modifica el apartado Sistema.

## PredatorSettings — configuración del equipo

Al abrir PredatorSettings, después de la lectura inicial del temporizador, el apartado Sistema consulta en segundo plano el modo MUX configurado (Optimus, NVIDIA, automático), límite de carga (80/100 %), carga USB con el equipo apagado (desactivada o corte al 10/20/30 %), Overdrive LCD, animación de arranque (POST). Los controles permanecen ocultos hasta leer su estado. Se aplica automáticamente cada selección confirmada o pulsación del interruptor, y se verifica mediante relectura. No hay botón Releer; si falla una consulta, reabrir la aplicación permite repetirla. El MUX no reinicia Windows automáticamente. Sin restauración automática de esos ajustes ni polling. RGB y Sistema comparten una sola ventana, no se ejecutan en paralelo. Ver [manual de Settings](docs/PREDATOR_SETTINGS.md).

## Bibliotecas estáticas

| Módulo | Función |
|---|---|
| protocol | Tramas, codificación, decodificación y validación, sin hardware |
| platform | Validación de modelo/BIOS, alimentación y mutex |
| hid | Transporte HID Acer |
| wmi | Transporte COM/WMI y protocolo BatteryControl |
| profiles | Cinco perfiles |
| buttons | COL06, ciclo según alimentación, despacho de OSD y callback Predator |
| fans | AUTO, MAX, manual CPU/GPU/ambos |
| sensors | Temperaturas y RPM |
| telemetry | Referencias históricas DDR5, sin consultas |
| graphics | Comprobación puntual de NVIDIA exclusivamente para MUX |
| lighting | ENEK5130, RGB estático y dinámico, cuatro zonas + botón + tapa |
| mux | Optimus, NVIDIA, automático |
| battery | Límite 80/100% |
| usb | Carga USB apagado y umbral |
| display | Overdrive LCD |
| keyboard | Estado, brillo reportado y temporizador 0/30 s |
| power | Identificación CA/batería/PD |
| osd | Indicadores originales, selección por estado y renderizado |
| events | Eventos tipados, despacho síncrono |
| audio | Core Audio: mute y cambio de endpoint |
| touchpad | APGeEvent ON/OFF, registro solo referencia |
| resources | 91 OSD por estado/DPI y catálogo de 33 iconos/logos |
| config | Preferencias OSD y hardware, archivos versionados separados |
| session | Notificaciones WTS, alimentación y suspensión/reanudación |
| activation | IPC de instancia única, restauración de ventana |
| controller | Enrutamiento de los 13 OSD y activación/sesión |

Información experimental sin acceso al hardware: `predator_diag profile-info`, `predator_diag memory-info`. Ver `docs/ENERGY_REFERENCE.md`.

`predator_settings` se retira y se sustituye por cinco módulos especializados. Consultar `docs/portado_v020.md` para evidencia y limitaciones.

## Diagnóstico

Primero probar lecturas (PowerShell x64, administrador, carpeta del exe):

```powershell
.\predator_diag.exe model
.\predator_diag.exe profile
.\predator_diag.exe fans
.\predator_diag.exe sensors
.\predator_diag.exe mux
.\predator_diag.exe battery
.\predator_diag.exe usb
.\predator_diag.exe overdrive
.\predator_diag.exe keyboard
```

`sensors --gpu` y la comprobación previa a MUX NVIDIA pueden afectar el estado energético de la GPU. `led-info` selecciona el destino ENE por Feature Report; `button` escucha durante un máximo de 30 segundos.

Las escrituras de diagnóstico requieren confirmación explícita; el editor RGB aplica los cambios del usuario automáticamente. Se exige modelo/BIOS esperado, CA y batería >=50% para los módulos que lo requieren; perfiles según política compartida. La herramienta no enumera, detiene ni desinstala servicios o procesos Acer y no reinicia el equipo. Está concebida para sustituir el software Acer, no para garantizar coordinación con otros escritores del mismo hardware. No ejecutar pruebas manuales de ventiladores bajo carga; empezar en Equilibrado/AUTO, con el equipo en reposo. Restaurar AUTO al finalizar cada ensayo. La biblioteca no mantiene un supervisor térmico residente. Verificar el estado real si hay un error; el código no garantiza rollback de todos los ajustes.

Comandos de escritura disponibles, **solo después de validar las lecturas** (ejemplos, no ejecutar todos automáticamente):

```powershell
.\predator_diag.exe mux-set 3 --confirm
.\predator_diag.exe keyboard-timeout 30 --confirm
.\predator_diag.exe fans-manual both 60 75 --confirm
.\predator_diag.exe fans-set auto --confirm
```

MUX: 1 Optimus, 2 NVIDIA, 3 automático. No reinicio automático; la lectura confirma la configuración solicitada, no la ruta de pantalla física. Manual CPU/GPU: los valores del canal no seleccionado se ignoran; el canal seleccionado admite 50–100%. El puerto nativo exige empezar en AUTO antes de aplicar otra configuración manual.

RGB: `led-static keyboard 1 50 255 0 0 --confirm` controla máscara 1; máscaras 1,2,4,8 identifican zonas lógicas, 15 todas. `button` y `lid` usan máscara 1. El orden físico de las máscaras debe corroborarse en la implementación nativa; no se afirma relectura de color.

## Estado de las bibliotecas

Ver [recortes v0.4.3](docs/PORTADO_043.md), [consolidación](docs/PORTADO_042.md), [trazabilidad completa de las 26 bibliotecas](docs/TRAZABILIDAD.md), [referencias experimentales](docs/ENERGY_REFERENCE.md) y [evidencias disponibles](docs/EVIDENCIAS.md). Los documentos PORTADO_040/041 y portado_v020 son históricos, no listas actuales de faltantes.

- CA convencional: cinco perfiles. Batería y PD reconocida: Eco y Equilibrado; las otras tres opciones se excluyen del ciclo. Lecturas HID/Win32 incoherentes o desconocidas bloquean escrituras. Los márgenes conservadores de ensayo para Turbo y Eco sin CA convencional se distinguen de la disponibilidad OEM. No hay cambios automáticos al desconectar el cargador.
- `predator_profiles`: `profile_available`, `profile_write_allowed`, `next_available_profile`, `cycle_profile` son las mismas reglas para selección y botón. `cycle_profile_on_ac` conserva la envolvente histórica V5, no es la ruta normal.
- `predator_lighting`: nueve efectos de firmware, incluido estático según capacidades, seis zonas. Se conserva el modo Direct en documentación como pendiente de recuperar su trama, no se equipara con Static. No se ha recuperado la correspondencia izquierda/derecha de máscaras del registro bruto; no se invalida la prueba física anterior del usuario.
- `predator_config`: `HardwarePreferences` opcionales guardadas explícitamente, sin aplicar nada al arrancar ni afirmar que representan el estado de hardware.
- `Runtime`: reabre HID, Raw Input, Core Audio y APGeEvent después de suspensión, y emite evento de cambio de alimentación para la futura interfaz. Sin temporizador de monitorización permanente.
- `predator_resources`: catálogo de 19 iconos SVG y 14 logotipos, además de los 91 OSD originales. Se importan localmente, sin redistribuir gráficos de Acer.

## Diagnóstico modular

```powershell
.\predator_diag.exe profile-available
.\predator_diag.exe button
.\predator_diag.exe button-predator-test
.\predator_diag.exe button-cycle --confirm
.\predator_diag.exe event-monitor local_assets/01_OSD/OSD_13_principales
.\predator_diag.exe event-monitor local_assets/01_OSD/OSD_13_principales --confirm
.\predator_diag.exe assets-check local_assets/01_OSD/OSD_13_principales
.\predator_diag.exe graphics-assets-check local_assets
.\predator_diag.exe battery-health
.\predator_diag.exe sensors --aux
```

`button` no escribe. `button-cycle` y `event-monitor --confirm` habilitan cambios reales con comprobaciones de alimentación, modelo y relectura; mantener el equipo en reposo y ventiladores AUTO. `button-predator-test` solo simula el callback. `sensors --aux` consulta el selector histórico 0301 sin asignarle nombre físico. `event-monitor` no es la aplicación definitiva.

Ejemplos de RGB, después de comprobar capacidades:

```powershell
.\predator_diag.exe led-effect button 1 4 50 3 0 255 0 0 --confirm
.\predator_diag.exe led-effect lid 1 5 50 3 1 0 0 255 --confirm
.\predator_diag.exe led-effect keyboard 15 7 50 5 0 255 0 0 --confirm
```

**Validación:** 12 suites portables; falta compilación MSVC y prueba física de esta versión. No se promete frecuencia efectiva CPU, D3cold, lectura de efecto RGB actual ni validación NVIDIA bajo carga. Las pruebas históricas y las nuevas se distinguen en la matriz. No se modifica BIOS/EC, tablas térmicas, ni se añaden drivers/servicios. PredatorSettings reúne iluminación, ventiladores y configuración del equipo; Hotkeys sigue pendiente.

## Respaldo de monitorización

El código CPU/RAM/GPU retirado, sus cabeceras, diagnóstico y configuración original se conservan en [`backup/monitorizacion/`](backup/monitorizacion/README.md), junto con scripts de investigación y pruebas WDDM independientes. No se compilan en el proyecto principal ni se empaquetan con el binario.

Desde v0.5.15 PredatorSettings solicita elevación UAC. Registrar nuevamente la tarea RGB con `tools/Install-PredatorRGBTask.ps1` desde PowerShell elevado en la misma cuenta propietaria de `settings.ini`. Si WMI sigue devolviendo acceso denegado, los controles sin estado confirmado quedan ocultos; no cambiar permisos del sistema indiscriminadamente.

Desde v0.5.19 se conserva el brillo RGB (0–100) de cada dispositivo en settings.ini al cierre. Los modos normales conservan su brillo en light; Modo operativo conserva el último brillo editable en rgb_brightness (índice 0 teclado, 1 botón, 2 tapa), sin enviarlo al hardware mientras ese efecto está activo. Los INI antiguos siguen siendo legibles; si no existe ese dato para Modo operativo se utiliza 50. No se guarda el brillo de pantalla.

En v0.5.23, Sistema muestra el límite de carga al 80 % debajo de Carga USB apagado, siempre fuera de la sección desplegable Batería, que contiene únicamente datos informativos y está contraída al iniciar. Desde v0.5.26, la telemetría no se consulta al abrir la aplicación: solo se lee al expandir Batería, volver a Sistema con Batería expandida y recibir notificaciones de alimentación/carga mientras ese apartado está activo. Al ocultarlo se cancelan peticiones pendientes y suscripciones; una lectura ya iniciada puede finalizar. No hay sondeo continuo.

En v0.5.24 la lectura WMI alternativa de temperatura admite la ausencia de ReturnValue en COM/DCOM si ExecMethod ha tenido éxito y uReturn contiene una temperatura válida. Un False explícito o un error de consulta siguen rechazándose. El usuario confirmó uReturn=2964 (23,25 °C) sin ReturnValue.

## v0.5.27: PredatorCooling integrado

Tres módulos nativos con iconos GDI. Cooling lee el modo y las consignas al entrar, lee temperaturas y RPM de CPU/GPU cada segundo después de finalizar la consulta anterior, solo mientras está seleccionado y la ventana no está minimizada. Sin sondeo de ventiladores al abrir en RGB. Ajustes Automático, Máximo y Personalizado (50–100 %); edición numérica al confirmar y barra al soltar o mediante teclado. Los cambios de modo y consigna conservan las protecciones de ensayo (modelo/BIOS, CA y batería >=50 %, perfil Equilibrado y guardas térmicas manuales). Los cambios de modo pasan por AUTO cuando el protocolo existente lo exige. No se implementan curvas ni se modifica el perfil. La edición de consignas dentro del mismo modo manual requiere validación física; no hay restauración de ventiladores al iniciar. Ver [PredatorCooling](docs/PREDATOR_COOLING.md).

## v0.5.28: PredatorCooling

Paneles CPU/GPU independientes con temperatura y RPM destacadas y controles manuales de 0–100 %, paso 1. Se reconocen las combinaciones WMI 0x43 (CPU manual), 0xC1 (GPU manual) y 0xC3 (ambos manuales); los interruptores Automático son independientes. Ambos en automático se representa como modo Automático global (0x41). El estado y las consignas se consultan junto con los sensores únicamente en Cooling visible y no minimizado. El usuario confirmó 0 % en ambos manuales y 10 % en el modo mixto mediante PredatorSense y relectura WMI; las escrituras nuevas desde PredatorSettings y su comportamiento térmico siguen pendientes de ensayo físico. Las protecciones de escritura existentes y la independencia de perfiles/RGB se conservan.

## v0.5.29: monitorización acotada

Las lecturas de RPM y temperatura de PredatorCooling se inician únicamente con el módulo seleccionado y la ventana visible y no minimizada. Al salir se cancela la pasada entre llamadas WMI; las llamadas ya iniciadas pueden terminar. Las comprobaciones de seguridad de escrituras aceptadas siguen activas.

## v0.5.30: intervalo de consulta Cooling

Sistema permite elegir 1 o 2 segundos entre consultas individuales de sensores (2 por defecto). El selector es una preferencia de sesión en RAM; settings.ini y --restore permanecen exclusivamente RGB. Cooling consulta modo y consignas al entrar y al modificar, y alterna cuatro sensores en lecturas separadas; cada sensor se actualiza como mínimo cada 4 u 8 segundos respectivamente. El temporizador de un disparo se rearma después de la finalización; no hay ráfagas periódicas de cuatro sensores ni consultas fuera de Cooling visible. Las guardas de escritura se conservan. Altura cliente de Sistema 466/764 px, contraído/expandido, a 96 DPI; no se añade desplazamiento.

## v0.5.31: PredatorHotkeys y Cooling

Cuatro módulos con iconos GDI. Cooling utiliza un intervalo fijo de 1000 ms entre consultas individuales (al menos cuatro segundos por vuelta); sin selector en Sistema. La interfaz mantiene su ciclo de vida temporal. `PredatorSettings.exe --hotkeys` ejecuta un receptor oculto independiente con escucha de COL06, Raw Input, notificaciones de micrófono y panel táctil. No carga preferencias RGB, controles de GUI ni sondeo de sensores. El botón Predator abre o restaura la interfaz; el botón de perfiles conserva la política de alimentación y no cambia RGB, Cooling ni Sistema. Los indicadores OSD son nativos de texto por defecto; si existe una carpeta OSD de recursos originales importados junto al EXE, intenta usar esos recursos. Los botones Iniciar/Detener escucha controlan la sesión; no instalan tareas. Inicio opcional con tools/Install-PredatorHotkeysTask.ps1, eliminación con tools/Remove-PredatorHotkeysTask.ps1. --restore permanece exclusivamente RGB; no se modifica settings.ini. Se recomienda probar con los servicios Acer aislados para evitar doble procesamiento de teclas. No se afirma validación física ni consumo medido de la nueva instancia residente.
