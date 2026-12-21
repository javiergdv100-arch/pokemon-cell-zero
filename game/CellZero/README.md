# CellZero — motor de combate de Pokémon Cell Zero (Unreal Engine 5.9)

Estado: **M0a** — esqueleto del proyecto C++ y **arena de pruebas de combate** generada por código.
La arena es provisional (suelo de rejilla, dos plataformas, sol/cielo y cámara fija de combate);
no es la arena final del juego.

- Diseño: `../../docs/superpowers/specs/2026-12-21-motor-combate-design.md`
- Plan de este trozo: `../../docs/superpowers/plans/2026-12-21-m0-arena-pruebas.md`
- Captura: `../../docs/arena_pruebas.png`

## Requisitos

- Unreal Engine **5.9** en `C:\Program Files\Epic Games\UE_5.9`
- VS 2022 Build Tools (MSVC 14.44) y **Windows SDK** 10.0.22621 o superior (10.0.26100 recomendado)
- PowerShell

## Comandos (PowerShell)

Compilar el módulo del editor:

```powershell
& "C:\Program Files\Epic Games\UE_5.9\Engine\Build\BatchFiles\Build.bat" CellZeroEditor Win64 Development -Project="C:\Users\Javier\Projects\PokemonCellZero\game\CellZero\CellZero.uproject" -WaitMutex -FromMsBuild
```

Tests de automatización (`CellZero.Arena.*`, 7 tests):

```powershell
& "C:\Program Files\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "C:\Users\Javier\Projects\PokemonCellZero\game\CellZero\CellZero.uproject" '-ExecCmds=Automation RunTests CellZero.Arena' '-TestExit=Automation Test Queue Empty' -unattended -nopause -nullrhi -nosplash -log -stdout
```

Ver la arena en vivo (la coloca en el segundo monitor si existe):

```powershell
.\game\tools\launch_test_arena.ps1
```

Captura automática (pide la foto y sale solo a los ~4 s; queda en `Saved\Screenshots\WindowsEditor\`):

```powershell
.\game\tools\launch_test_arena.ps1 -Shot test_arena.png
```

También se puede lanzar a pelo: `UnrealEditor.exe <uproject> -game -windowed -ResX=1280 -ResY=720`
(se cierra con Alt+F4). Unreal recentra la ventana unos segundos después de abrir; si se quiere
en el otro monitor, usar el script o moverla cuando ya esté colocada.

## Estructura

- `Source/CellZero/Arena/TestArenaSpec.h/.cpp` — datos de la arena (`FTestArenaSpec`):
  suelo de rejilla de 90 m, dos plataformas (`PlayerPlatform` cerca a la izquierda,
  `EnemyPlatform` lejos a la derecha), cámara fija (FOV 58), sol y intensidades.
- `Source/CellZero/Arena/TestArenaGameMode.h/.cpp` — `ATestArenaGameMode`: construye la arena al
  arrancar sobre `/Engine/Maps/Entry` con mallas y materiales `/Engine/*`, pone la cámara como view
  target y lleva el modo `-arenashot=<archivo>`.
- `Source/CellZero/Tests/` — tests de automatización (`CellZero.Arena.*`).
- `Config/DefaultEngine.ini` — mapa y GameMode por defecto, render ligero (DX12 SM6, sin Lumen,
  Nanite, ray tracing, VSM ni Mesh Distance Fields; FXAA; `t.MaxFPS=60`).
- `../../game/tools/launch_test_arena.ps1` — lanzador de la arena (opcionalmente en el monitor 2 o
  con captura).

## Notas de esta máquina

- Faltaba el Windows SDK; se instaló `Microsoft.WindowsSDK.10.0.26100` con winget.
- El UHT de UE 5.9 fallaba con «Two headers with the same name is not allowed» por dos cabeceras
  `CustomizableObjectSkeletalMesh.h` dentro del plugin Mutable del motor (pasaba hasta con la
  plantilla `TP_Blank`). Se renombró la interna de `MutableRuntime` a
  `CustomizableObjectSkeletalMeshInternal.h` (e includes actualizados) en
  `Engine\Plugins\Mutable\Source`; copia del original en `%TEMP%\opencode\ue59_workaround\`.
  Es reversible y no afecta a CellZero (no usamos Mutable).
- `CellZero.uproject` activa `ModelContextProtocol` (MCP) y desactiva `Mutable`/`MutableAgentSkills`.
