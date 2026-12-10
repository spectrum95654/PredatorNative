# PredatorSettings — v0.5.16

Autor: Abel Elias Ledo Amachi. Acer Predator Helios Neo 16 PHN16-73, BIOS V1.28; Windows AMD64, C++17 / Win32 / MSVC /MT. Aplicación unificada con iluminación RGB. No se utiliza PredatorSense, OpenRGB, ni otras aplicaciones PredatorNative como intermediarios.

## Uso

Abrir `PredatorSettings.exe` manualmente y seleccionar la pestaña Sistema. La primera consulta recupera cada ajuste del hardware; no se escribe en la apertura. Los campos desconocidos quedan ocultos. No hay botón Releer; si falla una consulta, reabrir la aplicación permite repetirla. La salud de batería es una estimación basada en FullChargedCapacity/DesignedCapacity; si no hay datos válidos no se muestra un número.

| Ajuste | Valores | Biblioteca |
|---|---|---|
| MUX configurado | Optimus, Solo NVIDIA, Automático | predator_mux + predator_graphics |
| Límite de carga | 100 %, 80 % | predator_battery |
| Carga USB apagado | Desactivada o corte al 10/20/30 % | predator_usb |
| LCD Overdrive | Desactivado, Activado | predator_display |
| Temporizador del teclado | Desactivado (0 s), activado (30 s) | predator_keyboard |

Seleccionar el valor deseado (MUX/USB) o pulsar el interruptor (batería/Overdrive/temporizador). Se aplica automáticamente, sin botón Aplicar. El panel usa selectores a ancho completo y filas con interruptores a la derecha. No hay etiquetas de progreso, confirmación, diagnóstico ni barra de estado. Durante una operación los controles conocidos conservan su última posición confirmada y están deshabilitados; los desconocidos permanecen ocultos. La lectura posterior actualiza el valor observado, o lo oculta si no se puede confirmar. No se envían cambios a otras filas. Si el estado no se puede leer o la capacidad MUX no es 7 se bloquea la escritura. Se reconsulta el ajuste antes de escribir y después de la operación; no hay reintento automático. MUX indica el modo configurado, no el efectivo; puede requerir reiniciar manualmente. No se reinicia ni apaga el equipo por software.

## Restricciones y arquitectura

Se preserva el guard de PHN16-73/V1.28 y el requisito conservador existente de CA y batería >=50 % antes de escribir; seleccionar NVIDIA requiere que su adaptador esté disponible. Este guard no mide potencia del cargador. El ejecutable solicita elevación mediante UAC. No se modifica el protocolo, las firmas, ni se introducen comandos experimentales. Los ajustes se conservan en el hardware según su persistencia; MUX, batería, USB y Overdrive no se restauran desde un INI; el temporizador también se gestiona exclusivamente desde el hardware. El apartado Sistema no registra nuevas tareas ni servicios. El modo --restore se limita a RGB. Todas las operaciones RGB y de Configuración comparten un único turno de ejecución, con un hilo temporal MTA con espera Win32 bloqueante por mensajes o finalización; no hay consultas periódicas ni hilo permanente. El cierre espera una operación en curso, sin cancelarla a mitad de una escritura. Las llamadas WMI síncronas existentes pueden demorar según el proveedor; no se garantiza un límite estricto de finalización de ExecMethod. El mutex global existente serializa transacciones entre procesos, incluido el modo --restore.

## Validación

12 suites portables Release; consultar TEST_RESULTS.txt para resultados. La suite settings_app cubre conversiones de selección a protocolos MUX/USB, estado desconocido, índices fuera de rango, operaciones redundantes, ocupación y capacidad no compatible. No ejecuta Win32 ni WMI; queda pendiente compilar con MSVC en Actions y comprobar lectura y cambios físicos en PHN16-73. Ejecutar con alimentación adecuada. Probar primero lectura y cambios de batería, USB y Overdrive; comprobar MUX solo si se desea cambiarlo y reiniciar manualmente cuando corresponda.

Sistema es la cuarta pestaña. El temporizador HID se consulta antes de mostrar la ventana, y su interruptor aparece únicamente con un valor confirmado. La primera lectura de Sistema comienza tras el temporizador inicial, aunque la pestaña siga oculta. No hay botón Releer ni sondeo periódico. Cambiar entre pestañas no modifica ajustes del equipo.

## v0.5.16: presentación y persistencia

Tema claro con GDI y controles nativos, cuatro pestañas iguales, sin casillas RGB, sin textos de verificación y sin archivos de registro. Se conserva el diálogo de color nativo de Windows. El ejecutable mantiene elevación UAC y seguridad del enumerador WMI introducidas en v0.5.15. No se alteran permisos globales de WMI. Las lecturas y escrituras físicas y la interfaz MSVC siguen pendientes de prueba en Windows.
