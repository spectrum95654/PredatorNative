# Respaldo de monitorización (no productivo)

Este directorio conserva la investigación retirada de PredatorNative v0.4.3. No existe dependencia desde el CMake principal, no se ejecuta automáticamente y no se copia al paquete binario de GitHub Actions.

- `v0.4.2/`: copias exactas de las unidades modificadas al retirar monitorización, incluyendo PDH CPU, memoria RAM, DXGI/WDDM GPU, memoria dedicada/compartida, parser, diagnóstico, MUX y CMake de referencia. Algunas contienen también funciones no descartadas: son copias históricas, no sustitutos directos de las versiones actuales.
- `scripts/`: scripts originales de monitorización V1/V2/V2.1, D3D11 y WebGL. No se ejecutan automáticamente; revisar sus requisitos antes de usarlos en el equipo.
- `tests/`: parser WDDM y sus pruebas portables retiradas de las pruebas principales.

## Recuperación

El respaldo v0.4.2 no es un proyecto autónomo: consultar sus archivos y portar selectivamente las funciones deseadas al código actual. Para reproducir v0.4.2 completa, usar el ZIP original. No sobrescribir automáticamente el árbol actual.

Para verificar el parser histórico por separado, desde la raíz:

```sh
cmake -S backup/monitorizacion/tests -B build-historical
cmake --build build-historical --config Release
ctest --test-dir build-historical -C Release --output-on-failure
```

Los resultados experimentales permanecen en `docs/PORTADO_043.md`, `docs/ENERGY_REFERENCE.md` y documentos de trazabilidad. La temperatura y RPM siguen en las bibliotecas activas. La prueba ACTIVA original no confirmó carga NVIDIA, D3cold ni frecuencia efectiva CPU.
