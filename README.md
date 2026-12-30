# PredatorNative

**v0.6.72 · Windows x64 · C++17 / Win32**

Aplicación nativa de control de hardware Acer Predator, desarrollada por **Abel Elias Ledo Amachi**. Sustituye las funciones de control investigadas sin depender de PredatorSense original, sus servicios ni sus recursos gráficos. No es una herramienta de inventario del sistema.

## Funciones

| Módulo | Alcance |
|---|---|
| Perfiles | Cinco perfiles con Cargador CA; Eco y Equilibrado con Batería o USB-C PD; Eco automático configurable. |
| Refrigeración | Automático, Máximo, Personalizado y Térmico; temperaturas, RPM en los modos directos; Cuatro perfiles, curvas CPU/GPU, intervalo de curva de 1 s–10 min, cuantización e histéresis. Sin umbrales de 65/75 °C; subidas evaluadas cada segundo, descensos según intervalo; recuperación AUTO limitada ante pérdida de control. |
| Iluminación | Teclado de cuatro zonas, botón y tapa; efectos y brillo; selector de dirección con iconos vectoriales de izquierda/derecha; vista esquemática GDI. |
| Sistema | MUX, batería, carga USB, Overdrive, bloqueo de la tecla Windows, POST, temporizador, preferencias y Windows Update Hide (consulta WUA en segundo plano, filtros y búsqueda, selección múltiple, detalle técnico y lista dibujada con GDIEngine; ocultar/restaurar sin instalar ni descargar actualizaciones). |
| Energía CPU | Nueve perfiles, 26 ajustes CA/batería, dos personalizados; aplicación explícita por API Windows. |
| Hotkeys | Eventos físicos, apertura de GUI e indicadores OSD; el OSD de batería reutiliza la geometría vectorial de GDIEngine y presenta el origen de alimentación. Los iconos de sesiones de audio usan el catálogo gráfico de GDIEngine, sin consultar Windows Shell. |

## Compatibilidad

La investigación física previa se realizó en PHN16-73. No existe una restricción fija de modelo, fabricante ni versión de BIOS. La detección se basa en interfaces conocidas y comprobaciones de protocolo. PHN16-72, PHN16S-73 y otros equipos requieren validación física; coincidencia de identificadores no garantiza equivalencia de firmware. Algunas funciones pueden no estar disponibles.

## Uso y compilación

Ejecutar el instalador AMD64 o el binario portable. El residente Hotkeys es el único proceso propio permanente previsto; las otras operaciones son temporales. La configuración propia se guarda en `%LOCALAPPDATA%\GDIEngineApps\PredatorNative\settings.ini`. Se migra el esquema anterior al esquema global 2, con respaldo antes de normalizar un INI inválido. La sección `[Thermal]` conserva el esquema 1: se convierten los cuatro primeros slots de v0.5.72 y se archivan los restantes en el mismo INI; no se pierde la configuración RGB. El cambio de perfil no modifica iluminación ni refrigeración. El instalador no crea ni elimina accesos directos del escritorio. No se añade sondeo periódico de compatibilidad. Térmico no exige Hotkeys ni un modo inicial AUTO; la curva cubre todo el rango. Cada perfil guarda switches AUTO independientes de CPU/GPU (ambos OFF por defecto en perfiles nuevos). Las curvas se aplican a canales seleccionados con telemetría válida; si falta una temperatura, ese canal queda en AUTO y el otro continúa. El retorno de una temperatura recupera su curva si se permite control manual. La gráfica muestra CPU/GPU/sistema solo mientras está visible; los porcentajes son solicitudes aceptadas, no RPM. Con ambos AUTO no hay muestreo de control en segundo plano. No hay reintentos repetidos de recuperación AUTO. Se mantiene una recuperación única ante pérdida real de control, incluidos cierre de sesión y terminación inesperada cuando Hotkeys está disponible. Térmico funciona con su ciclo normal, sin acciones específicas de energía; no se inicia automáticamente tras un reinicio. La protección física autónoma no se considera certificada. La interfaz incorpora el icono cuadrado redondeado, títulos regulares y autoría en la línea de versión/modelo. La aceptación integral en Windows y el hardware sigue pendiente.


Para compilar, utilizar Visual Studio 2022, Windows SDK y CMake 3.21+. Véase [Desarrollo](docs/DEVELOPMENT.md). Esta entrega es código fuente, no un binario Windows certificado.

En v0.5.80 se elimina el requisito de CA y 50 % para RGB, temporizador, Overdrive, MUX, POST, límite de carga y configuración USB. Se conserva la protección de calibración. En Perfiles → Ciclo de perfiles se configura Eco automático (60 % por defecto; 0 = desactivado). No hay restauración automática de Equilibrado al superar el umbral. Una versión anterior puede rechazar la nueva clave INI; respaldar settings.ini antes de volver a v0.5.79.

## v0.5.85

- Se difiere la primera lectura al mostrar la ventana al recuperar Refrigeración; la navegación inicial pasa por la misma ruta que una selección normal. No se fuerza un modo de ventilación.
- Reloj desplegable nativo compartido por los cuatro modos, con 30 s, 1/2/5/10/15/30/60 min y hasta diez divisiones del eje temporal. Historial RAM de hasta una hora; datos disponibles según la duración real de la sesión y las lecturas existentes.
- `Cerrar al perder el foco` configurable solo en Refrigeración, desactivado por defecto; `[Cooling] CloseOnBlur=0/1`. Los demás apartados mantienen cierre por pérdida de foco. La X, los cierres explícitos y las acciones de seguridad del sistema se conservan.
- Botón X estilo D, esquinas redondeadas, borde fino, estados normal/hover/presionado; dibujo GDI por eventos.
- Auditoría y 13/13 suites portátiles; compilación MSVC y verificación en el equipo pendientes.

## v0.5.84

- Brillo del botón de perfiles disponible en Directo, Estático, Respiración y Neón, por la ruta A4 ya existente; el apagado a 0 conserva el tratamiento del protocolo.
- Último apartado principal en RAM del residente Hotkeys (sin persistencia ni restauración de hardware al abrirlo).
- Refrigeración de altura constante, iconos de modo e historial de temperaturas 1/5/10/15 min; en Térmico se alterna entre curva e historial. Se reutilizan las lecturas y temporizadores existentes.
- Iluminación de altura constante con área de vista previa adaptable, los nueve efectos del teclado y los cuatro de cada auxiliar; emblema original en la tapa.
- Verificación física y compilación MSVC pendientes; véase `docs/AUDIT.md`.

## v0.5.83

Refrigeración integra el editor térmico como cuarto modo; el engranaje muestra ajustes y los controles Iniciar/Detener sin ampliar la ventana. El gráfico reúne temperaturas y consignas aceptadas. La vista de iluminación B+A utiliza iconos propios y una representación de las zonas de color sin animación. Limpieza de código sin uso y pruebas portátiles actualizadas. La compilación Windows y la validación física siguen pendientes.

## v0.5.82

Interfaz compacta de seis apartados con navegación de 40 px, perfiles de 34 px y OSD compartido. Fuente general 13 px, ayudas 11 px y valores destacados 22/20 px. Refrigeración personalizada se guarda en `[Cooling]` del INI global y se recupera únicamente al seleccionar Personalizado. AUTO/MAX conservan el ajuste manual. No se agregan residentes ni consultas al EC. Consulte `docs/AUDIT.md` para alcance y validaciones pendientes.

## v0.5.81

Consulta [Auditoría](docs/AUDIT.md) para los 24 puntos, cambios de protocolo y pruebas pendientes. Conserva una copia del INI antes de volver a versiones anteriores. Los nuevos presets CPU son experimentales; no se ha validado el efecto físico ni la correspondencia de clases de eficiencia.

## Documentación

- [Arquitectura](docs/ARCHITECTURE.md)
- [Protocolos y evidencias](docs/HARDWARE_PROTOCOL.md)
- [Desarrollo](docs/DEVELOPMENT.md)
- [Guía de uso](docs/USER_GUIDE.md)
- [Auditoría y validación](docs/AUDIT.md)
- [Historial de cambios](CHANGELOG.md)

**Autor:** Abel Elias Ledo Amachi. Este paquete no contiene una licencia explícita; no presupone derechos adicionales de redistribución.

## Rendimiento compacto (v0.6.64)

- Se conserva la distribución original del popup de 580 px: CPU/GPU en dos columnas, RAM dentro de la tarjeta CPU, procesos en dos columnas y Red/Disco en la franja inferior.
- Se reduce la altura de las tarjetas, los espacios verticales y las filas de procesos; no se añaden métricas, gráficos históricos ni nuevas fuentes de telemetría.
- La altura del popup se ajusta al contenido compacto y conserva el pie con temperatura auxiliar y tiempo de encendido.

## Motor gráfico

El panel Rendimiento y la tarjeta Sistema utilizan `gdi_engine::PaintCanvas` de GDIEngine v0.9.28 para primitivas de dibujo, texto, coordenadas DIP y marcos. PredatorNative mantiene la composición de hardware, la telemetría, los colores semánticos y las reglas térmicas.

PredatorNative v0.5.96 continúa v0.5.95 (base funcional v0.5.85) y enlaza estáticamente GDIEngine desde la rama main de https://github.com/spectrum95654/GDIEngine. Studio y pruebas del motor desactivados en el build de la aplicación. Se puede usar una copia local con -DFETCHCONTENT_SOURCE_DIR_GDIENGINE=... para desarrollo sin red. No se importa la antigua carpeta de settings.

### Controles y mantenimiento (v0.5.96)

- GDIEngine requiere la revisión v0.8.41 o posterior compatible en `main`. No se copia el motor en el repositorio.
- Controles es la primera pestaña; Térmico se conserva exclusivamente dentro de Refrigeración. El residente conserva la última pestaña en RAM.
- Wi-Fi/Bluetooth mediante radios de Windows; brillo mediante WMI de monitor; audio mediante endpoints de Windows; la sesión GUI no registra otro monitor de micrófono. Touchpad solicita al residente el cambio del interruptor nativo de Windows, comprueba el resultado y conserva el evento físico Fn existente. Si el bloqueo físico impide activarlo, indica usar Fn. Falta verificar la escritura y la compatibilidad DRR en el PHN16-73.
- El rendimiento solo se obtiene al expandir el apartado visible. DXGI identifica la GPU NVIDIA por LUID; PDH obtiene uso y memoria, y WDDM consulta temperatura. WMI queda como respaldo de temperatura GPU si falla WDDM; CPU/sistema mantienen las lecturas Acer. Sin NVML, MSR, estimaciones de vatios CPU/GPU ni controladores adicionales. Los valores no disponibles se muestran como —. La pantalla incluye frecuencia dinámica cuando Windows valida la configuración.
- El instalador usa cabecera, botones, barra de progreso y log de GDIEngine. Conserva tareas, propietario, restauración RGB y desinstalador protegido.

- Tema claro: fondo blanco original de PredatorNative, incluido el encabezado mediante el fondo de contenedor GDIEngine. Se conserva el tema oscuro, tarjetas, botones e instalador.

### v0.5.97 — primera integración
GDIEngine fijado a v0.8.43 (la etiqueta remota debe existir); se admite copia local con FETCHCONTENT_SOURCE_DIR_GDIENGINE. Touchpad de solo lectura, temperaturas Acer WMI, corrección de habilitación y tipo WMI del brillo. Consulta inicial de frecuencias diferida. Pendientes: ComboBox único DRR asíncrono, eventos de brillo y restantes ajustes específicos de interfaz.

### v0.5.98 — integración para depuración
GDIEngine desde `main`, selector de frecuencia/DRR asíncrono, brillo por eventos, estados de radio y ajustes de Refrigeración y encabezado. Véase [informe de integración](docs/INTEGRATION_0.5.98.md).

### v0.5.99 — ajustes de depuración
Requiere GDIEngine v0.8.44 o compatible para las correcciones de paleta y slider. La referencia remota sigue siendo `main`. Si la revisión todavía no se ha publicado, extraer el ZIP del motor y pasar su ruta raíz a CMake:

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DFETCHCONTENT_SOURCE_DIR_GDIENGINE="D:/GDIEngine_v0.8.44"
cmake --build build --config Release --parallel
```

La ruta es un ejemplo; debe apuntar al directorio que contiene el `CMakeLists.txt` de GDIEngine. Para CI remoto, publicar primero v0.8.44 en `main`. Los ZIP de PredatorNative no contienen el motor ni binarios. Véase [informe de integración](docs/INTEGRATION_0.5.99.md).

### v0.6.0 — Candidata de integración
La compilación actual obtiene GDIEngine de la rama `main` de https://github.com/spectrum95654/GDIEngine mediante FetchContent y lo enlaza estáticamente. La versión validada es v0.8.45; `main` puede cambiar. Para compilar con la copia local exacta validada o sin red, añadir `-DFETCHCONTENT_SOURCE_DIR_GDIENGINE=C:/ruta/GDIEngine` (carpeta extraída, no ZIP). No se incluyen las fuentes del motor dentro de PredatorNative. Configurar con `cmake -S . -B build -G "Visual Studio 17 2022" -A x64` y compilar con `cmake --build build --config Release --parallel`. Véase [informe de integración](docs/INTEGRATION_0.6.0.md) para cambios, limitaciones y pruebas pendientes.

### GDIEngine — v0.6.8

Requiere GDIEngine v0.9.17 o una revisión compatible en `main` (publicar primero el motor). Los puntos 1 y 2 usan los botones nativos de GDIEngine, iconos secundarios y diálogos del módulo `dialog`. Se conserva el enlace estático modular; no se incluyen fuentes del motor ni nuevos backends. Para compilar con la copia exacta, usar `-DFETCHCONTENT_SOURCE_DIR_GDIENGINE=C:/ruta/GDIEngine_v0.9.17` apuntando al directorio extraído.

La v0.6.8 usa GDINativeHost, el editor térmico con vista alternativa, el pintor de inventario y las métricas y paletas compartidas. Véase docs/AUDITORIA_GDIENGINE_v0.6.7.md.

En v0.6.8 se corrige la colisión de identificadores de Sistema y se unifican las vistas térmicas. Véase `docs/CORRECCIONES_v0.6.8.md`.

### v0.6.12 — Integración del motor

Requiere GDIEngine v0.9.18 o compatible en `main`. Las celdas bloqueadas, filas del mezclador, iconos nativos, reconciliación visual y créditos reutilizan las APIs del motor. Sin nuevos procesos, dependencias externas o polling. Véase `docs/MIGRACION_v0.6.12.md`.

### v0.6.11 — Audio compacto y formato PCM

El panel Controles muestra el formato PCM configurado de la salida multimedia (canales, bits válidos, tasa PCM nominal y frecuencia). No representa el bitrate del archivo ni la tasa de un códec Bluetooth. Audio avanzado elimina mensajes rutinarios; mantiene la verificación y recupera las sesiones del mezclador mediante eventos y una reconciliación diferida acotada. Véase `docs/CORRECCIONES_v0.6.11.md`.

### v0.6.10 — Modern Standby y sonido espacial

Detección de S0 mediante capacidades del sistema y solicitud nativa de pantalla apagada en equipos AoAc. En audio avanzado se permiten nuevas transiciones experimentales desde OFF o entre proveedores licenciados en el endpoint probado. Véase `docs/CORRECCIONES_v0.6.10.md` para las pruebas y límites.

### v0.6.9 — Suspensión, Energía CPU y sonido espacial

Correcciones sobre v0.6.8 con GDIEngine v0.9.17 como referencia de desarrollo y `main` como origen de FetchContent. La interfaz espacial es experimental y solo escribe en el escenario verificado; consulta `docs/CORRECCIONES_v0.6.9.md` antes de probarla.

### v0.6.14
Ahorro de energía nativo con WNF, estado confirmado y cambios silenciosos. Véase `docs/ENERGY_SAVER_v0.6.14.md`.

### v0.6.13
Requiere GDIEngine v0.9.19. Reloj y luz nocturna integrados; ahorro de energía en solo lectura hasta validar su interfaz de escritura. Véase `docs/WINDOWS_TOGGLES_v0.6.13.md`.

### v0.6.15
Sonido espacial por capacidades de cada salida, sin identificador Realtek fijo. Bluetooth y USB pendientes de validación nativa. Véase `docs/SPATIAL_ENDPOINTS_v0.6.15.md`.
