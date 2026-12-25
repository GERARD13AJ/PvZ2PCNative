# Guía de publicación de futuras versiones — PvZ2 PC Native

Procedimiento reutilizable para publicar nuevas versiones en `GERARD13AJ/PvZ2PCNative` sin cambiar la URL del actualizador:

1. **Actualizar versión** en `AppInfo.cs`, `Pvz2Pc.Launcher.csproj`, `Pvz2Pc.Installer.csproj`, `Installer/Program.cs` y `main.c` (si cambia el motor).
2. **Compilar el motor** Release x64 mediante `compile-msvc.bat` (genera `pvz2native.exe` y `z.dll` coherentes).
3. **Compilar el Launcher** en Release (`win-x64`, self-contained, single-file).
4. **Verificar dependencias** (`z.dll`, DLLs VC++ redistribuibles, licencias en `LICENCIAS\`).
5. **Ejecutar tests:**
   - `dotnet run --project Launcher\Pvz2Pc.Launcher.Tests\Pvz2Pc.Launcher.Tests.csproj -c Release`
   - `python -m unittest discover -s tools/tests`
6. **Preparar la carpeta de staging** (`Launcher\`, `JUGAR\`, `LICENCIAS\`, `herramientas\`, `paquete.json`, `LEEME.txt`, `AVISO_LEGAL.txt`).
7. **Generar `MANIFIESTO_SHA256.json`** con ruta, tamaño, versión, componente, fecha y SHA-256 de cada archivo.
8. **Crear el paquete `.zip`** y compilar el **instalador único** `Instalar_PvZ2PCNative_<version>.exe` con `-p:PayloadZip=<zip>`.
9. **Probar instalación limpia y actualización** en una carpeta temporal (verificar hashes instalados, arranque del Launcher, conservación de `Datos\`).
10. **Actualizar `README.md`, `CHANGELOG.md` y `release-manifest.json`** en el repositorio público (sin subir nunca código fuente, credenciales ni activos del juego).
11. **Crear el tag Git** (ej. `v0.3.7-alfa`) en el repositorio público.
12. **Crear la GitHub Release** (marcando `prerelease` para alfa/beta/rc, o estable para versiones finales).
13. **Adjuntar el instalador** `Instalar_PvZ2PCNative_<version>.exe` y, en las versiones que lo incluyen, el ZIP `PvZ2PCNative_<version>.zip` con el contenido del paquete (nunca código fuente ni ejecutables sueltos).
14. **Verificar con el Launcher** que `https://api.github.com/repos/GERARD13AJ/PvZ2PCNative/releases?per_page=100` devuelve la nueva versión, su `digest` SHA-256 y la detecta en el canal correspondiente (`ESTABLE` o `BETA`).
