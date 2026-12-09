# v0.4.3: control avanzado, monitorización mínima

Decisión del usuario: retirar utilización y frecuencia CPU, utilización RAM, utilización GPU y memoria gráfica dedicada/compartida. La prueba V2.1 histórica (incluida la fase ACTIVA del 8/12/2026 20:22:47) permanece como evidencia, no como requisito del producto. En esa fase: 270/270 motores por muestra, Intel 8/9/9 %, NVIDIA 0/0/0 %, VRAM NVIDIA 0, compartida 262144 bytes, temperatura 38/N/D/N/D, PDH 1044 MHz reportados. No demuestra actividad NVIDIA bajo carga ni D3cold. No es necesario continuar esas investigaciones para el alcance actual.

- `predator_telemetry`: solo referencias DDR5 constantes, sin PDH, WMI ni consultas de memoria. `memory-info` conserva los datos HWiNFO.
- `predator_graphics`: comprobación puntual de disponibilidad de la NVIDIA antes de seleccionar MUX exclusivo. Reutiliza exactamente la comprobación WMI previa del MUX, sin DXGI, contadores WDDM ni monitorización.
- `predator_protocol`: parser histórico WDDM trasladado a pruebas únicamente. Se conserva su prueba, pero no se enlaza en el ejecutable de producción.
- `predator_sensors`: temperaturas/RPM sin cambios; la consulta de temperatura GPU sigue siendo explícita (puede afectar estado energético). En reposo sin interfaz no hay necesidad de consultar sensores periódicamente.
- `predator_profiles`: referencias originales PL1/PL2 y límites de potencia GPU sin cambios, no son valores instantáneos.
- Se retiran comandos `cpu`, `graphics`, `graphics-overview` y `memory-inventory`. `graphics-assets-check` sigue existiendo: comprueba recursos gráficos, no GPU.
- Las otras funciones, los 13 OSD, los 26 módulos, las protecciones y los documentos históricos se mantienen. No se cambia la implementación de RGB ni OSD en este recorte.

## Objetivo de memoria

C++17/Win32 AMD64, no migración a C puro. Objetivo aspiracional de 2 MiB de working set privado en reposo con interfaz cerrada y todos los eventos requeridos activos. No es un límite ni una medición. Medir también working set total, private bytes, CPU e hilos; no confundir métricas. COM/WMI/Core Audio/WIC pueden añadir memoria aunque no haya sondeo. Medir después de iniciar, tras mostrar OSD y tras suspensión/reanudación. No recortar working set artificialmente ni desactivar funcionalidades para maquillar el resultado. La aplicación definitiva todavía no existe y MSVC/Windows no está disponible en esta prueba.

## Validación

Compilación portable CMake Release y CTest: 10 suites. No hay validación MSVC ni física nueva. Ver TEST_RESULTS.txt. Los documentos PORTADO_040/041/042 son históricos.
