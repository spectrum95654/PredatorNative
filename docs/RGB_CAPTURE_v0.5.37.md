# Evidencia RGB — PHN16-73, 10/12/2026

Fuente: AcerHID_20261210-081642.zip, registros SYSTEM_AcerECKeyboard y SYSTEM_AcerECLightbar, y Pruebas.csv del usuario. Las líneas de SetLightingDeviceUpdateReport contienen diez bytes; A4 es el identificador del reporte documentado por el análisis anterior. Ejemplos exactos (hex):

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

## Formato

`rgb_version=2`, líneas `mode=dispositivo,efecto,brillo,velocidad,dirección,R1,G1,B1,...,R4,G4,B4` y `active=dispositivo,efecto`. Dispositivos 0/1/2, modos lógicos según `LedEffect`; colores no editables normalizados a cero en el archivo. El formato anterior se ignora, sin escritura automática ni migración. No se altera la configuración independiente de Hotkeys. Las pruebas del protocolo y persistencia son portables, no pruebas físicas.
