# Matriz de referencia PHN16-73 (confirmada por Abel)

La ingeniería inversa ya validada no se reinicia. La implementación C++ todavía requiere compilación MSVC y ensayo físico.

| Funcionalidad | Investigación original | C++ v0.4.4 |
|---|---|---|
| Cinco perfiles | Validado | profiles; lectura y escritura |
| Ventiladores independientes | Validado | fans; AUTO/MAX/manual |
| Resolución 1% | Validado | fans, consigna 50–100% |
| Temperaturas y RPM | Validado | sensors |
| RGB teclado 4 zonas | Validado | lighting; estático y efectos A4 por capacidades |
| Logotipo exterior | Validado | lighting; estático y efectos A4 por capacidades |
| Botón de modos RGB | Validado | lighting; estático y efectos A4 por capacidades |
| Temporizador iluminación | Validado | keyboard; 0/30 s |
| Botón perfiles | Validado | buttons; COL06 04 85 FF, ciclo V5 con CA, Eco/Equilibrado batería/PD y callback OSD |
| Botón Predator | Validado por usuario | Raw Input E0 75, callback + IPC/instancia única |
| Batería 80% | Comando validado | battery; salud de batería; setter con firma recuperada y relectura |
| USB apagado | Comando validado | usb; lectura y escritura con firma comprobada y relectura |
| LCD Overdrive | Validado | display; lectura y escritura con firma comprobada y relectura |
| CA/batería/PD | Validado | power; HID GetACStatus + Win32 |
| MUX | Validado | mux; 3 modos |
| Imágenes OSD | Extracción completada | osd; 13 estados, 7 tamaños, importación local |
| Iconos y logotipos | Extracción completada | catálogo 19 SVG + 14 logos, importación local, sin GUI principal |
| CPU/RAM | Validado en PowerShell | Monitorización descartada; referencias históricas conservadas |
| GPU DXGI/WDDM | Lectura reposo y parser validados | Monitorización descartada; graphics solo comprueba NVIDIA antes de MUX; temperatura en sensors |
| Micrófono | Acción observada, evento de cambio de mute | audio: Core Audio callback + cambio de endpoint; falta ensayo nativo |
| Touchpad | Acción observada; registro no sigue estado | touchpad: suscripción APGeEvent ON/OFF; validación nativa pendiente |
| Caps/Num | Capturas y cambios de estado validados | keyboard: Raw Input por liberación, consulta estado del hilo; prueba en segundo plano pendiente |
| Efectos dinámicos RGB | Validados según usuario; IDs y rangos recuperados | lighting: A4, capacidades y límites |
| Teclas especiales | Eventos identificados | Raw Input y APGeEvent; runtime modular |

No se redistribuyen recursos propietarios en el código fuente. Ver docs/OSD.md.

Referencias experimentales CPU/RAM y GPU incorporadas en profiles/telemetry (ver ENERGY_REFERENCE.md). OSD: 13 estados disponibles; Runtime integra las fuentes portadas; validación física del nuevo código pendiente. Ver PORTADO_042.md y TRAZABILIDAD.md.
