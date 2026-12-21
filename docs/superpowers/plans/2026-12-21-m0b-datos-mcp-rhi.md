# M0b — MCP en `CellZero`, generador de datos v0 (Showdown + ES/EN) y medidas de consumo / Vulkan vs DX12 (UE 5.9)

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Cerrar M0: (1) comprobar el servidor MCP dentro del proyecto `CellZero` y medir el consumo del editor; (2) generar los datos v0 del juego desde Pokémon Showdown (especies, movimientos, habilidades, objetos, tipos, naturalezas, learnsets) con nombres oficiales EN/ES desde PokeAPI; (3) medir DX12 vs Vulkan en la arena y decidir RHI por defecto.

**Architecture:** Scripts Node.js en `game/tools/build_data/` (`build_data.mjs` + `check_data.mjs`) que leen la npm `pokemon-showdown@0.11.11` (Dex `gen9`) y CSVs de PokeAPI (en `.cache/` ignorado) y escriben JSON en `game/CellZero/Data/`. Medidas de rendimiento con lanzamientos reales de `UnrealEditor.exe -game` (DX12 y `-vulkan`) y del editor.

**Tech Stack:** Node.js 24 (ya instalado), npm, `pokemon-showdown@0.11.11` (MIT), CSVs de PokeAPI (`raw.githubusercontent.com/PokeAPI/pokeapi/master/data/v2/csv/`), Unreal Engine 5.9.

**Spec:** `docs/superpowers/specs/2026-12-21-motor-combate-design.md` (§6.2 datos, §6.11 rendimiento, §7 M0)

## Global Constraints

- Rama `feat/m0b-datos-mcp-rhi` (worktree `.worktrees/m0b-datos`); `main` limpio en `5b91096`.
- Datos: Showdown `0.11.11` fijado; contenido histórico incluido (Past/Future con su campo `isNonstandard`); **excluir** especies `CAP` (fakes de Smogon) y `Custom` (llamada mía). Nombres EN de Showdown + nombres ES de PokeAPI (los que falten caen a EN con contador de cobertura).
- Ficheros generados en `game/CellZero/Data/*.json` (se versionan); `.cache/` de `game/tools/build_data/` ignorado.
- Tests: `node game/tools/build_data/check_data.mjs` (sale ≠0 si algo falla).
- Sin tocar `DefaultEngine.ini` salvo que las medidas justifiquen cambiar el RHI por defecto.
- Commits convencionales; sin push hasta merge.

## Review Focus

- Que el MCP responda de verdad en `CellZero` (no solo puerto abierto) y que se haya cerrado el editor tras medir.
- Que los JSON de datos no estén inflados ni incompletos: cobertura ES alta en especies/movimientos/habilidades/tipos/naturalezas; `isNonstandard` conservado; formas incluidas con nombre ES razonable.
- Que la conversión de la tabla de tipos sea correcta (Showdown 0/1/2/3 → multiplicador 1/2/0.5/0) y que Los learnsets no rompan el tamaño.
- Que las medidas DX12 vs Vulkan sean comparables (misma escena, misma duración) y que el RHI elegido esté justificado en el README.

---

### Task 1: MCP en `CellZero` + consumo del editor (evidencia, ya hecho en sesión)

Evidencia tomada con el editor abierto (`UnrealEditor.exe game/CellZero/CellZero.uproject -nosplash -unattended`, PID 14188, luego cerrado):
- Puerto 8000 escuchando a los **8 s** de lanzar.
- `tools.unreal.list_toolsets()` → **162 líneas** de toolsets (EditorActorSubsystem, UMGEditor, FileSystemToolset, ConsoleSubsystem, SceneCaptureToolset, AutomationTestToolset, PerfToolset, SlateInspectorToolset, BlueprintToolsets, ShellToolset…).
- `tools.unreal.describe_toolsets(["Engine.ConsoleSubsystem"])` → 4 herramientas reales (SetCVarValue, SearchCVars, SearchConsoleCommands, RunConsoleCommand, GetCVarValue).
- Consumo del editor en reposo (tras ~1,5 min, mapa Entry): **Working Set 3.441 MB / Privado 3.813 MB**; CPU 39,5 s; RAM libre del sistema 2,6 GB con el editor abierto → 6,1 GB al cerrarlo.

- [ ] **Step 1:** anotar estas medidas en `game/CellZero/README.md` (sección «Medidas M0») y en `docs/superpowers/plans` no; solo README. Commit junto a Task 3.

---

### Task 2: Generador de datos v0 (`game/tools/build_data/`)

**Files:**
- Create: `game/tools/build_data/check_data.mjs`
- Create: `game/tools/build_data/build_data.mjs`
- Create: `game/tools/build_data/.gitignore` → `.cache/`
- Create (generados): `game/CellZero/Data/meta.json`, `types.json`, `species.json`, `moves.json`, `abilities.json`, `natures.json`, `items.json`, `learnsets.json`

**Interfaces:**
- `node game/tools/build_data/check_data.mjs` → imprime resumen y cobertura; exit 0 si todo OK.
- `node game/tools/build_data/build_data.mjs` → descarga caches si faltan (`npm install pokemon-showdown@0.11.11` en `.cache/sd`; CSVs PokeAPI en `.cache/pokeapi`) y regenera `game/CellZero/Data/*.json`.

**Esquema JSON (v0):**
- `meta.json`: `{showdownVersion, generatedAt, counts:{types,species,moves,abilities,natures,items,learnsets}, sources:{showdown, pokeapi}, excluded:["CAP","Custom"]}`
- `types.json`: `[{id, nameEn, nameEs, damageTaken:{attackerId: 0|0.5|1|2}}]` (19 tipos, incluido Stellar; multiplicador explícito ya convertido).
- `species.json`: `[{id, num, nameEn, nameEs, types:[...], baseStats:{hp,atk,def,spa,spd,spe}, abilities:{0,1,H?}, weightkg, gen, forme, baseSpecies, isNonstandard}]` (excluye CAP/Custom; `forme`/`baseSpecies`/`isNonstandard` solo si existen).
- `moves.json`: `[{id, num, nameEn, nameEs, type, category, basePower, accuracy, pp, priority, flags?, secondary?, boosts?, status?, shortDescEn, isNonstandard?}]`
- `abilities.json`: `[{id, num, nameEn, nameEs, rating, shortDescEn, isNonstandard?}]`
- `natures.json`: `[{id, nameEn, nameEs, plus, minus}]`
- `items.json`: `[{id, num, nameEn, nameEs, shortDescEn, isNonstandard?}]`
- `learnsets.json`: `{speciesId: [moveId, ...]}`

- [ ] **Step 1: Escribir `check_data.mjs` (test que falla primero)**

Comprobaciones:
  - Existen los 8 JSON.
  - `types`: 19; `water` recibe de `electric` 2 y de `fire` 0.5; `normal` recibe de `ghost` 0; `fire` recibe de `water` 2; nombres ES: Fire→"Fuego", Water→"Agua".
  - `species`: ≥ 1400; Pikachu `{id:"pikachu", num:25, types:["Electric"], nameEn:"Pikachu", nameEs:"Pikachu", baseStats:{hp:35,atk:55,def:40,spa:50,spd:50,spe:90}, abilities:{0:"Static",H:"Lightning Rod"}}`; sin `isNonstandard` CAP/Custom; `charizardmegax` presente con `nameEs` empezando por "Charizard" y no vacío; todas con nameEn/nameEs.
  - `moves`: ≥ 900; `scratch` → `num:10, type:"Normal", category:"Physical", basePower:40, pp:35, accuracy:100, nameEs:"Arañazo"`; `terablast` existe; todas nameEn/nameEs.
  - `abilities`: ≥ 300; `static` → `nameEs:"Electricidad estática"`, `num:9`.
  - `natures`: 25; `adamant` → `plus:"atk", minus:"spa"`, `nameEs:"Firme"`.
  - `items`: ≥ 500; `leftovers` → `nameEs:"Restos"`; `charizarditex` existe.
  - `learnsets`: ≥ 1200 especies; `pikachu` incluye `thunderbolt`.
  - Cobertura de nameEs: especies ≥ 95 %, movimientos ≥ 98 %, habilidades ≥ 95 %, objetos ≥ 80 % (imprime los % y avisa de ejemplos sin traducir).

- [ ] **Step 2: Ejecutar `node game/tools/build_data/check_data.mjs` → RED (faltan ficheros).**

- [ ] **Step 3: Implementar `build_data.mjs`** (caché npm + CSVs; carga `Dex.mod('gen9')`; mapeos por `num` para species/moves/abilities/items; formas por `pokemons.csv` identifier sin guiones; tipos/naturalezas por nombre EN; escribe los 8 JSON con `JSON.stringify` compacto o indent 1? compacto para no inflar) y `.gitignore` con `.cache/`.

- [ ] **Step 4: Ejecutar `build_data.mjs` y después `check_data.mjs` → GREEN.** Anotar tamaños de los JSON.

- [ ] **Step 5: Commit** `feat(datos): generador v0 desde Showdown + nombres ES/EN (PokeAPI) con check de validacion y datos generados`.

---

### Task 3: Consumo y RHI — DX12 vs Vulkan en la arena

- [ ] **Step 1:** Lanzar la arena con DX12 (`UnrealEditor.exe <uproject> -game -windowed -ResX=1280 -ResY=720 -arenashot=bench_dx12.png`) y con `-vulkan` (`... -vulkan -arenashot=bench_vulkan.png`). De cada log (`Saved/Logs/CellZero.log`): línea del RHI usado (`LogRHI`/`LogD3D12RHI`/`LogVulkanRHI`), tiempo desde arranque hasta captura, y errores. Medir con el proceso vivo ~15 s (sin `-arenashot`) Working Set y CPU con PowerShell (2 muestras) y cerrarlo.

- [ ] **Step 2:** Escribir resultados y decisión de RHI en `game/CellZero/README.md` («Medidas M0») + nota de MCP/editor. Si Vulkan va igual o mejor y sin errores → fijar Vulkan por defecto (preferencia del usuario); si no, DX12. Cambio de RHI solo si aplica (línea en `DefaultEngine.ini` documentada).

- [ ] **Step 3: Commit** `docs(game): medidas M0 (MCP editor, consumo, DX12 vs Vulkan) y RHI por defecto`.
