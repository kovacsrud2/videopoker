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
    "src\cards_loader.cpp", "src\secure_store.cpp"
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

# --- A kartyakepek beagyazasa az EXE-be (eroforras) ---
# Igy egyetlen fajl keszul: dist\videopoker.exe, benne a kartyakepekkel.
# Nincs kulon DLL, amit a virusirto karantenba tehetne.
$resObj = Join-Path $projectDir "videopoker_cards_dll\cards_res.o"

$python = Get-Command python -ErrorAction SilentlyContinue
if (-not $python) { $python = Get-Command python3 -ErrorAction SilentlyContinue }
if (-not $python) {
    Write-Host ""
    Write-Host "HIBA: a kepek beagyazasahoz Python kell (python vagy python3)." -ForegroundColor Red
    Write-Host "Telepites: winget install -e --id Python.Python.3.12"
    exit 1
}
Write-Host "Kartyakepek beagyazasa eroforrasba..."
& $python.Source (Join-Path $projectDir "tools\pack_cards.py") --app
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
if (Test-Path $resObj) { Remove-Item $resObj -Force }
Write-Host "Eroforras forditasa (windres)..."
& $windres.Source -I (Join-Path $projectDir "videopoker_cards_dll") `
    (Join-Path $projectDir "videopoker_cards_dll\cards.rc") $resObj
if ($LASTEXITCODE -ne 0) {
    Write-Host "HIBA: a windres nem forditotta le a cards.rc-t." -ForegroundColor Red
    exit $LASTEXITCODE
}

Write-Host "Jatek ujralinkelese a beagyazott kepekkel..."
$gccArgs = @("-std=c++17", "-O2", "-municode", "-Isrc") +
        $sources + @($resObj) + @("-o", $exe) + $staticLinks +
        @("-lgdi32", "-luser32", "-lkernel32")
& $gxx @gccArgs
if ($LASTEXITCODE -ne 0) {
    Write-Host ""
    Write-Host "HIBA: az exe ujralinkelese nem sikerult." -ForegroundColor Red
    exit $LASTEXITCODE
}


Write-Host ""
Write-Host "Kesz: $exe  (a kartyakepek benne vannak)" -ForegroundColor Green
Write-Host "Inditas: $exe"
Write-Host ""
Write-Host "Az egyenlegek helye: $env:APPDATA\VideoPoker\scores.txt"
