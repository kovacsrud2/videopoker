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

rem Ha a jatek eppen fut, a Windows zarolhatja a DLL-t. A jatek a kepeket
rem beolvasas utan azonnal elengedi (nem mappeli), de a futo program
rem betoltott moduljat a rendszer zarolja - ezert bezarjuk a futó példanyt.
tasklist /FI "IMAGENAME eq videopoker.exe" 2>nul | find /I "videopoker.exe" >nul
if not errorlevel 1 (
  echo A jatek fut - bezarom, hogy a DLL ujraepulhessen...
  taskkill /IM videopoker.exe /F >nul 2>nul
  timeout /t 1 /nobreak >nul
)

rem Elozetes torles (ha zarolt, ertheto uzenet)
if exist %DLL% (
  del /q %DLL% 2>nul
  if exist %DLL% (
    echo.
    echo HIBA: a %DLL% nem irhato felul - meg hasznalja valami.
    echo Zard be a jatek (es a futo videopoker.exe) minden példanyat, majd
    echo inditsd ujra a buildet (Ctrl+F11).
    exit /b 1
  )
)

rem --- 1) az eroforras-forras eloallitasa (Python) ---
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
%PY% tools\pack_cards.py --rc
if errorlevel 1 (
  echo HIBA: az eroforras-forras eloallitasa nem sikerult.
  exit /b 1
)

rem --- 2) a .rc -> .o (windres) ---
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
echo Eroforras forditasa (windres)...
%WINDRES% -I videopoker_cards_dll videopoker_cards_dll\cards.rc ^
  videopoker_cards_dll\cards_res.o
if errorlevel 1 (
  echo.
  echo HIBA: a windres nem forditotta le a cards.rc-t.
  echo Ha a windres nincs a PATH-ban, allitsd be a Code::Blocks MinGW bin mappajat.
  exit /b 1
)

rem --- 3) a DLL linkelese az eroforras-objektummal ---
%CXX% -std=c++17 -O2 -Isrc -shared ^
  src\cards_dll.cpp videopoker_cards_dll\cards_res.o -o %DLL% ^
  -static -static-libgcc -static-libstdc++

if errorlevel 1 (
  echo.
  echo HIBA: a kartyakepek DLL-je nem linkelheto az eroforrassal.
  exit /b 1
)

echo Kartyakepek modulja kesz: %DLL%
endlocal
