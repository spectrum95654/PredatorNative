# PredatorNative

**v0.5.76 · Windows x64 · C++17 / Win32**

Aplicación nativa de control de hardware Acer Predator, desarrollada por **Abel Elias Ledo Amachi**. Sustituye las funciones de control investigadas sin depender de PredatorSense original, sus servicios ni sus recursos gráficos. No es una herramienta de inventario del sistema.

## Funciones

| Módulo | Alcance |
|---|---|
| Perfiles | Perfiles de funcionamiento, ciclo físico e información de alimentación existente. |
| Refrigeración | Temperaturas de CPU, GPU y sistema, RPM y control de ventiladores según firmware. |
| Térmico | Cuatro perfiles, curvas CPU/GPU, intervalo de curva de 1 s–10 min, cuantización e histéresis. Sin umbrales de 65/75 °C; subidas evaluadas cada segundo, descensos según intervalo; recuperación AUTO limitada ante pérdida de control. |
| Iluminación | Teclado de cuatro zonas, botón y tapa; efectos y brillo. |
| Sistema | MUX, batería, carga USB, Overdrive, bloqueo de la tecla Windows, POST, temporizador, políticas CPU y restauración de preferencias cuando disponibles. |
| Hotkeys | Eventos físicos, apertura de GUI e indicadores OSD sin texto. |

## Compatibilidad

La investigación física previa se realizó en PHN16-73. No existe una restricción fija de modelo, fabricante ni versión de BIOS. La detección se basa en interfaces conocidas y comprobaciones de protocolo. PHN16-72, PHN16S-73 y otros equipos requieren validación física; coincidencia de identificadores no garantiza equivalencia de firmware. Algunas funciones pueden no estar disponibles.

## Uso y compilación

Ejecutar el instalador AMD64 o el binario portable. El residente Hotkeys es el único proceso propio permanente previsto; las otras operaciones son temporales. La configuración propia se guarda en `%LOCALAPPDATA%\PredatorNative\settings.ini`. No se migran esquemas antiguos. La sección `[Thermal]` conserva el esquema 1: se convierten los cuatro primeros slots de v0.5.72 y se archivan los restantes en el mismo INI; no se pierde la configuración RGB. El cambio de perfil no modifica iluminación ni refrigeración. El instalador no crea ni elimina accesos directos del escritorio. No se añade sondeo periódico de compatibilidad. Térmico no exige Hotkeys ni un modo inicial AUTO; la curva cubre todo el rango. Cada perfil guarda switches AUTO independientes de CPU/GPU (ambos OFF por defecto en perfiles nuevos). Las curvas se aplican a canales seleccionados con telemetría válida; si falta una temperatura, ese canal queda en AUTO y el otro continúa. El retorno de una temperatura recupera su curva si se permite control manual. La gráfica muestra CPU/GPU/sistema solo mientras está visible; los porcentajes son solicitudes aceptadas, no RPM. Con ambos AUTO no hay muestreo de control en segundo plano. No hay reintentos repetidos de recuperación AUTO. Se mantiene una recuperación única ante pérdida real de control, incluidos cierre de sesión y terminación inesperada cuando Hotkeys está disponible. Térmico funciona con su ciclo normal, sin acciones específicas de energía; no se inicia automáticamente tras un reinicio. La protección física autónoma no se considera certificada. La interfaz incorpora el icono cuadrado redondeado, títulos regulares y autoría en la línea de versión/modelo. La aceptación integral en Windows y el hardware sigue pendiente.


Para compilar, utilizar Visual Studio 2022, Windows SDK y CMake 3.21+. Véase [Desarrollo](docs/DEVELOPMENT.md). Esta entrega es código fuente, no un binario Windows certificado.

## Documentación

- [Arquitectura](docs/ARCHITECTURE.md)
- [Protocolos y evidencias](docs/HARDWARE_PROTOCOL.md)
- [Desarrollo](docs/DEVELOPMENT.md)
- [Guía de uso](docs/USER_GUIDE.md)
- [Auditoría y validación](docs/AUDIT.md)
- [Historial de cambios](CHANGELOG.md)

**Autor:** Abel Elias Ledo Amachi. Este paquete no contiene una licencia explícita; no presupone derechos adicionales de redistribución.
