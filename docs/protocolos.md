> Nota: documento histórico del puerto inicial. Ver portado_v020.md para las nuevas bibliotecas y limitaciones.

# Trazabilidad de la primera entrega

Las referencias son nombres de scripts de la investigación del usuario, no dependencias del proyecto ni archivos incluidos.

## Perfiles y botón

Fuente: `AcerEC_Prueba_Perfiles_V6_Completa.ps1`, `AcerEC_Prueba_Boton_Ciclo_V5.ps1`.

- HID COL01: VID 1025, PID 174B, UsagePage FF05, Usage 0001, Feature 65 bytes. Report ID A0.
- Lectura: `A0 00 A0 01 00 02 00 00 00 ...`, respuesta `A0 00 E0 01 00 <modo> ...`.
- Escritura: `A0 00 A0 01 00 01 <modo> 00 00 ...`. Relectura a 1 s y 1,5 s adicionales. Un ACK inesperado se informa aun cuando la relectura coincida.
- COL06: UsagePage 0088, Usage 0001, input 3 bytes, evento `04 85 FF`. La función de espera no implementa el ciclo; el ciclo será una política posterior, no parte del transporte.

## WMI Acer

`root\wmi`, instancia activa `ACPI\PNP0C14\APGe_0`. Los métodos de un solo parámetro comprueban CIM_UINT32 para consulta y CIM_UINT64 para escritura. Para estas firmas, uint64 se representa como BSTR decimal según la representación Automation de WMI. Se valida el byte bajo del RAW en consultas y cero exacto en escrituras.

Fuentes: `AcerEC_Prueba_Ventiladores_V2.ps1`, `AcerEC_Prueba_Ventiladores_V3_Individual.ps1`, `AcerEC_Prueba_Monitorizacion_V1.ps1`.

| Método | Entrada | Resultado / interpretación |
|---|---:|---|
| GetGamingFanBehavior | 0x09 | byte de comportamiento en bits 8..15 |
| GetGamingFanSpeed | 0x01 | ajuste CPU, no RPM |
| GetGamingFanSpeed | 0x04 | ajuste GPU, no RPM |
| SetGamingFanBehavior | 0x410009 | AUTO ambos; lectura 0x4100 |
| SetGamingFanBehavior | 0x820009 | MAX ambos; lectura 0x8200 |
| SetGamingFanBehavior | 0x020001 | MAX CPU; GPU AUTO; lectura 0x4200 |
| SetGamingFanBehavior | 0x800008 | CPU AUTO; MAX GPU; lectura 0x8100 |
| GetGamingSysInfo | 0x0101 | CPU °C |
| GetGamingSysInfo | 0x0201 | CPU RPM |
| GetGamingSysInfo | 0x0601 | GPU RPM |
| GetGamingSysInfo | 0x0A01 | GPU °C; cero N/D |

Sensores: `(raw >> 8) & 0xffff`. Se mantiene cero válido para RPM.

Fuente `AcerEC_Prueba_Persistencia_Completa_V3.ps1`: consultas RAW de `AcerGamingFunction.GetGamingMiscSetting(2)`, `GetGamingProfile(0)` y `APGeAction.GetFunction(4)` (salida `uiOutput`). Se evita interpretar o escribir estados sin recuperar la evidencia completa de cada función.

## Telemetría

Fuente: `AcerEC_Prueba_Monitorizacion_V2_1.ps1` y registros de V1/V2/V2.1. Se portan las cuatro rutas PDH CPU y las consultas WDDM de motores y memoria. La RAM se cambia deliberadamente a `GlobalMemoryStatusEx` (API nativa aún no probada en el equipo dentro de este proyecto). El parser admite motores sin etiqueta y agrupa por LUID, phys y engine; la utilización representa el motor más ocupado, no la suma de motores distintos. No se recortan valores superiores a 100%: son sospechosos y se informan. La cobertura se cuenta por captura. No hay fallback a cero si falta un contador.

DXGI identifica adaptadores y capacidades. No se crea dispositivo Direct3D. Las consultas de WDDM se realizan mediante COM en esta primera etapa para conservar la ruta validada; una ruta PDH GPU directa se evaluará posteriormente. Los identificadores LUID se descubren dinámicamente y no se codifican valores de la captura.
