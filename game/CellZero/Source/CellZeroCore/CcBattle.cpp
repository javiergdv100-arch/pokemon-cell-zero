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
        default: return "";
    }
}

// Acepta los codigos del motor y los ids de Showdown ("SunnyDay","RainDance","Sandstorm","snowscape","hail", sin distinguir mayusculas).
Weather WeatherFromCode(const std::string& code) {
    std::string c;
    c.reserve(code.size());
    for (char ch : code) c.push_back((ch >= 'A' && ch <= 'Z') ? static_cast<char>(ch - 'A' + 'a') : ch);
    if (c == "sun" || c == "sunnyday") return Weather::Sun;
    if (c == "rain" || c == "raindance") return Weather::Rain;
    if (c == "sand" || c == "sandstorm") return Weather::Sand;
    if (c == "snow" || c == "snowscape") return Weather::Snow;
    if (c == "hail") return Weather::Hail;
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
    // M1m:
    p.pendingMoveThisTurn = 0;
    p.moveThisTurnResult = 0;
    p.lastMoveId.clear();
    p.lastMoveTargetSide = -1;
    p.lastMoveTargetSlot = -1;
    p.lastMoveTargetLoc = 0;
    p.helpingHandStacks = 0;
    p.followMe = false;
    p.followMeOrder = 0;
    p.ragePowder = false;
    p.ragePowderOrder = 0;
    p.allySwitchCounter = 0;
    p.allySwitchTurns = 0;
    p.attackedByMask[0] = 0;
    p.attackedByMask[1] = 0;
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

// Clima efectivo de un Pokemon (Utility Umbrella ignora sol y lluvia; arena/nieve/granizo no cambian).
Weather EffectiveWeatherFor(Weather fieldWeather, const BattlePokemon& p) {
    if (p.itemId == "utilityumbrella" && (fieldWeather == Weather::Sun || fieldWeather == Weather::Rain)) return Weather::None;
    return fieldWeather;
}

// Velocidad efectiva: etapas; modificadores de velocidad (Choice Scarf, objetos de peso/velocidad y habilidades de
// clima x2) encadenados como chainModify y aplicados una vez con modify; despues la paralisis x50/100 truncando.
int EffectiveSpeed(const CcData&, const BattlePokemon& p, Weather weather) {
    int v = StagedStat(p, StatSpe);
    const Weather effWeather = EffectiveWeatherFor(weather, p);
    int mod = 4096;
    if (p.itemId == "choicescarf") mod = ChainMod(mod, 6144);
    if (p.itemId == "machobrace" || p.itemId == "poweranklet" || p.itemId == "powerband" ||
        p.itemId == "powerbelt" || p.itemId == "powerbracer" || p.itemId == "powerlens" ||
        p.itemId == "powerweight" || p.itemId == "ironball") {
        mod = ChainMod(mod, 2048);
    }
    if (p.itemId == "quickpowder" && p.speciesId == "ditto") mod = ChainMod(mod, 8192);
    if ((p.abilityId == "swiftswim" && effWeather == Weather::Rain) ||
        (p.abilityId == "chlorophyll" && effWeather == Weather::Sun) ||
        (p.abilityId == "sandrush" && effWeather == Weather::Sand) ||
        (p.abilityId == "slushrush" && (effWeather == Weather::Snow || effWeather == Weather::Hail))) {
        mod = ChainMod(mod, 8192);
    }
    if (mod != 4096) v = ModifyDamage(v, mod);
    if (p.status == Status::Paralysis) v = (v * 50) / 100;
    return v;
}

namespace {

bool SpeciesHasType(const CcData& data, const BattlePokemon& p, const char* type) {
    const SpeciesData& sp = data.Species(p.speciesId);
    return std::find(sp.types.begin(), sp.types.end(), type) != sp.types.end();
}

// Regla de Showdown isGrounded: Iron Ball grounded; sin tipo Volador, Levitate ni Globo Helio.
bool IsGroundedMon(const CcData& data, const BattlePokemon& p) {
    if (p.itemId == "ironball") return true;
    const SpeciesData& sp = data.Species(p.speciesId);
    if (std::find(sp.types.begin(), sp.types.end(), "flying") != sp.types.end()) return false;
    if (p.abilityId == "levitate") return false;
    if (p.itemId == "airballoon") return false;
    return true;
}

// Prioridad efectiva del movimiento (Grassy Glide +1 en Grassy Terrain con usuario grounded).
int MovePriority(const CcData& data, const MoveData& mv, const BattlePokemon& user, Terrain terrain) {
    int p = mv.priority;
    if (mv.id == "grassyglide" && terrain == Terrain::Grassy && IsGroundedMon(data, user)) p += 1;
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
    if (itemId == "wellspringmask") return att.speciesId == "ogerponwellspring";
    if (itemId == "hearthflamemask") return att.speciesId == "ogerponhearthflame";
    if (itemId == "cornerstonemask") return att.speciesId == "ogerponcornerstone";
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

} // namespace

namespace {

// Nucleo de CalcDamage: defender mutable para consumir bayas de resistencia (solo en batalla real,
// consumeItems = true; la API publica CalcDamage usa una copia y no consume).
int CalcDamageImpl(const CcData& data, const BattlePokemon& attacker, BattlePokemon& defender,
                   const MoveData& move, bool crit, int roll, int basePower, Weather weather, FieldMods field,
                   bool consumeItems, CalcContext ctx = {}) {
    if (!move.IsDamaging()) return 0;
    const bool physical = (move.category == "Physical");
    const bool attGrounded = IsGroundedMon(data, attacker);
    const bool defGrounded = IsGroundedMon(data, defender);
    // Punching Glove borra flags.contact de los movimientos de puno (afecta a Tough Claws/Fluffy, no a Protective Pads).
    const bool effContact = move.contact && !(attacker.itemId == "punchingglove" && move.punch);
    const Weather attWeather = EffectiveWeatherFor(weather, attacker);
    const Weather defWeather = EffectiveWeatherFor(weather, defender);
    const int atkStatIdx = physical ? StatAtk : StatSpa;
    int A = BoostedStat(data, attacker, atkStatIdx);
    const int defStatIdx = physical ? StatDef : StatSpd;
    // Critico (Gen 6+): ignora etapas negativas del atacante y positivas del defensor.
    if (crit && attacker.boosts[atkStatIdx] < 0) A = attacker.stats[atkStatIdx];
    // ignoreDefensive (Sacred Sword, Chip Away, Darkest Lariat, NiHiLight): Def/SpD del defensor sin etapas.
    int D = move.ignoreDefensive ? defender.stats[defStatIdx] : BoostedStat(data, defender, defStatIdx);
    if (crit && !move.ignoreDefensive && defender.boosts[defStatIdx] > 0) D = defender.stats[defStatIdx];
    // ModifyAtk/ModifySpA (Showdown): Hustle hace modify directo (prioridad 5) antes de la cadena; el resto de
    // handlers (habilidad del atacante, onSourceModifyAtk/SpA del defensor, objeto Choice prioridad 1) se ordenan
    // por prioridad desc y velocidad desc, se encadenan con chainModify y se aplican una vez.
    if (physical && attacker.abilityId == "hustle") A = ModifyDamage(A, 6144);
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
    const std::string& abA = attacker.abilityId;
    const std::string& abD = defender.abilityId;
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
        if (!physical && abA == "solarpower" && weather == Weather::Sun) add(5, attSpeed, 6144);
        if (abA == "waterbubble" && move.type == "water") add(0, attSpeed, 8192);
        if (ctx.plusMinus && (abA == "plus" || abA == "minus")) add(5, attSpeed, 6144);
        // Habilidad del defensor (onSourceModifyAtk/onSourceModifySpA; prioridad 6 en fisico, 5 en especial).
        const int defPrio = physical ? 6 : 5;
        if (abD == "thickfat" && (move.type == "fire" || move.type == "ice")) add(defPrio, defSpeed, 2048);
        if (abD == "heatproof" && move.type == "fire") add(defPrio, defSpeed, 2048);
        if (abD == "purifyingsalt" && move.type == "ghost") add(defPrio, defSpeed, 2048);
        if (abD == "waterbubble" && move.type == "fire") add(5, defSpeed, 2048);
        // Objetos que modifican Atk/SpA (prioridad 1): Cinta Elegida / Gafas Elegidas.
        if (physical && attacker.itemId == "choiceband") add(1, attSpeed, 6144);
        if (!physical && attacker.itemId == "choicespecs") add(1, attSpeed, 6144);
        int atkMod = chainSorted(mods);
        // Objetos de especie (M1h5): Light Ball (Pikachu), Thick Club (Cubone/Marowak), Deep Sea Tooth (Clamperl).
        atkMod = ChainMod(atkMod, SpeciesStatItemMod(attacker, attacker.itemId, physical ? StatAtk : StatSpa));
        if (atkMod != 4096) A = ModifyDamage(A, atkMod);
    }
    // Clima: arena sube SpD x1.5 a Roca; nieve sube Def x1.5 a Hielo (onModifySpD/Def prioridad 10: modify
    // inmediato). Despues Def/SpD del defensor: Fur Coat / Marvel Scale (prioridad 6) -> Eviolite (2) ->
    // Chaleco Asalto (1), encadenados y aplicados una vez.
    if (!physical && weather == Weather::Sand && SpeciesHasType(data, defender, "rock")) D = ModifyDamage(D, 6144);
    if (physical && weather == Weather::Snow && SpeciesHasType(data, defender, "ice")) D = ModifyDamage(D, 6144);
    {
        std::vector<StatMod> mods;
        if (physical && abD == "furcoat") mods.push_back({6, defSpeed, 8192});
        if (physical && abD == "marvelscale" && defender.status != Status::None) mods.push_back({6, defSpeed, 6144});
        if (defender.itemId == "eviolite" && data.Species(defender.speciesId).nfe) mods.push_back({2, defSpeed, 6144});
        if (!physical && defender.itemId == "assaultvest") mods.push_back({1, defSpeed, 6144});
        // Objetos de especie (M1h5): Deep Sea Scale (SpD de Clamperl) y Metal Powder (Def de Ditto).
        const int spDefMod = SpeciesStatItemMod(defender, defender.itemId, !physical ? StatSpd : StatDef);
        if (spDefMod != 4096) mods.push_back({0, defSpeed, spDefMod});
        const int defMod = chainSorted(mods);
        if (defMod != 4096) D = ModifyDamage(D, defMod);
    }
    if (A < 1) A = 1;
    if (D < 1) D = 1;

    const long long level = attacker.level;
    int bp = basePower >= 0 ? basePower : move.basePower;
    // Potencia en orden de Showdown (BasePower: prioridad desc, velocidad desc; todos chainModify):
    // Technician 30 -> Iron Fist / Punching Glove 23 -> Steely Spirit 22 -> Tough Claws (contacto efectivo)/Sand Force 21 ->
    // Sharpness/Strong Jaw/Mega Launcher/Flare Boost/Toxic Boost 19 -> Dry Skin 17 -> Muscle Band/Wise Glasses 16 ->
    // cintas/placas/inciensos/orbes/mascaras 15 -> gema 14 -> terreno 6 -> onBasePower del movimiento 0.
    int bpMod = 4096;
    if (attacker.abilityId == "technician" && bp <= 60) bpMod = ChainMod(bpMod, 6144);
    if (attacker.abilityId == "ironfist" && move.punch) bpMod = ChainMod(bpMod, 4915);
    if (attacker.itemId == "punchingglove" && move.punch) bpMod = ChainMod(bpMod, 4506);
    // M1m: Battery/Power Spot/Steely Spirit de aliados (onAllyBasePower prioridad 22) y Helping Hand (prioridad 10).
    for (int i = 0; i < ctx.allyBattery && move.category == "Special"; ++i) bpMod = ChainMod(bpMod, 5325);
    for (int i = 0; i < ctx.allyPowerSpot; ++i) bpMod = ChainMod(bpMod, 5325);
    if (move.type == "steel") {
        for (int i = 0; i < ctx.allySteelSpirit; ++i) bpMod = ChainMod(bpMod, 6144);
    }
    // Steely Spirit del propio atacante (Showdown onAllyBasePower se dispara tambien con el propio usuario).
    if (attacker.abilityId == "steelyspirit" && move.type == "steel") bpMod = ChainMod(bpMod, 6144);
    if (attacker.abilityId == "toughclaws" && effContact) bpMod = ChainMod(bpMod, 5325);
    if (attacker.abilityId == "sandforce" && weather == Weather::Sand &&
        (move.type == "rock" || move.type == "ground" || move.type == "steel")) bpMod = ChainMod(bpMod, 5325);
    if (attacker.abilityId == "sharpness" && move.slicing) bpMod = ChainMod(bpMod, 6144);
    if (attacker.abilityId == "strongjaw" && move.bite) bpMod = ChainMod(bpMod, 6144);
    if (attacker.abilityId == "megalauncher" && move.pulse) bpMod = ChainMod(bpMod, 6144);
    if (attacker.abilityId == "flareboost" && attacker.status == Status::Burn && !physical) bpMod = ChainMod(bpMod, 6144);
    if (attacker.abilityId == "toxicboost" && (attacker.status == Status::Poison || attacker.status == Status::BadlyPoisoned) &&
        physical) bpMod = ChainMod(bpMod, 6144);
    if (defender.abilityId == "dryskin" && move.type == "fire") bpMod = ChainMod(bpMod, 5120);
    if (attacker.itemId == "muscleband" && physical) bpMod = ChainMod(bpMod, 4505);
    if (attacker.itemId == "wiseglasses" && !physical) bpMod = ChainMod(bpMod, 4505);
    if (const char* t = TypeBoostItemType(attacker.itemId); t != nullptr && move.type == t) bpMod = ChainMod(bpMod, 4915);
    if (SpeciesOrbBoosts(data, attacker, attacker.itemId, move.type)) bpMod = ChainMod(bpMod, 4915);
    if (ctx.helpingHandStacks > 0) {
        for (int i = 0; i < ctx.helpingHandStacks; ++i) bpMod = ChainMod(bpMod, 6144);
    }
    if (attacker.gemActive) bpMod = ChainMod(bpMod, 5325);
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
    if (bpMod != 4096) bp = ModifyDamage(bp, bpMod);
    long long base = ((2 * level / 5 + 2) * bp * A) / D;
    base = base / 50 + 2;
    int dmg = static_cast<int>(base);
    // M1m spread: modify(baseDamage, 0.75) tras el +2 y ANTES de clima/critico/tirada/STAB/tipos.
    if (ctx.spreadHit) dmg = ModifyDamage(dmg, 3072);

    // Clima (WeatherModifyDamage de Showdown): se aplica al dano base (+2) antes de critico, tirada, STAB y tipos.
    // Sol: Fuego x1.5, Agua x0.5; Hydro Steam x1.5 si el ATACANTE tiene sol efectivo; lluvia: Agua x1.5, Fuego x0.5.
    // El modificador de Fuego/Agua usa el clima efectivo del DEFENSOR (Utility Umbrella).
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
    }

    if (crit) dmg = ModifyDamage(dmg, 6144); // Gen 9: critico x1.5
    dmg = dmg * (100 - roll) / 100;          // randomizer 85..100 %

    const SpeciesData& attSp = data.Species(attacker.speciesId);
    const bool stab = std::find(attSp.types.begin(), attSp.types.end(), move.type) != attSp.types.end();
    if (stab) dmg = ModifyDamage(dmg, attacker.abilityId == "adaptability" ? 8192 : 6144);

    const SpeciesData& defSp = data.Species(defender.speciesId);
    // Si el movimiento ignora la inmunidad de su tipo (Thousand Arrows), el 0 de tipo cuenta como neutro.
    const bool ignoresImmunity = move.ignoreImmunity ||
        std::find(move.ignoreImmunityTypes.begin(), move.ignoreImmunityTypes.end(), move.type) != move.ignoreImmunityTypes.end();
    // Eficacia de tipos como Showdown: se SUMA el exponente de todos los tipos del defensor (debil x2 = +1,
    // resiste x0.5 = -1, limite -6..6) y despues se aplica x2 ese numero de veces o /2 truncando ese numero de
    // veces. Un dual debil+resiste (p. ej. Hielo contra Fuego/Volador) es neutro exacto, sin /2 intermedio.
    // typeEff es el multiplicador agregado efectivo (sin las inmunidades ignoradas) para Filter/Tinted/Neuroforce.
    int typeMod = 0;
    double typeEff = 1.0;
    for (const std::string& dt : defSp.types) {
        const TypeData& td = data.Type(dt);
        auto it = td.damageTaken.find(move.type);
        const double m = (it != td.damageTaken.end()) ? it->second : 1.0;
        if (m <= 0.0) {
            const bool neutralized = defender.itemId == "ringtarget" ||
                (defender.itemId == "ironball" && move.type == "ground") || ignoresImmunity;
            if (!neutralized) return 0;
            continue; // inmunidad ignorada: cuenta como neutro
        }
        typeEff *= m;
        if (m >= 1.5) typeMod += 1;
        else if (m < 1.0) typeMod -= 1;
    }
    if (typeMod > 6) typeMod = 6;
    if (typeMod < -6) typeMod = -6;
    if (typeMod > 0) {
        for (int i = 0; i < typeMod; ++i) dmg *= 2;
    } else if (typeMod < 0) {
        for (int i = 0; i > typeMod; --i) dmg /= 2;
    }

    // Quemadura (Facade y Guts la ignoran).
    if (physical && attacker.status == Status::Burn && move.id != "facade" && attacker.abilityId != "guts") {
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
    // Defensor: habilidad (subOrden Ability 7).
    int defAbilityMod = 4096;
    if (defender.abilityId == "multiscale" || defender.abilityId == "shadowshield") {
        if (defender.hp >= defender.stats[StatHp]) defAbilityMod = 2048;
    } else if (defender.abilityId == "filter" || defender.abilityId == "solidrock" || defender.abilityId == "prismarmor") {
        if (typeEff > 1.0) defAbilityMod = 3072;
    } else if (defender.abilityId == "icescales" && !physical) {
        defAbilityMod = 2048;
    } else if (defender.abilityId == "fluffy") {
        const bool fire = (move.type == "fire");
        const bool contact = effContact;
        if (fire && contact) defAbilityMod = 4096;
        else if (fire) defAbilityMod = 8192;
        else if (contact) defAbilityMod = 2048;
    }
    if (defAbilityMod != 4096) mods.push_back({defSpeed, 7, seq++, defAbilityMod});
    // M1m: Friend Guard de aliados vivos del defensor (onAnyModifyDamage, subOrden Ability 7, velocidad del poseedor).
    for (int fgSpeed : ctx.friendGuardSpeeds) mods.push_back({fgSpeed, 7, seq++, 3072});
    // Atacante: habilidades (subOrden Ability 7): Tinted Lens, Neuroforce, Sniper.
    int attAbilityMod = 4096;
    if (attacker.abilityId == "tintedlens" && typeEff < 1.0) attAbilityMod = 8192;
    if (attacker.abilityId == "neuroforce" && typeEff > 1.0) attAbilityMod = 5120;
    if (attacker.abilityId == "sniper" && crit) attAbilityMod = 6144;
    if (attAbilityMod != 4096) mods.push_back({attSpeed, 7, seq++, attAbilityMod});
    // Defensor: baya de resistencia (subOrden Item 8). Se consume dentro del calculo de dano (solo con dano real).
    if (const ResistBerryInfo* rb = ResistBerryItem(defender.itemId)) {
        if (move.type == rb->type && (!rb->needsSE || typeEff > 1.0)) {
            if (consumeItems) defender.itemId.clear();
            mods.push_back({defSpeed, 8, seq++, 2048});
        }
    }
    // Atacante: objeto (subOrden Item 8) y Metronome (volatil condicion, subOrden Condition 2).
    int itemMod = 4096;
    if (attacker.itemId == "lifeorb") itemMod = 5324;
    else if (attacker.itemId == "expertbelt" && typeEff > 1.0) itemMod = 4915;
    if (itemMod != 4096) mods.push_back({attSpeed, 8, seq++, itemMod});
    if (attacker.itemId == "metronome") {
        static const int metronomeTable[6] = {4096, 4915, 5734, 6553, 7372, 8192};
        int idx = attacker.metronomeCount;
        if (idx < 0) idx = 0;
        if (idx > 5) idx = 5;
        if (metronomeTable[idx] != 4096) mods.push_back({attSpeed, 2, seq++, metronomeTable[idx]});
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
    return dmg < 1 ? 1 : dmg;
}

} // namespace

int CalcDamage(const CcData& data, const BattlePokemon& attacker, const BattlePokemon& defender,
               const MoveData& move, bool crit, int roll, int basePower, Weather weather, FieldMods field) {
    BattlePokemon defCopy = defender;
    return CalcDamageImpl(data, attacker, defCopy, move, crit, roll, basePower, weather, field, false);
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

// Peso en hectogramos (weighthg de la especie; Float Stone lo divide a la mitad truncando; minimo 1).
int SpeciesWeightHg(const CcData& data, const BattlePokemon& p) {
    int w = data.Species(p.speciesId).weighthg;
    if (p.itemId == "floatstone") w = w / 2;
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

// ModifyAccuracy de Showdown: en un solo evento se encadenan las habilidades (prioridad -1: Sand Veil/Snow Cloak
// del defensor; Hustle fisico/Compound Eyes/Victory Star del atacante) y los objetos (prioridad -2: Bright
// Powder/Lax Incense del defensor; Wide Lens/Zoom Lens del atacante), por velocidad desc dentro de cada prioridad.
int ModifyAccuracyChain(const CcData& data, const BattlePokemon& att, const BattlePokemon& def, bool physical, int accuracy,
                        Weather weather, bool targetWillMove) {
    int mod = 4096;
    if ((def.abilityId == "sandveil" && weather == Weather::Sand) ||
        (def.abilityId == "snowcloak" && (weather == Weather::Snow || weather == Weather::Hail))) {
        mod = ChainMod(mod, 3277);
    }
    if (att.abilityId == "hustle" && physical) mod = ChainMod(mod, 3277);
    else if (att.abilityId == "compoundeyes") mod = ChainMod(mod, 5325);
    else if (att.abilityId == "victorystar") mod = ChainMod(mod, 4506);
    struct AccMod {
        int speed;
        int seq;
        int mod;
    };
    std::vector<AccMod> ams;
    if (def.itemId == "brightpowder" || def.itemId == "laxincense") {
        ams.push_back({EffectiveSpeed(data, def, weather), 0, 3686});
    }
    if (att.itemId == "widelens") {
        ams.push_back({EffectiveSpeed(data, att, weather), 1, 4505});
    } else if (att.itemId == "zoomlens" && !targetWillMove) {
        ams.push_back({EffectiveSpeed(data, att, weather), 1, 4915});
    }
    std::stable_sort(ams.begin(), ams.end(), [](const AccMod& a, const AccMod& b) {
        if (a.speed != b.speed) return a.speed > b.speed;
        return a.seq < b.seq;
    });
    for (const AccMod& am : ams) mod = ChainMod(mod, am.mod);
    if (mod == 4096) return accuracy;
    return ModifyDamage(accuracy, mod);
}

bool IsOhkoMove(const std::string& id) {
    return id == "guillotine" || id == "horndrill" || id == "fissure" || id == "sheercold";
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
        return p ? EffectiveSpeed(data, *p, weather) : -1;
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
            if (ValidTargetGeom(user, s, mv.target)) cands.push_back({s, 1, EffectiveSpeed(data, p, weather), p.followMeOrder, 0});
        } else if (p.ragePowder) {
            if (!PowderImmune(MonAt(user)) && ValidTargetGeom(user, s, mv.target)) {
                cands.push_back({s, 1, EffectiveSpeed(data, p, weather), p.ragePowderOrder, 1});
            }
        }
        if (p.abilityId == "stormdrain" && mv.type == "water") {
            std::string rt = mv.target;
            if (rt == "randomNormal" || rt == "adjacentFoe") rt = "normal";
            if (ValidTargetGeom(user, s, rt)) cands.push_back({s, 0, EffectiveSpeed(data, p, weather), 0, 2});
        }
        if (p.abilityId == "lightningrod" && mv.type == "electric") {
            std::string rt = mv.target;
            if (rt == "randomNormal" || rt == "adjacentFoe") rt = "normal";
            if (ValidTargetGeom(user, s, rt)) cands.push_back({s, 0, EffectiveSpeed(data, p, weather), 0, 2});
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
    if (p.itemId == "assaultvest" && mv.category == "Status" && mv.id != "mefirst") return false;
    const bool choice = (p.itemId == "choiceband" || p.itemId == "choicespecs" || p.itemId == "choicescarf");
    if (choice && p.choiceLockSlot >= 0 && moveIndex != p.choiceLockSlot) return false;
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
    if (side < 0 || side > 1 || slot < 0 || slot >= activePerHalf) return false;
    const int idx = active[side][slot];
    if (idx < 0 || idx >= static_cast<int>(team[side].size())) return false;
    if (teamIndex < 0 || teamIndex >= static_cast<int>(team[side].size())) return false;
    if (team[side][teamIndex].fainted) return false;
    if (SlotOfTeamIndex(side, teamIndex) >= 0) return false;
    const bool replPhase = NeedsReplacement(0) || NeedsReplacement(1);
    if (replPhase) {
        if (!team[side][idx].fainted) return false;
        // No se puede elegir dos veces el mismo Pokemon de banca en el paso de reemplazo.
        for (int sl = 0; sl < activePerHalf; ++sl) {
            if (sl == slot) continue;
            const int aidx = active[side][sl];
            if (aidx < 0 || !team[side][aidx].fainted) continue;
            if (chosen[side][sl].kind == ChoiceKind::Switch && chosen[side][sl].index == teamIndex) return false;
        }
        return true;
    }
    if (team[side][idx].fainted) return false;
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

bool Battle::IsValidChoice(int side, const Choice& c) const {
    if (side < 0 || side > 1) return false;
    if (c.kind == ChoiceKind::Move) return IsValidMoveChoice(side, 0, c.index, c.targetSide, c.targetSlot);
    if (c.kind == ChoiceKind::Switch) return IsValidSwitchChoice(side, 0, c.index);
    if (c.kind == ChoiceKind::Shift) return IsValidShift(side, 0);
    return false;
}

void Battle::ChooseMove(int side, int moveIndex) {
    if (side < 0 || side > 1) return;
    chosen[side][0] = Choice{};
    chosen[side][0].kind = ChoiceKind::Move;
    chosen[side][0].index = moveIndex;
}

void Battle::ChooseSwitch(int side, int teamIndex) {
    if (side < 0 || side > 1) return;
    chosen[side][0] = Choice{};
    chosen[side][0].kind = ChoiceKind::Switch;
    chosen[side][0].index = teamIndex;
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
    chosen[side][slot] = c;
    return true;
}

bool Battle::ChooseSwitch(int side, int slot, int teamIndex) {
    if (pivotPending) {
        if (side != pivotSide || slot != pivotSlot) return false;
        const int pidx = active[side][slot];
        if (pidx < 0) return false;
        if (teamIndex < 0 || teamIndex >= static_cast<int>(team[side].size())) return false;
        if (team[side][teamIndex].fainted || SlotOfTeamIndex(side, teamIndex) >= 0) return false;
        Choice c;
        c.kind = ChoiceKind::Switch;
        c.index = teamIndex;
        chosen[side][slot] = c;
        return true;
    }
    if (side < 0 || side > 1 || slot < 0 || slot >= activePerHalf) return false;
    if (!IsValidSwitchChoice(side, slot, teamIndex)) return false;
    Choice c;
    c.kind = ChoiceKind::Switch;
    c.index = teamIndex;
    const bool replPhase = NeedsReplacement(0) || NeedsReplacement(1);
    chosen[side][slot] = c;
    if (replPhase) replacementDone[side][slot] = true;
    return true;
}

bool Battle::ChooseReplacement(int side, int slot, int teamIndex) {
    if (side < 0 || side > 1 || slot < 0 || slot >= activePerHalf) return false;
    const int idx = active[side][slot];
    if (idx < 0 || idx >= static_cast<int>(team[side].size())) return false;
    if (!team[side][idx].fainted) return false;
    if (!IsValidSwitchChoice(side, slot, teamIndex)) return false;
    Choice c;
    c.kind = ChoiceKind::Switch;
    c.index = teamIndex;
    chosen[side][slot] = c;
    replacementDone[side][slot] = true;
    return true;
}

bool Battle::ChooseShift(int side, int slot) {
    if (pivotPending || NeedsReplacement(0) || NeedsReplacement(1)) return false;
    if (!IsValidShift(side, slot)) return false;
    Choice c;
    c.kind = ChoiceKind::Shift;
    chosen[side][slot] = c;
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
        return c.kind == ChoiceKind::Switch && IsValidSwitchChoice(side, pivotSlot, c.index);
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
        if (c.kind == ChoiceKind::Move) {
            if (!IsValidMoveChoice(side, sl, c.index, c.targetSide, c.targetSlot)) return false;
        } else if (c.kind == ChoiceKind::Switch) {
            if (!IsValidSwitchChoice(side, sl, c.index)) return false;
        } else if (c.kind == ChoiceKind::Shift) {
            if (!IsValidShift(side, sl)) return false;
        } else {
            return false;
        }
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
        for (int sl = 0; sl < kMaxActive; ++sl) {
            chosen[s][sl] = Choice{};
            replacementDone[s][sl] = false;
        }
    }
    turnCount = 0;
    winner = -1;
    events.clear();
    weather = Weather::None;
    weatherTurns = 0;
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
        if (p0 && p1 && EffectiveSpeed(data, *p1, weather) > EffectiveSpeed(data, *p0, weather)) {
            std::swap(sidesOrd[0], sidesOrd[1]);
        }
        order.push_back(SlotRef{sidesOrd[0], 0});
        order.push_back(SlotRef{sidesOrd[1], 0});
    } else {
        order = ActiveSlots(false);
        order = SpeedOrder(order, true);
    }
    for (const SlotRef& s : order) ApplyEntryAbility(s);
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

void Battle::SwitchIn(int side, int teamIndex, bool runEntryAbility, bool runHazards, bool runUpdate) {
    SwitchInSlot(side, 0, teamIndex, runEntryAbility, runHazards, runUpdate);
}

void Battle::SwitchInSlot(int side, int slot, int teamIndex, bool runEntryAbility, bool runHazards, bool runUpdate) {
    if (side < 0 || side > 1 || slot < 0 || slot >= activePerHalf) return;
    const int prev = active[side][slot];
    if (prev >= 0 && prev < static_cast<int>(team[side].size())) {
        BattlePokemon& out = team[side][prev];
        if (!out.fainted) {
            // Regenerator: cura floor(maxPS/3) al salir (antes de limpiar estado/volatiles; si esta a PS lleno no cura).
            if (out.abilityId == "regenerator" && out.hp > 0 && out.hp < out.stats[StatHp]) {
                const int amount = out.stats[StatHp] / 3;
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
            if (out.abilityId == "naturalcure" && out.status != Status::None) {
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
        }
        BattlePokemon& outRef = team[side][prev];
        outRef.newlySwitched = false;
        outRef.hurtThisTurn = false;
        outRef.hitByFoeThisTurn = false;
        outRef.attackedByMask[0] = 0;
        outRef.attackedByMask[1] = 0;
        outRef.lastTurnMoveFailed = false;
        outRef.choiceLockSlot = -1;
        outRef.helpingHandStacks = 0;
        outRef.followMe = false;
        outRef.ragePowder = false;
        outRef.allySwitchCounter = 0;
        outRef.allySwitchTurns = 0;
        outRef.lastMoveId.clear();
        outRef.lastMoveTargetSide = -1;
        outRef.lastMoveTargetSlot = -1;
        outRef.lastMoveTargetLoc = 0;
        outRef.pendingMoveThisTurn = 0;
        outRef.moveThisTurnResult = 0;
    }
    active[side][slot] = teamIndex;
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
    in.helpingHandStacks = 0;
    in.followMe = false;
    in.ragePowder = false;
    in.allySwitchCounter = 0;
    in.allySwitchTurns = 0;
    in.lastMoveId.clear();
    in.lastMoveTargetSide = -1;
    in.lastMoveTargetSlot = -1;
    in.lastMoveTargetLoc = 0;
    in.pendingMoveThisTurn = 0;
    in.moveThisTurnResult = 0;
    in.attackedByMask[0] = 0;
    in.attackedByMask[1] = 0;
    // clearVolatile de Showdown: el que entra cuenta como recien cambiado y limpia el estado de turno.
    // timesAttacked NO se reinicia al cambiar (Showdown 0.11.11 no lo hace).
    in.newlySwitched = true;
    in.hurtThisTurn = false;
    in.hitByFoeThisTurn = false;
    in.lastTurnMoveFailed = false;
    Event e;
    e.type = EventType::Switched;
    e.side = side;
    e.slot = slot;
    e.value = teamIndex;
    e.text = in.speciesId;
    Emit(e);
    // Trampas de entrada del lado (antes que la habilidad de entrada; si debilitan no hay habilidad).
    if (runHazards) ApplyEntryHazards(SlotRef{side, slot});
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

// Habilidad de entrada al activo de la ranura: clima (Drizzle/Drought/Sand Stream/Snow Warning), terreno (Surge),
// habilidades L1 de entrada (Intrepid Sword, Dauntless Shield, Supersweet Syrup), Hospitality e Intimidate.
void Battle::ApplyEntryAbility(SlotRef s) {
    if (winner >= 0) return;
    BattlePokemon* pp = MutableMonPtr(s);
    if (!pp) return;
    BattlePokemon& p = *pp;
    if (p.fainted) return;
    const int side = s.side;
    Weather w = Weather::None;
    if (p.abilityId == "drizzle") w = Weather::Rain;
    else if (p.abilityId == "drought") w = Weather::Sun;
    else if (p.abilityId == "sandstream") w = Weather::Sand;
    else if (p.abilityId == "snowwarning") w = Weather::Snow;
    if (w != Weather::None) {
        // Duracion 5; la roca del setter la alarga a 8 aunque el clima lo ponga la habilidad (durationCallback de Showdown).
        int turns = 5;
        if ((w == Weather::Sun && p.itemId == "heatrock") || (w == Weather::Rain && p.itemId == "damprock") ||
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
    // Habilidades de entrada L1: una vez por batalla por Pokemon (flags persistentes entre cambios).
    if (p.abilityId == "intrepidsword" && !p.swordBoostUsed) {
        p.swordBoostUsed = true;
        std::map<std::string, int> b;
        b["atk"] = 1;
        ApplyBoosts(s, b, "", s);
    }
    if (p.abilityId == "dauntlessshield" && !p.shieldBoostUsed) {
        p.shieldBoostUsed = true;
        std::map<std::string, int> b;
        b["def"] = 1;
        ApplyBoosts(s, b, "", s);
    }
    if (p.abilityId == "supersweetsyrup" && !p.syrupUsed) {
        p.syrupUsed = true;
        for (const SlotRef& f : AdjacentFoes(s.side, s.slot)) {
            if (!MonPtr(f) || MonAt(f).fainted) continue;
            std::map<std::string, int> b;
            b["evasion"] = -1;
            ApplyBoosts(f, b, "", s);
        }
    }
    if (p.abilityId == "hospitality") {
        for (const SlotRef& ally : AdjacentAllies(s.side, s.slot)) {
            if (!MonPtr(ally) || MonAt(ally).fainted) continue;
            const int amount = MonAt(ally).stats[StatHp] / 4;
            if (amount > 0) HealMon(ally, amount, "hospitality");
        }
    }
    if (p.abilityId == "costar") {
        // Lote B: copia boosts del primer aliado activo (allies()[0]).
        const std::vector<SlotRef> allies = Allies(s.side, s.slot);
        if (!allies.empty() && MonPtr(allies[0]) && !MonAt(allies[0]).fainted) {
            const BattlePokemon& src = MonAt(allies[0]);
            std::map<std::string, int> b;
            for (int i = StatAtk; i < BoostCount; ++i) {
                if (src.boosts[i] != 0) b[StatName(i)] = src.boosts[i];
            }
            if (!b.empty()) {
                // Costar copia exactamente: fijar via ApplyBoosts de deltas (cap +-6).
                BattlePokemon& dst = MonAt(s);
                for (int i = StatAtk; i < BoostCount; ++i) dst.boosts[i] = src.boosts[i];
            }
        }
    }
    ApplyIntimidate(s);
}

void Battle::ApplyIntimidate(SlotRef userRef) {
    BattlePokemon* up = MutableMonPtr(userRef);
    if (!up) return;
    BattlePokemon& user = *up;
    if (user.fainted || user.abilityId != "intimidate") return;
    for (const SlotRef& t : AdjacentFoes(userRef.side, userRef.slot)) {
        BattlePokemon* tp = MutableMonPtr(t);
        if (!tp) continue;
        BattlePokemon& target = *tp;
        if (target.fainted) continue;
        const std::string& ab = target.abilityId;
        if (ab == "owntempo" || ab == "innerfocus" || ab == "oblivious" || ab == "scrappy") continue;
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
    return 0;
}

int Battle::SideConditionTurnsLeft(int side, const std::string& id) const {
    if (side < 0 || side > 1) return 0;
    const SideConds& sc = sides[side];
    if (id == "reflect") return sc.reflectTurns;
    if (id == "lightscreen") return sc.lightScreenTurns;
    if (id == "auroraveil") return sc.auroraVeilTurns;
    return 0;
}

bool Battle::IsGrounded(const BattlePokemon& p) const {
    return IsGroundedMon(data, p);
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

void Battle::TryUseSeed(SlotRef s) {
    BattlePokemon* pp = MutableMonPtr(s);
    if (!pp) return;
    BattlePokemon& p = *pp;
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

void Battle::ApplyEntrySeed(SlotRef s) {
    if (winner >= 0) return;
    TryUseSeed(s);
}

bool Battle::SetWeather(Weather w, int duration, int sourceSide, const std::string& moveId) {
    if (w == Weather::None || w == weather) return false; // mismo clima: falla y no reinicia la duracion
    weather = w;
    weatherTurns = duration;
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
int Battle::IndirectDamage(SlotRef target, int amount, const std::string& source) {
    BattlePokemon* pp = MutableMonPtr(target);
    if (!pp) return 0;
    BattlePokemon& p = *pp;
    if (p.fainted || amount <= 0 || p.abilityId == "magicguard") return 0;
    // Banda Focus (onDamage): tira Random(10) siempre que reciba un paquete de dano; el efecto no es un movimiento
    // (clima, trampas, objeto, habilidad...) asi que no puede salvar.
    if (p.itemId == "focusband") rng.Random(10);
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
        p.fainted = true;
        Event f;
        f.type = EventType::Faint;
        f.side = target.side;
        f.slot = target.slot;
        Emit(f);
        CheckWinner();
    }
    return dealt;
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

// onWeather de habilidades (en Showdown eachEvent("Weather") recorre activos por velocidad).
// Dano y curacion usan minimo 1 cuando el cociente es positivo < 1 (spreadDamage y heal de Showdown).
void Battle::WeatherAbilityTick(SlotRef s) {
    BattlePokemon* pp = MutableMonPtr(s);
    if (!pp) return;
    BattlePokemon& p = *pp;
    if (p.fainted || p.abilityId.empty()) return;
    const int maxHp = p.stats[StatHp];
    const std::string& ab = p.abilityId;
    // Utility Umbrella: el clima efectivo del portador ignora sol y lluvia (Dry Skin, Rain Dish, Solar Power).
    const Weather effWeather = EffectiveWeatherFor(weather, p);
    if (ab == "dryskin") {
        if (effWeather == Weather::Rain) {
            int amt = maxHp / 8;
            if (amt < 1) amt = 1;
            HealMon(s, amt, "dryskin");
        } else if (effWeather == Weather::Sun) {
            int dmg = maxHp / 8;
            if (dmg < 1) dmg = 1;
            IndirectDamage(s, dmg, "dryskin");
        }
    } else if (ab == "raindish") {
        if (effWeather == Weather::Rain) {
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
        if (effWeather == Weather::Sun) {
            int dmg = maxHp / 8;
            if (dmg < 1) dmg = 1;
            IndirectDamage(s, dmg, "solarpower");
        }
    }
}

bool Battle::ApplySideCondition(int targetSide, const std::string& cond, SlotRef user, const std::string& moveId) {
    const int userSide = user.Valid() ? user.side : -1;
    if (targetSide < 0 || targetSide > 1) return false;
    SideConds& sc = sides[targetSide];
    // Pantallas: duracion 5 (8 con Light Clay del usuario); repetir la misma falla (no hay onSideRestart).
    if (cond == "reflect" || cond == "lightscreen" || cond == "auroraveil") {
        int* turns = cond == "reflect" ? &sc.reflectTurns : (cond == "lightscreen" ? &sc.lightScreenTurns : &sc.auroraVeilTurns);
        if (*turns > 0) return false;
        const BattlePokemon* up = MonPtr(user);
        const bool lightClay = up && up->itemId == "lightclay";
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
    int* slot = nullptr;
    int maxLayers = 1;
    if (cond == "stealthrock") { slot = &sc.stealthrock; maxLayers = 1; }
    else if (cond == "spikes") { slot = &sc.spikes; maxLayers = 3; }
    else if (cond == "toxicspikes") { slot = &sc.toxicspikes; maxLayers = 2; }
    else if (cond == "stickyweb") { slot = &sc.stickyweb; maxLayers = 1; }
    else return false; // Tailwind, Safeguard, etc. no modeladas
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
    int* slot = nullptr;
    if (cond == "stealthrock") slot = &sc.stealthrock;
    else if (cond == "spikes") slot = &sc.spikes;
    else if (cond == "toxicspikes") slot = &sc.toxicspikes;
    else if (cond == "stickyweb") slot = &sc.stickyweb;
    else if (cond == "reflect") slot = &sc.reflectTurns;
    else if (cond == "lightscreen") slot = &sc.lightScreenTurns;
    else if (cond == "auroraveil") slot = &sc.auroraVeilTurns;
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
    // Orden de removeAll de Showdown (Defog y Rapid Spin).
    static const char* order[4] = {"spikes", "toxicspikes", "stealthrock", "stickyweb"};
    bool removed = false;
    for (const char* c : order) {
        if (RemoveSideCondition(side, c, moveId)) removed = true;
    }
    return removed;
}

bool Battle::RemoveScreens(int side, const std::string& moveId) {
    // Orden de removeTarget de Defog / onTryHit de Brick Break y compañía: Reflect, Light Screen, Aurora Veil.
    bool removed = false;
    if (RemoveSideCondition(side, "reflect", moveId)) removed = true;
    if (RemoveSideCondition(side, "lightscreen", moveId)) removed = true;
    if (RemoveSideCondition(side, "auroraveil", moveId)) removed = true;
    return removed;
}

void Battle::ApplyEntryHazards(SlotRef s) {
    BattlePokemon* pp = MutableMonPtr(s);
    if (!pp) return;
    BattlePokemon& p = *pp;
    if (p.fainted) return;
    const int side = s.side;
    const bool boots = (p.itemId == "heavydutyboots");
    const bool grounded = IsGrounded(p);
    const std::vector<std::string> order = sides[side].order; // copia: Toxic Spikes puede absorberse
    for (const std::string& cond : order) {
        if (p.fainted) break;
        if (cond == "stealthrock") {
            if (boots) continue;
            int typeMod = 0;
            const SpeciesData& sp = data.Species(p.speciesId);
            for (const std::string& dt : sp.types) {
                const TypeData& td = data.Type(dt);
                auto it = td.damageTaken.find("rock");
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
            IndirectDamage(s, dmg, "stealthrock");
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
            if (SpeciesHasType(data, p, "poison")) {
                RemoveSideCondition(side, "toxicspikes", "");
            } else if (SpeciesHasType(data, p, "steel") || boots) {
                // Acero y Botas Ligeras las ignoran.
            } else {
                ApplyStatus(s, layers >= 2 ? Status::BadlyPoisoned : Status::Poison);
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

bool Battle::ApplyStatus(SlotRef target, Status st, bool quiet, SlotRef source, bool secondary) {
    BattlePokemon* pp = MutableMonPtr(target);
    if (!pp) return false;
    BattlePokemon& p = *pp;
    const int targetSide = target.side;
    if (p.fainted || st == Status::None) return false;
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
    // Habilidades que inmunizan contra estados (Showdown onSetStatus), M1g + M1g2.
    const std::string& ab = p.abilityId;
    if (((st == Status::Poison || st == Status::BadlyPoisoned) && (ab == "immunity" || ab == "pastelveil")) ||
        (st == Status::Paralysis && ab == "limber") ||
        (st == Status::Burn && (ab == "waterveil" || ab == "thermalexchange" || ab == "waterbubble")) ||
        (st == Status::Freeze && ab == "magmaarmor") ||
        (st == Status::Sleep && (ab == "insomnia" || ab == "vitalspirit" || ab == "sweetveil")) ||
        ab == "purifyingsalt") {
        immune = true;
    }
    // M1m Sweet Veil aliado: bloquea sueno a todos los aliados vivos (el propio portador ya lo bloquea via ab).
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
    // M1m Flower Veil aliado (o propio): bloquea estados a aliados de tipo Planta causados por movimientos
    // no secundarios (o Synchronize). No bloquea secundarios.
    if (!secondary && source.Valid() && (source != target) && SpeciesHasType(data, p, "grass")) {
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
    // El sol impide congelar (SunnyDay.onImmunity de Showdown; clima efectivo del objetivo por Utility Umbrella).
    if (st == Status::Freeze && EffectiveWeatherFor(weather, p) == Weather::Sun) immune = true;
    // Terreno: Electric Terrain impide dormir a grounded; Misty Terrain impide cualquier estado primario a grounded.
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
    else if (st == Status::Sleep) p.statusCounter = rng.Random(2, 5); // 2..4 turnos (Showdown random(2,5))
    Event e;
    e.type = EventType::StatusApplied;
    e.side = targetSide;
    e.slot = target.slot;
    e.status = st;
    Emit(e);
    // Baya Ziuela: cura el estado al instante y se consume.
    if (p.itemId == "lumberry") {
        Event sc;
        sc.type = EventType::StatusCured;
        sc.side = targetSide;
        sc.slot = target.slot;
        sc.status = p.status;
        sc.text = "lumberry";
        Emit(sc);
        p.itemId.clear();
        p.status = Status::None;
        p.statusCounter = 0;
    }
    return true;
}

bool Battle::ApplyBoosts(SlotRef target, const std::map<std::string, int>& boosts, const std::string& moveId, SlotRef source, bool secondary) {
    BattlePokemon* tp = MutableMonPtr(target);
    if (!tp) return false;
    BattlePokemon& t = *tp;
    if (t.fainted) return false;
    const int targetSide = target.side;
    const int sourceSide = source.Valid() ? source.side : -1;
    bool changed = false;
    std::map<int, int> cappedDelta; // delta efectivo tras tope +-6 y TryBoost
    const bool flowerVeilHolder = [&]() {
        if (SpeciesHasType(data, t, "grass")) return FindAllyAbilityHolder(target, "flowerveil", true).Valid();
        return false;
    }();
    for (const auto& kv : boosts) {
        const int si = StatIndexFromName(kv.first);
        if (si <= StatHp || si >= BoostCount) continue;
        int delta = kv.second;
        const bool negativeFromOther = delta < 0 && source.Valid() && !(source == target);
        // Clear Amulet: bloquea bajadas infligidas por otro (source != target, incluido Sticky Web/Intimidate).
        if (t.itemId == "clearamulet" && sourceSide != targetSide && delta < 0) {
            cappedDelta[si] = 0;
            continue;
        }
        if (negativeFromOther) {
            // Habilidades que bloquean bajadas de estadisticas (TryBoost): Clear Body/White Smoke/Full Metal Body,
            // Hyper Cutter (Atk), Big Pecks (Def), Keen Eye (precision).
            const std::string& ab = t.abilityId;
            bool blocked = false;
            if (ab == "clearbody" || ab == "whitesmoke" || ab == "fullmetalbody") blocked = true;
            else if (ab == "hypercutter" && si == StatAtk) blocked = true;
            else if (ab == "bigpecks" && si == StatDef) blocked = true;
            else if (ab == "keeneye" && si == StatAccuracy) blocked = true;
            if (blocked) {
                cappedDelta[si] = 0;
                Event e;
                e.type = EventType::BoostFailed;
                e.side = targetSide;
                e.slot = target.slot;
                e.otherSide = source.side;
                e.otherSlot = source.slot;
                e.moveId = moveId;
                e.stat = kv.first;
                e.value = delta;
                e.text = ab;
                Emit(e);
                continue;
            }
        }
        // Flower Veil: bloquea bajadas a aliados de tipo Planta (incluido el poseedor) salvo autoinfligidas.
        if (delta < 0 && !secondary && !(source.Valid() && source == target) && flowerVeilHolder) {
            cappedDelta[si] = 0;
            Event e;
            e.type = EventType::BoostFailed;
            e.side = targetSide;
            e.slot = target.slot;
            e.otherSide = source.Valid() ? source.side : -1;
            e.otherSlot = source.Valid() ? source.slot : -1;
            e.moveId = moveId;
            e.stat = kv.first;
            e.value = delta;
            e.text = "flowerveil";
            Emit(e);
            continue;
        }
        const int before = t.boosts[si];
        int after = before + delta;
        if (after > 6) after = 6;
        if (after < -6) after = -6;
        cappedDelta[si] = after - before;
        if (after == before) {
            Event e;
            e.type = EventType::BoostFailed;
            e.side = targetSide;
            e.slot = target.slot;
            e.otherSide = source.Valid() ? source.side : -1;
            e.otherSlot = source.Valid() ? source.slot : -1;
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
        e.slot = target.slot;
        e.otherSide = source.Valid() ? source.side : -1;
        e.otherSlot = source.Valid() ? source.slot : -1;
        e.moveId = moveId;
        e.stat = kv.first;
        e.value = delta;
        Emit(e);
        // AfterEachBoost (Defiant/Competitive): si una fuente rival baja una stat, +2 Atk / +2 SpA inmediatos.
        if (after - before < 0 && source.Valid() && source.side != targetSide) {
            const std::string& abT = t.abilityId;
            if (abT == "defiant" || abT == "competitive") {
                std::map<std::string, int> b;
                b[abT == "defiant" ? "atk" : "spa"] = 2;
                ApplyBoosts(target, b, moveId, target);
            }
        }
    }
    // AfterBoost (Showdown boost()): Adrenaline Orb del objetivo y Mirror Herb de los rivales.
    if (t.itemId == "adrenalineorb" && !t.fainted && t.hp > 0) {
        auto itAtk = cappedDelta.find(StatAtk);
        const int atkDelta = itAtk == cappedDelta.end() ? 0 : itAtk->second;
        const bool atkPresent = itAtk != cappedDelta.end();
        if (moveId == "intimidate" && (!atkPresent || atkDelta != 0) && t.boosts[StatSpe] != 6) {
            t.itemId.clear();
            std::map<std::string, int> b;
            b["spe"] = 1;
            ApplyBoosts(target, b, "adrenalineorb", target);
        }
    }
    if (moveId != "mirrorherb") {
        // Mirror Herb: rivales vivos con el objeto acumulan las subidas positivas efectivas del objetivo.
        for (const SlotRef& fs : ActiveSlots(false)) {
            if (fs.side == targetSide) continue;
            BattlePokemon& mir = MonAt(fs);
            if (mir.itemId == "mirrorherb" && !mir.fainted && mir.hp > 0) {
                for (int si = StatAtk; si < BoostCount; ++si) {
                    auto it = cappedDelta.find(si);
                    if (it != cappedDelta.end() && it->second > 0) {
                        mir.mirrorHerbBoosts[si] += it->second;
                        mir.mirrorHerbReady = true;
                    }
                }
            }
        }
    }
    return changed;
}

bool Battle::ApplyVolatileConfusion(SlotRef target) {
    BattlePokemon* pp = MutableMonPtr(target);
    if (!pp) return false;
    BattlePokemon& p = *pp;
    if (p.fainted || p.confused) return false;
    if (p.abilityId == "owntempo") return false; // Own Tempo: inmune a confusion (sin gastar Random(2,6))
    if (terrain == Terrain::Misty && IsGroundedMon(data, p)) return false; // Misty Terrain: sin confusion (sin RNG)
    p.confused = true;
    p.confusionTime = rng.Random(2, 6); // 2..5 turnos (Showdown random(2,6))
    Event e;
    e.type = EventType::StatusApplied;
    e.side = target.side;
    e.slot = target.slot;
    e.text = "confusion";
    Emit(e);
    // Baya Ziuela: quita tambien la confusion al instante y se consume.
    if (p.itemId == "lumberry") {
        Event sc;
        sc.type = EventType::StatusCured;
        sc.side = target.side;
        sc.slot = target.slot;
        sc.status = Status::None;
        sc.text = "lumberry";
        Emit(sc);
        p.itemId.clear();
        p.confused = false;
        p.confusionTime = 0;
    }
    return true;
}

// eachEvent("Update") de Showdown: recorre todos los activos vivos por velocidad (mas rapido primero; en
// dobles/triples los empates se barajan con Fisher-Yates) y ejecuta sus handlers de objeto (bayas,
// Leppa) y de habilidad onUpdate (Pastel Veil, Water Bubble, Thermal Exchange).
void Battle::RunUpdate() {
    if (winner >= 0) return;
    const std::vector<SlotRef> order = SpeedOrder(ActiveSlots(false), format != cc::Format::Singles);
    for (const SlotRef& s : order) {
        BattlePokemon* pp = MutableMonPtr(s);
        if (!pp) continue;
        BattlePokemon& p = *pp;
        if (p.fainted || p.hp <= 0) continue;
        const int side = s.side;
        // onUpdate de habilidades (subOrden Ability 7) antes que los objetos (Item 8) del mismo Pokemon:
        if (p.status != Status::None) {
            const std::string& ab = p.abilityId;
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
                e.slot = s.slot;
                e.status = old;
                e.text = ab;
                Emit(e);
            }
        }
        if (p.itemId.empty()) continue;
        const int maxHp = p.stats[StatHp];
        const std::string item = p.itemId;
        if (item == "sitrusberry") {
            if (p.hp <= maxHp / 2) {
                p.itemId.clear();
                int amount = maxHp / 4;
                if (amount < 1) amount = 1;
                HealMon(s, amount, "sitrusberry");
            }
        } else if (item == "oranberry") {
            if (p.hp <= maxHp / 2) {
                p.itemId.clear();
                HealMon(s, 10, "oranberry");
            }
        } else if (item == "aguavberry" || item == "wikiberry" || item == "magoberry" || item == "figyberry" || item == "iapapaberry") {
            if (p.hp <= maxHp / 4) {
                p.itemId.clear();
                int amount = maxHp / 3;
                if (amount < 1) amount = 1;
                HealMon(s, amount, item);
                const char* minusStat = item == "aguavberry" ? "spd" : item == "wikiberry" ? "spa"
                                      : item == "magoberry" ? "spe" : item == "figyberry" ? "atk" : "def";
                const NatureData* nat = data.Nature(p.natureId);
                if (nat && nat->minus == minusStat) ApplyVolatileConfusion(s);
            }
        } else if (item == "liechiberry" || item == "ganlonberry" || item == "salacberry" ||
                   item == "petayaberry" || item == "apicotberry") {
            if (p.hp <= maxHp / 4) {
                p.itemId.clear();
                const char* stat = item == "liechiberry" ? "atk" : item == "ganlonberry" ? "def"
                                 : item == "salacberry" ? "spe" : item == "petayaberry" ? "spa" : "spd";
                std::map<std::string, int> b;
                b[stat] = 1;
                ApplyBoosts(s, b, item, s);
            }
        } else if (item == "lansatberry") {
            if (p.hp <= maxHp / 4) {
                p.itemId.clear();
                p.focusEnergy = true;
            }
        } else if (item == "starfberry") {
            if (p.hp <= maxHp / 4) {
                p.itemId.clear();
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
            if (match) {
                const Status old = p.status;
                p.itemId.clear();
                p.status = Status::None;
                p.statusCounter = 0;
                Event sc;
                sc.type = EventType::StatusCured;
                sc.side = side;
                sc.slot = s.slot;
                sc.status = old;
                sc.text = item;
                Emit(sc);
            }
        } else if (item == "persimberry") {
            if (p.confused) {
                p.itemId.clear();
                p.confused = false;
                p.confusionTime = 0;
                Event sc;
                sc.type = EventType::StatusCured;
                sc.side = side;
                sc.slot = s.slot;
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
            if (zeroSlot >= 0) {
                p.itemId.clear();
                const int maxpp = data.Move(p.moveIds[zeroSlot]).pp;
                p.pp[zeroSlot] = std::min(p.pp[zeroSlot] + 10, maxpp);
            }
        }
    }
}

bool Battle::ApplyWhiteHerb(SlotRef s) {
    BattlePokemon* pp = MutableMonPtr(s);
    if (!pp) return false;
    BattlePokemon& p = *pp;
    if (p.fainted || p.itemId != "whiteherb") return false;
    bool any = false;
    for (int i = StatAtk; i < BoostCount; ++i) {
        if (p.boosts[i] < 0) any = true;
    }
    if (!any) return false;
    p.itemId.clear();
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

bool Battle::ApplyMirrorHerb(SlotRef s) {
    BattlePokemon* pp = MutableMonPtr(s);
    if (!pp) return false;
    BattlePokemon& p = *pp;
    if (p.fainted || p.itemId != "mirrorherb" || !p.mirrorHerbReady) return false;
    std::map<std::string, int> b;
    for (int i = StatAtk; i < BoostCount; ++i) {
        if (p.mirrorHerbBoosts[i] != 0) b[StatName(i)] = p.mirrorHerbBoosts[i];
    }
    p.itemId.clear();
    p.mirrorHerbReady = false;
    for (int i = 0; i < BoostCount; ++i) p.mirrorHerbBoosts[i] = 0;
    if (!b.empty()) ApplyBoosts(s, b, "mirrorherb", s);
    return true;
}

// onAnySwitchIn: White Herb (prioridad -2) y luego Mirror Herb (prioridad -3); actua sobre todos los activos
// vivos en orden de velocidad (Showdown fieldEvent("SwitchIn") recoge onAnySwitchIn de todos los activos).
void Battle::ApplySwitchInItems() {
    if (winner >= 0) return;
    const std::vector<SlotRef> order = SpeedOrder(ActiveSlots(false), format != cc::Format::Singles);
    for (const SlotRef& s : order) ApplyWhiteHerb(s);
    for (const SlotRef& s : order) {
        if (winner >= 0) break;
        ApplyMirrorHerb(s);
    }
}

// onAnyAfterMove: se dispara tras cualquier movimiento (exito o fallo) de cualquiera de los activos.
void Battle::ApplyAfterMoveItems() {
    if (winner >= 0) return;
    const std::vector<SlotRef> order = SpeedOrder(ActiveSlots(false), format != cc::Format::Singles);
    for (const SlotRef& s : order) {
        const BattlePokemon* pp = MonPtr(s);
        if (!pp) continue;
        const BattlePokemon& p = *pp;
        if (p.fainted) continue;
        if (p.itemId == "whiteherb") ApplyWhiteHerb(s);
        else if (p.itemId == "mirrorherb") ApplyMirrorHerb(s);
    }
}

// useItem() de Showdown con item.boosts (Weakness Policy, Absorb Bulb, Throat Spray...).
bool Battle::ConsumeUseItem(SlotRef s, const std::string& itemId, const std::map<std::string, int>& boosts) {
    BattlePokemon* pp = MutableMonPtr(s);
    if (!pp) return false;
    BattlePokemon& p = *pp;
    if (p.fainted || p.hp <= 0 || p.itemId != itemId) return false;
    p.itemId.clear();
    if (!boosts.empty()) ApplyBoosts(s, boosts, itemId, s);
    return true;
}

SlotRef Battle::FindAllyAbilityHolder(SlotRef s, const char* ability, bool includeSelf) const {
    if (s.side < 0 || s.side > 1) return SlotRef{-1, -1};
    for (int sl = 0; sl < activePerHalf; ++sl) {
        if (!includeSelf && sl == s.slot) continue;
        SlotRef t{s.side, sl};
        const BattlePokemon* p = MonPtr(t);
        if (!p || p->fainted || p->hp <= 0) continue;
        if (p->abilityId == ability) return t;
    }
    return SlotRef{-1, -1};
}

bool Battle::HasLivingAllyAbility(SlotRef s, const char* ability, const char* alsoAbility) const {
    if (s.side < 0 || s.side > 1) return false;
    for (int sl = 0; sl < activePerHalf; ++sl) {
        SlotRef t{s.side, sl};
        const BattlePokemon* p = MonPtr(t);
        if (!p || p->fainted || p->hp <= 0) continue;
        if (p->abilityId == ability || (alsoAbility && p->abilityId == alsoAbility)) return true;
    }
    return false;
}

bool Battle::PowderImmune(const BattlePokemon& p) const {
    return SpeciesHasType(data, p, "grass") || p.abilityId == "overcoat" || p.itemId == "safetygoggles";
}

// Comprobaciones antes de moverse (Showdown runMove BeforeMove + PP + ModifyMove) compartidas por singles,
// objetivos unicos y movimientos multiobjetivo. Devuelve false si el movimiento se aborta.
bool Battle::BeforeMoveChecks(SlotRef user, int idx, MoveData& mv, int& magnitudeBp, bool external, const MoveData* overrideMove) {
    if (winner >= 0) return false;
    BattlePokemon* ap = MutableMonPtr(user);
    if (!ap) return false;
    BattlePokemon& att = *ap;
    if (att.fainted) return false;
    if (overrideMove) {
        mv = *overrideMove;
    } else {
        if (idx < 0 || idx >= 4 || att.moveIds[idx].empty()) return false;
        mv = data.Move(att.moveIds[idx]); // copia: Terrain Pulse / Raging Bull pueden cambiar el tipo
    }
    const int side = user.side;
    const int slot = user.slot;
    // Se intenta un movimiento: hasta que acierte/obre efecto cuenta como fallo (moveThisTurnResult = false).
    att.moveThisTurnResult = 2;
    auto emitCured = [&](SlotRef who, Status st, const std::string& moveId) {
        Event e;
        e.type = EventType::StatusCured;
        e.side = who.side;
        e.slot = who.slot;
        e.status = st;
        e.moveId = moveId;
        Emit(e);
    };
    // --- Antes de moverse, en prioridad Showdown: sueno/congelacion (10) -> flinch (8) -> confusion (3) -> paralisis (1) ---
    if (att.status == Status::Sleep) {
        att.statusCounter -= (att.abilityId == "earlybird") ? 2 : 1;
        if (att.statusCounter > 0) {
            Event e;
            e.type = EventType::Failed;
            e.side = side;
            e.slot = slot;
            e.moveId = mv.id;
            e.text = "asleep";
            Emit(e);
            return false;
        }
        att.statusCounter = 0;
        att.status = Status::None;
        emitCured(user, Status::Sleep, "");
    }
    if (att.status == Status::Freeze) {
        if (mv.defrost || rng.RandomChance(1, 5)) {
            att.status = Status::None;
            emitCured(user, Status::Freeze, "");
        } else {
            Event e;
            e.type = EventType::Failed;
            e.side = side;
            e.slot = slot;
            e.moveId = mv.id;
            e.text = "frozen";
            Emit(e);
            return false;
        }
    }
    if (att.flinch) {
        att.flinch = false;
        Event e;
        e.type = EventType::Failed;
        e.side = side;
        e.slot = slot;
        e.moveId = mv.id;
        e.text = "flinch";
        Emit(e);
        return false;
    }
    if (att.confused) {
        att.confusionTime--;
        if (att.confusionTime <= 0) {
            att.confused = false;
            att.confusionTime = 0;
        } else if (rng.Random(100) < 33) {
            const int roll = rng.Random(16);
            int cdamg = CalcConfusionDamage(data, att, roll);
            if (att.itemId == "focusband") {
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
                att.fainted = true;
                Event f;
                f.type = EventType::Faint;
                f.side = side;
                f.slot = slot;
                Emit(f);
                CheckWinner();
            }
            return false;
        }
    }
    if (att.status == Status::Paralysis && rng.RandomChance(1, 4)) {
        Event e;
        e.type = EventType::Failed;
        e.side = side;
        e.slot = slot;
        e.moveId = mv.id;
        e.text = "fullyparalyzed";
        Emit(e);
        return false;
    }
    if (!external) {
        if (att.pp[idx] <= 0) {
            Event e;
            e.type = EventType::Failed;
            e.side = side;
            e.slot = slot;
            e.moveId = mv.id;
            e.text = "nop";
            Emit(e);
            return false;
        }
        att.pp[idx]--;
        if (att.itemId == "choiceband" || att.itemId == "choicespecs" || att.itemId == "choicescarf") {
            att.choiceLockSlot = idx;
        }
        if (att.itemId == "metronome") {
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
    return true;
}

// Cuerpo de resolucion para UN objetivo (o movimiento de campo/lado/apoyo sobre un objetivo). El llamador ya
// ejecuto BeforeMoveChecks, emitio MoveUsed y resolvio el objetivo final (redireccion incluida).
void Battle::ResolveSingleTargetBody(SlotRef user, int idx, MoveData mv, int magnitudeBp, SlotRef usedTarget, SlotRef target, bool external) {
    (void)idx;
    (void)external;
    if (winner >= 0) return;
    BattlePokemon* ap = MutableMonPtr(user);
    if (!ap || ap->fainted) return;
    BattlePokemon& att = *ap;
    if (!target.Valid() || !MonPtr(target)) target = user;
    const int side = user.side;
    const int slot = user.slot;
    const int foe = target.side;
    const int foeSlot = target.slot;
    BattlePokemon& def = MonAt(target);
    auto emitCured = [&](SlotRef who, Status st, const std::string& moveId) {
        Event e;
        e.type = EventType::StatusCured;
        e.side = who.side;
        e.slot = who.slot;
        e.status = st;
        e.moveId = moveId;
        Emit(e);
    };
    auto tryKeeMaranga = [&](SlotRef ts) {
        BattlePokemon* tp = MutableMonPtr(ts);
        if (!tp) return;
        BattlePokemon& t = *tp;
        if (t.fainted || t.hp <= 0) return;
        if (t.itemId == "keeberry" && mv.category == "Physical") {
            if (mv.id == "present" && mv.healNum > 0) return;
            t.itemId.clear();
            std::map<std::string, int> b;
            b["def"] = 1;
            ApplyBoosts(ts, b, "keeberry", ts);
        } else if (t.itemId == "marangaberry" && mv.category == "Special") {
            t.itemId.clear();
            std::map<std::string, int> b;
            b["spd"] = 1;
            ApplyBoosts(ts, b, "marangaberry", ts);
        }
    };
    if (!external) {
        att.lastMoveId = mv.id;
        att.lastMoveTargetSide = usedTarget.Valid() ? usedTarget.side : -1;
        att.lastMoveTargetSlot = usedTarget.Valid() ? usedTarget.slot : -1;
        att.lastMoveTargetLoc = usedTarget.Valid() ? GetLocOf(user, usedTarget) : 0;
    }
    const bool fieldLike = mv.target == "all" || mv.target == "foeSide" || mv.target == "allySide" || mv.target == "allyTeam";
    const bool needsFoeTarget = !(mv.target == "self" || mv.target == "allies" || mv.target == "allyTeam" ||
                                  mv.target == "adjacentAllyOrSelf" || mv.target == "all" || mv.target == "foeSide" ||
                                  mv.target == "allySide");
    if (!fieldLike && def.fainted && target.side != side && needsFoeTarget) {
        Event f;
        f.type = EventType::Failed;
        f.side = side;
        f.slot = slot;
        f.otherSide = target.side;
        f.otherSlot = target.slot;
        f.moveId = mv.id;
        f.text = "notarget";
        Emit(f);
        return;
    }
    SetEmitContext(user, target);

const SpeciesData& defSp = data.Species(def.speciesId);

    // onTry de Showdown (antes de TryHit/inmunidades/precision, sin tiradas):
    // - Steel Roller falla si no hay ningun terreno activo.
    // - Aurora Veil falla si no hay nieve ni granizo.
    if (mv.id == "steelroller" && terrain == Terrain::None) {
        Event e;
        e.type = EventType::Failed;
        e.side = side;
        e.otherSide = foe;
        e.moveId = mv.id;
        e.text = "noterrain";
        Emit(e);
        return;
    }
    if (mv.id == "auroraveil" && weather != Weather::Snow && weather != Weather::Hail) {
        Event e;
        e.type = EventType::Failed;
        e.side = side;
        e.otherSide = foe;
        e.moveId = mv.id;
        e.text = "weather";
        Emit(e);
        return;
    }

    // Psychic Terrain (onTryHitPriority 4, ANTES de habilidades onTryHit, inmunidad de tipo y precision):
    // bloquea movimientos de prioridad > 0 contra objetivos grounded; sin tiradas; cuenta como fallo.
    if (terrain == Terrain::Psychic && OnTryHitTargetsFoe(mv.target) && IsGrounded(def) &&
        MovePriority(data, mv, att, terrain) > 0) {
        Event e;
        e.type = EventType::Failed;
        e.side = side;
        e.otherSide = foe;
        e.moveId = mv.id;
        e.text = "psychicterrain";
        Emit(e);
        return;
    }

    // M1m Telepathy: inmune a movimientos daninos de aliados (tambien en objetivo unico).
    if (mv.IsDamaging() && target.side == side && target != user && def.abilityId == "telepathy") {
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
    // Habilidades con onTryHit (Showdown hitStepTryHitEvent, ANTES de inmunidad de tipo y precision: sin tirada).
    {
        if (OnTryHitTargetsFoe(mv.target) && !def.abilityId.empty()) {
            const std::string& ab = def.abilityId;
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
                    b[boostStat] = boostAmount;
                    ApplyBoosts(target, b, mv.id, target);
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

    // Inmunidad natural a polvo (Gen >= 6, Showdown hitStepTryImmunity): un tipo Planta (o Overcoat, L2) es
    // inmune a movimientos con flags.powder antes de la inmunidad de tipo y de la precision, sin tiradas.
    if (mv.powder && OnTryHitTargetsFoe(mv.target) && (SpeciesHasType(data, def, "grass") || def.abilityId == "overcoat")) {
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
    // con flags.powder (Spore, Stun Spore, Sleep Powder, Poison Powder, Cotton Spore, Magic Powder...).
    if (OnTryHitTargetsFoe(mv.target) && def.itemId == "safetygoggles" && mv.powder) {

        Event e;
        e.type = EventType::Failed;
        e.side = side;
        e.otherSide = foe;
        e.moveId = mv.id;
        e.text = "itemimmune";
        Emit(e);
        return;
    }

    // Inmunidad de tipo ANTES de la tirada de precision (como hitStepTypeImmunity de Showdown).
    // Los movimientos de estado ignoran la inmunidad de tipo salvo si ignoreImmunity es false (Onda Trueno).
    // Ring Target anula las inmunidades de tipo del portador (no Levitate); Iron Ball lo hace grounded (Tierra pega a
    // Volador y Levitate); Air Balloon da inmunidad a Tierra salvo ignoreImmunity (Thousand Arrows).
    {
        const bool ignoresTypeImm = IgnoresTypeImmunity(mv);
        bool typeImmune = false;
        if (!ignoresTypeImm) {
            if (mv.type == "ground") {
                bool grounded;
                if (def.itemId == "ironball") grounded = true;
                else if (def.abilityId == "levitate") grounded = false;
                else if (SpeciesHasType(data, def, "flying") && def.itemId != "ringtarget") grounded = false;
                else if (def.itemId == "airballoon") grounded = false;
                else grounded = true;
                typeImmune = !grounded;
            } else {
                typeImmune = TypeEffectiveness(data, mv.type, defSp.types) <= 0.0 && def.itemId != "ringtarget";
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

    // Precision (Showdown hitStepAccuracy): ModifyAccuracy (Sand Veil/Snow Cloak, Wide/Zoom Lens, Bright Powder/Lax
    // Incense) antes de etapas; Thunder/Hurricane usan el clima efectivo del OBJETIVO (Utility Umbrella); Blizzard
    // usa el clima de campo. Accuracy event (Micle Berry) tras etapas; fallo de precision -> Blunder Policy.
    bool hasAcc = mv.hasAccuracy;
    int accBase = mv.accuracy;
    const Weather targetWeather = EffectiveWeatherFor(weather, def);
    if (mv.id == "thunder" || mv.id == "hurricane") {
        if (targetWeather == Weather::Rain) hasAcc = false;
        else if (targetWeather == Weather::Sun) { hasAcc = true; accBase = 50; }
    } else if (mv.id == "blizzard" && (weather == Weather::Snow || weather == Weather::Hail)) {
        hasAcc = false;
    }
    const bool selfStatusMove = (mv.target == "self" && mv.category == "Status");
    const bool ohkoMove = IsOhkoMove(mv.id);
    if (hasAcc) {
        // ModifyAccuracy de Showdown: habilidades (Sand Veil/Snow Cloak/Hustle/Compound Eyes/Victory Star, prioridad -1)
        // y objetos (Bright Powder/Lax Incense/Wide Lens/Zoom Lens, prioridad -2), encadenados y aplicados una vez.
        accBase = ModifyAccuracyChain(data, att, def, mv.category == "Physical", accBase, weather, WillMoveAt(target) && !def.fainted);
        bool alwaysHit = selfStatusMove;
        if (mv.id == "toxic") {
            const SpeciesData& attSp = data.Species(att.speciesId);
            if (std::find(attSp.types.begin(), attSp.types.end(), "poison") != attSp.types.end()) alwaysHit = true;
        }
        if (!alwaysHit) {
            int acc = AccuracyAfterStages(accBase, att.boosts[StatAccuracy], def.boosts[StatEvasion], mv.ignoreEvasion);
            // Accuracy event (Micle Berry, onSourceAccuracy): se consume tras las etapas aunque el movimiento falle.
            if (!ohkoMove && att.micleBerry) {
                att.micleBerry = false;
                acc = ModifyDamage(acc, 4915);
                att.micleBerryTurns = 0;
            }
            const int accRoll = rng.Random(100);
            if (!(accRoll < acc)) {
                Event e;
                e.type = EventType::Miss;
                e.side = side;
                e.otherSide = foe;
                e.moveId = mv.id;
                Emit(e);
                // Blunder Policy: solo en fallo de tirada de precision (no OHKO): consume y +2 Velocidad.
                if (!ohkoMove && att.itemId == "blunderpolicy") {
                    att.itemId.clear();
                    std::map<std::string, int> b;
                    b["spe"] = 2;
                    ApplyBoosts(user, b, "blunderpolicy", user);
                }
                return;
            }
        }
    } else if (!selfStatusMove && !ohkoMove && att.micleBerry) {
        // accuracy === true: el evento Accuracy corre igualmente (consume Micle sin modificar, sin tirada).
        att.micleBerry = false;
        att.micleBerryTurns = 0;
    }

    // Brick Break / Psychic Fangs / Raging Bull (onTryHit tras precision e inmunidades, antes del dano): rompen
    // Reflect, Light Screen y Aurora Veil del lado objetivo (no rompen si el movimiento falla o el objetivo es inmune).
    if (mv.IsDamaging() && mv.breaksScreens) {
        RemoveScreens(foe, mv.id);
    }

    if (mv.IsDamaging()) {
        if (def.fainted) return;
        // Gemas (TryPrimaryHit): se consume la gema del tipo del movimiento y se activa el volatil gem (5325/4096,
        // prioridad 14 en BasePower) antes de calcular el dano; dura hasta el final del turno (potencia el multigolpe).
        if (const char* gt = GemItemType(att.itemId); gt != nullptr && mv.type == gt && ResolveTargetSide(mv.target, side) != side) {
            att.itemId.clear();
            att.gemActive = true;
        }
        // secondaries[] (o el bloque secondary de respaldo) + King's Rock/Razor Fang (anaden flinch 10% al final si el
        // movimiento es danino y no tiene ya un secundario de flinch). Covert Cloak (onModifySecondaries) filtra los
        // secundarios sin bloque self: no se tira Random(100) por ellos.
        auto runSecondaries = [&]() {
            auto applySecondary = [&](const SecondaryData& sec) {
                if (def.itemId == "covertcloak" && !sec.hasSelf) return;
                const int roll = rng.Random(100);
                if (roll >= sec.chance) return;
                if (!sec.status.empty() && def.hp > 0) {
                    const Status st = StatusFromCode(sec.status);
                    if (st != Status::None) ApplyStatus(target, st, false, user, true);
                }
                if (def.hp > 0) {
                    if (sec.volatileStatus == "flinch") {
                        // Inner Focus (onTryAddVolatile): bloquea flinch, pero el Random(100) ya se consumio.
                        if (def.abilityId != "innerfocus") def.flinch = true;
                    } else if (sec.volatileStatus == "confusion") {
                        ApplyVolatileConfusion(target);
                    }
                    if (!sec.boosts.empty()) ApplyBoosts(target, sec.boosts, mv.id, user);
                }
                if (!sec.selfBoosts.empty() && !att.fainted) ApplyBoosts(user, sec.selfBoosts, mv.id, user);
            };
            std::vector<SecondaryData> secs;
            if (!mv.secondaries.empty()) secs = mv.secondaries;
            else if (mv.secondary.present) secs.push_back(mv.secondary);
            if ((att.itemId == "kingsrock" || att.itemId == "razorfang") && mv.category != "Status") {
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
            for (const SecondaryData& sec : secs) applySecondary(sec);
        };

        // DamagingHit de Showdown (tras el dano y los secundarios, por golpe): Casco Dentado, Weakness Policy,
        // Absorb Bulb/Cell Battery/Luminous Moss/Snowball, Jaboca/Rowap y pinchazo del Globo Helio.
        auto runDamagingHit = [&](bool fixedDamage, double typeEff) {
            // Casco Dentado (contacto real: Protective Pads y Punching Glove lo evitan).
            const bool realContact = mv.contact && att.itemId != "protectivepads" && !(att.itemId == "punchingglove" && mv.punch);
            if (def.itemId == "rockyhelmet" && realContact && !att.fainted && att.abilityId != "magicguard") {
                int rh = att.stats[StatHp] / 6;
                if (rh < 1) rh = 1;
                if (att.itemId == "focusband") rng.Random(10); // dano de objeto: Banda Focus tira pero no salva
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
            // onDamagingHit de Thermal Exchange (tambien en dano fijo, por completitud).
            if (def.hp > 0 && def.abilityId == "thermalexchange" && mv.type == "fire") {
                std::map<std::string, int> b;
                b["atk"] = 1;
                ApplyBoosts(target, b, mv.id, user);
            }
            // Weakness Policy: supereficaz neto, no dano fijo y el portador sigue vivo (useItem falla a 0 PS).
            if (!fixedDamage && def.hp > 0 && typeEff > 1.0 && def.itemId == "weaknesspolicy") {
                ConsumeUseItem(target, "weaknesspolicy", data.items.at("weaknesspolicy").boosts);
            }
            // Reacciones por tipo del golpe (si el portador sobrevivio).
            if (def.hp > 0) {
                if (def.itemId == "absorbbulb" && mv.type == "water") ConsumeUseItem(target, "absorbbulb", data.items.at("absorbbulb").boosts);
                else if (def.itemId == "luminousmoss" && mv.type == "water") ConsumeUseItem(target, "luminousmoss", data.items.at("luminousmoss").boosts);
                else if (def.itemId == "cellbattery" && mv.type == "electric") ConsumeUseItem(target, "cellbattery", data.items.at("cellbattery").boosts);
                else if (def.itemId == "snowball" && mv.type == "ice") ConsumeUseItem(target, "snowball", data.items.at("snowball").boosts);
            }
            // Jaboca (fisico) / Rowap (especial): el atacante pierde floor(maxPS/8), salvo Magic Guard. eatItem de
            // Showdown permite comerlas aunque el portador haya caido con el golpe.
            const bool jab = mv.category == "Physical" && def.itemId == "jabocaberry";
            const bool row = mv.category == "Special" && def.itemId == "rowapberry";
            if ((jab || row) && att.hp > 0 && att.abilityId != "magicguard") {
                def.itemId.clear();
                int bd = att.stats[StatHp] / 8;
                if (bd < 1) bd = 1;
                if (att.itemId == "focusband") rng.Random(10); // efecto no es movimiento: tira pero no salva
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
                    att.fainted = true;
                    Event f;
                    f.type = EventType::Faint;
                    f.side = side;
                    Emit(f);
                }
            }
            // Globo Helio: se pincha con cualquier golpe danino que acierte (tambien dano fijo).
            if (def.itemId == "airballoon") def.itemId.clear();
        };

        // Dano fijo (Seismic Toss = nivel, Dragon Rage = 40): sin critico, randomizer, STAB, tipos ni quemadura.
        if (mv.fixedDamage != -1) {
            int dmg = (mv.fixedDamage == -2) ? att.level : mv.fixedDamage;
            // Banda Focus: a PS lleno sobrevive con 1 PS y se consume.
            if (def.itemId == "focussash" && def.hp >= def.stats[StatHp] && dmg >= def.hp) {
                dmg = def.hp - 1;
                def.itemId.clear();
            }
            // Banda Focus (onDamage): tira siempre Random(10); raw 0 y dano letal salva con 1 PS.
            if (def.itemId == "focusband") {
                const int fb = rng.Random(10);
                if (fb == 0 && dmg >= def.hp) dmg = def.hp - 1;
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
            def.hurtThisTurn = true;
            def.hitByFoeThisTurn = true;
            // El dano fijo tambien cuenta como golpe recibido para Rage Fist (Showdown hitStepMoveHitLoop).
            def.timesAttacked++;
            att.moveThisTurnResult = 1;
            // Hit (Sticky Barb), secondaries (King's Rock/Razor Fang) y DamagingHit (Casco, Jaboca/Rowap, globo...).
            if (def.itemId == "stickybarb" && att.itemId.empty() && !att.fainted && mv.contact) {
                def.itemId.clear();
                att.itemId = "stickybarb";
            }
            runSecondaries();
            runDamagingHit(true, 0.0);
            RunUpdate();
            // AfterMoveSecondary (Kee/Maranga) tambien con dano fijo si el objetivo sobrevive.
            tryKeeMaranga(target);
            if (def.hp == 0) {
                def.fainted = true;
                Event f;
                f.type = EventType::Faint;
                f.side = foe;
                Emit(f);
            }
            if (att.fainted || def.fainted) CheckWinner();
            // AfterMoveSecondarySelf: Shell Bell (totalDamage/8) y Throat Spray (movimientos con sound).
            if (!att.fainted && att.itemId == "shellbell" && dealtFix > 0) {
                int heal = dealtFix / 8;
                if (heal < 1) heal = 1;
                HealMon(user, heal, "shellbell");
            }
            if (!att.fainted && att.itemId == "throatspray" && mv.sound) {
                ConsumeUseItem(user, "throatspray", data.items.at("throatspray").boosts);
            }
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
                    RunUpdate();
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
        mctx.targetWillMove = WillMoveAt(target) && !def.fainted;
        mctx.magnitudeBp = magnitudeBp;
        if (EffectiveBasePower(data, att, def, mv, mctx, weather, terrain) <= 0) {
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
        // Numero de golpes: fijo (sin tirada) o [2,5] con la muestra de 20 de Showdown (7x2, 7x3, 3x4, 3x5) =>
        // Random(20). Loaded Dice: si la muestra da 2 o 3 (<4) tira ademas Random(2): 5 - Random(2); Population Bomb
        // (10 golpes) resta Random(7); y Skill Link (onModifyMove): multihit al maximo sin tirada; ambos eliminan multiaccuracy.
        int hits = 1;
        if (mv.multihitMax > 1) {
            if (att.abilityId == "skilllink") {
                hits = mv.multihitMax;
            } else if (mv.multihitMin == mv.multihitMax) {
                hits = mv.multihitMin;
            } else if (mv.multihitMin == 2 && mv.multihitMax == 5) {
                const int r = rng.Random(20);
                hits = r < 7 ? 2 : (r < 14 ? 3 : (r < 17 ? 4 : 5));
                if (hits < 4 && att.itemId == "loadeddice") hits = 5 - rng.Random(2);
            } else {
                hits = rng.Random(mv.multihitMin, mv.multihitMax + 1);
            }
        }
        if (hits == 10 && att.itemId == "loadeddice") hits -= rng.Random(7);
        const double eff = TypeEffectiveness(data, mv.type, defSp.types);

        int totalActual = 0;
        int hitsDone = 0;
        for (int h = 0; h < hits; ++h) {
            // Multiaccuracy (Population Bomb, Triple Kick/Axel): cada golpe tras el primero tira su precision con
            // la tabla multiplicativa de Showdown (sin truncar); si falla, el movimiento se corta. Skill Link y
            // Loaded Dice eliminan multiaccuracy (una sola tirada de precision para todo el movimiento).
            if (h > 0 && mv.multiaccuracy && hasAcc && att.abilityId != "skilllink" && att.itemId != "loadeddice") {
                // Showdown (hitStepMoveHitLoop): precision = move.accuracy con la tabla por etapas SIN truncar y
                // despues runEvent("ModifyAccuracy"), que solo aplica el modifier si el valor resultante es entero
                // (67.5 con evasion +1 no se toca: raw 67 acierta; 54 exacto -> 43).
                double acc = MultiAccuracyPerHit(mv.accuracy, att.boosts[StatAccuracy], def.boosts[StatEvasion], mv.ignoreEvasion);
                if (static_cast<double>(acc) > 0 && acc == static_cast<double>(static_cast<long long>(acc))) {
                    acc = static_cast<double>(ModifyAccuracyChain(data, att, def, mv.category == "Physical", static_cast<int>(acc), weather,
                                                                  WillMoveAt(target) && !def.fainted));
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
            // Critico como Showdown getDamage: ModifyCritRatio (Super Luck +1; Merciless = 5 -> tope 4 si el
            // objetivo esta psn/tox, consume Random(1); Scope Lens/Razor Claw +1, Lucky Punch/Stick/Leek +2
            // condicional, Focus Energy/Lansat +2), clamp 0..4; willCrit definido -> ese valor sin tirada; si no,
            // critRatio > 0 -> randomChance(1, critMult[critRatio]) con critMult gen 7+. Battle Armor/Shell Armor
            // corren en CriticalHit tras la tirada y la anulan (la tirada se consume igual; crit = false).
            bool crit = false;
            if (mv.willCrit >= 0) {
                crit = (mv.willCrit == 1);
            } else {
                int critRatio = mv.critRatio + CritItemBonus(att) + (att.focusEnergy ? 2 : 0);
                if (att.abilityId == "superluck") critRatio += 1;
                if (att.abilityId == "merciless" &&
                    (def.status == Status::Poison || def.status == Status::BadlyPoisoned)) critRatio = 5;
                if (critRatio < 0) critRatio = 0;
                if (critRatio > 4) critRatio = 4;
                if (critRatio > 0) {
                    static const int critMult[5] = {0, 24, 8, 2, 1};
                    crit = (rng.Random(critMult[critRatio]) < 1);
                }
            }
            if (crit && (def.abilityId == "battlearmor" || def.abilityId == "shellarmor")) crit = false;
            const int roll = rng.Random(16);
            FieldMods field;
            field.terrain = terrain;
            field.reflect = sides[foe].reflectTurns > 0;
            field.lightScreen = sides[foe].lightScreenTurns > 0;
            field.auroraVeil = sides[foe].auroraVeilTurns > 0;
            CalcContext cctx = BuildCalcContext(user, target, false);
            int dmg = CalcDamageImpl(data, att, def, mv, crit, roll, bp, weather, field, true, cctx);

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
            // Banda Focus (onDamage): tira siempre Random(10); raw 0 y dano letal salva con 1 PS (no se consume).
            if (def.itemId == "focusband") {
                const int fb = rng.Random(10);
                if (fb == 0 && dmg >= def.hp) dmg = def.hp - 1;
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
            att.moveThisTurnResult = 1;
            // Hit event (Enigma Berry): tras el dano, si fue supereficaz neto y el portador sigue vivo, come la baya y
            // cura floor(maxPS/4) (min 1). En multigolpe se consume en el primer golpe supereficaz.
            if (def.hp > 0 && eff > 1.0 && def.itemId == "enigmaberry") {
                def.itemId.clear();
                int eh = def.stats[StatHp] / 4;
                if (eh < 1) eh = 1;
                HealMon(target, eh, "enigmaberry");
            }
            // Sticky Barb (onHit): si el objetivo la lleva y el atacante no tiene objeto (y el contacto es real:
            // Protective Pads / Punching Glove lo evitan), se transfiere al atacante.
            if (def.itemId == "stickybarb" && att.itemId.empty() && !att.fainted && mv.contact &&
                !(att.itemId == "punchingglove" && mv.punch)) {
                def.itemId.clear();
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
            // Self de nivel superior (Close Combat, Overheat, Diamond Storm...): Showdown tira Random(100)
            // siempre que exista self.boosts; con self.chance solo se aplica si la tirada < chance.
            if (!mv.selfBoosts.empty()) {
                const int selfRoll = rng.Random(100);
                if (mv.selfChance < 0 || selfRoll < mv.selfChance) ApplyBoosts(user, mv.selfBoosts, mv.id, user);
            }
            runSecondaries();
            // DamagingHit: Casco Dentado, Weakness Policy, bulbos, Jaboca/Rowap, pinchazo del Globo Helio.
            runDamagingHit(false, eff);
            // Update de Showdown tras el golpe (eachEvent("Update") dentro de hitStepMoveHitLoop).
            RunUpdate();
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
        // Descongelar al objetivo DESPUES del secundario (Showdown onDamagingHit): tipo Fuego o thawsTarget (Scald...).
        if (def.hp > 0 && (mv.type == "fire" || mv.thawsTarget) && def.status == Status::Freeze) {
            def.status = Status::None;
            emitCured(target, Status::Freeze, mv.id);
        }
        if (def.hp == 0) {
            def.fainted = true;
            Event f;
            f.type = EventType::Faint;
            f.side = foe;
            Emit(f);
        }
        if (att.fainted || def.fainted) CheckWinner();
        // selfBoost (Scale Shot, Clanging Scales...): una sola vez tras acertar el movimiento y sin tirada, pero
        // Showdown no lo aplica si el movimiento debilita al objetivo (moveResult falso).
        if (hitsDone > 0 && !att.fainted && !def.fainted && !mv.selfBoostBoosts.empty()) {
            ApplyBoosts(user, mv.selfBoostBoosts, mv.id, user);
        }
        // Drenaje (Gen 5+: round(dano real * num / den)) y retroceso (clamp(round(...), 1)); dano real total.
        // Se omiten si el combate ya se decidio (regla M1c) o si el atacante cayo (p. ej. Casco Dentado).
        if (winner < 0 && !att.fainted) {
        if (mv.drainNum > 0) {
            int heal = RoundRatio(static_cast<long long>(totalActual) * mv.drainNum, mv.drainDen);
            if (heal <= 0) heal = 1; // heal de Showdown: minimo 1 si hay dano real
            // Big Root (onTryHeal): drenaje x5324/4096; no afecta a Shell Bell, Restos ni bayas.
            if (att.itemId == "bigroot") heal = ModifyDamage(heal, 5324);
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
            if (att.itemId == "focusband") rng.Random(10); // retroceso: tira Random(10) pero no puede salvar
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
            }
        }
        }
        // eachEvent("Update") tras el retroceso (linea 868 de hitStepMoveHitLoop) y despues AfterMoveSecondary
        // (Kee/Maranga) antes de AfterMoveSecondarySelf (Vidafera / Shell Bell / Throat Spray).
        if (winner < 0) {
            RunUpdate();
            tryKeeMaranga(target);
        }
        // AfterMoveSecondarySelf: Shell Bell (totalDamage/8, min 1) y Throat Spray (movimientos con sound).
        if (hitsDone > 0 && !att.fainted && att.itemId == "shellbell" && totalActual > 0) {
            int heal = totalActual / 8;
            if (heal < 1) heal = 1;
            HealMon(user, heal, "shellbell");
        }
        if (hitsDone > 0 && !att.fainted && att.itemId == "throatspray" && mv.sound) {
            ConsumeUseItem(user, "throatspray", data.items.at("throatspray").boosts);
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
                RunUpdate();
            }
        }
        return;
    }

    

    // --- Movimientos de estado y de apoyo ---
    const SlotRef effectTarget = target;
    const int tgtSide = ResolveTargetSide(mv.target, side);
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
        SetEmitContext(SlotRef{-1, -1}, SlotRef{-1, -1});
        return;
    }
    bool didSomething = false;
    bool statusMoveFailed = false;
    bool chillySelfSwitch = false;
    bool handledReturn = false;

    // Ally Switch (prioridad +2): swap de ranuras con el companero (dobles 0<->1; triples 0<->2; centro falla).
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
                e.moveId = mv.id;
                e.text = "allyswitch";
                Emit(e);
                SetEmitContext(SlotRef{-1, -1}, SlotRef{-1, -1});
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
            SetEmitContext(SlotRef{-1, -1}, SlotRef{-1, -1});
            return;
        }
        SwapPositions(side, slot, newSlot, "allyswitch");
        att.moveThisTurnResult = 1;
        SetEmitContext(SlotRef{-1, -1}, SlotRef{-1, -1});
        return;
    }

    // Follow Me / Rage Powder: volatil de 1 turno (solo dobles/triples: activePerHalf > 1).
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
    // Helping Hand: volatil en el aliado objetivo; falla si el objetivo ni acaba de entrar ni va a moverse.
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
    // After You: adelanta la accion pendiente del objetivo al frente de la cola.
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
                    a.order = 3; // prioritizeAction (order 3, al frente de la cola)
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
    // Instruct: repite inmediatamente el ultimo movimiento del objetivo (si es repetible y tiene PP).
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
            ins.order = 3; // prioritizeAction: se ejecuta inmediatamente tras esta accion
            ins.priorityTenths = 0;
            ins.speed = EffectiveSpeed(data, t, weather);
            // La accion insertada se resuelve inmediatamente tras esta (prioritizeAction / order 3).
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
    // Heal Pulse (any): cura 50% del PS maximo (75% con Mega Launcher); falla a PS lleno.
    if (mv.id == "healpulse") {
        BattlePokemon& t = MonAt(effectTarget);
        const int maxHp = t.stats[StatHp];
        const int amount = (att.abilityId == "megalauncher") ? ModifyDamage(maxHp, 3072) : ((maxHp + 1) / 2);
        if (t.fainted || t.hp >= maxHp) {
            Event e;
            e.type = EventType::Failed;
            e.side = effectTarget.side;
            e.slot = effectTarget.slot;
            e.otherSide = side;
            e.otherSlot = slot;
            e.moveId = mv.id;
            e.text = "heal";
            Emit(e);
            SetEmitContext(SlotRef{-1, -1}, SlotRef{-1, -1});
            return;
        }
        const int before = t.hp;
        t.hp += amount;
        if (t.hp > maxHp) t.hp = maxHp;
        Event e;
        e.type = EventType::Heal;
        e.side = effectTarget.side;
        e.slot = effectTarget.slot;
        e.moveId = mv.id;
        e.value = t.hp - before;
        Emit(e);
        didSomething = true;
    }
    // Jungle Healing / Lunar Blessing (allies; si solo hay 1 objetivo llega aqui): cura 1/4 y estado.
    if (mv.id == "junglehealing" || mv.id == "lunarblessing") {
        BattlePokemon& t = MonAt(effectTarget);
        bool ok = false;
        if (!t.fainted && t.hp > 0 && t.hp < t.stats[StatHp]) {
            int amount = ModifyDamage(t.stats[StatHp], 1024);
            if (amount < 1) amount = 1;
            const int before = t.hp;
            t.hp += amount;
            if (t.hp > t.stats[StatHp]) t.hp = t.stats[StatHp];
            Event e;
            e.type = EventType::Heal;
            e.side = effectTarget.side;
            e.slot = effectTarget.slot;
            e.moveId = mv.id;
            e.value = t.hp - before;
            Emit(e);
            ok = true;
        }
        if (!t.fainted && t.status != Status::None) {
            const Status old = t.status;
            t.status = Status::None;
            t.statusCounter = 0;
            emitCured(effectTarget, old, mv.id);
            ok = true;
        }
        if (ok) didSomething = true;
        else statusMoveFailed = true;
    }
    // Aromatherapy / Heal Bell (allyTeam): curan el estado de todo el equipo (activos y banca).
    if (mv.id == "aromatherapy" || mv.id == "healbell") {
        for (int i = 0; i < static_cast<int>(team[side].size()); ++i) {
            BattlePokemon& p = team[side][i];
            if (p.fainted || p.status == Status::None) continue;
            const Status old = p.status;
            p.status = Status::None;
            p.statusCounter = 0;
            Event e;
            e.type = EventType::StatusCured;
            e.side = side;
            const int aslot = SlotOfTeamIndex(side, i);
            e.slot = aslot;
            e.status = old;
            e.moveId = mv.id;
            Emit(e);
        }
        didSomething = true;
    }
    if (!mv.boosts.empty()) {
        if (ApplyBoosts(effectTarget, mv.boosts, mv.id, user)) didSomething = true;
    }
    if (mv.healNum > 0) {
        BattlePokemon& t = MonAt(effectTarget);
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
            SetEmitContext(SlotRef{-1, -1}, SlotRef{-1, -1});
            return;
        }
        const int amount = RoundRatio(static_cast<long long>(t.stats[StatHp]) * mv.healNum, mv.healDen);
        const int before = t.hp;
        t.hp += amount;
        if (t.hp > t.stats[StatHp]) t.hp = t.stats[StatHp];
        Event e;
        e.type = EventType::Heal;
        e.side = effectTarget.side;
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
            if (MonAt(effectTarget).abilityId != "innerfocus") {
                MonAt(effectTarget).flinch = true;
            }
            didSomething = true;
        } else if (mv.volatileStatus == "focusenergy") {
            BattlePokemon& t = MonAt(effectTarget);
            if (!t.fainted) {
                t.focusEnergy = true;
                didSomething = true;
            }
        }
    }
    if (!mv.status.empty()) {
        const Status st = StatusFromCode(mv.status);
        if (st != Status::None) {
            if (ApplyStatus(effectTarget, st, false, user, false)) didSomething = true;
            else statusMoveFailed = true;
        }
    }
    const bool modeledSide = mv.sideCondition == "stealthrock" || mv.sideCondition == "spikes" ||
                             mv.sideCondition == "toxicspikes" || mv.sideCondition == "stickyweb" ||
                             mv.sideCondition == "reflect" || mv.sideCondition == "lightscreen" ||
                             mv.sideCondition == "auroraveil";
    if (modeledSide) {
        if (ApplySideCondition(tgtSide, mv.sideCondition, user, mv.id)) didSomething = true;
        else statusMoveFailed = true;
    }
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
    if (!mv.terrain.empty()) {
        const Terrain t = TerrainFromCode(mv.terrain);
        const int turns = (att.itemId == "terrainextender") ? 8 : 5;
        if (SetTerrain(t, turns, side, mv.id)) didSomething = true;
        else statusMoveFailed = true;
    }
    const bool chilly = mv.id == "chillyreception";
    if (chilly && AnyAliveBench(side) && !att.fainted) {
        didSomething = true;
        statusMoveFailed = false;
        chillySelfSwitch = true;
    }
    if (mv.id == "defog") {
        bool ok = false;
        std::map<std::string, int> evaDrop;
        evaDrop["evasion"] = -1;
        if (ApplyBoosts(effectTarget, evaDrop, mv.id, user)) ok = true;
        RemoveScreens(effectTarget.side, mv.id);
        if (RemoveAllHazards(effectTarget.side, mv.id)) ok = true;
        if (RemoveAllHazards(side, mv.id)) ok = true;
        ClearTerrain(mv.id);
        if (ok) didSomething = true;
        else statusMoveFailed = true;
    }
    const bool hasModeledEffect = !mv.boosts.empty() || mv.healNum > 0 ||
                                  mv.volatileStatus == "confusion" || mv.volatileStatus == "flinch" ||
                                  mv.volatileStatus == "focusenergy" || mv.volatileStatus == "followme" ||
                                  mv.volatileStatus == "ragepowder" ||
                                  !mv.status.empty() || modeledSide || !mv.weather.empty() ||
                                  !mv.terrain.empty() || chilly || mv.id == "defog" ||
                                  mv.id == "followme" || mv.id == "ragepowder" || mv.id == "helpinghand" ||
                                  mv.id == "afteryou" || mv.id == "instruct" || mv.id == "healpulse" ||
                                  mv.id == "junglehealing" || mv.id == "lunarblessing" ||
                                  mv.id == "aromatherapy" || mv.id == "healbell";
    if (!hasModeledEffect) {
        att.moveThisTurnResult = 1;
    } else if (!didSomething || statusMoveFailed) {
        Event e;
        e.type = EventType::Failed;
        e.side = side;
        e.slot = slot;
        e.otherSide = target.Valid() ? target.side : -1;
        e.otherSlot = target.Valid() ? target.slot : -1;
        e.moveId = mv.id;
        e.text = "noeffect";
        Emit(e);
    } else {
        att.moveThisTurnResult = 1;
        if (chillySelfSwitch && !att.fainted && AnyAliveBench(side)) {
            actionSelfSwitch = true;
            actionSelfSwitchSide = side;
            actionSelfSwitchSlot = slot;
        }
    }
    if (att.moveThisTurnResult == 1 && att.itemId == "throatspray" && mv.sound && !att.fainted) {
        ConsumeUseItem(user, "throatspray", data.items.at("throatspray").boosts);
    }
    (void)handledReturn;
    SetEmitContext(SlotRef{-1, -1}, SlotRef{-1, -1});
}

// Wrapper singles legado: misma secuencia que M1a-M1l para 1 activo por bando.
void Battle::ResolveAction(int side, int idx) {
    if (winner >= 0) return;
    SlotRef user{side, 0};
    SlotRef target{1 - side, 0};
    if (!MonPtr(user)) return;
    actionSelfSwitch = false;
    MoveData mv;
    int magnitudeBp = 0;
    if (!BeforeMoveChecks(user, idx, mv, magnitudeBp, false)) return;
    BattlePokemon& att = MonAt(user);
    att.lastMoveId = mv.id;
    att.lastMoveTargetSide = target.side;
    att.lastMoveTargetSlot = target.slot;
    att.lastMoveTargetLoc = GetLocOf(user, target);
    Event used;
    used.type = EventType::MoveUsed;
    used.side = user.side;
    used.slot = user.slot;
    used.otherSide = target.side;
    used.otherSlot = target.slot;
    used.targetSlot = target.slot;
    used.moveId = mv.id;
    Emit(used);
    SlotRef bodyTarget = target;
    if (mv.target == "self" || mv.target == "allies" || mv.target == "allyTeam" ||
        mv.target == "adjacentAllyOrSelf" || mv.target == "allySide") {
        bodyTarget = user;
    }
    ResolveSingleTargetBody(user, idx, mv, magnitudeBp, target, bodyTarget, false);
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

void Battle::ApplyEndOfTurn() {
    const bool shuffleTies = format != cc::Format::Singles;
    // --- Clima (Showdown onFieldResidualOrder 1): se descuenta la duracion; si llega a 0 termina sin tick. ---
    if (weather != Weather::None) {
        weatherTurns--;
        if (weatherTurns <= 0) {
            weather = Weather::None;
            weatherTurns = 0;
            Event e;
            e.type = EventType::Weather;
            e.text = "none";
            e.value = 0;
            Emit(e);
        } else {
            std::vector<SlotRef> order = SpeedOrder(ActiveSlots(false), shuffleTies);
            for (const SlotRef& s : order) {
                BattlePokemon* pp = MutableMonPtr(s);
                if (!pp || pp->fainted) continue;
                WeatherAbilityTick(s);
                pp = MutableMonPtr(s);
                if (!pp || pp->fainted) continue;
                BattlePokemon& p = *pp;
                if (weather == Weather::Sand) {
                    const bool immune = SpeciesHasType(data, p, "rock") || SpeciesHasType(data, p, "ground") ||
                                        SpeciesHasType(data, p, "steel") || p.abilityId == "sandveil" ||
                                        p.abilityId == "sandrush" || p.abilityId == "sandforce" ||
                                        p.abilityId == "overcoat" || p.itemId == "safetygoggles";
                    if (!immune) {
                        int dmg = p.stats[StatHp] / 16;
                        if (dmg < 1) dmg = 1;
                        IndirectDamage(s, dmg, "sandstorm");
                    }
                } else if (weather == Weather::Hail) {
                    const bool immune = SpeciesHasType(data, p, "ice") || p.abilityId == "icebody" ||
                                        p.abilityId == "snowcloak" || p.abilityId == "overcoat" ||
                                        p.itemId == "safetygoggles";
                    if (!immune) {
                        int dmg = p.stats[StatHp] / 16;
                        if (dmg < 1) dmg = 1;
                        IndirectDamage(s, dmg, "hail");
                    }
                }
            }
            if (winner < 0) RunUpdate();
        }
    }
    if (winner >= 0) return;
    // Grassy Terrain (onResidualOrder 5, suborder 2): cura floor(maxPS/16), minimo 1, a los activos grounded.
    if (terrain == Terrain::Grassy) {
        std::vector<SlotRef> order = SpeedOrder(ActiveSlots(false), shuffleTies);
        for (const SlotRef& s : order) {
            if (winner >= 0) break;
            const BattlePokemon* p = MonPtr(s);
            if (!p || p->fainted || !IsGroundedMon(data, *p)) continue;
            int amount = p->stats[StatHp] / 16;
            if (amount < 1) amount = 1;
            HealMon(s, amount, "grassyterrain");
        }
    }
    if (winner >= 0) return;
    // Habilidades de residual order 5, suborder 3: Shed Skin, Hydration y Healer, por velocidad.
    {
        std::vector<SlotRef> holders;
        for (const SlotRef& s : ActiveSlots(false)) {
            const BattlePokemon* p = MonPtr(s);
            if (!p || p->fainted) continue;
            if (p->abilityId == "shedskin" || p->abilityId == "hydration" || p->abilityId == "healer") holders.push_back(s);
        }
        holders = SpeedOrder(holders, shuffleTies);
        for (const SlotRef& s : holders) {
            if (winner >= 0) break;
            BattlePokemon* pp = MutableMonPtr(s);
            if (!pp || pp->fainted) continue;
            BattlePokemon& p = *pp;
            if (p.abilityId == "shedskin") {
                if (p.status != Status::None && rng.Random(100) < 33) {
                    const Status old = p.status;
                    p.status = Status::None;
                    p.statusCounter = 0;
                    Event e;
                    e.type = EventType::StatusCured;
                    e.side = s.side;
                    e.slot = s.slot;
                    e.status = old;
                    e.moveId = "shedskin";
                    Emit(e);
                }
            } else if (p.abilityId == "hydration" && weather == Weather::Rain) {
                if (p.status != Status::None) {
                    const Status old = p.status;
                    p.status = Status::None;
                    p.statusCounter = 0;
                    Event e;
                    e.type = EventType::StatusCured;
                    e.side = s.side;
                    e.slot = s.slot;
                    e.status = old;
                    e.moveId = "hydration";
                    Emit(e);
                }
            } else if (p.abilityId == "healer") {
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
            if (p.itemId == "leftovers") {
                if (p.hp >= p.stats[StatHp]) continue;
                int amount = p.stats[StatHp] / 16;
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
                if (SpeciesHasType(data, p, "poison")) {
                    if (p.hp >= p.stats[StatHp]) continue;
                    int amount = p.stats[StatHp] / 16;
                    if (amount < 1) amount = 1;
                    HealMon(s, amount, "blacksludge");
                } else {
                    int dmg = p.stats[StatHp] / 8;
                    if (dmg < 1) dmg = 1;
                    IndirectDamage(s, dmg, "blacksludge");
                }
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
        ticks.push_back({s, order, EffectiveSpeed(data, *p, weather), seq++});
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
        int dmg = 0;
        switch (p.status) {
            case Status::Burn:
                dmg = p.stats[StatHp] / 16;
                if (p.abilityId == "heatproof") dmg /= 2;
                break;
            case Status::Poison:
                dmg = p.stats[StatHp] / 8;
                break;
            case Status::BadlyPoisoned: {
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
        if (p.abilityId == "magicguard") continue;
        if (p.itemId == "focusband") rng.Random(10);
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
            p.fainted = true;
            Event f;
            f.type = EventType::Faint;
            f.side = tk.slot.side;
            f.slot = tk.slot.slot;
            Emit(f);
            CheckWinner();
        }
    }
    if (winner >= 0) return;
    // Pantallas (onSideResidualOrder 26).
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
    // Habilidades de residual orden 28, suborden 2: Speed Boost.
    {
        std::vector<SlotRef> sb;
        for (const SlotRef& s : ActiveSlots(false)) {
            const BattlePokemon* p = MonPtr(s);
            if (!p || p->fainted) continue;
            if (p->abilityId == "speedboost" && !p->newlySwitched) sb.push_back(s);
        }
        sb = SpeedOrder(sb, shuffleTies);
        for (const SlotRef& s : sb) {
            if (winner >= 0) break;
            BattlePokemon* p = MutableMonPtr(s);
            if (!p || p->fainted) continue;
            std::map<std::string, int> b;
            b["spe"] = 1;
            ApplyBoosts(s, b, "", s);
        }
    }
    // Residual order 28, suborden 3: Flame Orb / Toxic Orb y Sticky Barb, por velocidad.
    if (winner < 0) {
        std::vector<SlotRef> order = SpeedOrder(ActiveSlots(false), shuffleTies);
        for (const SlotRef& s : order) {
            if (winner >= 0) break;
            BattlePokemon* pp = MutableMonPtr(s);
            if (!pp || pp->fainted) continue;
            BattlePokemon& p = *pp;
            if (p.itemId == "flameorb") {
                ApplyStatus(s, Status::Burn, true);
            } else if (p.itemId == "toxicorb") {
                ApplyStatus(s, Status::BadlyPoisoned, true);
            } else if (p.itemId == "stickybarb") {
                int dmg = p.stats[StatHp] / 8;
                if (dmg < 1) dmg = 1;
                IndirectDamage(s, dmg, "stickybarb");
            }
        }
    }
    // Residual order 29: White Herb y Mirror Herb, por velocidad.
    if (winner < 0) {
        std::vector<SlotRef> order = SpeedOrder(ActiveSlots(false), shuffleTies);
        for (const SlotRef& s : order) {
            if (winner >= 0) break;
            BattlePokemon* pp = MutableMonPtr(s);
            if (!pp || pp->fainted) continue;
            if (pp->itemId == "whiteherb") ApplyWhiteHerb(s);
            else if (pp->itemId == "mirrorherb") ApplyMirrorHerb(s);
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
            if (!p || p->fainted || p->hp <= 0 || p->itemId != "micleberry") continue;
            if (p->hp <= p->stats[StatHp] / 4) {
                p->itemId.clear();
                p->micleBerry = true;
                p->micleBerryTurns = 2;
            }
        }
    }
    // Duracion de volatiles de 1-2 turnos (Ally Switch): se descuenta en el residual.
    if (winner < 0) {
        for (const SlotRef& s : ActiveSlots(false)) {
            BattlePokemon* p = MutableMonPtr(s);
            if (!p || p->fainted) continue;
            if (p->allySwitchTurns > 0) {
                p->allySwitchTurns--;
                if (p->allySwitchTurns <= 0) {
                    p->allySwitchTurns = 0;
                    p->allySwitchCounter = 0;
                }
            }
        }
    }
    if (winner < 0) RunUpdate();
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

void Battle::FinishTurn() {
    if (winner < 0) ApplyEndOfTurn();
    for (int s = 0; s < 2; ++s) {
        for (int sl = 0; sl < activePerHalf; ++sl) {
            const int idx = active[s][sl];
            if (idx < 0 || idx >= static_cast<int>(team[s].size())) continue;
            BattlePokemon& p = team[s][idx];
            p.flinch = false;
            p.gemActive = false;
            p.newlySwitched = false;
            p.hurtThisTurn = false;
            p.hitByFoeThisTurn = false;
            p.attackedByMask[0] = 0;
            p.attackedByMask[1] = 0;
            p.lastTurnMoveFailed = (p.moveThisTurnResult == 2);
            p.moveThisTurnResult = 0;
            p.pendingMoveThisTurn = 0;
            p.helpingHandStacks = 0;
            p.followMe = false;
            p.ragePowder = false;
            replacementDone[s][sl] = false;
        }
    }
    CheckAutoCenter();
    turnCount++;
    Event end;
    end.type = EventType::TurnEnd;
    Emit(end);
}

void Battle::Step() {
    if (winner >= 0 || !AllChosen()) return;
    events.clear();
    if (format != cc::Format::Singles) {
        StepMulti();
        return;
    }
    // --- Singles (misma secuencia que M1a-M1l) ---
    if (pivotPending) {
        const int ps = pivotSide;
        if (ps < 0 || ps > 1 || chosen[ps][0].kind != ChoiceKind::Switch || !IsValidSwitchChoice(ps, 0, chosen[ps][0].index)) return;
        const int to = chosen[ps][0].index;
        for (int s = 0; s < 2; ++s) for (int sl = 0; sl < kMaxActive; ++sl) chosen[s][sl] = Choice{};
        pivotPending = false;
        pivotSide = -1;
        pivotSlot = 0;
        std::vector<std::pair<int, int>> remaining = pivotRemaining;
        pivotRemaining.clear();
        SwitchIn(ps, to, true, true, true);
        for (size_t i = 0; i < remaining.size(); ++i) {
            if (winner >= 0) break;
            const int s = remaining[i].first;
            const int idx = remaining[i].second;
            BattlePokemon* ap = MutableMonPtr(SlotRef{s, 0});
            if (!ap || ap->fainted) {
                if (ap) ap->pendingMoveThisTurn = 0;
                continue;
            }
            actionSelfSwitch = false;
            ResolveAction(s, idx);
            BattlePokemon* ap2 = MutableMonPtr(SlotRef{s, 0});
            if (ap2) ap2->pendingMoveThisTurn = 0;
            if (winner < 0) {
                ApplyAfterMoveItems();
                RunUpdate();
            }
            ap2 = MutableMonPtr(SlotRef{s, 0});
            if (winner < 0 && actionSelfSwitch && ap2 && !ap2->fainted && AnyAliveBench(s)) {
                pivotPending = true;
                pivotSide = s;
                pivotSlot = 0;
                pivotRemaining.assign(remaining.begin() + static_cast<long>(i) + 1, remaining.end());
                return;
            }
        }
        FinishTurn();
        return;
    }
    if (NeedsReplacement(0) || NeedsReplacement(1)) {
        const Choice c[2] = {chosen[0][0], chosen[1][0]};
        for (int s = 0; s < 2; ++s) for (int sl = 0; sl < kMaxActive; ++sl) chosen[s][sl] = Choice{};
        for (int s = 0; s < 2; ++s) {
            for (int sl = 0; sl < activePerHalf; ++sl) {
                BattlePokemon* p = MutableMonPtr(SlotRef{s, sl});
                if (p) p->pendingMoveThisTurn = 0;
            }
        }
        std::vector<int> entered;
        int preSpeed[2] = {0, 0};
        for (int s = 0; s < 2; ++s) {
            if (winner >= 0) break;
            if (NeedsReplacement(s)) {
                preSpeed[s] = EffectiveSpeed(data, team[s][c[s].index], weather);
                SwitchIn(s, c[s].index, false, false, false);
                team[s][active[s][0]].newlySwitched = false;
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
            ApplyEntryAbility(s);
        }
        for (int s : entered) {
            if (winner >= 0) break;
            ApplyEntrySeed(s);
        }
        if (winner < 0) {
            ApplySwitchInItems();
            RunUpdate();
        }
        return;
    }
    const Choice c[2] = {chosen[0][0], chosen[1][0]};
    for (int s = 0; s < 2; ++s) for (int sl = 0; sl < kMaxActive; ++sl) chosen[s][sl] = Choice{};
    for (int s = 0; s < 2; ++s) {
        BattlePokemon* p = MutableMonPtr(SlotRef{s, 0});
        if (p) {
            p->pendingMoveThisTurn = 0;
            p->moveThisTurnResult = 0;
        }
    }
    int frac[2] = {0, 0};
    for (int s = 0; s < 2; ++s) {
        if (c[s].kind != ChoiceKind::Move || !IsValidMoveChoice(s, 0, c[s].index, c[s].targetSide, c[s].targetSlot)) continue;
        BattlePokemon* pp = MutableMonPtr(SlotRef{s, 0});
        if (!pp || pp->fainted) continue;
        BattlePokemon& p = *pp;
        if (p.itemId == "quickclaw") {
            if (rng.Random(5) == 0) frac[s] += 1;
        } else if (p.itemId == "custapberry") {
            if (p.hp <= p.stats[StatHp] / 4) {
                p.itemId.clear();
                frac[s] += 1;
            }
        } else if (p.itemId == "laggingtail" || p.itemId == "fullincense") {
            frac[s] -= 1;
        }
    }
    struct Swap {
        int side;
        int teamIndex;
        int speed;
    };
    std::vector<Swap> swaps;
    for (int s = 0; s < 2; ++s) {
        if (c[s].kind == ChoiceKind::Switch && IsValidSwitchChoice(s, 0, c[s].index)) {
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
        RunUpdate();
        SwitchIn(sw.side, sw.teamIndex, true, true, false);
    }
    if (!swaps.empty() && winner < 0) {
        ApplySwitchInItems();
        RunUpdate();
    }
    int prio[2] = {-99, -99};
    int speed[2] = {-1, -1};
    bool acts[2] = {false, false};
    for (int s = 0; s < 2; ++s) {
        if (c[s].kind != ChoiceKind::Move || !IsValidMoveChoice(s, 0, c[s].index, c[s].targetSide, c[s].targetSlot)) continue;
        BattlePokemon* pp = MutableMonPtr(SlotRef{s, 0});
        if (!pp || pp->fainted) continue;
        acts[s] = true;
        pp->pendingMoveThisTurn = 1;
        prio[s] = MovePriority(data, data.Move(pp->moveIds[c[s].index]), *pp, terrain);
        speed[s] = EffectiveSpeed(data, *pp, weather);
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
        actionSelfSwitch = false;
        ResolveAction(s, c[s].index);
        BattlePokemon* ap = MutableMonPtr(SlotRef{s, 0});
        if (ap) ap->pendingMoveThisTurn = 0;
        if (winner < 0) {
            ApplyAfterMoveItems();
            RunUpdate();
        }
        ap = MutableMonPtr(SlotRef{s, 0});
        if (winner < 0 && actionSelfSwitch && ap && !ap->fainted && AnyAliveBench(s)) {
            pivotPending = true;
            pivotSide = s;
            pivotSlot = 0;
            pivotRemaining.clear();
            for (int j = k + 1; j < n; ++j) pivotRemaining.push_back({order[j], c[order[j]].index});
            return;
        }
    }
    FinishTurn();
}


CalcContext Battle::BuildCalcContext(SlotRef user, SlotRef target, bool spreadHit) {
    CalcContext ctx;
    ctx.spreadHit = spreadHit;
    const BattlePokemon* att = MonPtr(user);
    if (!att) return ctx;
    ctx.helpingHandStacks = att->helpingHandStacks;
    const bool attPlusMinus = (att->abilityId == "plus" || att->abilityId == "minus");
    for (const SlotRef& s : ActiveSlots(false)) {
        if (s.side == user.side && s.slot != user.slot) {
            const std::string& ab = MonAt(s).abilityId;
            if (ab == "battery") ctx.allyBattery++;
            else if (ab == "powerspot") ctx.allyPowerSpot++;
            else if (ab == "steelyspirit") ctx.allySteelSpirit++;
            if (attPlusMinus && (ab == "plus" || ab == "minus")) ctx.plusMinus = true;
        }
        if (target.Valid() && s.side == target.side && s.slot != target.slot && MonAt(s).abilityId == "friendguard") {
            ctx.friendGuardSpeeds.push_back(EffectiveSpeed(data, MonAt(s), weather));
        }
    }
    return ctx;
}

bool Battle::WillMoveTeam(int side, int teamIndex) const {
    if (side < 0 || side > 1 || teamIndex < 0) return false;
    if (format == cc::Format::Singles) {
        if (teamIndex >= static_cast<int>(team[side].size())) return false;
        return team[side][teamIndex].pendingMoveThisTurn != 0;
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
            const MoveData& mv = data.Move(p->moveIds[a.moveIndex]);
            (void)GetTargetForAction(user, mv, a.targetLoc, SlotRef{-1, -1}, false, true);
            a.priorityTenths = MovePriority(data, mv, *p, terrain) * 10 + a.fractional;
        }
        a.speed = EffectiveSpeed(data, *p, weather);
    }
    SortQueue(queue);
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
        // dancersTarget: si el objetivo original es rival del bailarin y el usuario original es aliado suyo ->
        // objetivo original; si no, el usuario original.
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
        ext.speed = EffectiveSpeed(data, *dp, weather);
        MoveData copy = mv;
        ResolveQueuedMove(ext, true, nullptr, &copy, nullptr);
        if (winner < 0) {
            ApplyAfterMoveItems();
            RunUpdate();
        }
    }
}

void Battle::ResolveQueuedMove(const QueuedAction& a, bool external, const SlotRef* externalTarget, const MoveData* overrideMove, const Choice* overrideChoice) {
    (void)externalTarget;
    (void)overrideChoice;
    if (winner >= 0) return;
    int slotNow = SlotOfTeamIndex(a.side, a.teamIndex);
    if (slotNow < 0) return;
    SlotRef user{a.side, slotNow};
    BattlePokemon* up = MutableMonPtr(user);
    if (!up || up->fainted) return;
    if (!overrideMove) {
        if (a.moveIndex < 0 || a.moveIndex >= 4 || up->moveIds[a.moveIndex].empty()) return;
    }
    actionSelfSwitch = false;
    const MoveData mvPre = overrideMove ? *overrideMove : data.Move(up->moveIds[a.moveIndex]);
    SlotRef originalTarget{-1, -1};
    bool hasOrig = false;
    if (a.originalTargetTeam >= 0 && a.originalTargetSide >= 0 && a.originalTargetSide <= 1) {
        const int osl = SlotOfTeamIndex(a.originalTargetSide, a.originalTargetTeam);
        if (osl >= 0) {
            originalTarget = SlotRef{a.originalTargetSide, osl};
            hasOrig = true;
        }
    }
    // runMove: getTarget ANTES de BeforeMove (puede consumir random de objetivo si el objetivo no vale).
    SlotRef usedTarget = GetTargetForAction(user, mvPre, a.targetLoc, originalTarget, hasOrig, true);
    MoveData mv;
    int magnitudeBp = 0;
    if (!BeforeMoveChecks(user, a.moveIndex, mv, magnitudeBp, external, overrideMove)) return;
    up = MutableMonPtr(user);
    if (!up || up->fainted) return;
    BattlePokemon& att = *up;
    if (!external) {
        att.lastMoveId = mv.id;
        att.lastMoveTargetSide = usedTarget.Valid() ? usedTarget.side : -1;
        att.lastMoveTargetSlot = usedTarget.Valid() ? usedTarget.slot : -1;
        att.lastMoveTargetLoc = usedTarget.Valid() ? GetLocOf(user, usedTarget) : 0;
    }
    Event used;
    used.type = EventType::MoveUsed;
    used.side = user.side;
    used.slot = user.slot;
    used.otherSide = usedTarget.Valid() ? usedTarget.side : -1;
    used.otherSlot = usedTarget.Valid() ? usedTarget.slot : -1;
    used.targetSlot = usedTarget.Valid() ? usedTarget.slot : -1;
    used.moveId = mv.id;
    Emit(used);

    auto failNoTarget = [&]() {
        Event f;
        f.type = EventType::Failed;
        f.side = user.side;
        f.slot = user.slot;
        f.otherSide = usedTarget.Valid() ? usedTarget.side : -1;
        f.otherSlot = usedTarget.Valid() ? usedTarget.slot : -1;
        f.moveId = mv.id;
        f.text = "notarget";
        Emit(f);
    };
    SlotRef primaryTarget = usedTarget.Valid() ? usedTarget : user;
    const std::string& tt = mv.target;
    if (tt == "self" || tt == "all" || tt == "foeSide" || tt == "allySide" || tt == "allyTeam") {
        SlotRef finalTarget = (tt == "self") ? user : (usedTarget.Valid() && MonPtr(usedTarget) ? usedTarget : user);
        primaryTarget = finalTarget;
        ResolveSingleTargetBody(user, a.moveIndex, mv, magnitudeBp, usedTarget, finalTarget, external);
    } else if (tt == "allies") {
        bool smart = false;
        std::vector<SlotRef> targets = BuildMoveTargets(user, mv, user, smart, true);
        if (targets.empty()) {
            failNoTarget();
        } else if (targets.size() == 1) {
            primaryTarget = targets[0];
            ResolveSingleTargetBody(user, a.moveIndex, mv, magnitudeBp, usedTarget, targets[0], external);
        } else {
            primaryTarget = targets[0];
            ExecuteMultiStatus(user, a.moveIndex, mv, magnitudeBp, targets, true, external);
        }
    } else if (tt == "allAdjacent" || tt == "allAdjacentFoes") {
        bool smart = false;
        std::vector<SlotRef> targets = BuildMoveTargets(user, mv, usedTarget.Valid() ? usedTarget : user, smart, true);
        if (targets.empty()) {
            failNoTarget();
        } else {
            primaryTarget = targets[0];
            const bool spreadHit = targets.size() > 1 && !smart;
            if (mv.IsDamaging()) {
                if (targets.size() == 1) ResolveSingleTargetBody(user, a.moveIndex, mv, magnitudeBp, usedTarget, targets[0], external);
                else ExecuteSpreadDamage(user, a.moveIndex, mv, magnitudeBp, targets, spreadHit, smart, external);
            } else {
                if (targets.size() == 1) ResolveSingleTargetBody(user, a.moveIndex, mv, magnitudeBp, usedTarget, targets[0], external);
                else ExecuteMultiStatus(user, a.moveIndex, mv, magnitudeBp, targets, spreadHit, external);
            }
        }
    } else {
        bool smart = false;
        std::vector<SlotRef> targets = BuildMoveTargets(user, mv, usedTarget, smart, true);
        if (targets.empty()) {
            failNoTarget();
        } else {
            primaryTarget = targets[0];
            const bool spreadHit = targets.size() > 1 && !smart;
            if (mv.IsDamaging()) {
                if (targets.size() == 1) ResolveSingleTargetBody(user, a.moveIndex, mv, magnitudeBp, usedTarget, targets[0], external);
                else ExecuteSpreadDamage(user, a.moveIndex, mv, magnitudeBp, targets, spreadHit, smart, external);
            } else {
                if (targets.size() == 1) ResolveSingleTargetBody(user, a.moveIndex, mv, magnitudeBp, usedTarget, targets[0], external);
                else ExecuteMultiStatus(user, a.moveIndex, mv, magnitudeBp, targets, spreadHit, external);
            }
        }
    }
    SetEmitContext(SlotRef{-1, -1}, SlotRef{-1, -1});
    if (winner >= 0) return;
    // AfterMove (White/Mirror Herb) antes de Dancer (Showdown runMove: useMove -> AfterMove -> Dancer).
    ApplyAfterMoveItems();
    BattlePokemon* actor = MutableMonPtr(user);
    const bool did = actor && actor->moveThisTurnResult == 1;
    if (!external && did && mv.dance && actor && !actor->fainted) {
        RunDancer(user, mv, primaryTarget, true);
    }
}

void Battle::StepMulti() {
    if (pivotPending) {
        const int ps = pivotSide;
        const int psl = pivotSlot;
        if (ps < 0 || ps > 1 || psl < 0 || psl >= activePerHalf) return;
        const Choice& pc = chosen[ps][psl];
        if (pc.kind != ChoiceKind::Switch || !IsValidSwitchChoice(ps, psl, pc.index)) return;
        const int to = pc.index;
        for (int s = 0; s < 2; ++s) for (int sl = 0; sl < kMaxActive; ++sl) chosen[s][sl] = Choice{};
        pivotPending = false;
        pivotSide = -1;
        pivotSlot = 0;
        queue = pivotQueue;
        pivotQueue.clear();
        const int oldTeam = active[ps][psl];
        SwitchInSlot(ps, psl, to, true, true, false);
        queue.erase(std::remove_if(queue.begin(), queue.end(), [&](const QueuedAction& a) {
            return a.side == ps && a.teamIndex == oldTeam;
        }), queue.end());
        if (winner < 0) {
            ApplySwitchInItems();
            RunUpdate();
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
        const int slotNow = SlotOfTeamIndex(a.side, a.teamIndex);
        if (slotNow < 0) continue;
        if (a.kind == ChoiceKind::Shift) {
            if (format != cc::Format::Triples) continue;
            if (slotNow == 1) continue;
            BattlePokemon* p = MutableMonPtr(SlotRef{a.side, slotNow});
            if (!p || p->fainted) continue;
            SwapPositions(a.side, slotNow, 1, "shift");
            p = MutableMonPtr(SlotRef{a.side, 1});
            if (p) p->pendingMoveThisTurn = 0;
        } else {
            ResolveQueuedMove(a);
            const int curSlot = SlotOfTeamIndex(a.side, a.teamIndex);
            if (curSlot >= 0) {
                BattlePokemon* p = MutableMonPtr(SlotRef{a.side, curSlot});
                if (p) p->pendingMoveThisTurn = 0;
            }
        }
        if (winner < 0) RunUpdate();
        if (winner < 0 && actionSelfSwitch && actionSelfSwitchSide >= 0 && actionSelfSwitchSlot >= 0 &&
            actionSelfSwitchSlot < activePerHalf && AnyAliveBench(actionSelfSwitchSide)) {
            pivotPending = true;
            pivotSide = actionSelfSwitchSide;
            pivotSlot = actionSelfSwitchSlot;
            pivotQueue = queue;
            queue.clear();
            actionSelfSwitch = false;
            return;
        }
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
            replacementDone[s][sl] = false;
        }
        for (int sl = 0; sl < activePerHalf; ++sl) {
            BattlePokemon* p = MutableMonPtr(SlotRef{s, sl});
            if (p) {
                p->pendingMoveThisTurn = 0;
                p->moveThisTurnResult = 0;
            }
        }
    }
    actionSelfSwitch = false;
    actionSelfSwitchSide = -1;
    actionSelfSwitchSlot = 0;
    queue.clear();
    // 1) Lista de cambios voluntarios (order 103, velocidad del saliente).
    std::vector<QueuedAction> switches;
    for (int s = 0; s < 2; ++s) {
        for (int sl = 0; sl < activePerHalf; ++sl) {
            const Choice& ch = c[s][sl];
            if (ch.kind != ChoiceKind::Switch) continue;
            if (!IsValidSwitchChoice(s, sl, ch.index)) continue;
            const int idx = active[s][sl];
            QueuedAction sw;
            sw.side = s;
            sw.teamIndex = idx;          // saliente
            sw.moveIndex = ch.index;     // entrante (teamIndex estable)
            sw.kind = ChoiceKind::Switch;
            sw.order = 103;
            sw.priorityTenths = 0;
            sw.speed = EffectiveSpeed(data, team[s][idx], weather);
            sw.seq = static_cast<int>(switches.size());
            switches.push_back(sw);
        }
    }
    // 2) Construir cola de movimientos/shifts en orden resolveAction: bando 0 ranuras 0..N-1, luego bando 1.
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
                a.speed = EffectiveSpeed(data, mon, weather);
                a.seq = static_cast<int>(queue.size());
                queue.push_back(a);
            } else if (ch.kind == ChoiceKind::Move) {
                if (!IsValidMoveChoice(s, sl, ch.index, ch.targetSide, ch.targetSlot)) continue;
                const MoveData& mv = data.Move(mon.moveIds[ch.index]);
                int frac = 0;
                if (mon.itemId == "quickclaw") {
                    if (rng.Random(5) == 0) frac += 1;
                } else if (mon.itemId == "custapberry") {
                    if (mon.hp <= mon.stats[StatHp] / 4) {
                        mon.itemId.clear();
                        frac += 1;
                    }
                } else if (mon.itemId == "laggingtail" || mon.itemId == "fullincense") {
                    frac -= 1;
                }
                QueuedAction a;
                a.side = s;
                a.teamIndex = idx;
                a.kind = ChoiceKind::Move;
                a.moveIndex = ch.index;
                a.order = 200;
                a.fractional = frac;
                a.priorityTenths = MovePriority(data, mv, mon, terrain) * 10 + frac;
                a.speed = EffectiveSpeed(data, mon, weather);
                a.seq = static_cast<int>(queue.size());
                if (ch.targetSide >= 0 && ch.targetSlot >= 0 && ch.targetSide <= 1 && ch.targetSlot < activePerHalf) {
                    a.targetLoc = GetLocOf(user, SlotRef{ch.targetSide, ch.targetSlot});
                }
                // resolveAction: si targetLoc == 0 -> getRandomTarget (consume RNG).
                if (a.targetLoc == 0) {
                    const SlotRef rt = RandomTarget(s, sl, mv, true);
                    if (rt.Valid()) a.targetLoc = GetLocOf(user, rt);
                }
                if (a.targetLoc != 0) {
                    const SlotRef ot = GetAtLoc(user, a.targetLoc);
                    if (ot.Valid() && MonPtr(ot)) {
                        a.originalTargetSide = ot.side;
                        a.originalTargetTeam = active[ot.side][ot.slot];
                    }
                }
                // getActionSpeed: getTarget (puede consumir RNG de objetivo si no valida).
                (void)GetTargetForAction(user, mv, a.targetLoc, SlotRef{-1, -1}, false, true);
                queue.push_back(a);
            }
        }
    }
    // 3) commitChoices -> queue.sort (empates de velocidad con Fisher-Yates): primero switches, luego movimientos.
    SortQueue(switches);
    SortQueue(queue);
    // 4) Accion beforeTurn (order 4): si la siguiente accion es move, re-sort dinamico Gen 8/9 (updateSpeed +
    //    getActionSpeed de toda la cola + sort).
    if (switches.empty()) {
        if (!queue.empty() && queue.front().kind == ChoiceKind::Move) RecomputeAndSortQueue();
    }
    // 5) Cambios voluntarios: cada switch se resuelve con su Update de antes/despues (runSwitch inmediato).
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
    if (!switches.empty() && winner < 0 && !queue.empty() && queue.front().kind == ChoiceKind::Move) {
        RecomputeAndSortQueue();
    }
    if (winner >= 0) {
        FinishTurn();
        return;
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
            replacementDone[s][sl] = false;
        }
        for (int sl = 0; sl < activePerHalf; ++sl) {
            BattlePokemon* p = MutableMonPtr(SlotRef{s, sl});
            if (p) p->pendingMoveThisTurn = 0;
        }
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
            r.speed = EffectiveSpeed(data, team[s][r.outgoing], weather);
            r.seq = seq++;
            repls.push_back(r);
            usedIncoming.push_back(ch.index);
            ++added;
        }
    }
    // Orden de las acciones instaswitch (order 3): velocidad del saliente (fainted), empates con shuffle.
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
    // 6) Cambian todos los reemplazos (sin trampas/habilidad/semilla), en orden de velocidad del saliente.
    for (const Repl& r : repls) {
        if (winner >= 0) break;
        SwitchInSlot(r.side, r.slot, r.incoming, false, false, false);
        BattlePokemon* in = MutableMonPtr(SlotRef{r.side, r.slot});
        if (!in) continue;
        const int preSpeed = EffectiveSpeed(data, *in, weather);
        in->newlySwitched = false; // contrato CellZero: el reemplazo no cuenta como recien cambiado
        entered.push_back({SlotRef{r.side, r.slot}, r.incoming, preSpeed, static_cast<int>(entered.size())});
    }
    // 7) Orden de entrada (habilidades/trampas): velocidad del entrante con shuffle en empates.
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
    for (const Entered& e : entered) {
        if (winner >= 0) break;
        ApplyEntryHazards(e.slot);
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


void Battle::ExecuteMultiStatus(SlotRef user, int idx, MoveData mv, int magnitudeBp, std::vector<SlotRef> targets, bool spreadHit, bool external) {
    (void)idx;
    (void)magnitudeBp;
    (void)spreadHit;
    (void)external;
    if (winner >= 0) return;
    BattlePokemon* up = MutableMonPtr(user);
    if (!up || up->fainted) return;
    BattlePokemon& att = *up;
    const int side = user.side;
    const int slot = user.slot;
    if (mv.id == "steelroller" && terrain == Terrain::None) {
        Event e;
        e.type = EventType::Failed;
        e.side = side;
        e.slot = slot;
        e.moveId = mv.id;
        e.text = "noterrain";
        Emit(e);
        return;
    }
    if (mv.id == "auroraveil" && weather != Weather::Snow && weather != Weather::Hail) {
        Event e;
        e.type = EventType::Failed;
        e.side = side;
        e.slot = slot;
        e.moveId = mv.id;
        e.text = "weather";
        Emit(e);
        return;
    }
    std::vector<SlotRef> survivors;
    bool blunderUsed = false;
    for (const SlotRef& tslot : targets) {
        BattlePokemon* tp = MutableMonPtr(tslot);
        if (!tp || tp->fainted) continue;
        BattlePokemon& def = *tp;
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
            e.text = def.itemId == "safetygoggles" ? "itemimmune" : (def.abilityId == "overcoat" ? "overcoat" : "typeimmune");
            Emit(e);
            continue;
        }
        const bool ignoresTypeImm = IgnoresTypeImmunity(mv);
        bool typeImmune = false;
        if (!ignoresTypeImm) {
            if (mv.type == "ground") {
                bool grounded;
                if (def.itemId == "ironball") grounded = true;
                else if (def.abilityId == "levitate") grounded = false;
                else if (SpeciesHasType(data, def, "flying") && def.itemId != "ringtarget") grounded = false;
                else if (def.itemId == "airballoon") grounded = false;
                else grounded = true;
                typeImmune = !grounded;
            } else {
                typeImmune = TypeEffectiveness(data, mv.type, data.Species(def.speciesId).types) <= 0.0 &&
                             def.itemId != "ringtarget";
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
            accBase = ModifyAccuracyChain(data, att, def, mv.category == "Physical", accBase, weather,
                                          WillMoveAt(tslot) && !def.fainted);
            bool alwaysHit = (mv.id == "toxic" && SpeciesHasType(data, att, "poison"));
            if (!alwaysHit) {
                int acc = AccuracyAfterStages(accBase, att.boosts[StatAccuracy], def.boosts[StatEvasion], mv.ignoreEvasion);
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
                    if (att.itemId == "blunderpolicy" && !blunderUsed) {
                        blunderUsed = true;
                        att.itemId.clear();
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
                    const int amount = RoundRatio(static_cast<long long>(tp2->stats[StatHp]) * mv.healNum, mv.healDen);
                    const int before = tp2->hp;
                    tp2->hp += amount;
                    if (tp2->hp > tp2->stats[StatHp]) tp2->hp = tp2->stats[StatHp];
                    Event e;
                    e.type = EventType::Heal;
                    e.side = tslot.side;
                    e.slot = tslot.slot;
                    e.value = tp2->hp - before;
                    e.moveId = mv.id;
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
                e.value = tp2->hp - before;
                e.moveId = mv.id;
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
                if (tp2 && tp2->abilityId != "innerfocus") tp2->flinch = true;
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
                    if (ApplyStatus(tslot, st, false, user, false)) anySuccess = true;
                }
            }
        }
    }
    up = MutableMonPtr(user);
    if (up) {
        if (anySuccess) {
            up->moveThisTurnResult = 1;
            if (up->itemId == "throatspray" && mv.sound && !up->fainted) {
                ConsumeUseItem(user, "throatspray", data.items.at("throatspray").boosts);
            }
        } else {
            Event f;
            f.type = EventType::Failed;
            f.side = side;
            f.slot = slot;
            f.moveId = mv.id;
            f.text = "noeffect";
            Emit(f);
        }
    }
}

void Battle::ExecuteSpreadDamage(SlotRef user, int idx, MoveData mv, int magnitudeBp, std::vector<SlotRef> targets, bool spreadHit, bool smartTargetActive, bool external) {
    (void)external;
    if (winner >= 0) return;
    BattlePokemon* up = MutableMonPtr(user);
    if (!up || up->fainted) return;
    BattlePokemon& att = *up;
    const int side = user.side;
    const int slot = user.slot;
    if (mv.id == "steelroller" && terrain == Terrain::None) {
        Event e;
        e.type = EventType::Failed;
        e.side = side;
        e.slot = slot;
        e.moveId = mv.id;
        e.text = "noterrain";
        Emit(e);
        return;
    }
    if (mv.id == "auroraveil" && weather != Weather::Snow && weather != Weather::Hail) {
        Event e;
        e.type = EventType::Failed;
        e.side = side;
        e.slot = slot;
        e.moveId = mv.id;
        e.text = "weather";
        Emit(e);
        return;
    }
    const bool smart = smartTargetActive && IsSmartTargetMove(mv) && targets.size() > 1;
    std::vector<SlotRef> survivors;
    bool blunderUsed = false;
    bool accuracyTrueMicleDone = false;
    for (const SlotRef& tslot : targets) {
        BattlePokemon* tp = MutableMonPtr(tslot);
        if (!tp || tp->fainted) continue;
        BattlePokemon& def = *tp;
        // Psychic Terrain (onTryHitPriority 4) antes de habilidades onTryHit / inmunidad de tipo / precision.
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
        bool immune = false;
        bool suppressFailedEvent = false;
        if (tslot.side == side && tslot != user && def.abilityId == "telepathy") {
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
        const std::string& ab = def.abilityId;
        if (!immune && tslot != user && !ab.empty()) {
            if (ab == "bulletproof" && mv.bullet) {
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
            if (!immune && ab == "wonderguard" && mv.id != "struggle") {
                if (!(TypeEffectiveness(data, mv.type, data.Species(def.speciesId).types) > 1.0)) immune = true;
            }
        }
        if (immune) {
            if (healQuarter) {
                int amount = def.stats[StatHp] / 4;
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
            e.text = def.itemId == "safetygoggles" ? "itemimmune" : (def.abilityId == "overcoat" ? "overcoat" : "typeimmune");
            Emit(e);
            continue;
        }
        const bool ignoresTypeImm = IgnoresTypeImmunity(mv);
        bool typeImmune = false;
        if (!ignoresTypeImm) {
            if (mv.type == "ground") {
                bool grounded;
                if (def.itemId == "ironball") grounded = true;
                else if (def.abilityId == "levitate") grounded = false;
                else if (SpeciesHasType(data, def, "flying") && def.itemId != "ringtarget") grounded = false;
                else if (def.itemId == "airballoon") grounded = false;
                else grounded = true;
                typeImmune = !grounded;
            } else {
                typeImmune = TypeEffectiveness(data, mv.type, data.Species(def.speciesId).types) <= 0.0 &&
                             def.itemId != "ringtarget";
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
        const Weather targetWeather = EffectiveWeatherFor(weather, def);
        if (mv.id == "thunder" || mv.id == "hurricane") {
            if (targetWeather == Weather::Rain) hasAcc = false;
            else if (targetWeather == Weather::Sun) { hasAcc = true; accBase = 50; }
        } else if (mv.id == "blizzard" && (weather == Weather::Snow || weather == Weather::Hail)) {
            hasAcc = false;
        }
        const bool ohkoMove = IsOhkoMove(mv.id);
        if (hasAcc) {
            accBase = ModifyAccuracyChain(data, att, def, mv.category == "Physical", accBase, weather,
                                          WillMoveAt(tslot) && !def.fainted);
            const bool alwaysHit = (mv.id == "toxic" && SpeciesHasType(data, att, "poison"));
            if (!alwaysHit) {
                int acc = AccuracyAfterStages(accBase, att.boosts[StatAccuracy], def.boosts[StatEvasion], mv.ignoreEvasion);
                if (!ohkoMove && att.micleBerry) {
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
                    if (!ohkoMove && att.itemId == "blunderpolicy" && !blunderUsed) {
                        blunderUsed = true;
                        att.itemId.clear();
                        std::map<std::string, int> b;
                        b["spe"] = 2;
                        ApplyBoosts(user, b, "blunderpolicy", user);
                    }
                    continue;
                }
            }
        } else if (!ohkoMove && att.micleBerry && !accuracyTrueMicleDone) {
            accuracyTrueMicleDone = true;
            att.micleBerry = false;
            att.micleBerryTurns = 0;
        }
        survivors.push_back(tslot);
    }
    if (survivors.empty()) return;
    if (const char* gt = GemItemType(att.itemId); gt != nullptr && mv.type == gt) {
        bool anyFoe = false;
        for (const SlotRef& s : survivors) if (s.side != side) anyFoe = true;
        if (anyFoe) {
            att.itemId.clear();
            att.gemActive = true;
        }
    }
    int hits = 1;
    if (mv.multihitMax > 1) {
        if (att.abilityId == "skilllink") {
            hits = mv.multihitMax;
        } else if (mv.multihitMin == mv.multihitMax) {
            hits = mv.multihitMin;
        } else if (mv.multihitMin == 2 && mv.multihitMax == 5) {
            const int r = rng.Random(20);
            hits = r < 7 ? 2 : (r < 14 ? 3 : (r < 17 ? 4 : 5));
            if (hits < 4 && att.itemId == "loadeddice") hits = 5 - rng.Random(2);
        } else {
            hits = rng.Random(mv.multihitMin, mv.multihitMax + 1);
        }
    }
    if (hits == 10 && att.itemId == "loadeddice") hits -= rng.Random(7);
    const bool smartSplit = smart && survivors.size() > 1;
    std::vector<SecondaryData> secs;
    if (!mv.secondaries.empty()) secs = mv.secondaries;
    else if (mv.secondary.present) secs.push_back(mv.secondary);
    if (att.itemId == "kingsrock" || att.itemId == "razorfang") {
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
    struct HitRoll {
        SlotRef target;
        bool crit = false;
        int roll = 0;
        int bp = 0;
        double eff = 1.0;
        int dmg = 0;
        int actual = 0;
    };
    std::vector<HitRoll> allRolls;
    int totalActual = 0;
    int hitsDone = 0;
    bool selfDropDone = false;
    bool attackerVarianceDone = false;
    for (int h = 0; h < hits; ++h) {
        up = MutableMonPtr(user);
        if (!up || up->fainted) break;
        att = *up;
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
            const int bp = EffectiveBasePower(data, att, def, mv, mctx, weather, terrain);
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
                int critRatio = mv.critRatio + CritItemBonus(att) + (att.focusEnergy ? 2 : 0);
                if (att.abilityId == "superluck") critRatio += 1;
                if (att.abilityId == "merciless" &&
                    (def.status == Status::Poison || def.status == Status::BadlyPoisoned)) critRatio = 5;
                if (critRatio < 0) critRatio = 0;
                if (critRatio > 4) critRatio = 4;
                if (critRatio > 0) {
                    static const int critMult[5] = {0, 24, 8, 2, 1};
                    crit = (rng.Random(critMult[critRatio]) < 1);
                }
            }
            if (crit && (def.abilityId == "battlearmor" || def.abilityId == "shellarmor")) crit = false;
            const int roll = rng.Random(16);
            FieldMods field;
            field.terrain = terrain;
            field.reflect = sides[tslot.side].reflectTurns > 0;
            field.lightScreen = sides[tslot.side].lightScreenTurns > 0;
            field.auroraVeil = sides[tslot.side].auroraVeilTurns > 0;
            CalcContext cctx = BuildCalcContext(user, tslot, spreadHit);
            const int dmg = CalcDamageImpl(data, att, def, mv, crit, roll, bp, weather, field, true, cctx);
            hr.crit = crit;
            hr.roll = roll;
            hr.bp = bp;
            hr.eff = TypeEffectiveness(data, mv.type, data.Species(def.speciesId).types);
            hr.dmg = dmg;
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
            att = *up;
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
            int dmg = hr.dmg;
            if (def.itemId == "focussash" && def.hp >= def.stats[StatHp] && dmg >= def.hp) {
                dmg = def.hp - 1;
                def.itemId.clear();
            }
            if (def.itemId == "focusband") {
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
            if (side != hr.target.side) def.hitByFoeThisTurn = true;
            att.moveThisTurnResult = 1;
            if (def.hp > 0 && hr.eff > 1.0 && def.itemId == "enigmaberry") {
                def.itemId.clear();
                int eh = def.stats[StatHp] / 4;
                if (eh < 1) eh = 1;
                HealMon(hr.target, eh, "enigmaberry");
            }
            if (def.itemId == "stickybarb" && att.itemId.empty() && !att.fainted && mv.contact &&
                !(att.itemId == "punchingglove" && mv.punch)) {
                def.itemId.clear();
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
                def.fainted = true;
                Event f;
                f.type = EventType::Faint;
                f.side = hr.target.side;
                f.slot = hr.target.slot;
                Emit(f);
            }
        }
        if (winner >= 0) break;
        for (const HitRoll& hr : rolls) allRolls.push_back(hr);
        // selfDrops de Showdown (move.self.boosts): una sola vez por uso, tras dañar; Random(100) siempre.
        if (!mv.selfBoosts.empty() && !selfDropDone && anyApplied) {
            selfDropDone = true;
            const int selfRoll = rng.Random(100);
            if (mv.selfChance < 0 || selfRoll < mv.selfChance) {
                up = MutableMonPtr(user);
                if (up && !up->fainted) ApplyBoosts(user, mv.selfBoosts, mv.id, user);
            }
        }
        // secondaries: por objetivo en orden; se tira Random(100) aunque el objetivo haya caido; el self si aplica.
        for (HitRoll& hr : rolls) {
            for (const SecondaryData& sec : secs) {
                BattlePokemon* tp = MutableMonPtr(hr.target);
                if (!tp) continue;
                if (tp->itemId == "covertcloak" && !sec.hasSelf) continue;
                const int sroll = rng.Random(100);
                if (sroll >= sec.chance) continue;
                BattlePokemon* tp2 = MutableMonPtr(hr.target);
                if (!tp2) continue;
                if (!sec.status.empty() && tp2->hp > 0) {
                    const Status st = StatusFromCode(sec.status);
                    if (st != Status::None) ApplyStatus(hr.target, st, false, user, true);
                }
                if (tp2->hp > 0) {
                    if (sec.volatileStatus == "flinch") {
                        if (tp2->abilityId != "innerfocus") tp2->flinch = true;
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
        // DamagingHit de Showdown por objetivo (Casco Dentado, Weakness Policy, bulbos, Jaboca/Rowap, Globo).
        for (HitRoll& hr : rolls) {
            BattlePokemon* tp = MutableMonPtr(hr.target);
            if (!tp) continue;
            BattlePokemon& def = *tp;
            up = MutableMonPtr(user);
            if (!up) break;
            BattlePokemon& attNow = *up;
            const bool realContact = mv.contact && attNow.itemId != "protectivepads" &&
                                     !(attNow.itemId == "punchingglove" && mv.punch);
            if (def.itemId == "rockyhelmet" && realContact && !attNow.fainted && attNow.abilityId != "magicguard") {
                int rh = attNow.stats[StatHp] / 6;
                if (rh < 1) rh = 1;
                if (attNow.itemId == "focusband") rng.Random(10);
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
                    attNow.fainted = true;
                    Event f;
                    f.type = EventType::Faint;
                    f.side = side;
                    f.slot = slot;
                    Emit(f);
                }
            }
            if (def.hp > 0 && def.abilityId == "thermalexchange" && mv.type == "fire") {
                std::map<std::string, int> b;
                b["atk"] = 1;
                ApplyBoosts(hr.target, b, mv.id, user);
            }
            if (def.hp > 0 && hr.eff > 1.0 && def.itemId == "weaknesspolicy") {
                ConsumeUseItem(hr.target, "weaknesspolicy", data.items.at("weaknesspolicy").boosts);
            }
            if (def.hp > 0) {
                if (def.itemId == "absorbbulb" && mv.type == "water") ConsumeUseItem(hr.target, "absorbbulb", data.items.at("absorbbulb").boosts);
                else if (def.itemId == "luminousmoss" && mv.type == "water") ConsumeUseItem(hr.target, "luminousmoss", data.items.at("luminousmoss").boosts);
                else if (def.itemId == "cellbattery" && mv.type == "electric") ConsumeUseItem(hr.target, "cellbattery", data.items.at("cellbattery").boosts);
                else if (def.itemId == "snowball" && mv.type == "ice") ConsumeUseItem(hr.target, "snowball", data.items.at("snowball").boosts);
            }
            const bool jab = mv.category == "Physical" && def.itemId == "jabocaberry";
            const bool row = mv.category == "Special" && def.itemId == "rowapberry";
            if ((jab || row) && attNow.hp > 0 && attNow.abilityId != "magicguard") {
                def.itemId.clear();
                int bd = attNow.stats[StatHp] / 8;
                if (bd < 1) bd = 1;
                if (attNow.itemId == "focusband") rng.Random(10);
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
                    attNow.fainted = true;
                    Event f;
                    f.type = EventType::Faint;
                    f.side = side;
                    f.slot = slot;
                    Emit(f);
                }
            }
            if (def.itemId == "airballoon") def.itemId.clear();
        }
        if (winner < 0) RunUpdate();
        bool allDead = true;
        for (HitRoll& hr : rolls) {
            BattlePokemon* tp = MutableMonPtr(hr.target);
            if (tp && !tp->fainted) allDead = false;
        }
        up = MutableMonPtr(user);
        if (allDead || !up || up->fainted) break;
        (void)attackerVarianceDone;
    }
    up = MutableMonPtr(user);
    if (!up) {
        CheckWinner();
        return;
    }
    BattlePokemon& attEnd = *up;
    if (hitsDone > 0) {
        if (mv.id == "rapidspin" && !attEnd.fainted) RemoveAllHazards(side, mv.id);
        if (mv.id == "steelroller") ClearTerrain(mv.id);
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
    if (hitsDone > 0 && !attEnd.fainted && anyTargetAlive && !mv.selfBoostBoosts.empty()) {
        ApplyBoosts(user, mv.selfBoostBoosts, mv.id, user);
    }
    // Drenaje por objetivo (Showdown spreadDamage drena por cada objetivo dañado).
    if (winner < 0 && !attEnd.fainted && mv.drainNum > 0) {
        for (const HitRoll& hr : allRolls) {
            if (hr.actual <= 0) continue;
            int heal = RoundRatio(static_cast<long long>(hr.actual) * mv.drainNum, mv.drainDen);
            if (heal <= 0) heal = 1;
            if (attEnd.itemId == "bigroot") heal = ModifyDamage(heal, 5324);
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
    if (winner < 0 && !attEnd.fainted && mv.recoilNum > 0 && attEnd.abilityId != "rockhead" && attEnd.abilityId != "magicguard") {
        int recoil = RoundRatio(static_cast<long long>(totalActual) * mv.recoilNum, mv.recoilDen);
        if (recoil < 1) recoil = 1;
        if (attEnd.itemId == "focusband") rng.Random(10);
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
            attEnd.fainted = true;
            Event f;
            f.type = EventType::Faint;
            f.side = side;
            f.slot = slot;
            Emit(f);
        }
    }
    if (winner < 0 && !attEnd.fainted) RunUpdate();
    if (winner < 0 && !attEnd.fainted) {
        for (const SlotRef& tslot : survivors) {
            BattlePokemon* tp = MutableMonPtr(tslot);
            if (!tp || tp->fainted || tp->hp <= 0) continue;
            if (tp->itemId == "keeberry" && mv.category == "Physical") {
                if (mv.id == "present" && mv.healNum > 0) continue;
                tp->itemId.clear();
                std::map<std::string, int> b;
                b["def"] = 1;
                ApplyBoosts(tslot, b, "keeberry", tslot);
            } else if (tp->itemId == "marangaberry" && mv.category == "Special") {
                tp->itemId.clear();
                std::map<std::string, int> b;
                b["spd"] = 1;
                ApplyBoosts(tslot, b, "marangaberry", tslot);
            }
        }
    }
    if (winner < 0 && hitsDone > 0 && !attEnd.fainted && attEnd.itemId == "shellbell" && totalActual > 0) {
        int heal = totalActual / 8;
        if (heal < 1) heal = 1;
        HealMon(user, heal, "shellbell");
    }
    if (winner < 0 && hitsDone > 0 && !attEnd.fainted && attEnd.itemId == "throatspray" && mv.sound) {
        ConsumeUseItem(user, "throatspray", data.items.at("throatspray").boosts);
    }
    if (hitsDone > 0 && !attEnd.fainted && attEnd.itemId == "lifeorb" && attEnd.abilityId != "magicguard") {
        int lo = attEnd.stats[StatHp] / 10;
        if (lo < 1) lo = 1;
        attEnd.hp -= lo;
        if (attEnd.hp < 0) attEnd.hp = 0;
        Event d;
        d.type = EventType::Damage;
        d.side = side;
        d.slot = slot;
        d.value = lo;
        d.text = "lifeorb";
        Emit(d);
        attEnd.hurtThisTurn = true;
        if (attEnd.hp == 0) {
            attEnd.fainted = true;
            Event f;
            f.type = EventType::Faint;
            f.side = side;
            f.slot = slot;
            Emit(f);
        } else if (winner < 0) {
            RunUpdate();
        }
    }
    CheckWinner();
}


} // namespace cc
