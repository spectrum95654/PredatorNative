# Decisiones

- Preservar las funciones investigadas, incluso si no se recuperó el protocolo completo del portado.
- No alterar firmware, BIOS, tablas térmicas ni drivers. No replicar los servicios Acer.
- Descartados destello RGB estético, persistencia RGB previa a Windows, BlueLight Shield.
- Recursos originales se mantienen en local y no se incorporan al repo público sin autorización.
- OSD por eventos y diagnósticos explícitos; no forzar GPU dedicada para monitorizarla.
- No confundir comando confirmado por relectura con prueba de efecto físico o persistencia.

- v0.4.3: se descartan utilización/frecuencia CPU, utilización RAM, utilización GPU, VRAM dedicada/compartida y contadores PDH/WDDM. Se mantienen temperaturas, RPM, batería y referencias experimentales. Objetivo aspiracional 2 MiB de RAM privada residente en reposo; medir antes de afirmar.

- v0.4.4: conservar el código retirado en `backup/monitorizacion/`; excluirlo de la compilación, CI y paquete binario principal.
