#pragma once

// Motor de combate CellZeroCore (M1a-M1g2): estadisticas Gen 9, tipos, dano, turnos
// individuales con equipos, cambios, reemplazos, empates de velocidad, criticos con ratio,
// estados (brn/par/psn/tox/slp/frz), confusion/flinch, multi-golpe, secondaries[],
// potencia variable, etapas de precision/evasion, callbacks de estado de turno, efectos basicos,
// habilidades de M1g, objetos de M1h, clima (sol/lluvia/arena/nieve/granizo),
// habilidades y objetos de clima, trampas de entrada (Stealth Rock, Spikes, Toxic Spikes,
// Sticky Web) con Defog y Rapid Spin, terreno (electrico, herboso, psiquico, niebla) con
// movimientos, habilidades Surge y semillas, pantallas (Reflect, Light Screen, Aurora Veil),
// Chilly Reception con pivote a mitad de turno, lote L1 de 47 habilidades (M1g2) y M1l-e (phazing con
// forceSwitch: Roar/Whirlwind/Dragon Tail/Circle Throw; pivotes selfSwitch: U-turn/Volt Switch/Flip Turn/
// Parting Shot/Teleport/Chilly Reception/Baton Pass/Revival Blessing, Shed Tail diferido; Sucker Punch/
// Upper Hand/Thunderclap; Focus Punch; Fake Out/First Impression; Mat Block).
// Sin Mega/Tera/Z/Dinamax/dobles (M1k+).

#include "CcData.h"

#include <array>
#include <cstdint>
#include <deque>
#include <string>
#include <utility>
#include <vector>

namespace cc {

enum class Status : uint8_t { None = 0, Burn, Paralysis, Poison, BadlyPoisoned, Sleep, Freeze };

const char* StatusCode(Status s);               // "brn","par","psn","tox","slp","frz" o "" si None
Status StatusFromCode(const std::string& code); // desconocido -> None

// Clima de campo (singles). Codigos del motor: "", "sun", "rain", "sand", "snow", "hail".
enum class Weather : uint8_t { None = 0, Sun, Rain, Sand, Snow, Hail };
const char* WeatherCode(Weather w);
Weather WeatherFromCode(const std::string& code); // acepta codigos y nombres Showdown ("SunnyDay","RainDance","Sandstorm","snowscape","hail")

// Terreno de campo (singles). Codigos del motor: "", "electric", "grassy", "psychic", "misty".
enum class Terrain : uint8_t { None = 0, Electric, Grassy, Psychic, Misty };
const char* TerrainCode(Terrain t);
Terrain TerrainFromCode(const std::string& code); // acepta codigos ("electric"...) e ids Showdown ("electricterrain"...)

// Modificadores de campo para CalcDamage: terreno activo y pantallas del lado del defensor.
struct FieldMods {
    Terrain terrain = Terrain::None;
    bool reflect = false;     // Reflect activo en el lado del defensor
    bool lightScreen = false; // Light Screen activo en el lado del defensor
    bool auroraVeil = false;  // Aurora Veil activa en el lado del defensor
};

// Indices de stat (mismo orden que stats[]/iv[]/ev[]). Las etapas (boosts[]) incluyen
// tambien precision (StatAccuracy) y evasion (StatEvasion): BoostCount entradas.
enum StatIndex { StatHp = 0, StatAtk = 1, StatDef = 2, StatSpa = 3, StatSpd = 4, StatSpe = 5, StatCount = 6, StatAccuracy = 6, StatEvasion = 7, BoostCount = 8 };
const char* StatName(int statIdx);              // "hp","atk","def","spa","spd","spe","accuracy","evasion"
int StatIndexFromName(const std::string& name); // -1 si no existe

struct BattlePokemon {
    std::string speciesId;
    int level = 50;
    std::string natureId; // "" = neutra
    std::array<std::string, 4> moveIds;
    std::array<int, 6> iv{31, 31, 31, 31, 31, 31};
    std::array<int, 6> ev{0, 0, 0, 0, 0, 0};

    // Estado: lo inicializa Battle::Start (stats/hp/pp/boosts/estado). Tras Start, Battle::Mutable(side)
    // permite fijar estado/PS del activo para cargar una partida o preparar casos de prueba.
    int stats[StatCount] = {0, 0, 0, 0, 0, 0};
    int hp = 0;
    int pp[4] = {0, 0, 0, 0};
    Status status = Status::None;
    int statusCounter = 0; // contador de toxico o turnos de sueno
    int boosts[BoostCount] = {0, 0, 0, 0, 0, 0, 0, 0};
    bool fainted = false;
    bool confused = false; // volatil confusion
    int confusionTime = 0;
    bool flinch = false;   // volatil flinch (se limpia al final del turno y al cambiar)
    int timesAttacked = 0; // veces que le han acertado ataques (Rage Fist: 50 + 50 x veces, tope 350); no se reinicia al cambiar (como Showdown 0.11.11)
    std::string abilityId; // id de habilidad en minusculas ("hugepower", "levitate"...); vacio = sin habilidad
    std::string itemId;    // id de objeto en minusculas ("leftovers", "lifeorb"...); vacio = sin objeto (se vacia al consumirse)
    int choiceLockSlot = -1; // ranura bloqueada por objeto Choice (-1 = ninguna); se limpia al cambiar
    // Estado de turno (como Showdown):
    bool newlySwitched = false;    // ha entrado al campo este turno (Bolt Beak, Fishious Rend, Payback)
    bool hurtThisTurn = false;     // ha recibido dano este turno (Assurance)
    bool hitByFoeThisTurn = false; // el rival le hizo dano este turno (Avalanche, Revenge)
    bool lastTurnMoveFailed = false; // su movimiento del turno anterior fallo (Stomping Tantrum, Temper Flare)
    int happiness = 255;           // 0..255 (Return, Frustration, PikaPapow, VeeveeVolley); no se toca al iniciar batalla
    // Habilidades L1 (M1g2): flags de una vez por batalla por Pokemon; NO se limpian al cambiar.
    bool swordBoostUsed = false;  // Intrepid Sword
    bool shieldBoostUsed = false; // Dauntless Shield
    bool syrupUsed = false;       // Supersweet Syrup
    // Estado de objetos (M1h3/M1h4):
    bool focusEnergy = false;      // volatil focusenergy (Lansat Berry / Focus Energy); se pierde al cambiar
    bool gemActive = false;        // volatil gem (gema consumida): potencia el movimiento actual; se limpia al final del turno
    bool micleBerry = false;       // volatil micleberry (Micle Berry); se pierde al usarse o al cambiar
    int micleBerryTurns = 0;       // duracion restante del volatil micleberry (duration 2 en Showdown)
    int mirrorHerbBoosts[BoostCount] = {0, 0, 0, 0, 0, 0, 0, 0};
    bool mirrorHerbReady = false;
    std::string metronomeLastMove; // objeto Metronome: ultimo movimiento usado
    int metronomeCount = 0;        // usos consecutivos con exito (tabla 4096..8192)
    // Estado M1l-e: acciones de movimiento desde que entro al campo (Fake Out/First Impression/Mat Block),
    // volatil focuspunch (priorityCharge + perdida de foco), prepare de Chilly Reception y phazing pendiente.
    int activeMoveActions = 0;
    bool focusPunch = false;     // volatil focuspunch (dura el turno; se limpia en FinishTurn/SwitchIn)
    bool focusPunchLost = false; // ha recibido dano de un movimiento rival mientras preparaba Focus Punch
    bool chillyPrepare = false;  // priorityCharge de Chilly Reception este turno (emite -prepare antes de BeforeMove)
    bool forceSwitchFlag = false; // marcado por phazing; se resuelve con dragIn al final de la accion
};

// RNG con la misma semantica que el PRNG de Showdown: random(from) -> [0,from);
// random(from,to) -> [from,to); randomChance(num,den) = random(den) < num.
class IBattleRng {
public:
    virtual ~IBattleRng() = default;
    virtual int Random(int from, int to = -1) = 0;
    virtual bool RandomChance(int num, int den) { return Random(den) < num; }
};

// xorshift64* con semilla (determinista; no pretende ser el PRNG de Showdown).
class Prng : public IBattleRng {
public:
    explicit Prng(uint64_t seed = 0x9E3779B97F4A7C15ull);
    int Random(int from, int to = -1) override;

private:
    uint64_t state;
    uint32_t Next();
};

// RNG guionizado para tests y paridad: cada Random consume el siguiente valor de la cola.
class ScriptedRng : public IBattleRng {
public:
    explicit ScriptedRng(std::vector<int> values);
    int Random(int from, int to = -1) override;
    bool Empty() const { return queue.empty() && overdraws == 0; }
    size_t Remaining() const { return queue.size(); }
    int Overdraws() const { return overdraws; }

private:
    std::deque<int> queue;
    int overdraws = 0; // llamadas cuando la cola ya estaba vacia (se devuelve 0, pero Empty() pasa a false)
};

// --- Calculos ---
int CalcBattleStat(const CcData& data, const SpeciesData& sp, int statIdx, int level, int iv, int ev,
                   const std::string& natureId);
void InitBattlePokemon(const CcData& data, BattlePokemon& p);
double TypeEffectiveness(const CcData& data, const std::string& moveType, const std::vector<std::string>& defTypes);
// stat efectivo: etapas primero y luego paralisis x0.5 en velocidad (como Showdown)
int BoostedStat(const CcData& data, const BattlePokemon& p, int statIdx);
// Velocidad efectiva: etapas; modificadores de velocidad (Choice Scarf y habilidades de clima x2)
// encadenados como chainModify y aplicados con modify; despues la paralisis x50/100 truncando.
int EffectiveSpeed(const CcData& data, const BattlePokemon& p, Weather weather = Weather::None);
// Modificador de Showdown: (value * mod4096 + 2047) / 4096 (mitad hacia abajo)
int ModifyDamage(int value, int mod4096);
// Dano de un golpe con critico y tirada (0..15) fijados; 0 si inmunidad de tipo.
// basePower >= 0 sustituye a move.basePower (movimientos de potencia variable).
// weather aplica los modificadores de clima (dano de Fuego/Agua, SpD de Roca en arena, Def de Hielo en nieve,
// Solar Power, Sand Force). field aplica terreno (x1.3 / x0.5 en potencia; x1.5 de Expanding Force/Misty
// Explosion/Psyblade) y pantallas del defensor (x0.5 fisico/especial; el critico las ignora; AV no apila).
int CalcDamage(const CcData& data, const BattlePokemon& attacker, const BattlePokemon& defender,
               const MoveData& move, bool crit, int roll, int basePower = -1, Weather weather = Weather::None,
               FieldMods field = {});

enum class EventType {
    MoveUsed, Miss, Crit, Effectiveness, Damage, StatusApplied, StatusCured, Boost, BoostFailed,
    StatusDamage, Faint, Winner, TurnEnd, Failed, Switched, Heal, Drain, Recoil,
    Weather,       // clima puesto/cambiado (text = codigo del clima, value = turnos) o terminado (text = "none")
    Terrain,       // terreno puesto/cambiado (text = "electric"/"grassy"/"psychic"/"misty", value = turnos) o terminado ("none")
    SideCondition, // trampa puesta/actualizada (value = capas), pantalla puesta (value = turnos) o eliminada (value = 0)
    Prepare,       // preparacion de priorityCharge: Focus Punch (-singleturn) / Chilly Reception (-prepare [premajor]) (text = id)
};

struct Event {
    EventType type = EventType::Failed;
    int side = -1;      // bando afectado (0/1)
    int otherSide = -1;
    std::string moveId;
    int value = 0;      // daño, etapa, indice de equipo en Switched...
    double mult = 1.0;
    Status status = Status::None;
    std::string stat;
    std::string text;   // motivo de Failed, speciesId en Switched...
};

// Combate individual con dos equipos (hasta 6 en el juego; aqui cualquier tamano >= 1).
// Flujo: Start() -> [ChooseMove/ChooseSwitch -> Step()]...
// - Turno normal: ambos eligen movimiento o cambio voluntario; Step() resuelve cambios (antes que
//   los movimientos), luego movimientos por prioridad/velocidad (empate: Random(2), 1 -> bando 1)
//   y por ultimo residuos.
// - Si el activo de un bando se debilito y le queda banca: NeedsReplacement(side) = true. El
//   siguiente Step() SOLO requiere ChooseSwitch de los bandos que deban reemplazar (el otro bando
//   no elige); aplica el cambio, emite Switched y NO cuenta como turno ni gasta tiradas.
// - Pivote a mitad de turno (selfSwitch: Chilly Reception, U-turn, Volt Switch, Flip Turn, Parting Shot, Teleport,
//   Baton Pass, Revival Blessing): el movimiento autoconmuta al usuario, el turno se pausa con
//   NeedsPivotSwitch(side) = true y solo ese bando elige un cambio valido (ChooseSwitch + BothChosen + Step).
//   Ese Step introduce al nuevo activo (trampas, habilidad, semilla, Update) o revive al debilitado elegido
//   (Revival Blessing: NeedsRevivalChoice(side), ChooseSwitch con el indice de un debilitado de la banca),
//   resuelve los movimientos rivales pendientes y cierra el turno (residual incluido). No gasta tiradas de mas.
// - Phazing (forceSwitch: Roar, Whirlwind, Dragon Tail, Circle Throw): al final de la accion se arrastra
//   aleatoriamente (Random(n) entre los vivos de la banca) al activo marcado, que pierde su accion pendiente.
// - Ganador cuando todos los miembros de un equipo estan debilitados.
class Battle {
public:
    Battle(const CcData& data, std::vector<BattlePokemon> team1, std::vector<BattlePokemon> team2, IBattleRng& rng);
    // Atajo 1v1 (equipos de un solo Pokemon).
    Battle(const CcData& data, BattlePokemon p1, BattlePokemon p2, IBattleRng& rng);

    void Start();
    void ChooseMove(int side, int moveIndex);
    void ChooseSwitch(int side, int teamIndex);
    bool HasChosen(int side) const;
    bool BothChosen() const;
    void Step();

    // Consulta
    const BattlePokemon& Get(int side) const { return team[side][active[side]]; }
    // Acceso mutable al activo (tras Start) para cargar estado guardado o preparar pruebas.
    BattlePokemon& Mutable(int side) { return team[side][active[side]]; }
    int TeamSize(int side) const { return static_cast<int>(team[side].size()); }
    const BattlePokemon& TeamMember(int side, int idx) const { return team[side][idx]; }
    int ActiveIndex(int side) const { return active[side]; }
    bool NeedsReplacement(int side) const;
    int TurnCount() const { return turnCount; }
    int Winner() const { return winner; } // -1 sin ganador
    Weather CurrentWeather() const { return weather; }
    int WeatherTurnsLeft() const { return weatherTurns; } // turnos que le quedan al clima (0 si no hay)
    Terrain CurrentTerrain() const { return terrain; }
    int TerrainTurnsLeft() const { return terrainTurns; } // turnos que le quedan al terreno (0 si no hay)
    // Trampa de entrada o pantalla en el lado `side` (0/1) por id:
    // - trampas ("stealthrock","spikes","toxicspikes","stickyweb"): 0 ausente; capas (1..3 Spikes, 1..2 TSpikes, 1 resto).
    // - pantallas ("reflect","lightscreen","auroraveil"): 1 activa, 0 ausente.
    int SideLayers(int side, const std::string& id) const;
    // Turnos restantes de una pantalla (0 si no esta activa).
    int SideConditionTurnsLeft(int side, const std::string& id) const;
    // Pivote a mitad de turno: true si el bando `side` debe elegir cambio (Chilly Reception, U-turn, Parting Shot...)
    // y aun no se ha reanudado.
    bool NeedsPivotSwitch(int side) const { return pivotPending && pivotSide == side; }
    // Pivote de Revival Blessing: el bando debe elegir un Pokemon DEBILITADO de la banca para revivirlo.
    bool NeedsRevivalChoice(int side) const { return pivotPending && pivotKind == "revival" && pivotSide == side; }
    const std::vector<Event>& Events() const { return events; }
    const Event* FindEvent(EventType type) const;

private:
    enum class ChoiceKind : uint8_t { None = 0, Move, Switch };
    struct Choice {
        ChoiceKind kind = ChoiceKind::None;
        int index = -1;
    };

    void Emit(Event e) { events.push_back(std::move(e)); }
    bool AnyAlive(int side) const;
    bool IsValidMoveChoice(int side, int moveIndex) const;
    bool IsValidSwitchChoice(int side, int teamIndex) const;
    bool IsValidChoice(int side, const Choice& c) const;
    void SwitchIn(int side, int teamIndex, bool runEntryAbility = true, bool runHazards = true, bool runUpdate = true,
                  const std::string& fromMove = "", const std::string& copyKind = "");
    void ResolveAction(int side, int moveIndex);
    void ResolveForceSwitches(); // dragIn de los activos con forceSwitchFlag (phazing) al final de una accion
    void DragIn(int side);       // arrastra un Pokemon vivo aleatorio de la banca (Random(n)) y lo cambia
    bool ApplyStatus(int targetSide, Status st, bool quiet = false);
    bool ApplyBoosts(int targetSide, const std::map<std::string, int>& boosts, const std::string& moveId, int sourceSide);
    bool ApplyVolatileConfusion(int targetSide);
    void ApplyEndOfTurn();
    void ApplyIntimidate(int side);
    void ApplyEntryAbility(int side);  // clima/terreno de habilidad al entrar + Intimidate + entrada L1
    void ApplyEntryHazards(int side);  // trampas del lado al entrar el activo
    void RunUpdateCures();             // onUpdate/onAnySwitchIn L1: cura brn/psn/tox al activo (Water Bubble, Thermal Exchange, Pastel Veil)
    bool SetWeather(Weather w, int duration, int sourceSide, const std::string& moveId = "");
    void WeatherAbilityTick(int side); // onWeather de habilidades (Dry Skin, Rain Dish, Ice Body, Solar Power)
    int IndirectDamage(int side, int amount, const std::string& source);
    int HealMon(int side, int amount, const std::string& source);
    bool ApplySideCondition(int targetSide, const std::string& cond, int userSide, const std::string& moveId);
    bool RemoveSideCondition(int side, const std::string& cond, const std::string& moveId);
    bool RemoveAllHazards(int side, const std::string& moveId); // orden Spikes, TSpikes, Stealth Rock, Sticky Web
    bool RemoveScreens(int side, const std::string& moveId);    // Reflect, Light Screen, Aurora Veil (orden Showdown)
    bool SetTerrain(Terrain t, int duration, int sourceSide, const std::string& moveId = "");
    bool ClearTerrain(const std::string& moveId = "");
    void ApplyTerrainSeeds();      // onTerrainChange: semillas de los activos que coincidan con el terreno (por velocidad)
    void ApplyEntrySeed(int side); // onStart (prioridad -1) al entrar
    void TryUseSeed(int side);     // consume la semilla del activo si el terreno coincide y sube Def/SpD +1
    bool AnyAliveBench(int side) const;
    void FinishTurn(); // residual + limpieza + TurnEnd (se reutiliza al reanudar un pivote)
    void RunUpdate();  // eachEvent("Update") de Showdown: handlers de objeto de ambos activos en orden de velocidad
    void ApplySwitchInItems(); // onAnySwitchIn: White Herb (prioridad -2) y Mirror Herb (-3)
    void ApplyAfterMoveItems(); // onAnyAfterMove: White Herb y Mirror Herb
    bool ApplyWhiteHerb(int side);
    bool ApplyMirrorHerb(int side);
    bool ConsumeUseItem(int side, const std::string& itemId, const std::map<std::string, int>& boosts);
    void CheckWinner();
    bool IsGrounded(const BattlePokemon& p) const; // sin Volador ni Levitate

    struct SideConds {
        int stealthrock = 0;
        int spikes = 0;
        int toxicspikes = 0;
        int stickyweb = 0;
        int reflectTurns = 0;
        int lightScreenTurns = 0;
        int auroraVeilTurns = 0;
        bool matBlock = false; // sideCondition matblock (dura el turno en que se usa)
        std::vector<std::string> order; // orden de creacion (Showdown aplica las trampas al entrar en este orden)
    };

    const CcData& data;
    std::vector<BattlePokemon> team[2];
    int active[2] = {0, 0};
    Choice chosen[2];
    IBattleRng& rng;
    int turnCount = 0;
    int winner = -1;
    Weather weather = Weather::None;
    int weatherTurns = 0;
    Terrain terrain = Terrain::None;
    int terrainTurns = 0;
    SideConds sides[2];
    // Estado de turno compartido:
    bool pendingMove[2] = {false, false}; // al bando aun le queda su movimiento por resolver este turno (queue.willMove)
    int pendingMoveIdx[2] = {-1, -1};     // indice de movimiento elegido de esa accion pendiente (Sucker Punch/Upper Hand)
    int turnMoveResult[2] = {0, 0};       // 0 = sin definir, 1 = exito, 2 = fallo (moveThisTurnResult)
    bool actionSelfSwitch = false;        // el ultimo ResolveAction pidio autoconmutacion (selfSwitch)
    std::string actionSelfSwitchKind;     // "true", "copyvolatile" (Baton Pass), "revival" (Revival Blessing)
    std::string actionSelfSwitchMoveId;   // movimiento causa para Switched.moveId ([from])
    bool pivotPending = false;            // turno pausado esperando ChooseSwitch del bando que pivota
    int pivotSide = -1;
    std::string pivotKind;                // modo del pivote pendiente ("true", "copyvolatile", "revival")
    std::string pivotMoveId;              // movimiento causa del pivote pendiente
    std::vector<std::pair<int, int>> pivotRemaining; // (bando, ranura) de movimientos pendientes tras el pivote
    bool queueWillAct = true;             // hay acciones de movimiento/cambio restantes tras la accion actual (Mat Block)
    std::vector<Event> events;
};

} // namespace cc
