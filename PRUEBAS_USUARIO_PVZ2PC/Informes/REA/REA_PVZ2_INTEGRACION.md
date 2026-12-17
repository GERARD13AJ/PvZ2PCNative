# REA — Informe de integración con PVZ2 PC Native

Fecha: 2026-11-08
Equipo: DESKTOP-DCB2B5V / Windows 11 x64
Proyecto: PVZ2 PC Native
Objetivo investigado: Plants vs. Zombies 2 ROW 13.5.2 ARM32
Estado del runtime PVZ2: NO JUGABLE (ventana negra; 4 Null Calls; screenMatrix no finita)

## 1. Identidad y origen del proyecto REA

- Repositorio oficial declarado por REA: https://github.com/morluto/rea
- Web oficial: https://rea.tools/
- Paquete npm: rea-agents
- Licencia del código propio de REA: MIT
- Rama predeterminada confirmada: main
- Descripción: reverse engineering de aplicaciones, binarios y comportamiento de ejecución mediante CLI y servidor MCP.
- Los motores nativos (Ghidra, Hopper, IDA, Kuna) son proveedores separados; REA no otorga licencias comerciales.
- REA analiza en local, pero las conclusiones enviadas al modelo pasan por la política de datos del proveedor del modelo.

## 2. Instalación local aislada confirmada

Directorio:
C:\Users\mark1\AppData\Local\PVZ2PCNative\Tools\REA

Versión instalada: rea-agents 6.8.0
Node.js privado: v26.13.0
npm privado: 11.20.0
Node privado:
C:\Users\mark1\AppData\Local\PVZ2PCNative\Tools\Node26\PFiles64\nodejs\node.exe

- La versión global previa de Node 24.18.0 no se sustituyó.
- Node 26.13.0 MSI descargado desde nodejs.org y SHA-256 comprobado contra el digest de winget: 0e5ee99c7cbf922887f04af268e3665990748945336a44956f47cc0df695b6df.
- Extracción administrativa a carpeta privada completada con código 0.
- rea --help: código 0.
- rea doctor --json con Node privado: Node = healthy (26.13.0); host = healthy (win32 x64).
- El doctor global sigue mostrando ausencias de proveedores/registraciones porque no se ha ejecutado setup ni conectado Codex. No se ha modificado configuración MCP de Codex ni del resto de agentes.
- npm mostró un script de instalación de Frida pendiente de aprobación; no se ha aprobado.

## 3. Primer artefacto inspeccionado con REA

Archivo:
C:\Users\mark1\AppData\Local\PVZ2PCNative\GameVersions\cac41c9be6a788c85e2790034fcdc2ebcfe77ed938fd491a5e082adaed176a5b\libPVZ2.so

Tamaño: 43,997,528 bytes
SHA-256: d76027827c303063a7a704c3bdfd97a2c9169dc2e4ad003ef43861b6f6a280af
Formato: ELF32
Endianness: little
Machine: 40 (ARM)
Type: shared object
GNU Build ID: c5043f68419779dd503099bad41d66820a76d842

Comando usado:
rea inspect-elf-notes <libPVZ2.so> --format toon

Resultado:
- Exit code 0.
- Cobertura completa de tres tablas (program header y secciones de notas).
- Detectó el Android ident note y el GNU Build ID.
- No ejecutó la biblioteca.

## 4. Limitaciones confirmadas

### Android / JADX
- REA doctor exige el proveedor jadx-headless-mcp 0.7.1.
- REA no instala ni descarga el motor durante el análisis.
- El artefacto/JAR oficial requerido no se ha obtenido ni verificado.
- La issue de GitHub #7768 informa de una posible falta pública del JAR 0.7.1 y de incompatibilidad de artefactos 1.x; tratarlo como incidencia reportada, no como veredicto probado para todos los mirrors.
- El análisis Android vía REA queda pendiente.

### Ghidra en Windows
- La guía de Windows del repositorio describe soporte experimental P0 para determinados binarios PE/6502; no es prueba de soporte para nuestro ELF ARM32.
- No instalar Ghidra suponiendo que servirá para libPVZ2.so.
- Hace falta confirmar una matriz real de formato/CPU/proveedor antes de dedicar esfuerzo a ese camino.

### Layout ELF
- inspect-binary-layout usa una vía pwntools verificada inicialmente solo en Linux x64. En Windows x64 devuelve capability_unavailable.
- No es el comando adecuado para nuestra instalación Windows.

### Descompilación
- function / decompile requieren proveedor de análisis nativo configurado.
- No se ha producido pseudocódigo de libPVZ2.so.
- No afirmar que REA haya resuelto los Null Calls.

## 5. Estado de providers según doctor

| Provider | Estado |
|---|---|
| Node | HEALTHY 26.13.0 |
| Host win32 x64 | HEALTHY |
| Hopper | No instalado |
| Ghidra | No configurado |
| IDA | No configurado |
| Kuna | No configurado |
| JADX | No configurado |
| Codex MCP | No configurado |
| Skill REA | No instalada |

## 6. Hallazgos PVZ2 que REA debe investigar después de disponer de un motor compatible

Usar EXCLUSIVAMENTE la biblioteca 13.5.2 identificada por el SHA-256 indicado arriba.

Call sites capturados:
- LR/retorno 0x02334271 (offset libPVZ2 0x2334271), Thumb.
- LR 0x00850bc4 (offset 0x750bc4), ARM.
- LR 0x00955734 (offset 0x855734), ARM.
- LR 0x0227791c (offset 0x217791c), ARM.

Otros datos:
- Primer frame se detiene con SP 162 palabras por debajo del esperado.
- screenMatrix reporta valores no finitos en program 11.
- framebuffer FBO 1 contiene muestras tenues pero la ventana completa capturada es negra.
- RSB/OBB indexado independientemente: 9.425 rutas, 2.666 RSG, 25 omitidos.
- La búsqueda ASSET:main.pak falla; no existe una entrada exacta MAIN.PAK en el índice reconstruido.
- El juego informa la ruta OBB con prefijo /C:/..., y después intenta abrirla como recurso/asset. Revisar la semántica real de Resources_GetAssetFileInfo / AAssetManager y el puente VFS.
- M0812 añade dump de pila y registros de los cuatro Null Calls. Log: Runtime/M0812/nullmem.stdout.log.

Prioridades REA:
1. Inspeccionar ELF layout, program/section headers, símbolos, relocations, PLT/GOT, strings y función ARM/Thumb.
2. Analizar los cuatro call sites y sus callers/callees, distinguir funciones indirectas, objeto, vtable y offset de slot.
3. Descompilar constructores probables y funciones de carga RSB; comparar escrituras al objeto/tabla antes del call.
4. Cruzar los resultados con las capturas de memoria M0812 y el APK exacto 13.5.2.
5. Proponer cambios solamente cuando una cadena de evidencias identifique el objeto o callback que falta.

## 7. Seguridad y no-regresión

- No sobrescribir ni revertir archivos existentes del proyecto PVZ2; hay muchos cambios locales sin commit.
- No modificar kVersions ni insertar offsets sin validación ELF exacta.
- No falsificar respuestas HTTP, compras, receipts, JNI ni vtables.
- No ejecutar binarios descargados sin validar origen, checksum y contenido.
- No aprobar scripts de instalación como Frida sin necesitarlo.
- No instalar plugins MCP ni escribir configuración Codex sin plan revisado.
- No habilitar persist_saves para pruebas destructivas; usar perfiles aislados.
- No marcar PVZ2 como jugable hasta menú, nivel real, entrada, audio, guardado/reapertura y cierre correcto.

## 8. Próximos pasos

1. Decidir ruta de análisis nativo capaz de abrir ELF32 ARM32 en Windows, o ejecutar REA/Ghidra en Linux x64 con acceso seguro a una copia de libPVZ2.so.
2. Resolver la disponibilidad real del puente JADX 0.7.1; no asumir que el enlace de descarga descrito por la documentación funciona.
3. Cuando exista proveedor compatible, preparar análisis con snapshot separado y digest anclado.
4. Conectar REA a Codex solo después de revisar un dry-run limitado a client codex.
5. Probar call sites 0x2334271, 0x750bc4, 0x855734 y 0x217791c, y funciones de la ruta de carga RSB.
