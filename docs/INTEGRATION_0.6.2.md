# PredatorNative v0.6.2 — Registro de integración

Base: v0.6.1; dependencia GDIEngine v0.8.45 local para las pruebas portátiles. `FetchContent` sigue obteniendo `main` del repositorio https://github.com/spectrum95654/GDIEngine.git y requiere STATIC_LIBRARY. No se incorporan fuentes de GDIEngine ni se cambian sus archivos. El ancho nominal de la aplicación sigue siendo 618 px lógicos. El encabezado y las posiciones/dimensiones de los seis botones de navegación no se modifican.

## Alcance

- 40: las etiquetas y controles de RPM se acotan al interior de las tarjetas de 34/52 px, para evitar borrar los bordes; verificar en Windows.
- 41: botones de acciones térmicos de 32×28 px separados por 6 px, centrado vertical de la fila y foco sin el rectángulo punteado superpuesto.
- 42: las cinco vistas usan los límites cliente efectivos; las curvas mantienen la geometría de hit-testing del motor. El historial térmico usa el renderizador común de historial, sin reservar el margen superior de curvas. El diseño de ventana mantiene la política de altura inicial y ancho nominal anteriores; no se añade un marco de redimensionamiento.
- 43: eliminar el botón de copia COM; conservar puertos sin abrirlos; seleccionar una interfaz Wi-Fi/Ethernet activa con IPv4, prefiriendo puerta de enlace y menor métrica. RX/TX son velocidades de enlace negociadas, no tráfico instantáneo; cambios mediante notificaciones de red/PnP exclusivamente durante la vida del panel. Una negociación que no emita notificación puede requerir reabrir el panel.
- 45: reutilizar los iconos del grid de GDIEngine. El motor define iconos de 16 px y un avance de 20 px (4 px nominales de espacio); no cambiar el motor validado por esta diferencia respecto a los 6 px propuestos. Identificación específica de algunos dispositivos cuando su tipo puede inferirse de su nombre o categoría. USB4: detección conservadora de routers presentes por servicio Usb4DeviceRouter y padre con el mismo servicio; excluir router raíz, que depende del host. No se garantiza detección completa con controladores de terceros ni Thunderbolt anterior.
- 46: etiqueta de estado de batería limitada a x=348 (botón Wi-Fi comienza en x=354). Auditar visualmente el primer render y cambios de tema.
- 47: ficha desplegable de hardware al crear Sistema: CPUID, topología y cachés por GetLogicalProcessorInformationEx, memoria mediante SMBIOS, modelos GPU por SetupAPI, datos de BIOS/Windows por registro y modos de pantalla por API del sistema. Suma de instancias físicas de caché L1/L2/L3 reportadas por Windows, no multiplicar cachés compartidas por núcleos. La frecuencia máxima CPUID y los datos de memoria de GPU pueden no estar expuestos; se indica ausencia cuando corresponde. Los modelos GPU son enumerados sin activar explícitamente una GPU; no se garantiza su estado energético. La clasificación de núcleos se basa en EfficiencyClass, no una tabla fija. No hay temporizador de inventario.
- 48: exclusivamente ExtraEmblem en Créditos, 64×64 px, fondo blanco y trazos negros o viceversa. Conservar geometría original y cabecera.
- 44 (último pase): origen del contenido = navigation_top + navigation_height + vertical_gap (32 + 66 + 6 = 104 px a 96 DPI); revisar orígenes de Controles, Perfiles, Refrigeración, Iluminación, Energía CPU y Sistema, y filas internas. La separación entre cabecera y navegación y la excepción horizontal de switches de Sistema se mantienen. Validar los bordes visuales, el escalado DPI y los paneles expandidos en Windows.

## Pruebas

- PredatorNative: 14 de 14 suites portátiles, incluida regresión del modelo de espaciado y de extensión de gráficas.
- GDIEngine: 28 de 28 suites portátiles, con la copia validada.
- No hay compilador MSVC ni dispositivo Predator en este entorno. No se han ejecutado las ramas Win32 modificadas, ni se garantiza compilación, ausencia de parpadeo, funcionamiento físico o consumo de memoria hasta completar pruebas en Windows.

## Pendientes heredados

- Sonido espacial: conservar el acceso a configuración de Windows; no hay selector global nativo fiable implementado.
- Bluetooth LE: no se ha completado la detección del estado realmente conectado.
- USB4 / Thunderbolt: detección inicial por topología de controlador de Windows, pendiente prueba física.
- Ventiladores: conservar la escritura protegida al confirmar; aplicación física durante el arrastre sigue pendiente para evitar deshabilitar el control durante el gesto o perder la última solicitud.
- Validación visual de las seis pestañas, redimensionamiento y medición de RAM/CPU.
- Historial energético sigue descartado.

Referencias técnicas: https://learn.microsoft.com/windows-hardware/design/component-guidelines/usb4-intro-to-connection-manager ; https://learn.microsoft.com/windows/uwp/devices-sensors/device-information-properties .
