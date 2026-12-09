# Matriz de evidencia del portado v0.2.0

Distinguir validación anterior en PowerShell de la validación del portado C++ (pendiente). Las siguientes referencias son nombres de archivos de investigación originales o resúmenes recuperados del chat; no se incluyen binarios Acer.

| Función | Evidencia | Puerto |
|---|---|---|
| MUX | Texto pegado(20261208-223250).txt: GetGamingMiscSetting(9) capacidad 7; Get(2), Set UInt64 0x0102/0202/0302, doble relectura | mux |
| Manual ventiladores | Texto pegado(20261208-183731).txt y (20261208-190033).txt: CPU 0xPP01, GPU 0xPP04; modo CPU 0x30001 -> 0x4300, GPU 0xC00008 -> 0xC100, ambos 0xC30009 -> 0xC300, AUTO 0x410009 -> 0x4100 | fans |
| Temporizador | AcerEC_Prueba_Temporizador.ps1: GET A0 00 A0 0A 00 02 02, SET A0 00 A0 0A 00 01 02 01 00 BR 00 TT 00; preserva brillo y estado activo | keyboard |
| Batería GET | AcerEC_Prueba_Persistencia_Completa_V3.ps1: BatteryControl.GetBatteryHealthControlStatus, uBatteryNo=1, uFunctionQuery=1, uReserved[2]={0,0}; uReturn[2] y uFunctionStatus[5] | battery/wmi |
| Batería SET | Resumen anterior recuperado: uBatteryNo=1, uFunctionMask=1, uFunctionStatus=0/1, uReserved[5] ceros. Firma escalar UINT8 para estado exigida por este puerto; si difiere, aborta. No se recuperó la captura original de escritura. | battery/wmi |
| Overdrive | Resumen anterior recuperado: SetGamingProfile 0x0001000000000010/0x10; GetGamingProfile(0) con respuestas 0x0001000001000000/0x0000000001000000 | display |
| USB | Resumen anterior recuperado: APGeAction.SetFunction (limit<<16)|(state<<8)|4, 0x0F/0x1F; GetFunction(4) uiOutput | usb |
| RGB estático | Puerto conservado de v0.1.1: formato públicamente documentado, A1/A2/A3/A4, ENEK5130. No se recuperó la traza exacta propia de las seis zonas. | lighting |
| Teclas especiales | No se recuperó el comando exacto | pendiente; no se inventa |
| Botón Predator independiente | No se recuperó redirección definitiva | pendiente; no confundir con COL06 |
| Efectos RGB | No se recuperaron IDs/parámetros exactos de todas las animaciones | pendiente |

Las operaciones del nuevo código verifican las firmas WMI antes de invocar, el modelo, aislamiento y alimentación, además de relectura cuando existe. Overdrive usa reconocimiento estricto de los valores recuperados: si hay otros bits activos se rechaza, no se enmascaran arbitrariamente. Manual: se configura consigna y se verifica antes de activar modo; el puerto incluye umbral conservador de 80 °C antes/después de escritura y recuperación AUTO de mejor esfuerzo si falla. No modifica tablas térmicas. El puerto no incorpora supervisión continua ni restaura todas las consignas anteriores; esta versión es para diagnóstico en reposo.

Pruebas offline: protocolos, iluminación, configuración. No sustituyen compilación MSVC ni ensayo físico. Los métodos COM necesitan que el hilo llamante tenga COM inicializado (`ComSession`). Los LUID son dinámicos. Estado físico de energía NVIDIA, lectura gráfica bajo carga, persistencia general y suspensión siguen pendientes de integración.
