# Protocolos de hardware

Referencia de investigación: PHN16-73, BIOS V1.28. La versión no es un filtro del programa. No se ha verificado físicamente PHN16-72 ni PHN16S-73. La fuente normativa de la implementación es el código de transporte y protocolo de esta versión.

| Interfaz | Comportamiento |
|---|---|
| Acer EC HID 1025:174B | Colección FF05, Usage 1, reportes de 65 bytes; A0 para brillo/temporizador del teclado y modos de rendimiento. |
| Botón de perfiles | COL06; reporte de evento 04 85 FF. |
| Botón Predator | Raw Input, E0 75; abre la GUI. |
| ENE 0CF2:5130 | FF5A, Usage 1, Feature 11 bytes; A1 destinos, A2 selección, A3 capacidades, A4 escritura. |
| WMI Acer | Firmas verificadas por el código antes de invocar métodos; no se presupone soporte universal. |
| Batería | API nativa de batería, con lecturas WMI cuando corresponden. |

Brillo real del teclado: A0 (0/25/50/75/100). GET `A0 00 A0 0A 00 02 02 00 ...`; respuesta `A0 00 E0 0A 00 00 02 01 00 XX 00 1E 00 FF ...`; SET `A0 00 A0 0A 00 01 02 01 00 XX 00 1E 00 ...`. La lectura valida el formato y el valor antes de utilizarlo. A4 configura los efectos y colores; no hay lectura A4 validada. El brillo de botón y tapa se conserva como valor configurado, no como lectura física. No se implementa el destello de perfiles. Se conservan las guardas de alimentación y las comprobaciones de perfil en ventiladores.

A1 admite subconjuntos de destinos conocidos en operaciones individuales; si un destino solicitado no existe, la transacción falla antes de escribir A4. La restauración automática omite los destinos ausentes de una lista A1 válida; no omite respuestas A1/A3 inválidas. Las operaciones explícitas mantienen la prevalidación estricta de todos los destinos solicitados. A3 valida zonas y efectos. No se habilitan automáticamente protocolos no reconocidos.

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

Teclado 08:19:35: OpenRGB reenvía dos lotes iguales de cuatro zonas al volver de Estático a Directo. La aplicación propia envía un lote de cuatro, no dos; reducción de una sola zona pendiente de prueba. Botón y tapa: máscaras 01 para Directo y 00 para Estático y dinámicos; el modelo interno usa máscara lógica 1 para validar y evitar solapamientos. El ID Directo 12 es exclusivamente software, nunca se transmite como modo 0C. 06 se rechaza. Para Respiración de tapa se usa la trama sin RGB observada a las 08:23:49, pues el usuario indica que el color editable no tiene efecto; a las 08:24:00 Acer también envió cian. Las cinco animaciones de teclado restantes no fueron recapturadas; mantienen los parámetros de la rama anterior. La equivalencia física de todas las combinaciones de brillo/velocidad no está probada. Brillo cero conserva la política anterior de apagado condicionado por capacidades del botón; nunca se usa modo 01 para apagar zonas del teclado.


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
