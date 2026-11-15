param([string]$Compiler = 'gcc')
$ErrorActionPreference = 'Stop'
$repoRoot = Split-Path $PSScriptRoot -Parent
Push-Location $repoRoot
try {
    New-Item -ItemType Directory -Path '.build-check' -Force | Out-Null
    foreach ($name in @('b3_link', 'b3_imu', 'oled_recovery')) {
        $exe = Join-Path $repoRoot ".build-check/${name}_selftest.exe"
        & $Compiler -std=c11 -Wall -Wextra -ICore/Inc "tests/${name}_selftest.c" -o $exe
        if ($LASTEXITCODE -ne 0) { throw "Compile failed: $name" }
        & $exe
        if ($LASTEXITCODE -ne 0) { throw "Self-test failed: $name" }
    }
    $exe = Join-Path $repoRoot '.build-check/run_stop_controller_selftest.exe'
    & $Compiler -std=c11 -Wall -Wextra -ICore/Inc tests/run_stop_controller_selftest.c Core/Src/RunStopController.c -o $exe
    if ($LASTEXITCODE -ne 0) { throw 'Compile failed: run_stop_controller' }
    & $exe
    if ($LASTEXITCODE -ne 0) { throw 'Self-test failed: run_stop_controller' }
    Write-Output 'All host self-tests passed.'
} finally {
    Pop-Location
}
