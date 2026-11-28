@echo off
rem ===========================================================================
rem  A kartyakepek beagyazasa az EXE-be (Code::Blocks post-build lepes).
rem
rem  Hasznalat (a .cbp post-build lepese hivja):
rem      build_cards_resource.bat Debug
rem      build_cards_resource.bat Release
rem
rem  Mi tortenik:
rem    1) tools\pack_cards.py --app  -> videopoker_cards_dll\cards.rc (+ .blob)
rem    2) windres: cards.rc -> cards_res.o   (RCDATA 3000 + verzióinformáció)
rem    3) a bin\<cel>\videopoker.exe ujralinkelese az eroforras-objektummal
rem
rem  Eredmeny: egyetlen fajl, a videopoker.exe, benne a kartyakepekkel.
rem  Nincs kulon DLL, amit a virusirto karantenba tehetne.
rem ===========================================================================
setlocal

rem A Code::Blocks a projekt mappajabol futtatja a post-build lepest; ha megis
rem mashonnan indul, a sajat fajlunk helyere lepunk.
cd /d "%~dp0"

set TARGET=%1
if "%TARGET%"=="" set TARGET=Debug

set OUTDIR=bin\%TARGET%
set EXE=%OUTDIR%\videopoker.exe
set RESOBJ=videopoker_cards_dll\cards_res.o

if not exist %EXE% (
  echo HIBA: nincs %EXE% - elobb forduljon le a jatek.
  exit /b 1
)

rem --- 1) eroforras-forras (Python) ---
set PY=
where python >nul 2>nul && set PY=python
if not defined PY (
  where py >nul 2>nul && set PY=py
)
if not defined PY (
  echo HIBA: a kepek beagyazasahoz Python kell ^(python vagy py^).
  echo Telepites: winget install -e --id Python.Python.3.12
  exit /b 1
)
%PY% tools\pack_cards.py --app
if errorlevel 1 (
  echo HIBA: az eroforras-forras eloallitasa nem sikerult.
  exit /b 1
)

rem --- 2) windres ---
set WINDRES=windres
where windres >nul 2>nul
if errorlevel 1 (
  for %%D in (
    "C:\Program Files\CodeBlocks\MinGW\bin"
    "C:\Program Files (x86)\CodeBlocks\MinGW\bin"
    "C:\Program Files\CodeBlocks\MinGW64\bin"
  ) do (
    if exist "%%~D\windres.exe" set WINDRES="%%~D\windres.exe"
  )
)
if exist %RESOBJ% del /q %RESOBJ%
echo Eroforras forditasa ^(windres^)...
%WINDRES% -I videopoker_cards_dll videopoker_cards_dll\cards.rc %RESOBJ%
if errorlevel 1 (
  echo.
  echo HIBA: a windres nem forditotta le a cards.rc-t.
  echo Ha a windres nincs a PATH-ban, allitsd be a Code::Blocks MinGW bin mappajat.
  exit /b 1
)

rem --- 3) ujralinkelés az eroforras-objektummal ---
rem A Code::Blocks a sajat MinGW-jet hasznalja; ha a g++ nincs a PATH-ban,
rem megprobaljuk a Code::Blocks mappajaban megkeresni.
set CXX=g++
where g++ >nul 2>nul
if errorlevel 1 (
  for %%D in (
    "C:\Program Files\CodeBlocks\MinGW\bin"
    "C:\Program Files (x86)\CodeBlocks\MinGW\bin"
    "C:\Program Files\CodeBlocks\MinGW64\bin"
  ) do (
    if exist "%%~D\g++.exe" set CXX="%%~D\g++.exe"
  )
)

rem A jatek eppen fut? A Windows zarolhatja az exe-t, ezert lezarjuk.
tasklist /FI "IMAGENAME eq videopoker.exe" 2>nul | find /I "videopoker.exe" >nul
if not errorlevel 1 (
  echo A jatek fut - bezarom, hogy ujraepulhessen...
  taskkill /IM videopoker.exe /F >nul 2>nul
  timeout /t 1 /nobreak >nul
)

echo Jatek ujralinkelese a beagyazott kepekkel...
%CXX% -std=c++17 -O2 -municode -Isrc ^
  src\win32_main.cpp src\app_host.cpp src\ui.cpp src\game.cpp ^
  src\canvas.cpp src\image.cpp src\cards_loader.cpp ^
  %RESOBJ% -o %EXE% ^
  -static -static-libgcc -static-libstdc++ ^
  -lgdi32 -luser32 -lkernel32

if errorlevel 1 (
  echo.
  echo HIBA: az exe ujralinkelese nem sikerult.
  exit /b 1
)

echo Kartyakepek beagyazva: %EXE%
endlocal
