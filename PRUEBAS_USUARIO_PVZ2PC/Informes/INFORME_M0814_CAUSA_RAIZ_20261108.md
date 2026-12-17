# M0.8.14 — diagnóstico del primer bloqueo nativo (2026-11-08)

## Objetivo
Identificar qué impide que ROW 13.5.2 llegue al primer fotograma funcional. La prueba no modifica recursos del juego ni inicializa punteros artificialmente.

## Instrumentación añadida
- Se añadió una lectura de solo diagnóstico en `pvz2native/src/diagnostics/guest_probe.cpp`.
- En el primer NULL CALL, el registro ARM32 indicaba `r10=0x02b9a778`; la función en ELF VA `0x02334234` obtiene el objeto desde `[r10 + 0x1c]`, es decir, slot de runtime `0x02b9a794`.
- Con base de carga `0x00100000`, el offset relativo del slot es `0x2a9a794`.
- La sonda imprime el valor del slot en los puntos de control existentes. No escribe ni corrige memoria del invitado.
- El nombre RTTI `N4Sexy24AndroidAsyncIOFileDriverE` está presente en el ELF 13.5.2. La llamada afectada usa una interfaz virtual con slots `+0x14`, `+0x10` y `+0x18`, compatible con una operación de archivo/recurso. La identidad exacta del slot global todavía requiere confirmar sus referencias y constructor: no se declara demostrada.

## Resultado de la prueba M0814
Runtime aislado: `PRUEBAS_USUARIO_PVZ2PC/Runtime/M0814Probe`.
Perfil separado: `M0814Probe`, con `persist_saves=0` y `network=none`. Se copiaron solo `global_save_data`, `global_save_data.hash` y `snapshot2.dat` desde el perfil de prueba anterior.

El slot `0x02b9a794` devolvió `0x00000000` en los ocho puntos:
1. antes de `WillFinishLaunching`;
2. después de `WillFinishLaunching`;
3. después de `LifecycleObserver`;
4. después de `WillBecomeForeground`;
5. antes de `Notify*`;
6. después de `Notify*`;
7. después de `DidBecomeActive`;
8. después de los primeros frames.

La superficie sí se crea: `Native_onSurfaceCreated` retorna. También retornan `Native_onSurfaceChanged` y `Native_applicationDidBecomeActive`. Al entrar en `Native_onDrawFrame[1]`, el juego vuelve a ejecutar `BLX r2` con `r2=0` en ELF VA `0x0233426e` (LR `0x02334271`). El frame 1 no retorna normalmente; el runtime detecta el stack incompleto. Persisten otros tres NULL CALL en `0x750bc4`, `0x855734` y `0x217791c`.

La ejecución de diagnóstico se detuvo manualmente tras capturar los registros; no se considera un cierre normal ni una prueba de jugabilidad.

## Descartes y límites
- El ELF informa `init_array=1202`; la prueba M0813 registró el retorno de los 1.202 constructores estáticos. Por tanto, omitir por completo `.init_array` no es la explicación principal.
- PopStudio 6.1, usando su lector RSB independiente y sin decodificar texturas, extrajo el OBB a 9.428 ficheros (~4,77 GB): 5.232 RTON, 1.578 PTX, 1.496 PAM, 689 WEM y 406 BNK, entre otros. El OBB no parece estar corrupto ni vacío.
- No se encontró `MAIN.PAK` como fichero extraído ni una referencia a `main.pak` en los XML extraídos. El runtime también registra `size("ASSET:main.pak") -> -1`. Es una discrepancia de recursos que debe investigarse, pero aún no se ha demostrado que cause el primer NULL CALL.
- No se ha probado que todos los cuatro NULL CALL tengan una única causa. El segundo, tercero y cuarto aparecen en contextos diferentes.

## Diagnóstico actual
**Bloqueo inmediato confirmado:** una interfaz/objeto global utilizado durante el primer frame sigue siendo NULL desde antes del lanzamiento hasta después de crear la superficie; el primer frame intenta llamar a una función virtual a través de ese objeto y se detiene en dirección cero.

**Hipótesis principal:** falta la creación o publicación de un servicio nativo de archivos/recursos, posiblemente `Sexy::AndroidAsyncIOFileDriver`, o la ruta de inicialización que debería proporcionarlo no se está ejecutando. El nombre de clase y la forma de la llamada son compatibles, pero falta probar el vínculo exacto entre el slot `0x2a9a794` y el constructor de esa clase.

Todavía NO sabemos por qué el objeto no se crea. No se debe solucionar escribiendo un puntero inventado ni saltándose la llamada nula.

## Siguiente división del trabajo
Estos son carriles de investigación asignables a agentes ficticios; no son agentes reales ejecutándose en paralelo.

- **Agente ELF/C++ — constructor y global:** confirmar la identidad de `0x2a9a794`, encontrar todas las lecturas/escrituras de ese slot, localizar el constructor de `AndroidAsyncIOFileDriver` y demostrar dónde debería publicarse. Entrega: dirección y función que escribe el puntero, o evidencia de que el slot es otro objeto.
- **Agente Android/JNI — secuencia de arranque:** reconstruir el orden real de llamadas Java de ROW 13.5.2 desde `onCreate` hasta el primer frame; comparar cada llamada con `engine/lifecycle.cpp` y hooks implementados. Entrega: callback ausente o prueba de que la secuencia ya está completa.
- **Agente VFS/RSB — recursos:** comparar el índice interno con PopStudio, resolver por qué `ASSET:main.pak` no aparece en la extracción y validar rutas/case/scheme. No tocar el puntero global. Entrega: lista concreta de recursos ausentes o confirmación de que MAIN.PAK es una ruta obsoleta/no aplicable.
- **Agente de integración — reproducción:** conservar el perfil aislado, ejecutar cada corrección candidata en una build separada y exigir que el slot deje de ser cero antes del primer frame. Entrega: comparación de logs antes/después.
- **Agente de render — rama independiente:** investigar screenMatrix, GLES y la imagen casi negra después de desbloquear el primer frame; analizar por separado los NULL CALL restantes.

Orden recomendado: ELF/C++ y Android/JNI en paralelo; VFS en paralelo como investigación secundaria; integración valida; render después. No hacer cambios de reparación hasta que exista evidencia de la función creadora y de la condición que impide ejecutarla.

## Build y artefactos
- Build Release x64: `BUILD SUCCESSFUL`.
- EXE M0814 SHA-256: `1BDD65FA142FF20F28796992B86EFDF8AB86DE4C0B3C8DB6219E723BE7B42C27`.
- `z.dll` SHA-256: `4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE`.
- `git diff --check`: exit 0 (solo avisos de conversión CRLF de Git).
- Estado global: **NO JUGABLE**. No se ha alcanzado menú ni partida real.
