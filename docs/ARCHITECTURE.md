# Arquitectura

26 bibliotecas estáticas; C++17, AMD64, MSVC /MT. protocol: codificación pura; wmi: COM; platform: identificación/alimentación y mutex; hid: transporte; profiles/buttons/fans/sensors: control; telemetry: referencias estáticas; graphics: comprobación NVIDIA solo para MUX; lighting: ENE; mux/battery/usb/display/keyboard: configuración; power: fuente eléctrica; osd: representación; events/audio/touchpad/resources/config/session/activation/controller: despacho, estado, recursos, preferencias y coordinación. El ejecutable diag solo prueba las APIs. Sin GUI principal, proceso residente, nuevos drivers ni servicio propio. No hay polling permanente. La API OSD necesita un host que procese mensajes; no inicia tareas en background por sí sola.


Botones: `predator_buttons` depende de `predator_profiles` y `predator_hid`. `button_logic.hpp` define eventos semánticos y callbacks; `profile_cycle.hpp` define el orden histórico y su política de alimentación. El OSD se comunica como `OsdState` (protocolo puro); el host llama a `predator_osd` en el hilo que procesa mensajes. La biblioteca de botones no enlaza directamente el renderer, no crea un proceso y no necesita conocer la aplicación. El proveedor físico de Predator es Raw Input (E0 75, VK FF, break 03), no COL06. Runtime coordina ambos, y el host conecta la activación a la ventana futura.

Ver PORTADO_043.md, PORTADO_042.md y TRAZABILIDAD.md para dependencias y limitaciones actuales. PORTADO_040.md es histórico.
