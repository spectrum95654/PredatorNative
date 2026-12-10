# PredatorSense Native v0.5.49

Bibliotecas C++17 / Win32 para Acer Predator Helios Neo 16 PHN16-73 (BIOS V1.28), AMD64 exclusivamente. Aplicación Win32 unificada PredatorSense Native (Rendimiento, Refrigeración, Iluminación y Sistema). Sin servicio propio, drivers adicionales ni dependencia del software de usuario Acer. Restauración RGB autónoma mediante tarea opcional; los ajustes del equipo son exclusivamente manuales. PowerShell se utiliza para compilación/diagnóstico y registro opcional de tareas, no es dependencia de las bibliotecas. Desde v0.5.1 no existe detección de servicios ni procesos Acer en producción. Los registros históricos conservan las condiciones originales de ensayo.

## Compilar en GitHub

Subir todo el contenido de este directorio, incluyendo `.github/workflows/build.yml`, a la raíz del repositorio. Actions > Build PredatorSenseNative x64. El workflow compila PredatorSenseNative y el instalador, verifica ambos AMD64 PE32+ y publica `PredatorSenseNative-v0.5.49-x64` con el instalador EXE y el ZIP portable. Las demás bibliotecas y el diagnóstico se conservan en el código fuente. No instala nada ni realiza pruebas de hardware en CI.

Compilación local equivalente (Visual Studio 2022, CMake):

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target PredatorSenseNative_Setup_x64 --parallel
```

Actions ejecuta las trece suites portables antes de compilar los ejecutables. Las pruebas se pueden ejecutar también sin Windows con `-DPREDATOR_PROTOCOL_TESTS_ONLY=ON`. Esas suites no validan el transporte Windows. La compilación normal excluye las pruebas y el diagnóstico. Para construir el diagnóstico histórico, configure con `-DPREDATOR_BUILD_DIAGNOSTICS=ON` y compile `--target predator_diag`; para habilitar pruebas adicionales, configure con `-DPREDATOR_BUILD_TESTS=ON`.

## Pulido visual (v0.5.49)

- Rendimiento: tarjeta de 96 DIP, texto regular, etiquetas Estado del proceso y Activar Predator Hotkeys.
- Sistema: porcentajes editables con control Win32 UpDown, validación 0–100 y min/max antes de aplicar; clase 0 eficiencia y clase 1 rendimiento en topología 0/1. Se conservan los GUID de PowrProf, la escritura verificada y el impulso común.
- Créditos legibles mediante menú owner-draw no interactivo; icono propio para Información del equipo. Separación de filas en Sistema, Refrigeración e Iluminación.
- Fecha de batería: se conserva la fecha WMI aunque falle la lectura de capacidad, muestra No disponible si no hay dato válido. El script `tools/Read-BatteryManufactureDate.ps1` permite verificar el candidato SBS 0x1B a través de Acer WMI, aún no integrado en producción hasta confirmación física.
- Sin nuevas dependencias ni actividad residente. MSVC y validación visual pendientes.

## Corrección de compilación (v0.5.48)

Corrige el estilo Win32 `SS_ENDELLIPSIS` de la ventana de información y elimina el sombreado de la variable de telemetría en Sistema. Sin cambios de comportamiento ni protocolos. Validación MSVC pendiente.

## Fecha de fabricación de batería (v0.5.47)

Sistema → Batería muestra la fecha de fabricación en formato AAAA-MM-DD. Consulta nativa `BatteryManufactureDate` mediante el mismo dispositivo y tag de la batería interna; respaldo opcional `BatteryStaticData.ManufactureDate` en la consulta de salud existente si se identifica una única batería activa. Fechas desconocidas o inválidas se muestran como —. Una fila adicional de 22 DIP; sin cambios de calibración, polling, INI ni dependencias. MSVC y lectura física pendientes.

## Información del equipo (v0.5.46)

Sistema → Información del equipo abre una ventana Win32 con cinco categorías e iconos GDI: Sistema, CPU, RAM, GPU y SSD. Cada categoría se consulta al seleccionarla por primera vez; conserva los resultados únicamente hasta cerrar la ventana. Copiar información copia la categoría visible. Se usan SMBIOS, topología Win32, registro, SetupAPI y consultas WMI de lectura. No se consultan sensores GPU, NVML ni DXGI, ni se abre directamente el dispositivo; no se garantiza que Windows nunca despierte el hardware. VRAM/VBIOS dependen de los datos del controlador. SSD muestra salud informada por Windows, no SMART detallado ni temperatura. No se incluyen números de serie, UUID ni escrituras. Un único worker temporal, sin polling ni cambios al residente. MSVC y validación física pendientes.

## Rendimiento — tarjeta y controles (v0.5.45)

Tarjeta de perfil de 87 DIP (+24), con cuatro líneas separadas y margen inferior para Activo. Referencias de CPU también en batería: Eco 55/50 W, Equilibrado 80/160 W (captura de transiciones del 8/12/2026). GPU en batería y CPU/GPU en PD todavía no verificados. Valores medidos, no en vivo; se conserva Eco 45/50 W de las pruebas V3/V4 con CA. Interruptores y casillas usan un rasterizador común con cobertura 4×4 a la resolución física del control, sin recursos gráficos persistentes ni dependencias nuevas. Se conservan los estados y notificaciones Win32. Validación visual y MSVC pendientes.

## Rendimiento — alimentación detectada (v0.5.44, histórico)

La tarjeta del perfil activo muestra CA convencional (HID 01 / Win32 1), USB-C PD reconocido (04 / 1), batería o alimentación no reconocida (00 / 0), o alimentación no verificada si ambas lecturas discrepan. Las referencias PL1/PL2 y GPU se muestran únicamente con CA convencional confirmada; no son lecturas en vivo. En PD y batería no se extrapolan los límites ni se infieren vatios del cargador. Se reutiliza la misma lectura `profile_status()` que determina los perfiles seleccionables. No se añaden consultas HID, timers, hilos ni cambios en la política de escritura. La actualización usa los eventos de energía y las consultas existentes al abrir, volver a Rendimiento o restaurar la ventana; una transición entre dos fuentes externas puede no generar notificación Windows y se verá al volver a abrir el módulo. Validación física y MSVC de esta versión pendientes.

## PredatorSettings — iluminación RGB

`PredatorSenseNative.exe` abre el editor Win32 con tres dispositivos independientes: teclado, botón de perfiles y logotipo exterior. Directo permite cuatro colores en teclado y uno en los otros dispositivos; Estático utiliza un color global por dispositivo. Respiración permite color solamente en el botón; Neón y los demás efectos dinámicos usan colores automáticos. OPMODE queda fuera de la interfaz y se rechaza en el codificador HID. Brillo 0–100, velocidad 1–9 (teclado) o 1–5 (botón/tapa), dirección solo en Onda. Se conservan las restricciones de hardware y los retardos existentes.

Las preferencias RGB usan `rgb_version=2` en `%LOCALAPPDATA%\PredatorNative\RGB\settings.ini`, con modo activo y parámetros independientes por dispositivo y modo. No se migra el formato anterior; se ignora `hardware_version=1`. Si falta el archivo, la interfaz muestra valores iniciales sin enviarlos al hardware. Se escribe solo el dispositivo editado, tras 300 ms sin cambios, en un trabajador temporal. Se guarda al cierre normal si hay cambios aplicados correctamente. `PredatorSenseNative.exe --restore` aplica solo los modos activos guardados y finaliza; sin archivo ni modos activos no escribe RGB. No se añaden servicios, sondeo, ni hilos residentes. Ver [manual actualizado](docs/PREDATOR_RGB.md) y [evidencia de las capturas](docs/RGB_CAPTURE_v0.5.37.md).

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

## Diagnóstico (opcional, no distribuido)

Configure con `-DPREDATOR_BUILD_DIAGNOSTICS=ON` para construir esta herramienta por separado.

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
.\predator_diag.exe led-effect lid 1 5 50 3 0 0 0 0 --confirm
.\predator_diag.exe led-effect keyboard 15 7 50 5 0 255 0 0 --confirm
```

**Validación:** 12 suites portables; falta compilación MSVC y prueba física de esta versión. No se promete frecuencia efectiva CPU, D3cold, lectura de efecto RGB actual ni validación NVIDIA bajo carga. Las pruebas históricas y las nuevas se distinguen en la matriz. No se modifica BIOS/EC, tablas térmicas, ni se añaden drivers/servicios. PredatorSettings reúne iluminación, ventiladores, configuración del equipo y teclas especiales.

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


## v0.5.33 — PredatorSense Native

Ejecutable `PredatorSenseNative.exe`, icono ICO propio integrado, cabecera con créditos, cuatro pestañas en el orden Rendimiento / Refrigeración / Iluminación / Sistema. Rendimiento es la inicial; ciclo, teclas especiales y OSD desplegables. OSD propio GDI de 13 estados, 178 × 128 px lógicos, centrado arriba (referencia aproximada: margen 2 % y 1000 ms, aún no medidos contra el original). No usa carpeta OSD en producción. TrayIcon utiliza el mismo icono.

Sistema > Procesador (Windows): plan activo, CA/batería y clase de eficiencia 0/1, límites mínimo/máximo, EPP y Boost común. Lectura al desplegar o cambiar selector; Aplicar explícito, verificación del plan y de valores anteriores, relectura y reversión de mejor esfuerzo ante error. Sin polling, ajustes INI ni modificación por perfiles Acer. Los valores de plan no garantizan frecuencia, potencia ni política efectiva de los núcleos. No cambia parámetros no disponibles; clase 1 requiere validación física. Información del equipo a demanda desde el registro de hardware de Windows. CPU y batería se contraen mutuamente para mantener altura.

Actualización: detener el residente anterior antes de sustituir binario. Volver a registrar las tareas existentes con el nuevo ejecutable: `Install-PredatorHotkeysTask.ps1 -Exe <ruta nueva>` y `Install-PredatorRGBTask.ps1 -Exe <ruta nueva>` si se utilizaban. Alternativamente desactivar/reactivar inicio de Hotkeys desde GUI. No duplicar tareas; nombres internos y rutas INI conservados. Retirar PredatorSettings.exe anterior después de comprobar rutas de tareas. Los ejemplos antiguos a continuación son históricos; usar PredatorSenseNative.exe para esta versión.

Pendiente: MSVC y prueba Windows, duración/margen OSD exactos, eficacia de políticas en CPU híbrida, persistencia RGB/ventiladores tras suspensión, Copilot y sonido POST independiente; no se añaden escrituras EC experimentales, frecuencia máxima MHz ni instalador definitivo.

## v0.5.32: PredatorHotkeys rediseñado

- Panel de perfil actual confirmado, cinco botones de selección directa con iconos GDI monocromos (hoja, luna, balanza, rayo y llama) y casillas independientes que filtran el botón físico. Se respeta el orden de ciclo probado, las restricciones de alimentación y la relectura existente; no se modifica RGB, Cooling ni Sistema. El perfil activo no se guarda ni se restaura.
- Interruptores de escucha, inicio con Windows y bandeja, cinco OSD independientes y selector de acción del botón Predator. Los ajustes de la tarea programada se gestionan con COM Task Scheduler de Windows, con el mismo nombre por SID que los scripts existentes. Desactivar la tarea no detiene la escucha actual.
- `Shell_NotifyIconW`, icono propio monocromo y menú nativo con perfiles y marca del actual. El icono se recupera con `TaskbarCreated`; doble clic abre la GUI y Salir finaliza el residente. Sin sondeo continuo; el menú consulta el estado al abrirse y los cambios son verificados por la misma biblioteca de perfiles.
- Preferencias de Hotkeys en `%LOCALAPPDATA%/PredatorNative/Hotkeys/settings.ini`, independientes del INI RGB; se guardan solo cuando se editan y se notifican al residente por mensaje. Todos los perfiles/OSD y el icono habilitados por defecto. Escucha e inicio automático son acciones explícitas. El OSD se presenta desde la instancia residente; con ella apagada la selección directa funciona, pero no muestra OSD.
- Cooling conserva un segundo por consulta individual y no se incorpora monitorización al residente. Las 12 suites portables incluyen las 31 máscaras no vacías, los filtros de alimentación y las preferencias OSD. Pendientes compilación MSVC, tareas, TrayIcon, validación física y nueva medición de memoria. No se añaden dependencias de terceros ni logs.

## v0.5.34 — Instalador nativo (primera versión)

- Compilar con `cmake --build build --config Release --target PredatorSenseNative_Setup_x64`. El recurso RCDATA contiene el ejecutable de esa compilación.
- Ejecutar como administrador **con la misma cuenta habitual que guarda las preferencias**. Instalación para una sola cuenta administradora; no usar credenciales de otra cuenta para elevar. No instala servicios ni controladores.
- Instala en Program Files, crea acceso en Inicio, escritorio opcional y entrada de desinstalación. Opciones de tareas conservadas al actualizar. Cierra GUI y residente de forma cooperativa; si no se cierran, aborta. No fuerza el cierre de la GUI.
- Las tareas por SID `PredatorHotkeys-...` y `PredatorRGB-Restore-...` se registran con token interactivo y nivel elevado. RGB tiene demora de 10 segundos al iniciar sesión y límite de 2 minutos; también se solicita ejecución inmediata al instalar. No se agrega restauración al reanudar. Si no existe INI, no aplica iluminación.
- Desinstalación desde Aplicaciones instaladas: elimina tareas de esa cuenta, accesos directos, archivos conocidos y registro. Conserva INI RGB/Hotkeys; no revierte ajustes de firmware/Windows. Una copia temporal del desinstalador en Program Files se programa para eliminación al reiniciar. No elimina archivos desconocidos.
- No es una instalación transaccional: si falla una fase, puede quedar una instalación parcial; ejecutar nuevamente para completar. No hay firma digital ni prueba de MSVC/Windows realizada en el entorno Linux. Las pruebas portables no validan el instalador.
- Validar en Windows: instalación limpia, actualización desde v0.5.33, opciones de tareas, cierre de instancias, restauración RGB con/sin INI, inicio con batería, desinstalación y limpieza tras reinicio.

## v0.5.35 — Controles y separación de producción

- Casillas redondeadas con GDI, conservando el control Win32 `BS_AUTOCHECKBOX`, navegación y estado nativos. Compartidas por el instalador y Ciclo de perfiles; no cambian los interruptores existentes.
- Código de Task Scheduler compartido por instalador y configuración de inicio. Nombres por SID, argumentos, demoras y límites conservados. Los scripts PowerShell permanecen herramientas opcionales de investigación.
- Pruebas independientes en `tests/CMakeLists.txt`; diagnóstico, OSD PNG antiguo, recursos históricos y telemetría de referencia fuera de la compilación normal. OSD propio y protocolos de producción conservados.
- Versión de aplicación, instalador, bandeja, créditos y artefactos derivada del número en CMake. Corrección de una redeclaración en desinstalación.
- Ver [auditoría y limitaciones](docs/AUDIT_v0.5.35.md).

## v0.5.36 — Esperas y carga bajo demanda

- Sistema consulta sus ajustes solo al abrir el módulo; Batería y Procesador construyen sus controles al expandirse.
- El panel de procesador, la bandeja, la instalación y el guardado RGB usan hilos temporales, con finalización por handles señalizados. Cerrar sin cambios RGB no crea un hilo de guardado ni toma el mutex de hardware.
- La espera de resultados WMI de lectura está acotada a 5 s; la enumeración usa un presupuesto de 10 s (no un límite absoluto de todo COM). Las escrituras y su confirmación conservan las protecciones previas.
- No se eliminan los tiempos de asentamiento validados ni se introducen hilos residentes adicionales. Las pruebas siguen aisladas de producción.
- Ver [auditoría y limitaciones](docs/AUDIT_v0.5.36.md).

La v0.5.38 ajusta la geometría de RGB según los controles visibles, redibuja los iconos GDI y permite desplazarse en Sistema cuando la ventana no cabe en el área de trabajo. Sin cambios en los reportes RGB ni en el formato de preferencias v2. Validación visual en Windows pendiente.

La v0.5.39 corrige el error MSVC C2672/C2660 del ajuste de altura (conversión explícita de coordenadas LONG a int), así como C4458 y C4245 del registro de compilación. No cambia protocolos, preferencias ni geometría.

### v0.5.40: selector de color nativo

Diálogo Win32/GDI creado bajo demanda: espectro HSV, matiz, vista previa local, HEX (con o sin #), RGB 0–255 y 20 colores predefinidos. Ratón y flechas de teclado (Mayús: paso mayor); Enter acepta un valor válido y Escape cancela. Solo Aceptar actualiza el campo RGB y utiliza la cola existente. El mapa de 320 × 180 × 4 bytes (225 KiB) se reserva durante el diálogo y se regenera cuando cambia el matiz entero. Sin hilos, temporizadores ni dependencias nuevas; se elimina el enlace directo con Comdlg32. No cambia el protocolo, INI ni residente. Los tests portables cubren las conversiones y validación; la compilación MSVC y la UI real requieren comprobación en Windows.

### v0.5.41: límites de potencia de referencia

La tarjeta del perfil activo en Rendimiento muestra PL1/PL2 dinámicos de CPU y el intervalo observado del límite GPU, reutilizando `profile_reference.hpp`. Son referencias de CA convencional, BIOS V1.28, ventilación AUTO, reposo (8/12/2026): CPU medida con HWiNFO y GPU mediante nvidia-smi. No son lecturas actuales, consumo ni límites garantizados en batería/USB-PD. No cambia la altura de la tarjeta, no se añaden consultas, controles, hilos, temporizadores ni dependencias, y no se escribe ningún límite de potencia. Ver [ENERGY_REFERENCE](docs/ENERGY_REFERENCE.md). Validación visual/MSVC pendiente.

### v0.5.42: calibración de batería (solo lectura y simulación)

En Sistema > Batería se consulta `GetBatteryHealthControlStatus` al abrir/refrescar la sección, se interpreta la máscara 0x02 y el segundo byte de estado. La simulación local permite inicio, cancelación y finalización sin enviar ninguna escritura WMI ni modificar el límite de carga. No se implementa todavía el inicio/cancelación física; queda pendiente validación deliberada, recuperación del límite de carga y gestión de energía durante la calibración. No se añaden hilos, temporizadores ni tareas de inicio.

### v0.5.43: calibración real y correcciones visuales

Se retira la simulación. Inicio y cancelación requieren confirmación explícita (No predeterminado), lectura fresca del firmware, y para iniciar CA, ≥50 % y límite de carga desactivado manualmente. No se modifica el plan de energía ni se restaura automáticamente el límite. Mantener CA y evitar suspensión/apagado durante la calibración. El firmware controla el ciclo; no hay descarga por software. Actualización de estado por eventos y una consulta por minuto únicamente si la sección está visible y el firmware indica calibración activa. Escritura 0x02 aún no validada físicamente en PHN16-73. Repintado con clipping de hijos y etiquetas opacas, iconos GDI con sobremuestreo temporal y espacios revisados. DPI del sistema; no se afirma soporte per-monitor dinámico.
