@echo off
setlocal
set "PROJECT_ROOT=%~dp0.."
if "%~1"=="" (
  echo Uso: Registrar_Actividad.bat "Texto que quieres guardar"
  exit /b 2
)
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%PROJECT_ROOT%\tools\project-log.ps1" -Action WRITE -Component "Pruebas de usuario" -Event "USER_NOTE" -Message "%~1"
exit /b %errorlevel%
