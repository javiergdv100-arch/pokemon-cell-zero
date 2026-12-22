# M1j — Terreno, pantallas y Chilly Reception (CellZeroCore)

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Añadir a `CellZeroCore` los cuatro terrenos (Electric, Grassy, Psychic, Misty) con sus movimientos, habilidades Surge y semillas, las pantallas (Reflect, Light Screen, Aurora Veil) y el pivote de Chilly Reception, fieles a Showdown 0.11.11 en individuales.

**Architecture:** `Battle` gana `terrain`/`terrainTurns` (mismo patrón que `weather`), duraciones por pantalla en `SideConds`, y un estado de pivote a mitad de turno (`pivotPending`/`pivotSide`/`pivotRemaining`) que pausa `Step()` y se reanuda con `ChooseSwitch` + `Step()`. `CalcDamage` recibe `FieldMods{terrain, reflect, lightScreen, auroraVeil}` (modificadores de potencia de terreno en `bpMod` en el orden de Showdown; pantallas al final de `finalMod`, ignoradas por críticos). `MoveData` gana `terrain`, `selfSwitch` y `breaksScreens`. `SetTerrain` dispara `TerrainChange` (semillas de activos); `SwitchIn` aplica semilla de entrada tras trampas+habilidad; `ApplyEndOfTurn` añade cura de Grassy (5,2), pantallas (26) y fin de terreno (27,7) antes de la Baya Zidra.

**Spec:** `docs/superpowers/specs/2026-12-21-motor-combate-design.md` (§6.3, §8, §7 M1)

## Global Constraints

- Rama `feat/m1j-terreno-pantallas` (worktree `.worktrees/m1j-terreno-pantallas`); `main` en `27826c4`.
- C++20 puro; RNG inyectable por `IBattleRng`; oráculo Showdown 0.11.11 con sonda `probe.cjs` (habilidad `Run Away` inerte; sin empates de velocidad entre activos porque Showdown baraja con `PRNG.shuffle`; evitar mismo objeto `sideCondition` en ambos lados si hay RNG en el paso).
- Reglas Showdown verificadas en fuente y sonda (pendiente de completar con dorados):
  - Terreno (`electric`, `grassy`, `psychic`, `misty`): duración 5; con Terrain Extender del setter 8 (también si lo pone una habilidad Surge). Mismo terreno al usar el movimiento → falla (cuenta como fallido para Stomping Tantrum/Temper Flare; gasta PP); otro terreno lo sustituye y reinicia duración; una habilidad Surge con el mismo terreno activo no lo reinicia. Residual orden 27,7: se descuenta duración y al llegar a 0 termina (`Terrain` text `none`).
  - Efectos (requieren `IsGrounded` = sin tipo Volador y sin Levitate):
    - Eléctrico: inmunidad a `slp` de grounded (sin tirada de duración de sueño); movimientos Eléctricos de atacante grounded ×5325/4096 (1.3).
    - Herboso: cura `floor(maxPS/16)`, mínimo 1, al final del turno (onResidual 5,2, antes de Hidratación/Mudar 5,3 y Restos 5,4; también en el último turno porque el terreno caduca en 27,7); movimientos Planta de atacante grounded ×1.3; Earthquake/Bulldoze/Magnitude a la mitad si el defensor está grounded (prioridad 6 en `BasePower`); Magnitude implementa su tirada `Random(100)` (10/30/50/70/90/110/150 BP) en `onModifyMove`.
    - Psíquico: grounded inmune a movimientos de prioridad > 0 de rivales (onTryHit prioridad 4, antes de tipo/precisión; sin tiradas; no aplica a objetivos `self`/aliados; sí cuenta como fallido para Stomping Tantrum — `moveThisTurnResult` queda null); movimientos Psíquicos de atacante grounded ×1.3.
    - Niebla: grounded no reciben estados primarios ni confusión (sin tiradas de duración); Dragón contra objetivo grounded ×0.5.
  - Movimientos que dependen del terreno: Rising Voltage ×2 BP si terreno eléctrico y objetivo grounded; Expanding Force ×1.5 (onBasePower) si terreno psíquico y usuario grounded (en singles `allAdjacentFoes` no cambia nada); Misty Explosion ×1.5 en niebla; Grassy Glide prioridad +1 en herboso con usuario grounded; Terrain Pulse ×2 BP y tipo según terreno si usuario grounded (Eléctrico/Planta/Psíquico/Hada); Steel Roller falla sin terreno (onTry antes de precisión, sin tiradas), con terreno 130 BP y limpia el terreno tras golpear (onHit; también si debilita; no si inmune/falla); Psyblade ×1.5 en terreno eléctrico (sin exigir grounded); Earthquake/Bulldoze/Magnitude ×0.5 en herboso contra defensor grounded.
  - Objetos: Terrain Extender (8 turnos en movimientos y habilidades), Electric/Grassy Seed (Def +1), Psychic/Misty Seed (SpD +1): se activan al entrar si el terreno coincide (onStart prioridad -1, tras trampas y habilidades de entrada) y al cambiar el terreno con el Pokémon activo (TerrainChange: activos por velocidad; sin requisito de grounded — también un Volador consume semilla); se consumen aunque la etapa ya esté al máximo (+6) y el boost no cambie.
  - Pantallas por lado: Reflect (físico ×0.5), Light Screen (especial ×0.5), Aurora Veil (ambos, no apila con Reflect/Light Screen), duración 5 (8 con Light Clay del usuario, también Aurora Veil). Misma pantalla repetida falla. Aurora Veil falla si no hay nieve o granizo activos. Se descuentan al final del turno en orden 26 (Reflect 1, Light Screen 2, Aurora Veil 10); el turno en que se pone cuenta. El crítico ignora las pantallas; el daño fijo no las aplica. En `CalcDamage` las pantallas se encadenan en `finalMod` después de habilidad/objeto.
  - Defog: quita pantallas solo del lado rival (no las propias; no cuenta como éxito por sí solo), trampas de ambos lados (sí cuenta como éxito) y limpia el terreno (aunque el movimiento falle; no cuenta como éxito). Brick Break / Psychic Fangs / Raging Bull rompen Reflect/Light Screen/Aurora Veil del lado objetivo tras acierto y superar inmunidades, antes del daño (si falla o es inmune, no rompe). Raging Bull cambia de tipo en Tauros de Paldea (Combat Lucha, Blaze Fuego, Aqua Agua).
  - Chilly Reception: movimiento de estado Hielo, pone nieve (5/8 con Icy Rock) y autoconmuta (selfSwitch). Si hay banca: el movimiento tiene éxito aunque la nieve ya estuviera activa y el turno se pausa pidiendo cambio al bando que pivota; el siguiente `Step()` introduce al nuevo activo (trampas, habilidad de entrada, semilla, Update) y luego resuelve el movimiento rival pendiente y el fin de turno; si no hay banca: no cambia y el movimiento tiene éxito solo si puso nieve (si ya estaba activa, falla). Sin `selfSwitch` para otros movimientos (U-turn, Volt Switch, etc.) en esta slice.
- Datos: `build_data.mjs` exporta `terrain` y `selfSwitch` desde Showdown y `breaksScreens` derivado de `onTryHit` (Brick Break, Psychic Fangs, Raging Bull); `check_data.mjs` valida las listas exactas.
- Fuera de M1j (documentar en README): resto de movimientos `selfSwitch` (U-turn, Volt Switch, Flip Turn, Baton Pass, Parting Shot, Shed Tail, Teleport, Revival Blessing), `selfdestruct: "always"` de Misty Explosion/Explosion/Self-Destruct (el usuario no cae), resto de habilidades/objetos, Mega/Tera/Z/Dinamax, dobles/triples, envoltorio Unreal. `Protect` sigue siendo no-op con éxito.

## Review Focus

- Orden exacto de `BasePower` de Showdown (Technician 30 → Tough Claws/Sand Force 21 → terreno 6 → `onBasePower` del movimiento 0 → Dry Skin 0) y de `ModifyDamage` (habilidad/objeto del Pokémon antes que pantallas; crítico ignora pantallas; no apila Reflect/Aurora Veil).
- Residuales: clima 1 (descuenta y tick) → Grassy 5,2 (mín 1, solo grounded, antes de Shed Skin/Hydration 5,3 y Restos 5,4) → psn/tox 9 → brn 10 → pantallas 26 (1/2/10) → terreno 27,7 (sin tick) → Baya Zidra.
- Semillas: activación por `TerrainChange` (todos los activos por velocidad, también al ponerlo el propio portador) y por entrada (prioridad -1 tras trampas y habilidad; sin grounded; se consumen a +6).
- Defog: quitar pantallas no da éxito; limpiar terreno no da éxito y ocurre aunque falle; solo quita pantallas del rival.
- Brick Break/Psychic Fangs/Raging Bull: no rompen si fallan precisión o el objetivo es inmune (tipo/habilidad); rompen antes del daño (el daño no se reduce).
- Pivote Chilly Reception: éxito/fallo con y sin banca y con nieve ya activa; pausa sin gastar tiradas de más; `BothChosen`/`Step` solo piden cambio al bando que pivota; turno cuenta una vez; trampas/entrada al entrar; movimiento rival pendiente golpea al que entra; sin banca no hay pausa.
- Magnitude: tirada `Random(100)` antes de precisión (también si luego falla o es inmune) y BP según tabla.

---

## As-built

(pendiente de completar al cerrar la slice)
