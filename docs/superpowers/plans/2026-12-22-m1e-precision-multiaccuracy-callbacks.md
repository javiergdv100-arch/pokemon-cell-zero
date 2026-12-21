# M1e — Precisión/evasión con etapas, multiaccuracy y callbacks de potencia (CellZeroCore)

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Añadir a `CellZeroCore`: (a) etapas de precisión/evasión en la tirada de acierto según `hitStepAccuracy` de Showdown (fórmula combinada, `ignoreEvasion`, Toxic de tipo Veneno y estados con objetivo propio siempre aciertan); (b) movimientos `multiaccuracy` (Population Bomb 10 golpes, Triple Kick 10/20/30 BP, Triple Axel 20/40/60) con precisión por golpe usando la tabla multiplicativa de `hitStepMoveHitLoop`; (c) callbacks de potencia variable con el estado actual: Hex, Infernal Parade, Smelling Salts (+ cura parálisis `onHit`), Wake-Up Slap (+ despierta `onHit`), Facade (+ ignora quemadura), Flail/Reversal, Crush Grip/Wring Out, Gyro Ball, Electro Ball, Acrobatics (sin objetos en v0 → 110), Punishment, Last Respects, Rage Fist (`timesAttacked`).

**Architecture:** Datos: `moves.json` exporta `multiaccuracy` e `ignoreEvasion`; `CcData` gana `MoveData.multiaccuracy/ignoreEvasion` y `BattlePokemon.timesAttacked`. `CcBattle`: helpers `AccuracyAfterStages`, `MultiAccuracyPerHit`, `HpRatioBP`; `EffectiveBasePower` recibe `hitNumber` y `faintedAllies`; el bucle de golpes de `ResolveAction` comprueba precisión por golpe (multiaccuracy), calcula la potencia por golpe, incrementa `def.timesAttacked` y aplica los `onHit` de Wake-Up Slap/Smelling Salts; `CalcDamage` ignora la quemadura en Facade.

**Spec:** `docs/superpowers/specs/2026-12-21-motor-combate-design.md` (§6.3, §8, §7 M1)

## Global Constraints

- Rama `feat/m1e-precision-callbacks` (worktree `.worktrees/m1e-precision-callbacks`); `main` en `d6cedf2`.
- C++20 puro; RNG inyectable; oráculo Showdown 0.11.11 con sonda `probe.cjs`.
- Reglas Showdown verificadas en fuente y sonda:
  - `hitStepAccuracy`: `boost = clamp(precisión,−6,6) − clamp(evasión,−6,6)` y clamp −6..6; `accuracy = trunc(acc × (3+boost)/3)` si boost>0 o `trunc(acc × 3/(3−boost))` si boost<0; con `ignoreEvasion` no se resta la evasión. Luego `random(100) < accuracy` (si numérica). Toxic de tipo Veneno (gen 9) y movimientos de estado con objetivo propio → `accuracy = true` (sin tirada).
  - `hitStepMoveHitLoop` (multiaccuracy, golpes 2+): tabla `[1, 4/3, 5/3, 2, 7/3, 8/3, 3]`; boost de precisión multiplica/divide, boost de evasión divide/multiplica; sin truncar; `random(100) < accuracy`; si falla se corta el movimiento.
  - Orden por golpe: (precisión si golpe 2+) → crítico → daño → `timesAttacked++` → `onHit` → self → secundarios.
  - `timesAttacked` (Rage Fist) sube una vez por golpe acertado y no se reinicia al cambiar en Showdown 0.11.11.
  - `onHit` Wake-Up Slap (despierta) y Smelling Salts (cura parálisis) tras el daño y antes de los secundarios.
  - Fórmulas de potencia: `flail/reversal` ratio `max(floor(PS×48/maxPS),1)` (<2→200, <5→150, <10→100, <17→80, <33→40, si no 20); `crushgrip/wringout` y `hardpress` = `HpRatioBP` con base 120/100; `gyroball` `floor(25×Vel rival/Vel usuario)+1` tope 150; `electroball` `floor(Vel usuario/Vel rival)` → 40/60/80/120/150 (vel rival 0 → 40); `acrobatics` ×2 sin objeto (v0 sin objetos: 110); `punishment` `60+20×etapas positivas rival` tope 200; `lastrespects` `50+50×aliados debilitados`; `ragefist` `min(350, 50+50×timesAttacked)`; `hex/infernalparade` ×2 con estado; `smellingsalts` ×2 si par; `wakeupslap` ×2 si slp; `facade` ×2 si estado ≠ slp y sin reducción de quemadura.
- Sonda (dorados): `acc_sand_attack_hit/miss` (Tackle 75; 213/235), `evasion_double_team_hit/miss` (74→150/75→175), `ignore_evasion_sacred_sword` (raw 99→157), `toxic_poison_user` (0 tiradas→145 tox), `toxic_normal_user` (1 tirada→145 tox), `triple_kick_full` (167), `triple_kick_miss2` (223), `triple_axel_evasion` (raw 66 y 67 → 2 golpes, Mew 149), `population_bomb_10` (125), `population_bomb_miss3` (213), `hex_plain` (130) / `hex_burn` (145→89), `infernal_parade_plain` (132) / `infernal_parade_burn` (145→92), `smelling_salts_para` (154→60, sin estado), `wake_up_slap_sleep` (235→87, despierta), `facade_plain` (132) / `facade_burn` (90), `flail_low_hp` (181), `reversal_low_hp` (127), `crush_grip_bp` (134), `wring_out_bp` (151), `gyro_ball_basic` (149), `gyro_ball_cap` (dos Agility → 150 BP → 113), `electro_ball_fast` (207), `electro_ball_slow` (164), `acrobatics_plain` (176), `punishment` (93), `last_respects` (100 BP→130), `rage_fist_base` (134), `rage_fist_hits` (150 BP→51).
- Fuera de M1e (documentar en README): callbacks con estado de turno/multi-turno (Bolt Beak, Fishious Rend, Payback, Avalanche, Revenge, Stomping Tantrum, Temper Flare, Assurance, Fury Cutter, Rollout, Ice Ball, Echoed Voice, Round, Pursuit, Beat Up, felicidad Return/Frustration/PikaPapow/VeeveeVolley), Weather Ball/Terrain Pulse/Rising Voltage/Terablast-Stellar, otros `onHit`/`onTry`, `volatileStatus` no soportados, habilidades/objetos/clima/trampas/dobles/Mega-Tera-Z-Dinamax.
- Revisión fresca final + arreglos Important con test; merge + push al terminar.

## Review Focus

- Orden de tiradas: precisión (golpe 1 con fórmula combinada; golpes 2+ con boostTable) → crítico → daño; multiaccuracy corta al fallar sin Faint prematuro.
- Toxic de tipo Veneno / autoestados sin tirada; `ignoreEvasion` sólo afecta a evasión.
- `onHit` de Smelling Salts/Wake-Up Slap después del daño y antes de secundarios; el objetivo curado/despierto actúa ese mismo turno si le toca.
- `timesAttacked` una vez por golpe; Rage Fist/Lash Respects/Punishment topes y mínimos.
- Acrobatics sin sistema de objetos (siempre 110 en v0) documentado.
- `EffectiveBasePower` por golpe (Triple Kick/Axel) y `bp <= 0` sigue fallando `nobp` tras la precisión.

---

### Task 1: Datos — `multiaccuracy` e `ignoreEvasion`, checks y regeneración
### Task 2: Sonda — escenarios M1e en `probe.cjs` y dorados
### Task 3: Motor — tests primero (rojo) → implementación → verde
### Task 4: README + revisión + merge/push

---

## As-built

- **Datos:** `build_data.mjs` exporta `multiaccuracy` (populationbomb, triplekick, tripleaxel),
  `ignoreEvasion` e `ignoreDefensive` (chipaway, darkestlariat, nihillight, sacredsword);
  `check_data.mjs` lo valida y regenera `Data/`. `CcData`: `MoveData.multiaccuracy/ignoreEvasion/
  ignoreDefensive`; `BattlePokemon.timesAttacked` (se inicializa a 0 en `InitBattlePokemon`, no se
  reinicia al cambiar).
- **Motor:** `AccuracyAfterStages` + `MultiAccuracyPerHit`; precisión común con `ignoreEvasion`,
  Toxic de Veneno y autoestados sin tirada; bucle de golpes con precisión por golpe (golpes 2+),
  `EffectiveBasePower(..., hitNumber, faintedAllies)` dentro del bucle, `def.timesAttacked++` por
  golpe (también en el camino de daño fijo) y `onHit` de Wake-Up Slap/Smelling Salts; `CalcDamage`
  ignora la quemadura en Facade y las etapas de Def/SpD con `ignoreDefensive`; callbacks nuevos en
  `EffectiveBasePower`.
- **Pruebas:** 55 tests, 539 comprobaciones, 0 fallos (rojo previo: 46 fallos). Test
  `unsupported_zero_bp_moves` pasa a usar Beat Up (Gyro Ball ya está soportado); el escenario
  `gyro_ball_cap` se ajustó a dos Agility (Mew +4 Vel = 360 → 181 BP → tope 150 → Mew 113).
- **Revisión final (1 Important + 3 Minor):**
  - Important: `timesAttacked` no subía con daño fijo (Seismic Toss/Night Shade/Dragon Rage/Sonic
    Boom). Corregido con sonda `seismic_toss_rage_fist` (Mew 93) y test; se añaden además
    `rage_fist_cap` (8 golpes → tope 350 → Mew 0), persistencia de `timesAttacked` al cambiar (test
    de motor, Showdown 0.11.11 no lo reinicia), `punishment_cap` (200 BP con 8 etapas → Mew 93 por
    la Def +2), `smelling_salts_plain` (111) y `wake_up_slap_plain` (127), y casos de velocidad 0
    en Gyro Ball (1 BP → Mew 174) y Electro Ball (40 BP → Snorlax 220).
  - Minor: `ignoreDefensive` implementado (mismos 4 movimientos; sonda
    `ignore_defensive_sacred_sword` → Mew 157) y documentado; sin evento `StatusCured` todavía
    (diferido, documentado en README); `ScriptedRng` cuenta overdraws (`Overdraws()`; `Empty()` exige
    cola vacía y 0 overdraws), lo que destapó que `status_immunities` tenía la cola cortada (faltaba
    la tirada de daño de Scratch; corregido a `{0,0,23,15,0}`).
- **Pendiente/fuera:** callbacks de estado de turno/multi-turno, felicidad, terreno/clima,
  `onHit`/`onTry` no listados, evento `StatusCured`, `volatileStatus` no soportados,
  habilidades/objetos/clima/trampas, Mega/Tera/Z/Dinamax, dobles y envoltorio Unreal.
