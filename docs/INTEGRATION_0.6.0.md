# PredatorNative v0.6.0 — candidata de integración

Base: PredatorNative v0.5.99. Motor: repositorio independiente https://github.com/spectrum95654/GDIEngine, rama main, obtenido mediante FetchContent y enlazado estáticamente. La referencia utilizada para pruebas locales es el ZIP GDIEngine v0.8.45 validado por el usuario, extraído fuera de PredatorNative y seleccionado con `FETCHCONTENT_SOURCE_DIR_GDIENGINE`. No se incluyen ni modifican las fuentes del motor. La rama main puede cambiar; no se ha verificado su contenido remoto en esta corrección.

## Cambios
- Controles: paso de brillo fijo de 1 %, se elimina BrightnessStep y el menú anterior; se conserva la escritura asíncrona y se elimina la lectura WMI inmediata de confirmación. Menú de energía nativo sin cierre forzado de aplicaciones. Engranaje en Audio. Botones Rendimiento y Dispositivos conectados en la misma fila.
- Refrigeración: reloj único en la barra de cuatro modos, tarjetas RPM compactas y etiquetas centradas, ajustes térmicos en dos filas con iconos y etiquetas medidas; gráfica aprovecha el espacio disponible cuando se alternan los ajustes y se limita la ventana al monitor.
- Energía CPU: los cuatro EPP y los dos mínimos E-Core son dinámicos y no se guardan ni se escriben. Lectura de los seis parámetros cada dos segundos solo con el apartado visible; se conserva el resto de los parámetros y el formato anterior de perfil se acepta al cargar.
- Sistema: distribución compacta, interruptores a la derecha con texto a la izquierda, Batería y Preferencias en una fila. Calibración con diez activaciones individuales, cancelación por cierre y verificación de fuente CA y estado inactivo antes de enviar el comando. La calibración activa mantiene su cancelación independiente.
- Créditos: panel compacto con emblema GDIEngine, autor, lema, contacto y aclaración de independencia.
- Audio: volumen de entrada y mezcla de sesiones de salida mediante Core Audio, hilo MTA de duración limitada al panel y notificaciones, sin sondeo periódico añadido. El botón de sonido espacial abre la configuración de sonido de Windows; no modifica el formato global. La API pública de renderizado espacial no es equivalente a un selector de formato global.
- Dispositivos: puertos COM presentes mediante SetupAPI y PortName sin abrirlos, USB, Bluetooth clásico conectado, pantallas, audio, red y unidades lógicas. Árbol desplegable, detalles disponibles y copia del número COM; notificaciones PnP y red durante el panel. El ancho de 480 px permite las dos columnas de detalles. No se afirma cobertura completa BLE ni identificación separada fiable USB4/Thunderbolt.
- Historial energético descartado por decisión del usuario.

## Validación y límites
- Linux: CMake con `PREDATOR_PROTOCOL_TESTS_ONLY=ON`, 14/14 pruebas; GDIEngine portable, 28/28 pruebas. Las pruebas portátiles no compilan el código específico de Windows.
- Pendiente: compilar MSVC x64, comprobar controles Win32, cierre y foco de popups, calibración sin iniciar una operación física por error, eventos de audio y dispositivos, detección USB4/Thunderbolt y BLE, DRR, teclas físicas/OSD, consumo de RAM/CPU y redimensionamiento/parpadeos reales. No hay binarios en estos paquetes.
- El cambio de ventilador manual conserva la secuencia protegida de escritura al confirmar el arrastre; no se ha cambiado a escrituras físicas continuas por falta de validación de la secuencia WMI/EC. No se afirma que todos los deslizadores físicos apliquen durante arrastre. Brillo y audio usan los mecanismos de actualización inmediata/asincrónica descritos arriba.
- La auditoría visual completa de las seis pestañas y la comprobación de 6 px en el hardware real quedan pendientes. No se modifica el encabezado. No se añaden servicios ni procesos residentes propios.
- Esta candidata no debe considerarse una versión final validada en Windows. Verificar especialmente la calibración sin confirmar el último paso hasta decidir realizar el procedimiento.

## Compilación
```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DPREDATOR_BUILD_TESTS=OFF
cmake --build build --config Release --parallel
```

Aplicar el ZIP de cambios en la raíz de la copia exacta v0.5.99, conservando rutas. Ningún archivo de esa base eliminado. Si se aplicó la candidata anterior de v0.6.0, eliminar la carpeta `third_party/GDIEngine/` que aquella añadió, y volver a configurar en un directorio de compilación limpio. Para utilizar GDIEngine v0.8.45 local, añadir `-DFETCHCONTENT_SOURCE_DIR_GDIENGINE=C:/ruta/GDIEngine` al comando de configuración.
