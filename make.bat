@echo off
rem ---------------------------------------------------------------
rem  make.bat — Windows shim so a plain "make" works on this PC.
rem
rem  GNU make is not installed here, but the project's real build
rem  path is compile-msvc.bat (Visual Studio 2022 x64 + CMake).
rem  Anything that runs "make" from this folder lands here.
rem ---------------------------------------------------------------
setlocal
set "HERE=%~dp0"

if /i "%~1"=="clean" goto :clean
if /i "%~1"=="help"  goto :help
if /i "%~1"=="-h"    goto :help

call "%HERE%compile-msvc.bat"
set "RC=%ERRORLEVEL%"
exit /b %RC%

:clean
echo Removing build output folders...
if exist "%HERE%build-win64"     rmdir /S /Q "%HERE%build-win64"
if exist "%HERE%build-arm"       rmdir /S /Q "%HERE%build-arm"
if exist "%HERE%build-i686"      rmdir /S /Q "%HERE%build-i686"
if exist "%HERE%build-win64-hooks" rmdir /S /Q "%HERE%build-win64-hooks"
if exist "%HERE%build-win64-m0811" rmdir /S /Q "%HERE%build-win64-m0811"
echo Done.
exit /b 0

:help
echo Usage: make [clean^|help]
echo   (no argument)  Build the Windows x64 runtime with compile-msvc.bat
echo   clean          Delete build output folders
echo   help           Show this message
exit /b 0
