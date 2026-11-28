# check_dlls.ps1 - ellenorzi, hogy a videopoker.exe onmagaban futtathato-e.
#
# Hasznalat (PowerShell, a projekt mappajabol):
#     powershell -ExecutionPolicy Bypass -File check_dlls.ps1
#     powershell -ExecutionPolicy Bypass -File check_dlls.ps1 bin\Debug\videopoker.exe
#
# Ha az exe MinGW-s DLL-eket igenyel (libgcc_s_seh-1.dll, libstdc++-6.dll,
# libwinpthread-1.dll), a script megkeresi oket a Code::Blocks MinGW mappajaban
# es az exe mellé masolja. A legjobb megoldas megis a statikus linkeles
# (-static -static-libgcc -static-libstdc++), amit a projekt mar tartalmaz.

param(
    [string]$Exe = "",
    [string]$MinGWBin = ""
)

$ErrorActionPreference = "Continue"

function Find-Exe {
    param([string]$Path)
    $candidates = @()
    if ($Path -ne "") { $candidates += $Path }
    $candidates += @(
        "bin\Debug\videopoker.exe",
        "bin\Release\videopoker.exe",
        "dist\videopoker.exe",
        "videopoker.exe"
    )
    foreach ($c in $candidates) {
        if (Test-Path $c) { return (Resolve-Path $c).Path }
    }
    return ""
}

function Find-MinGWBin {
    $roots = @(
        "C:\Program Files\CodeBlocks\MinGW\bin",
        "C:\Program Files (x86)\CodeBlocks\MinGW\bin",
        "C:\Program Files\CodeBlocks\MinGW64\bin",
        "C:\MinGW\bin",
        "C:\mingw64\bin",
        "C:\msys64\mingw64\bin"
    )
    foreach ($r in $roots) {
        if (Test-Path (Join-Path $r "libgcc_s_seh-1.dll")) { return $r }
    }
    # Code::Blocks telepites tipikus helye, verzios alkonyvtarakkal
    foreach ($base in @("C:\Program Files\CodeBlocks", "C:\Program Files (x86)\CodeBlocks", "D:\CodeBlocks")) {
        if (Test-Path $base) {
            $hit = Get-ChildItem -Path $base -Filter "libgcc_s_seh-1.dll" -Recurse -ErrorAction SilentlyContinue |
                   Select-Object -First 1
            if ($hit) { return $hit.DirectoryName }
        }
    }
    return ""
}

$exePath = Find-Exe $Exe
if ($exePath -eq "") {
    Write-Host "Nem talaltam a videopoker.exe-t. Add meg utvonalat:" -ForegroundColor Yellow
    Write-Host "  powershell -ExecutionPolicy Bypass -File check_dlls.ps1 bin\Debug\videopoker.exe"
    exit 1
}

Write-Host "Vizsgalt fajl: $exePath"
$exeDir = Split-Path -Parent $exePath

# A MinGW-s DLL-ek, amiket a GCC-s exe igenyelhet
$needed = @("libgcc_s_seh-1.dll", "libstdc++-6.dll", "libwinpthread-1.dll")

# Megnezzuk, melyik DLL-ek hivatottak az exe-ben (egyszeru bináris kereses)
$bytes = [System.IO.File]::ReadAllBytes($exePath)
$text = [System.Text.Encoding]::ASCII.GetString($bytes)
$missing = @()
foreach ($dll in $needed) {
    if ($text.Contains($dll)) {
        $local = Join-Path $exeDir $dll
        if (Test-Path $local) {
            Write-Host ("  OK      " + $dll + " (az exe mellett van)") -ForegroundColor Green
        } else {
            Write-Host ("  HIANYZIK " + $dll) -ForegroundColor Red
            $missing += $dll
        }
    }
}

if ($missing.Count -eq 0) {
    Write-Host ""
    Write-Host "Az exe onmagaban futtathato (statikus linkeles vagy minden DLL a helyen)." -ForegroundColor Green
    exit 0
}

if ($MinGWBin -eq "") { $MinGWBin = Find-MinGWBin }
if ($MinGWBin -eq "") {
    Write-Host ""
    Write-Host "Nem talaltam a MinGW bin mappajat. Keresd meg kezzel, majd:" -ForegroundColor Yellow
    Write-Host "  powershell -ExecutionPolicy Bypass -File check_dlls.ps1 `"$exePath`" `"C:\...\CodeBlocks\MinGW\bin`""
    Write-Host ""
    Write-Host "Jobb megoldas: epitsd ujra a projektet (Ctrl+F11) - a .cbp mar statikusan linkel." -ForegroundColor Cyan
    exit 1
}

Write-Host ""
Write-Host "MinGW mappa: $MinGWBin"
foreach ($dll in $missing) {
    $src = Join-Path $MinGWBin $dll
    if (Test-Path $src) {
        Copy-Item $src $exeDir -Force
        Write-Host ("  masolva: " + $dll) -ForegroundColor Green
    } else {
        Write-Host ("  nem talalhato: " + $src) -ForegroundColor Red
    }
}

Write-Host ""
Write-Host "Kesz. Inditsd ujra az exe-t." -ForegroundColor Cyan
Write-Host "Hosszu tavon a statikus linkeles a tiszta megoldas (a .cbp ezt hasznalja)." -ForegroundColor Gray
