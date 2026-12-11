# PredatorCooling — módulo de PredatorSettings v0.5.31

PHN16-73 / BIOS V1.28. Reutiliza predator_fans y predator_sensors. La entrada al módulo y la reanudación de la ventana consultan el modo y las consignas, sin escribir. Después se lee un solo selector GetGamingSysInfo por turno, alternando CPU temperatura, CPU RPM, GPU temperatura y GPU RPM. El intervalo es fijo de 1 segundo; se elimina el selector de Sistema. Se rearma después de finalizar la operación anterior: una vuelta de cuatro sensores dura al menos 4 segundos. La interfaz mantiene el último dato de cada sensor y muestra — si su consulta falla. El modo y los porcentajes no se sondean periódicamente: se leen al entrar y al realizar un cambio, por lo que los cambios externos se reflejan al volver al módulo. Al salir, minimizar, ocultar o cerrar se cancela el temporizador y la consulta pendiente; una llamada ya iniciada puede terminar y se descarta su resultado. Las escrituras aceptadas conservan todas las guardas de seguridad y relecturas; pueden realizar más de una consulta y no forman parte del sondeo. Sin hilos residentes ni logs.

## Controles y modos

| Modo | WMI | CPU | GPU |
|---|---|---|---|
| Automático | 0x41 | Auto | Auto |
| Máximo | 0x82 | Máximo | Máximo |
| Personalizado | 0x43 | Manual | Auto |
| Personalizado | 0xC1 | Auto | Manual |
| Personalizado | 0xC3 | Manual | Manual |

Los estados parciales de máximo 0x42/0x81 se reconocen pero no se presentan como Máximo global. Se permiten cambios explícitos a los modos representados. En Personalizado hay dos paneles, cada uno con su temperatura y RPM, barra y campo 0–100 % y un interruptor Automático independiente. Solo el canal manual tiene la consigna editable. Al activar Auto en el último canal manual se pasa al modo Automático global, no existe un estado WMI diferenciado para Personalizado con ambos canales en Auto. El porcentaje leído se conserva aunque el canal esté en Auto. Para entrar en manual se usa la consigna válida reconsultada (o la última válida; al inicio el valor de reserva es 100 %). Una edición de un solo canal conserva la consigna reconsultada del otro; se rechaza si el modo cambió desde la solicitud. Las barras confirman al terminar el arrastre o mediante teclado; los campos al pulsar Enter o perder el foco. Si una lectura falla se presenta —; un 0 RPM válido no se confunde con dato ausente.

## Seguridad y persistencia

Las escrituras siguen utilizando el protocolo existente y relectura, pasando por AUTO cuando cambia el modo manual. Se conservan las guardas de modelo/BIOS, CA, batería >=50 %, perfil estable durante cada transacción (los cinco perfiles reconocidos, desde v0.5.64) y temperaturas manuales (CPU válida y <80 °C, GPU <80 °C si disponible). No se cambia el perfil automáticamente, no hay curvas ni gestión térmica por software. Si falla una escritura manual se conserva la recuperación AUTO de mejor esfuerzo de la biblioteca; no está garantizada si cambian las condiciones de alimentación. No se añade persistencia de ventiladores ni restauración al iniciar/reanudar; settings.ini y --restore siguen siendo RGB exclusivamente. Sin logs.

## Evidencia y pruebas pendientes

En PredatorSense original el usuario seleccionó 10 % en ambos con CPU Auto / GPU Manual: WMI 0xC100, 0x0A00, 0x0A00. Luego ambos en Manual y 0 %: WMI 0xC300, 0x0000, 0x0000. Esto valida la consigna y los estados, no las RPM/seguridad térmica de todos los valores ni la escritura del nuevo ejecutable. 0 % es consigna, no una orden garantizada de parar el ventilador. Las pruebas portables cubren codificación 0–100, rechazo de >100, modos mixtos y peticiones por canal. Pendiente MSVC, diseño visual y cambios físicos de modo/consigna, especialmente por debajo de 50 %, con las guardas indicadas. Medir CPU/RAM de nuevo.

## v0.5.64

Se retira la restricción de pruebas iniciales a Equilibrado. Máximo y Personalizado pueden solicitarse también en Eco, Silencioso, Rendimiento y Turbo, sin cambiar el perfil activo. Se conservan las guardas de CA, batería y temperatura manual; se exige relectura de modo y consignas. La interfaz informa las excepciones de escritura, en vez de descartarlas silenciosamente. La selección final sigue reflejando el estado confirmado; no se fuerza un modo rechazado. Compatibilidad física en Eco y Silencioso pendiente.
