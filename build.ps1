<#
.SYNOPSIS
    Build ff1_reimagine.exe (Raylib 5.5 + C99) and/or run headless C99 unit tests.
.EXAMPLE
    .\build.ps1          # Build build\ff1_reimagine.exe
    .\build.ps1 -Test    # Build and run build\test_runner.exe (pure C99, zero GUI)
    .\build.ps1 -Run     # Build and launch the game
    .\build.ps1 -Strict  # Compile with -Werror
#>
param(
    [switch]$Test,
    [switch]$Run,
    [switch]$Strict
)

$ErrorActionPreference = "Stop"
$Root = $PSScriptRoot
$Gcc  = "C:\raylib\w64devkit\bin\gcc.exe"
$RaylibInc = "C:\raylib\raylib\src"
$RaylibLib = "C:\raylib\raylib\src"
$BuildDir  = Join-Path $Root "build"

if (-not (Test-Path $Gcc)) { throw "GCC not found at $Gcc" }
New-Item -ItemType Directory -Force -Path $BuildDir | Out-Null

$WarnFlags = @("-std=c99", "-O2", "-Wall", "-Wextra")
if ($Strict) { $WarnFlags += "-Werror" }

if ($Test) {
    $coreSrc = Get-ChildItem (Join-Path $Root "src") -Filter "core_*.c" | ForEach-Object { $_.FullName }
    $testExe = Join-Path $BuildDir "test_runner.exe"
    $argsList = $WarnFlags + @("-I$(Join-Path $Root 'include')", (Join-Path $Root "tests\test_main.c")) + $coreSrc + @("-o", $testExe, "-lm")
    Write-Host "[BUILD] Compiling headless tests..." -ForegroundColor Cyan
    & $Gcc @argsList
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    Write-Host "[TEST] Running $testExe" -ForegroundColor Green
    & $testExe
    exit $LASTEXITCODE
}

$allSrc = Get-ChildItem (Join-Path $Root "src") -Filter "*.c" | ForEach-Object { $_.FullName }
$gameExe = Join-Path $BuildDir "ff1_reimagine.exe"
$argsList = $WarnFlags + @(
    "-I$(Join-Path $Root 'include')",
    "-I$RaylibInc"
) + $allSrc + @(
    "-o", $gameExe,
    "-L$RaylibLib",
    "-lraylib", "-lopengl32", "-lgdi32", "-lwinmm", "-lm"
)

Write-Host "[BUILD] Compiling $gameExe ($($allSrc.Count) C files)..." -ForegroundColor Cyan
& $Gcc @argsList
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
Write-Host "[OK] Built $gameExe" -ForegroundColor Green

if ($Run) {
    & $gameExe
}
