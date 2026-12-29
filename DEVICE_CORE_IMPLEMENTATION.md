# Dispositivos — implementación Device Core

Esta actualización inicia la evolución del apartado de dispositivos a un inventario unificado, conservando los proveedores nativos de Windows y preparando el modelo común para futuros proveedores de Linux. También incorpora los tres parches RGB del paquete aportado y corrige el parámetro `LPARAM l` en `bluetooth_popup.cpp` que causaba el error C2065 del registro de CI.

## Arquitectura incorporada

- `apps/PredatorSettings/controls/devices/core/device_core.hpp/.cpp`: modelo independiente de Windows (`DeviceRecord`, categoría, transporte y estado) y `Registry`.
- `Registry::replace`: normaliza la identidad sin distinguir mayúsculas/minúsculas, elimina duplicados exactos y calcula altas, bajas y modificaciones.
- Los proveedores Windows completan el modelo común y la vista consume el snapshot registrado.
- La vista mantiene once grupos, pero ya no es propietaria de la identidad del hardware.

## Datos detectados

| Categoría | Datos añadidos o mejorados |
|---|---|
| COM | Puerto, fabricante, controlador, hardware ID, Container ID, ubicación y código de problema PnP. |
| USB | Identidad PnP, fabricante, versión del controlador, hardware ID, Container ID, ubicación y problemas del nodo. Se conserva el filtrado de interfaces compuestas y la exclusión de hubs/controladores. |
| Bluetooth | Dispositivos autenticados/recordados y conectados; el estado distingue conectado de emparejado-desconectado. |
| Pantallas | `QueryDisplayConfig`, nombre amigable, ruta de dispositivo, resolución y frecuencia; fallback a `EnumDisplayDevices`. |
| Audio | Entradas, salidas y dispositivo predeterminado mediante el `Audio::Session` existente. |
| Red | Adaptadores activos e inactivos, tipo, IPv4, MAC, velocidades de enlace y SSID/calidad para Wi-Fi a través de `wifi_popup::link_summary`. |
| Almacenamiento | Discos físicos consultados con `IOCTL_STORAGE_QUERY_PROPERTY` y volúmenes lógicos separados con GUID de volumen, letra, etiqueta y espacio libre/total. |
| USB4 / Thunderbolt | Se conserva el criterio de detección de `USB4DEVICEROUTER` y se incorporan los metadatos comunes. |
| Impresoras y escáneres | Clases PnP `Printer` e `Image`; los dispositivos de imagen con servicio `usbvideo` se clasifican como cámaras. |
| Cámaras y webcams | Clase PnP `Camera` y dispositivos que usan el servicio UVC `usbvideo`. |
| Teclados y ratones | Clases PnP `Keyboard` y `Mouse`; se excluyen las interfaces HID genéricas para evitar llenar el inventario con colecciones internas. |

## Actualización y rendimiento

- Los callbacks de Configuration Manager e IP Helper no enumeran dispositivos ni realizan trabajo costoso; solo marcan categorías pendientes y publican un mensaje.
- Las notificaciones se agrupan con un debounce de 250 ms en el hilo de la ventana.
- Un cambio de red actualiza solo Red; un cambio de pantalla actualiza solo Pantallas; los cambios PnP actualizan las categorías de hardware afectadas.
- Si el snapshot no cambia, no se destruyen ni reconstruyen las filas existentes.

## Presentación de Dispositivos conectados

La vista se rediseñó para que la información principal no dependa de tooltips ni del hover:

- Encabezado alineado a la izquierda con icono USB, título y total de dispositivos detectados.
- Encabezados de categoría con icono y contador.
- Cada dispositivo muestra nombre y una segunda línea de contexto/estado de forma permanente.
- Las filas son botones owner-draw con soporte de teclado; al activarlas expanden/contraen metadatos técnicos en dos columnas.
- Los metadatos expandidos incluyen estado, transporte, fabricante, Hardware ID, instancia, Container ID, ubicación, controlador, servicio, puerto y código de problema cuando existan.
- Se retiró la asignación de tooltips de esta vista.
- El panel conserva el scroll y calcula la altura en función de la fila expandida.

La vista sigue usando GDIEngine y el modelo `DeviceRecord`; no se introdujo un segundo toolkit ni una ventana paralela.

## Prueba portable

Se agregó `tests/device_core_tests.cpp`, enlazado al objetivo `predator_models` como `device_core_tests`.

En un entorno con el toolchain del proyecto:

```powershell
cmake --build build --config Release --parallel
ctest --test-dir build -C Release -R device_core --output-on-failure
```

La prueba portable del núcleo también se verificó en este entorno con GCC 14.2.0:

```bash
g++ -std=c++17 -Wall -Wextra -Wpedantic \
  -Iapps/PredatorSettings \
  tests/device_core_tests.cpp \
  apps/PredatorSettings/controls/devices/core/device_core.cpp \
  -o device_core_tests
./device_core_tests
```

## Alcance que queda pendiente

Esta entrega no pretende dar por terminada toda la experiencia de administrador de dispositivos. Queda pendiente:

1. Panel de detalles seleccionado y búsqueda/filtros interactivos.
2. Inventario Bluetooth LE integrado directamente en este panel mediante el watcher WinRT compartido; el panel conserva el inventario clásico recordado/conectado.
3. Actualización PnP aún más selectiva por clase/Container ID, en lugar de refrescar el conjunto de categorías PnP.
4. Proveedores Linux (`udev`, BlueZ/D-Bus, PipeWire, netlink/NetworkManager y DRM/KMS).
5. Pruebas en hardware real para dispositivos compuestos, hubs, USB4, monitores múltiples, VPN y almacenamiento extraíble.

El nuevo `Device Core` es multiplataforma; los proveedores de detección de esta entrega siguen siendo específicos de Windows.
