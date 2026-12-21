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

## CellZeroCore (M1a–M1d — C++ puro, sin Unreal)

`game/CellZero/Source/CellZeroCore/` es el núcleo de reglas en C++20 estándar (sin headers de UE):
`CcJson` (parser JSON mínimo), `CcData` (carga `Data/*.json`), `CcBattle` (estadísticas Gen 9, tipos,
daño y combates individuales con equipos y cambios; RNG inyectable y eventos).

```powershell
# Compilar y pasar los tests (48 tests, 391 comprobaciones; usa MSVC via vcvars64)
.\game\tools\core_tests\build.ps1

# Sonda de paridad con Showdown real (RNG guionizado): saca los números dorados
node game\tools\parity\probe.cjs
```

- **Cubierto:** carga de datos v0; stats Gen 9 (IV/EV/naturaleza); efectividad de tipos; fórmula de
  daño Gen 9 (base, crítico ×1,5, randomizer 85–100, STAB, tipos con resistencia 0,5×/0,25× truncando
  como Showdown —dos `/2` en doble resistencia—, quemadura; modificadores mitad-hacia-abajo);
  **equipos de varios Pokémon** (cambios voluntarios antes que los movimientos, reemplazo obligatorio
  tras debilitarse sin gastar turno ni tiradas, ganador cuando cae el equipo entero; al salir se
  reinician boosts y etapa de tóxico); turnos con prioridad/velocidad (etapas antes de la parálisis
  ×0,5) y **empate de velocidad** con `Random(2)` (1 → bando 1), PP, **inmunidad de tipo comprobada
  antes de la tirada de precisión** (sin gastar tiradas), precisión (`random(100) < acc`), **crítico
  según `critRatio`** (`willCrit` fijo sin tirada; si no, `randomChance(1, [24,8,2,1])`), secundarios
  de estado (`random(100) < chance`, tirados también si el golpe debilita), estados brn/par/psn/tox
  con inmunidades de tipo, parálisis 25 % de no atacar, residuos en orden Showdown (veneno/tóxico
  orden 9 antes que quemadura 10; a igualdad, el más rápido; tóxico = `max(PS/16,1) × etapa`, tope 15)
  y boosts −6..+6 con objetivos resueltos para individuales (`self`/`allies`/`allyTeam`/
  `adjacentAllyOrSelf` → usuario; `adjacentAlly` falla; resto → rival); **estados y efectos (M1c):**
  sueño (`slp`: `Random(2,5)` turnos, se descuenta al intentar moverse y al llegar a 0 despierta y
  ataca), congelación (`frz`: 20 % `Random(5) < 1` de descongelarse; movimientos con `defrost` y
  golpes de tipo Fuego descongelan; Hielo inmune), confusión (volátil: `Random(2,6)`; `Random(100) < 33`
  de golpearse con 40 BP físico sin tipo, STAB, crítico ni quemadura (como `getConfusionDamage` de
  Showdown)), flinch (volátil de un turno), orden antes de moverse slp/frz 10 → flinch 8 → confusión 3 →
  parálisis 1; secundarios con `volatileStatus`/`boosts` al objetivo y `self.boosts` al usuario;
  `self.boosts` del movimiento (Close Combat, Overheat…) tira `Random(100)` siempre y respeta
  `self.chance` (Diamond Storm); un bloque `secondary: {}` vacío también consume su `Random(100)`;
  descongelar al objetivo por tipo Fuego o `thawsTarget` (Scald…) ocurre después del secundario;
  drenaje (`round(daño_real × num/den)`, evento `Drain`), retroceso
  (`clamp(round(daño_real × num/den), 1)`, evento `Recoil`) y curación (`heal`: falla con PS lleno,
  `round(maxHP × num/den)`, evento `Heal`); daño fijo (`damage: "level"` o número, sin crítico ni
  tirada de daño). Los movimientos de estado ignoran la inmunidad de tipo salvo `ignoreImmunity: false`
  (Onda Trueno). **Multi-golpe, `secondaries[]` y potencia variable (M1d):**
  - multi-golpe: número fijo sin tirada de conteo, o `[2,5]` con `Random(20)` tras la precisión y la
    muestra de Showdown (`<7`→2, `<14`→3, `<17`→4, si no 5); por golpe crítico (`Random(critMult)`) y
    daño (`Random(16)`); el bucle se corta al debilitar al objetivo (un solo `Faint`/`Winner`, sin
    tiradas de más); el daño real total alimenta drenaje/retroceso;
  - `secondaries[]`: una tirada `Random(100)` por entrada y golpe, en orden, se aplica si
    `roll < chance` (sin `chance` en los datos = 100); manda sobre `secondary` (Showdown trae ambos
    duplicados; `secondary` queda de respaldo si no hay `secondaries`). Con el objetivo debilitado se
    tiran igualmente y solo se aplica el `self` del secundario. Double Iron Bash y Twineedle tiran su
    secundario por golpe;
  - potencia variable: Low Kick/Grass Knot (peso del rival en hectogramos: ≥2000→120, ≥1000→100,
    ≥500→80, ≥250→60, ≥100→40, si no 20), Heavy Slam/Heat Crash (ratio de pesos ≥5→120, ≥4→100,
    ≥3→80, ≥2→60, si no 40), Stored Power/Power Trip (`20 + 20 ×` etapas positivas, incluidas
    precisión/evasión), Eruption/Water Spout/Dragon Energy (`floor(base × PS/maxPS)`, mín 1) y Hard
    Press (fórmula exacta de Showdown con `floor(hp×4096/maxHP)`, mín 1); los movimientos con
    `basePower: 0` de potencia variable/fija especial no soportados (Gyro Ball, Electro Ball,
    Flail/Reversal, OHKO, Counter/Mirror Coat, Endeavor, Super Fang…) fallan con `Failed "nobp"` tras
    la precisión y sin crítico ni tirada de daño;
  - `selfBoost` (Scale Shot, Clanging Scales, Clangorous Soulblaze): se aplica al usuario una vez tras
    acertar el movimiento, sin tirada;
  - las etapas de precisión/evasión se registran en `boosts[]` (`StatAccuracy`/`StatEvasion`, −6..+6,
    se reinician al salir) y cuentan para Stored Power/Power Trip; **aún no modifican la tirada de
    precisión**.
- **Paridad:** los números de daño/turno de los tests salen de `probe.cjs` ejecutando Showdown
  `0.11.11` real con cola de tiradas guionizada (p. ej. Pikachu L50 Trueno→Blastoise L50: 60 con roll
  15, 72 con roll 0, 90 crítico; Surf→Pikachu 76/91; Tackle de Snorlax quemado 15 vs 31; Mew Aerial
  Ace→Aron 5; tóxico a Blastoise 145→127→100; cambio a Pikachu recibiendo Tackle 83/110; KO y
  reemplazo con Blastoise/Snorlax L5; Stone Edge 1/8 crítico 154 vs 181; Bullet Seed 2×14→207 y
  conteos 3/4/5→193/179/165; Double Kick 2×34→167; Double Iron Bash 2×33→169 + flinch; Twineedle
  2×11 + psn + residual→113; Fire Fang 35 + brn→186 + flinch; Triple Arrows 96→139 + Def −1;
  Scale Shot 5 golpes→165 + Def −1/Vel +1; Low Kick/Grass Knot 107/193; Heavy Slam/Heat Crash→125 y
  Heavy Slam pequeño 213; Stored Power con Danza Espada 202 y con Coil (precisión cuenta) 193; Power
  Trip 171; Eruption 150/175→128 BP→190; Dragon Energy 150/175→128 BP→190; Water Spout→183; Hard
  Press 185/235→78 BP→143).
- **Aún fuera (M1e+):** habilidades, objetos, clima/terreno/trampas, Mega/Tera/Z/Dinamax, crítico que
  ignora boosts, STAB Tera, dobles, y el envoltorio Unreal (módulo `CellZeroCore` + tests de
  automatización). En v0 aún no se calculan: movimientos con `multiaccuracy` (Population Bomb,
  Triple Kick, Triple Axel: una sola tirada de precisión y potencia plana; Triple Kick/Axel no escalan
  10/20/30 ni 20/40/60 por golpe), otros callbacks de potencia variable no listados arriba (Hex,
  Facade, Acrobatics, Avalanche… siguen con su BP estático; Weather Ball/Terrain Pulse usan 50 BP
  fijo, correcto solo mientras no haya clima/terreno) y los 34 movimientos dañinos con `basePower: 0`
  sin soporte (Gyro Ball, Electro Ball, Flail/Reversal, OHKO, Counter/Mirror Coat, Endeavor, Super
  Fang…), que fallan con `nobp`; efectos de secundarios con `volatileStatus` distinto de
  confusión/flinch (Protección,
  Sustituto, Trampa…), condiciones `onTry` específicas (p. ej. Dream Eater pide rival dormido), las
  etapas de precisión/evasión en la tirada de acierto, modificadores de peso por habilidad/objeto,
  `secondaries[]` con `onHit` propio, ni el reinicio de etapa de tóxico al salir está validado contra
  Showdown; drenaje y retroceso no se aplican si el golpe decide el combate (regla del plan M1c;
  Showdown sí los aplica).
- `game/tools/core_tests/.gitignore` ignora `bin/`; `game/tools/parity/.gitignore` ignora `.cache/`
  (la sonda instala `pokemon-showdown@0.11.11` ahí si no se le pasa `SD_CACHE`).

## Datos del juego (v0, `game/CellZero/Data/`)

Generados por `game/tools/build_data/build_data.mjs` desde `pokemon-showdown@0.11.11` (mecánicas,
Dex `gen9`) y los CSV de PokeAPI (nombres oficiales ES). Regenerar y validar:

```powershell
node game/tools/build_data/build_data.mjs
node game/tools/build_data/check_data.mjs
```

- 19 tipos (tabla de daño ya convertida a multiplicadores), **1.416 especies** (sin CAP/Custom),
  **951 movimientos**, **317 habilidades**, **25 naturalezas**, **581 objetos**, **1.152 learnsets**.
- Nombres EN + ES en todo; `meta.json` lleva `esFallbacks`: 0 especies base sin ES, 47 formas
  compuestas (base + forma), 33 movimientos G-Max sin nombre ES en PokeAPI (se quedan en EN),
  4 habilidades y 18 objetos sin ES en PokeAPI.
- La caché (`.cache/` con la npm de Showdown y los CSV) está ignorada por git.

## Medidas M0 (21/12/2026, este PC: RTX 4070 Laptop, 16 GB RAM, 16 hilos)

**MCP en `CellZero`** (editor abierto con `-nosplash -unattended`, luego cerrado):
- Puerto MCP 8000 escuchando a los **8 s** de lanzar.
- `list_toolsets` → **162 líneas** de toolsets disponibles (EditorActor, UMG, FileSystem, ConsoleSubsystem,
  SceneCapture, AutomationTest, Perf, SlateInspector, Blueprint, Shell…), solo con `ModelContextProtocol`
  en el `.uproject` (no hace falta `AllToolsets`).
- `describe_toolsets(["Engine.ConsoleSubsystem"])` → 5 herramientas reales (Get/SetCVarValue, SearchCVars,
  SearchConsoleCommands, RunConsoleCommand).
- Editor en reposo (mapa Entry): **Working Set 3.441 MB / Privado 3.813 MB**, CPU 39,5 s; al cerrarlo
  la RAM libre del sistema pasó de 2,6 GB a 6,1 GB.

**Arena `-game` (sin cocinar; modo desarrollo, no es el juego final):**
- **DX12 (SM6)**: funciona; ventana en ~8 s; captura `-arenashot` en 68,7 s de reloj en frío (incluye
  compilación de shaders en el worktree); en régimen Working Set ~2,6 GB / Privado ~3,1 GB.
- **Vulkan (`-vulkan`)**: el motor avisa que este proyecto no tiene datos Vulkan SM6
  («User requested RHI 'Vulkan' but that is not supported by this project's data. Defaulting to
  Feature Level 'SM5'»), carga `VulkanRHI` (Async Compute y Wave Ops OK en la RTX 4070) pero se queda
  colgado tras «Running DelayedAutoRegister Phase ShaderTypesReady» más de 4 minutos sin abrir ventana
  ni sacar captura (se mató a los 240 s).
- **Decisión: DX12 SM6 por defecto** (la ruta que funciona y la principal de Unreal en Windows). Vulkan
  no aporta y además pierde SM6; se puede revisar más adelante si interesa.

## Notas de esta máquina

- Faltaba el Windows SDK; se instaló `Microsoft.WindowsSDK.10.0.26100` con winget.
- El UHT de UE 5.9 fallaba con «Two headers with the same name is not allowed» por dos cabeceras
  `CustomizableObjectSkeletalMesh.h` dentro del plugin Mutable del motor (pasaba hasta con la
  plantilla `TP_Blank`). Se renombró la interna de `MutableRuntime` a
  `CustomizableObjectSkeletalMeshInternal.h` (e includes actualizados) en
  `Engine\Plugins\Mutable\Source`; copia del original en `%TEMP%\opencode\ue59_workaround\`.
  Es reversible y no afecta a CellZero (no usamos Mutable).
- `CellZero.uproject` activa `ModelContextProtocol` (MCP) y desactiva `Mutable`/`MutableAgentSkills`.
