# Informe de preparación M0.8.41 — campo interno de AndroidFileSearch
Fecha: 2026-11-13
Estado: análisis estático de solo lectura; todavía no se ha modificado código ni compilado una nueva versión.

## Base comprobada

- Biblioteca inspeccionada: ROW 13.5.2 ARM32 (libPVZ2.so).
- M0.8.40 identifica esa versión y ejecuta Native_GameAppInitialize.
- La fábrica en ELF VA 0x021a2fe8 devuelve el objeto 0x032b2570 en la ejecución M0.8.40.
- El objeto tiene vptr 0x02a9c640; la tabla empieza en ELF VA 0x0299c640.
- RTTI asociado a esa tabla contiene Sexy::AndroidFileSearch y Sexy::IFileSearch. Por tanto, la etiqueta de comentario «AndroidAsyncIOFileDriver factory» no coincide con el RTTI del objeto. El nombre del global del runtime no cambia esta evidencia de tipo.

## Fallo de M0.8.40

La entrada virtual situada en slot +0x14 apunta a 0x021a3b24. El desensamblado de esa función contiene:

~~~asm
0x021a3b4c  ldr r0, [r5, #0x84]
0x021a3b50  ldr r1, [r0]
0x021a3b54  ldr r1, [r1, #0x58]
0x021a3b58  blx r1
~~~

El log M0.8.40 registra el salto nulo con LR=0x022a3b5c, r5=0x032b2570, r0=0 y r1=0. La función intenta usar el puntero almacenado en AndroidFileSearch + 0x84, que en ese momento vale cero. Este es el bloqueo inmediato demostrado; aún no se ha identificado el tipo concreto del objeto esperado.

## Setter y limpieza del campo

La vtable de Sexy::AndroidFileSearch contiene:

- Slot +0x08 → 0x021a30c4. Llama al helper 0x021a4eb8 y, si se cumple su condición, escribe cero en [this + 0x84].
- Slot +0x0c → 0x021a30e4. Recibe this en r0 y un parámetro en r1, escribe ese parámetro en [this + 0x84] y después llama al método virtual de slot +0x60.
- Slot +0x60 → 0x021a3104, función de inicialización que actualiza estado interno del objeto.

No se debe invocar el setter con un puntero inventado. Falta identificar quién lo llama en el arranque real y de dónde obtiene su argumento.

## Defecto de la vigilancia M0.8.40

maybe_watch_file_driver() en pvz2native/src/session.cpp armaba la vigilancia con:

~~~cpp
rt_::watch_arm(object, object + 32u, 128u);
~~~

Eso cubre [object, object+0x20) y deja fuera el campo investigado en object+0x84. El runtime permite vigilar una sola región por vez. La llamada se realiza después de boot_native_library() y antes de run_application_launch(), por lo que una vigilancia específica del campo puede observar la escritura durante el ciclo de vida posterior.

## Experimento recomendado para M0.8.41

1. Hacer copia de seguridad de session.cpp antes de cualquier cambio.
2. Mantener el arranque en perfil aislado, persist_saves=0, sin tocar el perfil de usuario.
3. Registrar el valor inicial de *(uint32_t*)(object+0x84).
4. Cambiar la vigilancia diagnóstica a [object+0x84, object+0x88).
5. Ejecutar un único arranque controlado y registrar las escrituras, su PC/LR y el valor escrito.
6. Correlacionar cualquier escritura con 0x021a30e4 (asignación) o 0x021a30c4 (limpieza).
7. Si no hay escritura, investigar el camino que debería llamar al setter; no fabricar ni inyectar el objeto.
8. Separar el diagnóstico del renderizado (screenMatrix no finita) y de los otros NULL CALLs.

## Estado honesto

- Primer Native_onDrawFrame: retornó en M0.8.40.
- Segundo Native_onDrawFrame: no retornó normalmente; se detuvo en el NULL CALL descrito.
- Menú original: no demostrado.
- Nivel completo y persistencia: no demostrados.
- No se han editado fuentes ni binarios durante esta sesión.

