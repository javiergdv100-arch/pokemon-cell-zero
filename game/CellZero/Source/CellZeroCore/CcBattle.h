#pragma once

// Motor de combate CellZeroCore (M1a-M1g2/M1k): estadisticas Gen 9, tipos, dano, turnos
// individuales con equipos, cambios, reemplazos, empates de velocidad, criticos con ratio,
// estados (brn/par/psn/slp/frz), confusion/flinch, multi-golpe, secondaries[],
// potencia variable, etapas de precision/evasion, callbacks de estado de turno, efectos basicos,
// habilidades de M1g y lote L1 de 47 habilidades (M1g2), objetos de M1h y M1h2-M1h5,
// clima (sol/lluvia/arena/nieve/granizo), habilidades y objetos de clima, trampas de entrada
// (Stealth Rock, Spikes, Toxic Spikes, Sticky Web) con Defog y Rapid Spin, terreno (electrico,
// herboso, psiquico, niebla) con movimientos, habilidades Surge y semillas, pantallas (Reflect,
// Light Screen, Aurora Veil), Chilly Reception con pivote a mitad de turno, M1l-a (familia
// Protect/escudos con stall, Endure, Feint/breaksProtect, sustituto con PS propio, bypasssub,
// drenaje/retroceso capeado y AfterSubDamage de Rapid Spin/Mortal Spin), M1l-b (Leech Seed,
// trampas parciales Bind/Wrap/Fire Spin/Whirlpool/Sand Tomb/Magma Storm/Thunder Cage/Infestation/
// Snap Trap/Clamp con Grip Claw/Binding Band y trapping, Curse Fantasma y no Fantasma, Taunt,
// Encore, Disable, Torment, Imprison, Perish Song, Yawn y Destiny Bond), Mega/Primal/Ultra
// Burst, Teracristalizacion (incl. Stellar), Z-movimientos, Dynamax/Gigantamax/Max Guard,
// Tailwind y climas extremos (Desolate Land/Primordial Sea/Delta Stream), M1l-c: dormir
// (Rest, Sleep Talk, Snore, Dream Eater), curacion y soporte (Pain Split, Belly Drum, Haze,
// Clear Smog, Heal Bell/Aromatherapy, Wish, Healing Wish/Lunar Dance), y M1l-e (phazing con
// forceSwitch: Roar/Whirlwind/Dragon Tail/Circle Throw; pivotes selfSwitch: U-turn/Volt Switch/Flip Turn/
// Parting Shot/Teleport/Chilly Reception/Baton Pass/Shed Tail/Revival Blessing; Sucker Punch/Upper Hand/
// Thunderclap; Focus Punch; Fake Out/First Impression; Mat Block).
// Sin dobles (M1m).

#include "CcData.h"

#include <array>
#include <cstdint>
#include <deque>
#include <string>
#include <utility>
#include <vector>

namespace cc {

struct Json; // CcJson.h: usado por la serializacion (Battle::CollectBattleState/LoadFromSave)

enum class Status : uint8_t { None = 0, Burn, Paralysis, Poison, BadlyPoisoned, Sleep, Freeze };

const char* StatusCode(Status s);               // "brn","par","psn","tox","slp","frz" o "" si None
Status StatusFromCode(const std::string& code); // desconocido -> None

// Clima de campo (singles). Codigos del motor: "", "sun", "rain", "sand", "snow", "hail",
// "desolateland", "primordialsea", "deltastream" (climas extremos de Primal Groudon/Kyogre y Mega Rayquaza).
enum class Weather : uint8_t { None = 0, Sun, Rain, Sand, Snow, Hail, DesolateLand, PrimordialSea, DeltaStream };
const char* WeatherCode(Weather w);
Weather WeatherFromCode(const std::string& code); // acepta codigos y nombres Showdown ("SunnyDay","RainDance","Sandstorm","snowscape","hail")

// Terreno de campo (singles). Codigos del motor: "", "electric", "grassy", "psychic", "misty".
enum class Terrain : uint8_t { None = 0, Electric, Grassy, Psychic, Misty };
const char* TerrainCode(Terrain t);
Terrain TerrainFromCode(const std::string& code); // acepta codigos ("electric"...) e ids Showdown ("electricterrain"...)

// Formato de combate (M1m): numero de activos por bando (1/2/3).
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

// Contexto multi-ranura para CalcDamageImpl (M1m): spread x0.75, Helping Hand, habilidades de aliado.
struct MultiCalcContext {
    bool spreadHit = false;
    int helpingHandStacks = 0; // 0, 1 (x1.5) o 2 (x2.25 en triples)
    int allyBattery = 0;       // aliados vivos con Battery (solo movimientos especiales)
    int allyPowerSpot = 0;     // aliados vivos con Power Spot (cualquier movimiento danino)
    int allySteelSpirit = 0;   // aliados vivos con Steely Spirit (el propio atacante se cuenta aparte)
    bool plusMinus = false;    // atacante Plus/Minus con aliado vivo Plus/Minus -> SpA x1.5
    std::vector<int> friendGuardSpeeds; // un speed por aliado vivo del defensor con Friend Guard (x0.75 cada uno)
    // Ruin de un tercer activo (ni atacante ni objetivo): en dobles/triples cualquiera de los otros activos aplica
    // su modificador global de stat (Tablets Atk, Vessel SpA, Sword Def, Beads SpD).
    bool otherRuinAtk = false;
    bool otherRuinSpA = false;
    bool otherRuinDef = false;
    bool otherRuinSpD = false;
    // Auras / Aura Break de terceros activos (afectan a todos los activos del campo).
    bool otherDarkAura = false;
    bool otherFairyAura = false;
    bool otherAuraBreak = false;
    // Unnerve de algun rival activo: el defensor no puede comer bayas de resistencia en el calculo de dano.
    bool defenderUnnerved = false;
};

// Modificadores de campo para CalcDamage: terreno activo y pantallas del lado del defensor.
struct FieldMods {
    Terrain terrain = Terrain::None;
    bool reflect = false;     // Reflect activo en el lado del defensor
    bool lightScreen = false; // Light Screen activo en el lado del defensor
    bool auroraVeil = false;  // Aurora Veil activa en el lado del defensor
    bool analyticActive = false; // Analytic: ningun otro activo va a moverse despues en el turno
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
    bool lastTurnMoveSucceeded = false; // su movimiento del turno anterior tuvo exito real (Metronome: NOT_FAIL de escudo no cuenta)
    int happiness = 255;           // 0..255 (Return, Frustration, PikaPapow, VeeveeVolley); no se toca al iniciar batalla
    // Habilidades L1 (M1g2): flags de una vez por batalla por Pokemon; NO se limpian al cambiar.
    bool swordBoostUsed = false;  // Intrepid Sword
    bool shieldBoostUsed = false; // Dauntless Shield
    bool syrupUsed = false;       // Supersweet Syrup
    // --- M1l-a: volatiles de proteccion/sustituto (se limpian SIEMPRE al salir y al entrar; serializar en M1n-a) ---
    int subHp = -1;               // PS restantes del sustituto (-1 = sin sustituto; al crearlo = floor(maxPS/4))
    std::string protectKind;      // escudo activo este turno: "", "protect", "banefulbunker", "kingsshield",
                                  // "spikyshield", "obstruct", "burningbulwark", "silktrap", "endure"
    int stallTurns = 0;           // duracion restante de stall (0 = sin stall); decrementa al final del residual
    int stallCounter = 0;         // contador de stall: 3, 9, 27, 81, 243, 729 (solo válido con stallTurns > 0)
    std::string lastMoveId;       // ultimo movimiento usado (se fija tras descontar PP; se limpia al salir)
    int activeTurns = 0;          // turnos activo (0 al entrar, ++ al final del turno; base para M1l-b)
    // --- M1m: estado por Pokemon para multi-ranura ---
    int lastMoveTargetSide = -1;
    int lastMoveTargetSlot = -1;
    int lastMoveTargetLoc = 0;
    int helpingHandStacks = 0;    // 0 sin volatil; 1 = x1.5; 2 = x2.25 (triples)
    bool ragePowder = false;      // volatil ragepowder (duracion 1 turno)
    int followMeOrder = 0;
    int ragePowderOrder = 0;
    int allySwitchCounter = 0;    // contador de Ally Switch: 0 inactivo, 3, 9, 27...
    int allySwitchTurns = 0;      // duracion restante de Ally Switch (2 al usarlo)
    uint8_t attackedByMask[2] = {0, 0}; // bit s: la ranura s del bando i le hizo dano este turno
    int lastFoeAttackerSide = -1; // M1l-d multi: ultimo rival que hizo dano real (Counter/Mirror Coat/Metal Burst)
    int lastFoeAttackerSlot = -1;
    // Reservado M1l-b (ya se limpia al salir/entrar y lo consultan Rapid Spin/Substitute; serializar en M1n-a):
    bool leechSeed = false;       // volatil Leech Seed
    int leechSeedSourceSide = -1; // M1l-b multi: lado/ranura del sembrador (Showdown sourceSlot)
    int leechSeedSourceSlot = -1;
    int partialTrapTurns = 0;     // (M1l-b) duracion restante de partiallytrapped (0 = sin ella); se descuenta en residual 13
    std::string partialTrapMove;  // movimiento que aplico la trampa parcial (Bind, Wrap...)
    int partialTrapDivisor = 8;   // 8 (o 6 con Banda Atadura)
    int partialTrapSourceSide = -1; // lado de la fuente
    int partialTrapSourceTeam = -1; // indice de equipo de la fuente
    // --- M1l-b: volatiles de control, Curse, Perish Song, Yawn y Destiny Bond (se limpian SIEMPRE al salir y al entrar) ---
    bool cursed = false;          // volatil curse (Curse Fantasma) en el objetivo
    int tauntTurns = 0;           // duracion restante de Taunt (0 = sin Taunt)
    std::string encoreMoveId;     // movimiento forzado por Encore (vacio = sin Encore)
    int encoreTurns = 0;          // duracion restante de Encore (0 = sin Encore)
    std::string disableMoveId;    // movimiento deshabilitado por Disable (vacio = sin Disable)
    int disableTurns = 0;         // duracion restante de Disable (0 = sin Disable)
    bool torment = false;         // volatil Torment (persistente hasta cambiar)
    bool imprison = false;        // volatil Imprison (persistente hasta cambiar)
    int perishTurns = 0;          // duracion restante de Perish Song (4 al aplicar; 0 = sin el)
    int yawnTurns = 0;            // duracion restante de Yawn (2 al aplicar; 0 = sin el)
    bool destinyBond = false;     // volatil Destiny Bond activo en el usuario
    // --- M1l-f: trapping familiar, soporte y overrides (se limpian al salir/entrar; serializar en M1n-a) ---
    std::string boundTrapMove;      // volatil "trapped" (Mean Look/Block/Spider Web/Jaw Lock/Spirit Shackle/Thousand Waves) ligado al "trapper" fuente; "" = ninguno
    int boundTrapSourceSide = -1;   // lado del Pokemon que mantiene el volatil "trapper" ligado
    int boundTrapSourceTeam = -1;   // indice de equipo de ese Pokemon
    std::string octolockMove;       // "octolock" si tiene el volatil Octolock (fuente en los dos campos siguientes); "" = ninguno
    int octolockSourceSide = -1;
    int octolockSourceTeam = -1;
    bool noRetreat = false;         // volatil noretreat (No Retreat): autoatrapa salvo Ghost
    bool gastroacid = false;        // volatil gastroacid (Core Enforcer/Gastro Acid): suprime la habilidad (se pierde al cambiar)
    bool statsLoweredThisTurn = false; // Lash Out: alguna etapa bajo este turno (se resetea al final del turno)
    bool sideFaintedLastTurn = false;  // espejo por Pokemon de Battle::faintedLastTurn[side] (Retaliate; lo sincroniza FinishTurn)
    // Estado de objetos (M1h3/M1h4):
    bool focusEnergy = false;      // volatil focusenergy (Focus Energy / Lansat Berry / Z crit2); +2 ratio critico; se pierde al cambiar
    bool gemActive = false;        // volatil gem (gema consumida): potencia el movimiento actual; se limpia al final del turno
    bool micleBerry = false;       // volatil micleberry (Micle Berry); se pierde al usarse o al cambiar
    int micleBerryTurns = 0;       // duracion restante del volatil micleberry (duration 2 en Showdown)
    int mirrorHerbBoosts[BoostCount] = {0, 0, 0, 0, 0, 0, 0, 0};
    bool mirrorHerbReady = false;
    std::string metronomeLastMove; // objeto Metronome: ultimo movimiento usado
    int metronomeCount = 0;        // usos consecutivos con exito (tabla 4096..8192)
    // Habilidades L2 (M1g3):
    bool flashFire = false;        // volatil flashfire (Flash Fire); se pierde al cambiar
    bool truantSkip = false;       // Truant: alterna turno de descanso; se limpia al cambiar
    bool unburdenActive = false;   // volatil unburden (Unburden); se activa al consumir objeto; se limpia al cambiar
    int slowStartTurns = 0;        // Slow Start: contador de turnos restantes (5 al entrar)
    int supremeOverlordFallen = 0; // Supreme Overlord: aliados debilitados al entrar (0..5)
    bool opportunistReady = false; // Opportunist: boosts positivos del rival acumulados por aplicar
    int opportunistBoosts[BoostCount] = {0, 0, 0, 0, 0, 0, 0, 0};
    bool healBerryBlock = false;   // Berserk/Anger Shell: bloquea bayas curativas en el Update tras el golpe
    // Estado M1l-d (volatiles de turno / Stockpile / Fling):
    int stockpileLayers = 0;       // volatil stockpile (1..3); se pierde al cambiar
    int stockpileDefDebt = 0;      // boosts negativos a deshacer al terminar Stockpile (Showdown effectState.def)
    int stockpileSpdDebt = 0;      // idem para SpD
    bool counterArmed = false;     // volatil counter (beforeTurnCallback de Counter)
    int counterDamage = 0;         // 2 x ultimo dano fisico rival recibido este turno
    bool counterHasTarget = false; // slot valido del atacante
    bool mirrorCoatArmed = false;  // volatil mirrorcoat
    int mirrorCoatDamage = 0;      // 2 x ultimo dano especial rival recibido este turno
    bool mirrorCoatHasTarget = false;
    int lastDamagedByDamage = 0;   // ultimo dano real de un movimiento rival en el turno (Metal Burst/Comeuppance)
    bool lastDamagedByThisTurn = false;
    bool flingPending = false;     // volatil fling: el objeto se consume en el siguiente Update

    // --- M1k: formas especiales (Mega/Ultra/Primal/Tera) y Dynamax ---
    std::string baseSpeciesId;     // especie del set al iniciar (InitBattlePokemon: si vacio = speciesId)
    std::string megaFormId;        // forma Mega/Ultra cacheada al iniciar ("" si no puede)
    std::string teraType;          // tipo Tera configurado (id minuscula, "stellar" incluido); vacio => primer tipo de baseSpeciesId
    std::string teraTypeActive;    // tipo Tera activo cuando terastallized == true
    bool terastallized = false;
    bool megad = false;            // ya Mega-Evolucionado o Ultra Burst
    bool primal = false;           // ya en forma Primigenia (Red/Blue Orb)
    bool gigantamaxFactor = false; // "factor G" (set.gigantamax): habilita G-Max si la especie tiene canGigantamax
    bool dynamaxed = false;
    int dynamaxTurns = 0;          // 0..3; +1 por residual; expira al llegar a 3 al final del turno
    int dynamaxLevel = 10;         // 0..10 (default 10 => ratio 2.0)
    int baseMaxHp = 0;             // PS maximos SIN Dynamax (stats[StatHp] es el maximo efectivo)
    std::array<bool, 19> stellarBoosted{}; // tipos de movimiento ya potenciados con Tera Stellar (18 tipos + stellar=18)
    int gmaxChiStrikeLayers = 0;   // volatil G-Max Chi Strike (0..3 capas; crit +capas)
    // Protect/Max Guard basicos y volatiles de Z/Tailwind (protectKind/stallCounter/stallTurns/lastMoveId
    // estan en el bloque M1l-a compartido)
    bool followMe = false;         // volatil followme (Z redirect); dura el turno
    bool tailwind = false;         // espejo del SideConds.tailwind del lado para EffectiveSpeed
    // M1k: ultimo movimiento intentado (para G-Max Depletion; se limpia al cambiar)
    std::string lastMoveBaseId;    // movimiento base elegido en la ranura
    bool lastMoveWasZ = false;
    bool lastMoveWasMax = false;
    // --- M1l-e: phazing/pivotes/prioridad (se limpian en ClearSwitchVolatiles al salir/entrar) ---
    int activeMoveActions = 0;      // acciones de movimiento intentadas desde que entra (Fake Out/First Impression/Mat Block)
    bool focusPunch = false;        // volatil focuspunch (priorityCharge; dura el turno)
    bool focusPunchLost = false;    // un movimiento danino rival le ha acertado mientras preparaba Focus Punch
    bool chillyPrepare = false;     // priorityCharge de Chilly Reception este turno (-prepare [premajor])
    bool forceSwitchFlag = false;   // marcado por phazing; dragIn al final de la accion
};

// Estado serializable del RNG externo (viaja dentro de la instantanea de Battle).
struct RngState {
    std::string kind;              // "prng" | "scripted" | ""
    uint64_t prngState = 0;        // solo "prng"
    std::vector<int> scriptValues; // solo "scripted": tiradas crudas restantes
    int scriptOverdraws = 0;       // solo "scripted"
};

// RNG con la misma semantica que el PRNG de Showdown: random(from) -> [0,from);
// random(from,to) -> [from,to); randomChance(num,den) = random(den) < num.
class IBattleRng {
public:
    virtual ~IBattleRng() = default;
    virtual int Random(int from, int to = -1) = 0;
    virtual bool RandomChance(int num, int den) { return Random(den) < num; }
    // Serializacion (M1n-a). Por defecto no soportada: un IBattleRng que no las sobrescriba hace que
    // Battle::Serialize lance "RNG no serializable" y que Battle::Restore falle.
    virtual bool GetRngState(RngState& out) const { (void)out; return false; }
    virtual bool SetRngState(const RngState& in) { (void)in; return false; }
};

// xorshift64* con semilla (determinista; no pretende ser el PRNG de Showdown).
class Prng : public IBattleRng {
public:
    explicit Prng(uint64_t seed = 0x9E3779B97F4A7C15ull);
    int Random(int from, int to = -1) override;
    uint64_t State() const { return state; }
    void SetState(uint64_t s); // lanza std::invalid_argument si s == 0 (xorshift con estado 0 se queda en 0)
    bool GetRngState(RngState& out) const override;
    bool SetRngState(const RngState& in) override;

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
    std::vector<int> RemainingValues() const;
    void SetValues(std::vector<int> values, int overdrawCount = 0); // lanza std::invalid_argument si overdrawCount < 0
    bool GetRngState(RngState& out) const override;
    bool SetRngState(const RngState& in) override;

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

// Movimiento activo (copia de MoveData con overrides de Z/Max/Tera) para ResolveAction y CalcDamageEx.
struct ActiveMove {
    MoveData move;
    std::string baseMoveId;        // movimiento base elegido (ranura)
    bool isZ = false;              // Z activo (dañino generico/especifico o copia de estado)
    bool isSpecificZ = false;      // Z especifico (Stoked Sparksurfer...)
    bool isZStatus = false;        // Z de estado (copia del base con isZ)
    bool isMax = false;            // Max/G-Max activo
    bool isGMax = false;
    bool isMaxGuard = false;
    bool isZOrMaxPowered = false;
    bool bypassProtect = false;    // Z/Max que atraviesa Protect (x0.25 y -zbroken)
    int actionPriority = 0;        // prioridad para la cola de turno
    bool sheerForce = false;       // el movimiento activo recibe el boost de Sheer Force (sin secundarios)
    bool ignoreAbility = false;    // G-Max Drum Solo/Fireball/Hydrosnipe y Z que ignoran habilidades del objetivo
    bool teraBlastStellarDrop = false; // Tera Blast Stellar: tras golpear, -1 Atk y -1 SpA al usuario
};

// Contexto de dano para CalcDamageEx (M1k): bypassProtect = -zbroken x0.25; stellarBoosted = move.stellarBoosted
// (se reutiliza entre golpes del mismo movimiento; in/out); ignoreAbility = ignora habilidades del objetivo.
struct DamageContext {
    bool bypassProtect = false;
    bool stellarBoosted = false;
    bool ignoreAbility = false;
    bool sheerForce = false;
    // M1m: contexto multi-ranura (spread x0.75, Helping Hand, habilidades de aliado)
    MultiCalcContext multi;
    bool hitSubstitute = false; // el golpe lo absorbe el sustituto: bayas de resistencia no aplican ni se consumen
};

// Tipos actuales (defensivos/ofensivos para STAB): Tera no-Stellar => solo teraTypeActive; Stellar o no-Tera => tipos
// de la especie actual (para Mega/Primal ya es la especie nueva).
std::vector<std::string> CurrentTypes(const CcData& data, const BattlePokemon& p);
bool HasCurrentType(const CcData& data, const BattlePokemon& p, const std::string& type);

int CalcDamageEx(const CcData& data, BattlePokemon& attacker, BattlePokemon& defender,
                 const ActiveMove& move, bool crit, int roll, int basePower, Weather weather,
                 const FieldMods& field, DamageContext& ctx);

struct ZMoveInfo {
    bool valid = false;
    bool isSpecific = false;   // true: se usa el Z-move especifico tal cual
    bool isStatus = false;     // true: copia del base + runZPower (Z-<base>)
    std::string moveId;        // id del movimiento activo (Z-move id, o base id si isStatus)
    std::string displayName;   // "Shattered Psyche", "Z-Splash", "Pulverizing Pancake"...
    std::string type;          // tipo del Z activo (minusculas)
    std::string category;      // "Physical"/"Special"/"Status"
    int basePower = 0;         // zMoveBasePower para genericos dañinos
    int actionPriority = 0;    // prioridad de accion: 0 dañinos/especificos; base.priority si isStatus
};

struct MaxMoveInfo {
    bool valid = false;
    bool isGmax = false;
    bool isMaxGuard = false;
    std::string moveId;        // "maxstrike", "gmaxwildfire", "maxguard"
    std::string baseMoveId;    // movimiento base elegido
    std::string type;          // tipo del Max/G-Max/Max Guard ("normal" para Max Guard)
    std::string category;      // categoria del base ("Physical"/"Special"/"Status")
    int basePower = 0;         // maxMovePower del base (160 en gmaxdrumsolo/fireball/hydrosnipe; 0 en Max Guard)
    int actionPriority = 0;    // 4 si Max Guard; 0 en el resto
};

enum class EventType {
    MoveUsed, Miss, Crit, Effectiveness, Damage, StatusApplied, StatusCured, Boost, BoostFailed,
    StatusDamage, Faint, Winner, TurnEnd, Failed, Switched, Heal, Drain, Recoil,
    Weather,       // clima puesto/cambiado (text = codigo del clima, value = turnos) o terminado (text = "none")
    Terrain,       // terreno puesto/cambiado (text = "electric"/"grassy"/"psychic"/"misty", value = turnos) o terminado ("none")
    SideCondition, // trampa puesta/actualizada (value = capas), pantalla puesta (value = turnos) o eliminada (value = 0)
    Volatile,     // volatil de Pokemon iniciado/actualizado/terminado: text = id ("protect","spikyshield",...,"endure",
                  // "stall","substitute","partiallytrapped","leechseed","curse","taunt","encore","disable","torment",
                  // "imprison","yawn","destinybond"; "perish3"/"perish2"/"perish1"/"perish0" para Perish Song); value =
                  // duracion (escudos 1, taunt 3/4, encore 3/4, disable 4/5, partiallytrapped 5/6/8, yawn 2, perish 3/2/1),
                  // contador de stall, PS del sustituto al iniciar, 1 en inicios sin duracion (leechseed/curse/torment/
                  // imprison/destinybond); 0 al terminar. moveId = movimiento que lo causo (en partiallytrapped, el
                  // movimiento trampa; en Rapid Spin/Mortal Spin, el del giro).
    // M1k
    FormeChange,      // side, text = speciesId nueva, value = 0 Mega, 1 Ultra, 2 Primal (3 Tera-forme)
    Mega,             // side, text = itemId (piedra), moveId = forma mega
    UltraBurst,       // side, text = "ultranecroziumz", moveId = "necrozmaultra"
    Primal,           // side, text = "redorb"|"blueorb", moveId = forma primigenia
    Terastallize,     // side, text = tipo Tera activo ("fire".."stellar")
    ZPower,           // side, moveId = Z-move id (o base si estado), text = baseMoveId (protocolo -zpower)
    DynamaxStart,     // side, text = "gmax" si G-Max, value = nuevo maxPS
    DynamaxEnd,       // side, value = PS restaurado
    ZBroken,          // side = defensor, otherSide = atacante, moveId
    ClearNegativeBoost, // side = usuario, moveId
    HealReplacement,  // side = usuario, moveId (slot condition activada)
    Activate,     // activacion: text = "protect" (cualquier escudo bloquea), "feint" (rotura por Feint), "broken" (rotura
                  // por otros breaksProtect), "substitute" (golpe absorbido; value = dano absorbido), "endure"
                  // (sobrevive a 1 PS), "partiallytrapped" (inicio de la trampa; value = duracion), "perishsong"
                  // (-fieldactivate de Perish Song), "destinybond" (onFaint: el rival cae con el usuario); M1k:
                  // "maxguard","focusenergy","followme"...; M1l-d: "magnitude" (value=4..10); side = dueno del
                  // efecto, otherSide = atacante/usuario, moveId = movimiento en ejecucion, value = dano absorbido/duracion
    ClearAllBoosts,   // side -1, text = "haze"
    MaxMove,          // side, moveId = max/gmax id, text = baseMoveId
    Prepare,          // M1l-e priorityCharge: Focus Punch (-singleturn) / Chilly Reception (-prepare [premajor]) (text = id)
    // M1l-f / M1l-d: objeto perdido/ganado (M1l-f) o consumido por un movimiento (M1l-d): side = Pokemon
    // afectado, otherSide = otro (si aplica), moveId = causa, text = itemId, value = 0 perdido / 1 ganado.
    Item,
    ClearPositiveBoost, // M1l-f: side = objetivo, otherSide = usuario, moveId (Spectral Thief): etapas positivas robadas
    // M1l-c (anadidos al final para conservar los valores de main)
    SetHp,            // Pain Split: fija PS (side = afectado, value = PS resultante, moveId = "painsplit")
    ClearBoosts,      // Clear Smog: limpia etapas del objetivo (side = objetivo, text = "target")
    SetBoost,         // Belly Drum: lleva una etapa a un valor fijo (side, stat = "atk", value = 6)
    SlotCondition,    // Wish/Healing Wish/Lunar Dance: text = id, value = 1 al crear / 0 al consumirse
    // M1m:
    Swapped,          // intercambio de ranuras (Ally Switch/Shift/auto-centro): side, slot = nueva, value = anterior, text = motivo
    Activated,        // activacion informativa M1m (telepathy, dancer, afteryou, instruct, helpinghand, healer, redireccion)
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

// Combate individual con dos equipos (hasta 6 en el juego; aqui cualquier tamano >= 1).
// Flujo: Start() -> [ChooseMove/ChooseSwitch -> Step()]...
// - Turno normal: ambos eligen movimiento o cambio voluntario; Step() resuelve cambios (antes que
//   los movimientos), luego movimientos por prioridad/velocidad (empate: Random(2), 1 -> bando 1)
//   y por ultimo residuos.
// - Si el activo de un bando se debilito y le queda banca: NeedsReplacement(side) = true. El
//   siguiente Step() SOLO requiere ChooseSwitch de los bandos que deban reemplazar (el otro bando
//   no elige); aplica el cambio, emite Switched y NO cuenta como turno ni gasta tiradas.
// - Pivote a mitad de turno (selfSwitch: Chilly Reception / Z-Parting Shot, U-turn, Volt Switch, Flip Turn,
//   Parting Shot, Teleport, Baton Pass, Shed Tail, Revival Blessing): el movimiento autoconmuta al usuario, el turno
//   se pausa con NeedsPivotSwitch(side) = true y solo ese bando elige un cambio valido (ChooseSwitch + BothChosen +
//   Step). Ese Step introduce al nuevo activo (trampas, habilidad, semilla, healreplacement, Update) o revive al
//   debilitado elegido (Revival Blessing: NeedsRevivalChoice(side), ChooseSwitch con el indice de un debilitado de
//   la banca), resuelve los movimientos rivales pendientes (con su ActiveMove) y cierra el turno. No gasta tiradas de mas.
// - Phazing (forceSwitch: Roar, Whirlwind, Dragon Tail, Circle Throw): al final de la accion se arrastra
//   aleatoriamente (Random(n) entre los vivos de la banca) al activo marcado, que pierde su accion pendiente.
// - Ganador cuando todos los miembros de un equipo estan debilitados.
class Battle {
public:
    static constexpr int kSaveVersion = 1;

    Battle(const CcData& data, std::vector<BattlePokemon> team1, std::vector<BattlePokemon> team2, IBattleRng& rng);
    // Atajo 1v1 (equipos de un solo Pokemon).
    Battle(const CcData& data, BattlePokemon p1, BattlePokemon p2, IBattleRng& rng);
    // M1m: constructor con formato (orden del vector = equipo; los N primeros vivos son activos iniciales).
    Battle(const CcData& data, BattleFormat fmt, std::vector<BattlePokemon> team1,
           std::vector<BattlePokemon> team2, IBattleRng& rng);

    // Serializacion (M1n-a, implementada en CcBattleSerialization.cpp).
    // Instantanea JSON compacta (esquema "cellzero.battle" v1) del estado completo, incluido el estado del RNG
    // externo. Lanza std::runtime_error si el RNG no es serializable. events no se incluye.
    std::string Serialize() const;
    // Crea una batalla nueva desde la instantanea (con data y RNG externos). Lanza std::runtime_error si el JSON,
    // la version, los datos o la validacion fallan; deja rng sin tocar si falla. allowDataMismatch es solo para
    // depuracion (omite la comprobacion de dataHash cuando CcData/M1n-b lo definan).
    static Battle Restore(const CcData& data, const std::string& json, IBattleRng& rng, bool allowDataMismatch = false);

    void Start();
    void ChooseMove(int side, int moveIndex);
    void ChooseSwitch(int side, int teamIndex);
    bool HasChosen(int side) const;
    bool BothChosen() const;
    // M1m: API multi-ranura
    bool ChooseMove(int side, int slot, int moveIndex, int targetSide = -1, int targetSlot = -1);
    bool ChooseSwitch(int side, int slot, int teamIndex);
    bool ChooseReplacement(int side, int slot, int teamIndex);
    bool ChooseShift(int side, int slot);
    bool HasChosen(int side, int slot) const;
    bool SideReady(int side) const;
    bool AllChosen() const;
    void Step();

    // Consulta
    BattleFormat GetFormat() const { return format; }
    BattleFormat Format() const { return format; }
    int ActivePerHalf() const { return activePerHalf; }
    const BattlePokemon* Active(int side, int slot) const; // nullptr si ranura vacia/fuera de rango
    const BattlePokemon& Get(int side) const { return Get(side, 0); }        // legacy singles
    const BattlePokemon& Get(int side, int slot) const;
    // Acceso mutable al activo (tras Start) para cargar estado guardado o preparar pruebas.
    BattlePokemon& Mutable(int side) { return Mutable(side, 0); }            // legacy singles
    BattlePokemon& Mutable(int side, int slot);
    int TeamSize(int side) const { return static_cast<int>(team[side].size()); }
    const BattlePokemon& TeamMember(int side, int idx) const { return team[side][idx]; }
    BattlePokemon& MutableTeamMember(int side, int idx) { return team[side][idx]; }
    int ActiveIndex(int side) const { return ActiveIndex(side, 0); }        // legacy singles
    int ActiveIndex(int side, int slot) const;
    int SlotOfTeamIndex(int side, int teamIndex) const;
    std::vector<int> BenchIndices(int side) const;
    bool NeedsReplacement(int side) const;
    bool NeedsReplacement(int side, int slot) const;
    // Validacion multi-ranura (misma tabla que validTargetLoc de Showdown)
    bool IsValidTarget(int side, int slot, int moveIndex, int targetSide, int targetSlot) const;
    bool IsValidMoveChoice(int side, int slot, int moveIndex, int targetSide, int targetSlot) const;
    bool IsValidSwitchChoice(int side, int slot, int teamIndex) const;
    bool IsValidShift(int side, int slot) const;
    bool IsValidTargetLoc(int side, int slot, int targetSide, int targetSlot, const std::string& targetType) const;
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
    // - trampas ("stealthrock","spikes","toxicspikes","stickyweb"): 0 ausente; capas (1..3 Spikes, 1..2 TSpikes, 1 resto).
    // - pantallas ("reflect","lightscreen","auroraveil"): 1 activa, 0 ausente.
    int SideLayers(int side, const std::string& id) const;
    // Turnos restantes de una pantalla (0 si no esta activa).
    int SideConditionTurnsLeft(int side, const std::string& id) const;
    // Pivote a mitad de turno: true si el bando `side` debe elegir cambio (selfSwitch) y aun no se ha reanudado.
    bool NeedsPivotSwitch(int side) const { return pivotPending && pivotSide == side; }
    // Pivote de Revival Blessing: el bando debe elegir un Pokemon DEBILITADO de la banca para revivirlo.
    bool NeedsRevivalChoice(int side) const { return pivotPending && pivotKind == "revival" && pivotSide == side; }
    // M1l-a: PS restantes del sustituto del activo (mismo que Get(side).subHp; -1 = sin sustituto).
    int SubstituteHp(int side) const { return team[side][active[side][0]].subHp; }
    int SubstituteHp(int side, int slot) const { return Get(side, slot).subHp; }
    // M1l-b/M1l-f: consulta de solo lectura de los volatiles nuevos (side 0/1; lado invalido = false/"".)
    // API legacy (slot 0) + API multi-ranura (side, slot); lado/ranura invalidos = false/""/0.
    // IsTrapped = regla completa de atrapamiento (trampa parcial M1l-b + volatil "trapped" persistente M1l-f
    // [Mean Look/Block/Spider Web/Jaw Lock/Spirit Shackle/Thousand Waves] + Octolock + No Retreat + Fairy Lock;
    // Ghost con tipos actuales/Tera inmune a todas).
    bool IsTrapped(int side) const { return IsTrapped(side, 0); }
    bool IsTrapped(int side, int slot) const;
    std::string BindingMove(int side) const { return BindingMove(side, 0); }
    std::string BindingMove(int side, int slot) const; // movimiento del volatil "trapped" activo (M1l-f; "" si no)
    int FairyLockTurns() const { return fairyLockTurns; } // turnos restantes del pseudo-clima Fairy Lock (0..2; M1l-f)
    bool IsSeeded(int side) const { return IsSeeded(side, 0); }
    bool IsSeeded(int side, int slot) const;        // Leech Seed
    bool IsCursed(int side) const { return IsCursed(side, 0); }
    bool IsCursed(int side, int slot) const;        // Curse Fantasma
    int PartialTrapTurns(int side) const { return PartialTrapTurns(side, 0); }
    int PartialTrapTurns(int side, int slot) const; // duracion restante de partiallytrapped (0 si no)
    std::string PartialTrapMove(int side) const { return PartialTrapMove(side, 0); }
    std::string PartialTrapMove(int side, int slot) const; // movimiento que aplico la trampa parcial ("" si no)
    bool IsTaunted(int side) const { return IsTaunted(side, 0); }
    bool IsTaunted(int side, int slot) const;       // Taunt activo
    int TauntTurns(int side) const { return TauntTurns(side, 0); }
    int TauntTurns(int side, int slot) const;       // duracion restante de Taunt (0 si no)
    bool IsEncored(int side) const { return IsEncored(side, 0); }
    bool IsEncored(int side, int slot) const;       // Encore activo
    int EncoreTurns(int side) const { return EncoreTurns(side, 0); }
    int EncoreTurns(int side, int slot) const;      // duracion restante de Encore (0 si no)
    std::string EncoredMove(int side) const { return EncoredMove(side, 0); }
    std::string EncoredMove(int side, int slot) const; // movimiento forzado por Encore ("" si no)
    bool IsDisabled(int side) const { return IsDisabled(side, 0); }
    bool IsDisabled(int side, int slot) const;      // Disable activo
    int DisableTurns(int side) const { return DisableTurns(side, 0); }
    int DisableTurns(int side, int slot) const;     // duracion restante de Disable (0 si no)
    std::string DisabledMove(int side) const { return DisabledMove(side, 0); }
    std::string DisabledMove(int side, int slot) const; // movimiento deshabilitado por Disable ("" si no)
    bool HasTorment(int side) const { return HasTorment(side, 0); }
    bool HasTorment(int side, int slot) const;      // Torment activo
    bool HasImprison(int side) const { return HasImprison(side, 0); }
    bool HasImprison(int side, int slot) const;     // Imprison activo
    int PerishTurns(int side) const { return PerishTurns(side, 0); }
    int PerishTurns(int side, int slot) const;      // duracion restante de Perish Song (0 si no; 4 al aplicar, 3/2/1 en residuales)
    int YawnTurns(int side) const { return YawnTurns(side, 0); }
    int YawnTurns(int side, int slot) const;        // duracion restante de Yawn (0 si no; 2 al aplicar)
    bool HasDestinyBond(int side) const { return HasDestinyBond(side, 0); }
    bool HasDestinyBond(int side, int slot) const;  // Destiny Bond activo
    const std::vector<Event>& Events() const { return events; }
    const Event* FindEvent(EventType type) const;
    const Event* FindEvent(EventType type, int side, int slot) const;

    // --- M1k: Mega/Primal/Ultra, Tera, Z-movimientos y Dynamax/G-Max ---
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
    // M1m: variantes por ranura
    bool SetMegaChoice(int side, int slot, bool on = true);
    bool SetZMoveChoice(int side, int slot, bool on = true);
    bool SetTeraChoice(int side, int slot, const std::string& typeId);
    bool SetDynamaxChoice(int side, int slot, bool on = true);
    void ClearGimmickChoices(int side); // pending = {} (y banderas de la eleccion)
    // Estado de solo lectura
    bool MegaUsed(int side) const { return side >= 0 && side <= 1 && megaUsed[side]; }
    bool DynamaxUsed(int side) const { return side >= 0 && side <= 1 && dynamaxUsed[side]; }
    bool TeraUsed(int side) const { return side >= 0 && side <= 1 && teraUsed[side]; }
    bool ZMoveUsed(int side) const { return side >= 0 && side <= 1 && zMoveUsed[side]; }
    bool IsDynamaxed(int side) const { return side >= 0 && side <= 1 && Get(side, 0).dynamaxed; }
    bool IsTerastallized(int side) const { return side >= 0 && side <= 1 && Get(side, 0).terastallized; }
    int DynamaxTurnsLeft(int side) const { if (side < 0 || side > 1) return 0; const auto& p = Get(side, 0); return p.dynamaxed ? 3 - p.dynamaxTurns : 0; }
    bool IsDynamaxed(int side, int slot) const { return side >= 0 && side <= 1 && slot >= 0 && slot < activePerHalf && Get(side, slot).dynamaxed; }
    bool IsTerastallized(int side, int slot) const { return side >= 0 && side <= 1 && slot >= 0 && slot < activePerHalf && Get(side, slot).terastallized; }
    int DynamaxTurnsLeft(int side, int slot) const { if (side < 0 || side > 1 || slot < 0 || slot >= activePerHalf) return 0; const auto& p = Get(side, slot); return p.dynamaxed ? 3 - p.dynamaxTurns : 0; }

private:
    enum class ChoiceKind : uint8_t { None = 0, Move, Switch, Shift };
    struct GimmickChoice {
        bool mega = false;
        bool zmove = false;
        bool tera = false;
        bool dynamax = false;
        std::string teraType; // "" => usar BattlePokemon.teraType
    };
    struct Choice {
        ChoiceKind kind = ChoiceKind::None;
        int index = -1;
        // M1m: objetivo explicito (solo elecciones normales; -1 = sin objetivo explicito)
        int targetSide = -1;
        int targetSlot = -1;
        // copia de pendingGimmick[side][slot] en el momento de ChooseMove
        bool mega = false;
        bool zmove = false;
        bool tera = false;
        bool dynamax = false;
        std::string teraType;
    };
    struct QueuedAction {
        int side = 0;
        int teamIndex = -1;   // identidad estable del Pokemon en team[side]
        ChoiceKind kind = ChoiceKind::Move; // Move, Switch o Shift
        int moveIndex = -1;   // Move: indice 0..3; Switch: teamIndex entrante
        int targetLoc = 0;    // loc relativa (signo por bando) resuelta al construir la cola
        int originalTargetSide = -1;
        int originalTargetTeam = -1;
        int priorityTenths = 0;
        int fractional = 0;
        int speed = 0;
        int order = 200;
        int seq = 0;
        ActiveMove am;        // movimiento activo (Z/Max/Tera) para acciones Move
    };
    struct PendingMove {
        int side = -1;
        int slot = 0;
        int index = -1;
        ActiveMove am;
    };

    void Emit(Event e);
    bool AnyAlive(int side) const;
    const BattlePokemon* MonPtr(SlotRef s) const;
    BattlePokemon* MutableMonPtr(SlotRef s);
    const BattlePokemon& MonAt(SlotRef s) const { return team[s.side][active[s.side][s.slot]]; }
    BattlePokemon& MonAt(SlotRef s) { return team[s.side][active[s.side][s.slot]]; }
    bool IsValidMoveChoice(int side, int moveIndex) const;
    // forced = true para reemplazos y pivotes (no los bloquea trapped); false = cambio voluntario (respeta trapped).
    bool IsValidSwitchChoice(int side, int teamIndex, bool forced = false) const;
    bool IsValidSwitchChoiceSlot(int side, int slot, int teamIndex, bool forced = false) const;
    bool IsValidChoice(int side, const Choice& c, bool forced = false) const;
    bool IsValidChoiceSlot(int side, int slot, const Choice& c, bool forced = false) const;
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
    void SwitchIn(int side, int teamIndex, bool runEntryAbility = true, bool runHazards = true, bool runUpdate = true,
                  const std::string& fromMove = "", const std::string& copyKind = "");
    void SwitchInSlot(int side, int slot, int teamIndex, bool runEntryAbility = true, bool runHazards = true, bool runUpdate = true,
                      const std::string& fromMove = "", const std::string& copyKind = "");
    void ApplyEntrySlotCondition(int side); // slotCondition Healing Wish/Lunar Dance al entrar (antes de trampas)
    void ApplyEntrySlotCondition(SlotRef s);
    // called = movimiento llamado por Sleep Talk (sin BeforeMove, sin PP, sin choice/Metronome; MoveUsed text = calledFrom).
    void ResolveAction(int side, int moveIndex, const ActiveMove& am, bool called = false, const std::string& calledFrom = "");
    void ResolveActionSlot(SlotRef user, SlotRef target, int moveIndex, const ActiveMove& am, bool called = false, const std::string& calledFrom = "");
    void ResolveForceSwitches(); // dragIn de los activos con forceSwitchFlag (phazing) al final de una accion
    void DragIn(int side);       // arrastra un Pokemon vivo aleatorio de la banca (Random(n)) y lo cambia
    void DragInSlot(SlotRef s);
    bool ApplyStatus(int targetSide, Status st, bool quiet = false, int sourceSide = -1,
                     const std::string& effectId = "", const std::string& effectKind = "move");
    bool ApplyStatus(SlotRef target, Status st, bool quiet = false, SlotRef source = {}, bool secondary = false,
                     const std::string& effectId = "", const std::string& effectKind = "move");
    bool ApplyStatus(SlotRef target, Status st, bool quiet, SlotRef source,
                     const std::string& effectId, const std::string& effectKind = "move");
    bool ApplyBoosts(int targetSide, const std::map<std::string, int>& boosts, const std::string& moveId, int sourceSide);
    bool ApplyBoosts(SlotRef target, const std::map<std::string, int>& boosts, const std::string& moveId, SlotRef source, bool secondary = false);
    bool ApplyVolatileConfusion(int targetSide, bool allowLum = true);
    bool ApplyVolatileConfusion(SlotRef target, bool allowLum = true);
    void ApplySubstituteDamage(int attackerSide, int targetSide, const MoveData& mv, int dmg);
    void ApplySubstituteDamage(SlotRef attacker, SlotRef target, const MoveData& mv, int dmg);
    bool RunSpinCleanup(int side, const std::string& moveId);
    bool RunSpinCleanup(SlotRef user, const std::string& moveId);
    // M1l-f: helpers de trapping/soporte (legacy slot 0 + sobrecargas multi-ranura)
    bool AddBoundTrap(int targetSide, int sourceSide, const std::string& moveId);
    bool AddBoundTrap(SlotRef target, SlotRef source, const std::string& moveId);
    void ReleaseBoundTrapsFrom(int sourceSide, int sourceTeam);
    bool CanSourceTrap(int targetSide, int sourceSide, int sourceTeam) const;
    bool CanSourceTrap(SlotRef target, int sourceSide, int sourceTeam) const;
    void TryGastroAcid(int attackerSide, int targetSide);
    void TryGastroAcid(SlotRef attacker, SlotRef target);
    void EatBerryOn(int side, const std::string& itemId, const std::string& moveId);
    void EatBerryOn(SlotRef s, const std::string& itemId, const std::string& moveId);
    void ApplyAfterSubDamageHooks(int attackerSide, int targetSide, const MoveData& mv);
    void ApplyAfterSubDamageHooks(SlotRef attacker, SlotRef target, const MoveData& mv);
    void NoteFaint(int side) { if (side >= 0 && side <= 1) faintedThisTurn[side] = true; }
    void ApplyLifeOrbRecoil(int side);
    void ApplyLifeOrbRecoil(SlotRef user);
    void ApplyEndOfTurn();
    void HealerResidual(SlotRef user);
    void ApplyIntimidate(int side);
    void ApplyIntimidate(SlotRef user);
    void ApplyEntryAbility(int side);  // clima/terreno de habilidad al entrar + Intimidate + entrada L1
    void ApplyEntryAbility(SlotRef s);
    void ApplyEntryHazards(int side);  // trampas del lado al entrar el activo
    void ApplyEntryHazards(SlotRef s);
    bool SetWeather(Weather w, int duration, int sourceSide, const std::string& moveId = "");
    void WeatherAbilityTick(int side); // onWeather de habilidades (Dry Skin, Rain Dish, Ice Body, Solar Power)
    void WeatherAbilityTick(SlotRef s);
    int IndirectDamage(int side, int amount, const std::string& source, bool checkWinner = true);
    int IndirectDamage(SlotRef target, int amount, const std::string& source, bool checkWinner = true);
    int ResidualConditionDamage(int side, int amount, const std::string& source, const std::string& moveId, int otherSide);
    int ResidualConditionDamage(SlotRef target, int amount, const std::string& source, const std::string& moveId, int otherSide, int otherSlot = -1);
    int HealMon(int side, int amount, const std::string& source);
    int HealMon(SlotRef target, int amount, const std::string& source);
    Weather EffectiveWeather() const;          // clima efectivo (None si Air Lock/Cloud Nine activo)
    bool OpponentUnnerve(int side) const;      // algun activo vivo rival tiene Unnerve (no puede comer bayas)
    void OnAnyFaint(int faintedSide);          // onAnyFaint de habilidades activas (Soul-Heart)
    void OnSourceAfterFaint(int sourceSide);   // onSourceAfterFaint: Moxie/Chilling Neigh/Grim Neigh/Beast Boost
    void OnSourceAfterFaint(SlotRef source);
    void ApplyOpportunist(int side);           // onAnyAfterMove/onResidual de Opportunist
    void ApplyOpportunist(SlotRef s);
    void ResetAbilityState(int side);          // limpia estado volatil ligado a la habilidad al cambiarla
    void ResetAbilityState(SlotRef s);
    bool ApplySideCondition(int targetSide, const std::string& cond, int userSide, const std::string& moveId);
    bool ApplySideCondition(int targetSide, const std::string& cond, SlotRef user, const std::string& moveId);
    bool RemoveSideCondition(int side, const std::string& cond, const std::string& moveId);
    bool RemoveAllHazards(int side, const std::string& moveId); // orden Spikes, TSpikes, Stealth Rock, Sticky Web
    bool RemoveScreens(int side, const std::string& moveId);    // Reflect, Light Screen, Aurora Veil (orden Showdown)
    bool SetTerrain(Terrain t, int duration, int sourceSide, const std::string& moveId = "");
    bool ClearTerrain(const std::string& moveId = "");
    void ApplyTerrainSeeds();      // onTerrainChange: semillas de los activos que coincidan con el terreno (por velocidad)
    void ApplyEntrySeed(int side); // onStart (prioridad -1) al entrar
    void ApplyEntrySeed(SlotRef s);
    void TryUseSeed(int side);     // consume la semilla del activo si el terreno coincide y sube Def/SpD +1
    void TryUseSeed(SlotRef s);
    bool AnyAliveBench(int side) const;
    void FinishTurn(); // residual + limpieza + TurnEnd (se reutiliza al reanudar un pivote)
    void RunUpdate();  // eachEvent("Update") de Showdown: handlers de objeto de ambos activos en orden de velocidad
    void ApplySwitchInItems(); // onAnySwitchIn: White Herb (prioridad -2) y Mirror Herb (-3)
    void ApplyAfterMoveItems(); // onAnyAfterMove: White Herb y Mirror Herb
    bool ApplyWhiteHerb(int side);
    bool ApplyWhiteHerb(SlotRef s);
    bool ApplyMirrorHerb(int side);
    bool ApplyMirrorHerb(SlotRef s);
    bool ConsumeUseItem(int side, const std::string& itemId, const std::map<std::string, int>& boosts);
    bool ConsumeUseItem(SlotRef s, const std::string& itemId, const std::map<std::string, int>& boosts);
    // M1l-d: helpers por ranura (y wrappers legacy slot 0 en cpp).
    void RecordFoeDamage(int targetSide, const MoveData& mv, int dealt);
    void RecordFoeDamage(SlotRef target, const MoveData& mv, int dealt); // Counter/Mirror Coat/Metal Burst/Comeuppance
    void AddStockpile(int side) { AddStockpile(SlotRef{side, 0}); }
    void AddStockpile(SlotRef target);
    void RemoveStockpile(int side, const std::string& moveId = "stockpile") { RemoveStockpile(SlotRef{side, 0}, moveId); }
    void RemoveStockpile(SlotRef target, const std::string& moveId = "stockpile");
    void EatFlingBerry(int targetSide, int sourceSide, const std::string& itemId);
    void EatFlingBerry(SlotRef target, SlotRef source, const std::string& itemId);
    void CheckWinner();
    bool IsGrounded(const BattlePokemon& p) const; // usa tipos actuales (Tera) y Levitate
    bool PowderImmune(const BattlePokemon& p) const;
    SlotRef FindAllyAbilityHolder(SlotRef s, const char* ability, bool includeSelf) const;
    bool HasLivingAllyAbility(SlotRef s, const char* ability, const char* alsoAbility = nullptr) const;
    MultiCalcContext BuildMultiCalcContext(SlotRef user, SlotRef target, bool spreadHit);
    bool BeforeMoveChecksMulti(SlotRef user, SlotRef primaryTarget, int idx, ActiveMove& am, int& magnitudeBp, bool external, const MoveData* overrideMove);
    void ExecuteSpreadDamage(SlotRef user, int idx, ActiveMove am, int magnitudeBp, std::vector<SlotRef> targets, bool spreadHit, bool smartTargetActive, bool external);
    void ExecuteMultiStatus(SlotRef user, int idx, ActiveMove am, int magnitudeBp, std::vector<SlotRef> targets, bool spreadHit, bool external);
    void ResolveQueuedMove(const QueuedAction& a, bool external = false, const MoveData* overrideMove = nullptr, const ActiveMove* overrideAm = nullptr);
    void RunDancer(SlotRef user, const MoveData& mv, SlotRef primaryTarget, bool didSomething);
    void StepMulti();
    void StepReplacementMulti();
    void StepMultiNormal();
    void RunQueuedActionsMulti();
    void SortQueue(std::vector<QueuedAction>& q);
    void RecomputeAndSortQueue();
    void CheckAutoCenter();
    // M1n-a: serializacion (CcBattleSerialization.cpp) + ganchos multi-ranura.
    Json CollectBattleState() const; // inventario JSON de Battle/SideConds/RNG (CcBattleSerialization.cpp)
    void ApplyBattleState(const Json& root, bool allowDataMismatch);
    void LoadFromSave(const Json& root, bool allowDataMismatch = false);

    // M1k: helpers de gimmicks
    bool RunMegaOrUltra(int side);
    bool RunMegaOrUltra(SlotRef s);
    bool RunPrimalIfAny(int side);
    bool RunPrimalIfAny(SlotRef s);
    void StartDynamax(int side);
    void StartDynamax(SlotRef s);
    void EndDynamax(int side);
    void EndDynamax(SlotRef s);
    bool RunTerastallize(int side, const std::string& typeId);
    bool RunTerastallize(SlotRef s, const std::string& typeId);
    void RunZPower(int side, const ActiveMove& am);
    void RunZPower(SlotRef s, const ActiveMove& am);
    void ApplyMaxEffects(int side, const ActiveMove& am, int hitsDone);
    void ApplyMaxEffects(SlotRef user, SlotRef target, const ActiveMove& am, int hitsDone);
    ActiveMove BuildActiveMove(int side, const Choice& c, int moveIndex) const;
    ActiveMove BuildActiveMove(int side, int slot, const Choice& c, int moveIndex) const;
    void ApplyHealReplacement(int side);
    void ApplyHealReplacement(SlotRef s);
    void SyncTailwindFlags(int side);
    static bool IsValidTeraType(const std::string& type);

    struct SideConds {
        int stealthrock = 0;
        int spikes = 0;
        int toxicspikes = 0;
        int stickyweb = 0;
        int reflectTurns = 0;
        int lightScreenTurns = 0;
        int auroraVeilTurns = 0;
        // M1k
        int gmaxwildfire = 0, gmaxvinelash = 0, gmaxcannonade = 0, gmaxvolcalith = 0; // turnos restantes (0..4)
        bool gmaxsteelsurge = false;
        bool healreplacement = false;
        int tailwindTurns = 0;
        bool matBlock = false; // M1l-e: sideCondition matblock (dura el turno en que se usa)
        std::vector<std::string> order; // orden de creacion (Showdown aplica las trampas al entrar en este orden)
    };

    const CcData& data;
    std::vector<BattlePokemon> team[2];
    BattleFormat format = cc::Format::Singles;
    int activePerHalf = 1;
    std::array<int, kMaxActive> active[2] = {{0, -1, -1}, {0, -1, -1}}; // teamIndex por ranura; -1 = vacia (slot 0 = 0 pre-Start legacy)
    std::vector<int> partyOrder[2]; // orden de side.pokemon de Showdown (el activo en [0]; se intercambia al cambiar) para Beat Up
    std::array<std::array<Choice, kMaxActive>, 2> chosen{};
    std::array<std::array<bool, kMaxActive>, 2> replacementDone{};
    std::array<std::array<GimmickChoice, kMaxActive>, 2> pendingGimmick{};
    IBattleRng& rng;
    int turnCount = 0;
    int winner = -1;
    Weather weather = Weather::None;
    int weatherTurns = 0;
    int extremeWeatherSource = -1; // bando cuyo Pokemon mantiene un clima extremo (Desolate Land/Primordial Sea/Delta Stream); -1 = ninguno
    Terrain terrain = Terrain::None;
    int terrainTurns = 0;
    SideConds sides[2];
    // M1k: cupos por bando y batalla
    bool megaUsed[2] = {false, false};
    bool dynamaxUsed[2] = {false, false};
    bool teraUsed[2] = {false, false};
    bool zMoveUsed[2] = {false, false};
    // Estado de turno compartido:
    bool pendingMove[2][kMaxActive] = {{false, false, false}, {false, false, false}}; // queue.willMove por ranura
    int pendingMoveIdx[2][kMaxActive] = {{-1, -1, -1}, {-1, -1, -1}}; // M1l-e: ranura de movimiento pendiente por accion
    int turnMoveResult[2][kMaxActive] = {{0, 0, 0}, {0, 0, 0}}; // 0 sin definir, 1 exito, 2 fallo, 3 NOT_FAIL
    bool actionSelfSwitch = false;        // el ultimo ResolveAction pidio autoconmutacion (selfSwitch)
    int actionSelfSwitchSide = -1;
    int actionSelfSwitchSlot = 0;
    std::string actionSelfSwitchKind;     // M1l-e: "true", "copyvolatile" (Baton Pass), "shedtail" (Shed Tail), "revival"
    std::string actionSelfSwitchMoveId;   // M1l-e: movimiento causa para Switched.moveId ([from])
    bool pivotPending = false;            // turno pausado esperando ChooseSwitch del bando que pivota
    int pivotSide = -1;
    int pivotSlot = 0;
    std::string pivotKind;                // M1l-e: modo del pivote pendiente ("true", "copyvolatile", "shedtail", "revival")
    std::string pivotMoveId;              // M1l-e: movimiento causa del pivote pendiente
    std::vector<PendingMove> pivotRemaining; // movimientos pendientes tras el pivote (con su ActiveMove)
    std::vector<QueuedAction> queue;      // multi: cola de acciones pendientes del turno (sin la actual)
    std::vector<QueuedAction> pivotQueue; // multi: cola pendiente tras autoconmutacion
    // Condiciones de ranura (slotCondition) por lado y ranura (Wish/Healing Wish/Lunar Dance; singles usa slot 0).
    struct WishSlot {
        bool active = false;
        int heal = 0;          // floor(maxPS del usuario / 2) (Showdown guarda maxhp/2 y heal trunca)
        int startingTurn = 0;  // turnCount % 256 del turno de uso (getOverflowedTurnCount de Showdown)
        std::string wisher;    // speciesId del usuario que lo lanzo (informativo)
    };
    WishSlot wishSlot[2][kMaxActive];
    bool healingWishSlot[2][kMaxActive] = {{false, false, false}, {false, false, false}};
    bool lunarDanceSlot[2][kMaxActive] = {{false, false, false}, {false, false, false}};
    // Orden de insercion de slotConditions onSwitchIn de Showdown por bando/ranura: "healingwish", "lunardance",
    // "healreplacement" (Z-Parting Shot/Z-Memento). Determina cual se ejecuta primero al entrar.
    std::vector<std::string> slotConditionOrder[2][kMaxActive];
    bool queueWillAct = true;             // M1l-e: hay acciones de movimiento restantes tras la actual (Mat Block)
    // M1l-f: pseudo-clima Fairy Lock (duracion 2, sin onEnd) y faints por turno para Retaliate
    int fairyLockTurns = 0;
    bool faintedThisTurn[2] = {false, false};
    bool faintedLastTurn[2] = {false, false};
    std::vector<Event> events;
    // Contexto para rellenar slot/otherSlot de eventos generados por codigo single-target heredado:
    SlotRef evActor{-1, -1};
    SlotRef evTarget{-1, -1};
    bool evHasContext = false;
    bool resolvingExternal = false;
    int effectOrderCounter = 0;
};

} // namespace cc
