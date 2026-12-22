#pragma once

// Motor de combate CellZeroCore (M1a-M1m): estadisticas Gen 9, tipos, dano, turnos
// individuales/dobles/triples con equipos, cambios, reemplazos, empates de velocidad, criticos,
// estados, confusion/flinch, multi-golpe, secondaries[], potencia variable, precision/evasion,
// callbacks de estado de turno, efectos basicos, habilidades M1g/M1g2, objetos M1h, clima,
// trampas, terreno, pantallas, Chilly Reception, y desde M1m formatos de 2/3 activos por bando
// (objetivos, adyacencia, redireccion, spread x0.75, habilidades/objetos/movimientos de dobles).
// Sin Mega/Tera/Z/Dinamax (M1k+).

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

// Clima de campo. Codigos del motor: "", "sun", "rain", "sand", "snow", "hail".
enum class Weather : uint8_t { None = 0, Sun, Rain, Sand, Snow, Hail };
const char* WeatherCode(Weather w);
Weather WeatherFromCode(const std::string& code); // acepta codigos y nombres Showdown ("SunnyDay","RainDance","Sandstorm","snowscape","hail")

// Terreno de campo. Codigos del motor: "", "electric", "grassy", "psychic", "misty".
enum class Terrain : uint8_t { None = 0, Electric, Grassy, Psychic, Misty };
const char* TerrainCode(Terrain t);
Terrain TerrainFromCode(const std::string& code); // acepta codigos ("electric"...) e ids Showdown ("electricterrain"...)

// Formato de combate: numero de activos por bando (1/2/3).
enum class Format : uint8_t { Singles = 1, Doubles = 2, Triples = 3 };
using BattleFormat = Format;
constexpr int kMaxActive = 3;

// Referencia a una ranura activa: bando 0/1 y ranura 0..2 (a/b/c).
struct SlotRef {
    int side = -1;
    int slot = -1;
    bool Valid() const { return side >= 0 && side <= 1 && slot >= 0 && slot < kMaxActive; }
    bool operator==(const SlotRef& o) const { return side == o.side && slot == o.slot; }
    bool operator!=(const SlotRef& o) const { return !(*this == o); }
};

// Modificadores de campo para CalcDamage: terreno activo y pantallas del lado del defensor.
struct FieldMods {
    Terrain terrain = Terrain::None;
    bool reflect = false;     // Reflect activo en el lado del defensor
    bool lightScreen = false; // Light Screen activo en el lado del defensor
    bool auroraVeil = false;  // Aurora Veil activa en el lado del defensor
};

// Contexto multi-ranura para CalcDamageImpl (M1m): spread x0.75, Helping Hand, habilidades de aliado.
struct CalcContext {
    bool spreadHit = false;
    int helpingHandStacks = 0; // 0, 1 (x1.5) o 2 (x2.25 en triples)
    int allyBattery = 0;       // aliados vivos con Battery (solo movimientos especiales)
    int allyPowerSpot = 0;     // aliados vivos con Power Spot (cualquier movimiento danino)
    int allySteelSpirit = 0;   // aliados vivos (mas el propio atacante) con Steely Spirit
    bool plusMinus = false;    // atacante Plus/Minus con aliado vivo Plus/Minus -> SpA x1.5
    std::vector<int> friendGuardSpeeds; // un elemento por aliado vivo del defensor con Friend Guard (x0.75 cada uno)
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
    // --- M1m: estado multi-ranura / dobles / triples (por Pokemon, no por ranura) ---
    int pendingMoveThisTurn = 0;   // 1 si su accion de movimiento sigue pendiente en la cola (queue.willMove)
    int moveThisTurnResult = 0;    // 0 = sin definir, 1 = exito, 2 = fallo (moveThisTurnResult)
    std::string lastMoveId;        // ultimo movimiento usado (Instruct/Encore)
    int lastMoveTargetSide = -1;   // bando objetivo original del ultimo movimiento
    int lastMoveTargetSlot = -1;   // ranura objetivo original del ultimo movimiento
    int lastMoveTargetLoc = 0;     // loc relativa del ultimo movimiento (Showdown lastMoveTargetLoc)
    int helpingHandStacks = 0;     // 0 = sin volatil; 1 = x1.5; 2 = x2.25 (triples)
    bool followMe = false;         // volatil followme (duracion 1 turno)
    int followMeOrder = 0;
    bool ragePowder = false;       // volatil ragepowder (duracion 1 turno)
    int ragePowderOrder = 0;
    int allySwitchCounter = 0;     // contador del volatil allyswitch: 0 inactivo, 3, 9, 27...
    int allySwitchTurns = 0;       // duracion restante del volatil allyswitch (2 al usarlo)
    uint8_t attackedByMask[2] = {0, 0}; // bit s: la ranura s del bando i le hizo dano este turno (Avalanche/Revenge)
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
    Swapped,       // M1m: intercambio de ranuras (Ally Switch/Shift/auto-centro); slot = nueva ranura, value = anterior, text = motivo
    Activated,     // M1m: activacion informativa (After You, Dancer, habilidades de redireccion/absorcion, etc.)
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
    // M1m:
    int slot = -1;        // ranura del bando `side` afectada (0..2); -1 = lado/no aplica
    int otherSlot = -1;   // ranura del bando `otherSide` (atacante/origen) si aplica
    int targetSlot = -1;  // para MoveUsed: ranura objetivo principal (informativo)
};

// Combate con dos equipos (hasta 6 en el juego; aqui cualquier tamano >= 1) y 1/2/3 activos por bando.
// Flujo: Start() -> [ChooseMove/ChooseSwitch/ChooseShift/ChooseReplacement -> Step()]...
// - Singles: misma API y comportamiento que M1a-M1l (sobrecargas legadas sobre la ranura 0).
// - Dobles/triples: elecciones por ranura (ChooseMove(side, slot, moveIndex, targetSide, targetSlot),
//   ChooseSwitch(side, slot, teamIndex), ChooseShift(side, slot), ChooseReplacement(side, slot, teamIndex)).
//   Step() resuelve cambios voluntarios, turno (cola con prioridad/velocidad/shuffle, re-sort dinamico
//   tras cada accion), residual y limpieza; los reemplazos por ranura se resuelven en un Step() aparte
//   (no cuenta turno ni gasta tiradas de precision/dano, igual que singles).
// - Ganador cuando todos los miembros de un equipo estan debilitados.
class Battle {
public:
    // Constructores existentes (singles, equipo 1v1 o equipos):
    Battle(const CcData& data, std::vector<BattlePokemon> team1, std::vector<BattlePokemon> team2, IBattleRng& rng);
    // Atajo 1v1 (equipos de un solo Pokemon).
    Battle(const CcData& data, BattlePokemon p1, BattlePokemon p2, IBattleRng& rng);
    // Nuevo constructor con formato (orden del vector = orden de equipo; los N primeros vivos son activos iniciales):
    Battle(const CcData& data, BattleFormat fmt, std::vector<BattlePokemon> team1,
           std::vector<BattlePokemon> team2, IBattleRng& rng);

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

    // Consulta
    BattleFormat GetFormat() const { return format; }
    BattleFormat Format() const { return format; }
    int ActivePerHalf() const { return activePerHalf; }
    const BattlePokemon* Active(int side, int slot) const; // nullptr si slot vacio/fuera de rango
    const BattlePokemon& Get(int side) const { return Get(side, 0); } // legacy singles
    const BattlePokemon& Get(int side, int slot) const;               // requiere ranura valida
    // Acceso mutable al activo (tras Start) para cargar estado guardado o preparar pruebas.
    BattlePokemon& Mutable(int side) { return Mutable(side, 0); } // legacy singles
    BattlePokemon& Mutable(int side, int slot);
    int TeamSize(int side) const { return static_cast<int>(team[side].size()); }
    const BattlePokemon& TeamMember(int side, int idx) const { return team[side][idx]; }
    BattlePokemon& MutableTeamMember(int side, int idx) { return team[side][idx]; }
    int ActiveIndex(int side) const { return ActiveIndex(side, 0); } // legacy singles
    int ActiveIndex(int side, int slot) const;                       // teamIndex o -1
    int SlotOfTeamIndex(int side, int teamIndex) const;              // -1 si esta en banca
    std::vector<int> BenchIndices(int side) const;                   // indices estables de banca vivos
    bool NeedsReplacement(int side) const;
    bool NeedsReplacement(int side, int slot) const;
    // Validacion (misma tabla que validTargetLoc de Showdown):
    bool IsValidTarget(int side, int slot, int moveIndex, int targetSide, int targetSlot) const;
    bool IsValidMoveChoice(int side, int slot, int moveIndex, int targetSide, int targetSlot) const;
    bool IsValidSwitchChoice(int side, int slot, int teamIndex) const;
    bool IsValidShift(int side, int slot) const;
    // Helpers de objetivos (traduccion directa de Showdown):
    std::vector<SlotRef> GetMoveTargets(int side, int slot, const MoveData& mv,
                                        int targetSide = -1, int targetSlot = -1, bool applyRedirection = true);
    SlotRef RandomTarget(int side, int slot, const MoveData& mv, bool consumeRng = true);
    SlotRef ApplyRedirection(int side, int slot, const MoveData& mv, SlotRef target);
    std::vector<SlotRef> AdjacentAllies(int side, int slot) const;
    std::vector<SlotRef> AdjacentFoes(int side, int slot) const;
    std::vector<SlotRef> Allies(int side, int slot) const;
    std::vector<SlotRef> Foes(int side, int slot, bool includeFainted = false) const;

    int TurnCount() const { return turnCount; }
    int Winner() const { return winner; } // -1 sin ganador
    Weather CurrentWeather() const { return weather; }
    int WeatherTurnsLeft() const { return weatherTurns; } // turnos que le quedan al clima (0 si no hay)
    Terrain CurrentTerrain() const { return terrain; }
    int TerrainTurnsLeft() const { return terrainTurns; } // turnos que le quedan al terreno (0 si no hay)
    // Trampa de entrada o pantalla en el lado `side` (0/1) por id:
    int SideLayers(int side, const std::string& id) const;
    // Turnos restantes de una pantalla (0 si no esta activa).
    int SideConditionTurnsLeft(int side, const std::string& id) const;
    // Pivote a mitad de turno: true si el bando `side` debe elegir cambio (Chilly Reception) y aun no se ha reanudado.
    bool NeedsPivotSwitch(int side) const { return pivotPending && pivotSide == side; }
    const std::vector<Event>& Events() const { return events; }
    const Event* FindEvent(EventType type) const;
    const Event* FindEvent(EventType type, int side, int slot) const;

private:
    enum class ChoiceKind : uint8_t { None = 0, Move, Switch, Shift };
    struct Choice {
        ChoiceKind kind = ChoiceKind::None;
        int index = -1;          // Move: indice 0..3; Switch: teamIndex estable de banca
        int targetSide = -1;     // -1 = sin objetivo explicito (spread/self/lado/campo)
        int targetSlot = -1;
        // Reservado M1k/M1l:
        bool megax = false, megay = false;
        bool zMove = false, dynamax = false, terastallize = false;
        std::string teraType;
    };
    struct QueuedAction {
        int side = 0;
        int teamIndex = -1;   // identidad estable del Pokemon en team[side]
        ChoiceKind kind = ChoiceKind::Move; // Move o Shift
        int moveIndex = -1;
        int targetLoc = 0;    // loc relativa (signo por bando) resuelta al construir la cola
        int originalTargetSide = -1;
        int originalTargetTeam = -1; // teamIndex del originalTarget (tracksTarget)
        int priorityTenths = 0; // prioridad*10 + fractionalPriority
        int fractional = 0;     // fractionalPriority en decimas (+1 = +0.1)
        int speed = 0;
        int order = 200;
        int seq = 0;
    };
    struct SideConds {
        int stealthrock = 0;
        int spikes = 0;
        int toxicspikes = 0;
        int stickyweb = 0;
        int reflectTurns = 0;
        int lightScreenTurns = 0;
        int auroraVeilTurns = 0;
        std::vector<std::string> order;
    };

    void Emit(Event e);
    bool AnyAlive(int side) const;
    const BattlePokemon* MonPtr(SlotRef s) const; // nullptr si ranura vacia
    BattlePokemon* MutableMonPtr(SlotRef s);
    const BattlePokemon& MonAt(SlotRef s) const { return team[s.side][active[s.side][s.slot]]; }
    BattlePokemon& MonAt(SlotRef s) { return team[s.side][active[s.side][s.slot]]; }
    bool IsValidChoice(int side, const Choice& c) const;
    bool ValidTargetGeom(SlotRef source, SlotRef target, const std::string& targetType) const;
    bool TracksTarget(SlotRef user, const MoveData& mv) const;
    bool IsSmartTargetMove(const MoveData& mv) const;
    SlotRef GetAtLoc(SlotRef user, int loc) const;
    int GetLocOf(SlotRef user, SlotRef target) const;
    bool IsAdjacentSlots(SlotRef a, SlotRef b) const;
    bool IsActiveTeamIndex(int side, int teamIndex) const;
    std::vector<SlotRef> ActiveSlots(bool includeFainted) const;
    std::vector<SlotRef> SpeedOrder(std::vector<SlotRef> list, bool shuffleTies);
    SlotRef SampleTargets(const std::vector<SlotRef>& list, bool consumeRng);
    SlotRef RandomFoe(SlotRef user, bool consumeRng);
    SlotRef GetTargetForAction(SlotRef user, const MoveData& mv, int targetLoc, SlotRef originalTarget, bool hasOriginal, bool consumeRng = true);
    std::vector<SlotRef> BuildMoveTargets(SlotRef user, const MoveData& mv, SlotRef target, bool& smartTargetActive, bool applyRedirection = true);
    void ShuffleRange(std::vector<int>& order, int start, int end);
    bool WillMoveAt(SlotRef s) const;
    bool WillMoveTeam(int side, int teamIndex) const;
    void SwapPositions(int side, int fromSlot, int toSlot, const std::string& reason);
    void SetEmitContext(SlotRef actor, SlotRef target);

    // Singles legacy + multi-slot shared internals:
    bool BeforeMoveChecks(SlotRef user, int idx, MoveData& mv, int& magnitudeBp, bool external = false, const MoveData* overrideMove = nullptr);
    void ResolveSingleTargetBody(SlotRef user, int idx, MoveData mv, int magnitudeBp, SlotRef usedTarget, SlotRef target, bool external);
    void ExecuteSpreadDamage(SlotRef user, int idx, MoveData mv, int magnitudeBp, std::vector<SlotRef> targets, bool spreadHit, bool smartTargetActive, bool external);
    void ExecuteMultiStatus(SlotRef user, int idx, MoveData mv, int magnitudeBp, std::vector<SlotRef> targets, bool spreadHit, bool external);
    void ResolveQueuedMove(const QueuedAction& a, bool external = false, const SlotRef* externalTarget = nullptr, const MoveData* overrideMove = nullptr, const Choice* overrideChoice = nullptr);
    void RunDancer(SlotRef user, const MoveData& mv, SlotRef primaryTarget, bool didSomething);
    CalcContext BuildCalcContext(SlotRef user, SlotRef target, bool spreadHit);

    void SwitchIn(int side, int teamIndex, bool runEntryAbility = true, bool runHazards = true, bool runUpdate = true);
    void SwitchInSlot(int side, int slot, int teamIndex, bool runEntryAbility = true, bool runHazards = true, bool runUpdate = true);
    void ResolveAction(int side, int moveIndex);
    bool ApplyStatus(SlotRef target, Status st, bool quiet = false, SlotRef source = {}, bool secondary = false);
    bool ApplyStatus(int targetSide, Status st, bool quiet = false) { return ApplyStatus(SlotRef{targetSide, 0}, st, quiet); }
    bool ApplyBoosts(SlotRef target, const std::map<std::string, int>& boosts, const std::string& moveId, SlotRef source, bool secondary = false);
    bool ApplyBoosts(int targetSide, const std::map<std::string, int>& boosts, const std::string& moveId, int sourceSide) {
        return ApplyBoosts(SlotRef{targetSide, 0}, boosts, moveId, SlotRef{sourceSide, 0});
    }
    bool ApplyVolatileConfusion(SlotRef target);
    bool ApplyVolatileConfusion(int targetSide) { return ApplyVolatileConfusion(SlotRef{targetSide, 0}); }
    void ApplyEndOfTurn();
    void HealerResidual(SlotRef user);
    void ApplyIntimidate(SlotRef user);
    void ApplyEntryAbility(SlotRef s);  // clima/terreno de habilidad al entrar + Intimidate + entrada L1
    void ApplyEntryAbility(int side) { ApplyEntryAbility(SlotRef{side, 0}); }
    void ApplyEntryHazards(SlotRef s);
    void ApplyEntryHazards(int side) { ApplyEntryHazards(SlotRef{side, 0}); }
    void RunUpdateCures();
    bool SetWeather(Weather w, int duration, int sourceSide, const std::string& moveId = "");
    void WeatherAbilityTick(SlotRef s);
    int IndirectDamage(SlotRef target, int amount, const std::string& source);
    int IndirectDamage(int side, int amount, const std::string& source) { return IndirectDamage(SlotRef{side, 0}, amount, source); }
    int HealMon(SlotRef target, int amount, const std::string& source);
    int HealMon(int side, int amount, const std::string& source) { return HealMon(SlotRef{side, 0}, amount, source); }
    bool ApplySideCondition(int targetSide, const std::string& cond, SlotRef user, const std::string& moveId);
    bool RemoveSideCondition(int side, const std::string& cond, const std::string& moveId);
    bool RemoveAllHazards(int side, const std::string& moveId);
    bool RemoveScreens(int side, const std::string& moveId);
    bool SetTerrain(Terrain t, int duration, int sourceSide, const std::string& moveId = "");
    bool ClearTerrain(const std::string& moveId = "");
    void ApplyTerrainSeeds();
    void ApplyEntrySeed(SlotRef s);
    void ApplyEntrySeed(int side) { ApplyEntrySeed(SlotRef{side, 0}); }
    void TryUseSeed(SlotRef s);
    void TryUseSeed(int side) { TryUseSeed(SlotRef{side, 0}); }
    bool AnyAliveBench(int side) const;
    void FinishTurn();
    void RunUpdate();
    void ApplySwitchInItems();
    void ApplyAfterMoveItems();
    bool ApplyWhiteHerb(SlotRef s);
    bool ApplyWhiteHerb(int side) { return ApplyWhiteHerb(SlotRef{side, 0}); }
    bool ApplyMirrorHerb(SlotRef s);
    bool ApplyMirrorHerb(int side) { return ApplyMirrorHerb(SlotRef{side, 0}); }
    bool ConsumeUseItem(SlotRef s, const std::string& itemId, const std::map<std::string, int>& boosts);
    bool ConsumeUseItem(int side, const std::string& itemId, const std::map<std::string, int>& boosts) {
        return ConsumeUseItem(SlotRef{side, 0}, itemId, boosts);
    }
    void CheckWinner();
    bool IsGrounded(const BattlePokemon& p) const;
    bool PowderImmune(const BattlePokemon& p) const;
    bool HasLivingAllyAbility(SlotRef s, const char* ability, const char* alsoAbility = nullptr) const;
    SlotRef FindAllyAbilityHolder(SlotRef s, const char* ability, bool includeSelf) const;
    void StepMulti();
    void StepReplacementMulti();
    void RunQueuedActionsMulti();
    void StepMultiNormal();
    void SortQueue(std::vector<QueuedAction>& q);
    void RecomputeAndSortQueue();
    void BuildMoveQueue(const std::array<std::array<Choice, kMaxActive>, 2>& c);
    void CheckAutoCenter();

    const CcData& data;
    std::vector<BattlePokemon> team[2];
    BattleFormat format = cc::Format::Singles;
    int activePerHalf = 1;
    std::array<int, kMaxActive> active[2] = {{-1, -1, -1}, {-1, -1, -1}}; // teamIndex por ranura; -1 = vacia
    std::array<std::array<Choice, kMaxActive>, 2> chosen{};
    std::array<std::array<bool, kMaxActive>, 2> replacementDone{};
    IBattleRng& rng;
    int turnCount = 0;
    int winner = -1;
    Weather weather = Weather::None;
    int weatherTurns = 0;
    Terrain terrain = Terrain::None;
    int terrainTurns = 0;
    SideConds sides[2];
    bool pivotPending = false;            // turno pausado esperando ChooseSwitch del bando que pivota
    int pivotSide = -1;
    int pivotSlot = 0;
    std::vector<std::pair<int, int>> pivotRemaining; // singles: (bando, indice movimiento) pendientes tras el pivote
    std::vector<QueuedAction> queue;      // multi: cola de acciones pendientes del turno (sin la actual)
    std::vector<QueuedAction> pivotQueue; // multi: cola pendiente tras Chilly Reception
    bool actionSelfSwitch = false;        // el ultimo ResolveAction pidio autoconmutacion (Chilly Reception)
    int actionSelfSwitchSide = -1;
    int actionSelfSwitchSlot = 0;
    std::vector<Event> events;
    // Contexto para rellenar slot/otherSlot de eventos generados por el codigo single-target heredado:
    SlotRef evActor{-1, -1};
    SlotRef evTarget{-1, -1};
    bool evHasContext = false;
    int effectOrderCounter = 0;

public:
    // Helpers internos expuestos para tests de tablas de objetivos:
    bool IsValidTargetLoc(int side, int slot, int targetSide, int targetSlot, const std::string& targetType) const;
};

} // namespace cc
