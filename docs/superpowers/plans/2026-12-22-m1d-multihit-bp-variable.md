# M1d — Multi-golpe, `secondaries[]` y potencia variable (CellZeroCore)

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Añadir a `CellZeroCore`: movimientos multi-golpe (`multihit`: número fijo o `[2,5]` con la distribución de Showdown), `secondaries[]` (colmillos, Triple Arrows…), y potencia variable para Low Kick/Grass Knot (peso del rival), Heavy Slam/Heat Crash (ratio de peso), Stored Power/Power Trip (20 + 20 por etapa positiva), Eruption/Water Spout (`floor(150 × PS/maxPS)` mín 1) y Hard Press (`floor(100 × PS_rival/maxPS_rival)` mín 1).

**Architecture:** Datos: `moves.json` ya exporta `multihit` y `secondaries`; `CcData` gana `multihitMin/Max`, `std::vector<SecondaryData> secondaries`. `CcBattle`: `CalcDamage` acepta `basePower` opcional; `EffectiveBasePower` calcula la potencia variable por id; bucle de golpes en la rama dañina (tirada de conteo `Random(20)` tras precisión si `[2,5]`: <7→2, <14→3, <17→4, si no 5; crítico+daño por golpe; un solo evento Faint al final; daño real total para drenaje/retroceso); `secondaries[]` se tira una vez por entrada (`Random(100)` cada una).

**Spec:** `docs/superpowers/specs/2026-12-21-motor-combate-design.md` (§6.3, §8, §7 M1)

## Global Constraints

- Rama `feat/m1d-multihit` (worktree `.worktrees/m1d-multihit`); `main` en `06af8f1`.
- C++20 puro; RNG inyectable. Reglas de Showdown 0.11.11 verificadas con sonda:
  - Multi-golpe: 1 tirada de precisión; si `[2,5]` una tirada `Random(20)` (muestra 20 elementos: 7×2, 7×3, 3×4, 3×5); si número fijo sin tirada. Por golpe: crítico (`Random(critMult)`) y daño (`Random(16)`). El daño se corta al debilitar al objetivo.
  - `secondaries[]`: una tirada `Random(100)` por secundario, en orden; se aplica si `roll < chance`.
  - Potencia variable: Low Kick/Grass Knot: peso rival ≥200→120, ≥100→100, ≥50→80, ≥25→60, ≥10→40, si no 20. Heavy Slam/Heat Crash: ratio peso_atacante/peso_defensor ≥5→120, ≥4→100, ≥3→80, ≥2→60, si no 40. Stored Power/Power Trip: 20 + 20 × suma de etapas positivas. Eruption/Water Spout: `floor(150 × hp/maxHp)` mín 1. Hard Press: `floor(100 × hp_rival/maxHp_rival)` mín 1.
- Fuera de M1d (documentar en README): Gyro Ball, Electro Ball, Flail/Reversal, Population Bomb (precisión por golpe), Triple Kick/Triple Axel (precisión/potencia por golpe), Weather Ball/Terrain Pulse, multi-golpe con secundario/self propio (Scale Shot), habilidades/objetos/clima/etc.
- Sonda: nuevos dorados (ver commit previo de probe en esta rama): bullet_seed (2 golpes ×14 → 207), double_kick (2×34 → 167), fire_fang (35 → 200, brn → residual 14 → 186 + flinch), triple_arrows (48×2=96 → 139, Def −1, crítico 1/8), low_kick 107, grass_knot 193, heavy_slam_big (Snorlax→Mew, BP 120) 125, heavy_slam_small (Mew→Snorlax, BP 40) 213, stored_power (tras Danza Espada, BP 60) 202, eruption (150/175 → BP 128) 190, hard_press (185/235 → BP 78) 143.
- Revisión fresca final + arreglos Important con test; merge + push al terminar.

## Review Focus

- Orden de tiradas en multi-golpe: precisión → conteo → por golpe crítico → daño; sin tirada de conteo cuando `multihit` es número; mapa de la muestra `[2,5]` (raw 0→2, 7→3, 14→4, 17→5).
- Los golpes paran cuando el objetivo cae; Faint/Winner una sola vez; el daño real total alimenta drenaje/retroceso.
- `secondaries[]` tira una vez por entrada (aunque el objetivo caiga se consumen todas? — verificar con sonda/plan: como mínimo, se aplican solo si sigue vivo; precisar que se tiran todas).
- Potencia variable: umbrales exactos (mín 1 en Eruption/Hard Press; ratio con pesos reales de `species.json`).
- `CalcDamage` con `basePower` override no altera los tests existentes.

---

### Task 1: Datos — `multihitMin/Max` y `secondaries[]` en `CcData`
### Task 2: Sonda — dorados de los 11 escenarios (ya en probe.cjs) y comprobación de conteos 3/4/5 con `bullet_seed`
### Task 3: Motor — tests primero (rojo) → implementación → verde
### Task 4: README + revisión + merge/push

---

## As-built (lo que quedó implementado y verificado con sonda)

- **Datos:** además de `multihit`/`secondaries` (ya exportados), `build_data.mjs` exporta
  `selfBoost` en movimientos y `weighthg` en especies; `check_data.mjs` valida ambos.
  `CcData`: `MoveData.multihitMin/Max`, `selfBoostBoosts`, `secondaries[]`; `SecondaryData.chance`
  vale 100 si falta en los datos; `SpeciesData.weighthg`.
- **Multi-golpe:** precisión una vez → conteo (`Random(20)` solo para `[2,5]`; fijo sin tirada) →
  por golpe crítico + daño + `self`/secundarios. Los `secondaries[]` se tiran **por golpe** (Double
  Iron Bash y Twineedle: 1 tirada `Random(100)` por golpe); si el golpe debilita se tira su secundario
  y se corta el bucle (sonda `double_iron_bash_ko`: 1 golpe + 1 tirada de secundario; `bullet_seed_ko`:
  solo 4 tiradas). Un único `Faint`/`Winner`; drenaje/retroceso con el daño real total.
- **`secondaries[]` manda sobre `secondary`** cuando existe (Showdown los duplica; en Diamond Storm
  `secondary:{}` + `secondaries:[{}]` consume una sola tirada `Random(100)`). `secondary` queda de
  respaldo.
- **`selfBoost`** (Scale Shot, Clanging Scales, Clangorous Soulblaze): se aplica una vez tras acertar,
  sin tirada (sondas `scaleshot` 5 golpes→165, Def −1/Vel +1; `clangingscales` 196, Def −1). No hay
  movimientos multi-golpe con `self`; el código lo tiraría por golpe como Showdown.
- **Precisión/evasión:** `boosts[]` pasa a `BoostCount = 8` (`StatAccuracy`, `StatEvasion`): se
  registran, emiten eventos, se reinician al salir y cuentan para Stored Power/Power Trip (sonda
  `coil_stored_power`: Coil +1 Atk/Def/precisión → 80 BP → Snorlax 193). **No** modifican aún la
  tirada de precisión (fuera de M1d).
- **Potencia variable:** `EffectiveBasePower` por id (Low Kick/Grass Knot con `weighthg`; Heavy
  Slam/Heat Crash con ratio de `weighthg`; Stored Power/Power Trip con etapas positivas 1..7;
  Eruption/Water Spout/Dragon Energy `floor(150×hp/maxhp)` mín 1; Hard Press fórmula exacta de
  Showdown). El resto de movimientos dañinos con `basePower: 0` no soportados (Gyro Ball, Flail,
  OHKO, Counter…; 34 en total) emiten `Failed "nobp"` tras la precisión, sin crítico ni tirada de
  daño (test `unsupported_zero_bp_moves`). Weather Ball/Terrain Pulse tienen `basePower: 50` y se
  resuelven con ese BP fijo (solo correcto sin clima/terreno; documentado).
- **Sondas nuevas:** `double_iron_bash`, `double_iron_bash_ko`, `twineedle` (vs Blastoise, sin
  Synchronize), `fire_fang_ko`, `fire_fang_flinch_only`, `bullet_seed_ko`, `scaleshot`,
  `clangingscales`, `coil_stored_power`, `power_trip`, `waterspout`, `heat_crash`, `low_kick_light`
  y `dragon_energy` (añadida en revisión: 150/175 → 128 BP → Snorlax 190);
  `heavy_slam_big` se corrigió a cola `[0,23,15]` (sin crítico) → Mew 125.
- **Resultado:** 48 tests, 391 comprobaciones, 0 fallos (incluye `switch_resets_accuracy_boosts` y
  `unsupported_zero_bp_moves`).
- **Sigue fuera:** movimientos con `multiaccuracy` (Population Bomb, Triple Kick, Triple Axel),
  `onHit`/volátiles no soportados, modificadores de peso por habilidad/objeto, etapas de
  precisión/evasión en la tirada de acierto, habilidades/objetos/clima/trampas/dobles/Mega-Tera-Z-Dinamax.
