@echo off
setlocal
cd /d "%~dp0"
where gcc >nul 2>nul || (echo Install MinGW-w64 x64 and add gcc to PATH. & exit /b 1)
if not exist build mkdir build
set "EXTRA="
where nasm >nul 2>nul
if errorlevel 1 (
    echo NASM not found. Using C fill32.
) else (
    nasm -f win64 src\fill.asm -o build\fill.obj || exit /b 1
    set "EXTRA=-DUSE_ASM build\fill.obj"
)
gcc -std=c11 -O2 -Wall -Wextra -Wpedantic -Ivendor/raylib src\main.c src\playback.c src\music.S src\dialogue.c src\health.c ^
    src\arena.c src\battle.c src\render.c src\audio.c ^
    %EXTRA% -Lvendor/raylib -lraylib -lopengl32 -lgdi32 -lwinmm -static -mwindows -s -o build\SansBattle.exe
if errorlevel 1 exit /b 1
echo Built build\SansBattle.exe
