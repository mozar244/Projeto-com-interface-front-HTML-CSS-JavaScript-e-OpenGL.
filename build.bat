@echo off
setlocal
cd /d "%~dp0"
where cl >nul 2>nul
if errorlevel 1 (
    echo Abra o x64 Native Tools Command Prompt do Visual Studio.
    exit /b 1
)
cl /nologo /TC /std:c17 /W4 /O2 /Fe:ValeVoxel.exe vox.c /link opengl32.lib user32.lib gdi32.lib shell32.lib ws2_32.lib
if errorlevel 1 exit /b 1
ValeVoxel.exe
