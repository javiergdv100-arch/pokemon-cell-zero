# Compila y ejecuta los tests de CellZeroCore (C++ puro, MSVC via vcvars64).
# Uso: .\game\tools\core_tests\build.ps1            (compila y ejecuta)
#      .\game\tools\core_tests\build.ps1 -NoRun     (solo compila)
param([switch]$NoRun)
$ErrorActionPreference = "Stop"
$here = $PSScriptRoot
$gameDir = (Resolve-Path (Join-Path $here "..\..")).Path
$core = Join-Path $gameDir "CellZero\Source\CellZeroCore"
$data = Join-Path $gameDir "CellZero\Data"
$bin = Join-Path $here "bin"
New-Item -ItemType Directory -Force -Path $bin | Out-Null

$vcvars = "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
if (-not (Test-Path $vcvars)) { throw "No encuentro vcvars64.bat en $vcvars" }

$fw = { param($p) $p.Replace('\', '/') }
$exe = Join-Path $bin "CellZeroCoreTests.exe"
$bat = Join-Path $bin "compile.bat"
$srcs = @(
    (Join-Path $core "CcJson.cpp"),
    (Join-Path $core "CcData.cpp"),
    (Join-Path $core "CcBattle.cpp"),
    (Join-Path $core "CcBattleSerialization.cpp"),
    (Join-Path $core "CcProgress.cpp"),
    (Join-Path $here "tests.cpp")
) | ForEach-Object { '"' + (& $fw $_) + '"' }

$line = 'cl /nologo /std:c++20 /EHsc /W4 /O2 /MD /I"' + (& $fw $core) + '" /Fo"' + (& $fw $bin) + '/" /Fe:"' + (& $fw $exe) + '" ' + ($srcs -join ' ')
$lines = @(
    "@echo off",
    ("call `"" + $vcvars + "`" >nul"),
    "if errorlevel 1 exit /b 1",
    $line
)
Set-Content -Path $bat -Value $lines -Encoding ascii
cmd /c "`"$bat`""
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
if (-not $NoRun) { & $exe $data; exit $LASTEXITCODE }
