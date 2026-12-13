# Protocolos de hardware

## Nota de v0.5.81

En 0.5.81 se elimina la consulta A1/A3 de cada escritura RGB para usar los destinos/capacidades ya conocidos. A0 conserva los campos de brillo/temporizador en la trama, confirma solo el solicitado. USB OFF conserva el byte histórico 30 en la trama, no como ajuste del usuario. Esperas largas de confirmación reducidas a 100 ms, sin cambiar restauración ni esperas cortas. Estas modificaciones requieren aceptación física; la descripción histórica no implica validación de la nueva secuencia.

Referencia de investigación: PHN16-73, BIOS V1.28. La versión no es un filtro del programa. No se ha verificado físicamente PHN16-72 ni PHN16S-73. La fuente normativa de la implementación es el código de transporte y protocolo de esta versión.

| Interfaz | Comportamiento |
|---|---|
| Acer EC HID 1025:174B | Colección FF05, Usage 1, reportes de 65 bytes; A0 para brillo/temporizador del teclado y modos de rendimiento. |
| Botón de perfiles | COL06; reporte de evento 04 85 FF. |
| Botón Predator | Raw Input, E0 75; abre la GUI. |
| ENE 0CF2:5130 | FF5A, Usage 1, Feature 11 bytes; A1 destinos, A2 selección, A3 capacidades, A4 escritura. |
| WMI Acer | Firmas verificadas por el código antes de invocar métodos; no se presupone soporte universal. |
| Batería | API nativa de batería, con lecturas WMI cuando corresponden. |

Brillo real del teclado: A0 (0/25/50/75/100). GET `A0 00 A0 0A 00 02 02 00 ...`; respuesta `A0 00 E0 0A 00 00 02 01 00 XX 00 1E 00 FF ...`; SET `A0 00 A0 0A 00 01 02 01 00 XX 00 1E 00 ...`. La lectura valida el formato y el valor antes de utilizarlo. A4 configura los efectos y colores; no hay lectura A4 validada. El brillo de botón y tapa se conserva como valor configurado, no como lectura física. No se implementa el destello de perfiles. Se conservan las guardas de alimentación de RGB y Sistema. Desde v0.5.74, los ventiladores no dependen del perfil ni de la fuente de alimentación.

A1 admite subconjuntos de destinos conocidos en operaciones individuales; si un destino solicitado no existe, la transacción falla antes de escribir A4. La restauración automática realiza transacciones independientes por destino. Un destino ausente o una respuesta inválida se reintenta de forma acotada sin impedir que se procesen los demás destinos. Las operaciones explícitas mantienen la prevalidación estricta de todos los destinos solicitados. A3 valida zonas y efectos. No se habilitan automáticamente protocolos no reconocidos.

## Evidencias históricas

Los resultados siguientes resumen la investigación previa, no una nueva validación física. Las afirmaciones experimentales conservan su condición original.

### Evidencia RGB — PHN16-73, 10/12/2026

Resultados históricos de la investigación RGB, resumidos aquí. Los parámetros de SetLightingDeviceUpdateReport contienen diez bytes; A4 es el identificador del reporte. Ejemplos (hex):

| Dispositivo/efecto | Reporte |
|---|---|
| Teclado Directo, zona 1 | `A4 21 02 64 00 00 FF 00 00 01 00` |
| Teclado Directo, zona 2 | `A4 21 02 64 00 00 FF FF 00 02 00` |
| Teclado Directo, zona 3 | `A4 21 02 64 00 00 00 FF 00 04 00` |
| Teclado Directo, zona 4 | `A4 21 02 64 00 00 00 00 FF 08 00` |
| Teclado Estático | `A4 21 02 32 00 02 FF 00 FF 0F 00` |
| Teclado Respiración | `A4 21 04 32 05 02 00 00 00 0F 00` |
| Teclado Neón | `A4 21 05 32 05 02 00 00 00 0F 00` |
| Botón Directo | `A4 65 02 03 00 00 FF 00 00 01 00` |
| Botón Estático | `A4 65 02 32 00 00 00 FF 00 00 00` |
| Botón Respiración | `A4 65 04 32 03 00 00 00 FF 00 00` |
| Botón Neón | `A4 65 05 32 03 00 00 00 00 00 00` |
| Tapa Directo | `A4 83 02 32 00 00 FF 00 00 01 00` |
| Tapa Estático | `A4 83 02 64 00 00 00 FF 00 00 00` |
| Tapa Respiración (sin color) | `A4 83 04 32 03 00 00 00 00 00 00` |
| Tapa Neón | `A4 83 05 32 03 00 00 00 00 00 00` |

Para la transición de Estático a Directo, PredatorNative envía un lote de cuatro zonas; la reducción a una sola zona requiere validación adicional. Los destinos auxiliares usan máscara 01 en Directo y 00 en Estático y efectos dinámicos. El modelo interno emplea máscara lógica 1 para validar zonas y evitar solapamientos. El identificador interno Directo (12) no se transmite como modo 0C; el modo 06 se rechaza. La respiración de tapa se configura sin parámetros RGB editables; se observó también una trama con cian, sin evidencia de que el color sea personalizable. Las cinco animaciones restantes utilizan parámetros previamente identificados; la equivalencia física de todas las combinaciones de brillo y velocidad continúa pendiente de validación. El apagado de los destinos auxiliares depende de las capacidades informadas; no se emplea el modo 01 para apagar zonas del teclado.

La consulta A0 0x0A devolvió respuestas idénticas de 65 bytes en siete estados (Estático blanco, Estático rojo, una zona verde, Directo, Respiración, Neón y Estático blanco final), con brillo 50 % y temporizador 30 s. Esta consulta no proporciona evidencia de lectura de color o efecto; no descarta otros subcomandos. Se conserva A0 como control exclusivo del brillo general del teclado y A4 para sus colores y efectos. El brillo de botón y tapa se configura exclusivamente mediante A4.


### Referencia energética histórica

#### Condiciones experimentales — PHN16-73 / BIOS V1.28

8 de diciembre de 2026, CA convencional, AUTO, reposo, servicios Acer detenidos durante la secuencia. No son valores en vivo, ni una garantía para otras BIOS, fuentes o equipos. HWiNFO se usó para CPU/RAM y nvidia-smi para GPU. No hay dependencia de estas herramientas en tiempo de ejecución.

| Perfil | PL1 estático/dinámico W | PL2 estático/dinámico W | NVIDIA Current Power Limit V3; V4 W |
|---|---|---|---|
| Eco | 130/45 | 160/50 | 90; 90 |
| Silencioso | 130/55 | 160/160 | 97.73; 93.61 |
| Equilibrado | 130/80 | 160/160 | 107.25, retorno 107.81; 107.61, retorno 106.49 |
| Rendimiento | 130/105 | 160/160 | 130; 130 |
| Turbo | 130/130 | 160/160 | 140; 140 |

CPU: tres muestras por fase, coincidentes. GPU: límites reportados, no consumos ni potencia combinada CPU/GPU.

## HWiNFO V5 RAM

2 módulos Micron MTC8C1084S1VC64BD1 K (SMBIOS), 16 GiB cada uno, 6400 MT/s configurados, 1100 mV configurados. Los dos estados observados en todos los perfiles:

| Nominal MT/s | Reloj MHz (min–max) | Ratio | Gear | CL/tRCD/tRP/tRAS | tRC/tRFC | CR |
|---|---|---|---|---|---|---|
| 4000 | 1994.8–1995.48 | 20 | 4 | 32/32/32/64 | 153/320 | 2T |
| 6400 | 3191.68–3192.384 | 32 | 2 | 52/51/51/102 | 153/510 | 2T |

VccCLK, VccDDQ y VccIOG: 0.8472 V reportados. No confundir con VDD/VDDQ de los DIMM. No hay evidencia de una frecuencia exclusiva por perfil.

| Perfil | Memory Clock MHz (muestras HWiNFO V5) |
|---|---|
| Equilibrado | 3191.968, 1995.48, 3192.192; retorno 3192.384, 1995.32, 3191.904 |
| Silencioso | 1995.24, 3192.096, 1994.88 |
| Eco | 3192.384, 3192.192, 1994.88 |
| Rendimiento | 1995.28, 1995.24, 3191.68 |
| Turbo | 1995, 1994.8, 3192.224 |

V5 Windows: 32189.4 MiB visibles; 9 procesos Acer, 191.6 MiB Working Set sumado y 88 MiB Private Commit al inicio, 0 en ambos contadores de esos procesos al detenerlos. Working Set suma páginas compartidas, no RAM física liberada.

Los valores de estas tablas son referencias históricas, no mediciones nuevas. No se escriben MSR, TGP, voltajes ni timings.

La referencia de perfiles utilizada por la interfaz está en [`profile_reference.hpp`](../include/predator/profile_reference.hpp). Las mediciones de memoria se conservan únicamente en estas tablas históricas; no forman parte de la aplicación.

## Referencias adicionales con batería (transiciones, 8/12/2026)

Condiciones históricas: CA=0, perfil confirmado, muestras a +5 s y final.

| Perfil | PL1 estático/dinámico W | PL2 estático/dinámico W | GPU |
|---|---|---|---|
| Eco | 130/55 | 160/50 | No verificada |
| Equilibrado | 130/80 | 160/160 | No verificada |

En esa secuencia Eco con CA también mostró 55 W de PL1 dinámico, frente a 45 W en V3/V4. Se conserva la referencia CA de V3/V4, no un límite fijo garantizado. No hay referencia verificada de potencia para USB-C PD.

## Validaciones adicionales del PHN16-73 (2026-12-11)

- `GetGamingProfile(0)` devuelve UInt64; `SetGamingProfile` usa UInt64 y devuelve `gmOutput` UInt32, cero en éxito. Windows habilitada: byte 3=1; bloqueada: byte 3=0. Escritura de bloqueo `0x00000002`, desbloqueo `0x01000002`. La captura mostró `0x0001000001000000` → `0x0001000000000000` → valor inicial, sin variar byte 6 de Overdrive. No se ha comprobado persistencia de este ajuste ni sincronización física Fn+Windows con una nueva lectura.
- `GetGamingSysInfo(0x0301)` reportó temperatura del sistema (38 °C en la captura). No se incorporan detección de máscara ni otros sensores.
- HID A0 protocolo 0.6: selectores de consulta 02, 03, 05, 06, 07. Con cargador principal de 330 W: 1, 1, 5, 0, 0; batería: 0, 0, 5, 1, 0; USB-C de 100 W: 0, 4, 5, 1, 0; USB-C de 65 W: 0, 0, 5, 1, 0. Windows detectó CA solo con el cargador principal y USB-C de 100 W. El valor 02 no es potencia medida ni prueba de carga efectiva. 06 indica restricción (usuario confirma Eco/Equilibrado); no reemplaza las guardas de batería. No se incorporan 02/06 a producción, para minimizar accesos y posibles chasquidos.
- Fn Lock `GetGamingMiscSetting(0x000F)` devolvió `0x01` en las tres lecturas; no se realizaron escrituras. Compatibilidad no demostrada.
- Control térmico manual: las operaciones conocidas cambian el modo de ventiladores; no prueban un refuerzo que mantenga la regulación autónoma del EC. Los diagnósticos WMI del PHN16-73 confirmaron SET independientes, persistencia de 40 s y de unos 53 s en una segunda prueba, y recuperación a AUTO al leer 86 °C. La protección autónoma del equipo se ha observado, pero no se atribuye a un componente concreto. La v0.5.74 habilita curvas para aceptación supervisada con guardas propias; no presupone protección autónoma ni validación de la integración nativa.
