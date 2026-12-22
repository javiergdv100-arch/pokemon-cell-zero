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

namespace {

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

// Velocidad efectiva: etapas; modificadores de velocidad (Choice Scarf y habilidades de clima x2) encadenados
// como chainModify y aplicados una vez con modify; despues la paralisis x50/100 truncando (como Showdown).
int EffectiveSpeed(const CcData&, const BattlePokemon& p, Weather weather) {
    int v = StagedStat(p, StatSpe);
    int mod = 4096;
    if (p.itemId == "choicescarf" && !p.dynamaxed) mod = ChainMod(mod, 6144); // Choice Scarf se suprime en Dynamax
    if (p.tailwind) mod = ChainMod(mod, 8192); // Tailwind x2
    if ((p.abilityId == "swiftswim" && weather == Weather::Rain) ||
        (p.abilityId == "chlorophyll" && weather == Weather::Sun) ||
        (p.abilityId == "sandrush" && weather == Weather::Sand) ||
        (p.abilityId == "slushrush" && (weather == Weather::Snow || weather == Weather::Hail))) {
        mod = ChainMod(mod, 8192);
    }
    if (mod != 4096) v = ModifyDamage(v, mod);
    if (p.status == Status::Paralysis) v = (v * 50) / 100;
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

// Regla de Showdown isGrounded: sin tipo Volador (tipos actuales, cuenta Tera) ni Levitate.
bool IsGroundedMon(const CcData& data, const BattlePokemon& p) {
    if (HasCurrentType(data, p, "flying")) return false;
    if (p.abilityId == "levitate") return false;
    return true;
}

// Prioridad efectiva del movimiento (Grassy Glide +1 en Grassy Terrain con usuario grounded).
int MovePriority(const CcData& data, const MoveData& mv, const BattlePokemon& user, Terrain terrain) {
    int p = mv.priority;
    if (mv.id == "grassyglide" && terrain == Terrain::Grassy && IsGroundedMon(data, user)) p += 1;
    return p;
}

} // namespace

int CalcDamageEx(const CcData& data, BattlePokemon& attacker, const BattlePokemon& defender,
                 const ActiveMove& am, bool crit, int roll, int basePower, Weather weather,
                 const FieldMods& field, DamageContext& ctx) {
    const MoveData& move = am.move;
    if (!move.IsDamaging()) return 0;
    const bool physical = (move.category == "Physical");
    const bool attGrounded = IsGroundedMon(data, attacker);
    const bool defGrounded = IsGroundedMon(data, defender);
    int A = BoostedStat(data, attacker, physical ? StatAtk : StatSpa);
    const int defStatIdx = physical ? StatDef : StatSpd;
    // ignoreDefensive (Sacred Sword, Chip Away, Darkest Lariat, NiHiLight): Def/SpD del defensor sin etapas.
    int D = move.ignoreDefensive ? defender.stats[defStatIdx] : BoostedStat(data, defender, defStatIdx);
    // Habilidades que modifican las stats ofensivas, encadenadas como chainModify de Showdown.
    int atkMod = 4096;
    // Choice Band/Specs: el boost se suprime mientras el atacante esta Dynamaxed.
    if (physical && attacker.itemId == "choiceband" && !attacker.dynamaxed) atkMod = ChainMod(atkMod, 6144);
    if (!physical && attacker.itemId == "choicespecs" && !attacker.dynamaxed) atkMod = ChainMod(atkMod, 6144);
    if (physical && (attacker.abilityId == "hugepower" || attacker.abilityId == "purepower")) atkMod = ChainMod(atkMod, 8192);
    if (physical && attacker.abilityId == "guts" && attacker.status != Status::None) atkMod = ChainMod(atkMod, 6144);
    if (!physical && attacker.abilityId == "solarpower" && weather == Weather::Sun) atkMod = ChainMod(atkMod, 6144);
    if (!ctx.ignoreAbility && defender.abilityId == "thickfat" && (move.type == "fire" || move.type == "ice")) {
        atkMod = ChainMod(atkMod, 2048);
    }
    if (atkMod != 4096) A = ModifyDamage(A, atkMod);
    // Objetos que modifican Def/SpD del defensor: Mineral Evolucion (NFE) y Chaleco Asalto (solo SpD).
    // Clima: arena sube SpD x1.5 a Roca; nieve sube Def x1.5 a Hielo (tipos actuales: cuenta Tera).
    if (!physical && weather == Weather::Sand && HasCurrentType(data, defender, "rock")) D = ModifyDamage(D, 6144);
    if (physical && weather == Weather::Snow && HasCurrentType(data, defender, "ice")) D = ModifyDamage(D, 6144);
    int defMod = 4096;
    if (defender.itemId == "eviolite" && data.Species(defender.speciesId).nfe) defMod = ChainMod(defMod, 6144);
    if (!physical && defender.itemId == "assaultvest") defMod = ChainMod(defMod, 6144);
    if (defMod != 4096) D = ModifyDamage(D, defMod);
    if (A < 1) A = 1;
    if (D < 1) D = 1;

    const long long level = attacker.level;
    int bp = basePower >= 0 ? basePower : move.basePower;
    // Potencia en orden de Showdown (BasePower: orden, prioridad desc, velocidad desc):
    // Technician (30) -> Tough Claws/Sand Force/Sheer Force (21) -> terreno (6) -> onBasePower del movimiento (0) -> Dry Skin (0).
    int bpMod = 4096;
    if (attacker.abilityId == "technician" && bp <= 60) bpMod = ChainMod(bpMod, 6144);
    if (attacker.abilityId == "toughclaws" && move.contact) bpMod = ChainMod(bpMod, 5325);
    if (attacker.abilityId == "sandforce" && weather == Weather::Sand &&
        (move.type == "rock" || move.type == "ground" || move.type == "steel")) bpMod = ChainMod(bpMod, 5325);
    if (ctx.sheerForce) bpMod = ChainMod(bpMod, 5325);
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
    if (!ctx.ignoreAbility && defender.abilityId == "dryskin" && move.type == "fire") bpMod = ChainMod(bpMod, 5120);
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
    // Sol: Fuego x1.5, Agua x0.5 (Hydro Steam x1.5); lluvia: Agua x1.5, Fuego x0.5.
    // Climas extremos: Desolate Land Fuego x1.5 (Agua se bloquea antes); Primordial Sea Agua x1.5 (Fuego se bloquea).
    if (weather == Weather::Sun) {
        if (move.id == "hydrosteam") dmg = ModifyDamage(dmg, 6144);
        else if (move.type == "fire") dmg = ModifyDamage(dmg, 6144);
        else if (move.type == "water") dmg = ModifyDamage(dmg, 2048);
    } else if (weather == Weather::Rain) {
        if (move.type == "water") dmg = ModifyDamage(dmg, 6144);
        else if (move.type == "fire") dmg = ModifyDamage(dmg, 2048);
    } else if (weather == Weather::DesolateLand) {
        if (move.type == "fire") dmg = ModifyDamage(dmg, 6144);
    } else if (weather == Weather::PrimordialSea) {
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
        if (attacker.abilityId == "adaptability" && HasCurrentType(data, attacker, move.type)) {
            stabMod = (stabMod == 8192) ? 9216 : 8192;
        }
        if (stabMod != 4096) dmg = ModifyDamage(dmg, stabMod);
    }

    // Efectividad de tipos con tipos actuales del defensor (Tera). Stellar contra objetivo teracristalizado = x2.
    double typeEff = 1.0;
    const std::vector<std::string> defTypes = CurrentTypes(data, defender);
    const bool ignoresImmunity = move.ignoreImmunity ||
        std::find(move.ignoreImmunityTypes.begin(), move.ignoreImmunityTypes.end(), move.type) != move.ignoreImmunityTypes.end();
    if (defender.terastallized && move.type == "stellar") {
        typeEff = 2.0;
        dmg *= 2;
    } else {
        for (const std::string& dt : defTypes) {
            const TypeData& td = data.Type(dt);
            auto it = td.damageTaken.find(move.type);
            double m = (it != td.damageTaken.end()) ? it->second : 1.0;
            // Delta Stream: las debilidades del tipo Volador se neutralizan (no las inmunidades).
            if (weather == Weather::DeltaStream && dt == "flying" && m > 1.0) m = 1.0;
            if (m <= 0.0) {
                if (!ignoresImmunity) return 0;
                continue;
            }
            typeEff *= m;
            if (m >= 1.5) dmg *= 2;
            else if (m < 1.0) dmg /= 2;
        }
    }

    // Quemadura (Facade y Guts la ignoran).
    if (physical && attacker.status == Status::Burn && move.id != "facade" && attacker.abilityId != "guts") {
        dmg = ModifyDamage(dmg, 2048);
    }

    // Modificadores del dano final (Showdown ModifyDamage event): habilidades defensivas + objeto del atacante.
    int finalMod = 4096;
    if (!ctx.ignoreAbility) {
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
    }
    if (attacker.itemId == "lifeorb") finalMod = ChainMod(finalMod, 5324);
    else if (attacker.itemId == "expertbelt" && typeEff > 1.0) finalMod = ChainMod(finalMod, 4915);
    // M1k: Behemoth Bash/Blade y Dynamax Cannon x2 contra un objetivo Dynamaxed.
    if (defender.dynamaxed && (move.id == "behemothbash" || move.id == "behemothblade" || move.id == "dynamaxcannon")) {
        finalMod = ChainMod(finalMod, 8192);
    }
    // Pantallas (onAnyModifyDamage): subOrder 4 y velocidad 0 en Showdown -> se encadenan despues de habilidad/objeto.
    // El critico las ignora; Aurora Veil no apila con Reflect/Light Screen (en x0.5 por lado; dobles no modelados).
    if (!crit) {
        if (physical) {
            if (field.reflect) finalMod = ChainMod(finalMod, 2048);
            else if (field.auroraVeil) finalMod = ChainMod(finalMod, 2048);
        } else {
            if (field.lightScreen) finalMod = ChainMod(finalMod, 2048);
            else if (field.auroraVeil) finalMod = ChainMod(finalMod, 2048);
        }
    }
    if (finalMod != 4096) dmg = ModifyDamage(dmg, finalMod);
    // Z/Max a traves de Protect: x0.25 (el llamador emite ZBroken).
    if (ctx.bypassProtect) dmg = ModifyDamage(dmg, 1024);
    return dmg < 1 ? 1 : dmg;
}

int CalcDamage(const CcData& data, const BattlePokemon& attacker, const BattlePokemon& defender,
               const MoveData& move, bool crit, int roll, int basePower, Weather weather, FieldMods field) {
    // Compatibilidad: copia del atacante y contexto vacio (sin Tera/Z/Max/Protect).
    BattlePokemon att = attacker;
    ActiveMove am;
    am.move = move;
    DamageContext ctx;
    return CalcDamageEx(data, att, defender, am, crit, roll, basePower, weather, field, ctx);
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

// ModifyAccuracy de habilidades del objetivo (Sand Veil en arena, Snow Cloak en nieve/granizo): x3277/4096 con modify.
int AccuracyAbilityModify(const BattlePokemon& def, int accuracy, Weather weather) {
    if ((def.abilityId == "sandveil" && weather == Weather::Sand) ||
        (def.abilityId == "snowcloak" && (weather == Weather::Snow || weather == Weather::Hail))) {
        return ModifyDamage(accuracy, 3277);
    }
    return accuracy;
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
        active[s] = 0;
        for (int i = 0; i < static_cast<int>(team[s].size()); ++i) {
            if (!team[s][i].fainted) {
                active[s] = i;
                break;
            }
        }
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
    pivotPending = false;
    pivotSide = -1;
    pivotRemaining.clear();
    // Habilidades de entrada (clima, terreno e Intimidate) en los iniciales, en orden de velocidad (como runSwitch de
    // Showdown): con dos climas/terrenos de lider el mas lento sustituye al mas rapido. SetTerrain dispara
    // TerrainChange y consume las semillas de los activos que coincidan.
    int order[2] = {0, 1};
    if (EffectiveSpeed(data, Get(1), weather) > EffectiveSpeed(data, Get(0), weather)) std::swap(order[0], order[1]);
    for (int s : order) {
        RunPrimalIfAny(s); // M1k: Primal Reversion automatica tambien para los activos iniciales (Red/Blue Orb)
        ApplyEntryAbility(s);
    }
    // onStart de semillas (prioridad -1) de los iniciales; TerrainChange ya las consume si un lider puso su terreno.
    for (int s : order) ApplyEntrySeed(s);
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

bool IsProtectMoveId(const std::string& id) {
    return id == "protect" || id == "detect" || id == "banefulbunker" || id == "kingsshield" || id == "spikyshield" ||
           id == "obstruct" || id == "burningbulwark" || id == "silktrap" || id == "maxguard";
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
    if (!item->itemUser.empty() &&
        std::find(item->itemUser.begin(), item->itemUser.end(), p.speciesId) == item->itemUser.end()) {
        return info;
    }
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

MaxMoveInfo Battle::GetMaxMove(int side, int moveIndex, int slot) const {
    MaxMoveInfo info;
    if (side < 0 || side > 1 || slot != 0 || team[side].empty()) return info;
    const BattlePokemon& p = team[side][active[side]];
    if (p.fainted) return info;
    if (moveIndex < 0 || moveIndex >= 4 || p.moveIds[moveIndex].empty() || p.pp[moveIndex] <= 0) return info;
    const MoveData& base = data.Move(p.moveIds[moveIndex]);
    if (base.id == "struggle") return info; // Struggle no tiene Max Move
    // Max Guard: movimientos de estado; deshabilitado con Chaleco Asalto (Taunt no modelado en M1k)
    if (base.category == "Status") {
        if (p.itemId == "assaultvest") return info;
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
        if (git != data.moves.end() && git->second.type == base.type) {
            moveId = sp.canGigantamax;
            isGmax = true;
        }
    }
    if (moveId.empty()) {
        const char* mid = MaxMoveIdForType(base.type);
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
    info.type = base.type;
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
    if (c.kind == ChoiceKind::Switch) return IsValidSwitchChoice(side, c.index);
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
    if (pivotPending) return IsValidChoice(pivotSide, chosen[pivotSide]);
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

void Battle::SwitchIn(int side, int teamIndex, bool runEntryAbility, bool runHazards, bool runUpdate) {
    BattlePokemon& out = team[side][active[side]];
    // M1k: los climas extremos (Desolate Land/Primordial Sea/Delta Stream) duran mientras su fuente siga en campo:
    // al salir el Pokemon del bando que los mantiene, el clima termina (Showdown: -weather|none).
    if (extremeWeatherSource == side && teamIndex != active[side] &&
        (weather == Weather::DesolateLand || weather == Weather::PrimordialSea || weather == Weather::DeltaStream)) {
        weather = Weather::None;
        weatherTurns = 0;
        extremeWeatherSource = -1;
        Event we;
        we.type = EventType::Weather;
        we.text = "none";
        we.value = 0;
        Emit(we);
    }
    if (!out.fainted) {
        // M1k: si sale un Pokemon Dynamaxed, el volatil dynamax termina antes de salir (restaura PS/maxPS y emite -end).
        if (out.dynamaxed) EndDynamax(side);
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
    } else if (out.dynamaxed) {
        // Reemplazo de un Dynamaxed debilitado: limpieza silenciosa (hp ya 0).
        out.dynamaxed = false;
        out.dynamaxTurns = 0;
        out.stats[StatHp] = out.baseMaxHp;
    }
    // Volatiles que se pierden al salir (tambien los de un debilitado).
    out.protectKind.clear();
    out.stallCounter = 0;
    out.stallTurns = 0;
    out.focusEnergy = false;
    out.followMe = false;
    out.gmaxChiStrikeLayers = 0;
    out.tailwind = false;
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
    in.protectKind.clear();
    in.stallCounter = 0;
    in.stallTurns = 0;
    in.focusEnergy = false;
    in.followMe = false;
    in.gmaxChiStrikeLayers = 0;
    in.tailwind = sides[side].tailwindTurns > 0; // Tailwind es del lado y sigue activo
    // clearVolatile de Showdown: el que entra cuenta como recien cambiado y limpia el estado de turno.
    // timesAttacked NO se reinicia al cambiar (Showdown 0.11.11 no lo hace). Tera/Mega/formas persisten.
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
    // Trampas de entrada del lado (con los tipos base; antes que Primal Reversion y la habilidad de entrada).
    if (runHazards) ApplyEntryHazards(side);
    // M1k: Primal Reversion automatica al entrar (Red/Blue Orb), despues de trampas y antes de la habilidad de entrada.
    if (runEntryAbility) RunPrimalIfAny(side);
    if (runEntryAbility) {
        ApplyEntryAbility(side);
        // Semilla (onStart prioridad -1): tras trampas y habilidad de este switcher.
        ApplyEntrySeed(side);
        // Slot condition healreplacement (Z-Parting Shot / Z-Memento): cura al entrante antes del Update.
        if (winner < 0) ApplyHealReplacement(side);
    }
    // Update de Showdown tras el lote de cambios: come bayas (Baya Zidra) despues de trampas + habilidad.
    if (runUpdate && winner < 0) {
        TrySitrus(0);
        TrySitrus(1);
    }
}

// Habilidad de entrada al activo del bando: clima (Drizzle/Drought/Sand Stream/Snow Warning) e Intimidate.
void Battle::ApplyEntryAbility(int side) {
    BattlePokemon& p = team[side][active[side]];
    if (p.fainted) return;
    Weather w = Weather::None;
    if (p.abilityId == "drizzle") w = Weather::Rain;
    else if (p.abilityId == "drought") w = Weather::Sun;
    else if (p.abilityId == "sandstream") w = Weather::Sand;
    else if (p.abilityId == "snowwarning") w = Weather::Snow;
    else if (p.abilityId == "desolateland") w = Weather::DesolateLand;
    else if (p.abilityId == "primordialsea") w = Weather::PrimordialSea;
    else if (p.abilityId == "deltastream") w = Weather::DeltaStream;
    if (w != Weather::None) {
        // Duracion 5; la roca del setter la alarga a 8 aunque el clima lo ponga la habilidad (durationCallback de Showdown).
        // Climas extremos (Desolate Land/Primordial Sea/Delta Stream): persistentes (duracion 0, sin contador).
        int turns = 5;
        const bool extreme = (w == Weather::DesolateLand || w == Weather::PrimordialSea || w == Weather::DeltaStream);
        if (extreme) {
            turns = 0;
        } else if ((w == Weather::Sun && p.itemId == "heatrock") || (w == Weather::Rain && p.itemId == "damprock") ||
                   (w == Weather::Sand && p.itemId == "smoothrock") ||
                   ((w == Weather::Snow || w == Weather::Hail) && p.itemId == "icyrock")) {
            turns = 8;
        }
        SetWeather(w, turns, side, "");
    }
    Terrain t = Terrain::None;
    if (p.abilityId == "electricsurge") t = Terrain::Electric;
    else if (p.abilityId == "grassysurge") t = Terrain::Grassy;
    else if (p.abilityId == "psychicsurge") t = Terrain::Psychic;
    else if (p.abilityId == "mistysurge") t = Terrain::Misty;
    if (t != Terrain::None) {
        // durationCallback de Showdown: Terrain Extender del setter alarga a 8 tambien si lo pone la habilidad.
        const int turns = (p.itemId == "terrainextender") ? 8 : 5;
        SetTerrain(t, turns, side, "");
    }
    ApplyIntimidate(side);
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
    if (p.fainted || p.hp <= 0) return;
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
    const int sp0 = team[0][active[0]].fainted ? -1 : EffectiveSpeed(data, team[0][active[0]], weather);
    const int sp1 = team[1][active[1]].fainted ? -1 : EffectiveSpeed(data, team[1][active[1]], weather);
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
int Battle::IndirectDamage(int side, int amount, const std::string& source) {
    BattlePokemon& p = team[side][active[side]];
    if (p.fainted || amount <= 0 || p.abilityId == "magicguard") return 0;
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
        p.fainted = true;
        Event f;
        f.type = EventType::Faint;
        f.side = side;
        Emit(f);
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
    if (p.fainted || p.abilityId.empty()) return;
    const int maxHp = p.stats[StatHp];
    const std::string& ab = p.abilityId;
    if (ab == "dryskin") {
        if (weather == Weather::Rain) {
            int amt = maxHp / 8;
            if (amt < 1) amt = 1;
            HealMon(side, amt, "dryskin");
        } else if (weather == Weather::Sun) {
            int dmg = maxHp / 8;
            if (dmg < 1) dmg = 1;
            IndirectDamage(side, dmg, "dryskin");
        }
    } else if (ab == "raindish") {
        if (weather == Weather::Rain) {
            int amt = maxHp / 16;
            if (amt < 1) amt = 1;
            HealMon(side, amt, "raindish");
        }
    } else if (ab == "icebody") {
        if (weather == Weather::Snow || weather == Weather::Hail) {
            int amt = maxHp / 16;
            if (amt < 1) amt = 1;
            HealMon(side, amt, "icebody");
        }
    } else if (ab == "solarpower") {
        if (weather == Weather::Sun) {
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
        const bool lightClay = userSide >= 0 && userSide <= 1 && team[userSide][active[userSide]].itemId == "lightclay";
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
    // Orden de removeTarget de Defog / onTryHit de Brick Break y compaÃ±Ã­a: Reflect, Light Screen, Aurora Veil.
    bool removed = false;
    if (RemoveSideCondition(side, "reflect", moveId)) removed = true;
    if (RemoveSideCondition(side, "lightscreen", moveId)) removed = true;
    if (RemoveSideCondition(side, "auroraveil", moveId)) removed = true;
    return removed;
}

void Battle::ApplyEntryHazards(int side) {
    BattlePokemon& p = team[side][active[side]];
    if (p.fainted) return;
    const bool boots = (p.itemId == "heavydutyboots");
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
                ApplyStatus(side, layers >= 2 ? Status::BadlyPoisoned : Status::Poison);
            }
        } else if (cond == "stickyweb") {
            if (boots || !grounded) continue;
            std::map<std::string, int> drop;
            drop["spe"] = -1;
            ApplyBoosts(side, drop, "stickyweb", 1 - side);
        }
    }
}

bool Battle::ApplyStatus(int targetSide, Status st, bool silent) {
    BattlePokemon& p = team[targetSide][active[targetSide]];
    if (p.fainted || st == Status::None) return false;
    if (p.status != Status::None) {
        if (!silent) {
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
    bool immune = false;
    switch (st) {
        case Status::Burn: immune = has("fire"); break;
        case Status::Paralysis: immune = has("electric"); break;
        case Status::Poison:
        case Status::BadlyPoisoned: immune = has("poison") || has("steel"); break;
        case Status::Sleep: break; // sin inmunidad de tipo
        case Status::Freeze: immune = HasCurrentType(data, p, "ice"); break;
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
    // El sol impide congelar (SunnyDay.onImmunity de Showdown); Desolate Land tambien (onImmunity frz).
    if (st == Status::Freeze && (weather == Weather::Sun || weather == Weather::DesolateLand)) immune = true;
    // Terreno: Electric Terrain impide dormir a grounded; Misty Terrain impide cualquier estado primario a grounded.
    if (terrain == Terrain::Electric && st == Status::Sleep && IsGroundedMon(data, p)) immune = true;
    if (terrain == Terrain::Misty && IsGroundedMon(data, p)) immune = true;
    if (immune) {
        if (!silent) {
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
    if (terrain == Terrain::Misty && IsGroundedMon(data, p)) return false; // Misty Terrain: sin confusion (sin RNG)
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

bool Battle::IsProtectMove(const std::string& id) const {
    return IsProtectMoveId(id);
}

void Battle::SyncTailwindFlags(int side) {
    if (side < 0 || side > 1 || team[side].empty()) return;
    team[side][active[side]].tailwind = sides[side].tailwindTurns > 0;
}

void Battle::ApplyHealReplacement(int side) {
    if (side < 0 || side > 1) return;
    if (!sides[side].healreplacement) return;
    sides[side].healreplacement = false;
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

// Contador `stall` de Protect/Max Guard (condiciones.js): 1.er uso 100 % (counter=3), siguientes Random(counter) < 1
// con counter x3 hasta 729; fallo borra el stall; sin usar un turno el residual lo reduce a 0.
bool Battle::StallMove(int side) {
    BattlePokemon& p = team[side][active[side]];
    if (p.stallTurns <= 0 || p.stallCounter <= 0) {
        p.stallCounter = 3;
        p.stallTurns = 2;
        return true;
    }
    if (rng.Random(p.stallCounter) < 1) {
        if (p.stallCounter < 729) {
            p.stallCounter *= 3;
            if (p.stallCounter > 729) p.stallCounter = 729;
        }
        p.stallTurns = 2;
        return true;
    }
    p.stallCounter = 0;
    p.stallTurns = 0;
    return false;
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
                am.move.contact = false;
                am.move.protectFlag = false;
                am.move.soundFlag = false;
                am.move.bypassSubFlag = false;
                am.move.powderFlag = false;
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
    // Sheer Force: si el movimiento base tiene secundarios, se eliminan (sin tiradas) y se marca el boost x1.3.
    if (p.abilityId == "sheerforce" && (!am.move.secondaries.empty() || am.move.secondary.present)) {
        am.move.secondaries.clear();
        am.move.secondary = SecondaryData{};
        am.move.selfBoosts.clear();
        am.move.selfBoostBoosts.clear();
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
        const int amount = att.stats[StatHp] / 6;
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

void Battle::ResolveAction(int side, int idx, const ActiveMove& amIn) {
    if (winner >= 0) return;
    BattlePokemon& att = team[side][active[side]];
    if (att.fainted) return;
    if (idx < 0 || idx >= 4 || att.moveIds[idx].empty()) return;
    ActiveMove am = amIn;          // copia mutable (bypassProtect, etc.)
    MoveData& mv = am.move;
    const int foe = 1 - side;
    BattlePokemon& def = team[foe][active[foe]];
    if (def.fainted) return;
    actionSelfSwitch = false;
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
    auto emitFailed = [&](const std::string& text) {
        Event e;
        e.type = EventType::Failed;
        e.side = side;
        e.otherSide = foe;
        e.moveId = mv.id;
        e.text = text;
        Emit(e);
    };

    // --- Antes de moverse, en prioridad Showdown: sueno/congelacion (10) -> flinch (8) -> confusion (3) -> paralisis (1) ---
    if (att.status == Status::Sleep) {
        if (att.statusCounter > 0) att.statusCounter--;
        if (att.statusCounter > 0) {
            emitFailed("asleep");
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
            emitFailed("frozen");
            return;
        }
    }
    if (att.flinch) {
        att.flinch = false;
        emitFailed("flinch");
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
        emitFailed("fullyparalyzed");
        return;
    }
    if (att.pp[idx] <= 0) {
        emitFailed("nop");
        return;
    }
    att.pp[idx]--;
    // Objetos Choice: se bloquea la ranura usada (volatile choicelock de Showdown; se limpia al cambiar).
    // Mientras el usuario esta Dynamaxed el lock se ignora y no se fija; Z/Max no usan lock de Choice.
    if (!att.dynamaxed && !am.isZ && !am.isMax &&
        (att.itemId == "choiceband" || att.itemId == "choicespecs" || att.itemId == "choicescarf")) {
        att.choiceLockSlot = idx;
    }
    // M1k: ultimo movimiento intentado (para G-Max Depletion; se limpia al cambiar).
    att.lastMoveId = am.move.id;
    att.lastMoveBaseId = am.baseMoveId;
    att.lastMoveWasZ = am.isZ;
    att.lastMoveWasMax = am.isMax;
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
    // ModifyType de Terrain Pulse (tipo segun terreno si el usuario esta grounded) y Raging Bull (formas de Paldea).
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
    if (am.isZ || am.isMax) used.text = am.baseMoveId;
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

    // M1k: climas extremos (onTryMovePriority 1): Desolate Land bloquea movimientos de Agua dañinos;
    // Primordial Sea bloquea los de Fuego dañinos (los de estado pasan).
    if ((weather == Weather::DesolateLand && am.move.type == "water" && am.move.category != "Status") ||
        (weather == Weather::PrimordialSea && am.move.type == "fire" && am.move.category != "Status")) {
        Event e;
        e.type = EventType::Failed;
        e.side = side;
        e.otherSide = foe;
        e.moveId = am.move.id;
        e.text = (weather == Weather::DesolateLand) ? "desolateland" : "primordialsea";
        Emit(e);
        return;
    }

    // onTry de Showdown (antes de TryHit/inmunidades/precision, sin tiradas):
    // - Steel Roller falla si no hay ningun terreno activo.
    // - Aurora Veil falla si no hay nieve ni granizo.
    if (mv.id == "steelroller" && terrain == Terrain::None) {
        emitFailed("noterrain");
        return;
    }
    if (mv.id == "auroraveil" && weather != Weather::Snow && weather != Weather::Hail) {
        emitFailed("weather");
        return;
    }

    // --- M1k: PrepareHit de Protect-family / Max Guard (stall) ---
    if (IsProtectMove(am.move.id)) {
        if (!StallMove(side)) {
            emitFailed("stall");
            return; // turnMoveResult queda en fallo
        }
        std::string kind;
        if (am.move.id == "maxguard") kind = "maxguard";
        else if (am.move.id == "protect" || am.move.id == "detect") kind = "protect";
        else kind = am.move.id;
        att.protectKind = kind;
        turnMoveResult[side] = 1;
        Event act;
        act.type = EventType::Activate;
        act.side = side;
        act.moveId = am.move.id;
        act.text = kind;
        act.value = 1;
        Emit(act);
        return;
    }

    // Psychic Terrain (onTryHitPriority 4, ANTES de Protect/escudos, habilidades onTryHit, inmunidad de tipo y
    // precision): bloquea movimientos de prioridad > 0 contra objetivos grounded; sin tiradas; cuenta como fallo.
    if (terrain == Terrain::Psychic && OnTryHitTargetsFoe(mv.target) && IsGrounded(def) &&
        MovePriority(data, mv, att, terrain) > 0) {
        emitFailed("psychicterrain");
        return;
    }

    // --- M1k: TryHit del objetivo: escudos Protect-family / Max Guard ---
    // (checkMoveBypassesProtect: los Z/Max dañinos atraviesan Protect con bypassProtect (x0.25 y -zbroken),
    //  salvo gmaxoneblow/gmaxrapidflow; Max Guard bloquea todo salvo su lista blanca.)
    bool bypassProtectNow = false;
    const bool targetsFoe = OnTryHitTargetsFoe(mv.target);
    if (targetsFoe && !def.fainted && !def.protectKind.empty()) {
        const std::string shield = def.protectKind;
        if (shield == "maxguard") {
            static const char* whitelist[] = {"acupressure", "afteryou", "allyswitch", "aromatherapy", "aromaticmist",
                                              "coaching", "confide", "copycat", "curse", "decorate", "doomdesire",
                                              "feint", "futuresight", "gmaxoneblow", "gmaxrapidflow", "healbell",
                                              "holdhands", "howl", "junglehealing", "lifedew", "meanlook", "perishsong",
                                              "playnice", "powertrick", "roar", "roleplay", "tearfullook"};
            bool allowed = false;
            for (const char* w : whitelist) {
                if (am.move.id == w) {
                    allowed = true;
                    break;
                }
            }
            if (!allowed) {
                Event act;
                act.type = EventType::Activate;
                act.side = foe;
                act.otherSide = side;
                act.moveId = am.move.id;
                act.text = "maxguard";
                Emit(act);
                turnMoveResult[side] = 1; // bloqueo por escudo = NOT_FAIL
                return;
            }
        } else {
            const bool blockStatus = (shield == "protect" || shield == "banefulbunker" || shield == "spikyshield");
            const bool blocked = (am.move.category != "Status" || blockStatus) && am.move.protectFlag;
            if (blocked) {
                // Efectos de contacto del escudo (antes de inmunidades; solo movimientos de contacto).
                if (am.move.contact && att.itemId != "protectivepads") {
                    if (shield == "banefulbunker") {
                        ApplyStatus(side, Status::Poison, true);
                    } else if (shield == "kingsshield") {
                        std::map<std::string, int> drop;
                        drop["atk"] = -1;
                        ApplyBoosts(side, drop, am.move.id, foe);
                    } else if (shield == "spikyshield") {
                        if (att.abilityId != "magicguard" && !att.fainted) {
                            int dmg = team[foe][active[foe]].stats[StatHp] / 8;
                            if (dmg < 1) dmg = 1;
                            att.hp -= dmg;
                            if (att.hp < 0) att.hp = 0;
                            Event d;
                            d.type = EventType::Damage;
                            d.side = side;
                            d.otherSide = foe;
                            d.moveId = am.move.id;
                            d.value = dmg;
                            d.text = "spikyshield";
                            Emit(d);
                            att.hurtThisTurn = true;
                            if (att.hp == 0) {
                                att.fainted = true;
                                Event f;
                                f.type = EventType::Faint;
                                f.side = side;
                                Emit(f);
                                CheckWinner();
                            }
                        }
                    } else if (shield == "obstruct") {
                        std::map<std::string, int> drop;
                        drop["def"] = -2;
                        ApplyBoosts(side, drop, am.move.id, foe);
                    } else if (shield == "burningbulwark") {
                        ApplyStatus(side, Status::Burn, true);
                    } else if (shield == "silktrap") {
                        std::map<std::string, int> drop;
                        drop["spe"] = -1;
                        ApplyBoosts(side, drop, am.move.id, foe);
                    }
                }
                Event act;
                act.type = EventType::Activate;
                act.side = foe;
                act.otherSide = side;
                act.moveId = am.move.id;
                act.text = "protect";
                Emit(act);
                turnMoveResult[side] = 1;
                return;
            }
            if (am.isZOrMaxPowered && am.move.id != "gmaxoneblow" && am.move.id != "gmaxrapidflow") {
                bypassProtectNow = true;
                am.bypassProtect = true;
            }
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
            e.text = (id == "grassknot") ? "dynamax" : "dynamax";
            Emit(e);
            return;
        }
        if (id == "fissure" || id == "guillotine" || id == "horndrill" || id == "sheercold") {
            Event e;
            e.type = EventType::Failed;
            e.side = side;
            e.otherSide = foe;
            e.moveId = id;
            e.text = "ohko";
            Emit(e);
            return;
        }
    }

    // Habilidades con onTryHit (Showdown hitStepTryHitEvent, ANTES de inmunidad de tipo y precision: sin tirada).
    // Los movimientos con ignoreAbility (Z/G-Max concretos) ignoran las habilidades del objetivo.
    {
        if (OnTryHitTargetsFoe(mv.target) && !def.abilityId.empty() && !am.ignoreAbility) {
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
                // Wonder Guard: solo pasan los movimientos supereficaces (con tipos actuales / Tera).
                double effWG = TypeEffectiveness(data, mv.type, CurrentTypes(data, def));
                if (def.terastallized && mv.type == "stellar") effWG = 2.0;
                if (!(effWG > 1.0)) immune = true;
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
                emitFailed("abilityimmune");
                return;
            }
        }
    }

    // Inmunidad de tipo ANTES de la tirada de precision (como hitStepTypeImmunity de Showdown).
    // Los movimientos de estado ignoran la inmunidad de tipo salvo si ignoreImmunity es false (Onda Trueno).
    // Tipos actuales del defensor (Tera). Levitate: inmune a Tierra por habilidad (se ignora con ignoreAbility).
    const std::vector<std::string> defTypesNow = CurrentTypes(data, def);
    const bool levitateGround = (def.abilityId == "levitate" && mv.type == "ground" && !am.ignoreAbility);
    if (!IgnoresTypeImmunity(mv) &&
        (TypeEffectiveness(data, mv.type, defTypesNow) <= 0.0 || levitateGround)) {
        emitFailed("typeimmune");
        return;
    }

    // Precision (Showdown hitStepAccuracy): ModifyAccuracy de habilidades del objetivo (Sand Veil/Snow Cloak),
    // etapas de precision del usuario menos evasion del objetivo, truncado; Toxic de tipo Veneno y estados con
    // objetivo propio aciertan sin tirada. Thunder/Hurricane: lluvia = true (sin tirada), sol = 50; Blizzard:
    // nieve/granizo = true (si no, 70 de los datos).
    bool hasAcc = mv.hasAccuracy;
    int accBase = mv.accuracy;
    if (mv.id == "thunder" || mv.id == "hurricane") {
        if (weather == Weather::Rain) hasAcc = false;
        else if (weather == Weather::Sun) { hasAcc = true; accBase = 50; }
    } else if (mv.id == "blizzard" && (weather == Weather::Snow || weather == Weather::Hail)) {
        hasAcc = false;
    }
    if (hasAcc) {
        // ModifyAccuracy de Showdown: Sand Veil en arena y Snow Cloak en nieve/granizo (x3277/4096).
        if (!am.ignoreAbility) accBase = AccuracyAbilityModify(def, accBase, weather);
        bool alwaysHit = (mv.target == "self" && mv.category == "Status");
        if (mv.id == "toxic") {
            if (HasCurrentType(data, att, "poison")) alwaysHit = true;
        }
        if (!alwaysHit) {
            const int acc = AccuracyAfterStages(accBase, att.boosts[StatAccuracy], def.boosts[StatEvasion], mv.ignoreEvasion);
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

    // Brick Break / Psychic Fangs / Raging Bull (onTryHit tras precision e inmunidades, antes del dano): rompen
    // Reflect, Light Screen y Aurora Veil del lado objetivo (no rompen si el movimiento falla o el objetivo es inmune).
    if (mv.IsDamaging() && mv.breaksScreens && !am.isZ && !am.isMax) {
        RemoveScreens(foe, mv.id);
    }

    if (mv.IsDamaging()) {
        if (def.fainted) return;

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

        // Dano fijo (Seismic Toss = nivel, Dragon Rage = 40, Guardian of Alola): sin critico, randomizer, STAB,
        // tipos ni quemadura.
        if (mv.fixedDamage != -1 || guardian) {
            if (guardian) {
                if (guardianZBroken) {
                    Event zb;
                    zb.type = EventType::ZBroken;
                    zb.side = foe;
                    zb.otherSide = side;
                    zb.moveId = mv.id;
                    Emit(zb);
                }
            }
            int dmg = guardian ? guardianDmg : ((mv.fixedDamage == -2) ? att.level : mv.fixedDamage);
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
            // Max/Z special effects after hitting (Guardian of Alola is a Z specific without extra effect).
            if (am.isMax) ApplyMaxEffects(side, am, 1);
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
        mctx.magnitudeBp = magnitudeBp;
        if (EffectiveBasePower(data, att, def, mv, mctx, weather, terrain) <= 0) {
            // Potencia variable aun no soportada (Beat Up, Spit Up, Fling...): falla sin critico ni tirada de dano.
            emitFailed("nobp");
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
        double eff = TypeEffectiveness(data, mv.type, defTypesNow);
        if (def.terastallized && mv.type == "stellar") eff = 2.0;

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
                        if (!def.dynamaxed) def.flinch = true; // M1k: un Dynamaxed no puede hacer flinch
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
        DamageContext dctx; // contexto por uso (stellarBoosted persiste entre golpes del mismo movimiento)
        dctx.bypassProtect = am.bypassProtect && !guardian;
        dctx.ignoreAbility = am.ignoreAbility;
        dctx.sheerForce = am.sheerForce;
        if (guardian) dctx.bypassProtect = false;
        for (int h = 0; h < hits; ++h) {
            // Multiaccuracy (Population Bomb, Triple Kick/Axel): cada golpe tras el primero tira su precision con
            // la tabla multiplicativa de Showdown (sin truncar); si falla, el movimiento se corta.
            if (h > 0 && mv.multiaccuracy && hasAcc) {
                double acc = MultiAccuracyPerHit(mv.accuracy, att.boosts[StatAccuracy], def.boosts[StatEvasion], mv.ignoreEvasion);
                if (acc > 0 && acc == static_cast<double>(static_cast<long long>(acc))) {
                    if (!am.ignoreAbility) acc = static_cast<double>(AccuracyAbilityModify(def, static_cast<int>(acc), weather));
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
            const int bp = EffectiveBasePower(data, att, def, mv, mctx, weather, terrain);
            // Critico como Showdown getDamage: willCrit definido -> ese valor sin tirada;
            // si no, critRatio efectivo (move.critRatio + Focus Energy 2 + capas G-Max Chi Strike) limitado a 4.
            bool crit = false;
            int critRatioEff = mv.critRatio + (att.focusEnergy ? 2 : 0) + att.gmaxChiStrikeLayers;
            if (critRatioEff > 4) critRatioEff = 4;
            if (critRatioEff < 0) critRatioEff = 0;
            if (mv.willCrit >= 0) {
                crit = (mv.willCrit == 1);
            } else if (critRatioEff > 0) {
                static const int critMult[5] = {0, 24, 8, 2, 1};
                crit = (rng.Random(critMult[critRatioEff]) < 1);
            }
            const int roll = rng.Random(16);
            FieldMods field;
            field.terrain = terrain;
            field.reflect = sides[foe].reflectTurns > 0;
            field.lightScreen = sides[foe].lightScreenTurns > 0;
            field.auroraVeil = sides[foe].auroraVeilTurns > 0;
            const int dmg = CalcDamageEx(data, att, def, am, crit, roll, bp, weather, field, dctx);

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
            // Banda Focus: a PS lleno sobrevive con 1 PS y se consume (solo en el golpe).
            int appliedDmg = dmg;
            if (def.itemId == "focussash" && def.hp >= def.stats[StatHp] && appliedDmg >= def.hp) {
                appliedDmg = def.hp - 1;
                def.itemId.clear();
            }
            const int hpBefore = def.hp;
            def.hp -= appliedDmg;
            if (def.hp < 0) def.hp = 0;
            totalActual += hpBefore - def.hp;
            ++hitsDone;
            Event d;
            d.type = EventType::Damage;
            d.side = foe;
            d.otherSide = side;
            d.moveId = mv.id;
            d.value = appliedDmg;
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
        // Rapid Spin (onAfterHit de Showdown): tras golpear con dano limpia las trampas del lado del usuario
        // (tambien si el golpe debilita al objetivo; el atacante debe seguir vivo).
        if (mv.id == "rapidspin" && hitsDone > 0 && !att.fainted) {
            RemoveAllHazards(side, mv.id);
        }
        // Steel Roller (onHit de Showdown): tras golpear con dano limpia el terreno (tambien si debilita; no si fallo/immune).
        if (mv.id == "steelroller" && hitsDone > 0) {
            ClearTerrain(mv.id);
        }
        // M1k: Tera Blast Stellar (move.self = {boosts:{atk:-1,spa:-1}}): tirada Random(100) de selfDrops y descenso.
        if (am.teraBlastStellarDrop && hitsDone > 0) {
            (void)rng.Random(100);
            if (!att.fainted) {
                std::map<std::string, int> drop;
                drop["atk"] = -1;
                drop["spa"] = -1;
                ApplyBoosts(side, drop, mv.id, side);
            }
        }
        // M1k: efectos de Z especificos tras golpear (solo si el movimiento ha golpeado con dano).
        if (am.isSpecificZ && hitsDone > 0) {
            if (mv.id == "genesissupernova") {
                SetTerrain(Terrain::Psychic, 5, side, mv.id);
            } else if (mv.id == "splinteredstormshards") {
                ClearTerrain(mv.id);
            }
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
        // selfBoost (Scale Shot, Clanging Scales, Clangorous Soulblaze): tras acertar el movimiento, una sola vez y sin tirada.
        if (hitsDone > 0 && !att.fainted && !mv.selfBoostBoosts.empty()) {
            ApplyBoosts(side, mv.selfBoostBoosts, mv.id, side);
        }
        // M1k: efectos de Max/G-Max (self.onHit / onHit) si el movimiento ha golpeado con dano.
        if (am.isMax && hitsDone > 0) ApplyMaxEffects(side, am, hitsDone);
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
    bool selfSwitchAllowed = true;
    if (mv.id == "partingshot") {
        // onHit de Parting Shot: Atk -1 y SpA -1 al objetivo; si no cambia nada no autoconmuta.
        std::map<std::string, int> drop;
        drop["atk"] = -1;
        drop["spa"] = -1;
        const bool changed = ApplyBoosts(tgt, drop, mv.id, side);
        if (changed) didSomething = true;
        else selfSwitchAllowed = false;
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
            if (!team[tgt][active[tgt]].dynamaxed) {
                team[tgt][active[tgt]].flinch = true;
                didSomething = true;
            }
        }
    }
    if (!mv.status.empty()) {
        const Status st = StatusFromCode(mv.status);
        if (st != Status::None) {
            if (ApplyStatus(tgt, st)) didSomething = true;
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
        if ((w == Weather::Sun && att.itemId == "heatrock") || (w == Weather::Rain && att.itemId == "damprock") ||
            (w == Weather::Sand && att.itemId == "smoothrock") ||
            ((w == Weather::Snow || w == Weather::Hail) && att.itemId == "icyrock")) {
            turns = 8;
        }
        if (SetWeather(w, turns, side, mv.id)) didSomething = true;
        else statusMoveFailed = true;
    }
    // Terrenos (Electric/Grassy/Psychic/Misty Terrain): duran 5 turnos (8 con Terrain Extender del usuario).
    if (!mv.terrain.empty()) {
        const Terrain t = TerrainFromCode(mv.terrain);
        const int turns = (att.itemId == "terrainextender") ? 8 : 5;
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
        if (ApplyBoosts(tgt, evaDrop, mv.id, side)) ok = true;
        RemoveScreens(tgt, mv.id);
        if (RemoveAllHazards(tgt, mv.id)) ok = true;
        if (RemoveAllHazards(side, mv.id)) ok = true;
        ClearTerrain(mv.id);
        if (ok) didSomething = true;
        else statusMoveFailed = true;
    }
    // Movimientos de estado con efectos que el motor modela (etapas, curación, confusión/flinch, estado primario,
    // trampas, pantallas, tailwind, clima, terreno, Chilly Reception, Parting Shot, Haze y Defog).
    const bool hasModeledEffect = !mv.boosts.empty() || mv.healNum > 0 ||
                                  mv.volatileStatus == "confusion" || mv.volatileStatus == "flinch" ||
                                  !mv.status.empty() || modeledSide || !mv.weather.empty() ||
                                  !mv.terrain.empty() || chilly || mv.id == "defog" ||
                                  mv.id == "partingshot" || mv.id == "haze";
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
        const bool selfSwitchOk = (chilly ? chillySelfSwitch : (mv.selfSwitch && selfSwitchAllowed));
        if (selfSwitchOk && !att.fainted && AnyAliveBench(side)) actionSelfSwitch = true;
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
        if (!weatherEnded) {
            int ord[2] = {0, 1};
            const int sp0 = team[0][active[0]].fainted ? -1 : EffectiveSpeed(data, team[0][active[0]], weather);
            const int sp1 = team[1][active[1]].fainted ? -1 : EffectiveSpeed(data, team[1][active[1]], weather);
            if (sp1 > sp0) std::swap(ord[0], ord[1]);
            for (int k = 0; k < 2 && winner < 0; ++k) {
                const int s = ord[k];
                BattlePokemon& p = team[s][active[s]];
                if (p.fainted) continue;
                WeatherAbilityTick(s); // onWeather de habilidad (Dry Skin, Rain Dish, Ice Body, Solar Power)
                if (p.fainted) continue;
                if (weather == Weather::Sand) {
                    const bool immune = HasCurrentType(data, p, "rock") || HasCurrentType(data, p, "ground") ||
                                        HasCurrentType(data, p, "steel") || p.abilityId == "sandveil" ||
                                        p.abilityId == "sandrush" || p.abilityId == "sandforce";
                    if (!immune) {
                        int dmg = p.stats[StatHp] / 16;
                        if (dmg < 1) dmg = 1;
                        IndirectDamage(s, dmg, "sandstorm");
                    }
                } else if (weather == Weather::Hail) {
                    const bool immune = HasCurrentType(data, p, "ice") || p.abilityId == "icebody" || p.abilityId == "snowcloak";
                    if (!immune) {
                        int dmg = p.stats[StatHp] / 16;
                        if (dmg < 1) dmg = 1;
                        IndirectDamage(s, dmg, "hail");
                    }
                }
            }
            // Showdown: cada eachEvent("Weather") va seguido de eachEvent("Update") (Baya Zidra) para todos los activos.
            if (winner < 0) {
                TrySitrus(0);
                TrySitrus(1);
            }
        }
    }
    if (winner >= 0) return;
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
        const int sp0 = team[0][active[0]].fainted ? -1 : EffectiveSpeed(data, team[0][active[0]], weather);
        const int sp1 = team[1][active[1]].fainted ? -1 : EffectiveSpeed(data, team[1][active[1]], weather);
        if (sp1 > sp0) std::swap(ordG[0], ordG[1]);
        for (int k = 0; k < 2 && winner < 0; ++k) {
            const int s = ordG[k];
            const BattlePokemon& p = team[s][active[s]];
            if (p.fainted || !IsGroundedMon(data, p)) continue;
            int amount = p.stats[StatHp] / 16;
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
            if (p.abilityId == "shedskin" || (p.abilityId == "hydration" && weather == Weather::Rain)) shed.push_back(s);
        }
        if (shed.size() == 2) {
            const int sp0 = EffectiveSpeed(data, team[shed[0]][active[shed[0]]], weather);
            const int sp1 = EffectiveSpeed(data, team[shed[1]][active[shed[1]]], weather);
            if (sp1 > sp0) std::swap(shed[0], shed[1]);
        }
        for (int s : shed) {
            BattlePokemon& p = team[s][active[s]];
            bool cure = false;
            if (p.abilityId == "shedskin") cure = rng.Random(100) < 33;
            else if (p.abilityId == "hydration" && weather == Weather::Rain) cure = true;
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
        const int sp0 = team[0][active[0]].fainted ? -1 : EffectiveSpeed(data, team[0][active[0]], weather);
        const int sp1 = team[1][active[1]].fainted ? -1 : EffectiveSpeed(data, team[1][active[1]], weather);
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
        ticks.push_back({s, order, EffectiveSpeed(data, p, weather)});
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
        }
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
    // Update de Showdown al terminar el residual (capa de eventos): la Baya Zidra se comprueba al final del lote,
    // no entre cada dano residual (si un Pokemon cae durante el residual, no come baya).
    if (winner < 0) {
        TrySitrus(0);
        TrySitrus(1);
    }
    // M1k: contador de Dynamax (onResidualPriority -100): al final de todos los residuales, cada activo no debilitado
    // con Dynamax activo suma 1 turno (expira al llegar a 3 en FinishTurn, despues del residual).
    if (winner < 0) {
        for (int s = 0; s < 2; ++s) {
            BattlePokemon& p = team[s][active[s]];
            if (!p.fainted && p.dynamaxed) p.dynamaxTurns++;
        }
    }
}

void Battle::Step() {
    if (winner >= 0 || !BothChosen()) return;
    events.clear();

    // --- Reanudacion de un pivote a mitad de turno (Chilly Reception / Z-Parting Shot): el bando que pivota ya
    // eligio cambio con ChooseSwitch. Se introduce al nuevo activo (trampas, habilidad, semilla, healreplacement,
    // Update), se resuelven los movimientos rivales pendientes (con su ActiveMove) y se cierra el turno. ---
    if (pivotPending) {
        const int ps = pivotSide;
        const int to = chosen[pivotSide].index;
        chosen[0] = Choice{};
        chosen[1] = Choice{};
        pendingGimmick[0] = GimmickChoice{};
        pendingGimmick[1] = GimmickChoice{};
        pivotPending = false;
        pivotSide = -1;
        std::vector<PendingMove> remaining = pivotRemaining;
        pivotRemaining.clear();
        SwitchIn(ps, to, true, true, true);
        for (size_t i = 0; i < remaining.size(); ++i) {
            if (winner >= 0) break;
            const int s = remaining[i].side;
            if (team[s][active[s]].fainted) {
                pendingMove[s] = false;
                continue;
            }
            actionSelfSwitch = false;
            ResolveAction(s, remaining[i].index, remaining[i].am);
            pendingMove[s] = false;
            if (winner < 0 && actionSelfSwitch && !team[s][active[s]].fainted && AnyAliveBench(s)) {
                pivotPending = true;
                pivotSide = s;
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
        // Primero cambian todos los reemplazos (sin trampas ni habilidades) y despues se procesan trampas + habilidad
        // de entrada de cada reemplazo en orden de la velocidad que tenian ANTES de las trampas (Showdown: switchIn
        // inserta runSwitch y updateSpeed se calcula antes de aplicar Sticky Web; fieldEvent("SwitchIn") ordena los
        // handlers por esa velocidad: trampas (subOrder 4) y luego habilidad (subOrder 7) de cada switcher).
        std::vector<int> entered;
        int preSpeed[2] = {0, 0};
        for (int s = 0; s < 2; ++s) {
            if (winner >= 0) break;
            if (NeedsReplacement(s)) {
                preSpeed[s] = EffectiveSpeed(data, team[s][c[s].index], weather);
                SwitchIn(s, c[s].index, false, false, false);
                // En Showdown el reemplazo ocurre antes del endTurn, que limpia newlySwitched: en el turno
                // siguiente el que entro por reemplazo NO cuenta como recien cambiado (sonda payback_after_replacement).
                team[s][active[s]].newlySwitched = false;
                entered.push_back(s);
            }
        }
        if (entered.size() == 2) {
            const int sp0 = preSpeed[entered[0]];
            const int sp1 = preSpeed[entered[1]];
            if (sp1 > sp0) std::swap(entered[0], entered[1]);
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
        // M1k: slot condition healreplacement (Z-Parting Shot / Z-Memento) tras habilidad/semilla y antes del Update.
        for (int s : entered) {
            if (winner >= 0) break;
            ApplyHealReplacement(s);
        }
        // eachEvent("Update") tras runSwitch: Baya Zidra despues del lote de trampas + habilidades.
        if (winner < 0) {
            TrySitrus(0);
            TrySitrus(1);
        }
        return;
    }

    const Choice c[2] = {chosen[0], chosen[1]};
    chosen[0] = Choice{};
    chosen[1] = Choice{};
    pendingGimmick[0] = GimmickChoice{};
    pendingGimmick[1] = GimmickChoice{};
    pendingMove[0] = pendingMove[1] = false;
    turnMoveResult[0] = turnMoveResult[1] = 0;

    // --- Fase 1: cambios voluntarios (siempre antes que las gimmicks y los movimientos) ---
    struct Swap {
        int side;
        int teamIndex;
        int speed;
    };
    std::vector<Swap> swaps;
    for (int s = 0; s < 2; ++s) {
        if (c[s].kind == ChoiceKind::Switch && IsValidSwitchChoice(s, c[s].index)) {
            swaps.push_back({s, c[s].index, EffectiveSpeed(data, Get(s), weather)});
        }
    }
    if (swaps.size() == 2) {
        const bool swap = swaps[1].speed > swaps[0].speed ||
                          (swaps[1].speed == swaps[0].speed && rng.Random(2) == 1);
        if (swap) std::swap(swaps[0], swaps[1]);
    }
    for (const Swap& sw : swaps) {
        if (winner >= 0) break;
        SwitchIn(sw.side, sw.teamIndex, true, true, false);
    }
    // eachEvent("Update") de Showdown tras runSwitch: Baya Zidra tras el lote de cambios (trampas + habilidades).
    if (winner < 0) {
        TrySitrus(0);
        TrySitrus(1);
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
        ams[s] = BuildActiveMove(s, c[s], c[s].index);
        prio[s] = ams[s].actionPriority;
        speed[s] = EffectiveSpeed(data, team[s][active[s]], weather);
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
        actionSelfSwitch = false;
        ResolveAction(s, c[s].index, ams[s]);
        pendingMove[s] = false;
        if (winner < 0 && actionSelfSwitch && !team[s][active[s]].fainted && AnyAliveBench(s)) {
            // Autoconmutacion (Chilly Reception / Z-Parting Shot): se pausa el turno y se pide cambio solo al
            // bando que pivota; los movimientos rivales pendientes conservan su ActiveMove.
            pivotPending = true;
            pivotSide = s;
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
        p.newlySwitched = false;
        p.hurtThisTurn = false;
        p.hitByFoeThisTurn = false;
        p.lastTurnMoveFailed = (turnMoveResult[s] == 2);
        turnMoveResult[s] = 0;
        pendingMove[s] = false;
        // M1k: escudos de un turno y stall (duracion 2; tras el turno de uso queda 1; un turno sin Protect lo borra).
        p.protectKind.clear();
        p.followMe = false;
        if (p.stallTurns > 0) {
            p.stallTurns--;
            if (p.stallTurns == 0) p.stallCounter = 0;
        }
    }
    turnCount++;

    Event end;
    end.type = EventType::TurnEnd;
    Emit(end);
}

} // namespace cc
