# M1m — Dobles y triples (CellZeroCore)

**Goal:** Implementar en `CellZeroCore` (C++20 puro) los formatos de **2 y 3 activos por bando** fieles a Showdown
0.11.11 (`gen9doublescustomgame` como oráculo de dobles; `gen6triplescustomgame` para apuntado/posición/Shift de
triples + mecánicas Gen 9 en el motor), manteniendo intactos los 109 tests singles previos: refactor multi-ranura con
índices de equipo estables, objetivos/adyacencia, redirección, spread ×0.75, cola con prioridad/velocidad/shuffle y
re-sort dinámico, reemplazos por ranura, triples con Shift/auto-centro y lote A de habilidades/movimientos/objetos de
dobles, más 42 sondas `m1m_*` y tests C++ con dorados.

**Spec:** `docs/superpowers/specs/2026-12-22-m1m-dobles-triples.md` (reglas verificadas y tablas §2–§4).

## Fusión con main (`b9b5e38`) — as-built final

- **Alcance de la fusión:** `main` en `b9b5e38` (M1k Mega/Primal/Ultra/Tera/Z/Dynamax, M1l-a Protect/Endure/Feint/
  Substitute con stall, revisión L1 y revisión de objetos; 130 tests / 8.292 comprobaciones / 724 escenarios) integrado
  en `feat/m1m-dobles-triples` (commits previos `dbd3320`, `f506ee9`, `5f7366f`). `docs/` y datos de main se conservan;
  `CcData.h/.cpp` reciben solo `MoveData.dance/smartTarget/tracksTarget` (sin regenerar JSON; `check_data.mjs` OK).
- **Arquitectura elegida (una ruta compartida):** se tomó la arquitectura de main como base y se injertó M1m:
  - `ResolveActionSlot(SlotRef user, SlotRef target, idx, ActiveMove)` es la única resolución single-target (daño y
    estado con toda la lógica M1a–M1l de main); `ResolveAction(side, idx, am)` es un wrapper singles (slot 0) que
    conserva eventos/RNG. Para acciones multiobjetivo, `BeforeMoveChecksMulti` replica las comprobaciones previas de main
    (sueño/congelación/flinch/confusión/parálisis/PP/Choice/Metronome/Magnitude/Terrain Pulse/Raging Bull/eventos Z-Max/
    RunZPower/climas extremos/onTry/stall) y los ejecutores `ExecuteSpreadDamage`/`ExecuteMultiStatus` aplican el daño o
    estado por objetivo.
  - Daño compartido vía `CalcDamageEx`/`DamageContext` (main) extendido con `MultiCalcContext` (spread ×0.75,
    Helping Hand, Battery/Power Spot/Steely Spirit, Plus/Minus, Friend Guard por velocidad de cada poseedor); los
    ejecutores por objetivo usan `ActiveMove` (Z/Max/Tera/Sheer Force/ignoreAbility), escudos/sustituto de M1l-a,
    Tera Stellar y efectos Max/Z tras golpear. `CalcDamage` clásico intacto.
  - `Step()` singles es el de main sin cambios funcionales (mismos eventos/RNG/tiradas); `Step()` despacha a
    `StepMulti()` para dobles/triples. `StepMultiNormal` replica el orden de main: cambios voluntarios 103 →
    gimmicks por ranura 104 Mega/Ultra → 105 Dynamax/G-Max → 106 Tera → movimientos 200 con `BuildActiveMove`, cola
    `SortQueue` (Fisher-Yates en empates), re-sort dinámico Gen 8/9 (`RecomputeAndSortQueue`), pivote multi
    (`pivotQueue`), Shift order 200 y `FinishTurn`. `StepReplacementMulti` incluye Primal Reversion/healreplacement;
    `ApplyEndOfTurn`/`FinishTurn`/`RunUpdate`/helpers de entrada recorren todas las ranuras activas (con residual G-Max,
    Healer, escudos/stall, Dynamax y auto-centro de triples).
  - Estado: `active[2][3]`, `chosen[2][3]`, `pendingGimmick[2][3]`, `pendingMove[2][3]`, `turnMoveResult[2][3]`,
    `replacementDone[2][3]`; `BattlePokemon` conserva los campos M1m (`lastMoveTarget*`, `helpingHandStacks`,
    `ragePowder`, `followMeOrder`/`ragePowderOrder`, `allySwitchCounter/Turns`, `attackedByMask`) y los de main;
    `SwapPositions` intercambia `active` y transfiere `pendingMove`/`turnMoveResult` para que el resultado de turno siga
    al Pokémon. `Event.slot/otherSlot/targetSlot` se rellena explícitamente o por contexto (`SetEmitContext`).
  - APIs de main generalizadas a ranura real (`Can*/GetZMove/GetMaxMove/Set*Choice/BuildActiveMove/RunMegaOrUltra/
    RunPrimalIfAny/StartDynamax/EndDynamax/RunTerastallize/RunZPower/ApplyMaxEffects/ApplyHealReplacement/
    SyncTailwindFlags/...`) con sobrecargas/wrappers singles slot 0; `ChooseMove/ChooseSwitch` legacy limpian/copian
    gimmicks como main. Otras ramas en vuelo pueden usar la API multi-ranura documentada.
  - **Conflictos resueltos:** `CcBattle.cpp/.h` (main + puerto M1m completo), `CcData.h/.cpp` (main + 3 campos M1m),
    `tests.cpp` (main + bloque M1m de 679 líneas insertado antes de `main()`), `probe.cjs` (main + `runScenario` híbrido
    string/opts + helper `m1m` + 42 escenarios), `README.md` (main + sección M1m actualizada), plan M1g2 (main).
- **Verificación final:** `build.ps1` → **144 tests, 8.550 comprobaciones, 0 fallos** (130 main + 14 M1m);
  `check_data.mjs` → OK; `probe.cjs` → **766 escenarios** (724 main + 42 `m1m_*`; 34 dobles + 8 triples), ejecución
  completa con `SD_CACHE` sin errores y `queueLeft` vacío en todos los `m1m_*`.
- **Riesgos/notas:** (1) el merge commit integra `b9b5e38` (el `main` solicitado); durante el trabajo `main` avanzó a
  `3cf4c5a` (merge de `feat/m1l-b-volatiles`), que no forma parte de este merge y requerirá una fusión posterior;
  (2) en dobles/triples el re-sort dinámico Gen 8/9 y los empates de velocidad usan la convención del motor (los probes
  Gen 6 de triples omiten el re-sort; los tests C++ añaden las llamadas extra); (3) `ResolveActionSlot` conserva el
  comportamiento singles de main (incluidos flags/NotFail/eventos), mientras `ExecuteSpreadDamage/MultiStatus` cubren
  Protección/Sustituto/Z-Max/Tera por ranura con cobertura de probe limitada a los 42 escenarios M1m; (4) las
  habilidades/movimientos fuera del lote A y M1l-b+ siguen fuera (listados en README); (5) `moveThisTurnResult` se
  gestiona por ranura con transferencia en `SwapPositions` (equivalente al estado por Pokémon de M1m previo).

## Architecture

- **`Format` (`BattleFormat` alias)** `{Singles=1, Doubles=2, Triples=3}`, `kMaxActive=3`, `SlotRef{side,slot}`.
  `Battle(data, format, team1, team2, rng)`; constructor clásico = Singles. `activePerHalf == (int)format`.
- **Estado por ranura:** `active[2][3]` guarda índices de `team[side]` (nunca se reordena el equipo; `-1` = vacía);
  `chosen[2][3]` (`Choice{None,Move,Switch,Shift}`, con `targetSide/targetSlot` explícitos y flags M1k/M1l reservados);
  `replacementDone[2][3]`. `BattlePokemon` recibe estado por Pokémon (no por ranura): `pendingMoveThisTurn`,
  `moveThisTurnResult`, `lastMoveId/lastMoveTarget*`, `helpingHandStacks`, `followMe/ragePowder(+orden)`,
  `allySwitchCounter/Turns`, `attackedByMask[2]`.
- **Sobrecargas legacy:** `ChooseMove(side,idx)`, `ChooseSwitch(side,teamIdx)`, `Get/Mutable/ActiveIndex(side)` operan
  sobre la ranura 0; el camino singles conserva su secuencia exacta (mismos eventos y consumo RNG). `Step()` despacha
  a `StepMulti()` para dobles/triples; el código de resolución single-target (`ResolveSingleTargetBody`) se comparte
  entre singles y objetivos únicos multi-ranura (antes/después: `BeforeMoveChecks` + `ResolveQueuedMove`).
- **Objetivos y RNG fiel (opción A):** `ValidTargetGeom` (= `validTargetLoc`), `IsValidTargetLoc/IsValidTarget/
  IsValidMoveChoice/IsValidSwitchChoice/IsValidShift`; `GetMoveTargets` (= `getMoveTargets`), `RandomTarget`
  (= `getRandomTarget`, consume `Random(k)` vía `sample` incluso con k=1 en dobles/triples), `ApplyRedirection`
  (Follow Me/Rage Powder prioridad 1; Storm Drain/Lightning Rod prioridad 0; velocidad desc; no redirige spread ni
  `tracksTarget`), `GetTargetForAction` (= `getTarget`, `tracksTarget`/`smartTarget`/objetivo faido→random).
  `BuildMoveTargets` replica `getMoveTargets` (incluido `all/foeSide/allySide/allyTeam/allies/allAdjacent/allAdjacentFoes`
  y `smartTarget` Dragon Darts).
- **Turno multi-ranura (`StepMultiNormal`):** snapshot de elecciones; cambios voluntarios order 103 (velocidad del
  saliente + shuffle por empates) con `Update`/`SwitchInSlot`/`Update`; cola en orden `resolveAction` (bando 0 ranuras
  0..N−1, luego bando 1; `FractionalPriority` Quick Claw/Custap/Lagging; `RandomTarget` si `targetLoc==0`;
  `GetTargetForAction` de `getActionSpeed`); `SortQueue` (= `speedSort` con Fisher-Yates `Random(pos,j)` en grupos
  iguales); beforeTurn y re-sort dinámico Gen 8/9 tras cada acción (`RecomputeAndSortQueue`, con las llamadas de
  objetivo de ruido); `RunQueuedActionsMulti` ejecuta `ResolveQueuedMove` (AfterMove → Dancer → Update → pivot).
  `Shift` comparte cola order 200 con los movimientos; `SwapPositions` intercambia `active` y emite `Swapped`.
- **Resolución:** `ResolveSingleTargetBody` conserva la lógica M1a–M1l (body de daño/estado, ítems/habilidades) con
  `ApplyBoosts/ApplyStatus/HealMon/IndirectDamage/...` por `SlotRef`; `ResolveQueuedMove` resuelve objetivo final y
  despacha a single-target, `ExecuteSpreadDamage` (TryHit/Telepathy/absorciones/tipo/polvo/precisión por objetivo,
  roll phase crit+dmg de todos, aplicación, selfDrops una vez, secondaries por objetivo, DamagingHit, drenaje por
  objetivo, retroceso total, Life Orb/Shell Bell/Throat Spray; Dragon Darts `smartTarget` reparte golpes) o
  `ExecuteMultiStatus` (boosts/estado/volatil/curación por objetivo con precisión por objetivo). `CalcDamageImpl` gana
  `CalcContext` (spread ×0.75 tras `+2`, Helping Hand ×1.5/×2.25, Battery/Power Spot/Steely Spirit, Plus/Minus, Friend
  Guard con velocidad de cada poseedor) manteniendo la API pública `CalcDamage` intacta.
- **Habilidades/movimientos lote A:** Intimidate a `AdjacentFoes` (+ Defiant/Competitive en `ApplyBoosts`; bloqueos
  Clear Amulet/Clear Body/White Smoke/Full Metal Body/Hyper Cutter/Big Pecks/Keen Eye), Sweet Veil/Flower Veil
  (aliados, incluido el poseedor), Telepathy (spread y single-target aliado), Storm Drain/Lightning Rod (redirección +
  inmunidad + SpA), Healer (residual 5/3 antes de quemadura), Hospitality (al entrar), Costar básico, Dancer, After You,
  Instruct, Ally Switch (contador 3/9/27), Helping Hand, Follow Me/Rage Powder (volátiles de turno), Howl, Life Dew,
  Jungle Healing/Lunar Blessing, Heal Pulse, Decorate, Coaching, Aromatherapy/Heal Bell, Make It Rain/Diamond Storm,
  Snipe Shot/Dragon Darts; `MoveData.dance` (flags.dance), `smartTarget`/`tracksTarget` (parseados y por id).
- **Reemplazos (`StepReplacementMulti`):** solo bandos con `NeedsReplacement`; `ChooseReplacement(side,slot,teamIndex)`
  con índice estable; máximo `min(caídos, banca viva)`; orden instaswitch por velocidad del saliente + shuffle;
  entradas sin `newlySwitched`; trampas+habilidades+sembillas por entrante en orden de velocidad del entrante;
  `ApplySwitchInItems`+`RunUpdate`; no incrementa `TurnCount`.
- **Final de turno:** `ApplyEndOfTurn` recorre todos los activos por velocidad (con shuffle de empates en multi) en
  clima, terreno herboso, Shed Skin/Hydration/Healer, Restos/Black Sludge, estados 9/10 (con shuffle), pantallas,
  terreno, Speed Boost, orbes/Sticky Barb, White/Mirror Herb, Micle y duración de Ally Switch; `FinishTurn` limpia
  flags de todos los activos, auto-centro de triples (`CheckAutoCenter`) y emite `TurnEnd`. `RunUpdate`/`ApplyEntryHazards`/
  `ApplyEntryAbility`/`ApplySwitchInItems`/`ApplyAfterMoveItems` también recorren N activos.

## Global Constraints

- C++20 estándar sin headers de UE; RNG inyectable por `IBattleRng` (`ScriptedRng` con `rng.Empty()` en todos los
  bloques nuevos); sin CAP/Custom; `check_data.mjs` OK (no se regeneraron datos; `moves.json` ya traía `flags.dance`).
- No romper los 109 tests previos ni sus firmas/comportamiento singles (verificado).
- `probe.cjs` completo sin errores; escenarios `m1m_*` con `queueLeft` vacío; evitar empates de velocidad en probes para
  no depender de `PRNG.shuffle` en `Update`/`eachEvent` (documentado).
- Índices de equipo estables en C++ (sin reordenar `team[]` como hace Showdown); `switch N` de la sonda es índice
  dinámico de Showdown y se traduce por ranura/equipo en `probe.cjs`/tests.
- Fecha/estado: rama `feat/m1m-dobles-triples`, worktree `.worktrees/m1m-dobles`, base `ae3ab33` (main).

## Review Focus

- **Singles intacto:** mismo orden de eventos/consumo RNG en `Step()` singles y en `ResolveAction` legado; el único
  cambio funcional es Overcoat añadido a inmunidad a polvo (camino single-target) y `Sweet Veil` aliado, documentado.
- **RNG fiel en multi:** `GetTargetForAction` en commit (`resolveAction`), `getActionSpeed`, beforeTurn, re-sort tras
  cada acción y `runMove`; `RandomTarget` consume incluso `Random(1)`; `sample` en `allAdjacent*`/`allies`/`foeSide`
  usa rivales vivos; `ShuffleRange` llama `rng.Random(start,end)` en grupos de igual comparator; `RandomTarget` de
  `smartTarget`/`tracksTarget` y `GetTargetForAction` para objetivo faido rival; `Instruct`/`After You` insertan con
  `order=3` y sobreviven al re-sort.
- **Spread:** `spreadHit` se decide con la lista inicial (`targets.size()>1 && !smartTarget`) aunque luego queden
  menos; `CalcContext.spreadHit` aplica `modify(base+2,0.75)` antes de clima/crítico/etc.; `Telepathy`/Levitate/tipo/
  Gafas/Overcoat filtran antes de precisión (sin tirada para ese objetivo); aliados golpeados por `allAdjacent`;
  Make It Rain/Diamond Storm `self` una vez + secondaries por objetivo; Dragon Darts reparte golpes sin ×0.75 y cae a
  2 golpes al mismo objetivo si no hay segundo objetivo válido; Snipe Shot ignora redirección.
- **Redirección:** prioridad 1 (Follow Me/Rage Powder, gana velocidad) > 0 (Storm Drain/Lightning Rod, también ataque
  aliado); `Rage Powder` no redirige a fuente inmune a polvo; sigue sin redirigir áreas.
- **Habilidades aliadas:** `ApplyBoosts` con Flower Veil (solo Grass, negativas no autoinfligidas, `BoostFailed
  flowerveil`), `Defiant/Competitive` por cada bajada rival (también tras Intimidate en dobles), Friend Guard por
  aliado del defensor con su velocidad en el modificador final, Battery/Power Spot/Steely Spirit/Plus-Minus en
  `BasePower`/`SpA` del atacante, Healer residual 5/3 antes de quemadura, Sweet Veil bloquea sueño a aliados,
  Hospitality cura `maxHp/4` (`floor`) al entrar.
- **Reemplazos/triples:** `SideReady` exige `min(caídos, banca)` elecciones válidas y únicas; el `Step()` de reemplazo
  no toca `TurnCount` ni gasta tiradas de precisión/daño; ranura no cubierta queda faida y no pide más; auto-centro
  solo si ambos bandos tienen 1 vivo y no son adyacentes (extremos 0/0 o 2/2 → ambos a ranura 1).
- **Riesgos conocidos:** (1) los dorados de triples vienen de `gen6triplescustomgame` (sin re-sort dinámico Gen 8/9):
  los tests C++ Gen 9 usan 2 llamadas `random(3)` extra de objetivo y `raw 15` vale como no-crítico en `Random(24)` y
  `Random(16)`; (2) empates de velocidad en `eachEvent`/`priorityEvent`/`fieldEvent` fuera de cola/reemplazo/residual
  no se barajan exactamente como Showdown (los probes evitan empates); (3) reemplazo fuera de `Step()` del turno
  (contrato CellZero existente) y auto-centro emite `Swapped` en vez de `-center`; (4) Showdown no reordena `team[]` en
  C++ por diseño; (5) `Costar` solo copia boosts; resto de lote B/C fuera y listado abajo.

## As-built

- **Hecho:**
  - Refactor multi-ranura (`Format`, `SlotRef`, `active[2][3]`, `Choice` por ranura, API y validadores, `Event` con
    `slot/otherSlot/targetSlot`, `Swapped`/`Activated`, helpers `SlotRef`) y adaptación de todo el estado/handlers
    existentes a `SlotRef`; singles 109 tests verdes sin cambios.
  - Dobles completo del lote A: objetivos/adyacencia, redirección, spread ×0.75, resolución multiobjetivo daño y
    estado, helpers multi-objetivo, orden de cola/prioridades/shuffle/re-sort, cambios voluntarios, pivote Chilly
    Reception multi-ranura (cola guardada `pivotQueue`), reemplazos por ranura (1/2 caídos, banca parcial, orden),
    residual/Update sobre N activos, healer/sweet veil/flower veil/telepathy/friend guard/battery/power spot/plus-minus/
    storm drain/lightning rod/intimidate+defiant/competitive/hospitality/dancer/helping hand/follow me/rage powder/
    after you/instruct/ally switch/howl/life dew/heal pulse/decorate/coaching/make it rain/diamond storm/dragon darts/
    snipe shot/jungle healing/lunar blessing/aromatherapy/heal bell/steely spirit aliado/clear body y bloqueos de
    bajada; gemas/resist berries/objetos de reacción por objetivo en spread; Overcoat contra polvo.
  - Triples: validación Gen 6 de adyacencia/`any`, `GetMoveTargets` de áreas de centro/extremos, Shift con cola order
    200 y `Swapped`, auto-centro al final del turno, pruebas de Intimidate por adyacencia y Heal Pulse `any` lejano.
  - Datos: `MoveData.dance/smartTarget/tracksTarget` parseados (`flags.dance` ya estaba en `moves.json`;
    smartTarget/tracksTarget por id porque los JSON no los exportan); `check_data.mjs` OK sin regenerar.
  - Tests: **123 tests, 6.312 comprobaciones, 0 fallos** (109 previos + 14 M1m: `doubles_surf_spread`,
    `doubles_eq_spread`, `doubles_dgleam_makeitrain`, `doubles_redirection`, `doubles_abilities_lote_a`,
    `doubles_support_moves`, `doubles_support_moves_reuse`, `doubles_retarget_and_replace`,
    `triples_spread_and_shift`, `target_tables_and_random_target`, `doubles_more_goldens`,
    `triples_center_dgleam_and_autocenter`, `doubles_partial_replacement`, `m1m_api_validation_and_switch_order`).
  - Sonda: **676 escenarios** en `probe.cjs` (42 `m1m_*`: 34 dobles + 8 triples; spread, redirección, habilidades,
    soporte, retarget, reemplazos, Intimidate triples, Shift, Heal Pulse `any`, etc.), ejecución completa sin errores,
    todos los `m1m_*` con `queueLeft` vacío y sin overdraw de cola; `runScenario`
    admite `opts.formatid`, `turn.hp` (legado y multi), `p1slots/p2slots/requestState/logFull`.
  - Docs: sección M1m en `game/CellZero/README.md` y este plan.
- **Pendiente / fuera de M1m (documentado en README):** probes de auto-centro en Showdown gen6 (cubierto en C++),
  probe de empate de velocidad con shuffle Gen 9 (cubierto `ShuffleRange` en cola/reemplazo/residual pero no en
  `eachEvent` general), `Explosion/Self-Destruct/Misty Explosion`, `Wide Guard/Quick Guard/Mat Block/Crafty Shield`,
  `Acupressure`, `Floral Healing`, `Dragon Cheer`, volatiles de control (Taunt/Encore/Disable/Torment/Heal Block/
  Aroma Veil), `Sky Drop`, `Roar/Whirlwind/Dragon Tail`, autoconmutación U-turn/Volt Switch/Flip Turn/Baton Pass/
  Parting Shot/Revival Blessing, Mega/Tera/Z/Dinamax (flags reservadas), freeforall/multi/rotación, `Supreme Overlord`/
  `Flower Gift`, `Costar` completo, lote B/C restante; `healBlock`, cambios de forma, `Eject Button/Red Card`, etc.
- **Rulings:** (1) se conserva el camino singles de `Step()`/`ResolveAction` (mismos eventos/RNG) en vez de forzar un
  único bucle para singles y multi, compartiendo estado/helpers/resolución single-target; coste: dos rutas de Step.
  (2) `smartTarget`/`tracksTarget` se reconocen por id en el motor sin regenerar `moves.json` (evita depender de la
  caché PokeAPI); coste: dos ids hardcodeados. (3) En triples el motor Gen 9 hace re-sort dinámico (llamadas extra de
  `getRandomTarget`) aunque el oráculo Gen 6 no; las sondas Gen 6 se usan para HP/posición/orden y los tests C++ añaden
  las llamadas extra. (4) `Costar` implementado como copia directa de boosts (lote B no exigido); documentado como
  parcial. (5) auto-centro/Shift/Ally Switch emiten `EventType::Swapped` (texto motivo) en vez de logs `-center`/`-swap`.

## As-built — segunda fusión (main `4887011`)

- **Merge:** `git merge main` en `feat/m1m-dobles-triples`; se conserva M1m y se integran M1l-b (`3cf4c5a`), revisión
  M1l-a/be5ea74 (`be5ea74`), serialización M1n-a (`06361e3`) y M1l-d (`4887011`).
- **Resolución:** `CcBattle.h` con `DamageContext.multi` + `hitSubstitute`, `EventType::Item`, API legacy y por ranura
  de M1l-b, `RecordFoeDamage/AddStockpile/RemoveStockpile/EatFlingBerry` por `SlotRef`, `partyOrder`, `pivotSlot`
  y declaraciones de serialización; `CcBattle.cpp` con `ResolveActionSlot` regenerado desde el `ResolveAction` actual de
  main (+ Encore/objetivos/selfdestruct/Telepathy/M1m) y eventos con `slot/otherSlot` (se corrigieron dos sombreados
  de `slot` en Encore/Disable que corrompían `turnMoveResult`/`otherSlot` en la ranura 1), `BeforeMoveChecksMulti`
  con BeforeMove de M1l-b (Disable/Taunt/Imprison/Destiny Bond/Encore) y limpieza de `pendingGimmick` por ranura en
  `StepMulti`/cambios; `probe.cjs` con 868 escenarios de main + 42 `m1m_*`; `CcBattleSerialization.cpp` adaptado.
- **Multi-ranura M1l-b/M1l-d/be5ea74:** Leech Seed guarda lado/ranura de origen (`leechSeedSourceSide/Slot`); Curse,
  trampas parciales, Taunt/Encore/Disable/Torment/Imprison/Yawn/Perish Song/Destiny Bond por ranura; `RecordFoeDamage`
  y `lastFoeAttackerSide/Slot` por ranura (Counter/Mirror Coat/Metal Burst/Comeuppance se redirigen al último atacante
  real); spread Explosion con `selfdestruct always` (el usuario cae antes de precisión y el daño resuelve a todos los
  adyacentes, aliado incluido) y Destiny Bond contra daño spread; Beat Up con `partyOrder`; `lastTurnMoveSucceeded` por
  ranura; `hitSubstitute`/`applySubMoveEffects`/`shieldContact`/`subHits`/Intimidate y Supersweet Syrup contra sustituto
  por rival adyacente.
- **Serialización M1n-a multi-ranura:** bloque opcional `multi` solo fuera de singles (`activePerHalf`, filas por ranura
  de `active/chosen/pendingGimmick/pendingMove/turnMoveResult/replacementDone`, `partyOrder`, `pivotSlot`,
  `actionSelfSwitchSide/Slot`, `queue`/`pivotQueue` con `ActiveMove` y `effectOrderCounter`); campos opcionales M1m/M1l-d
  por Pokémon (objetivo del último movimiento, Helping Hand, Rage Powder/Follow Me, Ally Switch, `attackedByMask`,
  `lastFoeAttacker*`, origen de Leech Seed, Stockpile/deudas, Counter/Mirror Coat, `lastDamagedBy*`, `flingPending`);
  esquema singles v1 intacto y `Restore` legacy rellena defaults.
- **Pruebas/verificación:** **186 tests, 11.064 comprobaciones, 0 fallos** (167 main + 19 M1m, incluidos
  `m1m_doubles_m1lb_volatiles_by_slot`, `m1m_doubles_m1ld_counter_and_spread_destinybond`,
  `m1m_doubles_be5ea74_intimidate_sub_and_subhits`, `m1m_doubles_serialization_roundtrip` (pivote a mitad de turno con
  `pivotQueue`, Mega/Tera pendiente y volátiles) y `m1m_triples_serialization_roundtrip`); `check_data.mjs` OK;
  `probe.cjs` 910 escenarios (868 main + 42 `m1m_*`), ejecución completa OK, `queueLeft` vacío en todos;
  `build_runner.ps1` + `random_battles.cjs --profile p0 --cases 10 --seed 20261222 --roundtrip` OK (10/10, 94
  comprobaciones Serialize/Restore).
- **Riesgos/decisiones:** el bloque `multi` no aparece en singles para no romper `save_snapshot_schema`; los campos
  nuevos de Pokémon son opcionales con defaults; los eventos de M1l-b/M1l-d/M1m son trazas del motor (no protocolo
  literal); el orden de `Faint` del usuario de Explosion respecto al daño es la convención del motor M1l-d; G-Max
  “a todos” sigue en individuales; los empates de handlers fuera de cola/reemplazo/residual y el resto del listado
  “Pendiente/fuera de M1m” del README siguen fuera.

## As-built - tercera fusión (main `3aae7f3`)

- **Merge:** `git merge main` en `feat/m1m-dobles-triples`; se conserva M1m y se integran M1l-c (`3aae7f3`/`1e26e93`),
  revisión M1k (`1e26e93`), M1l-e (`57031ed`), M1l-f (`74e8a2d`) y revisiones M1l-b/M1l-d (`cbf05ce`).
- **Resolución:** `CcBattle.h` con arrays multi-ranura para estado M1l-c/M1l-e/M1l-f (`wishSlot`,
  `healingWishSlot`, `lunarDanceSlot`, `pendingMoveIdx`, `slotConditionOrder[2][3]`), campos por lado/globales de
  main y API legacy + `IsValidSwitchChoiceSlot`/`IsValidChoiceSlot`; `CcBattle.cpp` con `ResolveActionSlot`
  regenerado desde `ResolveAction` actual (+ M1l-c/e/f y overrides), `StepMultiNormal`/`RunQueuedActionsMulti` con
  `priorityCharge` 107, `pendingMove`/`pendingMoveIdx` por ranura, `queueWillAct`, pivotes multi con
  `pivotKind`/`pivotMoveId` (incluido Revival Blessing) y `ResolveForceSwitches`/`DragInSlot`; `StepReplacementMulti`
  con `ApplyEntrySlotCondition` antes de trampas/Primal/habilidad/semilla y `activeTurns=1`; `ApplyEndOfTurn` con Wish
  por ranura (orden 4), Octolock (orden 14), Fairy Lock, `BaseMaxHp`/`EffAbility`/`NoteFaint`; `FinishTurn` con
  `faintedThisTurn`/`faintedLastTurn`, `statsLoweredThisTurn`, limpiezas M1l-e; `ExecuteSpreadDamage` con Mat Block
  (NOT_FAIL) y `NoteFaint`/`EffAbility` en caminos multi; `BuildMultiCalcContext` con `EffAbility`/aliados vivos.
  `CcBattleSerialization.cpp` regenerado desde main con bloque opcional `multi` (filas por ranura para
  `pendingMove`/`pendingMoveIdx`/`slotConditions` con Wish/Healing Wish/Lunar Dance/orden y `partyOrder`) y campos
  nuevos de `MoveData`/`pokemon`/raíz; esquema singles v1 de main (32 claves raíz, sin `multi`) intacto.
- **README/probe:** `README.md` reconstruido desde main + sección M1m actualizada (233 tests, 12.949 comprobaciones,
  1.143 escenarios y lista precisa de pendiente/fuera multi); `probe.cjs` resuelto con `runScenario` híbrido
  (string de formato u `opts.formatid`, `turn.hp` legado y por ranura, `prep`/`bench`/`showpp`) + 1.101 escenarios de
  main + 42 `m1m_*` = 1.143.
- **Multi-ranura M1l-c/M1l-e/M1l-f:** Wish/Healing Wish/Lunar Dance por ranura y `slotConditionOrder` por ranura
  (`healreplacement` de lado añadido al orden de todas las ranuras); Rest/Sleep Talk/Snore/Dream Eater/Pain
  Split/Belly Drum/Clear Smog/Heal Bell/Aromatherapy por `ResolveActionSlot`; pivotes/Revival/Focus
  Punch/Chilly/Sucker/Upper/Mat Block/phazing por ranura; trapping/Octolock/No Retreat/Fairy Lock/Gastro Acid con
  `EffAbility` en toda la ruta multi (incluidos helpers de entrada/residual/daño/estado) y overrides de stats por
  `CalcDamageImpl`/`CalcDamageEx`; `faintedThisTurn`/`faintedLastTurn`/`sideFaintedLastTurn` con `NoteFaint` también
  en caminos multi; `activeMoveActions` incrementado en `BeforeMoveChecksMulti`.
- **Pruebas/verificación:** **233 tests, 12.949 comprobaciones, 0 fallos** (211 main + 22 M1m, añadidos
  `m1m_doubles_m1le_priority_pending_matblock_phazing`, `m1m_doubles_m1lc_wish_sleep_and_sleeptalk` y
  `m1m_doubles_m1lf_slots_and_roundtrip` con roundtrip y corruptos multi); `check_data.mjs` OK; `probe.cjs`
  **1.143 escenarios** (1.101 main + 42 `m1m_*`), 0 errores, los 42 `m1m_*` con `queueLeft` vacío (los 6 no vacíos:
  4 previos de main + `m1lf_octolock_ghost`/`m1lf_spectralthief_immune`); `build_runner.ps1` y
  `random_battles.cjs --profile p0 --cases 10 --seed 20261222 --roundtrip` OK (10/10, 94 comprobaciones).
- **Riesgos/decisiones:** el bloque `multi` no aparece en singles; `ExecuteSpreadDamage`/`ExecuteMultiStatus`
  mantienen su alcance M1m (sí heredan `EffAbility`, Mat Block en daño spread, `NoteFaint` y overrides compartidos;
  no todos los hooks M1l-c/e/f se aplican a movimientos spread/multi-estado, y `stats[StatHp]` sigue en algunas
  curas/retrocesos spread); `Sleep Talk` llama movimientos por `ResolveActionSlot` (un objetivo); `healreplacement`
  se propaga a todas las ranuras del lado; los eventos son trazas del motor; los empates fuera de cola/reemplazo/
  residual y el listado "Pendiente/fuera" del README siguen fuera.
