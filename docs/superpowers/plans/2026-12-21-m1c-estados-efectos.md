# M1c — Estados (sueño, congelación, confusión, flinch), secundarios de boosts, drenaje/retroceso/curación y daño fijo

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Ampliar `CellZeroCore` con los estados y efectos de movimiento que faltan para el subconjunto clásico: sueño (`slp`) y congelación (`frz`) con su mecánica Showdown, confusión (`volatileStatus: confusion`), flinch, secundarios con boosts al objetivo y boosts propios (`self`), drenaje (`drain`), retroceso (`recoil`), curación (`heal`) y daño fijo (`damage: "level"` o número). Orden de comprobaciones antes de moverse según prioridades Showdown: slp/frz (10) → flinch (8) → confusión (3) → parálisis (1).

**Architecture:** Datos: `moves.json` gana `self`, `heal`, `damage`; `flags.defrost` se expone como `MoveData.defrost`; `SecondaryData` amplía con `volatileStatus`, `boosts`, `selfBoosts`. `BattlePokemon` gana `confused/confusionTime/flinch`. `Battle` añade eventos `Heal`, `Recoil`, `Drain`. Todo con sonda Showdown (`probe.cjs`) como dorado.

**Spec:** `docs/superpowers/specs/2026-12-21-motor-combate-design.md` (§6.3, §8, §7 M1)

## Global Constraints

- Rama `feat/m1c-estados` (worktree `.worktrees/m1c-estados`); `main` en `ca9f8e0`.
- **slp**: al aplicar `time = Random(2, 5)` (2..4? API: `Random(2,5)` da [2,5) = 2,3,4; Showdown `random(2, 5)`); en cada intento `time--`; si `<=0` → cura y ataca ese turno; si no → no ataca (`asleep`). Inmune: ya dormido.
- **frz**: inmune tipo Hielo. Antes de moverse: si el movimiento tiene `defrost` (`flags.defrost`) → se cura y ataca; si no, `RandomChance(1, 5)` (20 %) → se cura y ataca; si no → no ataca (`frozen`). Un movimiento de tipo Fuego que acierte a un congelado lo descongela.
- **confusión**: al aplicar `time = Random(2, 6)` (2..5); en cada intento `time--`; si `<=0` → se le pasa y ataca; si no, `Random(100) < 33` → se golpea a sí mismo (40 BP físico sin tipo, sin STAB, crítico ni quemadura — `getConfusionDamage` de Showdown; tirada `Random(16)`; evento Damage con `moveId="confusion"`), si no → ataca. Se limpia al cambiar.
- **flinch**: flag volatile que impide atacar y se consume en el intento; se limpia al final del turno y al cambiar. Se aplica vía `secondary.volatileStatus` (solo relevante si el objetivo aún no ha actuado).
- **Secundarios**: tras el daño se tira SIEMPRE `Random(100) < chance` si el secundario tiene algún efecto (`status`, `volatileStatus`, `boosts`, `self.boosts`), aunque el objetivo caiga; los efectos sobre el objetivo solo se aplican si sigue vivo; los `self` se aplican al usuario.
- **self (100 %)**: `move.self.boosts` se aplica al usuario tras golpear (Close Combat, Overheat…).
- **Drenaje**: cura = `round(daño_real * num / den)` (Gen 5+; `Math.round` de Showdown; daño real = PS perdidos por el objetivo, topado por su PS); evento `Drain`; tope PS máx.
- **Retroceso**: daño = `clamp(round(daño_real * num / den), 1)` (Math.round); evento `Recoil`; puede debilitar al usuario (si ambos equipos caen → sin ganador v0). Se aplica tras el daño/secundario; si el combate ya terminó (ganador decidido) no se aplica.
- **Curación** (`heal: [num, den]`): si PS lleno → `Failed "heal"`; si no, `amount = round(maxHp * num / den)`, cura hasta el tope, evento `Heal`.
- **Daño fijo** (`damage: "level"` → nivel del usuario; número → ese daño): ignora crítico, tirada de daño, STAB, tipos y quemadura (pero la inmunidad de tipo ya se comprobó antes); no gasta tiradas de crítico/daño.
- `check_data.mjs`: `gigadrain.drain == [1,2]`, `recover.heal == [1,2]`, `closecombat.self.boosts == {def:-1,spd:-1}`, `flamecharge.secondary.self.boosts.spe == 1`, `psychic.secondary.boosts.spd == -1`, `airslash.secondary.volatileStatus == "flinch"`, `confuseray.volatileStatus == "confusion"`, `spore.status == "slp"`, `seismictoss.damage == "level"`, `dragonrage.damage == 40`, `scald.flags.defrost === 1` (JSON numérico, no booleano).
- Sonda: escenarios nuevos `sleep_spore`, `freeze_thaw`, `confusion_selfhit`, `flinch_air_slash`, `psychic_spdef_drop`, `flame_charge_self_speed`, `gigadrain_heal`, `bravebird_recoil`, `recover_heal`, `seismic_toss`, `dragon_rage`. Dorados de Showdown real.
- Revisión fresca final + arreglos Important con test; merge + push al terminar.

## Review Focus

- Orden antes de moverse: slp/frz → flinch → confusión → parálisis (prioridades Showdown), y PP no se gasta si no se ataca.
- Duraciones y consumo de RNG: slp `Random(2,5)` al aplicar y decremento antes de fallar; frz `Random(5) < 1`; confusión `Random(100) < 33` + `Random(16)`.
- El daño de confusión no lleva STAB, tipo, crítico ni quemadura (`getConfusionDamage`; corregido tras la revisión con sonda `confusion_burn`).
- Flinch se limpia al final del turno y al cambiar; confusión se limpia al cambiar y boosts al salir.
- Secundario tirado tras KO; `self` boosts al usuario; drenaje/retroceso con daño real (topado) y redondeo `Math.round` en ambos.
- `heal` al tope → fallo; `damage:"level"`/número sin tiradas de crítico/daño.
- Los tests existentes de M1a/M1b siguen en verde (la parálisis pasa a comprobarse después de slp/frz/flinch/confusión, sin cambiar el caso de sola parálisis).

---

### Task 1: Datos — `self`, `heal`, `damage` en `moves.json`; `SecondaryData`/`MoveData` ampliados; checks.

### Task 2: Sonda — 11 escenarios nuevos; anotar dorados (llamadas, PS, estados, boosts).

### Task 3: Motor — estados y efectos con TDD (tests nuevos primero → rojo → implementación → verde).

### Task 4: README + revisión + merge/push.
