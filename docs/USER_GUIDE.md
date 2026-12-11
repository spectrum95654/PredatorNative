# Guía de uso

Instalar `PredatorNative_Setup_x64.exe` o ejecutar `PredatorNative.exe` en Windows x64. La instalación solicita elevación, registra tareas por usuario y no instala servicios ni controladores propios. La compatibilidad depende de las interfaces del equipo.

## Panel de control

La ventana se sitúa sobre las demás en la esquina inferior derecha del área útil de Windows. Cerrar con X, Escape o al perder la activación. Hotkeys permanece activo. Las operaciones en curso se finalizan antes de liberar el proceso gráfico.

- **Perfiles:** estado real del EC, selección de perfil y ciclo físico. Abrir la aplicación no modifica el perfil activo.
- **Refrigeración:** temperaturas, RPM y control sujeto a protecciones de hardware.
- **Iluminación:** brillo del teclado mediante A0, colores y efectos mediante A4; botón y tapa mediante A4. El selector de colores se integra a la izquierda cuando hay espacio; HEX permite editar el color cuando no lo hay.
- **Sistema:** configuración de hardware, batería, procesador, restauración de preferencias y créditos. Las confirmaciones se presentan en el panel y los avisos en la cabecera.

El archivo `settings.ini` contiene las preferencias propias. No se importan ni exportan desde la interfaz. Restaurar valores predeterminados requiere confirmación y no cambia los ajustes de firmware, perfil ni ventiladores. La restauración de iluminación en inicio y reanudación procesa los destinos por separado y conserva las guardas de alimentación. La compatibilidad física y el comportamiento de la interfaz deben verificarse en Windows.
