# PredatorNative 0.5.98 — integración para depuración

Base: 0.5.97. GDIEngine se obtiene de la rama `main` de spectrum95654/GDIEngine, según el autor. Las pruebas locales usan el ZIP v0.8.43 validado, no una descarga remota. No se modifica GDIEngine ni el OSD.

## Cambios y alcance

| Puntos | Implementación / alcance |
|---|---|
| 1–9 | Se conserva la lectura CPU/GPU por Acer WMI y lote de temperaturas de 0.5.97; adquisición asíncrona en Controles y Refrigeración. Dependencia GDIEngine main. |
| 10–15 | Frecuencias y DRR fuera del inicio; consulta y aplicación en hilo de trabajo; invalidación por WM_DISPLAYCHANGE; medición de primer pintado QPC en OutputDebugString. Proyección y parte de la inicialización de audio/radio siguen en hilo GUI, después del primer pintado. |
| 16–25 | Brillo en trabajador separado, solicitudes acumuladas, validación de instancia, niveles WMI si existen, diagnóstico HRESULT y ReturnValue, eventos WmiMonitorBrightnessEvent y notificación de energía de respaldo. Si hay varias instancias activas se rechaza la operación en vez de elegir arbitrariamente. Falta comprobación física de Fn y niveles. |
| 26–31 | Estado seleccionado, iconos desactivados, tooltips y lectura efectiva de radio tras solicitud. |
| 32–53 | Touchpad indicador de solo lectura; escrituras y reconstrucción de comandos EC descartadas por decisión del autor. |
| 54–64 | ComboBox único de frecuencia fija/DRR, indicador LoadingIndicator, lectura bajo demanda, aplicación en trabajador, sin consultas de frecuencia en inicio. DRR solo se ofrece para modo físico compatible detectado; validar con panel real. |
| 65–70 | Navegación mediante tarjetas existentes del motor, sin duplicación. |
| 71–76 | Cuatro botones de Refrigeración usando ActionPresentation, icono de 20 px y texto centrados conjuntamente. |
| 77–83 | Se conserva tarjeta activa y tiles del motor validado. |
| 84–92 | Barra térmica de una fila, separación de etiquetas CPU/GPU AUTO, controles más compactos y estados temáticos comunes. |
| 93–108 | Ayuda e historial pasan a encabezado; se recupera la altura inferior en gráficas; el aviso temporal prevalece y restaura el contexto. El tipo Info y su color son los existentes en GDIEngine; el texto largo puede truncarse por su límite de ancho. |
| 109–116 | Selector de color compacto mediante motor. |
| 117–124 | Se conservan campos, steppers y desplegables comunes; botones de acción igualados. |
| 125–133 | Avisos centrados mediante WindowHeader; prioridad error, advertencia, confirmación, información; restauración después de 4.5 s. Paleta del motor, sin redefinirla. |
| 134–141 | Se conserva distribución de dos columnas, switches del motor y separadores; encabezados Batería/Preferencias con fuente regular. |
| 142–154 | Se reutiliza history_menu del motor: ocho intervalos y check de cierre, alineación derecha, borde del popup común. |

No se han cambiado políticas térmicas, límites de potencia, firmware, geometrías OSD ni configuración de perfiles. No se han añadido procesos ni servicios. Los temporizadores existentes se mantienen y el de avisos es temporal. La auditoría visual de cada control y la confirmación de los cambios en MSVC/Windows quedan pendientes. No se certifica el cumplimiento exacto de los 154 puntos sin las pruebas de integración; en particular, el tamaño del icono informativo, el ancho del aviso, las medidas exactas de los menús, la selección del panel cuando hay varios monitores WMI activos y la latencia de inicialización de audio, proyección y suscripción WMI deben verificarse. La conexión WMI se reutiliza dentro de cada lote; Refrigeración normal conserva la secuencia de muestras existente.

## Compilación

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DPREDATOR_BUILD_TESTS=ON
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

Para reproducir las pruebas sin descargar `main`, indicar `-DFETCHCONTENT_SOURCE_DIR_GDIENGINE=C:/ruta/GDIEngine` con la copia v0.8.43 aprobada. La rama main es mutable; si cambia su API, puede producir errores de compilación.
