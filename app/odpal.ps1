# Buduje i uruchamia aplikacje. Najprosciej: dwuklik na odpal.cmd.
# Z terminala: powershell -ExecutionPolicy Bypass -File app\odpal.ps1   (argumenty ida do aplikacji)
# Komunikaty bez polskich znakow - Windows PowerShell 5.1 czyta skrypty w innym kodowaniu.

$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot   # folder app/ - tu sa config.txt, dane i raporty

# --- Qt, kompilator, CMake i Ninja z instalatora Qt (tylko dla tego uruchomienia) ---
$qt = Get-ChildItem C:\Qt -Directory -ErrorAction SilentlyContinue | Where-Object { $_.Name -match '^6\.\d+(\.\d+)?$' } |
      Sort-Object { [version]$_.Name } | Select-Object -Last 1
if (-not $qt -or -not (Test-Path "$($qt.FullName)\mingw_64")) { throw "Brak Qt 6 (MinGW 64-bit) w C:\Qt - zainstaluj Qt z qt.io" }
$qtKit = "$($qt.FullName)\mingw_64"
$mingw = Get-ChildItem C:\Qt\Tools -Directory -Filter 'mingw*_64' -ErrorAction SilentlyContinue | Select-Object -Last 1
if (-not $mingw) { throw "Brak C:\Qt\Tools\mingw..._64 - doinstaluj w Qt: Build Tools -> MinGW" }
$env:PATH = "$qtKit\bin;$($mingw.FullName)\bin;C:\Qt\Tools\CMake_64\bin;C:\Qt\Tools\Ninja;$env:PATH"

# --- Konfiguracja stanowiska ---
if (-not (Test-Path config.txt)) {
    Copy-Item config.example.txt config.txt
    Write-Host "Utworzono config.txt z config.example.txt"
}

# --- Budowanie ---
if (-not (Test-Path build\CMakeCache.txt)) {
    cmake -S . -B build -G Ninja -DCMAKE_CXX_COMPILER=g++ "-DCMAKE_PREFIX_PATH=$($qtKit -replace '\\', '/')"
    if ($LASTEXITCODE -ne 0) { throw "cmake nie zadzialal" }
}
cmake --build build
if ($LASTEXITCODE -ne 0) { throw "Budowanie nie wyszlo - bledy wyzej" }

Write-Host "Start aplikacji..." -ForegroundColor Green
& .\build\wypozyczalnia.exe @args
