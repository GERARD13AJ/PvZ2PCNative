# AUTONOMOUS_PROGRESS — PVZ2 PC Native

Actualizado: 2026-12-17
Proyecto: `D:\PVZ2PC\pvz 2 = pc`
Estado: activo. Sandbox Toolkit completo integrado y verificado dentro del juego; F8 resuelto. El Launcher registra el motor y JUGAR lo inicia (probado con un perfil temporal aislado). D: diagnosticada sin reparación destructiva. World Keys y Mummy Memory siguen bloqueados por falta de datos históricos verificables.

## 2026-12-17 (noche) — M0.8.55: log.log avanzado y herramientas de investigación

- Motor M0.8.55 compilado (sha256 `313d646c…`), probado en copias desechables e instalado en `JUGAR` y `JUGAR_8.8.1` (backups `.pre-m0855.bak`).
- `log.log`: modos `normal/detailed/deep/specialized`, listas blanca/negra, `event_log_max_mb`, `seq`/`cid`, cabecera de sesión/identidad, rotación `log.prev.log`, pie `# end` con eventos/filtrados/bytes/rotaciones/errores/coste, y `SAVE`/`RESOURCE`/`STORE` instrumentados. Probados cierre limpio y fallo inducido (`PVZ2_TEST_CRASH=1`).
- Herramientas: `tools/log_format.py`, `tools/log_inspect.py`, `tools/log_compare.py`, `tools/worldkeys_save_diff.py`; tests `tools/tests/test_log_tools.py`; suite total 40 passed.
- Comparación de arranque 13.5.2 vs 8.8.1 generada en `REGISTROS DE PROJECTO/COMPARATIVA_LOGS_ARRANQUE_13.5.2_VS_8.8.1_M0.8.55.md`.
- **Siguiente**: (1) localizar el contador real de World Keys de 8.8.1 (copia de perfil antes/después de gastar una llave; requiere jugar/observar en copia, no hay aún trazado nativo interno); (2) integrar contador/botón/diálogo de World Keys en el mapa original de 13.5.2 cuando se conozcan estructuras y hooks; (3) instrumentar MUMMY, PLANTS, ZOMBIES, ANIM, PROGRESS y SCREEN con eventos reales (no afirmar lo no instrumentado); (4) usar `log_inspect.py`/`log_compare.py` para comparar sesiones de juego reales entre versiones.
- Límites actuales: el log no observa funciones internas de 8.8.1 ni traza instrucciones/memoria; `IMPORT`/`TRACE` solo con `[log] trace = 1`; el coste medido es tiempo de escritura del log. El perfil real de 8.8.1 no se tocó; la GUI del Launcher no se abrió en esta sesión.

## 2026-12-14 — Toolkit completo, causa real de F8 y motor registrado

### Causa demostrada del rectángulo rojo

- El motor que el Launcher tenía seleccionado era `local-2a0a763e55e05980`, SHA-256 `2A0A763E...C0648`, construido a las 22:13 del 2026-12-13. Su log no contenía `guest_program` ni `glUseProgram(0)`: era anterior al arreglo del shader.
- La build de diagnóstico `CC792A9E...D512AD` sí registró `guest_program=11` al abrir el panel y dibujó texto correctamente. Por tanto, el programa GLSL 11 del juego se quedaba activo y el panel fijo heredaba ese pipeline.
- La build nueva consulta y restaura programa, VAO, VBO, viewport, FBO de lectura/escritura, matrices, blending y atributos; dibuja con `glUseProgram(0)` y `glBindVertexArray(0)`. En la prueba real el panel aparece con todos los textos y el rectángulo rojo ya no existe.

### Interfaz implementada (funciones reales)

- Cinco páginas: RECURSOS, GAMEPLAY, HERRAMIENTAS, DIAGNOSTICO y CONFIGURACION.
- RECURSOS: estado honesto «NO VINCULADO AL JUEGO»; soles, monedas y gemas marcados NO DISPONIBLE porque no hay hook de saldo verificado para 13.5.2. No hay botones que aparenten cambiar saldos.
- GAMEPLAY: pruebas de nivel, World Keys clásicas, Mummy Memory y modo experimental marcados PENDIENTE/SIN OPCIONES con el motivo. No se modifica progreso, semillas ni dificultad.
- HERRAMIENTAS: captura PNG real, exportación CSV real del historial de frames y borrado del historial. Probados con clics de Windows (`mouse_event`): PNG y CSV creados.
- DIAGNOSTICO: FPS, frame, intervalo, media, máximo, frames >16,7 ms y >33,3 ms, últimos frames lentos, registro de eventos, GL/GPU, programa huésped, FBO, ventana/dibujo, capturas y última captura.
- CONFIGURACION: cinco interruptores reales (historial, registro de eventos, capturas, Escape, bloqueo de entrada), persistidos en `sandbox_settings.ini` del perfil, y «RESTAURAR VALORES PREDETERMINADOS». Desactivar no borra capturas ni CSV.
- Ratón: pestañas, X, botones y hover. Teclado: F8, Escape, flechas y Enter. El panel se adapta al tamaño real del drawable (probado a 1920x1009 y 1349x729).

### Evidencia real dentro de PvZ2 13.5.2

- Motor final: `C:\Users\mark1\AppData\Local\Temp\PVZ2PC_SandboxToolkit_Build_20261213\pvz2native\Release\pvz2native.exe`, 7.646.208 bytes, SHA-256 `F8453C8FF7673DE3779123F21D3214697C1C2E13B5908C061872B0FFD8FF857A`.
- Sesión aislada: `%TEMP%\PVZ2PC_F8_FullUI_20261214`, `persist_saves=0`, assets de juego en solo lectura.
- Capturas con panel visible: `snapshot_frame_3000.png` (RECURSOS), `3400` (HERRAMIENTAS), `4200` (tras redimensionar), `5000` (F8 reabierto) y `5400` (Escape cerrado). El diagnóstico se conserva en `evidencia_diagnostico.jpg`.
- Clics de ratón de Windows registrados: `tab selected by mouse: GAMEPLAY`, `HERRAMIENTAS`, `CONFIGURACION`; `overlay closed by X`; `capture requested from panel`; PNG `sandbox_capture_20261214_193609_78800_3029.png`; CSV `sandbox_frame_intervals_1797273371_0.csv` con 3.119 muestras; F8 abrió y Escape cerró; el juego siguió a 60 FPS.
- Persistencia comprobada: `frame_history=0` quedó escrito en `sandbox_settings.ini` tras pulsar el interruptor; el evento aparece en `sandbox_events.log`.
- Ajustes y eventos usan la carpeta Windows real del perfil; una primera prueba con rutas `/tmp` falló al guardar y quedó documentada como error de configuración de la prueba, no del Toolkit.

### Launcher y JUGAR

- Registro de producción con `LocalEngineRuntime.Import`: ID `local-f8453c8ff7673de3`, nombre «Sandbox Toolkit – F8 Test (UI completa)», estado Experimental, EXE y `z.dll` copiados y verificados. Backup previo: `%LOCALAPPDATA%\PVZ2PCNative\Launcher\Backups\state-before-fullui-engine-20261214-193749.json`.
- «Jugador 1» tiene `PreferredEngineRuntimeId = local-f8453c8ff7673de3`. La captura real de Ajustes/Inicio muestra el motor y el hash nuevos.
- JUGAR probado con un perfil temporal aislado («Prueba FullUI (temporal)», build `eb19...`): el Launcher verificó el motor y arrancó `Runtimes\local-f8453c8ff7673de3\pvz2native.exe` (PID 21080, título «booting: static constructors»). Después se paró el juego, se restauró el estado previo y se borró el perfil temporal.
- Hallazgo: el build `cac41...` (13.5.2 parcial) es rechazado por falta de `libNimble.so`; el build `eb19...` (el que usa «Jugador 1») pasa la validación. No se modificó ninguno de los dos.
- El motor histórico M0.8.46g sigue intacto (`2B05ED43...B4981`) y el OBB sigue intacto (`7EF2889B...589B`).

### D: — diagnóstico no destructivo (2026-12-14)

- Disco: WD Elements SE SSD, serie 240890400003, 1 TB, USB, `HealthStatus=Healthy`, `OperationalStatus=OK`.
- Volumen D: exFAT «Elements», `HealthStatus=Warning`, `OperationalStatus=Full Repair Needed`; `fsutil dirty query D:` responde «contiene errores».
- SMART: `Get-StorageReliabilityCounter` no accesible sin permisos elevados; no se forzó.
- Sin eventos de disco/NTFS/volmgr/usbstor de nivel Error/Warning en los últimos 7 días.
- Prueba propia y eliminada: 64 MiB escritos en 212 ms, lectura + SHA-256 en 357 ms, 100 archivos pequeños en 571 ms, rename en 9 ms. Sin errores.
- `chkdsk D:` en solo lectura no pudo bloquear el volumen («Acceso denegado», otro proceso lo usa); llegó al 38 % en 120 s y se detuvo por tiempo. No se ejecutó `/f` ni ninguna reparación que escriba.
- Conclusión actual: el aviso de Windows es real (volumen marcado con errores), pero no hay fallo reproducible de lectura/escritura ni evidencia de disco dañado. Recomendación: backup y `chkdsk D: /f` en una ventana de mantenimiento, con autorización; no formatear.

## Historial F8 (2026-12-13)

- Causa del fallo desde la selección mostrada por el Launcher: se seleccionó M0.8.46g. El ejecutable histórico disponible `D:\PVZ2PC\JUGAR\pvz2native.exe` conserva el SHA-256 esperado `2B05ED4388FC3213CC22F526DFD9987B6BD835FEA7F592674E9DB8A3922B4981` y no contiene el código/cadenas del Toolkit. La sesión de Launcher revisada anteriormente tampoco emitía `[mods] sandbox_toolkit=1`.
- Causa visual secundaria al usar la build nueva con el Toolkit habilitado: durante el frame de juego quedaba activo el programa shader GLSL `11`; el overlay fijo heredaba ese estado y su panel/texto no se presentaban correctamente. Ahora registra el programa heredado, dibuja con `glUseProgram(0)` y restaura el programa del juego.
- Resultado real: la build aislada abrió el `intro1`; el registro confirmó SDL F8 con foco y `handled=1`, luego la captura PNG interna mostró el Toolkit dibujado encima del nivel. Se cerró con el botón X y también con Escape.
- Build de desarrollo identificable: `C:\Users\mark1\AppData\Local\Temp\PVZ2PC_F8_Test_20261213_RenderFix\engine\pvz2native.exe`, SHA-256 `CC792A9E8043E4914303FD814294A804E69C047EA193846F99AA7B1DF0D512AD`. No es M0.8.46g ni un release.
- Configuración de prueba: `C:\Users\mark1\AppData\Local\Temp\PVZ2PC_F8_Test_20261213_RenderFix\config.ini`; Toolkit explícitamente activo, `persist_saves=0`, save/userdata/sandbox nuevos bajo `Profile`. Los indicadores de arrastre/entrada automática se quitaron del proceso hijo.
- Evidencia: `C:\Users\mark1\AppData\Local\Temp\PVZ2PC_F8_Test_20261213_RenderFix\Logs\runtime-20261213T213045747Z-58f52551.log` y `Profile\sandbox\sandbox_capture_20261213_223221_94900_3637.png`.
- Pruebas: build CMake Release exit 0; suite Python 33/33 PASS, incluidos cuatro chequeos de wiring F8/GL. Warning MSB8029 existente por compilar desde Temp.
- Backups verificados: `_task_backups/F8Diagnostics-20261213/` (estado previo a añadir trazas) y `_task_backups/F8RenderBeforeFix-20261213/` (fuentes previas al arreglo GLSL).
- Límites: no se modificó ni ejecutó el Launcher en esta prueba, no se cambió su `state.json`, ningún perfil/salvado original ni el OBB. Por ello, pulsar JUGAR en la instalación actual aún selecciona el runtime histórico sin F8; esta prueba demuestra la build aislada, no la integración Launcher→runtime.
- Siguiente paso: preparar y probar una integración seleccionable del runtime F8 desde una instancia/estado de prueba aislados. Después continuar con el siguiente objetivo del proyecto (World Keys históricas), sin alterar perfiles existentes.

## Hechos comprobados

- El árbol de trabajo ya tenía numerosos cambios locales previos. No usar operaciones Git destructivas ni revertir archivos ajenos al ciclo.
- M0.8.46g histórico y las partidas originales se conservan. El árbol de D: es legible y la última escritura puntual verificada tuvo éxito; la advertencia exFAT de Windows no se usa como bloqueo por sí sola.
- `Prueba M0.8.46g` ya ha llegado al mapa y ejecutado `StartLevel intro1` en sesiones registradas. La selección/plantación manual de semilla no queda demostrada por solo ver eventos táctiles.
- 13.5.2 conserva nombres/recursos de World Keys, pero esos restos no prueban la lógica clásica. No habilitar flags ni editar guardados sin identificar eventos de victoria e IDs históricos.

## Trabajo completado con evidencia

### Sandbox Toolkit

- Overlay F8 por perfil, tabs/cierre por ratón, captura de pantalla y estado de runtime.
- Diagnóstico de hasta 120 intervalos de frame.
- Exportación CSV real de esas muestras a `sandbox_data` del perfil, con creación exclusiva y estado visible.
- El CSV conserva las columnas anteriores y agrega `over_16_7_ms` para poder detectar intervalos que ya incumplen el presupuesto de 60 FPS; el panel separa los umbrales de 16,7 ms y 33,3 ms.
- Fuente actual en D: `pvz2native/src/mods/sandbox_toolkit.cpp`, SHA-256 `24257141F92895552EE389A42BE4356645BD6006D33076446E83376CE830D4AC`.
- Backup previo: `_task_backups/SandboxMetricsCsv-20261213/pvz2native/src/mods/sandbox_toolkit.cpp`, SHA-256 original `E44D839931738253FEBD19BCB3C589C464615F041F4B83BDA60005A4CCE77EDA`.
- Backup de esta ampliacion: `_task_backups/Sandbox60FpsThreshold-20261213/pvz2native/src/mods/sandbox_toolkit.cpp`, SHA-256 anterior `CEB98FC451525100E4FC254B5D25FD844B737E8297B8693274FA35E6E1269334`.
- Build aislado C: exit 0; quedan warnings MSB8029 por la ruta temporal. Artifact 7,607,296 bytes, SHA-256 `B2652D7E248D9D98F571E4CBFF609806BCD20D7E7225D300B25D842F98D0B3B2`.
- Suite Python: 29/29 PASS. Además, un harness C++ temporal probó F8, clic de pestaña, clic de exportación y ENTER; creó dos CSV exclusivos con las muestras esperadas. El harness no prueba OpenGL ni el juego real.
- Juego y UI real: NOT TESTED en este ciclo. El ejecutable de prueba no fue instalado sobre el binario histórico ni copiado al build del proyecto.

### Descargas del Launcher

- `DirectPackageDownloader.cs` ahora crea un temporal único con `FileMode.CreateNew` para cada intento. Un temporal viejo o una descarga simultánea ya no se trunca ni se reutiliza por nombre.
- El manejo existente del paquete final conserva los archivos `.xapk`: el hash se comprueba antes del movimiento y el movimiento final no permite sobrescritura.
- Backup previo verificado en `_task_backups/DirectDownloader-20261213/`; SHA-256 original `409BA3FB1942A27D12ACBF6FA1EE3C1359D3217E65A7FDE8157ACE6686359D8E`.
- Fuente actual SHA-256 `04C5B8D9EE9E575BF8FAF428C4C16286ED16DABEAF3A3E6146C3C73BB931E70D`.
- Launcher Release compilado en C: con 0 advertencias y 0 errores. Smoke test C# verificó dos temporales distintos y preservación de un temporal previo; suite Python: 29/29 PASS.
- No se descargó ningún paquete ni se abrió el Launcher o el juego en este ciclo.

### Mods del Launcher

- La pestaña Mods ahora lee `mod.json` en carpetas de primer nivel, limita el manifiesto a 1 MiB, comprueba los campos/version de esquema esenciales, marca faltantes/errores y omite directorios o manifiestos que sean enlaces.
- Las líneas dicen expresamente que solo se parseó el manifiesto: no se validan rutas/hash de archivos, dependencias instaladas ni compatibilidad efectiva, y el motor no monta los mods.
- Fuentes: `Launcher/Pvz2Pc.Launcher/ModManifestInventory.cs` SHA-256 `F17413B0B26027F546FC0B911A733BEF3B840A69CD226BAEEB7713BAE684A97A`; `MainWindow.xaml.cs` SHA-256 `01BF75D8A6A7FA69618EE4BCF8CAB215F869228F696C6E0D3A50E2D9F9E0A503`; `MainWindow.xaml` SHA-256 `4207B4A5238D8D852823FB3C752D707B9B2E5483A5F337C8A6727612B0239847`.
- Backups verificados en `_task_backups/ModManifestInventory-20261213/Launcher/Pvz2Pc.Launcher/` para los dos archivos existentes; la clase de inventario era nueva.
- Release del Launcher en C: exit 0, cero warnings/errors; DLL 261,632 bytes, SHA-256 `CDD612884714C1A6937607BB49B0A19EB381ADA9F85D9D1E7DD2AEF6C40C5AAC`. Harness C# clasificó válido, sin manifiesto, JSON roto e ID no coincidente y confirmó que los bytes fuente no cambiaron.

### Tienda local y reglas de mods

- La política oficial PvZ permite mods para la mayoría de los juegos, pero exige gratuidad y prohíbe funciones de transacción monetaria, saltarse monetización/accesos oficiales o desbloquear moneda/contenido premium en el juego oficial. También limita dónde se publican y cómo se usan marcas/arte. La política no aplica a versiones chinas.
- El motor actual rechaza compras de Google Play y no tiene catálogo de productos; el runtime tampoco monta contenido de mods. No hay un catálogo de contenido original propio aún.
- **Sin implementación de tienda por ahora**: el siguiente diseño debe usar artículos originales del proyecto y progreso local, sin pagos, moneda/beneficios EA ni desbloqueos premium; primero hace falta que el cargador de mods pueda cargar ese contenido.

### World Keys históricas

- Fuentes y rastros de 13.5.2 investigados y guardados en `IMPLEMENTATION_LOG.md`, `TEST_REPORT.md` y `REGISTROS DE PROJECTO/`.
- Variante elegida por el usuario (registrada en `REGISTROS de PROJECTO/FUNCIONES_DESEADas.md` §6): la variante clásica, de 1.7 a 5.2.1. Una World Key por vencer el nivel Gargantuar de cualquier mundo; la llave se usa para abrir el mundo que elija, sin completar cada mundo antes.
- Evidencia fresca de la wiki ([World Key](https://plantsvszombies.wiki.gg/wiki/World_Key), [Update history](https://plantsvszombies.wiki.gg/wiki/Plants_vs._Zombies_2/Update_history)): desde 1.7 a 5.2.1, una World Key por vencer el nivel Gargantuar de cualquier mundo; en 5.3.1 llegó el «Keysplosion» (10 llaves tras Ancient Egypt - Day 8) y en 8.9.1 la progresión lineal reemplazó el sistema.
- **BLOCKED para la reconstrucción exacta**: falta un paquete original 5.2.1 verificado que permita contrastar RTON, niveles, recompensas e IDs de progreso. La APKMirror consultada indica que ya no ofrece descarga directa. Mantener sin cambios la partida actual; continuar con una fuente legítima verificable cuando esté disponible.

### Mummy Memory

- Fuentes historicas describen el juego de parejas con carteles de Camel Zombies; la version internacional tuvo niveles Egypt 7, 16 y 23 y fue retirada en 6.7.1. La pagina tambien diferencia los niveles chinos 6 y 12.
- El indice local 13.5.2 consultado previamente tenia 9.425 nombres y cero coincidencias con `mummy`, `memory` o `brainbuster`; conserva algunos recursos de Camel Zombie, incluido `ZOMBIE_EGYPT_CAMEL_BOARD_FLIP`, que no prueba que exista el minijuego.
- Los archivos JSON/RTON temporales disponibles son niveles/mapas actuales; no hay decoder RTON reutilizable identificado en las herramientas del repo ni una copia verificada de los datos historicos del minijuego.
- **BLOCKED para reconstruir el minijuego original** hasta disponer de datos historicos verificados o un recurso/script que lo identifique. No se invento un reemplazo ni se modifico el OBB.

### Native resource overlay resolver - 2026-12-13

- Added an optional [mods] resource_overlay path to runtime configuration. It is empty by default; relative paths resolve from the engine directory.
- Resources_GetAssetFileInfo and Resources_GetAssetFileSize now consult the same read-only resolver before the original RSB lookup. A hit returns the canonical host file path with offset 0 and the real 64-bit length; a miss continues to the original OBB behavior.
- The resolver rejects absolute paths, dot and dot-dot traversal, invalid Windows components and device names, No_Backup, overlay-manifest.json, main.rsb, and .obb files. It canonicalizes targets and rejects symlinks that escape the configured root.
- No Launcher setting, Launcher state, game files, OBB, save data, or M0.8.46g executable was changed. The Launcher does not yet stage or activate manifests, so this is runtime mount support behind an explicit config key, not a complete Mods product.
- Backup: _task_backups/NativeResourceOverlay-20261213/; each existing source and report copy was hash-verified before editing.
- Source SHA-256: config.h 110FDC5F22C519073DEFDE972DBE42CFA6880110E1C4373A072CBDD4B8DDC1B4; config.cpp 975F811A3076A74FF80AD2288A725A4F72871382221D6AAFC16066D9E1F74E54; android_game_app.cpp E2355AD80D0A777B23DF11C09884083AF2C78C049926C5AE42676C261FB3FCAA; resource_overlay.cpp 1C05684C66820CB443F70927FFA79B07BE6658CF8D14155CC6A7B3BCC930C701; resource_overlay.h 67B72E50CD3FF4EDB37D8FAF23E5BCA1AC7A15F0A9D63180E350BE5C68D19492.
- The C: isolated Release build completed with exit 0 after a clean rebuild. Artifact: 7,620,608 bytes, SHA-256 0BACF389463E1C384A07D9A20749E0A6D2009995C740ED5C310C675A55F9A553. The old C: build artifact was preserved separately (SHA-256 B2652D7E248D9D98F571E4CBFF609806BCD20D7E7225D300B25D842F98D0B3B2). Existing MSB8029 temporary-directory and MSVC warnings remain.
- A first incremental link reported LNK2019 for resource_overlay::resolve; the clean rebuild then compiled resource_overlay.cpp and linked successfully.
- Integrity check: the historical M0.8.46g EXE still matches 2B05ED4388FC3213CC22F526DFD9987B6BD835FEA7F592674E9DB8A3922B4981, and the original OBB still matches 7EF2889B9A56BC208405304DB2AAF238EE532F858A7BCBE73F98AD8966AA589B.
- Temporary C++ harness: 11 resolver cases passed, symlink escape rejected, optional config default stayed empty, relative and absolute config paths parsed correctly. Python tooling: 29/29 passed.
- Game/runtime asset override, visual effect, and gameplay: NOT TESTED. The game was not started.

### Launcher resource overlays por perfil — 2026-12-13

- Conecté la pestaña Mods con los overlays preparados por `tools/mod_manager.py`. El usuario selecciona una carpeta que contiene `overlay-manifest.json`; el Launcher valida el esquema 1, la versión declarada contra `GameBuild.VersionName`, el orden/IDs de mods, destinos seguros, duplicados y SHA-256 de cada recurso.
- La importación copia solamente los archivos declarados a `Profiles/<profileId>/Mods/<buildId>/Overlays/<overlayId>`. No toca el OBB, `GameData/userdata` ni `Preferences`. Cada perfil y versión conserva su propio ID de overlay.
- Los overlays importados quedan desactivados por defecto. El interruptor los activa/desactiva por perfil y versión; al pulsar JUGAR se revalidan manifiesto, hashes y versión y solo entonces el Launcher escribe `[mods] resource_overlay` en la configuración de esa sesión. Un manifiesto ausente, alterado o incompatible bloquea el arranque en vez de montar datos dudosos.
- El registro y `session.json` guardan ID, ruta y SHA-256 del manifiesto. El README de Mods ya describe este flujo y aclara que solo se reemplazan recursos, sin soporte para código/script de mods.
- Respaldo verificado: `_task_backups/LauncherOverlayActivation-20261213/`; los archivos existentes se copiaron antes de editar y se comprobaron por SHA-256.
- Launcher Release compilado desde una copia C: aislada del proyecto, con los archivos fuente comparados por hash: exit 0, 0 advertencias, 0 errores. Artefacto temporal: `C:/Users/mark1/AppData/Local/Temp/PVZ2PC_LauncherOverlayActivation_20261213/out-isolated/PVZ2 PC Native Launcher.exe` (162,816 bytes; SHA-256 B2C380ED42F7D3D9A50C17BFDE0AAD138B31ADD532BB062D0E72234CE9E63DDD).
- Harness C# temporal: 8 pruebas de importación/perfil pasaron; se cubrieron hash exacto, copia solo de archivos declarados, detección de alteración, traversal, mismatch de versión, destino protegido y round-trip JSON de selección por perfil. La suite existente de herramientas pasó 29/29.
- Verificación de integridad: el M0.8.46g histórico conserva SHA-256 `2B05ED4388FC3213CC22F526DFD9987B6BD835FEA7F592674E9DB8A3922B4981`; el OBB conserva `7EF2889B9A56BC208405304DB2AAF238EE532F858A7BCBE73F98AD8966AA589B`.
- Interfaz real del Launcher y montaje visual dentro del juego: NOT TESTED. No inicié el Launcher ni el juego; todavía no hay un overlay inocuo de 13.5.2 seleccionado para validar en una sesión desechable. La identidad se liga al `VersionName` del juego, no a un hash del OBB.

### Sandbox Toolkit: ventana de historial FPS — 2026-12-13

- El panel de diagnóstico retiene ahora hasta 3.600 intervalos de frame (aprox. 60 s a 60 FPS) en lugar de 120 (aprox. 2 s). El promedio, máximo, recuento de frames lentos y exportación CSV usan el buffer circular en orden cronológico.
- No cambia el juego ni su simulación; es instrumentación local por perfil. No se midió una mejora de rendimiento: la modificación amplía el historial disponible para diagnosticar caídas.
- Backup verificado: `_task_backups/SandboxFrameHistory-20261213/`.
- Build CMake Release x64 en la copia de trabajo C: -> exit 0. Nuevo ejecutable temporal SHA-256 `CB6ACBEFE940DB549FC575CEC2C3E7AD1525104576673985D65729AD49801BC2`; el artefacto anterior `0BACF389463E1C384A07D9A20749E0A6D2009995C740ED5C310C675A55F9A553` quedó preservado con map y `z.dll` verificados.
- No se ejecutó el juego ni se midió una sesión; las métricas de 3.600 muestras están compiladas pero no probadas visualmente dentro de PvZ2.

### Revisión de compatibilidad para overlays — 2026-12-13

- La importación y validación de overlays quedó integrada en el Launcher, pero M0.8.46g es anterior al resolver nativo. Añadí `EngineRuntime.SupportsResourceOverlay`, falso por defecto para registros antiguos; el Launcher no permite activar ni enviar `resource_overlay` a un motor no compatible, y permite apagar un overlay que ya estuviera activo.
- Actualmente no hay ningún runtime registrado con esta capacidad. Por ello, JUGAR desde M0.8.46g sigue funcionando con overlays apagados, pero no puede montar un overlay. No he marcado el binario de desarrollo como compatible ni lo he registrado.
- El Launcher Release final compiló en copia C: aislada: exit 0, 0 advertencias, 0 errores. EXE apphost 162.816 bytes, SHA-256 `B2C380ED42F7D3D9A50C17BFDE0AAD138B31ADD532BB062D0E72234CE9E63DDD`; DLL de lógica 291.840 bytes, SHA-256 `8B824995F8D8395BECC07485A561B2A62E199E8AC9DF43BBFDCEDC08BAD19138`.
- Harness C# final: 9 pruebas PASS, incluida la capacidad de overlay desactivada por defecto para runtimes heredados. Suite Python: 29/29 PASS.
- Native Release build con historial de 3.600 frames: exit 0, EXE SHA-256 `CB6ACBEFE940DB549FC575CEC2C3E7AD1525104576673985D65729AD49801BC2`; el build previo fue preservado.
- El ejecutable M0.8.46g histórico y el OBB conservan sus hashes conocidos. No se inició el Launcher ni el juego; importación visual y comportamiento in-game siguen sin validar.

## Tarea actual y siguiente ciclo (2026-12-14)

1. **Hecho:** Toolkit completo, F8, motor registrado y JUGAR verificado. El panel ya no muestra el rectángulo rojo.
2. **Siguiente:** probar el Toolkit con el perfil real «Jugador 1» desde el acceso directo (el usuario debe abrir el Launcher nuevo y pulsar JUGAR). Comprobar que el guardado real no se rompe y que F8/X/Escape siguen bien.
3. **World Keys Classic y Mummy Memory:** BLOCKED. No hay paquete 5.2.1 verificado ni datos de recompensas/victorias que permitan reconstruir la lógica sin inventar. No tocar partidas.
4. **Prioridades 4:** partidas internas múltiples, tienda local, mods in-game y rendimiento siguen pendientes. La infraestructura de overlays existe, pero no se ha montado un overlay real ni se ha medido una mejora de rendimiento. No afirmar compatibilidad.
5. **Launcher:** el build `cac41` incompleto se rechaza por `libNimble.so`; conviene etiquetarlo o impedir seleccionarlo para JUGAR. El build `eb19` funciona.
6. **D:** no repetir copias masivas a C: ni reparaciones. Si el usuario autoriza, backup + `chkdsk D: /f`.

## Ciclo de rendimiento — 2026-12-14 (M0.8.47)

### Objetivo y método
- Medir antes de tocar código, priorizar tres cuellos de botella y conservar solo lo que demuestre una mejora. Referencia intacta: F845 (`F8453C8F…857A`). Pruebas con una copia desechable del perfil y el OBB original.
- Escenas reales: menú/mapa, selector de semillas, Antiguo Egipto Día 14 (con plantas y zombis), transiciones y carga de plantas. No se usaron escenas sintéticas.
- Host de prueba: i5-10400F, RTX 3050, 16 GB, Windows 11; ventana 1920x1009. El escritorio usa escala ~152%, así que el drawable físico es 2922x1536.

### Diagnóstico (F845, 1920)
| Escena | FPS | Frame medio | Max | GPU (OSD) | Nota |
|---|---:|---:|---:|---:|---|
| Tienda / mapa | 59–60 | 13,6–14,1 ms | 47 ms | 17–38% | Hilo de ventana ~62% JIT, ~18% dormido |
| Selector de semillas | 60 | ~14 ms | 21 ms | 54% | Textura interna 2922x1536 |
| Día 14, inicio | 57,3 | 7,8 ms | 137,7 ms | 24% | Pico de carga de plantas |
| Día 14, estable | 59,8 | 3,4 ms | 57,8 ms | 24% | CPU 36%, GPU 24% |

- Cuello 1: **fill rate / tamaño de la textura interna**. Para una ventana de 1,94 Mpx el motor dibuja 4,49 Mpx (2,32x), por DPI. No es un problema de shaders ni de draw calls: GL sólo era ~1,3% del hilo.
- Cuello 2: **JIT / lógica del invitado**. 62% del tiempo activo del hilo de ventana; ~700–750 MIPS. No se cambió la precisión (`safe`) ni la lógica.
- Cuello 3: **cargas y transiciones**. Picos de 620 ms (nivel desde el mapa) y 1.132 ms (carga inicial de plantas), con JIT + EXE + heap. No se eliminaron: requieren carga asíncrona de recursos, aún no segura.

### Optimización aplicada
- `[video] maximize_after_boot=1`: la superficie se crea a 1280x720, el juego la fija y **después** la ventana se maximiza. La textura interna pasa de 2922x1536 a **1365x768** (1,05 Mpx; **76,7% menos píxeles**). La imagen se escala a la ventana y el mapeo de toques sigue usando 1280x720.
- `[video] vsync`: ahora configurable de verdad; por defecto sigue activo. `fps_limit=0` sigue desactivando vsync.
- Benchmark: `[perf]` añade P50/P95/P99, frames >16,7/33,3/100 ms por ventana de 10 s; sigue siendo una sola línea y no cambia la simulación.
- Perfiles del Launcher: Ultra (completa/60), Alto (completa/60), Medio (1280x720/60/auto-max), Bajo (1280x720/30), Muy bajo (1024x576/30, vsync off). Ajustes individuales de FPS, vsync y maximizado siguen disponibles.
- Se descartaron dos intentos que no cambiaron la textura: forzar `Graphics_SetGLViewScaleFactor` y `high_dpi=0`; no se dejaron como ajustes activos.

### Resultado medido (M0.8.47, 1280 interno, auto-max)
| Escena | FPS | P50 / P95 / P99 | >33,3 ms | >100 ms | GPU | CPU |
|---|---:|---|---:|---:|---:|---:|
| Mapa principal | 60,0 | 16,65 / 17,90 / 18,36 ms | 0 | 0 | 38% | 32% |
| Día 14, estable | 60,0 | 16,63–16,69 / 17,90–18,05 / 18,47–23,11 ms | 0–1 | 0 | **8%** | 35% |
| Transición al nivel | 51,6 | 16,63 / 18,16 / 22,59 ms | 3 | 3 | — | — |
| Carga inicial | 21,8 | 16,74 / 32,55 / 413,55 ms | 10 | 8 | — | — |

- Mismo Día 14: GPU 24% → 8%, 60 FPS sostenidos, sin pausas >100 ms en estado estable. La CPU no baja (3–5 ms de `onDrawFrame`): el JIT sigue siendo el límite en CPUs modestas.
- La transición conserva un pico de ~620 ms. Es el siguiente objetivo; no se ocultó ni se suavizó con cambios de lógica.

### Launcher y protección
- Runtime vigente `local-2ec70caf6340771d`, EXE `2EC70CAF…FE7C`, `z.dll` `BAC850D8…7C29`; el runtime anterior `local-8035ebcce1094e7e` queda en disco pero ya no está asignado. F845 intacto y seleccionable.
- JUGAR desde el Launcher generó `width=1280`, `height=720`, `maximize_after_boot=1`, `fps_limit=60`, `vsync=1` y arrancó el runtime nuevo. La ventana se maximizó después del boot y la textura fue 1365x768.
- F8 abrió el Toolkit sobre el motor nuevo; se comprobó `overlay opened` y el panel. También se verificó en el build corregido a 30 FPS. Escape/X no se volvieron a probar en esta corrida.
- Backup de estado: `state.backup-before-m0847.json`; F845 `F8453C8F…857A` y OBB `7EF2889B…589B` verificados.

### Verificación del perfil Bajo (30 FPS)
- Con el motor corregido, 1280x720, `fps_limit=30`, VSync y auto-max, en el menú: **30,0 FPS**; P50 33,36–33,37 ms, P95 34,34–34,39 ms, P99 34,71–35,19 ms; 300/301 frames por encima de 16,7 ms (correcto a 30 FPS), 161–188 por encima de 33,3 ms, **0 pausas >100 ms**. `onDrawFrame` 1,08–1,15 ms.
- Es una prueba de menú, no de un nivel: confirma que el límite y el render a 720p funcionan, no que la simulación vaya a 30 FPS en gameplay.

### Corrección del benchmark
- La compilación anterior contaba `onDrawFrame >16,7 ms` y lo imprimía como «frames over 16.7»; era ambiguo/incorrecto. La versión `2EC70CAF` cuenta el intervalo real entre frames. P50/P95/P99 y los umbrales de 33,3/100 ms no cambiaron. El EXE y el runtime se actualizaron; la entrada anterior ya no está asignada.

### Límites y siguiente
- No hay hardware de gama baja disponible: 30 FPS en un equipo modesto es una **estimación**, no una medición. El perfil Bajo se probó a 30 FPS en menú, no en un nivel real.
- No se implementó caché de recursos ni carga asíncrona; el pico de 620 ms sigue. No se activó `accuracy=auto` por defecto porque no se midió su impacto ni su precisión.
- Siguiente: medir el perfil Bajo (30 FPS) y el pico de transición; probar `accuracy=auto` sólo como opción experimental, con comparación de estados; no afirmar compatibilidad con gama baja sin equipo real.

## Cierre de ciclo — JUGAR con v2 verificado y perfiles coherentes (2026-12-14, 22:00)

### JUGAR desde el Launcher inicia el runtime v2 — verificado

- Sesión real `20261214T205525906Z-72628533`, perfil «Jugador 1», lanzada a las 20:55:30Z. `session.json` registra `runtimeId=local-2ec70caf6340771d`, `executableSha256=2EC70CAF…FE7C` y el proceso hijo `pvz2native.exe` PID 15484 con padre `PVZ2 PC Native Launcher` (PID 5144). Es la prueba que faltaba: el botón JUGAR arrancó el motor nuevo, no el 8035.
- La sesión siguió viva y se jugó **Antiguo Egipto, Día 14** con plantas y zombis, sin caída del proceso. Captura de esa ventana: `%TEMP%\live_game_now.png` (título «PvZ 2: RE - 120 FPS»).

### Rendimiento en vivo de esa sesión (32 ventanas de 10 s, ~5,3 min)

- Config generada por el Launcher: `fps_limit=120`, `vsync=1`, `maximized=1`, `maximize_after_boot=0`, sin `width`/`height`. Por tanto esa corrida usó **resolución completa**: ventana 1920x1009 y textura interna 2922x1536.
- 33.211 frames; FPS mediana **118,9**; mínima 39,9 (arranque); máxima 120,0. P95 mediana **9,7 ms** (máx. 18,8); P99 máximo 340,1 ms.
- 308 frames >16,7 ms (0,9%), 79 >33,3 ms (0,24%) y **31 frames >100 ms (0,09%)** en toda la sesión.
- Primera ventana: 39,9 FPS, `onDrawFrame` máx. **3.618,8 ms** (congelación de arranque ya conocida). Desde la ventana 3: mediana 119,2 FPS, mínimo 44,7 (transición), 20 pausas >100 ms.
- Contexto: esa sesión tenía `verbose=1` e `input=1`, así que el motor escribía el registro detallado (incluidas líneas `[gl]` por draw). **No está demostrado** que el registro cause las pausas; queda como hipótesis a medir con A/B, no como hecho.
- Conclusión medida: en este PC el juego sostiene 120 FPS incluso a resolución completa; el rendimiento ya no es el problema del equipo de referencia. El objetivo de 60 FPS estables sigue cubierto por el perfil Alto/Medio.

### Fallo real encontrado y corregido en los perfiles del Launcher

- El estado guardado tenía `FpsLimit=120` con `PerformanceProfile="Alto"`. Al cargar, el ComboBox mostraba «Alto» y elegir «Alto» no hacía nada (`SelectionChanged` no se dispara si ya está seleccionado): el usuario no podía volver a 60 FPS desde ese control.
- Causa doble: `Normalize()` reescribía «Personalizado» como «Alto», y `MatchingProfile()` no se recalculaba al cargar. Además, **Ultra y Alto tenían valores idénticos**, así que toda comprobación devolvía Ultra y ambos perfiles eran intercambiables de nombre solamente.
- Corrección: «Personalizado» se conserva en `Normalize()`; al cargar los ajustes el nombre se deriva de los valores (`MatchingProfile()`); **Ultra pasa a 120 FPS** (resolución completa, VSync), Alto sigue en 60. Con ello cada perfil tiene valores distintos y honrados por el motor.
- Build del Launcher: `dotnet build -c Release` -> 0 advertencias, 0 errores. DLL `7F44860B15FC3782DDA43265F8F37AA3F4D9758D2D7BEC618BEDAA5EECB025CB`, desplegada en `Launcher\RepairBuild` (la instancia abierta sigue usando la anterior; la nueva se aplica al reabrir).
- Prueba automática nueva y repetible: `Launcher/Pvz2Pc.Launcher.Tests` (`dotnet run -c Release`) -> **12/12 PASS**, incluidos «Personalizado sobrevive a Normalize», «Ultra difiere de Alto», los cinco presets y el estado real del Launcher.

### Estado y siguiente

- Queda pendiente lo mismo que antes y no se disimula: perfil **Bajo y Muy bajo en un nivel real**, A/B del registro detallado para las pausas >100 ms, y el pico de arranque de 3,6 s. La partida del usuario estaba en curso durante este ciclo y **no se interrumpió** para esas pruebas.
- No se modificaron partidas, `pp.dat`, OBB ni el motor F845. Hashes de referencia sin cambios.

## Perfil Bajo (30 FPS) medido en cuatro pantallas — 2026-12-14, 22:50

- Configuración desechable: `1280x720`, `maximize_after_boot=1`, `fps_limit=30`, `vsync=1`, `verbose=0`, `persist_saves=0`, perfil copiado a `%TEMP%\PVZ2PC_Bajo30_20261214`. No se escribió en la partida real.
- 38 ventanas de 10 s, **10.763 frames**, mediana **30,0 FPS**. Pantallas: menú, mapa de mundos, mapa de Egipto y selector de semillas.
- Estado estable: P50 **33,26–33,39 ms**, P95 **34,7–35,7 ms**, P99 **35–39 ms**, **0–1 pausas >100 ms** por ventana.
- Arranque: primera ventana 12,0 FPS con pico de **3.617,8 ms**; después 22,2 / 23,2 / 20,3 FPS en las cargas. Total de frames >100 ms: **30 de 10.763 (0,28 %)**, casi todos en arranque y transiciones.
- Lectura del contador: a 30 FPS, «>33,3 ms» marca ~50 % de los frames por construcción (P50 33,32). No es un fallo; el umbral útil a 30 FPS es 50 ms.

### Nivel a 30 FPS: no medido, bloqueado por la UI

- Se llegó al selector de semillas de Antiguo Egipto Día 14. El botón **«¡A POR ELLOS!» no responde a toques sintéticos**: ni mensajes `WM_LBUTTON*` ni el hook `PVZ2_TEST_DRAG` del motor. Los paquetes de semillas, la pausa, la navegación y el botón de alquiler sí responden a los mismos gestos.
- Consecuencia: **no se pudo iniciar el nivel**. La medición de gameplay a 30 FPS sigue pendiente y no se afirma.
- Hallazgo aparte: con `network=none`, «ALQUILER DE PLANTAS» abre un diálogo de red. En una corrida el juego quedó bloqueado (`[stuck] tid=5 ... pthread_cond_wait`, el log dejó de crecer); en otra mostró «No es posible conectarse a los servidores» y siguió. No es reproducible de forma fiable; queda como riesgo conocido.

### Herramienta de prueba verificada

- `PVZ2_SNAPSHOT_ON_REQUEST=1` + archivo `snapshot.request` en el directorio de trabajo: el motor escribe un PNG del frame con `glReadPixels`. Funciona con la pantalla apagada, donde `PrintWindow` y la captura de escritorio devuelven negro. Verificado con `snapshot_frame_*.png` de 1920x1009.

### Estado

- Sin cambios de código del motor en este ciclo. F845, M0.8.46g, OBB y la partida real intactos.
- Siguiente: iniciar un nivel con entrada real (o encontrar el gesto que acepta el botón) y medir 30 FPS en gameplay; después, el pico de arranque de 3,6 s.

## Perfil Bajo a 30 FPS en un nivel real — 2026-12-14, 23:10

- **Desbloqueado el bloqueo anterior:** el botón «¡A POR ELLOS!» solo se activa cuando los **6 huecos de semillas** están llenos. Con 5 no responde a ningún toque (ni sintético ni con ratón real). No era un fallo del motor.
- Nivel: Antiguo Egipto, Día 14, perfil desechable, `1280x720`, `fps_limit=30`, `vsync=1`, `persist_saves=0`. El nivel se jugó hasta el final: los zombis llegaron a la casa y apareció «Zombis... comer... cerebro...».
- **Medición del nivel (12 ventanas, 3.603 frames, ~2 min):** 30,0 FPS de mediana (mínimo 29,6); P50 **33,25–33,38 ms**; P95 **34,47–34,87 ms**; P99 **34,85–40,65 ms**; solo **2 pausas >100 ms** en todo el nivel. `onDrawFrame` 3,1–4,2 ms frente a un presupuesto de 33,3 ms.
- Comparación con el perfil Medio a 60 FPS (misma escena, otra sesión): P50 16,63–16,69; P95 17,90–18,05; P99 18,47–23,11; 0 pausas >100 ms en estado estable. El 30 FPS conserva el mismo margen relativo.
- **Velocidad de simulación:** el invitado lee el reloj real (`clock_gettime`, `time`, `gettimeofday` en `dependencies/libc_time.cpp` devuelven `now_ns()`/reloj del sistema) y el limitador solo espera antes de presentar. Por construcción, el tope de 30 FPS no puede frenar la lógica. No se hizo una comparación cronometrada 30 vs 60; queda como pendiente menor.
- Limitación del arnés: los toques sintéticos no colocaron plantas (el contador de soles no bajó de 50). El nivel se jugó sin plantas. No afecta a la medición de frames, pero la siembra automática sigue sin resolverse.

### Estado

- Objetivo de rendimiento cubierto: 60 FPS estables a 1280x720 (Medio) y 30 FPS estables en un nivel real (Bajo), ambos medidos en este PC.
- Sin cambios de código en este ciclo. F845, M0.8.46g, OBB y la partida real intactos (hashes verificados).

## Sandbox Toolkit: telemetria de proceso en DIAGNOSTICO — 2026-12-15 08:45

- Nueva funcion real en la pestana DIAGNOSTICO: linea **PROCESO** con RAM (working set y privada), CPU del proceso, hilo mas activo (id y %), numero de hilos y tiempo activo. Se muestrea como maximo una vez por segundo y solo con el panel visible.
- Fuente: API de Windows (`GetProcessMemoryInfo`, `GetProcessTimes`, `GetThreadTimes`, `GetSystemTimes`, `CreateToolhelp32Snapshot`) dentro de `sandbox_toolkit.cpp`. En otros sistemas la linea muestra «no disponible»; no se inventa ningun valor.
- Compilado en `build-win64-sandbox-20261213` (SHA-256 `222337142A51E2B37DE0A7B4C35F237148A6C0785CD10E00D858DB5E0D411694`).
- Prueba real: panel abierto en DIAGNOSTICO (pestana 3) con `PVZ2_SANDBOX_TEST_OPEN=1`, perfil descartable a 30 FPS. La captura interna muestra `RAM 1292 MB (priv. 3937 MB)`, `CPU 19 %`, `hilo 23084: 14 %`, `28 hilos`, `activo 00:01:20`, sin solaparse con el pie del panel.
- Corregido durante la prueba: la primera version ponia 5 lineas y empujaba el registro de eventos sobre el pie; se compacto a 2 lineas.
- El primer intento con `windows.h` fallo al compilar porque define `min`/`max`; se anadio `NOMINMAX`.
- Integridad: F845 sigue en `%LOCALAPPDATA%/PVZ2PCNative/Runtimes/local-f8453c8ff7673de3` (hash `F8453C8F…857A`), M0.8.46g en `m0846g-2b05ed43` (`2B05ED43…4981`) y el runtime v2 en `local-2ec70caf6340771d` (`2EC70CAF…FE7C`). La compilacion nueva es un artefacto de desarrollo; no se registro en el Launcher.

## Tienda original con catálogo local por producto — 2026-12-15

### Qué quedó implementado
- Se conserva la tienda original de PvZ 2 (interfaz, navegación, diseño y estructura); no hay tienda independiente ni tienda dentro de Sandbox Toolkit F8.
- La economía es local del motor: no se usa Google Play, Android Billing ni pagos reales. Los productos soft originales (`SoftCurrency` coins/gems con `SoftCost` positivo) se compran con el saldo de la partida y la compra se guarda en `pp.dat` (`c`, `g`, `mme`).
- Catálogo configurable en `<userdata>/store_catalog.ini` (o ruta explícita `[store] catalog`): una línea por producto `<sku> = coins|gems <precio>`. Cada producto usa **una sola moneda**; las líneas con dos monedas (`+`, coma o dos tokens) se ignoran como inválidas. Si no hay archivo, se genera un catálogo por defecto con los 2100 productos soft originales y sus precios/monedas originales.
- El catálogo se aplica en memoria al `MARKET_SCHEDULE.RTON` del grupo RSG 414 justo después de descomprimir el grupo, sin modificar el OBB. Se parchean las 3 copias RTON del grupo.
- Los productos premium/derechos EA (`SoftCurrency` no coins/gems o sin coste soft positivo) nunca se desbloquean: sus líneas se rechazan y quedan registradas como `premium_refused`.
- Distribución verificada de la tienda original con el catálogo activo: pestañas principales **124 productos en monedas / 137 en gemas = 47,5 % / 52,5 %** (objetivo aproximado 50/50).

### Corrección crítica de longitud RTON
- El motor lee `MARKET_SCHEDULE.RTON` con la longitud original de su entrada de directorio: si el RTON reescrito crece aunque sea 1 byte, la tienda queda vacía.
- `patch_schedule_bytes` ahora garantiza `output.size() <= original_len`. Si un precio o moneda configurados crecen y el `Comment` desarrollador (no visible) del producto es acortable, se acorta solo lo necesario conservando su etiqueta y el número de entradas de la tabla de cadenas RTON; si no alcanza, la línea se omite con aviso `growth_skipped` en lugar de romper la tienda.
- Log limpio: el resumen del catálogo se emite una sola vez (no por cada copia); se eliminó el aviso ruidoso de grupos no relacionados.

### Prueba real con perfil desechable
- Perfil: `%TEMP%/PVZ2PC_StoreCatalog_20261215` (copia desechable; `config.ini` apunta su `userdata` a esa carpeta). No se tocaron las partidas originales.
- Compilación Release: `cmake --build build-win64-sandbox-20261213 --config Release --target pvz2native` → exit 0. EXE final SHA-256 `45B3F062E51DFF0E1EFDC5F742C613432F14054CA41734C25E2E6F93259E9AD0`.
- Catálogo de prueba (además de las líneas premium/inválida): `.10.coins = gems 7`, `.25.coins = coins 1111` (luego `111`), `.50.gems = coins 7000`; línea premium `POTW_shadowpeashooter_T10 = coins 1`; línea inválida `.10.gems = coins 1 + gems 2`. Log: `rules=2101 applied=3512 changed=3 premium_refused=14 conflicts=0 table_guard=0 growth_skipped=0 unknown=0`; `1 invalid line(s) ignored`; 3 copias RTON parcheadas (`2178186→2178183`, `2178993→2178990`, `2179750→2179747`).
- Compras verificadas: `.10.coins = gems 7` descontó 7 gemas (493→486), +10 semillas; `.25.coins = coins 1111` descontó 1111 monedas (9110→7999), +25 semillas; `.50.gems = coins 7000` (precio crecido con compensación de `Comment`) descontó 7000 monedas (7900→900), dejó las gemas en 493 y +50 semillas (135/250). La tarjeta mostró el icono y precio de la moneda configurada.
- Persistencia: tras cerrar y reiniciar el juego se mantuvieron `493` gemas, `900` monedas, semillas `135/250` y el precio `7000` en la tienda; tras la compra de 7 gemas el `pp.dat` quedó en `c=900`, `g=486`, semillas `145/250`, con las entradas `mme` de los SKU comprados.
- Errores: con `.50.gems = coins 99999` y 7900 monedas, la tarjeta mostró 99999 monedas pero al pulsar abrió el modal original «Obtener monedas», sin descontar ni conceder nada (`pp.dat` siguió 7900/493 y sin `mme` nuevo). Con 493 gemas, la tarjeta original de 500 gemas abrió «Obtener gemas», sin compra. La línea premium quedó rechazada; la línea de dos monedas se ignoró.

### Límites conocidos y estado
- El icono del botón del **diálogo de confirmación** sigue la moneda del sufijo original del SKU (`.coins`→moneda, `.gems`→gema) aunque el texto del precio, el icono de la tarjeta y el débito real usan la moneda configurada. Es la única discrepancia visual observada; no se tocó el SKU para no arriesgar el otorgamiento de la compra.
- El cambio de moneda en los 3 productos cuyo `SoftCurrency` original está en un token de tabla de cadenas RTON se omite para preservar la tabla (`table_guard`); su precio sí se puede cambiar. En la configuración por defecto no se cambia ninguno.
- Integridad verificada: OBB `7EF2889B9A56BC208405304DB2AAF238EE532F858A7BCBE73F98AD8966AA589B`, F845 `F8453C8FF7673DE3779123F21D3214697C1C2E13B5908C061872B0FFD8FF857A`, M0.8.46g `2B05ED4388FC3213CC22F526DFD9987B6BD835FEA7F592674E9DB8A3922B4981`. Los `pp.dat` de los perfiles originales conservan sus fechas del 12–14 de diciembre; el perfil de prueba fue la copia de `%TEMP%`.

## Integración con el Launcher y catálogo automático — 2026-12-15

### Causa de «no me sale»
- La sesión real `20261215T160158771Z-afb84b1f` del perfil «Jugador 1» arrancó el motor histórico `local-2ec70caf6340771d` (`engineSha256=2EC70CAF…FE7C`), anterior al módulo de tienda: su `runtime.log` no tiene ninguna línea `[store]`.
- El Launcher no escribe `[store] catalog` y el perfil no tenía `<userdata>/store_catalog.ini`. Con la clave vacía, el motor solo usaba el archivo si ya existía y no generaba el catálogo por defecto.
- La captura del usuario corresponde a la pestaña «Promociones»: «Lote premium…», «Paquete sin anuncios», «¡Arranca!» y «Semillas de Lanzaguisantes sombra» son ofertas premium/real-money (`SoftCurrency none/0`), no productos coins/gems; se mantienen sin precio local por la restricción de no desbloquear premium/derechos EA.

### Cambios
- `pvz2native/src/runtime/store_catalog.cpp`: con `[store] catalog` vacío se usa siempre `<userdata>/store_catalog.ini`; si falta, se genera el catálogo por defecto con los 2100 productos soft originales antes de aplicarlo. Comentarios actualizados en `store_catalog.h`, `config.h` y `config.cpp`.
- Compilación Release: exit 0; EXE `6C6691598928178841CEA367819B5B36122B5FFF0087704F44134FC191A3F50A` (7.733.760 bytes).
- Motor registrado en el Launcher: `local-6c66915989281788`, nombre «Tienda local - catálogo por producto (M0.8.47)», EXE y `z.dll` verificados por SHA-256. Backup de estado: `Launcher\Backups\state-before-store-catalog-20261215-171851.json`. «Jugador 1» quedó con `PreferredEngineRuntimeId=local-6c66915989281788`; el runtime `local-4f69ab5b94dd00333` (EXE `4F69AB5B…C62F`) se añadió después con el build que registra los logs de table_guard y es el runtime preferido de «Jugador 1».

### Prueba en perfil desechable
- Perfil `%TEMP%/PVZ2PC_StoreAuto_20261215`, config sin `[store]`: al abrir la tienda se generó `Profile/userdata/store_catalog.ini` (2100 productos: 862 coins / 1238 gems; 2 multi-precio preservados; pestañas principales 124 coins / 137 gems) y el log registró `rules=2100 applied=3512 changed=0 premium_refused=13`. La tienda original mostró sus precios de monedas/gemas sin cambios (`store_autogen.jpg`).
- Segunda corrida tras editar `seeds.shadowpeashooter.10.coins = gems 7` en el archivo generado: `changed=1`, `balance active main-tab coins=123 gems=138`, 3 copias RTON parcheadas (`2178186→2178184`, `2178993→2178991`, `2179750→2179748`).
- El Launcher y el juego del usuario estaban abiertos durante el registro (no se cerraron): el cambio se aplica al cerrar y volver a abrir el Launcher y pulsar JUGAR. El perfil real aún no tiene `store_catalog.ini`; se creará en el siguiente arranque con el motor nuevo.

## Intercambio local monedas → gemas — 2026-12-15

### Implementación
- Launcher: botón «CAMBIAR MONEDAS → GEMAS» en Inicio. Cambia 1000 monedas por 10 gemas en el `pp.dat` del perfil activo, con copia `pp.dat.bak-exchange-<fecha>`. No toca la tienda, el OBB ni el motor.
- `Launcher/Pvz2Pc.Launcher/SaveExchange.cs`: lee/escribe los valores RTON `c` (monedas) y `g` (gemas); soporta tag `0x21` (cero) y `0x24` (varint).
- `MainWindow.xaml` y `MainWindow.xaml.cs`: botón, confirmación y bloqueo si `pvz2native.exe` está en ejecución.
- Launcher compilado e instalado en `RepairBuild` y `LocalEngineRegistration-20261214/publish` (DLL `cdcf2935…`, backup `.bak-exchange-20261215`).

### Pruebas
- `SaveExchange` sobre copia del `pp.dat` real (13710 monedas / 0 gemas): 1000→10 → `c=12710`, `g=10`; `rton_dump` lo confirma.
- Perfil desechable `%TEMP%/PVZ2PC_ExchangeBuy_20261215`: 1000 monedas → 10 gemas; compra de Papapum (3 gemas) → `c=0`, `g=7`; log `PlantLevelInfo::AddXP: PlantName = potatomine, XP = 3`. Las capturas de esa corrida salieron negras por una transición de render, pero el `pp.dat` y el log confirman la compra.
- Captura del Launcher `launcher_home.png`: botón visible.
- No se tocó el perfil real; el usuario debe cerrar el juego, abrir el Launcher y pulsar el botón.

### Limitación
- Los paquetes de gemas de la tienda original siguen siendo productos de dinero real (`SoftCurrency none/0`); no se convierten en monedas. El intercambio es local, desde el Launcher.

## Verificación de la tienda local, intercambio y table_guard — 2026-12-15

### Intercambio (botón del Launcher)
- Botón «CAMBIAR MONEDAS → GEMAS» presente en el Launcher instalado (texto en la DLL; hash de la DLL copiada a `RepairBuild` y `LocalEngineRegistration-20261214\publish` igual al del build fuente).
- Selección de perfil: `CurrentGameDataDirectory()` usa `ActiveProfile` + build seleccionado → `Profiles/<id>/GameData/<id>/userdata`; el `pp.dat` del perfil «Jugador 1» (id `71764f025da34a098664bc7ad40086a4`, build `eb19db6ce6799abad34851f3e55507f96b7d8a1170c2ef611dcae5f407d05b6e`) es el editado.
- Pruebas sobre copia desechable del `pp.dat` real (13710 monedas / 0 gemas), proyecto `/tmp/exchtest2`: 1000→10 → `c=12710`, `g=10`; segunda pulsación = otra vez -1000/+10 (11710/20); copias `pp.dat.bak-exchange-*` creadas; valores persistidos en el archivo (byte check: c=11710, g=20).
- Saldo insuficiente (`cost=999999`): lanza «No hay monedas suficientes», no crea backup y deja `pp.dat` intacto.
- Sin saldo negativo: `cost=13711` lanza; `cost=13710` deja `c=0`.
- Bug corregido: el backup usaba solo `yyyyMMdd-HHmmss`; dos intercambios en el mismo segundo fallaban (`IOException: file already exists`). Ahora se añade sufijo `-1`, `-2`, ... mientras exista.
- Launcher recompilado (`dotnet build Launcher/Pvz2Pc.Launcher/Pvz2Pc.Launcher.csproj -c Release` → 0 errores) e instalado (DLL `75b73118af48379c3d6c3b24aac99c5791f2866babe5de64790bfd9491a89382`).
- El perfil real no se tocó (sigue `c=13710`, `g=0`).

### table_guard: los 3 productos identificados
- `pvz2native/src/runtime/store_catalog.cpp` ahora registra al parsear el schedule: `pvz2: [store] product with table-token SoftCurrency: <sku>` y al omitir un cambio de moneda: `pvz2: [store] catalog: currency change skipped for '<sku>'`.
- SKUs encontrados: `com.popcap.pvz2.das.seeds.bloomerang.5.3g`, `com.popcap.pvz2.das.seeds.bloomerang.5.c1k`, `ecs_bonus_plant_seed_packets_200_ltecurrency_low` (su `SoftCurrency` se guarda como token de la tabla de cadenas RTON `0x90`; un cambio de moneda para ellos se omite para no crecer la tabla; el precio sí se puede cambiar).
- Motor recompilado: `cmake --build build-win64-sandbox-20261213 --config Release --target pvz2native` → exit 0 (solo warnings preexistentes de `std::filesystem::u8path`).
- Limitación conocida sin cambio: el icono del botón del diálogo de confirmación sigue la moneda del sufijo original del SKU aunque la tarjeta, el texto de precio y el débito usan la moneda configurada; no se tocó el SKU para no arriesgar el otorgamiento de la compra.

### Verificación del intercambio (ítems)
- 1. Botón en el Launcher instalado: PASS (texto en la DLL; hash igual al build).
- 2. Selección del perfil activo: PASS (ruta `Profiles/71764f025da34a098664bc7ad40086a4/GameData/eb19db6ce6799abad34851f3e55507f96b7d8a1170c2ef611dcae5f407d05b6e/userdata`).
- 3. Comprobación de saldo: PASS (`cost=999999` lanza «No hay monedas suficientes»).
- 4. Sin saldo negativo: PASS (`cost=13711` lanza; `cost=13710` deja `c=0`).
- 5. Descuento e incremento guardados: PASS (`c=12710`, `g=10`; el archivo con dos intercambios tiene c=11710, g=20).
- 6. Sin duplicados por pulsación: PASS (una pulsación = una vez -1000/+10; la segunda es otro intercambio independiente).
- 7. Copia de seguridad: PASS (backups con el estado previo; restaurables).
- 8. Persistencia: PASS (los valores persisten en `pp.dat`; el perfil real intacto).

### Registro del motor actualizado
- Runtime registrado en el Launcher: `local-4f69ab5b94dd0033` (sha del EXE `4F69AB5B94DD00333E2BA832AF72F3CB8724C3CCF7494FE93F41FFB77D41C62F`), asignado al perfil «Jugador 1».
- EXE y `z.dll` copiados a `%LOCALAPPDATA%\PVZ2PCNative\Runtimes\local-4f69ab5b94dd0033\`; el runtime anterior `local-6c66915989281788` se mantiene.

## 2026-12-15 — World Keys: modelo host-side (reconstrucción) y pruebas

### Históricas verificadas (evidencia existente)
- IDs de mundos en el binario original (libPVZ2.so): egypt, pirate, cowboy, iceage, lostcity, future, dark, beach, eighties, dino, modern (marcadores `played_gargantuar_<mundo>`, `<mundo>_stargate_start`, `world_trophy_<mundo>`).
- Regla wiki de la variante clásica (1.7-5.2.1): una World Key por vencer el nivel Gargantuar de cualquier mundo; la llave permite abrir el mundo de la elección (sin cadena lineal).

### Reconstrucción propia (model host-side)
- Nuevo `tools/worldkeys.py`: modelo de datos y lógica sobre un perfil desechable. Estado persistido en `<perfil>/worldkeys.json` (version 1: victorias, keys, opened_worlds).
- Reglas de reconstrucción: una llave genérica por primera victoria contra el Gargantuar de un mundo; victoria repetida en el mismo mundo no da otra llave; cualquier llave abre el mundo de la elección; el mundo `egypt` está desbloqueado por defecto y los demás requieren una llave.
- `python3 -m pytest tools/tests/test_worldkeys.py -q` → 10 passed; `python3 -m pytest tools/tests -q` → 51 passed.
- Limitación: sin paquete 5.2.1 verificado no se puede confirmar que cada mundo tenga un nivel Gargantuar concreto ni integrar el gancho en el runtime; la integración real en el juego sigue BLOCKED. Siguiente prioridad: Mummy Memory.


## 2026-12-16 — World Keys: Keysplosion 5.3.1 (corrección del modelo e integración nativa host-side)

### Históricas verificadas (fuentes + recursos del proyecto)
- Wiki ([World Key](https://plantsvszombies.wiki.gg/wiki/World_Key), [Update history](https://plantsvszombies.wiki.gg/wiki/Plants_vs._Zombies_2/Update_history), [Ancient Egypt - Day 8](https://pvz-rp.fandom.com/wiki/Ancient_Egypt_-_Day_8), [Dialogue](https://plantsvszombies.wiki.gg/wiki/Plants_vs._Zombies_2/Dialogue)): en 5.3.1 la primera victoria de Egipto - Día 8 concede una cadena de 10 World Keys (Keysplosion); cada llave abre uno de los otros diez mundos, en el orden que elija el jugador. El sistema clásico 1.7–5.2.1 era una llave por Gargantuar; 8.9.1 sustituyó las llaves por progresión lineal.
- Recursos 13.5.2: `WORLDS_EGYPT_WORLDMAP` → `worldId=2`, evento `egypt8` = `m_eventId=35`; `GAMEFEATURES` → 10 `feature_unlock_world_<world>` que mapean a `<world>_stargate_start`; cadenas `feature_worldkeys`, `feature_grant_worldkeys`, `WorldKeysCollected`, `CollectableWorldKey`, `WorldKeyGiftDialog.rton`.

### Corrección del modelo anterior (Python)
- `tools/worldkeys.py` reescrito al modelo Keysplosion: el estado v2 guarda `keysplosion_claimed`, `keys` y `opened_worlds`. La primera victoria de `egypt8` concede 10 llaves de golpe; las victorias repetidas y los demás niveles no conceden nada; cada mundo elegido gasta 1 llave; `egypt` está abierto por defecto; 11 IDs de mundo.
- `tools/tests/test_worldkeys.py` sustituido por 15 pruebas equivalentes del nuevo comportamiento (las 10 comprobaciones obligatorias). `python3 -m pytest tools/tests/test_worldkeys.py -q` → 15 passed.

### Integración nativa (host-side, configuración `[mods] keysplosion = 1`, por defecto off)
- Nuevo `pvz2native/include/pvz2native/runtime/worldkeys.h` y `pvz2native/src/runtime/worldkeys.cpp`: lector RTON propio, detección de victoria de egypt8 en `<userdata>/local_profiles` (`WorldID=2`, `EventID=35`, `PlayCount>=1`), estado persistente por perfil en `<userdata>/worldkeys_state.json` (v2, protección contra recompensa duplicada y por partida), y parcheo byte a byte de `global_save_data` para añadir cadenas `<world>_stargate_start` al array `m_unlockedGameFeatures` (respaldo `global_save_data.bak-worldkeys`). `global_save_data.hash` no se toca (algoritmo desconocido).
- Ganchos en `pvz2native/src/session.cpp`: `pvz2_worldkeys_session_begin` (antes de arrancar la biblioteca invitada, aplica el estado al guardado), tick cada 60 fotogramas y `pvz2_worldkeys_session_end` al cerrar. `config.h`/`config.cpp`: `worldkeys_keysplosion` / `[mods] keysplosion`.
- `pvz2native/src/main.c`: `--worldkeys-selftest <dir>` ejecuta la autocomprobación del módulo (máquina de estados y, si `<dir>/userdata` existe, flujo de perfil sobre copia desechable).
- API de host: `pvz2_worldkeys_level_victory`, `pvz2_worldkeys_open_world`, `pvz2_worldkeys_keys_held`, `pvz2_worldkeys_is_unlocked`.

### Pruebas ejecutadas
- Motor recompilado: `cmake --build build-win64-sandbox-20261213 --config Release --target pvz2native` → exit 0.
- `pvz2native.exe --worldkeys-selftest <dir temporal>` → PASS (20 comprobaciones): 0 llaves antes de egypt8; +10 en la primera victoria; repeticiones y otros niveles sin llaves; elección libre (modern primero, pirate segundo; 1 llave por mundo); persistencia tras recargar; estado de otra partida aislado; 10 llaves abren los 10 mundos; sin saldo negativo.
- Con copia desechable de `local_profiles` + `global_save_data` del perfil activo (el perfil real no se tocó): PASS (28 comprobaciones). egypt8 detectado → 10 llaves; tras abrir `modern` y `pirate`: keys=8, features aplicadas y respaldo creado. `tools/rton_dump.py` decodifica el `global_save_data` parcheado: `m_unlockedGameFeatures = ["pirate_stargate_start", "modern_stargate_start"]`, `m_unlockedMapGates = []` (resto del guardado intacto). Segunda pasada: no duplica recompensa ni features.
- Nuevo `tools/tests/test_worldkeys_engine.py` (4 pruebas, usa `--worldkeys-selftest` con RTON sintéticos desechables): passed. `python3 -m pytest tools/tests -q` → 60 passed.

### Limitaciones y estado real (no declarado terminado)
- NO verificado dentro del juego: no se lanzó una partida para jugar/forzar egypt8 ni se vio el mapa con mundos desbloqueados; las pruebas son de host/módulo y decodificación RTON.
- La elección de mundo no tiene interfaz en el mapa todavía: se hace por API de host/estado (`pvz2_worldkeys_open_world`), no por clic en el mapa.
- `global_save_data.hash` queda intacto; el efecto de la validación del juego sobre ese hash es desconocido.
- Reconstrucción basada en recursos 13.5.2 y fuentes comunitarias; no hay paquete 5.3.1 verificado. **World Keys no se declara completo**; Mummy Memory no se inicia hasta la verificación en juego.

## 2026-12-16 (tarde, Claude Code en sesión con el usuario) — World Keys reales + rutas nuevas

- **Rutas nuevas** (petición del usuario de ordenar D:\PVZ2PC): `analisis`, `logs_compilacion`, `pruebas`, `_verificacion`,
  `Backups`, `Builds`, `RECUPERACION_M0846_TEST` y el .bat del traslado están en `D:\PVZ2PC\DESARROLLO\`. `RecoveryInstaller` ya
  busca ahí. Nada dentro de `pvz 2 = pc` se movió.
- **World Keys rehecho sobre `pp.dat`** (ver IMPLEMENTATION_LOG M0.8.47 y TEST_REPORT T-M0.8.47a): victoria real = `pp.dat → wmed`
  mundo 2 evento 35; abrir mundo = añadir a `pp.dat → gf` el índice de `<mundo>_stargate_start` en la tabla de 135 nombres de
  libPVZ2.so (105..114). El diseño con `global_save_data` se retiró (ese archivo no controla los mundos y tiene `.hash`).
  **Verificado dentro del juego** (carrusel sin candado, Jurásico Día 1 jugable, persistencia tras guardar).
- Pruebas de motor (`tools/tests/test_worldkeys_engine.py`) reescritas al diseño nuevo; `pytest tools/tests -q` → 60 passed.
- Launcher: pestaña World Keys, `[mods] keysplosion` por perfil, registro automático del motor de `D:\PVZ2PC\JUGAR`; el acceso
  directo del escritorio apuntaba a una carpeta inexistente y ahora apunta a `%LOCALAPPDATA%\PVZ2PCNative\Launcher\App`.
- Límite del usuario/proyecto mantenido: no se convierten productos de dinero real (el catálogo de tienda existente ya lo respeta).

## 2026-12-16 — World Keys: hito de Egipto por versión (Python) y alineación con 13.5.2
- `tools/worldkeys.py` ya no usa `egypt8` como único disparador: `< 7.1.1` → `egypt8` (Día 8); `>= 7.1.1` → `egypt6` (Día 6); versión por defecto 13.5.2.
- `tools/tests/test_worldkeys.py`: 19 pruebas (13.5.2 `egypt6`, 5.3.1 `egypt8`, 8.8.1 `egypt6`, `egypt8` no dispara en 13.5.2). `pytest test_worldkeys*.py` → 23 passed junto a las 4 de motor.
- Comentario de `config.h` alineado con el diseño real (pp.dat/gf). Motor nativo sin cambios de código; sigue siendo solo 13.5.2.
- Pendiente: confirmación del usuario en 8.8.1 (Día 6) y versiones 5.2.1/5.3.1/7.1.1/8.8.1 en el gestor multiversión.

## 2026-12-16 — Intercambio bidireccional de monedas y gemas (Launcher)
- `SaveExchange.cs` admite ya las dos direcciones: monedas → gemas (1000→10) y gemas → monedas (10→800). Comprueba saldo, evita saldos negativos y multiplicación por idas y vueltas, crea copia de seguridad y escribe de forma atómica.
- Tasas configurables en Ajustes del Launcher (`ExchangeCoinCost`, `ExchangeGemGain`, `ExchangeGemCost`, `ExchangeCoinGain`); valores no válidos o rentables vuelven a los de serie.
- `dotnet build` del Launcher → 0 errores; pruebas del Launcher → ALL PASS (24 checks). Copia desechable del pp.dat real: 13710/0 → 12710/10 → 13510/0; decodificación independiente: solo cambia `c`. pp.dat real intacto.
- Pendiente: probar el botón en la ventana del Launcher y publicar el binario nuevo en la carpeta que use el acceso directo. El intercambio está en el Launcher, no dentro de la pantalla de la tienda original.

## 2026-12-16 (noche) — Pagina WORLD KEYS en el overlay F8, compilada y capturada en el juego
- Overlay F8 (`pvz2native/src/mods/sandbox_toolkit.cpp`): nueva pestana «WORLD KEYS» (categoria 6) conectada al modulo nativo 13.5.2. Muestra llaves disponibles, Keysplosion recibida o pendiente, los 10 mundos en 2 columnas x 5 filas, boton «ABRIR (1 LLAVE)» que llama a `pvz2_worldkeys_open_world` (gasta 1 llave, escribe `pp.dat gf` y `worldkeys_state.json`) y estados ABIERTO / SIN LLAVES. Si el modulo no esta activo, la pestana lo indica y no ofrece botones.
- `pvz2native/include/pvz2native/runtime/worldkeys.h` y `pvz2native/src/runtime/worldkeys.cpp`: API nueva `pvz2_worldkeys_available()` y `pvz2_worldkeys_claimed()`; `pvz2_worldkeys_level_victory`, `pvz2_worldkeys_open_world` y `pvz2_worldkeys_keys_held` devuelven 0 / -1 cuando la sesion no esta activa.
- Compilacion: `cmake --build build-win64 --config Release --target pvz2native` -> OK (`pvz2native.exe` 7760896 bytes). Pruebas: `python3 -m pytest tools/tests/test_sandbox_f8_wiring.py tools/tests/test_worldkeys.py tools/tests/test_worldkeys_engine.py -q` -> **35 passed**.
- Prueba in-game en copia desechable `D:\PVZ2PC\DESARROLLO\pruebas\MODMENU_20261216` (`keysplosion = 1`, `sandbox_toolkit = 1`, partida de prueba con 8 llaves y 2 mundos abiertos): captura `snapshot_frame_900.png` con la pestana WORLD KEYS abierta sobre el juego; la barra inferior de la captura muestra los 10 mundos, 8 botones «ABRIR (1 LLAVE)» y 2 mundos «ABIERTO».
- Causa del fallo del intento anterior (documentado como `__cxa_guard_acquire`): la copia de prueba apuntaba `so` a una carpeta sin `libNimble.so` ni `libc++_shared.so`; el motor las busca junto al `.so` (por eso el log daba `imports=543` en vez de 461). Se apunto `so` a `GameVersions\eb19db6ce...\native\libPVZ2.so` (que las incluye) y arranco sin tocar el codigo.
- Limites: el boton no se pulso con raton real en esta prueba (la apertura ya estaba probada in-game en T-M0.8.47a/b; la captura valida la pagina y el cableado); la captura es sobre la pantalla de carga; el panel sigue llamandose «PVZ2 SANDBOX TOOLKIT» y es un primer modulo real hacia el Mod Menu, no el Mod Menu completo; el contador original de llaves del HUD sigue sin aparecer (T-M0.8.47c).

## 2026-12-16 (noche) — Catalogo multiversion honesto en el Launcher (5.2.1, 5.3.1, 7.1.1, 8.8.1)
- `Launcher/Pvz2Pc.Launcher/VersionCatalog.cs`: anadidas las cuatro versiones historicas prioritarias del plan maestro, cada una una sola vez y con su etapa historica de World Keys: 5.2.1 (etapa A, llaves clasicas, una por Gargantuar), 5.3.1 (etapa B, Keysplosion inicial, hito Egipto Dia 8), 7.1.1 y 8.8.1 (etapa C, Egipto reorganizado, hito Dia 6). Campos nuevos `WorldKeysStage` y `PriorityVersion`.
- Honestidad: las cuatro entran con `VersionCode` 0 (el panel muestra «VersionCode: no verificado»), sin SHA-256 ni URL directa, con compatibilidad «Sin motor adaptado · importacion local» y texto que remite a «Importar paquete» con APK/OBB propios. No se marcan compatibles ni descargables. 8.8.1 cita la captura del usuario (estatua sobre el nivel 6) y deja la confirmacion de la recompensa como pendiente.
- `Launcher/Pvz2Pc.Launcher/MainWindow.xaml.cs`: la ficha de catalogo muestra «World Keys: <etapa>» cuando existe y «VersionCode: no verificado» cuando es 0.
- Pruebas: `Launcher/Pvz2Pc.Launcher.Tests/Pvz2Pc.Launcher.Tests.csproj` compila tambien `VersionCatalog.cs`; nuevas comprobaciones de catalogo (version 13.5.2 primera, las cuatro prioritarias una vez y no compatibles/descargables, fuente HTTPS de archivo, estaciones A/B/C y dias 8/6, versiones unicas). `dotnet build Launcher/Pvz2Pc.Launcher/Pvz2Pc.Launcher.csproj -c Release` -> 0 errores/0 warnings; `dotnet run --project Launcher/Pvz2Pc.Launcher.Tests/Pvz2Pc.Launcher.Tests.csproj -c Release` -> ALL PASS.
- Limites: no se descargo ningun paquete historico, no se probo ningun motor para esas versiones y no se abrio la GUI del Launcher; el catalogo solo refleja disponibilidad honesta e importacion local.

## 2026-12-17 (noche) — M0.8.54: log.log en tiempo real (ns) + World Keys originales de 8.8.1 en el Launcher

- **log.log** (`pvz2native/src/diagnostics/event_log.cpp`, `include/pvz2native/diagnostics/event_log.h`): archivo junto al ejecutable, rotacion a `log.prev.log`, `[log] event_log = 1` por defecto. Lineas con hora UTC en ns, segundos desde apertura, frame, tid, categoria, evento y detalles. Instrumentados sesion, ventana, entrada (SDL + cola de toques), funciones nativas por llamada (offset/resultado/ms/imports/jni/ticks), metodos Java, mensajes del juego, imports (solo con `trace=1`), World Keys, HTTP, snapshot, mods y crash. Volcado cada 200 ms/256 lineas y en fallo/salida.
- **World Keys 8.8.1** (analisis estatico): `CollectableWorldKey` vtable 0x1b44db0 (0xc56000 comprueba features 26 y 79 mediante 0xdb2ca8), `WorldMap_WorldKeyBank` vtable 0x1aca8d0, `UIWorldMapWorldKeyBank`, `UseKeyButton`, stats `NumWorldKeys`/`ReceivedWorldKey` (ref 0x4c9cac), `GrantWorldKeysSubsystem`/`WorldKeyGiftDialog`. pp.dat 8.8.1: `wmed` mundo 1 evento 6 y `gf` con 26 y 79; contador exacto PENDIENTE (el premio seguia pendiente).
- **Launcher**: la pestana World Keys detecta 8.8.1 (versionCode 563) y muestra un panel del sistema original en vez del interruptor/contador de la reconstruccion de 13.5.2. `dotnet build` Release 0 errores/0 avisos; pruebas ALL PASS. Publicado en `PRUEBAS_USUARIO_PVZ2PC/Launcher_0.2.5`; no se sustituyo `Launcher/App` porque el Launcher estaba abierto.
- Pruebas in-game en copias desechables `LOG_20261217` (13.5.2, 55 s, frame 1405, 60,1 FPS, log.log 1,08 MB) y `LOG_881_20261217` (8.8.1, 32 s, frame 584, log.log 0,79 MB). Detalle en TEST_REPORT T-M0.8.54. Instalado en `JUGAR` y `JUGAR_8.8.1` con copias `.pre-m0854.bak` y VERSION.txt M0.8.54.


## 2026-12-18 (noche) — M0.8.62 / 0.3.3 Alfa: edad una vez por cuenta, log v3 y verificador

- Edad por cuenta comprobada en copias desechables (`EDAD_M0862_20261218`): perfil real → menú directo (`VERIFY age_persist … REMEMBERED`); copia sin `nimble_persistence.json` → «Dinos tu edad.» → 17 → `VERIFY age_saved` → segundo arranque menú directo. La causa de re-preguntar era el motor antiguo M0.8.51.
- Log v3 (`event_log` formato 3): sello SHA-256 en pie final y en cada parte rotada, `VERIFY` (rutas/config, inventario de guardados con SHA-256 al inicio/cierre, estado de edad), `age_birthdate` en `write_nimble`; `tools/log_verify.py` PASS en logs reales y rotados (1 MB) y FAIL en manipulado/truncado; suite Python 72 passed; Launcher 45 PASS.
- Publicado `PUBLICAR\PvZ2PCNative_0.3.3-alfa(.zip)` e `Instalar_PvZ2PCNative_0.3.3-alfa.exe`; instalación desatendida/reinstalación y captura del Launcher instalado «v0.3.3 Alfa» OK; motor M0.8.62 (`64cf2ae1…`) en `JUGAR` y `JUGAR_8.8.1` (backups `.pre-m0862.bak`). Límites: solo 8.8.1 in-game, sin jugar nivel, sin otro PC; `Launcher\App` sin sustituir (PID 33500 abierto).


## 2026-12-18 — M0.8.63 / 0.3.4 Alfa: tienda: plantas premium con 100 gemas por el flujo original

- Causa: en 8.8.1 la pestaña Plantas deriva el precio del sufijo del SKU (`.g100` = 100 gemas; `.t5`/sin sufijo = dinero real); `SoftCurrency`/`SoftCost`/`MaxPurchase` solos no cambian las `.t5`.
- Arreglo local en memoria (`store_catalog.cpp`, `guest_zlib.cpp`): para plantas `Category="Plants"` con SKU `*.nonconsume*`: `SoftCurrency=gems`, `SoftCost=100`, `MaxPurchase=0` y sufijo del SKU a `.g100` (`.t5`/`.tN`/`.m100`/sin sufijo y el error `nonconsumet5` de Hongo); el crecimiento se compensa acortando `Comment` propios o prestando bytes de `Comment` sin usar; RTON 160948→160948 B, `growth_skipped=0`, 38 claves de planta. Sin tocar facturación, verificación de compras, servicios de EA ni OBB.
- Probado en copias desechables 8.8.1: precio 100 gemas en todas las cartas, confirmación y entrega originales, 219.992→219.892 gemas, `pp.dat` 0xD65→0xD67, persiste tras reiniciar; con binario limpio se compró Jalapeño. 13.5.2 arranca/renderiza con el mismo binario (tienda no navegada). `pytest` 72 passed; Launcher tests ALL PASS.
- Publicado `PUBLICAR\PvZ2PCNative_0.3.4-alfa(.zip)` e `Instalar_PvZ2PCNative_0.3.4-alfa.exe` (zip `2a051fed…`, instalador `36890221…`); instalación desatendida/reinstalación/captura «v0.3.4 Alfa» OK; motor M0.8.63 (`3b48b8b0…`) en `JUGAR` y `JUGAR_8.8.1` (backups `.pre-m0863.bak`); `Launcher\App` 0.3.4 (anterior `App.pre-0.3.4`). Límites: solo 2 compras reales en copia; mentas `.m100` sin probar en UI; 13.5.2 tienda sin navegar; perfil real intacto.


## 2026-12-18 (noche) — M0.8.64 / 0.3.5 Alfa: mods con imagen y Mod Menu como mod integrado

- Mods: `ModManifestInventory` con tarjetas e imagen (`image` o fallback `icon.png`/`image.png`/`cover.png`/`preview.png`, ≤4 MiB, ruta relativa segura); `BuiltInMods` extrae `mods/mod-menu` (icono propio 256×256) a `Mods\mod-menu`; `PlayerProfile.EnabledModIds` con migración desde `SandboxToolkitEnabled`; pestaña Mods con tarjetas y casilla «Activar» solo para el Mod Menu; Ajustes sin interruptor Sandbox Toolkit; config `[mods] mod_menu = 1/0` con alias `sandbox_toolkit`.
- Motor M0.8.64: `mod_menu_resources` encola monedas/gemas 99.999.999 en `mod_menu_requests.ini` y las aplica al inicio a `pp.dat` (claves RTON `c`/`g`, copia `pp.dat.bak-modmenu-*`, reemplazo atómico, verificación, borra la petición solo si OK). Panel F8 «PVZ2 MOD MENU»: RECURSOS con saldos reales, botones de monedas/gemas, cancelar y filas PENDIENTE; GAMEPLAY con filas PENDIENTE (sin hooks verificados, sin simular éxito).
- Probado: motor compila (`6ef0a3a0…`), Launcher 0.3.5 compila, Launcher tests ALL PASS, pytest 76 passed, arnés de recursos 16 PASS, copia 8.8.1 aplicó 230.272/219.992 → 99.999.999/99.999.999 con copia y log `SAVE write_pp source="mod_menu"`, capturas del panel y de la tarjeta con icono. Publicado `PvZ2PCNative_0.3.5-alfa.zip` (`1f163b10…`) e `Instalar_PvZ2PCNative_0.3.5-alfa.exe` (`c5248a76…`); instalación desatendida OK; motor en `JUGAR` y `JUGAR_8.8.1` (backups `.pre-m0864.bak`). `Launcher\App` sin sustituir (PID 41788 abierto): 0.3.5 en `Launcher\App_0.3.5` + `Actualizar_Launcher_0.3.5.cmd`. Límites: cheats de gameplay pendientes; sin probar 13.5.2 ni otro PC; perfil real/OBB intactos.


## 2026-12-19 — Hotfix 0.3.5: intercambio local y reparación de saldos

- Causa: `SaveExchange` no leía el tag RTON `0x20` (int32) y permitía tasas/saldos > 2.147.483.647; el juego mostraba las gemas negativas como 0. Corregido en `SaveExchange.cs` y `Models.cs` (límite int32, rechazo de saldos negativos y de resultados fuera de rango).
- Nuevo `tools/repair_pp_balances.py`; perfil real «Jugador 1» reparado: `c=1.345.477.139`, `g=99.999.999`, copia `pp.dat.bak-repair-20261219-005005`.
- Launcher tests ALL PASS; build 0 errores/0 avisos; `App_0.3.5` y paquete 0.3.5 regenerados (zip `ec3b2116…`, instalador `4078234c…`); instalación desatendida OK. `Launcher\App` local sustituido por la 0.3.5 corregida (DLL `471c258d…`, copia `App.pre-0.3.5`).
