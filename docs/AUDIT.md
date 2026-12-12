# Auditoría técnica — PredatorNative v0.5.79

Base: ZIP completo v0.5.78, comparado por contenido. Autor: Abel Elias Ledo Amachi.

## Puntos 93–96

- Gráfica Win32/GDI: CPU naranja, GPU azul, sistema verde; indicadores verticales, etiquetas en filas distintas y marcadores de porcentaje. Los porcentajes sólidos son solicitudes aceptadas por WMI, no mediciones RPM; el punto hueco representa la curva. Temperatura ausente = raya, nunca 0 °C inventado. El sistema solo es informativo.
- Con Térmico activo, el worker publica una instantánea compacta de temperaturas y porcentajes mediante propiedades de su ventana Win32. La GUI visible refresca la instantánea una vez por segundo y no duplica los GET del controlador. La antigüedad de 5 s afecta únicamente la presentación; no desactiva el control. El sensor de sistema (0x0301) se consulta solo con Térmico visible. Los sensores seleccionados se consultan a la cadencia de control existente. Si Térmico está OFF, la GUI visible consulta los tres sensores aproximadamente cada 2 s mediante una tarea breve de solo lectura, sin SET. Al ocultar/minimizar la página se cancela su temporizador y no se inicia otra tarea; una lectura ya en vuelo puede finalizar. No se añade ningún proceso ni servicio.
- Se sustituye el selector de canales por switches CPU AUTO / GPU AUTO. Persistencia por perfil compatible con la máscara previa: 0 ambos AUTO, 1 curva CPU, 2 curva GPU, 3 ambas curvas. Perfiles nuevos usan ambas curvas; los anteriores conservan su máscara. Cambios durante ON se guardan y se envían al worker por mensaje, sin relanzarlo. Con ambos AUTO, el worker espera eventos; solo monitoriza cuando la GUI visible lo solicita.
- Máscara efectiva = curvas seleccionadas intersectadas con sensores válidos. Si la GPU pierde telemetría, la CPU conserva su curva y la GPU pasa a AUTO; al regresar la telemetría se recupera la curva GPU si su switch está OFF. Mismo criterio para CPU. Si faltan ambos sensores seleccionados, AUTO temporal, sin apagar ON. No se reenvían SET sin cambios. Si se retira un canal manual, el protocolo conocido requiere liberar el modo anterior con AUTO y reprogramar la máscara restante; existe una pausa de transición de 1 s ya utilizada en Refrigeración. Al añadir un canal se conserva la caché del otro. Se consulta el modo antes de escrituras y de recuperación desde AUTO para respetar una intervención externa; una intervención del firmware mantiene la pausa hasta OFF/ON. No se ha demostrado todavía la transición física de todas las combinaciones.
- No se cambian perfiles de rendimiento, RGB, Hotkeys, Refrigeración ni las recuperaciones por fallo real de v0.5.78. No se reintroducen umbrales 65/75/80 °C ni eventos de suspensión específicos.

## Validación efectuada

GCC Debug, 13/13 pruebas portables aprobadas. Clang Debug ASan/UBSan, 13/13 aprobadas. Se prueban máscaras 0–3, telemetría válida/ausente, persistencia, compatibilidad con configuraciones previas, reglas de liberación de canal, empaquetado de instantánea, cuantización, histéresis y SET solo ante cambios. Estas pruebas no compilan la GUI Win32 ni ejecutan el controlador WMI real.

## Pendiente de aceptación física

Compilar con MSVC x64/Windows SDK. Verificar los cuatro estados de switches, cambios con Térmico ON, desaparición y retorno de GPU, ausencia de sondeo en segundo plano con ambos AUTO, actualización de los tres indicadores, DPI y chasquidos. Probar inicialmente sin carga exigente y con curvas conservadoras. No se certifica protección térmica autónoma del firmware. Si cambia el modo de forma inesperada, el worker no compite con él. No se asegura eliminación de chasquidos.

## Diferencias exactas respecto a v0.5.78

- Total: 123 archivos. Modificados: 11. Nuevos: 0. Eliminados: 0.

- `CHANGELOG.md`
- `CMakeLists.txt`
- `README.md`
- `apps/PredatorSettings/main.cpp`
- `apps/PredatorSettings/thermal_model.hpp`
- `apps/PredatorSettings/thermal_panel.hpp`
- `apps/PredatorSettings/thermal_runtime.hpp`
- `docs/ARCHITECTURE.md`
- `docs/AUDIT.md`
- `docs/USER_GUIDE.md`
- `tests/thermal_safety_tests.cpp`
