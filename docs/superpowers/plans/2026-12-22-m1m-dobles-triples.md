# M1m — Dobles y triples (CellZeroCore)

**Goal:** Implementar en `CellZeroCore` (C++20 puro) los formatos de **2 y 3 activos por bando** fieles a Showdown
0.11.11 (`gen9doublescustomgame` como oráculo de dobles; `gen6triplescustomgame` para apuntado/posición/Shift de
triples + mecánicas Gen 9 en el motor), manteniendo intactos los 109 tests singles previos: refactor multi-ranura con
índices de equipo estables, objetivos/adyacencia, redirección, spread ×0.75, cola con prioridad/velocidad/shuffle y
re-sort dinámico, reemplazos por ranura, triples con Shift/auto-centro y lote A de habilidades/movimientos/objetos de
dobles, más 42 sondas `m1m_*` y tests C++ con dorados.

**Spec:** `docs/superpowers/specs/2026-12-22-m1m-dobles-triples.md` (reglas verificadas y tablas §2–§4).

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
