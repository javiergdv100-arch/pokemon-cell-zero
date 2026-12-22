# Matriz de objetos M1h2–M1h5 — inventario de los 581 objetos e implementación en CellZeroCore

- **Fecha:** 22/12/2026
- **Fuente de mecánicas:** `pokemon-showdown@0.11.11` (`Dex.mod("gen9")`, `dist/data/items.js`, `dist/sim/battle.js`, `battle-actions.js`, `pokemon.js`, `battle-queue.js`, `prng.js`, `dex-moves.js`), cacheado en `%TEMP%\opencode\sd_cache`. Todos los números «dorado» de este documento se han obtenido ejecutando Showdown real (`gen9customgame`) con la cola de RNG guionizada (misma técnica que `game/tools/parity/probe.cjs`).
- **Objetivo:** inventariar los **581** objetos de `game/CellZero/Data/items.json`, separar lo modelado de lo implementable y de lo que está fuera, y dejar el detalle exacto (handler, hook, RNG, orden, interacciones y sondas) para implementar por lotes **sin volver a investigar**.
- **Alcance:** documento de investigación; no modifica código del motor.

---

## 1. Resumen ejecutivo

`items.json` contiene **581** objetos = `dex.items.all()` de Showdown 0.11.11 en `gen9` (583) menos los 2 marcados `CAP` (`crucibellite`, `vilevial`). De ellos, **249 son legales** en gen9 (`isNonstandard` vacío), **284 `Past`**, **45 `Future`** y **3 `Unobtainable`** (`cherishball`, `parkball`, `strangeball`).

| Estado | Nº | Qué incluye |
|---|---:|---|
| **Modelado** (M1h + M1i) | 17 | Restos, Vidasfera, Cinta/Gafas/Pañuelo Elegidos, Chaleco Asalto, Mineral Evolución, Banda Focus, Cinta Experto, Casco Dentado, Baya Zidra, Baya Ziuela (12 de M1h) + Heat/Damp/Smooth/Icy Rock y Botas Ligeras (5 de M1i) |
| **No modelado — M1h2** | 68 | 18 cintas de tipo 1.2x + 17 placas + 5 inciensos + 7 orbes/Soul Dew + 3 máscaras + 18 bayas de resistencia |
| **No modelado — M1h3** | 27 | 9 bayas de stats (incl. Lansat/Starf/Kee/Maranga) + 6 curativas (Oran + Aguav/Wiki/Mago/Figy/Iapapa) + 6 de estado + 5 de soporte (White/Mirror Herb, Covert Cloak, Safety Goggles, Clear Amulet) + Leppa |
| **No modelado — M1h4** | 67 | Precisión/crítico (8), flinch/RNG/turno (8), reacción al golpe (8), curación/daño/soporte (12), estado/velocidad/peso opcional (13), gemas (18) |
| **No modelado — M1h5** | 9 | Objetos de especie ×2 stat o +2 crítico (Light Ball, Thick Club, Deep Sea Tooth/Scale, Metal/Quick Powder, Lucky Punch, Stick, Leek) — opcional |
| **Bloqueado — M1j+** | 17 | Light Clay, Terrain Extender + 4 semillas, Room Service, Booster Energy, Ability Shield, Mental Herb, Power Herb, Binding Band, Grip Claw, Eject Button, Red Card, Eject Pack, Shed Shell |
| **Fuera de combate** | 376 | 92 piedras Mega (47 Past + 45 Future), 35 cristales Z, 100 TR, 40 objetos de evolución, 28 Poké Balls, 24 bayas Gen 2/3 `Past`, 17 recuerdos, 15 fósiles, 6 bayas de EVs, 4 drives, 4 de forma/Primal, 7 sin efecto, 4 `Past` varios |
| **Total** | **581** | |

**Lectura rápida de dificultad**

- **Fácil (tabla por id + 1 hook):** cintas/placas/inciensos (1.2x), Muscle Band/Wise Glasses, Scope Lens/Razor Claw, Wide/Bright/Zoom Lens, Bayas de stats y de estado, Oran/Aguav/Wiki/Mago/Figy/Iapapa, Black Sludge, Flame/Toxic Orb, Absorb Bulb/Cell Battery/Luminous Moss/Snowball, Weakness Policy, Throat Spray, Shell Bell, Big Root, Protective Pads, Air Balloon, Clear Amulet, Covert Cloak, Safety Goggles, objetos de especie.
- **Medio (tocan RNG u orden fino):** bayas de resistencia (consumo dentro del cálculo de daño), gemas, King's Rock/Razor Fang, Loaded Dice, Focus Band, Quick Claw/Custap/Lagging Tail (prioridad fraccionaria), White Herb/Mirror Herb (momentos de disparo), Blunder Policy, Micle, Starf, Enigma/Jaboca/Rowap, Metronome (objeto), Utility Umbrella (clima efectivo por Pokémon).
- **Difícil / bloqueado hasta M1j+:** cualquier cosa que dependa de cambio forzado a mitad de turno (Eject Button/Red Card/Eject Pack), de volátiles Taunt/Encore/Disable/Torment/Heal Block/Attract (Mental Herb), de movimientos de carga (Power Herb), de pantallas/terrenos/Trick Room (Light Clay, Terrain Extender, semillas, Room Service), de habilidades Paradox (Booster Energy) o de cambio/inhibición de habilidad (Ability Shield).

**Regla de oro de paridad:** en Showdown los objetos no son «efectos sueltos», son handlers de eventos (`onBasePower`, `onSourceModifyDamage`, `onUpdate`, `onModifySecondaries`, `onDamagingHit`, `onAfterMoveSecondarySelf`, `onAnyAfterMove`, `onFractionalPriority`…). El motor debe reproducir **cuándo** se dispara cada uno y **cuántas veces consume RNG**. Varias diferencias sutiles están verificadas con sondas y listadas en §8.

---

## 2. Inventario completo de los 581 objetos

**Leyenda de la columna «Estado»:**

- `modelado` — ya implementado en `CcBattle.cpp` (M1h/M1i).
- `no modelado` — implementable en singles; el lote indica el slice propuesto (M1h2/M1h3/M1h4/M1h5).
- `bloqueado (M1j+)` — depende de una mecánica aún no modelada (pantallas, terrenos, Trick Room, habilidades Paradox, volátiles de supresión, carga, cambio forzado…).
- `fuera de combate` — sin efecto en singles o pertenece a sistemas no modelados (Mega, Z, TR, Poké Balls, evolución, fósiles, bayas de EVs/Past…). Las **placas** NO están aquí: dan 1.2x a cualquier portador y van en M1h2.

La columna «Lote / motivo» usa el mismo vocabulario que las listas copiables de §3.

| # | id | Nombre EN | Estado | Lote / motivo |
|---:|---|---|---|---|
| 1 | `abilityshield` | Ability Shield | bloqueado (M1j+) | M1j+ · cambio/inhibición de habilidad |
| 2 | `abomasite` | Abomasite | fuera de combate | fuera · piedra Mega (Past) |
| 3 | `absolite` | Absolite | fuera de combate | fuera · piedra Mega (Past) |
| 4 | `absolitez` | Absolite Z | fuera de combate | fuera · piedra Mega (Future) |
| 5 | `absorbbulb` | Absorb Bulb | no modelado | M1h4 · reacción al golpe |
| 6 | `adamantcrystal` | Adamant Crystal | no modelado | M1h2 · orbe/máscara/Soul Dew (especie, 1.2x) |
| 7 | `adamantorb` | Adamant Orb | no modelado | M1h2 · orbe/máscara/Soul Dew (especie, 1.2x) |
| 8 | `adrenalineorb` | Adrenaline Orb | no modelado | M1h4 · estado/velocidad/peso (opcional) |
| 9 | `aerodactylite` | Aerodactylite | fuera de combate | fuera · piedra Mega (Past) |
| 10 | `aggronite` | Aggronite | fuera de combate | fuera · piedra Mega (Past) |
| 11 | `aguavberry` | Aguav Berry | no modelado | M1h3 · baya curativa |
| 12 | `airballoon` | Air Balloon | no modelado | M1h4 · curación/daño y soporte |
| 13 | `alakazite` | Alakazite | fuera de combate | fuera · piedra Mega (Past) |
| 14 | `aloraichiumz` | Aloraichium Z | fuera de combate | fuera · cristal Z |
| 15 | `altarianite` | Altarianite | fuera de combate | fuera · piedra Mega (Past) |
| 16 | `ampharosite` | Ampharosite | fuera de combate | fuera · piedra Mega (Past) |
| 17 | `apicotberry` | Apicot Berry | no modelado | M1h3 · baya de stats |
| 18 | `armorfossil` | Armor Fossil | fuera de combate | fuera · fósil |
| 19 | `aspearberry` | Aspear Berry | no modelado | M1h3 · baya de estado |
| 20 | `assaultvest` | Assault Vest | modelado | M1h (modelado) |
| 21 | `audinite` | Audinite | fuera de combate | fuera · piedra Mega (Past) |
| 22 | `auspiciousarmor` | Auspicious Armor | fuera de combate | fuera · evolución |
| 23 | `babiriberry` | Babiri Berry | no modelado | M1h2 · baya de resistencia |
| 24 | `banettite` | Banettite | fuera de combate | fuera · piedra Mega (Past) |
| 25 | `barbaracite` | Barbaracite | fuera de combate | fuera · piedra Mega (Future) |
| 26 | `baxcalibrite` | Baxcalibrite | fuera de combate | fuera · piedra Mega (Future) |
| 27 | `beastball` | Beast Ball | fuera de combate | fuera · Poké Ball |
| 28 | `beedrillite` | Beedrillite | fuera de combate | fuera · piedra Mega (Past) |
| 29 | `belueberry` | Belue Berry | fuera de combate | fuera · baya Gen 2/3 antigua (Past) |
| 30 | `berryjuice` | Berry Juice | fuera de combate | fuera · Gen 2/3 antigua (Past) |
| 31 | `berrysweet` | Berry Sweet | fuera de combate | fuera · evolución |
| 32 | `bignugget` | Big Nugget | fuera de combate | fuera · sin efecto en batalla |
| 33 | `bigroot` | Big Root | no modelado | M1h4 · curación/daño y soporte |
| 34 | `bindingband` | Binding Band | bloqueado (M1j+) | M1j+ · envoltorio parcial |
| 35 | `blackbelt` | Black Belt | no modelado | M1h2 · cinta de tipo 1.2x |
| 36 | `blackglasses` | Black Glasses | no modelado | M1h2 · cinta de tipo 1.2x |
| 37 | `blacksludge` | Black Sludge | no modelado | M1h4 · curación/daño y soporte |
| 38 | `blastoisinite` | Blastoisinite | fuera de combate | fuera · piedra Mega (Past) |
| 39 | `blazikenite` | Blazikenite | fuera de combate | fuera · piedra Mega (Past) |
| 40 | `blueorb` | Blue Orb | fuera de combate | fuera · forma/Primal |
| 41 | `blukberry` | Bluk Berry | fuera de combate | fuera · baya Gen 2/3 antigua (Past) |
| 42 | `blunderpolicy` | Blunder Policy | no modelado | M1h4 · flinch/RNG/turno |
| 43 | `boosterenergy` | Booster Energy | bloqueado (M1j+) | M1j+ · habilidades Paradox |
| 44 | `bottlecap` | Bottle Cap | fuera de combate | fuera · sin efecto en batalla |
| 45 | `brightpowder` | Bright Powder | no modelado | M1h4 · potencia/precisión/crítico |
| 46 | `buggem` | Bug Gem | no modelado | M1h4 · gema (1.3x, un uso) |
| 47 | `buginiumz` | Buginium Z | fuera de combate | fuera · cristal Z |
| 48 | `bugmemory` | Bug Memory | fuera de combate | fuera · recuerdo Silvally |
| 49 | `burndrive` | Burn Drive | fuera de combate | fuera · drive Genesect |
| 50 | `cameruptite` | Cameruptite | fuera de combate | fuera · piedra Mega (Past) |
| 51 | `cellbattery` | Cell Battery | no modelado | M1h4 · reacción al golpe |
| 52 | `chandelurite` | Chandelurite | fuera de combate | fuera · piedra Mega (Future) |
| 53 | `charcoal` | Charcoal | no modelado | M1h2 · cinta de tipo 1.2x |
| 54 | `charizarditex` | Charizardite X | fuera de combate | fuera · piedra Mega (Past) |
| 55 | `charizarditey` | Charizardite Y | fuera de combate | fuera · piedra Mega (Past) |
| 56 | `chartiberry` | Charti Berry | no modelado | M1h2 · baya de resistencia |
| 57 | `cheriberry` | Cheri Berry | no modelado | M1h3 · baya de estado |
| 58 | `cherishball` | Cherish Ball | fuera de combate | fuera · Poké Ball |
| 59 | `chesnaughtite` | Chesnaughtite | fuera de combate | fuera · piedra Mega (Future) |
| 60 | `chestoberry` | Chesto Berry | no modelado | M1h3 · baya de estado |
| 61 | `chilanberry` | Chilan Berry | no modelado | M1h2 · baya de resistencia |
| 62 | `chilldrive` | Chill Drive | fuera de combate | fuera · drive Genesect |
| 63 | `chimechite` | Chimechite | fuera de combate | fuera · piedra Mega (Future) |
| 64 | `chippedpot` | Chipped Pot | fuera de combate | fuera · evolución |
| 65 | `choiceband` | Choice Band | modelado | M1h (modelado) |
| 66 | `choicescarf` | Choice Scarf | modelado | M1h (modelado) |
| 67 | `choicespecs` | Choice Specs | modelado | M1h (modelado) |
| 68 | `chopleberry` | Chople Berry | no modelado | M1h2 · baya de resistencia |
| 69 | `clawfossil` | Claw Fossil | fuera de combate | fuera · fósil |
| 70 | `clearamulet` | Clear Amulet | no modelado | M1h3 · hierba/soporte |
| 71 | `clefablite` | Clefablite | fuera de combate | fuera · piedra Mega (Future) |
| 72 | `cloversweet` | Clover Sweet | fuera de combate | fuera · evolución |
| 73 | `cobaberry` | Coba Berry | no modelado | M1h2 · baya de resistencia |
| 74 | `colburberry` | Colbur Berry | no modelado | M1h2 · baya de resistencia |
| 75 | `cornerstonemask` | Cornerstone Mask | no modelado | M1h2 · orbe/máscara/Soul Dew (especie, 1.2x) |
| 76 | `cornnberry` | Cornn Berry | fuera de combate | fuera · baya Gen 2/3 antigua (Past) |
| 77 | `coverfossil` | Cover Fossil | fuera de combate | fuera · fósil |
| 78 | `covertcloak` | Covert Cloak | no modelado | M1h3 · hierba/soporte |
| 79 | `crabominite` | Crabominite | fuera de combate | fuera · piedra Mega (Future) |
| 80 | `crackedpot` | Cracked Pot | fuera de combate | fuera · evolución |
| 81 | `custapberry` | Custap Berry | no modelado | M1h4 · flinch/RNG/turno |
| 82 | `damprock` | Damp Rock | modelado | M1i (modelado) |
| 83 | `darkgem` | Dark Gem | no modelado | M1h4 · gema (1.3x, un uso) |
| 84 | `darkiniumz` | Darkinium Z | fuera de combate | fuera · cristal Z |
| 85 | `darkmemory` | Dark Memory | fuera de combate | fuera · recuerdo Silvally |
| 86 | `darkranite` | Darkranite | fuera de combate | fuera · piedra Mega (Future) |
| 87 | `dawnstone` | Dawn Stone | fuera de combate | fuera · evolución |
| 88 | `decidiumz` | Decidium Z | fuera de combate | fuera · cristal Z |
| 89 | `deepseascale` | Deep Sea Scale | no modelado | M1h5 · objeto de especie (×2 / +2 crit, opcional) |
| 90 | `deepseatooth` | Deep Sea Tooth | no modelado | M1h5 · objeto de especie (×2 / +2 crit, opcional) |
| 91 | `delphoxite` | Delphoxite | fuera de combate | fuera · piedra Mega (Future) |
| 92 | `destinyknot` | Destiny Knot | fuera de combate | fuera · sin efecto en batalla |
| 93 | `diancite` | Diancite | fuera de combate | fuera · piedra Mega (Past) |
| 94 | `diveball` | Dive Ball | fuera de combate | fuera · Poké Ball |
| 95 | `domefossil` | Dome Fossil | fuera de combate | fuera · fósil |
| 96 | `dousedrive` | Douse Drive | fuera de combate | fuera · drive Genesect |
| 97 | `dracoplate` | Draco Plate | no modelado | M1h2 · placa 1.2x |
| 98 | `dragalgite` | Dragalgite | fuera de combate | fuera · piedra Mega (Future) |
| 99 | `dragonfang` | Dragon Fang | no modelado | M1h2 · cinta de tipo 1.2x |
| 100 | `dragongem` | Dragon Gem | no modelado | M1h4 · gema (1.3x, un uso) |
| 101 | `dragoninite` | Dragoninite | fuera de combate | fuera · piedra Mega (Future) |
| 102 | `dragoniumz` | Dragonium Z | fuera de combate | fuera · cristal Z |
| 103 | `dragonmemory` | Dragon Memory | fuera de combate | fuera · recuerdo Silvally |
| 104 | `dragonscale` | Dragon Scale | fuera de combate | fuera · evolución |
| 105 | `drampanite` | Drampanite | fuera de combate | fuera · piedra Mega (Future) |
| 106 | `dreadplate` | Dread Plate | no modelado | M1h2 · placa 1.2x |
| 107 | `dreamball` | Dream Ball | fuera de combate | fuera · Poké Ball |
| 108 | `dubiousdisc` | Dubious Disc | fuera de combate | fuera · evolución |
| 109 | `durinberry` | Durin Berry | fuera de combate | fuera · baya Gen 2/3 antigua (Past) |
| 110 | `duskball` | Dusk Ball | fuera de combate | fuera · Poké Ball |
| 111 | `duskstone` | Dusk Stone | fuera de combate | fuera · evolución |
| 112 | `earthplate` | Earth Plate | no modelado | M1h2 · placa 1.2x |
| 113 | `eelektrossite` | Eelektrossite | fuera de combate | fuera · piedra Mega (Future) |
| 114 | `eeviumz` | Eevium Z | fuera de combate | fuera · cristal Z |
| 115 | `ejectbutton` | Eject Button | bloqueado (M1j+) | M1j+ · cambio forzado |
| 116 | `ejectpack` | Eject Pack | bloqueado (M1j+) | M1j+ · cambio forzado |
| 117 | `electirizer` | Electirizer | fuera de combate | fuera · evolución |
| 118 | `electricgem` | Electric Gem | no modelado | M1h4 · gema (1.3x, un uso) |
| 119 | `electricmemory` | Electric Memory | fuera de combate | fuera · recuerdo Silvally |
| 120 | `electricseed` | Electric Seed | bloqueado (M1j+) | M1j+ · terrenos |
| 121 | `electriumz` | Electrium Z | fuera de combate | fuera · cristal Z |
| 122 | `emboarite` | Emboarite | fuera de combate | fuera · piedra Mega (Future) |
| 123 | `enigmaberry` | Enigma Berry | no modelado | M1h4 · reacción al golpe |
| 124 | `eviolite` | Eviolite | modelado | M1h (modelado) |
| 125 | `excadrite` | Excadrite | fuera de combate | fuera · piedra Mega (Future) |
| 126 | `expertbelt` | Expert Belt | modelado | M1h (modelado) |
| 127 | `fairiumz` | Fairium Z | fuera de combate | fuera · cristal Z |
| 128 | `fairyfeather` | Fairy Feather | no modelado | M1h2 · cinta de tipo 1.2x |
| 129 | `fairygem` | Fairy Gem | no modelado | M1h4 · gema (1.3x, un uso) |
| 130 | `fairymemory` | Fairy Memory | fuera de combate | fuera · recuerdo Silvally |
| 131 | `falinksite` | Falinksite | fuera de combate | fuera · piedra Mega (Future) |
| 132 | `fastball` | Fast Ball | fuera de combate | fuera · Poké Ball |
| 133 | `feraligite` | Feraligite | fuera de combate | fuera · piedra Mega (Future) |
| 134 | `fightinggem` | Fighting Gem | no modelado | M1h4 · gema (1.3x, un uso) |
| 135 | `fightingmemory` | Fighting Memory | fuera de combate | fuera · recuerdo Silvally |
| 136 | `fightiniumz` | Fightinium Z | fuera de combate | fuera · cristal Z |
| 137 | `figyberry` | Figy Berry | no modelado | M1h3 · baya curativa |
| 138 | `firegem` | Fire Gem | no modelado | M1h4 · gema (1.3x, un uso) |
| 139 | `firememory` | Fire Memory | fuera de combate | fuera · recuerdo Silvally |
| 140 | `firestone` | Fire Stone | fuera de combate | fuera · evolución |
| 141 | `firiumz` | Firium Z | fuera de combate | fuera · cristal Z |
| 142 | `fistplate` | Fist Plate | no modelado | M1h2 · placa 1.2x |
| 143 | `flameorb` | Flame Orb | no modelado | M1h4 · curación/daño y soporte |
| 144 | `flameplate` | Flame Plate | no modelado | M1h2 · placa 1.2x |
| 145 | `floatstone` | Float Stone | no modelado | M1h4 · estado/velocidad/peso (opcional) |
| 146 | `floettite` | Floettite | fuera de combate | fuera · piedra Mega (Future) |
| 147 | `flowersweet` | Flower Sweet | fuera de combate | fuera · evolución |
| 148 | `flyinggem` | Flying Gem | no modelado | M1h4 · gema (1.3x, un uso) |
| 149 | `flyingmemory` | Flying Memory | fuera de combate | fuera · recuerdo Silvally |
| 150 | `flyiniumz` | Flyinium Z | fuera de combate | fuera · cristal Z |
| 151 | `focusband` | Focus Band | no modelado | M1h4 · flinch/RNG/turno |
| 152 | `focussash` | Focus Sash | modelado | M1h (modelado) |
| 153 | `fossilizedbird` | Fossilized Bird | fuera de combate | fuera · fósil |
| 154 | `fossilizeddino` | Fossilized Dino | fuera de combate | fuera · fósil |
| 155 | `fossilizeddrake` | Fossilized Drake | fuera de combate | fuera · fósil |
| 156 | `fossilizedfish` | Fossilized Fish | fuera de combate | fuera · fósil |
| 157 | `friendball` | Friend Ball | fuera de combate | fuera · Poké Ball |
| 158 | `froslassite` | Froslassite | fuera de combate | fuera · piedra Mega (Future) |
| 159 | `fullincense` | Full Incense | no modelado | M1h4 · estado/velocidad/peso (opcional) |
| 160 | `galaricacuff` | Galarica Cuff | fuera de combate | fuera · evolución |
| 161 | `galaricawreath` | Galarica Wreath | fuera de combate | fuera · evolución |
| 162 | `galladite` | Galladite | fuera de combate | fuera · piedra Mega (Past) |
| 163 | `ganlonberry` | Ganlon Berry | no modelado | M1h3 · baya de stats |
| 164 | `garchompite` | Garchompite | fuera de combate | fuera · piedra Mega (Past) |
| 165 | `garchompitez` | Garchompite Z | fuera de combate | fuera · piedra Mega (Future) |
| 166 | `gardevoirite` | Gardevoirite | fuera de combate | fuera · piedra Mega (Past) |
| 167 | `gengarite` | Gengarite | fuera de combate | fuera · piedra Mega (Past) |
| 168 | `ghostgem` | Ghost Gem | no modelado | M1h4 · gema (1.3x, un uso) |
| 169 | `ghostiumz` | Ghostium Z | fuera de combate | fuera · cristal Z |
| 170 | `ghostmemory` | Ghost Memory | fuera de combate | fuera · recuerdo Silvally |
| 171 | `glalitite` | Glalitite | fuera de combate | fuera · piedra Mega (Past) |
| 172 | `glimmoranite` | Glimmoranite | fuera de combate | fuera · piedra Mega (Future) |
| 173 | `goldbottlecap` | Gold Bottle Cap | fuera de combate | fuera · sin efecto en batalla |
| 174 | `golisopite` | Golisopite | fuera de combate | fuera · piedra Mega (Future) |
| 175 | `golurkite` | Golurkite | fuera de combate | fuera · piedra Mega (Future) |
| 176 | `grassgem` | Grass Gem | no modelado | M1h4 · gema (1.3x, un uso) |
| 177 | `grassiumz` | Grassium Z | fuera de combate | fuera · cristal Z |
| 178 | `grassmemory` | Grass Memory | fuera de combate | fuera · recuerdo Silvally |
| 179 | `grassyseed` | Grassy Seed | bloqueado (M1j+) | M1j+ · terrenos |
| 180 | `greatball` | Great Ball | fuera de combate | fuera · Poké Ball |
| 181 | `greninjite` | Greninjite | fuera de combate | fuera · piedra Mega (Future) |
| 182 | `grepaberry` | Grepa Berry | fuera de combate | fuera · baya de EVs (no comestible) |
| 183 | `gripclaw` | Grip Claw | bloqueado (M1j+) | M1j+ · envoltorio parcial |
| 184 | `griseouscore` | Griseous Core | no modelado | M1h2 · orbe/máscara/Soul Dew (especie, 1.2x) |
| 185 | `griseousorb` | Griseous Orb | no modelado | M1h2 · orbe/máscara/Soul Dew (especie, 1.2x) |
| 186 | `groundgem` | Ground Gem | no modelado | M1h4 · gema (1.3x, un uso) |
| 187 | `groundiumz` | Groundium Z | fuera de combate | fuera · cristal Z |
| 188 | `groundmemory` | Ground Memory | fuera de combate | fuera · recuerdo Silvally |
| 189 | `gyaradosite` | Gyaradosite | fuera de combate | fuera · piedra Mega (Past) |
| 190 | `habanberry` | Haban Berry | no modelado | M1h2 · baya de resistencia |
| 191 | `hardstone` | Hard Stone | no modelado | M1h2 · cinta de tipo 1.2x |
| 192 | `hawluchanite` | Hawluchanite | fuera de combate | fuera · piedra Mega (Future) |
| 193 | `healball` | Heal Ball | fuera de combate | fuera · Poké Ball |
| 194 | `hearthflamemask` | Hearthflame Mask | no modelado | M1h2 · orbe/máscara/Soul Dew (especie, 1.2x) |
| 195 | `heatranite` | Heatranite | fuera de combate | fuera · piedra Mega (Future) |
| 196 | `heatrock` | Heat Rock | modelado | M1i (modelado) |
| 197 | `heavyball` | Heavy Ball | fuera de combate | fuera · Poké Ball |
| 198 | `heavydutyboots` | Heavy-Duty Boots | modelado | M1i (modelado) |
| 199 | `helixfossil` | Helix Fossil | fuera de combate | fuera · fósil |
| 200 | `heracronite` | Heracronite | fuera de combate | fuera · piedra Mega (Past) |
| 201 | `hondewberry` | Hondew Berry | fuera de combate | fuera · baya de EVs (no comestible) |
| 202 | `houndoominite` | Houndoominite | fuera de combate | fuera · piedra Mega (Past) |
| 203 | `iapapaberry` | Iapapa Berry | no modelado | M1h3 · baya curativa |
| 204 | `icegem` | Ice Gem | no modelado | M1h4 · gema (1.3x, un uso) |
| 205 | `icememory` | Ice Memory | fuera de combate | fuera · recuerdo Silvally |
| 206 | `icestone` | Ice Stone | fuera de combate | fuera · evolución |
| 207 | `icicleplate` | Icicle Plate | no modelado | M1h2 · placa 1.2x |
| 208 | `iciumz` | Icium Z | fuera de combate | fuera · cristal Z |
| 209 | `icyrock` | Icy Rock | modelado | M1i (modelado) |
| 210 | `inciniumz` | Incinium Z | fuera de combate | fuera · cristal Z |
| 211 | `insectplate` | Insect Plate | no modelado | M1h2 · placa 1.2x |
| 212 | `ironball` | Iron Ball | no modelado | M1h4 · estado/velocidad/peso (opcional) |
| 213 | `ironplate` | Iron Plate | no modelado | M1h2 · placa 1.2x |
| 214 | `jabocaberry` | Jaboca Berry | no modelado | M1h4 · reacción al golpe |
| 215 | `jawfossil` | Jaw Fossil | fuera de combate | fuera · fósil |
| 216 | `kangaskhanite` | Kangaskhanite | fuera de combate | fuera · piedra Mega (Past) |
| 217 | `kasibberry` | Kasib Berry | no modelado | M1h2 · baya de resistencia |
| 218 | `kebiaberry` | Kebia Berry | no modelado | M1h2 · baya de resistencia |
| 219 | `keeberry` | Kee Berry | no modelado | M1h3 · baya de stats |
| 220 | `kelpsyberry` | Kelpsy Berry | fuera de combate | fuera · baya de EVs (no comestible) |
| 221 | `kingsrock` | King's Rock | no modelado | M1h4 · flinch/RNG/turno |
| 222 | `kommoniumz` | Kommonium Z | fuera de combate | fuera · cristal Z |
| 223 | `laggingtail` | Lagging Tail | no modelado | M1h4 · estado/velocidad/peso (opcional) |
| 224 | `lansatberry` | Lansat Berry | no modelado | M1h3 · baya de stats |
| 225 | `latiasite` | Latiasite | fuera de combate | fuera · piedra Mega (Past) |
| 226 | `latiosite` | Latiosite | fuera de combate | fuera · piedra Mega (Past) |
| 227 | `laxincense` | Lax Incense | no modelado | M1h4 · potencia/precisión/crítico |
| 228 | `leafstone` | Leaf Stone | fuera de combate | fuera · evolución |
| 229 | `leek` | Leek | no modelado | M1h5 · objeto de especie (×2 / +2 crit, opcional) |
| 230 | `leftovers` | Leftovers | modelado | M1h (modelado) |
| 231 | `leppaberry` | Leppa Berry | no modelado | M1h3 · Leppa (PP) |
| 232 | `levelball` | Level Ball | fuera de combate | fuera · Poké Ball |
| 233 | `liechiberry` | Liechi Berry | no modelado | M1h3 · baya de stats |
| 234 | `lifeorb` | Life Orb | modelado | M1h (modelado) |
| 235 | `lightball` | Light Ball | no modelado | M1h5 · objeto de especie (×2 / +2 crit, opcional) |
| 236 | `lightclay` | Light Clay | bloqueado (M1j+) | M1j+ · pantallas (Light Clay) |
| 237 | `loadeddice` | Loaded Dice | no modelado | M1h4 · flinch/RNG/turno |
| 238 | `lopunnite` | Lopunnite | fuera de combate | fuera · piedra Mega (Past) |
| 239 | `loveball` | Love Ball | fuera de combate | fuera · Poké Ball |
| 240 | `lovesweet` | Love Sweet | fuera de combate | fuera · evolución |
| 241 | `lucarionite` | Lucarionite | fuera de combate | fuera · piedra Mega (Past) |
| 242 | `lucarionitez` | Lucarionite Z | fuera de combate | fuera · piedra Mega (Future) |
| 243 | `luckypunch` | Lucky Punch | no modelado | M1h5 · objeto de especie (×2 / +2 crit, opcional) |
| 244 | `lumberry` | Lum Berry | modelado | M1h (modelado) |
| 245 | `luminousmoss` | Luminous Moss | no modelado | M1h4 · reacción al golpe |
| 246 | `lunaliumz` | Lunalium Z | fuera de combate | fuera · cristal Z |
| 247 | `lureball` | Lure Ball | fuera de combate | fuera · Poké Ball |
| 248 | `lustrousglobe` | Lustrous Globe | no modelado | M1h2 · orbe/máscara/Soul Dew (especie, 1.2x) |
| 249 | `lustrousorb` | Lustrous Orb | no modelado | M1h2 · orbe/máscara/Soul Dew (especie, 1.2x) |
| 250 | `luxuryball` | Luxury Ball | fuera de combate | fuera · Poké Ball |
| 251 | `lycaniumz` | Lycanium Z | fuera de combate | fuera · cristal Z |
| 252 | `machobrace` | Macho Brace | no modelado | M1h4 · estado/velocidad/peso (opcional) |
| 253 | `magearnite` | Magearnite | fuera de combate | fuera · piedra Mega (Future) |
| 254 | `magmarizer` | Magmarizer | fuera de combate | fuera · evolución |
| 255 | `magnet` | Magnet | no modelado | M1h2 · cinta de tipo 1.2x |
| 256 | `magoberry` | Mago Berry | no modelado | M1h3 · baya curativa |
| 257 | `magostberry` | Magost Berry | fuera de combate | fuera · baya Gen 2/3 antigua (Past) |
| 258 | `mail` | Mail | fuera de combate | fuera · sin efecto en batalla |
| 259 | `malamarite` | Malamarite | fuera de combate | fuera · piedra Mega (Future) |
| 260 | `maliciousarmor` | Malicious Armor | fuera de combate | fuera · evolución |
| 261 | `manectite` | Manectite | fuera de combate | fuera · piedra Mega (Past) |
| 262 | `marangaberry` | Maranga Berry | no modelado | M1h3 · baya de stats |
| 263 | `marshadiumz` | Marshadium Z | fuera de combate | fuera · cristal Z |
| 264 | `masterball` | Master Ball | fuera de combate | fuera · Poké Ball |
| 265 | `masterpieceteacup` | Masterpiece Teacup | fuera de combate | fuera · evolución |
| 266 | `mawilite` | Mawilite | fuera de combate | fuera · piedra Mega (Past) |
| 267 | `meadowplate` | Meadow Plate | no modelado | M1h2 · placa 1.2x |
| 268 | `medichamite` | Medichamite | fuera de combate | fuera · piedra Mega (Past) |
| 269 | `meganiumite` | Meganiumite | fuera de combate | fuera · piedra Mega (Future) |
| 270 | `mentalherb` | Mental Herb | bloqueado (M1j+) | M1j+ · volátiles Taunt/Encore/Disable/Torment/Heal Block/Attract |
| 271 | `meowsticite` | Meowsticite | fuera de combate | fuera · piedra Mega (Future) |
| 272 | `metagrossite` | Metagrossite | fuera de combate | fuera · piedra Mega (Past) |
| 273 | `metalalloy` | Metal Alloy | fuera de combate | fuera · evolución |
| 274 | `metalcoat` | Metal Coat | no modelado | M1h2 · cinta de tipo 1.2x |
| 275 | `metalpowder` | Metal Powder | no modelado | M1h5 · objeto de especie (×2 / +2 crit, opcional) |
| 276 | `metronome` | Metronome | no modelado | M1h4 · curación/daño y soporte |
| 277 | `mewniumz` | Mewnium Z | fuera de combate | fuera · cristal Z |
| 278 | `mewtwonitex` | Mewtwonite X | fuera de combate | fuera · piedra Mega (Past) |
| 279 | `mewtwonitey` | Mewtwonite Y | fuera de combate | fuera · piedra Mega (Past) |
| 280 | `micleberry` | Micle Berry | no modelado | M1h4 · flinch/RNG/turno |
| 281 | `mimikiumz` | Mimikium Z | fuera de combate | fuera · cristal Z |
| 282 | `mindplate` | Mind Plate | no modelado | M1h2 · placa 1.2x |
| 283 | `miracleseed` | Miracle Seed | no modelado | M1h2 · cinta de tipo 1.2x |
| 284 | `mirrorherb` | Mirror Herb | no modelado | M1h3 · hierba/soporte |
| 285 | `mistyseed` | Misty Seed | bloqueado (M1j+) | M1j+ · terrenos |
| 286 | `moonball` | Moon Ball | fuera de combate | fuera · Poké Ball |
| 287 | `moonstone` | Moon Stone | fuera de combate | fuera · evolución |
| 288 | `muscleband` | Muscle Band | no modelado | M1h4 · potencia/precisión/crítico |
| 289 | `mysticwater` | Mystic Water | no modelado | M1h2 · cinta de tipo 1.2x |
| 290 | `nanabberry` | Nanab Berry | fuera de combate | fuera · baya Gen 2/3 antigua (Past) |
| 291 | `nestball` | Nest Ball | fuera de combate | fuera · Poké Ball |
| 292 | `netball` | Net Ball | fuera de combate | fuera · Poké Ball |
| 293 | `nevermeltice` | Never-Melt Ice | no modelado | M1h2 · cinta de tipo 1.2x |
| 294 | `nomelberry` | Nomel Berry | fuera de combate | fuera · baya Gen 2/3 antigua (Past) |
| 295 | `normalgem` | Normal Gem | no modelado | M1h4 · gema (1.3x, un uso) |
| 296 | `normaliumz` | Normalium Z | fuera de combate | fuera · cristal Z |
| 297 | `occaberry` | Occa Berry | no modelado | M1h2 · baya de resistencia |
| 298 | `oddincense` | Odd Incense | no modelado | M1h2 · incienso 1.2x (Past) |
| 299 | `oldamber` | Old Amber | fuera de combate | fuera · fósil |
| 300 | `oranberry` | Oran Berry | no modelado | M1h3 · baya curativa |
| 301 | `ovalstone` | Oval Stone | fuera de combate | fuera · evolución |
| 302 | `pamtreberry` | Pamtre Berry | fuera de combate | fuera · baya Gen 2/3 antigua (Past) |
| 303 | `parkball` | Park Ball | fuera de combate | fuera · Poké Ball |
| 304 | `passhoberry` | Passho Berry | no modelado | M1h2 · baya de resistencia |
| 305 | `payapaberry` | Payapa Berry | no modelado | M1h2 · baya de resistencia |
| 306 | `pechaberry` | Pecha Berry | no modelado | M1h3 · baya de estado |
| 307 | `persimberry` | Persim Berry | no modelado | M1h3 · baya de estado |
| 308 | `petayaberry` | Petaya Berry | no modelado | M1h3 · baya de stats |
| 309 | `pidgeotite` | Pidgeotite | fuera de combate | fuera · piedra Mega (Past) |
| 310 | `pikaniumz` | Pikanium Z | fuera de combate | fuera · cristal Z |
| 311 | `pikashuniumz` | Pikashunium Z | fuera de combate | fuera · cristal Z |
| 312 | `pinapberry` | Pinap Berry | fuera de combate | fuera · baya Gen 2/3 antigua (Past) |
| 313 | `pinsirite` | Pinsirite | fuera de combate | fuera · piedra Mega (Past) |
| 314 | `pixieplate` | Pixie Plate | no modelado | M1h2 · placa 1.2x |
| 315 | `plumefossil` | Plume Fossil | fuera de combate | fuera · fósil |
| 316 | `poisonbarb` | Poison Barb | no modelado | M1h2 · cinta de tipo 1.2x |
| 317 | `poisongem` | Poison Gem | no modelado | M1h4 · gema (1.3x, un uso) |
| 318 | `poisoniumz` | Poisonium Z | fuera de combate | fuera · cristal Z |
| 319 | `poisonmemory` | Poison Memory | fuera de combate | fuera · recuerdo Silvally |
| 320 | `pokeball` | Poke Ball | fuera de combate | fuera · Poké Ball |
| 321 | `pomegberry` | Pomeg Berry | fuera de combate | fuera · baya de EVs (no comestible) |
| 322 | `poweranklet` | Power Anklet | no modelado | M1h4 · estado/velocidad/peso (opcional) |
| 323 | `powerband` | Power Band | no modelado | M1h4 · estado/velocidad/peso (opcional) |
| 324 | `powerbelt` | Power Belt | no modelado | M1h4 · estado/velocidad/peso (opcional) |
| 325 | `powerbracer` | Power Bracer | no modelado | M1h4 · estado/velocidad/peso (opcional) |
| 326 | `powerherb` | Power Herb | bloqueado (M1j+) | M1j+ · movimientos de carga |
| 327 | `powerlens` | Power Lens | no modelado | M1h4 · estado/velocidad/peso (opcional) |
| 328 | `powerweight` | Power Weight | no modelado | M1h4 · estado/velocidad/peso (opcional) |
| 329 | `premierball` | Premier Ball | fuera de combate | fuera · Poké Ball |
| 330 | `prettyfeather` | Pretty Feather | fuera de combate | fuera · sin efecto en batalla |
| 331 | `primariumz` | Primarium Z | fuera de combate | fuera · cristal Z |
| 332 | `prismscale` | Prism Scale | fuera de combate | fuera · evolución |
| 333 | `protectivepads` | Protective Pads | no modelado | M1h4 · curación/daño y soporte |
| 334 | `protector` | Protector | fuera de combate | fuera · evolución |
| 335 | `psychicgem` | Psychic Gem | no modelado | M1h4 · gema (1.3x, un uso) |
| 336 | `psychicmemory` | Psychic Memory | fuera de combate | fuera · recuerdo Silvally |
| 337 | `psychicseed` | Psychic Seed | bloqueado (M1j+) | M1j+ · terrenos |
| 338 | `psychiumz` | Psychium Z | fuera de combate | fuera · cristal Z |
| 339 | `punchingglove` | Punching Glove | no modelado | M1h4 · curación/daño y soporte |
| 340 | `pyroarite` | Pyroarite | fuera de combate | fuera · piedra Mega (Future) |
| 341 | `qualotberry` | Qualot Berry | fuera de combate | fuera · baya de EVs (no comestible) |
| 342 | `quickball` | Quick Ball | fuera de combate | fuera · Poké Ball |
| 343 | `quickclaw` | Quick Claw | no modelado | M1h4 · flinch/RNG/turno |
| 344 | `quickpowder` | Quick Powder | no modelado | M1h5 · objeto de especie (×2 / +2 crit, opcional) |
| 345 | `rabutaberry` | Rabuta Berry | fuera de combate | fuera · baya Gen 2/3 antigua (Past) |
| 346 | `raichunitex` | Raichunite X | fuera de combate | fuera · piedra Mega (Future) |
| 347 | `raichunitey` | Raichunite Y | fuera de combate | fuera · piedra Mega (Future) |
| 348 | `rarebone` | Rare Bone | fuera de combate | fuera · sin efecto en batalla |
| 349 | `rawstberry` | Rawst Berry | no modelado | M1h3 · baya de estado |
| 350 | `razorclaw` | Razor Claw | no modelado | M1h4 · potencia/precisión/crítico |
| 351 | `razorfang` | Razor Fang | no modelado | M1h4 · flinch/RNG/turno |
| 352 | `razzberry` | Razz Berry | fuera de combate | fuera · baya Gen 2/3 antigua (Past) |
| 353 | `reapercloth` | Reaper Cloth | fuera de combate | fuera · evolución |
| 354 | `redcard` | Red Card | bloqueado (M1j+) | M1j+ · cambio forzado |
| 355 | `redorb` | Red Orb | fuera de combate | fuera · forma/Primal |
| 356 | `repeatball` | Repeat Ball | fuera de combate | fuera · Poké Ball |
| 357 | `ribbonsweet` | Ribbon Sweet | fuera de combate | fuera · evolución |
| 358 | `rindoberry` | Rindo Berry | no modelado | M1h2 · baya de resistencia |
| 359 | `ringtarget` | Ring Target | no modelado | M1h4 · estado/velocidad/peso (opcional) |
| 360 | `rockgem` | Rock Gem | no modelado | M1h4 · gema (1.3x, un uso) |
| 361 | `rockincense` | Rock Incense | no modelado | M1h2 · incienso 1.2x (Past) |
| 362 | `rockiumz` | Rockium Z | fuera de combate | fuera · cristal Z |
| 363 | `rockmemory` | Rock Memory | fuera de combate | fuera · recuerdo Silvally |
| 364 | `rockyhelmet` | Rocky Helmet | modelado | M1h (modelado) |
| 365 | `roomservice` | Room Service | bloqueado (M1j+) | M1j+ · Trick Room |
| 366 | `rootfossil` | Root Fossil | fuera de combate | fuera · fósil |
| 367 | `roseincense` | Rose Incense | no modelado | M1h2 · incienso 1.2x (Past) |
| 368 | `roseliberry` | Roseli Berry | no modelado | M1h2 · baya de resistencia |
| 369 | `rowapberry` | Rowap Berry | no modelado | M1h4 · reacción al golpe |
| 370 | `rustedshield` | Rusted Shield | fuera de combate | fuera · forma/Primal |
| 371 | `rustedsword` | Rusted Sword | fuera de combate | fuera · forma/Primal |
| 372 | `sablenite` | Sablenite | fuera de combate | fuera · piedra Mega (Past) |
| 373 | `sachet` | Sachet | fuera de combate | fuera · evolución |
| 374 | `safariball` | Safari Ball | fuera de combate | fuera · Poké Ball |
| 375 | `safetygoggles` | Safety Goggles | no modelado | M1h3 · hierba/soporte |
| 376 | `sailfossil` | Sail Fossil | fuera de combate | fuera · fósil |
| 377 | `salacberry` | Salac Berry | no modelado | M1h3 · baya de stats |
| 378 | `salamencite` | Salamencite | fuera de combate | fuera · piedra Mega (Past) |
| 379 | `sceptilite` | Sceptilite | fuera de combate | fuera · piedra Mega (Past) |
| 380 | `scizorite` | Scizorite | fuera de combate | fuera · piedra Mega (Past) |
| 381 | `scolipite` | Scolipite | fuera de combate | fuera · piedra Mega (Future) |
| 382 | `scopelens` | Scope Lens | no modelado | M1h4 · potencia/precisión/crítico |
| 383 | `scovillainite` | Scovillainite | fuera de combate | fuera · piedra Mega (Future) |
| 384 | `scraftinite` | Scraftinite | fuera de combate | fuera · piedra Mega (Future) |
| 385 | `seaincense` | Sea Incense | no modelado | M1h2 · incienso 1.2x (Past) |
| 386 | `sharpbeak` | Sharp Beak | no modelado | M1h2 · cinta de tipo 1.2x |
| 387 | `sharpedonite` | Sharpedonite | fuera de combate | fuera · piedra Mega (Past) |
| 388 | `shedshell` | Shed Shell | bloqueado (M1j+) | M1j+ · atrapar/cambio |
| 389 | `shellbell` | Shell Bell | no modelado | M1h4 · curación/daño y soporte |
| 390 | `shinystone` | Shiny Stone | fuera de combate | fuera · evolución |
| 391 | `shockdrive` | Shock Drive | fuera de combate | fuera · drive Genesect |
| 392 | `shucaberry` | Shuca Berry | no modelado | M1h2 · baya de resistencia |
| 393 | `silkscarf` | Silk Scarf | no modelado | M1h2 · cinta de tipo 1.2x |
| 394 | `silverpowder` | Silver Powder | no modelado | M1h2 · cinta de tipo 1.2x |
| 395 | `sitrusberry` | Sitrus Berry | modelado | M1h (modelado) |
| 396 | `skarmorite` | Skarmorite | fuera de combate | fuera · piedra Mega (Future) |
| 397 | `skullfossil` | Skull Fossil | fuera de combate | fuera · fósil |
| 398 | `skyplate` | Sky Plate | no modelado | M1h2 · placa 1.2x |
| 399 | `slowbronite` | Slowbronite | fuera de combate | fuera · piedra Mega (Past) |
| 400 | `smoothrock` | Smooth Rock | modelado | M1i (modelado) |
| 401 | `snorliumz` | Snorlium Z | fuera de combate | fuera · cristal Z |
| 402 | `snowball` | Snowball | no modelado | M1h4 · reacción al golpe |
| 403 | `softsand` | Soft Sand | no modelado | M1h2 · cinta de tipo 1.2x |
| 404 | `solganiumz` | Solganium Z | fuera de combate | fuera · cristal Z |
| 405 | `souldew` | Soul Dew | no modelado | M1h2 · orbe/máscara/Soul Dew (especie, 1.2x) |
| 406 | `spelltag` | Spell Tag | no modelado | M1h2 · cinta de tipo 1.2x |
| 407 | `spelonberry` | Spelon Berry | fuera de combate | fuera · baya Gen 2/3 antigua (Past) |
| 408 | `splashplate` | Splash Plate | no modelado | M1h2 · placa 1.2x |
| 409 | `spookyplate` | Spooky Plate | no modelado | M1h2 · placa 1.2x |
| 410 | `sportball` | Sport Ball | fuera de combate | fuera · Poké Ball |
| 411 | `staraptite` | Staraptite | fuera de combate | fuera · piedra Mega (Future) |
| 412 | `starfberry` | Starf Berry | no modelado | M1h3 · baya de stats |
| 413 | `starminite` | Starminite | fuera de combate | fuera · piedra Mega (Future) |
| 414 | `starsweet` | Star Sweet | fuera de combate | fuera · evolución |
| 415 | `steelgem` | Steel Gem | no modelado | M1h4 · gema (1.3x, un uso) |
| 416 | `steeliumz` | Steelium Z | fuera de combate | fuera · cristal Z |
| 417 | `steelixite` | Steelixite | fuera de combate | fuera · piedra Mega (Past) |
| 418 | `steelmemory` | Steel Memory | fuera de combate | fuera · recuerdo Silvally |
| 419 | `stick` | Stick | no modelado | M1h5 · objeto de especie (×2 / +2 crit, opcional) |
| 420 | `stickybarb` | Sticky Barb | no modelado | M1h4 · curación/daño y soporte |
| 421 | `stoneplate` | Stone Plate | no modelado | M1h2 · placa 1.2x |
| 422 | `strangeball` | Strange Ball | fuera de combate | fuera · Poké Ball |
| 423 | `strawberrysweet` | Strawberry Sweet | fuera de combate | fuera · evolución |
| 424 | `sunstone` | Sun Stone | fuera de combate | fuera · evolución |
| 425 | `swampertite` | Swampertite | fuera de combate | fuera · piedra Mega (Past) |
| 426 | `sweetapple` | Sweet Apple | fuera de combate | fuera · evolución |
| 427 | `syrupyapple` | Syrupy Apple | fuera de combate | fuera · evolución |
| 428 | `tamatoberry` | Tamato Berry | fuera de combate | fuera · baya de EVs (no comestible) |
| 429 | `tangaberry` | Tanga Berry | no modelado | M1h2 · baya de resistencia |
| 430 | `tapuniumz` | Tapunium Z | fuera de combate | fuera · cristal Z |
| 431 | `tartapple` | Tart Apple | fuera de combate | fuera · evolución |
| 432 | `tatsugirinite` | Tatsugirinite | fuera de combate | fuera · piedra Mega (Future) |
| 433 | `terrainextender` | Terrain Extender | bloqueado (M1j+) | M1j+ · terrenos |
| 434 | `thickclub` | Thick Club | no modelado | M1h5 · objeto de especie (×2 / +2 crit, opcional) |
| 435 | `throatspray` | Throat Spray | no modelado | M1h4 · curación/daño y soporte |
| 436 | `thunderstone` | Thunder Stone | fuera de combate | fuera · evolución |
| 437 | `timerball` | Timer Ball | fuera de combate | fuera · Poké Ball |
| 438 | `toxicorb` | Toxic Orb | no modelado | M1h4 · curación/daño y soporte |
| 439 | `toxicplate` | Toxic Plate | no modelado | M1h2 · placa 1.2x |
| 440 | `tr00` | TR00 | fuera de combate | fuera · TR (disco técnico) |
| 441 | `tr01` | TR01 | fuera de combate | fuera · TR (disco técnico) |
| 442 | `tr02` | TR02 | fuera de combate | fuera · TR (disco técnico) |
| 443 | `tr03` | TR03 | fuera de combate | fuera · TR (disco técnico) |
| 444 | `tr04` | TR04 | fuera de combate | fuera · TR (disco técnico) |
| 445 | `tr05` | TR05 | fuera de combate | fuera · TR (disco técnico) |
| 446 | `tr06` | TR06 | fuera de combate | fuera · TR (disco técnico) |
| 447 | `tr07` | TR07 | fuera de combate | fuera · TR (disco técnico) |
| 448 | `tr08` | TR08 | fuera de combate | fuera · TR (disco técnico) |
| 449 | `tr09` | TR09 | fuera de combate | fuera · TR (disco técnico) |
| 450 | `tr10` | TR10 | fuera de combate | fuera · TR (disco técnico) |
| 451 | `tr11` | TR11 | fuera de combate | fuera · TR (disco técnico) |
| 452 | `tr12` | TR12 | fuera de combate | fuera · TR (disco técnico) |
| 453 | `tr13` | TR13 | fuera de combate | fuera · TR (disco técnico) |
| 454 | `tr14` | TR14 | fuera de combate | fuera · TR (disco técnico) |
| 455 | `tr15` | TR15 | fuera de combate | fuera · TR (disco técnico) |
| 456 | `tr16` | TR16 | fuera de combate | fuera · TR (disco técnico) |
| 457 | `tr17` | TR17 | fuera de combate | fuera · TR (disco técnico) |
| 458 | `tr18` | TR18 | fuera de combate | fuera · TR (disco técnico) |
| 459 | `tr19` | TR19 | fuera de combate | fuera · TR (disco técnico) |
| 460 | `tr20` | TR20 | fuera de combate | fuera · TR (disco técnico) |
| 461 | `tr21` | TR21 | fuera de combate | fuera · TR (disco técnico) |
| 462 | `tr22` | TR22 | fuera de combate | fuera · TR (disco técnico) |
| 463 | `tr23` | TR23 | fuera de combate | fuera · TR (disco técnico) |
| 464 | `tr24` | TR24 | fuera de combate | fuera · TR (disco técnico) |
| 465 | `tr25` | TR25 | fuera de combate | fuera · TR (disco técnico) |
| 466 | `tr26` | TR26 | fuera de combate | fuera · TR (disco técnico) |
| 467 | `tr27` | TR27 | fuera de combate | fuera · TR (disco técnico) |
| 468 | `tr28` | TR28 | fuera de combate | fuera · TR (disco técnico) |
| 469 | `tr29` | TR29 | fuera de combate | fuera · TR (disco técnico) |
| 470 | `tr30` | TR30 | fuera de combate | fuera · TR (disco técnico) |
| 471 | `tr31` | TR31 | fuera de combate | fuera · TR (disco técnico) |
| 472 | `tr32` | TR32 | fuera de combate | fuera · TR (disco técnico) |
| 473 | `tr33` | TR33 | fuera de combate | fuera · TR (disco técnico) |
| 474 | `tr34` | TR34 | fuera de combate | fuera · TR (disco técnico) |
| 475 | `tr35` | TR35 | fuera de combate | fuera · TR (disco técnico) |
| 476 | `tr36` | TR36 | fuera de combate | fuera · TR (disco técnico) |
| 477 | `tr37` | TR37 | fuera de combate | fuera · TR (disco técnico) |
| 478 | `tr38` | TR38 | fuera de combate | fuera · TR (disco técnico) |
| 479 | `tr39` | TR39 | fuera de combate | fuera · TR (disco técnico) |
| 480 | `tr40` | TR40 | fuera de combate | fuera · TR (disco técnico) |
| 481 | `tr41` | TR41 | fuera de combate | fuera · TR (disco técnico) |
| 482 | `tr42` | TR42 | fuera de combate | fuera · TR (disco técnico) |
| 483 | `tr43` | TR43 | fuera de combate | fuera · TR (disco técnico) |
| 484 | `tr44` | TR44 | fuera de combate | fuera · TR (disco técnico) |
| 485 | `tr45` | TR45 | fuera de combate | fuera · TR (disco técnico) |
| 486 | `tr46` | TR46 | fuera de combate | fuera · TR (disco técnico) |
| 487 | `tr47` | TR47 | fuera de combate | fuera · TR (disco técnico) |
| 488 | `tr48` | TR48 | fuera de combate | fuera · TR (disco técnico) |
| 489 | `tr49` | TR49 | fuera de combate | fuera · TR (disco técnico) |
| 490 | `tr50` | TR50 | fuera de combate | fuera · TR (disco técnico) |
| 491 | `tr51` | TR51 | fuera de combate | fuera · TR (disco técnico) |
| 492 | `tr52` | TR52 | fuera de combate | fuera · TR (disco técnico) |
| 493 | `tr53` | TR53 | fuera de combate | fuera · TR (disco técnico) |
| 494 | `tr54` | TR54 | fuera de combate | fuera · TR (disco técnico) |
| 495 | `tr55` | TR55 | fuera de combate | fuera · TR (disco técnico) |
| 496 | `tr56` | TR56 | fuera de combate | fuera · TR (disco técnico) |
| 497 | `tr57` | TR57 | fuera de combate | fuera · TR (disco técnico) |
| 498 | `tr58` | TR58 | fuera de combate | fuera · TR (disco técnico) |
| 499 | `tr59` | TR59 | fuera de combate | fuera · TR (disco técnico) |
| 500 | `tr60` | TR60 | fuera de combate | fuera · TR (disco técnico) |
| 501 | `tr61` | TR61 | fuera de combate | fuera · TR (disco técnico) |
| 502 | `tr62` | TR62 | fuera de combate | fuera · TR (disco técnico) |
| 503 | `tr63` | TR63 | fuera de combate | fuera · TR (disco técnico) |
| 504 | `tr64` | TR64 | fuera de combate | fuera · TR (disco técnico) |
| 505 | `tr65` | TR65 | fuera de combate | fuera · TR (disco técnico) |
| 506 | `tr66` | TR66 | fuera de combate | fuera · TR (disco técnico) |
| 507 | `tr67` | TR67 | fuera de combate | fuera · TR (disco técnico) |
| 508 | `tr68` | TR68 | fuera de combate | fuera · TR (disco técnico) |
| 509 | `tr69` | TR69 | fuera de combate | fuera · TR (disco técnico) |
| 510 | `tr70` | TR70 | fuera de combate | fuera · TR (disco técnico) |
| 511 | `tr71` | TR71 | fuera de combate | fuera · TR (disco técnico) |
| 512 | `tr72` | TR72 | fuera de combate | fuera · TR (disco técnico) |
| 513 | `tr73` | TR73 | fuera de combate | fuera · TR (disco técnico) |
| 514 | `tr74` | TR74 | fuera de combate | fuera · TR (disco técnico) |
| 515 | `tr75` | TR75 | fuera de combate | fuera · TR (disco técnico) |
| 516 | `tr76` | TR76 | fuera de combate | fuera · TR (disco técnico) |
| 517 | `tr77` | TR77 | fuera de combate | fuera · TR (disco técnico) |
| 518 | `tr78` | TR78 | fuera de combate | fuera · TR (disco técnico) |
| 519 | `tr79` | TR79 | fuera de combate | fuera · TR (disco técnico) |
| 520 | `tr80` | TR80 | fuera de combate | fuera · TR (disco técnico) |
| 521 | `tr81` | TR81 | fuera de combate | fuera · TR (disco técnico) |
| 522 | `tr82` | TR82 | fuera de combate | fuera · TR (disco técnico) |
| 523 | `tr83` | TR83 | fuera de combate | fuera · TR (disco técnico) |
| 524 | `tr84` | TR84 | fuera de combate | fuera · TR (disco técnico) |
| 525 | `tr85` | TR85 | fuera de combate | fuera · TR (disco técnico) |
| 526 | `tr86` | TR86 | fuera de combate | fuera · TR (disco técnico) |
| 527 | `tr87` | TR87 | fuera de combate | fuera · TR (disco técnico) |
| 528 | `tr88` | TR88 | fuera de combate | fuera · TR (disco técnico) |
| 529 | `tr89` | TR89 | fuera de combate | fuera · TR (disco técnico) |
| 530 | `tr90` | TR90 | fuera de combate | fuera · TR (disco técnico) |
| 531 | `tr91` | TR91 | fuera de combate | fuera · TR (disco técnico) |
| 532 | `tr92` | TR92 | fuera de combate | fuera · TR (disco técnico) |
| 533 | `tr93` | TR93 | fuera de combate | fuera · TR (disco técnico) |
| 534 | `tr94` | TR94 | fuera de combate | fuera · TR (disco técnico) |
| 535 | `tr95` | TR95 | fuera de combate | fuera · TR (disco técnico) |
| 536 | `tr96` | TR96 | fuera de combate | fuera · TR (disco técnico) |
| 537 | `tr97` | TR97 | fuera de combate | fuera · TR (disco técnico) |
| 538 | `tr98` | TR98 | fuera de combate | fuera · TR (disco técnico) |
| 539 | `tr99` | TR99 | fuera de combate | fuera · TR (disco técnico) |
| 540 | `twistedspoon` | Twisted Spoon | no modelado | M1h2 · cinta de tipo 1.2x |
| 541 | `tyranitarite` | Tyranitarite | fuera de combate | fuera · piedra Mega (Past) |
| 542 | `ultraball` | Ultra Ball | fuera de combate | fuera · Poké Ball |
| 543 | `ultranecroziumz` | Ultranecrozium Z | fuera de combate | fuera · cristal Z |
| 544 | `unremarkableteacup` | Unremarkable Teacup | fuera de combate | fuera · evolución |
| 545 | `upgrade` | Up-Grade | fuera de combate | fuera · evolución |
| 546 | `utilityumbrella` | Utility Umbrella | no modelado | M1h4 · curación/daño y soporte |
| 547 | `venusaurite` | Venusaurite | fuera de combate | fuera · piedra Mega (Past) |
| 548 | `victreebelite` | Victreebelite | fuera de combate | fuera · piedra Mega (Future) |
| 549 | `wacanberry` | Wacan Berry | no modelado | M1h2 · baya de resistencia |
| 550 | `watergem` | Water Gem | no modelado | M1h4 · gema (1.3x, un uso) |
| 551 | `wateriumz` | Waterium Z | fuera de combate | fuera · cristal Z |
| 552 | `watermemory` | Water Memory | fuera de combate | fuera · recuerdo Silvally |
| 553 | `waterstone` | Water Stone | fuera de combate | fuera · evolución |
| 554 | `watmelberry` | Watmel Berry | fuera de combate | fuera · baya Gen 2/3 antigua (Past) |
| 555 | `waveincense` | Wave Incense | no modelado | M1h2 · incienso 1.2x (Past) |
| 556 | `weaknesspolicy` | Weakness Policy | no modelado | M1h4 · reacción al golpe |
| 557 | `wellspringmask` | Wellspring Mask | no modelado | M1h2 · orbe/máscara/Soul Dew (especie, 1.2x) |
| 558 | `wepearberry` | Wepear Berry | fuera de combate | fuera · baya Gen 2/3 antigua (Past) |
| 559 | `whippeddream` | Whipped Dream | fuera de combate | fuera · evolución |
| 560 | `whiteherb` | White Herb | no modelado | M1h3 · hierba/soporte |
| 561 | `widelens` | Wide Lens | no modelado | M1h4 · potencia/precisión/crítico |
| 562 | `wikiberry` | Wiki Berry | no modelado | M1h3 · baya curativa |
| 563 | `wiseglasses` | Wise Glasses | no modelado | M1h4 · potencia/precisión/crítico |
| 564 | `yacheberry` | Yache Berry | no modelado | M1h2 · baya de resistencia |
| 565 | `zapplate` | Zap Plate | no modelado | M1h2 · placa 1.2x |
| 566 | `zeraorite` | Zeraorite | fuera de combate | fuera · piedra Mega (Future) |
| 567 | `zoomlens` | Zoom Lens | no modelado | M1h4 · potencia/precisión/crítico |
| 568 | `zygardite` | Zygardite | fuera de combate | fuera · piedra Mega (Future) |
| 569 | `berry` | Berry | fuera de combate | fuera · baya Gen 2/3 antigua (Past) |
| 570 | `berserkgene` | Berserk Gene | fuera de combate | fuera · Gen 2/3 antigua (Past) |
| 571 | `bitterberry` | Bitter Berry | fuera de combate | fuera · baya Gen 2/3 antigua (Past) |
| 572 | `burntberry` | Burnt Berry | fuera de combate | fuera · baya Gen 2/3 antigua (Past) |
| 573 | `goldberry` | Gold Berry | fuera de combate | fuera · baya Gen 2/3 antigua (Past) |
| 574 | `iceberry` | Ice Berry | fuera de combate | fuera · baya Gen 2/3 antigua (Past) |
| 575 | `mintberry` | Mint Berry | fuera de combate | fuera · baya Gen 2/3 antigua (Past) |
| 576 | `miracleberry` | Miracle Berry | fuera de combate | fuera · baya Gen 2/3 antigua (Past) |
| 577 | `mysteryberry` | Mystery Berry | fuera de combate | fuera · baya Gen 2/3 antigua (Past) |
| 578 | `pinkbow` | Pink Bow | fuera de combate | fuera · Gen 2/3 antigua (Past) |
| 579 | `polkadotbow` | Polkadot Bow | fuera de combate | fuera · Gen 2/3 antigua (Past) |
| 580 | `przcureberry` | PRZ Cure Berry | fuera de combate | fuera · baya Gen 2/3 antigua (Past) |
| 581 | `psncureberry` | PSN Cure Berry | fuera de combate | fuera · baya Gen 2/3 antigua (Past) |

---

## 3. Listas copiables por lote

Cada bloque es una lista de ids de `items.json` separada por espacios (lista para `split()`/copiar a una tabla C++ o a un script de datos).

### M1j+ · cambio/inhibición de habilidad — 1 (bloqueado (M1j+))

```text
abilityshield
```

### fuera · piedra Mega (Past) — 47 (fuera de combate)

```text
abomasite absolite aerodactylite aggronite alakazite altarianite ampharosite audinite banettite beedrillite blastoisinite blazikenite cameruptite charizarditex charizarditey diancite galladite garchompite gardevoirite gengarite glalitite gyaradosite heracronite houndoominite kangaskhanite latiasite latiosite lopunnite lucarionite manectite mawilite medichamite metagrossite mewtwonitex mewtwonitey pidgeotite pinsirite sablenite salamencite sceptilite scizorite sharpedonite slowbronite steelixite swampertite tyranitarite venusaurite
```

### fuera · piedra Mega (Future) — 45 (fuera de combate)

```text
absolitez barbaracite baxcalibrite chandelurite chesnaughtite chimechite clefablite crabominite darkranite delphoxite dragalgite dragoninite drampanite eelektrossite emboarite excadrite falinksite feraligite floettite froslassite garchompitez glimmoranite golisopite golurkite greninjite hawluchanite heatranite lucarionitez magearnite malamarite meganiumite meowsticite pyroarite raichunitex raichunitey scolipite scovillainite scraftinite skarmorite staraptite starminite tatsugirinite victreebelite zeraorite zygardite
```

### M1h4 · reacción al golpe — 8 (no modelado)

```text
absorbbulb cellbattery enigmaberry jabocaberry luminousmoss rowapberry snowball weaknesspolicy
```

### M1h2 · orbe/máscara/Soul Dew (especie, 1.2x) — 10 (no modelado)

```text
adamantcrystal adamantorb cornerstonemask griseouscore griseousorb hearthflamemask lustrousglobe lustrousorb souldew wellspringmask
```

### M1h4 · estado/velocidad/peso (opcional) — 13 (no modelado)

```text
adrenalineorb floatstone fullincense ironball laggingtail machobrace poweranklet powerband powerbelt powerbracer powerlens powerweight ringtarget
```

### M1h3 · baya curativa — 6 (no modelado)

```text
aguavberry figyberry iapapaberry magoberry oranberry wikiberry
```

### M1h4 · curación/daño y soporte — 12 (no modelado)

```text
airballoon bigroot blacksludge flameorb metronome protectivepads punchingglove shellbell stickybarb throatspray toxicorb utilityumbrella
```

### fuera · cristal Z — 35 (fuera de combate)

```text
aloraichiumz buginiumz darkiniumz decidiumz dragoniumz eeviumz electriumz fairiumz fightiniumz firiumz flyiniumz ghostiumz grassiumz groundiumz iciumz inciniumz kommoniumz lunaliumz lycaniumz marshadiumz mewniumz mimikiumz normaliumz pikaniumz pikashuniumz poisoniumz primariumz psychiumz rockiumz snorliumz solganiumz steeliumz tapuniumz ultranecroziumz wateriumz
```

### M1h3 · baya de stats — 9 (no modelado)

```text
apicotberry ganlonberry keeberry lansatberry liechiberry marangaberry petayaberry salacberry starfberry
```

### fuera · fósil — 15 (fuera de combate)

```text
armorfossil clawfossil coverfossil domefossil fossilizedbird fossilizeddino fossilizeddrake fossilizedfish helixfossil jawfossil oldamber plumefossil rootfossil sailfossil skullfossil
```

### M1h3 · baya de estado — 6 (no modelado)

```text
aspearberry cheriberry chestoberry pechaberry persimberry rawstberry
```

### M1h (modelado) — 12 (modelado)

```text
assaultvest choiceband choicescarf choicespecs eviolite expertbelt focussash leftovers lifeorb lumberry rockyhelmet sitrusberry
```

### fuera · evolución — 40 (fuera de combate)

```text
auspiciousarmor berrysweet chippedpot cloversweet crackedpot dawnstone dragonscale dubiousdisc duskstone electirizer firestone flowersweet galaricacuff galaricawreath icestone leafstone lovesweet magmarizer maliciousarmor masterpieceteacup metalalloy moonstone ovalstone prismscale protector reapercloth ribbonsweet sachet shinystone starsweet strawberrysweet sunstone sweetapple syrupyapple tartapple thunderstone unremarkableteacup upgrade waterstone whippeddream
```

### M1h2 · baya de resistencia — 18 (no modelado)

```text
babiriberry chartiberry chilanberry chopleberry cobaberry colburberry habanberry kasibberry kebiaberry occaberry passhoberry payapaberry rindoberry roseliberry shucaberry tangaberry wacanberry yacheberry
```

### fuera · Poké Ball — 28 (fuera de combate)

```text
beastball cherishball diveball dreamball duskball fastball friendball greatball healball heavyball levelball loveball lureball luxuryball masterball moonball nestball netball parkball pokeball premierball quickball repeatball safariball sportball strangeball timerball ultraball
```

### fuera · baya Gen 2/3 antigua (Past) — 24 (fuera de combate)

```text
belueberry blukberry cornnberry durinberry magostberry nanabberry nomelberry pamtreberry pinapberry rabutaberry razzberry spelonberry watmelberry wepearberry berry bitterberry burntberry goldberry iceberry mintberry miracleberry mysteryberry przcureberry psncureberry
```

### fuera · Gen 2/3 antigua (Past) — 4 (fuera de combate)

```text
berryjuice berserkgene pinkbow polkadotbow
```

### fuera · sin efecto en batalla — 7 (fuera de combate)

```text
bignugget bottlecap destinyknot goldbottlecap mail prettyfeather rarebone
```

### M1j+ · envoltorio parcial — 2 (bloqueado (M1j+))

```text
bindingband gripclaw
```

### M1h2 · cinta de tipo 1.2x — 18 (no modelado)

```text
blackbelt blackglasses charcoal dragonfang fairyfeather hardstone magnet metalcoat miracleseed mysticwater nevermeltice poisonbarb sharpbeak silkscarf silverpowder softsand spelltag twistedspoon
```

### fuera · forma/Primal — 4 (fuera de combate)

```text
blueorb redorb rustedshield rustedsword
```

### M1h4 · flinch/RNG/turno — 8 (no modelado)

```text
blunderpolicy custapberry focusband kingsrock loadeddice micleberry quickclaw razorfang
```

### M1j+ · habilidades Paradox — 1 (bloqueado (M1j+))

```text
boosterenergy
```

### M1h4 · potencia/precisión/crítico — 8 (no modelado)

```text
brightpowder laxincense muscleband razorclaw scopelens widelens wiseglasses zoomlens
```

### M1h4 · gema (1.3x, un uso) — 18 (no modelado)

```text
buggem darkgem dragongem electricgem fairygem fightinggem firegem flyinggem ghostgem grassgem groundgem icegem normalgem poisongem psychicgem rockgem steelgem watergem
```

### fuera · recuerdo Silvally — 17 (fuera de combate)

```text
bugmemory darkmemory dragonmemory electricmemory fairymemory fightingmemory firememory flyingmemory ghostmemory grassmemory groundmemory icememory poisonmemory psychicmemory rockmemory steelmemory watermemory
```

### fuera · drive Genesect — 4 (fuera de combate)

```text
burndrive chilldrive dousedrive shockdrive
```

### M1h3 · hierba/soporte — 5 (no modelado)

```text
clearamulet covertcloak mirrorherb safetygoggles whiteherb
```

### M1i (modelado) — 5 (modelado)

```text
damprock heatrock heavydutyboots icyrock smoothrock
```

### M1h5 · objeto de especie (×2 / +2 crit, opcional) — 9 (no modelado)

```text
deepseascale deepseatooth leek lightball luckypunch metalpowder quickpowder stick thickclub
```

### M1h2 · placa 1.2x — 17 (no modelado)

```text
dracoplate dreadplate earthplate fistplate flameplate icicleplate insectplate ironplate meadowplate mindplate pixieplate skyplate splashplate spookyplate stoneplate toxicplate zapplate
```

### M1j+ · cambio forzado — 3 (bloqueado (M1j+))

```text
ejectbutton ejectpack redcard
```

### M1j+ · terrenos — 5 (bloqueado (M1j+))

```text
electricseed grassyseed mistyseed psychicseed terrainextender
```

### fuera · baya de EVs (no comestible) — 6 (fuera de combate)

```text
grepaberry hondewberry kelpsyberry pomegberry qualotberry tamatoberry
```

### M1h3 · Leppa (PP) — 1 (no modelado)

```text
leppaberry
```

### M1j+ · pantallas (Light Clay) — 1 (bloqueado (M1j+))

```text
lightclay
```

### M1j+ · volátiles Taunt/Encore/Disable/Torment/Heal Block/Attract — 1 (bloqueado (M1j+))

```text
mentalherb
```

### M1h2 · incienso 1.2x (Past) — 5 (no modelado)

```text
oddincense rockincense roseincense seaincense waveincense
```

### M1j+ · movimientos de carga — 1 (bloqueado (M1j+))

```text
powerherb
```

### M1j+ · Trick Room — 1 (bloqueado (M1j+))

```text
roomservice
```

### M1j+ · atrapar/cambio — 1 (bloqueado (M1j+))

```text
shedshell
```

### fuera · TR (disco técnico) — 100 (fuera de combate)

```text
tr00 tr01 tr02 tr03 tr04 tr05 tr06 tr07 tr08 tr09 tr10 tr11 tr12 tr13 tr14 tr15 tr16 tr17 tr18 tr19 tr20 tr21 tr22 tr23 tr24 tr25 tr26 tr27 tr28 tr29 tr30 tr31 tr32 tr33 tr34 tr35 tr36 tr37 tr38 tr39 tr40 tr41 tr42 tr43 tr44 tr45 tr46 tr47 tr48 tr49 tr50 tr51 tr52 tr53 tr54 tr55 tr56 tr57 tr58 tr59 tr60 tr61 tr62 tr63 tr64 tr65 tr66 tr67 tr68 tr69 tr70 tr71 tr72 tr73 tr74 tr75 tr76 tr77 tr78 tr79 tr80 tr81 tr82 tr83 tr84 tr85 tr86 tr87 tr88 tr89 tr90 tr91 tr92 tr93 tr94 tr95 tr96 tr97 tr98 tr99
```

---

## 4. Semántica de eventos de Showdown 0.11.11 (referencia para el motor)

### 4.1 Orden de handlers dentro de un evento

`Battle.comparePriority(a, b)` ordena los handlers de un evento así (menor va primero):

1. `order` (p. ej. `onResidualOrder`; los que no tienen order van **al final**, valor 4294967296). Ojo: en `Residual` el orden **menor** se ejecuta antes (clima 1 → Shed Skin 5/3 → Restos 5/4 → psn/tox 9 → brn 10 → orbes/barba 28/3 → White/Mirror/Eject Pack 29 → Micle/resto sin order).
2. `priority` **de mayor a menor** (`onBasePowerPriority`, `onFractionalPriorityPriority`…).
3. `speed` del portador **de mayor a menor** (el más rápido primero; empate → `prng.shuffle`).
4. `subOrder` **de menor a mayor** (por tipo de efecto: Condition 2 < Weather/Format/Rule 5 < Ability 7 < Item 8). Por eso, a igualdad de prioridad y velocidad, **la habilidad se encadena antes que el objeto**.
5. `effectOrder` (orden de creación del efecto).

Consecuencias prácticas:

- En `BasePower` (prioridad alta primero): Technician 30 → Rivalry 24 → Punching Glove / Iron Fist / Reckless / Sheer… 23 → Tough Claws / Sand Force / Analytic / Supreme Overlord 21 → Sharpness / Mega Launcher / Strong Jaw / Flare Boost / Toxic Boost 19 → Dry Skin 17 → **Muscle Band / Wise Glasses 16** → **cintas / placas / inciensos / orbes / máscaras 15** → **gema (volátil `gem`) 0**.
- En `ModifyDamage`: atacante (`onModifyDamage`: Life Orb, Expert Belt, Metronome…) y defensor (`onSourceModifyDamage`: Multiscale, Filter, Solid Rock, Fluffy, **bayas de resistencia**) van en el **mismo evento**; a igualdad de prioridad (0) cuenta la velocidad (más rápido primero) y, a igualdad de velocidad, la habilidad antes que el objeto. Todos usan `chainModify` y el resultado se aplica **una vez** con `modify` al final del evento.
- En `ModifyAccuracy`: handlers del defensor (`onModifyAccuracy`: Bright Powder, Lax Incense, Sand Veil, Snow Cloak) y del atacante (`onSourceModifyAccuracy`: Wide Lens, Zoom Lens, Compound Eyes, Hustle) se encadenan en el mismo evento antes de multiplicar por etapas.
- **Empates de velocidad → OJO:** Showdown baraja los handlers empatados con el PRNG (`random(0,2)` y similares). Por eso las sondas y tests deben **evitar especies con la misma velocidad** (Mew 100 vs Charizard 100, Mew vs Mew, Snorlax vs Snorlax…); si no, la cola de RNG se llena de llamadas de desempate ajenas al objeto.

### 4.2 `chainModify` y `modify`

```js
chainModify(numerador, denominador = 1):
  previousMod = trunc(this.event.modifier * 4096)
  nextMod     = trunc(numerador * 4096 / denominador)
  event.modifier = (previousMod * nextMod + 2048 >> 12) / 4096

modify(valor, mod):
  modifier = trunc(mod * 4096)             // si mod es [num, den]: trunc(num*4096/den)
  return trunc((trunc(valor * modifier) + 2048 - 1) / 4096)
```

- El modificador acumulado del evento es un entero en unidades 4096 con redondeo `floor((a*b + 2048) / 4096)` (`ChainMod` del motor).
- `chainModify` es conmutativo para **dos** modificadores (`(a*b+2048)>>12`), pero con **3 o más** el orden de encadenado puede cambiar el resultado en 1 unidad. Para calcar a Showdown hay que respetar el orden de prioridad/subOrder de §4.1.
- `modify` es `ModifyDamage(value, mod)` del motor: `(value*mod + 2047) / 4096` (mitad hacia abajo).
- En `runEvent`, el `relayVar` numérico solo se pasa por `modify` si es **entero** (`relayVar === Math.abs(Math.floor(relayVar))`). Por eso en los golpes 2+ de `multiaccuracy` (p. ej. Triple Axel con 67,5 de precisión) los modificadores de `ModifyAccuracy` (Sand Veil, Snow Cloak, Wide Lens, Bright Powder) **se ignoran** si el resultado no es entero.

### 4.3 Eventos relevantes

| Evento | Quién lo invoca (Showdown) | Handlers de objeto (gen9) |
|---|---|---|
| `ModifyAtk/SpA/Def/SpD/Spe` | `getDamage` / `calculateStat` / `updateSpeed` | Choice Band/Specs/Scarf, Eviolite, Assault Vest, Light Ball, Thick Club, Deep Sea Tooth/Scale, Metal Powder, Quick Powder, Macho Brace/Power items/Iron Ball |
| `ModifyCritRatio` | `getDamage`: `runEvent("ModifyCritRatio", source, target, move, move.critRatio \|\| 0)` | Scope Lens, Razor Claw (+1), Lucky Punch/Stick/Leek (+2 con condición de especie), Focus Energy/Lansat (volátil +2), Super Luck (+1) |
| `BasePower` | `getDamage`: `runEvent("BasePower", source, target, move, basePower, true)` (incluye el `onBasePower` del propio movimiento) | cintas/placas/inciensos/orbes/máscaras, Muscle Band, Wise Glasses, Punching Glove, gema (volátil) |
| `TryPrimaryHit` | `spreadMoveHit` antes de calcular daño, tras precisión/inmunidad | Gemas (`onSourceTryPrimaryHit`) |
| `ModifySecondaries` | `secondaries()`: `runEvent("ModifySecondaries", target, source, moveData, moveData.secondaries.slice())` antes de tirar `random(100)` por secundario | Covert Cloak (filtra a `effect.self`), Shield Dust |
| `ModifyDamage` | `modifyDamage`: `runEvent("ModifyDamage", pokemon, target, move, baseDamage)` tras tipos y quemadura | Life Orb, Expert Belt, Metronome (objeto), y del defensor `onSourceModifyDamage`: bayas de resistencia (+ habilidades) |
| `Damage` (`onDamage`) | `spreadDamage` para **cada paquete de daño** (ataques, fijo, confusión, retroceso, quemadura, veneno, clima, casco, vidafera…) | Focus Band (¡siempre tira `random(10)`!), Focus Sash |
| `DamagingHit` | `spreadMoveHit` tras aplicar el daño de cada golpe (solo daño de movimiento) | Weakness Policy, Absorb Bulb, Cell Battery, Luminous Moss, Snowball, Jaboca/Rowap, Air Balloon (pop) |
| `Hit` | `runMoveEffects` tras daño/efectos del movimiento | Enigma Berry (`onHit`) |
| `AfterMoveSecondary` | `hitStepMoveHitLoop` tras el bucle de golpes, retroceso y un `Update` | Kee Berry, Maranga Berry, Eject Button, Red Card |
| `AfterMoveSecondarySelf` | `useMove` tras `trySpreadMoveHit` si el movimiento tuvo éxito | Life Orb (retroceso), Shell Bell (cura), Throat Spray |
| `AfterMove` | `runMove` tras `useMove` (y `AfterMoveSecondarySelf`) | White Herb, Mirror Herb, Eject Pack (`onAnyAfterMove`) |
| `Update` | `eachEvent("Update")`: switch-in, **tras cada golpe** de `hitStepMoveHitLoop`, tras retroceso, tras clima (`eachEvent("Weather")`), y **tras cada acción** de la cola (runAction) | Todas las bayas de `onUpdate` (Sitrus, Oran, Aguav/Wiki/Mago/Figy/Iapapa, Liechi…Starf, Cheri/Chesto/Pecha/Rawst/Aspear/Persim, Leppa, Lum, Mental Herb, Booster Energy) |
| `FractionalPriority` | `battle-queue.js` al construir las acciones del turno: `runEvent("FractionalPriority", pokemon, null, move, 0)` | Quick Claw y Custap (+0.1; prioridad -2), Lagging Tail/Full Incense (-0.1; prioridad 0) |
| `AfterBoost` | `boost()` al final, aunque no cambie etapas | Adrenaline Orb, Mirror Herb (`onFoeAfterBoost`), Eject Pack |
| `TryBoost` | `boost()` antes de aplicar | Clear Amulet (borra decrementos de otro), Hyper Cutter/Big Pecks/etc. |
| `Accuracy` | `hitStepAccuracy` tras etapas y antes de `randomChance(accuracy, 100)` | Micle Berry (volátil, `onSourceAccuracy`, chainModify 4915/4096) |
| `TryHit` | `hitStepTryHitEvent` (antes de inmunidad de tipo y precisión) | Safety Goggles (movimientos con `flags.powder`), habilidades de absorción |
| `Immunity` | `runStatusImmunity` / clima | Safety Goggles (`sandstorm`, `hail`, `powder`) |

### 4.4 Línea temporal (singles) que importa para los objetos

1. **Inicio del turno / cola:** se evalúa `FractionalPriority` para cada Pokémon que eligió movimiento (Quick Claw tira `random(5)`; Custap come baya sin RNG; Lagging Tail devuelve -0.1). Ocurre **antes** de ejecutar cambios y movimientos, y para **cualquier** movimiento (incluidos prioridad +1 y de estado; ver §5.6).
2. **Cambios voluntarios** (antes de los movimientos): al entrar se aplican trampas → habilidad de entrada → `Update` tras el lote de cambios (Baya Zidra y demás bayas de `onUpdate`).
3. **Acción de movimiento** (`useMove` → `trySpreadMoveHit`):
   - `TryHit` (habilidades de absorción, **Safety Goggles**) → inmunidad de tipo (Levitate, Ground de Air Balloon…) → `TryImmunity` (polvo natural) → **precisión** (`ModifyAccuracy` → etapas → `Accuracy` (Micle) → `randomChance(acc, 100)`; si falla, **Blunder Policy**) → protección.
   - **Bucle de golpes** (1 o N):
     - `TryPrimaryHit` → **gema** (consume y añade volátil `gem`).
     - `getDamage`: `ModifyCritRatio` → tirada de crítico → `BasePower` (ModifyMove de King's Rock ya se aplicó antes del bucle) → stats (`ModifyAtk/SpA/Def/SpD`) → fórmula → clima (`WeatherModifyDamage`, usa `defender.effectiveWeather()`) → crítico → randomizer → STAB → tipos → quemadura → `ModifyDamage` (**bayas de resistencia**, Life Orb, Expert Belt, Multiscale, Filter…).
     - **Focus Band** (evento `Damage`) → resta de PS → `DamagingHit` (Weakness Policy, Absorb Bulb, Cell Battery, Luminous Moss, Snowball, Jaboca/Rowap, pop de Air Balloon) → `Hit` (**Enigma**) → efectos primarios/`self` → `secondaries[]` (con `ModifySecondaries` de **Covert Cloak**; **King's Rock** añade una entrada) → Casco Dentado → **`Update`** (bayas de stats/curación/estado, Leppa, Lum).
   - Si el movimiento tiene retroceso: se aplica tras el bucle → **`Update`**.
   - **`AfterMoveSecondary`**: Kee/Maranga (y Eject Button/Red Card, fuera de alcance).
   - **`AfterMoveSecondarySelf`**: Life Orb, Shell Bell, Throat Spray.
   - **`AfterMove`**: White Herb, Mirror Herb.
4. **Fin de la acción en la cola:** `eachEvent("Update")` otra vez (cubre cambios de PS de `AfterMoveSecondarySelf`/`AfterMove`).
5. **Residual (`fieldEvent("Residual")`)**, por orden: clima (order 1; tras el evento `Weather` se llama `Update` en mitad del residual) → Shed Skin/Hydration (5/3) → Restos y **Black Sludge** (5/4) → psn/tox (9) → brn (10) → **Flame Orb / Toxic Orb / Sticky Barb** (28/3) → **White Herb / Mirror Herb / Eject Pack** (29) → **Micle Berry** (sin order: último). Al terminar el residual: `eachEvent("Update")` (bayas de `onUpdate`).
6. **Fin de turno:** se limpian `flinch`, `newlySwitched`, etc.

> En el motor actual (`CcBattle.cpp`): `TrySitrus` hace de `Update` simplificado (líneas 1144-1160) y se llama en los mismos puntos (tras trampas+habilidad de entrada, tras cada golpe, tras retroceso/autogolpe/Vidafera, tras clima y al final del residual). Para M1h3 hay que **generalizarlo a `RunUpdate()`** que recorra ambos activos **en orden de velocidad** y ejecute todos los handlers de `Update` (Sitrus y compañía). Para M1h2 las bayas de resistencia se consumen dentro de `CalcDamage` (ver §5.2), y para M1h4 aparecen `Update` adicionales tras acciones de estado (p. ej. Leppa al quedarse a 0 PP, o bayas de estado tras un movimiento de estado rival) que hoy no se llaman.

---

## 5. Detalle exacto por familia

Nota común: los números de línea de `CcBattle.cpp`/`CcBattle.h` son los del commit actual (`27826c4`).

### 5.1 Cintas de tipo, placas, inciensos, orbes, máscaras (M1h2) y gemas (M1h4)

#### 5.1.1 Cintas de tipo 1.2x — 18 objetos

Patrón Showdown (todos con `onBasePowerPriority: 15`):

```js
onBasePower(basePower, user, target, move) {
  if (move && move.type === "Fire") return this.chainModify([4915, 4096]);
}
```

- `4915/4096 = 1.19995…` (el juego lo llama 1.2x). Se encadena en `BasePower` con el resto de modificadores de potencia (habilidades, Muscle Band, gemas, movimientos) y se aplica **una vez** con `modify` sobre `basePower`.
- **No** es `onModifyDamage`: va en `BasePower`, antes de la fórmula del daño.

| Objeto | Tipo | Objeto | Tipo |
|---|---|---|---|
| `charcoal` | Fire | `spelltag` | Ghost |
| `mysticwater` | Water | `dragonfang` | Dragon |
| `magnet` | Electric | `metalcoat` | Steel |
| `miracleseed` | Grass | `twistedspoon` | Psychic |
| `nevermeltice` | Ice | `poisonbarb` | Poison |
| `blackbelt` | Fighting | `softsand` | Ground |
| `blackglasses` | Dark | `silkscarf` | Normal |
| `sharpbeak` | Flying | `fairyfeather` | Fairy |
| `hardstone` | Rock | `silverpowder` | Bug |

#### 5.1.2 Placas — 17 objetos (M1h2)

Mismo `onBasePower` con prioridad 15 (`chainModify([4915, 4096])`) y la misma condición `move.type === "<Tipo>"`. **La mejora 1.2x se aplica a CUALQUIER portador**, no solo a Arceus (verificado con Mew + Pixie Plate + Dazzling Gleam: 34 de daño frente a 28 sin placa). Lo que NO se modela es el cambio de tipo de Arceus/Juicio (`forcedForme: "Arceus-<Tipo>"`, `onPlate`, habilidad Multitype): el motor tiene especies fijas, así que la placa es simplemente una cinta de tipo más.

| Objeto | Tipo | Objeto | Tipo |
|---|---|---|---|
| `dracoplate` | Dragon | `mindplate` | Psychic |
| `dreadplate` | Dark | `pixieplate` | Fairy |
| `earthplate` | Ground | `skyplate` | Flying |
| `fistplate` | Fighting | `splashplate` | Water |
| `flameplate` | Fire | `spookyplate` | Ghost |
| `icicleplate` | Ice | `stoneplate` | Rock |
| `insectplate` | Bug | `toxicplate` | Poison |
| `ironplate` | Steel | `zapplate` | Electric |
| `meadowplate` | Grass | | |

(No existe placa de tipo Normal; los 17 cubren los otros 17 tipos.)

#### 5.1.3 Inciensos 1.2x — 5 objetos (M1h2, `Past`)

Mismas reglas (prioridad 15, 4915/4096): `seaincense` (Water), `waveincense` (Water), `rockincense` (Rock), `roseincense` (Grass), `oddincense` (Psychic). Son `Past` en gen9 pero están en `items.json`.

#### 5.1.4 Orbes, cristales y máscaras de especie — 10 objetos (M1h2)

`onBasePowerPriority: 15`, `chainModify([4915, 4096])` condicionado a especie y tipo:

| Objeto | Condición de especie (Showdown) | Tipos que potencia |
|---|---|---|
| `adamantorb`, `adamantcrystal` | `user.baseSpecies.num === 483` (Dialga / Dialga-Origin) | Steel, Dragon |
| `lustrousorb`, `lustrousglobe` | `user.baseSpecies.num === 484` (Palkia / Palkia-Origin) | Water, Dragon |
| `griseousorb`, `griseouscore` | `user.baseSpecies.num === 487` (Giratina / Giratina-Origin) | Ghost, Dragon |
| `souldew` | `user.baseSpecies.num === 380 \|\| 381` (Latias / Latios) | Psychic, Dragon |
| `wellspringmask` | `user.baseSpecies.name.startsWith("Ogerpon-Wellspring")` | Todos (cualquier tipo de ataque) |
| `hearthflamemask` | `user.baseSpecies.name.startsWith("Ogerpon-Hearthflame")` | Todos |
| `cornerstonemask` | `user.baseSpecies.name.startsWith("Ogerpon-Cornerstone")` | Todos |

- En `species.json` los `num` ya están (Dialga 483, Palkia 484, Giratina 487, Latias 380, Latios 381) y las formas comparten `num`; para las máscaras usar el `id` de especie (`ogerponwellspring`, `ogerponhearthflame`, `ogerponcornerstone`). Simplificación práctica del motor: `id == "dialga" || id == "dialgaorigin"`, etc.; si se decide usar `num`, ya está cargado en `SpeciesData::num`.
- `forcedForme` en Showdown se aplica en el **validador de equipos** (`team-validator.js`: si llevas la máscara, Ogerpon pasa a la forma correspondiente); en batalla el `onBasePower` de la máscara solo mira el nombre de la forma. En el motor, un Ogerpon con `speciesId = "ogerponwellspring"` y `itemId = "wellspringmask"` recibe el 1.2x; `"ogerpon"` (Teal) con máscara **no** (no hay cambio de forma).
- `souldew` en gen9 es 1.2x a Psychic/Dragon (no el ×1.5 de stats de gens antiguas).

#### 5.1.5 Gemas — 18 objetos (M1h4)

`normalgem` es legal; las otras 17 (`buggem`, `darkgem`, `dragongem`, `electricgem`, `fairygem`, `fightinggem`, `firegem`, `flyinggem`, `ghostgem`, `grassgem`, `groundgem`, `icegem`, `poisongem`, `psychicgem`, `rockgem`, `steelgem`, `watergem`) son `Past` pero su handler está en `items.js` gen9.

```js
isGem: true,
onSourceTryPrimaryHit(target, source, move) {
  if (target === source || move.category === "Status" || move.flags["pledgecombo"]) return;
  if (move.type === "Normal" && source.useItem()) { source.addVolatile("gem"); }
}
// volatile "gem" (duration 1):
onBasePower(basePower, user, target, move) { return this.chainModify([5325, 4096]); }
```

Comportamiento exacto (verificado):

- Se dispara en `TryPrimaryHit`, es decir, **después** de `TryHit` (inmunidades de habilidad), inmunidad de tipo y precisión; **antes** de calcular el daño. No se consume si el movimiento de estado, si el objetivo es inmune por tipo (Tackle a Fantasma: no se consume y no hay tiradas), si falla precisión, si protege, ni si `target === source`.
- Consume la gema (`useItem`) y añade el volátil `gem` al atacante; `onBasePower` del volátil tiene **prioridad 0** (se encadena **después** de cintas/placas 15, Muscle Band 16 y habilidades 17-30).
- El volátil dura hasta el **residual de ese turno** (duration 1), así que **potencia todos los golpes de un movimiento multigolpe**, aunque la gema solo se consuma en el primer golpe. Verificado con Mew + Normal Gem + Double Hit (no crítico, roll 15): 25 + 25 = 50 de daño (Snorlax 235→185) frente a 19 + 19 = 38 sin gema (235→197); el log muestra `Gem Boost` en ambos golpes.
- Multiplicador exacto `5325/4096` (1.30005…), no 5324.
- `Normal Gem` + Tackle no crítico: 235→184 (51 daño) frente a 235→213 (22) sin gema.

#### 5.1.6 Orden en `CalcDamage` y goldens

Orden correcto de `bpMod` (de mayor a menor prioridad; todos `chainModify` en el mismo evento `BasePower` y un solo `modify` al final):

1. Technician (30)
2. **Punching Glove (23)** ← entra aquí, antes de Tough Claws
3. Tough Claws (21) / Sand Force (21) (y en el futuro Iron Fist 23, Sharpness 19…)
4. Dry Skin (17) (del defensor; `runEvent("BasePower", source, target…)` también recoge `onSourceBasePower` del defensor)
5. **Muscle Band / Wise Glasses (16)**
6. **Cintas / placas / inciensos / orbes / máscaras (15)**
7. **Gema volátil (0)**

El orden actual del motor (`Technician → Tough Claws → Sand Force → Dry Skin`, líneas 258-262) es compatible con lo anterior; solo hay que insertar Punching Glove **después** de Technician y antes de Tough Claws, y los objetos 16/15 después de Dry Skin. Con 2 modificadores el orden no altera el resultado (`chainMod` es simétrico); con 3+ sí puede cambiar en 1 unidad, de ahí la importancia de respetar la tabla.

Goldens reales (no crítico, roll 15, sin secundarios; cola `[0,1,15(,99)]`):

| Escenario | Atacante → Defensor | Daño | Vida final del defensor |
|---|---|---:|---|
| `charcoal_ft` / `noitem_ft` | Charizard Flamethrower → Snorlax (235) | 61 / 51 | 174 / 184 |
| `scizor_tech_metalcoat` | Scizor (Technician) Metal Coat Bullet Punch → Snorlax | 72 | 163 |
| `scizor_tech_noitem` | Scizor (Technician) Bullet Punch → Snorlax | 60 | 175 |
| `scizor_notech_metalcoat` | Scizor (Swarm) Metal Coat Bullet Punch → Snorlax | 49 | 186 |
| `scizor_notech_noitem` | Scizor (Swarm) Bullet Punch → Snorlax | 42 | 193 |
| `scizor_tech_muscleband` | Scizor (Technician) Muscle Band Bullet Punch → Snorlax | 67 | 168 |
| `pixieplate_gleam` / `noitem_gleam` | Mew Dazzling Gleam → Snorlax | 34 / 28 | 201 / 207 |
| `muscleband_tackle` / `noitem_tackle` | Mew Tackle → Snorlax | 24 / 22 | 211 / 213 |
| `wiseglasses_psychic` / `noitem_psychic` | Mew Psychic → Snorlax | 52 / 48 | 183 / 187 |
| `normalgem_doublehit_nocrit` / `nogem_…` | Mew Double Hit → Snorlax | 25+25 / 19+19 | 185 / 197 |

---

### 5.2 Bayas de resistencia (M1h2) y Enigma Berry (M1h4)

#### 5.2.1 Bayas de resistencia — 18 objetos

```js
isBerry: true, naturalGift: {basePower: 80, type: "<Tipo>"}, fling: {basePower: 10},
onSourceModifyDamage(damage, source, target, move) {
  if (move.type === "<Tipo>" && target.getMoveHitData(move).typeMod > 0) {
    const hitSub = target.volatiles["substitute"] && !move.flags["bypasssub"] && !(move.infiltrates && this.gen >= 6);
    if (hitSub) return;
    if (target.eatItem()) { this.add("-enditem", target, this.effect, "[weaken]"); return this.chainModify(0.5); }
  }
}
onEat() {}
```

| Baya | Tipo | ¿Exige supereficaz? |
|---|---|---|
| `occaberry` | Fire | Sí |
| `passhoberry` | Water | Sí |
| `wacanberry` | Electric | Sí |
| `rindoberry` | Grass | Sí |
| `yacheberry` | Ice | Sí |
| `chopleberry` | Fighting | Sí |
| `kebiaberry` | Poison | Sí |
| `shucaberry` | Ground | Sí |
| `cobaberry` | Flying | Sí |
| `payapaberry` | Psychic | Sí |
| `tangaberry` | Bug | Sí |
| `chartiberry` | Rock | Sí |
| `kasibberry` | Ghost | Sí |
| `habanberry` | Dragon | Sí |
| `colburberry` | Dark | Sí |
| `babiriberry` | Steel | Sí |
| `roseliberry` | Fairy | Sí |
| **`chilanberry`** | **Normal** | **NO** (basta `move.type === "Normal"`) |

Puntos exactos (todos verificados con Showdown):

- **Cuándo se dispara:** en `ModifyDamage` (evento final, tras tipos y quemadura), como `onSourceModifyDamage` del **defensor**. No es `onBasePower` ni `onModifyDamage` del atacante.
- **Condición:** `move.type === <tipo>` y `typeMod > 0`, es decir, **multiplicador neto de tipos > 1** (`typeEff > 1.0` en el motor). No basta con que un tipo del defensor sea débil: p. ej. un movimiento Hielo contra un Water/Ground (0.5 × 2 = 1.0 → typeMod 0) **no** activa Yache. Chilan es la excepción: solo mira el tipo Normal, aunque sea neutro o resistido (contra Roca/Acero sí se consume; solo no aplica si el movimiento ni siquiera llega a `ModifyDamage`, p. ej. inmunidad Fantasma).
- **Consumo:** `eatItem()` dentro del cálculo, **solo si el daño se está calculando de verdad** (el golpe pasó precisión/inmunidad/protección). La baya se consume en el **primer golpe** que cumpla; en multigolpe los golpes siguientes ya no la tienen → **solo ese golpe se reduce a la mitad**.
  - Golden `yache_2hits`: Mew Icicle Spear (2 golpes, sin crítico roll 15) vs Dragonite 166 PS: sin Yache 44+44 = 88 → 78 PS; con Yache 22+44 = 66 → 100 PS (primer golpe a la mitad, baya consumida, segundo golpe completo).
- **Daño fijo:** los movimientos con `damage` (Seismic Toss, Dragon Rage, Super Fang…) salen de `getDamage` **antes** de `modifyDamage`; **nunca** activan ni consumen baya de resistencia ni Enigma. Golden `chilan_seismictoss`: Mew Seismic Toss vs Snorlax con Chilan → 185/235, Chilan intacta.
- **Crítico:** sí se combina (el crítico se aplica antes en `modifyDamage`; la baya encadena 2048 sobre el daño ya crítico). `occa_crit` (Charizard Flamethrower crítico vs Scizor Occa) consume la baya y reduce el daño a la mitad.
- **Movimientos de estado:** no pasan por `ModifyDamage` → no activan.
- **RNG:** ninguno.
- **Encadenado con otros modificadores:** `chainModify(0.5)` en el mismo evento `ModifyDamage` que Life Orb/Expert Belt (atacante) y Multiscale/Filter/Solid Rock/Fluffy (defensor). Con 2 modificadores el resultado no depende del orden; con 3+ no es potencia de dos y sí puede variar 1 punto: Showdown ordena por velocidad (más rápido primero) y, a igualdad, **habilidad antes que objeto** (subOrder 7 < 8). En el motor, `finalMod` (líneas 310-324) ya encadena habilidad defensiva → objeto atacante; añadir la baya del defensor como `ChainMod(finalMod, 2048)` cuando proceda (y consumirla) da el mismo número en todos los casos de 2 modificadores.
- **Implementación en el motor:** `CalcDamage` recibe `const BattlePokemon& defender` (línea 224); para consumir la baya hay que pasarlo mutable (`BattlePokemon&`) o devolver/avisar el consumo al llamador (`ResolveAction`), y consumir **antes** de aplicar el daño para que un KO con la baya gastada no la deje puesta. No se dispara en la rama de daño fijo (líneas 1396-1473).
- **Interacciones no modeladas:** Unnerve (no modelado: en Showdown impediría comer la baya), Pickpocket/Sticky Hold/Trick/Knock Off (fuera), Substitute (no modelado; el código de Showdown evita activarla si el golpe va al sustituto).
- **Goldens:** `occa_ok`: Charizard Flamethrower (no crit, roll 15) vs Scizor 145 PS con Occa → 11 PS (134 de daño); sin Occa cae a 0 (≥145). `occa_neutral`: vs Snorlax (Fuego neutro) con Occa → no se consume (con `[0,1,15,99]` Snorlax 184/235, Occa intacta). `chilan` vs Tackle neutro: reduce a la mitad y se consume (vs crítico: Snorlax 235→216 con Chilan frente a 235→196 sin ella).

#### 5.2.2 Enigma Berry (M1h4)

```js
onHit(target, source, move) { if (move && target.getMoveHitData(move).typeMod > 0) { if (target.eatItem()) this.heal(target.baseMaxhp / 4); } }
onTryEatItem(item, pokemon) { if (!this.runEvent("TryHeal", pokemon, null, this.effect, pokemon.baseMaxhp / 4)) return false; }
```

- Se dispara en el evento `Hit`, **después** del daño del golpe (y después de `DamagingHit`), no durante `ModifyDamage`.
- Condición: `typeMod > 0` (supereficaz neto). No se dispara con neutros/resistidos, ni con daño fijo (el `typeMod` de un movimiento de daño fijo no se calcula: verificado con Seismic Toss (Fighting) contra Snorlax Normal débil a Lucha → Enigma NO se consume).
- Cura `floor(maxHP/4)` con mínimo 1 (vía `heal`), con tope en PS máximos; consume la baya. Si el portador cae con el golpe, `eatItem` falla (`!hp`) → no se consume ni cura (verificado: Mew L5 26 PS cae a 0 y conserva la baya).
- En multigolpe se dispara por golpe (`onHit` va en `spreadMoveHit` de cada golpe) y se consume en el primero supereficaz.
- RNG: ninguno. Sin interacción con Big Root (su `onTryHeal` solo afecta a `drain/leechseed/ingrain/aquaring/strengthsap`).
- Goldens: `enigma_slowbro`: Mew Shadow Ball (roll 15, sin crítico, sin caída de SpD) vs Slowbro 170 PS → 96 PS (74 de daño) → come Enigma y cura 42 (170/4) → **138 PS**. `enigma_slowbro_not`: Water Gun (resistido) → 161 PS y Enigma intacta.

---

### 5.3 Bayas de stats, curación, estado y Leppa (M1h3)

#### 5.3.1 Regla general de `onUpdate` y umbrales

Todas estas bayas usan `onUpdate(pokemon)` (se comprueban en cada `Update`, ver §4.4). Umbrales exactos de Showdown (división real de JS sobre enteros; equivalen a división entera del motor):

- **Mitad:** `pokemon.hp <= pokemon.maxhp / 2` ⇔ `hp <= maxHp / 2` (entero). Verificado con Snorlax 235 PS: **117 sí come, 118 no** (Oran y Sitrus).
- **Cuarto:** `pokemon.hp <= pokemon.maxhp / 4` ⇔ `hp <= maxHp / 4` (entero). Verificado con Snorlax 235 PS: **58 sí, 59 no** (Liechi, Aguav, Micle, Custap).
- Las condiciones con `Gluttony` (`hp <= maxhp/2 && hasAbility("gluttony") && abilityState.gluttony`) no aplican: Gluttony no está modelado (se ignora).
- Comer una baya es `eatItem()`: el objeto se vacía, se emite el evento (`Heal`/`Boost`/`StatusCured` en el motor; en Showdown `-enditem ... [eat]`), y **no hay tirada de RNG** salvo las indicadas (confusión de bayas curativas, `Starf`).
- Orden dentro de `Update`: `eachEvent("Update")` recorre los activos **por velocidad (más rápido primero)**. Si ambos comen baya en el mismo `Update`, el rápido primero.
- Un Pokémon que cae (`hp == 0`) antes del `Update` no come baya (ya documentado para Zidra; aplica a todas).

#### 5.3.2 Bayas de stats — 9 objetos

| Objeto | Condición además de `hp <= maxHp/4` | `onEat` | RNG |
|---|---|---|---|
| `liechiberry` | — | `boost({atk: 1})` | — |
| `ganlonberry` | — | `boost({def: 1})` | — |
| `salacberry` | — | `boost({spe: 1})` | — |
| `petayaberry` | — | `boost({spa: 1})` | — |
| `apicotberry` | — | `boost({spd: 1})` | — |
| `lansatberry` | — | `addVolatile("focusenergy")` (+2 a `ModifyCritRatio`; persiste hasta cambiar) | — |
| `starfberry` | — | elige una stat al azar entre las que estén a < +6 y le da **+2** (tope +6) | `sample(stats)` = `random(len(stats))` |
| `keeberry` | `onAfterMoveSecondary`: golpe **físico** recibido | `boost({def: 1})` | — |
| `marangaberry` | `onAfterMoveSecondary`: golpe **especial** recibido | `boost({spd: 1})` | — |

Detalles verificados:

- **Liechi:** Snorlax 235 PS; 4 Seismic Toss (50) → 35 PS; en el `Update` del 4º golpe come Liechi y sube Atk +1 (queda 35/235, `atk: 1`, objeto vacío). A 58 PS también come; a 59 no.
- **Lansat:** añade el volátil `focusenergy` con `onModifyCritRatio: critRatio + 2`. Verificado: tras comer, Tackle de Snorlax tira crítico con **`random(2)`** (critRatio 1 + 2 = 3 → tabla `[0,24,8,2,1]` → 2), en vez de `random(24)`. Si se implementa, es natural modelar también el movimiento Focus Energy con el mismo volátil (hoy es no-op en el motor).
- **Starf:** construye la lista recorriendo `pokemon.boosts` en orden de inserción: **`[atk, def, spa, spd, spe]`** (excluye accuracy/evasion) y solo añade las que estén a `< 6`.
  - Si la lista está vacía (todo a +6): no consume RNG, la baya **sí se consume** y no sube nada.
  - Si no: `random(len)` elige índice; aplica +2 con tope +6 (si la elegida está a +5, solo sube +1).
  - Verificado: con stats a 0, `random(5)` (raw 0 → Atk +2; raw 1 → Def +2). Los índices 2, 3 y 4 corresponden a SpA, SpD y Spe en ese orden.
- **Kee / Maranga:** NO son `onUpdate`; son `onAfterMoveSecondary`, que corre **una vez por movimiento** después del bucle de golpes, retroceso y un `Update`, y antes de `AfterMoveSecondarySelf` y `AfterMove`:
  - Kee: `if (move.category === "Physical") { if (move.id === "present" && move.heal) return; target.eatItem(); }` → +1 Def.
  - Maranga: `if (move.category === "Special") target.eatItem();` → +1 SpD.
  - Verificado: Bullet Seed (2 golpes físicos) vs Snorlax Kee → **un solo +1 Def** y baya consumida al final del movimiento (no por golpe). Golpe especial con Kee no la activa; físico con Maranga tampoco; movimiento de estado (Growl) no la activa. Si el portador cae con el golpe, `eatItem` falla (`!hp`) → no se consume ni sube.
  - En el motor: el orden real de Showdown es `Update` tras el retroceso (o tras el último golpe si no hay retroceso) → `AfterMoveSecondary` (Kee/Maranga) → `AfterMoveSecondarySelf` (Vidafera, Shell Bell, Throat Spray) → `AfterMove` (White Herb, Mirror Herb). En `CcBattle.cpp` eso equivale a comprobar Kee/Maranga entre el bloque de retroceso (líneas 1685-1726) y el de Vidafera (líneas 1729-1751), una sola vez por movimiento con éxito. `AfterMoveSecondary` corre también con daño fijo (Seismic Toss es Physical y Night Shade Special: si el objetivo sobrevive, Kee/Maranga se activan).

#### 5.3.3 Bayas curativas — 6 objetos

| Objeto | Umbral | Cura | Efecto extra |
|---|---|---|---|
| `oranberry` | `hp <= maxHp/2` | **10 PS** (fijo, con tope) | — |
| `aguavberry` | `hp <= maxHp/4` | `floor(maxHp/3)` mín 1 | confusión si naturaleza `minus === "spd"` |
| `wikiberry` | `hp <= maxHp/4` | `floor(maxHp/3)` mín 1 | confusión si `minus === "spa"` |
| `magoberry` | `hp <= maxHp/4` | `floor(maxHp/3)` mín 1 | confusión si `minus === "spe"` |
| `figyberry` | `hp <= maxHp/4` | `floor(maxHp/3)` mín 1 | confusión si `minus === "atk"` |
| `iapapaberry` | `hp <= maxHp/4` | `floor(maxHp/3)` mín 1 | confusión si `minus === "def"` |

Código Showdown (Aguav; análogo para las otras 4):

```js
onUpdate(pokemon) { if (pokemon.hp <= pokemon.maxhp / 4 || ...gluttony...) pokemon.eatItem(); }
onTryEatItem(item, pokemon) { if (!this.runEvent("TryHeal", pokemon, null, this.effect, pokemon.baseMaxhp / 3)) return false; }
onEat(pokemon) { this.heal(pokemon.baseMaxhp / 3); if (pokemon.getNature().minus === "spd") pokemon.addVolatile("confusion"); }
```

- **La confusión por naturaleza SÍ está activa en Showdown 0.11.11 gen9** (comprobado en batalla real, no es solo un texto de descripción): `addVolatile("confusion")` tras curar, lo que consume `Random(2,6)` (2..5 turnos) y puede hacer que el Pokémon se golpee a sí mismo **en su propia acción de ese mismo turno** si el `Update` ocurrió tras la acción del rival.
  - `figy_modest` (Modest −Atk): Seismic Toss deja a Snorlax en 35; Update → come Figy, cura 78 (235/3 → 113 PS), Random(2,6)=2 → confusión; luego Snorlax usa Splash en el mismo turno: `time--` (1), `randomChance(33,100)` con raw 0 → se golpea (autogolpe 26) → 87 PS. Cola real: `[100,0]` (Seismic Toss), `[2,6,0,2]` (confusión), `[100,0]` (33 %), `[16,0]` (daño de confusión).
  - **Own Tempo** bloquea `addVolatile("confusion")` **sin consumir `Random(2,6)`**: `figy_modest_owntempo` cura igual (35→113) y Snorlax actúa normal; no hay llamada `[2,6]`.
  - Si ya está confundido, `addVolatile` falla y no se vuelve a tirar `Random(2,6)`.
  - Naturaleza neutra o sin `minus` coincidente: no confunde (`figy_serious`: 35→113 sin confusión ni RNG).
  - Correspondencia de naturalezas (`natures.json`): `atk`: bold, calm, modest, timid; `def`: gentle, hasty, lonely, mild; `spa`: adamant, careful, impish, jolly; `spd`: lax, naive, naughty, rash; `spe`: brave, quiet, relaxed, sassy.
- Curación con `heal(baseMaxhp/3)`: `trunc` (floor) y mínimo 1 si el resultado es ≤1; tope en `maxHp`. Snorlax 235 → 78.
- `oranberry`: cura 10 aunque `maxHp/2` sea 117; verificado 117→127 (come) y 118 no come. Sirve también tras daño residual, trampas, etc. (cualquier `Update`).
- En el motor: todas se resuelven en `RunUpdate(side)` (sustituto de `TrySitrus`). La confusión debe aplicar `ApplyVolatileConfusion(side)` (ya consume `Random(2,6)` y respeta Own Tempo, línea 1118) y, si se quiere paridad de eventos, el autogolpe posterior ya está implementado en `ResolveAction` (líneas 1222-1251) y llama a `TrySitrus` → `RunUpdate`.

#### 5.3.4 Bayas de estado — 6 objetos

| Objeto | `onUpdate` comprueba | `onEat` |
|---|---|---|
| `cheriberry` | `status === "par"` | `cureStatus()` (si sigue par) |
| `chestoberry` | `status === "slp"` | `cureStatus()` (si sigue dormido) |
| `pechaberry` | `status === "psn" \|\| "tox"` | `cureStatus()` |
| `rawstberry` | `status === "brn"` | `cureStatus()` |
| `aspearberry` | `status === "frz"` | `cureStatus()` |
| `persimberry` | `volatiles["confusion"]` | `removeVolatile("confusion")` (+ `confusionTime = 0`) |

- Son **`onUpdate`**, no instantáneas como Baya Ziuela (`onAfterSetStatus` + `onUpdate`). En la práctica, si el rival (más rápido) inflige el estado con su acción, el `Update` posterior a esa acción come la baya y cura **antes de que el portador intente moverse ese mismo turno**. Verificado con:
  - `cheri_twave`: Mew Thunder Wave (acc `[100,0]`, 90 %) → Snorlax `par` → Update: come Cheri y se cura → Snorlax usa Tackle ese mismo turno; llamadas `[100,0]`,`[100,0]`,`[24,0]`,`[16,0]` (la segunda `[100]` es la precisión de Tackle; **no** hay `random(4)` de parálisis total).
  - `chesto_spore`: Spore (`[100,0]`, duración de sueño `[2,5,0]`=2) → come Chesto → Snorlax ataca ese mismo turno.
  - `persim_confuse`: Confuse Ray (`[100,0]`, duración `[2,6,0]`=2) → come Persim y se quita la confusión → Snorlax ataca sin chequear confusión.
  - `rawst_wisp`: Will-O-Wisp (85 %, `[100,0]`) → brn → come Rawst → Snorlax ataca.
  - `pecha_toxic`: Toxic (90 %, `[100,0]`) → tox → come Pecha → Snorlax ataca.
  - `aspear_icebeam`: Ice Beam (daño + secundario `[100,0]` de congelación) → frz → come Aspear → Snorlax ataca.
- El RNG de la inflicción original **ya se consumió** antes de curar (p. ej. `Random(2,5)` del sueño, `Random(2,6)` de la confusión); la baya no tira nada.
- **Implicación para el motor:** hoy `TrySitrus` solo se llama en puntos concretos; si un movimiento de estado rival duerme/paraliza/quema/confunde/envenena al portador, hace falta un `RunUpdate` **al final de cada acción** (o al menos tras aplicar estado/confusión y tras el movimiento rival) para que la baya cure antes de la siguiente acción. El `Update` de Showdown tras cada acción de la cola (línea 2340 de `battle.js`) es el punto natural: un `RunUpdate()` al final de `ResolveAction` y tras el bucle de golpes/retroceso.

#### 5.3.5 Leppa Berry

```js
onUpdate(pokemon) { if (!pokemon.hp) return; if (pokemon.moveSlots.some(m => m.pp === 0)) pokemon.eatItem(); }
onEat(pokemon) {
  const slot = moveSlots.find(m => m.pp === 0) || moveSlots.find(m => m.pp < m.maxpp);
  if (!slot) return;
  slot.pp = Math.min(slot.pp + 10, slot.maxpp);   // 20 con Ripen (no modelado)
}
```

- Se come en el primer `Update` en el que alguna ranura tenga PP a 0 (p. ej. tras gastar el último PP en un movimiento, en el `Update` de la acción; también tras entrar si ya tenía 0 PP). Restaura 10 PP (o hasta `maxpp`) a la primera ranura con 0 PP (o, si no hay, la primera con PP < maxPP). Sin RNG. Si está debilitado, no.
- En el motor: `BattlePokemon.pp[4]` y `MoveData.pp`; añadir al `RunUpdate`.

---

### 5.4 Hierbas y objetos de soporte (M1h3d)

#### 5.4.1 White Herb (`whiteherb`)

```js
onStart(pokemon) { ... recoge boosts < 0 en effectState.boosts ...; if (ready) useItem(); }
onAnySwitchIn / onAnyAfterMove / onResidual(order 29) -> llama a onStart
onUse(pokemon) { pokemon.setBoost(effectState.boosts); this.add("-clearnegativeboost", pokemon, "[silent]"); }
```

- Efecto: si alguna etapa (incluidas accuracy/evasion) está **negativa**, consume el objeto y **pone a 0 todas las etapas negativas** (las positivas se conservan; suma, no reinicia todo).
- Momentos de disparo (todos comprobados):
  1. **Al entrar** (`onStart`/`onAnySwitchIn`): líder inicial con Intimidate rival (se consume y Atk vuelve a 0 antes del turno 1); al cambiar a Snorlax si hay una **Sticky Web** en su lado (baja Spe −1 → White Herb la restaura a 0 y se consume en el mismo switch-in); al entrar mientras el rival tiene un Pokémon con Intimidate activo (no dispara nada porque Intimidate moderno solo salta al entrar su portador); si el rival **cambia a** un Intimidate (Arcanine) con Snorlax White Herb ya activo: Intimidate baja Atk −1 y White Herb restaura y se consume **en la fase de cambio**, antes de que Snorlax ataque ese turno (verificado: Tackle de Snorlax hace 30 con White Herb frente a 21 sin él: Arcanine 165→135 vs 165→144).
  2. **Tras cualquier movimiento** (`onAnyAfterMove`): si el usuario baja sus propias etapas (Close Combat, Overheat, Superpower, Scale Shot, Draining Kiss…), o el rival las baja con un movimiento o secundario (Growl, Rock Tomb, Shadow Ball…), White Herb restaura y se consume al terminar ese movimiento, antes de la siguiente acción. Verificado `whiteherb_cc` (Close Combat: −1 Def/−1 SpD → White Herb → 0/0, consumido), `whiteherb_growl` (Growl rival → restaura antes del Tackle de Snorlax) y `wh_overheat` (T1 Overheat → restaura SpA; T2 Overheat sin hierba → SpA −2).
  3. **Residual order 29** (al final, antes de Micle): por si alguna bajada ocurriera en residual (p. ej. no modelado).
- Sin RNG. No se consume si no hay ninguna etapa negativa (p. ej. tras Swords Dance, o si las etapas ya estaban a 0).
- En el motor: comprobar tras cada `ApplyBoosts` con `sourceSide`/efectos y en `SwitchIn` (después de trampas y habilidad de entrada, o dentro del flujo de entrada). Ojo con `onAnyAfterMove`: se dispara al final del movimiento **de cualquiera de los dos**, no solo del portador. Implementación práctica: función `TryWhiteHerb(side)` llamada (a) al final del lote de entrada de cada cambio (después de trampas+habilidad, antes de que el rival mueva), y (b) tras resolver cada movimiento (después de `AfterMoveSecondarySelf`/`AfterMove`).

#### 5.4.2 Mirror Herb (`mirrorherb`)

```js
onFoeAfterBoost(boost, target, source, effect) {
  if (effect?.name === "Opportunist" || effect?.name === "Mirror Herb") return;
  ... for i in boost: if (boost[i] > 0) { effectState.boosts[i] += boost[i]; effectState.ready = true; }
}
onAnyAfterMove / onAnySwitchIn / onResidual(order 29) { if (ready) useItem(); }
onUse(pokemon) { this.boost(effectState.boosts, pokemon); }
```

- **Acumula** las subidas **positivas** que haga el **rival** (cualquier stat, incluidas accuracy/evasion; `onFoeAfterBoost` se dispara con `boost()` sobre el rival, con `boost[i] > 0`). No copia bajadas, ni sus propias subidas, ni efectos de otro Mirror Herb/Opportunist.
- **Cuándo se consume:** al terminar el movimiento en que el rival subió algo (`onAnyAfterMove` se dispara tras la acción del rival, antes de que el portador actúe), o en residual 29 si la subida ocurrió de otra forma; `onAnySwitchIn` cubre subidas durante la entrada. Consumido, aplica todas las subidas acumuladas al portador con `boost()` normal (topes +6; si el portador ya está a +6, la baya **se consume igualmente** y el log muestra `+0`; verificado `mirror_cap`: Snorlax +6 Atk, rival usa Swords Dance → `-enditem Mirror Herb`, `-boost Snorlax atk 0`).
- Verificado: Swords Dance rival → Snorlax +2 Atk y objeto consumido; Dragon Dance → +1 Atk/+1 Spe; Nasty Plot → +2 SpA; **Power-Up Punch** y **Flame Charge** (secundario `self` del rival) → copia +1 Atk / +1 Spe tras el golpe; **Curse propio** de Snorlax → NO se copia ni consume; Growl rival (bajada) → NO; Sticky Web en el propio lado → NO.
- RNG: ninguno (las tiradas del movimiento del rival no cambian).
- En el motor: añadir a `BattlePokemon` un mapa/array `mirrorHerbBoosts[BoostCount]` y un flag `mirrorHerbReady` (o similar). Tras cualquier `ApplyBoosts` sobre un Pokémon rival con `itemId == "mirrorherb"`, acumular los deltas positivos; luego `TryMirrorHerb(side)` en los mismos puntos que White Herb (final del movimiento de cualquiera de los dos y residual 29). Al consumir: aplicar etapas al portador respetando topes.

#### 5.4.3 Covert Cloak (`covertcloak`)

```js
onModifySecondaries(secondaries) { return secondaries.filter((effect) => !!effect.self); }
```

- **Todo** lo que sea un «secundario» (`move.secondaries[]`, que en Showdown incluye el `secondary` único convertido a array) y **no tenga `self`** queda anulado contra el portador. No hay tirada de `Random(100)` para los secundarios filtrados: **la cola de RNG cambia** (en el motor, `runSecondaries` debe saltarse la entrada **sin** llamar a `rng.Random(100)`).
- Qué bloquea: flinch, estados (brn/par/psn/tox/slp/frz), confusión, bajadas de stats por secundario (p. ej. Rock Tomb es `secondary:{chance:100,boosts:{spe:-1}}`, Shadow Ball, Crunch…), y el flinch añadido por **King's Rock / Razor Fang** (`onModifyMove` añade un secundario `{chance:10, volatileStatus:"flinch"}` sin `self` → filtrado, sin tirada).
- Qué **no** bloquea:
  - Secundarios que llevan `self` (aunque solo tengan `self`): Flame Charge (+1 Spe), Power-Up Punch (+1 Atk), Rapid Spin (+1 Spe), Ancient Power (+1 a todo), Diamond Storm (`self` de nivel superior es aparte; su `secondary:{}` vacío sí se filtra), etc. **Se conservan y se tiran igual** (`Random(100)` consumido; verificado `cloak_flamecharge`: llamadas `[100,0],[24,1],[16,15],[100,0]`, +1 Spe al atacante).
  - Efectos primarios del movimiento (estado primario, `boosts` del movimiento si los hay, daño, retroceso, drenaje), `self` de nivel superior (Close Combat, Overheat, Diamond Storm) y efectos `onHit`/habilidades.
- Verificado: `cloak_rockslide2`: Rock Slide contra Snorlax con Covert Cloak → solo `[100,0]` (acc), `[24,1]` (crit), `[16,15]` (daño); **no** hay `[100]` de flinch y Snorlax no retrocede; sin capa (`nocloak_rockslide2`) sí hay `[100,0]` y flinchea. `cloak_kingsrock_firepunch`: Fire Punch de Mew con King's Rock contra Covert Cloak → sin ninguna tirada de secundario (ni quemadura ni flinch). `dispersión`: con `secondary:{}` vacío (Stone Axe) contra capa no se tira la vacía.
- En el motor: en `runSecondaries` (líneas 1513-1536), si `def.itemId == "covertcloak"`, saltar `sec` sin `selfBoosts` (no vacío) sin tirar `Random(100)`. Ojo: `SecondaryData` actual solo guarda `selfBoosts`; los movimientos con `self` en el secundario lo tienen en `selfBoosts` (el build_data copia `secondary.self.boosts` a `selfBoosts`? Verificar en `CcData.cpp`: `sec.selfBoosts` se lee de `self.boosts` dentro de `secondary`/`secondaries`; sí). Un secundario con `self` y además efecto al objetivo (no existe en los datos actuales de gen9: los 20 con `self` solo tienen `self`) se conservaría entero; no hay casos hoy.

#### 5.4.4 Safety Goggles (`safetygoggles`)

```js
onImmunity(type, pokemon) { if (type === "sandstorm" || type === "hail" || type === "powder") return false; }
onTryHit(pokemon, source, move) {
  if (move.flags["powder"] && pokemon !== source && this.dex.getImmunity("powder", pokemon)) {
    this.add("-activate", pokemon, "item: Safety Goggles", move.name); return null;
  }
}
```

- **Movimientos de polvo** (`flags.powder` en `moves.json`: `cottonspore`, `magicpowder`, `poisonpowder`, `powder`, `ragepowder`, `sleeppowder`, `spore`, `stunspore`): inmunidad en `TryHit`, **antes de la inmunidad de tipo y de la precisión** → **no consume RNG** y no hay tirada de precisión. Verificado `goggles_spore`: Mew Spore contra Snorlax Safety Goggles → `-activate`, sin llamadas de RNG, Snorlax no duerme.
- **Daño de arena/granizo:** inmune al tick de `sandstorm` y `hail` (no al de nieve, que no daña). Verificado `goggles_sand`: en arena Mew pierde 10 (175→165) y Snorlax con gafas no pierde nada (235).
- No protege de otros movimientos de estado (Thunder Wave, Will-O-Wisp…), ni de tormentas de arena con habilidades (Sand Force/Sand Veil etc. son aparte), ni de polvo si el usuario es el propio objetivo (`pokemon !== source`).
- En el motor: (1) añadir `flags.powder` a `MoveData` (ya está en `moves.json`); (2) en `ResolveAction`, junto al bloque `onTryHit` de habilidades (líneas 1287-1340, antes de inmunidad de tipo y precisión), si `OnTryHitTargetsFoe(mv.target)` y `def.itemId == "safetygoggles"` y `mv.powder` y no es objetivo propio → `Failed "itemimmune"` (texto/evento a elección) y return sin RNG; (3) en `ApplyEndOfTurn` el tick de arena/granizo ya comprueba inmunidades: añadir `p.itemId == "safetygoggles"` a la condición de inmune (y a `WeatherAbilityTick` no afecta); (4) el `Update` de bayas no cambia.

#### 5.4.5 Clear Amulet (`clearamulet`)

```js
onTryBoost(boost, target, source, effect) {
  if (source && target === source) return;               // bajadas propias: NO las bloquea
  let showMsg = false;
  for (i in boost) if (boost[i] < 0) { delete boost[i]; showMsg = true; }
  if (showMsg && !effect.secondaries && effect.id !== "octolock") this.add("-fail", target, "unboost", "[from] item: Clear Amulet", ...);
}
```

- Bloquea **todas** las bajadas de etapas infligidas por **otro** Pokémon (o por el rival):
  - Intimidate rival (al entrar o al cambiar el rival a un Intimidate): no baja Atk (verificado `amulet_intimidate`, `amulet_intimidate_switch`, `adrenaline` con Clear Amulet no aplica).
  - Movimientos de estado (Growl, Screech…): se borran los deltas negativos; si el movimiento no hizo nada más, se queda sin efecto y **cuenta como movimiento fallido** (log de Showdown: `move failed because it did nothing`; útil para Stomping Tantrum/Temper Flare).
  - Secundarios con bajada (Rock Tomb, Shadow Ball, Crunch…): el secundario se tira igual (`Random(100)` consumido: `amulet_shadowball_drop` llama `[100,0],[24,1],[16,15],[100,0]`) pero la etapa no baja (Blastoise 125/154, SpD 0).
  - **Sticky Web**: la trampa llama `boost({spe:-1}, pokemon, pokemon.side.foe.active[0], move)` con `source` = activo rival → Clear Amulet **bloquea la bajada de Velocidad de Sticky Web** (verificado `amulet_web`: Snorlax entra con Web en su lado y queda Spe 0, objeto intacto; log `-fail Snorlax unboost [from] item: Clear Amulet`).
  - No bloquea: bajadas **autoinfligidas** (Close Combat, Overheat, Superpower, Scale Shot, Curse, Shell Smash; verificado `amulet_closecombat`: Def −1/SpD −1), ni daño/estados, ni `boost()` con `source = null` (en Showdown `if (source && ...)`; no hay casos modelados con source null salvo efectos propios).
  - No evita que Contrary (M1j+) convierta bajadas en subidas (fuera de alcance).
- En el motor: `ApplyBoosts(targetSide, boosts, moveId, sourceSide)` (líneas 1083-1116) recibe `sourceSide`. Si `target.itemId == "clearamulet"` y `sourceSide != targetSide` (y `sourceSide >= 0`), ignorar entradas con `delta < 0` (y no emitir `Boost`/`BoostFailed` para ellas, o emitir `BoostFailed`? Showdown emite `-fail unboost` y el movimiento puede fallar por «no effect»; en el motor: si todas las entradas se bloquean y no hubo otro efecto, `didSomething=false` → `Failed "noeffect"`, que es lo que ya hace `ResolveAction` con movimientos de estado). Ojo con `ApplyIntimidate` (llama a `ApplyBoosts(foe, drop, "", side)` con `sourceSide=side` del intimidante → bloqueado correctamente) y con `Sticky Web` (`ApplyEntryHazards` pasa `1 - side` → bloqueado) y con `ApplyBoosts` de secundarios (`runSecondary` pasa `side` del atacante → bloqueado). Las llamadas con `sourceSide == targetSide` (self drops, `self.boosts`, `selfBoost`, Curse, etc.) siguen aplicándose.

---

### 5.5 Precisión, crítico y potencia (M1h4)

#### 5.5.1 Muscle Band / Wise Glasses

- `muscleband`: `onBasePowerPriority: 16`; si `move.category === "Physical"` → `chainModify([4505, 4096])`.
- `wiseglasses`: ídem para `"Special"`.
- `4505/4096 = 1.09985…` (1.1x nominal). Prioridad 16: se encadena **después** de habilidades (17-30) y **antes** de las cintas (15). Goldens: Mew Tackle 22→24 (Snorlax 213→211); Mew Psychic 48→52 (187→183).

#### 5.5.2 Crítico: Scope Lens, Razor Claw, Lucky Punch, Stick, Leek, Lansat/Focus Energy

| Objeto | Handler | Efecto |
|---|---|---|
| `scopelens`, `razorclaw` | `onModifyCritRatio: critRatio => critRatio + 1` | +1 etapa de crítico |
| `luckypunch` | `if (user.baseSpecies.name === "Chansey") return critRatio + 2` | +2 solo Chansey (no Blissey); `Past` |
| `stick` | `if (toID(user.baseSpecies.baseSpecies) === "farfetchd") return critRatio + 2` | +2 Farfetch'd (la condición de Showdown usa `baseSpecies.baseSpecies`, así que también aplica a Farfetch'd-Galar); `Past` |
| `leek` | `if (["farfetchd","sirfetchd"].includes(toID(user.baseSpecies.baseSpecies))) return critRatio + 2` | +2 Farfetch'd, Farfetch'd-Galar y Sirfetch'd; `Past` |
| Lansat Berry / Focus Energy | volátil `focusenergy`: `onModifyCritRatio: critRatio => critRatio + 2` | +2 mientras esté activo (se pierde al cambiar) |

- `critRatio = clamp(move.critRatio + bonificaciones, 0, 4)` y tabla gen 7+: `[0, 24, 8, 2, 1]`. Los movimientos normales tienen `critRatio = 1` (1/24); los de alta probabilidad (Stone Edge, Slash…) `2` (1/8). Con `willCrit` definido no hay tirada (Frost Breath, etc.).
- La tirada es `randomChance(1, critMult[critRatio])` = `Random(critMult) < 1`; con ratio 4 (`critMult = 1`) se llama igualmente a `Random(1)` (consume tirada; en `ScriptedRng` del motor también consume un valor de la cola).
- Goldens: `scopelens_tackle_crit`: Mew Scope Lens Tackle vs Snorlax → llamada `[8,0]` (raw 0 critica) → 33 de daño (235→202); `scopelens_tackle_nocrit`: `[8,1]` no critica → 22 (235→213). `lansat_crit1`: tras comer Lansat, Tackle de Snorlax tira `[2,0]` → crítico.
- En el motor: función `CritRatio(attacker)` = `mv.critRatio` + (scopelens/razorclaw 1, luckypunch/stick/leek 2 con condición de especie, focusEnergy/Lansat 2), clamp 0..4, y usar la tabla ya existente (líneas 1569-1573). Sustituir el `mv.critRatio` fijo por este cálculo.

#### 5.5.3 Precisión: Wide Lens, Zoom Lens, Bright Powder, Lax Incense (y Micle)

```js
// atacante:
widelens.onSourceModifyAccuracy   = (accuracy) => { if (typeof accuracy === "number") return this.chainModify([4505, 4096]); }
zoomlens.onSourceModifyAccuracy   = (accuracy, target) => { if (typeof accuracy === "number" && !this.queue.willMove(target)) return this.chainModify([4915, 4096]); }
// defensor:
brightpowder.onModifyAccuracy     = (accuracy) => { if (typeof accuracy !== "number") return; return this.chainModify([3686, 4096]); }
laxincense.onModifyAccuracy       = idéntico a brightpowder
```

- **Orden exacto en `hitStepAccuracy`:**
  1. `accuracy = move.accuracy` (puede ser `true`).
  2. `accuracy = runEvent("ModifyAccuracy", target, pokemon, move, accuracy)`: se encadenan en el mismo evento los `onModifyAccuracy` del **defensor** (Bright Powder/Lax Incense 3686, Sand Veil/Snow Cloak 3277) y los `onSourceModifyAccuracy` del **atacante** (Wide Lens 4505, Zoom Lens 4915), y se aplica **un solo `modify`** al valor entero. Todos los handlers devuelven `undefined` si `typeof accuracy !== "number"` (p. ej. movimientos de precisión `true`), así que no hacen nada.
  3. Multiplicador por etapas de precisión/evasión (`AccuracyAfterStages`, truncando).
  4. Comprobaciones de acierto garantizado (`alwaysHit`, Toxic de Veneno en gen 8+, objetivo propio con estado).
  5. `accuracy = runEvent("Accuracy", target, pokemon, move, accuracy)`: aquí entra **Micle Berry** (`onSourceAccuracy`, multiplica el valor numérico por 4915/4096 y consume el volátil aunque luego se falle). Este paso ocurre **después** de las etapas, no antes.
  6. `if (accuracy !== true && !randomChance(accuracy, 100))` → fallo (`Miss`), y si el portador lleva **Blunder Policy** se dispara aquí.
- En `multiaccuracy` (golpes 2+ de Population Bomb / Triple Kick / Triple Axel): la precisión se calcula como `float` con la tabla por etapas (`MultiAccuracyPerHit`), luego se llama a `ModifyAccuracy` (pero **solo se aplica `modify` si el float es entero**, por la regla de `runEvent`), luego a `Accuracy` (Micle) y a `randomChance(accuracy, 100)`. Es decir, Wide Lens/Bright Powder/Sand Veil/Snow Cloak se ignoran en golpes cuyo valor con la tabla no es entero (p. ej. 90 con evasión +1 = 67,5), exactamente igual que ya hace el motor con Sand Veil/Snow Cloak (`AccuracyAbilityModify`, líneas 1543-1560).
- **Zoom Lens**: «si el portador se mueve después que su objetivo» = `!this.queue.willMove(target)`. En el motor, al inicio de `ResolveAction` del atacante, el objetivo ya no tiene movimiento pendiente si `pendingMove[foe] == false` (ya movió o se cambió en la fase de cambios); si `pendingMove[foe] == true`, el objetivo moverá después y Zoom Lens **no** aplica.
- **Modificadores numéricos verificados (Hydro Pump 80):**
  - Wide Lens: 80 → **88** (`[100,null,87]` acierta, `[100,null,88]` falla).
  - Bright Powder / Lax Incense: 80 → **72** (raw 71 acierta, 72 falla).
  - Wide Lens + Bright Powder: `chainModify(4505,3686)` = 4054 → `modify(80,4054)` = **79** (raw 78 acierta, 79 falla; verificado `widelens_vs_bright` / `..._miss`).
  - Zoom Lens (moviendo segundo): 80 → **96** (95 acierta, 96 falla). Moviendo primero (Mew Zoom Lens vs Snorlax): 80 → **80** (raw 80 falla).
- En el motor: sustituir `AccuracyAbilityModify(def, accBase, weather)` (línea 1372) por una función que encadene en un solo modificador: Sand Veil/Snow Cloak (defensor) + Bright Powder/Lax Incense (defensor) + Wide Lens/Zoom Lens (atacante) con `ChainMod`, y aplique `ModifyDamage(accBase, mod)` una vez. Para golpes 2+ de multiaccuracy, aplicar la misma cadena solo si el valor es entero. Micle va en el paso 5 (después de etapas), no en `ModifyAccuracy`.

#### 5.5.4 Bayas y objetos de «un solo uso» de precisión/velocidad: Micle, Blunder Policy

- **Micle Berry** (`micleberry`): ver §5.3.1 para umbral. `onResidual` **sin `onResidualOrder`** → se ejecuta **el último** del residual (después de White Herb/Eject Pack 29 y después del daño de estado): si `hp <= maxHp/4`, come la baya y añade el volátil `micleberry` (duration 2). En el siguiente chequeo de precisión (`Accuracy`, paso 5 de §5.5.3), si el movimiento no es OHKO y la precisión es numérica: consume el volátil y `chainModify([4915, 4096])` (1.2x). Verificado: Thunder (70) → **84** (raw 83 acierta, 84 falla); si falla, el volátil también se consume (`-enditem Snorlax|Micle Berry` en el log de miss). Si el movimiento no tiene precisión numérica (p. ej. estado propio) no se dispara ni consume.
  - En el motor: el volátil `micleberry` (booleano `micleBerryActive` en `BattlePokemon`, se limpia al cambiar) se consume en el paso de `Accuracy` tras etapas; el `onResidual` va al final de `ApplyEndOfTurn` (después de `RunUpdate`/antes del cierre).
- **Blunder Policy** (`blunderpolicy`): `battle-actions.js` `hitStepAccuracy`, tras fallar la tirada de precisión: `if (!move.ohko && pokemon.hasItem("blunderpolicy") && pokemon.useItem()) boost({spe: 2}, pokemon);`. Se consume → +2 Velocidad. Solo en fallo de la tirada de precisión del primer chequeo: **no** con inmunidad de tipo/habilidad, ni protección, ni fallo de golpes posteriores de multiaccuracy, ni movimientos OHKO. Verificado: `blunder_miss` (Hydro Pump raw 99) → llamada `[100,99]`, +2 Spe, objeto consumido; `blunder_immune` (Thunder Wave vs Sandshrew) → sin consumo ni RNG.
  - En el motor: en la rama de fallo de precisión (líneas 1380-1389) tras emitir `Miss`: si `att.itemId=="blunderpolicy"` → vaciar ítem, `ApplyBoosts(side, {spe:+2}, "", side)` (o directo; envía evento Boost con moveId "" y texto del objeto), sin RNG adicional.

---

### 5.6 Flinch, RNG y orden de turno (M1h4)

#### 5.6.1 King's Rock / Razor Fang (`kingsrock`, `razorfang`)

```js
onModifyMove(move) {
  if (move.category !== "Status") {
    if (!move.secondaries) move.secondaries = [];
    for (const secondary of move.secondaries) if (secondary.volatileStatus === "flinch") return;
    move.secondaries.push({ chance: 10, volatileStatus: "flinch" });
  }
}
```

- Se ejecuta en `ModifyMove`, antes del bucle de golpes y de `getDamage`. Añade un secundario de **10 % de flinch** a **cualquier movimiento dañino** (Physical/Special) que **no tenga ya** un secundario con `volatileStatus === "flinch"`.
- Implicaciones verificadas:
  - Con un movimiento que ya flinch (Iron Head 30 %): no añade nada; sigue habiendo **una sola** tirada de secundario (`[100,0]` tras crítico/daño).
  - Con un movimiento con otro secundario (Fire Punch 10 % brn): quedan **dos** tiradas, en orden: primero el secundario original (brn) y luego el flinch añadido (`[100, burn]`, `[100, flinch]`). `kingsrock_fp_both` (raw 0,0) aplica quemadura y flinch; `kingsrock_fp_flinch` (99,0) solo flinch; el objetivo flinchea (`cant Snorlax flinch`) aunque tenga el flinch de la tirada final.
  - Con `secondary: {}` vacío (Stone Axe, Ceaseless Edge, Diamond Storm — Showdown los representa con `secondaries:[{}]`): la entrada vacía **sigue tirando su `Random(100)`** (no aplica nada) y además se tira el flinch añadido → dos tiradas (`kingsrock_stoneaxe`: `[100,99]`,`[100,99]`). Con Covert Cloak, la vacía y la de flinch se filtran → cero tiradas.
  - En **multigolpe** (Bullet Seed 2 golpes): el flinch añadido tira `Random(100)` **por golpe**, intercalado tras el daño de cada golpe (`[100 acc],[20 count],[24 crit],[16 dmg],[100 flinch],[24 crit],[16 dmg],[100 flinch]`; verificado `kingsrock_bulletseed`). Si cualquier golpe marca flinch, el objetivo flinchea.
  - En **daño fijo** (Seismic Toss, Physical): también se añade y se tira el flinch (`KR seismic`: `[100 acc],[100 flinch raw 0]` → `cant Snorlax flinch`), porque el bucle de secundarios corre igual tras el daño fijo.
  - En movimientos de **estado** (Growl): no añade nada ni tira secundario (`[100 acc]` solo).
  - Con **Covert Cloak** en el objetivo: el secundario añadido se filtra (sin tirada) y no hay flinch (`cloak_kingsrock_firepunch`: solo `[100],[24],[16]`).
- En el motor: calcular una lista efectiva de secundarios por golpe: si `att.itemId` es `kingsrock`/`razorfang` y el movimiento es dañino y ningún `sec.volatileStatus == "flinch"` (ni en `secondaries` ni en `secondary`), añadir dinámicamente `{chance:10, volatileStatus:"flinch"}` **al final**. Si el defensor lleva `covertcloak`, filtrar los que no tengan `selfBoosts` antes de tirar. Mantener el orden: `self` de nivel superior (Random(100)) → secundarios originales → flinch añadido. Ojo con la rama de daño fijo (líneas 1396-1473), que hoy no ejecuta `runSecondaries`: debe hacerlo para King's Rock (y para el estado primario no aplica, pero el flinch sí).

#### 5.6.2 Loaded Dice (`loadeddice`)

```js
onModifyMove(move) { if (move.multiaccuracy) delete move.multiaccuracy; }
// battle-actions.js hitStepMoveHitLoop:
let targetHits = move.multihit || 1;
if (Array.isArray(targetHits)) {
  if (targetHits[0] === 2 && targetHits[1] === 5) {
    targetHits = this.battle.sample([2,2,2,2,2,2,2,3,3,3,3,3,3,3,4,4,4,5,5,5]);   // random(20)
    if (targetHits < 4 && pokemon.hasItem("loadeddice")) targetHits = 5 - this.battle.random(2);
  } else { targetHits = this.battle.random(targetHits[0], targetHits[1] + 1); }
}
if (targetHits === 10 && pokemon.hasItem("loadeddice")) targetHits -= this.battle.random(7);
```

- **Movimientos 2–5 golpes:** se sigue tirando **`Random(20)`** y mapeando (`<7`→2, `<14`→3, `<17`→4, si no 5). **Solo si el resultado es < 4** (2 o 3; raw < 14) se tira además **`Random(2)`**: `hits = 5 - Random(2)` (raw 0→5, raw 1→4). Si el muestreo ya dio 4 o 5 (raw ≥ 14), **no** hay segunda tirada y se queda con 4/5.
  - Verificado (`Bullet Seed`): cola `[0 acc, 0 sample, 0 extra]` → 5 golpes (daño 5×14=70, Snorlax 235→165); `[0, 13, 1]` → 4 golpes (235→179); `[0, 14]` → 4 golpes y **solo** `[100 acc]`, `[20,14]` (sin `[2]`).
- **Population Bomb** (`multihit: 10`, `multiaccuracy: true`): al borrar `multiaccuracy`, todos los golpes aciertan si acierta el primero (solo la tirada de precisión inicial); `targetHits = 10 - Random(7)` → 4..10 golpes. Verificado: `[0 acc, 3]` → 7 golpes (daño 7×11=77, 235→158); `[0, 6]` → 4 golpes (235→191). Sin Loaded Dice, cada golpe tras el primero tira su propia precisión (`[100]` con el valor numérico de la tabla) además de crítico y daño.
- **Triple Kick / Triple Axel** (`multihit: 3`, `multiaccuracy: true`): al borrar `multiaccuracy` hay **una sola** tirada de precisión y luego los 3 golpes (20, 40, 60 BP) con sus críticos/daños. Verificado `ld_axel`: `[100 acc]` + 3×(crítico,daño) → 6+22+33 = 61 de daño (235→169).
- No afecta a movimientos de 2 golpes fijos (Double Hit, Double Kick, Dragon Darts…): siguen con su número fijo y sin tirada de conteo. No afecta a la precisión de la primera tirada.
- En el motor: (1) `MoveData` necesita `multiaccuracy` (ya lo tiene) y `multihitMin/Max`; (2) al resolver número de golpes (líneas 1497-1507): si `att.itemId == "loadeddice"`, aplicar la regla anterior (y para `hits == 10` → `10 - rng.Random(7)`); (3) la condición de `multiaccuracy` (línea 1543) debe desactivarse si `att.itemId == "loadeddice"`.

#### 5.6.3 Focus Band (`focusband`)

```js
onDamage(damage, target, source, effect) {
  if (this.randomChance(1, 10) && damage >= target.hp && effect && effect.effectType === "Move") {
    this.add("-activate", target, "item: Focus Band");
    return target.hp - 1;
  }
}
```

- Se dispara en el evento **`Damage`** de `spreadDamage`, es decir, para **cada paquete de daño** que recibe el portador: golpes de ataque (uno por golpe en multigolpe), daño fijo (Seismic Toss…), **autogolpe de confusión** (su `activeMove` tiene `effectType:"Move"`), y también daño indirecto (quemadura/veneno/clima/... y retrocesos como Casco Dentado/Vidafera si el portador los recibe) — en estos últimos `effect.effectType` no es `"Move"` y **no puede salvar**, pero **la tirada `random(10)` se consume igual**.
- **La tirada va primero** en el `&&`: se consume `Random(10)` siempre que el portador reciba un paquete de daño, aunque el daño sea pequeño o no letal (verificado: Tackle de 22 a Snorlax 235 gasta `[10,0]`; cada tick de quemadura residual gasta `[10]`; el autogolpe de confusión gasta `[10]`).
- Si `raw == 0` y `damage >= hp` y el efecto es un movimiento: devuelve `hp - 1` → el Pokémon sobrevive con **1 PS**. No se consume. Si ya está a 1 PS, `hp - 1 = 0` → el daño se reduce a 0 y **sigue vivo a 1 PS** (verificado `fb_1hp_multihit`: Bullet Seed 2 golpes con raw 0,0 → `-activate Focus Band` dos veces, Snorlax sobrevive a 1).
- Verificado `fb_lethal_survive`: Snorlax Focus Band 35 PS, Seismic Toss 50 → llamadas `[100,0]` (precisión), `[10,0]` → `-activate Focus Band`, queda 1/235. Con `[10,1]` → cae a 0 (`fb_lethal_fail`).
- En el motor (hoy `CalcDamage`/rama de daño no conocen Focus Band): hay que centralizar la aplicación de daño de movimiento (`ApplyDamageToDefender`): tras calcular el daño final y antes de restar PS, si `def.itemId=="focusband"`: `int roll = rng.Random(10); if (roll == 0 && dmg >= def.hp) { dmg = def.hp - 1; /* evento/flag activate */ }`. Para paridad completa de RNG, hacer lo mismo (solo la tirada `Random(10)`, sin salvar) en `IndirectDamage` y en los ticks de estado/clima/retrocesos cuando el objetivo tenga Focus Band. Afecta a daño fijo y al bucle multigolpe (por golpe).

#### 5.6.4 Quick Claw, Custap Berry, Lagging Tail y Full Incense (prioridad fraccionaria)

```js
quickclaw.onFractionalPriority = (priority, pokemon, target, move) => {
  if (priority <= 0 && this.randomChance(1, 5)) { this.add("-activate", pokemon, "item: Quick Claw"); return 0.1; }
};
// onFractionalPriorityPriority: -2
custapberry.onFractionalPriority = (priority, pokemon, target, move) => {
  if (priority <= 0 && (pokemon.hp <= pokemon.maxhp / 4 || ...gluttony...)) {
    if (pokemon.eatItem()) { this.add("-activate", pokemon, "item: Custap Berry", "[consumed]"); return 0.1; }
  }
};
// onFractionalPriorityPriority: -2
laggingtail.onFractionalPriority = () => -0.1;      // fullincense igual; prioridad 0
```

- Se evalúa en `battle-queue.js` al construir la acción de movimiento del turno (`runEvent("FractionalPriority", pokemon, null, move, 0)`), **antes** de ejecutar cambios y movimientos. El `priority` que recibe el handler es el `relayVar` del evento, que empieza en **0** — **no** la prioridad del movimiento. Por eso en Showdown 0.11.11 `priority <= 0` es siempre cierto y:
  - **Quick Claw tira `Random(5)`** (`randomChance(1,5)` ⇒ raw 0 activa) para **cualquier** movimiento elegido: también Quick Attack (+1) o Swords Dance (estado); verificado `qc_quickattack` (`[5,0]` + `-activate` + Quick Attack primero) y `qc_status` (`[5,0]` + Swords Dance). El +0.1 se suma a la prioridad del movimiento (0.1, 1.1, …), así que no rompe saltos de bracket (0.1 no adelanta a +1) pero sí desempata dentro del mismo bracket.
  - **Custap Berry** se come (sin RNG) y da +0.1 en cuanto el portador con `hp <= maxHp/4` elige un movimiento, sea cual sea (verificado con Quick Attack y con Swords Dance: `-enditem Custap Berry [eat]`, `-activate`, y el movimiento va primero). **No** se come en `Update` ni en residual: verificado `custap_order` (Snorlax a 35 PS tras 4 Seismic Toss mantiene la baya todo el turno 4 y durante los residuales; en el turno 5, al elegir Tackle, se come y mueve antes que Mew). Si el portador cae antes de actuar, la baya ya se había consumido al inicio del turno.
  - Umbral verificado: 58 PS (Snorlax 235) sí, 59 no.
  - **Lagging Tail / Full Incense** devuelven -0.1 (sin RNG): el portador se mueve al final de su bracket de prioridad (verificado `laggingtail`: Mew más rápido con Lagging Tail usa Tackle después de Snorlax).
- **Orden de tiradas:** si ambos lados llevan Quick Claw, se tira `random(5)` por bando en el orden de resolución de la cola (p1 y luego p2; verificado `qc_both`: `[5,0]`,`[5,0]`). En el motor: en `Step()`, antes de ordenar los movimientos (líneas 2129-2162), calcular para cada bando que eligió movimiento: `frac[bando] = 0`; si `itemId=="quickclaw"`: `if (rng.Random(5) == 0) frac = +1` (con evento/flag de activación); si `itemId=="custapberry"` y `hp <= maxHp/4`: consumir y `frac = +1`; si `itemId=="laggingtail" || "fullincense"`: `frac = -1`. Comparar `prio*2 + frac` (o escala ×10) antes que la velocidad; empate de prioridad+frac → velocidad → `Random(2)` como ahora. Importante: la tirada de Quick Claw ocurre **aunque** el portador vaya a ser debilitado antes de actuar o aunque use prioridad +1 (paridad de RNG).

#### 5.6.5 Metronome (objeto) (`metronome`)

```js
onStart(pokemon) { pokemon.addVolatile("metronome"); }
// volatile: onTryMove: si lastMove === move.id && moveLastTurnResult → numConsecutive++
//           else si twoturnmove... (no modelado) else numConsecutive = 0; lastMove = move.id
// onModifyDamage: dmgMod = [4096, 4915, 5734, 6553, 7372, 8192]; chainModify(dmgMod[min(numConsecutive,5)])
```

- Potencia los movimientos usados **consecutivamente** (mismo `move.id` que el turno anterior y que el turno anterior tuviera éxito, `moveLastTurnResult`): 1x, 1.2x, 1.4x, 1.6x, 1.8x, 2x (máx. a los 5 usos consecutivos). Si se cambia de movimiento, falla el movimiento (precisión/inmunidad/estado fallido), o se cambia de Pokémon (el volátil se pierde al salir y se recrea en `onStart`), el contador vuelve a 0.
- Verificado `metronome_item`: 4 Tackles consecutivos de Mew a Snorlax (roll 15): 22, 26, 31, 35 de daño (Snorlax 213→187→156→121), con log `Current Metronome boost: 4096, 4915, 5734, 6553`.
- En el motor: añadir `std::string metronomeLastMove; int metronomeCount = 0;` a `BattlePokemon` (se reinician al entrar/cambiar, como el volátil), actualizar al inicio de `ResolveAction` cuando el Pokémon va a intentar el movimiento (antes de precisión; en Showdown `onTryMove` corre antes de `TryHit`/precisión: si el movimiento falla por cualquier motivo, el contador se reinicia en el siguiente uso distinto o por `lastTurnMoveFailed`), y en `finalMod` de `CalcDamage` aplicar `ChainMod(finalMod, tabla[min(count,5)])`.

#### 5.6.6 Enigma, Jaboca y Rowap (resumen; Enigma detallado en §5.2.2)

- `jabocaberry`: `onDamagingHit(damage, target, source, move)`: si `move.category === "Physical"` && `source.hp` && `source.isActive` && `!source.hasAbility("magicguard")` → `if (target.eatItem()) this.damage(source.baseMaxhp / 8, source, target);` → el atacante pierde `floor(maxPS/8)` (mín 1); la baya se consume. `rowapberry`: idéntico para `move.category === "Special"`. (Ripen ×2 → 1/4 no modelado.)
- Se disparan en `DamagingHit`, por golpe (en multigolpe, el primer golpe físico/especial que cumpla consume la baya; los siguientes ya no). Si el atacante tiene Magic Guard, no se consume la baya (comprobado en la condición). Sin RNG. Si el atacante cae por el daño de la baya, se resuelve como daño normal (`Damage`/`Faint`/`Winner`).
- `enigmaberry`: ver §5.2.2 (cura 1/4 tras golpe supereficaz).

---


### 5.7 Curación, drenaje, reacción al golpe y utilidad ofensiva (M1h4)

#### 5.7.1 Big Root (`bigroot`)

```js
onTryHeal(damage, target, source, effect) {
  const heals = ["drain", "leechseed", "ingrain", "aquaring", "strengthsap"];
  if (heals.includes(effect.id)) return this.chainModify([5324, 4096]);
}
```

- Solo afecta a drenaje de movimientos con `drain` (en singles, los demás efectos de la lista no están modelados): `heal = ModifyDamage(RoundRatio(daño_real_total * drainNum, drainDen), 5324)` con `5324/4096 = 1.2998…`, y luego tope en PS máximos. `heal` de Showdown trunca y fuerza mínimo 1 si el valor es ≤1 antes de `TryHeal`; el `RoundRatio` del motor (mitad hacia arriba) ya coincide con `Math.round`.
- Verificado `br_heal`: Mew 175 PS baja a 150; Giga Drain (27 de daño) → drenaje base `round(27×50/100)=14`; con Big Root `modify(14,5324)=18` → Mew 150→168 (sin Big Root: 150→164, +14). No afecta a Shell Bell, Restos, bayas ni Absorb Bulb.
- En el motor: en el bloque de drenaje (líneas 1685-1702), tras calcular `heal` con `RoundRatio`, aplicar `if (att.itemId=="bigroot") heal = ModifyDamage(heal, 5324);` (con mínimo 1 si `heal` iba a ser >0; ojo: `RoundRatio` puede dar 0 si daño real 0, pero solo se entra si `hitsDone>0`; Showdown usa `clampIntRange(Math.round(...), 1)` para el drenaje, así que si el daño real es >0 el mínimo es 1).

#### 5.7.2 Shell Bell (`shellbell`)

```js
onAfterMoveSecondarySelf(pokemon, target, move) {
  if (move.totalDamage && !pokemon.forceSwitchFlag) this.heal(move.totalDamage / 8, pokemon);
}
```

- Se dispara en `AfterMoveSecondarySelf` (después de `AfterMoveSecondary` y del `Update` posterior al retroceso; antes de `AfterMove`), solo si el movimiento tuvo éxito. Cura `floor(daño_total_real / 8)` con mínimo 1 (`heal` de Showdown trunca y fuerza mínimo 1 si es ≤1; si es 0 no cura) y tope en `maxHp`.
- `move.totalDamage` es la **suma del daño real de todos los golpes** del movimiento (incluidos golpes a un objetivo que cae a mitad; también daño fijo).
- Verificado: `sb_heal`: Mew 150 PS, Tackle 22 de daño → cura `floor(22/8)=2` → 152. `sb_bs`: Bullet Seed 2×14=28 → cura `floor(28/8)=3` → 153. No cura si el atacante está a PS llenos (no hay evento Heal) ni si el movimiento falla/no hace daño. No lo modifica Big Root (solo un objeto a la vez).
- En el motor: guardar `totalActual` (ya existe en `ResolveAction`) y tras el bloque de retroceso/Life Orb (orden real: `AfterMoveSecondary` [Kee/Maranga] → `AfterMoveSecondarySelf` [Shell Bell y Life Orb; no pueden coexistir] → `AfterMove` [White Herb/Mirror Herb]) curar `max(1, totalActual/8)` si `att.itemId=="shellbell"` y `totalActual>0` y `winner<0`/atacante vivo. En la rama de daño fijo (líneas 1396-1473) también aplica (usar el daño real infligido).

#### 5.7.3 Throat Spray (`throatspray`)

```js
onAfterMoveSecondarySelf(target, source, move) { if (move.flags["sound"]) target.useItem(); }
boosts: { spa: 1 }
```

- `useItem()` consume el objeto y aplica `item.boosts` (SpA +1) mediante el `boost()` genérico. Condición: `move.flags["sound"]` (33 movimientos en `moves.json`: Hyper Voice, Snarl, Howl, Noble Roar, Parting Shot, Torch Song, Bug Buzz, Boomburst, etc.). Se dispara en `AfterMoveSecondarySelf`, es decir, **solo si el movimiento tuvo éxito** (golpeó o el movimiento de estado se resolvió; no en fallo/miss/inmunidad/protección).
- Verificado: `throatspray_hv` (Hyper Voice, dañino con sonido) → `-enditem`, SpA +1; `throatspray_howl` (Howl, estado propio con sonido) → Howl sube Atk +1 y además Throat Spray SpA +1; `throatspray_fail` (Snarl, dañino con sonido que baja SpA al rival) → SpA +1. Tackle (sin `sound`) no lo activa. Sheer Force (no modelado) lo suprimiría.
- En el motor: añadir `flags.sound` a `MoveData`; tras `AfterMoveSecondary`/antes de `AfterMove`, si `att.itemId=="throatspray"` && `mv.sound` && movimiento con éxito → vaciar `itemId` y `ApplyBoosts(side, {spa:+1}, "", side)`. Ojo: en movimientos de estado con éxito (p. ej. Howl) también; en `ResolveAction` distinguir éxito de fallo (`turnMoveResult[side]==1` o `didSomething`).

#### 5.7.4 Weakness Policy (`weaknesspolicy`)

```js
onDamagingHit(damage, target, source, move) {
  if (!move.damage && !move.damageCallback && target.getMoveHitData(move).typeMod > 0) target.useItem();
}
boosts: { atk: 2, spa: 2 }
```

- Se dispara en `DamagingHit` (tras aplicar el daño de **cada golpe**), si el movimiento **no es de daño fijo** (`!move.damage && !move.damageCallback`) y `typeMod > 0` (supereficaz neto). Consume el objeto y aplica Atk +2 y SpA +2 (`item.boosts`, con topes +6).
- Verificado: `wp_blastoise`: Pikachu Thunderbolt vs Blastoise 154 → 94 (60 de daño), WP consumida, Atk +2/SpA +2. `wp_blastoise_multi`: Bullet Seed (2 golpes, Grass 2x vs Blastoise) → la WP salta en el primer golpe (154→132), se consume y sube +2/+2; el segundo golpe (132→110) se resuelve igual. `wp_blastoise_ko`: si el golpe debilita (Blastoise L5 24 PS → 0), la WP **no** se consume (`useItem` falla con `hp === 0`) ni sube. Neutro/resistido (`wp_not`): no. Daño fijo (`wp_seismic`, Seismic Toss): no (la condición `!move.damage` lo impide). Movimientos de estado: no.
- En el motor: no hay hook `DamagingHit`; añadirlo en la rama normal tras restar PS y antes de secundarios (y también en la rama de daño fijo **no** debe aplicarse), con `def.hp > 0` y `typeEff > 1.0` (mismo criterio que Expert Belt; cuidado: `typeEff` ya se calculó en `ResolveAction` línea 1508). Si el defensor cae, no se consume. En multigolpe, el bucle ya recalcula por golpe y la condición `def.itemId=="weaknesspolicy"` deja de cumplirse tras consumirla.

#### 5.7.5 Absorb Bulb, Cell Battery, Luminous Moss, Snowball, Adrenaline Orb

| Objeto | Handler | Condición | `useItem` → `boosts` |
|---|---|---|---|
| `absorbbulb` | `onDamagingHit` | `move.type === "Water"` | SpA +1 |
| `cellbattery` | `onDamagingHit` | `move.type === "Electric"` | Atk +1 |
| `luminousmoss` | `onDamagingHit` | `move.type === "Water"` | SpD +1 |
| `snowball` | `onDamagingHit` | `move.type === "Ice"` | Atk +1 |
| `adrenalineorb` | `onAfterBoost(boost, target, source, effect)` | `target.boosts.spe !== 6 && boost.atk !== 0` y `effect.name === "Intimidate"` | Spe +1 |

- Los cuatro primeros: en `DamagingHit` (por golpe; tras el daño; si el portador cayó, `useItem` falla y no se consume; si el ataque fue de ese tipo y sobrevivió, se consume y aplica la subida). Verificado con Water Gun→Absorb Bulb (+1 SpA, 235→220 de daño y objeto consumido), Thunderbolt→Cell Battery (+1 Atk), Ice Beam→Snowball (+1 Atk), Water Gun→Luminous Moss (+1 SpD). Ojo: el ataque debe **golpear** (no vale inmunidad de tipo/habilidad ni fallo de precisión); si el tipo coincide y el daño es 0 por otra razón, Showdown igualmente los dispara si hubo `DamagingHit` con daño numérico.
- `adrenalineorb`: el `boost` que recibe `AfterBoost` es el objeto de deltas solicitado (tras `getCappedBoost`); con Intimidate es `{atk:-1}` (si Atk no está a −6). Si `target.boosts.spe === 6` (ya al máximo) o `boost.atk === 0`, no se consume. Se consume y sube Spe +1 (verificado `adrenaline_lead`: Snorlax líder con Adrenaline Orb vs Arcanine Intimidate → Atk −1, Spe +1, objeto consumido). Si el rival **cambia a** un Intimidate estando Snorlax ya activo, en Showdown moderno Intimidate no dispara (solo al entrar el Intimidate) — el motor ya lo modela así. Si Clear Amulet bloqueara el Atk −1, el boost resultante no tendría `atk` → Adrenaline Orb no se activaría (no coexisten en el mismo Pokémon de todos modos).
- En el motor: añadir a `BattlePokemon`/tabla por id los `boosts` de cada objeto (o resolver por id); implementar `useItem(side, boosts)` helper que vacíe `itemId`, aplique `ApplyBoosts(side, boosts, "", side)` y emita el evento `Boost` (con `moveId=""`).

#### 5.7.6 Otros de reacción: Enigma / Jaboca / Rowap

Ver §5.2.2 y §5.6.6. Resumen: Enigma cura `floor(maxPS/4)` tras golpe supereficaz (`onHit`, evento `Hit`); Jaboca (golpe físico) y Rowap (golpe especial) hacen `floor(maxPS_atacante/8)` al atacante en `DamagingHit` salvo Magic Guard en el atacante; las tres se consumen y no tiran RNG.

---

### 5.8 Defensa y utilidad (M1h4)

#### 5.8.1 Air Balloon (`airballoon`)

```js
onStart(target) { if (!target.ignoringItem() && !gravity) this.add("-item", target, "Air Balloon"); }
onDamagingHit(damage, target, source, move) { this.add("-enditem", target, "Air Balloon"); target.item = ""; ... }
onAfterSubDamage(...) { ídem }
// pokemon.js isGrounded(): ... return item !== "airballoon";
```

- Mientras lo lleva: `isGrounded()` es **false** → (1) inmune a movimientos de tipo Tierra (se comprueba en `runImmunity`; **no** a movimientos con `ignoreImmunity` como Thousand Arrows: ese golpea y pincha el globo); (2) inmune a **Spikes**, **Toxic Spikes** y **Sticky Web** al entrar (todas comprueban `isGrounded()`; **no** a Stealth Rock); (3) en el futuro, terreno: no se le aplican efectos de terreno ligados a estar en suelo.
- Se **pincha** (se vacía `itemId`) en `DamagingHit`, tras recibir daño de **cualquier** movimiento dañino (no en movimientos de estado, ni si es inmune/falla/protege). En multigolpe se pincha tras el primer golpe (los siguientes ya no tienen globo). En cuanto se pincha, el Pokémon vuelve a estar ground (salvo Volador/Levitate).
- Verificado: `balloon_eq` (Earthquake → `-immune`, globo intacto, 0 llamadas RNG); `balloon_arrows` (Thousand Arrows → 48 de daño, Snorlax 235→187, globo pincha); `balloon_air_then_eq` (Tackle 22 → 213 y globo pincha; Earthquake siguiente sí golpea 44 → 191); `balloon_hazards` (SR + Spikes + TSpikes + Web en su lado: solo recibe SR 29 → 206/235 y conserva el globo; Spikes/TSpikes/Web no le afectan); `balloon_web_only` y `balloon_ts_only` (no le afectan).
- **Ojo con `IsGrounded`:** en el motor (líneas 802-807) hoy devuelve false solo para Volador y Levitate; añadir `if (p.itemId == "airballoon") return false;`. La inmunidad de tipo en `ResolveAction` (líneas 1342-1356) ya usa `TypeEffectiveness` + `levitateGround`; añadir el caso Air Balloon (y respetar `IgnoresTypeImmunity(mv)` para Thousand Arrows, que debe golpear). No hay hook de `onStart` necesario para la lógica (solo mensaje).

#### 5.8.2 Utility Umbrella (`utilityumbrella`)

```js
// pokemon.js
effectiveWeather(sourceEffect, message) {
  const weather = this.battle.field.effectiveWeather();
  switch (weather) {
    case "sunnyday": case "raindance": case "desolateland": case "primordialsea":
      if (this.hasItem("utilityumbrella")) return "";
  }
  return weather;
}
```

- Solo aplica a **sol y lluvia** (no a arena, nieve ni granizo: estos siguen dañando/afectando al portador).
- Regla: para el portador del paraguas, el clima efectivo es `""` (ninguno) en sol/lluvia; **cada consulta de clima decide si usa el clima efectivo del portador o el del rival**:

| Uso | ¿De quién es el clima efectivo? | Efecto para el portador de Utility Umbrella |
|---|---|---|
| Daño de Fuego/Agua (`WeatherModifyDamage`: `defender.effectiveWeather()`) | **Defensor** | Ataques **contra** el portador no reciben ×1.5 de sol/lluvia ni ×0.5 de sol/lluvia (verificado: Flamethrower de Charizard con sol a Snorlax con paraguas: 51 de daño frente a 76 sin paraguas; Water Gun con sol: 19 frente a 9). Ataques **del** portador contra un rival sin paraguas **sí** se modifican normalmente (verificado: Charizard con paraguas en sol hace 76). |
| Hydro Steam | **Atacante** (`attacker.effectiveWeather()`) | Un portador con paraguas en sol no recibe el ×1.5 de Hydro Steam. |
| Precisión de Thunder / Hurricane (`target?.effectiveWeather()`) | **Objetivo** | Si el **objetivo** lleva paraguas: en lluvia la precisión es 70 normal (se tira `Random(100)` en vez de ser `true`), en sol es **70** en vez de 50 (verificado: vs Snorlax con paraguas en lluvia → llamada `[100]` y golpea con raw 0; en sol → raw 69 acierta / 70 falla; vs sin paraguas en lluvia no hay tirada de precisión y en sol es 50: raw 49 acierta). |
| Inmunidad a congelación en sol (`SunnyDay.onImmunity`: `pokemon.effectiveWeather()`) | **Objetivo** | El portador con paraguas **puede congelarse en sol** (verificado `sun_freeze_umbrella`: Ice Beam congeló y Snorlax se descongeló en su acción con `[5,0]`; sin paraguas, `artificial status immunity`). |
| Habilidades del portador: Swift Swim, Chlorophyll, Dry Skin, Rain Dish, Solar Power, Hydration, Leaf Guard, Forecast, Flower Gift, Orichalcum Pulse… | **Portador** | El portador ignora sol/lluvia: Swift Swim/Chlorophyll **no** doblan velocidad (verificado: en lluvia Kingdra 85 con paraguas pierde la prioridad de movimiento frente a Mew 100; sin paraguas va primero); Dry Skin no cura en lluvia ni recibe daño en sol (verificado `ds_rain_umbrella`: Snorlax 213 se queda en 213, sin paraguas cura hasta 235); Solar Power no da +1.5 SpA ni pierde 1/8 en sol (verificado `sun_solarpower_umbrella`: 235 PS intactos frente a 206/177 con daño residual); Hydration no cura estado en lluvia. |
| Movimientos del portador que dependen del clima propio (Solar Beam/Solar Blade, Weather Ball, Growth, Morning Sun/Synthesis/Moonlight, Electro Shot) | **Portador** | No modelados hoy (salvo que en el futuro se añadan); con paraguas se comportarían como sin sol/lluvia. |

- **Implicación para el motor:** introducir `Weather EffectiveWeather(const BattlePokemon& p)`: `if (p.itemId=="utilityumbrella" && (weather==Sun||weather==Rain)) return Weather::None; return weather;` y usarla en cada punto donde Showdown consulta `effectiveWeather()`: `CalcDamage` (modificador de clima de Fuego/Agua y Hydro Steam según **defensor**/atacante; ojo: el SpD de Roca en arena y Def de Hielo en nieve no cambian), `ApplyStatus` (inmunidad a congelación en sol según objetivo), precisión de Thunder/Hurricane (clima efectivo del **objetivo**, líneas 1364-1366), `EffectiveSpeed` (Swift Swim/Chlorophyll según portador), `ApplyEndOfTurn`/`WeatherAbilityTick` (Dry Skin, Rain Dish, Solar Power, Hydration según portador). No afecta a Sand Veil/Snow Cloak/Sand Force/Sand Rush/Slush Rush (arena/nieve) ni al daño de arena/granizo.

#### 5.8.3 Protective Pads (`protectivepads`)

- Sin handler en `items.js`: Showdown lo implementa en `battle.checkMoveMakesContact(move, attacker, defender, announcePads)`:

```js
if (move.flags["contact"] && attacker.hasItem("protectivepads")) {
  if (announcePads) { ... }
  return false;
}
return !!move.flags["contact"];
```

- Es decir: el atacante con Protective Pads **no activa ningún efecto de contacto sobre el defensor ni sobre sí mismo**: no le pega Casco Dentado, no le pasa Sticky Barb, no lo paraliza Static/Flame Body/Poison Point (cuando se modelen), no le aplica Pickpocket (excepción en la descripción del objeto: Pickpocket sí actúa en el juego real; no modelado), etc. **No borra `flags.contact`**: Tough Claws, Long Reach (no modelado), Fluffy (¿? Fluffy usa `move.flags.contact` directamente, no `checkMoveMakesContact`? Verificar: en Showdown `fluffy.onSourceModifyDamage` mira `move.flags["contact"]`, así que Protective Pads **no** evita la reducción de Fluffy; del mismo modo Punching Glove sí la evita porque borra el flag).
- Verificado: `pads_helmet`: Mew Protective Pads Tackle vs Snorlax Rocky Helmet → Mew 175/175 (sin daño de casco). `nopads_helmet`: Mew 146/175 (29 de casco = floor(175? no, 175/6=29)).
- En el motor: donde hoy se prueba `mv.contact` para efectos de contacto (Casco Dentado en líneas 1418 y 1635; en el futuro Static/Flame Body/Sticky Barb), usar `EffectiveContact(att, def, mv) = mv.contact && att.itemId != "protectivepads"` (para efectos sobre el defensor) — o más exactamente, `Tough Claws` y `Fluffy` siguen usando `mv.contact` (y Punching Glove lo borra), mientras que los efectos de contacto usan `checkMoveMakesContact` (afectado por Protective Pads y Punching Glove).

#### 5.8.4 Punching Glove (`punchingglove`)

```js
onBasePowerPriority: 23,
onBasePower(basePower, attacker, defender, move) { if (move.flags["punch"]) return this.chainModify([4506, 4096]); },
onModifyMove(move) { if (move.flags["punch"]) delete move.flags["contact"]; }
```

- 24 movimientos con `flags.punch` en `moves.json` (Ice Punch, Fire Punch, Thunder Punch, Bullet Punch, Mach Punch, Drain Punch, Close Combat? no, Close Combat no es punch; Power-Up Punch, Meteor Mash, Shadow Punch, Hammer Arm, Focus Punch, Dynamic Punch, etc.).
- **Potencia `4506/4096`** (ojo: no 4505 como Muscle Band/Wise Glasses), con prioridad **23** → se encadena **antes** que Tough Claws/Sand Force (21), Dry Skin (17), Muscle Band (16), cintas (15) y gema (0), y **después** de Technician (30).
- **Elimina `flags.contact`** de los movimientos de puño en `ModifyMove` (antes del cálculo): por tanto:
  - No activa Casco Dentado, ni efectos de contacto (verificado `punchglove_helmet`: Mew Punching Glove Ice Punch vs Snorlax Rocky Helmet → Mew 175/175).
  - **Desactiva Tough Claws y Fluffy** (que miran `move.flags.contact`): verificado con Perrserker (Tough Claws) Ice Punch sin crítico vs Snorlax: sin objeto 56 de daño (235→179); con Punching Glove **48** (235→187) — es decir, 44 (sin habilidad) × 1.1 ≈ 48, NO 44×1.3×1.1. Sin Tough Claws: Ice Punch normal 44 (235→191) vs Punching Glove 45 (235→190).
  - No cambia el tipo, ni la precisión, ni el resto de flags.
- Verificado también `punchglove_mew` / `noglove_mew`: Ice Punch de Mew (no crítico, roll 15, sin congelación): 45 vs 41 de daño.
- En el motor: necesita `flags.punch` en `MoveData`; calcular `effContact = mv.contact && !(att.itemId=="punchingglove" && mv.punch)` para Tough Claws/Fluffy/Casco y usar `effContact` en todo el cálculo; añadir `ChainMod(bpMod, 4506)` **después de Technician y antes de Tough Claws/Sand Force**.

#### 5.8.5 Black Sludge (`blacksludge`)

```js
onResidualOrder: 5, onResidualSubOrder: 4,   // mismo hueco que Leftovers
onResidual(pokemon) { if (pokemon.hasType("Poison")) this.heal(pokemon.baseMaxhp / 16); else this.damage(pokemon.baseMaxhp / 8); }
```

- Mismo orden que Restos (5,4): se resuelve por velocidad entre los portadores de Restos/Black Sludge. Si el portador es de tipo **Veneno** (incluido si tiene doble tipo con Veneno): cura `floor(maxPS/16)` mín 1 (tope maxPS). Si no: pierde `floor(maxPS/8)` mín 1; **Magic Guard bloquea este daño** (como cualquier daño indirecto). Verificado: Muk (Veneno, 180 PS) 91→102 (+11 = floor(180/16)); Snorlax (235) 185→156 (−29 = floor(235/8)).
- En el motor: ampliar el bloque de Restos (líneas 1951-1974) para `itemId=="leftovers" || itemId=="blacksludge"`, ramificando según tipo Veneno (`SpeciesHasType(data,p,"poison")`) y llamando a `HealMon`/`IndirectDamage` (este último ya respeta Magic Guard). Nota: en el mismo hueco (5,4) a igualdad de orden, Showdown ordena por velocidad; el motor ya itera por velocidad.

#### 5.8.6 Flame Orb / Toxic Orb (`flameorb`, `toxicorb`)

```js
onResidualOrder: 28, onResidualSubOrder: 3,
onResidual(pokemon) { pokemon.trySetStatus("brn", pokemon); }   // toxicorb: "tox"
```

- Al final del residual (order 28/3, **después** del daño de quemadura/veneno 9/10, así que el estado no daña hasta el turno siguiente): intenta aplicar `brn` (Flame Orb) o `tox` (Toxic Orb) al portador. Respeta inmunidades de tipo (Fuego no se quema; Veneno/Acero no se envenenan), habilidades (Water Veil, Immunity), estado ya presente (no hace nada) y sol (no aplica a brn). **Magic Guard no impide el estado** (solo el daño). Un estado ya existente no se sobrescribe. `Toxic Orb` aplica `tox` con contador 1 (daño 1/16 el primer tick).
- Verificado: `flameorb_burn`: T1 residual quema (sin daño ese turno); T2 tick 14 → 221; T3 tick 14 → 207. `toxicorb_poison`: T1 tox; T2 14 → 221; T3 28 (2/16) → 193. `flameorb_fire` (Charizard Fuego): nunca se quema.
- En el motor: añadir tras el bloque de daños de estado (línea 2040) un bloque order 28/3 por velocidad: si `itemId=="flameorb"` → `ApplyStatus(side, Status::Burn)`; si `"toxicorb"` → `ApplyStatus(side, Status::BadlyPoisoned)`. Cuidado: `ApplyStatus` emite `Failed` ("already"/"statusimmune") si falla; Showdown es silencioso o muestra `-immune` según el caso, pero no debe afectar al resultado del turno; opcionalmente añadir un parámetro `quiet` para no emitir `Failed` en intentos fallidos de orbes (y que no cuente como movimiento fallido, cosa que no ocurre porque es residual). `ApplyStatus` ya consume `Random(2,5)` solo para sueño (no aplica aquí).

#### 5.8.7 Sticky Barb (`stickybarb`)

```js
onResidualOrder: 28, onResidualSubOrder: 3,
onResidual(pokemon) { this.damage(pokemon.baseMaxhp / 8); },
onHit(target, source, move) {
  if (source && source !== target && !source.item && move && this.checkMoveMakesContact(move, source, target)) {
    const barb = target.takeItem(); if (!barb) return; source.setItem(barb);
  }
}
```

- Residual: el portador pierde `floor(maxPS/8)` mín 1 (Magic Guard lo bloquea). Verificado indirectamente por el orden 28/3 (mismo que orbes).
- Transferencia por contacto (opcional en M1h4): si el portador es golpeado por un movimiento de contacto de un atacante **sin objeto** (`!source.item`) y el contacto es real (`checkMoveMakesContact`: lo bloquean Protective Pads y Punching Glove), el atacante **recibe** la Sticky Barb (`target.takeItem()` + `source.setItem(barb)`), es decir, el defensor se queda sin objeto y el atacante pasa a llevarla. No se activa si el atacante ya tiene objeto. Implementación mínima recomendable en M1h4: solo el residual; la transferencia puede dejarse para cuando existan efectos de contacto con habilidades (Static, etc.), o implementarla en el bloque de Casco Dentado.

---

### 5.9 Opcionales de velocidad, peso e inmunidades (M1h4, «opcional»)

| Objeto | Handler Showdown | Efecto exacto | Nota para el motor |
|---|---|---|---|
| `ironball` | `onModifySpe(spe) { return this.chainModify(0.5); }` + `onEffectiveness`: si `move.type==="Ground" && target.hasType("Flying")` → devuelve 0 para ese tipo | Velocidad ×0.5 (modificador de stat, encadenado con Swift Swim/Scarf y **antes** de la parálisis); el portador está ground (`isGrounded()` true); un Volador con Iron Ball recibe Tierra como neutro (2×0.5→1, pierde inmunidad) | `EffectiveSpeed`: añadir `ChainMod(mod,2048)` (junto a los mods de objeto, con subOrder Item después de Ability); `IsGrounded`: true si `ironball`; `CalcDamage`: tratar inmunidad de tipo a Tierra como 1.0 si el defensor lleva Iron Ball (y no es Levitate? Levitate también se anula por ground: `levitateGround` debe comprobarse con `IsGrounded`... Showdown: Iron Ball anula Levitate y la inmunidad de Volador). «Klutz no lo ignora» (Klutz no modelado). |
| `machobrace`, `poweranklet`, `powerband`, `powerbelt`, `powerbracer`, `powerlens`, `powerweight` | `onModifySpe(spe) { return this.chainModify(0.5); }` (Macho Brace es `Past`; los Power items son legales) | Velocidad ×0.5; «Klutz no lo ignora» | Mismo `ChainMod(mod,2048)` en `EffectiveSpeed` (todos ×0.5; no se acumulan entre sí porque solo se lleva uno). |
| `floatstone` | `onModifyWeight(weighthg) { return this.trunc(weighthg / 2); }` | Peso del portador a la mitad (afecta a Low Kick/Grass Knot si es el objetivo y a Heavy Slam/Heat Crash si es el atacante) | `SpeciesWeightHg(data,p)` (línea 374) → devolver `w/2` si `p.itemId=="floatstone"`; usar en `EffectiveBasePower` (Low Kick/Grass Knot usan peso del defensor; Heavy Slam/Heat Crash usan pesos de atacante y defensor). `w` mínimo 1 tras dividir (trunc). No afecta a otros usos del peso. |
| `ringtarget` | `onNegateImmunity: false` (no es función: el evento `NegateImmunity` devuelve `false` si el portador lo tiene, lo que hace `negateImmunity = true`) | Anula las **inmunidades de tipo del portador** (Normal→Fantasma, Tierra→Volador, Eléctrico→Tierra, Psíquico→Siniestro, Fantasma→Normal, Dragón→Hada, Veneno→Acero): pasan a ser neutras (×1). **No** anula inmunidades por habilidad (Levitate, Water Absorb, Wonder Guard…). Verificado: Tackle → Gengar con Ring Target hace 23 (135→112); Earthquake → Pidgeot con Ring Target hace 48 (158→110); Thunderbolt → Sandshrew con Ring Target hace 82 y 10 % de parálisis. | En `CalcDamage` (bucle de tipos, líneas 292-302) y en la comprobación de inmunidad previa (`ResolveAction` líneas 1346-1356): si `def.itemId=="ringtarget"` y el multiplicador de tipo es 0.0 → tratarlo como 1.0 (neutro) en vez de inmunidad. Se aplica por tipo defensor: p. ej. Normal vs Gengar (Fantasma): Fantasma inmunidad → 1; si además tuviera un segundo tipo débil, se multiplica normal. No cambia inmunidades de habilidad. |

---

### 5.10 Objetos de especie (M1h5, opcional)

Los `onModifyAtk/SpA/Def/SpD` son eventos de stat llamados en `getDamage` **después** de calcular la stat con etapas y **antes** de la fórmula del daño (no son `BasePower`): el motor los integraría en `atkMod`/`defMod` de `CalcDamage` (líneas 233-250) o en `EffectiveSpeed` para `quickpowder`. Todos usan `chainModify(2)` (×2 exacto). Orden en el evento: por prioridad (0), velocidad (mismo portador) y subOrder (Ability 7 antes que Item 8; los objetos de especie son Item). Los `onModifyCritRatio` ya están descritos en §5.5.2.

| Objeto | Condición Showdown (gen9) | Efecto | Legalidad | Nota motor |
|---|---|---|---|---|
| `lightball` | `baseSpecies.baseSpecies === "Pikachu"` (Pikachu y todas sus formas: Alola, Partner, cap…; **no** Pichu/Raichu) | Atk ×2 y SpA ×2 (`onModifyAtk`, `onModifySpA`, `chainModify(2)`) | Legal | `atkMod`: si physical y Light Ball + condición → `ChainMod(atkMod, 8192)`; `spaMod`: ídem special. En `species.json`, las formas de Pikachu tienen `num: 25` y/o `baseSpecies: "Pikachu"` (comprobar `species.id == "pikachu"` o `num == 25` y no evoluciones; Pichu 172, Raichu 26). |
| `thickclub` | `baseSpecies.baseSpecies === "Cubone" \|\| "Marowak"` (Cubone, Marowak, Marowak-Alola, Marowak-Alola-Totem) | Atk ×2 (`onModifyAtk`, `chainModify(2)`) | `Past` | `atkMod` físico ×2. `num` 104/105 o `id`/`baseSpecies`. |
| `deepseatooth` | `species.name === "Clamperl"` | SpA ×2 (`onModifySpA`) | `Past` | Solo `clamperl` (sin formas). |
| `deepseascale` | `species.name === "Clamperl"` | SpD ×2 (`onModifySpD`) | `Past` | `defMod` especial ×2. |
| `metalpowder` | `species.name === "Ditto" && !transformed` | Def ×2 (`onModifyDef`) | `Past` | Solo `ditto`; Transform no modelado. |
| `quickpowder` | `species.name === "Ditto" && !transformed` | Vel ×2 (`onModifySpe`, `chainModify(2)`) | `Past` | `EffectiveSpeed`: `ChainMod(mod, 8192)` (antes de parálisis). |
| `luckypunch` | `baseSpecies.name === "Chansey"` | +2 critRatio | `Past` | Ver §5.5.2. No Blissey. |
| `stick` | `toID(baseSpecies.baseSpecies) === "farfetchd"` | +2 critRatio | `Past` | Ver §5.5.2. |
| `leek` | `toID(baseSpecies.baseSpecies)` ∈ `{farfetchd, sirfetchd}` | +2 critRatio | `Past` | Ver §5.5.2; incluye Farfetch'd-Galar y Sirfetch'd. |

---

### 5.11 Bloqueados hasta M1j+ (17 objetos)

No implementar en M1h2–M1h5; aquí queda el comportamiento exacto de Showdown para cuando exista la mecánica base.

| Objeto | Mecánica que falta | Comportamiento exacto (Showdown 0.11.11) |
|---|---|---|
| `lightclay` | Pantallas (Reflect, Light Screen, Aurora Veil) | Sin handler propio: `durationCallback` de Reflect / Light Screen / Aurora Veil devuelve **8** en vez de 5 si `source.hasItem("lightclay")`. Con pantallas modeladas (M1j), es una línea en el setter. |
| `terrainextender` | Terrenos | Igual: `durationCallback` de Electric/Grassy/Misty/Psychic Terrain devuelve **8** si el setter lo lleva. |
| `electricseed` | Terrenos | `onStart`: si el terreno es `electricterrain` → `useItem()`; `onTerrainChange`: si pasa a `electricterrain` → `useItem()`. `boosts: {def: 1}`. Consume y +1 Def. |
| `grassyseed` | Terrenos | Idéntico para `grassyterrain`; `boosts: {def: 1}`. |
| `mistyseed` | Terrenos | Idéntico para `mistyterrain`; `boosts: {spd: 1}`. |
| `psychicseed` | Terrenos | Idéntico para `psychicterrain`; `boosts: {spd: 1}`. |
| `roomservice` | Trick Room (pseudoWeather) | `onStart`: si `trickroom` activo → `useItem()`; `onAnyPseudoWeatherChange`: si se activa `trickroom` → `useItem()`. `boosts: {spe: -1}`. Consume y baja Vel −1 (¡el efecto es bajar velocidad para «moverse antes» bajo Trick Room!). |
| `boosterenergy` | Habilidades Protosynthesis / Quark Drive | `onStart`/`onUpdate`: si tiene `protosynthesis` y **no** hay sol → `useItem()` y añade volátil `protosynthesis`; si tiene `quarkdrive` y **no** hay terreno eléctrico → `useItem()` y añade volátil `quarkdrive`. Consume el objeto. |
| `abilityshield` | Cambio/inhibición de habilidad (Mold Breaker, Skill Swap, Gastro Acid, Neutralizing Gas…) | `ignoreKlutz: true`; `onSetAbility`: bloquea cualquier cambio de habilidad devolviendo `null` (salvo Trace) y lo registra; `suppressingAbility()` lo comprueba para que Mold Breaker no ignore la habilidad. |
| `mentalherb` | Volátiles Attract, Disable, Encore, Heal Block, Taunt, Torment | `onUpdate`: si el portador tiene cualquiera de `["attract","taunt","encore","torment","disable","healblock"]` → `useItem()` y elimina los seis volátiles. Sin RNG. |
| `powerherb` | Movimientos de carga (Solar Beam, Sky Attack, Dig, Fly, etc.) | `onChargeMove`: `useItem()` y devuelve `false` → cancela el turno de carga (salvo Sky Drop). Se consume. |
| `bindingband` | Envoltorio parcial (`partiallytrapped`) | Sin handler: el daño de `partiallytrapped` pasa de 1/8 a 1/6 del PS máximo del atrapado. |
| `gripclaw` | Envoltorio parcial | Sin handler: `partiallytrapped` dura siempre 7 turnos. |
| `ejectbutton` | Cambio forzado a mitad de turno | `onAfterMoveSecondary`: si el portador sobrevive a un movimiento dañino de otro (`target.hp`, `source !== target`, `move.category !== "Status"`, no `futuremove`), hay cambio disponible y no hay ya un `switchFlag` en el campo → marca `switchFlag = true` y `useItem()` (consume); si `useItem` falla, desmarca. El cambio ocurre al final de la acción. |
| `redcard` | Cambio forzado | `onAfterMoveSecondary`: si el portador sobrevive y el atacante sigue vivo, hay cambio en el lado del atacante y ninguno tiene ya `forceSwitchFlag` → `useItem(source)` (consume) y `DragOut` del atacante (forzado a cambiar a un aliado aleatorio). |
| `ejectpack` | Cambio forzado | `onAfterBoost`: si algún `boost[i] < 0` (salvo `Parting Shot`) marca `eject`; luego en `onAnySwitchIn`/`onAfterMove`/`onResidual(29)` → `useItem()` (sujeto a `onUseItem`: necesita cambio disponible) y en `onUse` pone `switchFlag = true`. |
| `shedshell` | Ataduras/trampas (`trapped`) | `onTrapPokemon`: `trapped = false`; `onMaybeTrapPokemon`: `maybeTrapped = false`. Hoy no hay ataduras modeladas → sin efecto práctico. |

---

### 5.12 Fuera de combate (376 objetos)

| Grupo | Nº | Notas |
|---|---:|---|
| Piedras Mega (`Past` 47 + `Future` 45) | 92 | `megaStone` + `itemUser`. Mega Evolución no modelada. Las `Future` son las piedras nuevas de Showdown 0.11.11 (Legends Z-A): `absolitez`, `barbaracite`, `baxcalibrite`, …; mismo tratamiento. |
| Cristales Z | 35 | `zMove`; muchos llevan además `onPlate`/`forcedForme` de Arceus (p. ej. `buginiumz`), pero **no** tienen `onBasePower` 1.2x: no son placas a efectos de daño. Z-Moves no modelados. |
| TR (discos técnicos) | 100 | `tr00`–`tr99`; objetos de aprendizaje, sin efecto en batalla. |
| Objetos de evolución | 40 | Piedras evolutivas, objetos de intercambio, manzanas, armaduras, tazas, dulces… sin efecto en combate (algunos con evolución por objeto o tenencia). |
| Poké Balls | 28 | `isPokeball` (incluye `cherishball`, `parkball`, `strangeball`). |
| Bayas `Past` Gen 2/3 | 24 | 14«Cannot be eaten by the holder» (belue, bluk, cornn, durin, magost, nanab, nomel, pamtre, pinap, rabuta, razz, spelon, watmel, wepear) + 10 de Gen 2 con efecto antiguo (berry, goldberry, bitterberry, burntberry, iceberry, mintberry, miracleberry, mysteryberry, przcureberry, psncureberry). Fuera de gen9. |
| Recuerdos (Memories) | 17 | `onMemory`: tipo de Multi-Attack de Silvally (formas no modeladas); sin efecto propio en batalla. |
| Fósiles | 15 | Sin efecto en combate. |
| Bayas de EVs legales | 6 | `grepaberry`, `hondewberry`, `kelpsyberry`, `pomegberry`, `qualotberry`, `tamatoberry`: «Cannot be eaten by the holder» en batalla (solo bajan EVs fuera de combate). |
| Drives (Genesect) | 4 | `burndrive`, `chilldrive`, `dousedrive`, `shockdrive`: tipo de Techno Blast / forma de Genesect; sin efecto propio. |
| Forma / Primal | 4 | `blueorb`, `redorb` (Primal Reversion de Kyogre/Groudon), `rustedshield`, `rustedsword` (formas de Zamazenta/Zacian): `itemUser` / forma, no modelados. |
| Sin efecto en batalla | 7 | `bignugget`, `bottlecap`, `goldbottlecap`, `prettyfeather`, `rarebone`, `mail`, `destinyknot` (atracción no modelada; en singles sin Attract no hace nada). |
| `Past` varios | 4 | `berryjuice` (cura 20 PS a ≤ mitad, Gen 3/4), `berserkgene` (Gen 2: +2 Atk y confusión al entrar), `pinkbow`/`polkadotbow` (Gen 2: Normal ×1.1). Si algún día se quiere ampliar, son fáciles, pero están fuera de gen9. |

**Aclaración sobre placas y cristales Z:** las 17 placas (`dracoplate`…`zapplate`, `pixieplate`) **sí** se implementan en M1h2 como cintas de tipo 1.2x para cualquier portador (ver §5.1.2). Los 17 cristales Z de tipo (`buginiumz`, `darkiniumz`, …) son objetos distintos: tienen `onPlate` (cambian el tipo de Arceus en Showdown) pero **no** dan el 1.2x y pertenecen al sistema Z, no modelado → fuera. Los 18 cristales Z restantes son específicos de especie/movimiento (`aloraichiumz`, `eeviumz`, etc.).

---

---

## 6. Datos: qué exportar y qué resolver por id

### 6.1 Estado actual

- **`build_data.mjs` (bloque de objetos, líneas ~297-317)** exporta por objeto: `id`, `num`, `nameEn`, `nameEs`, `shortDescEn`, `megaStone` (si lo hay), `itemUser` (si es array), `zMove`, `zMoveType`, `zMoveFrom`, `isNonstandard`. **No** exporta `isBerry`, `isGem`, `fling`, `naturalGift`, `boosts`, `onPlate`, `onMemory`, `onDrive`, `forcedForme`.
- **`CcData.cpp`** (`ItemData`) parsea: `id`, `num`, `nameEn`, `nameEs`, `shortDescEn`, `isNonstandard`, `megaStone`, `zMove` (`hasZMove`, `zMoveName`), `zMoveType`, `zMoveFrom`. **No parsea `itemUser`** (aunque está en el JSON).
- **`moves.json`** ya exporta `flags` completo (contact, defrost, powder, sound, punch, protect, bullet, slicing, wind, etc.), `critRatio`, `multihit`, `multiaccuracy`, `secondary`, `secondaries`, `self`, `selfBoost`, `drain`, `recoil`, `damage`, `pp`… Pero `MoveData`/`CcData.cpp` solo leen `flags.contact` y `flags.defrost`.
- **`natures.json`**: `plus`/`minus` ya cargados en `NatureData` (necesario para las bayas curativas).
- **`species.json`**: `num`, `types`, `weighthg`, `nfe`, `baseSpecies` (solo en formas; es el **nombre EN**, p. ej. `"Farfetch’d"` con apóstrofo tipográfico, no un id), `forme`, `id`. `SpeciesData::num` ya se carga.
- **PP:** el motor inicializa `pp = MoveData.pp` (PP base: Hydro Pump 5, Tackle 35). Showdown en batalla aplica PP Ups por defecto (`maxpp` 1.6×: Hydro Pump 8, Tackle 56). Es una divergencia previa; para Leppa, en el motor el tope es el `pp` del motor; en las sondas de Showdown, `maxpp` es el de Showdown (tenerlo en cuenta si se compara el valor exacto de PP restante).

### 6.2 Qué merece la pena exportar en `build_data.mjs` (mínimo y estructural)

Solo los campos que son **datos de tabla** y evitan duplicar listas grandes en C++:

1. **En `items.json`**:
   - `isBerry: true` (77 objetos; útil para Unnerve/Ripen/Gluttony futuros y para validar que una baya es baya).
   - `isGem: true` (18 objetos).
   - `boosts` (objeto `{stat: delta}`; 13 objetos: `absorbbulb {spa:1}`, `adrenalineorb {spe:1}`, `cellbattery {atk:1}`, `electricseed {def:1}`, `grassyseed {def:1}`, `luminousmoss {spd:1}`, `mistyseed {spd:1}`, `psychicseed {spd:1}`, `roomservice {spe:-1}`, `snowball {atk:1}`, `throatspray {spa:1}`, `weaknesspolicy {atk:2,spa:2}`, `berserkgene {atk:2}`). Se aplica genéricamente al consumir (`useItem`).
   - `itemUser` ya se exporta; **parsearlo en `ItemData`** (`std::vector<std::string> itemUser`) si se implementan objetos de especie (M1h5) o máscaras.
   - Opcional: `fling`, `naturalGift` no se usan (Fling/Natural Gift fuera de alcance); `isNonstandard` ya está.
   - No hace falta exportar handlers ni textos de efecto.
2. **En `moves.json` / `MoveData`** (no requiere tocar `build_data.mjs`, el JSON ya trae `flags`): parsear `flags.powder`, `flags.sound`, `flags.punch` a `bool powder/sound/punch` en `MoveData`. Necesarios para Safety Goggles, Throat Spray y Punching Glove. `flags.contact` y `flags.defrost` ya se leen.
3. **`species.json` / `NatureData`**: sin cambios (ya están `num`, `types`, `weighthg`, `nfe`, `id`, `baseSpecies`, `plus/minus`).

### 6.3 Qué resolver por id en C++ (tablas estáticas)

Con 581 objetos y solo ~171 implementables, lo más simple y legible es **tablas/funciones por id** en `CcBattle.cpp` (o un `namespace Items` en un `.cpp` nuevo si se quiere separar; no es obligatorio tocar datos). Tablas sugeridas:

| Tabla / función | Entradas | Devuelve |
|---|---|---|
| `TypeBoostItem(id)` | 18 cintas + 17 placas + 5 inciensos (40) | tipo (`"fire"`, …) |
| `TypeBoostOrb(id, speciesId)` | `adamantorb`/`adamantcrystal` (Dialga → steel, dragon), `lustrousorb`/`lustrousglobe` (Palkia → water, dragon), `griseousorb`/`griseouscore` (Giratina → ghost, dragon), `souldew` (Latias/Latios → psychic, dragon) | bool + ¿tipo coincide? |
| `TypeBoostMask(id, speciesId)` | `wellspringmask` (id `ogerponwellspring`), `hearthflamemask` (`ogerponhearthflame`), `cornerstonemask` (`ogerponcornerstone`) | bool (cualquier tipo) |
| `GemType(id)` | 18 gemas | tipo (`"normal"`, …) |
| `ResistBerry(id)` | 18 bayas de resistencia | tipo + `needsSE` (`false` solo para `chilanberry`) |
| `StatBerryStat(id)` | liechi→atk, ganlon→def, salac→spe, petaya→spa, apicot→spd | índice de stat; `lansat`, `starf`, `kee`, `maranga` como casos aparte |
| `HealBerry(id)` | oran (10 fijo), sitrus (1/4, ya modelado), aguav/wiki/mago/figy/iapapa (1/3 + `confuseNatureStat`) | tipo de curación y stat de naturaleza |
| `StatusCureBerry(id)` | cheri→par, chesto→slp, pecha→psn/tox, rawst→brn, aspear→frz, persim→confusión | máscara/estado |
| `UseItemBoosts(id)` | 12 objetos con `boosts` (si no se exporta `boosts` a JSON) | mapa stat→delta |
| `SpeciesItem(id, speciesId, stat/eje)` | lightball, thickclub, deepseatooth, deepseascale, metalpowder, quickpowder, luckypunch, stick, leek | ¿aplica? y qué hace (×2 stat / +2 crit) |
| `CritItem(id, speciesId)` | scopelens/razorclaw (+1), luckypunch/stick/leek (+2 cond.) | delta de critRatio |
| `AccuracyItem...` | widelens (4505 atacante), zoomlens (4915 atacante cond.), brightpowder/laxincense (3686 defensor) | modificador 4096 y condición |

Ventajas de resolver por id: no se infla `items.json`, los tests pueden comprobar `data.items.size() == 581` sin cambios, y las condiciones de especie se leen directamente del `speciesId`/`num`. Si se prefiere tabla de datos pura, exportar en `items.json` solo `typeBoost`/`gemType`/`resistBerry`… sería redundante con las listas de §3.

### 6.4 Campos nuevos sugeridos en `BattlePokemon` (`CcBattle.h`)

- `bool focusEnergy = false;` (Lansat / Focus Energy) — se limpia al cambiar.
- `bool micleBerry = false;` (volátil `micleberry`) — se limpia al cambiar.
- `int mirrorHerbBoosts[BoostCount] = {0,...}; bool mirrorHerbReady = false;` — se limpia al consumir/cambiar (en Showdown el estado del objeto se limpia al consumirse; al cambiar el objeto sigue en el Pokémon, `onEnd` solo borra al perder el objeto).
- `std::string metronomeLastMove; int metronomeCount = 0;` — se reinicia al cambiar (`onStart` recrea el volátil).
- `int whiteHerbPending?` no hace falta: se comprueba en el momento.
- Si se implementa M1h5: nada nuevo (solo tablas).
- `choiceLockSlot` ya existe; no se toca.

### 6.5 Notas de diseño para los hooks

- **`CalcDamage`** es función libre con `const BattlePokemon&`; las bayas de resistencia se consumen **dentro** del cálculo (o el llamador las consume antes y pasa un flag/extra `finalMod`). Opciones sin romper la firma pública: (a) sobrecarga interna `CalcDamageInternal(data, attacker, defender*, move, crit, roll, basePower, weather)` que use `ResolveAction` y deje la firma pública como wrapper con una copia; (b) parámetro opcional `bool* resistBerryConsumed`. Lo importante: consumir la baya **solo** cuando se calcula daño real (no en daño fijo, no en inmunidades, no en fallos de precisión, no en movimientos de estado) y **antes** de aplicar el daño (para que un KO no la deje puesta).
- **`RunUpdate()`** sustituye a `TrySitrus(0); TrySitrus(1);` en todos los puntos actuales (líneas 748-751, 1208?, 1241 autogolpe, 1438-1439, 1469, 1656-1657, 1723, 1749, 1914-1915, 2044-2045, 2090-2091, 2125-2126) y se añade al final de `ResolveAction` (tras `AfterMoveSecondarySelf`/`AfterMove`) para cubrir estado/Leppa/objetos. Debe recorrer ambos bandos **por velocidad** (`EffectiveSpeed` con el clima actual) y ejecutar los handlers de `Update` del activo de cada bando.
- **`ApplyBoosts`** ya recibe `sourceSide`; para Clear Amulet y Mirror Herb/Adrenaline Orb conviene que devuelva o registre los deltas realmente aplicados/solicitados (para `AfterBoost`); con añadir un chequeo de `clearamulet` al principio basta para el bloqueo.
- **Eventos**: no hace falta ampliar `EventType`; reutilizar `Heal` (texto = id del objeto: `"sitrusberry"`, `"oranberry"`, `"aguavberry"`, `"shellbell"`, `"bigroot"` no emite evento propio…), `Damage` (texto = `"blacksludge"`, `"jabocaberry"`, `"rowapberry"`, `"stickybarb"`, `"lifeorb"`, `"rockyhelmet"`), `Boost`/`BoostFailed` (moveId `""` y/o texto del objeto si se quiere distinguir), `StatusCured` (texto = id de baya), `Failed` para inmunidades (Safety Goggles, Clear Amulet). Si se quiere trazabilidad fina, un `EventType::Item` opcional, pero no es imprescindible.

---

## 7. Plan de sondas y tests por lote

### 7.1 Convenciones

- **Sondas Showdown:** añadir los escenarios a `game/tools/parity/probe.cjs` (mismo formato `SCENARIOS`: `[teams, turns]`, `choices`, `queue`). Ejecutar con `node game\tools\parity\probe.cjs <nombre>`.
- **La cola de RNG de Showdown incluye siempre la tirada de precisión `random(100)` aunque la precisión sea 100** (`randomChance(100,100)`), después crítico (`random(24/8/2/1)` según ratio) y randomizer (`random(16)`), y luego secundarios `random(100)` uno por entrada. Las sondas de este documento usan ese orden: p. ej. `[0, 1, 15, 99]` = precisión 0 (acierta), crítico raw 1 (no crítico con ratio 1), daño roll 15 (85 %), secundario raw 99 (no).
- **Evitar empates de velocidad** entre los dos activos (Mew 100 vs Charizard 100, Mew vs Mew, Snorlax vs Snorlax, etc.): Showdown baraja handlers empatados con el PRNG y contamina `calls`. En los goldens de abajo se usan parejas con velocidades distintas (Mew 100, Charizard 100, Pikachu 90, Dragonite 80, Blastoise 78, Scizor 65, Muk 50, Snorlax 30, Slowbro 30).
- **Tests C++** (`game/tools/core_tests/tests.cpp`): `ScriptedRng rng({...})` con la cola exacta; `Battle b(d, {MonIt(...)}, {MonAb(...)}, rng); b.Start(); ...; CHECK(rng.Empty());`. Para umbrales exactos de PS usar `b.Mutable(side).hp = X;` y `b.Mutable(side).itemId`, `b.Mutable(side).boosts[...]`, `b.Mutable(side).status`, etc. (patrón ya usado en `item_*` y `m1i_review_regressions`).
- **Nombres de escenario:** prefijo por lote (`h2_`, `h3_`, `h4_`, `h5_`). Los nombres de esta sección son los usados en las sondas temporales de esta investigación y sirven como nombres canónicos para `probe.cjs`.

### 7.2 M1h2 — cintas/placas/orbes + bayas de resistencia (68 objetos)

| Escenario | Equipos / condición | Cola (por turno) | Dorado verificado | Qué demuestra |
|---|---|---|---|---|
| `h2_charcoal_ft` | Charizard @ Charcoal Flamethrower → Snorlax; `h2_noitem_ft` sin objeto | `[0,1,15,99]` | Snorlax 174/235 (61) vs 184/235 (51) | ×4915/4096 en `BasePower`; no es ModifyDamage |
| `h2_scizor_tech_metalcoat` | Scizor (Technician) @ Metal Coat Bullet Punch → Snorlax; variantes `h2_scizor_tech_noitem`, `h2_scizor_swarm_metalcoat`, `h2_scizor_swarm_noitem`, `h2_scizor_tech_muscleband` | `[0,1,15]` | Snorlax 163 / 175 / 186 / 193 / 168 | orden Technician(30) + objeto(15/16); Muscle Band 4505 |
| `h2_pixieplate_gleam` / `h2_noitem_gleam` | Mew @ Pixie Plate Dazzling Gleam → Snorlax | `[0,1,15]` | 201/235 (34) vs 207/235 (28) | placas = cinta de tipo para cualquier portador |
| `h2_occa_super` | Charizard Flamethrower → Scizor @ Occa | `[0,1,15,99]` | Scizor 11/145 (134), Occa consumida | baya de resistencia en ModifyDamage, SE 4x |
| `h2_occa_neutral` | Flamethrower → Snorlax @ Occa | `[0,1,15,99]` | Snorlax 184/235 (51), Occa **intacta** | solo si `typeMod > 0` |
| `h2_chilan_tackle` | Mew Tackle → Snorlax @ Chilan; `h2_nochilan_tackle` | `[0,1,15]` | 224/235 (11) vs 213/235 (22), Chilan consumida | Chilan (Normal) no exige SE |
| `h2_yache_multihit` / `h2_noyache_multihit` | Mew Icicle Spear → Dragonite @ Yache / sin | `[0,0,1,15,1,15]` | 100/166 (22+44) vs 78/166 (44+44) | multigolpe: solo el primer golpe se reduce y la baya se consume |
| `h2_chilan_seismictoss` | Mew Seismic Toss → Snorlax @ Chilan | `[0]` | 185/235, Chilan intacta | daño fijo no pasa por ModifyDamage |
| `h2_normalgem_doublehit` / `h2_nogem_doublehit` | Mew @ Normal Gem Double Hit → Snorlax | `[0,1,15,1,15]` | 185/235 (25+25) vs 197/235 (19+19), gema consumida | gema: `TryPrimaryHit`, ×5325/4096, volátil dura todo el movimiento (ambos golpes) |
| `h2_normalgem_tackle` | Mew @ Normal Gem Tackle → Snorlax | `[0,1,15]` | 207/235 (28), gema consumida | valor 5325 (no 5324) |
| `h2_normalgem_ghost` | Mew @ Normal Gem Tackle → Gengar | `[]` | Gengar 135/135, gema intacta, 0 llamadas | no se consume en inmunidad de tipo |

### 7.3 M1h3 — bayas de stats/curación/estado + hierbas/soporte (27 objetos)

| Escenario | Equipos / condición | Cola | Dorado verificado | Qué demuestra |
|---|---|---|---|---|
| `h3_oran_117` / `h3_oran_118` | Snorlax @ Oran con `hp` fijado 117 / 118 (sonda directa o `Mutable().hp`) | `[]` | 117 → 127/235 (come); 118 → 118/235 (no) | umbral mitad con división entera |
| `h3_sitrus_117` / `h3_sitrus_118` | Snorlax @ Sitrus, hp 117 / 118 | `[]` | 117 → 175/235 (cura 58); 118 no | regresión Sitrus |
| `h3_aguav_4toss` | Mew Seismic Toss → Snorlax @ Aguav, 4 turnos | `[0]`×4 | T1-T3 185,135,85; T4 35 → come → 113/235 (cura 78) | umbral 1/4 y cura floor(maxPS/3) |
| `h3_figy_modest` | Snorlax Modest (−Atk) @ Figy, 4 turnos de Seismic Toss, en T4 elige Splash | `[0]`,`[0]`,`[0]`,`[0,0,0,0]`→ ver detalle | T4: 35 → Figy (cura 78) → 113; Random(2,6)=2 → confusión; en su acción: 33 % raw 0 → autogolpe 26 → 87/235; llamadas T4 `[100,0]`(toss), `[2,6,0,2]`, `[100,0]`, `[16,0]` | confusión por naturaleza activa en gen9 + RNG exacto |
| `h3_figy_owntempo` | igual con Own Tempo | `[0]`×4 | T4 35 → 113/235, sin `[2,6]`, Splash normal | Own Tempo bloquea confusión sin RNG |
| `h3_chesto_spore` | Mew Spore → Snorlax @ Chesto que Tacklea | `[0,0,0,1,15]` | Chesto se come y cura slp; Tackle hace 25 → Mew 150/175 | cura en Update antes de la acción del portador |
| `h3_cheri_twave` | Mew Thunder Wave → Snorlax @ Cheri que Tacklea | `[0,0,1,15]` | llamadas `[100,0],[100,0],[24,1],[16,15]`; sin `random(4)`; Mew 150/175 | cura antes de la acción; no hay chequeo de parálisis total |
| `h3_rawst_wisp`, `h3_pecha_toxic`, `h3_persim_confuse`, `h3_aspear_icebeam` | análogos | ver §5.3.4 | cura y ataca el mismo turno; RNG del estado inicial consumido | cobertura de las 6 bayas de estado |
| `h3_liechi_58` / `h3_liechi_59` | Snorlax @ Liechi hp 58 / 59 | `[]` | 58: come, Atk +1; 59: no | umbral 1/4 |
| `h3_starf_atk` | Snorlax @ Starf 4 Seismic Toss | `[0]`×3 + `[0,0]` | T4 35 → come → `[5,0]` → Atk +2 | Starf: orden `[atk,def,spa,spd,spe]`, `Random(5)` |
| `h3_starf_def` | igual con `[0,1]` en T4 | `[0]`×3 + `[0,1]` | T4 `[5,1]` → Def +2 (Snorlax 35/235, def:2) | índice 1 = Def |
| `h3_lansat_crit` | Snorlax @ Lansat hp 30, T1 Mew Splash, Snorlax Tackle | `[]`, luego `[0,0,15]` (acc Snorlax, crit `[2,0]`, daño) | crit con `random(2)`; Mew 129/175 (46 de daño crítico) | focusenergy +2 critRatio |
| `h3_kee_physical` | Mew Tackle → Snorlax @ Kee | `[0,1,15]` | Snorlax 213/235, Def +1, Kee consumida | Kee: AfterMoveSecondary físico |
| `h3_kee_watergun` / `h3_maranga_watergun` | Mew Water Gun → Snorlax @ Kee / @ Maranga | `[0,1,15]` | Kee intacta (220/235, Def 0); Maranga: SpD +1, consumida (220/235) | categoría física/especial |
| `h3_kee_bulletseed` | Mew Bullet Seed (2 golpes) → Snorlax @ Kee | `[0,0,1,15,1,15]` | Snorlax 207/235, **Def +1 una sola vez**, Kee consumida tras el movimiento | Kee no salta por golpe |
| `h3_whiteherb_cc` | Mew @ White Herb Close Combat → Snorlax | `[0,1,15]` | Snorlax 107/235; Mew Def 0/SpD 0; White Herb consumida | White Herb tras bajada propia |
| `h3_whiteherb_web` | Mew Sticky Web; T2 p2 cambia a Snorlax @ White Herb | `[]`, `[]` | entra, Web −1 Vel → White Herb → Vel 0, objeto vacío | White Herb en switch-in (trampas) |
| `h3_whiteherb_intimidate_switch` | Snorlax @ White Herb activo; p2 cambia a Arcanine (Intimidate); Snorlax Tackle | `[]`, `[0,1,15]` | Atk −1 → White Herb → Atk 0; Tackle 30 → Arcanine 135/165 (sin herb 144/165) | White Herb en cambio del rival (antes de actuar) |
| `h3_mirrorherb_swordsdance` | Snorlax @ Mirror Herb vs Mew Swords Dance | `[]` | Snorlax Atk +2, herb consumida | copia boosts del rival |
| `h3_mirrorherb_dragondance` | igual vs Dragon Dance | `[]` | Snorlax Atk +1, Spe +1, herb consumida | copia múltiples stats |
| `h3_mirrorherb_own_curse` | Snorlax @ Mirror Herb usa Curse | `[0]` | Snorlax Atk+1/Def+1/Spe−1, herb **intacta** | no copia boosts propios |
| `h3_mirrorherb_web` | Snorlax @ Mirror Herb entra con Sticky Web | `[]` | Spe −1, herb intacta | no copia bajadas |
| `h3_mirrorherb_cap` | Snorlax @ Mirror Herb a +6 Atk, rival Swords Dance | `[]` | `-enditem Mirror Herb`, boost +0 | consume aunque esté al tope |
| `h3_cloak_rockslide` / `h3_nocloak_rockslide` | Mew Rock Slide → Snorlax @ Covert Cloak / sin | `[0,1,15]` (+`[100,0]` sin capa) | 195/235 (40); con capa calls `[100,0],[24,1],[16,15]` (sin roll de flinch); sin capa `+[100,0]` y flinchea | Covert Cloak filtra secundarios y **ahorra** el Random(100) |
| `h3_cloak_flamecharge` | Mew Flame Charge → Snorlax @ Covert Cloak | `[0,1,15,0]` | Mew Spe +1, roll `[100,0]` consumido | secundario con `self` no se bloquea |
| `h3_cloak_kingsrock_firepunch` | Mew King's Rock Fire Punch → Snorlax @ Covert Cloak | `[0,1,15]` | sin ninguna tirada de secundario; sin brn/flinch | King's Rock añadido también se filtra |
| `h3_goggles_spore` | Mew Spore → Snorlax @ Safety Goggles | `[]` | calls vacío; Snorlax despierto 235/235 | TryHit de polvo antes de precisión, sin RNG |
| `h3_goggles_sand` | Mew Sandstorm → Snorlax @ Safety Goggles | `[]`, `[]` | Mew 175→165→155; Snorlax 235 intacto | inmunidad a arena/granizo |
| `h3_amulet_growl` | Mew Growl → Snorlax @ Clear Amulet | `[0]` | Snorlax Atk 0; Growl falla | bloquea bajada de estado |
| `h3_amulet_web` | Snorlax @ Clear Amulet entra con Sticky Web | `[]` | Spe 0; objeto intacto | bloquea Sticky Web (source = rival) |
| `h3_amulet_closecombat` | Mew @ Clear Amulet Close Combat | `[0,1,15]` | Mew Def −1, SpD −1 | no bloquea bajadas propias |
| `h3_amulet_shadowball` | Mew Shadow Ball → Blastoise @ Clear Amulet | `[0,1,15,0]` | daño normal; SpD 0; calls incluyen `[100,0]` | bloquea secundario de bajada pero consume la tirada |
| `h3_micle_83` / `h3_micle_84` | Snorlax @ Micle a 35 tras 4 Seismic Toss; T5 Thunder | `[0]`×4, luego `[83,1,15,99]` / `[84,...]` | Micle se come en el residual de T4; T5 83 acierta / 84 falla; objeto consumido | Micle: residual último, accuracy ×4915/4096 (70→84), se consume aunque falle |

### 7.4 M1h4 — precisión/crítico, flinch/RNG/turno, reacción y objetos raros (67 objetos)

| Escenario | Equipos / condición | Cola | Dorado verificado | Qué demuestra |
|---|---|---|---|---|
| `h4_scopelens_crit` / `..._nocrit` | Mew @ Scope Lens Tackle → Snorlax | `[0,0,15]` / `[0,1,15]` | crit: calls `[100,0],[8,0],[16,15]`, Snorlax 202/235 (33); no crit: `[8,1]`, 213/235 (22) | Scope Lens +1 critRatio (1/8) |
| `h4_widelens_hydro` | Mew @ Wide Lens Hydro Pump → Snorlax | `[87,1,15,99]` / `[88,...]` | 87 acierta (196/235), 88 falla (`-miss`, 235) | precisión 80→88 |
| `h4_brightpowder_hydro` | Mew Hydro Pump → Snorlax @ Bright Powder | `[71,1,15,99]` / `[72,...]` | 71 acierta (196), 72 falla | 80→72 |
| `h4_widelens_brightpowder` | Mew @ Wide Lens Hydro Pump → Snorlax @ Bright Powder | `[78,1,15,99]` / `[79,...]` | 78 acierta, 79 falla | encadenado en un solo modify: 80→79 |
| `h4_zoomlens_slow` | Snorlax @ Zoom Lens Hydro Pump → Mew | `[95,1,15,99]` / `[96,...]` | 95 acierta (Mew 145/175), 96 falla | Zoom Lens 80→96 moviendo segundo |
| `h4_zoomlens_fast` | Mew @ Zoom Lens Hydro Pump → Snorlax | `[80,1,15,99]` | falla (calls solo `[100,80]`) | Zoom Lens no aplica si mueve primero (80) |
| `h4_metronome_item` | Mew @ Metronome Tackle → Snorlax, 4 turnos | `[0,1,15]`×4 | Snorlax 213 → 187 → 156 → 121 (22, 26, 31, 35) | 1x, 1.2x, 1.4x, 1.6x consecutivos |
| `h4_kingsrock_firepunch` | Mew @ King's Rock Fire Punch → Snorlax | `[0,1,15,0,0]` / `[0,1,15,99,0]` | 5 llamadas: `[100,0],[24,1],[16,15],[100,burn],[100,flinch]`; raw 0 en la 4ª = brn, raw 0 en la 5ª = flinch | orden de secundarios; añade flinch 10 % |
| `h4_kingsrock_ironhead` | Mew @ King's Rock Iron Head → Snorlax | `[0,1,15,0]` | 4 llamadas (un solo secundario); flinch | no duplica si ya hay flinch |
| `h4_kingsrock_bulletseed` | Mew @ King's Rock Bullet Seed → Snorlax | `[0,0,1,15,0,1,15,99]` | 8 llamadas: `... [100,0]` (flinch golpe 1), `[24,1],[16,15],[100,99]` (golpe 2) | flinch añadido se tira por golpe |
| `h4_kingsrock_growl` | Mew @ King's Rock Growl → Snorlax | `[0]` | calls `[100,0]` solo | estado: no añade |
| `h4_kingsrock_seismictoss` | Mew @ King's Rock Seismic Toss → Snorlax | `[0,0]` | calls `[100,0],[100,0]`; `cant Snorlax flinch` | daño fijo: el flinch añadido sí se tira |
| `h4_kingsrock_stoneaxe` | Mew @ King's Rock Stone Axe → Snorlax | `[0,1,15,99,99]` | 5 llamadas: `... [100,99]` (secundario vacío) `[100,99]` (flinch) | `secondary:{}` + añadido = dos tiradas |
| `h4_loadeddice_bs_5` | Mew @ Loaded Dice Bullet Seed → Snorlax | `[0,0,0,1,15]`×5 | calls `[100,0],[20,0],[2,0]` + 5 pares crit/daño; 5 golpes; Snorlax 165/235 (5×14) | Random(20) + Random(2) solo si <4 |
| `h4_loadeddice_bs_r13` | igual | `[0,13,1]` + 4 pares | 4 golpes; Snorlax 179/235 | raw 13 → 3 → 5−1=4 |
| `h4_loadeddice_bs_r14` | igual | `[0,14]` + 4 pares | 4 golpes; Snorlax 179/235; **sin** llamada `[2]` | raw ≥14: no tira Random(2) |
| `h4_loadeddice_popbomb` | Mew @ Loaded Dice Population Bomb → Snorlax | `[0,3]` + 7 pares; `[0,6]` + 4 pares | 7 golpes (Snorlax 158/235) / 4 golpes (191/235); calls `[100,0],[7,3]` / `[7,6]` | 10 − Random(7); sin multiaccuracy (una sola tirada de precisión) |
| `h4_loadeddice_tripleaxel` | Mew @ Loaded Dice Triple Axel → Snorlax | `[0,1,15,1,15,1,15]` | 3 golpes (6+22+33=61; Snorlax 169/235); calls `[100,0]` + 3×(crit,daño) | multiaccuracy eliminada |
| `h4_focusband_lethal` | Mew Seismic Toss → Snorlax @ Focus Band; 4 turnos no letales + T5 letal | `[0,1]`×4, `[0,0]` | T1-T4: `[100,0],[10,1]` cada uno, PS 185/135/85/35; T5 `[100,0],[10,0]` → `-activate Focus Band`, Snorlax 1/235 | Random(10) por paquete de daño; raw 0 salva a 1 PS |
| `h4_focusband_fail` | igual T5 con `[0,1]` | `[0,1]`×4, `[0,1]` | T5 cae a 0 | raw ≠ 0 no salva |
| `h4_focusband_1hp` | tras sobrevivir a 1 PS, Bullet Seed 2 golpes | `...`, luego `[0,0,1,15,0,1,15,0]` | 2× `-activate Focus Band`; Snorlax sigue a 1/235 | a 1 PS el daño se hace 0 |
| `h4_focusband_burn` | Snorlax @ Focus Band quemado (Will-O-Wisp) | `[0,0]` (T1), `[]` (T2, T3) | T1 llamadas `[100,0]` (WoW) `[10,0]` (tick brn); cada residual `[10,0]` | Focus Band consume Random(10) también en daño indirecto (no puede salvar) |
| `h4_quickclaw_first` | Snorlax @ Quick Claw Tackle vs Mew Tackle | `[0,0,1,15,0,1,15]` | calls `[5,0]` primero; Snorlax mueve primero: Mew 150/175 (25), Snorlax 213/235 (22) | Quick Claw: Random(5), +0.1 prioridad |
| `h4_quickclaw_fail` | igual | `[1,0,1,15,0,1,15]` | `[5,1]`; Mew primero; mismos PS finales | raw ≠ 0 no activa |
| `h4_quickclaw_quickattack` | Snorlax @ Quick Claw Quick Attack vs Mew Tackle | `[0,1,15,0,1,15]` | `[5,0]` + `-activate` igualmente; Mew 144/175 | quirk: también tira/activa con prioridad +1 |
| `h4_laggingtail_order` | Mew @ Lagging Tail Tackle vs Snorlax Tackle | `[0,1,15,0,1,15]` | Snorlax mueve primero (Mew 150/175; Snorlax 213/235) | -0.1 prioridad sin RNG |
| `h4_custap_order` | Mew Seismic Toss ×4; T5 ambos Tackle, Snorlax @ Custap | `[0]`×4, `[0,1,15,0,1,15]` | T1-T4 Custap intacta (35 PS); T5 `-enditem Custap Berry [eat]`, `-activate`, Snorlax primero: Mew 150, Snorlax 213 | Custap se come al elegir movimiento, no en Update/residual |
| `h4_custap_quickattack` | igual pero T5 Snorlax usa Quick Attack | `[0,1,15,0,1,15]` | Custap se come igualmente | quirk: prioridad +1 también dispara |
| `h4_bigroot_gigadrain` / `h4_nobigroot_gigadrain` | T1 Snorlax Tackle a Mew (150/175); T2 Mew @ Big Root / sin Giga Drain | T1 `[0,1,15]`, T2 `[0,1,15]` | T2 ambos: Snorlax 208/235 (27); Mew 168 (cura 18) vs 164 (cura 14) | Big Root 5324 aplicado al drenaje |
| `h4_shellbell_tackle` | Mew @ Shell Bell dañado (150) Tackle | `[0,1,15]` | Snorlax 213/235 (22); Mew 152/175 (+2) | Shell Bell floor(daño/8) |
| `h4_shellbell_bulletseed` | igual, Bullet Seed 2 golpes | `[0,0,1,15,1,15]` | Snorlax 207/235 (28 total); Mew 153/175 (+3) | totalDamage de todos los golpes |
| `h4_throatspray_hypervoice` | Mew @ Throat Spray Hyper Voice | `[0,1,15]` | Snorlax 203/235; Mew SpA +1, objeto consumido | sound + AfterMoveSecondarySelf |
| `h4_throatspray_howl` | Mew @ Throat Spray Howl | `[]` | Mew Atk +1 y SpA +1, objeto consumido | movimiento de estado con sound |
| `h4_weaknesspolicy_thunderbolt` | Pikachu Thunderbolt → Blastoise @ WP | `[0,1,15,99]` | Blastoise 94/154 (60); WP consumida; Atk +2/SpA +2 | WP en DamagingHit, SE |
| `h4_weaknesspolicy_bulletseed` | Mew Bullet Seed (2) → Blastoise @ WP | `[0,0,1,15,1,15]` | 154→132 (WP salta, +2/+2) → 110 | se consume en el primer golpe SE |
| `h4_weaknesspolicy_ko` | Pikachu Thunderbolt → Blastoise L5 @ WP | `[0,1,15,99]` | Blastoise 0/24, WP intacta | si cae, no salta |
| `h4_weaknesspolicy_seismictoss` | Mew Seismic Toss → Mew @ WP (mejor Snorlax/Blastoise para evitar empate) | `[0]` | PS −50, WP intacta | daño fijo excluido |
| `h4_airballoon_eq` | Mew Earthquake → Snorlax @ Air Balloon | `[]` | `-immune`, 0 llamadas, globo intacto | inmunidad a Tierra |
| `h4_airballoon_tackle_eq` | T1 Mew Tackle, T2 Earthquake | `[0,1,15]`, `[0,1,15]` | T1 Snorlax 213/235 y globo pincha; T2 Earthq 44 → 191/235 | pincha con cualquier dañino |
| `h4_airballoon_arrows` | Mew Thousand Arrows → Snorlax @ Air Balloon | `[0,1,15]` | Snorlax 187/235 (48), globo pincha | ignora inmunidad y pincha |
| `h4_airballoon_hazards` | SR+Spikes+TSpikes+Web en lado de p2; entra Snorlax @ Air Balloon | `[]` | solo SR: 235→206; Spikes/TSpikes/Web no; globo intacto | Air Balloon es ungrounded |
| `h4_utilityumbrella_sun` | Charizard (Drought) Flamethrower → Snorlax @ Utility Umbrella; variantes atacante/defensor/sin | `[0,1,15,99]` | sin paraguas: 76 (159/235); paraguas en defensor: 51 (184/235); paraguas en atacante: 76 (159/235) | `WeatherModifyDamage` usa clima efectivo del defensor |
| `h4_utilityumbrella_water_sun` | Blastoise (Drought) Water Gun → Snorlax | `[0,1,15]` | sin paraguas 9 (226/235); paraguas defensor 19 (216/235) | ídem para supresión de Agua |
| `h4_utilityumbrella_rain_thunder` | T1 Rain Dance; T2 Mew Thunder → Snorlax | `[]`, luego `[0,1,15,99]` (paraguas en objetivo) / `[1,15,99]` (sin paraguas) | con paraguas en objetivo: calls `[100,0],[24,1],[16,15],[100,99]` (precisión 70 tirada), 39 de daño (196/235); sin paraguas: calls `[24,1],[16,15],[100,99]` (sin tirada de precisión, `accuracy = true`), 39 | Thunder/Hurricane miran `target.effectiveWeather()` |
| `h4_utilityumbrella_sun_thunder` | T1 Sunny Day; T2 Thunder con/sin paraguas en objetivo | `[]`, `[69,1,15,99]` / `[49,...]` | con paraguas: 70 (raw 69 acierta, 70 falla); sin: 50 (raw 49 acierta) | en sol con paraguas no baja a 50 |
| `h4_utilityumbrella_sun_freeze` | T1 Sunny Day; T2 Ice Beam→Snorlax con/sin paraguas | `[]`, `[0,1,15,0,(5,0)]` | con paraguas: `-status frz` y se descongela en su acción (`[5,0]`); sin: `artificial status immunity` | inmunidad a congelación en sol usa clima efectivo del objetivo |
| `h4_utilityumbrella_solarpower` | T1 Sunny Day; T2 Mew Splash; Snorlax Solar Power con/sin paraguas | `[]`,`[]` | con paraguas: 235/235; sin: 206/235 (−29) | habilidad del portador ignora sol |
| `h4_utilityumbrella_dryskin_rain` | T1 Tackle (Snorlax 213); T2 Rain Dance, Snorlax Dry Skin con/sin paraguas | T1 `[0,1,15]`, T2 `[]` | con paraguas sigue 213; sin paraguas cura a 235/235 | Dry Skin ignora lluvia con paraguas |
| `h4_utilityumbrella_swiftswim` | Kingdra (Swift Swim) con/sin paraguas vs Mew en lluvia | `[]`, `[]` | sin paraguas Kingdra mueve antes (Swift Swim ×2); con paraguas Mew (100>85) mueve antes | EffectiveSpeed usa clima efectivo del portador |
| `h4_punchglove_perrserker` | Perrserker (Tough Claws) Ice Punch → Snorlax | `[0,1,15,99]` | Tough Claws solo 56 (179/235); + Punching Glove 48 (187/235); sin hab 44 (191); Punching Glove sin hab 45 (190) | Punching Glove borra contact → pierde Tough Claws; base 4506 |
| `h4_punchglove_helmet` / `h4_pads_helmet` / `h4_nopads_helmet` | Mew Ice Punch/Tackle vs Snorlax @ Rocky Helmet | `[0,1,15,(99)]` | con Punching Glove: Mew 175/175; con Protective Pads: 175/175; sin: 146/175 (−29) | sin contacto / sin efectos de contacto |
| `h4_blacksludge_muk` | Mew Seismic Toss → Muk @ Black Sludge | `[0]`×2 | T1 Muk 180→130 (50), residual +11 (141); T2 91→102 | cura floor(maxPS/16) a Veneno |
| `h4_blacksludge_snorlax` | Mew Seismic Toss → Snorlax @ Black Sludge | `[0]` | 235→185, residual −29 (156) | daño floor(maxPS/8) a no-Veneno |
| `h4_flameorb_burn` | Snorlax @ Flame Orb Splash ×3 | `[]`×3 | T1 residual `-status brn` (sin daño); T2 221/235; T3 207/235 | orden 28/3, no daña el mismo turno |
| `h4_toxicorb` | Snorlax @ Toxic Orb ×3 | `[]`×3 | T1 `-status tox`; T2 221; T3 193 (14, 28) | tox con contador 1 |
| `h4_blunderpolicy_miss` | Mew @ Blunder Policy Hydro Pump→Snorlax | `[99,1,15,99]` | calls `[100,99]`; `-enditem`; Mew Spe +2 | fallo de precisión |
| `h4_absorbbulb` / `h4_cellbattery` / `h4_snowball` / `h4_luminousmoss` | Mew Water Gun/Thunderbolt/Ice Beam/Water Gun → Snorlax con el objeto | `[0,1,15(,99)]` | +1 SpA / +1 Atk / +1 Atk / +1 SpD; objeto consumido; Snorlax 220/203/203/220 | reacción al tipo del golpe |
| `h4_adrenaline_lead` | Snorlax @ Adrenaline Orb vs Arcanine Intimidate | `[]` | Snorlax Atk −1, Spe +1, objeto consumido | +1 Vel tras Intimidate |
| `h4_enigma_slowbro` / `h4_enigma_not` | ver §5.2.2 | `[0,1,15,99]` / `[0,1,15]` | 96→138 (cura 42) / 161 sin consumir | Enigma tras golpe SE |

### 7.5 M1h5 — objetos de especie (opcional)

No se ejecutaron sondas propias en esta investigación (fórmulas directas de `items.js`), pero las sondas a añadir son mecánicas:

| Escenario | Enfrentamiento | Qué debe verse |
|---|---|---|
| `h5_lightball_thunderbolt` | Pikachu @ Light Ball Thunderbolt → Blastoise vs sin objeto | Daño ×~2 (SpA ×2 antes de la fórmula); Pikachu-Alola también; Pichu/Raichu no |
| `h5_thickclub_eq` | Marowak @ Thick Club Earthquake → Snorlax vs sin | Daño ×~2 (Atk ×2); Marowak-Alola también; Cubone también |
| `h5_deepseatooth_watergun` | Clamperl @ Deep Sea Tooth Water Gun vs sin | SpA ×2; Deep Sea Scale: resistencia a especial ×2 |
| `h5_quickpowder_order` | Ditto @ Quick Powder vs Mew en orden de turno | Vel ×2 (Ditto 48×2=96 vs Mew 100 → sigue por detrás; usar especie con Vel 30–48 para ver el cambio) |
| `h5_luckypunch_chansey` | Chansey @ Lucky Punch Tackle vs Chansey sin | Tirada de crítico pasa de `random(24)` a `random(8)`... (`critRatio 1+2=3` → `random(2)`); Blissey no |
| `h5_leek_sirfetchd` | Sirfetch'd @ Leek Tackle vs sin | `random(2)` (critRatio 3) |

### 7.6 Agrupación recomendada en slices

| Slice | Contenido | Dependencias de motor | Esfuerzo |
|---|---|---|---|
| **M1h2a — mejoras de tipo 1.2x** | 18 cintas + 17 placas + 5 inciensos + 7 orbes/Soul Dew + 3 máscaras (50) | `CalcDamage` (`bpMod` en orden, tipo y especie) + tabla por id | Bajo |
| **M1h2b — bayas de resistencia** | 18 bayas + Enigma | `CalcDamage` mutable/consumo, ModifyDamage, hook `Hit` para Enigma | Medio |
| **M1h3a — `RunUpdate` + bayas de stats/curación/estado + Leppa** | 9 stats + 6 curación + 6 estado + Leppa (22) | Generalizar `TrySitrus` → `RunUpdate` (orden por velocidad y puntos de llamada), `ApplyVolatileConfusion`, naturaleza | Medio |
| **M1h3b — hierbas y soporte** | White Herb, Mirror Herb, Covert Cloak, Safety Goggles, Clear Amulet (5) | `flags.powder`, hooks `AfterMove`/`TryHit`/`TryBoost`/`ModifySecondaries`, campos en `BattlePokemon` | Medio |
| **M1h4a — potencia/precisión/crítico** | Muscle Band, Wise Glasses, Scope Lens, Razor Claw, Wide Lens, Zoom Lens, Bright Powder, Lax Incense (8) + Micle y Blunder Policy | `CalcDamage` (bpMod 16, critRatio, ModifyAccuracy encadenado), `MoveData` flags no | Bajo-Medio |
| **M1h4b — flinch/RNG/turno** | King's Rock, Razor Fang, Focus Band, Loaded Dice, Quick Claw, Custap, Lagging Tail, Full Incense, Blunder Policy, Micle (10) | Hook daño (Focus Band), secundarios dinámicos, orden de turno con prioridad fraccionaria, `Random(10)` en daño indirecto | Medio-Alto |
| **M1h4c — reacción/curación/soporte** | Shell Bell, Big Root, Throat Spray, Weakness Policy, Absorb Bulb, Cell Battery, Luminous Moss, Snowball, Adrenaline Orb, Jaboca, Rowap, Metronome (objeto), Air Balloon, Utility Umbrella, Protective Pads, Punching Glove, Black Sludge, Flame Orb, Toxic Orb, Sticky Barb (20) | `flags.sound`/`punch`, `EffectiveWeather`, `IsGrounded`, `AfterMoveSecondarySelf`, clima | Medio |
| **M1h4d — gemas** | 18 gemas | `TryPrimaryHit`, volátil `gem` hasta residual (afecta a todos los golpes del movimiento) | Bajo-Medio |
| **M1h4e — opcionales** | Iron Ball, Macho Brace, 6 Power items, Float Stone, Ring Target (10) | `EffectiveSpeed`, peso, efectividad de tipos | Bajo (deseable) |
| **M1h5 — objetos de especie (opcional)** | Light Ball, Thick Club, Deep Sea Tooth/Scale, Metal Powder, Quick Powder, Lucky Punch, Stick, Leek (9) | `CalcDamage` stat mods, `EffectiveSpeed`, critRatio | Bajo |

---

---

## 8. Riesgos y gotchas (lista de comprobación para la implementación)

1. **`Update` no es «al final del turno».** En Showdown se llama: tras el lote de entrada (trampas+habilidad), tras **cada golpe** de un movimiento (incluido el único golpe de un movimiento normal, y también movimientos de estado), tras el retroceso, tras el evento de clima en mitad del residual, y tras **cada acción** de la cola. Recorre los activos por velocidad. De ahí que:
   - las bayas de estado curen **antes** de que el portador actúe ese mismo turno si el rival lo estado-ificó con su acción;
   - Leppa se dispare al gastar el último PP en la acción;
   - las bayas de stats/curación puedan dispararse entre golpes de un multigolpe (Sitrus/Oran/etc. tras el golpe 1 curan antes del golpe 2; la baya de resistencia, en cambio, se consume dentro del cálculo del golpe 1 y el golpe 2 ya va completo).
   - Un Pokémon que cae durante el lote/residual no come baya (ya pasa con Zidra).
2. **Excepciones al `onUpdate`:** Kee/Maranga van en `AfterMoveSecondary` (una vez por movimiento, no por golpe); Micle va en `onResidual` **sin order** (último del residual); Custap y Quick Claw van en `FractionalPriority` (al construir la cola del turno); Focus Band/Sash/Enigma/Jaboca/Rowap/Weakness Policy/Absorb Bulb/Cell Battery/Luminous Moss/Snowball van en eventos de daño (`Damage`/`DamagingHit`/`Hit`); Covert Cloak va en `ModifySecondaries`; White/Mirror Herb en `AfterMove`/residual 29/switch-in; Safety Goggles en `TryHit`/`Immunity`.
3. **Magic Guard:** bloquea todo daño indirecto (`IndirectDamage` ya lo hace: clima, trampas; añadir Black Sludge no-Veneno, Sticky Barb, retrocesos de Casco/Vidafera). **No** impide el estado de Flame Orb/Toxic Orb ni el daño de ataques. En Showdown, un atacante con Magic Guard tampoco recibe daño de Jaboca/Rowap (y esas bayas no se consumen). Un Focus Band en un Pokémon con Magic Guard no recibe paquetes de daño residual → no tira `Random(10)` por ellos.
4. **Habilidades no modeladas que alteran objetos:** Unnerve (impide comer bayas), Klutz (ignora objetos), Ripen (duplica efecto de bayas y `basePower` de Natural Gift), Gluttony (umbral 1/2 en lugar de 1/4), Harvest/Cheek Pouch/Cud Chew (reciclado), Pickpocket/Sticky Hold/Magician/Symbiosis (robo/intercambio), Contrary (invierte etapas; interacciona con Clear Amulet), Sheer Force (suprime `AfterMoveSecondarySelf` y secundarios; en Showdown un movimiento con Sheer Force no activa Life Orb/Shell Bell/Throat Spray/Kee/Maranga). No implementarlas ahora, pero **no** asumir que los objetos son independientes de ellas en el futuro.
5. **Covert Cloak cambia la cola de RNG:** los secundarios filtrados **no** tiran `Random(100)`. Si el motor tirase primero y filtrara después, los tests de RNG fallarían. Los secundarios con `self` se conservan y se tiran; el `secondary: {}` vacío se filtra; el `self` de nivel superior (Close Combat, Overheat, Diamond Storm) y los efectos primarios no se filtran. Con capa + King's Rock no hay ninguna tirada de secundario.
6. **King's Rock / Razor Fang:** el flinch añadido se tira **por golpe** en multigolpe y también con **daño fijo** (Seismic Toss). No se añade si ya hay un secundario con `volatileStatus === "flinch"`, ni en movimientos de estado. Se añade al final de `secondaries[]` (después de los secundarios originales; con `secondary:{}` hay dos tiradas). En la rama de daño fijo del motor (líneas 1396-1473) hoy no se ejecuta `runSecondaries`: habrá que hacerlo (al menos para el flinch añadido).
7. **Gemas:** el volátil `gem` dura hasta el residual (no se consume por golpe): **potencia todos los golpes** del movimiento multigolpe aunque la gema se consuma en el primer `TryPrimaryHit`. Su `onBasePower` tiene prioridad 0 (después de todo lo demás). No se consume con estado/inmunidad/fallo/protección; `target === source` y `pledgecombo` excluidos. Multiplicador exacto 5325/4096.
8. **Bayas de resistencia:** se consumen **dentro** de `ModifyDamage` (no en `onBasePower`), solo si el daño se calcula de verdad y `typeMod > 0` (multiplicador neto > 1; Chilan no exige SE). No se activan con daño fijo (la rama de daño fijo sale antes de `modifyDamage`), ni con estado, ni en inmunidades. En multigolpe solo el primer golpe se reduce. El crítico se multiplica antes. `CalcDamage` recibe `const`; hay que hacerlo mutable o devolver el consumo para vaciar la baya en el momento adecuado (si el golpe es letal, la baya debe quedar consumida igualmente).
9. **Orden en `BasePower`:** Technician 30 → **Punching Glove 23** → Tough Claws/Sand Force 21 → Dry Skin 17 → **Muscle Band/Wise Glasses 16** → **cintas/placas/inciensos/orbes/máscaras 15** → **gema 0**. Con 2 modificadores da igual, con 3+ el redondeo de `chainMod` puede variar 1 punto. Valores: 4915 (1.2x), 4505 (1.1x), **4506** (Punching Glove), 5325 (1.3x gema), 5324 (1.3x Life Orb/Big Root).
10. **Punching Glove vs Protective Pads (no confundir):** Punching Glove **borra `flags.contact`** (afecta a Tough Claws y Fluffy, que lo pierden, además de Casco Dentado/Sticky Barb/Static…) y añade ×4506 a `flags.punch`. Protective Pads **no** borra `flags.contact`: Tough Claws/Fluffy siguen aplicando; solo `checkMoveMakesContact` devuelve `false` para efectos de contacto sobre el defensor y sobre el atacante (Casco Dentado, Sticky Barb, Pickpocket…). Verificado con Perrserker (Tough Claws + Punching Glove: 48 de daño frente a 56 solo con Tough Claws y 44 sin habilidad).
11. **Precisión:** incluso los movimientos de precisión 100 consumen `Random(100)` (el motor ya lo hace). `ModifyAccuracy` (Bright Powder/Lax Incense 3686 y Sand Veil/Snow Cloak 3277 del defensor; Wide Lens 4505 y Zoom Lens 4915 del atacante) se encadena en **un solo** modificador y se aplica **antes** de las etapas con `modify`. En golpes 2+ de `multiaccuracy` solo se aplica si el float es entero (regla de `runEvent`; ya se hace para Sand Veil/Snow Cloak). Micle va en el evento `Accuracy` **después** de las etapas y se consume aunque el movimiento falle después. Zoom Lens exige que el objetivo no tenga movimiento pendiente (`!pendingMove[foe]`; si el objetivo cambió este turno, no tiene movimiento pendiente y Zoom Lens aplica).
12. **Crítico:** `critRatio` final = clamp(`move.critRatio` + Scope Lens/Razor Claw +1 + Lucky Punch/Stick/Leek +2 condicional + Focus Energy/Lansat +2, 0, 4); tabla `[0,24,8,2,1]`. Con ratio 4 se llama igualmente a `Random(1)` (consume un valor de la cola en `ScriptedRng`). `willCrit` no tira. El volátil de Lansat/Focus Energy se pierde al cambiar.
13. **Focus Band:** tira `Random(10)` **siempre** que el portador reciba un paquete de daño (`onDamage`), aunque no sea letal y aunque el efecto no sea un movimiento (quemadura/veneno/clima/retroceso: en esos casos no puede salvar, pero la tirada se consume). Solo salva si `raw == 0 && daño >= hp && effect.effectType === "Move"` (ataques y autogolpe de confusión); a 1 PS devuelve 0 de daño y sigue a 1 PS. No se consume. En el motor, `IndirectDamage` y los ticks de estado/clima (que hoy restan PS directamente) tendrían que tirar `Random(10)` si el objetivo lleva Focus Band para paridad exacta de RNG; si no se hace, documentar la divergencia.
14. **Quick Claw / Custap / Lagging Tail:** se evalúan en la cola del turno, **antes** de cambios y movimientos, y para **cualquier** movimiento (el `priority` del handler es el `relayVar` 0, no la prioridad del movimiento: por eso Quick Claw tira `Random(5)` y Custap se come incluso con Quick Attack o Swords Dance). Quick Claw: `Random(5)==0` → +0.1; Custap: `hp <= maxHp/4` → come y +0.1 (no se come en Update/residual); Lagging Tail/Full Incense: −0.1. Comparar `prioridad + fracción` antes que velocidad; si dos llevan Quick Claw se tira p1 y luego p2. La tirada de Quick Claw ocurre aunque el portador no llegue a actuar.
15. **Loaded Dice:** sigue tirando `Random(20)`; `Random(2)` solo si el muestreo da 2 o 3 (raw < 14), con `5 - Random(2)`; si da 4/5 no hay segunda tirada. Population Bomb: `10 - Random(7)` (4..10) y sin multiaccuracy (una sola tirada de precisión); Triple Kick/Axel: una sola tirada de precisión y 3 golpes.
16. **Starf Berry:** el orden de la lista es `[atk, def, spa, spd, spe]` (orden de `pokemon.boosts`), solo stats < +6; `Random(len)`; +2 con tope +6. Si todo está a +6 no tira RNG pero consume la baya. `h3_starf_def` (raw 1) → Def +2 (verificado).
17. **Bayas curativas (Aguav/Wiki/Mago/Figy/Iapapa):** en Showdown 0.11.11 **sí** confunden si la naturaleza baja la stat correspondiente, y la confusión puede provocar autogolpe en la misma acción del portador. La confusión tira `Random(2,6)`; Own Tempo la bloquea **sin** tirar; si ya está confundido no se tira. Naturalezas: ver §5.3.3.
18. **Bayas de estado vs Baya Ziuela:** Lum cura al instante dentro de `ApplyStatus`/`ApplyVolatileConfusion` (ya modelado); Cheri/Chesto/Pecha/Rawst/Aspear/Persim curan en el siguiente `Update`. El RNG de la inflicción (p. ej. `Random(2,5)` del sueño, `Random(2,6)` de la confusión) ya se consumió antes de curar.
19. **White Herb / Mirror Herb / Clear Amulet / Sticky Web:** White Herb se dispara en entrada, cambio de cualquiera, tras cualquier movimiento (`onAnyAfterMove`) y residual 29; Mirror Herb acumula subidas del rival y las aplica en `onAnyAfterMove`/residual 29/switch-in (se consume aunque esté a +6, aplicando +0; no copia bajadas ni boosts propios); Clear Amulet bloquea bajadas de **otro** (incluida **Sticky Web**, porque pasa el activo rival como `source`) pero no las propias; un movimiento de estado cuyas bajadas se bloquean todas cuenta como fallido («did nothing»).
20. **Air Balloon:** `isGrounded()` false → inmune a Tierra (salvo `ignoreImmunity`, p. ej. Thousand Arrows que golpea y pincha), a Spikes, Toxic Spikes y Sticky Web; **no** a Stealth Rock. Se pincha con cualquier golpe dañino (no con estado/fallo/inmunidad) y deja de dar inmunidad al instante.
21. **Utility Umbrella:** es un clima efectivo **por Pokémon** (solo sol/lluvia): el daño de Fuego/Agua y la inmunidad a congelación en sol y la precisión de Thunder/Hurricane miran el clima efectivo del **defensor/objetivo**; Hydro Steam mira el del atacante; las habilidades del portador (Swift Swim, Chlorophyll, Dry Skin, Rain Dish, Solar Power, Hydration…) y sus movimientos de clima miran el suyo. Arena/nieve/granizo no se ignoran. Thunder en lluvia contra objetivo con paraguas pierde el «acierta siempre» (vuelve a 70 y tira precisión); en sol contra objetivo con paraguas queda en 70 (no 50).
22. **Metronome (objeto):** el contador solo sube si el mismo `move.id` tuvo éxito el turno anterior (`moveLastTurnResult`); cambiar de movimiento, fallar (precisión/inmunidad/estado fallido) o cambiar de Pokémon lo reinician. La primera vez es 4096 (1x), la segunda 4915 (1.2x), etc.
23. **Rama de daño fijo del motor (líneas 1396-1473):** hoy aplica Banda Focus, Casco Dentado, Zidra y Vidafera. Para paridad con Showdown hay que añadirle: tirada de Focus Band (y su posible salvación), secundarios añadidos por King's Rock (flinch), Shell Bell (`totalDamage`), Kee/Maranga (AfterMoveSecondary), y **no** añadirle bayas de resistencia/Weakness Policy/Enigma (no pasan por `ModifyDamage`/`DamagingHit`/`Hit` con `typeMod`). Ojo: la condición de Enigma es `typeMod > 0` y en daño fijo Showdown no lo calcula (verificado con Seismic Toss vs Snorlax).
24. **PP y Leppa:** el motor usa PP base (Hydro Pump 5, Tackle 35) y Showdown en batalla aplica PP Ups por defecto (8 / 56). En los tests C++ el tope de Leppa es el `pp` del motor; en sondas Showdown, el `maxpp` de Showdown. La diferencia es previa a los objetos; no mezclar valores entre ambos al comparar.
25. **Cola de RNG y empates:** evitar especies con la misma velocidad (Mew/Charizard 100, Mew/Mew, Snorlax/Snorlax…); Showdown mete llamadas de desempate (`random(0,2)` y similares) que descolocan la cola. Recuerda las tiradas de precisión de movimientos de 100 %, el `Random(1)` del crítico ratio 4, el `Random(10)` de Focus Band en residuales, el `Random(5)` de Quick Claw al inicio del turno y las tiradas de secundarios por golpe. En C++ comprobar `rng.Empty()` al final de cada caso.
26. **Eventos y API:** `CalcDamage` es libre y `const`; `ApplyBoosts` no distingue hoy el origen «rival» más que por `sourceSide` (suficiente para Clear Amulet, pero cuidado con `sourceSide == -1` o llamadas de residuales); `ApplyStatus` emite `Failed` en intentos fallidos (los orbes de residual no deberían contar como fallo de movimiento); `runSecondaries` no existe en la rama de daño fijo; no hay hook `DamagingHit` ni `Hit` (Enigma, WP, Absorb Bulb…); no hay `RunUpdate` genérico. Casi todo el trabajo de M1h3/M1h4 es **centralizar hooks**, no lógica exótica.
27. **Placas vs cristales Z:** las 17 placas son cintas de tipo 1.2x para cualquiera; los cristales Z con `onPlate` no dan ese 1.2x y quedan fuera. Los objetos de especie tipo orbe (Dialga/Palkia/Giratina/Latias/Latios) y máscaras sí llevan 1.2x condicionado a especie.

---

## 9. Anexo: validación del inventario y fuentes

- **Cobertura:** los 581 ids de `items.json` aparecen **exactamente una vez** en la clasificación de §2 (script de validación: 581 clasificados, 0 sin clasificar, 0 duplicados, 0 ids que no estén en `items.json`).
- **Recuento por estado:** `modelado` 17 · `no modelado` 171 (M1h2 68, M1h3 27, M1h4 67, M1h5 9) · `bloqueado (M1j+)` 17 · `fuera de combate` 376. Suma 581.
- **Diferencia con Showdown:** `dex.items.all()` en gen9 devuelve 583 objetos; `build_data.mjs` excluye `crucibellite` y `vilevial` por ser `CAP` → 581. Ningún objeto de `items.json` falta en Showdown.
- **Distribución `isNonstandard` en `items.json`:** 249 legales, 284 `Past`, 45 `Future`, 3 `Unobtainable` (`cherishball`, `parkball`, `strangeball`).
- **Sondas ejecutadas para los dorados:** scripts temporales en `%TEMP%\opencode` (`mpA.cjs`–`mpJ.cjs`, `items_dump.cjs`, `items_full.cjs`, `classify.cjs`) contra `pokemon-showdown@0.11.11` real (`gen9customgame`) con `prng.random` guionizado; no forman parte del repo. Los escenarios y valores de §7 son reproducibles pegándolos en `game/tools/parity/probe.cjs`.
- **Ficheros de Showdown 0.11.11 consultados:** `dist/data/items.js` (handlers de los 581 objetos), `dist/data/conditions.js` (clima, focusenergy, gem, micleberry, metronome, confusion), `dist/data/moves.js` (Sticky Web, Spikes, Stealth Rock, Thunder/Hurricane/Blizzard, Weather Ball, etc.), `dist/data/abilities.js` (prioridades de `onBasePower`, `effectiveWeather`, Fluffy/Tough Claws/Iron Fist), `dist/sim/battle.js` (runEvent, comparePriority, chainModify/modify, `damage`/`heal`, `boost`, `start`/`endTurn`), `dist/sim/battle-actions.js` (`getDamage`, `modifyDamage`, `hitStepAccuracy`, `hitStepMoveHitLoop`, `spreadMoveHit`, `secondaries`, `AfterMoveSecondarySelf`), `dist/sim/pokemon.js` (`useItem`, `eatItem`, `setStatus`, `isGrounded`, `effectiveWeather`, `runImmunity`), `dist/sim/battle-queue.js` (`FractionalPriority`), `dist/sim/prng.js` (`randomChance`, `sample`), `dist/sim/dex-moves.js` (`secondaries = data.secondaries || [secondary]`), `dist/sim/team-validator.js` (`forcedForme`).
