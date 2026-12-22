# M1n-c — Arnés de paridad de batallas aleatorias contra Showdown

- **Fecha:** 22/12/2026
- **Estado:** implementado (herramientas); hallazgos de motor documentados para slices posteriores
- **Rama / worktree:** `feat/m1n-paridad` / `.worktrees/m1n-paridad` (base `main` en `0594e3c`)
- **Spec:** `docs/superpowers/specs/2026-12-22-m1n-exp-serializacion-paridad.md` (§4)
- **Ficheros nuevos:** `game/tools/parity/random_battles.cjs`, `game/tools/parity/runner.cpp`,
  `game/tools/parity/build_runner.ps1`; `game/tools/parity/.gitignore` (añade `bin/`).
  **Sin cambios en el motor** (`CcBattle.*`, `CcData.*`, `CcProgress.*`, `CcJson.*` intactos).

---

## 1. Objetivo y alcance

Generar **batallas aleatorias** en Showdown 0.11.11 (`gen9customgame`, singles) con un RNG guionizado,
capturar por paso la cola exacta de tiradas que consume Showdown y ejecutar el mismo caso en
`CellZeroCore` comprobando:

1. **Consumo de RNG idéntico:** mismas llamadas normalizadas `(base, span, raw)` en el mismo orden en
   `Start()` y en cada `Step()`; sin overdraws; sin tiradas sobrantes al final del caso.
2. **Estado idéntico:** snapshot canónico tras `Start()` y tras cada paso (turno, ganador, clima y
   duración, terreno y duración, activos, trampas/pantallas por lado, y por Pokémon: especie, PS, PS
   máx., estado, sueño, etapas, debilitado, objeto, habilidad, confusión, `timesAttacked`).

Cualquier divergencia se clasifica como `call_mismatch`, `overdraw`, `leftover_draws`,
`state_mismatch`, `choice_rejected` o `engine_error`, con el primer índice/llamada/campo que difiere y
el log de Showdown del paso.

## 2. Arquitectura

```
game/tools/parity/
  probe.cjs              (existente)
  random_battles.cjs     (nuevo) generador + orquestador Node
  runner.cpp             (nuevo) runner C++ con CellZeroCore
  build_runner.ps1       (nuevo) compila bin/CellZeroParityRunner.exe (MSVC, mismas flags que core_tests)
  .gitignore             (.cache/ y bin/)
  .cache/                (ignorado) random_cases*.json, runner_out*.json, random_report*.json, failures/*
```

### 2.1 `random_battles.cjs`

- Carga `Data/*.json` y Showdown (`SD_CACHE` o `.cache/sd`, igual que `probe.cjs`) y **valida los pools
  al arrancar**: ids existentes en Data y Dex; en P0 los movimientos son daño puro (categoría física o
  especial, BP > 0, precisión 100 o `true`, sin secundarios/etapas/multigolpe/clima/terreno/…); en
  P0–P3 las especies tienen velocidad neutra distinta a nivel 50.
- **Semillas y flujos:** caso `i` → `caseSeed = baseSeed + i` (base por defecto `20261222`). De
  `caseSeed` salen tres generadores `splitmix32` independientes (`teamRng`, `playRng`, `drawRng`)
  con etiquetas distintas, así que las decisiones no alteran equipos y todo es reproducible.
  `raw = drawRng() & 0x7FFFFFFF`.
- **Equipos:** tamaño según perfil; especies sin repetir entre ambos equipos (de un pool con
  velocidades neutras únicas); nivel del perfil; 1–4 movimientos distintos (al menos uno dañino);
  habilidad/objeto/naturaleza/EV según perfil; IV 31; género explícito (`M`/`F`/`N`) para que Showdown
  no consuma RNG al crear los Pokémon. A Showdown se le pasan nombres EN de `dex`; al runner, ids del
  motor.
- **Captura RNG en Showdown:** se sustituye `b.prng.random` antes de `setPlayer` y se registra cada
  llamada como `(base, span, raw)`:
  - `from === undefined` (float) → se marca `unsupported_float_random` y el caso se omite (no apareció
    en ninguna tanda).
  - `to === undefined` → `(0, max(from,1), raw)` con valor `raw % from` (0 si `from ≤ 1`).
  - `from, to` → `(from, to − from, raw)` con valor `from + raw % (to − from)` (si `to ≤ from`, span 1).
  - Se envuelve `b.prng.shuffle` para contar barajados: cualquier llamada implica empate de velocidad
    (o de handlers) y el caso se omite como `speed_tie` salvo que el perfil permita empates.
- **Pasos:** `setPlayer` + vista previa (`team 1` en ambos bandos) + cambio inicial forman
  `startDraws`/`expectStart`. Después:
  - `requestState === "move"` → paso `turn` con elecciones de ambos bandos (cambio voluntario con
    probabilidad `switchProb` si hay banca viva, o movimiento habilitado según la petición de Showdown
    y no agotado en PP base del motor).
  - `requestState === "switch"` → paso `switch`; eligen solo los bandos con `forceSwitch[0]`. Sirve
    tanto para **reemplazo tras debilitamiento** como para **pivote a mitad de turno** (Chilly
    Reception: el activo que cambia sigue vivo → `NeedsPivotSwitch` en el motor).
  - Traducción de índices: `switch N` de Showdown usa la posición actual en `side.pokemon`; el caso
    guarda el **índice original** (`order[side].indexOf(pokemon)`), con `order[side]` capturado tras la
    vista previa. Los snapshots se emiten en orden original.
  - Contador de turnos propio (`kind:"turn"` completados; un pivote pausa el turno y lo completa el
    paso `switch` siguiente; un reemplazo no cuenta turno). No se usa `b.turn` directamente.
  - Hasta `maxSteps` por caso (20 en P0, 30 en P1–P3). Se corta antes si el motor agotaría el PP base
    de todas sus ranuras (`truncated: "pp_motor_agotado"`), por la diferencia conocida de PP Ups.
- **Logs:** se guardan en memoria por seed/paso (últimas 12 líneas sin `|t:`) y se vuelcan en
  `.cache/failures/<seed>.json` (en `--profile all`: `<perfil>_<seed>.json`) solo si el caso falla.

### 2.2 Snapshot canónico

Mismo objeto para Showdown y para el motor (`expectStart` y `steps[*].expect`):

```json
{
  "turn": 1, "winner": -1,
  "weather": "", "weatherTurns": 0,
  "terrain": "", "terrainTurns": 0,
  "active": [0, 0],
  "sides": [{"hazards": {"spikes":0,"stealthrock":0,"stickyweb":0,"toxicspikes":0},
             "screens": {"reflect":0,"lightscreen":0,"auroraveil":0}}, { ... }],
  "team": [[{"species":"pikachu","hp":110,"maxhp":110,"status":"","sleepTime":0,
             "boosts":[0,0,0,0,0,0,0],"fainted":false,"item":"","ability":"runaway",
             "confused":false,"confusionTime":0,"timesAttacked":0}], [ ... ]]
}
```

- `weather`: `sunnyday→sun`, `raindance→rain`, `sandstorm→sand`, `snowscape/snow→snow`, `hail→hail`.
  `weatherTurns` / `terrainTurns` = `weatherState.duration` / `terrainState.duration` de Showdown
  (`WeatherTurnsLeft()` / `TerrainTurnsLeft()` en el motor).
- `sides[s].hazards`: capas (`spikes`, `toxicspikes` con `layers`; `stealthrock`, `stickyweb` 0/1).
  `sides[s].screens`: turnos restantes (`duration` de Showdown; `SideConditionTurnsLeft` del motor).
- **No se compara `order` de trampas** (el motor no lo expone en su API pública; el efecto se cubre
  por PS/estado). **No se comparan PP** (PP Ups de Showdown ×1,6 vs PP base del motor) ni el contador
  interno de tóxico (`statusState.stage`).
- **Normalización de debilitados:** Showdown limpia etapas/volátiles al debilitar (`clearVolatile`) y
  puede marcar `status: "fnt"`; el motor conserva esos campos internos. En ambos snapshots, si
  `fainted`: `status = ""`, `boosts = [0×7]`, `confused = false`, `confusionTime = 0`, `sleepTime = 0`.
  Un debilitado no vuelve a combatir, así que no se pierde ninguna diferencia observable.

### 2.3 `runner.cpp`

- CLI: `CellZeroParityRunner.exe <dataDir> <cases.json> <out.json> [--roundtrip] [--quiet]`.
- `ParityRng : cc::IBattleRng` (local al runner; no toca el núcleo): cola de crudos aplanada
  (`startDraws` + `steps[*].draws`), registra `(base, span, raw, value)` por llamada y cuenta
  overdraws; misma normalización que el override de Showdown y misma semántica que `ScriptedRng`.
- Por caso: parsea equipos con `CcJson`, construye `Battle`, `Start()`, compara llamadas y snapshot
  inicial; por paso aplica `ChooseMove`/`ChooseSwitch`, comprueba `BothChosen()` (`choice_rejected`),
  `Step()`, compara llamadas (primer diff `(base,span,raw)` → `call_mismatch`; llamada extra con cola
  vacía → `overdraw`) y snapshot (diff por rutas `team[1][0].hp`, `sides[0].hazards.spikes`, … hasta
  10). Si sobran crudos al final sin fallos previos → `leftover_draws`. Excepciones → `engine_error`.
- Salida JSON (`runner_out*.json`): `{schema, showdown, profile, roundtripRequested,
  roundtripSupported:false, roundtripNote, cases:[{seed, ok, stepsCompared, drawsCompared,
  failures:[…]}], totals:{…}}`.
- Códigos: `0` = todos los casos OK; `1` = ejecutó todo y hubo fallos de paridad (imprime diff legible
  por seed/paso); `2` = uso / E-S / error interno.
- **`--roundtrip`:** reconocido pero no disponible en esta rama porque `Battle::Serialize/Restore`
  llega con M1n-a (no está en `main` `0594e3c`). El runner lo anuncia (`AVISO …`) y sigue; el arnés
  queda preparado para activarlo cuando M1n-a entre.
- Variable de depuración `PARITY_DEBUG_EVENTS=1`: imprime los eventos del motor por paso.

### 2.4 `random_battles.cjs` (orquestación e informe)

1. Genera casos hasta tener `--cases` válidos (los seeds omitidos se cuentan en `casesSkipped` y
   `skippedSeeds`; tope de intentos `4×N+200`).
2. Escribe `.cache/random_cases.json` (o `random_cases_<perfil>.json` con `--profile all`).
3. Compila el runner si falta (`build_runner.ps1`), lo ejecuta y lee `runner_out*.json`.
4. Escribe `.cache/random_report.json` (o `random_report_<perfil>.json`) con el formato de §4.9 de la
   spec: `schema, showdown, profile, baseSeed, casesRequested, casesRun, casesPassed, casesFailed,
   casesSkipped, skippedSeeds, generationAttempts, stepsCompared, drawsCompared, casesTruncated,
   timingMs, roundtrip, failures[]`. `failures[]` lleva **un registro por caso fallido** (primer fallo,
   la divergencia raíz) con `seed, kind, step, stepKind, choices, firstCallDiff, stateDiffs, leftover,
   pista, extraFailureSteps, showdownLog`; el detalle completo (todos los pasos en cascada) queda en
   `failures/<seed>.json`.
5. Código de salida: `0` si todos los casos pasan; `1` si hay fallos de paridad; `2` error.

Uso:

```powershell
$env:SD_CACHE="C:\Users\Javier\AppData\Local\Temp\opencode\sd_cache"   # opcional si se usa .cache/sd
.\game\tools\parity\build_runner.ps1
node game\tools\parity\random_battles.cjs --profile p0 --cases 100 --seed 20261222
node game\tools\parity\random_battles.cjs --profile all --cases 100 --seed 20261222
node game\tools\parity\random_battles.cjs --profile p0 --case 20261228 --cases 1   # reproducir un fallo
node game\tools\parity\random_battles.cjs --profile p2 --cases 20 --verbose --roundtrip
```

Opciones: `--profile <p0|p1|p2|p3|all>`, `--cases N`, `--seed S`, `--case S`, `--roundtrip`,
`--max-steps N`, `--no-run`, `--verbose`.

## 3. Perfiles

| Perfil | Contenido | Equipos / nivel | Empates | Skips esperados |
|---|---|---|---|---|
| **P0 básico** | 8 especies (`snorlax, rhydon, machamp, blastoise, pikachu, charizard, alakazam, crobat`; velocidades neutras L50 50/60/75/98/110/120/140/150), 36 movimientos de daño puro (100 % o `true`, sin secundarios, BP fijo, sin callbacks), habilidad `runaway`, sin objetos, 31 IV / 0 EV / neutra | 1v1, nivel 50 | Prohibidos (pool con velocidades distintas) | `speed_tie` = 0 |
| **P1 estados** | 18 especies con velocidades neutras distintas; P0 + estados/cambios (Sword Dance, Coil, Will-O-Wisp, Thunder Wave, Toxic, Hypnosis, Confuse Ray, Recover, …), secundarios (Trueno, Rayo Hielo, Lanzallamas, Psicodélico, Air Slash, Fire Fang, Triple Arrows, Diamond Storm, Flame Charge, Close Combat, Scale Shot, Clanging Scales, Scald, …), drenaje/retroceso, daño fijo, multi-golpe, multiaccuracy, potencia variable y callbacks de estado de turno (Bolt Beak, Payback, Hex, Facade, Stomping Tantrum, …); `runaway`; sin objetos; cambios ~20 % | 1–3, nivel 50 | Detectados por `shuffle`; se omiten | `speed_tie` ≤ 5 % (en la tanda: 0) |
| **P2 campo** | 26 especies (velocidades neutras únicas); P1 + clima (movimientos y habilidades), 4 terrenos (movimientos y Surge), 4 trampas, 3 pantallas, Defog, Rapid Spin, Brick Break, Psychic Fangs, Raging Bull, Chilly Reception, Thunder/Hurricane/Blizzard/Hydro Steam, Rising Voltage/Expanding Force/Grassy Glide/Terrain Pulse/Steel Roller/Psyblade/Magnitude/Bulldoze; 53 habilidades modeladas (+20 % `runaway`); 23 objetos modelados (15 % sin objeto); naturalezas variadas (50 % neutras), EV 0 o 252/252 (50 %) | 1–3, nivel 50 | Detectados por `shuffle`; se omiten | idem (en la tanda: 0) |
| **P3 modelado** | Mismos pools que P2; equipos grandes | 2–6, nivel 50 | Detectados; se omiten | `speed_tie` (en la tanda: 8/108 intentos = 7,4 %) |

Los pools son listas curadas en `random_battles.cjs`; quedan fuera los movimientos/habilidades/objetos
no modelados del README («Aún fuera (M1k+)») y `trumpcard` (su potencia depende del PP restante, que
difiere por PP Ups). `p3` usa nivel 50 (no 5–100) para aislar equipos grandes/cambios del ruido de
niveles; ampliarlo es solo cambiar `levels` en `PROFILES.p3`.

## 4. Tanda real y resultados

Tanda documentada: `node game\tools\parity\random_battles.cjs --profile all --cases 100 --seed 20261222`
(Windows, Showdown 0.11.11, runner MSVC `/O2`). Tiempos aproximados: generación + runner P0 2,7 s,
P1 5,2 s, P2 11,4 s, P3 15,5 s.

| Perfil | Pedidos | Ejecutados | Pass | Fail | Skips | Truncados (PP) | Pasos | Tiradas | Fallos por tipo (raíz) |
|---|---|---|---|---|---|---|---|---|---|
| P0 | 100 | 100 | **98** | 2 | 0 | 0 | 473 | 2.492 | 2 × tipo (bug 1) |
| P1 | 100 | 100 | **82** | 18 | 0 | 3 | 1.232 | 5.709 | 12 × bug 1, 2 × bug 2, 1 × bug 3, 3 × bug 5 |
| P2 | 100 | 100 | **79** | 21 | 0 | 4 | 1.359 | 5.356 | 11 × bug 1, 1 × bug 2, 6 × bug 3, 2 × bug 5, 1 × bug 6 |
| P3 | 100 | 100 | **75** | 25 | 8 `speed_tie` | 5 | 2.456 | 9.024 | 19 × bug 1, 3 × bug 2, 2 × bug 3, 1 × bug 6 |

- `casesSkipped`: `unsupported_float_random = 0`, `showdown_error = 0`, `no_valid_choice = 0` en todos
  los perfiles. `attempts` de P3 = 108 (8 seeds omitidos por empate de velocidad).
- Un fallo de tipo `call_mismatch` en P1 (`seed 20261241`) es cascada del bug 1 (Triple Axel hace 1
  menos por golpe, el objetivo sobrevive con 1 PS y el motor sigue consumiendo tiradas).
- **Cobertura de la tanda** (pasos con algo distinto de lo inicial): P2 → clima 193, terreno 153,
  pantallas 26, trampas 139, estados 117, etapas 456; 53 habilidades no `runaway` y los 23 objetos
  usados; 88/100 casos con equipos de varios Pokémon y 111 pasos de cambio. P3 → clima 423, terreno
  371, pantallas 50, trampas 203, estados 436, etapas 703, 290 pasos de cambio y 2 pivotes.
- `startDraws` vacío en todos los casos de la tanda (no hubo empates de habilidades de entrada).
- **Reproducción determinista:** `--profile p0 --case 20261228 --cases 1` falla siempre en el paso 5
  con `team[0][0].hp: esperado 27 obtenido 28`; repetido dos veces da el mismo informe.
- **Prueba dirigida de pivote** (perfil temporal con Chilly Reception/Splash/Tackle/Llamarada, seed 1,
  8 pasos): pasa (incluye `turn` que pausa con `NeedsPivotSwitch` y `switch` que completa el turno).
- **Prueba dirigida de campo** (perfil temporal sin publicar con 28 movimientos de campo, clima,
  pantallas, trampas, Defog/Spin/Chilling y objetos/habilidades de P2, 40 casos, seeds 5000+): 37 pass,
  3 fail → 2 × bug 1 y 1 × bug 4 (seed 5022; ver §5.4).

## 5. Hallazgos (bugs y diferencias)

Ninguno se ha arreglado en esta rama (el alcance de M1n-c no toca el motor y el encargo lo prohíbe).
Cada uno lleva caso mínimo reproducible por aritmética/tiradas o seed del arnés.

### 5.1 Bug 1 — Redondeo de eficacia de tipos en tipos duales (resiste + es débil = neutro)

`CalcDamage` aplica la eficacia tipo a tipo en el orden de `defSp.types` (`dmg /= 2` y luego `dmg *= 2`).
Showdown suma primero el exponente (`typeMod = −1 + 1 = 0`) y no divide ni multiplica. Cuando un
defensor de dos tipos resiste y es débil al mismo tipo atacante (neto 1×), el motor pierde 1 de daño
si el valor previo a tipos es impar.

- **Caso mínimo:** Snorlax L50 (Run Away) con Ice Shard → Charizard L50 (Run Away) con Splash;
  elecciones `move 1/move 1`; tiradas `[[0,100,0],[0,24,23],[0,16,6]]` (acierta, no crítico, roll 6).
  Showdown: 23 de daño (Charizard 153→130). Motor: 22 (→131). Diferencia de snapshot:
  `team[1][0].hp: esperado 130 obtenido 131`.
- **Aritmética:** base `(((2·50/5+2)·40·130)/98)/50+2 = 25`; randomizer `floor(25·(100−6)/100) = 23`;
  Ice vs Fire/Flying = 0.5×2 = 1× → 23 (Showdown) vs `floor(23/2)·2 = 22` (motor).
- **Apariciones:** cualquier movimiento cuyo tipo sea resistido por un tipo del defensor y eficaz
  contra el otro (Fuego/Volador, Fuego/Acero, Hada/Acero, Lucha/Acero+Bicho, Agua/Dragón+Tierra,
  Planta/Dragón+Tierra, Hielo/Dragón+Hielo, Eléctrico/Agua+Volador…). En la tanda: P0 2/100, P1 12/100,
  P2 11/100, P3 19/100 (la mayoría de los fallos). Seeds mínimas del arnés: P0 `20261228` (paso 5),
  `20261250` (paso 0); P2 `20261222` (paso 1: Flare Blitz de Scizor sobre Heatran).
- **Arreglo sugerido (fuera de esta rama):** acumular el exponente de tipos (`+1`/`−1` por tipo,
  clamp ±6) y aplicar `×2` o `/2` ese número de veces una sola vez, como `battle-actions.ts`.

### 5.2 Bug 2 — El crítico no ignora etapas (documentado como «Aún fuera» en README)

Showdown, en un crítico, ignora las etapas negativas de Atk/SpA del atacante y las positivas de
Def/SpD del defensor (log `Negating (sp)def boost/penalty`). El README ya lo lista como no modelado
(«crítico que ignora boosts»); el arnés lo encuentra de forma espontánea en P1/P2/P3.

- **Caso mínimo:** T1 Mew (Splash) vs Snorlax (Iron Defense → Def +2), 0 tiradas. T2 Mew Tackle
  (crítico: `[[0,100,0],[0,24,0],[0,16,15]]`) vs Snorlax Splash. Showdown: 33 de daño (Snorlax
  235→202, ignora Def +2). Motor: 17 de daño (→218, aplica Def +2 y luego ×1,5).
- **Seeds:** P1 `20261231` (paso 18; Pikachu +2 Def sobrevive a Hard Press crítico con 4 PS en el motor
  y cae en Showdown), `20261291`; P2 `20261224`; P3 `20261224`, `20261276`, `20261324`.

### 5.3 Bug 3 — Drenaje/retroceso no se aplican si el golpe decide el combate (regla M1c documentada)

El README ya lo documenta («drenaje y retroceso no se aplican si el golpe decide el combate (regla
del plan M1c; Showdown sí los aplica)»). Showdown aplica `drain`/`Recoil` y también el retroceso de
Vidasfera aunque el golpe debilite al último rival; el motor omite drenaje/retroceso cuando
`winner >= 0`.

- **Seeds:** P2 `20261258` (paso 12: Drain Punch de Dragonite debilita a Metagross; Showdown cura 16,
  motor no), `20261229` (paso 15: Brave Bird crítico de Garchomp debilita a Conkeldurr; Showdown
  retroceso 39, motor no), `20261274`, `20261279`, `20261292` (Giga Drain + Vidasfera), `20261313`;
  P1 `20261320`; P3 `20261255`, `20261279`.

### 5.4 Bug 4 — El motor salta la acción del rival si el activo rápido se debilita a mitad de turno

Nuevo (no está en la lista del README). `Battle::ResolveAction` hace `if (def.fainted) return;` al
empezar, así que si el Pokémon rápido se debilita en su propio movimiento (Casco Dentado, retroceso de
Vidasfera/recueltas, confusión…) antes de que actúe el lento, el movimiento ya elegido del lento no se
resuelve. Showdown sí lo resuelve (el objetivo está debilitado, pero un movimiento propio como
Recover/Sunny Day funciona; uno de daño falla o golpea al rival debilitado).

- **Caso mínimo (probado con el runner):** p1 Pikachu L50 (Run Away, Population Bomb) + Snorlax en
  banca (Splash); p2 Heatran L50 (Run Away) @ Casco Dentado con Sunny Day. Turno 1: Pikachu
  Population Bomb (acierta los 7 primeros golpes; cada uno le hace 18 de Casco Dentado y cae en el
  7.º: 110→2→0) y Heatran Sunny Day. Tiradas: 21 = `[[0,100,0],[0,24,23],[0,16,15]] × 7` (una de
  precisión por golpe, crítico y daño). Showdown: Pikachu debilitado, Heatran a 152 PS, **clima `sun`
  con 4 turnos**, petición `switch` para p1. Motor: mismas 21 tiradas (sin `call_mismatch`) pero
  `weather: ""` y `weatherTurns: 0` porque no ejecuta Sunny Day.
- **Seed del perfil temporal de campo:** `5022` (paso 5): Pikachu Tackle contra Heatran @ Casco
  Dentado con Recover; en Showdown Pikachu cae por el Casco y Heatran cura 150→166; el motor emite
  Faint y no emite Heal (`Recover` saltado).
- No apareció en las tandas P0–P3 de 100 casos; sí en la prueba dirigida de campo (1/40).

### 5.5 Bug 5 — `selfBoost` (Scale Shot / Clanging Scales) se aplica aunque el objetivo caiga

Nuevo. En Showdown `move.selfBoost` solo se aplica si `moveResult` es verdadero
(`battle-actions.ts:520`); cuando el movimiento debilita al objetivo, `moveResult` es falso y no se
aplican los cambios (log `move failed because it did nothing`). El motor aplica
`mv.selfBoostBoosts` siempre que `hitsDone > 0` y el atacante siga vivo.

- **Caso mínimo Showdown:** Mew L50 con Scale Shot vs Snorlax L1 con Splash, tiradas
  `[[0,100,0],[0,20,0],[0,24,23],[0,16,15]]` (acierta, 2 golpes, no crítico, roll 15; cae al primer
  golpe): Showdown deja las etapas de Mew a 0; el motor aplica Def −1 / Vel +1 (y en Scale Shot de
  varios golpes hasta debilitar, una vez de más).
- **Seeds:** P1 `20261275` (paso 21, Scale Shot de Conkeldurr debilita a Blastoise: Showdown
  `boosts[1]:0`, motor `-1`; `boosts[4]:0` vs `+1`), `20261290` (Scale Shot de Tyranitar), `20261274`
  (paso 8, Clanging Scales de Heatran debilita a Charizard: `boosts[1]:0→-1`); P2 `20261296`,
  `20261312`.

### 5.6 Bug 6 — Residual de clima se corta cuando el primer activo decide el combate

Nuevo. En `ApplyEndOfTurn` los bucles de residual llevan `&& winner < 0`; si el daño de clima (p. ej.
granizo) debilita al último Pokémon de un bando, el motor deja de aplicar el residual al otro activo.
Showdown aplica el residual a ambos activos antes de resolver debilitamientos/ganador.

- **Seed:** P2/P3 `20261318` (paso 7): Machamp 165/165 y Dragonite con 3 PS bajo granizo; cae
  Dragonite y gana p1; Showdown aplica también el granizo a Machamp (155/165), el motor lo deja en
  165/165 (`team[0][2].hp: esperado 155 obtenido 165`).

### 5.7 Diferencias conocidas y aceptadas (no son fallos del arnés)

- **PP Ups:** Showdown usa PP máximos (×1,6); el motor, PP base. No se comparan PP; el driver solo
  elige ranuras con PP base del motor disponible (lleva su propio contador por Pokémon/ranura) y, si
  el motor agotaría todas las ranuras, el caso se **trunca** ahí (`casesTruncated`: P0 0, P1 3, P2 4,
  P3 5 en la tanda). Sin estos cortes aparecían `no_valid_choice` (p. ej. un Pokémon de 1 movimiento
  con PP 5 usado 5 veces). `trumpcard` queda fuera de pools por depender del PP restante.
- **Empates de velocidad:** cualquier `prng.shuffle` de Showdown marca el caso como `speed_tie` y se
  omite (P3 8/108 intentos; P0–P2 0). En particular cubre los barajados extra de `Update`/residuales y
  el de handlers de `ModifyDamage` con dos pantallas en el mismo lado.
- **`side.pokemon` reordenado, vista previa, turnos, contadores de estado y clima:** resueltos en
  §2.1–§2.2 y verificados por los resultados (cientos de pasos con cambios, clima, terreno, pantallas,
  trampas, semillas y objetos sin diferencias de snapshot).
- **Float `random()`:** ninguno observado (0 casos `unsupported_float_random`).

## 6. Limitaciones del arnés

- **`--roundtrip` pendiente de M1n-a:** `Battle::Serialize/Restore` no está en `main` (`0594e3c`); el
  flag se acepta, se avisa y no ejecuta el round-trip. Cuando M1n-a integre `CcBattleSave.cpp`, basta
  añadir el round-trip en `runner.cpp` y la fuente a `build_runner.ps1`.
- **`order` de trampas** no se compara (sin getter público en `Battle`).
- **Normalización de debilitados** (estado/etapas/confusión a vacío/0) descrita en §2.2.
- **Pools curados:** lo no modelado queda fuera; por eso P1–P3 fallan solo por los bugs anteriores y no
  por mecánicas como U-turn, Protect, Sueño de movimientos polvo, etc. Al ampliar el motor hay que
  ampliar pools y volver a ejecutar la tanda.
- **P3 a nivel 50** (no 5–100) y con `teamSizes [2,6]`; P0 1v1; el spec sugiere niveles variados en
  P3, pendiente de ampliar si interesa.
- **Corte por PP** conservador: el contador del driver descuenta al elegir, aunque el motor no
  descuente PP si el Pokémon duerme/se paraliza/retrocede; puede truncar algún caso antes de lo
  estrictamente necesario (siempre de forma válida).
- **Sin `check_all.ps1`:** mientras queden bugs de motor conocidos, `random_battles` sale con código 1
  y un `check_all` que lo incluya fallaría; se añadirá cuando P0/P1 estén limpios (o con un modo
  informativo).
- **Rendimiento:** el runner tarda ~0,5 s fijo (carga de datos) + ~0,03 s/caso; Showdown en Node es el
  coste dominante (~2–10 s por 100 casos según perfil). 1.000 casos por perfil es viable en menos de
  2–3 min (no ejecutado en esta tanda).

## 7. As-built

- **Ficheros:**
  - `game/tools/parity/random_battles.cjs` — generador determinista (splitmix32), pools P0–P3 con
    validación, override de `b.prng.random`, detección de `shuffle`, elecciones válidas con PP base del
    motor, snapshot canónico Showdown, orquestación del runner, informes y ficheros de fallos.
  - `game/tools/parity/runner.cpp` — `ParityRng`, snapshots del motor, diff JSON por rutas, fallos
    tipificados, `--roundtrip` avisado, `PARITY_DEBUG_EVENTS`.
  - `game/tools/parity/build_runner.ps1` — compila `bin/CellZeroParityRunner.exe` con `CcJson.cpp`,
    `CcData.cpp`, `CcBattle.cpp` y `runner.cpp` (`/std:c++20 /EHsc /W4 /O2 /MD`).
  - `game/tools/parity/.gitignore` — `.cache/` y `bin/`.
  - `game/CellZero/README.md` — sección breve de uso/perfiles/resultados.
- **Verificación:**
  - `.\game\tools\core_tests\build.ps1` sigue en **89 tests, 4.866 comprobaciones, 0 fallos**.
  - `.\game\tools\parity\build_runner.ps1` compila sin errores.
  - Tanda `--profile all --cases 100 --seed 20261222`: P0 98/100, P1 82/100, P2 79/100, P3 75/100
    (detalle en §4); todos los fallos clasificados en §5.1–§5.6.
  - Reproducción de fallo con `--case 20261228` (P0) verificada y determinista; casos mínimos de
    §5.1, §5.2 y §5.4 ejecutados contra el runner.
  - Prueba dirigida de pivote (Chilly Reception) y de campo (40 casos) ejecutadas.
- **Pendiente / siguientes pasos:**
  1. Arreglar los bugs 1–6 en slices de motor con su escenario en `probe.cjs` + test en `tests.cpp`
     (empezando por el 1, que explica la mayoría de los fallos, y el 3/2 ya conocidos).
  2. Integrar `--roundtrip` cuando M1n-a esté en `main` y añadir `check_all.ps1`.
  3. Reejecutar la tanda (y 1.000 casos por perfil) hasta P0/P1 con 0 fallos; entonces valorar P3 con
     niveles 5–100 y más movimientos/habilidades/objetos modelados.
