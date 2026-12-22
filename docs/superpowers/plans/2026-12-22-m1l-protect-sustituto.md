# M1l-a — Familia Protect/Endure y Sustituto (CellZeroCore)

**Goal:** Implementar en `CellZeroCore` (C++20 puro, individuales) la infraestructura de volátiles de
Gen 9 de la slice **M1l-a** de `docs/superpowers/specs/2026-12-22-m1l-volatiles-movimientos.md`:
familia **Protect** (Protect, Detect, Baneful Bunker, King's Shield, Spiky Shield, Obstruct, Burning
Bulwark, Silk Trap, Endure) con `stall` y efectos de contacto, **Feint** (`breaksProtect`, rompe
escudos y borra `stall`), **Sustituto** (coste 1/4 de PS, PS propio, bloqueo de golpes/estados,
`flags.bypasssub`, multi-golpe, retroceso/drenaje con daño capeado, `AfterSubDamage` de Rapid
Spin/Mortal Spin, interacción con Defog/bayas/Sash/Vidasfera) y el soporte de datos/eventos/API
necesario, fiel a Showdown 0.11.11 y sin romper los 96 tests previos. **M1l-b** (trampas parciales,
Leech Seed, Curse, Taunt/Encore/Disable/Torment/Imprison, Yawn, Perish Song, Destiny Bond) se deja
**pendiente y sin código a medias** (ver As-built).

**Architecture:** Sin cambios estructurales de la cola de turnos: se amplían `BattlePokemon`
(`subHp`, `protectKind`, `stallTurns`/`stallCounter`, `lastMoveId`, `activeTurns` y placeholders
`leechSeed`/`partialTrap*` para M1l-b), `MoveData` (`stallingMove`, `breaksProtect`, `nonGhostTarget`,
`protectFlag`, `bypassSub`) y `EventType` (`Volatile`, `Activate`), con `turnMoveResult = 3`
(NOT_FAIL) para movimientos bloqueados por escudo. `ResolveAction` añade, en el orden de Showdown:
`onPrepareHit` de `stall` (antes de inmunidades/precisión), bloqueo de escudo en `hitStepTryHit`
(prioridad 3, antes de habilidades `onTryHit` de prioridad 0, tipo y precisión) con efecto de contacto,
`hitStepBreakProtect` (tras precisión, antes del daño), `Endure` antes de Banda Focus en daño fijo y
normal, intercepción del sustituto en el bucle de golpes (`onTryPrimaryHit` prioritario: crítico y
randomizer consumidos, daño capeado, retroceso/drenaje/`AfterSubDamage`, self y secundarios self) y
para movimientos de estado de objetivo rival (tras precisión, `Failed "substitute"` sin efectos),
creación de sustituto con coste `directDamage`, y Defog sin evasión contra sustituto. `ApplyEndOfTurn`
descuenta escudos (1 turno) y `stall` (duración 2) tras los residuales ordenados; `SwitchIn` limpia
todos los volátiles nuevos al salir y al entrar; `FinishTurn` mantiene el tri-estado de fallo e
incrementa `activeTurns`.

**Spec:** `docs/superpowers/specs/2026-12-22-m1l-volatiles-movimientos.md` (§1.3, §2, §3, §9.1, §9.4,
§10 M1l-a, §11, Apéndice A).

## Global Constraints

- Rama `feat/m1l-protect-sustituto` (worktree `.worktrees/m1l-volatiles`), base `main` `d2e9109`; sin
  push/merge ni tocar el working tree principal.
- C++20 estándar sin headers UE; RNG solo por `IBattleRng` (`ScriptedRng` + `rng.Empty()` en cada bloque
  nuevo); sin CAP/Custom; no romper los 96 tests/5.194 comprobaciones previas; `check_data` OK;
  `probe.cjs` completo sin errores al final; `git status` limpio.
- Reglas Showdown 0.11.11 verificadas en fuente (`dist/sim/battle-actions.js`, `battle.js`,
  `pokemon.js`, `dist/data/moves.js`, `conditions.js`) y con batallas reales (`gen9customgame`,
  `b.prng.random` guionizado, habilidad Run Away inerte en sondas):
  - **Protect/escudos:** bloquean si `(category !== "Status" || escudo.bloqueaEstado) && flags.protect`;
    bloquean estado: `protect` (Protect/Detect), `banefulbunker`, `spikyshield` (y `maxguard` fuera);
    no: `kingsshield`, `obstruct`, `burningbulwark`, `silktrap`; `endure` no bloquea. El bloqueo es
    anterior a precisión/crítico/daño/secundarios; `-activate` siempre «move: Protect». Efectos de
    contacto (flags.contact): Baneful Bunker `trySetStatus("psn")`, Burning Bulwark `trySetStatus("brn")`
    (el sol no impide quemar), Spiky Shield `damage(baseMaxhp/8)` (Magic Guard lo bloquea), King's
    Shield Atk −1, Obstruct Def −2, Silk Trap Vel −1; `trySetStatus` falla en silencio si ya hay estado o
    es inmune. `stall`: duración 2, contador 3→9→…→729 (tope), `Random(counter) < 1` en `onPrepareHit`
    solo si `stall` sigue activo; si falla borra `stall`, `-fail` y el movimiento cuenta fallido; primer
    uso sin RNG; tras un turno sin Protect-family `stall` expira (vuelve a 100 %). Endure (`onDamage`
    −10) deja el daño en `hp−1` antes que Banda Focus (que no se gasta) y se reactiva en cada golpe
    multi-hit (con 1 PS el daño queda en 0). Detect comparte volátil `protect` y `stall`.
  - **Feint / breaksProtect:** tras precisión e inmunidades rompe los 7 escudos (no Endure/Max Guard),
    emite `-activate Feint`, borra `stall`; si falla precisión o es inmune (p. ej. Normal vs Fantasma)
    no rompe.
  - **Sustituto:** falla (`-fail`, movimiento fallido) si ya hay sustituto (`move: Substitute`) o si
    `hp <= maxPS/4` o `maxPS === 1` (`[weak]`); coste y PS del sub = `floor(maxPS/4)` (Snorlax 235→177,
    sub 58; Mew 175→132, sub 43); `directDamage` sin disparar bayas/Sash ni marcar daño real; quita
    `partiallytrapped` al crearse. Contra el sub (salvo `target === source`, `flags.bypasssub` o
    Infiltrator no modelado): `getDamage` completo (inmunidad, crítico, randomizer; mensajes de
    crítico/efectividad incluidos), daño capeado al PS del sub, `-end Substitute` si llega a 0 o
    `-activate Substitute [damage]`; retroceso con el daño capeado, drenaje `ceil(daño*num/den)`,
    `AfterSubDamage` (Rapid Spin/Mortal Spin), self del movimiento y self de secundarios con sus
    `Random(100)`; sin daño al Pokémon real, sin Casco Dentado, sin secundarios sobre el objetivo, sin
    disparar `DamagingHit`; Vidasfera y `selfBoost` sí si el movimiento tuvo éxito; multi-golpe con
    tiradas de crítico/randomizer por golpe, rompe el sub y los golpes restantes pegan al Pokémon.
    Movimientos de estado de objetivo rival sin bypasssub: consumen precisión y fallan
    (`-fail` + `[still]`, sin efectos). Defog (bypasssub) limpia trampas sin bajar evasión contra sub.
    El sub no bloquea daño indirecto (quemadura/veneno/clima), movimientos propios ni efectos self; se
    pierde al cambiar sin `-end`.
- Datos: `build_data.mjs` exporta `stallingMove`, `breaksProtect` y `nonGhostTarget` en `moves.json`
  (11/5/1 movimientos; `flags` ya se exportaba completo); `check_data.mjs` valida las listas exactas;
  `CcData` carga esos campos y `flags.protect`/`flags.bypasssub` en `MoveData`.
- Sondas: 29 escenarios nuevos `m1l_*` en `probe.cjs` con dorados de Showdown real y `queueLeft` vacío
  (incluyen los `random(0,2)`/`random(1,3)` de `PRNG.shuffle` del residual de Showdown cuando hay
  `protect`+`stall` [+ psn/brn], que el motor no consume; los tests C++ usan colas sin esos shuffles).
- Documentación: `game/CellZero/README.md` (sección CellZeroCore y Datos) y este plan.

## Review Focus

- **Orden de `ResolveAction`:** `stall` (`onPrepareHit`) va después de `MoveUsed`/`onTry` y antes de
  Psychic Terrain y del bloqueo de escudo; el bloqueo de escudo va antes de habilidades `onTryHit`, tipo
  y precisión (sin consumir ninguna tirada); `breaksProtect` va tras precisión (no rompe si falla
  precisión o hay inmunidad de tipo); Endure se comprueba antes que Banda Focus; el coste del sustituto
  se aplica después de crear el volátil (`Volatile` start → `Damage` text `substitute`).
- **RNG exacto:** Protect exitoso no consume RNG; `stall` consume `Random(counter)` solo si existe;
  bloqueo por escudo no consume precisión/crítico/daño/secundarios; Feint [acc, crit, roll]; sub
  consume precisión + crítico + randomizer por golpe + secundarios/self; estado vs sub consume solo
  precisión; `Endure` no consume RNG; hojas de cola `rng.Empty()` en todos los tests nuevos.
- **`turnMoveResult`:** bloqueado por escudo = 3 (NOT_FAIL → `lastTurnMoveFailed=false`, Stomping
  Tantrum a 75 BP); Protect fallido por `stall` = fallido (150 BP); sub absorbido y estados bloqueados
  por sub = éxito (verificado en Showdown: `moveLastTurnResult=true` aunque se emita `-fail`, corrige la
  nota de §1.3 de la spec); fallo de Substitute (`substitute`/`weak`) = fallido.
- **Sustituto y daño:** retroceso/drenaje usan el daño capeado (Double-Edge 58 → retroceso 19; Draining
  Kiss 19 → cura 15; Giga Drain sobre sub de 5 → cura 3); el bloque final de drenaje/retroceso normal
  solo se aplica con `totalActual > 0`; multi-golpe crítico (Bullet Seed 5×25) rompe sub en el 3.º y pega
  con 4.º/5.º (177→127); Defog contra sub no baja evasión y falla si no limpia nada; Rapid Spin contra
  sub limpia Leech Seed/trampas/parcialmente atrapado y sube Vel +1; Sash no se consume al romper sub y
  sí en el golpe letal posterior; Sitrus no se dispara por el coste del sub pero sí en el `Update` de
  fin de turno.
- **Limpieza al cambiar:** `ClearSwitchVolatiles` en saliente y entrante (sub, protectKind, stall,
  lastMoveId, activeTurns, placeholders M1l-b) sin emitir eventos; no afecta a `swordBoostUsed` etc.
- **Eventos nuevos:** `Volatile` (start/end de escudos, stall, substitute, partiallytrapped) y
  `Activate` (`protect`, `feint`, `broken`, `substitute` con `value` = daño absorbido, `endure`); no
  rompen los eventos existentes ni los tests previos.

---

## As-built

- **Alcance implementado (M1l-a completo):**
  - `MoveData` (`CcData.h/.cpp`): `stallingMove`, `breaksProtect`, `nonGhostTarget`, `protectFlag`
    (`flags.protect`), `bypassSub` (`flags.bypasssub`).
  - Datos: `build_data.mjs` exporta `stallingMove`/`breaksProtect`/`nonGhostTarget` (y omite cadenas
    vacías en los campos exportados); `moves.json` regenerado solo con 17 claves añadidas (11
    `stallingMove`, 5 `breaksProtect`, 1 `nonGhostTarget`) y sin cambios/eliminaciones en el resto
    (comparado con `main`); `meta.json`/`natures.json` restaurados; `check_data.mjs` con los checks
    nuevos (listas exactas y referencias) y verde.
  - `BattlePokemon` (`CcBattle.h`): `subHp` (`-1` sin sub), `protectKind`, `stallTurns`,
    `stallCounter`, `lastMoveId`, `activeTurns`, `leechSeed`, `partialTrapTurns`, `partialTrapMove`,
    `partialTrapDivisor`, `partialTrapSourceSide`, `partialTrapSourceTeam` (estos seis + `lastMoveId`/
    `activeTurns` son preparación de M1l-b; se limpian al cambiar/entrar y se usan en los hooks de
    Rapid Spin/Substitute; pendientes de serializar en M1n-a). API nueva:
    `Battle::SubstituteHp(side)`. `EventType::Volatile` y `EventType::Activate` documentados en el
    header.
  - `ResolveAction`: `lastMoveId` se fija tras descontar PP; `onPrepareHit` de `stall` para los 9
    movimientos modelo de familia Protect/Endure (`IsModeledStallMove`; Max Guard/Mat Block fuera);
    bloqueo de escudo (`ShieldBlocksMove`, `Failed` silencioso de `ApplyStatus` con `silentFail=true`
    para Baneful/Burning); efecto de contacto (Spiky con `IndirectDamage "spikyshield"`, boosts con
    `ApplyBoosts`, veneno/quemadura con `ApplyStatus` silencioso); `breaksProtect` tras precisión;
    Endure antes de Banda Focus en daño fijo y normal; intercepción del sustituto en daño fijo y en el
    bucle de golpes (crítico/randomizer/eventos Crit-Effectiveness, `ApplySubstituteDamage` con
    retroceso/drenaje ceil/`AfterSubDamage`, self y secundarios self, `subHits` para `selfBoost` y
    Vidasfera; `ApplyLifeOrbRecoil` extraído); Defog sin evasión contra sub; rama de estado con
    `onTryHit` de Substitute (`substitute`/`weak`), bloqueo por sub (`Failed "substitute"`,
    `turnMoveResult=1`), creación de escudos/stall y de sustituto (coste y limpieza de
    `partiallytrapped`); `RunSpinCleanup` común para Rapid Spin/Mortal Spin (Leech Seed, trampas,
    `partiallytrapped`).
  - `ApplyEndOfTurn`: expiración de `protectKind` (1 turno) y `stall` (duración 2; borra contador) tras
    Speed Boost y antes del Update final. `FinishTurn`: `lastTurnMoveFailed` solo con
    `turnMoveResult == 2` e `activeTurns++` para activos no debilitados. `SwitchIn`: limpieza silenciosa
    de volátiles nuevos en saliente y entrante. `InitBattlePokemon`: reset de los campos nuevos.
- **Integración con main (`ae3ab33`, merge commit en esta rama):** la rama se rebasó por merge con
  main (M1g2, M1h2–M1h5, M1k no incluido, M1n-c y fixes de paridad) conservando ambos lados:
  `CalcDamageImpl`/`DmgMod`/bayas de resistencia de main se usan tal cual para calcular el daño de los
  golpes (también los absorbidos por el sustituto, que luego se capan); `RunUpdate` de main (objetos +
  curación onUpdate, en lugar del antiguo `TrySitrus`) se usa en `ApplyLifeOrbRecoil` y
  `ApplySubstituteDamage`; `ApplyStatus` unifica el parámetro `quiet` de main (usado por Baneful/Burning
  y por Flame/Toxic Orb); `ResolveAction` mantiene los hooks de objetos/habilidades de main (gemas,
  `runSecondaries` con Covert Cloak/King's Rock, `runDamagingHit`, `tryKeeMaranga`, `ApplyAfterMoveItems`,
  `RunUpdate`) y añade encima los de M1l-a en el orden de Showdown; `SwitchIn` limpia tanto los volátiles
  de objetos de main como los de M1l-a (`ClearSwitchVolatiles`); `ApplyEndOfTurn` conserva los residuales
  28/29/Micle de main y añade la expiración de escudos/`stall` antes del `RunUpdate` final; tests,
  `probe.cjs`, `README.md`, datos y validaciones conservan ambos bloques (main + M1l-a).
- **Pruebas:** **117 tests, 6.277 comprobaciones, 0 fallos** (109 de main + 8 M1l-a); tests nuevos M1l-a
  (`m1l_protect_stall_and_blocks`, `m1l_protect_family_contact_effects`,
  `m1l_protect_status_move_rules`, `m1l_feint_breaks_protect_and_resets_stall`,
  `m1l_substitute_cost_and_blocks`, `m1l_substitute_multihit_and_bypass`,
  `m1l_substitute_defog_rapidspin_and_switch`, `m1l_endure_and_stall_shared`) con `rng.Empty()` y los
  96 previos verdes. Incluyen los bordes verificados: PS 58/59, `maxPS === 1`, multi-golpe que rompe sub
  y golpea al Pokémon, Draining Kiss ceil 15, Giga Drain sobre sub de 5 (cura 3), Double-Edge retroceso
  19, Sash intacta al romper sub y consumida en el golpe letal, Sitrus en Update de fin de turno, Endure
  vs multi-hit, Endure antes de Sash, stall compartido Protect/Endure, Feint vs inmunidad de tipo y vs
  King's Shield, Stomping Tantrum tras Protect fallido (113) y tras bloqueo (144), Defog contra sub,
  Rapid Spin contra sub y contra Pokémon con `leechSeed` vía `Mutable`, limpieza al cambiar.
- **Sonda:** **29 escenarios `m1l_*` nuevos (663 en total: 634 de main + 29 M1l-a)**, ejecución completa
  OK y `queueLeft` vacío en todos los `m1l_*` (los 4 `queueLeft` preexistentes de `howl_allies`,
  `bullet_seed`, `double_iron_bash_ko`, `bullet_seed_ko` no se tocan). Escenarios: `m1l_protect_stall_rng`,
  `m1l_protect_spiky`, `m1l_protect_spiky_magicguard`, `m1l_protect_baneful`,
  `m1l_protect_kingshield`, `m1l_protect_obstruct`, `m1l_protect_silktrap`,
  `m1l_protect_burningbulwark`, `m1l_protect_vs_status`, `m1l_feint_breaks_protect`,
  `m1l_stomping_after_protect_block`, `m1l_sub_cost`, `m1l_sub_already_fails`, `m1l_sub_weak`,
  `m1l_sub_psychic`, `m1l_sub_bulletseed`, `m1l_sub_bulletseed_break`, `m1l_sub_twave`,
  `m1l_sub_hypervoice`, `m1l_sub_flamecharge`, `m1l_sub_closecombat`, `m1l_sub_doubleedge`,
  `m1l_sub_gigadrain`, `m1l_sub_rapidspin_seed`, `m1l_defog_vs_sub`, `m1l_sub_switch_clear`,
  `m1l_sub_sash_break`, `m1l_endure_low_level`, `m1l_endure_multihit`.
- **Dorados verificados contra Showdown 0.11.11 (y reproducidos en tests C++):** Protect vs Tackle
  bloqueado (Mew 175, `stall{counter:3,duration:1}` tras residual, sin tiradas); Protect consecutivo
  `Random(3)=0` → counter 9; siguiente `Random(9)=8` falla → `-fail`, stall borrado, Tackle 25 (Mew 150),
  `lastMoveLastTurnResult=false`; Spiky 29 (235→206), Magic Guard 235; Baneful psn 235→206; Burning brn
  235→221; King's/Obstruct/Silk Atk−1/Def−2/Spe−1; Protect bloquea Toxic sin tirada; King's Shield deja
  pasar Toxic (`acc 0`, Mew tox 165; tox 145/115 en residuales siguientes); Spiky bloquea WoW sin tirada;
  Feint [acc 0, crit 23, roll 15] → Mew 156 (`-activate Mew move: Feint`), sin stall, siguiente Protect
  sin tirada; Stomping Tantrum tras Tackle bloqueado 144 (75 BP), tras Protect fallido propio 113 (150
  BP); sub Snorlax 177/sub 58; Psychic vs sub [0,23,15,0] sub 58→10 (48), sin bajar SpD; Bullet Seed
  2×14 sub 58→30; Bullet Seed 5×25 crítico sub 58→33→8→break y Snorlax 177→127; Thunder Wave vs sub
  [0] `-fail`; Hyper Voice sub intacto y Snorlax 145; Flame Charge sub 58→30 y Mew Spe +1; Close Combat
  rompe sub y Mew Def/SpD −1; Double-Edge rompe sub y Mew 156 (retroceso 19); Giga Drain sub 58→31 y
  Mew 150→164; Leech Seed en Mew + Rapid Spin contra sub quita seed, sub 58→30 y Mew Spe +1; Defog
  limpia Spikes de p2 contra sub sin bajar evasión y falla al repetir; Sash: Mew +6 Tackle rompe sub
  (Snorlax 235, Sash intacta) y Double-Edge letal deja Snorlax 1 y Mew 98; Endure Mew L5 26 PS vs
  Tackle roll 0 sobrevive a 1 PS, multi-hit Bullet Seed 2 golpes activa Endure 2 veces, y Endure +
  Sash a PS lleno deja la Sash intacta.
- **Decisiones / divergencias documentadas:**
  - Verificado en Showdown 0.11.11: un movimiento de estado de objetivo rival sin `bypasssub` absorbido
    por el sustituto emite `-fail` + `[still]` pero `moveThisTurnResult` queda **true** (la spec §1.3
    decía false). El motor sigue al oráculo: `turnMoveResult = 1` (no fallido).
  - `Baneful Bunker`/`Burning Bulwark` usan `ApplyStatus(..., silentFail=true)` (equivalente a
    `trySetStatus`): sin evento `Failed` si el atacante ya tiene estado o es inmune (Acero/Fuego/…).
  - Showdown consume `PRNG.shuffle` en residuales con handlers empatados (`protect`+`stall` →
    `random(0,2)`; con psn/brn además → `random(1,3)`); el motor no lo consume. Las sondas incluyen esos
    raws al final del turno para dejar `queueLeft` vacío; los tests C++ usan colas sin ellos.
  - El coste del sustituto emite un `Damage` con `text="substitute"` como traza del motor (Showdown no
    dispara el evento `Damage`); no marca `hurtThisTurn` ni dispara bayas/Sash/Endure.
  - Los `-end` silenciosos de escudos/`stall` al expirar y de `partiallytrapped` al crear el sub son
    eventos `Volatile` del motor (Showdown no emite mensaje en los primeros).
  - Al cambiar no se emiten eventos de limpieza (silencioso, como `clearVolatile` para el sub).
  - `maxguard` y `matblock` traen `stallingMove` en datos pero no se modelan (M1k/L3): no añaden `stall`
    ni escudo.
- **Pendiente (no iniciado, sin código a medias):** **M1l-b** completa (trampas parciales Bind/Wrap/
  Fire Spin/Whirlpool/Sand Tomb/Magma Storm/Thunder Cage/Infestation/Snap Trap/Clamp con duración
  `Random(5,7)` y residual orden 13; Leech Seed residual 8; Curse Fantasma/no-Fantasma; Taunt/Encore/
  Disable/Torment/Imprison con `OverrideAction`, prioridades `BeforeMove` 5/7/4 y legalidad de
  elección; Yawn residual 23; Perish Song residual 24; Destiny Bond; Struggle si no hay movimiento
  legal). Quedan ya preparados los campos (`leechSeed`, `partialTrap*`, `lastMoveId`, `activeTurns`),
  su limpieza al cambiar y los hooks de Rapid Spin/Mortal Spin/Substitute, pero faltan los movimientos,
  residuales, `BeforeMove` y tests/sondas. También quedan fuera: Max Guard/Mat Block, Unseen Fist/
  Infiltrator/Protective Pads, pantallas de lado rompibles por Feint y el resto de lotes M1l-c..g.
- **Ficheros tocados:** `game/CellZero/Source/CellZeroCore/CcBattle.h/.cpp`, `CcData.h/.cpp`,
  `game/CellZero/Data/moves.json`, `game/tools/build_data/build_data.mjs`, `check_data.mjs`,
  `game/tools/parity/probe.cjs`, `game/tools/core_tests/tests.cpp`, `game/CellZero/README.md` y este plan.
- **Verificación final (tras integrar main `ae3ab33`):** `.\game\tools\core_tests\build.ps1` (117 tests,
  6.277 comprobaciones, 0 fallos); `node game\tools\build_data\check_data.mjs` OK; `node
  game\tools\parity\probe.cjs` completo OK (663 escenarios, 29 `m1l_*`); `git status` limpio.
