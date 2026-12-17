# Migración GDIEngine v0.8.38

PredatorNative v0.5.92 — aplicar sobre v0.5.85

El ZIP de cambios debe extraerse sobre la copia base. Eliminar manualmente estas rutas obsoletas:
apps/PredatorSettings/profile_geometry.hpp
apps/common/color_picker.cpp
apps/common/color_picker.hpp
apps/common/color_picker_ids.h
apps/common/color_picker_model.hpp
apps/common/rounded_checkbox.hpp
apps/common/smooth_controls.hpp

No contiene binarios. Compilar con el flujo Windows x64.

Código de hardware sin cambios. Matriz CPU conserva los editores permanentes usando los controles comunes; no se reemplaza por DataGrid de edición temporal.

Validación: 13/13 tests portables; Windows pendiente.

## v0.5.93 — Auditoría y puntos de validación

**Motor:** continuar con FetchContent desde `https://github.com/spectrum95654/GDIEngine.git`, `GIT_TAG main`. Se reutilizan `WindowHeader`, `set_status`, `ColorPickerPanel::update_color`, dropdowns, sliders, tarjetas, iconos originales, widgets, cuadrícula y log. Las API nuevas requieren tener GDIEngine v0.8.40 en main.

**Ya existente y conservado:** cuatro modos de refrigeración, transición segura AUTO, calibración, restauración RGB A0/A4, validación de perfiles por fuente, monitor residente de micrófono/touchpad, settings en GDIEngineApps, tareas, widgets/OSD, redimensionamiento del motor. No se modifica el algoritmo de control térmico ni el protocolo EC.

**Verificar en Windows:** los seis apartados, recordar última pestaña solo en RAM, cambio claro/oscuro (incluido color picker), menús de 20 px y tamaño 40 × 20 de switches, selección RGB entre cuatro zonas sin recreación, telemetría GPU cuando NVML esté disponible, reproducción/captura de audio y control de radios. Los eventos de micrófono y el estado confirmado de touchpad llegan del residente, sin suscripciones adicionales. El estado touchpad llega del residente; la escritura directa todavía no está verificada y se abre la configuración de Windows para evitar escrituras no confirmadas. Los valores PL1/PL2 de PD reutilizan referencias de batería por solicitud; GPU y potencia CPU sin fuente confirmada quedan como —. Comprobar proyección, varios refrescos y equipo sin GPU activa. Probar ambas opciones del instalador, instalación/actualización y desinstalación protegida, registro y Ctrl+C.

**Pruebas:** 13 ejecutables portables compilados y ejecutados con g++ contra fuentes actuales y cabeceras GDIEngine v0.8.40; MSVC/Win32 y dispositivo PHN16-73 no disponibles en este entorno. No se ha publicado ni ejecutado el workflow remoto.


## v0.5.94 — Auditoría de los cuatro pendientes

- Base v0.5.93 y fuentes históricas v0.4.2 auditadas. El evento Fn de touchpad y el monitor/OSD de micrófono ya existen: mantenerlos. El módulo touchpad histórico no contenía un setter de firmware confirmado. La nueva escritura solicita la conmutación de Precision Touchpad por la vía de Windows (Ctrl+Win+F24) y verifica el parámetro de Windows del touchpad; no presupone que el bloqueo físico Acer se pueda cancelar con software. Comprobar en equipo real si Windows recibe el gesto sintético; si no, corregir el método sin reemplazar el evento Fn.
- DXGI por LUID y cálculo del motor GPU más ocupado recuperados del histórico; reemplazar contadores WMI por PDH. WDDM `D3DKMTQueryAdapterInfo` ADAPTERPERFDATA devuelve temperatura en décimas de grado y potencia en porcentaje, no vatios. [Referencia Microsoft](https://learn.microsoft.com/windows-hardware/drivers/ddi/d3dkmthk/ns-d3dkmt_adapter_perfdata). Validar la temperatura del adaptador NVIDIA activo y el resultado cuando está apagado. Sin abrir dispositivo D3D, sin extraer NVML. El sensor GPU Acer es respaldo cuando falla consulta WDDM, no se estima temperatura.
- Controles: icono Wi-Fi, Bluetooth, touchpad y micrófono en batería; sin bloqueo numérico/mayúsculas/desplazamiento. Batería sin icono de salud. Pantalla y audio en dos columnas. Rendimiento: CPU/GPU, RAM/VRAM en dos filas; temperatura CPU/GPU/sistema en una línea. Potencias CPU/GPU no presentadas sin fuente fiable; conservar potencia de batería. Iconos de audio reutilizados de EliteHotKeys mediante GlyphCanvas de GDIEngine. Sin HDR. DRR solo habilitable cuando Windows valida la ruta de pantalla interna y el modo; seleccionar un modo físico compatible (120 Hz o superior) antes de activar. Mantener resto de pestañas, temas, configuración y residente.
- No se modifica GDIEngine ni se empaqueta una copia: FetchContent apunta a main.
- Pruebas: 14/14 ejecutables portables pasan, incluidos análisis de LUID, motores, porcentaje VRAM, temperatura WDDM y estado combinado del touchpad. MSVC, hardware, cambios de frecuencia, OSD y aspecto requieren Windows. Sin publicación remota. Sin archivos eliminados respecto de v0.5.93.
