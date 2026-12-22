# M1l-c — Dormir, curación y estados de equipo (CellZeroCore)

**Goal:** Implementar en `CellZeroCore`, fiel a Showdown `0.11.11` en individuales, la slice **M1l-c** de
`docs/superpowers/specs/2026-12-22-m1l-volatiles-movimientos.md` (§5.5–§5.7 y §10): **Rest, Sleep Talk, Snore,
Dream Eater, Pain Split, Belly Drum, Haze, Clear Smog, Heal Bell, Aromatherapy, Wish, Healing Wish y Lunar Dance**.
Quedan fuera de esta slice (por reparto con otras ramas): **Stockpile/Spit Up/Swallow** (los lleva M1l-d), la
familia Protect/Sustituto (M1l-a), Taunt/Encore/Disable/Torment/Imprison/Curse/Yawn/Perish Song/Destiny Bond
(M1l-b), el resto de §5.8 (M1l-f) y la decisión de Struggle.

**Architecture:** `CcBattle.cpp` mantiene un `ResolveAction(side, idx, called=false, calledFrom)` ampliado para
ejecutar movimientos llamados por Sleep Talk (`called=true`: sin BeforeMove, sin PP, sin choice lock ni Metronome
de objeto; `MoveUsed.text="sleeptalk"`). El BeforeMove de `slp` deja continuar si `mv.sleepUsable` tras emitir el
`cant` (Failed `"asleep"`). Los movimientos de estado nuevos se resuelven en el tramo de estado con bloques por id
(igual que Defog/Chilly) y los dañinos (Snore, Dream Eater, Clear Smog) en el pipeline de daño existente
(`onTry`, `onTryImmunity` de Dream Eater tras inmunidad de tipo, `onHit` de Clear Smog tras el daño). `Battle` gana
estado de condiciones de ranura (`wishSlot[2]`, `healingWishSlot[2]`, `lunarDanceSlot[2]`) y
`ApplyEntrySlotCondition(side)` se llama en `SwitchIn` (cambios voluntarios/pivote) y en el paso de reemplazo antes
de `ApplyEntryHazards`. `ApplyEndOfTurn` resuelve Wish en orden residual 4. `EventType` añade `SetHp`,
`ClearBoosts`, `SetBoost` y `SlotCondition`. `MoveData` gana `sleepUsable`, `noSleepTalk`, `charge`,
`slotCondition` y `selfdestruct`; `moves.json` exporta `sleepUsable`, `slotCondition` y `selfdestruct`.

**Spec:** `docs/superpowers/specs/2026-12-22-m1l-volatiles-movimientos.md` (§1.1, §1.2, §5.5, §5.6, §5.7, §9,
§10 M1l-c, Apéndice A), plan M1h2 `docs/superpowers/plans/2026-12-22-m1h2-objetos.md` (convenciones y formato).

## Global Constraints

- Rama `feat/m1l-c-dormir` (worktree `.worktrees/m1l-c-dormir`) desde `main` `ae3ab33`.
- C++20 puro sin headers UE; RNG inyectable por `IBattleRng`; `ScriptedRng` + `rng.Empty()` en cada bloque nuevo;
  sin CAP/Custom; no romper los 109 tests previos; `check_data` OK; `probe.cjs` completo sin errores; `git status`
  limpio; sin push/merge.
- Oráculo Showdown 0.11.11 (`SD_CACHE`); habilidad `Run Away` para Pokémon sin habilidad modelada; evitar empates
  de velocidad (Showdown consume `PRNG.shuffle`); `switch N` de la sonda (1-based, y el array `side.pokemon` de
  Showdown se reordena al cambiar: el activo siempre queda en el índice 0) vs índice fijo 0-based del motor.
- Datos: `moves.json` exporta `sleepUsable` (Sleep Talk, Snore), `slotCondition` (`wish`, `healingwish`,
  `lunardance`, `revivalblessing`) y `selfdestruct` (7 movimientos); `flags.nosleeptalk`/`flags.charge` ya estaban
  en `flags`. `check_data.mjs` valida recuentos y listas. `meta.json`/`natures.json` restaurados (solo fecha/saltos).
- Reglas Showdown verificadas en fuente y sonda (resumen):
  - **sleepUsable / BeforeMove slp:** el `onBeforeMove` de `slp` (prioridad 10) descuenta `time` (2 con Early
    Bird); al llegar a 0 cura y **actúa**; si sigue dormido emite `cant slp` y, si `move.sleepUsable`, devuelve
    `undefined` (sigue). Rest/Sleep Talk/Snore `onTry` exige estar dormido: despierto (o al despertar ese mismo
    intento) falla con `-fail [still]` sin RNG.
  - **Rest:** `onTry`: (1) ya dormido → false; (2) PS llenos → `-fail heal` + null; (3) Insomnia → `-fail [from]
    ability: Insomnia`; (4) Vital Spirit → idem. `onHit`: `setStatus("slp", source, move)` (consume `Random(2,5)` en
    `slp.onStart`, también si luego Baya Ziuela lo cura en Update), sobrescribe `time = startTime = 3`, `heal(maxhp)`
    a tope. Ciclo: T2 `cant` (3→2), T3 `cant` (2→1), T4 despierta y actúa (1→0). Sweet Veil / Electric Terrain /
    Misty Terrain interrumpen `setStatus` y el movimiento falla sin curar (sin RNG).
  - **Sleep Talk:** `onTry` requiere `slp`. `onHit`: ranuras en orden excluyendo vacías, `flags.nosleeptalk` (Sleep
    Talk, Focus Punch, Metronome, Celebrate…), `flags.charge` (Solar Beam, Fly, Dig…), Z con `basePower !== 1` y
    Max; `sample` = `Random(N)` uniforme (también consume tirada con N=1); ejecuta `useMove(move)` interno: sin
    BeforeMove, sin PP (un movimiento con 0 PP funciona y no se gasta), sin actualizar `lastMove`/choice lock del
    movimiento llamado, `|move|...|[from] move: Sleep Talk` y todas las tiradas del llamado. `moveThisTurnResult` de
    Sleep Talk = resultado del movimiento llamado (si Rest llamado estando dormido falla por `onTry`, Sleep Talk
    cuenta fallido y emite el `-fail` del llamado). Sin elegibles: falla sin RNG.
  - **Snore:** Normal especial 50 BP, acc 100, `sleepUsable`, `sound`, `bypasssub`, `protect`; `onTry` requiere
    `slp`; secundario flinch 30% (`Random(100)` tras daño); Soundproof lo bloquea en `TryHit` antes de precisión sin
    RNG (también cuando lo llama Sleep Talk).
  - **Dream Eater:** Psíquico especial 100 BP, acc 100, `drain: [1,2]`, `onTryImmunity: status === "slp"` en
    `hitStepTryImmunity` (después de inmunidad de tipo, antes de precisión): despierto → `-immune` sin tirada; Dark
    → inmunidad de tipo antes todavía; dormido → daño normal y drena `round(daño_real/2)` (mín 1).
  - **Pain Split:** estado Normal, `accuracy: true` (sin tirada), `ignoreImmunity` de estado (Funciona con
    Fantasma); `average = floor((targetHP + user.hp) / 2) || 1`; `target.sethp(target.hp - (targetHP - average))`
    = clamp(average, 1, maxPS objetivo) y `user.sethp(average)` = clamp(average, 1, maxPS usuario); orden objetivo
    → usuario; no falla a PS lleno. Golden: Mew 100/Snorlax 235 → 167/167; 30/10 → 20/20; Blissey 330/Snorlax L1
    (maxPS 14) → 172/14 (clamp).
  - **Belly Drum:** falla si `hp <= maxhp/2` (float: `hp*2 <= maxhp`; Snorlax 118 pasa, 117 no), `boosts.atk >= 6`
    o `maxhp === 1`; si pasa: `directDamage(floor(maxhp/2))` (sin evento `Damage` de movimiento: no dispara Focus
    Band/bayas ni `hurtThisTurn`) y `boost({atk: 12})` → tope +6 con log `-setboost` (sin `Random(100)`); el
    AfterBoost entrega el delta real topado (+6) a Mirror Herb del rival, que lo copia y se consume en AfterMove.
    Snorlax 118→1 y +6; Tackle siguiente con +6 hace 99 (Mew 175→76).
  - **Haze:** `target: all`, `accuracy: true`, `bypasssub`; `onHitField`: `-clearallboost` y `clearBoosts` en todos
    los activos (ambos lados, incluidas precisión/evasión); siempre tiene éxito sin RNG. **Clear Smog:** Veneno
    especial 50 BP, `accuracy: true`; `onHit` tras el daño limpia solo las etapas del objetivo (`-clearboost`) y el
    usuario conserva las suyas; también limpia si el golpe debilita; Acero inmune antes de precisión sin limpiar;
    sin tirada de precisión, sí crítico (`Random(24)`) y daño (`Random(16)`): golden crit raw0 + roll raw23→7 deja
    Snorlax 235→191 (44).
  - **Heal Bell / Aromatherapy:** `target: allyTeam`, `accuracy: true`, sin tirada; `onHit` emite activate y recorre
    el equipo: `cureStatus()` de todos los miembros vivos (activo y banca), falla con `-fail [still]` si nadie tenía
    estado; no cura confusión. En Showdown 0.11.11 gen9 `hasAbility` devuelve false en banca (`ignoringAbility`),
    así que las comprobaciones de Soundproof (Heal Bell) / Sap Sipper (Aromatherapy) / Good as Gold solo afectan a
    un aliado activo distinto en dobles: en individuales **no** bloquean a los compañeros de banca (verificado:
    Pikachu Soundproof o Sap Sipper en banca se cura). Heal Bell tiene `flags.sound` (`bypasssub`), activa Throat
    Spray con éxito y su `onAllyTryHitSide` de Soundproof sobre el propio usuario solo emite un `-immune` cosmético
    sin bloquear; Aromatherapy no es sonido.
  - **Wish:** `slotCondition` en la ranura del usuario; `onStart` guarda `hp = source.maxhp / 2` (175→87.5) y
    `startingTurn = getOverflowedTurnCount()` = `trunc(turn - 1, 8)` = `turnCount % 256` del motor; repetir Wish con
    el slot activo falla (`addSlotCondition` sin `onRestart`). Residual orden 4: si `turnCount % 256 <=
    startingTurn` no hace nada (residual del mismo turno); si no, `removeSlotCondition` → `onEnd` cura al activo
    de la ranura `heal(trunc(maxPS/2))` (sin evento si debilitado/a PS lleno) y elimina el slot. Golden: Mew 100
    Wish; T2 repetir Wish falla y residual T2 cura 75→175; Mew 50 → 137 (+87); Blissey 330 → +165 (100→265); cambio
    a Pikachu 50 → 110; cambiado a PS lleno → sin `-heal` pero slot eliminado y se puede volver a usar; con Leftovers
    + quemadura el orden es Wish (4) → Restos (5,4) → quemadura (10): 100→(T1 +10-10=100)→T2 175→165.
  - **Healing Wish / Lunar Dance:** `onTryHit`: sin banca viva → `-fail source [still]` (`NOT_FAIL`), no cae, PP
    gastado, movimiento fallido. Con banca: añade `slotCondition` (`healingwish`/`lunardance`), y `selfdestruct:
    "ifHit"` debilita al usuario en `runMoveEffects`; si el mismo slotCondition ya existía el usuario cae igual, sin
    `-fail`, y `moveThisTurnResult` queda fallido. En `SwitchIn` (subOrden 3, antes de trampas 4 y habilidad 7; se
    aplica también al reemplazo) `onSwitchIn` dispara `onSwap`: Healing Wish si `hp < maxPS || status` → `heal(maxhp)`,
    `clearStatus()` silencioso, `-heal ... [from] move: Healing Wish` y elimina el slot; Lunar Dance además exige
    alguna ranura con `pp < maxpp` y restaura `pp = maxpp` en todas; si el entrante no necesita nada el slot no se
    consume. Golden con SR en p1: Pikachu 20 PS psn en banca → `Heal` 110/110 antes de `Damage` 97/110 de SR y sin
    psn. El slot persistió tras Pikachu a PS lleno y curó al siguiente (Snorlax 100→235); Pikachu con Healing Wish
    sobre slot ya activo cae sin `-fail` y el slot viejo sigue; Lunar Dance con Pikachu 50 PS brn y PP gastado →
    110 PS, sin estado y PP restaurado (Showdown `maxpp` 24/56 con PP Ups; motor PP base 15/35, divergencia conocida).

## Review Focus

- `ResolveAction(..., called=true)`: no debe tocar PP/choice/Metronome ni ejecutar BeforeMove; `turnMoveResult` de
  Sleep Talk debe reflejar el resultado del movimiento llamado (éxito, fallo de `onTry`, inmunidad, fallo de estado),
  y las ranuras elegibles deben filtrar `flags.nosleeptalk`, `flags.charge`, Z (`basePower !== 1`) y Max en orden de
  ranura; `Random(N)` se consume también con N=1.
- Orden de etapas: `onTry` (Rest/Sleep Talk/Snore) va tras `MoveUsed` y antes de Psychic Terrain/habilidades/tipo/
  precisión; Dream Eater `onTryImmunity` va después de inmunidad de tipo y antes de precisión; Clear Smog `onHit`
  va tras el daño del golpe (también si debilita) y antes de secundarios; Haze es efecto de campo aunque
  `ResolveTargetSide("all")` devuelva el rival.
- Rest consume `Random(2,5)` vía `ApplyStatus` aunque luego fije el contador a 3; con Baya Ziuela el estado se cura
  dentro de `ApplyStatus` (Update adelantado del motor) y la curación de PS debe ocurrir igual; Sweet Veil/terreno
  fallan el movimiento sin curar.
- Wish: `startingTurn = turnCount % 256` (turnCount es 0-based = turno Showdown − 1); resolución solo si `(turnCount
  % 256) > startingTurn`; orden residual 4 antes de Grassy Terrain/Restos/estado; al curar a un entrante con cambio
  de por medio se usa el `floor(maxPS/2)` del usuario original; a PS lleno/debilitado se elimina sin `Heal`; con
  ambos lados activos resuelve el activo más rápido (empate: sin `PRNG.shuffle`).
- Healing Wish/Lunar Dance: `ApplyEntrySlotCondition` antes de `ApplyEntryHazards` tanto en `SwitchIn` (voluntario/
  pivote) como en el paso de reemplazo de `Step`; solo consume si el entrante lo necesita; `healingwish` y
  `lunardance` coexisten como slots separados; la muerte por `selfdestruct: ifHit` ocurre aunque el slot ya existiera
  (sin `Failed` y con `turnMoveResult` fallido).
- Heal Bell/Aromatherapy: curan banca y activo en orden de índice de equipo (`StatusCured.value = teamIndex`), fallan
  sin estado; en individuales no hay bloqueo por Soundproof/Sap Sipper (banca con `ignoringAbility` en gen9); Throat
  Spray se dispara con Heal Bell por el gancho genérico de `flags.sound` del tramo de estado.
- Belly Drum: `SetBoost` en vez de `Boost`, sin `Random(100)`; el AfterBoost debe dejar a Mirror Herb del rival
  acumulando el delta 6−atk_previo y consumirse en `ApplyAfterMoveItems`; `Damage` de `directDamage` sin `hurtThisTurn`.
- Nuevos eventos: cualquier consumidor futuro (probes/runner/serialización) que enumere `EventType` debe contemplar
  `SetHp`, `ClearBoosts`, `SetBoost` y `SlotCondition` (añadidos al final del enum, sin cambiar valores previos).

---

## As-built

- **Datos:** `build_data.mjs` exporta `sleepUsable` (2), `slotCondition` (4: `Wish`, `healingwish`, `lunardance`,
  `revivalblessing`) y `selfdestruct` (7); `check_data.mjs` valida recuentos/listas y flags
  `nosleeptalk`/`charge`/`sound`/`bypasssub`/`target`/`drain`/`accuracy`. `CcData` lee
  `MoveData{sleepUsable,noSleepTalk,charge,slotCondition,selfdestruct}`. `moves.json` regenerado; `meta.json` y
  `natures.json` restaurados (solo fecha/saltos).
- **Motor (`CcBattle.h/.cpp`, fusionado con main M1l-a/M1k/M1l-b):**
  - `EventType` conserva los valores de main y añade al final `SetHp`, `ClearBoosts` (Clear Smog; Haze usa el
    `ClearAllBoosts` de main/M1k), `SetBoost` y `SlotCondition`; `Battle::{WishSlot wishSlot[2],
    healingWishSlot[2], lunarDanceSlot[2]}` reseteados en `Start()`; `ApplyEntrySlotCondition(side)`.
  - BeforeMove `slp` con `sleepUsable` dentro del bloque BeforeMove de M1l-b (Disable/Taunt/Imprison/Destiny Bond
    se saltan en `called=true` igual que PP, `lastMove`/choice/Metronome y el OverrideAction de Encore).
    `ResolveAction(side, idx, ActiveMove, called, calledFrom)` con modo `called` (Sleep Talk construye un
    `ActiveMove` del movimiento llamado y usa `MoveUsed.text="sleeptalk"`); `ApplyEndOfTurn` con Wish (orden 4,
    antes de G-Max 5,1/Grassy 5,2/Restos 5,4/estado); `Step` (paso de reemplazo) y `SwitchIn` llaman a
    `ApplyEntrySlotCondition` antes de trampas/Primal/habilidad; `healreplacement` de M1k conserva su orden.
  - `onTry` de Rest/Sleep Talk/Snore; `onTryImmunity` de Dream Eater (junto a Leech Seed de M1l-b); `onHit` de
    Clear Smog (junto a trampas parciales de M1l-b); bloques de estado para Pain Split, Belly Drum, Rest, Sleep
    Talk, Heal Bell/Aromatherapy, Wish, Healing Wish/Lunar Dance; `hasModeledEffect` ampliado; AfterBoost de Mirror
    Herb replicado en Belly Drum.
  - **Integración M1l-a/M1k/M1l-b (revisión be5ea74):** Snore/Dream Eater/Clear Smog/Pain Split pasan por
    `ShieldBlocksMove`/Max Guard (`Activate protect/maxguard`, NOT_FAIL `turnMoveResult=3`, sin tiradas; Z/Max
    dañinos atraviesan escudos con `bypassProtect`/`ZBroken`); Pain Split contra sustituto usa el bloque de estado de
    M1l-a (`Failed substitute`, `turnMoveResult=1`); Dream Eater contra sub absorbe y drena `ceil(daño_capeado/2)` vía
    `ApplySubstituteDamage`; Clear Smog no limpia si el sub absorbe; Snore conserva `bypassSub`; Heal Bell y
    Aromatherapy (`allyTeam`) no los bloquea el sub propio y están en la lista blanca de Max Guard; Rest con sub
    propio funciona; Healing Wish/Lunar Dance son `self` (no los bloquean escudos) y su slotCondition corre antes
    de trampas/Primal/habilidad; Sleep Talk llamado contra Protect propaga NOT_FAIL. Se conservan
    `hitSubstitute`/`applySubMoveEffects`/`onAfterSubDamage` (secundarios/King's Rock contra sub, Globo Helio), el
    `lastMoveId` en `[notarget]` también bajo `!called` y `lastTurnMoveSucceeded` para Metronome (Sleep Talk llamado no
    toca PP/`lastMove`/choice/Metronome). **Integración M1l-d/M1n-a:** Sleep Talk respeta `flags.nosleeptalk` (Bide
    excluido -> `noeffect` sin RNG) y los llamados Stockpile/Spit Up/Swallow/Fling/Explosion/Final Gambit/Healing
    Wish conservan el resultado del movimiento llamado (`called=true`; Explosion `always` debilita antes del daño,
    Final Gambit `ifhit` deja `Winner() == -1` en KO mutuo, divergencia conocida; Memento sigue sin modelar `ifhit`);
    `MoveData.selfdestruct` se normaliza a minúsculas (`always`/`ifhit`) como M1l-d; la serialización del `ActiveMove`
    acepta también el `ifHit` histórico y lo canonicaliza a `ifhit`. **Integración M1l-f:** lecturas de habilidad de
    M1l-c con `EffAbility` (Gastro Acid suprime Insomnia/Vital Spirit en Rest y Early Bird en el contador de sueño);
    inmunidad genérica de main bloquea Snore con Soundproof usando habilidad efectiva; Sleep Talk llama movimientos
    M1l-f (Knock Off, Trick/Switcheroo, Strength Sap, Core Enforcer, Poltergeist, Purify, Sappy Seed...) con
    `called=true` y ejecuta sus onHit/onAfterHit (objeto, Gastro Acid, Leech Seed, curar/Atk, Poltergeist); Haze/Clear
    Smog no marcan `statsLoweredThisTurn` (clearBoosts de Showdown); Healing Wish/Lunar Dance llaman a `NoteFaint`
    (faintedThisTurn/faintedLastTurn para Retaliate). `CcBattleSerialization.cpp` combina el inventario de main
    (M1l-e: `activeMoveActions`, `focusPunch`, `focusPunchLost`, `chillyPrepare`, `forceSwitchFlag`; 106 campos por
    Pokémon, `partyOrder[2]`, claves M1l-e/M1l-f y `ohko`/`selfdestruct` de `ActiveMove`) con `slotConditions` por
    lado (`wish{active,heal,startingTurn,wisher}`, `healingWish`, `lunarDance` y `order` con el orden de inserción
    de `healingwish`/`lunardance`/`healreplacement` onSwitchIn; opcionales con default vacío, validados
    rango/coherencia; Wish inactivo canónico al consumirse) y conserva el estado de sueño
    (`status`/`statusCounter`); tests `save_roundtrip_m1lc_sleep_and_slots`, `save_roundtrip_m1l_d_state`,
    `m1lf_serialization_roundtrip` y `m1n_m1le_roundtrip_and_corruption`. **Integración M1l-e:** el `[notarget]`
    reordenado se conserva en llamados (Sleep Talk llamado a Tackle con rival muerto: MoveUsed `[from] Sleep Talk` +
    `Failed notarget`, sin PP/lastMove del llamado); Sleep Talk llama pivotes (U-turn/Baton Pass/Chilly Reception)
    con `called=true` (Chilly sin `Prepare`, Baton Pass copia boosts); Wish residual 4 cura al activo entrante tras
    U-turn; Revival Blessing (`NeedsRevivalChoice`) convive con Healing Wish pendiente y switch-in posterior; Mat Block
    no bloquea estados/self; vector `slotConditionOrder[2]` ejecuta slotConditions onSwitchIn en orden de inserción
    (Healing Wish/Z-Parting Shot healreplacement) también en reemplazos y SwitchIn con copia de Baton Pass/Shed Tail.
- **Pruebas:** **211 tests, 12.305 comprobaciones, 0 fallos** (194 de main con revisiones M1k/M1l-b/M1l-d + M1l-e,
    incluidos `save_roundtrip_m1l_d_state`, `m1lf_serialization_roundtrip` y `m1n_m1le_roundtrip_and_corruption`, +
    17 M1l-c: 10 de la slice + 3 de integración con M1l-a/M1l-b/M1k + 1 de integración con M1l-d + 1 con M1l-f + 1
    con M1l-e + 1 de serialización):
  `m1lc_data_fields`, `rest_cycle_and_rng`, `sleep_talk_selection_and_calls`,
  `snore_and_dream_eater`, `painsplit_clamps`, `bellydrum_edges`, `haze_clearsmog`,
  `healbell_aromatherapy_party`, `wish_slot_timing`, `healingwish_lunardance_before_hazards`,
  `m1lc_integration_protect_maxguard`, `m1lc_integration_substitute`,
  `m1lc_integration_sleep_talk_shields_encore`, `m1lc_integration_m1ld_called_moves`,
  `m1lc_integration_m1lf_interactions`, `m1lc_integration_m1le_interactions`,
  `save_roundtrip_m1lc_sleep_and_slots`. Cada bloque usa `ScriptedRng` y
  comprueba `rng.Empty()`. Goldens:
  Rest 100→235/sc=3 y ciclo T4; Rest PS lleno/Insomnia/Vital Spirit/Sweet Veil/Lum; Sleep Talk Tackle 25 y Snore
  21 + flinch 99; Rest llamado falla; sin elegibles/despierto/PP 0/Snore vs Soundproof; Snore 5 a Shuckle + flinch y
  Soundproof; Dream Eater despierto inmune, dormido 52/+26 y Dark inmune; Pain Split 167/167, 20/20, 172/14 (Snorlax
  L1), 115/115 y 1/1; Belly Drum 118→1 +6 (Tackle 99), 117, Atk+6, Mirror Herb y maxPS 1; Haze (`ClearAllBoosts`) y
  Clear Smog 191 (crit+roll), Acero inmune y KO que limpia; Heal Bell/Aromatherapy con Toxic/Will-O-Wisp/Toxic en 3
  miembros (incluida banca Soundproof/Sap Sipper), fallo sin estados, Throat Spray y confusión; Wish 100→175 (+75),
  50→137 (+87), cambio a Pikachu 110, PS lleno, orden Wish→Restos→quemadura (165) y Blissey 100→265; Healing Wish
  sin banca, golden con SR (Toxic: 28 PS tox → cura a 110 → 97/110), slot persistente con entrante lleno, Lunar
  Dance (110 PS, sin brn, PP base), slot ya activo (cae sin `-fail`); integración: Protect/Max Guard bloquean
  Snore/Dream Eater/Clear Smog/Pain Split (NOT_FAIL, sin RNG), Heal Bell/Aromatherapy pasan Max Guard, sustituto
  (Pain Split bloqueado con éxito, Dream Eater drena 26 y sub 58→6, Clear Smog sub 58→28 sin limpiar, Snore
  bypasssub 132→111, Rest/Heal Bell/Aromatherapy con sub propio, Sleep Talk llamado a Pain Split vs sub), Sleep Talk
  llamado vs Protect y Encore en request; M1l-d: Bide excluido (`noeffect` sin RNG), Sleep Talk→Stockpile/Spit Up
  (Mew 133, consume capas), Spit Up sin capas y Fling sin objeto fallan (`noeffect`/`noitem`), Explosion (Mew 22,
  Snorlax cae), Final Gambit (ambos caen, `Winner() == -1`), Healing Wish con banca (cae y deja slot); M1l-f:
  Sleep Talk→Knock Off (Mew 95 y sin Leftovers), Trick (intercambia Choice Band/Leftovers), Strength Sap (Mew Atk
  −1, Snorlax 100→220), Core Enforcer (Bronzong 142→130 y gastroacid), Poltergeist (Mew 85→95 con Leftovers),
  Purify (cura brn y Snorlax 100→218), Rest con Insomnia + Gastro Acid duerme y cura a 235, y Healing Wish→
  Retaliate x2 330→321 y luego 321→315; M1l-e: Sleep Talk→Tackle con Mew muerto por Explosion falla notarget sin
  gastar PP de Tackle (Snorlax 102), Sleep Talk→U-turn pivotea (Mew 117→Pikachu 110), Wish+U-turn cura a Snorlax
  185→235, Z-Parting Shot + Healing Wish respetan orden `healingwish`→`healreplacement` (Snorlax 185→235 y ambos
  slots consumidos), Sleep Talk→Baton Pass pasa +2 Atk, Sleep Talk→Chilly Reception pone nieve sin Prepare, y
  Revival Blessing revive a Pikachu 10/20 con Healing Wish pendiente que lo cura al entrar (20/20); serialización:
  Wish (heal 87, startingTurn 0, wisher mew) + Snorlax dormido (sc 2) + cola scripted, y Healing Wish/Lunar Dance
  activos con reemplazo pendiente.
- **Sonda:** `runScenario` unifica el `turn.hp` de main (restaurado por la revisión de objetos y usado por
  `m1h3_*`/`itemsrev_*`, con guarda de activo) y conserva `prep`/`bench`/`showpp` y el parámetro `format` de M1k;
  46 escenarios `m1lc_*` + 17 `m1lc_st_*` + 5 extra de integración (M1l-f/M1l-e:
  `m1lc_rest_gastroacid`, `m1lc_healingwish_retaliate`, `m1lc_wish_uturn_pivot`,
  `m1lc_healingwish_healreplacement_order`, `m1lc_revival_healingwish`) = 68 (**1101 en total** en la sonda fusionada
  con las 62 `m1lb_*`, 82 `m1ld_*`, 65 `m1lf_*`, 100 `m1le_*` y main; ejecución completa OK, 0 errores; todos los
  `m1lc_*`/`m1lc_st_*` con `queueLeft` vacío; los 6 `queueLeft` no vacíos son los 4 previos `howl_allies`,
  `bullet_seed`, `double_iron_bash_ko`, `bullet_seed_ko` y los 2 de M1l-f `m1lf_octolock_ghost`/
  `m1lf_spectralthief_immune`). `m1lc_painsplit_clamp` usa Snorlax L1
  (maxPS 14 real) para el clamp; `m1lc_healingwish_sr` prepara Pikachu en banca 20 PS psn; `m1lc_lunardance_pp`
  muestra los PP de Showdown (24/56).
  `build_runner.ps1` + `random_battles.cjs --profile p0 --cases 10 --seed 20261222 --roundtrip`: 10/10 pass,
  roundtrip OK (94 comprobaciones Serialize/Restore).
- **Commits:** `6cd08d2` (datos M1l-c), `c9bf194` (motor + tests + sonda), `381f870` (README + plan), `35c137b`
  (primer merge de main con M1g2/M1h2–M1h5/M1n-c/M1l-a/M1k), `b9c8871` (merge de main con M1l-b y fixes de objetos
  b9b5e38), `9b186f4` (merge de main `4887011`: M1l-d + M1n-a + revisión M1l-a be5ea74), `82001a3` (merge de main
  `1648898`: revisión M1n-a), `a3ead0d` (merge de main `74e8a2d`: M1l-f) y merge final de main `57031ed`
  (revisiones M1k/M1l-b/M1l-d + M1l-e: phazing, pivotes, Sucker/Upper/Thunderclap, Focus Punch, Fake Out/First
  Impression, Mat Block, Baton Pass/Shed Tail/Revival Blessing) combinando `slotConditions`+`order` con el inventario
  de serialización (106 campos + `partyOrder` + claves M1l-e/M1l-f), `EffAbility`/`NoteFaint`/`slotConditionOrder`,
  tests y README actualizados (211 tests / 12.305 comprobaciones / 1101 escenarios).
- **Pendiente / limitaciones (documentadas en README):** Stockpile/Spit Up/Swallow ya están en M1l-d e integrados;
  quedan Memento (`ifhit`) y Bide (L3) sin modelar, Contrary/Simple no modeladas en Belly Drum, PP Ups (Lunar Dance
  restaura al PP base del motor), el quirk de Wish en el turno 255 se replica con `turnCount % 256`, Rest con Sweet
  Veil/terreno emite `Failed statusimmune` (cosmético), empates de velocidad en Wish simultáneo no consumen
  `PRNG.shuffle`, y en dobles activos Soundproof/Sap Sipper sí bloquearían aliados en Heal Bell/Aromatherapy; el
  orden entre slotConditions onSwitchIn se conserva por inserción y las instantáneas v1 sin `slotConditions.order`
  usan el orden canónico healingwish/lunardance/healreplacement. La interacción con
  M1l-a/M1k/M1l-b/M1l-d/M1l-e/M1l-f/M1n-a queda cubierta por los tests de integración, serialización y la sonda.
