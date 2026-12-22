#include "CcBattle.h"

#include <algorithm>

namespace cc {

const char* StatusCode(Status s) {
    switch (s) {
        case Status::Burn: return "brn";
        case Status::Paralysis: return "par";
        case Status::Poison: return "psn";
        case Status::BadlyPoisoned: return "tox";
        case Status::Sleep: return "slp";
        case Status::Freeze: return "frz";
        default: return "";
    }
}

Status StatusFromCode(const std::string& code) {
    if (code == "brn") return Status::Burn;
    if (code == "par") return Status::Paralysis;
    if (code == "psn") return Status::Poison;
    if (code == "tox") return Status::BadlyPoisoned;
    if (code == "slp") return Status::Sleep;
    if (code == "frz") return Status::Freeze;
    return Status::None;
}

const char* StatName(int statIdx) {
    static const char* names[BoostCount] = {"hp", "atk", "def", "spa", "spd", "spe", "accuracy", "evasion"};
    return (statIdx >= 0 && statIdx < BoostCount) ? names[statIdx] : "";
}

int StatIndexFromName(const std::string& name) {
    for (int i = 0; i < BoostCount; ++i) {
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
    } else {
        ++overdraws;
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
    }
    for (int i = 0; i < BoostCount; ++i) p.boosts[i] = 0;
    p.hp = p.stats[StatHp];
    p.fainted = false;
    p.status = Status::None;
    p.statusCounter = 0;
    p.confused = false;
    p.confusionTime = 0;
    p.flinch = false;
    p.timesAttacked = 0;
    p.newlySwitched = false; // los iniciales no cuentan como recien cambiados (sonda payback_t1)
    p.hurtThisTurn = false;
    p.hitByFoeThisTurn = false;
    p.lastTurnMoveFailed = false;
    p.choiceLockSlot = -1;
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

// Stat tras etapas (sin modificadores de estado/objeto como paralisis).
int StagedStat(const BattlePokemon& p, int statIdx) {
    if (statIdx < 0 || statIdx >= StatCount) return 0;
    if (statIdx <= StatHp) return p.stats[statIdx];
    int v = p.stats[statIdx];
    const int stage = p.boosts[statIdx];
    if (stage >= 0) v = v * (2 + stage) / 2;
    else v = v * 2 / (2 - stage);
    return v;
}

int BoostedStat(const CcData&, const BattlePokemon& p, int statIdx) {
    if (statIdx < 0 || statIdx >= StatCount) return 0;
    if (statIdx <= StatHp) return p.stats[statIdx];
    int v = StagedStat(p, statIdx);
    // Como Showdown: primero las etapas y despues la paralisis (x0.5 truncado)
    if (statIdx == StatSpe && p.status == Status::Paralysis) v = (v * 50) / 100;
    return v;
}

int ModifyDamage(int value, int mod4096) {
    return (value * mod4096 + 2047) / 4096;
}

// chainModify de Showdown: encadena modificadores (unidades 4096) con redondeo mitad hacia arriba.
int ChainMod(int prev4096, int next4096) {
    return static_cast<int>((static_cast<long long>(prev4096) * next4096 + 2048) >> 12);
}

// Velocidad efectiva: etapas; Choice Scarf aplica su modificador (x1.5 con modify) y luego la paralisis
// divide entre 2 truncando (Showdown: par onModifySpePriority -101 hace finalModify con el Scarf y *50/100).
int EffectiveSpeed(const CcData&, const BattlePokemon& p) {
    int v = StagedStat(p, StatSpe);
    if (p.itemId == "choicescarf") v = ModifyDamage(v, 6144);
    if (p.status == Status::Paralysis) v = (v * 50) / 100;
    return v;
}

int CalcDamage(const CcData& data, const BattlePokemon& attacker, const BattlePokemon& defender,
               const MoveData& move, bool crit, int roll, int basePower) {
    if (!move.IsDamaging()) return 0;
    const bool physical = (move.category == "Physical");
    int A = BoostedStat(data, attacker, physical ? StatAtk : StatSpa);
    const int defStatIdx = physical ? StatDef : StatSpd;
    // ignoreDefensive (Sacred Sword, Chip Away, Darkest Lariat, NiHiLight): Def/SpD del defensor sin etapas.
    int D = move.ignoreDefensive ? defender.stats[defStatIdx] : BoostedStat(data, defender, defStatIdx);
    // Habilidades que modifican las stats ofensivas, encadenadas como chainModify de Showdown.
    int atkMod = 4096;
    if (physical && attacker.itemId == "choiceband") atkMod = ChainMod(atkMod, 6144);
    if (!physical && attacker.itemId == "choicespecs") atkMod = ChainMod(atkMod, 6144);
    if (physical && (attacker.abilityId == "hugepower" || attacker.abilityId == "purepower")) atkMod = ChainMod(atkMod, 8192);
    if (physical && attacker.abilityId == "guts" && attacker.status != Status::None) atkMod = ChainMod(atkMod, 6144);
    if (defender.abilityId == "thickfat" && (move.type == "fire" || move.type == "ice")) atkMod = ChainMod(atkMod, 2048);
    if (atkMod != 4096) A = ModifyDamage(A, atkMod);
    // Objetos que modifican Def/SpD del defensor: Mineral Evolucion (NFE) y Chaleco Asalto (solo SpD).
    int defMod = 4096;
    if (defender.itemId == "eviolite" && data.Species(defender.speciesId).nfe) defMod = ChainMod(defMod, 6144);
    if (!physical && defender.itemId == "assaultvest") defMod = ChainMod(defMod, 6144);
    if (defMod != 4096) D = ModifyDamage(D, defMod);
    if (A < 1) A = 1;
    if (D < 1) D = 1;

    const long long level = attacker.level;
    int bp = basePower >= 0 ? basePower : move.basePower;
    // Potencia: primero el atacante (Technician mira la potencia base; Tough Claws) y luego Dry Skin del defensor.
    int bpMod = 4096;
    if (attacker.abilityId == "technician" && bp <= 60) bpMod = ChainMod(bpMod, 6144);
    if (attacker.abilityId == "toughclaws" && move.contact) bpMod = ChainMod(bpMod, 5325);
    if (defender.abilityId == "dryskin" && move.type == "fire") bpMod = ChainMod(bpMod, 5120);
    if (bpMod != 4096) bp = ModifyDamage(bp, bpMod);
    long long base = ((2 * level / 5 + 2) * bp * A) / D;
    base = base / 50 + 2;
    int dmg = static_cast<int>(base);

    if (crit) dmg = ModifyDamage(dmg, 6144); // Gen 9: critico x1.5
    dmg = dmg * (100 - roll) / 100;          // randomizer 85..100 %

    const SpeciesData& attSp = data.Species(attacker.speciesId);
    const bool stab = std::find(attSp.types.begin(), attSp.types.end(), move.type) != attSp.types.end();
    if (stab) dmg = ModifyDamage(dmg, attacker.abilityId == "adaptability" ? 8192 : 6144);

    const SpeciesData& defSp = data.Species(defender.speciesId);
    const double typeEff = TypeEffectiveness(data, move.type, defSp.types);
    // Si el movimiento ignora la inmunidad de su tipo (Thousand Arrows), el 0 de tipo cuenta como neutro.
    const bool ignoresImmunity = move.ignoreImmunity ||
        std::find(move.ignoreImmunityTypes.begin(), move.ignoreImmunityTypes.end(), move.type) != move.ignoreImmunityTypes.end();
    // Tipo por cada tipo del defensor: x2 multiplica; x0.5 divide truncando (doble resistencia = dos /2, como Showdown)
    for (const std::string& dt : defSp.types) {
        const TypeData& td = data.Type(dt);
        auto it = td.damageTaken.find(move.type);
        const double m = (it != td.damageTaken.end()) ? it->second : 1.0;
        if (m <= 0.0) {
            if (!ignoresImmunity) return 0;
            continue;
        }
        if (m >= 1.5) dmg *= 2;
        else if (m < 1.0) dmg /= 2;
    }

    // Quemadura (Facade y Guts la ignoran).
    if (physical && attacker.status == Status::Burn && move.id != "facade" && attacker.abilityId != "guts") {
        dmg = ModifyDamage(dmg, 2048);
    }

    // Modificadores del dano final (Showdown ModifyDamage event): habilidades defensivas + objeto del atacante.
    int finalMod = 4096;
    if (defender.abilityId == "multiscale" || defender.abilityId == "shadowshield") {
        if (defender.hp >= defender.stats[StatHp]) finalMod = ChainMod(finalMod, 2048);
    } else if (defender.abilityId == "filter" || defender.abilityId == "solidrock") {
        if (typeEff > 1.0) finalMod = ChainMod(finalMod, 3072);
    } else if (defender.abilityId == "fluffy") {
        const bool fire = (move.type == "fire");
        const bool contact = move.contact;
        if (fire && contact) { /* x2 por Fuego y x0.5 por contacto se anulan */ }
        else if (fire) finalMod = ChainMod(finalMod, 8192);
        else if (contact) finalMod = ChainMod(finalMod, 2048);
    }
    if (attacker.itemId == "lifeorb") finalMod = ChainMod(finalMod, 5324);
    else if (attacker.itemId == "expertbelt" && typeEff > 1.0) finalMod = ChainMod(finalMod, 4915);
    if (finalMod != 4096) dmg = ModifyDamage(dmg, finalMod);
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

bool IgnoresTypeImmunity(const MoveData& mv) {
    if (mv.ignoreImmunity) return true;
    return std::find(mv.ignoreImmunityTypes.begin(), mv.ignoreImmunityTypes.end(), mv.type) != mv.ignoreImmunityTypes.end();
}

// Movimientos cuyo objetivo es un Pokemon rival (pasan por TryHit); los de lado/campo (foeSide, allySide, all...)
// no disparan habilidades onTryHit (Showdown usa TryHitSide/TryHitField).
bool OnTryHitTargetsFoe(const std::string& target) {
    return target == "normal" || target == "any" || target == "adjacentFoe" ||
           target == "allAdjacent" || target == "allAdjacentFoes" || target == "randomNormal";
}

// Redondeo mitad hacia arriba para valores positivos (Math.round de Showdown): round(num/den).
int RoundRatio(long long num, long long den) {
    if (den <= 0) return 0;
    return static_cast<int>((num * 2 + den) / (2 * den));
}

// Autogolpe de confusion (Showdown getConfusionDamage): 40 BP fisico, Atk/Def propias con etapas y randomizer;
// sin STAB, tipo, critico ni quemadura.
int CalcConfusionDamage(const CcData& data, const BattlePokemon& p, int roll) {
    int A = BoostedStat(data, p, StatAtk);
    int D = BoostedStat(data, p, StatDef);
    if (A < 1) A = 1;
    if (D < 1) D = 1;
    long long base = ((2LL * p.level / 5 + 2) * 40 * A) / D;
    base = base / 50 + 2;
    int dmg = static_cast<int>(base);
    dmg = dmg * (100 - roll) / 100;
    return dmg < 1 ? 1 : dmg;
}

// Peso en hectogramos (weighthg de la especie, minimo 1; sin habilidades ni objetos).
int SpeciesWeightHg(const CcData& data, const BattlePokemon& p) {
    const int w = data.Species(p.speciesId).weighthg;
    return w < 1 ? 1 : w;
}

// Etapas positivas (incluye precision/evasion), como pokemon.positiveBoosts() de Showdown.
int PositiveBoosts(const BattlePokemon& p) {
    int n = 0;
    for (int i = StatAtk; i < BoostCount; ++i) {
        if (p.boosts[i] > 0) n += p.boosts[i];
    }
    return n;
}

// Potencia escalada con los PS del objetivo (Hard Press base 100; Crush Grip/Wring Out base 120):
// formula exacta de Showdown: floor(floor((base*(100*floor(hp*4096/maxHp)) + 2047)/4096)/100) || 1.
int HpRatioBP(int hp, int maxHp, int base) {
    if (maxHp <= 0) return 1;
    const long long q = (static_cast<long long>(hp) * 4096) / maxHp;
    const int bp = static_cast<int>(((static_cast<long long>(base) * (100LL * q) + 2047) / 4096) / 100);
    return bp < 1 ? 1 : bp;
}

// Precision tras etapas (Showdown hitStepAccuracy): boost = clamp(precision,-6,6) - clamp(evasion,-6,6),
// de nuevo clamp -6..6; trunc(accuracy * (3+boost)/3) si positivo, trunc(accuracy * 3/(3-boost)) si negativo.
int AccuracyAfterStages(int accuracy, int accStage, int evaStage, bool ignoreEvasion) {
    int boost = accStage > 6 ? 6 : (accStage < -6 ? -6 : accStage);
    if (!ignoreEvasion) {
        const int eva = evaStage > 6 ? 6 : (evaStage < -6 ? -6 : evaStage);
        boost -= eva;
        if (boost > 6) boost = 6;
        if (boost < -6) boost = -6;
    }
    if (boost > 0) return accuracy * (3 + boost) / 3;
    if (boost < 0) return accuracy * 3 / (3 - boost);
    return accuracy;
}

// Precision por golpe de multiaccuracy (Showdown hitStepMoveHitLoop): tabla multiplicativa por etapa,
// sin truncar (p. ej. 90 con evasion +1 => 90 / (4/3) = 67.5).
double MultiAccuracyPerHit(int accuracy, int accStage, int evaStage, bool ignoreEvasion) {
    static const double boostTable[7] = {1.0, 4.0 / 3.0, 5.0 / 3.0, 2.0, 7.0 / 3.0, 8.0 / 3.0, 3.0};
    double acc = static_cast<double>(accuracy);
    const int a = accStage > 6 ? 6 : (accStage < -6 ? -6 : accStage);
    if (a > 0) acc *= boostTable[a];
    else if (a < 0) acc /= boostTable[-a];
    if (!ignoreEvasion) {
        const int e = evaStage > 6 ? 6 : (evaStage < -6 ? -6 : evaStage);
        if (e > 0) acc /= boostTable[e];
        else if (e < 0) acc *= boostTable[-e];
    }
    return acc;
}

// Contexto por uso de movimiento para EffectiveBasePower (potencia variable).
struct MoveContext {
    int hitNumber = 1;               // golpe actual 1-based (Triple Kick/Axel * hit)
    int faintedAllies = 0;           // aliados debilitados del usuario (Last Respects)
    int movePp = 0;                  // PP restante del movimiento tras descontar este uso (Trump Card)
    bool targetNewlySwitched = false; // objetivo recien cambiado este turno (Bolt Beak, Fishious Rend, Payback)
    bool targetWillMove = false;      // al objetivo le queda movimiento por resolver (willMove)
};

// Potencia efectiva de los movimientos de potencia variable implementados (M1d/M1e/M1f); el resto usa move.basePower.
int EffectiveBasePower(const CcData& data, const BattlePokemon& att, const BattlePokemon& def, const MoveData& mv,
                       const MoveContext& ctx) {
    if (mv.id == "lowkick" || mv.id == "grassknot") {
        const int w = SpeciesWeightHg(data, def);
        if (w >= 2000) return 120;
        if (w >= 1000) return 100;
        if (w >= 500) return 80;
        if (w >= 250) return 60;
        if (w >= 100) return 40;
        return 20;
    }
    if (mv.id == "heavyslam" || mv.id == "heatcrash") {
        const long long aw = SpeciesWeightHg(data, att);
        const long long dw = SpeciesWeightHg(data, def);
        if (aw >= dw * 5) return 120;
        if (aw >= dw * 4) return 100;
        if (aw >= dw * 3) return 80;
        if (aw >= dw * 2) return 60;
        return 40;
    }
    if (mv.id == "storedpower" || mv.id == "powertrip") {
        return mv.basePower + 20 * PositiveBoosts(att);
    }
    if (mv.id == "eruption" || mv.id == "waterspout" || mv.id == "dragonenergy") {
        const int maxHp = att.stats[StatHp];
        int bp = maxHp > 0 ? static_cast<int>((static_cast<long long>(mv.basePower) * att.hp) / maxHp) : 0;
        return bp < 1 ? 1 : bp;
    }
    if (mv.id == "hardpress") return HpRatioBP(def.hp, def.stats[StatHp], 100);
    // --- M1e: callbacks con estado actual (sin habilidades/objetos/clima) ---
    if (mv.id == "hex" || mv.id == "infernalparade") {
        return def.status != Status::None ? mv.basePower * 2 : mv.basePower;
    }
    if (mv.id == "smellingsalts") return def.status == Status::Paralysis ? mv.basePower * 2 : mv.basePower;
    if (mv.id == "wakeupslap") return def.status == Status::Sleep ? mv.basePower * 2 : mv.basePower;
    if (mv.id == "facade") {
        return (att.status != Status::None && att.status != Status::Sleep) ? mv.basePower * 2 : mv.basePower;
    }
    if (mv.id == "flail" || mv.id == "reversal") {
        const int maxHp = att.stats[StatHp];
        int ratio = maxHp > 0 ? static_cast<int>((static_cast<long long>(att.hp) * 48) / maxHp) : 1;
        if (ratio < 1) ratio = 1;
        if (ratio < 2) return 200;
        if (ratio < 5) return 150;
        if (ratio < 10) return 100;
        if (ratio < 17) return 80;
        if (ratio < 33) return 40;
        return 20;
    }
    if (mv.id == "crushgrip" || mv.id == "wringout") return HpRatioBP(def.hp, def.stats[StatHp], 120);
    if (mv.id == "gyroball") {
        const int us = EffectiveSpeed(data, att);
        const int ts = EffectiveSpeed(data, def);
        if (us <= 0) return 1;
        int power = static_cast<int>((25LL * ts) / us) + 1;
        if (power > 150) power = 150;
        if (power < 1) power = 1;
        return power;
    }
    if (mv.id == "electroball") {
        static const int table[5] = {40, 60, 80, 120, 150};
        const int us = EffectiveSpeed(data, att);
        const int ts = EffectiveSpeed(data, def);
        int ratio = ts > 0 ? us / ts : 0; // velocidad objetivo 0 => Showdown trata Infinity como 0
        if (ratio < 0) ratio = 0;
        if (ratio > 4) ratio = 4;
        return table[ratio];
    }
    // Acrobatics dobla (110) solo si el usuario no lleva objeto.
    if (mv.id == "acrobatics") return att.itemId.empty() ? mv.basePower * 2 : mv.basePower;
    if (mv.id == "punishment") {
        int power = 60 + 20 * PositiveBoosts(def);
        if (power > 200) power = 200;
        return power;
    }
    if (mv.id == "lastrespects") return 50 + 50 * ctx.faintedAllies;
    if (mv.id == "ragefist") {
        int power = 50 + 50 * att.timesAttacked;
        if (power > 350) power = 350;
        return power;
    }
    if (mv.id == "triplekick" || mv.id == "tripleaxel") return mv.basePower * ctx.hitNumber;
    // --- M1f: estado de turno y felicidad ---
    if (mv.id == "boltbeak" || mv.id == "fishiousrend") {
        return (ctx.targetNewlySwitched || ctx.targetWillMove) ? mv.basePower * 2 : mv.basePower;
    }
    if (mv.id == "payback") {
        return (ctx.targetNewlySwitched || ctx.targetWillMove) ? mv.basePower : mv.basePower * 2;
    }
    if (mv.id == "avalanche" || mv.id == "revenge") {
        return att.hitByFoeThisTurn ? mv.basePower * 2 : mv.basePower;
    }
    if (mv.id == "assurance") return def.hurtThisTurn ? mv.basePower * 2 : mv.basePower;
    if (mv.id == "stompingtantrum" || mv.id == "temperflare") {
        return att.lastTurnMoveFailed ? mv.basePower * 2 : mv.basePower;
    }
    if (mv.id == "return" || mv.id == "pikapapow" || mv.id == "veeveevolley") {
        int h = att.happiness;
        if (h < 0) h = 0;
        if (h > 255) h = 255;
        const int bp = (h * 10) / 25;
        return bp < 1 ? 1 : bp;
    }
    if (mv.id == "frustration") {
        int h = att.happiness;
        if (h < 0) h = 0;
        if (h > 255) h = 255;
        const int bp = ((255 - h) * 10) / 25;
        return bp < 1 ? 1 : bp;
    }
    if (mv.id == "trumpcard") {
        // Showdown mira el PP que queda en la ranura despues de descontar este uso.
        switch (ctx.movePp) {
            case 0: return 200;
            case 1: return 80;
            case 2: return 60;
            case 3: return 50;
            default: return 40;
        }
    }
    return mv.basePower;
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
    // Habilidades de entrada (Intimidate) en los iniciales.
    ApplyIntimidate(0);
    ApplyIntimidate(1);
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
    if (moveIndex < 0 || moveIndex >= 4 || p.moveIds[moveIndex].empty()) return false;
    const MoveData& mv = data.Move(p.moveIds[moveIndex]);
    // Chaleco Asalto: prohibido elegir movimientos de estado.
    if (p.itemId == "assaultvest" && mv.category == "Status" && mv.id != "mefirst") return false;
    // Objetos Choice: solo el movimiento con el que se uso por primera vez.
    const bool choice = (p.itemId == "choiceband" || p.itemId == "choicespecs" || p.itemId == "choicescarf");
    if (choice && p.choiceLockSlot >= 0 && moveIndex != p.choiceLockSlot) return false;
    return true;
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

void Battle::SwitchIn(int side, int teamIndex, bool runEntryAbility) {
    BattlePokemon& out = team[side][active[side]];
    if (!out.fainted) {
        // Natural Cure: cura el estado al salir.
        if (out.abilityId == "naturalcure" && out.status != Status::None) {
            const Status old = out.status;
            out.status = Status::None;
            out.statusCounter = 0;
            Event sc;
            sc.type = EventType::StatusCured;
            sc.side = side;
            sc.status = old;
            Emit(sc);
        }
        // Al salir se pierden las etapas (incluidas precision/evasion), el toxico se reinicia y se limpian los volatiles.
        for (int i = 0; i < BoostCount; ++i) out.boosts[i] = 0;
        if (out.status == Status::BadlyPoisoned) out.statusCounter = 1;
        out.confused = false;
        out.confusionTime = 0;
        out.flinch = false;
    }
    out.newlySwitched = false;
    out.hurtThisTurn = false;
    out.hitByFoeThisTurn = false;
    out.lastTurnMoveFailed = false;
    out.choiceLockSlot = -1;
    active[side] = teamIndex;
    BattlePokemon& in = team[side][active[side]];
    for (int i = 0; i < BoostCount; ++i) in.boosts[i] = 0;
    in.confused = false;
    in.confusionTime = 0;
    in.flinch = false;
    in.choiceLockSlot = -1; // el bloqueo de Choice es volatil y se pierde al cambiar
    // clearVolatile de Showdown: el que entra cuenta como recien cambiado y limpia el estado de turno.
    // timesAttacked NO se reinicia al cambiar (Showdown 0.11.11 no lo hace).
    in.newlySwitched = true;
    in.hurtThisTurn = false;
    in.hitByFoeThisTurn = false;
    in.lastTurnMoveFailed = false;
    Event e;
    e.type = EventType::Switched;
    e.side = side;
    e.value = teamIndex;
    e.text = in.speciesId;
    Emit(e);
    if (runEntryAbility) ApplyIntimidate(side);
}

void Battle::ApplyIntimidate(int side) {
    BattlePokemon& user = team[side][active[side]];
    if (user.fainted || user.abilityId != "intimidate") return;
    const int foe = 1 - side;
    BattlePokemon& target = team[foe][active[foe]];
    if (target.fainted) return;
    // Inmunes a Intimidate (en este lote, Own Tempo; el resto de habilidades no estan modeladas).
    const std::string& ab = target.abilityId;
    if (ab == "owntempo" || ab == "innerfocus" || ab == "oblivious" || ab == "scrappy") return;
    std::map<std::string, int> drop;
    drop["atk"] = -1;
    ApplyBoosts(foe, drop, "", side);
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
        case Status::Sleep: break; // sin inmunidad de tipo
        case Status::Freeze: immune = has("ice"); break;
        default: break;
    }
    // Habilidades que inmunizan contra estados (Showdown onSetStatus).
    const std::string& ab = p.abilityId;
    if (((st == Status::Poison || st == Status::BadlyPoisoned) && ab == "immunity") ||
        (st == Status::Paralysis && ab == "limber") ||
        (st == Status::Burn && ab == "waterveil") ||
        (st == Status::Freeze && ab == "magmaarmor") ||
        (st == Status::Sleep && (ab == "insomnia" || ab == "vitalspirit"))) {
        immune = true;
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
    p.statusCounter = 0;
    if (st == Status::BadlyPoisoned) p.statusCounter = 1;
    else if (st == Status::Sleep) p.statusCounter = rng.Random(2, 5); // 2..4 turnos (Showdown random(2,5))
    Event e;
    e.type = EventType::StatusApplied;
    e.side = targetSide;
    e.status = st;
    Emit(e);
    // Baya Ziuela: cura el estado al instante y se consume.
    if (p.itemId == "lumberry") {
        Event sc;
        sc.type = EventType::StatusCured;
        sc.side = targetSide;
        sc.status = p.status;
        sc.text = "lumberry";
        Emit(sc);
        p.itemId.clear();
        p.status = Status::None;
        p.statusCounter = 0;
    }
    return true;
}

bool Battle::ApplyBoosts(int targetSide, const std::map<std::string, int>& boosts, const std::string& moveId, int sourceSide) {
    BattlePokemon& t = team[targetSide][active[targetSide]];
    bool changed = false;
    for (const auto& kv : boosts) {
        const int si = StatIndexFromName(kv.first);
        if (si <= StatHp || si >= BoostCount) continue;
        const int delta = kv.second;
        const int before = t.boosts[si];
        int after = before + delta;
        if (after > 6) after = 6;
        if (after < -6) after = -6;
        if (after == before) {
            Event e;
            e.type = EventType::BoostFailed;
            e.side = targetSide;
            e.moveId = moveId;
            e.stat = kv.first;
            e.value = delta;
            Emit(e);
            continue;
        }
        t.boosts[si] = after;
        changed = true;
        Event e;
        e.type = EventType::Boost;
        e.side = targetSide;
        e.otherSide = sourceSide;
        e.moveId = moveId;
        e.stat = kv.first;
        e.value = delta;
        Emit(e);
    }
    return changed;
}

bool Battle::ApplyVolatileConfusion(int targetSide) {
    BattlePokemon& p = team[targetSide][active[targetSide]];
    if (p.fainted || p.confused) return false;
    if (p.abilityId == "owntempo") return false; // Own Tempo: inmune a confusion (sin gastar Random(2,6))
    p.confused = true;
    p.confusionTime = rng.Random(2, 6); // 2..5 turnos (Showdown random(2,6))
    Event e;
    e.type = EventType::StatusApplied;
    e.side = targetSide;
    e.text = "confusion";
    Emit(e);
    // Baya Ziuela: quita tambien la confusion al instante y se consume.
    if (p.itemId == "lumberry") {
        Event sc;
        sc.type = EventType::StatusCured;
        sc.side = targetSide;
        sc.status = Status::None;
        sc.text = "lumberry";
        Emit(sc);
        p.itemId.clear();
        p.confused = false;
        p.confusionTime = 0;
    }
    return true;
}

void Battle::TrySitrus(int side) {
    BattlePokemon& p = team[side][active[side]];
    if (p.fainted || p.itemId != "sitrusberry") return;
    if (p.hp <= 0 || p.hp > p.stats[StatHp] / 2) return; // Showdown: hp <= maxhp / 2
    p.itemId.clear();
    int amount = p.stats[StatHp] / 4;
    if (amount < 1) amount = 1;
    const int before = p.hp;
    p.hp += amount;
    if (p.hp > p.stats[StatHp]) p.hp = p.stats[StatHp];
    Event e;
    e.type = EventType::Heal;
    e.side = side;
    e.value = p.hp - before;
    e.text = "sitrusberry";
    Emit(e);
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
    // Se intenta un movimiento: hasta que acierte/obre efecto cuenta como fallo (moveThisTurnResult = false).
    turnMoveResult[side] = 2;
    auto emitCured = [&](int who, Status st, const std::string& moveId) {
        Event e;
        e.type = EventType::StatusCured;
        e.side = who;
        e.status = st;
        e.moveId = moveId;
        Emit(e);
    };

    // --- Antes de moverse, en prioridad Showdown: sueno/congelacion (10) -> flinch (8) -> confusion (3) -> paralisis (1) ---
    if (att.status == Status::Sleep) {
        if (att.statusCounter > 0) att.statusCounter--;
        if (att.statusCounter > 0) {
            Event e;
            e.type = EventType::Failed;
            e.side = side;
            e.moveId = mv.id;
            e.text = "asleep";
            Emit(e);
            return;
        }
        att.status = Status::None; // se despierta y actua este turno
        emitCured(side, Status::Sleep, "");
    }
    if (att.status == Status::Freeze) {
        // Un movimiento con flags.defrost (Scald, Rueda Fuego...) siempre puede usarse y descongela; si no, 20 %.
        if (mv.defrost || rng.RandomChance(1, 5)) {
            att.status = Status::None;
            emitCured(side, Status::Freeze, "");
        } else {
            Event e;
            e.type = EventType::Failed;
            e.side = side;
            e.moveId = mv.id;
            e.text = "frozen";
            Emit(e);
            return;
        }
    }
    if (att.flinch) {
        att.flinch = false;
        Event e;
        e.type = EventType::Failed;
        e.side = side;
        e.moveId = mv.id;
        e.text = "flinch";
        Emit(e);
        return;
    }
    if (att.confused) {
        att.confusionTime--;
        if (att.confusionTime <= 0) {
            att.confused = false;
            att.confusionTime = 0; // se le pasa y actua
        } else if (rng.Random(100) < 33) {
            // Se golpea a si mismo (Showdown getConfusionDamage): 40 BP fisico, sin STAB, tipo, critico ni quemadura.
            const int roll = rng.Random(16);
            const int cdamg = CalcConfusionDamage(data, att, roll);
            att.hp -= cdamg;
            if (att.hp < 0) att.hp = 0;
            Event cd;
            cd.type = EventType::Damage;
            cd.side = side;
            cd.otherSide = side;
            cd.moveId = "confusion";
            cd.value = cdamg;
            Emit(cd);
            att.hurtThisTurn = true; // el autogolpe cuenta para Assurance
            TrySitrus(side); // Update de Showdown tras el autogolpe de confusion
            if (att.hp == 0) {
                att.fainted = true;
                Event f;
                f.type = EventType::Faint;
                f.side = side;
                Emit(f);
                CheckWinner();
            }
            return;
        }
    }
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
    // Objetos Choice: se bloquea la ranura usada (volatile choicelock de Showdown; se limpia al cambiar).
    if (att.itemId == "choiceband" || att.itemId == "choicespecs" || att.itemId == "choicescarf") {
        att.choiceLockSlot = idx;
    }

    Event used;
    used.type = EventType::MoveUsed;
    used.side = side;
    used.otherSide = foe;
    used.moveId = mv.id;
    Emit(used);

    const SpeciesData& defSp = data.Species(def.speciesId);

    // Habilidades con onTryHit (Showdown hitStepTryHitEvent, ANTES de inmunidad de tipo y precision: sin tirada).
    {
        if (OnTryHitTargetsFoe(mv.target) && !def.abilityId.empty()) {
            const std::string& ab = def.abilityId;
            bool immune = false;
            bool healQuarter = false;
            std::string boostStat;
            if (mv.type == "water") {
                if (ab == "waterabsorb" || ab == "dryskin") { immune = true; healQuarter = true; }
                else if (ab == "stormdrain") { immune = true; boostStat = "spa"; }
            } else if (mv.type == "electric") {
                if (ab == "voltabsorb") { immune = true; healQuarter = true; }
                else if (ab == "lightningrod") { immune = true; boostStat = "spa"; }
                else if (ab == "motordrive") { immune = true; boostStat = "spe"; }
            } else if (mv.type == "ground") {
                if (ab == "eartheater") { immune = true; healQuarter = true; }
            } else if (mv.type == "grass") {
                if (ab == "sapsipper") { immune = true; boostStat = "atk"; }
            }
            if (!immune && ab == "wonderguard" && mv.IsDamaging() && mv.id != "struggle") {
                // Wonder Guard: solo pasan los movimientos supereficaces.
                if (!(TypeEffectiveness(data, mv.type, defSp.types) > 1.0)) immune = true;
            }
            if (immune) {
                if (healQuarter) {
                    const int amount = def.stats[StatHp] / 4;
                    const int before = def.hp;
                    def.hp += amount;
                    if (def.hp > def.stats[StatHp]) def.hp = def.stats[StatHp];
                    if (def.hp > before) {
                        Event h;
                        h.type = EventType::Heal;
                        h.side = foe;
                        h.moveId = mv.id;
                        h.value = def.hp - before;
                        Emit(h);
                    }
                }
                if (!boostStat.empty()) {
                    std::map<std::string, int> b;
                    b[boostStat] = 1;
                    ApplyBoosts(foe, b, mv.id, foe);
                }
                Event e;
                e.type = EventType::Failed;
                e.side = side;
                e.otherSide = foe;
                e.moveId = mv.id;
                e.text = "abilityimmune";
                Emit(e);
                return;
            }
        }
    }

    // Inmunidad de tipo ANTES de la tirada de precision (como hitStepTypeImmunity de Showdown).
    // Los movimientos de estado ignoran la inmunidad de tipo salvo si ignoreImmunity es false (Onda Trueno).
    // Levitate: inmune a Tierra por habilidad (runImmunity: tambien se ignora con ignoreImmunity/Thousand Arrows).
    const bool levitateGround = (def.abilityId == "levitate" && mv.type == "ground");
    if (!IgnoresTypeImmunity(mv) &&
        (TypeEffectiveness(data, mv.type, defSp.types) <= 0.0 || levitateGround)) {
        Event e;
        e.type = EventType::Failed;
        e.side = side;
        e.otherSide = foe;
        e.moveId = mv.id;
        e.text = "typeimmune";
        Emit(e);
        return;
    }

    // Precision (Showdown hitStepAccuracy): etapas de precision del usuario menos evasion del objetivo, truncado;
    // Toxic de tipo Veneno y estados con objetivo propio aciertan sin tirada. Si la precision es numerica se tira siempre.
    if (mv.hasAccuracy) {
        bool alwaysHit = (mv.target == "self" && mv.category == "Status");
        if (mv.id == "toxic") {
            const SpeciesData& attSp = data.Species(att.speciesId);
            if (std::find(attSp.types.begin(), attSp.types.end(), "poison") != attSp.types.end()) alwaysHit = true;
        }
        if (!alwaysHit) {
            const int acc = AccuracyAfterStages(mv.accuracy, att.boosts[StatAccuracy], def.boosts[StatEvasion], mv.ignoreEvasion);
            const int accRoll = rng.Random(100);
            if (!(accRoll < acc)) {
                Event e;
                e.type = EventType::Miss;
                e.side = side;
                e.otherSide = foe;
                e.moveId = mv.id;
                Emit(e);
                return;
            }
        }
    }

    if (mv.IsDamaging()) {
        if (def.fainted) return;
        // Dano fijo (Seismic Toss = nivel, Dragon Rage = 40): sin critico, randomizer, STAB, tipos ni quemadura.
        if (mv.fixedDamage != -1) {
            int dmg = (mv.fixedDamage == -2) ? att.level : mv.fixedDamage;
            // Banda Focus: a PS lleno sobrevive con 1 PS y se consume.
            if (def.itemId == "focussash" && def.hp >= def.stats[StatHp] && dmg >= def.hp) {
                dmg = def.hp - 1;
                def.itemId.clear();
            }
            def.hp -= dmg;
            if (def.hp < 0) def.hp = 0;
            Event fd;
            fd.type = EventType::Damage;
            fd.side = foe;
            fd.otherSide = side;
            fd.moveId = mv.id;
            fd.value = dmg;
            Emit(fd);
            def.hurtThisTurn = true;
            def.hitByFoeThisTurn = true;
            // El dano fijo tambien cuenta como golpe recibido para Rage Fist (Showdown hitStepMoveHitLoop).
            def.timesAttacked++;
            turnMoveResult[side] = 1;
            // Casco Dentado (contacto) y bayas Zidra, como en el bucle normal.
            if (def.itemId == "rockyhelmet" && mv.contact && !att.fainted && att.abilityId != "magicguard") {
                int rh = att.stats[StatHp] / 6;
                if (rh < 1) rh = 1;
                att.hp -= rh;
                if (att.hp < 0) att.hp = 0;
                Event hd;
                hd.type = EventType::Damage;
                hd.side = side;
                hd.value = rh;
                hd.text = "rockyhelmet";
                Emit(hd);
                att.hurtThisTurn = true;
                if (att.hp == 0) {
                    att.fainted = true;
                    Event f;
                    f.type = EventType::Faint;
                    f.side = side;
                    Emit(f);
                }
            }
            TrySitrus(foe);
            TrySitrus(side);
            if (def.hp == 0) {
                def.fainted = true;
                Event f;
                f.type = EventType::Faint;
                f.side = foe;
                Emit(f);
            }
            if (att.fainted || def.fainted) CheckWinner();
            // Vidasfera (AfterMoveSecondarySelf): tambien con dano fijo y aunque el golpe decida el combate.
            if (!att.fainted && att.itemId == "lifeorb" && att.abilityId != "magicguard") {
                int lo = att.stats[StatHp] / 10;
                if (lo < 1) lo = 1;
                att.hp -= lo;
                if (att.hp < 0) att.hp = 0;
                Event d;
                d.type = EventType::Damage;
                d.side = side;
                d.value = lo;
                d.text = "lifeorb";
                Emit(d);
                att.hurtThisTurn = true;
                if (att.hp == 0) {
                    att.fainted = true;
                    Event f;
                    f.type = EventType::Faint;
                    f.side = side;
                    Emit(f);
                    CheckWinner();
                } else {
                    TrySitrus(side);
                }
            }
            return;
        }
        // Potencia base: movimientos de potencia variable (Low Kick, Stored Power, Eruption, Hex...) o la de los datos.
        int faintedAllies = 0;
        for (const BattlePokemon& p : team[side]) {
            if (p.fainted) ++faintedAllies;
        }
        MoveContext mctx;
        mctx.faintedAllies = faintedAllies;
        mctx.movePp = att.pp[idx];
        mctx.targetNewlySwitched = def.newlySwitched;
        mctx.targetWillMove = pendingMove[foe] && !def.fainted;
        if (EffectiveBasePower(data, att, def, mv, mctx) <= 0) {
            // Potencia variable aun no soportada (Beat Up, Spit Up, Fling...): falla sin critico ni tirada de dano
            // (la tirada de precision ya se hizo, como en Showdown antes del calculo de potencia).
            Event e;
            e.type = EventType::Failed;
            e.side = side;
            e.otherSide = foe;
            e.moveId = mv.id;
            e.text = "nobp";
            Emit(e);
            return;
        }
        // Numero de golpes: fijo (sin tirada) o [2,5] con la muestra de 20 de Showdown (7x2, 7x3, 3x4, 3x5) => Random(20).
        int hits = 1;
        if (mv.multihitMax > 1) {
            if (mv.multihitMin == mv.multihitMax) {
                hits = mv.multihitMin;
            } else if (mv.multihitMin == 2 && mv.multihitMax == 5) {
                const int r = rng.Random(20);
                hits = r < 7 ? 2 : (r < 14 ? 3 : (r < 17 ? 4 : 5));
            } else {
                hits = rng.Random(mv.multihitMin, mv.multihitMax + 1);
            }
        }
        const double eff = TypeEffectiveness(data, mv.type, defSp.types);

        // secondaries[] (o el bloque secondary de respaldo): una tirada Random(100) por entrada y golpe, como
        // Showdown (spreadMoveHit dentro de hitStepMoveHitLoop). El self del secundario se aplica aunque el
        // objetivo caiga; el resto de efectos solo si sigue vivo.
        auto runSecondaries = [&]() {
            auto applySecondary = [&](const SecondaryData& sec) {
                const int roll = rng.Random(100);
                if (roll >= sec.chance) return;
                if (!sec.status.empty() && def.hp > 0) {
                    const Status st = StatusFromCode(sec.status);
                    if (st != Status::None) ApplyStatus(foe, st);
                }
                if (def.hp > 0) {
                    if (sec.volatileStatus == "flinch") {
                        def.flinch = true;
                    } else if (sec.volatileStatus == "confusion") {
                        ApplyVolatileConfusion(foe);
                    }
                    if (!sec.boosts.empty()) ApplyBoosts(foe, sec.boosts, mv.id, side);
                }
                if (!sec.selfBoosts.empty() && !att.fainted) ApplyBoosts(side, sec.selfBoosts, mv.id, side);
            };
            if (!mv.secondaries.empty()) {
                for (const SecondaryData& sec : mv.secondaries) applySecondary(sec);
            } else if (mv.secondary.present) {
                applySecondary(mv.secondary);
            }
        };

        int totalActual = 0;
        int hitsDone = 0;
        for (int h = 0; h < hits; ++h) {
            // Multiaccuracy (Population Bomb, Triple Kick/Axel): cada golpe tras el primero tira su precision con
            // la tabla multiplicativa de Showdown (sin truncar); si falla, el movimiento se corta.
            if (h > 0 && mv.multiaccuracy && mv.hasAccuracy) {
                const double acc = MultiAccuracyPerHit(mv.accuracy, att.boosts[StatAccuracy], def.boosts[StatEvasion], mv.ignoreEvasion);
                const int accRoll = rng.Random(100);
                if (!(static_cast<double>(accRoll) < acc)) {
                    Event e;
                    e.type = EventType::Miss;
                    e.side = side;
                    e.otherSide = foe;
                    e.moveId = mv.id;
                    Emit(e);
                    break;
                }
            }
            mctx.hitNumber = h + 1;
            const int bp = EffectiveBasePower(data, att, def, mv, mctx);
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
            int dmg = CalcDamage(data, att, def, mv, crit, roll, bp);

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
            // Banda Focus: a PS lleno sobrevive con 1 PS y se consume (solo en el golpe).
            if (def.itemId == "focussash" && def.hp >= def.stats[StatHp] && dmg >= def.hp) {
                dmg = def.hp - 1;
                def.itemId.clear();
            }
            const int hpBefore = def.hp;
            def.hp -= dmg;
            if (def.hp < 0) def.hp = 0;
            totalActual += hpBefore - def.hp;
            ++hitsDone;
            Event d;
            d.type = EventType::Damage;
            d.side = foe;
            d.otherSide = side;
            d.moveId = mv.id;
            d.value = dmg;
            Emit(d);
            // Veces que le han acertado ataques (Rage Fist), una por golpe como Showdown; dano del rival este turno.
            def.timesAttacked++;
            def.hurtThisTurn = true;
            def.hitByFoeThisTurn = true;
            turnMoveResult[side] = 1;
            // onHit de Wake-Up Slap (despierta) y Smelling Salts (cura paralisis) tras el golpe y antes del secundario.
            if (def.hp > 0) {
                if (mv.id == "wakeupslap" && def.status == Status::Sleep) {
                    def.status = Status::None;
                    emitCured(foe, Status::Sleep, mv.id);
                } else if (mv.id == "smellingsalts" && def.status == Status::Paralysis) {
                    def.status = Status::None;
                    emitCured(foe, Status::Paralysis, mv.id);
                }
            }
            // Self de nivel superior (Close Combat, Overheat, Diamond Storm...): Showdown tira Random(100)
            // siempre que exista self.boosts; con self.chance solo se aplica si la tirada < chance.
            if (!mv.selfBoosts.empty()) {
                const int selfRoll = rng.Random(100);
                if (mv.selfChance < 0 || selfRoll < mv.selfChance) ApplyBoosts(side, mv.selfBoosts, mv.id, side);
            }
            runSecondaries();
            // Casco Dentado: si el objetivo lo lleva y el golpe hace contacto, el atacante pierde maxHP/6
            // (bloqueado por Magic Guard). Se dispara por golpe, incluso si el objetivo cae.
            if (def.itemId == "rockyhelmet" && mv.contact && !att.fainted && att.abilityId != "magicguard") {
                int rh = att.stats[StatHp] / 6;
                if (rh < 1) rh = 1;
                att.hp -= rh;
                if (att.hp < 0) att.hp = 0;
                Event hd;
                hd.type = EventType::Damage;
                hd.side = side;
                hd.value = rh;
                hd.text = "rockyhelmet";
                Emit(hd);
                att.hurtThisTurn = true;
                if (att.hp == 0) {
                    att.fainted = true;
                    Event f;
                    f.type = EventType::Faint;
                    f.side = side;
                    Emit(f);
                }
            }
            // Bayas Zidra (Update de Showdown tras el golpe).
            TrySitrus(foe);
            TrySitrus(side);
            if (def.hp == 0 || att.fainted) break; // el multi-golpe se corta si cae el objetivo o el atacante
        }
        // Descongelar al objetivo DESPUES del secundario (Showdown onDamagingHit): tipo Fuego o thawsTarget (Scald...).
        if (def.hp > 0 && (mv.type == "fire" || mv.thawsTarget) && def.status == Status::Freeze) {
            def.status = Status::None;
            emitCured(foe, Status::Freeze, mv.id);
        }
        if (def.hp == 0) {
            def.fainted = true;
            Event f;
            f.type = EventType::Faint;
            f.side = foe;
            Emit(f);
        }
        if (att.fainted || def.fainted) CheckWinner();
        // selfBoost (Scale Shot, Clanging Scales...): tras acertar el movimiento, una sola vez y sin tirada.
        if (hitsDone > 0 && !att.fainted && !mv.selfBoostBoosts.empty()) {
            ApplyBoosts(side, mv.selfBoostBoosts, mv.id, side);
        }
        // Drenaje (Gen 5+: round(dano real * num / den)) y retroceso (clamp(round(...), 1)); dano real total.
        // Se omiten si el combate ya se decidio (regla M1c) o si el atacante cayo (p. ej. Casco Dentado).
        if (winner < 0 && !att.fainted) {
        if (mv.drainNum > 0) {
            const int heal = RoundRatio(static_cast<long long>(totalActual) * mv.drainNum, mv.drainDen);
            if (heal > 0) {
                const int before = att.hp;
                att.hp += heal;
                const int maxHp = att.stats[StatHp];
                if (att.hp > maxHp) att.hp = maxHp;
                const int healed = att.hp - before;
                if (healed > 0) {
                    Event h;
                    h.type = EventType::Drain;
                    h.side = side;
                    h.moveId = mv.id;
                    h.value = healed;
                    Emit(h);
                }
            }
        }
        if (mv.recoilNum > 0 && att.abilityId != "rockhead" && att.abilityId != "magicguard") {
            int recoil = RoundRatio(static_cast<long long>(totalActual) * mv.recoilNum, mv.recoilDen);
            if (recoil < 1) recoil = 1;
            att.hp -= recoil;
            if (att.hp < 0) att.hp = 0;
            Event rc;
            rc.type = EventType::Recoil;
            rc.side = side;
            rc.moveId = mv.id;
            rc.value = recoil;
            Emit(rc);
            att.hurtThisTurn = true; // el retroceso es dano recibido este turno (Showdown damage())
            if (att.hp == 0) {
                att.fainted = true;
                Event f;
                f.type = EventType::Faint;
                f.side = side;
                Emit(f);
                CheckWinner();
            } else {
                TrySitrus(side); // Update tras el retroceso del movimiento
            }
        }
        }
        // Vidasfera (AfterMoveSecondarySelf): retroceso 1/10 tras el movimiento aunque el golpe decida el combate
        // (sonda life_orb_ko); Magic Guard lo bloquea.
        if (hitsDone > 0 && !att.fainted && att.itemId == "lifeorb" && att.abilityId != "magicguard") {
            int lo = att.stats[StatHp] / 10;
            if (lo < 1) lo = 1;
            att.hp -= lo;
            if (att.hp < 0) att.hp = 0;
            Event d;
            d.type = EventType::Damage;
            d.side = side;
            d.value = lo;
            d.text = "lifeorb";
            Emit(d);
            att.hurtThisTurn = true;
            if (att.hp == 0) {
                att.fainted = true;
                Event f;
                f.type = EventType::Faint;
                f.side = side;
                Emit(f);
                CheckWinner();
            } else {
                TrySitrus(side);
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
    bool statusMoveFailed = false;
    if (!mv.boosts.empty()) {
        if (ApplyBoosts(tgt, mv.boosts, mv.id, side)) didSomething = true;
    }
    // Curacion (Recover...): falla con los PS llenos.
    if (mv.healNum > 0) {
        BattlePokemon& t = team[tgt][active[tgt]];
        if (t.hp >= t.stats[StatHp]) {
            Event e;
            e.type = EventType::Failed;
            e.side = side;
            e.otherSide = foe;
            e.moveId = mv.id;
            e.text = "heal";
            Emit(e);
            return;
        }
        const int amount = RoundRatio(static_cast<long long>(t.stats[StatHp]) * mv.healNum, mv.healDen);
        const int before = t.hp;
        t.hp += amount;
        if (t.hp > t.stats[StatHp]) t.hp = t.stats[StatHp];
        Event e;
        e.type = EventType::Heal;
        e.side = tgt;
        e.moveId = mv.id;
        e.value = t.hp - before;
        Emit(e);
        didSomething = true;
    }
    if (!mv.volatileStatus.empty()) {
        if (mv.volatileStatus == "confusion") {
            if (ApplyVolatileConfusion(tgt)) didSomething = true;
        } else if (mv.volatileStatus == "flinch") {
            team[tgt][active[tgt]].flinch = true;
            didSomething = true;
        }
    }
    if (!mv.status.empty()) {
        const Status st = StatusFromCode(mv.status);
        if (st != Status::None) {
            if (ApplyStatus(tgt, st)) didSomething = true;
            else statusMoveFailed = true;
        }
    }
    // Movimientos de estado con efectos que el motor modela (etapas, curación, confusión/flinch, estado primario).
    const bool hasModeledEffect = !mv.boosts.empty() || mv.healNum > 0 ||
                                  mv.volatileStatus == "confusion" || mv.volatileStatus == "flinch" ||
                                  !mv.status.empty();
    if (!hasModeledEffect) {
        // Sin efectos modelados (Splash, Celebrate, Protect, Sustituto...): en Showdown no cuentan como
        // movimiento fallido para Stomping Tantrum/Temper Flare (sondas con Splash y Protect).
        turnMoveResult[side] = 1;
    } else if (!didSomething || statusMoveFailed) {
        // Si el estado primario falla, Showdown da el movimiento por fallido aunque las etapas se apliquen
        // (Toxic Thread: baja Velocidad y luego falla el veneno -> moveThisTurnResult = false).
        Event e;
        e.type = EventType::Failed;
        e.side = side;
        e.otherSide = foe;
        e.moveId = mv.id;
        e.text = "noeffect";
        Emit(e);
    } else {
        turnMoveResult[side] = 1;
    }
}

void Battle::ApplyEndOfTurn() {
    // Habilidad Shed Skin (Showdown onResidualOrder 5, antes de veneno/quemadura 9/10): 33% de curar el estado.
    {
        std::vector<int> shed;
        for (int s = 0; s < 2; ++s) {
            const BattlePokemon& p = team[s][active[s]];
            if (!p.fainted && p.status != Status::None && p.abilityId == "shedskin") shed.push_back(s);
        }
        if (shed.size() == 2) {
            const int sp0 = EffectiveSpeed(data, team[shed[0]][active[shed[0]]]);
            const int sp1 = EffectiveSpeed(data, team[shed[1]][active[shed[1]]]);
            if (sp1 > sp0) std::swap(shed[0], shed[1]);
        }
        for (int s : shed) {
            BattlePokemon& p = team[s][active[s]];
            if (rng.Random(100) < 33) {
                const Status old = p.status;
                p.status = Status::None;
                p.statusCounter = 0;
                Event e;
                e.type = EventType::StatusCured;
                e.side = s;
                e.status = old;
                Emit(e);
            }
        }
    }
    // Restos (residual order 5, suborder 4): justo despues de Shed Skin (5,3) y antes de veneno/quemadura (9/10).
    {
        int orderL[2] = {0, 1};
        const int sp0 = team[0][active[0]].fainted ? -1 : EffectiveSpeed(data, team[0][active[0]]);
        const int sp1 = team[1][active[1]].fainted ? -1 : EffectiveSpeed(data, team[1][active[1]]);
        if (sp1 > sp0) std::swap(orderL[0], orderL[1]);
        for (int k = 0; k < 2; ++k) {
            const int s = orderL[k];
            BattlePokemon& p = team[s][active[s]];
            if (p.fainted || p.itemId != "leftovers") continue;
            if (p.hp >= p.stats[StatHp]) continue;
            int amount = p.stats[StatHp] / 16;
            if (amount < 1) amount = 1;
            const int before = p.hp;
            p.hp += amount;
            if (p.hp > p.stats[StatHp]) p.hp = p.stats[StatHp];
            Event e;
            e.type = EventType::Heal;
            e.side = s;
            e.value = p.hp - before;
            e.text = "leftovers";
            Emit(e);
        }
    }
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
        ticks.push_back({s, order, EffectiveSpeed(data, p)});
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
        if (p.abilityId == "magicguard") continue; // sin dano residual (el contador de toxico ya se actualizo)
        p.hp -= dmg;
        if (p.hp < 0) p.hp = 0;
        p.hurtThisTurn = true;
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
        } else {
            TrySitrus(tk.side); // Update tras el dano residual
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
        pendingMove[0] = pendingMove[1] = false;
        // Primero entran todos los reemplazos y despues se disparan las habilidades de entrada (Intimidate)
        // en orden de velocidad de los que entran (Showdown completa los cambios antes de los Start).
        std::vector<int> entered;
        for (int s = 0; s < 2; ++s) {
            if (NeedsReplacement(s)) {
                SwitchIn(s, c[s].index, false);
                // En Showdown el reemplazo ocurre antes del endTurn, que limpia newlySwitched: en el turno
                // siguiente el que entro por reemplazo NO cuenta como recien cambiado (sonda payback_after_replacement).
                team[s][active[s]].newlySwitched = false;
                entered.push_back(s);
            }
        }
        if (entered.size() == 2) {
            const int sp0 = EffectiveSpeed(data, team[entered[0]][active[entered[0]]]);
            const int sp1 = EffectiveSpeed(data, team[entered[1]][active[entered[1]]]);
            if (sp1 > sp0) std::swap(entered[0], entered[1]);
        }
        for (int s : entered) ApplyIntimidate(s);
        return;
    }

    const Choice c[2] = {chosen[0], chosen[1]};
    chosen[0] = Choice{};
    chosen[1] = Choice{};
    pendingMove[0] = pendingMove[1] = false;
    turnMoveResult[0] = turnMoveResult[1] = 0;

    // --- Fase 1: cambios voluntarios (siempre antes que los movimientos) ---
    struct Swap {
        int side;
        int teamIndex;
        int speed;
    };
    std::vector<Swap> swaps;
    for (int s = 0; s < 2; ++s) {
        if (c[s].kind == ChoiceKind::Switch && IsValidSwitchChoice(s, c[s].index)) {
            swaps.push_back({s, c[s].index, EffectiveSpeed(data, Get(s))});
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
        pendingMove[s] = true; // aun tiene su movimiento por resolver (queue.willMove)
        const BattlePokemon& p = team[s][active[s]];
        prio[s] = data.Move(p.moveIds[c[s].index]).priority;
        speed[s] = EffectiveSpeed(data, p);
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
        const int s = order[k];
        ResolveAction(s, c[s].index);
        pendingMove[s] = false;
    }

    if (winner < 0) ApplyEndOfTurn();
    // Limpieza de fin de turno (como endTurn de Showdown): el flinch solo dura el turno en que se aplica;
    // moveLastTurnResult recibe el resultado de este turno; se limpian los estados "de este turno".
    for (int s = 0; s < 2; ++s) {
        BattlePokemon& p = team[s][active[s]];
        p.flinch = false;
        p.newlySwitched = false;
        p.hurtThisTurn = false;
        p.hitByFoeThisTurn = false;
        p.lastTurnMoveFailed = (turnMoveResult[s] == 2);
        turnMoveResult[s] = 0;
        pendingMove[s] = false;
    }
    turnCount++;

    Event end;
    end.type = EventType::TurnEnd;
    Emit(end);
}

} // namespace cc
