# PredatorNative v0.6.11 — continuidad de audio

Base: v0.6.10. GDIEngine v0.9.17 local para las pruebas portables; FetchContent continúa usando `main`. No se modifica el motor ni la lógica de suspensión ya validada por el usuario.

## Formato de salida

Se lee la propiedad documentada `PKEY_AudioEngine_DeviceFormat` del endpoint multimedia predeterminado mediante `IMMDevice::OpenPropertyStore`. Se interpreta el blob WAVEFORMATEX o WAVEFORMATEXTENSIBLE (PCM entero o IEEE float), validando tamaño, GUID de subtipo y alineación. La profundidad se expresa en bits válidos; la tasa PCM nominal es canales × bits válidos × frecuencia (no incluye relleno del contenedor; no es bitrate de archivo ni transporte Bluetooth). Un formato no admitido o no disponible muestra «—». Se conserva la fuente y el esquema de color secundario del motor, con etiqueta centrada en el hueco de 228 × 18 px a 96 DPI, sobre el slider y a la izquierda del engranaje. No se cambia el alto del panel Controles. El dato se almacena en la sesión visible; se actualiza al enumerar dispositivos, por notificación de formato y al regresar de Audio avanzado.

## Audio avanzado

Se eliminan los textos de aplicación, confirmación y experimental y se reduce el popup 22 px. Los errores de una solicitud de cambio se presentan mediante diálogo de GDIEngine. No se modifica la ruta privada de escritura, las comprobaciones de hashes, las licencias, la verificación posterior ni la restauración.

El worker recrea el administrador de sesiones después de aplicar sonido espacial y ante desconexión de formato/dispositivo/servidor. La generación de callback impide aceptar sesiones notificadas por un administrador anterior. La reconciliación da prioridad al identificador de instancia y usa el identificador estable únicamente para ordenar visualmente las filas; no restaura volúmenes antiguos a nuevas instancias. Las filas ausentes se conservan temporalmente y se deshabilitan mientras no exista sesión válida; desaparecen si no regresan. Una ventana acotada de 3 s, con una única enumeración al vencer, complementa los eventos. No se crea un temporizador periódico ni un nuevo worker residente. En un cambio real de endpoint se descartan filas del dispositivo anterior. Al aplicar una selección se bloquea temporalmente la escritura de los sliders de sesión; se reactivan cuando se dispone de valores válidos. Se evitan cambios de visibilidad y de presentación de botones redundantes.

## Validación

16/16 ejecutables de pruebas portables aprobados (CMake Release, GCC, GDIEngine v0.9.17 local). La nueva prueba cubre PCM 24/16/32 bits, 44,1/48 kHz, mono, contenedor de 32 con 24 válidos, blobs inválidos, reconciliación vacía/parcial/completa, caducidad y precedencia de instancia exacta.

Pendiente en MSVC/Windows: compilación completa, cambio entre OFF/Sonic/DTS con reproducción activa, comprobación de recuperación de sesiones y scroll, cambio de endpoint/auriculares, cierre durante aplicación, errores, contraste claro/oscuro y ajuste de texto en escalado 100 %. El comportamiento de aplicaciones que no reabren sus sesiones depende de ellas; no se fabrican sesiones ni se fuerzan volúmenes. No se afirma ausencia total de parpadeo sin ensayo real.

Referencias: https://learn.microsoft.com/en-us/windows/win32/coreaudio/pkey-audioengine-deviceformat ; https://learn.microsoft.com/en-us/windows/win32/api/audiopolicy/nf-audiopolicy-iaudiosessionevents-onsessiondisconnected
