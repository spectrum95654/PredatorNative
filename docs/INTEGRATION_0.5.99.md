# PredatorNative 0.5.99

Base: PredatorNative 0.5.98. Dependencia verificada localmente: GDIEngine 0.8.44.

| Punto | Cambios |
|---|---|
| 1 | `history_graph::paint_thermal` adapta los márgenes internos de `temperature_chart` a `thermal_plot` de GDIEngine; coincide el rectángulo de cuadrícula en ambas vistas de Térmico y se conservan las escalas. No se duplican renderizadores. |
| 2 | `CoolingMax` sustituido por `RgbLabelSpeed` en las referencias de los botones de Refrigeración. |
| 3 | Se utiliza la paleta de GDIEngine 0.8.44, sin duplicarla. |
| 4 | Se procesan los eventos `TB_THUMBTRACK`, teclado y final de arrastre. Una operación en vuelo, último valor pendiente, espaciado de inicios programados de 50 ms, trabajo WMI fuera del hilo gráfico y confirmación del valor final. No hay temporizador periódico nuevo. |
| 5 | Corrección de extremos mediante el slider compartido de GDIEngine 0.8.44. |
| 6 | `vertical_gap=6` en el modelo común y posiciones de Controles, Perfiles, Refrigeración, Iluminación, Energía CPU y Sistema. Separaciones internas particulares de los controles se mantienen cuando corresponden a su composición. |
| 7 | Etiqueta Rendimiento sin flechas ni puntos suspensivos, conserva acción y estado. |

No se modifican OSD, cabecera ni navegación. Sin nuevos procesos ni cambios de protocolos, lógica térmica o perfiles. La rama remota sigue siendo main; para construir antes de publicar el motor, usar `FETCHCONTENT_SOURCE_DIR_GDIENGINE` con la ruta de la copia local.

## Validación

- Configuración CMake y compilación de los objetivos portables con GDIEngine 0.8.44 local.
- 14/14 pruebas CTest (incluyendo relaciones de geometría del modelo).
- Pendiente: compilación Win32/MSVC, comprobar bordes de gráfico y texto en pantalla, las seis páginas y sus tamaños al DPI real, eventos del brillo y respuesta física (la latencia depende de WMI), y comprobar el selector y extremos de slider con la nueva revisión del motor.
- Los tests portables no compilan los paneles Win32 ni verifican la apariencia final.
