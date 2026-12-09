# Validación

Fuente de verdad histórica: FEATURES.md y portado_v020.md. No se repiten pruebas anteriores de ingeniería inversa.

GetACStatus: solicitud `A0 00 A0 00 00 03 00 00 ...`; respuesta `A0 00 E0 00 00 03 FF XX ...` del script AcerEC_Prueba_Persistencia_Completa_V2/V3. En pruebas históricas XX=01 CA convencional; 00 batería o adaptador no reconocido (65 W no cargó); 04 USB-C PD reconocido (100 W cargó). No inferir vatios desde XX ni afirmar diferencia entre desconectado y PD no reconocido. Win32 aporta estado de batería.

Pruebas locales: CTest portable (protocols, lighting, config, power_osd, reference, buttons). No ejecutan código Win32 ni escritura. Desde v0.5.1 GitHub Actions compila únicamente PredatorRGB con MSVC x64 Release; las pruebas portables se ejecutan por separado. La ejecución física se realiza después, manualmente. No se ha ejecutado GitHub en esta sesión. Los archivos originales de OSD recuperados no se incluyen en el ZIP público del código.

V0.3.2: 6/6 suites portables pasaron (CMake Release, GCC/Linux). Incluyen ciclo, política CA, filtro de reportes y callbacks simulados. No prueban el HID nativo ni la detección física del botón Predator.

V0.4.1: ocho suites CTest portables (incluye recovered y modular) ejecutadas en Release GCC/Linux. Ver PORTADO_041.md para evidencias recuperadas, estados reales y límites de compilación y prueba.
