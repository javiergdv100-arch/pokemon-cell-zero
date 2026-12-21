# M0a — Esqueleto de `game/CellZero` + arena de pruebas de combate (Unreal 5.9)

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Un proyecto Unreal 5.9 C++ mínimo (`game/CellZero`) que compila con render ligero, con una arena de pruebas de combate generada por código (suelo de rejilla, dos plataformas, sol, cielo y cámara fija de combate) verificada con una captura real.

**Architecture:** Sin assets binarios nuevos: la arena se describe en `FTestArenaSpec` (`Source/CellZero/Arena/TestArenaSpec.h/.cpp`) usando mallas `/Engine/BasicShapes/*` y materiales `/Engine/EngineMaterials/*`; `ATestArenaGameMode` la construye en runtime sobre el mapa `/Engine/Maps/Entry`. La verificación visual se hace con un modo `-arenashot=<archivo>` que pide la captura y sale solo.

**Tech Stack:** Unreal Engine 5.9 (C++), VS 2022 Build Tools (MSVC 14.44), UnrealBuildTool, Automation Tests de `Core`.

**Spec:** `docs/superpowers/specs/2026-12-21-motor-combate-design.md` (§6.7 presentación, §6.11 rendimiento, §7 M0)

## Global Constraints

- Proyecto en `game/CellZero/`; UE en `C:\Program Files\Epic Games\UE_5.9`; rama `feat/m0-arena-pruebas` (worktree), `main` limpio y sincronizado.
- Render ligero: `DefaultGraphicsRHI=DefaultGraphicsRHI_DX12`, SM6, sin Lumen/Nanite/RayTracing/VSM/MeshDistanceFields, FXAA, `t.MaxFPS=60`, `r.AllowStaticLighting=False`.
- Plugins mínimos: `ModelContextProtocol` + toolsets de editor necesarios (`EditorToolset`, `FileSystemToolset`, `ConsoleToolset`, `SceneCaptureToolset`, `AutomationTestToolset`, `SlateInspectorToolset`); nada de `AllToolsets`.
- Build settings como la plantilla `TP_Blank` de 5.9: `BuildSettingsVersion.V8`, `EngineIncludeOrderVersion.Unreal5_9`.
- Sin assets binarios nuevos en este trozo (solo contenido `/Engine`).
- Tests de automatización con prefijo `CellZero.` (`IMPLEMENT_SIMPLE_AUTOMATION_TEST`).
- Commits convencionales, uno por tarea o paso lógico; no push hasta merge.
- TDD: ningún código de producción sin un test que falle antes (el andamiaje de proyecto/configuración es la excepción de configuración).

## Review Focus

- Que el proyecto no herede el mapa OpenWorld ni plugins pesados (arranque ligero).
- Que la cámara encuadre como el combate clásico (jugador abajo-izquierda cerca, rival lejos a la derecha, horizonte en el tercio superior) — se comprueba en la captura.
- Que la luz no deje la escena negra o quemada (SkyAtmosphere + dirección de sol marcada como `AtmosphereSunLight` + SkyLight con captura en tiempo real).
- Que `-arenashot` no deje procesos colgados (siempre sale solo tras la captura).
- Rutas de assets `/Engine` resueltas (si una malla o material no carga, el log lo dice y la captura lo delata).

---

### Task 1: Proyecto `CellZero` que compila + `FTestArenaSpec` con tests

**Files:**
- Create: `game/CellZero/CellZero.uproject`
- Create: `game/CellZero/Config/DefaultEngine.ini`
- Create: `game/CellZero/Config/DefaultGame.ini`
- Create: `game/CellZero/Source/CellZero.Target.cs`
- Create: `game/CellZero/Source/CellZeroEditor.Target.cs`
- Create: `game/CellZero/Source/CellZero/CellZero.Build.cs`
- Create: `game/CellZero/Source/CellZero/CellZero.cpp`
- Create: `game/CellZero/Source/CellZero/Arena/TestArenaSpec.h`
- Create: `game/CellZero/Source/CellZero/Arena/TestArenaSpec.cpp`
- Create: `game/CellZero/Source/CellZero/Tests/TestArenaSpecTest.cpp`
- Modify: `.gitignore` (raíz) → añadir `Binaries/`, `*.pdb`, `.vs/`

**Interfaces:**
- Consumes: nada.
- Produces:

```cpp
// Arena/TestArenaSpec.h
struct FTestArenaPlatform
{
    FName Name;
    FVector Location;   // cm
    FVector Scale;      // malla base /Engine/BasicShapes/Cylinder (100 cm diámetro x 100 cm alto)
};

struct FTestArenaSpec
{
    FString GroundMeshPath;        // "/Engine/BasicShapes/Plane.Plane"
    FString GroundMaterialPath;    // "/Engine/EngineMaterials/WorldGridMaterial.WorldGridMaterial"
    FVector GroundLocation;        // (0, 0, 0)
    FVector GroundScale;           // (90, 90, 1) -> 90 m x 90 m
    FString PlatformMeshPath;      // "/Engine/BasicShapes/Cylinder.Cylinder"
    FString PlatformMaterialPath;  // "/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"
    TArray<FTestArenaPlatform> Platforms;
    FVector CameraLocation;        // (-700, -30, 215)
    FVector CameraTarget;          // (0, 40, 105)
    float CameraFOV;               // 58
    FRotator SunRotation;          // (-42, -35, 0)
    float SunIntensity;            // 8.0
    float SkyLightIntensity;       // 1.0
};

FTestArenaSpec MakeDefaultTestArenaSpec();

// Unidades de la malla /Engine/BasicShapes/Plane: 100 x 100 cm.
inline constexpr float TestArenaPlaneUnitCm = 100.0f;
```

- [ ] **Step 1: Escribir el test que falla** en `game/CellZero/Source/CellZero/Tests/TestArenaSpecTest.cpp`

Cuatro tests:
- `CellZero.Arena.SpecHasTwoPlatforms`: `Platforms.Num() == 2`; `Platforms[0].Name == FName("PlayerPlatform")`; `Platforms[1].Name == FName("EnemyPlatform")`.
- `CellZero.Arena.PlatformsSitOnGround`: para cada plataforma, `Loc.Z - 50*Scale.Z == 0` (±0,01) y `|Loc.X| + 50*Scale.X <= GroundScale.X*TestArenaPlaneUnitCm*0.5` y lo mismo en Y.
- `CellZero.Arena.CameraFramesBothPlatforms`: `CameraLocation.X < Platforms[0].Location.X`; el vector a `CameraTarget` cumple `Dot(<-1,0,0>) < -0.8`? No: mirar hacia delante desde la cámara: `Dir = (CameraTarget - CameraLocation).GetSafeNormal()`, `Dir.X > 0.8`; ambas plataformas tienen `Dot(Platform.Location - CameraLocation, Dir) > 0`; `FOV` en [40, 75].
- `CellZero.Arena.SunAndSkyAreLit`: `SunRotation.Pitch` en [-80, -20]; `SunIntensity > 0`; `SkyLightIntensity > 0`; las rutas de malla empiezan por `"/Engine/"`.

- [ ] **Step 2: Crear el andamiaje del proyecto (sin `TestArenaSpec.h/.cpp`) y compilar → RED**

   - `CellZero.uproject`: módulo `CellZero` (Runtime, Default) + plugins `ModelContextProtocol`, `EditorToolset`, `FileSystemToolset`, `ConsoleToolset`, `SceneCaptureToolset`, `AutomationTestToolset`, `SlateInspectorToolset` (estos seis con `"TargetAllowList": ["Editor"]`).
   - Targets con `BuildSettingsVersion.V8`, `EngineIncludeOrderVersion.Unreal5_9`.
   - `CellZero.Build.cs`: `Core`, `CoreUObject`, `Engine`, `InputCore` (públicos).
   - `CellZero.cpp`: `IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, CellZero, "CellZero");`
   - `DefaultEngine.ini`: `GameDefaultMap=/Engine/Maps/Entry`, `EditorStartupMap=/Engine/Maps/Entry`; `[/Script/Engine.RendererSettings]` ligero (sin Lumen/Nanite/RT/VSM/MDF, FXAA, `r.AllowStaticLighting=False`, `r.DefaultFeature.MotionBlur=False`); `[/Script/WindowsTargetPlatform.WindowsTargetSettings]` `DefaultGraphicsRHI=DefaultGraphicsRHI_DX12` + `+D3D12TargetedShaderFormats=PCD3D_SM6`; `[SystemSettings] t.MaxFPS=60`.
   - `DefaultGame.ini`: `[/Script/EngineSettings.GeneralProjectSettings]` `ProjectName=CellZero`.
   - `.gitignore`: añadir `Binaries/`, `*.pdb`, `.vs/`.

   Run (build): `cmd /c ""C:\Program Files\Epic Games\UE_5.9\Engine\Build\BatchFiles\Build.bat" CellZeroEditor Win64 Development -Project="<worktree>\game\CellZero\CellZero.uproject" -WaitMutex -FromMsBuild"`
   Expected: FAIL — error de compilación del test (`Arena/TestArenaSpec.h` no encontrado / `MakeDefaultTestArenaSpec` sin declarar).

- [ ] **Step 3: Implementar `TestArenaSpec.h` y `TestArenaSpec.cpp`** con los valores del bloque Interfaces (`MakeDefaultTestArenaSpec()` devuelve la spec con las 2 plataformas: `PlayerPlatform` en `(-250, -150, 6)` escala `(3.3, 3.3, 0.12)` y `EnemyPlatform` en `(270, 130, 6)` escala `(2.8, 2.8, 0.12)`).

- [ ] **Step 4: Compilar (PASS de build) y correr los tests de automatización**

   Run: `"C:\Program Files\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "<worktree>\game\CellZero\CellZero.uproject" -ExecCmds="Automation RunTests CellZero.Arena" -TestExit="Automation Test Queue Empty" -unattended -nopause -nullrhi -nosplash -log -stdout` (redirigido a archivo; buscar `Test Completed. Result={Success}` y `4` tests).
   Expected: PASS 4/4, exit code 0.

- [ ] **Step 5: Commit**

```bash
git add .gitignore game/CellZero
git commit -m "feat(game): proyecto Unreal C++ CellZero minimo y spec de la arena de pruebas con tests"
```

---

### Task 2: `ATestArenaGameMode` construye la arena y saca la captura

**Files:**
- Create: `game/CellZero/Source/CellZero/Arena/TestArenaGameMode.h`
- Create: `game/CellZero/Source/CellZero/Arena/TestArenaGameMode.cpp`
- Modify: `game/CellZero/Config/DefaultEngine.ini` → `GlobalDefaultGameMode=/Script/CellZero.TestArenaGameMode`
- Create: `game/CellZero/Source/CellZero/Tests/TestArenaShotArgTest.cpp`

**Interfaces:**
- Consumes: `FTestArenaSpec`, `MakeDefaultTestArenaSpec()` (Task 1).
- Produces:

```cpp
// Arena/TestArenaGameMode.h
UCLASS()
class CELLZERO_API ATestArenaGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ATestArenaGameMode();
    virtual void StartPlay() override;
    static bool TryParseArenaShotName(const FString& InCommandLine, FString& OutFileName);
private:
    void BuildTestArena();
    void HandleArenaShot();
    void HandleShotQuit();
    TObjectPtr<class ACameraActor> ArenaCamera;
    FString PendingShotName;
    FTimerHandle ShotTimer;
    FTimerHandle QuitTimer;
};
```

- `TryParseArenaShotName`: busca `-arenashot=`; si no está → false; si el valor tras `=` está vacío (hasta espacio o fin) → false; si no, `OutFileName` = ese valor (sin comillas) y true.
- `StartPlay()`: `Super::StartPlay()`, `BuildTestArena()`, configura cámara como view target del PlayerController (`bAutoManageActiveCameraTarget = false`), y si `TryParseArenaShotName(FCommandLine::Get(), PendingShotName)` → timer 2,0 s a `HandleArenaShot` y timer 2,0 s después a `HandleShotQuit`.
- `BuildTestArena()`: crea con `SpawnActor` (mobility Movable en los componentes):
  - Suelo: `AStaticMeshActor` con `Spec.GroundMeshPath` + `Spec.GroundMaterialPath` en `Spec.GroundLocation` escala `Spec.GroundScale`.
  - Plataformas: por cada `FTestArenaPlatform` otro `AStaticMeshActor` con `PlatformMeshPath` + `PlatformMaterialPath`, `Location`, `Scale`.
  - Sol: `ADirectionalLight` en `Spec.SunRotation`, `UDirectionalLightComponent::SetIntensity(Spec.SunIntensity)` y `SetAtmosphereSunLight(true)`.
  - Cielo: `ASkyAtmosphere`.
  - Luz ambiental: `ASkyLight` con `SetRealTimeCapture(true)` e intensidad `Spec.SkyLightIntensity`.
  - Cámara: `ACameraActor` en `Spec.CameraLocation` mirando a `Spec.CameraTarget` (`(Target - Location).Rotation()`), FOV `Spec.CameraFOV`; view target del jugador.
- `HandleArenaShot()`: `FScreenshotRequest::RequestScreenshot(PendingShotName, false, false);`
- `HandleShotQuit()`: `FPlatformMisc::RequestExit(false);`

- [ ] **Step 1: Escribir el test que falla** en `Tests/TestArenaShotArgTest.cpp`:
  - `CellZero.Arena.ShotArgAbsent`: `TryParseArenaShotName(TEXT("-game -windowed"), Name)` → false.
  - `CellZero.Arena.ShotArgParsed`: `TryParseArenaShotName(TEXT("-game -arenashot=arena_test.png -windowed"), Name)` → true y `Name == "arena_test.png"`.
  - `CellZero.Arena.ShotArgEmptyIgnored`: `TryParseArenaShotName(TEXT("-arenashot= -windowed"), Name)` → false.
  Compilar → RED (sin declarar `ATestArenaGameMode`).

- [ ] **Step 2: Implementar `TestArenaGameMode.h/.cpp`** y añadir `GlobalDefaultGameMode=/Script/CellZero.TestArenaGameMode` en `DefaultEngine.ini`. Compilar → PASS.

- [ ] **Step 3: Correr los tests de automatización** (`CellZero.Arena`) → 7/7 PASS.

- [ ] **Step 4: Captura real de la arena**
  Run: `UnrealEditor.exe "<worktree>\game\CellZero\CellZero.uproject" -game -windowed -ResX=1280 -ResY=720 -arenashot=test_arena -nosplash -log` (esperar a que el proceso termine solo; máx. 180 s; si no termina, matar y revisar log).
  Buscar el PNG en `game/CellZero/Saved/Screenshots/**/test_arena.png` y abrirlo.
  Expected: imagen 1280x720 con suelo de rejilla gris, dos plataformas cilíndricas claras (una abajo a la izquierda, otra más lejos a la derecha), cielo azul con horizonte en el tercio superior y escena iluminada (no negra).

- [ ] **Step 5: Commit**

```bash
git add game/CellZero
git commit -m "feat(game): arena de pruebas de combate (TestArenaGameMode) con captura automatica -arenashot"
```

---

### Task 3: Cerrar M0a — copia de la captura en `docs/` y README breve de `game/CellZero`

**Files:**
- Create: `docs/arena_pruebas.png` (copia 1280x720 de la captura)
- Create: `game/CellZero/README.md` (qué es, cómo compilar, cómo lanzar la arena, cómo correr los tests, cómo sacar captura)

- [ ] **Step 1:** copiar la captura verificada a `docs/arena_pruebas.png`; escribir `game/CellZero/README.md` con los comandos exactos de build/test/arena.
- [ ] **Step 2:** `git add` + `git commit -m "docs(game): captura de la arena de pruebas y README de game/CellZero"`.

---

## Self-review

- Cobertura del trozo pedido («arena sencilla de pruebas para los combates»): spec de layout, game mode que la construye, captura real verificada, tests de los invariantes y del flag de captura.
- Lo que queda para después dentro de M0: generador de datos v0, comprobación MCP en `CellZero`, medición de consumo, RHI Vulkan vs DX12 (van en el siguiente plan de M0).
