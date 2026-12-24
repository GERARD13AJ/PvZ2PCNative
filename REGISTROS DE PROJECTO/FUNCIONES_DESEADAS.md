# FUNCIONES DESEADAS POR EL USUARIO — PVZ2 PC

Creado: 2026-12-09. Solo hay investigación: **todavía no se ha implementado nada**.
La regla es usar las funciones **reales del juego original**. Solo se escribe algo nuevo
cuando la versión elegida ya no las trae, y entonces se copia el comportamiento original.

---

## 1. Qué quiere el usuario (con sus palabras, resumido)

1. **Llaves de los mundos originales**: las del juego de verdad, no unas inventadas por
   nosotros. Las llaves que hay ahora "funcionan fatal". Si la versión nueva ya no tiene
   las antiguas, las implementamos nosotros copiando cómo eran.
2. **Guardados / perfiles dentro del juego**, como en el PvZ2 de móvil antiguo: poder
   (si quieres, no es obligatorio) usar el guardado de tu padre y jugar con él. Esto va
   **dentro del juego, no en el launcher**.
3. Poder seguir cargando guardados antiguos (el truco de copiar o modificar un archivo).
4. Más cosas que se irán añadiendo más adelante.
5. El launcher **sí** debe descargar el juego por sí mismo. Es una decisión del usuario
   (ver `AGENTS.md`).

---

## 2. Qué dice la historia real del juego (investigado 2026-12-09)

### Llaves: hubo TRES sistemas distintos
| Época | Sistema | Cómo funcionaba |
|---|---|---|
| 1.0 – 1.6 (2013) | **Llaves de puerta** | Los zombis soltaban llaves (~1 %, también el Yeti). Cada camino lateral del mapa tenía una puerta que se abría con 3–5 llaves (1 en "Special Delivery" de Egipto). Detrás había mejoras, plantas y Brain Busters. Máximo 99 llaves. |
| 1.7 | **Se quitan** | Las llaves que tenías se convirtieron en monedas. Los mapas pasaron a ser un único camino. |
| entre 1.7 y 8.9.1 | **"World Keys"** (llaves de mundo) | Se ganaban avanzando y abrían el mundo siguiente. |
| 8.9.1 → actual | **Llaves reutilizadas** | Sustituyen a las World Keys: por ejemplo, Egipto Día 6 da la llave de Mares Piratas, y vencer a Zomboss da la del mundo siguiente. |

Fuente: [Key — PvZ Wiki](https://plantsvszombies.wiki.gg/wiki/Key), [Versión 1.7](https://plantsvszombies.wiki.gg/wiki/Plants_vs._Zombies_2/Version_1.7).

**Dentro de 13.5.2** (análisis ya hecho en `D:\PVZ2_CHAOS_ANDROID\analysis`):
- Siguen existiendo `WorldKeyGiftDialog`, iconos `IMAGE_WORLDKEY_ICON_KEY_PIRATE/COWBOY/ICEAGE/
  LOSTCITY/FUTURE/DARK/EIGHTIES/DINO/BEACH/MODERN` y textos como
  "Obtuviste acceso al vandalismo acuático de los Mares piratas."
- Existe el texto `PURCHASE_CROSS_PROFILE_KEYGATE` ("Puertas cerradas"), así que en el
  código aún queda algo del concepto de puertas con llave.

### Perfiles / guardados: el sistema original SIGUE en 13.5.2
- En las versiones antiguas había un **menú de perfil** (icono de persona junto al nombre,
  en el menú principal) para crear, renombrar y borrar perfiles. Cada perfil tenía su
  propio progreso.
- Hacia **7.0.1** (época de Arena) EA quitó la opción de **crear** perfiles nuevos. Los
  perfiles que ya existían siguen apareciendo y se pueden elegir. Eso encaja con el truco
  que recuerda el usuario.
- El guardado es `pp.dat`, en `Android/data/com.ea.game.pvz2_row/files/No_Backup/`.
- **En 13.5.2 siguen los textos del sistema original**: `MAINMENU_NEW_PROFILE` ("Nuevo
  perfil"), `MAINMENU_EDIT_PROFILE` ("Editar perfil"), `MAINMENU_DELETE_PROFILE`,
  `PROFILE_DEFAULT_NAME` ("Usuario Dave") y `DELETING_CHILD_PROFILES_INFO` ("Al no permitir
  perfiles adicionales, eliminarás tus perfiles no principales…"). Es decir, hay un
  **interruptor de "permitir perfiles adicionales"** dentro del propio juego.
- Conclusión: lo más probable es que **no haya que inventar nada**. Bastaría con activar o
  permitir el sistema de perfiles que el juego ya trae. Falta demostrarlo.

Fuentes: [EA Answers — Multiple profiles](https://answers.ea.com/t5/Plants-vs-Zombies-2/Multiple-profiles/m-p/7333754),
[PvZ Wiki — Backup guide](https://plantsvszombies.fandom.com/wiki/Backup_guide).

---

## 3. Lo que NO se debe hacer
- No usar los `pp_*_max.dat` ni las "economy overlays" de `PVZ2_CHAOS_ANDROID`: son datos
  inventados (monedas o progreso al máximo), no el juego original.
- No guardar perfiles en el launcher. Los perfiles del launcher (`%LOCALAPPDATA%\PVZ2PCNative\
  Profiles`) solo separan las carpetas de datos de cada instalación.
- No implementar nada de esto antes de que el juego llegue al menú en PC: sin menú no se
  puede comprobar.

---

## 4. Preguntas abiertas para el usuario
Las decisiones de abajo se actualizaron el 2026-12-13:
1. Llaves: World Keys antiguas para poder elegir cualquier mundo; no llaves de puerta de
   2013 ni el desbloqueo lineal actual. Falta identificar cuál de las implementaciones
   originales se debe recuperar y qué nivel las habilitaba.
2. Perfiles: crear desde el menú original del juego, con nombre elegido por el jugador y
   progreso nuevo independiente. Los nombres usados como ejemplo en una conversación no
   son nombres obligatorios ni valores predeterminados.
3. Mummy Memory: recuperar el minijuego original si sus recursos/código pueden obtenerse
   de un paquete original aportado por el usuario; no recrearlo con piezas inventadas.

---

## 5. Orden de trabajo propuesto
1. La sesión de M0.8.46g ya llegó al menú y ejecutó `StartLevel intro1` desde el Launcher
   el 2026-12-13. Falta verificar con una partida controlada la selección y plantación
   manuales; usar solo el perfil de prueba.
2. Perfiles: comprobar en 13.5.2 la condición que oculta "Nuevo perfil", crear uno vacío
   con nombre elegido y confirmar que el progreso queda aislado del perfil existente.
3. World Keys: comparar los datos/código de la versión base con las implementaciones
   originales anteriores a 8.9.1. No programar el comportamiento hasta fijar el modelo
   histórico concreto.
4. Mummy Memory: comprobar si la base 13.5.2 conserva código/datos; si no, localizar los
   recursos en una copia original antigua aportada por el usuario y montarlos como mod
   reversible.
5. Rendimiento y descargas: seguir los fallos concretos registrados en la sección 8.

---

## 6. Decisiones del usuario (2026-12-09, noche)
- **Registro histórico, sustituido por la petición del 2026-12-13:** inicialmente se
  pidió desbloquear los mundos uno por uno. La petición más reciente cambia esa decisión:
  quiere tener las llaves antiguas disponibles y abrir el mundo que elija, sin completar
  cada mundo anterior.
- **Perfiles/guardados**: el sistema original de perfiles dentro del juego.
- **Interruptores para todo lo nuevo**: cada cosa que añadamos se puede activar o desactivar
  por separado. Habrá un modo "original" que las desactiva todas y deja el juego tal cual.
  Propuesta técnica (pendiente): una sección `[features]` en `config.ini`, una línea por
  función, todas en `0` por defecto, y que cada una salga en el log al arrancar.
- Pendiente de investigar: cuál de las dos variantes originales de World Keys se quiere
  reproducir (llaves por niveles Gargantuar en versiones antiguas o el llavero de diez
  llaves de la actualización 5.3.1), y qué parte sigue presente en la base 13.5.2.

## 7. Peticiones nuevas del usuario (2026-12-11 noche / 12 madrugada)
Orden de prioridad que dio el usuario, con lo que implica cada una:
1. **60 FPS estables en todo** sin bajar calidad: objetivo aún no cumplido de forma global.
   Los perfiles históricos alcanzaron 60 FPS en ciertos tramos; las sesiones del 2026-12-13
   registran bajones fuertes durante las cargas y tramos posteriores cercanos a 60. Ver
   `TEST_REPORT.md` y la evidencia resumida en la sección 8.
2. **Versión instalable** (GitHub/launcher) con carpetas `mods`, guardados y World Keys en la raíz del juego; mejorar el launcher.
3. **Todo el juego funcionando.**
4. **Pruebas de estrés** para encontrar y arreglar roturas.
5. **Cosas exclusivas de PC**: tienda con gemas/monedas o una moneda de intercambio. Límite de AGENTS.md: no fingir
   compras ni volver gratis lo que EA vende por dinero real; con monedas/gemas del propio juego, sí se puede estudiar.
   Idea concreta salida del Jalapeño: avisar antes de comprar semillas de una planta todavía bloqueada (las semillas
   solo suben de nivel; el desbloqueo es un producto de pago).
6. **Interruptores** para todo lo nuevo + modo "original"; elegir y **descargar cualquier versión** del juego
   (1.x → la última) desde el launcher (cada una con su fuente fija y su SHA-256, como manda AGENTS.md).
7. **Mods de contenido**: crear el "último mundo" (el del rayo), recuperar plantas/funciones que el juego quitó, y una
   planta propia. Viable como mod sobre los datos del juego (RSB/RTON del .obb) cuando la base esté estable; irá en la
   carpeta `mods` con su interruptor.
8. **Red**: el usuario pregunta por qué la tienda/eventos piden wifi. El port no tiene red a propósito (AGENTS.md: no
   saltarse servicios de EA; sin conexión). Conectar con los servidores reales de EA es una DECISIÓN pendiente del
   usuario (riesgo de cuenta/condiciones de EA).
9. **Organización de carpetas en D:** el mapa anterior existe, pero quedó desactualizado y
   la estructura sigue siendo confusa. Se actualizará el mapa; los movimientos físicos se
   aplazan porque D: informa errores de volumen (exFAT, `Full Repair Needed`).
10. **Llaves (World Keys)**: en la 13.5.2 no existen; siguen planificadas como función opcional (sección 6).

## 8. Peticiones actualizadas y hallazgos (2026-12-13)

### World Keys antiguas

La preferencia actual sustituye la decisión anterior de progresión uno por uno: poder
abrir el mundo que el jugador quiera usando las World Keys históricas. La investigación
histórica encuentra dos variantes que no deben confundirse:

- Antes de 5.3.1, una World Key podía obtenerse al vencer el nivel Gargantuar de un mundo;
  se gastaba para abrir otro mundo.
- En 5.3.1 llegó el "Keysplosion": al superar Ancient Egypt - Day 8 se recibía un llavero
  con diez World Keys para abrir los mundos. La petición actual se parece más a esta
  apertura temprana y libre, pero la versión original exacta se debe elegir antes de
  implementarla.
- La progresión moderna es lineal y entrega llaves para el mundo siguiente tras completar
  el anterior; eso no satisface la petición.

Usar primero el código y los datos originales de la versión elegida. Si la base 13.5.2 ya
no contiene el sistema funcional, portarlo como mod opcional, con interruptor propio y
modo Original apagado. No añadir una tienda/economía nueva ni una interfaz de llaves
inventada.

Fuentes consultadas:
[historia de World Keys](https://plantsvszombies.wiki.gg/wiki/World_Key),
[respuesta en EA Forums sobre la progresión lineal moderna](https://forums.ea.com/discussions/plants-vs-zombies-2-en/where-are-my-keys/10258460),
[vídeo oficial de PopCap sobre mundos desbloqueados](https://www.youtube.com/watch?v=eJwZGqNOp-g).

### Perfiles y guardados dentro del juego

- El perfil nuevo debe crearse en el sistema original del juego, empezar con progreso
  vacío y permitir que el jugador escriba el nombre que quiera.
- No fijar un nombre de ejemplo como "Paquito" ni asociar el ejemplo de un amigo/familiar
  con el perfil real del usuario.
- Cada perfil debe guardar su progreso separado. El Launcher puede seguir separando
  instalaciones, pero eso no sustituye los perfiles internos de PvZ2.
- Antes de importar un guardado antiguo, conservar intacto el original y validar formato,
  versión y hash por separado. La presencia de textos como `MAINMENU_NEW_PROFILE` en el
  ELF no demuestra que la opción esté habilitada en ejecución.

### Mummy Memory

El minijuego se llama **Mummy Memory**: Brain Buster de Ancient Egypt en el que se tocan
los carteles de Camel Zombies para revelar símbolos y emparejarlos. Las fuentes históricas
indican que desapareció del juego internacional en 6.7.1. El paquete base 13.5.2 es mucho
más reciente, así que primero hay que comprobar si aún conserva niveles, scripts, modelos,
texturas y lógica. Si falta contenido, recuperarlo desde una copia original antigua que
aporte el usuario. Debe montarse/desmontarse como mod; no reimplementar un minijuego nuevo
si se pueden reutilizar los recursos originales.

Fuentes:
[Mummy Memory y símbolos](https://plantsvszombies.wiki.gg/wiki/Mummy_Memory),
[historial de actualizaciones y retirada](https://plantsvszombies.wiki.gg/wiki/Plants_vs._Zombies_2/Update_history).

### Rendimiento observado en sesiones del 2026-12-13

Los registros bajo `%LOCALAPPDATA%\PVZ2PCNative\Sessions\1f369a097420404e8acc8236f692d755`
confirman varias sesiones de M0.8.46g y 13.5.2 iniciadas desde el Launcher:

- Una sesión duró 24 minutos, ejecutó `StartLevel intro1`, registró eventos táctiles y
  terminó con código 0 al cerrar el juego. Su registro mide unos 156 MiB.
- Otras sesiones duraron 1,6 y 8,4 minutos y terminaron con código 0. Hay tramos de
  59–60 FPS, pero también tramos iniciales de 21–22 FPS, frames de hasta ~4 segundos y
  muchos frames por encima de 16,7 ms durante la carga.
- Los logs registran `touch DOWN/UP`, pero por sí solos no prueban selección de semilla ni
  plantación confirmada por el juego.

Conclusión: el Launcher sí llegó a iniciar el motor y hubo interacción táctil; eso no
equivale a 60 FPS estables, ni a verificar la plantación manual o estabilidad completa.
La medición debe separar carga de recursos, menú y juego activo; no bajar la calidad para
forzar una cifra.

### Descarga, importación y hashes

Se encontró un fallo concreto en `Launcher/Pvz2Pc.Launcher/DirectPackageDownloader.cs`:

- Aunque recibe `downloadsDirectory`, crea y utiliza una ruta fija `D:\descargas\PVZ2PC\Packages`.
- Si el archivo con nombre de versión ya existe y no coincide, lo borra antes de volver a
  descargar.
- El Launcher también borraba el XAPK una vez importado correctamente, dificultando
  conservar el paquete exacto para repetir una importación.
- En la importación manual, el Launcher aplicaba el SHA del archivo contenedor del
  catálogo a un APK/XAPK/APKM elegido por el usuario. Un contenedor reempaquetado puede
  tener otro SHA aunque `libPVZ2.so`, el OBB y las bibliotecas nativas sean idénticos.

Corrección aplicada en código: usar el directorio de Descargas recibido del Launcher,
no eliminar paquetes existentes automáticamente, conservar el XAPK validado y comparar
el SHA del contenedor solo en descargas directas del catálogo. La importación manual y la
importación de descargas externas validan `package`, versionCode, arquitectura, cierre
`DT_NEEDED` y hashes de contenido. La nueva copia self-contained del Launcher compiló y
se publicó en la ruta del acceso directo; falta probar la interfaz de descarga con una
transferencia real para cerrar la verificación de extremo a extremo.

El error histórico concreto del usuario no estaba en un registro conservado; por tanto,
la causa de ese intento no se declara confirmada. La ruta fija, la eliminación automática
y la comparación de hashes sí están confirmadas en el código inspeccionado.

### Mods y modo Original

Las World Keys, Mummy Memory y cada añadido futuro deben tener interruptores separados.
El modo Original los apaga todos y deja intactos los recursos/progreso originales. No
presentar botones de mods como funcionales hasta que el runtime aplique los overlays: el
Launcher aún informa que el montaje real de mods sigue pendiente. Los archivos EA siguen
siendo aportados por el usuario y no se distribuyen en el proyecto.

## Estado 2026-12-16 — World Keys: funciona (M0.8.47); falta la interfaz original dentro del juego
- Variante elegida por el usuario: **Keysplosion 5.3.1** (10 llaves de golpe al completar Antiguo Egipto - Día 8; cada llave
  abre el mundo que se elija, en cualquier orden). No la de una llave por Gargantuar.
- Implementada sobre el sistema del propio juego (funciones `<mundo>_stargate_start` en `pp.dat → gf`), probada dentro del
  juego (ver TEST_REPORT T-M0.8.47a). Interruptor por perfil en el launcher (de serie activado; apagado = original).
- Pendiente (mejoras, no bloqueos): mostrar las llaves y abrir mundos también DENTRO del juego (Mod Menu); usar el icono y el
  diálogo originales `WorldKeyGiftDialog` / `worldkey_<mundo>` al recibir la Keysplosion.

### Evidencia del usuario: PvZ2 8.8.1 en su móvil (2026-12-16, noche)
Capturas propias del usuario, guardadas fuera de Git en
`D:\PVZ2PC\DESARROLLO\analisis\evidencia_usuario_881_20261216\` (01 a 07, .jpg):
1-2. Mapa de Antiguo Egipto: arriba a la derecha **llave dorada con aro azul + "0"**, gemas 0 (+), monedas 10300/10400 (+),
     tienda. A la izquierda: atrás, almanaque, maceta zen, regadera. Estatua del Gargantuar sobre el nivel 6.
3. Día 5 ganado. 4. «Objetivos del día 6: Sobrevive a un ataque masivo en el antiguo Egipto».
5. Final del Día 6: cae en el césped un **llavero con varias llaves**.
6. «¡Tienes un PREMIO! — Llaves de mundo — ¡Utilízalas para desbloquear nuevos mundos y viajar a otras épocas!».
7. Carrusel de mundos: contador de llaves **10**, Mares piratas con candado y botón, rótulo
   «Utiliza las llaves para desbloquear mundos nuevos».
Conclusión: en 8.8.1 la Keysplosion (10 llaves de golpe) se da al ganar **Egipto Día 6**. Coincide con lo que ya usa nuestro
motor en 13.5.2 (`egypt6`, evento 6 de `wmed`). Lo que falta es la parte visual original: el contador del HUD, el llavero que cae,
la pantalla de premio y el botón del carrusel. Se está investigando qué queda de eso en 13.5.2 (INVESTIGACION_20261216).

## Estado 2026-12-22 — Mummy Memory (M0.8.69)
Se juega el Día 7 en 13.5.2 con el código original; interruptor en el launcher (World Keys), experimental y apagado de
serie. Falta comprobar una victoria y los Días 16 y 23. Detalle en IMPLEMENTATION_LOG.md.

## Idea del usuario 2026-12-23 — el último mundo (portal al primer juego)
**Estado (2026-12-23, M0.8.77): se llama «Los orígenes», con 32 días y zona infinita. Falta lo de «Siguiente», al final.**

Lo que pidió:
- **Historia:** al terminar el 2 hay un *glitch* en la historia, de tanto ir y volver en los viajes. Se abre un portal al
  juego 1 y el final da un giro.
- **Jefe final:** el Zomboss del primer juego.
- **Plantas:** casi todas las del primer juego, con aspecto de "mala calidad" como guiño al primero, pero con efectos
  superpotentes. Es el *endgame*: fin de la historia.
- **Zombis:** nuevos (en su mensaje anterior).
- **Dificultad:** los demás mundos tienen chiles rojos; este tiene **uno solo, negro o morado**, "chamuscado", porque pica
  más que cualquiera.
- **Llave:** una World Key extra (la 11.ª) solo para este mundo.
- **Último nivel:** lo relacionó con el primer nivel del 2; la frase llegó cortada por el dictado. Preguntado, sin respuesta.

Cómo encaja con AGENTS.md:
- Primero los sistemas originales: mapa, World Key, chiles de dificultad y niveles de la 13.5.2, en la carpeta `mods` y con
  su propio interruptor (sección de prioridades, punto 7).
- No se copian ni se reparten dibujos, sonidos ni archivos del primer juego. Aspecto propio, o lo que ya traiga la 13.5.2
  instalada por el usuario.

Por comprobar antes de prometer nada: si la 13.5.2 admite una fila de mundo más en `WORLDMAPLIST`, cuántas plantas del
primer juego ya trae, y si un jefe Zomboss existente admite otro aspecto y otros ataques solo con datos.

Pedido el mismo día:
- Terminar el menú de mods (F8).
- Arrastrar en el almanaque: hecho en M0.8.72.
- Rueda del ratón, teclado y mando: hecho en M0.8.72; falta probar un mando real.
- Registrar todavía más en el log: ventanas con su nombre original, hecho en M0.8.72.

Primera búsqueda en `libPVZ2.so` 13.5.2 (nombres en el código; no prueba que cada planta se pueda usar): 40 de las 49 plantas del
primer juego dejan rastro. Sin rastro: plantern, flower pot, coffee bean, umbrella leaf, gatling pea, gloom-shroom, cattail,
gold magnet, cob cannon. Existe el icono `IMAGE_UI_GENERIC_JALAPENO_DIFFICULTY_ICON` y 12 jefes `ZombieZombossMech_*`.

### Viabilidad del último mundo — comprobada en parte el 2026-12-23
- **Plantas:** 40 de las 49 del primer juego tienen ficha en `PLANTTYPES` de la 13.5.2; 12 se usaron en un nivel de prueba.
- **Escenario:** `ModernStage` es el jardín con césped; `TutorialStage`, el mismo jardín con tierra.
- **Jefe:** `ZombossBattleModuleProperties` es solo datos y admite el jardín. Los Zomboss que trae el juego son los del 2; el robot del
  primero necesitaría dibujos propios.
- **Niveles:** se hacen con `tools/rton_write.py` y se cargan por hot-package, igual que Mummy Memory. Hay 12 mundos en `WORLDMAPLIST`.
- **Falta comprobar:** un mundo 13 en el mapa, la llave 11, el chile negro, y plantas más fuertes solo en ese mundo.
- **Preguntado, sin respuesta:** último nivel, número de niveles, cómo se gana la llave, y dónde sirven las plantas.
- Pruebas: `D:\PVZ2PC\DESARROLLO\pruebas\ULTIMO_MUNDO` (fuera de Git).

### «La grieta» — hecho y decidido el 2026-12-23
- El usuario decidió: el mundo va en el sitio de la grieta; un solo chile, negro con tono morado; mundo ya abierto para probar; casi
  literal como el 1. Autorizó usar los archivos de **sus copias** del primer juego. Esos dibujos se generan en su PC y no se reparten.
- El Remaster no está instalado en este PC (solo quedan restos de mods en Steam); se usó el clásico de `Program Files (x86)`.
- Hecho: isla, chile, textos, 4 niveles y jefe. Detalle en IMPLEMENTATION_LOG.md (M0.8.76).
- Siguiente: césped, plantas y zombis con el dibujo del 1; el Zomboss del 1; plantas superpotentes solo aquí; llave 11 y regla para
  abrirlo; textos en otros idiomas; interruptor en el launcher.

### «Los orígenes» — 2026-12-23 (M0.8.77)
- Pedido: ese nombre; 5 huecos con 1 chile; todo con la estética del 1, con sus plantas y zombis originales; tantos niveles como un mundo normal;
  y una zona infinita a mitad del mundo.
- Hecho: todo eso, en `D:\PVZ2PC\PROBAR_GRIETA`. Detalle en IMPLEMENTATION_LOG.md (M0.8.77).
- Siguiente: niebla en los días 21–26 (hay que hacerla, el 2 no tiene); Zomboss y música del 1; textos en otros idiomas; plantas en la ficha del
  mundo; plantas superpotentes solo aquí; llave 11 y regla para abrirlo; interruptor en el launcher.

### «Los orígenes» — 2026-12-23 (M0.8.78)
- Hecho: Zomboss del primer juego, niebla en los días 21–26, textos en seis idiomas y nombres de nivel propios.
- Lo siguiente se elige en `IDEAS_PARA_APROBAR_2026-12-23.md`; nada de esa lista se empieza sin el sí del usuario.

### Llevarlo a móviles — idea del usuario, 2026-12-24 (para más adelante)
- El juego ya está en móviles; lo que allí no existe son nuestros añadidos. Lo que tendría sentido es un launcher de móvil con las versiones y
  los mismos «Extras de PC Native», y pasar del original al modificado con un clic, como en PC.
- Sin empezar ni investigar. Dudas que mirar entonces: el motor de PC traduce el juego a Windows y en un móvil no haría falta, así que los
  añadidos tendrían que engancharse de otra forma; y «Los orígenes» se crea con el primer juego de PC, que en un móvil no está.

## Saltar el tutorial (pedido el 2026-12-24)

- La 8.8.1 lo trae en su código (`UI_SkipTutorial`, `TutorialSkipLevel4Too`). En la 13.5.2 esos nombres no están:
  quedan los textos (`DIALOG_SKIP_TUTORIAL`, `DIALOG_YES_SKIP_TUTORIAL`, `DIALOG_YES_PLAYED_PVZ`,
  `DIALOG_NO_HAVENT_PLAYED`) y el dibujo `IMAGE_UI_SKIPTUTORIAL_CHALKBOARD`. No es un fallo del motor.
- Por hacer: recuperarlo como en la 8.8.1, con el dibujo y los textos originales. Sin empezar.
