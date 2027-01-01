# v0.6.106 — Todo en settings.ini, sin migraciones

- «Sincr.» y «Térmico al iniciar» pasan del registro a settings.ini (SchemaVersion=3).
- Se quitan migraciones y formatos antiguos, y la retirada de PredatorSense Native en el instalador.
- Un settings.ini anterior se guarda como .bak y se empieza con valores por defecto.
- Pendiente: compilación MSVC y validación en el equipo.

# v0.6.105 — Ventiladores sincronizados

- Térmico: interruptor «Sincr.» (apagado por defecto); los dos ventiladores usan el porcentaje más alto.
- Al iniciar sesión se pone Auto antes de lanzar Térmico. La EC recuerda el último modo al reiniciar.
- Pendiente: compilación MSVC y validación en el equipo.

# v0.6.104 — Térmico vuelve tras reiniciar

- Si lo último elegido fue Térmico, Hotkeys lo lanza 10 s después de iniciar sesión.
- Con Auto, Máximo o Personalizado no se envía nada: la EC arranca en Auto.
- Pendiente: compilación MSVC y prueba tras reiniciar.

# v0.6.103 — Wi-Fi y Bluetooth abren antes

- Las dos ventanas se muestran ya pintadas (sin destello blanco).
- Wi-Fi consulta la red tras mostrarse; Bluetooth lee las baterías en un hilo aparte.
- La rueda recoloca una sola vez por giro.
- Pendiente: compilación MSVC y validación visual en el equipo.

# v0.6.102 — Dispositivos conectados abre al instante

- La búsqueda se hace en un hilo aparte y la lista se dibuja en una sola superficie.
- La ventana se muestra ya pintada (sin destello blanco).
- Se quitan Bluetooth, Audio, Cámaras y Teclados y ratones.
- Pendiente: compilación MSVC y validación visual en el equipo.

# v0.6.101 — Dispositivos conectados rediseñado

- Sin encabezado: iconos por categoría, estado visible, ficha en una columna y copiar identificadores.
- Sin parpadeos al desplazar: panel compuesto fuera de pantalla y una sola recolocación por giro de rueda.
- Pendiente: compilación MSVC y validación visual en el equipo.

# v0.6.100 — Rendimiento: las dos GPU a la vez

- Se retira el botón que alternaba entre GPU e iGPU.
- Con gráfica integrada, el recuadro se divide en dos tarjetas compactas: GPU arriba e iGPU abajo.
- Pendiente: compilación MSVC y validación visual en el equipo.

# v0.6.99 — La gráfica térmica llena el espacio libre

- La ventana vuelve a su altura anterior (se deshacen los 80 px de la v0.6.98).
- Térmico: el gráfico llega hasta el borde inferior. Los márgenes internos se reducen con GDIEngine 0.9.36.
- Pendiente: compilación MSVC y validación visual en el equipo.

# v0.6.98 — Refrigeración más alta

- Refrigeración y Térmico: 80 px lógicos más de altura para los gráficos; si la pantalla no alcanza, la ventana se ajusta al área de trabajo.
- Pendiente: compilación MSVC y validación visual en el equipo.

# v0.6.97 — Gráfico térmico más ancho, sin «Editar curva»

- Térmico: se retira el botón «Editar curva»; la curva vuelve a editarse directamente en el gráfico.
- Térmico: el gráfico usa más ancho. La escala cada 20 % llega con GDIEngine 0.9.35.
- Pendiente: compilación MSVC y validación visual en el equipo.

# v0.6.96 — Térmico sin inicio auto ni rampas

- Controles: se retiran los cuatro iconos de estado junto a los vatios.
- Térmico: se retiran las rampas de subida y bajada; los perfiles que las tenían siguen cargando.
- Térmico: se retira "Inicio auto". No arranca tras reiniciar y, al apagar o cerrar sesión, los ventiladores vuelven a AUTO. Si estaba activo al suspender, se restaura.
- Térmico: botón "Editar curva"; la curva no se modifica hasta pulsarlo.
- Pendiente: compilación MSVC y validación en el equipo.

# v0.6.95 — Alertas de temperatura con el tema del motor

- Rendimiento: el aviso desde 80 °C y la alerta desde 90 °C usan `notice_ink` de GDIEngine y respetan el contraste alto.
- Pendiente: compilación MSVC y validación visual en el equipo.

# v0.6.94 — Dispositivos plegables, desplazamiento e iconos de estado

- Rendimiento y Dispositivos conectados se abren sin encabezado.
- Dispositivos conectados: grupos y dispositivos plegados, uno desplegado a la vez; sin SSID ni señal Wi-Fi.
- Dispositivos, Wi-Fi y Bluetooth: al desplazarse, las filas se recortan en vez de ocultarse y se repintan de una vez.
- Controles: el icono de Iluminación es el del efecto del teclado y el de Energía CPU, el de su perfil.
- Pendiente: compilación MSVC y validación visual en el equipo.

# v0.6.93 — Rampas térmicas, espera de lecturas y GPU integrada

- Térmico: "Rampa de subida" y "Rampa de bajada" por perfil, de 0 a 10 %/s (0 = sin rampa); por defecto 10 y 2.
- Térmico: no toca los ventiladores hasta leer CPU y GPU (o la CPU en su lugar).
- Térmico: tras suspender se restaura si "Inicio auto" está activo; si no, los ventiladores quedan en AUTO.
- Rendimiento: un icono en la tarjeta de GPU alterna entre NVIDIA e integrada.
- Versiones anteriores no leen los perfiles térmicos guardados con esta.
- Pendiente: compilación MSVC y validación en el equipo.

# v0.6.92 — Flechas en los planes de Energía CPU

- De Ahorro máximo a Máximo rendimiento: flechas hacia abajo, igual y hacia arriba, distintas de los iconos de Perfiles.
- Requiere GDIEngine 0.9.33.
- Pendiente: compilación MSVC y validación visual en el equipo.

# v0.6.91 — Iconos en los perfiles de Energía CPU

- Cada perfil lleva su icono en la lista, en el desplegable cerrado y en «Copiar de perfil».
- Requiere GDIEngine 0.9.32.
- Pendiente: compilación MSVC y validación visual en el equipo.

# v0.6.90 — Estados solo con iconos

- Perfil, refrigeración, iluminación y Energía CPU se muestran solo con iconos, sin texto ni avisos al pasar el ratón.
- El icono de Energía CPU va en verde en los planes de ahorro y en ámbar en los de rendimiento.
- Las cajas de la fuente y de los vatios vuelven a su tamaño anterior.
- Pendiente: compilación MSVC y validación visual en el equipo.

# v0.6.89 — Estado de los módulos en Controles

- A la izquierda de los vatios: perfil actual, refrigeración, iluminación y Energía CPU, con aviso al pasar el ratón.
- Se actualiza cada 15 s, al abrir Controles y al cambiar de perfil o de Térmico.
- Pendiente: compilación MSVC y validación visual en el equipo.

# v0.6.88 — Barra de tareas delgada

- Clic derecho en el botón de la barra de tareas: alterna entre barra gruesa y delgada (Windows 11 26H2).
- El clic izquierdo sigue alternando el ocultado automático.
- Pendiente: compilación MSVC y validación en el equipo.

# v0.6.87 — Avisos de radios y rayo de batería

- El aviso de los iconos Wi-Fi y Bluetooth ya no muestra la red ni los dispositivos conectados.
- Corrección: el rayo de carga se dibujaba fuera de la batería; ahora va centrado sobre ella.
- Pendiente: compilación MSVC y validación en el equipo.

# v0.6.86 — Rendimiento rediseñado

- CPU y GPU con anillo de uso, temperatura grande e historial de los últimos 2 minutos.
- Red y disco con mini gráfica de sus dos sentidos.
- Corrección: las barras de núcleos se dibujaban más abajo que su fondo y los usos bajos no se veían.
- Sin consultas, hilos ni temporizadores nuevos; el historial empieza al abrir el panel.
- Pendiente: compilación MSVC y validación visual en el equipo.

# v0.6.85 — Térmico más simple

- El filtro de retardo se aplica también desde 90 °C.
- Un canal sin lectura ya no pasa a AUTO: conserva su última velocidad. La GPU sigue a la CPU desde la primera lectura perdida.
- Se eliminan código y mensajes sin uso.
- Pendiente: compilación MSVC y validación en el equipo.

# v0.6.84 — Inicio auto desde Hotkeys

- "Inicio auto" (apagado por defecto) solo guarda la preferencia; Hotkeys lanza Térmico al iniciar.
- Elegir Térmico lo activa; las curvas se editan en marcha.
- Térmico ya no envía AUTO al detenerse ni al fallar una lectura.
- Pendiente: compilación MSVC y validación en el equipo.

# v0.6.83 — Sin AUTO de emergencia

- Hotkeys ya no envía AUTO si el proceso térmico cae sin cerrar limpio; solo actualiza el estado. La EC protege los ventiladores.
- Pendiente: compilación MSVC y validación en el equipo.

# v0.6.82 — Térmico con inicio automático

- El switch "Inicio auto" sustituye a Iniciar/Detener: al elegir Térmico el control arranca solo.
- Los ajustes de la tuerca se pueden cambiar en marcha y se aplican sin soltar los ventiladores.
- Pendiente: compilación MSVC y validación en el equipo.

# v0.6.81 — Escala del historial térmico

- El historial de temperatura va de 30 a 100 °C. Requiere GDIEngine 0.9.31.
- Pendiente: compilación MSVC y validación en el equipo.

# v0.6.80 — Efectos de iluminación visibles

- Corrección: 0.6.79 había borrado la colocación del rótulo "Efecto" y de sus botones.
- Pendiente: compilación MSVC y validación visual en el equipo.

# v0.6.79 — Dirección RGB y reparto de la fila

- La dirección se elige con dos botones de flecha; la lista anterior salía vacía porque el desplegable solo pinta texto.
- Brillo ocupa todo el ancho si está solo, comparte a medias con Velocidad y en tercios cuando también hay Dirección.
- Pendiente: compilación MSVC y validación visual en el equipo.

# v0.6.78 — Turbo fuera de "Con cargador" y GPU sin lectura

- "Con cargador" ya no ofrece Turbo, así la app no lo pone sola al arrancar; un ajuste anterior pasa a "No cambiar".
- Sin lectura de GPU, su curva usa la temperatura de la CPU (antes, la del sistema) y el gráfico indica "GPU (CPU)".
- Pendiente: compilación MSVC y validación en el equipo.

# v0.6.77 — Alturas estándar en Ajustes térmicos

- Selectores y campo de nombre con la altura de selector de GDIEngine; Guardar con la altura de botón.
- Pendiente: compilación MSVC y validación en el equipo.

# v0.6.76 — Campos térmicos cortos

- Corrección: se retira el ajuste de ancho de 0.6.75, que dejaba los campos sin verse.
- Los selectores de Ajustes térmicos pasan a un ancho corto y el panel se reduce con ellos.
- Pendiente: compilación MSVC y validación en el equipo.

# v0.6.75 — Sistema y ajustes térmicos

- Se elimina el espacio vacío bajo la página Sistema.
- Si no hay temperatura de GPU, su curva usa la del sensor del sistema (tras la tolerancia habitual) y el gráfico lo indica.
- Los campos de Ajustes térmicos y el panel se ajustan al ancho de su contenido.
- Pendiente: compilación MSVC y validación en el equipo.

# v0.6.74 — Limpieza documental

- Alinea el registro de versiones con la estructura actual del proyecto.

# v0.6.73 — Simplificación del módulo Sistema

- Retira componentes secundarios y dependencias que ya no forman parte del conjunto funcional.
- Actualiza el sistema de compilación y la documentación del proyecto.

# v0.6.72 — Corrección de compilación del instalador

- Corrige las dos llamadas a `setup_app::enabled` para utilizar su firma declarada de un único argumento.
- No modifica el comportamiento de habilitación de controles ni las operaciones de instalación y desinstalación.

# v0.6.71 — Selector de dirección RGB con iconos

- Sustituye las etiquetas de texto «Izquierda» y «Derecha» por glifos vectoriales de flecha del catálogo GDIEngine.
- Conserva el ComboBox nativo, la selección, la navegación por teclado y el valor de dirección usado por el modelo RGB.
- Mantiene el tamaño y la posición del control; las opciones se representan con iconos centrados y estados visuales del tema.

# v0.6.70 — Alineación de controles RGB

- Unifica la altura visual de los deslizadores de brillo y velocidad con el selector de dirección.
- Centra verticalmente los campos numéricos respecto a esa misma línea de controles.
- Conserva las columnas, separaciones, orden y comportamiento de los controles.

# v0.6.69 — Panel de ajustes térmicos más compacto

- Reduce el ancho de los selectores de ajustes térmicos de 180 a 140 px y el espacio entre columnas de 10 a 8 px.
- Mantiene las etiquetas, opciones, controles, distribución vertical y comportamiento del panel.

# v0.6.68 — Repintado del panel Dispositivos conectados

- Agrupa los cambios de posición y visibilidad de las filas con `DeferWindowPos`, suprimiendo los repintados implícitos durante el desplazamiento.
- Evita invalidar toda la ventana: solo se invalida el viewport de la lista y se repintan las filas visibles.
- Mantiene fija la cabecera y conserva el comportamiento de expansión, ocultación de filas y barra de desplazamiento.
- La compilación MSVC x64 y la comprobación visual del desplazamiento quedan pendientes de validar.

# v0.6.67 — Primitivas de dibujo y batería en carga

- Los marcos de validación de Energía CPU y los separadores de la fila térmica usan `gdi_engine::fill`; PredatorNative conserva los colores y las decisiones visuales.
- El indicador de carga se dibuja después del pictograma de batería, centrado sobre su cuerpo y con contraste respecto al nivel.
- CMake comprueba que GDIEngine exponga la primitiva reutilizable `fill`.
- Se conserva en PredatorNative la composición del rayo hasta disponer de un glifo de rayo reutilizable en el catálogo del motor.

# v0.6.66 — Iconografía unificada con GDIEngine

- El mezclador de audio deja de cargar iconos de ejecutables desde Windows Shell; utiliza el pictograma vectorial `Glyph::Activity` del catálogo de GDIEngine.
- Elimina `ShellIcon` y el estado de icono/ruta asociado a las filas del popup de audio. La ruta del proceso se conserva en el modelo únicamente para identificar y nombrar la sesión.
- El OSD de batería mantiene el dibujo vectorial de batería y carga de GDIEngine; PredatorNative solo suministra porcentaje, estado y origen de alimentación.
- CMake deja de exigir `GDIShellIcon.hpp`; conserva la comprobación de la API reutilizable del OSD de batería.

# v0.6.65 — Iconos del Shell y OSD de batería en GDIEngine

- El mezclador de audio utiliza `gdi_engine::ShellIcon` para cargar y administrar iconos de ejecutables mediante Windows Shell.
- El OSD de batería utiliza `TextToast::show_battery_source`; GDIEngine dibuja batería, carga, porcentaje y subtítulo. PredatorNative conserva la detección del origen y los textos.
- Se elimina el pintor de batería duplicado de PredatorNative; no se traslada lógica de alimentación al motor.
- CMake comprueba las nuevas APIs de GDIEngine 0.9.29.

# v0.6.64 — Popup Rendimiento más compacto

- Conserva la distribución existente: CPU/GPU arriba, RAM dentro de CPU, procesos en dos columnas y Red/Disco abajo.
- Reduce alturas, separaciones y filas para aprovechar mejor el espacio sin eliminar métricas ni incorporar datos nuevos.
- Ajusta la altura del popup al nuevo contenido; conserva sensores auxiliares y tiempo de encendido.
- Pendiente: compilación MSVC x64 y validación visual en Windows.

# v0.6.63 — Inclusión explícita de GDICanvas

- Incluye directamente la cabecera pública `GDICanvas.hpp` en la implementación de la tarjeta Sistema; no depende de inclusiones transitivas.
- Incrementa la versión de PredatorNative.

# v0.6.62 — Reutilización de PaintCanvas en la tarjeta Sistema

- La tarjeta de información del sistema utiliza `gdi_engine::PaintCanvas` para coordenadas DIP, texto y marcos con fondo, cara y borde.
- PredatorNative conserva composición, datos del sistema, colores semánticos y emblemas Predator.
- CMake comprueba la API `PaintCanvas::frame` de GDIEngine v0.9.28 o posterior.

# v0.6.61 — Extracción de primitivas gráficas a GDIEngine

- El panel Rendimiento reutiliza `gdi_engine::PaintCanvas` para coordenadas DIP, escalado DPI, texto, filas, barras, recuadros y encabezados con iconos.
- PredatorNative conserva la composición CPU/GPU, telemetría, formato de valores y umbrales térmicos; no se mueve lógica de hardware.
- Requiere GDIEngine v0.9.27 o posterior.

# v0.6.60 — Limpieza de advertencias del instalador

- Renombra la variable local del resultado del diálogo para evitar C4459 con `setup_app::result`.
- Elimina el parámetro no utilizado de `enabled` y la variable local `title` no utilizada.
- Actualiza la versión del proyecto; no cambia el comportamiento ni el flujo del instalador.

# v0.6.58 — Corrección de compilación del panel de dispositivos

- Se unifican los operandos de `std::max` a `int` al calcular la anchura del estado, convirtiendo explícitamente `SIZE::cx` (LONG) para resolver C2672 y la inicialización derivada C2737 en MSVC.
- Se conserva el cálculo de anchura mínima y el diseño del estado; no se cambia el modelo ni la presentación de filas.
- Pendiente: compilación MSVC x64 y validación funcional del inventario de dispositivos.

# v0.6.55 — Inventario de dispositivos ampliado

- Se añaden categorías PnP para impresoras/escáneres, cámaras/webcams y teclados/ratones.
- El panel de Dispositivos conectados usa una cabecera compacta de una sola fila, con el contador alineado a la derecha y sin divisor bajo la cabecera.
- Se incorporan separadores sutiles entre filas y el estado «Conectado» en verde.
- La detección reutiliza el proveedor PnP y Device Core; evita duplicar nodos HID Bluetooth ya representados por el proveedor Bluetooth.
- Pendiente: compilación MSVC y validación con periféricos reales.

# v0.6.54 — Paneles con desplazamiento

- Dispositivos conectados: lista agrupada con iconos, sin columnas, con detalles al pasar el ratón.
- Red cableada con velocidad de enlace; unidades con nombre y espacio libre.
- Dispositivos, Bluetooth y Wi-Fi se desplazan a partir de cierto alto y muestran más elementos.
- Bluetooth: icono ↻ en la cabecera para buscar.
- Pendiente: compilación MSVC y validación en el equipo.

# v0.6.53 — Controles

- Icono de batería a 32 px con nivel, color (ámbar ≤30 %, rojo ≤15 %) y rayo al cargar; icono de USB-C, enchufe o batería según la fuente.
- Clic derecho en Wi-Fi o Bluetooth para encender o apagar; al pasar el ratón se ve la red o el dispositivo conectado.
- Icono propio para la salida de audio y sin guiones sueltos en vatios y tiempo.
- Pendiente: compilación MSVC y validación en el equipo.

# v0.6.52 — Perfil por energía al arrancar

- El perfil de cargador o de batería / USB-C PD se aplica también al iniciar, no solo al conectar o desconectar.
- Pendiente: compilación MSVC y validación tras reiniciar el equipo.

# v0.6.51 — Detalles de Perfiles

- Eco automático indica batería / USB-C PD, iconos de GDIEngine en cada fila y espaciado vertical uniforme.
- Pendiente: compilación MSVC y validación visual en el equipo.

# v0.6.50 — Perfiles

- Ciclo bajo cada mosaico, perfil al conectar cargador o usar batería y Eco automático con deslizador (mínimo 30 %).
- Silencioso habilitado en batería y USB-C PD (pendiente de validar en el equipo).
- Pendiente: compilación MSVC.

# v0.6.49 — Lista Wi-Fi agrupada

- Grupos Conectada, Guardadas y Otras redes, una línea por red; detalles al pasar el ratón.
- "Ver más" (hasta 12 redes) en lugar de cortar en 6.
- Icono ↻ junto al encabezado en vez del botón "Buscar redes", desactivado mientras busca.
- La lista se actualiza cuando Windows avisa del fin de la búsqueda o de un cambio de conexión, y se informa si algo falla.
- Pendiente: compilación MSVC y validación en el equipo.

# v0.6.48 — Ajustes térmicos y Wi-Fi en paneles flotantes

- Térmico: una sola fila (Iniciar, perfil, AUTO CPU/GPU, canal, vista y tuerca); la gráfica ya no se mueve.
- La tuerca abre debajo un panel con Perfil, Intervalo de bajada, Retardo de subida, Histéresis térmica, Paso de velocidad y Guardar.
- Wi-Fi: se abre hacia abajo como Bluetooth, ajusta ancho y alto, encabezado centrado e iconos de GDIEngine.
- Pendiente: compilación MSVC y validación visual en el equipo.

# v0.6.47 — Iluminación

- Efectos como botones con iconos de GDIEngine, teclado animado y colores visibles en la vista previa.
- Colores rápidos, "Mismo color en todas" y selección de zona con un clic en el teclado.
- Pendiente: compilación MSVC y validación en el equipo.

# v0.6.46 — Filtro de picos térmico

- Nuevo "Filtro de picos" por perfil (0 a 30 s, 3 s por defecto): el ventilador solo sube si el calor se sostiene. Desde 90 °C sube al instante.
- Histéresis hasta 10 °C.
- Nombres: Periodo, Filtro de picos, Histéresis y Resolución, en una sola fila.
- Iniciar/Detener pasa a la fila principal como botón de icono.
- Corrección: una lectura de temperatura perdida ya no suelta los ventiladores; se toleran 3 antes de pasar a AUTO.
- Versiones anteriores no leen los perfiles térmicos guardados con esta.
- Pendiente: compilación MSVC y validación en el equipo.

# v0.6.45 — Micrófono como en 0.6.38

- Se revierten los cambios de 0.6.40 y 0.6.41: el botón vuelve a silenciar solo el micrófono predeterminado.
- Pendiente: compilación MSVC y validación en el equipo.

# v0.6.44 — Datos de red en el panel Wi-Fi

- La IP y las velocidades de recepción y transmisión pasan de Dispositivos conectados al panel Wi-Fi.
- La lista de dispositivos ocupa el espacio liberado.
- Pendiente: compilación MSVC y validación en el equipo.

# v0.6.43 — Panel Wi-Fi

- El icono Wi-Fi abre un panel con interruptor y hasta seis redes: seguridad, banda, canal, frecuencia, dBm y generación.
- Conecta redes guardadas y desconecta; las nuevas se abren en el selector de Windows.
- Pendiente: compilación MSVC y validación en el equipo.

# v0.6.42 — Clave Bluetooth

- Corrección: el panel permite escribir la clave cuando el dispositivo la pide al emparejar.
- Pendiente: compilación MSVC y validación en el equipo.

# v0.6.41 — Aviso de micrófono

- Corrección: el botón de micrófono vuelve a seguir el estado del predeterminado, para poder alternar aunque otro falle.
- El aviso indica qué micrófono no aceptó el cambio.
- Pendiente: compilación MSVC y validación en el equipo.

# v0.6.40 — Silenciar todos los micrófonos

- Corrección: el botón de micrófono silencia o activa todos los micrófonos activos, no solo el predeterminado.
- Un micrófono que se conecta mientras está silenciado también se silencia (lo hace el residente).
- El icono indica "silenciado" solo cuando todos lo están.
- Pendiente: compilación MSVC y validación en el equipo.

# v0.6.39 — Panel Bluetooth desde el icono

- El icono Bluetooth de la tarjeta de batería abre el panel, que se despliega hacia abajo.
- Interruptor de encendido y apagado en el cabecero del panel; sustituye a "Activar Bluetooth".
- Se quita el botón Bluetooth inferior; Rendimiento y Dispositivos conectados ocupan su espacio.
- Pendiente: compilación MSVC y validación en el equipo.

# v0.6.38 — Interruptor Bluetooth compartido

- La ventana Bluetooth reutiliza el control de radio de Controles en lugar de tener uno propio.
- Pendiente: compilación MSVC y validación en el equipo.

# v0.6.37 — Estado de Bluetooth

- El botón de conexión se marca en azul cuando está conectado, como en Controles.
- Con Bluetooth desactivado se muestra un aviso y el botón "Activar Bluetooth".
- Pendiente: compilación MSVC y validación en el equipo.

# v0.6.36 — Avisos de Bluetooth

- Corrección: "Conectando…" y "Desconectando…" se quitan al terminar o tras un tiempo de espera.
- Pendiente: compilación MSVC y validación en el equipo.

# v0.6.35 — Botones de Bluetooth

- Conectar, Desconectar y Desemparejar (con confirmación) como iconos con texto emergente.
- El estado de búsqueda muestra solo "Buscando…".
- Pendiente: compilación MSVC y validación en el equipo.

# v0.6.34 — Bluetooth y Rendimiento

- Bluetooth: botón Desconectar, batería como icono, ancho autoajustable y título con icono.
- Rendimiento: título centrado y cuatro procesos por lista.
- Pendiente: compilación MSVC y validación en el equipo.

# v0.6.33 — Energía CPU

- Al abrir se respeta el perfil guardado si coincide con el plan; si ninguno coincide, se muestra "Plan actual".
- Las ediciones sin aplicar se conservan al cambiar de pestaña o minimizar, marcadas "sin aplicar".
- Error con la celda y el motivo, marcado en rojo.
- Botón "Copiar de perfil" y columna de la fuente en uso resaltada.
- "Eficiente garantizado" pasa a "Eficiente agresivo garantizado".
- Los valores dinámicos y la escritura del plan no cambian.
- Pendiente: compilación MSVC y validación en el equipo.

# v0.6.32 — Overclock GPU en Turbo

- Perfiles: switch bajo Eco automático, apagado por defecto y guardado en `settings.ini` (`turbo_oc`).
- En Turbo aplica +100 MHz de núcleo y +200 MHz de memoria (NVML) y confirma por lectura, con hasta 3 intentos.
- Se quita al salir de Turbo, apagar el switch, detener el proceso residente o cerrar sesión.
- Si falla, el aviso sale en el encabezado de la ventana abierta.
- Sin OC puesto y con el switch apagado no se usa NVML. El proceso residente es el único que lo usa.
- Pendiente: compilación MSVC y validación en el equipo.

# v0.6.31 — Ventana Bluetooth

- Iconos por tipo de dispositivo y en los botones; altura autoajustable.
- Botón Conectar para dispositivos emparejados (audio clásico y Bluetooth LE).
- El apartado pasa a llamarse Bluetooth y Rendimiento vuelve a quedar centrado.

# v0.6.30 — Batería Bluetooth

- Controles: ventana flotante con la batería (en barras) de los dispositivos emparejados, búsqueda y emparejamiento.
- Corrección: Bluetooth se compila con C++20 (error de enlace LNK2038) y se eliminan dos advertencias C4100.
- Pendiente: compilación MSVC y validación en el equipo.

# v0.6.29 — Módulos de RAM y espacio libre por disco

- Sistema: marca y número de parte de cada módulo de RAM; si no caben en una fila pasan a la siguiente.
- Sistema: el espacio libre suma las particiones con letra de cada disco.
- Pendiente: compilación MSVC y validación en el equipo.

# v0.6.28 — Procesos en dos columnas

- Rendimiento: tres procesos con más CPU y tres con más RAM, lado a lado; la RAM aparece al instante.
- Ventana flotante ajustada en altura para quitar el espacio sobrante inferior.
- Pendiente: compilación MSVC y validación en el equipo.

# v0.6.27 — Rendimiento en ventana flotante

- Rendimiento se abre hacia arriba como Dispositivos: CPU y GPU, núcleos, memoria compartida, uso por tipo de GPU, procesos, red, disco y tiempo encendido.
- Solo lee con la ventana abierta; se cierra al perder el primer plano. Sin ventiladores.
- Pendiente: compilación MSVC y validación en el equipo.

# v0.6.26 — Sistema en recuadros

- Procesador arriba; debajo Equipo y Memoria y almacenamiento; luego Gráficos y Pantalla, con iconos de GDIEngine y emblema Predator.
- Nuevos datos, leídos una sola vez: ranuras de RAM, discos y espacio libre, fecha de BIOS, número de serie, VRAM y controlador de GPU, panel y HDR.
- Pendiente: compilación MSVC y validación en el equipo.

# v0.6.25 — Recuadro de sistema simple

- Sistema: la ficha se dibuja en la aplicación (`hardware_card.hpp`) como un recuadro simple, sin flecha ni parche sobre ella.
- Pendiente: compilación MSVC y validación en el equipo.

# v0.6.24 — Ficha de hardware fija

- Sistema: la información del equipo es un recuadro siempre visible, sin flecha, clic ni foco de teclado.
- Pendiente: compilación MSVC y validación en el equipo.

# v0.6.23 — Una consulta al EC, recuperación del touchpad y Sistema

- Al enchufar, perfil automático y OSD comparten una sola consulta de fuente al EC (1,2 s). En batería no se consulta: basta Windows.
- Fn+F10 en "activado" reactiva el touchpad si Windows lo tenía desactivado.
- Sistema: la ficha de hardware empieza plegada; si CPUID no informa la máxima, muestra la frecuencia base de Windows.
- Pendiente: compilación MSVC y validación en el equipo.

# v0.6.22 — OSD de cargador, touchpad e instalador centrado

- OSD de batería al conectar/desconectar: porcentaje y tipo (Cargador CA, USB-C PD, En batería) con marco, iconos y métricas OSD de GDIEngine. El OSD del perfil automático aparece después.
- Controles: el botón de touchpad activa/desactiva con el atajo de Windows (Ctrl+Win+F24) y confirma el resultado; para desactivar exige un mouse externo, consultado solo al hacer clic.
- Instalador centrado en el monitor donde está el cursor.
- Pendiente: compilación MSVC y validación en el equipo.

# v0.6.21 — main.cpp modular

- La interfaz se separa en apps/PredatorSettings/app/: ventana, navegación, iluminación, refrigeración, preferencias, restauración y utilidades.
- app/app.hpp contiene el estado compartido y las declaraciones. main.cpp solo elige el modo de ejecución.
- Sin cambios de lógica. Compilación MSVC pendiente.

# v0.6.20 — Unified WMI Core

- Una sola infraestructura y API WMI (`predator/wmi.hpp`); protocolo Acer separado en `predator/acer.hpp`.
- Carriles independientes con conexiones y metadatos reutilizados; brillo y eventos sobre el Core.
- Ningún módulo consumidor usa interfaces WMI; eliminado `src/wmi.cpp`. Véase `docs/UNIFIED_WMI_CORE.md`.
- Compilación nativa MSVC y validación en hardware pendientes.

# v0.6.19 — El tema lo decide Windows

- settings.ini ya no guarda ni lee Dark=. Los archivos antiguos siguen cargando.
- Si no se puede leer el tema de Windows, se usa el claro.
- Compilación nativa y pruebas pendientes.

# v0.6.18 — Sliders y menú de la bandeja

- Brillo y Volumen se pintan sobre el color de su tarjeta, sin rectángulo de fondo.
- Menú de la bandeja más estrecho, anclado al icono y fuera de la barra de tareas.
- Requiere GDIEngine 0.9.24.
- Compilación nativa MSVC pendiente.

# v0.6.17 — Tema de Windows

- El botón de tema cambia Windows (aplicaciones y sistema) y PredatorNative a la vez.
- La aplicación sigue el tema de Windows al iniciar y al cambiarlo desde Configuración.
- Pendiente de validación en Windows.

# v0.6.16 — Formato del código

- Formato del código C++ con clang-format (.clang-format). Sin cambios de lógica.
- La comprobación de GDIEngine en CMake acepta saltos de línea en la lista de iconos.
- Compilación nativa MSVC pendiente.

# v0.6.15 — Sonido espacial por dispositivo

- Eliminado el identificador Realtek fijo; evaluar cada salida por sus proveedores licenciados y estado.
- Conservadas las huellas SHA-256, el destino capturado, la validación de estado y la restauración ante fallo.
- Pruebas de identidad y capacidades; Bluetooth/USB pendientes de validación real. GDIEngine, WNF, suspensión e interfaz intactos.

# v0.6.14 — Ahorro de energía nativo

- Escritura WNF probada por el usuario en build 26300.10253 con CA conectada. Estado visual confirmado desde EnergySaverState, icono verde activo. Sin avisos de éxito. Notificación y verificación diferida única, sin polling adicional.
- GDIEngine, suspensión, luz nocturna, audio y perfiles intactos.

# v0.6.13 — Reloj y accesos rápidos (validación pendiente)

- Reloj HH:mm en el encabezado, solo durante la GUI visible.
- Luz nocturna: lectura y cambio CloudStore privado con comprobación estricta del esquema; pendiente validación visual en Windows.
- Ahorro de energía: indicador oficial por eventos, escritura todavía no implementada.
- GDIEngine 0.9.19, sin cambios en suspensión ni audio.

# v0.6.12 — Integración GDIEngine 0.9.18

- Celdas CPU bloqueadas y leyendas con la paleta semántica del motor.
- Mezclador: filas compuestas, geometría, iconos HICON RAII, actualización idempotente y reconciliación visual por identidad de GDIEngine. El control COM y la política de recuperación permanecen en la aplicación.
- Controles: interfaces tipadas, paneles y setters del motor. Indicador PCM conserva ubicación, formato y fondo.
- Créditos: popup genérico del motor con los textos y emblema de PredatorNative.
- Se conserva `main` de GDIEngine; requiere las APIs introducidas en 0.9.18. No se modifica suspensión S0ix ni escritura espacial.
- Véase `docs/MIGRACION_v0.6.12.md`.

# v0.6.11 — Formato PCM y continuidad del mezclador

- Controles: indicador de canales, bits válidos, tasa PCM nominal y frecuencia de muestreo sobre el volumen. Lectura de PKEY_AudioEngine_DeviceFormat, actualización por eventos del endpoint y al regresar de Audio avanzado. Sin alterar el tamaño del panel principal.
- Audio avanzado: elimina avisos de éxito, aplicación y experimental; reduce 22 px la altura reservada al estado. Los fallos de una solicitud se muestran mediante diálogo GDIEngine. La protección de ABI, licencia y verificación sigue intacta.
- Mezclador: reabre el administrador tras el cambio espacial o desconexión de formato, preserva filas e iconos durante la recuperación acotada y reconcilia identificadores de sesión con valores reales. Las filas transitorias no admiten escrituras; una única reconciliación diferida de 3 s complementa las notificaciones, sin polling continuo.
- Suspensión S0ix intacta (validada por el usuario en v0.6.10); GDIEngine intacto. 16/16 pruebas portables con v0.9.17 local. Compilación MSVC y validación de UI/COM en Windows pendientes.
- Véase `docs/CORRECCIONES_v0.6.11.md`.

# v0.6.10 — Espera moderna y transiciones de sonido espacial

- Suspender: consulta capacidades de energía mediante GetPwrCapabilities. Para AoAc (S0) solicita apagado de pantalla con WM_SYSCOMMAND / SC_MONITORPOWER; Windows decide la entrada efectiva en Modern Standby. No se sustituye por hibernación ni se cambia BIOS/registro. S3 conserva SetSuspendState y el privilegio temporal.
- Audio espacial: permite OFF → proveedor licenciado, proveedor → proveedor y proveedor → OFF en el endpoint y ABI ya identificados. Construye cada solicitud desde una lectura fresca; no depende de una captura guardada al abrir el popup. Mantiene verificación y restauración ante fallo. Nuevas transiciones experimentales.
- GDIEngine intacto; 15/15 pruebas portables. Compilación MSVC y pruebas reales S0/DTS pendientes.

# v0.6.9 — Suspensión, valores bloqueados de CPU y sonido espacial experimental

- Controles: Suspender usa el mismo privilegio temporal `SeShutdownPrivilege` de Apagar y Reiniciar; diagnóstico Win32 y restauración del estado del token.
- Energía CPU: valores dinámicos bloqueados en ámbar y valores de perfiles predefinidos en azul; valores editables conservan los controles originales. Celdas y leyenda compuestas con GDIEngine, con adaptación a temas y alto contraste. No cambia la política energética.
- Audio avanzado: selector de GDIEngine en lugar del enlace a Configuración; formatos enumerados por endpoint, filtrados por licencia y visibilidad. Worker por eventos, comprobación SHA-256 y ruta de escritura privada restringida al escenario probado. Lectura posterior y restauración ante fallo; no se amplía la escritura a DTS Headphone:X, otros endpoints o activación desde OFF sin estado original capturado.
- GDIEngine desde `main`, sin modificar el motor ni añadir DLL propias. 15/15 pruebas portables con el ZIP local v0.9.17. Pendiente compilación MSVC y pruebas en Windows.
- Véase `docs/CORRECCIONES_v0.6.9.md`.

# v0.6.8 — Correcciones de Sistema y Térmico con GDIEngine v0.9.17

- Sistema: elimina colisión ID 170 entre tarjeta de hardware y restauración; tarjeta usa 171. IDs compartidos con comprobación de unicidad en compilación y prueba portable. Permite reintentar registro de clase tras fallo de creación y registra el ID fallido.
- Térmico: leyenda CPU/GPU/Sistema, fondo consistente entre modos, ayuda compacta. El motor comparte geometría, trazo y antialias. Sin cambios en WMI, perfiles, AUTO, interpolación o seguridad térmica.
- Validación visual y funcionamiento de hardware pendientes en Windows.

# v0.6.7 — Consolidación gráfica con GDIEngine v0.9.16

- Migración de creación, pintura y etiquetas de controles; dark_ui conserva selección de tema y configuración.
- Editor térmico de GDIEngine e historial en el mismo HWND; validación de perfiles y hardware conservadas.
- Tarjeta de inventario y tile Controles en el motor, métricas y paletas compartidas; composición y datos de hardware permanecen en la aplicación.
- Pintura de paneles y owner-draw mediante DIB reutilizable. Pendiente validación nativa MSVC y medición real.

# v0.6.6 — Botones y diálogos de GDIEngine v0.9.15
- Puntos 1 y 2: 13 botones de Sistema, Energía CPU y Térmico creados mediante create_action_button; presentación y estados gestionados por GDIEngine. Retirar action_proc, ActionIcon y el adaptador local de iconos.
- Batería y Preferencias: cheurones vectoriales ExtraChevronUp/Down, sincronizados con el estado expandido.
- Confirmación de restauración y error del instalador mediante GDIDialog; error autónomo sin HWND propietario. Mantener iconos de identidad de las aplicaciones de audio.
- Mantener posiciones, tamaños, IDs, lógica funcional y enlace estático desde main; GDI + SSE2 + DIBSection reutilizable + BitBlt en el motor. Publicar GDIEngine v0.9.15 primero. Validación MSVC y visual pendiente.

# v0.6.5 — Iconografía centralizada en GDIEngine v0.8.47
- Sustituir geometrías locales de Wi-Fi, Bluetooth, volumen y reproducción por iconos del motor. Usar Taskbar/TaskbarHide en lugar de Eye/EyeOff.
- Sin cambios en lógica de radio, audio, brillo, barra de tareas o distribución.
- Requiere publicar primero GDIEngine v0.8.47 en main (o usar FETCHCONTENT_SOURCE_DIR_GDIENGINE local). Validación MSVC pendiente.

# v0.6.4 — Ocultación automática de la barra de tareas
- Controles: botón entre micrófono y alimentación; estado e iconos Eye/EyeOff de GDIEngine. Mantener seis botones de 42 px y ajustar únicamente el ancho de las etiquetas de batería.
- Usar SHAppBarMessage con ABM_GETSTATE/ABM_SETSTATE; consultar al abrir Controles y al pulsar, verificar una vez el cambio solicitado. Sin temporizador nuevo, cambios de registro ni reinicio de Explorer.
- Reutilizar Glyph::Power en el botón y el menú de energía. Mantener intacta la gestión del brillo de v0.6.3 y GDIEngine.
- Compilación MSVC y validación en Windows pendientes.

# v0.6.3 — Brillo sin relecturas y menú de energía
- Controles: descubrir el monitor activo y sus niveles al abrir el panel; escribir con la ruta WMI ya obtenida, sin consultar CurrentBrightness en cada movimiento.
- Una sola escritura en vuelo y cola del último valor distinto; TB_ENDTRACK no repite el valor. Se conserva la separación de 50 ms y el paso del slider de 1 %.
- Sin relectura de verificación, aviso de cabecera, reintento automático ni sondeo de brillo. Los fallos quedan en OutputDebugString; la interfaz conserva el valor solicitado si falla la escritura.
- Sincronización externa mediante el valor del evento WMI; notificación de energía como alternativa exclusiva si falla la suscripción. Ignorar eventos durante el arrastre, escrituras pendientes y durante 250 ms después de completarlas para evitar retrocesos.
- Menú de energía: luna, apagado y reinicio, con los pintores existentes de GDIEngine. Sin cambios en las acciones de energía ni en el motor.
- Validación física de brillo, eventos y aspecto del menú y compilación MSVC pendientes.

# v0.6.2 — Ajustes visuales, inventario y red
- Refrigeración: reducir regiones de etiquetas para no invadir contornos; alinear la barra térmica y utilizar el área cliente real para las cinco vistas de gráficas.
- Controles: acotar etiqueta de estado de batería para que no invada Wi-Fi.
- Dispositivos: retirar Copiar puerto COM; mostrar IPv4 y velocidades negociadas RX/TX; eventos de interfaz y dirección; iconos del motor y detección inicial de routers USB4 externos.
- Sistema: ficha desplegable de hardware obtenida bajo demanda; topología y suma de cachés L1/L2/L3, memoria, pantalla, BIOS y Windows.
- Créditos: emblema original 64 px monocromático (negro sobre blanco / blanco sobre negro).
- Distribución final: origen común de contenido 6 px bajo la navegación; revisar separaciones de los seis apartados sin alterar el encabezado.
- Enlace estático al repositorio GDIEngine main, sin fuentes duplicadas.
- 14/14 pruebas portátiles PredatorNative y 28/28 GDIEngine; validación MSVC, visual y física pendiente. Véase [informe](docs/INTEGRATION_0.6.2.md).

# v0.6.1 — Corrección de compilación MSVC
- Declaraciones de IP Helper: Winsock2 y WS2TCPIP antes de IPHLPAPI; conservar notificaciones de red sin sondeo.
- Renombrar el miembro de fuente de créditos para evitar la macro RPC `small` del SDK de Windows.
- Eliminar advertencias C4100 y C4458 de PredatorNative sin cambios de comportamiento.
- Mantener GDIEngine independiente, main mediante FetchContent y enlace estático. No modificar GDIEngine.
- Pendiente: nueva compilación MSVC en GitHub Actions.

# v0.6.0 — Candidata de integración
- Motor GDIEngine v0.8.45 validado; enlace estático mediante FetchContent desde la rama main del repositorio independiente, con opción de copia local.
- Compactación de Refrigeración, Energía CPU y Sistema; reloj común.
- Brillo fijo 1 %, menú de energía, paneles avanzados de audio y dispositivos.
- Seis valores de energía de solo lectura y calibración con diez confirmaciones.
- 14/14 pruebas portátiles PredatorNative y 28/28 GDIEngine. Compilación y aceptación Win32 pendientes.
- Límites y pruebas pendientes: [informe de integración](docs/INTEGRATION_0.6.0.md).

# v0.5.99 — Ajustes de depuración visual y brillo
- Térmico: misma área de cuadrícula al alternar curvas e historial, manteniendo renderizadores y escalas propios.
- Refrigeración: reutiliza `RgbLabelSpeed` para Máximo, 20 px; no modifica el catálogo del motor.
- Controles: brillo físico durante arrastre con una solicitud WMI en vuelo, cola de último valor y separación mínima de 50 ms entre inicios programados; conserva confirmación final.
- Separación vertical lógica de 6 px entre filas y grupos en los seis apartados; conserva geometría de cabecera/navegación y anchura de 618 px.
- Botón Rendimiento sin sufijos. Paleta y slider corregidos por GDIEngine v0.8.44, sin incorporar una segunda copia del motor.
- 14 pruebas portables verificadas con copia local del motor. Compilación MSVC y validación visual/física pendientes.

# v0.5.98 — Integración de ajustes para depuración

- GDIEngine desde main.
- Frecuencia fija y DRR en un desplegable asíncrono.
- Brillo WMI independiente, eventos y diagnóstico.
- Radios con estados visuales y verificación.
- Refrigeración, barra térmica y avisos contextuales.
- Véase docs/INTEGRATION_0.5.98.md para alcance y validación pendiente.

# v0.5.97 — Primera integración (validación Windows pendiente)

- GDIEngine v0.8.43 fijado por etiqueta.
- Touchpad indicador; retirada de inyección de teclas y rechazo IPC de escritura.
- Temperatura CPU/GPU Acer WMI; retirada de consultas WDDM de temperatura.
- Brillo: Timeout VT_I4 y habilitación tras lectura válida.
- Frecuencias: consulta inicial diferida; lectura DRR sin SDC_VALIDATE. Selector único y trabajo asíncrono pendientes.
- 14/14 pruebas portables; no compilado en MSVC.

# v0.5.96 — Recuperar el fondo blanco

- Recuperar el lienzo blanco original en el tema claro de PredatorNative utilizando la paleta de GDIEngine y su fondo de contenedor existente.
- Cabecera y esquinas de botones coherentes con el cliente mediante GDIEngine v0.8.41 desde main.
- No alterar el tema oscuro, el instalador, controles, residentes o la telemetría. Sin archivos eliminados.
- 14/14 pruebas portables existentes; comprobación Windows y aspecto visual pendientes.

# v0.5.95 — Corrección de compilación MSVC

- Corregir C2196 en thermal_panel: conservar una sola rama WM_ERASEBKGND.
- Centralizar los mensajes IPC de Hotkeys y Controles, conservar los IDs históricos de Hotkeys y asignar IDs exclusivos a los nuevos mensajes de touchpad/micrófono. Añadir verificación constexpr y prueba portable de unicidad.
- Corregir C4459 en settings_model: renombrar parámetros locales sin cambiar el cálculo.
- Sin cambios de funcionalidad ni modificación de GDIEngine main. Actualizar residente y GUI juntos (mismo ejecutable).
- 14/14 pruebas portables; compilación MSVC y validación del dispositivo pendientes.

# v0.5.94 — Cuatro pendientes aprobados

- Controles: distribución aprobada de batería, cuatro botones, pantalla/audio y rendimiento plegable. Se preservan iconos existentes y controles de GDIEngine; audio usa los pintores originales de EliteHotKeys con GlyphCanvas de GDIEngine.
- Micrófono: centralizar escritura Core Audio eCapture/eConsole en el módulo existente, con relectura; conservar monitor y OSD del residente.
- Touchpad: conservar detección física APGe/Fn. Petición IPC explícita al residente, conmutación Windows Precision Touchpad y verificación temporal. Sin escritura de registro ni monitor adicional; un bloqueo físico independiente se informa en lugar de simular desbloqueo.
- GPU: recuperar identificación DXGI/LUID y agrupación histórica por motor de v0.4.2, usando PDH directamente; temperatura WDDM con respaldo WMI solo si falla la consulta. CPU y RAM mantienen métodos Win32 existentes; temperatura Acer CPU/sistema agrupada.
- Sin NVML ni estimaciones de vatios CPU/GPU. Mantener potencia real de batería; vRAM dedicada sobre capacidad DXGI. Telemetría de rendimiento solo cuando el panel visible está expandido.
- Frecuencia dinámica: icono junto a la frecuencia, validación de Windows antes de aplicar y relectura; no cambiar resolución/topología ni mostrar soporte inexistente.
- GDIEngine FetchContent main conservado. 14/14 suites portables ejecutadas; compilación Windows y pruebas físicas (touchpad, DRR, WDDM, apariencia) pendientes. Sin archivos suprimidos.

# v0.5.93 — Controles y consolidación GDIEngine

- Navegación Controles, Perfiles, Refrigeración, Iluminación, Energía CPU, Sistema; Térmico queda dentro de Refrigeración. Última pestaña únicamente en RAM del residente.
- Cabecera unificada con tema y créditos, avisos con iconos semánticos, texto general 12 px regular; eliminación de créditos duplicados de Sistema.
- RGB: actualizar color inicial del panel izquierdo sin destruir el HWND al cambiar de zona.
- Switches de 40 × 20 y paneles compactos; mayor altura útil de gráficos.
- Perfiles: referencias PD iguales a las conocidas en batería; no se estiman datos GPU faltantes.
- Controles: batería, radios, touchpad (estado existente + acceso a configuración), micrófono (monitor residente), brillo, proyección, frecuencia y entradas/salidas de audio; rendimiento bajo demanda, GPU opcional NVML.
- Instalador: operación de instalar/actualizar y desinstalar, registro seleccionable, barra y cabecera GDIEngine; preservación de preferencias y flujo protegido.
- Pruebas portables: 13/13; MSVC y validación de hardware pendientes.

# v0.5.92 — Migración a GDIEngine (base funcional v0.5.85)

- Enlace estático mediante FetchContent desde `https://github.com/spectrum95654/GDIEngine.git`, rama `main`; referencia de API v0.8.38. Solo módulos necesarios, Studio y tests del motor deshabilitados.
- Cabecera de una fila, marco y cierre GDIEngine; seis tarjetas de navegación, tipografía regular de 12 px, pestañas, botones con iconos, menús, desplegables, sliders, campos, interruptores, casillas, selector de colores, previews RGB, tarjeta de perfil activo, histórico y curva térmica renderizados por el motor.
- Reutilización del selector lateral del motor y de sus OSD de iconos originales, texto 14 y tema de Windows.
- El almacenamiento se inicia en `%LOCALAPPDATA%\GDIEngineApps\PredatorNative\settings.ini`, sin importar la antigua ubicación.
- Matriz CPU conserva edición permanente de los 26 parámetros y los controles GDIEngine por celda (no sustituida por el DataGrid de edición temporal); no se cambia el significado de los valores.
- Sin modificaciones en src/ ni include/predator/ (protocolos y hardware); se conserva GUI y Hotkeys en un único EXE, cierre automático y excepciones de Refrigeración, controles térmicos y restauración RGB.
- Se ejecutaron 13 pruebas portables en Linux con g++ y las cabeceras de la versión local aprobada del motor. Build nativo AMD64 e inspección PE/importaciones se ejecutarán en el workflow de Windows, en paralelo con las pruebas portables. Pendientes confirmar la rama remota efectiva, la compilación MSVC y validar la GUI en Windows/hardware.

# Historial de cambios

## Sin publicar (sobre 0.6.28)

- Reorganización de carpetas: `src/`, `include/predator/` y `apps/PredatorSettings/` agrupados por función.
- Rutas de `#include`, CMake y documentación actualizadas. Sin cambios de lógica.
- `app/` se ordena en `lighting/` y `window/`; CMake agrupa las fuentes por objetivo.
- El procedimiento de la ventana principal se divide en manejadores por tema (`app/messages/`).
- Los módulos de audio, radio, Windows, runtime, batería y teclado tienen subcarpeta propia.
- Radio, audio, acciones de Windows, runtime, batería, teclado, micrófono y WMI se dividen por tarea.
- Cada componente queda en su propia subcarpeta y se elimina `Panel::selected()`, que no se usaba.
- Los seis archivos más largos se separan en módulos `.hpp`/`.cpp` con compilación propia.
- El resto de cabeceras de `apps/` con código también se separa en `.hpp`/`.cpp`; la lógica portable forma `predator_models`.

## v0.5.85

- Primera lectura de Refrigeración diferida hasta que la GUI sea visible, incluso al recuperar el último apartado desde Hotkeys. Consolidación de notificaciones de visibilidad y foco.
- Menú de reloj nativo, compartido entre los cuatro modos; ocho rangos hasta una hora, hasta diez divisiones temporales, agrupación por píxel preservando extremos y discontinuidades.
- Preferencia persistente de cierre al perder foco exclusivamente en Refrigeración, desactivada por defecto. La navegación sigue siendo no persistente.
- Botón de cierre D mediante GDI con respuesta al cursor por eventos, sin temporizadores adicionales.
- Retiradas funciones ComboBox del historial, wrapper de intervalo de monitor y actualización inicial RGB duplicada. 13/13 suites CTest portátiles aprobadas; compilación Windows pendiente.

## v0.5.84

- Brillo del botón de perfiles habilitado en los cuatro efectos existentes, sin modificar el protocolo HID.
- Último apartado principal conservado en memoria del residente y recuperado al abrir la interfaz.
- Historial circular de temperaturas compartido, en RAM, sin nuevas lecturas del EC; cuatro modos con iconos, altura constante y alternancia Curvas/Historial en Térmico.
- Iluminación con altura constante y vista previa adaptable; emblema original PredatorNative para la tapa.
- Limpieza de etiquetas, estado y redibujos redundantes; pruebas portátiles ampliadas.

## v0.5.83

- Fusionados Refrigeración y Térmico en cinco secciones principales; cuatro modos, ajustes desplegables y gráfica adaptable.
- Transición desde control térmico activo con parada y verificación de AUTO antes de aplicar otro modo.
- Iluminación B+A: iconos propios, representación esquemática y selección de zona.
- Eliminadas rutas sin uso: antiguo formato de posición de ventana, auxiliares de modelos y encabezado `include/predator/osd_events.hpp`; reducidas actualizaciones repetidas.
- 13/13 pruebas portátiles aprobadas; compilación MSVC y pruebas físicas pendientes.

## v0.5.82

- Se aplican los 13 puntos de interfaz aprobados: cliente 618 px, área útil 586 px, perfiles y refrigeración a ancho completo, gráfica térmica ampliada, controles RGB en paralelo y ciclo de perfiles fijo.
- Fuente Segoe UI compartida de 13 px; ayudas de 11 px; valores destacados de 22 px y batería destacada de 20 px. Iconos C (navegación), U (rendimiento) y H (teclas especiales), dibujados mediante geometría GDI reutilizable. Trayicon, temporización y posición del OSD sin cambios.
- Refrigeración personalizada: persistencia del último ajuste manual aceptado por WMI, velocidades y máscara de canales manuales, exportación/importación. AUTO/MAX no sobrescriben el ajuste personalizado; ambos canales AUTO equivalen a AUTO global y conservan la última máscara manual no vacía. No se restaura automáticamente al inicio ni al reanudar.
- Auditoría: retiradas rutinas antiguas de cuatro campos de CPU, estado de expansión del ciclo, clamping histórico de posición, formateadores de potencia reemplazados y ramas inalcanzables. Menos copias, repintados, escrituras INI de cierre y redimensionados repetidos. No se alteran los protocolos ni las salvaguardas térmicas.
- 13/13 suites portátiles CTest aprobadas; compilación MSVC, apariencia DPI y aceptación física pendientes. Véase `docs/AUDIT.md`.

## v0.5.81

- Confirmación única de perfil y MUX, esperas largas de comunicación de 100 ms; tiempos de restauración RGB conservados. RGB usa destinos y efectos conocidos sin consultar A1/A3 en cada escritura.
- A0 ON/OFF; confirmación únicamente del campo solicitado; brillo leído cada segundo con teclado visible. Eliminadas comprobaciones de cambios externos en RGB y ventiladores.
- Límite de batería y calibración sin umbrales energéticos propios; cuatro opciones USB. MUX conserva capacidades 7 y admite otros identificadores PCI NVIDIA operativos.
- Esquema INI global 2, migración y recuperación no destructiva, exportación/importación de preferencias. No se aplican ajustes del hardware al importar.
- Energía CPU: nueve perfiles, 26 parámetros CA/DC, dos personalizados, tabla compacta y API Windows; sin polling ni restauración automática. Sistema en dos columnas, ventana de 618 px, iconos GDI y tray intacto.
- Compilación portable y 13 pruebas CTest aprobadas; MSVC y aceptación física pendientes.

## v0.5.80

- Eliminadas las restricciones energéticas propias para RGB/A0/temporizador, restauración RGB, LCD Overdrive, MUX, POST, límite de batería y configuración USB. Retirada la función `require_ac50`.
- Política de perfiles única: Cargador CA = cinco perfiles sin mínimo de batería; Batería/USB-C PD = Eco y Equilibrado. Sin estado de alimentación desconocida; lecturas inválidas se tratan como errores de comunicación.
- Eco automático configurable (60 % inicial, 0 = desactivado), reevaluado por eventos de alimentación, inicio y reanudación en el residente existente. Sin polling nuevo ni nuevos procesos. Si un perfil no es admisible, se selecciona Eco bajo el umbral o Equilibrado en otro caso.
- Conservadas validaciones de protocolo, calibración, exclusión de transacciones y confirmación de cambios. Aceptación física y compilación MSVC pendientes.

## v0.5.79

- 93–95: gráfica con temperaturas actuales CPU/GPU/sistema, selección efectiva automática por telemetría sin cancelar la otra curva, sistema informativo.
- 96: switches AUTO independientes, persistencia por perfil compatible con la máscara anterior, cambios en vivo mediante IPC y sin sondeo de control con ambos AUTO.
- Aceptación física y compilación MSVC pendientes.

## v0.5.78

- 90: selección explícita de canales térmicos por perfil (CPU, GPU o ambos); sin cambio automático de máscara por telemetría, sin GET de temperatura ni SET de velocidad en canales no seleccionados. Se conserva AUTO temporal ante pérdida de una temperatura requerida.
- 91: retirar argumento interno sin llamadas `--stop-hotkeys` y función asociada; conservar IPC de parada usado por instalador.
- 92: añadir autoría al encabezado y separar el estado de la línea de versión/modelo.
- Validación física en Windows pendiente.

## v0.5.77

- 89: se elimina del trabajador térmico la transición a AUTO y la recuperación específicas de suspensión/hibernación; se conserva el ciclo ordinario y la gestión de fallos reales. No se modifica la restauración RGB ni el receptor de eventos general.
- Validación física en Windows pendiente.

## v0.5.76

- 83–84: icono cuadrado redondeado con fondo blanco, símbolo y borde negros; recurso 101 compartido, 13 resoluciones; encabezado de GUI a 24 unidades DPI.
- 85: sin límites 65/75 °C ni antigüedad 2 s, sin modo inicial AUTO ni dependencia obligatoria de Hotkeys; GPU sin telemetría en AUTO con curva CPU, reanudación del control tras suspensión, sin reintentos repetidos de AUTO. Se conserva recuperación única por fallo real, cierre de sesión o caída observada del trabajador; validación de curva, instancia única, exclusión UI y mutex general WMI existente.
- 86–87: retirar guarda 80 °C y sus lecturas de Refrigeración; no leer porcentajes tras SET ni reenviar sin cambios; una consulta de modo antes de cambiar un ajuste; conservar muestreo térmico de 1 s para subidas, intervalo elegido para descensos y respeto del firmware.
- 88: títulos Segoe UI Regular, sin seminegrita; tamaño y distribución conservados.
- Aceptación Windows/hardware, transición dinámica GPU y chasquidos pendientes.

## v0.5.75

- Sustitución del recurso ICO por el símbolo minimalista aprobado, negro sólido (#151515) y transparente, optimizado para la bandeja clara. 13 resoluciones de 16 a 256 px sin entradas duplicadas. Se conserva el SVG editable como fuente de diseño.
- Sin cambios funcionales, nuevas dependencias ni sondeo; mismo recurso 101 y carga de un HICON de bandeja. Se conservan las protecciones térmicas de v0.5.74.

## v0.5.74

- 73: switch ON habilitado para aceptación supervisada, instancia `--thermal` independiente, exclusión de Refrigeración y vigilancia de proceso en el residente existente. Inicio desde AUTO, guardas térmicas de 65/75 °C y de antigüedad, muestreo de seguridad de 1 s separado del intervalo de curva. Recuperación a AUTO independiente de alimentación, sin reactivación automática.
- 74: sin restricciones de CA/batería ni lecturas de perfil en refrigeración; AUTO disponible también con modo desconocido. Una conexión WMI por sesión térmica, escrituras solo ante cambios, GET de modo antes de SET modificado para respetar cambios externos, comprobación inicial/final, cuantización e histéresis. Sin GET periódico de modo/porcentaje ni rampas artificiales.
- 82: nuevo ICO original completo (17 entradas, 13 tamaños distintos), mismo recurso de ejecutable/instalador, un HICON de bandeja reutilizado al DPI de sistema.
- Se conservan 75–81, las guardas energéticas ajenas a refrigeración y el formato de preferencias. La aceptación en Windows y hardware permanece pendiente.

## v0.5.73

- 73 (parcial): adaptador `--thermal`, exclusión IPC, espera por eventos y solicitud de AUTO; el interruptor responde, pero rechaza activación física hasta validar EC y recuperación.
- 74: lectura de porcentajes solo en modos manuales; una conexión WMI por transacción explícita, sin lectura final duplicada en éxito; comprobaciones esenciales y guardas conservadas. En el adaptador térmico preparado, caché de SET y dos lecturas de temperaturas por muestra.
- 75: cuatro perfiles térmicos, rango 30–100 °C, resolución 1 °C/1 %, puntos móviles, alta/baja, muestreo, cuantización ascendente e histéresis de descenso. Conserva los slots 5–8 anteriores como archivo en el mismo INI. Sin PI/PID.
- 76: restauración global tres segundos tras desbloqueo; alternativa diez segundos tras reanudación sin bloqueo. Usa el mismo lote del interruptor general; un reintento independiente por destino si falla.
- 77–81: enfoque azul sin rectángulo negro punteado en navegación y perfiles, cinco iconos GDI rediseñados, cabecera Térmico con selector/Guardar/switch, cuatro ajustes en 2 × 2 y renombrado contextual, títulos seminegrita; se retira el texto redundante sin alterar la tarjeta azul.
- Pruebas portables GCC y Clang ASan/UBSan: 12/12 en ambos. Compilación MSVC, pruebas físicas y confirmación de chasquidos/estética pendientes.

## v0.5.72

- 66: inicio de GUI en Perfiles.
- 67: revisión de geometría de candados de Mayúsculas y Numérico, grosor común de iconos OSD; Equilibrado conservado.
- 68: se elimina la opción y operación de escritorio del instalador; no se eliminan accesos directos existentes.
- 69: una sola instancia de GUI, solicitud repetida cierra la ventana; no se inicia el residente desde la GUI. Se conserva el arranque por tarea e IPC existentes.
- 70: temperatura del sistema (`GetGamingSysInfo(0x0301)`) en Refrigeración; integrada en el ciclo de muestreo rotatorio existente.
- 71: bloqueo de la tecla Windows mediante WMI; estado compartido con Overdrive, decodificación separada y relectura al entrar en Sistema.
- 72: batería y alimentación con el resultado ya obtenido por Perfiles, sin A0 02/06 adicionales ni cambios de restricciones.
- 73 (parcial): editor GDI con ocho perfiles, nombres, curvas CPU/GPU e intervalo de 1–10 min por perfil, sección `[Thermal]` en el INI. Interbloqueo de navegación, adquisición y escrituras de Refrigeración mediante exclusividad IPC. Activación física deshabilitada: los comandos manuales conocidos no prueban regulación automática simultánea ni restauración segura ante fallo o suspensión. No se crea instancia térmica, ni se inicia muestreo o escritura desde el editor.
- Pruebas portables: 12/12; MSVC y hardware requieren comprobación.

## v0.5.71

- Margen de anclaje de 12 unidades lógicas y botón de cierre integrado de 36 × 30.
- Activación solicitada antes de iniciar la GUI desde Hotkeys; cierre también mediante `WM_ACTIVATEAPP`. El cierre libera la GUI tras drenar operaciones pendientes.
- Reutilización del selector RGB al cambiar de zona; invalidación limitada a los controles afectados.
- OSD sin texto visible, con iconos de 92 unidades; geometría de Eco, Silencioso, Rendimiento y Turbo recuperada de v0.5.69 y Equilibrado conservada.
- Corrección de espaciado de restauración y créditos, terminología y codificación de mensajes del instalador.
- Pruebas portables y revisión de coherencia del árbol; compilación MSVC y validación física pendientes.

## v0.5.70

- Panel superior anclado a la esquina inferior derecha; cierre por pérdida de activación y confirmaciones integradas.
- Selector de color lateral, créditos en Sistema y avisos en cabecera; retirada de importación/exportación.
- Restauración RGB independiente por destino con reintentos acotados; brillo del teclado mediante A0.
- Iconos vectoriales compartidos, navegación Perfiles y tipografía ampliada.
- Nombre unificado PredatorNative y revisión de la redacción técnica.
- Validación nativa y física pendiente.

## v0.5.69 — Segunda auditoría

- Documentación autocontenida: sin referencias a archivos de investigación ausentes ni rutas de respaldo retiradas.
- Restauración RGB: omite destinos ausentes de una respuesta A1 válida; las operaciones explícitas siguen siendo estrictas. Las capacidades A3 se comprueban antes de escribir.
- Retira funciones Raw Input y ramas de prueba históricas sin consumidores de producción; las pruebas del botón ejercitan la lógica real de ciclo. Las referencias de RAM quedan únicamente en documentación. CI ejecuta también las pruebas nativas de modelos y protocolos, y registra dependencias PE.
- Consulta el estado de los 52 puntos en `docs/AUDIT.md`. Compilación física y mediciones Windows pendientes.

## v0.5.68 — Refactorización

- Retira restricciones por modelo/BIOS, Información del equipo, diagnóstico obsoleto, scripts y respaldos históricos.
- Simplifica bibliotecas, preferencias, recursos, dependencias y CI. Esquema INI estricto, sin migración; RGB blanco estático al 50 %.
- Optimiza enumeración/selección HID y consultas WMI dentro de las transacciones, recuperación por eventos y coordinación de procesos.
- Mantiene las guardas de hardware, restauración RGB independiente de perfiles y arquitectura nativa AMD64.
- Consolida documentación y pruebas. Véase `docs/AUDIT.md` para el estado de verificación.

Las entradas anteriores son históricas; pueden mencionar rutas, opciones o mecanismos que ya no existen.

## v0.5.67

- Reanudación: elimina `--restore-aux` y reutiliza `--restore` de inicio de sesión para los tres dispositivos RGB. Espera única de 10 s, programación antes de reconectar las fuentes de Runtime, alternativa PBT_APMRESUMESUSPEND si falta la notificación automática. Eventos de alimentación para recuperación pendiente. Mantiene guardas y apagado general. Reintento global único tras 3 s en caso de error. Sin polling ni servicios nuevos.
- Guarda también los ajustes de teclado aplicados desde la GUI sin esperar al cierre. El brillo restaurado es el último guardado; cambios Fn con GUI cerrada no se persisten automáticamente. Validación MSVC y física pendiente.

## v0.5.66

- Reanudación: Hotkeys agenda una única recuperación de botón y tapa por A4 (3 s), mediante `--restore-aux`; no escribe teclado, Fn, perfil ni ventiladores. Se respeta apagado global, configuración ausente y guardas CA/50 %. En alimentación no apta espera un evento de alimentación; reintento temporal único para destinos fallidos.
- Preferencias RGB de botón/tapa y apagado general se guardan tras aplicación correcta, incluso con la GUI abierta; sin cambios de formato. Pruebas portables de selección de destinos y apagado. Validación MSVC y física pendiente.

## v0.5.65

- Corrección de compilación MSVC C2120 en `apps/PredatorSettings/main.cpp`: se elimina un `void` residual antes de `scroll_system`. Sin cambios funcionales respecto a v0.5.64.

## v0.5.64

- Refrigeración: se elimina el bloqueo histórico a Equilibrado en `set_fans` y `set_manual_fans`. Se verifica que el perfil no cambie durante cada operación; se mantienen las guardas existentes y la recuperación AUTO manual. Se muestran errores de escritura y relectura. Prueba física en Eco y Silencioso pendiente.
- Iluminación: etiqueta única Brillo (%) para los tres dispositivos, sin alterar la lectura automática A0 del teclado. Rendimiento: se retira la línea de límites medidos y se mantienen las referencias CPU/GPU.

## v0.5.63

- Créditos: botón compacto normal, sin flecha ni cambio de texto. Conserva la ventana emergente independiente de versiones anteriores, sin expandir ni redimensionar la GUI. Se mantienen las dimensiones y fuente de v0.5.62 y los mecanismos de cierre existentes. Sin cambios en los demás módulos.

## v0.5.62

- Se recupera el botón Créditos y su panel desplegable de la v0.5.60, sin recuperar el título duplicado ni los créditos de la bandeja. Botón de 80 × 24 píxeles lógicos, fuente Segoe UI de 11 píxeles lógicos, junto a la versión; altura de cabecera sin cambios.
- Sin cambios en HID, OSD, arranque, preferencias, ciclo de perfiles ni lógica residente. Validación visual y MSVC pendientes.

## v0.5.61

- Brillo definitivo: A0 solo teclado, A4 botón y tapa. Teclado con cinco niveles nativos, lectura automática y sincronización visual sin escrituras; A4 conserva colores/efectos (incluidas cuatro zonas). Se retiran selector experimental y botón de lectura. El brillo de botón/tapa mostrado sigue siendo el valor configurado; lectura real pendiente de protocolo validado.
- Restauración/importación/apagado general usan A0 para brillo del teclado. Valores antiguos no nativos se redondean al nivel más cercano al aplicar; no se modifican preferencias al abrir únicamente.
- GUI sin entrada en barra de tareas; cerrar/minimizar finaliza la GUI después de guardar, dejando Hotkeys en bandeja. Se intenta primer plano al abrir; Windows puede restringir la activación. Sin título duplicado ni créditos en GUI; bandeja sin título de perfiles, versión, autor ni Salir. Autoría conservada en documentación.
- Hotkeys, arranque con Windows, bandeja y OSD activos por defecto. Botón Predator abre siempre la GUI. Se retiran paneles Teclas especiales e Indicadores OSD; ciclo desplegable en dos filas bajo perfiles. Formato INI compatible, opciones antiguas normalizadas.
- Sin polling residente nuevo. Lectura automática cada 1,5 s únicamente con teclado en primer plano; se suspende cuando hay edición o trabajo pendiente.
- Validación: pruebas portables; MSVC y hardware pendientes.

## v0.5.60

- Iluminación: brillo EC leído del teclado en la etiqueta del brillo, con consulta puntual al entrar y tras operaciones RGB. Se conserva independiente del ajuste A4 y no se alteran preferencias ni deslizadores.
- Botón Leer brillo en las tres pestañas: consulta EC y prueba GetFeature A4 de los tres destinos ENE usando selección A2 y capacidades A3. Muestra tramas crudas o ausencia de respuesta, sin deducir brillo ni confirmar lectura independiente. No envía A4 SET ni A0 SET de brillo. Sin polling permanente.
- Validación física y MSVC pendientes.

## v0.5.59

- Estático de teclado: cuatro selectores RGB reutilizando la UI existente. Con colores distintos se envían cuatro tramas A4 modo 02, byte 5 = 02 y máscaras 01/02/04/08; con colores iguales se conserva la trama global validada (0F). Directo sigue usando byte 5 = 00 y conserva su paleta independiente.
- RGB v3: lectura de v2 con réplica del antiguo color global de Estático a las cuatro zonas; sin cambios al formato exterior de settings.ini. Los lectores v2 no admiten RGB v3. El apagado general mantiene tres tramas negras globales y no cambia las paletas recordadas.
- Hipótesis de memorias físicas separadas no demostrada. Pruebas físicas pendientes. Sin cambios en A0/A4 experimental, otros dispositivos, OpMode, tareas ni polling.

## v0.5.58

- Sistema: el selector temporal A0/A4 después de POST se aplica a los controles de brillo de teclado, botón de perfiles y logotipo.
- Para los tres dispositivos se utiliza el mismo comando A0 de brillo del EC ya validado en teclado; no se introducen IDs ni subcomandos hipotéticos. Los ajustes de botón/tapa pueden cambiar el teclado y no confirman control independiente.
- Solo brillo: A0 sin A4 al activar el selector. Efecto/color/velocidad/dirección: A4 con la configuración del dispositivo, seguido de A0. Las pruebas A0 de solo brillo de botón/tapa no se guardan como preferencias verificadas; la ruta de teclado conserva la política previa.
- Alternar el selector no escribe HID, invalida la deduplicación de los tres dispositivos y no cambia preferencias persistentes. Sin cambios en OpMode, restauración, apagado general, tareas, polling ni requisitos de seguridad. Validación física y MSVC pendientes.

## v0.5.57

- Sistema: selector experimental A0/A4 inmediatamente después de Animación de arranque (POST), antes de Batería. Posición fija dentro del panel, independiente de las secciones desplegables. Sin cambios en la lógica HID, RGB ni preferencias.
- Pruebas de geometría actualizadas.

## v0.5.56

- Sistema: selector temporal de brillo A0/A4, apagado por defecto, solo durante la sesión de la GUI. Cambiarlo no escribe HID ni altera el INI.
- En modo A0, las ediciones exclusivamente de brillo del teclado usan A0 GET/SET/GET con el temporizador leído del EC; cambios de efecto, color, velocidad o dirección mantienen A4 y después sincronizan el brillo mediante A0. Sin A0 en botón ni tapa (protocolo no validado). Se conserva el rango 0–100 para investigar; 10 % no persistió tras inactividad en pruebas físicas previas.
- No cambia OpMode, Hotkeys, inicio, restauración/importación ni apagado general RGB (rutas A4 originales). No se añade polling, destello, hilos residentes ni dependencias.
- La relectura verifica el EC, no la intensidad ni el efecto visual. Una edición A0 sin efecto previamente guardado no guarda un efecto ficticio. A4 al configurar un efecto con brillo cero conserva la normalización anterior (negro para Directo/Estático); probar explícitamente la recuperación de colores en ese caso.
- Validación MSVC y física pendientes.

## v0.5.55

- OSD: los cinco iconos de perfil se componen sobre el fondo oscuro real (30,30,30), sin recuadro blanco; GDI existente.
- Créditos: ventana emergente propiedad de la GUI, sin activación ni borde de sistema; región redondeada y dibujo explícito de nombre, correo y tres líneas restantes en su DC independiente. No cambia el tamaño ni la distribución. Cierre con botón, fuera, Escape o movimiento. Validación visual pendiente.
- Botón Predator: restaura y solicita primer plano; si Windows lo deniega, intenta elevar una sola vez sin mantener topmost y reintenta el foco, con aviso en barra de tareas si sigue denegado. Sin hooks ni inyección de teclas.
- Guarda posición local al cierre normal en sección opcional `[Window]` del INI común; coordenadas negativas admitidas, reajuste al área visible y conservación al importar/restaurar. Pruebas portables de serialización y límites. Los INI v0.5.54 sin sección son válidos, sin migración ni búsqueda de archivos antiguos.
- Añade versión PE a ambos ejecutables, generada por CMake, y verificación en GitHub Actions. No se afirma que un binario anterior estuviera mal compilado; se facilita verificarlo.
- Brillo del teclado tras temporizador: investigación pendiente. `--keyboard-info` consulta brillo EC y temporizador una vez; no modifica brillo ni firmware ni incorpora actividad residente. No se toca el brillo RGB ni las tramas de escritura hasta confirmar comportamiento físico.

## v0.5.54

- Batería usa el mismo botón Win32, texto centrado y flechas que Procesador y Preferencias; elimina dibujo especial.
- Créditos: panel hijo opaco y redondeado, etiquetas estáticas nativas independientes para autor, correo y datos del proyecto, ancho medido y cierre existente. Se elimina WS_EX_TRANSPARENT para evitar conflictos de repintado. Sin cambios en configuración, protocolos ni actividad residente. Compilación MSVC y verificación visual pendientes.

## v0.5.53

- Interruptor RGB general encima de dispositivos; Preferencias centralizadas en Sistema.
- INI común en la raíz de PredatorNative. Sin migración de archivos antiguos: inicio limpio sin migración.
- Respaldo/importación/restauración conjunta RGB y Hotkeys; bloqueo breve entre procesos y reemplazo atómico. Sin cambios de hardware adicionales.
- Frecuencia máxima MHz descartada. Persistencia de firmware pendiente de validación.

## v0.5.52 — Créditos, apagado RGB y preferencias

- Repintado completo de Créditos mediante un bitmap GDI temporal, manteniendo el panel hijo redondeado superpuesto y sin sombra; las cinco líneas, incluido el autor, se dibujan juntas. Validación visual pendiente.
- Apagado general mediante lote negro estático con brillo cero; conserva modos y colores previos. Requiere preferencias de los tres dispositivos. Encendido restaura los modos activos; edición bloqueada mientras está apagado. Conserva guardas de CA y carga; ante error se intenta recuperación y no se da por confirmado el lote.
- Exportación/importación INI y restauración por separado para RGB y Hotkeys, con validación previa y confirmación de cambios. No incluye ajustes del firmware, inicio con Windows ni políticas de energía. Diálogo nativo cargado bajo demanda, sin dependencias externas ni nuevos hilos permanentes.
- INI RGB v2 admite `muted=1` opcional; lee configuraciones anteriores. Para volver a una versión anterior, encender RGB y cerrar normalmente. Hotkeys conserva su formato v1.
- No se modifica la frecuencia máxima de CPU: pendiente de identificar qué componente restablece el límite. Copilot, Fn y detección específica de cambios externos de perfil descartados. Pruebas portables ampliadas; MSVC y pruebas físicas pendientes.

## v0.5.51 — Créditos superpuestos

- Panel hijo Win32 redondeado (radio 10 DIP), sin borde de sistema ni sombra DWM, con borde fino GDI y ancho ajustado al texto. Se superpone al módulo activo sin alterar la distribución ni la altura principal.
- Cierre al repetir Créditos, pulsar fuera, Escape, Tab, mover/redimensionar u ocultar la ventana; recursos liberados al cerrar. Sin cambios de protocolos, INI, dependencias o actividad residente. Validación MSVC y visual pendiente.

## v0.5.50 — Créditos, EPP y documentación

- Recupera la sigla EPP en el campo de preferencia energética y su ayuda. Sin cambios de políticas CPU.
- Créditos como panel emergente no modal con ancho calculado según fuente y texto; cierre al repetir el botón, pulsar fuera, Escape o desactivar la aplicación.
- Retira fecha de fabricación, consulta IOCTL/WMI específica, parser y diagnóstico. Una fila menos; calibración intacta.
- README organizado por funcionalidades vigentes, instalación, arquitectura, compilación y limitaciones. Sin nuevos hilos, dependencias ni cambios INI. Validación MSVC y visual pendiente.

## v0.5.49 — Claridad y pulido de interfaz

- Campos porcentuales de CPU editables con flechas, comprobación estricta antes de aplicar y nombres de clases corregidos; sin modificar GUID ni protocolos de escritura.
- Tarjeta de perfil ampliada, tipografía regular, textos de Hotkeys claros; espaciados RGB, refrigeración y Sistema revisados.
- Créditos legibles, icono específico de información del equipo. Fecha WMI independiente de la capacidad y texto No disponible; diagnóstico SBS de solo lectura (0x1B candidato, pendiente de confirmar).
- Sin cambios de INI, dependencias ni actividad residente. Validación MSVC y visual pendiente.

## v0.5.48 — Corrección de compilación MSVC

- Corrige `SS_END_ELLIPSIS` por el estilo Win32 `SS_ENDELLIPSIS` en información de hardware (C2065 y C2660 derivado).
- Elimina el sombreado de la variable `b` en la consulta de batería (C4456).
- Sin cambios funcionales, de protocolos, INI o dependencias. Compilación MSVC pendiente.

## v0.5.47 — Fecha de fabricación de batería

- Fecha de fabricación en Sistema → Batería (AAAA-MM-DD), consulta Win32 del mismo dispositivo y tag, respaldo WMI en la consulta de salud existente.
- Validación de calendario gregoriano, fecha ausente o inválida no se inventa; una fila adicional de 22 DIP. Sin cambios de calibración, control, INI ni actividad residente.
- Pruebas portables de fechas y geometría; MSVC y hardware pendientes.

## v0.5.46 — Información ampliada del equipo

- Ventana Win32 de cinco categorías con iconos GDI suaves, lista con desplazamiento y copia de la categoría visible.
- Consultas bajo demanda: SMBIOS (BIOS/EC/placa/RAM/OEM), topología CPU, registro/SetupAPI GPU, WMI de almacenamiento y MUX solo lectura. No hay telemetría de GPU ni consultas SMART detalladas; valores ausentes se muestran como no disponibles.
- Worker temporal único, resultados descartados al cerrar. Sin procesos, hilos residentes ni temporizadores adicionales. Sin cambios en protocolos de control o INI.
- Parser SMBIOS portable con pruebas de truncamiento, campos opcionales, tamaño y velocidad extendidos. MSVC y validación en Windows pendientes.

## v0.5.45 — Tarjeta ampliada y controles suavizados

- Aumenta tarjeta de perfil de 63 a 87 DIP y desplaza el resto del panel 24 DIP; separa fuente, referencia, CPU y GPU.
- Recupera PL1/PL2 de batería para Eco (55/50 W) y Equilibrado (80/160 W), medidos el 8/12/2026; no extrapola GPU o USB-C PD.
- Unifica interruptores de Rendimiento, Sistema, Refrigeración y temporizador, y suaviza las casillas nativas mediante cobertura 4×4, DIB temporal sin GDI+.
- Sin cambios en comandos HID/WMI, escritura, INI, hilos o temporizadores.

## v0.5.44 — Fuente de alimentación visible

- Reutiliza GetACStatus de la consulta de perfil existente, corroborado con Win32 AC. Muestra CA convencional, PD reconocido, batería/sin CA reconocida o alimentación no verificada.
- Referencias CA PL1/PL2 y GPU visibles solamente con alimentación convencional confirmada. Sin inferir potencia de PD ni extrapolar límites.
- Misma geometría, guardas de perfil, protocolos y preferencias. Sin consultas, hilos ni temporizadores nuevos. Actualización con los eventos existentes; transición CA/PD sin evento requiere reabrir Rendimiento.
- Pruebas portables de las 65 536 combinaciones HID/Win32; MSVC y hardware pendientes.

## v0.5.43 — Repintado, escala y calibración real

- Etiquetas y controles: clipping de ventanas hijas, repintado y espaciado revisados. Iconos GDI suavizados bajo demanda.
- Calibración: se retira la simulación; confirmación explícita con No predeterminado, comprobación de CA, carga ≥50 % y límite desactivado antes de escribir máscara 0x02. Cancelación confirmada y relectura. Sin cambios automáticos del límite o plan de energía. Consulta temporal únicamente con calibración activa y sección visible.
- Pendiente validación MSVC, DPI y hardware; no se ejecutó calibración física.

## v0.5.42 — Calibración de batería: lectura y simulación

- Lee disponibilidad y estado de calibración (máscara 0x02) al expandir Batería; muestra estados no compatibles o desconocidos sin asumir que están inactivos.
- Simulación local de inicio, cancelación y fin. No existe ruta de escritura de calibración ni cambio de límite de carga desde la simulación.
- Reutiliza worker y eventos de actualización existentes; no añade actividad residente. Inicio físico, recuperación de preferencias y validación MSVC pendientes.

## v0.5.41 — Referencias de potencia por perfil

- Muestra PL1/PL2 dinámicos de CPU y límite GPU observado en la tarjeta del perfil activo, sin cambiar su altura.
- Reutiliza referencias experimentales CA/BIOS V1.28 existentes; CPU HWiNFO y GPU nvidia-smi. Se distingue de telemetría en vivo.
- Sin nuevas consultas, escrituras, controles, temporizadores, procesos o dependencias. Pruebas de texto para los cinco perfiles; MSVC y ajuste visual pendientes.

## v0.5.40 — Selector de colores Win32/GDI

- Sustituye ChooseColorW por diálogo propio bajo demanda: espectro HSV, matiz, vista previa, HEX/RGB, 20 colores y navegación por teclado.
- Vista previa exclusivamente local; Cancelar no modifica preferencias ni genera peticiones HID. Aceptar usa la cola RGB existente.
- Mapa temporal de 225 KiB, sin nuevos hilos, temporizadores ni dependencias; se retira Comdlg32 del enlace directo.
- Pruebas portables de conversión, validación y extremos del espectro. MSVC, apariencia y medición de consumo real pendientes.

## v0.5.39 — Corrección de compilación MSVC

- Normaliza las coordenadas RECT/LONG a int antes de las operaciones min/max del ajuste de altura; corrige C2672 y el C2660 derivado.
- Renombra la variable local de ventilación manual para evitar C4458; conversión explícita a WPARAM del índice especial -1 de CB_SETITEMHEIGHT para evitar C4245.
- No cambia la geometría, protocolos, preferencias RGB ni arquitectura de ejecución. Validación MSVC pendiente.

## v0.5.38 — Ajuste de interfaz nativa

- Geometría de RGB compartida entre los controles y el cálculo de altura; sin fila vacía de velocidad.
- Ajuste del panel de refrigeración al modo observado.
- Desplazamiento nativo de Sistema si el área de trabajo no admite la altura completa; encabezado fijo.
- Iconos GDI de módulos y perfiles simplificados.
- Sin cambios del protocolo RGB ni del INI v2.
- Pruebas portables de geometría y límites de desplazamiento. Validación visual y MSVC pendientes.

## v0.5.37 — Directo y Estático independientes

- Tramas A4 de teclado, botón y tapa corregidas según el registro Acer del 10/12/2026: Directo y Estático comparten modo físico 02; máscaras y parámetro de dirección diferenciados.
- Respiración personalizable solo en botón; Neón multicolor; OPMODE 06 eliminado de la UI, restauración y codificador de escritura.
- Preferencias RGB v2: modo activo y memoria por dispositivo y modo, sin migración del INI anterior. No hay escrituras de arranque de GUI ni restauración de preferencias ausentes/legadas.
- Se conservan los cuatro reportes de Directo del teclado, las guardas, las esperas y el trabajador temporal. Se omiten lotes idénticos solo si se aplicaron correctamente en esta sesión. Los demás efectos de teclado mantienen el protocolo anterior; validación física pendiente.
- Doce suites portables superadas; MSVC y comprobación física pendientes. Sin cambios a Cooling, perfiles, teclas, Sistema o instalador, salvo versión.

## v0.5.36 — Optimización de esperas, carga diferida y cierre

- Finalización de trabajadores mediante `MsgWaitForMultipleObjectsEx`, incluidos Rendimiento, bandeja, instalación y guardado RGB. El cierre normal no hace `join` de trabajadores aún activos desde la ventana.
- Suscripciones y escucha de perfiles: solicitud de parada y reanudación diferida hasta que el trabajador anterior termina; sin solapamiento de lectores HID.
- Sistema y temporizador de teclado consultados bajo demanda; Batería y Procesador crean controles en la primera expansión. Procesador usa el trabajador existente de Sistema.
- Lecturas WMI semisíncronas con presupuesto de espera y caché local de definición de clase; instancia activa y firma de cada método siguen verificándose.
- Verificación dirigida de ventiladores, reutilización del evento HID durante espera, y cierre sin guardado si el RGB no cambió.
- Se mantienen pruebas aisladas, protocolos, guardas y retardos de escritura. Compilación Win32/MSVC y pruebas físicas pendientes.

## v0.5.35 — Revisión de estructura y controles nativos

- Casillas redondeadas GDI compartidas, escalado DPI en instalador.
- Pruebas y diagnóstico optativos; OSD PNG histórico, catálogo de recursos, telemetría de referencia y dispatcher de diagnóstico aislados de producción.
- Tareas programadas compartidas, versión centralizada, corrección de redeclaración en desinstalador, control de fallo de temporizador, menos redibujados y reintentos HID explícitamente acotados.
- Diagnóstico histórico de ciclo completo vuelve a usar la política CA de cinco perfiles; producción conserva ciclo por máscara y alimentación.
- Sin cambios en comandos HID/WMI, guardas, preferencias ni frecuencias de monitorización de producción. 12/12 pruebas portables; Windows y MSVC pendientes.

## v0.5.34 — Instalador nativo

- Instalador Win32 x64 con ejecutable embebido; tareas independientes de RGB y Hotkeys, accesos directos y desinstalación.
- Workflow genera Setup y ZIP portable; preferencias conservadas.
- Sin cambios a protocolos de hardware, monitorización u OSD.
- Pruebas portables 12/12; instalación Windows pendiente.

## v0.5.33

- Nombre y objetivo CMake PredatorNative; icono ICO integrado y compartido con bandeja. Créditos en menú desplegable. Pestañas Rendimiento, Refrigeración, Iluminación y Sistema; Rendimiento inicial y tres secciones plegables.
- OSD propios GDI para cinco perfiles y ocho estados de teclas, arriba centrados, referencia 178x128 / 2 % / 1 s (margen y duración exactos pendientes). Sin recursos gráficos externos en producción.
- Procesador (Windows): mínimo, máximo, EPP y siete modos de impulso, CA/batería y clases 0/1, lectura a demanda, escritura explícita validada con relectura y reversión de mejor esfuerzo. Boost común. Información del equipo a demanda.
- Se conservan protocolos de hardware, intervalo Cooling 1 s, preferencias, tareas y separación de procesos. Actualizar las rutas de tareas existentes al nuevo EXE. No se cambia automáticamente política de CPU al cambiar perfil.
- Pendientes: MSVC, comprobación física, clases de eficiencia, OSD exacto, persistencia tras suspensión, Copilot, sonido POST, MHz e instalador definitivo.

## v0.5.32

- PredatorHotkeys: perfil actual, selección directa y filtro de perfiles del botón físico, con iconos propios GDI (hoja, luna, balanza, rayo y llama).
- Bandeja nativa `Shell_NotifyIconW`, recuperación `TaskbarCreated`, selección de perfil, apertura y salida; se conserva una sola instancia residente.
- Interruptores de escucha, inicio de sesión mediante Task Scheduler, bandeja y OSD independientes; botón Predator configurable. Preferencias independientes de RGB, actualización por mensajes sin sondeo continuo.
- Se mantienen las guardas de perfil, orden del ciclo, RGB/Cooling/Sistema independientes y monitorización de Cooling de v0.5.31. Pruebas portables 12/12; MSVC y hardware pendientes.

## v0.5.31

- Cooling: intervalo fijo de 1 s; eliminado el selector.
- PredatorHotkeys: cuarto módulo y modo residente separado `--hotkeys`, con parada explícita, OSD nativo y tarea de inicio opcional.
- Sin cambios a settings.ini ni restauración RGB. MSVC y prueba física pendientes.

## v0.5.30

- Cooling: un GetGamingSysInfo por turno, rotación de cuatro sensores; modo/consignas al entrar y al modificar, sin sondeo repetido de configuración.
- Sistema: intervalo de consulta 1/2 segundos, 2 por defecto, solo en RAM. Sin cambios al INI, guardas térmicas, protocolos de escritura ni logs.
- Mantener las últimas lecturas de los otros sensores, cancelar al salir/minimizar y evitar temporizadores adelantados.

## v0.5.29

- PredatorCooling: cancelar la pasada de sensores al salir del módulo, ocultar, minimizar o cerrar; verificar la cancelación antes de cada lectura WMI de temperatura/RPM. No mostrar una pasada cancelada. Mantener las guardas térmicas y relecturas de las escrituras aceptadas.
- Sin cambios visuales, de protocolos, persistencia ni frecuencia de muestreo.

## v0.5.28 — PredatorCooling: paneles y modos independientes

- Paneles CPU/GPU con temperatura y RPM destacadas, controles 0–100 % (paso 1) e interruptores Automático independientes.
- Reconocimiento de 0x43, 0xC1 y 0xC3 como Personalizado. Ambos automáticos se representa mediante 0x41.
- Relectura del modo/consignas durante el muestreo visible; no se sobrescriben controles si el estado no cambió. Se rechazan operaciones sobre un modo que cambió externamente.
- Se conservan la secuencia de escritura validada, guardas CA/carga/Equilibrado/temperatura, recuperación AUTO existente, y la ausencia de persistencia de Cooling.
- 0 % y 10 % verificados físicamente mediante PredatorSense y WMI, no mediante escritura de esta versión.
- Sin logs, servicios, dependencias adicionales ni cambios a RGB o Sistema. 12 pruebas portables; MSVC y hardware pendientes.

## v0.5.27 — Tres módulos y PredatorCooling

- Navegación principal PredatorRGB / PredatorCooling / Sistema, botones nativos con iconos GDI; subpestañas RGB conservadas.
- Ventiladores Auto, Máximo y Personalizado, lectura de CPU/GPU y RPM únicamente en Cooling visible; pausa al minimizar o cambiar de módulo.
- Consignas 50–100 %, relectura tras cambio; conserva guardas existentes, cambio entre modos a través de AUTO cuando corresponde, actualización dentro del mismo modo manual pendiente de validación física.
- Sin cambio de perfil, curvas propias, persistencia Cooling, logs ni ejecutables residentes. --restore permanece exclusivo de RGB.
- Altura adaptable y un turno de trabajo temporal compartido.
- 12 pruebas portables; MSVC y hardware pendientes.

## v0.5.26 — Telemetría de batería solo al desplegar

- Los seis ajustes de Sistema se leen al abrir y se verifican individualmente al modificarlos. Sin consulta inicial de telemetría.
- Suscripciones de alimentación y refrescos solo en Sistema con Batería expandida; cancelar peticiones pendientes al ocultar. La lectura en curso puede concluir sin reintentos.
- Sin cambios de estética, protocolos, persistencia, dependencias ni logs.

## v0.5.25 — Batería actualizada por eventos de Windows

- Refresca la información al expandir Batería y al volver a Sistema; con la sección visible, atiende cambios de alimentación, porcentaje y reanudación mediante notificaciones Win32 y un temporizador de agrupación de una sola ejecución (500 ms).
- Conserva la corrección COM/DCOM de temperatura y serializa la consulta con las operaciones existentes. Sin consultas periódicas, logs, cambios de interfaz ni persistencia.

## v0.5.24 — Temperatura de batería por COM/DCOM

- BatteryControl.GetBattInfoInterface admite ReturnValue ausente o nulo tras ExecMethod exitoso. Se rechazan False explícito, tipos inesperados, errores y temperaturas inválidas. Se verificó 2964 (23,25 °C) sin ReturnValue por DCOM.
- Sin cambios estéticos salvo versión, sin nuevas consultas, escrituras, registros ni dependencias.

## v0.5.23 — Límite de carga fuera del desplegable

- Sistema muestra el límite del 80 % justo después de Carga USB apagado, independientemente de la expansión. Batería contiene únicamente las trece filas de lectura. Altura cliente 405/703 px a 96 DPI. Sin cambios de protocolo ni persistencia.

## v0.5.22 — Batería desplegable en Sistema

- Sección Batería contraída por defecto, con límite de carga al 80 % y 13 filas informativas; ancho fijo, altura dinámica.
- Consulta puntual nativa de estado, capacidades, tensión, potencia y fabricante; corriente y porcentaje calculados. Se rechazan unidades relativas y valores desconocidos. Salud WMI y temperatura WMI alternativa se conservan.
- Sin sondeo, registros, nuevas dependencias ni cambios al INI.

## v0.5.21 — Temperatura de batería mediante WMI Acer

- Conserva ciclos y temperatura nativos; si BatteryTemperature no está disponible, consulta BatteryControl.GetBattInfoInterface (batería 1, índice 0x08). Requiere ReturnValue TRUE y temperatura válida. Se verificó 2963 (23,15 °C) en PHN16-73; no se realizan escrituras.
- Sin cambios visuales (salvo versión), logs, sondeo ni dependencias nuevas. La temperatura desconocida sigue mostrándose como —.

## v0.5.20 — Corrección de compilación MSVC

- Incluye winioctl.h antes de poclass.h en src/battery.cpp para las macros IOCTL de batería con WIN32_LEAN_AND_MEAN. Sin cambios funcionales ni visuales.

## v0.5.19 — Cabecera compacta y persistencia de brillo RGB

- Cabecera Segoe UI seminegrita de 13 px lógicos (antes 16).
- Conserva el brillo de los tres dispositivos al cerrar, incluso el último valor editable en Modo operativo; el reporte HID de ese modo mantiene brillo cero. Compatible con INI anteriores. Sin logs ni escrituras periódicas.

## v0.5.18 — Animación POST y altura adaptable

- Sistema incorpora el interruptor de animación POST (WMI selector 0x06), lectura confirmada y escritura con relectura. No controla el sonido independiente.
- Ventana de ancho fijo y altura automática según pestaña y efecto; se excluye la lista desplegable del cálculo. Sin logs ni nuevos hilos.
- Desactivación física validada físicamente; reactivación física y persistencia pendientes de comprobar.

## v0.5.17 — Telemetría de batería

- Sistema muestra ciclos y temperatura de batería mediante IOCTL de Windows, una lectura al abrir. Sin logs ni sondeo; datos no disponibles se muestran como —.

## v0.5.16 — Interfaz clara unificada sin logs

- Cuatro pestañas Win32: Teclado, Botón de perfiles, Logotipo exterior y Sistema. GDI claro, selectores y deslizadores a ancho completo; cuatro colores en una fila.
- Eliminadas casillas de dispositivo y zona; cada edición aplica el dispositivo completo, sin modificar preferencias de dispositivos no editados. Brillo cero o negro para apagar.
- Sistema muestra únicamente selectores, switches y salud; conserva estado confirmado durante escrituras, oculta estados desconocidos y no presenta textos de progreso ni diagnóstico.
- Eliminados todos los archivos de registro y trazas de PredatorSettings, incluido --restore. No se borran archivos de versiones anteriores. Se mantiene settings.ini con guardado atómico al cierre.
- Sin cambios en protocolos, elevación, tarea RGB ni requisitos de alimentación.

## v0.5.15 — Tema oscuro nativo y permisos WMI

- GDI y controles Win32: pestañas oscuras, contorno azul, selectores y campos redondeados, barras finas e interruptores azules; efectos dinámicos usan el ancho disponible.
- Manifest de administrador para PredatorSettings; tarea RGB con HighestAvailable, registrar nuevamente con la misma cuenta.
- Identificación explícita de acceso denegado y configuración de seguridad del enumerador WMI.
- Lecturas iniciales de Sistema tras el temporizador, incluso si Sistema aún no está visible. No hay sondeo periódico.
- Sin cambios en los comandos de hardware ni en la persistencia RGB al cerrar.

## v0.5.14 — Persistencia RGB al cerrar

- Carga inicial del INI; aplicación automática al hardware y cambios exitosos en RAM. Guardado atómico único al cierre normal si existen diferencias RGB efectivas, sin respaldo permanente.
- El temporizador se consulta y modifica exclusivamente en hardware; el modo --restore solo restaura RGB. El campo legado del temporizador se ignora y se retira al siguiente guardado efectivo.
- El cierre espera los trabajos y cambios pendientes; si falla el guardado permite reintentar cerrando de nuevo. Sin modificaciones de interfaz ni protocolo.

## v0.5.13 — Navegación y temporizador

- Sistema pasa a un botón en la esquina superior derecha de la cabecera; alterna con la última pestaña RGB.
- Temporizador de 30 s trasladado a Sistema; mantiene lectura inicial y verificación de cambios.
- Eliminados los botones Releer. Si falla una consulta, se muestra Sin verificar; reabrir permite repetirla. Sin polling ni cambios de protocolo.

## v0.5.12 — PredatorSettings unificado

- Una sola ventana con pestañas Teclado, Botón de perfiles, Logotipo exterior y Sistema; cabecera PredatorSettings V0.5.12 PHN16-73. Se mantienen controles RGB, guardado automático, lectura real del temporizador y aplicación automática por ajuste WMI.
- Sistema utiliza dos columnas, la misma tipografía e interruptores de RGB; batería y Overdrive con interruptores, MUX y USB con selectores. No hay botones Aplicar. Oculta controles hasta verificar el hardware y durante la escritura; Releer no escribe.
- El panel WMI consulta al seleccionarlo por primera vez; comparte la espera de eventos del host. Un solo trabajador de hardware simultáneo, con cierre tras completar cambios pendientes y sin sondeo.
- Único objetivo y artefacto PredatorSettings.exe. --restore mantiene la ruta de preferencias RGB y no toca ajustes del equipo. Se conserva el nombre de la tarea RGB para reemplazar la acción antigua al volver a ejecutar el instalador.
- Retirado apps/PredatorRGB/main.cpp; el punto de entrada está ahora en apps/PredatorSettings/main.cpp. Las bibliotecas y protocolos no cambian.

## v0.5.11 — Primera aplicación PredatorSettings y compilación dual

- Nueva GUI Win32 compacta e independiente para MUX, límite de carga, carga USB apagado y Overdrive; salud de batería de solo lectura. Consulta inicial antes de habilitar controles, cambios explícitos por fila y relectura.
- Operaciones WMI en un único hilo temporal por tarea, espera de eventos sin polling, cierre tras finalizar, sin tareas de arranque ni restauración de Settings. Se conservan validaciones existentes de modelo/BIOS, alimentación, firma WMI y MUX.
- CMake y GitHub Actions generan PredatorRGB y PredatorSettings en Release AMD64 /MT; artefactos separados, verificación PE y SHA256. Cooling y Hotkeys no se compilan como ejecutables. RGB solo cambia su cabecera de versión.
- Nueva suite portable settings_app: conversiones MUX/USB, límites, estados no verificados y bloqueo de cambios redundantes; 12/12 suites superadas en Linux. Compilación MSVC y prueba física pendientes.

## v0.5.10 — Estado inicial real del temporizador

- Inicia la consulta HID antes de mostrar la ventana; el interruptor permanece oculto hasta verificar 0 o 30 s. Nunca se deduce el estado desde disco.
- Durante una lectura/escritura muestra un texto de progreso, sin interruptor provisional. Si falla la verificación, permite releer manualmente sin escribir. Sin sondeo ni reintentos automáticos nuevos.
- Se conserva la restauración programada, preferencias RGB y protocolo HID.

## v0.5.9 — Auditoría de eventos, operaciones y preferencias RGB

- Un solo hilo temporal para operaciones RGB o temporizador; el hilo GUI espera mensajes o finalización del hilo mediante `MsgWaitForMultipleObjectsEx`, sin sondeo ni notificaciones de finalización que se puedan perder. Cierre espera las operaciones iniciadas y drena los cambios pendientes una vez; no reintenta indefinidamente.
- Cola de cambios con plazo monotónico de 300 ms; un WM_TIMER antiguo no adelanta un cambio nuevo. Se descartan notificaciones redundantes de deslizadores y se evitan escrituras al cargar o cambiar pestañas.
- Los campos RGB solo aceptan seis dígitos hexadecimales válidos; las entradas parciales no producen tramas. Al salir se recupera el último color válido. Los deslizadores no sobrescriben la edición numérica del otro parámetro.
- Las transiciones de modo conservan parámetros del editor en memoria; solo la trama neutraliza los inactivos. Desmarcar todas las zonas estáticas retira preferencias sin apagar ni escribir esas zonas. Se eliminan cuatro controles ocultos sin función.
- La comprobación WMI de modelo/BIOS se almacena solo tras éxito por proceso; se conserva la comprobación de alimentación por operación. Sin cambios de protocolo, dependencias o servicios. Registro de errores por lote; si el temporizador se aplicó pero no pudo guardarse, se distingue de una lectura no verificada.
- CI ejecuta pruebas portables antes de compilar y publicar únicamente PredatorRGB.exe. No se han realizado pruebas físicas ni compilación MSVC local.

## v0.5.8 — Pestañas y valores numéricos editables

- Tres pestañas Win32 nativas, cliente compacto de 520×406 px lógicos, controles de cada dispositivo independientes.
- Brillo 0–100 y velocidad 1–9 / 1–5 mediante barra o campo numérico editable; Enter o pérdida de foco confirma, valores inválidos restauran el anterior sin escribir. Cierre confirma campo activo.
- Se mantiene guardado automático, colores estáticos, dirección solo Onda y temporizador independiente. Sin cambios de protocolo ni archivos eliminados.

## v0.5.7 — Aplicación y guardado RGB automáticos

- Retirado el botón Aplicar y guardar RGB; agrupa cambios durante 300 ms y aplica solo el dispositivo editado.
- La apertura y selección de dispositivo no escriben RGB. El cierre procesa cambios pendientes.
- Preserva preferencias de otros dispositivos y del temporizador; evita escrituras equivalentes y conserva el último guardado si falla.
- Sin diálogos de confirmación; error discreto en el título y diagnóstico local de esa versión.

## v0.5.6 — Panel de dispositivos, barras y respuesta del temporizador
- Diseño inspirado en la organización de OpenRGB: lista de teclado, botón de perfiles y tapa; parámetros del seleccionado al centro y colores estáticos con muestras RGB a la derecha. Win32 nativo, Segoe UI 12/16, sin Qt, sin cambio de arquitectura.
- Barras de velocidad enteras 1–9 (teclado) y 1–5 (botón y tapa); brillo 0–100 en todos los dispositivos salvo OPMODE. El brillo del botón vuelve a editarse y se preserva en preferencias. Se mantienen colores editables solo en estático, dirección solo en Onda y OPMODE experimental. La eficacia física del brillo del botón debe comprobarse.
- Evidencia v0.5.5: timer WRITE retorna A0 00 E0 0A 00 + FF; relectura posterior verificó 30 s, conservando brillo 100. Nuevo validador específico reconoce esa respuesta sin reintentos innecesarios; exige relectura del estado real antes de informar éxito. No se repite ninguna escritura. Si falla guardado de preferencias, no se informa éxito.
- Actions continúa publicando exclusivamente PredatorRGB.exe. Sin archivos nuevos o eliminados. Bibliotecas y backup intactos.

## v0.5.5 — Editor compacto y diagnóstico del temporizador
- Cabecera `PredatorRGB V0.5.5 PHN16-73`, créditos conservados. Segoe UI 12 px, cabecera 16 px, cliente 630×398 a 96 DPI; fondo uniforme y controles compactos. Esquinas DWM conservadas.
- Zona 01–04 (máscaras internas 01/02/04/08 intactas).
- Botón de perfiles 65 sin edición de brillo; byte fijo 100 excepto OPMODE 0. Estático transmite RGB exacto, incluido negro. Preferencias antiguas de brillo 0 ya no significan apagado; seleccionar negro. Observación física: Operating Mode apaga el LED del botón; propósito no confirmado, sigue experimental.
- Temporizador conserva tramas originales de 65 bytes y añade trazas completas de TX/RX, estado SetFeature y errores Win32. Reintenta GetFeature sin repetir SetFeature; pausa tras init/escritura. No se declara corregido físicamente; comprobar logs.
- Actions solo PredatorRGB.exe. Sin archivos nuevos/eliminados, 26 bibliotecas y backup intactos.

## v0.5.4 — Temporizador y editor RGB
- Orden visual, separación de teclado, iluminación adicional y temporizador, Segoe UI y encabezado con créditos.
- Color editable solo en Static; campos de color ocultos para efectos dinámicos, valores anteriores conservados al cargar; nuevos efectos reciben color fijo 00AEC7 (referencia visual Acer, no modo automático probado).
- Temporizador 0/30 s mediante interruptor GDI/Win32, lectura inicial y escritura puntual en hilo temporal; estado sin verificar si falla; diagnóstico local de esa versión.
- Espera de respuesta escalonada 20/60/120 ms en consultas de temporizador; verificación posterior aunque falle la respuesta de escritura, sin repetir escrituras. El fallo físico previo aún no está confirmado resuelto.
- Botón 65 en estático a brillo 0: A4 modo 01 si el bit de capacidad 0 se anuncia, RGB negro en caso contrario. No se usa modo 01 en teclado (puede ignorar máscaras). Preferencia de color original conservada. Pendiente validación física PHN16-73.
- Operating Mode 06 se conserva, etiquetado experimental: significado físico no confirmado en este modelo. No se coordina con Hotkeys.
- Actions publica solo PredatorRGB.exe. Sin archivos eliminados ni bibliotecas nuevas.

## v0.5.3 — Interfaz nativa y selector de color
- Cabecera `PredatorRGB Version PHN16-73` y `By Abel Elias Ledo Amachi`.
- Selector Win32 ChooseColorW para zonas estáticas, color global, botón y tapa; edición hexadecimal conservada.
- Dirección solo para Onda; normalización a 0 para otros efectos en edición y restauración. Etiquetas izquierda/derecha pendientes de comprobar físicamente.
- Estilos Common Controls v6 y esquinas de ventana DWM Windows 11; sin frameworks.
- Sin leyenda de casillas ni barra de mensajes ni cuadros modales de éxito/error de guardado. Diagnóstico manual local y botones Reintentar en caso de error.
- Preferencias, temporizador independiente, protecciones de hardware, bibliotecas y backup conservados. Actions publica solo PredatorRGB.exe.

## v0.5.2 — Lógica RGB y preferencias

- Teclado con un único selector de efecto y brillo global; colores por máscara 01/02/04/08 solo en Static. Efectos dinámicos emiten un único A4 con máscara 0F. Botón y tapa independientes.
- Carga automática de preferencias al abrir, sin botón Recargar. No se inventa lectura actual del hardware. Preferencias anteriores incompatibles se presentan para revisión y no se restauran automáticamente como efectos parciales.
- Aplicar y guardar RGB independiente del temporizador. Temporizador se aplica y verifica explícitamente, conservando colores guardados. Restauración silenciosa informa ambos resultados independientemente.
- Recuperada consulta inicial de versión COL01 del script original, lecturas de estado con reintentos acotados y cabecera hexadecimal en errores. Sin reintento de escrituras.
- Actions publica solo PredatorRGB.exe, AMD64. Sin comprobación de servicios Acer.

## v0.5.1 — PredatorRGB ejecutable independiente

- Actions compila solo el objetivo PredatorRGB en Release AMD64 y publica solo PredatorRGB.exe; verifica la cabecera PE y calcula SHA-256 en el registro de CI.
- Eliminadas la función require_isolated, la enumeración de servicios/procesos y todas sus llamadas en el código activo. Se mantienen modelo/BIOS, validación HID/WMI, exclusión de transacciones y guardas de alimentación/temperatura existentes.
- No se eliminan ni modifican servicios Acer en el equipo desde el programa. No se garantiza coexistencia con otros escritores del hardware.
- Las 26 bibliotecas, herramientas, pruebas y backup permanecen en el repositorio. No se altera la evidencia histórica.
- MSVC y hardware siguen pendientes de validación.

## v0.5.0

- Primer ejecutable independiente PredatorRGB con editor Win32 y modo silencioso `--restore`.
- Preferencias RGB exclusivas, agrupación de máscaras y prevalidación de capacidades.
- Tarea autónoma al inicio de sesión opcional y disparador de reanudación experimental.
- Se conservan las 26 bibliotecas, diagnóstico y respaldo de monitorización.
- 11 suites portables; MSVC y hardware pendientes.

## v0.4.4 — Respaldo de monitorización

- El código de monitorización CPU/RAM/GPU se apartó de producción en esa versión; se retiró definitivamente en v0.5.68.
- Parser y pruebas históricas WDDM trasladados a un proyecto independiente, fuera de la compilación principal.
- Scripts originales conservados sin cambios. Las 26 bibliotecas activas permanecen intactas.

## v0.4.3 — Recorte de monitorización

- Eliminados PDH, consultas WDDM, DXGI y monitorización CPU/RAM/GPU del binario.
- telemetry conserva únicamente referencias estáticas; graphics verifica NVIDIA solo al seleccionar MUX exclusivo.
- Parser WDDM histórico trasladado a pruebas, sin enlazarlo en producción.
- Se conservan 26 bibliotecas, referencias HWiNFO, temperaturas y RPM, OSD y demás controles.
- Objetivo 2 MiB de RAM privada residente, todavía no medido.

## v0.4.2 — Consolidación de investigación

- 26 bibliotecas sin módulos adicionales. Política de perfiles compartida para selección y ciclo; CA cinco, batería/PD Eco y Equilibrado; comprobaciones de fuente y márgenes conservadores explícitos.
- Catálogo de 33 recursos adicionales originales (19 SVG + 14 logotipos), sin redistribuir archivos Acer.
- Preferencias de hardware tipadas y versionadas, validación de parámetros, sin escrituras de restauración automáticas.
- Runtime reconecta suscripciones y listener HID al reanudar; evento de cambio de alimentación; errores de fuentes aislados.
- Selector auxiliar 0301 optativo y no clasificado. Referencias de HWiNFO conservadas.
- Matriz de 26 bibliotecas, índice de evidencia y novena suite portable. Compilación Windows y validación física pendientes.

## v0.4.1

- Portado de efectos RGB A4 y validación de capacidades por dispositivo.
- Decodificadores Raw Input Predator/Caps/Num/mic y APGeEvent touchpad.
- Setters recuperados de batería, USB y Overdrive; firma BatteryControl corregida.
- Runtime de eventos modular, listener HID cancelable, diagnóstico físico de OSD y activación.
- 26 bibliotecas conservadas.

# Changelog

## 0.4.0
- 26 bibliotecas; events, audio, touchpad, resources, config, session, activation y controller.
- Despacho de 13 OSD, cambio de endpoint, estado confirmado de teclado/touchpad, IPC local y notificaciones de sesión.
- Inventario SMBIOS RAM, salud de batería y vista GPU por LUID de solo lectura.
- Firmas candidatas de escritura de batería/USB/Overdrive conservadas, deshabilitadas por defecto al no recuperar evidencia literal.
- 7/7 suites portables; MSVC/PHN16-73 pendientes.

## 0.3.2
- Ciclo V5 completo en CA convencional, incluso Turbo -> Eco. Política separada de set_profile; fuera de CA validada no cambia el perfil.
- Escucha COL06 persistente y descarte de reportes no coincidentes sin reiniciar el plazo.
- Despacho independiente de notificación de perfil/OSD y solicitud de apertura Predator; mecanismo físico Predator pendiente de recuperar.
- Diagnóstico de una pulsación real y simulación explícita del callback Predator.
- Sexta suite de pruebas portables; compilación MSVC y ensayo físico pendientes.

## v0.3.1
- Referencias HWiNFO CPU/RAM y NVIDIA V3/V4 de solo lectura, sin dependencias.
- OSD: 13 mapeos de estado, posición superior central proporcional y 1000 ms como referencia histórica aún sin evidencia original recuperada; protección contra temporizadores antiguos.
- Quinta suite de pruebas portables; sin cambio de protocolos de escritura.

## 0.3.0
- Añadidas bibliotecas power y osd; 18 targets estáticos.
- GetACStatus HID + Win32; clasificación CA/PD/no reconocido.
- Renderer WIC/Win32 con 13 estados y selección de 7 escalas; importación local de recursos originales.
- Core Audio callback de mute, consulta Caps/Num y registro touchpad solo como referencia.
- Matriz de funcionalidades, arquitectura, decisiones, validación y documentación OSD.
- Pruebas portables de power y OSD. Compilación Windows y ensayos físicos pendientes.

## 0.2.0
- 16 bibliotecas, portado de ventiladores manuales, MUX, batería, USB, LCD y teclado.
