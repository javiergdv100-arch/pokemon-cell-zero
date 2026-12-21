# M1b — Equipos y cambios + empates de velocidad + critRatio/willCrit (CellZeroCore)

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Que `CellZeroCore` juegue con equipos de varios Pokémon (hasta 6): cambio voluntario, reemplazo obligatorio tras debilitarse, ganador cuando un equipo entero cae; empates de velocidad con `random(0,2)` como Showdown; y críticos con `critRatio` (1/24, 1/8, 1/2, 1) y `willCrit` desde los datos.

**Architecture:** `Battle` pasa de 2 Pokémon activos a dos equipos (`std::vector<BattlePokemon> team[2]` + `active[2]`). `Get(side)`/`Mutable(side)` siguen devolviendo el activo. Se añaden `ChooseSwitch`, `NeedsReplacement`, `ActiveIndex`, `TeamSize`, `TeamMember`. El orden del turno: reemplazos → cambios → movimientos. Datos: `moves.json` gana `critRatio` y `willCrit`.

**Spec:** `docs/superpowers/specs/2026-12-21-motor-combate-design.md` (§6.3, §8 paridad, §7 M1)

## Global Constraints

- Rama `feat/m1b-equipos` (worktree `.worktrees/m1b-equipos`); `main` en `7fbbf7c`.
- C++20 puro; sin dependencias nuevas. RNG inyectable igual que en M1a.
- **Crítico** como Showdown `getDamage`: `willCrit` definido → ese valor sin tirada; si no, `critRatio > 0` → `randomChance(1, critMult[critRatio])` con `critMult = [0, 24, 8, 2, 1]` (gen 7+); `critRatio` se limita a 4.
- **Empate de velocidad**: si dos acciones empatan en prioridad y velocidad efectiva → `rng.Random(2)` (equivalente a `prng.random(0,2)` del `shuffle` de Showdown): 1 → actúa primero el bando 1; 0 → el bando 0. (Solo 2 acciones por turno en individuales.)
- **Cambios**: los cambios van antes que los movimientos; si un lado cambia y el otro ataca, el ataque golpea al que entra. Tras un debilitamiento, el siguiente `Step()` exige `ChooseSwitch` para el bando que deba reemplazar (y acción normal para el otro); los reemplazos se aplican antes que los movimientos.
- **Ganador**: cuando todos los Pokémon de un equipo están debilitados. Activo debilitado con banca viva → `NeedsReplacement(side)` (no gana nadie aún).
- Sonda (`probe.cjs`) gana escenarios: `switch_in`, `ko_replace`, `speed_tie`, `stoneedge_crit`, `stoneedge_nocrit`; los dorados salen de Showdown real.
- `check_data.mjs`: `stoneedge.critRatio == 2`, `tackle.critRatio == 1`, `frostbreath.willCrit == true`, `tackle.willCrit` ausente, `thunderbolt.target == "normal"`.
- Commits convencionales; sin push hasta merge. Revisión final con revisor fresco + arreglos Important con test.

## Review Focus

- Orden de acciones: reemplazo → cambios (antes que movimientos) → movimientos por prioridad/velocidad; el ataque golpea al Pokémon que entra tras un cambio.
- Un reemplazo no debe consumir el ataque del otro bando ni contar como turno doble; el que reemplaza no ataca ese turno.
- Ganador correcto cuando cae el último Pokémon de un equipo; `NeedsReplacement` falso si no queda banca.
- Empate de velocidad consume exactamente `random(0,2)` antes de las tiradas de los movimientos (como el `speedSort` de Showdown).
- Crítico con `critRatio` (Stone Edge 1/8) y `willCrit` (sin tirada); los movimientos normales siguen con `random(24) < 1`.
- `Start()` deja activo al primer Pokémon vivo de cada equipo; comandos inválidos no rompen el estado.

---

### Task 1: Datos — `critRatio` y `willCrit` en `moves.json`

- [ ] `build_data.mjs`: `critRatio: m.critRatio`, `if (m.willCrit !== undefined) o.willCrit = m.willCrit`; `check_data.mjs`: comprobaciones de arriba. `CcData`/`MoveData`: `int critRatio = 1; int willCrit = -1;` (−1 no definido).
- [ ] Regenerar, check en verde, commit.

### Task 2: Sonda — escenarios de cambios, empate y crítico

- [ ] Añadir a `probe.cjs`: `switch_in`, `ko_replace`, `speed_tie`, `stoneedge_crit`, `stoneedge_nocrit`. Ejecutar y anotar dorados:
  - `switch_in`: T1 Pikachu Trueno (Blastoise 94, Pikachu 83), T2 cambio a Charmander + Tackle de Blastoise → Charmander 89/114.
  - `ko_replace`: T1 Blastoise L5 cae; T2 entra Snorlax L5, Trueno lo debilita → gana p1.
  - `speed_tie`: cola `[1, ...]` → primero bando 1; llamada inicial `[0,2]`.
  - `stoneedge_crit` (crit raw 0 → random(8)): Snorlax 154; `stoneedge_nocrit` (raw 1): Snorlax 181.

### Task 3: `Battle` con equipos, cambios y reemplazos — TDD

**Interfaces:**
```cpp
Battle(const CcData&, std::vector<BattlePokemon> team1, std::vector<BattlePokemon> team2, IBattleRng&);
Battle(const CcData&, BattlePokemon p1, BattlePokemon p2, IBattleRng&); // atajo 1v1 (equipos de 1)
void ChooseSwitch(int side, int teamIndex);
int ActiveIndex(int side) const; int TeamSize(int side) const; const BattlePokemon& TeamMember(int side, int idx) const;
bool NeedsReplacement(int side) const; bool HasChosen(int side) const;
```
- `Choice{None, Move, Switch}`; `Step()` valida ambos (si inválido → no hace nada y no consume), aplica reemplazos, ejecuta cambios, luego movimientos; eventos `Switched` (nuevo `EventType::Switched`, `side`, `value = teamIndex`, `text = speciesId`).
- `CheckWinner` por equipo entero; `NeedsReplacement(side) = activo debilitado && algún miembro vivo`.
- Tests: `switch_voluntary` (switch_in dorado), `ko_and_replacement` (ko_replace dorado: gana bando 0, Snorlax debilitado, se emiten Switched/Faint), `cant_switch_to_fainted_or_active` (elección inválida no avanza el turno), `winner_when_team_wiped`, `replacement_gets_hit_same_turn`, `start_skips_fainted_lead` (primer Pokémon debilitado al inicio → Start elige al siguiente vivo).

### Task 4: Empate de velocidad y crítico con ratio — TDD

- `speed_tie`: dos Pikachu iguales con Trueno, cola `[1, 0,23,15,99, 0,23,15,99]` → el primer `MoveUsed` es del bando 1; HP: ver dorado (ambos reciben Trueno con roll 15 → 30? Electric vs Electric 0.5×: base 24 → roll 15 = 20 → STAB 30 → 0.5× = 15 → Pikachu 110-15=95 cada uno; comprobar con sonda). Con cola `[0, ...]` → bando 0 primero. `rng.Empty()` al final.
- `stoneedge_crit_willcrit`: `CalcDamage`/turno con `stoneedge_crit` (Snorlax 154) y `stoneedge_nocrit` (181) de la sonda; `frostbreath` (`willCrit`) crítica sin tirada de crítico: cola `[0, 15]` (accesibilidad 100: solo acc y dmg roll) → daño crítico y `rng.Empty()`.
- `crit_mult_table`: `calls` del turno con Stone Edge: `[80, 8, 16]` (precisión 80, crit 1/8, daño) — comprobar con cola `[0, 0, 15]` y `[0, 1, 15]` y que `rng.Empty()`.

### Task 5: README + revisión + merge
- README «CellZeroCore»: cubierto (equipos/cambios/reemplazos, empates, critRatio/willCrit) y aún fuera actualizado.
- Revisión fresca → arreglos Important con test → merge a `main` + push + limpieza.
