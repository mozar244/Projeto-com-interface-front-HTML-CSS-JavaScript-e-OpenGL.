@echo off
setlocal
cd /d "%~dp0"

set "VALE_GCC_BIN=C:\msys64\ucrt64\bin"
if not "%~1"=="" set "VALE_GCC_BIN=%~1"
if exist "%VALE_GCC_BIN%\gcc.exe" set "PATH=%VALE_GCC_BIN%;%PATH%"
where gcc.exe >nul 2>nul
if errorlevel 1 (
    echo GCC nao encontrado. Instale o GCC do MSYS2 UCRT64 ou informe a pasta bin.
    exit /b 1
)

gcc.exe -std=c17 -O2 vox.c -o ValeVoxel.exe -lopengl32 -luser32 -lgdi32 -lshell32 -lws2_32
if errorlevel 1 exit /b 1
ValeVoxel.exe
exit /b %ERRORLEVEL%
