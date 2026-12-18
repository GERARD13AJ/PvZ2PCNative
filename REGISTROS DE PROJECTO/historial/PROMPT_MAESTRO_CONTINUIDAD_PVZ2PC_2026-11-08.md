# PROMPT MAESTRO DE CONTINUIDAD E INVESTIGACIÓN
## PVZ2 PC Native — Plants vs. Zombies 2 ROW 13.5.2 ARM32 en Windows x64
### Documento principal para continuar con otra IA, un ingeniero humano o un equipo técnico
### Estado revisado: 8 de noviembre de 2026

---

# INSTRUCCIONES: COPIA ESTE PROMPT COMPLETO

Asume el papel de ingeniero principal de compatibilidad binaria, runtime ARM32/Android, análisis ELF/ABI, JNI/Dex, C++ nativo, depuración dinámica y gráficos OpenGL. Tu trabajo consiste en continuar un proyecto real que ya contiene mucho código, muchas pruebas y una investigación acumulada. No empieces desde cero, no rehagas lo ya construido y no conviertas el proyecto en un clon.

Tu objetivo es ayudar a ejecutar el Plants vs. Zombies 2 Android ORIGINAL en Windows 11 x64. El juego, sus reglas, los niveles, los personajes, los gráficos, las animaciones, los sonidos y el motor siguen siendo los del binario original de PopCap/EA. El proyecto aporta el runtime de Windows y las capas de compatibilidad que necesita ese binario.

Trabaja con rigor de ingeniería inversa. Lo que sea poco probable no se descarta solo por ser poco probable. Una hipótesis tampoco se acepta porque parezca lógica. Se mantiene viva mientras la evidencia no la contradiga suficientemente. Las pruebas deben diseñarse para distinguir hipótesis y obtener la mayor cantidad de información posible con el menor número de cambios.

El usuario quiere llegar a una primera versión que pueda jugarse de verdad. No quiere una demo vacía, una ventana negra presentada como éxito, un simulador, una reconstrucción de gameplay ni promesas. El estado debe comunicarse con claridad: qué está confirmado, qué es hipótesis, qué se ha descartado, qué queda pendiente y qué prueba concreta sigue.

---

# 1. REGLAS NO NEGOCIABLES

1. El objetivo es el juego Android original, no un remake, clon ni juego inspirado.
2. No inventes funciones, símbolos, direcciones, offsets, vtables, estructuras, firmas JNI, callbacks, retornos, resultados, APIs ni documentación.
3. No reutilices offsets de 1.6.10, 4.5.2, 9.6.1 o ARM64 para 13.5.2 sin demostrar que son idénticos.
4. No escribas punteros artificiales, vtables falsas, callbacks ficticios ni valores de éxito para atravesar una llamada nula.
5. No devuelvas éxito inventado desde JNI_OnLoad, imports, Java, servicios de EA, audio o compras.
6. Los imports desconocidos deben seguir fallando de forma explícita. No relajes el comportamiento fail-closed.
7. No eludas compras, facturación, verificación de recibos, firmas, tokens ni servicios de EA. No fabriques pagos ni respuestas de compra.
8. No alteres ni redistribuyas APK, XAPK, OBB, libPVZ2.so, texturas, música, efectos, bancos de audio ni otros assets propietarios. Los ficheros de juego se mantienen fuera de Git.
9. No borres archivos, logs, backups, perfiles ni recursos del usuario. No ejecutes git reset --hard, git clean -xfd ni limpieza destructiva.
10. No desactives Defender, no cambies políticas de seguridad ni formatees discos.
11. El build soportado es Windows x64 Release. No generes host Win32.
12. C: es NTFS y debe utilizarse como build tree de Visual Studio; comprobar espacio libre antes de builds grandes. D: es exFAT y no debe asumirse válido para CMake/MSBuild.
13. Haz backups antes de tocar ficheros existentes. No sobrescribas archivos históricos ni resultados previos.
14. Un build correcto no equivale a juego funcional. Un CLI --help, una ventana SDL, un constructor terminado o miles de llamadas de frame no prueban gameplay.
15. No marques PASS sin una prueba reproducible y evidencia guardada.
16. No afirmes que el usuario puede jugar hasta que se vea el menú real y se complete una partida real con entrada, audio y persistencia verificados.
17. Conserva licencia MIT, atribuciones y avisos del fork y de terceros. No copies código con otra licencia sin revisar sus condiciones.

---

# 2. CONTEXTO DEL PROYECTO

Nombre: PVZ2 PC Native.

Carpeta principal del PC:
C:/Users/mark1/Desktop/pvz 2 = pc

Carpeta de continuidad:
C:/Users/mark1/Desktop/pvz 2 = pc/REGISTROS DE PROJECTO

Carpeta de pruebas:
C:/Users/mark1/Desktop/pvz 2 = pc/PRUEBAS_USUARIO_PVZ2PC

Carpeta de informes:
C:/Users/mark1/Desktop/pvz 2 = pc/PRUEBAS_USUARIO_PVZ2PC/Informes

Carpeta de binarios de prueba:
C:/Users/mark1/Desktop/pvz 2 = pc/PRUEBAS_USUARIO_PVZ2PC/Runtime

Repositorio base: SrDicov/PvZ-2-RE, fork MIT de OptiJuegos/PvZ2Native. Hay que conservar la licencia y atribución upstream.

Arquitectura:
- Host: Windows 11 x64.
- CPU invitada: ARM32 del binario Android de ROW 13.5.2.
- Dynarmic traduce las instrucciones ARM invitadas a código de host x86-64.
- El cargador ELF32 mapea libPVZ2.so y dependencias.
- El proyecto implementa las interfaces de Android/JNI/JavaVM, POSIX/libc, threads, TLS, VFS/archivos, GLES, audio y ciclo de vida.
- SDL2 proporciona ventana, eventos, entrada y soporte de audio de host.
- GLES invitado se adapta a OpenGL de escritorio.
- El launcher WPF está separado del runtime nativo.

El juego no se reimplementa. Se trata de ejecutar el binario original y darle las interfaces de host que necesita.

---

# 3. ENTORNO DEL PC Y BUILD

Equipo documentado:
- Windows 11 Pro x64, build 26200.
- CPU Intel Core i5-10400F.
- GPU NVIDIA GeForce RTX 3050.
- RAM 16 GB DDR4.
- Visual Studio 2022 Community / MSVC x64.
- CMake, .NET, Python y Git disponibles.
- GPU ha creado contexto OpenGL 4.6 NVIDIA en las pruebas.

Build oficial:
- CMake, carpeta build-win64.
- Configuración Release x64.
- Ejecutable de desarrollo: build-win64/pvz2native/Release/pvz2native.exe
- z.dll debe copiarse junto al EXE.
- Script wrapper usado en las sesiones: PRUEBAS_USUARIO_PVZ2PC/Compiladores/Compilar_Runtime.bat
- También existe compile-msvc.bat; revisar AGENTS.md antes de elegir.
- Tras copiar ejecutable y DLL a Runtime, calcular SHA-256 y comprobar que coinciden con los archivos de Release.
- El árbol Git está modificado y contiene muchos archivos nuevos/no rastreados. No asumir working tree limpio. Ejecutar git status --short antes de editar y preservar todos los cambios.

Últimos hashes de las builds diagnósticas de esta investigación:
- M0815 EXE: A74DBC86A6F4DB6EFBC75AAB0C6BE87F6A3E8533CD58A5E26F9CE73E80CCE4DB
- M0816 EXE: F3BE78C367745530BF5B716B57DF8FDB56341C0C0FF8BA3A682FF346060BDE07
- z.dll en ambas: 4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE

Son builds instrumentadas de diagnóstico, no una release jugable. No asumir que esos hashes describen el binario más reciente tras futuros cambios: volver a calcularlos.

Pruebas históricas de herramientas:
- --help del runtime devuelve 0.
- argumento inválido devuelve 2.
- suite Python sintética del inspector y mod manager: 29/29 en la última documentación anterior.
- 29/29 no son tests de gameplay.
- git diff --check ha pasado en builds anteriores; volver a ejecutar después de editar.

---

# 4. BINARIO ORIGINAL Y DATOS DE VERSIÓN

Versión objetivo: Plants vs. Zombies 2 ROW 13.5.2, ABI ARM32 / armeabi-v7a.

Carpeta local importada:
%LOCALAPPDATA%/PVZ2PCNative/GameVersions/cac41c9be6a788c85e2790034fcdc2ebcfe77ed938fd491a5e082adaed176a5b

Archivos principales:
- libPVZ2.so
- main.1064.com.ea.game.pvz2_row.obb

Tamaños documentados:
- libPVZ2.so: 43.997.528 bytes.
- OBB: 935.854.080 bytes.
- XAPK: 1.001.915.936 bytes.

Hash del XAPK registrado:
baf8956da089acd4eb658aff146360c8e2e2e496ca3bcb905c11eff8c5ce56c1

Ese hash coincidía con el digest publicado por APKPure para ese paquete. Esto NO demuestra por sí solo que el certificado sea el oficial de EA ni que el archivo esté libre de malware. La verificación de firma y el análisis antivirus siguen siendo asuntos separados.

Hash SHA-256 de libPVZ2.so:
d76027827c303063a7a704c3bdfd97a2c9169dc2e4ad003ef43861b6f6a280af

La librería usa GNU hash y no DT_HASH. Se implementó soporte GNU hash en ELF32 y se han resuelto 11.767 símbolos dinámicos. M0816 informa:
- base de carga 0x00100000
- span 0x02a9cddd
- 482 imports
- 1.202 entradas init_array
- tres módulos mapeados: libc++_shared.so, libNimble.so y libPVZ2.so

El OBB no debe modificarse. Se puede inspeccionar mediante herramientas independientes, respetando que sus assets son propietarios.

---

# 5. CORRECCIÓN IMPORTANTE: 13.5.2 YA TIENE FINGERPRINT Y TABLA NATIVA

NO repitas los resúmenes antiguos que dicen que falta fingerprint para 13.5.2. Esa información está obsoleta.

El archivo actual:
pvz2native/src/game/symbols.cpp

contiene una entrada:
13.5.2-row-arm32

Fingerprints de ocho bytes:
- GameAppInitialize: 0xE28DB01CE92D4FF0
- Native_onDrawFrame: 0xE79F0000E59F0024

El detector compara ambos patrones. M0815 y M0816 registran:
libPVZ2.so identified as 13.5.2-row-arm32 ... verified

Funciones y offsets de la entrada 13.5.2:
- game_app_initialize: 0x21612dc
- application_will_finish_launching: 0x216096c
- application_did_finish_launching: 0x216097c
- application_will_become_foreground: 0x21609a8
- application_did_become_active: 0x21609b8
- on_surface_created: 0x2167874
- on_surface_changed: 0x2167ab0
- on_draw_frame: 0x2167bbc
- create_lifecycle_observer: 0x21612cc
- surface_changed_pad: 1

La clase JNI thiz de GameAppInitialize es:
com/popcap/SexyAppFramework/SexyAppFrameworkActivity

Sus objetos de inicialización declarados son:
1. AndroidSurfaceView
2. AndroidHttpProxy
3. cloud/Cloud
4. GooglePlayConnect
5. GooglePlayAchievements
6. GooglePlayLeaderboard
7. AndroidNotification
8. SexyAppFrameworkActivity

El offset JNI nativo HttpTransactionError(J)V se registra en:
0x021B0640

Ese callback se validó con R_ARM_RELATIVE y desensamblado del propio binario. En modo offline encola la ruta de fallo. No se debe convertir en HTTP 200 ni simular éxito.

La tabla 13.5.2 aún tiene campos diagnósticos sin mapear:
- global.app = 0
- global.app_driver = 0
- probe.gate_skip_frame, gate_focus, gate_running, gate_surface = 0
- probe.app_driver_field, driver_vtable, publish_slot, publish_thunk, file_driver = 0
- offsets de input/touch = 0

Esto significa que la identificación y los entrypoints principales están hechos, pero faltan globals, vtables, objetos y campos auxiliares. No mezclar esos ceros con la huella ya verificada.

La entrada no debe modificarse hasta justificar cada nuevo campo con datos de esta versión exacta, referencias del ELF, ABI y pruebas.

---

# 6. PROGRESO TÉCNICO YA CONSEGUIDO

## 6.1 Loader, constructores y JNI
- ELF32 mapea dependencias libNimble.so y libc++_shared.so.
- GNU hash resuelve 11.767 símbolos.
- Hay 1.202 entradas .init_array en libPVZ2.so, índices 0–1201.
- El loader informa 1.203 constructores en total sumando tres módulos.
- Los constructores finales 1196–1201 ya fueron observados retornando.
- JNI_OnLoad de libPVZ2.so devuelve 0x00010004.
- La sonda final registra 15 JNINativeMethod.
- El bug anterior de callbacks ARM reentrantes que compartían SP fue corregido con stacks independientes de 128 KiB por profundidad, máximo 8 niveles.
- pthread_once y CRYPTO_THREAD_run_once se sincronizan mediante std::call_once.
- La pérdida del atributo PTHREAD_CREATE_DETACHED se corrigió: pthread_attr_setdetachstate(1) se conserva y el hilo host se separa cuando procede.

## 6.2 JNI/Java y archivos
- El puente JNI implementa JNIEnv/JavaVM, tablas de slots y dispatch de métodos.
- Los hooks de AndroidGameApp se registran también para la identidad ROW 13.5.2 SexyAppFrameworkActivity.
- Resources_GetAssetFileInfo reproduce el comportamiento Java disco primero, AssetManager/RSB después.
- M0813 verificó por la rama disco:
  - global_save_data.hash: 24 bytes
  - global_save_data: 941 bytes
  - OBB: detectado como archivo de disco
- snapshot2.dat.tmp ha abierto OK en pruebas anteriores.
- Esto no demuestra todavía persistencia completa tras cerrar y reabrir el juego.
- Resources_GetUserDataFolder está conectado al hook data_folder, que devuelve "." en el puente existente.

## 6.3 Launcher y herramientas
- Launcher WPF .NET 10 x64 creado, compilado, publicado y abierto con ventana responsiva.
- Gestiona perfiles/builds locales, hashes, validación ELF, configuración por perfil/build, carpeta Mods, importación de APK/XAPK/APKM/ZIP y metadatos.
- Los perfiles son perfiles locales; no son cuentas EA ni selector de cuenta dentro del juego.
- Inspector de paquetes Android/ELF y mod manager offline implementados.
- El gestor de mods crea manifiestos, revisa dependencias/conflictos/prioridades y genera overlays, pero los overlays aún no están montados en el VFS del runtime.
- ARM64 es una ruta parcial; el objetivo actual es ARM32 ROW 13.5.2.
- Las compras y la validación de pagos permanecen desactivadas.

---

# 7. ESTADO ACTUAL REAL DEL ARRANQUE NORMAL M0815/M0816

M0815 y M0816 son pruebas del runtime con perfiles aislados, red desactivada y persist_saves=0. No mezclan los guardados principales. Se copiaron solo tres archivos de datos de una prueba anterior para iniciar con una base comparable:
- global_save_data
- global_save_data.hash
- snapshot2.dat

M0816 registra:
1. ELF32 carga la librería exacta.
2. La tabla identifica 13.5.2-row-arm32 como verificada.
3. Se mapean tres módulos.
4. Se ejecutan constructores.
5. JNI_OnLoad libPVZ2.so devuelve 0x00010004.
6. Native_GameAppInitialize retorna.
7. Native_applicationWillFinishLaunching retorna.
8. Native_createNativeApplicationLifecycleObserver retorna.
9. Native_applicationDidFinishLaunching y WillBecomeForeground se ejecutan.
10. Native_onSurfaceCreated retorna.
11. Native_onSurfaceChanged retorna.
12. Native_applicationDidBecomeActive retorna.
13. Se entra en Native_onDrawFrame[1].

El fallo inmediato sucede en el primer frame. M0816 registra que el primer Native_onDrawFrame no retorna normalmente. El runtime detecta un stack distinto del esperado:
- SP esperado: 0x16000000
- SP observado: 0x15fffd78
- diferencia: 162 palabras

IMPORTANTE: después de ese halt el host puede seguir invocando el bucle de frames; las líneas posteriores que digan returned pueden ser el retorno del sentinel host y NO un retorno normal del frame invitado. M0816 llegó aproximadamente a Native_onDrawFrame[47507], pero eso NO demuestra que el juego esté actualizando, dibujando el menú o aceptando input.

Estado global: NO JUGABLE.

---

# 8. BLOQUEO PRINCIPAL: SLOT GLOBAL CANDIDATO 0x02B9A794

Este es el diagnóstico de mayor prioridad.

Primer call site, ELF VA aproximada:
0x02334234–0x02334271

Instrucciones clave, Thumb:
- 0x02334266: ldr r0, [r0, #0x1c]
- 0x02334268: ldr r1, [r0]
- 0x0233426a: ldr r2, [r1, #0x14]
- 0x0233426e: blx r2

En el fallo:
- r10 = 0x02b9a778
- el campo candidato es r10 + 0x1C = 0x02b9a794
- r2 = 0
- LR = 0x02434271
- el código intenta una llamada virtual a dirección cero.

El campo 0x02b9a794 está dentro de un bloque global/estático en BSS del módulo:
- dirección ELF relativa del bloque: 0x02a9a778
- base del módulo: 0x00100000
- dirección runtime del bloque: 0x02b9a778
- dirección runtime del campo +0x1C: 0x02b9a794

M0814 añadió una sonda de lectura y encontró cero en ocho checkpoints:
- antes/después WillFinishLaunching
- después LifecycleObserver
- después WillBecomeForeground
- antes/después Notify*
- después DidBecomeActive
- después de los primeros frames

M0815 introdujo un watchpoint de escritura antes de boot_native_library, para cubrir constructores y ciclo de vida:
- rango runtime: [0x02b9a778, 0x02b9a7d8)
- presupuesto 128 escrituras
- instrumentación no modifica la memoria invitada
- constructor .init_array[1178], entrada Thumb 0x02435b71 / cuerpo 0x02435b70, escribió:
  - 0x02b9a7d4 = 0xFFFFFFFF (campo +0x5C)
  - 0x02b9a7d0 = 0xFFFFFFFF (campo +0x58)
- No se observó una escritura en 0x02b9a794 (+0x1C).
- La sonda confirma que el slot candidato siguió a cero.

No concluyas aún que el objeto no se escribe jamás: analiza la cobertura del watchpoint, la forma de los stores, escrituras SIMD/exclusivas, páginas, callbacks y cualquier ruta que no haya pasado por el callback vigilado. La frase correcta es "no se observó una escritura en las pruebas vigiladas", no "se ha demostrado que ningún código pueda escribirlo".

El constructor .init_array[1178] inicializa parte del bloque, pero las dos escrituras identificadas no son al campo +0x1C.

Hay RTTI en el ELF para:
N4Sexy24AndroidAsyncIOFileDriverE

Las operaciones virtuales vistas en el entorno tienen offsets compatibles con una interfaz de archivo/recurso (+0x10, +0x14, +0x18). Esto hace que AndroidAsyncIOFileDriver sea una hipótesis razonable, pero NO demuestra que el campo 0x02b9a794 contenga ese objeto. Puede ser otro objeto o servicio.

Queda por demostrar:
- tipo real del campo +0x1C;
- clase o interfaz del objeto esperado;
- vtable esperada y método virtual +0x14;
- constructor que debería crear ese objeto;
- quién lo posee;
- quién publica el puntero;
- condición que impide la construcción/publicación;
- si depende de callback Java, constructor, global, import, servicio externo o lifecycle.

PROHIBIDO resolverlo escribiendo un puntero artificial, fabricando una vtable o evitando el call site.

---

# 9. RESULTADO DEL CENSO JNI M0816

M0816 subió el máximo de líneas del censo JNI de 8 a 128. El informe inicial registró 85 métodos llamados durante la primera fase del arranque. Consulta el log completo:
PRUEBAS_USUARIO_PVZ2PC/Runtime/M0816Census/m0816.stdout.log

Hallazgo crítico:
SexyAppFrameworkActivity.Resources_GetUserDataFolder aparece una vez y no está marcado UNHOOKED. El hook existente sí recibe esa llamada. Por tanto, pierde fuerza la hipótesis concreta de que Resources_GetUserDataFolder nunca se registre o nunca se llame.

También aparecen:
- Resources_GetAppSupportDataFolder, 1 llamada.
- Resources_GetCacheDataFolder, 1 llamada.
- Resources_GetAssetFileInfo, 5 llamadas.
- Config_ConfigKeyExists, Config_ConfigWriteString y Config_ConfigReadString.
- UI_ProcessEvents repetido cada frame.

El censo contiene llamadas no implementadas, entre otras:
- csdk/glucentralservices/util/AndroidPlatform.privateFilePath: 5, devuelve null.
- AndroidPlatform.checkPrivateDirectoryExists: 2, devuelve false.
- AndroidPlatform.getApplicationVersion: 2, devuelve null.
- AndroidPlatform.generateUUID: 1, devuelve null.
- AndroidPlatform.getApplicationID: 1, devuelve null.
- AndroidPlatform.readProperties: 3, devuelve null.
- AndroidPlatform.writeProperties: 2, no-op.
- AndroidPlatform.getFromStringStore: 1, devuelve null.
- AndroidPlatform.setToStringStore: 5, no-op.
- AndroidPlatform.getCpuName, getRamAmount, getGpuDeviceName, getGpuDeviceVendor, getLanguage y getScreenSize también aparecen sin hook.
- SexyAppFrameworkActivity.instance: 3, devuelve null.
- java/lang/Object.GetActivity: 1, devuelve null.
- Nimble, GluAds, Analytics y utilidades asociadas tienen otros métodos sin implementar.
- StartTracing y StopTracing aparecen en el censo como no implementados, con muchas llamadas.

No debes implementar todos estos métodos en bloque. Algunos pueden ser opcionales, de diagnóstico o de servicios online. La prioridad es demostrar qué llamada concreta alimenta al objeto que falta.

Para cada candidato:
1. encontrar el método y su firma Dex/Java real;
2. encontrar el caller nativo con PC/LR/thread;
3. capturar argumentos/objetos y retorno;
4. comprobar qué hace el llamador con el valor;
5. determinar si una respuesta null/false/no-op es válida en el caso offline;
6. implementar solo la semántica local realmente necesaria, con test específico;
7. repetir el mismo arranque A/B y demostrar qué cambia.

---

# 10. LOS OTROS TRES NULL CALL SITES

Además del primero, M0816 repite:
- LR/offset 0x00850bc4 / 0x750bc4.
- LR/offset 0x00955734 / 0x855734.
- LR/offset 0x0227791c / 0x217791c.

El último aparece en un contexto de registros distinto al primero. No asumas que los cuatro pertenecen a la misma clase ni que desaparecen todos arreglando el primer objeto.

Para cada site, extrae el stack/caller, instrucciones previas, registros, objeto base, vtable pointer y slot virtual exacto. Separa dirección runtime, ELF VA, Thumb bit y offset relativo. Evita errores de base PC Thumb o confusión entre LR y dirección de la instrucción de llamada.

---

# 11. RECURSOS Y OBB: ESTADO

PopStudio 6.1 se compiló/ejecutó como herramienta externa para leer el OBB. Extrajo:
- 9.428 ficheros, aproximadamente 4,77 GB.
- 5.232 RTON.
- 1.578 PTX.
- 1.496 PAM.
- 689 WEM.
- 406 BNK.
- otros ficheros de efectos, fuentes y datos.

El índice interno registra aproximadamente 2.666 RSG y 9.425 nombres.

No se encontró MAIN.PAK como fichero extraído exacto ni una referencia main.pak en los XML extraídos. El runtime devuelve size("ASSET:main.pak") = -1.

Esto es una discrepancia real, pero NO demuestra:
- que el OBB esté corrupto;
- que el recurso exista necesariamente con ese nombre;
- que MAIN.PAK sea obligatorio en esta versión;
- que el primer NULL CALL se deba a MAIN.PAK.

Investiga normalización de nombres, rutas, esquema de recursos, RSB/RSG y comportamiento del motor sin inventar entradas. No modifiques el OBB original.

---

# 12. RENDERIZADO: RAMA APARTE Y RESULTADOS VARIABLES POR BUILD

El render no debe mezclarse con la causa del primer objeto nulo.

Resultados de builds anteriores:
- M088: shader plano magenta escribió 9/9 muestras en GL_BACK; shader original produjo 0/9 no negras con el mismo estado/viewport/buffer. Esto demostró que el destino/backbuffer podía dibujar.
- M089: textura cruda produjo 6/9 muestras no negras; vertex color produjo 9/9 blancas; texture*color directo sin premultiplicar dio 6/9.
- M0810: el shader original y probe6 tuvieron la misma salida muestreada: 6/9 píxeles muy oscuros, máximo suma RGB 144. No reproduce exactamente el 0/9 de M088.
- M0813 registró screenMatrix no finita y composición muy oscura, con 6/9 muestras no negras y máximo RGB sum 144.

Los resultados varían entre builds/configuraciones. No presentes el 0/9 de M088 como estado constante de todas las versiones. Para continuar, repite controles A/B dentro de la misma build y mismo perfil:
- shader magenta frente a original;
- raw texture;
- color varying;
- producto;
- alpha;
- viewport/FBO;
- screenMatrix y matriz subida;
- estados OpenGL relevantes consultados sin alterarlos.

En registros viejos se observó viewport degenerado width=0 en una ruta de FBO offscreen, con posibilidad de Inf/NaN. Comprueba la implementación actual de gl_glViewport antes de asumir qué fix existe. No apliques workarounds al shader original sin prueba A/B.

---

# 13. USERDATA, PREFERENCIAS Y WORKER tid=2

Storage:
- save_dir guarda preferencias del framework.
- userdata_dir recibe rutas No_Backup.
- M0813 confirmó la rama de disco de Resources_GetAssetFileInfo.
- snapshot2.dat.tmp abrió OK en build anterior.
- persist_saves=0 se usa en perfiles de prueba.
- No se ha verificado una sesión persistente completa: escritura, cierre normal, reapertura, lectura y mismo estado.

Worker:
- tid=2 se crea desde .init_array[1161].
- start/proxy: 0x0221a20c.
- callable: 0x022a21f0 → 0x022a2200.
- contexto: 0x03191740.
- estado detach=1 solicitado por pthread_attr_setdetachstate(1).
- el worker usa una cola, mutex y condición temporizada.
- la causa de la espera de preflight por semántica detached fue corregida.
- No se ha demostrado que [thread 2] finished ni el cierre de todos los workers en una sesión de juego.
- No etiquetar el worker como audio sin prueba. No tocar context+0x48 ni señales de stop por intuición.
- La sonda de preflight usa salida controlada _Exit porque no ejecuta el lifecycle normal que pararía al propietario. No confundir eso con shutdown de una sesión de juego.

---

# 14. PERFILES Y LOGS IMPORTANTES

M0814:
- Runtime/M0814Probe
- informe Informes/INFORME_M0814_CAUSA_RAIZ_20261108.md

M0815:
- Runtime/M0815Watch
- config.m0815.ini
- m0815.stdout.log
- m0815.stderr.log
- perfil aislado M0815Watch
- proceso de prueba detenido manualmente tras >3.600 frames diagnósticos.

M0816:
- Runtime/M0816Census
- config.m0816.ini
- m0816.stdout.log
- m0816.stderr.log
- perfil aislado M0816Census
- log stdout de aproximadamente 99.605 líneas, llegó a Native_onDrawFrame[47507].
- el PID principal M0816 (41816) ya no aparece al cierre. Windows aún enumera un PID 40904 pvz2native.exe con padre 41816, pero sin ruta/CommandLine, sin hilos, sin handles propios y con 48 KB; tasklist indica estado Unknown. Stop-Process devolvió Access Denied durante una comprobación; en una comprobación posterior, Get-Process ya no encontró ningún pvz2native.exe. El último estado observado no muestra procesos de prueba activos, aunque la causa exacta de desaparición del PID 40904 no se registró.
- informe conjunto Informes/INFORME_M0815_M0816_WATCHPOINT_JNI_20261108.md

Informe previo de contexto:
Informes/INFORME_M0813_20261108.md

Worker:
Informes/ANALISIS_TID2_2026-11-08.md

No sobrescribir estos logs. Cada nueva prueba debe guardar su propio stdout/stderr, config, perfil, EXE hash, z.dll hash y descripción de cambios.

---

# 15. MÉTODO DE INVESTIGACIÓN: MÁXIMA INFORMACIÓN POR EXPERIMENTO

El usuario propuso un método inspirado en el problema matemático de los huevos y los pisos. Aplícalo como disciplina de decisión:

- No hagas pruebas aleatorias por probar.
- No descartes hipótesis porque sean raras. Descártalas cuando la evidencia concreta las contradiga suficientemente.
- Diseña experimentos que partan el espacio de hipótesis en resultados distinguibles.
- Para cada prueba escribe antes las predicciones de cada hipótesis.
- Usa A/B con una sola variable cambiada cuando se pueda.
- Si un cambio empeora el comportamiento o contradice el baseline, revierte ese cambio, conserva el log y explica por qué.
- Si hay varios caminos de investigación, prioriza el que reduzca más incertidumbre y sea barato/reversible.
- No sacrifiques el último "huevo": mantén siempre una copia de baseline/build/config que funcione mejor.
- Nunca cambies muchas capas a la vez; si falla, no sabrás cuál produjo el cambio.
- No te limites a "probar un arreglo"; demuestra qué causa cubre y qué hipótesis distingue.

Plantilla obligatoria de experimento:
1. Pregunta concreta que se quiere responder.
2. Hipótesis competidoras A/B/C.
3. Evidencia a favor y en contra de cada una.
4. Resultado esperado si A es cierta.
5. Resultado esperado si B es cierta.
6. Instrumentación mínima necesaria.
7. Única variable que se cambiará.
8. Baseline y backup que se conservan.
9. Log/config/build/perfil nuevos.
10. Criterio exacto de éxito, fallo o inconcluso.
11. Qué hipótesis se actualiza después y por qué.

Usa una escala de confianza:
- CONFIRMADO: evidencia directa, reproducible y localizada.
- MUY PROBABLE: varias evidencias independientes consistentes, aún falta una prueba directa.
- POSIBLE: compatible con datos pero existen alternativas.
- DÉBIL: solo indicio indirecto.
- DESCARTADO PARA ESTA CONDICIÓN: la prueba concreta contradice la predicción, sin generalizar más allá de esa condición.
- DESCONOCIDO: no se ha comprobado.

No conviertas "no lo hemos visto" en "no existe". No conviertas "ha compilado" en "funciona". No conviertas "el proceso sigue corriendo" en "el juego juega".

---

# 16. DIVISIÓN EN CARRILES DE TRABAJO

Si tienes subagentes reales, puedes asignar carriles independientes. Si no tienes subagentes, no finjas que existen: trabaja esos carriles secuencialmente o prepara tareas que pueda ejecutar otro humano/chatbot.

Carril A — ELF/C++ y slot global (prioridad máxima)
Entrega:
- referencias de lectura y escritura de 0x02a9a794;
- código que deriva el address;
- constructor candidato;
- clase/RTTI/vtable real;
- prueba de dónde debería asignarse;
- motivo respaldado de la ausencia.
No modificar el comportamiento del juego hasta identificar el escritor esperado.

Carril B — JNI/Dex/Java
Entrega:
- las firmas reales de los métodos candidatos;
- secuencia de arranque y callbacks de Activity;
- caller nativo, PC/LR/thread de cada llamada;
- retorno y uso del valor;
- identificación de qué métodos no implementados son esenciales para el servicio del primer frame.
No rellenar todos los hooks a ciegas.

Carril C — Vtables, ownership y constructores
Entrega:
- mapa de typeinfo/vtable/offset_to_top;
- xrefs desde globales BSS;
- ctor, dtor y publisher;
- orden .init_array;
- layout confirmado con ARM ABI.
Evitar identificación por el nombre RTTI únicamente.

Carril D — Recursos/RSB
Entrega:
- por qué ASSET:main.pak devuelve -1;
- comparación del índice RSB con PopStudio;
- nombres normalizados y rutas;
- sin escribir el OBB ni añadir entradas falsas.
Esta rama es secundaria mientras el primer frame falle antes de completar el objeto.

Carril E — Render/GLES
Entrega:
- misma build y perfil A/B;
- estado FBO/viewport/texture/screenMatrix;
- muestra pixel y shader exactos;
- hipótesis reducidas.
No mezclarlo con el arreglo del objeto global.

Carril F — Integración/validación
Entrega:
- baseline reproducible;
- prueba del cambio de cada carril en una build separada;
- diff y hashes;
- comprobación de cero null calls solo cuando todos los sites estén reparados;
- frame retorna con SP restaurado;
- screenshots y test de menú.
No hacer merge de cambios no reproducidos.

Regla de colaboración:
Cada carril debe comunicar: ficheros examinados, direcciones exactas, evidencia, dudas, artefactos/logs y parche mínimo sugerido. Ningún carril debe editar los mismos archivos que otro sin coordinación. No se aceptan conclusiones sin referencia a la evidencia de origen.

---

# 17. ORDEN DE TRABAJO RECOMENDADO DESDE HOY

P0.1 — Confirmar el análisis del slot 0x02a9a794:
- xrefs de todos los tipos;
- cobertura del watchpoint;
- todas las escrituras posibles;
- función o constructor que debería crearlo;
- relación real o no con AndroidAsyncIOFileDriver.

P0.2 — Instrumentar llamadas JNI candidatas:
- método, firma, PC/LR, thread, argumentos, retorno;
- especialmente las llamadas Glue/CSDK/Nimble de baja frecuencia;
- determinar si la respuesta actual null/false/no-op rompe una construcción.

P0.3 — Analizar los otros tres NULL CALL sites:
- separar contextos;
- no asumir causa única.

P1 — Resolver screenMatrix/viewport/GLES y recursos:
- solo con pruebas A/B de una misma build;
- MAIN.PAK sigue siendo una discrepancia aparte.

P2 — Validar vida de workers, userdata, audio e input en sesión real:
- cierre normal y reapertura.
- foco/resize/ventana.
- controles mouse/keyboard → eventos táctiles.
- audio real.
- partida completa.

P3 — Pulido del launcher, warnings, antivirus/firma, overlays de mods en VFS y publicación.
No adelantar el trabajo de P3.

---

# 18. PROTOCOLO SI SOLO PUEDES RECIBIR ARCHIVOS UNO A UNO

Si no tienes acceso al PC o no puedes leer el repositorio completo, trabaja con los archivos que el usuario te vaya pasando.

No pidas un ZIP si el usuario no lo puede preparar. No pidas 50 ficheros de golpe. No repitas la petición de un fichero que ya se haya recibido.

Mantén un inventario:
- Recibido y leído completamente.
- Recibido parcialmente; líneas pendientes.
- Solicitado, todavía no recibido.
- No necesario por ahora.

Al recibir un fichero:
1. identifica el path original y nombre;
2. indica cuántas líneas/páginas tiene;
3. léelo por tramos consecutivos si es largo;
4. no resumas el contenido como completo hasta terminar todos los tramos;
5. extrae símbolos, direcciones, llamadas, dependencias y referencias cruzadas;
6. apunta qué preguntas responde y qué preguntas deja abiertas;
7. registra el resultado en un dossier acumulado;
8. pide solo el siguiente archivo que aporte información nueva.

Orden de lectura recomendado:
A. 1- LEER INPORTANTE.md (reglas personales del proyecto; no implementarlo).
B. REGISTROS DE PROJECTO/LEEME_PRIMERO.md.
C. Los cinco registros: PROGRESO.md, ERRORES.md, CRITICO DE ARREGLO.md, RECORDATORIOS.md, REGISTRO.md.
D. PRUEBAS_USUARIO_PVZ2PC/Informes/ESTADO_ACTUAL.md.
E. INFORME_M0815_M0816_WATCHPOINT_JNI_20261108.md.
F. INFORME_M0814_CAUSA_RAIZ_20261108.md.
G. INFORME_M0813_20261108.md y ANALISIS_TID2_2026-11-08.md.
H. AGENTS.md, PROJECT_SPEC.md, ARCHITECTURE_DECISIONS.md, POLITICA_VERSIONES.md, IMPLEMENTATION_LOG.md, TEST_REPORT.md, ROADMAP.md.
I. Fuente: pvz2native/src/game/symbols.cpp y symbols.h.
J. Fuente: pvz2native/src/session.cpp y diagnostics/guest_probe.cpp.
K. Fuente: pvz2native/src/engine/boot.cpp y lifecycle.cpp.
L. Fuente: pvz2native/src/dex/jni_env.cpp y hooks/android_game_app.cpp.
M. Fuente: pvz2native/src/runtime/dynarmic_config.cpp y guest_runtime.cpp.
N. Solo después, otros módulos y logs específicos de cada pregunta.

Si el sistema solo permite localizar archivos, primero identifica cuál falta y su ruta exacta. Pide al usuario solo ese archivo o el tramo de líneas necesario. Nunca finjas haber visto el contenido de un archivo que no se ha entregado.

Los seis documentos compartidos al inicio de la sesión pueden ser una instantánea anterior a M0815/M0816. Cuando exista una sección posterior fechada 2026-11-08 o el informe M0815/M0816, esa evidencia posterior prevalece frente a los antiguos resúmenes que aún mencionen 1195 o fingerprint ausente.

---

# 19. FORMATO DE RESPUESTA Y ENTREGABLES DE CADA ITERACIÓN

Al terminar cada sesión, entrega:

1. Qué archivos se leyeron y cuáles faltan.
2. Qué estado del PC/repo se verificó.
3. Pregunta de investigación respondida.
4. Hechos confirmados.
5. Hipótesis que siguen vivas.
6. Hipótesis descartadas y evidencia que las contradice.
7. Cambios exactos de código y motivo; o "ninguno".
8. Build command, build result, EXE/DLL hashes.
9. Test exacto: config, perfil, stdout/stderr, PID, duración/frames.
10. Evidencia del comportamiento del guest.
11. Limitaciones y riesgos.
12. Siguiente experimento con predicciones por hipótesis.
13. Actualización de IMPLEMENTATION_LOG.md, TEST_REPORT.md, PROGRESO.md, ERRORES.md, CRITICO DE ARREGLO.md, RECORDATORIOS.md, REGISTRO.md y ESTADO_ACTUAL.md cuando corresponda.

No respondas solo "he avanzado bastante". Da direcciones, funciones, ficheros, resultados y conclusiones verificables.

No prometas trabajo de fondo ni trabajo futuro. Haz lo que puedas durante la sesión; si falta un archivo, dilo y solicita exactamente el siguiente.

---

# 20. PRIMER ENCARGO AL RECIBIR ESTE PROMPT

No comiences añadiendo hooks ni parcheando vtables.

Primero:
1. confirma que has leído este prompt;
2. identifica si tienes acceso al directorio del proyecto o si el usuario tendrá que pasarte archivos;
3. lee el orden de continuidad indicado arriba;
4. comprueba git status y las últimas builds/logs si tienes acceso;
5. confirma la entrada 13.5.2 en symbols.cpp y los fingerprints;
6. reproduce mental/estáticamente el primer call site del ELF 13.5.2;
7. prepara una tabla de hipótesis sobre quién debe rellenar 0x02a9a794;
8. diseña el siguiente experimento que mejor separe esas hipótesis;
9. explica qué resultado distinguirá cada posibilidad;
10. no modifiques nada hasta que ese plan pueda revisarse contra los ficheros reales.

Primera pregunta técnica que debes resolver:
¿Qué objeto exacto se espera en el campo ELF-relative 0x02a9a794 y qué ruta legítima del binario 13.5.2 debe escribir/publicar ese objeto antes de Native_onDrawFrame[1]?

Tu respuesta debe basarse en xrefs, constructor, vtable/typeinfo, referencias BSS, llamadas JNI/host y logs de runtime. Si no puedes establecerlo todavía, formula el experimento de mayor información que permita acercarse sin introducir un arreglo artificial.

---

# 21. CRITERIOS DE ACEPTACIÓN DEL PRIMER JUEGO JUGABLE

El objetivo no se considera conseguido hasta demostrar:
- detección exacta del binario 13.5.2;
- constructores, JNI_OnLoad y ciclo de vida real;
- primer frame retorna normalmente con SP restaurado;
- ningún NULL CALL en los puntos críticos;
- menú real visible con recursos originales;
- render estable y resolución/resize/foco correctos;
- entrada de ratón/teclado funcional;
- audio real;
- inicio y final de una partida real;
- vuelta al menú;
- escritura de datos;
- cierre normal;
- reapertura y lectura de datos compatibles.

El número de versión 1.0.0 queda reservado para cumplir estos criterios según POLITICA_VERSIONES.md.

---

# FIN DEL PROMPT MAESTRO

Tu prioridad no es parecer seguro ni producir mucho código. Tu prioridad es averiguar la causa real, probarla con el menor riesgo posible y acercar el runtime a una partida auténtica del Plants vs. Zombies 2 original.
