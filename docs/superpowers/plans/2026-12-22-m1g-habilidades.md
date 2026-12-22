# M1g — Habilidades (primer lote): daño, inmunidades, estados, entrada y curación (CellZeroCore)

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Añadir a `CellZeroCore` un primer lote de 34 habilidades fiel a Showdown 0.11.11: modificadores de stats/potencia/daño (Huge Power, Pure Power, Guts, Technician, Adaptability, Tough Claws, Rock Head, Magic Guard, Multiscale, Shadow Shield, Filter, Solid Rock, Thick Fat, Fluffy), inmunidades de tipo por `onTryHit` (Water Absorb, Volt Absorb, Dry Skin, Earth Eater, Sap Sipper, Lightning Rod, Storm Drain, Motor Drive, Wonder Guard) y Levitate en el paso de inmunidad de tipo, inmunidades/curaciones de estado (Immunity, Limber, Water Veil, Magma Armor, Insomnia, Vital Spirit, Own Tempo, Natural Cure, Shed Skin) e Intimidate al entrar.

**Architecture:** `BattlePokemon` gana `abilityId` (id en minúsculas; vacío = sin habilidad; no se asigna por especie). `MoveData` gana `contact` (flags.contact). `CalcDamage` aplica habilidades de Atk/SpA, potencia (BasePower), STAB, quemadura y daño final. `ApplyStatus`/`ApplyVolatileConfusion` añaden inmunidades de estado. `ResolveAction` añade el gancho `onTryHit` antes de inmunidad de tipo y precisión, y Levitate en la inmunidad de tipo. `SwitchIn`/`Start` llaman a `ApplyIntimidate`; `SwitchIn` aplica Natural Cure al salir. `ApplyEndOfTurn` ejecuta Shed Skin (orden 5, antes de residuales 9/10) y Magic Guard salta el daño residual; el retroceso se salta con Rock Head/Magic Guard.

**Spec:** `docs/superpowers/specs/2026-12-21-motor-combate-design.md` (§6.3, §8, §7 M1)

## Global Constraints

- Rama `feat/m1g-habilidades` (worktree `.worktrees/m1g-habilidades`); `main` en `4760699`.
- C++20 puro; RNG inyectable; oráculo Showdown 0.11.11 con sonda `probe.cjs` (habilidades puestas explícitamente en cada Pokémon de la sonda; "Run Away" como inerte).
- Reglas Showdown verificadas en fuente y sonda:
  - `onTryHit` (Water/Volt Absorb, Dry Skin, Earth Eater, Sap Sipper, Lightning Rod, Storm Drain, Motor Drive, Wonder Guard) corre antes de inmunidad de tipo y precisión: no gasta tirada de precisión. Absorbedores curan `floor(maxHP/4)` (tope maxHP); Sap Sipper +1 Atk, Lightning Rod/Storm Drain +1 SpA, Motor Drive +1 Spe; Wonder Guard solo deja pasar dañinos supereficaces (y Struggle, no implementado). El movimiento cuenta como fallido (`Failed "abilityimmune"`).
  - Levitate: inmune a Tierra en el paso de inmunidad de tipo (sin tirada; se ignora con `ignoreImmunity`/Thousand Arrows).
  - Daño: Huge Power/Pure Power Atk ×2 (físico); Guts Atk ×1,5 con estado e ignora quemadura; Technician bp ≤60 → ×1,5 (BasePower); Tough Claws contacto → bp ×1,3 (5325/4096); Adaptability STAB ×2; Dry Skin recibido Fuego → bp ×1,25; Multiscale/Shadow Shield a PS lleno ×0,5; Filter/Solid Rock supereficaz ×0,75; Thick Fat Fuego/Hielo → Atk/SpA del atacante ×0,5; Fluffy contacto ×0,5 y Fuego ×2 (si ambos, se anulan). Orden: mods de stat → bp → base → crítico → randomizer → STAB → tipos → quemadura → mods de daño final.
  - Magic Guard: sin daño residual de estado (el contador de tóxico sigue subiendo), sin retroceso de movimientos; no bloquea autogolpe de confusión. Rock Head: sin retroceso.
  - Inmunidades de estado en `ApplyStatus` (Immunity veneno/tóxico, Limber parálisis, Water Veil quemadura, Magma Armor congelación, Insomnia/Vital Spirit sueño) → `Failed "statusimmune"` sin gastar tiradas extra; Own Tempo bloquea confusión sin gastar `Random(2,6)` y es inmune a Intimidate.
  - Natural Cure: cura el estado al salir (`StatusCured`). Shed Skin: `Random(100) < 33` al final del turno antes de residuales; si cura, no hay residual ese turno (sonda: 235 vs 221). Intimidate: al entrar (inicial o cambio) baja Atk −1 al rival; Own Tempo inmune.
- Sonda (goldens): huge_power/pure_power 192; guts_burn 138/207; technician_low 202 / technician_high 180; adaptability 141; tough_claws 207; rock_head 100/235; magic_guard 235/138; multiscale y shadow_shield 224; filter y solid_rock 103; thick_fat 218; fluffy_contact 224 / fluffy_fire 171; levitate sin tiradas; water_absorb/volt_absorb/earth_eater 135→193 (+58); dry_skin 235/196; sap_sipper/lightning_rod/storm_drain/motor_drive +1; wonder_guard 235→179; ability_immunity_poison/limber/water_veil/magma_armor/insomnia/vital_spirit/own_tempo; natural_cure; shed_skin_cure 235 / shed_skin_fail 221; intimidate_initial/switch/owntempo.
- Fuera de M1g (documentar en README): resto de habilidades (Flash Fire, clima/terreno, contacto tipo Static/Flame Body/Rough Skin, Clear Body, Contrary, Unaware, Mold Breaker…), objetos, clima/terreno/trampas, Mega/Tera/Z/Dinamax, dobles y triples.
- Revisión fresca final + arreglos Important con test; merge + push al terminar.

## Review Focus

- Orden `onTryHit` antes de inmunidad de tipo/precisión y consumo de tiradas (absorciones sin `random(100)`); Levitate en el paso de tipo.
- Fórmulas y redondeos de ModifyDamage (5325, 6144, 8192, 3072, 5120, 2048) y Stats; Guts/quemadura; Technician con bp variable ≤60; Fluffy Fuego+contacto.
- Magic Guard (residual/tóxico/retroceso) y Rock Head; Shed Skin (orden antes de residuales, RNG, `StatusCured`); Natural Cure al salir; Intimidate en Start y SwitchIn (incluso reemplazo), Own Tempo.
- Habilidades con `abilityId` vacío no deben alterar nada de lo anterior (retrocompatibilidad de los 61 tests previos).

---

### Task 1: Sonda — escenarios M1g en `probe.cjs` y dorados
### Task 2: Motor — tests primero (rojo) → implementación → verde
### Task 3: README + plan as-built + revisión + merge/push

---

## As-built

- **Sonda:** 49 escenarios nuevos M1g en `probe.cjs` (39 iniciales + 10 de la revisión: Thousand
  Arrows vs Levitate/Volador, Spikes/Rain Dance/Water Sport, Fire Punch+Fluffy, Technician con Low
  Kick y con Dry Skin, Volt Absorb vs Thunder Wave, Guts+Thick Fat con EV/IV). Las habilidades se ponen
  explícitamente en cada Pokémon de la sonda ("Run Away" inerte). Nota: en Showdown las elecciones
  `switch N` usan el orden actual de `side.pokemon` (el activo se intercambia con el slot al cambiar),
  por eso `natural_cure` usa `switch 2` para volver a Snorlax; el motor usa índices de equipo estables.
  Evitar Mew vs Mew en sondas (misma velocidad provoca llamadas `PRNG.shuffle` de desempate).
- **Datos/CcData:** `MoveData.contact` desde `flags.contact` (sin regenerar JSON).
- **Motor:** `BattlePokemon.abilityId`; `CalcDamage` con mods de habilidad encadenados (`ChainMod`);
  `ResolveAction` con `onTryHit` solo contra objetivos rivales + Levitate; `ApplyStatus`/
  `ApplyVolatileConfusion` con inmunidades; `SwitchIn` Natural Cure + Intimidate (reemplazos
  simultáneos: entran ambos y luego se dispara en orden de velocidad); `Start` Intimidate;
  `ApplyEndOfTurn` Shed Skin + Magic Guard; retroceso saltado con Rock Head/Magic Guard.
- **Pruebas:** 66 tests, 843 comprobaciones, 0 fallos (rojo previo: 78 fallos). Tests:
  `ability_damage_modifiers`, `ability_type_immunities`, `ability_status_immunities`,
  `ability_switch_and_residual`, `ability_review_regressions`; los 61 tests anteriores siguen verdes
  con `abilityId` vacío.
- **Revisión final (3 Important + 1 Minor):**
  - Important 1: `onTryHit` se disparaba con movimientos de lado/campo (Spikes, Water Sport, Rain
    Dance…). Ahora solo con objetivos rivales (`OnTryHitTargetsFoe`); sondas `spikes_earth_eater`,
    `water_sport_storm_drain`, `rain_dance_water_absorb`.
  - Important 2: Intimidate del bando 0 se perdía si ambos bandos reemplazaban a la vez (el rival
    aún estaba debilitado). Ahora entran todos los reemplazos y luego se dispara Intimidate en orden
    de velocidad (bloque de reemplazo simultáneo en `ability_review_regressions`).
  - Important 3: `IgnoresTypeImmunity` miraba los tipos del defensor en vez del tipo del movimiento:
    Thousand Arrows quedaba bloqueado por Levitate/Volador. Corregido en el helper y en el bucle de
    tipos de `CalcDamage`; sondas `thousand_arrows_levitate` (138) y `thousand_arrows_flying` (111).
  - Minor: modificadores encadenados como `chainModify` (Guts + Thick Fat, Technician + Dry Skin,
    etc.) con `ChainMod` y aplicación única; sonda `guts_thick_fat` (47, Snorlax 188). Tests extra:
    Fluffy Fuego+contacto, Technician con Low Kick, Volt Absorb vs Thunder Wave, contador de tóxico
    con Magic Guard, Shed Skin por velocidad con ambos activos, Intimidate en reemplazo simple.
- **Sigue fuera:** resto de habilidades, objetos, clima/terreno/trampas, Mega/Tera/Z/Dinamax, dobles y
  triples, callbacks multi-turno, 22 movimientos con `basePower: 0` y envoltorio Unreal.
