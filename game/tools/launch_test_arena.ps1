# Lanza la arena de pruebas de CellZero en modo ventana y, si hay segundo monitor,
# mueve la ventana alli (Unreal recentra la ventana unos segundos despues de abrir,
# por eso se reposiciona durante ~24 s).
#
# Uso:  .\game\tools\launch_test_arena.ps1            (en el segundo monitor si existe)
#       .\game\tools\launch_test_arena.ps1 -Primary   (en el monitor principal)
#       .\game\tools\launch_test_arena.ps1 -Shot test_arena.png   (captura y sale)
param(
    [int]$Width = 1280,
    [int]$Height = 720,
    [string]$Shot = "",
    [switch]$Primary
)

$ErrorActionPreference = "Stop"
$editor = "C:\Program Files\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe"
$uproject = Join-Path (Split-Path $PSScriptRoot -Parent) "CellZero\CellZero.uproject"
if (-not (Test-Path $editor)) { throw "No encuentro UnrealEditor.exe en $editor" }
if (-not (Test-Path $uproject)) { throw "No encuentro $uproject" }

$argsList = @("`"$uproject`"", "-game", "-windowed", "-ResX=$Width", "-ResY=$Height", "-nosplash")
if ($Shot) { $argsList += "-arenashot=$Shot" }
$p = Start-Process -FilePath $editor -ArgumentList $argsList -PassThru
Write-Host "CellZero arena lanzada (PID $($p.Id))"

Add-Type @"
using System;
using System.Runtime.InteropServices;
public static class CzWin {
  [DllImport("user32.dll")] public static extern bool MoveWindow(IntPtr hWnd, int X, int Y, int w, int h, bool repaint);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr hWnd);
}
"@
Add-Type -AssemblyName System.Windows.Forms

$screens = [System.Windows.Forms.Screen]::AllScreens
$target = $null
if (-not $Primary -and $screens.Count -gt 1) {
    $target = $screens | Where-Object { -not $_.Primary } | Select-Object -First 1
}
if ($null -eq $target) {
    Write-Host "No hay segundo monitor (o se pidio -Primary): la ventana se queda donde la ponga Unreal."
    exit 0
}

$x = $target.Bounds.X + 20
$y = $target.Bounds.Y + 20
$moved = $false
for ($i = 0; $i -lt 48; $i++) {
    Start-Sleep -Milliseconds 500
    $pr = Get-Process -Id $p.Id -ErrorAction SilentlyContinue
    if (-not $pr) { break }
    if ($pr.MainWindowHandle -ne [IntPtr]::Zero) {
        [CzWin]::MoveWindow($pr.MainWindowHandle, $x, $y, $Width, $Height, $true) | Out-Null
        $moved = $true
        if ($i -eq 30) { [CzWin]::SetForegroundWindow($pr.MainWindowHandle) | Out-Null }
    }
}
if ($moved) { Write-Host "Ventana colocada en el monitor secundario ($x, $y) ${Width}x${Height}." }
