# M1k — Mega Evolución, Teracristalización, Z-movimientos y Dynamax/Gigantamax (CellZeroCore)

> **Estado:** especificación de investigación, previa a implementación. No modifica el motor.
> **Oráculo:** `pokemon-showdown@0.11.11` instalado en `C:\Users\Javier\AppData\Local\Temp\opencode\sd_cache\node_modules\pokemon-showdown` (`dist/sim/*.js`, `dist/data/*.js`), verificado en fuente y con batallas reales usando RNG guionizado en `gen9nationaldexag` (Mega/Tera/Z), `gen9customgame` (comprobaciones de Mega) y `gen8customgame` (Dynamax; en 0.11.11 `gen8customgame` permite además Mega y Z, pero no Tera).
> **Motor objetivo:** `game/CellZero/Source/CellZeroCore` (`CcBattle.h/.cpp`, `CcData.h/.cpp`, `CcJson.*`), datos en `game/CellZero/Data/*.json` (generador `game/tools/build_data/build_data.mjs`, validador `check_data.mjs`), sonda `game/tools/parity/probe.cjs`, tests `game/tools/core_tests/tests.cpp`.
> **Referencias del repo:** `docs/superpowers/specs/2026-12-21-motor-combate-design.md` (§6.4 reglas Cell Zero, §6.3 mecanismos), `game/CellZero/README.md` (sección CellZeroCore), `docs/superpowers/specs/2026-12-22-m1l-volatiles-movimientos.md` (Protect/Sustituto/Taunt/Encore/Disable/Torment/`stall`, que esta spec reutiliza), `2026-12-22-m1n-exp-serializacion-paridad.md` (serialización/paridad).
> **Numeración de líneas:** corresponde a los ficheros de `pokemon-showdown@0.11.11` (build `dist`, con source maps); las citas son `fichero:línea` o `fichero:línea-línea`.

Convenciones:

- `random(n)` = `Random(n)`; `randomChance(a,b)` consume **un** `Random(b)` y compara `< a`; `random(m,n)` devuelve entero en `[m,n)`.
- `modify(v, mod4096) = floor((v*mod4096 + 2047)/4096)` (ya es `ModifyDamage`); `trunc(x)` = truncamiento hacia cero (como `Math.trunc`); `floor`/`ceil` normales.
- “PS” = HP; `maxPS` = `stats[StatHp]` en el motor (en Showdown `maxhp`); `baseMaxPS` = PS máximos sin Dynamax (`baseMaxhp` en Showdown).
- Los mensajes de protocolo se citan como `-mega`, `-primal`, `-burst`, `-terastallize`, `-zpower`, `-zbroken`, `-start ... Dynamax`, `-end ... Dynamax`, `-detailschange`, `-heal`, `-boost`, `-unboost`, `-clearnegativeboost`, `-activate`, `-singleturn`, `-immune`, `-fail`, `-miss`, `-block`.
- **Estado** = campos nuevos propuestos en `BattlePokemon`/`Battle`; **Evento** = `EventType`/`Event` del motor.
- Los escenarios marcados **[G]** tienen número dorado obtenido ejecutando Showdown 0.11.11 real con la cola de tiradas indicada; están resumidos en §7.4.

---

## 0. Resumen ejecutivo y decisiones Cell Zero

La especificación cubre cuatro mecanismos que comparten la misma “capa de gimmick por turno”: se declaran junto al movimiento del activo, se ejecutan **antes** de los movimientos (salvo el Z-movimiento, que es el propio movimiento) y tienen límites por bando y batalla.

**Reglas Cell Zero M1 (decisión cerrada en esta spec; ver §5 para justificación y alternativa):**

| Regla | Cell Zero M1 | Showdown 0.11.11 |
|---|---|---|
| Mega / Ultra Burst | 1 por bando y batalla (`megaUsed[side]`). Excluyente con Dynamax: si un bando usa o declara Mega, no puede usar Dynamax nunca, y viceversa (`megaUsed`/`dynamaxUsed` se bloquean mutuamente). | 1 por bando; en gen9 Nacional Dex funciona con `+tag:past`/`+tag:future`; en gen8customgame también. |
| Primal Reversion | Automática al entrar (Red/Blue Orb); **no** consume el cupo de Mega ni bloquea Dynamax por sí misma; el Pokémon primal no puede Tera ni Dynamax. | Igual (handler del objeto, no acción de jugador). |
| Teracristalización | 1 por bando y batalla (`teraUsed[side]`); tipo elegido al usarla (`SetTeraChoice(side, type)`, 18 tipos + `stellar`). | 1 por bando; `teraType` fijado en el set (`set.teraType`, por defecto primer tipo). |
| Z-movimiento | 1 por bando y batalla (`zMoveUsed[side]`); requiere cristal Z equipado acorde al movimiento base. | Igual. |
| Mismo Pokémon | Se replican las incompatibilidades de Showdown: cristal Z bloquea Tera y Dynamax; piedra Mega (o Rayquaza con Ascenso Draco) bloquea Tera; Mega/Primal/Ultra bloquea Dynamax; **Dynamax y Tera tampoco coexisten en el mismo Pokémon** (decisión Cell Zero; Showdown no los combina porque Dynamax no existe en gen 9). | Tera+Z, Mega+Tera, Mega+Z, Dynamax+Z y Dynamax+Tera son imposibles en el mismo Pokémon. |
| Declaración | Mega, Dynamax, Tera y Z se declaran junto a un movimiento (`ChooseMove` + `SetXChoice`); no se puede Mega/Tera/Dynamax al cambiar. | Igual (`move N mega|dynamax|terastallize|zmove`). |
| Resumen por combate | **1 Mega o 1 Dynamax + 1 Tera + 1 Z** repartidos entre los Pokémon del equipo. | — |

Consecuencia práctica en individuales: el activo usa como máximo una de {Mega/Ultra, Dynamax, Tera, Z} por turno, pero el equipo puede usar las tres gimmicks permitidas en Pokémon distintos. Esta es la lectura compatible con “Tera y Z se pueden usar además de la Mega o el Dinamax elegido” de §6.4 del diseño sin inventar combinaciones que el oráculo no sabe simular.

**Prioridades de acción en la cola de Showdown** (`battle-queue.js:77-95`): `switch=103`, `megaEvo=104`, `runDynamax=105`, `terastallize=106`, `priorityChargeMove=107`, `move=200`, `residual=300`. Menor `order` se ejecuta antes; dentro del mismo `order`, mayor `priority` y luego mayor `speed`; empates con `speedSort`/`PRNG.shuffle`. Consecuencias:

1. Todos los cambios/retiradas (103) → Megas/Ultra (104) → Dynamax (105) → Tera (106) → movimientos (200).
2. Tras cada acción de gimmick, si la siguiente acción de la cola es `move` o `runDynamax`, Showdown **recalcula la velocidad de todas las acciones pendientes y reordena** (`battle.js:2403-2409`; en gen 7 había un caso especial con `megaEvo`, `battle.js:2339-2349`). Por eso la velocidad de la forma Mega cuenta en el **mismo turno** (verificado [G] M1/M1b).
3. Entre dos Megas (ambas order 104) el orden usa la velocidad **pre-Mega** (la cola se ordena en `commitChoices` antes de ejecutar nada, `battle.js:2471-2491`; no hay re-sort entre acciones 104 porque `peek()` sigue siendo `megaEvo`, no `move`). Lo mismo entre dos Tera/Dynamax.
4. Mega, Dynamax y Tera se ejecutan aunque el usuario duerma/esté paralizado/confuso (el chequeo de `BeforeMove` ocurre dentro de la acción `move`, posterior). Verificado [G] X6 para Dynamax dormido y por código para Mega/Tera (orden 104/106 < 200).
5. Las acciones de gimmick no consumen precisión ni tiradas de daño; las de Mega/Dynamax/Tera consumen la tirada de desempate `Random(2)` solo si hay empate de velocidad entre acciones del mismo `order`.

---

## 1. Mega Evolución (y Ultra Burst)

### 1.1 Fuente Showdown

- `battle-actions.js` `canMegaEvo` (L1546-1558), `canUltraBurst` (L1559-1564), `runMegaEvo` (L1565-1579).
- `battle-queue.js` `resolveAction` (L106-151): al resolver una acción `move` con `action.mega` inserta antes una acción `megaEvo` (también `megax`/`megay`, que en 0.11.11 no tienen implementación en `BattleActions`; el sufijo válido es `mega` y `ultra`).
- `battle.js` `runAction` caso `megaEvo` (L2226-2228) y reordenación de velocidades (L2403-2409).
- `pokemon.js`: constructor `canMegaEvo/canUltraBurst` (L243-246), `setSpecies` (L985-1013), `formeChange` (L1019-1074), `updateMaxHp` (L1075-1083), `setAbility` (L1427-1461), `clearVolatile` (L1084-1129).
- `side.js` `chooseMove` errores de mega/ultra (L523-545) y `choice.mega/ultra` (L581, L591-592).
- `data/items.js`: `megaStone` en las piedras (p. ej. `blastoisinite` L573-584), `onTakeItem` impide quitar la piedra a su especie; `ultranecroziumz` L7400.

### 1.2 Requisitos y cálculo de la forma Mega

`canMegaEvo(pokemon)` exacto (traducido a datos del motor; el motor debe guardar `baseSpeciesId` del set y `speciesId` actual):

1. Sea `S` = especie inicial del Pokémon (`pokemon.baseSpecies` en Showdown = especie del set; en el motor `baseSpeciesId`), `item` = objeto equipado; `altForme` = primera de `S.otherFormes` si existe y es Mega.
2. **Caso Rayquaza (sin piedra):** si `altForme.isMega && altForme.requiredMove && baseMoves contiene requiredMove (toID) && !item.zMove` → devuelve `altForme.name` (`Rayquaza-Mega`, `requiredMove: Dragon Ascent`). `baseMoves` son las 4 ranuras originales del set (no movimientos transformados/copiados). El cristal Z lo bloquea (`!item.zMove`). En `Data`: `rayquazamega.requiredMove = "Dragon Ascent"`.
3. Si `!item.megaStone` → `null` (Ultra Burst se evalúa aparte: `Necrozma-Dawn-Wings` o `Necrozma-Dusk-Mane` + `ultranecroziumz` → `Necrozma-Ultra`).
4. `m = item.megaStone[S.name]` (clave = nombre de la especie/forma inicial, p. ej. `Charizard`, `Floette-Eternal`, `Zygarde-Complete`, `Meowstic-F`, `Magearna-Original`, `Tatsugiri-Droopy`). Si existe y `dex.species.get(m).gen >= 9` → devuelve `m` (megas “Future” de Legends Z-A).
5. Si no, `m = item.megaStone[S.baseSpecies]` (clave = nombre de la especie base, p. ej. `Charizard` para `Charizard-Mega-X`); devuelve `m` si existe y `m !== S.name`.
6. En otro caso `null`.

Notas verificadas:

- `canMegaEvo` y `canTerastallize` se calculan **una vez en el constructor** del Pokémon (`pokemon.js:243-248`) y no se recalculan si el objeto cambia después (Truco/Robo). Un Ditto con `Charizardite X` que usa Transform sobre un Charizard **no** puede Mega Evolucionar (`canMegaEvo` se calculó para Ditto = `null`; verificado [G] TR1; el error de elección es `Ditto can't mega evolve`). Un Pokémon transformado que ya podía mega antes de Transform conserva el flag cacheado en Showdown (caso raro no verificado en batalla; en el motor se recomienda cachear `megaFormId` al iniciar batalla, ver §6).
- `item.megaStone` en `items.json` está exportado con **nombres EN** (`{"Charizard":"Charizard-Mega-X"}`); `build_data.mjs` debe normalizarlos a ids (`charizard` → `charizardmegax`). `items.json` ya trae `itemUser` (no se usa para Mega; sí para Z).
- Piedra Mega de otra especie (p. ej. Pikachu con `Charizardite X`): `canMegaEvo = null` y **sí** puede Tera (verificado [G] A7c: `canTera: "Electric"`, Tera Electric funciona).
- Rayquaza con `Normalium Z` y Ascenso Draco: `canMegaEvo = null` (por `!item.zMove`), `canZMove` ofrece `Breakneck Blitz` para Extreme Speed, `canTera = null` (por `item.zMove`).
- Una vez usada la Mega en el bando, `runMegaEvo` pone `canMegaEvo = false` (o `canUltraBurst = null`) a **todos** los `side.pokemon`; un segundo portador de piedra no puede Mega (verificado [G] A3: `Pidgeot can't mega evolve`; request `canMegaEvo:false`).
- Un Pokémon que ya es Mega no puede volver a Mega (su `speciesId` es mega, `megaUsed[side]` true).

### 1.3 Momento y orden

- La Mega se declara **solo junto a un movimiento** (no al cambiar ni en reemplazo). En Showdown es el sufijo de la elección (`move N mega`): `side.js:524-538`, `battle-queue.js:115-120`.
- Acción `megaEvo` con `order 104`, antes de Dynamax (105), Tera (106) y movimientos (200). Entre varias Megas el orden es por velocidad **pre-Mega**; tras ejecutar la(s) Mega(s), la cola se reordena con las velocidades **post-Mega** antes de resolver movimientos (`battle.js:2403-2409`). Verificado [G] M1/M1b: Beedrill L50 0 EV (Vel 95) vs Mew (Vel 120), ambos Splash: sin Mega usa primero Mew; con `move 1 mega` Mega-Evoluciona (Vel 165) y usa Splash **antes** que Mew.
- La Mega ocurre aunque el usuario no pueda moverse después (sueño, parálisis total, confusión, flinch): la acción 104 se ejecuta antes de la acción `move`, y `BeforeMove` (slp/frz/flinch/confusión/par) está dentro de `runMove` (`battle-actions.js:230-236`). Verificado [G] A9 (dormido: `-mega` y luego `-curestatus slp`/movimiento; con sueño de más duración, `-mega` y luego `cant ... slp`).
- Mega + Z en la misma elección: imposible (la piedra Mega ocupa el objeto y un cristal Z bloquea `canMegaEvo` en Rayquaza); `side.js` solo admite un sufijo de evento por movimiento.

### 1.4 Efecto del cambio de forma (`formeChange(speciesId, item, true)`)

Orden exacto (`pokemon.js:1019-1074`, `setSpecies` L985-1013, `setAbility` L1427-1461):

1. `setSpecies(megaSpecies)`: `types = megaSpecies.types` (enforce; sobrescribe cambios de tipo como Soak), `weight`/`weighthg` de la mega, `apparentType`, `knownType=true`; recalcula `storedStats` desde `baseStats` con nivel/naturaleza/IV/EV (en el motor `CalcBattleStat` con los mismos `iv/ev/nature`); **no** toca `hp` todavía. `baseStoredStats` se actualiza (no es Transform).
2. `updateMaxHp`: recalcula `baseMaxHp` desde la nueva especie; si cambia (ninguna Mega/Primigenia cambia el PS base respecto a la especie que se transforma; el único caso con `baseStats.hp` distinto en datos es `Zygarde-Mega` 216 vs `Zygarde` 108, pero su especie de partida es `Zygarde-Complete`, que ya tiene 216 — verificado [G] ZYG: 291/291 → 291/291), conserva el daño recibido: `hp = max(1, nuevoMaxPS - (maxPS_viejo - hp_viejo))`; si no cambia, nada.
3. `detailschange` + mensaje `-mega|pokemon|nombreBase|piedra` (o `-burst` para Ultra Burst con `[piedra]`; `-primal` para Primal).
4. `canTerastallize = null` (la Mega **no** podrá Tera; verificado `canTera:null` tras Mega).
5. `this.baseSpecies = megaSpecies` (en Showdown), `formeRegression = true`, `moveThisTurnResult = true`.
6. Nueva habilidad: `species.abilities["0"]` vía `setAbility(ability, null, null, true)`: **dispara `End` de la habilidad vieja y `Start` de la nueva** (`setAbility` L1439-1459). Por eso **sí** se activan habilidades de entrada de la Mega en el momento de Mega-Evolucionar: Mega Manectric Intimidate baja Atk −1 al rival (verificado [G] M3, log `-ability ... Intimidate|boost`, `-unboost ... atk|1`), Mega Charizard Y Drought pone sol antes del movimiento del mismo turno (verificado [G] A5), Mega Rayquaza Delta Stream, etc.
7. **Se conservan:** PS actuales (y `hp`), boosts de etapas (`boosts`), estado primario (`status`), volátiles (confusión, flinch, sustituto, protect…), objeto equipado (la piedra Mega sigue equipada; no se consume), `pp`, `happiness`, `timesAttacked`, `choice` etc. **No** se disparan trampas ni habilidades de entrada de “switch-in” (no es un cambio): solo `Start` de la habilidad nueva.
8. La Mega no cambia el orden de las etapas ya aplicadas ni la velocidad de acciones ya ejecutadas; la nueva velocidad se usa para el reorden de movimientos del mismo turno (§1.3).
9. El objeto Mega sigue equipado y `onTakeItem` de las piedras devuelve `false` si la especie base coincide (`items.js:578-580` y equivalentes): no se puede quitar con Knock Off/Trick a su portador legítimo (verificado [G] KOMEGA: Knock Off a Charizard con Charizardite X hace daño pero no quita el objeto). La piedra no tiene ningún efecto adicional tras Mega-Evolucionar.

Ejemplos dorados de stats (L50, 31 IV, 0 EV, naturaleza neutra → `floor((2*base+31)*0.5)+5`, PS `+60`):

| Pokémon | Antes | Después de Mega | Habilidad |
|---|---|---|---|
| Beedrill [G] M1/A3 | 140 PS; Atk 110, Def 60, SpA 65, SpD 100, Vel 95; Swarm | 140 PS; Atk 170, Def 60, SpA 35, SpD 100, Vel 165; Adaptability | — |
| Garchomp [G] M2 | 183 PS; Atk 150, Def 115, SpA 100, SpD 105, Vel 122; Sand Veil | 183 PS; Atk 190, Def 135, SpA 140, SpD 115, Vel 112; Sand Force | Recibe Tackle (252 Atk Snorlax) 33 → 150/183; Mega: sigue 150/183; Dragon Claw (roll 15, sin crítico) hace 102 a Snorlax 0 EV (235→133) |
| Manectric [G] M3 | 145 PS; Static | 145 PS; Atk 105, Def 95, SpA 165, SpD 105, Vel 165; Intimidate | Baja Atk del rival −1 al mega |

### 1.5 Interacciones con Mega

- **Trampas/clima/terreno:** Mega no es una entrada; no dispara Stealth Rock/Spikes/TSpikes/Web ni `switch-in` de habilidades. Si la nueva habilidad tiene `Start` (Drought, Drizzle, Sand Stream, Snow Warning, Intimidate, Delta Stream, Desolate Land? no hay Mega con Desolate Land…), su efecto ocurre **dentro de la acción 104**, antes de los movimientos. Si dos Megas con clima se activan en el mismo turno, el orden es por velocidad pre-Mega y el clima de la última Mega prevalece.
- **Tera/Z/Dynamax:** Mega bloquea Tera (misma piedra y `canTerastallize=null`), no puede usar Z (no lleva cristal) y bloquea Dynamax (`getDynamaxRequest`: `species.isMega` y `canMegaEvo`). En Cell Zero además `megaUsed[side]` bloquea `dynamaxUsed[side]`.
- **Cambio voluntario posterior:** el Pokémon sigue siendo su forma Mega (no revierte) y no puede volver a Mega; al salir y entrar no se repite `-mega` ni `Start` de habilidad por Mega (sí los de entrada normales).
- **Transform:** ver §1.2 (Ditto no puede Mega aunque se transforme en Charizard con la piedra; el flag se calcula al inicio).
- **Habilidades de la Mega con efecto continuo** (Parental Bond, Shadow Tag, Tough Claws, Adaptability, Sand Force, Pixilate, etc.): el motor debe modelarlas desde `speciesId` actual; las ya implementadas (Adaptability, Tough Claws, etc.) leen `abilityId`, que cambia con la Mega. `EV`/`IV`/`naturaleza` no cambian.
- **Muerte:** si la Mega muere, `megaUsed[side]` sigue true (no se recupera el cupo).

### 1.6 Primal Reversion (Kyogre/Groudon)

- **No es una acción de jugador**: la dispara el objeto equipado al entrar en combate (`items.js:597-615` `blueorb`, `5163-5178` `redorb`, ambos `isPrimalOrb: true`, `onSwitchInPriority: -1`):
  - `Blue Orb` + Kyogre (especie base `Kyogre`, no transformado) → `Kyogre-Primal` (`kyogreprimal`, Water, Primordial Sea).
  - `Red Orb` + Groudon (no transformado) → `Groudon-Primal` (`groudonprimal`, Ground/Fire, Desolate Land).
  - Se conserva el objeto, no se consume, y **no** cuenta como Mega usada (verificado [G] M4: Groudon@RedOrb + Beedrill@Beedrillite; tras salir Groudon y entrar Beedrill, `canMegaEvo:true` y Mega funciona).
- **Orden en la entrada** (verificado [G] X8): `switch` → **trampas con el tipo de la forma base** → `detailschange` → `-primal` → nueva habilidad (`Desolate Land`/`Primordial Sea`) y su clima. Prueba X8: Mew pone Stealth Rock en el lado de Groudon; Groudon L50 (175 PS, tipo base Tierra) entra y recibe **10** de SR (`175 × 0.5 / 8 = 10.9 → 10`, Roca vs Tierra 0.5×); si el SR se calculara con el tipo primal (Tierra/Fuego, 1×) serían 21. Después: `detailschange|...|Groudon-Primal`, `-primal|...|Red Orb`, `-weather|DesolateLand`.
- **Efecto:** `formeChange(primal, item, true)` igual que Mega (§1.4): stats recalculados, nueva habilidad con `Start` (activa clima extremo), `canTerastallize = null`, tipo primigenio. Groudon-Primal L50 0 EV [G] A6: 175 PS, Atk 200, Def 180, SpA 170, SpD 110, Vel 110; Kyogre-Primal: 175 PS, Atk 170, Def 110, SpA 200, SpD 180, Vel 110. `canMegaEvo:null`, `canTera:null`. En el mismo turno el clima extremo ya está activo (A6: Origin Pulse de Kyogre falla por `[from] Desolate Land`).
- Si Groudon/Kyogre está transformado, el objeto no revierte (`!pokemon.transformed`).
- **Decisión Cell Zero:** Primal Reversion se implementa como cambio de forma automático en `SwitchIn` (después de trampas, antes de la habilidad de entrada normal si se reordena; ver §6.4), no consume `megaUsed` y no es bloqueada por el modo Dynamax. Un Groudon/Kyogre primal no puede Dynamax (`species.isPrimal` / `getDynamaxRequest`) ni Tera (`canTerastallize=null`), coherente con Showdown.

### 1.7 Ultra Burst

- Mismo carril que Mega (`canUltraBurst`, `runMegaEvo` usa `canMegaEvo || canUltraBurst`, `side.js` lo trata como `mega`): requiere `Necrozma-Dusk-Mane` o `Necrozma-Dawn-Wings` + `Ultranecrozium Z`; el sufijo de elección es `move N ultra`; consume el cupo de Mega (`megaUsed[side]`).
- Efecto (`formeChange("Necrozma-Ultra", item, true)`, `pokemon.js:1036-1038`): log `-burst|...|Ultranecrozium Z`; `Necrozma-Ultra` (Psychic/Dragon, Neuroforce). Verificado [G] M6: T1 `move 1 ultra` → `detailschange|... Nekrozma-Ultra`, `-burst`, Photon Geyser; el request pasa a ofrecer `canZMove:["Light That Burns the Sky", null]` (el objeto sigue siendo cristal Z); T2 `move 1 zmove` → Light That Burns the Sky (200 BP Psychic Special, ignora habilidades, físico si Atk>SpA) hace 162 a Snorlax 252 PS (185→23).
- Bloquea Tera y Dynamax por `item.zMove` (el objeto es también cristal Z) y por `species.forme === "Ultra"`; `canZMove` deja de ofrecerse si el Pokémon está transformado y es Mega/Primal/Ultra (`battle-actions.js:1229-1231`).
- **Alcance:** incluir en el slice de Mega (es una entrada de datos + una rama de `CanMegaEvolve`/`RunMegaEvolve`); el Z-move específico `lightthatburnsthesky` cae en la tabla de Z específicos (§3.4).

### 1.8 Catálogo de datos Mega/Primigenia (Showdown 0.11.11, `Dex.mod('gen9')`)

Conteos exactos (sin CAP/Custom):

- **97 especies Mega** (`isMega`): **48 “Past”** (Gen 6/7, incluye `rayquazamega`) y **49 “Future”** (nuevas de Legends Z-A en este Dex: `raichumegax/y`, `clefablemega`, `victreebelmega`, …, `baxcaliburmega`). 87 especies base distintas tienen al menos una Mega; 9 especies tienen >1 Mega: Charizard (X/Y), Raichu (X/Y), Mewtwo (X/Y), Absol (Mega/Mega-Z), Garchomp (Mega/Mega-Z), Lucario (Mega/Mega-Z), Meowstic (M/F), Magearna (Mega/Original-Mega), Tatsugiri (3 formas).
- **92 objetos con `megaStone`**: 47 Past + 45 Future. `magearnite` cubre 2 formas, `meowsticite` 2, `tatsugirinite` 3 → 96 formas Mega; la 97.ª es Rayquaza-Mega (sin piedra, `requiredMove: Dragon Ascent`). `crucibellite` (CAP) queda excluida por `build_data.mjs`.
- **2 especies Primigenias** (`isPrimal`): `groudonprimal` (`changesFrom: Groudon`, `requiredItem: Red Orb`, Desolate Land), `kyogreprimal` (`changesFrom: Kyogre`, `requiredItem: Blue Orb`, Primordial Sea).
- **131 especies con `requiredItem`** y **3 con `requiredMove`** en total (incluye Megas, Primales, Ogerpon, etc.); `battleOnly` en 129; `changesFrom` en 235.
- `species.json` actual contiene las 97 megas y las 2 primigenias (con `forme`, `baseSpecies`, `baseStats`, `types`, `abilities`, `weighthg`, `gen`, `isNonstandard`), pero **no** exporta `isMega`, `isPrimal`, `requiredItem`, `requiredMove`, `changesFrom`, `battleOnly`, `cannotDynamax`, `canGigantamax` (ver §6.7).
- `items.json` contiene las 92 piedras con `megaStone` (claves EN) e `itemUser`, y `redorb`/`blueorb` con `itemUser` pero **sin** `isPrimalOrb` (no están en `megaStone`); `ultranecroziumz` con `zMove`/`zMoveFrom`/`itemUser`.

**Lista completa de piedras Mega (id: especie base → mega; `Past`):**

```
abomasite: abomasnow→abomasnowmega        absolite: absol→absolmega
aerodactylite: aerodactyl→aerodactylmega  aggronite: aggron→aggronmega
alakazite: alakazam→alakazammega          altarianite: altaria→altariamega
ampharosite: ampharos→ampharosmega        audinite: audino→audinomega
banettite: banette→banettemega            beedrillite: beedrill→beedrillmega
blastoisinite: blastoise→blastoisemega    blazikenite: blaziken→blazikenmega
cameruptite: camerupt→cameruptmega        charizarditex: charizard→charizardmegax
charizarditey: charizard→charizardmegay   diancite: diancie→dianciemega
galladite: gallade→gallademega            garchompite: garchomp→garchompmega
gardevoirite: gardevoir→gardevoirmega     gengarite: gengar→gengarmega
glalitite: glalie→glaliemega              gyaradosite: gyarados→gyaradosmega
heracronite: heracross→heracrossmega      houndoominite: houndoom→houndoommega
kangaskhanite: kangaskhan→kangaskhanmega  latiasite: latias→latiasmega
latiosite: latios→latiosmega              lopunnite: lopunny→lopunnymega
lucarionite: lucario→lucariomega          manectite: manectric→manectricmega
mawilite: mawile→mawilemega               medichamite: medicham→medichammega
metagrossite: metagross→metagrossmega     mewtwonitex: mewtwo→mewtwomegax
mewtwonitey: mewtwo→mewtwomegay           pidgeotite: pidgeot→pidgeotmega
pinsirite: pinsir→pinsirmega              sablenite: sableye→sableyemega
salamencite: salamence→salamencemega      sceptilite: sceptile→sceptilemega
scizorite: scizor→scizormega              sharpedonite: sharpedo→sharpedomega
slowbronite: slowbro→slowbromega          steelixite: steelix→steelixmega
swampertite: swampert→swampertmega        tyranitarite: tyranitar→tyranitarmega
venusaurite: venusaur→venusaurmega
```

**Lista completa de piedras Mega (`Future`, añadidas en el Dex de 0.11.11):**

```
absolitez: absol→absolmegaz               barbaracite: barbaracle→barbaraclemega
baxcalibrite: baxcalibur→baxcaliburmega   chandelurite: chandelure→chandeluremega
chesnaughtite: chesnaught→chesnaughtmega  chimechite: chimecho→chimechomega
clefablite: clefable→clefablemega         crabominite: crabominable→crabominablemega
darkranite: darkrai→darkraimega           delphoxite: delphox→delphoxmega
dragalgite: dragalge→dragalgemega         dragoninite: dragonite→dragonitemega
drampanite: drampa→drampamega             eelektrossite: eelektross→eelektrossmega
emboarite: emboar→emboarmega              excadrite: excadrill→excadrillmega
falinksite: falinks→falinksmega           feraligite: feraligatr→feraligatrmega
floettite: floetteeternal→floettemega     froslassite: froslass→froslassmega
garchompitez: garchomp→garchompmegaz      glimmoranite: glimmora→glimmoramega
golisopite: golisopod→golisopodmega       golurkite: golurk→golurkmega
greninjite: greninja→greninjamega          hawluchanite: hawlucha→hawluchamega
heatranite: heatran→heatranmega           lucarionitez: lucario→lucariomegaz
magearnite: magearna→magearnamega + magearnaoriginal→magearnaoriginalmega
malamarite: malamar→malamarmega           meganiumite: meganium→meganiummega
meowsticite: meowstic→meowsticmmega + meowsticf→meowsticfmega
pyroarite: pyroar→pyroarmega              raichunitex: raichu→raichumegax
raichunitey: raichu→raichumegay           scolipite: scolipede→scolipedemega
scovillainite: scovillain→scovillainmega  scraftinite: scrafty→scraftymega
skarmorite: skarmory→skarmorymega         staraptite: staraptor→staraptormega
starminite: starmie→starmiemega           tatsugirinite: tatsugiri→tatsugiricurlymega + tatsugiridroopy→tatsugiridroopymega + tatsugiristretchy→tatsugiristretchymega
victreebelite: victreebel→victreebelmega  zeraorite: zeraora→zeraoramega
zygardite: zygardecomplete→zygardemega
```

**Primigenias:** `redorb → groudon → groudonprimal`; `blueorb → kyogre → kyogreprimal`.

**Rayquaza:** `rayquazamega` (sin objeto; `requiredMove: dragonascent`). **Ultra Burst:** `ultranecroziumz` + `necrozmaduskmane`/`necrozmadawnwings` → `necrozmaultra`.

Datos que faltan para Mega (detalle en §6.7): en `species.json` faltan `isMega`, `isPrimal`, `requiredItem` (normalizado), `requiredMove`, `changesFrom` y `battleOnly` (`isNonstandard` ya está); en `items.json` falta `isPrimalOrb` y normalizar `megaStone` a ids. `Data/items.json` ya trae `megaStone`, `itemUser`; `Data/species.json` ya trae todas las formas Mega/Primigenia con stats, tipos, habilidades y peso.

---

## 2. Teracristalización

### 2.1 Fuente Showdown

- `battle-actions.js`: `canTerastallize` (L1580-1585), `terastallize` (L1586-1617), STAB/tera en `modifyDamage` (L1471-1492), boost de potencia a 60 en `getDamage` (L1410-1413), `bypassProtect` (L1516-1523).
- `battle-queue.js`: `terastallize` order 106 (L90), inserción antes del movimiento (L133-138).
- `pokemon.js`: `teraType = set.teraType || this.types[0]` (L211), `stellarBoostedTypes = []` (L238), `canTerastallize` (L248), `transform` (L895, L956-959, L977), `setSpecies` (L985-1013), `formeChange` (L1069-1072), `clearVolatile` (L1084-1129; `if (this.canTerastallize === false) this.canTerastallize = this.teraType` L1099), `setType`/`addType` (L1564-1584), `getTypes` (L1585-1593), `isGrounded` (L1594-1605), `runEffectiveness` (L1642-1664, Tera Shell L1653-1662), `runImmunity` (L1666-1694), `hasType` (L1130-1139).
- `data/moves.js`: `terablast` (L19230-19265), `terastarstorm` (L19266-19290).
- `data/abilities.js`: `terashift` (L4907-4920), `terashell` (L4900-4906 + `runEffectiveness`), `teraformzero` (L4886-4899); `embodyaspect*` (L1176-1223).
- `data/typechart.js` y `types.json`: el tipo `Stellar` existe (19 tipos; `damageTaken` todo 1.0).

### 2.2 Requisitos y limitación

`canTerastallize(pokemon)` (`battle-actions.js:1580-1585`):

```js
if (pokemon.getItem().zMove || pokemon.canMegaEvo || this.dex.gen !== 9) return null;
return pokemon.teraType;
```

- `item.zMove` truthy bloquea Tera (**cualquier** cristal Z, incluso uno específico de otra especie o Ultranecrozium Z); `pokemon.canMegaEvo` truthy (portador de piedra Mega acorde, o Rayquaza con Ascenso Draco sin cristal Z) bloquea Tera; una piedra Mega de otra especie **no** bloquea (verificado [G] A7a/A7b/A7c: Charizard@Charizardite X `canTera:null`; Mew@Normalium Z `canTera:null`; Pikachu@Charizardite X `canTera:"Electric"` y Tera funciona).
- Tras Mega/Ultra/Primal, `formeChange` con `source.effectType === "Item"` pone `canTerastallize = null` (`pokemon.js:1034-1035`).
- Una vez que un Pokémon Teracristaliza, `terastallize()` pone `canTerastallize = null` a **todos** los `side.pokemon` (`battle-actions.js:1597-1599`): **1 Tera por bando y batalla**, aunque el Pokémon que la usó se debilite después. Verificado [G] B7: tras Tera de Charizard, Pikachu del mismo bando no puede Tera (`Pikachu can't Terastallize`, request `canTerastallize:null`).
- `pokemon.transformed`: Transform no copia `teraType`; un Pokémon transformado en Ogerpon/Terapagos no puede Tera (`pokemon.js:977`); el resto de transformados sí conserva `canTerastallize` calculado al inicio.
- **No** hay objeto “Tera Shard” en batalla: el tipo Tera es un atributo del set (`teraType` en Showdown) o, en Cell Zero, se elige al usar Tera (`SetTeraChoice`). Cualquiera de los **19 tipos** (`bug, dark, dragon, electric, fairy, fighting, fire, flying, ghost, grass, ground, ice, normal, poison, psychic, rock, steel, water, stellar`) es válido para cualquier especie.
- `teraType` por defecto en Showdown: `set.teraType || species.types[0]` (primer tipo de la especie original, `pokemon.js:211`). En Cell Zero, `BattlePokemon.teraType` vacío ⇒ primer tipo de `baseSpeciesId`; `SetTeraChoice(side, tipo)` puede fijar otro al declarar.
- En Showdown el chequeo de “no usado en el bando” está en `side.js` (`choice.terastallize` + `canTerastallize`); el motor debe llevar `teraUsed[side]` explícito.

**Regla Cell Zero adicional:** no se puede Tera mientras el Pokémon está Dynamaxed ni declarar Dynamax y Tera en el mismo turno/Pokémon (ver §5). Tampoco puede Tera el Pokémon que declara Mega/Ultra ese turno (ya lo impide `canMegaEvo` de Showdown).

### 2.3 Momento y orden

- Se declara junto al movimiento (`move N terastallize`): acción `terastallize` con `order 106`, después de Mega (104) y Dynamax (105), **antes** de los movimientos (200). No cambia stats ni velocidad; el orden de los movimientos del turno no cambia por Tera (salvo que el propio estado Mega/Dynamax cambie la velocidad, que ya se reordena antes de 200).
- La Tera se aplica aunque el Pokémon duerma/esté paralizado y luego no pueda moverse (la acción 106 es independiente y previa a `BeforeMove` de la acción `move`).
- No se puede Teracristalizar al cambiar ni al entrar; no hay Tera automática.
- Verificado [G] B7/T7: la Tera persiste al cambiar de Pokémon y al volver a entrar (`terastallized` no es volátil; `clearVolatile` no lo limpia), y el Pokémon sigue con el tipo Tera activo.

### 2.4 Efecto inmediato

`terastallize(pokemon)` (`battle-actions.js:1586-1617`):

1. Comprobación especial Ogerpon (si el tipo Tera no es uno de los 4 de máscara, Showdown avisa “the game crashes” y sale sin aplicar Tera; ver §2.9).
2. `-terastallize|pokemon|tipo` y `pokemon.terastallized = tipo` (cadena: `"Fire"`, …, `"Stellar"`).
3. Todos los aliados del bando: `canTerastallize = null`.
4. `addedType = ""`, `knownType = true`, `apparentType = tipo`.
5. Ogerpon: `formeChange(ogeron<mask>tera)`; Terapagos-Terastal: `formeChange("Terapagos-Stellar")` (ver §2.9).
6. `runEvent("AfterTerastallization", pokemon)` (lo usa Teraform Zero).
7. **No** cambia: especie (salvo Ogerpon/Terapagos), stats, boosts, estado, volátiles (confusión, sustituto, etc.), objeto, PP, habilidad (salvo Ogerpon/Terapagos) ni debilidades de tipo intrínsecas más allá del cambio de tipos defensivos (§2.5).

### 2.5 Tipos defensivos, STAB y potencia

**Tipos defensivos** (`getTypes`, `pokemon.js:1585-1593`):

- Si `terastallized` y no es Stellar: `getTypes()` devuelve **solo** `[teraType]`. Los tipos originales dejan de existir para todo lo defensivo: efectividad de tipos, inmunidades de tipo (p. ej. Tera Ground inmune a Eléctrico, Tera Flying inmune a Tierra, Tera Steel inmune a veneno, Tera Grass inmune a polvo/Leech Seed, Tera Fire inmune a quemadura, Tera Ice inmune a congelación, Tera Electric inmune a parálisis), `hasType` (rasgos de especie como Sand Veil? no; sí comprobaciones de tipo como `isGrounded`, inmunidad a residuos de clima por tipo, G-Max Wildfire vs Tera Fire, etc.).
- Si `terastallized === "Stellar"`: `getTypes()` **no** entra en el caso anterior; devuelve los tipos originales (`types` + `addedType`), es decir, **defensivamente conserva los tipos originales** (Mew Stellar sigue siendo Psychic; Terapagos-Stellar Normal).
- `setType()` y `addType()` devuelven `false` si el Pokémon está terastallizado (`pokemon.js:1564-1584`): Soak, Camouflage, Reflect Type, Forest's Curse, Trick-or-Treat no cambian el tipo a un Pokémon teracristalizado.
- `isGrounded` (`pokemon.js:1594-1605`) usa `hasType("Flying")` → tipos actuales: un Volador que Tera a un tipo no Volador pasa a estar **terrestre** (afectado por Spikes, Toxic Spikes, Sticky Web, terrenos, Tierra); un no Volador que Tera a Flying deja de estar terrestre (inmune a Tierra por tipo y a trampas de suelo) salvo Levitate/Ingrain/Smack Down/Gravity/Iron Ball/Globo Helio. Levitate sigue funcionando igual (es habilidad, no tipo) mientras no se suprima.
- Verificado [G] T4a-d (Mew Surf 252 SpA vs Snorlax 252 PS: sin Tera 40 [267→227]; Tera Fire 80 [267→187, supereficaz]; Tera Grass 20 [267→247, resistido]; Thunderbolt vs Tera Ground `-immune`, 267/267) y T5a-d (Mew Earthquake 252 Atk vs Pidgeot 158: sin Tera inmune; Tera Normal 61 [158→97]; vs Blastoise 154: sin Tera 48 [154→106]; Tera Flying inmune). T5e: Pidgeot Tera Normal que sale y vuelve a entrar con 1 capa de Spikes recibe 19 (158→139, `floor(158/8)`), igual que Blastoise no Tera (154→135); mientras no estaba tera era inmune a Spikes.

**STAB** (`modifyDamage`, `battle-actions.js:1471-1492`; `stab = 1.5` inicial si `isSTAB`):

```
isSTAB = move.forceSTAB || pokemon.hasType(move.type) /* tipos actuales */ || pokemon.getTypes(false, true).includes(move.type) /* tipos pre-Tera */
stab = isSTAB ? 1.5 : 1
si terastallized === "Stellar":
    si (!stellarBoostedTypes.includes(move.type) || move.stellarBoosted):
        stab = isSTAB ? 2.0 : 4915/4096 (1.2)
        move.stellarBoosted = true
        si species.name !== "Terapagos-Stellar": stellarBoostedTypes.push(move.type)
    /* NO se ejecuta ModifySTAB (Adaptability no se aplica con Tera Stellar) */
sino:
    si terastallized === move.type && getTypes(false,true).includes(move.type): stab = 2.0
    stab = runEvent("ModifySTAB", ...)  // Adaptability: si hasType(move.type) actual: stab==2 ? 2.25 : 2.0
```

Tabla de STAB resultante (sin Adaptabilidad / con Adaptabilidad):

| Caso | Tera type | Tipo del movimiento | STAB sin Adapt. | STAB con Adapt. |
|---|---|---|---|---|
| No teracristalizado | — | tipo original | 1.5 | 2.0 |
| Tera = tipo original, movimiento del tipo Tera | Fire (Charizard) | Fire | **2.0** | **2.25** |
| Tera = tipo nuevo, movimiento del tipo Tera | Ice (Pikachu) | Ice | **1.5** | **2.0** |
| Tera ≠ tipo del movimiento, movimiento de tipo original | Electric (Charizard) | Fire | **1.5** | **1.5** (Adaptability no aplica: `hasType` actual es solo el tipo Tera) |
| Tera = tipo nuevo, movimiento de otro tipo | Fire (Mew) | Normal | 1.0 | 1.0 |
| Tera Stellar, primera vez de ese tipo de movimiento | Stellar | cualquiera | **2.0** si es tipo original; **1.2** si no | 2.0 / 1.2 (sin ModifySTAB) |
| Tera Stellar, tipo ya usado antes | Stellar | Normal/Psychic/... | 1.5 si es tipo original; 1.0 si no | 1.5 / 1.0 |
| Tera Stellar + Terapagos-Stellar | Stellar | cualquiera, siempre | 2.0 si STAB; 1.2 si no (no se registra el tipo) | — |

Verificado [G]:

- T1: Charizard L50 252 SpA Flamethrower (90 BP) vs Snorlax L50 0 EV (235 PS, SpD 130), sin crítico y tirada máxima (roll 15): sin Tera **64** (235→171); Tera Fire **86** (235→149) ≈ 2.0/1.5; Tera Electric **64** (235→171) — el STAB original 1.5 se conserva y no hay bonus por Tera si el movimiento no es del tipo Tera.
- T2: Pikachu L50 252 SpA Ice Beam vs Snorlax: sin Tera **28** (235→207); Tera Ice **42** (235→193) = 1.5× (tipo nuevo).
- T3 (Crawdaunt L50 252 Atk, Adaptabilidad, vs Snorlax 0 EV): Crabhammer 100 BP sin Tera **154** (235→81, STAB 2.0); Tera Water **173** (235→62, 2.25×); Tera Steel + Crabhammer **115** (235→120, 1.5×); Tera Steel + Iron Head **124** (235→111, 2.0× por Adaptabilidad con tipo Tera); sin Tera + Iron Head **62** (235→173, 1.0×).
- T7 (Mew 252 SpA Tera Stellar vs Blissey 252 PS/252 SpD: 362 PS, SpD 187): Swift (Normal 60, sin STAB): 1.ª vez **23** (362→339, ×1.2), 2.ª vez **19** (362→320, ×1.0); Psychic (90, STAB Psíquico): 1.ª **56** (320→264, ×2.0), 2.ª **42** (264→222, ×1.5); Thunderbolt (90, sin STAB): 1.ª **34** (222→188, ×1.2), 2.ª **28** (188→160, ×1.0); tras cambiar a Pikachu y volver a entrar, Swift hace **19** (160→141): `stellarBoostedTypes` **no se reinicia** al cambiar (persiste toda la batalla por Pokémon).
- `stellarBoostedTypes` es por Pokémon (no por bando); en Showdown no se limpia en `clearVolatile`, se inicializa vacío en el constructor (`pokemon.js:238`). Para Terapagos-Stellar no se añade el tipo (`species.name !== "Terapagos-Stellar"`), así que cada uso recibe el bonus.

**Boost de potencia a 60** (`getDamage`, `battle-actions.js:1410-1413`): si el atacante está teracristalizado, el movimiento es de un tipo que le da el boost Tera (`!stellarBoostedTypes.includes(type)` si Stellar; `hasType(type)` = tipo Tera actual si no), `basePower < 60`, `dexMove.priority <= 0`, `!dexMove.multihit` y no es `(basePower === 0 || basePower === 150) && basePowerCallback` → `basePower = 60`. Es decir:

- Aplica a movimientos de prioridad ≤ 0, de un solo golpe (no multi-golpe), con potencia base < 60 (incluye movimientos de estado? no, solo dañinos porque el cálculo es de daño).
- No aplica a movimientos de prioridad > 0 (Quick Attack, Aqua Jet, etc.), ni multi-golpe (Fury Swipes, Double Kick, Population Bomb…), ni a los excluidos por callback (Low Kick/Grass Knot/Electro Ball/… con `basePower: 0` + callback; Eruption/Water Spout con `basePower: 150` + callback), ni a Z/Max (su BP efectiva es ≥ 70).
- Si el movimiento es de tipo Tera y la potencia original es < 60, se usa 60. Verificado [G] T8a/b: Charizard 252 SpA Ember (40 BP) Tera Fire vs Snorlax: **56** (235→179) frente a **28** sin Tera (235→207): 60×2.0 vs 40×1.5 (×2 exacto). T8c: Mew 252 Atk Tera Normal Fury Swipes (15 BP, multi-golpe, 2 golpes con roll máximo): **19 + 19** (235→216→197), es decir 15 BP×1.5, sin boost a 60. Prioridad: Quick Attack Mew 252 Atk Tera Normal vs Snorlax: **42** (235→193, 40×1.5, sin boost).
- En `CalcDamage` del motor: aplicar antes de la fórmula (`bp = 60`) solo si `attacker.terastallized && ... && move.IsDamaging() && move.basePower < 60 ...`; ojo con la condición de Stellar (usa `!stellarBoostedTypes[type]`), con `priority` del movimiento **de datos** (no el efectivo de Z/Max) y con `multihitMin==1` / `multihitMax==1`.

**Tipo Stellar como tipo de movimiento** (`runEffectiveness`, `pokemon.js:1642-1664`):

- Si el **defensor** está teracristalizado (cualquier tipo Tera, incluido Stellar) y `move.type === "Stellar"` → `totalTypeMod = 1` → **supereficaz ×2**, sea cual sea el tipo Tera del defensor (no se consulta la tabla).
- Si el defensor **no** está teracristalizado, se consulta la tabla normal: el tipo Stellar es neutral (1×) contra todos los tipos.
- Verificado [G] T6e/T6f: Mew 252 SpA Tera Stellar Tera Blast vs Snorlax sin Tera: **54** (235→181); contra Snorlax Tera Normal: **108** (235→127), exactamente ×2.

### 2.6 Tera Blast (y Tera Starstorm)

`terablast` (`moves.js:19230-19265`): Normal, Especial, 80 BP, 100 % precisión, 10 PP, prioridad 0, target normal, `flags: protect, mirror, metronome, mustpressure`; `zMove.basePower: 160`; `maxMove.basePower: 130`.

- **Sin teracristalizar:** Normal, Especial, 80 BP; no cambia de categoría aunque Atk > SpA; usa SpA.
- **Teracristalizado:** `onModifyType`: `move.type = pokemon.teraType` (el tipo Tera activo, incluido Stellar); `onModifyMove`: si `getStat("atk", false, true) > getStat("spa", false, true)` → `category = "Physical"`. La comparación usa las stats **con etapas** (boosts) pero **sin** modificadores de habilidad/objeto (`getStat(stat, unboosted=false, unmodified=true)`), y es estricta (`>`); empate → Especial. Aplica el STAB de §2.5.
- **Tera Stellar:** `basePowerCallback` → **100 BP** (en vez de 80); tipo Stellar; categoría física si Atk > SpA; `move.self = { boosts: { atk: -1, spa: -1 } }` → tras golpear, el usuario baja su Atk y SpA 1 etapa (autodescenso sin tirada, como `self` de Close Combat; si el movimiento no llega a golpear, no se aplica). El primer uso de tipo Stellar recibe el bonus Stellar (1.2× si no es STAB; 2.0× si lo fuera) y registra `"Stellar"` en `stellarBoostedTypes`; usos posteriores no.
- Verificado [G] T6a-g (Snorlax 0 EV 235 PS salvo indicación):
  - Mew 252 SpA sin Tera: Tera Blast Normal 80 Especial sin STAB → **36** (235→199).
  - Mew 252 SpA Tera Fire: Fire 80 Especial STAB 1.5 (tipo nuevo) → **54** (235→181).
  - Charizard 252 SpA Tera Fire: Fire 80 Especial STAB 2.0 (tipo original) → **76** (235→159).
  - Mew 252 Atk (0 SpA) Tera Steel: Physical Steel 80, STAB 1.5, usa Atk vs Def → **81** (235→154).
  - Mew 252 SpA Tera Stellar vs Snorlax sin Tera: **54** (235→181), y `-unboost|Mew|atk|1`, `-unboost|Mew|spa|1` (queda `{atk:-1, spa:-1}`).
  - Mew 252 SpA Tera Stellar vs Snorlax Tera Normal: `-supereffective`, **108** (235→127), mismos descensos.
  - Mew 0 EV (Atk 120 = SpA 120) tras Swords Dance (+2 Atk → 240 efectivo) Tera Fire: Tera Blast pasa a **Physical** (Atk 240 vs Def 85) → **127** (235→108) con STAB 1.5.

`terastarstorm` (`moves.js:19266-19290`): Normal, Especial, 120 BP, 100 %, 5 PP, target normal. Solo si `species.name === "Terapagos-Stellar"`: tipo **Stellar**, target `allAdjacentFoes` (en individuales un objetivo), y si está teracristalizado y Atk > SpA → Physical. En cualquier otro Pokémon es Normal 120 Especial de un objetivo. Ver §2.9.

### 2.7 Defensa, trampas, terreno y clima tras Tera

| Interacción | Regla | Verificación |
|---|---|---|
| Tipo defensivo | Solo el tipo Tera (salvo Stellar → tipos originales) | T4a-d |
| Inmunidades de tipo | Las del tipo Tera: Tera Ground inmune a Eléctrico; Tera Flying inmune a Tierra; Tera Steel inmune a veneno; Tera Grass inmune a polvo y Leech Seed; Tera Fire no se quema; Tera Ice no se congela; Tera Electric no se paraliza; Tera Dark inmune a Prankster; Tera Ghost inmune a Normal/Lucha (y Trampa); etc. | T4d; código `runImmunity`/`runStatusImmunity` usan `getTypes()` |
| Trampas de entrada | `isGrounded` usa tipos actuales: Tera no-Flying pierde inmunidad a Spikes/TSpikes/Web y a Ground; Tera Flying la gana; Levitate sigue protegiendo; al salir y volver a entrar como Tera se aplican con el tipo Tera | T5e |
| Terreno | La condición de “terrestre” para terrenos (bonus, Electric/Misty Terrain, Grassy Terrain curación, Psychic Terrain prioridad) usa tipos actuales | depende de terreno (M1j/M1l) |
| Clima residual | Inmunidad a daño de arena (Roca/Tierra/Acero + habilidades) y granizo (Hielo + Ice Body/Snow Cloak) por tipos actuales; Sand Veil/Snow Cloak no dependen del tipo | código `ApplyEndOfTurn` (usar tipos actuales) |
| Tera + Levitate | Levitate sigue dando inmunidad a Tierra aunque el tipo Tera no sea Volador; si Tera Flying, es inmune por tipo aunque no tenga Levitate | `isGrounded` |
| Tera + Roost/Ingrain/Smack Down/Gravity/Iron Ball/Globo | No modelados aún (M1l); la regla es la misma: `isGrounded` combina tipo actual con esos estados | — |
| Tera + cambios de tipo | Soak/Camouflage/Reflect Type/Forest's Curse/Trick-or-Treat fallan sobre teracristalizado | `setType/addType` L1564-1584 |
| Tera + estado | No cura ni previene estados ya existentes; los nuevos siguen las inmunidades del tipo Tera | código |
| Tera + drenaje/retroceso/objetos | Sin cambios (Life Orb, Choice, etc. siguen aplicando; STAB según §2.5) | — |

### 2.8 Tera con cambios, Transform y habilidades

- **Cambio voluntario:** conserva `terastallized` y `teraTypeActive`, tipos Tera defensivos, STAB Tera y `stellarBoostedTypes`; al volver a entrar sigue teracristalizado y no consume otra Tera (verificado [G] T7 T7-T9: Mew vuelve a entrar como Tera Stellar y Swift sigue haciendo 19, sin bonus).
- **Transform:** `transform()` falla si el usuario o el objetivo están teracristalizados siendo Ogerpon/Terapagos, o si el objetivo es Tera Stellar (`pokemon.js:895`); si el usuario ya estaba teracristalizado, conserva `knownType`/`apparentType` (L956-959). Transform no copia `teraType` ni `terastallized`. Un Pokémon transformado en Ogerpon/Terapagos no puede Tera (L977).
- **Habilidades que interactúan:** Adaptabilidad (§2.5), Tera Shell / Tera Shift / Teraform Zero / Embody Aspect (§2.9), y cualquier habilidad que consulte `hasType` (se evalúa con tipos actuales: p. ej. Sand Force, STAB de Pixilate? — las habilidades de tipo cambian el tipo del movimiento antes del STAB; si el movimiento pasa a tipo Tera, aplica STAB Tera).
- **Objetos:** no hay objeto específico de Tera en batalla; los existentes (Choice, Life Orb, Expert Belt…) no cambian su regla.

### 2.9 Terapagos, Ogerpon y formas Tera (fase 2 recomendada)

Datos ya presentes en `species.json`: `terapagosterastal` (Normal, Tera Shell, PS base 95), `terapagosstellar` (Normal, Teraform Zero, PS base 160), `ogerpontealtera`, `ogerponwellspringtera`, `ogerponhearthflametera`, `ogerponcornerstonetera` (con `battleOnly` y `requiredItem` en Showdown). **Recomendación:** dejar Terapagos/Ogerpon fuera del primer corte de M1k (slice K3) y documentarlos; son 2 especies y 4 formas con reglas propias y no bloquean la paridad general.

**Terapagos** (verificado [G] P1-P3):

- Habilidad `Tera Shift` (`abilities.js:4907-4920`): `onSwitchInPriority: 2`; si `baseSpecies.baseSpecies === "Terapagos"` y la forma no es Terastal → `formeChange("Terapagos-Terastal", ability, true)` (habilidad pasa a `Tera Shell`). Terapagos L50 0 EV: 170 PS; al entrar es `terapagosterastal` (170 PS, Tera Shell).
- `Tera Shell` (`runEffectiveness`, `pokemon.js:1653-1662`): si es `Terapagos-Terastal` y tiene Tera Shell no suprimida: si el movimiento es de estado, Struggle, inmune, ya resistido (`totalTypeMod < 0`) o el usuario no está a PS lleno → sin efecto; si está a PS lleno y el movimiento es dañino no inmune ni resistido → `-activate ... ability: Tera Shell`, `abilityState.resisted = true` y devuelve `-1` (×0.5) para **todos los golpes** de ese movimiento (se borra `resisted` cuando `move.hit === 1`, es decir, al empezar el siguiente movimiento). Verificado P2: Mew Psychic 252 SpA hace 30 (170→140) con `-activate ... Tera Shell` y `-resisted`; el segundo Psychic (ya no PS lleno) hace 60 (140→80).
- Al Teracristalizar `Terapagos-Terastal` → `formeChange("Terapagos-Stellar", null, true)` (`battle-actions.js:1608-1610`): especie `terapagosstellar`, habilidad `Teraform Zero`, PS máximos 235 (L50 0 EV; `updateMaxHp` cura/ajusta al nuevo máximo), Tera Stellar. `Teraform Zero` (`abilities.js:4886-4899`): `onAfterTerastallization` si `baseSpecies.name === "Terapagos-Stellar"` y hay clima o terreno → `-ability ... Teraform Zero`, limpia clima y terreno. Verificado P1: T1 Snorlax Sunny Day; T2 Terapagos Tera → `detailschange ... Terapagos-Stellar, L50, F, tera:Stellar`, `-heal ... 235/235`, `-ability ... Teraform Zero`, `-weather|none`, Tera Starstorm 62 a Snorlax 252 PS (267→205); T3 otro Tera Starstorm 62 (267→205→143): no hay límite “una vez por tipo” en Terapagos-Stellar.
- Tera Starstorm vs objetivo teracristalizado: 124 (267→143, ×2) (P3).
- Terapagos no se puede transformar (flags de Tera Shift / Transform); su Tera no se bloquea por `item.zMove`/`canMegaEvo`.

**Ogerpon** (`battle-actions.js:1587-1607`; `abilities.js` Embody Aspect):

- `terastallize` exige que el tipo Tera de Ogerpon sea Fuego/Planta/Roca/Agua (los de su máscara); si no, aviso “the game crashes” y **no** aplica la Tera (no gasta el cupo: el `return` es anterior a limpiar aliados). Ogerpon base (Teal) usa `ogerpontealtera`; Wellspring → `ogerponwellspringtera`; Hearthflame → `ogerponhearthflametera`; Cornerstone → `ogerponcornerstonetera` (`formeChange(species, null, true)`).
- La forma `-Tera` tiene `Embody Aspect (Teal/Wellspring/Hearthflame/Cornerstone)`: `+1` Velocidad / SpD / Atk / Def respectivamente al entrar o al cambiar de forma (según datos de habilidad; comprobar `onStart` con el cambio de forma). `battleOnly` de las formas `-Tera` incluye la especie base.
- Fuera del primer corte; añadir a `species.json` `battleOnly`/`requiredItem` para que el team builder/validación los trate bien.

### 2.10 Datos disponibles y que faltan para Tera

- `types.json`: 19 tipos con `stellar` (damageTaken todo 1.0) — ya está.
- `species.json`: `terapagosterastal`, `terapagosstellar` y las 4 `*tera` de Ogerpon ya están (generadas de `dex.species.all()`), pero sin `battleOnly`/`requiredItem` (no se puede saber que son formas solo-de-batalla ni el objeto de Ogerpon).
- `moves.json`: `terablast` y `terastarstorm` están con sus campos base (`type`, `category`, `basePower`, `zMove`, `flags`), pero **no** se exportan `onModifyType`/`onModifyMove`/`basePowerCallback` (son funciones): hay que implementarlos como lógica fija en el motor (tabla de “special moves” por id, §7.5).
- `teraType` no está en `species.json` (es por Pokémon/set, no por especie): va en `BattlePokemon.teraType`.
- No se necesita ningún objeto “Tera Shard”.

---

## 3. Z-movimientos

### 3.1 Fuente Showdown

- `battle-actions.js`: tablas `Z_MOVES` (L49-68) y `MAX_MOVES` (L28-48); `getZMove` (L1186-1206), `getActiveZMove` (L1207-1228), `canZMove` (L1229-1257), `runZPower` (L1288-1327); uso en `runMove` (L222-227, L251-269) y `useMoveInner` (L331-350, L382-387); `getActionSpeed` en `battle.js:2145-2182`; `checkMoveBypassesProtect` en `battle.js:1073-1081`.
- `side.js` `chooseMove`: `zmove` (L385-395, L415-422), `choice.zMove` (L593), `canZMove` en request (`pokemon.js:777-778`).
- `data/items.js`: cristales Z (18 genéricos `zMove:true`+`zMoveType`; 17 específicos `zMove:"Nombre"`+`zMoveFrom:"Movimiento"`+`itemUser`), p. ej. `normaliumz`, `snorliumz`, `ultranecroziumz`.
- `data/moves.js`: 35 movimientos `isZ: true` (18 genéricos de tipo + 17 específicos) y `zMove` en 829 movimientos no-Z (594 dañinos con `basePower`, 235 de estado con `boost`/`effect`; 34 de estado sin Z; Struggle sin Z).
- Interacciones: `disable` (L3709-3770), `encore` (L4784-4840), `taunt` (L19002), `protect` (L14017), `maxguard` (L11176-11249), `sheerforce` (sin boost en Z, ver §3.5).

### 3.2 Requisitos y elegibilidad

`canZMove(pokemon)` (`battle-actions.js:1229-1257`) devuelve un array de 4 entradas (una por ranura: `{move, target}` o `null`) o `undefined`:

1. `pokemon.side.zMoveUsed` → no (1 Z por bando y batalla).
2. `pokemon.transformed && (species.isMega || species.isPrimal || species.forme === "Ultra")` → no.
3. `const item = pokemon.getItem()`: si `!item.zMove` → no.
4. Si `item.itemUser && !item.itemUser.includes(pokemon.species.name)` → no. Ojo: compara el **nombre exacto de la especie/forma actual** (`Snorlax`, `Pikachu-Alola`, `Necrozma-Ultra`, `Lycanroc-Dusk`…), no `baseSpecies`. `Pikachu` con `Snorlium Z` no puede usar Z (verificado [G] C11: `Snorlax can't use Body Slam as a Z-move` con el cristal equivocado o sin el movimiento base; request `canZMove:null`).
5. Para cada ranura: si `moveSlot.pp <= 0` → `null`. Si `moveSlot.disabled` no afecta a `mustStruggle` (solo se usa para decidir si *todas* las ranuras están deshabilitadas).
6. `getZMove(move, pokemon, skipChecks=true)`:
   - `item.zMoveFrom` presente: si `move.name === item.zMoveFrom` (nombre exacto con espacios) → devuelve `item.zMove`; si no → `undefined` (el cristal específico solo sirve para su movimiento).
   - `item.zMove === true` (genérico): si `move.type === item.zMoveType`:
     - movimiento de estado → devuelve `move.name` (nombre del movimiento base; el cliente lo muestra como `Z-<nombre>`);
     - movimiento dañino con `move.zMove?.basePower` → devuelve `this.Z_MOVES[move.type]` (el Z-move genérico del tipo).
   - En otro caso `undefined`.
7. Se construye `zMoves[i]`; si el Z es de estado (`!zMove.isZ && category === "Status"`) el nombre mostrado es `"Z-" + moveName`.
8. Si hay al menos una ranura con Z (`atLeastOne`) y **no** `mustStruggle` (existe alguna ranura con `!moveSlot.disabled`) → devuelve `zMoves`; si no → `undefined`. `mustStruggle` se pone a `false` en cuanto una ranura no está deshabilitada (independientemente de si tiene Z o no). En `chooseMove` (`side.js:415-422`): `zMove = getZMove(move, pokemon)` (sin `skipChecks`: comprueba `!side.zMoveUsed`, `item.zMove`, `itemUser`, `moveData.pp > 0`), si el evento es `zmove` y no hay `zMove` → error `can't use X as a Z-move`; si ya se usó Z en la elección → error; `targetType` pasa a ser el del Z-move (`dex.moves.get(zMove).target`).
9. En `canZMove` el chequeo de deshabilitado de la ranura concreta **no** se hace: un Z-move puede elegirse desde una ranura deshabilitada (por Disable/Taunt/Encore) siempre que exista al menos otra ranura habilitada (si no, `getMoves()` devuelve vacío → Struggle y se rechaza el Z). Verificado [G] Z11fix: T1 Mew Psychic + Snorlax Disable (deshabilita Psychic); T2 `move 1 zmove` → Shattered Psyche funciona (207→90 = 117); T3 Psychic normal falla (`Mew's Psychic is disabled`). [G] X4: Taunt deshabilita Splash de Mew (que también tiene Psychic); request `canZMove:["Z-Splash", null]`, `moves:["splash(x)","psychic"]`; `move 1 zmove` → Z-Splash +3 Atk. En cambio, con todas las ranuras de estado deshabilitadas por Taunt (Mew solo Splash/Swords Dance), el request no ofrece Z y `move 1 zmove` falla con `Mew can't use Struggle as a Z-move` (verificado C15a).
10. `itemUser` y cristales: 18 genéricos (`buginiumz, darkiniumz, dragoniumz, electriumz, fairiumz, fightiniumz, firiumz, flyiniumz, ghostiumz, grassiumz, groundiumz, iciumz, normaliumz, poisoniumz, psychiumz, rockiumz, steeliumz, wateriumz`) y 17 específicos (tabla §3.4). `ultranecroziumz` cuenta como específico (`Photon Geyser` → `Light That Burns the Sky`, usuario `Necrozma-Ultra`).
11. **PP:** el Z-move consume **1 PP del movimiento base** (no un PP propio; los Z-moves tienen `pp:1` en datos pero no se usa su PP): Mew Psychic 16→15 en Showdown con PP Ups (base 10→9 en el motor actual). Ejemplo [G] C1: request `psychic:pp15` y `canZMove:null` después.
12. **`side.zMoveUsed`** se marca en `runMove` cuando el movimiento Z se **intenta** de verdad: después de `BeforeMove` (si el usuario duerme/se congela/tiene flinch/parálisis total/se golpea por confusión, no se gasta PP ni Z), antes de precisión/inmunidad/Protect (`battle-actions.js:230-269`). Por tanto un Z que falla por precisión (Z de estado), por inmunidad de tipo, por Protect o por falta de efecto **sí consume PP y el Z del bando**. Verificado [G] Z8: Z-Sing falla precisión (`-miss`) pero +1 Vel [zeffect] se aplicó y el Z se gastó.

### 3.3 Declaración, orden de turno y construcción del movimiento activo

**Orden de turno (`getActionSpeed`, `battle.js:2145-2182`):**

- El sufijo `zmove` de la elección (`move N zmove`) marca `action.zmove = true` y deja `action.move` = movimiento base.
- En `getActionSpeed`: si `action.zmove`, `zMoveName = getZMove(action.move, pokemon, true)`; `zMove = dex.getActiveMove(zMoveName)`; **solo si `zMove.exists && zMove.isZ`** se sustituye `move = zMove` (dañinos genéricos y específicos: `isZ:true`, prioridad de la tabla = **0**). Para Z de estado genéricos (`Z-Splash`, `Z-Parting Shot`, `Z-Protect`…) `getZMove` devuelve el nombre del movimiento base, `getActiveMove(base).isZ` es `false` → no se sustituye → **prioridad del movimiento base** (p. ej. Z-Protect +4). Los Z específicos tienen prioridad 0 en datos. Conclusión: **prioridad de acción = 0 para Z dañinos y para específicos; prioridad del movimiento base para Z de estado genéricos**. La velocidad es la del usuario sin cambios.
- Verificado [G] Z10: Mew lento (0 EV Vel 120) con Extreme Speed (+2) + Normalium Z vs Pikachu rápido (252 EV Vel 156) con Quick Attack (+1): **Pikachu va primero** (Quick Attack 175→164) y luego Breakneck Blitz (160 BP) debilita a Pikachu. Control sin Z: Extreme Speed (+2) de Mew va primero. Es decir, el Z dañino **no conserva la prioridad** de Extreme Speed para el orden del turno.
- El movimiento activo sí lleva `priority = move.priority` del base (`getActiveZMove`), lo que solo importa para efectos que miran `move.priority` durante la ejecución (Quick Guard, Psychic Terrain, etc.; no para la cola).

**`getActiveZMove(move, pokemon)` (`battle-actions.js:1207-1228`):**

1. **Específico** (`move.name === item.zMoveFrom`): `zMove = dex.getActiveMove(item.zMove)`; `isZOrMaxPowered = true`. Se usa tal cual la definición del Z específico: su tipo, categoría, BP, target, flags, efectos (`onHit`/`onModifyMove`: p. ej. Stoked Sparksurfer 100 % parálisis; Clangorous Soulblaze +1 a todas las stats; Extreme Evoboost +2 a todas; Genesis Supernova Psychic Terrain; Splintered Stormshards termina terrenos; Guardian of Alola daño = 3/4 PS actuales; Light That Burns the Sky / Menacing Moonraze Maelstrom / Searing Sunraze Smash ignoran habilidades; 10,000,000 Volt Thunderbolt alto ratio crítico; Oceanic Operetta, Catastropika, Pulverizing Pancake, Sinister Arrow Raid, Malicious Moonsault, Let's Snuggle Forever, Soul-Stealing 7-Star Strike sin efecto extra). **El efecto del movimiento base no se ejecuta** (Giga Impact no deja `mustrecharge`; Spirit Shackle no atrapa; Volt Tackle no tiene retroceso; etc.). Verificado [G] Z5: Snorlax 0 EV Atk @ Snorlium Z Giga Impact → Pulverizing Pancake 210 BP hace 132 (267→135) y al turno siguiente puede usar Splash; Z5b: Giga Impact normal 90 BP hace 94 (267→173) y deja `mustrecharge` (el turno siguiente el request solo ofrece `recharge`).
2. **Genérico de estado** (`item.zMove === true` y `move.category === "Status"`): `zMove = dex.getActiveMove(move)` (copia del movimiento base) con `isZ = true`, `isZOrMaxPowered = true`; conserva id, tipo, target, flags, precisión (!), efectos propios del movimiento base y su `zMove` (`boost`/`effect`). El nombre de protocolo es `Z-<Base>` con `[anim]<Base>`. `useMoveInner` ejecuta **primero** `runZPower(move, pokemon)` (efecto Z-Power, §3.4) y **después** el movimiento base normal (que puede fallar, fallar precisión, ser bloqueado por Protect, etc.). `lastMove` queda como el nombre del Z? En Showdown `pokemon.moveUsed(move, targetLoc)` usa el objeto `move` de `runMove`, que para Z de estado es la copia con id del base y `isZ:true`, por lo que `lastMove.isZ` es true y `lastMove.id` = base; Disable (`onTryHit` mira `lastMove.isZOrMaxPowered || lastMove.isMax`) y Encore (`move.isZ`) **no** pueden fijar/deshabilitar un Z (verificado [G] Z11: Disable falla tras un Z-Psychic; en Z11fix el Disable previo sí deshabilita el Psychic normal).
3. **Genérico dañino**: `zMove = dex.getActiveMove(Z_MOVES[move.type])`; `zMove.basePower = move.zMove.basePower`; `zMove.category = move.category` (Físico/Especial del base); `zMove.priority = move.priority`; `isZOrMaxPowered = true`. Tipo, target (`normal`), precisión (`true`), flags (`{}`) y efectos son los del Z-move genérico (sin secundarios, sin drenaje/retroceso, sin contacto, sin flags de protect). No conserva efectos del base (salvo tipo→Z del tipo, categoría, BP y prioridad interna).

### 3.4 Tablas Z

**Z-moves genéricos por tipo (`Z_MOVES`):** todos `isZ:true`, `accuracy:true`, `basePower:1` en datos (se sustituye por `zMove.basePower` del base), target `normal`, flags `{}`, PP 1 (no se usa), categoría la del base.

| Tipo | Crystal | Z-move |
|---|---|---|
| Normal | normaliumz | breakneckblitz (Breakneck Blitz) |
| Fire | firiumz | infernooverdrive (Inferno Overdrive) |
| Water | wateriumz | hydrovortex (Hydro Vortex) |
| Electric | electriumz | gigavolthavoc (Gigavolt Havoc) |
| Grass | grassiumz | bloomdoom (Bloom Doom) |
| Ice | iciumz | subzeroslammer (Subzero Slammer) |
| Fighting | fightiniumz | alloutpummeling (All-Out Pummeling) |
| Poison | poisoniumz | aciddownpour (Acid Downpour) |
| Ground | groundiumz | tectonicrage (Tectonic Rage) |
| Flying | flyiniumz | supersonicskystrike (Supersonic Skystrike) |
| Psychic | psychiumz | shatteredpsyche (Shattered Psyche) |
| Bug | buginiumz | savagespinout (Savage Spin-Out) |
| Rock | rockiumz | continentalcrush (Continental Crush) |
| Ghost | ghostiumz | neverendingnightmare (Never-Ending Nightmare) |
| Dragon | dragoniumz | devastatingdrake (Devastating Drake) |
| Dark | darkiniumz | blackholeeclipse (Black Hole Eclipse) |
| Steel | steeliumz | corkscrewcrash (Corkscrew Crash) |
| Fairy | fairiumz | twinkletackle (Twinkle Tackle) |

**`zMove.basePower` de los movimientos base:** es un campo por movimiento en Showdown (`moves.json` ya exporta `zMove`), **no** una fórmula. 594 movimientos dañinos tienen `zMove.basePower` (todos menos Struggle). Ejemplos: Psychic 90 → 175; Giga Impact 150 → 200; Extreme Speed 80 → 160; Swift 60 → 120; Quick Attack 40 → 100; Sludge Bomb 90 → 175; Light That Burns the Sky no aplica (es Z). Algunos tienen `zMove` con objeto vacío/no-basePower (no se puede hacer Z dañino con ellos): el único dañino sin `zMove.basePower` es **Struggle** (`zMove` ausente). `moves.json` debe cargarse también en `MoveData` (hoy `CcData.cpp` no parsea `zMove`).

**Z-moves específicos (17):**

| Crystal | `itemUser` (especie exacta) | Movimiento base (`zMoveFrom`) | Z-move (id) | Tipo / Cat. / BP | Efecto |
|---|---|---|---|---|---|
| aloraichiumz | Raichu-Alola | Thunderbolt | Stoked Sparksurfer (`stokedsparksurfer`) | Electric / Special / 175 | 100 % parálisis al objetivo |
| decidiumz | Decidueye | Spirit Shackle | Sinister Arrow Raid (`sinisterarrowraid`) | Ghost / Physical / 180 | — |
| eeviumz | Eevee | Last Resort | Extreme Evoboost (`extremeevoboost`) | Normal / Status / 0 | +2 Atk/Def/SpA/SpD/Vel al usuario (target self) |
| inciniumz | Incineroar | Darkest Lariat | Malicious Moonsault (`maliciousmoonsault`) | Dark / Physical / 180 | contacto; daño ×2 si el objetivo usó Minimize |
| kommoniumz | Kommo-o, Kommo-o-Totem | Clanging Scales | Clangorous Soulblaze (`clangoroussoulblaze`) | Dragon / Special / 185 | sound, bypasssub, target allAdjacentFoes (en individuales 1); +1 Atk/Def/SpA/SpD/Vel al usuario |
| lunaliumz | Lunala, Necrozma-Dawn-Wings | Moongeist Beam | Menacing Moonraze Maelstrom (`menacingmoonrazemaelstrom`) | Ghost / Special / 200 | ignora habilidades del objetivo |
| lycaniumz | Lycanroc, Lycanroc-Midnight, Lycanroc-Dusk | Stone Edge | Splintered Stormshards (`splinteredstormshards`) | Rock / Physical / 190 | termina efectos de terreno (`-fieldend` de todos los terrenos) |
| marshadiumz | Marshadow | Spectral Thief | Soul-Stealing 7-Star Strike (`soulstealing7starstrike`) | Ghost / Physical / 195 | contacto |
| mewniumz | Mew | Psychic | Genesis Supernova (`genesissupernova`) | Psychic / Special / 185 | pone Psychic Terrain (5 turnos) |
| mimikiumz | Mimikyu, Mimikyu-Busted, Mimikyu-Totem, Mimikyu-Busted-Totem | Play Rough | Let's Snuggle Forever (`letssnuggleforever`) | Fairy / Physical / 190 | contacto |
| pikaniumz | Pikachu | Volt Tackle | Catastropika (`catastropika`) | Electric / Physical / 210 | contacto |
| pikashuniumz | Pikachu-Original, -Hoenn, -Sinnoh, -Unova, -Kalos, -Alola, -Partner | Thunderbolt | 10,000,000 Volt Thunderbolt (`10000000voltthunderbolt`) | Electric / Special / 195 | alto ratio crítico (`critRatio: 3` = 1/2) |
| primariumz | Primarina | Sparkling Aria | Oceanic Operetta (`oceanicoperetta`) | Water / Special / 195 | — |
| snorliumz | Snorlax | Giga Impact | Pulverizing Pancake (`pulverizingpancake`) | Normal / Physical / 210 | contacto |
| solganiumz | Solgaleo, Necrozma-Dusk-Mane | Sunsteel Strike | Searing Sunraze Smash (`searingsunrazesmash`) | Steel / Physical / 200 | contacto; ignora habilidades |
| tapuniumz | Tapu Koko, Tapu Lele, Tapu Bulu, Tapu Fini | Nature's Madness | Guardian of Alola (`guardianofalola`) | Fairy / Special / 0 | daño = `clamp(floor(getUndynamaxedHP() * 3/4), 1)` (PS actuales del objetivo; si está Dynamaxed usa su PS sin Dynamax); contra Protect/King's Shield/Spiky Shield/Baneful Bunker/Mat Block activos: `-zbroken` y `clamp(ceil(hp75/4 - 0.5), 1)` en el `damageCallback` (no se aplica además el ×0.25 general). Verificado: Snorlax 267 PS → 200 de daño; con Protect → 50 |
| ultranecroziumz | Necrozma-Ultra | Photon Geyser | Light That Burns the Sky (`lightthatburnsthesky`) | Psychic / Special / 200 | Physical si Atk > SpA; ignora habilidades |

(Los Z específicos con BP fijo usan su propia categoría; no heredan la del base. `moves.json` ya tiene los 35 `isZ` con `basePower`, `type`, `category`, `target`, `flags`, pero `isZ` se exporta como `true` y se pierde la cadena del cristal (`isZ: "ultranecroziumz"` etc. en Showdown); el mapeo cristal→Z-move ya está en `items.json` (`zMove` + `zMoveFrom`).)

**Z-moves de estado (`runZPower`, `battle-actions.js:1288-1327`):** se ejecuta antes de la precisión/Protect/inmunidad y antes del efecto del movimiento base. Solo para movimientos de estado (los dañinos solo reciben `attrLastMove("[zeffect]")`).

| `move.zMove` | Nº movimientos | Efecto exacto en `runZPower` |
|---|---|---|
| `boost: {stat: n, ...}` | 163 | `battle.boost(move.zMove.boost, pokemon, pokemon, zPower)` (respeta tope ±6; `[zeffect]`). |
| `effect: "clearnegativeboost"` | 50 | Todas las etapas negativas del usuario pasan a 0 (solo las negativas; las positivas se conservan); log `-clearnegativeboost ... [zeffect]`. |
| `effect: "heal"` | 12 | `battle.heal(pokemon.maxhp, ...)`: cura al usuario a PS máximos (`-heal ... [zeffect]`). |
| `effect: "crit2"` | 5 | Añade el volátil `focusenergy` al usuario (ratio crítico +2; log `-start ... move: Focus Energy [zeffect]`). |
| `effect: "redirect"` | 2 | Añade el volátil `followme` al usuario (en individuales sin efecto de redirección, pero es el estado que replica Showdown). |
| `effect: "healreplacement"` | 2 | Añade la slot-condition `healreplacement` a la ranura del usuario: al entrar el reemplazo, se cura a PS máximos y se elimina (`-activate ... healreplacement`; al entrar `-heal ... [from] move: Parting Shot|[zeffect]`). |
| `effect: "curse"` | 1 | Curse (Ghost): si el usuario es tipo Fantasma se cura a PS máximos; si no, +1 Atk. |

- Listas: `crit2` = acupressure, foresight, heartswap, sleeptalk, tailwind. `redirect` = destinybond, grudge. `healreplacement` = memento, partingshot. `heal` = aromatherapy, bellydrum, conversion2, haze, healbell, mist, psychup, refresh, spite, stockpile, teleport, transform. `curse` = curse. `clearnegativeboost` = 50 (p. ej. acidarmor, agility, amnesia, calmmind, swordsdance, quiverdance, recover, roost, shellsmash, shiftgear, spore, substitute, protect, batonpass, coil, dragondance…).
- Los 34 movimientos de estado **sin** `zMove` (no se puede hacer Z con ellos): `assist, burningbulwark, chillyreception, clangoroussoul, coaching, corrosivegas, courtchange, decorate, doodle, dragoncheer, filletaway, healingwish, junglehealing, lifedew, lunarblessing, lunardance, magicpowder, metronome, naturepower, noretreat, obstruct, octolock, powershift, revivalblessing, shelter, silktrap, snowscape, spicyextract, stuffcheeks, takeheart, tarshot, teatime, tidyup, victorydance`.
- Verificado [G]: Z-Splash → `-boost ... atk|3|[zeffect]` (Z2a); Z-Swords Dance con Atk −1 previo (Growl) → `-clearnegativeboost ... [zeffect]` y después `-boost ... atk|2` (la base Swords Dance se ejecuta tras el Z-Power; resultado final Atk +2) (Z2b); Z-Haze con Mew 176/207 y Snorlax +2 Atk → `-heal 207/207 [zeffect]`, después `-clearallboost` del Haze base (Z4); Z-Tailwind → `-start ... move: Focus Energy [zeffect]` + `-sidestart ... Tailwind` (Z9); Z-Parting Shot → `-activate ... healreplacement`, `-unboost ... atk|1`, `-unboost ... spa|1`, y cambio forzado del usuario; el reemplazo entra con 224/267 y se cura a 267/267 `[from] move: Parting Shot|[zeffect]` (Z3); Z-Sing con tirada de precisión 99 (falla, 55 %) → `-miss` pero `-boost ... spe|1|[zeffect]` (Z8).

### 3.5 Interacciones de Z-movimientos

| Interacción | Regla Showdown 0.11.11 | Verificación |
|---|---|---|
| Precisión | Z dañinos (genéricos y específicos): `accuracy: true` → sin tirada, ignoran etapas de precisión/evasión. Z de estado: conservan la precisión del movimiento base (pueden fallar; el efecto Z-Power ya se aplicó). | C14 (Z-Psychic acierta con +3 evasión, solo tiradas de crítico/daño); Z8 |
| Inmunidad de tipo | Se comprueba normal con el tipo del Z (p. ej. Breakneck Blitz Normal no toca Fantasma; Acid Downpour no toca Acero). No hay inmunidades especiales de Z. | código `hitStepTypeImmunity` |
| Protect / Detect / escudos | `checkMoveBypassesProtect` (`battle.js:1073-1081`): para un movimiento `isZOrMaxPowered` que **no** sea `gmaxoneblow`/`gmaxrapidflow`, si el escudo llama a `checkMoveBypassesProtect` y el movimiento no tiene `flags.protect`, el escudo no lo bloquea y en su lugar se marca `bypassProtect = true`; en `modifyDamage` (L1516-1523) el daño final se multiplica por **0.25** y se emite `-zbroken target`. Los Z dañinos tienen `flags:{}` → **atraviesan Protect al 25 %** y sus efectos (p. ej. bajar stats) siguen aplicándose. Si el escudo bloquea a un Z de estado (copia del base con `flags.protect:1` y categoría Status; Protect/Detect/Baneful/Spiky sí bloquean estado), el Z-Power ya se aplicó antes pero el efecto base no (no hay `-unboost` ni cambio). | [G] Z6: Shattered Psyche (117 sin Protect) contra Protect → `-zbroken`, 29 de daño (235→206 = 117×0.25 redondeado); Z7: Z-Parting Shot contra Protect → `-activate ... healreplacement`, `-activate ... move: Protect`, sin `-unboost`, sin cambio (el usuario se queda) |
| Max Guard | `maxguard` no llama a `checkMoveBypassesProtect`: bloquea íntegramente Z-moves y Max Moves (0 daño, sin `-zbroken`) salvo lista blanca (`gmaxoneblow`, `gmaxrapidflow`, `feint`, etc.). | D4b (Max Strike vs Max Guard = 0) y código `moves.js:11200-11244` |
| Sustituto / Disguise | No verificado con sonda; el Z activo se comporta como cualquier movimiento: los Z dañinos genéricos/específicos sin `bypasssub`/`sound` chocan con el Sustituto (el daño va al sustituto); los que tienen `bypasssub`/`sound` (Clangorous Soulblaze) lo ignoran; Z de estado depende de `flags` del base. Disguise (Mimikyu) es habilidad con `onDamage` no implementada aún. | fuera de primer corte si Sustituto/Disguise no están |
| Taunt / Disable / Encore / Choice / Assault Vest | Choice y Assault Vest son **incompatibles con Z** (mismo slot de objeto: el cristal Z ocupa el objeto). Taunt/Disable/Encore: un Z puede elegirse desde una ranura deshabilitada si existe al menos otra ranura no deshabilitada (§3.2); si todas están deshabilitadas → Struggle y no hay Z. | Z11fix, X4, C15a |
| Sheer Force | No se aplica a Z-moves: el movimiento activo Z no tiene secundarios (el boost de Sheer Force se calcula sobre `hasSheerForceBoost`/secundarios del movimiento activo); Sheer Force sí boostea el movimiento base normal. | [G] C17a-d: Z Acid Downpour de Nidoking Sheer Force = 105 y con Poison Point = 105 (235→130); Sludge Bomb normal: Sheer Force 70 (235→165) vs Poison Point 54 (235→181) |
| Life Orb / Expert Belt / STAB / crítico | Se aplican normalmente al Z (el Z es un movimiento del tipo Z; Life Orb y Expert Belt ya se aplican por daño/tipo; STAB según tipo Z vs tipos del usuario; crítico normal). | código; Sheer Force C17 |
| Dynamax | Un portador de cristal Z no puede Dynamax (`getDynamaxRequest`: `item.zMove` → sin request) y un Dynamaxed no puede llevar cristal Z; no coexisten. | D12b (`canDynamax:false` para Mew@Normalium Z), código |
| Tera | Un portador de cristal Z no puede Tera (`canTerastallize` null por `item.zMove`). | A7b |
| Mega / Ultra | Mismo objeto: no se puede Mega con Z; Ultranecrozium Z es la excepción que habilita Ultra Burst y luego el Z específico `Light That Burns the Sky`. | M6 |
| Transform | `canZMove` solo excluye transformados si la especie es Mega/Primal/Ultra; un transformado normal con cristal Z válido puede usar Z según código (poco común; no verificado). | código L1230 |
| `lastMove` y Disable/Encore | Tras un Z, `lastMove` es el Z (`isZOrMaxPowered`), por lo que Disable y Encore fallan al intentar fijarlo. | Z11 (Disable falla tras Z); X3 |

### 3.6 Datos faltantes para Z-movimientos

- `items.json` ya exporta `zMove`, `zMoveType`, `zMoveFrom`, `itemUser` (153 objetos con `itemUser`, 35 con `zMove`); `CcData.cpp` **no carga `itemUser`** y `ItemData` no tiene ese campo (necesario para validar `Pikachu-Alola`, `Lycanroc-Dusk`, `Necrozma-Ultra`, etc.). Hay que añadir `std::vector<std::string> itemUser` (ids normalizados) y `bool zMoveGeneric` (distinguir `zMove === true` de cadena; hoy `hasZMove` + `zMoveName` vacío ya lo permite, pero conviene un flag explícito).
- `moves.json` exporta `zMove` (objeto `{basePower}` o `{boost}` o `{effect}`) y `isZ:true`; `CcData.cpp` **no parsea `zMove`**: añadir `int zMoveBasePower`, `std::map<std::string,int> zMoveBoost`, `std::string zMoveEffect`, `bool zMovePresent`, y `bool isZ` (ya está).
- `isZ` en `moves.json` es `true` para los 35 Z (se pierde la cadena del cristal de los específicos, pero el mapeo se obtiene de `items.json.zMove`/`zMoveFrom`).
- Los efectos de Z específicos y los `zMove.boost/effect` son datos/funciones no exportables: los boosts/effects ya están en JSON; los `onHit`/`onModifyMove` de los 17 específicos y de `Guardian of Alola`/`Light That Burns the Sky`/etc. van en tablas C++ por id (§7.5).
- Lista de `zMove` en `moves.json`: 829 movimientos no-Z; 235 de estado con Z; 594 dañinos con `basePower`; 34 de estado sin Z; Struggle sin Z.

---

## 4. Dynamax / Gigantamax

> **Nota de versión:** en Showdown 0.11.11 Dynamax solo está activo en `gen === 8` (`side.dynamaxUsed = this.battle.gen !== 8`, `side.js:101`; `canDynamaxNow()` exige `gen === 8`, `side.js:139-143`). `gen8customgame` es el formato oráculo (permite Mega y Z además de Dynamax; no Tera). En Cell Zero Dynamax se habilita por regla de formato junto con los datos de Gen 9; las reglas de abajo son las de Showdown 0.11.11 (código base + `data/mods/gen8`), con las particularidades Cell Zero marcadas en §5.

### 4.1 Fuente Showdown

- `pokemon.js`: `dynamaxLevel` (L121, clamp 0..10, default 10), `gigantamax = set.gigantamax || false` (L122), `canGigantamax = baseSpecies.canGigantamax || null` (L247), `getUndynamaxedHP` (L435-441), `getMoves` (L622-695; rama Dynamax L673-675), `maxMoveDisabled` (L696-701), `getDynamaxRequest` (L702-727), `getMoveRequestData` (L772-782), `getTypes`/`isGrounded`/etc. sin cambios por Dynamax.
- `side.js`: `dynamaxUsed` (L101), `canDynamaxNow` (L139-143), `chooseMove` rama dynamax (L423-427, L482-485, L546-561, L585, L594), `updateDisabledRequest` (L640-644).
- `battle-queue.js`: order `runDynamax = 105` (L89), inserción antes del movimiento si `action.maxMove && !pokemon.volatiles["dynamax"]` (L139-144).
- `battle-actions.js`: `MAX_MOVES` (L28-48), `getMaxMove` (L1258-1267), `getActiveMaxMove` (L1268-1287), `runMove` (L222-227, L251, L263-269, L340-346), `getDamage` (L1406-1408: Max move de un no-Dynamax da BP 0), `getActionSpeed` (`battle.js:2145-2182`), `checkMoveBypassesProtect` (`battle.js:1073-1081`).
- `conditions.js`: volátil `dynamax` (L748-797), `choicelock` (L333-368), `stall` (L439-460), `healreplacement` (L424-438), `partiallytrapped` (L242-271).
- `data/moves.js`: 19 Max moves (L11070-11536), 33 G-Max moves (L6769-7570 y siguientes), `maxguard` (L11176-11249), condiciones embebidas de G-Max (p. ej. `gmaxwildfire.condition`), `terablast`/`terastarstorm` con `maxMove.basePower`.
- `data/items.js`: Choice Band/Specs/Scarf (L973-1043: `onModifyAtk/SpA/Spe` retornan sin boost si `pokemon.volatiles["dynamax"]`; `onModifyMove` añade `choicelock`), Assault Vest (L330), Life Orb (L3405).
- `data/abilities.js`: Gorilla Tactics (L1634-1674: sin boost de Atk y sin lock mientras `dynamax`), Liquid Voice (L2390-2396: no convierte sonido si `dynamax`), Innards Out (L2114-2120: usa `getUndynamaxedHP(damage)`), `dynamax` check en `battle.js:1084` (Skill Swap).
- `data/mods/gen8/moves.js`: overrides de G-Max (stubs); `formats-data.js`, `pokedex.js` (no relevantes para batalla).

### 4.2 Disponibilidad y requisitos

`getDynamaxRequest(pokemon)` (`pokemon.js:702-727`):

1. `side.canDynamaxNow()`: `gen === 8` y `!side.dynamaxUsed` (1 Dynamax por bando y batalla; en multi hay turnos pares/impares por bando, fuera de individuales).
2. `if (species.isMega || species.isPrimal || species.forme === "Ultra" || item.zMove || pokemon.canMegaEvo) return;` — no puede Dynamax si ya es Mega/Primal/Ultra, si lleva **cualquier** cristal Z (`item.zMove`), o si **puede Mega Evolucionar** (`canMegaEvo` truthy: piedra Mega acorde, o Rayquaza con Ascenso Draco; una piedra Mega de otra especie no bloquea). Nota: `gen8customgame` con Charizard@Charizardite X da `canMegaEvo:true` → `canDynamax:false` (verificado [G] D12c); Mew@Normalium Z → `canDynamax:false` (D12b).
3. `if (species.cannotDynamax || illusion?.species.cannotDynamax) return;` — especies con `cannotDynamax: true` en el Dex: **`zacian`, `zaciancrowned`, `zamazenta`, `zamazentacrowned`, `eternatus`, `eternatuseternamax`**. Verificado [G] D12a: Zacian `canDynamax:false` y error `Zacian can't Dynamax now`.
4. Construye `maxMoves` por cada ranura: `maxMove = getMaxMove(move, pokemon)`; si existe, entrada `{move: maxMove.id, target: maxMove.target}` con `disabled:true` si `maxMoveDisabled(move)`; `atLeastOne` si alguna no está deshabilitada; si ninguna → `return` (sin `canDynamax`). `maxMoveDisabled(baseMove)`: `!getMoveData(baseMove.id)?.pp` (PP del movimiento base = 0) **o** (`baseMove.category === "Status"` y (`hasItem("assaultvest")` o `volatile taunt`)).
5. Si `this.canGigantamax && this.gigantamax` → `result.gigantamax = this.canGigantamax` (nombre del G-Max move, p. ej. `"G-Max Wildfire"`).
6. En request: `canDynamax:true` si `getDynamaxRequest()` truthy; `maxMoves` se envía si `canDynamax || volatiles["dynamax"]` (`getMoveRequestData` L779-780).

- **No hace falta objeto** (ni Dynamax Band): en Showdown es una regla del formato/bando; en Cell Zero se habilita por modo de batalla (§5).
- **Factor G:** `gigantamax` es un flag por Pokémon del set (`set.gigantamax`, booleano, default `false`), y `canGigantamax` es el nombre del G-Max move de la **especie** (`species.canGigantamax`, p. ej. `Charizard → "G-Max Wildfire"`). En los datos de Showdown 0.11.11 hay **41 especies con `canGigantamax`** (los 33 movimientos G-Max; Alcremie y sus 8 formas comparten `G-Max Finale`, Toxtricity y Low-Key `G-Max Stun Shock`, Urshifu y Rapid-Strike tienen `G-Max One Blow`/`G-Max Rapid Flow`). **`canGigantamax` NO está exportado en `species.json`** (ver §6.7); las especies `*gmax` que sí incluye `species.json` (34: `venusaurgmax`, `charizardgmax`, …) son formas cosméticas de Showdown con `weighthg:0` y `battleOnly`, **no** se usan en batalla: el G-Max es la especie base + flag `gigantamax` + `canGigantamax`. En Cell Zero: `BattlePokemon.gigantamaxFactor` (bool, por defecto `false`; el constructor de equipos/UI de Cell Zero puede ponerlo `true` por defecto para especies con `canGigantamax`, ya que no hay “factores G” de incursiones; para paridad con Showdown se pasa explícito).
- **`cannotDynamax`** tampoco está exportado en `species.json` (6 especies).
- `species.cannotDynamax` en Showdown: `zacian`, `zaciancrowned`, `zamazenta`, `zamazentacrowned`, `eternatus`, `eternatuseternamax`.
- `formats-data`/`mods/gen8`: no cambian estas reglas.

### 4.3 Declaración, orden y resolución

- Se declara **al elegir movimiento**: en Showdown `move N dynamax`; acción `move` con `action.maxMove = maxMove.id` (`side.js:423-427`, `546-561`, `585`). El motor lo modela con `SetDynamaxChoice(side)` + `ChooseMove(side, moveIndex)`.
- `battle-queue.js:139-144`: si `action.maxMove && !pokemon.volatiles["dynamax"]`, inserta antes una acción `runDynamax` (order **105**). `runAction`: `action.pokemon.addVolatile("dynamax"); side.dynamaxUsed = true; allySide?.dynamaxUsed = true` (`battle.js:2235-2239`). La acción `runDynamax` se ejecuta **antes** de Tera (106) y movimientos (200), después de Mega (104). El orden entre dos `runDynamax`/`megaEvo`/`terastallize` es por velocidad del Pokémon; tras una acción 105, si la siguiente es `move`/`runDynamax`, se reordena por velocidad (`battle.js:2403-2409`). Dynamax no cambia la velocidad.
- **El Pokémon sigue usando Max Moves automáticamente los 3 turnos** (incluido el turno en que se declara): en `side.js` `chooseMove`, `const maxMove = event === "dynamax" || pokemon.volatiles["dynamax"] ? getMaxMove(move, pokemon) : void 0;` (L423). En los turnos 2 y 3 la elección es `move N` normal (sin sufijo `dynamax`); si se manda `dynamax` estando ya Dynamaxed, `side.js:548-551` lo ignora (`dynamax = false`). El movimiento base elegido en cada turno determina el Max Move de ese turno; **no** se reemplazan las ranuras de forma permanente.
- **Coste de PP:** se descuenta 1 PP del movimiento **base** elegido (`pokemon.deductPP(baseMove, ...)` en `runMove` L251), no del Max Move. `getMoves` durante Dynamax deshabilita la ranura si `maxMoveDisabled(baseMove)` (PP base 0, o estado con AV/Taunt). Verificado [G] D1: Strength pp 24→23 (T1), 23→22 (T2 Max Strike), 22→21 (T3)…
- **Prioridad de acción de los Max Moves (`getActionSpeed`, `battle.js:2145-2182`):** si `action.maxMove`, `maxMoveName = getMaxMove(action.maxMove, pokemon)`; `maxMove = getActiveMaxMove(action.move, pokemon)`; si existe y `isMax`, `move = maxMove`; luego `priority = this.dex.moves.get(move.id).priority` — es decir, la prioridad **del Max Move en datos**: **0** para todos los Max/G-Max salvo **Max Guard = +4**. NO usa la prioridad del movimiento base. Verificado [G]: Mew lento con Extreme Speed (+2) + Dynamax vs Pikachu rápido con Quick Attack (+1): **Pikachu va primero** (Quick Attack) y luego Max Strike; control sin Dynamax: Extreme Speed (+2) de Mew va primero. En la práctica: Max dañinos prioridad 0; Max Guard prioridad +4 (independientemente del movimiento de estado base; p. ej. Splash → Max Guard también +4 y actúa antes que Max Strike del rival, D4b).
- **Si el usuario duerme/está paralizado/confuso/flinch al declarar Dynamax:** la acción `runDynamax` (105) se ejecuta igual (empieza el Dynamax, duplica PS, gasta el cupo del bando) y después la acción `move` falla en `BeforeMove` (pierde el turno pero el contador de Dynamax avanza en el residual). Verificado [G] X6: T1 Mew Spore (sueño 4 turnos, `random(2,5)=4`); T2 Snorlax `move 1 dynamax` dormido → `-start ... Dynamax`, PS 235→470, luego `cant ... slp`; T3 `cant ... slp` (dynamax turns 2); T4 despierta (`-curestatus slp`), usa Max Strike (75 a Mew), y al final del turno 4 `-end ... Dynamax`, PS 235/235. Es decir, el Dynamax se activó aunque no pudo atacar y duró sus 3 turnos (T2, T3, T4) con solo un ataque.
- **G-Max:** al usar un movimiento de categoría distinta de Estado, si `pokemon.gigantamax && pokemon.canGigantamax` y el tipo del movimiento base (tras `ModifyType` de habilidades, ver abajo) coincide con el tipo del G-Max move, se usa el G-Max move; si no coincide, el Max Move normal del tipo. `getMaxMove` (`pokemon.js:1258-1267`) y `getActiveMaxMove` (`battle-actions.js:1268-1287`). Verificado [G] D3a: Charizard con `gigantamax:true` (G-Max Wildfire, Fire): Flamethrower → **G-Max Wildfire**; Air Slash (Flying) → **Max Airstream** (no G-Max). D3b: Charizard sin flag → Flamethrower → **Max Flare**.

### 4.4 Movimientos Max: selección, potencia y efectos

**`getActiveMaxMove(baseMove, pokemon)`** (`battle-actions.js:1268-1287`):

1. Si `move.name === "Struggle"` → devuelve Struggle sin cambios (no hay Max de Struggle; en Dynamax con PP de todo 0 / Struggle se usa Struggle normal).
2. `maxMove = dex.getActiveMove(MAX_MOVES[category === "Status" ? "Status" : move.type])` (tabla de 19; un Max move por tipo + Max Guard para Estado; los datos tienen `category:"Physical"` y `basePower:10` o 100/0 como placeholders).
3. Si `move.category !== "Status"`:
   - si `pokemon.gigantamax && pokemon.canGigantamax`: `gMaxMove = dex.getActiveMove(canGigantamax)`; si existe y `gMaxMove.type === move.type` → `maxMove = gMaxMove`.
   - si `maxMove.id` **no** es `gmaxdrumsolo`, `gmaxfireball` ni `gmaxhydrosnipe`: `maxMove.basePower = move.maxMove.basePower` (el campo por movimiento base; **obligatorio**: Showdown lanza error si falta). Para esos 3 G-Max, `basePower` queda **160** siempre (e ignoran habilidades).
   - `maxMove.category = move.category` (Físico/Especial del movimiento base).
4. `maxMove.baseMove = move.id`; `maxMove.priority = move.priority` (solo efecto interno; la cola usa la prioridad del Max move en datos, §4.3); `maxMove.isZOrMaxPowered = true`.
5. Antes de construir el Max move, `useMoveInner` (L340-343) ejecuta `ModifyType` sobre el movimiento **base** si `maxMove && category !== "Status"`: habilidades de cambio de tipo (Pixilate, Aerilate, Galvanize, Refrigerate, Pixilate…; **Liquid Voice no** si está Dynamaxed) y `-ate` pueden cambiar el tipo del base y por tanto el tipo del Max Move y si coincide con un G-Max. Ojo: `getActiveMaxMove` se llama dos veces (en `runMove` L225-227 y en `useMoveInner` L344-346); el chequeo de G-Max usa el `move.type` ya modificado en `useMoveInner`.
6. **Lo que se descarta del movimiento base:** efectos secundarios (`secondary`/`secondaries`), drenaje, retroceso, `self` boosts (Close Combat, Overheat…), `selfBoost`, estado primario, `sideCondition`, `weather`, `forceSwitch`, prioridad (para la cola), flags de contacto/protect/sound/etc. (los Max moves tienen `flags:{}`), `hasSheerForce` (no hay secundarios → Sheer Force no boostea Max; el ataque base sí). Se conservan: tipo (vía Max/G-Max), categoría, potencia (`maxMove.basePower` del base), y el objetivo pasa a `adjacentFoe` (individuales: el rival) o `self` para Max Guard. La precisión del Max move es `true` en datos (sin tirada; ignora etapas de precisión/evasión), pero **la inmunidad de tipo sí se comprueba** (p. ej. Max Strike Normal vs Fantasma → `-immune`; Max Knuckle Lucha vs Fantasma → `-immune` y **no** da el +1 Atk, verificado [G] IMM1; Max Phantasm Fantasma vs Normal inmune, D13).
7. **Efectos Max/G-Max:** se ejecutan como `self.onHit(source)` / `onHit(target, source, move)` **solo si el usuario sigue en `volatiles["dynamax"]`** (los Max normales llevan `if (!source.volatiles["dynamax"]) return;`), después del daño y **si el movimiento ha golpeado a algún objetivo** (si el objetivo es inmune o el movimiento no llega a golpear, no hay efecto: IMM1). A través de Protect (25 %) el efecto **sí** se aplica (D4a: Max Strike baja Velocidad −1 a través de Protect; IMM2: Max Flare pone sol a través de Protect).

**Tabla de Max Moves (19) y efectos** (todos `isMax:true`, `accuracy:true`, `priority:0` salvo Max Guard `+4`, `flags:{}`, `target: adjacentFoe` salvo Max Guard `self`):

| Tipo | Max Move (id) | Efecto al golpear (`self.onHit` / `onHit`) |
|---|---|---|
| Normal | Max Strike (`maxstrike`) | rival −1 Vel |
| Fire | Max Flare (`maxflare`) | `setWeather("sunnyday")` (5 turnos; sin Heat Rock: `setWeather` sin fuente) |
| Water | Max Geyser (`maxgeyser`) | `setWeather("raindance")` (5) |
| Rock | Max Rockfall (`maxrockfall`) | `setWeather("sandstorm")` (5) |
| Ice | Max Hailstorm (`maxhailstorm`) | `setWeather("hail")` (5; granizo Gen 8: daño 1/16 a no Hielo, activa Ice Body/Snow Cloak, etc.) |
| Electric | Max Lightning (`maxlightning`) | `setTerrain("electricterrain")` (5) — **requiere terreno** (M1j/M1l) |
| Psychic | Max Mindstorm (`maxmindstorm`) | `setTerrain("psychicterrain")` (5) — requiere terreno |
| Grass | Max Overgrowth (`maxovergrowth`) | `setTerrain("grassyterrain")` (5) — requiere terreno |
| Fairy | Max Starfall (`maxstarfall`) | `setTerrain("mistyterrain")` (5) — requiere terreno |
| Fighting | Max Knuckle (`maxknuckle`) | aliados + usuario +1 Atk (solo el usuario en individuales) |
| Poison | Max Ooze (`maxooze`) | aliados + usuario +1 SpA |
| Steel | Max Steelspike (`maxsteelspike`) | aliados + usuario +1 Def |
| Ground | Max Quake (`maxquake`) | aliados + usuario +1 SpD |
| Flying | Max Airstream (`maxairstream`) | aliados + usuario +1 Vel |
| Bug | Max Flutterby (`maxflutterby`) | rival −1 SpA |
| Ghost | Max Phantasm (`maxphantasm`) | rival −1 Def |
| Dark | Max Darkness (`maxdarkness`) | rival −1 SpD |
| Dragon | Max Wyrmwind (`maxwyrmwind`) | rival −1 Atk |
| Status | Max Guard (`maxguard`) | volátil `maxguard` en el usuario (ver §4.6) |

Verificado [G] D2b/D2c/D1: Snorlax 252 Atk (162) vs Snorlax 252 PS/252 Def (267 PS, Def 117): Max Knuckle (Brick Break 75→BP 90) hace **94** (267→173) y sube Atk +1; Max Airstream (Aerial Ace 60→BP 110) hace **86** (173→87) y sube Vel +1; (Max Steelspike KO). Charizard 252 SpA Flamethrower (90→Max Flare BP 130, Especial) vs Snorlax 0 EV (235 PS): **91** (235→144) y `-weather|SunnyDay`; el siguiente Max Flare en sol hace **136** (144→8) (sol ×1.5).

**Potencia de los Max Moves (campo `maxMove.basePower` por movimiento base):** no hay fórmula; es un campo autorado por movimiento en `data/moves.js` que **no se exporta** en `moves.json` (0 de 951 movimientos lo tienen; añadir a `build_data.mjs`, §6.7). Valores posibles y reparto sobre los 594 movimientos dañinos no-Z no-Max:

| BP Max | Nº movs | Ejemplos (BP base → Max BP) |
|---|---|---|
| 70 | 10 | Acid (40→70), Acid Spray (40→70), Mach Punch (40→70), Power-Up Punch (40→70), Rock Smash (40→70), Vacuum Wave (40→70), Mortal Spin (30→70), Smog (30→70), Arm Thrust (15→70), Poison Sting (15→70) |
| 75 | 6 | Clear Smog (50→75), Karate Chop (50→75), Poison Fang (50→75), Poison Tail (50→75), Counter (0→75), Seismic Toss (0→75) |
| 80 | 10 | Triple Kick (10→80), Double Kick (30→80), Barb Barrage (60→80), Circle Throw (60→80), Force Palm (60→80), Hidden Power (60→80), Revenge (60→80), Rolling Kick (60→80), Storm Throw (60→80), … |
| 85 | 7 | Low Sweep (65→85), Sludge (65→85), Upper Hand (65→85), Venoshock (65→85), Cross Poison (70→85), Vital Throw (70→85), Wake-Up Slap (70→85) |
| 90 | 79 | Tackle (40→90), Ember (40→90), Accelerock (40→90), Aqua Jet (40→90), Bubble (40→90), Absorb (20→90), Nuzzle (20→90), Brick Break (75→90), Aura Sphere (80→90), Sacred Sword (90→90), Sludge Wave (95→90), … |
| 95 | 8 | Axe Kick (120→95), Belch (120→95), Close Combat (120→95), Focus Blast (120→95), Gunk Shot (120→95), Multi-Attack (120→95), Superpower (120→95), High Jump Kick (130→95) |
| 100 | 45 | Flame Charge (50→100), Cut (50→100), Vine Whip (45→100), Comet Punch (18→100), Fury Swipes (18→100), Twineedle (25→100), Focus Punch (150→100), Meteor Assault (150→100), … |
| 110 | 63 | Aerial Ace (60→110), Bite (60→110), Acrobatics (55→110), Icy Wind (55→110), Electroweb (55→110), Grassy Glide (55→110 en gen9), … |
| 120 | 52 | Fire Fang (65→120), Aurora Beam (65→120), Bone Club (65→120), Facade (70→120), Double Hit (35→120), Spike Cannon (20→120), … |
| 130 | 222 | Flamethrower (90→130), Thunderbolt (90→130), Surf (90→130), Ice Beam (90→130), Energy Ball (90→130), Body Slam (85→130), Fire Punch (75→130), Giga Drain (75→130), Dragon Pulse (85→130), Dark Pulse (80→130), Moonblast (95→130), Power Gem? …, multigolpes de 2-5 como Bullet Seed/Rock Blast/Icicle Spear (25→130), Bonemerang/Dragon Darts (50→130), Dual Wingbeat (40→130), Population Bomb (20→90 excepción), … |
| 140 | 72 | Fire Blast (110→140), Hydro Pump (110→140), Blizzard (110→140), Hurricane (110→140), Brave Bird (120→140), Double-Edge (120→140), Dragon Ascent (120→140), Leaf Storm (130→140), Overheat (130→140), Blood Moon (140→140), Boomburst (140→140), Solar Blade (125→140), Tachyon Cutter (50→140), Triple Axel (20→140), … |
| 150 | 20 | Giga Impact (150→150), Blast Burn/Hydro Cannon/Frenzy Plant (150→150), Eruption/Water Spout/Dragon Energy (150→150), Head Smash (150→150), V-Create (180→150), Self-Destruct (200→150), Explosion (250→150), Eternabeam (160→150), Gigaton Hammer (160→150), Prismatic Laser (160→150), … |

- **Diferencias Gen 8 vs Gen 9 en `maxMove.basePower`** (Showdown `mods/gen8/moves.js` vs datos gen9): `grassyglide` 110 (gen9) vs 120 (gen8); `hiddenpower` 80 vs 110; `lusterpurge` 130 vs 120; `mistball` 130 vs 120. **Decisión:** exportar y usar los valores del Dex gen9 (coherente con que `moves.json` es Gen 9 y con las BP de Gen 9 de esos movimientos); documentar la divergencia de 4 movimientos frente a gen8.
- Los Max moves **no** tienen PP propio; los 10 PP de datos no se usan. `getDynamaxRequest` los lista por ranura; `maxMoves.maxMoves[i].disabled` según PP base/estado+AV/Taunt.

### 4.5 Movimientos G-Max (33)

Lista de especies con `canGigantamax` (41 especies; `especie→G-Max move id`; exportar a `species.json`):

```
venusaur→gmaxvinelash, charizard→gmaxwildfire, blastoise→gmaxcannonade, butterfree→gmaxbefuddle, pikachu→gmaxvoltcrash,
meowth→gmaxgoldrush, machamp→gmaxchistrike, gengar→gmaxterror, kingler→gmaxfoamburst, lapras→gmaxresonance,
eevee→gmaxcuddle, snorlax→gmaxreplenish, garbodor→gmaxmalodor, melmetal→gmaxmeltdown, rillaboom→gmaxdrumsolo,
cinderace→gmaxfireball, inteleon→gmaxhydrosnipe, corviknight→gmaxwindrage, orbeetle→gmaxgravitas, drednaw→gmaxstonesurge,
coalossal→gmaxvolcalith, flapple→gmaxtartness, appletun→gmaxsweetness, sandaconda→gmaxsandblast, toxtricity→gmaxstunshock,
toxtricitylowkey→gmaxstunshock, centiskorch→gmaxcentiferno, hatterene→gmaxsmite, grimmsnarl→gmaxsnooze, alcremie→gmaxfinale,
alcremierubycream→gmaxfinale, alcremiematchacream→gmaxfinale, alcremiemintcream→gmaxfinale, alcremielemoncream→gmaxfinale,
alcremierubyswirl→gmaxfinale, alcremiecaramelswirl→gmaxfinale, alcremierainbowswirl→gmaxfinale, copperajah→gmaxsteelsurge,
duraludon→gmaxdepletion, urshifu→gmaxoneblow, urshifurapidstrike→gmaxrapidflow
```

Efectos de los 33 G-Max moves (`self.onHit`/`onHit` en `moves.js`; `gmax*` con `basePower:10` placeholder salvo Drum Solo/Fireball/Hydrosnipe 160; todos `isMax:true`, precisión true, target `adjacentFoe`, flags `{}`; el tipo debe coincidir con el del movimiento base y ser categoría ≠ Estado):

| G-Max (id) | Tipo | Efecto | Complejidad |
|---|---|---|---|
| gmaxwildfire / gmaxvinelash / gmaxcannonade / gmaxvolcalith | Fire / Grass / Water / Rock | Añade side-condition al lado **rival** con duración **4**: `onResidualOrder 5, subOrder 1`: cada Pokémon de ese lado **que no tenga el tipo del movimiento** (tipos actuales; Tera cuenta) pierde `baseMaxhp / 6` (truncado) al final de cada turno, empezando el mismo turno del golpe (4 ticks: T1..T4; verificado [G] D3a/`GMAX_TICKS`: Blissey 362 PS: 298→238→178→118→58, `-sideend` tras el 4.º tick). Inmune si tiene el tipo (p. ej. Tera Fire evita G-Max Wildfire). | simple (requiere side-condition con daño residual) |
| gmaxsteelsurge | Steel | Añade `gmaxsteelsurge` al lado rival: al entrar un Pokémon (salvo Botas Ligeras), daño `maxhp × 2^typeMod / 8` con efectividad de **Acero** (como Stealth Rock de Acero; verificado [G] D6: Togekiss 160 PS, Acero 2× vs Hada → 40 de daño, 120/160); una capa; Defog/Spin/G-Max Wind Rage lo limpian. | simple-media |
| gmaxstonesurge | Water | Añade `stealthrock` al lado rival (trampa ya implementada). | simple |
| gmaxwindrage | Flying | Elimina pantallas/estados del rival (`reflect, lightscreen, auroraveil, safeguard, mist`), trampas de ambos lados (`spikes, toxicspikes, stealthrock, stickyweb, gmaxsteelsurge`) y `clearTerrain()` (todos los terrenos). | media (depende de pantallas/terreno) |
| gmaxdrumsolo, gmaxfireball, gmaxhydrosnipe | Grass, Fire, Water | **Siempre 160 BP** e **ignoran habilidades** del objetivo (como Mold Breaker). No usan `maxMove.basePower` del base. | simple (flag `ignoreAbility` + BP 160) |
| gmaxoneblow, gmaxrapidflow | Dark, Water | **Atraviesan Max Guard** (lista blanca de `maxguard`); además `checkMoveBypassesProtect` los excluye de `bypassProtect`, así que Protect normal **no** los bloquea ni reduce (no tienen `flags.protect`). | simple (marca en Max Guard) |
| gmaxmalodor | Poison | `trySetStatus("psn")` a rivales (respeta tipo Acero/Veneno, habilidad, estado existente). | simple |
| gmaxvoltcrash | Electric | `trySetStatus("par")` a rivales. | simple |
| gmaxbefuddle | Bug | A cada rival: `this.sample(["slp","par","psn"])` → estado aleatorio (una tirada `random(3)` por rival; `sample` usa `random(items.length)`). | simple (RNG) |
| gmaxstunshock | Electric | A cada rival: `random(2)`; 0 → `par`, 1 → `psn`. | simple (RNG) |
| gmaxsnooze | Dark | `onHit` sobre el objetivo (solo el objetivo golpeado): si ya tiene estado o es inmune a `slp` → nada; si `randomChance(1,2)` (50 %) → nada; si no → añade volátil `yawn` (se duerme al final del turno siguiente; requiere Yawn, M1l-b). | simple-media |
| gmaxchistrike | Fighting | A aliados+usuario: añade volátil `gmaxchistrike` (capas 1..3; `onRestart` +1 capa hasta 3; `onModifyCritRatio` suma capas al ratio de crítico; el volátil se copia con Transform/`copyVolatileFrom`, no con Baton Pass normal). | simple |
| gmaxfinale | Fairy | Cura a aliados+usuario `maxhp / 6` (`this.heal(pokemon.maxhp / 6, ...)`; en Showdown `heal` redondea? usar `trunc`/`floor` como `heal` de Showdown: `trunc`). | simple |
| gmaxreplenish | Normal | `if (randomChance(1,2)) return;` (50 % no hace nada); si no, para aliados+usuario sin objeto cuyo `lastItem` sea baya: restaura la baya (`setItem`, log `-item ... [from] move: G-Max Replenish`). Requiere `lastItem` de bayas consumidas. | media (requiere bayas/lastItem) |
| gmaxdepletion | Dragon | A rivales: `move = pokemon.lastMove`; si no hay o es Z → skip; si es Max usa `move.baseMove`; `deductPP(move.id, 2)`; si deductions > 0 → `-activate ... move: G-Max Depletion ...`. | media (requiere lastMove/PP) |
| gmaxmeltdown | Steel | A rivales: si no está Dynamaxed (el objetivo) → añade volátil `torment` (duración 3; no puede usar el mismo movimiento dos turnos seguidos). | media (Torment, M1l-b) |
| gmaxterror | Ghost | A rivales: `addVolatile("trapped", source, null, "trapper")` (no pueden cambiar; requiere trapping). | media |
| gmaxcentiferno, gmaxsandblast | Fire, Ground | A rivales: `addVolatile("partiallytrapped", source, G-Max move)` → atrapado y daño residual `baseMaxhp / 8` (o /6 con Binding Band) durante 4-5 turnos (`random(5,7)` = 5 o 6 en `durationCallback`); a diferencia de las trampas parciales normales, el daño y el trap **siguen** aunque el usuario salga/debilité (porque `sourceEffect.id` es gmax…). | media (requiere partiallytrapped) |
| gmaxgravitas | Psychic | `self.pseudoWeather = "gravity"` (pone Gravedad 5 turnos; pseudo-clima). | media (requiere Gravedad) |
| gmaxresonance | Ice | `self.sideCondition = "auroraveil"` (Aurora Veil en el lado del usuario, 5 turnos; requiere pantallas y nieve/granizo? Aurora Veil por movimiento no requiere clima; por Max tampoco). | media (requiere pantallas) |
| gmaxcuddle | Normal | A rivales: `addVolatile("attract")` (enamoramiento; en individuales falla si mismo género o inmunidad; Showdown `attract` condition). | media (requiere Attract) |
| gmaxgoldrush, gmaxsmite | Normal, Fairy | A rivales: `addVolatile("confusion")` (confusión ya implementada; duración `random(2,6)`? Showdown `confusion` = random(2,6) turnos → en el motor `confusionTime`; usar la misma regla que Confuse Ray). | simple (si se llama a la confusión existente) |
| gmaxfoamburst | Water | A rivales: `boost({spe: -2})`. | simple |
| gmaxtartness | Grass | A rivales: `boost({evasion: -1})`. | simple |
| gmaxsweetness | Grass | Cura el estado de **todos** los Pokémon del lado del usuario (`for ally of source.side.pokemon: ally.cureStatus()`; también los debilitados/no activos). | simple |
| gmaxcuddle/gmaxsmite/gmaxgoldrush… ya cubiertos | | | |

**Prioridad de implementación G-Max:** (1) efectos de stat/estado/curar/side-conditions simples (`malodor`, `voltcrash`, `befuddle`, `stunshock`, `chistrike`, `finale`, `foamburst`, `tartness`, `sweetness`, `stonesurge`, `steelsurge`, `wildfire`, `vinelash`, `cannonade`, `volcalith`, `windrage`, `oneblow`, `rapidflow`, `drumsolo`, `fireball`, `hydrosnipe`); (2) `depletion`, `terror`, `meltdown`, `replenish`, `snooze`; (3) los que dependen de sistemas aún fuera (`resonance` → pantallas, `gravitas` → Gravedad, `centiferno`/`sandblast` → `partiallytrapped`, `cuddle` → Attract). Si un G-Max no está implementado, el movimiento sigue haciendo el daño correcto (Max move normal/G-Max con BP y tipo correctos) y se omite su efecto con nota en README/tests.

### 4.6 Max Guard y Protect frente a Max/Z

- **Max Guard** (`moves.js:11176-11249`): `isMax:true`, Status, Normal, `priority:4`, `target:self`, `flags:{}`, `volatileStatus:"maxguard"`, `stallingMove:true`; `onPrepareHit`: `!!queue.willAct() && runEvent("StallMove", pokemon)` (mismo `stall` que Protect/Detect/Endure de M1l-a: primer uso 100 % sin tirada, consecutivos `Random(3)<1`, luego `Random(9)<1`, … contador ×3 hasta 729; un turno sin usar protecciones lo reinicia); `onHit`: añade `stall`; el volátil `maxguard` dura 1 (`-singleturn target Max Guard`).
  - `onTryHitPriority: 3`: lista blanca de movimientos que **ignoran** Max Guard: `acupressure, afteryou, allyswitch, aromatherapy, aromaticmist, coaching, confide, copycat, curse, decorate, doomdesire, feint, futuresight, gmaxoneblow, gmaxrapidflow, healbell, holdhands, howl, junglehealing, lifedew, meanlook, perishsong, playnice, powertrick, roar, roleplay, tearfullook`. Para el resto (incluidos todos los Z y Max moves y Max Guard rival): emite `-activate target move: Max Guard`, corta `lockedmove` del atacante si `duration === 2`, y devuelve `NOT_FAIL` (el movimiento queda bloqueado, **0 daño**, sin `-zbroken`, sin efectos). No llama a `checkMoveBypassesProtect`.
  - Verificado [G] D4b: ambos Snorlax Dynamax; p1 usa Splash→Max Guard (+4) y p2 Strength→Max Strike: `-activate ... move: Max Guard`, p1 534/534 sin daño.
  - Max Guard se usa a través de cualquier movimiento de estado base (Splash, Protect, Swords Dance…), cuesta 1 PP del movimiento base, y **no se puede usar** si el Pokémon tiene `assaultvest` o `taunt` (`maxMoveDisabled`); el request marca `maxguard(x)`. Verificado [G] D10b (Assault Vest: `maxguard(x)`, elegirlo da `Snorlax's Max Guard is disabled`), D10c (Taunt: igual). Con Choice Band sí se puede (el lock se ignora en Dynamax, D10a).
  - Un movimiento de estado base **siempre** se convierte en Max Guard mientras el usuario está Dynamaxed (no hay “Max Sword Dance”).
- **Protect/Detect/Baneful Bunker/Spiky Shield/King's Shield/Obstruct/Burning Bulwark/Silk Trap** contra Max/Z (ver también M1l §2.2): `checkMoveBypassesProtect(move, source, target, blockStatus)`:
  - Si el movimiento es dañino `isZOrMaxPowered` (flags `{}` → sin `flags.protect`): el escudo no bloquea; `checkMoveBypassesProtect` marca `bypassProtect = true`; en `modifyDamage` el daño final se multiplica por **0.25** (después de todos los modificadores, antes de `trunc` a 16 bits) y se emite `-zbroken target`; los efectos Max/Z (bajar stats, clima, etc.) se aplican. Verificado [G] D4a: Max Strike (102 sin Protect) contra Protect → `-zbroken`, 25 de daño (267→242) y `-unboost ... spe|1`; IMM2: Max Flare a través de Protect pone sol.
  - Si el movimiento es Z de estado: `category === "Status"`, `flags.protect` del base; Protect/Detect/Baneful/Spiky (`blockStatus=true`) lo bloquean si el base tiene `flags.protect` (el Z-Power ya ocurrió: Z-Parting Shot contra Protect deja `healreplacement` activo pero no baja stats ni cambia, Z7); si el base no tiene `flags.protect` (Z-Splash, Z-Swords Dance, Z-Haze, Z-Tailwind…), pasa sin problema. King's Shield/Obstruct/Burning Bulwark/Silk Trap no bloquean movimientos de estado en general (`blockStatus=false`).
  - **Max Guard** nunca reduce al 25 %: bloquea del todo salvo lista blanca (y `gmaxoneblow`/`gmaxrapidflow` pasan enteros).

### 4.7 Interacciones de Dynamax

**Al activarse (`conditions.js:748-768`):**

- `volatiles.dynamax = { turns: 0 }`; elimina `minimize`, `substitute` (`-end ... Substitute`) y `torment` (`-end ... Torment [silent]`); Cramorant Gulping/Gorging → forma base (no modelado); log `-start|pokemon|Dynamax|` + `"Gmax"` si `pokemon.gigantamax` (verificado [G] D3a/D6: `-start|p1a: Charizard|Dynamax|Gmax`; [G] D6: `-end|... Substitute`, `-end|... Torment|[silent]`, y `-start ... Dynamax`; Minimize (evasión +2) **no** se elimina: el código solo quita `minimize`? Nota: `pokemon.removeVolatile("minimize")` elimina el volátil `minimize`, no las etapas de evasión ya subidas; en D6 Mew usó Minimize (`-boost evasion|2`) y al Dynamax no hubo `-end Minimize` en el log porque Minimize en Showdown 0.11.11 es solo `boosts` + volatile? En D6 el volátil `minimize` sí estaba (`vol=[substitute,minimize,torment]`) y tras Dynamax el log no muestra `-end ... Minimize` (removeVolatile silencioso); las etapas `evasion:2` **se conservan** (`boosts={"evasion":2}` tras Dynamax). Documentar: se borra el volátil `minimize` (sin mensaje) pero no las etapas de evasión).
- **PS (ratio):** si `baseSpecies.name === "Shedinja"` → **no** cambia PS (verificado [G] D13: Shedinja Dynamax 1/1; al terminar tampoco). En otro caso `ratio = 1.5 + dynamaxLevel * 0.05` (`dynamaxLevel` 0..10, default **10** → `ratio = 2.0`); `maxhp = floor(maxhp * ratio)`; `hp = floor(hp * ratio)`; log `-heal ... [silent]`. Para nivel 10: **PS máximos ×2 y PS actuales ×2** (no “+PS máximos”: si estaba a 192/235 pasa a 384/470; [G] D2). En Cell Zero se fija `dynamaxLevel = 10` (×2.0) salvo que se quiera paridad con sets de Showdown con otro nivel; el campo existe para el oráculo.

**Duración y fin (`conditions.js:786-796`, `battle.js:1336-1351`):**

- `onResidualPriority: -100`: `effectState.turns++`. Ocurre en el residual **después** del resto de residuales (clima, restos, estado, G-Max, etc.), de modo que los residuos del 3.er turno usan el PS máximo duplicado (p. ej. Restos curan `maxPS_doblado/16`).
- En `endTurn()` (justo después del residual, antes de la limpieza de turno): recoge los activos con `volatiles["dynamax"]?.turns === 3`, los ordena por velocidad si hay >1 y los elimina (`removeVolatile("dynamax")`). Por tanto el Dynamax dura **3 turnos completos** (el de activación + 2 siguientes) y expira al final del 3.er turno, después de sus residuales: [G] D1 (activado T2, Max Strike T2/T3/T4 con `dynamax:1,2,3`; en `GMAX_TICKS`: activado T1, Max Guard T2/T3, `-end ... Dynamax` al final de T3).
- `onEnd`: `-end|pokemon|Dynamax`; si Shedinja → nada más; si no: `hp = getUndynamaxedHP()` = `ceil(hp * baseMaxhp / maxhp)` (con `baseMaxhp` y `maxhp` actuales) y `maxhp = baseMaxhp`; `-heal ... [silent]`. En enteros: `hp = (hp * baseMaxhp + maxhp - 1) / maxhp`. Verificado [G] D2/D2fix: 235→192 (Tackle 43) → Dynamax 384/470 → Tackle 43 → 341/470 → T3/T4 Max Guard sin daño → al expirar `-heal 171/235` (`ceil(341*235/470)=ceil(170.5)=171`).
- **Cambio voluntario:** `onBeforeSwitchOutPriority: -1` → `removeVolatile("dynamax")` antes de salir (`conditions.js:772-775`): restaura PS/maxPS y termina el Dynamax anticipadamente; `dynamaxUsed` sigue true; el Pokémon que entra no hereda nada. Verificado [G] D7: T1 Dynamax + Max Strike, Tackle rival deja 427/470; T2 cambio a Pikachu → `-end ... Dynamax`, `-heal 214/235` (`ceil(427/2)=214` → `ceil(427*235/470)=ceil(213.5)=214`), y ya no se puede volver a Dynamax (`You can only Dynamax once per battle`).
- **Cambio forzado (Roar, Whirlwind, Dragon Tail, Circle Throw):** `onDragOutPriority: 2` devuelve `null` y emite `-block|pokemon|Dynamax`; el Dynamaxed **no** puede ser arrastrado. Verificado [G] D8: Mew Roar → `-block|p1a: Snorlax|Dynamax`, Snorlax sigue en campo.
- **Debilitarse:** si un Dynamaxed cae a 0 PS, el volátil se limpia al salir de campo (`clearVolatile`); `onEnd` deja `hp=0`, `maxhp=baseMaxhp`; el reemplazo entra normal; `dynamaxUsed[side]` permanece true. No hay curación al morir.
- **Al cambiar de turno/reemplazo:** el reemplazo entra con `dynamaxed=false`; el cupo es del bando.

**Inmunidades y estados mientras está Dynamaxed:**

- **Flinch:** `onTryAddVolatile(status)` devuelve `null` si `status.id === "flinch"` (`conditions.js:769-771`): no se puede hacer flinch a un Dynamaxed (Fake Out/Air Slash hacen daño pero no flinch). Verificado [G] D5a.
- **Peso:** Low Kick, Grass Knot, Heavy Slam y Heat Crash tienen `onTryHit`: si `target.volatiles["dynamax"]` → `-fail ... [from] Dynamax` / `-fail ... Dynamax` y no hacen nada (no es que el peso sea 0: el movimiento falla). Verificado [G] D5b: Low Kick (`-fail|Mew|Dynamax`), Grass Knot (`-fail|Mew|move: Grass Knot|[from] Dynamax`), Heavy Slam (`-fail|Mew|Dynamax`). El peso del Dynamaxed no cambia (`weighthg` intacto): Heavy Slam/Low Kick **del** Dynamaxed contra un no-Dynamax funcionan normal. **OHKO:** Fissure/Sheer Cold/etc. contra objetivo Dynamaxed → `-immune ... [ohko]` (no hay tirada de OHKO; `hitStepAccuracy` L597-603). Verificado D5b T5 (no llegó a ejecutarse por KO previo; código claro).
- **Destiny Bond:** si el atacante que debilita al usuario de Destiny Bond está Dynamaxed, Destiny Bond no se activa (`moves.js:3557`: hint “Dynamaxed Pokémon are immune to Destiny Bond”). **Innards Out** usa `getUndynamaxedHP(damage)` para el daño devuelto.
- **Estados primarios y confusión:** se pueden aplicar normalmente (quemadura, veneno, parálisis, sueño, congelación, confusión); no se curan al Dynamax ni al terminar. Estar dormido **no** cancela el Dynamax ni impide declararlo: el Dynamax se activa, el turno se pierde y el contador avanza (verificado [G] X6). Un sueño/congelación a mitad de Dynamax sigue su curso y el Dynamax expira por turnos igualmente.
- **Torment:** no se puede aplicar a un Dynamaxed (`torment.onStart`: si `pokemon.volatiles["dynamax"]` borra el volátil y devuelve false) y si ya lo tenía se elimina al activar Dynamax (D6: `-end ... Torment [silent]`).
- **Encore:** falla si el objetivo está Dynamaxed (`moves.js:4800`) y, mientras el usuario está Dynamaxed, el `OverrideAction` de Encore **no se ejecuta** (en `runMove` solo corre `if (baseMove.id !== "struggle" && !zMove && !maxMove && !externalMove)`); el volátil Encore persiste y sus “movimientos deshabilitados” no impiden elegir Max moves (verificado [G] ENC1: Snorlax Encored a Strength, T3 elige `move 2 dynamax` (Brick Break) → Max Knuckle, no Max Strike; la request de maxMoves ofrece todos). 
- **Disable:** falla si el último movimiento del objetivo fue Z/Max/Struggle (`moves.js:3720`), y el `onBeforeMove` de Disable solo bloquea si `move.id === effectState.move` y no es Z-powered; como el movimiento activo de un Max/Z tiene id distinto (`maxstrike`, `shatteredpsyche`), **Disable no bloquea Max/Z moves**; el flag deshabilitado del movimiento base no impide elegir `move N dynamax`/`zmove` por índice. Verificado [G] Z11fix.
- **Skill Swap / Entrainment:** fallan si el usuario o el objetivo están Dynamaxed (`battle.js:1084`, `moves.js:4926`). **Instruct:** falla si el objetivo está Dynamaxed (`moves.js:9679`). **G-Max Depletion** sí usa `lastMove`.
- **`lockedmove` (Outrage/Thrash/Petal Dance):** `onLockMove` devuelve `undefined` si el usuario está Dynamaxed (`conditions.js:300-303`): el bloqueo multi-turno se ignora mientras está Dynamaxed (puede elegir cualquier movimiento base/Max Guard).
- **Grounded/trampas:** Dynamax **no** cambia tipos ni `isGrounded` ni el peso; las trampas ya puestas siguen su curso; no se re-aplican al activar; puede cambiarse voluntariamente (termina Dynamax) y las trampas de entrada del que entra se aplican normales.
- **Habilidades/objetos mientras está Dynamaxed:**
  - **Choice Band/Specs/Scarf:** el boost de stat (`onModifyAtk/SpA/Spe` ×1.5) **no se aplica** mientras `volatiles["dynamax"]` (verificado [G] D5: Choice Band Snorlax Max Strike hace 102 igual que sin objeto, frente a Strength normal 94 con Choice Band vs 63 sin objeto; [G] D10a/D10b). El bloqueo de movimiento (`choicelock`) **se ignora** durante Dynamax (`onBeforeMove` y `onDisableMove` retornan si `dynamax`): se puede elegir cualquier movimiento, incluido estado→Max Guard (verificado [G] D10a T2: Choice Band Snorlax usa Splash→Max Guard). El volátil `choicelock` de Showdown no se conserva (se añade con `activeMove.id` = Max move y `onDisableMove` lo borra al no existir esa ranura); al terminar Dynamax no hay bloqueo y el **primer movimiento normal** usado vuelve a fijar el lock (verificado probe8: T4 Splash → T5 request `strength(x)`, `splash`, `tackle(x)`).
  - **Assault Vest:** el boost SpD ×1.5 **sigue** aplicándose (no tiene chequeo de dynamax); los movimientos de estado siguen prohibidos y **Max Guard queda deshabilitado** (`maxMoveDisabled`: estado + assaultvest; request `maxguard(x)`, elegirlo falla; verificado [G] D10b).
  - **Taunt:** el volátil persiste; los movimientos de estado base se siguen pudiendo elegir? `maxMoveDisabled` marca `maxguard(x)` y `Taunt` deshabilita los movimientos de estado; en la práctica **Max Guard no se puede usar** (verificado [G] D10c). Los Max dañinos sí.
  - **Life Orb / Expert Belt / Restos / bayas / etc.:** sin cambios (Life Orb boostea y da retroceso por daño de Max; Restos cura sobre `baseMaxhp` (sin el x2 de Dynamax; revisión M1k); bayas al 50 % del maxPS doblado, etc.). Sheer Force no boostea Max (sin secundarios) pero sí el movimiento base normal.
  - **Gorilla Tactics** (Darmanitan-Galar): `onModifyAtk` no da ×1.5 si `dynamax`; no bloquea movimientos si `dynamax` (`onDisableMove` retorna, `onBeforeMove` ignora `isZOrMaxPowered`); tras salir del Dynamax el lock de habilidad se mantiene? `abilityState.choiceLock` se fija en `onModifyMove` solo si no es Z/Max y no está dynamaxed; si se usó un movimiento antes de Dynamax, el lock previo se ignora mientras Dynamax y vuelve al terminar (según código). **Liquid Voice** no convierte sonido mientras Dynamaxed. **Innards Out** usa `getUndynamaxedHP`.
  - **Behemoth Bash / Behemoth Blade / Dynamax Cannon:** `dynamax.onSourceModifyDamage` ×2 si el **objetivo** está Dynamaxed (`conditions.js:776-780`): estos movimientos hacen doble daño a un Dynamaxed.
  - **Habilidades de tipo -ate:** pueden modificar el tipo del movimiento base antes de elegir Max Move (§4.4 punto 5).
- **Daño y precisión:** Max moves `accuracy:true` (sin tirada, ignoran evasión/precisión); la inmunidad de tipo se comprueba antes; el crítico y la tirada de daño normales; STAB del tipo del Max move; efectividad normal vs tipos del objetivo; `bypassProtect` ×0.25 si Protect-like (no Max Guard); `move.isMax` sin `volatiles["dynamax"]` en el atacante → BP 0 (`battle-actions.js:1406-1408`; no ocurre orgánicamente).

### 4.8 Datos faltantes para Dynamax

- `species.json` **no** exporta `canGigantamax` (41 especies; string con el nombre del G-Max move en Showdown), `cannotDynamax` (6), `battleOnly` (las 34 formas `*gmax` están en `species.json` sin marca y con `weighthg:0`; hay que exportar `battleOnly` para excluirlas de equipos/validación o filtrarlas), ni `isMega`/`isPrimal`/`requiredItem`/`requiredMove`/`changesFrom` (necesarios para Mega y para `getDynamaxRequest`).
- `moves.json` **no** exporta `maxMove` (0 de 951; son 594 movimientos dañinos no-Z no-Max con `maxMove.basePower`; el resto de Max moves se construyen por tabla `MAX_MOVES`); `maxguard` ya trae `volatileStatus:"maxguard"`, `priority:4`, `isMax:true`, `flags:{}`; los 52 `isMax` están (19 `max*` + 33 `gmax*`), pero `build_data` no exporta sus callbacks `self.onHit`/`onHit` (van a tablas C++ por id/tipo, §6.5). `maxMove` no está en `CcData`/`MoveData`.
- `items.json`: no exporta `isChoice`/`isBerry` (no crítico para Dynamax; `choiceband/choicespecs/choicescarf` se detectan por id como ya hace el motor; `assaultvest` ya está); `itemUser` está pero `CcData` no lo carga.
- `gigantamaxFactor` y `dynamaxLevel` son por Pokémon del set, no por especie: van en `BattlePokemon`.
- No se requiere objeto tipo Dynamax Band.

---

## 5. Reglas Cell Zero: combinaciones de gimmicks

### 5.1 Matriz de compatibilidad en el mismo Pokémon

| | Mega / Ultra | Dynamax | Tera | Z-move |
|---|---|---|---|---|
| **Mega / Ultra** | — | No (regla Cell Zero + `species.isMega`/`canMegaEvo` de Showdown) | No (Showdown: piedra Mega ⇒ `canTerastallize:null`; Ultra ⇒ `item.zMove`) | No (piedra/cristal comparten objeto; Rayquaza con Z no puede Mega) |
| **Dynamax** | No | — | **No** (decisión Cell Zero; ver §5.2) | No (cristal Z ⇒ `getDynamaxRequest` sin `canDynamax`) |
| **Tera** | No | No | — | No (cristal Z ⇒ `canTerastallize:null`) |
| **Z-move** | No | No | No | — |

Y a nivel de **bando y batalla** (individuales):

- `megaUsed[side]` (Mega o Ultra) y `dynamaxUsed[side]` son excluyentes: si se declara/usa una, la otra queda bloqueada para ese bando el resto del combate (regla del §6.4 del diseño). Primal Reversion no toca ninguno de los dos.
- `teraUsed[side]` y `zMoveUsed[side]` son independientes entre sí y de Mega/Dynamax, pero solo pueden usarse en un Pokémon que no esté Mega/Ultra/Dynamaxed y que no lleve cristal Z (Tera) o que lleve el cristal Z válido (Z).
- Resultado: en un mismo combate un equipo puede usar **1 Mega (o 1 Dynamax) + 1 Tera + 1 Z** en Pokémon distintos; en individuales, el activo usa como máximo una gimmick por turno.

### 5.2 Justificación de “Dynamax y Tera no coexisten en el mismo Pokémon”

- Showdown no ofrece oráculo de Dynamax+Tera: `gen9` no tiene Dynamax (`gen !== 8`) y `gen8` no tiene Tera (`canTerastallize` exige `dex.gen === 9`). Cualquier regla de coexistencia sería invención nuestra y obligaría a definir STAB Tera sobre Max Moves, BP 60 Tera sobre Max, interacción de PS dobles con Tera, G-Max vs Tera tipo, y un mod de Showdown para paridad.
- El diseño dice “Tera y Z se pueden usar además de la Mega o el Dinamax elegido” y “1 Mega o 1 Dinamax + 1 Tera + 1 Z” por combate, no exige combinarlos en el mismo Pokémon. La lectura por equipo (tres Pokémon distintos) cumple el diseño y mantiene paridad exacta con Showdown para todos los casos soportados.
- **Alternativa rechazada (documentada):** permitir Tera+Dynamax en el mismo Pokémon (y/o Tera+Z, Mega+Tera) requeriría: (a) no aplicar `item.zMove || canMegaEvo` en `CanTerastallize`; (b) definir que Tera se ejecuta después de Dynamax (orden 106 > 105) o antes de Mega; (c) STAB Tera en `CalcDamage` sobre el Max Move (mismas reglas §2.5, tipo del Max move); (d) Tera Blast no aplica (Max no usa Tera Blast, usa Max Strike/Max Guard); (e) Tera desbloquea G-Max? no (G-Max depende de especie/factor G, no de tipo); (f) pruebas de paridad imposibles contra el Showdown público. Si el usuario prefiere esta opción, es un cambio localizado en `CanTerastallize`/`CanDynamax` y en el orden de `Step` (permitir ambas flags y orden 105→106), más un mod de Showdown para el banco de pruebas.

### 5.3 Formatos y paridad

- **Mega/Tera/Z:** oráculo `gen9nationaldexag` (o `gen9customgame` para sets con movimientos/habilidades no legales). En ambos `canMegaEvo` funciona con megas Past y Future (probado Dragonite@Dragoninite y Beedrill@Beedrillite; `gen9nationaldexag` tiene `NatDex Mod` con `+tag:past`/`+tag:future`). Tera requiere `mod gen9`; Z funciona en `gen9` y también en `gen8customgame`.
- **Dynamax:** oráculo `gen8customgame` (`mod gen8`, sin `Dynamax Clause`); allí Mega y Z también están disponibles y Tera no. `gen8ou` tiene `Dynamax Clause` (no sirve para Dynamax).
- **Cell Zero:** no existe un formato Showdown oficial con las cuatro gimmicks a la vez; la paridad se hace por bloques (Mega/Tera/Z en gen9; Dynamax en gen8) + pruebas propias de las reglas de exclusión Cell Zero (que no necesitan oráculo).

---

## 6. Diseño de API para CellZeroCore

Objetivo: encajar en el modelo actual `ChooseMove(side, moveIndex)` / `ChooseSwitch(side, teamIndex)` → `Step()`, en individuales (los arrays por bando se dejan preparados para dobles con un parámetro `slot = 0` en las consultas; en M1k solo se implementa `slot = 0`).

### 6.1 Campos nuevos en `BattlePokemon` (`CcBattle.h`)

```cpp
// --- M1k: formas especiales (Mega/Ultra/Primal/Tera) y Dynamax ---
std::string baseSpeciesId;      // especie del set al iniciar (para Mega/Rayquaza/Tera por defecto); InitBattlePokemon: si vacio = speciesId
std::string megaFormId;         // forma Mega/Ultra calculada al iniciar ("" si no puede); cachea canMegaEvo/canUltraBurst de Showdown
std::string teraType;           // tipo Tera configurado (id minuscula, "stellar" incluido); vacio => primer tipo de baseSpeciesId (como Showdown)
std::string teraTypeActive;     // tipo Tera activo cuando terastallized == true ("fire", ..., "stellar")
bool terastallized = false;     // Showdown pokemon.terastallized
bool megad = false;             // ya Mega-Evolucionado o Ultra Burst (Mega/Ultra/Primal)
bool primal = false;            // ya en forma Primigenia (Red/Blue Orb)
bool gigantamaxFactor = false;  // "factor G" (set.gigantamax); habilita G-Max si SpeciesData.canGigantamax != ""
bool dynamaxed = false;         // Showdown volatiles["dynamax"]
int dynamaxTurns = 0;           // 0..3; se incrementa 1 por residual (prioridad -100); expira al llegar a 3 al final del turno
int dynamaxLevel = 10;          // 0..10 (default 10 => ratio 2.0); solo para paridad con sets de Showdown
int baseMaxHp = 0;              // PS maximos SIN Dynamax (InitBattlePokemon = stats[StatHp]); stats[StatHp] es el maxPS efectivo
std::array<bool, 19> stellarBoosted{}; // tipos de movimiento ya potenciados con Tera Stellar (18 tipos + "stellar"=18)
// Volatiles adicionales necesarios (si no los aporta ya M1l):
int gmaxChiStrikeLayers = 0;    // 0 = sin volatil; 1..3 capas (G-Max Chi Strike)
```

Aclaraciones:

- `stats[StatHp]` sigue siendo el **máximo efectivo** (el motor lo usa en todo): al iniciar Dynamax se guarda `baseMaxHp` (si es 0) y se hace `stats[StatHp] = floor(baseMaxHp * ratio)`, `hp = floor(hp * ratio)`; al terminar `hp = ceil(hp * baseMaxHp / stats[StatHp])`, `stats[StatHp] = baseMaxHp`. En Mega/Primal/Ultra/Terapagos-Stellar con cambio de PS base (solo Terapagos-Terastal→Stellar; las Megas/Primas conservan PS base): `nuevoMax = CalcBattleStat(nuevoHPBase)`; `hp = hp > 0 ? max(1, nuevoMax - (stats[StatHp] - hp)) : 0`; `stats[StatHp] = nuevoMax` (fórmula `updateMaxHp` de Showdown; `baseMaxHp = nuevoMax` si no está dynamaxed).
- `megaFormId`: calculado en `InitBattlePokemon`/`Start` con la fórmula de §1.2 usando `baseSpeciesId`, `itemId` y `moveIds` originales (Rayquaza); para Ultra Burst: `necrozmaduskmane`/`necrozmadawnwings` + `ultranecroziumz` → `necrozmaultra`. Así `CanMegaEvolve` no depende de que el objeto cambie después (misma semántica “cacheada” de Showdown). Si `megaFormId` está vacío no hay Mega/Ultra. Tras `RunMegaEvolve` se pone `megad = true` y `megaFormId` puede conservarse para historial pero `CanMegaEvolve` exige `!megad`.
- `teraType`: si está vacío, `InitBattlePokemon` lo inicializa al primer tipo de `SpeciesData(baseSpeciesId).types` (como Showdown `types[0]`). `SetTeraChoice(side, type)` puede elegir otro tipo distinto en el momento de usar Tera (Cell Zero); si se pasa `""`, se usa `p.teraType`.
- `stellarBoosted`: índice por tipo: usar `StatIndexFromName`-like helper `TypeIndex(typeId)` (18 tipos en orden alfabético o el orden que fije `types.json` + `"stellar"` = 18). Alternativa: `std::set<std::string> stellarBoostedTypes` (más simple y serializable; 0..19 elementos; recomiendo `std::array<bool,19>` por determinismo y serialización compacta).
- Volátiles que M1k necesita y que M1l ya define (usar esos nombres/campos): `protectKind`/`stallCounter`/`stallTurns` (Protect/Max Guard), `substitute`, `taunt`, `encore`, `disable`, `torment`, `focusenergy` (Z `crit2`), `followme` (Z `redirect`), `partiallytrapped`, `trapped`, `yawn`, `choicelock`/`choiceLockSlot` (ya existe `choiceLockSlot`; para Dynamax se ignora y se limpia al expirar/terminar), `mustrecharge` (si se implementa Giga Impact base; el Z específico no lo aplica), `lastMoveId`/`lastMoveWasZOrMax` (para G-Max Depletion/Disable/Encore; ver M1l), `lastItem` (bayas para G-Max Replenish). El motor actual no tiene `lastItem`, `lastMove` ni volátiles de M1l; si M1l no está aún, M1k puede posponer los G-Max que dependen de ellos (§4.5).

### 6.2 Estado nuevo en `Battle` y `Choice`

```cpp
// Estado por bando (individuales de momento; ampliar a [2][slots] en dobles):
bool megaUsed[2] = {false, false};      // Mega o Ultra Burst usado
bool dynamaxUsed[2] = {false, false};   // Dynamax usado
bool teraUsed[2] = {false, false};      // Tera usada
bool zMoveUsed[2] = {false, false};     // Z-move usado
// Eleccion de gimmick declarada para el proximo Step (se consume en Step; se limpia tras Step o al elegir cambio):
struct GimmickChoice {
    bool mega = false;
    bool zmove = false;
    bool tera = false;
    std::string teraType; // "" => usar BattlePokemon.teraType
    bool dynamax = false;
};
GimmickChoice pendingGimmick[2];
// SideConds ampliado:
struct SideConds {
    int stealthrock = 0, spikes = 0, toxicspikes = 0, stickyweb = 0;
    int gmaxwildfire = 0, gmaxvinelash = 0, gmaxcannonade = 0, gmaxvolcalith = 0; // turnos restantes (0..4)
    bool gmaxsteelsurge = false;
    bool healreplacement = false; // slot condition (individuales; 1 ranura por bando)
    std::vector<std::string> order;
};
```

`Choice` privado de `Battle` se amplía (o se guarda junto a `pendingGimmick`):

```cpp
struct Choice {
    ChoiceKind kind = ChoiceKind::None;
    int index = -1;
    // copia de pendingGimmick en el momento de ChooseMove (para validar en BothChosen/Step):
    bool mega = false, zmove = false, tera = false, dynamax = false;
    std::string teraType;
};
```

Reglas de estado:

- `SetXChoice` escribe en `pendingGimmick[side]` y pone a `false` las otras banderas (son mutuamente excluyentes en la práctica; ver §5). `ChooseMove(side, moveIndex)` copia `pendingGimmick[side]` a `chosen[side]` (sobrescribiendo banderas previas de la elección anterior) y fija `kind=Move, index`; `ChooseSwitch(side, teamIndex)` limpia las banderas de gimmick y fija `kind=Switch, index` (no se puede Mega/Tera/Dynamax al cambiar). `Step()` limpia `pendingGimmick[0..1]` y `chosen[0..1]` al consumirlos (como ya hace con `chosen`).
- Si el jugador llama a `ChooseMove` antes que a `SetXChoice`, funciona igual: `Step` lee `chosen[side]` (que debe reflejar `pendingGimmick`); implementación sencilla: `SetXChoice` modifica `pendingGimmick` y, si `chosen[side].kind == Move`, actualiza también `chosen[side]`; `ChooseMove` copia `pendingGimmick`.
- `CanMegaEvolve(side, slot=0)`:
  `!megaUsed[side] && !dynamaxUsed[side] && !p.fainted && !p.megad && !p.primal && !p.dynamaxed && !p.megaFormId.empty()` (el último ya exige que el Pokémon no sea Mega/Primal/Ultra y que el objeto/piedra/movimiento sean válidos; `megaFormId` se conserva tras Mega/Ultra y `megad=true` impide reutilizarlo).
- `CanUltraBurst(side, slot=0)`: `megaFormId == "necrozmaultra"` y mismas condiciones.
- `CanTerastallize(side, slot=0)`:
  `!teraUsed[side] && !p.terastallized && !p.dynamaxed && !p.megad && !p.primal && !MegaFormIdNoUsado(p)` — cuidado: Showdown bloquea Tera si `canMegaEvo` (aunque el bando ya haya usado Mega). Usar `p.megaFormId` **no vacío aunque `megad` sea false** y `item.zMove` (`HasZMoveItem(p)`) ⇒ false; además `!dynamaxUsed` no importa para Tera (un bando que usó Dynamax sí puede Tera con otro Pokémon). En Cell Zero, `!pendingGimmick[side].dynamax` (no se puede declarar Tera y Dynamax el mismo turno; como `SetXChoice` limpia las otras banderas, esto ya se cumple) y `!p.teraType.empty()` (o tipo propuesto válido).
  Nota: `MegaFormIdNoUsado` debe ser el `megaFormId` cacheado al inicio; si el Pokémon ya Mega-Evolucionó (`megad=true`) también false por `megad`.
- `CanDynamax(side, slot=0)`:
  `!dynamaxUsed[side] && !megaUsed[side] && !p.dynamaxed && !p.terastallized && !p.megad && !p.primal && p.megaFormId.empty() && !itemEsCristalZ(p) && !SpeciesData(p.speciesId).cannotDynamax && tiene al menos un Max move utilizable (GetMaxMove válido para alguna ranura)`.
  `GetDynamaxRequest` de Showdown también bloquea si `canMegaEvo` (mientras el bando no haya usado Mega, `megaFormId` no vacío) y si `species.forme === "Ultra"`. En Cell Zero añadimos `!megaUsed[side]` (exclusión Mega ↔ Dynamax por bando): un bando que ya usó Mega no puede Dynamax aunque el Pokémon activo no sea Mega; un bando que ya usó Tera con otro Pokémon **sí** puede Dynamax (la exclusividad Tera/Dynamax es por Pokémon, no por bando); solo bloqueamos `p.terastallized` (ese Pokémon ya es Tera) y `pendingGimmick[side].tera` si se declarara Tera este turno (los setters ya hacen las banderas mutuamente excluyentes).
- `CanGigantamax(side, slot=0)`: `Get(side).gigantamaxFactor && !SpeciesData(Get(side).speciesId).canGigantamax.empty()`.
- `CanZMove(side, moveIndex, slot=0)` / `GetZMove(side, moveIndex, slot=0)`: según §3.2; `!zMoveUsed[side]`, `!(p.transformed && (SpeciesData actual isMega/isPrimal/forme=="Ultra"))`, `HasZMoveItem && itemUser contiene SpeciesData(p.speciesId)` — **ojo**: `itemUser` de Showdown son nombres de especie (`"Raichu-Alola"`, `"Necrozma-Ultra"`, `"Lycanroc-Dusk"`); normalizar a ids en `build_data` y comparar contra `p.speciesId` (nuestro `speciesId` es el id de Showdown, p. ej. `raichualola`, `necrozmaultra`). `moveIndex` válido, `p.pp[moveIndex] > 0`, y zMove calculado:
  - si `item.zMoveFrom` no vacío: `base.nameEn == item.zMoveFrom` (comparar nombres EN; o exportar `zMoveFromId` normalizado en items.json) → Z específico (`item.zMoveName` → id `ToId(zMoveName)`); si no, inválido.
  - si genérico (`item.zMove` booleano true): `base.type == lower(item.zMoveType)`; si `base.category == "Status"` → válido si el movimiento base tiene `zMove` (boost o effect), tipo `isStatus` (el movimiento activo es el base con `isZ`), display `"Z-" + base.nameEn`; si dañino → válido si `zMoveBasePower > 0`, Z move id = `ZGenericMoveId(base.type)` (tabla fija), BP = `base.zMoveBasePower`, categoría = base.category, target normal.
  - `mustStruggle`: si **todas** las ranuras con movimiento están “deshabilitadas” (definir helper `IsMoveSlotDisabled(p, i)` que tenga en cuenta Disable/Encore/Taunt/Choice/AV/prohibiciones; si M1l aún no está, al menos Taunt/AV/Choice) → `CanZMove` false. Para simplificar en el primer corte: si no hay ninguna ranura habilitada según `IsValidMoveChoiceBase` (sin gimmicks), no se ofrece Z.
- `GetZMove` devuelve una estructura:
```cpp
struct ZMoveInfo {
    bool valid = false;
    bool isSpecific = false;   // true: se usa el Z-move específico tal cual
    bool isStatus = false;     // true: copia del base + runZPower (Z-<base>)
    std::string moveId;        // id del movimiento activo (Z-move id, o base id si isStatus)
    std::string displayName;   // "Shattered Psyche", "Z-Splash", "Pulverizing Pancake"...
    int basePower = 0;         // zMoveBasePower para genéricos dañinos
    std::string type;          // tipo del Z activo (minúsculas)
    std::string category;      // "Physical"/"Special"/"Status"
    int actionPriority = 0;    // prioridad para la cola: 0 dañinos/específicos; base.priority si isStatus genérico
};
```
- `GetMaxMove(side, moveIndex, slot=0)`:
```cpp
struct MaxMoveInfo {
    bool valid = false;
    bool isGmax = false;
    bool isMaxGuard = false;
    std::string moveId;        // "maxstrike", "gmaxwildfire", "maxguard"
    std::string baseMoveId;    // movimiento base elegido
    int basePower = 0;         // maxMovePower del base (o 160 en gmaxdrumsolo/fireball/hydrosnipe; 0 en Max Guard)
    std::string type;          // tipo del Max/G-Max/Max Guard ("normal" para Max Guard)
    std::string category;      // categoría del base ("Physical"/"Special"/"Status")
    int actionPriority = 0;    // 4 si Max Guard; 0 en el resto
};
```
  `GetMaxMove` válido si: `p.pp[moveIndex] > 0`, y `!(base.category == "Status" && (itemId=="assaultvest" || taunted(p)))`; si `p.dynamaxed || (pendingDynamax...)` y el estado lo permite; `baseMoveId != ""`. Si base es Struggle → no válido como Max (se usa Struggle normal). Para G-Max: `p.gigantamaxFactor && !sp.canGigantamax.empty() && base.category != "Status" && data.Move(sp.canGigantamax).type == lower(base.type)` — `canGigantamax` exportado como id del move G-Max (`gmaxwildfire`…), cuyo tipo se obtiene de `MoveData(canGigantamax).type`. `basePower`: `gmaxdrumsolo`/`gmaxfireball`/`gmaxhydrosnipe` → 160; si no → `base.maxMovePower` (si 0 y es dañino: error de datos; fallback 90? mejor validar en `check_data`).
- Funciones públicas (firmas exactas propuestas):

```cpp
// Consultas de disponibilidad (no mutan)
bool CanMegaEvolve(int side, int slot = 0) const;
bool CanUltraBurst(int side, int slot = 0) const;
bool CanTerastallize(int side, int slot = 0) const;
bool CanDynamax(int side, int slot = 0) const;
bool CanGigantamax(int side, int slot = 0) const;
bool HasAnyZMove(int side, int slot = 0) const;
ZMoveInfo GetZMove(int side, int moveIndex, int slot = 0) const;
MaxMoveInfo GetMaxMove(int side, int moveIndex, int slot = 0) const;
// Declaracion de la gimmick para el proximo Step (false si no procede; no cambia estado si false)
bool SetMegaChoice(int side, bool on = true);
bool SetZMoveChoice(int side, bool on = true);
bool SetTeraChoice(int side, const std::string& typeId); // "" => usar p.teraType; valida tipo en {18 tipos, "stellar"}
bool SetDynamaxChoice(int side, bool on = true);
void ClearGimmickChoices(int side); // opcional: pending = {}
// Estado de solo lectura
bool MegaUsed(int side) const { return megaUsed[side]; }
bool DynamaxUsed(int side) const { return dynamaxUsed[side]; }
bool TeraUsed(int side) const { return teraUsed[side]; }
bool ZMoveUsed(int side) const { return zMoveUsed[side]; }
bool IsDynamaxed(int side) const { return Get(side).dynamaxed; }
bool IsTerastallized(int side) const { return Get(side).terastallized; }
int DynamaxTurnsLeft(int side) const { const auto& p = Get(side); return p.dynamaxed ? 3 - p.dynamaxTurns : 0; }
```
  `SetMegaChoice(side, true)` devuelve `false` si `!CanMegaEvolve(side)` (y no toca estado); si true, `pendingGimmick[side] = {mega=true}`. `SetTeraChoice(side, type)`: normaliza a minúsculas, valida `type` en el set de 19; si `type` no vacío y no válido → false; si `!CanTerastallize(side)` → false; guarda `tera=true, teraType=type` (vacío = usar `p.teraType`; si `p.teraType` vacío, `InitBattlePokemon` ya lo rellenó). `SetZMoveChoice(side, true)`: si `!HasAnyZMove(side)` → false; si no, guarda `zmove=true`; la ranura concreta se valida con `GetZMove(side, moveIndex)` al elegir movimiento/Step. `SetDynamaxChoice(side, true)`: si `!CanDynamax(side)` → false; guarda `dynamax=true`.
- Validación en `IsValidMoveChoice` (y por tanto `BothChosen`): además de las reglas actuales (PP/AV/Choice), aceptar:
  - `zmove`: si `chosen[side].zmove`, válido si `GetZMove(side, moveIndex).valid` (aunque el base esté deshabilitado por Taunt/Disable/Encore/Choice; pero con cristal Z no hay Choice/AV); si no es válido, el flag se ignora/choice inválida. Mantener el resto de reglas para movimientos normales.
  - `dynamax` o `p.dynamaxed`: válido para el índice si `p.pp[idx] > 0` y no es estado con AV/Taunt (Max moves ignoran Choice/Encore/Disable como en §4.7); si el movimiento no tiene Max válido (p. ej. Struggle) → usar Struggle si no hay otra opción.
  - `mega` / `tera`: el movimiento base debe ser válido normalmente (no saltan reglas de PP/AV/estado).
  - `ChooseSwitch` limpia las banderas; `IsValidChoice` con `kind==Switch` no debe aceptar banderas (se limpian en ChooseSwitch).
- Nota: `IsValidMoveChoice` actual comprueba AV (`assaultvest` y `Status`), Choice lock (`choiceLockSlot`). Con las nuevas reglas:
  - Si `p.dynamaxed` o `chosen.dynamax`: el lock de Choice **se ignora** (no aplicar la comprobación `choiceLockSlot`), y AV solo prohíbe base Status (Max Guard); si no hay `dynamaxed`/`dynamax`, todo igual que hoy (con la salvedad de que un portador de Choice no puede ser Z/Tera/Dynamax).
  - `choiceLockSlot` se fija en `ResolveAction` al usar un movimiento normal (como hoy); durante Dynamax **no** se fija y si había lock previo se limpia al iniciar Dynamax? En Showdown el volátil se recrea con el primer movimiento normal tras Dynamax (probe8); en el motor: `choiceLockSlot` debe limpiarse al activar Dynamax (o ignorarse) y quedar `-1` hasta el primer movimiento normal posterior; al usar un movimiento normal con Choice se fija como hoy. Documentarlo y probarlo.

### 6.3 Flujo de `Step()` (individuales)

```text
Step():
  if winner >= 0 or !BothChosen() return
  events.clear()
  if NeedsReplacement(0) or NeedsReplacement(1):
      // paso de reemplazo existente; antes de SwitchIn, limpiar gimmick pendiente de ambos bandos
      // (limpiarGimmicks(); existing logic; el reemplazo entra con dynamaxed=false, etc.)
      ...
      return
  copiar chosen[0..1] y gimmick[0..1] a locales; limpiar chosen[0..1] y pendingGimmick[0..1]
  // Fase 1: cambios voluntarios (existente). Si chosen[s].kind==Switch, gimmick[s] se ignora.
  ...
  // Fase 1.5: gimmicks (Showdown orders 104, 105, 106)
  struct GimAct { int order; int side; int speed; };
  vector<GimAct> gacts;
  for s in {0,1}:
     p = Get(s); if p.fainted continue;
     if chosen[s].kind == Move:
        if g[s].mega    && CanMegaEvolve(s):    gacts.push({104, s, EffectiveSpeed(p, weather)});
        if g[s].dynamax && CanDynamax(s):       gacts.push({105, s, EffectiveSpeed(p, weather)});
        if g[s].tera    && CanTerastallize(s):  gacts.push({106, s, EffectiveSpeed(p, weather)});
  ordenar gacts por (order asc, speed desc); empate: rng.Random(2)==1 => primero el bando 1 (misma convencion que movimientos)
  for a in gacts:
     if winner >= 0 break
     switch a.order:
       104: RunMegaOrUltra(side)     // forma, stats, habilidad Start, megaUsed[side]=true, megad=true, evento
       105: StartDynamax(side)       // PS x ratio, limpia sub/torment/minimize, dynamaxUsed[side]=true, evento
       106: RunTerastallize(side, g[s].teraType) // tipo activo, evento, teraUsed[side]=true
  // Fase 2: movimientos (existing, pero con movimiento efectivo y prioridad/velocidad post-gimmick)
  for s in {0,1}:
     si chosen[s].kind != Move o fainted: continue
     acts[s]=true; pendingMove[s]=true;
     ActiveMove am = BuildActiveMove(s, chosen[s].index) // Z / Max / Tera Blast / normal
     prio[s]  = am.actionPriority   // normal: move.priority; Z: §3.3; Max: 0/4; Tera no cambia
     speed[s] = EffectiveSpeed(Get(s), weather) // ya con stats/velocidad post-Mega; sin cambios por Tera/Dynamax
  ordenar (prio desc, speed desc, empate Random(2)==1 -> bando 1) como hoy
  for k: ResolveAction(s, idx, am) // usa ActiveMove efectivo; pendingMove[s]=false
  if winner < 0 ApplyEndOfTurn()    // ver §6.3 (notas de ApplyEndOfTurn)
  // Expiracion Dynamax (equivalente a endTurn de Showdown, tras residual y antes de la limpieza de turno)
  if winner < 0:
     recolectar lados con Get(s).dynamaxed && Get(s).dynamaxTurns >= 3; ordenar por EffectiveSpeed desc
     for s: EndDynamax(s, /*emitHeal*/true)   // restaura PS/maxPS, dynamaxed=false, turns=0, evento DynamaxEnd
  // limpieza de fin de turno existente (flinch, newlySwitched, hurtThisTurn, hitByFoeThisTurn, lastTurnMoveFailed...)
  // + limpiar pendingGimmick[0..1] por si acaso; turnCount++; emit TurnEnd
```

Notas de implementación del flujo:

- **Reemplazo:** el paso de reemplazo no es un turno; `dynamaxTurns` no avanza y no se ejecutan gimmicks. Si el activo debilitado estaba Dynamaxed, al entrar el reemplazo se limpia su estado (`dynamaxed=false`, `dynamaxTurns=0`, `baseMaxHp`/PS coherentes; `hp` ya 0). Un Pokémon debilitado no puede Mega/Tera/Dynamax; los flags de gimmick de un bando que sólo cambia por reemplazo se ignoran y se limpian.
- **Mega/Tera/Dynamax en el mismo Step que un cambio voluntario del rival:** el cambio (103) ocurre antes de las acciones 104-106; la velocidad del entrante no cuenta para ordenar gimmicks de este turno (no elige gimmick en el turno de entrada). Las gimmicks del bando que se queda se ejecutan después del cambio rival (como en Showdown: `switch` order 103 < 104). Las trampas del entrante se aplican antes de la Mega del que se queda (fase 1 antes de 1.5). Verificar con sonda.
- **Mega y orden de movimientos:** la fase 2 recalcula `EffectiveSpeed` con las stats post-Mega, por lo que la velocidad Mega cuenta en el mismo turno (M1/M1b). Si se prefiere, reutilizar el bloque actual de cálculo de prioridad/velocidad moviéndolo después de la fase 1.5.
- **Empates:** Showdown `speedSort` baraja los empates exactos con `PRNG.shuffle` (que consume `random(from,to)` y además se dispara en muchos `eachEvent`/handlers con velocidad empatada, p. ej. dos Snorlax). El motor mantiene su convención determinista actual (`Random(2)` para decidir orden entre los dos bandos; sin tiradas extra para desempates de handlers). Las sondas de paridad deben contar esas tiradas extra de Showdown o usar velocidades distintas; documentarlo en README (ya se hace en M1i/M1l).
- **Eventos durante el residual:** `ApplyEndOfTurn` actual hace clima (1), Shed Skin/Hydration (5,3), Restos (5,4), psn/tox (9), brn (10), etc. Añadir:
  - **G-Max side conditions** (`gmaxwildfire`/`gmaxvinelash`/`gmaxcannonade`/`gmaxvolcalith`): daño `baseMaxHp/6` (truncado, mín 1 si >0) a cada Pokémon activo del lado que no tenga el tipo correspondiente; **orden 5, suborden 1** (después del clima y antes de Shed Skin 5,3 y Restos 5,4), empezando el mismo turno en que se puso. Al final del residual (orden 26, suborden 11) reducir la duración (4→3→2→1→0); al llegar a 0 emitir fin (`SideCondition` value 0, text id) sin daño adicional (verificado 4 ticks en `GMAX_TICKS`).
  - **Dynamax `onResidualPriority -100`:** al final de `ApplyEndOfTurn` (después de todos los residuales y de `TrySitrus`), para cada activo no debilitado con `dynamaxed`: `dynamaxTurns++`.
  - `healReplacement`: al entrar un reemplazo o cambio voluntario en `SwitchIn` (handler de slot condition `healreplacement.onSwitchIn` dentro de `fieldEvent("SwitchIn")` de Showdown), si el entrante no está debilitado y `sides[side].healreplacement` está activo: cura a PS máximos, emite `Heal` (`[from] move: Parting Shot`/`Memento`, `[zeffect]`) y limpia la marca. Verificado [G] Z3: Snorlax entra con 224/267 y se cura a 267/267. Orden recomendado en el motor: tras trampas + habilidad de entrada del que entra y antes de `TrySitrus`; validar con sonda si coincide con SR/Spikes (no probado).
- **`ResolveAction(side, idx, ActiveMove am)`** (reescritura de las partes afectadas):
  1. `BeforeMove` (slp/frz/flinch/disable/taunt/confusion/par) como hoy + reglas M1l. Si aborta: no se descuenta PP ni se marca `zMoveUsed` (para Z). Para Max, el Dynamax ya se activó en fase 1.5 y el turno se pierde; `dynamaxTurns` avanza igualmente.
  2. `onPrepareHit` de Protect/Max Guard: `queue.willAct()` + `stall` (§4.6/M1l); si falla, `Failed` (cuenta como fallido para Stomping Tantrum: `turnMoveResult=2`).
  3. PP: `if (p.pp[idx] <= 0) fail "nop"`; `p.pp[idx]--`. Si es Z: `zMoveUsed[side] = true;` y emitir `ZPower` antes de `MoveUsed` (orden protocolo `-zpower` → `|move|Z-Move`). Fijar `choiceLockSlot` si Choice y **no** dynamaxed (si dynamaxed, no fijar; si había lock previo, se habrá limpiado en StartDynamax).
  4. `MoveUsed` con `moveId = am.id` (`shatteredpsyche`, `maxstrike`, `gmaxwildfire`, `splash`+isZ para Z de estado, `terablast` para Tera Blast…); `text` opcional = baseMoveId / `"z-status"`/`"z-damage"`/`"max"`/`"gmax"`; `value` = idx.
  5. Si Z de estado: `RunZPower(side, am)` (boost/heal/clearnegativeboost/focusenergy/followme/healreplacement/curse; eventos `Boost`/`Heal`/`ClearNegativeBoost`/`Start volatile`/`HealReplacement`). Después seguir con el flujo normal del movimiento base (precisión base, flags, efectos). Si Z dañino o Max: `am.accuracyIsTrue` salta tirada de precisión; inmunidad de tipo se comprueba; `am.flags` vacío (Max/Z dañino) o los del base (Z estado).
  6. `TryHit`/Protect family: usar `CheckMoveBypassesProtect(attacker, defender, am, blockStatus, bypassProtect)` de M1l:
     - si bloquea: `Activate` (protect), `NOT_FAIL`, return; si `am.isZOrMaxPowered` (y no gmaxoneblow/rapidflow) y no bloqueó: marcar `am.bypassProtect = true` en el objetivo (solo si el objetivo tenía un escudo Protect-like activo que llamó al helper; en la práctica el helper solo se llama desde escudos, así que `bypassProtect` queda true solo si el objetivo usó escudo). Para Max Guard: bloquear todo salvo lista blanca, sin `bypassProtect` ni reducción.
  7. Inmunidad de tipo con tipos actuales del defensor (`CurrentTypes`); inmunidades de habilidad (`onTryHit` como hoy, usando `am.type`); si inmunidad → `Failed` y return (no efectos Max).
  8. Precisión: si `am.accuracyIsTrue` (`accuracy:true` en datos: Max, Z dañinos, Swift, etc.) no tirar; si no, fórmula actual con `am.accuracy`. Para Z de estado se usa la precisión del base.
  9. Cálculo de daño: `CalcDamage` extendido (§6.4) con `ActiveMove` y libro de Tera/Stellar; `bypassProtect` ×0.25 al final y evento `ZBroken`; crítico/tirada/etc. como hoy. Tras daño: aplicar efectos Max/G-Max si `p.dynamaxed` (self.onHit/onHit), y efectos de Z específicos (`onHit`/`onModifyMove`), ítems/habilidades (Life Orb, etc. ya existentes); `secondaries` solo si el movimiento activo las tiene (los Max/Z dañinos no; Z de estado copia del base sí puede tenerlas).
  10. Autodescenso de Tera Blast Stellar (`atk -1, spa -1`) tras golpear; `stellarBoostedTypes`/`move.stellarBoosted` actualizados en `CalcDamage`; Z específicos con efectos propios (`-boost` de Clangorous Soulblaze, etc.).
  11. `turnMoveResult` conforme a M1l (bloqueo por Protect/Max Guard = NOT_FAIL/no fallo; inmunidad/fallo = fallo).
- **`EndDynamax(side, heal)`:** `-end` event; si `SpeciesData(p.baseSpeciesId).num==292` (Shedinja) no tocar PS; si no `p.hp = (p.hp * p.baseMaxHp + p.stats[StatHp] - 1) / p.stats[StatHp]`; `p.stats[StatHp] = p.baseMaxHp`; `p.dynamaxed=false; p.dynamaxTurns=0;` emitir `DynamaxEnd` + `Heal` (silencioso); `choiceLockSlot=-1`.

### 6.4 Helpers internos y cambios en `CalcDamage` / `EffectiveSpeed`

- **Tipos actuales y originales:**
```cpp
// Tipos defensivos actuales (Tera no-Stellar => solo teraTypeActive; Stellar o no-Tera => tipos de la especie actual)
std::vector<std::string> CurrentTypes(const CcData& data, const BattlePokemon& p);
// Tipos pre-Tera (para STAB original): tipos de la especie actual (en Showdown getTypes(false,true) = this.types; Mega/Primal ya cambiaron species.types)
bool HasCurrentType(const CcData& data, const BattlePokemon& p, const std::string& type);
bool IsGrounded(const CcData& data, const BattlePokemon& p); // usa CurrentTypes + Levitate (sin Volador/Levitate); ampliar con M1l
```
  Sustituir todos los usos de `SpeciesHasType(data, p, ...)` y `data.Species(p.speciesId).types` en `CalcDamage`, `TypeEffectiveness`, `EffectiveBasePower`, `ApplyEntryHazards`, `ApplyEndOfTurn`, `ApplyStatus`, `ResolveAction` (inmunidad de tipo/estado) por `CurrentTypes`/`HasCurrentType`. `EffectiveSpeed` no cambia por Tera/Dynamax, pero sí debe **omitir Choice Scarf** si `p.dynamaxed` (Showdown `choicescarf.onModifySpe` retorna si dynamax; verificado por código; el Choice Band/Specs se omiten en `CalcDamage` igual).
- **`CalcDamage` extendido (nueva sobrecarga):**
```cpp
struct DamageContext {
    bool bypassProtect = false;   // si true => dano final * 0.25 (modify) y evento ZBroken en el llamador
    bool stellarBoosted = false;  // in/out: marca move.stellarBoosted (para multi-hit y para no duplicar)
    bool ignoreAbility = false;   // G-Max Drum Solo/Fireball/Hydrosnipe, Z que ignoran habilidades
};
int CalcDamageEx(const CcData& data, BattlePokemon& attacker, const BattlePokemon& defender,
                 const ActiveMove& move, bool crit, int roll, int basePower, Weather weather,
                 DamageContext& ctx);
```
  (Mantener `CalcDamage` actual para tests existentes; `CalcDamageEx` o parámetros opcionales. `ActiveMove` es una copia de `MoveData` con overrides: `id` (move activo), `baseMoveId`, `type`, `category`, `basePower`, `accuracy`, `priority`, `target`, `flags`, `isZ`, `isMax`, `isZOrMaxPowered`, `isGMax`, `isMaxGuard`, `bypassProtect`, `stellarBoosted`, `zMoveEffect`, `zMoveBoost`, `specificZId`.)
  Cambios dentro del cálculo:
  1. `EffectiveBasePower`: añadir Tera 60 boost (antes de Technician? En Showdown el boost Tera se aplica en `getDamage` **después** de `runEvent("BasePower")` (que ya incluye Technician, Tough Claws, Sand Force, etc.) y de `clamp`, y **antes** de la fórmula; ojo: Technician mira `bp <= 60` sobre la potencia base original; si Tera sube 40→60, Technician también aplica? En Showdown `runEvent("BasePower")` (Technician onBasePowerPriority 30) ocurre antes de la línea 1410 (Tera 60) → Technician ve el BP original (40) y lo multiplica ×1.5 → 60; luego Tera 60 boost: basePower es 60 (no <60) → no sube a 60 otra vez; resultado 60. Si BP 50 con Technician → 75 y Tera no aplica; si BP 50 sin Technician → Tera sube a 60. Importante: aplicar Tera 60 **después** de los modificadores de potencia de habilidades/objetos del atacante que actúan en `BasePower` (Technician, Tough Claws, Sand Force, etc.) y antes de `+2`. El motor actual aplica `bpMod` (Technician/Tough Claws/SandForce/DrySkin) antes de la fórmula; insertar el boost Tera después de `if (bpMod != 4096) bp = ModifyDamage(bp, bpMod);` y antes de `base = ...` con `bp < 60` sobre el bp ya modificado; condiciones: `attacker.terastallized && (Stellar ? !attacker.stellarBoosted[type] : HasCurrentType(attacker,type)?)`. Cuidado con la condición exacta: Showdown usa `source.hasType(move.type)` (tipo Tera actual) y `dexMove.priority <= 0` (prioridad del movimiento base en datos, no la del Max/Z) y `!dexMove.multihit` y no `(basePower===0||150)&&basePowerCallback`; para Stellar `!source.stellarBoostedTypes.includes(move.type)`. Nota: en Showdown el chequeo usa `source.hasType(move.type)` sobre el **tipo del movimiento activo** (que en Tera Blast ya fue cambiado al tipo Tera por `onModifyType`); para un movimiento normal es el tipo del movimiento. No aplica a Z/Max (BP≥70/100, o Max Guard status).
  2. STAB Tera/Stellar según §2.5, usando `attacker.terastallized`, `attacker.teraTypeActive`, `attacker.stellarBoosted` y `move.type`:
     - `isSTAB = move.forceSTAB || HasCurrentType(attacker, move.type) || PreTeraTypes(attacker).contains(move.type)` (`PreTeraTypes` = tipos de la especie actual; si el Pokémon fue cambiado de tipo por Soak antes de Tera: Showdown `getTypes(false,true)` devuelve `this.types` que incluye cambios de tipo; si no se modelan cambios de tipo, especies).
     - Stellar: si `!stellarBoosted[idx] || ctx.stellarBoosted`: `stab = isSTAB ? 2.0 : 4915/4096`; `ctx.stellarBoosted = true`; si la especie actual no es `terapagosstellar`: `attacker.stellarBoosted[idx] = true` (mutar el atacante: la sobrecarga recibe `BattlePokemon& attacker`). No aplicar Adaptabilidad en Stellar.
     - No Stellar: `stab = isSTAB ? 1.5 : 1.0`; si `terastallized && teraTypeActive == move.type && PreTeraTypes.contains(move.type)` → `stab = 2.0`; luego Adaptabilidad: si `attacker.abilityId == "adaptability" && HasCurrentType(attacker, move.type)`: `stab = (stab == 2.0) ? 2.25 : 2.0`. (En el motor actual Adaptabilidad se aplica como `ModifyDamage(dmg, 8192)`; ahora depende de Tera: implementar como en Showdown: `if (stab == 2) 2.25 else 2.0`; para no Tera, `HasCurrentType` = tipos de especie → 2.0 como hoy).
     - Orden en la fórmula: Showdown `modify(baseDamage, stab)` con `stab` como modificador 4096 (1.5→6144, 2.0→8192, 2.25→9216, 1.2→4915); es decir `ModifyDamage(dmg, mod)` (con redondeo `+2047/4096`) para 1.5/2.0/2.25/1.2. Para 2.25 usar `9216` exacto (`2.25*4096`).
  3. Efectividad: si `defender.terastallized && move.type == "stellar"` → `typeMod = +1` (×2) sin mirar tipos; si no, tabla normal con `CurrentTypes(defender)` (Stellar en tabla = 1×). Para inmunidades de tipo usar `CurrentTypes` (p. ej. Tera Flying vs Ground 0 → inmunidad; en `ResolveAction` y `CalcDamage`).
  4. `ctx.bypassProtect`: al final, tras `finalMod` (y antes del clamp final), `dmg = ModifyDamage(dmg, 1024)` (0.25) como en Showdown `modify(baseDamage, 0.25)`; el mínimo 1 de Showdown (`if (gen !== 5 && !baseDamage) return 1`) se mantiene: `return dmg < 1 ? 1 : dmg` ya existe (ojo: con Protect y daño muy bajo, Showdown puede devolver 1; `modify(0..)`→ si baseDamage>0 y ×0.25 da 0 → Showdown devuelve 1 por `if (!baseDamage) return 1`; nuestro `dmg<1→1` coincide).
  5. `ctx.ignoreAbility`: para G-Max Drum Solo/Fireball/Hydrosnipe y los Z que ignoran habilidad (`lightthatburnsthesky`, `menacingmoonrazemaelstrom`, `searingsunrazesmash`): marcar flag en la tabla C++ y omitir los modificadores de habilidad del defensor en `CalcDamage` (actualmente `CalcDamage` mete habilidades defensivas en `atkMod` —Thick Fat, Dry Skin—, `finalMod` —Multiscale, Shadow Shield, Filter, Solid Rock, Fluffy— y las habilidades que modifican Def/SpD; con `ignoreAbility` saltarlas). `Photon Geyser` (no es Z) ignora habilidades solo si Atk > SpA; su lógica queda para cuando se modelen esos callbacks (M1l).
  6. `EffectiveSpeed`: quitar el modificador `choicescarf` si `p.dynamaxed` (y en general Choice Band/Specs en `CalcDamage` si `attacker.dynamaxed`). No cambiar por Tera.
- **`RunMegaOrUltra(side)`**:
  1. `id = Get(side).megaFormId` (si vacío return false).
  2. `RunFormeChange(side, id, FormeSource::MegaItem)`:
     - guardar `oldMax = p.stats[StatHp]`; recalcular `stats[Atk..Spe]` con `CalcBattleStat(data, data.Species(id), k, p.level, p.iv[k], p.ev[k], p.natureId)`;
     - `nuevoBaseMax = CalcBattleStat(... hp ...)` (las Megas/Primigenias no cambian el PS base respecto a la especie que se transforma; verificado también en `Zygarde-Complete`→`Zygarde-Mega`: 216→216; se usa la fórmula general por si alguna forma futura lo cambiara);
     - `p.hp = p.hp > 0 ? max(1, nuevoBaseMax - (oldMax - p.hp)) : 0`; `p.stats[StatHp] = nuevoBaseMax`; `p.baseMaxHp = nuevoBaseMax` (no está dynamaxed);
     - `p.speciesId = id`; tipos/peso salen de `data.Species(id)`;
     - `p.abilityId = AbilityIdOf(data.Species(id).abilities["0"])` (normalizar nombre a id); `ApplyAbilityStart(side)` (dispara Start: clima/Intimidate/etc. según habilidades implementadas);
     - `p.megad = true`; `p.megaFormId` se conserva (megad/megaUsed impiden reutilizarlo); `megaUsed[side] = true`;
     - `p.teraTypeActive`/terastallized: no ocurre (no se puede Mega si tera; y Mega bloquea Tera).
     - eventos: `FormeChange` (text=id), `Mega`/`UltraBurst` (text=itemId), y los de `ApplyAbilityStart`.
  3. Ultra: si `id == "necrozmaultra"`, `megaUsed[side]=true`, `megad=true`; log UltraBurst (en Showdown el log es `-burst|...|Ultranecrozium Z` en vez de `-mega`; `pokemon.formeChange` con `source.zMove` → `-burst`).
- **`RunPrimal(side)`** en `SwitchIn` (después de trampas; antes de `ApplyEntryAbility` general o integrándolo): si `p.itemId == "redorb"` y `p.speciesId == "groudon"` (o `blueorb` + `kyogre`), y el Pokémon no está transformado → `RunFormeChange(side, "groudonprimal"/"kyogreprimal", FormeSource::PrimalOrb)` (misma lógica que Mega; `p.primal = true`; NO toca `megad` ni `megaUsed[side]`, así que el resto del equipo puede Mega; `p.megaFormId` sigue vacío; `ApplyAbilityStart(side)` activa Desolate Land/Primordial Sea; `CanTerastallize` debe devolver false si `p.primal || p.megad || !p.megaFormId.empty()`; `CanDynamax` false por `p.primal` / `SpeciesData.isPrimal`). Eventos `FormeChange` + `Primal`.
  - Orden en `SwitchIn` actual: `ApplyEntryHazards` (con tipos base, antes de primal) → `RunPrimalIfAny` → `ApplyEntryAbility` (si primal ya cambió la habilidad, la habilidad de entrada es la primigenia y su Start pone el clima extremo; si no es primal, la habilidad normal). Cuidado con no disparar dos veces `Start` de habilidad: en Showdown el `onSwitchInPriority -1` del objeto corre después del `onStart` de la habilidad base (Drought/Drizzle) → primero clima normal, luego primal cambia habilidad y su Start pone clima extremo; el resultado final es el clima extremo. En el motor: si `ApplyEntryAbility` corre antes de `RunPrimal`, se pondría sun/rain y luego desolateland/primordialsea (si están implementados); si no se implementan climas extremos (fase 2), al menos cambiar forma/stats/habilidad y dejar el clima normal como aproximación documentada.
- **`StartDynamax(side)`:**
  `p.baseMaxHp = p.stats[StatHp]` (si 0 o por seguridad); `double ratio = 1.5 + 0.05 * clamp(p.dynamaxLevel,0,10)`; `int oldMax = p.stats[StatHp]`; si `data.Species(p.speciesId).num != 292` (Shedinja): `p.stats[StatHp] = (int)floor(oldMax * ratio); p.hp = (int)floor(p.hp * ratio);` log/evento Heal silencioso; `p.dynamaxed = true; p.dynamaxTurns = 0; dynamaxUsed[side] = true;` limpiar `choiceLockSlot = -1` (Choice lock ignorado/limpiado), `substitute = false` (si se modela M1l), `torment = false` (M1l), volátil `minimize` (si existe; conservar las etapas de evasión ya ganadas); `gmaxChiStrikeLayers` no se toca (es el volátil `gmaxchistrike`, independiente de `dynamax`, y persiste hasta cambiar de Pokémon); evento `DynamaxStart` (text=`"gmax"` si `CanGigantamax(side)`; value=`p.stats[StatHp]`), `Heal` silencioso.
  - `baseMaxHp` debe estar inicializado también para Pokémon que nunca hacen Dynamax (InitBattlePokemon: `baseMaxHp = stats[StatHp]`). Al cambiar de forma Mega/Tera formas no-Dynamax: actualizar `baseMaxHp` si cambia PS base (Terapagos-Stellar).
- **`RunTerastallize(side, tipo)`:** `tipo` normalizado (si vacío `p.teraType`); `p.teraTypeActive = tipo; p.terastallized = true; teraUsed[side] = true;` evento `Terastallize` (text=tipo); Terapagos/Ogerpon (fase 2): si `p.speciesId == "terapagosterastal"` → `RunFormeChange(side, "terapagosstellar", Terastallization)` (actualiza PS, habilidad a Teraform Zero, `ApplyAfterTerastallization` → Teraform Zero limpia clima/terreno si los hay); Ogerpon: si tipo no es uno de los 4 de máscara → no hacer nada (ni marcar teraUsed; Showdown retorna antes de limpiar aliados; el evento de Tera no se emite); si válido → `RunFormeChange` a la forma `-Tera` y `ApplyAbilityStart` (Embody Aspect sube stat).
- **`RunZPower(side, am)`:** implementar las 7 ramas de §3.4 (usar `ApplyBoosts`/`HealMon`/decrementos de etapa negativas a 0/`focusenergy=true`/`followme=true`/`SideConds[side].healreplacement=true`/Ghost check). Para `boost`: aplicar a través de `ApplyBoosts(side, am.zMoveBoost, am.id, side)` (respeta topes y emite Boost/BoostFailed). `heal`: `HealMon(side, maxhp)` (si ya está lleno, Showdown `heal` devuelve false y no emite; en Z-Haze del probe la vida no estaba llena; si está lleno no pasa nada). `clearnegativeboost`: recorrer `p.boosts[0..4]` (no accuracy/evasion? Showdown recorre `for (i in pokemon.boosts)` incluye accuracy/evasion) y poner a 0 los negativos; emitir `ClearNegativeBoost`. `crit2`: `p.focusEnergy = true` (volátil Focus Energy). `redirect`: `p.followMe = true` (volátil Follow Me; en individuales sin efecto de redirección real; se limpia al final del turno). `healreplacement`: `sides[side].healreplacement = true`; evento `Activate` text `"healreplacement"`. `curse`: si Ghost (`HasCurrentType(p,"ghost")`) curar a maxhp, si no +1 Atk.
- **`BuildActiveMove(side, idx)`**:
  - Si `chosen.zmove`: `GetZMove`; si `isSpecific`: copiar `MoveData` del Z específico (con `id`=Z id, `isZ`, `isZOrMaxPowered`, `accuracyIsTrue=true`) + tabla C++ de efectos específicos; si `isStatus`: copia del base con `isZ`, `isZOrMaxPowered`, `zEffect` del base; si dañino genérico: `MoveData` del Z genérico del tipo + overrides `type` (tipo Z), `category=base.category`, `basePower=zMoveBasePower`, `actionPriority=0`, `accuracyIsTrue=true`, `flags` vacíos, `isZOrMaxPowered=true`, `zGeneric=true`.
  - Si `p.dynamaxed`: `GetMaxMove`; si `isMaxGuard`: `id=maxguard`, `type="normal"`, `category="Status"`, `priority=4`, `actionPriority=4`, `target="self"`, `volatileStatus="maxguard"`, `stallingMove=true`; si no: `id = moveId` (`max*`/`gmax*`), `type = MoveData(moveId).type`, `category=base.category`, `basePower = GetMaxMove.basePower`, `actionPriority=0`, `accuracyIsTrue=true`, `flags={}`, `isMax=true`, `isZOrMaxPowered=true`, `isGmax`, `baseMoveId=base.id`; para Max Guard `basePower=0`.
  - Si no: `ActiveMove` copia del base con los modifiers de Tera: si `p.terastallized && base.id == "terablast"`: `type = p.teraTypeActive`; si `StagedStat(p, StatAtk) > StagedStat(p, StatSpa)` → `category = "Physical"` (comparación de Showdown `getStat(stat, false, true)`: stats con etapas y sin modificadores de objeto/habilidad; en el motor `StagedStat(p, StatAtk)`/`StagedStat(p, StatSpa)` ya aplican solo etapas — `BoostedStat` añade parálisis solo a Velocidad, no usar para esto); si `p.teraTypeActive == "stellar"`: `basePower = 100` (Tera Blast) y `selfBoosts` temporal `{atk:-1, spa:-1}` (aplicar tras golpear, sin sobrescribir los datos globales del movimiento); si no Stellar: `basePower = 80`. Si `base.id == "terastarstorm" && p.speciesId == "terapagosstellar"`: `type = "stellar"`, target `allAdjacentFoes` (en individuales el rival), y categoría física si tera y Atk>SpA; si no, Normal 120 Especial.
  - Prioridad de acción: `base.priority` para movimientos normales y Z de estado genéricos; 0 para Z dañinos/específicos; 4 para Max Guard; 0 para demás Max/G-Max. `accuracyIsTrue`: `!base.hasAccuracy` (ya lo representa) o Z/Max dañinos / Max Guard / Z específicos (todos tienen `accuracy:true` en datos).
- **Mega/Tera/Dynamax y `ApplyEntryAbility`:** refactorizar el actual `ApplyEntryAbility` en `ApplyAbilityStart(side)` (clima + Intimidate + lo que M1l añada) reutilizable por `SwitchIn`, `RunFormeChange` (Mega/Ultra/Primal) y Terapagos/Ogerpon. Ojo: al entrar un Primigenio, Showdown dispara `Start` de la habilidad base (Drought) y luego el objeto cambia a la habilidad primigenia y dispara su `Start` (Desolate Land); si se implementa `RunPrimal` antes de `ApplyEntryAbility`, solo se dispara la habilidad primigenia (resultado final de clima idéntico si los climas extremos existen; sin ellos, aproximación).

### 6.5 Tablas C++ de efectos no exportables (por id)

- **Max moves por tipo** (`MAX_MOVES`): `std::array`/`switch` tipo→id; efectos en `switch (maxMoveId)` o tabla `MaxEffect` (`enum class MaxEffect { None, BoostAlliesAtk, BoostAlliesSpa, BoostAlliesDef, BoostAlliesSpd, BoostAlliesSpe, DropFoesSpe, DropFoesSpa, DropFoesDef, DropFoesSpd, DropFoesAtk, SetSun, SetRain, SetSand, SetHail, SetElectricTerrain, SetPsychicTerrain, SetGrassyTerrain, SetMistyTerrain, MaxGuard }`).
- **G-Max moves** (33): tabla `struct GmaxEffect { const char* moveId; GmaxKind kind; ... }` con las 33 entradas de §4.5; las dependientes de sistemas no implementados se marcan `enabled=false` o se omiten con `// TODO` y test de daño solamente.
- **Z específicos** (17): `ZGenericMoveId(type)` (18 entradas) y `struct ZSpecificEffect { const char* moveId; ... }` para: `stokedsparksurfer` (100 % parálisis al objetivo), `clangoroussoulblaze` (+1 Atk/Def/SpA/SpD/Spe al usuario), `extremeevoboost` (+2 todas al usuario), `genesissupernova` (Psychic Terrain), `splinteredstormshards` (quitar terrenos), `lightthatburnsthesky`/`menacingmoonrazemaelstrom`/`searingsunrazesmash` (ignorar habilidad), `maliciousmoonsault` (×2 vs Minimize), `guardianofalola` (daño `clamp(floor(getUndynamaxedHP()*3/4), 1)`; contra Protect/King's/Spiky/Baneful/Mat Block: `-zbroken` y `clamp(ceil(hp75/4 - 0.5), 1)`, ver §3.4), `10000000voltthunderbolt` (critRatio alto: leer de `MoveData.critRatio` ya exportado), `oceanicoperetta`/`pulverizingpancake`/`catastropika`/`sinisterarrowraid`/`letssnuggleforever`/`soulstealing7starstrike` (sin efecto extra; `contact` ya en flags), `decidiumz` sin efecto extra.
- **Z de estado:** `zMoveBasePower`/`zMoveBoost`/`zMoveEffect` se cargan de `moves.json`; no van en tabla C++ salvo la lista de 34 movimientos sin Z (se deduce de `zMove` ausente).
- **Excepciones de movimiento con lógica fija en código (como ya se hace con otros callbacks):** `terablast`, `terastarstorm`; `gmaxdrumsolo/fireball/hydrosnipe` (BP 160 fijo e `ignoreAbility`); `maxguard`; `gmaxoneblow/gmaxrapidflow`; `struggle` (no Z/Max).

### 6.6 Eventos nuevos (`EventType`) propuestos

Añadir (los nombres exactos pueden ajustarse al estilo de M1l; lo importante es que la UI pueda distinguir):

```cpp
FormeChange,      // side, text = speciesId nuevo, value = 0 Mega, 1 Ultra, 2 Primal, 3 Tera-forme
Mega,             // side, text = itemId (piedra), moveId = forma mega
UltraBurst,       // side, text = "ultranecroziumz"
Primal,           // side, text = "redorb" | "blueorb"
Terastallize,     // side, text = tipo Tera activo ("fire".."stellar")
ZPower,           // side, moveId = Z-move id (o base si estado), text = baseMoveId
MaxMove,          // opcional (MoveUsed ya lleva moveId = max*); text = baseMoveId, value = 1 si G-Max
DynamaxStart,     // side, text = "gmax" si G-Max, value = nuevo maxPS
DynamaxEnd,       // side, value = PS restaurado
ZBroken,          // side = defensor, otherSide = atacante, moveId
ClearNegativeBoost, // side = usuario, moveId
HealReplacement,  // side = usuario, moveId (o reutilizar Activate)
MaxGuardBlocked,  // opcional: o reutilizar Activate/Protect de M1l (side defensor, otherSide atacante, moveId)
```

`EventType::MoveUsed` con `moveId` efectivo (`maxstrike`, `gmaxwildfire`, `shatteredpsyche`, `splash` para Z-Splash, `terablast`…) y `text` = `baseMoveId` o etiqueta (`"z"`, `"zstatus"`, `"max"`, `"gmax"`) permite a la UI mostrar el nombre correcto sin eventos nuevos; `Event.text` ya es `std::string`.

### 6.7 Datos: cambios en `build_data.mjs` y `CcData.h/.cpp`

**`game/tools/build_data/build_data.mjs`** (M1k):

1. **Especies** (bucle `dex.species.all()`): añadir a cada `o`:
   - `isMega: true` si `s.isMega`, `isPrimal: true` si `s.isPrimal`.
   - `canGigantamax: toID(s.canGigantamax)` si existe (string; p. ej. `"gmaxwildfire"`), ausente si no. (41 especies)
   - `cannotDynamax: true` si `s.cannotDynamax` (6 especies).
   - `requiredItem: toID(s.requiredItem)` si existe; `requiredMove: toID(s.requiredMove)` si existe (Rayquaza `dragonascent`, etc.).
   - `changesFrom: toID(s.changesFrom)` si existe (para Mega/Primal: especie que se transforma; ojo `changesFrom` puede ser distinto de `baseSpecies`, p. ej. `Zygarde-Complete`, `Floette-Eternal`).
   - `battleOnly`: `s.battleOnly` puede ser string o array → exportar array normalizado de ids (`[toID(x)]` o `s.battleOnly.map(toID)`); sirve para marcar las 34 `*gmax`, 4 `*tera` de Ogerpon, `terapagosterastal/stellar`, `necrozmaultra`, megas, primigenias, etc. (129 especies).
   - `baseSpecies`: exportar **siempre** `toID(s.baseSpecies)` (hoy solo si `s.baseSpecies !== s.name`); útil para el lookup de `megaStone` y para el team builder. Si se prefiere no tocar el campo existente, añadir `baseSpeciesId` siempre.
   - `toID` = `s.toLowerCase().replace(/[^a-z0-9]/g, "")` (mismo `norm` que ya usa el script para PokeAPI).
2. **Objetos** (bucle `dex.items.all()`): añadir:
   - `isPrimalOrb: true` si `it.isPrimalOrb` (redorb, blueorb).
   - `itemUser`: ya se exporta como nombres EN; **normalizar** a ids (`it.itemUser.map(toId)`) o añadir `itemUserIds` (recomiendo cambiar a ids y adaptar cualquier consumidor; hoy `CcData` no lo carga).
   - `megaStone`: normalizar claves y valores a ids (`{ [toId(k)]: toId(v) }`), p. ej. `charizarditex: { charizard: "charizardmegax" }`, `magearnite: { magearna: "magearnamega", magearnaoriginal: "magearnaoriginalmega" }`, `zygardite: { zygardecomplete: "zygardemega" }`.
   - `zMoveFrom`: añadir `zMoveFromId: toId(it.zMoveFrom)` (o comparar con `MoveData.nameEn`; mejor exportar id normalizado para no depender de espacios/acentos; `zMove` se queda como está: `true` o string con nombre EN → añadir `zMoveId: toId(it.zMove)` cuando sea string).
   - `isChoice`/`isBerry` opcionales (no necesarios para M1k; el motor ya reconoce ids).
3. **Movimientos** (bucle `dex.data.Moves`): añadir:
   - `maxMovePower: m.maxMove?.basePower ?? 0` (o `maxMove: {basePower}`; 594 movimientos con valor > 0; 0 para los demás).
   - `zMove` ya se exporta; **no** tocar.
   - `isZ`: hoy `if (m.isZ) o.isZ = true`. En los datos crudos de Showdown `isZ` es el **id del cristal** en los 35 Z (`breakneckblitz: "normaliumz"`, `shatteredpsyche: "psychiumz"`, `pulverizingpancake: "snorliumz"`, `lightthatburnsthesky: "ultranecroziumz"`, …). Opcionalmente exportar `isZItem: typeof m.isZ === "string" ? m.isZ : ""`; no es imprescindible porque el mapeo cristal→Z se obtiene de `items.json` (`zMove`/`zMoveFrom`), pero evita duplicar tablas.
   - `flags` ya se exporta completo (`protect`, `sound`, `bypasssub`, `powder`, `recharge`, `charge`, `futuremove`, `cantusetwice`, etc. están dentro del objeto `flags`); `secondary`/`secondaries` ya; `self` ya (pero `self.volatileStatus` como `mustrecharge` está dentro de `self` y `CcData.cpp` hoy solo lee `self.boosts`/`self.chance`; añadir parseo de `self.volatileStatus` → `selfVolatileStatus`).
   - `selfSwitch`: exportar `if (m.selfSwitch) o.selfSwitch = true;` (necesario para Parting Shot/Memento/Teleport como Z de estado; `selfSwitch` puede ser booleano o string en Showdown; normalizar a true/id).
   - `forceSwitch` (phazing) no se usa en M1k (los Max/Z no lo necesitan; los Z específicos con `forceSwitch` no existen).
4. `meta.json`: actualizar `counts` no cambia; añadir campos nuevos no afecta. `check_data.mjs`: revisar si valida esquema estricto; añadir comprobaciones de los nuevos campos (p. ej. `canGigantamax` debe existir en 41 especies; `maxMovePower > 0` en 594 movimientos; `megaStone` normalizado; `itemUser` en 153 objetos; `redorb/blueorb isPrimalOrb`).
5. No cambiar los datos de Showdown (fuente); no hay que tocar `learnsets.json`, `types.json` (ya tiene stellar), `abilities.json`, `natures.json`.

**`CcData.h` / `CcData.cpp`**:

```cpp
struct SpeciesData {
    // ... existentes ...
    bool isMega = false, isPrimal = false, cannotDynamax = false;
    std::string canGigantamax;   // id del G-Max move ("gmaxwildfire") o ""
    std::string requiredItem, requiredMove, changesFrom; // ids
    std::vector<std::string> battleOnly;
    std::string baseSpeciesId;   // siempre (ver build_data)
};
struct ItemData {
    // ... existentes ...
    std::vector<std::string> itemUser; // ids de especie
    bool isPrimalOrb = false;
    bool zMoveGeneric = false;   // true si zMove === true (cristal genérico por tipo)
    std::string zMoveId;         // si específico: id del Z-move (toID(zMoveName)); vacío si genérico
    std::string zMoveFromId;     // id del movimiento base (toID(zMoveFrom)); vacío si genérico
};
struct MoveData {
    // ... existentes ...
    int maxMovePower = 0;        // maxMove.basePower (0 si no aplica)
    int zMoveBasePower = 0;      // zMove.basePower (0 si no)
    bool hasZMove = false;       // existe bloque zMove
    std::map<std::string,int> zMoveBoost;
    std::string zMoveEffect;
    std::string selfVolatileStatus; // self.volatileStatus (mustrecharge...)
    // flags adicionales (además de defrost/contact):
    bool protectFlag = false, soundFlag = false, bypassSub = false, powderFlag = false, rechargeFlag = false;
    bool selfSwitch = false;
};
```
  `LoadCcData` debe parsear `megaStone`, `itemUser` (array de strings), `isPrimalOrb`, `zMove` (bool vs string → `zMoveGeneric`/`zMoveId`), `zMoveType`, `zMoveFrom` (→ `zMoveFromId`), `maxMovePower`, `zMove` del movimiento (objeto: `basePower`/`boost`/`effect`), `self.volatileStatus`, `selfSwitch`, y los flags extra de `flags`. Ojo con nombres de habilidades: `SpeciesData.abilities` guarda nombres EN (`"Huge Power"`); para `abilityId` de la forma Mega/Primal se necesita el id (`"hugepower"`): añadir helper `ToId()` o exportar `abilityIds` en `species.json` (más limpio exportar `abilityIds: {0:"overgrow", H:"chlorophyll"}` además de `abilities` para no romper consumidores; o normalizar en el motor con `ToId(name)`). `CcData.cpp` ya tiene `ToLower`; añadir `ToId` (minúsculas y solo `[a-z0-9]`).

**Serialización (M1n):** incluir en la instantánea los campos nuevos de `BattlePokemon` (`baseSpeciesId, megaFormId, teraType, teraTypeActive, terastallized, megad, primal, gigantamaxFactor, dynamaxed, dynamaxTurns, dynamaxLevel, baseMaxHp, stellarBoosted, gmaxChiStrikeLayers`), los de `Battle` (`megaUsed, dynamaxUsed, teraUsed, zMoveUsed, pendingGimmick[2]`) y las ampliaciones de `SideConds`; los volátiles nuevos de M1l ya se serializan con M1l. El round-trip deberá cubrir un estado con Mega/Dynamax/Tera/Z activos (test §7.2).

---

## 7. Plan de sondas (`probe.cjs`) y tests C++

### 7.1 Sondas propuestas para `game/tools/parity/probe.cjs`

Todas usan `runScenario`/equivalente con RNG guionizado; para Showdown conviene un helper que devuelva valores deterministas por tipo de tirada (precisión 0, crítico 23 = no, daño 15 = máximo, secundario 99 = no) y registrar `calls`/`queueLeft`, teniendo en cuenta que Showdown consume `random(0,2)` extra en `speedSort` cuando hay velocidades empatadas (usar velocidades distintas o contarlas). Formatos: `gen9nationaldexag` / `gen9customgame` para Mega/Tera/Z; `gen8customgame` para Dynamax.

**Bloque Mega**

| Sonda | Qué demuestra | Dorado |
|---|---|---|
| `mega_speed_same_turn` + control | La velocidad Mega cuenta en el mismo turno; Mega (104) antes de movimientos y reorden tras Mega | Beedrill 0 EV Vel 95 vs Mew Vel 120 ambos Splash: sin Mega usa primero Mew; con `move 1 mega` usa primero Beedrill-Mega (Vel 165); log `detailschange`/`-mega` antes de los Splash |
| `mega_stats_hp` | Stats recalculadas, PS actuales conservados, habilidad nueva | Garchomp 0 EV 150/183 tras Tackle (33) → Mega 150/183, Atk 150→190, Def 115→135, SpA 100→140, SpD 105→115, Vel 122→112, Sand Veil→Sand Force; Dragon Claw hace 102 a Snorlax 0 EV (235→133) |
| `mega_intimidate` | La habilidad de la Mega dispara `Start` al mega | Manectric-Mega Intimidate: rival Atk −1; log `-ability ... Intimidate|boost`, `-unboost ... atk|1` |
| `mega_drought` | Clima de Mega activo antes del movimiento del mismo turno | Charizard-Mega-Y: `-weather|SunnyDay` antes de Flamethrower; daño con sol + burn |
| `mega_once_per_battle` | `megaUsed` por bando; segundo portador no puede Mega | Beedrill mega T1; entra Pidgeot@Pidgeotite: request `canMegaEvo:false`; `move 1 mega` → error `Pidgeot can't mega evolve` |
| `mega_rayquaza` (3) | Rayquaza: requiere Ascenso Draco y no cristal Z | con Ascenso Draco: `canMegaEvo:"Rayquaza-Mega"`, mega → Delta Stream; sin Ascenso Draco o con Normalium Z: `canMegaEvo:null`; con Z `canTera:null` y `canZMove` Breakneck Blitz |
| `mega_future_dragonite` | Megas Future del Dex 0.11.11 funcionan en gen9 | Dragonite@Dragoninite → Dragonite-Mega (`detailschange`/`-mega`), `canMegaEvo:true` inicial |
| `mega_blocks_tera` / `wrong_stone_allows_tera` | `item.zMove`/`canMegaEvo` bloquean Tera; piedra ajena no | Charizard@Charizardite X `canTera:null` y error al Tera; Mew@Normalium Z `canTera:null`; Pikachu@Charizardite X `canTera:"Electric"` y Tera funciona |
| `ultra_burst_necrozma` | Ultra Burst usa el carril Mega y desbloquea su Z | Necrozma-Dusk-Mane@Ultranecrozium Z `move 1 ultra` → `Necrozma-Ultra` (Neuroforce), `-burst`; `canZMove:["Light That Burns the Sky",null]`; Z hace 162 (185→23) |
| `primal_lead_weather` | Primal automático al entrar; clima extremo; sin Tera | Groudon@RedOrb entra como `groudonprimal` Desolate Land; Kyogre@BlueOrb `kyogreprimal` Primordial Sea; `canTera:null`; Origin Pulse falla por Desolate Land |
| `primal_into_stealth_rock` | Trampas usan tipo base antes de Primal | Groudon 175 PS entra con SR: 175→165 (10 = 0.5×/8), luego `detailschange`/`-primal` |
| `primal_does_not_use_mega_slot` | Primal no consume Mega | Groudon@RedOrb + Beedrill@Beedrillite: tras cambiar a Beedrill, `canMegaEvo:true` y mega funciona |
| `knockoff_megastone` | La piedra no se puede quitar a su portador | Knock Off a Charizard@Charizardite X: daño 39 (153→114) y objeto sigue `charizarditex` |
| `transform_cannot_mega` | Transform no otorga Mega (Ditto con piedra) | Ditto@Charizardite X Transform → Charizard; `canMegaEvo:false`, error `Ditto can't mega evolve` |

**Bloque Tera**

| Sonda | Qué demuestra | Dorado |
|---|---|---|
| `tera_stab_original` (3) | STAB Tera 2.0 si coincide con tipo original; 1.5 conservado si el movimiento es de otro tipo original | Charizard 252 SpA Flamethrower (roll 15) vs Snorlax 0 EV: sin Tera 64 (235→171); Tera Fire 86 (235→149); Tera Eléctrico 64 (235→171) |
| `tera_stab_new` (2) | STAB 1.5 de tipo Tera nuevo | Pikachu 252 SpA Ice Beam: sin Tera 28 (235→207); Tera Hielo 42 (235→193) |
| `tera_adaptability` (5) | Reglas de Adaptabilidad bajo Tera | Crawdaunt 252 Atk vs Snorlax: Crabhammer sin Tera 154 (235→81), Tera Agua 173 (235→62), Tera Acero 115 (235→120); Iron Head Tera Acero 124 (235→111); Iron Head sin Tera 62 (235→173) |
| `tera_defensive_types` (4) | Defensa = solo tipo Tera (2×, 0.5×, inmunidad) | Mew Surf 252 SpA vs Snorlax 252 PS (267): sin Tera 40 (267→227); Tera Fuego 80 (267→187); Tera Planta 20 (267→247); Thunderbolt vs Tera Tierra `-immune` (267/267) |
| `tera_grounded` (4+spikes) | Tera cambia `isGrounded` (Tierra/trampas) | Mew EQ 252 Atk: Pidgeot sin Tera inmune, Tera Normal 61 (158→97); Blastoise sin Tera 48 (154→106), Tera Volador inmune; Spikes 1 capa: Pidgeot Tera Normal al volver a entrar 158→139 (19), Blastoise 154→135 (19) |
| `tera_blast` (5) | Tipo/categoría/BP de Tera Blast; Stellar 100 BP y autodescenso; ×2 a objetivo Tera | Mew 252 SpA sin Tera 36 (235→199); Mew Tera Fuego 54 (235→181); Charizard 252 SpA Tera Fuego 76 (235→159); Mew 252 Atk Tera Acero 81 (235→154); Mew Tera Stellar 54 (235→181) y `atk/spa -1`; vs Snorlax Tera Normal 108 (235→127) |
| `tera_blast_physical_boost` | La categoría física usa stats con etapas (sin mods) | Mew 0 EV + Swords Dance (+2 Atk) → Tera Fuego Tera Blast físico 127 (235→108) |
| `tera_stellar_once_per_type` | Primera vez por tipo: STAB 2.0 / no-STAB 1.2; después 1.5 / 1.0; persiste al cambiar | Mew 252 SpA Tera Stellar vs Blissey 252/252 (362 PS): Swift 23 (362→339) y 19 (362→320); Psychic 56 (320→264) y 42 (264→222); Thunderbolt 34 (222→188) y 28 (188→160); tras cambiar y volver Swift 19 (160→141) |
| `tera_lowbp_boost` (2+prioridad+multihit) | BP < 60 sube a 60 si prioridad ≤0 y no multigolpe | Charizard Ember Tera Fuego 56 (235→179) vs sin Tera 28 (235→207); Quick Attack Mew Tera Normal 42 (235→193, sin boost); Fury Swipes 2×19 (235→216→197, sin boost) |
| `tera_persist_once` | Persiste al cambiar; una Tera por bando | Charizard Tera Fuego, cambia a Pikachu, `canTera:null` y error `Pikachu can't Terastallize`; al volver sigue Tera |
| `terapagos_tera_shift/tera_shell/tera_starstorm` | Tera Shift, Tera Shell, Teraform Zero, Terapagos-Stellar | ver §2.9 y P1-P3 (170→235 PS, limpia sol, Tera Starstorm 62 neutral / 124 vs Tera, Tera Shell 30 vs 60) |

**Bloque Z**

| Sonda | Qué demuestra | Dorado |
|---|---|---|
| `z_psychic_generic` (2) | Z dañino genérico: BP, tipo, PP del base, `zMoveUsed`, `-zpower` | Mew 252 SpA @ Psychium Z Psychic vs Snorlax: Shattered Psyche 175 BP 117 (235→118); Psychic normal 60 (235→175); PP base 16→15; `canZMove:null` tras usarlo; llamadas solo crítico/daño (sin precisión) |
| `z_splash` | Z de estado: `boost` +3 y `zMove` gastado | Mew@Normalium Z Splash → `atk +3 [zeffect]`, `canZMove:null` después |
| `z_swords_dance_clearnegative` | `clearnegativeboost` y luego efecto base | Mew Atk −1 por Growl → Z-Swords Dance: `-clearnegativeboost [zeffect]` y `-boost atk 2`; resultado final `atk:+2` |
| `z_parting_shot_healreplacement` | `healreplacement`, efecto base y cambio forzado | Snorlax 224/267 → Z-Parting Shot: `-activate healreplacement`, rival atk/spa −1, cambio forzado; al entrar Snorlax `-heal 267/267 [from] move: Parting Shot|[zeffect]` |
| `z_haze_heal` | `heal` a PS máximos y luego efecto base | Mew 176/207 → Z-Haze: `-heal 207/207 [zeffect]` y `-clearallboost` |
| `z_tailwind_crit2` | `crit2` = Focus Energy + efecto base | Mew Z-Tailwind: `-start ... move: Focus Energy [zeffect]`, `-sidestart Tailwind`, volátil `focusenergy` |
| `z_specific_snorlium` + control | Z específico reemplaza al base (sin recarga) | Snorlax 0 Atk @ Snorlium Z Giga Impact: Pulverizing Pancake 210 BP 132 (267→135), T2 Splash funciona; Giga Impact normal 90 BP 94 (267→173) y `mustrecharge` |
| `z_specific_requires_base_and_user` | `zMoveFrom`/`itemUser`/tipo de cristal | Snorlax@Snorlium Z sin Giga Impact: `canZMove:null`, error; Mew@Firium Z con Psychic: `canZMove:[null,"Inferno Overdrive"]`, `move 1 zmove` falla |
| `z_accuracy_true_vs_evasion` | Z dañino `accuracy:true` ignora evasión | Snorlax +3 evasión (3 Double Team); Z-Psychic acierta 117 sin tirada de precisión |
| `z_status_accuracy` | Z de estado conserva precisión base y aplica Z-Power antes | Mew Z-Sing con tirada 99: `-miss` pero `spe +1 [zeffect]` |
| `z_into_protect` | Z dañino atraviesa Protect al 25 % con `-zbroken` | Z-Psychic 117 → contra Protect 29 (235→206), `-zbroken`; (Max Strike 102 → 25, 267→242) |
| `z_status_into_protect` | Z de estado con flags.protect: Z-Power sí, efecto base no | Z-Parting Shot contra Protect: `healreplacement` activo, sin `-unboost`, sin cambio, usuario sigue en campo |
| `z_disabled_taunt_slot` | Z desde ranura deshabilitada si hay otra habilitada; Struggle si todas | Psychic deshabilitado por Disable → Z-Psychic funciona (207→90), Psychic normal falla; Taunt + Splash/Psychic → Z-Splash +3; Taunt + solo estados → no Z |
| `z_priority_zero` + control | Z dañino no conserva prioridad del base en la cola | Mew lento Extreme Speed (+2)+Normalium Z vs Pikachu rápido Quick Attack (+1): Pikachu primero (175→164) y luego Breakneck Blitz; control sin Z: Extreme Speed primero |
| `z_sheer_force` (4) | Sheer Force no boostea Z; sí el base | Nidoking 252 SpA Sludge Bomb Z: Sheer Force 105 = Poison Point 105 (235→130); Sludge Bomb normal: 70 (235→165) vs 54 (235→181) |
| `z_disable_fails_after_z` | Disable no fija un Z como `lastMove` | Tras Z-Psychic, Disable del rival falla (`-fail`) |

**Bloque Dynamax**

| Sonda | Qué demuestra | Dorado |
|---|---|---|
| `dyna_hp_duration` | PS ×2, 3 turnos, Max automático, PP del base, fin al 3.er turno | Snorlax 252 Atk Strength vs Snorlax 252/252 (267): Strength 63 (267→204); Dynamax PS 235→470; Max Strike 130 BP 102 (204→102), rival Vel −1; T3/T4 Max Strike; expira al final del 3.er turno (`dynamax:1,2,3` → `-end`) |
| `dyna_hp_rounding` | Fórmula exacta de PS y redondeo al expirar | T1 Tackle 43 → 192/235; Dynamax → 384/470; Tackle 43 → 341/470; T3/T4 Max Guard; al expirar `-heal 171/235` (`ceil(341*235/470)`) |
| `dyna_max_effects` | Efectos Max: boosts a aliados, caídas a rivales, clima/terreno, sin efecto si inmune | Max Knuckle 94 (267→173) + Atk +1; Max Airstream 86 (173→87) + Vel +1; Max Flare 91 (235→144) + Sunny Day, segundo Max Flare en sol 136 (144→8); Max Knuckle vs Gengar inmune → sin boost |
| `dyna_gmax_wildfire` + ticks | Selección G-Max por tipo, BP heredado, residual 4 turnos 1/6 | Charizard@G-Max Flamethrower → G-Max Wildfire 73 (267→194) + residual 44 (194→150) ×4 turnos (Blissey 362 PS: 298→238→178→118→58, `-sideend` tras T4); Air Slash → Max Airstream; Charizard sin flag → Max Flare |
| `dyna_gmax_steelsurge` | Trampa Acero de G-Max | Copperajah Iron Head → G-Max Steelsurge; Togekiss 160 PS entra: 40 de daño (120/160) (Acero 2× vs Hada) |
| `dyna_protect_maxguard` | Protect vs Max = 25 % + `-zbroken`; Max Guard bloquea todo; efectos Max sí pasan Protect | Max Strike 102 vs Protect → 25 (267→242), `-zbroken` y `-unboost spe`; Max Guard bloquea Max Strike (0 daño, `-activate move: Max Guard`); Max Flare a través de Protect pone sol |
| `dyna_choice_suppressed` | Choice: boost suprimido, lock ignorado y reiniciado tras Dynamax | Choice Band Snorlax Max Strike 102 = sin objeto 102 (vs Strength normal Choice Band 94 vs sin objeto 63); T2 Splash→Max Guard permitido; tras expirar el primer movimiento normal fija el lock (`strength(x)` en request siguiente) |
| `dyna_assaultvest_taunt` | Max Guard deshabilitado con AV o Taunt | request `maxguard(x)` en ambos; elegir Max Guard da error; con AV el SpD ×1.5 sigue |
| `dyna_flinch_block` | Inmune a flinch | Mew Air Slash (30 %, tirada 0) a Snorlax Dynamax: hace daño pero Snorlax usa Max Strike |
| `dyna_weight_ohko_fail` | Low Kick/Grass Knot/Heavy Slam/Heat Crash fallan vs Dynamax; OHKO inmune | `-fail ... Dynamax` en Low Kick/Heavy Slam, `-fail ... move: Grass Knot|[from] Dynamax`; Fissure `-immune ... [ohko]` |
| `dyna_removes_sub_torment_minimize` | Al activar quita Substitute, Torment y volátil Minimize; conserva boosts de evasión | Mew con Substitute+Minimize+Torment → Dynamax: `-end Substitute`, `-end Torment|[silent]`, sin volátil `minimize`, `boosts:{evasion:2}` se conserva |
| `dyna_switch_ends` | Cambio voluntario termina Dynamax y restaura PS | 427/470 → switch: `-end Dynamax`, `-heal 214/235`; no se puede volver a Dynamax (`You can only Dynamax once per battle`) |
| `dyna_roar_blocked` | No se puede forzar la salida | Mew Roar → `-block ... Dynamax`; sigue en campo |
| `dyna_cannot_dynamax` (3) | Zacian/Zacian-Crowned/Zamazenta/Zamazenta-Crowned/Eternatus/Eternatus-Eternamax, cristal Z, piedra Mega / canMegaEvo | Zacian `canDynamax:false`; Mew@Normalium Z `canDynamax:false`; Charizard@Charizardite X `canDynamax:false` |
| `dyna_shedinja` | Shedinja no duplica PS | Shedinja Dynamax: 1/1; Max Guard funciona; sigue 1/1 |
| `dyna_declared_while_asleep` | Dynamax se activa dormido, pierde turno y el contador avanza | Spore (sueño 4) T1; T2 `move 1 dynamax` dormido: 235→470 y `cant slp`; T3 `cant slp` (turns 2); T4 despierta, Max Strike, `-end Dynamax`, 235/235 |
| `dyna_gmax_chi_strike/other` | Efectos G-Max simples | Max Chi Strike: volátil `gmaxchistrike` capas 1..3 (crit +capas); G-Max Befuddle/Stun Shock consumen `random(3)`/`random(2)`; G-Max Finale cura maxPS/6; G-Max Malodor envenena; etc. |

**Bloque Cell Zero (tests propios, sin oráculo Showdown)**

| Prueba | Qué demuestra |
|---|---|
| `cz_mega_blocks_dynamax` | Tras `SetMegaChoice`+Step (Mega), `CanDynamax` false para el bando; y tras Dynamax, `CanMegaEvolve` false |
| `cz_tera_blocks_dynamax_same_mon` | `SetTeraChoice`+Step → `CanDynamax` false en ese Pokémon; `SetDynamaxChoice`+Step → `CanTerastallize` false en ese Pokémon; otro Pokémon del bando sí puede Tera/Dynamax (si no se gastó el cupo) |
| `cz_z_tera_items` | Mismo Pokémon no puede Tera+Z; Z-crystal bloquea Tera/Dynamax |
| `cz_one_each_per_side` | 1 Mega o Dynamax, 1 Tera y 1 Z por bando; segundo intento falla |

### 7.2 Tests C++ propuestos (`game/tools/core_tests/tests.cpp`)

Convención: usar `ScriptedRng` con las colas de tiradas de las sondas; evitar empates de velocidad o contar `Random(2)`. Nombres sugeridos y aserciones mínimas (los números son los dorados §7.4; construir los equipos con `InitBattlePokemon`/`Start` y usar `Battle::Set*Choice` + `ChooseMove` + `Step`):

1. **`m1k_mega_stats_hp`**: Garchomp 0 EV @ Garchompite vs Snorlax 252 Atk Tackle (roll: acc 0, crit 23, dmg 15): T1 Tackle 33 (hp 150/183); T2 Mega + Dragon Claw: `speciesId=="garchompmega"`, `abilityId=="sandforce"`, stats {190,135,140,115,112}, `hp==150`, `stats[StatHp]==183`, `itemId=="garchompite"`, `megad=true`, `megaUsed[0]=true`; daño 102 a Snorlax (hp 133/235); evento `Mega`/`FormeChange` emitido.
2. **`m1k_mega_speed_and_once`**: Beedrill 0 EV @ Beedrillite vs Mew ambos Splash: con mega, log/eventos `MoveUsed` de p1 antes que p2; sin mega al revés; segundo Pokémon con piedra no puede Mega (`CanMegaEvolve(0)==false` tras usar).
3. **`m1k_mega_ability_start`**: Manectric @ Manectite vs Snorlax: tras Mega, `Get(1).boosts[StatAtk]==-1`, `abilityId=="intimidate"`, `ApplyAbilityStart` invocado. Charizard@Charizardite Y: `weather==Weather::Sun` tras Mega (Drought) antes del movimiento.
4. **`m1k_primal_and_hazards`**: Groudon@RedOrb entra con SR en su lado (side 1): hp 175→165 (tipo base Tierra); `speciesId=="groudonprimal"`, `primal=true`, `abilityId=="desolateland"`, `CanTerastallize==false`; Beedrill del mismo bando sigue pudiendo Mega (`CanMegaEvolve==true`).
5. **`m1k_tera_stab_and_defense`**: Charizard 252 SpA Flamethrower vs Snorlax: sin Tera 64, Tera Fire 86, Tera Eléctrico 64; Mew Surf vs Snorlax 252 PS: sin Tera 40, Tera Fuego 80, Tera Planta 20; Thunderbolt vs Tera Tierra inmune (sin daño).
6. **`m1k_tera_adaptability`**: Crawdaunt 252 Atk: Crabhammer sin Tera 154, Tera Agua 173, Tera Acero 115; Iron Head Tera Acero 124 (y sin Tera 62).
7. **`m1k_tera_grounded_hazards`**: Mew EQ vs Pidgeot Tera Normal 61 (sin Tera inmune); Blastoise Tera Flying inmune; Pidgeot Tera Normal entra con 1 capa Spikes: 158→139.
8. **`m1k_tera_blast`**: Mew 252 SpA: sin Tera 36; Tera Fuego 54; Charizard 252 SpA Tera Fuego 76; Mew 252 Atk Tera Acero 81 (categoría Physical); Mew Tera Stellar 54 + `boosts[atk]==-1 && boosts[spa]==-1`; vs Snorlax Tera Normal 108; tras Swords Dance (+2 Atk) Mew Tera Fuego Tera Blast 127 (Physical).
9. **`m1k_tera_stellar_once`**: Mew 252 SpA Tera Stellar vs Blissey 252/252: Swift 23→19; Psychic 56→42; Thunderbolt 34→28; cambiar a Pikachu y volver; Swift 19; `stellarBoosted` con Normal/Psíquico/Eléctrico (3 bits) y persistente; `teraUsed[0]==true`.
10. **`m1k_tera_lowbp`**: Charizard Ember Tera Fuego 56 vs sin Tera 28; Mew Tera Normal Quick Attack 42; Fury Swipes 2×19; (multi-golpe/prioridad sin boost).
11. **`m1k_tera_forms_persist_and_once`**: Charizard Tera Fuego, cambia a Pikachu (`CanTerastallize(0)==false`), vuelve: sigue `terastallized` y `teraTypeActive=="fire"`; segundo intento Tera del bando rechazado (`SetTeraChoice` false).
12. **`m1k_z_generic_shattered_psyche`**: Mew 252 SpA @ Psychium Z Psychic vs Snorlax: Shattered Psyche 117 (235→118), pp de Psychic −1, `zMoveUsed[0]==true`, `CanZMove` false después; Psychic normal 60.
13. **`m1k_z_status_effects`**: Z-Splash +3 Atk; Z-Swords Dance (Atk −1 → +2, evento ClearNegativeBoost); Z-Haze 176→207 + limpia boosts; Z-Tailwind: focusenergy + sidecondition tailwind; Z-Parting Shot: `healreplacement`, −1 Atk/SpA, cambio forzado, reemplazo curado 224→267. Z-Sing fallo de precisión: `spe+1` igualmente.
14. **`m1k_z_specific_and_protect`**: Snorlax@Snorlium Z Giga Impact: Pulverizing Pancake 132 (267→135) y sin `mustrecharge` (T2 Splash); Z-Psychic contra Protect: 29, evento `ZBroken`; Z-Parting Shot contra Protect: `healreplacement` sí, sin `unboost`, sin cambio.
15. **`m1k_z_priority_and_disabled`**: Extreme Speed+Normalium Z de Mew lento vs Pikachu Quick Attack: Pikachu primero; Psychic deshabilitado por Disable: Z-Psychic funciona, Psychic normal falla; Taunt con Splash+Psychic: Z-Splash funciona.
16. **`m1k_maxmove_damage_duration_hp`**: Snorlax 252 Atk Strength vs Snorlax 252/252: Strength 63, Max Strike 102, PS 235→470, `dynamaxTurns` 1/2/3 y fin al 3.er turno, `stats[StatHp]` restaurado; `dynamaxUsed[0]==true`.
17. **`m1k_dyna_hp_rounding`**: 235→192 → Dynamax 384/470 → Tackle → 341/470 → expira 171/235.
18. **`m1k_max_effects_and_gmax`**: Max Knuckle 94 + Atk+1; Max Airstream 86 + Vel+1; Max Flare 91 + Sun (siguiente Max Flare 136); Charizard G-Max Wildfire 73 + residual 44 ×4; Air Slash→Max Airstream; sin flag→Max Flare; G-Max Steelsurge: Togekiss 160→120.
19. **`m1k_maxguard_and_protect`**: Max Guard bloquea Max Strike (0 daño, sin ZBroken); Protect vs Max Strike: 25 + `ZBroken` + `-unboost spe`; Max Knuckle vs Gengar inmune: sin boost.
20. **`m1k_dyna_items_abilities`**: Choice Band Max Strike 102 = sin objeto (vs Strength normal 94/63); lock de Choice ignorado en Dynamax (Splash→Max Guard), primer movimiento normal tras expirar vuelve a bloquear; Assault Vest/Taunt: `GetMaxMove(...,"maxguard")` inválido / `SetDynamaxChoice`+Max Guard rechazado; flinch bloqueado; Low Kick/Heavy Slam/Grass Knot/Heat Crash fallan vs Dynamax; Roar bloqueado; cambio voluntario termina y restaura PS (427→214); Shedinja 1/1.
21. **`m1k_dyna_sleep_and_gmax_chi`**: Dynamax declarado dormido activa, pierde turno, expira a los 3 turnos; G-Max Chi Strike capas 1..3; G-Max Befuddle/Stun Shock RNG; G-Max Finale cura maxPS/6.
22. **`m1k_cellzero_exclusions`**: Mega bloquea Dynamax en el bando y viceversa; Tera y Dynamax no coexisten en el mismo Pokémon; Z-crystal bloquea Tera/Dynamax; cupos por bando; `SetMegaChoice`/`SetTeraChoice`/`SetDynamaxChoice`/`SetZMoveChoice` devuelven false si no procede.
23. **`m1k_data_validation`** (en `check_data.mjs`/test de carga): 97 megas (`isMega`), 2 primigenias, 92 objetos `megaStone` normalizados, 41 especies con `canGigantamax`, 6 `cannotDynamax`, 35 cristales Z con `itemUser`, 594 movimientos con `maxMovePower>0`, `moves.json` con `zMove` 829, `terapagosterastal` etc. con `battleOnly`.
24. **`m1k_serialization_roundtrip`** (con M1n): estado con Mega activa + Dynamax en curso (`dynamaxTurns=2`, `stats[StatHp]` doblado, `baseMaxHp`), Tera Stellar con `stellarBoosted`, `zMoveUsed`, G-Max side condition, `healreplacement`, `pendingGimmick`; serializar/restaurar y comparar campos/Step siguiente.

### 7.3 Priorización (MVP y fuera de la primera implementación)

| Corte | Contenido | Dependencias |
|---|---|---|
| **K1 (MVP‑1)** | Mega clásica/Future + Rayquaza + Ultra Burst + Primal (sin climas extremos o con ellos si ya están) + API/estado/datos Mega; Tera completa (tipos, STAB, Adaptabilidad, Stellar, Tera Blast, grounded, Tera Starstorm básico/terapagos fuera) | `battle-utils` de tipos actuales; `RunFormeChange`; eventos; datos `isMega/isPrimal/requiredItem/requiredMove/changesFrom/megaStone ids` |
| **K2 (MVP‑2)** | Z-movimientos: genéricos dañinos/estado, los 17 específicos (efectos simples), `runZPower`, interacción Protect (25 %), prioridad 0, PP/zMoveUsed, `itemUser`/`zMove` en datos | `CalcDamageEx` con STAB Tera; Protect/M1l para bloqueo de Z de estado; M1l `stall` si se prueba con escudos |
| **K3 (MVP‑3)** | Dynamax: PS/duración/expiración/cambio/roar/flinch/peso/OHKO, Max moves (sin terreno), efectos Max de boosts/clima, Max Guard, Choice/AV/Taunt, G-Max simples (stat/estado/side-conditions) | `stall` (M1l) para Max Guard; Protect (M1l) para 25 %; side conditions; `maxMovePower` en datos; `canGigantamax/cannotDynamax` |
| **K4 (MVP‑4)** | Reglas Cell Zero de exclusión y cupos, serialización, tests de integración, actualización README/probe | K1-K3 |
| **K5 (fase 2)** | Terrenos + Max Lightning/Mindstorm/Overgrowth/Starfall; pantallas (Aurora Veil/G-Max Resonance); Gravedad (G-Max Gravitas); `partiallytrapped` (Centiferno/Sandblast); Attract (Cuddle); Yawn (Snooze); bayas/lastItem (Replenish); PP de rival (Depletion); Torment/trapped (Meltdown/Terror); Tera Shell/Tera Shift/Teraform Zero/Terapagos-Stellar; Ogerpon-Tera/Embody Aspect; climas extremos (Desolate Land/Primordial Sea/Delta Stream) si no entraron en K1; G-Max Wind Rage completo (pantallas/terreno) | M1l/M1j (terreno, pantallas, pseudo-climas, volátiles), habilidades/objetos |
| **Fuera / documentar** | Terapagos/Ogerpon si no se hace K5; G-Max Befuddle/Stun Shock RNG exacto de `sample`; `Guardian of Alola` si no se modelan `damageCallback`; combos Tera+Z/Mega+Tera/Dynamax+Tera (rechazados en §5); Dobles/Triples (M1m: ampliar `slot`, cupos por bando/aliado, G-Max a todos los rivales, Max moves a `adjacentFoe`, ayuda `alliesAndSelf`, etc.) | — |

### 7.4 Resumen de números dorados (para copiar a tests)

Todos con `Snorlax L50 0 EV 235 PS / Def 85 / SpD 130` salvo indicación; “daño” = PS que pierde el objetivo; roll de daño 15 (máximo) y sin crítico salvo indicación. `Snorlax 252 PS/252 Def` = 267 PS / Def 117; `Blissey 252 PS/252 SpD` = 362 PS / SpD 187.

| Bloque | Escenario | Daño / resultado |
|---|---|---|
| Mega | Beedrill 0 EV ↔ Mew orden con/sin Mega | con Mega: Beedrill-Mega (Vel 165) antes que Mew (120); sin Mega: Mew antes |
| Mega | Garchomp 0 EV Tackle 252 Atk Snorlax → 150/183; Mega → Dragon Claw | Tackle 33; stats Mega 190/135/140/115/112; Dragon Claw 102 a Snorlax 0 EV (235→133) |
| Mega | Manectric-Mega | rival Atk −1 (Intimidate) |
| Primal | Groudon@RedOrb con SR (175 PS) | 10 de SR (→165); Desolate Land; no Tera; no gasta Mega |
| Tera | Charizard 252 SpA Flamethrower | sin Tera 64; Tera Fire 86; Tera Eléctrico 64 |
| Tera | Pikachu 252 SpA Ice Beam | sin Tera 28; Tera Hielo 42 |
| Tera | Crawdaunt 252 Atk Adaptabilidad | Crabhammer 154 / Tera Agua 173 / Tera Acero 115; Iron Head Tera Acero 124 / sin Tera 62 |
| Tera | Mew 252 SpA Surf vs Snorlax 252 PS | sin Tera 40; Tera Fuego 80; Tera Planta 20; Thunderbolt vs Tera Tierra inmune |
| Tera | Mew 252 Atk EQ | Pidgeot sin Tera inmune / Tera Normal 61; Blastoise sin Tera 48 / Tera Flying inmune; Pidgeot Tera Normal + Spikes 19 |
| Tera | Tera Blast (Mew 252 SpA) | sin Tera 36; Tera Fuego 54; Charizard Tera Fuego 76; Mew 252 Atk Tera Acero 81; Stellar 54 (y atk/spa −1); Stellar vs Tera Normal 108; Mew +2 Atk Tera Fuego 127 |
| Tera | Mew Tera Stellar vs Blissey 252/252 | Swift 23→19; Psychic 56→42; Thunderbolt 34→28; tras cambiar y volver Swift 19 |
| Tera | Charizard Ember | Tera Fuego 56; sin Tera 28; Quick Attack Tera Normal 42; Fury Swipes 2×19 |
| Z | Mew 252 SpA @Psychium Z Psychic | Z 117 (235→118); normal 60 (235→175); PP 16→15; `canZMove:null` |
| Z | Snorlium Z Snorlax 0 Atk Giga Impact vs Snorlax 252/252 | Pancake 132 (267→135), sin recarga; Giga Impact normal 94 (267→173) + mustrecharge |
| Z | Z-Splash / Z-Swords Dance / Z-Haze / Z-Tailwind | +3 Atk; −1→+2 Atk; 176→207 PS + clear boosts; Focus Energy + Tailwind |
| Z | Z-Parting Shot | healreplacement; 224/267 → 267/267 al entrar; −1 Atk/SpA rival; cambia |
| Z | Z-Psychic vs Protect / Z-Parting Shot vs Protect | 29 + `-zbroken`; healreplacement sí, sin debuffs ni cambio |
| Z | Z-Sing fallo (roll 99) | `-miss` + Spe +1 [zeffect] |
| Z | Extreme Speed+Z vs Pikachu Quick Attack | Pikachu primero (175→164), luego Breakneck Blitz KO |
| Z | Nidoking Sheer Force vs Poison Point (Sludge Bomb Z / normal) | Z 105 = 105 (235→130); normal 70 vs 54 (235→165 / 181) |
| Dynamax | Snorlax 252 Atk Strength vs Snorlax 252/252 | Strength 63 (267→204); Dynamax 235→470 PS; Max Strike 102 (204→102), velocidad rival −1; 3 turnos |
| Dynamax | PS rounding | 235→192 → 384/470 → 341/470 → al expirar 171/235 |
| Dynamax | Charizard 252 SpA Max Flare | 91 (235→144) + Sunny Day; siguiente en sol 136 (144→8) |
| Dynamax | G-Max Wildfire (Charizard) vs Snorlax/Blissey | 73 (267→194) + residual 44 ×4 turnos (Blissey 362→298→238→178→118→58) |
| Dynamax | Protect vs Max Strike / Max Guard / G-Max Steelsurge | 25 (267→242) + `-zbroken` + −1 Vel; 0 daño con `-activate Max Guard`; Togekiss 160→120 (40) |
| Dynamax | Choice Band vs no item Max Strike / Strength | Max Strike 102 = 102; Strength con CB 94 vs sin CB 63 |
| Dynamax | Cambio voluntario con Dynamax (427/470) | `-end Dynamax`, `-heal 214/235` |
| Dynamax | Shedinja Dynamax | 1/1 sin cambio |

---

## 8. Riesgos y dependencias

1. **Dependencias de otras specs (orden de implementación):**
   - **M1l-a (Protect/Sustituto/`stall`)** es necesaria para Max Guard, para el bloqueo de Z de estado y para las sondas de 25 % (`bypassProtect`). Sin ella, K2/K3 pueden implementar solo daño/Z de estado autoobjetivo y dejar Protect/Max Guard fuera de tests hasta M1l-a.
   - **M1l-b (Taunt, Encore, Disable, Torment, Yawn, trapping, etc.)** para todas las interacciones de §4.7 y §3.5 y G-Max Terror/Meltdown/Snooze; el motor actual no tiene esos volátiles.
   - **M1j/M1l (terrenos, pantallas, Gravedad, `partiallytrapped`, Attract, bayas/lastItem)** para Max Lightning/Mindstorm/Overgrowth/Starfall, G-Max Resonance/Wind Rage/Gravitas/Centiferno/Sandblast/Cuddle/Replenish/Depletion.
   - **Climas extremos (Desolate Land, Primordial Sea, Delta Stream)**: el enum `Weather` actual solo tiene `None, Sun, Rain, Sand, Snow, Hail`. Sin ellos, Primal Groudon/Kyogre y Mega Rayquaza quedan con su cambio de forma/stats/habilidad pero sin el clima extremo (y sus interacciones: bloquear movimientos de Agua/Fuego, ×1.5 al tipo afín, Delta Stream neutralizando debilidades de Volador). Decidir si entran en K1 o K5; es un bloque autocontenido (efectos en `CalcDamage`, `ResolveAction` inmunidad/Fire/Water fail, `SetWeather`).
   - **M1n (serialización)**: añadir campos nuevos al snapshot (lista §6.7).
2. **Dobles/triples (M1m):** la API usa `slot = 0`; en dobles: `megaUsed/dynamaxUsed/teraUsed/zMoveUsed` son por bando (Showdown `allySide` comparte `dynamaxUsed`), las acciones de gimmick se ordenan por velocidad entre los 4 activos, Max moves tienen `target` `adjacentFoe` y efectos “aliados+usuario” (`alliesAndSelf`, en dobles 2) / “rivales” (`foes`, ambos rivales), G-Max Wildfire daña a todos los rivales del lado y las side conditions son por lado; Max Guard protege solo al usuario; `healreplacement` es slot condition por posición; los boosts de Max Knuckle/Airstream/etc. aplican a aliados adyacentes + usuario; la reducción por spread (0.75) de Max moves de un solo objetivo no aplica (target adjacentFoe). No implementar Dobles aquí, pero no cerrar la API (parámetro `slot`, arrays por slot en `SideConds`, `healreplacement[slots]`).
3. **Datos y mantenimiento de Showdown:**
   - Showdown 0.11.11 incluye **megas Future (Legends Z-A)** y `gen >= 9` en `canMegaEvo`; si el proyecto actualiza Showdown, pueden aparecer más megas/cambios de BP (`maxMovePower`), y las claves de `megaStone`/`itemUser` cambian con las formas. `build_data.mjs` debe normalizar ids y `check_data.mjs` validar conteos (97/2/92/41/6/35/594).
   - `maxMovePower` es dato por movimiento; un valor 0 en un movimiento dañino no-Z no-Max rompería `GetMaxMove` (validar en `check_data`; fallback de emergencia 90 o error).
   - Divergencia Gen9 vs Gen8 en `maxMovePower` de 4 movimientos (`grassyglide`, `hiddenpower`, `lusterpurge`, `mistball`): documentar que se usan valores Gen 9; si se quiere paridad literal con `gen8customgame`, habría que usar el override de `mods/gen8/moves.js` para esos 4.
   - `species.json` actual tiene 34 formas `*gmax` (peso 0) y formas `*tera` de Ogerpon/Terapagos sin `battleOnly`; el team builder/validación debe excluirlas como especie seleccionable (o marcarlas con `battleOnly`), y no confundirlas con la especie base + flag `gigantamax`.
   - `species.abilities` guarda nombres EN, `BattlePokemon.abilityId` ids; para Mega/Primal/Tera-formas hay que normalizar el nombre de la habilidad nueva a id (`ToId`) o exportar `abilityIds`.
4. **RNG y paridad:** Showdown consume tiradas extra por `speedSort`/`PRNG.shuffle` en empates de velocidad de acciones **y** de handlers de eventos (dos Pokémon con la misma velocidad, p. ej. dos Snorlax, generan `random(0,2)`/`random(1,3)` en cada eachEvent/residual). El motor no las replica (convención M1i/M1l); las sondas deben usar velocidades distintas o documentar `calls` con esas tiradas. Las tiradas propias de M1k: `stall` (`Random(counter)` en Protect/Max Guard consecutivos), G-Max Befuddle (`random(3)` por rival), G-Max Stun Shock (`random(2)` por rival), G-Max Snooze (`randomChance(1,2)`), G-Max Replenish (`randomChance(1,2)`), `partiallytrapped` duración (`random(5,7)`), confusión de G-Max Smite/Gold Rush (`random(2,6)` como Confuse Ray), y `Random(2)` de desempate de gimmicks si hay empate. No hay tiradas de precisión en Max/Z dañinos (accuracy true) ni tiradas de crítico/daño adicionales por ser gimmick.
5. **Interacciones no verificadas con sonda (marcar y probar antes de dar por buenas):** Z-move contra Sustituto/Disguise; Mega/Ultra con Transform de un Pokémon que ya podía Mega; orden exacto de `healreplacement` frente a trampas; G-Max Wind Rage/Resonance/Gravitas/Depletion/Replenish/Meltdown/Terror/Centiferno/Sandblast/Cuddle/Snooze en batalla real (efectos leídos de código, no todos probados); `canZMove` con Encore (código sugiere que el Z se ofrece desde la ranura encorada); `maxMoveDisabled` con Belch/Stuff Cheeks (fuentes de “disabled” incluidas en `canCauseStruggle`); interacción G-Max con Tera (no coexisten en Cell Zero; en gen8 no hay Tera); re-sorte de velocidad cuando hay Mega + Dynamax + Tera el mismo turno (código: 104, 105, 106, y re-sort tras 105/106 si siguiente es move).
6. **Riesgos de diseño/API:** `Battle::Step` actual calcula prioridad/velocidad en la fase 2 (después de cambios); hay que mover ese cálculo después de la fase de gimmicks para que la velocidad Mega cuente (si no, M1 fallaría). `Choice` es privado; `SetXChoice` debe convivir con `ChooseMove`/`ChooseSwitch` en cualquier orden y limpiarse en `Step`. `stats[StatHp]` se usa como máximo en todo el motor (bayas, Restos, trampas, `CalcDamage`, etc.): al duplicar PS en Dynamax, todos esos usos deben ver el máximo doblado (correcto) y las curaciones/daños porcentuales se calculan sobre `stats[StatHp]` doblado (como Showdown: `baseMaxhp` solo se usa en algunos efectos como G-Max residual (`baseMaxhp/6`), `getUndynamaxedHP`, `substitute`? Sustituto no se puede tener en Dynamax; `rest`? no; curar `Heal` de G-Max Finale usa `maxhp` doblado (`pokemon.maxhp/6`), correcto). Revisar `TrySitrus` (50 % de PS máximos doblados), `ApplyEndOfTurn` (Restos /16 doblado) y `CalcDamage` (nada especial de PS salvo Multiscale: `defender.hp >= defender.stats[StatHp]` con máximo doblado → correcto).
7. **Volumen de datos/UI:** la UI necesitará botones/estados para declarar Mega/Tera(tipo)/Z/Dynamax/Max Guard/G-Max; el core expone `CanX/GetZMove/GetMaxMove/SetXChoice`. En PvE la IA debe usar los mismos `SetXChoice` (sin trampas). El equipo de datos debe incluir `canGigantamax`, `battleOnly`, etc. y el lanzador de pruebas/validación debe impedir elegir formas `*gmax`/`*tera` como especie base.

---

## 9. Anexos rápidos

### 9.1 Ficheros y funciones de Showdown citadas (índice)

- `dist/sim/battle.js`: `checkMoveBypassesProtect` (1073-1081), `skillSwap` (1082-1111), `endTurn` (1336-1487), `getActionSpeed` (2145-2182), `runAction` (2183-2411), `commitChoices` (2471-2492).
- `dist/sim/battle-queue.js`: `resolveAction` (70-172), `insertChoice` (255-286), `sort` (298-301).
- `dist/sim/battle-actions.js`: `MAX_MOVES`/`Z_MOVES` (28-68), `runMove` (202-306), `useMoveInner` (324-465), `trySpreadMoveHit` (467-519), `hitStepAccuracy` (586-645), `hitStepMoveHitLoop` (746-882), `spreadMoveHit` (883-969), `runMoveEffects` (996-1116), `selfDrops` (1117-1132), `secondaries` (1133-1146), `getZMove` (1186-1206), `getActiveZMove` (1207-1228), `canZMove` (1229-1257), `getMaxMove` (1258-1267), `getActiveMaxMove` (1268-1287), `runZPower` (1288-1327), `getDamage` (1351-1450), `modifyDamage` (1451-1526), `canMegaEvo` (1546-1558), `canUltraBurst` (1559-1564), `runMegaEvo` (1565-1579), `canTerastallize` (1580-1585), `terastallize` (1586-1617).
- `dist/sim/pokemon.js`: constructor (100-255), `getUndynamaxedHP` (435-441), `getMoves` (622-695), `maxMoveDisabled` (696-701), `getDynamaxRequest` (702-727), `getMoveRequestData` (728-784), `transform` (895-979), `setSpecies` (985-1013), `formeChange` (1019-1074), `updateMaxHp` (1075-1083), `clearVolatile` (1084-1129), `setAbility` (1427-1461), `setType`/`addType` (1564-1584), `getTypes` (1585-1593), `isGrounded` (1594-1605), `runEffectiveness` (1642-1664), `runImmunity` (1666-1694).
- `dist/sim/side.js`: `dynamaxUsed`/`canDynamaxNow` (101, 139-143), `chooseMove` (340-597), `updateDisabledRequest` (598-651), opciones de elección mega/zmove/ultra/dynamax/terastallize (917-955).
- `dist/data/conditions.js`: `dynamax` (748-797), `choicelock` (333-368), `stall` (439-460), `healreplacement` (424-438), `partiallytrapped` (242-271).
- `dist/data/moves.js`: Max/G-Max (`maxstrike` 11491-11513, `maxflare` 11111-11131, `maxguard` 11176-11249, `gmaxwildfire` 7512 y `condition` embebida), `terablast` (19230-19265), `terastarstorm` (19266-19290), `disable` (3709-3770), `encore` (4784-4840), `taunt` (19002-…), `protect` (14017-…), `substitute` (18335-…), `torment` (19726-…).
- `dist/data/items.js`: `blueorb` (597-615), `redorb` (5163-5178), `ultranecroziumz` (7400-…), `choiceband`/`choicescarf`/`choicespecs` (973-1043), `assaultvest` (330-…), `lifeorb` (3405-…), piedras Mega (p. ej. `blastoisinite` 573-584).
- `dist/data/abilities.js`: `adaptability` (32-45), `gorillatactics` (1634-1674), `teraformzero` (4886-4899), `terashell` (4900-4906), `terashift` (4907-4920), `liquidvoice` (2390-2396), `innardsout` (2114-2120).
- `dist/data/mods/gen8/moves.js`: stubs/overrides de G-Max (219-347) y `maxMove` de movimientos concretos.

### 9.2 Divergencias Cell Zero vs Showdown (resumen para README)

1. Exclusión Mega ↔ Dynamax por bando (regla Cell Zero, §6.4 del diseño); Primal no consume Mega.
2. Prohibido Tera+Dynamax en el mismo Pokémon (decisión §5.2).
3. Tera elige tipo al usarla (`SetTeraChoice`), en Showdown viene fijado en el set.
4. `maxMovePower` se toma de datos Gen 9 (4 movimientos difieren de gen8).
5. Dinamax habilitado en el motor con datos Gen 9 (no existe en gen9 de Showdown); el oráculo de Dynamax es `gen8customgame`.
6. Primal/Ultra/Mega calculados como `megaFormId` cacheado al iniciar batalla (equivalente a `canMegaEvo` cacheado de Showdown); Transform no otorga Mega.
7. RNG: sin tiradas extra de `PRNG.shuffle` por empates de handlers (convención del motor); `Random(2)` para empates de acciones.

