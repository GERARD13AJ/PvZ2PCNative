@echo off
setlocal
set "SCRIPT=%~dp0Pruebas\Ejecutar_Verificaciones.ps1"
if not exist "%SCRIPT%" (
  echo ERROR: no se encuentra el verificador.
  pause
  exit /b 1
)
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%SCRIPT%"
set "RESULT=%errorlevel%"
echo.
if "%RESULT%"=="0" (
  echo Todas las verificaciones automatizadas han terminado correctamente.
) else (
  echo Hay verificaciones fallidas o advertencias. Consulta la carpeta Informes.
)
pause
exit /b %RESULT%
