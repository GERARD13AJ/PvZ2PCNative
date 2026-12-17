# PVZ2 PC — PRUEBAS DEL USUARIO

Esta carpeta reúne el launcher, el runtime de Windows y las comprobaciones disponibles.

## Abrir y comprobar

1. Ejecuta **Abrir_Launcher.bat** para abrir el launcher.
2. Ejecuta **Probar_Todo.bat** para validar el launcher, las opciones de línea de comandos del runtime, la integridad de los archivos locales y la suite Python.
3. Ejecuta **Runtime\Comprobar_Runtime.bat** para comprobar la ayuda del motor.

Estas comprobaciones no inician una partida.

## Estado real — 7 de noviembre de 2026

**Estado: NO JUGABLE**

El launcher de Windows abre y el runtime de Windows x64 compila. La carpeta Runtime se ha sincronizado con la última compilación.

La versión original 13.5.2 ROW está importada y se carga parcialmente: se detectan la GPU RTX 3050, OpenGL 4.6, la biblioteca ARM32 y sus dependencias. Sin embargo, el inicio normal se detiene antes de los constructores porque el runtime no tiene una entrada verificada para 13.5.2 en `kVersions`. El proceso devuelve código 1 y no llega al menú.

Se ha probado una sonda de diagnóstico que inspecciona constructores y JNI, sin iniciar el ciclo de juego. Aunque se han corregido varias dependencias y el orden JNI, la última prueba no completó la inicialización. Por tanto, el juego sigue sin poder jugarse.

## Qué falta

- Analizar y validar las direcciones JNI/lifecycle/superficie/render de 13.5.2.
- Añadir huellas verificadas de 13.5.2 ARM32 a `kVersions`.
- Completar la inicialización de todas las bibliotecas, constructores y JNI.
- Llegar al menú y validar una partida real, controles, gráficos, audio y guardado.
- Conectar los overlays de mods al VFS; el sistema de staging de mods todavía no monta recursos en el juego.

## Contenido

- **Launcher**: publicación autónoma WPF Windows x64.
- **Runtime**: ejecutable nativo x64 y `z.dll` actualizados.
- **Compiladores**: scripts para comprobar MSVC, CMake, Ninja, MSBuild, .NET y Windows SDK instalados.
- **Pruebas**: verificaciones automáticas y lista de pruebas manuales.
- **Informes**: compilaciones, pruebas y diagnósticos.

Los archivos originales APK/XAPK/OBB no se redistribuyen dentro de esta carpeta. El launcher usa el almacén local:

`%LOCALAPPDATA%\PVZ2PCNative\GameVersions`

## Política de versión 1.0.0

La versión 1.0.0 se reserva para la primera build realmente jugable, con menú y una partida real comprobada. Esta carpeta sigue siendo una build de pruebas.


## Estado actualizado — 8 de noviembre de 2026, M0.8.5

**Estado: NO JUGABLE todavía.** La última build llega más lejos que el informe anterior: completa los 1.202 constructores de libPVZ2, JNI_OnLoad, GameAppInitialize, la inicialización de la aplicación y el bucle de frames. Se indexan 9.425 archivos de 2.666 RSG del OBB.

La ventana real aparece a unos 59–61 FPS, pero la captura de la ventana del juego es negra. Hay una desviación de pila en el segundo frame, cuatro llamadas a puntero nulo, recursos/guardado sin resolver y el audio/controles/partida aún no están probados.

La nueva build de diagnóstico está en `Runtime\M085`, con `config.m085.ini` y perfil separado `M085Preflight`. Esta prueba usa `persist_saves=0`; no es todavía el launcher ni una versión para jugar.

No uses esta carpeta como si fuera una versión jugable. La versión 1.0.0 sigue bloqueada hasta mostrar el menú, completar una partida real, comprobar controles, audio y persistencia, y repetir las pruebas críticas.
 
## Estado actualizado — 8 de noviembre de 2026, M0.8.8

**Estado: NO JUGABLE.** M0.8.6 corrige la ruta No_Backup/userdata y la apertura de snapshot2.dat.tmp. M0.8.7 mapea el callback nativo HttpTransactionError para ROW 13.5.2 y M087 registra dos llamadas de fallo offline; no se simulan respuestas HTTP correctas ni compras.

M0.8.8 añade medición del framebuffer después del clear del host y después del frame invitado, junto con consultas OpenGL que pueden explicar por qué no se rasteriza el composite. EXE Release/Runtime SHA-256: F8FB3B38742563B95B010690A487EA78CF41FAB2FE426960F2FD748A9E28D235. z.dll: 4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE. Python 29/29; --help 0; argumento inválido 2.

Runtime/M088 está preparado con config.m088gl.ini y perfil M088GLProbe separado, persist_saves=0. La prueba visual quedó pendiente al detectarse otra instancia M086 en ejecución; no se cerró ni se abrió una segunda ventana.

La ventana negra, screenMatrix no finita, cuatro Null Calls, SP de frame 1, ASSET:main.pak no resuelto y persistencia completa no probada mantienen el estado NO JUGABLE. No es una versión terminada ni 1.0.0.
 
## Estado ampliado — 8 de noviembre de 2026, M0.8.9

M088 confirma que Windows/OpenGL sí dibuja cuando el fragment shader devuelve magenta (9/9 píxeles). Con el shader original y los mismos estados, el framebuffer queda 0/9 no negro. El bloqueo está en la ruta del shader original o sus entradas: textura, UV, color varying o alpha/premultiplicación.

M0.8.9 añade fragment_probe para separar las entradas: 1 textura cruda, 2 color de vértice, 3 textura por color sin premultiplicar y 4 gradiente UV. flat_fragment conserva el magenta. Runtime/M089 está preparado con configs y perfiles aislados, pero la primera prueba sigue pendiente porque otra instancia M086 estaba activa; no se cerró ni se lanzó otro juego simultáneamente.

El juego sigue **NO JUGABLE**: frame1 falla con Null Call y SP desviado, quedan otros punteros nulos, no hay menú ni nivel completo. Controles, audio y persistencia completa siguen sin probarse.
 
M0.8.9 ya ha probado dos entradas por separado: la textura cruda produce color en 6/9 muestras y el color de vértice es blanco en 9/9. El shader original permanece negro; falta probar el producto sin premultiplicar para distinguir la operación de alfa. El test quedó aplazado porque otra instancia M086 estaba activa y no se cerró.
 
M0.8.9 ya separó las entradas: textura cruda y producto textura×color sin premultiplicar dan 6/9 muestras de color idénticas; color varying da blanco 9/9. El shader original sigue negro. M0.8.10 añade dos pruebas exactas del bloque local, con y sin la operación color.rgb *= color.a, para localizar la diferencia. Esa prueba todavía está pendiente por otra instancia M086 en ejecución. El juego sigue NO JUGABLE.
 
El modo5 de M0.8.10 demuestra que la variable local color funciona (6/9 muestras visibles, igual que textura cruda y producto textura×color). Falta comparar el mismo bloque con color.rgb *= color.a. El juego continúa NO JUGABLE.
 
El probe6 que añade color.rgb *= color.a reduce mucho el brillo, pero no vuelve completamente negra la imagen (6/9 muestras visibles). Por eso no se ha confirmado que el alfa sea la causa única. Falta comparar el shader original sobre la misma M0.8.10; el control está preparado, pero otra instancia M086 externa bloqueó su lanzamiento.
 
Control adicional M0.8.10: el shader original produce lo mismo que el modo6 con alpha multiply, seis muestras oscuras y tres negras. Es casi negro, aunque no 0/9 completamente negro como en M0.8.8. El bloqueo del frame1 y los cuatro Null Calls sigue impidiendo una sesión de juego.
 
Se han añadido dos sondas más para investigar por qué el resultado es tan oscuro: una muestra el alpha interno en gris y la otra compara una multiplicación vectorial explícita. Son diagnósticos nuevos, no una corrección del juego; falta confirmar compilación y probarlos.

## Paquete 0.2.1 - 8 de noviembre de 2026

El launcher se ha actualizado a **0.2.1** y se publica autocontenido en `Launcher_0.2.1`.
`Abrir_Launcher.bat` elige automaticamente esa carpeta (la anterior se conserva en `Launcher`).
Cambios: version nueva, busqueda del runtime tambien en `Runtime` del paquete eligiendo la copia
mas reciente, y aviso visible en la cabecera con el estado real (NO JUGABLE).

Contenido nuevo del paquete:
- `Launcher_0.2.1` (141 MB, autocontenido), `Runtime/pvz2native.exe` + `z.dll` actuales.
- `Herramientas` (xref.py, inspect_game_package.py, mod_manager.py, project-log.ps1).
- `Documentos` (README, ROADMAP, IMPLEMENTATION_LOG, TEST_REPORT, AGENTS, especificaciones).
- `MANIFIESTO_SHA256.txt` con los hashes de los artefactos principales.

Informe completo: `Informes/INFORME_GENERAL_PAQUETE_0.2.1_20261108.md`.

**El estado del juego no cambia: NO JUGABLE.** No hay menu ni partida verificada. El runtime
copiado al paquete es la build de las 22:39 y no esta probado; el EXE con medidas validas
(`ab2cc61f...`) sigue en `Runtime/M0818`.
