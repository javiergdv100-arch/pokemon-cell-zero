# M1g3 — Habilidades L2 (CellZeroCore)

**Goal:** Implementar en `CellZeroCore` las 107 habilidades del lote L2 de la matriz
(`docs/superpowers/specs/2026-12-22-m1-matrix-habilidades.md`): 19 de daño/stats (A), 49 de
inmunidades/estados/contacto/residuales (B), 12 de prioridad/precisión/RNG de turno (C) y 27 de
boosts/entrada/velocidad/objetos (D), fieles a Showdown 0.11.11 en individuales, sin romper los 109 tests
previos (6.054 comprobaciones).

**Architecture:** Se amplían los puntos existentes (`CalcDamageImpl`, `ResolveAction`, `ApplyStatus`,
`ApplyBoosts`, `ApplyEntryAbility`, `RunUpdate`, `ApplyEndOfTurn`, `EffectiveSpeed`, `Step`) con los
hooks que faltaban, sin montar un bus de eventos genérico:

- **Daño/stats:** `FieldMods.analyticActive`; `EffectiveWeightHg` (Heavy/Light Metal/Float Stone);
  contacto efectivo (`Long Reach`, Punching Glove, Klutz); `MoveTypeEffectiveness` (Scrappy/Mind's Eye);
  pipeline de `ModifyAtk/SpA/Def/SpD` y `BasePower`/`ModifyDamage` con Auras/Ruin/Punk Rock/Sheer
  Force/Supreme Overlord/Reckless/Stakeout/Orichalcum; `hasSheerForce` transitorio en la copia de
  `MoveData`; Sheer Force/Stench/Serene Grace en `runSecondaries` y `self.boosts`; `MoveData.wind` y
  `MoveData.heal` (flags ya presentes en `moves.json`, parseados en `CcData` y validados en
  `check_data.mjs`).
- **Inmunidades/estados/contacto:** `ApplyStatus(target, st, quiet, sourceSide, effectId, effectKind)` con
  Corrosion, Leaf Guard, Flower Veil, Synchronize y Poison Puppeteer antes de la Baya Ziuela; `onTryHit`
  con Flash Fire (flag `flashFire`), Wind Rider, Overcoat y Good as Gold; `runDamagingHit` ampliado con el
  orden de Showdown (order 1 Rough Skin/Iron Barbs/Aftermath/Innards Out → order 2 Rocky Helmet → resto →
  Poison Touch/Toxic Chain) y daño de habilidad vía `IndirectDamage` (Magic Guard, Banda Focus, Faint y
  `OnAnyFaint`); `Berserk`/`Anger Shell` en AfterMoveSecondary con bloqueo de bayas curativas en el Update
  del golpe; `OnAnyFaint`/`OnSourceAfterFaint` (Soul-Heart, Moxie, Chilling/Grim Neigh, Beast Boost, sin
  boost si el KO cierra el combate); `Liquid Ooze` en drenaje; `Poison Heal`, `Bad Dreams`, `Moody` y
  `Slow Start` en residual 28/2; `Steadfast` al flincar.
- **Boosts/entrada/objetos:** `ApplyBoosts` reescrito como boost() de Showdown (ChangeBoost
  Contrary/Simple → tope ±6 → TryBoost Guard Dog/Clear Amulet/Flower Veil/Big Pecks/Hyper Cutter/Clear
  Body/White Smoke/Full Metal Body/Keen Eye/Illuminate/Mind's Eye/Own Tempo/Inner Focus/Oblivious/Scrappy/
  Mirror Armor → AfterEachBoost Defiant/Competitive → AfterBoost Adrenaline Orb/Rattled/Mirror Herb/
  Opportunist); Unaware en `CalcDamage` y precisión; Download, Pressure, Air Lock/Cloud Nine
  (`EffectiveWeather()`), Klutz (`ItemActive()` en todos los handlers y `hasItem`), Unnerve
  (`OpponentUnnerve`), Unburden, Quick Feet y Slow Start.
- **Prioridad/precisión/RNG:** `MovePriority` ampliado (Grassy Glide, Prankster, Gale Wings, Triage);
  bloqueo Armor Tail/Dazzling/Queenly Majesty tras gastar PP y sin RNG; inmunidad Prankster vs Siniestro;
  FractionalPriority con semántica de reemplazo (Stall → Quick Draw con Random(10) → Quick Claw/Custap);
  `ModifyAccuracyChain` ordenado por prioridad/velocidad con Wonder Skin, Tangled Feet y objetos; No Guard
  (también en multiaccuracy); ignoreEvasion de Keen Eye/Illuminate/Mind's Eye.

**Spec:** `docs/superpowers/specs/2026-12-22-m1-matrix-habilidades.md` (Lotes A–D L2, §4.1–4.4, §5–§7).

## Global Constraints

- Rama `feat/m1g3-habilidades-l2` (worktree `.worktrees/m1g3-habilidades-l2`), sin push ni merge; el
  working tree principal no se toca.
- C++20 puro sin headers de UE; RNG solo por `IBattleRng`; sin CAP/Custom; no romper los 109 tests / 6.054
  comprobaciones previas; `check_data.mjs` OK; `probe.cjs` completo sin errores; `git status` limpio.
- Habilidades L2 (107 ids exactos):
  - A (19): `analytic aurabreak beadsofruin darkaura fairyaura heavymetal lightmetal longreach
    orichalcumpulse punkrock reckless serenegrace sheerforce stakeout stench supremeoverlord swordofruin
    tabletsofruin vesselofruin`.
  - B (49): `aftermath angerpoint angershell baddreams beastboost berserk chillingneigh corrosion
    cottondown damp effectspore flamebody flashfire flowerveil goodasgold gooey grimneigh innardsout
    ironbarbs justified leafguard lingeringaroma liquidooze moody moxie mummy overcoat poisonheal
    poisonpoint poisonpuppeteer poisontouch rattled roughskin sandspit shielddust soulheart stamina
    static steadfast steamengine sturdy synchronize tanglinghair toxicchain toxicdebris wanderingspirit
    watercompaction weakarmor windrider`.
  - C (12): `armortail dazzling galewings gorillatactics noguard prankster queenlymajesty quickdraw
    stall tangledfeet triage wonderskin`.
  - D (27): `airlock bigpecks clearbody cloudnine competitive contrary defiant download fullmetalbody
    guarddog hypercutter illuminate keeneye klutz mindseye mirrorarmor opportunist pressure quickfeet
    scrappy simple slowstart truant unaware unburden unnerve whitesmoke`.
- Reglas de Showdown 0.11.11 verificadas en fuente (`abilities.js`, `conditions.js`, `items.js`,
  `battle.js`, `battle-actions.js`, `battle-queue.js`, `pokemon.js`, `field.js`) y con ejecuciones reales
  de `probe.cjs`: orden de `DamagingHit` (order 1 → Rocky Helmet → resto → source), `AfterSetStatus`
  (Synchronize/Poison Puppeteer antes de Lum), `boost()` completo, Sheer Force (borra secundarios/self,
  omite AfterMoveSecondary/Self, mantiene King's Rock y el +1,3), inmunidad Prankster vs Siniestro,
  quirk de Protective Pads del objetivo en Poison Touch, `hasItem` respeta Klutz (Botas/rocas/semillas),
  `boost()` no aplica sin rivales vivos, Knock/OHKO/DragOut/Tailwind/yawn fuera de L2.
- Sondas `m1g3_*` en `probe.cjs` con colas estáticas exactas derivadas de Showdown real (incluyendo los
  `random(0,2)` de `shuffle` que el motor no consume); sin empates de velocidad en tests C++ (o con el
  desempate `Random(2)` explícito en la cola); `Run Away` como habilidad inerte; scripts auxiliares en
  `C:\Users\Javier\AppData\Local\Temp\opencode`.
- TDD: tests C++ primero (rojo) → implementación → verde; `ScriptedRng` + `rng.Empty()` en cada bloque
  nuevo; tests al final de `tests.cpp` antes de `int main`.

## Review Focus

- Orden exacto en `CalcDamageImpl`: `ModifyAtk/SpA` (Hustle directo, habilidades prio 5, Gorilla 1,
  Choice 1, Ruin 0; Flash Fire/Orichalcum/Stakeout/Slow Start), `Def/SpD` (clima directo, Fur Coat/Marvel
  Scale/Sword/Beads 0, Eviolite 2, Chaleco 1), `BasePower` (Technician 30 → Iron Fist/Reckless/Punching
  Glove 23 → Steely 22 → Tough Claws/Sand Force/Sheer Force/Supreme Overlord/Analytic 21 → Auras 20 →
  Sharpness/Strong Jaw/Mega Launcher/Flare/Toxic 19 → Dry Skin 17 → Muscle/Wise 16 → tipo/orbes 15 → gema
  14 → Punk Rock 7 → terreno 6 → movimiento 0), `ModifyDamage` (velocidad, subOrder, Punk Rock recibido,
  bayas/Vidasfera/Cinta Experto con Klutz).
- `ApplyBoosts`: ChangeBoost antes del tope; TryBoost sobre deltas capados; Guard Dog antes que Clear
  Amulet; Mirror Armor refleja solo negativos con source rival, source = portador y `moveId="mirrorarmor"`
  (no rebota); Defiant/Competitive por stat bajada solo con source rival y delta real <0; AfterBoost lee el
  objeto tras TryBoost (Adrenaline `atk === 0` vs ausente, Rattled); Opportunist/Mirror Herb ignoran
  `opportunist`/`mirrorherb`; sin rivales vivos no hay boosts.
- `DamagingHit`: se dispara aunque el portador caiga o el combate acabe; orden order 1 → Casco → resto →
  source; Rough Skin/Aftermath/Innards Out/Liquid Ooze/Bad Dreams por `IndirectDamage` (Magic Guard, Banda
  Focus Random(10), Faint + `OnAnyFaint`, CheckWinner); Innards Out usa el daño real acumulado del
  movimiento; Damp anula Aftermath; Effect Spore sin tirada si el atacante es inmune a polvo
  (Planta/Overcoat/Gafas); Static/Flame Body/Poison Point/Poison Touch/Toxic Chain consumen Random(10)
  aunque el estado falle; Shield Dust/Covert Cloak filtran antes de Random(100); Berserk/Anger Shell
  bloquean bayas curativas en el Update del golpe y disparan antes de comerlas; Sheer Force omite
  AfterMoveSecondary/Self (pero no DamagingHit).
- `ApplyStatus`: Corrosion solo salta inmunidad de tipo psn/tox (no habilidades); Leaf Guard con sol
  efectivo; Flower Veil solo con source existente y distinto; Synchronize/Poison Puppeteer antes de Lum;
  Lum cura estado y confusión; Unnerve/Klutz bloquean la baya; `StatusApplied` lleva moveId/otherSide.
- `EffectiveWeather()`: Air Lock/Cloud Nine suprimen todos los efectos (daño/cura de clima, velocidad,
  precisión Thunder/Hurricane/Blizzard, inmunidad a congelación, Solar Power/Orichalcum, Hydration, Sand
  Veil/Snow Cloak) sin tocar `weather`/`weatherTurns` (la duración baja y el clima vuelve al salir).
- `Klutz`: `ItemActive()` en todos los handlers de objeto y en los checks de tenencia (`hasItem` de
  Showdown respeta `ignoringItem`): Choice, Chaleco, Mineral, bayas, Restos, Vidasfera, Casco, Banda
  Focus/Sash, Cinta Experto, Botas Ligeras, rocas de clima, semillas, Light Clay, Terrain Extender,
  Utility Umbrella, Gondola, etc. Acrobatics sigue viendo el objeto.
- `Quick Draw`/Stall/Quick Claw/Custap: FractionalPriority como reemplazo (no suma) y orden de tiradas
  p1→p2; Quick Draw solo movimientos no Estado; `MovePriority` modificada se usa en orden, Psychic Terrain
  y Armor Tail (sin fraccional).
- `No Guard`/`Tangled Feet`/`Wonder Skin`: sin tirada de precisión cuando corresponde; Wonder Skin fija 50
  antes de encadenar modificadores; Unaware ignora etapas de precisión/evasión; Mind's Eye no bloquea
  Intimidate.
- `Unaware`, `Pressure` (1 PP extra solo si apunta al rival con Pressure; no autoobjetivo/foeSide),
  `Gorilla Tactics` (Atk ×1,5 y bloqueo de ranura como Choice), `Unnerve` (bayas), `Unburden` (consumo de
  objeto → ×2 Vel; se limpia al cambiar), `Quick Feet` (×1,5 y sin /2 por parálisis), `Slow Start` (5
  turnos), `Truant` (alternancia).
- Datos: `MoveData.wind/heal` y counts 17/36 en `check_data`; sin regenerar JSON (los flags ya estaban en
  `moves.json`).

## As-built

### Hecho

- **Las 107 habilidades L2 implementadas** (ninguna omitida de la lista): 19 A, 49 B, 12 C y 27 D, con
  `scrappy` completo (Intimidate + Normal/Lucha vs Fantasma).
- **Datos:** `CcData.h/.cpp` añaden `MoveData.wind`, `MoveData.heal` y el flag transitorio
  `MoveData.sheerForceActive`; `check_data.mjs` valida `flags.wind` (17) y `flags.heal` (36) y movimientos
  de referencia (Gust, Blizzard, Giga Drain, Recover). No se regeneró ningún JSON.
- **Estado (`CcBattle.h`):** `FieldMods.analyticActive`; `BattlePokemon` añade `flashFire`, `truantSkip`,
  `unburdenActive`, `slowStartTurns`, `supremeOverlordFallen`, `opportunistReady/Boosts`,
  `healBerryBlock`; `ApplyStatus` con source/efecto; `IndirectDamage(..., checkWinner)` y métodos
  `EffectiveWeather`, `OpponentUnnerve`, `OnAnyFaint`, `OnSourceAfterFaint`, `ApplyOpportunist`,
  `ResetAbilityState`.
- **Motor (`CcBattle.cpp`):** implementación de los cuatro grupos descritos en Architecture; tests
  existentes (109) intactos y verdes.
- **Tests C++:** 7 tests nuevos `m1g3_*` (`m1g3_abilities_a_damage_stats`, `m1g3_abilities_b_tryhit_status`,
  `m1g3_abilities_b_contact`, `m1g3_abilities_b_residual_faint`, `m1g3_abilities_b_extra`,
  `m1g3_abilities_c_priority_precision`, `m1g3_abilities_d_boosts_entry`) → **116 tests, 6.435
  comprobaciones, 0 fallos** con `build.ps1` (MSVC /O2 /W4).
- **Sondas:** 186 escenarios `m1g3_*` nuevos en `probe.cjs` (total **820** escenarios en la sonda); todos
  ejecutan sin errores y los 186 `m1g3_*` con `queueLeft` vacío. Los dorados de los tests C++ salen de
  esas ejecuciones reales de Showdown 0.11.11 (incluyendo `m1g3_innardsout_*`, `m1g3_berserk_sitrus`,
  `m1g3_pecharunt_lum`, `m1g3_klutz_boots`, `m1g3_quickdraw_both_*`, etc.).
- **Documentación:** sección L2 en `game/CellZero/README.md` (habilidades, paridad, «Aún fuera») y este
  plan.
- **Commits en la rama:** setup/infra + lote A, lote B, lote C, lote D, docs/cierre (ver `git log`).

### Pendiente / limitaciones conocidas (documentadas en README «Aún fuera»)

- **Huecos menores de L2 (sin sistema de soporte en v0):** Damp no bloquea movimientos de explosión/
  autodestrucción (el motor no modela su auto-KO; sí anula Aftermath); Sturdy no tiene inmunidad a OHKO
  (movimientos OHKO no modelados); Wind Rider no incluye la parte de Tailwind; Flower Veil y Leaf Guard no
  tienen yawn (no modelado); Guard Dog no tiene DragOut (no hay movimientos de forzado); el `onStart` de
  Truant al entrar a mitad de turno no está modelado; Baya Zidra con Berserk/Anger Shell se probó y
  coincide en el caso de un golpe (`m1g3_berserk_sitrus`), pero no en multi-golpe.
- **Fuera de M1g3:** todo el lote L3/E (Mold Breaker/Teravolt/Turboblaze, terreno, formas, cambio de tipo,
  volátiles, bayas de umbral, clima fuerte, atrapar, Protosynthesis/Quark Drive, Surge Surfer, etc.), los
  32 X, Mega/Tera/Z/Dinamax, dobles/triples y el envoltorio Unreal. El bus de eventos sigue siendo ad hoc
  (no hay `onModifyMove` genérico ni `TryBoost` de terceros más allá de lo listado).
- **Precisión de RNG de `shuffle`:** el motor no consume los `random(0,2)` de desempate de Showdown; las
  colas de `probe.cjs` los incluyen y las de `ScriptedRng` no. En tests C++ con velocidades iguales se
  añade explícitamente el `Random(2)` del desempate del motor.
