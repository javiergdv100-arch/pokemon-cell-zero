# M1g2 — Habilidades L1 (CellZeroCore)

**Goal:** Implementar en `CellZeroCore` las 47 habilidades del lote L1 de la matriz
(`docs/superpowers/specs/2026-12-22-m1-matrix-habilidades.md`): 27 de daño/stats (A), 10 de
inmunidades/estados/curación (B), 6 de precisión/crítico (C) y 4 de entrada/velocidad (D), fieles a
Showdown 0.11.11 en individuales, sin romper los 89 tests previos.

**Architecture:** Se amplían los puntos ya existentes de `CalcDamage` y `ResolveAction` con el orden de
Showdown (prioridad y velocidad para `ModifyAtk/Def/SpA/SpD`, `BasePower`, `ModifyDamage` y
`ModifyAccuracy`; tirada de crítico con `ModifyCritRatio` y anulación posterior por `Battle Armor`/`Shell
Armor`), se añaden flags de movimiento a `MoveData` (`bullet`, `sound`, `punch`, `bite`, `pulse`,
`slicing`, `powder`), inmunidades de `onTryHit` (Bulletproof/Soundproof/Well-Baked Body), inmunidad
natural a polvo de tipo Planta, inmunidades de estado en `ApplyStatus` (Sweet Veil, Pastel Veil,
Purifying Salt, Thermal Exchange, Water Bubble), cura de Regenerator al salir y de habilidades
`onUpdate`, `Early Bird` en el contador de sueño, inmunidad a flinch de Inner Focus, `onDamagingHit` de
Thermal Exchange, residual 28/2 de Speed Boost, y `onStart` de Intrepid Sword/Dauntless Shield/Supersweet
Syrup con flags persistentes por batalla. `Skill Link` se resuelve antes del nº de golpes/multiaccuracy.

**Spec:** `docs/superpowers/specs/2026-12-22-m1-matrix-habilidades.md` (§3 Lote L1, §4.1–4.4, §5, §6).

## Global Constraints

- Rama `feat/m1-abilities-l1` (worktree `.worktrees/m1-abilities-l1`), sin push/merge.
- C++20 puro, sin headers UE; RNG solo por `IBattleRng`; sin CAP/Custom; no romper los 89 tests/4.866
  comprobaciones previas; `check_data` OK; `probe.cjs` completo sin errores.
- Habilidades L1 (ids exactos):
  - A (27): `blaze defeatist dragonsmaw flareboost furcoat heatproof hustle icescales ironfist marvelscale megalauncher neuroforce overgrow prismarmor rockypayload sharpness skilllink sniper steelworker steelyspirit strongjaw swarm tintedlens torrent toxicboost transistor waterbubble`.
  - B (10): `bulletproof earlybird innerfocus pastelveil purifyingsalt regenerator soundproof sweetveil thermalexchange wellbakedbody`.
  - C (6): `battlearmor compoundeyes merciless shellarmor superluck victorystar`.
  - D (4): `dauntlessshield intrepidsword speedboost supersweetsyrup`.
- Reglas Showdown verificadas en fuente (`abilities.js`, `battle-actions.js`, `battle.js`):
  - `CalcDamage`: Hustle hace `modify(Atk, 1.5)` directo (prio 5) antes de encadenar el resto; el resto de
    `ModifyAtk/SpA` se encadena por prioridad y velocidad (habilidad atacante/defensor, objeto Choice prio
    1) y se aplica una vez; `ModifyDef/SpD`: clima (prio 10, modify directo) → Fur Coat/Marvel Scale (prio
    6, Def) → Eviolite (2) / Chaleco (1); `BasePower`: Technician 30 → Iron Fist 23 → Steely Spirit 22 →
    Tough Claws/Sand Force 21 → Sharpness/Strong Jaw/Mega Launcher/Flare Boost/Toxic Boost 19 → Dry Skin
    17 → terreno 6 → `onBasePower` del movimiento 0; `ModifyDamage`: Prism Armor (Filter/Solid Rock),
    Ice Scales, Multiscale; Tinted Lens ×2 a poco eficaz; Neuroforce ×5120/4096 a supereficaz; Sniper
    ×1.5 en crítico; sin cambiar el orden existente con objetos/pantallas.
  - `ModifyCritRatio`: Super Luck +1; Merciless = 5 (tope 4, consume `Random(1)`) si el objetivo ya está
    psn/tox; Battle Armor/Shell Armor consumen la tirada de crítico y lo anulan (`crit = false`, sin evento
    `Crit`).
  - `ModifyAccuracy`: Sand Veil/Snow Cloak (prio 0, ×3277/4096) → Hustle físico / Compound Eyes
    (×5325/4096) / Victory Star (×4506/4096) del atacante (prio -1), encadenados y aplicados solo si el
    resultado es entero (multiaccuracy).
  - `onTryHit` (antes de tipo y precisión, sin tiradas): Bulletproof (`flags.bullet`), Soundproof
    (`flags.sound`), Well-Baked Body (Fuego + Def +2). Inmunidad natural a polvo para tipo Planta
    (`flags.powder`) antes de precisión. Water Absorb/Volt Absorb/etc. se conservan.
  - Estados: Sweet Veil bloquea `slp`; Pastel Veil bloquea `psn/tox` y cura al entrar/cambiar (onStart /
    onAnySwitchIn / onUpdate); Purifying Salt bloquea cualquier estado primario (no confusión); Thermal
    Exchange y Water Bubble bloquean `brn` y curan quemadura en Update. Heatproof divide entre 2 el daño
    residual de quemadura (mínimo 1).
  - `Early Bird` resta 2 al contador de sueño (despierta y actúa antes); `Inner Focus` bloquea flinch
    (la tirada del secundario se consume); `Regenerator` cura `floor(maxPS/3)` al salir (alive).
    `Thermal Exchange` da Atk +1 al recibir daño de un movimiento de Fuego (si sigue vivo).
  - `Skill Link`: `multihit` pasa a máximo sin `Random(20)` y elimina `multiaccuracy`.
  - `Speed Boost`: residual 28/2, +1 Vel (antes del Update/Baya Zidra final).
  - `Intrepid Sword`/`Dauntless Shield`/`Supersweet Syrup`: una vez por batalla por Pokémon (flags
    persistentes a cambios); Supersweet Syrup baja Evasión −1 al rival activo.
- Datos: `build_data.mjs` ya exporta `flags` completos en `moves.json`; no hace falta regenerar JSON.
  `CcData` parsea `bullet/sound/punch/bite/pulse/slicing/powder` a `MoveData`; `check_data.mjs` valida
  los counts/listas exactas.
- Sondas: escenarios `m1g2_*` en `probe.cjs` con dorados de Showdown real; sin empates de velocidad
  entre activos (evita `PRNG.shuffle`); `Run Away` como habilidad inerte; colas estáticas.
- Fuera de M1g2 (documentar en README): resto de habilidades L2/L3/X de la matriz (incluidas las que
  comparten hooks: Static/Flame Body, Clear Body, Contrary, Unaware, Mold Breaker, Air Lock, Overcoat,
  Sheer Force, Serene Grace, etc.), Mega/Tera/Z/Dinamax, dobles.

## Review Focus

- Orden exacto de Showdown en `CalcDamage`: Hustle directo vs cadena; prioridad 6/5 de Heatproof,
  Purifying Salt, Thick Fat, Water Bubble (Fuego) y prioridad 1 de Choice; BasePower; ModifyDamage con
  `typeMod`/`crit`.
- Crítico: la tirada se consume aunque Battle Armor/Shell Armor la anulen; Merciless consume `Random(1)`
  solo contra psn/tox; Super Luck usa `Random(8)`; `willCrit` no tira.
- Precisión: mods del defensor (prio 0) antes que los del atacante (prio -1); un solo `modify` al final;
  en multiaccuracy solo si el valor es entero; Hustle solo físico; Compound Eyes/Victory Star a todo
  movimiento con precisión numérica.
- `onTryHit`: inmunidades sin consumir tirada de precisión (Bulletproof/Soundproof/Well-Baked Body);
  Well-Baked Body sube Def +2 (aunque falle el boost sigue siendo inmune); polvo natural de Planta antes
  de precisión; no afecta a movimientos de lado/campo.
- Estados: Sweet Veil solo `slp`; Pastel Veil solo `psn/tox`; Purifying Salt todos los primarios pero no
  confusión; Water Bubble/Thermal Exchange solo `brn`; Heatproof mitad de quemadura con mínimo 1;
  ninguna de estas inmunidades consume `Random(2,5)`/`Random(2,6)`.
- `Early Bird` con sueño de duración 2 despierta en el primer intento; Inner Focus consume el `Random(100)`
  del secundario de flinch y luego no aplica; Thermal Exchange da Atk +1 tras el golpe de Fuego (si vive).
- `Regenerator` cura antes de limpiar el estado al salir; `Speed Boost` en residual 28/2; flags
  `swordBoostUsed`/`shieldBoostUsed`/`syrupUsed` no se limpian al cambiar.
- `Skill Link`: Bullet Seed 5 golpes sin `Random(20)`; Population Bomb 10 golpes sin tiradas de
  precisión por golpe.

---

## As-built

(pendiente: se completa al cerrar la slice)
