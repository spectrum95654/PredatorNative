# Referencia experimental — PHN16-73 / BIOS V1.28

8 de diciembre de 2026, CA convencional, AUTO, reposo, servicios Acer detenidos durante la secuencia. No son valores en vivo, ni una garantía para otras BIOS, fuentes o equipos. HWiNFO se usó para CPU/RAM y nvidia-smi para GPU. No hay dependencia de estas herramientas en tiempo de ejecución.

| Perfil | PL1 estático/dinámico W | PL2 estático/dinámico W | NVIDIA Current Power Limit V3; V4 W |
|---|---|---|---|
| Eco | 130/45 | 160/50 | 90; 90 |
| Silencioso | 130/55 | 160/160 | 97.73; 93.61 |
| Equilibrado | 130/80 | 160/160 | 107.25, retorno 107.81; 107.61, retorno 106.49 |
| Rendimiento | 130/105 | 160/160 | 130; 130 |
| Turbo | 130/130 | 160/160 | 140; 140 |

CPU: tres muestras por fase, coincidentes. GPU: límites reportados, no consumos ni potencia combinada CPU/GPU.

## HWiNFO V5 RAM

2 módulos Micron MTC8C1084S1VC64BD1 K (SMBIOS), 16 GiB cada uno, 6400 MT/s configurados, 1100 mV configurados. Los dos estados observados en todos los perfiles:

| Nominal MT/s | Reloj MHz (min–max) | Ratio | Gear | CL/tRCD/tRP/tRAS | tRC/tRFC | CR |
|---|---|---|---|---|---|---|
| 4000 | 1994.8–1995.48 | 20 | 4 | 32/32/32/64 | 153/320 | 2T |
| 6400 | 3191.68–3192.384 | 32 | 2 | 52/51/51/102 | 153/510 | 2T |

VccCLK, VccDDQ y VccIOG: 0.8472 V reportados. No confundir con VDD/VDDQ de los DIMM. No hay evidencia de una frecuencia exclusiva por perfil.

| Perfil | Memory Clock MHz (muestras HWiNFO V5) |
|---|---|
| Equilibrado | 3191.968, 1995.48, 3192.192; retorno 3192.384, 1995.32, 3191.904 |
| Silencioso | 1995.24, 3192.096, 1994.88 |
| Eco | 3192.384, 3192.192, 1994.88 |
| Rendimiento | 1995.28, 1995.24, 3191.68 |
| Turbo | 1995, 1994.8, 3192.224 |

V5 Windows: 32189.4 MiB visibles; 9 procesos Acer, 191.6 MiB Working Set sumado y 88 MiB Private Commit al inicio, 0 en ambos contadores de esos procesos al detenerlos. Working Set suma páginas compartidas, no RAM física liberada.

Fuentes originales: `Texto pegado(20261208-191611).txt` (V3), `Texto pegado(20261208-192523).txt` (V4), `Texto pegado(20261208-193236).txt` (V5), secciones RESUMEN PL1/PL2, Current Power Limit, RESUMEN RAM y Memory Timings. Se conservan valores exactos para consulta, no se escriben MSR, TGP, voltajes ni timings.

API: `predator_profiles` expone `profile_reference()` (cabecera `profile_reference.hpp`); `predator_telemetry` expone `memory_states` y constantes de referencia (`memory_reference.hpp`). No asignan memoria ni abren dispositivos. Los comandos `profile-info` y `memory-info` no inicializan COM ni consultan hardware.

## Referencias adicionales con batería (transiciones, 8/12/2026)

Fuente: `Texto pegado(20261208-194251).txt`, RESUMEN TRANSICIONES. CA=0, perfil confirmado, muestras a +5 s y final.

| Perfil | PL1 estático/dinámico W | PL2 estático/dinámico W | GPU |
|---|---|---|---|
| Eco | 130/55 | 160/50 | No verificada |
| Equilibrado | 130/80 | 160/160 | No verificada |

En esa secuencia Eco con CA también mostró 55 W de PL1 dinámico, frente a 45 W en V3/V4. Se conserva la referencia CA de V3/V4, no un límite fijo garantizado. No hay referencia verificada de potencia para USB-C PD.
