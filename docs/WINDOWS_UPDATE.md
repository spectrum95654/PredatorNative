# Windows Update Hide

## Integración

Windows Update Hide vive en el módulo **Sistema** de PredatorNative. El botón abre un panel flotante GDIEngine anclado al propio botón; no crea otra ventana principal, proceso, servicio, tarea programada ni módulo de navegación.

La interfaz contiene filtros de todas las actualizaciones, disponibles y ocultas; búsqueda por nombre, KB, fabricante, proveedor, modelo o Update ID; selección múltiple; detalles y acciones para ocultar o restaurar.

## Arquitectura

- apps/PredatorSettings/system/update/windows_update_popup.*: presentación Win32/GDIEngine y ciclo de interacción del panel.
- include/predator/windows/update/update_model.hpp: modelo de actualización independiente de WUA.
- include/predator/windows/update/wua/update_agent.hpp y src/windows/update/wua/update_agent.cpp: acceso a Windows Update Agent mediante COM.
- apps/PredatorSettings/system/settings/: botón, ubicación dentro de Sistema y apertura del panel.

La interfaz se apoya en gdi_engine::show_popup_panel. El motor mantiene el panel activo durante la interacción, gestiona Tab y Escape, descarta la ventana al pulsar fuera y restaura el foco al control que la abrió. El trabajo WUA corre en un hilo COM independiente y notifica a la interfaz mediante un mensaje de ventana; el hilo de UI no espera durante la búsqueda.

## Seguridad y límites

- Solo consulta la lista de actualizaciones y modifica el indicador WUA IsHidden de elementos seleccionados.
- No instala, descarga ni desinstala actualizaciones.
- Las actualizaciones obligatorias no se pueden ocultar; la protección existe tanto en la interfaz como en el backend WUA.
- La identidad se verifica con GUID/Update ID y número de revisión después de la operación.
- No cambia políticas globales, registro de Windows Update, servicios, tareas programadas ni configuración de Windows Update.
- No elimina SoftwareDistribution, DataStore ni DriverStore. La limpieza de caché no se ofrece en este panel porque no se puede demostrar que Windows Update esté inactivo.
- La cancelación se aplica a búsquedas WUA asíncronas. Una operación de ocultar/restaurar ya iniciada se deja terminar antes de liberar su contexto.

## Validación pendiente

La integración se ha realizado en main, pero no se ha compilado con MSVC ni probado en Windows durante esta entrega. Validar búsqueda, actualización de contadores, filtrado, selección múltiple, protección de obligatorias, ocultar/restaurar, verificación, cancelar, cierre durante búsqueda, foco con Tab/Esc/clic exterior y escalado DPI.
