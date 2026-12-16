@echo off
setlocal enabledelayedexpansion

echo.
echo ========================================================
echo            Castor Engine - Build Automatico
echo ========================================================
echo.

:: ============================================================
:: 1. BUSCAR CMAKE
:: ============================================================

:: 1a. Comprobar si cmake ya esta en el PATH
set "CMAKE="
where cmake >nul 2>nul
if not errorlevel 1 (
    set "CMAKE=cmake"
    echo [OK] CMake encontrado en el PATH del sistema.
    goto :found_cmake
)

:: 1b. Buscar cmake dentro de Visual Studio usando vswhere
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%VSWHERE%" (
    for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -property installationPath`) do (
        set "VS_PATH=%%i"
    )
)
if defined VS_PATH (
    if exist "!VS_PATH!\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" (
        set "CMAKE=!VS_PATH!\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
        echo [OK] CMake encontrado en Visual Studio: !VS_PATH!
        goto :found_cmake
    )
)

:: 1c. Buscar en rutas comunes de instalacion
if exist "C:\Program Files\CMake\bin\cmake.exe" (
    set "CMAKE=C:\Program Files\CMake\bin\cmake.exe"
    echo [OK] CMake encontrado en: C:\Program Files\CMake
    goto :found_cmake
)
if exist "C:\Program Files (x86)\CMake\bin\cmake.exe" (
    set "CMAKE=C:\Program Files (x86)\CMake\bin\cmake.exe"
    echo [OK] CMake encontrado en: C:\Program Files (x86)\CMake
    goto :found_cmake
)

:: No se encontro CMake
echo.
echo [ERROR] No se ha encontrado CMake en este equipo.
echo.
echo   Para solucionarlo, haz UNA de estas cosas:
echo.
echo   1. Instala CMake con:  winget install Kitware.CMake
echo   2. O instala Visual Studio con "Desarrollo para escritorio con C++"
echo.
pause
exit /b 1

:found_cmake
echo    Usando: !CMAKE!
echo.

:: ============================================================
:: 2. CONFIGURAR EL PROYECTO (cmake configure)
:: ============================================================

echo [1/2] Configurando el proyecto...
echo.

call "!CMAKE!" -B "%~dp0build" -S "%~dp0." -A x64
if not errorlevel 1 goto :configured

:: Si falla, lo mas habitual es una cache de CMake obsoleta (por ejemplo,
:: tras actualizar Visual Studio la ruta de cl.exe cambia de version de MSVC
:: y la guardada en CMakeCache.txt ya no existe). Se borra la cache y se
:: reintenta una vez. Las dependencias de vcpkg (build\vcpkg_installed) se conservan.
echo.
echo [AVISO] Fallo al configurar. Borrando la cache de CMake y reintentando...
echo.
if exist "%~dp0build\CMakeCache.txt" del /f /q "%~dp0build\CMakeCache.txt"
if exist "%~dp0build\CMakeFiles" rmdir /s /q "%~dp0build\CMakeFiles"

call "!CMAKE!" -B "%~dp0build" -S "%~dp0." -A x64
if errorlevel 1 (
    echo.
    echo [ERROR] Fallo al configurar el proyecto.
    echo         Comprueba que tienes Visual Studio instalado correctamente.
    pause
    exit /b 1
)

:configured

:: ============================================================
:: 3. COMPILAR (cmake build)
:: ============================================================

echo.
echo [2/2] Compilando Castor Engine (Release)...
echo.

call "!CMAKE!" --build "%~dp0build" --config Release
if errorlevel 1 (
    echo.
    echo [ERROR] Fallo en la compilacion.
    pause
    exit /b 1
)

:: ============================================================
:: 4. RESULTADO
:: ============================================================

echo.
echo ========================================================
echo    Compilacion completada con exito!
echo.
echo    Ejecutable en: build\Release\CastorEngine.exe
echo ========================================================
echo.
pause
