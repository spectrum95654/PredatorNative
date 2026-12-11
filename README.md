# PredatorSense Native

**v0.5.66 · Windows x64 · Acer Predator Helios Neo 16 PHN16-73**

Alternativa independiente a PredatorSense, desarrollada en C++17, Win32 y GDI para controlar el hardware mediante HID y WMI. Prioriza el bajo consumo de CPU y RAM, el funcionamiento por eventos y la independencia de sus módulos. No requiere software de usuario Acer, OpenRGB, HWiNFO, .NET, WinUI, Electron ni controladores adicionales propios.

**Diseño y desarrollo:** Abel Elias Ledo Amachi. Proyecto independiente de Acer.

## Funcionalidades

El botón Créditos compacto, sin flecha, se encuentra en la cabecera a la derecha de la versión. Abre una ventana emergente independiente, sin expandir la interfaz; se cierra al pulsar de nuevo el botón, fuera o Escape. Los créditos no aparecen en la bandeja.

### Rendimiento

- Lectura del perfil real del EC y selección directa de Eco, Silencioso, Equilibrado, Rendimiento y Turbo.
- Detección de alimentación CA convencional, USB-C PD reconocido o batería mediante HID y Windows; las discrepancias se indican como alimentación no verificada.
- Cinco perfiles con CA convencional; Eco y Equilibrado con batería o PD reconocido. El firmware conserva la decisión final.
- Tarjeta de perfil activo con referencias de PL1/PL2 dinámicos de CPU y límite GPU, cuando existen mediciones verificadas.
- Ciclo configurable mediante botón físico; cambiar de perfil no modifica RGB, ventiladores ni ajustes del sistema.

| Perfil | CPU PL1/PL2 con CA | Límite GPU con CA | CPU PL1/PL2 en batería |
|---|---:|---:|---:|
| Eco | 45/50 W | 90 W | 55/50 W |
| Silencioso | 55/160 W | 93,61–97,73 W | — |
| Equilibrado | 80/160 W | 106,49–107,81 W | 80/160 W |
| Rendimiento | 105/160 W | 130 W | — |
| Turbo | 130/160 W | 140 W | — |

Referencias del PHN16-73 con BIOS V1.28, medidas el 8 de diciembre de 2026 mediante HWiNFO (CPU) y nvidia-smi (GPU). Eco también registró PL1 de 55 W con CA durante una transición. No son consumos instantáneos ni límites garantizados. GPU en batería y CPU/GPU en USB-C PD aún no verificados. Ver [referencias energéticas](docs/ENERGY_REFERENCE.md).

### Predator Hotkeys e indicadores OSD

- Residente, inicio con Windows y bandeja siempre activos. El instalador registra e inicia Hotkeys; al abrir la aplicación se inicia el residente si no existe.
- Botón físico de perfiles con ciclo personalizado. Botón Predator: abrir PredatorSense Native. Si ya existe una ventana, se intenta traer al primer plano. La apertura restaura y eleva la ventana existente, intenta activar el primer plano y no deja una ventana siempre visible; Windows puede denegar el foco de teclado.
- OSD para perfiles, Bloq Mayús, Bloq Num, micrófono y panel táctil, siempre activos.
- Icono de bandeja con menú de perfiles y acceso a la GUI; sin títulos, créditos ni Salir en el menú. La ventana no aparece en la barra de tareas y cerrar/minimizar libera la GUI, dejando el residente. Funcionamiento por eventos sin sondeo continuo del hardware en reposo.
- El ciclo de perfiles se configura en Rendimiento, debajo de los perfiles, mediante un panel desplegable de dos filas. Las opciones antiguas de OSD, bandeja y botón se normalizan al leer preferencias. No cambia el perfil activo, el inicio con Windows ni el estado del residente.

### Refrigeración

- Control disponible en los cinco perfiles; se elimina la restricción histórica a Equilibrado. Se conservan las guardas de alimentación, temperatura manual y cambio de perfil durante la transacción. Un rechazo del firmware se informa y no se simula éxito. Validación física de Eco y Silencioso pendiente.

- Modos Automático, Máximo y Personalizado; consignas independientes CPU/GPU de 0 a 100 % y opción de dejar un canal en automático.
- Temperaturas y RPM de ambos ventiladores según disponibilidad. 0 % es una consigna, no una garantía de parada física.
- Consulta alternada de un sensor por turno, aproximadamente cada segundo mientras el módulo está visible; se detiene al salir, minimizar o cerrar.
- Escrituras con guardas de alimentación, perfil y temperatura según el protocolo, y relectura. El EC conserva la lógica térmica; no hay curvas propias ni supervisor residente.

### Iluminación

**Brillo definitivo:** A0 para teclado (0, 25, 50, 75 y 100 %); A4 para botón de perfiles y tapa (0–100 %). Sin selector experimental. A4 sigue configurando efectos y colores, y A0 fija el brillo general del teclado; no se escribe RGB al cambiar de perfil.


| Dispositivo | Directo | Estático | Efectos dinámicos |
|---|---|---|---|
| Teclado | Cuatro zonas RGB | Cuatro zonas RGB (experimental) | Respiración, Neón, Onda, Desplazamiento, Zoom, Meteoro, Destellos |
| Botón de perfiles | Un color | Un color | Respiración con color seleccionable, Neón |
| Logotipo exterior | Un color | Un color | Respiración, Neón |

- Lectura automática del EC al entrar en la pestaña Teclado, al recuperar el foco, después de escrituras y cada 1,5 s solo con esta pestaña en primer plano. No hay sondeo residente. El selector se sincroniza sin escribir al hardware. Para botón y tapa se indica el valor configurado, no una lectura física: GET A4 aún no está validado. No hay botón Leer brillo.
- Estático de teclado: cuatro colores independientes; con colores iguales conserva la trama global capturada, con colores distintos prueba cuatro máscaras individuales y byte 5 = 02. Directo conserva byte 5 = 00 y sus preferencias independientes. No se ha demostrado que el hardware use memorias separadas ni que acepte Estático por zona. El formato RGB v3 migra el color global de v2 a las cuatro zonas; guardar con v0.5.59 no es compatible con lectores antiguos de RGB v2.
- Brillo del teclado en cinco niveles; botón y tapa 0–100 %; velocidad 1–9 en teclado y 1–5 en botón/logotipo; dirección para Onda.
- Selector de color nativo GDI con espectro HSV, matiz, RGB, HEX, 20 colores predefinidos y vista previa local. Solo Aceptar confirma el color.
- Preferencias independientes por dispositivo y efecto. Cambios agrupados tras 300 ms de inactividad; solo se guarda lo aplicado correctamente.
- Restauración opcional al iniciar sesión, sin proceso RGB residente. Al reanudar de suspensión, Hotkeys programa una recuperación puntual de botón y tapa (A4), tras 3 s; no modifica el teclado, perfiles ni ventiladores. Se mantienen las guardas CA y batería ≥ 50 %; si no se cumplen, queda pendiente hasta un evento de alimentación. Un proceso temporal reintenta solo los destinos fallidos una vez. Si no hay preferencias guardadas, no se escriben valores iniciales al hardware.
- **Apagar/encender iluminación:** A0 al 0 % para teclado y lote negro estático con brillo cero para botón y logotipo, sin perder colores, brillos, velocidades ni efectos recordados. Requiere que los tres dispositivos tengan preferencias aplicadas. La edición queda bloqueada mientras está apagada; al encender se restaura el último modo de cada dispositivo.
- **Iluminación general:** interruptor sobre los selectores de dispositivos. El respaldo y la restauración de preferencias están en Sistema.
- Los lotes RGB conservan las guardas existentes de CA y batería al menos 50 %. Si falla el lote, se intenta recuperar la configuración anterior y se advierte que el estado físico puede haber cambiado parcialmente. El apagado general queda pendiente de prueba física.

### Sistema

| Función | Opciones |
|---|---|
| MUX gráfico | Optimus, Solo NVIDIA, Automático |
| Límite de carga | 80 % o sin ese límite (100 %) |
| Carga USB con equipo apagado | Desactivada o corte al 10, 20 o 30 % |
| LCD Overdrive | Activado / desactivado |
| Temporizador de teclado | 30 s de inactividad / desactivado |
| Animación POST | Activada / desactivada |

Lee el estado al abrir el módulo y verifica las escrituras. No reinicia automáticamente Windows al cambiar MUX.

**Batería:** nivel, salud, desgaste, ciclos, temperatura, capacidad de diseño, capacidad máxima actual, energía restante, tensión, corriente, potencia, estado de carga/alimentación y fabricante. Lectura bajo demanda y ante eventos relevantes. Los datos ausentes no se inventan.

**Calibración:** detección de compatibilidad y estado, inicio y cancelación con confirmación (No predeterminado). Para iniciar requiere CA indicada por Windows, al menos 50 % de carga y límite al 80 % desactivado manualmente. Mantener el equipo conectado y evitar suspensión/apagado. El firmware controla el ciclo; no se modifica automáticamente el plan de energía ni se restaura el límite. Inicio y cancelación físicos aún pendientes de validar. Consulta periódica limitada a la sección visible durante calibración activa.

**Procesador (Windows):** políticas para CA y batería, estado mínimo/máximo y preferencia energética EPP (%) por clase de eficiencia, modo de impulso común a las clases. Campos numéricos editables 0–100, validados antes de aplicar mediante PowrProf. EPP 0 favorece rendimiento y 100 ahorro. En topología híbrida 0/1, clase 0 es la más eficiente y clase 1 la de mayor rendimiento. No cambia PL1/PL2, voltajes, multiplicadores ni firmware.

**Información del equipo:** ventana nativa con cinco categorías, iconos y copia de la categoría visible.

| Categoría | Datos según disponibilidad |
|---|---|
| Sistema | Fabricante, modelo, placa base, BIOS, EC, SMBIOS, WMI Acer, modo de arranque, Secure Boot |
| CPU | Modelo, arquitectura, núcleos físicos/lógicos, clases de eficiencia, caché, frecuencia declarada, virtualización |
| RAM | Capacidad, módulos, ranuras, tipo, fabricante, número de parte, velocidad y tensión configuradas |
| GPU | Adaptadores, fabricante, controlador, VRAM/VBIOS si disponibles, MUX |
| SSD | Modelo, capacidad, fabricante, firmware, interfaz, salud informada por Windows |

Consulta cada categoría al seleccionarla por primera vez y libera los resultados al cerrar. Sin SMART detallado ni temperaturas de SSD. No consulta sensores GPU en esta ventana ni solicita deliberadamente despertar la dGPU, aunque Windows podría hacerlo.

## Instalación y uso

- Objetivo: PHN16-73, BIOS V1.28, Windows x64. No se garantiza compatibilidad con otros modelos o firmware.
- Ejecutar `PredatorSenseNative_Setup_x64.exe` como administrador con la cuenta habitual. Instala en Program Files, crea acceso en Inicio y permite configurar acceso de escritorio, restauración RGB; Hotkeys se inicia siempre.
- Alternativamente, extraer el ZIP portable y ejecutar `PredatorSenseNative.exe` con los permisos necesarios.
- Evitar otros programas que escriban simultáneamente en los mismos controles. La aplicación no desinstala ni detiene automáticamente componentes Acer.
- Tareas por usuario: Hotkeys se inicia siempre; RGB se restaura opcionalmente al iniciar sesión y finaliza. Hotkeys es el único proceso propio residente tras cerrar la GUI. En modo portable se intenta registrar la tarea si falta; si Windows lo impide, instalar con permisos adecuados.
- Desinstalar desde Aplicaciones instaladas: elimina archivos conocidos y tareas de la cuenta, conserva preferencias y no revierte ajustes del hardware o Windows.

Preferencias centralizadas en Sistema (exportar, importar y restaurar):

```text
%LOCALAPPDATA%\PredatorNative\settings.ini
```

Formato `config_version=3`, secciones `[General]`, `[RGB]`, `[Hotkeys]` y `[Window]` (opcional, posición local en píxeles). No se leen ni migran archivos de versiones anteriores. Si no existe el INI común, se usan los valores predeterminados de Hotkeys y no se conocen preferencias RGB hasta configurarlas. No se crean las carpetas RGB ni Hotkeys. Las escrituras reemplazan el archivo de forma atómica con un mutex breve y actualizan la sección correspondiente. RGB y posición de ventana se guardan al cierre normal cuando cambian. Los ajustes RGB de botón/tapa y el apagado/encendido general se guardan además inmediatamente tras una aplicación correcta, para recuperar los últimos valores aunque la GUI quede abierta durante la suspensión. La posición se ajusta al área de trabajo visible al reabrir; no se cambia al importar/restaurar. El respaldo general conserva RGB y Hotkeys; todavía no incluye consignas de ventiladores, ajustes del firmware, tareas programadas ni políticas de Windows: se evaluará tras las pruebas de persistencia. Restaurar aplica los valores de la aplicación, no un reset de fábrica. No se envían preferencias RGB inexistentes al abrir o iniciar sesión. Para volver a versiones anteriores, exportar primero; el formato anterior no lee el archivo unificado.

## Arquitectura y optimización

- C++17 / Win32 / GDI, AMD64 exclusivamente; sin frameworks gráficos adicionales.
- Protocolos y validaciones separados de los transportes y la interfaz, bibliotecas estáticas modulares y una GUI unificada.
- Lecturas y operaciones lentas mediante trabajadores temporales. Sin servicio propio ni controlador de kernel añadido.
- Dibujo GDI suavizado según DPI, altura dinámica y controles Win32. No se afirma soporte dinámico per-monitor.
- Sin monitorización permanente de CPU, RAM, GPU o ventiladores en Hotkeys. Las referencias de potencia no necesitan programas de medición instalados.
- Sin modificaciones de BIOS, firmware EC, tablas térmicas ni escrituras experimentales.

## Compilación

Visual Studio 2022, CMake 3.21 o posterior y Windows SDK:

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target PredatorSenseNative_Setup_x64 --parallel
```

En GitHub Actions, subir el código incluyendo `.github/workflows/build.yml` y ejecutar **Build PredatorSenseNative x64**. El workflow prueba la lógica portable, compila, verifica AMD64 PE32+ y publica `PredatorSenseNative-v0.5.66-x64` (instalador y ZIP portable). No realiza ensayos físicos.

Pruebas portables, también en Linux:

```bash
cmake -S . -B portable -DPREDATOR_PROTOCOL_TESTS_ONLY=ON -DCMAKE_BUILD_TYPE=Release
cmake --build portable --parallel
ctest --test-dir portable --output-on-failure
```

Diagnóstico histórico opcional: configurar con `-DPREDATOR_BUILD_DIAGNOSTICS=ON` y compilar `predator_diag`. Pruebas adicionales: `-DPREDATOR_BUILD_TESTS=ON`. No se distribuyen en el paquete normal.

## Estado y limitaciones

La compatibilidad se basa en capturas y pruebas del PHN16-73. Las pruebas portables no sustituyen MSVC ni validación física. La v0.5.66 requiere validar compilación, OSD, posición, primer plano, apagado general, recuperación RGB e importación/restauración en Windows. El brillo RGB ENE y el brillo EC pueden ser distintos. El selector experimental se eliminó; `--keyboard-info` realiza una lectura puntual del EC y sale sin modificar ajustes. A0 conserva el temporizador leído y no reenvía automáticamente el brillo tras inactividad. Pendientes: calibración física, transiciones de alimentación, persistencia tras suspensión, funcionamiento y persistencia sin servicios Acer. Se descartó la frecuencia máxima en MHz (el sistema restablece 5300 MHz incluso sin servicios Acer). No se ofrece fecha de fabricación de batería, sonido POST independiente, personalización Copilot, configuración Fn desde Windows, detección específica de cambios externos de perfil, curvas propias ni modificación de BIOS. El port a Linux todavía no está implementado.

## Documentación

- [Historial de cambios](CHANGELOG.md)
- [Arquitectura](docs/ARCHITECTURE.md) y [decisiones técnicas](docs/DECISIONS.md)
- [Refrigeración](docs/PREDATOR_COOLING.md), [iluminación](docs/PREDATOR_RGB.md) y [configuración](docs/PREDATOR_SETTINGS.md)
- [Protocolos](docs/PROTOCOLS.md), [capturas RGB](docs/RGB_CAPTURE_v0.5.37.md) y [energía](docs/ENERGY_REFERENCE.md)
- [Validación](docs/VALIDATION.md) y [trazabilidad](docs/TRAZABILIDAD.md)

Los documentos de investigación pueden describir versiones anteriores; para funciones vigentes prevalecen este README y el código actual.
