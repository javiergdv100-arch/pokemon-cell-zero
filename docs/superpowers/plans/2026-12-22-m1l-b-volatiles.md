# M1l-b — Volátiles de control, Leech Seed, Curse, trampas parciales, Perish Song, Yawn y Destiny Bond (CellZeroCore)

**Goal:** Implementar en `CellZeroCore` (C++20 puro, individuales) la slice **M1l-b** de
`docs/superpowers/specs/2026-12-22-m1l-volatiles-movimientos.md`, fiel a `pokemon-showdown@0.11.11`:

- **Leech Seed** (`leechseed`): siembra (inmune Planta antes de precisión; falla si ya está sembrado;
  precisión 90; el sustituto la bloquea), drenaje residual orden 8 `floor(maxPS/8)` mín 1 con curación
  al activo rival de la ranura del sembrador por el daño real (Big Root del que cura ×5324/4096; Magic
  Guard del sembrado bloquea daño y cura; el que cura puede estar a PS lleno → sin evento Heal; drenaje
  letal cura lo realmente drenado antes del Faint), limpieza al cambiar el objetivo, por Rapid Spin y
  Mortal Spin.
- **Trampas parciales** (`partiallytrapped`): Bind, Wrap, Fire Spin, Whirlpool, Sand Tomb, Magma Storm,
  Thunder Cage, Infestation, Snap Trap y Clamp. Duración `Random(5,7)` (5 o 6) o 8 con **Grip Claw** sin
  tirada; daño residual orden 13 `floor(maxPS/8)` (6 con **Binding Band**) mín 1 desde `onStart`; ticks
  `duración−1`; `-activate target move: <Move> [of] fuente`; no refresca si ya está atrapado (sin RNG ni
  `-activate`); objetivo debilitado por el golpe → sin volátil ni tirada de duración; sustituto absorbe
  sin volátil; **Ghost** recibe volátil y tics pero no queda atrapado (inmunidad `trapped` del TypeChart);
  fuente que cambia/cae/`activeTurns==0` → borrado silencioso sin daño en el residual; `IsTrapped` impide
  el cambio voluntario (no los pivotes/reemplazos); Rapid Spin/Mortal Spin y la creación de sustituto la
  quitan; `partialtrappinglock` no aplica en Gen 9 (solo mods Gen 1–4): el usuario no queda bloqueado.
- **Curse** (`curse`): variante Fantasma (volátil `curse` en el objetivo con `-start target Curse [of]`;
  residual orden 12 `floor(maxPS/4)` mín 1; Magic Guard lo bloquea; el usuario pierde
  `floor(maxPS/2)` por `directDamage` **y puede debilitarse**, verificado en Showdown 0.11.11; falla si
  el objetivo ya está maldito; `bypasssub` atraviesa sustituto; limpieza al cambiar el objetivo) y
  variante no Fantasma (`+1 Atk/+1 Def/−1 Vel` con un `Random(100)` de `selfDrops`, sin volátil;
  orden de eventos spe→atk→def como Showdown).
- **Taunt** (`taunt`): duración 3 (+1 si el objetivo ya actuó este turno y tiene `activeTurns > 0`, es
  decir `!willMove`); residual orden 15; `onBeforeMovePriority 5` bloquea movimientos `Status` (salvo
  Me First) con `Failed "taunt"`; `onDisableMove` los hace ilegales en la elección; falla si ya está
  taunted; `bypasssub`; limpieza al cambiar.
- **Encore** (`encore`): duración 3 (+1 si al objetivo no le queda movimiento pendiente); residual orden
  16 (también termina si la ranura forzada tiene PP ≤ 0); `onStart` falla sin `lastMove`, con
  `flags.failencore`, Z/Max o sin PP/ranura; `OverrideAction` en `ResolveAction` (antes de `BeforeMove`)
  usa el movimiento forzado y gasta **su** PP; `onDisableMove` solo permite el movimiento forzado; falla
  si ya está activo; `bypasssub`; limpieza al cambiar.
- **Disable** (`disable`): duración 5, `onStart` la deja en 4 si al objetivo le queda movimiento pendiente
  (`queue.willMove`); residual orden 17; `onTryHit`/`onStart` fallan sin último movimiento, si es
  Struggle/Z/Max, si ya está deshabilitado o la ranura no tiene PP; `onBeforeMovePriority 7` bloquea el
  movimiento deshabilitado con `Failed "disable"`; `onDisableMove` lo hace ilegal; `bypasssub`; limpieza
  al cambiar.
- **Torment** (`torment`): persistente hasta cambiar; **sin `onBeforeMove`** (si se elige antes de que se
  aplique en el mismo turno, el movimiento se ejecuta); `onDisableMove` deshabilita `lastMove` (salvo
  Struggle) en la elección; falla si ya está activo; limpieza al cambiar.
- **Imprison** (`imprison`): target self, sin duración; `onFoeBeforeMovePriority 4` bloquea los
  movimientos que el usuario de Imprison conoce (`Failed "imprison"`, salvo Struggle); `onFoeDisableMove`
  los hace ilegales en la elección del rival; falla si ya está activo; persiste mientras el usuario esté
  activo y se limpia al cambiar (o caer).
- **Perish Song** (`perishsong`, `target: all`, `onHitField`): asigna `perishsong` (duración 4) a todos
  los activos que no lo tengan; Soundproof solo inmuniza al rival (el usuario no se autobloquea);
  `-activate` de campo (`Activate "perishsong"`) si añadió alguno; falla si nadie nuevo lo recibió;
  atraviesa sustituto y Protect (sin `flags.protect`); residual orden 24: `perish3`/`perish2`/`perish1`,
  al llegar a 0 `perish0` + faint directo (ignora Magic Guard/Endure/Banda Focus); todos los `perish0`
  se emiten antes de resolver los Faint en el mismo lote; cambiar limpia el volátil.
- **Yawn** (`yawn`, accuracy true sin tirada): falla si el objetivo ya tiene estado primario (antes del
  sustituto); el sustituto lo bloquea (sin `bypasssub`); duración 2, residual orden 23 (no hace nada
  hasta que llega a 0: `-end` silencioso + `trySetStatus("slp")`); al final `ApplyStatus(Sleep, quiet)`
  (si ya tiene estado o es inmune falla en silencio sin `Random(2,5)`; si no, duerme con
  `Random(2,5)` para `statusCounter`, coherente con el sueño de M1c); habilidades que bloquean `yawn`
  (Insomnia, Vital Spirit, Sweet Veil, Purifying Salt) avisan y dejan el movimiento como exitoso sin
  volátil; Electric Terrain (grounded) bloquea el volátil y el movimiento cuenta fallido; Misty Terrain
  deja aplicar `yawn` pero bloquea el sueño al final; cambiar limpia `yawn`; repetir sobre `yawn` activo
  falla.
- **Destiny Bond** (`destinybond`, target self): `onPrepareHit` quita el volátil y falla si ya estaba
  activo; `-singlemove` como `Volatile "destinybond"`; `onBeforeMovePriority -1` / `onMoveAborted`
  quitan el volátil cuando el usuario intenta otro movimiento (o aborta antes de moverse); si el usuario
  cae por daño directo de un movimiento rival, `Activate "destinybond"` y el atacante cae también
  (no por daño indirecto, autogolpe de confusión, retroceso, objetos/habilidades ni si el usuario usó
  otro movimiento); limpieza al cambiar.

Quedan **fuera** de esta slice (documentados en README): Struggle por falta de movimientos legales
(M1l-c), Contrary/Simple/Guard Dog/Oblivious/Aroma Veil/Good as Gold/Liquid Ooze/Infiltrator/Unseen
Fist, Baton Pass/Shed Tail (copia de volátiles), `trapped` de Mean Look/Block/Spider Web/Jaw Lock/Spirit
Shackle/Thousand Waves/Octolock/Fairy Lock/No Retreat (M1l-f), Trick/Sticky Hold/Mental Herb, Magic
Coat/Snatch/Magic Bounce, y el criterio de Showdown de ganador si ambos equipos caen a la vez (el motor
v0 deja `Winner() == -1`, empate).

**Architecture:** Sin cambios estructurales de la cola. Se amplían:

- `BattlePokemon` (`CcBattle.h`): `leechSeed`, `partialTrapTurns`/`partialTrapMove`/
  `partialTrapDivisor`/`partialTrapSourceSide`/`partialTrapSourceTeam` (ya reservados), `cursed`,
  `tauntTurns`, `encoreMoveId`/`encoreTurns`, `disableMoveId`/`disableTurns`, `torment`, `imprison`,
  `perishTurns`, `yawnTurns`, `destinyBond`. Todo se limpia en `ClearSwitchVolatiles` (salida/entrada y
  `InitBattlePokemon`).
- `MoveData` (`CcData.h/.cpp`): `failEncore` desde `flags.failencore` (ya exportado en `moves.json`).
- `Battle::Start`: los activos iniciales fijan `activeTurns = 1` (Showdown lo hace así; los que entran
  por cambio siguen con 0 en el turno de entrada y se incrementan en `FinishTurn`).
- `ResolveAction`:
  - Al inicio: `OverrideAction` de Encore (sustituye `mv` y la ranura de PP por el movimiento forzado;
    el PP, Choice lock, `lastMoveId` y `movePp` usan la ranura forzada). `needsFoeTarget` trata la Curse
    no Fantasma como self.
  - Antes de moverse (`BeforeMove`): `slp/frz` 10 → `flinch` 8 → **Disable 7 → Taunt 5 → Imprison 4** →
    confusión 3 → parálisis 1 → **Destiny Bond −1** (o limpieza en cualquier aborto, `MoveAborted`).
  - `onPrepareHit` de Destiny Bond (toggle/failure) junto a `stall`.
  - `onTryImmunity` de Leech Seed (Planta) antes de precisión; inmunidad de tipo/precisión sin cambios.
  - Daño directo: al debilitar al objetivo con un movimiento, dispara Destiny Bond (`Activate` + Faint
    del atacante; también en daño fijo y multi-golpe, cortando el bucle).
  - Tras el golpe (antes de `self` y secundarios): aplicación de `partiallytrapped` con
    duración/Grip Claw/Binding Band/fuente, sólo si el objetivo vive y no está ya atrapado.
  - Rama de estado: bloques específicos para Leech Seed, Curse (dos formas), Perish Song,
    Destiny Bond, Yawn, Taunt, Encore, Disable, Torment e Imprison (cada uno fija `turnMoveResult` y sus
    eventos `Volatile`/`Activate`/`Failed`).
- `ApplyEndOfTurn`: nuevos handlers en el orden exacto de Showdown: Leech Seed (8), Curse (12), parcialmente
  atrapado (13), Taunt (15), Encore (16), Disable (17), Yawn (23), Perish Song (24), con orden por
  velocidad dentro de cada uno. `ResidualConditionDamage` (nuevo) generaliza daño de condición con Magic
  Guard/Banda Focus y metadatos (`text`, `moveId`, `otherSide`).
- `IsValidMoveChoice` (onDisableMove de Showdown): Taunt bloquea `Status` (salvo Me First), Disable su
  movimiento, Encore todo salvo el forzado, Torment `lastMove` (salvo Struggle), Imprison los movimientos
  del rival con `imprison` (salvo Struggle). `IsValidSwitchChoice`: un activo atrapado (`IsTrapped`) no
  puede hacer cambio voluntario (sí pivotes/reemplazos).
- API pública de solo lectura: `IsTrapped`, `IsSeeded`, `IsCursed`, `PartialTrapTurns`, `PartialTrapMove`,
  `IsTaunted`, `TauntTurns`, `IsEncored`, `EncoreTurns`, `EncoredMove`, `IsDisabled`, `DisableTurns`,
  `DisabledMove`, `HasTorment`, `HasImprison`, `PerishTurns`, `YawnTurns`, `HasDestinyBond`.
- Eventos: se reutilizan `EventType::Volatile` (`text` = id del volátil, `value` = duración/contador/1/0;
  Perish Song usa `perish3`/`perish2`/`perish1`/`perish0`; `partiallytrapped` lleva `moveId` del
  movimiento trampa) y `EventType::Activate` (`"partiallytrapped"` al aplicar, `"perishsong"` como
  fieldactivate, `"destinybond"` al activarse). Fallos con `EventType::Failed` y `text`:
  `"already"`, `"taunt"`, `"disable"`, `"imprison"`, `"encore"`, `"yawn"`, `"typeimmune"`,
  `"substitute"`, `"abilityimmune"`, `"electricterrain"`, `"perishsong"`, `"destinybond"`.

**Spec:** `docs/superpowers/specs/2026-12-22-m1l-volatiles-movimientos.md` (§1.2–1.4, §2–§5.4, §11,
Apéndice A).

## Global Constraints

- Rama `feat/m1l-b-volatiles` (worktree `.worktrees/m1l-b-volatiles`), base `main` `150e638`; sin
  push/merge ni tocar el working tree principal.
- C++20 estándar sin headers UE; RNG solo por `IBattleRng` (`ScriptedRng` + `rng.Empty()` en cada bloque
  nuevo); sin CAP/Custom; no romper los 117 tests/6.277 comprobaciones previas; `check_data` OK;
  `probe.cjs` completo sin errores; `git status` limpio.
- Reglas verificadas en Showdown 0.11.11 (fuente `dist/data/moves.js`/`conditions.js`,
  `dist/sim/battle*.js`/`pokemon.js`/`side.js` y batallas reales con `gen9customgame` y `prng.random`
  guionizado; habilidad Run Away inerte en sondas):
  - Leech Seed: Planta inmune en TryImmunity antes de precisión; residual 8 con daño real y cura; Big Root
    29→38; Magic Guard del sembrado bloquea daño y cura; sustituto bloquea (sin bypasssub) pero el
    movimiento cuenta exitoso; si el sembrador cambia cura el activo entrante de su lado.
  - Trampas: duración `random(5,7)` (raw 0→5, raw 1→6) tras crítico/tirada de daño; Grip Claw 8 sin
    tirada; Binding Band divisor 6; ticks N−1; `-end` al expirar; segundo Bind sobre atrapado no tira
    duración ni `-activate`; objetivo debilitado por el golpe no tira duración; Ghost recibe volátil y
    daño pero no `trapped` y puede cambiar; Rapid Spin/sustituto/creación de sub la quitan; la fuente que
    sale la borra silenciosa en el residual sin daño; Snap Trap no tiene inmunidad Planta en 0.11.11.
  - Curse: Fantasma `floor(135/2)=67` (Gengar 135→68) y residual `floor(235/4)=58`; **puede debilitar al
    usuario** (Gengar 59 → 0 con Curse activo sobre el rival, win rival); no Fantasma consume
    `Random(100)` y da +1 Atk/+1 Def/−1 Vel en orden spe, atk, def; bypasssub; ya maldito falla sin coste.
  - Taunt: duración 3 si el objetivo aún no movió, 4 si ya actúa/actuó (con `activeTurns > 0`); residual
    T1 3→2…; `-end` al final del turno correspondiente; `cant ... move: Taunt <Move>`; `bypasssub`.
  - Encore: duración 3 / 4 si `!willMove`; en T2 Encore + Snorlax que eligió Splash → usa Tackle (PP de
    Tackle 34→33, Splash sigue 40); `-end` al final de T4; falla sin último movimiento y con
    `flags.failencore` (Sleep Talk); `bypasssub`; cambiar lo limpia.
  - Disable: duración 5 → 4 si `willMove(target)`; T2 cant, -end al final de T5; si el objetivo ya actuó,
    dura 5 (dd 4 tras T1, -end al final de T5); falla sin último movimiento tras gastar precisión.
  - Torment: el Tackle elegido antes de Torment en el mismo turno se ejecuta; T2 Tackle deshabilitado
    (Splash), T3 Splash deshabilitado (Tackle); repetir falla tras gastar precisión; cambiar lo limpia.
  - Imprison: T1 cant Tackle elegido; T2 en request solo quedan movimientos no conocidos por el usuario
    (Swords Dance); cambiar al usuario limpia y el rival recupera Tackle.
  - Perish Song: sin RNG; T1 ambos perish3 + fieldactivate; residual T1 perish3, T2 perish2, T3 perish1,
    T4 perish0 + ambos Faint (Showdown: gana el último de la cola, p2; el motor v0 deja empate -1);
    Soundproof rival inmune (solo usuario cae), Soundproof propio no protege; cambiar ambos en T2 salva.
  - Yawn: sin tirada de precisión; `-end [silent]` + `-status slp` + `Random(2,5)` raw 0 → time 2; T3
    `cant slp` (2→1), T4 despierta y actúa; objetivo con estado → `-fail` sin tiradas; si se quema antes
    del final el trySetStatus falla silencioso sin `Random(2,5)`; Insomnia/Vital Spirit/Sweet Veil/
    Purifying Salt bloquean yawn con aviso y `moveLastTurnResult=true`; Electric Terrain bloquea yawn
    (`-activate`) y `moveLastTurnResult=false`; Misty Terrain deja aplicar yawn y bloquea el sueño con
    `-activate`; Protect y sustituto lo bloquean.
  - Destiny Bond: Mew L20 (76) DB + Tackle crítico de Snorlax L50 → `-activate Mew move: Destiny Bond`,
    cae Snorlax (Showdown win B; motor empate -1); usar Splash después quita DB (T3 Tackle letal ya no
    arrastra); reusar DB falla, quita el volátil y el siguiente Tackle letal no arrastra; `-singlemove`.
- Datos: `moves.json` ya exportaba `flags.failencore` (18 movimientos) y `volatileStatus`; no se
  modifica ningún JSON de `Data/`; `CcData` carga `failEncore` y `check_data.mjs` valida los
  `volatileStatus`, `nonGhostTarget`, flags de los movimientos nuevos, `flags.failencore` y la presencia
  de `gripclaw`/`bindingband`/`bigroot` en `items.json`.
- Sondas: 62 escenarios `m1lb_*` nuevos con dorados reales y `queueLeft` vacío, sin elecciones inválidas
  ni tiradas de más (verificado con un runner estricto además de `probe.cjs`).
- Documentación: `game/CellZero/README.md` y este plan.

## Review Focus

- **Orden de `ResolveAction`:** Encore override antes de `needsFoeTarget`/BeforeMove/PP; BeforeMove
  slp/frz→flinch→disable→taunt→imprison→confusión→parálisis→destinybond; `onPrepareHit` de Destiny Bond
  antes de `stall`, escudos, habilidades, tipo y precisión; Leech Seed TryImmunity antes de precisión;
  Yawn onTryHit antes de la intercepción del sustituto (y `onTryAddVolatile` después); la trampa parcial
  se aplica tras el daño antes de self/secundarios; el resto de estados después del bloque de sustituto.
- **RNG exacto:** Leech Seed 1 `Random(100)` (precisión 90); trampas `[acc, crit/roll]` + `Random(5,7)`
  solo al aplicar de nuevo (Grip Claw sin tirada; objetivo muerto/sustituto/ya atrapado sin tirada);
  Curse Fantasma 0, Curse no Fantasma 1 `Random(100)`; Taunt/Encore/Disable/Torment `Random(100)` de
  precisión; Imprison/Perish Song/Destiny Bond/Yawn 0 (salvo `Random(2,5)` del sueño al final de Yawn);
  Protect bloquea Yawn/Taunt/etc. sin tiradas. Todos los tests nuevos terminan con `rng.Empty()`.
- **`turnMoveResult`:** Leech Seed bloqueado por sustituto = 1 (éxito, criterio M1l-a; la spec §5.1
  decía false, se sigue al oráculo); Leech Seed inmune/de ya sembrado/fallo de precisión = 2; Yawn contra
  habilidad que bloquea yawn = 1; Yawn contra Electric Terrain = 2; resto de fallos = 2; bloqueo por
  escudo = 3.
- **Residuales:** orden 8/12/13/15/16/17/23/24 intercalado con los existentes (8 tras Restos 5,4; 9/10
  psn/brn ya existentes; 12/13 tras 10; 15–24 antes de pantallas 26). Duración de efectos con framework:
  se decrementa primero y si llega a 0 se ejecuta el fin sin `onResidual` (parcialmente atrapado no hace
  tick al expirar; Yawn despierta al expirar; Encore termina al expirar o sin PP; Perish Song emite
  `perish0` y encola faints antes de resolverlos).
- **Antes de daño/curación:** Big Root solo en la curación de Leech Seed (lado que cura); Magic Guard en
  el sembrado/maldito/atrapado bloquea el daño residual (y por tanto la curación de Leech Seed); daño de
  trampas/Curse usa `ResidualConditionDamage` (Banda Focus tira Random(10) incluso con Magic Guard no;
  Magic Guard comprobado antes); Leech Seed capa el daño al PS restante y cura esa cantidad antes de
  emitir Faint; el Faint se resuelve tras la curación.
- **Elecciones:** `IsValidMoveChoice` replica `onDisableMove` (Taunt/Disable/Encore/Torment/Imprison) y
  `BothChosen` false si se elige algo deshabilitado; `ChooseMove` no valida (patrón existente). Si no
  queda ningún movimiento legal (p. ej. Taunt con solo estados, Imprison con todas las ranuras
  compartidas) Showdown ofrecería Struggle; aquí no se modela (M1l-c) y `BothChosen` queda false: los
  tests/sondas usan movimientos legales alternativos. `IsTrapped` bloquea `IsValidSwitchChoice` solo en
  cambios voluntarios (`!pivotPending` y activo vivo), no en pivotes/reemplazos; `IsTrapped` comprueba
  fuente activa/viva/`activeTurns>0` y no Ghost.
- **Limpieza al cambiar:** `ClearSwitchVolatiles` limpia todos los volátiles nuevos (saliente y
  entrante) sin emitir eventos; `InitBattlePokemon` también. No afecta a `timesAttacked`, flags L1 ni
  objetos. `RunSpinCleanup` quita `leechSeed`/`partialTrap` (evento `Volatile` con el movimiento trampa
  como `moveId` en `partiallytrapped`) además de trampas; el sustituto quita `partiallytrapped`
  (evento `Volatile "partiallytrapped"` de M1l-a); Rapid Spin no quita Curse/Taunt/Disable/Encore/etc.
- **Compatibilidad con M1l-a:** el volátil `partialTrap*`/`leechSeed` reservado ya es funcional; en el
  test M1l-a `m1l_substitute_defog_rapidspin_and_switch` se movió la fijación manual de `leechSeed` y
  `partialTrapTurns` a después del residual de T2 para conservar los dorados originales (antes el
  placeholder no drenaba). No se cambió ninguna aserción existente.
- **Divergencias documentadas:** Showdown declara ganador al lado del último Pokémon debilitado cuando
  ambos equipos se agotan a la vez (p. ej. Perish Song en 1v1 o Destiny Bond letal) → el motor v0
  mantiene `Winner() == -1` (empate, como el resto del motor); `Curse` Fantasma puede debilitar al
  usuario (corrige la spec §5.2 que decía que no); Yawn contra Insomnia/Vital Spirit/Sweet Veil/
  Purifying Salt/Electric Terrain/Misty Terrain replica los resultados de Showdown (no la nota
  aproximada de la spec); los eventos `Failed`/`Volatile`/`Activate` son trazas del motor, no protocolo
  literal (`-fail` sin texto, `-immune`, `-block`, `-activate ... move: ...`).

---

## As-built

- **Implementado (M1l-b completo):**
  - `CcData.h/.cpp`: `MoveData.failEncore` (`flags.failencore`).
  - `CcBattle.h`: campos nuevos en `BattlePokemon`, declaraciones de API de solo lectura y
    `ResidualConditionDamage`; comentarios de `EventType::Volatile`/`Activate`.
  - `CcBattle.cpp`: `ClearSwitchVolatiles` ampliado; `Start` fija `activeTurns = 1` en iniciales;
    `IsTrapped`/API; `IsValidMoveChoice`/`IsValidSwitchChoice` con nueva legalidad; `ResolveAction`
    (Encore override; BeforeMove de Disable/Taunt/Imprison/Destiny Bond y limpieza en abortos; toggle
    de Destiny Bond; TryImmunity de Leech Seed; aplicación de trampas parciales y disparo de Destiny
    Bond en daño directo/fijo; bloque de estado para los 10 movimientos); `ApplyEndOfTurn` (residuales
    8/12/13/15/16/17/23/24); `ResidualConditionDamage`; `RunSpinCleanup` con `moveId` de la trampa.
  - `check_data.mjs`: validaciones M1l-b (verdes).
  - `tests.cpp`: 13 tests nuevos M1l-b + ajuste mínimo del setup del bloque M1l-a de Rapid Spin.
  - `probe.cjs`: 62 escenarios `m1lb_*` con dorados reales de Showdown 0.11.11, colas exactas y
    `queueLeft` vacío.
  - `README.md`: sección M1l-b (abajo).
- **Pendiente / fuera (documentado):** Struggle por falta de movimientos legales (M1l-c; hoy
  `BothChosen` false), habilidad `Contrary`/`Simple` (no modeladas en main; Curse no Fantasma usa
  `ApplyBoosts` normal), `Liquid Ooze` (no modelada), `Oblivious`/`Aroma Veil`/`Good as Gold` (no
  modeladas), `Infiltrator` (solo `flags.bypasssub`), `Mental Herb`/`Shed Shell`/`Protective Pads`
  (objetos no modelados), `trapped` de M1l-f, `Baton Pass`/`Shed Tail` (copia de volátiles no modelada),
  `partialtrappinglock` (no existe en Gen 9), ganador en KO simultáneo de equipos completos (v0 empate),
  **Destiny Bond frente a Explosion/Self-Destruct/Misty Explosion/Final Gambit** (M1l-d; el atacante cae
  por su propio movimiento: el daño directo al portador ya dispararía DB, pero esa combinación no se ha
  probado hasta que existan esos movimientos), `sleeptalk`/`sleeptime` como movimiento real (en M1l-b
  sólo se usa `sleeptalk` como ejemplo de `flags.failencore` en tests; en el motor es un no-op de estado
  hasta M1l-c), serialización de los campos nuevos (M1n-a), `maxguard`/`matblock`/`bide` (fuera),
  `uproar`/`healblock` (fuera).
- **Pruebas:** **130 tests, 6.714 comprobaciones, 0 fallos** (117 previos + 13 M1l-b; el bloque M1l-a de
  Rapid Spin ajustó solo la colocación de su setup manual de `leechSeed`/`partialTrapTurns` para conservar
  sus dorados). Los 13 tests nuevos (`m1lb_data_and_leech_seed_basic`, `m1lb_leech_seed_interactions`,
  `m1lb_partial_trap_durations_and_rng`, `m1lb_partial_trap_trapping_and_cleanup`, `m1lb_curse_forms`,
  `m1lb_taunt`, `m1lb_encore`, `m1lb_disable_and_torment`, `m1lb_imprison`, `m1lb_perish_song`,
  `m1lb_yawn`, `m1lb_destiny_bond`, `m1lb_destiny_bond_multihit_and_cleanup`) usan `ScriptedRng` y
  `rng.Empty()` en cada bloque y cubren los dorados de Showdown 0.11.11 (incluidos fallos de precisión/
  legalidad, `BothChosen` false con elecciones deshabilitadas, `IsTrapped`, Grip Claw/Binding Band/Big
  Root/Magic Guard, Curse auto-KO, multigolpe letal con DB, Yawn contra habilidades/terrenos/Protect/sub,
  Perish Song con Soundproof/switch/repetición, etc.).
- **Sonda:** **62 escenarios `m1lb_*` nuevos (725 en total: 663 previos + 62 M1l-b)**, ejecución completa
  `node game/tools/parity/probe.cjs` OK (exit 0) y `queueLeft` vacío en todos los `m1lb_*` (los 4
  `queueLeft` preexistentes de `howl_allies`, `bullet_seed`, `double_iron_bash_ko`, `bullet_seed_ko` no se
  tocan). Verificado además con un runner estricto: sin tiradas de más (`overdraw`), sin elecciones
  inválidas y con avance de turno en los 62 escenarios.
- **Verificación final:** `.\game\tools\core_tests\build.ps1` → **130 tests, 6.714 comprobaciones, 0
  fallos**; `node game\tools\build_data\check_data.mjs` → **Datos v0 OK** (951 movimientos, 317
  habilidades, 581 objetos; validaciones M1l-b verdes); `node game/tools/parity/probe.cjs` → **725
  escenarios, exit 0**; `git status` limpio tras los commits.
- **Ficheros tocados:** `game/CellZero/Source/CellZeroCore/CcBattle.h/.cpp`, `CcData.h/.cpp`,
  `game/tools/build_data/check_data.mjs`, `game/tools/core_tests/tests.cpp`,
  `game/tools/parity/probe.cjs`, `game/CellZero/README.md` y este plan. `Data/*.json` sin cambios.

## Integración con main (merge)

- **Ramas integradas:** merge de `main` `941d8f6` (M1k, revisión L1, M1l-a y docs) y después `b9b5e38` (revisión fresca de objetos: `turn.hp` en `probe.cjs`, Hydration con clima efectivo, Micle en movimientos de lado, máscaras Ogerpon-Tera) sobre `feat/m1l-b-volatiles`.
- **Conflictos resueltos (sin perder ningún lado):**
  - `CcBattle.h/.cpp`: se conservan todos los campos/API/eventos de M1k/M1l-a/M1l-b y se combinan `ClearSwitchVolatiles`, `IsValidMoveChoice`/`IsValidSwitchChoice`, `ResolveAction` (`ActiveMove`, override de Encore, BeforeMove, PP, Choice lock con `moveSlotIdx`, `lastMove*`, Z/Max, Destiny Bond, trampas y estados), `ApplyEndOfTurn` (residuales 5–27), `FinishTurn`, `SwitchIn`, `Step` y los fixes de `b9b5e38` (`skipsAccuracyStage`, `EffectiveWeatherFor` en Hydration, máscaras Ogerpon-Tera). Ajustes de fusión M1k+M1l-b:
    - Encore falla sobre objetivo Dynamaxed y, si el último movimiento fue Max (incl. Max Guard), usa `lastMoveBaseId`; Disable rechaza un último movimiento Z/Max powered; BeforeMove de Taunt/Disable/Imprison deja pasar Z de estado / Z-Max powered como Showdown; Torment usa el id del movimiento activo.
    - Destiny Bond no se activa si el atacante está Dynamaxed.
    - Los chequeos de tipo de M1l-b (inmunidad Planta de Leech Seed, Ghost de Curse y de trampas) usan `HasCurrentType` (tipos actuales con Tera/Stellar); los residuales de Leech Seed/Curse/trampas usan `baseMaxHp` (sin el ×2 de Dynamax) y mantienen los órdenes Showdown 8/12/13/15/16/17/23/24 antes de pantallas 26, G-Max 26,11 y terreno 27,7.
    - `MoveTypeEffectiveness`, Freeze-Dry/Flying Press, Z/Max, `ApplyMaxEffects`, side conditions G-Max y las fases 103→200 se mantienen tal cual main.
  - `check_data.mjs`: validaciones M1k + M1l-b.
  - `tests.cpp`: 130 tests de main (incl. `items_review_regressions` de `b9b5e38`) + 13 `m1lb_*` = 143; se mantiene el ajuste de colocación del setup de Leech Seed/trampa en `m1l_substitute_defog_rapidspin_and_switch`.
  - `probe.cjs`: 724 escenarios de main (incl. `itemsrev_*` y `turn.hp`) + 62 `m1lb_*` = 786, sin claves duplicadas.
  - `README.md`: base de main + revisión de objetos + sección M1l-b + contadores y «Aún fuera» actualizados (Binding Band/Grip Claw y Curse no Fantasma ya modelados; pendientes M1l-b+ y exclusiones de M1l-b documentados).
- **Verificación final:** `build.ps1` → 143 tests, 8.729 comprobaciones, 0 fallos; `check_data.mjs` → Datos v0 OK; `probe.cjs` → 786 escenarios, 0 errores (62 `m1lb_*` con `queueLeft` vacío); `git status` limpio.