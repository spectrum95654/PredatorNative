# Desarrollo y compilación

## Windows AMD64

Requisitos: Visual Studio 2022 con C++ de escritorio y Windows SDK; CMake 3.21 o posterior. No se admiten x86/ARM64. Desde la raíz:

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DPREDATOR_BUILD_TESTS=ON
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

Los ejecutables se generan en `build/Release`. CMake es la fuente única de la versión de los recursos y ejecutables. Release usa /MT, /Gy, /Gw, /OPT:REF y /OPT:ICF. LTCG no se ha habilitado sin comprobarlo con MSVC. GitHub Actions ejecuta las pruebas portables, compila AMD64, ejecuta las pruebas de modelos y protocolos bajo MSVC, registra DLL importadas y verifica encabezados PE y versiones. Los flujos no se han ejecutado localmente.

## Pruebas portables

```sh
cmake -S . -B portable -DPREDATOR_PROTOCOL_TESTS_ONLY=ON -DCMAKE_BUILD_TYPE=Release
cmake --build portable --parallel
ctest --test-dir portable --output-on-failure
```

No verifican GUI, WMI, HID, instalador ni eventos reales. Véase [auditoría](AUDIT.md) para resultados y límites. Las pruebas físicas deben realizarse primero con lecturas y después con cambios compatibles, con alimentación adecuada; no se recomienda modificar MUX ni ajustes desconocidos solo para probar.

## Medición Windows pendiente

Comparar v0.5.68 y v0.5.69 bajo las mismas condiciones (sin servicios Acer, mismo perfil, mismo estado de alimentación). Medir GUI cerrada y abierta, memoria privada y working set, CPU acumulada durante 60 s, número de hilos y handles, tamaño PE y latencia de inicio. En Visual Studio Developer PowerShell, `dumpbin /dependents` permite inspeccionar DLL importadas. Registrar advertencias /W4 y ejecutar análisis estático MSVC antes de distribuir.
