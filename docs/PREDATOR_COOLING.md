# PredatorCooling — módulo de PredatorSettings v0.5.29

PHN16-73 / BIOS V1.28. Reutiliza predator_fans y predator_sensors. No crea un ejecutable independiente. La entrada al módulo consulta modo y consignas y sensores, sin escribir. Se rearman las lecturas 1000 ms después de cada operación, solo mientras el módulo está visible y la ventana no está minimizada. Al salir, ocultar, minimizar o cerrar se cancela el temporizador y se invalida la pasada de sensores mediante una bandera atómica. Antes de cada solicitud de temperatura/RPM se vuelve a comprobar la bandera; una llamada WMI ya iniciada puede terminar, pero sus resultados cancelados no se muestran. Un cambio de ventilación previamente aceptado puede completar su escritura y sus guardas térmicas y relecturas de configuración, sin iniciar otra pasada de telemetría fuera del módulo. No se acumulan consultas ni hay hilos residentes. El modo, porcentajes, temperaturas y RPM se reconsultan durante ese muestreo; no se redibujan los valores si no han cambiado.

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

Las escrituras siguen utilizando el protocolo existente y relectura, pasando por AUTO cuando cambia el modo manual. Se conservan las guardas de modelo/BIOS, CA, batería >=50 %, perfil Equilibrado y temperaturas manuales (CPU válida y <80 °C, GPU <80 °C si disponible). No se cambia el perfil automáticamente, no hay curvas ni gestión térmica por software. Si falla una escritura manual se conserva la recuperación AUTO de mejor esfuerzo de la biblioteca; no está garantizada si cambian las condiciones de alimentación. No se añade persistencia de ventiladores ni restauración al iniciar/reanudar; settings.ini y --restore siguen siendo RGB exclusivamente. Sin logs.

## Evidencia y pruebas pendientes

En PredatorSense original el usuario seleccionó 10 % en ambos con CPU Auto / GPU Manual: WMI 0xC100, 0x0A00, 0x0A00. Luego ambos en Manual y 0 %: WMI 0xC300, 0x0000, 0x0000. Esto valida la consigna y los estados, no las RPM/seguridad térmica de todos los valores ni la escritura del nuevo ejecutable. 0 % es consigna, no una orden garantizada de parar el ventilador. Las pruebas portables cubren codificación 0–100, rechazo de >100, modos mixtos y peticiones por canal. Pendiente MSVC, diseño visual y cambios físicos de modo/consigna, especialmente por debajo de 50 %, con las guardas indicadas. Medir CPU/RAM de nuevo.
