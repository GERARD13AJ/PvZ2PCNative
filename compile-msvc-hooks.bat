@echo off
setlocal

rem Build the Windows x64 host only. Dynarmic has no 32-bit x86 host backend.
set "PROJECT_HOME=%~dp0"
set "VSROOT=%ProgramFiles%\Microsoft Visual Studio\2022\Community"
set "VSDEVCMD=%VSROOT%\Common7\Tools\VsDevCmd.bat"
set "CMAKE_EXE=%VSROOT%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"

if not exist "%VSDEVCMD%" (
    echo ERROR: Visual Studio 2022 Community was not found at "%VSROOT%".
    exit /b 1
)
if not exist "%CMAKE_EXE%" (
    echo ERROR: Visual Studio bundled CMake was not found.
    exit /b 1
)

call "%VSDEVCMD%" -arch=x64 -host_arch=x64
if errorlevel 1 (
    echo ERROR: failed to initialize the Visual Studio x64 compiler environment.
    exit /b 1
)
where cl >nul 2>nul
if errorlevel 1 (
    echo ERROR: MSVC x64 compiler was not found after VsDevCmd.
    exit /b 1
)

pushd "%PROJECT_HOME%"
if errorlevel 1 (
    echo ERROR: could not enter project directory "%PROJECT_HOME%".
    exit /b 1
)

set "BOOST_ROOT=%CD%\third_party\boost_1_84_0"
set "BUILD_DIR=build-win64-hooks"
set "APP_DIR=%BUILD_DIR%\pvz2native\Release"
set "ZLIB_DLL=%BUILD_DIR%\zlib\Release\z.dll"

if not exist "%BOOST_ROOT%\boost\variant.hpp" (
    echo ERROR: bundled Boost headers are missing from "%BOOST_ROOT%".
    popd
    exit /b 1
)

echo.
echo === Configure PVZ2 PC Native (Windows x64) ===
"%CMAKE_EXE%" -S . -B "%BUILD_DIR%" -G "Visual Studio 17 2022" -A x64 ^
    "-DBoost_ROOT=%BOOST_ROOT%" ^
    "-DBOOST_ROOT=%BOOST_ROOT%" ^
    -DDYNARMIC_USE_PRECOMPILED_HEADERS=OFF
if errorlevel 1 (
    echo ERROR: CMake configuration failed.
    popd
    exit /b 1
)

echo.
echo === Build PVZ2 Native (Release x64) ===
"%CMAKE_EXE%" --build "%BUILD_DIR%" --config Release --target pvz2native --parallel 4
if errorlevel 1 (
    echo ERROR: x64 build failed. See the CMake output above.
    popd
    exit /b 1
)

if not exist "%APP_DIR%\pvz2native.exe" (
    echo ERROR: expected x64 executable was not generated in "%APP_DIR%".
    popd
    exit /b 1
)
if not exist "%ZLIB_DLL%" (
    echo ERROR: zlib runtime DLL was not generated at "%ZLIB_DLL%".
    popd
    exit /b 1
)
copy /Y "%ZLIB_DLL%" "%APP_DIR%\z.dll" >nul
if errorlevel 1 (
    echo ERROR: could not stage z.dll next to pvz2native.exe.
    popd
    exit /b 1
)

echo.
echo BUILD SUCCESSFUL: "%APP_DIR%\pvz2native.exe"
echo Runtime dependency staged: "%APP_DIR%\z.dll"
popd
exit /b 0

