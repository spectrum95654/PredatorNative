# Puntos 17–19 — Correcciones

- 17: ID 170 se usaba para información de hardware y restauración. `create_action_button` rechaza el ID existente; WM_CREATE abortaba y el usuario veía el aviso genérico. IDs de Sistema centralizados y comprobados; hardware usa 171. Se mantiene la protección del motor. Registro de diagnóstico al fallar creación.
- 18: Los switches AUTO reflejan la máscara de canales original. No se modificó esa lógica ni la obtención WMI. Temperatura GPU ausente se conserva como desconocida. Se compactó la ayuda y se mantienen edición, selección, marcadores y vista histórica.
- 19: GDIEngine v0.9.17 define geometría y leyenda comunes; márgenes 48/35/24/25 DIP, leyenda CPU/GPU/Sistema; fondo común, trazos 2 DIP y selección mediante puntos.

## Validación

35/35 pruebas portátiles del motor y 14/14 de PredatorNative en Release. Se añaden comprobaciones portátiles de IDs y geometría a cuatro DPI y pruebas Win32 de colisión y edición (pendientes de ejecución en Windows). No se ha compilado MSVC ni comprobado hardware o presentación real en Windows.
