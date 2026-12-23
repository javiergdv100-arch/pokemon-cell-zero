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
        // Ruin (onAnyModifyAtk/SpA): el portador de Tablets/Vessel reduce la stat del rival, nunca la propia.
        // ctx.ignoreAbility (M1k) ignora la habilidad del defensor.
        if (!ctx.ignoreAbility && physical && abD == "tabletsofruin" && abA != "tabletsofruin") add(0, defSpeed, 3072);
        if (!ctx.ignoreAbility && !physical && abD == "vesselofruin" && abA != "vesselofruin") add(0, defSpeed, 3072);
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
        if (physical && abA == "swordofruin" && abD != "swordofruin") mods.push_back({0, attSpeed, 3072});
        if (!physical && abA == "beadsofruin" && abD != "beadsofruin") mods.push_back({0, attSpeed, 3072});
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
        const bool onAtt = (move.type == "dark") ? (abA == "darkaura") : (abA == "fairyaura");
        const bool onDef = !ctx.ignoreAbility && ((move.type == "dark") ? (abD == "darkaura") : (abD == "fairyaura"));
        if (onAtt || onDef) {
            const bool broken = (abA == "aurabreak") || (!ctx.ignoreAbility && abD == "aurabreak");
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
    // Atacante: habilidades (subOrden Ability 7): Tinted Lens, Neuroforce, Sniper.
    int attAbilityMod = 4096;
    if (EffAbility(attacker) == "tintedlens" && typeEff < 1.0) attAbilityMod = 8192;
    if (EffAbility(attacker) == "neuroforce" && typeEff > 1.0) attAbilityMod = 5120;
    if (EffAbility(attacker) == "sniper" && crit) attAbilityMod = 6144;
    if (attAbilityMod != 4096) mods.push_back({attSpeed, 7, seq++, attAbilityMod});
    // Defensor: baya de resistencia (subOrden Item 8). Se consume dentro del calculo de dano (solo con dano real).
    // M1a revision: si el golpe lo absorbe el sustituto no se aplica ni se consume (Showdown: !target.volatiles
    // ['substitute'] en las 18 bayas y Chilan); con bypasssub el golpe va al Pokemon real y si aplica. Klutz anula.
    if (!ctx.hitSubstitute && ItemActive(defender)) {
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

void Battle::Start() {
    for (int s = 0; s < 2; ++s) {
        for (BattlePokemon& p : team[s]) InitBattlePokemon(data, p);
        partyOrder[s].resize(team[s].size());
        for (int i = 0; i < static_cast<int>(team[s].size()); ++i) partyOrder[s][i] = i;
        active[s] = 0;
        for (int i = 0; i < static_cast<int>(team[s].size()); ++i) {
            if (!team[s][i].fainted) {
                active[s] = i;
                break;
            }
        }
        for (int i = 0; i < static_cast<int>(partyOrder[s].size()); ++i) {
            if (partyOrder[s][i] == active[s]) {
                if (i != 0) std::swap(partyOrder[s][0], partyOrder[s][i]);
                break;
            }
        }
        // Showdown: los activos iniciales entran con activeTurns = 1 (no 0 como un cambio durante el turno); M1l-f lo usa en Octolock.
        if (!team[s][active[s]].fainted) team[s][active[s]].activeTurns = 1;
        chosen[s] = Choice{};
        pendingGimmick[s] = GimmickChoice{};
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
    actionSelfSwitchKind.clear();
    actionSelfSwitchMoveId.clear();
    pivotPending = false;
    pivotSide = -1;
    pivotKind.clear();
    pivotMoveId.clear();
    pivotRemaining.clear();
    for (int s = 0; s < 2; ++s) {
        wishSlot[s] = WishSlot{};
        healingWishSlot[s] = false;
        lunarDanceSlot[s] = false;
        slotConditionOrder[s].clear();
    }
    pendingMove[0] = pendingMove[1] = false;
    pendingMoveIdx[0] = pendingMoveIdx[1] = -1;
    queueWillAct = true;
    turnMoveResult[0] = turnMoveResult[1] = 0;
    // M1l-f: Fairy Lock y faints por turno
    fairyLockTurns = 0;
    faintedThisTurn[0] = faintedThisTurn[1] = false;
    faintedLastTurn[0] = faintedLastTurn[1] = false;
    // Habilidades de entrada (clima, terreno e Intimidate) en los iniciales, en orden de velocidad (como runSwitch de
    // Showdown): con dos climas/terrenos de lider el mas lento sustituye al mas rapido. SetTerrain dispara
    // TerrainChange y consume las semillas de los activos que coincidan.
    int order[2] = {0, 1};
    if (EffectiveSpeed(data, Get(1), EffectiveWeather()) > EffectiveSpeed(data, Get(0), EffectiveWeather())) std::swap(order[0], order[1]);
    for (int s : order) {
        RunPrimalIfAny(s); // M1k: Primal Reversion automatica tambien para los activos iniciales (Red/Blue Orb)
        ApplyEntryAbility(s);
    }
    // onStart de semillas (prioridad -1) de los iniciales; TerrainChange ya las consume si un lider puso su terreno.
    for (int s : order) ApplyEntrySeed(s);
    // onAnySwitchIn (White Herb -2, Mirror Herb -3) y cadaEvent("Update") tras el lote de entrada inicial.
    ApplySwitchInItems();
    RunUpdate();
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
bool Battle::IsTrapped(int side) const {
    if (side < 0 || side > 1 || team[side].empty()) return false;
    const BattlePokemon& p = team[side][active[side]];
    if (p.fainted) return false;
    if (HasCurrentType(data, p, "ghost")) return false;
    // Trampa parcial (M1l-b): fuente activa/viva y con activeTurns > 0.
    if (p.partialTrapTurns > 0) {
        const int ss = p.partialTrapSourceSide;
        const int st = p.partialTrapSourceTeam;
        if (ss >= 0 && ss <= 1 && st >= 0 && st < static_cast<int>(team[ss].size())) {
            const BattlePokemon& src = team[ss][st];
            if (active[ss] == st && !src.fainted && src.hp > 0 && src.activeTurns > 0) return true;
        }
    }
    // Volatil "trapped" persistente (M1l-f): el trapper debe seguir activo y vivo (al salir se libera el volatil).
    if (!p.boundTrapMove.empty()) {
        const int ss = p.boundTrapSourceSide;
        const int st = p.boundTrapSourceTeam;
        if (ss >= 0 && ss <= 1 && st >= 0 && st < static_cast<int>(team[ss].size()) && active[ss] == st) {
            const BattlePokemon& src = team[ss][st];
            if (!src.fainted && src.hp > 0) return true;
        }
    }
    // Octolock: onTrapPokemon solo si la fuente sigue activa (isActive) y viva.
    if (!p.octolockMove.empty()) {
        const int ss = p.octolockSourceSide;
        const int st = p.octolockSourceTeam;
        if (ss >= 0 && ss <= 1 && st >= 0 && st < static_cast<int>(team[ss].size()) && active[ss] == st &&
            !team[ss][st].fainted && team[ss][st].hp > 0) {
            return true;
        }
    }
    if (p.noRetreat) return true;        // volatil noretreat: onTrapPokemon tryTrap()
    if (fairyLockTurns > 0) return true; // pseudoWeather fairylock: onTrapPokemon tryTrap() a todos los activos
    return false;
}

bool Battle::IsSeeded(int side) const {
    return side >= 0 && side <= 1 && !team[side].empty() && team[side][active[side]].leechSeed;
}

bool Battle::IsCursed(int side) const {
    return side >= 0 && side <= 1 && !team[side].empty() && team[side][active[side]].cursed;
}

int Battle::PartialTrapTurns(int side) const {
    return (side >= 0 && side <= 1 && !team[side].empty()) ? team[side][active[side]].partialTrapTurns : 0;
}

std::string Battle::PartialTrapMove(int side) const {
    return (side >= 0 && side <= 1 && !team[side].empty()) ? team[side][active[side]].partialTrapMove : std::string();
}

bool Battle::IsTaunted(int side) const { return TauntTurns(side) > 0; }

int Battle::TauntTurns(int side) const {
    return (side >= 0 && side <= 1 && !team[side].empty()) ? team[side][active[side]].tauntTurns : 0;
}

bool Battle::IsEncored(int side) const { return EncoreTurns(side) > 0; }

int Battle::EncoreTurns(int side) const {
    return (side >= 0 && side <= 1 && !team[side].empty()) ? team[side][active[side]].encoreTurns : 0;
}

std::string Battle::EncoredMove(int side) const {
    return (side >= 0 && side <= 1 && !team[side].empty()) ? team[side][active[side]].encoreMoveId : std::string();
}

bool Battle::IsDisabled(int side) const { return DisableTurns(side) > 0; }

int Battle::DisableTurns(int side) const {
    return (side >= 0 && side <= 1 && !team[side].empty()) ? team[side][active[side]].disableTurns : 0;
}

std::string Battle::DisabledMove(int side) const {
    return (side >= 0 && side <= 1 && !team[side].empty()) ? team[side][active[side]].disableMoveId : std::string();
}

bool Battle::HasTorment(int side) const {
    return side >= 0 && side <= 1 && !team[side].empty() && team[side][active[side]].torment;
}

bool Battle::HasImprison(int side) const {
    return side >= 0 && side <= 1 && !team[side].empty() && team[side][active[side]].imprison;
}

int Battle::PerishTurns(int side) const {
    return (side >= 0 && side <= 1 && !team[side].empty()) ? team[side][active[side]].perishTurns : 0;
}

int Battle::YawnTurns(int side) const {
    return (side >= 0 && side <= 1 && !team[side].empty()) ? team[side][active[side]].yawnTurns : 0;
}

bool Battle::HasDestinyBond(int side) const {
    return side >= 0 && side <= 1 && !team[side].empty() && team[side][active[side]].destinyBond;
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
    if (side < 0 || side > 1 || slot != 0 || team[side].empty()) return false;
    const BattlePokemon& p = team[side][active[side]];
    if (p.fainted || megaUsed[side] || dynamaxUsed[side]) return false;
    if (p.megad || p.primal || p.dynamaxed || p.terastallized) return false;
    return !p.megaFormId.empty();
}

bool Battle::CanUltraBurst(int side, int slot) const {
    if (side < 0 || side > 1 || slot != 0 || team[side].empty()) return false;
    const BattlePokemon& p = team[side][active[side]];
    if (p.fainted || megaUsed[side] || dynamaxUsed[side]) return false;
    if (p.megad || p.primal || p.dynamaxed || p.terastallized) return false;
    return p.megaFormId == "necrozmaultra";
}

bool Battle::CanTerastallize(int side, int slot) const {
    if (side < 0 || side > 1 || slot != 0 || team[side].empty()) return false;
    const BattlePokemon& p = team[side][active[side]];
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
    if (side < 0 || side > 1 || slot != 0 || team[side].empty()) return false;
    const BattlePokemon& p = team[side][active[side]];
    if (!p.gigantamaxFactor) return false;
    return !data.Species(p.speciesId).canGigantamax.empty();
}

ZMoveInfo Battle::GetZMove(int side, int moveIndex, int slot) const {
    ZMoveInfo info;
    if (side < 0 || side > 1 || slot != 0 || team[side].empty()) return info;
    const BattlePokemon& p = team[side][active[side]];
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
    if (side < 0 || side > 1 || slot != 0 || team[side].empty()) return info;
    const BattlePokemon& p = team[side][active[side]];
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
    if (side < 0 || side > 1 || slot != 0 || team[side].empty()) return false;
    const BattlePokemon& p = team[side][active[side]];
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
    pendingGimmick[side] = GimmickChoice{};
    if (chosen[side].kind == ChoiceKind::Move) {
        chosen[side].mega = chosen[side].zmove = chosen[side].tera = chosen[side].dynamax = false;
        chosen[side].teraType.clear();
    }
}

bool Battle::SetMegaChoice(int side, bool on) {
    if (side < 0 || side > 1) return false;
    if (!on) {
        pendingGimmick[side].mega = false;
        if (chosen[side].kind == ChoiceKind::Move) chosen[side].mega = false;
        return true;
    }
    if (!CanMegaEvolve(side, 0)) return false;
    ClearGimmickChoices(side);
    pendingGimmick[side].mega = true;
    if (chosen[side].kind == ChoiceKind::Move) {
        chosen[side].mega = true;
        chosen[side].teraType.clear();
    }
    return true;
}

bool Battle::SetZMoveChoice(int side, bool on) {
    if (side < 0 || side > 1) return false;
    if (!on) {
        pendingGimmick[side].zmove = false;
        if (chosen[side].kind == ChoiceKind::Move) chosen[side].zmove = false;
        return true;
    }
    if (!HasAnyZMove(side, 0)) return false;
    ClearGimmickChoices(side);
    pendingGimmick[side].zmove = true;
    if (chosen[side].kind == ChoiceKind::Move) chosen[side].zmove = true;
    return true;
}

bool Battle::SetTeraChoice(int side, const std::string& typeId) {
    if (side < 0 || side > 1) return false;
    std::string t = ToLowerLocal(typeId);
    if (!t.empty() && !IsValidTeraType(t)) return false;
    if (!CanTerastallize(side, 0)) return false;
    ClearGimmickChoices(side);
    pendingGimmick[side].tera = true;
    pendingGimmick[side].teraType = t;
    if (chosen[side].kind == ChoiceKind::Move) {
        chosen[side].tera = true;
        chosen[side].teraType = t;
    }
    return true;
}

bool Battle::SetDynamaxChoice(int side, bool on) {
    if (side < 0 || side > 1) return false;
    if (!on) {
        pendingGimmick[side].dynamax = false;
        if (chosen[side].kind == ChoiceKind::Move) chosen[side].dynamax = false;
        return true;
    }
    if (!CanDynamax(side, 0)) return false;
    ClearGimmickChoices(side);
    pendingGimmick[side].dynamax = true;
    if (chosen[side].kind == ChoiceKind::Move) chosen[side].dynamax = true;
    return true;
}

bool Battle::IsValidMoveChoice(int side, int moveIndex) const {
    if (side < 0 || side > 1 || team[side].empty()) return false;
    const BattlePokemon& p = team[side][active[side]];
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
    // - Taunt: deshabilita movimientos de estado (salvo Me First).
    if (p.tauntTurns > 0 && mv.category == "Status" && mv.id != "mefirst") return false;
    // - Disable: deshabilita el movimiento deshabilitado.
    if (p.disableTurns > 0 && mv.id == p.disableMoveId) return false;
    // - Encore: deshabilita todos salvo el movimiento forzado.
    if (p.encoreTurns > 0 && !p.encoreMoveId.empty() && mv.id != p.encoreMoveId) return false;
    // - Torment: deshabilita lastMove (salvo Struggle); no tiene onBeforeMove (solo request).
    if (p.torment && !p.lastMoveId.empty() && p.lastMoveId != "struggle" && mv.id == p.lastMoveId) return false;
    // - Imprison del rival: deshabilita los movimientos que el usuario con Imprison conoce (salvo Struggle).
    const int foeSide = 1 - side;
    if (foeSide >= 0 && foeSide <= 1 && !team[foeSide].empty()) {
        const BattlePokemon& foeP = team[foeSide][active[foeSide]];
        if (foeP.imprison && !foeP.fainted && mv.id != "struggle") {
            for (const std::string& id : foeP.moveIds) {
                if (id == mv.id) return false;
            }
        }
    }
    return true;
}

std::string Battle::BindingMove(int side) const {
    if (side < 0 || side > 1 || team[side].empty()) return std::string();
    const BattlePokemon& p = team[side][active[side]];
    if (p.fainted || p.boundTrapMove.empty()) return std::string();
    if (HasCurrentType(data, p, "ghost")) return std::string();
    const int ss = p.boundTrapSourceSide;
    const int st = p.boundTrapSourceTeam;
    if (ss < 0 || ss > 1 || st < 0 || st >= static_cast<int>(team[ss].size()) || active[ss] != st) return std::string();
    const BattlePokemon& src = team[ss][st];
    if (src.fainted || src.hp <= 0) return std::string();
    return p.boundTrapMove;
}

bool Battle::IsValidSwitchChoice(int side, int teamIndex, bool forced) const {
    if (side < 0 || side > 1 || team[side].empty()) return false;
    if (teamIndex < 0 || teamIndex >= static_cast<int>(team[side].size())) return false;
    if (teamIndex == active[side]) return false;
    // M1l-e: Revival Blessing: el pivote pendiente exige elegir un Pokemon debilitado de la banca (no el activo).
    if (pivotPending && pivotKind == "revival" && pivotSide == side) return team[side][teamIndex].fainted;
    // M1l-b/M1l-f: un activo vivo atrapado no puede hacer cambio voluntario (Showdown chooseSwitch solo lo impide en
    // requestState "move"); reemplazos y pivotes forzados no se bloquean.
    if (!forced && IsTrapped(side)) return false;
    return !team[side][teamIndex].fainted;
}

bool Battle::IsValidChoice(int side, const Choice& c, bool forced) const {
    if (c.kind == ChoiceKind::Switch) return IsValidSwitchChoice(side, c.index, forced);
    if (c.kind != ChoiceKind::Move) return false;
    if (side < 0 || side > 1 || team[side].empty()) return false;
    const BattlePokemon& p = team[side][active[side]];
    if (p.fainted) return false;
    if (c.index < 0 || c.index >= 4 || p.moveIds[c.index].empty()) return false;
    if (c.zmove) {
        if (p.dynamaxed) return false;
        return GetZMove(side, c.index, 0).valid;
    }
    if (c.mega && !CanMegaEvolve(side, 0)) return false;
    if (c.tera && !CanTerastallize(side, 0)) return false;
    if (c.dynamax && !CanDynamax(side, 0)) return false;
    if (p.dynamaxed || c.dynamax) {
        // Durante Dynamax (o al declararlo) el movimiento elegido se convierte en Max/Max Guard:
        // se ignora el lock de Choice; Chaleco Asalto sigue prohibiendo Max Guard; pp del base > 0.
        if (p.moveIds[c.index] == "struggle") return true;
        return GetMaxMove(side, c.index, 0).valid;
    }
    return IsValidMoveChoice(side, c.index);
}

void Battle::ChooseMove(int side, int moveIndex) {
    if (side < 0 || side > 1) return;
    Choice c;
    c.kind = ChoiceKind::Move;
    c.index = moveIndex;
    c.mega = pendingGimmick[side].mega;
    c.zmove = pendingGimmick[side].zmove;
    c.tera = pendingGimmick[side].tera;
    c.dynamax = pendingGimmick[side].dynamax;
    c.teraType = pendingGimmick[side].teraType;
    chosen[side] = c;
}

void Battle::ChooseSwitch(int side, int teamIndex) {
    if (side < 0 || side > 1) return;
    chosen[side] = Choice{ChoiceKind::Switch, teamIndex};
    pendingGimmick[side] = GimmickChoice{}; // no se puede Mega/Tera/Dynamax al cambiar
}

bool Battle::HasChosen(int side) const {
    return side >= 0 && side <= 1 && chosen[side].kind != ChoiceKind::None;
}

bool Battle::BothChosen() const {
    if (winner >= 0) return false;
    if (pivotPending) {
        // Mientras hay un pivote pendiente SOLO vale un cambio (ChooseSwitch) valido del bando que pivota;
        // un ChooseMove no es un indice de equipo (evita reintroducir al mismo activo o salirse del vector).
        // Es un cambio forzado (requestState switch): trapped no lo bloquea.
        return pivotSide >= 0 && pivotSide <= 1 && chosen[pivotSide].kind == ChoiceKind::Switch &&
               IsValidSwitchChoice(pivotSide, chosen[pivotSide].index, true);
    }
    const bool anyNeed = NeedsReplacement(0) || NeedsReplacement(1);
    if (anyNeed) {
        // En un paso de reemplazo solo eligen los bandos que deben reemplazar (cambio forzado: trapped no bloquea).
        for (int s = 0; s < 2; ++s) {
            if (NeedsReplacement(s) && (chosen[s].kind != ChoiceKind::Switch || !IsValidChoice(s, chosen[s], true))) return false;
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

// Clima efectivo del campo: Air Lock / Cloud Nine (M1g3) suprimen los efectos del clima mientras un activo vivo
// con la habilidad este en el campo. El clima sigue existiendo y su duracion bajando (weather/weatherTurns).
Weather Battle::EffectiveWeather() const {
    for (int s = 0; s < 2; ++s) {
        const BattlePokemon& p = team[s][active[s]];
        if (!p.fainted && (EffAbility(p) == "airlock" || EffAbility(p) == "cloudnine")) return Weather::None;
    }
    return weather;
}

// Unnerve (M1g3): el rival activo vivo impide comer bayas al bando `side`.
bool Battle::OpponentUnnerve(int side) const {
    const int foe = 1 - side;
    const BattlePokemon& q = team[foe][active[foe]];
    return !q.fainted && q.hp > 0 && EffAbility(q) == "unnerve";
}

// onAnyFaint (Soul-Heart, prioridad 1): cada Pokemon activo vivo con la habilidad sube SpA +1 cuando cualquier
// Pokemon se debilita (incluido si el debilitado es su rival o un aliado).
void Battle::OnAnyFaint(int faintedSide) {
    (void)faintedSide;
    for (int s = 0; s < 2; ++s) {
        BattlePokemon& q = team[s][active[s]];
        if (q.fainted || q.hp <= 0) continue;
        if (EffAbility(q) == "soulheart") {
            std::map<std::string, int> b;
            b["spa"] = 1;
            ApplyBoosts(s, b, "", s);
        }
    }
}

// onSourceAfterFaint (Moxie, Chilling Neigh, Grim Neigh, Beast Boost): boost al que debilito con un movimiento.
// Showdown comprueba la victoria antes de AfterFaint: si el debilitamiento decide el combate no se aplica.
void Battle::OnSourceAfterFaint(int sourceSide) {
    if (winner >= 0 || sourceSide < 0 || sourceSide > 1) return;
    BattlePokemon& p = team[sourceSide][active[sourceSide]];
    if (p.fainted || p.hp <= 0) return;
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
    ApplyBoosts(sourceSide, b, "", sourceSide);
}

// Opportunist (onAnyAfterMove / onResidual orden 29): aplica los boosts positivos acumulados del rival.
void Battle::ApplyOpportunist(int side) {
    BattlePokemon& p = team[side][active[side]];
    if (p.fainted || p.hp <= 0 || EffAbility(p) != "opportunist" || !p.opportunistReady) return;
    std::map<std::string, int> b;
    for (int i = StatAtk; i < BoostCount; ++i) {
        if (p.opportunistBoosts[i] != 0) b[StatName(i)] = p.opportunistBoosts[i];
    }
    p.opportunistReady = false;
    for (int i = 0; i < BoostCount; ++i) p.opportunistBoosts[i] = 0;
    if (!b.empty()) ApplyBoosts(side, b, "opportunist", side);
}

// setAbility / skillSwap de Showdown: al terminar una habilidad se limpia el estado volatil ligado a ella
// (flashfire, unburden, slow start, truant, opportunist, gorilla tactics). Los flags de una vez por batalla no.
void Battle::ResetAbilityState(int side) {
    BattlePokemon& p = team[side][active[side]];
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
    BattlePokemon& out = team[side][active[side]];
    // M1l-f: al salir (o ser reemplazado tras debilitarse) el Pokemon pierde su volatil "trapper": libera el
    // volatil "trapped" ligado del rival (clearVolatile de Showdown, silencioso).
    if (teamIndex != active[side]) ReleaseBoundTrapsFrom(side, active[side]);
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
    if (extremeWeatherSource == side && teamIndex != active[side] &&
        (weather == Weather::DesolateLand || weather == Weather::PrimordialSea || weather == Weather::DeltaStream)) {
        const int other = 1 - side;
        const std::string oab = (team[other].empty() || team[other][active[other]].fainted) ? "" : EffAbility(team[other][active[other]]);
        const bool transfer = (weather == Weather::DesolateLand && oab == "desolateland") ||
                              (weather == Weather::PrimordialSea && oab == "primordialsea") ||
                              (weather == Weather::DeltaStream && oab == "deltastream");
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
        if (out.dynamaxed) EndDynamax(side);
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
    active[side] = teamIndex;
    // side.pokemon de Showdown intercambia el activo con su posicion: el activo queda en partyOrder[0].
    for (int i = 0; i < static_cast<int>(partyOrder[side].size()); ++i) {
        if (partyOrder[side][i] == teamIndex) {
            if (i != 0) std::swap(partyOrder[side][0], partyOrder[side][i]);
            break;
        }
    }
    BattlePokemon& in = team[side][active[side]];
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
    e.value = teamIndex;
    e.text = in.speciesId;
    e.moveId = fromMove; // M1l-e: "" = cambio voluntario/reemplazo; "drag" = phazing; id del movimiento = pivote ([from])
    Emit(e);
    // slotConditions onSwitchIn (M1l-c Healing Wish/Lunar Dance + M1k healreplacement) en orden de insercion, antes
    // de las trampas de entrada, Primal Reversion, habilidad y semilla.
    if (runHazards && runEntryAbility && winner < 0) ApplyEntrySlotCondition(side);
    // Trampas de entrada del lado (con los tipos base; antes que Primal Reversion y la habilidad de entrada).
    if (runHazards) ApplyEntryHazards(side);
    // M1k: Primal Reversion automatica al entrar (Red/Blue Orb), despues de trampas y antes de la habilidad de entrada.
    if (runEntryAbility) RunPrimalIfAny(side);
    if (runEntryAbility) {
        ApplyEntryAbility(side);
        // Semilla (onStart prioridad -1): tras trampas y habilidad de este switcher.
        ApplyEntrySeed(side);
    }
    // onAnySwitchIn (White Herb/Mirror Herb) y Update de Showdown tras el lote de cambios.
    if (runUpdate && winner < 0) {
        ApplySwitchInItems();
        RunUpdate();
    }
}

// slotCondition de la ranura al entrar el activo (Healing Wish/Lunar Dance/healreplacement): Showdown dispara
// onSwitchIn en el evento SwitchIn (subOrden 3) antes de las trampas de entrada y de la habilidad, en el orden de
// insercion de side.slotConditions. Healing Wish/Lunar Dance solo consumen la condicion si el entrante la necesita
// (PS lleno/sin estado y sin PP que recuperar en Lunar Dance se conserva). healreplacement se consume siempre.
void Battle::ApplyEntrySlotCondition(int side) {
    if (winner >= 0) return;
    BattlePokemon& p = team[side][active[side]];
    if (p.fainted || p.hp <= 0) return;
    const std::vector<std::string> order = slotConditionOrder[side];
    auto removeOrder = [&](const char* id) {
        auto& ord = slotConditionOrder[side];
        ord.erase(std::remove(ord.begin(), ord.end(), std::string(id)), ord.end());
    };
    for (const std::string& id : order) {
        if (winner >= 0) break;
        if (id == "healreplacement") {
            if (sides[side].healreplacement) ApplyHealReplacement(side);
            continue;
        }
        if (id == "healingwish" && healingWishSlot[side]) {
            if (p.hp < p.stats[StatHp] || p.status != Status::None) {
                const int before = p.hp;
                p.hp = p.stats[StatHp];
                Event h;
                h.type = EventType::Heal;
                h.side = side;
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
                    sc.status = old;
                    sc.moveId = "healingwish";
                    sc.text = "healingwish";
                    Emit(sc);
                }
                healingWishSlot[side] = false;
                removeOrder("healingwish");
                Event sl;
                sl.type = EventType::SlotCondition;
                sl.side = side;
                sl.moveId = "healingwish";
                sl.text = "healingwish";
                sl.value = 0;
                Emit(sl);
            }
        } else if (id == "lunardance" && lunarDanceSlot[side]) {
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
                    sc.status = old;
                    sc.moveId = "lunardance";
                    sc.text = "lunardance";
                    Emit(sc);
                }
                // Showdown restaura moveSlot.pp = moveSlot.maxpp; el motor usa PP base como maximo (sin PP Ups).
                for (int i = 0; i < 4; ++i) {
                    if (!p.moveIds[i].empty()) p.pp[i] = data.Move(p.moveIds[i]).pp;
                }
                lunarDanceSlot[side] = false;
                removeOrder("lunardance");
                Event sl;
                sl.type = EventType::SlotCondition;
                sl.side = side;
                sl.moveId = "lunardance";
                sl.text = "lunardance";
                sl.value = 0;
                Emit(sl);
            }
        }
    }
}

// Habilidad de entrada al activo del bando: clima (Drizzle/Drought/Sand Stream/Snow Warning), terreno (Surge),
// habilidades L1 de entrada (Intrepid Sword, Dauntless Shield, Supersweet Syrup) e Intimidate.
void Battle::ApplyEntryAbility(int side) {
    BattlePokemon& p = team[side][active[side]];
    if (p.fainted) return;
    Weather w = Weather::None;
    if (EffAbility(p) == "drizzle") w = Weather::Rain;
    else if (EffAbility(p) == "drought") w = Weather::Sun;
    else if (EffAbility(p) == "sandstream") w = Weather::Sand;
    else if (EffAbility(p) == "snowwarning") w = Weather::Snow;
    else if (EffAbility(p) == "desolateland") w = Weather::DesolateLand;
    else if (EffAbility(p) == "primordialsea") w = Weather::PrimordialSea;
    else if (EffAbility(p) == "deltastream") w = Weather::DeltaStream;
    if (w != Weather::None) {
        // Duracion 5; la roca del setter la alarga a 8 aunque el clima lo ponga la habilidad (durationCallback de Showdown).
        // Climas extremos (Desolate Land/Primordial Sea/Delta Stream): persistentes (duracion 0, sin contador).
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
        ApplyBoosts(side, b, "", side);
    }
    if (EffAbility(p) == "dauntlessshield" && !p.shieldBoostUsed) {
        p.shieldBoostUsed = true;
        std::map<std::string, int> b;
        b["def"] = 1;
        ApplyBoosts(side, b, "", side);
    }
    if (EffAbility(p) == "supersweetsyrup" && !p.syrupUsed) {
        p.syrupUsed = true;
        const int foe = 1 - side;
        BattlePokemon& target = team[foe][active[foe]];
        if (!target.fainted) {
            if (target.subHp >= 0) {
                // Showdown (Supersweet Syrup.onStart): con sustituto el rival es inmune (-immune) y no baja evasion.
                Event e;
                e.type = EventType::Failed;
                e.side = foe;
                e.otherSide = side;
                e.moveId = "supersweetsyrup";
                e.text = "immune";
                Emit(e);
            } else {
                std::map<std::string, int> b;
                b["evasion"] = -1;
                ApplyBoosts(foe, b, "", side);
            }
        }
    }
    // Download (M1g3): compara Def y SpD del rival con sus ETAPAS (sin mods de objeto/habilidad); si Def >= SpD
    // sube SpA +1, si no Atk +1.
    if (EffAbility(p) == "download") {
        const int foe = 1 - side;
        BattlePokemon& target = team[foe][active[foe]];
        if (!target.fainted) {
            const int totaldef = BoostedStat(data, target, StatDef);
            const int totalspd = BoostedStat(data, target, StatSpd);
            std::map<std::string, int> b;
            if (totaldef && totaldef >= totalspd) b["spa"] = 1;
            else if (totalspd) b["atk"] = 1;
            if (!b.empty()) ApplyBoosts(side, b, "", side);
        }
    }
    ApplyIntimidate(side);
}

void Battle::ApplyIntimidate(int side) {
    BattlePokemon& user = team[side][active[side]];
    if (user.fainted || EffAbility(user) != "intimidate") return;
    const int foe = 1 - side;
    BattlePokemon& target = team[foe][active[foe]];
    if (target.fainted) return;
    if (target.subHp >= 0) {
        // Showdown (Intimidate.onStart): el sustituto protege del Intimidate (-immune); no baja Atk ni hay AfterBoost
        // (Adrenaline Orb no se activa).
        Event e;
        e.type = EventType::Failed;
        e.side = foe;
        e.otherSide = side;
        e.moveId = "intimidate";
        e.text = "immune";
        Emit(e);
        return;
    }
    // Las inmunidades a Intimidate (Own Tempo, Inner Focus, Oblivious, Scrappy), Guard Dog, Clear Body, Contrary,
    // Defiant/Competitive, Rattled y Adrenaline Orb se resuelven en el pipeline de ApplyBoosts (TryBoost/AfterBoost),
    // que replica el boost() de Showdown (incluido boost.atk borrado -> Adrenaline Orb se consume; Atk -6 -> no).
    std::map<std::string, int> drop;
    drop["atk"] = -1;
    ApplyBoosts(foe, drop, "intimidate", side);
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
    // M1k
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

bool Battle::AnyAliveBench(int side) const {
    for (int i = 0; i < static_cast<int>(team[side].size()); ++i) {
        if (i != active[side] && !team[side][i].fainted) return true;
    }
    return false;
}

bool Battle::SetTerrain(Terrain t, int duration, int sourceSide, const std::string& moveId) {
    if (t == Terrain::None || t == terrain) return false; // mismo terreno: falla y no reinicia
    terrain = t;
    terrainTurns = duration;
    Event e;
    e.type = EventType::Terrain;
    e.side = sourceSide;
    e.moveId = moveId;
    e.text = TerrainCode(t);
    e.value = duration;
    Emit(e);
    // eachEvent("TerrainChange") de Showdown: semillas de los activos por velocidad (sin requisito grounded).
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

void Battle::TryUseSeed(int side) {
    BattlePokemon& p = team[side][active[side]];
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
    // useItem de Showdown: se consume siempre (tambien con la etapa ya a +6) y sube la stat +1.
    const std::string itemId = p.itemId;
    p.itemId.clear();
    std::map<std::string, int> boosts;
    boosts[stat] = 1;
    ApplyBoosts(side, boosts, itemId, side);
}

void Battle::ApplyTerrainSeeds() {
    if (terrain == Terrain::None) return;
    int ord[2] = {0, 1};
    const int sp0 = team[0][active[0]].fainted ? -1 : EffectiveSpeed(data, team[0][active[0]], EffectiveWeather());
    const int sp1 = team[1][active[1]].fainted ? -1 : EffectiveSpeed(data, team[1][active[1]], EffectiveWeather());
    if (sp1 > sp0) std::swap(ord[0], ord[1]);
    for (int s : ord) TryUseSeed(s);
}

void Battle::ApplyEntrySeed(int side) {
    if (winner >= 0) return;
    TryUseSeed(side);
}

bool Battle::SetWeather(Weather w, int duration, int sourceSide, const std::string& moveId) {
    if (w == Weather::None || w == weather) return false; // mismo clima: falla y no reinicia la duracion
    const bool extreme = (w == Weather::DesolateLand || w == Weather::PrimordialSea || w == Weather::DeltaStream);
    const bool curExtreme = (weather == Weather::DesolateLand || weather == Weather::PrimordialSea ||
                             weather == Weather::DeltaStream);
    if (curExtreme && !extreme) return false; // un clima extremo no puede ser sustituido por uno normal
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

// Dano indirecto (clima, trampas, Dry Skin...): Magic Guard lo bloquea entero; el llamador pasa el dano ya truncado.
// Emite Damage con text = fuente, marca hurtThisTurn, debilita y comprueba ganador. NO come bayas: en Showdown
// el Update (Baya Zidra) va al final del lote (trampas+habilidad de entrada, evento Weather, residual completo).
int Battle::IndirectDamage(int side, int amount, const std::string& source, bool checkWinner) {
    BattlePokemon& p = team[side][active[side]];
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
    e.side = side;
    e.value = dealt;
    e.text = source;
    Emit(e);
    p.hurtThisTurn = true;
    if (p.hp == 0) {
        NoteFaint(side);
        p.fainted = true;
        Event f;
        f.type = EventType::Faint;
        f.side = side;
        Emit(f);
        OnAnyFaint(side);
        if (checkWinner) CheckWinner();
    }
    return dealt;
}

int Battle::ResidualConditionDamage(int side, int amount, const std::string& source, const std::string& moveId,
                                    int otherSide) {
    BattlePokemon& p = team[side][active[side]];
    if (p.fainted || amount <= 0 || EffAbility(p) == "magicguard") return 0;
    if (ItemActive(p) && p.itemId == "focusband") rng.Random(10);
    const int before = p.hp;
    p.hp -= amount;
    if (p.hp < 0) p.hp = 0;
    const int dealt = before - p.hp;
    Event e;
    e.type = EventType::Damage;
    e.side = side;
    e.otherSide = otherSide;
    e.moveId = moveId;
    e.value = dealt;
    e.text = source;
    Emit(e);
    p.hurtThisTurn = true;
    if (p.hp == 0) {
        NoteFaint(side);
        p.fainted = true;
        Event f;
        f.type = EventType::Faint;
        f.side = side;
        Emit(f);
        OnAnyFaint(side);
        CheckWinner();
    }
    return dealt;
}

int Battle::HealMon(int side, int amount, const std::string& source) {
    BattlePokemon& p = team[side][active[side]];
    if (p.fainted || amount <= 0 || p.hp >= p.stats[StatHp]) return 0;
    const int before = p.hp;
    p.hp += amount;
    if (p.hp > p.stats[StatHp]) p.hp = p.stats[StatHp];
    Event e;
    e.type = EventType::Heal;
    e.side = side;
    e.value = p.hp - before;
    e.text = source;
    Emit(e);
    return e.value;
}

// onWeather de habilidades (en Showdown eachEvent("Weather") recorre activos por velocidad).
// Dano y curacion usan minimo 1 cuando el cociente es positivo < 1 (spreadDamage y heal de Showdown).
void Battle::WeatherAbilityTick(int side) {
    BattlePokemon& p = team[side][active[side]];
    if (p.fainted || EffAbility(p).empty()) return;
    const int maxHp = BaseMaxHp(p);
    const std::string& ab = EffAbility(p);
    // Utility Umbrella: el clima efectivo del portador ignora sol y lluvia (Dry Skin, Rain Dish, Solar Power).
    const Weather effWeather = EffectiveWeatherFor(EffectiveWeather(), p);
    if (ab == "dryskin") {
        if (effWeather == Weather::Rain || effWeather == Weather::PrimordialSea) {
            int amt = maxHp / 8;
            if (amt < 1) amt = 1;
            HealMon(side, amt, "dryskin");
        } else if (effWeather == Weather::Sun || effWeather == Weather::DesolateLand) {
            int dmg = maxHp / 8;
            if (dmg < 1) dmg = 1;
            IndirectDamage(side, dmg, "dryskin");
        }
    } else if (ab == "raindish") {
        if (effWeather == Weather::Rain || effWeather == Weather::PrimordialSea) {
            int amt = maxHp / 16;
            if (amt < 1) amt = 1;
            HealMon(side, amt, "raindish");
        }
    } else if (ab == "icebody") {
        if (effWeather == Weather::Snow || effWeather == Weather::Hail) {
            int amt = maxHp / 16;
            if (amt < 1) amt = 1;
            HealMon(side, amt, "icebody");
        }
    } else if (ab == "solarpower") {
        if (effWeather == Weather::Sun || effWeather == Weather::DesolateLand) {
            int dmg = maxHp / 8;
            if (dmg < 1) dmg = 1;
            IndirectDamage(side, dmg, "solarpower");
        }
    }
}

bool Battle::ApplySideCondition(int targetSide, const std::string& cond, int userSide, const std::string& moveId) {
    if (targetSide < 0 || targetSide > 1) return false;
    SideConds& sc = sides[targetSide];
    // Pantallas: duracion 5 (8 con Light Clay del usuario); repetir la misma falla (no hay onSideRestart).
    if (cond == "reflect" || cond == "lightscreen" || cond == "auroraveil") {
        int* turns = cond == "reflect" ? &sc.reflectTurns : (cond == "lightscreen" ? &sc.lightScreenTurns : &sc.auroraVeilTurns);
        if (*turns > 0) return false;
        const bool lightClay = userSide >= 0 && userSide <= 1 && ItemActive(team[userSide][active[userSide]]) &&
                               team[userSide][active[userSide]].itemId == "lightclay";
        *turns = lightClay ? 8 : 5;
        Event e;
        e.type = EventType::SideCondition;
        e.side = targetSide;
        e.otherSide = userSide;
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
        e.moveId = moveId;
        e.text = "tailwind";
        e.value = 4;
        Emit(e);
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
        e.moveId = moveId;
        e.text = cond;
        e.value = 1;
        Emit(e);
        return true;
    }
    else return false; // Safeguard, Mist, etc. no modeladas
    if (*slot >= maxLayers) return false; // ya al maximo: el movimiento falla
    if (*slot == 0) sc.order.push_back(cond);
    (*slot)++;
    Event e;
    e.type = EventType::SideCondition;
    e.side = targetSide;
    e.otherSide = userSide;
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
    // Orden de removeAll de Showdown (Defog y Rapid Spin): las 4 trampas y G-Max Steelsurge.
    static const char* order[5] = {"spikes", "toxicspikes", "stealthrock", "stickyweb", "gmaxsteelsurge"};
    bool removed = false;
    for (const char* c : order) {
        if (RemoveSideCondition(side, c, moveId)) removed = true;
    }
    return removed;
}

bool Battle::RemoveScreens(int side, const std::string& moveId) {
    // Orden de removeTarget de Defog / onTryHit de Brick Break y comparia: Reflect, Light Screen, Aurora Veil.
    bool removed = false;
    if (RemoveSideCondition(side, "reflect", moveId)) removed = true;
    if (RemoveSideCondition(side, "lightscreen", moveId)) removed = true;
    if (RemoveSideCondition(side, "auroraveil", moveId)) removed = true;
    return removed;
}

void Battle::ApplyEntryHazards(int side) {
    BattlePokemon& p = team[side][active[side]];
    if (p.fainted) return;
    const bool boots = (ItemActive(p) && p.itemId == "heavydutyboots");
    const bool grounded = IsGrounded(p);
    const std::vector<std::string> order = sides[side].order; // copia: Toxic Spikes puede absorberse
    for (const std::string& cond : order) {
        if (p.fainted) break;
        if (cond == "stealthrock" || cond == "gmaxsteelsurge") {
            if (boots) continue;
            // runEffectiveness(Rock/Steel): +1 por tipo debil, -1 por tipo que resiste; clamp -6..6; dano = maxPS * 2^mod / 8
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
            IndirectDamage(side, dmg, cond);
        } else if (cond == "spikes") {
            if (boots || !grounded) continue;
            static const int amounts[4] = {0, 3, 4, 6};
            const int layers = sides[side].spikes;
            int dmg = static_cast<int>((static_cast<long long>(amounts[layers]) * p.stats[StatHp]) / 24);
            if (dmg < 1) dmg = 1;
            IndirectDamage(side, dmg, "spikes");
        } else if (cond == "toxicspikes") {
            if (!grounded) continue;
            const int layers = sides[side].toxicspikes;
            if (HasCurrentType(data, p, "poison")) {
                // Un Veneno no volador absorbe las Toxic Spikes (tambien con Botas Ligeras).
                RemoveSideCondition(side, "toxicspikes", "");
            } else if (HasCurrentType(data, p, "steel") || boots) {
                // Acero y Botas Ligeras las ignoran.
            } else {
                ApplyStatus(side, layers >= 2 ? Status::BadlyPoisoned : Status::Poison, false, -1, "toxicspikes", "hazard");
            }
        } else if (cond == "stickyweb") {
            if (boots || !grounded) continue;
            std::map<std::string, int> drop;
            drop["spe"] = -1;
            ApplyBoosts(side, drop, "stickyweb", 1 - side);
        }
    }
}

bool Battle::ApplyStatus(int targetSide, Status st, bool quiet, int sourceSide, const std::string& effectId,
                         const std::string& effectKind) {
    BattlePokemon& p = team[targetSide][active[targetSide]];
    if (p.fainted || p.hp <= 0 || st == Status::None) return false;
    if (p.status != Status::None) {
        if (!quiet) {
            Event e;
            e.type = EventType::Failed;
            e.side = targetSide;
            e.text = "already";
            Emit(e);
        }
        return false;
    }
    // Inmunidades de tipo con los tipos actuales (Tera: Tera Fire no se quema, Tera Electric no se paraliza...).
    const auto has = [&](const char* t) { return HasCurrentType(data, p, t); };
    // Corrosion: si el source tiene corrosion y el estado es psn/tox, se salta la inmunidad de TIPO (no la de
    // habilidades, que van por onSetStatus mas abajo).
    const bool corrosionSource = (st == Status::Poison || st == Status::BadlyPoisoned) && sourceSide >= 0 &&
                                 !team[sourceSide][active[sourceSide]].fainted &&
                                 EffAbility(team[sourceSide][active[sourceSide]]) == "corrosion";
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
    const Weather effWeather = EffectiveWeather();
    const Weather holderWeather = EffectiveWeatherFor(effWeather, p);
    // Sol efectivo: impide congelar (SunnyDay.onImmunity) y Leaf Guard bloquea cualquier estado (onSetStatus).
    // M1k: Desolate Land tambien impide congelar (onImmunity frz); Utility Umbrella anula tambien Desolate Land.
    if (st == Status::Freeze && (holderWeather == Weather::Sun || holderWeather == Weather::DesolateLand)) immune = true;
    if (ab == "leafguard" && (holderWeather == Weather::Sun || holderWeather == Weather::DesolateLand)) immune = true;
    // Flower Veil (onAllySetStatus): protege a un Pokemon de tipo Planta del rival (source existente y distinto;
    // no bloquea yawn ni estados sin fuente como Toxic Spikes).
    if (ab == "flowerveil" && HasCurrentType(data, p, "grass") && sourceSide >= 0 && sourceSide != targetSide &&
        effectId != "yawn") {
        immune = true;
    }
    // Terreno: Electric Terrain impide dormir a grounded; Misty Terrain impide cualquier estado primario a grounded.
    if (terrain == Terrain::Electric && st == Status::Sleep && IsGroundedMon(data, p)) immune = true;
    if (terrain == Terrain::Misty && IsGroundedMon(data, p)) immune = true;
    if (immune) {
        if (!quiet) {
            Event e;
            e.type = EventType::Failed;
            e.side = targetSide;
            e.text = "statusimmune";
            Emit(e);
        }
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
    e.moveId = effectId;
    e.otherSide = sourceSide;
    Emit(e);
    // AfterSetStatus (Showdown): Synchronize (habilidad del objetivo) y Poison Puppeteer (habilidad del source,
    // onAnyAfterSetStatus), ordenados por velocidad descendente del portador.
    {
        struct AfterStatusHandler { int side; int speed; int kind; };
        std::vector<AfterStatusHandler> hs;
        const int targetSpeed = EffectiveSpeed(data, p, effWeather);
        if (ab == "synchronize" && sourceSide >= 0 && sourceSide != targetSide && effectId != "toxicspikes" &&
            st != Status::Sleep && st != Status::Freeze) {
            hs.push_back({targetSide, targetSpeed, 0});
        }
        if (sourceSide >= 0 && sourceSide != targetSide && effectKind == "move" &&
            (st == Status::Poison || st == Status::BadlyPoisoned)) {
            BattlePokemon& src = team[sourceSide][active[sourceSide]];
            if (EffAbility(src) == "poisonpuppeteer" && src.speciesId == "pecharunt" && !src.fainted) {
                hs.push_back({sourceSide, EffectiveSpeed(data, src, effWeather), 1});
            }
        }
        std::stable_sort(hs.begin(), hs.end(), [](const AfterStatusHandler& a, const AfterStatusHandler& b) {
            return a.speed > b.speed;
        });
        for (const AfterStatusHandler& h : hs) {
            if (h.kind == 0) {
                // Synchronize refleja el estado al que lo infligio (effect {status, id:"synchronize"}).
                ApplyStatus(sourceSide, st, false, targetSide, "synchronize", "ability");
            } else {
                // Poison Puppeteer: si Pecharunt (con la habilidad) envenena con un movimiento, confunde al objetivo.
                ApplyVolatileConfusion(targetSide, false);
            }
        }
    }
    // Baya Ziuela (onAfterSetStatusPriority -1): cura el estado al instante y se consume (tambien la confusion
    // anadida por Poison Puppeteer). Unnerve del rival impide comer bayas; Klutz anula la baya.
    if (ItemActive(p) && p.itemId == "lumberry" && !OpponentUnnerve(targetSide)) {
        Event sc;
        sc.type = EventType::StatusCured;
        sc.side = targetSide;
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
    if (targetSide < 0 || targetSide > 1) return false;
    BattlePokemon& t = team[targetSide][active[targetSide]];
    // boost() de Showdown: sin PS (debilitado) no hace nada; en gen > 5 tampoco si el rival no tiene Pokemon vivos.
    if (t.fainted || t.hp <= 0) return false;
    if (!AnyAlive(1 - targetSide)) return false;
    const std::string& ab = EffAbility(t);
    const bool selfSource = (sourceSide == targetSide);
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
            ApplyBoosts(targetSide, selfB, "", targetSide);
        }
    }
    // Clear Amulet (objeto, prioridad 1; Klutz lo anula): bloquea bajadas infligidas por otro.
    if (ItemActive(t) && t.itemId == "clearamulet" && !selfSource) eraseNegatives();
    // Habilidad del objetivo (TryBoost, prioridad 0). source ausente (sourceSide < 0) bloquea igual que Showdown
    // (source && target === source -> solo el propio origen permite las bajadas).
    if (ab == "flowerveil" && HasCurrentType(data, t, "grass") && !selfSource) eraseNegatives();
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
    if (ab == "mirrorarmor" && sourceSide >= 0 && sourceSide != targetSide && moveId != "mirrorarmor") {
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
        BattlePokemon& src = team[sourceSide][active[sourceSide]];
        if (!src.fainted && src.hp > 0) {
            for (const auto& pr : reflect) {
                std::map<std::string, int> nb;
                nb[StatName(pr.first)] = pr.second;
                ApplyBoosts(sourceSide, nb, "mirrorarmor", targetSide);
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
        e.otherSide = sourceSide;
        e.moveId = moveId;
        e.stat = StatName(si);
        e.value = delta;
        Emit(e);
        if (delta < 0 && sourceSide >= 0 && sourceSide != targetSide) {
            if (ab == "defiant") {
                std::map<std::string, int> b;
                b["atk"] = 2;
                ApplyBoosts(targetSide, b, "", targetSide);
            } else if (ab == "competitive") {
                std::map<std::string, int> b;
                b["spa"] = 2;
                ApplyBoosts(targetSide, b, "", targetSide);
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
            ApplyBoosts(targetSide, b, "adrenalineorb", targetSide);
        }
    }
    // Rattled (onAfterBoost): Intimidate con boost.atk verdadero -> Vel +1.
    if (ab == "rattled" && moveId == "intimidate") {
        auto itAtk = capped.find(StatAtk);
        if (itAtk != capped.end() && itAtk->second != 0) {
            std::map<std::string, int> b;
            b["spe"] = 1;
            ApplyBoosts(targetSide, b, "", targetSide);
        }
    }
    // onFoeAfterBoost: Mirror Herb (item del rival; ignora Opportunist/Mirror Herb) y Opportunist (habilidad del
    // rival): acumulan los deltas positivos efectivos del objetivo.
    {
        const int foeSide = 1 - targetSide;
        BattlePokemon& foe = team[foeSide][active[foeSide]];
        if (!foe.fainted && foe.hp > 0) {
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
    BattlePokemon& p = team[targetSide][active[targetSide]];
    if (p.fainted || p.confused) return false;
    if (EffAbility(p) == "owntempo") return false; // Own Tempo: inmune a confusion (sin gastar Random(2,6))
    if (terrain == Terrain::Misty && IsGroundedMon(data, p)) return false; // Misty Terrain: sin confusion (sin RNG)
    p.confused = true;
    p.confusionTime = rng.Random(2, 6); // 2..5 turnos (Showdown random(2,6))
    Event e;
    e.type = EventType::StatusApplied;
    e.side = targetSide;
    e.text = "confusion";
    Emit(e);
    // Baya Ziuela: quita tambien la confusion al instante y se consume.
    if (allowLum && ItemActive(p) && p.itemId == "lumberry") {
        Event sc;
        sc.type = EventType::StatusCured;
        sc.side = targetSide;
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

// M1l-a: golpe absorbido por el sustituto (equivale a substitute.onTryPrimaryHit de Showdown). El dano ya viene
// calculado con su critico/randomizer consumidos; aqui se capa al PS del sustituto, se rompe el sustituto si llega
// a 0 (Volatile end) o se emite Activate "substitute" con el dano, y se aplican retroceso con el dano capeado,
// drenaje con ceil(dano * num / den) y AfterSubDamage (Rapid Spin / Mortal Spin).
void Battle::ApplySubstituteDamage(int attackerSide, int targetSide, const MoveData& mv, int dmg) {
    BattlePokemon& att = team[attackerSide][active[attackerSide]];
    BattlePokemon& def = team[targetSide][active[targetSide]];
    if (def.subHp < 0) return;
    if (dmg < 0) dmg = 0;
    int capped = dmg;
    if (capped > def.subHp) capped = def.subHp;
    def.subHp -= capped;
    if (def.subHp <= 0) {
        def.subHp = -1;
        Event v;
        v.type = EventType::Volatile;
        v.side = targetSide;
        v.otherSide = attackerSide;
        v.moveId = mv.id;
        v.text = "substitute";
        v.value = 0;
        Emit(v);
    } else {
        Event a;
        a.type = EventType::Activate;
        a.side = targetSide;
        a.otherSide = attackerSide;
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
            rc.side = attackerSide;
            rc.moveId = mv.id;
            rc.value = recoil;
            Emit(rc);
            att.hurtThisTurn = true;
            if (att.hp == 0) {
                NoteFaint(attackerSide);
                att.fainted = true;
                Event f;
                f.type = EventType::Faint;
                f.side = attackerSide;
                Emit(f);
                OnAnyFaint(attackerSide);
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
                    IndirectDamage(attackerSide, heal, "liquidooze");
                } else {
                    if (ItemActive(att) && att.itemId == "bigroot") heal = ModifyDamage(heal, 5324);
                    const int before = att.hp;
                    att.hp += heal;
                    if (att.hp > att.stats[StatHp]) att.hp = att.stats[StatHp];
                    const int healed = att.hp - before;
                    if (healed > 0) {
                        Event h;
                        h.type = EventType::Drain;
                        h.side = attackerSide;
                        h.moveId = mv.id;
                        h.value = healed;
                        Emit(h);
                    }
                }
            }
        }
    }
    if (!att.fainted && (mv.id == "rapidspin" || mv.id == "mortalspin")) {
        RunSpinCleanup(attackerSide, mv.id);
    }
    // onAfterSubDamage (Showdown): el Globo Helio se pincha tambien cuando el golpe lo absorbe el sustituto (Klutz lo anula).
    if (ItemActive(def) && def.itemId == "airballoon") {
        def.itemId.clear();
        if (EffAbility(def) == "unburden") def.unburdenActive = true;
    }
    // M1l-f: otros onAfterSubDamage (Core Enforcer, Stone Axe, Ceaseless Edge).
    ApplyAfterSubDamageHooks(attackerSide, targetSide, mv);
}

// M1l-f: onAfterSubDamage de Showdown para golpes absorbidos por sustituto.
void Battle::ApplyAfterSubDamageHooks(int attackerSide, int targetSide, const MoveData& mv) {
    BattlePokemon& att = team[attackerSide][active[attackerSide]];
    if (mv.id == "coreenforcer") {
        TryGastroAcid(attackerSide, targetSide);
    } else if (mv.id == "stoneaxe") {
        if (!att.fainted && att.hp > 0) ApplySideCondition(1 - attackerSide, "stealthrock", attackerSide, mv.id);
    } else if (mv.id == "ceaselessedge") {
        if (!att.fainted && att.hp > 0) ApplySideCondition(1 - attackerSide, "spikes", attackerSide, mv.id);
    }
}

// M1l-f: addVolatile("trapped", source, move, "trapper") de Showdown. Falla si el objetivo esta debilitado, ya
// tiene el volatil "trapped" (sin onRestart), la fuente esta debilitada, o el objetivo es Ghost (runStatusImmunity).
bool Battle::AddBoundTrap(int targetSide, int sourceSide, const std::string& moveId) {
    BattlePokemon& t = team[targetSide][active[targetSide]];
    if (t.fainted || t.hp <= 0) return false;
    if (!t.boundTrapMove.empty()) return false;
    if (!CanSourceTrap(targetSide, sourceSide, active[sourceSide])) return false;
    t.boundTrapMove = moveId;
    t.boundTrapSourceSide = sourceSide;
    t.boundTrapSourceTeam = active[sourceSide];
    Event a;
    a.type = EventType::Activate;
    a.side = targetSide;
    a.otherSide = sourceSide;
    a.moveId = moveId;
    a.text = "trapped";
    a.value = 1;
    Emit(a);
    return true;
}

// M1l-f: la fuente del volatil "trapper" debe estar activa y viva y el objetivo no ser Ghost.
bool Battle::CanSourceTrap(int targetSide, int sourceSide, int sourceTeam) const {
    if (sourceSide < 0 || sourceSide > 1 || sourceTeam < 0 || sourceTeam >= static_cast<int>(team[sourceSide].size())) return false;
    if (active[sourceSide] != sourceTeam) return false;
    const BattlePokemon& src = team[sourceSide][sourceTeam];
    if (src.fainted || src.hp <= 0) return false;
    if (HasCurrentType(data, team[targetSide][active[targetSide]], "ghost")) return false;
    return true;
}

// M1l-f: al salir o debilitarse la fuente del "trapper" se quita el volatil "trapped" ligado del rival (silencio
// en Showdown; aqui traza Volatile value 0). El volatil "trapper" no se almacena como campo propio.
void Battle::ReleaseBoundTrapsFrom(int sourceSide, int sourceTeam) {
    if (sourceSide < 0 || sourceSide > 1) return;
    const int foe = 1 - sourceSide;
    if (team[foe].empty()) return;
    BattlePokemon& t = team[foe][active[foe]];
    if (!t.boundTrapMove.empty() && t.boundTrapSourceSide == sourceSide && t.boundTrapSourceTeam == sourceTeam) {
        t.boundTrapMove.clear();
        t.boundTrapSourceSide = -1;
        t.boundTrapSourceTeam = -1;
        Event v;
        v.type = EventType::Volatile;
        v.side = foe;
        v.otherSide = sourceSide;
        v.text = "trapped";
        v.value = 0;
        Emit(v);
    }
}

// M1l-f: Core Enforcer (onHit / onAfterSubDamage): anade gastroacid si el objetivo no entro este turno y ya no le
// queda movimiento por resolver (queue.willMove). Las habilidades modeladas no tienen flags.cantsuppress.
void Battle::TryGastroAcid(int attackerSide, int targetSide) {
    BattlePokemon& t = team[targetSide][active[targetSide]];
    if (t.fainted || t.hp <= 0) return;
    if (t.gastroacid) return; // addVolatile devuelve false si ya existe (sin onRestart)
    if (t.newlySwitched || pendingMove[targetSide]) return;
    t.gastroacid = true;
    Event v;
    v.type = EventType::Volatile;
    v.side = targetSide;
    v.otherSide = attackerSide;
    v.moveId = "coreenforcer";
    v.text = "gastroacid";
    v.value = 1;
    Emit(v);
}

// M1l-f: comer baya (Pluck/Bug Bite): ejecuta onEat de la baya para el usuario que la come.
void Battle::EatBerryOn(int side, const std::string& itemId, const std::string& moveId) {
    BattlePokemon& p = team[side][active[side]];
    if (p.fainted) return;
    auto heal = [&](int amount) { if (amount > 0) HealMon(side, amount, itemId); };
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
        if (nat && nat->minus == minusStat) ApplyVolatileConfusion(side);
    } else if (itemId == "liechiberry" || itemId == "ganlonberry" || itemId == "salacberry" ||
               itemId == "petayaberry" || itemId == "apicotberry" || itemId == "keeberry" || itemId == "marangaberry") {
        const char* stat = itemId == "liechiberry" ? "atk" : itemId == "ganlonberry" ? "def"
                         : itemId == "salacberry" ? "spe" : itemId == "petayaberry" ? "spa"
                         : itemId == "apicotberry" ? "spd" : itemId == "keeberry" ? "def" : "spd";
        std::map<std::string, int> b;
        b[stat] = 1;
        ApplyBoosts(side, b, itemId, side);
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
            ApplyBoosts(side, b, itemId, side);
        }
    } else if (itemId == "lumberry") {
        if (p.status != Status::None) {
            const Status old = p.status;
            p.status = Status::None;
            p.statusCounter = 0;
            Event sc;
            sc.type = EventType::StatusCured;
            sc.side = side;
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

// M1l-a: limpieza de Rapid Spin / Mortal Spin (onAfterHit y onAfterSubDamage de Showdown): quita Leech Seed
// (reservado M1l-b), las trampas de entrada del lado del usuario y partiallytrapped (reservado M1l-b).
bool Battle::RunSpinCleanup(int side, const std::string& moveId) {
    bool any = false;
    BattlePokemon& p = team[side][active[side]];
    if (p.leechSeed) {
        p.leechSeed = false;
        any = true;
        Event v;
        v.type = EventType::Volatile;
        v.side = side;
        v.moveId = moveId;
        v.text = "leechseed";
        v.value = 0;
        Emit(v);
    }
    if (RemoveAllHazards(side, moveId)) any = true;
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
        v.side = side;
        v.moveId = trapMove.empty() ? moveId : trapMove;
        v.text = "partiallytrapped";
        v.value = 0;
        Emit(v);
    }
    return any;
}

// Vidasfera (AfterMoveSecondarySelf): retroceso de 1/10 tras un movimiento con exito; Magic Guard lo bloquea y
// Klutz anula el objeto.
void Battle::ApplyLifeOrbRecoil(int side) {
    BattlePokemon& att = team[side][active[side]];
    if (att.fainted || !ItemActive(att) || att.itemId != "lifeorb" || EffAbility(att) == "magicguard") return;
    int lo = BaseMaxHp(att) / 10;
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
        NoteFaint(side);
        att.fainted = true;
        Event f;
        f.type = EventType::Faint;
        f.side = side;
        Emit(f);
        OnAnyFaint(side);
        CheckWinner();
    } else {
        RunUpdate();
    }
}

// eachEvent("Update") de Showdown: recorre ambos activos por velocidad (mas rapido primero) y ejecuta sus
// handlers de objeto (bayas de stats/curacion/estado, Leppa). Sustituye al antiguo TrySitrus.
void Battle::RunUpdate() {
    if (winner >= 0) return;
    int ord[2] = {0, 1};
    const int sp0 = team[0][active[0]].fainted ? -1 : EffectiveSpeed(data, team[0][active[0]], EffectiveWeather());
    const int sp1 = team[1][active[1]].fainted ? -1 : EffectiveSpeed(data, team[1][active[1]], EffectiveWeather());
    if (sp1 > sp0) std::swap(ord[0], ord[1]);
    for (int k = 0; k < 2; ++k) {
        const int s = ord[k];
        BattlePokemon& p = team[s][active[s]];
        if (p.fainted || p.hp <= 0) continue;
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
                ie.side = s;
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
                e.side = s;
                e.status = old;
                e.text = ab;
                Emit(e);
            }
        }
        // Objetos (Item 8): Klutz anula todos los handlers de objeto; las bayas las bloquea Unnerve del rival; las
        // bayas curativas las bloquea Berserk/Anger Shell en el Update tras el golpe que cruza el umbral.
        if (!ItemActive(p) || p.itemId.empty()) continue;
        const bool unnerved = OpponentUnnerve(s);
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
                // Confusion por naturaleza en gen9 (Showdown 0.11.11): solo si la naturaleza baja la stat asociada.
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
                sc.side = s;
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
                sc.side = s;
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

bool Battle::ApplyWhiteHerb(int side) {
    BattlePokemon& p = team[side][active[side]];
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
            e.side = side;
            e.otherSide = side;
            e.moveId = "whiteherb";
            e.stat = StatName(i);
            e.value = -before;
            Emit(e);
        }
    }
    return true;
}

bool Battle::ApplyMirrorHerb(int side) {
    BattlePokemon& p = team[side][active[side]];
    if (p.fainted || !ItemActive(p) || p.itemId != "mirrorherb" || !p.mirrorHerbReady) return false;
    std::map<std::string, int> b;
    for (int i = StatAtk; i < BoostCount; ++i) {
        if (p.mirrorHerbBoosts[i] != 0) b[StatName(i)] = p.mirrorHerbBoosts[i];
    }
    p.itemId.clear();
    if (EffAbility(p) == "unburden") p.unburdenActive = true;
    p.mirrorHerbReady = false;
    for (int i = 0; i < BoostCount; ++i) p.mirrorHerbBoosts[i] = 0;
    if (!b.empty()) ApplyBoosts(side, b, "mirrorherb", side);
    return true;
}

// onAnySwitchIn: White Herb (prioridad -2) y luego Mirror Herb (prioridad -3); actua sobre ambos activos
// en orden de velocidad (Showdown fieldEvent("SwitchIn") recoge onAnySwitchIn de todos los activos).
void Battle::ApplySwitchInItems() {
    if (winner >= 0) return;
    int ord[2] = {0, 1};
    const int sp0 = team[0][active[0]].fainted ? -1 : EffectiveSpeed(data, team[0][active[0]], EffectiveWeather());
    const int sp1 = team[1][active[1]].fainted ? -1 : EffectiveSpeed(data, team[1][active[1]], EffectiveWeather());
    if (sp1 > sp0) std::swap(ord[0], ord[1]);
    for (int k = 0; k < 2; ++k) ApplyWhiteHerb(ord[k]);
    for (int k = 0; k < 2; ++k) ApplyMirrorHerb(ord[k]);
    for (int k = 0; k < 2; ++k) ApplyOpportunist(ord[k]);
}

// onAnyAfterMove: se dispara tras cualquier movimiento (exito o fallo) de cualquiera de los activos.
void Battle::ApplyAfterMoveItems() {
    if (winner >= 0) return;
    int ord[2] = {0, 1};
    const int sp0 = team[0][active[0]].fainted ? -1 : EffectiveSpeed(data, team[0][active[0]], EffectiveWeather());
    const int sp1 = team[1][active[1]].fainted ? -1 : EffectiveSpeed(data, team[1][active[1]], EffectiveWeather());
    if (sp1 > sp0) std::swap(ord[0], ord[1]);
    for (int k = 0; k < 2; ++k) {
        const int s = ord[k];
        const BattlePokemon& p = team[s][active[s]];
        if (p.fainted) continue;
        if (ItemActive(p) && p.itemId == "whiteherb") ApplyWhiteHerb(s);
        else if (ItemActive(p) && p.itemId == "mirrorherb") ApplyMirrorHerb(s);
    }
    for (int k = 0; k < 2; ++k) ApplyOpportunist(ord[k]);
}

// useItem() de Showdown con item.boosts (Weakness Policy, Absorb Bulb, Throat Spray...).
bool Battle::ConsumeUseItem(int side, const std::string& itemId, const std::map<std::string, int>& boosts) {
    BattlePokemon& p = team[side][active[side]];
    if (p.fainted || p.hp <= 0 || !ItemActive(p) || p.itemId != itemId) return false;
    p.itemId.clear();
    if (EffAbility(p) == "unburden") p.unburdenActive = true;
    if (!boosts.empty()) ApplyBoosts(side, boosts, itemId, side);
    return true;
}

// M1l-d: dano real de un movimiento rival sobre el objetivo (gotAttacked + DamagingHit de Showdown).
// Alimenta lastDamagedBy (Metal Burst/Comeuppance), counter y mirrorcoat (2 x ultimo golpe, por golpe).
void Battle::RecordFoeDamage(int targetSide, const MoveData& mv, int dealt) {
    BattlePokemon& t = team[targetSide][active[targetSide]];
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
void Battle::AddStockpile(int side) {
    BattlePokemon& p = team[side][active[side]];
    p.stockpileLayers = p.stockpileLayers == 0 ? 1 : p.stockpileLayers + 1;
    Event v;
    v.type = EventType::Volatile;
    v.side = side;
    v.value = p.stockpileLayers;
    v.text = "stockpile";
    Emit(v);
    const int curDef = p.boosts[StatDef];
    const int curSpd = p.boosts[StatSpd];
    std::map<std::string, int> b;
    b["def"] = 1;
    b["spd"] = 1;
    ApplyBoosts(side, b, "stockpile", side);
    if (p.boosts[StatDef] != curDef) p.stockpileDefDebt--;
    if (p.boosts[StatSpd] != curSpd) p.stockpileSpdDebt--;
}

// onEnd de stockpile (Spit Up/Swallow o fin): deshace solo las subidas que aplico y emite el fin del volatil.
void Battle::RemoveStockpile(int side, const std::string& moveId) {
    BattlePokemon& p = team[side][active[side]];
    if (p.stockpileLayers <= 0) return;
    if (p.stockpileDefDebt != 0 || p.stockpileSpdDebt != 0) {
        std::map<std::string, int> b;
        if (p.stockpileDefDebt != 0) b["def"] = p.stockpileDefDebt;
        if (p.stockpileSpdDebt != 0) b["spd"] = p.stockpileSpdDebt;
        ApplyBoosts(side, b, "stockpile", side);
    }
    p.stockpileLayers = 0;
    p.stockpileDefDebt = 0;
    p.stockpileSpdDebt = 0;
    Event v;
    v.type = EventType::Volatile;
    v.side = side;
    v.value = 0;
    v.moveId = moveId;
    v.text = "stockpile";
    Emit(v);
}

// Fling de baya: singleEvent("Eat") del objeto sobre el objetivo (Sitrus/Lum/Oran modeladas; resto documentado).
void Battle::EatFlingBerry(int targetSide, int sourceSide, const std::string& itemId) {
    BattlePokemon& t = team[targetSide][active[targetSide]];
    if (t.fainted || t.hp <= 0) return;
    if (itemId == "sitrusberry") {
        // Revision M1l-d: baseMaxhp (sin el x2 de Dynamax) como Sitrus Berry.onEat de Showdown.
        const int baseMax = t.baseMaxHp > 0 ? t.baseMaxHp : t.stats[StatHp];
        int amount = baseMax / 4;
        if (amount < 1) amount = 1;
        HealMon(targetSide, amount, "sitrusberry");
    } else if (itemId == "oranberry") {
        HealMon(targetSide, 10, "oranberry");
    } else if (itemId == "lumberry") {
        if (t.status != Status::None) {
            const Status old = t.status;
            t.status = Status::None;
            t.statusCounter = 0;
            Event sc;
            sc.type = EventType::StatusCured;
            sc.side = targetSide;
            sc.otherSide = sourceSide;
            sc.status = old;
            sc.text = "lumberry";
            Emit(sc);
        }
        if (t.confused) {
            t.confused = false;
            t.confusionTime = 0;
            Event sc;
            sc.type = EventType::StatusCured;
            sc.side = targetSide;
            sc.otherSide = sourceSide;
            sc.status = Status::None;
            sc.text = "lumberry";
            Emit(sc);
        }
    }
}


void Battle::SyncTailwindFlags(int side) {
    if (side < 0 || side > 1 || team[side].empty()) return;
    team[side][active[side]].tailwind = sides[side].tailwindTurns > 0;
}

void Battle::ApplyHealReplacement(int side) {
    if (side < 0 || side > 1) return;
    if (!sides[side].healreplacement) return;
    sides[side].healreplacement = false;
    auto& ord = slotConditionOrder[side];
    ord.erase(std::remove(ord.begin(), ord.end(), std::string("healreplacement")), ord.end());
    BattlePokemon& p = team[side][active[side]];
    if (p.fainted) return;
    if (p.hp >= p.stats[StatHp]) return;
    const int before = p.hp;
    p.hp = p.stats[StatHp];
    Event h;
    h.type = EventType::Heal;
    h.side = side;
    h.value = p.hp - before;
    h.text = "healreplacement";
    Emit(h);
}

bool Battle::RunMegaOrUltra(int side) {
    if (side < 0 || side > 1) return false;
    BattlePokemon& p = team[side][active[side]];
    if (p.fainted || p.megaFormId.empty() || p.megad || p.primal) return false;
    if (p.megaFormId == "necrozmaultra") {
        if (!CanUltraBurst(side, 0)) return false;
    } else if (!CanMegaEvolve(side, 0)) {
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
    fc.text = id;
    fc.value = ultra ? 1 : 0;
    Emit(fc);
    Event ev;
    ev.side = side;
    ev.text = p.itemId;
    ev.moveId = id;
    if (ultra) {
        ev.type = EventType::UltraBurst;
    } else {
        ev.type = EventType::Mega;
    }
    Emit(ev);
    // Nueva habilidad: dispara su Start (Drought, Intimidate, Delta Stream...) en el momento de Mega/Ultra.
    ApplyEntryAbility(side);
    return true;
}

bool Battle::RunPrimalIfAny(int side) {
    if (side < 0 || side > 1) return false;
    BattlePokemon& p = team[side][active[side]];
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
    fc.text = id;
    fc.value = 2;
    Emit(fc);
    Event ev;
    ev.type = EventType::Primal;
    ev.side = side;
    ev.text = p.itemId;
    ev.moveId = id;
    Emit(ev);
    // La habilidad de entrada (Desolate Land / Primordial Sea) la aplica ApplyEntryAbility justo despues en SwitchIn.
    return true;
}

void Battle::StartDynamax(int side) {
    if (side < 0 || side > 1) return;
    BattlePokemon& p = team[side][active[side]];
    if (p.fainted || p.dynamaxed) return;
    if (p.baseMaxHp <= 0) p.baseMaxHp = p.stats[StatHp];
    const SpeciesData& sp = data.Species(p.speciesId);
    const bool shedinja = (sp.num == 292);
    if (!shedinja) {
        int lvl = p.dynamaxLevel;
        if (lvl < 0) lvl = 0;
        if (lvl > 10) lvl = 10;
        const long long ratio20 = 30 + lvl; // 1.5 + 0.05*lvl = (30+lvl)/20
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
    p.choiceLockSlot = -1; // el lock de Choice se ignora/limpia al iniciar Dynamax
    Event st;
    st.type = EventType::DynamaxStart;
    st.side = side;
    st.text = CanGigantamax(side, 0) ? "gmax" : "";
    st.value = p.stats[StatHp];
    Emit(st);
    if (!shedinja) {
        Event h;
        h.type = EventType::Heal;
        h.side = side;
        h.value = p.hp;
        h.text = "dynamax";
        Emit(h);
    }
}

void Battle::EndDynamax(int side) {
    if (side < 0 || side > 1) return;
    BattlePokemon& p = team[side][active[side]];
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
    e.value = p.hp;
    Emit(e);
    if (!shedinja) {
        Event h;
        h.type = EventType::Heal;
        h.side = side;
        h.value = p.hp;
        h.text = "dynamaxend";
        Emit(h);
    }
}

bool Battle::RunTerastallize(int side, const std::string& typeId) {
    if (side < 0 || side > 1) return false;
    BattlePokemon& p = team[side][active[side]];
    if (!CanTerastallize(side, 0)) return false;
    std::string t = ToLowerLocal(typeId.empty() ? p.teraType : typeId);
    if (!IsValidTeraType(t)) return false;
    p.teraTypeActive = t;
    p.terastallized = true;
    teraUsed[side] = true;
    Event e;
    e.type = EventType::Terastallize;
    e.side = side;
    e.text = t;
    Emit(e);
    return true;
}

void Battle::RunZPower(int side, const ActiveMove& am) {
    if (!am.isZStatus) return;
    BattlePokemon& p = team[side][active[side]];
    if (p.fainted) return;
    const MoveData& mv = am.move;
    if (!mv.zMoveBoost.empty()) {
        ApplyBoosts(side, mv.zMoveBoost, mv.id, side);
        return;
    }
    if (mv.zMoveEffect.empty()) return;
    const std::string& ef = mv.zMoveEffect;
    if (ef == "heal") {
        HealMon(side, p.stats[StatHp], mv.id);
    } else if (ef == "healreplacement") {
        sides[side].healreplacement = true;
        auto& ord = slotConditionOrder[side];
        if (std::find(ord.begin(), ord.end(), std::string("healreplacement")) == ord.end()) {
            ord.push_back("healreplacement");
        }
        Event e;
        e.type = EventType::HealReplacement;
        e.side = side;
        e.moveId = mv.id;
        Emit(e);
    } else if (ef == "clearnegativeboost") {
        for (int i = StatAtk; i < BoostCount; ++i) {
            if (p.boosts[i] < 0) p.boosts[i] = 0;
        }
        Event e;
        e.type = EventType::ClearNegativeBoost;
        e.side = side;
        e.moveId = mv.id;
        Emit(e);
    } else if (ef == "redirect") {
        p.followMe = true;
        Event e;
        e.type = EventType::Activate;
        e.side = side;
        e.moveId = mv.id;
        e.text = "followme";
        Emit(e);
    } else if (ef == "crit2") {
        p.focusEnergy = true;
        Event e;
        e.type = EventType::Activate;
        e.side = side;
        e.moveId = mv.id;
        e.text = "focusenergy";
        Emit(e);
    } else if (ef == "curse") {
        if (HasCurrentType(data, p, "ghost")) {
            HealMon(side, p.stats[StatHp], mv.id);
        } else {
            std::map<std::string, int> b;
            b["atk"] = 1;
            ApplyBoosts(side, b, mv.id, side);
        }
    }
}

ActiveMove Battle::BuildActiveMove(int side, const Choice& c, int moveIndex) const {
    ActiveMove am;
    const BattlePokemon& p = team[side][active[side]];
    const MoveData& base = data.Move(p.moveIds[moveIndex]);
    am.baseMoveId = base.id;
    // --- Z activo ---
    if (c.zmove) {
        const ZMoveInfo zi = GetZMove(side, moveIndex, 0);
        if (zi.valid) {
            if (zi.isSpecific) {
                am.move = data.Move(zi.moveId);
                am.move.hasAccuracy = false; // accuracy: true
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
                am.move.priority = base.priority; // efecto interno (la cola usa actionPriority = 0)
                am.move.hasAccuracy = false;      // accuracy: true
                am.move.accuracy = 0;
                am.move.target = "normal";
                am.isZ = true;
                am.isZOrMaxPowered = true;
                am.actionPriority = 0;
            }
            return am;
        }
    }
    // --- Max / G-Max activo ---
    if (p.dynamaxed || c.dynamax) {
        const MaxMoveInfo mi = GetMaxMove(side, moveIndex, 0);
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
                am.move.stallingMove = true; // familia stall compartida (M1l-a/M1k)
                am.move.protectFlag = false;
                am.isMax = true;
                am.isMaxGuard = true;
                am.isZOrMaxPowered = true;
                am.actionPriority = 4;
            } else {
                am.move = data.Move(mi.moveId);
                am.move.category = mi.category;
                am.move.basePower = mi.basePower;
                am.move.priority = base.priority; // efecto interno (la cola usa actionPriority = 0)
                am.move.hasAccuracy = false;      // accuracy: true
                am.move.accuracy = 0;
                // Los Max Moves no conservan efectos/flags del movimiento base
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
    // --- Movimiento normal / Teracristalizado ---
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
    if (!am.isMax || am.isMaxGuard || hitsDone <= 0) return;
    BattlePokemon& att = team[side][active[side]];
    if (!att.dynamaxed || att.fainted) return;
    const int foe = 1 - side;
    BattlePokemon& def = team[foe][active[foe]];
    const std::string& id = am.move.id;
    auto boostFoe = [&](const char* stat, int n) {
        if (def.fainted) return;
        std::map<std::string, int> b;
        b[stat] = n;
        ApplyBoosts(foe, b, id, side);
    };
    auto boostSelf = [&](const char* stat, int n) {
        if (att.fainted) return;
        std::map<std::string, int> b;
        b[stat] = n;
        ApplyBoosts(side, b, id, side);
    };
    auto statusFoe = [&](Status st) {
        if (def.fainted) return;
        ApplyStatus(foe, st, true);
    };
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
    // --- G-Max ---
    else if (id == "gmaxwildfire" || id == "gmaxvinelash" || id == "gmaxcannonade" || id == "gmaxvolcalith") {
        ApplySideCondition(foe, id, side, id);
    } else if (id == "gmaxstonesurge") {
        ApplySideCondition(foe, "stealthrock", side, id);
    } else if (id == "gmaxsteelsurge") {
        ApplySideCondition(foe, "gmaxsteelsurge", side, id);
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
        if (amount > 0) HealMon(side, amount, id);
    } else if (id == "gmaxfoamburst") boostFoe("spe", -2);
    else if (id == "gmaxtartness") boostFoe("evasion", -1);
    else if (id == "gmaxsweetness") {
        // Cura el estado primario de todos los Pokemon del lado del usuario (activo y banca).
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
        if (!def.fainted) ApplyVolatileConfusion(foe);
    } else if (id == "gmaxresonance") {
        ApplySideCondition(side, "auroraveil", side, id); // Aurora Veil propio (sin exigir clima)
    } else if (id == "gmaxdepletion") {
        if (!def.fainted && !def.lastMoveId.empty() && !def.lastMoveWasZ) {
            const std::string targetMove = def.lastMoveWasMax ? def.lastMoveBaseId : def.lastMoveId;
            for (int i = 0; i < 4; ++i) {
                if (def.moveIds[i] == targetMove && def.pp[i] > 0) {
                    int deduct = def.pp[i] >= 2 ? 2 : def.pp[i];
                    def.pp[i] -= deduct;
                    Event a;
                    a.type = EventType::Activate;
                    a.side = foe;
                    a.otherSide = side;
                    a.moveId = id;
                    a.text = targetMove;
                    a.value = deduct;
                    Emit(a);
                    break;
                }
            }
        }
    }
    // gmaxoneblow/gmaxrapidflow/drumsolo/fireball/hydrosnipe: sin efecto extra (solo daño / reglas de escudo).
    // Pendientes (fase 2 / sistemas M1l): gmaxgravitas (Gravedad), gmaxreplenish (lastItem/bayas),
    // gmaxsnooze (yawn), gmaxmeltdown (torment), gmaxterror (trapped), gmaxcentiferno/gmaxsandblast
    // (partiallytrapped), gmaxcuddle (attract).
}

void Battle::ResolveAction(int side, int idx, const ActiveMove& amIn, bool called, const std::string& calledFrom) {
    if (winner >= 0) return;
    BattlePokemon& att = team[side][active[side]];
    if (att.fainted) return;
    if (idx < 0 || idx >= 4 || att.moveIds[idx].empty()) return;
    att.activeMoveActions++; // M1l-e: Showdown runMove incrementa al intentar moverse (antes de BeforeMove/PP/onTry)
    ActiveMove am = amIn;          // copia mutable (bypassProtect, etc.)
    MoveData& mv = am.move;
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
                am = BuildActiveMove(side, forced, i);
                break;
            }
        }
    }
    const int foe = 1 - side;
    BattlePokemon& def = team[foe][active[foe]];
    if (!called) {
        actionSelfSwitch = false;
        actionSelfSwitchKind.clear();
        actionSelfSwitchMoveId.clear();
    }
    bool presentHeal = false;
    std::string flingBerryItem;
    bool flingWhiteHerb = false;
    bool flingFlinchSecondary = false; // Fling de King's Rock/Razor Fang: flinch 100% propio (no dedupe con el objeto)
    // Se intenta un movimiento: hasta que acierte/obre efecto cuenta como fallo (moveThisTurnResult = false).
    turnMoveResult[side] = 2;
    // M1l-b: quitar destinybond (onBeforeMovePriority -1 / onMoveAborted de Showdown; silencioso en protocolo, traza
    // Volatile). Se llama en cualquier aborto de BeforeMove y al empezar un movimiento distinto de Destiny Bond.
    auto clearDestinyBond = [&]() {
        if (!att.destinyBond) return;
        att.destinyBond = false;
        if (att.hp > 0 && !att.fainted) {
            Event v;
            v.type = EventType::Volatile;
            v.side = side;
            v.otherSide = foe;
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
    auto emitCured = [&](int who, Status st, const std::string& moveId) {
        Event e;
        e.type = EventType::StatusCured;
        e.side = who;
        e.status = st;
        e.moveId = moveId;
        Emit(e);
    };
    auto emitFailed = [&](const std::string& text) {
        Event e;
        e.type = EventType::Failed;
        e.side = side;
        e.otherSide = foe;
        e.moveId = mv.id;
        e.text = text;
        Emit(e);
    };
    // AfterMoveSecondary (Showdown): Kee Berry (golpe fisico) y Maranga Berry (golpe especial) del objetivo,
    // una sola vez por movimiento y antes de AfterMoveSecondarySelf (Vidafera/Shell Bell/Throat Spray).
    auto tryKeeMaranga = [&](int targetSide) {
        BattlePokemon& t = team[targetSide][active[targetSide]];
        if (t.fainted || t.hp <= 0 || !ItemActive(t) || OpponentUnnerve(targetSide)) return;
        auto eaten = [&]() {
            t.itemId.clear();
            if (EffAbility(t) == "unburden") t.unburdenActive = true;
        };
        if (t.itemId == "keeberry" && mv.category == "Physical") {
            if (mv.id == "present" && mv.healNum > 0) return;
            eaten();
            std::map<std::string, int> b;
            b["def"] = 1;
            ApplyBoosts(targetSide, b, "keeberry", targetSide);
        } else if (t.itemId == "marangaberry" && mv.category == "Special") {
            eaten();
            std::map<std::string, int> b;
            b["spd"] = 1;
            ApplyBoosts(targetSide, b, "marangaberry", targetSide);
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
            emitCured(side, Status::Sleep, "");
        }
    }
    if (att.status == Status::Freeze) {
        // Un movimiento con flags.defrost (Scald, Rueda Fuego...) siempre puede usarse y descongela; si no, 20 %.
        if (mv.defrost || rng.RandomChance(1, 5)) {
            att.status = Status::None;
            emitCured(side, Status::Freeze, "");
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
            ApplyBoosts(side, b, "", side);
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
    if (!am.isZOrMaxPowered && def.imprison && !def.fainted && mv.id != "struggle") {
        bool knows = false;
        for (const std::string& id : def.moveIds) {
            if (id == mv.id) {
                knows = true;
                break;
            }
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
            cd.otherSide = side;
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
    if (att.destinyBond && mv.id != "destinybond") clearDestinyBond();
    // M1l-e: beforeMoveCallback de Focus Punch (Showdown runMove: va ANTES de descontar PP): si recibio dano de un
    // movimiento rival mientras preparaba, pierde el foco, no mueve y NO gasta PP (fallo para Stomping Tantrum).
    if (mv.id == "focuspunch" && att.focusPunch && att.focusPunchLost) {
        emitFailed("focuspunch");
        return;
    }
    if (att.pp[moveSlotIdx] <= 0) {
        emitFailed("nop");
        return;
    }
    att.pp[moveSlotIdx]--;
    // Pressure (onDeductPP): si el movimiento apunta a un rival vivo con Pressure, cuesta 1 PP extra (tope 0).
    if (OnTryHitTargetsFoe(mv.target) && !def.fainted && EffAbility(def) == "pressure" && att.pp[moveSlotIdx] > 0) {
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
        zp.otherSide = foe;
        zp.moveId = am.move.id;
        zp.text = am.baseMoveId;
        Emit(zp);
    }
    Event used;
    used.type = EventType::MoveUsed;
    used.side = side;
    used.otherSide = foe;
    used.moveId = am.move.id;
    if (called) used.text = calledFrom; // [from] move: Sleep Talk
    else if (am.isZ || am.isMax) used.text = am.baseMoveId;
    used.value = idx;
    Emit(used);
    if (am.isMax) {
        Event mm;
        mm.type = EventType::MaxMove;
        mm.side = side;
        mm.otherSide = foe;
        mm.moveId = am.move.id;
        mm.text = am.baseMoveId;
        mm.value = am.isGMax ? 1 : 0;
        Emit(mm);
    }
    // Z de estado: efectos de Z-Power (boost/heal/clearnegativeboost/crit2/redirect/healreplacement/curse)
    // ocurren despues de |move| y ANTES de PrepareHit/TryHit/precision (asi Z-Parting Shot contra Protect
    // deja healreplacement activo aunque el movimiento base sea bloqueado).
    if (am.isZStatus) RunZPower(side, am);

    const Weather moveWeather = EffectiveWeather();
    // M1k: climas extremos (onTryMovePriority 1): Desolate Land bloquea movimientos de Agua dañinos;
    // Primordial Sea bloquea los de Fuego dañinos (los de estado pasan). Air Lock/Cloud Nine los suprime.
    if ((moveWeather == Weather::DesolateLand && am.move.type == "water" && am.move.category != "Status") ||
        (moveWeather == Weather::PrimordialSea && am.move.type == "fire" && am.move.category != "Status")) {
        Event e;
        e.type = EventType::Failed;
        e.side = side;
        e.otherSide = foe;
        e.moveId = am.move.id;
        e.text = (moveWeather == Weather::DesolateLand) ? "desolateland" : "primordialsea";
        turnMoveResult[side] = 3; // revision M1k: Showdown deja moveThisTurnResult = null (NOT_FAIL)
        Emit(e);
        return;
    }
    // Armor Tail / Dazzling / Queenly Majesty (onFoeTryMove): bloquean movimientos de prioridad efectiva > 0 del
    // rival que apuntan al portador (tras descontar PP; sin RNG del movimiento bloqueado; no afecta a foeSide/self).
    if (OnTryHitTargetsFoe(mv.target) &&
        (EffAbility(def) == "armortail" || EffAbility(def) == "dazzling" || EffAbility(def) == "queenlymajesty") &&
        MovePriority(data, mv, att, terrain) > 0) {
        Event e;
        e.type = EventType::Failed;
        e.side = side;
        e.otherSide = foe;
        e.moveId = mv.id;
        e.text = EffAbility(def);
        Emit(e);
        return;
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
        a.otherSide = foe;
        a.moveId = "magnitude";
        a.value = mag;
        a.text = "magnitude";
        Emit(a);
    }

    // Damp (onAnyTryMove): cancela Explosion/Self-Destruct/Misty Explosion/Mind Blown de cualquier activo (incluido
    // el propio portador) antes de selfdestruct/onTry/precision: el movimiento falla sin RNG y el usuario no cae.
    if (mv.selfdestruct == "always" || mv.id == "mindblown") {
        bool dampBlocked = false;
        for (int s = 0; s < 2; ++s) {
            const BattlePokemon& q = team[s][active[s]];
            if (!q.fainted && q.hp > 0 && EffAbility(q) == "damp") { dampBlocked = true; break; }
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
        e.otherSide = foe;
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
        int side;
        bool active;
        ~SpitUpCleanup() {
            if (active) self->RemoveStockpile(side, "spitup");
        }
    } spitUpCleanup{this, side, mv.id == "spitup"};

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
        const int fidx = pendingMoveIdx[foe];
        if (pendingMove[foe] && !def.fainted && fidx >= 0 && fidx < 4 && !def.moveIds[fidx].empty()) {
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
        e.otherSide = foe;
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
            v.moveId = mv.id;
            v.text = "stall";
            v.value = 0;
            Emit(v);
            Event e;
            e.type = EventType::Failed;
            e.side = side;
            e.otherSide = foe;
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
            ApplyStatus(side, Status::Poison, true, foe, sk, "condition");
        } else if (sk == "burningbulwark") {
            ApplyStatus(side, Status::Burn, true, foe, sk, "condition");
        } else if (sk == "spikyshield") {
            int dmg = BaseMaxHp(att) / 8;
            if (dmg < 1) dmg = 1;
            IndirectDamage(side, dmg, "spikyshield");
        } else if (sk == "kingsshield") {
            std::map<std::string, int> b;
            b["atk"] = -1;
            ApplyBoosts(side, b, "kingsshield", foe);
        } else if (sk == "obstruct") {
            std::map<std::string, int> b;
            b["def"] = -2;
            ApplyBoosts(side, b, "obstruct", foe);
        } else if (sk == "silktrap") {
            std::map<std::string, int> b;
            b["spe"] = -1;
            ApplyBoosts(side, b, "silktrap", foe);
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
                a.otherSide = side;
                a.moveId = mv.id;
                a.text = "maxguard";
                Emit(a);
                turnMoveResult[side] = 3;
                return;
            }
        } else if (ShieldBlocksMove(shield, mv)) {
            Event a;
            a.type = EventType::Activate;
            a.side = foe;
            a.otherSide = side;
            a.moveId = mv.id;
            a.text = "protect";
            Emit(a);
            applyShieldContact(def.protectKind);
            turnMoveResult[side] = 3;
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
            turnMoveResult[side] = 3;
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
            e.otherSide = foe;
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
                double effWG = MoveTypeEffectivenessWeather(data, mv, CurrentTypes(data, def), weather);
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
                        h.moveId = mv.id;
                        h.value = def.hp - before;
                        Emit(h);
                    }
                }
                if (!boostStat.empty()) {
                    std::map<std::string, int> b;
                    b[boostStat] = boostAmount;
                    ApplyBoosts(foe, b, mv.id, foe);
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
        e.otherSide = foe;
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
        e.otherSide = foe;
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
            e.otherSide = foe;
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
        e.otherSide = foe;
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
        e.otherSide = foe;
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
                e.otherSide = foe;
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
                                          pendingMove[foe] && !def.fainted, am.ignoreAbility);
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
                e.otherSide = foe;
                e.moveId = mv.id;
                Emit(e);
                // Blunder Policy: solo en fallo de tirada de precision (no OHKO): consume y +2 Velocidad (Klutz lo anula).
                if (!ohkoMove && ItemActive(att) && att.itemId == "blunderpolicy") {
                    att.itemId.clear();
                    if (EffAbility(att) == "unburden") att.unburdenActive = true;
                    std::map<std::string, int> b;
                    b["spe"] = 2;
                    ApplyBoosts(side, b, "blunderpolicy", side);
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
                v.otherSide = side;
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
            a.otherSide = side;
            a.moveId = mv.id;
            a.text = mv.id == "feint" ? "feint" : "broken";
            Emit(a);
            if (def.stallTurns > 0) {
                def.stallTurns = 0;
                def.stallCounter = 0;
                Event v;
                v.type = EventType::Volatile;
                v.side = foe;
                v.otherSide = side;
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
                e.otherSide = side;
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
            h.otherSide = side;
            h.moveId = mv.id;
            h.value = def.hp - before;
            Emit(h);
            turnMoveResult[side] = 1;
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
                ApplyBoosts(side, stolen, mv.id, side);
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
                    if (st != Status::None) ApplyStatus(foe, st, false, side, mv.id, "move");
                }
                if (def.hp > 0) {
                    if (sec.volatileStatus == "flinch") {
                        // Inner Focus (onTryAddVolatile): bloquea flinch, pero el Random(100) ya se consumio.
                        // M1k: un objetivo Dynamaxed no puede hacer flinch.
                        // M1l-e: focuspunch (onTryAddVolatile) impide flincar mientras prepara Focus Punch.
                        if (EffAbility(def) != "innerfocus" && !def.dynamaxed && !def.focusPunch) def.flinch = true;
                    } else if (sec.volatileStatus == "confusion") {
                        ApplyVolatileConfusion(foe);
                    }
                    if (!sec.boosts.empty()) ApplyBoosts(foe, sec.boosts, mv.id, side);
                }
                if (!sec.selfBoosts.empty() && !att.fainted) ApplyBoosts(side, sec.selfBoosts, mv.id, side);
                // M1l-f: Spirit Shackle: su secondary {chance:100} solo tiene onHit (addVolatile trapped con trapper).
                if (mv.id == "spiritshackle" && !att.fainted) AddBoundTrap(foe, side, mv.id);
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
                for (int s = 0; s < 2; ++s) {
                    const BattlePokemon& q = team[s][active[s]];
                    if (!q.fainted && q.hp > 0 && EffAbility(q) == "damp") return true;
                }
                return false;
            };
            const auto abilityDamage = [&](int targetSide, int amount, const std::string& src) {
                if (amount <= 0) return;
                IndirectDamage(targetSide, amount, src, false); // Magic Guard / Banda Focus / Faint / onAnyFaint
            };
            // --- order 1: habilidades del defensor ---
            const std::string& dab = EffAbility(def);
            if (dab == "roughskin" || dab == "ironbarbs") {
                if (realContact && !att.fainted && att.hp > 0) {
                    int rc = BaseMaxHp(att) / 8;
                    if (rc < 1) rc = 1;
                    abilityDamage(side, rc, dab);
                }
            } else if (dab == "aftermath") {
                if (def.hp == 0 && realContact && !hasAliveDamp() && !att.fainted && att.hp > 0) {
                    int am = BaseMaxHp(att) / 4;
                    if (am < 1) am = 1;
                    abilityDamage(side, am, "aftermath");
                }
            } else if (dab == "innardsout") {
                if (def.hp == 0 && !att.fainted && att.hp > 0 && totalDamageSoFar > 0) {
                    abilityDamage(side, totalDamageSoFar, "innardsout");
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
                        ApplyStatus(side, st, false, foe, dab, "ability");
                    }
                }
            } else if (dab == "effectspore") {
                // Inmune a polvo (Planta / Overcoat / Gafas de Seguridad): no consume Random(100).
                const bool powderImmune = HasCurrentType(data, att, "grass") || EffAbility(att) == "overcoat" ||
                                          (ItemActive(att) && att.itemId == "safetygoggles");
                if (realContact && !powderImmune) {
                    const int r = rng.Random(100);
                    if (r < 11) ApplyStatus(side, Status::Sleep, false, foe, "effectspore", "ability");
                    else if (r < 21) ApplyStatus(side, Status::Paralysis, false, foe, "effectspore", "ability");
                    else if (r < 30) ApplyStatus(side, Status::Poison, false, foe, "effectspore", "ability");
                }
            } else if ((dab == "gooey" || dab == "tanglinghair") && realContact) {
                std::map<std::string, int> b;
                b["spe"] = -1;
                ApplyBoosts(side, b, dab, foe); // aunque el portador caiga; dispara Defiant/Competitive del atacante
            } else if (dab == "cottondown") {
                for (int s = 0; s < 2; ++s) {
                    if (s == foe) continue;
                    const BattlePokemon& q = team[s][active[s]];
                    if (q.fainted || q.hp <= 0) continue;
                    std::map<std::string, int> b;
                    b["spe"] = -1;
                    ApplyBoosts(s, b, "cottondown", foe);
                }
            } else if (dab == "weakarmor") {
                if (defAlive && mv.category == "Physical") {
                    std::map<std::string, int> b;
                    b["def"] = -1;
                    b["spe"] = 2;
                    ApplyBoosts(foe, b, "", foe);
                }
            } else if (dab == "stamina") {
                if (defAlive) {
                    std::map<std::string, int> b;
                    b["def"] = 1;
                    ApplyBoosts(foe, b, "", foe);
                }
            } else if (dab == "justified") {
                if (defAlive && mv.type == "dark") {
                    std::map<std::string, int> b;
                    b["atk"] = 1;
                    ApplyBoosts(foe, b, "", foe);
                }
            } else if (dab == "rattled") {
                if (defAlive && (mv.type == "dark" || mv.type == "bug" || mv.type == "ghost")) {
                    std::map<std::string, int> b;
                    b["spe"] = 1;
                    ApplyBoosts(foe, b, "", foe);
                }
            } else if (dab == "steamengine") {
                if (defAlive && (mv.type == "fire" || mv.type == "water")) {
                    std::map<std::string, int> b;
                    b["spe"] = 6;
                    ApplyBoosts(foe, b, "", foe);
                }
            } else if (dab == "watercompaction") {
                if (defAlive && mv.type == "water") {
                    std::map<std::string, int> b;
                    b["def"] = 2;
                    ApplyBoosts(foe, b, "", foe);
                }
            } else if (dab == "thermalexchange") {
                if (defAlive && mv.type == "fire") {
                    std::map<std::string, int> b;
                    b["atk"] = 1;
                    ApplyBoosts(foe, b, mv.id, side);
                }
            } else if (dab == "toxicdebris") {
                if (mv.category == "Physical") {
                    // Anade Toxic Spikes al lado del ATACANTE (source.side), hasta 2 capas; aunque el portador caiga.
                    if (sides[side].toxicspikes < 2) ApplySideCondition(side, "toxicspikes", foe, "");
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
                        ResetAbilityState(side);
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
                    ResetAbilityState(side);
                    ResetAbilityState(foe);
                    att.abilityId = dAb;
                    def.abilityId = aAb;
                    ApplyEntryAbility(foe);
                    ApplyEntryAbility(side);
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
                                ApplyStatus(foe, poisonTouch ? Status::Poison : Status::BadlyPoisoned, false, side,
                                            attackerAbilityAtHit, "ability");
                            }
                        }
                    }
                }
            }
            // Weakness Policy: supereficaz neto, no dano fijo y el portador sigue vivo (useItem falla a 0 PS).
            if (!fixedDamage && def.hp > 0 && typeEff > 1.0 && ItemActive(def) && def.itemId == "weaknesspolicy") {
                ConsumeUseItem(foe, "weaknesspolicy", data.items.at("weaknesspolicy").boosts);
            }
            // Reacciones por tipo del golpe (si el portador sobrevivio).
            if (def.hp > 0 && ItemActive(def)) {
                if (def.itemId == "absorbbulb" && mv.type == "water") ConsumeUseItem(foe, "absorbbulb", data.items.at("absorbbulb").boosts);
                else if (def.itemId == "luminousmoss" && mv.type == "water") ConsumeUseItem(foe, "luminousmoss", data.items.at("luminousmoss").boosts);
                else if (def.itemId == "cellbattery" && mv.type == "electric") ConsumeUseItem(foe, "cellbattery", data.items.at("cellbattery").boosts);
                else if (def.itemId == "snowball" && mv.type == "ice") ConsumeUseItem(foe, "snowball", data.items.at("snowball").boosts);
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
                bde.otherSide = foe;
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
                if (mv.selfChance < 0 || selfRoll < mv.selfChance) ApplyBoosts(side, mv.selfBoosts, mv.id, side);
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
                    ApplyBoosts(side, sec.selfBoosts, mv.id, side);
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
                zb.otherSide = side;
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
                ApplySubstituteDamage(side, foe, mv, dmg);
                if (finalGambitFaint) {
                    Event ff;
                    ff.type = EventType::Faint;
                    ff.side = side;
                    Emit(ff);
                    OnAnyFaint(side);
                }
                turnMoveResult[side] = 1;
                applySubMoveEffects(); // secondaries/King's Rock/Razor Fang tambien contra el sustituto (Random(100))
                if (!sheerForceMove && !att.fainted && ItemActive(att) && att.itemId == "throatspray" && mv.sound) {
                    ConsumeUseItem(side, "throatspray", data.items.at("throatspray").boosts);
                }
                if (!sheerForceMove) ApplyLifeOrbRecoil(side); // AfterMoveSecondarySelf: el movimiento tuvo exito
                return;
            }
            // Endure (onDamagePriority -10) antes que Sturdy (-30) y Banda Focus (-40): si el dano es letal y hay
            // Endure activo, se activa Endure y el dano queda en hp - 1 (Sturdy/Banda Focus no se gastan).
            if (def.protectKind == "endure" && dmg >= def.hp) {
                Event ea;
                ea.type = EventType::Activate;
                ea.side = foe;
                ea.otherSide = side;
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
            fd.otherSide = side;
            fd.moveId = mv.id;
            fd.value = dealtFix;
            Emit(fd);
            if (finalGambitFaint) {
                Event ff;
                ff.type = EventType::Faint;
                ff.side = side;
                Emit(ff);
                OnAnyFaint(side);
            }
            def.hurtThisTurn = true;
            def.hitByFoeThisTurn = true;
            // M1l-e: evento Hit de focuspunch: un movimiento danino que acierta al usuario le hace perder el foco.
            if (def.focusPunch) def.focusPunchLost = true;
            // El dano fijo tambien cuenta como golpe recibido para Rage Fist (Showdown hitStepMoveHitLoop).
            def.timesAttacked++;
            RecordFoeDamage(foe, mv, dealtFix);
            turnMoveResult[side] = 1;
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
                    ApplyBoosts(foe, b, "", foe);
                }
            }
            def.healBerryBlock = false;
            if (!sheerForceMove) tryKeeMaranga(foe);
            if (def.hp == 0) {
                NoteFaint(foe);
                def.fainted = true;
                Event f;
                f.type = EventType::Faint;
                f.side = foe;
                Emit(f);
                // M1l-b: Destiny Bond (onFaint): si el objetivo cae por este movimiento rival, el atacante tambien cae
                // (salvo que el atacante este Dynamaxed: Showdown lo hace inmune a Destiny Bond).
                if (def.destinyBond && !att.dynamaxed) {
                    Event a;
                    a.type = EventType::Activate;
                    a.side = foe;
                    a.otherSide = side;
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
                        Emit(fa);
                    }
                }
                OnAnyFaint(foe);
            }
            if (att.fainted || def.fainted) CheckWinner();
            if (def.fainted) OnSourceAfterFaint(side);
            // M1k: efectos de Max (si alguno tuviera dano fijo).
            if (am.isMax) ApplyMaxEffects(side, am, 1);
            // AfterMoveSecondarySelf: Shell Bell (totalDamage/8), Throat Spray (movimientos con sound) y Vidafera.
            // Se omite entero con Sheer Force (AfterMoveSecondarySelf no corre si move.hasSheerForce y el usuario
            // tiene Sheer Force).
            if (!sheerForceMove && !att.fainted && ItemActive(att) && att.itemId == "shellbell" && dealtFix > 0) {
                int heal = dealtFix / 8;
                if (heal < 1) heal = 1;
                HealMon(side, heal, "shellbell");
            }
            if (!sheerForceMove && !att.fainted && ItemActive(att) && att.itemId == "throatspray" && mv.sound) {
                ConsumeUseItem(side, "throatspray", data.items.at("throatspray").boosts);
            }
            // Vidasfera (AfterMoveSecondarySelf): tambien con dano fijo y aunque el golpe decida el combate.
            if (!sheerForceMove) ApplyLifeOrbRecoil(side);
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
        mctx.targetWillMove = pendingMove[foe] && !def.fainted;
        mctx.magnitudeBp = magnitudeBp;
        // Beat Up (onModifyMove): aliados elegibles = usuario siempre + aliados no debilitados y sin estado, en el
        // orden de side.pokemon de Showdown (partyOrder: activo en [0], swaps al cambiar). BP por golpe = 5 + base Atk/10.
        const bool beatUpMove = (mv.id == "beatup");
        std::vector<int> beatUpAllies;
        if (beatUpMove) {
            for (int partyIdx : partyOrder[side]) {
                const BattlePokemon& p = team[side][partyIdx];
                if (partyIdx == active[side] || (!p.fainted && p.status == Status::None)) beatUpAllies.push_back(partyIdx);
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
        double eff = MoveTypeEffectivenessWeather(data, mv, defTypesNow, weather);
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
                                                                  pendingMove[foe] && !def.fainted, am.ignoreAbility));
                }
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
            // Analytic: ningun otro activo (el rival) tiene movimiento pendiente en la cola.
            field.analyticActive = !(pendingMove[foe] && !def.fainted);
            int dmg = CalcDamageEx(data, att, def, am, crit, roll, bp, EffectiveWeather(), field, dctx);

            // M1k: Z/Max que atraviesan Protect emiten -zbroken.
            if (dctx.bypassProtect) {
                Event zb;
                zb.type = EventType::ZBroken;
                zb.side = foe;
                zb.otherSide = side;
                zb.moveId = mv.id;
                Emit(zb);
            }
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
            // Sustituto (onTryPrimaryHit, prioridad -1): si el objetivo tiene sustituto y el movimiento no lo
            // ignora (flags.bypasssub; Infiltrator no modelado), el golpe va al sustituto. Critico y randomizer
            // ya se consumieron igual que en un golpe normal (getDamage de Showdown se llama completo).
            if (hitSubNow) {
                ApplySubstituteDamage(side, foe, mv, dmg);
                ++subHits;
                turnMoveResult[side] = 1;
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
                ea.otherSide = side;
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
            d.otherSide = side;
            d.moveId = mv.id;
            d.value = dmg;
            Emit(d);
            // Veces que le han acertado ataques (Rage Fist), una por golpe como Showdown; dano del rival este turno.
            def.timesAttacked++;
            def.hurtThisTurn = true;
            def.hitByFoeThisTurn = true;
            if (def.focusPunch) def.focusPunchLost = true; // M1l-e: Hit event de focuspunch (rompe el foco)
            RecordFoeDamage(foe, mv, dealt);
            turnMoveResult[side] = 1;
            // Anger Point (Hit): si el golpe fue critico y el portador sigue vivo, Atk +12 (tope +6).
            if (crit && def.hp > 0 && EffAbility(def) == "angerpoint") {
                std::map<std::string, int> b;
                b["atk"] = 12;
                ApplyBoosts(foe, b, "", foe);
            }
            // onHit de Fling: baya arrojada (se come en el objetivo: Sitrus/Lum/Oran modeladas) o White Herb
            // (quita bajadas de etapas del objetivo en silencio).
            if (!flingBerryItem.empty()) {
                EatFlingBerry(foe, side, flingBerryItem);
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
                HealMon(foe, eh, "enigmaberry");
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
                    emitCured(foe, Status::Sleep, mv.id);
                } else if (mv.id == "smellingsalts" && def.status == Status::Paralysis) {
                    def.status = Status::None;
                    emitCured(foe, Status::Paralysis, mv.id);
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
                AddBoundTrap(side, foe, mv.id);
                AddBoundTrap(foe, side, mv.id);
            } else if (mv.id == "thousandwaves") {
                if (!att.fainted) AddBoundTrap(foe, side, mv.id);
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
                    EatBerryOn(side, item, mv.id);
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
                def.partialTrapSourceTeam = active[side];
                Event a;
                a.type = EventType::Activate;
                a.side = foe;
                a.otherSide = side;
                a.moveId = mv.id;
                a.text = "partiallytrapped";
                a.value = turns;
                Emit(a);
                Event v;
                v.type = EventType::Volatile;
                v.side = foe;
                v.otherSide = side;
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
                if (selfChance < 0 || selfRoll < selfChance) ApplyBoosts(side, mv.selfBoosts, mv.id, side);
            }
            runSecondaries();
            // M1l-e: forceSwitch (phazing: Dragon Tail, Circle Throw): Showdown lo resuelve dentro de spreadMoveHit,
            // tras el dano/efectos y ANTES de DamagingHit (Casco Dentado). Se marca el flag si el objetivo sigue
            // vivo, el usuario sigue vivo en este punto y hay banca; el drag se ejecuta al final de la accion
            // (aunque luego el usuario caiga por Casco Dentado, como en Showdown 0.11.11). Si el golpe fue al
            // sustituto no se llega aqui (continue arriba) y no hay arrastre.
            if (mv.forceSwitch && def.hp > 0 && !att.fainted && AnyAliveBench(foe)) def.forceSwitchFlag = true;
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
            RunSpinCleanup(side, mv.id);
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
                if (!am.sheerForce) ApplySideCondition(foe, "stealthrock", side, mv.id);
            } else if (mv.id == "ceaselessedge") {
                if (!am.sheerForce) ApplySideCondition(foe, "spikes", side, mv.id);
            } else if (mv.id == "coreenforcer") {
                TryGastroAcid(side, foe);
            } else if (mv.id == "fellstinger") {
                // onAfterMoveSecondarySelf: +3 Atk si el objetivo cae con el golpe.
                if (def.fainted || def.hp <= 0) {
                    std::map<std::string, int> b;
                    b["atk"] = 3;
                    ApplyBoosts(side, b, mv.id, side);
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
                ApplyBoosts(side, drop, mv.id, side);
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
            emitCured(foe, Status::Freeze, mv.id);
        }
        if (def.hp == 0) {
            NoteFaint(foe);
            def.fainted = true;
            Event f;
            f.type = EventType::Faint;
            f.side = foe;
            Emit(f);
            // M1l-b: Destiny Bond (onFaint): si el objetivo cae por este movimiento rival, el atacante tambien cae
            // (salvo que el atacante este Dynamaxed: Showdown lo hace inmune a Destiny Bond).
            if (def.destinyBond && !att.dynamaxed) {
                Event a;
                a.type = EventType::Activate;
                a.side = foe;
                a.otherSide = side;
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
                    Emit(fa);
                }
            }
            OnAnyFaint(foe);
        }
        if (att.fainted || def.fainted) CheckWinner();
        if (def.fainted) OnSourceAfterFaint(side);
        // selfBoost (Scale Shot, Clanging Scales...): una sola vez tras acertar el movimiento y sin tirada, pero
        // Showdown no lo aplica si el movimiento debilita al objetivo (moveResult falso). Se aplica tambien si
        // el golpe fue absorbido por el sustituto (moveResult true).
        if ((hitsDone > 0 || subHits > 0) && !att.fainted && !def.fainted && !mv.selfBoostBoosts.empty()) {
            ApplyBoosts(side, mv.selfBoostBoosts, mv.id, side);
        }
        // M1k: efectos de Max/G-Max (self.onHit / onHit) si el movimiento ha golpeado con dano.
        // Revision M1k: Z/Max que atraviesan un escudo disparan tambien su efecto de contacto (onHit del escudo).
        if (!bypassedShield.empty() && (hitsDone > 0 || subHits > 0) && !att.fainted) applyShieldContact(bypassedShield);
        if (am.isMax && (hitsDone > 0 || subHits > 0)) ApplyMaxEffects(side, am, hitsDone + subHits);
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
                    IndirectDamage(side, heal, "liquidooze");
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
                    ApplyBoosts(foe, b, "", foe);
                }
            }
            if (!sheerForceMove && hitsDone > 0) tryKeeMaranga(foe);
        }
        def.healBerryBlock = false;
        // AfterMoveSecondarySelf: Shell Bell (totalDamage/8, min 1) y Throat Spray (movimientos con sound). Se omite
        // entero con Sheer Force (AfterMoveSecondarySelf no corre si move.hasSheerForce y el usuario tiene Sheer Force).
        if (!sheerForceMove && hitsDone > 0 && !att.fainted && ItemActive(att) && att.itemId == "shellbell" && totalActual > 0) {
            int heal = totalActual / 8;
            if (heal < 1) heal = 1;
            HealMon(side, heal, "shellbell");
        }
        if (!sheerForceMove && hitsDone > 0 && !att.fainted && ItemActive(att) && att.itemId == "throatspray" && mv.sound) {
            ConsumeUseItem(side, "throatspray", data.items.at("throatspray").boosts);
        }
        // Vidasfera (AfterMoveSecondarySelf): retroceso 1/10 tras el movimiento aunque el golpe decida el combate
        // (sonda life_orb_ko) o lo absorba el sustituto (moveResult true); Magic Guard lo bloquea; Sheer Force lo
        // omite (pero mantiene el +5324/4096 de dano); Klutz la anula.
        if (!sheerForceMove && (hitsDone > 0 || subHits > 0)) ApplyLifeOrbRecoil(side);
        // M1l-e: selfSwitch (U-turn, Volt Switch, Flip Turn): pivote solo si el movimiento tuvo exito (dano real o
        // al sustituto) y el usuario sigue vivo (si cae por Casco Dentado/Vidasfera/retroceso no hay pivote; si
        // debilita al objetivo, si lo hay). Un Z/Max no conserva selfSwitch en su ActiveMove.
        if (mv.selfSwitch && (hitsDone > 0 || subHits > 0) && !att.fainted && AnyAliveBench(side)) {
            actionSelfSwitch = true;
            actionSelfSwitchKind = mv.selfSwitchKind.empty() ? "true" : mv.selfSwitchKind;
            actionSelfSwitchMoveId = mv.id;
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

    // M1l-b: onTryHit de Yawn (dentro de spreadMoveHit, antes de la intercepcion del sustituto): falla si el
    // objetivo ya tiene estado primario (accuracy true: sin tirada). Un objetivo sin estado pero con sustituto cae
    // en la intercepcion del sustituto (mas abajo).
    if (mv.id == "yawn" && OnTryHitTargetsFoe(mv.target) && def.status != Status::None) {
        Event e;
        e.type = EventType::Failed;
        e.side = side;
        e.otherSide = foe;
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
            e.otherSide = foe;
            e.moveId = mv.id;
            e.text = "substitute";
            Emit(e);
            return;
        }
        if (att.stats[StatHp] <= 1 || att.hp <= att.stats[StatHp] / 4) {
            Event e;
            e.type = EventType::Failed;
            e.side = side;
            e.otherSide = foe;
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
        e.otherSide = foe;
        e.moveId = mv.id;
        e.text = "substitute";
        Emit(e);
        turnMoveResult[side] = 1;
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
        turnMoveResult[side] = 1;
        if (!att.fainted) {
            actionSelfSwitch = true;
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
            e.otherSide = foe;
            e.moveId = mv.id;
            e.text = "already";
            Emit(e);
            return;
        }
        def.leechSeed = true;
        Event v;
        v.type = EventType::Volatile;
        v.side = foe;
        v.otherSide = side;
        v.moveId = mv.id;
        v.text = "leechseed";
        v.value = 1;
        Emit(v);
        turnMoveResult[side] = 1;
        return;
    }
    if (mv.id == "curse") {
        if (!HasCurrentType(data, att, "ghost")) {
            // onModifyMove/onTryHit/onHit de Showdown para usuario no Fantasma: move.target = self, sin volatil;
            // move.self = {spe:-1, atk:1, def:1}; selfDrops consume Random(100) siempre (aunque este al tope).
            rng.Random(100);
            std::map<std::string, int> b;
            b["spe"] = -1;
            ApplyBoosts(side, b, mv.id, side);
            b.clear();
            b["atk"] = 1;
            ApplyBoosts(side, b, mv.id, side);
            b.clear();
            b["def"] = 1;
            ApplyBoosts(side, b, mv.id, side);
            turnMoveResult[side] = 1;
            return;
        }
        // Usuario Fantasma: onTryHit falla si el objetivo ya tiene curse; runMoveEffects aplica curse al objetivo
        // y onHit hace directDamage(floor(maxPS/2), source, source) al usuario (puede debilitarlo, verificado).
        if (def.cursed) {
            Event e;
            e.type = EventType::Failed;
            e.side = side;
            e.otherSide = foe;
            e.moveId = mv.id;
            e.text = "already";
            Emit(e);
            return;
        }
        def.cursed = true;
        Event v;
        v.type = EventType::Volatile;
        v.side = foe;
        v.otherSide = side;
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
        d.otherSide = foe;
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
            Emit(f);
            OnAnyFaint(side);
            CheckWinner();
        }
        turnMoveResult[side] = 1;
        return;
    }
    if (mv.id == "perishsong") {
        bool result = false;
        bool message = false;
        for (int s2 = 0; s2 < 2; ++s2) {
            BattlePokemon& m = team[s2][active[s2]];
            if (m.fainted) continue;
            // Soundproof: solo inmuniza al rival (onTryHit comprueba target !== source; el usuario no se autobloquea).
            if (s2 != side && EffAbility(m) == "soundproof") {
                Event e;
                e.type = EventType::Failed;
                e.side = side;
                e.otherSide = s2;
                e.moveId = mv.id;
                e.text = "abilityimmune";
                Emit(e);
                result = true;
                continue;
            }
            // Good as Gold (onTryHit de Showdown tambien en objetivos "all"): el rival inmune no recibe perishsong.
            if (s2 != side && EffAbility(m) == "goodasgold") {
                Event e;
                e.type = EventType::Failed;
                e.side = side;
                e.otherSide = s2;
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
            v.side = s2;
            v.otherSide = side;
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
            e.otherSide = foe;
            e.moveId = mv.id;
            e.text = "perishsong";
            Emit(e);
            return;
        }
        if (message) {
            Event a;
            a.type = EventType::Activate;
            a.side = side;
            a.otherSide = foe;
            a.moveId = mv.id;
            a.text = "perishsong";
            Emit(a);
        }
        turnMoveResult[side] = 1;
        // AfterMoveSecondarySelf: Throat Spray con movimientos sound (revision M1l-b: Perish Song tiene flags.sound).
        if (!att.fainted && att.itemId == "throatspray" && mv.sound) {
            ConsumeUseItem(side, "throatspray", data.items.at("throatspray").boosts);
        }
        return;
    }
    if (mv.id == "destinybond") {
        att.destinyBond = true;
        Event v;
        v.type = EventType::Volatile;
        v.side = side;
        v.otherSide = foe;
        v.moveId = mv.id;
        v.text = "destinybond";
        v.value = 1;
        Emit(v);
        turnMoveResult[side] = 1;
        return;
    }
    if (mv.id == "yawn") {
        if (def.yawnTurns > 0) {
            Event e;
            e.type = EventType::Failed;
            e.side = side;
            e.otherSide = foe;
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
        if (ab == "insomnia" || ab == "vitalspirit" || ab == "sweetveil" || ab == "purifyingsalt") {
            Event e;
            e.type = EventType::Failed;
            e.side = side;
            e.otherSide = foe;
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
        if (ab == "flowerveil" && HasCurrentType(data, def, "grass")) {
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
            e.otherSide = foe;
            e.moveId = mv.id;
            e.text = "electricterrain";
            Emit(e);
            return;
        }
        def.yawnTurns = 2;
        Event v;
        v.type = EventType::Volatile;
        v.side = foe;
        v.otherSide = side;
        v.moveId = mv.id;
        v.text = "yawn";
        v.value = 2;
        Emit(v);
        turnMoveResult[side] = 1;
        return;
    }
    if (mv.id == "taunt") {
        if (def.tauntTurns > 0) {
            Event e;
            e.type = EventType::Failed;
            e.side = side;
            e.otherSide = foe;
            e.moveId = mv.id;
            e.text = "already";
            Emit(e);
            return;
        }
        // onStart: duration 3 (+1 si el objetivo ya actuo este turno / no le queda movimiento pendiente y activeTurns > 0).
        int turns = 3;
        if (def.activeTurns > 0 && !pendingMove[foe]) turns++;
        def.tauntTurns = turns;
        Event v;
        v.type = EventType::Volatile;
        v.side = foe;
        v.otherSide = side;
        v.moveId = mv.id;
        v.text = "taunt";
        v.value = turns;
        Emit(v);
        turnMoveResult[side] = 1;
        return;
    }
    if (mv.id == "encore") {
        // onStart de Showdown: falla si el objetivo esta Dynamaxed; si el ultimo movimiento fue Max se usa su
        // movimiento base; falla con Z-moves (isZ), flags.failencore, sin ranura o sin PP; ya encorado falla.
        std::string candidate = def.lastMoveId;
        bool ok = def.encoreTurns == 0 && !def.dynamaxed;
        if (ok && def.lastMoveWasZ) ok = false;
        if (ok && def.lastMoveWasMax && !def.lastMoveBaseId.empty()) candidate = def.lastMoveBaseId;
        int slot = -1;
        if (ok) {
            slot = FindMoveSlot(def, candidate);
            if (slot < 0 || def.pp[slot] <= 0) {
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
        if (!pendingMove[foe]) turns++;
        def.encoreMoveId = candidate;
        def.encoreTurns = turns;
        Event v;
        v.type = EventType::Volatile;
        v.side = foe;
        v.otherSide = side;
        v.moveId = mv.id;
        v.text = "encore";
        v.value = turns;
        Emit(v);
        turnMoveResult[side] = 1;
        return;
    }
    if (mv.id == "disable") {
        // onTryHit/onStart de Showdown: falla si no hay ultimo movimiento, si fue Struggle/Z/Max powered o si la
        // ranura no tiene PP; ya deshabilitado falla.
        const int slot = FindMoveSlot(def, def.lastMoveId);
        bool validLast = slot >= 0 && def.lastMoveId != "struggle" && !def.lastMoveWasZ && !def.lastMoveWasMax;
        if (validLast) {
            const MoveData& lastMv = data.Move(def.lastMoveId);
            if (lastMv.isZ || lastMv.isMax) validLast = false;
        }
        const bool ok = validLast && def.disableTurns == 0 && def.pp[slot] > 0;
        if (!ok) {
            emitFailed("disable");
            return;
        }
        // onStart: duration 5; si al objetivo le queda movimiento pendiente (queue.willMove) duration-- (4).
        int turns = 5;
        if (pendingMove[foe]) turns--;
        def.disableMoveId = def.lastMoveId;
        def.disableTurns = turns;
        Event v;
        v.type = EventType::Volatile;
        v.side = foe;
        v.otherSide = side;
        v.moveId = mv.id;
        v.text = "disable";
        v.value = turns;
        Emit(v);
        turnMoveResult[side] = 1;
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
            e.otherSide = foe;
            e.moveId = mv.id;
            e.text = "already";
            Emit(e);
            return;
        }
        def.torment = true;
        Event v;
        v.type = EventType::Volatile;
        v.side = foe;
        v.otherSide = side;
        v.moveId = mv.id;
        v.text = "torment";
        v.value = 1;
        Emit(v);
        turnMoveResult[side] = 1;
        return;
    }
    if (mv.id == "imprison") {
        if (att.imprison) {
            Event e;
            e.type = EventType::Failed;
            e.side = side;
            e.otherSide = foe;
            e.moveId = mv.id;
            e.text = "already";
            Emit(e);
            return;
        }
        att.imprison = true;
        Event v;
        v.type = EventType::Volatile;
        v.side = side;
        v.otherSide = foe;
        v.moveId = mv.id;
        v.text = "imprison";
        v.value = 1;
        Emit(v);
        turnMoveResult[side] = 1;
        return;
    }

    bool didSomething = false;
    bool statusMoveFailed = false;
    // Stockpile / Swallow (M1l-d): accuracy true, objetivo propio, sin tiradas.
    if (mv.id == "stockpile") {
        AddStockpile(side);
        turnMoveResult[side] = 1;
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
                h.otherSide = foe;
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
            e.otherSide = foe;
            e.moveId = mv.id;
            e.text = "heal";
            Emit(e);
        }
        RemoveStockpile(side, "swallow");
        turnMoveResult[side] = 1;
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
            // AfterBoost (Showdown boost()): Mirror Herb del rival acumula el delta positivo real.
            BattlePokemon& mir = team[foe][active[foe]];
            if (mir.itemId == "mirrorherb" && !mir.fainted && mir.hp > 0) {
                mir.mirrorHerbBoosts[StatAtk] += delta;
                mir.mirrorHerbReady = true;
            }
        }
        didSomething = true;
    } else if (mv.id == "rest") {
        // onHit: setStatus("slp", source, move) (consume Random(2,5) en slp.onStart), luego time=3 y heal(maxhp).
        if (!ApplyStatus(side, Status::Sleep)) return; // Sweet Veil / terreno electrico o niebla: setStatus interrumpido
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
        ResolveAction(side, pick, cam, true, "sleeptalk");
        return; // turnMoveResult[side] queda con el resultado del movimiento llamado (Showdown useMove)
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
        if (wishSlot[side].active) {
            emitFailed("noeffect");
            return;
        }
        wishSlot[side].active = true;
        wishSlot[side].heal = att.stats[StatHp] / 2;
        wishSlot[side].startingTurn = turnCount % 256;
        wishSlot[side].wisher = att.speciesId;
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
            if (!healingWishSlot[side]) {
                healingWishSlot[side] = true;
                added = true;
                slotConditionOrder[side].push_back("healingwish");
            }
        } else {
            if (!lunarDanceSlot[side]) {
                lunarDanceSlot[side] = true;
                added = true;
                slotConditionOrder[side].push_back("lunardance");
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
        turnMoveResult[side] = added ? 1 : 2;
        return;
    }
    // --- M1l-f: movimientos de estado de trapping, objetos, soporte y cura ---
    {
        // Trapping familiar: Mean Look / Block / Spider Web -> volatil "trapped" ligado al usuario (onHit).
        if (mv.id == "meanlook" || mv.id == "block" || mv.id == "spiderweb") {
            if (AddBoundTrap(foe, side, mv.id)) didSomething = true;
        } else if (mv.id == "octolock") {
            // volatil octolock: onStart -start target move: Octolock [of] source. Si ya lo tiene, addVolatile falla.
            BattlePokemon& t = team[foe][active[foe]];
            if (!t.fainted && t.hp > 0 && t.octolockMove.empty()) {
                t.octolockMove = "octolock";
                t.octolockSourceSide = side;
                t.octolockSourceTeam = active[side];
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
            BattlePokemon& t = team[foe][active[foe]];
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
            BattlePokemon& t = team[foe][active[foe]];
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
            BattlePokemon& t = team[foe][active[foe]];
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
                HealMon(side, (att.stats[StatHp] + 1) / 2, mv.id);
                didSomething = true;
            }
        } else if (mv.id == "strengthsap") {
            // onHit: falla si Atk del objetivo esta en -6; baja Atk -1 y cura al usuario la stat Atk del objetivo
            // (con etapas, sin modificadores de habilidad/objeto). Exito si bajo o curo. Liquid Ooze del objetivo
            // convierte la curacion en dano al usuario con la cantidad base (sin Big Root) aunque este a PS lleno.
            BattlePokemon& t = team[foe][active[foe]];
            if (t.boosts[StatAtk] > -6) {
                const int atkStat = StagedStat(t, StatAtk);
                std::map<std::string, int> drop;
                drop["atk"] = -1;
                const bool lowered = ApplyBoosts(foe, drop, mv.id, side);
                int healed = 0;
                if (EffAbility(t) == "liquidooze") {
                    IndirectDamage(side, atkStat, "liquidooze");
                } else {
                    int amount = atkStat;
                    if (ItemActive(att) && att.itemId == "bigroot") amount = ModifyDamage(amount, 5324);
                    healed = HealMon(side, amount, mv.id);
                }
                if (lowered || healed > 0) didSomething = true;
            }
        } else if (mv.id == "tidyup") {
            // onHit: quita sustitutos de ambos activos, quita trampas (spikes, toxicspikes, stealthrock, stickyweb,
            // gmaxsteelsurge) del lado propio y del rival (primero propio); -activate si limpio algo; +1 Atk/+1 Vel.
            bool success = false;
            for (int s = 0; s < 2; ++s) {
                BattlePokemon& t = team[s][active[s]];
                if (!t.fainted && t.subHp >= 0) {
                    t.subHp = -1;
                    Event v;
                    v.type = EventType::Volatile;
                    v.side = s;
                    v.otherSide = side;
                    v.moveId = mv.id;
                    v.text = "substitute";
                    v.value = 0;
                    Emit(v);
                    success = true;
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
            const bool boosted = ApplyBoosts(side, b, mv.id, side);
            if (success || boosted) didSomething = true;
        } else if (mv.id == "takeheart") {
            // onHit: +1 SpA y +1 SpD; despues cura el estado. Exito si subio algo o curo.
            std::map<std::string, int> b;
            b["spa"] = 1;
            b["spd"] = 1;
            const bool boosted = ApplyBoosts(side, b, mv.id, side);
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
            const int healed = HealMon(side, amount, mv.id);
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
            // Curan al objetivo (el rival en individuales): Floral 50 % (ceil) o modify 0.667 en Grassy Terrain;
            // Heal Pulse 50 % (ceil) o modify 0.75 con Mega Launcher. Sobre baseMaxHp.
            BattlePokemon& t = team[foe][active[foe]];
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
                e.otherSide = foe;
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
            h.side = foe;
            h.otherSide = side;
            h.moveId = mv.id;
            h.value = t.hp - before;
            Emit(h);
            didSomething = true;
        } else if (mv.id == "clangoroussoul" || mv.id == "filletaway") {
            // onTryHit: aplica boosts; si no subio nada (todo +6) devuelve null (falla sin coste); si subio, onHit
            // directDamage(floor(maxPS*33/100) o floor(maxPS/2)).
            if (ApplyBoosts(side, mv.boosts, mv.id, side)) {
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
            BattlePokemon& t = team[foe][active[foe]];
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
            BattlePokemon& t = team[foe][active[foe]];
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
    if (mv.id == "partingshot") {
        // onHit de Parting Shot: Atk -1 y SpA -1 al objetivo; si algo baja (y hay banca) autoconmuta. Si no baja
        // nada (objetivo a -6 o Clear Amulet) Showdown NO da el movimiento por fallido (damage 0) y no pivotea.
        std::map<std::string, int> drop;
        drop["atk"] = -1;
        drop["spa"] = -1;
        const bool changed = ApplyBoosts(tgt, drop, mv.id, side);
        didSomething = true;
        selfSwitchAllowed = changed;
    }
    // M1l-e: phazing de estado (Roar, Whirlwind): forceSwitch; exige objetivo vivo y banca viva en su lado; si no
    // hay banca el movimiento falla (-fail, fallido, sin tiradas); si la hay marca forceSwitchFlag (drag al final).
    if (mv.forceSwitch && mv.category == "Status") {
        if (def.hp > 0 && !def.fainted && AnyAliveBench(foe)) {
            def.forceSwitchFlag = true;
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
        sc.moveId = mv.id;
        sc.text = "matblock";
        sc.value = 1;
        Emit(sc);
        didSomething = true;
    }
    if (mv.id == "haze") {
        // onHitField de Haze: limpia todas las etapas de ambos activos.
        for (int s = 0; s < 2; ++s) {
            BattlePokemon& p = team[s][active[s]];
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
        if (ApplyBoosts(tgt, boostsToApply, mv.id, side)) didSomething = true;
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
            a.otherSide = foe;
            a.moveId = mv.id;
            a.text = "fairylock";
            a.value = 1;
            Emit(a);
            didSomething = true;
        }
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
            if (!team[tgt][active[tgt]].dynamaxed) {
                if (EffAbility(team[tgt][active[tgt]]) != "innerfocus") {
                    team[tgt][active[tgt]].flinch = true;
                }
                didSomething = true;
            }
        } else if (mv.volatileStatus == "focusenergy") {
            // Focus Energy (y Lansat Berry): volatil focusenergy (+2 critRatio hasta cambiar).
            BattlePokemon& t = team[tgt][active[tgt]];
            if (!t.fainted) {
                t.focusEnergy = true;
                didSomething = true;
            }
        } else if (IsShieldKind(mv.volatileStatus)) {
            // Familia Protect/Detect/escudos y Endure: el escudo dura 1 turno (se limpia en el residual) y el
            // onHit del movimiento anade o reinicia stall (duracion 2; contador 3 -> 9 -> ... -> 729).
            BattlePokemon& self = team[tgt][active[tgt]];
            self.protectKind = mv.volatileStatus;
            Event v;
            v.type = EventType::Volatile;
            v.side = tgt;
            v.otherSide = side;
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
            sv.otherSide = side;
            sv.moveId = mv.id;
            sv.text = "stall";
            sv.value = self.stallCounter;
            Emit(sv);
            didSomething = true;
        } else if (mv.volatileStatus == "substitute") {
            // onStart: fija el PS del sustituto (floor(maxPS/4)), emite Volatile y quita partiallytrapped
            // en silencio; onHit: directDamage(floor(maxPS/4)) sin evento Damage de Showdown ni bayas.
            BattlePokemon& self = team[tgt][active[tgt]];
            self.subHp = self.stats[StatHp] / 4;
            Event v;
            v.type = EventType::Volatile;
            v.side = tgt;
            v.otherSide = side;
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
                pv.otherSide = side;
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
                d.otherSide = side;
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
            BattlePokemon& t = team[tgt][active[tgt]];
            if (!t.fainted && !t.gastroacid) {
                t.gastroacid = true;
                Event v;
                v.type = EventType::Volatile;
                v.side = tgt;
                v.otherSide = side;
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
            if (ApplyStatus(tgt, st, false, side, mv.id, "move")) didSomething = true;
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
        if (ApplySideCondition(tgt, mv.sideCondition, side, mv.id)) didSomething = true;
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
        if (team[tgt][active[tgt]].subHp < 0 && ApplyBoosts(tgt, evaDrop, mv.id, side)) ok = true;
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
                                  mv.volatileStatus == "focusenergy" || modeledShield ||
                                  mv.volatileStatus == "substitute" || modeledM1lf ||
                                  !mv.status.empty() || modeledSide || !mv.weather.empty() ||
                                  !mv.terrain.empty() || chilly || mv.id == "defog" ||
                                  mv.id == "partingshot" || mv.id == "haze" ||
                                  mv.id == "rest" || mv.id == "sleeptalk" || mv.id == "painsplit" ||
                                  mv.id == "bellydrum" || mv.id == "healbell" || mv.id == "aromatherapy" ||
                                  mv.id == "wish" || mv.id == "healingwish" || mv.id == "lunardance" ||
                                  mv.forceSwitch || mv.id == "teleport" || mv.id == "batonpass" ||
                                  mv.id == "revivalblessing" || mv.id == "matblock";
    if (!hasModeledEffect) {
        // Sin efectos modelados (Splash, Celebrate, ...): en Showdown no cuentan como movimiento fallido.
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
        const bool isRevival = mv.id == "revivalblessing";
        const bool selfSwitchOk = (chilly ? chillySelfSwitch : (mv.selfSwitch && selfSwitchAllowed));
        if (selfSwitchOk && !att.fainted && (isRevival || AnyAliveBench(side))) {
            actionSelfSwitch = true;
            if (actionSelfSwitchKind.empty()) {
                actionSelfSwitchKind = (mv.selfSwitchKind == "copyvolatile" || mv.selfSwitchKind == "shedtail")
                                           ? mv.selfSwitchKind
                                           : "true";
            }
            if (actionSelfSwitchMoveId.empty()) actionSelfSwitchMoveId = mv.id;
        }
    }
    // AfterMoveSecondarySelf (Throat Spray): movimiento de estado con exito y flags.sound (Howl, Noble Roar...).
    if (turnMoveResult[side] == 1 && ItemActive(att) && att.itemId == "throatspray" && mv.sound && !att.fainted) {
        ConsumeUseItem(side, "throatspray", data.items.at("throatspray").boosts);
    }
}

void Battle::ApplyEndOfTurn() {
    // --- Clima (Showdown onFieldResidualOrder 1): se descuenta la duracion; si llega a 0 termina sin tick de upkeep.
    // Si sigue activo: habilidad onWeather y dano de arena/granizo (1/16 trunc, minimo 1 salvo 0) por activo, mas rapido primero.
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
            int ord[2] = {0, 1};
            const int sp0 = team[0][active[0]].fainted ? -1 : EffectiveSpeed(data, team[0][active[0]], EffectiveWeather());
            const int sp1 = team[1][active[1]].fainted ? -1 : EffectiveSpeed(data, team[1][active[1]], EffectiveWeather());
            if (sp1 > sp0) std::swap(ord[0], ord[1]);
            // both actives take the weather tick even if the first one faints (Showdown runs eachEvent("Weather")
            // for every active inside one handler and only then faintMessages/checkWin).
            for (int k = 0; k < 2; ++k) {
                const int s = ord[k];
                BattlePokemon& p = team[s][active[s]];
                if (p.fainted) continue;
                WeatherAbilityTick(s); // onWeather de habilidad (Dry Skin, Rain Dish, Ice Body, Solar Power)
                if (p.fainted) continue;
                if (ew == Weather::Sand) {
                    const bool immune = HasCurrentType(data, p, "rock") || HasCurrentType(data, p, "ground") ||
                                        HasCurrentType(data, p, "steel") || EffAbility(p) == "sandveil" ||
                                        EffAbility(p) == "sandrush" || EffAbility(p) == "sandforce" ||
                                        EffAbility(p) == "overcoat" ||
                                        (ItemActive(p) && p.itemId == "safetygoggles");
                    if (!immune) {
                        int dmg = BaseMaxHp(p) / 16;
                        if (dmg < 1) dmg = 1;
                        IndirectDamage(s, dmg, "sandstorm");
                    }
                } else if (ew == Weather::Hail) {
                    const bool immune = HasCurrentType(data, p, "ice") || EffAbility(p) == "icebody" || EffAbility(p) == "snowcloak" ||
                                        EffAbility(p) == "overcoat" ||
                                        (ItemActive(p) && p.itemId == "safetygoggles");
                    if (!immune) {
                        int dmg = BaseMaxHp(p) / 16;
                        if (dmg < 1) dmg = 1;
                        IndirectDamage(s, dmg, "hail");
                    }
                }
            }
            // Showdown: cada eachEvent("Weather") va seguido de eachEvent("Update") para todos los activos.
            if (winner < 0) RunUpdate();
        }
    }
    if (winner >= 0) return;
    // Wish (onResidualOrder 4): en el residual del turno siguiente al uso (turnCount actual > startingTurn, con
    // el desbordamiento mod 256 de getOverflowedTurnCount) se elimina el slotCondition y su onEnd cura
    // floor(maxPS del usuario original / 2) al activo de la ranura; si esta debilitado o a PS lleno no cura
    // (pero el slot se elimina igualmente). Con Wish en ambos lados, primero el activo mas rapido.
    {
        int ordW[2] = {0, 1};
        const int sp0 = team[0][active[0]].fainted ? -1 : EffectiveSpeed(data, team[0][active[0]], weather);
        const int sp1 = team[1][active[1]].fainted ? -1 : EffectiveSpeed(data, team[1][active[1]], weather);
        if (sp1 > sp0) std::swap(ordW[0], ordW[1]);
        for (int k = 0; k < 2; ++k) {
            const int s = ordW[k];
            if (!wishSlot[s].active) continue;
            if ((turnCount % 256) <= wishSlot[s].startingTurn) continue;
            const WishSlot ws = wishSlot[s];
            wishSlot[s] = WishSlot{}; // inactivo canonico (los campos quedan vacios para la serializacion)
            BattlePokemon& p = team[s][active[s]];
            if (!p.fainted && p.hp > 0 && p.hp < p.stats[StatHp] && ws.heal > 0) {
                HealMon(s, ws.heal, "wish");
            }
            Event sl;
            sl.type = EventType::SlotCondition;
            sl.side = s;
            sl.moveId = "wish";
            sl.text = "wish";
            sl.value = 0;
            Emit(sl);
        }
    }
    // M1k: side conditions G-Max Wildfire/Vine Lash/Cannonade/Volcalith (onResidualOrder 5, subOrder 1): cada activo
    // del lado que no tenga el tipo correspondiente (tipos actuales: cuenta Tera) pierde floor(baseMaxHp / 6).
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
                BattlePokemon& p = team[s][active[s]];
                if (p.fainted) continue;
                if (HasCurrentType(data, p, condTypes[ci])) continue;
                const int dmg = p.baseMaxHp / 6;
                if (dmg > 0) IndirectDamage(s, dmg, condIds[ci]);
            }
        }
    }
    if (winner >= 0) return;
    // Grassy Terrain (onResidualOrder 5, suborder 2): cura floor(maxPS/16), minimo 1, a los activos grounded,
    // mas rapido primero. Va antes de Shed Skin/Hydration (5,3) y Restos (5,4); tambien cura el ultimo turno
    // porque el terreno caduca en el orden 27.
    if (terrain == Terrain::Grassy) {
        int ordG[2] = {0, 1};
        const int sp0 = team[0][active[0]].fainted ? -1 : EffectiveSpeed(data, team[0][active[0]], EffectiveWeather());
        const int sp1 = team[1][active[1]].fainted ? -1 : EffectiveSpeed(data, team[1][active[1]], EffectiveWeather());
        if (sp1 > sp0) std::swap(ordG[0], ordG[1]);
        for (int k = 0; k < 2 && winner < 0; ++k) {
            const int s = ordG[k];
            const BattlePokemon& p = team[s][active[s]];
            if (p.fainted || !IsGroundedMon(data, p)) continue;
            int amount = BaseMaxHp(p) / 16;
            if (amount < 1) amount = 1;
            HealMon(s, amount, "grassyterrain");
        }
    }
    if (winner >= 0) return;
    // Habilidades de residual order 5, suborder 3 (antes de Restos 5,4 y veneno/quemadura 9/10):
    // Shed Skin (33% de curar el estado) e Hydration (cura el estado en lluvia, sin tirada), mas rapido primero.
    {
        std::vector<int> shed;
        for (int s = 0; s < 2; ++s) {
            const BattlePokemon& p = team[s][active[s]];
            if (p.fainted || p.status == Status::None) continue;
            if (EffAbility(p) == "shedskin" || (EffAbility(p) == "hydration" && EffectiveWeatherFor(EffectiveWeather(), p) == Weather::Rain)) shed.push_back(s);
        }
        if (shed.size() == 2) {
            const int sp0 = EffectiveSpeed(data, team[shed[0]][active[shed[0]]], EffectiveWeather());
            const int sp1 = EffectiveSpeed(data, team[shed[1]][active[shed[1]]], EffectiveWeather());
            if (sp1 > sp0) std::swap(shed[0], shed[1]);
        }
        for (int s : shed) {
            BattlePokemon& p = team[s][active[s]];
            bool cure = false;
            if (EffAbility(p) == "shedskin") cure = rng.Random(100) < 33;
            else if (EffAbility(p) == "hydration" && EffectiveWeatherFor(EffectiveWeather(), p) == Weather::Rain) cure = true;
            if (cure) {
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
    // Restos (residual order 5, suborder 4): justo despues de Shed Skin/Hydration (5,3) y antes de veneno/quemadura (9/10).
    {
        int orderL[2] = {0, 1};
        const int sp0 = team[0][active[0]].fainted ? -1 : EffectiveSpeed(data, team[0][active[0]], EffectiveWeather());
        const int sp1 = team[1][active[1]].fainted ? -1 : EffectiveSpeed(data, team[1][active[1]], EffectiveWeather());
        if (sp1 > sp0) std::swap(orderL[0], orderL[1]);
        for (int k = 0; k < 2; ++k) {
            const int s = orderL[k];
            BattlePokemon& p = team[s][active[s]];
            if (p.fainted) continue;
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
                e.side = s;
                e.value = p.hp - before;
                e.text = "leftovers";
                Emit(e);
            } else if (p.itemId == "blacksludge") {
                // Black Sludge (mismo hueco 5,4 que Restos): Veneno cura maxPS/16; el resto pierde maxPS/8
                // (dano indirecto: Magic Guard lo bloquea; Banda Focus tira Random(10) sin salvar).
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
    // M1l-b: Leech Seed (onResidualOrder 8): el activo sembrado pierde floor(maxPS/8) minimo 1 (Magic Guard lo
    // bloquea: sin dano ni curacion); el activo del lado opuesto (ranura del sembrador, aunque haya cambiado) se
    // cura la misma cantidad real (Big Root del que cura la modifica x5324/4096). Si el activo rival falta o esta
    // debilitado no hay dano ni curacion. Mas rapido primero; el dano puede debilitar (cura antes del Faint).
    if (winner < 0) {
        int ordS[2] = {0, 1};
        const int sp0 = team[0][active[0]].fainted ? -1 : EffectiveSpeed(data, team[0][active[0]], weather);
        const int sp1 = team[1][active[1]].fainted ? -1 : EffectiveSpeed(data, team[1][active[1]], weather);
        if (sp1 > sp0) std::swap(ordS[0], ordS[1]);
        for (int k = 0; k < 2 && winner < 0; ++k) {
            const int s = ordS[k];
            BattlePokemon& seeded = team[s][active[s]];
            if (seeded.fainted || !seeded.leechSeed) continue;
            const int other = 1 - s;
            BattlePokemon& healer = team[other][active[other]];
            if (healer.fainted || healer.hp <= 0) continue; // "Nothing to leech into"
            if (EffAbility(seeded) == "magicguard") continue;  // dano bloqueado -> sin curacion
            if (ItemActive(seeded) && seeded.itemId == "focusband") rng.Random(10);
            // Showdown usa pokemon.baseMaxhp (sin el x2 de Dynamax); baseMaxHp ya refleja Mega/Primal.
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
            d.side = s;
            d.otherSide = other;
            d.moveId = "leechseed";
            d.value = dealt;
            d.text = "leechseed";
            Emit(d);
            if (dealt > 0 && !healer.fainted && healer.hp > 0) {
                int heal = dealt;
                if (EffAbility(seeded) == "liquidooze") {
                    // Liquid Ooze (onSourceTryHeal de Leech Seed): dana al sembrador en vez de curarlo, con el heal
                    // base (sin Big Root) y aunque este a PS lleno.
                    IndirectDamage(other, heal, "liquidooze");
                } else {
                    if (ItemActive(healer) && healer.itemId == "bigroot") heal = ModifyDamage(heal, 5324);
                    if (heal > 0 && healer.hp < healer.stats[StatHp]) {
                        const int hb = healer.hp;
                        healer.hp += heal;
                        if (healer.hp > healer.stats[StatHp]) healer.hp = healer.stats[StatHp];
                        Event h;
                        h.type = EventType::Heal;
                        h.side = other;
                        h.otherSide = s;
                        h.moveId = "leechseed";
                        h.value = healer.hp - hb;
                        h.text = "leechseed";
                        Emit(h);
                    }
                }
            }
            if (seeded.hp == 0) {
                NoteFaint(s);
                seeded.fainted = true;
                Event f;
                f.type = EventType::Faint;
                f.side = s;
                Emit(f);
                OnAnyFaint(s);
                CheckWinner();
            }
        }
    }
    if (winner >= 0) return;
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
        ticks.push_back({s, order, EffectiveSpeed(data, p, EffectiveWeather())});
    }
    std::stable_sort(ticks.begin(), ticks.end(), [](const Tick& a, const Tick& b) {
        if (a.order != b.order) return a.order < b.order;
        return a.speed > b.speed;
    });
    for (const Tick& tk : ticks) {
        if (winner >= 0) break;
        BattlePokemon& p = team[tk.side][active[tk.side]];
        if (p.fainted) continue;
        // Poison Heal (onDamagePriority 1): psn/tox curan floor(baseMaxPS/8) en vez de danar (el contador de toxico
        // sigue subiendo hasta 15; sin tirada de Banda Focus porque el evento Damage se cancela).
        if (EffAbility(p) == "poisonheal" && (p.status == Status::Poison || p.status == Status::BadlyPoisoned)) {
            if (p.status == Status::BadlyPoisoned && p.statusCounter < 15) p.statusCounter++;
            int healAmt = BaseMaxHp(p) / 8;
            if (healAmt < 1) healAmt = 1;
            HealMon(tk.side, healAmt, "poisonheal");
            continue;
        }
        int dmg = 0;
        switch (p.status) {
            case Status::Burn:
                dmg = BaseMaxHp(p) / 16;
                // Heatproof (onDamage): el dano residual de quemadura se divide entre 2; el minimo 1 se aplica despues.
                if (EffAbility(p) == "heatproof") dmg /= 2;
                break;
            case Status::Poison:
                dmg = BaseMaxHp(p) / 8;
                break;
            case Status::BadlyPoisoned: {
                // Showdown: max(floor(maxHp/16), 1) * etapa, con la etapa limitada a 15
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
        e.side = tk.side;
        e.status = p.status;
        e.value = dmg;
        Emit(e);
        if (p.hp == 0) {
            NoteFaint(tk.side);
            p.fainted = true;
            Event f;
            f.type = EventType::Faint;
            f.side = tk.side;
            Emit(f);
            OnAnyFaint(tk.side);
            CheckWinner();
        }
    }
    if (winner >= 0) return;
    // M1l-b: Curse Fantasma (onResidualOrder 12): floor(maxPS/4) minimo 1; Magic Guard lo bloquea. Mas rapido primero.
    if (winner < 0) {
        int ordC[2] = {0, 1};
        const int sp0 = team[0][active[0]].fainted ? -1 : EffectiveSpeed(data, team[0][active[0]], weather);
        const int sp1 = team[1][active[1]].fainted ? -1 : EffectiveSpeed(data, team[1][active[1]], weather);
        if (sp1 > sp0) std::swap(ordC[0], ordC[1]);
        for (int k = 0; k < 2 && winner < 0; ++k) {
            const int s = ordC[k];
            BattlePokemon& p = team[s][active[s]];
            if (p.fainted || !p.cursed) continue;
            const int baseMax = p.baseMaxHp > 0 ? p.baseMaxHp : p.stats[StatHp];
            int dmg = baseMax / 4;
            if (dmg < 1) dmg = 1;
            ResidualConditionDamage(s, dmg, "curse", "curse", -1);
        }
    }
    if (winner >= 0) return;
    // M1l-b: trampas parciales (onResidualOrder 13): primero duration--; si llega a 0 onEnd (-end [partiallytrapped])
    // sin dano; si no, el handler onResidual comprueba que la fuente concreta siga activa, viva y con activeTurns>0
    // (si no, borra silencioso sin dano) y hace floor(maxPS/boundDivisor) minimo 1 (Magic Guard lo bloquea).
    if (winner < 0) {
        int ordT[2] = {0, 1};
        const int sp0 = team[0][active[0]].fainted ? -1 : EffectiveSpeed(data, team[0][active[0]], weather);
        const int sp1 = team[1][active[1]].fainted ? -1 : EffectiveSpeed(data, team[1][active[1]], weather);
        if (sp1 > sp0) std::swap(ordT[0], ordT[1]);
        for (int k = 0; k < 2 && winner < 0; ++k) {
            const int s = ordT[k];
            BattlePokemon& p = team[s][active[s]];
            if (p.fainted || p.partialTrapTurns <= 0) continue;
            p.partialTrapTurns--;
            if (p.partialTrapTurns == 0) {
                const std::string trapMove = p.partialTrapMove;
                const int srcSide = p.partialTrapSourceSide;
                Event v;
                v.type = EventType::Volatile;
                v.side = s;
                v.otherSide = srcSide;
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
            if (srcOk) {
                const BattlePokemon& src = team[srcSide][srcTeam];
                srcOk = active[srcSide] == srcTeam && !src.fainted && src.hp > 0 && src.activeTurns > 0;
            }
            if (!srcOk) {
                const std::string trapMove = p.partialTrapMove;
                Event v;
                v.type = EventType::Volatile;
                v.side = s;
                v.otherSide = srcSide;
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
            ResidualConditionDamage(s, dmg, "partiallytrapped", trapMove, srcSide);
        }
    }
    if (winner >= 0) return;

    // M1l-f: Octolock (onResidualOrder 14, despues de psn/tox 9 y brn 10, antes de pantallas 26): si la fuente ya
    // no esta activa/viva o su activeTurns es 0 se elimina silenciosamente (-end [partiallytrapped] [silent]);
    // si no, -1 Def y -1 SpD al atacado (boost con moveId "octolock" y source = lado de la fuente).
    if (winner < 0) {
        std::vector<int> octo;
        for (int s = 0; s < 2; ++s) {
            if (!team[s][active[s]].fainted && team[s][active[s]].octolockMove == "octolock") octo.push_back(s);
        }
        if (octo.size() == 2) {
            const int sp0 = EffectiveSpeed(data, team[octo[0]][active[octo[0]]], weather);
            const int sp1 = EffectiveSpeed(data, team[octo[1]][active[octo[1]]], weather);
            if (sp1 > sp0) std::swap(octo[0], octo[1]);
        }
        for (int s : octo) {
            if (winner >= 0) break;
            BattlePokemon& t = team[s][active[s]];
            const int srcSide = t.octolockSourceSide;
            const int srcTeam = t.octolockSourceTeam;
            bool srcActive = srcSide >= 0 && srcSide <= 1 && srcTeam >= 0 &&
                             srcTeam < static_cast<int>(team[srcSide].size()) && active[srcSide] == srcTeam;
            if (srcActive) {
                const BattlePokemon& src = team[srcSide][srcTeam];
                if (src.fainted || src.hp <= 0 || src.activeTurns == 0) srcActive = false;
            }
            if (!srcActive) {
                t.octolockMove.clear();
                t.octolockSourceSide = -1;
                t.octolockSourceTeam = -1;
                Event v;
                v.type = EventType::Volatile;
                v.side = s;
                v.moveId = "octolock";
                v.text = "octolock";
                v.value = 0;
                Emit(v);
                continue;
            }
            std::map<std::string, int> drop;
            drop["def"] = -1;
            drop["spd"] = -1;
            ApplyBoosts(s, drop, "octolock", srcSide);
        }
    }
    if (winner >= 0) return;
    // M1l-b: Taunt (15), Encore (16) y Disable (17): duraciones por velocidad (cada condicion pertenece a su Pokemon).
    if (winner < 0) {
        int ordD[2] = {0, 1};
        const int sp0 = team[0][active[0]].fainted ? -1 : EffectiveSpeed(data, team[0][active[0]], weather);
        const int sp1 = team[1][active[1]].fainted ? -1 : EffectiveSpeed(data, team[1][active[1]], weather);
        if (sp1 > sp0) std::swap(ordD[0], ordD[1]);
        for (int k = 0; k < 2; ++k) {
            BattlePokemon& p = team[ordD[k]][active[ordD[k]]];
            if (p.fainted || p.tauntTurns <= 0) continue;
            p.tauntTurns--;
            if (p.tauntTurns == 0) {
                Event v;
                v.type = EventType::Volatile;
                v.side = ordD[k];
                v.moveId = "taunt";
                v.text = "taunt";
                v.value = 0;
                Emit(v);
            }
        }
        for (int k = 0; k < 2; ++k) {
            BattlePokemon& p = team[ordD[k]][active[ordD[k]]];
            if (p.fainted || p.encoreTurns <= 0) continue;
            p.encoreTurns--;
            bool end = (p.encoreTurns == 0);
            if (!end) {
                const int slot = FindMoveSlot(p, p.encoreMoveId);
                if (slot < 0 || p.pp[slot] <= 0) end = true;
            }
            if (end) {
                p.encoreTurns = 0;
                p.encoreMoveId.clear();
                Event v;
                v.type = EventType::Volatile;
                v.side = ordD[k];
                v.moveId = "encore";
                v.text = "encore";
                v.value = 0;
                Emit(v);
            }
        }
        for (int k = 0; k < 2; ++k) {
            BattlePokemon& p = team[ordD[k]][active[ordD[k]]];
            if (p.fainted || p.disableTurns <= 0) continue;
            p.disableTurns--;
            if (p.disableTurns == 0) {
                p.disableMoveId.clear();
                Event v;
                v.type = EventType::Volatile;
                v.side = ordD[k];
                v.moveId = "disable";
                v.text = "disable";
                v.value = 0;
                Emit(v);
            }
        }
    }
    if (winner >= 0) return;
    // M1l-b: Yawn (onResidualOrder 23): duration--; al llegar a 0 onEnd: -end silencioso y trySetStatus("slp", fuente)
    // (ApplyStatus en silencio: si el objetivo ya tiene estado o es inmune al sueno falla sin tirada; si no,
    // duerme con Random(2,5) para statusCounter). No hay onResidual mientras duration > 0.
    if (winner < 0) {
        int ordY[2] = {0, 1};
        const int sp0 = team[0][active[0]].fainted ? -1 : EffectiveSpeed(data, team[0][active[0]], weather);
        const int sp1 = team[1][active[1]].fainted ? -1 : EffectiveSpeed(data, team[1][active[1]], weather);
        if (sp1 > sp0) std::swap(ordY[0], ordY[1]);
        for (int k = 0; k < 2 && winner < 0; ++k) {
            const int s = ordY[k];
            BattlePokemon& p = team[s][active[s]];
            if (p.fainted || p.yawnTurns <= 0) continue;
            p.yawnTurns--;
            if (p.yawnTurns == 0) {
                Event v;
                v.type = EventType::Volatile;
                v.side = s;
                v.moveId = "yawn";
                v.text = "yawn";
                v.value = 0;
                Emit(v);
                ApplyStatus(s, Status::Sleep, true);
            }
        }
    }
    if (winner >= 0) return;
    // M1l-b: Perish Song (onResidualOrder 24): duration--; si > 0 emite perish{N}; si llega a 0 onEnd emite perish0
    // y debilita (faint sin fuente ni Move; ignora Magic Guard/Endure/Banda Focus). Los onEnd no resuelven faints
    // hasta despues del lote: primero todos los mensajes perish0 (orden velocidad) y luego los Faint en cola.
    if (winner < 0) {
        int ordP[2] = {0, 1};
        const int sp0 = team[0][active[0]].fainted ? -1 : EffectiveSpeed(data, team[0][active[0]], weather);
        const int sp1 = team[1][active[1]].fainted ? -1 : EffectiveSpeed(data, team[1][active[1]], weather);
        if (sp1 > sp0) std::swap(ordP[0], ordP[1]);
        int perishFainted[2] = {-1, -1};
        int perishCount = 0;
        for (int k = 0; k < 2; ++k) {
            const int s = ordP[k];
            BattlePokemon& p = team[s][active[s]];
            if (p.fainted || p.perishTurns <= 0) continue;
            p.perishTurns--;
            Event v;
            v.type = EventType::Volatile;
            v.side = s;
            v.moveId = "perishsong";
            if (p.perishTurns == 0) {
                p.hp = 0;
                v.text = "perish0";
                v.value = 0;
                Emit(v);
                perishFainted[perishCount++] = s;
            } else {
                v.text = "perish" + std::to_string(p.perishTurns);
                v.value = p.perishTurns;
                Emit(v);
            }
        }
        for (int i = 0; i < perishCount; ++i) {
            const int s = perishFainted[i];
            NoteFaint(s);
            team[s][active[s]].fainted = true;
            Event f;
            f.type = EventType::Faint;
            f.side = s;
            Emit(f);
            OnAnyFaint(s);
        }
        if (perishCount > 0) CheckWinner();
    }
    if (winner >= 0) return;
    // Pantallas (onSideResidualOrder 26): Reflect (1), Light Screen (2), Aurora Veil (10). Se descuentan al final
    // del turno (el turno en que se ponen ya cuenta) y al llegar a 0 terminan con SideCondition value 0.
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
    // M1k: Tailwind (onSideResidualOrder 20): dura 4 turnos contando el de uso; al llegar a 0 termina.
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
    // M1k: side conditions G-Max (onSideResidualOrder 26, subOrder 11): descuentan su duracion (4 -> 3 -> 2 -> 1 -> 0)
    // y al llegar a 0 terminan con SideCondition value 0.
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
    // Terreno (onFieldResidualOrder 27, suborden 7): se descuenta la duracion y termina sin tick extra.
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
    // Habilidades de residual orden 28, suborden 2, por velocidad descendente: Speed Boost (+1 Vel, respeta
    // activeTurns/newlySwitched), Slow Start (descuenta contador de 5), Moody (dos muestras) y Bad Dreams (1/8 al
    // rival dormido).
    if (winner < 0) {
        int ordR[2] = {0, 1};
        const int sp0 = team[0][active[0]].fainted ? -1 : EffectiveSpeed(data, team[0][active[0]], EffectiveWeather());
        const int sp1 = team[1][active[1]].fainted ? -1 : EffectiveSpeed(data, team[1][active[1]], EffectiveWeather());
        if (sp1 > sp0) std::swap(ordR[0], ordR[1]);
        for (int k = 0; k < 2 && winner < 0; ++k) {
            const int s = ordR[k];
            BattlePokemon& p = team[s][active[s]];
            if (p.fainted || p.hp <= 0) continue;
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
                const int foe = 1 - s;
                BattlePokemon& target = team[foe][active[foe]];
                if (!target.fainted && target.hp > 0 && target.status == Status::Sleep) {
                    int dmg = BaseMaxHp(target) / 8;
                    if (dmg < 1) dmg = 1;
                    IndirectDamage(foe, dmg, "baddreams");
                }
            }
        }
    }
    // Residual order 28, suborden 3: Flame Orb / Toxic Orb (trySetStatus) y Sticky Barb (dano 1/8), por velocidad.
    if (winner < 0) {
        int ordO[2] = {0, 1};
        const int sp0 = team[0][active[0]].fainted ? -1 : EffectiveSpeed(data, team[0][active[0]], EffectiveWeather());
        const int sp1 = team[1][active[1]].fainted ? -1 : EffectiveSpeed(data, team[1][active[1]], EffectiveWeather());
        if (sp1 > sp0) std::swap(ordO[0], ordO[1]);
        for (int k = 0; k < 2 && winner < 0; ++k) {
            const int s = ordO[k];
            BattlePokemon& p = team[s][active[s]];
            if (p.fainted) continue;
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
        int ordI[2] = {0, 1};
        const int sp0 = team[0][active[0]].fainted ? -1 : EffectiveSpeed(data, team[0][active[0]], EffectiveWeather());
        const int sp1 = team[1][active[1]].fainted ? -1 : EffectiveSpeed(data, team[1][active[1]], EffectiveWeather());
        if (sp1 > sp0) std::swap(ordI[0], ordI[1]);
        for (int k = 0; k < 2; ++k) {
            const int s = ordI[k];
            const BattlePokemon& p = team[s][active[s]];
            if (p.fainted) continue;
            if (ItemActive(p) && p.itemId == "whiteherb") ApplyWhiteHerb(s);
            else if (ItemActive(p) && p.itemId == "mirrorherb") ApplyMirrorHerb(s);
            ApplyOpportunist(s);
        }
    }
    // Micle Berry (onResidual SIN order: ultimo del residual): a <= maxPS/4 se come y da el volatil micleberry
    // (duracion 2: se descuenta en los residuales siguientes y se pierde al consumirse o al cambiar).
    if (winner < 0) {
        int ordM[2] = {0, 1};
        const int sp0 = team[0][active[0]].fainted ? -1 : EffectiveSpeed(data, team[0][active[0]], EffectiveWeather());
        const int sp1 = team[1][active[1]].fainted ? -1 : EffectiveSpeed(data, team[1][active[1]], EffectiveWeather());
        if (sp1 > sp0) std::swap(ordM[0], ordM[1]);
        for (int k = 0; k < 2; ++k) {
            BattlePokemon& p = team[ordM[k]][active[ordM[k]]];
            if (p.fainted) continue;
            if (p.micleBerry) {
                p.micleBerryTurns--;
                if (p.micleBerryTurns <= 0) {
                    p.micleBerry = false;
                    p.micleBerryTurns = 0;
                }
            }
        }
        for (int k = 0; k < 2; ++k) {
            const int s = ordM[k];
            BattlePokemon& p = team[s][active[s]];
            if (p.fainted || p.hp <= 0 || !ItemActive(p) || p.itemId != "micleberry") continue;
            if (p.hp <= p.stats[StatHp] / 4 && !OpponentUnnerve(s)) {
                p.itemId.clear();
                if (EffAbility(p) == "unburden") p.unburdenActive = true;
                p.micleBerry = true;
                p.micleBerryTurns = 2;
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
    // M1l-a: handlers sin onResidualOrder (van despues de todos los ordenados, como Showdown): los escudos de la
    // familia Protect (y Endure) duran 1 turno y stall dura 2. Al llegar stall a 0 se borra el contador; no emiten
    // mensajes de protocolo, solo Volatile value 0 como traza del motor.
    for (int s = 0; s < 2; ++s) {
        BattlePokemon& p = team[s][active[s]];
        if (!p.protectKind.empty()) {
            if (!p.fainted) {
                Event v;
                v.type = EventType::Volatile;
                v.side = s;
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
                    v.side = s;
                    v.text = "stall";
                    v.value = 0;
                    Emit(v);
                }
            }
        }
    }
    // M1k: contador de Dynamax (onResidualPriority -100): al final de todos los residuales, cada activo no debilitado
    // con Dynamax activo suma 1 turno (expira al llegar a 3 en FinishTurn, despues del residual).
    if (winner < 0) {
        for (int s = 0; s < 2; ++s) {
            BattlePokemon& p = team[s][active[s]];
            if (!p.fainted && p.dynamaxed) p.dynamaxTurns++;
        }
    }
    // Update de Showdown al terminar el residual (capa de eventos): las bayas se comprueban al final del lote,
    // no entre cada dano residual (si un Pokemon cae durante el residual, no come baya).
    if (winner < 0) RunUpdate();
}

// Phazing (forceSwitch): al final de la accion, Showdown runAction recorre los activos con forceSwitchFlag y hace
// dragIn (elige uniformemente entre los vivos de la banca con Random(n) -> sample) aunque el usuario del movimiento
// haya caido despues de marcar el flag (p. ej. Casco Dentado). Si el combate ya se decidio no se arrastra.
void Battle::ResolveForceSwitches() {
    if (winner >= 0) return;
    for (int s = 0; s < 2; ++s) {
        BattlePokemon& p = team[s][active[s]];
        if (!p.forceSwitchFlag) continue;
        p.forceSwitchFlag = false;
        if (p.hp > 0 && !p.fainted) DragIn(s);
    }
}

void Battle::DragIn(int side) {
    std::vector<int> bench;
    for (int i = 0; i < static_cast<int>(team[side].size()); ++i) {
        if (i != active[side] && !team[side][i].fainted) bench.push_back(i);
    }
    if (bench.empty()) return;
    // Showdown getRandomSwitchable -> sample(canSwitchIn): random(n) aunque solo haya un candidato.
    const int idx = bench[rng.Random(static_cast<int>(bench.size()))];
    // switchIn(pokemon, pos, null, isDrag=true): sin BeforeSwitchOut, limpia volatiles, |drag|, y runSwitch inmediato
    // (trampas + habilidad de entrada + semilla + Update). Ademas cancela la accion pendiente del arrastrado.
    SwitchIn(side, idx, true, true, true, "drag", "");
    pendingMove[side] = false;
    pendingMoveIdx[side] = -1;
}

void Battle::Step() {
    if (winner >= 0 || !BothChosen()) return;
    events.clear();

    // --- Reanudacion de un pivote a mitad de turno (Chilly Reception / Z-Parting Shot, U-turn, Volt Switch, Flip
    // Turn, Parting Shot, Teleport, Baton Pass, Shed Tail, Revival Blessing): el bando que pivota ya eligio cambio
    // con ChooseSwitch. Se introduce al nuevo activo (trampas, habilidad, semilla, healreplacement, Update) o se
    // revive al debilitado elegido (Revival Blessing), se resuelven los movimientos rivales pendientes (con su
    // ActiveMove) y se cierra el turno. ---
    if (pivotPending) {
        const int ps = pivotSide;
        if (ps < 0 || ps > 1 || chosen[ps].kind != ChoiceKind::Switch || !IsValidSwitchChoice(ps, chosen[ps].index, true)) return;
        const int to = chosen[pivotSide].index;
        chosen[0] = Choice{};
        chosen[1] = Choice{};
        pendingGimmick[0] = GimmickChoice{};
        pendingGimmick[1] = GimmickChoice{};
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
            if (team[s][active[s]].fainted || !pendingMove[s] || pendingMoveIdx[s] != idx) {
                pendingMove[s] = false;
                pendingMoveIdx[s] = -1;
                continue;
            }
            queueWillAct = (i + 1 < remaining.size()); // queue.willAct() para Mat Block
            pendingMoveIdx[s] = idx;
            actionSelfSwitch = false;
            ResolveAction(s, idx, remaining[i].am);
            pendingMove[s] = false;
            pendingMoveIdx[s] = -1;
            // selfdestruct: "always" puede debilitar al usuario en un camino de fallo (inmunidad/miss) sin pasar por
            // el CheckWinner del dano: se evalua el ganador tras la accion.
            if (winner < 0 && (team[0][active[0]].fainted || team[1][active[1]].fainted)) CheckWinner();
            // AfterMove (White/Mirror Herb), drag de phazing (si lo hubo) y eachEvent("Update") tras cada accion.
            if (winner < 0) {
                ApplyAfterMoveItems();
                ResolveForceSwitches();
                if (winner < 0) RunUpdate();
            }
            if (winner < 0 && actionSelfSwitch && !team[s][active[s]].fainted &&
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
        const Choice c[2] = {chosen[0], chosen[1]};
        chosen[0] = Choice{};
        chosen[1] = Choice{};
        pendingGimmick[0] = GimmickChoice{};
        pendingGimmick[1] = GimmickChoice{};
        pendingMove[0] = pendingMove[1] = false;
        pendingMoveIdx[0] = pendingMoveIdx[1] = -1;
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
                // activeTurns: en su primer turno de movimiento el entrante tiene activeTurns == 1 (revision M1l-b:
                // antes quedaba en 0 y Taunt/trampas parciales calculaban mal duracion y fuente activa).
                team[s][active[s]].newlySwitched = false;
                team[s][active[s]].activeTurns = 1;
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

    const Choice c[2] = {chosen[0], chosen[1]};
    chosen[0] = Choice{};
    chosen[1] = Choice{};
    pendingGimmick[0] = GimmickChoice{};
    pendingGimmick[1] = GimmickChoice{};
    pendingMove[0] = pendingMove[1] = false;
    pendingMoveIdx[0] = pendingMoveIdx[1] = -1;
    turnMoveResult[0] = turnMoveResult[1] = 0;

    // FractionalPriority de Showdown (al construir la cola del turno, antes de cambios y movimientos), en orden de
    // prioridad de handlers: Stall (-0.1, prio 0) y Lagging Tail/Full Incense (-0.1, prio 0) -> Quick Draw (+0.1 con
    // Random(10)<3 en movimientos no Estado, prio -1) -> Quick Claw (Random(5)==0 si la prioridad actual <= 0,
    // prio -2) y Custap Berry (hp <= maxPS/4, se come y +0.1 si la prioridad actual <= 0; Unnerve lo bloquea).
    // Cada handler sustituye el valor fraccional (no se suman). Klutz anula los objetos (sin tiradas).
    int frac[2] = {0, 0}; // decimas de prioridad (+1 = +0.1, -1 = -0.1)
    for (int s = 0; s < 2; ++s) {
        if (c[s].kind != ChoiceKind::Move || !IsValidMoveChoice(s, c[s].index)) continue;
        BattlePokemon& p = team[s][active[s]];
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
        BattlePokemon& p = team[s][active[s]];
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
        if (c[s].kind == ChoiceKind::Switch && IsValidSwitchChoice(s, c[s].index)) {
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
        if (team[s].empty() || team[s][active[s]].fainted) continue;
        const BattlePokemon& p = team[s][active[s]];
        if (c[s].mega && CanMegaEvolve(s, 0)) {
            gacts.push_back({104, s, EffectiveSpeed(data, p, weather)});
        } else if (c[s].dynamax && CanDynamax(s, 0)) {
            gacts.push_back({105, s, EffectiveSpeed(data, p, weather)});
        } else if (c[s].tera && CanTerastallize(s, 0)) {
            gacts.push_back({106, s, EffectiveSpeed(data, p, weather)});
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
        const BattlePokemon& p = team[s][active[s]];
        if (p.fainted) continue;
        const bool willBeMax = p.dynamaxed || c[s].dynamax;
        const bool willBeZ = c[s].zmove;
        if (willBeMax || willBeZ) continue;
        const MoveData& chmv = data.Move(p.moveIds[c[s].index]);
        if (!chmv.priorityCharge) continue;
        chargeOrder[chargeCount++] = s;
    }
    if (chargeCount == 2) {
        const int sp0 = EffectiveSpeed(data, Get(chargeOrder[0]), weather);
        const int sp1 = EffectiveSpeed(data, Get(chargeOrder[1]), weather);
        if (sp1 > sp0) std::swap(chargeOrder[0], chargeOrder[1]);
    }
    for (int ci = 0; ci < chargeCount; ++ci) {
        const int s = chargeOrder[ci];
        BattlePokemon& p = team[s][active[s]];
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
        if (team[s].empty() || team[s][active[s]].fainted) continue;
        acts[s] = true;
        pendingMove[s] = true; // aun tiene su movimiento por resolver (queue.willMove)
        pendingMoveIdx[s] = c[s].index;
        ams[s] = BuildActiveMove(s, c[s], c[s].index);
        prio[s] = ams[s].actionPriority;
        speed[s] = EffectiveSpeed(data, team[s][active[s]], EffectiveWeather());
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
        if (!pendingMove[s] || pendingMoveIdx[s] != c[s].index || team[s][active[s]].fainted) {
            pendingMove[s] = false;
            pendingMoveIdx[s] = -1;
            continue;
        }
        queueWillAct = (k + 1 < n); // M1l-e: queue.willAct() para Mat Block (acciones restantes tras esta)
        actionSelfSwitch = false;
        ResolveAction(s, c[s].index, ams[s]);
        pendingMove[s] = false;
        pendingMoveIdx[s] = -1;
        if (winner < 0 && (team[0][active[0]].fainted || team[1][active[1]].fainted)) CheckWinner();
        // AfterMove (White/Mirror Herb), drag de phazing (M1l-e: forceSwitchFlag) y eachEvent("Update") tras cada accion.
        if (winner < 0) {
            ApplyAfterMoveItems();
            ResolveForceSwitches();
            if (winner < 0) RunUpdate();
        }
        if (winner < 0 && actionSelfSwitch && !team[s][active[s]].fainted &&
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

// Residual + expiracion de Dynamax + limpieza de fin de turno + TurnEnd (compartido por el turno normal y el pivote).
void Battle::FinishTurn() {
    if (winner < 0) ApplyEndOfTurn();
    // M1k: expiracion de Dynamax (equivalente al endTurn de Showdown, tras el residual y antes de la limpieza y
    // TurnEnd): activos no debilitados con dynamaxTurns >= 3, ordenados por velocidad; se restaura PS/maxPS.
    if (winner < 0) {
        int exp[2] = {-1, -1};
        int ne = 0;
        for (int s = 0; s < 2; ++s) {
            const BattlePokemon& p = team[s][active[s]];
            if (!p.fainted && p.dynamaxed && p.dynamaxTurns >= 3) exp[ne++] = s;
        }
        if (ne == 2) {
            const int sp0 = EffectiveSpeed(data, team[exp[0]][active[exp[0]]], weather);
            const int sp1 = EffectiveSpeed(data, team[exp[1]][active[exp[1]]], weather);
            if (sp1 > sp0) std::swap(exp[0], exp[1]);
        }
        for (int i = 0; i < ne; ++i) {
            if (winner >= 0) break;
            EndDynamax(exp[i]);
        }
    }
    // Limpieza de fin de turno (como endTurn de Showdown): el flinch solo dura el turno en que se aplica;
    // moveLastTurnResult recibe el resultado de este turno; se limpian los estados "de este turno".
    for (int s = 0; s < 2; ++s) {
        BattlePokemon& p = team[s][active[s]];
        p.flinch = false;
        p.gemActive = false; // volatil gem (duracion 1): termina al acabar el turno
        p.newlySwitched = false;
        p.hurtThisTurn = false;
        p.hitByFoeThisTurn = false;
        p.lastTurnMoveFailed = (turnMoveResult[s] == 2); // 1 exito, 3 NOT_FAIL (bloqueado por escudo) => no fallido
        p.statsLoweredThisTurn = false; // M1l-f: Lash Out (endTurn de Showdown lo limpia cada turno)
        p.lastTurnMoveSucceeded = (turnMoveResult[s] == 1); // Metronome (item): solo exito real; NOT_FAIL reinicia
        turnMoveResult[s] = 0;
        pendingMove[s] = false;
        pendingMoveIdx[s] = -1;
        // Duracion 1: counter/mirrorcoat y lastDamagedBy.thisTurn caducan al final del turno.
        p.counterArmed = false;
        p.counterDamage = 0;
        p.counterHasTarget = false;
        p.mirrorCoatArmed = false;
        p.mirrorCoatDamage = 0;
        p.mirrorCoatHasTarget = false;
        p.lastDamagedByDamage = 0;
        p.lastDamagedByThisTurn = false;
        // M1k: followMe (redirect Z) dura el turno; escudos/stall caducan en ApplyEndOfTurn.
        p.followMe = false;
        // M1l-e: focuspunch (duracion 1), prepare de Chilly Reception, phazing pendiente y Mat Block del lado.
        p.focusPunch = false;
        p.focusPunchLost = false;
        p.chillyPrepare = false;
        p.forceSwitchFlag = false;
        sides[s].matBlock = false;
        // endTurn de Showdown: activeTurns++ para los activos no debilitados tras el residual (0 en el turno de entrada).
        if (!p.fainted) p.activeTurns++;
    }
    // M1l-f: faintedLastTurn = faintedThisTurn (Retaliate); espejo en cada miembro del equipo.
    for (int s = 0; s < 2; ++s) {
        faintedLastTurn[s] = faintedThisTurn[s];
        faintedThisTurn[s] = false;
        for (BattlePokemon& p : team[s]) p.sideFaintedLastTurn = faintedLastTurn[s];
    }
    turnCount++;

    Event end;
    end.type = EventType::TurnEnd;
    Emit(end);
}

} // namespace cc

