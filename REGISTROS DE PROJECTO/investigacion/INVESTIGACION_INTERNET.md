# Investigación en internet (proyectos parecidos y datos del juego)

Cada dato lleva su fuente. **Ojo con las licencias:** solo copiar código de proyectos con
licencia compatible con la nuestra (MIT). Los hechos sobre el comportamiento del juego o de
Android sí se pueden usar, pero escribiendo nuestro propio código.

## 2026-12-10 — Proyectos que ejecutan libPVZ2.so en PC

| Proyecto | Versión de PvZ2 | Estado que declaran | Licencia | Notas |
|---|---|---|---|---|
| [SrDicov/PvZ-2-RE](https://github.com/SrDicov/PvZ-2-RE) | 1.6.10 / 4.5.2 (ARM32), Reflourished 1.4.2+ (ARM64) | llega al menú en ARM32 | (sin revisar) | Mismo nombre que nuestra ventana ("PvZ 2: RE"): seguramente es el origen de nuestro código (commit `f2b366fc`). |
| [ea192000/PvZ2Native](https://github.com/ea192000/PvZ2Native) | 4.5.2 y **6.6.1** (con libNimble.so) | jugable | (sin revisar) | Eventos offline, `force_date`, logros. Releases de oct. 2026. "Online services: not implemented (deliberately offline)". |
| [virgenes/sprout](https://github.com/virgenes/sprout) | 1.6.10 / 4.5.2 | llega al menú | (sin revisar) | Escáner automático de firmas de funciones. |
| [oenderg/Reflourished-Darwin](https://github.com/oenderg/Reflourished-Darwin) | Reflourished 1.5.0 (mod basado en PvZ2 moderno, ARM64) | **jugable** en Mac/iOS/Windows | **GPL-2.0** (NO copiar código a nuestro MIT) | Ejecuta el código Java del APK en una mini máquina virtual Dalvik ("husk-tl-dvm"), en vez de imitar cada llamada a mano. |

**Ningún proyecto público declara tener funcionando la 13.x.** La más moderna que se sabe que funciona es
la 6.6.1 (PvZ2Native) y el mod Reflourished 1.5.0 (Darwin).

## Datos útiles de `Reflourished-Darwin/docs/GAME-NOTES.md` (GPL-2.0, solo hechos)
Fuente: <https://github.com/oenderg/Reflourished-Darwin/blob/main/docs/GAME-NOTES.md>
- `Resources_GetAssetFileSize` debe devolver **-1** si falta el archivo: con 0 el arranque se cuelga.
  (Nosotros ya devolvemos -1.)
- La pantalla de carga del arranque **espera la respuesta del CDN**. Si la descarga falla, el juego usa
  el `.tar` local. El CDN es gzip aunque se llame `.tar`, y se lee con las funciones `gz*` de zlib.
- El **reloj del servidor** se toma de la cabecera HTTP `Date` (RFC 1123). Sin ella, los eventos con fecha
  no están disponibles. Ellos, cuando no hay red, usan la fecha del propio dispositivo.
- La entrada llega por `UI_ProcessEvents` en un bucle, una vez por frame, hasta que no queda nada. El id de
  toque es el índice del dedo + 1 (el ratón siempre es 1).
- Texto: registros tipo 6 (acción 0 = texto confirmado, 1 = texto en edición, 2 = fin de edición, 3 = borrar).
- `Graphics_GetSafeRect`: son cuatro márgenes (izquierdo, derecho, arriba, abajo), no un rectángulo.
- El juego escribe 1 byte más allá del final de un bloque de 664 bytes; en Android cae en espacio sobrante.
  En Windows rompió el heap: hay que redondear los `malloc` a tamaños como los de Android.
- El juego elige su juego de imágenes (HD 1536 o normal 768) **una sola vez**, según el tamaño al arrancar.
  No hay que cambiar el tamaño de pantalla mientras arranca.
- `Util_GetUUIDString` debe devolver un UUID v4 nuevo en minúsculas en cada llamada.

## Pendiente de investigar
- Licencias de PvZ-2-RE, PvZ2Native y sprout (por si se puede reutilizar código).
- Cómo PvZ2Native pasa la pantalla de carga de la 6.6.1 con Nimble.

## 2026-12-10 (noche) — Lo aprendido del APK 13.5.2 (Java descompilado con jadx 1.5.6)
- `csdk.glucentralservices.util.AndroidPlatform` (classes5.dex): `scheduleEvent`→`onTimerEvent`; `requestCMPConsentInfo`, `showCMPConsentForm` y `showConsent` responden siempre con una función nativa `on…Complete`. Si no se responde, el arranque se queda en el túnel turquesa.
- `assets/consentform.html`: la respuesta del formulario es `JSON.stringify(result)` con `terms`, `privacy`, `date_of_birth` ("AAAA-MM"), `ads`, `marketing` y `settings`.
- `com.glu.plugins.gluanalytics.GluAnalytics` (classes2.dex): `getCustomProperties()` devuelve siempre un HashMap {usageSharing, internalTargetedAds} (por defecto `true`).
- `AndroidUIEventManager`: toque de 48 bytes (id = dedo + 1, tapCount = 1, timestamp = nanoTime/1e9) y tecla de 32 bytes (unicode +8, acción +12).
- Los datos de Reflourished-Darwin (GPL-2.0) sobre ids de toque y temporización coinciden con este Java.

## 2026-12-11 — Fallo esporádico de dynarmic `args.size() == inst->NumArgs()`
- La comprobación está en `dynarmic/src/dynarmic/ir/basic_block.cpp` (`Block::AppendNewInst`, línea 39 en nuestra copia):
  el traductor pide una instrucción IR con un número de argumentos distinto del de su tabla. Fuente: commits de dynarmic
  en el proyecto Eden (<https://git.eden-emu.dev/eden-emu/eden/commit/270232e8d6ac32fb41bdc95b17b95b6e35df4b22>,
  <https://git.eden-emu.dev/eden-emu/eden/commit/258cbe16539315da513a93a231abe3ee499356e6>), que tocaron justo esa parte.
- En nuestra copia cada bloque tiene su propio `Common::Pool`, así que no es un pool global compartido entre hilos.
  Un fallo así, que no se repite, apunta más a **memoria del host corrompida** (un import que escribe fuera de sitio,
  o una carrera entre hilos) que a un fallo del traductor. Sin resolver; se vio una vez (prueba zoomD).

## 2026-12-12 — Qué optimizaciones de dynarmic usan por defecto los emuladores grandes
- yuzu (arm_dynarmic_32.cpp, precisión "Auto"): `Unsafe_UnfuseFMA`, `Unsafe_IgnoreStandardFPCRValue`, `Unsafe_InaccurateNaN`;
  en Auto también fastmem. Fuente: commits de yuzu en <https://git.djalim.fr/DjalimSimaila/yuzu/commits/commit/08337a492d8f1fb7d9a6bf771216724a3a4bc6a3/src/core/settings.h>.
- Eden quitó `Unsafe_IgnoreGlobalMonitor` del modo Auto (PR #3846) y lo DEVOLVIÓ (PR #4276, 2026-08-23) porque quitarlo
  "hundía el rendimiento" y no arreglaba los fallos gráficos: <https://git.eden-emu.dev/eden-emu/eden/pulls/4276>,
  <https://git.eden-emu.dev/eden-emu/eden/pulls/3846>, <https://github.com/eden-emulator/Issue-Reports/issues/463>.
- Nosotros usamos solo `all_safe_optimizations` + tabla de páginas (sin fastmem). Plan: opción `[cpu] accuracy=auto`
  con las tres de FP primero (medir), y el monitor global y fastmem después, por separado y con pruebas de hilos.
