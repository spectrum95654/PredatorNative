# PredatorSettings — v0.5.15

Autor: Abel Elias Ledo Amachi. Acer Predator Helios Neo 16 PHN16-73, BIOS V1.28; Windows AMD64, C++17 / Win32 / MSVC /MT. Aplicación unificada con iluminación RGB. No se utiliza PredatorSense, OpenRGB, ni otras aplicaciones PredatorNative como intermediarios.

## Uso

Abrir `PredatorSettings.exe` manualmente y pulsar Sistema en la cabecera. La primera consulta recupera cada ajuste del hardware; no se escribe en la apertura. Los campos desconocidos quedan ocultos. No hay botón Releer; si falla una consulta, reabrir la aplicación permite repetirla. La salud de batería es una estimación basada en FullChargedCapacity/DesignedCapacity; si no hay datos válidos no se muestra un número.

| Ajuste | Valores | Biblioteca |
|---|---|---|
| MUX configurado | Optimus, Solo NVIDIA, Automático | predator_mux + predator_graphics |
| Límite de carga | 100 %, 80 % | predator_battery |
| Carga USB apagado | Desactivada o corte al 10/20/30 % | predator_usb |
| LCD Overdrive | Desactivado, Activado | predator_display |
| Temporizador del teclado | Desactivado (0 s), activado (30 s) | predator_keyboard |

Seleccionar el valor deseado (MUX/USB) o pulsar el interruptor (batería/Overdrive/temporizador). Se aplica automáticamente, sin botón Aplicar. El panel usa dos columnas, la misma fuente y los mismos interruptores que RGB; los controles sin verificar no se muestran. No se envían cambios a otras filas. La lectura muestra el valor confirmado, no una selección pendiente. Si el estado no se puede leer o la capacidad MUX no es 7 se bloquea la escritura. Si hay un error, se muestran el diagnóstico y la última lectura obtenida; si esta falla se muestra Sin verificar. El programa reconsulta el ajuste antes de escribir y después de la operación; las propias bibliotecas también conservan sus relecturas. No hay reintento automático. MUX indica el modo configurado, no el modo efectivo de la GPU; se avisa de reinicio manual si corresponde. No se reinicia ni apaga el equipo por software.

## Restricciones y arquitectura

Se preserva el guard de PHN16-73/V1.28 y el requisito conservador existente de CA y batería >=50 % antes de escribir; seleccionar NVIDIA requiere que su adaptador esté disponible. Este guard no mide potencia del cargador. El ejecutable solicita elevación mediante UAC. No se modifica el protocolo, las firmas, ni se introducen comandos experimentales. Los ajustes se conservan en el hardware según su persistencia; MUX, batería, USB y Overdrive no se restauran desde un INI; el temporizador también se gestiona exclusivamente desde el hardware. El apartado Sistema no registra nuevas tareas ni servicios. El modo --restore se limita a RGB. Todas las operaciones RGB y de Configuración comparten un único turno de ejecución, con un hilo temporal MTA con espera Win32 bloqueante por mensajes o finalización; no hay consultas periódicas ni hilo permanente. El cierre espera una operación en curso, sin cancelarla a mitad de una escritura. Las llamadas WMI síncronas existentes pueden demorar según el proveedor; no se garantiza un límite estricto de finalización de ExecMethod. El mutex global existente serializa transacciones entre procesos, incluido el modo --restore.

## Validación

12 suites portables Release; consultar TEST_RESULTS.txt para resultados. La suite settings_app cubre conversiones de selección a protocolos MUX/USB, estado desconocido, índices fuera de rango, operaciones redundantes, ocupación y capacidad no compatible. No ejecuta Win32 ni WMI; queda pendiente compilar con MSVC en Actions y comprobar lectura y cambios físicos en PHN16-73. Ejecutar con alimentación adecuada. Probar primero lectura y cambios de batería, USB y Overdrive; comprobar MUX solo si se desea cambiarlo y reiniciar manualmente cuando corresponda.

El botón Sistema de la cabecera alterna entre configuración y la última pestaña RGB; las pestañas RGB se ocultan mientras se muestra Sistema. El temporizador HID se consulta antes de mostrar la ventana, y su interruptor aparece en Sistema únicamente con un valor confirmado. No hay botón Releer; los fallos muestran Sin verificar. La primera lectura de Sistema comienza tras el temporizador inicial, aunque el apartado siga oculto. Cambiar entre las pestañas RGB no modifica ajustes del equipo. No se inicia un segundo hilo de hardware en paralelo.

## v0.5.15: presentación y privilegios

Tema oscuro dibujado con GDI y controles nativos, sin dependencias adicionales. La interfaz usa el ancho completo para efectos dinámicos; los colores estáticos conservan su columna. El diálogo de color sigue siendo el diálogo nativo de Windows y puede conservar la apariencia del sistema. El ejecutable MSVC solicita elevación UAC; usar la misma cuenta administradora propietaria del INI. `0x80041003` corresponde a acceso denegado WMI; la elevación y el proxy del enumerador son correcciones propuestas, pendientes de comprobar en el equipo. No se alteran permisos globales de WMI. Sistema comienza su lectura después del temporizador sin esperar a abrir el apartado.
