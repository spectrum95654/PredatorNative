# PredatorNative v0.4.2 — consolidación

Base v0.4.1 sin reemplazar ni eliminar las 26 bibliotecas. Alcance PHN16-73 BIOS V1.28, Win32 AMD64, C++17 /MT. La investigación histórica validada se conserva; no se repiten pruebas de ingeniería inversa. La validación del nuevo binario es independiente.

## Alimentación y perfiles

| Fuente | HID | Win32 AC | Disponibles |
|---|---|---|---|
| Convencional | 01 | 1 | Eco, Silencioso, Equilibrado, Rendimiento, Turbo |
| Batería | 00 | 0 | Eco, Equilibrado |
| PD reconocido | 04 | 1 | Eco, Equilibrado |
| Desconocida o inconsistente | otras | otras | ninguno para escritura |

El usuario observó que PD 65 W 20 V no carga, PD 100 W 20 V/5 A sí carga, y PredatorSense habilita Eco y Equilibrado con PD. No se deriva potencia del reporte GetACStatus. El ciclo de CA V5 es Eco → Silencioso → Equilibrado → Rendimiento → Turbo → Eco. Batería/PD: Eco ↔ Equilibrado, saltando perfiles no disponibles. Si el perfil activo no está permitido se selecciona el siguiente permitido al pulsar; no se fuerza cambio sin pulsación. Las funciones de disponibilidad y escritura son distintas: se conserva el margen de Turbo >=50% y Eco sin CA convencional >=30% (guardas de nuestra aplicación, no límites OEM; se extiende la guarda Eco a PD). Si no hay alternativa elegible no se escribe ni muestra un perfil falso. Se cancela si cambia la fuente o el perfil previo entre lecturas. Se verifica dos veces tras escribir. La ruta PD es portado de la política UI observada, no prueba previa de escritura HID bajo PD. La envolvente V5 original CA y >=50% sigue disponible en `cycle_profile_on_ac`; no se usa para el botón normal.

## Preferencias y eventos

`HardwarePreferences` representa elecciones explícitas, opcionales y separadas del archivo OSD. Incluye perfil, ventiladores, RGB, temporizador, batería, USB, LCD y MUX. El codec rechaza valores fuera de rango, entradas duplicadas y máscaras superpuestas. Guardar no escribe hardware; cargar no reenvía ajustes. La futura aplicación consultará estados y solicitará cambios explícitos por las APIs correspondientes. No se implementa inicio automático todavía.

Runtime mantiene una sola espera bloqueante opcional COL06. Al suspender, cancela la espera y libera suscripciones; al reanudar vuelve a abrirlas. Las fuentes fallidas informan error por separado. Raw Input y callbacks se procesan en el hilo del host. En cambio de alimentación se emite `SessionChange::PowerChanged`; el host puede refrescar la lista mediante `read_power` y `profile_available`. No hay reintentos periódicos. Una escritura ya en curso puede tardar en terminar antes de liberar el worker; no se promete cancelación instantánea de una transacción del firmware. No se valida esta ruta física hasta ejecutar el nuevo binario Windows.

## Recursos y telemetría

`graphic_catalog` contiene las 33 rutas exactas del archivo original; `profile_icon` expone iconos de los cinco perfiles. `missing_graphic_assets` verifica archivos locales. `osd_asset` y `missing_osd_assets` conservan las 91 rutas. No se redistribuyen PNG/SVG/ICO de Acer. OSD: referencia 1000 ms, 2% de altura, centrado; no hay registro bruto recuperado de posición/duración. La medición visible referida anteriormente (2560×1600, X1192 Y34, caja 176×126; recurso 178×128) es referencia histórica sin certificación independiente.

Sensor auxiliar 0301 disponible por opción de consulta, etiqueta no clasificada; no se atribuye a componente físico. PL1/PL2, GPU power limits y memoria HWiNFO permanecen como referencia estática. No se calcula reloj efectivo a partir de PDH ni se afirma D3cold. DXGI/WDDM conserva la agrupación por LUID; validación con GPU NVIDIA activa pendiente. No se han recuperado trazas de modo Direct o el orden físico exacto de los bits de zona, pese a pruebas RGB completas confirmadas por el usuario. No se generan animaciones en software ni se modifica el destello de perfiles.

## Validación v0.4.2

Nueve suites portables (CMake/CTest, Release): protocolos, iluminación, configuración, alimentación/OSD, referencias, botones, módulos, protocolos recuperados y consolidación. La nueva suite cubre políticas de las tres fuentes, saltos en ciclo, guardas, 33 recursos y roundtrip/rechazo del codec de preferencias. Las pruebas offline no ejecutan Win32, HID, WMI ni hardware. Ver TEST_RESULTS.txt para salida real. Compilación MSVC x64 y validación física siguen pendientes. Los documentos previos se mantienen como historial; la matriz TRAZABILIDAD prevalece.
