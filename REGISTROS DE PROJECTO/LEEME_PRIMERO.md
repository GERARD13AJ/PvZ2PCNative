# CONTINUIDAD DEL PROYECTO — LEER PRIMERO

Este directorio es el punto de continuidad entre chats y sesiones de trabajo de PVZ2 PC Native. No es código del juego: son los registros que explican el objetivo, el estado, los errores, las decisiones y el siguiente trabajo.

## Orden obligatorio al abrir un chat nuevo

1. Leer el archivo de la raíz del proyecto: 1- LEER INPORTANTE.md. Es una instrucción de continuidad del usuario; no se instala, no se copia al juego y no se implementa.
2. Leer este índice y, después, los cinco registros:
   - PROGRESO.md
   - ERRORES.md
   - CRITICO DE ARREGLO.md
   - RECORDATORIOS.md
   - REGISTRO.md
3. Contrastar el estado con PRUEBAS_USUARIO_PVZ2PC/Informes/ESTADO_ACTUAL.md.
4. Para detalles técnicos, revisar AGENTS.md, PROJECT_SPEC.md, ARCHITECTURE_DECISIONS.md, ROADMAP.md, IMPLEMENTATION_LOG.md, TEST_REPORT.md y POLITICA_VERSIONES.md.
5. Antes de editar, comprobar el código y los logs actuales en el PC. Los registros son una guía, no sustituyen una comprobación del estado real.

## Ubicaciones oficiales

Raíz del proyecto:
C:/Users/mark1/Desktop/pvz 2 = pc

Registros de continuidad:
C:/Users/mark1/Desktop/pvz 2 = pc/REGISTROS DE PROJECTO

Carpeta preparada para las pruebas del usuario:
C:/Users/mark1/Desktop/pvz 2 = pc/PRUEBAS_USUARIO_PVZ2PC

Informes de pruebas:
C:/Users/mark1/Desktop/pvz 2 = pc/PRUEBAS_USUARIO_PVZ2PC/Informes

Archivos reales locales de la versión importada:
%LOCALAPPDATA%/PVZ2PCNative/GameVersions/cac41c9be6a788c85e2790034fcdc2ebcfe77ed938fd491a5e082adaed176a5b

## Estado que debe comunicarse al comenzar

- Objetivo: ejecutar el Plants vs. Zombies 2 Android ORIGINAL en Windows x64 mediante runtime de compatibilidad nativo; no crear un clon ni sustituir el motor del juego.
- Versión investigada: ROW 13.5.2, ARM32.
- Launcher WPF: compilado y con smoke test de ventana correcto.
- Runtime nativo x64: compila; el runtime empaquetado responde a --help.
- Archivos reales 13.5.2: importados y registrados localmente; sus ficheros propietarios permanecen fuera del repositorio.
- ELF32: el cargador ya resuelve GNU hash y se han identificado 11.767 símbolos dinámicos en la biblioteca real.
- Arranque normal 13.5.2: BLOQUEADO. La detección de versión rechaza el binario porque no hay fingerprint ni tabla de símbolos 13.5.2 verificados en kVersions.
- Sonda interna de constructores/JNI: AVANCE PARCIAL. El último log registra el retorno de init_array[1195], pero no demuestra que terminen 1196–1202 ni el JNI_OnLoad principal.
- Menú, partida, gráficos en juego, audio, controles y persistencia: NO PROBADOS.
- Estado general: NO JUGABLE. No presentar la compilación de pruebas como un juego listo.

## Qué archivo responde a cada pregunta

| Pregunta | Archivo |
|---|---|
| ¿Cómo vamos y qué está terminado? | PROGRESO.md |
| ¿Qué falla o está sin verificar? | ERRORES.md |
| ¿Qué toca reparar primero? | CRITICO DE ARREGLO.md |
| ¿Qué reglas debe respetar el próximo chat? | RECORDATORIOS.md |
| ¿Qué se ha hecho desde el principio? | REGISTRO.md |
| ¿Qué se comprobó en la carpeta que usa el usuario? | ../PRUEBAS_USUARIO_PVZ2PC/Informes/ESTADO_ACTUAL.md |
| ¿Qué cambios técnicos se hicieron? | ../IMPLEMENTATION_LOG.md |
| ¿Qué pruebas se ejecutaron y sus resultados? | ../TEST_REPORT.md |

## Cómo mantener la continuidad

Cada chat debe:
- Confirmar qué registros ha leído.
- Revisar si el estado del PC ha cambiado desde el último informe.
- Registrar los cambios y las pruebas en IMPLEMENTATION_LOG.md y TEST_REPORT.md.
- Actualizar estos cinco documentos cuando cambie el estado, la prioridad o una solución.
- Añadir una entrada cronológica a REGISTRO.md.
- Mantener ESTADO_ACTUAL.md como resumen operativo de la carpeta de pruebas.
- No borrar el historial anterior: añadir entradas y explicar qué información queda sustituida.

No marcar una tarea como terminada por haber escrito código o por compilar. Solo se marca como PASS cuando existe una prueba reproducible y una evidencia guardada.

## Mensaje breve para iniciar el siguiente chat

Estoy continuando PVZ2 PC Native en el PC. Lee primero 1- LEER INPORTANTE.md y después los documentos de REGISTROS DE PROJECTO. Contrasta el estado con PRUEBAS_USUARIO_PVZ2PC/Informes/ESTADO_ACTUAL.md y revisa AGENTS.md antes de modificar código.

El estado actual es NO JUGABLE. La versión real importada es PvZ2 ROW 13.5.2 ARM32. El arranque normal la rechaza de forma segura porque falta su fingerprint en kVersions. La sonda registra el retorno de init_array[1195], pero no confirma 1196–1202 ni el JNI_OnLoad principal. La siguiente tarea prioritaria es instrumentar dispatch_svc y handle_import_call para localizar la última llamada que no devuelve el control. No inventes offsets ni reutilices direcciones de otra versión. Actualiza los registros y las pruebas a medida que avances.



## Estado actualizado — 2026-11-08

Esta actualización es más reciente que el mensaje breve anterior y lo sustituye en cuanto al estado de la sonda.

- La sonda ahora completa los constructores de los tres módulos y JNI_OnLoad de libPVZ2.so. Los últimos constructores 1196–1201 retornan, JNI_OnLoad devuelve 0x00010004, se registran 15 métodos nativos y la sonda termina con PROBE_EXIT=0.
- Se corrigió el uso compartido de SP entre callbacks ARM anidados: una pila de 128 KiB por profundidad, máximo 8 niveles.
- El proceso de diagnóstico ya no queda abierto tras la sonda. No obstante, tid=2 se mantiene en un ciclo de espera y su rutina/origen y finalización individual aún deben identificarse.
- Build Release x64 y copia de Runtime verificados por SHA-256; --help devuelve 0.
- El estado global sigue siendo NO JUGABLE. No hay fingerprint 13.5.2 validado en kVersions, no se ha ejecutado GameAppInitialize ni el ciclo de vida normal, y no hay menú ni partida probada.
- Siguiente prioridad: identificar tid=2, derivar fingerprint y funciones JNI/lifecycle/surface de 13.5.2 con evidencia del ELF exacto, y solo entonces intentar el arranque normal.

Leer también la última sección fechada 2026-11-08 de PROGRESO.md, ERRORES.md, CRITICO DE ARREGLO.md, RECORDATORIOS.md, REGISTRO.md y ../PRUEBAS_USUARIO_PVZ2PC/Informes/ESTADO_ACTUAL.md.


## Continuidad actualizada — 2026-11-08 (tid=2)

Esta sección es posterior a las notas anteriores y las actualiza:

- La nueva sonda instrumentada captura \`pthread_create\` en constructor 1161; tid=2 usa start \`0x0221a20c\`, argumento \`0x031917a0\`, callable \`0x022a21f0\` y contexto \`0x03191740\`. La mención antigua al constructor 1195 queda corregida.
- La callable conduce a \`0x022a2200\`, un worker con cola, mutex y condición temporizada. No se conoce el propietario ni el subsistema exacto; no lo etiquetes como audio.
- La ejecución nueva completa 1196–1201, JNI_OnLoad 0x00010004 y registra 15 métodos nativos. La limpieza no finaliza porque tid=2 continúa esperando; se terminó manualmente el proceso de diagnóstico, no se registró como crash.
- Release x64 compilado, Runtime sincronizado, \`--help\` exit 0 y suite sintética de herramientas 29/29.
- El estado sigue NO JUGABLE: no hay fingerprint 13.5.2 validado, no se llama a GameAppInitialize y no hay menú ni gameplay.

Antes de seguir, leer \`PRUEBAS_USUARIO_PVZ2PC/Informes/ANALISIS_TID2_2026-11-08.md\` y comprobar los logs actuales.


## Último hito — 2026-11-08: M0.8.4 (leer antes de continuar)

La antigua espera de la sonda se debió a que el shim ignoraba pthread_attr_setdetachstate(1) y conservaba tid=2 como joinable. El constructor 1161 solicita explícitamente detached. La corrección ya está aplicada: el shim conserva detachstate y separa el std::thread host en pthread_create.

La nueva prueba jni_probe_detach_fixed.stdout.log registra detach=1, detached guest thread tid=2, los retornos 1196–1201, JNI_OnLoad=0x00010004, 15 métodos nativos y PROBE_EXIT=0. El proceso termina por sí mismo y no deja pvz2native.exe abierto.

La rama de preflight usa _Exit después de apagar audio host y vaciar logs, porque no ejecuta el lifecycle que pide detener al worker. Es importante: **esto no demuestra [thread 2] finished ni el apagado normal de una sesión de juego**. La vida útil del worker detached debe validarse en el arranque y cierre normales.

Estado global: NO JUGABLE. Falta fingerprint 13.5.2 validado, lifecycle/surface/frame, menú y una partida real. Leer PRUEBAS_USUARIO_PVZ2PC/Informes/ANALISIS_TID2_2026-11-08.md.

## Continuidad posterior — M0.8.13 — 2026-11-08

Leer también el informe PRUEBAS_USUARIO_PVZ2PC/Informes/INFORME_M0813_20261108.md y las últimas secciones fechadas 2026-11-08 de PROGRESO.md, ERRORES.md, CRITICO DE ARREGLO.md, RECORDATORIOS.md y REGISTRO.md.

M0.8.13 corrige y verifica la semántica Java de Resources_GetAssetFileInfo: primero comprueba archivo de disco y devuelve offset 0/longitud real; solo después consulta el RSB. El log de Runtime/M0813 confirma global_save_data.hash (24 bytes), global_save_data (941 bytes) y el OBB como archivos de disco. Build Release x64 PASS; --help exit 0; argumento desconocido exit 2; git diff --check exit 0.

Estado global sigue NO JUGABLE. Persisten los cuatro NULL CALL sites 0x2334271, 0x750bc4, 0x855734, 0x217791c; frame 1 no retorna normalmente; screenMatrix sigue no finita y el composite es muy oscuro. MAIN.PAK no está presente como entrada exacta en el índice RSB. No se ha mostrado el menú ni probado gameplay.

Pista técnica actual: el primer NULL CALL aparece tras abrir global_save_data y el volcado de memoria del primer frame contiene un banco Wwise BKHD y el texto AkSilence. Es una pista de la ruta de audio; el objeto/servicio exacto todavía no está identificado. Siguiente trabajo: rastrear su constructor/propietario y por qué la consulta virtual devuelve null, sin fabricar vtables ni callbacks. Los otros tres NULL CALL y el render se resuelven por separado.

La ejecución M0813 se detuvo y se verificó que no queda pvz2native.exe abierto. El perfil M0813AssetInfo es aislado, con persist_saves=0.


## Estado de continuidad más reciente — M0815/M0816 — 2026-11-08

Esta sección sustituye cualquier resumen anterior que diga que 13.5.2 no tiene fingerprint o que el runtime no llega a GameAppInitialize.

- `pvz2native/src/game/symbols.cpp` contiene la entrada `13.5.2-row-arm32`, con fingerprint de GameAppInitialize `0xE28DB01CE92D4FF0` y de onDrawFrame `0xE79F0000E59F0024`. El detector comprueba ambos patrones. M0816 registra explícitamente: `libPVZ2.so identified as 13.5.2-row-arm32 ... verified`.
- La tabla contiene las funciones JNI/lifecycle/surface/frame 13.5.2. M0816 ejecutó GameAppInitialize, WillFinishLaunching, LifecycleObserver, WillBecomeForeground, SurfaceCreated, SurfaceChanged, DidBecomeActive y entró en onDrawFrame.
- libPVZ2.so tiene 1.202 entradas .init_array (índices 0–1201). La secuencia final y JNI_OnLoad libPVZ2.so = 0x00010004 ya habían sido confirmadas por la sonda; M0816 también registra .init_array[1201] y JNI_OnLoad.
- El bloqueo activo está en el primer frame: BLX r2 en ELF VA 0x0233426e, r2=0, LR 0x02434271; stack SP queda 162 palabras por debajo del valor esperado.
- M0815/M0816 identifican el campo candidato runtime 0x02b9a794 (base de contexto 0x02b9a778 + 0x1C) siempre a cero en los checkpoints. M0815 watchpoint registró dos escrituras del constructor 1178 en +0x58 y +0x5C, ambas 0xFFFFFFFF, pero ninguna observada en +0x1C.
- M0816 censó 85 métodos JNI durante el arranque. Resources_GetUserDataFolder se llamó una vez y figura conectado al hook existente; no priorizar esa función como si nunca se ejecutase.
- Persisten cuatro NULL CALL sites: LR offsets 0x2334271, 0x750bc4, 0x855734 y 0x217791c. No asumir que todos comparten causa.
- M0816 alcanzó aproximadamente Native_onDrawFrame[47507] en el bucle del host, pero el frame 1 no retornó normalmente. Esto NO acredita un menú visible ni jugabilidad.
- Estado global: NO JUGABLE.

Orden de lectura para nueva IA: 1- LEER INPORTANTE.md → este índice → los cinco registros → ESTADO_ACTUAL.md → INFORME_M0815_M0816_WATCHPOINT_JNI_20261108.md → INFORME_M0814_CAUSA_RAIZ_20261108.md → AGENTS.md / PROJECT_SPEC.md / ARCHITECTURE_DECISIONS.md / IMPLEMENTATION_LOG.md / TEST_REPORT.md / POLITICA_VERSIONES.md. Después inspeccionar código y logs actuales.


## Documento maestro para continuar con otra IA o persona

Antes de iniciar una nueva sesión, leer también desde la raíz del repositorio:
PROMPT_MAESTRO_CONTINUIDAD_PVZ2PC_2026-11-08.md.

Es el prompt de continuidad e investigación más completo. Incluye el estado M0815/M0816, las direcciones y hashes conocidos, las reglas de integridad, el método de experimentos de máxima información, la división de carriles de trabajo, el protocolo para recibir archivos uno a uno y los criterios de aceptación del primer juego jugable.

El prompt maestro prevalece sobre las notas breves antiguas cuando estas digan que falta el fingerprint 13.5.2 o que el lifecycle aún no se ejecuta. El estado actual sigue siendo NO JUGABLE.


## Continuidad más reciente — 2026-12-25 (motor M0.9.8)

Esta sección sustituye a todos los estados anteriores de este archivo. Las notas que dicen «NO JUGABLE», «falta el fingerprint 13.5.2» o «la sonda no pasa de los constructores» son historial de noviembre de 2026.

- **Leer primero `CONTINUIDAD_ACTUAL_2026-12-25.md`** (en esta misma carpeta). Tiene el estado completo, lo pendiente, la receta de compilar/entregar y las rutas.
- El juego ya arranca y se juega (13.5.2 y 8.8.1). El USUARIO juega y prueba; el agente compila y NO abre el juego.
- Último motor entregado: M0.9.8, exe `5343e1aae031aa549d82347a8db51dffe38583f240d23337bec04f5caeff83e0`; datos de 295 archivos y 75 dibujos (6 `lawnstrings-*.rton` nuevos); copia SOLO en `D:/PVZ2PC/PROBAR_GRIETA` (VERSION.txt y LEEME.txt M0.9.8); la copia real `JUGAR` sigue en M0.9.7 sin tocar en esta misión. Launcher 0.3.15-alfa. Sin commit, sin push, sin release, sin publicar.
- Espera la prueba del usuario: mundo infinito con rondas «Los orígenes - Ronda N» (piscina, un carril de agua, música PvZ1, zombis clásicos), seta marina con nutriente que empuja zombis del agua (registro `first_food tide=100 moved=N`) y que el mundo infinito hecho solo con PvZ 2 no muestre nada de Los orígenes.
- Detalle de lo hecho: `IMPLEMENTATION_LOG.md` y `TEST_REPORT.md`, secciones M0.9.3 a M0.9.8. M0.9.8: selector del mundo infinito igual en Mares Piratas y demás lugares, ficha del Zombot clásico en 6 idiomas, aviso de Hz/tope de VSync y `--video-selftest`. Pendientes: `NUTRIENTES_ORIGENES_2026-12-24.md`, `MUNDO_INFINITO_2026-12-24.md`, `IDEAS_PARA_APROBAR_2026-12-23.md`, `FUNCIONES_DESEADAS.md`.
