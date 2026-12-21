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

Battle::Battle(const CcData& d, std::vector<BattlePokemon> team1, std::vector<BattlePokemon> team2, IBattleRng& r)
    : data(d), rng(r) {
    team[0] = std::move(team1);
    team[1] = std::move(team2);
}

Battle::Battle(const CcData& d, BattlePokemon p1, BattlePokemon p2, IBattleRng& r) : data(d), rng(r) {
    team[0].push_back(std::move(p1));
    team[1].push_back(std::move(p2));
}

void Battle::Start() {
    for (int s = 0; s < 2; ++s) {
        for (BattlePokemon& p : team[s]) InitBattlePokemon(data, p);
        active[s] = 0;
        for (int i = 0; i < static_cast<int>(team[s].size()); ++i) {
            if (!team[s][i].fainted) {
                active[s] = i;
                break;
            }
        }
        chosen[s] = Choice{};
    }
    turnCount = 0;
    winner = -1;
    events.clear();
}

bool Battle::AnyAlive(int side) const {
    for (const BattlePokemon& p : team[side]) {
        if (!p.fainted) return true;
    }
    return false;
}

bool Battle::NeedsReplacement(int side) const {
    if (winner >= 0 || team[side].empty()) return false;
    if (!team[side][active[side]].fainted) return false;
    for (int i = 0; i < static_cast<int>(team[side].size()); ++i) {
        if (i != active[side] && !team[side][i].fainted) return true;
    }
    return false;
}

bool Battle::IsValidMoveChoice(int side, int moveIndex) const {
    if (side < 0 || side > 1 || team[side].empty()) return false;
    const BattlePokemon& p = team[side][active[side]];
    if (p.fainted) return false;
    return moveIndex >= 0 && moveIndex < 4 && !p.moveIds[moveIndex].empty();
}

bool Battle::IsValidSwitchChoice(int side, int teamIndex) const {
    if (side < 0 || side > 1 || team[side].empty()) return false;
    if (teamIndex < 0 || teamIndex >= static_cast<int>(team[side].size())) return false;
    if (teamIndex == active[side]) return false;
    return !team[side][teamIndex].fainted;
}

bool Battle::IsValidChoice(int side, const Choice& c) const {
    if (c.kind == ChoiceKind::Move) return IsValidMoveChoice(side, c.index);
    if (c.kind == ChoiceKind::Switch) return IsValidSwitchChoice(side, c.index);
    return false;
}

void Battle::ChooseMove(int side, int moveIndex) {
    if (side < 0 || side > 1) return;
    chosen[side] = Choice{ChoiceKind::Move, moveIndex};
}

void Battle::ChooseSwitch(int side, int teamIndex) {
    if (side < 0 || side > 1) return;
    chosen[side] = Choice{ChoiceKind::Switch, teamIndex};
}

bool Battle::HasChosen(int side) const {
    return side >= 0 && side <= 1 && chosen[side].kind != ChoiceKind::None;
}

bool Battle::BothChosen() const {
    if (winner >= 0) return false;
    const bool anyNeed = NeedsReplacement(0) || NeedsReplacement(1);
    if (anyNeed) {
        // En un paso de reemplazo solo eligen los bandos que deben reemplazar.
        for (int s = 0; s < 2; ++s) {
            if (NeedsReplacement(s) && !IsValidChoice(s, chosen[s])) return false;
        }
        return true;
    }
    return IsValidChoice(0, chosen[0]) && IsValidChoice(1, chosen[1]);
}

const Event* Battle::FindEvent(EventType type) const {
    for (const Event& e : events) {
        if (e.type == type) return &e;
    }
    return nullptr;
}

void Battle::CheckWinner() {
    if (winner >= 0) return;
    const bool dead0 = !AnyAlive(0);
    const bool dead1 = !AnyAlive(1);
    if (!dead0 && !dead1) return;
    if (dead0 && dead1) return; // equipo contra equipo agotados: sin ganador (v0)
    winner = dead0 ? 1 : 0;
    Event w;
    w.type = EventType::Winner;
    w.side = winner;
    Emit(w);
}

void Battle::SwitchIn(int side, int teamIndex) {
    BattlePokemon& out = team[side][active[side]];
    if (!out.fainted) {
        // Al salir se pierden las etapas y se reinicia el contador de toxico.
        for (int i = 0; i < StatCount; ++i) out.boosts[i] = 0;
        if (out.status == Status::BadlyPoisoned) out.statusCounter = 1;
    }
    active[side] = teamIndex;
    BattlePokemon& in = team[side][active[side]];
    for (int i = 0; i < StatCount; ++i) in.boosts[i] = 0;
    Event e;
    e.type = EventType::Switched;
    e.side = side;
    e.value = teamIndex;
    e.text = in.speciesId;
    Emit(e);
}

bool Battle::ApplyStatus(int targetSide, Status st) {
    BattlePokemon& p = team[targetSide][active[targetSide]];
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

void Battle::ResolveAction(int side, int idx) {
    if (winner >= 0) return;
    BattlePokemon& att = team[side][active[side]];
    if (att.fainted) return;
    if (idx < 0 || idx >= 4 || att.moveIds[idx].empty()) return;
    const MoveData& mv = data.Move(att.moveIds[idx]);
    const int foe = 1 - side;
    BattlePokemon& def = team[foe][active[foe]];
    if (def.fainted) return;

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
        // Critico como Showdown getDamage: willCrit definido -> ese valor sin tirada;
        // si no, critRatio > 0 -> randomChance(1, critMult[critRatio]) con critMult gen 7+.
        bool crit = false;
        if (mv.willCrit >= 0) {
            crit = (mv.willCrit == 1);
        } else if (mv.critRatio > 0) {
            static const int critMult[5] = {0, 24, 8, 2, 1};
            const int r = mv.critRatio > 4 ? 4 : mv.critRatio;
            crit = (rng.Random(critMult[r]) < 1);
        }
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
        // El efecto secundario se tira SIEMPRE (tambien si el objetivo cae con el golpe), como Showdown.
        const bool hasSecondary = mv.secondary.HasEffect();
        int secondaryRoll = -1;
        if (hasSecondary) secondaryRoll = rng.Random(100);
        if (def.hp == 0) {
            def.fainted = true;
            Event f;
            f.type = EventType::Faint;
            f.side = foe;
            Emit(f);
            CheckWinner();
            return;
        }
        if (hasSecondary && secondaryRoll < mv.secondary.chance) {
            const Status st = StatusFromCode(mv.secondary.status);
            if (st != Status::None) ApplyStatus(foe, st);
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
        BattlePokemon& t = team[tgt][active[tgt]];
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
        const BattlePokemon& p = team[s][active[s]];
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
        BattlePokemon& p = team[tk.side][active[tk.side]];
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
    if (winner >= 0 || !BothChosen()) return;
    events.clear();

    // --- Paso de reemplazo: solo cambian los bandos con el activo debilitado; no es turno ni gasta tiradas.
    // Se consumen las elecciones de AMBOS bandos: la del bando que no reemplaza no debe sobrevivir al paso. ---
    if (NeedsReplacement(0) || NeedsReplacement(1)) {
        const Choice c[2] = {chosen[0], chosen[1]};
        chosen[0] = Choice{};
        chosen[1] = Choice{};
        for (int s = 0; s < 2; ++s) {
            if (NeedsReplacement(s)) SwitchIn(s, c[s].index);
        }
        return;
    }

    const Choice c[2] = {chosen[0], chosen[1]};
    chosen[0] = Choice{};
    chosen[1] = Choice{};

    // --- Fase 1: cambios voluntarios (siempre antes que los movimientos) ---
    struct Swap {
        int side;
        int teamIndex;
        int speed;
    };
    std::vector<Swap> swaps;
    for (int s = 0; s < 2; ++s) {
        if (c[s].kind == ChoiceKind::Switch && IsValidSwitchChoice(s, c[s].index)) {
            swaps.push_back({s, c[s].index, BoostedStat(data, Get(s), StatSpe)});
        }
    }
    if (swaps.size() == 2) {
        const bool swap = swaps[1].speed > swaps[0].speed ||
                          (swaps[1].speed == swaps[0].speed && rng.Random(2) == 1);
        if (swap) std::swap(swaps[0], swaps[1]);
    }
    for (const Swap& sw : swaps) SwitchIn(sw.side, sw.teamIndex);

    // --- Fase 2: movimientos por prioridad y velocidad (empate: Random(2), 1 -> actua primero el bando 1) ---
    int prio[2] = {-99, -99};
    int speed[2] = {-1, -1};
    bool acts[2] = {false, false};
    for (int s = 0; s < 2; ++s) {
        if (c[s].kind != ChoiceKind::Move || !IsValidMoveChoice(s, c[s].index)) continue;
        if (team[s][active[s]].fainted) continue;
        acts[s] = true;
        const BattlePokemon& p = team[s][active[s]];
        prio[s] = data.Move(p.moveIds[c[s].index]).priority;
        speed[s] = BoostedStat(data, p, StatSpe);
    }
    int order[2] = {0, 1};
    int n = 0;
    if (acts[0]) order[n++] = 0;
    if (acts[1]) order[n++] = 1;
    if (n == 2) {
        const int a = order[0];
        const int b = order[1];
        bool swap = false;
        if (prio[b] > prio[a]) swap = true;
        else if (prio[b] == prio[a]) {
            if (speed[b] > speed[a]) swap = true;
            else if (speed[b] == speed[a] && rng.Random(2) == 1) swap = true;
        }
        if (swap) std::swap(order[0], order[1]);
    }
    for (int k = 0; k < n; ++k) {
        if (winner >= 0) break;
        ResolveAction(order[k], c[order[k]].index);
    }

    if (winner < 0) ApplyEndOfTurn();
    turnCount++;

    Event end;
    end.type = EventType::TurnEnd;
    Emit(end);
}

} // namespace cc
