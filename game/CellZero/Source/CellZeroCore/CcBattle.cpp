#include "CcBattle.h"

#include <algorithm>

namespace cc {

const char* StatusCode(Status s) {
    switch (s) {
        case Status::Burn: return "brn";
        case Status::Paralysis: return "par";
        case Status::Poison: return "psn";
        case Status::BadlyPoisoned: return "tox";
        default: return "";
    }
}

Status StatusFromCode(const std::string& code) {
    if (code == "brn") return Status::Burn;
    if (code == "par") return Status::Paralysis;
    if (code == "psn") return Status::Poison;
    if (code == "tox") return Status::BadlyPoisoned;
    return Status::None;
}

const char* StatName(int statIdx) {
    static const char* names[StatCount] = {"hp", "atk", "def", "spa", "spd", "spe"};
    return (statIdx >= 0 && statIdx < StatCount) ? names[statIdx] : "";
}

int StatIndexFromName(const std::string& name) {
    for (int i = 0; i < StatCount; ++i) {
        if (name == StatName(i)) return i;
    }
    return -1;
}

// --- RNG ---

Prng::Prng(uint64_t seed) : state(seed ? seed : 0x9E3779B97F4A7C15ull) {}

uint32_t Prng::Next() {
    state ^= state >> 12;
    state ^= state << 25;
    state ^= state >> 27;
    return static_cast<uint32_t>((state * 2685821657736338717ull) >> 32);
}

int Prng::Random(int from, int to) {
    const uint32_t r = Next();
    if (to < 0) {
        if (from <= 1) return 0;
        return static_cast<int>(r % static_cast<uint32_t>(from));
    }
    if (to <= from) return from;
    return from + static_cast<int>(r % static_cast<uint32_t>(to - from));
}

ScriptedRng::ScriptedRng(std::vector<int> values) : queue(values.begin(), values.end()) {}

int ScriptedRng::Random(int from, int to) {
    int raw = 0;
    if (!queue.empty()) {
        raw = queue.front();
        queue.pop_front();
    }
    if (to < 0) {
        if (from <= 1) return 0;
        int v = raw % from;
        return v < 0 ? v + from : v;
    }
    if (to <= from) return from;
    const int span = to - from;
    int v = raw % span;
    if (v < 0) v += span;
    return from + v;
}

// --- Estadisticas ---

int CalcBattleStat(const CcData& data, const SpeciesData& sp, int statIdx, int level, int iv, int ev,
                   const std::string& natureId) {
    const StatBlock& b = sp.baseStats;
    int base = 0;
    switch (statIdx) {
        case StatHp: base = b.hp; break;
        case StatAtk: base = b.atk; break;
        case StatDef: base = b.def; break;
        case StatSpa: base = b.spa; break;
        case StatSpd: base = b.spd; break;
        case StatSpe: base = b.spe; break;
        default: return 0;
    }
    if (statIdx == StatHp) {
        return ((2 * base + iv + ev / 4) * level) / 100 + level + 10;
    }
    int v = ((2 * base + iv + ev / 4) * level) / 100 + 5;
    if (const NatureData* nat = data.Nature(natureId)) {
        const std::string name = StatName(statIdx);
        if (nat->plus == name) v = v * 11 / 10;
        else if (nat->minus == name) v = v * 9 / 10;
    }
    return v;
}

void InitBattlePokemon(const CcData& data, BattlePokemon& p) {
    const SpeciesData& sp = data.Species(p.speciesId);
    for (int i = 0; i < StatCount; ++i) {
        p.stats[i] = CalcBattleStat(data, sp, i, p.level, p.iv[i], p.ev[i], p.natureId);
        p.boosts[i] = 0;
    }
    p.hp = p.stats[StatHp];
    p.fainted = false;
    p.status = Status::None;
    p.statusCounter = 0;
    for (int i = 0; i < 4; ++i) {
        p.pp[i] = p.moveIds[i].empty() ? 0 : data.Move(p.moveIds[i]).pp;
    }
}

double TypeEffectiveness(const CcData& data, const std::string& moveType, const std::vector<std::string>& defTypes) {
    double eff = 1.0;
    for (const std::string& dt : defTypes) {
        const TypeData& td = data.Type(dt);
        auto it = td.damageTaken.find(moveType);
        if (it != td.damageTaken.end()) eff *= it->second;
    }
    return eff;
}

int BoostedStat(const CcData&, const BattlePokemon& p, int statIdx) {
    if (statIdx < 0 || statIdx >= StatCount) return 0;
    if (statIdx <= StatHp) return p.stats[statIdx];
    int v = p.stats[statIdx];
    const int stage = p.boosts[statIdx];
    if (stage >= 0) v = v * (2 + stage) / 2;
    else v = v * 2 / (2 - stage);
    // Como Showdown: primero las etapas y despues la paralisis (x0.5 truncado)
    if (statIdx == StatSpe && p.status == Status::Paralysis) v = (v * 50) / 100;
    return v;
}

int ModifyDamage(int value, int mod4096) {
    return (value * mod4096 + 2047) / 4096;
}

int CalcDamage(const CcData& data, const BattlePokemon& attacker, const BattlePokemon& defender,
               const MoveData& move, bool crit, int roll) {
    if (!move.IsDamaging()) return 0;
    const bool physical = (move.category == "Physical");
    int A = BoostedStat(data, attacker, physical ? StatAtk : StatSpa);
    int D = BoostedStat(data, defender, physical ? StatDef : StatSpd);
    if (A < 1) A = 1;
    if (D < 1) D = 1;

    const long long level = attacker.level;
    long long base = ((2 * level / 5 + 2) * move.basePower * A) / D;
    base = base / 50 + 2;
    int dmg = static_cast<int>(base);

    if (crit) dmg = ModifyDamage(dmg, 6144); // Gen 9: critico x1.5
    dmg = dmg * (100 - roll) / 100;          // randomizer 85..100 %

    const SpeciesData& attSp = data.Species(attacker.speciesId);
    const bool stab = std::find(attSp.types.begin(), attSp.types.end(), move.type) != attSp.types.end();
    if (stab) dmg = ModifyDamage(dmg, 6144);

    const SpeciesData& defSp = data.Species(defender.speciesId);
    // Tipo por cada tipo del defensor: x2 multiplica; x0.5 divide truncando (doble resistencia = dos /2, como Showdown)
    for (const std::string& dt : defSp.types) {
        const TypeData& td = data.Type(dt);
        auto it = td.damageTaken.find(move.type);
        const double m = (it != td.damageTaken.end()) ? it->second : 1.0;
        if (m <= 0.0) return 0;
        if (m >= 1.5) dmg *= 2;
        else if (m < 1.0) dmg /= 2;
    }

    if (physical && attacker.status == Status::Burn) dmg = ModifyDamage(dmg, 2048); // quemadura

    return dmg < 1 ? 1 : dmg;
}

// --- Battle ---

Battle::Battle(const CcData& d, BattlePokemon p1, BattlePokemon p2, IBattleRng& r) : data(d), rng(r) {
    pokemon[0] = std::move(p1);
    pokemon[1] = std::move(p2);
}

void Battle::Start() {
    InitBattlePokemon(data, pokemon[0]);
    InitBattlePokemon(data, pokemon[1]);
    chosenMove[0] = chosenMove[1] = -1;
    turnCount = 0;
    winner = -1;
    events.clear();
}

void Battle::ChooseMove(int side, int moveIndex) {
    if (side < 0 || side > 1) return;
    chosenMove[side] = moveIndex;
}

bool Battle::BothChosen() const { return chosenMove[0] >= 0 && chosenMove[1] >= 0; }

const Event* Battle::FindEvent(EventType type) const {
    for (const Event& e : events) {
        if (e.type == type) return &e;
    }
    return nullptr;
}

void Battle::CheckWinner() {
    if (winner >= 0) return;
    const bool f0 = pokemon[0].fainted;
    const bool f1 = pokemon[1].fainted;
    if (!f0 && !f1) return;
    if (f0 && f1) {
        winner = -1; // empate raro; no se decide
        return;
    }
    winner = f0 ? 1 : 0;
    Event w;
    w.type = EventType::Winner;
    w.side = winner;
    Emit(w);
}

bool Battle::ApplyStatus(int targetSide, Status st) {
    BattlePokemon& p = pokemon[targetSide];
    if (p.fainted || st == Status::None) return false;
    if (p.status != Status::None) {
        Event e;
        e.type = EventType::Failed;
        e.side = targetSide;
        e.text = "already";
        Emit(e);
        return false;
    }
    const SpeciesData& sp = data.Species(p.speciesId);
    const auto has = [&sp](const char* t) {
        return std::find(sp.types.begin(), sp.types.end(), t) != sp.types.end();
    };
    bool immune = false;
    switch (st) {
        case Status::Burn: immune = has("fire"); break;
        case Status::Paralysis: immune = has("electric"); break;
        case Status::Poison:
        case Status::BadlyPoisoned: immune = has("poison") || has("steel"); break;
        default: break;
    }
    if (immune) {
        Event e;
        e.type = EventType::Failed;
        e.side = targetSide;
        e.text = "statusimmune";
        Emit(e);
        return false;
    }
    p.status = st;
    p.statusCounter = (st == Status::BadlyPoisoned) ? 1 : 0;
    Event e;
    e.type = EventType::StatusApplied;
    e.side = targetSide;
    e.status = st;
    Emit(e);
    return true;
}

namespace {

// Objetivo del movimiento en individuales: bando objetivo (usuario o rival) o -1 si no tiene objetivo.
int ResolveTargetSide(const std::string& target, int userSide) {
    if (target == "self" || target == "allies" || target == "allyTeam" || target == "adjacentAllyOrSelf") {
        return userSide;
    }
    if (target == "adjacentAlly") return -1;
    return 1 - userSide;
}

bool IgnoresTypeImmunity(const MoveData& mv, const std::vector<std::string>& defTypes) {
    if (mv.ignoreImmunity) return true;
    for (const std::string& t : defTypes) {
        if (std::find(mv.ignoreImmunityTypes.begin(), mv.ignoreImmunityTypes.end(), t) != mv.ignoreImmunityTypes.end()) {
            return true;
        }
    }
    return false;
}

} // namespace

void Battle::ResolveAction(int side, int idx) {
    if (winner >= 0) return;
    BattlePokemon& att = pokemon[side];
    if (att.fainted) return;
    if (idx < 0 || idx >= 4 || att.moveIds[idx].empty()) return;
    const MoveData& mv = data.Move(att.moveIds[idx]);
    const int foe = 1 - side;
    BattlePokemon& def = pokemon[foe];

    // Paralisis: 25 % de no atacar (random(4) < 1, como Showdown)
    if (att.status == Status::Paralysis && rng.RandomChance(1, 4)) {
        Event e;
        e.type = EventType::Failed;
        e.side = side;
        e.moveId = mv.id;
        e.text = "fullyparalyzed";
        Emit(e);
        return;
    }
    if (att.pp[idx] <= 0) {
        Event e;
        e.type = EventType::Failed;
        e.side = side;
        e.moveId = mv.id;
        e.text = "nop";
        Emit(e);
        return;
    }
    att.pp[idx]--;

    Event used;
    used.type = EventType::MoveUsed;
    used.side = side;
    used.otherSide = foe;
    used.moveId = mv.id;
    Emit(used);

    // Inmunidad de tipo ANTES de la tirada de precision (como hitStepTypeImmunity de Showdown).
    // Los movimientos de estado ignoran la inmunidad de tipo salvo si ignoreImmunity es false (Onda Trueno).
    const SpeciesData& defSp = data.Species(def.speciesId);
    if (!IgnoresTypeImmunity(mv, defSp.types) && TypeEffectiveness(data, mv.type, defSp.types) <= 0.0) {
        Event e;
        e.type = EventType::Failed;
        e.side = side;
        e.otherSide = foe;
        e.moveId = mv.id;
        e.text = "typeimmune";
        Emit(e);
        return;
    }

    // Precision: como Showdown, siempre se tira si la precision es numerica (incluida 100)
    if (mv.hasAccuracy) {
        const int accRoll = rng.Random(100);
        if (!(accRoll < mv.accuracy)) {
            Event e;
            e.type = EventType::Miss;
            e.side = side;
            e.otherSide = foe;
            e.moveId = mv.id;
            Emit(e);
            return;
        }
    }

    if (mv.IsDamaging()) {
        if (def.fainted) return;
        const bool crit = (rng.Random(24) < 1);
        const int roll = rng.Random(16);
        const double eff = TypeEffectiveness(data, mv.type, defSp.types);
        const int dmg = CalcDamage(data, att, def, mv, crit, roll);

        if (crit) {
            Event e;
            e.type = EventType::Crit;
            e.side = foe;
            e.otherSide = side;
            e.moveId = mv.id;
            Emit(e);
        }
        if (eff != 1.0) {
            Event e;
            e.type = EventType::Effectiveness;
            e.side = foe;
            e.otherSide = side;
            e.moveId = mv.id;
            e.mult = eff;
            Emit(e);
        }
        def.hp -= dmg;
        if (def.hp < 0) def.hp = 0;
        Event d;
        d.type = EventType::Damage;
        d.side = foe;
        d.otherSide = side;
        d.moveId = mv.id;
        d.value = dmg;
        Emit(d);
        if (def.hp == 0) {
            def.fainted = true;
            Event f;
            f.type = EventType::Faint;
            f.side = foe;
            Emit(f);
            CheckWinner();
            return;
        }
        // Efecto secundario (p. ej. Paralisis 10 % de Trueno)
        if (mv.secondary.HasEffect()) {
            const int r = rng.Random(100);
            if (r < mv.secondary.chance) {
                const Status st = StatusFromCode(mv.secondary.status);
                if (st != Status::None) ApplyStatus(foe, st);
            }
        }
        return;
    }

    // --- Movimientos de estado ---
    const int tgt = ResolveTargetSide(mv.target, side);
    if (tgt < 0) {
        Event e;
        e.type = EventType::Failed;
        e.side = side;
        e.otherSide = foe;
        e.moveId = mv.id;
        e.text = "notarget";
        Emit(e);
        return;
    }

    bool didSomething = false;
    if (!mv.boosts.empty()) {
        BattlePokemon& t = pokemon[tgt];
        for (const auto& kv : mv.boosts) {
            const int si = StatIndexFromName(kv.first);
            if (si <= StatHp || si >= StatCount) continue;
            const int delta = kv.second;
            const int before = t.boosts[si];
            int after = before + delta;
            if (after > 6) after = 6;
            if (after < -6) after = -6;
            if (after == before) {
                Event e;
                e.type = EventType::BoostFailed;
                e.side = tgt;
                e.moveId = mv.id;
                e.stat = kv.first;
                e.value = delta;
                Emit(e);
                continue;
            }
            t.boosts[si] = after;
            didSomething = true;
            Event e;
            e.type = EventType::Boost;
            e.side = tgt;
            e.otherSide = side;
            e.moveId = mv.id;
            e.stat = kv.first;
            e.value = delta;
            Emit(e);
        }
    }
    if (!mv.status.empty()) {
        const Status st = StatusFromCode(mv.status);
        if (st != Status::None) {
            if (ApplyStatus(tgt, st)) didSomething = true;
        }
    }
    if (!didSomething) {
        Event e;
        e.type = EventType::Failed;
        e.side = side;
        e.otherSide = foe;
        e.moveId = mv.id;
        e.text = "noeffect";
        Emit(e);
    }
}

void Battle::ApplyEndOfTurn() {
    // Residuos como Showdown: por onResidualOrder (psn/tox 9 antes que brn 10) y, a igualdad, el mas rapido primero.
    struct Tick {
        int side;
        int order;
        int speed;
    };
    std::vector<Tick> ticks;
    for (int s = 0; s < 2; ++s) {
        const BattlePokemon& p = pokemon[s];
        if (p.fainted) continue;
        int order = 0;
        if (p.status == Status::Poison || p.status == Status::BadlyPoisoned) order = 9;
        else if (p.status == Status::Burn) order = 10;
        if (order == 0) continue;
        ticks.push_back({s, order, BoostedStat(data, p, StatSpe)});
    }
    std::stable_sort(ticks.begin(), ticks.end(), [](const Tick& a, const Tick& b) {
        if (a.order != b.order) return a.order < b.order;
        return a.speed > b.speed;
    });
    for (const Tick& tk : ticks) {
        if (winner >= 0) break;
        BattlePokemon& p = pokemon[tk.side];
        if (p.fainted) continue;
        int dmg = 0;
        switch (p.status) {
            case Status::Burn:
                dmg = p.stats[StatHp] / 16;
                break;
            case Status::Poison:
                dmg = p.stats[StatHp] / 8;
                break;
            case Status::BadlyPoisoned: {
                // Showdown: max(floor(maxHp/16), 1) * etapa, con la etapa limitada a 15
                int unit = p.stats[StatHp] / 16;
                if (unit < 1) unit = 1;
                int stage = p.statusCounter;
                if (stage < 1) stage = 1;
                if (stage > 15) stage = 15;
                dmg = unit * stage;
                if (p.statusCounter < 15) p.statusCounter++;
                break;
            }
            default:
                break;
        }
        if (dmg < 1) dmg = 1;
        p.hp -= dmg;
        if (p.hp < 0) p.hp = 0;
        Event e;
        e.type = EventType::StatusDamage;
        e.side = tk.side;
        e.status = p.status;
        e.value = dmg;
        Emit(e);
        if (p.hp == 0) {
            p.fainted = true;
            Event f;
            f.type = EventType::Faint;
            f.side = tk.side;
            Emit(f);
            CheckWinner();
        }
    }
}

void Battle::Step() {
    if (!BothChosen() || winner >= 0) return;
    events.clear();
    const int chosen[2] = {chosenMove[0], chosenMove[1]};
    chosenMove[0] = chosenMove[1] = -1;

    int prio[2] = {-99, -99};
    int speed[2] = {-1, -1};
    for (int s = 0; s < 2; ++s) {
        const BattlePokemon& p = pokemon[s];
        const int idx = chosen[s];
        if (!p.fainted && idx >= 0 && idx < 4 && !p.moveIds[idx].empty()) {
            prio[s] = data.Move(p.moveIds[idx]).priority;
            speed[s] = BoostedStat(data, p, StatSpe);
        }
    }
    // Orden: prioridad y luego velocidad. (Empates exactos de velocidad no se resuelven aqui: M1b)
    int first = 0, second = 1;
    if (prio[1] > prio[0] || (prio[1] == prio[0] && speed[1] > speed[0])) {
        first = 1;
        second = 0;
    }
    ResolveAction(first, chosen[first]);
    if (winner < 0) ResolveAction(second, chosen[second]);
    if (winner < 0) ApplyEndOfTurn();
    turnCount++;

    Event end;
    end.type = EventType::TurnEnd;
    Emit(end);
}

} // namespace cc
