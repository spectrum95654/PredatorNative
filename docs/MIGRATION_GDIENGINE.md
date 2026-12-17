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
