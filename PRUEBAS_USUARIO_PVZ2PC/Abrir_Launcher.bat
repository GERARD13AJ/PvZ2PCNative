@echo off
setlocal
set "PACKAGE_ROOT=%~dp0"
set "PROJECT_ROOT=%PACKAGE_ROOT%.."
set "LAUNCHER="

rem Prefer a versioned publish (e.g. Launcher_0.2.1) so a running copy in
rem Launcher\ does not block an update, then fall back to the classic folder.
if exist "%PACKAGE_ROOT%Launcher_0.2.1\PVZ2 PC Native Launcher.exe" (
  set "LAUNCHER=%PACKAGE_ROOT%Launcher_0.2.1\PVZ2 PC Native Launcher.exe"
)
if not defined LAUNCHER if exist "%PACKAGE_ROOT%Launcher\PVZ2 PC Native Launcher.exe" (
  set "LAUNCHER=%PACKAGE_ROOT%Launcher\PVZ2 PC Native Launcher.exe"
)

if not defined LAUNCHER (
  echo ERROR: no se encuentra ningun launcher compilado en:
  echo "%PACKAGE_ROOT%"
  echo Ejecuta Compiladores\Compilar_Launcher.bat
  pause
  exit /b 1
)

echo Abriendo: %LAUNCHER%
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%PROJECT_ROOT%\tools\project-log.ps1" -Action WRITE -Component "Launcher" -Event "USER_OPEN_REQUEST" -Message "El usuario ha solicitado abrir el launcher desde la carpeta de pruebas."
start "" "%LAUNCHER%"
exit /b 0
