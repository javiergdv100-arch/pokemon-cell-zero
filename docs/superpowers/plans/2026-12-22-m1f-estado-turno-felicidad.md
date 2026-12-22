# M1f — Estado de turno, felicidad, Trump Card y `StatusCured` (CellZeroCore)

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Añadir a `CellZeroCore`: (a) estado de turno fiel a Showdown (`newlySwitched`, `willMove`, `hurtThisTurn`, `hitByFoeThisTurn`, `lastTurnMoveFailed`/`moveThisTurnResult`); (b) callbacks Bolt Beak, Fishious Rend, Payback, Avalanche, Revenge, Assurance, Stomping Tantrum y Temper Flare; (c) felicidad (`happiness`, Return/Frustration/PikaPapow/VeeveeVolley) y Trump Card por PP restante; (d) evento `StatusCured` para despertares, descongelaciones y curaciones de Smelling Salts/Wake-Up Slap.

**Architecture:** `BattlePokemon` gana `newlySwitched`, `hurtThisTurn`, `hitByFoeThisTurn`, `lastTurnMoveFailed`, `happiness` (255 por defecto, no se toca en `InitBattlePokemon`). `Battle` gana `pendingMove[2]` (willMove) y `turnMoveResult[2]` (0 sin definir / 1 éxito / 2 fallo). `EffectiveBasePower` recibe un `MoveContext` (`hitNumber`, `faintedAllies`, `movePp`, `targetNewlySwitched`, `targetWillMove`). `EventType` gana `StatusCured`.

**Spec:** `docs/superpowers/specs/2026-12-21-motor-combate-design.md` (§6.3, §8, §7 M1)

## Global Constraints

- Rama `feat/m1f-turn-state` (worktree `.worktrees/m1f-turn-state`); `main` en `72a8452`.
- C++20 puro; RNG inyectable; oráculo Showdown 0.11.11 con sonda `probe.cjs`.
- Reglas Showdown verificadas en fuente y sonda:
  - `newlySwitched`: true al entrar al campo (cambio voluntario o reemplazo), false en los iniciales de la batalla (sonda `payback_t1` dobla en turno 1 si el objetivo ya movió), false al final del turno; `clearVolatile` al entrar limpia `hurtThisTurn`, `attackedBy`, `moveLastTurnResult` y pone `newlySwitched = true`; `timesAttacked` NO se reinicia.
  - `willMove(target)`: el objetivo sigue teniendo una acción de movimiento pendiente en la cola (si ya actuó, aunque fallara por sueño/parálisis/flinch, no).
  - `Bolt Beak`/`Fishious Rend`: ×2 si `target.newlySwitched || willMove(target)`. `Payback`: ×2 si NO se cumple ninguna.
  - `Avalanche`/`Revenge`: ×2 si el usuario recibió daño > 0 del objetivo este turno (`attackedBy`, `gotAttacked`; solo ataques de movimiento, no autogolpe). `Assurance`: ×2 si el objetivo ya recibió daño este turno (`hurtThisTurn`; también autogolpe de confusión y retroceso, como `battle.damage()`).
  - `Stomping Tantrum`/`Temper Flare`: ×2 si `moveLastTurnResult === false` (movimiento del turno anterior fallido: fallo antes de moverse, precisión, inmunidad de tipo, estado inmunitario, fallo de efecto…; sondas con fallo, inmunidad, estado fallido, flinch y éxito).
  - `Return`/`PikaPapow`/`VeeveeVolley`: `max(1, floor(happiness×10/25))`; `Frustration`: `max(1, floor((255−happiness)×10/25))`; felicidad por defecto 255.
  - `Trump Card`: PP restante en la ranura tras descontar el uso: 0→200, 1→80, 2→60, 3→50, resto→40.
  - `StatusCured`: evento al despertar (contador), descongelarse antes de moverse (natural/defrost), descongelar al objetivo (Fuego/`thawsTarget`), Smelling Salts (parálisis) y Wake-Up Slap (sueño).
- Sonda (dorados): `payback_t1/t2` (Mew 93), `payback_vs_switch` (Blastoise 133), `bolt_beak_first` (145), `bolt_beak_after_target_acted` (140), `bolt_beak_vs_switch` (26), `fishious_rend_first` (145), `avalanche_plain/hit` (150 / 125), `revenge_plain/hit` (163 / 150), `assurance_plain` (125), `assurance_confusion` (59), `stomping_tantrum_after_miss` (155), `_after_hit` (173), `_after_flinch` (155), `_after_status_fail` (Registeel 75), `_after_immune` (Sandshrew 60), `temper_flare_after_miss` (155), `return_default` (180), `return_happiness0` (234), `frustration_default` (234), `frustration_happiness0` (180), `pikapapow_default` (199), `veeveevolley_zero` (234), `trump_card` (220/202/180/152/82).
- Fuera de M1f (documentar en README): callbacks multi-turno/campo (Fury Cutter, Rollout, Ice Ball, Echoed Voice, Spit Up, Pursuit, Beat Up, Round), Weather Ball/Terrain Pulse/Rising Voltage/Terablast Estelar, 22 movimientos con `basePower: 0` sin soporte, otros `onHit`/`onTry`, `volatileStatus` no soportados, habilidades/objetos/clima/trampas/dobles/Mega-Tera-Z-Dinamax.
- Revisión fresca final + arreglos Important con test; merge + push al terminar.

## Review Focus

- Orden y consumo de tiradas en los callbacks nuevos; `nobp` sigue fallando tras la precisión.
- Semántica exacta de `newlySwitched` (iniciales falsos, cambio/reemplazo verdadero, reset a fin de turno), `willMove` (pendiente real; acción fallida ya consumida), `hurtThisTurn`/`hitByFoeThisTurn` (dano de movimiento vs autogolpe/retroceso/residual), `moveLastTurnResult` (éxito/fallo tras cada tipo de fallo; reset al cambiar).
- `StatusCured` en los cinco caminos; no duplicar eventos.
- Felicidad no se reinicia en `InitBattlePokemon`; Trump Card usa el PP tras descontar el uso.

---

### Task 1: Sonda — escenarios M1f en `probe.cjs` y dorados
### Task 2: Motor — tests primero (rojo) → implementación → verde
### Task 3: README + plan as-built + revisión + merge/push

---

## As-built

- **Sonda:** 33 escenarios nuevos M1f en `probe.cjs` (26 iniciales + 7 de la revisión: payback/bolt
  beak tras reemplazo, Stomping Tantrum tras Splash/estado con éxito/Protect, Toxic Thread fallido y
  autodescongelación con defrost). Aprendizajes: los iniciales y los reemplazos no son
  `newlySwitched`; el fallo de estado (Toxic a Registeel) y la inmunidad de tipo (TW a Sandshrew)
  cuentan como movimiento fallido para Stomping Tantrum; Splash/Protect no; Fake Out aplica flinch
  por secundario (tirada 100); Toxic Thread fallido cuenta como fallido pese a bajar Velocidad.
- **Motor:** `BattlePokemon` con los 5 campos nuevos; `Battle::pendingMove/turnMoveResult`;
  `MoveContext` en `EffectiveBasePower`; `turnMoveResult[side]=2` al intentar moverse y `=1` al
  acertar/obrar efecto (curación/daño fijo incluidos); limpieza de fin de turno con
  `lastTurnMoveFailed = (result==2)`; `SwitchIn` resetea estado de turno y pone `newlySwitched=true`
  (sin tocar `timesAttacked`); el reemplazo lo limpia acto seguido; estados sin efectos modelados
  cuentan como éxito sin efecto; estado primario fallido invalida el éxito; `StatusCured` emitido en
  despertar, descongelación natural/defrost, descongelación al objetivo, Smelling Salts y Wake-Up
  Slap.
- **Pruebas:** 61 tests, 664 comprobaciones, 0 fallos (rojo inicial: 36 fallos). Tests:
  `turn_callbacks_target`, `callbacks_damaged_this_turn`, `callbacks_last_turn_failed`,
  `replacement_clears_newly_switched`, `happiness_and_trump_card`, `status_cured_events`.
- **Revisión final (2 Important + 3 Minor):**
  - Important 1: el reemplazo quedaba `newlySwitched` todo el turno siguiente; Showdown lo limpia en
    el `endTurn` de ese reemplazo. Corregido en la rama de reemplazo de `Step()`; sondas
    `payback_after_replacement` (113) y `bolt_beak_vs_replacement_after_acts` (84) + test
    `replacement_clears_newly_switched`.
  - Important 2: estados sin efecto (Splash) y no modelados (Protect…) contaban como fallidos y
    hacían doblar Stomping Tantrum/Temper Flare. Ahora cuentan como éxito sin efecto; sondas
    `stomping_tantrum_after_splash` (195), `stomping_tantrum_after_status_success` (155) y
    `stomping_tantrum_after_protect` (195).
  - Minor 1: Toxic Thread fallido (Velocidad baja, veneno falla) ahora cuenta como fallido; sonda
    `toxicthread_on_poisoned_blastoise` (Blastoise 43). Minor 2: `status_cured_events` comprueba
    `moveId` y se añade sonda `defrost_self_thaw` (Snorlax 207). Minor 3: `SwitchIn` limpia también
    `lastTurnMoveFailed` del que sale.
- **Sigue fuera:** Fury Cutter, Rollout, Ice Ball, Echoed Voice, Spit Up, Pursuit, Beat Up, Round
  (60 BP fijo en individuales), Weather Ball/Terrain Pulse/Rising Voltage/Terablast Estelar, 22
  movimientos con `basePower: 0`, `volatileStatus` no soportados (Protect/Sustituto se tratan como
  éxito sin efecto), otros `onHit`/`onTry`, habilidades/objetos/clima/trampas/dobles/Mega-Tera-Z-Dinamax
  y envoltorio Unreal.
