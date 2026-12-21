#pragma once

// Motor de combate CellZeroCore v0 (M1a): estadisticas Gen 9, tipos, dano y turnos
// individuales basicos (movimientos daninos, estados y boosts; sin habilidades/objetos/clima).

#include "CcData.h"

#include <array>
#include <cstdint>
#include <deque>
#include <string>
#include <vector>

namespace cc {

enum class Status : uint8_t { None = 0, Burn, Paralysis, Poison, BadlyPoisoned };

const char* StatusCode(Status s);            // "brn","par","psn","tox" o "" si None
Status StatusFromCode(const std::string& code); // desconocido -> None

// Indices de stat (mismo orden que stats[]/boosts[]/iv[]/ev[])
enum StatIndex { StatHp = 0, StatAtk = 1, StatDef = 2, StatSpa = 3, StatSpd = 4, StatSpe = 5, StatCount = 6 };
const char* StatName(int statIdx);              // "hp","atk","def","spa","spd","spe"
int StatIndexFromName(const std::string& name); // -1 si no existe

struct BattlePokemon {
    std::string speciesId;
    int level = 50;
    std::string natureId; // "" = neutra
    std::array<std::string, 4> moveIds;
    std::array<int, 6> iv{31, 31, 31, 31, 31, 31};
    std::array<int, 6> ev{0, 0, 0, 0, 0, 0};

    // Estado: lo inicializa Battle::Start (stats/hp/pp/boosts/estado). Tras Start, Battle::Mutable(side)
    // permite fijar estado/PS para cargar una partida o preparar casos de prueba.
    int stats[StatCount] = {0, 0, 0, 0, 0, 0};
    int hp = 0;
    int pp[4] = {0, 0, 0, 0};
    Status status = Status::None;
    int statusCounter = 0; // contador de toxico
    int boosts[StatCount] = {0, 0, 0, 0, 0, 0};
    bool fainted = false;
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
    bool Empty() const { return queue.empty(); }
    size_t Remaining() const { return queue.size(); }

private:
    std::deque<int> queue;
};

// --- Calculos ---
int CalcBattleStat(const CcData& data, const SpeciesData& sp, int statIdx, int level, int iv, int ev,
                   const std::string& natureId);
void InitBattlePokemon(const CcData& data, BattlePokemon& p);
double TypeEffectiveness(const CcData& data, const std::string& moveType, const std::vector<std::string>& defTypes);
// stat efectivo con boosts (y paralisis a la mitad en velocidad)
int BoostedStat(const CcData& data, const BattlePokemon& p, int statIdx);
// Modificador de Showdown: (value * mod4096 + 2047) / 4096 (mitad hacia abajo)
int ModifyDamage(int value, int mod4096);
// Dano de un golpe con critico y tirada (0..15) fijados; 0 si inmunidad de tipo.
int CalcDamage(const CcData& data, const BattlePokemon& attacker, const BattlePokemon& defender,
               const MoveData& move, bool crit, int roll);

enum class EventType {
    MoveUsed, Miss, Crit, Effectiveness, Damage, StatusApplied, Boost, BoostFailed,
    StatusDamage, Faint, Winner, TurnEnd, Failed,
};

struct Event {
    EventType type = EventType::Failed;
    int side = -1;      // bando afectado (0/1)
    int otherSide = -1;
    std::string moveId;
    int value = 0;
    double mult = 1.0;
    Status status = Status::None;
    std::string stat;
    std::string text;
};

class Battle {
public:
    Battle(const CcData& data, BattlePokemon p1, BattlePokemon p2, IBattleRng& rng);
    void Start();
    void ChooseMove(int side, int moveIndex);
    bool BothChosen() const;
    void Step(); // resuelve el turno (los dos movimientos, residuos y fin de turno)
    const BattlePokemon& Get(int side) const { return pokemon[side]; }
    // Acceso mutable tras Start para cargar estado guardado o preparar pruebas (no usar a mitad de turno).
    BattlePokemon& Mutable(int side) { return pokemon[side]; }
    int TurnCount() const { return turnCount; }
    int Winner() const { return winner; } // -1 sin ganador
    const std::vector<Event>& Events() const { return events; }
    const Event* FindEvent(EventType type) const;

private:
    void Emit(Event e) { events.push_back(std::move(e)); }
    void ResolveAction(int side, int moveIndex);
    bool ApplyStatus(int targetSide, Status st);
    void ApplyEndOfTurn();
    void CheckWinner();

    const CcData& data;
    BattlePokemon pokemon[2];
    int chosenMove[2] = {-1, -1};
    IBattleRng& rng;
    int turnCount = 0;
    int winner = -1;
    std::vector<Event> events;
};

} // namespace cc
