# M1n-a — Serialización y restauración de la batalla

- **Fecha:** 22/12/2026
- **Estado:** implementado (motor + tests + `--roundtrip` del arnés)
- **Rama / worktree:** `feat/m1n-serializacion` / `.worktrees/m1n-serializacion` (base `ae3ab33`; merge final con
  `main` `be5ea74` = M1l-a + M1k + revisión L1 + fixes de objetos + M1l-b + revisión M1l-a)
- **Spec:** `docs/superpowers/specs/2026-12-22-m1n-exp-serializacion-paridad.md` (§3, adaptada al estado real de `main`)
- **Ficheros:**
  - `game/CellZero/Source/CellZeroCore/CcBattleSerialization.cpp` (nuevo: `Battle::Serialize/Restore`, `Collect*/Apply*`;
    incluye los campos M1l-a y `turnMoveResult` 0..3)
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
| `turnMoveResult[2]` | `turnMoveResult` | sí | 2 enteros en `0..3` (0 sin definir, 1 éxito, 2 fallo, 3 NOT_FAIL de M1l-a: bloqueado por escudo, no fallido) |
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

Los 25 campos del esquema v1 original son **obligatorios**; los 23 campos añadidos después (11 de
M1g2/M1h3/M1h4 y 12 de M1l-a) son **opcionales con valor por defecto** en la lectura para no romper v1, pero
`CollectPokemonState` los emite siempre y, si están presentes, se validan con el mismo rigor (48 campos en total):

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
| `subHp` | `sub` | no (def. −1) | −1 (sin sustituto) o 0..`stats.hp` (al crearse = floor(maxPS/4), que puede ser 0 con maxPS < 4) |
| `protectKind` | `protectKind` | no (def. `""`) | `""`, `protect`, `banefulbunker`, `kingsshield`, `spikyshield`, `obstruct`, `burningbulwark`, `silktrap` o `endure` |
| `stallTurns` | `stallTurns` | no (def. 0) | 0..1000000 |
| `stallCounter` | `stallCounter` | no (def. 0) | 0..1000000; si `stallTurns == 0` debe ser 0; si `stallTurns > 0` debe ser 3, 9, 27, 81, 243 o 729 |
| `lastMoveId` | `lastMoveId` | no (def. `""`) | `""` o existe en `data.moves` |
| `activeTurns` | `activeTurns` | no (def. 0) | 0..100000000 |
| `leechSeed` | `leechSeed` | no (def. false) | bool (placeholder M1l-b; se conserva igual) |
| `partialTrapTurns` | `partialTrapTurns` | no (def. 0) | 0..1000000 |
| `partialTrapMove` | `partialTrapMove` | no (def. `""`) | `""` o existe en `data.moves` |
| `partialTrapDivisor` | `partialTrapDivisor` | no (def. 8) | 6 u 8 |
| `partialTrapSourceSide` | `partialTrapSourceSide` | no (def. −1) | −1..1 |
| `partialTrapSourceTeam` | `partialTrapSourceTeam` | no (def. −1) | −1..5 |

Notas de inventario:
- `boosts[StatHp]` y `mirrorHerbBoosts[StatHp]` (índice 0) son estado muerto en el motor actual: se inicializan
  a 0 y ningún camino los escribe (todos los bucles empiezan en `StatAtk`). Se serializan las 7 etapas
  `atk..evasion` como en el ejemplo de la spec; al restaurar el índice 0 queda a 0.
- `events` no se serializa (es la salida del último `Step()`, se limpia en el siguiente).
- `pendingMove`, `turnMoveResult` y `actionSelfSwitch` se guardan aunque entre `Step()`s suelen ser
  `false/0/false` (o `actionSelfSwitch=true` mientras hay pivote pendiente); así el snapshot es exhaustivo.
  `turnMoveResult=3` (NOT_FAIL de M1l-a) solo aparece dentro de `Step()`, pero el validador lo acepta (0..3)
  por si se restaura una instantánea construida a mano; `4+` se rechaza.
- **M1l-a (integrado desde `main` `150e638`):** los 12 campos nuevos (`sub`, `protectKind`, `stallTurns`,
  `stallCounter`, `lastMoveId`, `activeTurns` y los placeholders de M1l-b `leechSeed`/`partialTrap*`) se emiten
  siempre y se leen como opcionales con los valores por defecto de `BattlePokemon` (compatibilidad con
  instantáneas v1 anteriores a M1l-a). No hay campos nuevos en `Battle`/`SideConds` (M1l-a solo añade el getter
  `SubstituteHp(side)`); `EventType::Volatile`/`Activate` no son estado de batalla y no se serializan.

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
   `turnMoveResult` 2 enteros en {0,1,2,3} (3 = NOT_FAIL de M1l-a). Campos M1l-a de cada Pokémon según §3.2
   (rango de `sub`, `protectKind` conocido, coherencia `stallTurns`/`stallCounter`, ids de `lastMoveId`/
   `partialTrapMove` si no están vacíos, `partialTrapDivisor` 6 u 8, lados/equipos de origen en rango).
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
  `mirrorHerbReady`, `metronome*`, PP gastados, PS parciales en el vivo y debilitado con `hp=0`; y los campos
  M1l-a: `sub=17`/`protectKind="kingsshield"`/`stallTurns=2`/`stallCounter=9`/`lastMoveId`/`activeTurns=5`/
  `leechSeed=true`/`partialTrap*` rellenos (`bind`, divisor 6, origen 1/0) en el vivo, y `sub=0`/
  `protectKind="endure"`/`stallTurns=1`/`stallCounter=3`/`partialTrap*` (`wrap`, divisor 8) en el debilitado).
  Restaurar compara campo a campo con `SameBattlePokemon` y los getters (`TurnCount`, `Winner`, `ActiveIndex`,
  `SubstituteHp`, `CurrentWeather/WeatherTurnsLeft`, `CurrentTerrain/TerrainTurnsLeft`, `SideLayers`,
  `SideConditionTurnsLeft`), el orden de trampas en el JSON, claves M1l-a (`sub`, `protectKind`,
  `partialTrapMove`), `Serialize()` byte a byte y que `Step()` no hace nada con la batalla terminada.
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
- `save_roundtrip_m1l_substitute_and_protect` (añadido al integrar M1l-a): flujo real de `probe.cjs`
  (`m1l_sub_cost`/`m1l_sub_psychic`/`m1l_protect_stall_rng`): Snorlax crea sustituto (235→177, sub 58),
  Psychic de Mew lo deja en 10 y Protect pone stall (contador 3, duración 1 tras residual); snapshot con
  `subHp=10`, `lastMoveId`, `activeTurns=3`, `stall*`; restaurar en `ScriptedRng({})` y continuar con un
  Protect consecutivo (`Random(3)` raw 0 → contador 9) en original y restaurado: mismos eventos, campos,
  `Serialize` y RNG (`Empty()`).
- `save_restore_rejects_invalid`: más de 150 mutaciones corruptas con `RestoreThrows` (subcadena esperada en
  el mensaje) y comprobación de que el RNG externo queda intacto tras cada fallo: JSON inválido/raíz no
  objeto, `format`, `version` (2, 0, 1.5, cadena, ausente), `engine` (`showdown` ausente/distinto/no string,
  `dataHash` ajeno/no string, `allowDataMismatch`), `turn`, `winner` y coherencia, clima/terreno (alias no
  canónicos, rangos, coherencia), lados (longitud, capas, `order` desconocido/duplicado/sin capas, pantallas),
  equipos (tamaño 0/7, campos de Pokémon: especie/nivel/naturaleza/movimientos/IV/EV/stats/PS/fainted/PP/
  estado/contador/etapas/confusión/flinch/`timesAttacked`/habilidad/objeto/`choiceLockSlot`/flags/felicidad),
  campos M1g2/M1h3/M1h4 inválidos, campos M1l-a inválidos (`sub` −2/>stats.hp/1.5/cadena, `protectKind`
  desconocido/no cadena, `stallTurns`/`stallCounter` negativos o incoherentes/contador 5, `lastMoveId` y
  `partialTrapMove` desconocidos/no cadena, `activeTurns`, `leechSeed`, `partialTrapTurns`,
  `partialTrapDivisor` 5/7/1.5, `partialTrapSourceSide`/`Team` fuera de rango), `active`, `chosen`,
  `pendingMove`, `turnMoveResult` (4 y 0.5 rechazados; 3 NOT_FAIL aceptado y round-trip), `pivot`,
  `actionSelfSwitch`, `rng` (`kind`, `state` inválido/cero/hex/no string, `scripted` values/overdraws),
  tipo de RNG cruzado (`prng`↔`scripted`) y RNG opaco; además campos desconocidos ignorados y campos
  opcionales ausentes (compatibilidad v1, incluidos los 12 de M1l-a) con sus valores por defecto.

Resultado tras integrar `main` `be5ea74` (M1l-a + M1k + revisión L1 + fixes de objetos + M1l-b + revisión
M1l-a): **157 tests, 10.160 comprobaciones, 0 fallos** (`build.ps1`; 144 de `main` + 13 de serialización).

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

### 6.1 Verificación ejecutada (tras integrar `main` `be5ea74` = M1l-a + M1k + L1 + fixes + M1l-b + revisión M1l-a)

- `build.ps1`: **157 tests, 10.160 comprobaciones, 0 fallos** (144 de `main` + 13 de serialización; único aviso
  C4505 de `CountEventsM1k`, heredado de `main`).
- `build_runner.ps1`: OK.
- `node game\tools\build_data\check_data.mjs`: OK.
- `SD_CACHE=... node game\tools\parity\probe.cjs`: exit 0, **786 escenarios** (50 `m1k_*`, 29 `m1l_*`, 62 `m1lb_*`).
- `node game\tools\parity\random_battles.cjs` (con `SD_CACHE`, tras el merge de `be5ea74`):
  - P0 `--cases 10 --seed 20261222 --roundtrip`: **10/10 pass**, 42 pasos, 216 tiradas, **94** comprobaciones
    roundtrip OK.
  - P3 `--case 20261222 --roundtrip`: 1/1 pass, 30 pasos, 90 tiradas, **61** comprobaciones roundtrip OK.
  - (En la integración anterior con `3cf4c5a`: P0/P1/P3 `--case 20261222 --roundtrip` 1/1 pass con 5/13/61
    comprobaciones y P3 `--cases 8 --roundtrip` 8/8 pass con 452 comprobaciones.)

---

## 7. Mantenimiento y decisiones

- **Inventario centralizado:** para añadir un campo nuevo a `BattlePokemon`, añadirlo en `CollectPokemonState`
  y en `ApplyPokemonState` (y en `SameBattlePokemon` del test si se quiere cubrir campo a campo). Para `Battle`,
  en `CollectBattleState` y `ApplyBattleState` (más `SideConds`). Un campo nuevo debe leerse como **opcional
  con valor por defecto** en `Apply*` para no romper instantáneas v1 anteriores; cambiar el formato/semántica
  de un campo existente o añadir uno obligatorio exige subir `kSaveVersion` y añadir migrador.
- **M1l-a integrado (merge de `main` `150e638`):** los 12 campos nuevos de `BattlePokemon` ya están en el
  inventario como opcionales; cuando M1l-b empiece a escribir `leechSeed`/`partialTrap*`/`lastMoveId`/
  `activeTurns` no hará falta tocar la serialización (solo revisar si añade campos nuevos). `ClearSwitchVolatiles`
  los limpia al salir/entrar y `ClearSwitchVolatiles` de `InitBattlePokemon` los inicializa a sus defaults.
- **Campos de otras ramas en vuelo:** M1g3 (habilidades L2), M1m (dobles) y cualquier slice futura deberán
  añadir sus campos nuevos como opcionales en `Apply*`/emisión en `Collect*` (M1k y M1l-b ya están cubiertos en §8).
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

---

## 8. Integración de `main` (M1l-a, M1k, revisión L1, fixes de objetos y M1l-b)

Tras el primer merge (`150e638`, M1l-a) la rama ha integrado `main` en dos merges más (`941d8f6` = M1k +
revisión L1 + docs; `3cf4c5a` = M1l-b + fix de objetos `b9b5e38`). Inventario ampliado (todo opcional al leer,
con default que reproduce un Pokémon normal sin gimmick/volátil; se emite siempre):

- **Revisión M1l-a (`be5ea74`):** `lastTurnMoveSucceeded` (bool, default false; éxito real del movimiento
  anterior para el objeto Metronome; `DamageContext.hitSubstitute` es transitorio del cálculo de daño y no se
  serializa). Se emite siempre, se lee opcional y tiene caso corrupto no-bool; `preserves_all_fields` cubre
  true (activo) y false (debilitado). `lastMoveId` (incluido el registro en `[notarget]`) es una cadena más del
  inventario y se conserva tal cual.
- **`BattlePokemon` M1l-b (11 campos):** `cursed` (false), `tauntTurns` (0, 0..4), `encoreMoveId` (`""` o
  movimiento existente; coherencia: requerido si `encoreTurns>0` y debe estar vacío si `encoreTurns==0`),
  `encoreTurns` (0, 0..4), `disableMoveId` (igual con `disableTurns`), `disableTurns` (0, 0..5), `torment`,
  `imprison`, `destinyBond` (false), `perishTurns` (0, 0..4), `yawnTurns` (0, 0..2).
- **`BattlePokemon` M1k (19 campos):** `baseSpeciesId` (default `speciesId`; si no, especie existente),
  `megaFormId` (`""` o especie existente), `teraType` (default primer tipo de `baseSpeciesId`; si está, tipo Tera
  válido de los 19), `teraTypeActive` (`""` o tipo Tera válido; coherencia con `terastallized`: true ⇔ no vacío),
  `terastallized`, `megad`, `primal`, `gigantamaxFactor`, `dynamaxed` (false), `dynamaxTurns` (0, 0..3; 0 si no
  `dynamaxed`), `dynamaxLevel` (10, 0..10), `baseMaxHp` (default `stats.hp`; 1..`stats.hp`; si no `dynamaxed`
  debe coincidir con `stats.hp`), `stellarBoosted` (array de 19 bools, default false), `gmaxChiStrikeLayers`
  (0, 0..3), `followMe`, `tailwind`, `lastMoveBaseId` (`""` o movimiento existente), `lastMoveWasZ`,
  `lastMoveWasMax` (false).
- **`Battle`/`SideConds`/`Choice` M1k:** `chosen[i]` añade `mega/zmove/tera/dynamax` (false) y `teraType`
  (`""` o tipo Tera válido); `pendingGimmick[2]` (`{mega,zmove,tera,dynamax,teraType}`, default sin gimmick);
  `megaUsed`/`dynamaxUsed`/`teraUsed`/`zMoveUsed` (arrays de 2 bools, false); `extremeWeatherSource` (−1; 0/1
  si el clima es extremo, −1 si no); `weather` admite `desolateland`/`primordialsea`/`deltastream` (persistentes:
  `weatherTurns == 0`); `pivot.remaining[i]` pasa a objeto `{side,index,activeMove}` con el `ActiveMove` completo
  (se serializa también su `MoveData` completo — 66 campos, incluidos `failEncore` de M1l-b, `secondary` y
  `secondaries[]` — porque puede ser una copia modificada Z/Max/Tera/Sheer Force); se sigue aceptando el formato
  v1 anterior `[side,slot]` reconstruyendo un `ActiveMove` normal desde `CcData`. `sides[i]` añade
  `gmaxwildfire`/`gmaxvinelash`/`gmaxcannonade`/`gmaxvolcalith` (0, 0..4), `gmaxsteelsurge` (false; admitido en
  `order` con capas 1), `healreplacement` (false) y `tailwindTurns` (0, 0..4). `protectKind` admite `maxguard`.
- **`events` M1l-b/M1k:** `Volatile`, `Activate`, `FormeChange`, `Mega`, `UltraBurst`, `Primal`, `Terastallize`,
  `ZPower`, `DynamaxStart/End`, `ZBroken`, `ClearNegativeBoost`, `HealReplacement`, `ClearAllBoosts`, `MaxMove`
  son salida del último `Step()` y no se serializan.
- **Tests:** `save_roundtrip_preserves_all_fields` cubre los 78 campos (incluidos los 19 M1k: Tera activo,
  Dynamax con PS efectivos 284/base 154, `stellarBoosted`, `gmaxChiStrikeLayers`, `followMe`, `tailwind`,
  `lastMoveBase*` y los 11 M1l-b); nuevo `save_roundtrip_m1k_gimmicks` con flujos reales (Mega Garchomp, Z
  Shattered Psyche, Tera Fuego de Charizard, G-Max Wildfire + Dynamax + Max Guard, Groudon-Primal con Desolate
  Land + Tailwind) y continuación tras restaurar; `save_restore_rejects_invalid` añade corrupción M1k/M1l-b
  (incluido `activeMove` inválido, `pivot` formato viejo, climas extremos, `pendingGimmick`, cupos, `sides`
  G-Max) y comprueba los defaults al omitir todos los campos opcionales. `save_roundtrip_m1l_substitute_and_protect`
  ajusta `activeTurns` al criterio de M1l-b (iniciales = 1 + turnos).
