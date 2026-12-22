# Dobles y triples en CellZeroCore (M1m) — especificación de reglas y refactor

- **Fecha:** 22/12/2026
- **Estado:** especificación para implementar (no se ha tocado código del motor)
- **Oráculo:** `pokemon-showdown@0.11.11` en `C:\Users\Javier\AppData\Local\Temp\opencode\sd_cache\node_modules\pokemon-showdown`
- **Motor actual:** `game/CellZero/Source/CellZeroCore/CcBattle.h/.cpp` (single activo por bando, 78 tests / 1.311 comprobaciones en verde; ejecutado con `game/tools/core_tests/build.ps1` el 22/12/2026).
- **Diseño previo:** `docs/superpowers/specs/2026-12-21-motor-combate-design.md` (§6.4 formatos, M4 dobles y triples) y `game/CellZero/README.md`.

> Convenciones de este documento: `ruta:línea` se refiere a ficheros de `dist/` de Showdown 0.11.11 salvo que se diga otra cosa. «Verificado» = reproducido ejecutando Showdown real con una sonda en Node (scripts temporales en `%TEMP%\opencode`: `dharness.cjs`, `dtest*.cjs`, `dtable.cjs`, `dfmt.cjs`). Los «dorados» son salidas reales de Showdown 0.11.11 con la cola de RNG guionizada; al final de cada uno se indica la cola bruta (`raw % from` para `random(from)`), que es exactamente lo que consume `ScriptedRng` de CellZeroCore.

---

## 0. Resumen ejecutivo (decisiones que hay que tomar ya)

1. **Formatos oráculo.**
   - Dobles: **`gen9doublescustomgame`** (`gameType: "doubles"`, `mod: gen9`, sin cláusulas; misma familia que el `gen9customgame` que ya usa `probe.cjs`). `gen9nationaldexdoubles` existe (`gameType: doubles`, `NatDex Mod`, `Standard Doubles`, `Evasion Abilities Clause`) pero añade cláusulas; sirve como referencia de sabor «National Dex», no para sondas de mecánica pura.
   - Triples: **no existe formato de triples en Gen 7+**. Showdown 0.11.11 solo trae **`gen6triplescustomgame`** (`gameType: "triples"`, `mod: gen6`) y **`gen5triplescustomgame`** (`mod: gen5`). El oráculo de triples es `gen6triplescustomgame` (último con triples). En Cell Zero, triples = **reglas de apuntado/posición/cambio de sitio de Gen 6 + mecánicas de Gen 9**; las sondas de triples solo deben comparar mecánicas comunes a Gen 6 y Gen 9 (o tener en cuenta crítico 1/16, etc., que en Gen 6 difieren).
2. **Ranuras.** `activePerHalf = 1/2/3` según formato (`battle.js:101`). En Showdown las ranuras son índices 0..N-1 y se muestran como `p1a`, `p1b`, `p1c` (y `p2a…`); `p1a` = posición 0, `p1b` = 1, `p1c` = 2. En dobles/triples el **orden del equipo** (Team Preview o lista) fija qué Pokémon ocupa cada ranura inicial (los N primeros vivos); un cambio voluntario o reemplazo mete al entrante **en la misma ranura** del saliente.
3. **Objetivos.** Solo `normal`, `any`, `adjacentAlly`, `adjacentAllyOrSelf`, `adjacentFoe` son elegibles por el jugador (`battle-actions.js:25 CHOOSABLE_TARGETS`). La validez posicional es `validTargetLoc` (`battle.js:1979-2006`): en **dobles todo es adyacente a todo** (salvo a sí mismo); en **triples** la adyacencia es |pos−pos|==1 dentro del lado y `|posA + posB + 1 − 3| <= 1` entre lados. `any` **no exige adyacencia en triples** (permite objetivo a cualquier otra ranura activa, aliada o rival; verificado).
4. **Spread ×0.75.** `move.spreadHit = true` syss `targets.length > 1 && !move.smartTarget` sobre la **lista inicial** de objetivos vivos de `getMoveTargets` (`battle-actions.js:468`). En `modifyDamage` (`battle-actions.js:1451-1526`), tras `baseDamage += 2` y **antes** de clima/crítico/randomizer/STAB/tipos/quemadura/`ModifyDamage`, se aplica `modify(baseDamage, 0.75)` (en freeforall 0.5; CellZero no usa freeforall). Se aplica **por objetivo y por golpe** aunque luego ese objetivo sea inmune (Levitate, Telepatía, tipo) o esté protegido; si la lista inicial tenía 2+ objetivos, el modificador se aplica aunque solo quede 1 objetivo dañado (verificado). **No** se aplica a movimientos de estado (aunque lleven `[spread]` en el log), ni a daño fijo (`damage: "level"`, `damage: N`), ni a `smartTarget` (Dragon Darts).
5. **Daño a aliados.** `allAdjacent` (Earthquake, Surf, Discharge, Bulldoze, Lava Plume, Sludge Wave, Explosion, Self-Destruct, Misty Explosion, Parabolic Charge, Sparkling Aria, Boomburst, Brutal Swing, Petal Blizzard, Searing Shot, Magnitude, Synchronoise, Teeter Dance, Corrosive Gas) incluye a los aliados adyacentes vivos en `targets`, y estos reciben daño/efectos con el ×0.75 como cualquier objetivo. Telepathy inmuniza al aliado en `TryHit`; Levitate/tipo Volador inmunizan a Tierra; el resto sí recibe daño (y puede debilitarse; `timesAttacked` sube también por golpes aliados; `hitByFoeThisTurn`/Avalanche/Revenge solo deben contar fuentes rivales).
6. **Orden de acciones.** Tabla de `order` (`battle-queue.js:77-95`): `instaswitch=3`, `runSwitch=101`, `switch=103`, `megaEvo=104`, `runDynamax=105`, `terastallize=106`, `priorityChargeMove=107`, `shift` y `move` y `event` = 200, `residual=300`. Dentro de mismo `order`: `priority` (del movimiento, tras `ModifyPriority`) desc, `speed` desc, `subOrder` asc, `effectOrder` asc. Los **empates de velocidad se barajan con Fisher-Yates del PRNG** (`speedSort` → `prng.shuffle`, `battle.js:267-289`, `prng.js:140-148`): no es una moneda única, es un shuffle de grupo que consume k−1 tiradas. Además, **Gen 8/9 re-ordena la cola después de cada acción** (`battle.js:2403-2409`), recalculando velocidad y `getActionSpeed` de las acciones pendientes; el orden de movimientos es dinámico.
7. **RNG oculto de Showdown en dobles/triples.** `getRandomTarget` se llama en `resolveAction` (si `targetLoc==0`), en `getActionSpeed` (vía `getTarget`) y en `runMove` (vía `getTarget`), también para movimientos de área o de lado (`allAdjacent`, `allAdjacentFoes`, `allies`, `foeSide`, `allySide`, `allyTeam`, `all`…), y cada llamada consume `random(n)` con `sample()` si hay lista. Igual que los shuffles de `speedSort` en cola, `runSwitch` y `eachEvent("Update"/"Weather")`. En la sonda Surf de Mew en dobles: 4 llamadas `random(2)` de objetivo antes de las 3 tiradas de precisión. **Decisión propuesta:** replicar estas llamadas en el motor en dobles/triples (modo fiel) para que las colas de `probe.cjs` se reproduzcan 1:1; en singles no cambia nada.
8. **Reemplazos.** Tras movimientos+residual, los activos debilitados con `switchFlag` generan petición `switch` con `forceSwitch` por ranura. El jugador elige un Pokémon de banca por cada ranura caída (en orden de ranura) mientras queden; si hay menos banca viva que ranuras caídas, las restantes se «pasan» y quedan vacías/faidas. El entrante ocupa **la misma ranura**. Sin banca viva no hay petición. La partida acaba cuando a un bando no le queda ningún Pokémon vivo.
9. **Habilidades/movimientos de dobles imprescindibles en el primer lote:** Intimidate multi-rival (solo adyacentes), Follow Me/Rage Powder (redirección), Helping Hand, Telepathy, Friend Guard, Battery/Power Spot, Healer, Sweet Veil, Flower Veil, Coaching/Decorate/Howl/Life Dew, Ally Switch, After You, Storm Drain/Lightning Rod (redirección + inmunidad, también a aliados), Dancer, Plus/Minus, Defiant/Competitive con Intimidate, Hospitality. Instruct entra en el lote A si se añaden `lastMoveId`/`lastMoveTarget` a `BattlePokemon` (recomendado; es barato y ya está probado). Fuera del primer lote: Aroma Veil (requiere volátiles tipo Taunt/Encore), Wide Guard/Quick Guard, etc.
10. **Refactor.** `int active[2]` → `std::array<int,3> active[2]` (índice de equipo estable por ranura, −1 = vacía) + `activeCount = (int)format` (1/2/3); `Choice` por ranura `[2][3]` con objetivo explícito `(targetSide,targetSlot)`; sobrecargas singles intactas (`Get(side)`, `ChooseMove(side, idx)`, `ChooseSwitch(side, teamIdx)` = ranura 0) para que los 78 tests sigan verdes sin tocarlos; `Event` gana `slot`/`otherSlot` (compatibles con inicialización por campos); helpers internos pasan de `side` a `SlotRef{side,slot}`.
11. **Orden de implementación:** (0) refactor multi-ranura en singles sin cambiar comportamiento ni consumo RNG → (1) dobles: fases/cola/objetivos/spread/reemplazos → (2) habilidades y movimientos de dobles del lote A → (3) triples (adyacencia Gen 6, Shift, auto-centro) → (4) resto de lotes y paridad amplia. Cada fase con sus sondas y tests antes de pasar a la siguiente.

---

## 1. Fuentes, formatos y método

### 1.1 Ficheros de Showdown usados como fuente

| Fichero (`dist/`) | Qué define |
|---|---|
| `sim/battle.js` | `gameType`/`activePerHalf` (90-110), `swapPosition` (1308-1325), `getAtSlot` (1326-1332), `endTurn` (1336-1482, incluido auto-centro de triples 1464-1471), `spreadDamage` (1716-1805), `modify`/`chainModify` (1902-1932), `randomizer` (1972-1975), `validTargetLoc` (1979-2006), `getTarget`/`getRandomTarget` (2010-2062), `checkFainted`/`faintMessages`/`checkWin` (2063-2144), `getActionSpeed` (2145-2182), `runAction` (2183-2410), `turnLoop`/`choose`/`commitChoices` (2419-2492), `makeRequest`/`getRequests` (1139-1212), `speedSort`/`comparePriority` (257-289), `eachEvent` (293-303), `fieldEvent` (310-390), `runEvent`/`priorityEvent` (558-721), `resolvePriority` (722-785). |
| `sim/battle-queue.js` | `resolveAction` (70-172, incluida la tabla de órdenes 77-95 y la selección aleatoria de objetivo 164-168), `prioritizeAction` (176-186), `addChoice` (199-205), `insertChoice` (255-286), `sort` (298-301). |
| `sim/battle-actions.js` | `switchIn` (76-158), `dragIn` (159-170), `runSwitch` (171-187), `runMove` (202-306, Dancer 279-299), `useMove` (317-465), `trySpreadMoveHit` (467-519), `hitStepInvulnerabilityEvent`…`hitStepAccuracy` (520-645), `hitStepMoveHitLoop` (746-882), `spreadMoveHit` (883-969), `getSpreadDamage` (977-995), `runMoveEffects` (996-1116), `selfDrops` (1117-1132), `secondaries` (1133-1146), `forceSwitch` (1147-1161), `getZMove`/`canZMove` (1186-1257), `getMaxMove` (1258-1287), `getDamage` (1351-1450), `modifyDamage` (1451-1526), `canMegaEvo`/`runMegaEvo`/`canTerastallize`/`terastallize` (1546-1617). |
| `sim/pokemon.js` | `getSlot` (265-269), `getFieldPositionValue` (270-272), `updateSpeed` (283-285), `getActionSpeed` (345-352), `adjacentAllies` (416-418), `adjacentFoes` (422-425), `isAlly` (426-428), `isAdjacent` (429-434), `getSmartTargets` (443-454), `getAtLoc` (455-463), `getLocOf` (468-473), `getMoveTargets` (474-537), `gotAttacked` (583-592), `clearVolatile` (1084-1129), `faint` (1147-1160). |
| `sim/side.js` | `active` por `gameType` (85-95), `randomFoe` (188-192), `foes`/`allies` (205-215), `addSideCondition` (223-249), `addSlotCondition` (266-292), `isChoiceDone` (331-339), `chooseMove` (340-597), `chooseSwitch` (660-754), `chooseShift` (809-826), `clearChoice` (827-849), `commitChoices` (850-882), `choose` (883-988), `getChoiceIndex`/`choosePass` (989-1034), `autoChoose` (1036-1055). |
| `sim/prng.js` | `random` (85-96), `randomChance` (107-109), `sample` (123-133), `shuffle` (140-148). |
| `data/moves.js` | Definición de cada movimiento (target, flags, callbacks). |
| `data/abilities.js` | Definición de cada habilidad. |
| `data/conditions.js` | Estados/clima (residual orders: brn 25-44, sandstorm 624-660, etc.). |
| `config/formats.js` | Formatos (gameType). |

### 1.2 Formatos verificados (Node, `new Battle({formatid})`)

| formatid | Existe | `gameType` | `mod` | `ruleset` | Uso |
|---|---|---|---|---|---|
| `gen9customgame` | sí | singles | gen9 | Team Preview, Cancel Mod, Max Team Size=24, Max Move Count=24… | singles (ya usado en `probe.cjs`) |
| `gen9doublescustomgame` | sí | **doubles** | gen9 | igual que gen9customgame | **oráculo de dobles** |
| `gen9nationaldexdoubles` | sí | doubles | gen9 | Standard Doubles, NatDex Mod, Evasion Abilities Clause | referencia National Dex (con cláusulas) |
| `gen9triplescustomgame` | **no** | — | — | — | no usar |
| `gen8doublescustomgame` | sí | doubles | gen8 | igual | Dinamax en dobles |
| `gen6triplescustomgame` | sí | **triples** | gen6 | Team Preview, Cancel Mod, Max Team Size=24… | **oráculo de triples** |
| `gen5triplescustomgame` | sí | triples | gen5 | Team Preview, Cancel Mod | alternativo legacy |
| `gen7triplescustomgame` | **no** | — | — | — | los triples se eliminaron en Gen 7 |

Comprobación: `activePerHalf` es 2 en `gen9doublescustomgame` y 3 en `gen6triplescustomgame` (`battle.js:101`). En `gen9doublescustomgame` se aceptan movimientos «Pasado» (p. ej. Pursuit, Hidden Power) sin problema.

---

## 2. Reglas de dobles y triples (verificadas)

### 2.1 Equipos, activos, ranuras y notación

- **Tamaño de equipo:** hasta 6 en el juego (Showdown Custom Game permite hasta 24; `Max Team Size=24`). En Showdown, un equipo de menos de N Pokémon en formato de N activos deja huecos `null` en `side.active` y algunas rutas internas fallan (p. ej. un equipo de 1 en dobles provocó `TypeError` en `battle.js:2328`). **CellZeroCore debe soportar equipos de cualquier tamaño ≥1 en dobles/triples** (slots vacíos = −1) y los probes usar siempre ≥ N+1 Pokémon para evitar el bug de Showdown.
- **Activos por bando:** `activePerHalf = 2` en dobles, `3` en triples. `side.active` se inicializa como `[null, null]` / `[null, null, null]` (`side.js:85-95`).
- **Ranuras y notación:** índice `0,1,2` → letras `a,b,c`; el slot completo es `p1a`, `p1b`, `p1c`, `p2a`, `p2b`, `p2c` (`pokemon.js:265-269 getSlot`). En pantalla/log el orden de las letras es el orden de `side.active`.
- **Team Preview:** `choose("p1", "team 2134")` elige el orden de todo el equipo (los no listados se añaden en orden). Ese orden pasa a ser `side.pokemon[0..]` y los **N primeros** son los activos iniciales (ranura 0 = primero elegido, ranura 1 = segundo, ranura 2 = tercero). Verificado: `team 2134` con `[Pikachu,Charizard,Blastoise,Snorlax]` → `p1a=Charizard`, `p1b=Pikachu`, banca `Blastoise, Snorlax`. Sin Team Preview/orden explícito, los activos son los N primeros de la lista del equipo. Los iniciales **no** cuentan como `newlySwitched` (`newlySwitched=false` tras `start`).
- **Posición interna (`pokemon.position`):** para un activo es su índice de ranura 0..N−1; para la banca es ≥ N. Showdown **reordena `side.pokemon`** al cambiar: los activos ocupan siempre `side.pokemon[0..N−1]` y el saliente pasa a ocupar el índice que tenía el entrante en la banca (`battle.js:1308-1325 swapPosition`, `battle-actions.js:119-134 switchIn`). Verificado: tras entrar Pikachu (banca 2) por Blastoise (ranura 0), `side.pokemon` queda `[Pikachu, Snorlax, Blastoise(fnt), Blissey]`; el siguiente `"switch 3"` de Showdown apuntaría a Blastoise (faido). **En CellZeroCore no se reordena `team[]`**: se mantienen índices de equipo estables y `active[side][slot]` guarda el índice de equipo; las traducciones a/desde Showdown se hacen en `probe.cjs` (usar nombre/especie o el orden observado).
- **Locaciones relativas (`getLocOf`, `pokemon.js:468-473`):** para un Pokémon, la locación de un objetivo es `+(position+1)` si es rival y `−(position+1)` si es aliado (mismo bando). Es decir: en dobles `+1=p2a`/`−1=p1a`, `+2=p2b`/`−2=p1b`; en triples `+1..+3` = p2a/p2b/p2c y `−1..−3` = p1a/p1b/p1c (visto desde el usuario: para p2, `+1` es p1a). `0` = sin objetivo (self/lado/campo). `getAtLoc` es la inversa (`pokemon.js:455-463`).
- **Adyacencia (`isAdjacent`, `pokemon.js:429-434`):**
  - Si `activePerHalf <= 2` (singles/dobles): adyacente ⇔ es otro activo (no uno mismo). En dobles **todo activo ve a todos los demás** (aliado y rivales).
  - En triples (mismo lado): `|posA − posB| == 1` (extremo ↔ centro sí; extremo ↔ extremo no).
  - En triples (lados distintos): `|posA + posB + 1 − 3| <= 1`, es decir pares adyacentes `(0,1),(0,2),(1,0),(1,1),(1,2),(2,0),(2,1)`; **no** son adyacentes `(0,0)` ni `(2,2)`. Dicho en pantalla: el extremo izquierdo de un jugador (a, pos 0) alcanza al centro (b) y al extremo derecho (c) del rival, pero no a su «a» (que es el extremo izquierdo del rival desde su propia vista, el más alejado en pantalla). Verificado con `validTargetLoc`.
  - Los Pokémon debilitados no son adyacentes (`fainted` → false) y `foes()`/`adjacentFoes()`/`adjacentAllies()` filtran por `hp` (vivos).
- **Slot de campo (`getFieldPositionValue`, `pokemon.js:270-272`):** `side.n + 2 * position` (p1: 0,1,2; p2: 2,3,4 en dobles…), usado como desempate determinista en el evento `SwitchIn` (`resolvePriority`, `battle.js:770-773`).

### 2.2 Objetivos válidos (`validTargetLoc`) y tablas

`validTargetLoc(targetLoc, source, targetType)` (`battle.js:1979-2006`): si `targetLoc === 0` devuelve true (se usa para movimientos sin objetivo). `numSlots = activePerHalf`; `sourceLoc = getLocOf(source)`; `isSelf = targetLoc === sourceLoc`; `isFoe = targetLoc > 0`; `acrossFromTargetLoc = -(numSlots + 1 - targetLoc)`; `isAdjacent = targetLoc > 0 ? abs(acrossFromTargetLoc - sourceLoc) <= 1 : abs(targetLoc - sourceLoc) === 1`.

| targetType | ¿Elegible? | Condición en `validTargetLoc` | Notas |
|---|---|---|---|
| `normal` | **sí** | `isAdjacent` | un objetivo adyacente cualquiera (aliado o rival, **no** uno mismo). |
| `any` | **sí** | `!isSelf` (y `|loc| <= numSlots`) | **en triples no exige adyacencia**; puede apuntar a cualquier otra ranura activa (aliada o rival), incluso al extremo opuesto. Verificado con Heal Pulse p1a→p1c(−3) y p1a→p2a(+1). |
| `adjacentAlly` | **sí** | `isAdjacent && !isFoe` | solo aliado adyacente, nunca uno mismo (en singles no hay objetivo válido → `getRandomTarget` devuelve null). |
| `adjacentAllyOrSelf` | **sí** | `(isAdjacent && !isFoe) \|\| isSelf` | aliado adyacente o uno mismo (Acupressure). |
| `adjacentFoe` | **sí** | `isAdjacent && isFoe` | solo rival adyacente. |
| `allAdjacent` | no | — (no está en el switch) | área: `adjacentAllies` + `adjacentFoes` (vivos). |
| `allAdjacentFoes` | no | — | área: `adjacentFoes` (vivos). |
| `allies` | no | — | `alliesAndSelf()` vivos del usuario (incluye al usuario, orden de ranura). |
| `all` | no | — | aliados vivos + `foes(true)` (activos rivales, incluidos faidos en su ranura). |
| `foeSide` | no | — | lado rival (trampas). |
| `allySide` | no | — | lado propio (pantallas, Tailwind…). |
| `allyTeam` | no | — | equipo propio (Aromatherapy, Heal Bell). |
| `self` | no | — | el usuario. |
| `randomNormal` | no | — | elige objetivo rival aleatorio en `getRandomTarget` (Outrage, Petal Dance, Thrash, Uproar, Raging Fury, Struggle; en `getTarget` nunca se valida `targetLoc`, siempre va a `getRandomTarget`). |
| `scripted` | no | — | Counter/Mirror Coat/Metal Burst/Comeuppance (dependen de `lastAttackedBy`; fuera de M1m). |

**Locaciones válidas por ranura (verificado ejecutando `validTargetLoc` en `gen9doublescustomgame` y `gen6triplescustomgame`):**

| Formato | Fuente | `normal` | `adjacentFoe` | `adjacentAlly` | `adjacentAllyOrSelf` | `any` |
|---|---|---|---|---|---|---|
| Dobles | p1a (loc −1) | −2, +1, +2 | +1, +2 | −2 | −2, −1 | −2, +1, +2 |
| Dobles | p1b (loc −2) | −1, +1, +2 | +1, +2 | −1 | −1, −2 | −1, +1, +2 |
| Triples | p1a (loc −1) | −2, +2, +3 | +2, +3 | −2 | −2, −1 | −3, −2, +1, +2, +3 |
| Triples | p1b (loc −2) | −3, −1, +1, +2, +3 | +1, +2, +3 | −3, −1 | −3, −2, −1 | −3, −1, +1, +2, +3 |
| Triples | p1c (loc −3) | −2, +1, +2 | +1, +2 | −2 | −3, −2 | −2, −1, +1, +2, +3 |

(Simétrico para p2.) En el protocolo de elección de Showdown, las locaciones se escriben `move <id> +2` / `move <id> -1` (`side.js:913-916`), y `chooseMove` exige `targetLoc != 0` si el target es elegible en dobles/triples (`side.js:430-436`), y prohíbe `targetLoc != 0` si no lo es (`side.js:437-441`).

**Listas de objetivos según `getMoveTargets` (`pokemon.js:474-537`), para fuente p1a / p1b en triples (dobles entre paréntesis):**

| target | Resultado (vivos, en orden) |
|---|---|
| `allAdjacent` | dobles p1a: `[p1b, p2a, p2b]`. Triples p1a: `[p1b, p2b, p2c]`; p1b: `[p1a, p1c, p2a, p2b, p2c]`; p1c: `[p1b, p2a, p2b]`. Orden: aliados adyacentes (orden de ranura) y luego rivales adyacentes (orden de ranura/equipo). |
| `allAdjacentFoes` | dobles: `[p2a, p2b]`. Triples p1a: `[p2b, p2c]`; p1b: `[p2a, p2b, p2c]`; p1c: `[p2a, p2b]`. |
| `allies` | dobles: `[p1a, p1b]`; triples: `[p1a, p1b, p1c]` (incluye al usuario el primero). |
| `foeSide` | activos rivales (incluye faidos en su ranura); |
| `allySide` / `allyTeam` | activos propios (incluye faidos). |
| `all` | aliados vivos + activos rivales (incl. faidos). |

**Movimientos por tipo de objetivo (datos de `dist/data/moves.js`; recuento sobre 951 movimientos de `Data/moves.json`):**

- **`normal` (632):** mayoría de ataques y estados de un objetivo (Tackle, Psychic, Thunderbolt, Decorate, After You, Instruct, Coaching no, etc.).
- **`allAdjacentFoes` (61 / 62 en dex):** acid, aircutter, astralbarrage, bleakwindstorm, blizzard, breakingswipe, bubble, burningjealousy, captivate, clangingscales, clangoroussoulblaze, coreenforcer, cottonspore, darkvoid, dazzlinggleam, diamondstorm, disarmingvoice, dragonenergy, electroweb, eruption, fierywrath, glaciallance, glaciate, growl, healblock, heatwave, hypervoice, icywind, incinerate, landswrath, leer, makeitrain, matchagotcha, mortalspin, muddywater, nihillight, originpulse, overdrive, poisongas, powdersnow, precipiceblades, razorleaf, razorwind, relicsong, rockslide, sandsearstorm, shelltrap, snarl, splishysplash, springtidestorm, stringshot, strugglebug, sweetscent, swift, tailwhip, thousandarrows, thousandwaves, twister, venomdrench, waterspout, wildboltstorm, polarflare.
- **`allAdjacent` (20):** boomburst, brutalswing, bulldoze, corrosivegas, discharge, earthquake, explosion, lavaplume, magnitude, mindblown, mistyexplosion, paraboliccharge, petalblizzard, searingshot, selfdestruct, sludgewave, sparklingaria, surf, synchronoise, teeterdance.
- **`adjacentAlly` (5):** aromaticmist, coaching, dragoncheer, helpinghand, holdhands.
- **`adjacentAllyOrSelf` (1):** acupressure.
- **`allies` (4):** howl, junglehealing, lifedew, lunarblessing.
- **`allyTeam` (2):** aromatherapy, healbell.
- **`foeSide` (4):** spikes, stealthrock, stickyweb, toxicspikes.
- **`allySide` (14):** auroraveil, craftyshield, gearup, happyhour, lightscreen, luckychant, magneticflux, matblock, mist, quickguard, reflect, safeguard, tailwind, wideguard.
- **`all` (24):** chillyreception, courtchange, electricterrain, fairylock, flowershield, grassyterrain, gravity, hail, haze, iondeluge, magicroom, mistyterrain, mudsport, perishsong, psychicterrain, raindance, rototiller, sandstorm, snowscape, sunnyday, teatime, trickroom, watersport, wonderroom.
- **`any` (24):** acrobatics, aerialace, aeroblast, airslash, aurasphere, bounce, bravebird, chatter, darkpulse, dragonascent, dragonpulse, drillpeck, fly, flyingpress, gust, healpulse, hurricane, oblivionwing, peck, pluck, skyattack, skydrop, waterpulse, wingattack.
- **`randomNormal` (6):** outrage, petaldance, ragingfury, struggle, thrash, uproar.
- **`scripted` (4):** comeuppance, counter, metalburst, mirrorcoat.
- **`self` (99):** estados propios y movimientos de autodaño (Ally Switch, Follow Me, Rage Powder, Swords Dance, Protect, Recover…).
- **`adjacentFoe` (53):** todos los Max Moves / G-Max Moves, Me First, Doodle.
- **`smartTarget`:** solo Dragon Darts (`dragondarts`). **`tracksTarget`:** solo Snipe Shot (`snipeshot`); además Stalwart/Propeller Tail fuerzan `tracksTarget = true` en `getTarget` (`battle.js:2012-2013`).
- **Movimientos de área con secundario:** acid(10%), bleakwindstorm(30), blizzard(10), breakingswipe(100), bubble(10), bulldoze(100), burningjealousy(100), clangoroussoulblaze(self), diamondstorm(self 50%), discharge(30), electroweb(100), fierywrath(20), glaciate(100), heatwave(10), icywind(100), lavaplume(30), matchagotcha(20), mortalspin(100), muddywater(30), powdersnow(10), relicsong(10), rockslide(30), sandsearstorm(20), searingshot(30), sludgewave(10), snarl(100), sparklingaria(100), splishysplash(30), springtidestorm(30), strugglebug(100), twister(20), wildboltstorm(20), polarflare(10). **Con `self`:** diamondstorm (self def +2, 50%), makeitrain (self spa −1). **Con drenaje:** matchagotcha, paraboliccharge. **No hay** movimientos de área con daño fijo, ni multi-golpe + área, ni `damage:"level"`, en los datos actuales.

### 2.3 Objetivo por defecto y objetivo aleatorio (`getTarget` / `getRandomTarget`)

**`getRandomTarget(pokemon, move)` (`battle.js:2044-2062`):**

```
if target ∈ {self, all, allySide, allyTeam, adjacentAllyOrSelf}: return pokemon            // sin RNG
if target == adjacentAlly:
    if singles: return null
    allies = pokemon.adjacentAllies()
    return allies.length ? sample(allies) : null                                          // random(k) si k>0
if singles: return foe.active[0]                                                          // sin RNG
if activePerHalf > 2 (triples):
    if target ∈ {adjacentFoe, normal, randomNormal}:
        foes = pokemon.adjacentFoes()
        if foes.length: return sample(foes)                                               // random(k)
        return foe.active[active.length - 1 - pokemon.position]                          // espejo, sin RNG
return pokemon.side.randomFoe() || foe.active[0]                                          // sample(vivos) -> random(k)
```

- `sample(items)` = `random(items.length)` (`prng.js:123-133`); **consume tirada incluso con 1 elemento** (`random(1)`). Si la lista está vacía, `sample` lanzaría error; por eso `randomFoe()` devuelve null si no hay rivales vivos.
- En **dobles**: `normal`, `adjacentFoe`, `randomNormal`, `any`, `allAdjacent`, `allAdjacentFoes`, `allies`, `foeSide`, `allySide`, `allyTeam`, `all` sin objetivo resuelto → `randomFoe()` = uniforme entre los **rivales activos vivos** (2 normalmente; 1 si queda uno). `adjacentAlly` → uniforme entre aliados adyacentes vivos (en dobles, el otro activo si vive).
- En **triples**: `adjacentFoe`/`normal`/`randomNormal` → uniforme entre **rivales adyacentes vivos** (si el usuario está en el centro, hasta 3; en el extremo, hasta 2) y, si no hay ninguno, el rival en la ranura espejo `len-1-pos` (posición 2−pos, sin RNG). El resto (`any`, spread, lado…) → `randomFoe()` (uniforme entre los 3 rivales vivos; si hay 1, `random(1)`).
- **`any` con objetivo explícito** no pasa por `getRandomTarget` si el jugador elige una ranura válida (`validTargetLoc`).

**`getTarget(pokemon, move, targetLoc, originalTarget)` (`battle.js:2010-2043`)**, orden exacto:
1. Si `tracksTarget` (Snipe Shot, Stalwart, Propeller Tail) y `originalTarget` sigue activo → `originalTarget` (ignora redirección y cambios de objetivo).
2. Si `smartTarget` → `getAtLoc(targetLoc)` si vive; si no, `getRandomTarget`.
3. Si `move.target ∈ {adjacentAlly, any, normal}` y `targetLoc === getLocOf(pokemon)` (apuntarse a sí mismo) y no hay `twoturnmove`/`iceball`/`rollout` → `futuremove ? pokemon : null`.
4. Si `move.target !== "randomNormal"` y `validTargetLoc(targetLoc, pokemon, move.target)`:
   - `target = getAtLoc(targetLoc)`.
   - Si `target` está debilitado: en freeforall se devuelve igual; si es aliado: para `adjacentAllyOrSelf` y gen≠5 se devuelve `pokemon`, si no el aliado faido; si es rival, no se devuelve aquí (cae al paso 5).
   - Si `target` existe y no está debilitado → `target`.
5. Si no: `getRandomTarget(pokemon, move)`.

**Redirección** (`getMoveTargets`, `pokemon.js:510-527`): si `activePerHalf > 1 && !move.tracksTarget` y el movimiento no está en fase de carga (para movimientos de 2 turnos; salvo Solar Beam con sol/Power Herb, Electro Shot con lluvia), se llama `priorityEvent("RedirectTarget", this, this, move, target)` **solo en la rama de objetivo único** (los movimientos de área/listas como `allAdjacent`, `allAdjacentFoes`, `allies` no pasan por ahí y **no se redirigen**; verificado con Surf contra Follow Me). Si el objetivo resultante está debilitado y no es `futuremove` → `targets = []`.
- Manejadores de redirección: Follow Me y Rage Powder tienen `onFoeRedirectTargetPriority: 1`; Storm Drain y Lightning Rod `onAnyRedirectTarget` (prioridad 0). Orden de `priorityEvent`: prioridad desc, velocidad desc, `effectOrder` (`compareRedirectOrder`, `battle.js:260-262`); gana el primer manejador que devuelva valor no indefinido. Por eso **Follow Me/Rage Powder ganan a Storm Drain/Lightning Rod**, y entre dos Follow Me gana el más rápido (verificado: Togekiss, vel 100, redirige antes que Clefable, vel 80).
- Follow Me (`moves.js:6100-6130`): redirige si `validTarget(poseedor, usuario, move.target)` y el poseedor no está en Sky Drop. Rage Powder (`moves.js:14631-14665`): además exige que el atacante **no sea inmune a polvo** (`source.runStatusImmunity("powder")`: tipo Planta, Overcoat, Safety Goggles; verificado Cuerpo Puro/Overcoat y Gafas Protectoras no son redirigidos). Si el atacante es inmune, el handler devuelve undefined y se prueba el siguiente (p. ej. Follow Me).
- Storm Drain/Lightning Rod (`abilities.js:4584-4600`, `2317-2336`): `onAnyRedirectTarget` redirige Agua/Eléctrico (excepto `pledgecombo`) si `validTarget(poseedor, source, move.target)`; para `randomNormal`/`adjacentFoe` validan como `normal`. **Redirigen también movimientos de aliados** (verificado: Water Gun de Blastoise aliado redirigido a Raichu con Storm Drain, +1 SpA). No redirigen movimientos de área (Discharge no se redirige: Raichu absorbe su golpe con +1 SpA y el resto recibe daño normal; verificado).

**Cuándo se llama a `getRandomTarget` (y por tanto se consume RNG) — muy importante para paridad:**

1. `BattleQueue.resolveAction` (`battle-queue.js:164-168`): si `!action.targetLoc`, llama `getRandomTarget` para poner `targetLoc`/`originalTarget` **a toda acción de movimiento elegida sin objetivo** (spread, lado, campo, `self`…). En `self`/`all`/`allySide`/`allyTeam`/`adjacentAllyOrSelf` no consume; en `allies`, `foeSide`, `allySide`… sí puede consumir (`sample` de rivales/aliados). Ocurre en `commitChoices`, en orden de bandos p1→p2 y ranuras 0..N−1.
2. `getActionSpeed` (`battle.js:2167`) → `getTarget(...)`: se llama en `resolveAction` (`battle-queue.js:170`) y **en cada re-sort de Gen 8/9** (`battle.js:2403-2409`: tras `beforeTurn` y tras cada acción, para cada acción de movimiento pendiente). Si `getTarget` no puede validar el `targetLoc` actual (p. ej. movimientos de área o de lado para los que `validTargetLoc` siempre devuelve false, o un objetivo faido), cae a `getRandomTarget` y **consume**.
3. `runMove` (`battle-actions.js:209`) → `getTarget(...)` de nuevo al ejecutar.

Consecuencia medida (sonda `G_surf_3targets`, Mew Surf + 3 Splash en dobles): antes de las 3 tiradas de precisión hay **4 llamadas `random(2)`** de objetivo (resolveAction, getActionSpeed en resolveAction, getActionSpeed en el re-sort tras `beforeTurn`, runMove). Con dos Surf (Mew y Snorlax) se observaron **7** llamadas `random(2)` de objetivo antes de las tiradas de precisión (se añade un re-sort tras la acción de Mew y el `getTarget` de Snorlax). Ninguna de esas llamadas afecta al resultado de un movimiento de área, pero **sí desplaza la cola de RNG de Showdown**.

**Re-objetivo cuando el objetivo elegido cae antes de actuar** (verificado en dobles y triples): Mew Tackle a p2a Pikachu L5; Regieleki lo debilita antes; al resolver Mew, `getTarget` ve el objetivo faido → `getRandomTarget` → `random(1)` elige al único rival vivo (Blastoise) y Tackle le golpea (154→138). En triples (`G_triples_retarget_2_alive_raw0/1`): Snorlax centro apunta a p2a (faido); quedan 2 rivales adyacentes vivos → `sample(2)` → `raw 0` pega a Blastoise (154→123), `raw 1` pega a Mew (175→144). Si el objetivo faido era un **aliado**, `getTarget` devuelve el aliado faido (o el propio usuario si `adjacentAllyOrSelf`) **sin** RNG; después `getMoveTargets` ve `target.fainted && !target.isAlly(this)` falso para aliado → sigue con `targets=[aliadoFaido]` y el movimiento falla/ no hace nada según el caso.

### 2.4 Movimientos de área, spread ×0.75 y resolución multiobjetivo

#### 2.4.1 Dónde y cuándo se aplica ×0.75

`trySpreadMoveHit` (`battle-actions.js:467-519`):
```
if (targets.length > 1 && !move.smartTarget) move.spreadHit = true;
```
`targets` es la salida de `getMoveTargets` (objetivos vivos; en `allAdjacent` incluye aliados adyacentes vivos; en `allAdjacentFoes` solo rivales adyacentes vivos). `spreadHit` se fija **antes** de `TryHit`, inmunidad de tipo, precisión y protección: si luego un objetivo resulta inmune (Telepathy, Levitate, tipo, Protect…) o cae, `spreadHit` sigue siendo true. El log `[spread]` lista los objetivos **supervivientes** tras filtrar inmunidades (`hitSlot = targets.map(p => p.getSlot())`, `battle-actions.js:513-517`).

`modifyDamage` (`battle-actions.js:1451-1465`):
```
baseDamage += 2;
if (move.spreadHit) {
    const spreadModifier = this.battle.gameType === "freeforall" ? 0.5 : 0.75;
    baseDamage = this.battle.modify(baseDamage, spreadModifier);   // trunc((v*3072 + 2047)/4096)
}
// despues: WeatherModifyDamage -> critico (x1.5) -> randomizer -> STAB -> tipos -> quemadura -> ModifyDamage
```
`modify(v, 0.75)` = `trunc((trunc(v * 3072) + 2047) / 4096)` (`battle.js:1924-1932`), equivalente a redondear `v * 0.75` al entero más cercano (mitad hacia arriba) para valores normales. **El +2 del nivel se suma antes del ×0.75** y el crítico se aplica después (`crit ×1.5` sobre el daño ya reducido). Orden exacto en `getDamage`/`modifyDamage`:
1. `basePower` (con `BasePower` events: Helping Hand, Battery, Power Spot, Supreme Overlord, etc.) — `getDamage` 1374-1405.
2. `base = trunc(trunc(trunc(trunc(2*level/5+2) * bp * atk) / def) / 50)` (con `ModifyAtk`/`ModifySpA`, `ModifyDef`/`ModifySpD`).
3. `baseDamage = base + 2`; **si `spreadHit` → `modify(baseDamage, 0.75)`** (o 0.5 freeforall).
4. `priorityEvent("WeatherModifyDamage")` (sol/lluvia según tipo).
5. Crítico ×1.5 si `isCrit`.
6. `randomizer`: `trunc(base * (100 − random(16)) / 100)`.
7. STAB (×1.5; ×2 Adaptability; Tera ×2 si aplica) — `modify`.
8. Tipos (efectividad; ×2 por supereficaz, `/2` truncando por resistente).
9. Quemadura ×0.5 (salvo Guts/Facade).
10. `runEvent("ModifyDamage")` (Multiscale, Filter, Fluffy, Life Orb, Expert Belt… en CellZero se encadenan con `chainModify`).
11. Mínimo 1.

**Qué NO lleva ×0.75:**
- **Movimientos de estado** de área (Growl, Tail Whip, Snarl no: Snarl daña; String Shot, Cotton Spore, Dark Void, Teeter Dance, Howl, Life Dew, etc.): no hay daño; `spreadHit` sí se marca y el log muestra `[spread]` (verificado con Howl: `|move|p1a: Mew|Howl|p1a: Mew|[spread] p1a,p1b`).
- **Daño fijo** (`move.damage === "level"` → nivel del usuario, `move.damage` numérico, `damageCallback`, OHKO): `getDamage` devuelve antes de `modifyDamage` (`battle-actions.js:1366-1372`), así que no hay spread modifier (no existe ningún movimiento de área con daño fijo en los datos; si se añadiera uno, no llevaría ×0.75).
- **`smartTarget`** (Dragon Darts): `spreadHit` no se marca (`targets.length > 1 && !move.smartTarget`); cada golpe va a un solo objetivo y no lleva ×0.75.
- **Multi-golpe:** no hay movimientos de área multi-golpe en datos; si existiera uno, `spreadHit` sigue siendo true en cada golpe (cada golpe llama a `spreadMoveHit` → `getDamage` → `modifyDamage`), así que **cada golpe** llevaría ×0.75.
- **Confusión** (`getConfusionDamage`, `battle-actions.js:1533-1542`): fórmula propia sin spread modifier.

**Qué SÍ:** cualquier movimiento dañino con `spreadHit` (todos los `allAdjacent`/`allAdjacentFoes`), incluyendo Explosion/Self-Destruct/Misty Explosion, Dragon Energy, Eruption, Water Spout, Makes It Rain, Diamond Storm, Blizzard, Rock Slide, etc. Se aplica por objetivo individual (cada objetivo tiene su propio `getDamage` y por tanto su propio crítico/tirada/STAB/tipos/objetos/habilidades defensivas) y también a los **aliados** golpeados por `allAdjacent`.

**Verificado con dorados (Gen 9, L50, sin EV, naturaleza neutra, habilidad Illuminate, roll 15, sin crítico):**

| Escenario | Daño | Notas |
|---|---|---|
| Mew Surf → Pikachu (singles) | 110→52 (**58**) | sin spread |
| Mew Surf → Snorlax (aliado), Pikachu, Blastoise (dobles, 3 objetivos) | Snorlax 235→212 (**23**), Pikachu 110→66 (**44**), Blastoise 154→142 (**12**) | ×0.75 sobre cada uno; Pikachu 58×0.75≈43.5→44 |
| Mew Earthquake → Snorlax (singles) | 235→181 (**54**) | |
| Mew Earthquake → Pikachu (singles) | KO (supereficaz) | |
| Mew Earthquake → Blastoise (singles) | 154→115 (**39**) | |
| Mew Earthquake → Snorlax, Pikachu, Blastoise (dobles, 3 objetivos) | Snorlax 235→195 (**40**), Pikachu KO, Blastoise 154→126 (**28**) | 54→40 y 39→28 tras `modify(+2, 0.75)` verificado |
| Mew Earthquake con aliado Pidgeot (Volador, inmune) + 2 rivales | Snorlax **40**, Blastoise **28**; log `[spread] p2a,p2b`, `-immune p1b` | la inmunidad no quita el ×0.75 |
| Mew Earthquake con aliado Pidgeot inmune y **1 solo rival vivo** (Snorlax) | Snorlax 235→195 (**40**) | targets iniciales = [Pidgeot, Snorlax] (2) → spreadHit=true aunque solo 1 reciba daño |
| Mew Earthquake con aliado Bronzong Levitate + Pikachu + Blastoise | Bronzong intacto (`-immune … [from] ability: Levitate`), Pikachu KO, Blastoise 154→126 (**28**) | 4 target + 2 acc (Pikachu, Blastoise) + 2×(crit,dmg) |
| Mew Dazzling Gleam → Snorlax (singles) | 235→207 (**28**) | |
| Mew Dazzling Gleam → Snorlax solo (único rival vivo, sin aliado en la lista) | 235→207 (**28**) | targets iniciales = [Snorlax] → sin ×0.75 (verificado) |
| Mew Dazzling Gleam → Pikachu, Blastoise (dobles, 2 objetivos) | Pikachu 110→71 (**39**), Blastoise 154→132 (**22**) | ×0.75 |
| Mew Surf con aliado Gardevoir Telepathy + Pikachu + Blastoise (roll 15, sin crit) | Pikachu 110→66 (**44**), Blastoise 154→142 (**12**), Gardevoir intacto | log `-activate p1b: Gardevoir\|ability: Telepathy`; 4 target + 2 acc + 2×(crit,dmg); ×0.75 se mantiene |
| Mew Surf con aliado Snorlax y Helping Hand (Pikachu)… | ver §2.6 | |
| Mew Make It Rain (allAdjacentFoes) → Snorlax 235→204 (**31**), Blissey 330→304 (**26**), y Mew SpA −1 una sola vez | | el `self` se resuelve una vez tras dañar a todos |

#### 2.4.2 Orden de resolución de un movimiento multiobjetivo (`spreadMoveHit` / `hitStepMoveHitLoop`)

Para un movimiento que va por `trySpreadMoveHit` (todos menos `all`, `foeSide`, `allySide`, `allyTeam`, que van por `tryMoveHit` con un solo objetivo y `TryHitField`/`TryHitSide`; `battle-actions.js:425-439`):

1. **`move.spreadHit`** si `targets.length > 1 && !smartTarget`.
2. **`Try`/`PrepareHit`** del movimiento.
3. Pasos por lote, cada uno recorre todos los objetivos y filtra los que fallan (`trySpreadMoveHit` 502-512):
   - `hitStepInvulnerabilityEvent` (vuelo/enterrado/buceo; Helping Hand lo salta).
   - `hitStepTryHitEvent`: `runEvent("TryHit", targets, usuario, move)`. Aquí actúan Telepathy (aliado, solo dañinos), Water Absorb/Volt Absorb/Dry Skin/Storm Drain/Lightning Rod/Motor Drive/Earth Eater/Sap Sipper (+ curación/+1), Wonder Guard. Si un objetivo devuelve `null`/`false`, se filtra y **no** consume tirada de precisión para él. Si todos fallan, `-fail` y fin.
   - `hitStepTypeImmunity`: inmunidad de tipo (y Levitate dentro de `runImmunity`); los movimientos de estado ignoran inmunidad de tipo salvo `ignoreImmunity: false` (Thunder Wave) o `ignoreImmunityTypes` (Thousand Arrows).
   - `hitStepTryImmunity`: polvo (si `move.flags.powder` y target ≠ usuario e inmune a polvo: `-immune`), `TryImmunity`, Prankster vs Siniestro (Gen 7+).
   - `hitStepAccuracy`: **una tirada de precisión por objetivo superviviente**, en orden de `targets`: `runEvent("ModifyAccuracy")` (Sand Veil/Snow Cloak), etapas de precisión/evasión (salvo `ignoreAccuracy`/`ignoreEvasion`), `trunc` (`hitStepAccuracy` 586-645). `accuracy === true` o `alwaysHit` no tira. Los movimientos de estado con objetivo propio (p. ej. Howl a sí mismo) no tiran si `accuracy:true`. Las tiradas de precisión de **todos** los objetivos ocurren antes de cualquier tirada de crítico/daño.
   - `hitStepBreakProtect`, `hitStepStealBoosts`.
   - `hitStepMoveHitLoop`: para cada golpe `h = 1..multihit`:
     - `targetsCopy = targets` (o `[targets[h-1]]` si `smartTarget`).
     - Multiaccuracy (solo movimientos de un objetivo con `multiaccuracy`; no hay de área): precisión por golpe con tabla multiplicativa.
     - `spreadMoveHit(targetsCopy, ...)`:
       a. **`getSpreadDamage`**: para cada objetivo en orden: `getDamage` → **tirada de crítico** (si `critRatio>0`, `randomChance(1, critMult)`; gen 7+ `[0,24,8,2,1]`), luego `modifyDamage` → **tirada de daño `random(16)`**. Por tanto el orden RNG es: `crit(t1), dmg(t1), crit(t2), dmg(t2), …`.
       b. **`spreadDamage`** (`battle.js:1716-1805`): aplica el daño a cada objetivo en orden (evento `Damage`, `hurtThisTurn`, drain por objetivo si `move.drain`, `faint` si hp≤0 → cola de debilitamiento). `hurtThisTurn` se marca con cualquier daño (aliado o rival); Showdown además registra `attackedBy` por golpe (`gotAttacked`, `pokemon.js:583-592`, al final del bucle de golpes con `timesAttacked += hits`).
       c. **`runMoveEffects`**: por objetivo en orden: `boosts` (al objetivo), `heal`, `status`, `forceStatus`, `volatileStatus`, `sideCondition`, `slotCondition`, `weather`, `terrain`, `pseudoWeather`, `forceSwitch`, y `onHit` del movimiento (p. ej. Rapid Spin, Smelling Salts, Wake-Up Slap, Defog, Knock Off, etc.) — solo si el objetivo sigue con hp para los que lo comprueban (los `boosts`/status comprueban `!target.fainted`). Si el objetivo es `false` se salta. `didAnything` combina resultados; si nada hizo nada y no hay `self`/`selfdestruct`, el movimiento falla.
       d. **`selfDrops`**: si `move.self` y `!move.selfDropped`: **una sola vez** por uso (marca `move.selfDropped=true` salvo multihit). Si `move.self.boosts`: `random(100)` y aplica si `< self.chance` (sin `chance` siempre); el `self` sin boosts (`curse` etc.) se aplica directo. Ocurre para el primer objetivo no `false`; si todos los objetivos fueron `false` no se tira.
       e. **`secondaries`**: para cada objetivo en orden, para cada entrada de `secondaries[]` (o `secondary` de respaldo): `random(100)` y si `< chance` se aplica al objetivo (estado/volátil/boosts) y su `self` al usuario; **se tira igualmente aunque el objetivo haya caído con el golpe** (solo no se aplican efectos al caído; el `self` sí). Los secundarios de cada objetivo van después de **todos** los daños y efectos de todos los objetivos.
       f. `forceSwitch` (Roar/Whirlwind/Dragon Tail).
       g. **`DamagingHit`** (Gen ≥5) para los objetivos que recibieron daño numérico: habilidades/objetos reactivos al recibir daño (Stamina, Weak Armor, Justified, Water Compaction, Thermal Exchange, Wind Rider, Berserk, Anger Point, etc.) y `move.onAfterHit` (Rapid Spin…).
     - Tras el bucle de golpes: `eachEvent("Update")` (bayas Zidra), `-hitcount` si multihit, **retroceso** (`applyRecoilDamage(move.totalDamage)`: `round(total × num/den)`, mín 1; el total suma daño de todos los objetivos/golpes), `timesAttacked += hits` por objetivo, `gotAttacked`, otro `eachEvent("Update")`, y `afterMoveSecondaryEvent` (Life Orb, etc.).
4. De vuelta en `useMove`: `move.selfBoost` (Clangorous Soulblaze, Scale Shot, etc.) se aplica una vez si `moveResult` (`battle-actions.js:440`); `AfterMoveSecondarySelf` (Life Orb: **un** retroceso por uso si el movimiento hizo daño; no por objetivo); Dancer si `move.flags.dance && moveDidSomething && !move.isExternal` (ver §2.6); `faintMessages()` y `checkWin()`.

**Ejemplo de orden RNG verificado (Surf de Mew en dobles, objetivos `[Snorlax aliado, Pikachu, Blastoise]`, cola bruta `[0,0,0,0, 0,0,0, 23,15, 23,15, 23,15]`):**
- 4 × `random(2)` de objetivo (resolveAction/getActionSpeed/re-sort/runMove; ver §2.3)
- 3 × `random(100)` de precisión (Snorlax, Pikachu, Blastoise)
- `random(24)`, `random(16)` (Snorlax), `random(24)`, `random(16)` (Pikachu), `random(24)`, `random(16)` (Blastoise)
- (Surf no tiene secundarios; si los tuviera: `random(100)` por objetivo al final).
Resultado: Snorlax 235→212, Pikachu 110→66, Blastoise 154→142.

**Make It Rain verificado (2 objetivos, con `self` spa −1, cola `[0,0,0,0, 0,0, 23,15, 23,15, 0]`):** 4 objetivo, 2 precisión, `(crit,dmg)`×2, **1** `random(100)` de `self` (raw 0 < 100 → aplica) → Mew SpA −1 una vez; Snorlax 235→204, Blissey 330→304.

**Ataque a aliados y efectos por objetivo:** cada objetivo del área es tratado como objetivo normal para daño, secundarios, `TryHit`, `-immune`, bayas, Casco Dentado, etc. `hitByFoeThisTurn`/Avalanche/Revenge: Showdown usa `attackedBy` (`source === target que ataca` y `damage > 0` y `thisTurn`); un golpe de aliado no activa Avalanche/Revenge frente a un rival (en CellZero hay que sustituir el bool `hitByFoeThisTurn` por registro por fuente o máscara por ranura). `timesAttacked` (Rage Fist) sube por golpes de aliados y rivales (`hitStepMoveHitLoop` no filtra bando). `hurtThisTurn` (Assurance) sube por cualquier daño, incluido aliado/autogolpe/retroceso.

**Daño a aliados en `allAdjacent` verificado:** Mew Earthquake en dobles golpeó a su aliado Snorlax (235→195) además de a Pikachu y Blastoise; Surf de Mew golpeó a Snorlax aliado (235→212). Con aliado Telepathy (Gardevoir) el aliado es inmune y no pierde PS.

### 2.5 Orden de acciones, turnos, cambios y reemplazos

#### 2.5.1 Cola y comparador

`BattleQueue.resolveAction` (`battle-queue.js:77-95`) asigna `order`:

| choice | order | notas |
|---|---|---|
| `team` | 1 | team preview |
| `start` | 2 | inicio |
| `instaswitch` | 3 | reemplazo obligatorio tras debilitamiento (pausa la petición) |
| `beforeTurn` | 4 | evento BeforeTurn |
| `beforeTurnMove` | 5 | movimientos beforeTurnCallback (p. ej. Focus Punch) |
| `revivalblessing` | 6 | |
| `runSwitch` | 101 | ejecuta el lote de entrada (trampas + habilidades) |
| `switch` | 103 | cambio voluntario |
| `megaEvo`/`megaEvoX`/`megaEvoY` | 104 | acción extra insertada antes del movimiento |
| `runDynamax` | 105 | |
| `terastallize` | 106 | |
| `priorityChargeMove` | 107 | |
| `shift` / `move` / `event` | 200 | `shift` solo triples |
| `residual` | 300 | fin de turno |

`comparePriority(a,b)` (`battle.js:257-259`): `order` asc (por defecto 200; `residual` 300), `priority` desc (por defecto 0), `speed` desc (por defecto 0), `subOrder` asc, `effectOrder` asc. Para movimientos, `getActionSpeed` (`battle.js:2145-2182`): `priority = move.priority` + `ModifyPriority` (Prankster, Gale Wings, etc.; `fractionalPriority` de otros eventos), y `speed = pokemon.getActionSpeed()` = `getStat("spe", false, false)` truncado a 13 bits; con Trick Room `speed = 1e4 − speed` (en Gen 8/9 la cola se re-ordena con la velocidad ya invertida). En `speedSort`, los grupos con comparador 0 se **barajan con Fisher-Yates** (`prng.shuffle(list, sorted, sorted+k)`), que consume `k−1` tiradas `random(start,end)`:
```
while (start < end - 1) { nextIndex = random(start, end); swap(list[start], list[nextIndex]); start++; }
```
Para un empate de 2 elementos en posiciones 0-1: una llamada `random(0,2)` (equivalenta a `Random(2)` de CellZero). Para un grupo de k: `random(start,end)` para start..end−2. En singles el motor actual usa `rng.Random(2)==1` para desempatar; mismo consumo (1 tirada) y misma distribución.

**Re-sort dinámico Gen 8/9** (`battle.js:2403-2409`, dentro de `runAction`): tras **cada** acción, si la siguiente acción de la cola es `move` o `runDynamax`, hace `updateSpeed()` (recalcula `pokemon.speed` de todos los activos con boosts/estado/clima), recalcula `getActionSpeed` de todas las acciones pendientes con Pokémon (incluye `getTarget` → posible RNG de `getRandomTarget`, ver §2.3) y `queue.sort()` (posibles shuffles por empate). Esto significa: (a) el orden de movimientos es dinámico (un Icy Wind/Rock Tomb/Tailwind/boost de velocidad cambia el orden de las acciones restantes del mismo turno); (b) pueden consumirse tiradas de RNG extra entre acciones.

#### 2.5.2 Fases de un turno (sin reemplazos)

Orden real en Showdown (verificado con sondas y con `battle.js`):

1. `commitChoices` (`battle.js:2471-2492`): `updateSpeed()`, construye cola con las acciones de ambos bandos (p1 y luego p2, en orden de ranura), resuelve cada acción (`resolveAction`: selección de objetivo si `targetLoc==0`, `getActionSpeed`, inserción de acciones extra como `megaEvo`/`runDynamax`/`terastallize` **delante** de su movimiento), `queue.sort()` (shuffles de empates) y arranca `turnLoop` añadiendo `beforeTurn` y `residual`.
2. `beforeTurn` (evento BeforeTurn; tras él, re-sort Gen 8/9).
3. **Cambios voluntarios** (`switch`, order 103): todos antes que cualquier movimiento (aunque el movimiento tenga prioridad +5). Se ordenan por velocidad del Pokémon **saliente** (la acción `switch` tiene `pokemon` = el que sale), con shuffle en empates. Cada `switchIn` inserta un `runSwitch` (101) y luego `resolveAction` marca `switchFlag=false`. Al ser consecutivos, `runSwitch` (`battle-actions.js:171-187`) los agrupa: ordena todos los activos por velocidad (`speedSort(allActive)` → **shuffle RNG si hay empates de velocidad**, incluido el entrante), fija `speedOrder`, y ejecuta `fieldEvent("SwitchIn", switchersIn)`, que procesa trampas (subOrder 4) y habilidades de entrada (subOrder 7) para cada switcher en orden de velocidad (manejadores ordenados por `order`/`priority`/`speed`/`subOrder`; `resolvePriority` resta el índice en `speedOrder` como desempate fino). Después, `eachEvent("Update")` (bayas).
4. **Acciones de order < 200**: `megaEvo` (104), `runDynamax` (105), `terastallize` (106) de cada Pokémon que lo pidió, antes de cualquier movimiento (no dependen de la velocidad del movimiento; dentro de su order, por velocidad del Pokémon con shuffle). Si dos Pokémon del mismo bando piden mega/tera/dynamax en el mismo turno, la elección del segundo es inválida (`side.js:536-571`: «You can only Mega-evolve/Terastallize once per battle»; verificado con Tera en dobles). Z-move no es acción aparte: transforma el propio movimiento (`getZMove`/`getActiveZMove`), `side.zMoveUsed` se marca al ejecutarlo (`battle-actions.js:263-269`).
5. **Movimientos** (order 200, prioridad del movimiento, velocidad, shuffle en empates): para cada acción de movimiento: `runMove` (chequeos de BeforeMove: sueño/congelación/flinch/confusión/parálisis, PP, Choice lock; `MoveUsed`; `useMove` → `trySpreadMoveHit` o `tryMoveHit`; después `AfterMoveSecondarySelf`, Dancer; `faintMessages`, `checkWin`), re-sort Gen 8/9, siguiente acción. Los Pokémon debilitados durante el turno se saltan su acción si aún no habían actuado (`runAction` case "move": si `!isActive` o `fainted` return false).
   - **`shift` (solo triples)**: acción del jugador para un Pokémon de extremo (ranura 0 o 2; el centro falla con «You can only shift from the edge to the center»). `runAction` hace `swapPosition(pokemon, 1)` (intercambia posiciones con el centro; log `|swap|p1a: Mew|1|`). Compite en la cola como order 200, prioridad 0, velocidad del usuario (verificado: Pidgeot 121 actuó antes que el Shift de Mew 120). Cuesta la acción del turno (no es cambio ni movimiento).
6. **Residual** (order 300): `runAction`: `updateSpeed()`, `fieldEvent("Residual")`, luego `faintMessages()`.
7. **Reemplazos** si hay activos faidos con `switchFlag` y banca viva (ver 2.5.3). Si no, `endTurn` (`battle.js:1336-1482`): `turn++`, fin de Dynamax, limpieza por activo (`moveThisTurn=""`, `newlySwitched=false`, `moveLastTurnResult=moveThisTurnResult`, `moveThisTurnResult=undefined`, desde turn>1 `usedItemThisTurn/statsRaised/statsLowered=false`, `hurtThisTurn=null`, `attackedBy` con `thisTurn=false` para fuentes activas y se eliminan las inactivas…), auto-centro de triples si ambos bandos tienen 1 Pokémon (`battle.js:1464-1471`), `makeRequest("move")`.

#### 2.5.3 Reemplazos (verificado en detalle)

- **Detección:** al vaciarse la cola, `checkFainted()` (`battle.js:2063-2072`) marca `switchFlag=true` a todo activo con `fainted`. En `runAction` (`battle.js:2368-2401`), si algún bando tiene `switchFlag`: si `canSwitch(side)` es false (no hay banca viva), se limpian sus `switchFlag`; si no, se ejecuta `BeforeSwitchOut` y se hace `makeRequest("switch")`, **pausando el turno** (no se ha llamado todavía a `endTurn`; el log no muestra `|turn|N+1` hasta después de los reemplazos).
- **Petición:** `getRequests("switch")` (`battle.js:1174-1182`) devuelve por bando `{ forceSwitch: [bool × N], side: … }` con `true` en cada ranura cuyo activo tiene `switchFlag`. Verificado: `forceSwitch=[true,false]` si cae p2a; `[true,true]` si caen ambos; en triples `[false,true,false]`.
- **Cuántos eligen:** `clearChoice` (`side.js:827-835`): `forcedSwitches = min(ranuras con switchFlag, banca viva)`; `forcedPasses = caídos − forcedSwitches`. El jugador debe enviar exactamente `forcedSwitches` cambios y `forcedPasses` `pass` (en cualquier orden de ranuras). Verificado con 2 caídos y 1 solo reserva: `"switch 3, pass"` mete a Pidgeot en p2a y deja p2b faido; `"pass, switch 3"` lo mete en p2b.
- **Asignación de ranura:** cada `switch`/`pass` de la cadena corresponde a la siguiente ranura con `switchFlag` en orden 0..N−1 (`getChoiceIndex`, `side.js:989-1008`). El `instaswitch` guarda `pokemon` = activo faido (ranura) y `target` = Pokémon de banca; `switchIn(target, pokemon.position)` mete al entrante en **la misma ranura**. Verificado: con `"switch 3, switch 4"` Pidgeot→p2a y Blissey→p2b; con `"switch 4, switch 3"` Blissey→p2a y Pidgeot→p2b. No se puede elegir dos veces el mismo Pokémon de banca (`switchIns`, `side.js:704-706`).
- **Orden de entrada:** las acciones `instaswitch` (order 3) se ordenan por `getActionSpeed`: `action.pokemon` es el **activo faido saliente**, así que la velocidad que cuenta es la del saliente (con shuffle si empatan). Después, el `runSwitch` agrupa los `instaswitch` consecutivos y `fieldEvent("SwitchIn", switchersIn)` ordena trampas/habilidades por la velocidad de los **entrantes** (con `speedSort(allActive)` y shuffle de empates). En la práctica, con reemplazos simultáneos de ambos bandos o de dos ranuras, el jugador ve un orden; lo que importa para CellZero: (a) los `Switched` se emiten por ranura; (b) las trampas y habilidades de entrada se procesan por switcher en orden de velocidad del entrante, tras aplicar todos los cambios; (c) `newlySwitched` del entrante queda limpio al terminar el `endTurn` de ese mismo paso (en el turno siguiente no cuenta como recién cambiado; el motor actual ya lo hace con `newlySwitched=false` en el paso de reemplazo).
- **Sin banca:** si el bando no tiene ningún Pokémon vivo, la partida acaba (no hay petición). Si un bando tiene menos activos que ranuras (p. ej. 1 vivo en dobles), `side.active` mantiene el objeto faido en la otra ranura y las acciones/objetivos lo ignoran (`foes()`/`allies()` filtran por hp); `getMoveRequestData` devuelve null para la ranura faida y `getChoiceIndex` auto-pasa.
- **Fin de combate:** `checkWin` (`battle.js:2133-2144`): si a un bando le quedan 0 Pokémon (`side.pokemonLeft`), gana el otro (`win(side)`); si **ambos** llegan a 0, en gen > 4 gana el bando del último Pokémon procesado de la cola de debilitamiento (`win(faintData.target.side)`), en gen ≤ 4 empate (`win(null)`). `faintMessages` (`battle.js:2073-2132`) procesa la cola en orden, emite `faint`, dispara `BeforeFaint`/`Faint`/`End` de habilidad y objeto, `clearVolatile(false)` (los faidos también pasan por `clearVolatile`, que pone `newlySwitched=true`), no ejecuta `End` de habilidades de Pokémon que no estaban activos.

#### 2.5.4 Mega, Tera, Dinamax y Z en dobles/triples

- **Límites por bando (no por Pokémon):** Mega 1 por combate (`choice.mega`; `runMegaEvo` anula `canMegaEvo` de todos los aliados, `battle-actions.js:1565-1579`); Dinamax 1 por combate (`side.dynamaxUsed`; `side.js:139-143 canDynamaxNow`, en dobles permitido para cualquiera de los dos activos mientras no se haya usado; verificado en `gen8doublescustomgame`: Mew L50→350/350 PS, Max Mindstorm); Tera 1 por combate (`choice.terastallize`; `terastallize` anula `canTerastallize` de los aliados, `battle-actions.js:1586-1617`; segundo intento en el mismo turno da error de elección); Z 1 por combate (`side.zMoveUsed`, `choice.zMove`, `moves.js` Z-crystals; `canZMove` `battle-actions.js:1229-1257`).
- **Por ranura:** la elección de Mega/Tera/Dinamax/Z se asocia al Pokémon de la ranura que usa el movimiento; las acciones extra (`megaEvo` 104, `runDynamax` 105, `terastallize` 106) van en la cola antes de todos los movimientos (tras los cambios) y no gastan el turno del movimiento (el mismo Pokémon usa su movimiento ese turno). Mega/Tera/Dinamax no se pueden combinar entre sí en el mismo Pokémon si la regla lo prohíbe (Cell Zero: Mega **o** Dinamax por combate; Tera y Z compatibles según diseño §6.4).
- En `gen9doublescustomgame` `canTerastallize` es el tipo Tera del set; en `gen9nationaldexag` no hay Dynamax (`gen !== 8`). CellZeroCore debe exponer estos flags con alcance de bando y ranura; el detalle de implementación de Mega/Tera/Dinamax/Z pertenece a M1k/M1l, pero el modelo multi-ranura ya debe reservar `side.megaUsed/zMoveUsed/dynamaxUsed/teraUsed` y `Choice.mega/teraType/dynamax/zMove`.

### 2.6 Habilidades, objetos y movimientos que cambian en dobles/triples

Cada ficha indica comportamiento verificado en Showdown 0.11.11 + referencia. «Dorado» = resultado de sonda real.

#### 2.6.1 Habilidades (lote A: imprescindibles en dobles)

| Habilidad | Comportamiento exacto | Ref. Showdown | Verificación / dorado |
|---|---|---|---|
| **Intimidate** | `onStart`: itera `pokemon.adjacentFoes()`; por cada rival vivo adyacente baja Atk −1 (ignora substituto). En dobles: **ambos rivales**. En triples: centro → los 3 rivales; extremo → los 2 adyacentes (no el extremo opuesto). Inmune: Own Tempo, Inner Focus, Oblivious, Scrappy (ya en motor), Clear Body/White Smoke/Hyper Cutter/Full Metal Body (pendientes), Substitute. Dispara Defiant (+2 Atk) / Competitive (+2 SpA) por cada bajada. Múltiples Intimidates se acumulan (−1 cada uno). | `abilities.js:2167-2181` | `intimidate_doubles`: p2a Pikachu y p2b Blastoise Atk −1 con Arcanine inicial; al cambiar Mew(Intimidate)→p1a ambos → −2. Triples: `triples_intimidate_edge`: Arcanine en p1a solo baja a p2b y p2c (p2a Mew intacto); en p1b baja a los 3. `intimidate_defiant_competitive`: Bisharp (Defiant) Atk +1 neto, Blissey (Competitive) Atk −1 y SpA +2. |
| **Follow Me** | Prioridad +2, target `self`, volátil `followme` duración 1 turno. En singles no redirige (no hay otro objetivo al que redirigir; `onTry` no lo prohíbe, a diferencia de Rage Powder que falla con `activePerHalf == 1`). Redirige movimientos de objetivo único (no spread, no `tracksTarget`); handler `onFoeRedirectTargetPriority: 1`; si dos Follow Me, gana el más rápido (verificado Togekiss > Clefable). No redirige a sí mismo (validTargetLoc con `normal` excluye self). | `moves.js:6100-6130` | `followme_redirect`: Clefable Follow Me (+2) redirige Thunderbolt de Mew (que apuntaba a Blastoise) → Clefable 170→132. `two_followme_faster_wins`: Togekiss recibe el Thunderbolt (160→98, 62 de daño supereficaz). `surf_ignores_followme`: Surf golpea a Clefable, Blastoise y aliado Snorlax sin redirección. |
| **Rage Powder** | Igual que Follow Me pero prioridad +2, `onTry` exige `activePerHalf > 1` (falla en singles), y el atacante debe superar `runStatusImmunity("powder")` (inmune si tipo Planta, habilidad Overcoat, objeto Safety Goggles). | `moves.js:14631-14665` | `ragepowder_overcoat_not_redirected`: Mew (no inmune) redirigido a Amoonguss (Tackle 189→168); Venusaur con Overcoat no redirigido → golpea a Blastoise (154→141). `ragepowder_safetygoggles_vs_overgrow`: Venusaur con Gafas Protectoras tampoco es redirigido. |
| **Helping Hand** | Prioridad +5, target `adjacentAlly`, targetLoc obligatorio. Añade volátil `helpinghand` al aliado (dura 1 turno); `onTryHit`: falla si el objetivo ni es `newlySwitched` ni `queue.willMove(target)` (si ya actuó este turno). `onBasePowerPriority: 10`, `chainModify(1.5)` (×1.5 a la potencia base; en triples dos Helping Hand al mismo objetivo se acumulan: `onRestart` multiplica `1.5×1.5=2.25`). Se aplica antes de la fórmula de daño (y por tanto el ×0.75 de spread se aplica después). | `moves.js:8609-8645` | `helpinghand_surf_doubles`: Mew HH (+5) a Pikachu; Pikachu Surf (potencia 90×1.5=135) → Mew aliado 175→153 (−22), Snorlax 235→214 (−21), Blastoise 154→143 (−11). `triples_helpinghand_center_to_left/right`: válido a ambos aliados adyacentes; desde extremo a aliado lejano inválido. |
| **Friend Guard** | `onAnyModifyDamage`: si el objetivo no es el poseedor y es aliado suyo → `chainModify(0.75)` al daño final (ModifyDamage). No protege al propio poseedor. En triples, dos aliados con Friend Guard escoltando al centro encadenan 0.75×0.75. | `abilities.js:1508-1518` | `friendguard_spread` vs `baseline_no_friendguard`: Dazzling Gleam de Mew a Blissey(Friend Guard)+Snorlax: Snorlax 235→219 (−16) con Friend Guard vs 235→214 (−21) sin; Blissey (poseedora) 330→312 (−18) igual en ambos. |
| **Telepathy** | `onTryHit(target, source, move)`: si `target !== source && target.isAlly(source) && move.category !== "Status"` → inmune (devuelve null; log `-activate|…|ability: Telepathy`). Solo movimientos dañinos de aliados; los de estado sí le afectan. | `abilities.js:4874-4884` | `surf_ally_telepathy`: Surf de Mew con aliado Gardevoir Telepathy deja a Gardevoir intacto; Pikachu y Blastoise reciben ×0.75; sin tirada de precisión para Gardevoir. |
| **Battery** | `onAllyBasePowerPriority: 22`: si el atacante es aliado distinto del poseedor y el movimiento es **Especial** → `chainModify(5325/4096)` ≈ ×1.3 a la potencia base. No afecta al propio poseedor. | `abilities.js:326-338` | `battery_ally_thunderbolt`: Thunderbolt de Mew a Snorlax 235→194 (−41) vs baseline 235→203 (−32). |
| **Power Spot** | Igual que Battery (`onAllyBasePowerPriority: 22`, `5325/4096`) pero para **cualquier** movimiento dañino (físico o especial) del aliado; no al poseedor. | `abilities.js:3346-3356` | `powerspot_ally_thunderbolt`: mismo 235→194. |
| **Healer** | `onResidualOrder: 5, onResidualSubOrder: 3`: por cada aliado **adyacente** vivo con estado no vacío: `randomChance(3,10)` → cura su estado (log `-activate|…|ability: Healer`, `-curestatus`). En triples el centro puede curar a ambos extremos (una tirada por aliado con estado). | `abilities.js:1795-1810` | `healer_cures_ally_burn`: Blissey con Healer + Snorlax quemado por Will-O-Wisp; en el residual del mismo turno `random(10)=0` → cura brn y no recibe daño de quemadura (Snorlax 235/235). |
| **Sweet Veil** | `onAllySetStatus`: inmuniza el sueño (`slp`) a todos los aliados vivos, incluido el propio poseedor (log `-block|objetivo|ability: Sweet Veil|[of] poseedor`). También bloquea Yawn (`onAllyTryAddVolatile`). | `abilities.js:4734-4752` | `sweetveil_blocks_sleep_ally`: Spore de Mew a Snorlax con aliada Blissey Sweet Veil → bloqueado; consume 1 tirada de precisión, no la de sueño. |
| **Flower Veil** | `onAllyTryBoost`: bloquea bajadas de estadísticas a aliados de tipo Planta (incluido el poseedor si es Planta), salvo si la fuente es el propio objetivo (`source && target === source` no se bloquea); `onAllySetStatus`: bloquea estados a aliados Planta causados por movimientos no secundarios y por Synchronize (no Yawn, no secundarios); `onAllyTryAddVolatile` bloquea Yawn. | `abilities.js:1394-1428` | `flowerveil_blocks_growl_grass_ally`: Growl de Mew (allAdjacentFoes) baja Atk a Blissey (no Planta) pero `-block` a Venusaur (Planta); 2 tiradas de precisión. |
| **Storm Drain / Lightning Rod** | `onTryHit(target, source, move)`: si `target !== source` y tipo Agua/Eléctrico → inmune + SpA +1 (si SpA ya a +6, log `-immune`). `onAnyRedirectTarget`: redirige movimientos de Agua/Eléctrico de objetivo único (desde cualquier fuente, también aliados) si `validTarget(poseedor, source, move.target)` (con `randomNormal`/`adjacentFoe` validan como `normal`). No redirigen movimientos de área (`allAdjacent`/`allAdjacentFoes`). No redirigen `pledgecombo`. | `abilities.js:4584-4600`, `2317-2336` | `lightningrod_redirect`: Thunderbolt de Mew a Blastoise redirigido a Raichu; inmune, SpA +1, **sin tiradas** (TryHit filtra antes de precisión). `discharge_vs_lightningrod`: Discharge (área) no se redirige; Raichu +1 SpA; Snorlax 235→214, Blastoise 154→110 (supereficaz); 2 tiradas de precisión y 2 de secundario. `stormdrain_redirects_ally_watergun`: Water Gun del aliado Blastoise a Mew redirigido a Raichu → +1 SpA, sin daño. |
| **Dancer** | Implementada en `runMove` (`battle-actions.js:279-299`): si el movimiento usado tiene `flags.dance`, hizo algo (`moveDidSomething`) y no es externo, todos los demás activos vivos con Dancer (de ambos bandos) lo copian inmediatamente con `runMove(..., {externalMove:true})` (sin PP, sin LockMove), ordenados por `storedStats.spe` desc (stat base, no efectiva) y `abilityState.effectOrder`; el objetivo copiado es el objetivo original si es rival del bailarín y el usuario original era aliado suyo; si no, el usuario original; luego `getLocOf` del bailarín. Los Dancer copiados no vuelven a disparar Dancer (`isExternal`). El Dancer sigue con su acción propia del turno después. | `battle-actions.js:279-299`; `abilities.js:800-806` | `dancer`: Mew Swords Dance → Oricorio (Dancer) copia Swords Dance (+2 Atk) inmediatamente con log `-activate|p1b: Oricorio|ability: Dancer` y `|move|p1b: Oricorio|Swords Dance|p1b: Oricorio|[from] ability: Dancer`; luego Oricorio hace su Splash. |
| **Plus / Minus** | `onModifySpA` (prioridad 5): si el Pokémon tiene un aliado activo (vivo) con Plus o Minus → SpA ×1.5 (`chainModify`). No se activa por sí solo. | `abilities.js:2615-2630`, `3252-3264` | No sondeado aún; aplicar en `EffectiveSpA`/`CalcDamage`. |
| **Defiant / Competitive** | `onAfterEachBoost`: si una fuente rival (no aliada) baja alguna stat al poseedor → Defiant +2 Atk / Competitive +2 SpA (inmediato, sin tirada). Con Intimidate en dobles, cada Intimidate es un evento separado. | `abilities.js:871-888`, `619-636` | `intimidate_defiant_competitive`: ver arriba. |
| **Hospitality** | `onSwitchInPriority: -2`, `onStart`: cura 1/4 (`baseMaxhp / 4`) a cada aliado **adyacente** vivo (no a sí mismo). | `abilities.js:1852-1864` | Pendiente de sonda (inmediato). |
| **Costar** | `onSwitchInPriority: -2`, `onStart`: copia los boosts y ciertos volátiles del primer aliado activo (`allies()[0]`). | `abilities.js:672-688` | Pendiente / lote B. |
| **Aroma Veil** | `onAllyTryAddVolatile`: bloquea attract, disable, encore, healblock, taunt, torment a aliados (incluido el poseedor). | `abilities.js:228-240` | Requiere modelar volátiles de control; lote C. |
| **Clear Body / White Smoke / Hyper Cutter / Big Pecks / Keen Eye / Full Metal Body** | Bloquean bajadas de stats del rival (Clear Body/White Smoke/Full Metal Body), Atk (Hyper Cutter), Def (Big Pecks), precisión (Keen Eye). | `abilities.js` | Lote B (necesarios con Intimidate en dobles). |
| **Otros con `onAlly*` / adyacencia** | `onAllyBasePower` (Battery, Power Spot, Steely Spirit ×1.5 Acero aliado), `onAllyModifyAtk` (Flower Gift), `onAllyModifySpD` (Flower Gift), `onAnyRedirectTarget` (Storm Drain/Lightning Rod), `onAllyTryBoost` (Flower Veil), `onAllySetStatus` (Sweet Veil, Flower Veil), `onAllyStatLowered`…; `Symbiosis`, `Receiver`, `Supreme Overlord` (cuenta `side.totalFainted`, tablas 4096/4506/4915/5325/5734/6144), `Supreme Overlord`, `Gulp Missile`, `Commander`, `Zero to Hero`… | `abilities.js` | Inventariar con `grep onAlly` antes de M1n; lote B/C. |

#### 2.6.2 Movimientos de apoyo relevantes en dobles/triples

| Movimiento | Comportamiento exacto | Ref. | Verificación |
|---|---|---|---|
| **Coaching** | target `adjacentAlly` (elegir aliado), +1 Atk y +1 Def al aliado (no al usuario), `accuracy: true`, sin `protect`. | `moves.js:2624-2638` | Incluido en datos (`boosts`), la lógica multiobjetivo lo cubre; pendiente sonda directa. |
| **Decorate** | target `normal` (puede ser aliado **o rival** adyacente), +2 Atk y +2 SpA, `accuracy: true`, sin flag protect (atraviesa Protect). | `moves.js:3444-3456` | `howl_lifedew_decorate_healpulse`: Mew Decorate a Pikachu aliado (−2) → Pikachu Atk +2, SpA +2. |
| **After You** | target `normal` (aliado o rival). `onHit`: si `activePerHalf === 1` falla; busca `queue.willMove(target)` (acción de movimiento pendiente); si existe `queue.prioritizeAction(action)` (order 3, al frente de la cola) y log `-activate|target|move: After You`; si no (ya actuó / no va a moverse) falla. | `moves.js:216-236`; `battle-queue.js:176-186` | `afteryou_prioritizes_ally`: Mew (120) After You a Snorlax (50); Snorlax Tackle a Pikachu actúa justo después de Mew, antes que Pikachu (110) y Blastoise (98). |
| **Instruct** | target `normal`. `onHit`: repetir el último movimiento del objetivo (`target.lastMove`) inmediatamente. Requisitos: existe `lastMove`; no tiene flag `failinstruct`; no es Z/Max; no tiene flags `charge`/`recharge`; objetivo sin `beakblast`/`focuspunch`/`shelltrap`; PP del movimiento > 0. Crea una acción con `queue.prioritizeAction(queue.resolveAction({choice:"move", pokemon:target, moveid, targetLoc:target.lastMoveTargetLoc})[0])` (se ejecuta antes de lo siguiente); el objetivo conserva además su acción propia del turno si aún no la hizo. | `moves.js:9669-9705` | `instruct_ally_tackle2`: turno 2 Mew Instruct a Snorlax (que había hecho Tackle turno 1) → Snorlax Tackle inmediato a Blastoise (129→104), luego Blastoise/Snorlax/Snorlax propios (Snorlax repite su Tackle elegido: 104→79). Requiere `lastMoveId`/`lastMoveTarget` por Pokémon y `lastMoveResult`. |
| **Ally Switch** | prioridad +2, target `self`, `onPrepareHit` añade volátil `allyswitch` y `onHit` valida: solo dobles o triples; en triples falla si `position === 1` (centro); `newPosition = position === 0 ? active.length - 1 : 0` (dobles: 0↔1; triples: 0↔2); falla si la ranura destino está vacía o faida; `swapPosition(pokemon, newPosition, "[from] move: Ally Switch")` (log `|swap|p1a: Mew|1|[from] move: Ally Switch`). Volátil `allyswitch`: duración 2 turnos, contador inicial 3; al reusar mientras está activo (`onRestart`) `randomChance(1, counter)` (3 → 9 → 27 …; si falla borra el volátil y el movimiento falla). | `moves.js:323-370`; `battle.js:1308-1325` | `allyswitch_doubles_repeat`: turno 1 Mew p1a Ally Switch ↔ Snorlax p1b (slots intercambiados, `p1a=Snorlax`, `p1b=Mew`); turno 2 Mew en p1b reusa → `random(3)` (raw 0 éxito), vuelve a p1a; turno 3 reusa → `random(9)` (raw 0 éxito). |
| **Howl** | target `allies` → sube +1 Atk al usuario **y a todos los aliados vivos** (en dobles ambos; en triples los 3). `spreadHit=true` (log `[spread]`), sin ×0.75 (estado). | `moves.js:9045`; datos | `howl_lifedew_decorate_healpulse`: Mew Howl → Mew y Pikachu Atk +1; 4 tiradas `random(2)` de objetivo (`allies` no está en la lista self de `getRandomTarget`). |
| **Life Dew** | target `allies` → cura 1/4 (`heal:[1,4]`) a cada aliado vivo incluido el usuario; por objetivo, si está a PS lleno `-fail|objetivo|heal` (no invalida la curación de los demás). `[spread]`. | datos (`lifedew`, `heal [1,4]`) | `G_lifedew_heal`: Mew dañado 175→120 por Hydro Pump; Life Dew cura a Mew 120→164 (round(175×1/4) = round(43.75) = 44) y `-fail heal` a Snorlax lleno; 4 tiradas `random(2)` de objetivo. |
| **Jungle Healing / Lunar Blessing** | target `allies`: curan `modify(maxhp, 0.25)` (1/4) y curan el estado (`cureStatus`) a cada aliado vivo incluido el usuario; Lunar Blessing tiene además `flags.dance` (lo copia Dancer). Mismo patrón `allies` que Life Dew. | `moves.js:9882`, `10573` | Lote B (fáciles una vez `allies` funcione). |
| **Heal Pulse** | target `any` (cualquier otro activo, aliado o rival, sin adyacencia en triples); cura 50% del PS máximo del objetivo (Mega Launcher 75%); si el objetivo está a PS lleno falla (`-fail|target|heal`). No está en `MoveData.heal` (efecto `onHit`), hay que modelarlo explícitamente. | `moves.js:8438-8460` | `G_healpulse_and_lifedew`: Mew Heal Pulse a Pikachu dañado (83/110) → 110/110 (+27, tope); sin RNG. `triples_any_far_ally/foe`: válido a p1c y p2a desde p1a en triples. |
| **Floral Healing** | target `normal`; cura 50% (2/3 en Grassy Terrain); falla a PS lleno. | `moves.js:5869-5884` | Lote B (requiere terreno). |
| **Dragon Darts** | `smartTarget: true`; `getSmartTargets` (`pokemon.js:443-454`): 2 golpes, objetivo elegido y su primer `adjacentAllies()` vivo (en dobles el otro activo del rival; en triples, el primer aliado adyacente en orden de ranura). Si el segundo no existe/vive, `smartTarget=false` y los 2 golpes van al primero con `spreadHit` falso. Sin ×0.75. | `pokemon.js:443-454`; `battle-actions.js:468,781-786` | Pendiente sonda (lote B). |
| **Snipe Shot** | `tracksTarget: true`: ignora redirección y `originalTarget` activo (si el objetivo original sigue activo, se mantiene; si no, `getTarget` cae a `getRandomTarget`). | `pokemon.js`/moves data | Lote B. |
| **Explosion / Self-Destruct / Misty Explosion** | `selfdestruct: "always"` → `useMove` llama `faint(usuario, usuario, move)` antes de calcular objetivos (gen≠4), y luego golpea `allAdjacent` (aliados incluidos) con ×0.75; el usuario queda en cola de debilitamiento. | `battle-actions.js:421-423` | Lote B (requiere autodebilitamiento y `selfdestruct`). |
| **Diamond Storm / Make It Rain** | `self` con `chance` (Diamond Storm 50% Def +2) o sin (Make It Rain SpA −1): una sola tirada `random(100)` por uso, tras dañar a todos los objetivos. | datos + `selfDrops` | Make It Rain verificado (SpA −1 una vez; 1 tirada `random(100)`). |
| **Acupressure / Coaching / Heal Pulse / Decorate con objetivo aliado** | Validación de objetivo (`adjacentAllyOrSelf`, `adjacentAlly`, `any`, `normal`) ya cubierta por §2.2. | | |

#### 2.6.3 Objetos que cambian en dobles/triples

- **Safety Goggles**: inmunidad a polvo (Rage Powder no redirige; Spore/Sleep Powder no afectan); verificado contra Rage Powder.
- **Restos / Baya Zidra / Baya Ziuela / Casco Dentado / Vidasfera / Banda Focus / Cinta Experto / etc.** (ya modelados): funcionan por Pokémon activo; los efectos de fin de turno se ordenan por `onResidualOrder`/`SubOrder` y **velocidad** entre todos los activos (con shuffle en empates); Restos cura a cada activo que lo lleve; Casco Dentado se dispara por cada golpe de contacto a su poseedor aunque el atacante esté golpeando a varios con un movimiento de área (uno por objetivo con contacto); Vidasfera un retroceso por uso (no por objetivo); Baya Zidra se comprueba en `eachEvent("Update")` tras cada golpe/acción/residual.
- **Covert Cloak** (bloquea secundarios; lote B/C), **Eject Button / Eject Pack / Red Card** (fuera), **Weakness Policy** (fuera), **Room Service** (fuera), **Mirror Herb** (fuera), **Punching Glove** (fuera), **Loaded Dice** (multi-golpe; fuera).
- **Objetos de equipo de dobles**: ninguno requiere cambio de modelo; los objetos consumidos se vacían por Pokémon.

#### 2.6.4 Lista priorizada de modelado

**Lote A (núcleo dobles, imprescindible para M1m):**
1. Multi-ranura, objetivos, adyacencia, `getMoveTargets`, redirección (Follow Me/Rage Powder/Storm Drain/Lightning Rod), `trySpreadMoveHit`/`spreadMoveHit` con ×0.75, orden de objetivos y eventos por ranura.
2. Cola con prioridades/velocidad/shuffle, switch phase, reemplazos por ranura, triples Shift, auto-centro, `eachEvent`/`fieldEvent` residual sobre todos los activos, `NewlySwitched`/`hurtThisTurn`/`hitByFoe`/`timesAttacked` por Pokémon.
3. Intimidate (adyacentes), Helping Hand, Telepathy, Friend Guard, Battery, Power Spot, Healer, Sweet Veil, Flower Veil, Storm Drain/Lightning Rod, Dancer (+ `flags.dance` en datos), Defiant/Competitive, Plus/Minus, Hospitality.
4. Movimientos: `allies`/`all`/`allyTeam`/`foeSide`/`allySide` con su semántica multiobjetivo, Howl, Life Dew, Heal Pulse, Coaching, Decorate, After You, Ally Switch, Instruct (si se añade `lastMoveId`), Heal Pulse, Dragon Darts (`smartTarget`), Snipe Shot (`tracksTarget`), Make It Rain/Diamond Storm (`self` una vez).
5. Objetos: Safety Goggles; revisar Restos/Baya Zidra/Casco Dentado/Vidasfera/Focus Sash en multi-ranura.

**Lote B (rápido tras A):** Floral Healing (con Grassy Terrain), Jungle Healing, Lunar Blessing, Aromatherapy/Heal Bell (`allyTeam`, curar estado a todo el equipo), Clear Body/White Smoke/Full Metal Body/Hyper Cutter/Big Pecks/Keen Eye (bloqueo de bajadas), Steely Spirit (Acero aliado ×1.5), Flower Gift, Costar, Supreme Overlord (con `totalFainted`), Explosion/Self-Destruct/Misty Explosion, Covert Cloak, Loaded Dice, Wide Guard (bloquea `allAdjacent`/`allAdjacentFoes` al lado), Quick Guard (bloquea prioridad > 0.1 al lado), Mat Block, Crafty Shield, Teatime, Magic Bounce (rebote a lado), Good as Gold, Dazzling/Queenly Majesty/Armor Tail (bloqueo de prioridad a aliados).

**Lote C (avanzado o depende de sistemas aún no modelados):** Aroma Veil, Taunt/Encore/Disable/Torment/Heal Block (volátiles de control), Helping Hand en Z, Instruct sobre movimientos de dos turnos, Sky Drop, Dragon Cheer, Acupressure, Instruct+Choice, Ally Switch + hazards/condiciones de ranura (Wish/Healing Wish/Lunar Dance/Revival Blessing), Substitute (daño a sustituto en área, bloqueo de Intimidate/estados), Wide Guard interacción con spread, Pledge moves, Instruct, Magic Room/Wonder Room, Court Change, Heal Block, Instruct, etc.

**Fuera de M1m (documentado):** freeforall (0.5), multi-batalla (`multi`/`allySide`), Rotation, Sky Battle, Inverse, hackmons, `dragIn` (Roar/Whirlwind/Dragon Tail) — se puede posponer a M1n, pero el modelo de ranuras/`forceSwitchFlag` debe dejarlo fácil; switches por U-turn/Volt Switch/Flipturn/Baton Pass (auto-switch a mitad de turno: requieren cola persistente y pausa de `Step()`); `Revival Blessing`; `Z-Moves`/`Mega`/`Tera`/`Dynamax` (M1k/M1l; reservar campos y límites por bando).

### 2.7 Lados, campo, clima, resets y estado por Pokémon

**Lados (`Side`) — compartidos por todos los activos del bando:**
- `sideConditions` por bando (`side.js:223-265`): Stealth Rock, Spikes (1-3), Toxic Spikes (1-2), Sticky Web, Reflect, Light Screen, Aurora Veil, Tailwind, Safeguard, Mist, Wide Guard, Quick Guard, Crafty Shield, Lucky Chant, Mat Block… Todas afectan al **lado** (p. ej. Reflect reduce daño físico a **ambos** activos; Tailwind duplica la velocidad de **ambos** activos; las trampas se aplican a cada Pokémon que entra, incluidos los reemplazos; Defog/Rapid Spin limpian el lado). Ya hay `SideConds` en `CcBattle.h`; añadir pantallas/Tailwind como campos del mismo struct y `SideLayers`/consulta.
- `slotConditions` por **ranura** (`side.js:103-104`, 266-305): `Wish`, `Healing Wish`, `Lunar Dance`, `Revival Blessing` se guardan en `slotConditions[posición]`; si el Pokémon cambia de sitio (Ally Switch/Shift) la condición se queda en la ranura, no en el Pokémon. El modelo CellZero debe decidir si guarda `slotConditions[side][slot]` indexado por ranura activa.
- **Trampas al entrar:** en `fieldEvent("SwitchIn", switchers)` (subOrder 4) se ejecutan antes de las habilidades de entrada (subOrder 7), por switcher en orden de velocidad del entrante; dentro de cada switcher, las trampas en orden de creación (`sides[side].order`). Con varios entrantes (cambios simultáneos o reemplazos múltiples), cada uno recibe trampas/habilidad en el orden de `speedOrder` (que se genera con `speedSort(allActive)` y shuffle de empates en `runSwitch`). Ya implementado en singles; generalizar a N switchers y N activos.
- **Clima y terreno** son de campo (globales): afectan a todos los activos. `Weather` se tickea en `onFieldResidualOrder: 1`: `eachEvent("Weather")` recorre todos los activos vivos ordenados por velocidad (con shuffle de empates) y luego `eachEvent("Update")` (Gen 7+). El daño de arena/granizo y las habilidades de clima (Dry Skin, Rain Dish, Ice Body, Solar Power, etc.) se aplican por activo. Los setters de clima al entrar (Drizzle/Drought/Sand Stream/Snow Warning) se resuelven en `SwitchIn` por velocidad/orden de entrada, con el más lento sustituyendo al más rápido (ya modelado en singles; generalizar a múltiples entrantes por turno). Terrenos (Electric/Grassy/Psychic/Misty) y pantallas/Tailwind están aún fuera (M1j): reservar `Field` con `terrain`, `trickRoom`, `pseudoWeather`.
- **Resets al salir/entrar/debilitarse:** al salir (`clearVolatile`/`switchIn`, `pokemon.js:1084-1129`, `battle-actions.js:106-134`): boosts a 0, se pierden volátiles (confusión, flinch, Helping Hand, Follow Me, Rage Powder, Ally Switch, Choice lock, etc.), se restaura habilidad/objeto base (no aplica aún), `lastMove=null`, `attackedBy=[]`, `hurtThisTurn=null`, `newlySwitched=true` (en el saliente; ver más abajo), etapa de tóxico se reinicia (`toxic` counter vuelve a 1 al salir; ya en singles), Natural Cure cura estado al salir, Regenerator (fuera). `timesAttacked` **no** se reinicia al cambiar (Showdown 0.11.11; ya documentado en README). Al debilitarse: `clearVolatile(false)` (mismos resets; el objeto faido conserva `newlySwitched=true` y pierde volátiles). Los cambios de habilidades/objetos de entrada (Intimidate, clima, Hospitality, Costar, etc.) se disparan en `SwitchIn` para cada entrante, en orden de velocidad.
- **Estado por Pokémon/turno (multi-ranura):**
  - `timesAttacked` (Rage Fist): +1 por golpe que acierta (cada golpe de multi-golpe; cada objetivo de área por separado; daño fijo también; aliados incluidos); persiste al cambiar; NO se reinicia al debilitarse (da igual).
  - `newlySwitched`: `true` para el Pokémon que entra por cambio voluntario durante ese turno; `false` en iniciales y tras el `endTurn` (en Showdown: `clearVolatile` del saliente pone `newlySwitched=true` en el saliente; el entrante que ya había estado activo lo conserva; `endTurn` lo pone false a los activos; el resultado práctico en CellZeroCore actual —iniciales false, entrante de cambio voluntario true durante el turno, entrante por reemplazo false en el turno siguiente, limpieza al final del turno— es correcto y debe mantenerse por Pokémon, limpiando solo ranuras activas).
  - `hurtThisTurn` (Assurance): true si recibió daño este turno por cualquier fuente (ataque aliado/rival, confusión, retroceso, residual); en Showdown es el valor de PS tras el daño (`target.hurtThisTurn = target.hp`, truthy) y se limpia a `null` en `endTurn`; mantener booleano por Pokémon es suficiente; limpiar en el cleanup de fin de turno de todas las ranuras activas.
  - `hitByFoeThisTurn` (Avalanche/Revenge): en Showdown se consulta `pokemon.attackedBy.some(p => p.source === target && p.damage > 0 && p.thisTurn)` donde `target` es el objetivo del movimiento. En dobles/triples un simple bool no basta: guardar `attackedBy` por Pokémon (lista de `{sourceSide, sourceSlot, moveId, damage, turn}` o máscara de fuentes que le hicieron daño este turno) y comprobar la fuente concreta. Limpiar en `endTurn` (las entradas de fuentes que siguen activas pasan a `thisTurn=false`; las de fuentes inactivas se eliminan).
  - `lastTurnMoveFailed`/`moveThisTurnResult`: por Pokémon (ya existe en singles; generalizar a `[2][3]` o campo en `BattlePokemon`).
  - `choiceLockSlot`: por Pokémon (ya existe); se limpia al salir.
  - `flinch`: por Pokémon, se limpia al final del turno y al salir; si un Pokémon es golpeado por Rock Slide y luego le toca actuar, se salta el turno; el flinch se aplica por objetivo (cada objetivo tira su secundario).
  - `confusionTime`, `statusCounter`, `lastMoveId`/`lastMoveTarget` (Instruct/Encore), `volatiles` (Helping Hand, Follow Me, Rage Powder, Ally Switch counter, etc.): por Pokémon.
  - `activeTurns`, `previouslySwitchedIn`, `statsRaisedThisTurn`/`statsLoweredThisTurn` (Alluring Voice…): por Pokémon si se modelan.

---

## 3. Plan de refactor de `Battle` para N activos (1/2/3) sin romper singles

### 3.1 Principios

1. **Singles intacto:** mismos eventos, mismo orden, mismo consumo de RNG, misma API. Los 78 tests actuales (1.311 checks) deben pasar **sin modificarlos**. El camino singles no debe llamar a RNG nuevo ni a helpers multi-ranura con efectos laterales distintos.
2. **Un solo modelo:** nada de ramas paralelas de estado; singles es el caso `activeCount == 1` del mismo código multi-ranura.
3. **Índice de equipo estable:** `team[side]` no se reordena nunca (a diferencia de Showdown). `active[side][slot]` = índice en `team[side]` (o −1 si la ranura está vacía/sin banca). La identidad de un Pokémon es `(side, teamIndex)`; su ranura es dinámica (`SlotOfTeamIndex`).
4. **Datos estables:** `BattlePokemon` conserva su identidad al cambiar de ranura (Ally Switch/Shift solo cambian `active[side][slot]`); los flags de turno viven en `BattlePokemon`.
5. **RNG fiel en multi-ranura:** funciones `RandomTarget`/`ShuffleRange` consumen RNG exactamente donde Showdown lo hace cuando `activeCount > 1`; en singles se conserva el comportamiento actual (empate `Random(2)`).

### 3.2 Modelo de estado propuesto

```cpp
enum class BattleFormat : uint8_t { Singles = 1, Doubles = 2, Triples = 3 };
constexpr int kMaxActive = 3;

struct SlotRef {
    int side = -1;
    int slot = -1;
    bool Valid() const { return side >= 0 && side <= 1 && slot >= 0 && slot < kMaxActive; }
    bool operator==(const SlotRef& o) const { return side == o.side && slot == o.slot; }
    bool operator!=(const SlotRef& o) const { return !(*this == o); }
};
```

En `Battle` (privado):

```cpp
BattleFormat format = BattleFormat::Singles;
int activePerHalf = 1;                              // == (int)format
std::array<int, kMaxActive> active[2] = {{0,-1,-1},{0,-1,-1}}; // team index por ranura; -1 = vacia
// Choice por ranura (en singles solo se usa [side][0]):
struct Choice {
    ChoiceKind kind = ChoiceKind::None; // None, Move, Switch, Shift, Replacement (o reutilizar Switch con flags)
    int index = -1;          // Move: indice de movimiento 0..3; Switch: teamIndex (estable) de banca
    int targetSide = -1;     // -1 = sin objetivo explicito (spread/self/lado/campo)
    int targetSlot = -1;     // ranura objetivo en targetSide si targetSide >= 0
    bool megax = false, megay = false; // reservado M1k
    bool zMove = false, dynamax = false, terastallize = false;
    std::string teraType;    // reservado M1l
};
std::array<std::array<Choice, kMaxActive>, 2> chosen;         // elecciones normales por ranura
std::array<std::array<bool, kMaxActive>, 2> replacementDone; // ranuras ya resueltas en paso de reemplazo
// Estado de bando:
struct SideState {
    SideConds conds;                 // trampas + pantallas/Tailwind (ampliar)
    bool megaUsed = false, zMoveUsed = false, dynamaxUsed = false, teraUsed = false;
};
SideState sides[2];
// Estado de turno/cola:
std::array<std::array<int, kMaxActive>, 2> pendingMove{};    // willMove por ranura
std::array<std::array<int, kMaxActive>, 2> turnMoveResult{}; // 0 sin definir, 1 exito, 2 fallo
std::array<std::array<bool, kMaxActive>, 2> flinchApplied... // si hiciera falta
// Cola persistente (futuro mid-turn switch, U-turn): 
struct QueuedAction { int side, slot, moveIndex; int targetSide=-1, targetSlot=-1; int priority; int speed; int order; };
std::vector<QueuedAction> queue; bool midTurn = false;
```

`BattlePokemon` añade (al final, con valores por defecto para no romper agregados existentes):

```cpp
// Estado de apoyo multi-ranura:
std::string lastMoveId;        // ultimo movimiento usado con exito (Instruct/Encore)
int lastMoveTargetSide = -1, lastMoveTargetSlot = -1;
int helpingHandStacks = 0;     // 1 = x1.5; 2 = x2.25 (triples)
bool followMe = false; int followMePriority = 1;   // o volatile struct
bool ragePowder = false;
int allySwitchCounter = 0;     // 3, 9, 27...
// attackedBy ligero para Avalanche/Revenge en multi-ranura:
uint8_t damagedByMask[2] = {0,0}; // bit s: alguna ranura del bando s le hizo dano este turno (o lista de fuentes)
// (alternativa recomendada: small vector de {side, slot, damage, turn})
```

(Se puede agrupar en un `struct Volatiles` si se prefiere; lo importante es que sea por `BattlePokemon`.)

**Invariantes:**
- `activePerHalf == (int)format`; en singles `active[side][0]` es el activo (nunca −1 mientras haya vivos), `active[side][1..2] == -1`.
- `active[side][slot]` es un índice válido de `team[side]` o −1. Un activo puede estar debilitado (sigue en su ranura hasta ser reemplazado); una ranura −1 solo ocurre cuando no hay banca viva que la ocupe.
- Un mismo `teamIndex` no puede aparecer en dos ranuras del mismo bando.
- `BenchIndices(side)` = índices de `team[side]` con `!fainted` y que no están en `active[side]`.
- `NeedsReplacement(side)` = existe alguna ranura con activo faido **y** `BenchIndices(side)` no vacío **y** aún hay ranuras caídas sin asignar en el paso actual. `NeedsReplacement(side, slot)` = `active[side][slot] >= 0 && team[side][active[side][slot]].fainted && !replacementDone[side][slot] && hay banca disponible`.
- El número de reemplazos a pedir = `min(ranuras faidas, |BenchIndices|)`.

### 3.3 API pública propuesta (compatible con singles)

```cpp
class Battle {
public:
    // Constructores existentes (singles, equipo 1v1 o equipos):
    Battle(const CcData& data, std::vector<BattlePokemon> team1, std::vector<BattlePokemon> team2, IBattleRng& rng);
    Battle(const CcData& data, BattlePokemon p1, BattlePokemon p2, IBattleRng& rng);
    // Nuevo constructor con formato (orden del vector = orden de equipo; los N primeros vivos son activos iniciales):
    Battle(const CcData& data, BattleFormat format, std::vector<BattlePokemon> team1,
           std::vector<BattlePokemon> team2, IBattleRng& rng);

    BattleFormat Format() const { return format; }
    int ActivePerHalf() const { return activePerHalf; }

    void Start();

    // --- Singles (ranura 0), se mantienen tal cual ---
    void ChooseMove(int side, int moveIndex);
    void ChooseSwitch(int side, int teamIndex);
    bool HasChosen(int side) const;
    bool BothChosen() const;
    // --- Multi-ranura ---
    // moveIndex = 0..3; targetSide/targetSlot = -1 si el movimiento no admite objetivo explicito.
    // Devuelve false (y no registra eleccion) si la eleccion es invalida para esa ranura.
    bool ChooseMove(int side, int slot, int moveIndex, int targetSide = -1, int targetSlot = -1);
    bool ChooseSwitch(int side, int slot, int teamIndex); // slot = ranura del activo que sale; teamIndex = indice ESTABLE de banca
    bool ChooseShift(int side, int slot);                 // solo triples: ranura 0 o 2 -> intercambia con 1
    // Reemplazos: se elige ranura caida y teamIndex de banca; el entrante ocupa esa misma ranura.
    bool ChooseReplacement(int side, int slot, int teamIndex); // alias de ChooseSwitch en fase de reemplazo
    bool HasChosen(int side, int slot) const;
    bool SideReady(int side) const;   // todas las elecciones requeridas de ese bando completas
    bool AllChosen() const;           // ambos bandos listos (sustituye a BothChosen en multi-ranura)
    void Step();

    // --- Consultas ---
    const BattlePokemon* Active(int side, int slot) const; // nullptr si slot vacio/fuera de rango
    const BattlePokemon& Get(int side) const { return Get(side, 0); }        // legacy singles
    const BattlePokemon& Get(int side, int slot) const;                      // requiere ranura valida
    BattlePokemon& Mutable(int side) { return Mutable(side, 0); }            // legacy singles
    BattlePokemon& Mutable(int side, int slot);
    int ActiveIndex(int side) const { return ActiveIndex(side, 0); }         // legacy singles
    int ActiveIndex(int side, int slot) const;                               // teamIndex o -1
    int SlotOfTeamIndex(int side, int teamIndex) const;                      // -1 si esta en banca
    int TeamSize(int side) const;
    const BattlePokemon& TeamMember(int side, int idx) const;
    std::vector<int> BenchIndices(int side) const;                           // indices estables de banca vivos
    bool NeedsReplacement(int side) const;
    bool NeedsReplacement(int side, int slot) const;
    // Validacion (misma tabla que validTargetLoc de Showdown):
    bool IsValidTarget(int side, int slot, int moveIndex, int targetSide, int targetSlot) const;
    bool IsValidMoveChoice(int side, int slot, int moveIndex, int targetSide, int targetSlot) const;
    bool IsValidSwitchChoice(int side, int slot, int teamIndex) const;

    int TurnCount() const;
    int Winner() const;
    Weather CurrentWeather() const;
    int WeatherTurnsLeft() const;
    int SideLayers(int side, const std::string& id) const;
    const std::vector<Event>& Events() const;
    const Event* FindEvent(EventType type) const;
    // ...
};
```

**Reglas de la API:**
- `ChooseMove(side, slot, moveIndex, targetSide, targetSlot)`: exige `slot` con activo vivo; `IsValidMoveChoice` (no exige PP > 0 al elegir: el motor actual valida PP al resolver, mantener), Assault Vest, Choice lock; si el movimiento es de objetivo elegible (`normal`, `any`, `adjacentAlly`, `adjacentAllyOrSelf`, `adjacentFoe`) y `activePerHalf > 1`, **exige** `targetSide/targetSlot` válidos según `IsValidTarget`; si no es elegible, ignora/rechaza target explícito. En singles, `ChooseMove(side, idx)` sigue significando sin objetivo explícito y se resuelve como hasta ahora (rival en singles).
- Objetivo en `Choice`: guardar el objetivo **elegido** (igual que `targetLoc` en Showdown). Al resolver el movimiento se recalcula el objetivo con `ResolveTargets` (redirección, objetivo faido → `RandomTarget`/fallback, `tracksTarget`), exactamente como `getTarget`/`getMoveTargets`.
- `ChooseSwitch(side, slot, teamIndex)`: `teamIndex` es índice estable de `team[side]` (no la posición dinámica de Showdown; `probe.cjs` traduce). Debe ser banca viva (`BenchIndices`), no la misma ranura.
- **Reemplazos:** tras un `Step()` que deje faidos, `NeedsReplacement(side)` es true. El cliente/IA debe llamar `ChooseReplacement(side, slot, teamIndex)` para cada ranura caída que se vaya a cubrir (como máximo `min(caídas, banca)`); las ranuras caídas que no se cubran (por falta de banca) se consideran pasadas automáticamente al completarse las elecciones. `SideReady(side)` en fase de reemplazo = `chosen replacements == min(faidas, banca viva)` (no hace falta `pass` explícito). `BothChosen()` (legacy) devuelve true cuando ambos bandos están listos (para reemplazo, solo los bandos con `NeedsReplacement`).
- `Step()`: como ahora, si hay reemplazos pendientes ejecuta **solo** la fase de reemplazo (sin contar turno ni gastar tiradas de precisión/daño; sí puede consumir los shuffles de ordenación de Showdown si se replica); si no, ejecuta el turno normal completo (cambios → movimientos → residual → limpieza → `TurnEnd`).
- Para minimizar cambios en tests existentes: `BothChosen()`, `HasChosen(side)`, `ChooseMove(side, idx)`, `ChooseSwitch(side, teamIndex)`, `Get(side)`, `Mutable(side)`, `ActiveIndex(side)` se implementan sobre la ranura 0 y el formato singles (o primera ranura activa si se llama en multi-ranura por compatibilidad).

### 3.4 Validación y resolución de objetivos (helpers)

```cpp
// Devuelve la ranura objetivo si el objetivo explicito es valido; false si no.
bool Battle::IsValidTarget(int side, int slot, int moveIndex, int targetSide, int targetSlot) const;
// Equivalente a getMoveTargets (pokemon.js:474-537): lista ordenada de objetivos (ranuras) para el movimiento.
// - all/allies/allySide/allyTeam/foeSide/allAdjacent/allAdjacentFoes: segun tablas §2.2.
// - objetivo unico: target explicito si es valido; si no, ApplyRedirection y luego RandomTarget.
//   Si el objetivo elegido esta faido: aliado -> se devuelve tal cual (o el usuario si adjacentAllyOrSelf);
//   rival -> RandomTarget (o fallo si no hay).
std::vector<SlotRef> Battle::GetMoveTargets(int side, int slot, const MoveData& mv,
                                            int targetSide, int targetSlot, bool applyRedirection = true);
// getRandomTarget (sin/consume RNG): consume rng.Random(k) con sample() cuando corresponde (§2.3).
SlotRef Battle::RandomTarget(int side, int slot, const MoveData& mv, bool consumeRng);
// Redireccion (Follow Me/Rage Powder/Storm Drain/Lightning Rod): prioridad 1 para Follow Me/Rage Powder,
// 0 para habilidades; velocidad desc; effectOrder asc; solo objetivo unico y !tracksTarget.
SlotRef Battle::ApplyRedirection(int side, int slot, const MoveData& mv, SlotRef target);
// tira un grupo de empates con Fisher-Yates (Showdown prng.shuffle)
void Battle::ShuffleRange(std::vector<int>& order, int start, int end);
```

**Nota sobre el RNG de objetivos en CellZero:** en singles `RandomTarget` se comporta como hoy (devuelve el rival vivo, sin RNG). En dobles/triples, para paridad 1:1 con Showdown, `RandomTarget` debe llamar `rng.Random(k)` igual que `sample()` (aunque el resultado no se use en movimientos de área), y debe invocarse en los mismos puntos que Showdown:
- al resolver la elección (equivalente a `resolveAction` si `targetLoc == 0`),
- al calcular la prioridad/velocidad de la acción (equivalente a `getActionSpeed`),
- al ejecutar el movimiento (`runMove`),
- al re-ordenar tras cada acción en Gen 8+ (equivalente a `battle.js:2403-2409`).
Si se decide no replicar estas llamadas «ruido» (opción B), documentarlo y hacer que `probe.cjs` no las consuma de la cola (filtrarlas por categoría en el override de `b.rng`); entonces las colas de los tests solo contendrán tiradas significativas. **Recomendación:** opción A (replicar) porque el coste es una función pequeña y evita sorpresas; añadir en `probe.cjs` un modo `filterNoise` para generar colas legibles.

### 3.5 `Step()` multi-ranura (pseudo-código)

```cpp
void Battle::Step() {
    if (winner >= 0 || !AllChosen()) return;
    events.clear();
    if (AnyNeedsReplacement()) { StepReplacements(); return; }
    // 1. consumir elecciones y resetear estado de turno
    SnapshotChoices(); // c[side][slot] = chosen[side][slot]; limpiar chosen; pendingMove=false; turnMoveResult=0
    // 2. cambios voluntarios (order 103): por velocidad del saliente; empate -> ShuffleRange (RNG)
    //    (un Shift NO es cambio: va en la fase de movimientos)
    ResolveVoluntarySwitches(); // = SwitchIn(side, slot, teamIndex) con runEntryAbility=false/runHazards=false
                                //   y luego SwitchInBatch: trampas + habilidades por switcher en orden de velocidad
                                //   + Update (bayas) una vez tras el lote
    // 3. acciones < 200 (reservado M1k/l): megaEvo, runDynamax, terastallize (por velocidad; antes de movimientos)
    // 4. fase de movimientos:
    //    construir vector<QueuedAction> con (side, slot, moveIndex, targetSide, targetSlot):
    //      - kind Move si ChoiceKind::Move && valido; kind Shift si ChoiceKind::Shift (solo triples)
    //      - priority = move.priority (+ modificadores); speed = EffectiveSpeed(activo)
    //      - target resolution: si targetLoc "vacio"/no explicito -> RandomTarget (RNG) (resolveAction)
    //      - getActionSpeed equivalente -> posible RandomTarget (RNG)
    //    SortQueue(); // order/priority/speed + ShuffleRange en empates (RNG)
    //    antes de cada accion: equivalente a re-sort de beforeTurn/tras accion anterior:
    //      RecomputeQueueSpeeds(); SortQueue(); // RNG si hay empates o RandomTarget extra
    //    para cada accion:
    //      if winner >= 0 break;
    //      if Shift -> SwapPositions(side, slot, 1); (evento Swap)
    //      else ResolveAction(side, slot, moveIndex, targetSide, targetSlot, c);
    //      pendingMove[side][slot] = false;
    //      // Re-sort dinamico Gen 8/9 (si quedan acciones 'move'): updateSpeed + getActionSpeed + sort
    //      if (quedan movimientos) { RecomputeQueueSpeeds(); SortQueue(); }
    // 5. residual: ApplyEndOfTurn() (clima -> eachEvent Weather/Update; habilidades/objetos/estados por activo
    //    ordenados por order/subOrder y velocidad con ShuffleRange en empates; Update final bayas)
    // 6. limpieza de fin de turno para TODAS las ranuras activas (flinch, newlySwitched, hurtThisTurn,
    //    hitByFoeThisTurn/attackedBy, lastTurnMoveFailed, turnMoveResult) ; turnCount++; EventTurnEnd
    //    (detectar faidos -> NeedsReplacement en el siguiente Step(); en Showdown los reemplazos van antes
    //    de endTurn, pero CellZero mantiene el paso separado actual para no romper singles; ver §3.9)
}

void Battle::StepReplacements() {
    // Solo bandos con NeedsReplacement. Para cada ranura caida con eleccion:
    //   - sacar de la banca (indice estable) -> active[side][slot] = teamIndex; emitir Switched (slot)
    //   - el Pokemon entra en la misma ranura; aplicar resets de entrada (newlySwitched=false al final,
    //     igual que el codigo actual)
    // Orden: como Showdown: (a) orden de las acciones instaswitch por velocidad del saliente (con shuffle
    //   en empate); (b) tras todas las sustituciones, procesar trampas+habilidades de entrada de cada
    //   entrante en orden de velocidad del entrante (con shuffle de empates), con el mismo criterio que
    //   ya usa singles para reemplazos simultaneos; luego Update (bayas).
    // Limpiar chosen; NO turno nuevo; no emitir TurnEnd.
}
```

**Fases y contabilidad de RNG en singles:** con `activeCount == 1` el código debe recorrer exactamente los mismos pasos y en el mismo orden que hoy (mismo número de llamadas a `rng`): el sort de cola con 2 acciones empatadas debe seguir siendo una sola llamada `Random(2)` (para que `ScriptedRng` consuma igual); el shuffle de `eachEvent` en singles solo ocurre si empatan dos activos vivos (lo que hoy no pasa salvo en residuales con igual velocidad: ojo, en Showdown `eachEvent("Weather")`/`Update` con dos activos de igual velocidad **sí** baraja y consume RNG; el motor actual no lo hace — documentado en README como diferencia conocida; no cambiarlo en singles salvo que se acepte actualizar tests; en dobles/triples sí replicar).

### 3.6 `ResolveAction` multi-objetivo (pseudo-código fiel a Showdown)

```cpp
void Battle::ResolveAction(int side, int slot, int idx, int targetSide, int targetSlot, const Choice& c) {
    if (winner >= 0) return;
    BattlePokemon& att = team[side][active[side][slot]];
    if (att.fainted) return;
    const MoveData& mv = data.Move(att.moveIds[idx]);
    // 1) Chequeos antes de moverse (mismo orden que hoy): slp/frz/flinch/confusion/paralysis/PP/Choice lock
    //    (por Pokemon; el PP es del Pokemon; el resultado se registra en turnMoveResult[side][slot])
    // 2) MoveUsed (slot), gastar PP, Choice lock
    // 3) Resolver objetivos:
    //    - Para movimientos de area/lado: lista de ranuras de GetMoveTargets (vivas, en orden).
    //      (No redireccion; no RandomTarget en resolucion: ya se consumio en la fase de cola)
    //    - Para objetivo unico: empezar por el objetivo elegido; si es valido y vive, candidato;
    //      si esta faido/ausente -> RandomTarget (RNG) (solo si no es aliado faido, etc.; ver getTarget);
    //      luego ApplyRedirection (Follow Me/Rage Powder/Storm Drain/Lightning Rod) si corresponde;
    //      si el objetivo final esta faido y no es futuremove -> sin objetivos (fallo).
    //    - spreadHit = (targets.size() > 1 && !mv.smartTarget) (solo en movimientos que van por trySpreadMoveHit;
    //      all/foeSide/allySide/allyTeam van por tryMoveHit de un solo objetivo)
    // 4) Por cada objetivo, en orden, aplicar TryHit (Telepathy si aliado y danino; absorciones; Wonder Guard)
    //    -> filtrar. Luego inmunidad de tipo/Levitate -> filtrar. Luego polvo/prankster si aplica -> filtrar.
    //    Luego precision: UNA tirada random(100) por objetivo superviviente (si accuracy != true y no alwaysHit),
    //    con ModifyAccuracy del objetivo y etapas; los fallos se registran por objetivo (log Miss por objetivo).
    //    Si no quedan objetivos -> fallo del movimiento (salvo que el movimiento sea de area y todo inmunes ->
    //    -fail / sin efecto; mismo criterio que hoy).
    // 5) Si mv.IsDamaging():
    //      - daño fijo: por objetivo (sin crit/roll/spread) ...
    //      - normal: hits = multihit fijo/aleatorio (una sola tirada para todos los objetivos, como Showdown:
    //        hitStepMoveHitLoop decide targetHits una vez por movimiento)
    //        para h = 1..hits:
    //          si h>1 y multiaccuracy: precision por objetivo (raro, solo un objetivo)
    //          FASE ROLLS: para cada objetivo vivo en targets: crit roll, roll random(16), CalcDamage(..., spreadHit)
    //            (en singles, mismo orden actual: crit, roll; self roll; secundarios -> ver nota de compat)
    //          FASE APLICAR: para cada objetivo: Focus Sash, restar PS, evento Damage, timesAttacked++, hurtThisTurn=true,
    //            damagedByMask[attacker side] |= 1<<attacker slot; hitByFoe si son bandos distintos;
    //            onHit (Wake-Up Slap/Smelling Salts...); (si el ataque es de contacto y Casco Dentado: dañar al atacante
    //            una vez por objetivo con contacto; Showdown lo hace en DamagingHit por objetivo)
    //          selfDrops: una sola vez (random(100) si self.chance) tras el primer objetivo no falso
    //          secondaries: por cada objetivo en orden, cada secundaria: random(100), aplicar (status/volatile/boosts/self)
    //          Update de bayas (TrySitrus por cada activo; en Showdown es cadaEvent("Update") tras cada golpe:
    //            en singles el motor actual llama TrySitrus(foe)/TrySitrus(side) tras cada golpe; en multi-ranura
    //            generalizar a todos los activos con baya)
    //          romper si todos los objetivos cayeron o el atacante cayo
    //        tras el bucle: Rapid Spin (si algun golpe hizo daño), thaws, Faint (por objetivo caido, en orden),
    //        CheckWinner, selfBoost (una vez), drain (ya aplicado por objetivo en Showdown; ver nota), recoil (total),
    //        Life Orb (una vez si algun golpe hizo dano), Pivote (fuera de M1m)
    // 6) Movimientos de estado: mismos objetivos resueltos; efectos por objetivo (boosts/heal/status/volatile/
    //    sideCondition/weather/onHit) en orden; Life Dew/Howl/etc. recorren todos los objetivos; las condiciones
    //    de lado (sideCondition) usan el lado del objetivo/fuente; didSomething/fallo como hoy.
}
```

**Compatibilidad de orden con los 78 tests (importante):** el camino singles actual hace, dentro del bucle de golpes: crit → roll → daño → (onHit WakeUp/Smelling) → self roll → secundarios → Casco Dentado → bayas. Showdown hace: crit/roll de todos los objetivos → aplicar daños → efectos (boosts/status/onHit) → self → secundarios → DamagingHit → bayas. Para un solo objetivo, el orden de **tiradas** del motor actual (crit, roll, self roll, secundarios) coincide con Showdown (crit, roll, self, secundarios) salvo que Showdown aplica `runMoveEffects` antes de `selfDrops`/`secondaries`; las tiradas son las mismas y en el mismo orden. Al generalizar a multiobjetivo hay que elegir: (a) orden Showdown puro (recomendado para dobles/triples: primero crit/roll de todos los objetivos, luego self, luego secundarios) manteniendo en singles la misma secuencia (que ya coincide); o (b) intercalar por objetivo (se aleja de Showdown en RNG y efectos). Usar (a) y verificar que los 78 tests siguen verdes.

**Bayas en multi-ranura:** Showdown llama `eachEvent("Update")` (que comprueba Baya Zidra en cada activo vivo) tras cada golpe (`hitStepMoveHitLoop`), tras el movimiento, y en `endTurn`/`Weather`. En el motor actual `TrySitrus(side)` se llama en puntos concretos; generalizar a `TrySitrusAll()` recorriendo todas las ranuras activas (con orden de velocidad/shuffle como en `eachEvent`, aunque con una sola baya no afecta al resultado). Mantener los mismos puntos de llamada que hoy para singles.

### 3.7 Eventos

Añadir a `Event` (al final, con defaults para no romper código existente):

```cpp
struct Event {
    EventType type = EventType::Failed;
    int side = -1, otherSide = -1;
    std::string moveId;
    int value = 0;
    double mult = 1.0;
    Status status = Status::None;
    std::string stat, text;
    // M1m:
    int slot = -1;        // ranura del bando `side` afectada (0..2); -1 = lado/no aplica
    int otherSlot = -1;   // ranura del bando `otherSide` (atacante/origen) si aplica
    int targetSlot = -1;  // para MoveUsed: ranura objetivo principal (informativo)
};
```

Convenciones:
- `Damage`: `side/slot` = objetivo; `otherSide/otherSlot` = atacante (o mismo en confusión/retroceso); `spread` implícito en `value` ya calculado.
- `Boost`/`BoostFailed`/`StatusApplied`/`StatusCured`/`Heal`/`Drain`/`Recoil`/`Faint`: `side/slot` = afectado.
- `Switched`: `side`, `slot`, `value` = teamIndex estable, `text` = speciesId. (En singles `slot=0`.)
- `MoveUsed`: `side/slot` = usuario, `otherSide` = bando objetivo (si único), `targetSlot` = ranura objetivo si aplica; `moveId`.
- `Miss`/`Failed`/`Crit`/`Effectiveness`: `side`/`slot` = objetivo (o usuario si el fallo es del usuario, como hoy); `otherSlot` = atacante.
- Nuevos tipos opcionales: `EventType::Swapped` (Ally Switch/Shift/auto-centro; `side`, `slot`, `value` = nueva ranura), `EventType::Redirected` (opcional; o se refleja en MoveUsed), `EventType::ReplacementRequest`, etc. Mantener `Failed` con `text` para compatibilidad.
- `FindEvent(type)` sigue devolviendo el primero; añadir `FindEvent(type, side, slot)` o filtros si los tests lo necesitan (no romper la firma actual).

### 3.8 Helpers internos que cambian de firma (de `side` a `SlotRef`)

Todos los métodos privados que hoy toman `int side` y asumen el activo `active[side]` deben pasar a tomar `SlotRef t` (o `(side, slot)`) y resolver `team[t.side][active[t.side][t.slot]]`:

- `ApplyStatus(SlotRef target, Status st, SlotRef source = {})`, `ApplyBoosts(SlotRef target, boosts, moveId, SlotRef source)`, `ApplyVolatileConfusion(SlotRef target)`.
- `ApplyEndOfTurn` → bucles por todas las ranuras activas (`AllActiveSlots()` ordenado por velocidad con `ShuffleRange` en empates; `eachEvent` order/subOrder).
- `WeatherAbilityTick(SlotRef)`, `IndirectDamage(SlotRef, amount, source)`, `HealMon(SlotRef, amount, source)`, `TrySitrus(SlotRef)` / `TrySitrusAll()`.
- `SwitchIn(side, slot, teamIndex, ...)` (sustituye al actual `SwitchIn(side, teamIndex)`; el destino es la ranura `slot`).
- `ApplyEntryAbility(SlotRef)` (clima + Intimidate multi-rival), `ApplyEntryHazards(SlotRef)`, `ApplyIntimidate(SlotRef)` (itera `AdjacentFoes(slot)`), `ApplyEntryAbility` y `SwitchInBatch` por lote de switchers.
- `ResolveAction(SlotRef user, moveIndex, target...)`; `CheckWinner()` (sin cambios, `AnyAlive` por equipo); `NeedsReplacement`.
- `EffectiveSpeed`, `BoostedStat`, `CalcDamage`: añadir parámetro/contexto `spreadHit` (bool) a `CalcDamage` (o un `DamageOptions{ bool spreadHit; bool crit; ... }`), `EffectiveTarget`/`MoveContext` con `targetSide/targetSlot`, `helpingHand`, `battery`, etc. Mantener sobrecargas con los parámetros actuales para no tocar tests unitarios de `CalcDamage`.
- `ApplySideCondition`/`RemoveSideCondition`: sin cambio de bando (lado), añadir condiciones nuevas.
- `IsGrounded(BattlePokemon&)` sin cambio.
- `ResolveTargetSide(string target, int userSide)` se sustituye por `GetMoveTargets`/validación multi-ranura; conservar la función solo para el camino singles legacy si se quiere.

### 3.9 Compatibilidad con los 78 tests y features M1 existentes

- **Tests actuales (78):** usan `Battle(data, p1, p2, rng)` o `Battle(data, team1, team2, rng)`, `ChooseMove(side, idx)`, `ChooseSwitch(side, teamIdx)`, `Get(side)`, `Mutable(side)`, `ActiveIndex(side)`, `NeedsReplacement(side)`, `BothChosen()`, `HasChosen(side)`, `SideLayers`, `CurrentWeather`, `WeatherTurnsLeft`, `FindEvent`, `Events`. Todas esas firmas se conservan; el constructor sin formato crea `BattleFormat::Singles`. El camino singles debe ejecutar exactamente las mismas llamadas a `rng` y emitir los mismos eventos. Verificación obligatoria tras cada slice: `game/tools/core_tests/build.ps1` → `78 tests, 1311 comprobaciones, 0 fallos` sin tocar `tests.cpp`.
- **`ScriptedRng`:** `Random(from,to)` ya consume un valor de la cola cuando `from<=1` (líneas 88-106 de `CcBattle.cpp`): `Random(1)` consume; usar `Random(k)` para `sample(k)` es fiel a Showdown. `Prng::Random(1)` no consume (`if (from <= 1) return 0;`), pero `Prng` es el RNG real del juego, no de paridad; unificar si se quiere (cuidado: cambiar `Prng::Random(1)` no afecta a tests existentes porque no se usa RNG con 1). `ShuffleRange(start,end)` debe llamar `rng.Random(start, end)` (dos argumentos) para que `ScriptedRng` haga `from + raw % (end-from)`, idéntico a `prng.shuffle`.
- **Eventos existentes:** `Event` sigue siendo agregable por campos; los tests leen `type`, `side`, `value`, `text`, `moveId`, `status`, `stat`, `mult`. Añadir campos al final no rompe nada.
- **Cuidado con los contadores de turno:** en Showdown los reemplazos ocurren antes de `endTurn`; en CellZeroCore el paso de reemplazo es un `Step()` separado que no incrementa `turnCount` (ya probado en `ko_replace` y tests). Para dobles/triples mantener ese contrato (el paso de reemplazo no cuenta como turno, no consume tiradas de precisión/daño; sí debe dejar los banderas de turno como las deja hoy: entrante `newlySwitched=false`, `hurtThisTurn=false`, etc.).
- **Habilidades/objetos existentes que asumen singles:**
  - `ApplyIntimidate` (hoy un rival) → iterar adyacentes rivales (en singles sigue siendo 1).
  - `hitByFoeThisTurn` (bool) → en singles se mantiene el bool (o se deriva de la máscara) para no romper `Avalanche/Revenge`; en multi-ranura, máscara/lista por fuente.
  - `pendingMove[side]` (`willMove` para Bolt Beak/Fishious Rend/Payback): pasa a `pendingMove[side][slot]`, `true` si la ranura tiene una acción de movimiento pendiente en la cola; en singles idéntico.
  - `turnMoveResult[side]`: por ranura.
  - `TrySitrus`, `IndirectDamage`, `HealMon`, `WeatherAbilityTick`, `ApplyEndOfTurn`: recorrer N activos.
  - `Natural Cure`, `Shed Skin`, `Hydration`, `Magic Guard`, `Levitate`, `Wonder Guard`, etc.: sin cambio de lógica, solo SlotRef.
  - `ApplySideCondition`/`RemoveAllHazards`: sin cambio (lado).
  - `EffectiveBasePower` (variables: Low Kick, Heavy Slam, Stored Power, Eruption, Last Respects, Rage Fist, Bolt Beak, etc.): `faintedAllies` sigue siendo del equipo; `targetNewlySwitched` y `targetWillMove` por objetivo; en multiobjetivo, `MoveContext` debe ser por objetivo (`targetNewlySwitched`/`targetWillMove` del objetivo actual; `targetHurtThisTurn` etc. si aplica).
- **Features M1 que hay que adaptar después (checklist):** cualquier habilidad/objeto/movimiento nuevo debe escribirse con `SlotRef`/`(side, slot)` desde el principio:
  - Habilidades de entrada: `ApplyEntryAbility(SlotRef)` (clima, Intimidate, Hospitalidad, Costar, Future Sight…).
  - Modificadores de daño por aliado: `CalcDamage` debe aceptar contexto de atacante/defensor (`SlotRef`), y consultar aliados activos para Battery/Power Spot/Plus/Minus/Steel Spirit/Friend Guard/Flower Gift.
  - `onTryHit` de habilidades (Telepathy, absorciones, Storm Drain/Lightning Rod, Wonder Guard): reciben `(targetSlot, sourceSlot, move)`.
  - Redirección: `ApplyRedirection` con volátiles por Pokémon.
  - Habilidades de residual (Healer, Shed Skin, Hydration, Speed Boost, etc.) y objetos (Restos, bayas): por ranura activa.
  - Estados/volátiles que dependen de "aliado" (Aroma Veil, Sweet Veil, Flower Veil, Healer, Telepathy, Battery, Power Spot, Friend Guard): helpers `AdjacentAllies(slot)` y `Allies(slot)`/`AdjacentFoes(slot)` en `Battle` (devuelven `std::vector<SlotRef>`).
  - Movimientos con objetivo aliado (`adjacentAlly`, `adjacentAllyOrSelf`, `any`, `normal` a aliado), `allies`, `allyTeam`, etc.: no hardcodear `1 - side`; usar `GetMoveTargets`.
  - `Heal Pulse`/`Floral Healing`/`Life Dew`/`Howl`/etc.: casos `onHit`/multiobjetivo.
  - Mega/Tera/Dynamax/Z: flags de bando y ranura (`Choice`, `SideState`).
  - Serialización futura: el snapshot debe incluir `format`, `active[2][3]`, `chosen[2][3]`, `SideState`, cola si existe, y los nuevos campos de `BattlePokemon`.
  - `Events`/presentación: el wrapper de Unreal deberá mostrar `slot`/`otherSlot`; los tests de paridad deben comparar por `(side, slot)` no solo `side`.

### 3.10 Esfuerzo estimado y riesgos del refactor

| Slice | Contenido | Estimación |
|---|---|---|
| S0 | `SlotRef`, `active[2][3]`, `activePerHalf`, `Choice` por ranura, sobrecargas legacy, `SlotOfTeamIndex`, `BenchIndices`, `NeedsReplacement(side,slot)`, `Event.slot/otherSlot`; adaptar helpers a SlotRef **sin cambiar comportamiento singles**; 78 tests verdes | 1–1,5 días |
| S1 | `GetMoveTargets`/`IsValidTarget`/`RandomTarget`/`ApplyRedirection` con tablas §2.2; validación de elecciones; tests unitarios de tablas | 1–1,5 días |
| S2 | `Step()` multi-ranura: orden de cambios, cola con prioridad/velocidad/shuffle, `spreadHit`/`ResolveAction` multiobjetivo, `eachEvent`/residual sobre N activos; tests de dobles básicos (Surf/EQ/Dazzling Gleam/Howl) | 2–3 días |
| S3 | Reemplazos multi-ranura (1 y 2 caídos, banca parcial, orden de entrada), re-sort dinámico, `newlySwitched`/`hurtThisTurn`/`attackedBy`; tests KO/reemplazo | 1–1,5 días |
| S4 | Lote A de habilidades/movimientos/objetos (§2.6.4) + datos (`flags.dance`, `smartTarget`, `tracksTarget`, etc.) | 2–3 días |
| S5 | Triples: validación Gen 6, `Shift`, `any` sin adyacencia, `allAdjacent` de centro/extremos, auto-centro, pruebas | 1–2 días |
| S6 | Ampliación de `probe.cjs` y batería de paridad dobles/triples; ajustes de RNG/orden | continuo, 1–2 días |

**Riesgos:**
- **Orden de RNG y re-sorts:** Showdown consume RNG en sitios inesperados (§2.3, §2.5); si no se replican, las colas de `probe.cjs` se desalinean en dobles. Mitigación: modo fiel + `probe.cjs` con cola por categorías y registro de llamadas (como `dharness.cjs`).
- **Orden dinámico de movimientos (Gen 8/9):** no modelarlo da diferencias observables en dobles (Icy Wind/Tailwind/boosts). Mitigación: re-sort tras cada acción (S3) y tests con cambios de velocidad.
- **Regresión en singles:** cambiar helpers a SlotRef puede alterar el orden de llamadas; mitigación: tests existentes + test de «mismo consumo RNG» (comparar cola sobrante de `ScriptedRng` en escenarios existentes) y no tocar el camino singles.
- **Datos incompletos:** `MoveData` no tiene `dance`, `smartTarget`, `tracksTarget`, `powder`, `priority` ya sí, `heal` sí (Life Dew) pero Heal Pulse es `onHit`; `abilities.json` no lleva mecánica (se codifica a mano). Mitigación: ampliar `build_data.mjs` con flags necesarios y regenerar datos.
- **Showdown vs Gen 9:** triples solo existe en Gen 6/5; no copiar diferencias de Gen 6 (crítico 1/16, etc.) al motor Gen 9. Documentar cada sonda de triples con su gen.
- **Showdown bugs/edge:** equipos de <N en dobles/triples en Showdown pueden lanzar errores; CellZero debe ser robusto (ranuras −1). El reemplazo con pocos Pokémon de banca y `pass` es sutil; la API propuesta lo simplifica (sin `pass` explícito) y debe documentarse cómo se traduce desde Showdown.

---

## 4. Plan de sondas (`probe.cjs`) y tests

### 4.1 Ampliación propuesta de `game/tools/parity/probe.cjs`

- Aceptar `formatid` por escenario (`gen9customgame` por defecto, `gen9doublescustomgame`, `gen6triplescustomgame`, `gen8doublescustomgame` para Dinamax).
- Elegir equipo/orden en Team Preview: `b.choose("p1", "team ...")` con orden (para dobles/triples, todos los del equipo; permite fijar qué dos/tres salen y en qué ranuras).
- `runScenario(teams, turns, opts)`:
  - `choices` por turno como hoy (`["p1","move 1 +2, move 1"]`), con `targetLoc` explícito en dobles/triples para objetivos elegibles (`normal`, `any`, `adjacentAlly`, `adjacentAllyOrSelf`, `adjacentFoe`); sin target para `self`/spread/lado/campo.
  - `queue` de tiradas; opcionalmente **por categorías** (`acc`, `crit`, `dmg`, `sec`, `target`, `shuffle`, `other`) para generar colas legibles, y opción `filterNoise` (las llamadas de categoría `target`/`shuffle` devuelven un valor fijo —p. ej. 0— sin consumir la cola) para la opción B de paridad.
  - Snapshot por bando/ranura: `{slot, species, hp, maxhp, status, boosts, fainted}` para las N ranuras activas; `requestState`, `forceSwitch`, orden de `side.pokemon`/equipo.
  - Log filtrado (quitar `|split|`, `|debug|`, `|t:`) y lista de llamadas RNG `[from,to,raw]`.
- Sondas de reemplazo: permitir turnos con `choices` solo del bando que debe reemplazar (`[["p2","switch 3"]]` o `"switch 3, pass"`).

### 4.2 Sondas propuestas (nombre, propósito, estado y dorado)

Las marcadas **[EJECUTADA]** se ejecutaron contra Showdown 0.11.11 real; las demás quedan como batería a añadir (propósito y expectativa). Todas las colas son valores brutos para `raw % from`; `raw 0` en precisión = acierta; en crítico `from-1` = no crítico; en daño `15` = roll mínimo; en secundario `99` = falla; en objetivo `0` = primer elemento; en shuffle `0` = sin intercambio.

| # | Sonda (`probe.cjs`) | Formato | Propósito | Estado / dorado |
|---|---|---|---|---|
| 1 | `doubles_surf_spread_3targets` | gen9doublescustomgame | Spread ×0.75 en aliado + 2 rivales; orden de objetivos, tiradas por objetivo | **[EJECUTADA]** Mew(175)+Snorlax(235) vs Pikachu(110)+Blastoise(154); Mew Surf, resto Splash. Cola `[0,0,0,0, 0,0,0, 23,15, 23,15, 23,15]` (4 target + 3 acc + 3×(crit,dmg)). Resultado: Snorlax 212, Pikachu 66, Blastoise 142. Llamadas: 4×`random(2)`, 3×`random(100)`, 3×(`random(24)`+`random(16)`). |
| 2 | `doubles_eq_spread_3targets` | gen9doublescustomgame | Igual con Earthquake (SE y daño a aliado) | **[EJECUTADA]** Mismo equipo, Mew Earthquake. Cola `[0,0,0,0, 0,0,0, 23,15, 23,15, 23,15]`. Resultado: Snorlax 195, Pikachu 0 (KO), Blastoise 126. |
| 3 | `singles_surf_eq_baseline` | gen9customgame | Línea base sin spread para comparar | **[EJECUTADA]** Mew Surf→Pikachu: 110→52 (58; cola `[0,23,15]`). Mew EQ→Snorlax 235→181 (54); EQ→Blastoise 154→115 (39); EQ→Pikachu KO; Dazzling Gleam→Snorlax 235→207 (28). |
| 4 | `doubles_dgleam_2foes` | gen9doublescustomgame | allAdjacentFoes, 2 objetivos | **[EJECUTADA]** Mew(175)+Snorlax vs Pikachu+Blastoise; Mew Dazzling Gleam. Cola `[0,0,0,0, 0,0, 23,15, 23,15]`. Resultado: Pikachu 71, Blastoise 132. |
| 5 | `doubles_dgleam_one_foe_no_spread` | gen9doublescustomgame | Sin ×0.75 si la lista inicial tiene 1 objetivo | **[EJECUTADA]** p2 = Blastoise L5 (muere turno 1 a Psychic) + Snorlax; turno 2 Mew Dazzling Gleam: único objetivo vivo Snorlax 235→207 (28, igual que singles; sin `[spread]`). |
| 6 | `doubles_eq_ally_immune_still_spread` | gen9doublescustomgame | ×0.75 aunque el único otro objetivo sea inmune | **[EJECUTADA]** Mew+Pidgeot (Volador) vs Blastoise L5 (muere turno 1)+Snorlax; turno 2 Mew EQ: `[spread] p2b` tras `-immune p1b: Pidgeot`; Snorlax 235→195 (40 = 54×0.75). |
| 7 | `doubles_eq_ally_levitate_telepathy` | gen9doublescustomgame | Inmunidades de aliado en área | **[EJECUTADA]** EQ con aliado Bronzong Levitate: Bronzong 142 intacto (log `-immune … [from] ability: Levitate`), Pikachu KO, Blastoise 154→126 (28); 4 target + 2 acc + 2×(crit,dmg), cola `[0,0,0,0, 0,0, 23,15, 23,15]`. Surf con aliado Gardevoir Telepathy: `-activate … ability: Telepathy`, Gardevoir intacto, Pikachu 110→66 (44), Blastoise 154→142 (12); misma cola `[0,0,0,0, 0,0, 23,15, 23,15]`. |
| 8 | `doubles_makeitrain_self_once` | gen9doublescustomgame | `self` de área una vez y 1 tirada | **[EJECUTADA]** Mew Make It Rain vs Snorlax+Blissey: Snorlax 204, Blissey 304, Mew SpA −1; cola `[0,0,0,0, 0,0, 23,15, 23,15, 0]`. |
| 9 | `doubles_helpinghand_surf` | gen9doublescustomgame | Helping Hand (+5) ×1.5 sobre spread | **[EJECUTADA]** Mew HH a Pikachu; Pikachu Surf: Mew 175→153, Snorlax 235→214, Blastoise 154→143. Cola `[7 target...]`: `[0,0,0,0,0,0,0, 23,15,23,15,23,15]` (7 target, 3 acc, 3×(crit,dmg)). |
| 10 | `doubles_followme_redirect` | gen9doublescustomgame | Redirección Follow Me (+2) | **[EJECUTADA]** Clefable Follow Me (p2a); Mew Thunderbolt apuntando a Blastoise (+2) → Clefable 170→132; Blastoise intacto. Cola `[0,23,15,99]`. |
| 11 | `doubles_two_followme_faster_wins` | gen9doublescustomgame | Orden de redirección por velocidad | **[EJECUTADA]** Clefable (vel 80) y Togekiss (vel 100) ambos Follow Me; el Thunderbolt de Mew (que apuntaba a Blastoise) termina en Togekiss (160→98, 62 de daño supereficaz, roll 15 sin crit). |
| 12 | `doubles_surf_ignores_followme` | gen9doublescustomgame | Movimientos de área no se redirigen | **[EJECUTADA]** Clefable Follow Me; Mew Surf: [spread] p1b(Snorlax),p2a(Clefable),p2b(Blastoise) → Snorlax 212, Clefable 142, Blastoise 142. |
| 13 | `doubles_ragepowder_immunities` | gen9doublescustomgame | Rage Powder: polvo (Planta/Overcoat/Gafas) | **[EJECUTADA]** Amoonguss Rage Powder; Mew redirigido a Amoonguss (189→168); Venusaur con Overcoat (y con Safety Goggles) NO redirigido → golpea a Blastoise (154→141). |
| 14 | `doubles_lightningrod_stormdrain` | gen9doublescustomgame | Redirección por habilidad, inmunidad, +1 SpA, aliados | **[EJECUTADA]** Mew Thunderbolt a Blastoise → redirigido a Raichu Lightning Rod: inmune, +1 SpA, 0 tiradas. Water Gun de Blastoise aliado a Mew → redirigido a Raichu Storm Drain aliado: +1 SpA. Discharge (área) no se redirige: Raichu +1 SpA, Snorlax 214, Blastoise 110. |
| 15 | `doubles_intimidate_and_switch` | gen9doublescustomgame | Intimidate a ambos rivales; acumulación | **[EJECUTADA]** Arcanine(Intimidate) inicial: Pikachu y Blastoise Atk −1; cambio p1a→Mew(Intimidate): ambos Atk −2. |
| 16 | `doubles_intimidate_defiant_competitive` | gen9doublescustomgame | Defiant/Competitive | **[EJECUTADA]** Arcanine Intimidate: Bisharp Defiant Atk +1 neto (0→−1→+2); Blissey Competitive Atk −1 y SpA +2. |
| 17 | `triples_intimidate_adjacency` | gen6triplescustomgame | Intimidate solo adyacentes en triples | **[EJECUTADA]** Arcanine en p1a: solo p2b y p2c Atk −1 (p2a Mew intacto). En p1b: los 3 rivales −1. |
| 18 | `doubles_friendguard_battery_powerspot` | gen9doublescustomgame | Habilidades de aliado | **[EJECUTADA]** Friend Guard: Dazzling Gleam a Blissey+Snorlax: Snorlax 219 (16) vs 214 (21) sin FG; Blissey 312 (18) igual. Battery/Power Spot (Thunderbolt Mew→Snorlax): 194 (41) vs baseline 203 (32). |
| 19 | `doubles_healer_sweetveil_flowerveil` | gen9doublescustomgame | Habilidades de apoyo | **[EJECUTADA]** Healer: cura brn de aliado en residual (random(10)=0 <3) antes del tick de quemadura (Snorlax 235/235). Sweet Veil: Spore de Mew a Snorlax bloqueado por aliada Blissey (`-block … ability: Sweet Veil`). Flower Veil: Growl baja Atk a Blissey pero `-block` a Venusaur (Planta). |
| 20 | `doubles_dancer_afteryou_instruct` | gen9doublescustomgame | Dancer, After You, Instruct | **[EJECUTADA]** Dancer: Mew Swords Dance → Oricorio copia +2 Atk y luego hace su Splash. After You: Snorlax Tackle actúa justo tras Mew (antes que Pikachu 110 y Blastoise 98). Instruct: Mew Instruct a Snorlax (Tackle previo) → Tackle inmediato 129→104 y su Tackle propio 104→79. |
| 21 | `doubles_allyswitch_repeat` | gen9doublescustomgame | Ally Switch y probabilidad decreciente | **[EJECUTADA]** Turno 1 Mew p1a↔Snorlax p1b (`p1a=Snorlax`, `p1b=Mew`); turno 2 Mew reusa: `random(3)` éxito y vuelve; turno 3 reusa: `random(9)` éxito. |
| 22 | `doubles_retarget_fainted_foe` | gen9doublescustomgame | Re-objetivo con RNG | **[EJECUTADA]** Regieleki KO a Pikachu L5; Tackle de Mew (apuntaba a p2a) se re-dirige con `random(1)`×2 a Blastoise (154→138). |
| 23 | `triples_retarget_random_2_raw0/1` | gen6triplescustomgame | `getRandomTarget` en triples con 2 adyacentes | **[EJECUTADA]** Pikachu centro KO a p2a Blissey L5; Snorlax centro apunta a p2a (+1): `raw 0` → Blastoise 154→123; `raw 1` → Mew 175→144; 1 llamada `random(2)` (cola `[0,0,15,15,99,raw,0,15,15]` con target en la 6.ª llamada). |
| 24 | `doubles_ko_replace_one_and_both` | gen9doublescustomgame | Reemplazos: 1 caído, 2 caídos, banca parcial, sin banca | **[EJECUTADA]** 1 caído: `forceSwitch=[true,false]`; `switch 3` → entra en p2a (misma ranura). 2 caídos (Dazzling Gleam KO a ambos L5) + 2 banca: `switch 3, switch 4` → Pidgeot p2a, Blissey p2b; `switch 4, switch 3` → Blissey p2a, Pidgeot p2b. 2 caídos + 1 banca: `switch 3, pass` → p2a Pidgeot y p2b faido; `pass, switch 3` → p2a faido y p2b Pidgeot. Sin banca: `win|A` directo. |
| 25 | `triples_eq_edge_center` | gen6triplescustomgame | Área en triples: adyacencia | **[EJECUTADA]** Mew EQ desde p1a: `[spread] p1b,p2b,p2c` (3 objetivos; p2a no); Blissey 330→217, Snorlax 235→195, Pikachu aliado KO (SE). Desde p1b (centro): `[spread] p1a,p1c,p2b,p2c` (5 iniciales incluye p2a Pidgeot inmune por Volador; 4 reciben: aliados p1a Pikachu KO y p1c Blastoise 154→126; Blissey 217; Snorlax 195). |
| 26 | `triples_dgleam_edge_center` | gen6triplescustomgame | allAdjacentFoes en triples | **[EJECUTADA]** Desde p1a: `[spread] p2b,p2c` (Blissey 330→312, Snorlax 235→214; Pidgeot 158 intacto). Desde centro p1b: `[spread] p2a,p2b,p2c` (Pidgeot 158→128, Blissey 312, Snorlax 214). Roll 15 sin crit (Gen 6). |
| 27 | `triples_target_validity` / `triples_any_healpulse` | gen6triplescustomgame | Matriz de objetivos en triples y `any` sin adyacencia | **[EJECUTADA]** p1a Tackle: −2 válido, −3 inválido, +1 inválido, +2/+3 válidos. Heal Pulse (any) p1a→p1c (−3) y p1a→p2a (+1) válidos. Helping Hand p1b→−1 y −3 válidos. |
| 28 | `triples_shift_and_autocenter` | gen6triplescustomgame | Shift (acción de extremo a centro) y auto-centro | **[EJECUTADA]** Shift: Mew p1a `shift` (vel 120) actúa tras Pidgeot (121) y antes que el resto: `|swap|p1a: Mew|1|`; queda p1a=Pikachu, p1b=Mew. Auto-centro: pendiente sonda (código `battle.js:1464-1471`; ambos bandos con 1 vivo → swapPosition a 1 y `-center`). |
| 29 | `doubles_howl_lifedew_decorate_healpulse` | gen9doublescustomgame | Movimientos de apoyo multiobjetivo | **[EJECUTADA]** Howl: `[spread] p1a,p1b`, ambos Atk +1; 4×`random(2)` de target. Life Dew: cura 1/4 al usuario dañado (120→164; 175×0.25=43.75→44) y `-fail heal` al aliado lleno; 4 target calls. Decorate a aliado: Atk +2, SpA +2. Heal Pulse a aliado dañado (83/110 → 110/110, +27). |
| 30 | `doubles_dynamax_gen8` / `doubles_tera_limit` | gen8doublescustomgame / gen9doublescustomgame | Límites por bando de Dinamax/Tera | **[EJECUTADA]** gen8: Mew usa `move 1 +1 dynamax`: 175→350 PS, Max Mindstorm 154→84 (Blastoise) y Psychic Terrain; un segundo Pokémon del mismo bando no puede Dynamax. gen9: `terastallize` en dos ranuras del mismo bando → error de elección («You can only Terastallize once per battle»). |
| 31 | `doubles_dragon_darts_smarttarget` | gen9doublescustomgame | smartTarget sin ×0.75, 2 objetivos | Pendiente (esperado: 2 golpes de 50 BP sin ×0.75, uno a cada rival; si el aliado del objetivo no vive, 2 golpes al primero). |
| 32 | `doubles_snipe_shot_tracks_target` | gen9doublescustomgame | tracksTarget ignora Follow Me | Pendiente (expectativa: Snipe Shot a Blastoise con Follow Me de Clefable → Blastoise recibe; `originalTarget` activo). |
| 33 | `doubles_explosion_ally_ko` | gen9doublescustomgame | Autodebilitamiento + área + KO a aliado | Pendiente (usuario cae, aliado recibe ×0.75, ganador si ambos bandos quedan a 0). |
| 34 | `doubles_switch_order_and_entries` | gen9doublescustomgame | Cambios voluntarios simultáneos y orden de entradas | Pendiente (dos cambios mismo turno: order 103 por velocidad del saliente; trampas+habilidades de entrada por velocidad del entrante; `switch 3, switch 4` en un mismo bando). |
| 35 | `doubles_residual_order_multi` | gen9doublescustomgame | Residual sobre N activos (Restos/quemadura/tóxico/clima/Healer/Shed Skin) | Pendiente (orden `onResidualOrder`, `SubOrder`, velocidad, shuffle en empates; `eachEvent("Weather")` + `Update`). |
| 36 | `doubles_speed_tie_shuffle_rng` | gen9doublescustomgame | Empate de velocidad con 3-4 acciones: Fisher-Yates | Pendiente (esperado: grupo de k empatados consume k−1 llamadas `random(start,end)`; documentar cola). |

### 4.3 Tests C++ propuestos (en `game/tools/core_tests/tests.cpp`, sin tocar los 78 actuales)

1. **Regresión singles:** los 78 tests existentes sin cambios (bloqueo de aceptación).
2. **Multi-ranura básica:** `Battle(data, BattleFormat::Doubles, teamA, teamB, rng)` con `Start()`: `ActiveIndex(0,0)`, `ActiveIndex(0,1)`, `TeamSize`, `BenchIndices`; `Get(0,1)`; slots iniciales = dos primeros vivos; sin bono de `newlySwitched`.
3. **Tablas de objetivos:** para cada combinación de formato (dobles/triples), ranura y targetType, `IsValidTarget` coincide con la tabla §2.2 (incluidas las 5 filas de triples y `any` sin adyacencia).
4. **Spread daño (dorados §2.4.1):**
   - `doubles_surf_spread`: Mew Surf → Snorlax 212, Pikachu 66, Blastoise 142 con cola `[0,0,0,0, 0,0,0, 23,15,23,15,23,15]`.
   - `doubles_eq_spread`: Snorlax 195, Pikachu 0, Blastoise 126.
   - `doubles_dgleam_2foes`: Pikachu 71, Blastoise 132.
   - `doubles_dgleam_1_foe_no_spread`: Snorlax 207 (tras KO de Blastoise L5 el turno anterior).
   - `doubles_eq_ally_flying_still_spread`: Pidgeot 158 intacto, Snorlax 195 (×0.75 aunque solo 1 dañado).
   - `doubles_telepathy_ally`: Gardevoir intacto; Pikachu/Blastoise con ×0.75.
   - `doubles_makeitrain_self_once`: Mew SpA −1 una vez, Snorlax 204, Blissey 304.
5. **RNG de objetivos:** test que ejecuta Surf en dobles con `ScriptedRng` y comprueba `Remaining()==0` con la cola de 4 target+3 acc+3 crit+3 dmg; test de retarget (Tackle a rival faido con `random(1)`/`random(2)`), y de `RandomTarget` en triples (raw 0/1 eligen Blastoise/Mew).
6. **Orden y empates:** 4 acciones con velocidades distintas; empate de 2 con `Random(2)`; empate de 3 con ShuffleRange (consumo 2 y orden esperado); cambio voluntario (order 103) antes que Quick Attack (+1) de un rival; dos cambios simultáneos.
7. **Reemplazos:** KO de una ranura con banca (`NeedsReplacement(side,slot)`, `ChooseReplacement`, misma ranura, `newlySwitched=false` en turno siguiente); KO de ambas con 2 de banca (asignación por ranura); con 1 de banca (una ranura queda −1/faida y `NeedsReplacement` pasa a false); sin banca (sin petición, `Winner` si todo el equipo cayó); `Step()` de reemplazo no incrementa `TurnCount`.
8. **Triples:** Mew EQ desde p1a (3 objetivos: p1b, p2b, p2c; daños 217/195/… con gen9 o los valores que correspondan al motor Gen 9 — recalcular con Gen 9, no copiar Gen 6 ciegamente) y desde p1b (5 objetivos iniciales, Pidgeot inmune); Dazzling Gleam desde p1a (2 objetivos) vs p1b (3); `ChooseShift` y swap de ranuras; `any` a −3/+1; `AdjacentFoes` de centro/extremo.
9. **Habilidades/movimientos lote A:** Intimidate dobles (ambos −1) y triples (extremo solo 2, centro 3); Follow Me (redirige; dos Follow Me gana el más rápido); Rage Powder (no redirige a Planta/Overcoat/Safety Goggles); Storm Drain/Lightning Rod (redirige y +1 SpA, incluido aliado; no redirige área); Helping Hand (×1.5; Surf 22/21/11); Friend Guard (21→16); Battery/Power Spot (32→41); Healer (cura brn en residual); Sweet Veil/Flower Veil/Telepathy; Dancer; After You; Instruct; Ally Switch (incluida probabilidad 1/3, 1/9); Howl (+1 ambos); Life Dew (+44, fallo en lleno); Make It Rain; Heal Pulse; Decorate; Coaching.
10. **Eventos:** `Switched` con slot/teamIndex; `Damage` con slot/otherSlot; `TurnEnd` y `Winner` en dobles (KO a ambos rivales).
11. **Baseline de datos:** comprobar que los flags necesarios existen en `Data/moves.json` (`target`, `flags`, `heal`, `self`, `secondaries`, `multihit`, `priority`) y que el generador añade `dance`, `smartTarget`, `tracksTarget` para las sondas de M1m (o se hardcodean por id como se hace ya con varios movimientos).

### 4.4 Criterios de aceptación de M1m (dobles/triples)

- Todos los tests C++ anteriores en verde y los 78 previos intactos (mismo recuento de comprobaciones).
- Cada sonda ejecutada de §4.2 reproducida por un test C++ con `ScriptedRng` usando la cola bruta (o la cola filtrada si se elige opción B) y comparando PS/estados/boosts/orden de eventos clave por `(side,slot)`.
- `probe.cjs` ampliado ejecuta al menos las sondas 1–30 y sirve para regenerar dorados; documentadas las diferencias conocidas (singles sin shuffle en `eachEvent`, RNG de objetivos si se opta por opción B).
- Documento §2.7 y §2.6 implementados para el lote A; lista de «fuera» explícita en README.

---

## 5. Riesgos, dependencias y orden de implementación recomendado

### 5.1 Dependencias

- **Datos:** ampliar `game/tools/build_data/build_data.mjs` para emitir en `moves.json` los flags que el motor necesita (`flags.dance`, `smartTarget`, `tracksTarget`, `powder`, `selfdestruct`/`selfSwitch` cuando toque, `slotCondition`); regenerar y pasar `check_data.mjs` (no forma parte de M1m tocar `Data/` si se decide leer los flags por id, pero es más limpio).
- **Tests/probes:** `probe.cjs` (extensión multi-formato), `dharness`/categorías de RNG; no tocar `tests.cpp` existente salvo añadir tests nuevos al final.
- **M1j (terreno/pantallas/Tailwind) y M1k/l (Mega/Tera/Z/Dinamax):** no bloquean el refactor multi-ranura, pero el modelo debe reservar `SideState`/`FieldState`/`Choice` para no rehacerlo. `Steel Spirit`, `Battery`, `Friend Guard`, etc. encajan con `CalcDamage` con `SlotRef`.

### 5.2 Orden de implementación (con puertas de calidad)

1. **Fase 0 — Refactor multi-ranura en singles (sin cambios funcionales).** S0 de §3.10: `SlotRef`, `active[2][3]`, `Choice` por ranura, sobrecargas legacy, helpers a SlotRef, `Event` ampliado. Puerta: 78 tests / 1.311 checks verdes **sin modificarlos**, eventos y consumo RNG idénticos (test de cola sobrante).
2. **Fase 1 — Núcleo de dobles.** S1+S2: `GetMoveTargets`/validación/redirección/`RandomTarget`, `spreadHit`, `ResolveAction` multiobjetivo, `Step()` dobles, `eachEvent`/residual multi-ranura, re-sort dinámico. Puerta: tests de dorados 1–9, 22, 23 y sondas 1–8, 22.
3. **Fase 2 — Reemplazos y cambios en dobles.** S3: reemplazos por ranura, KO parcial, cambios simultáneos, `newlySwitched`/`hurtThisTurn`/`attackedBy`; puerta: tests 7, 6, sonda 24.
4. **Fase 3 — Lote A de habilidades/movimientos/objetos.** S4 y resto de §2.6.4; puerta: tests 9 y sondas 9–21, 29 (más 31–35 si se añaden).
5. **Fase 4 — Triples.** S5: validación Gen 6, `any` sin adyacencia, áreas de centro/extremos, `Shift`, auto-centro, pruebas con `gen6triplescustomgame` (cuidando diferencias Gen 6/9); puerta: tests 8 y sondas 17, 23, 25–28.
6. **Fase 5 — Paridad amplia y pulido.** S6: batería completa de sondas, resto de lote B, revisión de riesgos (RNG, orden de eventos, re-sort), documentación README.

### 5.3 Riesgos abiertos (resumen)

- **Fidelidad RNG en multi-ranura:** decidir opción A (replicar) vs B (filtrar ruido en probes) antes de escribir los tests C++ de dobles; documentar ambas.
- **Diferencia de momento de reemplazo:** Showdown reemplaza antes de `endTurn`; CellZero mantiene paso separado (compatibilidad singles). Verificar que `newlySwitched=false` del entrante y `TurnEnd` coinciden; si se quiere paridad exacta de eventos con Showdown, habrá que mover el paso de reemplazo dentro del mismo `Step()` (cambio que afectaría a tests singles: no hacerlo en M1m).
- **Showdown Gen 6 para triples:** mecánicas Gen 6 distintas (crítico ×1.5 con ratio 1/16; cambios de tipo de Acero; sin Tera/Z/Dynamax; etc.) — las sondas de triples deben limitarse a reglas de objetivo/orden/área/habilidades comunes, y los dorados C++ de triples se generan con el motor Gen 9 (no copiar números de crítico Gen 6).
- **Volumen de habilidades `onAlly*`:** 317 habilidades; priorizar por uso en dobles (Intimidate, Follow Me/Rage Powder, Helping Hand, Friend Guard, Telepathy, Storm Drain/Lightning Rod, Healer, Sweet Veil, Flower Veil, Battery, Power Spot, Dancer, Plus/Minus, Defiant/Competitive, Hospitality, Clear Body…). El resto, por lotes.
- **Datos y `MoveData`:** Heal Pulse no tiene `heal` en datos; `dance`/`smartTarget`/`tracksTarget` no están en `MoveData`; `BattlePokemon` necesitará `lastMoveId`. Anotar en el plan de M1j/M1m qué se hardcodea por id (como ya se hace con Wake-Up Slap/Smelling Salts/Defog/Rapid Spin en singles) y qué se pasa a datos.

---

## Anexo A — Referencias rápidas de código Showdown 0.11.11 (para implementar sin abrir el fuente)

- `battle.js:98-101`: `gameType`, `activePerHalf`.
- `battle.js:257-289`: `comparePriority`, `speedSort` (shuffle de empates), `Comparator`.
- `battle.js:293-303`: `eachEvent` (ordena activos por velocidad; `Weather` → `Update` en gen≥7).
- `battle.js:310-390`: `fieldEvent` (`Residual`, `SwitchIn`; handlers por order/priority/speed; `handler.effectHolder.fainted` se salta; duración en Residual).
- `battle.js:558-721`: `runEvent`/`priorityEvent`; `LeftToRightOrder` para `TryHit`/`DamagingHit`/`Invulnerability`/`EntryHazard`; `compareRedirectOrder` para `fastExit`.
- `battle.js:736-773`: `resolvePriority` (subOrder por tipo: Condition 2, slot 3, side 4, field 5, Weather 5, Ability 7, Item 8; `SwitchIn`/`RedirectTarget` usan `effectOrder`; `speed = pokemon.speed`; `SwitchIn` resta `speedOrder.indexOf(fieldPos)/(2*activePerHalf)`).
- `battle.js:1171-1212`: `getRequests("switch")` (`forceSwitch` array por ranura).
- `battle.js:1308-1332`: `swapPosition` (intercambia `pokemon` y `active`, actualiza `position`), `getAtSlot`.
- `battle.js:1336-1482`: `endTurn` (limpieza por activo 1381-1390; `attackedBy`; `newlySwitched=false`; auto-centro triples 1464-1471; `makeRequest("move")` 1486).
- `battle.js:1716-1805`: `spreadDamage` (aplica daño por objetivo, drain por objetivo, `hurtThisTurn = hp`, mensajes).
- `battle.js:1979-2062`: `validTargetLoc`, `getTarget`, `getRandomTarget`.
- `battle.js:2063-2144`: `checkFainted`, `faintMessages`, `checkWin`.
- `battle.js:2145-2182`: `getActionSpeed`; `battle.js:2326-2410`: cola de `runAction` (auto-switch `forceSwitchFlag` 2326-2333, `Update`/`EmergencyExit` 2353-2360, `checkFainted` 2337-2338, `switches` y petición `switch` 2368-2401, re-sort Gen 8/9 2403-2409).
- `battle-queue.js:70-172`: `resolveAction` (orders, targetLoc aleatorio, `getActionSpeed`).
- `battle-actions.js:76-187`: `switchIn`, `dragIn`, `runSwitch` (`speedSort(allActive)`, `fieldEvent("SwitchIn")`).
- `battle-actions.js:202-306`: `runMove` (Dancer 279-299), `useMove` 317-465 (`selfdestruct` 421-423; rama all/foeSide/allySide/allyTeam 425-429; `trySpreadMoveHit` 438; `selfBoost` 440; `AfterMoveSecondarySelf` 454-463).
- `battle-actions.js:467-519`: `trySpreadMoveHit` (`spreadHit` 468; filtrado de objetivos; `[spread]` 516-517).
- `battle-actions.js:520-645`: hitSteps (`TryHit` 542-552, `TypeImmunity` 553-562, `TryImmunity` 563-585, `Accuracy` 586-645).
- `battle-actions.js:746-882`: `hitStepMoveHitLoop` (multihit, multiaccuracy, `spreadMoveHit`, `Update`, recoil, `hitcount`, `gotAttacked`/`timesAttacked`, `AfterMoveSecondary`).
- `battle-actions.js:883-969`: `spreadMoveHit` (TryHit, `getSpreadDamage`, `spreadDamage`, `runMoveEffects`, `selfDrops`, `secondaries`, `forceSwitch`, `DamagingHit`/`AfterHit`).
- `battle-actions.js:977-1146`: `getSpreadDamage`, `runMoveEffects`, `selfDrops`, `secondaries`.
- `battle-actions.js:1351-1526`: `getDamage`, `modifyDamage` (spread 1456-1459).
- `battle-actions.js:1546-1617`: Mega/Tera; `1186-1257`: Z-moves; `1258-1287`: Max Moves.
- `pokemon.js:265-272, 416-434, 443-537`: slot/posición/adyacencia/objetivos.
- `side.js:85-104, 188-215, 223-305, 331-339, 340-597, 660-754, 809-882, 883-1055`: estado del lado, condiciones de lado/ranura, elección y validación, `chooseShift`, `clearChoice`/`commitChoices`, `choose`, `getChoiceIndex`/`choosePass`/`autoChoose`.
- `prng.js:85-148`: `random`, `randomChance`, `sample`, `shuffle` (Fisher-Yates).
- `abilities.js`: intimidate 2167; friendguard 1508; telepathy 4874; battery 326; powerspot 3346; healer 1795; aromaveil 228; sweetveil 4734; flowerveil 1394; stormdrain 4584; lightningrod 2317; dancer 800; plus 3252; minus 2615; competitive 619; defiant 871; hospitality 1852; costar 672; supremeoverlord 4678.
- `moves.js`: afteryou 216; allyswitch 323; coaching 2624; dazzlinggleam 3431; diamondstorm 3617; discharge 3788; dragondarts 4180; earthquake 4452; followme 6100; healpulse 8438; helpinghand 8609; howl 9045; instruct 9669; lifedew 10311; makeitrain 10955; muddywater 12451; ragepowder 14631; rockslide 15268; snarl 17114; snipeshot 17167; surf 18557; earth power/etc.

## Anexo B — Llamadas RNG observadas en sondas clave (Showdown real)

| Sonda | Secuencia de llamadas (tipo y tamaño) | Cola bruta (`raw`) |
|---|---|---|
| Surf singles (Mew→Pikachu, 1 objetivo) | acc(100), crit(24), dmg(16) | `[0,23,15]` |
| Surf dobles 3 objetivos (`G_surf_3targets`) | target(2)×4, acc(100)×3, [crit(24), dmg(16)]×3 | `[0,0,0,0, 0,0,0, 23,15,23,15,23,15]` |
| EQ dobles 3 objetivos | igual que Surf | `[0,0,0,0, 0,0,0, 23,15,23,15,23,15]` |
| Dazzling Gleam dobles 2 objetivos | target(2)×4, acc(100)×2, [crit(24), dmg(16)]×2 | `[0,0,0,0, 0,0, 23,15,23,15]` |
| Make It Rain dobles 2 objetivos + self | target(2)×4, acc×2, [crit,dmg]×2, self random(100)×1 | `[0,0,0,0, 0,0, 23,15,23,15, 0]` |
| Follow Me + Thunderbolt (dobles) | acc(100), crit(24), dmg(16), sec(100) (tras la redirección no hay target extra: Thunderbolt tenía objetivo explícito) | `[0,23,15,99]` |
| Helping Hand + Surf (dobles, 3 objetivos) | target(2)×7, acc×3, [crit,dmg]×3 | `[0,0,0,0,0,0,0, 0,0,0, 23,15,23,15,23,15]` |
| Howl (dobles, allies) | target(2)×4 | `[0,0,0,0]` |
| Life Dew (dobles, allies) | target(2)×4 (después de un turno previo con acc/crit/dmg) | `[0,0,0,0]` |
| Reemplazo Pikachu en p2a (dobles, con dos Snorlax 50 iguales) | shuffle(2,4)×3 (ordenación de activos empatados en `runSwitch`/`Update`) | `[0,0,0]` |
| Triples EQ desde p1a (`gen6triplescustomgame`) | target(3)×3, acc(100)×3, [crit(16), dmg(16)]×3 | `[0,0,0, 0,0,0, 15,15,15,15,15,15]` |
| Triples EQ desde p1b | target(3)×3, acc(100)×4, [crit(16),dmg(16)]×4 | `[0,0,0, 0,0,0,0, 15,15,15,15,15,15,15,15]` |
| Triples Dazzling Gleam desde p1a | target(3)×3, acc×2, [crit(16),dmg(16)]×2 | `[0,0,0, 0,0, 15,15,15,15]` |
| Triples retarget (Snorlax centro, `raw` de target) | acc×1, crit(16), dmg(16), sec(100), **target(2)**, acc, crit, dmg | raw0: `[0,15,15,99,0,0,15,15]`; raw1: `[0,15,15,99,1,0,15,15]` |
| Ally Switch (reuso) | randomChance(1,3) = random(3), luego acc/crit/dmg…; siguiente reuso random(9) | `[0, 0,23,15, 0, 0,23,15]` (2 turnos) |
| Healer residual | acc(100) de Will-O-Wisp, luego random(10) de Healer (raw 0 < 3) | `[0,0]` |
| Intimidate (dobles, sin empates de velocidad) | (ninguna) | `[]` |
| Lightning Rod / Storm Drain (redirección + inmunidad) | (ninguna; TryHit filtra antes de precisión) | `[]` |

**Nota:** las llamadas `target`/`shuffle` solo aparecen en dobles/triples (en singles `getRandomTarget` devuelve el rival sin RNG y los empates usan `Random(2)` en el motor actual). Las sondas con especies de igual velocidad (p. ej. dos Snorlax) disparan `shuffle(start,end)` adicionales en `eachEvent("Update")`/`speedSort`; para dorados limpios usar especies con velocidades distintas o incluir esos valores en la cola.

## Anexo C — Diferencias conocidas Showdown ↔ CellZeroCore actual (a tener en cuenta en M1m)

1. `BothChosen`/paso de reemplazo: Showdown pide reemplazo antes de `endTurn` (no imprime `|turn|N+1` hasta después); CellZero lo hace en un `Step()` posterior sin incrementar `turnCount`. Mantener contrato actual en singles; documentar para dobles.
2. Empates de velocidad: Showdown usa `speedSort`+`prng.shuffle` en cola, `runSwitch`, `eachEvent` y `fieldEvent`; CellZero singles usa `Random(2)` solo en la cola y no baraja `eachEvent`. En dobles/triples implementar `ShuffleRange` fiel; no cambiar singles sin actualizar expectativas.
3. Re-sort dinámico Gen 8/9 tras cada acción: CellZero singles ordena una vez; en dobles/triples debe reordenarse (afecta a Tailwind/boosts/Icy Wind/etc. y al consumo RNG).
4. `getRandomTarget` ruido en dobles/triples: ver §2.3; decidir opción A/B antes de fijar colas de tests.
5. Doble KO simultáneo: `checkWin` de Showdown (gen>4) declara ganador al bando del último Pokémon de la cola de debilitamiento; CellZero actual devuelve sin ganador si ambos equipos quedan a 0. Revisar al implementar autodebilitamiento/Explosion (sonda pendiente).
6. `switch N` de Showdown usa la posición dinámica de `side.pokemon`; CellZero usará `teamIndex` estable. `probe.cjs` debe traducir.
7. `MoveData` actual no contiene `flags.dance`, `smartTarget`, `tracksTarget`, ni modela `Heal Pulse` (`onHit`), `selfdestruct`, `selfSwitch` (U-turn/Volt Switch), `forceSwitch` (Roar/Whirlwind), `slotCondition` (Wish/Healing Wish/Lunar Dance), `sideCondition` de pantallas/Tailwind ni `terrain`/pseudoWeather. Añadir en el orden indicado.
8. `hitByFoeThisTurn` booleano no distingue fuente en dobles/triples; sustituir por registro por fuente para Avalanche/Revenge y `hitByFoe` exactos.
9. `newlySwitched`/`hurtThisTurn`/`timesAttacked` por Pokémon: en multi-ranura limpiar solo ranuras activas en `endTurn` (la banca conserva `timesAttacked` y los flags que Showdown no limpia; `newlySwitched` de banca se comporta como en §2.7).
10. Habilidades con `onAlly*`, `onAny*` y redirección: el motor actual no tiene eventos por aliado; implementar helpers `AdjacentAllies(slot)`, `Allies(slot)`, `AdjacentFoes(slot)` y consultarlos en `CalcDamage`/`TryHit`/residual.
