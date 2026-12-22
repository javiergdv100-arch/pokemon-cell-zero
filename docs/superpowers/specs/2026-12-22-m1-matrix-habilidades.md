# Matriz M1 de habilidades (Pokémon Showdown 0.11.11 → CellZeroCore)

Fecha: 2026-12-22 · Alcance: `game/CellZero/Data/abilities.json` (317 habilidades del Dex gen9 sin CAP/Custom) y
`game/CellZero/Source/CellZeroCore/CcBattle.{h,cpp}` (C++20 puro). Este documento es solo inventario y plan:
no modifica código.

Fuentes verificadas:
- `pokemon-showdown@0.11.11` en `C:\Users\Javier\AppData\Local\Temp\opencode\sd_cache\node_modules\pokemon-showdown`
  (`dist/data/abilities.js`, `dist/data/conditions.js`, `dist/data/items.js`, `dist/data/moves.js`,
  `dist/sim/battle.js`, `battle-actions.js`, `battle-queue.js`, `pokemon.js`, `field.js`).
- Ejecuciones reales de Showdown 0.11.11 con RNG guionizado en `C:\Users\Javier\AppData\Local\Temp\opencode`
  (los "dorados" de la sección 6 salen de ahí).
- `game/CellZero/README.md` (estado M1g/M1i) y `game/CellZero/Source/CellZeroCore/CcBattle.cpp`.

## 0. Resumen ejecutivo

- **317 habilidades** en `abilities.json` (idénticas a las 317 de Showdown gen9 sin las 3 CAP `mountaineer`,
  `rebound`, `persistent`; 7 son `isNonstandard`: `noability` Past y `dragonize`, `eelevate`, `firemane`,
  `megasol`, `piercingdrill`, `spicyspray` Future).
- Estado actual en el motor (solo por `abilityId` explícito; sin asignación automática por especie):
  - **49 modeladas**: las 34 de M1g (Huge Power/Pure Power, Guts, Technician, Adaptability, Tough Claws,
    Rock Head, Magic Guard, Multiscale/Shadow Shield, Filter/Solid Rock, Thick Fat, Fluffy, Levitate,
    Water Absorb/Volt Absorb/Dry Skin/Earth Eater, Sap Sipper, Lightning Rod, Storm Drain, Motor Drive,
    Wonder Guard, Immunity, Limber, Water Veil, Magma Armor, Insomnia/Vital Spirit, Own Tempo, Natural Cure,
    Shed Skin, Intimidate) más 15 nuevas de M1i (Drizzle, Drought, Sand Stream, Snow Warning, Rain Dish,
    Ice Body, Solar Power, Hydration, Swift Swim, Chlorophyll, Sand Rush, Slush Rush, Sand Force, Sand Veil,
    Snow Cloak; Dry Skin ya estaba).
  - **3 parciales**: `innerfocus` (solo inmunidad a Intimidate; falta inmunidad a flinch),
    `oblivious` (solo Intimidate; faltan Attract/Captivate/Taunt), `scrappy` (solo Intimidate; faltan
    Normal/Lucha golpeando Fantasma).
  - **265 no modeladas**.
- Clasificación (clase × lote):

| Estado | Total |
|---|---|
| modelada | 49 |
| parcial | 3 (`innerfocus` L1/B, `scrappy` L2/D, `oblivious` L3/E) |
| no modelada | 265 |

| Clase | Total | Lote A | Lote B | Lote C | Lote D | Lote E | Lote X |
|---|---|---|---|---|---|---|---|
| L1 | 47 | 27 | 10 | 6 | 4 | 0 | 0 |
| L2 | 107 | 19 | 49 | 12 | 27 | 0 | 0 |
| L3 | 82 | 0 | 0 | 0 | 0 | 82 | 0 |
| X | 32 | 0 | 0 | 0 | 0 | 0 | 32 |

Total: 317. Las 49 modeladas no llevan lote (`-`); las parciales sí (innerfocus L1/B, scrappy L2/D, oblivious L3/E).


- Lectura práctica: **46 habilidades L1 no modeladas** (casi todas se resuelven tocando `CalcDamage`,
  `EffectiveSpeed`, `ApplyStatus` o el bloque `onTryHit` ya existente; `innerfocus` es parcial y suma 1 L1),
  **106 L2 no modeladas** (+ `scrappy` parcial) que requieren hooks nuevos locales (`DamagingHit`,
  `ModifyMove`, prioridad fraccional, pipeline de boosts, residuales 28/2, etc.) y **81 L3 no modeladas**
  (+ `oblivious` parcial) que dependen de sistemas que hoy no existen: terreno, atrapar, formas, cambio de
  tipo, supresión tipo Mold Breaker, pantallas/volátiles, bayas/objetos, Tera, clima fuerte, género…).
  **32 X** quedan fuera de individuales, son cosméticas o son Future.
- La lista por lotes copiable está en la sección 3 y el detalle exacto de L1/L2 en la sección 4.
- Riesgo principal de arquitectura: Showdown ordena handlers por prioridad y velocidad y encadena
  modificadores con aritmética fija (`chainModify`/`modify`), mientras que el motor aplica hoy varios
  modificadores en sitios fijos. Añadir habilidades sin un orden explícito de eventos hará que los números
  dorados difieran en 1–2 puntos o en el orden de las tiradas RNG (ver sección 7).

## 1. Convenciones de la tabla

- **Estado**: `modelada` (comportamiento completo para individuales en el motor actual), `parcial`
  (algunos efectos ya están, faltan otros), `no modelada`.
- **Clase**:
  - `L1`: fácil y relevante en individuales; cambio localizado, sin sistema nuevo (a lo sumo un campo
    booleano/contador por Pokémon o cargar un flag de movimiento que ya está en `moves.json`).
  - `L2`: medio; necesita un hook nuevo (p. ej. `onDamagingHit`, modificadores de precisión/prioridad,
    pipeline de boosts) pero sin sistemas ausentes.
  - `L3`: complejo o dependiente de sistemas que faltan (terreno, pantallas/volátiles como Sustituto,
    Protect, Disable, Taunt, Perish Song; Mega/Tera/Dynamax; formas; cambio de tipo; atrapar; supresión de
    habilidades; bayas/objetos no modelados; clima fuerte; género).
  - `X`: fuera de individuales (solo dobles/aliados), puramente cosmética/informativa, sin efecto en
    combate, o `isNonstandard: Future` (no jugable en Gen 9).
- **Lote** (para lanzar implementaciones sucesivas):
  - **A**: daño y stats (L1/L2).
  - **B**: inmunidades, absorciones, estados, contacto, residuales simples y disparadores de debilitar
    (L1/L2).
  - **C**: prioridad, críticos, precisión y RNG de turno (L1/L2).
  - **D**: velocidad, boosts de etapas, entrada/una vez por batalla, clima suprimido, PP, objetos y varios
    (L1/L2).
  - **E**: L3 (agrupado por sistema en la sección 3).
  - **X**: fuera de alcance.
- **Hooks**: nombres de handler de Showdown 0.11.11 presentes en la habilidad (columna informativa; los
  `*Priority` numéricos no se listan aquí, sí en la sección 4). `—` = sin hook en la habilidad (efecto
  implementado en otro sitio de Showdown: Levitate en `runImmunity`, Early Bird en `slp.onBeforeMove`,
  Corrosion en `trySetStatus`, Tera Shell en especie/Tera, etc.).

## 2. Inventario completo (317 habilidades)

Orden alfabético por `id` (mismo orden que `abilities.json`). La columna "Gen 9 / nota" describe qué hace
la habilidad en Gen 9 aunque ya esté modelada; en modeladas/parciales indica qué cubre el motor.

| id | EN | ES | Estado | Clase | Lote | Gen 9 / nota | Hooks Showdown |
|---|---|---|---|---|---|---|---|
| `noability` | No Ability | No Ability | no modelada | X | X | Habilidad vacia de relleno (isNonstandard Past); no hace nada. | — |
| `adaptability` | Adaptability | Adaptable | modelada | - | - | Modelada (M1g): STAB de sus movimientos x2 en vez de 1.5 (2.25 con Tera, no aplica). | onModifySTAB |
| `aerilate` | Aerilate | Piel Celeste | no modelada | L3 | E | Movimientos Normal propios pasan a Volador y x1.2 (salvo Judgment, Multi-Attack, Natural Gift, Revelation Dance, Techno Blast, Terrain Pulse, Weather Ball, Z y Tera Blast con Tera). | onModifyType, onBasePower |
| `aftermath` | Aftermath | Detonación | no modelada | L2 | B | Si este Pokemon cae por un movimiento de contacto, el atacante pierde 1/4 de su PS maximo (aunque el combate acabe). | onDamagingHit, onDamagingHitOrder |
| `airlock` | Air Lock | Bucle Aire | no modelada | L2 | D | Mientras esta activo suprime los efectos del clima (no lo borra ni pausa su duracion; al salir se reanuda). | onSwitchIn, onStart, onEnd |
| `analytic` | Analytic | Cálculo Final | no modelada | L2 | A | Potencia x5325/4096 (1.3) si ningun otro activo va a moverse despues (en singles: el objetivo ya movio o no movia). | onBasePower |
| `angerpoint` | Anger Point | Irascible | no modelada | L2 | B | Si recibe un golpe critico (y sigue vivo), Atk +12 etapas (tope +6). | onHit |
| `angershell` | Anger Shell | Coraza Ira | no modelada | L2 | B | Al cruzar a <=1/2 PS por un golpe individual: Atk, SpA y Vel +1; Def y SpD -1. | onDamage, onTryEatItem, onAfterMoveSecondary |
| `anticipation` | Anticipation | Anticipación | no modelada | X | X | Solo mensaje al entrar (avisa de movimientos supereficaces/OHKO del rival); sin efecto mecanico. | onStart |
| `arenatrap` | Arena Trap | Trampa Arena | no modelada | L3 | E | Atrapa a rivales no voladores/no Levitate impidiendo el cambio voluntario (sistema de atrapar no modelado). | onFoeTrapPokemon, onFoeMaybeTrapPokemon |
| `armortail` | Armor Tail | Cola Armadura | no modelada | L2 | C | Bloquea movimientos prioritarios (+prioridad) rivales dirigidos a este Pokemon o aliados (salvo foeSide/campo); no consume RNG. | onFoeTryMove |
| `aromaveil` | Aroma Veil | Velo Aroma | no modelada | L3 | E | Protege de Attract, Disable, Encore, Heal Block, Taunt y Torment (volatiles no modelados). | onAllyTryAddVolatile |
| `asoneglastrier` | As One (Glastrier) | Unidad Ecuestre | no modelada | L3 | E | = Unnerve + Chilling Neigh (Calyrex-Ice); composicion cuando existan ambos. | onStart, onEnd, onFoeTryEatItem, onSourceAfterFaint |
| `asonespectrier` | As One (Spectrier) | Unidad Ecuestre | no modelada | L3 | E | = Unnerve + Grim Neigh (Calyrex-Shadow); composicion cuando existan ambos. | onStart, onEnd, onFoeTryEatItem, onSourceAfterFaint |
| `aurabreak` | Aura Break | Rompeaura | no modelada | L2 | A | Invierte las auras: Dark Aura/Fairy Aura pasan de x5448/4096 a x3072/4096 mientras este activo. | onStart, onAnyTryPrimaryHit |
| `baddreams` | Bad Dreams | Mal Sueño | no modelada | L2 | B | Residual (orden 28/2): rivales dormidos pierden 1/8 de su PS maximo. | onResidual, onResidualOrder, onResidualSubOrder |
| `ballfetch` | Ball Fetch | Recogebolas | no modelada | X | X | Recoge una Pokeball fallida en encuentros; sin efecto en combate. | — |
| `battery` | Battery | Batería | no modelada | X | X | Solo aliados (dobles): sus movimientos especiales x1.3; sin efecto en individuales. | onAllyBasePower |
| `battlearmor` | Battle Armor | Armadura Batalla | no modelada | L1 | C | No puede recibir criticos (la tirada de critico se consume igual y luego se anula). | onCriticalHit |
| `battlebond` | Battle Bond | Fuerte Afecto | no modelada | L3 | E | Greninja-Bond: una vez por batalla, al debilitar con un movimiento +1 Atk/SpA/Vel (y forma Ash); especifico de especie/forma. | onSourceAfterFaint, onModifyMove |
| `beadsofruin` | Beads of Ruin | Caldero Debacle | no modelada | L2 | A | SpD de los demas activos x0.75 (salvo quienes tengan esta habilidad). | onStart, onAnyModifySpD |
| `beastboost` | Beast Boost | Ultraimpulso | no modelada | L2 | B | Al debilitar con un movimiento: +1 a su stat mas alta sin boosts (getBestStat; empate: atk>def>spa>spd>spe). | onSourceAfterFaint |
| `berserk` | Berserk | Cólera | no modelada | L2 | B | Si un golpe individual (no multi-golpe, no Sheer Force, no indirecto) le hace cruzar a <=1/2 PS: SpA +1. | onDamage, onTryEatItem, onAfterMoveSecondary |
| `bigpecks` | Big Pecks | Sacapecho | no modelada | L2 | D | Impide que otros le bajen Def (no bloquea sus propios descensos). | onTryBoost |
| `blaze` | Blaze | Mar Llamas | no modelada | L1 | A | Con PS <= maxPS/3: movimientos de Fuego x1.5 a Atk/SpA. | onModifyAtk, onModifySpA |
| `bulletproof` | Bulletproof | Antibalas | no modelada | L1 | B | Inmune a movimientos con flags.bullet (balisticos). | onTryHit |
| `cheekpouch` | Cheek Pouch | Carrillo | no modelada | L3 | E | Al comer baya cura 1/3 PS; depende de bayas/objetos no modelados. | onEatItem |
| `chillingneigh` | Chilling Neigh | Relincho Blanco | no modelada | L2 | B | Al debilitar con un movimiento: Atk +1. | onSourceAfterFaint |
| `chlorophyll` | Chlorophyll | Clorofila | modelada | - | - | Modelada (M1i): Vel x2 con sol. | onModifySpe |
| `clearbody` | Clear Body | Cuerpo Puro | no modelada | L2 | D | Impide que otros le bajen cualquier etapa; no bloquea descensos propios. | onTryBoost |
| `cloudnine` | Cloud Nine | Aclimatación | no modelada | L2 | D | Igual que Air Lock: suprime efectos del clima mientras esta activo. | onSwitchIn, onStart, onEnd |
| `colorchange` | Color Change | Cambio Color | no modelada | L3 | E | Cambia su tipo al del movimiento recibido (sistema de cambio de tipo no modelado). | onAfterMoveSecondary |
| `comatose` | Comatose | Letargo Perenne | no modelada | L3 | E | No puede recibir estados y se considera dormido (para movimientos/condiciones); requiere logica de 'dormido'. | onStart, onSetStatus |
| `commander` | Commander | Comandar | no modelada | X | X | Dondozo/Tatsugiri en dobles: Tatsugiri se sube a Dondozo; fuera de individuales. | onAnySwitchIn, onStart, onUpdate |
| `competitive` | Competitive | Tenacidad | no modelada | L2 | D | Cada vez que un rival le baja una etapa (cambio efectivo): SpA +2. | onAfterEachBoost |
| `compoundeyes` | Compound Eyes | Ojo Compuesto | no modelada | L1 | C | Precision de sus movimientos x5325/4096 (1.3) [ModifyAccuracy, prioridad -1]. | onSourceModifyAccuracy |
| `contrary` | Contrary | Respondón | no modelada | L2 | D | Invierte sus cambios de etapas (subidas pasan a bajadas y viceversa; Swords Dance -2, Intimidate +1). | onChangeBoost |
| `corrosion` | Corrosion | Corrosión | no modelada | L2 | B | Sus movimientos pueden envenenar/envenenar gravemente a tipos Veneno y Acero (ignora inmunidad de tipo al estado). | — |
| `costar` | Costar | Unísono | no modelada | X | X | Solo dobles: copia las etapas de su aliado al entrar. | onStart |
| `cottondown` | Cotton Down | Pelusa | no modelada | L2 | B | Al ser golpeado (cualquier dano de movimiento): Vel -1 a todos los demas activos (en singles, al atacante). | onDamagingHit |
| `cudchew` | Cud Chew | Rumia | no modelada | L3 | E | Al comer baya, la vuelve a comer al final del turno siguiente; requiere sistema de bayas. | onEatItem, onResidual, onResidualOrder, onResidualSubOrder |
| `curiousmedicine` | Curious Medicine | Medicina Extraña | no modelada | X | X | Solo dobles: resetea etapas de aliados al entrar. | onStart |
| `cursedbody` | Cursed Body | Cuerpo Maldito | no modelada | L3 | E | 30% (random(10)<3) de anular el movimiento que le golpeo (volatil Disable no modelado). | onDamagingHit |
| `cutecharm` | Cute Charm | Gran Encanto | no modelada | L3 | E | 30% (random(10)<3) de enamorar al atacante de contacto; requiere genero y volatil Attract. | onDamagingHit |
| `damp` | Damp | Humedad | no modelada | L2 | B | Bloquea movimientos de explosion/autodestruccion (no modelados en v0) y anula el dano de Aftermath mientras este activo. | onAnyTryMove, onAnyDamage |
| `dancer` | Dancer | Pareja de Baile | no modelada | L3 | E | Si otro Pokemon usa un movimiento de baile (flags.dance), este lo copia inmediatamente (ejecucion extra de movimiento no modelada). | — |
| `darkaura` | Dark Aura | Aura Oscura | no modelada | L2 | A | Auras: movimientos de tipo Siniestro de cualquier activo (salvo autoobjetivo) x5448/4096 (~1.33); Aura Break lo baja a x3072/4096 (0.75). | onStart, onAnyBasePower |
| `dauntlessshield` | Dauntless Shield | Escudo Recio | no modelada | L1 | D | Al entrar por primera vez en la batalla (una vez por batalla): Def +1. | onStart |
| `dazzling` | Dazzling | Cuerpo Vívido | no modelada | L2 | C | Como Armor Tail: bloquea movimientos prioritarios rivales. | onFoeTryMove |
| `defeatist` | Defeatist | Flaqueza | no modelada | L1 | A | Con PS <= maxPS/2: Atk y SpA x0.5. | onModifyAtk, onModifySpA |
| `defiant` | Defiant | Competitivo | no modelada | L2 | D | Cada vez que un rival le baja una etapa (cambio efectivo): Atk +2. | onAfterEachBoost |
| `deltastream` | Delta Stream | Ráfaga Delta | no modelada | L3 | E | Clima fuerte 'Vientos Fuertes' permanente: mitad de dano de movimientos supereficaces contra Volador y bloqueo de otros climas (clima fuerte no modelado). | onStart, onAnySetWeather, onEnd |
| `desolateland` | Desolate Land | Tierra del Ocaso | no modelada | L3 | E | Sol extremo permanente: anula movimientos de Agua, Fuego x1.5, bloquea otros climas (clima fuerte no modelado). | onStart, onAnySetWeather, onEnd |
| `disguise` | Disguise | Disfraz | no modelada | L3 | E | Mimikyu: primer golpe recibido hace 0 dano y cambia a forma Descubierta perdiendo 1/8 PS; depende de formas/battleOnly. | onDamage, onCriticalHit, onEffectiveness, onUpdate |
| `download` | Download | Descarga | no modelada | L2 | D | Al entrar: compara Def y SpD sin boosts/mods del rival; si Def >= SpD -> SpA +1, si no -> Atk +1. | onStart |
| `dragonize` | Dragonize | Impulso Anguila | no modelada | X | X | Future (no jugable en Gen 9): como -ate pero Normal->Dragon x1.2. | onModifyType, onBasePower |
| `dragonsmaw` | Dragon's Maw | Mandíbula Dragón | no modelada | L1 | A | Movimientos de Dragon propios: stat ofensiva x1.5. | onModifyAtk, onModifySpA |
| `drizzle` | Drizzle | Llovizna | modelada | - | - | Modelada (M1i): al entrar activa lluvia 5 turnos (8 con Pizarra Mojada). | onStart |
| `drought` | Drought | Sequía | modelada | - | - | Modelada (M1i): al entrar activa sol 5 turnos (8 con Roca Calor). | onStart |
| `dryskin` | Dry Skin | Piel Seca | modelada | - | - | Modelada (M1g/M1i): inmune y cura 1/4 con Agua; Fuego recibido x1.25; lluvia cura 1/8, sol dana 1/8. | onTryHit, onSourceBasePower, onWeather |
| `earlybird` | Early Bird | Madrugar | no modelada | L1 | B | El contador de sueno baja 2 por turno en vez de 1 (se despierta y actua antes). | — |
| `eartheater` | Earth Eater | Geofagia | modelada | - | - | Modelada (M1g): inmune a Tierra y cura 1/4. | onTryHit |
| `eelevate` | Eelevate | Crin de Fuego | no modelada | X | X | Future: inmune a Tierra y +1 a la stat mas alta al debilitar con movimiento. | onSourceAfterFaint |
| `effectspore` | Effect Spore | Efecto Espora | no modelada | L2 | B | Contacto: random(100) <11 dormir (y random(2,5)), <21 paralisis, <30 veneno; no tira nada si el atacante es inmune a powder (Grass/Overcoat). | onDamagingHit |
| `electricsurge` | Electric Surge | Electrogénesis | no modelada | L3 | E | Al entrar activa Electric Terrain (terreno no modelado). | onStart |
| `electromorphosis` | Electromorphosis | Dinamo | no modelada | L3 | E | Al recibir un golpe gana el volatil Charge (x2 proximo movimiento electrico); Charge no modelado. | onDamagingHit, onDamagingHitOrder |
| `embodyaspectcornerstone` | Embody Aspect (Cornerstone) | Teracambio | no modelada | L3 | E | Ogerpon-Cornerstone-Tera: al entrar +1 Def; requiere Teracristalizacion. | onStart |
| `embodyaspecthearthflame` | Embody Aspect (Hearthflame) | Evocarrecuerdos | no modelada | L3 | E | Ogerpon-Hearthflame-Tera: al entrar +1 Atk; requiere Teracristalizacion. | onStart |
| `embodyaspectteal` | Embody Aspect (Teal) | Hospitalidad | no modelada | L3 | E | Ogerpon-Teal-Tera: al entrar +1 Vel; requiere Teracristalizacion. | onStart |
| `embodyaspectwellspring` | Embody Aspect (Wellspring) | Cadena Tóxica | no modelada | L3 | E | Ogerpon-Wellspring-Tera: al entrar +1 SpD; requiere Teracristalizacion. | onStart |
| `emergencyexit` | Emergency Exit | Retirada | no modelada | L3 | E | Si baja a <=1/2 PS por un golpe se ve forzado a cambiar a mitad de turno (cambio forzado no modelado). | onEmergencyExit |
| `fairyaura` | Fairy Aura | Aura Feérica | no modelada | L2 | A | Auras: movimientos de Hada de cualquier activo x5448/4096 (~1.33); Aura Break -> x3072/4096. | onStart, onAnyBasePower |
| `filter` | Filter | Filtro | modelada | - | - | Modelada (M1g): supereficaces recibidos x0.75. | onSourceModifyDamage |
| `firemane` | Fire Mane | Fire Mane | no modelada | X | X | Future: movimientos de Fuego propios con stat ofensiva x1.5. | onModifyAtk, onModifySpA |
| `flamebody` | Flame Body | Cuerpo Llama | no modelada | L2 | B | Contacto: 30% (random(10)<3) de quemar al atacante. | onDamagingHit |
| `flareboost` | Flare Boost | Ímpetu Ardiente | no modelada | L1 | A | Si esta quemado: movimientos especiales x1.5 de potencia (onBasePower, prioridad 19). | onBasePower |
| `flashfire` | Flash Fire | Absorbe Fuego | no modelada | L2 | B | Inmune a Fuego; al absorberlo gana el volatil flashfire (sus movimientos de Fuego x1.5) hasta cambiar. | onTryHit, onEnd |
| `flowergift` | Flower Gift | Don Floral | no modelada | L3 | E | Cherrim con sol: Atk y SpD propios/aliados x1.5 y cambia a forma Sunshine (formas no modeladas). | onStart, onWeatherChange, onAllyModifyAtk, onAllyModifySpD |
| `flowerveil` | Flower Veil | Velo Flor | no modelada | L2 | B | Si es tipo Planta: impide que rivales le bajen etapas o le apliquen estados/yawn (en singles solo a si mismo). | onAllyTryBoost, onAllySetStatus, onAllyTryAddVolatile |
| `fluffy` | Fluffy | Peluche | modelada | - | - | Modelada (M1g): contacto recibido x0.5; Fuego recibido x2. | onSourceModifyDamage |
| `forecast` | Forecast | Predicción | no modelada | L3 | E | Castform cambia de forma/tipo segun el clima (formas no modeladas). | onStart, onWeatherChange |
| `forewarn` | Forewarn | Alerta | no modelada | X | X | Solo mensaje al entrar (revela el movimiento de mayor potencia; consume sample RNG). | onStart |
| `friendguard` | Friend Guard | Compiescolta | no modelada | X | X | Solo dobles: aliados reciben 0.75x dano. | onAnyModifyDamage |
| `frisk` | Frisk | Cacheo | no modelada | X | X | Solo mensaje: revela objetos rivales al entrar. | onStart |
| `fullmetalbody` | Full Metal Body | Guardia Metálica | no modelada | L2 | D | Como Clear Body (impide bajadas de etapas ajenas) y no es rompible por Mold Breaker. | onTryBoost |
| `furcoat` | Fur Coat | Pelaje Recio | no modelada | L1 | A | Def x2 (onModifyDef prioridad 6). | onModifyDef |
| `galewings` | Gale Wings | Alas Vendaval | no modelada | L2 | C | Movimientos de tipo Volador +1 de prioridad si esta a PS lleno. | — |
| `galvanize` | Galvanize | Piel Eléctrica | no modelada | L3 | E | Movimientos Normal propios pasan a Electrico x1.2 (ver -ate). | onModifyType, onBasePower |
| `gluttony` | Gluttony | Gula | no modelada | X | X | Come bayas antes (<=1/2 en vez de <=1/4); sin bayas de umbral modeladas en v0. | onStart, onDamage |
| `goodasgold` | Good as Gold | Cuerpo Áureo | no modelada | L2 | B | Inmune a movimientos de categoria Estado dirigidos a el por un rival (no bloquea movimientos a lado/campo como trampas). | onTryHit |
| `gooey` | Gooey | Baba | no modelada | L2 | B | Contacto: Vel -1 al atacante (aunque este Pokemon se debilite). | onDamagingHit |
| `gorillatactics` | Gorilla Tactics | Monotema | no modelada | L2 | C | Atk x1.5 pero solo puede usar el primer movimiento elegido hasta cambiar (bloqueo tipo Choice). | onStart, onBeforeMove, onModifyMove, onModifyAtk, onDisableMove, onEnd |
| `grasspelt` | Grass Pelt | Manto Frondoso | no modelada | L3 | E | En Grassy Terrain: Def x1.5 (terreno no modelado). | onModifyDef |
| `grassysurge` | Grassy Surge | Herbogénesis | no modelada | L3 | E | Al entrar activa Grassy Terrain. | onStart |
| `grimneigh` | Grim Neigh | Relincho Negro | no modelada | L2 | B | Al debilitar con un movimiento: SpA +1. | onSourceAfterFaint |
| `guarddog` | Guard Dog | Perro Guardián | no modelada | L2 | D | Inmune a Intimidate y en su lugar Atk +1; ademas no puede ser forzado a salir (DragOut pendiente de fijacion). | onDragOut, onTryBoost |
| `gulpmissile` | Gulp Missile | Tragamisil | no modelada | L3 | E | Cramorant cambia a forma Gulping/Gorging tras Surf/Buceo y al ser golpeado contraataca; ligado a formas. | onDamagingHit, onSourceTryPrimaryHit |
| `guts` | Guts | Agallas | modelada | - | - | Modelada (M1g): con estado Atk x1.5 e ignora la reduccion por quemadura. | onModifyAtk |
| `hadronengine` | Hadron Engine | Motor Hadrónico | no modelada | L3 | E | Al entrar activa Electric Terrain y en el SpA x5461/4096 (terreno no modelado). | onStart, onModifySpA |
| `harvest` | Harvest | Cosecha | no modelada | L3 | E | Residual (28/2): 50% (o 100% con sol) recupera la ultima baya consumida; requiere lastItem/bayas. | onResidual, onResidualOrder, onResidualSubOrder |
| `healer` | Healer | Alma Cura | no modelada | X | X | Solo dobles: 30% de curar estado a un aliado en residual. | onResidual, onResidualOrder, onResidualSubOrder |
| `heatproof` | Heatproof | Ignífugo | no modelada | L1 | A | Stat ofensiva de movimientos de Fuego rivales x0.5 y dano de quemadura x0.5. | onSourceModifyAtk, onSourceModifySpA, onDamage |
| `heavymetal` | Heavy Metal | Metal Pesado | no modelada | L2 | A | Peso x2 (afecta Low Kick/Grass Knot/Heavy Slam/Heat Crash). | onModifyWeight |
| `honeygather` | Honey Gather | Recogemiel | no modelada | X | X | Fuera de combate (recoge Miel); sin efecto. | — |
| `hospitality` | Hospitality | Ojo Mental | no modelada | X | X | Solo dobles: cura 1/4 PS al aliado al entrar. | onStart |
| `hugepower` | Huge Power | Potencia | modelada | - | - | Modelada (M1g): Atk x2. | onModifyAtk |
| `hungerswitch` | Hunger Switch | Mutapetito | no modelada | L3 | E | Morpeko alterna forma Lleno/Hambriento cada turno (formas no modeladas). | onResidual, onResidualOrder |
| `hustle` | Hustle | Entusiasmo | no modelada | L1 | A | Atk x1.5 (modify directo) y precision de movimientos fisicos x3277/4096 (0.8). | onModifyAtk, onSourceModifyAccuracy |
| `hydration` | Hydration | Hidratación | modelada | - | - | Modelada (M1i): cura su estado en residual si llueve (sin tirada). | onResidual, onResidualOrder, onResidualSubOrder |
| `hypercutter` | Hyper Cutter | Corte Fuerte | no modelada | L2 | D | Impide que otros le bajen Atk. | onTryBoost |
| `icebody` | Ice Body | Gélido | modelada | - | - | Modelada (M1i): cura 1/16 en nieve/granizo e inmune al dano de granizo. | onWeather, onImmunity |
| `iceface` | Ice Face | Cara de Hielo | no modelada | L3 | E | Eiscue: primer golpe fisico hace 0 y cambia a Noice; se restaura en nieve/granizo; ligado a formas. | onStart, onDamage, onCriticalHit, onEffectiveness, onUpdate, onWeatherChange |
| `icescales` | Ice Scales | Escama de Hielo | no modelada | L1 | A | Recibe 0.5x dano de movimientos especiales (ModifyDamage). | onSourceModifyDamage |
| `illuminate` | Illuminate | Iluminación | no modelada | L2 | D | No pueden bajarle la precision e ignora la evasion del rival (ignoreEvasion). | onTryBoost, onModifyMove |
| `illusion` | Illusion | Ilusión | no modelada | L3 | E | Se muestra como el ultimo Pokemon del equipo hasta recibir dano directo; sistema de ilusion no modelado. | onBeforeSwitchIn, onDamagingHit, onEnd, onFaint |
| `immunity` | Immunity | Inmunidad | modelada | - | - | Modelada (M1g): inmune a veneno/toxico. | onUpdate, onSetStatus |
| `imposter` | Imposter | Impostor | no modelada | L3 | E | Al entrar se transforma en el rival (Transform no modelado). | onSwitchIn |
| `infiltrator` | Infiltrator | Allanamiento | no modelada | L3 | E | Ignora Sustituto/pantallas/Safeguard/Mist (sistemas no modelados). | onModifyMove |
| `innardsout` | Innards Out | Revés | no modelada | L2 | B | Si cae por un movimiento, el atacante pierde PS igual al dano del golpe. | onDamagingHit, onDamagingHitOrder |
| `innerfocus` | Inner Focus | Fuerza Mental | parcial | L1 | B | Parcial: ya es inmune a Intimidate; falta inmunidad a flinch (onTryAddVolatile; el flinch ya existe, es facil anadirlo). | onTryAddVolatile, onTryBoost |
| `insomnia` | Insomnia | Insomnio | modelada | - | - | Modelada (M1g): inmune a sueno. | onUpdate, onSetStatus, onTryAddVolatile |
| `intimidate` | Intimidate | Intimidación | modelada | - | - | Modelada (M1g): al entrar Atk -1 al rival (inmune para Own Tempo/Inner Focus/Oblivious/Scrappy). | onStart |
| `intrepidsword` | Intrepid Sword | Espada Indómita | no modelada | L1 | D | Al entrar por primera vez en la batalla (una vez por batalla): Atk +1. | onStart |
| `ironbarbs` | Iron Barbs | Punta Acero | no modelada | L2 | B | Contacto: el atacante pierde 1/8 de su PS maximo (aunque el portador caiga). | onDamagingHit, onDamagingHitOrder |
| `ironfist` | Iron Fist | Puño Férreo | no modelada | L1 | A | Movimientos con flags.punch x4915/4096 (1.2). | onBasePower |
| `justified` | Justified | Justiciero | no modelada | L2 | B | Al recibir dano de un movimiento Siniestro: Atk +1 (si sigue vivo). | onDamagingHit |
| `keeneye` | Keen Eye | Vista Lince | no modelada | L2 | D | No pueden bajarle la precision e ignora la evasion del rival (ignoreEvasion). | onTryBoost, onModifyMove |
| `klutz` | Klutz | Zoquete | no modelada | L2 | D | Su objeto no tiene efecto (Ojo: Acrobatics sigue viendo que lleva objeto). | onStart |
| `leafguard` | Leaf Guard | Defensa Hoja | no modelada | L2 | B | Con sol: inmune a todos los estados y yawn. | onSetStatus, onTryAddVolatile |
| `levitate` | Levitate | Levitación | modelada | - | - | Modelada (M1g): inmune a Tierra (salvo ignoreImmunity/Thousand Arrows). | — |
| `libero` | Libero | Líbero | no modelada | L3 | E | Cambia su tipo al del movimiento usando (una vez por entrada); requiere tipo mutable. | onPrepareHit |
| `lightmetal` | Light Metal | Metal Liviano | no modelada | L2 | A | Peso x0.5 truncado (afecta movimientos de peso). | onModifyWeight |
| `lightningrod` | Lightning Rod | Pararrayos | modelada | - | - | Modelada (M1g): inmune a Electrico y SpA +1. | onTryHit, onAnyRedirectTarget |
| `limber` | Limber | Flexibilidad | modelada | - | - | Modelada (M1g): inmune a paralisis. | onUpdate, onSetStatus |
| `lingeringaroma` | Lingering Aroma | Olor Persistente | no modelada | L2 | B | Contacto: cambia la habilidad del atacante a Lingering Aroma (como Mummy; respeta cantsuppress). | onDamagingHit |
| `liquidooze` | Liquid Ooze | Lodo Líquido | no modelada | L2 | B | Los movimientos de drenaje contra el danan al usuario en vez de curarlo (mismo dano). | onSourceTryHeal |
| `liquidvoice` | Liquid Voice | Voz Fluida | no modelada | L3 | E | Movimientos de sonido propios pasan a tipo Agua (requiere pipeline de tipo efectivo). | onModifyType |
| `longreach` | Long Reach | Remoto | no modelada | L2 | A | Sus movimientos de contacto no cuentan como contacto (no activan Rocky Helmet/Fluffy/Static...). | onModifyMove |
| `magicbounce` | Magic Bounce | Espejo Mágico | no modelada | L3 | E | Refleja movimientos de estado reflejables (flags.reflectable) al usuario; sistema de reflexion no modelado. | onTryHit, onAllyTryHitSide |
| `magicguard` | Magic Guard | Muro Mágico | modelada | - | - | Modelada (M1g): sin dano residual ni retroceso (solo ataques directos). | onDamage |
| `magician` | Magician | Prestidigitador | no modelada | L3 | E | Roba el objeto de los objetivos golpeados si no lleva objeto; requiere transferencia de objetos. | onAfterMoveSecondarySelf |
| `magmaarmor` | Magma Armor | Escudo Magma | modelada | - | - | Modelada (M1g): inmune a congelacion. | onUpdate, onImmunity |
| `magnetpull` | Magnet Pull | Imán | no modelada | L3 | E | Atrapa a rivales de tipo Acero (trapping no modelado). | onFoeTrapPokemon, onFoeMaybeTrapPokemon |
| `marvelscale` | Marvel Scale | Escama Especial | no modelada | L1 | A | Con estado alterado (cualquiera): Def x1.5. | onModifyDef |
| `megalauncher` | Mega Launcher | Megadisparador | no modelada | L1 | A | Movimientos con flags.pulse x1.5. | onBasePower |
| `megasol` | Mega Sol | Mega Sol | no modelada | X | X | Future: trata el clima como sol para WeatherModifyDamage. | onWeatherModifyDamage |
| `merciless` | Merciless | Ensañamiento | no modelada | L1 | C | Critico garantizado contra objetivos con psn/tox (critRatio 5 -> tabla maxima; consume random(1)). | onModifyCritRatio |
| `mimicry` | Mimicry | Mimetismo | no modelada | L3 | E | Cambia su tipo segun el terreno; terreno/tipo mutable no modelados. | onStart, onTerrainChange |
| `mindseye` | Mind's Eye | Néctar Dulce | no modelada | L2 | D | No pueden bajarle precision, ignora evasion rival y Normal/Lucha golpean Fantasma (en 0.11.11 NO bloquea Intimidate). | onTryBoost, onModifyMove |
| `minus` | Minus | Menos | no modelada | X | X | Solo dobles: SpA x1.5 si un aliado tiene Plus/Minus. | onModifySpA |
| `mirrorarmor` | Mirror Armor | Coraza Reflejo | no modelada | L2 | D | Refleja las bajadas de etapas de rivales al rival que las provoca. | onTryBoost |
| `mistysurge` | Misty Surge | Nebulogénesis | no modelada | L3 | E | Al entrar activa Misty Terrain. | onStart |
| `moldbreaker` | Mold Breaker | Rompemoldes | no modelada | L3 | E | Ignora habilidades 'breakable' del objetivo con sus movimientos (transversal a todas las habilidades). | onStart, onModifyMove |
| `moody` | Moody | Veleta | no modelada | L2 | B | Residual (28/2): +2 a una stat aleatoria (no al maximo) y -1 a otra distinta (dos sample). | onResidual, onResidualOrder, onResidualSubOrder |
| `motordrive` | Motor Drive | Electromotor | modelada | - | - | Modelada (M1g): inmune a Electrico y Vel +1. | onTryHit |
| `moxie` | Moxie | Autoestima | no modelada | L2 | B | Al debilitar con un movimiento: Atk +1. | onSourceAfterFaint |
| `multiscale` | Multiscale | Multiescamas | modelada | - | - | Modelada (M1g): a PS lleno recibe 0.5x (con Shadow Shield). | onSourceModifyDamage |
| `multitype` | Multitype | Multitipo | no modelada | L3 | E | Arceus cambia tipo segun su tabla (objeto/forma no modelados). | — |
| `mummy` | Mummy | Momia | no modelada | L2 | B | Contacto: cambia la habilidad del atacante a Mummy (salvo cantsuppress/Mummy). | onDamagingHit |
| `myceliummight` | Mycelium Might | Poder Fúngico | no modelada | L3 | E | Sus movimientos de estado van ultimos en su prioridad e ignoran la habilidad del objetivo (necesita sistema tipo Mold Breaker). | onModifyMove |
| `naturalcure` | Natural Cure | Cura Natural | modelada | - | - | Modelada (M1g): cura su estado al cambiar fuera. | onCheckShow, onSwitchOut |
| `neuroforce` | Neuroforce | Fuerza Cerebral | no modelada | L1 | A | Movimientos supereficaces propios x5120/4096 (1.25) en ModifyDamage. | onModifyDamage |
| `neutralizinggas` | Neutralizing Gas | Gas Reactivo | no modelada | L3 | E | Mientras esta activo anula las habilidades de los demas (salvo cantsuppress); sistema de supresion no modelado. | onSwitchIn, onEnd |
| `noguard` | No Guard | Indefenso | no modelada | L2 | C | Todos los movimientos usados por o contra este Pokemon aciertan sin tirada (Accuracy=true; no consume RNG). | onAnyInvulnerability, onAnyAccuracy |
| `normalize` | Normalize | Normalidad | no modelada | L3 | E | Todos sus movimientos pasan a Normal y x1.2 (ver -ate). | onModifyType, onBasePower |
| `oblivious` | Oblivious | Despiste | parcial | L3 | E | Parcial: ya es inmune a Intimidate; faltan Attract/Captivate/Taunt y quitar Taunt/Attract (volatiles no modelados). | onUpdate, onImmunity, onTryHit, onTryBoost |
| `opportunist` | Opportunist | Oportunista | no modelada | L2 | D | Copia las subidas de etapas del rival (aplicadas tras el movimiento del rival o al residual). | onFoeAfterBoost, onAnySwitchIn, onAnyAfterMega, onAnyAfterTerastallization, onAnyAfterMove, onResidual, onEnd, onResidualOrder |
| `orichalcumpulse` | Orichalcum Pulse | Latido Oricalco | no modelada | L2 | A | Al entrar activa sol 5 turnos (8 con Roca Calor); con sol Atk x5461/4096. | onStart, onModifyAtk |
| `overcoat` | Overcoat | Funda | no modelada | L2 | B | Inmune a movimientos powder, y no recibe dano de arena/granizo ni efectos de polvo. | onImmunity, onTryHit |
| `overgrow` | Overgrow | Espesura | no modelada | L1 | A | Con PS <= maxPS/3: movimientos de Planta x1.5. | onModifyAtk, onModifySpA |
| `owntempo` | Own Tempo | Ritmo Propio | modelada | - | - | Modelada (M1g): inmune a confusion e Intimidate. | onUpdate, onTryAddVolatile, onHit, onTryBoost |
| `parentalbond` | Parental Bond | Amor Filial | no modelada | L3 | E | Los movimientos que no son multi-golpe pegan 2 veces (2o golpe 1/4 de potencia); sistema de 2o golpe no modelado. | onPrepareHit, onSourceModifySecondaries |
| `pastelveil` | Pastel Veil | Velo Pastel | no modelada | L1 | B | Inmune a psn/tox (y cura al entrar); protege a aliados en dobles. | onStart, onUpdate, onAnySwitchIn, onSetStatus, onAllySetStatus |
| `perishbody` | Perish Body | Cuerpo Mortal | no modelada | L3 | E | Contacto: ambos reciben Perish Song (volatil no modelado). | onDamagingHit |
| `pickpocket` | Pickpocket | Hurto | no modelada | L3 | E | Contacto sin objeto: roba el objeto del atacante; requiere transferencia de objetos. | onAfterMoveSecondary |
| `pickup` | Pickup | Recogida | no modelada | X | X | Residual: recoge objeto usado por un activo adyacente; sin efecto util en singles v0. | onResidual, onResidualOrder, onResidualSubOrder |
| `piercingdrill` | Piercing Drill | Salpicante | no modelada | X | X | Future: movimientos de contacto ignoran Proteccion y hacen 1/4 de dano. | onHitProtect |
| `pixilate` | Pixilate | Piel Feérica | no modelada | L3 | E | Movimientos Normal propios pasan a Hada x1.2 (ver -ate). | onModifyType, onBasePower |
| `plus` | Plus | Más | no modelada | X | X | Solo dobles: SpA x1.5 si un aliado tiene Plus/Minus. | onModifySpA |
| `poisonheal` | Poison Heal | Antídoto | no modelada | L2 | B | Con psn/tox: en vez de perder PS en residual cura 1/8 PS maximo (el contador de toxico sigue subiendo). | onDamage |
| `poisonpoint` | Poison Point | Punto Tóxico | no modelada | L2 | B | Contacto: 30% (random(10)<3) de envenenar al atacante. | onDamagingHit |
| `poisonpuppeteer` | Poison Puppeteer | Megasolar | no modelada | L2 | B | Pecharunt: si envenena con su movimiento, el objetivo tambien queda confuso. | onAnyAfterSetStatus |
| `poisontouch` | Poison Touch | Toque Tóxico | no modelada | L2 | B | Sus movimientos de contacto: 30% (random(10)<3) de envenenar al objetivo (Shield Dust lo anula sin consumir RNG). | onSourceDamagingHit |
| `powerconstruct` | Power Construct | Agrupamiento | no modelada | L3 | E | Zygarde 10%/50% cambia a Completo al residual si <=1/2 PS (formas no modeladas). | onResidual, onResidualOrder |
| `powerofalchemy` | Power of Alchemy | Reacción Química | no modelada | X | X | Solo dobles: copia habilidad de aliado debilitado. | onAllyFaint |
| `powerspot` | Power Spot | Fuente Energía | no modelada | X | X | Solo dobles: aliados x1.3 de potencia. | onAllyBasePower |
| `prankster` | Prankster | Bromista | no modelada | L2 | C | Movimientos de estado +1 prioridad; tipos Siniestro inmunes si el movimiento va dirigido a ellos (sin tirada de precision). | — |
| `pressure` | Pressure | Presión | no modelada | L2 | D | Los movimientos rivales dirigidos a este Pokemon gastan 1 PP extra (2 en total). | onStart, onDeductPP |
| `primordialsea` | Primordial Sea | Mar del Albor | no modelada | L3 | E | Lluvia extrema permanente: anula movimientos de Fuego, Agua x1.5, bloquea otros climas (clima fuerte no modelado). | onStart, onAnySetWeather, onEnd |
| `prismarmor` | Prism Armor | Armadura Prisma | no modelada | L1 | A | Como Filter/Solid Rock: supereficaces x0.75; a diferencia de ellos NO es rompible por Mold Breaker. | onSourceModifyDamage |
| `propellertail` | Propeller Tail | Hélice Caudal | no modelada | X | X | Ignora redirecciones de objetivo; sin redireccion en individuales. | onModifyMove |
| `protean` | Protean | Mutatipo | no modelada | L3 | E | Cambia su tipo al del movimiento usando (una vez por entrada); requiere tipo mutable. | onPrepareHit |
| `protosynthesis` | Protosynthesis | Paleosíntesis | no modelada | L3 | E | Con sol o Booster Energy: stat mas alta x5325/4096 (Vel x1.5); requiere volatil/objeto no modelados. | onStart, onWeatherChange, onEnd |
| `psychicsurge` | Psychic Surge | Psicogénesis | no modelada | L3 | E | Al entrar activa Psychic Terrain. | onStart |
| `punkrock` | Punk Rock | Punk Rock | no modelada | L2 | A | Sus movimientos de sonido x5325/4096 (1.3); recibe 0.5x de movimientos de sonido (flags.sound). | onBasePower, onSourceModifyDamage |
| `purepower` | Pure Power | Energía Pura | modelada | - | - | Modelada (M1g): Atk x2. | onModifyAtk |
| `purifyingsalt` | Purifying Salt | Sal Purificadora | no modelada | L1 | B | Inmune a todos los estados (no confusion); stat ofensiva rival de movimientos Fantasma x0.5. | onSetStatus, onTryAddVolatile, onSourceModifyAtk, onSourceModifySpA |
| `quarkdrive` | Quark Drive | Carga Cuark | no modelada | L3 | E | Con Electric Terrain o Booster Energy: stat mas alta x5325/4096 (Vel x1.5); requiere terreno/objeto. | onStart, onTerrainChange, onEnd |
| `queenlymajesty` | Queenly Majesty | Regia Presencia | no modelada | L2 | C | Como Armor Tail: bloquea movimientos prioritarios rivales. | onFoeTryMove |
| `quickdraw` | Quick Draw | Mano Rápida | no modelada | L2 | C | 30% (random(10)<3): +0.1 prioridad fraccionaria con movimientos de ataque (gana el desempate dentro de su prioridad). | — |
| `quickfeet` | Quick Feet | Pies Rápidos | no modelada | L2 | D | Con estado: Vel x1.5 e ignora la reduccion de Vel por paralisis (sigue con 25% de no atacar). | onModifySpe |
| `raindish` | Rain Dish | Cura Lluvia | modelada | - | - | Modelada (M1i): cura 1/16 en lluvia. | onWeather |
| `rattled` | Rattled | Cobardía | no modelada | L2 | B | Al recibir Bug/Siniestro/Fantasma: Vel +1; al ser Intimidado: Vel +1. | onDamagingHit, onAfterBoost |
| `receiver` | Receiver | Receptor | no modelada | X | X | Solo dobles: copia habilidad de aliado debilitado. | onAllyFaint |
| `reckless` | Reckless | Audaz | no modelada | L2 | A | Movimientos con retroceso o dano por fallo (crash) x4915/4096 (1.2); falta exportar hasCrashDamage. | onBasePower |
| `refrigerate` | Refrigerate | Piel Helada | no modelada | L3 | E | Movimientos Normal propios pasan a Hielo x1.2 (ver -ate). | onModifyType, onBasePower |
| `regenerator` | Regenerator | Regeneración | no modelada | L1 | B | Al cambiar fuera cura 1/3 del PS maximo (truncado). | onSwitchOut |
| `ripen` | Ripen | Maduración | no modelada | L3 | E | Duplica efectos de bayas (curacion, boosts, bayas de resistencia); requiere sistema de bayas. | onTryHeal, onChangeBoost, onSourceModifyDamage, onTryEatItem, onEatItem |
| `rivalry` | Rivalry | Rivalidad | no modelada | L3 | E | x1.25 vs mismo genero y x0.75 vs distinto; falta dato de genero. | onBasePower |
| `rkssystem` | RKS System | Sistema Alfa | no modelada | L3 | E | Silvally cambia tipo segun su disco (objeto/forma no modelados). | — |
| `rockhead` | Rock Head | Cabeza Roca | modelada | - | - | Modelada (M1g): sin retroceso de movimientos (salvo Struggle/dano por fallo). | onDamage |
| `rockypayload` | Rocky Payload | Transportarrocas | no modelada | L1 | A | Movimientos de Roca propios: stat ofensiva x1.5. | onModifyAtk, onModifySpA |
| `roughskin` | Rough Skin | Piel Tosca | no modelada | L2 | B | Contacto: el atacante pierde 1/8 de su PS maximo (aunque el portador caiga). | onDamagingHit, onDamagingHitOrder |
| `runaway` | Run Away | Fuga | no modelada | X | X | Solo permite huir de salvajes; sin efecto en combate de entrenadores (en sondas se usa como 'sin habilidad'). | — |
| `sandforce` | Sand Force | Poder Arena | modelada | - | - | Modelada (M1i): en arena Roca/Tierra/Acero x5325/4096; inmune al dano de arena. | onBasePower, onImmunity |
| `sandrush` | Sand Rush | Ímpetu Arena | modelada | - | - | Modelada (M1i): Vel x2 en arena; inmune al dano de arena. | onModifySpe, onImmunity |
| `sandspit` | Sand Spit | Expulsarena | no modelada | L2 | B | Al recibir dano de un movimiento: activa arena 5 turnos (8 con Roca Lisa del portador); si ya hay arena no la renueva. | onDamagingHit |
| `sandstream` | Sand Stream | Chorro Arena | modelada | - | - | Modelada (M1i): al entrar activa arena 5 turnos (8 con Roca Lisa). | onStart |
| `sandveil` | Sand Veil | Velo Arena | modelada | - | - | Modelada (M1i): evasion +25% efectiva en arena (x3277/4096) e inmune al dano de arena. | onImmunity, onModifyAccuracy |
| `sapsipper` | Sap Sipper | Herbívoro | modelada | - | - | Modelada (M1g): inmune a Planta y Atk +1. | onTryHit, onAllyTryHitSide |
| `schooling` | Schooling | Banco | no modelada | L3 | E | Wishiwashi cambia de forma segun PS (>1/4 -> Banco); ligado a formas. | onStart, onResidual, onResidualOrder |
| `scrappy` | Scrappy | Intrépido | parcial | L2 | D | Parcial: ya es inmune a Intimidate; falta que sus movimientos Normal/Lucha golpeen Fantasma (ignoreImmunity). | onModifyMove, onTryBoost |
| `screencleaner` | Screen Cleaner | Antibarrera | no modelada | L3 | E | Al entrar elimina Reflect/Light Screen/Aurora Veil de ambos lados; pantallas no modeladas. | onStart |
| `seedsower` | Seed Sower | Disemillar | no modelada | L3 | E | Al recibir dano: activa Grassy Terrain (terreno no modelado). | onDamagingHit |
| `serenegrace` | Serene Grace | Dicha | no modelada | L2 | A | Duplica las probabilidades (chance) de efectos secundarios y self.chance (onModifyMove prioridad -2). | onModifyMove |
| `shadowshield` | Shadow Shield | Guardia Espectro | modelada | - | - | Modelada (M1g): a PS lleno recibe 0.5x (con Multiscale). | onSourceModifyDamage |
| `shadowtag` | Shadow Tag | Sombra Trampa | no modelada | L3 | E | Atrapa a rivales (salvo tambien Shadow Tag); trapping no modelado. | onFoeTrapPokemon, onFoeMaybeTrapPokemon |
| `sharpness` | Sharpness | Cortante | no modelada | L1 | A | Movimientos con flags.slicing x1.5. | onBasePower |
| `shedskin` | Shed Skin | Mudar | modelada | - | - | Modelada (M1g): 33% (Random(100)<33) de curar su estado en residual. | onResidual, onResidualOrder, onResidualSubOrder |
| `sheerforce` | Sheer Force | Potencia Bruta | no modelada | L2 | A | Si el movimiento tiene secondaries: los elimina (y self/selfBoost), marca hasSheerForce y x5325/4096 (1.3); anula AfterMoveSecondarySelf (retroceso de Vidasfera), secundarios y cruce de Emergency Exit. | onModifyMove, onBasePower |
| `shellarmor` | Shell Armor | Caparazón | no modelada | L1 | C | No puede recibir criticos (la tirada se consume y luego se anula). | onCriticalHit |
| `shielddust` | Shield Dust | Polvo Escudo | no modelada | L2 | B | Anula los efectos secundarios de golpes recibidos (filtra secondaries sin self antes de tirar RNG). | onModifySecondaries |
| `shieldsdown` | Shields Down | Escudo Limitado | no modelada | L3 | E | Minior cambia de forma Escudo/Nucleo segun PS <=1/2; formas no modeladas. | onStart, onResidual, onSetStatus, onTryAddVolatile, onResidualOrder |
| `simple` | Simple | Simple | no modelada | L2 | D | Duplica los cambios de etapas (+-2 -> +-4, tope +-6); interactua con Contrary. | onChangeBoost |
| `skilllink` | Skill Link | Encadenado | no modelada | L1 | A | Multi-golpe siempre al maximo (multihit = max) y elimina multiaccuracy (Population Bomb/Triple Kick/Axel). | onModifyMove |
| `slowstart` | Slow Start | Inicio Lento | no modelada | L2 | D | 5 turnos desde la entrada (incluido el de entrada): Atk y Vel x0.5; contador en residual 28/2. | onStart, onResidual, onModifyAtk, onModifySpe, onEnd, onResidualOrder, onResidualSubOrder |
| `slushrush` | Slush Rush | Quitanieves | modelada | - | - | Modelada (M1i): Vel x2 en nieve/granizo. | onModifySpe |
| `sniper` | Sniper | Francotirador | no modelada | L1 | A | Sus criticos x1.5 adicional (ModifyDamage si crit). | onModifyDamage |
| `snowcloak` | Snow Cloak | Manto Níveo | modelada | - | - | Modelada (M1i): evasion +25% efectiva en nieve/granizo (x3277/4096) e inmune al dano de granizo. | onImmunity, onModifyAccuracy |
| `snowwarning` | Snow Warning | Nevada | modelada | - | - | Modelada (M1i): al entrar activa nieve 5 turnos (8 con Roca Helada). | onStart |
| `solarpower` | Solar Power | Poder Solar | modelada | - | - | Modelada (M1i): con sol SpA x1.5 y pierde 1/8 PS en residual. | onModifySpA, onWeather |
| `solidrock` | Solid Rock | Roca Sólida | modelada | - | - | Modelada (M1g): supereficaces recibidos x0.75. | onSourceModifyDamage |
| `soulheart` | Soul-Heart | Coránima | no modelada | L2 | B | Cada vez que cualquier Pokemon se debilita en el campo (aunque sea el rival, incluso por residual): SpA +1. | onAnyFaint |
| `soundproof` | Soundproof | Insonorizar | no modelada | L1 | B | Inmune a movimientos con flags.sound. | onTryHit, onAllyTryHitSide |
| `speedboost` | Speed Boost | Impulso | no modelada | L1 | D | Residual (orden 28/2): Vel +1 cada turno. | onResidual, onResidualOrder, onResidualSubOrder |
| `spicyspray` | Spicy Spray | Spicy Spray | no modelada | X | X | Future: al ser golpeado quema al atacante. | onDamagingHit |
| `stakeout` | Stakeout | Vigilante | no modelada | L2 | A | Atk/SpA x2 contra objetivos que entraron este turno (activeTurns==0; verificar leads y reemplazos). | onModifyAtk, onModifySpA |
| `stall` | Stall | Rezagado | no modelada | L2 | C | Siempre actua ultimo dentro de su mismo nivel de prioridad (prioridad fraccionaria -0.1). | — |
| `stalwart` | Stalwart | Acérrimo | no modelada | X | X | Ignora redirecciones de objetivo; sin redireccion en individuales. | onModifyMove |
| `stamina` | Stamina | Firmeza | no modelada | L2 | B | Al recibir dano de un movimiento y seguir vivo: Def +1. | onDamagingHit |
| `stancechange` | Stance Change | Cambio Táctico | no modelada | L3 | E | Aegislash cambia Forma Espada/Escudo segun use ataque o King's Shield; formas no modeladas. | onModifyMove |
| `static` | Static | Electricidad Estática | no modelada | L2 | B | Contacto: 30% (random(10)<3) de paralizar al atacante. | onDamagingHit |
| `steadfast` | Steadfast | Impasible | no modelada | L2 | B | Si sufre retroceso (flinch): Vel +1. | onFlinch |
| `steamengine` | Steam Engine | Combustible | no modelada | L2 | B | Al recibir dano de Fuego o Agua: Vel +6 (tope +6). | onDamagingHit |
| `steelworker` | Steelworker | Acero Templado | no modelada | L1 | A | Movimientos de Acero propios: stat ofensiva x1.5. | onModifyAtk, onModifySpA |
| `steelyspirit` | Steely Spirit | Alma Acerada | no modelada | L1 | A | Movimientos de Acero propios y de aliados x1.5 (en singles, propios). | onAllyBasePower |
| `stench` | Stench | Hedor | no modelada | L2 | A | Anade un secundario de 10% flinch a sus movimientos daninos que no tengan ya flinch (onModifyMove -1). | onModifyMove |
| `stickyhold` | Sticky Hold | Viscosidad | no modelada | X | X | Impide perder el objeto por movimientos/habilidades ajenas; sin robos de objeto modelados. | onTakeItem |
| `stormdrain` | Storm Drain | Colector | modelada | - | - | Modelada (M1g): inmune a Agua y SpA +1. | onTryHit, onAnyRedirectTarget |
| `strongjaw` | Strong Jaw | Mandíbula Fuerte | no modelada | L1 | A | Movimientos con flags.bite x1.5. | onBasePower |
| `sturdy` | Sturdy | Robustez | no modelada | L2 | B | Inmune a movimientos OHKO; si esta a PS lleno y un movimiento lo dejaria a 0, sobrevive con 1 PS (sin consumirse). | onTryHit, onDamage |
| `suctioncups` | Suction Cups | Ventosas | no modelada | L3 | E | Impide ser forzado a salir (roar/whirlwind/drag); movimientos de forzado no modelados. | onDragOut |
| `superluck` | Super Luck | Afortunado | no modelada | L1 | C | CritRatio +1 (Tackle pasa de random(24) a random(8)). | onModifyCritRatio |
| `supersweetsyrup` | Supersweet Syrup | Teraformación 0 | no modelada | L1 | D | Al entrar (una vez por batalla): evasion -1 a los rivales. | onStart |
| `supremeoverlord` | Supreme Overlord | General Supremo | no modelada | L2 | A | Potencia x tabla segun aliados debilitados al entrar (0..5): [4096,4506,4915,5325,5734,6144]/4096. | onStart, onEnd, onBasePower |
| `surgesurfer` | Surge Surfer | Cola Surf | no modelada | L3 | E | En Electric Terrain: Vel x2 (terreno no modelado). | onModifySpe |
| `swarm` | Swarm | Enjambre | no modelada | L1 | A | Con PS <= maxPS/3: movimientos de Bicho x1.5. | onModifyAtk, onModifySpA |
| `sweetveil` | Sweet Veil | Velo Dulce | no modelada | L1 | B | Inmune a dormir y yawn (protege a aliados en dobles). | onAllySetStatus, onAllyTryAddVolatile |
| `swiftswim` | Swift Swim | Nado Rápido | modelada | - | - | Modelada (M1i): Vel x2 en lluvia. | onModifySpe |
| `swordofruin` | Sword of Ruin | Espada Debacle | no modelada | L2 | A | Def de los demas activos x0.75. | onStart, onAnyModifyDef |
| `symbiosis` | Symbiosis | Simbiosis | no modelada | X | X | Solo dobles: pasa su objeto a un aliado que usa el suyo. | onAllyAfterUseItem |
| `synchronize` | Synchronize | Sincronía | no modelada | L2 | B | Si otro Pokemon le infringe brn/par/psn/tox (no slp/frz, no Toxic Spikes), el infractor recibe el mismo estado. | onAfterSetStatus |
| `tabletsofruin` | Tablets of Ruin | Caldero Debacle | no modelada | L2 | A | Atk de los demas activos x0.75. | onStart, onAnyModifyAtk |
| `tangledfeet` | Tangled Feet | Tumbos | no modelada | L2 | C | Confuso: precision de los ataques rivales contra el x0.5 (ModifyAccuracy -1). | onModifyAccuracy |
| `tanglinghair` | Tangling Hair | Rizos Rebeldes | no modelada | L2 | B | Contacto: Vel -1 al atacante (como Gooey). | onDamagingHit |
| `technician` | Technician | Experto | modelada | - | - | Modelada (M1g): movimientos de potencia <=60 x1.5 (comprueba BP modificada con prioridad 30). | onBasePower |
| `telepathy` | Telepathy | Telepatía | no modelada | X | X | Solo dobles: inmune a movimientos de aliados. | onTryHit |
| `teraformzero` | Teraform Zero | Piel Dragontina | no modelada | L3 | E | Terapagos-Stellar al Teracristalizar: limpia clima y terreno (Tera no modelado). | onAfterTerastallization |
| `terashell` | Tera Shell | Turbotaladro | no modelada | L3 | E | Terapagos: a PS lleno recibe 0.5x dano salvo inmunidad natural; en Showdown 0.11.11 sin hook en la habilidad (ligado a especie/Tera). | — |
| `terashift` | Tera Shift | Títere Tóxico | no modelada | L3 | E | Terapagos cambia a forma Terastal al entrar; formas/Tera no modelados. | onSwitchIn |
| `teravolt` | Teravolt | Terravoltaje | no modelada | L3 | E | Como Mold Breaker (ignora habilidades rompibles) - transversal. | onStart, onModifyMove |
| `thermalexchange` | Thermal Exchange | Termoconversión | no modelada | L1 | B | Inmune a quemadura (y la cura); al recibir dano de Fuego: Atk +1. | onDamagingHit, onUpdate, onSetStatus |
| `thickfat` | Thick Fat | Sebo | modelada | - | - | Modelada (M1g): Fuego/Hielo recibidos: stat ofensiva rival x0.5. | onSourceModifyAtk, onSourceModifySpA |
| `tintedlens` | Tinted Lens | Cromolente | no modelada | L1 | A | Sus movimientos poco eficaces x2 (ModifyDamage). | onModifyDamage |
| `torrent` | Torrent | Torrente | no modelada | L1 | A | Con PS <= maxPS/3: movimientos de Agua x1.5. | onModifyAtk, onModifySpA |
| `toughclaws` | Tough Claws | Garra Dura | modelada | - | - | Modelada (M1g): movimientos de contacto x5325/4096 (1.3). | onBasePower |
| `toxicboost` | Toxic Boost | Ímpetu Tóxico | no modelada | L1 | A | Con psn/tox: movimientos fisicos x1.5 de potencia (onBasePower 19). | onBasePower |
| `toxicchain` | Toxic Chain | Teracaparazón | no modelada | L2 | B | Sus movimientos daninos (cualquiera, no solo contacto): 30% (random(10)<3) de envenenar gravemente (Shield Dust lo anula sin RNG). | onSourceDamagingHit |
| `toxicdebris` | Toxic Debris | Capa Tóxica | no modelada | L2 | B | Al recibir dano de un movimiento fisico: pone una capa de Toxic Spikes en el lado rival (hasta 2). | onDamagingHit |
| `trace` | Trace | Calco | no modelada | L3 | E | Al entrar copia la habilidad de un rival (sin notrace); mutacion de habilidad por muestreo RNG. | onStart, onUpdate |
| `transistor` | Transistor | Transistor | no modelada | L1 | A | Movimientos de Electrico propios: stat ofensiva x5325/4096 (1.3). | onModifyAtk, onModifySpA |
| `triage` | Triage | Primer Auxilio | no modelada | L2 | C | Movimientos con flags.heal +3 de prioridad (incluye drenaje como Giga Drain/Drain Punch). | — |
| `truant` | Truant | Ausente | no modelada | L2 | D | Actua un turno si y otro no (onBeforeMove prioridad 9; falla el turno alterno). | onStart, onBeforeMove |
| `turboblaze` | Turboblaze | Turbollama | no modelada | L3 | E | Como Mold Breaker - transversal. | onStart, onModifyMove |
| `unaware` | Unaware | Ignorante | no modelada | L2 | D | Ignora cambios de etapas del rival: al atacar ignora Def/SpD/evasion; al ser atacado ignora Atk/SpA/precision. | onAnyModifyBoost |
| `unburden` | Unburden | Liviano | no modelada | L2 | D | Vel x2 tras perder/consumir su objeto; se pierde al cambiar (y al obtener objeto nuevo). | onAfterUseItem, onTakeItem, onEnd |
| `unnerve` | Unnerve | Nerviosismo | no modelada | L2 | D | Los rivales no pueden comer bayas mientras este activo (Sitrus/Lum). | onStart, onEnd, onFoeTryEatItem |
| `unseenfist` | Unseen Fist | Puño Invisible | no modelada | L3 | E | Sus movimientos de contacto ignoran Proteccion; Protect/volatiles no modelados. | onModifyMove |
| `vesselofruin` | Vessel of Ruin | Caldero Debacle | no modelada | L2 | A | SpA de los demas activos x0.75. | onStart, onAnyModifySpA |
| `victorystar` | Victory Star | Tinovictoria | no modelada | L1 | C | Precision propia (y de aliados) x4506/4096 (~1.1) [AnyModifyAccuracy -1]. | onAnyModifyAccuracy |
| `vitalspirit` | Vital Spirit | Espíritu Vital | modelada | - | - | Modelada (M1g): inmune a sueno. | onUpdate, onSetStatus, onTryAddVolatile |
| `voltabsorb` | Volt Absorb | Absorbe Electricidad | modelada | - | - | Modelada (M1g): inmune a Electrico y cura 1/4. | onTryHit |
| `wanderingspirit` | Wandering Spirit | Alma Errante | no modelada | L2 | B | Contacto: intercambia habilidades con el atacante (skill swap). | onDamagingHit |
| `waterabsorb` | Water Absorb | Absorbe Agua | modelada | - | - | Modelada (M1g): inmune a Agua y cura 1/4. | onTryHit |
| `waterbubble` | Water Bubble | Pompa | no modelada | L1 | A | Movimientos de Agua propios: stat ofensiva x2; stat ofensiva rival de Fuego x0.5; inmune a quemadura. | onSourceModifyAtk, onSourceModifySpA, onModifyAtk, onModifySpA, onUpdate, onSetStatus |
| `watercompaction` | Water Compaction | Hidrorrefuerzo | no modelada | L2 | B | Al recibir dano de Agua: Def +2 (si sigue vivo). | onDamagingHit |
| `waterveil` | Water Veil | Velo Agua | modelada | - | - | Modelada (M1g): inmune a quemadura. | onUpdate, onSetStatus |
| `weakarmor` | Weak Armor | Armadura Frágil | no modelada | L2 | B | Al recibir dano de un movimiento fisico: Def -1, Vel +2 (si sigue vivo). | onDamagingHit |
| `wellbakedbody` | Well-Baked Body | Cuerpo Horneado | no modelada | L1 | B | Inmune a Fuego; al absorberlo Def +2. | onTryHit |
| `whitesmoke` | White Smoke | Humo Blanco | no modelada | L2 | D | Como Clear Body (impide bajadas de etapas ajenas). | onTryBoost |
| `wimpout` | Wimp Out | Huida | no modelada | L3 | E | Como Emergency Exit: cambio forzado a mitad de turno al bajar a <=1/2 PS. | onEmergencyExit |
| `windpower` | Wind Power | Energía Eólica | no modelada | L3 | E | Al recibir dano de movimiento de viento o si empieza Tailwind: gana Charge; Charge/Tailwind no modelados. | onDamagingHit, onSideConditionStart, onDamagingHitOrder |
| `windrider` | Wind Rider | Surcavientos | no modelada | L2 | B | Inmune a movimientos de viento (flags.wind) y Atk +1 al absorberlos; con Tailwind propio +1; Tailwind no modelado. | onStart, onTryHit, onSideConditionStart |
| `wonderguard` | Wonder Guard | Superguarda | modelada | - | - | Modelada (M1g): solo le pasa dano de movimientos supereficaces (salvo Struggle). | onTryHit |
| `wonderskin` | Wonder Skin | Piel Milagro | no modelada | L2 | C | Movimientos de estado con tirada de precision contra el: precision = 50 (ModifyAccuracy prioridad 10). | onModifyAccuracy |
| `zenmode` | Zen Mode | Modo Daruma | no modelada | L3 | E | Darmanitan cambia a forma Zen al residual segun PS <=1/2; formas no modeladas. | onResidual, onEnd, onResidualOrder |
| `zerotohero` | Zero to Hero | Cambio Heroico | no modelada | L3 | E | Palafin cambia a forma Heroe al cambiar fuera; formas no modeladas. | onSwitchOut, onSwitchIn |

## 3. Listas por lotes (ids exactos, copiables)

Cada bloque es una lista de ids separada por espacios (lista para pegar en un array/objeto de trabajo o
en un prompt de implementación). La clase va en el título; dentro de un mismo lote se puede implementar
en el orden en que aparecen (primero los que solo tocan `CalcDamage`, luego los que añaden hooks).

### Lote A - L1 (27)
```
blaze defeatist dragonsmaw flareboost furcoat heatproof hustle icescales ironfist marvelscale megalauncher neuroforce overgrow prismarmor rockypayload sharpness skilllink sniper steelworker steelyspirit strongjaw swarm tintedlens torrent toxicboost transistor waterbubble
```

### Lote A - L2 (19)
```
analytic aurabreak beadsofruin darkaura fairyaura heavymetal lightmetal longreach orichalcumpulse punkrock reckless serenegrace sheerforce stakeout stench supremeoverlord swordofruin tabletsofruin vesselofruin
```

### Lote B - L1 (10)
```
bulletproof earlybird innerfocus pastelveil purifyingsalt regenerator soundproof sweetveil thermalexchange wellbakedbody
```

### Lote B - L2 (49)
```
aftermath angerpoint angershell baddreams beastboost berserk chillingneigh corrosion cottondown damp effectspore flamebody flashfire flowerveil goodasgold gooey grimneigh innardsout ironbarbs justified leafguard lingeringaroma liquidooze moody moxie mummy overcoat poisonheal poisonpoint poisonpuppeteer poisontouch rattled roughskin sandspit shielddust soulheart stamina static steadfast steamengine sturdy synchronize tanglinghair toxicchain toxicdebris wanderingspirit watercompaction weakarmor windrider
```

### Lote C - L1 (6)
```
battlearmor compoundeyes merciless shellarmor superluck victorystar
```

### Lote C - L2 (12)
```
armortail dazzling galewings gorillatactics noguard prankster queenlymajesty quickdraw stall tangledfeet triage wonderskin
```

### Lote D - L1 (4)
```
dauntlessshield intrepidsword speedboost supersweetsyrup
```

### Lote D - L2 (27)
```
airlock bigpecks clearbody cloudnine competitive contrary defiant download fullmetalbody guarddog hypercutter illuminate keeneye klutz mindseye mirrorarmor opportunist pressure quickfeet scrappy simple slowstart truant unaware unburden unnerve whitesmoke
```

### Lote E - L3 (82)
```
aerilate arenatrap aromaveil asoneglastrier asonespectrier battlebond cheekpouch colorchange comatose cudchew cursedbody cutecharm dancer deltastream desolateland disguise electricsurge electromorphosis embodyaspectcornerstone embodyaspecthearthflame embodyaspectteal embodyaspectwellspring emergencyexit flowergift forecast galvanize grasspelt grassysurge gulpmissile hadronengine harvest hungerswitch iceface illusion imposter infiltrator libero liquidvoice magicbounce magician magnetpull mimicry mistysurge moldbreaker multitype myceliummight neutralizinggas normalize oblivious parentalbond perishbody pickpocket pixilate powerconstruct primordialsea protean protosynthesis psychicsurge quarkdrive refrigerate ripen rivalry rkssystem schooling screencleaner seedsower shadowtag shieldsdown stancechange suctioncups surgesurfer teraformzero terashell terashift teravolt trace turboblaze unseenfist wimpout windpower zenmode zerotohero
```

### Lote X - X (32)
```
noability anticipation ballfetch battery commander costar curiousmedicine dragonize eelevate firemane forewarn friendguard frisk gluttony healer honeygather hospitality megasol minus pickup piercingdrill plus powerofalchemy powerspot propellertail receiver runaway spicyspray stalwart stickyhold symbiosis telepathy
```

### 3.1 Lote E (L3) agrupado por sistema que falta

- **Terreno** (11): `electricsurge grassysurge psychicsurge mistysurge hadronengine seedsower grasspelt
  surgesurfer mimicry quarkdrive protosynthesis`
- **Atrapar / cambio forzado / redirección** (7): `arenatrap shadowtag magnetpull emergencyexit wimpout
  suctioncups` (+ la parte DragOut de `guarddog`, ya L2)
- **Formas / especie / objeto de forma** (22): `disguise iceface gulpmissile schooling shieldsdown
  powerconstruct zenmode hungerswitch forecast flowergift multitype rkssystem stancechange zerotohero
  terashift terashell teraformzero embodyaspectteal embodyaspecthearthflame embodyaspectwellspring
  embodyaspectcornerstone battlebond`
- **Cambio de tipo de movimiento / del Pokémon** (9): `aerilate pixilate refrigerate galvanize normalize
  liquidvoice protean libero colorchange`
- **Supresión / ignorar habilidades** (5): `moldbreaker teravolt turboblaze neutralizinggas
  myceliummight`
- **Pantallas / volátiles / estados avanzados** (12): `aromaveil comatose cursedbody magicbounce
  infiltrator screencleaner unseenfist perishbody dancer suctioncups` (duplicado intencional en
  atrapar si se separa por sistema) 
- **Clima fuerte** (3): `desolateland primordialsea deltastream`
- **Bayas / objetos / robo o copia de objeto** (7): `cheekpouch cudchew harvest ripen pickpocket
  magician symbiosis`
- **Copia de habilidad / Transform / ilusión** (3): `trace imposter illusion`
- **RNG / forma rara** (5): `electromorphosis windpower rivalry cutecharm parentalbond`

> Nota: las listas de sistemas se solapan con `Lote E` (p. ej. `suctioncups` aparece en dos grupos); la
> lista canónica sin duplicados es el bloque `Lote E` de arriba (82 ids, 81 no modeladas + `oblivious`
> parcial). Para implementar, cada sistema suele desbloquear varias habilidades a la vez: primero terreno
> (11), luego cambio de tipo (9), luego supresión tipo Mold Breaker (5), etc.

### 3.2 Fuera de alcance (X, 32 ids)

`noability anticipation ballfetch battery commander costar curiousmedicine dragonize eelevate firemane
forewarn friendguard frisk gluttony healer honeygather hospitality megasol minus pickup piercingdrill plus
powerofalchemy powerspot propellertail receiver runaway spicyspray stalwart stickyhold symbiosis
telepathy`

De estos, 7 son `isNonstandard` (`noability` Past; `dragonize eelevate firemane megasol piercingdrill
spicyspray` Future) y 16 son solo-dobles/aliados. `gluttony` y `stickyhold` quedan en X por no existir
hoy bayas de umbral ni robo de objetos; si se amplía el set de objetos pasan a L3.

## 4. Reglas exactas de Showdown 0.11.11 para L1 y L2

Todo lo de esta sección está contrastado con el código de `pokemon-showdown@0.11.11` (no con memoria de
generaciones anteriores). Las fracciones se dan como `[num, den]` de `chainModify` (base 4096) y como
multiplicador decimal cuando ayuda.

### 4.0 Preliminares: eventos, prioridades y aritmética de Showdown

**Orden de handlers en `runEvent(eventid, target, source, sourceEffect, relayVar)`**
1. Se recogen handlers del target (y del source/aliados/campo según el prefijo del hook: `onSourceX` se
   ejecuta en el evento `X` del target cuando el effect holder es el source; `onAnyX` se ejecuta para
   cualquier activo; `onAllyX` para el propio portador y aliados; `onFoeX` para rivales).
2. Orden (`speedSort`): **prioridad descendente** (`onXPriority`), después **velocidad descendente** del
   portador (`pokemon.speed` = `getActionSpeed()` truncado), después `subOrder` ascendente (Ability=7,
   Item=8; excepciones Poison Touch/Perish Body=6, Stall=9), después `effectOrder`. Empates: orden estable.
   `onModifyAtk` de Huge Power (prioridad 5) va antes que Choice Band (prioridad 1) y que Ruin (0).
3. Excepciones left-to-right (`TryHit`, `DamagingHit`, `Invulnerability`, `EntryHazard`): **`order` explícito
   ascendente** (order 1 antes que order 2; los que no tienen `order` van al final con valor 4294967296),
   luego prioridad descendente, luego índice izquierda→derecha (bando 0 antes que bando 1).
   En `DamagingHit`: Rough Skin/Iron Barbs/Aftermath/Innards Out (`order:1`) → Rocky Helmet (`order:2`) →
   resto de habilidades sin `order` (Static, Flame Body, Gooey, Stamina, Toxic Debris, Poison Touch source…).
4. Si un handler devuelve `null`/`false`, el evento se corta (inmunidades `onTryHit` devuelven `null`).
   Si devuelve un número/valor, sustituye `relayVar` y el evento sigue.
5. Al final, **si `relayVar` es un número entero**, se aplica `modify(relayVar, event.modifier)` (el
   modificador acumulado por `chainModify`). Si `relayVar` es no entero (p. ej. 67.5 de multiaccuracy), el
   modificador NO se aplica.

**Aritmética**
- `modify(value, num, den=1)`: `mod = trunc(num*4096/den)`; `tr((tr(value*mod) + 2047) / 4096)` (redondeo
  mitad hacia abajo; el motor ya tiene `ModifyDamage` y `ChainMod`, que coinciden).
- `chainModify(num, den)`: `next = trunc(num*4096/den)`; `modifier = (trunc(prev*4096)*next + 2048) >> 12`
  (en unidades de 4096). Varios `chainModify` en el mismo evento se multiplican entre sí y se aplican una
  sola vez con `modify` al final (orden de multiplicación por prioridad/velocidad puede cambiar ±1 por
  truncamientos).
- `modify` directo frente a `chainModify`: Hustle (`onModifyAtk` devuelve `this.modify(atk, 1.5)`) y los
  modificadores de stat del clima (prioridad 10, p. ej. SpD de Roca en arena, Def de Hielo en nieve) hacen
  `modify` inmediato; NO se encadenan con los demás. El resto usa `chainModify`.
- Daño y cura (`Battle.damage`/`Pokemon.damage`, `Battle.heal`): truncan hacia abajo (enteros positivos);
  si el valor positivo es <1 se convierte en 1 (`maxPS/16`=0.8→1); 0 da 0 (p. ej. Disguise). La cura falla
  si el objetivo está a PS lleno o debilitado. `baseMaxhp == maxhp` en individuales sin Dinamax.
- RNG: `random(n)` = `Random(n)` del motor (0..n-1); `random(a,b)` = `Random(a,b)`; `randomChance(n,d)` =
  `Random(d) < n`. Ojo: Showdown consume `random(0,2)` en `shuffle` para desempatar ordenaciones
  (`speedSort`) — en las sondas hay que guionizar también esas llamadas, aunque el motor no las consuma
  igual (ver sección 6).

**Flujo relevante de un golpe (singles, Gen 9)**
`TryHit` (habilidades inmunidad/absorción) → inmunidad de tipo (`runImmunity`, Levitate incluida) →
`TryImmunity` (polvo natural, Prankster vs Siniestro) → precisión
(`ModifyAccuracy` → etapas → `Accuracy` (No Guard) → `random(100)`) → cálculo de daño
(`ModifyCritRatio` → tirada crítico `random(24/8/2/1)` → `CriticalHit` (Battle Armor) → `BasePower` →
`ModifyAtk`/`ModifyDef` → `WeatherModifyDamage` → crítico ×1.5 → randomizer `random(16)` → STAB →
tipos → quemadura → `ModifyDamage` → `Damage` (Sturdy, Focus Sash, Disguise…)) → efectos del movimiento
(estado/etapas/volátiles; `ChangeBoost` → tope ±6 → `TryBoost` → por stat `AfterEachBoost` → `AfterBoost`)
→ `self` del movimiento (tira `random(100)` siempre si hay `self.boosts`; `self.chance` si existe) →
`secondaries` (`ModifySecondaries` (Shield Dust) → `random(100)` por secundario y golpe, aunque el objetivo
cayera; `self` del secundario sí se aplica) → `DamagingHit` (orden left-to-right anterior) → `AfterHit`
(despertar/cura de Wake-Up Slap/Smelling Salts) → `Update` (Bayas: TrySitrus) → siguiente golpe →
`AfterMoveSecondarySelf` (Vidasfera, Magician; **se omite entero si Sheer Force eliminó secundarios**) →
retroceso/drenaje → residual.

**Hooks que el motor NO tiene hoy** (relevantes para L1/L2): `onModifyMove`, `onModifyPriority` /
`onFractionalPriority`, `onDamagingHit`/`onSourceDamagingHit`, `onAfterMoveSecondary`,
`onAfterEachBoost`/`onAfterBoost`/`onChangeBoost`/`onTryBoost`, `onModifyAtk/Def/SpA/SpD/Spe` con
prioridades y encadenado, `onSourceModifyAccuracy`/`onModifyAccuracy` completos, `onCriticalHit`,
`onDeductPP`, `onModifyWeight`, `onSourceTryHeal`, `onAfterSetStatus`, `onSwitchOut` (Natural Cure ya está
como caso especial), `onFoeTryEatItem`, `onAnyFaint`/`onSourceAfterFaint`, `onResidual` orden 28/29.
Algunos se pueden resolver ad hoc en los puntos existentes de `CcBattle.cpp` sin montar un bus de eventos
completo, pero conviene centralizar el orden (ver sección 7).

---

### 4.1 Lote A — Daño y estadísticas (L1/L2)

#### A.1 Modificadores de stat ofensiva (`onModifyAtk` / `onModifySpA`)

En Showdown todos los modificadores de Atk/SpA del mismo evento se ordenan por prioridad descendente y
luego velocidad, y se encadenan con `chainModify` (salvo Hustle, que hace `modify` directo). El resultado
se aplica a la stat antes de entrar en la fórmula de daño (la stat con etapas y parálisis ya está
calculada; `BoostedStat` del motor).

| Habilidad | Condición | Efecto | Prioridad | Nota |
|---|---|---|---|---|
| Huge Power / Pure Power | siempre, físico | Atk ×2 (`chainModify 8192`) | 5 | **Modelada** (M1g) |
| Guts | estado alterado, físico | Atk ×1.5 (`6144`) | 5 | **Modelada** M1g; además ignora quemadura |
| Hustle | siempre, físico | Atk ×1.5 con **`modify` directo** (redondeo inmediato) | 5 | L1; ver precisión en C |
| Defeatist | `hp <= maxhp/2` (división entera) | Atk y SpA ×0.5 (`2048`) | 5 | L1 |
| Blaze / Torrent / Overgrow / Swarm | `hp <= maxhp/3` y movimiento Fuego/Agua/Planta/Bicho | ×1.5 (`6144`) | 5 | L1 (4 habilidades) |
| Water Bubble | movimiento de Agua | Atk y SpA ×2 (`8192`) | 5 | L1; además Fuego rival ×0.5 y quemadura inmune |
| Dragon's Maw | movimiento Dragón | ×1.5 (`6144`) | 5 | L1 |
| Rocky Payload | movimiento Roca | ×1.5 (`6144`) | 5 | L1 |
| Steelworker | movimiento Acero | ×1.5 (`6144`) | 5 | L1 |
| Transistor | movimiento Eléctrico | ×5325/4096 (1.3) | 5 | L1 (Gen 9: 1.3, no 1.5) |
| Flash Fire | volátil `flashfire` activo y movimiento Fuego | ×1.5 (`6144`) | 5 | L2; el bonus vive en el **volátil** `flashfire`, no en la habilidad; se pierde al cambiar |
| Orichalcum Pulse | clima efectivo sol y Atk | ×5461/4096 (1.333) | 5 | L2; el 5461/4096 NO es 4/3 exacto; solo Atk (no SpA), en singles con sol |
| Stakeout | `!defender.activeTurns` | Atk y SpA ×2 (`8192`) | 5 | L2; en la práctica solo si el objetivo **cambió voluntariamente este mismo turno** (ver A.5) |
| Solar Power | sol, SpA | ×1.5 (`6144`) | 5 | **Modelada** M1i (solo SpA) |
| Choice Band / Choice Specs | ítem, físico/especial | ×1.5 (`6144`) | 1 (ítem) | **Modelado** M1h |
| Tablets of Ruin | rival con Tablets, atacante sin Tablets, físico | ×0.75 (`3072`) sobre **cualquier** Atk | 0 (`onAnyModifyAtk`) | L2; ver A.4 |
| Vessel of Ruin | rival con Vessel, atacante sin Vessel, especial | ×0.75 (`3072`) sobre SpA | 0 | L2 |
| Flash Fire (modelado) | — | — | — | — |

Orden recomendado en `CalcDamage` para Atk/SpA (equivalente a Showdown):
1. `A = BoostedStat(...)` (etapas + parálisis no aplican a Atk/SpA; para Def/SpD/otras ver abajo).
2. Si Hustle y físico: `A = ModifyDamage(A, 6144)` (inmediato).
3. `atkMod = 4096`; encadenar en este orden: habilidades de prioridad 5 (Huge/Pure, Guts, Defeatist,
   Blaze/Torrent/Overgrow/Swarm, Water Bubble, Dragon's Maw, Rocky Payload, Steelworker, Transistor,
   Flash Fire, Orichalcum Pulse, Stakeout), luego Choice Band/Specs (`6144`, prioridad 1), luego Ruin
   (`3072`, prioridad 0). Aplicar una sola vez `A = ModifyDamage(A, atkMod)`.
4. Nota: Guts está en prioridad 5 y Huge Power también; no coexisten de forma natural (una habilidad por
   Pokémon), así que el orden relativo entre ambas solo importa con Mummy/Skill Swap (L2/L3).

#### A.2 Modificadores de stat defensiva (`onModifyDef` / `onModifySpD`)

`CalcDamage` actual ya aplica clima (prioridad 10, `modify` inmediato) y luego `defMod` (Eviolite/Chaleco).
Añadir:

| Habilidad | Condición | Efecto | Prioridad | Nota |
|---|---|---|---|---|
| Fur Coat | siempre, Def | ×2 (`8192`) | 6 | L1; se encadena con Eviolite (prioridad 2) y Sword of Ruin (0) |
| Marvel Scale | con estado (cualquiera: brn/par/psn/tox/slp/frz) | Def ×1.5 (`6144`) | 6 | L1 |
| Thick Fat (modelada) | movimiento Fuego/Hielo | stat ofensiva rival ×0.5 (`2048`) | 6 (Atk) / 5 (SpA) | Modelada M1g |
| Heatproof | movimiento Fuego | stat ofensiva rival ×0.5 (`2048`) | 6 (Atk) / 5 (SpA) | L1; además quema = 1/2 daño residual |
| Purifying Salt | movimiento Fantasma | stat ofensiva rival ×0.5 (`2048`) | 6 (Atk) / 5 (SpA) | L1; además inmune a estados |
| Water Bubble | movimiento Fuego | stat ofensiva rival ×0.5 (`2048`) | 5 (Atk y SpA) | L1; además Agua ×2 y quemadura inmune |
| Grass Pelt | Grassy Terrain, Def | ×1.5 (`6144`) | 6 | L3 (terreno) |
| Eviolite / Assault Vest | ítem | ×1.5 (`6144`) | 2 / 1 | **Modelados** M1h |
| Sword of Ruin | rival con Sword, defensor sin Sword, físico | Def ×0.75 (`3072`) | 0 | L2 |
| Beads of Ruin | rival con Beads, defensor sin Beads, especial | SpD ×0.75 (`3072`) | 0 | L2 |
| Protosynthesis/Quark Drive | L3 | ×5325/4096 o Spe ×1.5 | 6 (Def/SpD) / 5 (Atk/SpA) | L3 |

Orden: clima (`modify` inmediato prioridad 10) → habilidades (6) → Eviolite (2) → Assault Vest (1) →
Ruin (0), todo lo posterior encadenado en `defMod` y aplicado una vez. El motor debe encadenar Fur Coat /
Marvel Scale en `defMod` **antes** de Eviolite/Chaleco (hoy `defMod` empieza por Eviolite).

#### A.3 Modificadores de daño final (`ModifyDamage`)

Evento `ModifyDamage` (tras STAB, tipos y quemadura, antes de devolver el daño). Handlers del atacante
(`onModifyDamage`) y del defensor (`onSourceModifyDamage`) se ordenan por prioridad (todos 0 aquí) y
velocidad; los ítems del atacante (Vidasfera/Cinta Experto) son handlers del mismo evento (prioridad 0,
subOrder ítem 8 tras Ability 7 a igualdad de velocidad).

| Habilidad | Condición | Efecto (`chainModify`) | Nota |
|---|---|---|---|
| Multiscale / Shadow Shield | `defender.hp == defender.maxhp` (PS lleno) | ×0.5 (`2048`) | **Modeladas** M1g |
| Filter / Solid Rock | `typeMod > 0` (supereficaz) | ×0.75 (`3072`) | **Modeladas** M1g |
| Prism Armor | `typeMod > 0` | ×0.75 (`3072`) | L1; `flags` SIN `breakable`: Mold Breaker no lo anula |
| Fluffy | Fuego ×2 y/o contacto ×0.5 (se multiplican: si ambos, 2×0.5=1) | `8192` / `2048` | **Modelada** M1g |
| Ice Scales | movimiento especial | ×0.5 (`2048`) | L1 |
| Punk Rock | movimiento recibido con `flags.sound` | ×0.5 (`2048`) | L2; además propio sonido ×5325/4096 |
| Tinted Lens | `typeMod < 0` (poco eficaz) | ×2 (`8192`) | L1 |
| Neuroforce | `typeMod > 0` (supereficaz) | ×5120/4096 (1.25) | L1 |
| Sniper | `crit == true` | ×1.5 (`6144`) | L1 |
| Friend Guard | aliados (dobles) | ×0.75 | X |
| Vidasfera (ítem) | siempre | ×5324/4096 (~1.3) | **Modelado** M1h (se omite con Sheer Force: ver A.6) |
| Cinta Experto (ítem) | `typeMod > 0` | ×4915/4096 (~1.2) | **Modelado** M1h |

`typeMod` es el multiplicador de tipos agregado antes de truncar (el `typeEff` que ya calcula el motor:
`>1.0` supereficaz, `<1.0` poco eficaz). Gotcha de redondeo: si defensor tiene Multiscale y atacante
Vidasfera, Showdown encadena ambos en el mismo evento (el orden exacto depende de la velocidad de los
portadores cuando ambos son prioridad 0); para números dorados conviene probar la combinación.

#### A.4 Habilidades Ruin y Auras

**Ruin** (`beadsofruin`, `swordofruin`, `tabletsofruin`, `vesselofruin`): hook `onAnyModifySpD/Def/Atk/SpA`.
Lógica exacta (p. ej. Tablets):
```
onAnyModifyAtk(atk, source, target, move):
  if (source.hasAbility("tabletsofruin")) return;        // el portador no se ve afectado
  if (!move.ruinedAtk) move.ruinedAtk = abilityHolder;   // solo el primer portador
  if (move.ruinedAtk !== abilityHolder) return;
  return chainModify(0.75);
```
En individuales se traduce en:
- Tablets: si el **defensor** tiene Tablets y el atacante no → Atk del atacante ×0.75. (Si el atacante
  tiene Tablets, su propio Atk no se toca; el rival no usa Atk contra él salvo confusión/autogolpe.)
- Vessel: si el defensor tiene Vessel y el atacante no → SpA del atacante ×0.75.
- Sword: si el atacante tiene Sword y el defensor no → Def del defensor ×0.75.
- Beads: si el atacante tiene Beads y el defensor no → SpD del defensor ×0.75.
- Si ambos activos tienen la misma Ruin, ninguno de los dos stats se modifica. Si cada uno tiene una Ruin
  distinta, ambas pueden aplicar (p. ej. Sword en atacante + Tablets en defensor → Def ×0.75 y Atk ×0.75).
- No afecta a stats de Pokémon debilitados; sí a los dos activos en singles (el rival de quien la lleva).
- `onStart` solo muestra mensaje (no hay efecto de entrada).

**Auras** (`darkaura`, `fairyaura`, `aurabreak`): `onAnyBasePower` con `onAnyBasePowerPriority: 20`.
- Dark Aura / Fairy Aura: si `target !== source` (no autoobjetivo), movimiento no Estado y tipo
  Siniestro/Hada respectivamente → `chainModify([5448, 4096])` (1.330078125, no 4/3 exacto). El
  `move.auraBooster` garantiza que con varios portadores no se aplique más de una vez (en singles
  irrelevante). Afecta a **ambos bandos** (cualquier activo), sea quien sea el portador. Si el objetivo es
  el propio usuario (p. ej. Autotomía no es dañino; movimientos de auto-daño no existen en singles), no.
- Aura Break: `onAnyTryPrimaryHit` (antes de BasePower): si `target !== source` y no es Estado, marca
  `move.hasAuraBreak = true`. Con `hasAuraBreak`, Dark/Fairy Aura usan `[3072, 4096]` = 0.75 en vez de
  1.330078125. Aura Break no cambia nada si no hay Aura activa.

#### A.5 Potencia base (`onBasePower`)

Orden en Showdown: handlers de `BasePower` por prioridad descendente y luego velocidad; todos hacen
`chainModify` salvo Technician, que además consulta el modificador ya acumulado con `modify`:

- **Technician** (modelada): prioridad 30; `bpAfter = modify(bp, event.modifier)`; si `bpAfter <= 60`
  encadena ×1.5. Como corre antes que casi todo (prioridades 17–24), en la práctica compara la BP base
  (o la de modificadores de prioridad >30, ninguno en L1/L2). Ojo: Sheer Force (21) y Tough Claws (21) van
  después, así que un movimiento de 60 BP con Tough Claws sigue recibiendo Technician y Tough Claws.
- **Iron Fist** (`flags.punch`): ×4915/4096 (1.2), prioridad 23. Cargar `flags.punch` en `MoveData`.
- **Reckless** (retroceso o `hasCrashDamage`): ×4915/4096 (1.2), prioridad 23. `MoveData` ya tiene
  `recoilNum`; para los 4 movimientos con daño por fallo (`axekick`, `highjumpkick`, `jumpkick`,
  `supercellslam`) hace falta exportar `hasCrashDamage` (o lista fija). Struggle no se bonifica en Gen 9
  (no tiene recoil en los datos de Showdown).
- **Sharpness** (`flags.slicing`): ×1.5, prioridad 19.
- **Strong Jaw** (`flags.bite`): ×1.5, prioridad 19.
- **Mega Launcher** (`flags.pulse`): ×1.5, prioridad 19.
- **Flare Boost** (quemado, especial): ×1.5, prioridad 19.
- **Toxic Boost** (psn/tox, físico): ×1.5, prioridad 19.
- **Dry Skin** (modelada): Fuego recibido ×1.25 (`5120`, prioridad 17) — ya está en el motor.
- **Tough Claws** (modelada): contacto ×5325/4096 (1.3), prioridad 21.
- **Sand Force** (modelada): arena + Roca/Tierra/Acero ×5325/4096, prioridad 21.
- **Sheer Force** (secundarios eliminados / `hasSheerForceBoost`): ×5325/4096 (1.3), prioridad 21.
- **Supreme Overlord**: × tabla `[4096, 4506, 4915, 5325, 5734, 6144]` según `fallen` (0..5), prioridad 21.
  `fallen = min(aliados debilitados, 5)` en el momento de entrar (`onStart`); en individuales solo cambia
  al entrar el portador (mientras está activo no puede debilitarse ningún otro aliado). Tabla exacta:
  0→4096 (1.0), 1→4506 (1.1001), 2→4915 (1.19995), 3→5325 (1.3), 4→5734 (1.3999), 5→6144 (1.5).
- **Analytic**: ×5325/4096 (1.3), prioridad 21, si **ningún otro activo va a moverse después** en el
  turno (`queue.willMove(target)` falso para todos los demás). En individuales: si el objetivo ya ejecutó
  su acción del turno (o no va a actuar porque ya le tocó) → ×1.3; si el objetivo aún tiene su acción
  pendiente en la cola → no. Ojo con el orden: `pendingMove[foe]` del motor es true mientras no se haya
  resuelto su movimiento; un objetivo más rápido que ya movió (o intentó moverse y falló por parálisis/
  sueño/flinch) ya no tiene acción pendiente → Analytic sí aplica. Ver sonda `analytic_order`.
- **Steely Spirit**: `onAllyBasePower` prioridad 22, si tipo Acero → ×1.5 (`6144`). Como `onAlly` incluye
  al propio portador, en individuales es Steel ×1.5 propio. (Con dos Steely Spirit en dobles se acumula.)
- **Punk Rock**: ×5325/4096 (1.3), prioridad 7, si el movimiento propio tiene `flags.sound`. Muy baja
  prioridad: se encadena después de Technician/Tough Claws/etc. (importa poco, todo es multiplicativo).
- **Water Bubble** ya está arriba (stat ×2, no BasePower).
- **Rivalry** (L3/X): ×1.25 mismo género / ×0.75 distinto, prioridad 24, solo si ambos tienen género.
- **Auras** (5448/4096 o 3072/4096), prioridad 20.
- **`-ate` / Normalize** (L3): ×4915/4096 (1.2) con prioridad 23, y cambian el tipo antes (evento
  `ModifyType`, prioridad -1; Normalize +1). Ver sección 3.1.

#### A.6 Sheer Force, Serene Grace, Stench y `onModifyMove`

Hooks `onModifyMove` (prioridad descendente): Stalwart/Propeller Tail +1; Sheer Force, Mold Breaker,
Mycelium Might, Long Reach, Infiltrator, Unseen Fist 0; Stench -1; Serene Grace -2; Scrappy/Mind's Eye -5.
En L1/L2:

- **Sheer Force** (`sheerforce`, L2):
  - `onModifyMove`: si `move.secondaries` existe y `!move.hasSheerForceBoost`: borra `secondaries`, borra
    `self` y, si `move.id === "clangoroussoulblaze"`, borra `selfBoost`; marca `move.hasSheerForce = true`.
    (En los datos del motor: si el movimiento tiene `secondaries` o `secondary`; ojo `electroshot` y
    `orderup` tienen `hasSheerForceBoost: true` en Showdown y no se exporta → añadir a datos o lista.)
  - `onBasePower`: ×5325/4096 (1.3) si `move.hasSheerForce || move.hasSheerForceBoost` (prioridad 21).
  - Efectos colaterales de `move.hasSheerForce` con la habilidad: se omiten TODOS los secundarios y `self`;
    se omite `AfterMoveSecondary` (Berserk/Anger Shell/Color Change/Pickpocket) y `AfterMoveSecondarySelf`
    (retroceso de Vidasfera, Magician); se omite la comprobación de Emergency Exit/Wimp Out por daño de
    ese movimiento. Sonda `sheerforce_bodyslam_lo`: Body Slam+Vidasfera 125 de daño vs 97 sin habilidad,
    sin parálisis, sin tirada de secundario y sin retroceso (p1 235).
  - Interacción con Shield Dust: el defensor filtra secundarios antes de las tiradas; si Sheer Force ya
    los borró no hay nada que filtrar (mismo resultado, sin RNG).
- **Serene Grace** (`serenegrace`, L2): `onModifyMove` (prioridad -2): para cada `secondary` de
  `move.secondaries` con `chance` verdadero, `chance *= 2`; y si `move.self?.chance`, `self.chance *= 2`.
  No toca secundarios sin `chance` (100 no se dobla; en Showdown los secundarios de 100% no suelen llevar
  `chance`, y el motor usa `chance=100` por defecto: solo doblar si el dato original tenía `chance`
  explícito y <100; en `moves.json` hay que distinguir "sin chance" de "chance 100"). Body Slam 30→60;
  sonda: raw 59 aplica, 60 no. No afecta a `selfBoosts` de Close Combat/Overheat (no tienen `chance`).
- **Stench** (`stench`, L2): `onModifyMove` (prioridad -1): si `move.category !== "Status"`, se asegura
  `move.secondaries` (array) y, si ningún secundario tiene `volatileStatus === "flinch"`, añade
  `{ chance: 10, volatileStatus: "flinch" }`. En el motor: tras calcular los secundarios del movimiento y
  antes de tirarlos, si el usuario tiene `stench` y es dañino y ningún secundario es flinch, añadir un
  flinch 10%. Consume un `Random(100)` adicional por golpe (sonda `stench_tackle`: raw 9 flinch, 10 no).

#### A.7 Peso (`onModifyWeight`)

- **Heavy Metal** (L2): peso ×2; prioridad 1. **Light Metal** (L2): `trunc(peso / 2)`; sin prioridad
  explícita (0). El evento `ModifyWeight` corre sobre `weighthg` (hectogramos) y el resultado se clampa a
  mínimo 1 (`getWeight` = `Math.max(1, weighthg)`).
- Afecta a `Low Kick`/`Grass Knot` (peso del objetivo) y `Heavy Slam`/`Heat Crash` (ratio pesos).
  En el motor, `SpeciesWeightHg` hoy ignora habilidades y objetos: cambiar por `EffectiveWeightHg(data, p)`
  con Heavy Metal (`×2`), Light Metal (`/2` truncado) (y futuros objetos como Peso Pluma/Baya Lichi no
  modelados). Dorados: Low Kick de Mew a Charizard 19 → 23 con Heavy Metal (BP 80→100); a Gyarados 28 →
  23 con Light Metal (BP 100→80). Nota: Heavy Metal + Light Metal no coexisten; `Autotomize` (no
  modelado) reduce peso.

#### A.8 Casos especiales del Lote A

- **Long Reach** (`longreach`, L2): `onModifyMove`: `delete move.flags["contact"]` para los movimientos del
  portador. En el motor: calcular `bool contact = mv.contact && att.abilityId != "longreach"` y usarlo en
  Tough Claws, Fluffy, Rocky Helmet, Casco Dentado, contacto físico y habilidades de contacto del
  defensor. No cambia el daño de por sí.
- **Stakeout** (`stakeout`, L2): ×2 Atk/SpA (prioridad 5) si `!defender.activeTurns`. Comportamiento real
  medido en Showdown 0.11.11 (sorprende): `activeTurns` de los iniciales es **1** en el turno 1 (no 0), y
  los reemplazos tras debilitamiento tampoco se doblan; solo se dobla si el objetivo **entró por cambio
  voluntario en el mismo turno** (T1 cambio voluntario de p2 → Tackle 69 en vez de 34; T2 sin cambio →
  34). Es equivalente a `defender.newlySwitched` del motor (que ya es true solo para cambios voluntarios
  del turno y false para iniciales/reemplazos): usar `newlySwitched` y validar con sonda.
- **Orichalcum Pulse** (`orichalcumpulse`, L2): `onStart` llama `field.setWeather("sunnyday")` con
  `source=pokemon` (el clima dura 5, u 8 si el portador lleva Roca Calor; si ya hay sol no reinicia ni
  falla, simplemente muestra activación). Si el clima efectivo es sol (o sol extremo, L3), Atk ×5461/4096
  (prioridad 5). No es 4/3: usar 5461.
- **Heatproof** (L1): además del `onSourceModifyAtk/SpA` ×0.5, `onDamage` con `effect.id === "brn"` divide
  el daño de quemadura entre 2 (`return damage / 2`, se trunca después). En el motor: en el residual de
  quemadura, si `p.abilityId == "heatproof"`, `dmg /= 2` (redondeo: Showdown devuelve `damage / 2` y luego
  `Pokemon.damage` trunca; con `floor(maxhp/16)/2` truncado; comprobar mínimo 1: si dmg=1 → 0? En
  `spreadDamage`, `target.damage(d, ...)`: si `d = 0.5` → `d<1 && d>0` → 1; si `d = 0` → 0 y no hay daño.
  Para maxhp 235: floor(235/16)=14 → /2=7; para maxhp con floor=1 → 0.5→1).
- **Defeatist** (L1): condición `hp <= maxhp / 2` con división real de JS (p. ej. 235/2=117.5; `hp <= 117.5`
  equivale a `hp <= 117` en enteros; el motor con `p.hp <= p.stats[StatHp] / 2` en C++ entero daría 117:
  mismo resultado para hp entero). Ojo: Showdown usa `maxhp / 2` sin truncar en la comparación; para
  maxHP impar 235: hp 117 cumple (117<=117.5), hp 118 no; C++ `117` también `hp <= 117`. Coincide.
  Lo mismo para `maxhp/3` (Blaze/Torrent/Overgrow/Swarm): 235/3 = 78.33, `hp <= 78` en C++ coincide.

---

### 4.2 Lote B — Inmunidades, absorciones, estados, contacto y residuales

#### B.1 Inmunidades/absorciones `onTryHit` (antes de inmunidad de tipo y precisión)

El motor ya procesa `onTryHit` de habilidades del **defensor** en `ResolveAction` (bloque previo a la
inmunidad de tipo) solo si `OnTryHitTargetsFoe(mv.target)` (objetivos `normal`, `any`, `adjacentFoe`,
`allAdjacent`, `allAdjacentFoes`, `randomNormal`). Todas las `onTryHit` de esta lista exigen
`target !== source` (no autoobjetivo) salvo que se indique. Devolver `null` = inmune; **no se consume
tirada de precisión** (confirmado: Prankster/Dark y Armor Tail tampoco; ver sección 6).

| Habilidad | Condición exacta | Efecto al absorber | Notas |
|---|---|---|---|
| Flash Fire (`flashfire`, L2) | tipo Fuego | inmune; `move.accuracy = true`; añade volátil `flashfire` (si ya lo tenía, no lo duplica; mensaje de inmune si no se pudo añadir) | Mientras el volátil exista y la habilidad siga siendo flashfire: Fuego propio ×1.5 Atk/SpA (prioridad 5). Se limpia al cambiar (`onEnd`). **No cura**. L2: nuevo flag por Pokémon `flashFire` |
| Well-Baked Body (`wellbakedbody`, L1) | tipo Fuego | inmune; Def +2 (si falla el boost —p. ej. ya +6—, mensaje inmune) | El boost falla si ya está a +6 y no hay mensaje de inmune; `boost` devuelve 0. En Showdown: `if (!this.boost({def:2})) add("-immune")`; el mensaje es cosmético, la inmunidad ocurre siempre |
| Wind Rider (`windrider`, L2) | `move.flags.wind` | inmune; Atk +1 | La parte Tailwind (si empieza Tailwind en su lado, Atk +1; onStart si ya hay Tailwind) queda para L3. `Tailwind` no modelado |
| Soundproof (`soundproof`, L1) | `move.flags.sound` | inmune | Cargar `flags.sound`. Incluye movimientos de sonido de estado (p. ej. Parting Shot si existiera) y dañinos (Hyper Voice, Boomburst). No aplica a autoobjetivo (`target !== source`) |
| Bulletproof (`bulletproof`, L1) | `move.flags.bullet` | inmune | Cargar `flags.bullet`. Incluye balísticos de estado (p. ej. Spore? no, Spore es powder; Corner? etc.) |
| Overcoat (`overcoat`, L2) | `move.flags.powder` y `dex.getImmunity("powder", target)` | inmune a movimientos powder | Además `onImmunity`: `type === "sandstorm" || "hail" || "powder"` → false. En el motor: (1) inmunidad a daño residual de arena/granizo (hoy se decide en `ApplyEndOfTurn` por tipos/habilidades), (2) inmunidad a movimientos powder (Sleep Powder, Stun Spore, Spore, Rage Powder, Poison Powder…), (3) inmunidad a Effect Spore (el atacante con Overcoat no se ve afectado por Effect Spore; ver B.3), (4) `onTryHitPriority: 1` (corre antes que otras `onTryHit` de prioridad 0/1 a igual velocidad) |
| Good as Gold (`goodasgold`, L2) | `move.category === "Status"` y `target !== source` | inmune | Bloquea cualquier movimiento de Estado que apunte a un Pokémon rival y tenga como objetivo al portador. NO bloquea: movimientos de estado a `foeSide`/`allySide`/campo (Stealth Rock, Spikes, pantallas, Tailwind, clima), ni movimientos propios (`self`), ni dañinos con efectos de estado. En el motor, va en el mismo bloque `onTryHit` (antes de tipo/precisión) |
| Sturdy (`sturdy`, L2) | (a) `move.ohko`; (b) `onDamage` a PS lleno | (a) inmune a OHKO; (b) si `hp === maxhp` y el daño de un movimiento es `>= hp`, sobrevive con 1 PS (no se consume) | (a) Los movimientos OHKO (`fissure`, `guillotine`, `horndrill`, `sheercold`) hoy no se modelan (fallan `nobp`); implementar (b) ya: en el cálculo del golpe, si defensor `sturdy` y `hp == maxHp` y `dmg >= hp` → `dmg = hp - 1` (solo movimientos; no confusión ni daño fijo? Showdown: `effect.effectType === "Move"` y `onDamagePriority:-30`; también daño fijo de movimientos entra en el evento Damage, así que sí). Sturdy corre antes que Banda Focus (`-40` vs `-30`): si Sturdy salva, la Banda Focus no se consume |
| Damp (`damp`, L2) | `onAnyDamage` con `effect.name === "Aftermath"` | anula el daño de Aftermath mientras Damp esté activo | Sus otros hooks (`onAnyTryMove` bloquea Explosion/Self-Destruct/Mind Blown/Misty Explosion) no tienen efecto hoy porque el motor no modela auto-KO de esos movimientos. Barato de añadir junto con Aftermath (basta consultar si algún activo vivo tiene `damp`) |
| Telepathy (`telepathy`, X) | `target.isAlly(source)` y no Estado | inmune | Solo dobles |
| (Modeladas) Water Absorb, Volt Absorb, Dry Skin, Earth Eater, Sap Sipper, Lightning Rod, Storm Drain, Motor Drive, Levitate, Wonder Guard | ya implementadas | — | Ojo: Levitate en Showdown se aplica en `runImmunity` (paso de inmunidad de tipo), no en `onTryHit`; el motor lo hace así |

Orden dentro de `onTryHit`: Showdown ordena left-to-right (`order` no usado por estas habilidades, luego
por índice/prioridad; Overcoat tiene prioridad 1, Magic Bounce 1, Sap Sipper 1, resto 0) y velocidad entre
prioridades iguales. En individuales solo hay una habilidad del defensor, así que el orden relativo solo
importa con la inmunidad de tipo del motor (posterior) y con `move.accuracy = true` de Flash Fire
(irrelevante porque la inmunidad corta el golpe igualmente).

Inmunidad natural a polvo (Gen ≥6, `hitStepTryImmunity`, DESPUÉS de `onTryHit` y ANTES de precisión):
`if (gen >= 6 && move.flags.powder && target !== pokemon && !dex.getImmunity("powder", target))` → inmune.
`dex.getImmunity("powder", target)` es falso para tipos Planta y para portadores de Overcoat (por
`onImmunity`), y en Showdown el mensaje es `-immune` sin RNG. El motor no tiene hoy ningún chequeo de
`powder`: añadirlo junto a la inmunidad de tipo (antes de precisión) para que Sleep Powder/Stun Spore/Spore
no afecten a Planta/Overcoat sin consumir tirada. ¡Ojo! Los movimientos powder de estado ignoran la
inmunidad de tipo por defecto (`ignoreImmunity`), así que este chequeo no puede colgarse del 0 de tipo.

#### B.2 Inmunidades y curas de estado

`ApplyStatus` del motor ya comprueba inmunidades de tipo (Fuego→brn, Eléctrico→par, Veneno/Acero→psn/tox,
Hielo→frz, sol→frz) y las habilidades modeladas (Immunity, Limber, Water Veil, Magma Armor, Insomnia,
Vital Spirit). Añadir:

| Habilidad | Estados bloqueados | Notas exactas |
|---|---|---|
| Sweet Veil (`sweetveil`, L1) | `slp` (y `yawn`) | En singles solo a sí mismo (en Showdown `onAllySetStatus`/`onAllyTryAddVolatile` cubren portador y aliados). No cura si ya dormido salvo `onUpdate` inexistente: en Showdown Sweet Veil NO tiene onUpdate, así que si ya estuviera dormido no lo cura (no alcanzable en singles sin Trace/Skill Swap). Bloquea Spore/Hypnosis/Sleep Powder/yawn |
| Pastel Veil (`pastelveil`, L1) | `psn`, `tox` | `onStart` cura su propio veneno/toxico al entrar (y aliados); `onAnySwitchIn` lo recura al entrar cualquier Pokémon (en singles: si el portador o el rival entran con veneno, el portador de Pastel Veil lo cura? Ojo: `onAnySwitchIn` llama a `onStart.call(this, effectState.target)` → recorre `alliesAndSelf()` del portador y cura a los aliados del portador que tengan psn/tox; en singles `alliesAndSelf` solo el portador, así que al entrar cualquier Pokémon el portador se cura si está envenenado). `onSetStatus` bloquea psn/tox |
| Purifying Salt (`purifyingsalt`, L1) | todos los estados primarios (y yawn) | `onSetStatus` devuelve false para cualquier status si venía de un movimiento/ability (`effect?.status` para el mensaje). No bloquea confusión (no es status; no tiene `onTryAddVolatile` para confusion, solo yawn). `onUpdate` no existe → no cura estados preexistentes. Además Fantasma recibido ×0.5 (ver A.2) |
| Thermal Exchange (`thermalexchange`, L1) | `brn` | `onSetStatus` brn → false. `onUpdate` cura brn si lo tuviera. `onDamagingHit`: si `move.type === "Fire"` → Atk +1 (aunque el golpe sea de un movimiento Fuego; si el portador cae, `boost` no aplica porque target sin PS) |
| Water Bubble (`waterbubble`, L1) | `brn` | `onUpdate` cura brn; `onSetStatus` brn → false. Además Agua ×2 y Fuego recibido ×0.5 |
| Leaf Guard (`leafguard`, L2) | todos los estados (y yawn) con sol efectivo | `onSetStatus`: si `effectiveWeather()` es `sunnyday` (o `desolateland` L3) → false (inmune). `onTryAddVolatile`: yawn con sol → null. No cura estados preexistentes. Con Cloud Nine/Air Lock activo no hay sol efectivo → no protege |
| Flower Veil (`flowerveil`, L2) | estados y bajadas de etapas, solo si el objetivo es tipo Planta | `onAllySetStatus`: si target es Planta, `source && target !== source`, `effect && effect.id !== "yawn"` → devuelve null (bloquea). `onAllyTryBoost`: borra deltas negativos si target es Planta (y source != target). `onAllyTryAddVolatile`: yawn si target Planta. En singles el portador debe ser tipo Planta para autoprotegerse. Ojo: bloquea también estados de habilidad (Synchronize) |
| Comatose (`comatose`, L3) | todos los estados | `onSetStatus` false para todo; además "se considera dormido" para Sleep Talk/Hex? Se deja en L3 |
| Corrosion (`corrosion`, L2) | — (penetra inmunidad) | En `trySetStatus`, la inmunidad de tipo al estado se salta si el **source** tiene `corrosion` y el estado es `psn`/`tox`: `if (!ignoreImmunities && status.id && !(source?.hasAbility("corrosion") && ["tox","psn"].includes(status.id))) runStatusImmunity(...)`. Es decir, un Pokémon con Corrosion puede envenenar/envenenar gravemente a Veneno y Acero con sus movimientos (Toxic, Toxic Thread, movimientos con secundario psn/tox, etc.). NO salta inmunidades de habilidad (Immunity, Pastel Veil, Purifying Salt, Good as Gold…) ni la inmunidad de tipo de movimientos de estado (que ya se ignora). El motor necesita pasar `sourceSide` a `ApplyStatus` (hoy no lo recibe) y saltarse `has("poison")||has("steel")` cuando corresponda |
| Synchronize (`synchronize`, L2) | — (refleja) | `onAfterSetStatus(status, target, source, effect)`: si `!source || source === target` return; si `effect.id === "toxicspikes"` return; si status es `slp` o `frz` return; luego `source.trySetStatus(status, target, {status: id, id: "synchronize"})`. En singles: si el rival le causa brn/par/psn/tox (por movimiento o por habilidad de contacto como Flame Body/Static/Poison Point, o por Synchronize de otro…), el rival recibe el mismo estado (source = el infractor). No refleja slp/frz ni Toxic Spikes ni daño/confusión. Si el rival es inmune al estado, `trySetStatus` falla sin más. Orden: se dispara tras aplicar el estado; con Baya Ziuela en el portador, Synchronize (prioridad 0) corre antes de que la Baya Ziuela (onAfterSetStatusPriority -1) cure — el motor aplica hoy la Baya Ziuela de forma inmediata dentro de `ApplyStatus`, así que habrá que reordenar (reflejar antes de curar con Lum) |

Actualización del motor: `ApplyStatus` hoy hace `status = st; ... emit StatusApplied; if (lumberry) curar`.
Para L2 conviene añadir un parámetro `sourceSide` (o `const BattlePokemon* source`) y, tras aplicar el
estado: disparar efectos `AfterSetStatus` (Synchronize en el portador si el estado vino de otro; el
`sourceSide` cambia según el caso: movimiento del rival → source = atacante; Flame Body/Static/Poison
Point/Effect Spore → source = portador de la habilidad de contacto) y después la Baya Ziuela. Corrosion
también usa `sourceSide`. `ApplyStatus` se llama desde: secundarios (`runSecondaries`), movimiento de
estado (`Toxic`, etc.), `ApplyEntryHazards` (Toxic Spikes; source ninguno → no Synchronize), `ApplyVolatile`
no. Todas esas llamadas hay que clasificarlas.

#### B.3 Contacto y reacciones al recibir daño (`DamagingHit` y `SourceDamagingHit`)

Showdown dispara `DamagingHit(damage, target=defensor, source=atacante, move)` **por cada golpe que hizo
daño > 0** (también si el objetivo queda a 0 PS, y también si el atacante queda a 0 por este evento), después
de secundarios y antes de `Update` (Bayas). `onSourceDamagingHit` (Poison Touch/Toxic Chain) se ejecuta en
el mismo evento con el atacante como effect holder. Orden left-to-right ya descrito:

1. `order:1` — **Rough Skin / Iron Barbs**: si `move.flags.contact` → `this.damage(source.baseMaxhp / 8,
   source, target)` (floor, min 1 si >0; daño indirecto de habilidad → **Magic Guard lo bloquea**; Damp no;
   el daño ocurre aunque el portador quede/esté debilitado). `order:1` **Aftermath**: si `!target.hp`
   (cayó con este golpe) y contacto → `this.damage(source.baseMaxhp / 4, source, target)`. `order:1`
   **Innards Out**: si `!target.hp` → el atacante pierde el daño del golpe
   (`if (!target.hp) { if (!move.smartTarget) damage += Number(move.totalDamage);
   this.damage(target.getUndynamaxedHP(damage), source, target); }`). En singles, medido en Showdown
   0.11.11: Snorlax L10 (55 PS) con Innards Out recibe un Tackle crítico que le quita los 55 PS → el
   atacante Mew pierde exactamente 55 PS (175→120). Implementar como “el atacante pierde el daño real
   infligido en el golpe que debilitó al portador” (el `damage` del evento ya viene capeado a los PS que
   le quedaban; validar multi-golpe con sonda si se quiere exactitud). Todas estas habilidades tienen
   `order:1`; si el atacante muere por
   Rough Skin, ¿sigue Aftermath? Los handlers del evento se ejecutan sobre la lista `damagedTargets`; la
   prioridad es el orden de la lista, no se corta por muerte del source (seguirán llamando a `this.damage`
   del source, que devuelve 0 si ya está a 0 PS). En la práctica: con Rough Skin + Rocky Helmet en el mismo
   defensor (no puede tener las dos habilidades + objeto sí), Rough Skin (order 1) pega antes que Rocky
   Helmet (order 2), comprobado: Mew 175 → 154 (−21=⌊175/8⌋) → 125 (−29=⌊175/6⌋).
2. `order:2` — **Rocky Helmet** (ítem del defensor, ya modelado): contacto → atacante pierde `⌊maxPS/6⌋`
   (min 1), Magic Guard lo bloquea. Debe ejecutarse **después** de order 1, no antes (el motor hoy lo hace
   junto al secundario; moverlo a este orden).
3. Sin `order` (en orden de índice/velocidad si empatan; en singles primero el handler del defensor, luego
   los del atacante `onSourceDamagingHit`; el orden exacto entre una habilidad del defensor y Poison
   Touch del atacante en singles es por índice del handler en el array de targets: el target da
   `index=0`; Poison Touch es handler del source y se recoge también; conviene **verificar con sonda** dos
   RNG simultáneos, p. ej. Static + Poison Touch; en general ambos son `random(10)`):
   - **Static / Flame Body / Poison Point**: si contacto → `randomChance(3, 10)` (= `Random(10) < 3`);
     si sí, `source.trySetStatus("par"/"brn"/"psn", target)` (source = portador de la habilidad). Si el
     atacante es inmune (Eléctrico, Fuego, Veneno/Acero, o habilidad), la tirada YA se consumió y el
     `trySetStatus` falla sin más. El estado puede activar Synchronize del atacante.
   - **Effect Spore**: si contacto **y** `source.runStatusImmunity("powder")` (el atacante no es inmune a
     polvo: no es tipo Planta ni tiene Overcoat; tampoco Safety Goggles, no modelado): `r = random(100)`;
     `r < 11` → dormir (`trySetStatus("slp")`, que a su vez consume `random(2,5)`); `r < 21` → parálisis;
     `r < 30` → veneno; `r >= 30` → nada. Si el atacante es inmune a polvo, **no se consume RNG**. Ojo:
     el orden es sueño (0–10), parálisis (11–20), veneno (21–29), no el orden de la descripción antigua.
   - **Cute Charm** (L3): contacto + `randomChance(3,10)` → `source.addVolatile("attract")`.
   - **Gooey / Tangling Hair**: si contacto → `boost({spe:-1}, source, target, null, true)` (anuncio
     silencioso). Se aplica aunque el portador quede debilitado (comprobado: Mew Tackle KO a Snorlax L1
     Gooey → Mew spe −1). `boost` falla si el atacante está debilitado o a −6. Si el atacante tiene
     Defiant/Competitive, ¿el descenso de Vel por Gooey los activa? Sí: `boost` se llama con source =
     portador (rival) → `AfterEachBoost` de Defiant/Competitive se dispara (Atk/SpA +2).
   - **Cotton Down**: al recibir daño de CUALQUIER movimiento (no requiere contacto) → Vel −1 a todos los
     demás activos (en singles, al atacante; si el atacante es el único, −1). Se dispara aunque el
     portador caiga. Mismo aviso sobre Defiant.
   - **Weak Armor**: si `move.category === "Physical"` → `boost({def:-1, spe:+2}, target=self)`. Si el
     portador cae con el golpe, `boost` no hace nada (target sin PS) — comprobado análogo con Stamina.
   - **Stamina**: cualquier daño de movimiento (no requiere contacto; también daño fijo de movimiento) →
     Def +1 si sigue vivo (`boost` no aplica a fainted) — sonda: L50 Stamina recibe Tackle 22 → Def +1;
     L1 Stamina debilitado → sin boost.
   - **Justified**: `move.type === "Dark"` → Atk +1 si sigue vivo.
   - **Rattled**: `move.type` en `["Dark","Bug","Ghost"]` → Vel +1. Además `onAfterBoost`: si
     `effect?.name === "Intimidate" && boost.atk` → Vel +1 (aunque el Atk ya estuviera a −6; el
     objeto `boost` que llega a `AfterBoost` conserva `atk` mientras no lo borre TryBoost).
   - **Steam Engine**: `move.type` Fuego o Agua → Vel +6 (tope +6).
   - **Water Compaction**: `move.type === "Water"` → Def +2.
   - **Thermal Exchange**: `move.type === "Fire"` → Atk +1 (además de la inmunidad a quemadura en B.2).
   - **Toxic Debris**: `move.category === "Physical"` (no requiere contacto) y `(!toxicSpikes ||
     toxicSpikes.layers < 2)` → añade Toxic Spikes al lado **del rival** (`source.side` en singles; si
     source es aliado, al lado contrario; en singles siempre rival). Añade una capa por golpe (1.ª y 2.ª);
     con 2 capas no hace nada ni consume RNG. No se dispara si el daño del movimiento es 0 (p. ej. tipo
     inmune); sí si el portador cae. `addSideCondition` no falla por haber 1 capa: la 2.ª capa sube a 2.
   - **Sand Spit**: al recibir daño de movimiento → `field.setWeather("sandstorm")` con source = portador.
     Si no había arena, la pone con duración 5 (u 8 si el portador lleva Roca Lisa: `durationCallback`
     mira el source). Si ya hay arena, `setWeather` devuelve false y NO renueva duración (sí anuncia
     activación? no, `setWeather` sale antes). La arena recién puesta actúa en el residual de ESE mismo
     turno (sonda: ambos reciben daño de arena al final del turno).
   - **Seed Sower** (L3): activa Grassy Terrain (terreno no modelado).
   - **Electromorphosis / Wind Power** (L3): añaden volátil Charge (Wind Power solo si `move.flags.wind`;
     también si empieza Tailwind).
   - **Mummy / Lingering Aroma** (L2): si contacto (`checkMoveMakesContact(move, source, target, !source.isAlly(target))`),
     y la habilidad del atacante no tiene `flags.cantsuppress` y no es ya mummy/lingeringaroma →
     `source.setAbility("mummy"|"lingeringaroma", target)`. En el motor: cambiar `att.abilityId` tras el
     golpe (y limpiar estados asociados a la habilidad anterior si los hubiera: p. ej. si el atacante era
     `flashfire` con flag, `unburden`, `slowstart`…; `setAbility` en Showdown dispara `End` de la vieja y
     `Start` de la nueva, con mensajes). `cantsuppress` en Showdown lo tienen: As One, Disguise, Gulp
     Missile, Ice Face, Multitype, Neutralizing Gas, Power Construct, RKS System, Schooling, Shields Down,
     Stance Change, Tera Shift, Zen Mode, Comatose, etc. (ver flags en datos; lista exacta de la columna
     `flags` de `abilities.js`). En L2 se puede usar una lista fija de los modelados (Wonderguard no es
     cantsuppress; Multiscale/Filter etc. sí son reemplazables).
   - **Wandering Spirit** (L2): si contacto → `skillSwap(source, target)` (intercambia habilidades entre
     ambos; Showdown `skillSwap` falla si alguna es `cantsuppress` o si son iguales / el target es
     `noability`; en el motor, chequear flags y hacer swap de `abilityId`; los estados ligados a habilidad
     se limpian/resetean como en Mummy; `skillSwap` comprueba `failskillswap` flags).
   - **Cursed Body** (L3): si el atacante no tiene disable, move no es Max, no `futuremove`, no Struggle →
     `randomChance(3,10)` → añade Disable (no modelado).
   - **Perish Body** (L3): contacto y sin perishsong → añade perishsong a ambos (no modelado).
   - **Poison Touch / Toxic Chain** (`onSourceDamagingHit`, L2): habilidad **del atacante**. Si el objetivo
     tiene `shielddust` o `covertcloak` (ítem no modelado) → return (sin RNG). Poison Touch: solo si
     `checkMoveMakesContact(move, target, source)` (contacto) → `randomChance(3,10)` → `target.trySetStatus("psn", source)`.
     Toxic Chain: cualquier movimiento dañino (no requiere contacto) → `randomChance(3,10)` →
     `target.trySetStatus("tox", source)`. La tirada se consume aunque el objetivo sea inmune al veneno
     (salvo Shield Dust/Covert Cloak). Interacción con Sheer Force: el movimiento de Sheer Force no tiene
     secundarios pero Poison Touch/Toxic Chain no son secundarios del movimiento (son DamagingHit) → sí
     actúan (comprobar en sonda si se quiere; Showdown no los elimina).
4. **Cruce a ≤1/2 PS (Berserk / Anger Shell)** (`onAfterMoveSecondary`, no `DamagingHit`):
   - Berserk (`berserk`, L2): `onDamage` marca `checkedBerserk = !(effect.effectType === "Move" && !effect.multihit && !(effect.hasSheerForce && source.hasAbility("sheerforce")))`; `onTryEatItem`
     (bayas curativas) devuelve `checkedBerserk` (si no está marcado, impide comer la baya para no perder
     el disparo); `onAfterMoveSecondary(target, source, move)`: `checkedBerserk = true`; si `!source ||
     source === target || !target.hp || !move.totalDamage` return; usa `damage = move.multihit &&
     !move.smartTarget ? move.totalDamage : lastAttackedBy.damage`; si `target.hp <= target.maxhp/2 &&
     target.hp + damage > target.maxhp/2` → SpA +1. En L2 se puede implementar sin el sistema de
     `checkedBerserk`/bayas si se acepta la diferencia con Baya Zidra (documentar); lo fiel es: guardar
     daño total del movimiento y PS antes/después, disparar tras el movimiento (no en multi-golpe por
     golpe sino tras el último usando el total) si cruzó el umbral, y no disparar si el golpe lo debilitó.
     No se dispara con daño residual/confusión/retroceso.
   - Anger Shell (`angershell`, L2): igual, pero el boost es `{atk:+1, spa:+1, spe:+1, def:-1, spd:-1}`.
5. **Anger Point** (`angerpoint`, L2): `onHit(target, source, move)`: si `!target.hp` return; si el
   movimiento fue crítico (`moveHitData.crit`) → Atk +12 (tope +6). Ocurre en el evento `Hit` (después de
   `AfterMoveSecondary`? Showdown llama `Hit` al final de `spreadMoveHit`? Verificar; lo relevante: solo si
   el portador sigue vivo y el golpe fue crítico; el crítico puede estar bloqueado por Battle Armor antes).
6. **Shield Dust** (`shielddust`, L2): `onModifySecondaries(secondaries)`: devuelve
   `secondaries.filter(e => !!e.self)`. Se aplica **antes** de tirar `Random(100)` por secundario, así que
   los secundarios ajenos (status, volatileStatus, boosts al objetivo) NO consumen RNG; los que tienen
   `self` se conservan (y se tiran). El motor debe aplicar este filtro en `runSecondaries` antes del
   `Random(100)`: si el defensor tiene `shielddust`, ignorar entradas sin `selfBoosts` (y sin `self`);
   conservar las que tengan `selfBoosts` (en el modelo de datos del motor el secundario propio es
   `selfBoosts`; el `self` de Showdown es boosts al usuario; puede haber `self.status`? no en L1/L2).
7. **Synchronize** ya cubierto en B.2.

**Notas de implementación para `DamagingHit` en el motor**
- Añadir un método `RunDamagingHit(side, foeSide, mv, totalActual, ...)` llamado por golpe (dentro del
  bucle de `multi-hit`, después de `runSecondaries` y antes de `TrySitrus`), y también en daño fijo
  (`fixedDamage`), donde ya hay código para Rocky Helmet.
- El orden exacto dentro del método: (1) habilidades `order:1` del defensor (roughskin/ironbarbs/aftermath/
  innardsout; en ese orden por id no importa, solo una habilidad por Pokémon), (2) Rocky Helmet del
  defensor, (3) resto de habilidades del defensor (status de contacto, boosts, mummy/swap, toxicdebris,
  sandspit...), (4) habilidades `onSourceDamagingHit` del atacante (poisontouch/toxicchain). Si en el
  futuro hay ambos bandos con habilidades de contacto relevantes simultáneas, el orden por índice de
  Showdown puede requerir sonda; en singles el defensor es target (index 0) y el atacante es source.
- Comprobar si el atacante sigue vivo antes de aplicar efectos que lo dañan/estado (las habilidades del
  defensor se ejecutan aunque el atacante haya muerto por Rough Skin; `damage` sobre un Pokémon a 0 PS
  devuelve 0; `trySetStatus` sobre fainted falla).
- `Aftermath`, `Innards Out`, `Gooey`, `Tangling Hair`, `Cotton Down`, `Toxic Debris`, `Sand Spit`,
  `Static`, etc. se disparan aunque el golpe decida el combate (`winner >= 0`): no aplicar la regla del
  motor "si el combate se decidió no aplicar efectos" a estas habilidades (sondas `aftermath_ko`,
  `gooey_ko`). En el motor actual `CheckWinner` se llama tras el golpe; habrá que ejecutar DamagingHit
  antes o permitir efectos con `winner >= 0`. El orden de Showdown en la sonda Aftermath: daño al
  objetivo (0), Aftermath daña al atacante, luego `faint` y `win`.
- `Boost` sobre el atacante (Gooey) debe disparar Defiant/Competitive (sección D.1) porque el source es
  el rival; `Stamina/Justified/Weak Armor` sobre el defensor no si quedó a 0 PS.
- `Innards Out`: en Showdown el daño es `damage + Number(move.totalDamage)` cuando no es smartTarget
  (código 0.11.11):
  ```
  onDamagingHit(damage, target, source, move) {
    if (!target.hp) {
      if (!move.smartTarget) damage += Number(move.totalDamage);
      this.damage(target.getUndynamaxedHP(damage), source, target);
    }
  }
  ```
  En singles `move.smartTarget` es falso; `damage` es el daño del último golpe y `move.totalDamage` la
  suma de todos los golpes del movimiento; ¡el atacante pierde `daño_último_golpe + totalDamage`! (sí,
  parece sumar dos veces el último golpe; es el comportamiento de Showdown 0.11.11). Verificar con sonda
  propia (`innardsout_ko`) antes de fijar el dorado; probablemente `totalDamage` incluye el último golpe
  y `damage` es el parámetro del golpe actual, dando 2× el último golpe en un solo golpe. En L2 se puede
  implementar como `daño del golpe actual + totalActual` y validar con sonda.

#### B.4 Residuales, sueño, cambio y otros (Lote B/D)

- **Speed Boost** (`speedboost`, L1): `onResidualOrder 28`, `onResidualSubOrder 2`: si `activeTurns` → Vel
  +1. En el motor: al final del turno (después de los ticks de estado 9/10, antes de TrySitrus final) Vel
  +1. No hay tirada. (No aplica si está debilitado.)
- **Moody** (`moody`, L2): residual 28/2: `stats` = stats (atk, def, spa, spd, spe; sin accuracy/evasion)
  con boost < +6 → `randomStat = sample(stats)` (consume `Random(n)`); `boost[randomStat] = +2`. Luego
  `stats` = stats con boost > −6 y stat != randomStat → `sample(stats)` (consume `Random(n2)`); `boost[stat] = -1`.
  Aplicar ambos boosts juntos (`boost(boost, pokemon, pokemon)`) → no dispara Defiant/Competitive (source
  = self). Si no hay candidatos para el +2, no se hace nada (no hay tirada para el +2); si no hay
  candidatos para el −1, solo +2. El orden de `stats` en el array es el de `pokemon.boosts`:
  atk, def, spa, spd, spe (sin precision/evasion). El motor necesitará `rng.Random(n)` con el orden exacto
  de stats para paridad.
- **Bad Dreams** (`baddreams`, L2): residual 28/2: si el portador sigue vivo, cada rival con `slp` (o
  `comatose`) pierde `baseMaxhp / 8` (daño indirecto de habilidad; Magic Guard lo bloquea? En Showdown
  `this.damage(target.baseMaxhp/8, target, pokemon, this.effect)` → efecto Ability → Magic Guard `onDamage`
  bloquea todo lo que no sea Move → sí, Magic Guard lo bloquea). En individuales, si el rival duerme.
  Se ejecuta con el portador vivo; si el rival está a 0 no.
- **Shed Skin / Hydration / Healer**: ya modelados (orden 5/3). Healer es solo dobles (X).
- **Poison Heal** (`poisonheal`, L2): `onDamagePriority 1`: si `effect.id` es `psn` o `tox` → `heal(baseMaxhp/8)`
  y devuelve false (no daño). El contador de tóxico (`stage`) sigue subiendo en el residual de `tox`
  (el hook `onResidual` de tox hace `stage++` antes de llamar a `damage`). En el motor: en el bucle de
  residuales, para psn/tox, si `p.abilityId == "poisonheal"` → curar `maxHP/8` (floor, mínimo 1 si >0; la
  cura falla si está a PS lleno) en lugar de restar daño; mantener el incremento de `statusCounter` de
  tóxico (el contador llega a 15 y se queda). La quemadura no la toca. Sonda: Snorlax 213 con tox y
  Poison Heal → residual cura 29 → 235 (redondeo a PS máximo), sin línea de daño.
- **Early Bird** (`earlybird`, L1): no tiene hook propio; en `slp.onBeforeMove` (prioridad 10):
  `if (pokemon.hasAbility("earlybird")) statusState.time--; statusState.time--; if (time <= 0) cureStatus()
  y el Pokémon actúa`. En el motor: en `ResolveAction` cuando duerme, restar 2 a `statusCounter` (en vez
  de 1); si queda ≤0, curar y actuar (el orden actual: `counter--; if (counter > 0) fail`; con Early Bird:
  `counter -= 2; if (counter > 0) fail; else curar y seguir`). Sonda: Spore con duración 2 → sin Early
  Bird T2 `cant slp`; con Early Bird T2 se cura (`-curestatus`) y ejecuta el movimiento.
- **Regenerator** (`regenerator`, L1): `onSwitchOut`: `pokemon.heal(pokemon.baseMaxhp / 3)` (floor; si
  está debilitado no; se aplica antes de limpiar estado/objetos; el motor ya tiene el punto de salida en
  `SwitchIn` donde ejecuta Natural Cure). Cura = `maxHP/3` truncado (235→78; 175→58; mínimo 1 si >0).
  Se aplica en cambios voluntarios, forzados (no modelados) y también en el cambio por debilitamiento
  no (fainted no se cura).
- **Truant** (`truant`, L2): `onBeforeMovePriority 9`.
  - `onStart`: `removeVolatile("truant")`; si `pokemon.activeTurns && (moveThisTurnResult !== undefined ||
    !queue.willMove(pokemon))` → `addVolatile("truant")`. En la práctica: al entrar, si ya ha tenido
    turnos activos y no se retiró antes de mover, puede quedarse con el volátil.
  - `onBeforeMove`: si `removeVolatile("truant")` → `cant` y devuelve false; si no, `addVolatile("truant")`
    y sigue.
  - En el motor: un booleano `truantSkip` por Pokémon que alterna en cada intento de movimiento: si
    `truantSkip` es true → emitir `Failed "truant"` (o `cant`), poner `truantSkip = false` y consumir el
    turno; si es false → poner `truantSkip = true` y continuar. Se resetea al cambiar. Debe ir **después**
    de sueño/congelación (prioridad 10) y **antes** de flinch (8) y confusión/parálisis (la prioridad de
    `onBeforeMove` de sueño es 10, Truant 9, flinch 8, confusión 3, parálisis 1; el motor ya sigue ese
    orden). Ojo: el turno en que Truant bloquea cuenta como movimiento fallido para Stomping Tantrum del
    turno siguiente? En Showdown `add("cant", ...)` y `onBeforeMove` false → `moveThisTurnResult` queda
    false (probar sonda si se usa con Stomping Tantrum). No aplica a movimientos de estado? Sí, Truant
    afecta a todos los movimientos.
- **Slow Start** (`slowstart`, L2): `onStart`: contador `= 5`; `onResidual` (orden 28/2): si
  `pokemon.activeTurns && counter` → `counter--`; al llegar a 0 se muestra `-end` y se borra (deja de
  aplicar). Mientras `counter` exista: `onModifyAtk` ×0.5 (`2048`, prioridad 5) y `onModifySpe` ×0.5.
  `onEnd`: mensaje. Comprobado: el contador baja en cada residual desde el turno de entrada (T1..T5);
  T1-T5 Tackle 11 (mitad de 22) y al residual de T5 termina; T6 Tackle 22. Se resetea al cambiar (al volver
  a entrar empieza de nuevo en 5). Implementación: `int slowStartTurns` en `BattlePokemon`, set 5 en
  entrada (`ApplyEntryAbility`/`SwitchIn`), decrementar en residual 28/2 si >0 (sin condición de
  activeTurns porque el residual del turno de entrada ya cuenta: en Showdown `activeTurns` ya es 1 en el
  residual del turno de entrada; el T1 visto es turno de entrada y T5 termina → 5 residuales), y
  `atkMod`/`speMod` ×0.5 si >0. Cuidado con la condición exacta de `activeTurns`: medido T1 (entrada)
  Tackle 11 → sí aplica ya en T1 y decrementa T1..T5.
- **Speed Boost vs Slow Start**: ambos residual 28/2; si coinciden, orden por velocidad (`speedSort` en
  residual). No coexisten de forma natural.
- **Inner Focus** (`innerfocus`, parcial → L1 al añadir): además de Intimidate, `onTryAddVolatile`: si
  `status.id === "flinch"` → null (inmune a flinch). En el motor: en `runSecondaries`, antes de poner
  `def.flinch = true` (o al aplicar `volatileStatus == "flinch"`), si `def.abilityId == "innerfocus"` no
  aplicar y **no consumir?** Ojo: en Showdown el flinch es un secundario; la tirada `random(100)` del
  secundario se consume antes de llamar a `addVolatile`; `TryAddVolatile` del defensor se ejecuta después
  (con la tirada ya consumida) → Inner Focus NO evita la tirada, solo el flinch. (Sonda Fake Out: el
  daño de Fake Out se aplica y Snorlax Inner Focus actúa; la tirada de flinch de Fake Out es 100%.)
- **Unaware** está en D.1 (boosts).
- **Poison Puppeteer** (`poisonpuppeteer`, L2): `onAnyAfterSetStatus(status, target, source, effect)`: si
  `source.baseSpecies.name !== "Pecharunt"` → return (specie base; en datos `pecharunt` sin forme);
  si `source !== abilityHolder || target === source || effect.effectType !== "Move"` → return; si
  `status.id` en `["psn","tox"]` → `target.addVolatile("confusion")`. En el motor: al aplicar psn/tox con
  `sourceSide` cuyo Pokémon es `pecharunt` y la habilidad es `poisonpuppeteer`, y el efecto es un
  movimiento (no Toxic Spikes), aplicar confusión al objetivo (con `ApplyVolatileConfusion`; ojo: Own Tempo
  lo bloquea; Baya Ziuela puede curar la confusión inmediatamente tras ser añadida — en Showdown la
  confusión se añade después de la Baya Ziuela del estado? `onAfterSetStatus` de Lum tiene prioridad -1,
  Poison Puppeteer `onAnyAfterSetStatus` sin prioridad (0) → corre antes que Lum; por tanto Lum cura el
  estado y luego la confusión se añade y no se cura? Verificar orden: Lum onAfterSetStatus priority -1 se
  ejecuta después de Poison Puppeteer (0)). Queda como detalle de borde.
- **Moxie / Chilling Neigh / Grim Neigh / Beast Boost / Soul-Heart / Battle Bond** (L2/L3):
  - `onSourceAfterFaint(length, target, source, effect)` (se ejecuta en `AfterFaint`, tras debilitar):
    si `effect && effect.effectType === "Move"` → boost al `source` (el Pokémon que usó el movimiento):
    Moxie/Chilling Neigh `{atk: +length}`; Grim Neigh `{spa: +length}`; Beast Boost `{bestStat: +length}`
    con `source.getBestStat(true, true)` = stat más alta **sin boosts y sin mods** (stats crudas;
    empate: atk > def > spa > spd > spe, porque `>` estricto en ese orden) y `boost(...)` con source
    default (self) → no dispara Defiant. `length` = número de debilitados (1 en singles).
  - En Showdown `faintMessages` hace `checkWin()` **antes** de `AfterFaint`: si el debilitamiento termina
    el combate (último rival), NO se ejecuta `AfterFaint` (no boost). En la práctica el combate acaba,
    salvo que el motor exponga boosts tras `Winner`.
  - `Soul-Heart` (`soulheart`): `onAnyFaint` (prioridad 1): `boost({spa: +1}, holder)` cada vez que
    CUALQUIER Pokémon se debilita (por movimiento, residual, retroceso, confusión...) mientras el portador
    esté activo y vivo. No requiere que el debilitamiento sea por movimiento. Si el portador se debilita a
    la vez, `boost` no aplica (sin PS).
  - `Battle Bond` (L3): Greninja-Bond con `!bondTriggered`, `source.species.id === "greninjabond"`,
    `source.hp`, no transformado, y queden rivales vivos → `{atk:+1, spa:+1, spe:+1}` y `bondTriggered = true`
    (una vez por batalla). Efecto extra con `watershuriken` en Greninja-Ash (L3 formas).
- **Liquid Ooze** (`liquidooze`, L2): `onSourceTryHeal(damage, target, source, effect)`: si `effect.id` en
  `["drain","leechseed","strengthsap"]` → `this.damage(damage)` (al target del evento = el que se curaría)
  y devuelve 0 (cancela la cura). En el motor: en el bloque de drenaje (`drainNum > 0`), calcular `heal` y,
  si el defensor tiene `liquidooze`, en vez de curar al atacante restarle `heal` PS (con `Emit Damage` y
  posible debilitamiento/CheckWinner/Baya Zidra? En Showdown el daño de Liquid Ooze es `this.damage(damage)`
  → evento Damage normal con effect Ability; prueba: Mew Giga Drain 27 → Mew pierde 14 (= round(27/2)) y
  Snorlax sigue 208; Magic Guard en el atacante bloquearía este daño? `onDamage` de Magic Guard: effect
  Ability → return false → sí, Magic Guard anula el daño de Liquid Ooze; en el motor, el bloqueo de Magic
  Guard ya se usa para retroceso; comprobar). El drenaje de movimientos con `drain` en Showdown usa
  `round(totalDamage * num/den)` (el motor ya usa `RoundRatio`). El daño de Liquid Ooze no debe disparar
  `TrySitrus`? En Showdown `this.damage` no dispara Update; el Update posterior del movimiento sí podría
  comer Baya Zidra. En el motor, tras el bloque de drenaje/retroceso se llama TrySitrus: mantener el mismo
  flujo.
- **Damp + Aftermath**: ver B.1. Damp anula el daño de Aftermath (`onAnyDamage` con effect.name Aftermath).
  En el motor: al aplicar Aftermath, si el bando atacante... no, Damp puede estar en **cualquier activo**
  (el atacante, el defensor u otro); en singles: si el atacante o el defensor (u otro activo, no hay más)
  tiene `damp`, Aftermath hace 0. Se comprueba `onAnyDamage`, es decir, mientras Damp esté activo en
  cualquier activo vivo.

### 4.3 Lote C — Prioridad, críticos, precisión y RNG

#### C.1 Prioridad de turno

Showdown compone la prioridad de cada acción así (`battle-queue.js` + `battle.js`):
1. `priority = move.priority` (dato).
2. `priority = runEvent("ModifyPriority", pokemon, target, move, priority)` → lo modifican:
   - **Prankster**: si `move.category === "Status"` → `move.pranksterBoosted = true; return priority + 1`.
   - **Gale Wings**: si `move.type === "Flying" && pokemon.hp === pokemon.maxhp` → `priority + 1`.
     (También movimientos de estado de tipo Volador a PS lleno, p. ej. Tailwind; el `hp == maxhp` exacto.)
   - **Triage**: si `move.flags["heal"]` → `priority + 3`. Incluye movimientos de curación y de drenaje
     (Giga Drain, Drain Punch, Horn Leech, Bitter Blade, Parabolic Charge, Oblivion Wing…) y Recover/Soft-
     Boiled/Roost/Synthesis/Moonlight/Morning Sun (cargar `flags.heal` en `MoveData`).
   - (L3: Mycelium Might no cambia prioridad, cambia `fractionalPriority`.)
   El resultado se guarda en `action.move.priority` (Gen >5), que es lo que ven Armor Tail/Dazzling/Queenly
   Majesty.
3. `fractionalPriority = runEvent("FractionalPriority", pokemon, null, move, 0)` — se evalúa UNA vez por
   acción de movimiento al construir la cola del turno (`resolveAction` en `battle-queue.js`), **antes de
   ejecutar cualquier movimiento**:
   - **Quick Draw**: si `move.category !== "Status" && randomChance(3, 10)` → mensaje `-activate` y
     devuelve `0.1`; si no, `undefined` (queda 0). Consume `Random(10)` una vez por turno por portador que
     elige movimiento (también si luego queda totalmente paralizado, dormido, etc.; el orden de consumo
     entre ambos bandos es el de construcción de la cola: el motor debe fijar un orden determinista y
     verificarlo con sonda).
   - **Stall**: `onFractionalPriority = -0.1` (propiedad constante, sin RNG).
   - (L3 **Mycelium Might**: `-0.1` si `move.category === "Status"`.)
4. `action.priority = priority + fractionalPriority`; se ordena por `action.priority` descendente, luego
   velocidad (`getActionSpeed`, truncada) descendente, y desempate aleatorio (`shuffle`, `random(0,2)` en
   Showdown; el motor usa `Random(2)==1`).
5. **Armor Tail / Dazzling / Queenly Majesty** (`onFoeTryMove`): con el movimiento rival ya en ejecución
   (después de descontar PP: comprobado que Quick Attack bloqueado gasta 1 PP), si el movimiento rival
   tiene `move.priority > 0.1` (prioridad modificada por Prankster/Gale Wings/Triage; **no** incluye
   fractionalPriority) y no es `foeSide` (ni `all` salvo Perish Song/Flower Shield/Rototiller), y el
   portador es el objetivo o aliado del objetivo/`all` → `cant` y movimiento cancelado. En individuales:
   bloquea ataques y estados con prioridad efectiva > 0 dirigidos al portador (Quick Attack, Extreme
   Speed, Fake Out, Aqua Jet, Bullet Punch, Prankster-Thunder Wave, Triage-Giga Drain, Gale Wings-Aerial
   Ace…). No bloquea prioridad 0 ni Quick Draw (+0.1 fraccional) ni movimientos a `foeSide`/campo (Stealth
   Rock, pantallas, clima) ni autoobjetivo (Swords Dance, Recover). No consume RNG del movimiento
   bloqueado (la sonda `armortail_quickattack` no tiene ninguna llamada `100/24/16` de Mew; el
   `Random(10)` de Quick Draw sí se habría consumido antes si el atacante tuviera Quick Draw).
6. **Prankster vs Siniestro**: en `hitStepTryImmunity` (tras `TryHit`, antes de precisión):
   `if (gen >= 7 && move.pranksterBoosted && pokemon.hasAbility("prankster") && !target.isAlly(pokemon)
   && !dex.getImmunity("prankster", target))` → inmune (Dark es inmune a movimientos de estado
   "pranksterBoosted"). No consume tirada de precisión ni de daño. Solo aplica a movimientos de Estado
   dirigidos a un Pokémon rival con tipo Siniestro; no a movimientos a `foeSide` (trampas/pantallas) ni
   autoobjetivo. Sonda `prankster_dark`: cero llamadas RNG para Thunder Wave contra Umbreon.
   (Magic Bounce, L3, pone `pranksterBoosted = false` al reflejar.)
7. **No Guard**: ver C.3.

Orden de `onBeforeMove` (por si se añaden más): sueño/congelación prioridad 10 → Truant 9 → flinch 8 →
confusión 3 → parálisis 1 (el motor ya lo sigue; Truant va entre frz/slp y flinch).

#### C.2 Críticos

- `critRatio = runEvent("ModifyCritRatio", source, target, move, move.critRatio || 0)`.
  - **Super Luck**: `critRatio + 1`.
  - **Merciless**: si `target.status` en `["psn","tox"]` → devuelve **5** (se clampa luego a 4; solo aplica
    contra objetivo ya envenenado, antes del golpe; un movimiento que envenena en el mismo golpe no cuenta
    para ese golpe). Si no está psn/tox devuelve `undefined` (no modifica).
  - `clampIntRange(critRatio, 0, 4)`; tabla Gen 7+ `critMult = [0, 24, 8, 2, 1]`.
- Si `move.willCrit === undefined` y `critRatio > 0`: `crit = randomChance(1, critMult[critRatio])`
  (`Random(24) < 1` para ratio 1, `Random(8) < 1` para 2, `Random(2) < 1` para 3, `Random(1) < 1` para 4 —
  con ratio 4 la llamada `random(1)` se consume igual). Si `willCrit` está definido, no se consume roll.
- **Battle Armor / Shell Armor** (`onCriticalHit: false`): si `crit` era true se ejecuta `CriticalHit` y se
  anula (`crit = false`), pero **la tirada ya se consumió**. Sondas: Tackle contra Battle Armor con
  `random(24) = 0` → llamada `24:0` presente y daño 201 (no crítico) frente a 183 (crítico) sin la
  habilidad. Super Luck: Tackle llama `random(8)` (0 crítico → 183; 1 no crítico → 201). Merciless:
  Tackle contra objetivo tox llama `random(1)` (0) y critica (221→169 directo en la sonda).
- Crítico Gen 9: `baseDamage = trunc(baseDamage * 1.5)` justo después de `WeatherModifyDamage` y antes del
  randomizer. El motor ya lo hace con `ModifyDamage(dmg, 6144)` (mismo truncado al 1.5).
- Sniper suma ×1.5 en `ModifyDamage` (no en el crítico base): 52 → 78 en la sonda (Tackle crítico de
  Snorlax).
- Crítico ignora boosts negativos ofensivos y positivos defensivos (Gen 6+); el README lo lista como fuera
  de M1j ("crítico que ignora boosts") — es un hueco previo que afecta a pruebas con boosts + crítico.

#### C.3 Precisión

Pipeline exacto Gen 9 (`hitStepAccuracy`, `hitStepMoveHitLoop` para `multiaccuracy`):

1. `accuracy = move.accuracy` (si es `true`, no hay tirada; en el motor `hasAccuracy == false`).
2. `accuracy = runEvent("ModifyAccuracy", target, pokemon, move, accuracy)` (para golpes normales; en
   `multiaccuracy` posteriores al primero esto ocurre DESPUÉS de las etapas, ver 6).
   Handlers y prioridades:
   - **Wonder Skin** (defensor, `onModifyAccuracyPriority: 10`): si `move.category === "Status"` y
     `typeof accuracy === "number"` → **devuelve 50** (sustituye el relayVar; al final del evento se le
     aplica el modificador acumulado de los `chainModify`, redondeando con `modify`).
   - **Sand Veil** (modelada) y **Snow Cloak** (modelada) (defensor, prioridad 0): `chainModify([3277,4096])`
     si clima correspondiente.
   - **Tangled Feet** (defensor, prioridad -1): si el defensor está confuso → `chainModify(0.5)` (×2048).
   - **Hustle** (atacante, `onSourceModifyAccuracyPriority: -1`): si `move.category === "Physical"` y
     precisión numérica → `chainModify([3277,4096])` (0.8).
   - **Compound Eyes** (atacante, `onSourceModifyAccuracyPriority: -1`): si precisión numérica →
     `chainModify([5325,4096])` (1.3).
   - **Victory Star** (cualquiera, `onAnyModifyAccuracyPriority: -1`): si `source.isAlly(holder)` (en
     singles: el propio atacante tiene Victory Star) y precisión numérica → `chainModify([4506,4096])`
     (~1.1001). No aplica a movimientos de un rival (aunque el portador esté en el campo).
   - Al final del evento: si el relayVar es entero, `accuracy = modify(accuracy, event.modifier)`. Si
     `accuracy` es `true`, sigue siendo `true` (no hay tirada). Con Wonder Skin + otros: `modify(50,
     producto_de_factores)`.
3. Etapas (si `accuracy !== true`): `boost = clamp(att.boosts.accuracy, -6, 6) - clamp(def.boosts.evasion,
   -6, 6)` (salvo `ignoreEvasion`); clamp a −6..+6; si >0 `accuracy = trunc(accuracy * (3+boost)/3)`; si <0
   `accuracy = trunc(accuracy * 3 / (3 - boost))`. (El motor ya tiene `AccuracyAfterStages`.)
4. `if (move.alwaysHit || (move.id === "toxic" && gen>=8 && user.hasType("Poison")) || (move.target ===
   "self" && move.category === "Status")) accuracy = true; else accuracy = runEvent("Accuracy", target,
   pokemon, move, accuracy)`. **No Guard** (`onAnyAccuracy`, `onAnyInvulnerabilityPriority: 1`): si el
   portador es el target o el source del movimiento → devuelve `true` (sin tirada `random(100)`), también
   para movimientos de estado dirigidos a él o usados por él.
5. Si `accuracy !== true && !randomChance(accuracy, 100)` → `Miss` (`Random(100) >= accuracy`). Con
   `accuracy >= 100` numérica la llamada `Random(100)` **se consume igual** (el motor ya lo hace).
   `alwaysHit`/toxic de Veneno/self-status/No Guard se saltan esa llamada.
6. `multiaccuracy` (Population Bomb, Triple Kick, Triple Axel), golpes h>1: `accuracy = move.accuracy`
   numérica; se aplican las etapas con la tabla multiplicativa SIN truncar (`boostTable = [1, 4/3, 5/3, 2,
   7/3, 8/3, 3]`: `acc *= boostTable[a]` / divide por evasión; puede quedar 67.5); luego `ModifyAccuracy`
   (Wonder Skin puede poner 50; los `chainModify` solo se aplican si el valor es entero — el motor ya hace
   esa comprobación para Sand Veil/Snow Cloak); luego `Accuracy` (No Guard true) y `randomChance(accuracy,
   100)`; si falla se corta el movimiento. El primer golpe usa el flujo normal de los pasos 1–5.
7. `Prankster` vs Siniestro y `powder` natural ocurren en `hitStepTryImmunity` (paso previo a precisión):
   si son inmunes, no se llega a la tirada.
8. Números verificados (sondas): Compound Eyes Hypnosis 60 → 78 (raw 77 acierta, 78 falla); Victory Star
   Hypnosis 60 → 66 (65 acierta, 66 falla); Hustle Body Slam 100 → 80 (79 acierta, 80 falla); Wonder Skin
   Thunder Wave 90 → 50 (49 acierta, 50 falla); Tangled Feet confuso Hypnosis 60 → 30 (29 acierta, 30
   falla); Sand Veil/Snow Cloak (modeladas) 100 → 80.
9. `move.ignoreEvasion` (Sacred Sword, Chip Away, Darkest Lariat, NiHiLight; y por habilidad **Keen Eye /
   Illuminate / Mind's Eye** en `onModifyMove`) ignora las etapas de evasión del defensor en el paso 3.
   `ignoreAccuracy` no lo usan habilidades L1/L2.
10. `Keen Eye` / `Illuminate` / `Mind's Eye` (`onTryBoost`): bloquean bajadas de **precisión** propias
    cuando el source no es el propio Pokémon (igual que Big Pecks con Def). Además `onModifyMove`:
    `move.ignoreEvasion = true`. **Mind's Eye** añade `move.ignoreImmunity` para Fighting y Normal (como
    Scrappy: sus movimientos Normal/Lucha ignoran la inmunidad de tipo Fantasma; en el motor se implementa
    en `IgnoresTypeImmunity`/cálculo de efectividad: si atacante tiene `scrappy` o `mindseye` y el tipo del
    movimiento es `normal` o `fighting`, ignorar el 0 de Fantasma). En Showdown 0.11.11 **Mind's Eye no
    bloquea Intimidate** (no tiene `onTryBoost` de atk): no añadirlo a la lista de inmunes a Intimidate.
    Scrappy sí es inmune a Intimidate (ya parcial en el motor) y además da `ignoreImmunity` Normal/Lucha.
11. Interacción de **Unaware** con etapas de precisión/evasión: ver D.1.

#### C.4 Resumen de consumo RNG (L1/L2)

| Llamada Showdown | Motor | Quién la consume (ejemplos L1/L2) |
|---|---|---|
| `random(100)` (accuracy) | `Random(100)` | Tirada de precisión de cada movimiento con precisión numérica (incluye 100%), salvo `alwaysHit`, Toxic de Veneno, self-status, No Guard, inmunidades previas (tipo, `onTryHit`, Prankster-Dark, powder) |
| `random(24/8/2/1)` (crit) | `Random(24/8/2/1)` | Tirada de crítico si `critRatio > 0` y `willCrit` indefinido; Batalla Armor/Shell Armor NO la evitan; Super Luck ratio +1 (8); Merciless ratio 4→1 (`Random(1)`); crítico bloqueado se consume igual |
| `random(16)` (damage) | `Random(16)` | Randomizer 85–100% de cada golpe con daño |
| `random(100)` (secundario) | `Random(100)` | Un secundario por entrada de `secondaries` y golpe (aunque el objetivo caiga); Shield Dust filtra antes (no consume); Sheer Force borra antes (no consume); Stench añade una entrada flinch 10% si no había flinch (consume); Serene Grace dobla `chance` |
| `random(10)` (`randomChance(3,10)`) | `Random(10)` | Static, Flame Body, Poison Point, Poison Touch, Toxic Chain, Cursed Body, Cute Charm, Quick Draw; se consume una vez por golpe/contacto aunque el estado falle después (salvo bloqueo previo: Shield Dust/Covert Cloak en Poison Touch/Toxic Chain; polvo en Effect Spore; no-contacto) |
| `random(100)` (Effect Spore) | `Random(100)` | Effect Spore: <11 slp (+ `random(2,5)`), <21 par, <30 psn; se salta si el atacante es inmune a powder (Grass/Overcoat) |
| `random(100)` (Shed Skin) | `Random(100)` | Shed Skin (ya modelada): <33 cura |
| `random(2,5)` | `Random(2,5)` | Duración de sueño al aplicar `slp` (incluye Effect Spore, Spore, Hypnosis…) |
| `random(2,6)` | `Random(2,6)` | Duración de confusión |
| `random(4)` | `Random(4)` | Parálisis total (25%) antes de mover |
| `random(20)` | `Random(20)` | Nº de golpes [2,5] (salvo Skill Link → máximo sin tirada) |
| `random(2)` / `(0,2)` | `Random(2)` | Desempates de velocidad; Showdown además usa `shuffle` en `speedSort` (llamadas `random(0,2)` en cada ordenación con ≥2 handlers), que el motor no replica |
| `sample(stats)` | `Random(n)` | Moody: `Random(n)` sobre stats candidatas; primera para +2 (n = stats con boost<6), segunda para −1 (n = stats con boost>−6 y distintas de la elegida) |
| `random(1)` | `Random(1)` | Crítico garantizado (ratio 4: Merciless) — siempre devuelve 0 |

### 4.4 Lote D — Velocidad, boosts, entrada, clima suprimido, objetos y varios

#### D.1 Pipeline de cambios de etapas (`boost`)

`battle.boost(boost, target, source, effect, isSecondary=false, isSelf=false)` exacto:
1. Si `!target.hp` → 0 (no hace nada); si `!target.isActive` → false.
2. `boost = runEvent("ChangeBoost", target, source, effect, {...boost})`:
   - **Contrary**: invierte cada delta (`boost[i] *= -1`; ignora `effect.id === "zpower"`).
   - **Simple**: dobla cada delta (`boost[i] *= 2`; ignora `zpower`).
   - Orden entre ambos por velocidad si coexistieran (no natural).
3. `boost = target.getCappedBoost(boost)`: recorta cada delta para que no pase de ±6 (si estás en +5 y
   sumas +2, el delta efectivo es +1; en −6 y bajas −1, delta 0).
4. `boost = runEvent("TryBoost", target, source, effect, {...boost})` (bloqueadores/reflectores):
   - **Big Pecks**: si `source && target === source` return; si `boost.def < 0` borra `boost.def` (y si
     `!effect.secondaries && effect.id !== "octolock"` muestra `-fail`).
   - **Hyper Cutter**: igual con `boost.atk`.
   - **Clear Body / White Smoke / Full Metal Body**: si `source && target === source` return; borra todo
     delta negativo (`boost[i] < 0`), con `-fail` salvo secundarios/octolock. (Full Metal Body no tiene
     flag `breakable`: Mold Breaker no lo anula; Clear Body/White Smoke sí son `breakable`.)
   - **Keen Eye / Illuminate / Mind's Eye**: borran `boost.accuracy < 0` si el source no es el propio target.
   - **Guard Dog** (`onTryBoostPriority: 2`): si `effect.name === "Intimidate" && boost.atk` → borra
     `boost.atk` y hace `boost({atk: +1}, target, target, null, false, true)` (self-boost que no vuelve a
     disparar Defiant/Competitive).
   - **Mirror Armor**: (L2) en `onTryBoost`, si hay deltas negativos y el source no es el target y no es
     efecto secundario → redirige esos deltas al **source** rival (en la práctica: aplica el mismo
     `boost` negativo al atacante con `effect` propio; `-ability Mirror Armor`). Necesita el `sourceSide`
     en `ApplyBoosts` (el motor ya lo pasa como `sourceSide`; `-1` si no hay).
   - **Flower Veil** (L2): si target es Planta, source != target → borra deltas negativos (ver B.2).
   - **Own Tempo / Inner Focus / Oblivious / Scrappy** (ya en el motor para Intimidate): borran
     `boost.atk` si `effect.name === "Intimidate" && boost.atk`. En Showdown son `onTryBoost` con esa
     condición exacta (no bloquean otras bajadas de Atk).
   - Otras (L3): Disguise/Ice Face, etc.
5. Por cada stat del objeto `boost` (en orden de inserción del objeto JS, en la práctica el orden de las
   claves del movimiento/habilidad; en el motor `std::map` ordena alfabéticamente: atk, def, evasion,
   accuracy…? Cuidado: el orden de iteración importa para el RNG/eventos si hay varias stats):
   - `boostBy = target.boostBy({stat: delta})`: aplica `delta` con clamp a ±6 y devuelve el cambio real
     (puede ser 0 si ya estaba en el tope o si el delta era 0).
   - Si `boostBy !== 0`: marca éxito y ejecuta `runEvent("AfterEachBoost", target, source, effect,
     {stat: boostBy})` — con **una sola stat** en el objeto. Aquí:
     - **Defiant**: si `source && !target.isAlly(source)` y `boost[stat] < 0` → `boost({atk: +2}, target,
       target, null, false, true)` (self; con tope +6; **no** vuelve a disparar Defiant porque el source es
       el propio target). Se dispara una vez por **cada stat** que efectivamente baje (si un movimiento
       baja 2 stats, +4 Atk en total; si el stat ya estaba en −6, `boostBy` es 0 y NO se dispara —
       comprobado con Growl a −6: `-unboost atk 0` y sin Defiant).
     - **Competitive**: igual, pero `boost({spa: +2}, target, target, ...)`.
     - Condiciones: `source` debe existir y no ser aliado del target (`!source || target.isAlly(source)`
       → no). En individuales: bajadas de un movimiento/habilidad del rival (Growl, Intimidate, Sticky Web
       — Showdown pasa como source al rival activo en Sticky Web: `this.boost({spe:-1}, pokemon,
       pokemon.side.foe.active[0], move)` → dispara Defiant/Competitive) sí; bajadas propias (Close Combat,
       Overheat, Scale Shot, autolimitaciones) tienen source == target → no; bajadas por efecto sin source
       (`source` null) → no. Guard Dog/Intimidate: en Guard Dog borra el atk vía TryBoost, no hay
       AfterEachBoost. Si el rival tiene Contrary, el delta llega ya invertido (+1) → no es <0 → no
       dispara Defiant.
   - Si `boostBy === 0`: no hay AfterEachBoost; se emite mensaje de fallo si procede (`-unboost stat 0`).
6. `runEvent("AfterBoost", target, source, effect, boost)` (boost original tras TryBoost): **Rattled**:
   si `effect?.name === "Intimidate" && boost.atk` → `boost({spe: +1}, target, target)`. (Se dispara
   aunque el Atk estuviera ya a −6, porque `boost.atk` sigue en el objeto; no se dispara si el `atk` fue
   borrado por Own Tempo/Inner Focus/Oblivious/Scrappy/Guard Dog/Clear Body/etc.; sí con Defiant/Competitive
   que no borran atk: un Pokémon con Rattled no tiene Defiant, no coexisten salvo Skill Swap.)
7. Efectos de `isSecondary` solo afectan a mensajes; el resultado (`success`) y los eventos son los mismos.
8. Sticky Web: en `ApplyEntryHazards` del motor ya se llama `ApplyBoosts(side, {spe:-1}, "stickyweb",
   1-side)` → con el nuevo pipeline dispara Defiant/Competitive (sourceSide = rival) y es bloqueado por
   Clear Body/White Smoke/Full Metal Body/Contrary (Contrary convierte la bajada en subida +1 y **no**
   dispara Defiant).

`ApplyBoosts` del motor necesita firma/estructura para: `sourceSide` (para Defiant/Competitive/Mirror
Armor; `-1` = sin fuente), `effectId` ("intimidate" para Rattled/Guard Dog/Own Tempo etc.; puede ser un
string tipo "move:growl", "ability:intimidate", "stickyweb", "" si es self/entry), y aplicar
ChangeBoost→cap→TryBoost→por stat AfterEachBoost→AfterBoost. Ojo con el orden de claves (el motor usa
`std::map<std::string,int>` con orden alfabético: accuracy, atk, def, evasion, spa, spd, spe…); en
Showdown el objeto `boosts` de los movimientos se construye en el orden del dato JSON del movimiento. Para
Defiant con movimientos que bajan 2 stats (p. ej. Tickle: atk y def; Screech: def −2 es un solo stat) el
número de triggers no depende del orden (mismo stat dos veces dispara dos veces: `boost({atk:-2})` es un
solo delta −2 → un solo AfterEachBoost → Defiant +2, no +4). Documentar y probar.

Habilidades de boosts:
- **Unaware** (`unaware`, L2): `onAnyModifyBoost(boosts, pokemon)` (evento `ModifyBoost` al consultar
  etapas de un Pokémon):
  - Si el **atacante** es Unaware (unawareUser === activePokemon) y el otro es el objetivo
    (`pokemon === activeTarget`): pone a 0 `def`, `spd`, `evasion` del objetivo (Unaware atacante ignora
    las subidas defensivas y la evasión del rival). Si el **defensor** es Unaware: pone a 0 `atk`, `def`,
    `spa`, `accuracy` del atacante (el defensor Unaware ignora las etapas ofensivas del atacante y su
    precisión).
  - En `CalcDamage`: si `defender.abilityId == "unaware"` → `A = stats[atk/spa]` sin etapas (stat cruda
    `p.stats[...]`); si `attacker.abilityId == "unaware"` → `D = defender.stats[def/spd]` sin etapas. En
    precisión: si defensor Unaware → ignorar `att.boosts.accuracy`; si atacante Unaware → ignorar
    `def.boosts.evasion` (solo esas etapas; el resto de la fórmula igual). Ojo: Unaware no ignora
    modificadores de stat de habilidad/objeto (Choice Band, Fur Coat…), solo etapas.
  - Probado: Mew +2 Atk Tackle vs Snorlax: 43 (sin Unaware) → 22 (con Unaware); Mew Tackle vs Snorlax +2
    Def: 11 (sin Unaware) → 22 (con Unaware en Mew).
- **Simple** (L2): Swords Dance (+2) → +4 (Tackle 64 vs 22); Growl (−1) → −2; junto a Contrary (no
  natural) primero se invierte y luego se dobla (ChangeBoost orden por velocidad).
- **Contrary** (L2): Swords Dance → Atk −2 (Tackle 11 vs 22); Intimidate → Atk +1; Growl → +1; Sticky Web
  → Vel +1. No afecta a `self` de movimientos? Sí: Close Combat con Contrary sube Def/SpD +1. En
  `ChangeBoost` se invierte cualquier delta, venga de donde venga (salvo zpower).
- **Defiant / Competitive**: ver pipeline (Encima de Growl −1: Defiant deja Atk +1 neto; Competitive deja
  Atk −1 y SpA +2; probado). Con Intimidate + Defiant: el TryBoost de Defiant no borra; se aplica Atk −1
  (AfterEachBoost) y Defiant +2 → neto +1 (mismo resultado que Guard Dog pero por otro camino).
- **Mirror Armor** (L2): Growl de Snorlax a Mew Mirror Armor → Mew queda intacta y Snorlax Atk −1 (probado).
  Implementación: en `ApplyBoosts`, si `target.abilityId == "mirrorarmor"` y `sourceSide >= 0` y
  `sourceSide != targetSide`: redirigir los deltas negativos (tras ChangeBoost/cap; en Showdown
  Mirror Armor está en `onTryBoost` y devuelve los boosts negativos al source; comprobar el código exacto
  de Mirror Armor en `abilities.js` al implementar) aplicando el mismo delta negativo al atacante (source)
  sin que Mirror Armor del atacante rebote a su vez.
- **Big Pecks / Hyper Cutter / Clear Body / White Smoke / Full Metal Body / Keen Eye / Illuminate / Mind's
  Eye**: ver pipeline y C.3. Probado: Clear Body bloquea Growl (`|-fail|Mew|unboost|...`) pero **no**
  bloquea el `self` de Close Combat (Def/SpD −1 aplicados); Hyper Cutter bloquea Growl; Big Pecks bloquea
  Tail Whip. `ApplyBoosts` debe distinguir `sourceSide == targetSide` (self) para no bloquear; hoy el
  motor llama `ApplyBoosts(side, mv.selfBoosts, mv.id, side)` y `ApplyBoosts(foe, ..., side)`; los
  movimientos de estado con `boosts` al rival usan sourceSide=user; los autoobjetivo (Swords Dance) usan
  targetSide=user, sourceSide=user (self) → no bloquear. Ojo con movimientos cuyo objetivo es el propio
  usuario pero `target` "allies" (Howl) — mismo tratamiento.
- **Guard Dog** (L2): además de Intimidate (TryBoost + self Atk +1; probado) y de inmunidad a DragOut
  (`onDragOut` devuelve null; sin movimientos de forzado hoy).
- **Opportunist** (L2): copia las subidas de etapas del rival. Código exacto: `onFoeAfterBoost` acumula en
  `effectState.boosts` solo los deltas >0 de cada boost del rival (ignora si `effect?.name === "Opportunist"`
  o `"Mirror Herb"`); luego aplica lo acumulado en `onAnySwitchIn` (prioridad -3), `onAnyAfterMega`,
  `onAnyAfterTerastallization`, `onAnyAfterMove` y `onResidual` (al final del residual, orden por
  defecto), y limpia en `onEnd`. En individuales, la práctica totalidad de subidas del rival ocurren en
  su movimiento (Swords Dance, Flame Charge, secundarios self, etc.) y se aplican al terminar ese
  movimiento (`onAnyAfterMove`, tras `useMove` del rival). Implementación simple: al final de
  `ResolveAction` del rival, si el otro activo tiene `opportunist`, aplicar las subidas positivas netas que
  el rival ganó durante ese movimiento (acumuladas en `ApplyBoosts` con sourceSide == rival y delta >0;
  incluidas las que vengan de habilidades propias del rival; Speed Boost ocurre en residual → se aplicaría
  en el residual siguiente; ver sonda si se quiere exactitud). Con `boost` del rival bloqueado (Clear Body)
  no hay subida que copiar; con Contrary las "subidas" del rival son las invertidas. Sonda: p2 Swords Dance
  → p1 Opportunist +2 Atk inmediatamente tras Swords Dance.
- **Weak Armor / Stamina / Justified / Rattled / Steam Engine / Water Compaction** ya en B.3.

#### D.2 Velocidad (`ModifySpe` / `EffectiveSpeed`)

Pipeline Gen 9: `stat = floor(storedSpe * boostTable[boostSpe])`; luego `runEvent("ModifySpe", pokemon,...)`
con handlers ordenados por prioridad (todos 0 salvo parálisis −101) y velocidad (irrelevante si solo hay un
modificador; con varios, el orden de encadenado puede cambiar ±1):
- **Choice Scarf** (ítem): ×1.5 (`6144`) [modelado].
- **Swift Swim / Chlorophyll / Sand Rush / Slush Rush** (modeladas): ×2 (`8192`) con clima.
- **Quick Feet** (`quickfeet`, L2): si `pokemon.status` (cualquier estado) → ×1.5 (`6144`).
- **Unburden** (`unburden`, L2): su volátil `unburden` tiene `onModifySpe`: si `!pokemon.item &&
  !pokemon.ignoringAbility()` → ×2 (`8192`). El volátil se añade en `onAfterUseItem` (al consumir un
  objeto: Sí Baya Zidra/Ziuela/Banda Focus/objetos de un solo uso) y en `onTakeItem`; se elimina en
  `onEnd` (al cambiar). En el motor: flag `unburdenActive` que se activa cuando el Pokémon con `unburden`
  consume su objeto (Sitrus, Lum, Focus Sash consumidos) y se limpia al cambiar. Si el objeto se pierde
  por otra vía (no modelado) también. El boost de Vel se aplica al calcular velocidad; el orden del turno
  en que come la baya ya estaba fijado con la velocidad anterior, así que se nota en el turno siguiente.
- **Slow Start** (L2): `onModifySpe` ×0.5 (`2048`) mientras `counter > 0`.
- **Surge Surfer** (L3): ×2 en Electric Terrain.
- **Parálisis** (`par.onModifySpePriority: -101`): `spe = finalModify(spe)` (aplica el modificador
  acumulado, redondeado con `modify`), y **si no tiene Quick Feet** → `spe = floor(spe * 50 / 100)`
  (×0.5 truncado); devuelve el número (ya no se aplica nada más). Con Quick Feet: se salta esa división
  (pero sigue el 25% de no atacar). El motor ya aplica `mod = ChainMod(Choice Scarf, weather×2)`,
  `v = ModifyDamage(v, mod)`, y luego `if par: v = v*50/100`. Añadir Quick Feet (`6144` si status) al
  `mod` y saltar la división si `abilityId == "quickfeet"`; añadir Unburden (`8192`), Slow Start (`2048`)
  al mismo `mod` (todos prioridad 0, mismo encadenado). Orden: los tres son `chainModify` en el mismo
  evento; el resultado es `ModifyDamage(v, chainMod(...))`; la parálisis se aplica después con `floor(v*
  50/100)`. Sonda `quickfeet_par`: Mew parado 120→60 (sin QF) vs 180 (con QF): sin QF Blastoise (98) actúa
  antes; con QF Mew actúa antes; Tackle de Mew a Blastoise 154→138 (16).
- `EffectiveSpeed` se usa también para orden de cambios, residuales (Shed Skin/Leftovers/status), desempates
  de habilidades de clima y para `Gyro Ball`/`Electro Ball` (el README ya lo indica). Unburden/Quick Feet/
  Slow Start deben reflejarse ahí automáticamente.

#### D.3 Entrada, una vez por batalla y varios (Lote D)

- **Download** (`download`, L2): `onStart`: `totaldef = sum def` y `totalspd = sum spd` de los rivales
  usando `getStat("def", false, true)` y `getStat("spd", false, true)` → **con etapas** (`unboosted=false`
  aplica boosts) pero **sin modificadores** (`unmodified=true` no aplica ModifyDef/SpD: Eviolite/Fur Coat/
  Choice Band no cuentan). Verificado con sonda directa: Snorlax +2 Def (Def 170 ≥ SpD 130) → SpA +1;
  sin boosts Snorlax (Def 65 < SpD 130) → Atk +1; Cloyster (Def alta) → SpA +1.
  `if (totaldef && totaldef >= totalspd) boost({spa:1}) else if (totalspd) boost({atk:1})`. En el motor:
  comparar `BoostedStat(data, defensor, StatDef)` vs `BoostedStat(data, defensor, StatSpd)` (el
  `BoostedStat` del motor aplica etapas y no mods de objeto/habilidad; para SpD no hay parálisis) → si
  Def ≥ SpD, `spa +1`; si no, `atk +1`. Se ejecuta en `ApplyEntryAbility` (también en reemplazos), tras
  las trampas; `ApplyBoosts(side, {stat:+1}, "", side)` self (no dispara Defiant). Si el rival tiene
  ambos stats 0 (imposible), nada.
- **Intrepid Sword** (`intrepidsword`, L1) y **Dauntless Shield** (`dauntlessshield`, L1): `onStart`: si
  `!pokemon.swordBoost` → `swordBoost = true; boost({atk: +1})`; / `shieldBoost` → `boost({def: +1})`.
  "Una vez por batalla" por Pokémon: el flag persiste a través de cambios (no se resetea al salir/entrar;
  en Showdown `swordBoost`/`shieldBoost` son propiedades del Pokémon, no volátiles). En el motor: bool
  `swordBoostUsed`/`shieldBoostUsed` en `BattlePokemon` que NO se limpia en `SwitchIn`; aplicar en
  `ApplyEntryAbility`. Segunda entrada no vuelve a subir (aunque las etapas se hayan reiniciado al salir).
- **Supersweet Syrup** (`supersweetsyrup`, L1): `onStart`: si `pokemon.syrupTriggered` return;
  `syrupTriggered = true`; a cada rival adyacente: si tiene sustituto → inmune (no aplica), si no
  `boost({evasion: -1}, target, pokemon, null, true)` (secundario silencioso). Una vez por batalla por
  Pokémon (flag persistente como los anteriores). En individuales: rival Evasión −1 la primera vez que
  entra; después nada. Es una bajada de etapa del rival causada por el portador (source = portador) → si
  el rival tiene Defiant/Competitive, `AfterEachBoost` se ejecuta igual (no comprueba isSecondary) →
  Defiant +2 Atk / Competitive +2 SpA.
- **Pressure** (`pressure`, L2): `onStart` solo mensaje; `onDeductPP(target, source)` (evento al deducir
  PP de un movimiento que apunta a `target`): si `target.isAlly(source)` return; return 1 → el movimiento
  pierde 1 PP extra (2 en total). En el motor: en `ResolveAction`, tras `att.pp[idx]--` (si el movimiento
  apunta al rival y el rival tiene `pressure` vivo), `att.pp[idx]--` extra (clamp a 0). Si el movimiento
  apunta a sí mismo (Swords Dance, Recover) o a `foeSide` (Stealth Rock), Pressure no aplica (target es el
  usuario o el lado, no el Pokémon con Pressure). Si el movimiento tiene como objetivo al rival con
  Pressure (ataques, Toxic, Growl, etc.) sí. Probado: Tackle PP 56→54. Se descuenta antes de bloqueos tipo
  Armor Tail (un movimiento bloqueado por Armor Tail no lleva Pressure en el objetivo a la vez en
  individuales, pero el orden es PP primero).
- **Air Lock / Cloud Nine** (`airlock`, `cloudnine`, L2): `suppressWeather: true` (propiedad de la
  habilidad) + `onSwitchIn` (anuncia), `onStart`: `ending=false; eachEvent("WeatherChange")`, `onEnd`:
  `ending=true; eachEvent("WeatherChange")`. Mientras algún activo vivo con la habilidad (no suprimida)
  esté en el campo, `field.suppressingWeather()` = true y `field.effectiveWeather()` devuelve `""`:
  - `isWeather(...)` / `effectiveWeather()` falsos para todo (habilidades de clima, daño de clima,
    precisión de Thunder/Blizzard, y el sol deja de impedir congelar si la inmunidad consulta el clima
    efectivo; verificar con sonda si se usa).
  - `WeatherModifyDamage` (sol/lluvia) no se aplica.
  - `onWeather` de habilidades (Dry Skin, Rain Dish, Ice Body, Solar Power) no se ejecuta: los handlers de
    efecto Weather están suprimidos y las habilidades consultan `effectiveWeather() === ""` → no hacen
    nada.
  - El clima **sigue existiendo** y su duración **sigue bajando** en el residual (`onFieldResidual` no se
    suprime), con mensaje upkeep; `eachEvent("Weather")` se llama pero no daña (`onWeather` de la condición
    suprimido). En el motor: `ApplyEndOfTurn` debe descontar `weatherTurns` y terminar el clima con
    normalidad, pero saltarse daño/curas de clima y `WeatherAbilityTick` si `SuppressingWeather()`. Al salir
    el supresor (cambio/retirada), el clima restante vuelve a aplicar de inmediato (misma duración que le
    quedaba).
  - No afecta a `Sand Spit`/`Orichalcum Pulse`/`Drizzle` para poner clima (el clima se pone igual).
  - En Showdown `onEnd` pone `ending=true` antes del `WeatherChange` para que la supresión no cuente
    durante la salida. En el motor, calcular `SuppressingWeather()` como “algún activo no debilitado con
    abilityId airlock/cloudnine”; al cambiar, el chequeo es dinámico.
  - Sonda `airlock_sand`: p2 Sand Stream; p1 Air Lock → T1 sin daño de arena (ambos 235); T2 p1 cambia a
    Mew sin la habilidad → arena sigue activa y hace daño (Mew 165, Snorlax 221).
- **Klutz** (`klutz`, L2): anula todos los efectos del objeto del portador (`ignoringItem()`), salvo Macho
  Brace (no modelado). En el motor: helper `bool ItemActive(const BattlePokemon& p) { return p.abilityId
  != "klutz"; }` y condicionar con él TODOS los usos de efectos `onX` de `itemId` en `CcBattle.cpp`:
  Leftovers, Life Orb (daño y retroceso), Choice Band/Specs/Scarf (stat, bloqueo de movimiento
  `choiceLockSlot`, velocidad), Assault Vest, Eviolite, Focus Sash, Expert Belt, Rocky Helmet (no hace
  daño), Sitrus/Lum (no se comen). En Showdown las consultas `hasItem("heavydutyboots")` (trampas) y
  `hasItem("heatrock")` etc. (duración de clima en `durationCallback`) NO pasan por handlers de ítem y no
  se suprimen por Klutz: en el motor, dejar Botas Ligeras y las rocas de clima fuera de `ItemActive()`
  (verificar con sonda si se quiere fidelidad total). Acrobatics sigue viendo `itemId` presente (no dobla).
  Sonda `klutz_choiceband`: Mew Choice Band Tackle 33 sin Klutz → 22 con Klutz; el bloqueo de movimiento
  de Choice también desaparece (el ítem no aplica `onModifyMove`).
- **Unnerve** (`unnerve`, L2): `onStart` (prioridad 1) mensaje; `onEnd` limpia; `onFoeTryEatItem`:
  devuelve `!unnerved` → los rivales no pueden comer bayas mientras Unnerve esté activo y no debilitado.
  En el motor: en `TrySitrus` (y en el consumo de Baya Ziuela en `ApplyStatus`/`ApplyVolatileConfusion`),
  si el Pokémon que quiere comer tiene como rival activo un `unnerve` vivo, no come (no se consume el
  objeto; para Lum: no se cura; para Sitrus: no cura). Si el Unnerve está debilitado no aplica. No afecta
  a Focus Sash (no es baya) ni a Restos. Sonda `unnerve_sitrus`: p1 Snorlax 103 PS con Sitrus vs p2
  Unnerve: no come (103); sin Unnerve come y sube a 161 (+58 = floor(235/4)).
- **Unburden**: ver D.2 (velocidad) y `unburden_sitrus` (Sitrus se consume a 103 → 161; activa flag; al
  cambiar se limpia; si obtiene objeto nuevo no modelado, se limpia).
- **Gluttony, Ripen, Cud Chew, Harvest, Cheek Pouch, Pickup**: X/L3 por depender de bayas/objetos no
  modelados. Con el set actual (Sitrus/Lum) Gluttony no cambia nada (Sitrus ya se come a ≤1/2); Ripen
  duplicaría la curación de Sitrus (1/2 PS) y los boosts de bayas de stats (no modeladas); se dejan fuera.
- **Truant, Slow Start, Regenerator, Liquid Ooze, Early Bird, Speed Boost, Inner Focus**: ver B.3/B.4.
- **Guard Dog DragOut / Suction Cups**: no hay movimientos de forzado (Roar/Whirlwind/Dragon Tail/Circle
  Throw) modelados; se documenta para cuando se añadan (Roar/Whirlwind fallan contra Suction Cups/Guard
  Dog; Dragon Tail/Circle Throw son `onDragOut` también).
- **Keen Eye/Illuminate**: ver C.3.
- **Scrappy**: `onModifyMove` (`onModifyMovePriority: -5`): `if (!move.ignoreImmunity) move.ignoreImmunity
  = {}; if (move.ignoreImmunity !== true) { move.ignoreImmunity["Fighting"] = true;
  move.ignoreImmunity["Normal"] = true; }` → en el motor: sus movimientos Normal/Lucha ignoran la
  inmunidad de tipo Fantasma (igual que `ignoreImmunityTypes` del movimiento para esos tipos). Verificar
  que también afecta a movimientos de estado? Los de estado ya ignoran inmunidad de tipo; no cambia nada.
  Además ya es inmune a Intimidate (modelado).

## 5. Datos: qué hay y qué falta

### 5.1 `abilities.json`
- Campos actuales: `id`, `num`, `nameEn`, `nameEs`, `rating`, `shortDescEn`, `isNonstandard` (7 entradas).
  Con `id` basta para **todo L1/L2**: ninguna habilidad L1/L2 necesita datos extra en `abilities.json`
  (los valores numéricos van en código como en M1g/M1i; si se prefiere, se pueden añadir al JSON, pero no
  es necesario).
- Para **L3** hará falta lo que Showdown guarda en `flags` de cada habilidad y que `build_data` no exporta:
  `breakable` (para Mold Breaker/Teravolt/Turboblaze/Mycelium Might: 81 habilidades lo tienen; p. ej.
  Filter/Solid Rock/Fluffy/Thick Fat/Water Absorb/Levitate/Wonder Guard sí; Prism Armor, Full Metal Body,
  RKS System, Multitype, Disguise, Ice Face, As One… no), `cantsuppress` (Neutralizing Gas/Gastro Acid:
  As One, Comatose, Disguise, Gulp Missile, Ice Face, Multitype, Neutralizing Gas, Power Construct, RKS
  System, Schooling, Shields Down, Stance Change, Tera Shift, Zen Mode; además `notransform`), `notrace`
  (Trace), `noreceiver` (Receiver/Power of Alchemy), `failskillswap`, `failroleplay`, `noentrain`,
  `notransform`. Se pueden hardcodear listas o exportar `flags` en `abilities.json` al tocar
  `build_data.mjs` (recomendado si se acomete L3).
- `innerfocus`/`oblivious`/`scrappy` ya están en datos como habilidades normales; no requieren nada.

### 5.2 `moves.json` y `MoveData`
- `moves.json` **ya trae** `flags` completos (contact 277, bullet 26, sound 33, punch 24, bite 10, pulse 7,
  slicing 26, wind 17, powder 8, heal 36, dance 12, reflectable 89, charge 17, defrost 12, …), pero
  `CcData.cpp` solo carga `defrost` y `contact` en `MoveData`. Para L1/L2 hay que añadir a `MoveData` y
  parsear en `CcData.cpp`: `bullet`, `sound`, `punch`, `bite`, `pulse`, `slicing`, `wind`, `powder`,
  `heal` (Triage); opcional L3: `dance`, `reflectable`, `charge`, `bypasssub`, `nonsky`.
  No hace falta regenerar el JSON para esto.
- Campos que **no están** en `moves.json` y sí usa Showdown 0.11.11 en L1/L2:
  - `hasCrashDamage` (Reckless para `highjumpkick`, `jumpkick`, `axekick`, `supercellslam`; los 4 existen
    en `moves.json` y sus `recoil` están vacíos). Opciones: exportarlo en `build_data.mjs` o comprobar esos
    4 ids en `CalcDamage`.
  - `hasSheerForceBoost` (`electroshot`, `orderup`): sin él, Sheer Force no bonifica esos 2 movimientos
    (no tienen `secondaries` en datos). Lista fija de 2 ids o exportar.
  - `ohko` (4 movimientos `fissure`, `guillotine`, `horndrill`, `sheercold`): el motor hoy los trata como
    `basePower 0` → fallan `nobp`; Sturdy (inmunidad OHKO) no se puede probar de verdad hasta modelar OHKO.
  - `forceSwitch` (Roar, Whirlwind, Dragon Tail, Circle Throw, etc.): solo para L3 (Suction Cups, Guard Dog
    DragOut, Emergency Exit/Wimp Out).
  - `hasAuraBreak`/`ruinedX`/`auraBooster`/`typeChangerBoosted`: son estado interno de Showdown, no datos.
- `secondaries`/`secondary`: `moves.json` trae ambos bloques (build_data duplica `secondary` en `secondaries`
  y deja el bloque de respaldo). Para **Serene Grace** hay que saber si un secundario tenía `chance`
  explícito o no: en `moves.json`, ¿los secundarios con `chance: 100` vienen sin `chance` o con 100?
  `SecondaryData.chance` por defecto es 100; si el JSON ya escribe `chance: 100` donde Showdown no lo tenía,
  Serene Grace no debe doblar los que eran 100/implícitos (en Showdown `if (secondary.chance)` es falso si
  `chance` es `undefined`; ojo: un `chance: 0` también es falso). Añadir `bool hasChance` al parsear el
  JSON crudo (mirar si la clave `chance` existe) y doblar solo si `hasChance && chance > 0`. Revisar
  `build_data.mjs`/`moves.json` antes de implementar Serene Grace (si el dato ya omite `chance` en los
  100%, el `present` actual no basta para distinguir "sin chance" de "100 implícito"; `chance` por defecto
  100 en `SecondaryData` es justo el valor de "sin chance", así que basta con no tocar los que vengan sin
  `chance`: si el JSON pone `"chance":100` explícito en todos, habría que cambiarlo).
- Para **Stench** y **Sheer Force** sirve el modelo actual (`secondaries` vector + `secondary` respaldo);
  Stench añade un flinch del 10% al vuelo (sin tocar datos). Sheer Force borra `secondaries` y `secondary`
  (y `selfBoosts`/`selfChance` y `selfBoostBoosts` de Clangorous Soulblaze) antes de ejecutar efectos.
- Multi-golpe y `multiaccuracy` ya están en `MoveData` (`multihitMin/Max`, `multiaccuracy`); Skill Link solo
  cambia el cálculo de golpes y quita multiaccuracy.

### 5.3 `species.json` y formas
- Campos actuales: `id`, `num`, `nameEn/Es`, `types`, `baseStats`, `abilities`, `weightkg`, `weighthg`,
  `gen`, `nfe`; en formas también `forme`, `baseSpecies`, `isNonstandard`.
- L1/L2 no necesitan campos nuevos de especie. `download` usa stats con etapas del rival activo
  (`BoostedStat` del motor ya sirve); `corrosion`/`synchronize`/`poisonpuppeteer` usan `sourceSide` (estado,
  no dato); `pecharunt` se identifica por `speciesId == "pecharunt"` (o `baseSpecies` vacío).
- L3:
  - **Género**: no exportado (no está en `species.json`). Lo necesitan `rivalry` (x1.25/x0.75) y
    `cutecharm` (Atract); sin dato no se pueden hacer. Habría que añadir género (M/F/N por especie/forma)
    desde Showdown/PokeAPI.
  - **Formas / cambio de forma**: las formas existen como entradas separadas en `species.json` (probado:
    `mimikyubusted`, `eiscuenoice`, `cramorantgulping`, `cramorantgorging`, `darmanitanzen`,
    `darmanitangalarzen`, `wishiwashischool`, `zygardecomplete`, `aegislashblade`, `silvallywater`,
    `arceusfire`, `terapagosstellar`, `ogerpontealtera`, `castformsunny`, `cherrimsunshine`,
    `morpekohangry`, `palafinhero`). Faltan metadatos de Showdown para gobernarlas: `battleOnly`,
    `changesFrom`, `requiredItem`, `requiredMove`, `canGigantamax` (no exportados). Además algunas formas
    no están o no se llaman igual (`miniorcore` no está con ese id; `terapagos-terastal` no está; las
    formas de Ogerpon-Tera sí: `ogerpontealtera`…). Para L3 de formas hay que exportar `battleOnly`,
    `changesFrom`, `requiredItem`/`requiredMove` y quizá las formas que falten.
  - `baseSpecies` solo aparece en formas; para la especie base está vacío (usar `id` o `num`).
  - No hay `gender`, `canGigantamax` ni `isMega`/`isPrimal`.

### 5.4 `items.json` y estado del Pokémon
- `BattlePokemon` solo tiene `itemId` y `choiceLockSlot`; no hay `lastItem` (Harvest/Cud Chew/Pickup),
  ni `usedItemThisTurn`, ni `ateBerry`, ni `lastAttackedBy`/daño previo (Berserk/Anger Shell/Innards Out
  en multi-golpe), ni `activeTurns` (Stakeout se cubre con `newlySwitched`; Slow Start necesita contador).
  Para L1/L2 hay que añadir a `BattlePokemon` (o a un side-table del `Battle`):
  - `bool flashFire` (Flash Fire; se limpia al cambiar).
  - `bool truantSkip` (Truant; se limpia al cambiar).
  - `bool unburden` (Unburden; se activa al consumir objeto; se limpia al cambiar).
  - `int slowStartTurns` (Slow Start; 5 al entrar, baja en residual 28/2; se limpia al cambiar).
  - `bool swordBoostUsed`, `bool shieldBoostUsed`, `bool syrupUsed` (Intrepid Sword, Dauntless Shield,
    Supersweet Syrup; **no** se limpian al cambiar: una vez por batalla por Pokémon; sí se inicializan a
    false al crear el equipo).
  - `bool gorillaLockActive` / reutilizar `choiceLockSlot` (Gorilla Tactics: fija la ranura usada como
    Choice; se limpia al cambiar; el motor ya valida `choiceLockSlot` en `IsValidMoveChoice`; para
    Gorilla no requiere objeto; en Showdown bloquea por **id de movimiento**, no por ranura, pero en el
    motor con 4 movimientos sin transformaciones es equivalente; si se cambia `moveIds` en test, ojo).
  - `bool poisonHeal` no hace falta (se consulta abilityId).
  - `int lastDamageTaken` / `float hpBeforeLastMove` o similar para Berserk/Anger Shell (o calcular en
    `ResolveAction` con el daño total del movimiento).
  - `std::string lastItemId` si se acometen Harvest/Cud Chew/Ripen (L3).
- **Heavy-Duty Boots / rocas de clima y Klutz**: en Showdown, las condiciones de trampas consultan
  `pokemon.hasItem("heavydutyboots")` y los `durationCallback` del clima consultan
  `source?.hasItem("smoothrock")`; `hasItem` no se suprime por Klutz (Klutz suprime handlers `onX` de
  ítems, no la mera tenencia). Por tanto, en rigor, Klutz **no** anula Botas Ligeras ni la duración de
  Rocas de clima puestas por habilidad/ítem; en el motor actual `SwitchIn`/`ApplyEntryHazards`/`ApplyEntryAbility`
  usan `itemId` directo: dejar esas consultas fuera de `ItemActive()` salvo verificación con sonda si se
  quiere extremo. Los efectos de ítem que sí se anulan con Klutz son los 10 ítems "onX": Restos, Vidasfera,
  Cinta/Gafas/Pañuelo Elegidos (stat + bloqueo de movimiento + velocidad), Chaleco Asalto, Mineral
  Evolución, Banda Focus, Cinta Experto, Casco Dentado, Baya Zidra, Baya Ziuela.
- `items.json` tiene 581 objetos pero el motor solo modela 12; L2 (Unnerve, Unburden, Klutz) funciona con
  el set actual; Gluttony/Ripen/Cud Chew/Harvest/Cheek Pouch/Pickup/Symbiosis quedan X/L3 hasta ampliar
  objetos y añadir `lastItem`.

### 5.5 Asignación de habilidad en sondas y tests
- En CellZeroCore la habilidad solo existe si `BattlePokemon.abilityId` está puesto; `Mon()` de `tests.cpp`
  deja `abilityId = ""` (sin habilidad). En Showdown, si el equipo no trae `ability` o trae `""`, el
  constructor rellena con la habilidad de la ranura 0 de la especie (p. ej. Mew→Synchronize,
  Snorlax→Immunity, Pikachu→Static), lo que **cambia** resultados (Synchronize quema al rival, Immunity
  bloquea veneno…). En todas las sondas de este documento se usa `ability: "Run Away"` (inerte) como
  “sin habilidad”, igual que las sondas M1g/M1i existentes. En las sondas propuestas, cuando se dice
  "sin habilidad" es `Run Away`; cuando se comparan números base, el Pokémon lleva `Run Away`, no una
  habilidad por defecto.

## 6. Plan de sondas y tests para L1/L2

### 6.1 Convenciones y generador de colas
- `probe.cjs` ejecuta Showdown real con `b.prng.random` sustituido por una cola estática de **todas** las
  llamadas `prng.random(from, to)`. Además de las llamadas “significativas” (precisión `100`, crítico
  `24/8/2/1`, daño `16`, secundario `100`, habilidades `10/100`…), Showdown llama `shuffle` (`random(0, 2)`)
  cada vez que ordena handlers con empate (mismo speed de Pokémon, p. ej. Snorlax vs Snorlax, o
  `eachEvent("Update")`). La cola de `probe.cjs` debe incluirlas; la cola de `ScriptedRng` en C++ **no**
  (el motor no hace esos shuffles; solo consume las llamadas significativas en el mismo orden).
- Para generar la cola exacta de cada sonda sin adivinar: ejecutar la sonda con la política
  `{ "0-2": 0, "100": 0, "24": 23, "16": 15, "10": 9, "4": 3, "20": 7, "2-5": 0, "2-6": 0, "8": 7 }` y
  guardar la secuencia de `raw` consumidos (el runner temporal usado para este informe está en
  `C:\Users\Javier\AppData\Local\Temp\opencode\ab_runner.cjs`, fuera del repo). Los dorados de las tablas
  siguientes usan esa política (aciertos con `100=0`, sin crítico con `24=23`/`8=7`, daño mínimo con
  `16=15`, sin secundarios con `100=99` salvo que se indique, y `0-2=0` para shuffles). Con cola estática
  equivalente los resultados deben ser idénticos.
- Atajos de equipos en las tablas: **Sn** = Snorlax L50 (235 PS; Atk/Def/SpA/SpD/Vel aprox. 130/65/65/130/30
  con 31 IV y 0 EV, naturaleza neutra), **Mw** = Mew L50 (175 PS, 100 en todas las stats), **Ar** = Aron
  L50 (125 PS), **Sn1** = Snorlax L1 (14 PS), **Mag1** = Magikarp L1 (11 PS). Movimientos por defecto:
  atacante Tackle, defensor Splash. “sin hab.” = Run Away. En las sondas con Mew/Snorlax no hay empates de
  velocidad, así que solo aparecen llamadas significativas salvo `eachEvent` con handlers múltiples.

### 6.2 Sondas propuestas (con dorado verificado en Showdown 0.11.11)

> Todas las cifras son de ejecuciones reales con la política anterior. “Daño” = PS restados del objetivo
> en el golpe directo (sin contar residuales posteriores del mismo turno, que se indican si aplican).

#### Lote A — daño y stats

| Sonda | Equipos / turnos | RNG significativo | Qué demuestra | Dorado |
|---|---|---|---|---|
| `hustle_tackle` | p1 Sn Hustle Tackle; p2 Sn sin hab. Splash; 1 turno | 100:0, 24:23, 16:15 | Hustle Atk ×1.5 | daño 52 (p2 183/235); baseline sin habilidad 34 (201/235) |
| `hustle_acc_bodyslam` | p1 Sn Hustle Body Slam; p2 Sn sin hab. Splash; 2 casos | 100:79 / 100:80; luego 24:23, 16:15 | Hustle baja precisión física ×0.8 (Body Slam 100→80) | raw 79 acierta y hace 109 (y `100:0` de secundario → parálisis); raw 80 falla (daño 0) |
| `hustle_compound` | (opcional) Mew Hustle Compound Eyes no coexisten; usar Mew Compound Eyes Hypnosis | 100:77 / 100:78 | Compound Eyes 60×1.3=78 | 77 acierta (`slp` + `2:0`→2 turnos), 78 falla |
| `fur_coat_tackle` | p1 Sn sin hab. Tackle; p2 Sn Fur Coat Splash | 100:0, 24:23, 16:15 | Fur Coat Def ×2 | daño 18 (p2 217/235) vs 34 |
| `ice_scales_psychic` | p1 Mw sin hab. Psychic; p2 Sn Ice Scales Splash | 100:0, 24:23, 16:15 | Ice Scales especial ×0.5 | daño 24 (p2 211/235) vs 48 (187/235) |
| `transistor_thunderbolt` | p1 Mw Transistor Thunderbolt; p2 Sn sin hab. | 100:0, 24:23, 16:15 | Transistor ×5325/4096 (1.3) | daño 41 (p2 194/235) vs 32 (203/235) |
| `dragonsmaw_dragonclaw` | p1 Mw Dragon's Maw Dragon Claw; p2 Sn sin hab. | 100:0, 24:23, 16:15 | Dragon's Maw Fuego… Dragón ×1.5 | daño 64 (171/235) vs 43 (192/235) |
| `steelworker_ironhead` | p1 Mw Steelworker Iron Head; p2 Sn sin hab. | 100:0, 24:23, 16:15 | Steelworker Acero ×1.5 | daño 64 (171/235) vs 43 (192/235) |
| `waterbubble_waterpulse` | p1 Mw Water Bubble Water Pulse; p2 Sn sin hab. | 100:0, 24:23, 16:15 | Water Bubble Agua ×2 | daño 42 (193/235) vs 22 (213/235) |
| `waterbubble_fire_in` | p1 Mw sin hab. Flamethrower; p2 Sn Water Bubble | 100:0, 24:23, 16:15 | Water Bubble Fuego recibido ×0.5 | daño 17 (218/235) vs 32 (203/235) |
| `waterbubble_burn` | p1 Sn Water Bubble Splash; p2 Sn sin hab. Will-O-Wisp | 100:0 | Inmunidad a quemadura | p1 status `""`, log `-immune … Water Bubble` |
| `heatproof_flamethrower` | p1 Mw sin hab. Flamethrower; p2 Sn Heatproof | 100:0, 24:23, 16:15 | Heatproof Fuego ×0.5 | daño 17 vs 32 |
| `purifyingsalt_shadowball` | p1 Mw sin hab. Shadow Ball; p2 Mw Purifying Salt Splash (¡Mew, no Snorlax Normal!) | 100:0, 24:23, 16:15 | Purifying Salt Fantasma ×0.5 | daño 32 (143/175) vs 62 (113/175) |
| `purifyingsalt_toxic` | p1 Sn Purifying Salt Splash; p2 Sn sin hab. Toxic | 100:0 | Inmunidad a estados | p1 status `""`, `-immune … Purifying Salt` |
| `flareboost_ember` | p1 Mw Flare Boost (Splash/Ember); p2 Sn sin hab. (Will-O-Wisp/Splash); 2 turnos | T1 100:0; T2 100:0, 24:23, 16:15, 100:0 | Flare Boost quema + Ember especial ×1.5 de BP | T2 daño directo 22 (Sn 235→213) vs 15 sin habilidad; el `100:0` final quema al Sn rival (10% Ember) |
| `toxicboost_tackle` | p1 Sn Toxic Boost (Splash/Tackle); p2 Sn sin hab. (Toxic/Splash); 2 turnos | T1 100:0; T2 100:0, 24:23, 16:15 | Toxic Boost físico ×1.5 BP con tox | T2 daño 52 (Sn 235→183) vs 34 |
| `sheerforce_bodyslam_lo` | p1 Sn Sheer Force Body Slam + Vidasfera; p2 Sn sin hab. Splash; 1 turno | 100:0, 24:23, 16:15 | Sheer Force: +1.3 BP, quita secundario (sin `100` extra), sin parálisis, sin retroceso de Vidasfera | daño 125 (p2 110/235), p1 235/235, p2 status `""`; con Run Away+Vidasfera: daño 97 (138/235), parálisis (`100:0`), retroceso 23 (p1 212/235) |
| `serenegrace_bodyslam` | p1 Sn Serene Grace Body Slam; p2 Sn sin hab.; 2 casos | 100:0(acc), 24:23, 16:15, 100:59 / 100:60 | Serene Grace dobla 30→60 | 59 → parálisis; 60 → sin estado |
| `stench_tackle` | p1 Mw Stench Tackle; p2 Sn sin hab. Splash; 2 casos | 100:0, 24:23, 16:15, 100:9 / 100:10 | Stench añade flinch 10% (consumo `100` extra) | 9 → `|cant|Snorlax|flinch`; 10 → actúa |
| `tintedlens_aron` | p1 Mw Tinted Lens Tackle; p2 Ar sin hab. Splash | 100:0, 24:23, 16:15 | Tinted Lens ×2 a poco eficaz | daño 8 vs 4 sin habilidad |
| `neuroforce_brickbreak` | p1 Mw Neuroforce Brick Break; p2 Sn sin hab. | 100:0, 24:23, 16:15 | Neuroforce ×1.25 supereficaz | daño 100 (135/235) vs 80 (155/235) |
| `sniper_crit` | p1 Sn Sniper Tackle; p2 Sn sin hab.; forzar crítico | 100:0, 24:0, 16:15 | Sniper ×1.5 adicional en crítico | daño 78 (157/235) vs 52 crítico sin Sniper (183/235); sin crítico 34 |
| `punkrock_hypervoice` | p1 Mw Punk Rock Hyper Voice; p2 Sn Run Away / Punk Rock; 4 combos | 100:0, 24:23, 16:15 | Punk Rock: sonido propio ×1.3 y recibido ×0.5 | 32 (nadie) → 41 (atacante PR) → 16 (defensor PR) → 20 (ambos) |
| `analytic_order` | p1 Sn Analytic Tackle; p2 Mw sin hab. Splash (Snorlax actúa segundo); y p1 Mw Analytic Tackle vs p2 Sn sin hab. Splash (Mew actúa primero) | 100:0, 24:23, 16:15 | Analytic ×1.3 solo si el objetivo ya no va a moverse | Snorlax (segundo, Mew ya movió) 33 (Mew 175→142) vs 25 sin habilidad; Mew (primero) 22 = igual que sin habilidad |
| `stakeout_switch` | p1 Sn Stakeout Tackle; p2 [Mw, Sn] sin hab. T1 p2 switch 2; T2 p1 Tackle vs Sn entrante | 100:0, 24:23, 16:15 cada ataque | Stakeout ×2 solo contra cambio voluntario del mismo turno | T1 daño 69 (Sn entrante 235→166) vs 34; T2 daño 34 (166→132). Leads iniciales y reemplazo tras KO no doblan (25 en Mew y 34 en Sn respectivamente) |
| `orichalcumpulse` | p1 Sn Orichalcum Pulse Tackle; p2 Sn sin hab. Splash (y p1 Mw Orichalcum Pulse Flamethrower vs p2 Sn) | 100:0, 24:23, 16:15 (+ `100:99` para Flamethrower sin quemar) | Activa sol al entrar y Atk ×5461/4096; el sol además potencia Fuego ×1.5 | Tackle 34 → 46; Flamethrower directo 32 → 48 (y el `100:0` de Flamethrower quema al rival: residual 14 aparte) |
| `heavymetal_lightmetal` | p1 Mw sin hab. Low Kick; p2 Charizard Run Away / Heavy Metal; y p2 Gyarados Run Away / Light Metal | 100:0, 24:23, 16:15 | Peso ×2 / /2 afecta Low Kick | Charizard: 19 (Run Away) → 23 (Heavy Metal); Gyarados: 28 (Run Away) → 23 (Light Metal) |
| `ruin_tablets` | p1 Sn sin hab. Tackle; p2 Sn Tablets of Ruin; y ambos con Tablets | 100:0, 24:23, 16:15 | Tablets ×0.75 al Atk del rival; misma Ruin en ambos no aplica | 34 → 27 (p2 208/235); ambos Tablets → 34 |
| `ruin_sword` | p1 Sn Sword of Ruin Tackle; p2 Sn sin hab. | 100:0, 24:23, 16:15 | Sword ×0.75 a la Def del rival | 34 → 46 (p2 189/235) |
| `ruin_beads` | p1 Mw Beads of Ruin Psychic; p2 Sn sin hab. (vs p1 Run Away Psychic) | 100:0, 24:23, 16:15 | Beads ×0.75 a la SpD del rival | 48 (Run Away) → 63 (Beads; p2 172/235) |
| `ruin_vessel` | p1 Mw sin hab. Psychic; p2 Sn Vessel of Ruin | 100:0, 24:23, 16:15 | Vessel ×0.75 a la SpA del rival | 48 → 36 (p2 199/235) |

#### Lote B — inmunidades, estados, contacto, residuales

| Sonda | Equipos / turnos | RNG significativo | Qué demuestra | Dorado |
|---|---|---|---|---|
| `static_contact` | p1 Sn sin hab. Tackle; p2 Sn Static Splash; 2 casos | 100:0, 24:23, 16:15, 10:2 / 10:3 | Static 30% (`Random(10)<3`) tras el daño | 2 → p1 `par`; 3 → sin estado; consumo `10` siempre |
| `effectspore_table` | p1 Sn sin hab. Tackle; p2 Sn Effect Spore Splash; raws 10,11,20,21,29,30 | 100:0, 24:23, 16:15, 100:r (y `2:0` si slp) | Effect Spore: 11% slp (+Random(2,5)), 10% par, 9% psn, resto nada | 10→slp (y `2:0`→2 turnos); 11 y 20→par; 21 y 29→psn; 30→nada |
| `effectspore_grass` | p1 Bulbasaur sin hab. Tackle; p2 Sn Effect Spore | 100:0, 24:23, 16:15 (sin `100` extra) | Atacante Planta inmune a polvo: Effect Spore no tira | sin llamada `100` tras daño; p1 sin estado |
| `shielddust_bodyslam` | p1 Sn sin hab. Body Slam; p2 Sn Shield Dust vs p2 Sn Run Away | 100:0, 24:23, 16:15 | Shield Dust filtra secundarios antes de RNG | vs Shield Dust: sin `100` de secundario y sin parálisis; vs Run Away: `100:0` → parálisis (y `4:3` de la acción de p2) |
| `roughskin_helmet` | p1 Mw sin hab. Tackle; p2 Sn Rough Skin + Casco Dentado | 100:0, 24:23, 16:15 | Orden DamagingHit: Rough Skin (order 1) → Rocky Helmet (order 2) | Mw 175 → 154 (−21=⌊175/8⌋) → 125 (−29=⌊175/6⌋) |
| `aftermath_ko` | p1 Sn sin hab. Tackle; p2 Sn1 Aftermath | 100:0, 24:23, 16:15 | Aftermath al caer por contacto: atacante −1/4 PS máximo | p2 0; p1 235→177 (−58=⌊235/4⌋); el combate lo gana p1 igualmente |
| `aftermath_nocontact` | p1 Sn sin hab. Earthquake; p2 Sn1 Aftermath | 100:0, 24:23, 16:15 | Aftermath exige contacto | p1 235 intacto |
| `gooey_ko` | p1 Mw sin hab. Tackle; p2 Sn1 Gooey | 100:0, 24:23, 16:15 | Gooey se dispara aunque el portador caiga | p1 boosts `spe:-1`; p2 `0`; p1 gana |
| `stamina_ko_vs_alive` | p1 Mw sin hab. Tackle; p2 Sn1 Stamina y p2 Sn L50 Stamina | 100:0, 24:23, 16:15 | Stamina no actúa si el portador cae; sí si vive | L1: p2 0 y sin boost; L50: p2 213/235 y `def:+1` |
| `synchronize_flamebody` | p1 Sn Synchronize Tackle; p2 Sn Flame Body Splash | 100:0, 24:23, 16:15, 10:0 | Flame Body quema y Synchronize lo refleja | p1 `brn` (por Flame Body) y p2 `brn` (Synchronize); residual 14 a ambos: p1 221/235, p2 187/235 (p2 venía de 201) |
| `toxicdebris_layers` | p1 Sn sin hab. Tackle ×3; p2 Sn Toxic Debris | 100:0, 24:23, 16:15 por turno | 1.ª y 2.ª capa de Toxic Spikes al lado rival; 3.º hit nada | T1 y T2 `-sidestart`/capa 1→2; T3 sin activación |
| `sandspit_weather` | p1 Mw sin hab. Tackle; p2 Sn Sand Spit | 100:0, 24:23, 16:15 | Sand Spit activa arena y ésta actúa en el residual del mismo turno | p2 213→199 (−14 arena), p1 175→165 (−10 arena); clima Sandstorm |
| `corrosion_toxic` | p1 Sn Corrosion Toxic vs p2 Ar sin hab. Splash; y p1 Sn sin hab. Toxic vs Ar | 100:0 (con Corrosion) | Corrosion envenena Acero | con Corrosion: Ar `tox`, residual 125→118; sin Corrosion: `-immune` sin RNG |
| `poisonheal_damaged` | p1 Mw sin hab. Tackle/Toxic/Splash; p2 Sn Poison Heal; 4 turnos | T1 100:0, 24:23, 16:15; T2 100:0 | Poison Heal cura 1/8 en vez de dañar con psn/tox | T1 p2 213/235; T2 tox + cura 29 → 235/235 (sin línea de daño); T3/T4 sin cambios |
| `earlybird_spore` | p1 Mw Run Away/earlybird Splash; p2 Sn sin hab. Spore/Splash; 2 turnos | T1 100:0, 2:0 (sleep 2) | Early Bird baja el contador 2 por turno | Run Away T2 `cant slp`; Early Bird T2 `-curestatus` + actúa |
| `quickfeet_par` | p1 Mw Run Away/Quick Feet; p2 Blastoise sin hab. Thunder Wave/Splash; 2 turnos | T1 100:0; T2 4:3 | Quick Feet ×1.5 con estado e ignora ×0.5 de parálisis | T2 sin QF: Blastoise (98) mueve antes que Mew (60); con QF: Mew (180) mueve antes (Tackle deja a Blastoise 138/154 = 16) |
| `slowstart_turns` | p1 Mw Slow Start Tackle/Splash; p2 Sn sin hab. Splash; 7 turnos | 100:0, 24:23, 16:15 por Tackle | Slow Start dura 5 turnos (incluido el de entrada) y termina en residual 28/2 | Tackle T1-T5 = 11 (medido T2–T5 y T1 aparte 11); T5 `-end Slow Start`; T6-T7 = 22 (p2 169, 147) |
| `truant_cycle` | p1 Mw Truant Splash; p2 Sn sin hab. Splash; 4 turnos | — | Truant alterna: T1 actúa, T2 `cant ability: Truant`, T3 actúa, T4 cant | patrón actúa/cant/actúa/cant |
| `speedboost` | p1 Mw Speed Boost Splash; p2 Sn sin hab. Splash; 2 turnos | — | +1 Vel al residual (28/2) | tras T1 `spe:+1`; tras T2 `spe:+2` |
| `liquidooze_gigadrain` | p1 Mw sin hab. Giga Drain; p2 Sn Liquid Ooze (vs Run Away) | 100:0, 24:23, 16:15 | Liquid Ooze daña al usuario en vez de curar | p2 208/235 (−27); p1 161/175 (−14=round(27/2)); sin Ooze p1 sigue 175 |
| `leafguard_sun` | p2 Ninetales Drought Will-O-Wisp vs p1 Sn Leaf Guard | 100:0 | Leaf Guard bloquea estados con sol | p1 status `""`; `-immune … Leaf Guard` |
| `innerfocus_fakeout` | p2 Mw Fake Out vs p1 Sn Run Away/Inner Focus | 100:0, 24:23, 16:15 | Inner Focus bloquea flinch | Run Away: p1 `cant flinch`; Inner Focus: p1 actúa |
| `sturdy_survive` | p1 Mw sin hab. Tackle; p2 Sn1 Sturdy | 100:0, 24:23, 16:15 | Sturdy a PS lleno sobrevive con 1 PS | p2 1/14 y mensaje `-ability Sturdy` |
| `unnerve_sitrus` | p1 Sn con Sitrus Run Away (Splash) vs p2 Mw Choice Band Tackle, Run Away/Unnerve; 4 turnos | 100:0, 24:23, 16:15 por Tackle | Unnerve impide comer bayas al rival | p1 PS tras T1–T4: 202,169,136,103; con Unnerve se queda en 103; sin Unnerve come Sitrus → 161 (+58) |
| `unburden_sitrus` | p1 Sn Unburden + Sitrus Splash/Tackle; p2 Mw Choice Band Tackle x3 y Splash; 4–5 turnos | 100:0, 24:23, 16:15 por Tackle | Unburden activa Vel ×2 al consumir Sitrus | T4 p1 136→103, come Sitrus → 161; desde el turno siguiente Vel ×2 (probar orden vs Mew) |
| `klutz_choiceband` | p1 Mw Choice Band Tackle; p2 Sn Run Away; Mw Run Away vs Mw Klutz | 100:0, 24:23, 16:15 | Klutz anula el +1.5 de Cinta Elegida | 33 sin Klutz → 22 con Klutz |
| `synch_lum_order` | (opcional) p1 Sn Synchronize + Baya Ziuela vs p2 Mw Will-O-Wisp | 100:0 | ¿Synchronize refleja antes de que Lum cure al portador? | (verificar; en Showdown Synchronize prioridad 0 vs Lum onAfterSetStatusPriority -1 → debería reflejar y luego Lum curar) |

#### Lote C — prioridad, críticos, precisión

| Sonda | Equipos / turnos | RNG significativo | Qué demuestra | Dorado |
|---|---|---|---|---|
| `battlearmor_crit` | p1 Sn sin hab. Tackle; p2 Sn Battle Armor (vs Run Away) | 100:0, 24:0, 16:15 | Battle Armor anula el crítico pero consume la tirada | Battle Armor: daño 34 (201/235), llamada `24:0` presente, sin `-crit`; sin ella: daño 52 (183/235) y `-crit` |
| `shellarmor_crit` | igual con Shell Armor | igual | idem | idem |
| `superluck_crit` | p1 Sn Super Luck Tackle; p2 Sn sin hab.; raws `8:0` y `8:1` | 100:0, 8:0 / 8:1, 16:15 | Super Luck sube critRatio (Random(8)) | 8:0 → crítico 52 (183/235); 8:1 → no crítico 34 (201/235) |
| `merciless_poisoned` | p1 Sn Merciless Toxic/Tackle; p2 Sn sin hab. Splash; 2 turnos | T1 100:0; T2 100:0, 1:0, 16:15 | Merciless critifica contra psn/tox y consume Random(1) | T1 tox; residual p2 221/235; T2 Tackle crítico: p2 221→169 y residual 28 → 141/235 |
| `compoundeyes_hypnosis` | p1 Sn Compound Eyes Hypnosis; p2 Sn sin hab.; raws 77 / 78 | 100:77 / 100:78 (+ `2:0` si acierta) | Compound Eyes 60→78 | 77 → slp (y `2:0`→2 turnos); 78 → miss |
| `victorystar_hypnosis` | p1 Sn Victory Star Hypnosis; p2 Sn sin hab.; 65 / 66 | 100:65 / 100:66 | Victory Star 60×4506/4096=66 | 65 → slp; 66 → miss |
| `wonderskin_thunderwave` | p1 Sn sin hab. Thunder Wave; p2 Sn Wonder Skin; 49 / 50 | 100:49 / 100:50 | Wonder Skin fija precisión 50 en estados | 49 → par (y `4:3` después); 50 → miss |
| `tangledfeet_confused` | T1 p1 Mw Confuse Ray; T2 p1 Mw Hypnosis; p2 Sn Tangled Feet Splash | T1 100:0, 2-6:0, 100:99; T2 100:29 / 100:30 (+100:99 si no slp) | Tangled Feet ×0.5 a la precisión rival si está confuso | T2: 29 → slp; 30 → miss (y `-end confusion` al mover p2) |
| `noguard_hypnosis` | p1 Sn No Guard (Splash/Inferno) vs p2 Mw Hypnosis | T2 2:0 (solo sleep) | No Guard: precisión true sin `random(100)` en ambos sentidos | Hypnosis de Mew acierta sin llamada `100`; p1 queda slp (2 turnos con `2:0`) y no se prueba Inferno en el mismo turno (hacer otra sonda con p2 Splash para Inferno 50%: siempre acierta) |
| `prankster_twave` | p1 Sn Prankster Thunder Wave; p2 Mw sin hab. Splash | 100:0 | Prankster +1: Snorlax (lento) mueve antes | log: Snorlax Thunder Wave primero; p2 par |
| `prankster_dark` | p1 Sn Prankster Thunder Wave; p2 Umbreon sin hab. Splash | — (cero llamadas) | Siniestro inmune a movimientos de estado con Prankster, sin RNG | `-immune|Umbreon`; `calls=[]` (ni `100` ni `4`) |
| `galewings_full_hp` | p1 Sn Gale Wings Aerial Ace; p2 Mw sin hab. Splash; T2 p1 Splash, p2 Tackle, luego T3 Aerial Ace | 100:0, 24:23, 16:15 | Gale Wings +1 solo a PS lleno; con daño previo no | T1 Aerial Ace de Snorlax va antes que Mew (Mew 175→150); T2 Mew Tackle pega primero (Sn 235→213) y T3 Mew Splash va antes que Aerial Ace |
| `triage_gigadrain` | p1 Sn Triage Giga Drain; p2 Mw sin hab. Splash | 100:0, 24:23, 16:15 | Triage +3 a movimientos con flags.heal | Snorlax (lento) va antes; Mew 175→154 (−21) |
| `armortail_priority` | p1 Mw sin hab. Quick Attack/Tackle; p2 Sn Armor Tail (y Dazzling, Queenly Majesty) | 100:0, 24:23, 16:15 solo del Tackle permitido | Bloquea prioridad rival sin gastar RNG del movimiento bloqueado; gasta PP | Quick Attack: `-cant|Snorlax|ability: Armor Tail|Quick Attack`, p2 235/235, sin `100/24/16` de Quick Attack; Tackle normal 22 (213/235) |
| `quickdraw` | p1 Sn Quick Draw Tackle; p2 Mw sin hab. Splash; `10:2` vs `10:3` | 10:2 / 10:3, luego 100:0, 24:23, 16:15 | Quick Draw +0.1 fraccional con 30% (`Random(10)<3`) y RNG antes de la precisión | 2 → Snorlax Tackle antes que Mew Splash (Mew 150/175); 3 → Mew Splash antes y luego Tackle |
| `stall_last` | p1 Mw Stall Tackle; p2 Sn sin hab. Tackle | 100:0, 24:23, 16:15 ×2 | Stall −0.1: Mew (más rápido) actúa después | Snorlax Tackle primero (Mew 175→153? medido Mew 150/175: Tackle de Snorlax 25) y luego Mew Tackle (Sn 213/235) |

#### Lote D — boosts, entrada, clima, objetos

| Sonda | Equipos / turnos | RNG significativo | Qué demuestra | Dorado |
|---|---|---|---|---|
| `unaware_both` | (a) p1 Mw Swords Dance/Tackle, p2 Sn Unaware; (b) p2 Sn Iron Defense, p1 Mw Unaware Tackle | 100:0, 24:23, 16:15 | Unaware anula etapas del rival en ataque y defensa | (a) T2 daño 22 (213/235) con Unaware vs 43 (192/235) sin; (b) Mew Tackle 22 (213/235) con Unaware vs 11 (224/235) sin |
| `contrary_simple` | p1 Mw Contrary Swords Dance/Tackle; p1 Mw Simple Swords Dance/Tackle; p2 Sn sin hab. | 100:0, 24:23, 16:15 | Contrary invierte (+2→−2); Simple dobla (+2→+4) | Contrary: Atk −2, Tackle 11 (224/235); Simple: Atk +4, Tackle 64 (171/235); normal: +2, Tackle 43 (192/235). Contrary + Intimidate inicial → Atk +1 |
| `defiant_growl` | p1 Mw Defiant Splash; p2 Sn sin hab. Growl | 100:0 | Defiant +2 por bajada rival | p1 Atk neto +1 (`-unboost atk 1` y luego `+2`); Competitive: Atk −1, SpA +2 |
| `defiant_selfdrop` | p1 Mw Defiant Close Combat; p2 Sn sin hab. Splash | 100:0, 24:23, 16:15, 100:0 | Defiant no salta con descensos propios | p1 Def −1, SpD −1, Atk sin cambios; p2 107/235 |
| `clearbody_hypercutter` | p1 Mw Clear Body vs p2 Growl; p1 Mw Hyper Cutter vs Growl; p1 Mw Big Pecks vs Tail Whip; p1 Mw Clear Body Close Combat | 100:0 (+ combate) | Bloquean bajadas ajenas, no las propias | Clear Body: Growl `-fail … Clear Body` y Atk 0; Close Combat sí baja Def/SpD −1; Hyper Cutter: Growl falla; Big Pecks: Tail Whip falla |
| `guarddog_intimidate` | p1 Mw Guard Dog Splash; p2 Sn Intimidate Splash | — | Guard Dog: Intimidate bloqueado y +1 Atk | p1 Atk +1 |
| `mirrorarmor_growl` | p1 Mw Mirror Armor Splash; p2 Sn sin hab. Growl | 100:0 | Mirror Armor redirige la bajada | p1 boosts intactos; p2 Atk −1 |
| `opportunist_swords` | p1 Mw Opportunist Splash; p2 Sn sin hab. Swords Dance | — | Opportunist copia subidas del rival | p1 Atk +2 y p2 Atk +2 al final del turno del Swords Dance |
| `download_targets` | p1 Mw Download Splash; p2 Sn sin hab. / Cloyster sin hab. | — | Download: Def≥SpD→SpA+1; si no Atk+1; usa Def/SpD con etapas | Snorlax (Def 65<SpD 130) → Atk +1; Cloyster (Def alta) → SpA +1; Snorlax +2 Def (Def 170≥SpD) → SpA +1 |
| `intrepid_dauntless_once` | p1 [Mw Intrepid Sword, Mw Run Away] vs p2 Sn; T1 switch 2, T2 switch 1 | — | Una vez por batalla persistente (no se repite al volver a entrar) | Al entrar por primera vez +1 Atk; al volver a entrar (tras reset de etapas por cambio) 0 boosts |
| `supersweetsyrup_once` | p1 [Mw Supersweet Syrup, Mw Run Away]; p2 Sn; T1 switch 2, T2 switch 1 | — | Baja Evasión −1 al rival una sola vez por batalla | p2 Evasión −1 desde el inicio; tras volver a entrar sigue −1 (no baja a −2) |
| `airlock_sand` | p1 Sn Air Lock (Cloud Nine) + Mw Run Away; p2 Sn Sand Stream; T1 ataque/Splash, T2 p1 cambia a Mw | — | Suprime efectos del clima sin borrarlo ni pausar su duración | T1 sin daño de arena (p1 235, p2 235); T2 al salir Air Lock la arena sigue activa y daña: Mw 165/175 (−10), p2 221/235 (−14) |
| `pressure_pp` | p1 Mw sin hab. Tackle/Splash (56 PP Tackle); p2 Sn Pressure | 100:0, 24:23, 16:15 | Pressure: 1 PP extra por movimiento que lo apunte | PP de Tackle 56 → 54 tras usarlo; contra Snorlax Run Away 56 → 55 |
| `download_estapas` | (ya cubierto en `download_targets`) | — | — | — |

### 6.3 Tests C++ propuestos (`game/tools/core_tests/tests.cpp`)

Los tests directos de `CalcDamage` no necesitan cola RNG (se les pasa `crit=false`, `roll=15`), así que
son la forma más barata de blindar el Lote A. Los de batalla usan `ScriptedRng` con **solo** las llamadas
significativas en el orden del motor (sin shuffles). Nombres propuestos (los existentes no se tocan):

1. `abilities_a_stat_mods` — `CalcDamage` con `MonAb` para Hustle (52), Fur Coat (18 defensor), Marvel
   Scale (con y sin estado), Defeatist (PS lleno vs ≤ mitad), Blaze/Torrent/Overgrow/Swarm (1/3), Water
   Bubble (Agua 42 vs 22 y Fuego recibido 17 vs 32), Heatproof (17 vs 32), Purifying Salt (Fantasma 32 vs
   62 con Mew), Dragon's Maw/Steelworker (64 vs 43), Transistor (41 vs 32), Flash Fire (con flag),
   Orichalcum Pulse (sol), Thick Fat + Guts encadenado (regresión M1g).
2. `abilities_a_final_mods` — Ice Scales (24 vs 48), Prism Armor (0.75), Tinted Lens (Aron 8 vs 4),
   Neuroforce (100 vs 80), Sniper (crítico 78 vs 52), Punk Rock (4 combos 32/41/16/20), Ruin x4 (Atk/SpA
   del rival y Def/SpD del rival ×0.75; misma Ruin en ambos no aplica), Auras + Aura Break (5448/3072),
   Vidasfera/Cinta Experto con y sin habilidad (orden y truncado).
3. `abilities_a_bp_moves` — Iron Fist (Drain Punch/Bullet Punch), Reckless (Double-Edge y High Jump Kick
   con crash), Sharpness (X-Scissor), Strong Jaw (Crunch), Mega Launcher (Water Pulse), Technician
   combinado, Steely Spirit (Steel ×1.5), Supreme Overlord con 0..5 aliados debilitados (tabla),
   Analytic (orden), Stakeout (cambio voluntario sí; lead/reemplazo no), Heavy/Light Metal (Low Kick /
   Heavy Slam), Long Reach (sin Rocky Helmet/Fluffy/Tough Claws).
4. `abilities_a_sheer_serene_stench` — Sheer Force Body Slam+Vidasfera (125, sin parálisis, sin retroceso,
   sin `100` extra), Serene Grace Body Slam (raw 59 par / 60 no), Stench Tackle (raw 9 flinch / 10 no),
   Skill Link (p.ej. Bullet Seed 5 golpes sin `Random(20)`; Population Bomb sin multiaccuracy).
5. `abilities_b_tryhit` — Flash Fire (inmune, flag, Fuego propio ×1.5, se limpia al cambiar), Well-Baked
   Body (inmune + Def +2), Bulletproof (Bullet Seed), Soundproof (Hyper Voice), Overcoat (Sleep Powder +
   arena/granizo), Good as Gold (Thunder Wave/Toxic inmunes; dañino con secundario pasa; Stealth Rock no
   se bloquea), Wind Rider (Gust inmune + Atk +1), Sturdy (sobrevive con 1; Banda Focus no se consume),
   Damp + Aftermath (0 daño), Inner Focus (Fake Out no flinch), Telepathy X no testear.
6. `abilities_b_status` — Sweet Veil (Spore), Pastel Veil (Toxic + cura al entrar), Purifying Salt (todos;
   confusión no), Thermal Exchange (Will-O-Wisp inmune; Fire Punch da Atk +1), Water Bubble (quemadura),
   Leaf Guard (sol sí, sin sol no), Corrosion (Toxic a Acero/Veneno; inmune a habilidad sigue inmune),
   Synchronize (Flame Body/Static/Will-O-Wisp; slp/frz no; Toxic Spikes no; Lum cura después).
7. `abilities_b_contact_rng` — Static/Flame Body/Poison Point (Random(10): 2 sí, 3 no; Electric/Fire/Steel
   inmune pero consume), Effect Spore (tabla 10/11/20/21/29/30; `2:0` si slp; Grass/Overcoat sin RNG;
   Immunity de Snorlax no confundir en tests: usar `abilityId=""`), Shield Dust (sin `100`), Rough
   Skin→Rocky Helmet orden (−21, −29), Aftermath (contacto KO −58; no contacto 0; aunque gane), Gooey KO,
   Stamina KO/alive, Justified/Weak Armor/Steam Engine/Water Compaction/Rattled (con y sin Intimidate),
   Cotton Down, Toxic Debris (2 capas), Sand Spit (arena y residual del mismo turno), Mummy/Lingering
   Aroma (cambia abilityId; cantsuppress bloquea), Wandering Spirit (swap), Poison Touch/Toxic Chain
   (30%, Shield Dust bloquea sin RNG), Liquid Ooze (Giga Drain 27 → −14 al usuario), Damp.
8. `abilities_b_residual_faint` — Speed Boost, Moody (con ScriptedRng: dos `Random(n)`), Bad Dreams (1/8 a
   dormido), Poison Heal (cura 1/8 y tox counter sube), Slow Start (5 turnos, T1-T5 ×0.5), Truant
   (alternancia), Early Bird (dormir 2 → despierta T2), Regenerator (cura ⌊maxPS/3⌋ al cambiar), Inner
   Focus, Berserk/Anger Shell (cruce de 1/2; no residual; no Sheer Force), Anger Point, Soul-Heart (rival
   cae por residual → SpA +1), Moxie/Chilling/Grim/Beast Boost (solo KO por movimiento; no en KO final del
   combate; Beast Boost desempate y stats crudas), Battle Bond L3.
9. `abilities_c_crit_acc` — Battle Armor/Shell Armor (consumen `24` y anulan), Super Luck (`8`), Merciless
   (`1`), Compound Eyes (77/78), Victory Star (65/66), Wonder Skin (49/50), Tangled Feet (29/30),
   No Guard (sin `100` en ambos sentidos), Hustle precisión (79/80), Sand Veil/Snow Cloak (regresión).
10. `abilities_c_priority` — Prankster (orden + inmunidad Dark sin RNG), Gale Wings (PS lleno vs dañado),
    Triage (Giga Drain/Recover +3), Armor Tail/Dazzling/Queenly Majesty (bloquea Quick Attack, no Tackle,
    no foeSide; PP gastado; sin RNG del bloqueado), Quick Draw (`10`: 2 antes / 3 después, llamada antes de
    la precisión), Stall (último en su prioridad), Quick Draw + Stall combinados si se quiere.
11. `abilities_d_boosts` — Unaware (a/b, también precisión/evasión), Contrary (Swords Dance, Intimidate,
    Close Combat), Simple (+4, Growl −2), Defiant (Growl +2, self-drop no, a −6 no dispara, Sticky Web sí),
    Competitive, Clear Body/White Smoke/Full Metal Body (bloquean rival, no self; Full Metal no breakable),
    Hyper Cutter, Big Pecks, Keen Eye/Illuminate/Mind's Eye (precisión no baja, ignoreEvasion, Normal/Lucha
    a Fantasma, Mind's Eye NO inmune a Intimidate en 0.11.11), Guard Dog, Mirror Armor, Opportunist.
12. `abilities_d_entry_misc` — Download (Snorlax/Cloyster y con +2 Def), Intrepid Sword/Dauntless Shield
    (una vez por batalla, no se repite tras cambiar), Supersweet Syrup (una vez; dispara Defiant/Competitive),
    Pressure (PP 56→54; no autoobjetivo), Air Lock/Cloud Nine (sin daño de clima, duración sigue, al salir
    vuelve), Klutz (Choice Band 22 vs 33; sin bloqueo de movimiento; Restos/Vidasfera/Sitrus sin efecto;
    Botas/rocas de clima según verificación), Unnerve (Sitrus no se come), Unburden (Sitrus → 161 + Vel ×2
    al turno siguiente + se limpia al cambiar), Quick Feet (parálisis: ×1.5 sin /2), Scrappy completo
    (Ghost), Slow Start.
13. `abilities_regression_m1g_m1i` — los 78 tests existentes deben seguir verdes; añadir un test que
    recorra `abilities.json` y verifique que cada `abilityId` usado en código existe en datos (y que no hay
    ids duplicados).

### 6.4 Orden de implementación recomendado (según dependencias)

1. **Infraestructura mínima**: cargar flags nuevos en `MoveData`; `ItemActive()` (Klutz); campos nuevos de
   `BattlePokemon`; `ApplyStatus(..., sourceSide)`; helper de peso; `ApplyEntryAbility` con más casos;
   `CalcDamage` con pipeline de modificadores (`Hustle` directo, `atkMod` en orden, `defMod` con
   habilidades, `finalMod` con Neuroforce/Tinted/Sniper/Ice Scales/Prism Armor/Punk Rock, tipo efectivo
   `typeMod` disponible para Filter/Tinted/Neuroforce/Expert Belt).
2. **Lote A L1** (27 ids) + tests 1–4 y `abilities_a_*`: no requiere hooks nuevos salvo flags.
3. **Lote B L1** (10 ids: Bulletproof, Soundproof, Overcoat, Good as Gold, Sweet Veil, Pastel Veil,
   Purifying Salt, Thermal Exchange, Well-Baked Body, Regenerator + `innerfocus` flinch) + inmunidades
   powder y `TryHit` extendido.
4. **DamagingHit + status source + residuales 28/2**: desbloquea la mayor parte de B L2 (49 ids) y algunos
   de C/D.
5. **Lote C** (prioridad/fraccional, críticos, precisión) + `onModifyMove` (Serene Grace/Stench/Sheer
   Force/Long Reach/Scrappy/Mind's Eye/Skill Link).
6. **Lote D** (boosts, velocidad, entrada, clima suprimido, Klutz/Unnerve/Unburden).
7. **Lote E** por sistemas: terreno → cambio de tipo → Mold Breaker/Neutralizing Gas → formas → volátiles/
   pantallas → bayas/objetos → Tera/climas fuertes → atrapar → resto.

## 7. Riesgos y gotchas de arquitectura

1. **No hay bus de eventos**: `CcBattle.cpp` calcula daño en `CalcDamage` (función libre) y resuelve
   efectos con código inline en `ResolveAction`. Las prioridades y el orden de encadenado de Showdown no
   existen hoy: hoy el motor encadena ítem antes que habilidad en `atkMod` (Choice Band primero, Huge
   Power después) y aplica clima con `ModifyDamage` directo; Showdown ordena por prioridad (habilidad 5,
   ítem 1, Ruin 0). Para la mayoría de combinaciones el producto es exacto y no cambia el número, pero con
   Hustle (`modify` directo) y factores como 5325/4096 puede diferir en ±1. Centralizar un pequeño
   `struct DamageMods` con prioridades y un helper de `chainModify`/`modify` por evento evita parches.
2. **`CalcDamage` no conoce `typeMod` fuera del bucle de tipos**: Filter/Solid Rock ya aproximan con
   `typeEff > 1.0`; Tinted Lens (`<1.0`), Neuroforce (`>1.0`), Prism Armor (`>0.75`), Sniper (crit),
   Ice Scales (categoría), Punk Rock (`flags.sound`) y Cinta Experto necesitan el `typeEff` agregado y
   el `crit` en `finalMod`; el orden con Vidasfera/Cinta Experto debe ser el del evento `ModifyDamage`
   (prioridad 0, luego velocidad del portador, Ability antes que Item a igualdad).
3. **`onTryHit` actual solo dispara si `OnTryHitTargetsFoe(mv.target)`**: eso excluye `foeSide` (trampas,
   pantallas) y `all`/campo, correcto para Good as Gold/Overcoat (los movimientos a lado no se bloquean).
   Pero en Showdown `hitStepTryHitEvent` corre antes de `hitStepTypeImmunity` y antes de `hitStepAccuracy`:
   el motor ya respeta eso. Ojo con **Good as Gold** y movimientos de Estado que apuntan a un Pokémon rival
   (`target` normal/adjacentFoe/any): bloquear ahí; los de estado con objetivo self (`Swords Dance`) no.
4. **Inmunidades a estados**: `ApplyStatus` no recibe `sourceSide` ni el `effectId` (movimiento vs habilidad
   vs trampa). Sin eso no se puede hacer bien **Corrosion** (solo source con corrosion, solo psn/tox, solo
   salta inmunidad de tipo), **Synchronize** (source distinto, no slp/frz, no toxicspikes, before Lum),
   **Poison Puppeteer** (source Pecharunt + effect Move) ni **Pastel Veil onAnySwitchIn**. Cambiar la firma
   y actualizar los ~6 llamadores (secundarios, estado primario de movimiento, Toxic Spikes, etc.).
5. **`ApplyBoosts` hoy es un bucle simple con clamp**: falta `ChangeBoost` (Contrary/Simple) → tope →
   `TryBoost` (bloqueadores/Guard Dog/Mirror Armor/Flower Veil) → `AfterEachBoost` por stat (Defiant/
   Competitive, solo si `boostBy != 0` y source rival) → `AfterBoost` (Rattled). Además `std::map` ordena
   las claves alfabéticamente; Showdown itera el objeto en el orden de inserción. Con Defiant un solo
   movimiento que baje 2 stats dispara 2 veces (+4), y con `chance`/secundarios el orden importa para los
   eventos, no para el resultado final si todo es aditivo. Pasar `effectId`/`sourceSide` por todos los
   llamadores (`mv.boosts`, `mv.selfBoosts`, `mv.selfBoostBoosts`, secundarios, Sticky Web, Intimidate,
   Gooey, Weak Armor, Anger Shell, Supersweet Syrup, Download, etc.).
6. **DamagingHit no existe**: hay que insertarlo en el bucle de multi-golpe (y en daño fijo) **antes** de
   `TrySitrus`, con el orden: order 1 (Rough Skin/Iron Barbs/Aftermath/Innards Out) → order 2 (Rocky
   Helmet, hoy fuera de orden) → resto (Static/Flame Body/Poison Point/Effect Spore/Gooey/Tangling Hair/
   Cotton Down/Weak Armor/Stamina/Justified/Rattled/Steam Engine/Water Compaction/Thermal Exchange/
   Toxic Debris/Sand Spit/Mummy/Lingering Aroma/Wandering Spirit/Cursed Body/Perish Body/Cute Charm/
   Seed Sower/Electromorphosis/Wind Power/Innards Out…) → source (Poison Touch/Toxic Chain). Los
   handlers de order 1/2 se disparan aunque el golpe decida el combate; `winner >= 0` no debe cortarlos
   (el motor hoy omite drenaje/retroceso si `winner >= 0`; eso no puede aplicar a Aftermath/Gooey/etc.).
   Cuidado con el `break` del bucle multi-golpe: DamagingHit debe ejecutarse por cada golpe antes de
   comprobar si el objetivo/atacante cayó.
7. **RNG y orden de llamadas**:
   - El crítico se tira **aunque** el defensor tenga Battle Armor/Shell Armor (la tirada se consume y se
     anula después); Merciless consume `random(1)`; Super Luck cambia el módulo a `random(8)`. El motor
     actual no modela modificadores de `critRatio` por habilidad: añadir antes de la tirada.
   - `Shield Dust` filtra secundarios ANTES de las tiradas: no se consume `Random(100)` por secundarios
     ajenos (sonda `shielddust_bodyslam`: sin llamada `100` extra). Sheer Force borra antes todavía.
   - `Effect Spore` consume `Random(100)` y, si sale sueño, además `Random(2,5)`; si el atacante es
     inmune a powder (Grass/Overcoat) no consume nada. `Static/Flame Body/Poison Point/Poison Touch/Toxic
     Chain` consumen `Random(10)` aunque el estado falle por inmunidad del objetivo.
   - `Quick Draw` consume `Random(10)` al construir la cola del turno, antes de cualquier precisión; si se
     implementa dentro de `ResolveAction` las colas de `ScriptedRng` y las sondas se desplazan. Stall no
     consume RNG. Armor Tail bloquea sin consumir RNG del movimiento (pero sí gasta PP).
   - `Prankster` vs Dark, `No Guard`, inmunidades de tipo y `onTryHit` se saltan `random(100)`.
   - `Speed Boost/Moody/Bad Dreams/Slow Start` van en residual 28/2 (después de Restos y de los ticks de
     veneno/quemadura, antes del `Update` final de bayas). `Soul-Heart` y los boosts por KO (`AfterFaint`)
     se disparan tras el debilitamiento; Showdown no dispara `AfterFaint` si el debilitamiento cierra el
     combate (victoria), pero sí aplica Aftermath/Gooey antes del `win`.
   - Showdown consume `random(0,2)` por `shuffle` en `speedSort` (empates de velocidad, listas de handlers
     con igual prioridad/velocidad). El motor no hace esos shuffles: las colas de `probe.cjs` los incluyen y
     las de `ScriptedRng` no; no mezclarlas.
8. **Prioridad**: hoy `Step()` usa `move.priority` directo; no hay `ModifyPriority` (Prankster/Gale Wings/
   Triage), ni prioridad fraccional (Quick Draw/Stall/Mycelium Might), ni bloqueo Armor Tail/Dazzling/
   Queenly Majesty, ni inmunidad Prankster-Dark. `move.priority` para Armor Tail debe ser la prioridad
   modificada **sin** fraccional. El orden de la cola (quién consume antes el `Random(10)` de Quick Draw)
   hay que fijarlo y contrastarlo con sonda (en Showdown `resolveAction` recorre las acciones en el orden
   de la cola).
9. **Precisión**: hoy `AccuracyAbilityModify` solo hace Sand Veil/Snow Cloak con `ModifyDamage` directo
   sobre `accBase`; falta el evento completo (Wonder Skin prioridad 10 que sustituye por 50; Tangled Feet
   -1 ×0.5; Hustle -1 3277; Compound Eyes -1 5325; Victory Star -1 4506; orden por prioridad/velocidad) y
   la aplicación del modificador solo si el relayVar es entero; en multiaccuracy el orden es etapas (sin
   truncar) → ModifyAccuracy (solo si entero, salvo Wonder Skin que sustituye 50) → Accuracy (No Guard) →
   randomChance. `ignoreEvasion` por habilidad (Keen Eye/Illuminate/Mind's Eye) y `ignoreImmunity`
   Normal/Lucha (Scrappy/Mind's Eye) se añaden en `ResolveAction`/`IgnoresTypeImmunity`.
10. **Hustle no usa `chainModify`**: es `modify(atk, 1.5)` inmediato en prioridad 5. Si se mete en el
    `atkMod` encadenado con Choice Band/Ruin, algunos valores difieren en 1 respecto a Showdown. Aplicarlo
    antes (como se indica en A.1). Igual con los modificadores de clima de stat (SpD Roca en arena, Def
    Hielo en nieve), que ya se aplican con `ModifyDamage` directo.
11. **`Sheer Force` no es solo daño**: borra `secondaries` y `self` (y `selfBoost` de Clangorous Soulblaze),
    marca `hasSheerForce`, omite `AfterMoveSecondarySelf` (Vidasfera, Magician), `AfterMoveSecondary`
    (Berserk, Anger Shell, Color Change, Pickpocket) y la comprobación de Emergency Exit; `hasSheerForceBoost`
    (Electro Shot, Order Up) no está exportado; el motor debe decidir si el movimiento “tenía secundarios”
    antes de borrarlos (afecta a si se aplica el ×1.3). En los datos del motor, `secondary.present`
    distingue bloque vacío; Sheer Force en Showdown exige `move.secondaries` (array; en el motor, si hay
    `secondaries` no vacío o `secondary.present` verdadero). Cuidado con movimientos cuyo `secondary` existe
    pero está vacío (`{}`): Showdown `move.secondaries` sería `[{}]`? En Showdown el bloque vacío no genera
    secundario; el README menciona que el bloque vacío consume `Random(100)`; revisar en implementación.
12. **`Berserk` / `Anger Shell`**: no son `onDamagingHit` sino `onAfterMoveSecondary`; usan el daño total
    del movimiento (multi-golpe) y el último ataque recibido; no se disparan con daño residual/confusión/
    retroceso; el `checkedBerserk`/`checkedAngerShell` inhibe comer bayas curativas en el mismo golpe que
    cruza el umbral (para que la baya no “robe” el disparo). Implementarlo simplificado en L2 puede diferir
    con Baya Zidra; documentar y probar `berserk`/`angershell` con y sin Sitrus.
13. **Snorlax/Immunity y otros defaults en sondas**: en Showdown un equipo sin `ability` usa la habilidad
    de la especie (Snorlax→Immunity, Mew→Synchronize, Pikachu→Static…). Las sondas deben poner
    `ability: "Run Away"` para “sin habilidad”; en el motor `abilityId=""`. Ya pasó en las pruebas de
    Effect Spore (raw 21/29 no envenenaban a un Snorlax con ability vacía en Showdown porque tomaba
    Immunity). Verificar siempre el log de Showdown (`-ability` inesperado).
14. **Formas, especies y datos**: `battleChoice` de Showdown `activeTurns`: en Showdown los iniciales
    empiezan con `activeTurns=1` en el turno 1 (no 0) y los reemplazos tras KO tampoco se doblan con
    Stakeout; solo el cambio voluntario del mismo turno tiene `activeTurns==0`. En el motor `newlySwitched`
    replica justo eso (iniciales false, cambio voluntario true, reemplazo false). Si se añade `activeTurns`
    en el futuro, alinear ambos conceptos o Stakeout fallará en leads.
15. **`onSwitchOut` / cambio**: el motor limpia estados en `SwitchIn` (el que sale); ahí hay que ejecutar
    Regenerator (curar antes de limpiar/cambiar), Natural Cure (ya está), y en el que entra limpiar
    `flashFire`, `unburden`, `truantSkip`, `slowStartTurns` (=5), `gorillaLock`, `choiceLockSlot` (ya),
    sin tocar los flags “una vez por batalla” (`swordBoostUsed`, `shieldBoostUsed`, `syrupUsed`). Ojo:
    `orichalcumpulse`/`drizzle`/etc. se ejecutan en `ApplyEntryAbility` también en reemplazos (hoy sí) y
    **después** de las trampas; Stakeout se aplica al objetivo que cambió voluntariamente antes de que el
    atacante golpee en el mismo turno (el cambio ocurre en Fase 1 del Step; `newlySwitched` debe seguir
    true hasta el final del turno, y limpiarse en el bloque de limpieza; hoy se limpia al final del Step).
16. **Residual y orden**: `ApplyEndOfTurn` actual acaba en los ticks de estado y `TrySitrus`; hay que
    insertar el bloque de orden 28/2 (Speed Boost, Moody, Bad Dreams, Slow Start, Harvest/Cud Chew L3,
    Pickup X) y 29 (Zen Mode, Power Construct, Schooling, Shields Down, Hunger Switch, Opportunist L2)
    después de los ticks de estado y antes del `TrySitrus` final. `Shed Skin/Hydration` (5/3) y Restos (5/4)
    ya están; Notice: `Poison Heal` sustituye el daño del tick de psn/tox (el contador de tóxico sigue
    subiendo y no se reinicia); `Magic Guard` sigue bloqueando todo lo residual (también Bad Dreams,
    Aftermath, Rough Skin, Liquid Ooze; no bloquea daño de movimientos).
17. **Clima**: Air Lock/Cloud Nine exigen separar “clima existente” (`weather`, `weatherTurns`, sigue
    bajando) de “clima efectivo” (`EffectiveWeather()` = None si algún activo vivo con `airlock`/
    `cloudnine`). Todos los consumidores de clima (daño Fuego/Agua, SpD Roca/Def Hielo, precisión
    Thunder/Hurricane/Blizzard, sol no congela, velocidad Swift Swim/Chlorophyll/Sand Rush/Slush Rush/Sand
    Force/Sand Veil/Snow Cloak/WeatherAbilityTick/Solar Power, Sand Spit? no, Drizzle? no) deben usar el
    efectivo. `WeatherAbilityTick` y el daño de arena/hielo se omiten si hay supresión; la duración se
    descuenta igual y al salir el supresor el clima restante vuelve. Sondas `airlock_sand`.
18. **`Klutz` / `Unnerve` / `Unburden`**: requieren tocar todos los sitios que consultan `itemId` o comen
    bayas (hoy 10+ sitios en `CcBattle.cpp`). Usar helpers `ItemActive(p)` y `CanEatBerry(p)` para no
    olvidar ninguno; Unnerve afecta tanto a `TrySitrus` como a la Baya Ziuela dentro de `ApplyStatus` y
    `ApplyVolatileConfusion`. Unburden requiere marcar el flag en el momento de consumir (Sitrus, Lum,
    Focus Sash) y limpiarlo al cambiar. Klutz no debe anular `Acrobatics` (comprueba presencia de objeto)
    ni, en rigor, Botas Ligeras/rocas de clima (hasItem en Showdown); verificar con sonda si se quiere
    fidelidad total.
19. **`Damage` indirecto y `BattlePokemon.hurtThisTurn`**: habilidades de contacto (Rough Skin, Aftermath,
    Liquid Ooze, Rocky Helmet…) llaman a `this.damage` → si el atacante muere, debe emitirse `Faint` y
    `CheckWinner` en el orden de Showdown (el daño de Aftermath ocurre antes del `faint` del objetivo y
    antes de `win`). El motor actual comprueba `winner >= 0` en varios puntos y corta drenaje/retroceso;
    revisar que los nuevos efectos no queden cortados por `winner >= 0` cuando Showdown sí los aplica
    (Aftermath, Gooey, Innards Out, Rough Skin, Liquid Ooze, Static… aunque el combate se decida).
20. **Drenaje/retroceso y `Liquid Ooze`**: el bloque de drenaje del motor solo cura si `winner < 0 &&
    !att.fainted`; con Liquid Ooze debe dañar al usuario; si el daño lo debilita, emitir Faint/CheckWinner;
    Magic Guard lo bloquea (es daño de Ability). El daño de Liquid Ooze se calcula con el mismo `heal`
    (`RoundRatio(totalActual * drainNum, drainDen)`), redondeo ya existente.
21. **Estados raros de Showdown 0.11.11 que conviene no “corregir” de memoria**:
    - `Mind's Eye` NO bloquea Intimidate en 0.11.11 (solo precisión, evasión e inmunidad Normal/Lucha a
      Fantasma).
    - `Merciless` devuelve `critRatio = 5` (se clampa a 4 y consume `Random(1)`).
    - `Prism Armor` no es `breakable`; `Filter`/`Solid Rock` sí.
    - `Stakeout` no dobla contra iniciales ni contra reemplazos tras KO (solo cambio voluntario del mismo
      turno).
    - `Download` usa Def/SpD con **etapas** (sin mods de stat): `getStat("def", false, true)`; no es “sin
      boosts”.
    - `Supreme Overlord` captura `fallen` al entrar (`onStart`); en singles no cambia mientras está activo.
    - `Damp` solo bloquea el daño de Aftermath en lo que respecta a L1/L2 (los movimientos de explosión no
      están modelados).
    - `Effect Spore` orden: sueño <11, parálisis <21, veneno <30; el RNG de sueño es `Random(2,5)` extra.
    - `Serene Grace` no dobla secundarios sin `chance` (100% implícito); `Stench` sí añade un 10% flinch
      que consume `Random(100)`.
    - `Synchronize` no refleja `slp`/`frz` ni Toxic Spikes y corre antes de la Baya Ziuela.
    - `Inner Focus` bloquea flinch pero no la tirada del secundario; `Own Tempo` bloquea confusión sin
      consumir `Random(2,6)` (ya modelado).
22. **Longitud de las colas de test**: al añadir habilidades que consumen RNG en momentos nuevos (Quick
    Draw al inicio del turno, Effect Spore con `Random(2,5)` extra, Stench con `100` extra, crítico
    `Random(1)` de Merciless, Moody con 2 `Random(n)`), los tests existentes que usan `ScriptedRng` con
    colas fijas solo se ven afectados si el Pokémon del test lleva esa habilidad (los tests actuales usan
    `abilityId=""`), así que no deberían romperse; aun así, ejecutar la batería completa de 78 tests tras
    cada lote y usar `rng.Empty()` / `rng.Overdraws()` como hacen los tests actuales.
