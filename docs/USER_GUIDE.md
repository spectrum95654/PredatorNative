# Guía de uso

Instalar con `PredatorSenseNative_Setup_x64.exe` o ejecutar el binario portable `PredatorSenseNative.exe` en Windows x64. El instalador solicita elevación, registra tareas por usuario y ofrece los accesos directos disponibles. No instala controladores ni servicios propios. La desinstalación conserva las preferencias del usuario. El modelo y BIOS no bloquean la instalación; las funciones necesitan interfaces compatibles. El instalador no certifica el hardware.

- Rendimiento: perfiles de funcionamiento y configuración de CPU. Los cambios no alteran RGB ni ventiladores.
- Refrigeración: lecturas y modos de control, sujetos a las guardas del firmware.
- Iluminación: teclado, botón y tapa. El brillo real del teclado se lee mediante A0; botón y tapa usan el valor configurado.
- Sistema: ajustes disponibles, batería y preferencias. No contiene un inventario general del equipo.
- Hotkeys: receptor residente, botón Predator y ciclo de perfiles. No requiere iniciar la GUI permanentemente.

Las preferencias incompatibles se recrean con los valores predeterminados. Para una copia de preferencias usar la opción de exportación disponible; un archivo de esquema anterior no se importa. La restauración de iluminación en inicio/reanudación respeta las protecciones existentes. Si un dispositivo no está disponible, no debe forzarse su control. La nueva versión necesita validación Windows y física antes de considerarse estable.
