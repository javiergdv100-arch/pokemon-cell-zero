# M1n — EXP/niveles/aprendizaje, serialización de batalla y paridad aleatoria

- **Fecha:** 22/12/2026
- **Estado:** propuesta para revisar antes de construir
- **Base:** `main` en `27826c4` (merge de M1i; 78 tests / 1.311 comprobaciones en `CellZeroCore`, 268 escenarios en `probe.cjs`)
- **Diseño:** `2026-12-21-motor-combate-design.md` (§6.3, §7 M1, §8)
- **Referencias:** `game/CellZero/README.md` (sección CellZeroCore), `game/tools/parity/probe.cjs`, Showdown `0.11.11` en `C:\Users\Javier\AppData\Local\Temp\opencode\sd_cache\node_modules\pokemon-showdown`, CSV de PokeAPI (`data/v2/csv`, consultados el 22/12/2026)

---

## 0. Resumen y decisiones clave

M1 se da por hecho cuando «la suite de escenarios y batallas aleatorias comparadas con Showdown pasa sin
diferencias conocidas; el estado se serializa y se restaura» (§7). Este documento cubre las tres piezas que
faltan para poder afirmarlo y para cerrar el apartado de EXP/niveles de M1:

| Slice | Qué entrega | Toca motor de reglas |
|---|---|---|
| **M1n-a** | Serialización/restauración completa de `Battle` a JSON + RNG serializable + tests de round-trip | `CcJson`, `CcBattle.h/.cpp` (`CcBattleSave.cpp`), `CcData` (versión) |
| **M1n-b** | Datos de EXP/crecimiento y learnset de nivel + módulo puro `CcProgress` (EXP, niveles, subida, aprender movimientos) | `build_data.mjs`, `check_data.mjs`, `CcData`, `CcProgress` (nuevo), `Battle::MutableTeamMember` |
| **M1n-c** | Arnés de batallas aleatorias contra Showdown (`random_battles.cjs` + runner C++), perfiles, informe y comparación de llamadas RNG | Herramientas en `game/tools/parity/` (no toca reglas; los bugs que descubra se arreglan aparte) |

Decisiones que se fijan en esta spec (ver §6 para las que se dejan a criterio de Javier):

1. **Showdown 0.11.11 no implementa EXP, niveles ni aprendizaje de movimientos en batalla.** No existe
   `getExperience` ni campos `exp`/`growthRate` en su Dex; `Battle` nunca otorga EXP. Por tanto **no hay
   paridad de EXP contra Showdown**: la fórmula oficial Gen IX y los datos de PokeAPI se implementan como
   funciones puras con tests de números dorados propios.
2. La fórmula Gen IX **no es** `floor(baseExp * level / 7)`: la Gen IX usa la **fórmula escalada Gen VII+**
   (`baseExp * L / 5`, escala por niveles `((2L+10)/(L+Lp+10))^2.5`, `+1`, multiplicadores con redondeo
   mitad-hacia-abajo) y **no** lleva el ×1,5 de entrenador (ese terminó en Gen VI). Detalle en §2.3.
3. **EXP fuera de `Battle`**: `Battle` sigue siendo solo el combate (PS, PP, estados, clima…). La progresión
   vive en `CcProgress` (C++ puro) y el juego la aplica entre pasos, cuando el motor está ocioso. Así la
   instantánea de batalla no carga con EXP ni la paridad con Showdown se contamina.
4. **Formato de instantánea: JSON** con `CcJson` (se le añade `JsonToString`), claves en orden estable,
   `version` de esquema y referencia a la versión de Showdown/datos. El estado del RNG viaja dentro de la
   instantánea como estado serializable (`RngState`).
5. **Paridad aleatoria = mismas tiradas, no mismo PRNG** (decisión §9.16 del diseño). Showdown consume
   tiradas con `prng.random(from,to)`; se sustituye su PRNG por un generador guionizado con reparto por
   módulo (igual que `probe.cjs`) y se comparan **llamada a llamada** (rango normalizado + crudo), el
   consumo completo de la cola y el estado tras cada paso. Empezamos con perfiles controlados (P0…) y
   ampliamos; los empates de velocidad, PP Ups y lo no modelado quedan documentados como diferencias
   conocidas con política explícita (§4.2, §4.5, §4.9).
6. **Sin CI de GitHub** (el repo no tiene `.github/`): la integración es local con scripts de PowerShell
   (`core_tests/build.ps1`, `check_all.ps1` nuevo y `node game\tools\parity\random_battles.cjs`).

---

## 1. Hechos comprobados (punto de partida real)

Comprobado leyendo el código y ejecutando sondas con Node contra Showdown 0.11.11:

- **`CellZeroCore`** (`game/CellZero/Source/CellZeroCore`): `CcJson` (solo parser; **no** hay serializador),
  `CcData` (carga `types/species/moves/natures/abilities/items.json`; **no** carga `learnsets.json` ni
  `meta.json`), `CcBattle` (~92 KB; `Battle` con `team[2]`, `active[2]`, `chosen[2]`, `rng`, `turnCount`,
  `winner`, `weather`, `weatherTurns`, `sides[2]`, `pendingMove[2]`, `turnMoveResult[2]`, `events`).
- **RNG:** `Prng` (xorshift64\*, `uint64_t state` privado, sin getter/setter) y `ScriptedRng` (cola
  `std::deque<int> queue` + `overdraws`; `Empty()`, `Remaining()`, `Overdraws()`). En `tests.cpp` hay 289
  usos de `ScriptedRng` y **0 de `Prng`**: el PRNG de producción no tiene hoy ningún test directo.
- **Datos:** 1.416 especies, 951 movimientos, 317 habilidades, 25 naturalezas, 581 objetos, 1.152 learnsets.
  `species.json` **no** exporta `growthRate` ni `exp`/`baseExp`. `learnsets.json` es
  `{ especie: [ids de movimiento ordenados] }`: **sin niveles, sin generación y sin herencia de formas**.
- **Showdown 0.11.11:** `sim/battle.ts`, `battle-actions.ts`, `pokemon.ts` no contienen `getExperience`,
  `gainExperience`, `levelUp` ni `learnMove`. `Dex.mod('gen9').species.get(id)` no tiene `exp` ni
  `growthRate` (sí `evos`, `evoType`, `evoLevel`, `evoItem`, `prevo`, `nfe`…). `data/learnsets.ts` tiene
  por especie `{ movimiento: ["9L36", "9M", "8L24", "8T", …] }`; `dex.species.getFullLearnset(id)` resuelve
  la herencia (propia → `changesFrom`/`baseSpecies` → `prevo`…).
- **Showdown en batalla:** `b.prng.random(from, to)` sirve para todo (`random(n)`, `random(m,n)`,
  `randomChance`, `sample`, y `shuffle` que llama a `random(start,end)`). `speedSort` baraja con
  `PRNG.shuffle` cuando hay empates: no solo al ordenar movimientos/cambios, también en cada
  `eachEvent("Update")`, residuales, `fieldEvent`, etc. (sonda de 60 batallas aleatorias: 781 llamadas
  `random(0,2)` solo por empates de velocidad entre activos). No apareció ninguna llamada `random()` sin
  argumentos (float) en 779 pasos.
- **Otras particularidades de Showdown verificadas:** asume 3 PP Ups por movimiento (`maxpp = 1,6×PP base`;
  p. ej. Tóxico 16 en vez de 10); `side.pokemon` se reordena para dejar a los activos delante (el índice de
  `switch N` es la posición **actual**, no el orden original del equipo); `b.turn` no es directamente el
  número de turnos completados (ver §4.7); los estados guardan `statusState.time` (sueño) y
  `statusState.stage` (tóxico, 0→15); `weatherState.duration` es la duración restante; las capas de
  `spikes`/`toxicspikes` están en `sideConditions[id].layers` y el orden de creación en `effectOrder`.
- **Repo:** sin `.github/`; los tests de core se compilan con `game/tools/core_tests/build.ps1` (lista de
  `.cpp` explícita: hay que añadir los ficheros nuevos) y `probe.cjs` usa `SD_CACHE` para reutilizar la
  caché de Showdown.

---

## 2. Experiencia, niveles y aprendizaje de movimientos

### 2.1 Qué cubre M1 y qué queda para M2

**En M1n-b (núcleo, C++ puro y testeable):**

- Datos: crecimiento por especie (6 grupos), EXP base por especie, tabla oficial EXP↔nivel, learnset de
  nivel canónico por especie.
- Funciones puras: `ExperienceForLevel`, `LevelFromExperience`, `CanLevelUp`, `ExperienceFromDefeating`,
  `AwardExperience` (reparto Gen IX con Repartir EXP siempre activo), `ApplyLevelUp` (recalcula
  estadísticas y PS sobre un `BattlePokemon`), `MovesLearnedAtLevel`, `LearnMove` (4 huecos, reemplazo).
- Tests unitarios con números dorados.

**Fuera de M1n-b (M2 o posterior):**

- UI de EXP (barras, mensajes, pantalla aprender/olvidar), persistencia de la partida (EXP total en el
  modelo del juego UE), evolución (no hay datos de evolución exportados; ver §2.2.4), movimiento olvidado
  como pantalla, amistad al subir de nivel, EVs al debilitar, Caramelo Raro, MT/tutor/huevo/recordatorio,
  Encanto Exp / Poder Sabor, captura.
- `Battle` no otorga EXP ni sube niveles por sí solo: el juego decide cuándo (al ver un `Faint`).

### 2.2 Datos: qué falta y qué añadir a `build_data.mjs` / `CcData`

#### 2.2.1 Tabla de experiencia y grupo de crecimiento

Fuente: PokeAPI CSV (misma fuente que los nombres ES, ya usada por `build_data.mjs`).

- `pokemon_species.csv` → `growth_rate_id` de cada especie (id = número de Pokédex nacional = `num` de
  `species.json`). **Las 1.416 especies resuelven** `growth_rate_id` por `num` (0 sin resolver).
  Distribución: `slow` 389, `medium` 572, `fast` 76, `medium-slow` 330, `slow-then-very-fast` 35,
  `fast-then-very-slow` 14.
- `experience.csv` → **tabla oficial nivel→EXP total** (600 filas: 6 grupos × niveles 1..100). Conviene
  exportar y usar la tabla como oráculo (los juegos usan tabla desde Gen III), no fórmulas con decimales.
  Verificado contra las fórmulas: solo discrepan en nivel 1 (la tabla lo fija a 0; la fórmula de
  `medium-slow` daría −54 y las demás darían 1).

Mapeo PokeAPI (`growth_rate_id` / identificador) → código del motor (nombres históricos de Showdown):

| id PokeAPI | identificador PokeAPI | Código motor (`GrowthRate`) | EXP a nivel 100 | Nivel 2 | Nivel 50 |
|---|---|---|---|---|---|
| 5 | `slow-then-very-fast` | `erratic` | 600.000 | 15 | 125.000 |
| 3 | `fast` | `fast` | 800.000 | 6 | 100.000 |
| 2 | `medium` | `mediumfast` | 1.000.000 | 8 | 125.000 |
| 4 | `medium-slow` | `mediumslow` | 1.059.860 | 9 | 117.360 |
| 1 | `slow` | `slow` | 1.250.000 | 10 | 156.250 |
| 6 | `fast-then-very-slow` | `fluctuating` | 1.640.000 | 4 | 142.500 |

#### 2.2.2 Experiencia base (`baseExp`)

Fuente: `pokemon.csv` (`identifier`, `base_experience`). Emparejamiento con las 1.416 especies:

1. Por identificador normalizado (`norm(identifier) == species.id`, p. ej. `charizard-mega-x` →
   `charizardmegax`): 1.262 coinciden; 1.215 con `base_experience` no vacío.
2. Si no hay fila (154 formas: totem, cosplay, alas de Pikachu, `deoxys` vs `deoxys-normal`, etc.): fila
   por defecto de la especie (`pokemon.csv` con `species_id == num` e `is_default == 1`) → +154.
3. Quedan **47 formas** con `base_experience` vacío en PokeAPI (Megas nuevas de Leyendas Z-A/Mega Dimensión:
   `raichumegax`, `clefablemega`, `starmiemega`, `garchompmegaz`…). Fallback: `baseExp` de la especie base
   (`baseSpecies`, o la propia si no es forma) y se marca `expFallback: true`; se cuentan en
   `meta.expFallbacks.baseExp = 47`.

Resultado: **1.416/1.416 especies con `baseExp > 0`** (1.369 directas o por forma por defecto + 47 por
especie base). Valores de referencia: Pikachu 112, Blastoise 239, Snorlax 189, Mew 270, Charizard 240,
Bulbasaur 64, Charmander 62.

#### 2.2.3 Learnset de nivel

`learnsets.json` actual no sirve para subir niveles (no tiene niveles). Showdown sí los tiene en
`data/learnsets.ts` con códigos `<gen><tipo><nivel>` (`9L36`, `9L0`, `9L1`, `9M`, `9T`, `9E`, `9V`, `9S`,
`9D`, `9R`). Solo interesan los `L` (subida de nivel; `M` máquina, `T` tutor, `E` huevo, etc. quedan fuera
de M1n).

**Política canónica CellZero (determinista, cubre las 1.416 especies):**

1. Para cada especie se recorre la cadena de herencia de Showdown (`dex.species.getFullLearnset(id)`:
   learnset propio; si la forma no tiene, `changesFrom`/`baseSpecies`; después `prevo`…).
2. Se recogen todos los códigos `gL<n>` de la cadena y se elige **la generación `g` más alta presente**.
3. Se conservan solo los `gL<n>` de esa generación; si un movimiento aparece varias veces (p. ej. `9L1`
   en Charmander y `9L17` en Charmeleon), se deduplica quedando **el nivel mínimo**.
4. Se ordena por `(nivel, moveId)`.

Resultado medido con los datos actuales: 1.416 especies con learnset de nivel (0 sin `L`); generación
elegida: 9 → 1.034 especies, 8 → 318, 7 → 63, 4 → 1; media 15,4 movimientos/especie, máximo 33 (Gallade);
todas tienen movimientos de nivel 1; 404 tienen movimientos de nivel 0 (evolución). Ejemplos dorados:

- **Pikachu** (gen 9, 20 movimientos): `1: charm, growl, nastyplot, nuzzle, playnice, quickattack,
  sweetkiss, tailwhip, thundershock`; `4: thunderwave`; `8: doubleteam`; `12: electroball`; `16: feint`;
  `20: spark`; `24: agility`; `28: irontail`; `32: discharge`; `36: thunderbolt`; `40: lightscreen`;
  `44: thunder`.
- **Charizard** (gen 9, 15): `0: airslash`; `1: dragonclaw, ember, growl, heatwave, scratch, smokescreen`;
  `12: dragonbreath`; `17: firefang`; `20: slash`; `24: flamethrower`; `28: scaryface`; `32: firespin`;
  `36: inferno`; `40: flareblitz`.
- **Rotom-Heat** (gen 9, 13, hereda de Rotom): `1: astonish, doubleteam` … `55: uproar`.
- **Wormadam** (gen 7, 16): sin códigos `9L`; usa su última generación con `L`.

**Significado de niveles 0 y 1:** `L1` son movimientos iniciales; `L0` son movimientos de evolución (se
aprenden al evolucionar a esa especie). `MovesLearnedAtLevel(species, k)` devuelve los movimientos de
nivel exactamente `k` para `k >= 2`; los `L0` se exponen aparte (`EvolutionMoves(species)`) y no se
devuelven en subidas de nivel normales; la política de movimientos iniciales al crear un Pokémon (nivel 1:
`L0`/`L1`, máximo 4) se decide en M2 (creación de equipos/IA), no en M1n-b.

**Cambios en `build_data.mjs`:**

- Añadir `"pokemon.csv"`, `"pokemon_species.csv"`, `"experience.csv"` a `POKEAPI_FILES`.
- `species.json`: añadir `growthRate` (código motor), `baseExp` (int) y `expFallback: true` cuando aplique.
- Nuevo `experience.json` (generado desde `experience.csv`): `{ "erratic": [100 ints], "fast": [...],
  "mediumfast": [...], "mediumslow": [...], "slow": [...], "fluctuating": [...] }`; índice 0 = nivel 1,
  índice 99 = nivel 100.
- Nuevo `learnsets_level.json`: `{ "pikachu": { "gen": 9, "moves": [[1,"charm"], [1,"growl"], …] },
  "charizard": { "gen": 9, "moves": [[0,"airslash"], …] }, … }` (1.416 entradas; `moves` ordenado).
- `learnsets.json` se mantiene igual (pool plano de movimientos; lo usa `check_data.mjs`).
- `meta.json`: `counts.levelLearnsets: 1416`, `expFallbacks: { "baseExp": 47 }`, `growthRates` (opcional),
  y `dataHash`: SHA-256 (primeros 16 hex) de la concatenación en orden fijo de
  `types, species, moves, abilities, natures, items, learnsets, learnsets_level, experience` (para
  invalidar instantáneas si cambian los datos; ver §3.4).
- `check_data.mjs`: `species.every(s => growthRate válido && baseExp > 0)`; `expFallbacks.baseExp === 47`;
  `experience.json` 6 claves × 100 enteros, monótono creciente, `L2=0`… `L1=0`, totales a nivel 100
  (600.000 / 800.000 / 1.000.000 / 1.059.860 / 1.250.000 / 1.640.000); `learnsets_level.json` 1.416
  claves, `moves` ordenado y con movimientos existentes; dorados: `pikachu.moves` contiene
  `[36,"thunderbolt"]` y `[1,"quickattack"]`, `charizard` contiene `[0,"airslash"]` y `[40,"flareblitz"]`,
  `gallade.moves.length === 33`, `rotomheat.gen === 9`.

**`CcData` (M1n-b):**

```cpp
enum class GrowthRate : uint8_t { Erratic = 0, Fast, MediumFast, MediumSlow, Slow, Fluctuating };
const char* GrowthRateCode(GrowthRate g);                 // "erratic","fast","mediumfast","mediumslow","slow","fluctuating"
GrowthRate GrowthRateFromCode(const std::string& code);   // lanza std::runtime_error si es desconocido

struct LevelMove { int level = 0; std::string moveId; };
struct LevelLearnset { int gen = 0; std::vector<LevelMove> moves; }; // orden: nivel asc, moveId asc

struct SpeciesData {
    // ... lo actual ...
    GrowthRate growthRate = GrowthRate::MediumFast;
    int baseExp = 0;
};
struct CcData {
    // ... lo actual ...
    std::array<std::array<int, 100>, 6> expTable{};            // [static_cast<int>(GrowthRate)][nivel - 1]
    std::map<std::string, LevelLearnset> levelLearnsets;
    std::string showdownVersion;                               // meta.json -> showdownVersion
    std::string dataHash;                                      // meta.json -> dataHash
    const LevelLearnset* LevelLearnsetOf(const std::string& speciesId) const; // nullptr si no hay
};
```

#### 2.2.4 Evoluciones (fuera de M1n-b, anotado para M2)

Showdown ya trae `evos`, `prevo`, `evoLevel`, `evoType`, `evoItem`, `evoCondition`, `evoMove` (489 especies
con `evos`; solo 109 con `evoLevel`; el resto son objetos/condiciones). No se exportan hoy. Para el bonus
`v` (nivel de evolución) y para evolucionar en M2 hará falta exportarlos en `species.json`
(`evolutions: [{ to, type, level?, item?, condition? }]`). En M1n-b `evolutionPending` lo calcula el juego
(o se deja en `false`).

### 2.3 Fórmula de ganancia de EXP (Gen IX)

#### 2.3.1 Fórmula exacta

La Gen IX (igual que Gen VII y VIII) usa la **fórmula escalada** de Bulbapedia (Experience, «scaled formula
in Generation VII onward»), contrastada con la implementación de referencia de Pokémon Essentials v21:

```
b      = EXP base de la especie derrotada            (baseExp, §2.2.2)
L      = nivel del Pokémon derrotado
Lp     = nivel del Pokémon que gana EXP
s      = 1  si es participante
         2  si NO participó y recibe Repartir EXP (Gen VI+)
base   = floor(b * L / 5)                             // división entera
scale  = ((2*L + 10) / (L + Lp + 10)) ^ 2.5
scaled = floor(base * scale / s)                      // entero
exp    = scaled + 1                                   // +1 también para los que reciben por Repartir EXP
exp    = pokeRound(exp * t)   // t = 1.5 si el ganador es externo (no es su OT); si no 1
exp    = pokeRound(exp * e)   // e = 1.5 si lleva Huevo Suerte; si no 1
exp    = pokeRound(exp * v)   // v = 4915/4096 si Lp >= nivel de evolución y no ha evolucionado (Gen VI+); si no 1
exp    = pokeRound(exp * f)   // f = 4915/4096 si amistad >= 220 (Gen VIII+); si no 1
exp    = pokeRound(exp * p)   // p = Encanto Exp / Poder Sabor / ... (fuera de M1n; 1)
```

- `pokeRound(x)`: redondeo con el 0,5 **hacia abajo** (`(x - floor(x)) > 0.5 ? ceil(x) : floor(x)`), la
  regla de Gen V+ para multiplicadores; las divisiones base y de escala truncan hacia abajo.
- **No hay bonus de entrenador en Gen IX**: Bulbapedia lo acota a Gen I–VI y la fórmula Gen VII+ no tiene
  factor `a`. Se deja `trainerBattle` en la API como opción de regla propia de CellZero (por defecto
  `false`; si se activa sería `pokeRound(exp * 1.5)` al final, fiel al estilo clásico).
- **Sin split entre participantes desde Gen VI**: cada participante recibe la EXP completa (`s = 1`); el
  reparto clásico 1/N ya no existe. En Gen IX Repartir EXP es un objeto clave **siempre activo** (no se puede
  apagar): el resto de miembros no debilitados recibe la mitad (`s = 2`).
- Un Pokémon debilitado no recibe EXP; un ganador a nivel 100 no gana nada (el juego no llama o el resultado
  se recorta a la tabla del nivel 100).
- El «×1,2 por afecto» de Gen VI–USUM es el bonus `f` de amistad ≥ 220 desde Espada/Escudo (4915/4096).
- Nota de honestidad: como Showdown no implementa EXP, estos números no tienen oráculo Showdown; los tests
  fijan los dorados de abajo. Si al contrastar con una calculadora Gen IX apareciera una diferencia de
  redondeo en el término escalado, se corrige aquí y se actualizan los tests.

#### 2.3.2 Reparto en individuales (política Gen IX)

- **Participantes** (cualquier Pokémon del lado que haya estado activo frente al rival derrotado y no esté
  debilitado): EXP completa, `s = 1`.
- **Resto del equipo no debilitado**: media EXP, `s = 2` (Repartir EXP Gen IX siempre activo).
- **Debilitados**: 0.
- **Nivel 100**: 0.
- El juego identifica a los participantes desde los eventos del motor: activos al `Start` + eventos
  `Switched` (`side`, `value = índice de equipo`). Para PvE basta con el conjunto «ha estado activo alguna
  vez en la batalla»; el seguimiento exacto por rival concreto (reiniciar al cambiar el rival) es opcional
  y también se puede derivar de `ActiveIndex` tras cada `Step()`. No hace falta añadir campos a `Battle`.

#### 2.3.3 Ejemplos dorados (calculados con los datos de §2.2)

| Derrotado | b | L | Ganador Lp | s | Extras | base | scaled | **EXP** |
|---|---|---|---|---|---|---|---|---|
| Blastoise | 239 | 50 | 50 | 1 | — | 2390 | 2390 | **2391** |
| Blastoise | 239 | 60 | 50 | 1 | — | 2868 | 3503 | **3504** |
| Blastoise | 239 | 60 | 50 | 2 | Repartir EXP | 2868 | 1751 | **1752** |
| Blastoise | 239 | 60 | 30 | 1 | — | 2868 | 5526 | **5527** |
| Blastoise | 239 | 60 | 80 | 1 | — | 2868 | 2005 | **2006** |
| Blastoise | 239 | 5 | 50 | 1 | — | 239 | 12 | **13** |
| Snorlax | 189 | 50 | 50 | 1 | externo (t=1,5) + Huevo Suerte (e=1,5) | 1890 | 1890 | **4254** |
| Blastoise | 239 | 50 | 50 | 1 | `v` = 4915/4096 | 2390 | 2390 | **2869** |
| Blastoise | 239 | 50 | 50 | 1 | `f` = 4915/4096 | 2390 | 2390 | **2869** |

Trazado del caso Snorlax: 1890 + 1 = 1891; ×1,5 = 2836,5 → `pokeRound` = **2836** (0,5 hacia abajo);
×1,5 = 4254 → **4254**.

Niveles y movimientos (Pikachu, `mediumfast`, tabla `L5=125`, `L10=1000`, `L20=8000`, `L21=9261`):

- Pikachu L10 (1000 EXP) vence a Blastoise L10: 239·10/5 = 478, escala 1 → 479 EXP → 1479 EXP → **nivel 11**
  (1331 ≤ 1479 < 1728). No aprende movimientos. PS máx. 30 → 32 (+2 de PS actuales).
- Pikachu L5 (125 EXP) vence a Blastoise L50: 2390 × (110/65)^2,5 = 8904,22 → floor 8904 + 1 = **8905** →
  9030 EXP → **nivel 20** (8000 ≤ 9030 < 9261). Aprende `doubleteam` (8), `electroball` (12), `feint` (16),
  `spark` (20), en ese orden. PS máx. 20 → 50 (+30).

### 2.4 Niveles, subida en combate y aprendizaje de movimientos

- **Nivel = función de la tabla** (`LevelFromExperience`): mayor nivel cuyo `ExperienceForLevel ≤ exp`
  (1..100). `ExperienceForLevel` devuelve 0 en nivel 1 y el total del nivel 100 en 100; niveles fuera de
  rango se recortan.
- **Subida en combate** (`ApplyLevelUp(data, BattlePokemon& p, newLevel)`, llamada por el juego cuando el
  motor está ocioso, p. ej. entre el `Step()` que debilita y el siguiente `Step()`):
  - Recalcula las 6 estadísticas con `CalcBattleStat(data, sp, i, newLevel, p.iv[i], p.ev[i], p.natureId)`.
  - PS máximos: `delta = nuevoMax - viejoMax`; si no está debilitado, `hp = min(hp + delta, nuevoMax)`;
    debilitado se queda a 0. Es la regla clásica (los PS actuales suben lo mismo que los máximos).
  - Conserva estado, contador de estado, boosts, PP, objeto, habilidad, `timesAttacked`, felicidad, etc.
    (no reinicia nada).
  - Devuelve los movimientos a aprender de todos los niveles ganados, en orden `(nivel, moveId)`; **no los
    aprende solo** (el juego decide y pregunta).
  - Efecto inmediato en el resto del combate: daño, prioridad/velocidad, `Seismic Toss`/`Night Shade`
    (daño = nivel), `Low Kick` (peso no cambia), etc. leen el `level`/`stats` actualizados del
    `BattlePokemon`.
- **Aprender movimientos** (`LearnMove`): 4 huecos (`moveIds[0..3]`, `""` = vacío). Si ya lo conoce →
  `false`. Si hay hueco libre y `replaceSlot == -1` → ocupa el primer hueco con `pp = MoveData.pp`. Si los
  4 están ocupados y `replaceSlot == -1` → `false` (el juego debe preguntar y reintentar con
  `replaceSlot` 0..3). Con `replaceSlot` válido sustituye ese hueco y el nuevo movimiento empieza con PP
  base (el motor no modela PP Ups; ver §4.2). El bloqueo de Elección (`choiceLockSlot`) es volátil de
  batalla: si se reemplaza la ranura bloqueada, el juego limpia `choiceLockSlot = -1` (caso raro; se
  documenta).
- **Evolución**: fuera de M1n-b. Los movimientos `L0` se exponen con `EvolutionMoves(data, species)` para
  cuando exista.
- **`Battle`**: añadir solo `BattlePokemon& MutableTeamMember(int side, int idx)` (hoy solo hay
  `TeamMember` const y `Mutable(side)` para el activo). No se añade `exp` a `BattlePokemon` ni a la
  instantánea.

### 2.5 API C++ propuesta (`CcProgress.h/.cpp`, nuevo, C++20 puro)

```cpp
// CcProgress.h
#pragma once
#include "CcBattle.h"
#include "CcData.h"
#include <string>
#include <vector>

namespace cc {

// --- Niveles y tabla de EXP ---
int ExperienceForLevel(const CcData& data, GrowthRate g, int level); // 1..100 -> EXP total (nivel 1 = 0)
int LevelFromExperience(const CcData& data, GrowthRate g, int exp);  // 1..100 (mayor nivel con EXP <= exp)
bool CanLevelUp(const CcData& data, GrowthRate g, int exp);          // LevelFromExperience < 100

// --- Ganancia de EXP al debilitar un rival (Gen IX, §2.3) ---
struct ExpGainInput {
    int defeatedLevel = 1;
    int winnerLevel = 1;
    int shareDivisor = 1;          // s: 1 participante; 2 no participante con Repartir EXP
    bool trainerBattle = false;    // política CellZero (Gen IX oficial: false; si true, x1.5 al final)
    bool outsider = false;         // t: x1.5 (no es del OT)
    bool luckyEgg = false;         // e: x1.5 (Huevo Suerte)
    bool evolutionPending = false; // v: 4915/4096 (nivel >= evolución y sin evolucionar)
    bool highFriendship = false;   // f: 4915/4096 (amistad >= 220)
};
int ExperienceFromDefeating(const CcData& data, const std::string& defeatedSpeciesId, const ExpGainInput& in);

// --- Reparto al equipo (Gen IX: participantes s=1; resto no debilitado s=2; debilitados 0; nivel 100 0) ---
struct ExpRecipient {
    int level = 1;
    int currentExp = 0;            // EXP total actual del miembro (se recorta a la tabla del nivel 100)
    bool participated = false;
    bool fainted = false;
    bool outsider = false;
    bool luckyEgg = false;
    bool evolutionPending = false;
    bool highFriendship = false;
};
struct ExpAward {
    int index = 0;                 // índice en el vector party
    int exp = 0;                   // EXP realmente ganada tras el tope de nivel 100
    int oldLevel = 1, newLevel = 1;
    int newExp = 0;                // EXP total resultante
};
std::vector<ExpAward> AwardExperience(const CcData& data, const std::string& defeatedSpeciesId,
                                      int defeatedLevel, bool trainerBattle,
                                      const std::vector<ExpRecipient>& party); // solo entradas con exp > 0

// --- Subida de nivel y movimientos ---
struct LevelUpOutcome {
    int oldLevel = 0, newLevel = 0;
    int hpDelta = 0;                        // incremento de PS máximos (y de PS actuales si no está debilitado)
    std::vector<std::string> movesToLearn;  // niveles (oldLevel, newLevel], orden (nivel, moveId)
};
LevelUpOutcome ApplyLevelUp(const CcData& data, BattlePokemon& p, int newLevel);
std::vector<std::string> MovesLearnedAtLevel(const CcData& data, const std::string& speciesId, int level); // level >= 1
std::vector<std::string> EvolutionMoves(const CcData& data, const std::string& speciesId); // L0, para M2

bool KnowsMove(const BattlePokemon& p, const std::string& moveId);
int FindMoveSlot(const BattlePokemon& p, const std::string& moveId); // -1 si no lo conoce
int FirstEmptyMoveSlot(const BattlePokemon& p);                      // -1 si los 4 ocupados
bool LearnMove(const CcData& data, BattlePokemon& p, const std::string& moveId, int replaceSlot = -1);

} // namespace cc
```

**Flujo recomendado en el juego (M2) tras un `Step()`** (sin tocar `Battle` salvo `MutableTeamMember`):

1. Recorrer `b.Events()` buscando `Faint` con `side == rival`; leer
   `b.TeamMember(rival, b.ActiveIndex(rival))` (especie y nivel del derrotado).
2. Construir `std::vector<ExpRecipient>` con el equipo del jugador (nivel, EXP total, `participated`,
   `fainted`, Huevo Suerte si lo lleva, etc.).
3. `awards = AwardExperience(data, speciesId, level, /*trainerBattle=*/false, party)`.
4. Para cada award con `newLevel > oldLevel`: `ApplyLevelUp` sobre el modelo persistente y espejar el
   resultado en `b.MutableTeamMember(lado, index)` (nivel, stats, PS, PP…); mostrar mensajes/barras;
   para cada movimiento de `movesToLearn`: si hay hueco, `LearnMove`; si no, preguntar y llamar con
   `replaceSlot` (o descartar). Espejar los movimientos aprendidos en el `BattlePokemon` de la batalla.
5. Continuar con el siguiente `Step()` (reemplazo o turno siguiente).

### 2.6 Tests previstos (M1n-b)

En `tests.cpp` (estilo actual, con `CHECK`):

- `exp_table_shape_and_totals`: 6 grupos × 100, `L1 = 0`, totales a L100, monotonía estricta, `L2`/`L50`
  dorados de la tabla de §2.2.1; `ExperienceForLevel` recorta niveles fuera de rango.
- `exp_level_from_experience`: bordes en cada grupo (`exp = tabla[k] - 1 → k`, `exp = tabla[k] → k`,
  `exp = tabla[100] → 100`, `exp < 0 → 1`, `exp > tabla[100] → 100`); `CanLevelUp` en 99/100.
- `exp_gain_goldens`: los 9 casos de §2.3.3; `pokeRound` con 0,5 exacto (1891 × 1,5 = 2836,5 → 2836);
  `trainerBattle = true` → ×1,5; orden de multiplicadores.
- `award_experience_party`: 3 miembros (1 participante, 1 no participante, 1 debilitado) → s=1, s=2, 0;
  nivel 100 → 0; recorte de EXP al máximo; `newLevel` correcto; caso Pikachu L5 → nivel 20.
- `learnset_level_data`: Pikachu 20 movimientos y dorados; Charizard; Rotom-Heat (herencia); Gallade 33;
  `MovesLearnedAtLevel("pikachu", 12)` → `electroball`; nivel 1 no devuelve L0; `EvolutionMoves("charizard")`
  → `airslash`; especie desconocida lanza excepción.
- `apply_level_up_stats_hp_and_events`: Pikachu L10 → 11 (stats y PS +2), L5 → 20 (PS +30, `movesToLearn` =
  4 movimientos en orden), estado/boosts/PP/objeto intactos; debilitado no gana PS; sin cambio si
  `newLevel <= level`.
- `learn_move_slots`: hueco libre, 4 ocupados sin `replaceSlot` → false, con `replaceSlot` → sustituye y PP
  nuevo = PP base, ya conocido → false, `KnowsMove`/`FindMoveSlot`/`FirstEmptyMoveSlot`.
- `species_growth_and_base_exp`: todas las especies con `baseExp > 0` y `growthRate` válido; Pikachu
  mediumfast/112, Blastoise mediumslow/239, Snorlax slow/189; `data.dataHash` no vacío en `CcData`.

### 2.7 Riesgos (M1n-b)

- **Redondeo de la fórmula**: la fuente (Bulbapedia + Essentials) puede diferir de la calculadora Gen IX en
  casos límite. Mitigación: función pura con `ExpGainInput` explícito y dorados; cambiar es tocar un sitio.
- **`baseExp` de las 47 formas nuevas** es un fallback (no oficial). Se marca y se documenta.
- **Política de learnset** (unión de la cadena con generación más alta y nivel mínimo): es una decisión de
  diseño de CellZero, no de un juego concreto; queda documentada y validada por `check_data.mjs`.
- **Datos de PokeAPI cambian**: `dataHash` + `meta.json` dejan rastro de la generación; regenerar con
  `build_data.mjs` y revisar `check_data.mjs`.

---

## 3. Serialización y restauración del estado de batalla

### 3.1 Inventario del estado completo

Todo el estado mutable de una batalla está en miembros de `Battle` y `BattlePokemon` (comprobado: en
`CcBattle.cpp` solo hay tablas `static const` inmutables; no hay estado estático mutable; no existe cola de
acciones ni pivotes — los pivotes/U-turn no están modelados aún).

**`Battle`:**

| Campo | Tipo | Clave JSON | Notas |
|---|---|---|---|
| `turnCount` | int | `turn` | turnos completados |
| `winner` | int | `winner` | −1 / 0 / 1 |
| `weather` | `Weather` | `weather` | `""`, `sun`, `rain`, `sand`, `snow`, `hail` (`WeatherCode`) |
| `weatherTurns` | int | `weatherTurns` | 0 si no hay clima |
| `active[2]` | int | `active` | índices en `team[side]` |
| `chosen[2]` | `Choice{kind,index}` | `chosen` | `kind`: `none`/`move`/`switch`; `index` −1 si none |
| `pendingMove[2]` | bool | `pendingMove` | estado interno de turno (normalmente false entre pasos) |
| `turnMoveResult[2]` | int 0/1/2 | `turnMoveResult` | idem |
| `sides[2]` | `SideConds` | `sides` | ver abajo |
| `team[2]` | `vector<BattlePokemon>` | `team` | orden fijo del equipo (1..6 por lado) |
| `rng` (externo, `IBattleRng&`) | `RngState` | `rng` | `prng` o `scripted`; obligatorio |
| `events` | `vector<Event>` | — | **no se serializa** (salida del último `Step()`, se limpia al siguiente) |
| `data` (externo, `const CcData&`) | — | `engine`, `dataHash` | referencia de versión, no estado |

`sides[i]`: `hazards: { stealthrock, spikes, toxicspikes, stickyweb }` (0..1, 0..3, 0..2, 0..1) y
`order: [ids]` (orden de creación de las trampas presentes). Cuando M1j añada terreno/pantallas, se añaden
como campos nuevos opcionales (`terrain`, `terrainTurns`, y en `sides[i]` las condiciones de lado) sin
romper v1 (ver §3.4).

**`BattlePokemon` (25 campos, todos se serializan):**

| Campo | Tipo | Clave JSON |
|---|---|---|
| `speciesId` | string | `species` (id en minúsculas) |
| `level` | int | `level` |
| `natureId` | string | `nature` (`""` = neutra) |
| `moveIds[4]` | array<string> | `moves` (siempre 4; `""` = hueco vacío) |
| `iv[6]` | array<int> | `iv` como objeto `{hp,atk,def,spa,spd,spe}` |
| `ev[6]` | array<int> | `ev` como objeto |
| `stats[6]` | int[6] | `stats` como objeto |
| `hp` | int | `hp` |
| `pp[4]` | int[4] | `pp` |
| `status` | `Status` | `status` (`""`, `brn`, `par`, `psn`, `tox`, `slp`, `frz`) |
| `statusCounter` | int | `statusCounter` |
| `boosts[8]` | int[8] | `boosts` como objeto `{atk,def,spa,spd,spe,accuracy,evasion}` |
| `fainted` | bool | `fainted` |
| `confused` | bool | `confused` |
| `confusionTime` | int | `confusionTime` |
| `flinch` | bool | `flinch` |
| `timesAttacked` | int | `timesAttacked` |
| `abilityId` | string | `ability` (`""` = sin habilidad) |
| `itemId` | string | `item` (`""` = sin objeto) |
| `choiceLockSlot` | int | `choiceLockSlot` (−1 = ninguno) |
| `newlySwitched` | bool | `newlySwitched` |
| `hurtThisTurn` | bool | `hurtThisTurn` |
| `hitByFoeThisTurn` | bool | `hitByFoeThisTurn` |
| `lastTurnMoveFailed` | bool | `lastTurnMoveFailed` |
| `happiness` | int | `happiness` |

### 3.2 Formato y códec

- **JSON compacto en UTF-8** (solo ids ASCII; sin nombres localizados → independiente de EN/ES). Tamaño
  típico 3–6 KB para 6v6. Legible para depurar y suficiente para guardar/reconectar. No se usa binario en
  M1n: el cuello de botella no es el tamaño y `CcJson` ya está probado.
- **`CcJson` no tiene serializador**: añadir a `CcJson.h/.cpp`:

```cpp
// Serializa j a JSON. Objetos con claves ordenadas (std::map: orden estable). Cadenas escapadas (" \ y controles \u00XX).
// Números: si num == floor(num) y |num| <= 2^53 se emite entero sin decimales; si no, doble con suficiente precision (17 digitos significativos).
// Lanza std::runtime_error si encuentra un tipo no serializable (no deberia: Type siempre es uno de los 6).
std::string JsonToString(const Json& j, bool pretty = false);
```

- Regla de oro: **nada de enteros de 64 bits como número JSON** (el parser usa `double`, exacto solo hasta
  2^53). El estado de `Prng` va como cadena hexadecimal de 16 dígitos (`"9e3779b97f4a7c15"`), que además
  preserva el bit alto sin pérdida. El resto de enteros (PS, stats, turnos, tiradas crudas ≤ 2^31) caben de
  sobra en `double`.
- Al ser `Json::obj` un `std::map`, `JsonToString` emite las claves ordenadas alfabéticamente. `Serialize()`
  es determinista: dos instantes con el mismo estado producen exactamente la misma cadena.

### 3.3 Esquema v1 y ejemplo

Ejemplo real de instantánea (formato `"cellzero.battle"`, versión 1; claves ya en orden alfabético como las
emite `JsonToString`; aquí con sangrado para leerlo):

```json
{
  "active": [0, 1],
  "chosen": [
    {"index": -1, "kind": "none"},
    {"index": -1, "kind": "none"}
  ],
  "engine": {"showdown": "0.11.11"},
  "format": "cellzero.battle",
  "pendingMove": [false, false],
  "rng": {"kind": "prng", "state": "5a3c1f0e9b7d2468"},
  "sides": [
    {"hazards": {"spikes": 0, "stealthrock": 1, "stickyweb": 0, "toxicspikes": 0}, "order": ["stealthrock"]},
    {"hazards": {"spikes": 0, "stealthrock": 0, "stickyweb": 0, "toxicspikes": 0}, "order": []}
  ],
  "team": [
    [
      {
        "ability": "static", "boosts": {"accuracy": 0, "atk": 0, "def": 0, "evasion": 0, "spa": 0, "spd": 0, "spe": 0},
        "choiceLockSlot": -1, "confused": false, "confusionTime": 0,
        "ev": {"atk": 0, "def": 0, "hp": 0, "spa": 0, "spd": 0, "spe": 0},
        "fainted": false, "flinch": false, "happiness": 255, "hitByFoeThisTurn": false,
        "hp": 26, "hurtThisTurn": false, "item": "",
        "iv": {"atk": 31, "def": 31, "hp": 31, "spa": 31, "spd": 31, "spe": 31},
        "lastTurnMoveFailed": false, "level": 50, "moves": ["thunderbolt", "quickattack", "", ""],
        "nature": "", "newlySwitched": false, "pp": [14, 30, 0, 0], "species": "pikachu",
        "stats": {"atk": 75, "def": 60, "hp": 110, "spa": 70, "spd": 70, "spe": 110},
        "status": "", "statusCounter": 0, "timesAttacked": 0
      },
      {
        "ability": "", "boosts": {"accuracy": 0, "atk": 0, "def": 0, "evasion": 0, "spa": 0, "spd": 0, "spe": 0},
        "choiceLockSlot": -1, "confused": false, "confusionTime": 0,
        "ev": {"atk": 0, "def": 0, "hp": 0, "spa": 0, "spd": 0, "spe": 0},
        "fainted": false, "flinch": false, "happiness": 255, "hitByFoeThisTurn": false,
        "hp": 235, "hurtThisTurn": false, "item": "leftovers",
        "iv": {"atk": 31, "def": 31, "hp": 31, "spa": 31, "spd": 31, "spe": 31},
        "lastTurnMoveFailed": false, "level": 50, "moves": ["tackle", "", "", ""],
        "nature": "", "newlySwitched": false, "pp": [35, 0, 0, 0], "species": "snorlax",
        "stats": {"atk": 130, "def": 85, "hp": 235, "spa": 85, "spd": 130, "spe": 50},
        "status": "brn", "statusCounter": 0, "timesAttacked": 1
      }
    ],
    [
      {
        "ability": "", "boosts": {"accuracy": 0, "atk": 0, "def": 0, "evasion": 0, "spa": 0, "spd": 0, "spe": 0},
        "choiceLockSlot": -1, "confused": false, "confusionTime": 0,
        "ev": {"atk": 0, "def": 0, "hp": 0, "spa": 0, "spd": 0, "spe": 0},
        "fainted": false, "flinch": false, "happiness": 255, "hitByFoeThisTurn": false,
        "hp": 92, "hurtThisTurn": false, "item": "",
        "iv": {"atk": 31, "def": 31, "hp": 31, "spa": 31, "spd": 31, "spe": 31},
        "lastTurnMoveFailed": false, "level": 50, "moves": ["surf", "tackle", "", ""],
        "nature": "", "newlySwitched": false, "pp": [14, 34, 0, 0], "species": "blastoise",
        "stats": {"atk": 103, "def": 120, "hp": 154, "spa": 105, "spd": 125, "spe": 98},
        "status": "par", "statusCounter": 0, "timesAttacked": 0
      }
    ]
  ],
  "turn": 1,
  "turnMoveResult": [0, 0],
  "version": 1,
  "weather": "",
  "weatherTurns": 0,
  "winner": -1
}
```

(El ejemplo es ilustrativo: los valores de `stats`/`pp` son coherentes con `InitBattlePokemon`; no pretende
ser una partida concreta de `probe.cjs`.)

Con RNG guionizado: `"rng": {"kind": "scripted", "values": [0, 23, 15], "overdraws": 0}`.

### 3.4 Validación, versión de esquema y datos de referencia

**Al cargar (`Battle::Restore`) se valida todo; si algo falla se lanza `std::runtime_error` con la ruta y el
motivo** (p. ej. `"SaveState v1: team[0][1].hp (999) > stats.hp (235)"`), sin modificar el RNG externo.

1. JSON válido (`ParseJson`); `format == "cellzero.battle"`; `version` entero == 1 (si es > 1 →
   `"version no soportada"`).
2. `engine.showdown` presente y == `data.showdownVersion` (si difieren → error de datos). Desde M1n-b:
   `engine.dataHash` obligatorio y == `data.dataHash` (`allowDataMismatch` opcional solo para depuración,
   por defecto false).
3. `turn >= 0`; `winner ∈ {-1, 0, 1}` y coherente (si `winner == s`, `team[s]` tiene algún vivo y
   `team[1-s]` ninguno; si `winner == -1`, ambos bandos tienen algún vivo).
4. `weather` válido; `weatherTurns == 0` si no hay clima, `1..8` si hay.
5. `sides[i]`: capas dentro de rango (`stealthrock` 0..1, `spikes` 0..3, `toxicspikes` 0..2, `stickyweb`
   0..1); `order` solo con ids de trampa conocidos, sin duplicados y coherente con las capas > 0 (no hace
   falta que `order` contenga todas: se admite cualquier subconjunto válido; por construcción siempre
   coincidirá).
6. `team[0]` y `team[1]` con 1..6 miembros; `active[i]` en rango; `chosen[i].kind ∈ {none, move, switch}` e
   `index` en rango (−1 si none; 0..3 si move; 0..tamaño−1 si switch; no se exige que la elección sea válida
   porque puede haber una elección parcial antes de `Step`).
7. `pendingMove` bools; `turnMoveResult` ∈ {0, 1, 2}.
8. Cada Pokémon: `species` existe en `data.species`; `level` 1..1000; `nature` `""` o existe en
   `data.natures`; `moves[i]` `""` o existe en `data.moves`; `iv[i]` 0..31; `ev[i]` 0..252; `stats[i]` > 0 y
   `hp` 0..`stats.hp`; `pp[i]` 0..9999 (y 0 si el hueco está vacío); `status` es código válido;
   `statusCounter` 0..255; `boosts[*]` −6..6; `ability` `""` o existe en `data.abilities`; `item` `""` o
   existe en `data.items`; `choiceLockSlot` −1..3; `happiness` 0..255; `timesAttacked >= 0`.
9. `rng`: `kind == "prng"` con `state` hex de 16 dígitos ≠ 0, o `kind == "scripted"` con `values` de enteros
   (cada uno en `int`) y `overdraws >= 0`. `SetRngState` debe aceptarlo (si el RNG que pasa el llamador es
   de otro tipo → error). Se aplica **al final**, cuando el resto ya es válido.

**Compatibilidad:** campos desconocidos se ignoran; campos nuevos opcionales con valor por defecto no suben
la versión; cambiar el significado/formato de un campo existente o añadir uno obligatorio → subir
`version` y añadir migrador en `LoadFromSave`. `format` y `version` son las dos primeras comprobaciones.

**`CcData` (M1n-a):** añadir lectura de `meta.json` → `showdownVersion` (y `dataHash` cuando exista). Hoy
`CcData` no lee `meta.json`; M1n-a solo necesita `showdownVersion`; M1n-b añade `dataHash` y su comparación
(con lo que todo lo demás de §3.4 ya está en su sitio).

### 3.5 RNG serializable

```cpp
// CcBattle.h (nuevo)
struct RngState {
    std::string kind;               // "prng" | "scripted" | ""
    uint64_t prngState = 0;         // solo "prng"
    std::vector<int> scriptValues;  // solo "scripted": tiradas crudas restantes
    int scriptOverdraws = 0;        // solo "scripted"
};

class IBattleRng {
public:
    virtual ~IBattleRng() = default;
    virtual int Random(int from, int to = -1) = 0;
    virtual bool RandomChance(int num, int den) { return Random(den) < num; }
    // Serializacion (M1n-a). Por defecto no soportada.
    virtual bool GetRngState(RngState& out) const { (void)out; return false; }
    virtual bool SetRngState(const RngState& in) { (void)in; return false; }
};

class Prng : public IBattleRng {
public:
    explicit Prng(uint64_t seed = 0x9E3779B97F4A7C15ull);
    int Random(int from, int to = -1) override;
    uint64_t State() const { return state; }
    void SetState(uint64_t s);      // lanza std::invalid_argument si s == 0 (xorshift con estado 0 se queda en 0)
    bool GetRngState(RngState& out) const override; // kind="prng", prngState=state
    bool SetRngState(const RngState& in) override;  // exige kind=="prng" y prngState != 0
private:
    uint64_t state;
    uint32_t Next();
};

class ScriptedRng : public IBattleRng {
public:
    explicit ScriptedRng(std::vector<int> values);
    int Random(int from, int to = -1) override;
    bool Empty() const;
    size_t Remaining() const;
    int Overdraws() const;
    std::vector<int> RemainingValues() const;                 // copia de la cola restante (para serializar)
    void SetValues(std::vector<int> values, int overdraws = 0); // restaura cola y contador
    bool GetRngState(RngState& out) const override; // kind="scripted", scriptValues=cola, scriptOverdraws
    bool SetRngState(const RngState& in) override;  // exige kind=="scripted"
    // ... queue / overdraws privados ...
};
```

- El estado de `Prng` es solo `state` (xorshift64\*); el de `ScriptedRng`, la cola restante y `overdraws`.
- Añadir los dos virtuales con implementación por defecto (`false`) **no rompe** a ningún `IBattleRng`
  existente; `Prng` y `ScriptedRng` los sobrescriben.
- `Battle::Serialize()` obtiene `RngState` del RNG externo; si `GetRngState` devuelve `false`, lanza
  `std::runtime_error("RNG no serializable")` (no se guarda una instantánea que no se pueda restaurar de
  forma determinista). `Restore` llama a `SetRngState` al final y falla si devuelve `false`.

### 3.6 API C++ y uso en Unreal

```cpp
// CcBattle.h (nuevo, publico en Battle)
static constexpr int kSaveVersion = 1;

// Instantanea JSON compacta del estado completo (incluye RNG). Lanza std::runtime_error si el RNG no es serializable.
std::string Serialize() const;

// Crea una batalla nueva a partir de la instantanea (con data y RNG externos). Lanza std::runtime_error si
// el JSON, la version, los datos o la validacion fallan. Deja rng sin tocar si falla.
static Battle Restore(const CcData& data, const std::string& json, IBattleRng& rng);
```

- Implementación en **`CcBattleSave.cpp`** (nuevo; funciones miembro de `Battle`), con un
  `void LoadFromSave(const Json& root);` privado declarado en `CcBattle.h` (`struct Json;` forward
  declaration). `Serialize()`/`Restore()` se declaran en `Battle`; añadir el `.cpp` a `$srcs` de
  `game/tools/core_tests/build.ps1`.
- `Battle` tiene miembros referencia (`const CcData& data`, `IBattleRng& rng`), así que no es asignable pero
  sí movible/construible por valor: `Battle b2 = Battle::Restore(data, json, rng);` funciona (NRVO/movimiento);
  para un miembro de una clase del juego, usar `TUniquePtr<Battle>` o inicializar en el constructor.
- Equivalentes libres si se prefiere API no miembro: `std::string SerializeBattle(const Battle&)` y
  `Battle RestoreBattle(const CcData&, const std::string&, IBattleRng&)`; como los campos son privados, la
  forma natural es miembro + `static Restore`. Se documenta que `Serialize()` no incluye `events`: tras
  restaurar, `Events()` está vacío hasta el siguiente `Step()`.
- **Dónde guardar en Unreal (M2, no en M1n-a):** `CellZeroCore` no toca disco ni UE. El módulo `CellZero`
  define un `USaveGame` (p. ej. `UCellZeroSaveGame`) con `FString BattleJson` (UTF-8;
  `UTF8_TO_TCHAR(json.c_str())` / `TCHAR_TO_UTF8`), y guarda con `UGameplayStatics::SaveGameToSlot` en
  `Saved/SaveGames/<slot>.sav`. Autoguardado entre turnos (cuando el motor espera comandos, es decir, entre
  `Step()`s; `Step()` es atómico). Reconexión PvP (M5): el servidor autoritativo puede restaurar su `Battle`
  desde la misma instantánea; el cliente no calcula reglas.
- **Cuándo guardar:** en cualquier momento entre `Step()`s (con o sin elecciones parciales); guardar a mitad
  de `Step()` no aplica (es síncrono).

### 3.7 Tests previstos (M1n-a)

En `tests.cpp`:

- `json_dump_roundtrip`: `ParseJson(JsonToString(j))` reproduce el JSON (objetos, arrays, strings con
  `"`/`\`/`\n`/UTF-8, enteros, dobles, bool, null); claves ordenadas; `Serialize` determinista.
- `prng_state_get_set`: `Prng a(12345)`, 100 tiradas; `Prng b(1); b.SetState(a.State())`; mismas siguientes
  100 tiradas; `SetState(0)` lanza; `Prng(0)` sigue usando la semilla por defecto.
- `rng_state_roundtrip`: `GetRngState`/`SetRngState` para `Prng` y `ScriptedRng` (cola parcial + overdraws);
  tipo cruzado falla; estado vacío de cola con `overdraws > 0` se conserva (`Empty()` sigue false).
- `save_initial_and_determinism`: `Start()` → `Serialize()` dos veces idéntico; `Restore` → `Serialize()`
  idéntico byte a byte.
- `save_roundtrip_prng_continues_identically`: batalla representativa (clima, trampas, estados, boosts,
  objeto Choice, Restos, felicidad, `timesAttacked`…) con `Prng(seed)`; jugar 2 turnos; `s = Serialize()`;
  continuar el original 3 turnos con elecciones fijas guardando eventos y `Serialize()` final; restaurar en
  `Prng otro(999)` con `Battle::Restore` y repetir las mismas 3 elecciones; comparar eventos (tipo, lado,
  valor, texto, estado), `Serialize()` final y `State()` de ambos PRNG. Repetir con una rama distinta
  (cambio/reapertura) para cubrir decisiones.
- `save_roundtrip_scripted_continues_identically`: igual con `ScriptedRng` (cola parcial); restaurar en un
  `ScriptedRng({})` vacío; comparar eventos, `Serialize()` final, `Remaining()`/`Overdraws()`/`Empty()`;
  ambos terminan con `Empty()`.
- `save_roundtrip_preserves_all_fields`: `BattlePokemon` con los 25 campos en valores no por defecto (cada
  boost distinto, estado y contador, PP gastados, flags de turno a true, `choiceLockSlot`, etc.), lado con
  las 4 trampas en orden no alfabético, clima y duración, `winner = 0`; restaurar y comparar campo a campo
  vía getters (`TeamMember`, `ActiveIndex`, `TurnCount`, `Winner`, `CurrentWeather`, `WeatherTurnsLeft`,
  `SideLayers`) y `Serialize()`.
- `save_roundtrip_mid_choice_and_replacement`: (a) `ChooseMove(0, …)` sin elegir el lado 1 → snapshot →
  restaurar → `ChooseMove(1, …)` → `Step()` igual que el original; (b) estado con `NeedsReplacement(1)` →
  snapshot → restaurar → `ChooseSwitch(1, …)` → `Step()` igual.
- `save_roundtrip_after_end`: batalla terminada (`winner >= 0`) → restaurar conserva `Winner()` y equipos;
  `Step()` no hace nada.
- `save_restore_rejects_invalid`: tabla de casos corruptos (JSON inválido, `format` incorrecto, `version` 2,
  `engine.showdown` distinto, especie/movimiento/habilidad/objeto desconocidos, `hp` > máx., clima
  inválido, capas de Spikes = 4, `order` con id desconocido, `active` fuera de rango, RNG ausente, `state`
  `"0"`, `kind` desconocido, tipo de RNG cruzado); todos lanzan y el RNG externo queda intacto.
- **Estrés (M1n-c):** el runner de paridad con `--roundtrip` hará snapshot→restore→continuar en cada paso
  de cada batalla aleatoria y comparará estados (cubre combinaciones que los tests fijos no alcanzan).

### 3.8 Riesgos y mantenimiento

- **Deriva del esquema**: cada slice que añada campos a `Battle`/`BattlePokemon` (M1j terreno/pantallas,
  Mega/Tera/Z/Dinamax, volátiles adicionales) debe añadirlos a `Serialize`/`LoadFromSave` y a
  `save_roundtrip_preserves_all_fields`. Mitigación: lista de la §3.1 como checklist de revisión y
  `--roundtrip` en el arnés. Coordinar con la rama `feat/m1j-terreno-pantallas` (aún sin commits propios
  sobre `main`): si M1j entra antes, su estado (terreno, duración, pantallas por lado) forma parte de v1.
- **Cambio de datos entre guardar y cargar**: `dataHash` (M1n-b) lo detecta y falla explícitamente; no hay
  migración automática de partidas entre versiones de datos.
- **Eventos no guardados**: asumido; la UI que recarga no reproduce el último paso (solo muestra estado).
- **Tamaño**: JSON ~5 KB por instantánea 6v6; irrelevante.

---

## 4. Arnés de paridad / batallas aleatorias contra Showdown

### 4.1 Principio: mismas tiradas, no el mismo PRNG

Showdown es el oráculo de reglas; su generador aleatorio no se replica (decisión §9.16). En su lugar:

1. El driver Node sustituye `b.prng.random(from, to)` por una función que consume enteros crudos de un
   flujo determinista por caso y calcula el valor con **reparto por módulo**:
   `random(n)` → `raw % n`; `random(m, n)` → `m + raw % (n − m)` (idéntico a `probe.cjs` y a
   `ScriptedRng`). `randomChance(a, b)` y `sample` pasan por `random`, y `PRNG.shuffle` llama a
   `this.random(start, end)`, así que también quedan capturados.
2. Se registra **cada llamada** como `(base, span, raw)` normalizada (tabla en §4.6). El caso generado
   incluye, por cada paso, la lista exacta de tiradas que Showdown consumió.
3. El runner C++ reproduce la batalla con `ScriptedRng` alimentado con esas mismas tiradas crudas en el
   mismo orden y comprueba: (a) que cada llamada del motor normaliza a la misma `(base, span, raw)` en la
   misma posición; (b) que no sobra ni falta ninguna tirada por paso; (c) que el snapshot canónico tras el
   paso coincide campo a campo.
4. Cualquier divergencia se reporta con el primer índice/llamada/campo que difiere. Una divergencia de
   llamada antes de una divergencia de estado indica un problema de **consumo de RNG**; llamadas iguales con
   estado distinto indica un problema de **reglas**.

### 4.2 Hallazgos de Showdown que condicionan el arnés (medidos)

- **Empates de velocidad (`PRNG.shuffle`)**: Showdown baraja con `prng.shuffle` en `speedSort` siempre que
  dos acciones/activos empatan. Además del orden de movimientos y cambios (donde para 2 elementos coincide
  con `Random(2)` del motor: `random(0,2)`, swap si `raw % 2 == 1`), hay barajados en cada
  `eachEvent("Update")`, residuales, `fieldEvent`, etc. **El motor no consume RNG en esos desempates**
  (documentado en README M1i). En una sonda de 60 batallas con un pool de 12 especies se contaron 781
  llamadas `random(0,2)` solo por esto. Consecuencia: los perfiles sin modelado de empates usan especies con
  velocidades efectivas distintas y evitan cambios de velocidad; si aun así aparece un empate, se trunca el
  caso y se contabiliza como `skipped.speed_tie` (tope 5 %). Modelar el RNG de los empates es trabajo
  aparte (M1k).
- **PP Ups**: Showdown asigna 3 PP Ups a cada movimiento (`maxpp = floor(pp × 8 / 5)`: Tóxico 16 en vez
  de 10), el motor usa PP base (`InitBattlePokemon`: `pp = MoveData.pp`). No afecta al resultado
  mientras no se agote el PP. Decisión M1n-c: **no comparar PP en el snapshot** y limitar los pasos
  (≤ 30) para que no se agoten; se anota como diferencia conocida (M1k decidirá si el motor usa PP máximos).
- **`side.pokemon` se reordena** (activos delante): el índice de `switch N` en Showdown es la posición
  actual en `side.pokemon`, no el índice del equipo original. El driver traduce eligiendo un Pokémon de
  banca, enviando `"switch " + (posActual+1)` a Showdown y registrando para el motor su **índice original**
  (`order[side].indexOf(objeto)`). Los snapshots se emiten en orden original (`order` capturado tras la
  vista previa).
- **Turnos**: `b.turn` es el número del turno en curso/siguiente; tras un KO que pide reemplazo no se
  incrementa hasta resolver el reemplazo; al terminar la batalla no se incrementa. El driver no usa
  `b.turn`: cuenta los pasos `kind:"turn"` completados y el snapshot compara `turn` con `TurnCount()`.
- **Vista previa**: `gen9customgame` pide `teampreview` aunque el equipo tenga 1 Pokémon; se elige
  `"team 1"` en ambos bandos (orden original). Las tiradas que Showdown consuma durante la vista previa /
  cambio inicial (p. ej. empate de habilidades de clima al entrar) se registran como `startDraws` y el
  runner las compara alrededor de `Battle::Start()`.
- **Reemplazos**: tras un KO, `requestState === "switch"`; eligen solo los bandos cuyo activo está
  debilitado; la resolución ocurre cuando han elegido todos los que deben. Se corresponde con un `Step()`
  del motor que no incrementa `TurnCount()`.
- **Género**: si no se especifica, Showdown puede sortearlo al cargar el equipo; el generador fija
  `gender` explícito (`M`/`F`/`N` según la especie; los géneros con ratio se sortean con el RNG del
  generador, no con el de la batalla).
- **Contadores de estado**: sueño: `statusState.time` (Showdown) == `statusCounter` (motor); confusión:
  `volatiles.confusion.time` == `confusionTime`; tóxico: `statusState.stage` de Showdown va **uno por
  detrás** del `statusCounter` del motor (`stage == contador − 1`, con matiz en el tope 15) → no se compara
  el contador de tóxico, el daño residual resultante (PS) ya lo cubre.
- **Clima**: `b.field.weather` usa ids Showdown (`sunnyday`, `raindance`, `sandstorm`, `snowscape`, `hail`);
  `weatherState.duration` tras el paso == `WeatherTurnsLeft()` (probado en `probe.cjs`: 5→4 tras el turno).
- **Llamadas float**: en las sondas no apareció ninguna `random()` sin argumentos; si aparece, el caso se
  marca `unsupported_float_random` y se omite (el motor no tiene tiradas flotantes).
- **Formato oráculo**: se usa `gen9customgame` (igual que `probe.cjs`): mismo Dex `gen9` y mecánicas, sin
  validación de equipos ni cláusulas. `[Gen 9] National Dex AG` añade cláusulas/vista previa y no aporta
  nada a la paridad de mecánicas; se puede añadir más adelante como smoke con equipos legales.

### 4.3 Arquitectura y ficheros

```
game/tools/parity/
  probe.cjs              (existente; escenarios curados con tiradas guionizadas)
  random_battles.cjs     (nuevo) orquestador Node: genera casos, ejecuta Showdown, llama al runner, compara e informa
  runner.cpp             (nuevo) runner C++: lee casos, ejecuta CellZeroCore, escribe snapshots + llamadas
  build_runner.ps1       (nuevo) compila runner.cpp con MSVC (mismas flags que core_tests/build.ps1) -> bin/CellZeroParityRunner.exe
  .gitignore             (existente: .cache/ ; añadir bin/)
  .cache/                (ignorado) random_cases.json, runner_out.json, random_report.json, failures/<seed>.json
game/tools/check_all.ps1 (nuevo, opcional) lanza check_data + core_tests + probe + random_battles (perfil rápido)
```

Flujo de `node game\tools\parity\random_battles.cjs --profile p0 --cases 100 --seed 20261222`:

1. Carga `Data/*.json` y Showdown (`SD_CACHE` o `.cache/sd`, igual que `probe.cjs`).
2. Genera N casos deterministas (equipos + decisiones + tiradas) ejecutando cada batalla en Showdown con
   el override de `b.prng.random`; escribe `.cache/random_cases.json`.
3. Ejecuta `bin\CellZeroParityRunner.exe <dataDir> .cache/random_cases.json .cache/runner_out.json [--roundtrip]`.
4. Compara llamadas y snapshots por paso; escribe `.cache/random_report.json`; imprime resumen; sale con
   código 1 si hay fallos no esperados.

### 4.4 Generación determinista de casos

- **Semillas**: semilla base por defecto `20261222`; caso `i` → `caseSeed = baseSeed + i`. De `caseSeed` se
  derivan tres flujos independientes con splitmix32 (JS, uint32): `teamRng` (equipos), `playRng`
  (decisiones), `drawRng` (tiradas crudas). Así cambiar el perfil o una decisión no altera los equipos de
  otros casos, y todo es reproducible con `--case <caseSeed> --profile <perfil> --cases 1`.
- **Tiradas crudas**: `raw = drawRng() & 0x7FFFFFFF` (no negativo, cabe en `int` y en `double` exacto).
- **Equipos** (según perfil): para cada lado, tamaño `teamSize` (1..3; hasta 6 en perfiles avanzados);
  por Pokémon: especie del pool, nivel (50 por defecto; rango en perfiles avanzados), 1..4 movimientos
  distintos del pool, habilidad del pool (`runaway` = «Run Away», inerte en ambos motores, para P0/P1),
  objeto del pool (vacío en P0/P1), naturaleza/IV/EV del perfil (P0: 31 IV, 0 EV, neutra), género explícito.
  El paquete para Showdown se construye con `Teams.pack` usando nombres de `dex` (especie) y nombres EN de
  `abilities.json`/`items.json`; al runner se le pasan los ids del motor (`species`, `abilityId`, `itemId`,
  `natureId`, `moves`, `iv`, `ev`).
- **Decisiones** (con `playRng`, independientes de las tiradas de batalla): en paso `turn`, por bando: con
  probabilidad `switchProb` (si hay banca viva) cambia a un miembro vivo al azar; si no, elige un
  movimiento entre las ranuras con `pp > 0 && !disabled` según la petición de Showdown (respeta Elección,
  Chaleco Asalto, etc.). En paso `switch`, elige banca viva al azar para cada bando con activo debilitado.
  La elección se registra en índices del motor (`kind`: `move`/`switch`, `index` 0-based; `switch` =
  índice original de equipo) y se envía a Showdown traducida (§4.2). Si el motor rechaza una elección
  (`BothChosen() == false`) el runner lo reporta como `choice_rejected`.
- **Guardas**: tope de pasos por caso (`maxSteps`, 30 por defecto), se corta si `b.ended`; si Showdown
  lanza o rechaza una elección → caso `showdown_error` (se reporta, no cuenta como fallo de paridad pero se
  vigila que sea 0); si un caso falla, se guarda en `.cache/failures/<caseSeed>.json` (equipos, decisiones,
  tiradas, snapshots y log de Showdown del paso).

### 4.5 Perfiles de contenido

Los pools son listas curadas en `random_battles.cjs`, validadas al arrancar (todos los ids existen en
`Data/*.json` y en `dex`). Se amplían a medida que M1j/M1k modelan más cosas; lo no modelado (lista «Aún
fuera (M1j+)» del README) queda fuera de los pools.

| Perfil | Contenido | Empates de velocidad | Tamaño / nivel |
|---|---|---|---|
| **P0 básico** | Solo daño directo sin secundarios, 100 % de precisión, sin multigolpe, BP fijo; habilidad `runaway`; sin objetos. Especies con velocidad distinta a L50. | Prohibidos (pool garantiza velocidades distintas: 50/60/75/98/110/120/140/150) | 1v1, nivel 50, 31 IV / 0 EV, neutra |
| **P1 estados** | P0 + movimientos de estado y residuales (Tóxico, Fuego Fatuo, Onda Trueno, Espora, Recuperación, Danza Espada,…), secundarios (par/brn/frz/flinch/bajas), drenaje/retroceso, daño fijo, prioridad, 2–5 golpes y potencia variable; equipos de 1–3 con cambios (≈15–25 %). Abundantes `ScriptedRng`/`Prng` ya cubiertos por `probe.cjs`. | Se evitan cambios de velocidad en el pool de movimientos/habilidades; si aparece empate → `skipped.speed_tie` | 1–3, nivel 50 |
| **P2 campo** | P1 + clima (movimientos y habilidades de clima, rocas), trampas (SR/Spikes/TSpikes/Web), Defog, Rapid Spin, objetos de M1h (Restos, Vidasfera, Cintas/Gafas/Pañuelo, Chaleco, Mineral Evolución, Banda Focus, Cinta Experto, Casco Dentado, Baya Zidra, Baya Ziuela) y Heavy-Duty Boots; habilidades de M1g/M1i (Huge Power/Pure Power, Guts, Technician, Adaptability, Tough Claws, Rock Head, Magic Guard, Multiscale/Shadow Shield, Filter/Solid Rock, Thick Fat, Fluffy, absorciones, inmunidades, Intimidate, Natural Cure, Shed Skin, las de clima). | Igual que P1 (se permite `skipped.speed_tie`) | 1–3, nivel 50; naturalezas/EV variados (p. ej. 0/252) |
| **P3 modelado** | Todo lo que el motor modela hoy (multiaccuracy, `selfBoosts`, `secondaries[]`, callbacks de potencia, `timesAttacked`, `happiness`, etc.), excluyendo explícitamente lo no modelado y lo que depende de empates. | Se permite el tope de skips | 1–6, niveles 5–100 |

Pools de ejemplo para **P0**: especies `snorlax` (50), `rhydon` (60), `machamp` (75), `blastoise` (98),
`pikachu` (110), `charizard` (120), `alakazam` (140), `crobat` (150) (velocidad L50 con 31 IV / 0 EV,
calculada con la fórmula del motor); movimientos `tackle, scratch, pound, quickattack, watergun, vinewhip,
gust, wingattack, surf, earthquake, strength, aerialace, dragonclaw, dragonpulse, dazzlinggleam, fairywind,
iceshard, aquajet, accelerock` (todos daño puro sin secundarios; `ember` y `thundershock` NO valen para P0
porque llevan secundario de 10 %; con los datos actuales hay 119 movimientos de daño con BP 40–100,
precisión 100 y sin secundarios/efectos, más los de precisión `true` como `aerialace`, para ampliar el pool).

### 4.6 Tiradas: captura, normalización y convergencia

**Override en Showdown** (por paso; también antes de la vista previa para `startDraws`):

```js
b.prng.random = (from, to) => {
  const raw = nextRaw();
  let value;
  if (from === undefined) { record({ kind: "float", raw }); return raw / 2 ** 32; } // no soportado: caso omitido
  if (to === undefined) { record({ base: 0, span: from, raw }); value = raw % from; }
  else { record({ base: from, span: to - from, raw }); value = from + (raw % (to - from)); }
  return value;
};
```

**Normalización de llamadas del motor** (a partir de `from`, `to`):

| Llamada motor | base | span | Valor |
|---|---|---|---|
| `Random(n)` (`to < 0`, n ≥ 2) | 0 | n | `raw % n` |
| `Random(n)` con n ≤ 1 | 0 | 1 (o `max(n,1)`) | 0 (consume igualmente el crudo) |
| `Random(m, n)` (`to >= 0`) | m | n − m | `m + raw % (n − m)` |

Equivalencias: `randomChance(a, b)` de Showdown → `(0, b)`; `RandomChance(a, b)` del motor → `Random(b)` →
`(0, b)`. `random(2)` de Showdown y `Random(2)` del motor → `(0, 2)`. `speedSort` con 2 elementos →
`random(0, 2)` → `(0, 2)` (coincide con el `Random(2)` del motor en orden de movimientos y cambios; no en
los barajados extra de `Update`/residuales, que es la diferencia conocida de empates).

**Convergencia por paso**: el caso carga todas las tiradas (`startDraws` + `steps[*].draws`, en una lista
plana) en un único `ScriptedRng`. El runner registra, tras `Start()` y tras cada `Step()`, el tramo de
llamadas producidas (normalizadas `[base, span, raw, value]`). El comparador exige:

1. `calls` del tramo == `draws` esperados del paso, elemento a elemento en `(base, span, raw)`;
2. `overdraws == 0` (el motor no pidió tiradas de más);
3. al final del caso `Remaining() == 0` (no sobraron tiradas) y `overdraws == 0`;
4. el snapshot coincide exactamente.

Cualquier fallo en 1–3 se clasifica como `call_mismatch` (con índice de la primera llamada divergente),
`overdraw` o `leftover_draws`; si 1–3 pasan y 4 no, `state_mismatch`.

### 4.7 Formato de caso, snapshot canónico y comparación

**Caso** (`random_cases.json`, esquema 1; ejemplo resumido):

```json
{
  "schema": 1, "profile": "p0", "baseSeed": 20261222, "showdown": "0.11.11",
  "cases": [{
    "seed": 20261222,
    "teams": {
      "p1": [{"species":"pikachu","level":50,"abilityId":"runaway","itemId":"","natureId":"",
              "moves":["thunderbolt","quickattack","",""],"iv":[31,31,31,31,31,31],"ev":[0,0,0,0,0,0]}],
      "p2": [{"species":"blastoise","level":50,"abilityId":"runaway","itemId":"","natureId":"",
              "moves":["surf","tackle","",""],"iv":[31,31,31,31,31,31],"ev":[0,0,0,0,0,0]}]
    },
    "startDraws": [],
    "steps": [{
      "kind": "turn",
      "choices": [{"side":0,"kind":"move","index":0},{"side":1,"kind":"move","index":0}],
      "draws": [[0,100,0],[0,24,23],[0,16,15],[0,100,99],[0,24,0],[0,16,15]],
      "expect": { "...": "snapshot canonico tras el paso" }
    }]
  }]
}
```

**Snapshot canónico** (mismo objeto para Showdown y para el motor; sin PP, sin contador de tóxico, sin
`flinch`):

```json
{
  "turn": 1,
  "winner": -1,
  "weather": "",
  "weatherTurns": 0,
  "active": [0, 1],
  "sides": [
    {"hazards": {"spikes": 0, "stealthrock": 0, "stickyweb": 0, "toxicspikes": 0}, "order": []},
    {"hazards": {"spikes": 0, "stealthrock": 0, "stickyweb": 0, "toxicspikes": 0}, "order": []}
  ],
  "team": [
    [{"species": "pikachu", "hp": 26, "maxhp": 110, "status": "", "sleepTime": 0,
      "boosts": [0, 0, 0, 0, 0, 0, 0], "fainted": false, "item": "", "ability": "runaway",
      "confused": false, "confusionTime": 0, "timesAttacked": 0}],
    [{"species": "blastoise", "hp": 92, "maxhp": 154, "status": "", "sleepTime": 0,
      "boosts": [0, 0, 0, 0, 0, 0, 0], "fainted": false, "item": "", "ability": "runaway",
      "confused": false, "confusionTime": 0, "timesAttacked": 0}]
  ]
}
```

**Mapeo Showdown → snapshot** (el runner C++ hace lo análogo con los getters de `Battle`):

| Campo snapshot | Showdown | Motor |
|---|---|---|
| `turn` | contador del driver (pasos `kind:"turn"` completados) | `TurnCount()` |
| `winner` | `b.winner === "p1" ? 0 : b.winner === "p2" ? 1 : -1` | `Winner()` |
| `weather` | `{"":"","sunnyday":"sun","raindance":"rain","sandstorm":"sand","snowscape":"snow","hail":"hail"}[b.field.weather]` | `WeatherCode(CurrentWeather())` |
| `weatherTurns` | `b.field.weather ? b.field.weatherState.duration : 0` | `WeatherTurnsLeft()` |
| `active[s]` | `order[s].indexOf(b.sides[s].active[0])` | `ActiveIndex(s)` |
| `sides[s].hazards.stealthrock/stickyweb` | presente en `sideConditions` → 1, si no 0 | `SideLayers(s, id)` |
| `sides[s].hazards.spikes/toxicspikes` | `sideConditions[id].layers || 0` | `SideLayers(s, id)` |
| `sides[s].order` | ids modelados de `sideConditions` ordenados por `effectOrder` asc | orden interno (`order`) filtrado a las 4 trampas |
| `team[s][i].species` | `p.species.id` de `order[s][i]` | `TeamMember(s,i).speciesId` |
| `hp` / `maxhp` | `p.hp` / `p.maxhp` | `hp` / `stats[StatHp]` |
| `status` | `p.status || ""` | `StatusCode(status)` |
| `sleepTime` | `p.status === "slp" ? p.statusState.time : 0` | `status == Sleep ? statusCounter : 0` |
| `boosts` | `[atk,def,spa,spd,spe,accuracy,evasion]` | `boosts[1..7]` en ese orden |
| `fainted` / `item` / `ability` | `p.fainted` / `p.item \|\| ""` / `p.ability \|\| ""` | `fainted` / `itemId` / `abilityId` |
| `confused` / `confusionTime` | `!!p.volatiles.confusion` / `p.volatiles.confusion?.time ?? 0` | `confused` / `confusionTime` |
| `timesAttacked` | `p.timesAttacked ?? 0` | `timesAttacked` |

`order[s]` se captura una sola vez tras la vista previa (`[...b.sides[s].pokemon]`), porque Showdown
reordena `side.pokemon` al cambiar. `team[s][i]` se emite siempre en el orden original.

### 4.8 Runner C++ (`runner.cpp`)

- **CLI**: `CellZeroParityRunner.exe <dataDir> <cases.json> <out.json> [--roundtrip]`.
- Carga `CcData` una vez (`LoadCcData`); lee casos con `ParseJson(ReadTextFile)`.
- Por caso: arma los `BattlePokemon` (todos los campos del perfil), carga `startDraws` + `steps[*].draws`
  aplanadas en un `ScriptedRng`, construye `Battle b(data, team1, team2, rng)`, llama `Start()` y anota el
  tramo de llamadas. Después, por paso: aplica las elecciones (`move` → `ChooseMove(side, index)`,
  `switch` → `ChooseSwitch(side, index)`), comprueba `BothChosen()` (si no → `choice_rejected`), `Step()`,
  anota llamadas del tramo y snapshot. Captura `std::exception` → `error`.
- Para las llamadas necesita los `(from, to, raw)` de cada `Random`: se implementa en `runner.cpp` un
  `ParityRng : public cc::IBattleRng` (cola de crudos + vector de llamadas) o se añade a `ScriptedRng` un
  registro opcional de llamadas; el runner es autónomo y no contamina el núcleo (preferible `ParityRng`
  local; así `ScriptedRng` solo gana lo necesario para serializar).
- **`--roundtrip`** (opcional, para M1n-c): tras cada paso, `s = b.Serialize()`; se crea un gemelo
  `Battle twin = Battle::Restore(data, s, rngTwin)` con un `ScriptedRng` cargado con el estado restante
  del RNG original; se comprueba `twin.Serialize() == s`; en el paso siguiente se alimentan las mismas
  tiradas a ambos y se comparan snapshots y serializaciones. Cualquier diferencia → `roundtrip_mismatch`.
- **Salida** (`runner_out.json`): por caso `{seed, start:{calls, error}, steps:[{calls:[[base,span,raw,value],…],
  snapshot:{…}, error}], winner, roundtripOk, error}`. Exit code 0 si el runner pudo ejecutar todos los
  casos (los fallos de paridad los decide el comparador JS); ≠ 0 si no puede leer/escribir o hay un fallo
  interno.

### 4.9 Informe, fallos y diferencias conocidas

`random_battles.cjs` compara y escribe `.cache/random_report.json` (+ resumen por consola):

```json
{
  "schema": 1, "showdown": "0.11.11", "profile": "p1", "baseSeed": 20261222,
  "casesRequested": 200, "casesRun": 200, "casesPassed": 197, "casesFailed": 2,
  "casesSkipped": {"speed_tie": 1, "unsupported_float_random": 0, "showdown_error": 0},
  "stepsCompared": 2411, "drawsCompared": 9840,
  "failures": [{
    "seed": 20261231, "kind": "call_mismatch", "step": 4, "stepKind": "turn",
    "choices": [{"side": 0, "kind": "move", "index": 1}, {"side": 1, "kind": "switch", "index": 1}],
    "firstCallDiff": {"index": 2, "expected": [0, 16, 15], "actual": [0, 100, 7]},
    "stateDiffs": [{"path": "team[1][0].hp", "expected": 0, "actual": 12}],
    "showdownLog": ["|move|p1a: Pikachu|Quick Attack|p2a: Blastoise", "|-damage|p2a: Blastoise|0 fnt"]
  }]
}
```

- **Tipos de fallo**: `call_mismatch`, `overdraw`, `leftover_draws`, `state_mismatch`, `choice_rejected`,
  `engine_error`, `roundtrip_mismatch`. **Omisiones**: `speed_tie`, `unsupported_float_random`,
  `showdown_error`. `stateDiffs` muestra hasta 10 rutas con esperado/actual; `showdownLog` son las últimas
  líneas del log de Showdown del paso (sin `|t:`).
- **Diferencias conocidas** (no cuentan como fallo si el perfil las excluye): empates de velocidad
  (`speed_tie`), PP Ups (fuera del snapshot), todo lo listado como «Aún fuera (M1j+)» en el README (fuera
  de los pools). No se mantiene una lista de excepciones por semilla: si un fallo se entiende y es una
  diferencia real de reglas, se arregla en el motor con su escenario en `probe.cjs` + test; si es una
  limitación aceptada, se documenta y se excluye del perfil/snapshot.
- **Triaje**: `call_mismatch` → comparar la llamada esperada con la del motor y mirar el log de Showdown
  del paso (normalmente una tirada de más/menos por un efecto no modelado); `state_mismatch` con llamadas
  iguales → fórmula/orden de resolución; `leftover_draws` → el motor se saltó una tirada que Showdown sí
  hace (o Showdown hizo una de más por algo no modelado).

### 4.10 Semillas, número de casos, rendimiento e integración local

- **Semilla base**: `20261222` por defecto (anotada en el informe). Un fallo se reproduce con
  `node game\tools\parity\random_battles.cjs --profile p1 --case 20261231 --cases 1`.
- **Rápido (cada cambio del motor)**: P0 100 casos + P1 100 casos (~< 30 s; el runner C++ es rápido, Showdown
  en Node es el coste). **Hito M1 / nightly local**: 1.000 casos por perfil P0–P3 (`--profile all --cases
  1000 --seed 20261222`), más `--roundtrip` sobre 200 casos; objetivo < 2–3 min.
- **Integración local (sin GitHub Actions)**: `game/tools/check_all.ps1` ejecuta en orden:
  `node game\tools\build_data\check_data.mjs` → `.\game\tools\core_tests\build.ps1` → `node
  game\tools\parity\probe.cjs` (con `SD_CACHE` si está definido) → `.\game\tools\parity\build_runner.ps1` →
  `node game\tools\parity\random_battles.cjs --profile all --cases 100` (rápido). README documenta los
  comandos y qué significa cada código de salida. Si algún día se añade CI, basta con llamar a
  `check_all.ps1`.
- **Criterio de aceptación de M1n-c**: P0 y P1 pasan con 0 fallos inesperados y 0 omisiones en P0
  (las omisiones por empate en P1 ≤ 5 %); `--roundtrip` pasa; informe reproducible (mismo seed y perfil →
  mismo `casesPassed/Failed/seed`); P2/P3 se incorporan y sus fallos se triagean/arreglan (los que sean bugs
  del motor van en slices posteriores con su escenario en `probe.cjs` + test).

### 4.11 Riesgos (M1n-c)

- **Volumen de divergencias al abrir P1/P2**: es el objetivo del arnés; hay que reservar tiempo para
  triaje y arreglos (posiblemente M1j/M1k). Mitigación: perfiles incrementales; P0 primero (debe salir
  limpio casi a la primera) y luego P1.
- **Empates de velocidad**: no se modelan aún; los perfiles los evitan y se truncan casos con tope de skips.
  Cuando M1k aborde el RNG de `speedSort`/`eachEvent`, se podrá activar `allowSpeedTies` y comparar llamada
  a llamada también ahí.
- **Showdown cambia entre versiones**: se fija `0.11.11` (npm) y el informe lleva la versión; actualizar es
  un slice consciente.
- **`side.pokemon` reordenado, turnos y PP Ups**: ya resueltos en el diseño (§4.2); si algún día se compara
  PP, decidir antes si el motor adopta PP máximos (×1,6) o se envía otra cosa.
- **Rendimiento de CcJson con casos grandes**: 1.000 casos × ~25 pasos ≈ pocos MB; el parser mínimo va
  sobrado; si no, dividir en lotes de 100 casos.

---

## 5. Plan por slices

Convención del repo: rama `feat/m1n-<letra>-<tema>` (worktree en `.worktrees/` si aplica), commits
descriptivos, plan en `docs/superpowers/plans/` con sección «As-built», README actualizado, sonda/tests
verificados antes de mergear. No se toca Unreal en M1n.

### M1n-a — Serialización y restauración (round-trip)

**Objetivo:** `Battle::Serialize()` / `Battle::Restore()` con JSON versionado, RNG serializable (`Prng` y
`ScriptedRng`) y tests de round-trip.

- **Ficheros:**
  - `game/CellZero/Source/CellZeroCore/CcJson.h/.cpp` — `JsonToString`.
  - `game/CellZero/Source/CellZeroCore/CcBattle.h` — `RngState`, virtuales nuevos en `IBattleRng`,
    `Prng::State/SetState/GetRngState/SetRngState`, `ScriptedRng::RemainingValues/SetValues/GetRngState/
    SetRngState`, `Battle::kSaveVersion`, `Battle::Serialize`, `Battle::Restore`, `LoadFromSave` privado.
  - `game/CellZero/Source/CellZeroCore/CcBattleSave.cpp` (nuevo) — implementación de `Serialize`,
    `Restore` y validación.
  - `game/CellZero/Source/CellZeroCore/CcData.h/.cpp` — `showdownVersion` (leyendo `meta.json`).
  - `game/tools/core_tests/build.ps1` — añadir `CcBattleSave.cpp`.
  - `game/tools/core_tests/tests.cpp` — tests de §3.7.
  - `game/CellZero/README.md`, plan `docs/superpowers/plans/2026-12-22-m1n-a-serializacion.md`.
- **Tests:** los 10 de §3.7.
- **Aceptación:** 78 tests existentes siguen verdes; nuevos tests verdes; `Restore(Serialize(b)).Serialize()
  == Serialize(b)`; continuación idéntica con `Prng` y `ScriptedRng`; entradas inválidas rechazadas con
  mensaje; README/plan actualizados.
- **Riesgo / estimación:** bajo-medio · ~1–1,5 días.

### M1n-b — EXP, niveles y aprendizaje (datos + módulo puro)

**Objetivo:** datos de crecimiento/EXP base/learnset de nivel + `CcProgress` con fórmula Gen IX, reparto,
subida de nivel y aprender movimientos.

- **Ficheros:**
  - `game/tools/build_data/build_data.mjs` (CSV nuevos, campos en `species.json`, `experience.json`,
    `learnsets_level.json`, `meta.json` con `dataHash`/`expFallbacks`), `check_data.mjs` (validaciones
    nuevas), `game/tools/build_data/.cache` (ignorado).
  - `game/CellZero/Data/{species,experience,learnsets_level,meta}.json` regenerados (y `meta.counts`).
  - `game/CellZero/Source/CellZeroCore/CcData.h/.cpp` — `GrowthRate`, `LevelMove`, `LevelLearnset`,
    `SpeciesData.growthRate/baseExp`, `CcData.expTable/levelLearnsets/dataHash/LevelLearnsetOf`.
  - `game/CellZero/Source/CellZeroCore/CcProgress.h/.cpp` (nuevos).
  - `game/CellZero/Source/CellZeroCore/CcBattle.h` — `Battle::MutableTeamMember(side, idx)`.
  - `game/tools/core_tests/build.ps1` (añadir `CcProgress.cpp`), `tests.cpp` (tests de §2.6).
  - `CcBattleSave.cpp` — incluir/comprobar `dataHash` en la instantánea (clave opcional→obligatoria desde
    este slice; sin partidas previas que migrar); test correspondiente.
  - `game/CellZero/README.md`, plan M1n-b.
- **Aceptación:** `node game\tools\build_data\build_data.mjs` y `check_data.mjs` verdes; tests nuevos
  verdes (dorados de §2.3.3 y §2.4); `data.dataHash` no vacío y validado en `Restore`; 1.416 especies con
  `growthRate`, `baseExp > 0` y learnset de nivel; README/plan actualizados.
- **Riesgo / estimación:** bajo-medio · ~1,5–2 días.

### M1n-c — Arnés de paridad aleatoria

**Objetivo:** `random_battles.cjs` + `runner.cpp` + perfiles P0/P1 (y P2/P3 en la medida que el motor
soportado lo permita), informe JSON, comparación de llamadas y snapshots, `--roundtrip`.

- **Ficheros:**
  - `game/tools/parity/random_battles.cjs` (nuevo), `runner.cpp` (nuevo), `build_runner.ps1` (nuevo),
    `.gitignore` (`bin/`), `game/tools/check_all.ps1` (nuevo, opcional recomendado).
  - `game/CellZero/README.md` (sección de paridad aleatoria: comandos, perfiles, informe, diferencias
    conocidas), plan M1n-c con as-built.
  - Sin cambios de motor por el arnés en sí; los bugs que descubra P0/P1 se arreglan en el mismo slice
    (cada uno con su escenario en `probe.cjs` + test en `tests.cpp`) o se derivan documentados.
- **Aceptación:** los comandos de §4.10 funcionan; P0 200 casos y P1 200 casos con 0 fallos inesperados
  (salvo bugs encontrados que se corrigen), P0 con 0 omisiones; `--roundtrip` verde; informe JSON con el
  formato de §4.9; `--case` reproduce un fallo; documentación actualizada.
- **Riesgo / estimación:** medio · ~2–3 días (incluye triaje/arreglos de lo que salga en P0/P1; P2/P3
  pueden solaparse con M1j/M1k).

### Orden, dependencias y coordinación

- Orden recomendado: **M1n-a → M1n-b → M1n-c**. M1n-b añade `dataHash` y una clave opcional a la
  instantánea (encaja en el diseño de M1n-a); M1n-c usa `Serialize/Restore` para `--roundtrip`.
- **M1j (terreno/pantallas)**: si entra antes que M1n-a, su estado (terreno + duración y pantallas por
  lado) se incluye en el esquema v1; si entra después, añade campos opcionales y amplía
  `save_roundtrip_preserves_all_fields`. En ambos casos, regla: **todo campo nuevo de `Battle`/
  `BattlePokemon` va a `Serialize`, `LoadFromSave` y al test de campos**.
- **M1k / modelos de empates**: cuando el motor consuma RNG en los desempates de velocidad de
  `Update`/residuales como Showdown, se añade un perfil con `allowSpeedTies: true` y se compara llamada a
  llamada también ahí.
- Estimación total M1n: **~5–6,5 días** de trabajo de un desarrollador (sin contar arreglos grandes que
  descubra P2/P3).

---

## 6. Decisiones abiertas (para Javier; si no dice nada, se aplican los valores por defecto)

1. **Bonus de entrenador ×1,5 en PvE**: oficialmente Gen IX **no** lo aplica (terminó en Gen VI). Por
   defecto `trainerBattle = false`. Si se quiere sabor clásico en PvE, activar el flag en `AwardExperience`
   (sería una regla propia de CellZero, documentada).
2. **Bonus de amistad alta (4915/4096, amistad ≥ 220)**: por defecto `false` en M1n-b (se puede activar
   cuando el modelo de amistad exista; `happiness` ya está en `BattlePokemon`, por defecto 255).
3. **PP Ups en el motor**: Showdown usa PP máximos (×1,6) y el motor PP base. Para M1n-c no se comparan PP
   y los perfiles evitan agotarlos. ¿Se alinea el motor a PP máximos en M1k o se deja PP base y se documenta?
4. **Empates de velocidad**: se excluyen en perfiles sin `allowSpeedTies` y se contabilizan como omitidos.
   ¿Se aborda el RNG de `speedSort`/`eachEvent` en M1k?
5. **`baseExp` de las 47 Megas nuevas**: fallback a la especie base; ¿se acepta o se busca otra fuente?
6. **Política de learnset de nivel** (unión de la cadena de Showdown, generación más alta, nivel mínimo):
   ¿vale para CellZero o se prefiere el learnset propio de la especie sin preevoluciones?
