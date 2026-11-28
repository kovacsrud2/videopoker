@echo off
rem ===========================================================================
rem  A kartyakepek DLL-jenek epitese a Code::Blocks build utan.
rem
rem  Hasznalat (a .cbp post-build lepese hivja):
rem      build_cards_dll.bat Debug
rem      build_cards_dll.bat Release
rem
rem  Eredmeny: bin\<cel>\videopoker_cards.dll, benne a cards\*.png kepek.
rem  A jatek ezt a DLL-t hasznalja (a cards\ mappat nem kell masolni).
rem ===========================================================================
setlocal

rem A Code::Blocks a projekt mappajabol futtatja a post-build lepest; ha megis
rem mashonnan indul, a sajat fajlunk helyere lepunk.
cd /d "%~dp0"

set TARGET=%1
if "%TARGET%"=="" set TARGET=Release

set OUTDIR=bin\%TARGET%
set DLL=%OUTDIR%\videopoker_cards.dll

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

if not exist %OUTDIR% mkdir %OUTDIR% >nul 2>nul

echo.
echo Kartyakepek moduljanak epitese: %DLL%
if exist %DLL% del /q %DLL%

%CXX% -std=c++17 -O2 -Isrc -shared ^
  src\cards_dll.cpp -o %DLL% ^
  -static -static-libgcc -static-libstdc++

if errorlevel 1 (
  echo HIBA: a kartyakepek DLL-je nem fordult le.
  exit /b 1
)

rem A kepek beagyazasa a DLL vegere (Python kell hozza)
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

%PY% tools\pack_cards.py %DLL%
if errorlevel 1 (
  echo HIBA: a kepek beagyazasa nem sikerult.
  exit /b 1
)

echo Kartyakepek modulja kesz: %DLL%
endlocal
