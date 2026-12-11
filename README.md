# PredatorNative

**v0.5.72 · Windows x64 · C++17 / Win32**

Aplicación nativa de control de hardware Acer Predator, desarrollada por **Abel Elias Ledo Amachi**. Sustituye las funciones de control investigadas sin depender de PredatorSense original, sus servicios ni sus recursos gráficos. No es una herramienta de inventario del sistema.

## Funciones

| Módulo | Alcance |
|---|---|
| Perfiles | Perfiles de funcionamiento, ciclo físico e información de alimentación existente. |
| Refrigeración | Temperaturas de CPU, GPU y sistema, RPM y control de ventiladores según firmware. |
| Térmico (editor) | Ocho perfiles, curvas gráficas CPU/GPU e intervalo de 1–10 minutos. Activación física bloqueada hasta validar seguridad autónoma y retorno a AUTO. |
| Iluminación | Teclado de cuatro zonas, botón y tapa; efectos y brillo. |
| Sistema | MUX, batería, carga USB, Overdrive, bloqueo de la tecla Windows, POST, temporizador, políticas CPU y restauración de preferencias cuando disponibles. |
| Hotkeys | Eventos físicos, apertura de GUI e indicadores OSD sin texto. |

## Compatibilidad

La investigación física previa se realizó en PHN16-73. No existe una restricción fija de modelo, fabricante ni versión de BIOS. La detección se basa en interfaces conocidas y comprobaciones de protocolo. PHN16-72, PHN16S-73 y otros equipos requieren validación física; coincidencia de identificadores no garantiza equivalencia de firmware. Algunas funciones pueden no estar disponibles.

## Uso y compilación

Ejecutar el instalador AMD64 o el binario portable. El residente Hotkeys es el único proceso propio permanente previsto; las otras operaciones son temporales. La configuración propia se guarda en `%LOCALAPPDATA%\PredatorNative\settings.ini`. No se migran esquemas antiguos. La sección opcional `[Thermal]` amplía el esquema 1 sin invalidar las preferencias v0.5.71. El cambio de perfil no modifica iluminación ni refrigeración. El instalador no crea ni elimina accesos directos del escritorio. No se añade sondeo periódico de compatibilidad.

Para compilar, utilizar Visual Studio 2022, Windows SDK y CMake 3.21+. Véase [Desarrollo](docs/DEVELOPMENT.md). Esta entrega es código fuente, no un binario Windows certificado.

## Documentación

- [Arquitectura](docs/ARCHITECTURE.md)
- [Protocolos y evidencias](docs/HARDWARE_PROTOCOL.md)
- [Desarrollo](docs/DEVELOPMENT.md)
- [Guía de uso](docs/USER_GUIDE.md)
- [Auditoría y validación](docs/AUDIT.md)
- [Historial de cambios](CHANGELOG.md)

**Autor:** Abel Elias Ledo Amachi. Este paquete no contiene una licencia explícita; no presupone derechos adicionales de redistribución.
