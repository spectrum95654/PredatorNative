# Energy Saver — v0.6.14

Prueba de referencia del usuario: build 26300.10253, CA conectada, batería 80 %. ON: EnergySaverState 2→1; OFF: 1→2; NTSTATUS=0. El interruptor nativo cambió visualmente. SystemStatusFlag permaneció en 0.

Se reproduce RtlPublishWnfStateData(0x41C6013DA3BC3075, nullptr, &DWORD, 4, nullptr), 1=ON, 2=OFF. Resolución dinámica; build >=26100 y preferencia reconocida. ABI privada sin garantía futura. Se lee HKLM\SYSTEM\CurrentControlSet\Control\Power\EnergySaverState, sin escribir directamente. GUID_ENERGY_SAVER_STATUS solo dispara relectura. Notificación del registro mientras Controles está visible; verificación única a 1500 ms si no coincide inmediatamente. Cancelación al ocultar. Cambios exitosos silenciosos; únicamente errores generan aviso.

Pendiente: MSVC y prueba integrada en CA y batería sola, cambios externos, tema y reapertura. Sin cambiar planes, umbrales, perfiles, luz nocturna ni suspensión. GDIEngine main conserva las APIs 0.9.19+.
