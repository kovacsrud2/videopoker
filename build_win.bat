@echo off
rem ===========================================================================
rem  Video Poker - Windows build (MinGW-w64)
rem
rem  Hasznalat:  build_win.bat            (a jatek melle, dist\videopoker.exe)
rem
rem  Szukseges: MinGW-w64 (g++), pl.:
rem    - MSYS2:   pacman -S mingw-w64-x86_64-gcc
rem    - vagy a winlibs.com "GCC + MinGW-w64" csomagja (a bin mappa a PATH-ban)
rem  Ellenorzes:  g++ --version
rem ===========================================================================
setlocal

set CXX=g++
set OUTDIR=dist
set EXE=%OUTDIR%\videopoker.exe

where %CXX% >nul 2>nul
if errorlevel 1 (
  echo.
  echo HIBA: a g++ nem talalhato a PATH-ban.
  echo Telepitsd a MinGW-w64-et ^(MSYS2: pacman -S mingw-w64-x86_64-gcc^),
  echo vagy a winlibs.com csomagot, es ellenorizd, hogy a bin mappa a PATH-ban van.
  echo.
  exit /b 1
)

if not exist %OUTDIR% mkdir %OUTDIR%

echo Forditas (jatek)...
%CXX% -std=c++17 -O2 -municode -Isrc ^
  src\win32_main.cpp src\app_host.cpp src\ui.cpp src\game.cpp ^
  src\canvas.cpp src\image.cpp src\cards_loader.cpp ^
  -o %EXE% ^
  -static -static-libgcc -static-libstdc++ ^
  -lgdi32 -luser32 -lkernel32

if errorlevel 1 (
  echo.
  echo HIBA: a forditas nem sikerult.
  exit /b 1
)

rem --- A kartyakepek DLL-je: a kepek a DLL eroforras-szekciojaban ---
set DLL=%OUTDIR%\videopoker_cards.dll

rem Futó jatek zarolhatja a DLL-t: bezarjuk, hogy ujraepulhessen.
tasklist /FI "IMAGENAME eq videopoker.exe" 2>nul | find /I "videopoker.exe" >nul
if not errorlevel 1 (
  echo A jatek fut - bezarom, hogy a DLL ujraepulhessen...
  taskkill /IM videopoker.exe /F >nul 2>nul
  timeout /t 1 /nobreak >nul
)
rem --- 1) az eroforras-forras (Python) ---
echo Kartyakepek beagyazasa eroforrasba...
set PY=
where python >nul 2>nul && set PY=python
if not defined PY (
  where py >nul 2>nul && set PY=py
)
if not defined PY (
  echo.
  echo HIBA: a kepek beagyazasahoz Python kell ^(python vagy py^).
  echo Telepites: winget install -e --id Python.Python.3.12
  exit /b 1
)
%PY% tools\pack_cards.py --rc
if errorlevel 1 (
  echo.
  echo HIBA: az eroforras-forras eloallitasa nem sikerult.
  exit /b 1
)

rem --- 2) windres ---
echo Eroforras forditasa (windres)...
windres -I videopoker_cards_dll videopoker_cards_dll\cards.rc ^
  videopoker_cards_dll\cards_res.o
if errorlevel 1 (
  echo.
  echo HIBA: a windres nem forditotta le a cards.rc-t.
  exit /b 1
)

rem --- 3) a DLL linkelese az eroforras-objektummal ---
%CXX% -std=c++17 -O2 -Isrc -shared ^
  src\cards_dll.cpp videopoker_cards_dll\cards_res.o -o %DLL% ^
  -static -static-libgcc -static-libstdc++

if errorlevel 1 (
  echo.
  echo HIBA: a kartyakepek DLL-je nem linkelheto.
  exit /b 1
)

echo.
echo Kesz: %EXE%
echo       %DLL%
echo Inditas: %EXE% (a videopoker_cards.dll-nek mellette kell lennie)
endlocal
