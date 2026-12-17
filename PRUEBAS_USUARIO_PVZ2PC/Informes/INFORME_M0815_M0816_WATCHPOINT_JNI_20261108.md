# Informe M0815–M0816 — vigilancia de contexto y censo JNI
Fecha: 08/11/2026
Versión objetivo: Plants vs. Zombies 2 ROW 13.5.2 ARM32
Proyecto: PVZ2 PC Native

## Objetivo
Identificar quién inicializa el campo global leído durante el primer fotograma y comprobar si el puente JNI omite Resources_GetUserDataFolder. Se usaron instrumentaciones diagnósticas; no se escribió en la memoria del juego.

## Cambios de diagnóstico
- `pvz2native/src/session.cpp`: watchpoint de escritura en el rango cargado `[0x02b9a778, 0x02b9a7d8)`, correspondiente a la dirección ELF relativa `0x02a9a778`, activado antes de `boot_native_library` y por tanto antes de los constructores. Presupuesto: 128 escrituras.
- `pvz2native/src/dex/jni_env.cpp`: límite de impresión del censo JNI aumentado de 8 a 128 entradas para no ocultar métodos de baja frecuencia.
- Copias de seguridad locales previas en `PRUEBAS_USUARIO_PVZ2PC/SourceBackups/M0815`.

## Resultado M0815 — watchpoint
- Build Release x64 correcto tras corregir la referencia a `pvz2native::sym()`.
- SHA256 EXE: `A74DBC86A6F4DB6EFBC75AAB0C6BE87F6A3E8533CD58A5E26F9CE73E80CCE4DB`.
- SHA256 z.dll: `4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE`.
- En `.init_array[1178]` (entrada Thumb `0x02435b71`, cuerpo `0x02435b70`) el watchpoint registró dos escrituras: `0x02b9a7d4 = 0xffffffff` y `0x02b9a7d0 = 0xffffffff`.
- No se registró escritura sobre el campo candidato `0x02b9a794` en el rango vigilado.
- El campo candidato siguió en cero en los ocho puntos de lectura de la sonda de lifecycle.
- La primera llamada `Native_onDrawFrame[1]` registró el salto nulo en LR `0x02434271`; se repitieron los otros tres sitios nulos ya conocidos.
- El proceso de M0815 se detuvo manualmente tras recopilar más de 3.600 fotogramas de diagnóstico.

## Resultado M0816 — censo JNI ampliado
- Build Release x64 correcto.
- SHA256 EXE: `F3BE78C367745530BF5B716B57DF8FDB56341C0C0FF8BA3A682FF346060BDE07`.
- SHA256 z.dll: `4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE`.
- El censo inicial registró 85 métodos Java durante el arranque.
- `SexyAppFrameworkActivity.Resources_GetUserDataFolder` aparece una vez y sin la marca `UNHOOKED`; por tanto, sí se resolvió hacia el hook existente. También aparecen `Resources_GetAppSupportDataFolder` (1), `Resources_GetCacheDataFolder` (1) y `Resources_GetAssetFileInfo` (5).
- Varias llamadas de Glue/CSDK/Nimble sí figuran como no implementadas (por ejemplo `AndroidPlatform.privateFilePath`, `checkPrivateDirectoryExists`, `getApplicationVersion`, `generateUUID`, `getApplicationID`, entre otras). Su impacto en el bloqueo todavía no está demostrado.
- La sonda siguió leyendo cero en `0x02b9a794` antes y después del lifecycle.
- La primera llamada a `Native_onDrawFrame` volvió a registrar el salto nulo en LR `0x02434271` y los tres sitios nulos adicionales.
- Después, el host siguió ejecutando el bucle de frames: los registros llegan aproximadamente a `Native_onDrawFrame[47507]`; el heartbeat posterior muestra 27 imports y 5 llamadas JNI por fotograma, unos 4–6 ms en las muestras. Esto NO demuestra que haya menú ni jugabilidad.
- El proceso ya no estaba activo al hacer la comprobación final; no se registró la causa de su salida.

## Conclusión y límites
- Confirmado: el campo candidato `0x02b9a794` permanece nulo durante los puntos observados y el primer fotograma entra en una llamada nula.
- Confirmado: el constructor `.init_array[1178]` modifica al menos los campos `+0x58` y `+0x5C`, pero las escrituras registradas no son sobre `+0x1C`.
- Confirmado: `Resources_GetUserDataFolder` se invoca y está conectado al hook; la teoría de que ese método concreto nunca se registra o nunca se llama pierde fuerza.
- No confirmado: la clase exacta propietaria del campo `+0x1C`, quién debe asignarlo, si alguna instrucción de escritura no queda cubierta por el watchpoint o cuál de las llamadas Glue/CSDK no implementadas es relevante.
- No se ha escrito un puntero artificial, no se ha alterado el OBB ni se ha declarado resuelto el fallo. No hay primera versión jugable todavía.

## Siguiente paso lógico
Seguir el flujo del campo `+0x1C` a partir de los xrefs y del constructor real; contrastarlo con el registro JNI completo y analizar las llamadas Glue/CSDK no implementadas solo cuando se demuestre relación con ese objeto. Mantener separados los fallos de renderizado y los otros tres sitios de llamada nula.


## Nota de limpieza de proceso M0816 — 2026-11-08

Al cierre documental, el PID principal M0816 (41816) ya no aparece. Windows todavía enumera un PID 40904 llamado pvz2native.exe, cuyo proceso padre registrado es 41816. La consulta devuelve ruta ejecutable y línea de comandos vacías, 0 hilos, 0 handles propios y memoria de 48 KB; tasklist muestra estado Unknown. Stop-Process devuelve Access Denied. No se debe afirmar que el proceso esté ejecutando el juego ni que se haya eliminado. La evidencia es compatible con un objeto de proceso terminado pero aún enumerado por el sistema; no se pudo confirmar el estado kernel definitivo. No seguir intentando terminarlo con operaciones destructivas. Revalidar en una sesión nueva antes de lanzar otro runtime.


## Verificación posterior de procesos — 2026-11-08
La enumeración posterior de Get-Process ya no encuentra ningún pvz2native.exe. Por tanto, el último estado observado no muestra procesos de prueba activos. La comprobación anterior del PID 40904 devolvió Access Denied, pero la entrada desapareció después; no se registró la causa exacta.
