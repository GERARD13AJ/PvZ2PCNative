# Registro global del proyecto

## Qué hace

El registro común del proyecto se encuentra en esta carpeta. Su archivo activo es PROYECTO_ACTUAL.log y los segmentos anteriores se conservan como PROYECTO_000001.log, PROYECTO_000002.log, etc.

- Límite normal: 5 MiB por archivo.
- Antes de escribir una línea que superaría el límite, se archiva el archivo activo y se crea uno nuevo.
- Cada registro es una línea JSONL independiente, con fecha UTC, fecha local, nivel, componente, evento, sesión y mensaje.
- Los mensajes largos se dividen en registros numerados de hasta 7.000 caracteres.
- Un mutex evita que dos procesos escriban a la vez y mezclen registros.
- No se borra automáticamente ningún segmento anterior. El historial se conserva hasta que el usuario decida archivarlo o eliminarlo.

## Registrar una nota

Desde la raíz del proyecto:

REGISTRAR_LOG.bat "He probado la pantalla de perfiles y funciona."

Desde la carpeta de pruebas:

PRUEBAS_USUARIO_PVZ2PC\Registrar_Actividad.bat "He revisado el catálogo."

También se puede importar una salida de herramienta completa:

powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools\project-log.ps1 -Action IMPORT -Component "Compilación MSVC" -InputFile "ruta\salida.log"

## Para integrarlo en cualquier componente

Los scripts del proyecto deben llamar a tools\project-log.ps1 con Action WRITE al iniciar y finalizar una operación. Cuando haya una salida larga, deben guardarla en un archivo temporal e importarla con Action IMPORT. Los accesos de compilación y el verificador de la carpeta de pruebas ya utilizan este registro.

## Límite y alcance real

El registro segmenta los archivos y conserva eventos que le envían las herramientas. No puede interceptar por sí solo todas las ediciones manuales, todos los programas de Windows ni cada acción de una aplicación que no haya sido conectada al registrador. Para que una nueva herramienta quede integrada, hay que añadir llamadas al registrador o usar uno de los wrappers preparados.

El límite es por archivo, no para todo el historial. Si se generan registros continuamente durante años, el conjunto de segmentos crecerá; no se elimina historial automáticamente ni se pretende guardar una cantidad infinita sin consumir disco.

## Integración con las sesiones nativas del launcher

El launcher WPF busca el script global en los directorios superiores del propio proyecto. Al iniciar el runtime, registra SESSION_START con PID, perfil, versión, ejecutable y ruta de configuración. Cuando el proceso nativo termina, cierra el runtime.log de la sesión, importa su contenido al registro global en bloques y registra SESSION_END con el código de salida.

La salida nativa también se conserva en el runtime.log individual de la carpeta Sessions del perfil y versión. El registro global recibe una copia cuando termina la sesión; no se retransmite en vivo mientras el proceso está ejecutándose.

La importación agrupa varias líneas en bloques de hasta aproximadamente 7.000 caracteres para evitar abrir y cerrar el archivo global por cada línea. Si un mensaje individual supera el bloque, se divide en registros consecutivos.

## Alcance y límites

El núcleo está preparado para todo el repositorio, y ya está conectado a los scripts de compilación, la verificación de pruebas, las notas manuales, la importación de documentación histórica y la salida del runtime al terminar una sesión. Los módulos nuevos deben llamar al script o publicar sus salidas mediante Action IMPORT para integrarse.

No se puede prometer captura automática de cualquier edición manual, acción de un programa externo o proceso que nunca se haya conectado al registrador. La integración debe añadirse explícitamente a cada nueva herramienta.
