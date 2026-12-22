# M1l-f — Trapping familiar, soporte, overrides de stats y movimientos simples L2 (CellZeroCore)

**Goal:** Implementar en `CellZeroCore` (C++20 puro, individuales), fiel a Showdown 0.11.11 y a
`docs/superpowers/specs/2026-12-22-m1l-volatiles-movimientos.md` (§4.3, §5.8, §7.3, §7.4, §8.2, §10
M1l-f y Apéndice A): (1) la familia `trapped` persistente (Mean Look, Block, Spider Web, Jaw Lock,
Spirit Shackle, Thousand Waves, Octolock, No Retreat, Fairy Lock) integrada con la trampa parcial de
M1l-b en una única regla `IsTrapped(side)`; (2) Knock Off, Trick/Switcheroo, Thief/Covet, Corrosive
Gas, Incinerate, Pluck/Bug Bite, Fell Stinger, Stone Axe/Ceaseless Edge y Sappy Seed (Leech Seed);
(3) overrides de stats (`overrideOffensivePokemon`/`overrideOffensiveStat`/`overrideDefensiveStat`)
en `CalcDamageImpl`/`CalcDamageEx` (Foul Play, Body Press, Psyshock, Psystrike, Secret Sword)
compatibles con Tera/Stellar/Z/Max; (4) soporte/curas: Purify, Strength Sap, Core Enforcer +
`gastroacid` + movimiento Gastro Acid, Tidy Up, Mortal Spin, Take Heart, Jungle Healing, Lunar
Blessing, Life Dew, weather heals (Synthesis/Morning Sun/Moonlight/Shore Up), Growth, Poltergeist,
Clangorous Soul, Fillet Away, Floral Healing, Heal Pulse; (5) Spectral Thief; (6) movimientos simples
L2: Brine, Venoshock, Lash Out, Retaliate, Synchronoise, Psych Up, Spite; (7) serialización de todos
los campos nuevos en `cellzero.battle` v1 (M1n-a) y fusión con main `4887011` (M1l-b, M1l-d, be5ea74,
M1n-a, b9b5e38) conservando todo y dejando la rama verde y limpia.

**Architecture:** Sin cambios en la cola de turnos.
- **Datos:** `MoveData`/`moves.json` con `overrideOffensivePokemon`, `overrideOffensiveStat`,
  `overrideDefensivePokemon`, `overrideDefensiveStat`, `stealsBoosts`, `pseudoWeather` (exportados en
  `build_data.mjs` y validados con listas exactas en `check_data.mjs`).
- **Estado:** `BattlePokemon` gana `boundTrapMove`/`boundTrapSourceSide`/`boundTrapSourceTeam`
  (volátil `trapped` ligado al `trapper` en individuales), `octolockMove`/`octolockSourceSide`/
  `octolockSourceTeam`, `noRetreat`, `gastroacid`, `statsLoweredThisTurn` y `sideFaintedLastTurn`
  (espejo por Pokémon de `Battle::faintedLastTurn[side]` para Retaliate). `Battle` gana
  `fairyLockTurns`, `faintedThisTurn[2]` y `faintedLastTurn[2]`. Todo se limpia en
  `ClearSwitchVolatiles` (salvo `sideFaintedLastTurn`, estado de lado sincronizado en `FinishTurn`) y
  los activos iniciales arrancan con `activeTurns = 1` como Showdown. Todos los sitios de debilitamiento
  (M1l-a/b/d/f) llaman a `NoteFaint`.
- **Trapping unificado:** `IsTrapped(side)` = trampa parcial M1l-b (fuente activa/viva y
  `activeTurns>0`) + volátil `trapped` persistente M1l-f (trapper activo/vivo) + Octolock (fuente
  activa/viva) + No Retreat + Fairy Lock; Ghost con tipos actuales/Tera inmune a todas. API pública:
  `IsTrapped(side)`, `BindingMove(side)` (movimiento del volátil `trapped` activo), `FairyLockTurns()`.
  Se eliminaron `IsBoundTrapped`/`IsSwitchBlockedByTrap`. `AddBoundTrap`/`CanSourceTrap`/
  `ReleaseBoundTrapsFrom` replican `addVolatile("trapped", ..., "trapper")` y la liberación silenciosa
  al salir/debilitarse la fuente. `IsValidSwitchChoice(side, idx, forced)` bloquea sólo el cambio
  voluntario (`forced=true` en reemplazos y pivotes). Octolock tiene residual propio (orden 14, entre
  Curse 12/parcial 13 y Taunt 15) y Fairy Lock es pseudo-clima de duración 2 (residual sin orden).
- **Habilidades suprimidas:** `EffAbility(p)` devuelve vacío si `p.gastroacid`; se usa en todos los
  chequeos de habilidad de `CcBattle.cpp`, incluidos los añadidos por M1l-b/M1l-d/be5ea74 (Shed
  Skin/Hydration, Yawn/Insomnia, Leech Seed/Magic Guard, Soundproof de Perish Song, etc.).
  Core Enforcer añade `gastroacid` en `onHit`/`onAfterSubDamage` si el objetivo no entró este turno y
  ya no tiene movimiento pendiente.
- **Daño:** `CalcDamageImpl` elige stats/etapas base según overrides (Foul Play: defensor; Body Press:
  Def del usuario; Psyshock/Psystrike/Secret Sword: Def del defensor) manteniendo los modificadores
  del usuario para ataque y los de la stat defensiva elegida para defensa, con crítico ignorando
  etapas negativas ofensivas/positivas defensivas de la stat usada. `onBasePower` de Knock Off,
  Brine, Venoshock, Lash Out y Retaliate al final de la cadena de potencia.
- **ResolveAction:** `onTry` (No Retreat repetido, PS bajo en Clangorous Soul/Fillet Away,
  Poltergeist sin objeto), `TryImmunity` (Octolock Ghost, Synchronoise tipos compartidos, junto a
  Endeavor y Leech Seed de main), robo de etapas al inicio del bloque dañino (Spectral Thief),
  `onHit` dentro del bucle de golpes (Jaw Lock, Thousand Waves, Sappy Seed, Incinerate, Pluck/Bug
  Bite) más el `onHit` de Spirit Shackle en su secundario y el bloque `partiallytrapped` de M1l-b,
  `onAfterHit` tras el bucle (Knock Off, Thief/Covet, Stone Axe/Ceaseless Edge, Core Enforcer,
  Fell Stinger), `onAfterSubDamage` en `ApplySubstituteDamage` (Core Enforcer, Stone Axe, Ceaseless
  Edge, junto a Rapid/Mortal Spin y Globo Helio de main), y manejadores de estado específicos.
- **Eventos:** `EventType::Item` (compartido con M1l-d) y `EventType::ClearPositiveBoost`; se
  reutilizan `Volatile`, `Activate` y `Damage`/`Heal`/`StatusCured`/`Failed` con textos nuevos.
- **Serialización:** `CcBattleSerialization.cpp` (M1n-a) serializa los 10 campos nuevos por Pokémon y
  los 3 de `Battle` como opcionales con default, con validación estricta y round-trip.

**Spec:** `docs/superpowers/specs/2026-12-22-m1l-volatiles-movimientos.md` (§4.3, §5.8, §7.3, §7.4,
§8.2, §10 M1l-f, Apéndice A).

## Global Constraints

- Rama `feat/m1l-f-soporte` (worktree `.worktrees/m1l-f-soporte`), base `main` `941d8f6` + merges de
  `main` `4887011` (M1l-b, M1l-d, M1n-a, be5ea74, b9b5e38) y `1648898` (revisión M1n-a: 12 campos
  M1l-d, `partyOrder`, `ohko`/`selfdestruct`); sin push/merge a main.
- C++20 estándar sin headers UE; RNG solo por `IBattleRng` (`ScriptedRng` + `rng.Empty()` en cada
  bloque nuevo); sin CAP/Custom; no romper ningún test previo; `check_data` OK; `probe.cjs` completo
  sin errores; `build_runner.ps1` + `--roundtrip` OK; `git status` limpio.
- Reglas verificadas en fuente y con batallas reales de Showdown 0.11.11 (RNG guionizado, sin
  empates de velocidad en las sondas).

## Review Focus

- Orden exacto de Showdown: `onTry` antes de Protect/precisión; `TryImmunity` antes de precisión;
  robo de etapas de Spectral Thief antes del daño; `onHit` antes de selfDrops/secundarios y aunque el
  objetivo caiga; `onAfterHit` tras Daño real y sólo si el usuario vive; `onAfterSubDamage` sólo si
  el golpe lo absorbe el sustituto; Knock Off x1.5 también contra sustituto pero sin quitar objeto.
- RNG: tiradas consumidas en precisión (100) / crítico / randomizer / secundarios incluso cuando el
  golpe va al sustituto o debilita; Poltergeist sin objeto y Mean Look/Octolock inmunes no consumen;
  Spirit Shackle consume `Random(100)` del secundario aunque el objetivo caiga; Stone Axe/Ceaseless
  Edge consumen la tirada del secundario vacío; Sappy Seed consume precisión/crítico/roll.
- Trapping unificado: Ghost (también Tera Ghost) inmune a parcial + persistente + Octolock +
  No Retreat + Fairy Lock; al salir/fallecer la fuente se libera el rival; reemplazos y pivotes no se
  bloquean; Fairy Lock dura 2 (residual sin orden); No Retreat no se autoatrapa si ya hay `trapped`
  (pero sí con sólo trampa parcial); Octolock con `activeTurns == 0` se elimina sin tick.
- Overrides: Foul Play usa stats/etapas del defensor pero modificadores del usuario; Body Press usa
  Def del usuario y `ModifyAtk` del usuario; Psyshock/Psystrike/Secret Sword usan Def del defensor
  (Fur Coat, nieve, Eviolite; no Assault Vest) y siguen siendo Especiales. Crítico ignora etapas
  negativas ofensivas y positivas defensivas de la stat usada. Tera/Stellar/Z/Max no arrastran
  overrides.
- Gastro Acid: suprime la habilidad en todos los chequeos (incluidas las ramas de M1l-b/M1l-d);
  Core Enforcer no suprime si el objetivo entró este turno o aún no ha actuado; funciona tras
  sustituto.
- Serialización: campos M1l-f opcionales con default (compatibilidad v1), validaciones de rangos,
  movimiento conocido y coherencia de fuentes; `Serialize()==snap` y continuación idéntica.

## As-built

### Hecho (verde: 176 tests, 11.172 comprobaciones, 0 fallos; `probe.cjs` 933 escenarios con 65
`m1lf_*`; `check_data` OK; `build_runner.ps1` + `--roundtrip` OK)

- **Merge de main `4887011`:** conflictos resueltos en `CcBattle.cpp`/`CcBattle.h` (bloques de
  estado, `ClearSwitchVolatiles`, `InitBattlePokemon`, `Start` activeTurns, `IsTrapped` unificado,
  `IsValidSwitchChoice`, `onTry` M1l-d + M1l-f, `TryImmunity` Endeavor/Leech Seed/Octolock/
  Synchronoise, bucle de golpes `beatup` + Skill Link, `onHit` M1l-f + `partiallytrapped`, `onAfterHit`
  + Steel Roller con `subHits`, residuales Curse 12/parcial 13/Octolock 14/Taunt..Perish 15..24, Shed
  Skin/Hydration con `EffectiveWeatherFor` + `EffAbility`, `statsLoweredThisTurn` +
  `lastTurnMoveSucceeded`), `moves.json` regenerado con `build_data.mjs`, `README.md` reconstruido
  desde main + sección M1l-f, `item.json`/datos de main conservados. `EffAbility` aplicado a todos los
  chequeos nuevos de main (Magic Guard en daño indirecto/Leech Seed, Soundproof de Perish Song,
  Insomnia/Yawn, Shed Skin/Hydration). `NoteFaint` añadido a los debilitamientos nuevos (Destiny Bond,
  Curse, Leech Seed, Final Gambit, Perish Song, ResidualConditionDamage, etc.). `IsTrapped` unificado
  sustituye `IsBoundTrapped`/`IsSwitchBlockedByTrap` (tests actualizados); `FairyLockTurns()` expuesto.
- **Datos:** `overrideOffensivePokemon` (`foulplay`), `overrideOffensiveStat` (`bodypress`),
  `overrideDefensiveStat` (`psyshock`, `psystrike`, `secretsword`), `overrideDefensivePokemon`
  (vacío), `stealsBoosts` (`spectralthief`), `pseudoWeather` (`fairylock`); checks en
  `check_data.mjs` (junto a los de M1l-b/M1l-d).
- **Overrides de stats:** Foul Play 55 (109 con +2 Atk; 164 crítico con +2 Atk/+2 Def), Body Press
  86 (128 Choice Band, 43 quemado, 170 Huge Power/Def+2), Psyshock 64, Psystrike 81, Secret Sword 90;
  Psyshock ignora Reflect y Assault Vest, lo reducen Light Screen/Fur Coat/Eviolite/nieve; Tera
  Psíquico/Stellar 86 en Psyshock, Tera Lucha 128 en Body Press, Tera Siniestro 82 en Foul Play.
- **Trapping familiar unificado:** Mean Look/Block/Spider Web (Protect sólo bloquea Spider Web;
  Ghost y sustituto fallan), Jaw Lock (43; ambos atrapados; vs Ghost sólo el usuario; KO no atrapa),
  Spirit Shackle (61 a Pikachu + trap; Normal inmune; KO no atrapa), Thousand Waves (48;
  Flying/Levitate inmunes; Ghost recibe 44 sin trap; sustituto bloquea), Octolock (residual -1
  Def/-1 SpD; Ghost inmune sin tirada; repetido falla; limpieza silenciosa al salir la fuente),
  No Retreat (+1 a los 5 y `noretreat`; falla repetido; ya atrapado sólo sube stats; con sólo trampa
  parcial sí se autoatrapa; Ghost no queda atrapado), Fairy Lock (duración 2, repetir falla, Ghost
  inmune, atrapa el turno siguiente). Bind + Mean Look coexisten; `IsTrapped` cubre ambos; Tera Ghost
  libera de Mean Look. Ghost + herencia M1l-b verificados en tests.
- **Objetos:** Knock Off (52 con objeto / 35 sin objeto / 52 al sub / quita aun KO / no quita si el
  usuario cae por Casco Dentado), Trick/Switcheroo (intercambio, un lado vacío, ambos vacíos falla,
  reset de `choiceLockSlot` y bloqueo Choice posterior, sustituto bloquea), Thief/Covet (33;
  no roban si el usuario lleva objeto; KO roba), Corrosive Gas, Incinerate (22, KO quema igual; no
  quema Restos), Pluck/Bug Bite (roba y come Sitrus +43), Fell Stinger (+3 Atk si debilita),
  Stone Axe/Ceaseless Edge (35 + Stealth Rock/Spikes; también contra sub y KO; Sheer Force lo anula),
  **Sappy Seed** (54 a Snorlax + seed y residual 29; 24 resistido a Dragapult + seed/residual 20; 22
  a Exeggutor sin seed; repetir no falla; sub absorbe sin sembrar; KO no siembra). Fling (M1l-d)
  consume objeto y Knock Off/Trick posteriores se comportan como sin objeto / trueque normal.
- **Soporte:** Purify (+88 a Mew con 50 PS; falla sin estado), Strength Sap (cura Atk con etapas del
  objetivo; falla a -6; Clear Amulet bloquea bajada pero cura), Core Enforcer + `gastroacid` +
  Gastro Acid (Levitate suprimido: Earthquake 74; Insomnia suprimida: Yawn duerme), Tidy Up, Mortal
  Spin (17 + psn 29/turno + limpia trampas propias; también tras sub), Take Heart, Jungle
  Healing/Lunar Blessing (+44 y cura estado), Life Dew (+44), Synthesis/Morning Sun/Moonlight
  (Blissey 330: +165 normal/umbrella, +220 sol, +82 lluvia/arena/nieve), Shore Up (+220 en arena),
  Growth (+2/+2 en sol; +1/+1 con Utility Umbrella), Floral Healing (+118 a Snorlax), Heal Pulse
  (+118; +176 con Mega Launcher), Poltergeist (sin objeto falla sin RNG; `Activate` antes del sub;
  83 a Pikachu), Clangorous Soul (118, 61, 4; falla por PS bajo o sin subidas), Fillet Away (88, 1),
  Spectral Thief (68 con +2 Atk robado; inmune vs Normal sin RNG; atraviesa sustituto), Brine
  (12/23), Venoshock (23/45), Lash Out (98 mismo turno con Growl; 42 si no), Retaliate (85 el turno
  tras un debilitamiento; 43 después), Psych Up, Spite (-4 PP), Synchronoise (42 vs Exeggutor; inmune
  vs Snorlax).
- **Serialización (M1n-a):** `CcBattleSerialization.cpp` con los 10 campos M1l-f por Pokémon y los 3
  de `Battle` (`fairyLockTurns` 0..2, `faintedThisTurn[2]`, `faintedLastTurn[2]`), opcionales con
  default y validación estricta; junto a los 12 campos de M1l-d y `partyOrder`/`ohko`/`selfdestruct`
  de la revisión `1648898` suma 101 campos por Pokémon y 3 claves nuevas en la raíz. Tests:
  `save_roundtrip_preserves_all_fields` (ampliado),
  `save_initial_and_determinism` (orden de claves), `m1lf_serialization_roundtrip` (round-trip +
  continuación con Mean Look/Octolock/No Retreat/Fairy Lock, Retaliate con `faintedLastTurn`/
  `sideFaintedLastTurn`, `statsLoweredThisTurn` en pivote Chilly Reception, `gastroacid` + Levitate,
  compatibilidad sin campos nuevos y 20 corruptos básicos).
- **Docs:** README (sección M1l-f actualizada, contadores, M1n-a con 89 campos, Aún fuera) y este
  plan.

### Pendiente / notas

- **No modelado (documentado en README):** Sticky Hold/Unnerve/Klutz/Big Root en Strength Sap,
  `cantsuppress`, `lastItem`, `staleness`, escudos tipo Ability Shield; Mortal Spin con Sheer Force
  contra sustituto no omite la limpieza; Poltergeist no incluye el nombre del objeto en el evento;
  Sappy Seed no modela `reflectable`; `TakeItem` de habilidades no modeladas en Knock Off/Thief/
  Trick.
- **L3 fuera:** resto de `onBasePower`/`onTry`/`onHit` de §8.2 (Fickle Beam, Shell Side Arm,
  Collision Course/Electro Drift, Polen Puff aliado, Tea Time, Stuff Cheeks, etc.), movimientos de
  carga, Bide, Transform, Metronome, habilidades/objetos no modelados. M1l-c (dormir), M1l-e
  (phazing/pivotes), M1g3 (habilidades L2) y M1m (dobles) siguen en otras ramas.
