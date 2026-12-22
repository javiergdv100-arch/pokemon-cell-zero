# M1n-a — Serialización y restauración de la batalla

- **Fecha:** 22/12/2026
- **Estado:** implementado (motor + tests + `--roundtrip` del arnés)
- **Rama / worktree:** `feat/m1n-serializacion` / `.worktrees/m1n-serializacion` (base `main` en `ae3ab33`)
- **Spec:** `docs/superpowers/specs/2026-12-22-m1n-exp-serializacion-paridad.md` (§3, adaptada al estado real de `main`)
- **Ficheros:**
  - `game/CellZero/Source/CellZeroCore/CcBattleSerialization.cpp` (nuevo: `Battle::Serialize/Restore`, `Collect*/Apply*`)
  - `game/CellZero/Source/CellZeroCore/CcBattle.h/.cpp` (`RngState`, RNG serializable, API de `Battle`)
  - `game/CellZero/Source/CellZeroCore/CcJson.h/.cpp` (`JsonToString`)
  - `game/CellZero/Source/CellZeroCore/CcData.h/.cpp` (`meta.json` → `showdownVersion`/`dataHash`)
  - `game/tools/core_tests/tests.cpp` y `build.ps1`; `game/tools/parity/runner.cpp`, `build_runner.ps1`, `random_battles.cjs`
  - `game/CellZero/README.md`

---

## 1. Objetivo y alcance

`Battle` debe poder guardarse a JSON en cualquier momento entre `Step()`s y restaurarse en otra instancia con
el mismo `CcData` y un `IBattleRng` externo, de forma que ambas batallas evolucionen **idénticamente** (mismos
eventos, mismo estado serializado y mismo consumo de RNG). Incluye:

- Serialización compacta en UTF-8 con claves ordenadas y `version` de esquema (`cellzero.battle` v1).
- Estado del RNG inyectado dentro de la instantánea (`Prng` y `ScriptedRng`; un `IBattleRng` desconocido no es
  serializable y `Serialize` lanza `"RNG no serializable"`).
- Validación estricta al restaurar con errores que incluyen ruta y motivo (`std::runtime_error`), sin tocar el
  RNG externo si algo falla.
- Round-trip en tests C++ (estado rico a mitad de batalla, elección parcial, reemplazo, pivote pendiente de
  Chilly Reception, batalla terminada, corrupción/versión, RNG `Prng`/`ScriptedRng`, escenario real de
  `probe.cjs`) y en el runner de paridad (`random_battles.cjs --roundtrip`).

No entra en esta slice: EXP/niveles/learnsets (`M1n-b`), `dataHash` real en `meta.json` (`M1n-b`),
`subHp`/Sustituto (`M1l` en otra rama) ni Mega/Tera/Dynamax/volátiles de otras ramas en vuelo. El inventario
está centralizado para que añadirlos sea trivial (§7).

---

## 2. API pública

```cpp
// CcBattle.h
struct RngState {
    std::string kind;              // "prng" | "scripted" | ""
    uint64_t prngState = 0;        // solo "prng"
    std::vector<int> scriptValues; // solo "scripted": tiradas crudas restantes
    int scriptOverdraws = 0;       // solo "scripted"
};

class IBattleRng {
    // ... Random / RandomChance ...
    virtual bool GetRngState(RngState& out) const { (void)out; return false; }
    virtual bool SetRngState(const RngState& in) { (void)in; return false; }
};

class Prng : public IBattleRng {
    uint64_t State() const;
    void SetState(uint64_t s);        // std::invalid_argument si s == 0
    bool GetRngState(RngState& out) const override; // kind="prng", prngState=state
    bool SetRngState(const RngState& in) override;  // exige kind=="prng" y prngState != 0
};

class ScriptedRng : public IBattleRng {
    std::vector<int> RemainingValues() const;
    void SetValues(std::vector<int> values, int overdrawCount = 0); // std::invalid_argument si overdrawCount < 0
    bool GetRngState(RngState& out) const override; // kind="scripted", cola + overdraws
    bool SetRngState(const RngState& in) override;  // exige kind=="scripted" y overdraws >= 0
};

class Battle {
public:
    static constexpr int kSaveVersion = 1;
    // Instantanea JSON compacta del estado completo (incluye RNG). Lanza std::runtime_error si el RNG no es
    // serializable. events NO se incluye: tras Restore, Events() esta vacio hasta el siguiente Step().
    std::string Serialize() const;
    // Crea una batalla nueva desde la instantanea. Lanza std::runtime_error si JSON/version/datos/validacion
    // fallan y deja rng sin tocar si falla. allowDataMismatch solo para depuracion (omite dataHash).
    static Battle Restore(const CcData& data, const std::string& json, IBattleRng& rng, bool allowDataMismatch = false);
private:
    Json CollectBattleState() const;   // inventario JSON de Battle/SideConds/RNG
    void ApplyBattleState(const Json& root, bool allowDataMismatch);
    void LoadFromSave(const Json& root, bool allowDataMismatch = false);
};

// CcJson.h
std::string JsonToString(const Json& j, bool pretty = false);
```

`Battle` tiene miembros referencia (`data`, `rng`), así que no es asignable pero sí movible/construible por
valor: `Battle r = Battle::Restore(data, json, rng);` funciona (NRVO/movimiento). Para un miembro de clase del
juego, usar `TUniquePtr<Battle>` o inicializar en el constructor.

`CcData` añade `showdownVersion` y `dataHash` (ambos leídos de `meta.json`; `showdownVersion` obligatorio).
En `main` `meta.json` aún no tiene `dataHash` (`data.dataHash` vacío): la instantánea incluye
`engine.dataHash` solo si `data.dataHash` no está vacío. Al restaurar:
- si `data.dataHash` no está vacío → `engine.dataHash` obligatorio e igual (salvo `allowDataMismatch`);
- si `data.dataHash` está vacío → se rechaza una instantánea que traiga `engine.dataHash` no vacío (salvo
  `allowDataMismatch`), para no cargar datos de otra versión.

### 2.1 `JsonToString`

- Objetos con claves ordenadas (`std::map`, orden estable), arrays en orden; compacto por defecto
  (`{"a":1,"b":[true,null]}`) y `pretty=true` con sangría de 2 espacios.
- Cadenas: `"` → `\"`, `\` → `\\`, controles con `\b \f \n \r \t` y el resto `< 0x20` como `\u00xx`; los bytes
  UTF-8 válidos pasan tal cual (los ids de las instantáneas son ASCII).
- Números: entero sin decimales si `num == floor(num)` y `|num| <= 2^53` (`%lld`); si no `%.17g`. Lanza
  `std::runtime_error` con números no finitos o tipos desconocidos.

---

## 3. Esquema `cellzero.battle` v1

Ejemplo compacto abreviado (las claves se emiten en orden alfabético por `JsonToString`):

```json
{"actionSelfSwitch":false,"active":[0,0],
 "chosen":[{"index":-1,"kind":"none"},{"index":-1,"kind":"none"}],
 "engine":{"showdown":"0.11.11"},"format":"cellzero.battle",
 "pendingMove":[false,false],"pivot":{"pending":false,"remaining":[],"side":-1},
 "rng":{"kind":"prng","state":"5a3c1f0e9b7d2468"},
 "sides":[{"hazards":{"spikes":0,"stealthrock":0,"stickyweb":0,"toxicspikes":0},
           "order":[],"screens":{"auroraveil":0,"lightscreen":0,"reflect":0}},{...}],
 "team":[[{...pokemon...}],[{...}]],
 "terrain":"","terrainTurns":0,"turn":0,"turnMoveResult":[0,0],"version":1,
 "weather":"","weatherTurns":0,"winner":-1}
```

Con `ScriptedRng`: `"rng":{"kind":"scripted","overdraws":0,"values":[0,23,15]}`.

### 3.1 Inventario `Battle` + `SideConds` + RNG (`CollectBattleState` / `ApplyBattleState`)

| Campo de `Battle` | Clave JSON | Obligatorio en v1 | Notas |
|---|---|---|---|
| `turnCount` | `turn` | sí | `>= 0` |
| `winner` | `winner` | sí | `-1/0/1` + coherencia (§4) |
| `weather` | `weather` | sí | `""`/`sun`/`rain`/`sand`/`snow`/`hail` (solo códigos canónicos) |
| `weatherTurns` | `weatherTurns` | sí | `0` sin clima; `1..8` con clima |
| `terrain` | `terrain` | no (def. `""`) | añadido por M1j; `""`/`electric`/`grassy`/`psychic`/`misty` |
| `terrainTurns` | `terrainTurns` | no (def. `0`) | `0` sin terreno; `1..8` con terreno |
| `active[2]` | `active` | sí | array de 2 índices en `0..team[s].size()-1` |
| `chosen[2]` (`Choice{kind,index}`) | `chosen` | sí | `kind`: `none`/`move`/`switch`; `index`: `-1` / `0..3` / `0..tamaño-1` |
| `pendingMove[2]` | `pendingMove` | sí | 2 bools |
| `turnMoveResult[2]` | `turnMoveResult` | sí | 2 enteros en `{0,1,2}` |
| `actionSelfSwitch` | `actionSelfSwitch` | no (def. `false`) | flag interno del último `ResolveAction` |
| `pivotPending/pivotSide/pivotRemaining` | `pivot: {pending, side, remaining:[[side,slot]...]}` | no (def. `false/-1/[]`) | pausa de Chilly Reception; coherencia §4 |
| `sides[2]` | `sides` | sí | array de 2 objetos; ver abajo |
| `team[2]` | `team` | sí | array de 2 arrays de 1..6 Pokémon |
| `rng` (externo) | `rng` | sí | `prng` (`state` hex 16) o `scripted` (`values`, `overdraws`) |
| `events` | — | — | no se serializa; `Restore` deja `Events()` vacío |
| `data` (externo) | `engine` | sí | `{"showdown": "...", ["dataHash": "..."]}` |

`sides[i]`:

| Campo de `SideConds` | Clave JSON | Obligatorio | Rango |
|---|---|---|---|
| `stealthrock` | `hazards.stealthrock` | sí | 0..1 |
| `spikes` | `hazards.spikes` | sí | 0..3 |
| `toxicspikes` | `hazards.toxicspikes` | sí | 0..2 |
| `stickyweb` | `hazards.stickyweb` | sí | 0..1 |
| `reflectTurns` | `screens.reflect` | no (def. 0; `screens` opcional) | 0..8 |
| `lightScreenTurns` | `screens.lightscreen` | no (def. 0) | 0..8 |
| `auroraVeilTurns` | `screens.auroraveil` | no (def. 0) | 0..8 |
| `order` | `order` | sí | array de ids de trampa conocidos, sin duplicados, cada uno con capas > 0 (subconjunto válido) |

### 3.2 Inventario `BattlePokemon` (`CollectPokemonState` / `ApplyPokemonState`)

Los 25 campos del esquema v1 original son **obligatorios**; los 11 campos añadidos después por M1g2/M1h3/M1h4
(sobre el ejemplo de la spec) son **opcionales con valor por defecto** en la lectura para no romper v1, pero
`CollectPokemonState` los emite siempre y, si están presentes, se validan con el mismo rigor:

| Campo | Clave JSON | Obligatorio | Validación |
|---|---|---|---|
| `speciesId` | `species` | sí | existe en `data.species` |
| `level` | `level` | sí | 1..1000 |
| `natureId` | `nature` | sí | `""` o existe en `data.natures` |
| `moveIds[4]` | `moves` | sí | array de 4; cada `""` o existe en `data.moves` |
| `iv[6]` | `iv` | sí | objeto `{hp,atk,def,spa,spd,spe}`; 0..31 |
| `ev[6]` | `ev` | sí | objeto 6 stats; 0..252 |
| `stats[6]` | `stats` | sí | objeto 6 stats; 1..1000000 |
| `hp` | `hp` | sí | 0..`stats.hp`; coherencia con `fainted`: `fainted == (hp == 0)` |
| `pp[4]` | `pp` | sí | array de 4; 0..9999; 0 si la ranura de movimiento está vacía |
| `status` | `status` | sí | `""`/`brn`/`par`/`psn`/`tox`/`slp`/`frz` |
| `statusCounter` | `statusCounter` | sí | 0..255 |
| `boosts[8]` | `boosts` | sí | objeto 7 etapas `{atk,def,spa,spd,spe,accuracy,evasion}`; −6..6 |
| `fainted` | `fainted` | sí | bool |
| `confused` | `confused` | sí | bool |
| `confusionTime` | `confusionTime` | sí | 0..255 |
| `flinch` | `flinch` | sí | bool |
| `timesAttacked` | `timesAttacked` | sí | 0..100000000 |
| `abilityId` | `ability` | sí | `""` o existe en `data.abilities` |
| `itemId` | `item` | sí | `""` o existe en `data.items` |
| `choiceLockSlot` | `choiceLockSlot` | sí | −1..3 |
| `newlySwitched` | `newlySwitched` | sí | bool |
| `hurtThisTurn` | `hurtThisTurn` | sí | bool |
| `hitByFoeThisTurn` | `hitByFoeThisTurn` | sí | bool |
| `lastTurnMoveFailed` | `lastTurnMoveFailed` | sí | bool |
| `happiness` | `happiness` | sí | 0..255 |
| `swordBoostUsed` | `swordBoostUsed` | no (def. false) | bool (Intrepid Sword) |
| `shieldBoostUsed` | `shieldBoostUsed` | no (def. false) | bool (Dauntless Shield) |
| `syrupUsed` | `syrupUsed` | no (def. false) | bool (Supersweet Syrup) |
| `focusEnergy` | `focusEnergy` | no (def. false) | bool (volátil) |
| `gemActive` | `gemActive` | no (def. false) | bool (volátil) |
| `micleBerry` | `micleBerry` | no (def. false) | bool (volátil) |
| `micleBerryTurns` | `micleBerryTurns` | no (def. 0) | 0..255 |
| `mirrorHerbBoosts[8]` | `mirrorHerbBoosts` | no (def. 0) | objeto 7 etapas; −6..6 |
| `mirrorHerbReady` | `mirrorHerbReady` | no (def. false) | bool |
| `metronomeLastMove` | `metronomeLastMove` | no (def. `""`) | `""` o existe en `data.moves` |
| `metronomeCount` | `metronomeCount` | no (def. 0) | 0..100000000 |

Notas de inventario:
- `boosts[StatHp]` y `mirrorHerbBoosts[StatHp]` (índice 0) son estado muerto en el motor actual: se inicializan
  a 0 y ningún camino los escribe (todos los bucles empiezan en `StatAtk`). Se serializan las 7 etapas
  `atk..evasion` como en el ejemplo de la spec; al restaurar el índice 0 queda a 0.
- `events` no se serializa (es la salida del último `Step()`, se limpia en el siguiente).
- `pendingMove`, `turnMoveResult` y `actionSelfSwitch` se guardan aunque entre `Step()`s suelen ser
  `false/0/false` (o `actionSelfSwitch=true` mientras hay pivote pendiente); así el snapshot es exhaustivo.

---

## 4. Validación al restaurar

`Battle::Restore` parsea con `ParseJson` (fallo → `"SaveState v1: JSON invalido: ..."`) y llama a
`ApplyBattleState`, que valida todo antes de tocar el RNG externo. Los errores tienen la forma
`"SaveState v1: <ruta>: <motivo>"` (p. ej. `"SaveState v1: team[0][0].hp: valor 9999 > stats.hp (110)"`).

1. Raíz objeto; `format == "cellzero.battle"` (si no, error en `format`); `version` entero == 1 (si no,
   `"version no soportada (N; se esperaba 1)"`). Son las dos primeras comprobaciones.
2. `engine` objeto; `engine.showdown` cadena presente e igual a `data.showdownVersion` (si `CcData` no tiene
   versión, error); `engine.dataHash` según §2.
3. `turn` entero 0..1e9; `winner` ∈ {−1,0,1}.
4. `weather` canónico y `weatherTurns` coherentes (0 sin clima, 1..8 con clima); `terrain`/`terrainTurns`
   opcionales con la misma regla.
5. `team`: array de 2 arrays de 1..6 Pokémon; cada Pokémon según §3.2; `hp`/`fainted` coherentes.
6. Coherencia de `winner` con los equipos:
   - `winner == s` → el bando `1-s` debe estar entero debilitado (el ganador puede tener vivos o estar
     también agotado: KO mutuo por Vidafera/retroceso; `CheckWinner` declara ganador en el primer KO).
   - `winner == -1` → no puede haber solo un bando agotado (ambos vivos, o ambos agotados como empate).
7. `active`: 2 índices en rango; `chosen`: 2 objetos `{kind,index}` con las reglas de §3.1 (no se exige que la
   elección sea tácticamente válida: puede haber una elección parcial antes de `Step`); `pendingMove` 2 bools;
   `turnMoveResult` 2 enteros en {0,1,2}.
8. `sides`: 2 objetos; capas de trampas en rango; `order` con ids conocidos, sin duplicados y con capas > 0;
   `screens` (si existe) con turnos 0..8; campos ausentes opcionales toman su valor por defecto.
9. `pivot` (si existe): `pending` bool, `side` entero: si `pending=false` → `side == -1` y `remaining` vacío;
   si `pending=true` → `side` ∈ {0,1} y cada `remaining[i]` es `[side,slot]` con `side` 0..1 y `slot` 0..3.
   `actionSelfSwitch` bool si existe.
10. `rng`: objeto con `kind`:
    - `"prng"`: `state` cadena de exactamente 16 dígitos hexadecimales (`[0-9a-fA-F]`) y valor ≠ 0.
    - `"scripted"`: `values` array de enteros en rango `int` y `overdraws` entero 0..`INT_MAX`.
    - `kind` desconocido → error.
11. Números: se exige tipo número, finito, entero exacto (`d == floor(d)`) y en rango `int` antes de convertir
    (un `1.5` o `1e20` no pasa).
12. **Campos desconocidos se ignoran** (raíz, `engine`, `sides[i]`, Pokémon, objetos de stats, etc.).
13. **RNG externo**: se llama a `rng.SetRngState(rs)` al final, cuando todo lo demás ya es válido; si devuelve
    `false` (p. ej. instantánea `prng` con un `ScriptedRng` o un `IBattleRng` opaco) se lanza error y el RNG
    queda intacto. `Prng::SetRngState` y `ScriptedRng::SetRngState` validan antes de mutar.

---

## 5. Tests C++ añadidos (`tests.cpp`, bloque `serializacion (M1n-a)`)

- `json_dump_roundtrip`: objetos/arrays/bools/null/enteros/dobles/cadenas con `"` `\` controles y UTF-8;
  claves ordenadas; escapes `\u0001`/`\n`; `%.17g`; `pretty=true`; números no finitos y tipo inválido lanzan.
- `prng_state_get_set`: 100 tiradas, `State`/`SetState`, `Random(2,100)`/`RandomChance`, `SetState(0)` lanza
  `std::invalid_argument` sin mutar, `Prng(0)` usa la semilla por defecto.
- `rng_state_roundtrip`: `Get/SetRngState` de `Prng` (incluido bit alto `0xFEDCBA9876543210`), `ScriptedRng`
  (cola parcial, cola vacía con `overdraws > 0` que conserva `Empty()==false`), tipo cruzado falla sin mutar,
  estados inválidos, `RemainingValues`/`SetValues`.
- `save_initial_and_determinism`: `Start()` → `Serialize()` dos veces idéntico; claves raíz ordenadas;
  `Restore` → `Serialize()` byte a byte; mismo estado de `Prng`; `Events()` vacío; `ScriptedRng` con cola
  intacta; hex de 16 dígitos con bit alto; RNG opaco hace fallar `Serialize` y `Restore`.
- `save_roundtrip_prng_continues_identically`: batalla representativa 3v3 (Choice Band, Restos, Baya
  Chesto, Heat Rock, trampas, clima, pantallas, estados, boosts, descanso…) con `Prng(20261222)`; 2 turnos →
  snapshot → 3 turnos en original vs restaurado con `Prng(999)`: eventos, `Serialize` final y `State()`
  idénticos. Rama alternativa: dos restauraciones de la misma instantánea con política de cambio voluntario
  en el primer paso → mismas elecciones/eventos/estado/RNG.
- `save_roundtrip_scripted_continues_identically`: cola guionizada determinista; se mide el consumo exacto de
  5 turnos y se repite con la cola exacta: 2 turnos → snapshot → 3 turnos en original y en restaurado con
  `ScriptedRng({})`; ambos terminan con `Remaining()==0`, `Overdraws()==0`, `Empty()==true`, mismos eventos y
  `Serialize` final. Caso extra con cola vacía: `overdraws > 0` se conserva y `Empty()` sigue false.
- `save_roundtrip_preserves_all_fields`: partida real con Mew (Sticky Web, 3 capas de Spikes, Stealth Rock,
  2 capas de Toxic Spikes en orden `[stickyweb, spikes, stealthrock, toxicspikes]`), Blastoise con Electric
  Surge (terreno eléctrico), Reflect, Light Screen y Sunny Day, y KO final (winner=0, turno 12). Se fijan
  todos los campos de los activos a valores no por defecto (cada boost distinto, `mirrorHerbBoosts`,
  `status`/`statusCounter`, `confusionTime`, `flinch`, `timesAttacked`, habilidad/objeto/`choiceLockSlot`,
  flags de turno, felicidad, flags de una vez por batalla, `focusEnergy`/`gemActive`/`micleBerry*`,
  `mirrorHerbReady`, `metronome*`, PP gastados, PS parciales en el vivo y debilitado con `hp=0`). Restaurar
  compara campo a campo con `SameBattlePokemon` y los getters (`TurnCount`, `Winner`, `ActiveIndex`,
  `CurrentWeather/WeatherTurnsLeft`, `CurrentTerrain/TerrainTurnsLeft`, `SideLayers`,
  `SideConditionTurnsLeft`), el orden de trampas en el JSON, `Serialize()` byte a byte y que `Step()` no hace
  nada con la batalla terminada.
- `save_roundtrip_mid_choice_and_replacement`: (a) `ChooseMove(0,…)` sin elegir el lado 1 → snapshot →
  restaurar → elegir lado 1 → `Step()` idéntico en ambos (eventos y `Serialize`); (b) KO del activo del lado 1
  con banca viva (`NeedsReplacement(1)`) → snapshot → restaurar → `ChooseSwitch(1,1)` → `Step()` idéntico.
- `save_roundtrip_probe_pivot`: escenario real de `probe.cjs` (`m1j_chilly_faster_pivot`, `ScriptedRng
  {0,23,15}`): tras el primer `Step()` hay pivote pendiente del lado 0, `pivot.remaining=[[1,0]]`,
  `actionSelfSwitch=true`, nieve 5 y las 3 tiradas del Tackle aún en la cola. Restaurar con `ScriptedRng({})`
  conserva `NeedsPivotSwitch(0)`, la cola viaja en la instantánea y al reanudar ambos obtienen los dorados
  (Pikachu 59, Snorlax 235, nieve 4, turno 1) y `Empty()`.
- `save_roundtrip_after_end`: 1v1 ganado por el bando 0 (`winner=0`) y por el bando 1 (`winner=1`);
  restaurar conserva ganador, equipos y `Serialize`; `Step()` (sin elección o con `ChooseMove`) no cambia
  nada y `Events()` sigue vacío.
- `save_restore_rejects_invalid`: más de 150 mutaciones corruptas con `RestoreThrows` (subcadena esperada en
  el mensaje) y comprobación de que el RNG externo queda intacto tras cada fallo: JSON inválido/raíz no
  objeto, `format`, `version` (2, 0, 1.5, cadena, ausente), `engine` (`showdown` ausente/distinto/no string,
  `dataHash` ajeno/no string, `allowDataMismatch`), `turn`, `winner` y coherencia, clima/terreno (alias no
  canónicos, rangos, coherencia), lados (longitud, capas, `order` desconocido/duplicado/sin capas, pantallas),
  equipos (tamaño 0/7, campos de Pokémon: especie/nivel/naturaleza/movimientos/IV/EV/stats/PS/fainted/PP/
  estado/contador/etapas/confusión/flinch/`timesAttacked`/habilidad/objeto/`choiceLockSlot`/flags/felicidad),
  campos M1g2/M1h3/M1h4 inválidos, `active`, `chosen`, `pendingMove`, `turnMoveResult`, `pivot`,
  `actionSelfSwitch`, `rng` (`kind`, `state` inválido/cero/hex/no string, `scripted` values/overdraws),
  tipo de RNG cruzado (`prng`↔`scripted`) y RNG opaco; además campos desconocidos ignorados y campos
  opcionales ausentes (compatibilidad v1) con sus valores por defecto.

Resultado: **120 tests, 7.015 comprobaciones, 0 fallos** (`build.ps1`, 0 avisos de compilación en los tests).

---

## 6. Arnés de paridad (`--roundtrip`)

- `runner.cpp`: `ParityRng` implementa `GetRngState`/`SetRngState` como `kind="scripted"` (cola de crudos
  restantes + `overdraws`). Con `--roundtrip`, `RunCase` hace en cada caso:
  - tras `Start()` (después de comparar llamadas y snapshot inicial),
  - antes de cada `Step()` (con las elecciones ya en `chosen[]`),
  - después de cada `Step()` (incluido el último paso / batalla terminada),
  un `Serialize()` → `Battle::Restore(data, snap, ParityRngNuevo)` → comprueba `Events()` vacío,
  `Serialize()` byte a byte igual y `Remaining()`/`Overdraws()` iguales; la batalla continúa siendo la
  restaurada (así cada paso posterior se juega desde una instantánea restaurada, comparando sus llamadas
  RNG y su snapshot canónico contra Showdown como siempre). Cualquier fallo se reporta como
  `roundtrip_mismatch` o `roundtrip_error` (con detalle en `choices`).
- El informe del runner incluye `roundtripSupported=true`, `roundtripChecks` por caso y total; `random_battles.cjs`
  lo refleja en `random_report*.json` (`roundtrip: "ok"`, `roundtripChecks`) y en consola.
- `build_runner.ps1` compila también `CcBattleSerialization.cpp`.
- `check_data.mjs` y `probe.cjs` no cambian (se ejecutan al final para verificar que siguen OK).

### 6.1 Verificación ejecutada

- `build.ps1`: 120 tests, 7.015 comprobaciones, 0 fallos.
- `build_runner.ps1`: OK.
- `node game\tools\parity\random_battles.cjs --roundtrip` (con `SD_CACHE`):
  - perfiles P0, P1, P2 y P3 con `--case 20261222`: 1/1 pass en cada uno; `roundtrip: ok` (5, 13, 5 y
    61 comprobaciones Serialize/Restore respectivamente; P3 recorre 30 pasos y 90 tiradas).
  - P3 `--cases 8 --seed 20261222 --roundtrip`: 8/8 pass, 222 pasos, 772 tiradas, **452** comprobaciones
    roundtrip OK.
  - P2 `--cases 8 --seed 20261222 --roundtrip`: 7/8 pass, 291 comprobaciones roundtrip OK; el único fallo es
    una divergencia de reglas preexistente con Showdown (`state_mismatch` en la seed 20261229, `team[1][1].hp`),
    no de serialización (`roundtrip: ok`, sin fallos `roundtrip_*`).
- `node game\tools\build_data\check_data.mjs`: OK.
- `SD_CACHE=... node game\tools\parity\probe.cjs`: exit 0.

---

## 7. Mantenimiento y decisiones

- **Inventario centralizado:** para añadir un campo nuevo a `BattlePokemon`, añadirlo en `CollectPokemonState`
  y en `ApplyPokemonState` (y en `SameBattlePokemon` del test si se quiere cubrir campo a campo). Para `Battle`,
  en `CollectBattleState` y `ApplyBattleState` (más `SideConds`). Un campo nuevo debe leerse como **opcional
  con valor por defecto** en `Apply*` para no romper instantáneas v1 anteriores; cambiar el formato/semántica
  de un campo existente o añadir uno obligatorio exige subir `kSaveVersion` y añadir migrador.
- **Campos de otras ramas en vuelo:** M1l (`subHp` de Sustituto), M1k (Mega/Tera/Dinamax…), M1g3 (habilidades
  L2) y M1m (dobles) deberán añadir sus campos nuevos como opcionales en `Apply*`/emisión en `Collect*`.
- **`winner` y KO mutuo:** la spec pedía "si winner == s, team[s] tiene algún vivo". El motor real puede
  declarar ganador en el primer KO y luego debilitar al ganador por Vidafera/retroceso (p. ej. 1v1 con Mew a
  ≤17 PS que debilita con Tackle y cae por Vidafera: `winner=0` con ambos equipos agotados). La validación
  exige que el perdedor esté agotado y admite al ganador agotado; con `winner=-1` admite ambos vivos o ambos
  agotados (empate) y rechaza solo un bando agotado. Así el `--roundtrip` del arnés no falla en finales
  legítimos del motor.
- **`hp`/`fainted`:** se exige coherencia `fainted == (hp == 0)` (el motor siempre los mantiene así).
- **`dataHash`:** en `main` aún no existe en `meta.json`; `CcData::dataHash` queda vacío y la instantánea omite
  `engine.dataHash`. Cuando M1n-b lo añada a `meta.json`, `Serialize` lo emitirá y `Restore` lo exigirá sin
  cambios adicionales en esta slice (ya implementado).
- **`weights`/tamaños:** la instantánea típica 1v1 ronda ~1.5 KB y 6v6 ~5 KB; irrelevante.
- **Riesgos:** olvidar un campo nuevo en `Collect*/Apply*` (mitigado con el test `preserves_all_fields` +
  `--roundtrip`); cambios de datos entre guardar y cargar (mitigado por `showdownVersion` y `dataHash` cuando
  exista); los `events` del último paso no se restauran (asumido).
