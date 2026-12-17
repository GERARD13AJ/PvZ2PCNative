# Política de versiones de PVZ2 PC

## Antes de 1.0.0

Mientras el proyecto no pueda jugarse de verdad, se mantendrán versiones de desarrollo 0.x y etiquetas de pruebas internas. Una compilación correcta o una ventana SDL/OpenGL no bastan para subir a 1.0.0.

## Requisitos para declarar 1.0.0

La versión 1.0.0 será la primera versión jugable y suficientemente comprobada del port nativo. Como mínimo se deberá demostrar:

1. El launcher abre, detecta una instalación válida y selecciona la versión compatible.
2. El runtime nativo arranca esa versión concreta sin fingerprint ni imports desconocidos.
3. El juego alcanza el menú principal.
4. Se puede entrar en una partida real, jugarla, salir y volver al menú.
5. Renderizado, resolución, teclado/ratón y foco de ventana funcionan de forma usable.
6. El audio se inicializa, se oye y responde correctamente al foco y a los cambios de estado.
7. Los ajustes y el progreso que se hayan declarado compatibles sobreviven al cierre y reapertura.
8. Las pruebas automáticas pasan y las pruebas manuales críticas tienen evidencia.
9. Las limitaciones conocidas, licencias y dependencias quedan documentadas.

## Después de 1.0.0

1.0.0 no significa que el proyecto esté acabado para siempre ni que esté libre de errores. Será el primer hito jugable. Después podrán publicarse 1.0.1, 1.1.0, 2.0.0 y las versiones que correspondan a correcciones, funciones nuevas o cambios importantes.

No se asignará 1.0.0 por coincidencia numérica ni por el simple hecho de compilar. Se asignará por haber alcanzado el primer estado jugable demostrado.
