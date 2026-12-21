# M1a — Núcleo de reglas `CellZeroCore` v0 (datos, stats, tipos, daño y primer motor de turnos) con paridad Showdown

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Arrancar M1 con un `CellZeroCore` C++ puro (sin Unreal) que carga los datos v0, calcula estadísticas Gen 9, efectividades de tipo y daño idéntico a Showdown (verificado con números reales de Showdown), y resuelve turnos individuales básicos (movimientos dañinos con PP, precisión, crítico, tirada de daño, STAB, tipos, estados y boosts; quemadura/parálisis/veneno y residuales).

**Architecture:** `game/CellZero/Source/CellZeroCore/` con C++ estándar (sin headers de UE): `CcJson` (parser JSON mínimo), `CcData` (carga `game/CellZero/Data/*.json`), `CcBattle` (estado, RNG inyectable, eventos, fórmula de daño Gen 9 y turnos). Banco de pruebas `game/tools/core_tests/` con `tests.cpp` + `build.ps1` (cl.exe vía vcvars64). Sonda de paridad `game/tools/parity/probe.cjs` que ejecuta Showdown real (`pokemon-showdown@0.11.11`) con RNG guionizado y saca los números dorados.

**Tech Stack:** C++20 (MSVC 14.44), Node.js 24 + `pokemon-showdown@0.11.11` (solo para la sonda/paridad), JSON v0 ya versionado.

**Spec:** `docs/superpowers/specs/2026-12-21-motor-combate-design.md` (§6.3 motor de reglas, §8 paridad, §7 M1)

## Global Constraints

- Rama `feat/m1-core` (worktree `.worktrees/m1a-core`); `main` limpio en `99c3298`.
- `CellZeroCore` = C++ puro (std only). Sin UObject/UE aquí; el envoltorio UE llega en M1b.
- Determinismo: RNG inyectable (`IBattleRng`: `Random(from, toExclusive)`, `RandomChance(num, den)`); `Prng` xorshift con semilla y `ScriptedRng` para tests/paridad.
- Orden de tiradas por movimiento como Showdown: precisión `random(100) < acc` (si la precisión es número), crítico `random(24) < stage` (base 1/24), daño `random(16)` → factor `100-roll`/100, secundario `random(100) < chance`.
- Fórmula de daño Gen 9 como Showdown: `base = floor(floor(floor((2L/5+2)*BP*Atk/Def)/50)+2)`; luego modificadores con `modify(v, mod4096) = (v*mod4096 + 2047) / 4096` (redondeo mitad hacia abajo): crítico ×1.5, randomizer `floor(base*(100-roll)/100)`, STAB ×1.5, tipo ×2/×0.5/×0, quemadura ×0.5 (si físico y no Guts), etc. (orden exacto a contrastar con la sonda).
- Datos: añadir `target` a `moves.json` (necesario para saber si un boost/estado es al usuario o al rival) y regenerar; `check_data.mjs` gana comprobación de `scratch.target == "normal"`.
- Fuera de M1a (van a M1b/M1c): habilidades, objetos, clima/terreno/trampas, cambios, dobles, Mega/Tera/Z/Dinamax, sueño/congelación/confusión, tipos de IA.
- Tests: `game/tools/core_tests/build.ps1` compila y ejecuta `CellZeroCoreTests.exe` (salida ≠0 si falla algún test). Sonda: `node game/tools/parity/probe.cjs` (caché npm en `game/tools/parity/.cache/sd`, ignorada).
- Commits convencionales; sin push hasta merge.

## Review Focus

- Que los números dorados de daño salgan de Showdown real (sonda) y no de cuentas a mano.
- Que redondeos y orden de modificadores coincidan con Showdown (mitad hacia abajo, randomizer antes de STAB/tipo, crítico ×1.5 en Gen 9).
- Que el parser JSON y la carga de datos no revienten con escapes/acentos/`true` en `accuracy`.
- Que el turno respete prioridad/velocidad (parálisis a la mitad), consumo de PP, inmunidades de tipo en movimientos de estado (p. ej. Onda Trueno no afecta a Tierra) e inmunidades de estado por tipo (Fuego no se quema, Eléctrico no se paraliza, Veneno/Acero no se envenenan).
- Que los residuos (quemadura 1/16, veneno 1/8) se apliquen al final del turno y puedan debilitar.

---

### Task 1: Datos — añadir `target` a `moves.json` y regenerar

- [ ] `game/tools/build_data/build_data.mjs`: exportar `target: m.target` en cada movimiento; `check_data.mjs`: `scratch.target === "normal"`, `swordsdance.target === "self"`, `growl.target` empieza por `allAdjacent`/`normal` y todas las entradas tienen `target` no vacío. Regenerar y dejar el check en verde. Commit.

### Task 2: `CcJson` + `CcData` (carga de datos) — TDD

**Files:** `game/CellZero/Source/CellZeroCore/CcJson.h/.cpp`, `CcData.h/.cpp`, `game/tools/core_tests/tests.cpp`, `game/tools/core_tests/build.ps1`.
**Interfaces:**
- `struct CcJsonValue` (null/bool/number/string/array/object) y `CcJsonValue CcParseJson(const std::string&)`.
- `CcData LoadCcData(const std::string& dataDir)` con maps `species`, `moves`, `types`, `natures`, `abilities`, `items` (por id) y vectores con los registros crudos usados (`SpeciesData{id,num,nameEn,nameEs,types,baseStats{hp,atk,def,spa,spd,spe},abilities,weightkg,gen}`, `MoveData{id,num,nameEn,nameEs,type,category,basePower,accuracy(hasAccuracy bool),pp,priority,target,secondary{chance,status},boosts{...},status,...}`).
- Tests: carga real de `game/CellZero/Data` (19 tipos, 1416 especies, 951 movimientos, 25 naturalezas); Pikachu; Scratch ("Arañazo", 40, 100, 35, target normal); escapes/acentos (`Arañazo`), `accuracy:true` (p. ej. Swift/Feint Attack? usar move con accuracy true → `hasAccuracy=false`).

### Task 3: Stats, tipos y daño Gen 9 con paridad Showdown — TDD

**Files:** `CcBattle.h/.cpp` (stats, efectividad, `CalcDamage`), `game/tools/parity/probe.cjs`, tests.
- Stats: Pikachu L50 (31 IV/0 EV, neutra) = 110/75/60/70/70/110; Blastoise = 154/103/120/105/125/98; naturaleza Modesta (+SpA −Atk) → 77/67.
- Efectividad: `Thunderbolt` sobre Blastoise = 2; `Surf` sobre Pikachu = 1; `Normal` sobre Gengar (Ghost/Poison) = 0.
- Sonda Showdown (RNG guionizado): escenarios Pikachu Thunderbolt→Blastoise y Blastoise Surf→Pikachu con roll 0 y 15, crítico sí/no, y un caso con quemadura; los números salen de la sonda y se clavan en los tests.
- Daño: `CalcDamage(atacante, defensor, move, crit, roll)` coincide exactamente en todos los casos.

### Task 4: Motor de turnos v0 — TDD

**Files:** `CcBattle.h/.cpp` (`Battle`, `BattlePokemon`, `Side`, `Event`, `IBattleRng`, `Prng`, `ScriptedRng`), tests.
- `Battle(data, p1, p2, rng)`; `Start()`; `ChooseMove(side, index)`; `Step()` resuelve el turno cuando ambos han elegido; `Events()`.
- Movimientos dañinos: precisión (tirada siempre si accuracy numérica), crítico, daño, PP−1, secundarios (estado), debilitamiento.
- Movimientos de estado: `status` (brn/par/psn/tox) con inmunidades de tipo; `boosts` (self/foe según `target`), con etapas −6..+6 aplicadas a stats efectivos; inmunidad de tipo (Ground vs Thunder Wave) → fallo.
- Orden: prioridad, luego velocidad (parálisis ×0.5); empate de velocidad → no soportado/documentado (tests sin empates).
- Estados: parálisis (velocidad ×0.5; 25 % de no atacar con `random(100)<25`), quemadura (×0.5 daño físico; residual 1/16), veneno (residual 1/8; tóxico 1/16 creciente fuera de v0 → tratar como veneno normal con nota).
- Eventos: Move, Miss, Crit, Effectiveness, Damage, StatusApplied, Boost, StatusDamage, Faint, Winner, TurnEnd.
- Test de turno completo con guion de tiradas igual al de la sonda: tras el turno 1, Pikachu 34/110 y Blastoise 94/154 con las tiradas de la sonda.
- Tests: Growl baja Ataque (daño físico baja en el turno siguiente), Swords Dance sube Ataque +2, Thunder Wave paraliza a Blastoise y falla con Sandshrew? (Ground), Will-O-Wisp a Snorlax aplica quemadura y residual 1/16; movimientos de estado ignoran precisión 100% con tirada.

### Task 5: README + commit final + revisión + merge
- README `game/CellZero/README.md`: sección «CellZeroCore (M1a)» con cómo compilar/ejecutar tests y la sonda, y qué cubre/queda fuera.
- Revisión final (revisor fresco) → arreglos Important con test → merge a `main` + push + limpieza de worktree.
