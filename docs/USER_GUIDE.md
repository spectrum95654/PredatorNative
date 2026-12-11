# Guía de uso

Instalar `PredatorNative_Setup_x64.exe` o ejecutar `PredatorNative.exe` en Windows x64. La instalación solicita elevación, registra tareas por usuario y no instala servicios ni controladores propios. La compatibilidad depende de las interfaces del equipo.

## Panel de control

La ventana se sitúa sobre las demás en la esquina inferior derecha del área útil de Windows, con un margen de 12 unidades lógicas cuando hay espacio suficiente. Se solicita la activación al abrirla. Cerrar con el botón X, Escape, Alt+F4 o al perder la activación; los clics que no provocan activación de otra ventana no generan necesariamente una notificación de cierre. Hotkeys permanece activo. Las operaciones en curso se finalizan antes de liberar el proceso gráfico.

- **Perfiles:** estado real del EC, selección de perfil y ciclo físico. Abrir la aplicación no modifica el perfil activo.
- **Refrigeración:** temperaturas de CPU, GPU y sistema, RPM y control sujeto a protecciones de hardware.
- **Térmico:** cuatro perfiles (Silencioso, Equilibrado, Gaming, Intensivo), independientes de rendimiento. Clic derecho en selector para renombrar (Enter confirma, Esc cancela); «Guardar perfil» persiste los ajustes. Arrastra puntos en ambos ejes, doble clic añade, clic derecho elimina puntos interiores. Rango 30–100 °C, resolución 1 °C/1 %, muestreo 1 s–10 min, cuantización 1/2/5/10 %, histéresis 1–5 °C. Los nuevos perfiles parten de la misma curva conservadora, no de cuatro calibraciones medidas. Los perfiles anteriores 1–4 se convierten y 5–8 se archivan en el INI. El switch responde pero no permite ON físico: sigue pendiente validar protección autónoma y retorno a AUTO. No consulta ni modifica los ventiladores desde el editor.
- **Iluminación:** brillo del teclado mediante A0, colores y efectos mediante A4; botón y tapa mediante A4. El selector de colores se integra a la izquierda cuando hay espacio; HEX permite editar el color cuando no lo hay. Al cambiar de zona se conserva el selector abierto y se carga el color de la nueva zona; la vista previa no aceptada se descarta. Los OSD presentan únicamente un icono centrado, sin texto visible.
- **Sistema:** bloqueo de tecla Windows, configuración de hardware, batería, procesador, restauración de preferencias y créditos. Las confirmaciones se presentan en el panel y los avisos en la cabecera.

El archivo `settings.ini` contiene las preferencias propias. No se importan ni exportan desde la interfaz. Restaurar valores predeterminados requiere confirmación y no cambia los ajustes de firmware, perfil ni ventiladores. La restauración de iluminación en inicio y reanudación procesa los destinos por separado y conserva las guardas de alimentación. La compatibilidad física y el comportamiento de la interfaz deben verificarse en Windows.
