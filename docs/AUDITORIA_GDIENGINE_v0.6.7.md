# Auditoría de integración gráfica — PredatorNative 0.6.7

Base: PredatorNative 0.6.6 y GDIEngine 0.9.15. Motor requerido: 0.9.16, publicado primero en main. Se conserva el estándar GDI + SSE2 + DIBSection reutilizable + BitBlt y el enlace modular estático.

| Punto | Resultado de revisión estática |
|---|---|
| 1 | Iconos y diálogos migrados en 0.6.6; se preserva identidad de ejecutables y sesiones de audio. |
| 2 | Botones migrados en 0.6.6; fábrica y estados de GDIEngine. |
| 3 | Sliders y progreso ya integrados; se centraliza adaptación de creación. |
| 4 | Desplegables y popups ya integrados; fábrica común tipada. |
| 5 | Switches y selectores: pintores del motor, estado funcional de la aplicación. |
| 6 | Etiquetas pintadas, métricas de tipografía y valor de batería centralizados. |
| 7 | Diálogos del motor; se conservan selectores de archivos del sistema. |
| 8 | Barras de desplazamiento existentes del motor. |
| 9 | Editor de curvas del motor, vista alternativa para históricos, paletas compartidas. |
| 10 | OSD y notificaciones del motor; sin nuevo polling. |
| 11 | Encabezados y marcos existentes; pintura de elementos compuestos delegada. |
| 12 | Temas y colores semánticos compartidos; RGB elegido por usuario permanece como dato. |
| 13 | Pintura de controles y regiones delegada a la ruta DIB reutilizable del motor; fluidez pendiente de prueba Windows. |
| 14 | Adaptadores redundantes reducidos; creación, etiquetas y pintores comunes trasladados. |
| 15 | Sin nuevos procesos ni temporizadores; consumo real pendiente de medición. |
| 16 | Enlace estático modular conservado. |

El motor no conoce WMI, HID, perfiles ni reglas de seguridad térmica. PredatorNative mantiene datos, distribución específica de pantallas, enrutamiento de comandos y validación de valores. El editor confirma el arrastre al soltar y cancela si pierde captura. Los iconos de identidad de otras aplicaciones siguen siendo recursos nativos de Windows. No se ha ejecutado el binario en Windows ni medido RAM, GDI/USER o parpadeos.

Validación disponible: 14 pruebas portátiles aprobadas en Release y 35 pruebas portátiles del motor. Compilación MSVC x64, pruebas Win32, GDIStudio y comprobación manual del hardware pendientes. Las pruebas portátiles no compilan la interfaz Win32. Comprobar en Windows especialmente edición de curvas, alternancia de históricos, foco, cambios de tema, instalador y redimensionamiento.
