# =============================================================================
#  Video Poker - Windows build (MinGW-w64), PowerShell valtozat
#
#  Hasznalat:
#     powershell -ExecutionPolicy Bypass -File build_win.ps1
#
#  Szukseges: MinGW-w64 (g++). Ha nincs, a szkript megprobalja a winget-tel
#  telepiteni (winget install -e --id BrechtSanders.WinLibs.POSIX.UCRT), vagy
#  iranyitsd a GCC_BIN valtozot a sajat MinGW bin mappajara:
#     $env:GCC_BIN = "C:\mingw64\bin"
# =============================================================================
$ErrorActionPreference = "Stop"

$projectDir = $PSScriptRoot
Set-Location $projectDir

if ($env:GCC_BIN) {
    $env:PATH = "$env:GCC_BIN;$env:PATH"
}

function Find-Gxx {
    $cmd = Get-Command g++ -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }
    return $null
}

$gxx = Find-Gxx
if (-not $gxx) {
    Write-Host "A g++ nem talalhato. Probalom telepiteni (winget)..." -ForegroundColor Yellow
    $winget = Get-Command winget -ErrorAction SilentlyContinue
    if ($winget) {
        winget install -e --id BrechtSanders.WinLibs.POSIX.UCRT --accept-source-agreements --accept-package-agreements
        # a winget altal telepített MinGW a PATH-ba kerul uj terminálban;
        # itt megkeressuk a szokasos helyeken
        $candidates = @(
            "$env:LOCALAPPDATA\Microsoft\WinGet\Packages\BrechtSanders.WinLibs.POSIX.UCRT*\mingw64\bin\g++.exe",
            "C:\msys64\mingw64\bin\g++.exe"
        )
        foreach ($pattern in $candidates) {
            $found = Get-ChildItem -Path $pattern -ErrorAction SilentlyContinue | Select-Object -First 1
            if ($found) { $gxx = $found.FullName; break }
        }
    }
}

if (-not $gxx) {
    Write-Host ""
    Write-Host "HIBA: nem talalhato a g++ (MinGW-w64)." -ForegroundColor Red
    Write-Host "Telepitesi lehetosegek:"
    Write-Host "  * winget install -e --id BrechtSanders.WinLibs.POSIX.UCRT"
    Write-Host "  * MSYS2: pacman -S mingw-w64-x86_64-gcc"
    Write-Host "  * vagy allitsd be: `$env:GCC_BIN = 'C:\...\mingw64\bin'"
    exit 1
}

Write-Host "Fordito: $gxx"
$outDir = Join-Path $projectDir "dist"
New-Item -ItemType Directory -Force -Path $outDir | Out-Null
$exe = Join-Path $outDir "videopoker.exe"

$sources = @(
    "src\win32_main.cpp", "src\app_host.cpp", "src\ui.cpp",
    "src\game.cpp", "src\canvas.cpp", "src\image.cpp",
    "src\cards_loader.cpp"
)

$staticLinks = @("-static", "-static-libgcc", "-static-libstdc++")
$gccArgs = @("-std=c++17", "-O2", "-municode", "-Isrc") +
        $sources +
        @("-o", $exe) + $staticLinks +
        @("-lgdi32", "-luser32", "-lkernel32")

Write-Host "Forditas (jatek)..."
& $gxx @gccArgs
if ($LASTEXITCODE -ne 0) {
    Write-Host ""
    Write-Host "HIBA: a forditas nem sikerult." -ForegroundColor Red
    exit $LASTEXITCODE
}

# --- A kartyakepek DLL-je (videopoker_cards.dll) ---
# A kepek a DLL fajl vegere vannak csomagolva, így a jatek mellett csak ez az
# egy fajl kell (nem kell cards/ mappa).
#
# Ha a jatek eppen fut, a Windows zarolhatja a DLL-t (betoltott modul).
# A jatek a kepeket beolvasas utan azonnal elengedi, de a futo program
# moduljat a rendszer zarolja - ezert a futo peldanyt lezarjuk.
$running = Get-Process -Name "videopoker" -ErrorAction SilentlyContinue
if ($running) {
    Write-Host "A jatek fut - bezarom, hogy a DLL ujraepulhessen..." -ForegroundColor Yellow
    $running | Stop-Process -Force -ErrorAction SilentlyContinue
    Start-Sleep -Milliseconds 800
}

Write-Host "Kartyakepek beagyazasa eroforrasba..."
$dll = Join-Path $outDir "videopoker_cards.dll"
$python = Get-Command python -ErrorAction SilentlyContinue
if (-not $python) { $python = Get-Command python3 -ErrorAction SilentlyContinue }
if (-not $python) {
    Write-Host ""
    Write-Host "HIBA: a kepek beagyazasahoz Python kell (python vagy python3)." -ForegroundColor Red
    Write-Host "Telepites: winget install -e --id Python.Python.3.12"
    exit 1
}
& $python.Source (Join-Path $projectDir "tools\pack_cards.py") --rc
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

# A .rc-t a windres forditja eroforras-objektumma (a MinGW binutils resze).
$windres = Get-Command windres -ErrorAction SilentlyContinue
if (-not $windres -and $env:GCC_BIN) {
    $cand = Join-Path $env:GCC_BIN "windres.exe"
    if (Test-Path $cand) { $windres = Get-Item $cand }
}
if (-not $windres) {
    Write-Host ""
    Write-Host "HIBA: nem talalhato a windres (a MinGW resze)." -ForegroundColor Red
    Write-Host "Allitsd be a GCC_BIN valtozot a MinGW bin mappajara."
    exit 1
}

Write-Host "Eroforras forditasa (windres)..."
& $windres.Source -I (Join-Path $projectDir "videopoker_cards_dll") `
    (Join-Path $projectDir "videopoker_cards_dll\cards.rc") `
    (Join-Path $projectDir "videopoker_cards_dll\cards_res.o")
if ($LASTEXITCODE -ne 0) {
    Write-Host "HIBA: a windres nem forditotta le a cards.rc-t." -ForegroundColor Red
    exit $LASTEXITCODE
}

Write-Host "Forditas (kartyakepek modulja)..."
$dllArgs = @("-std=c++17", "-O2", "-Isrc", "-shared") +
        @("src\cards_dll.cpp") +
        @((Join-Path $projectDir "videopoker_cards_dll\cards_res.o")) +
        @("-o", $dll) + $staticLinks
& $gxx @dllArgs
if ($LASTEXITCODE -ne 0) {
    Write-Host ""
    Write-Host "HIBA: a kartyakepek DLL-je nem linkelheto." -ForegroundColor Red
    exit $LASTEXITCODE
}

# A kartyakepek beagyazva a DLL eroforras-szekciojaba - cards/ mappa nem kell.

Write-Host "Kesz: $exe" -ForegroundColor Green
Write-Host "      $dll" -ForegroundColor Green
Write-Host "Inditas: $exe (a videopoker_cards.dll-nek mellette kell lennie)"
Write-Host ""
Write-Host "Az egyenlegek helye: $env:APPDATA\VideoPoker\scores.txt"
