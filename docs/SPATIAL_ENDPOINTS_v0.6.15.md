# Sonido espacial por endpoint (v0.6.15)

Base v0.6.14. El Xiaomi Sound Outdoor admite cambios en Configuración de Windows según la prueba del usuario. PredatorNative ya no restringe la escritura al endpoint Realtek original. Requiere lectura válida, proveedores licenciados y visibles, estado simple activo con descriptor elegible o OFF normalizado, y coincidencia entre salida capturada y salida multimedia actual al procesar la orden. Se conservan las cuatro huellas SHA-256 de la ABI privada, verificación y restauración ante fallo. No se amplía el esquema binario admitido ni se alteran licencias.

Pruebas pendientes en Windows: conectar Xiaomi, abrir Audio avanzado, probar OFF → Sonic → OFF, probar otros formatos si están disponibles; alternar Realtek/Bluetooth y comprobar el destino. Probar USB si está disponible. Si el estado es distinto del esquema validado, sigue en solo lectura. Si falla una escritura, comprobar Configuración y recuperar estado inicial.

Las pruebas portables no ejecutan COM. Sin cambios en GDIEngine, sin polling nuevo y sin avisos de éxito.
