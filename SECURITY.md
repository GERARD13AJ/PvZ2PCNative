# Notas de Seguridad — PvZ2 PC Native

Este repositorio público (`GERARD13AJ/PvZ2PCNative`) **no contiene código fuente** ni archivos protegidos del juego (*Plants vs. Zombies 2* APK/OBB/`.so`). Solo aloja documentación pública, capturas reales, licencias de terceros, metadatos de versión y el instalador oficial en **GitHub Releases**.

## Verificación de descargas

- Descarga **únicamente** desde las [Releases oficiales de GERARD13AJ/PvZ2PCNative](https://github.com/GERARD13AJ/PvZ2PCNative/releases).
- Los archivos propios adjuntos a cada Release son el instalador `Instalar_PvZ2PCNative_<version>.exe` y, en las versiones que lo incluyen, un ZIP `PvZ2PCNative_<version>.zip` con el contenido del paquete.
- La última versión publicada es `0.3.15-alfa`; el bloque `latest` de `release-manifest.json` apunta siempre a ella. El bloque `draft` (si existe) es solo preparación y no es una descarga pública.
- Comprueba siempre la huella **SHA-256** publicada en la Release (y en `release-manifest.json`):

```powershell
Get-FileHash .\Instalar_PvZ2PCNative_0.3.15-alfa.exe -Algorithm SHA256
```

## Seguridad del actualizador integrado

- Consulta exclusivamente la API pública oficial por **HTTPS**: `https://api.github.com/repos/GERARD13AJ/PvZ2PCNative/releases?per_page=100`.
- Solo acepta enlaces de descarga del repositorio oficial y hosts oficiales de GitHub (`api.github.com`, `github.com`, `objects.githubusercontent.com`, `release-assets.githubusercontent.com`).
- Nunca descarga snapshots automáticos `.zip` / `.tar.gz` del repositorio.
- Verifica el tamaño exacto, la cabecera PE (`MZ`), la identidad del instalador y la huella **SHA-256** (`digest` de la API de GitHub y validación cruzada con las notas de la Release) antes de ejecutar nada.
- Rechaza descargas incompletas, hashes distintos o conflictos entre `digest` y notas de la Release.
- Conserva copia de respaldo de `Launcher\` antes de actualizar y nunca modifica la carpeta `Datos\` (perfiles, configuraciones, partidas y logs).
- **Límite de confianza:** una comprobación SHA-256 obtenida de GitHub API protege frente a descargas corruptas o incompletas y valida coherencia con la Release publicada por HTTPS; no equivale a una firma digital Authenticode ni a un manifiesto firmado con clave privada offline. No se incluyen claves privadas ni tokens en la aplicación.

## Informar de un problema

Abre un **Issue** en este repositorio indicando: versión instalada (`Launcher` y `Motor`), pasos para reproducir y, si aplica, el extracto del registro (`log.log` o `diario_partida.log`) sin incluir datos personales.
