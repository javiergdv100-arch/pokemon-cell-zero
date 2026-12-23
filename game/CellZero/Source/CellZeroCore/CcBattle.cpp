#include "CcBattle.h"

#include <algorithm>
#include <stdexcept>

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

const char* WeatherCode(Weather w) {
    switch (w) {
        case Weather::Sun: return "sun";
        case Weather::Rain: return "rain";
        case Weather::Sand: return "sand";
        case Weather::Snow: return "snow";
        case Weather::Hail: return "hail";
        case Weather::DesolateLand: return "desolateland";
        case Weather::PrimordialSea: return "primordialsea";
        case Weather::DeltaStream: return "deltastream";
        default: return "";
    }
}

// Acepta los codigos del motor y los ids de Showdown ("SunnyDay","RainDance","Sandstorm","snowscape","hail",
// "DesolateLand","PrimordialSea","DeltaStream", sin distinguir mayusculas).
Weather WeatherFromCode(const std::string& code) {
    std::string c;
    c.reserve(code.size());
    for (char ch : code) c.push_back((ch >= 'A' && ch <= 'Z') ? static_cast<char>(ch - 'A' + 'a') : ch);
    if (c == "sun" || c == "sunnyday") return Weather::Sun;
    if (c == "rain" || c == "raindance") return Weather::Rain;
    if (c == "sand" || c == "sandstorm") return Weather::Sand;
    if (c == "snow" || c == "snowscape") return Weather::Snow;
    if (c == "hail") return Weather::Hail;
    if (c == "desolateland") return Weather::DesolateLand;
    if (c == "primordialsea") return Weather::PrimordialSea;
    if (c == "deltastream") return Weather::DeltaStream;
    return Weather::None;
}

const char* TerrainCode(Terrain t) {
    switch (t) {
        case Terrain::Electric: return "electric";
        case Terrain::Grassy: return "grassy";
        case Terrain::Psychic: return "psychic";
        case Terrain::Misty: return "misty";
        default: return "";
    }
}

Terrain TerrainFromCode(const std::string& code) {
    std::string c;
    c.reserve(code.size());
    for (char ch : code) {
        if (ch == ' ' || ch == '_' || ch == '-') continue;
        c.push_back((ch >= 'A' && ch <= 'Z') ? static_cast<char>(ch - 'A' + 'a') : ch);
    }
    if (c == "electric" || c == "electricterrain") return Terrain::Electric;
    if (c == "grassy" || c == "grassyterrain") return Terrain::Grassy;
    if (c == "psychic" || c == "psychicterrain") return Terrain::Psychic;
    if (c == "misty" || c == "mistyterrain") return Terrain::Misty;
    return Terrain::None;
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

void Prng::SetState(uint64_t s) {
    if (s == 0) throw std::invalid_argument("Prng: estado 0 invalido (xorshift64* se quedaria en 0)");
    state = s;
}

bool Prng::GetRngState(RngState& out) const {
    out = RngState{};
    out.kind = "prng";
    out.prngState = state;
    return true;
}

bool Prng::SetRngState(const RngState& in) {
    if (in.kind != "prng" || in.prngState == 0) return false;
    state = in.prngState;
    return true;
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

std::vector<int> ScriptedRng::RemainingValues() const {
    return std::vector<int>(queue.begin(), queue.end());
}

void ScriptedRng::SetValues(std::vector<int> values, int overdrawCount) {
    if (overdrawCount < 0) throw std::invalid_argument("ScriptedRng: overdraws negativo");
    queue.assign(values.begin(), values.end());
    overdraws = overdrawCount;
}

bool ScriptedRng::GetRngState(RngState& out) const {
    out = RngState{};
    out.kind = "scripted";
    out.scriptValues.assign(queue.begin(), queue.end());
    out.scriptOverdraws = overdraws;
    return true;
}

bool ScriptedRng::SetRngState(const RngState& in) {
    if (in.kind != "scripted" || in.scriptOverdraws < 0) return false;
    queue.assign(in.scriptValues.begin(), in.scriptValues.end());
    overdraws = in.scriptOverdraws;
    return true;
}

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

namespace {

// M1l-a: volatiles que se pierden al salir/entrar (Showdown clearVolatile no emite mensajes al cambiar).
void ClearSwitchVolatiles(BattlePokemon& p) {
    p.subHp = -1;
    p.protectKind.clear();
    p.stallTurns = 0;
    p.stallCounter = 0;
    p.lastMoveId.clear();
    p.activeTurns = 0;
    p.leechSeed = false;
    p.leechSeedSourceSide = -1;
    p.leechSeedSourceSlot = -1;
    p.partialTrapTurns = 0;
    p.partialTrapMove.clear();
    p.partialTrapDivisor = 8;
    p.partialTrapSourceSide = -1;
    p.partialTrapSourceTeam = -1;
    // M1g3 (habilidades L2): volatiles ligados a habilidad que se pierden al salir/entrar.
    p.flashFire = false;
    p.truantSkip = false;
    p.unburdenActive = false;
    p.slowStartTurns = 0;
    p.supremeOverlordFallen = 0;
    p.opportunistReady = false;
    for (int i = 0; i < BoostCount; ++i) p.opportunistBoosts[i] = 0;
    p.healBerryBlock = false;
    // M1l-f: volatiles de trapping/soporte
    p.boundTrapMove.clear();
    p.boundTrapSourceSide = -1;
    p.boundTrapSourceTeam = -1;
    p.octolockMove.clear();
    p.octolockSourceSide = -1;
    p.octolockSourceTeam = -1;
    p.noRetreat = false;
    p.gastroacid = false;
    p.statsLoweredThisTurn = false;
    // M1l-b: volatiles de control/Curse/Perish/Yawn/Destiny Bond
    p.cursed = false;
    p.tauntTurns = 0;
    p.encoreMoveId.clear();
    p.encoreTurns = 0;
    p.disableMoveId.clear();
    p.disableTurns = 0;
    p.torment = false;
    p.imprison = false;
    p.perishTurns = 0;
    p.yawnTurns = 0;
    p.destinyBond = false;
    // M1k: volatiles propios (Z redirect, capas G-Max Chi Strike, tracking de ultimo movimiento)
    p.followMe = false;
    p.tailwind = false;
    p.gmaxChiStrikeLayers = 0;
    p.lastMoveBaseId.clear();
    p.lastMoveWasZ = false;
    p.lastMoveWasMax = false;
    // M1l-e: contador de acciones de movimiento, focuspunch, prepare de Chilly Reception y phazing pendiente
    p.activeMoveActions = 0;
    p.focusPunch = false;
    p.focusPunchLost = false;
    p.chillyPrepare = false;
    p.forceSwitchFlag = false;
    // M1m: volatiles multi-ranura
    p.helpingHandStacks = 0;
    p.ragePowder = false;
    p.followMeOrder = 0;
    p.ragePowderOrder = 0;
    p.allySwitchCounter = 0;
    p.allySwitchTurns = 0;
    p.attackedByMask[0] = 0;
    p.attackedByMask[1] = 0;
    p.lastMoveTargetSide = -1;
    p.lastMoveTargetSlot = -1;
    p.lastMoveTargetLoc = 0;
    p.lastFoeAttackerSide = -1;
    p.lastFoeAttackerSlot = -1;
    // M1l-d: volatiles de turno/Stockpile/Fling
    p.stockpileLayers = 0;
    p.stockpileDefDebt = 0;
    p.stockpileSpdDebt = 0;
    p.counterArmed = false;
    p.counterDamage = 0;
    p.counterHasTarget = false;
    p.mirrorCoatArmed = false;
    p.mirrorCoatDamage = 0;
    p.mirrorCoatHasTarget = false;
    p.lastDamagedByDamage = 0;
    p.lastDamagedByThisTurn = false;
    p.flingPending = false;
}

// M1l-f: habilidad efectiva (Gastro Acid suprime la habilidad mientras el volatil gastroacid este activo).
const std::string& EffAbility(const BattlePokemon& p) {
    static const std::string kNone;
    return p.gastroacid ? kNone : p.abilityId;
}

const ItemData* FindItem(const CcData& data, const std::string& id) {
    if (id.empty()) return nullptr;
    auto it = data.items.find(id);
    return it == data.items.end() ? nullptr : &it->second;
}

// toID de Showdown (minusculas y solo [a-z0-9]).
std::string ToIdLocal(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        if (c >= 'A' && c <= 'Z') out.push_back(static_cast<char>(c - 'A' + 'a'));
        else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) out.push_back(c);
    }
    return out;
}

std::string ToLowerLocal(const std::string& s) {
    std::string out = s;
    for (char& c : out) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return out;
}

// Forma Mega/Ultra cacheada al iniciar (Showdown: canMegaEvo || canUltraBurst, una vez en el constructor).
// Rayquaza: primera otherForme Mega con requiredMove presente en los 4 movimientos base y sin cristal Z.
// Piedra Mega: item.megaStone[especie actual] (si la mega destino es gen >= 9) o item.megaStone[especie base].
// Ultra Burst: Necrozma-Dusk-Mane / Necrozma-Dawn-Wings + Ultranecrozium Z -> Necrozma-Ultra.
std::string ComputeMegaFormId(const CcData& data, const BattlePokemon& p) {
    const std::string& baseId = p.baseSpeciesId;
    const ItemData* item = FindItem(data, p.itemId);
    const bool itemZ = item && item->hasZMove;
    // 1) Rayquaza-like (requiredMove en los movimientos base; sin cristal Z)
    if (!itemZ) {
        for (const auto& kv : data.species) {
            const SpeciesData& s = kv.second;
            if (!s.isMega || s.requiredMove.empty()) continue;
            if (s.changesFrom != baseId && s.changesFrom != p.speciesId) continue;
            bool hasMove = false;
            for (const std::string& mv : p.moveIds) {
                if (!mv.empty() && mv == s.requiredMove) { hasMove = true; break; }
            }
            if (hasMove) return s.id;
        }
    }
    // 2) Piedra Mega (solo si el objeto tiene megaStone)
    if (item && !item->megaStone.empty()) {
        auto it = item->megaStone.find(p.speciesId);
        if (it != item->megaStone.end()) {
            auto sit = data.species.find(it->second);
            if (sit != data.species.end() && sit->second.gen >= 9) return it->second;
        }
        auto bit = item->megaStone.find(baseId);
        if (bit != item->megaStone.end() && bit->second != p.speciesId) {
            if (data.species.find(bit->second) != data.species.end()) return bit->second;
        }
    }
    // 3) Ultra Burst
    const std::string& sid = p.speciesId;
    if ((sid == "necrozmaduskmane" || sid == "necrozmadawwings" || baseId == "necrozmaduskmane" ||
         baseId == "necrozmadawwings") && p.itemId == "ultranecroziumz") {
        return "necrozmaultra";
    }
    return "";
}

} // namespace

void InitBattlePokemon(const CcData& data, BattlePokemon& p) {
    if (p.baseSpeciesId.empty()) p.baseSpeciesId = p.speciesId;
    if (p.teraType.empty()) {
        const SpeciesData& baseSp = data.Species(p.baseSpeciesId);
        p.teraType = baseSp.types.empty() ? "normal" : baseSp.types[0];
    } else {
        p.teraType = ToLowerLocal(p.teraType);
    }
    p.megaFormId = ComputeMegaFormId(data, p);
    p.teraTypeActive.clear();
    p.terastallized = false;
    p.megad = false;
    p.primal = false;
    p.dynamaxed = false;
    p.dynamaxTurns = 0;
    p.stellarBoosted.fill(false);
    p.gmaxChiStrikeLayers = 0;
    p.protectKind.clear();
    p.stallCounter = 0;
    p.stallTurns = 0;
    p.focusEnergy = false;
    p.followMe = false;
    p.tailwind = false;
    if (p.dynamaxLevel < 0) p.dynamaxLevel = 0;
    if (p.dynamaxLevel > 10) p.dynamaxLevel = 10;
    const SpeciesData& sp = data.Species(p.speciesId);
    for (int i = 0; i < StatCount; ++i) {
        p.stats[i] = CalcBattleStat(data, sp, i, p.level, p.iv[i], p.ev[i], p.natureId);
    }
    // Shedinja siempre tiene 1 PS (numero 292), como en Showdown (statModify especial).
    if (sp.num == 292) p.stats[StatHp] = 1;
    p.baseMaxHp = p.stats[StatHp];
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
    p.lastTurnMoveSucceeded = false;
    p.swordBoostUsed = false;
    p.shieldBoostUsed = false;
    p.syrupUsed = false;

    p.focusEnergy = false;
    p.gemActive = false;
    p.micleBerry = false;
    p.micleBerryTurns = 0;
    p.mirrorHerbReady = false;
    for (int i = 0; i < BoostCount; ++i) p.mirrorHerbBoosts[i] = 0;
    p.metronomeLastMove.clear();
    p.metronomeCount = 0;
    p.choiceLockSlot = -1;
    p.sideFaintedLastTurn = false; // M1l-f: espejo de faintedLastTurn del lado (lo sincroniza FinishTurn)
    ClearSwitchVolatiles(p); // M1l-a/M1k/M1l-b/M1l-d/M1l-f: subHp/protectKind/stall/lastMoveId/activeTurns, Z/G-Max, volatiles M1l-b, stockpile/fling/counter, trapping/soporte; M1g3: volatiles L2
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

namespace {

// Exponento de eficacia de Showdown (getEffectiveness: +1 debil, -1 resiste, 0 neutro/inmune) de un tipo defensor.
int TypeExponent(double m) {
    if (m >= 1.5) return 1;
    if (m > 0.0 && m < 1.0) return -1;
    return 0;
}

// Multiplicador 2^exponente (exponente de un tipo: -1..2).
double TypeExpMult(int e) {
    return e >= 0 ? static_cast<double>(1 << e) : 1.0 / static_cast<double>(1 << (-e));
}

// Eficacia de tipos de un movimiento concreto aplicando onEffectiveness de Showdown: Freeze-Dry trata Agua como
// debil (exponente +1, x2 en vez de x0.5 de Hielo); Flying Press combina Lucha + Volador por tipo defensor
// (getEffectiveness(Fighting) + getEffectiveness(Flying)). Devuelve el producto de multiplicadores por tipo
// (0 si hay inmunidad del tipo base del movimiento).
double MoveTypeEffectiveness(const CcData& data, const MoveData& move, const std::vector<std::string>& defTypes) {
    const bool flyingPress = (move.id == "flyingpress");
    const bool freezeDry = (move.id == "freezedry");
    double eff = 1.0;
    for (const std::string& dt : defTypes) {
        const TypeData& td = data.Type(dt);
        auto taken = [&td](const std::string& t) -> double {
            auto it = td.damageTaken.find(t);
            return it != td.damageTaken.end() ? it->second : 1.0;
        };
        const double m = taken(move.type);
        if (m <= 0.0) return 0.0;
        if (freezeDry && dt == "water") {
            eff *= 2.0;
        } else if (flyingPress) {
            eff *= TypeExpMult(TypeExponent(m) + TypeExponent(taken("flying")));
        } else {
            eff *= m;
        }
    }
    return eff;
}

// Revision M1k: eficacia con clima; Delta Stream neutraliza las debilidades del tipo Volador (onEffectiveness).
double MoveTypeEffectivenessWeather(const CcData& data, const MoveData& move, const std::vector<std::string>& defTypes, Weather weather) {
    double eff = MoveTypeEffectiveness(data, move, defTypes);
    if (weather == Weather::DeltaStream) {
        eff = 1.0;
        for (const std::string& dt : defTypes) {
            const TypeData& td = data.Type(dt);
            auto taken = [&td](const std::string& t) -> double {
                auto it = td.damageTaken.find(t);
                return it != td.damageTaken.end() ? it->second : 1.0;
            };
            const double m = taken(move.type);
            if (m <= 0.0) return 0.0;
            double mult = 1.0;
            if (move.id == "freezedry" && dt == "water") mult = 2.0;
            else if (move.id == "flyingpress") mult = TypeExpMult(TypeExponent(m) + TypeExponent(taken("flying")));
            else mult = (dt == "flying" && m > 1.0) ? 1.0 : m;
            eff *= mult;
        }
    }
    return eff;
}

} // namespace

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

// PS maximo sin el x2 de Dynamax (Showdown baseMaxhp); baseMaxHp ya refleja Mega/Primal; fallback stats.hp.
int BaseMaxHp(const BattlePokemon& p) { return p.baseMaxHp > 0 ? p.baseMaxHp : p.stats[StatHp]; }

// Clima efectivo de un Pokemon (Utility Umbrella ignora sol, lluvia y climas extremos Desolate Land/Primordial
// Sea; arena/nieve/granizo/Delta Stream no cambian; Klutz anula el paraguas como cualquier objeto).
Weather EffectiveWeatherFor(Weather fieldWeather, const BattlePokemon& p) {
    if (EffAbility(p) != "klutz" && p.itemId == "utilityumbrella" &&
        (fieldWeather == Weather::Sun || fieldWeather == Weather::Rain ||
         fieldWeather == Weather::DesolateLand || fieldWeather == Weather::PrimordialSea)) return Weather::None;
    return fieldWeather;
}

namespace {
bool ItemActive(const BattlePokemon& p);
}

// Velocidad efectiva: etapas; modificadores de velocidad (Choice Scarf, objetos de peso/velocidad y habilidades de
// clima x2, Quick Feet, Unburden, Slow Start) encadenados como chainModify y aplicados una vez con modify; despues
// la paralisis x50/100 truncando (Quick Feet la ignora). Klutz anula los objetos.
int EffectiveSpeed(const CcData&, const BattlePokemon& p, Weather weather) {
    int v = StagedStat(p, StatSpe);
    const Weather effWeather = EffectiveWeatherFor(weather, p);
    int mod = 4096;
    // M1k revision: en Dynamax solo se suprime Choice Scarf (Macho Brace, Power items, Iron Ball y Quick Powder siguen).
    // Klutz anula todos los objetos.
    if (ItemActive(p) && !p.dynamaxed && p.itemId == "choicescarf") mod = ChainMod(mod, 6144);
    if (ItemActive(p) &&
        (p.itemId == "machobrace" || p.itemId == "poweranklet" || p.itemId == "powerband" ||
         p.itemId == "powerbelt" || p.itemId == "powerbracer" || p.itemId == "powerlens" ||
         p.itemId == "powerweight" || p.itemId == "ironball")) {
        mod = ChainMod(mod, 2048);
    }
    if (ItemActive(p) && p.itemId == "quickpowder" && p.speciesId == "ditto") mod = ChainMod(mod, 8192);
    if (p.tailwind) mod = ChainMod(mod, 8192); // M1k: Tailwind x2
    if ((EffAbility(p) == "swiftswim" && (effWeather == Weather::Rain || effWeather == Weather::PrimordialSea)) ||
        (EffAbility(p) == "chlorophyll" && (effWeather == Weather::Sun || effWeather == Weather::DesolateLand)) ||
        (EffAbility(p) == "sandrush" && effWeather == Weather::Sand) ||
        (EffAbility(p) == "slushrush" && (effWeather == Weather::Snow || effWeather == Weather::Hail))) {
        mod = ChainMod(mod, 8192);
    }
    if (EffAbility(p) == "quickfeet" && p.status != Status::None) mod = ChainMod(mod, 6144);
    if (p.unburdenActive && p.itemId.empty()) mod = ChainMod(mod, 8192);
    if (EffAbility(p) == "slowstart" && p.slowStartTurns > 0) mod = ChainMod(mod, 2048);
    if (mod != 4096) v = ModifyDamage(v, mod);
    if (p.status == Status::Paralysis && EffAbility(p) != "quickfeet") v = (v * 50) / 100;
    return v;
}

namespace {

// Indice del tipo en stellarBoosted[]: 18 tipos en orden alfabetico + "stellar" = 18.
int TypeBoostIndex(const std::string& t) {
    static const char* names[19] = {"bug", "dark", "dragon", "electric", "fairy", "fighting", "fire", "flying", "ghost",
                                    "grass", "ground", "ice", "normal", "poison", "psychic", "rock", "steel", "water", "stellar"};
    for (int i = 0; i < 19; ++i) {
        if (t == names[i]) return i;
    }
    return -1;
}

} // namespace

std::vector<std::string> CurrentTypes(const CcData& data, const BattlePokemon& p) {
    const SpeciesData& sp = data.Species(p.speciesId);
    if (p.terastallized && !p.teraTypeActive.empty() && p.teraTypeActive != "stellar") {
        return std::vector<std::string>{p.teraTypeActive};
    }
    return sp.types;
}

bool HasCurrentType(const CcData& data, const BattlePokemon& p, const std::string& type) {
    const std::vector<std::string> types = CurrentTypes(data, p);
    return std::find(types.begin(), types.end(), type) != types.end();
}

namespace {

// Regla de Showdown isGrounded: Iron Ball grounded; sin tipo Volador (tipos actuales, cuenta Tera), Levitate ni
// Globo Helio (Klutz anula Iron Ball y Globo Helio).
bool IsGroundedMon(const CcData& data, const BattlePokemon& p) {
    if (ItemActive(p) && p.itemId == "ironball") return true;
    if (HasCurrentType(data, p, "flying")) return false;
    if (EffAbility(p) == "levitate") return false;
    if (ItemActive(p) && p.itemId == "airballoon") return false;
    return true;
}

// Prioridad efectiva del movimiento: dato + Grassy Glide (+1 en Grassy Terrain con usuario grounded) + ModifyPriority
// de Showdown (Prankster +1 a Estado, Gale Wings +1 a Volador a PS lleno, Triage +3 a flags.heal). Sin fraccional.
int MovePriority(const CcData& data, const MoveData& mv, const BattlePokemon& user, Terrain terrain) {
    int p = mv.priority;
    if (mv.id == "grassyglide" && terrain == Terrain::Grassy && IsGroundedMon(data, user)) p += 1;
    if (EffAbility(user) == "prankster" && mv.category == "Status") p += 1;
    if (EffAbility(user) == "galewings" && mv.type == "flying" && user.hp == user.stats[StatHp]) p += 1;
    if (EffAbility(user) == "triage" && mv.heal) p += 3;
    return p;
}

// --- Tablas de objetos por id (M1h2/M1h3/M1h5) ---

// Cintas de tipo (18), placas (17) e inciensos (5): 1.2x (4915/4096) en BasePower prioridad 15.
const char* TypeBoostItemType(const std::string& id) {
    static const std::map<std::string, const char*> table = {
        // cintas de tipo
        {"charcoal", "fire"}, {"mysticwater", "water"}, {"magnet", "electric"}, {"miracleseed", "grass"},
        {"nevermeltice", "ice"}, {"blackbelt", "fighting"}, {"blackglasses", "dark"}, {"sharpbeak", "flying"},
        {"hardstone", "rock"}, {"spelltag", "ghost"}, {"dragonfang", "dragon"}, {"metalcoat", "steel"},
        {"twistedspoon", "psychic"}, {"poisonbarb", "poison"}, {"softsand", "ground"}, {"silkscarf", "normal"},
        {"fairyfeather", "fairy"}, {"silverpowder", "bug"},
        // placas
        {"dracoplate", "dragon"}, {"dreadplate", "dark"}, {"earthplate", "ground"}, {"fistplate", "fighting"},
        {"flameplate", "fire"}, {"icicleplate", "ice"}, {"insectplate", "bug"}, {"ironplate", "steel"},
        {"meadowplate", "grass"}, {"mindplate", "psychic"}, {"pixieplate", "fairy"}, {"skyplate", "flying"},
        {"splashplate", "water"}, {"spookyplate", "ghost"}, {"stoneplate", "rock"}, {"toxicplate", "poison"},
        {"zapplate", "electric"},
        // inciensos
        {"seaincense", "water"}, {"waveincense", "water"}, {"rockincense", "rock"}, {"roseincense", "grass"},
        {"oddincense", "psychic"},
    };
    auto it = table.find(id);
    return it == table.end() ? nullptr : it->second;
}

// Orbes/cristales/mascaras de especie: 1.2x (4915/4096) en BasePower prioridad 15 si especie y tipo coinciden.
bool SpeciesOrbBoosts(const CcData& data, const BattlePokemon& att, const std::string& itemId, const std::string& moveType) {
    const int num = data.Species(att.speciesId).num;
    if (itemId == "adamantorb" || itemId == "adamantcrystal") {
        return num == 483 && (moveType == "steel" || moveType == "dragon");
    }
    if (itemId == "lustrousorb" || itemId == "lustrousglobe") {
        return num == 484 && (moveType == "water" || moveType == "dragon");
    }
    if (itemId == "griseousorb" || itemId == "griseouscore") {
        return num == 487 && (moveType == "ghost" || moveType == "dragon");
    }
    if (itemId == "souldew") {
        return (num == 380 || num == 381) && (moveType == "psychic" || moveType == "dragon");
    }
    if (itemId == "wellspringmask") return att.speciesId == "ogerponwellspring" || att.speciesId == "ogerponwellspringtera";
    if (itemId == "hearthflamemask") return att.speciesId == "ogerponhearthflame" || att.speciesId == "ogerponhearthflametera";
    if (itemId == "cornerstonemask") return att.speciesId == "ogerponcornerstone" || att.speciesId == "ogerponcornerstonetera";
    return false;
}

// Bayas de resistencia (M1h2): tipo que reducen y si exigen multiplicador neto > 1 (Chilan no).
struct ResistBerryInfo {
    const char* type;
    bool needsSE;
};

const ResistBerryInfo* ResistBerryItem(const std::string& id) {
    static const std::map<std::string, ResistBerryInfo> table = {
        {"occaberry", {"fire", true}},      {"passhoberry", {"water", true}},   {"wacanberry", {"electric", true}},
        {"rindoberry", {"grass", true}},    {"yacheberry", {"ice", true}},      {"chopleberry", {"fighting", true}},
        {"kebiaberry", {"poison", true}},   {"shucaberry", {"ground", true}},   {"cobaberry", {"flying", true}},
        {"payapaberry", {"psychic", true}}, {"tangaberry", {"bug", true}},      {"chartiberry", {"rock", true}},
        {"kasibberry", {"ghost", true}},    {"habanberry", {"dragon", true}},   {"colburberry", {"dark", true}},
        {"babiriberry", {"steel", true}},   {"roseliberry", {"fairy", true}},   {"chilanberry", {"normal", false}},
    };
    auto it = table.find(id);
    return it == table.end() ? nullptr : &it->second;
}

// Gemas (M1h4): tipo que potencian (5325/4096 en BasePower prioridad 14 via volatil gem).
const char* GemItemType(const std::string& id) {
    static const std::map<std::string, const char*> table = {
        {"normalgem", "normal"}, {"firegem", "fire"}, {"watergem", "water"}, {"electricgem", "electric"},
        {"grassgem", "grass"}, {"icegem", "ice"}, {"fightinggem", "fighting"}, {"poisongem", "poison"},
        {"groundgem", "ground"}, {"flyinggem", "flying"}, {"psychicgem", "psychic"}, {"buggem", "bug"},
        {"rockgem", "rock"}, {"ghostgem", "ghost"}, {"dragongem", "dragon"}, {"darkgem", "dark"},
        {"steelgem", "steel"}, {"fairygem", "fairy"},
    };
    auto it = table.find(id);
    return it == table.end() ? nullptr : it->second;
}

// Objetos de especie que duplican una stat ofensiva/defensiva (M1h5): devuelve modificador 4096 o 8192.
int SpeciesStatItemMod(const BattlePokemon& p, const std::string& itemId, int statIdx) {
    const std::string& sid = p.speciesId;
    const bool isPikachu = sid.rfind("pikachu", 0) == 0;
    const bool isCuboneOrMarowak = sid == "cubone" || sid.rfind("marowak", 0) == 0;
    if (itemId == "lightball" && isPikachu && (statIdx == StatAtk || statIdx == StatSpa)) return 8192;
    if (itemId == "thickclub" && isCuboneOrMarowak && statIdx == StatAtk) return 8192;
    if (itemId == "deepseatooth" && sid == "clamperl" && statIdx == StatSpa) return 8192;
    if (itemId == "deepseascale" && sid == "clamperl" && statIdx == StatSpd) return 8192;
    if (itemId == "metalpowder" && sid == "ditto" && statIdx == StatDef) return 8192;
    return 4096;
}

// Aplica ModifyDamage a un valor con el modificador encadenado.
int CritItemBonus(const BattlePokemon& att) {
    const std::string& id = att.itemId;
    const std::string& sid = att.speciesId;
    if (id == "scopelens" || id == "razorclaw") return 1;
    if (id == "luckypunch" && sid == "chansey") return 2;
    if (id == "stick" && (sid == "farfetchd" || sid == "farfetchdgalar")) return 2;
    if (id == "leek" && (sid == "farfetchd" || sid == "farfetchdgalar" || sid == "sirfetchd")) return 2;
    return 0;
}

// Klutz (M1g3): el objeto del portador no tiene efecto (ignoringItem de Showdown). Los checks de tenencia
// (Botas Ligeras, rocas de clima, Light Clay, Terrain Extender, Utility Umbrella) no se suprimen.
bool ItemActive(const BattlePokemon& p) {
    return EffAbility(p) != "klutz";
}

// Movimientos con hasCrashDamage en Showdown 0.11.11 (Reckless).
bool IsCrashDamageMove(const std::string& id) {
    return id == "axekick" || id == "highjumpkick" || id == "jumpkick" || id == "supercellslam";
}

// Movimientos con hasSheerForceBoost en Showdown 0.11.11 (sin secondaries en datos pero +1.3 de Sheer Force).
bool IsSheerForceBoostMove(const std::string& id) {
    return id == "electroshot" || id == "orderup";
}

// flags.cantsuppress de abilities.js (Mummy, Lingering Aroma, Wandering Spirit/skillSwap).
bool AbilityCantSuppress(const std::string& id) {
    static const char* list[] = {"asoneglastrier", "asonespectrier", "battlebond", "comatose", "disguise",
                                 "gulpmissile", "iceface", "multitype", "powerconstruct", "rkssystem",
                                 "schooling", "shieldsdown", "stancechange", "terashift", "zenmode", "zerotohero"};
    for (const char* x : list) if (id == x) return true;
    return false;
}

// flags.failskillswap de abilities.js (Wandering Spirit / skillSwap).
bool AbilityFailsSkillSwap(const std::string& id) {
    static const char* list[] = {"asoneglastrier", "asonespectrier", "battlebond", "comatose", "commander",
                                 "disguise", "embodyaspectcornerstone", "embodyaspecthearthflame", "embodyaspectteal",
                                 "embodyaspectwellspring", "hungerswitch", "iceface", "illusion", "multitype",
                                 "neutralizinggas", "poisonpuppeteer", "powerconstruct", "protosynthesis",
                                 "quarkdrive", "rkssystem", "schooling", "shieldsdown", "stancechange",
                                 "teraformzero", "terashell", "terashift", "wonderguard", "zenmode", "zerotohero"};
    for (const char* x : list) if (id == x) return true;
    return false;
}

} // namespace

namespace {

// Nucleo de CalcDamage (fusion M1g2/M1h + M1k): incluye el contexto de M1k (Tera/Z/Max/Protect) y la logica
// de objetos/habilidades de L1. defender es mutable para consumir bayas de resistencia (consumeItems = true
// solo en batalla real; la API publica CalcDamage usa copias y no consume).
int CalcDamageImpl(const CcData& data, BattlePokemon& attacker, BattlePokemon& defender,
                   const MoveData& move, bool crit, int roll, int basePower, Weather weather, const FieldMods& field,
                   bool consumeItems, DamageContext& ctx) {
    if (!move.IsDamaging()) return 0;
    const bool physical = (move.category == "Physical");
    const bool attGrounded = IsGroundedMon(data, attacker);
    const bool defGrounded = IsGroundedMon(data, defender);
    // Punching Glove borra flags.contact de los movimientos de puno (afecta a Tough Claws/Fluffy, no a Protective Pads).
    // Long Reach (M1g3): los movimientos de contacto del portador no cuentan como contacto.
    const bool effContact = move.contact && EffAbility(attacker) != "longreach" &&
                            !(attacker.itemId == "punchingglove" && move.punch && ItemActive(attacker));
    const Weather attWeather = EffectiveWeatherFor(weather, attacker);
    const Weather defWeather = EffectiveWeatherFor(weather, defender);
    // M1l-f: overrides de stats de Showdown getDamage:
    // - overrideOffensivePokemon "target" (Foul Play): stats/etapas base del defensor, pero los modificadores ofensivos
    //   (Hustle/Huge Power/quemadura/Choice Band...) siguen siendo del usuario (source).
    // - overrideOffensiveStat "def" (Body Press): Def del usuario (con sus etapas) como stat ofensiva.
    // - overrideDefensiveStat "def" (Psyshock/Psystrike/Secret Sword): Def del defensor como stat defensiva; la
    //   categoria sigue siendo Special para STAB, quemadura, pantallas, etc.
    const bool offFromTarget = (move.overrideOffensivePokemon == "target");
    BattlePokemon& atkMon = offFromTarget ? defender : attacker;
    int atkStatIdx = physical ? StatAtk : StatSpa;
    if (!move.overrideOffensiveStat.empty()) {
        const int ov = StatIndexFromName(move.overrideOffensiveStat);
        if (ov >= StatAtk && ov <= StatSpe) atkStatIdx = ov;
    }
    int A = BoostedStat(data, atkMon, atkStatIdx);
    int defStatIdx = physical ? StatDef : StatSpd;
    if (!move.overrideDefensiveStat.empty()) {
        const int ov = StatIndexFromName(move.overrideDefensiveStat);
        if (ov >= StatAtk && ov <= StatSpe) defStatIdx = ov;
    }
    const bool defIsDef = (defStatIdx == StatDef);
    // Critico (Gen 6+): ignora etapas negativas del atacante y positivas del defensor.
    if (crit && atkMon.boosts[atkStatIdx] < 0) A = atkMon.stats[atkStatIdx];
    // Unaware (M1g3): defensor Unaware ignora las etapas ofensivas del atacante; atacante Unaware ignora las
    // etapas defensivas del defensor (solo etapas, no modificadores de habilidad/objeto).
    if (EffAbility(defender) == "unaware") A = atkMon.stats[atkStatIdx];
    // ignoreDefensive (Sacred Sword, Chip Away, Darkest Lariat, NiHiLight): Def/SpD del defensor sin etapas.
    int D = (move.ignoreDefensive || EffAbility(attacker) == "unaware") ? defender.stats[defStatIdx] : BoostedStat(data, defender, defStatIdx);
    if (crit && !move.ignoreDefensive && defender.boosts[defStatIdx] > 0) D = defender.stats[defStatIdx];
    if (EffAbility(attacker) == "unaware") D = defender.stats[defStatIdx];
    // ModifyAtk/ModifySpA (Showdown): Hustle hace modify directo (prioridad 5) antes de la cadena; el resto de
    // handlers (habilidad del atacante, onSourceModifyAtk/SpA del defensor, objeto Choice prioridad 1) se ordenan
    // por prioridad desc y velocidad desc, se encadenan con chainModify y se aplican una vez.
    // M1k: los objetos Choice se suprimen mientras el atacante esta Dynamaxed; ctx.ignoreAbility ignora las
    // habilidades del defensor.
    if (physical && EffAbility(attacker) == "hustle") A = ModifyDamage(A, 6144);
    const int attSpeed = EffectiveSpeed(data, attacker, weather);
    const int defSpeed = EffectiveSpeed(data, defender, weather);
    struct StatMod { int priority; int speed; int mod; };
    auto chainSorted = [](std::vector<StatMod>& mods) {
        std::stable_sort(mods.begin(), mods.end(), [](const StatMod& a, const StatMod& b) {
            if (a.priority != b.priority) return a.priority > b.priority;
            return a.speed > b.speed;
        });
        int mod = 4096;
        for (const StatMod& m : mods) mod = ChainMod(mod, m.mod);
        return mod;
    };
    const std::string& abA = EffAbility(attacker);
    const std::string& abD = EffAbility(defender);
    const int maxHpA = attacker.stats[StatHp];
    {
        std::vector<StatMod> mods;
        auto add = [&mods](int prio, int speed, int mod) { mods.push_back({prio, speed, mod}); };
        // Habilidad del atacante (onModifyAtk/onModifySpA).
        if (physical && (abA == "hugepower" || abA == "purepower")) add(5, attSpeed, 8192);
        if (physical && abA == "guts" && attacker.status != Status::None) add(5, attSpeed, 6144);
        if (abA == "defeatist" && attacker.hp <= maxHpA / 2) add(5, attSpeed, 2048);
        if (abA == "blaze" && move.type == "fire" && attacker.hp <= maxHpA / 3) add(5, attSpeed, 6144);
        if (abA == "torrent" && move.type == "water" && attacker.hp <= maxHpA / 3) add(5, attSpeed, 6144);
        if (abA == "overgrow" && move.type == "grass" && attacker.hp <= maxHpA / 3) add(5, attSpeed, 6144);
        if (abA == "swarm" && move.type == "bug" && attacker.hp <= maxHpA / 3) add(5, attSpeed, 6144);
        if (abA == "dragonsmaw" && move.type == "dragon") add(5, attSpeed, 6144);
        if (abA == "rockypayload" && move.type == "rock") add(5, attSpeed, 6144);
        if (abA == "steelworker" && move.type == "steel") add(5, attSpeed, 6144);
        if (abA == "transistor" && move.type == "electric") add(5, attSpeed, 5325);
        if (!physical && abA == "solarpower" && attWeather == Weather::Sun) add(5, attSpeed, 6144);
        if (abA == "flashfire" && attacker.flashFire && move.type == "fire") add(5, attSpeed, 6144);
        if (physical && abA == "orichalcumpulse" && attWeather == Weather::Sun) add(5, attSpeed, 5461);
        if (abA == "stakeout" && defender.newlySwitched) add(5, attSpeed, 8192);
        if (physical && abA == "slowstart" && attacker.slowStartTurns > 0) add(5, attSpeed, 2048);
        if (physical && abA == "gorillatactics") add(1, attSpeed, 6144);
        if (abA == "waterbubble" && move.type == "water") add(0, attSpeed, 8192);
        // Ruin (onAnyModifyAtk/SpA): cualquier activo con Tablets/Vessel reduce la stat de los demas (nunca la
        // propia); en multi puede ser el defensor, un aliado o un tercer rival (ctx.multi.otherRuin*).
        // ctx.ignoreAbility (M1k) ignora la habilidad del defensor.
        if (physical && abA != "tabletsofruin" &&
            ((!ctx.ignoreAbility && abD == "tabletsofruin") || ctx.multi.otherRuinAtk)) add(0, defSpeed, 3072);
        if (!physical && abA != "vesselofruin" &&
            ((!ctx.ignoreAbility && abD == "vesselofruin") || ctx.multi.otherRuinSpA)) add(0, defSpeed, 3072);
        if (ctx.multi.plusMinus && (abA == "plus" || abA == "minus")) add(5, attSpeed, 6144);
        // Habilidad del defensor (onSourceModifyAtk/onSourceModifySpA; prioridad 6 en fisico, 5 en especial).
        const int defPrio = physical ? 6 : 5;
        if (!ctx.ignoreAbility) {
            if (abD == "thickfat" && (move.type == "fire" || move.type == "ice")) add(defPrio, defSpeed, 2048);
            if (abD == "heatproof" && move.type == "fire") add(defPrio, defSpeed, 2048);
            if (abD == "purifyingsalt" && move.type == "ghost") add(defPrio, defSpeed, 2048);
            if (abD == "waterbubble" && move.type == "fire") add(5, defSpeed, 2048);
        }
        // Objetos que modifican Atk/SpA (prioridad 1): Cinta Elegida / Gafas Elegidas (Klutz los anula,
        // suprimidos en Dynamax).
        if (ItemActive(attacker) && !attacker.dynamaxed) {
            if (physical && attacker.itemId == "choiceband") add(1, attSpeed, 6144);
            if (!physical && attacker.itemId == "choicespecs") add(1, attSpeed, 6144);
        }
        int atkMod = chainSorted(mods);
        // Objetos de especie (M1h5): Light Ball (Pikachu), Thick Club (Cubone/Marowak), Deep Sea Tooth (Clamperl).
        if (ItemActive(attacker)) atkMod = ChainMod(atkMod, SpeciesStatItemMod(attacker, attacker.itemId, physical ? StatAtk : StatSpa));
        if (atkMod != 4096) A = ModifyDamage(A, atkMod);
    }
    // M1l-f: los modificadores de Defensa se eligen por defStatIdx (Def si physical u override "def", si no SpD):
    // arena sube SpD x1.5 a Roca; nieve sube Def x1.5 a Hielo (tipos actuales: cuenta Tera; onModifySpD/Def
    // prioridad 10: modify inmediato). Despues Fur Coat / Marvel Scale (prioridad 6) -> Eviolite (2) -> Chaleco
    // Asalto (1; solo SpD) y objetos de especie, encadenados y aplicados una vez.
    if (!defIsDef && weather == Weather::Sand && HasCurrentType(data, defender, "rock")) D = ModifyDamage(D, 6144);
    if (defIsDef && weather == Weather::Snow && HasCurrentType(data, defender, "ice")) D = ModifyDamage(D, 6144);
    {
        std::vector<StatMod> mods;
        if (!ctx.ignoreAbility) {
            if (defIsDef && abD == "furcoat") mods.push_back({6, defSpeed, 8192});
            if (defIsDef && abD == "marvelscale" && defender.status != Status::None) mods.push_back({6, defSpeed, 6144});
        }
        if (physical && abD != "swordofruin" &&
            (abA == "swordofruin" || ctx.multi.otherRuinDef)) mods.push_back({0, attSpeed, 3072});
        if (!physical && abD != "beadsofruin" &&
            (abA == "beadsofruin" || ctx.multi.otherRuinSpD)) mods.push_back({0, attSpeed, 3072});
        if (ItemActive(defender)) {
            if (defender.itemId == "eviolite" && data.Species(defender.speciesId).nfe) mods.push_back({2, defSpeed, 6144});
            if (!defIsDef && defender.itemId == "assaultvest") mods.push_back({1, defSpeed, 6144});
            // Objetos de especie (M1h5): Deep Sea Scale (SpD de Clamperl) y Metal Powder (Def de Ditto).
            const int spDefMod = SpeciesStatItemMod(defender, defender.itemId, defIsDef ? StatDef : StatSpd);
            if (spDefMod != 4096) mods.push_back({0, defSpeed, spDefMod});
        }
        const int defMod = chainSorted(mods);
        if (defMod != 4096) D = ModifyDamage(D, defMod);
    }
    if (A < 1) A = 1;
    if (D < 1) D = 1;

    const long long level = attacker.level;
    int bp = basePower >= 0 ? basePower : move.basePower;
    // Potencia en orden de Showdown (BasePower: prioridad desc, velocidad desc; todos chainModify):
    // Technician 30 -> Sheer Force/Iron Fist/Reckless/Punching Glove 23 -> Steely Spirit 22 -> Tough Claws/
    // Sand Force/Supreme Overlord/Analytic 21 -> Auras 20 -> Sharpness/Strong Jaw/Mega Launcher/Flare Boost/
    // Toxic Boost 19 -> Dry Skin 17 -> Muscle Band/Wise Glasses 16 -> cintas/placas/inciensos/orbes/mascaras 15 ->
    // gema 14 -> Punk Rock 7 -> terreno 6 -> onBasePower del movimiento 0.
    int bpMod = 4096;
    if (EffAbility(attacker) == "technician" && bp <= 60) bpMod = ChainMod(bpMod, 6144);
    if (EffAbility(attacker) == "ironfist" && move.punch) bpMod = ChainMod(bpMod, 4915);
    if (EffAbility(attacker) == "reckless" && (move.recoilNum > 0 || IsCrashDamageMove(move.id))) bpMod = ChainMod(bpMod, 4915);
    if (ItemActive(attacker) && attacker.itemId == "punchingglove" && move.punch) bpMod = ChainMod(bpMod, 4506);
    // M1m: Battery/Power Spot/Steely Spirit de aliados (onAllyBasePower prioridad 22).
    for (int i = 0; i < ctx.multi.allyBattery && move.category == "Special"; ++i) bpMod = ChainMod(bpMod, 5325);
    for (int i = 0; i < ctx.multi.allyPowerSpot; ++i) bpMod = ChainMod(bpMod, 5325);
    if (move.type == "steel") {
        for (int i = 0; i < ctx.multi.allySteelSpirit; ++i) bpMod = ChainMod(bpMod, 6144);
    }
    if (EffAbility(attacker) == "steelyspirit" && move.type == "steel") bpMod = ChainMod(bpMod, 6144);
    if (EffAbility(attacker) == "toughclaws" && effContact) bpMod = ChainMod(bpMod, 5325);
    if (EffAbility(attacker) == "sandforce" && weather == Weather::Sand &&
        (move.type == "rock" || move.type == "ground" || move.type == "steel")) bpMod = ChainMod(bpMod, 5325);
    // Sheer Force: +5325/4096 si el movimiento tiene hasSheerForce (secondaries borrados por BuildActiveMove ->
    // ctx.sheerForce) o hasSheerForceBoost. El fallback directo (sin ActiveMove) solo aplica en la API CalcDamage
    // clasica (consumeItems=false): en batalla manda ctx.sheerForce, porque Fling anade su secundario en onPrepareHit
    // (despues de onModifyMove) y no debe recibir el boost x1.3.
    const bool sheerForceBoost = ctx.sheerForce ||
        (!consumeItems && EffAbility(attacker) == "sheerforce" &&
         (!move.secondaries.empty() || move.secondary.present || IsSheerForceBoostMove(move.id)));
    if (sheerForceBoost) bpMod = ChainMod(bpMod, 5325);
    if (EffAbility(attacker) == "supremeoverlord") {
        static const int powMod[6] = {4096, 4506, 4915, 5325, 5734, 6144};
        int f = attacker.supremeOverlordFallen;
        if (f < 0) f = 0;
        if (f > 5) f = 5;
        if (f > 0) bpMod = ChainMod(bpMod, powMod[f]);
    }
    if (EffAbility(attacker) == "analytic" && field.analyticActive) bpMod = ChainMod(bpMod, 5325);
    // Auras (Dark Aura / Fairy Aura, onAnyBasePowerPriority 20): afectan a ambos bandos; Aura Break las invierte.
    // ctx.ignoreAbility ignora las habilidades del defensor (no las del atacante).
    if (move.type == "dark" || move.type == "fairy") {
        const bool darkA = move.type == "dark";
        const bool onAtt = darkA ? (abA == "darkaura") : (abA == "fairyaura");
        const bool onDef = !ctx.ignoreAbility && (darkA ? (abD == "darkaura") : (abD == "fairyaura"));
        const bool onOther = darkA ? ctx.multi.otherDarkAura : ctx.multi.otherFairyAura;
        if (onAtt || onDef || onOther) {
            const bool broken = (abA == "aurabreak") || (!ctx.ignoreAbility && abD == "aurabreak") ||
                                ctx.multi.otherAuraBreak;
            bpMod = ChainMod(bpMod, broken ? 3072 : 5448);
        }
    }
    if (EffAbility(attacker) == "sharpness" && move.slicing) bpMod = ChainMod(bpMod, 6144);
    if (EffAbility(attacker) == "strongjaw" && move.bite) bpMod = ChainMod(bpMod, 6144);
    if (EffAbility(attacker) == "megalauncher" && move.pulse) bpMod = ChainMod(bpMod, 6144);
    if (EffAbility(attacker) == "flareboost" && attacker.status == Status::Burn && !physical) bpMod = ChainMod(bpMod, 6144);
    if (EffAbility(attacker) == "toxicboost" && (attacker.status == Status::Poison || attacker.status == Status::BadlyPoisoned) &&
        physical) bpMod = ChainMod(bpMod, 6144);
    if (!ctx.ignoreAbility && EffAbility(defender) == "dryskin" && move.type == "fire") bpMod = ChainMod(bpMod, 5120);
    if (ItemActive(attacker)) {
        if (attacker.itemId == "muscleband" && physical) bpMod = ChainMod(bpMod, 4505);
        if (attacker.itemId == "wiseglasses" && !physical) bpMod = ChainMod(bpMod, 4505);
        if (const char* t = TypeBoostItemType(attacker.itemId); t != nullptr && move.type == t) bpMod = ChainMod(bpMod, 4915);
        if (SpeciesOrbBoosts(data, attacker, attacker.itemId, move.type)) bpMod = ChainMod(bpMod, 4915);
    }
    if (ctx.multi.helpingHandStacks > 0) {
        for (int i = 0; i < ctx.multi.helpingHandStacks; ++i) bpMod = ChainMod(bpMod, 6144);
    }
    if (attacker.gemActive) bpMod = ChainMod(bpMod, 5325);
    if (EffAbility(attacker) == "punkrock" && move.sound) bpMod = ChainMod(bpMod, 5325);
    // Terreno (onBasePowerPriority 6).
    if (field.terrain == Terrain::Electric) {
        if (move.type == "electric" && attGrounded) bpMod = ChainMod(bpMod, 5325);
    } else if (field.terrain == Terrain::Grassy) {
        if ((move.id == "earthquake" || move.id == "bulldoze" || move.id == "magnitude") && defGrounded) bpMod = ChainMod(bpMod, 2048);
        else if (move.type == "grass" && attGrounded) bpMod = ChainMod(bpMod, 5325);
    } else if (field.terrain == Terrain::Psychic) {
        if (move.type == "psychic" && attGrounded) bpMod = ChainMod(bpMod, 5325);
    } else if (field.terrain == Terrain::Misty) {
        if (move.type == "dragon" && defGrounded) bpMod = ChainMod(bpMod, 2048);
    }
    // onBasePower propio del movimiento (prioridad 0, velocidad del atacante).
    if ((move.id == "expandingforce" && field.terrain == Terrain::Psychic && attGrounded) ||
        (move.id == "mistyexplosion" && field.terrain == Terrain::Misty && attGrounded) ||
        (move.id == "psyblade" && field.terrain == Terrain::Electric)) {
        bpMod = ChainMod(bpMod, 6144);
    }
    // M1l-f: onBasePower simples (prioridad 0, velocidad del atacante; todos chainModify).
    if (move.id == "knockoff" && !defender.itemId.empty()) bpMod = ChainMod(bpMod, 6144); // x1.5 si el objetivo lleva objeto (tambien contra sustituto)
    if (move.id == "brine" && defender.hp * 2 <= defender.stats[StatHp]) bpMod = ChainMod(bpMod, 8192);
    if (move.id == "venoshock" && (defender.status == Status::Poison || defender.status == Status::BadlyPoisoned)) {
        bpMod = ChainMod(bpMod, 8192);
    }
    if (move.id == "lashout" && attacker.statsLoweredThisTurn) bpMod = ChainMod(bpMod, 8192);
    if (move.id == "retaliate" && attacker.sideFaintedLastTurn) bpMod = ChainMod(bpMod, 8192);
    if (bpMod != 4096) bp = ModifyDamage(bp, bpMod);
    // M1k: boost Tera a 60 BP (despues de BasePower y antes de la formula): tipo Tera actual (o Stellar aun no potenciado),
    // dexMove.priority <= 0, sin multigolpe, y no (basePower 0/150 con basePowerCallback).
    if (attacker.terastallized && bp < 60) {
        const bool teraTypeMatch = (attacker.teraTypeActive == "stellar")
            ? ([&] { const int ti = TypeBoostIndex(move.type); return ti >= 0 && !attacker.stellarBoosted[ti]; }())
            : HasCurrentType(data, attacker, move.type);
        const bool excluded = move.priority > 0 || move.multihitMax > 1 ||
                              ((move.basePower == 0 || move.basePower == 150) && move.basePowerCallback);
        if (teraTypeMatch && !excluded) bp = 60;
    }
    long long base = ((2 * level / 5 + 2) * bp * A) / D;
    base = base / 50 + 2;
    int dmg = static_cast<int>(base);
    // M1m spread: modify(baseDamage, 0.75) tras el +2 y ANTES de clima/critico/tirada/STAB/tipos.
    if (ctx.multi.spreadHit) dmg = ModifyDamage(dmg, 3072);

    // Clima (WeatherModifyDamage de Showdown): se aplica al dano base (+2) antes de critico, tirada, STAB y tipos.
    // Sol: Fuego x1.5, Agua x0.5; Hydro Steam x1.5 si el ATACANTE tiene sol efectivo; lluvia: Agua x1.5, Fuego x0.5.
    // El modificador de Fuego/Agua usa el clima efectivo del DEFENSOR (Utility Umbrella).
    // M1k: climas extremos: Desolate Land Fuego x1.5 (Agua se bloquea antes); Primordial Sea Agua x1.5 (Fuego se bloquea).
    if (weather == Weather::Sun) {
        if (move.id == "hydrosteam" && attWeather == Weather::Sun) dmg = ModifyDamage(dmg, 6144);
        else if (defWeather == Weather::Sun) {
            if (move.type == "fire") dmg = ModifyDamage(dmg, 6144);
            else if (move.type == "water") dmg = ModifyDamage(dmg, 2048);
        }
    } else if (weather == Weather::Rain) {
        if (defWeather == Weather::Rain) {
            if (move.type == "water") dmg = ModifyDamage(dmg, 6144);
            else if (move.type == "fire") dmg = ModifyDamage(dmg, 2048);
        }
    } else if (defWeather == Weather::DesolateLand) {
        // Revision M1k: el boost de clima extremo usa el clima efectivo del defensor (Utility Umbrella lo anula).
        if (move.type == "fire") dmg = ModifyDamage(dmg, 6144);
    } else if (defWeather == Weather::PrimordialSea) {
        if (move.type == "water") dmg = ModifyDamage(dmg, 6144);
    }

    if (crit) dmg = ModifyDamage(dmg, 6144); // Gen 9: critico x1.5
    dmg = dmg * (100 - roll) / 100;          // randomizer 85..100 %

    // STAB (M1k): Tera 2.0 si el tipo Tera coincide con el tipo del movimiento y era tipo original; 1.5 si es tipo
    // nuevo; 1.5 conservado para movimientos de tipo original con Tera distinto; Stellar: 2.0/1.2 la primera vez
    // por tipo de movimiento (todas las salidas del mismo movimiento) y 1.5/1.0 despues; Adaptabilidad: 2.25/2.0
    // si tiene el tipo actual (no aplica con Tera Stellar).
    const SpeciesData& attSp = data.Species(attacker.speciesId);
    const auto preTeraHas = [&](const std::string& t) {
        return std::find(attSp.types.begin(), attSp.types.end(), t) != attSp.types.end();
    };
    const bool isSTAB = HasCurrentType(data, attacker, move.type) || preTeraHas(move.type);
    if (attacker.terastallized && attacker.teraTypeActive == "stellar") {
        const int ti = TypeBoostIndex(move.type);
        const bool already = ti >= 0 && attacker.stellarBoosted[ti];
        if (!already || ctx.stellarBoosted) {
            dmg = ModifyDamage(dmg, isSTAB ? 8192 : 4915);
            ctx.stellarBoosted = true;
            if (ti >= 0 && attacker.speciesId != "terapagosstellar") attacker.stellarBoosted[ti] = true;
        } else if (isSTAB) {
            dmg = ModifyDamage(dmg, 6144);
        }
    } else {
        int stabMod = isSTAB ? 6144 : 4096;
        if (attacker.terastallized && attacker.teraTypeActive == move.type && preTeraHas(move.type)) stabMod = 8192;
        if (EffAbility(attacker) == "adaptability" && HasCurrentType(data, attacker, move.type)) {
            stabMod = (stabMod == 8192) ? 9216 : 8192;
        }
        if (stabMod != 4096) dmg = ModifyDamage(dmg, stabMod);
    }

    // Efectividad de tipos con tipos actuales del defensor (Tera). Stellar contra objetivo teracristalizado = x2.
    // Si el movimiento ignora la inmunidad de su tipo (Thousand Arrows) o el defensor lleva Anillo Retencion/Bola Hierro
    // (Tierra), el 0 de tipo cuenta como neutro. Eficacia como Showdown: se SUMA el exponente de todos los tipos del
    // defensor (debil x2 = +1, resiste x0.5 = -1, limite -6..6) y despues se aplica x2 ese numero de veces o /2
    // truncando ese numero de veces. typeEff es el multiplicador agregado efectivo para Filter/Tinted/Neuroforce.
    // Delta Stream: las debilidades del tipo Volador se neutralizan (no las inmunidades).
    double typeEff = 1.0;
    const std::vector<std::string> defTypes = CurrentTypes(data, defender);
    const bool ignoresImmunity = move.ignoreImmunity ||
        std::find(move.ignoreImmunityTypes.begin(), move.ignoreImmunityTypes.end(), move.type) != move.ignoreImmunityTypes.end();
    if (defender.terastallized && move.type == "stellar") {
        typeEff = 2.0;
        dmg *= 2;
    } else {
        int typeMod = 0;
        for (const std::string& dt : defTypes) {
            const TypeData& td = data.Type(dt);
            auto it = td.damageTaken.find(move.type);
            double m = (it != td.damageTaken.end()) ? it->second : 1.0;
            if (weather == Weather::DeltaStream && dt == "flying" && m > 1.0) m = 1.0;
            if (m <= 0.0) {
                // Scrappy / Mind's Eye: Normal y Lucha ignoran la inmunidad Fantasma.
                const bool scrappyGhost = (dt == "ghost" && (move.type == "normal" || move.type == "fighting") &&
                                           (EffAbility(attacker) == "scrappy" || EffAbility(attacker) == "mindseye"));
                const bool neutralized = (ItemActive(defender) && defender.itemId == "ringtarget") || scrappyGhost ||
                    (ItemActive(defender) && defender.itemId == "ironball" && move.type == "ground") || ignoresImmunity;
                if (!neutralized) return 0;
                continue; // inmunidad ignorada: cuenta como neutro
            }
            if (move.id == "freezedry" && dt == "water") {
                // onEffectiveness de Freeze-Dry: Agua recibe +1 (debil x2) en vez del -1 de Hielo.
                typeEff *= 2.0;
                typeMod += 1;
                continue;
            }
            if (move.id == "flyingpress") {
                // onEffectiveness de Flying Press: exponente Lucha + Volador para este tipo.
                auto it2 = td.damageTaken.find("flying");
                const double m2 = (it2 != td.damageTaken.end()) ? it2->second : 1.0;
                const int e = TypeExponent(m) + TypeExponent(m2);
                typeEff *= TypeExpMult(e);
                typeMod += e;
                continue;
            }
            typeEff *= m;
            typeMod += TypeExponent(m);
        }
        if (typeMod > 6) typeMod = 6;
        if (typeMod < -6) typeMod = -6;
        if (typeMod > 0) {
            for (int i = 0; i < typeMod; ++i) dmg *= 2;
        } else if (typeMod < 0) {
            for (int i = 0; i > typeMod; --i) dmg /= 2;
        }
    }

    // Quemadura (Facade y Guts la ignoran).
    if (physical && attacker.status == Status::Burn && move.id != "facade" && EffAbility(attacker) != "guts") {
        dmg = ModifyDamage(dmg, 2048);
    }

    // Modificadores del dano final (Showdown ModifyDamage): mismo evento para atacante (Life Orb, Expert Belt,
    // Metronome) y defensor (habilidades, bayas de resistencia) y pantallas. Orden de Showdown: prioridad (todas 0),
    // velocidad desc, subOrden (Condition 2 < Ability 7 < Item 8) y luego pantallas (Condition de lado, velocidad 0).
    struct DmgMod {
        int speed;
        int subOrder;
        int seq;
        int mod;
    };
    std::vector<DmgMod> mods;
    int seq = 0;
    // Defensor: habilidad (subOrden Ability 7). ctx.ignoreAbility ignora las habilidades del defensor (M1k).
    int defAbilityMod = 4096;
    if (!ctx.ignoreAbility) {
        if (EffAbility(defender) == "multiscale" || EffAbility(defender) == "shadowshield") {
            if (defender.hp >= defender.stats[StatHp]) defAbilityMod = 2048;
        } else if (EffAbility(defender) == "filter" || EffAbility(defender) == "solidrock" || EffAbility(defender) == "prismarmor") {
            if (typeEff > 1.0) defAbilityMod = 3072;
        } else if (EffAbility(defender) == "icescales" && !physical) {
            defAbilityMod = 2048;
        } else if (EffAbility(defender) == "fluffy") {
            const bool fire = (move.type == "fire");
            const bool contact = effContact;
            if (fire && contact) defAbilityMod = 4096;
            else if (fire) defAbilityMod = 8192;
            else if (contact) defAbilityMod = 2048;
        } else if (EffAbility(defender) == "punkrock" && move.sound) {
            defAbilityMod = 2048;
        }
    }
    if (defAbilityMod != 4096) mods.push_back({defSpeed, 7, seq++, defAbilityMod});
    // M1m: Friend Guard de aliados vivos del defensor (onAnyModifyDamage, subOrden Ability 7, velocidad del poseedor).
    for (int fgSpeed : ctx.multi.friendGuardSpeeds) mods.push_back({fgSpeed, 7, seq++, 3072});
    // Atacante: habilidades (subOrden Ability 7): Tinted Lens, Neuroforce, Sniper.
    int attAbilityMod = 4096;
    if (EffAbility(attacker) == "tintedlens" && typeEff < 1.0) attAbilityMod = 8192;
    if (EffAbility(attacker) == "neuroforce" && typeEff > 1.0) attAbilityMod = 5120;
    if (EffAbility(attacker) == "sniper" && crit) attAbilityMod = 6144;
    if (attAbilityMod != 4096) mods.push_back({attSpeed, 7, seq++, attAbilityMod});
    // Defensor: baya de resistencia (subOrden Item 8). Se consume dentro del calculo de dano (solo con dano real).
    // M1a revision: si el golpe lo absorbe el sustituto no se aplica ni se consume (Showdown: !target.volatiles
    // ['substitute'] en las 18 bayas y Chilan); con bypasssub el golpe va al Pokemon real y si aplica. Klutz anula.
    if (!ctx.hitSubstitute && ItemActive(defender) && !ctx.multi.defenderUnnerved) {
        if (const ResistBerryInfo* rb = ResistBerryItem(defender.itemId)) {
            if (move.type == rb->type && (!rb->needsSE || typeEff > 1.0)) {
                if (consumeItems) {
                    defender.itemId.clear();
                    if (EffAbility(defender) == "unburden") defender.unburdenActive = true;
                }
                mods.push_back({defSpeed, 8, seq++, 2048});
            }
        }
    }
    // Atacante: objeto (subOrden Item 8) y Metronome (volatil condicion, subOrden Condition 2).
    int itemMod = 4096;
    if (ItemActive(attacker)) {
        if (attacker.itemId == "lifeorb") itemMod = 5324;
        else if (attacker.itemId == "expertbelt" && typeEff > 1.0) itemMod = 4915;
    }
    if (itemMod != 4096) mods.push_back({attSpeed, 8, seq++, itemMod});
    if (ItemActive(attacker) && attacker.itemId == "metronome") {
        static const int metronomeTable[6] = {4096, 4915, 5734, 6553, 7372, 8192};
        int idx = attacker.metronomeCount;
        if (idx < 0) idx = 0;
        if (idx > 5) idx = 5;
        if (metronomeTable[idx] != 4096) mods.push_back({attSpeed, 2, seq++, metronomeTable[idx]});
    }
    // M1k: Behemoth Bash/Blade y Dynamax Cannon x2 contra un objetivo Dynamaxed.
    if (defender.dynamaxed && (move.id == "behemothbash" || move.id == "behemothblade" || move.id == "dynamaxcannon")) {
        mods.push_back({attSpeed, 8, seq++, 8192});
    }
    // Pantallas (onAnyModifyDamage): subOrden Condition de lado 4 y velocidad 0 -> al final.
    // El critico las ignora; Aurora Veil no apila con Reflect/Light Screen (en x0.5 por lado; dobles no modelados).
    if (!crit) {
        if (physical) {
            if (field.reflect || field.auroraVeil) mods.push_back({0, 4, seq++, 2048});
        } else {
            if (field.lightScreen || field.auroraVeil) mods.push_back({0, 4, seq++, 2048});
        }
    }
    std::stable_sort(mods.begin(), mods.end(), [](const DmgMod& a, const DmgMod& b) {
        if (a.speed != b.speed) return a.speed > b.speed;
        if (a.subOrder != b.subOrder) return a.subOrder < b.subOrder;
        return a.seq < b.seq;
    });
    int finalMod = 4096;
    for (const DmgMod& m : mods) finalMod = ChainMod(finalMod, m.mod);
    if (finalMod != 4096) dmg = ModifyDamage(dmg, finalMod);
    // Z/Max a traves de Protect: x0.25 (el llamador emite ZBroken).
    if (ctx.bypassProtect) dmg = ModifyDamage(dmg, 1024);
    return dmg < 1 ? 1 : dmg;
}

} // namespace

int CalcDamage(const CcData& data, const BattlePokemon& attacker, const BattlePokemon& defender,
               const MoveData& move, bool crit, int roll, int basePower, Weather weather, FieldMods field) {
    // Compatibilidad: copias y contexto vacio (sin Tera/Z/Max/Protect); no consume objetos.
    BattlePokemon attCopy = attacker;
    BattlePokemon defCopy = defender;
    DamageContext ctx;
    return CalcDamageImpl(data, attCopy, defCopy, move, crit, roll, basePower, weather, field, false, ctx);
}

int CalcDamageEx(const CcData& data, BattlePokemon& attacker, BattlePokemon& defender,
                 const ActiveMove& am, bool crit, int roll, int basePower, Weather weather,
                 const FieldMods& field, DamageContext& ctx) {
    return CalcDamageImpl(data, attacker, defender, am.move, crit, roll, basePower, weather, field, true, ctx);
}

// --- Battle ---

namespace {

// Objetivo del movimiento en individuales: bando objetivo (usuario o rival) o -1 si no tiene objetivo.
int ResolveTargetSide(const std::string& target, int userSide) {
    if (target == "self" || target == "allies" || target == "allyTeam" || target == "adjacentAllyOrSelf" ||
        target == "allySide") {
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

// M1l-a: escudos de la familia Protect/Endure que usa el motor (mismos ids que volatileStatus de Showdown),
// mas Max Guard de M1k.
bool IsShieldKind(const std::string& kind) {
    return kind == "protect" || kind == "banefulbunker" || kind == "kingsshield" || kind == "spikyshield" ||
           kind == "obstruct" || kind == "burningbulwark" || kind == "silktrap" || kind == "endure" ||
           kind == "maxguard";
}

// Escudos que bloquean tambien movimientos de estado (Protect/Detect, Baneful Bunker, Spiky Shield, Max Guard).
bool ShieldBlocksStatus(const std::string& kind) {
    return kind == "protect" || kind == "banefulbunker" || kind == "spikyshield" || kind == "maxguard";
}

// checkMoveBypassesProtect de Showdown: (categoria != Status || el escudo bloquea estados) && flags.protect.
// Endure no bloquea movimientos. Feint y demas breaksProtect no tienen flags.protect (pasan y rompen).
// Max Guard se resuelve aparte por su lista blanca (M1k).
bool ShieldBlocksMove(const std::string& kind, const MoveData& mv) {
    if (kind.empty() || kind == "endure" || kind == "maxguard") return false;
    if (!mv.protectFlag) return false;
    if (mv.category == "Status" && !ShieldBlocksStatus(kind)) return false;
    return true;
}

// Movimientos que atraviesan Max Guard (Showdown moves.ts maxguard.condition.onTryHit.bypassesMaxGuard).
bool BypassesMaxGuard(const std::string& id) {
    static const char* whitelist[] = {"acupressure", "afteryou", "allyswitch", "aromatherapy", "aromaticmist",
                                      "coaching", "confide", "copycat", "curse", "decorate", "doomdesire",
                                      "feint", "futuresight", "gmaxoneblow", "gmaxrapidflow", "healbell",
                                      "holdhands", "howl", "junglehealing", "lifedew", "meanlook", "perishsong",
                                      "playnice", "powertrick", "roar", "roleplay", "tearfullook"};
    for (const char* w : whitelist) {
        if (id == w) return true;
    }
    return false;
}

// Movimientos con onPrepareHit de stall modelados (familia Protect/Detect/escudos, Endure y Max Guard).
// Mat Block no se modela aunque los datos traigan stallingMove.
bool IsModeledStallMove(const MoveData& mv) {
    return mv.stallingMove && IsShieldKind(mv.volatileStatus);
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

// Peso en hectogramos (weighthg de la especie) modificado por habilidades/objetos (onModifyWeight de Showdown):
// Heavy Metal x2 (prioridad 1), Light Metal /2 truncado (prioridad 0) y Float Stone /2 truncado (objeto, Klutz lo
// anula); minimo 1.
int EffectiveWeightHg(const CcData& data, const BattlePokemon& p) {
    int w = data.Species(p.speciesId).weighthg;
    if (EffAbility(p) == "heavymetal") w *= 2;
    else if (EffAbility(p) == "lightmetal") w = w / 2;
    if (ItemActive(p) && p.itemId == "floatstone") w = w / 2;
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

// PS "sin Dynamax" de Showdown (pokemon.getUndynamaxedHP): ceil(hp * baseMaxHp / maxHp); sin Dynamax, hp.
int UndynamaxedHp(const BattlePokemon& p) {
    if (!p.dynamaxed || p.stats[StatHp] <= 0 || p.baseMaxHp <= 0) return p.hp;
    return static_cast<int>((static_cast<long long>(p.hp) * p.baseMaxHp + p.stats[StatHp] - 1) / p.stats[StatHp]);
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

// ModifyAccuracy de Showdown: Wonder Skin (prioridad 10) sustituye la precision por 50 en movimientos de estado;
// Sand Veil/Snow Cloak (prioridad 0) y Tangled Feet/Hustle/Compound Eyes/Victory Star (prioridad -1) y los objetos
// (prioridad -2: Bright Powder/Lax Incense, Wide Lens, Zoom Lens) encadenan modificadores por prioridad y velocidad
// y se aplican una vez con modify sobre el valor resultante (entero). ignoreDefAbility (Mold Breaker) ignora las
// habilidades del defensor.
int ModifyAccuracyChain(const CcData& data, const BattlePokemon& att, const BattlePokemon& def, const MoveData& mv,
                        int accuracy, Weather weather, bool targetWillMove, bool ignoreDefAbility = false) {
    if (!ignoreDefAbility && EffAbility(def) == "wonderskin" && mv.category == "Status") accuracy = 50;
    const int attSpeed = EffectiveSpeed(data, att, weather);
    const int defSpeed = EffectiveSpeed(data, def, weather);
    struct AccMod {
        int priority;
        int speed;
        int seq;
        int mod;
    };
    std::vector<AccMod> ams;
    int seq = 0;
    auto add = [&](int prio, int speed, int mod) { ams.push_back({prio, speed, seq++, mod}); };
    // Prioridad 0: Sand Veil / Snow Cloak del defensor (Mold Breaker los ignora).
    if (!ignoreDefAbility &&
        ((EffAbility(def) == "sandveil" && weather == Weather::Sand) ||
         (EffAbility(def) == "snowcloak" && (weather == Weather::Snow || weather == Weather::Hail)))) {
        add(0, defSpeed, 3277);
    }
    // Prioridad -1: Tangled Feet (defensor confuso), Hustle fisico / Compound Eyes / Victory Star (atacante).
    if (!ignoreDefAbility && EffAbility(def) == "tangledfeet" && def.confused) add(-1, defSpeed, 2048);
    if (EffAbility(att) == "hustle" && mv.category == "Physical") add(-1, attSpeed, 3277);
    if (EffAbility(att) == "compoundeyes") add(-1, attSpeed, 5325);
    if (EffAbility(att) == "victorystar") add(-1, attSpeed, 4506);
    // Prioridad -2: objetos (Klutz los anula).
    if (ItemActive(def) && (def.itemId == "brightpowder" || def.itemId == "laxincense")) add(-2, defSpeed, 3686);
    if (ItemActive(att)) {
        if (att.itemId == "widelens") add(-2, attSpeed, 4505);
        else if (att.itemId == "zoomlens" && !targetWillMove) add(-2, attSpeed, 4915);
    }
    if (ams.empty()) return accuracy;
    std::stable_sort(ams.begin(), ams.end(), [](const AccMod& a, const AccMod& b) {
        if (a.priority != b.priority) return a.priority > b.priority;
        if (a.speed != b.speed) return a.speed > b.speed;
        return a.seq < b.seq;
    });
    int mod = 4096;
    for (const AccMod& am : ams) mod = ChainMod(mod, am.mod);
    if (mod == 4096) return accuracy;
    return ModifyDamage(accuracy, mod);
}

// Contexto por uso de movimiento para EffectiveBasePower (potencia variable).
struct MoveContext {
    int hitNumber = 1;               // golpe actual 1-based (Triple Kick/Axel * hit)
    int faintedAllies = 0;           // aliados debilitados del usuario (Last Respects)
    int movePp = 0;                  // PP restante del movimiento tras descontar este uso (Trump Card)
    bool targetNewlySwitched = false; // objetivo recien cambiado este turno (Bolt Beak, Fishious Rend, Payback)
    bool targetWillMove = false;      // al objetivo le queda movimiento por resolver (willMove)
    int magnitudeBp = 0;              // potencia de Magnitude ya tirada en onModifyMove (10..150)
};

// Potencia efectiva de los movimientos de potencia variable implementados (M1d/M1e/M1f/M1j); el resto usa move.basePower.
int EffectiveBasePower(const CcData& data, const BattlePokemon& att, const BattlePokemon& def, const MoveData& mv,
                       const MoveContext& ctx, Weather weather, Terrain terrain) {
    if (mv.id == "lowkick" || mv.id == "grassknot") {
        const int w = EffectiveWeightHg(data, def);
        if (w >= 2000) return 120;
        if (w >= 1000) return 100;
        if (w >= 500) return 80;
        if (w >= 250) return 60;
        if (w >= 100) return 40;
        return 20;
    }
    if (mv.id == "heavyslam" || mv.id == "heatcrash") {
        const long long aw = EffectiveWeightHg(data, att);
        const long long dw = EffectiveWeightHg(data, def);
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
        const int us = EffectiveSpeed(data, att, weather);
        const int ts = EffectiveSpeed(data, def, weather);
        if (us <= 0) return 1;
        int power = static_cast<int>((25LL * ts) / us) + 1;
        if (power > 150) power = 150;
        if (power < 1) power = 1;
        return power;
    }
    if (mv.id == "electroball") {
        static const int table[5] = {40, 60, 80, 120, 150};
        const int us = EffectiveSpeed(data, att, weather);
        const int ts = EffectiveSpeed(data, def, weather);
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
    // --- M1j: terreno ---
    if (mv.id == "magnitude") return ctx.magnitudeBp > 0 ? ctx.magnitudeBp : mv.basePower;
    // --- M1l-d: Spit Up = 100 x capas de Stockpile ---
    if (mv.id == "spitup") return att.stockpileLayers * 100;
    if (mv.id == "risingvoltage") {
        // basePowerCallback: x2 si el terreno es electrico y el objetivo esta grounded.
        return (terrain == Terrain::Electric && IsGroundedMon(data, def)) ? mv.basePower * 2 : mv.basePower;
    }
    if (mv.id == "terrainpulse") {
        // onModifyMove: move.basePower *= 2 si hay terreno y el usuario esta grounded (el tipo ya se cambio en ResolveAction).
        return (terrain != Terrain::None && IsGroundedMon(data, att)) ? mv.basePower * 2 : mv.basePower;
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

Battle::Battle(const CcData& d, BattleFormat fmt, std::vector<BattlePokemon> team1, std::vector<BattlePokemon> team2, IBattleRng& r)
    : data(d), rng(r) {
    team[0] = std::move(team1);
    team[1] = std::move(team2);
    format = fmt;
    activePerHalf = static_cast<int>(fmt);
    if (activePerHalf < 1) activePerHalf = 1;
    if (activePerHalf > kMaxActive) activePerHalf = kMaxActive;
}

// --- Helpers de ranura, eventos y objetivos (M1m) ---

const BattlePokemon* Battle::MonPtr(SlotRef s) const {
    if (!s.Valid()) return nullptr;
    if (s.slot >= activePerHalf) return nullptr;
    const int idx = active[s.side][s.slot];
    if (idx < 0 || idx >= static_cast<int>(team[s.side].size())) return nullptr;
    return &team[s.side][idx];
}

BattlePokemon* Battle::MutableMonPtr(SlotRef s) {
    if (!s.Valid()) return nullptr;
    if (s.slot >= activePerHalf) return nullptr;
    const int idx = active[s.side][s.slot];
    if (idx < 0 || idx >= static_cast<int>(team[s.side].size())) return nullptr;
    return &team[s.side][idx];
}

const BattlePokemon* Battle::Active(int side, int slot) const {
    if (side < 0 || side > 1 || slot < 0 || slot >= activePerHalf) return nullptr;
    const int idx = active[side][slot];
    if (idx < 0 || idx >= static_cast<int>(team[side].size())) return nullptr;
    return &team[side][idx];
}

const BattlePokemon& Battle::Get(int side, int slot) const {
    return team[side][active[side][slot]];
}

BattlePokemon& Battle::Mutable(int side, int slot) {
    return team[side][active[side][slot]];
}

int Battle::ActiveIndex(int side, int slot) const {
    if (side < 0 || side > 1 || slot < 0 || slot >= activePerHalf) return -1;
    return active[side][slot];
}

void Battle::Emit(Event e) {
    if (e.slot < 0 && e.side >= 0 && e.side <= 1) {
        if (format == cc::Format::Singles) {
            e.slot = 0;
        } else if (evHasContext) {
            if (e.side == evTarget.side && (evTarget.side != evActor.side || e.type == EventType::Damage ||
                                            e.type == EventType::Heal || e.type == EventType::StatusApplied ||
                                            e.type == EventType::StatusCured || e.type == EventType::StatusDamage ||
                                            e.type == EventType::Crit || e.type == EventType::Effectiveness ||
                                            e.type == EventType::Boost || e.type == EventType::BoostFailed ||
                                            e.type == EventType::Miss || e.type == EventType::Faint)) {
                e.slot = evTarget.slot;
            } else if (e.side == evActor.side) {
                e.slot = evActor.slot;
            } else if (e.side == evTarget.side) {
                e.slot = evTarget.slot;
            }
        }
    }
    if (e.otherSlot < 0 && e.otherSide >= 0 && e.otherSide <= 1) {
        if (format == cc::Format::Singles) {
            e.otherSlot = 0;
        } else if (evHasContext) {
            if (e.otherSide == evActor.side && evActor.side != evTarget.side) {
                e.otherSlot = evActor.slot;
            } else if (e.otherSide == evTarget.side && evTarget.side != evActor.side) {
                e.otherSlot = evTarget.slot;
            } else if (e.otherSide == evActor.side) {
                e.otherSlot = evActor.slot;
            }
        }

    }
    events.push_back(std::move(e));
}

void Battle::SetEmitContext(SlotRef actor, SlotRef target) {
    evActor = actor;
    evTarget = target;
    evHasContext = actor.Valid() || target.Valid();
}

bool Battle::AnyAlive(int side) const {
    for (const BattlePokemon& p : team[side]) {
        if (!p.fainted) return true;
    }
    return false;
}

std::vector<int> Battle::BenchIndices(int side) const {
    std::vector<int> out;
    if (side < 0 || side > 1) return out;
    for (int i = 0; i < static_cast<int>(team[side].size()); ++i) {
        if (team[side][i].fainted) continue;
        bool isActive = false;
        for (int sl = 0; sl < activePerHalf; ++sl) {
            if (active[side][sl] == i) { isActive = true; break; }
        }
        if (!isActive) out.push_back(i);
    }
    return out;
}

bool Battle::AnyAliveBench(int side) const {
    return !BenchIndices(side).empty();
}

bool Battle::NeedsReplacement(int side) const {
    if (winner >= 0 || side < 0 || side > 1 || team[side].empty()) return false;
    bool anyFainted = false;
    for (int sl = 0; sl < activePerHalf; ++sl) {
        const int idx = active[side][sl];
        if (idx >= 0 && idx < static_cast<int>(team[side].size()) && team[side][idx].fainted) {
            anyFainted = true;
            break;
        }
    }
    if (!anyFainted) return false;
    return !BenchIndices(side).empty();
}

bool Battle::NeedsReplacement(int side, int slot) const {
    if (winner >= 0 || side < 0 || side > 1 || slot < 0 || slot >= activePerHalf) return false;
    const int idx = active[side][slot];
    if (idx < 0 || idx >= static_cast<int>(team[side].size())) return false;
    if (!team[side][idx].fainted) return false;
    if (replacementDone[side][slot]) return false;
    return !BenchIndices(side).empty();
}

bool Battle::IsActiveTeamIndex(int side, int teamIndex) const {
    return SlotOfTeamIndex(side, teamIndex) >= 0;
}

int Battle::SlotOfTeamIndex(int side, int teamIndex) const {
    if (side < 0 || side > 1 || teamIndex < 0) return -1;
    for (int sl = 0; sl < activePerHalf; ++sl) {
        if (active[side][sl] == teamIndex) return sl;
    }
    return -1;
}

std::vector<SlotRef> Battle::ActiveSlots(bool includeFainted) const {
    std::vector<SlotRef> out;
    for (int s = 0; s < 2; ++s) {
        for (int sl = 0; sl < activePerHalf; ++sl) {
            const int idx = active[s][sl];
            if (idx < 0 || idx >= static_cast<int>(team[s].size())) continue;
            if (!includeFainted && team[s][idx].fainted) continue;
            out.push_back(SlotRef{s, sl});
        }
    }
    return out;
}

int Battle::GetLocOf(SlotRef user, SlotRef target) const {
    // Showdown getLocOf: magnitud = posicion+1; negativo si es aliado, positivo si es rival.
    const int pos = target.slot + 1;
    return (target.side == user.side) ? -pos : pos;
}

SlotRef Battle::GetAtLoc(SlotRef user, int loc) const {
    if (loc == 0) return SlotRef{-1, -1};
    const int side = loc < 0 ? user.side : 1 - user.side;
    const int slot = (loc < 0 ? -loc : loc) - 1;
    if (slot < 0 || slot >= activePerHalf) return SlotRef{-1, -1};
    return SlotRef{side, slot};
}

bool Battle::IsAdjacentSlots(SlotRef a, SlotRef b) const {
    if (!a.Valid() || !b.Valid()) return false;
    if (a.slot >= activePerHalf || b.slot >= activePerHalf) return false;
    const BattlePokemon* pa = MonPtr(a);
    const BattlePokemon* pb = MonPtr(b);
    if (!pa || !pb || pa->fainted || pb->fainted) return false;
    if (a.side == b.side && a.slot == b.slot) return false;
    if (activePerHalf <= 2) return true;
    if (a.side == b.side) return std::abs(a.slot - b.slot) == 1;
    return std::abs(a.slot + b.slot + 1 - activePerHalf) <= 1;
}

std::vector<SlotRef> Battle::AdjacentAllies(int side, int slot) const {
    std::vector<SlotRef> out;
    SlotRef me{side, slot};
    if (!me.Valid() || slot >= activePerHalf) return out;
    for (const SlotRef& s : ActiveSlots(false)) {
        if (s.side != side || s.slot == slot) continue;
        if (IsAdjacentSlots(me, s)) out.push_back(s);
    }
    return out;
}

std::vector<SlotRef> Battle::AdjacentFoes(int side, int slot) const {
    std::vector<SlotRef> out;
    SlotRef me{side, slot};
    if (!me.Valid() || slot >= activePerHalf) return out;
    if (activePerHalf <= 2) {
        for (const SlotRef& s : ActiveSlots(false)) {
            if (s.side == side) continue;
            out.push_back(s);
        }
        return out;
    }
    for (const SlotRef& s : ActiveSlots(false)) {
        if (s.side == side) continue;
        if (IsAdjacentSlots(me, s)) out.push_back(s);
    }
    return out;
}

std::vector<SlotRef> Battle::Allies(int side, int slot) const {
    std::vector<SlotRef> out;
    SlotRef me{side, slot};
    if (!me.Valid()) return out;
    for (const SlotRef& s : ActiveSlots(false)) {
        if (s.side == side && s.slot != slot) out.push_back(s);
    }
    return out;
}

std::vector<SlotRef> Battle::Foes(int side, int slot, bool includeFainted) const {
    std::vector<SlotRef> out;
    if (side < 0 || side > 1) return out;
    for (int sl = 0; sl < activePerHalf; ++sl) {
        const int idx = active[1 - side][sl];
        if (idx < 0 || idx >= static_cast<int>(team[1 - side].size())) continue;
        if (!includeFainted && team[1 - side][idx].fainted) continue;
        out.push_back(SlotRef{1 - side, sl});
    }
    return out;
}

void Battle::ShuffleRange(std::vector<int>& order, int start, int end) {
    if (end > static_cast<int>(order.size())) end = static_cast<int>(order.size());
    while (start < end - 1) {
        const int nextIndex = rng.Random(start, end);
        if (start != nextIndex) std::swap(order[start], order[nextIndex]);
        ++start;
    }
}

std::vector<SlotRef> Battle::SpeedOrder(std::vector<SlotRef> list, bool shuffleTies) {
    if (list.size() < 2) return list;
    auto speedOf = [&](const SlotRef& s) {
        const BattlePokemon* p = MonPtr(s);
        return p ? EffectiveSpeed(data, *p, EffectiveWeather()) : -1;
    };
    std::stable_sort(list.begin(), list.end(), [&](const SlotRef& a, const SlotRef& b) {
        return speedOf(a) > speedOf(b);
    });
    if (shuffleTies) {
        int i = 0;
        const int n = static_cast<int>(list.size());
        while (i < n) {
            int j = i + 1;
            const int sp = speedOf(list[static_cast<size_t>(i)]);
            while (j < n && speedOf(list[static_cast<size_t>(j)]) == sp) ++j;
            int pos = i;
            while (pos < j - 1) {
                const int nextIndex = rng.Random(pos, j);
                if (pos != nextIndex) std::swap(list[static_cast<size_t>(pos)], list[static_cast<size_t>(nextIndex)]);
                ++pos;
            }
            i = j;
        }
    }
    return list;
}

SlotRef Battle::SampleTargets(const std::vector<SlotRef>& list, bool consumeRng) {
    if (list.empty()) return SlotRef{-1, -1};
    if (!consumeRng) return list[0];
    const int n = static_cast<int>(list.size());
    const int idx = rng.Random(n); // sample(): consume tambien con n == 1
    const int v = (idx < 0 ? 0 : idx) % n;
    return list[static_cast<size_t>(v)];
}

SlotRef Battle::RandomFoe(SlotRef user, bool consumeRng) {
    const std::vector<SlotRef> alive = Foes(user.side, user.slot, false);
    if (!alive.empty()) return SampleTargets(alive, consumeRng);
    // fallback: foe.active[0]
    if (activePerHalf > 0) {
        const int idx = active[1 - user.side][0];
        if (idx >= 0 && idx < static_cast<int>(team[1 - user.side].size())) return SlotRef{1 - user.side, 0};
    }
    return SlotRef{-1, -1};
}

SlotRef Battle::RandomTarget(int side, int slot, const MoveData& mv, bool consumeRng) {
    SlotRef user{side, slot};
    if (!user.Valid() || slot >= activePerHalf) return SlotRef{-1, -1};
    const std::string& t = mv.target;
    if (t == "self" || t == "all" || t == "allySide" || t == "allyTeam" || t == "adjacentAllyOrSelf") return user;
    if (t == "adjacentAlly") {
        if (format == cc::Format::Singles) return SlotRef{-1, -1};
        const std::vector<SlotRef> adj = AdjacentAllies(side, slot);
        if (adj.empty()) return SlotRef{-1, -1};
        return SampleTargets(adj, consumeRng);
    }
    if (format == cc::Format::Singles) {
        if (active[1 - side][0] >= 0) return SlotRef{1 - side, 0};
        return SlotRef{-1, -1};
    }
    if (activePerHalf > 2) {
        if (t == "adjacentFoe" || t == "normal" || t == "randomNormal") {
            const std::vector<SlotRef> adj = AdjacentFoes(side, slot);
            if (!adj.empty()) return SampleTargets(adj, consumeRng);
            const int mirrorSlot = activePerHalf - 1 - slot;
            return SlotRef{1 - side, mirrorSlot};
        }
    }
    return RandomFoe(user, consumeRng);
}

bool Battle::TracksTarget(SlotRef user, const MoveData& mv) const {
    if (mv.tracksTarget || mv.id == "snipeshot") return true;
    const BattlePokemon* p = MonPtr(user);
    return p && (p->abilityId == "stalwart" || p->abilityId == "propellertail");
}

bool Battle::IsSmartTargetMove(const MoveData& mv) const {
    return mv.smartTarget || mv.id == "dragondarts";
}

// getTarget de Showdown (battle.js:2010-2043). Consume RNG como getRandomTarget si hace falta.
SlotRef Battle::GetTargetForAction(SlotRef user, const MoveData& mv, int targetLoc, SlotRef originalTarget, bool hasOriginal, bool consumeRng) {
    if (!user.Valid() || !MonPtr(user)) return SlotRef{-1, -1};
    const bool tracks = TracksTarget(user, mv);
    if (tracks && hasOriginal && originalTarget.Valid() && IsActiveTeamIndex(originalTarget.side, active[originalTarget.side][originalTarget.slot])) {
        return originalTarget;
    }
    if (IsSmartTargetMove(mv)) {
        const SlotRef cur = GetAtLoc(user, targetLoc);
        const BattlePokemon* cp = MonPtr(cur);
        if (cp && !cp->fainted) return cur;
        return RandomTarget(user.side, user.slot, mv, consumeRng);
    }
    const int selfLoc = GetLocOf(user, user);
    if ((mv.target == "adjacentAlly" || mv.target == "any" || mv.target == "normal") && targetLoc == selfLoc) {
        return SlotRef{-1, -1};
    }
    if (mv.target != "randomNormal") {
        // validTargetLoc(targetLoc, source, move.target): formula directa sobre locs.
        const SlotRef cand = GetAtLoc(user, targetLoc);
        bool geom = false;
        if (targetLoc != 0) {
            const int numSlots = activePerHalf;
            const int sourceLoc = selfLoc;
            if (std::abs(targetLoc) <= numSlots) {
                const bool isSelf = sourceLoc == targetLoc;
                const bool isFoe = targetLoc > 0;
                const int acrossFromTargetLoc = -(numSlots + 1 - targetLoc);
                const bool isAdjacent = targetLoc > 0 ? std::abs(acrossFromTargetLoc - sourceLoc) <= 1
                                                      : std::abs(targetLoc - sourceLoc) == 1;
                const std::string& tt = mv.target;
                if (tt == "randomNormal" || tt == "scripted" || tt == "normal") geom = isAdjacent;
                else if (tt == "adjacentAlly") geom = isAdjacent && !isFoe;
                else if (tt == "adjacentAllyOrSelf") geom = (isAdjacent && !isFoe) || isSelf;
                else if (tt == "adjacentFoe") geom = isAdjacent && isFoe;
                else if (tt == "any") geom = !isSelf;
            }
        }
        if (geom) {
            const BattlePokemon* cp = MonPtr(cand);
            if (cp) {
                if (cp->fainted) {
                    if (cand.side == user.side) {
                        if (mv.target == "adjacentAllyOrSelf") return user;
                        return cand;
                    }
                    // rival debilitado: cae a getRandomTarget
                } else {
                    return cand;
                }
            }
        }
    }
    return RandomTarget(user.side, user.slot, mv, consumeRng);
}

SlotRef Battle::ApplyRedirection(int side, int slot, const MoveData& mv, SlotRef target) {
    SlotRef user{side, slot};
    if (!user.Valid() || activePerHalf <= 1) return target;
    if (TracksTarget(user, mv)) return target;
    struct RedirectCand {
        SlotRef holder;
        int priority;
        int speed;
        int effectOrder;
        int kind; // 0 FollowMe, 1 RagePowder, 2 StormDrain/LightningRod
    };
    std::vector<RedirectCand> cands;
    for (const SlotRef& s : ActiveSlots(false)) {
        const BattlePokemon& p = MonAt(s);
        if (p.followMe) {
            // Follow Me redirige si validTarget(poseedor, usuario, move.target)
            if (ValidTargetGeom(user, s, mv.target)) cands.push_back({s, 1, EffectiveSpeed(data, p, EffectiveWeather()), p.followMeOrder, 0});
        } else if (p.ragePowder) {
            if (!PowderImmune(MonAt(user)) && ValidTargetGeom(user, s, mv.target)) {
                cands.push_back({s, 1, EffectiveSpeed(data, p, EffectiveWeather()), p.ragePowderOrder, 1});
            }
        }
        if (EffAbility(p) == "stormdrain" && mv.type == "water") {
            std::string rt = mv.target;
            if (rt == "randomNormal" || rt == "adjacentFoe") rt = "normal";
            if (ValidTargetGeom(user, s, rt)) cands.push_back({s, 0, EffectiveSpeed(data, p, EffectiveWeather()), 0, 2});
        }
        if (EffAbility(p) == "lightningrod" && mv.type == "electric") {
            std::string rt = mv.target;
            if (rt == "randomNormal" || rt == "adjacentFoe") rt = "normal";
            if (ValidTargetGeom(user, s, rt)) cands.push_back({s, 0, EffectiveSpeed(data, p, EffectiveWeather()), 0, 2});
        }
    }
    if (cands.empty()) return target;
    // priorityEvent("RedirectTarget"): prioridad desc, velocidad desc, effectOrder asc/desc. Follow Me/Rage Powder
    // tienen prioridad 1 y ganan a Storm Drain/Lightning Rod (0); entre iguales, el mas rapido; empate: orden de creacion.
    std::stable_sort(cands.begin(), cands.end(), [](const RedirectCand& a, const RedirectCand& b) {
        if (a.priority != b.priority) return a.priority > b.priority;
        if (a.speed != b.speed) return a.speed > b.speed;
        if (a.effectOrder != b.effectOrder) return a.effectOrder < b.effectOrder;
        return false;
    });
    const RedirectCand& win = cands.front();
    if (win.holder != target && (win.kind == 2)) {
        Event e;
        e.type = EventType::Activated;
        e.side = win.holder.side;
        e.slot = win.holder.slot;
        e.otherSide = user.side;
        e.otherSlot = user.slot;
        e.moveId = mv.id;
        e.text = MonAt(win.holder).abilityId;
        Emit(e);
    }
    return win.holder;
}

// getMoveTargets de Showdown (pokemon.js:474-537) con redireccion y smartTarget. Consume RNG de getRandomTarget.
std::vector<SlotRef> Battle::BuildMoveTargets(SlotRef user, const MoveData& mv, SlotRef target, bool& smartTargetActive, bool applyRedirection) {
    std::vector<SlotRef> targets;
    smartTargetActive = IsSmartTargetMove(mv);
    const std::string& tt = mv.target;
    auto alliesAndSelf = [&]() {
        std::vector<SlotRef> out;
        for (int sl = 0; sl < activePerHalf; ++sl) {
            const int idx = active[user.side][sl];
            if (idx < 0 || idx >= static_cast<int>(team[user.side].size())) continue;
            if (team[user.side][idx].fainted) continue;
            out.push_back(SlotRef{user.side, sl});
        }
        return out;
    };
    if (tt == "all" || tt == "foeSide" || tt == "allySide" || tt == "allyTeam") {
        if (tt.rfind("foe", 0) != 0) {
            const std::vector<SlotRef> as = alliesAndSelf();
            targets.insert(targets.end(), as.begin(), as.end());
        }
        if (tt.rfind("ally", 0) != 0) {
            const std::vector<SlotRef> fs = Foes(user.side, user.slot, true);
            targets.insert(targets.end(), fs.begin(), fs.end());
        }
        return targets;
    }
    if (tt == "allAdjacent" || tt == "allAdjacentFoes") {
        if (tt == "allAdjacent") {
            const std::vector<SlotRef> aa = AdjacentAllies(user.side, user.slot);
            targets.insert(targets.end(), aa.begin(), aa.end());
        }
        const std::vector<SlotRef> af = AdjacentFoes(user.side, user.slot);
        targets.insert(targets.end(), af.begin(), af.end());
        return targets;
    }
    if (tt == "allies") {
        return alliesAndSelf();
    }
    SlotRef selected = target;
    const BattlePokemon* tp = MonPtr(target);
    if (!tp || (tp->fainted && target.side != user.side)) {
        const SlotRef possible = RandomTarget(user.side, user.slot, mv, true);
        if (!possible.Valid()) return targets;
        target = possible;
    }
    if (activePerHalf > 1 && !TracksTarget(user, mv)) {
        const int selfLoc = GetLocOf(user, user);
        (void)selfLoc;
        if (applyRedirection && !mv.tracksTarget) {
            const SlotRef redirected = ApplyRedirection(user.side, user.slot, mv, target);
            if (redirected != target && IsSmartTargetMove(mv)) smartTargetActive = false;
            target = redirected;
        }
    }
    if (smartTargetActive) {
        // getSmartTargets: objetivo + primer aliado adyacente vivo del objetivo; si no existe, smartTarget=false.
        std::vector<SlotRef> adj = AdjacentAllies(target.side, target.slot);
        adj.erase(std::remove_if(adj.begin(), adj.end(), [&](const SlotRef& s) { return s == user; }), adj.end());
        const BattlePokemon* tpm = MonPtr(target);
        if (adj.empty() || !tpm || tpm->fainted) {
            smartTargetActive = false;
            if (!tpm || tpm->fainted) {
                if (!adj.empty()) targets.push_back(adj[0]);
                return targets;
            }
            targets.push_back(target);
            return targets;
        }
        targets.push_back(target);
        targets.push_back(adj[0]);
        return targets;
    }
    targets.push_back(target);
    const BattlePokemon* fp = MonPtr(target);
    if (fp && fp->fainted) return {};
    (void)selected;
    return targets;
}

std::vector<SlotRef> Battle::GetMoveTargets(int side, int slot, const MoveData& mv, int targetSide, int targetSlot, bool applyRedirection) {
    if (side < 0 || side > 1 || slot < 0 || slot >= activePerHalf) return {};
    SlotRef user{side, slot};
    const BattlePokemon* up = MonPtr(user);
    if (!up) return {};
    SlotRef chosenTarget{-1, -1};
    if (targetSide >= 0 && targetSlot >= 0) {
        if (targetSide > 1 || targetSlot >= activePerHalf) return {};
        chosenTarget = SlotRef{targetSide, targetSlot};
    }
    bool smart = false;
    return BuildMoveTargets(user, mv, chosenTarget, smart, applyRedirection);
}

bool Battle::ValidTargetGeom(SlotRef source, SlotRef target, const std::string& targetType) const {
    if (!source.Valid() || !target.Valid()) return false;
    if (source.slot >= activePerHalf || target.slot >= activePerHalf) return false;
    if (source.side < 0 || source.side > 1 || target.side < 0 || target.side > 1) return false;
    const int numSlots = activePerHalf;
    const int sourceLoc = -(source.slot + 1);
    const int targetLoc = (target.side == source.side) ? -(target.slot + 1) : (target.slot + 1);
    if (targetLoc == 0) return true;
    if (std::abs(targetLoc) > numSlots) return false;
    const bool isSelf = source.side == target.side && source.slot == target.slot;
    const bool isFoe = targetLoc > 0;
    const int acrossFromTargetLoc = -(numSlots + 1 - targetLoc);
    const bool isAdjacent = targetLoc > 0 ? std::abs(acrossFromTargetLoc - sourceLoc) <= 1
                                          : std::abs(targetLoc - sourceLoc) == 1;
    if (targetType == "randomNormal" || targetType == "scripted" || targetType == "normal") return isAdjacent;
    if (targetType == "adjacentAlly") return isAdjacent && !isFoe;
    if (targetType == "adjacentAllyOrSelf") return (isAdjacent && !isFoe) || isSelf;
    if (targetType == "adjacentFoe") return isAdjacent && isFoe;
    if (targetType == "any") return !isSelf;
    return false;
}

bool Battle::IsValidTargetLoc(int side, int slot, int targetSide, int targetSlot, const std::string& targetType) const {
    return ValidTargetGeom(SlotRef{side, slot}, SlotRef{targetSide, targetSlot}, targetType);
}

bool Battle::IsValidTarget(int side, int slot, int moveIndex, int targetSide, int targetSlot) const {
    if (side < 0 || side > 1 || slot < 0 || slot >= activePerHalf) return false;
    const int idx = active[side][slot];
    if (idx < 0 || idx >= static_cast<int>(team[side].size())) return false;
    const BattlePokemon& p = team[side][idx];
    if (moveIndex < 0 || moveIndex >= 4 || p.moveIds[moveIndex].empty()) return false;
    const MoveData& mv = data.Move(p.moveIds[moveIndex]);
    if (targetSide < 0 || targetSide > 1 || targetSlot < 0 || targetSlot >= activePerHalf) return false;
    const int tidx = active[targetSide][targetSlot];
    if (tidx < 0 || tidx >= static_cast<int>(team[targetSide].size())) return false;
    return ValidTargetGeom(SlotRef{side, slot}, SlotRef{targetSide, targetSlot}, mv.target);
}

bool Battle::IsValidMoveChoice(int side, int slot, int moveIndex, int targetSide, int targetSlot) const {
    if (side < 0 || side > 1 || slot < 0 || slot >= activePerHalf) return false;
    const int idx = active[side][slot];
    if (idx < 0 || idx >= static_cast<int>(team[side].size())) return false;
    const BattlePokemon& p = team[side][idx];
    if (p.fainted) return false;
    if (moveIndex < 0 || moveIndex >= 4 || p.moveIds[moveIndex].empty()) return false;
    const MoveData& mv = data.Move(p.moveIds[moveIndex]);
    // Chaleco Asalto: prohibido elegir movimientos de estado (Klutz lo anula).
    if (ItemActive(p) && p.itemId == "assaultvest" && mv.category == "Status" && mv.id != "mefirst") return false;
    // Objetos Choice (si no hay Klutz) o Gorilla Tactics: solo el movimiento elegido la primera vez.
    const bool choice = ItemActive(p) && (p.itemId == "choiceband" || p.itemId == "choicespecs" || p.itemId == "choicescarf");
    const bool gorilla = (EffAbility(p) == "gorillatactics");
    if ((choice || gorilla) && p.choiceLockSlot >= 0 && moveIndex != p.choiceLockSlot) return false;
    // M1l-b: legalidad de eleccion (onDisableMove de Showdown):
    if (p.tauntTurns > 0 && mv.category == "Status" && mv.id != "mefirst") return false;
    if (p.disableTurns > 0 && mv.id == p.disableMoveId) return false;
    if (p.encoreTurns > 0 && !p.encoreMoveId.empty() && mv.id != p.encoreMoveId) return false;
    if (p.torment && !p.lastMoveId.empty() && p.lastMoveId != "struggle" && mv.id == p.lastMoveId) return false;
    if (mv.id != "struggle") {
        for (const SlotRef& fs : ActiveSlots(false)) {
            if (fs.side == side) continue;
            const BattlePokemon& foeP = MonAt(fs);
            if (!foeP.imprison) continue;
            for (const std::string& id : foeP.moveIds) {
                if (id == mv.id) return false;
            }
        }
    }
    const std::string& tt = mv.target;
    const bool choosable = (tt == "normal" || tt == "any" || tt == "adjacentAlly" ||
                            tt == "adjacentAllyOrSelf" || tt == "adjacentFoe");
    if (choosable) {
        if (activePerHalf > 1) {
            if (targetSide < 0 || targetSlot < 0) return false;
            return IsValidTarget(side, slot, moveIndex, targetSide, targetSlot);
        }
        if (targetSide >= 0 || targetSlot >= 0) {
            return IsValidTarget(side, slot, moveIndex, targetSide, targetSlot);
        }
        return true;
    }
    // Movimiento no elegible por el jugador: no admite objetivo explicito.
    return targetSide < 0 && targetSlot < 0;
}

bool Battle::IsValidSwitchChoice(int side, int slot, int teamIndex) const {
    return IsValidSwitchChoiceSlot(side, slot, teamIndex);
}

bool Battle::IsValidSwitchChoiceSlot(int side, int slot, int teamIndex, bool forced) const {
    if (side < 0 || side > 1 || slot < 0 || slot >= activePerHalf || team[side].empty()) return false;
    if (teamIndex < 0 || teamIndex >= static_cast<int>(team[side].size())) return false;
    // M1l-e: Revival Blessing: el pivote pendiente exige elegir un Pokemon debilitado de la banca (no el activo).
    if (pivotPending && pivotKind == "revival" && pivotSide == side) return team[side][teamIndex].fainted;
    if (pivotPending) {
        if (pivotSide != side || slot != pivotSlot) return false;
        const int pidx = active[side][slot];
        if (pidx < 0 || pidx >= static_cast<int>(team[side].size())) return false;
        if (teamIndex == pidx || SlotOfTeamIndex(side, teamIndex) >= 0) return false;
        return !team[side][teamIndex].fainted;
    }
    const int idx = active[side][slot];
    if (idx < 0 || idx >= static_cast<int>(team[side].size())) return false;
    if (teamIndex == idx) return false;
    if (SlotOfTeamIndex(side, teamIndex) >= 0) return false;
    const bool replPhase = NeedsReplacement(0) || NeedsReplacement(1);
    if (replPhase) {
        if (!team[side][idx].fainted) return false;
        if (team[side][teamIndex].fainted) return false;
        // No se puede elegir dos veces el mismo Pokemon de banca en el paso de reemplazo.
        for (int sl = 0; sl < activePerHalf; ++sl) {
            if (sl == slot) continue;
            const int aidx = active[side][sl];
            if (aidx < 0 || !team[side][aidx].fainted) continue;
            if (chosen[side][sl].kind == ChoiceKind::Switch && chosen[side][sl].index == teamIndex) return false;
        }
        return true;
    }
    if (team[side][idx].fainted || team[side][teamIndex].fainted) return false;
    // M1l-b/M1l-f: un activo vivo atrapado no puede hacer cambio voluntario; pivotes/reemplazos forzados no.
    if (!forced && !pivotPending && IsTrapped(side, slot)) return false;
    return true;
}

bool Battle::IsValidShift(int side, int slot) const {
    if (format != cc::Format::Triples) return false;
    if (side < 0 || side > 1 || slot < 0 || slot >= activePerHalf) return false;
    if (slot == 1) return false;
    const int idx = active[side][slot];
    if (idx < 0 || idx >= static_cast<int>(team[side].size())) return false;
    if (team[side][idx].fainted) return false;
    return true;
}

// M1l-b: traduce un id de movimiento a su ranura en el moveset (-1 si no esta).
static int FindMoveSlot(const BattlePokemon& p, const std::string& moveId) {
    if (moveId.empty()) return -1;
    for (int i = 0; i < 4; ++i) {
        if (p.moveIds[i] == moveId) return i;
    }
    return -1;
}

// M1l-b/M1l-f: regla completa de atrapamiento (bloquea el cambio voluntario; no afecta a DragOut/reemplazos/pivotes).
// Fuentes: trampa parcial M1l-b (fuente activa/viva con activeTurns>0), volatil "trapped" persistente M1l-f
// (Mean Look/Block/Spider Web/Jaw Lock/Spirit Shackle/Thousand Waves, ligado a un trapper activo/vivo), Octolock
// (fuente activa/viva), No Retreat (noretreat) y pseudo-clima Fairy Lock. Ghost (tipos actuales/Tera) es inmune a
// todas (runStatusImmunity('trapped') de Showdown).
bool Battle::IsTrapped(int side, int slot) const {
    const BattlePokemon* pp = MonPtr(SlotRef{side, slot});
    if (!pp) return false;
    const BattlePokemon& p = *pp;
    if (p.fainted) return false;
    if (HasCurrentType(data, p, "ghost")) return false;
    // Trampa parcial (M1l-b): fuente activa/viva y con activeTurns > 0.
    if (p.partialTrapTurns > 0) {
        const int ss = p.partialTrapSourceSide;
        const int st = p.partialTrapSourceTeam;
        if (ss >= 0 && ss <= 1 && st >= 0 && st < static_cast<int>(team[ss].size())) {
            const BattlePokemon& src = team[ss][st];
            if (SlotOfTeamIndex(ss, st) >= 0 && !src.fainted && src.hp > 0 && src.activeTurns > 0) return true;
        }
    }
    // Volatil "trapped" persistente (M1l-f): el trapper debe seguir activo y vivo (al salir se libera el volatil).
    if (!p.boundTrapMove.empty()) {
        const int ss = p.boundTrapSourceSide;
        const int st = p.boundTrapSourceTeam;
        if (ss >= 0 && ss <= 1 && st >= 0 && st < static_cast<int>(team[ss].size()) && SlotOfTeamIndex(ss, st) >= 0) {
            const BattlePokemon& src = team[ss][st];
            if (!src.fainted && src.hp > 0) return true;
        }
    }
    // Octolock: onTrapPokemon solo si la fuente sigue activa (isActive) y viva.
    if (!p.octolockMove.empty()) {
        const int ss = p.octolockSourceSide;
        const int st = p.octolockSourceTeam;
        if (ss >= 0 && ss <= 1 && st >= 0 && st < static_cast<int>(team[ss].size()) && SlotOfTeamIndex(ss, st) >= 0 &&
            !team[ss][st].fainted && team[ss][st].hp > 0) {
            return true;
        }
    }
    if (p.noRetreat) return true;        // volatil noretreat: onTrapPokemon tryTrap()
    if (fairyLockTurns > 0) return true; // pseudoWeather fairylock: onTrapPokemon tryTrap() a todos los activos
    return false;
}

bool Battle::IsSeeded(int side, int slot) const {
    const BattlePokemon* p = MonPtr(SlotRef{side, slot});
    return p && p->leechSeed;
}

bool Battle::IsCursed(int side, int slot) const {
    const BattlePokemon* p = MonPtr(SlotRef{side, slot});
    return p && p->cursed;
}

int Battle::PartialTrapTurns(int side, int slot) const {
    const BattlePokemon* p = MonPtr(SlotRef{side, slot});
    return p ? p->partialTrapTurns : 0;
}

std::string Battle::PartialTrapMove(int side, int slot) const {
    const BattlePokemon* p = MonPtr(SlotRef{side, slot});
    return p ? p->partialTrapMove : std::string();
}

bool Battle::IsTaunted(int side, int slot) const { return TauntTurns(side, slot) > 0; }

int Battle::TauntTurns(int side, int slot) const {
    const BattlePokemon* p = MonPtr(SlotRef{side, slot});
    return p ? p->tauntTurns : 0;
}

bool Battle::IsEncored(int side, int slot) const { return EncoreTurns(side, slot) > 0; }

int Battle::EncoreTurns(int side, int slot) const {
    const BattlePokemon* p = MonPtr(SlotRef{side, slot});
    return p ? p->encoreTurns : 0;
}

std::string Battle::EncoredMove(int side, int slot) const {
    const BattlePokemon* p = MonPtr(SlotRef{side, slot});
    return p ? p->encoreMoveId : std::string();
}

bool Battle::IsDisabled(int side, int slot) const { return DisableTurns(side, slot) > 0; }

int Battle::DisableTurns(int side, int slot) const {
    const BattlePokemon* p = MonPtr(SlotRef{side, slot});
    return p ? p->disableTurns : 0;
}

std::string Battle::DisabledMove(int side, int slot) const {
    const BattlePokemon* p = MonPtr(SlotRef{side, slot});
    return p ? p->disableMoveId : std::string();
}

bool Battle::HasTorment(int side, int slot) const {
    const BattlePokemon* p = MonPtr(SlotRef{side, slot});
    return p && p->torment;
}

bool Battle::HasImprison(int side, int slot) const {
    const BattlePokemon* p = MonPtr(SlotRef{side, slot});
    return p && p->imprison;
}

int Battle::PerishTurns(int side, int slot) const {
    const BattlePokemon* p = MonPtr(SlotRef{side, slot});
    return p ? p->perishTurns : 0;
}

int Battle::YawnTurns(int side, int slot) const {
    const BattlePokemon* p = MonPtr(SlotRef{side, slot});
    return p ? p->yawnTurns : 0;
}

bool Battle::HasDestinyBond(int side, int slot) const {
    const BattlePokemon* p = MonPtr(SlotRef{side, slot});
    return p && p->destinyBond;
}
namespace {

const char* ZGenericMoveId(const std::string& type) {
    static const struct { const char* type; const char* id; } table[18] = {
        {"normal", "breakneckblitz"}, {"fire", "infernooverdrive"}, {"water", "hydrovortex"},
        {"electric", "gigavolthavoc"}, {"grass", "bloomdoom"}, {"ice", "subzeroslammer"},
        {"fighting", "alloutpummeling"}, {"poison", "aciddownpour"}, {"ground", "tectonicrage"},
        {"flying", "supersonicskystrike"}, {"psychic", "shatteredpsyche"}, {"bug", "savagespinout"},
        {"rock", "continentalcrush"}, {"ghost", "neverendingnightmare"}, {"dragon", "devastatingdrake"},
        {"dark", "blackholeeclipse"}, {"steel", "corkscrewcrash"}, {"fairy", "twinkletackle"},
    };
    for (const auto& e : table) {
        if (type == e.type) return e.id;
    }
    return "";
}

const char* MaxMoveIdForType(const std::string& type) {
    static const struct { const char* type; const char* id; } table[19] = {
        {"normal", "maxstrike"}, {"fire", "maxflare"}, {"water", "maxgeyser"}, {"rock", "maxrockfall"},
        {"ice", "maxhailstorm"}, {"electric", "maxlightning"}, {"psychic", "maxmindstorm"}, {"grass", "maxovergrowth"},
        {"fairy", "maxstarfall"}, {"fighting", "maxknuckle"}, {"poison", "maxooze"}, {"steel", "maxsteelspike"},
        {"ground", "maxquake"}, {"flying", "maxairstream"}, {"bug", "maxflutterby"}, {"ghost", "maxphantasm"},
        {"dark", "maxdarkness"}, {"dragon", "maxwyrmwind"}, {"stellar", "maxstrike"},
    };
    for (const auto& e : table) {
        if (type == e.type) return e.id;
    }
    return "";
}

} // namespace

bool Battle::IsValidTeraType(const std::string& type) {
    static const char* types[19] = {"bug", "dark", "dragon", "electric", "fairy", "fighting", "fire", "flying", "ghost",
                                    "grass", "ground", "ice", "normal", "poison", "psychic", "rock", "steel", "water",
                                    "stellar"};
    for (const char* t : types) {
        if (type == t) return true;
    }
    return false;
}

bool Battle::CanMegaEvolve(int side, int slot) const {
    if (side < 0 || side > 1 || slot < 0 || slot >= activePerHalf || team[side].empty()) return false;
    const BattlePokemon& p = team[side][active[side][slot]];
    if (p.fainted || megaUsed[side] || dynamaxUsed[side]) return false;
    if (p.megad || p.primal || p.dynamaxed || p.terastallized) return false;
    return !p.megaFormId.empty();
}

bool Battle::CanUltraBurst(int side, int slot) const {
    if (side < 0 || side > 1 || slot < 0 || slot >= activePerHalf || team[side].empty()) return false;
    const BattlePokemon& p = team[side][active[side][slot]];
    if (p.fainted || megaUsed[side] || dynamaxUsed[side]) return false;
    if (p.megad || p.primal || p.dynamaxed || p.terastallized) return false;
    return p.megaFormId == "necrozmaultra";
}

bool Battle::CanTerastallize(int side, int slot) const {
    if (side < 0 || side > 1 || slot < 0 || slot >= activePerHalf || team[side].empty()) return false;
    const BattlePokemon& p = team[side][active[side][slot]];
    if (p.fainted || teraUsed[side] || p.terastallized || p.dynamaxed) return false;
    if (p.megad || p.primal) return false;
    if (!p.megaFormId.empty()) return false; // piedra Mega/Rayquaza con Ascenso Draco/Ultra (cacheado)
    const ItemData* item = FindItem(data, p.itemId);
    if (item && item->hasZMove) return false; // cualquier cristal Z bloquea Tera
    const SpeciesData& sp = data.Species(p.speciesId);
    if (sp.isMega || sp.isPrimal || p.speciesId == "necrozmaultra" || p.speciesId == "terapagosstellar") return false;
    if (p.teraType.empty() || !IsValidTeraType(p.teraType)) return false;
    return true;
}

bool Battle::CanGigantamax(int side, int slot) const {
    if (side < 0 || side > 1 || slot < 0 || slot >= activePerHalf || team[side].empty()) return false;
    const BattlePokemon& p = team[side][active[side][slot]];
    if (!p.gigantamaxFactor) return false;
    return !data.Species(p.speciesId).canGigantamax.empty();
}

ZMoveInfo Battle::GetZMove(int side, int moveIndex, int slot) const {
    ZMoveInfo info;
    if (side < 0 || side > 1 || slot < 0 || slot >= activePerHalf || team[side].empty()) return info;
    const BattlePokemon& p = team[side][active[side][slot]];
    if (p.fainted || zMoveUsed[side]) return info;
    const ItemData* item = FindItem(data, p.itemId);
    if (!item || !item->hasZMove) return info;
    if (!item->itemUserIds.empty() &&
        std::find(item->itemUserIds.begin(), item->itemUserIds.end(), p.speciesId) == item->itemUserIds.end()) {
        return info;
    }
    // Revision M1k: canZMove exige al menos una ranura con PP y habilitada (mustStruggle): si todas estan
    // deshabilitadas (Taunt/Disable/Encore/Torment/Imprison/AV/Choice), no hay Z posible.
    bool anyEnabled = false;
    for (int j = 0; j < 4; ++j) {
        if (!p.moveIds[j].empty() && p.pp[j] > 0 && IsValidMoveChoice(side, j)) { anyEnabled = true; break; }
    }
    if (!anyEnabled) return info;
    if (moveIndex < 0 || moveIndex >= 4 || p.moveIds[moveIndex].empty() || p.pp[moveIndex] <= 0) return info;
    const MoveData& base = data.Move(p.moveIds[moveIndex]);
    if (!item->zMoveFromId.empty()) {
        if (base.id != item->zMoveFromId) return info;
        if (item->zMoveId.empty()) return info;
        const MoveData& z = data.Move(item->zMoveId);
        info.valid = true;
        info.isSpecific = true;
        info.moveId = z.id;
        info.displayName = z.nameEn;
        info.type = z.type;
        info.category = z.category;
        info.basePower = z.basePower;
        info.actionPriority = 0;
        return info;
    }
    if (item->zMoveGeneric) {
        if (base.type != item->zMoveType) return info;
        if (base.category == "Status") {
            if (!base.hasZMove) return info;
            info.valid = true;
            info.isStatus = true;
            info.moveId = base.id;
            info.displayName = "Z-" + base.nameEn;
            info.type = base.type;
            info.category = "Status";
            info.basePower = 0;
            info.actionPriority = MovePriority(data, base, p, terrain);
            return info;
        }
        if (!base.hasZMove || base.zMoveBasePower <= 0) return info;
        const char* zid = ZGenericMoveId(base.type);
        if (!zid || !*zid) return info;
        const MoveData& z = data.Move(zid);
        info.valid = true;
        info.isStatus = false;
        info.moveId = z.id;
        info.displayName = z.nameEn;
        info.type = base.type;
        info.category = base.category;
        info.basePower = base.zMoveBasePower;
        info.actionPriority = 0;
        return info;
    }
    return info;
}

bool Battle::HasAnyZMove(int side, int slot) const {
    for (int i = 0; i < 4; ++i) {
        if (GetZMove(side, i, slot).valid) return true;
    }
    return false;
}

namespace {
// Revision M1k: onModifyType de Showdown (Terrain Pulse segun terreno si el usuario esta grounded, Raging Bull
// formas de Paldea, Natural Gift segun baya). Comun al movimiento normal y a la eleccion de Max/G-Max
// (ModifyType corre antes de getActiveMaxMove: el Max Move y el posible G-Max usan el tipo modificado).
std::string ModifiedMoveType(const CcData& data, const BattlePokemon& att, const MoveData& base, Terrain terrain) {
    std::string type = base.type;
    if (base.id == "terrainpulse" && terrain != Terrain::None && IsGroundedMon(data, att)) {
        switch (terrain) {
        case Terrain::Electric: type = "electric"; break;
        case Terrain::Grassy: type = "grass"; break;
        case Terrain::Psychic: type = "psychic"; break;
        case Terrain::Misty: type = "fairy"; break;
        default: break;
        }
    } else if (base.id == "ragingbull") {
        if (att.speciesId == "taurospaldeacombat") type = "fighting";
        else if (att.speciesId == "taurospaldeablaze") type = "fire";
        else if (att.speciesId == "taurospaldeaaqua") type = "water";
    } else if (base.id == "naturalgift") {
        // Klutz anula Natural Gift (onModifyType de Showdown no cambia el tipo si el objeto se ignora).
        if (ItemActive(att)) {
            if (const ItemData* item = FindItem(data, att.itemId); item && item->hasNaturalGift) type = item->naturalGiftType;
        }
    }
    return type;
}
} // namespace

MaxMoveInfo Battle::GetMaxMove(int side, int moveIndex, int slot) const {
    MaxMoveInfo info;
    if (side < 0 || side > 1 || slot < 0 || slot >= activePerHalf || team[side].empty()) return info;
    const BattlePokemon& p = team[side][active[side][slot]];
    if (p.fainted) return info;
    if (moveIndex < 0 || moveIndex >= 4 || p.moveIds[moveIndex].empty() || p.pp[moveIndex] <= 0) return info;
    const MoveData& base = data.Move(p.moveIds[moveIndex]);
    const std::string effType = ModifiedMoveType(data, p, base, terrain);
    if (base.id == "struggle") return info; // Struggle no tiene Max Move
    // Max Guard: movimientos de estado; deshabilitado con Chaleco Asalto (Klutz lo anula) o Taunt (Showdown maxMoveDisabled).
    if (base.category == "Status") {
        if ((ItemActive(p) && p.itemId == "assaultvest") || p.tauntTurns > 0) return info;
        info.valid = true;
        info.isMaxGuard = true;
        info.moveId = "maxguard";
        info.baseMoveId = base.id;
        info.type = "normal";
        info.category = "Status";
        info.basePower = 0;
        info.actionPriority = 4;
        return info;
    }
    if (!base.IsDamaging()) return info;
    std::string moveId;
    bool isGmax = false;
    const SpeciesData& sp = data.Species(p.speciesId);
    if (p.gigantamaxFactor && !sp.canGigantamax.empty()) {
        auto git = data.moves.find(sp.canGigantamax);
        if (git != data.moves.end() && git->second.type == effType) {
            moveId = sp.canGigantamax;
            isGmax = true;
        }
    }
    if (moveId.empty()) {
        const char* mid = MaxMoveIdForType(effType);
        if (!mid || !*mid) return info;
        moveId = mid;
    }
    int bp = 0;
    if (moveId == "gmaxdrumsolo" || moveId == "gmaxfireball" || moveId == "gmaxhydrosnipe") {
        bp = 160; // siempre 160 (ignoran habilidades)
    } else {
        bp = base.maxMovePower;
        if (bp <= 0) return info; // movimiento danino sin dato maxMovePower (validado en check_data)
    }
    info.valid = true;
    info.isGmax = isGmax;
    info.moveId = moveId;
    info.baseMoveId = base.id;
    info.type = effType;
    info.category = base.category;
    info.basePower = bp;
    info.actionPriority = 0;
    return info;
}

bool Battle::CanDynamax(int side, int slot) const {
    if (side < 0 || side > 1 || slot < 0 || slot >= activePerHalf || team[side].empty()) return false;
    const BattlePokemon& p = team[side][active[side][slot]];
    if (p.fainted || dynamaxUsed[side] || megaUsed[side]) return false;
    if (p.dynamaxed || p.terastallized || p.megad || p.primal) return false;
    if (!p.megaFormId.empty()) return false;
    const ItemData* item = FindItem(data, p.itemId);
    if (item && item->hasZMove) return false;
    const SpeciesData& sp = data.Species(p.speciesId);
    if (sp.isMega || sp.isPrimal || sp.cannotDynamax || p.speciesId == "necrozmaultra") return false;
    // Al menos un movimiento con Max Move utilizable (pp > 0; estado con AV no vale)
    for (int i = 0; i < 4; ++i) {
        if (GetMaxMove(side, i, slot).valid) return true;
    }
    return false;
}

void Battle::ClearGimmickChoices(int side) {
    if (side < 0 || side > 1) return;
    for (int sl = 0; sl < activePerHalf; ++sl) {
        pendingGimmick[side][sl] = GimmickChoice{};
        if (chosen[side][sl].kind == ChoiceKind::Move) {
            chosen[side][sl].mega = chosen[side][sl].zmove = chosen[side][sl].tera = chosen[side][sl].dynamax = false;
            chosen[side][sl].teraType.clear();
        }
    }
}

bool Battle::SetMegaChoice(int side, bool on) { return SetMegaChoice(side, 0, on); }

bool Battle::SetMegaChoice(int side, int slot, bool on) {
    if (side < 0 || side > 1 || slot < 0 || slot >= activePerHalf) return false;
    if (!on) {
        pendingGimmick[side][slot].mega = false;
        if (chosen[side][slot].kind == ChoiceKind::Move) chosen[side][slot].mega = false;
        return true;
    }
    if (!CanMegaEvolve(side, slot)) return false;
    pendingGimmick[side][slot] = GimmickChoice{};
    pendingGimmick[side][slot].mega = true;
    if (chosen[side][slot].kind == ChoiceKind::Move) {
        chosen[side][slot].mega = true;
        chosen[side][slot].tera = chosen[side][slot].zmove = chosen[side][slot].dynamax = false;
        chosen[side][slot].teraType.clear();
    }
    return true;
}

bool Battle::SetZMoveChoice(int side, bool on) { return SetZMoveChoice(side, 0, on); }

bool Battle::SetZMoveChoice(int side, int slot, bool on) {
    if (side < 0 || side > 1 || slot < 0 || slot >= activePerHalf) return false;
    if (!on) {
        pendingGimmick[side][slot].zmove = false;
        if (chosen[side][slot].kind == ChoiceKind::Move) chosen[side][slot].zmove = false;
        return true;
    }
    if (!HasAnyZMove(side, slot)) return false;
    pendingGimmick[side][slot] = GimmickChoice{};
    pendingGimmick[side][slot].zmove = true;
    if (chosen[side][slot].kind == ChoiceKind::Move) chosen[side][slot].zmove = true;
    return true;
}

bool Battle::SetTeraChoice(int side, const std::string& typeId) { return SetTeraChoice(side, 0, typeId); }

bool Battle::SetTeraChoice(int side, int slot, const std::string& typeId) {
    if (side < 0 || side > 1 || slot < 0 || slot >= activePerHalf) return false;
    std::string t = ToLowerLocal(typeId);
    if (!t.empty() && !IsValidTeraType(t)) return false;
    if (!CanTerastallize(side, slot)) return false;
    pendingGimmick[side][slot] = GimmickChoice{};
    pendingGimmick[side][slot].tera = true;
    pendingGimmick[side][slot].teraType = t;
    if (chosen[side][slot].kind == ChoiceKind::Move) {
        chosen[side][slot].tera = true;
        chosen[side][slot].teraType = t;
    }
    return true;
}

bool Battle::SetDynamaxChoice(int side, bool on) { return SetDynamaxChoice(side, 0, on); }

bool Battle::SetDynamaxChoice(int side, int slot, bool on) {
    if (side < 0 || side > 1 || slot < 0 || slot >= activePerHalf) return false;
    if (!on) {
        pendingGimmick[side][slot].dynamax = false;
        if (chosen[side][slot].kind == ChoiceKind::Move) chosen[side][slot].dynamax = false;
        return true;
    }
    if (!CanDynamax(side, slot)) return false;
    pendingGimmick[side][slot] = GimmickChoice{};
    pendingGimmick[side][slot].dynamax = true;
    if (chosen[side][slot].kind == ChoiceKind::Move) chosen[side][slot].dynamax = true;
    return true;
}

bool Battle::IsValidMoveChoice(int side, int moveIndex) const {
    if (side < 0 || side > 1) return false;
    return IsValidMoveChoice(side, 0, moveIndex, chosen[side][0].targetSide, chosen[side][0].targetSlot);
}

std::string Battle::BindingMove(int side, int slot) const {
    const BattlePokemon* pp = MonPtr(SlotRef{side, slot});
    if (!pp) return std::string();
    const BattlePokemon& p = *pp;
    if (p.fainted || p.boundTrapMove.empty()) return std::string();
    if (HasCurrentType(data, p, "ghost")) return std::string();
    const int ss = p.boundTrapSourceSide;
    const int st = p.boundTrapSourceTeam;
    if (ss < 0 || ss > 1 || st < 0 || st >= static_cast<int>(team[ss].size()) || SlotOfTeamIndex(ss, st) < 0) return std::string();
    const BattlePokemon& src = team[ss][st];
    if (src.fainted || src.hp <= 0) return std::string();
    return p.boundTrapMove;
}

bool Battle::IsValidSwitchChoice(int side, int teamIndex, bool forced) const {
    return IsValidSwitchChoiceSlot(side, 0, teamIndex, forced);
}

bool Battle::IsValidChoiceSlot(int side, int slot, const Choice& c, bool forced) const {
    if (side < 0 || side > 1 || slot < 0 || slot >= activePerHalf) return false;
    if (c.kind == ChoiceKind::Switch) return IsValidSwitchChoiceSlot(side, slot, c.index, forced);
    if (c.kind == ChoiceKind::Shift) return IsValidShift(side, slot);
    if (c.kind != ChoiceKind::Move) return false;
    const int idx = active[side][slot];
    if (idx < 0 || idx >= static_cast<int>(team[side].size())) return false;
    const BattlePokemon& p = team[side][idx];
    if (p.fainted) return false;
    if (c.index < 0 || c.index >= 4 || p.moveIds[c.index].empty()) return false;
    if (c.zmove) {
        if (p.dynamaxed) return false;
        return GetZMove(side, c.index, slot).valid;
    }
    if (c.mega && !CanMegaEvolve(side, slot)) return false;
    if (c.tera && !CanTerastallize(side, slot)) return false;
    if (c.dynamax && !CanDynamax(side, slot)) return false;
    if (p.dynamaxed || c.dynamax) {
        if (p.moveIds[c.index] == "struggle") return IsValidMoveChoice(side, slot, c.index, c.targetSide, c.targetSlot);
        if (!GetMaxMove(side, c.index, slot).valid) return false;
    }
    return IsValidMoveChoice(side, slot, c.index, c.targetSide, c.targetSlot);
}

bool Battle::IsValidChoice(int side, const Choice& c, bool forced) const {
    return IsValidChoiceSlot(side, 0, c, forced);
}

void Battle::ChooseMove(int side, int moveIndex) {
    if (side < 0 || side > 1) return;
    Choice c;
    c.kind = ChoiceKind::Move;
    c.index = moveIndex;
    c.mega = pendingGimmick[side][0].mega;
    c.zmove = pendingGimmick[side][0].zmove;
    c.tera = pendingGimmick[side][0].tera;
    c.dynamax = pendingGimmick[side][0].dynamax;
    c.teraType = pendingGimmick[side][0].teraType;
    chosen[side][0] = c;
}

void Battle::ChooseSwitch(int side, int teamIndex) {
    if (side < 0 || side > 1) return;
    chosen[side][0] = Choice{};
    chosen[side][0].kind = ChoiceKind::Switch;
    chosen[side][0].index = teamIndex;
    pendingGimmick[side][0] = GimmickChoice{};
}

bool Battle::ChooseMove(int side, int slot, int moveIndex, int targetSide, int targetSlot) {
    if (pivotPending || NeedsReplacement(0) || NeedsReplacement(1)) return false;
    if (side < 0 || side > 1 || slot < 0 || slot >= activePerHalf) return false;
    if (!IsValidMoveChoice(side, slot, moveIndex, targetSide, targetSlot)) return false;
    Choice c;
    c.kind = ChoiceKind::Move;
    c.index = moveIndex;
    c.targetSide = targetSide;
    c.targetSlot = targetSlot;
    c.mega = pendingGimmick[side][slot].mega;
    c.zmove = pendingGimmick[side][slot].zmove;
    c.tera = pendingGimmick[side][slot].tera;
    c.dynamax = pendingGimmick[side][slot].dynamax;
    c.teraType = pendingGimmick[side][slot].teraType;
    if (!IsValidChoiceSlot(side, slot, c)) return false;
    chosen[side][slot] = c;
    return true;
}

bool Battle::ChooseSwitch(int side, int slot, int teamIndex) {
    if (pivotPending) {
        if (side != pivotSide || slot != pivotSlot) return false;
        if (pivotKind == "revival") {
            if (teamIndex < 0 || teamIndex >= static_cast<int>(team[side].size()) || !team[side][teamIndex].fainted) return false;
        } else {
            const int pidx = active[side][slot];
            if (pidx < 0) return false;
            if (teamIndex < 0 || teamIndex >= static_cast<int>(team[side].size())) return false;
            if (team[side][teamIndex].fainted || SlotOfTeamIndex(side, teamIndex) >= 0) return false;
        }
        Choice c;
        c.kind = ChoiceKind::Switch;
        c.index = teamIndex;
        chosen[side][slot] = c;
        return true;
    }
    if (side < 0 || side > 1 || slot < 0 || slot >= activePerHalf) return false;
    if (!IsValidSwitchChoiceSlot(side, slot, teamIndex)) return false;
    Choice c;
    c.kind = ChoiceKind::Switch;
    c.index = teamIndex;
    const bool replPhase = NeedsReplacement(0) || NeedsReplacement(1);
    chosen[side][slot] = c;
    pendingGimmick[side][slot] = GimmickChoice{};
    if (replPhase) replacementDone[side][slot] = true;
    return true;
}

bool Battle::ChooseReplacement(int side, int slot, int teamIndex) {
    if (side < 0 || side > 1 || slot < 0 || slot >= activePerHalf) return false;
    const int idx = active[side][slot];
    if (idx < 0 || idx >= static_cast<int>(team[side].size())) return false;
    if (!team[side][idx].fainted) return false;
    if (!IsValidSwitchChoiceSlot(side, slot, teamIndex)) return false;
    Choice c;
    c.kind = ChoiceKind::Switch;
    c.index = teamIndex;
    chosen[side][slot] = c;
    pendingGimmick[side][slot] = GimmickChoice{};
    replacementDone[side][slot] = true;
    return true;
}

bool Battle::ChooseShift(int side, int slot) {
    if (pivotPending || NeedsReplacement(0) || NeedsReplacement(1)) return false;
    if (!IsValidShift(side, slot)) return false;
    Choice c;
    c.kind = ChoiceKind::Shift;
    chosen[side][slot] = c;
    pendingGimmick[side][slot] = GimmickChoice{};
    return true;
}

bool Battle::HasChosen(int side) const {
    return side >= 0 && side <= 1 && chosen[side][0].kind != ChoiceKind::None;
}

bool Battle::HasChosen(int side, int slot) const {
    if (side < 0 || side > 1 || slot < 0 || slot >= activePerHalf) return false;
    return chosen[side][slot].kind != ChoiceKind::None;
}

bool Battle::SideReady(int side) const {
    if (side < 0 || side > 1) return false;
    if (pivotPending) {
        if (side != pivotSide) return true;
        const Choice& c = chosen[side][pivotSlot];
        return c.kind == ChoiceKind::Switch && IsValidSwitchChoiceSlot(side, pivotSlot, c.index, true);
    }
    if (NeedsReplacement(0) || NeedsReplacement(1)) {
        if (!NeedsReplacement(side)) return true;
        const std::vector<int> bench = BenchIndices(side);
        int faintedSlots = 0;
        for (int sl = 0; sl < activePerHalf; ++sl) {
            const int idx = active[side][sl];
            if (idx >= 0 && idx < static_cast<int>(team[side].size()) && team[side][idx].fainted) ++faintedSlots;
        }
        int required = std::min(faintedSlots, static_cast<int>(bench.size()));
        int valid = 0;
        std::vector<int> used;
        for (int sl = 0; sl < activePerHalf; ++sl) {
            const Choice& c = chosen[side][sl];
            if (c.kind != ChoiceKind::Switch) continue;
            const int idx = active[side][sl];
            if (idx < 0 || !team[side][idx].fainted) continue;
            if (std::find(bench.begin(), bench.end(), c.index) == bench.end()) continue;
            if (std::find(used.begin(), used.end(), c.index) != used.end()) continue;
            used.push_back(c.index);
            ++valid;
        }
        return valid >= required;
    }
    for (int sl = 0; sl < activePerHalf; ++sl) {
        const int idx = active[side][sl];
        if (idx < 0 || idx >= static_cast<int>(team[side].size())) continue;
        if (team[side][idx].fainted) continue;
        const Choice& c = chosen[side][sl];
        if (c.kind == ChoiceKind::None) return false;
        if (!IsValidChoiceSlot(side, sl, c)) return false;
    }
    return true;
}

bool Battle::AllChosen() const {
    if (winner >= 0) return false;
    return SideReady(0) && SideReady(1);
}

bool Battle::BothChosen() const {
    return AllChosen();
}

const Event* Battle::FindEvent(EventType type) const {
    for (const Event& e : events) {
        if (e.type == type) return &e;
    }
    return nullptr;
}

const Event* Battle::FindEvent(EventType type, int side, int slot) const {
    for (const Event& e : events) {
        if (e.type == type && e.side == side && e.slot == slot) return &e;
    }
    return nullptr;
}

void Battle::Start() {
    for (int s = 0; s < 2; ++s) {
        for (BattlePokemon& p : team[s]) InitBattlePokemon(data, p);
        active[s].fill(-1);
        int filled = 0;
        for (int i = 0; i < static_cast<int>(team[s].size()) && filled < activePerHalf; ++i) {
            if (!team[s][i].fainted) {
                active[s][filled] = i;
                ++filled;
            }
        }
        if (format == cc::Format::Singles && active[s][0] < 0 && !team[s].empty()) active[s][0] = 0;
        // Orden de side.pokemon de Showdown: activos en las primeras ranuras (en orden de ranura) y banca detras.
        partyOrder[s].clear();
        for (int sl = 0; sl < activePerHalf; ++sl) {
            if (active[s][sl] >= 0) partyOrder[s].push_back(active[s][sl]);
        }
        for (int i = 0; i < static_cast<int>(team[s].size()); ++i) {
            if (SlotOfTeamIndex(s, i) < 0) partyOrder[s].push_back(i);
        }
        // Showdown: los activos iniciales entran con activeTurns = 1 (no 0 como un cambio durante el turno).
        for (int sl = 0; sl < activePerHalf; ++sl) {
            const int aidx = active[s][sl];
            if (aidx >= 0 && aidx < static_cast<int>(team[s].size()) && !team[s][aidx].fainted) {
                team[s][aidx].activeTurns = 1;
            }
        }
        for (int sl = 0; sl < kMaxActive; ++sl) {
            chosen[s][sl] = Choice{};
            replacementDone[s][sl] = false;
            pendingGimmick[s][sl] = GimmickChoice{};
            pendingMove[s][sl] = false;
            turnMoveResult[s][sl] = 0;
        }
        megaUsed[s] = false;
        dynamaxUsed[s] = false;
        teraUsed[s] = false;
        zMoveUsed[s] = false;
    }
    turnCount = 0;
    winner = -1;
    events.clear();
    weather = Weather::None;
    weatherTurns = 0;
    extremeWeatherSource = -1;
    terrain = Terrain::None;
    terrainTurns = 0;
    sides[0] = SideConds{};
    sides[1] = SideConds{};
    actionSelfSwitch = false;
    actionSelfSwitchSide = -1;
    actionSelfSwitchSlot = 0;
    pivotPending = false;
    pivotSide = -1;
    pivotSlot = 0;
    pivotRemaining.clear();
    queue.clear();
    pivotQueue.clear();
    evActor = SlotRef{-1, -1};
    evTarget = SlotRef{-1, -1};
    evHasContext = false;
    effectOrderCounter = 0;

    std::vector<SlotRef> order;
    if (format == cc::Format::Singles) {
        int sidesOrd[2] = {0, 1};
        const BattlePokemon* p0 = MonPtr(SlotRef{0, 0});
        const BattlePokemon* p1 = MonPtr(SlotRef{1, 0});
        if (p0 && p1 && EffectiveSpeed(data, *p1, EffectiveWeather()) > EffectiveSpeed(data, *p0, EffectiveWeather())) {
            std::swap(sidesOrd[0], sidesOrd[1]);
        }
        order.push_back(SlotRef{sidesOrd[0], 0});
        order.push_back(SlotRef{sidesOrd[1], 0});
    } else {
        order = ActiveSlots(false);
        order = SpeedOrder(order, true);
    }
    for (const SlotRef& s : order) {
        RunPrimalIfAny(s); // M1k: Primal Reversion automatica tambien para los activos iniciales
        ApplyEntryAbility(s);
    }
    for (const SlotRef& s : order) ApplyEntrySeed(s);
    ApplySwitchInItems();
    RunUpdate();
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

// Clima efectivo del campo: Air Lock / Cloud Nine (M1g3) suprimen los efectos del clima mientras un activo vivo
// con la habilidad este en el campo. El clima sigue existiendo y su duracion bajando (weather/weatherTurns).
Weather Battle::EffectiveWeather() const {
    for (int s = 0; s < 2; ++s) {
        for (int sl = 0; sl < activePerHalf; ++sl) {
            const int idx = active[s][sl];
            if (idx < 0 || idx >= static_cast<int>(team[s].size())) continue;
            const BattlePokemon& p = team[s][idx];
            if (!p.fainted && (EffAbility(p) == "airlock" || EffAbility(p) == "cloudnine")) return Weather::None;
        }
    }
    return weather;
}

// Unnerve (M1g3): algun activo vivo rival impide comer bayas al bando `side` (todas las ranuras).
bool Battle::OpponentUnnerve(int side) const {
    if (side < 0 || side > 1) return false;
    const int foe = 1 - side;
    for (int sl = 0; sl < activePerHalf; ++sl) {
        const int idx = active[foe][sl];
        if (idx < 0 || idx >= static_cast<int>(team[foe].size())) continue;
        const BattlePokemon& q = team[foe][idx];
        if (!q.fainted && q.hp > 0 && EffAbility(q) == "unnerve") return true;
    }
    return false;
}

// onAnyFaint (Soul-Heart, prioridad 1): cada Pokemon activo vivo con la habilidad sube SpA +1 cuando cualquier
// Pokemon se debilita (incluido si el debilitado es su rival o un aliado).
void Battle::OnAnyFaint(int faintedSide) {
    (void)faintedSide;
    for (const SlotRef& s : ActiveSlots(false)) {
        BattlePokemon* qp = MutableMonPtr(s);
        if (!qp || qp->fainted || qp->hp <= 0) continue;
        if (EffAbility(*qp) == "soulheart") {
            std::map<std::string, int> b;
            b["spa"] = 1;
            ApplyBoosts(s, b, "", s);
        }
    }
}

// onSourceAfterFaint (Moxie, Chilling Neigh, Grim Neigh, Beast Boost): boost al que debilito con un movimiento.
// Showdown comprueba la victoria antes de AfterFaint: si el debilitamiento decide el combate no se aplica.
void Battle::OnSourceAfterFaint(int sourceSide) {
    OnSourceAfterFaint(SlotRef{sourceSide, 0});
}

void Battle::OnSourceAfterFaint(SlotRef source) {
    if (winner >= 0 || !source.Valid() || source.side < 0 || source.side > 1) return;
    BattlePokemon* pp = MutableMonPtr(source);
    if (!pp || pp->fainted || pp->hp <= 0) return;
    BattlePokemon& p = *pp;
    std::map<std::string, int> b;
    if (EffAbility(p) == "moxie" || EffAbility(p) == "chillingneigh") {
        b["atk"] = 1;
    } else if (EffAbility(p) == "grimneigh") {
        b["spa"] = 1;
    } else if (EffAbility(p) == "beastboost") {
        // getBestStat(true, true): stats crudas, empate atk > def > spa > spd > spe (comparacion estricta).
        static const int stats[5] = {StatAtk, StatDef, StatSpa, StatSpd, StatSpe};
        int best = StatAtk;
        int bestVal = p.stats[StatAtk];
        for (int i = 1; i < 5; ++i) {
            if (p.stats[stats[i]] > bestVal) { bestVal = p.stats[stats[i]]; best = stats[i]; }
        }
        b[StatName(best)] = 1;
    } else {
        return;
    }
    ApplyBoosts(source, b, "", source);
}

// Opportunist (onAnyAfterMove / onResidual orden 29): aplica los boosts positivos acumulados del rival.
void Battle::ApplyOpportunist(int side) {
    ApplyOpportunist(SlotRef{side, 0});
}

void Battle::ApplyOpportunist(SlotRef s) {
    BattlePokemon* pp = MutableMonPtr(s);
    if (!pp) return;
    BattlePokemon& p = *pp;
    if (p.fainted || p.hp <= 0 || EffAbility(p) != "opportunist" || !p.opportunistReady) return;
    std::map<std::string, int> b;
    for (int i = StatAtk; i < BoostCount; ++i) {
        if (p.opportunistBoosts[i] != 0) b[StatName(i)] = p.opportunistBoosts[i];
    }
    p.opportunistReady = false;
    for (int i = 0; i < BoostCount; ++i) p.opportunistBoosts[i] = 0;
    if (!b.empty()) ApplyBoosts(s, b, "opportunist", s);
}

// setAbility / skillSwap de Showdown: al terminar una habilidad se limpia el estado volatil ligado a ella
// (flashfire, unburden, slow start, truant, opportunist, gorilla tactics). Los flags de una vez por batalla no.
void Battle::ResetAbilityState(int side) {
    ResetAbilityState(SlotRef{side, 0});
}

void Battle::ResetAbilityState(SlotRef s) {
    BattlePokemon* pp = MutableMonPtr(s);
    if (!pp) return;
    BattlePokemon& p = *pp;
    p.flashFire = false;
    p.truantSkip = false;
    p.unburdenActive = false;
    p.slowStartTurns = 0;
    p.opportunistReady = false;
    for (int i = 0; i < BoostCount; ++i) p.opportunistBoosts[i] = 0;
    const bool choiceItem = ItemActive(p) && (p.itemId == "choiceband" || p.itemId == "choicespecs" || p.itemId == "choicescarf");
    if (!choiceItem) p.choiceLockSlot = -1;
}

void Battle::SwitchIn(int side, int teamIndex, bool runEntryAbility, bool runHazards, bool runUpdate,
                      const std::string& fromMove, const std::string& copyKind) {
    SwitchInSlot(side, 0, teamIndex, runEntryAbility, runHazards, runUpdate, fromMove, copyKind);
}

void Battle::SwitchInSlot(int side, int slot, int teamIndex, bool runEntryAbility, bool runHazards, bool runUpdate,
                          const std::string& fromMove, const std::string& copyKind) {
    if (side < 0 || side > 1 || slot < 0 || slot >= activePerHalf || team[side].empty()) return;
    const int prev = active[side][slot];
    if (prev < 0 || prev >= static_cast<int>(team[side].size())) return;
    BattlePokemon& out = team[side][prev];
    // M1l-f: al salir (o ser reemplazado tras debilitarse) el Pokemon pierde su volatil "trapper": libera el
    // volatil "trapped" ligado del rival (clearVolatile de Showdown, silencioso).
    if (teamIndex != prev) ReleaseBoundTrapsFrom(side, prev);
    // M1l-e: Baton Pass ("copyvolatile") copia TODO lo que copyVolatileFrom de Showdown copia (sin noCopy): boosts,
    // confusion (con su tiempo), focusenergy, sustituto (subHp), Leech Seed, Curse (Fantasma), Perish Song (turnos
    // restantes), Taunt (turnos, p.ej. Z-Baton Pass), stall (turnos+contador), partiallytrapped (duracion, mov, divisor
    // y fuente), micleberry (objetos M1h), gem, y los pseudo-volatiles focuspunch/chillyreception. NO copia lo que en
    // Showdown tiene noCopy: Encore, Disable, Torment, Imprison, Yawn, Destiny Bond, choicelock, dynamax, followme,
    // gmaxchistrike. Shed Tail ("shedtail") copia SOLO el sustituto con su PS restante. Se captura antes de limpiar.
    bool copyBoosts[BoostCount] = {false, false, false, false, false, false, false, false};
    int copyBoostVal[BoostCount] = {0, 0, 0, 0, 0, 0, 0, 0};
    bool copyConfused = false;
    int copyConfusionTime = 0;
    bool copyFocusEnergy = false;
    int copySubHp = -1;
    bool copyLeechSeed = false;
    bool copyCursed = false;
    int copyPerishTurns = 0;
    int copyTauntTurns = 0;
    int copyStallTurns = 0;
    int copyStallCounter = 0;
    int copyPartialTrapTurns = 0;
    std::string copyPartialTrapMove;
    int copyPartialTrapDivisor = 8;
    int copyPartialTrapSourceSide = -1;
    int copyPartialTrapSourceTeam = -1;
    bool copyMicleBerry = false;
    int copyMicleBerryTurns = 0;
    bool copyGemActive = false;
    bool copyFocusPunch = false;
    bool copyFocusPunchLost = false;
    bool copyChillyPrepare = false;
    if (!out.fainted && (copyKind == "copyvolatile" || copyKind == "shedtail")) {
        copySubHp = out.subHp;
        if (copyKind == "copyvolatile") {
            for (int i = 0; i < BoostCount; ++i) {
                copyBoosts[i] = true;
                copyBoostVal[i] = out.boosts[i];
            }
            copyConfused = out.confused;
            copyConfusionTime = out.confusionTime;
            copyFocusEnergy = out.focusEnergy;
            copyLeechSeed = out.leechSeed;
            copyCursed = out.cursed;
            copyPerishTurns = out.perishTurns;
            copyTauntTurns = out.tauntTurns;
            copyStallTurns = out.stallTurns;
            copyStallCounter = out.stallCounter;
            copyPartialTrapTurns = out.partialTrapTurns;
            copyPartialTrapMove = out.partialTrapMove;
            copyPartialTrapDivisor = out.partialTrapDivisor;
            copyPartialTrapSourceSide = out.partialTrapSourceSide;
            copyPartialTrapSourceTeam = out.partialTrapSourceTeam;
            copyMicleBerry = out.micleBerry;
            copyMicleBerryTurns = out.micleBerryTurns;
            copyGemActive = out.gemActive;
            copyFocusPunch = out.focusPunch;
            copyFocusPunchLost = out.focusPunchLost;
            copyChillyPrepare = out.chillyPrepare;
        }
    }
    // M1k revision: los climas extremos duran mientras su fuente siga activa; al salir, si el otro activo tiene la
    // misma habilidad el clima se transfiere a ese bando (mirror); si no, termina (-weather|none).
    if (extremeWeatherSource == side && teamIndex != prev &&
        (weather == Weather::DesolateLand || weather == Weather::PrimordialSea || weather == Weather::DeltaStream)) {
        const int other = 1 - side;
        const char* want = weather == Weather::DesolateLand ? "desolateland"
                         : (weather == Weather::PrimordialSea ? "primordialsea" : "deltastream");
        bool transfer = false;
        for (int sl = 0; sl < activePerHalf && !transfer; ++sl) {
            const int oidx = active[other][sl];
            if (oidx < 0 || oidx >= static_cast<int>(team[other].size())) continue;
            const BattlePokemon& om = team[other][oidx];
            if (!om.fainted && EffAbility(om) == want) transfer = true;
        }
        if (transfer) {
            extremeWeatherSource = other;
        } else {
            weather = Weather::None;
            weatherTurns = 0;
            extremeWeatherSource = -1;
            Event we;
            we.type = EventType::Weather;
            we.text = "none";
            we.value = 0;
            Emit(we);
        }
    }
    if (!out.fainted) {
        // M1k: si sale un Pokemon Dynamaxed, el volatil dynamax termina antes de salir (restaura PS/maxPS y emite -end).
        if (out.dynamaxed) EndDynamax(SlotRef{side, slot});
        // Regenerator: cura floor(maxPS/3) al salir (antes de limpiar estado/volatiles; si esta a PS lleno no cura).
        if (EffAbility(out) == "regenerator" && out.hp > 0 && out.hp < out.stats[StatHp]) {
            const int amount = BaseMaxHp(out) / 3;
            if (amount > 0) {
                const int before = out.hp;
                out.hp += amount;
                if (out.hp > out.stats[StatHp]) out.hp = out.stats[StatHp];
                Event h;
                h.type = EventType::Heal;
                h.side = side;
                h.slot = slot;
                h.value = out.hp - before;
                h.text = "regenerator";
                Emit(h);
            }
        }
        // Natural Cure: cura el estado al salir.
        if (EffAbility(out) == "naturalcure" && out.status != Status::None) {
            const Status old = out.status;
            out.status = Status::None;
            out.statusCounter = 0;
            Event sc;
            sc.type = EventType::StatusCured;
            sc.side = side;
            sc.slot = slot;
            sc.status = old;
            Emit(sc);
        }
        // Al salir se pierden las etapas (incluidas precision/evasion), el toxico se reinicia y se limpian los volatiles.
        for (int i = 0; i < BoostCount; ++i) out.boosts[i] = 0;
        if (out.status == Status::BadlyPoisoned) out.statusCounter = 1;
        out.confused = false;
        out.confusionTime = 0;
        out.flinch = false;
        out.focusEnergy = false;
        out.gemActive = false;
        out.micleBerry = false;
        out.micleBerryTurns = 0;
        out.mirrorHerbReady = false;
        for (int i = 0; i < BoostCount; ++i) out.mirrorHerbBoosts[i] = 0;
        out.metronomeLastMove.clear();
        out.metronomeCount = 0;
        ClearSwitchVolatiles(out); // M1l-a + M1g3: sustituto, escudos, stall, lastMove y volatiles L2
    } else if (out.dynamaxed) {
        // Reemplazo de un Dynamaxed debilitado: limpieza silenciosa (hp ya 0).
        out.dynamaxed = false;
        out.dynamaxTurns = 0;
        out.stats[StatHp] = out.baseMaxHp;
        ClearSwitchVolatiles(out);
    } else {
        ClearSwitchVolatiles(out);
    }
    // Volatiles que se pierden al salir (tambien los de un debilitado); ClearSwitchVolatiles ya limpia M1l-d.
    out.newlySwitched = false;
    out.hurtThisTurn = false;
    out.hitByFoeThisTurn = false;
    out.lastTurnMoveFailed = false;
    out.lastTurnMoveSucceeded = false;
    out.choiceLockSlot = -1;
    active[side][slot] = teamIndex;
    // side.pokemon de Showdown: el activo de la ranura se intercambia con su posicion en partyOrder.
    if (slot < static_cast<int>(partyOrder[side].size())) {
        for (int i = 0; i < static_cast<int>(partyOrder[side].size()); ++i) {
            if (partyOrder[side][i] == teamIndex) {
                if (i != slot) std::swap(partyOrder[side][slot], partyOrder[side][i]);
                break;
            }
        }
    }
    BattlePokemon& in = team[side][active[side][slot]];
    for (int i = 0; i < BoostCount; ++i) in.boosts[i] = 0;
    in.confused = false;
    in.confusionTime = 0;
    in.flinch = false;
    in.focusEnergy = false;
    in.gemActive = false;
    in.micleBerry = false;
    in.micleBerryTurns = 0;
    in.mirrorHerbReady = false;
    for (int i = 0; i < BoostCount; ++i) in.mirrorHerbBoosts[i] = 0;
    in.metronomeLastMove.clear();
    in.metronomeCount = 0;
    in.choiceLockSlot = -1; // el bloqueo de Choice es volatil y se pierde al cambiar
    ClearSwitchVolatiles(in); // el que entra no hereda sustituto/escudos/stall/lastMove/M1l-b/M1l-d ni volatiles L2
    in.tailwind = sides[side].tailwindTurns > 0; // Tailwind es del lado y sigue activo
    // Slow Start (onStart): el contador se fija en 5 al entrar (tambien en reemplazos).
    in.slowStartTurns = (EffAbility(in) == "slowstart") ? 5 : 0;
    // M1l-e: copyVolatileFrom de Showdown (antes de trampas/habilidad de entrada; el entrante ya esta limpio).
    if (copyKind == "copyvolatile") {
        for (int i = 0; i < BoostCount; ++i) {
            if (copyBoosts[i]) in.boosts[i] = copyBoostVal[i];
        }
        in.confused = copyConfused;
        in.confusionTime = copyConfused ? copyConfusionTime : 0;
        in.focusEnergy = copyFocusEnergy;
        if (copySubHp > 0) in.subHp = copySubHp;
        in.leechSeed = copyLeechSeed;
        in.cursed = copyCursed;
        in.perishTurns = copyPerishTurns;
        in.tauntTurns = copyTauntTurns;
        if (copyStallTurns > 0) {
            in.stallTurns = copyStallTurns;
            in.stallCounter = copyStallCounter;
        }
        if (copyPartialTrapTurns > 0) {
            in.partialTrapTurns = copyPartialTrapTurns;
            in.partialTrapMove = copyPartialTrapMove;
            in.partialTrapDivisor = copyPartialTrapDivisor;
            in.partialTrapSourceSide = copyPartialTrapSourceSide;
            in.partialTrapSourceTeam = copyPartialTrapSourceTeam;
        }
        in.micleBerry = copyMicleBerry;
        in.micleBerryTurns = copyMicleBerry ? copyMicleBerryTurns : 0;
        in.gemActive = copyGemActive;
        in.focusPunch = copyFocusPunch;
        in.focusPunchLost = copyFocusPunchLost;
        in.chillyPrepare = copyChillyPrepare;
    } else if (copyKind == "shedtail") {
        if (copySubHp > 0) in.subHp = copySubHp;
    }
    // clearVolatile de Showdown: el que entra cuenta como recien cambiado y limpia el estado de turno.
    // timesAttacked NO se reinicia al cambiar (Showdown 0.11.11 no lo hace). Tera/Mega/formas persisten.
    in.newlySwitched = true;
    in.hurtThisTurn = false;
    in.hitByFoeThisTurn = false;
    in.lastTurnMoveFailed = false;
    in.lastTurnMoveSucceeded = false;
    Event e;
    e.type = EventType::Switched;
    e.side = side;
    e.slot = slot;
    e.value = teamIndex;
    e.text = in.speciesId;
    e.moveId = fromMove; // M1l-e: "" = cambio voluntario/reemplazo; "drag" = phazing; id del movimiento = pivote ([from])
    Emit(e);
    // slotConditions onSwitchIn (M1l-c Healing Wish/Lunar Dance + M1k healreplacement) en orden de insercion, antes
    // de las trampas de entrada, Primal Reversion, habilidad y semilla.
    if (runHazards && runEntryAbility && winner < 0) ApplyEntrySlotCondition(SlotRef{side, slot});
    // Trampas de entrada del lado (con los tipos base; antes que Primal Reversion y la habilidad de entrada).
    if (runHazards) ApplyEntryHazards(SlotRef{side, slot});
    // M1k: Primal Reversion automatica al entrar (Red/Blue Orb), despues de trampas y antes de la habilidad de entrada.
    if (runEntryAbility) RunPrimalIfAny(SlotRef{side, slot});
    if (runEntryAbility) {
        ApplyEntryAbility(SlotRef{side, slot});
        // Semilla (onStart prioridad -1): tras trampas y habilidad de este switcher.
        ApplyEntrySeed(SlotRef{side, slot});
    }
    // onAnySwitchIn (White Herb/Mirror Herb) y Update de Showdown tras el lote de cambios.
    if (runUpdate && winner < 0) {
        ApplySwitchInItems();
        RunUpdate();
    }
}

void Battle::ApplyEntryAbility(int side) { ApplyEntryAbility(SlotRef{side, 0}); }

void Battle::ApplyEntrySlotCondition(int side) { ApplyEntrySlotCondition(SlotRef{side, 0}); }

void Battle::ApplyEntrySlotCondition(SlotRef s) {
    if (winner >= 0) return;
    BattlePokemon* pp = MutableMonPtr(s);
    if (!pp) return;
    BattlePokemon& p = *pp;
    if (p.fainted || p.hp <= 0) return;
    const int side = s.side;
    const int slot = s.slot;
    const std::vector<std::string> order = slotConditionOrder[side][slot];
    bool sawHealReplacement = false;
    auto removeOrder = [&](const char* id) {
        auto& ord = slotConditionOrder[side][slot];
        ord.erase(std::remove(ord.begin(), ord.end(), std::string(id)), ord.end());
    };
    for (const std::string& id : order) {
        if (winner >= 0) break;
        if (id == "healreplacement") {
            sawHealReplacement = true;
            if (sides[side].healreplacement) ApplyHealReplacement(s);
            continue;
        }
        if (id == "healingwish" && healingWishSlot[side][slot]) {
            if (p.hp < p.stats[StatHp] || p.status != Status::None) {
                const int before = p.hp;
                p.hp = p.stats[StatHp];
                Event h;
                h.type = EventType::Heal;
                h.side = side;
                h.slot = slot;
                h.moveId = "healingwish";
                h.text = "healingwish";
                h.value = p.hp - before;
                Emit(h);
                if (p.status != Status::None) {
                    const Status old = p.status;
                    p.status = Status::None;
                    p.statusCounter = 0;
                    Event sc;
                    sc.type = EventType::StatusCured;
                    sc.side = side;
                    sc.slot = slot;
                    sc.status = old;
                    sc.moveId = "healingwish";
                    sc.text = "healingwish";
                    Emit(sc);
                }
                healingWishSlot[side][slot] = false;
                removeOrder("healingwish");
                Event sl;
                sl.type = EventType::SlotCondition;
                sl.side = side;
                sl.slot = slot;
                sl.moveId = "healingwish";
                sl.text = "healingwish";
                sl.value = 0;
                Emit(sl);
            }
        } else if (id == "lunardance" && lunarDanceSlot[side][slot]) {
            bool needsPp = false;
            for (int i = 0; i < 4; ++i) {
                if (!p.moveIds[i].empty() && p.pp[i] < data.Move(p.moveIds[i]).pp) needsPp = true;
            }
            if (p.hp < p.stats[StatHp] || p.status != Status::None || needsPp) {
                const int before = p.hp;
                p.hp = p.stats[StatHp];
                Event h;
                h.type = EventType::Heal;
                h.side = side;
                h.slot = slot;
                h.moveId = "lunardance";
                h.text = "lunardance";
                h.value = p.hp - before;
                Emit(h);
                if (p.status != Status::None) {
                    const Status old = p.status;
                    p.status = Status::None;
                    p.statusCounter = 0;
                    Event sc;
                    sc.type = EventType::StatusCured;
                    sc.side = side;
                    sc.slot = slot;
                    sc.status = old;
                    sc.moveId = "lunardance";
                    sc.text = "lunardance";
                    Emit(sc);
                }
                // Showdown restaura moveSlot.pp = moveSlot.maxpp; el motor usa PP base como maximo (sin PP Ups).
                for (int i = 0; i < 4; ++i) {
                    if (!p.moveIds[i].empty()) p.pp[i] = data.Move(p.moveIds[i]).pp;
                }
                lunarDanceSlot[side][slot] = false;
                removeOrder("lunardance");
                Event sl;
                sl.type = EventType::SlotCondition;
                sl.side = side;
                sl.slot = slot;
                sl.moveId = "lunardance";
                sl.text = "lunardance";
                sl.value = 0;
                Emit(sl);
            }
        }
    }
    // Compatibilidad: si healreplacement esta activo pero no estaba en el orden de esta ranura (p. ej. instantanea
    // antigua o condicion de lado activada por otro companero), se aplica al entrar en la ranura.
    if (winner < 0 && !sawHealReplacement && sides[side].healreplacement) ApplyHealReplacement(s);
}

void Battle::ApplyEntryAbility(SlotRef s) {
    if (winner >= 0) return;
    BattlePokemon* pp = MutableMonPtr(s);
    if (!pp) return;
    BattlePokemon& p = *pp;
    if (p.fainted) return;
    const int side = s.side;
    Weather w = Weather::None;
    if (EffAbility(p) == "drizzle") w = Weather::Rain;
    else if (EffAbility(p) == "drought") w = Weather::Sun;
    else if (EffAbility(p) == "sandstream") w = Weather::Sand;
    else if (EffAbility(p) == "snowwarning") w = Weather::Snow;
    else if (EffAbility(p) == "desolateland") w = Weather::DesolateLand;
    else if (EffAbility(p) == "primordialsea") w = Weather::PrimordialSea;
    else if (EffAbility(p) == "deltastream") w = Weather::DeltaStream;
    if (w != Weather::None) {
        int turns = 5;
        const bool extreme = (w == Weather::DesolateLand || w == Weather::PrimordialSea || w == Weather::DeltaStream);
        if (extreme) {
            turns = 0;
        } else if (ItemActive(p) && ((w == Weather::Sun && p.itemId == "heatrock") || (w == Weather::Rain && p.itemId == "damprock") ||
                   (w == Weather::Sand && p.itemId == "smoothrock") ||
                   ((w == Weather::Snow || w == Weather::Hail) && p.itemId == "icyrock"))) {
            turns = 8;
        }
        SetWeather(w, turns, side, "");
    }
    Terrain t = Terrain::None;
    if (EffAbility(p) == "electricsurge") t = Terrain::Electric;
    else if (EffAbility(p) == "grassysurge") t = Terrain::Grassy;
    else if (EffAbility(p) == "psychicsurge") t = Terrain::Psychic;
    else if (EffAbility(p) == "mistysurge") t = Terrain::Misty;
    if (t != Terrain::None) {
        // durationCallback de Showdown: Terrain Extender del setter alarga a 8 tambien si lo pone la habilidad (Klutz lo anula).
        const int turns = (ItemActive(p) && p.itemId == "terrainextender") ? 8 : 5;
        SetTerrain(t, turns, side, "");
    }
    // Habilidades L2 de entrada/de clima (M1g3): Orichalcum Pulse activa sol (5/8 con Roca Calor) si no habia sol.
    if (EffAbility(p) == "orichalcumpulse" && weather != Weather::Sun) {
        const int turns = (ItemActive(p) && p.itemId == "heatrock") ? 8 : 5;
        SetWeather(Weather::Sun, turns, side, "");
    }
    // Supreme Overlord captura los aliados debilitados al entrar (0..5) y no cambia mientras esta activo.
    if (EffAbility(p) == "supremeoverlord") {
        int fallen = 0;
        for (const BattlePokemon& q : team[side]) {
            if (q.fainted) ++fallen;
        }
        p.supremeOverlordFallen = fallen > 5 ? 5 : fallen;
    }
    if (EffAbility(p) == "slowstart") p.slowStartTurns = 5;
    // Habilidades de entrada L1: una vez por batalla por Pokemon (flags persistentes entre cambios).
    if (EffAbility(p) == "intrepidsword" && !p.swordBoostUsed) {
        p.swordBoostUsed = true;
        std::map<std::string, int> b;
        b["atk"] = 1;
        ApplyBoosts(s, b, "", s);
    }
    if (EffAbility(p) == "dauntlessshield" && !p.shieldBoostUsed) {
        p.shieldBoostUsed = true;
        std::map<std::string, int> b;
        b["def"] = 1;
        ApplyBoosts(s, b, "", s);
    }
    if (EffAbility(p) == "supersweetsyrup" && !p.syrupUsed) {
        p.syrupUsed = true;
        for (const SlotRef& f : AdjacentFoes(s.side, s.slot)) {
            BattlePokemon* tp = MutableMonPtr(f);
            if (!tp || tp->fainted) continue;
            if (tp->subHp >= 0) {
                // Showdown (Supersweet Syrup.onStart): con sustituto el rival es inmune (-immune) y no baja evasion.
                Event e;
                e.type = EventType::Failed;
                e.side = f.side;
                e.slot = f.slot;
                e.otherSide = s.side;
                e.otherSlot = s.slot;
                e.moveId = "supersweetsyrup";
                e.text = "immune";
                Emit(e);
            } else {
                std::map<std::string, int> b;
                b["evasion"] = -1;
                ApplyBoosts(f, b, "", s);
            }
        }
    }
    // Download (M1g3): suma Def y SpD de todos los rivales activos con sus ETAPAS (sin mods de objeto/habilidad);
    // si la suma de Def es > 0 y >= SpD sube SpA +1, si no (y SpD > 0) Atk +1.
    if (EffAbility(p) == "download") {
        int totaldef = 0;
        int totalspd = 0;
        for (const SlotRef& f : ActiveSlots(false)) {
            if (f.side == s.side) continue;
            const BattlePokemon& target = MonAt(f);
            totaldef += BoostedStat(data, target, StatDef);
            totalspd += BoostedStat(data, target, StatSpd);
        }
        std::map<std::string, int> b;
        if (totaldef && totaldef >= totalspd) b["spa"] = 1;
        else if (totalspd) b["atk"] = 1;
        if (!b.empty()) ApplyBoosts(s, b, "", s);
    }
    if (EffAbility(p) == "hospitality") {
        for (const SlotRef& ally : AdjacentAllies(s.side, s.slot)) {
            BattlePokemon* tp = MutableMonPtr(ally);
            if (!tp || tp->fainted) continue;
            const int amount = BaseMaxHp(*tp) / 4;
            if (amount > 0) HealMon(ally, amount, "hospitality");
        }
    }
    if (EffAbility(p) == "costar") {
        for (const SlotRef& ally : ActiveSlots(false)) {
            if (ally.side != s.side || ally == s) continue;
            BattlePokemon& src = MonAt(ally);
            if (src.fainted) continue;
            BattlePokemon& dst = MonAt(s);
            for (int i = StatAtk; i < BoostCount; ++i) dst.boosts[i] = src.boosts[i];
            break;
        }
    }
    // Wind Rider (onStart): si Tailwind ya esta activo en su lado al entrar, Atk +1.
    if (EffAbility(p) == "windrider" && sides[side].tailwindTurns > 0) {
        std::map<std::string, int> b;
        b["atk"] = 1;
        ApplyBoosts(s, b, "", s);
    }
    ApplyIntimidate(s);
}

void Battle::ApplyIntimidate(int side) { ApplyIntimidate(SlotRef{side, 0}); }

void Battle::ApplyIntimidate(SlotRef userRef) {
    BattlePokemon* up = MutableMonPtr(userRef);
    if (!up) return;
    BattlePokemon& user = *up;
    if (user.fainted || EffAbility(user) != "intimidate") return;
    for (const SlotRef& t : AdjacentFoes(userRef.side, userRef.slot)) {
        BattlePokemon* tp = MutableMonPtr(t);
        if (!tp || tp->fainted) continue;
        BattlePokemon& target = *tp;
        const int foe = t.side;
        if (target.subHp >= 0) {
            // Showdown (Intimidate.onStart): el sustituto protege del Intimidate (-immune); no baja Atk ni
            // activa Adrenaline Orb; los demas rivales adyacentes si reciben el Intimidate.
            Event e;
            e.type = EventType::Failed;
            e.side = foe;
            e.slot = t.slot;
            e.otherSide = userRef.side;
            e.otherSlot = userRef.slot;
            e.moveId = "intimidate";
            e.text = "immune";
            Emit(e);
            continue;
        }
        // Las inmunidades a Intimidate (Own Tempo, Inner Focus, Oblivious, Scrappy), Guard Dog, Clear Body, Contrary,
        // Defiant/Competitive, Rattled y Adrenaline Orb se resuelven en el pipeline de ApplyBoosts (TryBoost/AfterBoost),
        // que replica el boost() de Showdown (incluido boost.atk borrado -> Adrenaline Orb se consume; Atk -6 -> no).
        std::map<std::string, int> drop;
        drop["atk"] = -1;
        ApplyBoosts(t, drop, "intimidate", userRef);
    }
}

// --- Clima y trampas de entrada (M1i) ---

int Battle::SideLayers(int side, const std::string& id) const {
    if (side < 0 || side > 1) return 0;
    const SideConds& sc = sides[side];
    if (id == "stealthrock") return sc.stealthrock;
    if (id == "spikes") return sc.spikes;
    if (id == "toxicspikes") return sc.toxicspikes;
    if (id == "stickyweb") return sc.stickyweb;
    if (id == "reflect") return sc.reflectTurns > 0 ? 1 : 0;
    if (id == "lightscreen") return sc.lightScreenTurns > 0 ? 1 : 0;
    if (id == "auroraveil") return sc.auroraVeilTurns > 0 ? 1 : 0;
    if (id == "gmaxsteelsurge") return sc.gmaxsteelsurge ? 1 : 0;
    if (id == "healreplacement") return sc.healreplacement ? 1 : 0;
    if (id == "tailwind") return sc.tailwindTurns > 0 ? 1 : 0;
    if (id == "gmaxwildfire") return sc.gmaxwildfire > 0 ? 1 : 0;
    if (id == "gmaxvinelash") return sc.gmaxvinelash > 0 ? 1 : 0;
    if (id == "gmaxcannonade") return sc.gmaxcannonade > 0 ? 1 : 0;
    if (id == "gmaxvolcalith") return sc.gmaxvolcalith > 0 ? 1 : 0;
    if (id == "matblock") return sc.matBlock ? 1 : 0; // M1l-e
    return 0;
}

int Battle::SideConditionTurnsLeft(int side, const std::string& id) const {
    if (side < 0 || side > 1) return 0;
    const SideConds& sc = sides[side];
    if (id == "reflect") return sc.reflectTurns;
    if (id == "lightscreen") return sc.lightScreenTurns;
    if (id == "auroraveil") return sc.auroraVeilTurns;
    if (id == "tailwind") return sc.tailwindTurns;
    if (id == "gmaxwildfire") return sc.gmaxwildfire;
    if (id == "gmaxvinelash") return sc.gmaxvinelash;
    if (id == "gmaxcannonade") return sc.gmaxcannonade;
    if (id == "gmaxvolcalith") return sc.gmaxvolcalith;
    if (id == "matblock") return sc.matBlock ? 1 : 0; // M1l-e
    return 0;
}

bool Battle::IsGrounded(const BattlePokemon& p) const {
    return IsGroundedMon(data, p);
}

bool Battle::SetTerrain(Terrain t, int duration, int sourceSide, const std::string& moveId) {
    if (t == Terrain::None || t == terrain) return false;
    terrain = t;
    terrainTurns = duration;
    Event e;
    e.type = EventType::Terrain;
    e.side = sourceSide;
    e.moveId = moveId;
    e.text = TerrainCode(t);
    e.value = duration;
    Emit(e);
    ApplyTerrainSeeds();
    return true;
}

bool Battle::ClearTerrain(const std::string& moveId) {
    if (terrain == Terrain::None) return false;
    terrain = Terrain::None;
    terrainTurns = 0;
    Event e;
    e.type = EventType::Terrain;
    e.moveId = moveId;
    e.text = "none";
    e.value = 0;
    Emit(e);
    return true;
}

void Battle::TryUseSeed(int side) { TryUseSeed(SlotRef{side, 0}); }

void Battle::TryUseSeed(SlotRef s) {
    BattlePokemon* pp = MutableMonPtr(s);
    if (!pp) return;
    BattlePokemon& p = *pp;
    if (p.fainted || p.hp <= 0 || !ItemActive(p)) return;
    const std::string& item = p.itemId;
    Terrain match = Terrain::None;
    const char* stat = "";
    if (item == "electricseed") { match = Terrain::Electric; stat = "def"; }
    else if (item == "grassyseed") { match = Terrain::Grassy; stat = "def"; }
    else if (item == "psychicseed") { match = Terrain::Psychic; stat = "spd"; }
    else if (item == "mistyseed") { match = Terrain::Misty; stat = "spd"; }
    else return;
    if (terrain != match) return;
    const std::string itemId = p.itemId;
    p.itemId.clear();
    std::map<std::string, int> boosts;
    boosts[stat] = 1;
    ApplyBoosts(s, boosts, itemId, s);
}

void Battle::ApplyTerrainSeeds() {
    if (terrain == Terrain::None) return;
    std::vector<SlotRef> order = SpeedOrder(ActiveSlots(false), format != cc::Format::Singles);
    for (const SlotRef& s : order) {
        if (winner >= 0) break;
        TryUseSeed(s);
    }
}

void Battle::ApplyEntrySeed(int side) { ApplyEntrySeed(SlotRef{side, 0}); }

void Battle::ApplyEntrySeed(SlotRef s) {
    if (winner >= 0) return;
    TryUseSeed(s);
}

bool Battle::SetWeather(Weather w, int duration, int sourceSide, const std::string& moveId) {
    if (w == Weather::None || w == weather) return false;
    const bool extreme = (w == Weather::DesolateLand || w == Weather::PrimordialSea || w == Weather::DeltaStream);
    const bool curExtreme = (weather == Weather::DesolateLand || weather == Weather::PrimordialSea ||
                             weather == Weather::DeltaStream);
    if (curExtreme && !extreme) return false;
    weather = w;
    weatherTurns = duration;
    extremeWeatherSource = extreme ? sourceSide : -1;
    Event e;
    e.type = EventType::Weather;
    e.side = sourceSide;
    e.moveId = moveId;
    e.text = WeatherCode(w);
    e.value = duration;
    Emit(e);
    return true;
}

int Battle::IndirectDamage(int side, int amount, const std::string& source, bool checkWinner) {
    return IndirectDamage(SlotRef{side, 0}, amount, source, checkWinner);
}

int Battle::IndirectDamage(SlotRef target, int amount, const std::string& source, bool checkWinner) {
    BattlePokemon* pp = MutableMonPtr(target);
    if (!pp) return 0;
    BattlePokemon& p = *pp;
    if (p.fainted || amount <= 0 || EffAbility(p) == "magicguard") return 0;
    // Banda Focus (onDamage): tira Random(10) siempre que reciba un paquete de dano; el efecto no es un movimiento
    // (clima, trampas, objeto, habilidad...) asi que no puede salvar. Klutz la anula.
    if (ItemActive(p) && p.itemId == "focusband") rng.Random(10);
    const int before = p.hp;
    p.hp -= amount;
    if (p.hp < 0) p.hp = 0;
    const int dealt = before - p.hp;
    Event e;
    e.type = EventType::Damage;
    e.side = target.side;
    e.slot = target.slot;
    e.value = dealt;
    e.text = source;
    Emit(e);
    p.hurtThisTurn = true;
    if (p.hp == 0) {
        NoteFaint(target.side);
        p.fainted = true;
        Event f;
        f.type = EventType::Faint;
        f.side = target.side;
        f.slot = target.slot;
        Emit(f);
        OnAnyFaint(target.side);
        if (checkWinner) CheckWinner();
    }
    return dealt;
}

int Battle::ResidualConditionDamage(int side, int amount, const std::string& source, const std::string& moveId,
                                    int otherSide) {
    return ResidualConditionDamage(SlotRef{side, 0}, amount, source, moveId, otherSide);
}

int Battle::ResidualConditionDamage(SlotRef target, int amount, const std::string& source, const std::string& moveId,
                                    int otherSide, int otherSlot) {
    BattlePokemon* tp = MutableMonPtr(target);
    if (!tp) return 0;
    BattlePokemon& p = *tp;
    if (p.fainted || amount <= 0 || EffAbility(p) == "magicguard") return 0;
    if (ItemActive(p) && p.itemId == "focusband") rng.Random(10);
    const int before = p.hp;
    p.hp -= amount;
    if (p.hp < 0) p.hp = 0;
    const int dealt = before - p.hp;
    Event e;
    e.type = EventType::Damage;
    e.side = target.side;
    e.slot = target.slot;
    e.otherSide = otherSide;
    e.otherSlot = otherSlot;
    e.moveId = moveId;
    e.value = dealt;
    e.text = source;
    Emit(e);
    p.hurtThisTurn = true;
    if (p.hp == 0) {
        NoteFaint(target.side);
        p.fainted = true;
        Event f;
        f.type = EventType::Faint;
        f.side = target.side;
        f.slot = target.slot;
        Emit(f);
        OnAnyFaint(target.side);
        CheckWinner();
    }
    return dealt;
}

int Battle::HealMon(int side, int amount, const std::string& source) {
    return HealMon(SlotRef{side, 0}, amount, source);
}

int Battle::HealMon(SlotRef target, int amount, const std::string& source) {
    BattlePokemon* pp = MutableMonPtr(target);
    if (!pp) return 0;
    BattlePokemon& p = *pp;
    if (p.fainted || amount <= 0 || p.hp >= p.stats[StatHp]) return 0;
    const int before = p.hp;
    p.hp += amount;
    if (p.hp > p.stats[StatHp]) p.hp = p.stats[StatHp];
    Event e;
    e.type = EventType::Heal;
    e.side = target.side;
    e.slot = target.slot;
    e.value = p.hp - before;
    e.text = source;
    Emit(e);
    return e.value;
}

void Battle::WeatherAbilityTick(int side) { WeatherAbilityTick(SlotRef{side, 0}); }

void Battle::WeatherAbilityTick(SlotRef s) {
    BattlePokemon* pp = MutableMonPtr(s);
    if (!pp) return;
    BattlePokemon& p = *pp;
    if (p.fainted || EffAbility(p).empty()) return;
    const int maxHp = BaseMaxHp(p);
    const std::string& ab = EffAbility(p);
    // Utility Umbrella (Klutz lo anula): el clima efectivo del portador ignora sol/lluvia/climas extremos
    // (Dry Skin, Rain Dish, Ice Body, Solar Power); Air Lock/Cloud Nine lo suprimen via EffectiveWeather().
    const Weather effWeather = EffectiveWeatherFor(EffectiveWeather(), p);
    if (ab == "dryskin") {
        if (effWeather == Weather::Rain || effWeather == Weather::PrimordialSea) {
            int amt = maxHp / 8;
            if (amt < 1) amt = 1;
            HealMon(s, amt, "dryskin");
        } else if (effWeather == Weather::Sun || effWeather == Weather::DesolateLand) {
            int dmg = maxHp / 8;
            if (dmg < 1) dmg = 1;
            IndirectDamage(s, dmg, "dryskin");
        }
    } else if (ab == "raindish") {
        if (effWeather == Weather::Rain || effWeather == Weather::PrimordialSea) {
            int amt = maxHp / 16;
            if (amt < 1) amt = 1;
            HealMon(s, amt, "raindish");
        }
    } else if (ab == "icebody") {
        if (effWeather == Weather::Snow || effWeather == Weather::Hail) {
            int amt = maxHp / 16;
            if (amt < 1) amt = 1;
            HealMon(s, amt, "icebody");
        }
    } else if (ab == "solarpower") {
        if (effWeather == Weather::Sun || effWeather == Weather::DesolateLand) {
            int dmg = maxHp / 8;
            if (dmg < 1) dmg = 1;
            IndirectDamage(s, dmg, "solarpower");
        }
    }
}

bool Battle::ApplySideCondition(int targetSide, const std::string& cond, int userSide, const std::string& moveId) {
    return ApplySideCondition(targetSide, cond, SlotRef{userSide, 0}, moveId);
}

bool Battle::ApplySideCondition(int targetSide, const std::string& cond, SlotRef user, const std::string& moveId) {
    if (targetSide < 0 || targetSide > 1) return false;
    const int userSide = user.Valid() ? user.side : -1;
    SideConds& sc = sides[targetSide];
    if (cond == "reflect" || cond == "lightscreen" || cond == "auroraveil") {
        int* turns = cond == "reflect" ? &sc.reflectTurns : (cond == "lightscreen" ? &sc.lightScreenTurns : &sc.auroraVeilTurns);
        if (*turns > 0) return false;
        const BattlePokemon* up = MonPtr(user);
        const bool lightClay = up && ItemActive(*up) && up->itemId == "lightclay";
        *turns = lightClay ? 8 : 5;
        Event e;
        e.type = EventType::SideCondition;
        e.side = targetSide;
        e.otherSide = userSide;
        e.otherSlot = user.Valid() ? user.slot : -1;
        e.moveId = moveId;
        e.text = cond;
        e.value = *turns;
        Emit(e);
        return true;
    }
    if (cond == "tailwind") {
        if (sc.tailwindTurns > 0) return false;
        sc.tailwindTurns = 4;
        SyncTailwindFlags(targetSide);
        Event e;
        e.type = EventType::SideCondition;
        e.side = targetSide;
        e.otherSide = userSide;
        e.otherSlot = user.Valid() ? user.slot : -1;
        e.moveId = moveId;
        e.text = "tailwind";
        e.value = 4;
        Emit(e);
        // Wind Rider (onSideConditionStart): Atk +1 al portador si empieza Tailwind en su lado.
        for (const SlotRef& ws : ActiveSlots(false)) {
            if (ws.side != targetSide) continue;
            BattlePokemon* wp = MutableMonPtr(ws);
            if (!wp || wp->fainted || EffAbility(*wp) != "windrider") continue;
            std::map<std::string, int> b;
            b["atk"] = 1;
            ApplyBoosts(ws, b, "", ws);
        }
        return true;
    }
    if (cond == "gmaxwildfire" || cond == "gmaxvinelash" || cond == "gmaxcannonade" || cond == "gmaxvolcalith") {
        int* turns = cond == "gmaxwildfire" ? &sc.gmaxwildfire
                    : cond == "gmaxvinelash" ? &sc.gmaxvinelash
                    : cond == "gmaxcannonade" ? &sc.gmaxcannonade : &sc.gmaxvolcalith;
        if (*turns > 0) return false;
        *turns = 4;
        Event e;
        e.type = EventType::SideCondition;
        e.side = targetSide;
        e.otherSide = userSide;
        e.otherSlot = user.Valid() ? user.slot : -1;
        e.moveId = moveId;
        e.text = cond;
        e.value = 4;
        Emit(e);
        return true;
    }
    int* slot = nullptr;
    int maxLayers = 1;
    if (cond == "stealthrock") { slot = &sc.stealthrock; maxLayers = 1; }
    else if (cond == "spikes") { slot = &sc.spikes; maxLayers = 3; }
    else if (cond == "toxicspikes") { slot = &sc.toxicspikes; maxLayers = 2; }
    else if (cond == "stickyweb") { slot = &sc.stickyweb; maxLayers = 1; }
    else if (cond == "gmaxsteelsurge") {
        if (sc.gmaxsteelsurge) return false;
        sc.gmaxsteelsurge = true;
        sc.order.push_back("gmaxsteelsurge");
        Event e;
        e.type = EventType::SideCondition;
        e.side = targetSide;
        e.otherSide = userSide;
        e.otherSlot = user.Valid() ? user.slot : -1;
        e.moveId = moveId;
        e.text = cond;
        e.value = 1;
        Emit(e);
        return true;
    }
    else return false;
    if (*slot >= maxLayers) return false;
    if (*slot == 0) sc.order.push_back(cond);
    (*slot)++;
    Event e;
    e.type = EventType::SideCondition;
    e.side = targetSide;
    e.otherSide = userSide;
    e.otherSlot = user.Valid() ? user.slot : -1;
    e.moveId = moveId;
    e.text = cond;
    e.value = *slot;
    Emit(e);
    return true;
}

bool Battle::RemoveSideCondition(int side, const std::string& cond, const std::string& moveId) {
    if (side < 0 || side > 1) return false;
    SideConds& sc = sides[side];
    if (cond == "gmaxsteelsurge") {
        if (!sc.gmaxsteelsurge) return false;
        sc.gmaxsteelsurge = false;
        sc.order.erase(std::remove(sc.order.begin(), sc.order.end(), cond), sc.order.end());
        Event e;
        e.type = EventType::SideCondition;
        e.side = side;
        e.moveId = moveId;
        e.text = cond;
        e.value = 0;
        Emit(e);
        return true;
    }
    int* slot = nullptr;
    if (cond == "stealthrock") slot = &sc.stealthrock;
    else if (cond == "spikes") slot = &sc.spikes;
    else if (cond == "toxicspikes") slot = &sc.toxicspikes;
    else if (cond == "stickyweb") slot = &sc.stickyweb;
    else if (cond == "reflect") slot = &sc.reflectTurns;
    else if (cond == "lightscreen") slot = &sc.lightScreenTurns;
    else if (cond == "auroraveil") slot = &sc.auroraVeilTurns;
    else if (cond == "tailwind") {
        if (sc.tailwindTurns <= 0) return false;
        sc.tailwindTurns = 0;
        SyncTailwindFlags(side);
        Event e;
        e.type = EventType::SideCondition;
        e.side = side;
        e.moveId = moveId;
        e.text = cond;
        e.value = 0;
        Emit(e);
        return true;
    }
    else if (cond == "gmaxwildfire") slot = &sc.gmaxwildfire;
    else if (cond == "gmaxvinelash") slot = &sc.gmaxvinelash;
    else if (cond == "gmaxcannonade") slot = &sc.gmaxcannonade;
    else if (cond == "gmaxvolcalith") slot = &sc.gmaxvolcalith;
    else return false;
    if (*slot == 0) return false;
    *slot = 0;
    sc.order.erase(std::remove(sc.order.begin(), sc.order.end(), cond), sc.order.end());
    Event e;
    e.type = EventType::SideCondition;
    e.side = side;
    e.moveId = moveId;
    e.text = cond;
    e.value = 0;
    Emit(e);
    return true;
}

bool Battle::RemoveAllHazards(int side, const std::string& moveId) {
    static const char* order[5] = {"spikes", "toxicspikes", "stealthrock", "stickyweb", "gmaxsteelsurge"};
    bool removed = false;
    for (const char* c : order) {
        if (RemoveSideCondition(side, c, moveId)) removed = true;
    }
    return removed;
}

bool Battle::RemoveScreens(int side, const std::string& moveId) {
    // Orden de removeTarget de Defog / onTryHit de Brick Break y compania: Reflect, Light Screen, Aurora Veil.
    bool removed = false;
    if (RemoveSideCondition(side, "reflect", moveId)) removed = true;
    if (RemoveSideCondition(side, "lightscreen", moveId)) removed = true;
    if (RemoveSideCondition(side, "auroraveil", moveId)) removed = true;
    return removed;
}

void Battle::ApplyEntryHazards(int side) { ApplyEntryHazards(SlotRef{side, 0}); }

void Battle::ApplyEntryHazards(SlotRef s) {
    BattlePokemon* pp = MutableMonPtr(s);
    if (!pp) return;
    BattlePokemon& p = *pp;
    if (p.fainted) return;
    const int side = s.side;
    const bool boots = (ItemActive(p) && p.itemId == "heavydutyboots");
    const bool grounded = IsGrounded(p);
    const std::vector<std::string> order = sides[side].order;
    for (const std::string& cond : order) {
        if (p.fainted) break;
        if (cond == "stealthrock" || cond == "gmaxsteelsurge") {
            if (boots) continue;
            const char* atkType = cond == "stealthrock" ? "rock" : "steel";
            int typeMod = 0;
            const std::vector<std::string> types = CurrentTypes(data, p);
            for (const std::string& dt : types) {
                const TypeData& td = data.Type(dt);
                auto it = td.damageTaken.find(atkType);
                const double m = (it != td.damageTaken.end()) ? it->second : 1.0;
                if (m > 1.0) typeMod += 1;
                else if (m < 1.0) typeMod -= 1;
            }
            if (typeMod > 6) typeMod = 6;
            if (typeMod < -6) typeMod = -6;
            const long long maxHp = p.stats[StatHp];
            const long long num = typeMod >= 0 ? (maxHp << typeMod) : maxHp;
            const long long den = typeMod >= 0 ? 8LL : (8LL << (-typeMod));
            int dmg = static_cast<int>(num / den);
            if (dmg < 1) dmg = 1;
            IndirectDamage(s, dmg, cond);
        } else if (cond == "spikes") {
            if (boots || !grounded) continue;
            static const int amounts[4] = {0, 3, 4, 6};
            const int layers = sides[side].spikes;
            int dmg = static_cast<int>((static_cast<long long>(amounts[layers]) * p.stats[StatHp]) / 24);
            if (dmg < 1) dmg = 1;
            IndirectDamage(s, dmg, "spikes");
        } else if (cond == "toxicspikes") {
            if (!grounded) continue;
            const int layers = sides[side].toxicspikes;
            if (HasCurrentType(data, p, "poison")) {
                RemoveSideCondition(side, "toxicspikes", "");
            } else if (HasCurrentType(data, p, "steel") || boots) {
            } else {
                ApplyStatus(s, layers >= 2 ? Status::BadlyPoisoned : Status::Poison, false, SlotRef{}, false, "toxicspikes", "hazard");
            }
        } else if (cond == "stickyweb") {
            if (boots || !grounded) continue;
            std::map<std::string, int> drop;
            drop["spe"] = -1;
            SlotRef webSource{1 - side, 0};
            if (active[1 - side][0] < 0) webSource = SlotRef{-1, -1};
            ApplyBoosts(s, drop, "stickyweb", webSource);
        }
    }
}

bool Battle::PowderImmune(const BattlePokemon& p) const {
    return HasCurrentType(data, p, "grass") || EffAbility(p) == "overcoat" ||
           (ItemActive(p) && p.itemId == "safetygoggles");
}

SlotRef Battle::FindAllyAbilityHolder(SlotRef s, const char* ability, bool includeSelf) const {
    if (s.side < 0 || s.side > 1) return SlotRef{-1, -1};
    for (int sl = 0; sl < activePerHalf; ++sl) {
        if (!includeSelf && sl == s.slot) continue;
        SlotRef t{s.side, sl};
        const BattlePokemon* p = MonPtr(t);
        if (!p || p->fainted || p->hp <= 0) continue;
        if (EffAbility(*p) == ability) return t;
    }
    return SlotRef{-1, -1};
}

bool Battle::HasLivingAllyAbility(SlotRef s, const char* ability, const char* alsoAbility) const {
    if (s.side < 0 || s.side > 1) return false;
    for (int sl = 0; sl < activePerHalf; ++sl) {
        SlotRef t{s.side, sl};
        const BattlePokemon* p = MonPtr(t);
        if (!p || p->fainted || p->hp <= 0) continue;
        if (EffAbility(*p) == ability || (alsoAbility && EffAbility(*p) == alsoAbility)) return true;
    }
    return false;
}

bool Battle::ApplyStatus(int targetSide, Status st, bool quiet, int sourceSide, const std::string& effectId,
                         const std::string& effectKind) {
    SlotRef src{-1, -1};
    if (sourceSide >= 0 && sourceSide <= 1) src = SlotRef{sourceSide, 0};
    return ApplyStatus(SlotRef{targetSide, 0}, st, quiet, src, false, effectId, effectKind);
}

bool Battle::ApplyStatus(SlotRef target, Status st, bool quiet, SlotRef source,
                         const std::string& effectId, const std::string& effectKind) {
    return ApplyStatus(target, st, quiet, source, false, effectId, effectKind);
}

bool Battle::ApplyStatus(SlotRef target, Status st, bool quiet, SlotRef source, bool secondary,
                         const std::string& effectId, const std::string& effectKind) {
    BattlePokemon* pp = MutableMonPtr(target);
    if (!pp) return false;
    BattlePokemon& p = *pp;
    const int targetSide = target.side;
    if (p.fainted || p.hp <= 0 || st == Status::None) return false;
    if (p.status != Status::None) {
        if (!quiet) {
            Event e;
            e.type = EventType::Failed;
            e.side = targetSide;
            e.slot = target.slot;
            e.text = "already";
            Emit(e);
        }
        return false;
    }
    const auto has = [&](const char* t) { return HasCurrentType(data, p, t); };
    // Corrosion: si el source tiene corrosion y el estado es psn/tox, se salta la inmunidad de TIPO (no la de
    // habilidades, que van por onSetStatus mas abajo).
    const BattlePokemon* corrosionMon = source.Valid() ? MonPtr(source) : nullptr;
    const bool corrosionSource = (st == Status::Poison || st == Status::BadlyPoisoned) && corrosionMon &&
                                 !corrosionMon->fainted && EffAbility(*corrosionMon) == "corrosion";
    bool immune = false;
    if (!corrosionSource) {
        switch (st) {
            case Status::Burn: immune = has("fire"); break;
            case Status::Paralysis: immune = has("electric"); break;
            case Status::Poison:
            case Status::BadlyPoisoned: immune = has("poison") || has("steel"); break;
            case Status::Sleep: break; // sin inmunidad de tipo
            case Status::Freeze: immune = has("ice"); break;
            default: break;
        }
    }
    // Habilidades que inmunizan contra estados (Showdown onSetStatus), M1g + M1g2 + M1g3.
    const std::string& ab = EffAbility(p);
    if (((st == Status::Poison || st == Status::BadlyPoisoned) && (ab == "immunity" || ab == "pastelveil")) ||
        (st == Status::Paralysis && ab == "limber") ||
        (st == Status::Burn && (ab == "waterveil" || ab == "thermalexchange" || ab == "waterbubble")) ||
        (st == Status::Freeze && ab == "magmaarmor") ||
        (st == Status::Sleep && (ab == "insomnia" || ab == "vitalspirit" || ab == "sweetveil")) ||
        ab == "purifyingsalt") {
        immune = true;
    }
    if (st == Status::Sleep) {
        const SlotRef holder = FindAllyAbilityHolder(target, "sweetveil", true);
        if (holder.Valid() && !(holder == target)) {
            if (!quiet) {
                Event e;
                e.type = EventType::Failed;
                e.side = targetSide;
                e.slot = target.slot;
                e.otherSide = holder.side;
                e.otherSlot = holder.slot;
                e.text = "sweetveil";
                Emit(e);
            }
            return false;
        }
    }
    // Flower Veil (onAllySetStatus): protege a un Pokemon de tipo Planta del rival (source existente y distinto;
    // no bloquea yawn ni estados sin fuente como Toxic Spikes). Incluye al propio portador en multi.
    if (!secondary && source.Valid() && (source != target) && HasCurrentType(data, p, "grass") && effectId != "yawn") {
        const SlotRef holder = FindAllyAbilityHolder(target, "flowerveil", true);
        if (holder.Valid()) {
            if (!quiet) {
                Event e;
                e.type = EventType::Failed;
                e.side = targetSide;
                e.slot = target.slot;
                e.otherSide = holder.side;
                e.otherSlot = holder.slot;
                e.text = "flowerveil";
                Emit(e);
            }
            return false;
        }
    }
    const Weather effWeather = EffectiveWeather();
    const Weather holderWeather = EffectiveWeatherFor(effWeather, p);
    // Sol efectivo: impide congelar (SunnyDay.onImmunity) y Leaf Guard bloquea cualquier estado (onSetStatus).
    // M1k: Desolate Land tambien impide congelar (onImmunity frz); Utility Umbrella anula tambien Desolate Land.
    if (st == Status::Freeze && (holderWeather == Weather::Sun || holderWeather == Weather::DesolateLand)) immune = true;
    if (ab == "leafguard" && (holderWeather == Weather::Sun || holderWeather == Weather::DesolateLand)) immune = true;
    if (terrain == Terrain::Electric && st == Status::Sleep && IsGroundedMon(data, p)) immune = true;
    if (terrain == Terrain::Misty && IsGroundedMon(data, p)) immune = true;
    if (immune) {
        if (!quiet) {
            Event e;
            e.type = EventType::Failed;
            e.side = targetSide;
            e.slot = target.slot;
            e.text = "statusimmune";
            Emit(e);
        }
        return false;
    }
    p.status = st;
    p.statusCounter = 0;
    if (st == Status::BadlyPoisoned) p.statusCounter = 1;
    else if (st == Status::Sleep) p.statusCounter = rng.Random(2, 5);
    Event e;
    e.type = EventType::StatusApplied;
    e.side = targetSide;
    e.slot = target.slot;
    e.status = st;
    e.moveId = effectId;
    e.otherSide = source.Valid() ? source.side : -1;
    e.otherSlot = source.Valid() ? source.slot : -1;
    Emit(e);
    // AfterSetStatus (Showdown): Synchronize (habilidad del objetivo) y Poison Puppeteer (habilidad del source,
    // onAnyAfterSetStatus), ordenados por velocidad descendente del portador.
    {
        struct AfterStatusHandler { int side; int slot; int speed; int kind; };
        std::vector<AfterStatusHandler> hs;
        const int targetSpeed = EffectiveSpeed(data, p, effWeather);
        if (ab == "synchronize" && source.Valid() && source != target && effectId != "toxicspikes" &&
            st != Status::Sleep && st != Status::Freeze) {
            hs.push_back({source.side, source.slot, targetSpeed, 0});
        }
        if (source.Valid() && source != target && effectKind == "move" &&
            (st == Status::Poison || st == Status::BadlyPoisoned)) {
            BattlePokemon& src = MonAt(source);
            if (EffAbility(src) == "poisonpuppeteer" && src.speciesId == "pecharunt" && !src.fainted) {
                hs.push_back({source.side, source.slot, EffectiveSpeed(data, src, effWeather), 1});
            }
        }
        std::stable_sort(hs.begin(), hs.end(), [](const AfterStatusHandler& a, const AfterStatusHandler& b) {
            return a.speed > b.speed;
        });
        for (const AfterStatusHandler& h : hs) {
            if (h.kind == 0) {
                // Synchronize refleja el estado al que lo infligio (effect {status, id:"synchronize"}).
                ApplyStatus(SlotRef{h.side, h.slot}, st, false, target, false, "synchronize", "ability");
            } else {
                // Poison Puppeteer: si Pecharunt (con la habilidad) envenena con un movimiento, confunde al objetivo.
                ApplyVolatileConfusion(target, false);
            }
        }
    }
    // Baya Ziuela (onAfterSetStatusPriority -1): cura el estado al instante y se consume (tambien la confusion
    // anadida por Poison Puppeteer). Unnerve del rival impide comer bayas; Klutz anula la baya.
    bool unnerved = false;
    for (const SlotRef& f : ActiveSlots(false)) {
        if (f.side == targetSide) continue;
        if (EffAbility(MonAt(f)) == "unnerve") { unnerved = true; break; }
    }
    if (ItemActive(p) && p.itemId == "lumberry" && !unnerved) {
        Event sc;
        sc.type = EventType::StatusCured;
        sc.side = targetSide;
        sc.slot = target.slot;
        sc.status = p.status;
        sc.text = "lumberry";
        Emit(sc);
        p.itemId.clear();
        if (EffAbility(p) == "unburden") p.unburdenActive = true;
        p.status = Status::None;
        p.statusCounter = 0;
        if (p.confused) {
            p.confused = false;
            p.confusionTime = 0;
        }
    }
    return true;
}

// Pipeline de boost() de Showdown (M1g3): ChangeBoost (Contrary/Simple) -> getCappedBoost (+-6) -> TryBoost
// (Guard Dog, Clear Amulet, Flower Veil, Big Pecks, Hyper Cutter, Clear Body/White Smoke/Full Metal Body, Keen
// Eye/Illuminate/Mind's Eye, Own Tempo/Inner Focus/Oblivious/Scrappy vs Intimidate, Mirror Armor) -> por stat
// boostBy + AfterEachBoost (Defiant/Competitive) -> AfterBoost (Adrenaline Orb, Rattled, Mirror Herb, Opportunist).
bool Battle::ApplyBoosts(int targetSide, const std::map<std::string, int>& boosts, const std::string& moveId, int sourceSide) {
    return ApplyBoosts(SlotRef{targetSide, 0}, boosts, moveId, SlotRef{sourceSide, 0}, false);
}

bool Battle::ApplyBoosts(SlotRef target, const std::map<std::string, int>& boosts, const std::string& moveId, SlotRef source, bool secondary) {
    (void)secondary;
    BattlePokemon* tp = MutableMonPtr(target);
    if (!tp) return false;
    BattlePokemon& t = *tp;
    // boost() de Showdown: sin PS (debilitado) no hace nada; en gen > 5 tampoco si el rival no tiene Pokemon vivos.
    if (t.fainted || t.hp <= 0) return false;
    const int targetSide = target.side;
    const int sourceSide = source.Valid() ? source.side : -1;
    if (!AnyAlive(1 - targetSide)) return false;
    const std::string& ab = EffAbility(t);
    const bool selfSource = !source.Valid() || source == target;
    const bool flowerVeilHolder = HasCurrentType(data, t, "grass") &&
                                  FindAllyAbilityHolder(target, "flowerveil", true).Valid();
    // 1. ChangeBoost + 2. getCappedBoost: Contrary invierte y Simple dobla antes del tope +-6.
    std::map<int, int> rawDelta;
    std::map<int, int> capped; // clave presente aunque el delta capado sea 0 (como getCappedBoost)
    for (const auto& kv : boosts) {
        const int si = StatIndexFromName(kv.first);
        if (si <= StatHp || si >= BoostCount) continue;
        int d = kv.second;
        if (ab == "contrary") d = -d;
        else if (ab == "simple") d = d * 2;
        rawDelta[si] = kv.second;
        if (d == 0) continue;
        int after = t.boosts[si] + d;
        if (after > 6) after = 6;
        if (after < -6) after = -6;
        capped[si] = after - t.boosts[si];
    }
    auto eraseNegatives = [&capped]() {
        for (auto it = capped.begin(); it != capped.end();) {
            if (it->second < 0) it = capped.erase(it);
            else ++it;
        }
    };
    // 3. TryBoost. Guard Dog (prioridad 2): Intimidate le borra la bajada de Atk y le sube Atk +1 (self boost).
    if (ab == "guarddog" && moveId == "intimidate") {
        auto it = capped.find(StatAtk);
        if (it != capped.end() && it->second != 0) {
            capped.erase(it);
            std::map<std::string, int> selfB;
            selfB["atk"] = 1;
            ApplyBoosts(target, selfB, "", target);
        }
    }
    // Clear Amulet (objeto, prioridad 1; Klutz lo anula): bloquea bajadas infligidas por otro.
    if (ItemActive(t) && t.itemId == "clearamulet" && !selfSource) eraseNegatives();
    // Habilidad del objetivo (TryBoost, prioridad 0). source ausente bloquea igual que Showdown
    // (source && target === source -> solo el propio origen permite las bajadas).
    if (flowerVeilHolder && !selfSource) eraseNegatives();
    if (ab == "bigpecks" && !selfSource) {
        auto it = capped.find(StatDef);
        if (it != capped.end() && it->second < 0) capped.erase(it);
    }
    if (ab == "hypercutter" && !selfSource) {
        auto it = capped.find(StatAtk);
        if (it != capped.end() && it->second < 0) capped.erase(it);
    }
    if ((ab == "clearbody" || ab == "whitesmoke" || ab == "fullmetalbody") && !selfSource) eraseNegatives();
    if ((ab == "keeneye" || ab == "illuminate" || ab == "mindseye") && !selfSource) {
        auto it = capped.find(StatAccuracy);
        if (it != capped.end() && it->second < 0) capped.erase(it);
    }
    if ((ab == "owntempo" || ab == "innerfocus" || ab == "oblivious" || ab == "scrappy") && moveId == "intimidate") {
        auto it = capped.find(StatAtk);
        if (it != capped.end() && it->second != 0) capped.erase(it);
    }
    // Mirror Armor: redirige cada bajada al rival que la provoca (salvo efecto Mirror Armor o si ya esta a -6),
    // con source = portador de Mirror Armor (puede activar Defiant/Competitive del rival).
    if (ab == "mirrorarmor" && source.Valid() && source.side != targetSide && moveId != "mirrorarmor") {
        std::vector<std::pair<int, int>> reflect;
        for (auto it = capped.begin(); it != capped.end();) {
            if (it->second < 0) {
                if (t.boosts[it->first] == -6) { ++it; continue; }
                reflect.push_back({it->first, it->second});
                it = capped.erase(it);
            } else {
                ++it;
            }
        }
        BattlePokemon* src = MutableMonPtr(source);
        if (src && !src->fainted && src->hp > 0) {
            for (const auto& pr : reflect) {
                std::map<std::string, int> nb;
                nb[StatName(pr.first)] = pr.second;
                ApplyBoosts(source, nb, "mirrorarmor", target);
            }
        }
    }
    // 4. Aplicar por stat: boostBy + AfterEachBoost (Defiant/Competitive si la bajada viene del rival).
    bool changed = false;
    for (const auto& kv : capped) {
        const int si = kv.first;
        const int delta = kv.second;
        if (delta == 0) {
            Event e;
            e.type = EventType::BoostFailed;
            e.side = targetSide;
            e.slot = target.slot;
            e.otherSide = source.Valid() ? source.side : -1;
            e.otherSlot = source.Valid() ? source.slot : -1;
            e.moveId = moveId;
            e.stat = StatName(si);
            e.value = rawDelta.count(si) ? rawDelta[si] : 0;
            Emit(e);
            continue;
        }
        t.boosts[si] += delta;
        changed = true;
        Event e;
        e.type = EventType::Boost;
        e.side = targetSide;
        e.slot = target.slot;
        e.otherSide = source.Valid() ? source.side : -1;
        e.otherSlot = source.Valid() ? source.slot : -1;
        e.moveId = moveId;
        e.stat = StatName(si);
        e.value = delta;
        Emit(e);
        if (delta < 0 && source.Valid() && source.side != targetSide) {
            if (ab == "defiant") {
                std::map<std::string, int> b;
                b["atk"] = 2;
                ApplyBoosts(target, b, "", target);
            } else if (ab == "competitive") {
                std::map<std::string, int> b;
                b["spa"] = 2;
                ApplyBoosts(target, b, "", target);
            }
        }
    }
    // 5. AfterBoost: Adrenaline Orb (item; Klutz lo anula): Intimidate sin boost.atk === 0 -> consume y Spe +1.
    if (ItemActive(t) && t.itemId == "adrenalineorb" && !t.fainted && t.hp > 0 && moveId == "intimidate") {
        auto itAtk = capped.find(StatAtk);
        const bool atkZero = (itAtk != capped.end() && itAtk->second == 0);
        if (!atkZero && t.boosts[StatSpe] != 6) {
            t.itemId.clear();
            if (EffAbility(t) == "unburden") t.unburdenActive = true;
            std::map<std::string, int> b;
            b["spe"] = 1;
            ApplyBoosts(target, b, "adrenalineorb", target);
        }
    }
    // Rattled (onAfterBoost): Intimidate con boost.atk verdadero -> Vel +1.
    if (ab == "rattled" && moveId == "intimidate") {
        auto itAtk = capped.find(StatAtk);
        if (itAtk != capped.end() && itAtk->second != 0) {
            std::map<std::string, int> b;
            b["spe"] = 1;
            ApplyBoosts(target, b, "", target);
        }
    }
    // onFoeAfterBoost: Mirror Herb (item del rival; ignora Opportunist/Mirror Herb) y Opportunist (habilidad del
    // rival): acumulan los deltas positivos efectivos del objetivo. En multi, todos los rivales activos.
    for (const SlotRef& fs : ActiveSlots(false)) {
        if (fs.side == targetSide) continue;
        BattlePokemon& foe = MonAt(fs);
        if (foe.fainted || foe.hp <= 0) continue;
        if (ItemActive(foe) && foe.itemId == "mirrorherb" && moveId != "mirrorherb" && moveId != "opportunist") {
            for (const auto& kv : capped) {
                if (kv.second > 0) {
                    foe.mirrorHerbBoosts[kv.first] += kv.second;
                    foe.mirrorHerbReady = true;
                }
            }
        }
        if (EffAbility(foe) == "opportunist" && moveId != "opportunist" && moveId != "mirrorherb") {
            for (const auto& kv : capped) {
                if (kv.second > 0) {
                    foe.opportunistBoosts[kv.first] += kv.second;
                    foe.opportunistReady = true;
                }
            }
        }
    }
    // M1l-f: Lash Out (Showdown boost()): si el boost tuvo exito y la tabla efectiva tras ChangeBoost/getCappedBoost/
    // TryBoost conserva alguna bajada, marca statsLoweredThisTurn (Contrary invertido no cuenta; a -6 el delta es 0).
    if (changed) {
        for (const auto& kv : capped) {
            if (kv.second < 0) {
                t.statsLoweredThisTurn = true;
                break;
            }
        }
    }
    return changed;
}

bool Battle::ApplyVolatileConfusion(int targetSide, bool allowLum) {
    return ApplyVolatileConfusion(SlotRef{targetSide, 0}, allowLum);
}

bool Battle::ApplyVolatileConfusion(SlotRef target, bool allowLum) {
    BattlePokemon* pp = MutableMonPtr(target);
    if (!pp) return false;
    BattlePokemon& p = *pp;
    if (p.fainted || p.confused) return false;
    if (EffAbility(p) == "owntempo") return false; // Own Tempo: inmune a confusion (sin gastar Random(2,6))
    if (terrain == Terrain::Misty && IsGroundedMon(data, p)) return false; // Misty Terrain: sin confusion (sin RNG)
    p.confused = true;
    p.confusionTime = rng.Random(2, 6); // 2..5 turnos (Showdown random(2,6))
    Event e;
    e.type = EventType::StatusApplied;
    e.side = target.side;
    e.slot = target.slot;
    e.text = "confusion";
    Emit(e);
    // Baya Ziuela: quita tambien la confusion al instante y se consume. Unnerve del rival lo impide; Klutz la anula.
    bool unnerved = false;
    for (const SlotRef& f : ActiveSlots(false)) {
        if (f.side == target.side) continue;
        if (EffAbility(MonAt(f)) == "unnerve") { unnerved = true; break; }
    }
    if (allowLum && ItemActive(p) && p.itemId == "lumberry" && !unnerved) {
        Event sc;
        sc.type = EventType::StatusCured;
        sc.side = target.side;
        sc.slot = target.slot;
        sc.status = Status::None;
        sc.text = "lumberry";
        Emit(sc);
        p.itemId.clear();
        if (EffAbility(p) == "unburden") p.unburdenActive = true;
        p.confused = false;
        p.confusionTime = 0;
    }
    return true;
}

void Battle::ApplySubstituteDamage(int attackerSide, int targetSide, const MoveData& mv, int dmg) {
    ApplySubstituteDamage(SlotRef{attackerSide, 0}, SlotRef{targetSide, 0}, mv, dmg);
}

void Battle::ApplySubstituteDamage(SlotRef attacker, SlotRef target, const MoveData& mv, int dmg) {
    BattlePokemon* ap = MutableMonPtr(attacker);
    BattlePokemon* dp = MutableMonPtr(target);
    if (!ap || !dp) return;
    BattlePokemon& att = *ap;
    BattlePokemon& def = *dp;
    if (def.subHp < 0) return;
    if (dmg < 0) dmg = 0;
    int capped = dmg;
    if (capped > def.subHp) capped = def.subHp;
    def.subHp -= capped;
    if (def.subHp <= 0) {
        def.subHp = -1;
        Event v;
        v.type = EventType::Volatile;
        v.side = target.side;
        v.slot = target.slot;
        v.otherSide = attacker.side;
        v.otherSlot = attacker.slot;
        v.moveId = mv.id;
        v.text = "substitute";
        v.value = 0;
        Emit(v);
    } else {
        Event a;
        a.type = EventType::Activate;
        a.side = target.side;
        a.slot = target.slot;
        a.otherSide = attacker.side;
        a.otherSlot = attacker.slot;
        a.moveId = mv.id;
        a.text = "substitute";
        a.value = capped;
        Emit(a);
    }
    if (capped > 0) {
        if (mv.recoilNum > 0 && EffAbility(att) != "rockhead" && EffAbility(att) != "magicguard") {
            int recoil = RoundRatio(static_cast<long long>(capped) * mv.recoilNum, mv.recoilDen);
            if (recoil < 1) recoil = 1;
            if (ItemActive(att) && att.itemId == "focusband") rng.Random(10); // retroceso: misma tirada que el retroceso normal
            att.hp -= recoil;
            if (att.hp < 0) att.hp = 0;
            Event rc;
            rc.type = EventType::Recoil;
            rc.side = attacker.side;
            rc.slot = attacker.slot;
            rc.moveId = mv.id;
            rc.value = recoil;
            Emit(rc);
            att.hurtThisTurn = true;
            if (att.hp == 0) {
                NoteFaint(attacker.side);
                att.fainted = true;
                Event f;
                f.type = EventType::Faint;
                f.side = attacker.side;
                f.slot = attacker.slot;
                Emit(f);
                OnAnyFaint(attacker.side);
                CheckWinner();
            } else {
                RunUpdate();
            }
        }
        if (mv.drainNum > 0 && !att.fainted) {
            const long long num = static_cast<long long>(capped) * mv.drainNum;
            int heal = static_cast<int>((num + mv.drainDen - 1) / mv.drainDen); // Math.ceil
            if (heal <= 0) heal = 1; // heal de Showdown: minimo 1 si hay dano real
            if (heal > 0) {
                if (EffAbility(def) == "liquidooze") {
                    // Liquid Ooze tambien con el golpe absorbido por el sustituto (onSourceTryHeal): dano al usuario
                    // con el heal base (Big Root no lo aumenta y salta aunque el usuario este a PS lleno).
                    IndirectDamage(attacker, heal, "liquidooze");
                } else {
                    if (ItemActive(att) && att.itemId == "bigroot") heal = ModifyDamage(heal, 5324);
                    const int before = att.hp;
                    att.hp += heal;
                    if (att.hp > att.stats[StatHp]) att.hp = att.stats[StatHp];
                    const int healed = att.hp - before;
                    if (healed > 0) {
                        Event h;
                        h.type = EventType::Drain;
                        h.side = attacker.side;
                        h.slot = attacker.slot;
                        h.moveId = mv.id;
                        h.value = healed;
                        Emit(h);
                    }
                }
            }
        }
    }
    if (!att.fainted && (mv.id == "rapidspin" || mv.id == "mortalspin")) {
        RunSpinCleanup(attacker, mv.id);
    }
    // onAfterSubDamage (Showdown): el Globo Helio se pincha tambien cuando el golpe lo absorbe el sustituto (Klutz lo anula).
    if (ItemActive(def) && def.itemId == "airballoon") {
        def.itemId.clear();
        if (EffAbility(def) == "unburden") def.unburdenActive = true;
    }
    // M1l-f: otros onAfterSubDamage (Core Enforcer, Stone Axe, Ceaseless Edge).
    ApplyAfterSubDamageHooks(attacker, target, mv);
}

// M1l-f: onAfterSubDamage de Showdown para golpes absorbidos por sustituto (slot-aware + legacy slot 0).
void Battle::ApplyAfterSubDamageHooks(int attackerSide, int targetSide, const MoveData& mv) {
    ApplyAfterSubDamageHooks(SlotRef{attackerSide, 0}, SlotRef{targetSide, 0}, mv);
}

void Battle::ApplyAfterSubDamageHooks(SlotRef attacker, SlotRef target, const MoveData& mv) {
    const BattlePokemon* ap = MonPtr(attacker);
    if (!ap) return;
    const BattlePokemon& att = *ap;
    if (mv.id == "coreenforcer") {
        TryGastroAcid(attacker, target);
    } else if (mv.id == "stoneaxe") {
        if (!att.fainted && att.hp > 0) ApplySideCondition(1 - attacker.side, "stealthrock", attacker, mv.id);
    } else if (mv.id == "ceaselessedge") {
        if (!att.fainted && att.hp > 0) ApplySideCondition(1 - attacker.side, "spikes", attacker, mv.id);
    }
}

// M1l-f: addVolatile("trapped", source, move, "trapper") de Showdown. Falla si el objetivo esta debilitado, ya
// tiene el volatil "trapped" (sin onRestart), la fuente esta debilitada, o el objetivo es Ghost (runStatusImmunity).
bool Battle::AddBoundTrap(int targetSide, int sourceSide, const std::string& moveId) {
    return AddBoundTrap(SlotRef{targetSide, 0}, SlotRef{sourceSide, 0}, moveId);
}

bool Battle::AddBoundTrap(SlotRef target, SlotRef source, const std::string& moveId) {
    BattlePokemon* tp = MutableMonPtr(target);
    BattlePokemon* sp = MutableMonPtr(source);
    if (!tp || !sp || tp->fainted || tp->hp <= 0) return false;
    BattlePokemon& t = *tp;
    if (!t.boundTrapMove.empty()) return false;
    if (!CanSourceTrap(target, source.side, active[source.side][source.slot])) return false;
    t.boundTrapMove = moveId;
    t.boundTrapSourceSide = source.side;
    t.boundTrapSourceTeam = active[source.side][source.slot];
    Event a;
    a.type = EventType::Activate;
    a.side = target.side;
    a.slot = target.slot;
    a.otherSide = source.side;
    a.otherSlot = source.slot;
    a.moveId = moveId;
    a.text = "trapped";
    a.value = 1;
    Emit(a);
    return true;
}

// M1l-f: la fuente del volatil "trapper" debe estar activa y viva y el objetivo no ser Ghost.
bool Battle::CanSourceTrap(int targetSide, int sourceSide, int sourceTeam) const {
    return CanSourceTrap(SlotRef{targetSide, 0}, sourceSide, sourceTeam);
}

bool Battle::CanSourceTrap(SlotRef target, int sourceSide, int sourceTeam) const {
    if (sourceSide < 0 || sourceSide > 1 || sourceTeam < 0 || sourceTeam >= static_cast<int>(team[sourceSide].size())) return false;
    if (SlotOfTeamIndex(sourceSide, sourceTeam) < 0) return false;
    const BattlePokemon& src = team[sourceSide][sourceTeam];
    if (src.fainted || src.hp <= 0) return false;
    const BattlePokemon* tp = MonPtr(target);
    if (!tp || HasCurrentType(data, *tp, "ghost")) return false;
    return true;
}

// M1l-f: al salir o debilitarse la fuente del "trapper" se quita el volatil "trapped" ligado de cualquier rival
// activo (silencio en Showdown; aqui traza Volatile value 0).
void Battle::ReleaseBoundTrapsFrom(int sourceSide, int sourceTeam) {
    if (sourceSide < 0 || sourceSide > 1) return;
    const int foeSide = 1 - sourceSide;
    if (team[foeSide].empty()) return;
    for (int sl = 0; sl < activePerHalf; ++sl) {
        BattlePokemon* tp = MutableMonPtr(SlotRef{foeSide, sl});
        if (!tp) continue;
        BattlePokemon& t = *tp;
        if (!t.boundTrapMove.empty() && t.boundTrapSourceSide == sourceSide && t.boundTrapSourceTeam == sourceTeam) {
            t.boundTrapMove.clear();
            t.boundTrapSourceSide = -1;
            t.boundTrapSourceTeam = -1;
            Event v;
            v.type = EventType::Volatile;
            v.side = foeSide;
            v.slot = sl;
            v.otherSide = sourceSide;
            v.otherSlot = SlotOfTeamIndex(sourceSide, sourceTeam);
            v.text = "trapped";
            v.value = 0;
            Emit(v);
        }
    }
}

// M1l-f: Core Enforcer (onHit / onAfterSubDamage): anade gastroacid si el objetivo no entro este turno y ya no le
// queda movimiento por resolver (queue.willMove).
void Battle::TryGastroAcid(int attackerSide, int targetSide) {
    TryGastroAcid(SlotRef{attackerSide, 0}, SlotRef{targetSide, 0});
}

void Battle::TryGastroAcid(SlotRef attacker, SlotRef target) {
    BattlePokemon* tp = MutableMonPtr(target);
    if (!tp || tp->fainted || tp->hp <= 0) return;
    BattlePokemon& t = *tp;
    if (t.gastroacid) return; // addVolatile devuelve false si ya existe (sin onRestart)
    if (t.newlySwitched || pendingMove[target.side][target.slot]) return;
    t.gastroacid = true;
    Event v;
    v.type = EventType::Volatile;
    v.side = target.side;
    v.slot = target.slot;
    v.otherSide = attacker.side;
    v.otherSlot = attacker.slot;
    v.moveId = "coreenforcer";
    v.text = "gastroacid";
    v.value = 1;
    Emit(v);
}

// M1l-f: comer baya (Pluck/Bug Bite): ejecuta onEat de la baya para el usuario que la come.
void Battle::EatBerryOn(int side, const std::string& itemId, const std::string& moveId) {
    EatBerryOn(SlotRef{side, 0}, itemId, moveId);
}

void Battle::EatBerryOn(SlotRef s, const std::string& itemId, const std::string& moveId) {
    const int side = s.side;
    const int slot = s.slot;
    BattlePokemon& p = MonAt(s);
    if (p.fainted) return;
    auto heal = [&](int amount) { if (amount > 0) HealMon(s, amount, itemId); };
    if (itemId == "sitrusberry") {
        heal(BaseMaxHp(p) / 4);
    } else if (itemId == "oranberry") {
        heal(10);
    } else if (itemId == "aguavberry" || itemId == "wikiberry" || itemId == "magoberry" ||
               itemId == "figyberry" || itemId == "iapapaberry") {
        heal(BaseMaxHp(p) / 3);
        const char* minusStat = itemId == "aguavberry" ? "spd" : itemId == "wikiberry" ? "spa"
                              : itemId == "magoberry" ? "spe" : itemId == "figyberry" ? "atk" : "def";
        const NatureData* nat = data.Nature(p.natureId);
        if (nat && nat->minus == minusStat) ApplyVolatileConfusion(s);
    } else if (itemId == "liechiberry" || itemId == "ganlonberry" || itemId == "salacberry" ||
               itemId == "petayaberry" || itemId == "apicotberry" || itemId == "keeberry" || itemId == "marangaberry") {
        const char* stat = itemId == "liechiberry" ? "atk" : itemId == "ganlonberry" ? "def"
                         : itemId == "salacberry" ? "spe" : itemId == "petayaberry" ? "spa"
                         : itemId == "apicotberry" ? "spd" : itemId == "keeberry" ? "def" : "spd";
        std::map<std::string, int> b;
        b[stat] = 1;
        ApplyBoosts(s, b, itemId, s);
    } else if (itemId == "lansatberry") {
        p.focusEnergy = true;
    } else if (itemId == "starfberry") {
        std::vector<int> stats;
        for (int si = StatAtk; si <= StatSpe; ++si) {
            if (p.boosts[si] < 6) stats.push_back(si);
        }
        if (!stats.empty()) {
            const int pick = stats[static_cast<size_t>(rng.Random(static_cast<int>(stats.size())))];
            std::map<std::string, int> b;
            b[StatName(pick)] = 2;
            ApplyBoosts(s, b, itemId, s);
        }
    } else if (itemId == "lumberry") {
        if (p.status != Status::None) {
            const Status old = p.status;
            p.status = Status::None;
            p.statusCounter = 0;
            Event sc;
            sc.type = EventType::StatusCured;
            sc.side = side;
            sc.slot = slot;
            sc.status = old;
            sc.text = itemId;
            Emit(sc);
        }
        if (p.confused) {
            p.confused = false;
            p.confusionTime = 0;
            Event sc;
            sc.type = EventType::StatusCured;
            sc.side = side;
            sc.slot = slot;
            sc.status = Status::None;
            sc.text = itemId;
            Emit(sc);
        }
    } else if (itemId == "cheriberry" || itemId == "chestoberry" || itemId == "pechaberry" ||
               itemId == "rawstberry" || itemId == "aspearberry") {
        const Status want = itemId == "cheriberry" ? Status::Paralysis : itemId == "chestoberry" ? Status::Sleep
                          : itemId == "rawstberry" ? Status::Burn : itemId == "aspearberry" ? Status::Freeze : Status::Poison;
        const bool match = (itemId == "pechaberry") ? (p.status == Status::Poison || p.status == Status::BadlyPoisoned)
                                                    : (p.status == want);
        if (match) {
            const Status old = p.status;
            p.status = Status::None;
            p.statusCounter = 0;
            Event sc;
            sc.type = EventType::StatusCured;
            sc.side = side;
            sc.slot = slot;
            sc.status = old;
            sc.text = itemId;
            Emit(sc);
        }
    } else if (itemId == "persimberry") {
        if (p.confused) {
            p.confused = false;
            p.confusionTime = 0;
            Event sc;
            sc.type = EventType::StatusCured;
            sc.side = side;
            sc.slot = slot;
            sc.status = Status::None;
            sc.text = itemId;
            Emit(sc);
        }
    } else if (itemId == "leppaberry") {
        int slot = -1;
        for (int i = 0; i < 4; ++i) {
            if (!p.moveIds[i].empty() && p.pp[i] == 0) { slot = i; break; }
        }
        if (slot < 0) {
            for (int i = 0; i < 4; ++i) {
                if (!p.moveIds[i].empty() && p.pp[i] < data.Move(p.moveIds[i]).pp) { slot = i; break; }
            }
        }
        if (slot >= 0) {
            const int maxpp = data.Move(p.moveIds[slot]).pp;
            p.pp[slot] = std::min(p.pp[slot] + 10, maxpp);
        }
    } else if (itemId == "micleberry") {
        p.micleBerry = true;
        p.micleBerryTurns = 2;
    }
    (void)moveId;
}

bool Battle::RunSpinCleanup(int side, const std::string& moveId) { return RunSpinCleanup(SlotRef{side, 0}, moveId); }

bool Battle::RunSpinCleanup(SlotRef user, const std::string& moveId) {
    bool any = false;
    BattlePokemon* pp = MutableMonPtr(user);
    if (!pp) return false;
    BattlePokemon& p = *pp;
    if (p.leechSeed) {
        p.leechSeed = false;
        p.leechSeedSourceSide = -1;
        p.leechSeedSourceSlot = -1;
        any = true;
        Event v;
        v.type = EventType::Volatile;
        v.side = user.side;
        v.slot = user.slot;
        v.moveId = moveId;
        v.text = "leechseed";
        v.value = 0;
        Emit(v);
    }
    if (RemoveAllHazards(user.side, moveId)) any = true;
    if (p.partialTrapTurns > 0) {
        const std::string trapMove = p.partialTrapMove;
        p.partialTrapTurns = 0;
        p.partialTrapMove.clear();
        p.partialTrapDivisor = 8;
        p.partialTrapSourceSide = -1;
        p.partialTrapSourceTeam = -1;
        any = true;
        Event v;
        v.type = EventType::Volatile;
        v.side = user.side;
        v.slot = user.slot;
        v.moveId = trapMove.empty() ? moveId : trapMove;
        v.text = "partiallytrapped";
        v.value = 0;
        Emit(v);
    }
    return any;
}

void Battle::ApplyLifeOrbRecoil(int side) { ApplyLifeOrbRecoil(SlotRef{side, 0}); }

void Battle::ApplyLifeOrbRecoil(SlotRef user) {
    BattlePokemon* pp = MutableMonPtr(user);
    if (!pp) return;
    BattlePokemon& att = *pp;
    if (att.fainted || !ItemActive(att) || att.itemId != "lifeorb" || EffAbility(att) == "magicguard") return;
    int lo = BaseMaxHp(att) / 10;
    if (lo < 1) lo = 1;
    att.hp -= lo;
    if (att.hp < 0) att.hp = 0;
    Event d;
    d.type = EventType::Damage;
    d.side = user.side;
    d.slot = user.slot;
    d.value = lo;
    d.text = "lifeorb";
    Emit(d);
    att.hurtThisTurn = true;
    if (att.hp == 0) {
        NoteFaint(user.side);
        att.fainted = true;
        Event f;
        f.type = EventType::Faint;
        f.side = user.side;
        f.slot = user.slot;
        Emit(f);
        OnAnyFaint(user.side);
        CheckWinner();
    } else {
        RunUpdate();
    }
}

void Battle::RunUpdate() {
    if (winner >= 0) return;
    const std::vector<SlotRef> order = SpeedOrder(ActiveSlots(false), format != cc::Format::Singles);
    for (const SlotRef& s : order) {
        BattlePokemon* pp = MutableMonPtr(s);
        if (!pp) continue;
        BattlePokemon& p = *pp;
        const int slot = s.slot;
        if (p.fainted || p.hp <= 0) continue;
        const int side = s.side;
        // Volatil fling (onUpdate): consume el objeto lanzado en el primer Update tras usar Fling, aunque falle
        // por precision o inmunidad. Va antes que habilidad/objetos del mismo Pokemon (subOrden Condition 2).
        if (p.flingPending) {
            p.flingPending = false;
            const std::string item = p.itemId;
            p.itemId.clear();
            if (EffAbility(p) == "unburden") p.unburdenActive = true; // AfterUseItem de Fling
            if (!item.empty()) {
                Event ie;
                ie.type = EventType::Item;
                ie.side = side;
                ie.slot = slot;
                ie.moveId = "fling";
                ie.text = item;
                Emit(ie);
            }
        }
        // onUpdate de habilidades (subOrden Ability 7) antes que los objetos (Item 8) del mismo Pokemon:
        // Pastel Veil cura psn/tox; Water Bubble y Thermal Exchange curan quemadura (text = id de habilidad).
        if (p.status != Status::None) {
            const std::string& ab = EffAbility(p);
            const bool cure =
                (ab == "pastelveil" && (p.status == Status::Poison || p.status == Status::BadlyPoisoned)) ||
                ((ab == "waterbubble" || ab == "thermalexchange") && p.status == Status::Burn);
            if (cure) {
                const Status old = p.status;
                p.status = Status::None;
                p.statusCounter = 0;
                Event e;
                e.type = EventType::StatusCured;
                e.side = side;
                e.slot = slot;
                e.status = old;
                e.text = ab;
                Emit(e);
            }
        }
        // Objetos (Item 8): Klutz anula todos los handlers de objeto; las bayas las bloquea Unnerve del rival; las
        // bayas curativas las bloquea Berserk/Anger Shell en el Update tras el golpe que cruza el umbral.
        if (!ItemActive(p) || p.itemId.empty()) continue;
        const bool unnerved = OpponentUnnerve(s.side);
        const bool healBlocked = p.healBerryBlock && (EffAbility(p) == "berserk" || EffAbility(p) == "angershell");
        auto canEat = [&](bool healing) {
            if (unnerved) return false;
            if (healing && healBlocked) return false;
            return true;
        };
        auto consume = [&]() {
            p.itemId.clear();
            if (EffAbility(p) == "unburden") p.unburdenActive = true;
        };
        const int maxHp = p.stats[StatHp];
        const std::string item = p.itemId;
        if (item == "sitrusberry") {
            if (p.hp <= maxHp / 2 && canEat(true)) {
                consume();
                int amount = BaseMaxHp(p) / 4;
                if (amount < 1) amount = 1;
                HealMon(s, amount, "sitrusberry");
            }
        } else if (item == "oranberry") {
            if (p.hp <= maxHp / 2 && canEat(true)) {
                consume();
                HealMon(s, 10, "oranberry");
            }
        } else if (item == "aguavberry" || item == "wikiberry" || item == "magoberry" || item == "figyberry" || item == "iapapaberry") {
            if (p.hp <= maxHp / 4 && canEat(true)) {
                consume();
                int amount = BaseMaxHp(p) / 3;
                if (amount < 1) amount = 1;
                HealMon(s, amount, item);
                const char* minusStat = item == "aguavberry" ? "spd" : item == "wikiberry" ? "spa"
                                      : item == "magoberry" ? "spe" : item == "figyberry" ? "atk" : "def";
                const NatureData* nat = data.Nature(p.natureId);
                if (nat && nat->minus == minusStat) ApplyVolatileConfusion(s);
            }
        } else if (item == "liechiberry" || item == "ganlonberry" || item == "salacberry" ||
                   item == "petayaberry" || item == "apicotberry") {
            if (p.hp <= maxHp / 4 && canEat(false)) {
                consume();
                const char* stat = item == "liechiberry" ? "atk" : item == "ganlonberry" ? "def"
                                 : item == "salacberry" ? "spe" : item == "petayaberry" ? "spa" : "spd";
                std::map<std::string, int> b;
                b[stat] = 1;
                ApplyBoosts(s, b, item, s);
            }
        } else if (item == "lansatberry") {
            if (p.hp <= maxHp / 4 && canEat(false)) {
                consume();
                p.focusEnergy = true;
            }
        } else if (item == "starfberry") {
            if (p.hp <= maxHp / 4 && canEat(false)) {
                consume();
                std::vector<int> stats;
                for (int si = StatAtk; si <= StatSpe; ++si) {
                    if (p.boosts[si] < 6) stats.push_back(si);
                }
                if (!stats.empty()) {
                    const int pick = stats[static_cast<size_t>(rng.Random(static_cast<int>(stats.size())))];
                    std::map<std::string, int> b;
                    b[StatName(pick)] = 2;
                    ApplyBoosts(s, b, item, s);
                }
            }
        } else if (item == "cheriberry" || item == "chestoberry" || item == "pechaberry" ||
                   item == "rawstberry" || item == "aspearberry") {
            const Status want = item == "cheriberry" ? Status::Paralysis : item == "chestoberry" ? Status::Sleep
                              : item == "rawstberry" ? Status::Burn : item == "aspearberry" ? Status::Freeze : Status::Poison;
            const bool match = (item == "pechaberry")
                ? (p.status == Status::Poison || p.status == Status::BadlyPoisoned)
                : (p.status == want);
            if (match && canEat(false)) {
                const Status old = p.status;
                consume();
                p.status = Status::None;
                p.statusCounter = 0;
                Event sc;
                sc.type = EventType::StatusCured;
                sc.side = side;
                sc.slot = slot;
                sc.status = old;
                sc.text = item;
                Emit(sc);
            }
        } else if (item == "persimberry") {
            if (p.confused && canEat(false)) {
                consume();
                p.confused = false;
                p.confusionTime = 0;
                Event sc;
                sc.type = EventType::StatusCured;
                sc.side = side;
                sc.slot = slot;
                sc.status = Status::None;
                sc.text = "persimberry";
                Emit(sc);
            }
        } else if (item == "leppaberry") {
            if (p.hp <= 0) continue;
            int zeroSlot = -1;
            for (int i = 0; i < 4; ++i) {
                if (!p.moveIds[i].empty() && p.pp[i] == 0) { zeroSlot = i; break; }
            }
            if (zeroSlot >= 0 && canEat(false)) {
                consume();
                const int maxpp = data.Move(p.moveIds[zeroSlot]).pp;
                p.pp[zeroSlot] = std::min(p.pp[zeroSlot] + 10, maxpp);
            }
        }
    }
}

bool Battle::ApplyWhiteHerb(int side) { return ApplyWhiteHerb(SlotRef{side, 0}); }

bool Battle::ApplyWhiteHerb(SlotRef s) {
    BattlePokemon* pp = MutableMonPtr(s);
    if (!pp) return false;
    BattlePokemon& p = *pp;
    if (p.fainted || !ItemActive(p) || p.itemId != "whiteherb") return false;
    bool any = false;
    for (int i = StatAtk; i < BoostCount; ++i) {
        if (p.boosts[i] < 0) any = true;
    }
    if (!any) return false;
    p.itemId.clear();
    if (EffAbility(p) == "unburden") p.unburdenActive = true;
    for (int i = StatAtk; i < BoostCount; ++i) {
        if (p.boosts[i] < 0) {
            const int before = p.boosts[i];
            p.boosts[i] = 0;
            Event e;
            e.type = EventType::Boost;
            e.side = s.side;
            e.slot = s.slot;
            e.otherSide = s.side;
            e.otherSlot = s.slot;
            e.moveId = "whiteherb";
            e.stat = StatName(i);
            e.value = -before;
            Emit(e);
        }
    }
    return true;
}

bool Battle::ApplyMirrorHerb(int side) { return ApplyMirrorHerb(SlotRef{side, 0}); }

bool Battle::ApplyMirrorHerb(SlotRef s) {
    BattlePokemon* pp = MutableMonPtr(s);
    if (!pp) return false;
    BattlePokemon& p = *pp;
    if (p.fainted || !ItemActive(p) || p.itemId != "mirrorherb" || !p.mirrorHerbReady) return false;
    std::map<std::string, int> b;
    for (int i = StatAtk; i < BoostCount; ++i) {
        if (p.mirrorHerbBoosts[i] != 0) b[StatName(i)] = p.mirrorHerbBoosts[i];
    }
    p.itemId.clear();
    if (EffAbility(p) == "unburden") p.unburdenActive = true;
    p.mirrorHerbReady = false;
    for (int i = 0; i < BoostCount; ++i) p.mirrorHerbBoosts[i] = 0;
    if (!b.empty()) ApplyBoosts(s, b, "mirrorherb", s);
    return true;
}

void Battle::ApplySwitchInItems() {
    if (winner >= 0) return;
    const std::vector<SlotRef> order = SpeedOrder(ActiveSlots(false), format != cc::Format::Singles);
    for (const SlotRef& s : order) ApplyWhiteHerb(s);
    for (const SlotRef& s : order) {
        if (winner >= 0) break;
        ApplyMirrorHerb(s);
    }
    for (const SlotRef& s : order) {
        if (winner >= 0) break;
        ApplyOpportunist(s);
    }
}

void Battle::ApplyAfterMoveItems() {
    if (winner >= 0) return;
    const std::vector<SlotRef> order = SpeedOrder(ActiveSlots(false), format != cc::Format::Singles);
    for (const SlotRef& s : order) {
        const BattlePokemon* p = MonPtr(s);
        if (!p || p->fainted) continue;
        if (ItemActive(*p) && p->itemId == "whiteherb") ApplyWhiteHerb(s);
        else if (ItemActive(*p) && p->itemId == "mirrorherb") ApplyMirrorHerb(s);
    }
    for (const SlotRef& s : order) {
        if (winner >= 0) break;
        ApplyOpportunist(s);
    }
}

bool Battle::ConsumeUseItem(int side, const std::string& itemId, const std::map<std::string, int>& boosts) {
    return ConsumeUseItem(SlotRef{side, 0}, itemId, boosts);
}

bool Battle::ConsumeUseItem(SlotRef s, const std::string& itemId, const std::map<std::string, int>& boosts) {
    BattlePokemon* pp = MutableMonPtr(s);
    if (!pp) return false;
    BattlePokemon& p = *pp;
    if (p.fainted || p.hp <= 0 || !ItemActive(p) || p.itemId != itemId) return false;
    p.itemId.clear();
    if (EffAbility(p) == "unburden") p.unburdenActive = true;
    if (!boosts.empty()) ApplyBoosts(s, boosts, itemId, s);
    return true;
}

// M1l-d: dano real de un movimiento rival sobre el objetivo (gotAttacked + DamagingHit de Showdown).
// Alimenta lastDamagedBy (Metal Burst/Comeuppance), counter y mirrorcoat (2 x ultimo golpe, por golpe).
void Battle::RecordFoeDamage(int targetSide, const MoveData& mv, int dealt) {
    RecordFoeDamage(SlotRef{targetSide, 0}, mv, dealt);
}

void Battle::RecordFoeDamage(SlotRef target, const MoveData& mv, int dealt) {
    BattlePokemon* tp = MutableMonPtr(target);
    if (!tp) return;
    BattlePokemon& t = *tp;
    // Revision M1l-d: un golpe conectado con 0 de dano real (p. ej. Focus Sash a 1 PS) tambien cuenta como golpe
    // recibido (Showdown registra damageValue 0): Counter/Mirror Coat/Metal Burst/Comeuppance responden con 1.
    if (dealt < 0) dealt = 0;
    t.lastDamagedByDamage = dealt;
    t.lastDamagedByThisTurn = true;
    if (t.counterArmed && mv.category == "Physical") {
        t.counterDamage = 2 * dealt;
        t.counterHasTarget = true;
    }
    if (t.mirrorCoatArmed && mv.category == "Special") {
        t.mirrorCoatDamage = 2 * dealt;
        t.mirrorCoatHasTarget = true;
    }
}

// onStart/onRestart del volatil stockpile: +1 Def/SpD por capa y deuda de solo lo que realmente subio.
void Battle::AddStockpile(SlotRef target) {
    BattlePokemon* tp = MutableMonPtr(target);
    if (!tp) return;
    BattlePokemon& p = *tp;
    p.stockpileLayers = p.stockpileLayers == 0 ? 1 : p.stockpileLayers + 1;
    Event v;
    v.type = EventType::Volatile;
    v.side = target.side;
    v.slot = target.slot;
    v.value = p.stockpileLayers;
    v.text = "stockpile";
    Emit(v);
    const int curDef = p.boosts[StatDef];
    const int curSpd = p.boosts[StatSpd];
    std::map<std::string, int> b;
    b["def"] = 1;
    b["spd"] = 1;
    ApplyBoosts(target, b, "stockpile", target);
    if (p.boosts[StatDef] != curDef) p.stockpileDefDebt--;
    if (p.boosts[StatSpd] != curSpd) p.stockpileSpdDebt--;
}

// onEnd de stockpile (Spit Up/Swallow o fin): deshace solo las subidas que aplico y emite el fin del volatil.
void Battle::RemoveStockpile(SlotRef target, const std::string& moveId) {
    BattlePokemon* tp = MutableMonPtr(target);
    if (!tp) return;
    BattlePokemon& p = *tp;
    if (p.stockpileLayers <= 0) return;
    if (p.stockpileDefDebt != 0 || p.stockpileSpdDebt != 0) {
        std::map<std::string, int> b;
        if (p.stockpileDefDebt != 0) b["def"] = p.stockpileDefDebt;
        if (p.stockpileSpdDebt != 0) b["spd"] = p.stockpileSpdDebt;
        ApplyBoosts(target, b, "stockpile", target);
    }
    p.stockpileLayers = 0;
    p.stockpileDefDebt = 0;
    p.stockpileSpdDebt = 0;
    Event v;
    v.type = EventType::Volatile;
    v.side = target.side;
    v.slot = target.slot;
    v.value = 0;
    v.moveId = moveId;
    v.text = "stockpile";
    Emit(v);
}

// Fling de baya: singleEvent("Eat") del objeto sobre el objetivo (Sitrus/Lum/Oran modeladas; resto documentado).
void Battle::EatFlingBerry(int targetSide, int sourceSide, const std::string& itemId) {
    EatFlingBerry(SlotRef{targetSide, 0}, SlotRef{sourceSide, 0}, itemId);
}

void Battle::EatFlingBerry(SlotRef target, SlotRef source, const std::string& itemId) {
    BattlePokemon* tp = MutableMonPtr(target);
    if (!tp) return;
    BattlePokemon& t = *tp;
    if (t.fainted || t.hp <= 0) return;
    if (itemId == "sitrusberry") {
        // Revision M1l-d: baseMaxhp (sin el x2 de Dynamax) como Sitrus Berry.onEat de Showdown.
        const int baseMax = t.baseMaxHp > 0 ? t.baseMaxHp : t.stats[StatHp];
        int amount = baseMax / 4;
        if (amount < 1) amount = 1;
        HealMon(target, amount, "sitrusberry");
    } else if (itemId == "oranberry") {
        HealMon(target, 10, "oranberry");
    } else if (itemId == "lumberry") {
        if (t.status != Status::None) {
            const Status old = t.status;
            t.status = Status::None;
            t.statusCounter = 0;
            Event sc;
            sc.type = EventType::StatusCured;
            sc.side = target.side;
            sc.slot = target.slot;
            sc.otherSide = source.side;
            sc.otherSlot = source.slot;
            sc.status = old;
            sc.text = "lumberry";
            Emit(sc);
        }
        if (t.confused) {
            t.confused = false;
            t.confusionTime = 0;
            Event sc;
            sc.type = EventType::StatusCured;
            sc.side = target.side;
            sc.slot = target.slot;
            sc.otherSide = source.side;
            sc.otherSlot = source.slot;
            sc.status = Status::None;
            sc.text = "lumberry";
            Emit(sc);
        }
    }
}

void Battle::SyncTailwindFlags(int side) {
    if (side < 0 || side > 1 || team[side].empty()) return;
    for (int sl = 0; sl < activePerHalf; ++sl) {
        const int idx = active[side][sl];
        if (idx >= 0 && idx < static_cast<int>(team[side].size())) {
            team[side][idx].tailwind = sides[side].tailwindTurns > 0;
        }
    }
}

void Battle::ApplyHealReplacement(int side) { ApplyHealReplacement(SlotRef{side, 0}); }

void Battle::ApplyHealReplacement(SlotRef s) {
    if (s.side < 0 || s.side > 1) return;
    if (!sides[s.side].healreplacement) return;
    sides[s.side].healreplacement = false;
    auto& ord = slotConditionOrder[s.side][s.slot];
    ord.erase(std::remove(ord.begin(), ord.end(), std::string("healreplacement")), ord.end());
    BattlePokemon* pp = MutableMonPtr(s);
    if (!pp) return;
    BattlePokemon& p = *pp;
    if (p.fainted) return;
    if (p.hp >= p.stats[StatHp]) return;
    const int before = p.hp;
    p.hp = p.stats[StatHp];
    Event h;
    h.type = EventType::Heal;
    h.side = s.side;
    h.slot = s.slot;
    h.value = p.hp - before;
    h.text = "healreplacement";
    Emit(h);
}

bool Battle::RunMegaOrUltra(int side) { return RunMegaOrUltra(SlotRef{side, 0}); }

bool Battle::RunMegaOrUltra(SlotRef s) {
    if (s.side < 0 || s.side > 1) return false;
    BattlePokemon* pp = MutableMonPtr(s);
    if (!pp) return false;
    BattlePokemon& p = *pp;
    const int side = s.side;
    if (p.fainted || p.megaFormId.empty() || p.megad || p.primal) return false;
    if (p.megaFormId == "necrozmaultra") {
        if (!CanUltraBurst(side, s.slot)) return false;
    } else if (!CanMegaEvolve(side, s.slot)) {
        return false;
    }
    const std::string id = p.megaFormId;
    const SpeciesData& newSp = data.Species(id);
    const int oldMax = p.stats[StatHp];
    const int newBaseMax = CalcBattleStat(data, newSp, StatHp, p.level, p.iv[StatHp], p.ev[StatHp], p.natureId);
    for (int k = StatAtk; k < StatCount; ++k) {
        p.stats[k] = CalcBattleStat(data, newSp, k, p.level, p.iv[k], p.ev[k], p.natureId);
    }
    if (newBaseMax != oldMax) {
        p.hp = p.hp > 0 ? std::max(1, newBaseMax - (oldMax - p.hp)) : 0;
    }
    p.stats[StatHp] = newBaseMax;
    p.baseMaxHp = newBaseMax;
    p.speciesId = id;
    auto ait = newSp.abilityIds.find("0");
    if (ait == newSp.abilityIds.end() && !newSp.abilityIds.empty()) ait = newSp.abilityIds.begin();
    p.abilityId = ait == newSp.abilityIds.end() ? "" : ait->second;
    p.megad = true;
    megaUsed[side] = true;
    const bool ultra = (id == "necrozmaultra");
    Event fc;
    fc.type = EventType::FormeChange;
    fc.side = side;
    fc.slot = s.slot;
    fc.text = id;
    fc.value = ultra ? 1 : 0;
    Emit(fc);
    Event ev;
    ev.side = side;
    ev.slot = s.slot;
    ev.text = p.itemId;
    ev.moveId = id;
    ev.type = ultra ? EventType::UltraBurst : EventType::Mega;
    Emit(ev);
    ApplyEntryAbility(s);
    return true;
}

bool Battle::RunPrimalIfAny(int side) { return RunPrimalIfAny(SlotRef{side, 0}); }

bool Battle::RunPrimalIfAny(SlotRef s) {
    if (s.side < 0 || s.side > 1) return false;
    BattlePokemon* pp = MutableMonPtr(s);
    if (!pp) return false;
    BattlePokemon& p = *pp;
    const int side = s.side;
    if (p.fainted || p.primal) return false;
    std::string id;
    if (p.itemId == "redorb" && p.speciesId == "groudon") id = "groudonprimal";
    else if (p.itemId == "blueorb" && p.speciesId == "kyogre") id = "kyogreprimal";
    else return false;
    const SpeciesData& newSp = data.Species(id);
    const int oldMax = p.stats[StatHp];
    const int newBaseMax = CalcBattleStat(data, newSp, StatHp, p.level, p.iv[StatHp], p.ev[StatHp], p.natureId);
    for (int k = StatAtk; k < StatCount; ++k) {
        p.stats[k] = CalcBattleStat(data, newSp, k, p.level, p.iv[k], p.ev[k], p.natureId);
    }
    if (newBaseMax != oldMax) {
        p.hp = p.hp > 0 ? std::max(1, newBaseMax - (oldMax - p.hp)) : 0;
    }
    p.stats[StatHp] = newBaseMax;
    p.baseMaxHp = newBaseMax;
    p.speciesId = id;
    auto ait = newSp.abilityIds.find("0");
    if (ait == newSp.abilityIds.end() && !newSp.abilityIds.empty()) ait = newSp.abilityIds.begin();
    p.abilityId = ait == newSp.abilityIds.end() ? "" : ait->second;
    p.primal = true;
    Event fc;
    fc.type = EventType::FormeChange;
    fc.side = side;
    fc.slot = s.slot;
    fc.text = id;
    fc.value = 2;
    Emit(fc);
    Event ev;
    ev.type = EventType::Primal;
    ev.side = side;
    ev.slot = s.slot;
    ev.text = p.itemId;
    ev.moveId = id;
    Emit(ev);
    return true;
}

void Battle::StartDynamax(int side) { StartDynamax(SlotRef{side, 0}); }

void Battle::StartDynamax(SlotRef s) {
    if (s.side < 0 || s.side > 1) return;
    BattlePokemon* pp = MutableMonPtr(s);
    if (!pp) return;
    BattlePokemon& p = *pp;
    const int side = s.side;
    if (p.fainted || p.dynamaxed) return;
    if (p.baseMaxHp <= 0) p.baseMaxHp = p.stats[StatHp];
    const SpeciesData& sp = data.Species(p.speciesId);
    const bool shedinja = (sp.num == 292);
    if (!shedinja) {
        int lvl = p.dynamaxLevel;
        if (lvl < 0) lvl = 0;
        if (lvl > 10) lvl = 10;
        const long long ratio20 = 30 + lvl;
        const int oldMax = p.stats[StatHp];
        const int newMax = static_cast<int>((static_cast<long long>(oldMax) * ratio20) / 20);
        const int newHp = static_cast<int>((static_cast<long long>(p.hp) * ratio20) / 20);
        p.stats[StatHp] = newMax;
        p.hp = newHp > newMax ? newMax : newHp;
    }
    // Revision M1l-b: dynamax.onStart de Showdown elimina Torment (silencioso) y el sustituto antes de empezar.
    if (p.torment) {
        p.torment = false;
        Event tv;
        tv.type = EventType::Volatile;
        tv.side = side;
        tv.text = "torment";
        tv.value = 0;
        Emit(tv);
    }
    if (p.subHp >= 0) {
        p.subHp = -1;
        Event sv;
        sv.type = EventType::Volatile;
        sv.side = side;
        sv.text = "substitute";
        sv.value = 0;
        Emit(sv);
    }
    p.dynamaxed = true;
    p.dynamaxTurns = 0;
    dynamaxUsed[side] = true;
    p.choiceLockSlot = -1;
    Event st;
    st.type = EventType::DynamaxStart;
    st.side = side;
    st.slot = s.slot;
    st.text = CanGigantamax(side, s.slot) ? "gmax" : "";
    st.value = p.stats[StatHp];
    Emit(st);
    if (!shedinja) {
        Event h;
        h.type = EventType::Heal;
        h.side = side;
        h.slot = s.slot;
        h.value = p.hp;
        h.text = "dynamax";
        Emit(h);
    }
}

void Battle::EndDynamax(int side) { EndDynamax(SlotRef{side, 0}); }

void Battle::EndDynamax(SlotRef s) {
    if (s.side < 0 || s.side > 1) return;
    BattlePokemon* pp = MutableMonPtr(s);
    if (!pp) return;
    BattlePokemon& p = *pp;
    const int side = s.side;
    if (!p.dynamaxed) return;
    const SpeciesData& sp = data.Species(p.speciesId);
    const bool shedinja = (sp.num == 292);
    if (!shedinja) {
        const int oldMax = p.stats[StatHp];
        const int base = p.baseMaxHp > 0 ? p.baseMaxHp : oldMax;
        if (oldMax > 0) {
            p.hp = static_cast<int>((static_cast<long long>(p.hp) * base + oldMax - 1) / oldMax);
        }
        if (p.hp > base) p.hp = base;
        p.stats[StatHp] = base;
    }
    p.dynamaxed = false;
    p.dynamaxTurns = 0;
    p.choiceLockSlot = -1;
    Event e;
    e.type = EventType::DynamaxEnd;
    e.side = side;
    e.slot = s.slot;
    e.value = p.hp;
    Emit(e);
    if (!shedinja) {
        Event h;
        h.type = EventType::Heal;
        h.side = side;
        h.slot = s.slot;
        h.value = p.hp;
        h.text = "dynamaxend";
        Emit(h);
    }
}

bool Battle::RunTerastallize(int side, const std::string& typeId) { return RunTerastallize(SlotRef{side, 0}, typeId); }

bool Battle::RunTerastallize(SlotRef s, const std::string& typeId) {
    if (s.side < 0 || s.side > 1) return false;
    BattlePokemon* pp = MutableMonPtr(s);
    if (!pp) return false;
    BattlePokemon& p = *pp;
    const int side = s.side;
    if (!CanTerastallize(side, s.slot)) return false;
    std::string t = ToLowerLocal(typeId.empty() ? p.teraType : typeId);
    if (!IsValidTeraType(t)) return false;
    p.teraTypeActive = t;
    p.terastallized = true;
    teraUsed[side] = true;
    Event e;
    e.type = EventType::Terastallize;
    e.side = side;
    e.slot = s.slot;
    e.text = t;
    Emit(e);
    return true;
}

void Battle::RunZPower(int side, const ActiveMove& am) { RunZPower(SlotRef{side, 0}, am); }

void Battle::RunZPower(SlotRef s, const ActiveMove& am) {
    if (!am.isZStatus) return;
    BattlePokemon* pp = MutableMonPtr(s);
    if (!pp) return;
    BattlePokemon& p = *pp;
    if (p.fainted) return;
    const int side = s.side;
    const MoveData& mv = am.move;
    if (!mv.zMoveBoost.empty()) {
        ApplyBoosts(s, mv.zMoveBoost, mv.id, s);
        return;
    }
    if (mv.zMoveEffect.empty()) return;
    const std::string& ef = mv.zMoveEffect;
    if (ef == "heal") {
        HealMon(s, p.stats[StatHp], mv.id);
    } else if (ef == "healreplacement") {
        sides[side].healreplacement = true;
        // M1m: healreplacement es side condition (cura al primer entrante de cualquier ranura del lado); se anade al
        // orden de cada ranura para conservar el orden de insercion con Healing Wish/Lunar Dance.
        for (int sl = 0; sl < activePerHalf; ++sl) {
            auto& ord = slotConditionOrder[side][sl];
            if (std::find(ord.begin(), ord.end(), std::string("healreplacement")) == ord.end()) {
                ord.push_back("healreplacement");
            }
        }
        Event e;
        e.type = EventType::HealReplacement;
        e.side = side;
        e.slot = s.slot;
        e.moveId = mv.id;
        Emit(e);
    } else if (ef == "clearnegativeboost") {
        for (int i = StatAtk; i < BoostCount; ++i) {
            if (p.boosts[i] < 0) p.boosts[i] = 0;
        }
        Event e;
        e.type = EventType::ClearNegativeBoost;
        e.side = side;
        e.slot = s.slot;
        e.moveId = mv.id;
        Emit(e);
    } else if (ef == "redirect") {
        p.followMe = true;
        p.followMeOrder = 0;
        Event e;
        e.type = EventType::Activate;
        e.side = side;
        e.slot = s.slot;
        e.moveId = mv.id;
        e.text = "followme";
        Emit(e);
    } else if (ef == "crit2") {
        p.focusEnergy = true;
        Event e;
        e.type = EventType::Activate;
        e.side = side;
        e.slot = s.slot;
        e.moveId = mv.id;
        e.text = "focusenergy";
        Emit(e);
    } else if (ef == "curse") {
        if (HasCurrentType(data, p, "ghost")) {
            HealMon(s, p.stats[StatHp], mv.id);
        } else {
            std::map<std::string, int> b;
            b["atk"] = 1;
            ApplyBoosts(s, b, mv.id, s);
        }
    }
}

ActiveMove Battle::BuildActiveMove(int side, const Choice& c, int moveIndex) const {
    return BuildActiveMove(side, 0, c, moveIndex);
}

ActiveMove Battle::BuildActiveMove(int side, int slot, const Choice& c, int moveIndex) const {
    ActiveMove am;
    const BattlePokemon& p = team[side][active[side][slot]];
    const MoveData& base = data.Move(p.moveIds[moveIndex]);
    am.baseMoveId = base.id;
    if (c.zmove) {
        const ZMoveInfo zi = GetZMove(side, moveIndex, slot);
        if (zi.valid) {
            if (zi.isSpecific) {
                am.move = data.Move(zi.moveId);
                am.move.hasAccuracy = false;
                am.isZ = true;
                am.isSpecificZ = true;
                am.isZOrMaxPowered = true;
                am.actionPriority = 0;
                if (am.move.id == "lightthatburnsthesky" && StagedStat(p, StatAtk) > StagedStat(p, StatSpa)) {
                    am.move.category = "Physical";
                }
                if (am.move.id == "lightthatburnsthesky" || am.move.id == "menacingmoonrazemaelstrom" ||
                    am.move.id == "searingsunrazesmash") {
                    am.ignoreAbility = true;
                }
            } else if (zi.isStatus) {
                am.move = base;
                am.isZ = true;
                am.isZStatus = true;
                am.isZOrMaxPowered = true;
                am.actionPriority = zi.actionPriority;
            } else {
                am.move = data.Move(zi.moveId);
                am.move.category = base.category;
                am.move.basePower = zi.basePower;
                am.move.priority = base.priority;
                am.move.hasAccuracy = false;
                am.move.accuracy = 0;
                am.move.target = "normal";
                am.isZ = true;
                am.isZOrMaxPowered = true;
                am.actionPriority = 0;
            }
            return am;
        }
    }
    if (p.dynamaxed || c.dynamax) {
        const MaxMoveInfo mi = GetMaxMove(side, moveIndex, slot);
        if (mi.valid) {
            if (mi.isMaxGuard) {
                am.move = data.Move("maxguard");
                am.move.category = "Status";
                am.move.basePower = 0;
                am.move.priority = 4;
                am.move.target = "self";
                am.move.hasAccuracy = false;
                am.move.accuracy = 0;
                am.move.volatileStatus = "maxguard";
                am.move.stallingMove = true;
                am.move.protectFlag = false;
                am.isMax = true;
                am.isMaxGuard = true;
                am.isZOrMaxPowered = true;
                am.actionPriority = 4;
            } else {
                am.move = data.Move(mi.moveId);
                am.move.category = mi.category;
                am.move.basePower = mi.basePower;
                am.move.priority = base.priority;
                am.move.hasAccuracy = false;
                am.move.accuracy = 0;
                am.move.secondary = SecondaryData{};
                am.move.secondaries.clear();
                am.move.selfBoosts.clear();
                am.move.selfBoostBoosts.clear();
                am.move.boosts.clear();
                am.move.status.clear();
                am.move.volatileStatus.clear();
                am.move.sideCondition.clear();
                am.move.weather.clear();
                am.move.terrain.clear();
                am.move.drainNum = 0;
                am.move.recoilNum = 0;
                am.move.healNum = 0;
                am.move.fixedDamage = -1;
                am.move.defrost = false;
                am.move.thawsTarget = false;
                am.move.selfSwitch = false;
                am.move.breaksScreens = false;
                am.move.protectFlag = false;
                am.move.bypassSub = false;
                am.move.breaksProtect = false;
                am.move.stallingMove = false;
                am.move.contact = false;
                am.move.bullet = false;
                am.move.sound = false;
                am.move.punch = false;
                am.move.bite = false;
                am.move.pulse = false;
                am.move.slicing = false;
                am.move.powder = false;
                am.isMax = true;
                am.isGMax = mi.isGmax;
                am.isZOrMaxPowered = true;
                am.actionPriority = 0;
                if (am.move.id == "gmaxdrumsolo" || am.move.id == "gmaxfireball" || am.move.id == "gmaxhydrosnipe") {
                    am.ignoreAbility = true;
                }
            }
            return am;
        }
    }
    am.move = base;
    if (am.move.id == "terablast" && p.terastallized) {
        am.move.type = p.teraTypeActive;
        if (StagedStat(p, StatAtk) > StagedStat(p, StatSpa)) am.move.category = "Physical";
        if (p.teraTypeActive == "stellar") {
            am.move.basePower = 100;
            am.teraBlastStellarDrop = true;
        }
    }
    if (am.move.id == "terastarstorm" && p.speciesId == "terapagosstellar") {
        am.move.type = "stellar";
        am.move.target = "allAdjacentFoes";
        if (p.terastallized && StagedStat(p, StatAtk) > StagedStat(p, StatSpa)) am.move.category = "Physical";
    }
    // Sheer Force (onModifyMove): si el movimiento base tiene secundarias y no es hasSheerForceBoost, se borran
    // secondaries/self (selfBoostBoosts solo Clangorous Soulblaze) y se marca hasSheerForce (sheerForceActive).
    // El boost x1.3 se aplica si hasSheerForce o hasSheerForceBoost (am.sheerForce -> ctx.sheerForce).
    if (EffAbility(p) == "sheerforce" && (!am.move.secondaries.empty() || am.move.secondary.present) &&
        !IsSheerForceBoostMove(am.move.id)) {
        am.move.secondaries.clear();
        am.move.secondary = SecondaryData{};
        am.move.selfBoosts.clear();
        am.move.selfChance = -1;
        if (am.move.id == "clangoroussoulblaze") am.move.selfBoostBoosts.clear();
        am.move.sheerForceActive = true;
    }
    if (EffAbility(p) == "sheerforce" && (am.move.sheerForceActive || IsSheerForceBoostMove(am.move.id))) {
        am.sheerForce = true;
    }
    am.actionPriority = MovePriority(data, am.move, p, terrain);
    return am;
}

void Battle::ApplyMaxEffects(int side, const ActiveMove& am, int hitsDone) {
    ApplyMaxEffects(SlotRef{side, 0}, SlotRef{1 - side, 0}, am, hitsDone);
}

void Battle::ApplyMaxEffects(SlotRef user, SlotRef target, const ActiveMove& am, int hitsDone) {
    if (!am.isMax || am.isMaxGuard || hitsDone <= 0) return;
    BattlePokemon* ap = MutableMonPtr(user);
    BattlePokemon* dp = MutableMonPtr(target);
    if (!ap) return;
    BattlePokemon& att = *ap;
    const int side = user.side;
    if (!att.dynamaxed || att.fainted) return;
    const int foe = target.side;
    const bool hasDef = dp != nullptr;
    auto boostFoe = [&](const char* stat, int n) {
        if (hasDef && dp->fainted) return;
        if (!hasDef) return;
        std::map<std::string, int> b;
        b[stat] = n;
        ApplyBoosts(target, b, am.move.id, user);
    };
    auto boostSelf = [&](const char* stat, int n) {
        if (att.fainted) return;
        std::map<std::string, int> b;
        b[stat] = n;
        ApplyBoosts(user, b, am.move.id, user);
    };
    auto statusFoe = [&](Status st) {
        if (!hasDef || dp->fainted) return;
        ApplyStatus(target, st, true);
    };
    const std::string& id = am.move.id;
    if (id == "maxstrike") boostFoe("spe", -1);
    else if (id == "maxflare") SetWeather(Weather::Sun, 5, side, id);
    else if (id == "maxgeyser") SetWeather(Weather::Rain, 5, side, id);
    else if (id == "maxrockfall") SetWeather(Weather::Sand, 5, side, id);
    else if (id == "maxhailstorm") SetWeather(Weather::Hail, 5, side, id);
    else if (id == "maxlightning") SetTerrain(Terrain::Electric, 5, side, id);
    else if (id == "maxmindstorm") SetTerrain(Terrain::Psychic, 5, side, id);
    else if (id == "maxovergrowth") SetTerrain(Terrain::Grassy, 5, side, id);
    else if (id == "maxstarfall") SetTerrain(Terrain::Misty, 5, side, id);
    else if (id == "maxknuckle") boostSelf("atk", 1);
    else if (id == "maxooze") boostSelf("spa", 1);
    else if (id == "maxsteelspike") boostSelf("def", 1);
    else if (id == "maxquake") boostSelf("spd", 1);
    else if (id == "maxairstream") boostSelf("spe", 1);
    else if (id == "maxflutterby") boostFoe("spa", -1);
    else if (id == "maxphantasm") boostFoe("def", -1);
    else if (id == "maxdarkness") boostFoe("spd", -1);
    else if (id == "maxwyrmwind") boostFoe("atk", -1);
    else if (id == "gmaxwildfire" || id == "gmaxvinelash" || id == "gmaxcannonade" || id == "gmaxvolcalith") {
        ApplySideCondition(foe, id, user, id);
    } else if (id == "gmaxstonesurge") {
        ApplySideCondition(foe, "stealthrock", user, id);
    } else if (id == "gmaxsteelsurge") {
        ApplySideCondition(foe, "gmaxsteelsurge", user, id);
    } else if (id == "gmaxwindrage") {
        RemoveScreens(foe, id);
        RemoveAllHazards(foe, id);
        RemoveAllHazards(side, id);
        ClearTerrain(id);
    } else if (id == "gmaxmalodor") statusFoe(Status::Poison);
    else if (id == "gmaxvoltcrash") statusFoe(Status::Paralysis);
    else if (id == "gmaxbefuddle") {
        const int r = rng.Random(3);
        statusFoe(r == 0 ? Status::Sleep : (r == 1 ? Status::Paralysis : Status::Poison));
    } else if (id == "gmaxstunshock") {
        const int r = rng.Random(2);
        statusFoe(r == 0 ? Status::Paralysis : Status::Poison);
    } else if (id == "gmaxchistrike") {
        if (att.gmaxChiStrikeLayers < 3) att.gmaxChiStrikeLayers++;
    } else if (id == "gmaxfinale") {
        const int amount = BaseMaxHp(att) / 6;
        if (amount > 0) HealMon(user, amount, id);
    } else if (id == "gmaxfoamburst") boostFoe("spe", -2);
    else if (id == "gmaxtartness") boostFoe("evasion", -1);
    else if (id == "gmaxsweetness") {
        for (BattlePokemon& ally : team[side]) {
            if (ally.status == Status::None) continue;
            const Status old = ally.status;
            ally.status = Status::None;
            ally.statusCounter = 0;
            Event sc;
            sc.type = EventType::StatusCured;
            sc.side = side;
            sc.status = old;
            sc.moveId = id;
            Emit(sc);
        }
    } else if (id == "gmaxgoldrush" || id == "gmaxsmite") {
        if (hasDef && !dp->fainted) ApplyVolatileConfusion(target);
    } else if (id == "gmaxresonance") {
        ApplySideCondition(side, "auroraveil", user, id);
    } else if (id == "gmaxdepletion") {
        if (hasDef && !dp->fainted && !dp->lastMoveId.empty() && !dp->lastMoveWasZ) {
            const std::string targetMove = dp->lastMoveWasMax ? dp->lastMoveBaseId : dp->lastMoveId;
            for (int i = 0; i < 4; ++i) {
                if (dp->moveIds[i] == targetMove && dp->pp[i] > 0) {
                    int deduct = dp->pp[i] >= 2 ? 2 : dp->pp[i];
                    dp->pp[i] -= deduct;
                    Event a;
                    a.type = EventType::Activate;
                    a.side = foe;
                    a.slot = target.slot;
                    a.otherSide = side;
                    a.otherSlot = user.slot;
                    a.moveId = id;
                    a.text = targetMove;
                    a.value = deduct;
                    Emit(a);
                    break;
                }
            }
        }
    }
}

void Battle::ResolveActionSlot(SlotRef user, SlotRef target, int idx, const ActiveMove& amIn, bool called, const std::string& calledFrom) {
    if (winner >= 0) return;
    if (!user.Valid() || !target.Valid()) return;
    BattlePokemon* attPtr = MutableMonPtr(user);
    if (!attPtr || attPtr->fainted) return;
    BattlePokemon& att = *attPtr;
    if (idx < 0 || idx >= 4) return;
    if (att.moveIds[idx].empty() && amIn.move.id.empty()) return;
    att.activeMoveActions++; // M1l-e: Showdown runMove incrementa al intentar moverse (antes de BeforeMove/PP/onTry)
    ActiveMove am = amIn;          // copia mutable (bypassProtect, etc.)
    MoveData& mv = am.move;
    const int side = user.side;
    const int slot = user.slot;
    // M1l-d multi: Counter/Mirror Coat/Metal Burst/Comeuppance se dirigen al ultimo rival que hizo dano real.
    if ((am.move.id == "counter" || am.move.id == "mirrorcoat" || am.move.id == "metalburst" || am.move.id == "comeuppance") &&
        att.lastFoeAttackerSide >= 0 && att.lastFoeAttackerSlot >= 0) {
        SlotRef lastAtk{att.lastFoeAttackerSide, att.lastFoeAttackerSlot};
        const BattlePokemon* lp = MonPtr(lastAtk);
        if (lp && !lp->fainted && lp->hp > 0) target = lastAtk;
    }
    const int foe = target.side;
    const int foeSlot = target.slot;
    BattlePokemon& def = MonAt(target);
    SetEmitContext(user, target);
    actionSelfSwitch = false;
    actionSelfSwitchSide = -1;
    actionSelfSwitchSlot = 0;
    int moveSlotIdx = idx;
    // M1l-b: OverrideAction de Encore (Showdown runMove, antes de BeforeMove): si el Pokemon tiene Encore activo y
    // el movimiento elegido no es el forzado, se usa el forzado y se gasta SU PP (no el del elegido). Como en
    // Showdown no aplica cuando la accion elegida es un Z-movimiento o un Max Move (!zMove && !maxMove).
    if (!called && !am.isZ && !am.isMax && att.encoreTurns > 0 && !att.encoreMoveId.empty() && mv.id != att.encoreMoveId) {
        for (int i = 0; i < 4; ++i) {
            if (att.moveIds[i] == att.encoreMoveId) {
                moveSlotIdx = i;
                Choice forced;
                forced.kind = ChoiceKind::Move;
                forced.index = i;
                am = BuildActiveMove(side, slot, forced, i);
                break;
            }
        }
    }

    bool presentHeal = false;
    std::string flingBerryItem;
    bool flingWhiteHerb = false;
    bool flingFlinchSecondary = false; // Fling de King's Rock/Razor Fang: flinch 100% propio (no dedupe con el objeto)
    // Se intenta un movimiento: hasta que acierte/obre efecto cuenta como fallo (moveThisTurnResult = false).
    turnMoveResult[side][slot] = 2;
    // M1l-b: quitar destinybond (onBeforeMovePriority -1 / onMoveAborted de Showdown; silencioso en protocolo, traza
    // Volatile). Se llama en cualquier aborto de BeforeMove y al empezar un movimiento distinto de Destiny Bond.
    auto clearDestinyBond = [&]() {
        if (!att.destinyBond) return;
        att.destinyBond = false;
        if (att.hp > 0 && !att.fainted) {
            Event v;
            v.type = EventType::Volatile;
            v.side = side;
            v.slot = slot;
            v.otherSide = foe;
            v.otherSlot = foeSlot;
            v.moveId = mv.id;
            v.text = "destinybond";
            v.value = 0;
            Emit(v);
        }
    };
    // Solo los movimientos que necesitan un objetivo rival vivo fallan "sin objetivo". Los de campo/lado/propios
    // (target all como Sunny Day, foeSide como Stealth Rock, self, allies...) siguen funcionando aunque el rival
    // haya caido antes en el turno (sonda de paridad: Sunny Day del lento se resuelve tras caer el rapido).
    // El fallo [notarget] se comprueba mas abajo, despues de BeforeMove/beforeMoveCallback/PP/MoveUsed/ModifyMove
    // (Magnitude/Present)/Z-Power/selfdestruct always, como en useMoveInner de Showdown (M1l-d: autodestruccion rival).
    const bool curseSelf = (mv.id == "curse" && !HasCurrentType(data, att, "ghost")); // onModifyMove: target self
    const bool needsFoeTarget = !curseSelf &&
                                !(mv.target == "self" || mv.target == "allies" || mv.target == "allyTeam" ||
                                  mv.target == "adjacentAllyOrSelf" || mv.target == "all" || mv.target == "foeSide" ||
                                  mv.target == "allySide");
    auto emitCured = [&](SlotRef who, Status st, const std::string& moveId) {
        Event e;
        e.type = EventType::StatusCured;
        e.side = who.side;
        e.slot = who.slot;
        e.status = st;
        e.moveId = moveId;
        Emit(e);
    };
    auto emitFailed = [&](const std::string& text) {
        Event e;
        e.type = EventType::Failed;
        e.side = side;
        e.slot = slot;
        e.otherSide = foe;
        e.otherSlot = foeSlot;
        e.moveId = mv.id;
        e.text = text;
        Emit(e);
    };
    // AfterMoveSecondary (Showdown): Kee Berry (golpe fisico) y Maranga Berry (golpe especial) del objetivo,
    // una sola vez por movimiento y antes de AfterMoveSecondarySelf (Vidafera/Shell Bell/Throat Spray).
    auto tryKeeMaranga = [&](SlotRef ts) {
        BattlePokemon* tp = MutableMonPtr(ts);
        if (!tp) return;
        BattlePokemon& t = *tp;
        bool unnerved = false;
        for (const SlotRef& f : ActiveSlots(false)) {
            if (f.side == ts.side) continue;
            if (EffAbility(MonAt(f)) == "unnerve") { unnerved = true; break; }
        }
        if (t.fainted || t.hp <= 0 || !ItemActive(t) || unnerved) return;
        auto eaten = [&]() {
            t.itemId.clear();
            if (EffAbility(t) == "unburden") t.unburdenActive = true;
        };
        if (t.itemId == "keeberry" && mv.category == "Physical") {
            if (mv.id == "present" && mv.healNum > 0) return;
            eaten();
            std::map<std::string, int> b;
            b["def"] = 1;
            ApplyBoosts(ts, b, "keeberry", ts);
        } else if (t.itemId == "marangaberry" && mv.category == "Special") {
            eaten();
            std::map<std::string, int> b;
            b["spd"] = 1;
            ApplyBoosts(ts, b, "marangaberry", ts);
        }
    };

    // --- Antes de moverse, en prioridad Showdown: Chilly Reception prepare (onBeforeMovePriority 100) ->
    // sueno/congelacion (10) -> flinch (8) -> disable (7) -> taunt (5) -> imprison (4) -> confusion (3) ->
    // paralisis (1) -> destinybond (-1) -> beforeMoveCallback (Focus Punch) ---
    // Los movimientos llamados por Sleep Talk (useMove de Showdown) no pasan por BeforeMove.
    if (!called && mv.id == "chillyreception" && att.chillyPrepare) {
        // M1l-e: -prepare user Chilly Reception [premajor] (priorityChargeCallback + onBeforeMovePriority 100 de
        // Showdown): se emite antes incluso que slp/frz/flinch/paralisis.
        Event e;
        e.type = EventType::Prepare;
        e.side = side;
        e.moveId = mv.id;
        e.text = "chillyreception";
        e.value = 1;
        Emit(e);
    }
    if (!called) {
    if (att.status == Status::Sleep) {
        // Early Bird resta 2 al contador de sueno por turno en vez de 1: si llega a <= 0 se cura y actua.
        att.statusCounter -= (EffAbility(att) == "earlybird") ? 2 : 1;
        if (att.statusCounter > 0) {
            clearDestinyBond(); // MoveAborted
            emitFailed("asleep");
            // sleepUsable (Sleep Talk, Snore): tras el cant slp el movimiento sigue (Showdown onBeforeMove del slp
            // devuelve undefined; el onTry del movimiento comprueba que sigue dormido).
            if (!mv.sleepUsable) return;
        } else {
            att.statusCounter = 0;
            att.status = Status::None; // se despierta y actua este turno
            emitCured(user, Status::Sleep, "");
        }

    }
    if (att.status == Status::Freeze) {
        // Un movimiento con flags.defrost (Scald, Rueda Fuego...) siempre puede usarse y descongela; si no, 20 %.
        if (mv.defrost || rng.RandomChance(1, 5)) {
            att.status = Status::None;
            emitCured(user, Status::Freeze, "");
        } else {
            clearDestinyBond(); // MoveAborted
            emitFailed("frozen");
            return;
        }
    }
    // Truant (onBeforeMovePriority 9): alterna un turno de movimiento y uno de descanso (cant ability: Truant).
    if (EffAbility(att) == "truant") {
        if (att.truantSkip) {
            att.truantSkip = false;
            Event e;
            e.type = EventType::Failed;
            e.side = side;
            e.moveId = mv.id;
            e.text = "truant";
            Emit(e);
            return;
        }
        att.truantSkip = true;
    }
    if (att.flinch) {
        att.flinch = false;
        clearDestinyBond(); // MoveAborted
        emitFailed("flinch");
        // Steadfast (onFlinch): al no poder moverse por flinch sube Velocidad +1.
        if (EffAbility(att) == "steadfast") {
            std::map<std::string, int> b;
            b["spe"] = 1;
            ApplyBoosts(user, b, "", user);
        }
        return;
    }
    // M1l-b: BeforeMove de Showdown (prioridades 7/5/4): Disable, Taunt e Imprison comprueban el movimiento efectivo
    // (ya resuelto Encore); abortan sin tiradas, sin gastar PP y sin llegar a MoveUsed. Como en Showdown, Z-status
    // (isZ && isZOrMaxPowered) se salta Disable/Taunt, y los Z/Max powered se saltan Imprison.
    if (!(am.isZ && am.isZOrMaxPowered) && att.disableTurns > 0 && mv.id == att.disableMoveId) {
        clearDestinyBond();
        emitFailed("disable");
        return;
    }
    if (!(am.isZ && am.isZOrMaxPowered) && att.tauntTurns > 0 && mv.category == "Status" && mv.id != "mefirst") {
        clearDestinyBond();
        emitFailed("taunt");
        return;
    }
    if (!am.isZOrMaxPowered && mv.id != "struggle") {
        bool knows = false;
        for (const SlotRef& fs : ActiveSlots(false)) {
            if (fs.side == side) continue;
            const BattlePokemon* fp = MonPtr(fs);
            if (!fp || fp->fainted || !fp->imprison) continue;
            for (const std::string& id : fp->moveIds) {
                if (id == mv.id) {
                    knows = true;
                    break;
                }
            }
            if (knows) break;
        }
        if (knows) {
            clearDestinyBond();
            emitFailed("imprison");
            return;
        }
    }
    if (att.confused) {
        att.confusionTime--;
        if (att.confusionTime <= 0) {
            att.confused = false;
            att.confusionTime = 0; // se le pasa y actua
        } else if (rng.Random(100) < 33) {
            // Se golpea a si mismo (Showdown getConfusionDamage): 40 BP fisico, sin STAB, tipo, critico ni quemadura.
            const int roll = rng.Random(16);
            int cdamg = CalcConfusionDamage(data, att, roll);
            // Banda Focus (onDamage con effectType Move): tira Random(10) y puede salvar con 1 PS (Klutz la anula).
            if (ItemActive(att) && att.itemId == "focusband") {
                const int fb = rng.Random(10);
                if (fb == 0 && cdamg >= att.hp) cdamg = att.hp - 1;
            }
            att.hp -= cdamg;
            if (att.hp < 0) att.hp = 0;
            Event cd;
            cd.type = EventType::Damage;
            cd.side = side;
            cd.slot = slot;
            cd.otherSide = side;
            cd.otherSlot = slot;
            cd.moveId = "confusion";
            cd.value = cdamg;
            Emit(cd);
            att.hurtThisTurn = true; // el autogolpe cuenta para Assurance
            RunUpdate(); // Update de Showdown tras el autogolpe de confusion
            if (att.hp == 0) {
                NoteFaint(side);
                att.fainted = true;
                Event f;
                f.type = EventType::Faint;
                f.side = side;
                f.slot = slot;
                Emit(f);
                OnAnyFaint(side);
                CheckWinner();
            }
            clearDestinyBond(); // MoveAborted (onMoveAborted de destinybond)
            return;
        }
    }
    // Paralisis: 25 % de no atacar (random(4) < 1, como Showdown)
    if (att.status == Status::Paralysis && rng.RandomChance(1, 4)) {
        clearDestinyBond(); // MoveAborted
        emitFailed("fullyparalyzed");
        return;
    }
    } // !called (BeforeMove)

    // Showdown: PP, moveUsed (lastMove), Choice y Metronome de objeto solo en el uso normal (runMove); los
    // llamados por Sleep Talk (useMove) no gastan PP, no fijan lastMove/choicelock ni cuentan para Metronome.
    if (!called) {
    // M1l-b: Destiny Bond (onBeforeMovePriority -1): si el usuario va a usar otro movimiento, se retira (silencioso).
    // Si BeforeMove aborta antes, se retira igualmente (onMoveAborted); solo sobrevive al intento de reusar Destiny Bond.
    // M1l-b: Destiny Bond (onBeforeMovePriority -1): si el usuario va a usar otro movimiento, se retira (silencioso).
    // Si BeforeMove aborta antes, se retira igualmente (onMoveAborted); solo sobrevive al intento de reusar Destiny Bond.
    if (att.destinyBond && mv.id != "destinybond") clearDestinyBond();
    // M1l-e: beforeMoveCallback de Focus Punch (Showdown runMove: va ANTES de descontar PP): si recibio dano de un
    // movimiento rival mientras preparaba, pierde el foco, no mueve y NO gasta PP (fallo para Stomping Tantrum).
    if (!resolvingExternal && mv.id == "focuspunch" && att.focusPunch && att.focusPunchLost) {
        emitFailed("focuspunch");
        return;
    }
    if (!resolvingExternal) {
    if (att.pp[moveSlotIdx] <= 0) {
        emitFailed("nop");
        return;
    }
    att.pp[moveSlotIdx]--;
    // Pressure (onDeductPP): si el movimiento apunta a un rival vivo con Pressure, cuesta 1 PP extra (tope 0).
    if (OnTryHitTargetsFoe(mv.target) && foe != side && !def.fainted && EffAbility(def) == "pressure" && att.pp[moveSlotIdx] > 0) {
        att.pp[moveSlotIdx]--;
    }
    // Objetos Choice (Klutz los anula) y Gorilla Tactics: se bloquea la ranura usada (se limpia al cambiar).
    // Mientras el usuario esta Dynamaxed el lock de Choice se ignora y no se fija; Z/Max no usan lock de Choice.
    if ((!att.dynamaxed && !am.isZ && !am.isMax &&
         (ItemActive(att) && (att.itemId == "choiceband" || att.itemId == "choicespecs" || att.itemId == "choicescarf"))) ||
        EffAbility(att) == "gorillatactics") {
        att.choiceLockSlot = moveSlotIdx;
    }
    // M1k: ultimo movimiento intentado (para G-Max Depletion; se limpia al cambiar). moveUsed de Showdown: lastMove
    // se fija al gastar PP, aunque luego falle (base de Encore/Disable/Torment en M1l-b).
    att.lastMoveId = am.move.id;
    att.lastMoveBaseId = am.baseMoveId;
    att.lastMoveWasZ = am.isZ;
    att.lastMoveWasMax = am.isMax;
    // Objeto Metronome (volatil metronome, onTryMove prioridad -2): mismo movimiento que el turno anterior y con
    // exito -> incrementa el contador; si no, vuelve a 0. Se pierde al cambiar (SwitchIn); Klutz lo anula.
    if (ItemActive(att) && att.itemId == "metronome") {
        // Showdown: lastMove === move.id && moveLastTurnResult (truthy): un bloqueo por escudo deja NOT_FAIL
        // (null) y reinicia el contador, igual que un fallo.
        if (att.metronomeLastMove == mv.id && att.lastTurnMoveSucceeded) att.metronomeCount++;
        else att.metronomeCount = 0;
        att.metronomeLastMove = mv.id;
    } else {
        att.metronomeLastMove.clear();
        att.metronomeCount = 0;
    }
    } // !resolvingExternal
    } // !called (PP/Choice/Metronome)
    // onModifyMove de Magnitude: Random(100) antes de precision (tambien si luego falla o es inmune).
    int magnitudeBp = 0;
    if (mv.id == "magnitude") {
        const int i = rng.Random(100);
        if (i < 5) magnitudeBp = 10;
        else if (i < 15) magnitudeBp = 30;
        else if (i < 35) magnitudeBp = 50;
        else if (i < 65) magnitudeBp = 70;
        else if (i < 85) magnitudeBp = 90;
        else if (i < 95) magnitudeBp = 110;
        else magnitudeBp = 150;
    }
    // onModifyMove de Present: Random(10) siempre, antes de MoveUsed/precision. <2 cura 1/4 al objetivo (sin BP);
    // <6 40 BP; <9 80 BP; si no 120 BP.
    if (mv.id == "present") {
        const int r = rng.Random(10);
        if (r < 2) {
            presentHeal = true;
            mv.healNum = 1;
            mv.healDen = 4;
        } else if (r < 6) {
            mv.basePower = 40;
        } else if (r < 9) {
            mv.basePower = 80;
        } else {
            mv.basePower = 120;
        }
    }
    // Revision M1k: ModifyType comun (Terrain Pulse, Raging Bull, Natural Gift); en Max/G-Max ya se aplico en GetMaxMove.
    if (!am.isZ && !am.isMax) {
        mv.type = ModifiedMoveType(data, att, mv, terrain);
    }
    // onModifyMove de Sheer Force ya se aplico en BuildActiveMove (mv.secondaries/self borrados y
    // sheerForceActive marcado). sheerForceMove gobierna solo AfterMoveSecondary (Berserk/Anger Shell/Kee/Shell
    // Bell/Throat Spray/Life Orb); el boost x1.3 del dano va por am.sheerForce -> ctx.sheerForce.
    const bool sheerForceMove = mv.sheerForceActive && EffAbility(att) == "sheerforce";

    // --- M1k: Z (gasto del cupo del bando, evento -zpower antes de |move|) ---
    if (am.isZ) {
        zMoveUsed[side] = true;
        Event zp;
        zp.type = EventType::ZPower;
        zp.side = side;
        zp.slot = slot;
        zp.otherSide = foe;
        zp.otherSlot = foeSlot;
        zp.moveId = am.move.id;
        zp.text = am.baseMoveId;
        Emit(zp);
    }
    Event used;
    used.type = EventType::MoveUsed;
    used.side = side;
    used.slot = slot;
    used.otherSide = foe;
    used.otherSlot = foeSlot;
    used.moveId = am.move.id;
    if (called) used.text = calledFrom; // [from] move: Sleep Talk
    else if (am.isZ || am.isMax) used.text = am.baseMoveId;
    used.value = idx;
    Emit(used);
    if (am.isMax) {
        Event mm;
        mm.type = EventType::MaxMove;
        mm.side = side;
        mm.slot = slot;
        mm.otherSide = foe;
        mm.otherSlot = foeSlot;
        mm.moveId = am.move.id;
        mm.text = am.baseMoveId;
        mm.value = am.isGMax ? 1 : 0;
        Emit(mm);
    }
    // Z de estado: efectos de Z-Power (boost/heal/clearnegativeboost/crit2/redirect/healreplacement/curse)
    // ocurren despues de |move| y ANTES de PrepareHit/TryHit/precision (asi Z-Parting Shot contra Protect
    // deja healreplacement activo aunque el movimiento base sea bloqueado).
    if (am.isZStatus) RunZPower(user, am);

    const Weather moveWeather = EffectiveWeather();
    // M1k: climas extremos (onTryMovePriority 1): Desolate Land bloquea movimientos de Agua dañinos;
    // Primordial Sea bloquea los de Fuego dañinos (los de estado pasan). Air Lock/Cloud Nine los suprime.
    if ((moveWeather == Weather::DesolateLand && am.move.type == "water" && am.move.category != "Status") ||
        (moveWeather == Weather::PrimordialSea && am.move.type == "fire" && am.move.category != "Status")) {
        Event e;
        e.type = EventType::Failed;
        e.side = side;
        e.slot = slot;
        e.otherSide = foe;
        e.otherSlot = foeSlot;
        e.moveId = am.move.id;
        e.text = (moveWeather == Weather::DesolateLand) ? "desolateland" : "primordialsea";
        turnMoveResult[side][slot] = 3; // revision M1k: Showdown deja moveThisTurnResult = null (NOT_FAIL)
        Emit(e);
        return;
    }
    // Armor Tail / Dazzling / Queenly Majesty (onFoeTryMove): bloquean movimientos de prioridad efectiva > 0 del
    // rival que apuntan a cualquier rival adyacente (no solo al portador) en dobles/triples; sin RNG del movimiento
    // bloqueado; no afecta a foeSide/self.
    if (OnTryHitTargetsFoe(mv.target) && MovePriority(data, mv, att, terrain) > 0) {
        for (const SlotRef& ps : ActiveSlots(false)) {
            if (ps.side == side) continue;
            const BattlePokemon* q = MonPtr(ps);
            if (!q || q->fainted) continue;
            const std::string& ab = EffAbility(*q);
            if (ab == "armortail" || ab == "dazzling" || ab == "queenlymajesty") {
                Event e;
                e.type = EventType::Failed;
                e.side = side;
                e.slot = slot;
                e.otherSide = ps.side;
                e.otherSlot = ps.slot;
                e.moveId = mv.id;
                e.text = ab;
                Emit(e);
                return;
            }
        }
    }

    // onUseMoveMessage de Magnitude (despues de MoveUsed): -activate user move: Magnitude N.
    if (mv.id == "magnitude") {
        int mag = 10;
        switch (magnitudeBp) {
            case 10: mag = 4; break;
            case 30: mag = 5; break;
            case 50: mag = 6; break;
            case 70: mag = 7; break;
            case 90: mag = 8; break;
            case 110: mag = 9; break;
            default: mag = 10; break;
        }
        Event a;
        a.type = EventType::Activate;
        a.side = side;
        a.slot = slot;
        a.otherSide = foe;
        a.otherSlot = foeSlot;
        a.moveId = "magnitude";
        a.value = mag;
        a.text = "magnitude";
        Emit(a);
    }

    // Damp (onAnyTryMove): cancela Explosion/Self-Destruct/Misty Explosion/Mind Blown de cualquier activo (incluido
    // el propio portador) antes de selfdestruct/onTry/precision: el movimiento falla sin RNG y el usuario no cae.
    if (mv.selfdestruct == "always" || mv.id == "mindblown") {
        bool dampBlocked = false;
        for (const SlotRef& ds : ActiveSlots(false)) {
            const BattlePokemon* q = MonPtr(ds);
            if (q && !q->fainted && q->hp > 0 && EffAbility(*q) == "damp") { dampBlocked = true; break; }
        }
        if (dampBlocked) {
            emitFailed("damp");
            return;
        }
    }
    // selfdestruct: "always" (Explosion, Self-Destruct, Misty Explosion): el usuario cae aqui, antes de onTry,
    // inmunidad, precision y Protect; el movimiento sigue resolviendose aunque el usuario ya este debilitado.
    if (mv.selfdestruct == "always" && !att.fainted) {
        att.hp = 0;
        NoteFaint(side);
        att.fainted = true;
        Event f;
        f.type = EventType::Faint;
        f.side = side;
        f.slot = slot;
        Emit(f);
        OnAnyFaint(side);
    }

    // Sin objetivo rival vivo (el rival cayo antes de este movimiento: autodestruccion/Explosion/Final Gambit,
    // retroceso/Vidasfera/confusion o trampas al entrar por un pivote). Los BeforeMove/beforeMoveCallback, PP,
    // lastMove, ModifyMove (Magnitude/Present), Z-Power y selfdestruct always ya se resolvieron; aqui falla
    // [notarget] (fallido para Stomping Tantrum/Temper Flare).
    if (def.fainted && needsFoeTarget) {
        emitFailed("notarget");
        return;
    }

    // onTry de Showdown (antes de TryHit/inmunidades/precision, sin tiradas):
    // - Steel Roller falla si no hay ningun terreno activo.
    // - Aurora Veil falla si no hay nieve ni granizo.
    if (mv.id == "steelroller" && terrain == Terrain::None) {
        emitFailed("noterrain");
        return;
    }
    if (mv.id == "auroraveil" && EffectiveWeather() != Weather::Snow && EffectiveWeather() != Weather::Hail) {
        emitFailed("weather");
        return;
    }
    // M1l-c onTry (antes de TryHit/inmunidades/precision, sin tiradas):
    // - Rest: ya dormido falla; PS llenos -> fail heal; Insomnia/Vital Spirit -> fail con habilidad.
    // - Sleep Talk / Snore: requieren estar dormido; despierto fallan sin tiradas.
    if (mv.id == "rest") {
        if (att.status == Status::Sleep) {
            emitFailed("asleep");
            return;
        }
        if (att.hp >= att.stats[StatHp]) {
            emitFailed("heal");
            return;
        }
        if (EffAbility(att) == "insomnia") {
            emitFailed("insomnia");
            return;
        }
        if (EffAbility(att) == "vitalspirit") {
            emitFailed("vitalspirit");
            return;
        }
    }
    if ((mv.id == "sleeptalk" || mv.id == "snore") && att.status != Status::Sleep) {
        emitFailed("awake");
        return;
    }
    auto emitTryFail = [&](const char* text) {
        Event e;
        e.type = EventType::Failed;
        e.side = side;
        e.slot = slot;
        e.otherSide = foe;
        e.otherSlot = foeSlot;
        e.moveId = mv.id;
        e.text = text;
        Emit(e);
        return;
    };
    // onTry de M1l-d (antes de TryHit/inmunidades/precision, sin tiradas):
    // Counter/Mirror Coat requieren su volatil armado al inicio del turno y un golpe del rival del tipo adecuado;
    // Metal Burst/Comeuppance, dano rival este turno; Stockpile no pasa de 3 capas; Spit Up/Swallow exigen Stockpile.
    if (mv.id == "counter") {
        if (!att.counterArmed || !att.counterHasTarget) { emitTryFail("noeffect"); return; }
    } else if (mv.id == "mirrorcoat") {
        if (!att.mirrorCoatArmed || !att.mirrorCoatHasTarget) { emitTryFail("noeffect"); return; }
    } else if (mv.id == "metalburst" || mv.id == "comeuppance") {
        if (!att.lastDamagedByThisTurn) { emitTryFail("noeffect"); return; }
    } else if (mv.id == "stockpile") {
        if (att.stockpileLayers >= 3) { emitTryFail("noeffect"); return; }
    } else if (mv.id == "spitup" || mv.id == "swallow") {
        if (att.stockpileLayers <= 0) { emitTryFail("noeffect"); return; }
    }
    // onPrepareHit de Fling/Natural Gift (antes de TryHit/inmunidad de tipo/precision): exigen objeto con fling /
    // naturalGift. Fling fija BP y secundario/efeccion; Natural Gift fija BP y consume el objeto aqui mismo.
    if (mv.id == "fling") {
        const ItemData* item = FindItem(data, att.itemId);
        if (!ItemActive(att) || !item || !item->hasFling) { emitTryFail("noitem"); return; }
        mv.basePower = item->flingBasePower;
        if (item->isBerry) {
            flingBerryItem = item->id;
        } else if (!item->flingStatus.empty()) {
            SecondaryData sec;
            sec.chance = 100;
            sec.status = item->flingStatus;
            sec.present = true;
            mv.secondaries.push_back(sec);
        } else if (!item->flingVolatileStatus.empty()) {
            SecondaryData sec;
            sec.chance = 100;
            sec.volatileStatus = item->flingVolatileStatus;
            sec.present = true;
            mv.secondaries.push_back(sec);
            // Revision M1l-d: King's Rock/Razor Fang lanzados como Fling anaden su flinch 100% y ADEMAS el objeto
            // en mano anade su flinch 10% (dos Random(100) en Showdown, sin dedupe).
            if (item->flingVolatileStatus == "flinch") flingFlinchSecondary = true;
        } else if (item->id == "whiteherb") {
            flingWhiteHerb = true;
        }
        att.flingPending = true;
    } else if (mv.id == "naturalgift") {
        const ItemData* item = FindItem(data, att.itemId);
        if (!ItemActive(att) || !item || !item->hasNaturalGift) { emitTryFail("noitem"); return; }
        mv.basePower = item->naturalGiftBasePower;
        att.itemId.clear(); // setItem("") en onPrepareHit; no emite -enditem
        if (EffAbility(att) == "unburden") att.unburdenActive = true; // AfterUseItem de Natural Gift
    }
    // onAfterMove de Spit Up: consume Stockpile (deshace boosts y emite el fin) aunque falle precision/inmunidad.
    struct SpitUpCleanup {
        Battle* self;
        SlotRef holder;
        bool active;
        ~SpitUpCleanup() {
            if (active) self->RemoveStockpile(holder, "spitup");
        }
    } spitUpCleanup{this, user, mv.id == "spitup"};

    // --- M1l-e: onTry de Showdown (singleEvent("Try") en useMoveInner, antes de PrepareHit, TryHit/escudos,
    // habilidades, inmunidades y precision: sin tiradas; fallo = -fail + [still], turnMoveResult = false) ---
    // Fake Out / First Impression / Mat Block: solo en la primera accion de movimiento desde que se entro al campo.
    if ((mv.id == "fakeout" || mv.id == "firstimpression" || mv.id == "matblock") && att.activeMoveActions > 1) {
        emitFailed("firstturn"); // Showdown: -hint "... only works on your first turn out." + -fail
        return;
    }
    // Mat Block: onTry devuelve !!queue.willAct() (si el usuario es la ultima accion de la cola, falla).
    if (mv.id == "matblock" && !queueWillAct) {
        emitFailed("noeffect");
        return;
    }
    // Sucker Punch / Thunderclap / Upper Hand: miran la accion pendiente del rival (queue.willMove(target)):
    // solo aciertan si el rival aun tiene por ejecutar un movimiento danino (Sucker/Thunderclap: o Me First) y, en
    // Upper Hand, de prioridad > 0. Si el rival ya movio, cambio, o eligio estado -> falla sin tiradas.
    // La accion de la cola conserva el movimiento BASE elegido (Showdown no lo sustituye por el Z/Max hasta runMove):
    // se consulta data.Move(def.moveIds[fidx]); un Z/Max enemigo cuenta como danino si su base lo es.
    if (mv.id == "suckerpunch" || mv.id == "thunderclap" || mv.id == "upperhand") {
        bool ok = false;
        const int fidx = pendingMoveIdx[foe][foeSlot];
        if (pendingMove[foe][foeSlot] && !def.fainted && fidx >= 0 && fidx < 4 && !def.moveIds[fidx].empty()) {
            const MoveData& fmv = data.Move(def.moveIds[fidx]);
            if (mv.id == "upperhand") {
                ok = fmv.category != "Status" && MovePriority(data, fmv, def, terrain) > 0;
            } else {
                ok = fmv.category != "Status" || fmv.id == "mefirst";
            }
        }
        if (!ok) {
            emitFailed("noeffect");
            return;
        }
    }
    // Teleport: onTry = !!canSwitch(source.side) (banca viva); sin banca falla (-fail, fallido).
    if (mv.id == "teleport" && !AnyAliveBench(side)) {
        emitFailed("noeffect");
        return;
    }
    // Revival Blessing: onTryHit falla si no hay ningun aliado debilitado en el equipo (-fail, fallido).
    if (mv.id == "revivalblessing") {
        bool anyFainted = false;
        for (const BattlePokemon& p : team[side]) {
            if (p.fainted) { anyFainted = true; break; }
        }
        if (!anyFainted) {
            emitFailed("noeffect");
            return;
        }
    }
    // M1l-b: onPrepareHit de Destiny Bond (Showdown trySpreadMoveHit -> PrepareHit; el PP ya se desconto): si el
    // usuario ya tenia destinybond, lo quita y el movimiento falla (-fail + [still], fallido); si no, sigue.
    if (mv.id == "destinybond" && att.destinyBond) {
        clearDestinyBond();
        Event e;
        e.type = EventType::Failed;
        e.side = side;
        e.slot = slot;
        e.otherSide = foe;
        e.otherSlot = foeSlot;
        e.moveId = mv.id;
        e.text = "destinybond";
        Emit(e);
        return;
    }

    // M1l-f: onTry propios (antes de PrepareHit/TryHit/inmunidades/precision, sin tiradas).
    // - No Retreat falla si el usuario ya tiene el volatil noretreat.
    // - Clangorous Soul / Fillet Away fallan si el PS no supera el coste (33 % / 50 % del maximo) o maxPS es 1.
    // - Poltergeist falla si el objetivo no lleva objeto.
    if (mv.id == "noretreat" && att.noRetreat) {
        emitFailed("noretreat");
        return;
    }
    if (mv.id == "clangoroussoul") {
        if (att.stats[StatHp] <= 1 || att.hp * 100 <= att.stats[StatHp] * 33) {
            emitFailed("weak");
            return;
        }
    }
    if (mv.id == "filletaway") {
        if (att.stats[StatHp] <= 1 || att.hp * 2 <= att.stats[StatHp]) {
            emitFailed("weak");
            return;
        }
    }
    if (mv.id == "poltergeist" && def.itemId.empty()) {
        emitFailed("noitem");
        return;
    }

    // onPrepareHit de la familia Protect/Endure/Max Guard (Showdown trySpreadMoveHit -> PrepareHit; el PP ya se
    // desconto): con stall activo consume Random(counter) (randomChance(1, counter)); si falla borra stall, emite
    // -fail y falla. El primer Protect (sin stall) no consume RNG; Detect comparte el volatil protect y el mismo stall.
    if (IsModeledStallMove(mv) && att.stallTurns > 0) {
        const int counter = att.stallCounter > 0 ? att.stallCounter : 1;
        const bool stallOk = rng.Random(counter) < 1;
        if (!stallOk) {
            att.stallTurns = 0;
            att.stallCounter = 0;
            Event v;
            v.type = EventType::Volatile;
            v.side = side;
            v.slot = slot;
            v.moveId = mv.id;
            v.text = "stall";
            v.value = 0;
            Emit(v);
            Event e;
            e.type = EventType::Failed;
            e.side = side;
            e.slot = slot;
            e.otherSide = foe;
            e.otherSlot = foeSlot;
            e.moveId = mv.id;
            e.text = "stall";
            Emit(e);
            return; // turnMoveResult queda en 2 (fallido)
        }
    }

    // Psychic Terrain (onTryHitPriority 4, ANTES de habilidades onTryHit, inmunidad de tipo y precision):
    // bloquea movimientos de prioridad > 0 contra objetivos grounded; sin tiradas; cuenta como fallo.
    if (terrain == Terrain::Psychic && OnTryHitTargetsFoe(mv.target) && IsGrounded(def) &&
        MovePriority(data, mv, att, terrain) > 0) {
        emitFailed("psychicterrain");
        return;
    }

    // M1m Telepathy: inmune a movimientos daninos de aliados (tambien en objetivo unico).
    if (mv.IsDamaging() && target.side == side && target != user && EffAbility(def) == "telepathy") {
        Event act;
        act.type = EventType::Activated;
        act.side = target.side;
        act.slot = target.slot;
        act.otherSide = side;
        act.otherSlot = slot;
        act.moveId = mv.id;
        act.text = "telepathy";
        Emit(act);
        return;
    }

    // hitStepTryHitEvent (prioridad 3 de los escudos, antes de las habilidades onTryHit de prioridad 0): un
    // escudo activo del objetivo bloquea el movimiento sin tirada de precision/critico/dano ni secundarios.
    // Emite Activate "protect" (Showdown siempre dice "move: Protect") y aplica el efecto de contacto del escudo
    // (aunque el movimiento fuese inmune por tipo); turnMoveResult = 3 (NOT_FAIL: no cuenta como fallido).
    // M1k: Max Guard bloquea todo salvo su lista blanca (Activate "maxguard"); los Z/Max daninos atraviesan
    // Protect/escudos con bypassProtect (x0.25 y -zbroken), salvo gmaxoneblow/gmaxrapidflow.
    // Revision M1k: efectos de contacto de los escudos (comunes al bloqueo y a Z/Max que los atraviesan).
    std::string bypassedShield;
    auto applyShieldContact = [&](const std::string& sk) {
        const bool shieldContact = mv.contact &&
                                   !(ItemActive(att) && att.itemId == "protectivepads") &&
                                   !(ItemActive(att) && att.itemId == "punchingglove" && mv.punch);
        if (!shieldContact) return;
        if (sk == "banefulbunker") {
            // Showdown: source.trySetStatus('psn', bunkerOwner) -> Synchronize del atacante refleja al dueno
            // del escudo; Poison Puppeteer no salta (efecto condicion, no movimiento).
            ApplyStatus(user, Status::Poison, true, target, false, sk, "condition");
        } else if (sk == "burningbulwark") {
            ApplyStatus(user, Status::Burn, true, target, false, sk, "condition");
        } else if (sk == "spikyshield") {
            int dmg = BaseMaxHp(att) / 8;
            if (dmg < 1) dmg = 1;
            IndirectDamage(user, dmg, "spikyshield");
        } else if (sk == "kingsshield") {
            std::map<std::string, int> b;
            b["atk"] = -1;
            ApplyBoosts(user, b, "kingsshield", target);
        } else if (sk == "obstruct") {
            std::map<std::string, int> b;
            b["def"] = -2;
            ApplyBoosts(user, b, "obstruct", target);
        } else if (sk == "silktrap") {
            std::map<std::string, int> b;
            b["spe"] = -1;
            ApplyBoosts(user, b, "silktrap", target);
        }
    };
    const bool targetsFoe = OnTryHitTargetsFoe(mv.target);
    if (targetsFoe) {
        const std::string& shield = def.protectKind;
        if (shield == "maxguard") {
            if (!BypassesMaxGuard(am.move.id)) {
                Event a;
                a.type = EventType::Activate;
                a.side = foe;
                a.slot = foeSlot;
                a.otherSide = side;
                a.otherSlot = slot;
                a.moveId = mv.id;
                a.text = "maxguard";
                Emit(a);
                turnMoveResult[side][slot] = 3;
                return;
            }
        } else if (ShieldBlocksMove(shield, mv)) {
            Event a;
            a.type = EventType::Activate;
            a.side = foe;
            a.slot = foeSlot;
            a.otherSide = side;
            a.otherSlot = slot;
            a.moveId = mv.id;
            a.text = "protect";
            Emit(a);
            applyShieldContact(def.protectKind);
            turnMoveResult[side][slot] = 3;
            return;
        } else if (IsShieldKind(shield) && shield != "endure" && shield != "maxguard" && am.isZOrMaxPowered &&
                   am.move.id != "gmaxoneblow" && am.move.id != "gmaxrapidflow") {
            bypassedShield = shield;
            am.bypassProtect = true;
        }
    }

    // M1l-e: Mat Block (sideCondition matblock del lado del defensor, onTryHitPriority 3, antes de habilidades/tipo/
    // precision): bloquea movimientos daninos con flags.protect contra ese lado; los de estado y los que no tienen
    // flags.protect pasan. Sin tiradas. En Showdown devuelve NOT_FAIL (turnMoveResult = 3): no cuenta como fallo.
    // M1k/M1l-b: checkMoveBypassesProtect deja pasar los Z/Max (flags.protect ausente + isZOrMaxPowered) y marca
    // bypassProtect en el golpe (dano x0.25 y -zbroken), salvo gmaxoneblow/gmaxrapidflow (pasan sin penalizacion).
    if (sides[foe].matBlock && targetsFoe) {
        if (mv.IsDamaging() && mv.protectFlag) {
            emitFailed("matblock");
            turnMoveResult[side][slot] = 3;
            return;
        }
        if (am.isZOrMaxPowered && mv.id != "gmaxoneblow" && mv.id != "gmaxrapidflow") {
            am.bypassProtect = true;
        }
    }

    // --- M1k: movimientos de peso y OHKO contra un objetivo Dynamaxed ---
    if (targetsFoe && def.dynamaxed) {
        const std::string& id = am.move.id;
        if (id == "lowkick" || id == "grassknot" || id == "heavyslam" || id == "heatcrash") {
            Event e;
            e.type = EventType::Failed;
            e.side = side;
            e.slot = slot;
            e.otherSide = foe;
            e.otherSlot = foeSlot;
            e.moveId = id;
            e.text = "dynamax";
            Emit(e);
            return;
        }

    }

    // Habilidades con onTryHit (Showdown hitStepTryHitEvent, ANTES de inmunidad de tipo y precision: sin tirada).
    // Los movimientos con ignoreAbility (Z/G-Max concretos) ignoran las habilidades del objetivo.
    {
        if (OnTryHitTargetsFoe(mv.target) && !EffAbility(def).empty() && !am.ignoreAbility) {
            const std::string& ab = EffAbility(def);
            bool immune = false;
            bool healQuarter = false;
            std::string boostStat;
            int boostAmount = 1;
            if (ab == "bulletproof" && mv.bullet) {
                immune = true;
            } else if (ab == "soundproof" && mv.sound) {
                immune = true;
            } else if (ab == "wellbakedbody" && mv.type == "fire") {
                immune = true;
                boostStat = "def";
                boostAmount = 2;
            } else if (ab == "flashfire" && mv.type == "fire") {
                // Inmune a Fuego y gana el volatil flashfire (flag flashFire; se pierde al cambiar).
                immune = true;
                def.flashFire = true;
            } else if (ab == "windrider" && mv.wind) {
                // Inmune a movimientos con flags.wind y Atk +1 (aunque el boost falle a +6 sigue siendo inmune).
                immune = true;
                boostStat = "atk";
                boostAmount = 1;
            } else if (ab == "overcoat" && mv.powder) {
                immune = true;
            } else if (ab == "goodasgold" && mv.category == "Status") {
                immune = true;
            } else if (ab == "sturdy" && !mv.ohko.empty()) {
                // Sturdy (onTryHit): inmune a movimientos OHKO antes de la tirada de precision (sin RNG).
                immune = true;
            } else if (mv.type == "water") {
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
                // Wonder Guard: solo pasan los movimientos supereficaces (con tipos actuales / Tera).
                double effWG = MoveTypeEffectivenessWeather(data, mv, CurrentTypes(data, def), EffectiveWeather());
                if (def.terastallized && mv.type == "stellar") effWG = 2.0;
                if (!(effWG > 1.0)) immune = true;
            }
            if (immune) {
                if (healQuarter) {
                    const int amount = BaseMaxHp(def) / 4;
                    const int before = def.hp;
                    def.hp += amount;
                    if (def.hp > def.stats[StatHp]) def.hp = def.stats[StatHp];
                    if (def.hp > before) {
                        Event h;
                        h.type = EventType::Heal;
                        h.side = foe;
                        h.slot = foeSlot;
                        h.moveId = mv.id;
                        h.value = def.hp - before;
                        Emit(h);
                    }
                }
                if (!boostStat.empty()) {
                    std::map<std::string, int> b;
                    b[boostStat] = boostAmount;
                    ApplyBoosts(target, b, mv.id, target);
                }
                emitFailed("abilityimmune");
                return;
            }
        }
    }

    // Inmunidad natural a polvo (Gen >= 6, Showdown hitStepTryImmunity): un tipo Planta (o Overcoat, L2) es
    // inmune a movimientos con flags.powder antes de la inmunidad de tipo y de la precision, sin tiradas.
    if (mv.powder && OnTryHitTargetsFoe(mv.target) && HasCurrentType(data, def, "grass")) {
        Event e;
        e.type = EventType::Failed;
        e.side = side;
        e.slot = slot;
        e.otherSide = foe;
        e.otherSlot = foeSlot;
        e.moveId = mv.id;
        e.text = "typeimmune";
        Emit(e);
        return;
    }


    // Safety Goggles (onTryHit, antes de inmunidad de tipo y precision: sin tiradas): inmunidad a movimientos
    // con flags.powder (Spore, Stun Spore, Sleep Powder, Poison Powder, Cotton Spore, Magic Powder...). Klutz lo anula.
    if (OnTryHitTargetsFoe(mv.target) && ItemActive(def) && def.itemId == "safetygoggles" && mv.powder) {

        Event e;
        e.type = EventType::Failed;
        e.side = side;
        e.slot = slot;
        e.otherSide = foe;
        e.otherSlot = foeSlot;
        e.moveId = mv.id;
        e.text = "itemimmune";
        Emit(e);
        return;
    }

    // Prankster vs Siniestro (hitStepTryImmunity de Showdown, despues de TryHit/polvo y antes de la inmunidad de
    // tipo y la precision): un movimiento de Estado potenciado por Prankster es inmune contra un rival Siniestro.
    if (OnTryHitTargetsFoe(mv.target) && EffAbility(att) == "prankster" && mv.category == "Status" &&
        HasCurrentType(data, def, "dark")) {
        Event e;
        e.type = EventType::Failed;
        e.side = side;
        e.otherSide = foe;
        e.moveId = mv.id;
        e.text = "pranksterimmune";
        Emit(e);
        return;
    }

    // Inmunidad de tipo ANTES de la tirada de precision (como hitStepTypeImmunity de Showdown).
    // Los movimientos de estado ignoran la inmunidad de tipo salvo si ignoreImmunity es false (Onda Trueno).
    // Ring Target anula las inmunidades de tipo del portador (no Levitate); Iron Ball lo hace grounded (Tierra pega a
    // Volador y Levitate); Air Balloon da inmunidad a Tierra salvo ignoreImmunity (Thousand Arrows).
    // Tipos actuales del defensor (Tera); ignoreAbility ignora Levitate (M1k).
    const std::vector<std::string> defTypesNow = CurrentTypes(data, def);
    {
        const bool ignoresTypeImm = IgnoresTypeImmunity(mv);
        bool typeImmune = false;
        if (!ignoresTypeImm) {
            if (mv.type == "ground") {
                bool grounded;
                if (ItemActive(def) && def.itemId == "ironball") grounded = true;
                else if (EffAbility(def) == "levitate" && !am.ignoreAbility) grounded = false;
                else if (HasCurrentType(data, def, "flying") && !(ItemActive(def) && def.itemId == "ringtarget")) grounded = false;
                else if (ItemActive(def) && def.itemId == "airballoon") grounded = false;
                else grounded = true;
                typeImmune = !grounded;
            } else {
                const double effNow = MoveTypeEffectiveness(data, mv, defTypesNow);
                if (effNow <= 0.0 && !(ItemActive(def) && def.itemId == "ringtarget")) {
                    const bool scrappyGhost = (mv.type == "normal" || mv.type == "fighting") &&
                        (EffAbility(att) == "scrappy" || EffAbility(att) == "mindseye") &&
                        std::find(defTypesNow.begin(), defTypesNow.end(), "ghost") != defTypesNow.end();
                    if (!scrappyGhost) typeImmune = true;
                }
            }
        }
        if (typeImmune) {
            Event e;
            e.type = EventType::Failed;
            e.side = side;
            e.slot = slot;
            e.otherSide = foe;
            e.otherSlot = foeSlot;
            e.moveId = mv.id;
            e.text = "typeimmune";
            Emit(e);
            return;
        }
    }

    // onTryImmunity de Dream Eater (Showdown hitStepTryImmunity, tras inmunidad de tipo y antes de precision):
    // solo afecta a objetivos dormidos (-immune sin tirada de precision).
    if (mv.id == "dreameater" && OnTryHitTargetsFoe(mv.target) && def.status != Status::Sleep) {
        emitFailed("typeimmune");
        return;
    }

    // M1l-f: hitStepTryImmunity (antes de la precision, sin tirada, -immune):
    // - Octolock: getImmunity("trapped", target) => Ghost inmune.
    if (mv.id == "octolock" && HasCurrentType(data, def, "ghost")) {
        Event e;
        e.type = EventType::Failed;
        e.side = side;
        e.slot = slot;
        e.otherSide = foe;
        e.otherSlot = foeSlot;
        e.moveId = mv.id;
        e.text = "typeimmune";
        Emit(e);
        return;
    }
    // hitStepTryImmunity: Endeavor es inmune si el usuario no tiene menos PS que el objetivo (antes de precision).
    if (mv.id == "endeavor" && att.hp >= def.hp) {
        Event e;
        e.type = EventType::Failed;
        e.side = side;
        e.otherSide = foe;
        e.moveId = mv.id;
        e.text = "immune";
        Emit(e);
        return;
    }
    // M1l-b: onTryImmunity de Leech Seed (paso TryImmunity de Showdown, antes de precision y del sustituto): los
    // Pokemon de tipo Planta son inmunes (-immune sin tirada de precision; el movimiento cuenta fallido).
    if (mv.id == "leechseed" && OnTryHitTargetsFoe(mv.target) && HasCurrentType(data, def, "grass")) {
        Event e;
        e.type = EventType::Failed;
        e.side = side;
        e.slot = slot;
        e.otherSide = foe;
        e.otherSlot = foeSlot;
        e.moveId = mv.id;
        e.text = "typeimmune";
        Emit(e);
        return;
    }
    if (mv.id == "synchronoise") {
        bool shared = false;
        const std::vector<std::string> attTypes = CurrentTypes(data, att);
        for (const std::string& t : attTypes) {
            for (const std::string& d : defTypesNow) {
                if (t == d) { shared = true; break; }
            }
            if (shared) break;
        }
        if (!shared) {
            Event e;
            e.type = EventType::Failed;
            e.side = side;
            e.otherSide = foe;
            e.moveId = mv.id;
            e.text = "typeimmune";
            Emit(e);
            return;
        }
    }

    // Precision (Showdown hitStepAccuracy): ModifyAccuracy (Sand Veil/Snow Cloak, Wide/Zoom Lens, Bright Powder/Lax
    // Incense) antes de etapas; Thunder/Hurricane usan el clima efectivo del OBJETIVO (Utility Umbrella); Blizzard
    // usa el clima de campo. Accuracy event (Micle Berry) tras etapas; fallo de precision -> Blunder Policy.
    // OHKO: accuracy 30 (20 Sheer Cold si el usuario no es Hielo) + (nivel usuario - nivel objetivo) si el usuario
    // tiene nivel >= y (ohko true o el objetivo no es Hielo); ignora etapas/ModifyAccuracy/Micle; si no cumple,
    // -immune [ohko] sin tirada.
    bool hasAcc = mv.hasAccuracy;
    int accBase = mv.accuracy;
    const Weather targetWeather = EffectiveWeatherFor(EffectiveWeather(), def);
    if (mv.id == "thunder" || mv.id == "hurricane") {
        if (targetWeather == Weather::Rain) hasAcc = false;
        else if (targetWeather == Weather::Sun) { hasAcc = true; accBase = 50; }
    } else if (mv.id == "blizzard" && (EffectiveWeather() == Weather::Snow || EffectiveWeather() == Weather::Hail)) {
        hasAcc = false;
    }
    // Revision M1l-b: Curse no Fantasma cambia a target self por onModifyMove; como movimiento de estado propio
    // tampoco pasa por hitStepAccuracy (no consume Micle Berry).
    const bool selfStatusMove = ((mv.target == "self" || curseSelf) && mv.category == "Status");
    const bool ohkoMove = !mv.ohko.empty();
    // Showdown (useMoveInner): los objetivos all/foeSide/allySide/allyTeam van a tryMoveHit, que no pasa por
    // hitStepAccuracy: ni ModifyAccuracy, ni Micle Berry, ni tirada de precision, ni Blunder Policy.
    const bool skipsAccuracyStage = (mv.target == "all" || mv.target == "foeSide" ||
                                     mv.target == "allySide" || mv.target == "allyTeam");
    if (!skipsAccuracyStage && hasAcc) {
        int acc = 0;
        bool alwaysHit = false;
        if (ohkoMove) {
            int ohkoAcc = 30;
            if (mv.ohko == "ice" && !HasCurrentType(data, att, "ice")) ohkoAcc = 20;
            // Revision M1l-d: Showdown comprueba Dynamax en hitStepAccuracy (tras habilidades/inmunidad de tipo):
            // un objetivo Dynamaxed es inmune a OHKO con el mismo -immune [ohko] (Failed "ohkoimmune" en el motor).
            if (att.level >= def.level && !def.dynamaxed && (mv.ohko == "true" || !HasCurrentType(data, def, "ice"))) {
                ohkoAcc += att.level - def.level;
            } else {
                Event e;
                e.type = EventType::Failed;
                e.side = side;
                e.slot = slot;
                e.otherSide = foe;
                e.otherSlot = foeSlot;
                e.moveId = mv.id;
                e.text = "ohkoimmune";
                Emit(e);
                return;
            }
            acc = ohkoAcc;
        } else {
            // ModifyAccuracy de Showdown: Wonder Skin (prioridad 10), Sand Veil/Snow Cloak/Tangled Feet/Hustle/
            // Compound Eyes/Victory Star (prioridad 0/-1) y objetos (prioridad -2) encadenados.
            accBase = ModifyAccuracyChain(data, att, def, mv, accBase, EffectiveWeather(),
                                          WillMoveAt(target) && !def.fainted, am.ignoreAbility);
            alwaysHit = selfStatusMove;
            if (mv.id == "toxic") {
                if (HasCurrentType(data, att, "poison")) alwaysHit = true;
            }
        }
        // No Guard (onAnyAccuracy): si el portador es el objetivo o el usuario, accuracy = true sin tirada.
        const bool noGuard = (EffAbility(att) == "noguard" || EffAbility(def) == "noguard");
        if (noGuard) {
            alwaysHit = true;
            if (!ohkoMove && att.micleBerry) {
                att.micleBerry = false;
                att.micleBerryTurns = 0;
            }
        }
        if (!alwaysHit) {
            if (!ohkoMove) {
                // Keen Eye / Illuminate / Mind's Eye (onModifyMove): ignoran la evasion del rival.
                const bool ignoreEva = mv.ignoreEvasion || EffAbility(att) == "keeneye" || EffAbility(att) == "illuminate" ||
                                       EffAbility(att) == "mindseye";
                // Unaware: el defensor Unaware ignora la precision del atacante; el atacante Unaware ignora la evasion.
                int accStage = att.boosts[StatAccuracy];
                int evaStage = def.boosts[StatEvasion];
                if (EffAbility(def) == "unaware") accStage = 0;
                if (EffAbility(att) == "unaware") evaStage = 0;
                acc = AccuracyAfterStages(accBase, accStage, evaStage, ignoreEva);
                // Accuracy event (Micle Berry, onSourceAccuracy): se consume tras las etapas aunque el movimiento falle.
                if (att.micleBerry) {
                    att.micleBerry = false;
                    acc = ModifyDamage(acc, 4915);
                    att.micleBerryTurns = 0;
                }
            }
            const int accRoll = rng.Random(100);
            if (!(accRoll < acc)) {
                Event e;
                e.type = EventType::Miss;
                e.side = side;
                e.slot = slot;
                e.otherSide = foe;
                e.otherSlot = foeSlot;
                e.moveId = mv.id;
                Emit(e);
                // Blunder Policy: solo en fallo de tirada de precision (no OHKO): consume y +2 Velocidad (Klutz lo anula).
                if (!ohkoMove && ItemActive(att) && att.itemId == "blunderpolicy") {
                    att.itemId.clear();
                    if (EffAbility(att) == "unburden") att.unburdenActive = true;
                    std::map<std::string, int> b;
                    b["spe"] = 2;
                    ApplyBoosts(user, b, "blunderpolicy", user);
                }
                return;
            }
        }
    } else if (!skipsAccuracyStage && !selfStatusMove && !ohkoMove && att.micleBerry) {

        // accuracy === true: el evento Accuracy corre igualmente (consume Micle sin modificar, sin tirada).
        att.micleBerry = false;
        att.micleBerryTurns = 0;
    }

    // hitStepBreakProtect (tras precision e inmunidades, antes del dano): Feint y compania rompen los escudos
    // de la familia Protect del objetivo (no Endure ni Max Guard) y, si rompieron alguno, borran tambien stall
    // (gen >= 6) para que el siguiente Protect vuelva a ser 100 %. Emite Activate "feint" (Feint) o "broken".
    if (mv.breaksProtect && OnTryHitTargetsFoe(mv.target) && !def.fainted) {
        static const char* shieldOrder[7] = {"banefulbunker", "burningbulwark", "kingsshield", "obstruct",
                                             "protect",       "silktrap",       "spikyshield"};
        bool broke = false;
        // M1l-e: Feint/breaksProtect tambien rompen la sideCondition matblock del lado objetivo.
        if (sides[foe].matBlock) {
            sides[foe].matBlock = false;
            broke = true;
            Event ms;
            ms.type = EventType::SideCondition;
            ms.side = foe;
            ms.otherSide = side;
            ms.moveId = mv.id;
            ms.text = "matblock";
            ms.value = 0;
            Emit(ms);
        }
        for (const char* k : shieldOrder) {
            if (def.protectKind == k) {
                def.protectKind.clear();
                broke = true;
                Event v;
                v.type = EventType::Volatile;
                v.side = foe;
                v.slot = foeSlot;
                v.otherSide = side;
                v.otherSlot = slot;
                v.moveId = mv.id;
                v.text = k;
                v.value = 0;
                Emit(v);
            }
        }
        if (broke) {
            Event a;
            a.type = EventType::Activate;
            a.side = foe;
            a.slot = foeSlot;
            a.otherSide = side;
            a.otherSlot = slot;
            a.moveId = mv.id;
            a.text = mv.id == "feint" ? "feint" : "broken";
            Emit(a);
            if (def.stallTurns > 0) {
                def.stallTurns = 0;
                def.stallCounter = 0;
                Event v;
                v.type = EventType::Volatile;
                v.side = foe;
                v.slot = foeSlot;
                v.otherSide = side;
                v.otherSlot = slot;
                v.moveId = mv.id;
                v.text = "stall";
                v.value = 0;
                Emit(v);
            }
        }
    }

    // Brick Break / Psychic Fangs / Raging Bull (onTryHit tras precision e inmunidades, antes del dano): rompen
    // Reflect, Light Screen y Aurora Veil del lado objetivo (no rompen si el movimiento falla o el objetivo es inmune).
    if (mv.IsDamaging() && mv.breaksScreens && !am.isZ && !am.isMax) {
        RemoveScreens(foe, mv.id);
    }

    if (mv.IsDamaging()) {
        if (def.fainted) return;
        // Present rama curacion (onModifyMove <2): getDamage no da dano; runMoveEffects cura al objetivo
        // round(maxPS/4) si no esta a PS lleno; a PS lleno -fail heal y movimiento fallido. Sin crit/tiradas de dano.
        if (presentHeal) {
            if (def.hp >= def.stats[StatHp]) {
                Event e;
                e.type = EventType::Failed;
                // Revision M1l-d: Showdown emite -fail <objetivo> heal (el fallo se atribuye al objetivo).
                e.side = foe;
                e.slot = foeSlot;
                e.otherSide = side;
                e.otherSlot = slot;
                e.moveId = mv.id;
                e.text = "heal";
                Emit(e);
                return;
            }
            // Revision M1l-d: la curacion usa baseMaxhp (sin el x2 de Dynamax); el tope sigue siendo stats[StatHp].
            const int baseMax = def.baseMaxHp > 0 ? def.baseMaxHp : def.stats[StatHp];
            const int amount = RoundRatio(static_cast<long long>(baseMax) * mv.healNum, mv.healDen);
            const int before = def.hp;
            def.hp += amount;
            if (def.hp > def.stats[StatHp]) def.hp = def.stats[StatHp];
            Event h;
            h.type = EventType::Heal;
            h.side = foe;
            h.slot = foeSlot;
            h.otherSide = side;
            h.otherSlot = slot;
            h.moveId = mv.id;
            h.value = def.hp - before;
            Emit(h);
            turnMoveResult[side][slot] = 1;
            return;
        }

        // M1l-f: hitStepStealBoosts (Spectral Thief): tras precision/escudos/inmunidades y antes del dano, copia
        // al usuario las etapas positivas del objetivo (8 stats) y las pone a 0; las negativas se conservan.
        if (mv.stealsBoosts) {
            std::map<std::string, int> stolen;
            for (int si = StatAtk; si < BoostCount; ++si) {
                if (def.boosts[si] > 0) stolen[StatName(si)] = def.boosts[si];
            }
            if (!stolen.empty()) {
                Event cp;
                cp.type = EventType::ClearPositiveBoost;
                cp.side = foe;
                cp.otherSide = side;
                cp.moveId = mv.id;
                Emit(cp);
                ApplyBoosts(user, stolen, mv.id, user);
                for (int si = StatAtk; si < BoostCount; ++si) {
                    if (def.boosts[si] > 0) def.boosts[si] = 0;
                }
            }
        }
        // M1l-f: Poltergeist onTryHit (en spreadMoveHit, antes de TryPrimaryHit/sustituto y del dano): muestra
        // -activate target move: Poltergeist <Objeto>. El onTry previo ya garantizo que lleva objeto.
        if (mv.id == "poltergeist") {
            Event a;
            a.type = EventType::Activate;
            a.side = foe;
            a.otherSide = side;
            a.moveId = mv.id;
            a.text = "poltergeist";
            a.value = 1;
            Emit(a);
        }

        // --- M1k: Guardian of Alola (Z especifico): dano = clamp(floor(PS no-Dynamax * 3/4), 1);
        //     contra Protect/Baneful Bunker/King's Shield/Spiky Shield: -zbroken y clamp(ceil(hp75/4 - 0.5), 1). ---
        const bool guardian = (mv.id == "guardianofalola");
        int guardianDmg = 0;
        bool guardianZBroken = false;
        if (guardian) {
            int undynHp = def.hp;
            if (def.dynamaxed && def.stats[StatHp] > 0) {
                undynHp = static_cast<int>((static_cast<long long>(def.hp) * def.baseMaxHp + def.stats[StatHp] - 1) / def.stats[StatHp]);
            }
            const long long hp75 = static_cast<long long>(undynHp) * 3 / 4;
            const std::string& shield = def.protectKind;
            const bool protectLike = (shield == "protect" || shield == "banefulbunker" || shield == "kingsshield" ||
                                      shield == "spikyshield");
            if (protectLike) {
                guardianZBroken = true;
                guardianDmg = static_cast<int>((hp75 + 1) / 4); // ceil(hp75/4 - 0.5)
                if (guardianDmg < 1) guardianDmg = 1;
            } else {
                guardianDmg = static_cast<int>(hp75);
                if (guardianDmg < 1) guardianDmg = 1;
            }
        }

        // Gemas (TryPrimaryHit): se consume la gema del tipo del movimiento y se activa el volatil gem (5325/4096,
        // prioridad 14 en BasePower) antes de calcular el dano; dura hasta el final del turno (potencia el multigolpe).
        if (const char* gt = GemItemType(att.itemId); gt != nullptr && ItemActive(att) && mv.type == gt && ResolveTargetSide(mv.target, side) != side) {
            att.itemId.clear();
            if (EffAbility(att) == "unburden") att.unburdenActive = true;
            att.gemActive = true;
        }
        // secondaries[] (o el bloque secondary de respaldo) + King's Rock/Razor Fang (anaden flinch 10% al final si el
        // movimiento es danino y no tiene ya un secundario de flinch). Covert Cloak (onModifySecondaries) filtra los
        // secundarios sin bloque self: no se tira Random(100) por ellos.
        auto runSecondaries = [&]() {
            auto applySecondary = [&](const SecondaryData& sec) {
                // Shield Dust (onModifySecondaries): conserva solo los secundarios con bloque self. Covert Cloak
                // (objeto; Klutz lo anula) hace lo mismo. Se filtra ANTES de tirar Random(100).
                if (EffAbility(def) == "shielddust" && !sec.hasSelf) return;
                if (ItemActive(def) && def.itemId == "covertcloak" && !sec.hasSelf) return;
                const int roll = rng.Random(100);
                if (roll >= sec.chance) return;
                if (!sec.status.empty() && def.hp > 0) {
                    const Status st = StatusFromCode(sec.status);
                    if (st != Status::None) ApplyStatus(target, st, false, user, false, mv.id, "move");
                }
                if (def.hp > 0) {
                    if (sec.volatileStatus == "flinch") {
                        // Inner Focus (onTryAddVolatile): bloquea flinch, pero el Random(100) ya se consumio.
                        // M1k: un objetivo Dynamaxed no puede hacer flinch.
                        // M1l-e: focuspunch (onTryAddVolatile) impide flincar mientras prepara Focus Punch.
                        if (EffAbility(def) != "innerfocus" && !def.dynamaxed && !def.focusPunch) def.flinch = true;
                    } else if (sec.volatileStatus == "confusion") {
                        ApplyVolatileConfusion(target);
                    }
                    if (!sec.boosts.empty()) ApplyBoosts(target, sec.boosts, mv.id, user);
                }
                if (!sec.selfBoosts.empty() && !att.fainted) ApplyBoosts(user, sec.selfBoosts, mv.id, user);
                // M1l-f: Spirit Shackle: su secondary {chance:100} solo tiene onHit (addVolatile trapped con trapper).
                if (mv.id == "spiritshackle" && !att.fainted) AddBoundTrap(target, user, mv.id);
            };
            std::vector<SecondaryData> secs;
            if (!mv.secondaries.empty()) secs = mv.secondaries;
            else if (mv.secondary.present) secs.push_back(mv.secondary);
            // Stench (onModifyMove prioridad -1): anade flinch 10% a movimientos daninos si no hay ya un flinch.
            if (EffAbility(att) == "stench" && mv.category != "Status") {
                bool hasFlinch = false;
                for (const SecondaryData& s : secs) {
                    if (s.volatileStatus == "flinch") { hasFlinch = true; break; }
                }
                if (!hasFlinch) {
                    SecondaryData fl;
                    fl.chance = 10;
                    fl.volatileStatus = "flinch";
                    fl.present = true;
                    secs.push_back(fl);
                }
            }
            // King's Rock / Razor Fang (onModifyMove prioridad -1; Klutz los anula; tambien con Sheer Force: el
            // objeto anade su flinch despues de que Sheer Force borre los secondaries).
            if (ItemActive(att) && (att.itemId == "kingsrock" || att.itemId == "razorfang") && mv.category != "Status") {
                bool hasFlinch = false;
                for (const SecondaryData& s : secs) {
                    if (s.volatileStatus == "flinch") { hasFlinch = true; break; }
                }
                if (!hasFlinch || flingFlinchSecondary) {
                    SecondaryData fl;
                    fl.chance = 10;
                    fl.volatileStatus = "flinch";
                    fl.present = true;
                    secs.push_back(fl);
                }
            }
            // Serene Grace (onModifyMove prioridad -2): dobla el chance de los secundarios con chance verdadero.
            if (EffAbility(att) == "serenegrace") {
                for (SecondaryData& s : secs) {
                    if (s.chance > 0) s.chance *= 2;
                }
            }
            for (const SecondaryData& sec : secs) applySecondary(sec);
        };

        // DamagingHit de Showdown (tras el dano y los secundarios, por golpe; tambien en dano fijo):
        // orden: (1) habilidades order:1 (Rough Skin/Iron Barbs, Aftermath, Innards Out) -> (2) Rocky Helmet ->
        // (3) resto de habilidades del defensor -> (4) onSourceDamagingHit del atacante (Poison Touch/Toxic Chain) ->
        // objetos (Weakness Policy, bulbos, Jaboca/Rowap, Globo Helio).
        auto runDamagingHit = [&](bool fixedDamage, double typeEff, int totalDamageSoFar) {
            // Habilidades del atacante al inicio del evento (para onSourceDamagingHit aunque el defensor las cambie).
            const std::string attackerAbilityAtHit = EffAbility(att);
            // Contacto real (checkMoveMakesContact): Long Reach, Protective Pads y Punching Glove (con punetazo) lo
            // evitan; Klutz anula Protective Pads/Punching Glove.
            const bool pads = ItemActive(att) && att.itemId == "protectivepads";
            const bool glove = ItemActive(att) && att.itemId == "punchingglove" && mv.punch;
            const bool realContact = mv.contact && EffAbility(att) != "longreach" && !pads && !glove;
            const auto hasAliveDamp = [&]() {
                for (const SlotRef& ds : ActiveSlots(false)) {
                    const BattlePokemon* q = MonPtr(ds);
                    if (q && !q->fainted && q->hp > 0 && EffAbility(*q) == "damp") return true;
                }
                return false;
            };
            const auto abilityDamage = [&](SlotRef who, int amount, const std::string& src) {
                if (amount <= 0) return;
                IndirectDamage(who, amount, src, false); // Magic Guard / Banda Focus / Faint / onAnyFaint
            };
            // --- order 1: habilidades del defensor ---
            const std::string& dab = EffAbility(def);
            if (dab == "roughskin" || dab == "ironbarbs") {
                if (realContact && !att.fainted && att.hp > 0) {
                    int rc = BaseMaxHp(att) / 8;
                    if (rc < 1) rc = 1;
                    abilityDamage(user, rc, dab);
                }
            } else if (dab == "aftermath") {
                if (def.hp == 0 && realContact && !hasAliveDamp() && !att.fainted && att.hp > 0) {
                    int am = BaseMaxHp(att) / 4;
                    if (am < 1) am = 1;
                    abilityDamage(user, am, "aftermath");
                }
            } else if (dab == "innardsout") {
                if (def.hp == 0 && !att.fainted && att.hp > 0 && totalDamageSoFar > 0) {
                    abilityDamage(user, totalDamageSoFar, "innardsout");
                }
            }
            // --- order 2: Casco Dentado (contacto real; Klutz del defensor lo anula) ---
            if (ItemActive(def) && def.itemId == "rockyhelmet" && realContact && !att.fainted && EffAbility(att) != "magicguard") {
                int rh = BaseMaxHp(att) / 6;
                if (rh < 1) rh = 1;
                if (ItemActive(att) && att.itemId == "focusband") rng.Random(10); // dano de objeto: Banda Focus tira pero no salva
                att.hp -= rh;
                if (att.hp < 0) att.hp = 0;
                Event hd;
                hd.type = EventType::Damage;
                hd.side = side;
                hd.slot = slot;
                hd.value = rh;
                hd.text = "rockyhelmet";
                Emit(hd);
                att.hurtThisTurn = true;
                if (att.hp == 0) {
                    NoteFaint(side);
                    att.fainted = true;
                    Event f;
                    f.type = EventType::Faint;
                    f.side = side;
                    f.slot = slot;
                    Emit(f);
                    OnAnyFaint(side);
                }
            }
            // --- resto de habilidades del defensor (onDamagingHit, sin order) ---
            const bool defAlive = def.hp > 0;
            if (dab == "static" || dab == "flamebody" || dab == "poisonpoint") {
                if (realContact) {
                    const int r = rng.Random(10);
                    if (r < 3) {
                        const Status st = dab == "static" ? Status::Paralysis
                                          : dab == "flamebody" ? Status::Burn : Status::Poison;
                        ApplyStatus(user, st, false, target, false, dab, "ability");
                    }
                }
            } else if (dab == "effectspore") {
                // Inmune a polvo (Planta / Overcoat / Gafas de Seguridad): no consume Random(100).
                const bool powderImmune = HasCurrentType(data, att, "grass") || EffAbility(att) == "overcoat" ||
                                          (ItemActive(att) && att.itemId == "safetygoggles");
                if (realContact && !powderImmune) {
                    const int r = rng.Random(100);
                    if (r < 11) ApplyStatus(user, Status::Sleep, false, target, false, "effectspore", "ability");
                    else if (r < 21) ApplyStatus(user, Status::Paralysis, false, target, false, "effectspore", "ability");
                    else if (r < 30) ApplyStatus(user, Status::Poison, false, target, false, "effectspore", "ability");
                }
            } else if ((dab == "gooey" || dab == "tanglinghair") && realContact) {
                std::map<std::string, int> b;
                b["spe"] = -1;
                ApplyBoosts(user, b, dab, target); // aunque el portador caiga; dispara Defiant/Competitive del atacante
            } else if (dab == "cottondown") {
                for (const SlotRef& cs : ActiveSlots(false)) {
                    if (cs == target) continue;
                    BattlePokemon& q = MonAt(cs);
                    if (q.fainted || q.hp <= 0) continue;
                    std::map<std::string, int> b;
                    b["spe"] = -1;
                    ApplyBoosts(cs, b, "cottondown", target);
                }
            } else if (dab == "weakarmor") {
                if (defAlive && mv.category == "Physical") {
                    std::map<std::string, int> b;
                    b["def"] = -1;
                    b["spe"] = 2;
                    ApplyBoosts(target, b, "", target);
                }
            } else if (dab == "stamina") {
                if (defAlive) {
                    std::map<std::string, int> b;
                    b["def"] = 1;
                    ApplyBoosts(target, b, "", target);
                }
            } else if (dab == "justified") {
                if (defAlive && mv.type == "dark") {
                    std::map<std::string, int> b;
                    b["atk"] = 1;
                    ApplyBoosts(target, b, "", target);
                }
            } else if (dab == "rattled") {
                if (defAlive && (mv.type == "dark" || mv.type == "bug" || mv.type == "ghost")) {
                    std::map<std::string, int> b;
                    b["spe"] = 1;
                    ApplyBoosts(target, b, "", target);
                }
            } else if (dab == "steamengine") {
                if (defAlive && (mv.type == "fire" || mv.type == "water")) {
                    std::map<std::string, int> b;
                    b["spe"] = 6;
                    ApplyBoosts(target, b, "", target);
                }
            } else if (dab == "watercompaction") {
                if (defAlive && mv.type == "water") {
                    std::map<std::string, int> b;
                    b["def"] = 2;
                    ApplyBoosts(target, b, "", target);
                }
            } else if (dab == "thermalexchange") {
                if (defAlive && mv.type == "fire") {
                    std::map<std::string, int> b;
                    b["atk"] = 1;
                    ApplyBoosts(target, b, mv.id, user);
                }
            } else if (dab == "toxicdebris") {
                if (mv.category == "Physical") {
                    // Anade Toxic Spikes al lado del ATACANTE (side), hasta 2 capas; aunque el portador caiga.
                    if (sides[side].toxicspikes < 2) ApplySideCondition(side, "toxicspikes", target, "");
                }
            } else if (dab == "sandspit") {
                // Activa arena (5 turnos; 8 con Roca Lisa del portador) aunque el portador caiga. Si ya hay arena,
                // SetWeather devuelve false y no renueva.
                SetWeather(Weather::Sand, (ItemActive(def) && def.itemId == "smoothrock") ? 8 : 5, foe, "");
            } else if (dab == "mummy" || dab == "lingeringaroma") {
                if (realContact && !att.fainted && att.hp > 0) {
                    const bool skip = AbilityCantSuppress(att.abilityId) ||
                                      (dab == "mummy" ? att.abilityId == "mummy" : att.abilityId == "lingeringaroma");
                    if (!skip) {
                        ResetAbilityState(user);
                        att.abilityId = dab;
                    }
                }
            } else if (dab == "wanderingspirit") {
                // skillSwap(attacker, defender): falla si alguna habilidad tiene failskillswap; intercambia ambas y
                // dispara Start de las nuevas habilidades (gen > 3).
                if (realContact && !att.fainted && !def.fainted &&
                    !AbilityFailsSkillSwap(att.abilityId) && !AbilityFailsSkillSwap(def.abilityId)) {
                    const std::string aAb = att.abilityId;
                    const std::string dAb = def.abilityId;
                    ResetAbilityState(user);
                    ResetAbilityState(target);
                    att.abilityId = dAb;
                    def.abilityId = aAb;
                    ApplyEntryAbility(target);
                    ApplyEntryAbility(user);
                }
            }
            // --- onSourceDamagingHit del atacante: Poison Touch / Toxic Chain ---
            // Los handlers onSource* se recogen al inicio del evento DamagingHit: si Mummy/Lingering Aroma/Wandering
            // Spirit cambian la habilidad del atacante antes, Poison Touch/Toxic Chain siguen ejecutandose igual.
            {
                const bool poisonTouch = attackerAbilityAtHit == "poisontouch";
                const bool toxicChain = attackerAbilityAtHit == "toxicchain";
                if (poisonTouch || toxicChain) {
                    const bool blocked = EffAbility(def) == "shielddust" ||
                                         (ItemActive(def) && def.itemId == "covertcloak");
                    if (!blocked) {
                        bool contactOk = true;
                        if (poisonTouch) {
                            // Quirk de Showdown 0.11.11: Poison Touch llama checkMoveMakesContact(move, target,
                            // source) -> comprueba las Protective Pads del OBJETIVO (defensor), no las del atacante.
                            const bool defPads = ItemActive(def) && def.itemId == "protectivepads";
                            contactOk = mv.contact && EffAbility(att) != "longreach" && !glove && !defPads;
                        }
                        if (contactOk) {
                            const int r = rng.Random(10);
                            if (r < 3) {
                                ApplyStatus(target, poisonTouch ? Status::Poison : Status::BadlyPoisoned, false, user,
                                            false, attackerAbilityAtHit, "ability");
                            }
                        }
                    }
                }
            }
            // Weakness Policy: supereficaz neto, no dano fijo y el portador sigue vivo (useItem falla a 0 PS).
            if (!fixedDamage && def.hp > 0 && typeEff > 1.0 && ItemActive(def) && def.itemId == "weaknesspolicy") {
                ConsumeUseItem(target, "weaknesspolicy", data.items.at("weaknesspolicy").boosts);
            }
            // Reacciones por tipo del golpe (si el portador sobrevivio).
            if (def.hp > 0 && ItemActive(def)) {
                if (def.itemId == "absorbbulb" && mv.type == "water") ConsumeUseItem(target, "absorbbulb", data.items.at("absorbbulb").boosts);
                else if (def.itemId == "luminousmoss" && mv.type == "water") ConsumeUseItem(target, "luminousmoss", data.items.at("luminousmoss").boosts);
                else if (def.itemId == "cellbattery" && mv.type == "electric") ConsumeUseItem(target, "cellbattery", data.items.at("cellbattery").boosts);
                else if (def.itemId == "snowball" && mv.type == "ice") ConsumeUseItem(target, "snowball", data.items.at("snowball").boosts);
            }
            // Jaboca (fisico) / Rowap (especial): el atacante pierde floor(maxPS/8), salvo Magic Guard. eatItem de
            // Showdown permite comerlas aunque el portador haya caido con el golpe. Klutz las anula.
            const bool jab = ItemActive(def) && mv.category == "Physical" && def.itemId == "jabocaberry";
            const bool row = ItemActive(def) && mv.category == "Special" && def.itemId == "rowapberry";
            if ((jab || row) && att.hp > 0 && EffAbility(att) != "magicguard") {
                def.itemId.clear();
                if (EffAbility(def) == "unburden") def.unburdenActive = true;
                int bd = BaseMaxHp(att) / 8;
                if (bd < 1) bd = 1;
                if (ItemActive(att) && att.itemId == "focusband") rng.Random(10); // efecto no es movimiento: tira pero no salva
                att.hp -= bd;
                if (att.hp < 0) att.hp = 0;
                Event bde;
                bde.type = EventType::Damage;
                bde.side = side;
                bde.slot = slot;
                bde.otherSide = foe;
                bde.otherSlot = foeSlot;
                bde.value = bd;
                bde.text = jab ? "jabocaberry" : "rowapberry";
                Emit(bde);
                att.hurtThisTurn = true;
                if (att.hp == 0) {
                    NoteFaint(side);
                    att.fainted = true;
                    Event f;
                    f.type = EventType::Faint;
                    f.side = side;
                    f.slot = slot;
                    Emit(f);
                    OnAnyFaint(side);
                }
            }
            // Globo Helio: se pincha con cualquier golpe danino que acierte (tambien dano fijo; Klutz lo anula).
            if (ItemActive(def) && def.itemId == "airballoon") {
                def.itemId.clear();
                if (EffAbility(def) == "unburden") def.unburdenActive = true;
            }
        };

        // Revision M1a: efectos self y secundarios (con King's Rock/Razor Fang) cuando el golpe lo absorbe el
        // sustituto. Los Random(100) se consumen igual que en Showdown; solo se aplican los selfBoosts (el objetivo
        // del secundario es null). Comun al dano normal y al dano fijo (Seismic Toss + King's Rock contra sub).
        auto applySubMoveEffects = [&]() {
            if (!mv.selfBoosts.empty()) {
                const int selfRoll = rng.Random(100);
                if (mv.selfChance < 0 || selfRoll < mv.selfChance) ApplyBoosts(user, mv.selfBoosts, mv.id, user);
            }
            std::vector<SecondaryData> subSecs;
            if (!mv.secondaries.empty()) subSecs = mv.secondaries;
            else if (mv.secondary.present) subSecs.push_back(mv.secondary);
            if (ItemActive(att) && (att.itemId == "kingsrock" || att.itemId == "razorfang") && mv.category != "Status") {
                bool hasFlinch = false;
                for (const SecondaryData& s : subSecs) {
                    if (s.volatileStatus == "flinch") { hasFlinch = true; break; }
                }
                if (!hasFlinch || flingFlinchSecondary) {
                    SecondaryData fl;
                    fl.chance = 10;
                    fl.volatileStatus = "flinch";
                    fl.present = true;
                    subSecs.push_back(fl);
                }
            }
            for (const SecondaryData& sec : subSecs) {
                const int rollSec = rng.Random(100);
                if (rollSec < sec.chance && !sec.selfBoosts.empty() && !att.fainted) {
                    ApplyBoosts(user, sec.selfBoosts, mv.id, user);
                }
            }
        };

        // Dano fijo / callbacks de M1l-d: sin critico, randomizer, STAB, tipos ni quemadura.
        // OHKO (PS maximos del objetivo, pasado por Focus Sash/Endure), Seismic Toss/Night Shade/Dragon Rage,
        // Endeavor, Super Fang/Ruination/Nature's Madness, Psywave, Final Gambit, Metal Burst/Comeuppance
        // (1.5 x ultimo dano rival este turno), Counter/Mirror Coat (2 x ultimo golpe del tipo adecuado).
        int fixedDmg = -1;
        bool finalGambitFaint = false;
        if (ohkoMove && mv.fixedDamage == -1) {
            fixedDmg = def.stats[StatHp];
        } else if (mv.fixedDamage != -1) {
            fixedDmg = (mv.fixedDamage == -2) ? att.level : mv.fixedDamage;
        } else if (mv.id == "endeavor") {
            // Revision M1l-d: Showdown usa target.getUndynamaxedHP() (sin el PS doblado de Dynamax).
            fixedDmg = UndynamaxedHp(def) - att.hp;
            if (fixedDmg < 1) fixedDmg = 1;
        } else if (mv.id == "superfang" || mv.id == "ruination" || mv.id == "naturesmadness") {
            const int undyn = UndynamaxedHp(def);
            fixedDmg = undyn / 2;
            if (fixedDmg < 1) fixedDmg = 1;
        } else if (mv.id == "psywave") {
            const int r = rng.Random(50, 151);
            fixedDmg = static_cast<int>((static_cast<long long>(r) * att.level) / 100);
            if (fixedDmg < 1) fixedDmg = 1;
        } else if (mv.id == "finalgambit") {
            fixedDmg = att.hp;
            finalGambitFaint = true;
        } else if (mv.id == "metalburst" || mv.id == "comeuppance") {
            fixedDmg = att.lastDamagedByDamage * 3 / 2;
            if (fixedDmg < 1) fixedDmg = 1;
        } else if (mv.id == "counter") {
            fixedDmg = att.counterDamage > 0 ? att.counterDamage : 1;
        } else if (mv.id == "mirrorcoat") {
            fixedDmg = att.mirrorCoatDamage > 0 ? att.mirrorCoatDamage : 1;
        }
        // Dano fijo (Seismic Toss = nivel, Dragon Rage = 40, Guardian of Alola) y callbacks M1l-d: sin critico,
        // randomizer, STAB, tipos ni quemadura.
        if (mv.fixedDamage != -1 || guardian || fixedDmg >= 0) {

            if (guardian && guardianZBroken) {
                Event zb;
                zb.type = EventType::ZBroken;
                zb.side = foe;
                zb.slot = foeSlot;
                zb.otherSide = side;
                zb.otherSlot = slot;
                zb.moveId = mv.id;
                Emit(zb);
            }
            int dmg = guardian ? guardianDmg : fixedDmg;
            // Final Gambit: damageCallback hace damage = PS del usuario y pokemon.faint() antes de aplicar el dano.
            if (finalGambitFaint) {
                att.hp = 0;
                NoteFaint(side);
                att.fainted = true;
            }
            // Sustituto (onTryPrimaryHit): el dano fijo se capa al PS del sustituto; sin critico/randomizer.
            if (def.subHp >= 0 && !mv.bypassSub && OnTryHitTargetsFoe(mv.target)) {
                ApplySubstituteDamage(user, target, mv, dmg);
                if (finalGambitFaint) {
                    Event ff;
                    ff.type = EventType::Faint;
                    ff.side = side;
                    ff.slot = slot;
                    Emit(ff);
                    OnAnyFaint(side);
                }
                turnMoveResult[side][slot] = 1;
                applySubMoveEffects(); // secondaries/King's Rock/Razor Fang tambien contra el sustituto (Random(100))
                if (!sheerForceMove && !att.fainted && ItemActive(att) && att.itemId == "throatspray" && mv.sound) {
                    ConsumeUseItem(user, "throatspray", data.items.at("throatspray").boosts);
                }
                if (!sheerForceMove) ApplyLifeOrbRecoil(user); // AfterMoveSecondarySelf: el movimiento tuvo exito
                return;
            }
            // Endure (onDamagePriority -10) antes que Sturdy (-30) y Banda Focus (-40): si el dano es letal y hay
            // Endure activo, se activa Endure y el dano queda en hp - 1 (Sturdy/Banda Focus no se gastan).
            if (def.protectKind == "endure" && dmg >= def.hp) {
                Event ea;
                ea.type = EventType::Activate;
                ea.side = foe;
                ea.slot = foeSlot;
                ea.otherSide = side;
                ea.otherSlot = slot;
                ea.moveId = mv.id;
                ea.text = "endure";
                Emit(ea);
                dmg = def.hp - 1;
            }
            // Sturdy (onDamagePriority -30): a PS lleno y dano de movimiento >= PS sobrevive con 1 PS.
            if (EffAbility(def) == "sturdy" && def.hp == def.stats[StatHp] && dmg >= def.hp) dmg = def.hp - 1;
            // Banda Focus: a PS lleno sobrevive con 1 PS y se consume (Klutz la anula; no se consume si Endure o
            // Sturdy ya salvaron).
            if (ItemActive(def) && def.itemId == "focussash" && def.hp >= def.stats[StatHp] && dmg >= def.hp) {
                dmg = def.hp - 1;
                def.itemId.clear();
                if (EffAbility(def) == "unburden") def.unburdenActive = true;
            }
            // Banda Focus (onDamage): tira siempre Random(10); raw 0 y dano letal salva con 1 PS (Klutz la anula).
            if (ItemActive(def) && def.itemId == "focusband") {
                const int fb = rng.Random(10);
                if (fb == 0 && dmg >= def.hp) dmg = def.hp - 1;
            }
            // Final Gambit: damageCallback hace damage = PS del usuario y pokemon.faint() antes de aplicar el dano.
            if (finalGambitFaint) {
                att.hp = 0;
                NoteFaint(side);
                att.fainted = true;
            }
            const int hpBeforeFix = def.hp;
            def.hp -= dmg;
            if (def.hp < 0) def.hp = 0;
            const int dealtFix = hpBeforeFix - def.hp;
            Event fd;
            fd.type = EventType::Damage;
            fd.side = foe;
            fd.slot = foeSlot;
            fd.otherSide = side;
            fd.otherSlot = slot;
            fd.moveId = mv.id;
            fd.value = dealtFix;
            Emit(fd);
            if (finalGambitFaint) {
                Event ff;
                ff.type = EventType::Faint;
                ff.side = side;
                ff.slot = slot;
                Emit(ff);
                OnAnyFaint(side);
            }
            def.hurtThisTurn = true;
            def.hitByFoeThisTurn = true;
            // M1l-e: evento Hit de focuspunch: un movimiento danino que acierta al usuario le hace perder el foco.
            if (def.focusPunch) def.focusPunchLost = true;
            // El dano fijo tambien cuenta como golpe recibido para Rage Fist (Showdown hitStepMoveHitLoop).
            def.timesAttacked++;
            def.lastFoeAttackerSide = side;
            def.lastFoeAttackerSlot = slot;
            RecordFoeDamage(target, mv, dealtFix);
            turnMoveResult[side][slot] = 1;
            // Hit (Sticky Barb), secondaries (King's Rock/Razor Fang) y DamagingHit (Casco, Jaboca/Rowap, globo...).
            if (ItemActive(def) && def.itemId == "stickybarb" && att.itemId.empty() && !att.fainted && mv.contact &&
                EffAbility(att) != "longreach" && !(ItemActive(att) && att.itemId == "protectivepads") &&
                !(ItemActive(att) && att.itemId == "punchingglove" && mv.punch)) {
                def.itemId.clear();
                if (EffAbility(def) == "unburden") def.unburdenActive = true;
                att.itemId = "stickybarb";
            }
            runSecondaries();
            def.healBerryBlock = (EffAbility(def) == "berserk" || EffAbility(def) == "angershell") &&
                                 !(sheerForceMove && EffAbility(att) == "sheerforce");
            runDamagingHit(true, 0.0, dealtFix);
            RunUpdate();
            // AfterMoveSecondary (Berserk/Anger Shell y Kee/Maranga) si el objetivo sobrevive; se omite con Sheer Force.
            if (!sheerForceMove && def.hp > 0 && dealtFix > 0 &&
                (EffAbility(def) == "berserk" || EffAbility(def) == "angershell")) {
                const int half = def.stats[StatHp] / 2;
                if (def.hp <= half && def.hp + dealtFix > half) {
                    std::map<std::string, int> b;
                    if (EffAbility(def) == "berserk") {
                        b["spa"] = 1;
                    } else {
                        b["atk"] = 1; b["spa"] = 1; b["spe"] = 1; b["def"] = -1; b["spd"] = -1;
                    }
                    ApplyBoosts(target, b, "", target);
                }
            }
            def.healBerryBlock = false;
            if (!sheerForceMove) tryKeeMaranga(target);
            if (def.hp == 0) {
                NoteFaint(foe);
                def.fainted = true;
                Event f;
                f.type = EventType::Faint;
                f.side = foe;
                f.slot = foeSlot;
                Emit(f);
                // M1l-b: Destiny Bond (onFaint): si el objetivo cae por este movimiento rival, el atacante tambien cae
                // (salvo que el atacante este Dynamaxed: Showdown lo hace inmune a Destiny Bond).
                if (def.destinyBond && !att.dynamaxed) {
                    Event a;
                    a.type = EventType::Activate;
                    a.side = foe;
                    a.slot = foeSlot;
                    a.otherSide = side;
                    a.otherSlot = slot;
                    a.moveId = mv.id;
                    a.text = "destinybond";
                    Emit(a);
                    if (!att.fainted) {
                        att.hp = 0;
                        NoteFaint(side);
                        att.fainted = true;
                        Event fa;
                        fa.type = EventType::Faint;
                        fa.side = side;
                        fa.slot = slot;
                        Emit(fa);
                    }
                }
                OnAnyFaint(foe);
            }
            if (att.fainted || def.fainted) CheckWinner();
            if (def.fainted) OnSourceAfterFaint(user);
            // M1k: efectos de Max (si alguno tuviera dano fijo).
            if (am.isMax) ApplyMaxEffects(user, target, am, 1);
            // AfterMoveSecondarySelf: Shell Bell (totalDamage/8), Throat Spray (movimientos con sound) y Vidafera.
            // Se omite entero con Sheer Force (AfterMoveSecondarySelf no corre si move.hasSheerForce y el usuario
            // tiene Sheer Force).
            if (!sheerForceMove && !att.fainted && ItemActive(att) && att.itemId == "shellbell" && dealtFix > 0) {
                int heal = dealtFix / 8;
                if (heal < 1) heal = 1;
                HealMon(user, heal, "shellbell");
            }
            if (!sheerForceMove && !att.fainted && ItemActive(att) && att.itemId == "throatspray" && mv.sound) {
                ConsumeUseItem(user, "throatspray", data.items.at("throatspray").boosts);
            }
            // Vidasfera (AfterMoveSecondarySelf): tambien con dano fijo y aunque el golpe decida el combate.
            if (!sheerForceMove) ApplyLifeOrbRecoil(user);
            return;
        }

        // Potencia base: movimientos de potencia variable (Low Kick, Stored Power, Eruption, Hex...) o la de los datos.
        int faintedAllies = 0;
        for (const BattlePokemon& p : team[side]) {
            if (p.fainted) ++faintedAllies;
        }
        MoveContext mctx;
        mctx.faintedAllies = faintedAllies;
        mctx.movePp = att.pp[moveSlotIdx];
        mctx.targetNewlySwitched = def.newlySwitched;
        mctx.targetWillMove = WillMoveAt(target) && !def.fainted;
        mctx.magnitudeBp = magnitudeBp;
        // Beat Up (onModifyMove): aliados elegibles = usuario siempre + aliados no debilitados y sin estado, en el
        // orden de side.pokemon de Showdown (partyOrder: activo en [0], swaps al cambiar). BP por golpe = 5 + base Atk/10.
        const bool beatUpMove = (mv.id == "beatup");
        std::vector<int> beatUpAllies;
        if (beatUpMove) {
            for (int partyIdx : partyOrder[side]) {
                const BattlePokemon& p = team[side][partyIdx];
                if (partyIdx == active[side][slot] || (!p.fainted && p.status == Status::None)) beatUpAllies.push_back(partyIdx);
            }
        }
        if (!beatUpMove && EffectiveBasePower(data, att, def, mv, mctx, EffectiveWeather(), terrain) <= 0) {
            // Potencia variable aun no soportada (Bide...): falla sin tirada de dano.
            emitFailed("nobp");

            return;
        }
        // Numero de golpes: fijo (sin tirada) o [2,5] con la muestra de 20 de Showdown (7x2, 7x3, 3x4, 3x5) =>
        // Random(20). Loaded Dice: si la muestra da 2 o 3 (<4) tira ademas Random(2): 5 - Random(2); Population Bomb
        // (10 golpes) resta Random(7); y Skill Link (onModifyMove): multihit al maximo sin tirada; ambos eliminan multiaccuracy.
        int hits = 1;
        if (beatUpMove) {
            hits = static_cast<int>(beatUpAllies.size());
            if (hits < 1) hits = 1;
        } else if (mv.multihitMax > 1) {
            if (EffAbility(att) == "skilllink") {
                hits = mv.multihitMax;
            } else if (mv.multihitMin == mv.multihitMax) {
                hits = mv.multihitMin;
            } else if (mv.multihitMin == 2 && mv.multihitMax == 5) {
                const int r = rng.Random(20);
                hits = r < 7 ? 2 : (r < 14 ? 3 : (r < 17 ? 4 : 5));
                if (hits < 4 && ItemActive(att) && att.itemId == "loadeddice") hits = 5 - rng.Random(2);
            } else {
                hits = rng.Random(mv.multihitMin, mv.multihitMax + 1);
            }
        }
        if (!beatUpMove && hits == 10 && ItemActive(att) && att.itemId == "loadeddice") hits -= rng.Random(7);
        // M1k: tipos actuales del defensor (Tera) y Stellar contra objetivo teracristalizado = x2.
        double eff = MoveTypeEffectivenessWeather(data, mv, defTypesNow, EffectiveWeather());
        if (def.terastallized && mv.type == "stellar") eff = 2.0;
        // Scrappy / Mind's Eye: Normal y Lucha ignoran la inmunidad Fantasma (cuenta como neutro).
        if (eff <= 0.0 && (mv.type == "normal" || mv.type == "fighting") &&
            (EffAbility(att) == "scrappy" || EffAbility(att) == "mindseye")) {
            double e2 = 1.0;
            for (const std::string& dt : defTypesNow) {
                const TypeData& td = data.Type(dt);
                auto it = td.damageTaken.find(mv.type);
                double m = (it != td.damageTaken.end()) ? it->second : 1.0;
                if (m <= 0.0 && dt == "ghost") m = 1.0;
                e2 *= m;
            }
            eff = e2;
        }


        int totalActual = 0;
        int hitsDone = 0;
        int lastHitDealt = 0;
        int subHits = 0;
        DamageContext dctx; // contexto por uso (stellarBoosted persiste entre golpes del mismo movimiento)
        dctx.bypassProtect = am.bypassProtect && !guardian;
        dctx.ignoreAbility = am.ignoreAbility;
        dctx.sheerForce = am.sheerForce;
        dctx.multi = BuildMultiCalcContext(user, target, false);
        if (guardian) dctx.bypassProtect = false;
        for (int h = 0; h < hits; ++h) {
            // Multiaccuracy (Population Bomb, Triple Kick/Axel): cada golpe tras el primero tira su precision con
            // la tabla multiplicativa de Showdown (sin truncar); si falla, el movimiento se corta. Skill Link y
            // Loaded Dice eliminan multiaccuracy (una sola tirada de precision para todo el movimiento).
            if (h > 0 && mv.multiaccuracy && hasAcc && EffAbility(att) != "skilllink" &&
                !(ItemActive(att) && att.itemId == "loadeddice") &&
                EffAbility(att) != "noguard" && EffAbility(def) != "noguard") {
                // Showdown (hitStepMoveHitLoop): precision = move.accuracy con la tabla por etapas SIN truncar y
                // despues runEvent("ModifyAccuracy"), que solo aplica el modifier si el valor resultante es entero
                // (67.5 con evasion +1 no se toca: raw 67 acierta; 54 exacto -> 43).
                int accStageM = att.boosts[StatAccuracy];
                int evaStageM = def.boosts[StatEvasion];
                if (EffAbility(def) == "unaware") accStageM = 0;
                if (EffAbility(att) == "unaware") evaStageM = 0;
                const bool ignoreEvaM = mv.ignoreEvasion || EffAbility(att) == "keeneye" ||
                                        EffAbility(att) == "illuminate" || EffAbility(att) == "mindseye";
                double acc = MultiAccuracyPerHit(mv.accuracy, accStageM, evaStageM, ignoreEvaM);
                if (static_cast<double>(acc) > 0 && acc == static_cast<double>(static_cast<long long>(acc))) {
                    acc = static_cast<double>(ModifyAccuracyChain(data, att, def, mv, static_cast<int>(acc), EffectiveWeather(),
                                                                  WillMoveAt(target) && !def.fainted, am.ignoreAbility));
                }
                const int accRoll = rng.Random(100);
                if (!(static_cast<double>(accRoll) < acc)) {
                    Event e;
                    e.type = EventType::Miss;
                    e.side = side;
                    e.slot = slot;
                    e.otherSide = foe;
                    e.otherSlot = foeSlot;
                    e.moveId = mv.id;
                    Emit(e);
                    break;
                }
            }
            mctx.hitNumber = h + 1;
            int bp = 0;
            if (beatUpMove) {
                const int allyIdx = beatUpAllies[static_cast<size_t>(h < static_cast<int>(beatUpAllies.size()) ? h : 0)];
                // Revision M1l-d: Showdown usa set.species (especie base: baseSpeciesId) para el BP de Beat Up;
                // Mega/Primal/Ultra no cambian el BP (solo la especie actual si no hay baseSpeciesId).
                const BattlePokemon& allyMon = team[side][allyIdx];
                const SpeciesData& allySp = data.Species(allyMon.baseSpeciesId.empty() ? allyMon.speciesId : allyMon.baseSpeciesId);
                bp = 5 + allySp.baseStats.atk / 10;
            } else {
                bp = EffectiveBasePower(data, att, def, mv, mctx, EffectiveWeather(), terrain);
            }
            // Critico como Showdown getDamage: ModifyCritRatio (Super Luck +1; Merciless = 5 -> tope 4 si el
            // objetivo esta psn/tox, consume Random(1); Scope Lens/Razor Claw +1, Lucky Punch/Stick/Leek +2
            // condicional, Focus Energy/Lansat +2, capas G-Max Chi Strike +1), clamp 0..4; willCrit definido -> ese
            // valor sin tirada; si no, critRatio > 0 -> randomChance(1, critMult[critRatio]) con critMult gen 7+.
            // Battle Armor/Shell Armor corren en CriticalHit tras la tirada y la anulan (la tirada se consume igual).
            bool crit = false;
            if (mv.willCrit >= 0) {
                crit = (mv.willCrit == 1);
            } else {
                int critRatio = mv.critRatio + (ItemActive(att) ? CritItemBonus(att) : 0) + (att.focusEnergy ? 2 : 0) +
                                att.gmaxChiStrikeLayers;
                if (EffAbility(att) == "superluck") critRatio += 1;
                if (EffAbility(att) == "merciless" &&
                    (def.status == Status::Poison || def.status == Status::BadlyPoisoned)) critRatio = 5;
                if (critRatio < 0) critRatio = 0;
                if (critRatio > 4) critRatio = 4;
                if (critRatio > 0) {
                    static const int critMult[5] = {0, 24, 8, 2, 1};
                    crit = (rng.Random(critMult[critRatio]) < 1);
                }
            }
            if (crit && !am.ignoreAbility && (EffAbility(def) == "battlearmor" || EffAbility(def) == "shellarmor")) crit = false;
            const int roll = rng.Random(16);
            FieldMods field;
            field.terrain = terrain;
            field.reflect = sides[foe].reflectTurns > 0;
            field.lightScreen = sides[foe].lightScreenTurns > 0;
            field.auroraVeil = sides[foe].auroraVeilTurns > 0;
            // Revision M1a: si el golpe lo absorbe el sustituto, las bayas de resistencia del defensor no se aplican
            // ni se consumen (Showdown: !target.volatiles['substitute']); con bypasssub si (golpe al Pokemon real).
            const bool hitSubNow = def.subHp >= 0 && !mv.bypassSub && OnTryHitTargetsFoe(mv.target) && def.hp > 0;
            dctx.hitSubstitute = hitSubNow;
            // Analytic: ningun otro activo (aliados ni rivales) tiene movimiento pendiente en la cola.
            bool anyOtherPending = false;
            for (const SlotRef& os : ActiveSlots(false)) {
                if (os == user) continue;
                if (os.slot < activePerHalf && pendingMove[os.side][os.slot]) { anyOtherPending = true; break; }
            }
            field.analyticActive = !anyOtherPending;
            int dmg = CalcDamageEx(data, att, def, am, crit, roll, bp, EffectiveWeather(), field, dctx);

            // M1k: Z/Max que atraviesan Protect emiten -zbroken.
            if (dctx.bypassProtect) {
                Event zb;
                zb.type = EventType::ZBroken;
                zb.side = foe;
                zb.slot = foeSlot;
                zb.otherSide = side;
                zb.otherSlot = slot;
                zb.moveId = mv.id;
                Emit(zb);
            }
            if (crit) {
                Event e;
                e.type = EventType::Crit;
                e.side = foe;
                e.slot = foeSlot;
                e.otherSide = side;
                e.otherSlot = slot;
                e.moveId = mv.id;
                Emit(e);
            }
            if (eff != 1.0) {
                Event e;
                e.type = EventType::Effectiveness;
                e.side = foe;
                e.slot = foeSlot;
                e.otherSide = side;
                e.otherSlot = slot;
                e.moveId = mv.id;
                e.mult = eff;
                Emit(e);
            }
            // Sustituto (onTryPrimaryHit, prioridad -1): si el objetivo tiene sustituto y el movimiento no lo
            // ignora (flags.bypasssub; Infiltrator no modelado), el golpe va al sustituto. Critico y randomizer
            // ya se consumieron igual que en un golpe normal (getDamage de Showdown se llama completo).
            if (hitSubNow) {
                ApplySubstituteDamage(user, target, mv, dmg);
                ++subHits;
                turnMoveResult[side][slot] = 1;
                applySubMoveEffects();
                if (att.fainted) break; // el retroceso del golpe al sustituto puede debilitar al atacante
                continue;
            }
            // Endure (onDamagePriority -10) antes que Sturdy (-30) y Banda Focus (-40): si el dano es letal y hay
            // Endure activo, se activa Endure y el dano queda en hp - 1 (Sturdy/Banda Focus no se gastan; con hp 1
            // el dano es 0).
            if (def.protectKind == "endure" && dmg >= def.hp) {
                Event ea;
                ea.type = EventType::Activate;
                ea.side = foe;
                ea.slot = foeSlot;
                ea.otherSide = side;
                ea.otherSlot = slot;
                ea.moveId = mv.id;
                ea.text = "endure";
                Emit(ea);
                dmg = def.hp - 1;
            }
            // Sturdy (onDamagePriority -30): a PS lleno y dano de movimiento >= PS sobrevive con 1 PS.
            if (EffAbility(def) == "sturdy" && def.hp == def.stats[StatHp] && dmg >= def.hp) dmg = def.hp - 1;
            // Banda Focus: a PS lleno sobrevive con 1 PS y se consume (solo en el golpe; Klutz la anula; si Endure o
            // Sturdy salvan no se consume).
            if (ItemActive(def) && def.itemId == "focussash" && def.hp >= def.stats[StatHp] && dmg >= def.hp) {
                dmg = def.hp - 1;
                def.itemId.clear();
                if (EffAbility(def) == "unburden") def.unburdenActive = true;
            }
            // Banda Focus (onDamage): tira siempre Random(10); raw 0 y dano letal salva con 1 PS (no se consume; Klutz la anula).
            if (ItemActive(def) && def.itemId == "focusband") {
                const int fb = rng.Random(10);
                if (fb == 0 && dmg >= def.hp) dmg = def.hp - 1;
            }
            const int hpBefore = def.hp;
            def.hp -= dmg;
            if (def.hp < 0) def.hp = 0;
            const int dealt = hpBefore - def.hp;
            totalActual += dealt;
            lastHitDealt = dealt;
            ++hitsDone;
            Event d;
            d.type = EventType::Damage;
            d.side = foe;
            d.slot = foeSlot;
            d.otherSide = side;
            d.otherSlot = slot;
            d.moveId = mv.id;
            d.value = dmg;
            Emit(d);
            // Veces que le han acertado ataques (Rage Fist), una por golpe como Showdown; dano del rival este turno.
            def.timesAttacked++;
            def.hurtThisTurn = true;
            def.hitByFoeThisTurn = true;
            if (def.focusPunch) def.focusPunchLost = true; // M1l-e: Hit event de focuspunch (rompe el foco)
            def.lastFoeAttackerSide = side;
            def.lastFoeAttackerSlot = slot;
            RecordFoeDamage(target, mv, dealt);
            turnMoveResult[side][slot] = 1;
            // Anger Point (Hit): si el golpe fue critico y el portador sigue vivo, Atk +12 (tope +6).
            if (crit && def.hp > 0 && EffAbility(def) == "angerpoint") {
                std::map<std::string, int> b;
                b["atk"] = 12;
                ApplyBoosts(target, b, "", target);
            }
            // onHit de Fling: baya arrojada (se come en el objetivo: Sitrus/Lum/Oran modeladas) o White Herb
            // (quita bajadas de etapas del objetivo en silencio).
            if (!flingBerryItem.empty()) {
                EatFlingBerry(target, user, flingBerryItem);
            } else if (flingWhiteHerb) {
                for (int bi = StatAtk; bi < BoostCount; ++bi) {
                    if (def.boosts[bi] < 0) def.boosts[bi] = 0;
                }
            }
            // Hit event (Enigma Berry): tras el dano, si fue supereficaz neto y el portador sigue vivo, come la baya y
            // cura floor(maxPS/4) (min 1). En multigolpe se consume en el primer golpe supereficaz. Klutz/Unnerve la bloquean.
            if (def.hp > 0 && eff > 1.0 && ItemActive(def) && def.itemId == "enigmaberry" && !OpponentUnnerve(foe)) {
                def.itemId.clear();
                if (EffAbility(def) == "unburden") def.unburdenActive = true;
                int eh = BaseMaxHp(def) / 4;
                if (eh < 1) eh = 1;
                HealMon(target, eh, "enigmaberry");
            }
            // Sticky Barb (onHit): si el objetivo la lleva y el atacante no tiene objeto (y el contacto es real:
            // Protective Pads / Punching Glove lo evitan), se transfiere al atacante.
            if (ItemActive(def) && def.itemId == "stickybarb" && att.itemId.empty() && !att.fainted && mv.contact &&
                EffAbility(att) != "longreach" && !(ItemActive(att) && att.itemId == "protectivepads") &&
                !(ItemActive(att) && att.itemId == "punchingglove" && mv.punch)) {
                def.itemId.clear();
                if (EffAbility(def) == "unburden") def.unburdenActive = true;
                att.itemId = "stickybarb";
            }
            // onHit de Wake-Up Slap (despierta) y Smelling Salts (cura paralisis) tras el golpe y antes del secundario.
            if (def.hp > 0) {
                if (mv.id == "wakeupslap" && def.status == Status::Sleep) {
                    def.status = Status::None;
                    emitCured(target, Status::Sleep, mv.id);
                } else if (mv.id == "smellingsalts" && def.status == Status::Paralysis) {
                    def.status = Status::None;
                    emitCured(target, Status::Paralysis, mv.id);
                }
            }
            // Clear Smog (onHit): tras el dano limpia todas las etapas del objetivo (tambien si lo debilita);
            // el usuario conserva las suyas.
            if (mv.id == "clearsmog") {
                for (int bi = 0; bi < BoostCount; ++bi) def.boosts[bi] = 0;
                Event cb;
                cb.type = EventType::ClearBoosts;
                cb.side = foe;
                cb.otherSide = side;
                cb.moveId = mv.id;
                cb.text = "target";
                Emit(cb);
            }
            // M1l-f: onHit de Showdown (runMoveEffects, antes de selfDrops/secondaries y aunque el objetivo caiga).
            // - Jaw Lock: atrapa al usuario (ligado al objetivo) y al objetivo (ligado al usuario).
            // - Thousand Waves: atrapa al objetivo si el usuario sigue activo (sin resultado: no falla si ya estaba).
            if (mv.id == "jawlock") {
                AddBoundTrap(user, target, mv.id);
                AddBoundTrap(target, user, mv.id);
            } else if (mv.id == "thousandwaves") {
                if (!att.fainted) AddBoundTrap(target, user, mv.id);
            } else if (mv.id == "incinerate") {
                // Quema bayas y gemas del objetivo (tambien si el golpe lo debilita; no es silencioso).
                const ItemData* dit = FindItem(data, def.itemId);
                if (dit && (dit->isBerry || dit->isGem)) {
                    const std::string item = def.itemId;
                    def.itemId.clear();
                    if (EffAbility(def) == "unburden") def.unburdenActive = true;
                    def.choiceLockSlot = -1;
                    Event it;
                    it.type = EventType::Item;
                    it.side = foe;
                    it.otherSide = side;
                    it.moveId = mv.id;
                    it.text = item;
                    it.value = 0;
                    Emit(it);
                }
            } else if (mv.id == "sappyseed") {
                // M1l-f/M1l-b: onHit de Sappy Seed: si el objetivo sigue vivo, no es Planta y no tiene ya Leech Seed,
                // aplica Leech Seed (addVolatile falla en silencio si ya estaba: el movimiento no falla). El sub no llega aqui.
                if (def.hp > 0 && !def.leechSeed && !HasCurrentType(data, def, "grass")) {
                    def.leechSeed = true;
                    Event v;
                    v.type = EventType::Volatile;
                    v.side = foe;
                    v.otherSide = side;
                    v.moveId = mv.id;
                    v.text = "leechseed";
                    v.value = 1;
                    Emit(v);
                }
            } else if (mv.id == "pluck" || mv.id == "bugbite") {
                // Roba y come la baya del objetivo (onEat sobre el usuario).
                const ItemData* dit = FindItem(data, def.itemId);
                if (!att.fainted && dit && dit->isBerry) {
                    const std::string item = def.itemId;
                    def.itemId.clear();
                    if (EffAbility(def) == "unburden") def.unburdenActive = true;
                    def.choiceLockSlot = -1;
                    Event it;
                    it.type = EventType::Item;
                    it.side = foe;
                    it.otherSide = side;
                    it.moveId = mv.id;
                    it.text = item;
                    it.value = 0;
                    Emit(it);
                    EatBerryOn(user, item, mv.id);
                }
            }
            // M1l-b: trampas parciales (volatileStatus "partiallytrapped" de Showdown en runMoveEffects, tras el
            // dano y antes de self/secondaries): solo si el objetivo sobrevivio y no tenia ya la trampa. Si ya
            // estaba atrapado no se refresca la duracion ni se consume Random(5,7) (addVolatile devuelve false);
            // si el objetivo cae con el golpe tampoco se tira duracion; el golpe absorbido por el sustituto no
            // llega aqui. Ghost recibe el volatil y los tics de dano, pero no queda atrapado (IsTrapped).
            if (mv.volatileStatus == "partiallytrapped" && def.hp > 0 && def.partialTrapTurns == 0) {
                int turns = 0;
                if (ItemActive(att) && att.itemId == "gripclaw") {
                    turns = 8;
                } else {
                    turns = rng.Random(5, 7); // durationCallback de Showdown: random(5,7) -> 5 o 6
                }
                def.partialTrapTurns = turns;
                def.partialTrapMove = mv.id;
                def.partialTrapDivisor = (ItemActive(att) && att.itemId == "bindingband") ? 6 : 8;
                def.partialTrapSourceSide = side;
                def.partialTrapSourceTeam = active[side][slot];
                Event a;
                a.type = EventType::Activate;
                a.side = foe;
                a.slot = foeSlot;
                a.otherSide = side;
                a.otherSlot = slot;
                a.moveId = mv.id;
                a.text = "partiallytrapped";
                a.value = turns;
                Emit(a);
                Event v;
                v.type = EventType::Volatile;
                v.side = foe;
                v.slot = foeSlot;
                v.otherSide = side;
                v.otherSlot = slot;
                v.moveId = mv.id;
                v.text = "partiallytrapped";
                v.value = turns;
                Emit(v);
            }
            // Self de nivel superior (Close Combat, Overheat, Diamond Storm...): Showdown tira Random(100)
            // siempre que exista self.boosts; con self.chance solo se aplica si la tirada < chance. Serene Grace
            // dobla self.chance si es verdadero (p. ej. Diamond Storm 50 -> 100).
            if (!mv.selfBoosts.empty()) {
                int selfChance = mv.selfChance;
                if (EffAbility(att) == "serenegrace" && selfChance > 0) selfChance *= 2;
                const int selfRoll = rng.Random(100);
                if (selfChance < 0 || selfRoll < selfChance) ApplyBoosts(user, mv.selfBoosts, mv.id, user);
            }
            runSecondaries();
            // M1l-e: forceSwitch (phazing: Dragon Tail, Circle Throw): Showdown lo resuelve dentro de spreadMoveHit,
            // tras el dano/efectos y ANTES de DamagingHit (Casco Dentado). Se marca el flag si el objetivo sigue
            // vivo, el usuario sigue vivo en este punto y hay banca; el drag se ejecuta al final de la accion
            // (aunque luego el usuario caiga por Casco Dentado, como en Showdown 0.11.11). Si el golpe fue al
            // sustituto no se llega aqui (continue arriba) y no hay arrastre.
            if (mv.forceSwitch && def.hp > 0 && !att.fainted && AnyAliveBench(foe)) {
                if (EffAbility(def) == "guarddog") {
                    Event a;
                    a.type = EventType::Activate;
                    a.side = foe;
                    a.slot = foeSlot;
                    a.otherSide = side;
                    a.otherSlot = slot;
                    a.moveId = mv.id;
                    a.text = "guarddog";
                    Emit(a);
                } else {
                    def.forceSwitchFlag = true;
                }
            }
            // DamagingHit: habilidades order 1, Casco Dentado, Weakness Policy, bulbos, Jaboca/Rowap, globo, etc.
            runDamagingHit(false, eff, totalActual);
            // Update de Showdown tras el golpe (eachEvent("Update") dentro de hitStepMoveHitLoop). Berserk/Anger
            // Shell bloquean las bayas curativas en este Update (golpe unico y sin Sheer Force) hasta AfterMoveSecondary.
            def.healBerryBlock = (EffAbility(def) == "berserk" || EffAbility(def) == "angershell") &&
                                 mv.multihitMax <= 1 && !(sheerForceMove && EffAbility(att) == "sheerforce");
            RunUpdate();
            if (def.hp == 0 || att.fainted) break; // el multi-golpe se corta si cae el objetivo o el atacante
        }
        // Rapid Spin / Mortal Spin (onAfterHit de Showdown): tras golpear con dano limpia Leech Seed, las trampas
        // del lado del usuario y partiallytrapped (tambien si el golpe debilita; el atacante debe seguir vivo).
        // AfterSubDamage (golpe absorbido por sustituto) ya se aplica dentro de ApplySubstituteDamage.
        if ((mv.id == "rapidspin" || mv.id == "mortalspin") && hitsDone > 0 && !att.fainted && !am.sheerForce) {
            RunSpinCleanup(user, mv.id);
        }
        // M1l-f: onAfterHit (Showdown AfterHit: tras DamagingHit y solo si el usuario sigue vivo; se ejecuta tambien
        // si el golpe debilito al objetivo). No corre si el golpe fue absorbido por sustituto (hitsDone == 0).
        if (hitsDone > 0 && !att.fainted) {
            if (mv.id == "knockoff") {
                if (!def.itemId.empty()) {
                    const std::string item = def.itemId;
                    def.itemId.clear();
                    if (EffAbility(def) == "unburden") def.unburdenActive = true;
                    def.choiceLockSlot = -1;
                    Event it;
                    it.type = EventType::Item;
                    it.side = foe;
                    it.otherSide = side;
                    it.moveId = mv.id;
                    it.text = item;
                    it.value = 0;
                    Emit(it);
                }
            } else if (mv.id == "thief" || mv.id == "covet") {
                if (att.itemId.empty() && !att.gemActive && !def.itemId.empty()) {
                    const std::string item = def.itemId;
                    def.itemId.clear();
                    if (EffAbility(def) == "unburden") def.unburdenActive = true;
                    def.choiceLockSlot = -1;
                    att.itemId = item;
                    att.choiceLockSlot = -1;
                    if (mv.id == "thief") {
                        Event lost;
                        lost.type = EventType::Item;
                        lost.side = foe;
                        lost.otherSide = side;
                        lost.moveId = mv.id;
                        lost.text = item;
                        lost.value = 0;
                        Emit(lost);
                    }
                    Event got;
                    got.type = EventType::Item;
                    got.side = side;
                    got.otherSide = foe;
                    got.moveId = mv.id;
                    got.text = item;
                    got.value = 1;
                    Emit(got);
                }
            } else if (mv.id == "stoneaxe") {
                if (!am.sheerForce) ApplySideCondition(foe, "stealthrock", user, mv.id);
            } else if (mv.id == "ceaselessedge") {
                if (!am.sheerForce) ApplySideCondition(foe, "spikes", user, mv.id);
            } else if (mv.id == "coreenforcer") {
                TryGastroAcid(user, target);
            } else if (mv.id == "fellstinger") {
                // onAfterMoveSecondarySelf: +3 Atk si el objetivo cae con el golpe.
                if (def.fainted || def.hp <= 0) {
                    std::map<std::string, int> b;
                    b["atk"] = 3;
                    ApplyBoosts(user, b, mv.id, user);
                }
            }
        }
        // Steel Roller (onHit / onAfterSubDamage de Showdown): tras golpear con dano (o al sustituto) limpia el
        // terreno (tambien si debilita; no si fallo/immune).
        if (mv.id == "steelroller" && (hitsDone > 0 || subHits > 0)) {
            ClearTerrain(mv.id);
        }
        // M1k: Tera Blast Stellar (move.self = {boosts:{atk:-1,spa:-1}}): tirada Random(100) de selfDrops y descenso.
        if (am.teraBlastStellarDrop && (hitsDone > 0 || subHits > 0)) {
            (void)rng.Random(100);
            if (!att.fainted) {
                std::map<std::string, int> drop;
                drop["atk"] = -1;
                drop["spa"] = -1;
                ApplyBoosts(user, drop, mv.id, user);
            }
        }
        // M1k: efectos de Z especificos tras golpear (solo si el movimiento ha golpeado con dano).
        if (am.isSpecificZ && (hitsDone > 0 || subHits > 0)) {
            if (mv.id == "genesissupernova") {
                SetTerrain(Terrain::Psychic, 5, side, mv.id);
            } else if (mv.id == "splinteredstormshards") {
                ClearTerrain(mv.id);
            }
        }
        // Descongelar al objetivo DESPUES del secundario (Showdown onDamagingHit): tipo Fuego o thawsTarget (Scald...).
        if (hitsDone > 0 && def.hp > 0 && (mv.type == "fire" || mv.thawsTarget) && def.status == Status::Freeze) {
            def.status = Status::None;
            emitCured(target, Status::Freeze, mv.id);
        }
        if (def.hp == 0) {
            NoteFaint(foe);
            def.fainted = true;
            Event f;
            f.type = EventType::Faint;
            f.side = foe;
            f.slot = foeSlot;
            Emit(f);
            // M1l-b: Destiny Bond (onFaint): si el objetivo cae por este movimiento rival, el atacante tambien cae
            // (salvo que el atacante este Dynamaxed: Showdown lo hace inmune a Destiny Bond).
            if (def.destinyBond && !att.dynamaxed) {
                Event a;
                a.type = EventType::Activate;
                a.side = foe;
                a.slot = foeSlot;
                a.otherSide = side;
                a.otherSlot = slot;
                a.moveId = mv.id;
                a.text = "destinybond";
                Emit(a);
                if (!att.fainted) {
                    att.hp = 0;
                    NoteFaint(side);
                    att.fainted = true;
                    Event fa;
                    fa.type = EventType::Faint;
                    fa.side = side;
                    fa.slot = slot;
                    Emit(fa);
                }
            }
            OnAnyFaint(foe);
        }
        if (att.fainted || def.fainted) CheckWinner();
        if (def.fainted) OnSourceAfterFaint(user);
        // selfBoost (Scale Shot, Clanging Scales...): una sola vez tras acertar el movimiento y sin tirada, pero
        // Showdown no lo aplica si el movimiento debilita al objetivo (moveResult falso). Se aplica tambien si
        // el golpe fue absorbido por el sustituto (moveResult true).
        if ((hitsDone > 0 || subHits > 0) && !att.fainted && !def.fainted && !mv.selfBoostBoosts.empty()) {
            ApplyBoosts(user, mv.selfBoostBoosts, mv.id, user);
        }
        // M1k: efectos de Max/G-Max (self.onHit / onHit) si el movimiento ha golpeado con dano.
        // Revision M1k: Z/Max que atraviesan un escudo disparan tambien su efecto de contacto (onHit del escudo).
        if (!bypassedShield.empty() && (hitsDone > 0 || subHits > 0) && !att.fainted) applyShieldContact(bypassedShield);
        if (am.isMax && (hitsDone > 0 || subHits > 0)) ApplyMaxEffects(user, target, am, hitsDone + subHits);
        // Drenaje (Gen 5+: round(dano real * num / den)) y retroceso (clamp(round(...), 1)); dano real total.
        // Se omiten si el combate ya se decidio (regla M1c), si el atacante cayo (p. ej. Casco Dentado) o si no
        // hubo dano real (solo sustituto o Endure a 1 PS: los golpes al sustituto ya aplicaron su retroceso/drenaje).
        if (winner < 0 && !att.fainted && totalActual > 0) {
        if (mv.drainNum > 0) {
            int heal = RoundRatio(static_cast<long long>(totalActual) * mv.drainNum, mv.drainDen);
            if (heal <= 0) heal = 1; // heal de Showdown: minimo 1 si hay dano real
            if (heal > 0) {
                if (EffAbility(def) == "liquidooze") {
                    // Liquid Ooze (onSourceTryHeal): el drenaje dana al usuario en vez de curarlo, con el heal base
                    // (Big Root no lo aumenta; Magic Guard lo bloquea; salta aunque el usuario este a PS lleno).
                    IndirectDamage(user, heal, "liquidooze");
                } else {
                    // Big Root (onTryHeal): drenaje x5324/4096; no afecta a Shell Bell, Restos ni bayas (Klutz lo anula).
                    if (ItemActive(att) && att.itemId == "bigroot") heal = ModifyDamage(heal, 5324);
                    const int before = att.hp;
                    att.hp += heal;
                    const int maxHp = att.stats[StatHp];
                    if (att.hp > maxHp) att.hp = maxHp;
                    const int healed = att.hp - before;
                    if (healed > 0) {
                        Event h;
                        h.type = EventType::Drain;
                        h.side = side;
                        h.slot = slot;
                        h.moveId = mv.id;
                        h.value = healed;
                        Emit(h);
                    }
                }
            }
        }
        if (mv.recoilNum > 0 && EffAbility(att) != "rockhead" && EffAbility(att) != "magicguard") {
            int recoil = RoundRatio(static_cast<long long>(totalActual) * mv.recoilNum, mv.recoilDen);
            if (recoil < 1) recoil = 1;
            if (ItemActive(att) && att.itemId == "focusband") rng.Random(10); // retroceso: tira Random(10) pero no puede salvar
            att.hp -= recoil;
            if (att.hp < 0) att.hp = 0;
            Event rc;
            rc.type = EventType::Recoil;
            rc.side = side;
            rc.slot = slot;
            rc.moveId = mv.id;
            rc.value = recoil;
            Emit(rc);
            att.hurtThisTurn = true; // el retroceso es dano recibido este turno (Showdown damage())
            if (att.hp == 0) {
                NoteFaint(side);
                att.fainted = true;
                Event f;
                f.type = EventType::Faint;
                f.side = side;
                f.slot = slot;
                Emit(f);
                OnAnyFaint(side);
                CheckWinner();
            }
            }
        }
        // eachEvent("Update") tras el retroceso (linea 868 de hitStepMoveHitLoop) y despues AfterMoveSecondary
        // (Berserk/Anger Shell, Kee/Maranga) antes de AfterMoveSecondarySelf (Vidafera / Shell Bell / Throat Spray).
        if (winner < 0) {
            RunUpdate();
            // AfterMoveSecondary: Berserk / Anger Shell al cruzar <= maxPS/2 (dano total en multigolpe, ultimo golpe
            // en golpe unico); se omite entero con Sheer Force; no salta con dano residual ni si el portador cayo.
            if (!sheerForceMove && def.hp > 0 && totalActual > 0 &&
                (EffAbility(def) == "berserk" || EffAbility(def) == "angershell")) {
                const int thresholdDmg = (mv.multihitMax > 1) ? totalActual : lastHitDealt;
                const int half = def.stats[StatHp] / 2;
                if (def.hp <= half && def.hp + thresholdDmg > half) {
                    std::map<std::string, int> b;
                    if (EffAbility(def) == "berserk") {
                        b["spa"] = 1;
                    } else {
                        b["atk"] = 1; b["spa"] = 1; b["spe"] = 1; b["def"] = -1; b["spd"] = -1;
                    }
                    ApplyBoosts(target, b, "", target);
                }
            }
            if (!sheerForceMove && hitsDone > 0) tryKeeMaranga(target);
        }
        def.healBerryBlock = false;
        // AfterMoveSecondarySelf: Shell Bell (totalDamage/8, min 1) y Throat Spray (movimientos con sound). Se omite
        // entero con Sheer Force (AfterMoveSecondarySelf no corre si move.hasSheerForce y el usuario tiene Sheer Force).
        if (!sheerForceMove && hitsDone > 0 && !att.fainted && ItemActive(att) && att.itemId == "shellbell" && totalActual > 0) {
            int heal = totalActual / 8;
            if (heal < 1) heal = 1;
            HealMon(user, heal, "shellbell");
        }
        if (!sheerForceMove && (hitsDone > 0 || subHits > 0) && !att.fainted && ItemActive(att) && att.itemId == "throatspray" && mv.sound) {
            ConsumeUseItem(user, "throatspray", data.items.at("throatspray").boosts);
        }
        // Vidasfera (AfterMoveSecondarySelf): retroceso 1/10 tras el movimiento aunque el golpe decida el combate
        // (sonda life_orb_ko) o lo absorba el sustituto (moveResult true); Magic Guard lo bloquea; Sheer Force lo
        // omite (pero mantiene el +5324/4096 de dano); Klutz la anula.
        if (!sheerForceMove && (hitsDone > 0 || subHits > 0)) ApplyLifeOrbRecoil(user);
        // M1l-e: selfSwitch (U-turn, Volt Switch, Flip Turn): pivote solo si el movimiento tuvo exito (dano real o
        // al sustituto) y el usuario sigue vivo (si cae por Casco Dentado/Vidasfera/retroceso no hay pivote; si
        // debilita al objetivo, si lo hay). Un Z/Max no conserva selfSwitch en su ActiveMove.
        if (mv.selfSwitch && (hitsDone > 0 || subHits > 0) && !att.fainted && AnyAliveBench(side)) {
            actionSelfSwitch = true;
            actionSelfSwitchSide = side;
            actionSelfSwitchSlot = slot;
            actionSelfSwitchKind = mv.selfSwitchKind.empty() ? "true" : mv.selfSwitchKind;
            actionSelfSwitchMoveId = mv.id;
        }
        return;
    }
    // --- Movimientos de estado ---
    const int tgt = ResolveTargetSide(mv.target, side);
    SlotRef effectTarget = target;
    if (mv.target == "self" || mv.target == "allies" || mv.target == "allyTeam" ||
        mv.target == "adjacentAllyOrSelf" || mv.target == "allySide") {
        effectTarget = user;
    }
    if (format == cc::Format::Singles && mv.target == "adjacentAlly") {
        Event e;
        e.type = EventType::Failed;
        e.side = side;
        e.slot = slot;
        e.otherSide = target.Valid() ? target.side : -1;
        e.otherSlot = target.Valid() ? target.slot : -1;
        e.moveId = mv.id;
        e.text = "notarget";
        Emit(e);
        return;
    }

    // M1l-b: onTryHit de Yawn (dentro de spreadMoveHit, antes de la intercepcion del sustituto): falla si el
    // objetivo ya tiene estado primario (accuracy true: sin tirada). Un objetivo sin estado pero con sustituto cae
    // en la intercepcion del sustituto (mas abajo).
    if (mv.id == "yawn" && OnTryHitTargetsFoe(mv.target) && def.status != Status::None) {
        Event e;
        e.type = EventType::Failed;
        e.side = side;
        e.slot = slot;
        e.otherSide = foe;
        e.otherSlot = foeSlot;
        e.moveId = mv.id;
        e.text = "yawn";
        Emit(e);
        return;
    }

    // onTryHit propio de Substitute (target self): falla si ya hay sustituto o si hp <= maxPS/4 (o maxPS === 1).
    // En Showdown falla con -fail y [still] y el movimiento cuenta como fallido (moveThisTurnResult = false).
    if (mv.id == "substitute") {
        if (att.subHp >= 0) {
            Event e;
            e.type = EventType::Failed;
            e.side = side;
            e.slot = slot;
            e.otherSide = foe;
            e.otherSlot = foeSlot;
            e.moveId = mv.id;
            e.text = "substitute";
            Emit(e);
            return;
        }
        if (att.stats[StatHp] <= 1 || att.hp <= att.stats[StatHp] / 4) {
            Event e;
            e.type = EventType::Failed;
            e.side = side;
            e.slot = slot;
            e.otherSide = foe;
            e.otherSlot = foeSlot;
            e.moveId = mv.id;
            e.text = "weak";
            Emit(e);
            return;
        }
    }

    // Sustituto contra movimientos de estado de objetivo rival que no lo ignoran (sin flags.bypasssub): la
    // precision ya se consumo arriba; Showdown emite -fail Mew y no aplica efectos. Verificado en Showdown
    // 0.11.11: aun con el -fail, moveThisTurnResult queda en exito (true), no fallido (el golpe al sustituto
    // devuelve damage 0 y trySpreadMoveHit retorna true).
    if (OnTryHitTargetsFoe(mv.target) && !mv.bypassSub && def.subHp >= 0 && def.hp > 0) {
        Event e;
        e.type = EventType::Failed;
        e.side = side;
        e.slot = slot;
        e.otherSide = foe;
        e.otherSlot = foeSlot;
        e.moveId = mv.id;
        e.text = "substitute";
        Emit(e);
        turnMoveResult[side][slot] = 1;
        return;
    }

    // M1l-e: Shed Tail (target self, accuracy true): onTryHit exige banca viva, no tener ya sustituto y
    // hp > ceil(maxPS/2) (si no, -fail y fallido). Con exito: onStart de substitute (subHp = floor(maxPS/4),
    // Volatile "substitute" con moveId "shedtail"; quita partiallytrapped en silencio) y onHit
    // directDamage(ceil(maxPS/2)) (Damage text "substitute"); selfSwitch "shedtail": el entrante copia SOLO el
    // sustituto con su PS restante (SwitchIn copyKind == "shedtail"), sin boosts ni otros volatiles.
    if (mv.id == "shedtail") {
        if (!AnyAliveBench(side) || att.fainted) {
            emitFailed("noeffect");
            return;
        }
        if (att.subHp >= 0) {
            emitFailed("substitute");
            return;
        }
        const int ceilHalf = (att.stats[StatHp] + 1) / 2;
        if (att.hp <= ceilHalf) {
            emitFailed("weak");
            return;
        }
        att.subHp = att.stats[StatHp] / 4;
        {
            Event v;
            v.type = EventType::Volatile;
            v.side = side;
            v.otherSide = foe;
            v.moveId = mv.id;
            v.text = "substitute";
            v.value = att.subHp;
            Emit(v);
        }
        if (att.partialTrapTurns > 0) {
            // onStart de substitute de Showdown: -end <move> [partiallytrapped] [silent] (sin evento si era nulo).
            const std::string trapMove = att.partialTrapMove;
            const int trapSrc = att.partialTrapSourceSide;
            att.partialTrapTurns = 0;
            att.partialTrapMove.clear();
            att.partialTrapDivisor = 8;
            att.partialTrapSourceSide = -1;
            att.partialTrapSourceTeam = -1;
            Event pv;
            pv.type = EventType::Volatile;
            pv.side = side;
            pv.otherSide = trapSrc >= 0 ? trapSrc : foe;
            pv.moveId = trapMove.empty() ? mv.id : trapMove;
            pv.text = "partiallytrapped";
            pv.value = 0;
            Emit(pv);
        }
        if (att.subHp > 0) {
            att.hp -= ceilHalf;
            if (att.hp < 0) att.hp = 0;
            Event d;
            d.type = EventType::Damage;
            d.side = side;
            d.otherSide = foe;
            d.moveId = mv.id;
            d.value = ceilHalf;
            d.text = "substitute";
            Emit(d);
        }
        turnMoveResult[side][slot] = 1;
        if (!att.fainted) {
            actionSelfSwitch = true;
            actionSelfSwitchSide = side;
            actionSelfSwitchSlot = slot;
            actionSelfSwitchKind = "shedtail";
            actionSelfSwitchMoveId = mv.id;
        }
        return;
    }

    // M1l-b: movimientos de estado con volatiles de control / Leech Seed / Curse / Perish Song / Destiny Bond.
    // Cada uno replica su onTryHit/onStart/onHit/onHitField de Showdown y fija turnMoveResult (1 exito, 2 fallo).
    if (mv.id == "leechseed") {
        if (def.leechSeed) {
            Event e;
            e.type = EventType::Failed;
            e.side = side;
            e.slot = slot;
            e.otherSide = foe;
            e.otherSlot = foeSlot;
            e.moveId = mv.id;
            e.text = "already";
            Emit(e);
            return;
        }
        def.leechSeed = true;
        def.leechSeedSourceSide = side;
        def.leechSeedSourceSlot = slot;
        Event v;
        v.type = EventType::Volatile;
        v.side = foe;
        v.slot = foeSlot;
        v.otherSide = side;
        v.otherSlot = slot;
        v.moveId = mv.id;
        v.text = "leechseed";
        v.value = 1;
        Emit(v);
        turnMoveResult[side][slot] = 1;
        return;
    }
    if (mv.id == "curse") {
        if (!HasCurrentType(data, att, "ghost")) {
            // onModifyMove/onTryHit/onHit de Showdown para usuario no Fantasma: move.target = self, sin volatil;
            // move.self = {spe:-1, atk:1, def:1}; selfDrops consume Random(100) siempre (aunque este al tope).
            rng.Random(100);
            std::map<std::string, int> b;
            b["spe"] = -1;
            ApplyBoosts(user, b, mv.id, user);
            b.clear();
            b["atk"] = 1;
            ApplyBoosts(user, b, mv.id, user);
            b.clear();
            b["def"] = 1;
            ApplyBoosts(user, b, mv.id, user);
            turnMoveResult[side][slot] = 1;
            return;
        }
        // Usuario Fantasma: onTryHit falla si el objetivo ya tiene curse; runMoveEffects aplica curse al objetivo
        // y onHit hace directDamage(floor(maxPS/2), source, source) al usuario (puede debilitarlo, verificado).
        if (def.cursed) {
            Event e;
            e.type = EventType::Failed;
            e.side = side;
            e.slot = slot;
            e.otherSide = foe;
            e.otherSlot = foeSlot;
            e.moveId = mv.id;
            e.text = "already";
            Emit(e);
            return;
        }
        def.cursed = true;
        Event v;
        v.type = EventType::Volatile;
        v.side = foe;
        v.slot = foeSlot;
        v.otherSide = side;
        v.otherSlot = slot;
        v.moveId = mv.id;
        v.text = "curse";
        v.value = 1;
        Emit(v);
        int cost = att.stats[StatHp] / 2;
        if (cost < 1) cost = 1;
        const int before = att.hp;
        att.hp -= cost;
        if (att.hp < 0) att.hp = 0;
        Event d;
        d.type = EventType::Damage;
        d.side = side;
        d.slot = slot;
        d.otherSide = foe;
        d.otherSlot = foeSlot;
        d.moveId = mv.id;
        d.value = before - att.hp;
        d.text = "curse";
        Emit(d);
        if (att.hp == 0) {
            NoteFaint(side);
            att.fainted = true;
            Event f;
            f.type = EventType::Faint;
            f.side = side;
            f.slot = slot;
            Emit(f);
            OnAnyFaint(side);
            CheckWinner();
        }
        turnMoveResult[side][slot] = 1;
        return;
    }
    if (mv.id == "perishsong") {
        bool result = false;
        bool message = false;
        for (const SlotRef& ms : ActiveSlots(false)) {
            BattlePokemon* mp = MutableMonPtr(ms);
            if (!mp || mp->fainted) continue;
            BattlePokemon& m = *mp;
            // Soundproof: solo inmuniza al rival (onTryHit comprueba target !== source; el usuario no se autobloquea).
            if (ms.side != side && EffAbility(m) == "soundproof") {
                Event e;
                e.type = EventType::Failed;
                e.side = side;
                e.slot = slot;
                e.otherSide = ms.side;
                e.otherSlot = ms.slot;
                e.moveId = mv.id;
                e.text = "abilityimmune";
                Emit(e);
                result = true;
                continue;
            }
            // Good as Gold (onTryHit de Showdown tambien en objetivos "all"): el rival inmune no recibe perishsong.
            if (ms.side != side && EffAbility(m) == "goodasgold") {
                Event e;
                e.type = EventType::Failed;
                e.side = side;
                e.slot = slot;
                e.otherSide = ms.side;
                e.otherSlot = ms.slot;
                e.moveId = mv.id;
                e.text = "abilityimmune";
                Emit(e);
                result = true;
                continue;
            }
            if (m.perishTurns > 0) continue;
            m.perishTurns = 4;
            Event v;
            v.type = EventType::Volatile;
            v.side = ms.side;
            v.slot = ms.slot;
            v.otherSide = side;
            v.otherSlot = slot;
            v.moveId = mv.id;
            v.text = "perish3";
            v.value = 3;
            Emit(v);
            result = true;
            message = true;
        }
        if (!result) {
            Event e;
            e.type = EventType::Failed;
            e.side = side;
            e.slot = slot;
            e.otherSide = foe;
            e.otherSlot = foeSlot;
            e.moveId = mv.id;
            e.text = "perishsong";
            Emit(e);
            return;
        }
        if (message) {
            Event a;
            a.type = EventType::Activate;
            a.side = side;
            a.slot = slot;
            a.otherSide = foe;
            a.otherSlot = foeSlot;
            a.moveId = mv.id;
            a.text = "perishsong";
            Emit(a);
        }
        turnMoveResult[side][slot] = 1;
        // AfterMoveSecondarySelf: Throat Spray con movimientos sound (revision M1l-b: Perish Song tiene flags.sound).
        if (!att.fainted && att.itemId == "throatspray" && mv.sound) {
            ConsumeUseItem(user, "throatspray", data.items.at("throatspray").boosts);
        }
        return;
    }
    if (mv.id == "destinybond") {
        att.destinyBond = true;
        Event v;
        v.type = EventType::Volatile;
        v.side = side;
        v.slot = slot;
        v.otherSide = foe;
        v.otherSlot = foeSlot;
        v.moveId = mv.id;
        v.text = "destinybond";
        v.value = 1;
        Emit(v);
        turnMoveResult[side][slot] = 1;
        return;
    }
    if (mv.id == "yawn") {
        if (def.yawnTurns > 0) {
            Event e;
            e.type = EventType::Failed;
            e.side = side;
            e.slot = slot;
            e.otherSide = foe;
            e.otherSlot = foeSlot;
            e.moveId = mv.id;
            e.text = "yawn";
            Emit(e);
            return;
        }
        // onTryAddVolatile de Showdown: habilidades que bloquean yawn (Insomnia, Vital Spirit, Sweet Veil,
        // Purifying Salt) avisan y el movimiento falla (moveLastTurnResult=false; Stomping Tantrum dobla).
        // Electric Terrain (grounded) lo bloquea con -activate y tambien falla. Misty Terrain no bloquea el
        // volatil (solo el sueno al final).
        const std::string& ab = EffAbility(def);
        const bool sweetVeilAlly = FindAllyAbilityHolder(target, "sweetveil", true).Valid();
        if (ab == "insomnia" || ab == "vitalspirit" || sweetVeilAlly || ab == "purifyingsalt") {
            Event e;
            e.type = EventType::Failed;
            e.side = side;
            e.slot = slot;
            e.otherSide = foe;
            e.otherSlot = foeSlot;
            e.moveId = mv.id;
            e.text = "abilityimmune";
            Emit(e);

            return;
        }
        // L2: Leaf Guard (con sol/clima extremo efectivo del objetivo) y Flower Veil (tipo Planta) bloquean el
        // volatil yawn en onTryAddVolatile; en Showdown el movimiento falla (Stomping Tantrum dobla).
        if (ab == "leafguard" &&
            (EffectiveWeatherFor(EffectiveWeather(), def) == Weather::Sun ||
             EffectiveWeatherFor(EffectiveWeather(), def) == Weather::DesolateLand)) {
            Event e;
            e.type = EventType::Failed;
            e.side = side;
            e.otherSide = foe;
            e.moveId = mv.id;
            e.text = "abilityimmune";
            Emit(e);
            return;
        }
        if (HasCurrentType(data, def, "grass") && FindAllyAbilityHolder(target, "flowerveil", true).Valid()) {
            Event e;
            e.type = EventType::Failed;
            e.side = side;
            e.otherSide = foe;
            e.moveId = mv.id;
            e.text = "abilityimmune";
            Emit(e);
            return;
        }
        if (terrain == Terrain::Electric && IsGroundedMon(data, def)) {
            Event e;
            e.type = EventType::Failed;
            e.side = side;
            e.slot = slot;
            e.otherSide = foe;
            e.otherSlot = foeSlot;
            e.moveId = mv.id;
            e.text = "electricterrain";
            Emit(e);
            return;
        }
        def.yawnTurns = 2;
        Event v;
        v.type = EventType::Volatile;
        v.side = foe;
        v.slot = foeSlot;
        v.otherSide = side;
        v.otherSlot = slot;
        v.moveId = mv.id;
        v.text = "yawn";
        v.value = 2;
        Emit(v);
        turnMoveResult[side][slot] = 1;
        return;
    }
    if (mv.id == "taunt") {
        if (def.tauntTurns > 0) {
            Event e;
            e.type = EventType::Failed;
            e.side = side;
            e.slot = slot;
            e.otherSide = foe;
            e.otherSlot = foeSlot;
            e.moveId = mv.id;
            e.text = "already";
            Emit(e);
            return;
        }
        // onStart: duration 3 (+1 si el objetivo ya actuo este turno / no le queda movimiento pendiente y activeTurns > 0).
        int turns = 3;
        if (def.activeTurns > 0 && !WillMoveAt(target)) turns++;
        def.tauntTurns = turns;
        Event v;
        v.type = EventType::Volatile;
        v.side = foe;
        v.slot = foeSlot;
        v.otherSide = side;
        v.otherSlot = slot;
        v.moveId = mv.id;
        v.text = "taunt";
        v.value = turns;
        Emit(v);
        turnMoveResult[side][slot] = 1;
        return;
    }
    if (mv.id == "encore") {
        // onStart de Showdown: falla si el objetivo esta Dynamaxed; si el ultimo movimiento fue Max se usa su
        // movimiento base; falla con Z-moves (isZ), flags.failencore, sin ranura o sin PP; ya encorado falla.
        std::string candidate = def.lastMoveId;
        bool ok = def.encoreTurns == 0 && !def.dynamaxed;
        if (ok && def.lastMoveWasZ) ok = false;
        if (ok && def.lastMoveWasMax && !def.lastMoveBaseId.empty()) candidate = def.lastMoveBaseId;
        int moveSlot = -1;
        if (ok) {
            moveSlot = FindMoveSlot(def, candidate);
            if (moveSlot < 0 || def.pp[moveSlot] <= 0) {
                ok = false;
            } else {
                const MoveData& lastMv = data.Move(candidate);
                if (lastMv.failEncore || lastMv.isZ || lastMv.isMax) ok = false;
            }
        }
        if (!ok) {
            emitFailed("encore");
            return;
        }
        // duracion 3 (+1 si al objetivo no le queda movimiento pendiente en la cola; sin condicion de activeTurns).
        int turns = 3;
        if (!WillMoveAt(target)) turns++;
        def.encoreMoveId = candidate;
        def.encoreTurns = turns;
        Event v;
        v.type = EventType::Volatile;
        v.side = foe;
        v.slot = foeSlot;
        v.otherSide = side;
        v.otherSlot = slot;
        v.moveId = mv.id;
        v.text = "encore";
        v.value = turns;
        Emit(v);
        turnMoveResult[side][slot] = 1;
        return;
    }
    if (mv.id == "disable") {
        // onTryHit/onStart de Showdown: falla si no hay ultimo movimiento, si fue Struggle/Z/Max powered o si la
        // ranura no tiene PP; ya deshabilitado falla.
        const int moveSlot = FindMoveSlot(def, def.lastMoveId);
        bool validLast = moveSlot >= 0 && def.lastMoveId != "struggle" && !def.lastMoveWasZ && !def.lastMoveWasMax;
        if (validLast) {
            const MoveData& lastMv = data.Move(def.lastMoveId);
            if (lastMv.isZ || lastMv.isMax) validLast = false;
        }
        const bool ok = validLast && def.disableTurns == 0 && def.pp[moveSlot] > 0;
        if (!ok) {
            emitFailed("disable");
            return;
        }
        // onStart: duration 5; si al objetivo le queda movimiento pendiente (queue.willMove) duration-- (4).
        int turns = 5;
        if (WillMoveAt(target)) turns--;
        def.disableMoveId = def.lastMoveId;
        def.disableTurns = turns;
        Event v;
        v.type = EventType::Volatile;
        v.side = foe;
        v.slot = foeSlot;
        v.otherSide = side;
        v.otherSlot = slot;
        v.moveId = mv.id;
        v.text = "disable";
        v.value = turns;
        Emit(v);
        turnMoveResult[side][slot] = 1;
        return;
    }
    if (mv.id == "torment") {
        // Showdown torment.condition.onStart: si el objetivo esta Dynamaxed, falla (el volatil no se aplica).
        if (def.dynamaxed) {
            Event e;
            e.type = EventType::Failed;
            e.side = side;
            e.otherSide = foe;
            e.moveId = mv.id;
            e.text = "torment";
            Emit(e);
            return;
        }
        if (def.torment) {
            Event e;
            e.type = EventType::Failed;
            e.side = side;
            e.slot = slot;
            e.otherSide = foe;
            e.otherSlot = foeSlot;
            e.moveId = mv.id;
            e.text = "already";
            Emit(e);
            return;
        }
        def.torment = true;
        Event v;
        v.type = EventType::Volatile;
        v.side = foe;
        v.slot = foeSlot;
        v.otherSide = side;
        v.otherSlot = slot;
        v.moveId = mv.id;
        v.text = "torment";
        v.value = 1;
        Emit(v);
        turnMoveResult[side][slot] = 1;
        return;
    }
    if (mv.id == "imprison") {
        if (att.imprison) {
            Event e;
            e.type = EventType::Failed;
            e.side = side;
            e.slot = slot;
            e.otherSide = foe;
            e.otherSlot = foeSlot;
            e.moveId = mv.id;
            e.text = "already";
            Emit(e);
            return;
        }
        att.imprison = true;
        Event v;
        v.type = EventType::Volatile;
        v.side = side;
        v.slot = slot;
        v.otherSide = foe;
        v.otherSlot = foeSlot;
        v.moveId = mv.id;
        v.text = "imprison";
        v.value = 1;
        Emit(v);
        turnMoveResult[side][slot] = 1;
        return;
    }

    bool didSomething = false;
    bool statusMoveFailed = false;
    // Stockpile / Swallow (M1l-d): accuracy true, objetivo propio, sin tiradas.
    if (mv.id == "stockpile") {
        AddStockpile(user);
        turnMoveResult[side][slot] = 1;
        return;
    }
    if (mv.id == "swallow") {
        // onHit de Showdown: layers = stockpile.layers || 1; heal modify(maxPS, 0.25/0.5/1) con 1024/2048/4096;
        // a PS lleno emite -fail heal y aun asi consume Stockpile y cuenta como exito (NOT_FAIL).
        const int layers = att.stockpileLayers > 0 ? att.stockpileLayers : 1;
        const int mod = layers >= 3 ? 4096 : (layers == 2 ? 2048 : 1024);
        const int amount = ModifyDamage(att.stats[StatHp], mod);
        bool healed = false;
        if (att.hp < att.stats[StatHp]) {
            const int before = att.hp;
            att.hp += amount;
            if (att.hp > att.stats[StatHp]) att.hp = att.stats[StatHp];
            if (att.hp > before) {
                Event h;
                h.type = EventType::Heal;
                h.side = side;
                h.slot = slot;
                h.otherSide = foe;
                h.otherSlot = foeSlot;
                h.moveId = mv.id;
                h.value = att.hp - before;
                Emit(h);
                healed = true;
            }
        }
        if (!healed) {
            Event e;
            e.type = EventType::Failed;
            e.side = side;
            e.slot = slot;
            e.otherSide = foe;
            e.otherSlot = foeSlot;
            e.moveId = mv.id;
            e.text = "heal";
            Emit(e);
        }
        RemoveStockpile(user, "swallow");
        turnMoveResult[side][slot] = 1;
        return;
    }
    bool selfSwitchAllowed = true;
    // --- M1l-c: dormir, curacion y estados de equipo (onHit de Showdown) ---
    if (mv.id == "painsplit") {
        int average = (def.hp + att.hp) / 2;
        if (average < 1) average = 1;
        int newTarget = average;
        if (newTarget > def.stats[StatHp]) newTarget = def.stats[StatHp];
        if (newTarget < 1) newTarget = 1;
        int newUser = average;
        if (newUser > att.stats[StatHp]) newUser = att.stats[StatHp];
        if (newUser < 1) newUser = 1;
        def.hp = newTarget;
        Event st;
        st.type = EventType::SetHp;
        st.side = foe;
        st.otherSide = side;
        st.moveId = mv.id;
        st.value = newTarget;
        Emit(st);
        att.hp = newUser;
        Event su;
        su.type = EventType::SetHp;
        su.side = side;
        su.otherSide = foe;
        su.moveId = mv.id;
        su.value = newUser;
        Emit(su);
        didSomething = true;
    } else if (mv.id == "bellydrum") {
        if (att.hp * 2 <= att.stats[StatHp] || att.boosts[StatAtk] >= 6 || att.stats[StatHp] <= 1) {
            emitFailed("noeffect");
            return;
        }
        const int cost = att.stats[StatHp] / 2; // directDamage(floor(maxhp/2))
        if (cost > 0) {
            att.hp -= cost;
            Event d;
            d.type = EventType::Damage;
            d.side = side;
            d.otherSide = side;
            d.moveId = mv.id;
            d.value = cost;
            Emit(d);
        }
        const int beforeAtk = att.boosts[StatAtk];
        if (beforeAtk < 6) {
            const int delta = 6 - beforeAtk;
            att.boosts[StatAtk] = 6;
            Event sb;
            sb.type = EventType::SetBoost;
            sb.side = side;
            sb.otherSide = side;
            sb.moveId = mv.id;
            sb.stat = "atk";
            sb.value = 6;
            Emit(sb);
            // AfterBoost (Showdown boost()): Mirror Herb de cada rival activo acumula el delta positivo real.
            for (const SlotRef& ms : ActiveSlots(false)) {
                if (ms.side == side) continue;
                BattlePokemon* mir = MutableMonPtr(ms);
                if (mir && mir->itemId == "mirrorherb" && !mir->fainted && mir->hp > 0) {
                    mir->mirrorHerbBoosts[StatAtk] += delta;
                    mir->mirrorHerbReady = true;
                }
            }
        }
        didSomething = true;
    } else if (mv.id == "rest") {
        // onHit: setStatus("slp", source, move) (consume Random(2,5) en slp.onStart), luego time=3 y heal(maxhp).
        if (!ApplyStatus(user, Status::Sleep)) return; // Sweet Veil / terreno electrico o niebla: setStatus interrumpido
        if (att.status == Status::Sleep) att.statusCounter = 3;
        const int maxHp = att.stats[StatHp];
        const int before = att.hp;
        att.hp = maxHp;
        if (att.hp > before) {
            Event h;
            h.type = EventType::Heal;
            h.side = side;
            h.moveId = mv.id;
            h.value = att.hp - before;
            Emit(h);
        }
        didSomething = true;
    } else if (mv.id == "sleeptalk") {
        // onHit: ranuras elegibles en orden (excluye vacias, flags.nosleeptalk, flags.charge, Z/Max), sample con
        // Random(N) y useMove interno sin PP ni BeforeMove. El resultado de Sleep Talk es el del movimiento llamado.
        std::vector<int> eligible;
        for (int i = 0; i < 4; ++i) {
            if (att.moveIds[i].empty()) continue;
            const MoveData& cm = data.Move(att.moveIds[i]);
            if (cm.noSleepTalk || cm.charge || (cm.isZ && cm.basePower != 1) || cm.isMax) continue;
            eligible.push_back(i);
        }
        if (eligible.empty()) {
            emitFailed("noeffect");
            return;
        }
        const int pick = eligible[static_cast<size_t>(rng.Random(static_cast<int>(eligible.size())))];
        ActiveMove cam;
        cam.move = data.Move(att.moveIds[pick]);
        cam.baseMoveId = cam.move.id;
        SlotRef callTarget = target;
        const std::string& ct = cam.move.target;
        if ((ct == "normal" || ct == "any" || ct == "adjacentFoe") && (callTarget == user || !callTarget.Valid())) {
            const std::vector<SlotRef> foes = AdjacentFoes(user.side, user.slot);
            for (const SlotRef& fs : foes) {
                const BattlePokemon* fp = MonPtr(fs);
                if (fp && !fp->fainted) { callTarget = fs; break; }
            }
        }
        ResolveActionSlot(user, callTarget, pick, cam, true, "sleeptalk");
        return; // turnMoveResult[side][slot] queda con el resultado del movimiento llamado (Showdown useMove)
    } else if (mv.id == "healbell" || mv.id == "aromatherapy") {
        // Equipo completo (individuales): cura el estado primario de todos los miembros vivos. En Showdown 0.11.11
        // gen9 las habilidades de Pokemon en banca se ignoran (ignoringAbility) y en individuales no hay aliado
        // activo distinto del usuario, asi que Soundproof/Sap Sipper no bloquean a los companeros de equipo;
        // el usuario siempre se cura. Falla si nadie tenia estado. (Heal Bell tiene bypasssub; Aromatherapy en
        // individuales no puede ser bloqueado por el sustituto propio ni por el rival: target allyTeam.)
        bool success = false;
        for (int i = 0; i < static_cast<int>(team[side].size()); ++i) {
            BattlePokemon& ally = team[side][static_cast<size_t>(i)];
            if (ally.fainted || ally.hp <= 0) continue;
            if (ally.status != Status::None) {
                const Status old = ally.status;
                ally.status = Status::None;
                ally.statusCounter = 0;
                Event sc;
                sc.type = EventType::StatusCured;
                sc.side = side;
                sc.slot = SlotOfTeamIndex(side, i);
                sc.value = i;
                sc.status = old;
                sc.moveId = mv.id;
                sc.text = ally.speciesId;
                Emit(sc);
                success = true;
            }
        }
        if (!success) {
            emitFailed("noeffect");
            return;
        }
        didSomething = true;
    } else if (mv.id == "wish") {
        if (wishSlot[side][slot].active) {
            emitFailed("noeffect");
            return;
        }
        wishSlot[side][slot].active = true;
        wishSlot[side][slot].heal = att.stats[StatHp] / 2;
        wishSlot[side][slot].startingTurn = turnCount % 256;
        wishSlot[side][slot].wisher = att.speciesId;
        Event sc;
        sc.type = EventType::SlotCondition;
        sc.side = side;
        sc.moveId = mv.id;
        sc.text = "wish";
        sc.value = 1;
        Emit(sc);
        didSomething = true;
    } else if (mv.id == "healingwish" || mv.id == "lunardance") {
        const bool hw = mv.id == "healingwish";
        if (!AnyAliveBench(side)) {
            emitFailed("noswitch");
            return;
        }
        bool added = false;
        if (hw) {
            if (!healingWishSlot[side][slot]) {
                healingWishSlot[side][slot] = true;
                added = true;
                slotConditionOrder[side][slot].push_back("healingwish");
            }
        } else {
            if (!lunarDanceSlot[side][slot]) {
                lunarDanceSlot[side][slot] = true;
                added = true;
                slotConditionOrder[side][slot].push_back("lunardance");
            }
        }
        if (added) {
            Event sc;
            sc.type = EventType::SlotCondition;
            sc.side = side;
            sc.moveId = mv.id;
            sc.text = mv.id;
            sc.value = 1;
            Emit(sc);
        }
        // selfdestruct: "ifhit": el usuario cae al llegar a runMoveEffects, haya o no hueco para el slotCondition
        // (si ya existia el mismo, Showdown no emite -fail pero moveThisTurnResult queda false). El objetivo es el
        // propio usuario, asi que Protect/Max Guard/sustituto no lo bloquean.
        att.hp = 0;
        NoteFaint(side); // M1l-f: Retaliate/faintedThisTurn tambien cuentan el faint de Healing Wish/Lunar Dance
        att.fainted = true;
        Event f;
        f.type = EventType::Faint;
        f.side = side;
        Emit(f);
        CheckWinner();
        turnMoveResult[side][slot] = added ? 1 : 2;
        return;
    }
    // --- M1l-f: movimientos de estado de trapping, objetos, soporte y cura ---
    {
        // Trapping familiar: Mean Look / Block / Spider Web -> volatil "trapped" ligado al usuario (onHit).
        if (mv.id == "meanlook" || mv.id == "block" || mv.id == "spiderweb") {
            if (AddBoundTrap(target, user, mv.id)) didSomething = true;
        } else if (mv.id == "octolock") {
            // volatil octolock: onStart -start target move: Octolock [of] source. Si ya lo tiene, addVolatile falla.
            BattlePokemon& t = MonAt(target);
            if (!t.fainted && t.hp > 0 && t.octolockMove.empty()) {
                t.octolockMove = "octolock";
                t.octolockSourceSide = side;
                t.octolockSourceTeam = active[side][slot];
                Event v;
                v.type = EventType::Volatile;
                v.side = foe;
                v.otherSide = side;
                v.moveId = mv.id;
                v.text = "octolock";
                v.value = 1;
                Emit(v);
                didSomething = true;
            }
        } else if (mv.id == "trick" || mv.id == "switcheroo") {
            // onHit: intercambia itemId; falla si ambos estan vacios; resetea choiceLockSlot en ambos.
            BattlePokemon& t = MonAt(target);
            const std::string yourItem = t.itemId;
            const std::string myItem = att.itemId;
            if (!yourItem.empty() || !myItem.empty()) {
                // takeItem de Showdown dispara onTakeItem: Unburden se activa en quien pierde objeto.
                if (!yourItem.empty() && EffAbility(t) == "unburden") t.unburdenActive = true;
                if (!myItem.empty() && EffAbility(att) == "unburden") att.unburdenActive = true;
                t.itemId = myItem;
                t.choiceLockSlot = -1;
                att.itemId = yourItem;
                att.choiceLockSlot = -1;
                Event a;
                a.type = EventType::Activate;
                a.side = side;
                a.otherSide = foe;
                a.moveId = mv.id;
                a.text = "trick"; // Showdown imprime siempre "move: Trick" tambien para Switcheroo
                a.value = 1;
                Emit(a);
                // Primero el objetivo recibe myItem (o pierde el suyo en silencio), luego el usuario recibe yourItem.
                {
                    Event it;
                    it.type = EventType::Item;
                    it.side = foe;
                    it.otherSide = side;
                    it.moveId = mv.id;
                    it.text = myItem.empty() ? yourItem : myItem;
                    it.value = myItem.empty() ? 0 : 1;
                    Emit(it);
                }
                {
                    Event it;
                    it.type = EventType::Item;
                    it.side = side;
                    it.otherSide = foe;
                    it.moveId = mv.id;
                    it.text = yourItem.empty() ? myItem : yourItem;
                    it.value = yourItem.empty() ? 0 : 1;
                    Emit(it);
                }
                didSomething = true;
            }
        } else if (mv.id == "corrosivegas") {
            // onHit: takeItem al objetivo; si no lleva objeto emite -fail target move: Corrosive Gas pero no falla.
            BattlePokemon& t = MonAt(target);
            if (!t.itemId.empty()) {
                const std::string item = t.itemId;
                t.itemId.clear();
                if (EffAbility(t) == "unburden") t.unburdenActive = true;
                t.choiceLockSlot = -1;
                Event it;
                it.type = EventType::Item;
                it.side = foe;
                it.otherSide = side;
                it.moveId = mv.id;
                it.text = item;
                it.value = 0;
                Emit(it);
            } else {
                Event e;
                e.type = EventType::Failed;
                e.side = foe;
                e.otherSide = side;
                e.moveId = mv.id;
                e.text = "corrosivegas";
                Emit(e);
            }
            didSomething = true;
        } else if (mv.id == "purify") {
            // onHit: si el objetivo no tiene estado falla; si cura, cura al usuario ceil(maxPS/2).
            BattlePokemon& t = MonAt(target);
            if (t.status != Status::None) {
                const Status old = t.status;
                t.status = Status::None;
                t.statusCounter = 0;
                Event sc;
                sc.type = EventType::StatusCured;
                sc.side = foe;
                sc.status = old;
                sc.moveId = mv.id;
                Emit(sc);
                HealMon(user, (att.stats[StatHp] + 1) / 2, mv.id);
                didSomething = true;
            }
        } else if (mv.id == "strengthsap") {
            // onHit: falla si Atk del objetivo esta en -6; baja Atk -1 y cura al usuario la stat Atk del objetivo
            // (con etapas, sin modificadores de habilidad/objeto). Exito si bajo o curo. Liquid Ooze del objetivo
            // convierte la curacion en dano al usuario con la cantidad base (sin Big Root) aunque este a PS lleno.
            BattlePokemon& t = MonAt(target);
            if (t.boosts[StatAtk] > -6) {
                const int atkStat = StagedStat(t, StatAtk);
                std::map<std::string, int> drop;
                drop["atk"] = -1;
                const bool lowered = ApplyBoosts(target, drop, mv.id, user);
                int healed = 0;
                if (EffAbility(t) == "liquidooze") {
                    IndirectDamage(user, atkStat, "liquidooze");
                } else {
                    int amount = atkStat;
                    if (ItemActive(att) && att.itemId == "bigroot") amount = ModifyDamage(amount, 5324);
                    healed = HealMon(user, amount, mv.id);
                }
                if (lowered || healed > 0) didSomething = true;
            }
        } else if (mv.id == "tidyup") {
            // onHit: quita sustitutos de ambos activos, quita trampas (spikes, toxicspikes, stealthrock, stickyweb,
            // gmaxsteelsurge) del lado propio y del rival (primero propio); -activate si limpio algo; +1 Atk/+1 Vel.
            bool success = false;
            for (int s = 0; s < 2; ++s) {
                for (int sl = 0; sl < activePerHalf; ++sl) {
                    BattlePokemon* tp = MutableMonPtr(SlotRef{s, sl});
                    if (tp && !tp->fainted && tp->subHp >= 0) {
                        tp->subHp = -1;
                        Event v;
                        v.type = EventType::Volatile;
                        v.side = s;
                        v.slot = sl;
                        v.otherSide = side;
                        v.otherSlot = slot;
                        v.moveId = mv.id;
                        v.text = "substitute";
                        v.value = 0;
                        Emit(v);
                        success = true;
                    }
                }
            }
            static const char* removeAll[5] = {"spikes", "toxicspikes", "stealthrock", "stickyweb", "gmaxsteelsurge"};
            for (int pass = 0; pass < 2; ++pass) {
                const int hs = pass == 0 ? side : foe;
                for (const char* c : removeAll) {
                    if (RemoveSideCondition(hs, c, "")) success = true;
                }
            }
            if (success) {
                Event a;
                a.type = EventType::Activate;
                a.side = side;
                a.otherSide = foe;
                a.moveId = mv.id;
                a.text = "tidyup";
                a.value = 1;
                Emit(a);
            }
            std::map<std::string, int> b;
            b["atk"] = 1;
            b["spe"] = 1;
            const bool boosted = ApplyBoosts(user, b, mv.id, user);
            if (success || boosted) didSomething = true;
        } else if (mv.id == "takeheart") {
            // onHit: +1 SpA y +1 SpD; despues cura el estado. Exito si subio algo o curo.
            std::map<std::string, int> b;
            b["spa"] = 1;
            b["spd"] = 1;
            const bool boosted = ApplyBoosts(user, b, mv.id, user);
            bool cured = false;
            if (att.status != Status::None) {
                const Status old = att.status;
                att.status = Status::None;
                att.statusCounter = 0;
                Event sc;
                sc.type = EventType::StatusCured;
                sc.side = side;
                sc.status = old;
                sc.moveId = mv.id;
                Emit(sc);
                cured = true;
            }
            if (boosted || cured) didSomething = true;
        } else if (mv.id == "junglehealing" || mv.id == "lunarblessing") {
            // onHit: cura modify(maxPS, 0.25) y despues cura el estado; exito si curo PS o estado.
            const int amount = ModifyDamage(att.stats[StatHp], 1024);
            const int healed = HealMon(user, amount, mv.id);
            bool cured = false;
            if (att.status != Status::None) {
                const Status old = att.status;
                att.status = Status::None;
                att.statusCounter = 0;
                Event sc;
                sc.type = EventType::StatusCured;
                sc.side = side;
                sc.status = old;
                sc.moveId = mv.id;
                Emit(sc);
                cured = true;
            }
            if (healed > 0 || cured) didSomething = true;
        } else if (mv.id == "synthesis" || mv.id == "morningsun" || mv.id == "moonlight" || mv.id == "shoreup") {
            // Weather heals: factor 0.667 (2732) en sol / arena (Shore Up), 0.25 (1024) en lluvia/arena/nieve/granizo
            // (Synthesis/Morning Sun/Moonlight), 0.5 (2048) resto; modify(maxPS, factor). Utility Umbrella ignora
            // sol/lluvia/climas extremos en effectiveWeather.
            int mod = 2048;
            if (mv.id == "shoreup") {
                if (EffectiveWeatherFor(EffectiveWeather(), att) == Weather::Sand) mod = 2732;
            } else {
                // Clima efectivo del usuario: Air Lock/Cloud Nine (EffectiveWeather) y Utility Umbrella (Klutz la anula).
                const Weather ew = EffectiveWeatherFor(EffectiveWeather(), att);
                if (ew == Weather::Sun || ew == Weather::DesolateLand) mod = 2732;
                else if (ew == Weather::Rain || ew == Weather::PrimordialSea || ew == Weather::Sand ||
                         ew == Weather::Snow || ew == Weather::Hail) mod = 1024;
            }
            if (att.hp >= att.stats[StatHp]) {
                Event e;
                e.type = EventType::Failed;
                e.side = side;
                e.otherSide = foe;
                e.moveId = mv.id;
                e.text = "heal";
                Emit(e);
                return;
            }
            const int amount = ModifyDamage(att.stats[StatHp], mod);
            const int before = att.hp;
            att.hp += amount;
            if (att.hp > att.stats[StatHp]) att.hp = att.stats[StatHp];
            Event h;
            h.type = EventType::Heal;
            h.side = side;
            h.moveId = mv.id;
            h.value = att.hp - before;
            Emit(h);
            didSomething = true;
        } else if (mv.id == "floralhealing" || mv.id == "healpulse") {
            // Curan al objetivo (aliado o rival segun target): Floral 50 % (ceil) o modify 0.667 en Grassy Terrain;
            // Heal Pulse 50 % (ceil) o modify 0.75 con Mega Launcher. Sobre baseMaxHp.
            BattlePokemon& t = MonAt(effectTarget);
            const int base = t.baseMaxHp > 0 ? t.baseMaxHp : t.stats[StatHp];
            int amount;
            if (mv.id == "floralhealing") {
                amount = (terrain == Terrain::Grassy) ? ModifyDamage(base, 2732) : (base + 1) / 2;
            } else {
                amount = (EffAbility(att) == "megalauncher") ? ModifyDamage(base, 3072) : (base + 1) / 2;
            }
            if (t.hp >= t.stats[StatHp]) {
                Event e;
                e.type = EventType::Failed;
                e.side = side;
                e.slot = slot;
                e.otherSide = effectTarget.side;
                e.otherSlot = effectTarget.slot;
                e.moveId = mv.id;
                e.text = "heal";
                Emit(e);
                return;
            }
            const int before = t.hp;
            t.hp += amount;
            if (t.hp > t.stats[StatHp]) t.hp = t.stats[StatHp];
            Event h;
            h.type = EventType::Heal;
            h.side = effectTarget.side;
            h.slot = effectTarget.slot;
            h.otherSide = side;
            h.otherSlot = slot;
            h.moveId = mv.id;
            h.value = t.hp - before;
            Emit(h);
            didSomething = true;
        } else if (mv.id == "clangoroussoul" || mv.id == "filletaway") {
            // onTryHit: aplica boosts; si no subio nada (todo +6) devuelve null (falla sin coste); si subio, onHit
            // directDamage(floor(maxPS*33/100) o floor(maxPS/2)).
            if (ApplyBoosts(user, mv.boosts, mv.id, user)) {
                const int cost = (mv.id == "clangoroussoul") ? (att.stats[StatHp] * 33) / 100 : att.stats[StatHp] / 2;
                att.hp -= cost;
                if (att.hp < 0) att.hp = 0;
                Event d;
                d.type = EventType::Damage;
                d.side = side;
                d.otherSide = side;
                d.moveId = mv.id;
                d.value = cost;
                d.text = "direct";
                Emit(d);
                didSomething = true;
            }
        } else if (mv.id == "psychup") {
            // onHit: copia las 8 etapas del objetivo y focusenergy/gmaxchistrike; bypasssub.
            BattlePokemon& t = MonAt(target);
            for (int si = StatAtk; si < BoostCount; ++si) att.boosts[si] = t.boosts[si];
            att.focusEnergy = t.focusEnergy;
            att.gmaxChiStrikeLayers = t.gmaxChiStrikeLayers;
            Event a;
            a.type = EventType::Activate;
            a.side = side;
            a.otherSide = foe;
            a.moveId = mv.id;
            a.text = "copyboost";
            a.value = 1;
            Emit(a);
            didSomething = true;
        } else if (mv.id == "spite") {
            // onHit: resta 4 PP al ultimo movimiento del objetivo (falla si no hay lastMove, es Z o no queda PP).
            BattlePokemon& t = MonAt(target);
            std::string lm = t.lastMoveId;
            bool ok = !lm.empty() && !t.lastMoveWasZ;
            if (ok && t.lastMoveWasMax) lm = t.lastMoveBaseId;
            if (ok) {
                int slot = -1;
                for (int i = 0; i < 4; ++i) {
                    if (t.moveIds[i] == lm) { slot = i; break; }
                }
                if (slot < 0 || t.pp[slot] <= 0) ok = false;
                else {
                    const int deduct = t.pp[slot] < 4 ? t.pp[slot] : 4;
                    t.pp[slot] -= deduct;
                    Event a;
                    a.type = EventType::Activate;
                    a.side = foe;
                    a.otherSide = side;
                    a.moveId = mv.id;
                    a.text = lm;
                    a.value = deduct;
                    Emit(a);
                    didSomething = true;
                }
            }
        }
    }
    // --- M1m: movimientos de apoyo multi-ranura ---
    if (mv.id == "allyswitch") {
        if (att.allySwitchCounter > 0) {
            const int counter = att.allySwitchCounter;
            const int roll = rng.Random(counter);
            if (roll >= 1) {
                att.allySwitchCounter = 0;
                att.allySwitchTurns = 0;
                Event e;
                e.type = EventType::Failed;
                e.side = side;
                e.slot = slot;
                e.otherSide = target.Valid() ? target.side : foe;
                e.otherSlot = target.Valid() ? target.slot : foeSlot;
                e.moveId = mv.id;
                e.text = "allyswitch";
                Emit(e);
                return;
            }
            if (att.allySwitchCounter < 729) att.allySwitchCounter *= 3;
            att.allySwitchTurns = 2;
        } else {
            att.allySwitchCounter = 3;
            att.allySwitchTurns = 2;
        }
        bool ok = (format == cc::Format::Doubles || format == cc::Format::Triples);
        if (format == cc::Format::Triples && slot == 1) ok = false;
        const int newSlot = (slot == 0) ? (activePerHalf - 1) : 0;
        if (ok) {
            const int newIdx = active[side][newSlot];
            if (newIdx < 0 || newIdx >= static_cast<int>(team[side].size()) || team[side][newIdx].fainted) ok = false;
        }
        if (!ok) {
            Event e;
            e.type = EventType::Failed;
            e.side = side;
            e.slot = slot;
            e.moveId = mv.id;
            e.text = "allyswitch";
            Emit(e);
            return;
        }
        SwapPositions(side, slot, newSlot, "allyswitch");
        turnMoveResult[side][slot] = 1;
        return;
    }
    if (mv.id == "followme" || mv.id == "ragepowder" || mv.volatileStatus == "followme" || mv.volatileStatus == "ragepowder") {
        if (activePerHalf <= 1) {
            statusMoveFailed = true;
        } else if (mv.id == "ragepowder" || mv.volatileStatus == "ragepowder") {
            att.ragePowder = true;
            att.ragePowderOrder = ++effectOrderCounter;
            didSomething = true;
        } else {
            att.followMe = true;
            att.followMeOrder = ++effectOrderCounter;
            didSomething = true;
        }
    }
    if (mv.id == "helpinghand") {
        BattlePokemon& t = MonAt(effectTarget);
        if (t.fainted || (!t.newlySwitched && !WillMoveAt(effectTarget))) {
            statusMoveFailed = true;
        } else {
            if (t.helpingHandStacks < 2) t.helpingHandStacks++;
            Event e;
            e.type = EventType::Activated;
            e.side = effectTarget.side;
            e.slot = effectTarget.slot;
            e.otherSide = side;
            e.otherSlot = slot;
            e.moveId = mv.id;
            e.text = "helpinghand";
            Emit(e);
            didSomething = true;
        }
    }
    if (mv.id == "afteryou") {
        if (activePerHalf <= 1) {
            statusMoveFailed = true;
        } else {
            const int tteam = active[effectTarget.side][effectTarget.slot];
            bool found = false;
            for (size_t i = 0; i < queue.size(); ++i) {
                if (queue[i].side == effectTarget.side && queue[i].teamIndex == tteam && queue[i].kind == ChoiceKind::Move) {
                    QueuedAction a = queue[i];
                    queue.erase(queue.begin() + static_cast<long>(i));
                    a.order = 3;
                    queue.insert(queue.begin(), a);
                    found = true;
                    break;
                }
            }
            if (!found) {
                statusMoveFailed = true;
            } else {
                Event e;
                e.type = EventType::Activated;
                e.side = effectTarget.side;
                e.slot = effectTarget.slot;
                e.otherSide = side;
                e.otherSlot = slot;
                e.moveId = mv.id;
                e.text = "afteryou";
                Emit(e);
                didSomething = true;
            }
        }
    }
    if (mv.id == "instruct") {
        BattlePokemon& t = MonAt(effectTarget);
        int moveSlot = -1;
        if (!t.lastMoveId.empty() && t.hp > 0 && !t.fainted) {
            for (int i = 0; i < 4; ++i) {
                if (!t.moveIds[i].empty() && t.moveIds[i] == t.lastMoveId) { moveSlot = i; break; }
            }
        }
        static const char* noInstruct[] = {
            "assist", "copycat", "metronome", "mimic", "mirrormove", "naturepower", "sleeptalk", "transform",
            "sketch", "instruct", "encore", "mefirst", "focuspunch", "shelltrap", "beakblast", "dragoncheer",
            "fly", "bounce", "dig", "dive", "phantomforce", "shadowforce", "skydrop", "skyattack",
            "solarbeam", "solarblade", "meteorbeam", "electroshot", "razorwind", "skullbash", "freezeshock",
            "iceburn", "geomancy"
        };
        bool allowed = (format != cc::Format::Singles || activePerHalf > 1) && moveSlot >= 0 && t.pp[moveSlot] > 0;
        if (allowed) {
            for (const char* bad : noInstruct) {
                if (t.lastMoveId == bad) { allowed = false; break; }
            }
        }
        if (allowed) {
            QueuedAction ins;
            ins.side = effectTarget.side;
            ins.teamIndex = active[effectTarget.side][effectTarget.slot];
            ins.kind = ChoiceKind::Move;
            ins.moveIndex = moveSlot;
            ins.targetLoc = t.lastMoveTargetLoc;
            ins.originalTargetSide = t.lastMoveTargetSide;
            ins.originalTargetTeam = (t.lastMoveTargetSide >= 0 && t.lastMoveTargetSlot >= 0 &&
                                      t.lastMoveTargetSide <= 1 && t.lastMoveTargetSlot < activePerHalf)
                                         ? active[t.lastMoveTargetSide][t.lastMoveTargetSlot]
                                         : -1;
            ins.order = 3;
            ins.priorityTenths = 0;
            ins.speed = EffectiveSpeed(data, t, EffectiveWeather());
            queue.insert(queue.begin(), ins);
            Event e;
            e.type = EventType::Activated;
            e.side = effectTarget.side;
            e.slot = effectTarget.slot;
            e.otherSide = side;
            e.otherSlot = slot;
            e.moveId = mv.id;
            e.text = "instruct";
            Emit(e);
            didSomething = true;
        } else {
            statusMoveFailed = true;
        }
    }

    if (mv.id == "partingshot") {
        // onHit de Parting Shot: Atk -1 y SpA -1 al objetivo; si algo baja (y hay banca) autoconmuta. Si no baja
        // nada (objetivo a -6 o Clear Amulet) Showdown NO da el movimiento por fallido (damage 0) y no pivotea.
        std::map<std::string, int> drop;
        drop["atk"] = -1;
        drop["spa"] = -1;
        const bool changed = ApplyBoosts(effectTarget, drop, mv.id, user);
        didSomething = true;
        selfSwitchAllowed = changed;
    }
    // M1l-e: phazing de estado (Roar, Whirlwind): forceSwitch; exige objetivo vivo y banca viva en su lado; si no
    // hay banca el movimiento falla (-fail, fallido, sin tiradas); si la hay marca forceSwitchFlag (drag al final).
    if (mv.forceSwitch && mv.category == "Status") {
        if (def.hp > 0 && !def.fainted && AnyAliveBench(foe)) {
            if (EffAbility(def) == "guarddog") {
                Event a;
                a.type = EventType::Activate;
                a.side = foe;
                a.slot = foeSlot;
                a.otherSide = side;
                a.otherSlot = slot;
                a.moveId = mv.id;
                a.text = "guarddog";
                Emit(a);
            } else {
                def.forceSwitchFlag = true;
            }
            didSomething = true;
        } else {
            statusMoveFailed = true;
        }
    }
    // M1l-e: Teleport (onTry ya comprobo banca viva): pivote sin efectos adicionales.
    if (mv.id == "teleport") {
        didSomething = true;
    }
    // M1l-e: Baton Pass: sin banca falla (-fail, fallido: Stomping Tantrum dobla). Con banca pivotea
    // ("copyvolatile") y SwitchIn copia boosts, confusion + tiempo, focusenergy y sustituto (subHp restante).
    if (mv.id == "batonpass") {
        if (!AnyAliveBench(side)) {
            emitFailed("noeffect");
            return;
        }
        didSomething = true;
    }
    // M1l-e: Revival Blessing (onTry ya comprobo que hay un debilitado en el equipo): pide un cambio especial; el
    // jugador elige un debilitado de la banca (NeedsRevivalChoice + ChooseSwitch) y se revive con floor(maxPS/2)
    // mientras el usuario sigue activo; el turno continua.
    if (mv.id == "revivalblessing") {
        didSomething = true;
        actionSelfSwitchKind = "revival";
        actionSelfSwitchMoveId = mv.id;
    }
    // M1l-e: Mat Block: sideCondition matblock en el lado del usuario (dura este turno; bloquea daninos con
    // flags.protect; NOT_FAIL en el atacante bloqueado).
    if (mv.id == "matblock") {
        sides[side].matBlock = true;
        Event sc;
        sc.type = EventType::SideCondition;
        sc.side = side;
        sc.slot = slot;
        sc.moveId = mv.id;
        sc.text = "matblock";
        sc.value = 1;
        Emit(sc);
        didSomething = true;
    }
    if (mv.id == "haze") {
        // onHitField de Haze: limpia todas las etapas de ambos activos.
        for (const SlotRef& hs : ActiveSlots(false)) {
            BattlePokemon& p = MonAt(hs);
            if (p.fainted) continue;
            for (int i = StatAtk; i < BoostCount; ++i) p.boosts[i] = 0;
        }
        Event cb;
        cb.type = EventType::ClearAllBoosts;
        cb.side = -1;
        cb.moveId = mv.id;
        cb.text = "haze";
        Emit(cb);
        didSomething = true;

    }
    if (!mv.boosts.empty() && mv.id != "clangoroussoul" && mv.id != "filletaway") {
        std::map<std::string, int> boostsToApply = mv.boosts;
        // M1l-f: Growth onModifyMove: +2 Atk/+2 SpA en sol (clima efectivo del usuario; Desolate Land cuenta; Utility
        // Umbrella lo anula); +1/+1 en cualquier otro caso.
        if (mv.id == "growth") {
            const Weather ew = EffectiveWeatherFor(EffectiveWeather(), att);
            if (ew == Weather::Sun || ew == Weather::DesolateLand) {
                boostsToApply["atk"] = 2;
                boostsToApply["spa"] = 2;
            }
        }
        if (ApplyBoosts(effectTarget, boostsToApply, mv.id, user)) didSomething = true;
    }
    // M1l-f: pseudoWeather Fairy Lock (target all): duracion 2; falla (sin onFieldRestart) si ya esta activo.
    if (mv.pseudoWeather == "fairylock") {
        if (fairyLockTurns > 0) {
            statusMoveFailed = true;
        } else {
            fairyLockTurns = 2;
            Event a;
            a.type = EventType::Activate;
            a.side = side;
            a.slot = slot;
            a.otherSide = target.Valid() ? target.side : foe;
            a.otherSlot = target.Valid() ? target.slot : foeSlot;
            a.moveId = mv.id;
            a.text = "fairylock";
            a.value = 1;
            Emit(a);
            didSomething = true;
        }
    }
    // Curacion (Recover...): falla con los PS llenos.
    if (mv.healNum > 0) {
        BattlePokemon& t = MonAt(effectTarget);
        if (t.hp >= t.stats[StatHp]) {
            Event e;
            e.type = EventType::Failed;
            e.side = side;
            e.slot = slot;
            e.otherSide = foe;
            e.otherSlot = foeSlot;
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
        e.slot = effectTarget.slot;
        e.moveId = mv.id;
        e.value = t.hp - before;
        Emit(e);
        didSomething = true;
    }
    if (!mv.volatileStatus.empty()) {
        if (mv.volatileStatus == "confusion") {
            if (ApplyVolatileConfusion(effectTarget)) didSomething = true;
        } else if (mv.volatileStatus == "flinch") {
            if (!MonAt(effectTarget).dynamaxed) {
                if (EffAbility(MonAt(effectTarget)) != "innerfocus") {
                    MonAt(effectTarget).flinch = true;
                }
                didSomething = true;
            }
        } else if (mv.volatileStatus == "focusenergy") {
            // Focus Energy (y Lansat Berry): volatil focusenergy (+2 critRatio hasta cambiar).
            BattlePokemon& t = MonAt(effectTarget);
            if (!t.fainted) {
                t.focusEnergy = true;
                didSomething = true;
            }
        } else if (IsShieldKind(mv.volatileStatus)) {
            // Familia Protect/Detect/escudos y Endure: el escudo dura 1 turno (se limpia en el residual) y el
            // onHit del movimiento anade o reinicia stall (duracion 2; contador 3 -> 9 -> ... -> 729).
            BattlePokemon& self = MonAt(effectTarget);
            self.protectKind = mv.volatileStatus;
            Event v;
            v.type = EventType::Volatile;
            v.side = tgt;
            v.slot = effectTarget.slot;
            v.otherSide = side;
            v.otherSlot = slot;
            v.moveId = mv.id;
            v.text = mv.volatileStatus;
            v.value = 1;
            Emit(v);
            if (self.stallTurns > 0) {
                if (self.stallCounter < 729) self.stallCounter *= 3; // counterMax 729
                if (self.stallCounter > 729) self.stallCounter = 729;
            } else {
                self.stallCounter = 3;
            }
            self.stallTurns = 2;
            Event sv;
            sv.type = EventType::Volatile;
            sv.side = tgt;
            sv.slot = effectTarget.slot;
            sv.otherSide = side;
            sv.otherSlot = slot;
            sv.moveId = mv.id;
            sv.text = "stall";
            sv.value = self.stallCounter;
            Emit(sv);
            didSomething = true;
        } else if (mv.volatileStatus == "substitute") {
            // onStart: fija el PS del sustituto (floor(maxPS/4)), emite Volatile y quita partiallytrapped
            // en silencio; onHit: directDamage(floor(maxPS/4)) sin evento Damage de Showdown ni bayas.
            BattlePokemon& self = MonAt(effectTarget);
            self.subHp = self.stats[StatHp] / 4;
            Event v;
            v.type = EventType::Volatile;
            v.side = tgt;
            v.slot = effectTarget.slot;
            v.otherSide = side;
            v.otherSlot = slot;
            v.moveId = mv.id;
            v.text = "substitute";
            v.value = self.subHp;
            Emit(v);
            if (self.partialTrapTurns > 0) {
                self.partialTrapTurns = 0;
                self.partialTrapMove.clear();
                self.partialTrapDivisor = 8;
                self.partialTrapSourceSide = -1;
                self.partialTrapSourceTeam = -1;
                Event pv;
                pv.type = EventType::Volatile;
                pv.side = tgt;
                pv.slot = effectTarget.slot;
                pv.otherSide = side;
                pv.otherSlot = slot;
                pv.moveId = "substitute";
                pv.text = "partiallytrapped";
                pv.value = 0;
                Emit(pv);
            }
            if (self.subHp > 0) {
                const int cost = self.subHp;
                self.hp -= cost;
                if (self.hp < 0) self.hp = 0;
                Event d;
                d.type = EventType::Damage;
                d.side = tgt;
                d.slot = effectTarget.slot;
                d.otherSide = side;
                d.otherSlot = slot;
                d.moveId = mv.id;
                d.value = cost;
                d.text = "substitute";
                Emit(d);
            }
            didSomething = true;
        } else if (mv.volatileStatus == "noretreat") {
            // No Retreat: si el usuario ya estaba atrapado por el volatil "trapped" no se autoatrapa (onTry borra
            // move.volatileStatus); si no, anade noretreat. Los boosts ya se aplicaron en el bloque generico.
            if (att.boundTrapMove.empty()) {
                att.noRetreat = true;
                Event v;
                v.type = EventType::Volatile;
                v.side = side;
                v.otherSide = foe;
                v.moveId = mv.id;
                v.text = "noretreat";
                v.value = 1;
                Emit(v);
            }
            didSomething = true;
        } else if (mv.volatileStatus == "gastroacid") {
            // Gastro Acid (movimiento): anula la habilidad del objetivo mientras siga activo.
            BattlePokemon& t = MonAt(effectTarget);
            if (!t.fainted && !t.gastroacid) {
                t.gastroacid = true;
                Event v;
                v.type = EventType::Volatile;
                v.side = effectTarget.side;
                v.slot = effectTarget.slot;
                v.otherSide = side;
                v.otherSlot = slot;
                v.moveId = mv.id;
                v.text = "gastroacid";
                v.value = 1;
                Emit(v);
                didSomething = true;
            }
        }
    }
    if (!mv.status.empty()) {
        const Status st = StatusFromCode(mv.status);
        if (st != Status::None) {
            if (ApplyStatus(effectTarget, st, false, user, false, mv.id, "move")) didSomething = true;
            else statusMoveFailed = true;
        }
    }
    // Trampas de entrada (Stealth Rock, Spikes, Toxic Spikes, Sticky Web, G-Max Steelsurge), pantallas (Reflect,
    // Light Screen, Aurora Veil) y Tailwind. Otras sideCondition (Safeguard, Mist...) siguen siendo no-op con exito.
    const bool modeledSide = mv.sideCondition == "stealthrock" || mv.sideCondition == "spikes" ||
                             mv.sideCondition == "toxicspikes" || mv.sideCondition == "stickyweb" ||
                             mv.sideCondition == "reflect" || mv.sideCondition == "lightscreen" ||
                             mv.sideCondition == "auroraveil" || mv.sideCondition == "tailwind";
    if (modeledSide) {
        if (ApplySideCondition(tgt, mv.sideCondition, user, mv.id)) didSomething = true;
        else statusMoveFailed = true;
    }
    // Movimientos de clima (Sunny Day, Rain Dance, Sandstorm, Snowscape, Hail): duran 5 turnos (8 con la roca del usuario).
    if (!mv.weather.empty()) {
        const Weather w = WeatherFromCode(mv.weather);
        int turns = 5;
        if (ItemActive(att) && ((w == Weather::Sun && att.itemId == "heatrock") || (w == Weather::Rain && att.itemId == "damprock") ||
            (w == Weather::Sand && att.itemId == "smoothrock") ||
            ((w == Weather::Snow || w == Weather::Hail) && att.itemId == "icyrock"))) {
            turns = 8;
        }
        if (SetWeather(w, turns, side, mv.id)) didSomething = true;
        else statusMoveFailed = true;
    }
    // Terrenos (Electric/Grassy/Psychic/Misty Terrain): duran 5 turnos (8 con Terrain Extender del usuario).
    if (!mv.terrain.empty()) {
        const Terrain t = TerrainFromCode(mv.terrain);
        const int turns = (ItemActive(att) && att.itemId == "terrainextender") ? 8 : 5;
        if (SetTerrain(t, turns, side, mv.id)) didSomething = true;
        else statusMoveFailed = true;
    }
    // Chilly Reception (selfSwitch): con banca el movimiento tiene exito aunque el clima falle (didSomething = true
    // sobrescribe el fallo de SetWeather, como Showdown); sin banca solo tiene exito si puso la nieve.
    const bool chilly = mv.id == "chillyreception";
    bool chillySelfSwitch = false;
    if (chilly && AnyAliveBench(side) && !att.fainted) {
        didSomething = true;
        statusMoveFailed = false;
        chillySelfSwitch = true;
    }
    // Defog (onHit de Showdown): evasion -1 al objetivo; quita pantallas del lado rival y trampas de ambos lados
    // (antes el rival, luego el propio; orden Spikes, TSpikes, Stealth Rock, Sticky Web, Steelsurge); limpia el
    // terreno. Quitar pantallas o limpiar terreno no da exito por si solo (solo la evasion o las trampas); el
    // terreno se limpia aunque el movimiento acabe fallando.
    if (mv.id == "defog") {
        bool ok = false;
        std::map<std::string, int> evaDrop;
        evaDrop["evasion"] = -1;
        // Defog tiene bypasssub: contra un sustituto no baja evasion (solo limpia pantallas/trampas/terreno).
        if (MonAt(effectTarget).subHp < 0 && ApplyBoosts(effectTarget, evaDrop, mv.id, user)) ok = true;
        RemoveScreens(tgt, mv.id);
        if (RemoveAllHazards(tgt, mv.id)) ok = true;
        if (RemoveAllHazards(side, mv.id)) ok = true;
        ClearTerrain(mv.id);
        if (ok) didSomething = true;
        else statusMoveFailed = true;
    }
    // Movimientos de estado con efectos que el motor modela (etapas, curacion, confusion/flinch, focusenergy,
    // estado primario, trampas, pantallas, tailwind, clima, terreno, Chilly Reception, Parting Shot, Haze, Defog,
    // escudos Protect/Endure/Max Guard, sustituto y M1l-c).
    const bool modeledShield = IsShieldKind(mv.volatileStatus);
    const bool modeledM1lf = mv.id == "meanlook" || mv.id == "block" || mv.id == "spiderweb" ||
                             mv.volatileStatus == "octolock" || mv.volatileStatus == "noretreat" ||
                             mv.volatileStatus == "gastroacid" || mv.id == "trick" || mv.id == "switcheroo" ||
                             mv.id == "corrosivegas" || mv.id == "purify" || mv.id == "strengthsap" ||
                             mv.id == "tidyup" || mv.id == "takeheart" || mv.id == "junglehealing" ||
                             mv.id == "lunarblessing" || mv.id == "synthesis" || mv.id == "morningsun" ||
                             mv.id == "moonlight" || mv.id == "shoreup" || mv.id == "clangoroussoul" ||
                             mv.id == "filletaway" || mv.id == "psychup" || mv.id == "spite" ||
                             mv.id == "floralhealing" || mv.id == "healpulse" ||
                             mv.pseudoWeather == "fairylock";
    const bool hasModeledEffect = !mv.boosts.empty() || mv.healNum > 0 ||
                                  mv.volatileStatus == "confusion" || mv.volatileStatus == "flinch" ||
                                  mv.volatileStatus == "focusenergy" || mv.volatileStatus == "followme" ||
                                  mv.volatileStatus == "ragepowder" || modeledShield ||
                                  mv.volatileStatus == "substitute" || modeledM1lf ||
                                  !mv.status.empty() || modeledSide || !mv.weather.empty() ||
                                  !mv.terrain.empty() || chilly || mv.id == "defog" ||
                                  mv.id == "partingshot" || mv.id == "haze" || mv.id == "followme" ||
                                  mv.id == "ragepowder" || mv.id == "helpinghand" || mv.id == "afteryou" ||
                                  mv.id == "instruct" || mv.id == "healpulse" || mv.id == "lifedew" || mv.id == "junglehealing" ||
                                  mv.id == "lunarblessing" || mv.id == "aromatherapy" || mv.id == "healbell" ||
                                  mv.id == "rest" || mv.id == "sleeptalk" || mv.id == "painsplit" ||
                                  mv.id == "bellydrum" ||
                                  mv.id == "wish" || mv.id == "healingwish" || mv.id == "lunardance" ||
                                  mv.forceSwitch || mv.id == "teleport" || mv.id == "batonpass" ||
                                  mv.id == "revivalblessing" || mv.id == "matblock";
    if (!hasModeledEffect) {
        // Sin efectos modelados (Splash, Celebrate, ...): en Showdown no cuentan como movimiento fallido.
        turnMoveResult[side][slot] = 1;
    } else if (!didSomething || statusMoveFailed) {
        // Si el estado primario falla, Showdown da el movimiento por fallido aunque las etapas se apliquen
        // (Toxic Thread: baja Velocidad y luego falla el veneno -> moveThisTurnResult = false).
        Event e;
        e.type = EventType::Failed;
        e.side = side;
        e.slot = slot;
        e.otherSide = foe;
        e.otherSlot = foeSlot;
        e.moveId = mv.id;
        e.text = "noeffect";
        Emit(e);
    } else {
        turnMoveResult[side][slot] = 1;
        const bool isRevival = mv.id == "revivalblessing";
        const bool selfSwitchOk = (chilly ? chillySelfSwitch : (mv.selfSwitch && selfSwitchAllowed));
        if (selfSwitchOk && !att.fainted && (isRevival || AnyAliveBench(side))) {
            actionSelfSwitch = true;
            actionSelfSwitchSide = side;
            actionSelfSwitchSlot = slot;
            if (actionSelfSwitchKind.empty()) {
                actionSelfSwitchKind = (mv.selfSwitchKind == "copyvolatile" || mv.selfSwitchKind == "shedtail")
                                           ? mv.selfSwitchKind
                                           : "true";
            }
            if (actionSelfSwitchMoveId.empty()) actionSelfSwitchMoveId = mv.id;
        }
    }
    // AfterMoveSecondarySelf (Throat Spray): movimiento de estado con exito y flags.sound (Howl, Noble Roar...).
    if (turnMoveResult[side][slot] == 1 && ItemActive(att) && att.itemId == "throatspray" && mv.sound && !att.fainted) {
        ConsumeUseItem(user, "throatspray", data.items.at("throatspray").boosts);
    }
}

void Battle::ResolveAction(int side, int idx, const ActiveMove& amIn, bool called, const std::string& calledFrom) {
    if (side < 0 || side > 1) return;
    SlotRef t{1 - side, 0};
    ResolveActionSlot(SlotRef{side, 0}, t, idx, amIn, called, calledFrom);
    SetEmitContext(SlotRef{-1, -1}, SlotRef{-1, -1});
}

// ===== M1m: helpers multi-ranura =====

MultiCalcContext Battle::BuildMultiCalcContext(SlotRef user, SlotRef target, bool spreadHit) {
    MultiCalcContext ctx;
    ctx.spreadHit = spreadHit;
    const BattlePokemon* att = MonPtr(user);
    if (!att) return ctx;
    ctx.helpingHandStacks = att->helpingHandStacks;
    if (target.Valid()) ctx.defenderUnnerved = OpponentUnnerve(target.side);
    const bool attPlusMinus = (EffAbility(*att) == "plus" || EffAbility(*att) == "minus");
    for (const SlotRef& s : ActiveSlots(false)) {
        const BattlePokemon& mon = MonAt(s);
        if (mon.fainted || mon.hp <= 0) continue;
        if (s.side == user.side && s.slot != user.slot) {
            const std::string& ab = EffAbility(mon);
            if (ab == "battery") ctx.allyBattery++;
            else if (ab == "powerspot") ctx.allyPowerSpot++;
            else if (ab == "steelyspirit") ctx.allySteelSpirit++;
            if (attPlusMinus && (ab == "plus" || ab == "minus")) ctx.plusMinus = true;
        }
        if (target.Valid() && !mon.fainted && s.side == target.side && s.slot != target.slot && EffAbility(mon) == "friendguard") {
            ctx.friendGuardSpeeds.push_back(EffectiveSpeed(data, mon, EffectiveWeather()));
        }
        // Ruin de terceros activos (ni atacante ni objetivo); el objetivo lo cubre CalcDamageImpl con abD/ignoreAbility.
        if (!(s == user) && !(target.Valid() && s == target)) {
            const std::string& ab = EffAbility(mon);
            if (ab == "tabletsofruin") ctx.otherRuinAtk = true;
            else if (ab == "vesselofruin") ctx.otherRuinSpA = true;
            else if (ab == "swordofruin") ctx.otherRuinDef = true;
            else if (ab == "beadsofruin") ctx.otherRuinSpD = true;
            else if (ab == "darkaura") ctx.otherDarkAura = true;
            else if (ab == "fairyaura") ctx.otherFairyAura = true;
            else if (ab == "aurabreak") ctx.otherAuraBreak = true;
        }
    }
    return ctx;
}

bool Battle::WillMoveTeam(int side, int teamIndex) const {
    if (side < 0 || side > 1 || teamIndex < 0) return false;
    if (format == cc::Format::Singles) {
        return active[side][0] == teamIndex && pendingMove[side][0];
    }
    for (const QueuedAction& a : queue) {
        if (a.side == side && a.teamIndex == teamIndex && a.kind == ChoiceKind::Move) return true;
    }
    return false;
}

bool Battle::WillMoveAt(SlotRef s) const {
    if (!s.Valid() || s.slot >= activePerHalf) return false;
    const int idx = active[s.side][s.slot];
    if (idx < 0) return false;
    return WillMoveTeam(s.side, idx);
}

void Battle::SwapPositions(int side, int fromSlot, int toSlot, const std::string& reason) {
    if (side < 0 || side > 1) return;
    if (fromSlot < 0 || fromSlot >= activePerHalf || toSlot < 0 || toSlot >= activePerHalf) return;
    if (fromSlot == toSlot) return;
    std::swap(active[side][fromSlot], active[side][toSlot]);
    if (fromSlot < static_cast<int>(partyOrder[side].size()) && toSlot < static_cast<int>(partyOrder[side].size())) {
        std::swap(partyOrder[side][fromSlot], partyOrder[side][toSlot]);
    }
    std::swap(turnMoveResult[side][fromSlot], turnMoveResult[side][toSlot]);
    Event e;
    e.type = EventType::Swapped;
    e.side = side;
    e.slot = toSlot;
    e.value = fromSlot;
    e.text = reason;
    Emit(e);
}

void Battle::SortQueue(std::vector<QueuedAction>& q) {
    if (q.size() < 2) return;
    std::stable_sort(q.begin(), q.end(), [](const QueuedAction& a, const QueuedAction& b) {
        if (a.order != b.order) return a.order < b.order;
        if (a.priorityTenths != b.priorityTenths) return a.priorityTenths > b.priorityTenths;
        if (a.speed != b.speed) return a.speed > b.speed;
        return false;
    });
    int i = 0;
    const int n = static_cast<int>(q.size());
    while (i < n) {
        int j = i + 1;
        while (j < n && q[static_cast<size_t>(j)].order == q[static_cast<size_t>(i)].order &&
               q[static_cast<size_t>(j)].priorityTenths == q[static_cast<size_t>(i)].priorityTenths &&
               q[static_cast<size_t>(j)].speed == q[static_cast<size_t>(i)].speed) {
            ++j;
        }
        int pos = i;
        while (pos < j - 1) {
            const int nextIndex = rng.Random(pos, j);
            if (pos != nextIndex) std::swap(q[static_cast<size_t>(pos)], q[static_cast<size_t>(nextIndex)]);
            ++pos;
        }
        i = j;
    }
}

void Battle::RecomputeAndSortQueue() {
    for (QueuedAction& a : queue) {
        const int sl = SlotOfTeamIndex(a.side, a.teamIndex);
        if (sl < 0) continue;
        BattlePokemon* p = MutableMonPtr(SlotRef{a.side, sl});
        if (!p || p->fainted) continue;
        SlotRef user{a.side, sl};
        if (a.kind == ChoiceKind::Move) {
            if (a.moveIndex < 0 || a.moveIndex >= 4 || p->moveIds[a.moveIndex].empty()) continue;
            const MoveData& baseMv = data.Move(p->moveIds[a.moveIndex]);
            if (!a.am.move.id.empty()) {
                (void)GetTargetForAction(user, a.am.move, a.targetLoc, SlotRef{-1, -1}, false, true);
                a.priorityTenths = a.am.actionPriority * 10 + a.fractional;
            } else {
                (void)GetTargetForAction(user, baseMv, a.targetLoc, SlotRef{-1, -1}, false, true);
                a.priorityTenths = MovePriority(data, baseMv, *p, terrain) * 10 + a.fractional;
            }
        }
        a.speed = EffectiveSpeed(data, *p, EffectiveWeather());
    }
    SortQueue(queue);
}

// Comprobaciones previas al movimiento para acciones multiobjetivo (spread / multi-estado / apoyo multiple).
// Para objetivos unicos se usa ResolveActionSlot, que repite la misma secuencia internamente.
bool Battle::BeforeMoveChecksMulti(SlotRef user, SlotRef primaryTarget, int idx, ActiveMove& am, int& magnitudeBp, bool external, const MoveData* overrideMove) {
    if (winner >= 0) return false;
    BattlePokemon* ap = MutableMonPtr(user);
    if (!ap || ap->fainted) return false;
    BattlePokemon& att = *ap;
    if (overrideMove) {
        am.move = *overrideMove;
        am.baseMoveId = overrideMove->id;
    } else {
        if (idx < 0 || idx >= 4 || att.moveIds[idx].empty()) return false;
    }
    att.activeMoveActions++; // M1l-e: runMove incrementa al intentar moverse en la ruta multiobjetivo
    MoveData& mv = am.move;
    const int side = user.side;
    const int slot = user.slot;
    if (primaryTarget.Valid()) SetEmitContext(user, primaryTarget);
    actionSelfSwitch = false;
    actionSelfSwitchSide = -1;
    actionSelfSwitchSlot = 0;
    turnMoveResult[side][slot] = 2;
    auto emitCured = [&](SlotRef who, Status st, const std::string& moveId) {
        Event e;
        e.type = EventType::StatusCured;
        e.side = who.side;
        e.slot = who.slot;
        e.status = st;
        e.moveId = moveId;
        Emit(e);
    };
    auto emitFailed = [&](const std::string& text) {
        Event e;
        e.type = EventType::Failed;
        e.side = side;
        e.slot = slot;
        e.otherSide = primaryTarget.Valid() ? primaryTarget.side : -1;
        e.otherSlot = primaryTarget.Valid() ? primaryTarget.slot : -1;
        e.moveId = mv.id;
        e.text = text;
        Emit(e);
    };
    auto clearDestinyBond = [&]() {
        if (!att.destinyBond) return;
        att.destinyBond = false;
        if (att.hp > 0 && !att.fainted) {
            Event v;
            v.type = EventType::Volatile;
            v.side = side;
            v.slot = slot;
            v.otherSide = primaryTarget.Valid() ? primaryTarget.side : -1;
            v.otherSlot = primaryTarget.Valid() ? primaryTarget.slot : -1;
            v.moveId = mv.id;
            v.text = "destinybond";
            v.value = 0;
            Emit(v);
        }
    };
    if (att.status == Status::Sleep) {
        att.statusCounter -= (EffAbility(att) == "earlybird") ? 2 : 1;
        if (att.statusCounter > 0) {
            clearDestinyBond();
            emitFailed("asleep");
            if (!mv.sleepUsable) return false;
        } else {
            att.statusCounter = 0;
            att.status = Status::None;
            emitCured(user, Status::Sleep, "");
        }
    }
    if (att.status == Status::Freeze) {
        if (mv.defrost || rng.RandomChance(1, 5)) {
            att.status = Status::None;
            emitCured(user, Status::Freeze, "");
        } else {
            clearDestinyBond();
            emitFailed("frozen");
            return false;
        }
    }
    // Truant (onBeforeMovePriority 9): alterna turno de movimiento y descanso.
    if (EffAbility(att) == "truant") {
        if (att.truantSkip) {
            att.truantSkip = false;
            clearDestinyBond();
            emitFailed("truant");
            return false;
        }
        att.truantSkip = true;
    }
    if (att.flinch) {
        att.flinch = false;
        clearDestinyBond();
        emitFailed("flinch");
        if (EffAbility(att) == "steadfast") {
            std::map<std::string, int> b;
            b["spe"] = 1;
            ApplyBoosts(user, b, "", user);
        }
        return false;
    }
    // M1l-b: BeforeMove de Showdown (prioridades 7/5/4) tambien en movimientos multi-objetivo.
    if (!(am.isZ && am.isZOrMaxPowered) && att.disableTurns > 0 && mv.id == att.disableMoveId) {
        clearDestinyBond();
        emitFailed("disable");
        return false;
    }
    if (!(am.isZ && am.isZOrMaxPowered) && att.tauntTurns > 0 && mv.category == "Status" && mv.id != "mefirst") {
        clearDestinyBond();
        emitFailed("taunt");
        return false;
    }
    if (!am.isZOrMaxPowered && mv.id != "struggle") {
        bool imprisoned = false;
        for (const SlotRef& fs : ActiveSlots(false)) {
            if (fs.side == side) continue;
            const BattlePokemon* fp = MonPtr(fs);
            if (!fp || fp->fainted || !fp->imprison) continue;
            for (const std::string& id : fp->moveIds) {
                if (id == mv.id) { imprisoned = true; break; }
            }
            if (imprisoned) break;
        }
        if (imprisoned) {
            clearDestinyBond();
            emitFailed("imprison");
            return false;
        }
    }
    if (att.confused) {
        att.confusionTime--;
        if (att.confusionTime <= 0) {
            att.confused = false;
            att.confusionTime = 0;
        } else if (rng.Random(100) < 33) {
            const int roll = rng.Random(16);
            int cdamg = CalcConfusionDamage(data, att, roll);
            if (ItemActive(att) && att.itemId == "focusband") {
                const int fb = rng.Random(10);
                if (fb == 0 && cdamg >= att.hp) cdamg = att.hp - 1;
            }
            att.hp -= cdamg;
            if (att.hp < 0) att.hp = 0;
            Event cd;
            cd.type = EventType::Damage;
            cd.side = side;
            cd.slot = slot;
            cd.otherSide = side;
            cd.otherSlot = slot;
            cd.moveId = "confusion";
            cd.value = cdamg;
            Emit(cd);
            att.hurtThisTurn = true;
            RunUpdate();
            if (att.hp == 0) {
                NoteFaint(side);
                att.fainted = true;
                Event f;
                f.type = EventType::Faint;
                f.side = side;
                f.slot = slot;
                Emit(f);
                OnAnyFaint(side);
                CheckWinner();
            }
            clearDestinyBond();
            return false;
        }
    }
    if (att.status == Status::Paralysis && rng.RandomChance(1, 4)) {
        clearDestinyBond();
        emitFailed("fullyparalyzed");
        return false;
    }
    if (att.destinyBond && mv.id != "destinybond") clearDestinyBond();
    if (!external) {
        if (att.pp[idx] <= 0) {
            emitFailed("nop");
            return false;
        }
        att.pp[idx]--;
        if (OnTryHitTargetsFoe(mv.target)) {
            for (const SlotRef& ps : AdjacentFoes(side, slot)) {
                BattlePokemon* pdef = MutableMonPtr(ps);
                if (pdef && !pdef->fainted && EffAbility(*pdef) == "pressure" && att.pp[idx] > 0) att.pp[idx]--;
            }
        }
        att.lastMoveId = mv.id;
        if ((!att.dynamaxed && !am.isZ && !am.isMax &&
             (ItemActive(att) && (att.itemId == "choiceband" || att.itemId == "choicespecs" || att.itemId == "choicescarf"))) ||
            EffAbility(att) == "gorillatactics") {
            att.choiceLockSlot = idx;
        }
        att.lastMoveId = am.move.id;
        att.lastMoveBaseId = am.baseMoveId;
        att.lastMoveWasZ = am.isZ;
        att.lastMoveWasMax = am.isMax;
        if (ItemActive(att) && att.itemId == "metronome") {
            if (att.metronomeLastMove == mv.id && !att.lastTurnMoveFailed) att.metronomeCount++;
            else att.metronomeCount = 0;
            att.metronomeLastMove = mv.id;
        } else {
            att.metronomeLastMove.clear();
            att.metronomeCount = 0;
        }
    }
    magnitudeBp = 0;
    if (mv.id == "magnitude") {
        const int i = rng.Random(100);
        if (i < 5) magnitudeBp = 10;
        else if (i < 15) magnitudeBp = 30;
        else if (i < 35) magnitudeBp = 50;
        else if (i < 65) magnitudeBp = 70;
        else if (i < 85) magnitudeBp = 90;
        else if (i < 95) magnitudeBp = 110;
        else magnitudeBp = 150;
    }
    if (!am.isZ && !am.isMax) {
        if (mv.id == "terrainpulse" && terrain != Terrain::None && IsGroundedMon(data, att)) {
            switch (terrain) {
                case Terrain::Electric: mv.type = "electric"; break;
                case Terrain::Grassy: mv.type = "grass"; break;
                case Terrain::Psychic: mv.type = "psychic"; break;
                case Terrain::Misty: mv.type = "fairy"; break;
                default: break;
            }
        } else if (mv.id == "ragingbull") {
            if (att.speciesId == "taurospaldeacombat") mv.type = "fighting";
            else if (att.speciesId == "taurospaldeablaze") mv.type = "fire";
            else if (att.speciesId == "taurospaldeaaqua") mv.type = "water";
        }
    }
    if (am.isZ) {
        zMoveUsed[side] = true;
        Event zp;
        zp.type = EventType::ZPower;
        zp.side = side;
        zp.slot = slot;
        zp.otherSide = primaryTarget.Valid() ? primaryTarget.side : (1 - side);
        zp.otherSlot = primaryTarget.Valid() ? primaryTarget.slot : -1;
        zp.moveId = am.move.id;
        zp.text = am.baseMoveId;
        Emit(zp);
    }
    Event used;
    used.type = EventType::MoveUsed;
    used.side = side;
    used.slot = slot;
    used.otherSide = primaryTarget.Valid() ? primaryTarget.side : (1 - side);
    used.otherSlot = primaryTarget.Valid() ? primaryTarget.slot : -1;
    used.targetSlot = primaryTarget.Valid() ? primaryTarget.slot : -1;
    used.moveId = am.move.id;
    if (am.isZ || am.isMax) used.text = am.baseMoveId;
    used.value = idx;
    Emit(used);
    if (am.isMax) {
        Event mm;
        mm.type = EventType::MaxMove;
        mm.side = side;
        mm.slot = slot;
        mm.otherSide = primaryTarget.Valid() ? primaryTarget.side : (1 - side);
        mm.otherSlot = primaryTarget.Valid() ? primaryTarget.slot : -1;
        mm.moveId = am.move.id;
        mm.text = am.baseMoveId;
        mm.value = am.isGMax ? 1 : 0;
        Emit(mm);
    }
    if (am.isZStatus) RunZPower(user, am);
    const Weather moveWeather = EffectiveWeather();
    if ((moveWeather == Weather::DesolateLand && am.move.type == "water" && am.move.category != "Status") ||
        (moveWeather == Weather::PrimordialSea && am.move.type == "fire" && am.move.category != "Status")) {
        Event e;
        e.type = EventType::Failed;
        e.side = side;
        e.slot = slot;
        e.otherSide = primaryTarget.Valid() ? primaryTarget.side : -1;
        e.otherSlot = primaryTarget.Valid() ? primaryTarget.slot : -1;
        e.moveId = am.move.id;
        e.text = (moveWeather == Weather::DesolateLand) ? "desolateland" : "primordialsea";
        turnMoveResult[side][slot] = 3; // NOT_FAIL como ResolveActionSlot
        Emit(e);
        return false;
    }
    // Armor Tail / Dazzling / Queenly Majesty (onFoeTryMove): bloquean movimientos de prioridad efectiva > 0
    // lanzados contra cualquier rival adyacente (protegen tambien a sus aliados; no a self/foeSide).
    if (OnTryHitTargetsFoe(mv.target) && MovePriority(data, mv, att, terrain) > 0) {
        for (const SlotRef& ps : ActiveSlots(false)) {
            if (ps.side == side) continue;
            const BattlePokemon* q = MonPtr(ps);
            if (!q || q->fainted) continue;
            const std::string& ab = EffAbility(*q);
            if (ab == "armortail" || ab == "dazzling" || ab == "queenlymajesty") {
                Event e;
                e.type = EventType::Failed;
                e.side = side;
                e.slot = slot;
                e.otherSide = ps.side;
                e.otherSlot = ps.slot;
                e.moveId = mv.id;
                e.text = ab;
                Emit(e);
                return false;
            }
        }
    }
    // Damp (onAnyTryMove): cancela autodestruccion y Mind Blown sin tiradas.
    if (mv.selfdestruct == "always" || mv.id == "mindblown") {
        bool dampBlocked = false;
        for (const SlotRef& ds : ActiveSlots(false)) {
            const BattlePokemon* q = MonPtr(ds);
            if (q && !q->fainted && q->hp > 0 && EffAbility(*q) == "damp") { dampBlocked = true; break; }
        }
        if (dampBlocked) {
            emitFailed("damp");
            return false;
        }
    }
    if (!am.isZ && !am.isMax) mv.type = ModifiedMoveType(data, att, mv, terrain);
    if (mv.id == "steelroller" && terrain == Terrain::None) {
        emitFailed("noterrain");
        return false;
    }
    if (mv.id == "auroraveil" && EffectiveWeather() != Weather::Snow && EffectiveWeather() != Weather::Hail) {
        emitFailed("weather");
        return false;
    }
    if (IsModeledStallMove(mv) && att.stallTurns > 0) {
        const int counter = att.stallCounter > 0 ? att.stallCounter : 1;
        const bool stallOk = rng.Random(counter) < 1;
        if (!stallOk) {
            att.stallTurns = 0;
            att.stallCounter = 0;
            Event v;
            v.type = EventType::Volatile;
            v.side = side;
            v.slot = slot;
            v.moveId = mv.id;
            v.text = "stall";
            v.value = 0;
            Emit(v);
            Event e;
            e.type = EventType::Failed;
            e.side = side;
            e.slot = slot;
            e.otherSide = primaryTarget.Valid() ? primaryTarget.side : -1;
            e.otherSlot = primaryTarget.Valid() ? primaryTarget.slot : -1;
            e.moveId = mv.id;
            e.text = "stall";
            Emit(e);
            return false;
        }
    }
    return true;
}

void Battle::RunDancer(SlotRef user, const MoveData& mv, SlotRef primaryTarget, bool didSomething) {
    if (!mv.dance || !didSomething || winner >= 0) return;
    if (!primaryTarget.Valid()) primaryTarget = user;
    struct DancerCand {
        SlotRef slot;
        int storedSpe;
        int order;
    };
    std::vector<DancerCand> dancers;
    for (const SlotRef& s : ActiveSlots(false)) {
        if (s == user) continue;
        const BattlePokemon* p = MonPtr(s);
        if (!p || p->fainted || p->abilityId != "dancer") continue;
        dancers.push_back({s, p->stats[StatSpe], effectOrderCounter++});
    }
    if (dancers.empty()) return;
    std::stable_sort(dancers.begin(), dancers.end(), [](const DancerCand& a, const DancerCand& b) {
        if (a.storedSpe != b.storedSpe) return a.storedSpe > b.storedSpe;
        return a.order < b.order;
    });
    const BattlePokemon* original = MonPtr(user);
    for (const DancerCand& dc : dancers) {
        if (winner >= 0) break;
        BattlePokemon* dp = MutableMonPtr(dc.slot);
        if (!dp || dp->fainted) continue;
        SlotRef dancersTarget = user;
        if (original && primaryTarget.Valid() && primaryTarget.side != dc.slot.side && user.side == dc.slot.side) {
            dancersTarget = primaryTarget;
        }
        const int tloc = GetLocOf(dc.slot, dancersTarget);
        Event act;
        act.type = EventType::Activated;
        act.side = dc.slot.side;
        act.slot = dc.slot.slot;
        act.otherSide = user.side;
        act.otherSlot = user.slot;
        act.moveId = mv.id;
        act.text = "dancer";
        Emit(act);
        QueuedAction ext;
        ext.side = dc.slot.side;
        ext.teamIndex = active[dc.slot.side][dc.slot.slot];
        ext.kind = ChoiceKind::Move;
        ext.moveIndex = 0;
        ext.targetLoc = tloc;
        ext.order = 200;
        ext.priorityTenths = MovePriority(data, mv, *dp, terrain) * 10;
        ext.speed = EffectiveSpeed(data, *dp, EffectiveWeather());
        ActiveMove copyAm;
        copyAm.move = mv;
        copyAm.baseMoveId = mv.id;
        copyAm.actionPriority = MovePriority(data, mv, *dp, terrain);
        ResolveQueuedMove(ext, true, nullptr, &copyAm);
        if (winner < 0) {
            ApplyAfterMoveItems();
            RunUpdate();
        }
    }
}

void Battle::ResolveQueuedMove(const QueuedAction& a, bool external, const MoveData* overrideMove, const ActiveMove* overrideAm) {
    if (winner >= 0) return;
    int slotNow = SlotOfTeamIndex(a.side, a.teamIndex);
    if (slotNow < 0) return;
    SlotRef user{a.side, slotNow};
    BattlePokemon* up = MutableMonPtr(user);
    if (!up || up->fainted) return;
    if (!overrideMove && !overrideAm) {
        if (a.moveIndex < 0 || a.moveIndex >= 4 || up->moveIds[a.moveIndex].empty()) return;
    }
    actionSelfSwitch = false;
    actionSelfSwitchSide = -1;
    actionSelfSwitchSlot = 0;
    actionSelfSwitchKind.clear();
    actionSelfSwitchMoveId.clear();
    ActiveMove am;
    if (overrideAm) {
        am = *overrideAm;
    } else if (overrideMove) {
        am.move = *overrideMove;
        am.baseMoveId = overrideMove->id;
        am.actionPriority = MovePriority(data, *overrideMove, *up, terrain);
    } else if (!a.am.move.id.empty()) {
        am = a.am;
    } else {
        const MoveData& base = data.Move(up->moveIds[a.moveIndex]);
        am.move = base;
        am.baseMoveId = base.id;
        am.actionPriority = MovePriority(data, base, *up, terrain);
    }
    // M1l-b multi: OverrideAction de Encore antes de resolver objetivos/rama (spread, multi-estado o single).
    int moveIdxNow = a.moveIndex;
    if (!external && !overrideMove && !overrideAm && !am.isZ && !am.isMax && up->encoreTurns > 0 &&
        !up->encoreMoveId.empty() && am.move.id != up->encoreMoveId) {
        for (int i = 0; i < 4; ++i) {
            if (up->moveIds[i] == up->encoreMoveId) {
                moveIdxNow = i;
                Choice forced;
                forced.kind = ChoiceKind::Move;
                forced.index = i;
                am = BuildActiveMove(a.side, slotNow, forced, i);
                break;
            }
        }
    }
    const MoveData mvPre = overrideMove ? *overrideMove : am.move;
    SlotRef originalTarget{-1, -1};
    bool hasOrig = false;
    if (a.originalTargetTeam >= 0 && a.originalTargetSide >= 0 && a.originalTargetSide <= 1) {
        const int osl = SlotOfTeamIndex(a.originalTargetSide, a.originalTargetTeam);
        if (osl >= 0) {
            originalTarget = SlotRef{a.originalTargetSide, osl};
            hasOrig = true;
        }
    }
    // runMove: getTarget ANTES de las comprobaciones previas (puede consumir random de objetivo si no vale).
    SlotRef usedTarget;
    const bool scriptedFoeMove = (mvPre.id == "counter" || mvPre.id == "mirrorcoat" ||
                                  mvPre.id == "metalburst" || mvPre.id == "comeuppance");
    if (scriptedFoeMove && up->lastFoeAttackerSide >= 0 && up->lastFoeAttackerSlot >= 0) {
        SlotRef la{up->lastFoeAttackerSide, up->lastFoeAttackerSlot};
        const BattlePokemon* lp = MonPtr(la);
        if (lp && !lp->fainted && lp->hp > 0) usedTarget = la;
    }
    if (!usedTarget.Valid()) usedTarget = GetTargetForAction(user, mvPre, a.targetLoc, originalTarget, hasOrig, true);
    if (!external) {
        if (BattlePokemon* upNow = MutableMonPtr(user)) {
            upNow->lastMoveTargetSide = usedTarget.Valid() ? usedTarget.side : -1;
            upNow->lastMoveTargetSlot = usedTarget.Valid() ? usedTarget.slot : -1;
            upNow->lastMoveTargetLoc = usedTarget.Valid() ? GetLocOf(user, usedTarget) : 0;
        }
    }
    SlotRef primaryTarget = usedTarget.Valid() ? usedTarget : user;
    bool singleResolved = false;
    auto finish = [&]() {
        SetEmitContext(SlotRef{-1, -1}, SlotRef{-1, -1});
        if (winner >= 0) return;
        // AfterMove (White/Mirror Herb) antes de Dancer (Showdown runMove: useMove -> AfterMove -> Dancer).
        ApplyAfterMoveItems();
        const int nowSlot = SlotOfTeamIndex(a.side, a.teamIndex);
        if (nowSlot >= 0) {
            BattlePokemon* actor = MutableMonPtr(SlotRef{a.side, nowSlot});
            SlotRef actorSlot{a.side, nowSlot};
            const bool did = actor && !actor->fainted && turnMoveResult[actorSlot.side][actorSlot.slot] == 1;
            const MoveData danceMv = am.move;
            if (!external && did && danceMv.dance && actor && !actor->fainted) {
                RunDancer(actorSlot, danceMv, primaryTarget, true);
            }
        }
    };
    if (!usedTarget.Valid()) {
        int mag = 0;
        if (!BeforeMoveChecksMulti(user, primaryTarget, moveIdxNow, am, mag, external, overrideMove)) { finish(); return; }
        Event f;
        f.type = EventType::Failed;
        f.side = user.side;
        f.slot = user.slot;
        f.moveId = am.move.id;
        f.text = "notarget";
        Emit(f);
        finish();
        return;
    }
    const std::string tt = am.move.target;
    if (tt == "self" || tt == "all" || tt == "foeSide" || tt == "allySide" || tt == "allyTeam") {
        SlotRef finalTarget = (tt == "self") ? user : (usedTarget.Valid() && MonPtr(usedTarget) ? usedTarget : user);
        primaryTarget = finalTarget;
        resolvingExternal = external;
        ResolveActionSlot(user, finalTarget, moveIdxNow, am);
        resolvingExternal = false;
        singleResolved = true;
    } else if (tt == "allies") {
        bool smart = false;
        std::vector<SlotRef> targets = BuildMoveTargets(user, am.move, user, smart, true);
        primaryTarget = targets.empty() ? user : targets[0];
        if (targets.empty()) {
            int mag = 0;
            if (!BeforeMoveChecksMulti(user, primaryTarget, moveIdxNow, am, mag, external, overrideMove)) { finish(); return; }
            Event f;
            f.type = EventType::Failed;
            f.side = user.side;
            f.slot = user.slot;
            f.moveId = am.move.id;
            f.text = "notarget";
            Emit(f);
        } else if (targets.size() == 1) {
            resolvingExternal = external;
            ResolveActionSlot(user, targets[0], moveIdxNow, am);
            resolvingExternal = false;
            singleResolved = true;
        } else {
            int mag = 0;
            if (!BeforeMoveChecksMulti(user, primaryTarget, moveIdxNow, am, mag, external, overrideMove)) { finish(); return; }
            if (am.move.selfdestruct == "always") {
                BattlePokemon* sd = MutableMonPtr(user);
                if (sd && !sd->fainted) {
                    NoteFaint(user.side);
                    sd->hp = 0;
                    sd->fainted = true;
                    Event sf;
                    sf.type = EventType::Faint;
                    sf.side = user.side;
                    sf.slot = user.slot;
                    Emit(sf);
                    OnAnyFaint(user.side);
                }
            }
            ExecuteMultiStatus(user, moveIdxNow, am, mag, targets, true, external);
        }
    } else if (tt == "allAdjacent" || tt == "allAdjacentFoes") {
        bool smart = false;
        std::vector<SlotRef> targets = BuildMoveTargets(user, am.move, usedTarget.Valid() ? usedTarget : user, smart, true);
        primaryTarget = targets.empty() ? user : targets[0];
        if (targets.empty()) {
            int mag = 0;
            if (!BeforeMoveChecksMulti(user, primaryTarget, moveIdxNow, am, mag, external, overrideMove)) { finish(); return; }
            Event f;
            f.type = EventType::Failed;
            f.side = user.side;
            f.slot = user.slot;
            f.moveId = am.move.id;
            f.text = "notarget";
            Emit(f);
        } else if (targets.size() == 1) {
            resolvingExternal = external;
            ResolveActionSlot(user, targets[0], moveIdxNow, am);
            resolvingExternal = false;
            singleResolved = true;
        } else {
            const bool spreadHit = targets.size() > 1 && !smart;
            int mag = 0;
            if (!BeforeMoveChecksMulti(user, primaryTarget, moveIdxNow, am, mag, external, overrideMove)) { finish(); return; }
            if (am.move.selfdestruct == "always") {
                BattlePokemon* sd = MutableMonPtr(user);
                if (sd && !sd->fainted) {
                    NoteFaint(user.side);
                    sd->hp = 0;
                    sd->fainted = true;
                    Event sf;
                    sf.type = EventType::Faint;
                    sf.side = user.side;
                    sf.slot = user.slot;
                    Emit(sf);
                    OnAnyFaint(user.side);
                }
            }
            if (am.move.IsDamaging()) ExecuteSpreadDamage(user, moveIdxNow, am, mag, targets, spreadHit, smart, external);
            else ExecuteMultiStatus(user, moveIdxNow, am, mag, targets, spreadHit, external);
        }
    } else {
        bool smart = false;
        std::vector<SlotRef> targets = BuildMoveTargets(user, am.move, usedTarget, smart, true);
        primaryTarget = targets.empty() ? user : targets[0];
        if (targets.empty()) {
            int mag = 0;
            if (!BeforeMoveChecksMulti(user, primaryTarget, moveIdxNow, am, mag, external, overrideMove)) { finish(); return; }
            Event f;
            f.type = EventType::Failed;
            f.side = user.side;
            f.slot = user.slot;
            f.moveId = am.move.id;
            f.text = "notarget";
            Emit(f);
        } else if (targets.size() == 1) {
            resolvingExternal = external;
            ResolveActionSlot(user, targets[0], moveIdxNow, am);
            resolvingExternal = false;
            singleResolved = true;
        } else {
            const bool spreadHit = targets.size() > 1 && !smart;
            int mag = 0;
            if (!BeforeMoveChecksMulti(user, primaryTarget, moveIdxNow, am, mag, external, overrideMove)) { finish(); return; }
            if (am.move.selfdestruct == "always") {
                BattlePokemon* sd = MutableMonPtr(user);
                if (sd && !sd->fainted) {
                    NoteFaint(user.side);
                    sd->hp = 0;
                    sd->fainted = true;
                    Event sf;
                    sf.type = EventType::Faint;
                    sf.side = user.side;
                    sf.slot = user.slot;
                    Emit(sf);
                    OnAnyFaint(user.side);
                }
            }
            if (am.move.IsDamaging()) ExecuteSpreadDamage(user, moveIdxNow, am, mag, targets, spreadHit, smart, external);
            else ExecuteMultiStatus(user, moveIdxNow, am, mag, targets, spreadHit, external);
        }
    }
    (void)singleResolved;
    finish();
}


void Battle::HealerResidual(SlotRef user) {
    BattlePokemon* hp = MutableMonPtr(user);
    if (!hp || hp->fainted) return;
    for (const SlotRef& ally : AdjacentAllies(user.side, user.slot)) {
        BattlePokemon* ap = MutableMonPtr(ally);
        if (!ap || ap->fainted || ap->status == Status::None) continue;
        if (rng.RandomChance(3, 10)) {
            Event act;
            act.type = EventType::Activated;
            act.side = user.side;
            act.slot = user.slot;
            act.otherSide = ally.side;
            act.otherSlot = ally.slot;
            act.moveId = "healer";
            act.text = "healer";
            Emit(act);
            const Status old = ap->status;
            ap->status = Status::None;
            ap->statusCounter = 0;
            Event e;
            e.type = EventType::StatusCured;
            e.side = ally.side;
            e.slot = ally.slot;
            e.status = old;
            e.moveId = "healer";
            Emit(e);
        }
    }
}

void Battle::ApplyEndOfTurn() {
    const bool shuffleTies = format != cc::Format::Singles;
    // --- Clima (Showdown onFieldResidualOrder 1): se descuenta la duracion; si llega a 0 termina sin tick. ---
    if (weather != Weather::None) {
        bool weatherEnded = false;
        if (weatherTurns > 0) {
            weatherTurns--;
            if (weatherTurns <= 0) {
                weather = Weather::None;
                weatherTurns = 0;
                extremeWeatherSource = -1;
                Event e;
                e.type = EventType::Weather;
                e.text = "none";
                e.value = 0;
                Emit(e);
                weatherEnded = true;
            }
        }
        // Con Air Lock/Cloud Nine (EffectiveWeather() == None) la duracion baja pero no hay tick ni Update.
        const Weather ew = EffectiveWeather();
        if (!weatherEnded && ew != Weather::None) {
            std::vector<SlotRef> order = SpeedOrder(ActiveSlots(false), shuffleTies);
            for (const SlotRef& ws : order) {
                BattlePokemon* pp = MutableMonPtr(ws);
                if (!pp || pp->fainted) continue;
                WeatherAbilityTick(ws);
                pp = MutableMonPtr(ws);
                if (!pp || pp->fainted) continue;
                BattlePokemon& p = *pp;
                if (ew == Weather::Sand) {
                    const bool immune = HasCurrentType(data, p, "rock") || HasCurrentType(data, p, "ground") ||
                                        HasCurrentType(data, p, "steel") || EffAbility(p) == "sandveil" ||
                                        EffAbility(p) == "sandrush" || EffAbility(p) == "sandforce" ||
                                        EffAbility(p) == "overcoat" ||
                                        (ItemActive(p) && p.itemId == "safetygoggles");
                    if (!immune) {
                        int dmg = BaseMaxHp(p) / 16;
                        if (dmg < 1) dmg = 1;
                        IndirectDamage(ws, dmg, "sandstorm");
                    }
                } else if (ew == Weather::Hail) {
                    const bool immune = HasCurrentType(data, p, "ice") || EffAbility(p) == "icebody" ||
                                        EffAbility(p) == "snowcloak" || EffAbility(p) == "overcoat" ||
                                        (ItemActive(p) && p.itemId == "safetygoggles");
                    if (!immune) {
                        int dmg = BaseMaxHp(p) / 16;
                        if (dmg < 1) dmg = 1;
                        IndirectDamage(ws, dmg, "hail");
                    }
                }
            }
            if (winner < 0) RunUpdate();
        }
    }
    if (winner >= 0) return;
    // M1l-c: Wish (onResidualOrder 4) por ranura: en el residual del turno siguiente (turnCount mod 256 >
    // startingTurn) se consume el slotCondition y cura floor(maxPS original / 2) al activo de la ranura.
    if (winner < 0) {
        std::vector<SlotRef> ordW = SpeedOrder(ActiveSlots(false), shuffleTies);
        for (const SlotRef& wsref : ordW) {
            if (winner >= 0) break;
            WishSlot& wsr = wishSlot[wsref.side][wsref.slot];
            if (!wsr.active) continue;
            if ((turnCount % 256) <= wsr.startingTurn) continue;
            const WishSlot ws = wsr;
            wsr = WishSlot{};
            BattlePokemon* hp = MutableMonPtr(wsref);
            if (hp && !hp->fainted && hp->hp > 0 && hp->hp < hp->stats[StatHp] && ws.heal > 0) {
                HealMon(wsref, ws.heal, "wish");
            }
            Event sl;
            sl.type = EventType::SlotCondition;
            sl.side = wsref.side;
            sl.slot = wsref.slot;
            sl.moveId = "wish";
            sl.text = "wish";
            sl.value = 0;
            Emit(sl);
        }
    }
    if (winner >= 0) return;
    // M1k: side conditions G-Max (onResidualOrder 5, subOrder 1): cada activo del lado sin el tipo pierde
    // floor(baseMaxHp / 6).
    {
        static const char* condIds[4] = {"gmaxwildfire", "gmaxvinelash", "gmaxcannonade", "gmaxvolcalith"};
        static const char* condTypes[4] = {"fire", "grass", "water", "rock"};
        for (int s = 0; s < 2 && winner < 0; ++s) {
            for (int ci = 0; ci < 4 && winner < 0; ++ci) {
                int turns = 0;
                if (ci == 0) turns = sides[s].gmaxwildfire;
                else if (ci == 1) turns = sides[s].gmaxvinelash;
                else if (ci == 2) turns = sides[s].gmaxcannonade;
                else turns = sides[s].gmaxvolcalith;
                if (turns <= 0) continue;
                for (int sl = 0; sl < activePerHalf && winner < 0; ++sl) {
                    const int idx = active[s][sl];
                    if (idx < 0 || idx >= static_cast<int>(team[s].size())) continue;
                    BattlePokemon& p = team[s][idx];
                    if (p.fainted) continue;
                    if (HasCurrentType(data, p, condTypes[ci])) continue;
                    const int dmg = p.baseMaxHp / 6;
                    if (dmg > 0) IndirectDamage(SlotRef{s, sl}, dmg, condIds[ci]);
                }
            }
        }
    }
    if (winner >= 0) return;
    // Grassy Terrain (onResidualOrder 5, suborder 2): cura floor(maxPS/16), minimo 1, a los activos grounded.
    if (terrain == Terrain::Grassy) {
        std::vector<SlotRef> order = SpeedOrder(ActiveSlots(false), shuffleTies);
        for (const SlotRef& gs : order) {
            if (winner >= 0) break;
            const BattlePokemon* p = MonPtr(gs);
            if (!p || p->fainted || !IsGroundedMon(data, *p)) continue;
            int amount = BaseMaxHp(*p) / 16;
            if (amount < 1) amount = 1;
            HealMon(gs, amount, "grassyterrain");
        }
    }
    if (winner >= 0) return;
    // Habilidades de residual order 5, suborder 3: Shed Skin, Hydration y Healer (M1m), por velocidad.
    {
        std::vector<SlotRef> holders;
        for (const SlotRef& s : ActiveSlots(false)) {
            const BattlePokemon* p = MonPtr(s);
            if (!p || p->fainted) continue;
            if (EffAbility(*p) == "shedskin" || EffAbility(*p) == "hydration" || EffAbility(*p) == "healer") holders.push_back(s);
        }
        holders = SpeedOrder(holders, shuffleTies);
        for (const SlotRef& s : holders) {
            if (winner >= 0) break;
            BattlePokemon* pp = MutableMonPtr(s);
            if (!pp || pp->fainted) continue;
            BattlePokemon& p = *pp;
            if (EffAbility(p) == "shedskin") {
                if (p.status != Status::None && rng.Random(100) < 33) {
                    const Status old = p.status;
                    p.status = Status::None;
                    p.statusCounter = 0;
                    Event e;
                    e.type = EventType::StatusCured;
                    e.side = s.side;
                    e.slot = s.slot;
                    e.status = old;
                    Emit(e);
                }
            } else if (EffAbility(p) == "hydration" && EffectiveWeatherFor(EffectiveWeather(), p) == Weather::Rain) {
                if (p.status != Status::None) {
                    const Status old = p.status;
                    p.status = Status::None;
                    p.statusCounter = 0;
                    Event e;
                    e.type = EventType::StatusCured;
                    e.side = s.side;
                    e.slot = s.slot;
                    e.status = old;
                    Emit(e);
                }
            } else if (EffAbility(p) == "healer") {
                HealerResidual(s);
            }
        }
    }
    if (winner >= 0) return;
    // Restos / Black Sludge (residual order 5, suborder 4): por velocidad.
    {
        std::vector<SlotRef> order = SpeedOrder(ActiveSlots(false), shuffleTies);
        for (const SlotRef& s : order) {
            if (winner >= 0) break;
            BattlePokemon* pp = MutableMonPtr(s);
            if (!pp || pp->fainted) continue;
            BattlePokemon& p = *pp;
            if (!ItemActive(p)) continue;
            if (p.itemId == "leftovers") {
                if (p.hp >= p.stats[StatHp]) continue;
                int amount = BaseMaxHp(p) / 16;
                if (amount < 1) amount = 1;
                const int before = p.hp;
                p.hp += amount;
                if (p.hp > p.stats[StatHp]) p.hp = p.stats[StatHp];
                Event e;
                e.type = EventType::Heal;
                e.side = s.side;
                e.slot = s.slot;
                e.value = p.hp - before;
                e.text = "leftovers";
                Emit(e);
            } else if (p.itemId == "blacksludge") {
                if (HasCurrentType(data, p, "poison")) {
                    if (p.hp >= p.stats[StatHp]) continue;
                    int amount = BaseMaxHp(p) / 16;
                    if (amount < 1) amount = 1;
                    HealMon(s, amount, "blacksludge");
                } else {
                    int dmg = BaseMaxHp(p) / 8;
                    if (dmg < 1) dmg = 1;
                    IndirectDamage(s, dmg, "blacksludge");
                }
            }
        }
    }
    if (winner >= 0) return;
    // M1l-b: Leech Seed (onResidualOrder 8): el activo sembrado pierde floor(baseMaxHp/8) minimo 1 (Magic Guard lo
    // bloquea: sin dano ni curacion); un activo vivo del lado opuesto (preferentemente misma ranura) se cura la
    // misma cantidad real (Big Root del que cura x5324/4096). Mas rapido primero (empates barajados en multi).
    if (winner < 0) {
        std::vector<SlotRef> order = SpeedOrder(ActiveSlots(false), shuffleTies);
        for (const SlotRef& sref : order) {
            if (winner >= 0) break;
            BattlePokemon* sp = MutableMonPtr(sref);
            if (!sp || sp->fainted || !sp->leechSeed) continue;
            BattlePokemon& seeded = *sp;
            // Destinatario: la ranura del sembrador (Showdown sourceSlot). Si esa ranura no tiene un activo vivo,
            // Showdown no drena ("Nothing to leech into"); sin origen guardado (estado legacy) se usa la misma
            // ranura del lado contrario o el primer rival activo.
            SlotRef healerSlot{-1, -1};
            if (seeded.leechSeedSourceSide >= 0 && seeded.leechSeedSourceSlot >= 0) {
                if (seeded.leechSeedSourceSide <= 1 && seeded.leechSeedSourceSlot < activePerHalf) {
                    SlotRef src{seeded.leechSeedSourceSide, seeded.leechSeedSourceSlot};
                    const BattlePokemon* sp2 = MonPtr(src);
                    if (sp2 && !sp2->fainted && sp2->hp > 0) healerSlot = src;
                }
                if (!healerSlot.Valid()) continue;
            } else {
                SlotRef sameOther{1 - sref.side, sref.slot};
                const BattlePokemon* sameP = MonPtr(sameOther);
                if (sameP && !sameP->fainted && sameP->hp > 0) healerSlot = sameOther;
                else {
                    for (const SlotRef& cand : ActiveSlots(false)) {
                        if (cand.side != sref.side) { healerSlot = cand; break; }
                    }
                }
            }
            if (!healerSlot.Valid()) continue;
            BattlePokemon* hp = MutableMonPtr(healerSlot);
            if (!hp || hp->fainted || hp->hp <= 0) continue;
            if (EffAbility(seeded) == "magicguard") continue;
            if (ItemActive(seeded) && seeded.itemId == "focusband") rng.Random(10);
            const int baseMax = seeded.baseMaxHp > 0 ? seeded.baseMaxHp : seeded.stats[StatHp];
            int amount = baseMax / 8;
            if (amount < 1) amount = 1;
            const int before = seeded.hp;
            seeded.hp -= amount;
            if (seeded.hp < 0) seeded.hp = 0;
            const int dealt = before - seeded.hp;
            seeded.hurtThisTurn = true;
            Event d;
            d.type = EventType::Damage;
            d.side = sref.side;
            d.slot = sref.slot;
            d.otherSide = healerSlot.side;
            d.otherSlot = healerSlot.slot;
            d.moveId = "leechseed";
            d.value = dealt;
            d.text = "leechseed";
            Emit(d);
            BattlePokemon* healer = MutableMonPtr(healerSlot);
            if (dealt > 0 && healer && !healer->fainted && healer->hp > 0) {
                int heal = dealt;
                if (EffAbility(seeded) == "liquidooze") {
                    // Liquid Ooze (onSourceTryHeal de Leech Seed): dana al sembrador en vez de curarlo, con el heal
                    // base (sin Big Root) y aunque este a PS lleno.
                    IndirectDamage(healerSlot, heal, "liquidooze");
                } else {
                    if (ItemActive(*healer) && healer->itemId == "bigroot") heal = ModifyDamage(heal, 5324);
                    if (heal > 0 && healer->hp < healer->stats[StatHp]) {
                        const int hb = healer->hp;
                        healer->hp += heal;
                        if (healer->hp > healer->stats[StatHp]) healer->hp = healer->stats[StatHp];
                        Event h;
                        h.type = EventType::Heal;
                        h.side = healerSlot.side;
                        h.slot = healerSlot.slot;
                        h.otherSide = sref.side;
                        h.otherSlot = sref.slot;
                        h.moveId = "leechseed";
                        h.value = healer->hp - hb;
                        h.text = "leechseed";
                        Emit(h);
                    }
                }
            }
            if (seeded.hp == 0) {
                NoteFaint(sref.side);
                seeded.fainted = true;
                Event f;
                f.type = EventType::Faint;
                f.side = sref.side;
                f.slot = sref.slot;
                Emit(f);
                OnAnyFaint(sref.side);
                CheckWinner();
            }
        }
    }
    if (winner >= 0) return;
    // Residuos como Showdown: por onResidualOrder (psn/tox 9 antes que brn 10) y, a igualdad, velocidad;
    // en dobles/triples los empates de velocidad se barajan (Fisher-Yates).
    struct Tick {
        SlotRef slot;
        int order;
        int speed;
        int seq;
    };
    std::vector<Tick> ticks;
    int seq = 0;
    for (const SlotRef& s : ActiveSlots(false)) {
        const BattlePokemon* p = MonPtr(s);
        if (!p || p->fainted) continue;
        int order = 0;
        if (p->status == Status::Poison || p->status == Status::BadlyPoisoned) order = 9;
        else if (p->status == Status::Burn) order = 10;
        if (order == 0) continue;
        ticks.push_back({s, order, EffectiveSpeed(data, *p, EffectiveWeather()), seq++});
    }
    std::stable_sort(ticks.begin(), ticks.end(), [](const Tick& a, const Tick& b) {
        if (a.order != b.order) return a.order < b.order;
        if (a.speed != b.speed) return a.speed > b.speed;
        return a.seq < b.seq;
    });
    if (shuffleTies) {
        int i = 0;
        const int n = static_cast<int>(ticks.size());
        while (i < n) {
            int j = i + 1;
            while (j < n && ticks[static_cast<size_t>(j)].order == ticks[static_cast<size_t>(i)].order &&
                   ticks[static_cast<size_t>(j)].speed == ticks[static_cast<size_t>(i)].speed) ++j;
            int pos = i;
            while (pos < j - 1) {
                const int nextIndex = rng.Random(pos, j);
                if (pos != nextIndex) std::swap(ticks[static_cast<size_t>(pos)], ticks[static_cast<size_t>(nextIndex)]);
                ++pos;
            }
            i = j;
        }
    }
    for (const Tick& tk : ticks) {
        if (winner >= 0) break;
        BattlePokemon* pp = MutableMonPtr(tk.slot);
        if (!pp || pp->fainted) continue;
        BattlePokemon& p = *pp;
        // Poison Heal (onDamagePriority 1): psn/tox curan floor(baseMaxPS/8) en vez de danar (el contador de toxico
        // sigue subiendo hasta 15; sin tirada de Banda Focus porque el evento Damage se cancela).
        if (EffAbility(p) == "poisonheal" && (p.status == Status::Poison || p.status == Status::BadlyPoisoned)) {
            if (p.status == Status::BadlyPoisoned && p.statusCounter < 15) p.statusCounter++;
            int healAmt = BaseMaxHp(p) / 8;
            if (healAmt < 1) healAmt = 1;
            HealMon(tk.slot, healAmt, "poisonheal");
            continue;
        }
        int dmg = 0;
        switch (p.status) {
            case Status::Burn:
                dmg = BaseMaxHp(p) / 16;
                if (EffAbility(p) == "heatproof") dmg /= 2;
                break;
            case Status::Poison:
                dmg = BaseMaxHp(p) / 8;
                break;
            case Status::BadlyPoisoned: {
                int unit = BaseMaxHp(p) / 16;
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
        if (EffAbility(p) == "magicguard") continue; // sin dano residual (el contador de toxico ya se actualizo)
        if (ItemActive(p) && p.itemId == "focusband") rng.Random(10); // Banda Focus: dano de estado, tira Random(10) pero no salva
        p.hp -= dmg;
        if (p.hp < 0) p.hp = 0;
        p.hurtThisTurn = true;
        Event e;
        e.type = EventType::StatusDamage;
        e.side = tk.slot.side;
        e.slot = tk.slot.slot;
        e.status = p.status;
        e.value = dmg;
        Emit(e);
        if (p.hp == 0) {
            NoteFaint(tk.slot.side);
            p.fainted = true;
            Event f;
            f.type = EventType::Faint;
            f.side = tk.slot.side;
            f.slot = tk.slot.slot;
            Emit(f);
            OnAnyFaint(tk.slot.side);
            CheckWinner();
        }
    }
    if (winner >= 0) return;
    // M1l-b: Curse Fantasma (onResidualOrder 12): floor(baseMaxHp/4) minimo 1; Magic Guard lo bloquea.
    if (winner < 0) {
        std::vector<SlotRef> order = SpeedOrder(ActiveSlots(false), shuffleTies);
        for (const SlotRef& sref : order) {
            if (winner >= 0) break;
            BattlePokemon* pp = MutableMonPtr(sref);
            if (!pp || pp->fainted || !pp->cursed) continue;
            const int baseMax = pp->baseMaxHp > 0 ? pp->baseMaxHp : pp->stats[StatHp];
            int dmg = baseMax / 4;
            if (dmg < 1) dmg = 1;
            ResidualConditionDamage(sref, dmg, "curse", "curse", -1);
        }
    }
    if (winner >= 0) return;
    // M1l-b: trampas parciales (onResidualOrder 13): duration--; al llegar a 0 onEnd sin dano; si no, la fuente
    // concreta debe seguir activa, viva y con activeTurns>0 (si no se borra en silencio) y hace floor(baseMaxHp/divisor).
    if (winner < 0) {
        std::vector<SlotRef> order = SpeedOrder(ActiveSlots(false), shuffleTies);
        for (const SlotRef& sref : order) {
            if (winner >= 0) break;
            BattlePokemon* pp = MutableMonPtr(sref);
            if (!pp || pp->fainted || pp->partialTrapTurns <= 0) continue;
            BattlePokemon& p = *pp;
            p.partialTrapTurns--;
            if (p.partialTrapTurns == 0) {
                const std::string trapMove = p.partialTrapMove;
                const int srcSide = p.partialTrapSourceSide;
                const int srcTeam = p.partialTrapSourceTeam;
                const int srcSlot = (srcSide >= 0 && srcSide <= 1 && srcTeam >= 0) ? SlotOfTeamIndex(srcSide, srcTeam) : -1;
                Event v;
                v.type = EventType::Volatile;
                v.side = sref.side;
                v.slot = sref.slot;
                v.otherSide = srcSide;
                v.otherSlot = srcSlot;
                v.moveId = trapMove;
                v.text = "partiallytrapped";
                v.value = 0;
                Emit(v);
                p.partialTrapMove.clear();
                p.partialTrapDivisor = 8;
                p.partialTrapSourceSide = -1;
                p.partialTrapSourceTeam = -1;
                continue;
            }
            const int srcSide = p.partialTrapSourceSide;
            const int srcTeam = p.partialTrapSourceTeam;
            bool srcOk = srcSide >= 0 && srcSide <= 1 && srcTeam >= 0 && srcTeam < static_cast<int>(team[srcSide].size());
            int srcSlot = -1;
            if (srcOk) {
                srcSlot = SlotOfTeamIndex(srcSide, srcTeam);
                const BattlePokemon& src = team[srcSide][srcTeam];
                srcOk = srcSlot >= 0 && !src.fainted && src.hp > 0 && src.activeTurns > 0;
            }
            if (!srcOk) {
                const std::string trapMove = p.partialTrapMove;
                Event v;
                v.type = EventType::Volatile;
                v.side = sref.side;
                v.slot = sref.slot;
                v.otherSide = srcSide;
                v.otherSlot = srcSlot;
                v.moveId = trapMove;
                v.text = "partiallytrapped";
                v.value = 0;
                Emit(v);
                p.partialTrapTurns = 0;
                p.partialTrapMove.clear();
                p.partialTrapDivisor = 8;
                p.partialTrapSourceSide = -1;
                p.partialTrapSourceTeam = -1;
                continue;
            }
            const int baseMax = p.baseMaxHp > 0 ? p.baseMaxHp : p.stats[StatHp];
            int dmg = baseMax / (p.partialTrapDivisor > 0 ? p.partialTrapDivisor : 8);
            if (dmg < 1) dmg = 1;
            const std::string trapMove = p.partialTrapMove;
            ResidualConditionDamage(sref, dmg, "partiallytrapped", trapMove, srcSide, srcSlot);
        }
    }
    if (winner >= 0) return;
    // M1l-f: Octolock (onResidualOrder 14): fuente activa/viva con activeTurns != 0; si no se elimina en silencio;
    // si sigue, -1 Def y -1 SpD al afectado (moveId "octolock", source = ranura de la fuente).
    if (winner < 0) {
        std::vector<SlotRef> octo;
        for (const SlotRef& os : ActiveSlots(false)) {
            const BattlePokemon* p = MonPtr(os);
            if (p && !p->fainted && p->octolockMove == "octolock") octo.push_back(os);
        }
        octo = SpeedOrder(octo, shuffleTies);
        for (const SlotRef& os : octo) {
            if (winner >= 0) break;
            BattlePokemon* tp = MutableMonPtr(os);
            if (!tp || tp->fainted) continue;
            BattlePokemon& t = *tp;
            if (t.octolockMove != "octolock") continue;
            const int srcSide = t.octolockSourceSide;
            const int srcTeam = t.octolockSourceTeam;
            int srcSlot = -1;
            bool srcActive = srcSide >= 0 && srcSide <= 1 && srcTeam >= 0 &&
                             srcTeam < static_cast<int>(team[srcSide].size());
            if (srcActive) {
                srcSlot = SlotOfTeamIndex(srcSide, srcTeam);
                const BattlePokemon& src = team[srcSide][srcTeam];
                srcActive = srcSlot >= 0 && !src.fainted && src.hp > 0 && src.activeTurns != 0;
            }
            if (!srcActive) {
                t.octolockMove.clear();
                t.octolockSourceSide = -1;
                t.octolockSourceTeam = -1;
                Event v;
                v.type = EventType::Volatile;
                v.side = os.side;
                v.slot = os.slot;
                v.otherSide = srcSide;
                v.otherSlot = srcSlot;
                v.moveId = "octolock";
                v.text = "octolock";
                v.value = 0;
                Emit(v);
                continue;
            }
            std::map<std::string, int> drop;
            drop["def"] = -1;
            drop["spd"] = -1;
            ApplyBoosts(os, drop, "octolock", SlotRef{srcSide, srcSlot});
        }
    }
    if (winner >= 0) return;
    // M1l-b: Taunt (15), Encore (16) y Disable (17): duraciones por velocidad (cada condicion pertenece a su Pokemon).
    if (winner < 0) {
        std::vector<SlotRef> order = SpeedOrder(ActiveSlots(false), shuffleTies);
        for (const SlotRef& sref : order) {
            BattlePokemon* pp = MutableMonPtr(sref);
            if (!pp || pp->fainted || pp->tauntTurns <= 0) continue;
            pp->tauntTurns--;
            if (pp->tauntTurns == 0) {
                Event v;
                v.type = EventType::Volatile;
                v.side = sref.side;
                v.slot = sref.slot;
                v.moveId = "taunt";
                v.text = "taunt";
                v.value = 0;
                Emit(v);
            }
        }
        for (const SlotRef& sref : order) {
            BattlePokemon* pp = MutableMonPtr(sref);
            if (!pp || pp->fainted || pp->encoreTurns <= 0) continue;
            pp->encoreTurns--;
            bool end = (pp->encoreTurns == 0);
            if (!end) {
                const int mslot = FindMoveSlot(*pp, pp->encoreMoveId);
                if (mslot < 0 || pp->pp[mslot] <= 0) end = true;
            }
            if (end) {
                pp->encoreTurns = 0;
                pp->encoreMoveId.clear();
                Event v;
                v.type = EventType::Volatile;
                v.side = sref.side;
                v.slot = sref.slot;
                v.moveId = "encore";
                v.text = "encore";
                v.value = 0;
                Emit(v);
            }
        }
        for (const SlotRef& sref : order) {
            BattlePokemon* pp = MutableMonPtr(sref);
            if (!pp || pp->fainted || pp->disableTurns <= 0) continue;
            pp->disableTurns--;
            if (pp->disableTurns == 0) {
                pp->disableMoveId.clear();
                Event v;
                v.type = EventType::Volatile;
                v.side = sref.side;
                v.slot = sref.slot;
                v.moveId = "disable";
                v.text = "disable";
                v.value = 0;
                Emit(v);
            }
        }
    }
    if (winner >= 0) return;
    // M1l-b: Yawn (onResidualOrder 23): duration--; al llegar a 0 onEnd: -end silencioso y ApplyStatus(slp) en silencio.
    if (winner < 0) {
        std::vector<SlotRef> order = SpeedOrder(ActiveSlots(false), shuffleTies);
        for (const SlotRef& sref : order) {
            if (winner >= 0) break;
            BattlePokemon* pp = MutableMonPtr(sref);
            if (!pp || pp->fainted || pp->yawnTurns <= 0) continue;
            pp->yawnTurns--;
            if (pp->yawnTurns == 0) {
                Event v;
                v.type = EventType::Volatile;
                v.side = sref.side;
                v.slot = sref.slot;
                v.moveId = "yawn";
                v.text = "yawn";
                v.value = 0;
                Emit(v);
                ApplyStatus(sref, Status::Sleep, true);
            }
        }
    }
    if (winner >= 0) return;
    // M1l-b: Perish Song (onResidualOrder 24): duration--; >0 emite perishN; 0 emite perish0 y debilita tras el lote.
    if (winner < 0) {
        std::vector<SlotRef> order = SpeedOrder(ActiveSlots(false), shuffleTies);
        std::vector<SlotRef> perishFainted;
        for (const SlotRef& sref : order) {
            BattlePokemon* pp = MutableMonPtr(sref);
            if (!pp || pp->fainted || pp->perishTurns <= 0) continue;
            BattlePokemon& p = *pp;
            p.perishTurns--;
            Event v;
            v.type = EventType::Volatile;
            v.side = sref.side;
            v.slot = sref.slot;
            v.moveId = "perishsong";
            if (p.perishTurns == 0) {
                p.hp = 0;
                v.text = "perish0";
                v.value = 0;
                Emit(v);
                perishFainted.push_back(sref);
            } else {
                v.text = "perish" + std::to_string(p.perishTurns);
                v.value = p.perishTurns;
                Emit(v);
            }
        }
        for (const SlotRef& sref : perishFainted) {
            NoteFaint(sref.side);
            BattlePokemon* pp = MutableMonPtr(sref);
            if (pp) pp->fainted = true;
            Event f;
            f.type = EventType::Faint;
            f.side = sref.side;
            f.slot = sref.slot;
            Emit(f);
            OnAnyFaint(sref.side);
        }
        if (!perishFainted.empty()) CheckWinner();
    }
    if (winner >= 0) return;
    // Pantallas (onSideResidualOrder 26): Reflect (1), Light Screen (2), Aurora Veil (10).
    auto tickScreen = [&](int side, int& turns, const char* id) {
        if (turns <= 0) return;
        turns--;
        if (turns <= 0) {
            turns = 0;
            Event e;
            e.type = EventType::SideCondition;
            e.side = side;
            e.text = id;
            e.value = 0;
            Emit(e);
        }
    };
    for (int s = 0; s < 2; ++s) tickScreen(s, sides[s].reflectTurns, "reflect");
    for (int s = 0; s < 2; ++s) tickScreen(s, sides[s].lightScreenTurns, "lightscreen");
    for (int s = 0; s < 2; ++s) tickScreen(s, sides[s].auroraVeilTurns, "auroraveil");
    // M1k: Tailwind (onSideResidualOrder 20).
    for (int s = 0; s < 2; ++s) {
        if (sides[s].tailwindTurns <= 0) continue;
        sides[s].tailwindTurns--;
        if (sides[s].tailwindTurns <= 0) {
            sides[s].tailwindTurns = 0;
            Event e;
            e.type = EventType::SideCondition;
            e.side = s;
            e.text = "tailwind";
            e.value = 0;
            Emit(e);
        }
        SyncTailwindFlags(s);
    }
    // M1k: side conditions G-Max (onSideResidualOrder 26, subOrder 11): descuentan duracion.
    for (int s = 0; s < 2; ++s) {
        struct GMaxTick { int* turns; const char* id; };
        GMaxTick gt[4] = {{&sides[s].gmaxwildfire, "gmaxwildfire"},
                          {&sides[s].gmaxvinelash, "gmaxvinelash"},
                          {&sides[s].gmaxcannonade, "gmaxcannonade"},
                          {&sides[s].gmaxvolcalith, "gmaxvolcalith"}};
        for (const GMaxTick& g : gt) {
            if (*g.turns <= 0) continue;
            (*g.turns)--;
            if (*g.turns == 0) {
                Event e;
                e.type = EventType::SideCondition;
                e.side = s;
                e.text = g.id;
                e.value = 0;
                Emit(e);
            }
        }
    }
    // Terreno (onFieldResidualOrder 27, suborden 7).
    if (terrain != Terrain::None) {
        terrainTurns--;
        if (terrainTurns <= 0) {
            terrain = Terrain::None;
            terrainTurns = 0;
            Event e;
            e.type = EventType::Terrain;
            e.text = "none";
            e.value = 0;
            Emit(e);
        }
    }
    // Habilidades de residual orden 28, suborden 2: Speed Boost, Slow Start (descuenta contador de 5), Moody
    // (dos muestras) y Bad Dreams (1/8 a cada rival dormido), todos en orden de velocidad (mismo order/subOrder).
    if (winner < 0) {
        std::vector<SlotRef> order = SpeedOrder(ActiveSlots(false), shuffleTies);
        for (const SlotRef& s : order) {
            if (winner >= 0) break;
            BattlePokemon* pp = MutableMonPtr(s);
            if (!pp || pp->fainted || pp->hp <= 0) continue;
            BattlePokemon& p = *pp;
            const std::string ab = EffAbility(p);
            if (ab == "speedboost") {
                if (!p.newlySwitched) {
                    std::map<std::string, int> b;
                    b["spe"] = 1;
                    ApplyBoosts(s, b, "", s);
                }
            } else if (ab == "slowstart") {
                if (!p.newlySwitched && p.slowStartTurns > 0) {
                    p.slowStartTurns--;
                    if (p.slowStartTurns < 0) p.slowStartTurns = 0;
                }
            } else if (ab == "moody") {
                static const int statOrder[5] = {StatAtk, StatDef, StatSpa, StatSpd, StatSpe};
                std::vector<int> plus;
                for (int si : statOrder) {
                    if (p.boosts[si] < 6) plus.push_back(si);
                }
                int plusStat = -1;
                if (!plus.empty()) plusStat = plus[static_cast<size_t>(rng.Random(static_cast<int>(plus.size())))];
                std::vector<int> minus;
                for (int si : statOrder) {
                    if (p.boosts[si] > -6 && si != plusStat) minus.push_back(si);
                }
                int minusStat = -1;
                if (!minus.empty()) minusStat = minus[static_cast<size_t>(rng.Random(static_cast<int>(minus.size())))];
                std::map<std::string, int> b;
                if (plusStat >= 0) b[StatName(plusStat)] = 2;
                if (minusStat >= 0) b[StatName(minusStat)] = -1;
                if (!b.empty()) ApplyBoosts(s, b, "", s);
            } else if (ab == "baddreams") {
                for (const SlotRef& ts : ActiveSlots(false)) {
                    if (ts.side == s.side) continue;
                    BattlePokemon* target = MutableMonPtr(ts);
                    if (!target || target->fainted || target->hp <= 0 || target->status != Status::Sleep) continue;
                    int dmg = BaseMaxHp(*target) / 8;
                    if (dmg < 1) dmg = 1;
                    IndirectDamage(ts, dmg, "baddreams");
                    if (winner >= 0) break;
                }
            }
        }
    }
    // Residual order 28, suborden 3: Flame Orb / Toxic Orb / Sticky Barb, por velocidad.
    if (winner < 0) {
        std::vector<SlotRef> order = SpeedOrder(ActiveSlots(false), shuffleTies);
        for (const SlotRef& s : order) {
            if (winner >= 0) break;
            BattlePokemon* pp = MutableMonPtr(s);
            if (!pp || pp->fainted) continue;
            BattlePokemon& p = *pp;
            if (!ItemActive(p)) continue;
            if (p.itemId == "flameorb") {
                ApplyStatus(s, Status::Burn, true, s, "flameorb", "item");
            } else if (p.itemId == "toxicorb") {
                ApplyStatus(s, Status::BadlyPoisoned, true, s, "toxicorb", "item");
            } else if (p.itemId == "stickybarb") {
                int dmg = BaseMaxHp(p) / 8;
                if (dmg < 1) dmg = 1;
                IndirectDamage(s, dmg, "stickybarb");
            }
        }
    }
    // Residual order 29: White Herb, Mirror Herb y Opportunist (onResidualOrder 29), por velocidad.
    if (winner < 0) {
        std::vector<SlotRef> order = SpeedOrder(ActiveSlots(false), shuffleTies);
        for (const SlotRef& s : order) {
            if (winner >= 0) break;
            BattlePokemon* pp = MutableMonPtr(s);
            if (!pp || pp->fainted) continue;
            if (ItemActive(*pp) && pp->itemId == "whiteherb") ApplyWhiteHerb(s);
            else if (ItemActive(*pp) && pp->itemId == "mirrorherb") ApplyMirrorHerb(s);
            ApplyOpportunist(s);
        }
    }
    // Micle Berry (onResidual SIN order: ultimo del residual), por velocidad.
    if (winner < 0) {
        std::vector<SlotRef> order = SpeedOrder(ActiveSlots(false), shuffleTies);
        for (const SlotRef& s : order) {
            BattlePokemon* p = MutableMonPtr(s);
            if (!p || p->fainted) continue;
            if (p->micleBerry) {
                p->micleBerryTurns--;
                if (p->micleBerryTurns <= 0) {
                    p->micleBerry = false;
                    p->micleBerryTurns = 0;
                }
            }
        }
        for (const SlotRef& s : order) {
            BattlePokemon* p = MutableMonPtr(s);
            if (!p || p->fainted || p->hp <= 0 || !ItemActive(*p) || p->itemId != "micleberry") continue;
            if (p->hp <= p->stats[StatHp] / 4 && !OpponentUnnerve(s.side)) {
                p->itemId.clear();
                if (EffAbility(*p) == "unburden") p->unburdenActive = true;
                p->micleBerry = true;
                p->micleBerryTurns = 2;
            }
        }
    }
    // M1l-f: pseudoWeather Fairy Lock (sin onResidualOrder: va al final del residual; duracion 2, sin onEnd).
    if (fairyLockTurns > 0) {
        fairyLockTurns--;
        if (fairyLockTurns == 0) {
            Event v;
            v.type = EventType::Volatile;
            v.side = -1;
            v.text = "fairylock";
            v.value = 0;
            Emit(v);
        }
    }
    // M1l-a: escudos Protect/Endure duran 1 turno y stall dura 2; M1m: duracion de Ally Switch.
    for (const SlotRef& s : ActiveSlots(true)) {
        BattlePokemon* pp = MutableMonPtr(s);
        if (!pp) continue;
        BattlePokemon& p = *pp;
        if (!p.protectKind.empty()) {
            if (!p.fainted) {
                Event v;
                v.type = EventType::Volatile;
                v.side = s.side;
                v.slot = s.slot;
                v.text = p.protectKind;
                v.value = 0;
                Emit(v);
            }
            p.protectKind.clear();
        }
        if (p.stallTurns > 0) {
            p.stallTurns--;
            if (p.stallTurns == 0) {
                p.stallCounter = 0;
                if (!p.fainted) {
                    Event v;
                    v.type = EventType::Volatile;
                    v.side = s.side;
                    v.slot = s.slot;
                    v.text = "stall";
                    v.value = 0;
                    Emit(v);
                }
            }
        }
        if (p.allySwitchTurns > 0) {
            p.allySwitchTurns--;
            if (p.allySwitchTurns <= 0) {
                p.allySwitchTurns = 0;
                p.allySwitchCounter = 0;
            }
        }
    }
    // M1k: contador de Dynamax (onResidualPriority -100).
    if (winner < 0) {
        for (const SlotRef& s : ActiveSlots(false)) {
            BattlePokemon* p = MutableMonPtr(s);
            if (p && !p->fainted && p->dynamaxed) p->dynamaxTurns++;
        }
    }
    if (winner < 0) RunUpdate();
}

void Battle::CheckAutoCenter() {
    if (format != cc::Format::Triples) return;
    int aliveCount[2] = {0, 0};
    int aliveSlot[2] = {-1, -1};
    for (int s = 0; s < 2; ++s) {
        for (int sl = 0; sl < activePerHalf; ++sl) {
            const int idx = active[s][sl];
            if (idx < 0 || idx >= static_cast<int>(team[s].size())) continue;
            if (!team[s][idx].fainted) {
                aliveCount[s]++;
                aliveSlot[s] = sl;
            }
        }
    }
    if (aliveCount[0] != 1 || aliveCount[1] != 1) return;
    const int a = aliveSlot[0];
    const int b = aliveSlot[1];
    const bool adjacent = std::abs(a + b + 1 - activePerHalf) <= 1;
    if (adjacent) return;
    SwapPositions(0, a, 1, "center");
    SwapPositions(1, b, 1, "center");
}

void Battle::FinishTurn() {
    if (winner < 0) ApplyEndOfTurn();
    // M1k: expiracion de Dynamax tras el residual y antes de la limpieza/TurnEnd.
    if (winner < 0) {
        std::vector<SlotRef> exp;
        for (const SlotRef& s : ActiveSlots(false)) {
            const BattlePokemon* p = MonPtr(s);
            if (p && !p->fainted && p->dynamaxed && p->dynamaxTurns >= 3) exp.push_back(s);
        }
        exp = SpeedOrder(exp, format != cc::Format::Singles);
        for (const SlotRef& s : exp) {
            if (winner >= 0) break;
            EndDynamax(s);
        }
    }
    // Limpieza de fin de turno (como endTurn de Showdown).
    for (int s = 0; s < 2; ++s) {
        for (int sl = 0; sl < kMaxActive; ++sl) {
            const int idx = active[s][sl];
            if (idx >= 0 && idx < static_cast<int>(team[s].size()) && sl < activePerHalf) {
                BattlePokemon& p = team[s][idx];
                p.flinch = false;
                p.gemActive = false;
                p.newlySwitched = false;
                p.hurtThisTurn = false;
                p.hitByFoeThisTurn = false;
                p.attackedByMask[0] = 0;
                p.attackedByMask[1] = 0;
                p.lastTurnMoveFailed = (turnMoveResult[s][sl] == 2);
                p.statsLoweredThisTurn = false; // M1l-f: Lash Out (endTurn)
                p.lastTurnMoveSucceeded = (turnMoveResult[s][sl] == 1);
                turnMoveResult[s][sl] = 0;
                pendingMove[s][sl] = false;
                pendingMoveIdx[s][sl] = -1;
                // Duracion 1: counter/mirrorcoat y lastDamagedBy.thisTurn caducan al final del turno.
                p.counterArmed = false;
                p.counterDamage = 0;
                p.counterHasTarget = false;
                p.mirrorCoatArmed = false;
                p.mirrorCoatDamage = 0;
                p.mirrorCoatHasTarget = false;
                p.lastDamagedByDamage = 0;
                p.lastDamagedByThisTurn = false;
                p.lastFoeAttackerSide = -1;
                p.lastFoeAttackerSlot = -1;
                p.followMe = false;
                p.ragePowder = false;
                p.helpingHandStacks = 0;
                // M1l-e: focuspunch (duracion 1), prepare de Chilly Reception, phazing pendiente y Mat Block del lado.
                p.focusPunch = false;
                p.focusPunchLost = false;
                p.chillyPrepare = false;
                p.forceSwitchFlag = false;
                replacementDone[s][sl] = false;
                if (!p.fainted) p.activeTurns++;
            } else {
                turnMoveResult[s][sl] = 0;
                pendingMove[s][sl] = false;
                pendingMoveIdx[s][sl] = -1;
                replacementDone[s][sl] = false;
            }
        }
        sides[s].matBlock = false;
    }
    // M1l-f: faintedLastTurn = faintedThisTurn (Retaliate); espejo en cada miembro del equipo.
    for (int s = 0; s < 2; ++s) {
        faintedLastTurn[s] = faintedThisTurn[s];
        faintedThisTurn[s] = false;
        for (BattlePokemon& p : team[s]) p.sideFaintedLastTurn = faintedLastTurn[s];
    }
    CheckAutoCenter();
    turnCount++;
    Event end;
    end.type = EventType::TurnEnd;
    Emit(end);
}

void Battle::StepMulti() {
    if (pivotPending) {
        const int ps = pivotSide;
        const int psl = pivotSlot;
        if (ps < 0 || ps > 1 || psl < 0 || psl >= activePerHalf) return;
        const Choice& pc = chosen[ps][psl];
        if (pc.kind != ChoiceKind::Switch || !IsValidSwitchChoiceSlot(ps, psl, pc.index, true)) return;
        const int to = pc.index;
        const std::string kind = pivotKind;
        const std::string moveId = pivotMoveId;
        for (int s = 0; s < 2; ++s) {
            for (int sl = 0; sl < kMaxActive; ++sl) {
                chosen[s][sl] = Choice{};
                pendingGimmick[s][sl] = GimmickChoice{};
            }
        }
        pivotPending = false;
        pivotSide = -1;
        pivotSlot = 0;
        pivotKind.clear();
        pivotMoveId.clear();
        queue = pivotQueue;
        pivotQueue.clear();
        if (kind == "revival") {
            // M1l-e: Revival Blessing (accion order 6): revive al debilitado elegido con floor(maxPS/2) sin cambio de
            // activo; el turno continua con las acciones pendientes.
            BattlePokemon& rev = team[ps][to];
            rev.fainted = false;
            rev.status = Status::None;
            rev.statusCounter = 0;
            rev.hp = rev.stats[StatHp] / 2;
            if (rev.hp < 1) rev.hp = 1;
            Event h;
            h.type = EventType::Heal;
            h.side = ps;
            h.moveId = "revivalblessing";
            h.text = rev.speciesId;
            h.value = rev.hp;
            Emit(h);
        } else {
            const int oldTeam = active[ps][psl];
            const std::string copyKind = (kind == "copyvolatile" || kind == "shedtail") ? kind : "";
            SwitchInSlot(ps, psl, to, true, true, false, moveId, copyKind);
            queue.erase(std::remove_if(queue.begin(), queue.end(), [&](const QueuedAction& a) {
                return a.side == ps && a.teamIndex == oldTeam;
            }), queue.end());
            if (winner < 0) {
                ApplySwitchInItems();
                RunUpdate();
            }
        }
        RunQueuedActionsMulti();
        if (!pivotPending) FinishTurn();
        return;
    }
    if (NeedsReplacement(0) || NeedsReplacement(1)) {
        StepReplacementMulti();
        return;
    }
    StepMultiNormal();
}

void Battle::RunQueuedActionsMulti() {
    while (!queue.empty() && winner < 0) {
        QueuedAction a = queue.front();
        queue.erase(queue.begin());
        if (a.side < 0 || a.side > 1) continue;
        const int slotNow = SlotOfTeamIndex(a.side, a.teamIndex);
        if (slotNow < 0) continue;
        if (a.kind == ChoiceKind::Shift) {
            if (format != cc::Format::Triples) continue;
            if (slotNow == 1) continue;
            BattlePokemon* p = MutableMonPtr(SlotRef{a.side, slotNow});
            if (!p || p->fainted) continue;
            SwapPositions(a.side, slotNow, 1, "shift");
        } else {
            if (a.kind != ChoiceKind::Move || !pendingMove[a.side][slotNow] ||
                pendingMoveIdx[a.side][slotNow] != a.moveIndex ||
                team[a.side][active[a.side][slotNow]].fainted) {
                pendingMove[a.side][slotNow] = false;
                pendingMoveIdx[a.side][slotNow] = -1;
                continue;
            }
            queueWillAct = !queue.empty(); // M1l-e: queue.willAct() para Mat Block (acciones restantes)
            actionSelfSwitch = false;
            ResolveQueuedMove(a);
            // Instruct inserta una accion extra del mismo Pokemon al frente de la cola sin consumir su accion
            // elegida: mantener pendingMove/pendingMoveIdx mientras quede otra accion suya por resolver.
            bool stillQueued = false;
            for (const QueuedAction& q2 : queue) {
                if (q2.kind == ChoiceKind::Move && q2.side == a.side && q2.teamIndex == a.teamIndex) {
                    stillQueued = true;
                    break;
                }
            }
            if (!stillQueued) {
                pendingMove[a.side][slotNow] = false;
                pendingMoveIdx[a.side][slotNow] = -1;
            }
            if (winner < 0) CheckWinner();
            if (winner < 0) ResolveForceSwitches(); // M1l-e: phazing multi-ranura al final de la accion
        }
        if (winner < 0) RunUpdate();
        if (winner < 0 && actionSelfSwitch && actionSelfSwitchSide >= 0 && actionSelfSwitchSlot >= 0 &&
            actionSelfSwitchSlot < activePerHalf) {
            BattlePokemon* ap = MutableMonPtr(SlotRef{actionSelfSwitchSide, actionSelfSwitchSlot});
            if (ap && !ap->fainted &&
                (actionSelfSwitchKind == "revival" || AnyAliveBench(actionSelfSwitchSide))) {
                pivotPending = true;
                pivotSide = actionSelfSwitchSide;
                pivotSlot = actionSelfSwitchSlot;
                pivotKind = actionSelfSwitchKind;
                pivotMoveId = actionSelfSwitchMoveId;
                pivotQueue = queue;
                queue.clear();
                actionSelfSwitch = false;
                actionSelfSwitchKind.clear();
                actionSelfSwitchMoveId.clear();
                return;
            }
        }
        actionSelfSwitch = false;
        actionSelfSwitchKind.clear();
        actionSelfSwitchMoveId.clear();
        if (winner < 0 && !queue.empty() && queue.front().kind == ChoiceKind::Move) {
            RecomputeAndSortQueue();
        }
    }
}

void Battle::StepMultiNormal() {
    std::array<std::array<Choice, kMaxActive>, 2> c = chosen;
    for (int s = 0; s < 2; ++s) {
        for (int sl = 0; sl < kMaxActive; ++sl) {
            chosen[s][sl] = Choice{};
            pendingGimmick[s][sl] = GimmickChoice{};
            replacementDone[s][sl] = false;
        }
        for (int sl = 0; sl < activePerHalf; ++sl) {
            pendingMove[s][sl] = false;
            pendingMoveIdx[s][sl] = -1;
            turnMoveResult[s][sl] = 0;
        }
    }
    actionSelfSwitch = false;
    actionSelfSwitchSide = -1;
    actionSelfSwitchSlot = 0;
    actionSelfSwitchKind.clear();
    actionSelfSwitchMoveId.clear();
    queueWillAct = false;
    queue.clear();
    // beforeTurnCallback de Counter/Mirror Coat (beforeTurnMove, orden 5): arma el volatil al inicio del turno
    // por ranura, antes de cambios y movimientos, aunque el usuario luego duerma/paralice/no llegue a atacar.
    for (int s = 0; s < 2; ++s) {
        for (int sl = 0; sl < activePerHalf; ++sl) {
            const Choice& ch = c[s][sl];
            if (ch.kind != ChoiceKind::Move || !IsValidMoveChoice(s, sl, ch.index, ch.targetSide, ch.targetSlot)) continue;
            BattlePokemon* pp = MutableMonPtr(SlotRef{s, sl});
            if (!pp || pp->fainted) continue;
            BattlePokemon& p = *pp;
            if (ch.zmove) continue;
            if (ch.dynamax || p.dynamaxed) {
                if (GetMaxMove(s, ch.index, sl).valid) continue;
            }
            const std::string& mid = p.moveIds[ch.index];
            if (mid == "counter") {
                p.counterArmed = true;
                p.counterDamage = 0;
                p.counterHasTarget = false;
            } else if (mid == "mirrorcoat") {
                p.mirrorCoatArmed = true;
                p.mirrorCoatDamage = 0;
                p.mirrorCoatHasTarget = false;
            }
        }
    }
    // 1) Lista de cambios voluntarios (order 103, velocidad del saliente).
    std::vector<QueuedAction> switches;
    for (int s = 0; s < 2; ++s) {
        for (int sl = 0; sl < activePerHalf; ++sl) {
            const Choice& ch = c[s][sl];
            if (ch.kind != ChoiceKind::Switch) continue;
            if (!IsValidSwitchChoiceSlot(s, sl, ch.index)) continue;
            const int idx = active[s][sl];
            if (idx < 0 || idx >= static_cast<int>(team[s].size())) continue;
            QueuedAction sw;
            sw.side = s;
            sw.teamIndex = idx;
            sw.moveIndex = ch.index;
            sw.kind = ChoiceKind::Switch;
            sw.order = 103;
            sw.priorityTenths = 0;
            sw.speed = EffectiveSpeed(data, team[s][idx], EffectiveWeather());
            sw.seq = static_cast<int>(switches.size());
            switches.push_back(sw);
        }
    }
    // 2) Construir cola de movimientos/shifts en orden resolveAction (ours order para RNG de paridad).
    bool hasGimmick = false;
    for (int s = 0; s < 2; ++s) {
        for (int sl = 0; sl < activePerHalf; ++sl) {
            const int idx = active[s][sl];
            if (idx < 0 || idx >= static_cast<int>(team[s].size())) continue;
            BattlePokemon& mon = team[s][idx];
            if (mon.fainted) continue;
            const Choice& ch = c[s][sl];
            SlotRef user{s, sl};
            if (ch.kind == ChoiceKind::Shift) {
                if (!IsValidShift(s, sl)) continue;
                QueuedAction a;
                a.side = s;
                a.teamIndex = idx;
                a.kind = ChoiceKind::Shift;
                a.order = 200;
                a.priorityTenths = 0;
                a.speed = EffectiveSpeed(data, mon, EffectiveWeather());
                a.seq = static_cast<int>(queue.size());
                queue.push_back(a);
            } else if (ch.kind == ChoiceKind::Move) {
                if (!IsValidMoveChoice(s, sl, ch.index, ch.targetSide, ch.targetSlot)) continue;
                int frac = 0;
                if (EffAbility(mon) == "stall") frac = -1;
                if (ItemActive(mon) && (mon.itemId == "laggingtail" || mon.itemId == "fullincense")) frac = -1;
                if (EffAbility(mon) == "quickdraw") {
                    const MoveData& mvd = data.Move(mon.moveIds[ch.index]);
                    if (mvd.category != "Status" && rng.Random(10) < 3) frac = 1;
                }
                if (ItemActive(mon)) {
                    if (mon.itemId == "quickclaw") {
                        if (frac <= 0 && rng.Random(5) == 0) frac = 1;
                    } else if (mon.itemId == "custapberry") {
                        if (frac <= 0 && mon.hp <= mon.stats[StatHp] / 4 && !OpponentUnnerve(s)) {
                            mon.itemId.clear();
                            if (EffAbility(mon) == "unburden") mon.unburdenActive = true;
                            frac = 1;
                        }
                    }
                }
                QueuedAction a;
                a.side = s;
                a.teamIndex = idx;
                a.kind = ChoiceKind::Move;
                a.moveIndex = ch.index;
                a.order = 200;
                a.fractional = frac;
                a.am = BuildActiveMove(s, sl, ch, ch.index);
                a.priorityTenths = a.am.actionPriority * 10 + frac;
                a.speed = EffectiveSpeed(data, mon, EffectiveWeather());
                a.seq = static_cast<int>(queue.size());
                if (ch.mega || ch.dynamax || ch.tera) hasGimmick = true;
                if (ch.targetSide >= 0 && ch.targetSlot >= 0 && ch.targetSide <= 1 && ch.targetSlot < activePerHalf) {
                    a.targetLoc = GetLocOf(user, SlotRef{ch.targetSide, ch.targetSlot});
                }
                if (a.targetLoc == 0) {
                    const SlotRef rt = RandomTarget(s, sl, a.am.move, true);
                    if (rt.Valid()) a.targetLoc = GetLocOf(user, rt);
                }
                if (a.targetLoc != 0) {
                    const SlotRef ot = GetAtLoc(user, a.targetLoc);
                    if (ot.Valid() && MonPtr(ot)) {
                        a.originalTargetSide = ot.side;
                        a.originalTargetTeam = active[ot.side][ot.slot];
                    }
                }
                (void)GetTargetForAction(user, a.am.move, a.targetLoc, SlotRef{-1, -1}, false, true);
                queue.push_back(a);
            }
        }
    }
    SortQueue(switches);
    SortQueue(queue);
    if (switches.empty() && !hasGimmick) {
        if (!queue.empty() && queue.front().kind == ChoiceKind::Move) RecomputeAndSortQueue();
    }
    // 3) Cambios voluntarios.
    for (const QueuedAction& sw : switches) {
        if (winner >= 0) break;
        const int slotNow = SlotOfTeamIndex(sw.side, sw.teamIndex);
        if (slotNow < 0) continue;
        RunUpdate();
        if (winner >= 0) break;
        const int outgoing = sw.teamIndex;
        const int incoming = sw.moveIndex;
        SwitchInSlot(sw.side, slotNow, incoming, true, true, false);
        queue.erase(std::remove_if(queue.begin(), queue.end(), [&](const QueuedAction& a) {
            return a.side == sw.side && a.teamIndex == outgoing;
        }), queue.end());
        if (winner < 0) {
            ApplySwitchInItems();
            RunUpdate();
        }
    }
    if (winner >= 0) {
        FinishTurn();
        return;
    }
    // 4) Gimmicks (104 Mega/Ultra -> 105 Dynamax -> 106 Tera) antes de los movimientos.
    if (hasGimmick) {
        struct GimAct {
            int order;
            int side;
            int slot;
            int speed;
        };
        std::vector<GimAct> gacts;
        for (int s = 0; s < 2; ++s) {
            for (int sl = 0; sl < activePerHalf; ++sl) {
                if (c[s][sl].kind != ChoiceKind::Move) continue;
                const int idx = active[s][sl];
                if (idx < 0 || idx >= static_cast<int>(team[s].size())) continue;
                const BattlePokemon& p = team[s][idx];
                if (p.fainted) continue;
                if (c[s][sl].mega && CanMegaEvolve(s, sl)) gacts.push_back({104, s, sl, EffectiveSpeed(data, p, EffectiveWeather())});
                else if (c[s][sl].dynamax && CanDynamax(s, sl)) gacts.push_back({105, s, sl, EffectiveSpeed(data, p, EffectiveWeather())});
                else if (c[s][sl].tera && CanTerastallize(s, sl)) gacts.push_back({106, s, sl, EffectiveSpeed(data, p, EffectiveWeather())});
            }
        }
        std::stable_sort(gacts.begin(), gacts.end(), [](const GimAct& a, const GimAct& b) {
            if (a.order != b.order) return a.order < b.order;
            if (a.speed != b.speed) return a.speed > b.speed;
            return false;
        });
        {
            int i = 0;
            const int n = static_cast<int>(gacts.size());
            while (i < n) {
                int j = i + 1;
                while (j < n && gacts[static_cast<size_t>(j)].order == gacts[static_cast<size_t>(i)].order &&
                       gacts[static_cast<size_t>(j)].speed == gacts[static_cast<size_t>(i)].speed) ++j;
                int pos = i;
                while (pos < j - 1) {
                    const int nextIndex = rng.Random(pos, j);
                    if (pos != nextIndex) std::swap(gacts[static_cast<size_t>(pos)], gacts[static_cast<size_t>(nextIndex)]);
                    ++pos;
                }
                i = j;
            }
        }
        for (const GimAct& ga : gacts) {
            if (winner >= 0) break;
            if (ga.order == 104) RunMegaOrUltra(SlotRef{ga.side, ga.slot});
            else if (ga.order == 105) StartDynamax(SlotRef{ga.side, ga.slot});
            else if (ga.order == 106) RunTerastallize(SlotRef{ga.side, ga.slot}, c[ga.side][ga.slot].teraType);
        }
        for (QueuedAction& qa : queue) {
            if (qa.kind != ChoiceKind::Move) continue;
            const int sl = SlotOfTeamIndex(qa.side, qa.teamIndex);
            if (sl < 0) continue;
            const Choice& ch = c[qa.side][sl];
            if (ch.mega || ch.dynamax || ch.tera) {
                qa.am = BuildActiveMove(qa.side, sl, ch, qa.moveIndex);
                qa.priorityTenths = qa.am.actionPriority * 10 + qa.fractional;
            }
        }
        if (!queue.empty() && queue.front().kind == ChoiceKind::Move) RecomputeAndSortQueue();
    } else if (!switches.empty()) {
        if (!queue.empty() && queue.front().kind == ChoiceKind::Move) RecomputeAndSortQueue();
    }
    // M1l-e: priorityChargeMove (Showdown order 107, despues de Mega/Dynamax/Tera 104-106 y antes de los movimientos
    // 200): Focus Punch (Prepare) y Chilly Reception (chillyPrepare) por ranura y velocidad. No hay priorityCharge si
    // el movimiento elegido se convierte en Z/Max (Dynamax declarado/activo, Z declarado).
    struct MultiCharge {
        int side;
        int slot;
        int speed;
    };
    std::vector<MultiCharge> charges;
    for (int s = 0; s < 2; ++s) {
        for (int sl = 0; sl < activePerHalf; ++sl) {
            const Choice& ch = c[s][sl];
            if (ch.kind != ChoiceKind::Move || !IsValidMoveChoice(s, sl, ch.index, ch.targetSide, ch.targetSlot)) continue;
            const int idx = active[s][sl];
            if (idx < 0 || idx >= static_cast<int>(team[s].size())) continue;
            const BattlePokemon& p = team[s][idx];
            if (p.fainted) continue;
            if (p.dynamaxed || ch.dynamax || ch.zmove) continue;
            const MoveData& chmv = data.Move(p.moveIds[ch.index]);
            if (!chmv.priorityCharge) continue;
            charges.push_back({s, sl, EffectiveSpeed(data, p, EffectiveWeather())});
        }
    }
    std::stable_sort(charges.begin(), charges.end(), [](const MultiCharge& a, const MultiCharge& b) {
        return a.speed > b.speed;
    });
    for (const MultiCharge& ch : charges) {
        if (winner >= 0) break;
        const int idx = active[ch.side][ch.slot];
        if (idx < 0 || idx >= static_cast<int>(team[ch.side].size())) continue;
        BattlePokemon& p = team[ch.side][idx];
        if (p.fainted) continue;
        const std::string mid = p.moveIds[c[ch.side][ch.slot].index];
        if (mid == "focuspunch") {
            p.focusPunch = true;
            p.focusPunchLost = false;
            Event e;
            e.type = EventType::Prepare;
            e.side = ch.side;
            e.slot = ch.slot;
            e.moveId = mid;
            e.text = "focuspunch";
            e.value = 1;
            Emit(e);
        } else if (mid == "chillyreception") {
            p.chillyPrepare = true;
        }
    }
    // pendingMove/pendingMoveIdx por ranura: todas las acciones de movimiento vivas antes de resolver (Sucker
    // Punch/Upper Hand/Thunderclap consultan la accion pendiente rival; DragIn/RunQueuedActions las limpian).
    for (const QueuedAction& qa : queue) {
        if (qa.kind != ChoiceKind::Move) continue;
        const int sl = SlotOfTeamIndex(qa.side, qa.teamIndex);
        if (sl < 0) continue;
        pendingMove[qa.side][sl] = true;
        pendingMoveIdx[qa.side][sl] = qa.moveIndex;
    }
    RunQueuedActionsMulti();
    if (!pivotPending) FinishTurn();
}

void Battle::StepReplacementMulti() {
    struct Repl {
        int side;
        int slot;
        int outgoing;
        int incoming;
        int speed;
        int seq;
    };
    std::array<std::array<Choice, kMaxActive>, 2> c = chosen;
    for (int s = 0; s < 2; ++s) {
        for (int sl = 0; sl < kMaxActive; ++sl) {
            chosen[s][sl] = Choice{};
            pendingGimmick[s][sl] = GimmickChoice{};
            replacementDone[s][sl] = false;
        }
        for (int sl = 0; sl < activePerHalf; ++sl) pendingMove[s][sl] = false;
    }
    queue.clear();
    std::vector<Repl> repls;
    int seq = 0;
    for (int s = 0; s < 2; ++s) {
        if (!NeedsReplacement(s)) continue;
        const std::vector<int> bench = BenchIndices(s);
        std::vector<int> usedIncoming;
        std::vector<int> faintedSlots;
        for (int sl = 0; sl < activePerHalf; ++sl) {
            const int idx = active[s][sl];
            if (idx >= 0 && idx < static_cast<int>(team[s].size()) && team[s][idx].fainted) faintedSlots.push_back(sl);
        }
        const int required = std::min(static_cast<int>(faintedSlots.size()), static_cast<int>(bench.size()));
        int added = 0;
        for (int sl : faintedSlots) {
            if (added >= required) break;
            const Choice& ch = c[s][sl];
            if (ch.kind != ChoiceKind::Switch) continue;
            if (std::find(bench.begin(), bench.end(), ch.index) == bench.end()) continue;
            if (std::find(usedIncoming.begin(), usedIncoming.end(), ch.index) != usedIncoming.end()) continue;
            Repl r;
            r.side = s;
            r.slot = sl;
            r.outgoing = active[s][sl];
            r.incoming = ch.index;
            r.speed = EffectiveSpeed(data, team[s][r.outgoing], EffectiveWeather());
            r.seq = seq++;
            repls.push_back(r);
            usedIncoming.push_back(ch.index);
            ++added;
        }
    }
    std::stable_sort(repls.begin(), repls.end(), [](const Repl& a, const Repl& b) {
        if (a.speed != b.speed) return a.speed > b.speed;
        return a.seq < b.seq;
    });
    {
        int i = 0;
        const int n = static_cast<int>(repls.size());
        while (i < n) {
            int j = i + 1;
            while (j < n && repls[static_cast<size_t>(j)].speed == repls[static_cast<size_t>(i)].speed) ++j;
            int pos = i;
            while (pos < j - 1) {
                const int nextIndex = rng.Random(pos, j);
                if (pos != nextIndex) std::swap(repls[static_cast<size_t>(pos)], repls[static_cast<size_t>(nextIndex)]);
                ++pos;
            }
            i = j;
        }
    }
    struct Entered {
        SlotRef slot;
        int teamIndex;
        int preSpeed;
        int seq;
    };
    std::vector<Entered> entered;
    for (const Repl& r : repls) {
        if (winner >= 0) break;
        SwitchInSlot(r.side, r.slot, r.incoming, false, false, false);
        BattlePokemon* in = MutableMonPtr(SlotRef{r.side, r.slot});
        if (!in) continue;
        const int preSpeed = EffectiveSpeed(data, *in, EffectiveWeather());
        in->newlySwitched = false;
        in->activeTurns = 1; // M1l-b: el reemplazo cuenta su primer turno como activo (Taunt del rival lento dura 4)
        entered.push_back({SlotRef{r.side, r.slot}, r.incoming, preSpeed, static_cast<int>(entered.size())});
    }
    std::stable_sort(entered.begin(), entered.end(), [](const Entered& a, const Entered& b) {
        if (a.preSpeed != b.preSpeed) return a.preSpeed > b.preSpeed;
        return a.seq < b.seq;
    });
    {
        int i = 0;
        const int n = static_cast<int>(entered.size());
        while (i < n) {
            int j = i + 1;
            while (j < n && entered[static_cast<size_t>(j)].preSpeed == entered[static_cast<size_t>(i)].preSpeed) ++j;
            int pos = i;
            while (pos < j - 1) {
                const int nextIndex = rng.Random(pos, j);
                if (pos != nextIndex) std::swap(entered[static_cast<size_t>(pos)], entered[static_cast<size_t>(nextIndex)]);
                ++pos;
            }
            i = j;
        }
    }
    // slotConditions onSwitchIn (healreplacement M1k + Healing Wish/Lunar Dance M1l-c) en orden de insercion,
    // antes de trampas/Primal/habilidad/semilla.
    for (const Entered& e : entered) {
        if (winner >= 0) break;
        ApplyEntrySlotCondition(e.slot);
    }
    for (const Entered& e : entered) {
        if (winner >= 0) break;
        ApplyEntryHazards(e.slot);
        if (winner >= 0) break;
        RunPrimalIfAny(e.slot);
        if (winner >= 0) break;
        ApplyEntryAbility(e.slot);
    }
    for (const Entered& e : entered) {
        if (winner >= 0) break;
        ApplyEntrySeed(e.slot);
    }
    if (winner < 0) {
        ApplySwitchInItems();
        RunUpdate();
    }
}


void Battle::ExecuteMultiStatus(SlotRef user, int idx, ActiveMove am, int magnitudeBp, std::vector<SlotRef> targets, bool spreadHit, bool external) {
    (void)idx;
    (void)magnitudeBp;
    (void)spreadHit;
    (void)external;
    if (winner >= 0) return;
    BattlePokemon* up = MutableMonPtr(user);
    if (!up || up->fainted) return;
    BattlePokemon& att = *up;
    MoveData& mv = am.move;
    const int side = user.side;
    const int slot = user.slot;
    SetEmitContext(user, targets.empty() ? user : targets[0]);
    std::vector<SlotRef> survivors;
    bool blunderUsed = false;
    bool shieldBlockedAny = false;
    for (const SlotRef& tslot : targets) {
        BattlePokemon* tp = MutableMonPtr(tslot);
        if (!tp || tp->fainted) continue;
        BattlePokemon& def = *tp;
        // Escudos (M1l-a): Protect/Detect/Baneful Bunker/Spiky Shield/Max Guard bloquean movimientos de estado.
        if (tslot != user && !def.protectKind.empty()) {
            const std::string& shield = def.protectKind;
            if (shield == "maxguard") {
                if (!BypassesMaxGuard(mv.id)) {
                    Event a;
                    a.type = EventType::Activate;
                    a.side = tslot.side;
                    a.slot = tslot.slot;
                    a.otherSide = side;
                    a.otherSlot = slot;
                    a.moveId = mv.id;
                    a.text = "maxguard";
                    Emit(a);
                    shieldBlockedAny = true;
                    continue;
                }
            } else if (ShieldBlocksMove(shield, mv)) {
                Event a;
                a.type = EventType::Activate;
                a.side = tslot.side;
                a.slot = tslot.slot;
                a.otherSide = side;
                a.otherSlot = slot;
                a.moveId = mv.id;
                a.text = "protect";
                Emit(a);
                const bool shieldContact = mv.contact &&
                                           !(ItemActive(att) && att.itemId == "protectivepads") &&
                                           !(ItemActive(att) && att.itemId == "punchingglove" && mv.punch);
                if (shieldContact) {
                    if (shield == "banefulbunker") ApplyStatus(user, Status::Poison, true, tslot, false, "banefulbunker", "condition");
                    else if (shield == "burningbulwark") ApplyStatus(user, Status::Burn, true, tslot, false, "burningbulwark", "condition");
                    else if (shield == "spikyshield") {
                        int dmg = BaseMaxHp(att) / 8;
                        if (dmg < 1) dmg = 1;
                        IndirectDamage(user, dmg, "spikyshield");
                    } else if (shield == "kingsshield") {
                        std::map<std::string, int> b;
                        b["atk"] = -1;
                        ApplyBoosts(user, b, "kingsshield", tslot);
                    } else if (shield == "obstruct") {
                        std::map<std::string, int> b;
                        b["def"] = -2;
                        ApplyBoosts(user, b, "obstruct", tslot);
                    } else if (shield == "silktrap") {
                        std::map<std::string, int> b;
                        b["spe"] = -1;
                        ApplyBoosts(user, b, "silktrap", tslot);
                    }
                }
                shieldBlockedAny = true;
                continue;
            }
        }
        // Sustituto (M1l-a): movimientos de estado de objetivo rival que no lo ignoran.
        if (OnTryHitTargetsFoe(mv.target) && !mv.bypassSub && def.subHp >= 0 && def.hp > 0) {
            Event e;
            e.type = EventType::Failed;
            e.side = side;
            e.slot = slot;
            e.otherSide = tslot.side;
            e.otherSlot = tslot.slot;
            e.moveId = mv.id;
            e.text = "substitute";
            Emit(e);
            if (turnMoveResult[side][slot] != 1) turnMoveResult[side][slot] = 1;
            continue;
        }
        if (terrain == Terrain::Psychic && IsGrounded(def) && MovePriority(data, mv, att, terrain) > 0) {
            Event e;
            e.type = EventType::Failed;
            e.side = tslot.side;
            e.slot = tslot.slot;
            e.otherSide = side;
            e.otherSlot = slot;
            e.moveId = mv.id;
            e.text = "psychicterrain";
            Emit(e);
            continue;
        }
        if (mv.powder && tslot != user && PowderImmune(def)) {
            Event e;
            e.type = EventType::Failed;
            e.side = tslot.side;
            e.slot = tslot.slot;
            e.otherSide = side;
            e.otherSlot = slot;
            e.moveId = mv.id;
            e.text = (ItemActive(def) && def.itemId == "safetygoggles") ? "itemimmune" : (EffAbility(def) == "overcoat" ? "overcoat" : "typeimmune");
            Emit(e);
            continue;
        }
        // Habilidades onTryHit L2 (antes de inmunidad de tipo y precision).
        {
            const std::string& ab = EffAbility(def);
            if (OnTryHitTargetsFoe(mv.target) && tslot != user && !ab.empty() && !am.ignoreAbility) {
                bool immune = false;
                bool healQuarter = false;
                std::string boostStat;
                int boostAmount = 1;
                if (ab == "goodasgold" && mv.category == "Status") {
                    immune = true;
                } else if (ab == "flashfire" && mv.type == "fire") {
                    immune = true;
                    def.flashFire = true;
                } else if (ab == "windrider" && mv.wind) {
                    immune = true;
                    boostStat = "atk";
                } else if (ab == "bulletproof" && mv.bullet) {
                    immune = true;
                } else if (ab == "soundproof" && mv.sound) {
                    immune = true;
                } else if (ab == "wellbakedbody" && mv.type == "fire") {
                    immune = true;
                    boostStat = "def";
                    boostAmount = 2;
                } else if (mv.type == "water") {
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
                if (immune) {
                    if (healQuarter) {
                        int amount = BaseMaxHp(def) / 4;
                        if (amount < 1) amount = 1;
                        const int before = def.hp;
                        def.hp += amount;
                        if (def.hp > def.stats[StatHp]) def.hp = def.stats[StatHp];
                        if (def.hp > before) {
                            Event h;
                            h.type = EventType::Heal;
                            h.side = tslot.side;
                            h.slot = tslot.slot;
                            h.otherSide = side;
                            h.otherSlot = slot;
                            h.moveId = mv.id;
                            h.value = def.hp - before;
                            Emit(h);
                        }
                    }
                    if (!boostStat.empty()) {
                        std::map<std::string, int> b;
                        b[boostStat] = boostAmount;
                        ApplyBoosts(tslot, b, mv.id, tslot);
                    }
                    Event e;
                    e.type = EventType::Failed;
                    e.side = tslot.side;
                    e.slot = tslot.slot;
                    e.otherSide = side;
                    e.otherSlot = slot;
                    e.moveId = mv.id;
                    e.text = "abilityimmune";
                    Emit(e);
                    continue;
                }
            }
        }
        // Prankster vs Siniestro (hitStepTryImmunity).
        if (OnTryHitTargetsFoe(mv.target) && tslot != user && EffAbility(att) == "prankster" && mv.category == "Status" &&
            HasCurrentType(data, def, "dark")) {
            Event e;
            e.type = EventType::Failed;
            e.side = side;
            e.slot = slot;
            e.otherSide = tslot.side;
            e.otherSlot = tslot.slot;
            e.moveId = mv.id;
            e.text = "pranksterimmune";
            Emit(e);
            continue;
        }
        const bool ignoresTypeImm = IgnoresTypeImmunity(mv);
        bool typeImmune = false;
        const std::vector<std::string> defTypesNow = CurrentTypes(data, def);
        if (!ignoresTypeImm) {
            if (mv.type == "ground") {
                bool grounded;
                if (ItemActive(def) && def.itemId == "ironball") grounded = true;
                else if (EffAbility(def) == "levitate" && !am.ignoreAbility) grounded = false;
                else if (HasCurrentType(data, def, "flying") && !(ItemActive(def) && def.itemId == "ringtarget")) grounded = false;
                else if (ItemActive(def) && def.itemId == "airballoon") grounded = false;
                else grounded = true;
                typeImmune = !grounded;
            } else {
                const double effNow = MoveTypeEffectiveness(data, mv, defTypesNow);
                if (effNow <= 0.0 && !(ItemActive(def) && def.itemId == "ringtarget")) {
                    const bool scrappyGhost = (mv.type == "normal" || mv.type == "fighting") &&
                        (EffAbility(att) == "scrappy" || EffAbility(att) == "mindseye") &&
                        std::find(defTypesNow.begin(), defTypesNow.end(), "ghost") != defTypesNow.end();
                    if (!scrappyGhost) typeImmune = true;
                }
            }
        }
        if (typeImmune) {
            Event e;
            e.type = EventType::Failed;
            e.side = tslot.side;
            e.slot = tslot.slot;
            e.otherSide = side;
            e.otherSlot = slot;
            e.moveId = mv.id;
            e.text = "typeimmune";
            Emit(e);
            continue;
        }
        bool hasAcc = mv.hasAccuracy;
        int accBase = mv.accuracy;
        const bool selfStatusMove = (tslot == user && mv.category == "Status");
        if (hasAcc && !selfStatusMove) {
            accBase = ModifyAccuracyChain(data, att, def, mv, accBase, EffectiveWeather(),
                                          WillMoveAt(tslot) && !def.fainted, am.ignoreAbility);
            bool alwaysHit = (mv.id == "toxic" && HasCurrentType(data, att, "poison"));
            if (EffAbility(att) == "noguard" || EffAbility(def) == "noguard") {
                alwaysHit = true;
                if (att.micleBerry) {
                    att.micleBerry = false;
                    att.micleBerryTurns = 0;
                }
            }
            if (!alwaysHit) {
                const bool ignoreEva = mv.ignoreEvasion || EffAbility(att) == "keeneye" || EffAbility(att) == "illuminate" ||
                                       EffAbility(att) == "mindseye";
                int accStage = att.boosts[StatAccuracy];
                int evaStage = def.boosts[StatEvasion];
                if (EffAbility(def) == "unaware") accStage = 0;
                if (EffAbility(att) == "unaware") evaStage = 0;
                int acc = AccuracyAfterStages(accBase, accStage, evaStage, ignoreEva);
                if (att.micleBerry) {
                    att.micleBerry = false;
                    acc = ModifyDamage(acc, 4915);
                    att.micleBerryTurns = 0;
                }
                const int accRoll = rng.Random(100);
                if (!(accRoll < acc)) {
                    Event e;
                    e.type = EventType::Miss;
                    e.side = tslot.side;
                    e.slot = tslot.slot;
                    e.otherSide = side;
                    e.otherSlot = slot;
                    e.moveId = mv.id;
                    Emit(e);
                    if (ItemActive(att) && att.itemId == "blunderpolicy" && !blunderUsed) {
                        blunderUsed = true;
                        att.itemId.clear();
                        if (EffAbility(att) == "unburden") att.unburdenActive = true;
                        std::map<std::string, int> b;
                        b["spe"] = 2;
                        ApplyBoosts(user, b, "blunderpolicy", user);
                    }
                    continue;
                }
            }
        } else if (att.micleBerry && !selfStatusMove) {
            att.micleBerry = false;
            att.micleBerryTurns = 0;
        }
        survivors.push_back(tslot);
    }
    if (shieldBlockedAny && turnMoveResult[side][slot] != 1) turnMoveResult[side][slot] = 3;
    if (survivors.empty()) return;
    bool anySuccess = false;
    auto cureStatusAt = [&](SlotRef tslot) -> bool {
        BattlePokemon* tp = MutableMonPtr(tslot);
        if (!tp || tp->status == Status::None) return false;
        const Status old = tp->status;
        tp->status = Status::None;
        tp->statusCounter = 0;
        Event e;
        e.type = EventType::StatusCured;
        e.side = tslot.side;
        e.slot = tslot.slot;
        e.status = old;
        e.moveId = mv.id;
        Emit(e);
        return true;
    };
    for (const SlotRef& tslot : survivors) {
        if (winner >= 0) break;
        if (!mv.boosts.empty()) {
            if (ApplyBoosts(tslot, mv.boosts, mv.id, user)) anySuccess = true;
        }
        if (mv.healNum > 0) {
            BattlePokemon* tp2 = MutableMonPtr(tslot);
            if (tp2 && !tp2->fainted) {
                if (tp2->hp >= tp2->stats[StatHp]) {
                    Event e;
                    e.type = EventType::Failed;
                    e.side = tslot.side;
                    e.slot = tslot.slot;
                    e.otherSide = side;
                    e.otherSlot = slot;
                    e.moveId = mv.id;
                    e.text = "heal";
                    Emit(e);
                } else {
                    const int amount = RoundRatio(static_cast<long long>(BaseMaxHp(*tp2)) * mv.healNum, mv.healDen);
                    const int before = tp2->hp;
                    tp2->hp += amount;
                    if (tp2->hp > tp2->stats[StatHp]) tp2->hp = tp2->stats[StatHp];
                    Event e;
                    e.type = EventType::Heal;
                    e.side = tslot.side;
                    e.slot = tslot.slot;
                    e.moveId = mv.id;
                    e.value = tp2->hp - before;
                    Emit(e);
                    anySuccess = true;
                }
            }
        }
        if (mv.id == "junglehealing" || mv.id == "lunarblessing") {
            bool ok = false;
            BattlePokemon* tp2 = MutableMonPtr(tslot);
            if (tp2 && !tp2->fainted && tp2->hp > 0 && tp2->hp < tp2->stats[StatHp]) {
                int amount = ModifyDamage(tp2->stats[StatHp], 1024);
                if (amount < 1) amount = 1;
                const int before = tp2->hp;
                tp2->hp += amount;
                if (tp2->hp > tp2->stats[StatHp]) tp2->hp = tp2->stats[StatHp];
                Event e;
                e.type = EventType::Heal;
                e.side = tslot.side;
                e.slot = tslot.slot;
                e.moveId = mv.id;
                e.value = tp2->hp - before;
                Emit(e);
                ok = true;
            }
            if (cureStatusAt(tslot)) ok = true;
            if (ok) anySuccess = true;
            else {
                Event e;
                e.type = EventType::Failed;
                e.side = tslot.side;
                e.slot = tslot.slot;
                e.otherSide = side;
                e.otherSlot = slot;
                e.moveId = mv.id;
                e.text = "heal";
                Emit(e);
            }
        }
        if (!mv.volatileStatus.empty()) {
            if (mv.volatileStatus == "confusion") {
                if (ApplyVolatileConfusion(tslot)) anySuccess = true;
            } else if (mv.volatileStatus == "flinch") {
                BattlePokemon* tp2 = MutableMonPtr(tslot);
                if (tp2 && EffAbility(*tp2) != "innerfocus" && !tp2->dynamaxed && !tp2->focusPunch) tp2->flinch = true;
                anySuccess = true;
            } else if (mv.volatileStatus == "focusenergy") {
                BattlePokemon* tp2 = MutableMonPtr(tslot);
                if (tp2 && !tp2->fainted) {
                    tp2->focusEnergy = true;
                    anySuccess = true;
                }
            }
        }
        if (!mv.status.empty()) {
            BattlePokemon* tp2 = MutableMonPtr(tslot);
            if (tp2 && tp2->hp > 0) {
                const Status st = StatusFromCode(mv.status);
                if (st != Status::None) {
                    if (ApplyStatus(tslot, st, false, user, false, mv.id, "move")) anySuccess = true;
                }
            }
        }
    }
    up = MutableMonPtr(user);
    if (up && !up->fainted) {
        if (anySuccess) {
            turnMoveResult[side][slot] = 1;
            if (ItemActive(*up) && up->itemId == "throatspray" && mv.sound && !up->fainted) {
                ConsumeUseItem(user, "throatspray", data.items.at("throatspray").boosts);
            }
        } else if (!shieldBlockedAny) {
            Event f;
            f.type = EventType::Failed;
            f.side = side;
            f.slot = slot;
            f.moveId = mv.id;
            f.text = "noeffect";
            Emit(f);
        }
    }
    SetEmitContext(SlotRef{-1, -1}, SlotRef{-1, -1});
}

void Battle::ExecuteSpreadDamage(SlotRef user, int idx, ActiveMove am, int magnitudeBp, std::vector<SlotRef> targets, bool spreadHit, bool smartTargetActive, bool external) {
    (void)external;
    if (winner >= 0) return;
    BattlePokemon* up = MutableMonPtr(user);
    MoveData& mv = am.move;
    const bool allowFaintedAttacker = (mv.selfdestruct == "always");
    if (!up || (up->fainted && !allowFaintedAttacker)) return;
    BattlePokemon& attInit = *up;
    const int side = user.side;
    const int slot = user.slot;
    SetEmitContext(user, targets.empty() ? user : targets[0]);
    const bool smart = smartTargetActive && IsSmartTargetMove(mv) && targets.size() > 1;
    std::vector<SlotRef> survivors;
    std::vector<SlotRef> bypassList;
    bool blunderUsed = false;
    bool accuracyTrueMicleDone = false;
    bool shieldBlockedAny = false;
    for (const SlotRef& tslot : targets) {
        BattlePokemon* tp = MutableMonPtr(tslot);
        if (!tp || tp->fainted) continue;
        BattlePokemon& def = *tp;
        bool targetBypass = false;
        // Psychic Terrain (onTryHitPriority 4) antes de habilidades onTryHit / inmunidad de tipo / precision.
        if (terrain == Terrain::Psychic && OnTryHitTargetsFoe(mv.target) && IsGrounded(def) &&
            MovePriority(data, mv, attInit, terrain) > 0) {
            Event e;
            e.type = EventType::Failed;
            e.side = tslot.side;
            e.slot = tslot.slot;
            e.otherSide = side;
            e.otherSlot = slot;
            e.moveId = mv.id;
            e.text = "psychicterrain";
            Emit(e);
            continue;
        }
        // Escudos (M1l-a/M1k): se comprueban antes de habilidades/immunidad/precision.
        if (tslot != user && !def.protectKind.empty() && (OnTryHitTargetsFoe(mv.target) || mv.target == "allAdjacent" || mv.target == "allAdjacentFoes")) {
            const std::string& shield = def.protectKind;
            if (shield == "maxguard") {
                if (!BypassesMaxGuard(mv.id)) {
                    Event a;
                    a.type = EventType::Activate;
                    a.side = tslot.side;
                    a.slot = tslot.slot;
                    a.otherSide = side;
                    a.otherSlot = slot;
                    a.moveId = mv.id;
                    a.text = "maxguard";
                    Emit(a);
                    shieldBlockedAny = true;
                    continue;
                }
            } else if (ShieldBlocksMove(shield, mv)) {
                Event a;
                a.type = EventType::Activate;
                a.side = tslot.side;
                a.slot = tslot.slot;
                a.otherSide = side;
                a.otherSlot = slot;
                a.moveId = mv.id;
                a.text = "protect";
                Emit(a);
                const bool shieldContact = mv.contact &&
                                           !(ItemActive(attInit) && attInit.itemId == "protectivepads") &&
                                           !(ItemActive(attInit) && attInit.itemId == "punchingglove" && mv.punch);
                if (shieldContact) {
                    BattlePokemon* aup = MutableMonPtr(user);
                    if (aup) {
                        if (shield == "banefulbunker") ApplyStatus(user, Status::Poison, true, tslot, false, "banefulbunker", "condition");
                        else if (shield == "burningbulwark") ApplyStatus(user, Status::Burn, true, tslot, false, "burningbulwark", "condition");
                        else if (shield == "spikyshield") {
                            int dmg = BaseMaxHp(*aup) / 8;
                            if (dmg < 1) dmg = 1;
                            IndirectDamage(user, dmg, "spikyshield");
                        } else if (shield == "kingsshield") {
                            std::map<std::string, int> b;
                            b["atk"] = -1;
                            ApplyBoosts(user, b, "kingsshield", tslot);
                        } else if (shield == "obstruct") {
                            std::map<std::string, int> b;
                            b["def"] = -2;
                            ApplyBoosts(user, b, "obstruct", tslot);
                        } else if (shield == "silktrap") {
                            std::map<std::string, int> b;
                            b["spe"] = -1;
                            ApplyBoosts(user, b, "silktrap", tslot);
                        }
                    }
                }
                shieldBlockedAny = true;
                continue;
            } else if (IsShieldKind(shield) && shield != "endure" && shield != "maxguard" && am.isZOrMaxPowered &&
                       mv.id != "gmaxoneblow" && mv.id != "gmaxrapidflow") {
                targetBypass = true;
            }
        }
        // M1l-e: Mat Block (sideCondition del lado objetivo) bloquea daninos con flags.protect sin tiradas y da
        // NOT_FAIL (turnMoveResult=3); los Z/Max lo atraviesan con bypassProtect (sin penalizacion oneblow/rapidflow).
        if (tslot.side != side && sides[tslot.side].matBlock) {
            if (mv.IsDamaging() && mv.protectFlag) {
                Event e;
                e.type = EventType::Failed;
                e.side = side;
                e.slot = slot;
                e.otherSide = tslot.side;
                e.otherSlot = tslot.slot;
                e.moveId = mv.id;
                e.text = "matblock";
                Emit(e);
                shieldBlockedAny = true;
                continue;
            }
            if (am.isZOrMaxPowered && mv.id != "gmaxoneblow" && mv.id != "gmaxrapidflow") {
                targetBypass = true;
            }
        }
        bool immune = false;
        bool suppressFailedEvent = false;
        if (tslot.side == side && tslot != user && EffAbility(def) == "telepathy") {
            Event act;
            act.type = EventType::Activated;
            act.side = tslot.side;
            act.slot = tslot.slot;
            act.otherSide = side;
            act.otherSlot = slot;
            act.moveId = mv.id;
            act.text = "telepathy";
            Emit(act);
            immune = true;
            suppressFailedEvent = true;
        }
        bool healQuarter = false;
        std::string boostStat;
        int boostAmount = 1;
        const std::string& ab = EffAbility(def);
        if (!immune && tslot != user && !ab.empty() && !am.ignoreAbility) {
            if (ab == "bulletproof" && mv.bullet) {
                immune = true;
            } else if (ab == "soundproof" && mv.sound) {
                immune = true;
            } else if (ab == "wellbakedbody" && mv.type == "fire") {
                immune = true;
                boostStat = "def";
                boostAmount = 2;
            } else if (ab == "flashfire" && mv.type == "fire") {
                immune = true;
                def.flashFire = true;
            } else if (ab == "windrider" && mv.wind) {
                immune = true;
                boostStat = "atk";
                boostAmount = 1;
            } else if (ab == "overcoat" && mv.powder) {
                immune = true;
            } else if (ab == "sturdy" && !mv.ohko.empty()) {
                immune = true;
            } else if (mv.type == "water") {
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
            if (!immune && ab == "wonderguard" && mv.id != "struggle") {
                double effWG = MoveTypeEffectiveness(data, mv, CurrentTypes(data, def));
                if (def.terastallized && mv.type == "stellar") effWG = 2.0;
                if (!(effWG > 1.0)) immune = true;
            }
        }
        if (immune) {
            if (healQuarter) {
                int amount = BaseMaxHp(def) / 4;
                if (amount < 1) amount = 1;
                const int before = def.hp;
                def.hp += amount;
                if (def.hp > def.stats[StatHp]) def.hp = def.stats[StatHp];
                if (def.hp > before) {
                    Event h;
                    h.type = EventType::Heal;
                    h.side = tslot.side;
                    h.slot = tslot.slot;
                    h.otherSide = side;
                    h.otherSlot = slot;
                    h.moveId = mv.id;
                    h.value = def.hp - before;
                    Emit(h);
                }
            }
            if (!boostStat.empty()) {
                std::map<std::string, int> b;
                b[boostStat] = boostAmount;
                ApplyBoosts(tslot, b, mv.id, tslot);
            }
            if (!suppressFailedEvent) {
                Event e;
                e.type = EventType::Failed;
                e.side = tslot.side;
                e.slot = tslot.slot;
                e.otherSide = side;
                e.otherSlot = slot;
                e.moveId = mv.id;
                e.text = "abilityimmune";
                Emit(e);
            }
            continue;
        }
        if (mv.powder && tslot != user && PowderImmune(def)) {
            Event e;
            e.type = EventType::Failed;
            e.side = tslot.side;
            e.slot = tslot.slot;
            e.otherSide = side;
            e.otherSlot = slot;
            e.moveId = mv.id;
            e.text = (ItemActive(def) && def.itemId == "safetygoggles") ? "itemimmune" : (EffAbility(def) == "overcoat" ? "overcoat" : "typeimmune");
            Emit(e);
            continue;
        }
        const bool ignoresTypeImm = IgnoresTypeImmunity(mv);
        bool typeImmune = false;
        const std::vector<std::string> defTypesNow = CurrentTypes(data, def);
        if (!ignoresTypeImm) {
            if (mv.type == "ground") {
                bool grounded;
                if (ItemActive(def) && def.itemId == "ironball") grounded = true;
                else if (EffAbility(def) == "levitate" && !am.ignoreAbility) grounded = false;
                else if (HasCurrentType(data, def, "flying") && !(ItemActive(def) && def.itemId == "ringtarget")) grounded = false;
                else if (ItemActive(def) && def.itemId == "airballoon") grounded = false;
                else grounded = true;
                typeImmune = !grounded;
            } else {
                const double effNow = MoveTypeEffectiveness(data, mv, defTypesNow);
                if (effNow <= 0.0 && !(ItemActive(def) && def.itemId == "ringtarget")) {
                    const bool scrappyGhost = (mv.type == "normal" || mv.type == "fighting") &&
                        (EffAbility(attInit) == "scrappy" || EffAbility(attInit) == "mindseye") &&
                        std::find(defTypesNow.begin(), defTypesNow.end(), "ghost") != defTypesNow.end();
                    if (!scrappyGhost) typeImmune = true;
                }
            }
        }
        if (typeImmune) {
            Event e;
            e.type = EventType::Failed;
            e.side = tslot.side;
            e.slot = tslot.slot;
            e.otherSide = side;
            e.otherSlot = slot;
            e.moveId = mv.id;
            e.text = "typeimmune";
            Emit(e);
            continue;
        }
        bool hasAcc = mv.hasAccuracy;
        int accBase = mv.accuracy;
        const Weather targetWeather = EffectiveWeatherFor(EffectiveWeather(), def);
        if (mv.id == "thunder" || mv.id == "hurricane") {
            if (targetWeather == Weather::Rain) hasAcc = false;
            else if (targetWeather == Weather::Sun) { hasAcc = true; accBase = 50; }
        } else if (mv.id == "blizzard" && (EffectiveWeather() == Weather::Snow || EffectiveWeather() == Weather::Hail)) {
            hasAcc = false;
        }
        const bool ohkoMove = !mv.ohko.empty();
        if (hasAcc) {
            accBase = ModifyAccuracyChain(data, attInit, def, mv, accBase, EffectiveWeather(),
                                          WillMoveAt(tslot) && !def.fainted, am.ignoreAbility);
            bool alwaysHit = (mv.id == "toxic" && HasCurrentType(data, attInit, "poison"));
            if (EffAbility(attInit) == "noguard" || EffAbility(def) == "noguard") {
                alwaysHit = true;
                if (!ohkoMove && attInit.micleBerry) {
                    attInit.micleBerry = false;
                    attInit.micleBerryTurns = 0;
                }
            }
            if (!alwaysHit) {
                const bool ignoreEva = mv.ignoreEvasion || EffAbility(attInit) == "keeneye" ||
                                       EffAbility(attInit) == "illuminate" || EffAbility(attInit) == "mindseye";
                int accStage = attInit.boosts[StatAccuracy];
                int evaStage = def.boosts[StatEvasion];
                if (EffAbility(def) == "unaware") accStage = 0;
                if (EffAbility(attInit) == "unaware") evaStage = 0;
                int acc = AccuracyAfterStages(accBase, accStage, evaStage, ignoreEva);
                if (!ohkoMove && attInit.micleBerry) {
                    attInit.micleBerry = false;
                    acc = ModifyDamage(acc, 4915);
                    attInit.micleBerryTurns = 0;
                }
                const int accRoll = rng.Random(100);
                if (!(accRoll < acc)) {
                    Event e;
                    e.type = EventType::Miss;
                    e.side = tslot.side;
                    e.slot = tslot.slot;
                    e.otherSide = side;
                    e.otherSlot = slot;
                    e.moveId = mv.id;
                    Emit(e);
                    if (!ohkoMove && ItemActive(attInit) && attInit.itemId == "blunderpolicy" && !blunderUsed) {
                        blunderUsed = true;
                        attInit.itemId.clear();
                        if (EffAbility(attInit) == "unburden") attInit.unburdenActive = true;
                        std::map<std::string, int> b;
                        b["spe"] = 2;
                        ApplyBoosts(user, b, "blunderpolicy", user);
                    }
                    continue;
                }
            }
        } else if (!ohkoMove && attInit.micleBerry && !accuracyTrueMicleDone) {
            accuracyTrueMicleDone = true;
            attInit.micleBerry = false;
            attInit.micleBerryTurns = 0;
        }
        survivors.push_back(tslot);
        if (targetBypass) bypassList.push_back(tslot);
    }
    if (shieldBlockedAny && turnMoveResult[side][slot] != 1) turnMoveResult[side][slot] = 3;
    if (survivors.empty()) {
        SetEmitContext(SlotRef{-1, -1}, SlotRef{-1, -1});
        return;
    }
    up = MutableMonPtr(user);
    if (!up || (up->fainted && !allowFaintedAttacker)) { SetEmitContext(SlotRef{-1, -1}, SlotRef{-1, -1}); return; }
    BattlePokemon& attGem = *up;
    if (const char* gt = GemItemType(attGem.itemId); gt != nullptr && ItemActive(attGem) && mv.type == gt) {
        bool anyFoe = false;
        for (const SlotRef& s : survivors) if (s.side != side) anyFoe = true;
        if (anyFoe) {
            attGem.itemId.clear();
            attGem.gemActive = true;
        }
    }
    int hits = 1;
    if (mv.multihitMax > 1) {
        if (EffAbility(attGem) == "skilllink") {
            hits = mv.multihitMax;
        } else if (mv.multihitMin == mv.multihitMax) {
            hits = mv.multihitMin;
        } else if (mv.multihitMin == 2 && mv.multihitMax == 5) {
            const int r = rng.Random(20);
            hits = r < 7 ? 2 : (r < 14 ? 3 : (r < 17 ? 4 : 5));
            if (hits < 4 && ItemActive(attGem) && attGem.itemId == "loadeddice") hits = 5 - rng.Random(2);
        } else {
            hits = rng.Random(mv.multihitMin, mv.multihitMax + 1);
        }
    }
    if (hits == 10 && ItemActive(attGem) && attGem.itemId == "loadeddice") hits -= rng.Random(7);
    const bool smartSplit = smart && survivors.size() > 1;
    const bool sheerForceMove = mv.sheerForceActive && EffAbility(attGem) == "sheerforce";
    std::vector<SecondaryData> secs;
    if (!mv.secondaries.empty()) secs = mv.secondaries;
    else if (mv.secondary.present) secs.push_back(mv.secondary);
    // Stench (onModifyMove prioridad -1): anade flinch 10% si no hay ya un flinch.
    if (EffAbility(attGem) == "stench" && mv.category != "Status") {
        bool hasFlinch = false;
        for (const SecondaryData& s : secs) {
            if (s.volatileStatus == "flinch") { hasFlinch = true; break; }
        }
        if (!hasFlinch) {
            SecondaryData fl;
            fl.chance = 10;
            fl.volatileStatus = "flinch";
            fl.present = true;
            secs.push_back(fl);
        }
    }
    if (ItemActive(attGem) && (attGem.itemId == "kingsrock" || attGem.itemId == "razorfang")) {
        if (mv.category != "Status") {
            bool hasFlinch = false;
            for (const SecondaryData& s : secs) {
                if (s.volatileStatus == "flinch") { hasFlinch = true; break; }
            }
            if (!hasFlinch) {
                SecondaryData fl;
                fl.chance = 10;
                fl.volatileStatus = "flinch";
                fl.present = true;
                secs.push_back(fl);
            }
        }
    }
    if (EffAbility(attGem) == "serenegrace") {
        for (SecondaryData& s : secs) {
            if (s.chance > 0) s.chance *= 2;
        }
    }
    struct HitRoll {
        SlotRef target;
        bool crit = false;
        int roll = 0;
        int bp = 0;
        double eff = 1.0;
        int dmg = 0;
        int actual = 0;
        bool bypassProtect = false;
        bool hitSub = false;
    };
    std::vector<HitRoll> allRolls;
    int totalActual = 0;
    int hitsDone = 0;
    int subHits = 0;
    bool selfDropDone = false;
    DamageContext dctx;
    dctx.bypassProtect = false;
    dctx.ignoreAbility = am.ignoreAbility;
    dctx.sheerForce = am.sheerForce;
    for (int h = 0; h < hits; ++h) {
        up = MutableMonPtr(user);
        if (!up || (up->fainted && !allowFaintedAttacker)) break;
        BattlePokemon& att = *up;
        std::vector<SlotRef> hitTargets;
        if (smartSplit) {
            if (h < static_cast<int>(survivors.size())) hitTargets.push_back(survivors[static_cast<size_t>(h)]);
            else hitTargets.push_back(survivors.back());
        } else {
            hitTargets = survivors;
        }
        bool anyAliveTarget = false;
        for (const SlotRef& t : hitTargets) {
            BattlePokemon* tp = MutableMonPtr(t);
            if (tp && !tp->fainted) anyAliveTarget = true;
        }
        if (!anyAliveTarget) break;
        std::vector<HitRoll> rolls;
        for (const SlotRef& tslot : hitTargets) {
            BattlePokemon* tp = MutableMonPtr(tslot);
            if (!tp || tp->fainted) continue;
            BattlePokemon& def = *tp;
            HitRoll hr;
            hr.target = tslot;
            int faintedAllies = 0;
            for (const BattlePokemon& p : team[side]) {
                if (p.fainted) ++faintedAllies;
            }
            MoveContext mctx;
            mctx.faintedAllies = faintedAllies;
            mctx.movePp = (idx >= 0 && idx < 4) ? att.pp[idx] : 0;
            mctx.targetNewlySwitched = def.newlySwitched;
            mctx.targetWillMove = WillMoveAt(tslot) && !def.fainted;
            mctx.magnitudeBp = magnitudeBp;
            const int bp = EffectiveBasePower(data, att, def, mv, mctx, EffectiveWeather(), terrain);
            if (bp <= 0) {
                Event e;
                e.type = EventType::Failed;
                e.side = side;
                e.slot = slot;
                e.otherSide = tslot.side;
                e.otherSlot = tslot.slot;
                e.moveId = mv.id;
                e.text = "nobp";
                Emit(e);
                continue;
            }
            bool crit = false;
            if (mv.willCrit >= 0) {
                crit = (mv.willCrit == 1);
            } else {
                int critRatio = mv.critRatio + CritItemBonus(att) + (att.focusEnergy ? 2 : 0) + att.gmaxChiStrikeLayers;
                if (EffAbility(att) == "superluck") critRatio += 1;
                if (EffAbility(att) == "merciless" &&
                    (def.status == Status::Poison || def.status == Status::BadlyPoisoned)) critRatio = 5;
                if (critRatio < 0) critRatio = 0;
                if (critRatio > 4) critRatio = 4;
                if (critRatio > 0) {
                    static const int critMult[5] = {0, 24, 8, 2, 1};
                    crit = (rng.Random(critMult[critRatio]) < 1);
                }
            }
            if (crit && !am.ignoreAbility && (EffAbility(def) == "battlearmor" || EffAbility(def) == "shellarmor")) crit = false;
            const int roll = rng.Random(16);
            FieldMods field;
            field.terrain = terrain;
            field.reflect = sides[tslot.side].reflectTurns > 0;
            field.lightScreen = sides[tslot.side].lightScreenTurns > 0;
            field.auroraVeil = sides[tslot.side].auroraVeilTurns > 0;
            double eff = MoveTypeEffectiveness(data, mv, CurrentTypes(data, def));
            if (def.terastallized && mv.type == "stellar") eff = 2.0;
            dctx.multi = BuildMultiCalcContext(user, tslot, spreadHit);
            const bool targetBypass = std::find(bypassList.begin(), bypassList.end(), tslot) != bypassList.end();
            dctx.bypassProtect = targetBypass;
            const bool formHitSub = def.subHp >= 0 && !mv.bypassSub && OnTryHitTargetsFoe(mv.target) && def.hp > 0;
            dctx.hitSubstitute = formHitSub;
            bool anyOtherPending = false;
            for (const SlotRef& os : ActiveSlots(false)) {
                if (os == user) continue;
                if (os.slot < activePerHalf && pendingMove[os.side][os.slot]) { anyOtherPending = true; break; }
            }
            field.analyticActive = !anyOtherPending;
            const int dmg = CalcDamageEx(data, att, def, am, crit, roll, bp, EffectiveWeather(), field, dctx);
            hr.crit = crit;
            hr.roll = roll;
            hr.bp = bp;
            hr.eff = eff;
            hr.dmg = dmg;
            hr.bypassProtect = targetBypass;
            rolls.push_back(hr);
        }
        if (rolls.empty()) break;
        bool anyApplied = false;
        for (HitRoll& hr : rolls) {
            BattlePokemon* tp = MutableMonPtr(hr.target);
            if (!tp || tp->fainted) continue;
            BattlePokemon& def = *tp;
            up = MutableMonPtr(user);
            if (!up) break;
            BattlePokemon& att = *up;
            if (hr.crit) {
                Event e;
                e.type = EventType::Crit;
                e.side = hr.target.side;
                e.slot = hr.target.slot;
                e.otherSide = side;
                e.otherSlot = slot;
                e.moveId = mv.id;
                Emit(e);
            }
            if (hr.eff != 1.0) {
                Event e;
                e.type = EventType::Effectiveness;
                e.side = hr.target.side;
                e.slot = hr.target.slot;
                e.otherSide = side;
                e.otherSlot = slot;
                e.moveId = mv.id;
                e.mult = hr.eff;
                Emit(e);
            }
            if (hr.bypassProtect) {
                Event zb;
                zb.type = EventType::ZBroken;
                zb.side = hr.target.side;
                zb.slot = hr.target.slot;
                zb.otherSide = side;
                zb.otherSlot = slot;
                zb.moveId = mv.id;
                Emit(zb);
            }
            int dmg = hr.dmg;
            if (def.subHp >= 0 && !mv.bypassSub && OnTryHitTargetsFoe(mv.target) && def.hp > 0) {
                ApplySubstituteDamage(user, hr.target, mv, dmg);
                hr.actual = 0;
                hr.hitSub = true;
                ++subHits;
                anyApplied = true;
                turnMoveResult[side][slot] = 1;
                continue;
            }
            if (def.protectKind == "endure" && dmg >= def.hp) {
                Event ea;
                ea.type = EventType::Activate;
                ea.side = hr.target.side;
                ea.slot = hr.target.slot;
                ea.otherSide = side;
                ea.otherSlot = slot;
                ea.moveId = mv.id;
                ea.text = "endure";
                Emit(ea);
                dmg = def.hp - 1;
            }
            if (EffAbility(def) == "sturdy" && def.hp == def.stats[StatHp] && dmg >= def.hp) dmg = def.hp - 1;
            if (ItemActive(def) && def.itemId == "focussash" && def.hp >= def.stats[StatHp] && dmg >= def.hp) {
                dmg = def.hp - 1;
                def.itemId.clear();
                if (EffAbility(def) == "unburden") def.unburdenActive = true;
            }
            if (ItemActive(def) && def.itemId == "focusband") {
                const int fb = rng.Random(10);
                if (fb == 0 && dmg >= def.hp) dmg = def.hp - 1;
            }
            const int before = def.hp;
            def.hp -= dmg;
            if (def.hp < 0) def.hp = 0;
            const int actual = before - def.hp;
            hr.actual = actual;
            totalActual += actual;
            ++hitsDone;
            anyApplied = true;
            Event d;
            d.type = EventType::Damage;
            d.side = hr.target.side;
            d.slot = hr.target.slot;
            d.otherSide = side;
            d.otherSlot = slot;
            d.moveId = mv.id;
            d.value = dmg;
            Emit(d);
            def.timesAttacked++;
            def.hurtThisTurn = true;
            def.attackedByMask[side] |= static_cast<uint8_t>(1u << (slot & 7));
            if (def.focusPunch) def.focusPunchLost = true;
            if (side != hr.target.side) {
                def.hitByFoeThisTurn = true;
                def.lastFoeAttackerSide = side;
                def.lastFoeAttackerSlot = slot;
                RecordFoeDamage(hr.target, mv, actual);
            }
            turnMoveResult[side][slot] = 1;
            if (def.hp > 0 && hr.eff > 1.0 && ItemActive(def) && def.itemId == "enigmaberry" &&
                !OpponentUnnerve(hr.target.side)) {
                def.itemId.clear();
                if (EffAbility(def) == "unburden") def.unburdenActive = true;
                int eh = BaseMaxHp(def) / 4;
                if (eh < 1) eh = 1;
                HealMon(hr.target, eh, "enigmaberry");
            }
            const bool realContactHit = mv.contact && EffAbility(att) != "longreach" &&
                                        !(ItemActive(att) && att.itemId == "protectivepads") &&
                                        !(ItemActive(att) && att.itemId == "punchingglove" && mv.punch);
            if (ItemActive(def) && def.itemId == "stickybarb" && att.itemId.empty() && !att.fainted && realContactHit) {
                def.itemId.clear();
                if (EffAbility(def) == "unburden") def.unburdenActive = true;
                att.itemId = "stickybarb";
            }
            if (def.hp > 0) {
                if (mv.id == "wakeupslap" && def.status == Status::Sleep) {
                    def.status = Status::None;
                    Event sc;
                    sc.type = EventType::StatusCured;
                    sc.side = hr.target.side;
                    sc.slot = hr.target.slot;
                    sc.status = Status::Sleep;
                    sc.moveId = mv.id;
                    Emit(sc);
                } else if (mv.id == "smellingsalts" && def.status == Status::Paralysis) {
                    def.status = Status::None;
                    Event sc;
                    sc.type = EventType::StatusCured;
                    sc.side = hr.target.side;
                    sc.slot = hr.target.slot;
                    sc.status = Status::Paralysis;
                    sc.moveId = mv.id;
                    Emit(sc);
                }
            }
            if (def.hp == 0) {
                NoteFaint(hr.target.side);
                def.fainted = true;
                Event f;
                f.type = EventType::Faint;
                f.side = hr.target.side;
                f.slot = hr.target.slot;
                Emit(f);
                // M1l-b: Destiny Bond (onFaint) tambien contra dano spread; el atacante Dynamaxed es inmune.
                if (def.destinyBond && !att.dynamaxed) {
                    Event a;
                    a.type = EventType::Activate;
                    a.side = hr.target.side;
                    a.slot = hr.target.slot;
                    a.otherSide = side;
                    a.otherSlot = slot;
                    a.moveId = mv.id;
                    a.text = "destinybond";
                    Emit(a);
                    if (!att.fainted) {
                        NoteFaint(side);
                        att.hp = 0;
                        att.fainted = true;
                        Event fa;
                        fa.type = EventType::Faint;
                        fa.side = side;
                        fa.slot = slot;
                        Emit(fa);
                    }
                }
                OnAnyFaint(hr.target.side);
            }
            if (att.fainted || def.fainted) CheckWinner();
            if (def.fainted) OnSourceAfterFaint(user);
        }
        if (winner >= 0) break;
        for (const HitRoll& hr : rolls) allRolls.push_back(hr);
        if (!mv.selfBoosts.empty() && !selfDropDone && anyApplied) {
            selfDropDone = true;
            const int selfRoll = rng.Random(100);
            if (mv.selfChance < 0 || selfRoll < mv.selfChance) {
                up = MutableMonPtr(user);
                if (!up || (up->fainted && !allowFaintedAttacker)) break;
                ApplyBoosts(user, mv.selfBoosts, mv.id, user);
            }
        }
        // secondaries por objetivo en orden; se tira Random(100) aunque el objetivo haya caido.
        for (HitRoll& hr : rolls) {
            for (const SecondaryData& sec : secs) {
                BattlePokemon* tp = MutableMonPtr(hr.target);
                if (!tp) continue;
                if (EffAbility(*tp) == "shielddust" && !sec.hasSelf) continue;
                if (ItemActive(*tp) && tp->itemId == "covertcloak" && !sec.hasSelf) continue;
                const int sroll = rng.Random(100);
                if (sroll >= sec.chance) continue;
                if (hr.hitSub) {
                    if (!sec.selfBoosts.empty()) {
                        BattlePokemon* aup = MutableMonPtr(user);
                        if (aup && !aup->fainted) ApplyBoosts(user, sec.selfBoosts, mv.id, user, true);
                    }
                    continue;
                }
                BattlePokemon* tp2 = MutableMonPtr(hr.target);
                if (!tp2) continue;
                if (!sec.status.empty() && tp2->hp > 0) {
                    const Status st = StatusFromCode(sec.status);
                    if (st != Status::None) ApplyStatus(hr.target, st, false, user, false, mv.id, "move");
                }
                if (tp2->hp > 0) {
                    if (sec.volatileStatus == "flinch") {
                        if (EffAbility(*tp2) != "innerfocus" && !tp2->dynamaxed && !tp2->focusPunch) tp2->flinch = true;
                    } else if (sec.volatileStatus == "confusion") {
                        ApplyVolatileConfusion(hr.target);
                    }
                    if (!sec.boosts.empty()) ApplyBoosts(hr.target, sec.boosts, mv.id, user, true);
                }
                if (!sec.selfBoosts.empty()) {
                    BattlePokemon* aup = MutableMonPtr(user);
                    if (aup && !aup->fainted) ApplyBoosts(user, sec.selfBoosts, mv.id, user, true);
                }
            }
        }
        // DamagingHit por objetivo: mismo orden y habilidades L2 que ResolveActionSlot.
        for (HitRoll& hr : rolls) {
            if (hr.hitSub) continue;
            BattlePokemon* tp = MutableMonPtr(hr.target);
            if (!tp) continue;
            BattlePokemon& def = *tp;
            up = MutableMonPtr(user);
            if (!up) break;
            BattlePokemon& attNow = *up;
            if (attNow.fainted && !allowFaintedAttacker) break;
            const std::string attackerAbilityAtHit = EffAbility(attNow);
            const bool padsNow = ItemActive(attNow) && attNow.itemId == "protectivepads";
            const bool gloveNow = ItemActive(attNow) && attNow.itemId == "punchingglove" && mv.punch;
            const bool realContact = mv.contact && EffAbility(attNow) != "longreach" && !padsNow && !gloveNow;
            const auto hasAliveDampNow = [&]() {
                for (const SlotRef& ds : ActiveSlots(false)) {
                    const BattlePokemon* q = MonPtr(ds);
                    if (q && !q->fainted && q->hp > 0 && EffAbility(*q) == "damp") return true;
                }
                return false;
            };
            const std::string dab = EffAbility(def);
            // --- order 1: habilidades del defensor ---
            if (dab == "roughskin" || dab == "ironbarbs") {
                if (realContact && !attNow.fainted && attNow.hp > 0) {
                    int rc = BaseMaxHp(attNow) / 8;
                    if (rc < 1) rc = 1;
                    IndirectDamage(user, rc, dab, false);
                }
            } else if (dab == "aftermath") {
                if (def.hp == 0 && realContact && !hasAliveDampNow() && !attNow.fainted && attNow.hp > 0) {
                    int amDmg = BaseMaxHp(attNow) / 4;
                    if (amDmg < 1) amDmg = 1;
                    IndirectDamage(user, amDmg, "aftermath", false);
                }
            } else if (dab == "innardsout") {
                if (def.hp == 0 && !attNow.fainted && attNow.hp > 0) {
                    int dmgSum = 0;
                    for (const HitRoll& ar : allRolls) {
                        if (ar.target == hr.target) dmgSum += ar.actual;
                    }
                    if (dmgSum > 0) IndirectDamage(user, dmgSum, "innardsout", false);
                }
            }
            // --- order 2: Rocky Helmet ---
            if (ItemActive(def) && def.itemId == "rockyhelmet" && realContact && !attNow.fainted &&
                EffAbility(attNow) != "magicguard") {
                int rh = BaseMaxHp(attNow) / 6;
                if (rh < 1) rh = 1;
                if (ItemActive(attNow) && attNow.itemId == "focusband") rng.Random(10);
                attNow.hp -= rh;
                if (attNow.hp < 0) attNow.hp = 0;
                Event hd;
                hd.type = EventType::Damage;
                hd.side = side;
                hd.slot = slot;
                hd.otherSide = hr.target.side;
                hd.otherSlot = hr.target.slot;
                hd.value = rh;
                hd.text = "rockyhelmet";
                Emit(hd);
                attNow.hurtThisTurn = true;
                if (attNow.hp == 0) {
                    NoteFaint(side);
                    attNow.fainted = true;
                    Event f;
                    f.type = EventType::Faint;
                    f.side = side;
                    f.slot = slot;
                    Emit(f);
                    OnAnyFaint(side);
                }
            }
            // --- order 3: resto de habilidades del defensor (onDamagingHit) ---
            const bool defAlive = def.hp > 0;
            if (dab == "static" || dab == "flamebody" || dab == "poisonpoint") {
                if (realContact) {
                    const int r = rng.Random(10);
                    if (r < 3) {
                        const Status st = dab == "static" ? Status::Paralysis
                                          : dab == "flamebody" ? Status::Burn : Status::Poison;
                        ApplyStatus(user, st, false, hr.target, false, dab, "ability");
                    }
                }
            } else if (dab == "effectspore") {
                const bool powderImmune = HasCurrentType(data, attNow, "grass") || EffAbility(attNow) == "overcoat" ||
                                          (ItemActive(attNow) && attNow.itemId == "safetygoggles");
                if (realContact && !powderImmune) {
                    const int r = rng.Random(100);
                    if (r < 11) ApplyStatus(user, Status::Sleep, false, hr.target, false, "effectspore", "ability");
                    else if (r < 21) ApplyStatus(user, Status::Paralysis, false, hr.target, false, "effectspore", "ability");
                    else if (r < 30) ApplyStatus(user, Status::Poison, false, hr.target, false, "effectspore", "ability");
                }
            } else if ((dab == "gooey" || dab == "tanglinghair") && realContact) {
                std::map<std::string, int> b;
                b["spe"] = -1;
                ApplyBoosts(user, b, dab, hr.target);
            } else if (dab == "cottondown") {
                for (const SlotRef& cs : ActiveSlots(false)) {
                    if (cs == hr.target) continue;
                    BattlePokemon& q = MonAt(cs);
                    if (q.fainted || q.hp <= 0) continue;
                    std::map<std::string, int> b;
                    b["spe"] = -1;
                    ApplyBoosts(cs, b, "cottondown", hr.target);
                }
            } else if (dab == "weakarmor") {
                if (defAlive && mv.category == "Physical") {
                    std::map<std::string, int> b;
                    b["def"] = -1;
                    b["spe"] = 2;
                    ApplyBoosts(hr.target, b, "", hr.target);
                }
            } else if (dab == "stamina") {
                if (defAlive) {
                    std::map<std::string, int> b;
                    b["def"] = 1;
                    ApplyBoosts(hr.target, b, "", hr.target);
                }
            } else if (dab == "justified") {
                if (defAlive && mv.type == "dark") {
                    std::map<std::string, int> b;
                    b["atk"] = 1;
                    ApplyBoosts(hr.target, b, "", hr.target);
                }
            } else if (dab == "rattled") {
                if (defAlive && (mv.type == "dark" || mv.type == "bug" || mv.type == "ghost")) {
                    std::map<std::string, int> b;
                    b["spe"] = 1;
                    ApplyBoosts(hr.target, b, "", hr.target);
                }
            } else if (dab == "steamengine") {
                if (defAlive && (mv.type == "fire" || mv.type == "water")) {
                    std::map<std::string, int> b;
                    b["spe"] = 6;
                    ApplyBoosts(hr.target, b, "", hr.target);
                }
            } else if (dab == "watercompaction") {
                if (defAlive && mv.type == "water") {
                    std::map<std::string, int> b;
                    b["def"] = 2;
                    ApplyBoosts(hr.target, b, "", hr.target);
                }
            } else if (dab == "thermalexchange") {
                if (defAlive && mv.type == "fire") {
                    std::map<std::string, int> b;
                    b["atk"] = 1;
                    ApplyBoosts(hr.target, b, mv.id, user);
                }
            } else if (dab == "toxicdebris") {
                if (mv.category == "Physical") {
                    if (sides[side].toxicspikes < 2) ApplySideCondition(side, "toxicspikes", hr.target, "");
                }
            } else if (dab == "sandspit") {
                SetWeather(Weather::Sand, (ItemActive(def) && def.itemId == "smoothrock") ? 8 : 5, hr.target.side, "");
            } else if (dab == "mummy" || dab == "lingeringaroma") {
                if (realContact && !attNow.fainted && attNow.hp > 0) {
                    const bool skip = AbilityCantSuppress(attNow.abilityId) ||
                                      (dab == "mummy" ? attNow.abilityId == "mummy" : attNow.abilityId == "lingeringaroma");
                    if (!skip) {
                        ResetAbilityState(user);
                        attNow.abilityId = dab;
                    }
                }
            } else if (dab == "wanderingspirit") {
                if (realContact && !attNow.fainted && !def.fainted &&
                    !AbilityFailsSkillSwap(attNow.abilityId) && !AbilityFailsSkillSwap(def.abilityId)) {
                    const std::string aAb = attNow.abilityId;
                    const std::string dAb = def.abilityId;
                    ResetAbilityState(user);
                    ResetAbilityState(hr.target);
                    attNow.abilityId = dAb;
                    def.abilityId = aAb;
                    ApplyEntryAbility(hr.target);
                    ApplyEntryAbility(user);
                }
            }
            // --- order 4: onSourceDamagingHit del atacante (Poison Touch / Toxic Chain) ---
            {
                const bool poisonTouch = attackerAbilityAtHit == "poisontouch";
                const bool toxicChain = attackerAbilityAtHit == "toxicchain";
                if (poisonTouch || toxicChain) {
                    const bool blocked = EffAbility(def) == "shielddust" ||
                                         (ItemActive(def) && def.itemId == "covertcloak");
                    if (!blocked) {
                        bool contactOk = true;
                        if (poisonTouch) {
                            const bool defPads = ItemActive(def) && def.itemId == "protectivepads";
                            contactOk = mv.contact && EffAbility(attNow) != "longreach" && !gloveNow && !defPads;
                        }
                        if (contactOk) {
                            const int r = rng.Random(10);
                            if (r < 3) {
                                ApplyStatus(hr.target, poisonTouch ? Status::Poison : Status::BadlyPoisoned, false, user,
                                            false, attackerAbilityAtHit, "ability");
                            }
                        }
                    }
                }
            }
            // --- order 5: objetos del defensor ---
            if (def.hp > 0 && hr.eff > 1.0 && ItemActive(def) && def.itemId == "weaknesspolicy") {
                ConsumeUseItem(hr.target, "weaknesspolicy", data.items.at("weaknesspolicy").boosts);
            }
            if (def.hp > 0 && ItemActive(def)) {
                if (def.itemId == "absorbbulb" && mv.type == "water") ConsumeUseItem(hr.target, "absorbbulb", data.items.at("absorbbulb").boosts);
                else if (def.itemId == "luminousmoss" && mv.type == "water") ConsumeUseItem(hr.target, "luminousmoss", data.items.at("luminousmoss").boosts);
                else if (def.itemId == "cellbattery" && mv.type == "electric") ConsumeUseItem(hr.target, "cellbattery", data.items.at("cellbattery").boosts);
                else if (def.itemId == "snowball" && mv.type == "ice") ConsumeUseItem(hr.target, "snowball", data.items.at("snowball").boosts);
            }
            const bool jab = ItemActive(def) && mv.category == "Physical" && def.itemId == "jabocaberry";
            const bool row = ItemActive(def) && mv.category == "Special" && def.itemId == "rowapberry";
            if ((jab || row) && attNow.hp > 0 && EffAbility(attNow) != "magicguard") {
                def.itemId.clear();
                if (EffAbility(def) == "unburden") def.unburdenActive = true;
                int bd = BaseMaxHp(attNow) / 8;
                if (bd < 1) bd = 1;
                if (ItemActive(attNow) && attNow.itemId == "focusband") rng.Random(10);
                attNow.hp -= bd;
                if (attNow.hp < 0) attNow.hp = 0;
                Event bde;
                bde.type = EventType::Damage;
                bde.side = side;
                bde.slot = slot;
                bde.otherSide = hr.target.side;
                bde.otherSlot = hr.target.slot;
                bde.value = bd;
                bde.text = jab ? "jabocaberry" : "rowapberry";
                Emit(bde);
                attNow.hurtThisTurn = true;
                if (attNow.hp == 0) {
                    NoteFaint(side);
                    attNow.fainted = true;
                    Event f;
                    f.type = EventType::Faint;
                    f.side = side;
                    f.slot = slot;
                    Emit(f);
                    OnAnyFaint(side);
                }
            }
            if (ItemActive(def) && def.itemId == "airballoon") {
                def.itemId.clear();
                if (EffAbility(def) == "unburden") def.unburdenActive = true;
            }
            def.healBerryBlock = (EffAbility(def) == "berserk" || EffAbility(def) == "angershell") &&
                                 mv.multihitMax <= 1 && !sheerForceMove;
        }
        if (winner < 0) RunUpdate();
        bool allDead = true;
        for (HitRoll& hr : rolls) {
            BattlePokemon* tp = MutableMonPtr(hr.target);
            if (tp && !tp->fainted) allDead = false;
        }
        up = MutableMonPtr(user);
        if (allDead || !up || up->fainted) break;
    }
    up = MutableMonPtr(user);
    if (!up) {
        CheckWinner();
        SetEmitContext(SlotRef{-1, -1}, SlotRef{-1, -1});
        return;
    }
    BattlePokemon& attEnd = *up;
    if (hitsDone > 0) {
        if ((mv.id == "rapidspin" || mv.id == "mortalspin") && !attEnd.fainted) RunSpinCleanup(user, mv.id);
        if (mv.id == "steelroller" && (hitsDone > 0 || subHits > 0)) ClearTerrain(mv.id);
    }
    for (const SlotRef& tslot : survivors) {
        BattlePokemon* tp = MutableMonPtr(tslot);
        if (tp && tp->hp > 0 && (mv.type == "fire" || mv.thawsTarget) && tp->status == Status::Freeze) {
            tp->status = Status::None;
            Event sc;
            sc.type = EventType::StatusCured;
            sc.side = tslot.side;
            sc.slot = tslot.slot;
            sc.status = Status::Freeze;
            sc.moveId = mv.id;
            Emit(sc);
        }
    }
    bool anyTargetAlive = false;
    for (const SlotRef& tslot : survivors) {
        BattlePokemon* tp = MutableMonPtr(tslot);
        if (tp && !tp->fainted) anyTargetAlive = true;
    }
    if ((hitsDone > 0 || subHits > 0) && !attEnd.fainted && anyTargetAlive && !mv.selfBoostBoosts.empty()) {
        ApplyBoosts(user, mv.selfBoostBoosts, mv.id, user);
    }
    if (winner < 0 && !attEnd.fainted && mv.drainNum > 0) {
        for (const HitRoll& hr : allRolls) {
            if (hr.actual <= 0) continue;
            if (attEnd.fainted) break;
            int heal = RoundRatio(static_cast<long long>(hr.actual) * mv.drainNum, mv.drainDen);
            if (heal <= 0) heal = 1;
            const BattlePokemon* defP = MonPtr(hr.target);
            if (defP && EffAbility(*defP) == "liquidooze") {
                // Liquid Ooze (onSourceTryHeal): dana al usuario con el heal base (sin Big Root).
                IndirectDamage(user, heal, "liquidooze");
                continue;
            }
            if (ItemActive(attEnd) && attEnd.itemId == "bigroot") heal = ModifyDamage(heal, 5324);
            if (heal > 0) {
                const int before = attEnd.hp;
                attEnd.hp += heal;
                if (attEnd.hp > attEnd.stats[StatHp]) attEnd.hp = attEnd.stats[StatHp];
                const int healed = attEnd.hp - before;
                if (healed > 0) {
                    Event h;
                    h.type = EventType::Drain;
                    h.side = side;
                    h.slot = slot;
                    h.moveId = mv.id;
                    h.value = healed;
                    Emit(h);
                }
            }
        }
    }
    if (winner < 0 && !attEnd.fainted && mv.recoilNum > 0 && EffAbility(attEnd) != "rockhead" && EffAbility(attEnd) != "magicguard") {
        int recoil = RoundRatio(static_cast<long long>(totalActual) * mv.recoilNum, mv.recoilDen);
        if (recoil < 1) recoil = 1;
        if (ItemActive(attEnd) && attEnd.itemId == "focusband") rng.Random(10);
        attEnd.hp -= recoil;
        if (attEnd.hp < 0) attEnd.hp = 0;
        Event rc;
        rc.type = EventType::Recoil;
        rc.side = side;
        rc.slot = slot;
        rc.moveId = mv.id;
        rc.value = recoil;
        Emit(rc);
        attEnd.hurtThisTurn = true;
        if (attEnd.hp == 0) {
            NoteFaint(side);
            attEnd.fainted = true;
            Event f;
            f.type = EventType::Faint;
            f.side = side;
            f.slot = slot;
            Emit(f);
            OnAnyFaint(side);
            CheckWinner();
        }
    }
    // M1k: Tera Blast Stellar y Z especificos con efecto tras golpear.
    if (winner < 0 && (hitsDone > 0 || subHits > 0)) {
        if (am.teraBlastStellarDrop && hitsDone > 0) {
            (void)rng.Random(100);
            up = MutableMonPtr(user);
            if (up && !up->fainted) {
                std::map<std::string, int> drop;
                drop["atk"] = -1;
                drop["spa"] = -1;
                ApplyBoosts(user, drop, mv.id, user);
            }
        }
        if (am.isSpecificZ && hitsDone > 0) {
            if (mv.id == "genesissupernova") SetTerrain(Terrain::Psychic, 5, side, mv.id);
            else if (mv.id == "splinteredstormshards") ClearTerrain(mv.id);
        }
    }
    if (winner < 0 && !attEnd.fainted) RunUpdate();
    if (winner < 0 && !attEnd.fainted) {
        // AfterMoveSecondary: Berserk / Anger Shell al cruzar <= maxPS/2 (dano total al objetivo en el movimiento).
        for (const SlotRef& tslot : survivors) {
            BattlePokemon* tp = MutableMonPtr(tslot);
            if (!tp) continue;
            if (!sheerForceMove && tp->hp > 0) {
                int dmgToTarget = 0;
                for (const HitRoll& ar : allRolls) {
                    if (ar.target == tslot) dmgToTarget += ar.actual;
                }
                if (dmgToTarget > 0 && (EffAbility(*tp) == "berserk" || EffAbility(*tp) == "angershell")) {
                    const int half = tp->stats[StatHp] / 2;
                    if (tp->hp <= half && tp->hp + dmgToTarget > half) {
                        std::map<std::string, int> b;
                        if (EffAbility(*tp) == "berserk") {
                            b["spa"] = 1;
                        } else {
                            b["atk"] = 1; b["spa"] = 1; b["spe"] = 1; b["def"] = -1; b["spd"] = -1;
                        }
                        ApplyBoosts(tslot, b, "", tslot);
                    }
                }
            }
            tp->healBerryBlock = false;
        }
        if (!sheerForceMove) {
            for (const SlotRef& tslot : survivors) {
                BattlePokemon* tp = MutableMonPtr(tslot);
                if (!tp || tp->fainted || tp->hp <= 0) continue;
                bool hitReal = false;
                for (const HitRoll& ar : allRolls) {
                    if (ar.target == tslot && !ar.hitSub) { hitReal = true; break; }
                }
                if (!hitReal) continue;
                if (!ItemActive(*tp) || OpponentUnnerve(tslot.side)) continue;
                if (tp->itemId == "keeberry" && mv.category == "Physical") {
                    if (mv.id == "present" && mv.healNum > 0) continue;
                    tp->itemId.clear();
                    if (EffAbility(*tp) == "unburden") tp->unburdenActive = true;
                    std::map<std::string, int> b;
                    b["def"] = 1;
                    ApplyBoosts(tslot, b, "keeberry", tslot);
                } else if (tp->itemId == "marangaberry" && mv.category == "Special") {
                    tp->itemId.clear();
                    if (EffAbility(*tp) == "unburden") tp->unburdenActive = true;
                    std::map<std::string, int> b;
                    b["spd"] = 1;
                    ApplyBoosts(tslot, b, "marangaberry", tslot);
                }
            }
        }
    } else {
        for (const SlotRef& tslot : survivors) {
            BattlePokemon* tp = MutableMonPtr(tslot);
            if (tp) tp->healBerryBlock = false;
        }
    }
    if (hitsDone > 0 && !attEnd.fainted && ItemActive(attEnd) && attEnd.itemId == "shellbell" &&
        totalActual > 0 && !sheerForceMove) {
        int heal = totalActual / 8;
        if (heal < 1) heal = 1;
        HealMon(user, heal, "shellbell");
    }
    if ((hitsDone > 0 || subHits > 0) && !attEnd.fainted && ItemActive(attEnd) && attEnd.itemId == "throatspray" &&
        mv.sound && !sheerForceMove) {
        ConsumeUseItem(user, "throatspray", data.items.at("throatspray").boosts);
    }
    if ((hitsDone > 0 || subHits > 0) && !sheerForceMove) ApplyLifeOrbRecoil(user);
    CheckWinner();
    SetEmitContext(SlotRef{-1, -1}, SlotRef{-1, -1});
}

// Phazing (forceSwitch): al final de la accion, Showdown runAction recorre los activos con forceSwitchFlag y hace
// dragIn (elige uniformemente entre los vivos de la banca con Random(n) -> sample) aunque el usuario del movimiento
// haya caido despues de marcar el flag (p. ej. Casco Dentado). Si el combate ya se decidio no se arrastra.
void Battle::ResolveForceSwitches() {
    if (winner >= 0) return;
    for (const SlotRef& s : ActiveSlots(true)) {
        BattlePokemon* p = MutableMonPtr(s);
        if (!p || !p->forceSwitchFlag) continue;
        p->forceSwitchFlag = false;
        if (!p->fainted && p->hp > 0) DragInSlot(s);
    }
}

void Battle::DragIn(int side) {
    if (side >= 0 && side <= 1) DragInSlot(SlotRef{side, 0});
}

void Battle::DragInSlot(SlotRef s) {
    if (winner >= 0 || !s.Valid() || s.slot >= activePerHalf) return;
    BattlePokemon* tp = MutableMonPtr(s);
    if (!tp || tp->fainted || tp->hp <= 0) return;
    std::vector<int> bench;
    for (int i = 0; i < static_cast<int>(team[s.side].size()); ++i) {
        if (!team[s.side][i].fainted && SlotOfTeamIndex(s.side, i) < 0) bench.push_back(i);
    }
    if (bench.empty()) return;
    // Showdown getRandomSwitchable -> sample(canSwitchIn): random(n) aunque solo haya un candidato.
    const int idx = bench[static_cast<size_t>(rng.Random(static_cast<int>(bench.size())))];
    // switchIn(pokemon, pos, null, isDrag=true): sin BeforeSwitchOut, limpia volatiles, |drag|, y runSwitch inmediato
    // (slotCondition + trampas + habilidad de entrada + semilla + Update). Cancela la accion pendiente del arrastrado.
    SwitchInSlot(s.side, s.slot, idx, true, true, true, "drag", "");
    pendingMove[s.side][s.slot] = false;
    pendingMoveIdx[s.side][s.slot] = -1;
}
void Battle::Step() {
    if (winner >= 0 || !BothChosen()) return;
    events.clear();
    if (format != cc::Format::Singles) { StepMulti(); return; }

    // --- Reanudacion de un pivote a mitad de turno (Chilly Reception / Z-Parting Shot, U-turn, Volt Switch, Flip
    // Turn, Parting Shot, Teleport, Baton Pass, Shed Tail, Revival Blessing): el bando que pivota ya eligio cambio
    // con ChooseSwitch. Se introduce al nuevo activo (trampas, habilidad, semilla, healreplacement, Update) o se
    // revive al debilitado elegido (Revival Blessing), se resuelven los movimientos rivales pendientes (con su
    // ActiveMove) y se cierra el turno. ---
    if (pivotPending) {
        const int ps = pivotSide;
        if (ps < 0 || ps > 1 || chosen[ps][0].kind != ChoiceKind::Switch ||
            !IsValidSwitchChoiceSlot(ps, 0, chosen[ps][0].index, true)) return;
        const int to = chosen[pivotSide][0].index;
        chosen[0][0] = Choice{};
        chosen[1][0] = Choice{};
        pendingGimmick[0][0] = GimmickChoice{};
        pendingGimmick[1][0] = GimmickChoice{};
        pivotPending = false;
        pivotSide = -1;
        const std::string kind = pivotKind;
        const std::string moveId = pivotMoveId;
        pivotKind.clear();
        pivotMoveId.clear();
        std::vector<PendingMove> remaining = pivotRemaining;
        pivotRemaining.clear();
        if (kind == "revival") {
            // Accion revivalblessing (Showdown order 6): revive al debilitado elegido con floor(maxPS/2), sin cambio
            // de activo (no hay |switch|); el turno continua con las acciones pendientes y el residual.
            BattlePokemon& rev = team[ps][to];
            rev.fainted = false;
            rev.status = Status::None;
            rev.statusCounter = 0;
            rev.hp = rev.stats[StatHp] / 2;
            if (rev.hp < 1) rev.hp = 1;
            Event h;
            h.type = EventType::Heal;
            h.side = ps;
            h.moveId = "revivalblessing";
            h.text = rev.speciesId;
            h.value = rev.hp;
            Emit(h);
        } else {
            // M1l-e: Baton Pass ("copyvolatile") y Shed Tail ("shedtail") copian volatiles al entrante en SwitchIn.
            const std::string copyKind = (kind == "copyvolatile" || kind == "shedtail") ? kind : "";
            SwitchIn(ps, to, true, true, true, moveId, copyKind);
        }
        for (size_t i = 0; i < remaining.size(); ++i) {
            if (winner >= 0) break;
            const int s = remaining[i].side;
            const int idx = remaining[i].index;
            if (team[s][active[s][0]].fainted || !pendingMove[s][0] || pendingMoveIdx[s][0] != idx) {
                pendingMove[s][0] = false;
                pendingMoveIdx[s][0] = -1;
                continue;
            }
            queueWillAct = (i + 1 < remaining.size()); // queue.willAct() para Mat Block
            pendingMoveIdx[s][0] = idx;
            actionSelfSwitch = false;
            ResolveAction(s, idx, remaining[i].am);
            pendingMove[s][0] = false;
            pendingMoveIdx[s][0] = -1;
            // selfdestruct: "always" puede debilitar al usuario en un camino de fallo (inmunidad/miss) sin pasar por
            // el CheckWinner del dano: se evalua el ganador tras la accion.
            if (winner < 0 && (team[0][active[0][0]].fainted || team[1][active[1][0]].fainted)) CheckWinner();
            // AfterMove (White/Mirror Herb), drag de phazing (si lo hubo) y eachEvent("Update") tras cada accion.
            if (winner < 0) {
                ApplyAfterMoveItems();
                ResolveForceSwitches();
                if (winner < 0) RunUpdate();
            }
            if (winner < 0 && actionSelfSwitch && !team[s][active[s][0]].fainted &&
                (actionSelfSwitchKind == "revival" || AnyAliveBench(s))) {
                pivotPending = true;
                pivotSide = s;
                pivotKind = actionSelfSwitchKind;
                pivotMoveId = actionSelfSwitchMoveId;
                pivotRemaining.assign(remaining.begin() + static_cast<long>(i) + 1, remaining.end());
                return;
            }
        }
        FinishTurn();
        return;
    }

    // --- Paso de reemplazo: solo cambian los bandos con el activo debilitado; no es turno ni gasta tiradas.
    // Se consumen las elecciones de AMBOS bandos: la del bando que no reemplaza no debe sobrevivir al paso. ---
    if (NeedsReplacement(0) || NeedsReplacement(1)) {
        const Choice c[2] = {chosen[0][0], chosen[1][0]};
        chosen[0][0] = Choice{};
        chosen[1][0] = Choice{};
        pendingGimmick[0][0] = GimmickChoice{};
        pendingGimmick[1][0] = GimmickChoice{};
        pendingMove[0][0] = pendingMove[1][0] = false;
        pendingMoveIdx[0][0] = pendingMoveIdx[1][0] = -1;
        // Primero cambian todos los reemplazos (sin trampas ni habilidades) y despues se procesan trampas + habilidad
        // de entrada de cada reemplazo en orden de la velocidad que tenian ANTES de las trampas (Showdown: switchIn
        // inserta runSwitch y updateSpeed se calcula antes de aplicar Sticky Web; fieldEvent("SwitchIn") ordena los
        // handlers por esa velocidad: trampas (subOrder 4) y luego habilidad (subOrder 7) de cada switcher).
        std::vector<int> entered;
        int preSpeed[2] = {0, 0};
        for (int s = 0; s < 2; ++s) {
            if (winner >= 0) break;
            if (NeedsReplacement(s)) {
                preSpeed[s] = EffectiveSpeed(data, team[s][c[s].index], EffectiveWeather());
                SwitchIn(s, c[s].index, false, false, false);
                // En Showdown el reemplazo ocurre antes del endTurn, que limpia newlySwitched e incrementa
                // activeTurns: en su primer turno de movimiento el entrante tiene activeTurns == 1 (revision M1l-b).
                team[s][active[s][0]].newlySwitched = false;
                team[s][active[s][0]].activeTurns = 1;
                entered.push_back(s);
            }
        }
        if (entered.size() == 2) {
            const int sp0 = preSpeed[entered[0]];
            const int sp1 = preSpeed[entered[1]];
            if (sp1 > sp0) std::swap(entered[0], entered[1]);
        }
        // slotConditions onSwitchIn (healreplacement M1k + Healing Wish/Lunar Dance M1l-c) en orden de insercion,
        // antes de trampas/Primal/habilidad/semilla.
        for (int s : entered) {
            if (winner >= 0) break;
            ApplyEntrySlotCondition(s);
        }
        for (int s : entered) {
            if (winner >= 0) break;
            ApplyEntryHazards(s);
            if (winner >= 0) break;
            RunPrimalIfAny(s); // M1k: Primal Reversion automatica al entrar (despues de trampas)
            if (winner >= 0) break;
            ApplyEntryAbility(s); // si cayo por trampas no dispara habilidad (fainted)
        }
        // Semillas (onStart prioridad -1) tras TODAS las trampas y habilidades de los switchers, por su orden.
        for (int s : entered) {
            if (winner >= 0) break;
            ApplyEntrySeed(s);
        }
        // eachEvent("Update") tras runSwitch: bayas despues del lote de trampas + habilidades.
        if (winner < 0) {
            ApplySwitchInItems();
            RunUpdate();
        }
        return;
    }

    const Choice c[2] = {chosen[0][0], chosen[1][0]};
    chosen[0][0] = Choice{};
    chosen[1][0] = Choice{};
    pendingGimmick[0][0] = GimmickChoice{};
    pendingGimmick[1][0] = GimmickChoice{};
    pendingMove[0][0] = pendingMove[1][0] = false;
    pendingMoveIdx[0][0] = pendingMoveIdx[1][0] = -1;
    turnMoveResult[0][0] = turnMoveResult[1][0] = 0;

    // FractionalPriority de Showdown (al construir la cola del turno, antes de cambios y movimientos), en orden de
    // prioridad de handlers: Stall (-0.1, prio 0) y Lagging Tail/Full Incense (-0.1, prio 0) -> Quick Draw (+0.1 con
    // Random(10)<3 en movimientos no Estado, prio -1) -> Quick Claw (Random(5)==0 si la prioridad actual <= 0,
    // prio -2) y Custap Berry (hp <= maxPS/4, se come y +0.1 si la prioridad actual <= 0; Unnerve lo bloquea).
    // Cada handler sustituye el valor fraccional (no se suman). Klutz anula los objetos (sin tiradas).
    int frac[2] = {0, 0}; // decimas de prioridad (+1 = +0.1, -1 = -0.1)
    for (int s = 0; s < 2; ++s) {
        if (c[s].kind != ChoiceKind::Move || !IsValidMoveChoice(s, c[s].index)) continue;
        BattlePokemon& p = team[s][active[s][0]];
        if (p.fainted) continue;
        int f = 0;
        if (EffAbility(p) == "stall") f = -1;
        if (ItemActive(p) && (p.itemId == "laggingtail" || p.itemId == "fullincense")) f = -1;
        if (EffAbility(p) == "quickdraw") {
            const MoveData& mvd = data.Move(p.moveIds[c[s].index]);
            if (mvd.category != "Status" && rng.Random(10) < 3) f = 1;
        }
        if (ItemActive(p)) {
            if (p.itemId == "quickclaw") {
                if (f <= 0 && rng.Random(5) == 0) f = 1;
            } else if (p.itemId == "custapberry") {
                if (f <= 0 && p.hp <= p.stats[StatHp] / 4 && !OpponentUnnerve(s)) {
                    p.itemId.clear();
                    if (EffAbility(p) == "unburden") p.unburdenActive = true;
                    f = 1;
                }
            }
        }
        frac[s] = f;
    }

    // beforeTurnCallback de Counter/Mirror Coat (beforeTurnMove, orden 5 de Showdown): arma su volatil al inicio del
    // turno, antes de cambios y movimientos, aunque el usuario luego duerma/paralice/no llegue a atacar. Dura 1 turno.
    for (int s = 0; s < 2; ++s) {
        if (c[s].kind != ChoiceKind::Move || !IsValidMoveChoice(s, c[s].index)) continue;
        BattlePokemon& p = team[s][active[s][0]];
        if (p.fainted) continue;
        // Showdown: beforeTurnCallback no corre si la accion es Z-move o Max move (la ranura usa otro movimiento activo).
        if (c[s].zmove) continue;
        if (c[s].dynamax || p.dynamaxed) {
            if (GetMaxMove(s, c[s].index, 0).valid) continue;
        }
        const std::string& mid = p.moveIds[c[s].index];
        if (mid == "counter") {
            p.counterArmed = true;
            p.counterDamage = 0;
            p.counterHasTarget = false;
        } else if (mid == "mirrorcoat") {
            p.mirrorCoatArmed = true;
            p.mirrorCoatDamage = 0;
            p.mirrorCoatHasTarget = false;
        }
    }

    // --- Fase 1: cambios voluntarios (siempre antes que las gimmicks y los movimientos) ---
    struct Swap {
        int side;
        int teamIndex;
        int speed;
    };
    std::vector<Swap> swaps;
    for (int s = 0; s < 2; ++s) {
        if (c[s].kind == ChoiceKind::Switch && IsValidSwitchChoice(s, c[s].index, true)) {
            swaps.push_back({s, c[s].index, EffectiveSpeed(data, Get(s), EffectiveWeather())});
        }
    }
    if (swaps.size() == 2) {
        const bool swap = swaps[1].speed > swaps[0].speed ||
                          (swaps[1].speed == swaps[0].speed && rng.Random(2) == 1);
        if (swap) std::swap(swaps[0], swaps[1]);
    }
    for (const Swap& sw : swaps) {
        if (winner >= 0) break;
        // BeforeSwitchOut (gen >= 5): eachEvent("Update") antes de sacar al activo.
        RunUpdate();
        SwitchIn(sw.side, sw.teamIndex, true, true, false);
    }
    // onAnySwitchIn + eachEvent("Update") de Showdown tras runSwitch (trampas + habilidades) solo si hubo cambios.
    if (!swaps.empty() && winner < 0) {
        ApplySwitchInItems();
        RunUpdate();
    }

    // --- Fase 1.5 (M1k): gimmicks en orden de accion de Showdown: Mega/Ultra 104 -> Dynamax 105 -> Tera 106.
    // Entre gimmicks del mismo order se ordena por velocidad actual (para Mega, la pre-Mega); empate: Random(2) (1 -> bando 1).
    // Los cambios (103) ya ocurrieron; los movimientos son order 200 y se ordenan despues con la velocidad post-Mega. ---
    struct GimAct {
        int order;
        int side;
        int speed;
    };
    std::vector<GimAct> gacts;
    for (int s = 0; s < 2; ++s) {
        if (winner >= 0) break;
        if (c[s].kind != ChoiceKind::Move) continue;
        if (team[s].empty() || team[s][active[s][0]].fainted) continue;
        const BattlePokemon& p = team[s][active[s][0]];
        if (c[s].mega && CanMegaEvolve(s, 0)) {
            gacts.push_back({104, s, EffectiveSpeed(data, p, EffectiveWeather())});
        } else if (c[s].dynamax && CanDynamax(s, 0)) {
            gacts.push_back({105, s, EffectiveSpeed(data, p, EffectiveWeather())});
        } else if (c[s].tera && CanTerastallize(s, 0)) {
            gacts.push_back({106, s, EffectiveSpeed(data, p, EffectiveWeather())});
        }
    }
    if (gacts.size() == 2) {
        bool swap = false;
        if (gacts[1].order != gacts[0].order) swap = gacts[1].order < gacts[0].order;
        else if (gacts[1].speed != gacts[0].speed) swap = gacts[1].speed > gacts[0].speed;
        else if (rng.Random(2) == 1) swap = true;
        if (swap) std::swap(gacts[0], gacts[1]);
    }
    for (const GimAct& ga : gacts) {
        if (winner >= 0) break;
        if (ga.order == 104) RunMegaOrUltra(ga.side);
        else if (ga.order == 105) StartDynamax(ga.side);
        else if (ga.order == 106) RunTerastallize(ga.side, c[ga.side].teraType);
    }

    // --- M1l-e: priorityChargeMove (Showdown order 107, despues de Mega/Dynamax/Tera 104-106 y antes de los
    // movimientos 200): Focus Punch y Chilly Reception anaden su volatil al inicio del turno (tambien si luego
    // duermen/paralizan), por velocidad. Focus Punch emite -singleturn (Prepare text="focuspunch"); Chilly Reception
    // marca chillyPrepare para emitir -prepare [premajor] en su BeforeMove. Si el movimiento elegido se convierte en
    // Z/Max (Dynamax declarado o activo; Z declarado) no hay priorityCharge (Showdown: action.maxMove/zmove).
    // Beak Blast/Shell Trap (priorityCharge) no modelados. ---
    int chargeOrder[2] = {0, 1};
    int chargeCount = 0;
    for (int s = 0; s < 2; ++s) {
        if (c[s].kind != ChoiceKind::Move || !IsValidChoice(s, c[s])) continue;
        const BattlePokemon& p = team[s][active[s][0]];
        if (p.fainted) continue;
        const bool willBeMax = p.dynamaxed || c[s].dynamax;
        const bool willBeZ = c[s].zmove;
        if (willBeMax || willBeZ) continue;
        const MoveData& chmv = data.Move(p.moveIds[c[s].index]);
        if (!chmv.priorityCharge) continue;
        chargeOrder[chargeCount++] = s;
    }
    if (chargeCount == 2) {
        const int sp0 = EffectiveSpeed(data, Get(chargeOrder[0]), EffectiveWeather());
        const int sp1 = EffectiveSpeed(data, Get(chargeOrder[1]), EffectiveWeather());
        if (sp1 > sp0) std::swap(chargeOrder[0], chargeOrder[1]);
    }
    for (int ci = 0; ci < chargeCount; ++ci) {
        const int s = chargeOrder[ci];
        BattlePokemon& p = team[s][active[s][0]];
        const std::string& mid = p.moveIds[c[s].index];
        if (mid == "focuspunch") {
            p.focusPunch = true;
            p.focusPunchLost = false;
            Event e;
            e.type = EventType::Prepare;
            e.side = s;
            e.moveId = mid;
            e.text = "focuspunch";
            e.value = 1;
            Emit(e);
        } else if (mid == "chillyreception") {
            p.chillyPrepare = true;
        }
    }

    // --- Fase 2: movimientos por prioridad de accion (Z/Max/Tera) y velocidad post-gimmick ---
    // (empate: Random(2), 1 -> actua primero el bando 1)
    ActiveMove ams[2];
    int prio[2] = {-99, -99};
    int speed[2] = {-1, -1};
    bool acts[2] = {false, false};
    for (int s = 0; s < 2; ++s) {
        if (winner >= 0) break;
        if (c[s].kind != ChoiceKind::Move) continue;
        if (team[s].empty() || team[s][active[s][0]].fainted) continue;
        acts[s] = true;
        pendingMove[s][0] = true; // aun tiene su movimiento por resolver (queue.willMove)
        pendingMoveIdx[s][0] = c[s].index;
        ams[s] = BuildActiveMove(s, c[s], c[s].index);
        prio[s] = ams[s].actionPriority;
        speed[s] = EffectiveSpeed(data, team[s][active[s][0]], EffectiveWeather());
    }
    int order[2] = {0, 1};
    int n = 0;
    if (acts[0]) order[n++] = 0;
    if (acts[1]) order[n++] = 1;
    if (n == 2) {
        const int a = order[0];
        const int b = order[1];
        bool swap = false;
        const int adjA = prio[a] * 10 + frac[a];
        const int adjB = prio[b] * 10 + frac[b];
        if (adjB > adjA) swap = true;
        else if (adjB == adjA) {
            if (speed[b] > speed[a]) swap = true;
            else if (speed[b] == speed[a] && rng.Random(2) == 1) swap = true;
        }
        if (swap) std::swap(order[0], order[1]);
    }
    for (int k = 0; k < n; ++k) {
        if (winner >= 0) break;
        const int s = order[k];
        // M1l-e: la accion pudo quedar cancelada al arrastrar (phazing) al activo de ese bando (Showdown cancelAction).
        if (!pendingMove[s][0] || pendingMoveIdx[s][0] != c[s].index || team[s][active[s][0]].fainted) {
            pendingMove[s][0] = false;
            pendingMoveIdx[s][0] = -1;
            continue;
        }
        queueWillAct = (k + 1 < n); // M1l-e: queue.willAct() para Mat Block (acciones restantes tras esta)
        actionSelfSwitch = false;
        ResolveAction(s, c[s].index, ams[s]);
        pendingMove[s][0] = false;
        pendingMoveIdx[s][0] = -1;
        // selfdestruct: "always" puede debilitar al usuario en un camino de fallo (inmunidad/miss) sin pasar por
        // el CheckWinner del dano: se evalua el ganador tras la accion.
        if (winner < 0 && (team[0][active[0][0]].fainted || team[1][active[1][0]].fainted)) CheckWinner();
        // AfterMove (White/Mirror Herb), drag de phazing (M1l-e: forceSwitchFlag) y eachEvent("Update") tras cada accion.
        if (winner < 0) {
            ApplyAfterMoveItems();
            ResolveForceSwitches();
            if (winner < 0) RunUpdate();
        }
        if (winner < 0 && actionSelfSwitch && !team[s][active[s][0]].fainted &&
            (actionSelfSwitchKind == "revival" || AnyAliveBench(s))) {
            // Autoconmutacion (selfSwitch): se pausa el turno y se pide cambio solo al bando que pivota; los
            // movimientos rivales pendientes conservan su ActiveMove. Revival Blessing no exige banca viva: pide un
            // debilitado.
            pivotPending = true;
            pivotSide = s;
            pivotKind = actionSelfSwitchKind;
            pivotMoveId = actionSelfSwitchMoveId;
            pivotRemaining.clear();
            for (int j = k + 1; j < n; ++j) {
                PendingMove pm;
                pm.side = order[j];
                pm.index = c[order[j]].index;
                pm.am = ams[order[j]];
                pivotRemaining.push_back(pm);
            }
            return;
        }
    }

    FinishTurn();
}



} // namespace cc
