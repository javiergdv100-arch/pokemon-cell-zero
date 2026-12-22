# M1l-f — Trapping familiar, soporte, overrides de stats y movimientos simples L2 (CellZeroCore)

**Goal:** Implementar en `CellZeroCore` (C++20 puro, individuales), fiel a Showdown 0.11.11 y a
`docs/superpowers/specs/2026-12-22-m1l-volatiles-movimientos.md` (§4.3, §5.8, §7.3, §7.4, §8.2, §10
M1l-f y Apéndice A): (1) la familia `trapped` persistente (Mean Look, Block, Spider Web, Jaw Lock,
Spirit Shackle, Thousand Waves, Octolock, No Retreat, Fairy Lock) con bloqueo de cambio voluntario;
(2) Knock Off, Trick/Switcheroo, Thief/Covet, Corrosive Gas, Incinerate, Pluck/Bug Bite, Fell Stinger
y Stone Axe/Ceaseless Edge; (3) overrides de stats (`overrideOffensivePokemon`/`overrideOffensiveStat`/
`overrideDefensiveStat`) en `CalcDamageImpl`/`CalcDamageEx` (Foul Play, Body Press, Psyshock, Psystrike,
Secret Sword) compatibles con Tera/Stellar/Z/Max; (4) soporte/curas: Purify, Strength Sap, Core
Enforcer + `gastroacid` + movimiento Gastro Acid, Tidy Up, Mortal Spin, Take Heart, Jungle Healing,
Lunar Blessing, Life Dew, weather heals (Synthesis/Morning Sun/Moonlight/Shore Up), Growth, Poltergeist,
Clangorous Soul, Fillet Away, Floral Healing, Heal Pulse; (5) Spectral Thief; (6) movimientos simples
L2: Brine, Venoshock, Lash Out, Retaliate, Synchronoise, Psych Up, Spite. Sin romper los 129 tests
previos y dejando la rama verde y limpia.

**Architecture:** Sin cambios en la cola de turnos. Se amplían:
- **Datos:** `MoveData`/`moves.json` con `overrideOffensivePokemon`, `overrideOffensiveStat`,
  `overrideDefensivePokemon`, `overrideDefensiveStat`, `stealsBoosts`, `pseudoWeather` (exportados en
  `build_data.mjs` y validados con listas exactas en `check_data.mjs`).
- **Estado:** `BattlePokemon` gana `boundTrapMove`/`boundTrapSourceSide`/`boundTrapSourceTeam`
  (volátil `trapped` ligado al `trapper` en individuales), `octolockMove`/`octolockSourceSide`/
  `octolockSourceTeam`, `noRetreat`, `gastroacid`, `statsLoweredThisTurn` y `sideFaintedLastTurn`
  (espejo por Pokémon de `Battle::faintedLastTurn[side]` para Retaliate). `Battle` gana
  `fairyLockTurns`, `faintedThisTurn[2]` y `faintedLastTurn[2]`. Todo se limpia en
  `ClearSwitchVolatiles` (salvo `sideFaintedLastTurn`, que es estado de lado sincronizado en
  `FinishTurn`) y los activos iniciales arrancan con `activeTurns = 1` como Showdown.
- **Trapping:** `AddBoundTrap`/`CanSourceTrap`/`ReleaseBoundTrapsFrom` (equivalente a
  `addVolatile("trapped", source, move, "trapper")` + `clearVolatile` del trapper),
  `IsBoundTrapped(side)`, `BindingMove(side)`, `IsSwitchBlockedByTrap(side)` (bound + Octolock +
  No Retreat + Fairy Lock; inmunidad Ghost con tipos actuales/Tera). `IsValidSwitchChoice` acepta
  `forced` para que reemplazos y pivotes no se bloqueen; sólo el cambio voluntario se bloquea.
  Octolock tiene residual propio (orden 14) y Fairy Lock es pseudo-clima de duración 2 (residual sin
  orden, sin `onEnd`).
- **Habilidades suprimidas:** `EffAbility(p)` devuelve vacío si `p.gastroacid`; se usa en todos los
  chequeos de habilidad de `CcBattle.cpp` (daño, inmunidades, velocidad, entrada, residuales,
  estados, curas...). Core Enforcer añade `gastroacid` en `onHit`/`onAfterSubDamage` si el objetivo
  no entró este turno y ya no tiene movimiento pendiente (`!newlySwitched && !pendingMove`).
- **Daño:** `CalcDamageImpl` elige stats/etapas base según overrides (Foul Play: defensor; Body Press:
  Def del usuario; Psyshock/Psystrike/Secret Sword: Def del defensor) manteniendo los modificadores
  del usuario para ataque y los de la stat defensiva elegida para defensa, con crítico ignorando
  etapas negativas ofensivas/positivas defensivas de la stat usada. `onBasePower` de Knock Off,
  Brine, Venoshock, Lash Out y Retaliate al final de la cadena de potencia.
- **ResolveAction:** `onTry` (No Retreat repetido, PS bajo en Clangorous Soul/Fillet Away,
  Poltergeist sin objeto), `TryImmunity` (Octolock Ghost, Synchronoise tipos compartidos), robo de
  etapas al inicio del bloque dañino (Spectral Thief), `onHit` dentro del bucle de golpes (Jaw Lock,
  Thousand Waves, Incinerate, Pluck/Bug Bite) más el `onHit` de Spirit Shackle en su secundario,
  `onAfterHit` tras el bucle (Knock Off, Thief/Covet, Stone Axe/Ceaseless Edge, Core Enforcer,
  Fell Stinger), `onAfterSubDamage` en `ApplySubstituteDamage` (Core Enforcer, Stone Axe,
  Ceaseless Edge), y manejadores de estado específicos (trapping, Trick/Switcheroo, Corrosive Gas,
  Purify, Strength Sap, Tidy Up, Take Heart, Jungle/Lunar Blessing, weather heals, Floral/Heal Pulse,
  Clangorous/Fillet, Psych Up, Spite, Fairy Lock).
- **Eventos:** `EventType::Item` y `EventType::ClearPositiveBoost`; se reutilizan `Volatile`,
  `Activate` y `Damage`/`Heal`/`StatusCured`/`Failed` con textos nuevos (`noitem`, `weak`,
  `noretreat`, `corrosivegas`, `noeffect`...).

**Spec:** `docs/superpowers/specs/2026-12-22-m1l-volatiles-movimientos.md` (§4.3, §5.8, §7.3, §7.4,
§8.2, §10 M1l-f, Apéndice A).

## Global Constraints

- Rama `feat/m1l-f-soporte` (worktree `.worktrees/m1l-f-soporte`), base `main` `941d8f6`; sin
  push/merge ni tocar el working tree principal.
- C++20 estándar sin headers UE; RNG solo por `IBattleRng` (`ScriptedRng` + `rng.Empty()` en cada
  bloque nuevo); sin CAP/Custom; no romper los 129 tests/8.275 comprobaciones previas; `check_data`
  OK; `probe.cjs` completo sin errores; `git status` limpio.
- Reglas verificadas en fuente y con batallas reales de Showdown 0.11.11 (RNG guionizado, sin
  empates de velocidad en las sondas). No se pisan movimientos de otras slices en vuelo (M1l-b/c/d/e):
  ni trampas parciales/Leech Seed/Taunt/Encore, ni BP 0/Fling, ni Rest/Wish/Heal Bell, ni pivotes.
- Campos nuevos documentados para serialización M1n-a y con nombres propios para no chocar con
  M1l-b (`boundTrap*`, `octolock*`, `noRetreat`, `gastroacid`, `statsLoweredThisTurn`,
  `sideFaintedLastTurn`; `fairyLockTurns`, `faintedThisTurn`, `faintedLastTurn`).

## Review Focus

- Orden exacto de Showdown: `onTry` antes de Protect/precisión; `TryImmunity` antes de precisión;
  robo de etapas de Spectral Thief antes del daño; `onHit` antes de selfDrops/secundarios y aunque el
  objetivo caiga; `onAfterHit` tras Daño real y sólo si el usuario vive; `onAfterSubDamage` sólo si
  el golpe lo absorbe el sustituto; Knock Off x1.5 también contra sustituto pero sin quitar objeto.
- RNG: tiradas consumidas en precisión (100) / crítico / randomizer / secundarios incluso cuando el
  golpe va al sustituto o debilita; Poltergeist sin objeto y Mean Look/Octolock inmunes no consumen;
  Spirit Shackle consume `Random(100)` del secundario aunque el objetivo caiga; Stone Axe/Ceaseless
  Edge consumen la tirada del secundario vacío.
- Trapping: fuente activa y viva; liberación silenciosa al salir/debilitarse; Ghost (también Tera
  Ghost) inmune; Fairy Lock dura 2 (residual sin orden) y atrapa el turno siguiente; No Retreat no se
  autoatrapa si ya hay `trapped`; Octolock con `activeTurns == 0` se elimina sin tick.
- Overrides: Foul Play usa stats/etapas del defensor pero modificadores del usuario (Huge Power,
  Choice Band, quemadura); Body Press usa Def del usuario y modificadores de `ModifyAtk` del usuario;
  Psyshock/Psystrike/Secret Sword usan Def del defensor (Fur Coat, nieve, Eviolite; no Assault Vest)
  y siguen siendo Especiales (STAB, quemadura, Light Screen). Crítico ignora etapas negativas
  ofensivas y positivas defensivas de la stat usada. Tera/Stellar/Z/Max no arrastran overrides.
- Gastro Acid: suprime la habilidad en todos los chequeos; Core Enforcer no suprime si el objetivo
  entró este turno o aún no ha actuado; funciona tras sustituto.
- `IsValidSwitchChoice` no bloquea reemplazos ni pivotes; `faintedLastTurn` se promociona al final
  del turno (Retaliate) y `statsLoweredThisTurn` se marca en `ApplyBoosts` y se resetea cada turno.

## As-built

### Hecho (verde: 135 tests, 8.693 comprobaciones, 0 fallos; `probe.cjs` 782 escenarios con 63
`m1lf_*`; `check_data` OK)

- **Datos:** `overrideOffensivePokemon` (`foulplay`), `overrideOffensiveStat` (`bodypress`),
  `overrideDefensiveStat` (`psyshock`, `psystrike`, `secretsword`), `overrideDefensivePokemon` (vacío),
  `stealsBoosts` (`spectralthief`), `pseudoWeather` (`fairylock`); checks en `check_data.mjs`.
- **Overrides de stats:** Foul Play 55 (109 con +2 Atk; 164 crítico con +2 Atk/+2 Def), Body Press
  86 (128 Choice Band, 43 quemado, 170 Huge Power/Def+2), Psyshock 64, Psystrike 81, Secret Sword 90;
  Psyshock ignora Reflect y Assault Vest, lo reducen Light Screen/Fur Coat/Eviolite/nieve; Tera
  Psíquico/Stellar 86 en Psyshock, Tera Lucha 128 en Body Press, Tera Siniestro 82 en Foul Play.
- **Trapping familiar:** Mean Look/Block/Spider Web (Protect sólo bloquea Spider Web; Ghost y
  sustituto fallan), Jaw Lock (43; ambos atrapados; vs Ghost sólo el usuario; KO no atrapa), Spirit
  Shackle (61 a Pikachu + trap; Normal inmune; KO no atrapa), Thousand Waves (48; Flying/Levitate
  inmunes; Ghost recibe daño sin trap; sustituto bloquea), Octolock (residual -1 Def/-1 SpD, Ghost
  inmune sin tirada, repetido falla, limpieza silenciosa al salir la fuente), No Retreat (+1 a los 5
  y `noretreat`; falla repetido; ya atrapado sólo sube stats; Ghost no queda atrapado), Fairy Lock
  (duración 2, repetir falla, Ghost inmune, atrapa el turno siguiente; no bloquea reemplazos/pivotes).
  API: `IsBoundTrapped`, `BindingMove`, `IsSwitchBlockedByTrap`.
- **Objetos:** Knock Off (52 con objeto / 35 sin objeto / 52 al sub / quita aun KO / no quita si el
  usuario cae por Casco Dentado), Trick/Switcheroo (intercambio, un lado vacío, ambos vacíos falla,
  reset de `choiceLockSlot` y bloqueo Choice posterior, sustituto bloquea), Thief/Covet (33;
  no roban si el usuario lleva objeto; KO roba), Corrosive Gas, Incinerate (22, KO quema igual; no
  quema Restos), Pluck/Bug Bite (roba y come Sitrus +43), Fell Stinger (+3 Atk si debilita),
  Stone Axe/Ceaseless Edge (35 + Stealth Rock/Spikes; también contra sub y KO; Sheer Force lo anula).
- **Soporte:** Purify (+88 a Mew con 50 PS; falla sin estado), Strength Sap (cura Atk con etapas del
  objetivo; falla a -6; Clear Amulet bloquea bajada pero cura), Core Enforcer + `gastroacid` +
  Gastro Acid (Levitate suprimido: Earthquake 74), Tidy Up (quita sub de ambos y Spikes/trampas de
  ambos lados; +1 Atk/+1 Vel; falla si no limpia y topes), Mortal Spin (17 + psn 29/turno + limpia
  trampas propias; también tras sub), Take Heart, Jungle Healing/Lunar Blessing (+44 y cura estado),
  Life Dew (+44), Synthesis/Morning Sun/Moonlight (Blissey 330: +165 normal/umbrella, +220 sol, +82
  lluvia/arena/nieve), Shore Up (+220 en arena), Growth (+2/+2 en sol; +1/+1 con Utility Umbrella),
  Floral Healing (+118 a Snorlax; 66.7 % en Grassy Terrain), Heal Pulse (+118; +176 con Mega
  Launcher), Poltergeist (sin objeto falla sin RNG; `Activate` antes del sub; 83 a Pikachu),
  Clangorous Soul (118, 61, 4; falla por PS bajo o sin subidas), Fillet Away (88, 1; mismas reglas),
  Spectral Thief (68 con +2 Atk robado; inmune vs Normal sin RNG; atraviesa sustituto), Brine (12/23),
  Venoshock (23/45), Lash Out (98 mismo turno con Growl; 42 si no), Retaliate (85 el turno tras un
  debilitamiento; 43 después), Psych Up (8 etapas + focusenergy + G-Max Chi Strike), Spite (-4 PP del
  último movimiento), Synchronoise (42 vs Exeggutor; inmune vs Snorlax).
- **Eventos:** `Item`, `ClearPositiveBoost`; `Volatile`/`Activate` según README.
- **Docs:** README (sección M1l-f, contadores y notas de pendientes/fusión) y este plan.

### Pendiente / notas para el merge

- **Sappy Seed:** daña (100 BP, 90 acc) pero su `onHit` añade Leech Seed (M1l-b): no se implementa
  para no dejar un Leech Seed a medias; al fusionar M1l-b añadir `onHit` (si el objetivo no es
  Planta y sigue vivo, aplicar `leechSeed`).
- **M1l-b merge:** unificar `IsBoundTrapped`/`IsSwitchBlockedByTrap` en `IsTrapped(side)` añadiendo
  `partiallytrapped` a la regla; `boundTrap*`/`octolock*` son estados independientes de
  `partialTrap*`. Rapid Spin/Mortal Spin ya quitan `leechSeed`/`partialTrap*` (código de M1l-a) y
  ahora usan `ApplySubstituteDamage` → `ApplyAfterSubDamageHooks`.
- **No modelado (documentado en README):** Sticky Hold/Unnerve/Klutz/Big Root en Strength Sap,
  `cantsuppress`, `lastItem`, `staleness`, escudos tipo Ability Shield, Turno/Gravedad; Mortal Spin
  con Sheer Force contra sustituto no omite la limpieza; Poltergeist no incluye el nombre del objeto
  en el evento; `TakeDamage`/`TakeItem` de habilidades no modeladas.
- **Tera de overrides en probe:** verificado en tests C++ (`SetTeraChoice`), no como escenario
  `m1lf_*` (las sondas `m1k_*` ya cubren Tera en `gen9nationaldexag`).
- **L3 fuera:** resto de `onBasePower`/`onTry`/`onHit` de §8.2 (Fickle Beam, Shell Side Arm,
  Collision Course/Electro Drift, Polen Puff aliado, Tea Time, Stuff Cheeks, etc.), movimientos de
  carga, Transform, Metronome, habilidades/objetos no modelados.
