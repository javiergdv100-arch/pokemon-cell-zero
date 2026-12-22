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
}

} // namespace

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
    ClearSwitchVolatiles(p); // M1l-a: subHp/protectKind/stall/lastMoveId/activeTurns y placeholders M1l-b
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
                   bool consumeItems) {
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

// M1l-a: escudos de la familia Protect/Endure que usa el motor (mismos ids que volatileStatus de Showdown).
bool IsShieldKind(const std::string& kind) {
    return kind == "protect" || kind == "banefulbunker" || kind == "kingsshield" || kind == "spikyshield" ||
           kind == "obstruct" || kind == "burningbulwark" || kind == "silktrap" || kind == "endure";
}

// Escudos que bloquean tambien movimientos de estado (Protect/Detect, Baneful Bunker, Spiky Shield, Max Guard).
bool ShieldBlocksStatus(const std::string& kind) {
    return kind == "protect" || kind == "banefulbunker" || kind == "spikyshield" || kind == "maxguard";
}

// checkMoveBypassesProtect de Showdown: (categoria != Status || el escudo bloquea estados) && flags.protect.
// Endure no bloquea movimientos. Feint y demas breaksProtect no tienen flags.protect (pasan y rompen).
bool ShieldBlocksMove(const std::string& kind, const MoveData& mv) {
    if (kind.empty() || kind == "endure") return false;
    if (!mv.protectFlag) return false;
    if (mv.category == "Status" && !ShieldBlocksStatus(kind)) return false;
    return true;
}

// Movimientos con onPrepareHit de stall modelados (familia Protect/Detect/escudos + Endure). Max Guard y Mat Block
// (L3/M1k) no se modelan aunque los datos traigan stallingMove.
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
        // Showdown: los activos iniciales entran con activeTurns = 1 (no 0 como un cambio durante el turno).
        if (!team[s][active[s]].fainted) team[s][active[s]].activeTurns = 1;
        chosen[s] = Choice{};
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
    pivotPending = false;
    pivotSide = -1;
    pivotRemaining.clear();
    // Habilidades de entrada (clima, terreno e Intimidate) en los iniciales, en orden de velocidad (como runSwitch de
    // Showdown): con dos climas/terrenos de lider el mas lento sustituye al mas rapido. SetTerrain dispara
    // TerrainChange y consume las semillas de los activos que coincidan.
    int order[2] = {0, 1};
    if (EffectiveSpeed(data, Get(1), weather) > EffectiveSpeed(data, Get(0), weather)) std::swap(order[0], order[1]);
    for (int s : order) ApplyEntryAbility(s);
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

// M1l-b: atrapado por trampa parcial: volatil partiallytrapped, fuente activa/viva con activeTurns>0 y objetivo no
// inmune (Fantasma es inmune a trapped por TypeChart). Run Away no evita el atrapamiento (fiel a Showdown).
bool Battle::IsTrapped(int side) const {
    if (side < 0 || side > 1 || team[side].empty()) return false;
    const BattlePokemon& p = team[side][active[side]];
    if (p.fainted || p.partialTrapTurns <= 0) return false;
    const int ss = p.partialTrapSourceSide;
    const int st = p.partialTrapSourceTeam;
    if (ss < 0 || ss > 1 || st < 0 || st >= static_cast<int>(team[ss].size())) return false;
    const BattlePokemon& src = team[ss][st];
    if (active[ss] != st || src.fainted || src.hp <= 0 || src.activeTurns <= 0) return false;
    if (SpeciesHasType(data, p, "ghost")) return false;
    return true;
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

bool Battle::IsValidSwitchChoice(int side, int teamIndex) const {
    if (side < 0 || side > 1 || team[side].empty()) return false;
    if (teamIndex < 0 || teamIndex >= static_cast<int>(team[side].size())) return false;
    if (teamIndex == active[side]) return false;
    // M1l-b: un activo vivo atrapado no puede hacer cambio voluntario (Showdown chooseSwitch solo lo impide en
    // requestState "move"; los cambios forzados por pivote o reemplazo no pasan por aqui con pivotPending).
    if (!pivotPending && IsTrapped(side)) return false;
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
    if (pivotPending) {
        // Mientras hay un pivote pendiente SOLO vale un cambio (ChooseSwitch) valido del bando que pivota;
        // un ChooseMove no es un indice de equipo (evita reintroducir al mismo activo o salirse del vector).
        return pivotSide >= 0 && pivotSide <= 1 && chosen[pivotSide].kind == ChoiceKind::Switch &&
               IsValidSwitchChoice(pivotSide, chosen[pivotSide].index);
    }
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
        ClearSwitchVolatiles(out); // M1l-a: el sustituto, escudos, stall y lastMove se pierden al salir (sin eventos)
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
    in.focusEnergy = false;
    in.gemActive = false;
    in.micleBerry = false;
    in.micleBerryTurns = 0;
    in.mirrorHerbReady = false;
    for (int i = 0; i < BoostCount; ++i) in.mirrorHerbBoosts[i] = 0;
    in.metronomeLastMove.clear();
    in.metronomeCount = 0;
    in.choiceLockSlot = -1; // el bloqueo de Choice es volatil y se pierde al cambiar
    ClearSwitchVolatiles(in); // el que entra no hereda sustituto/escudos/stall/lastMove (solo Baton Pass/Shed Tail L2)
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
    // Trampas de entrada del lado (antes que la habilidad de entrada; si debilitan no hay habilidad).
    if (runHazards) ApplyEntryHazards(side);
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

// Habilidad de entrada al activo del bando: clima (Drizzle/Drought/Sand Stream/Snow Warning), terreno (Surge),
// habilidades L1 de entrada (Intrepid Sword, Dauntless Shield, Supersweet Syrup) e Intimidate.
void Battle::ApplyEntryAbility(int side) {
    BattlePokemon& p = team[side][active[side]];
    if (p.fainted) return;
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
        ApplyBoosts(side, b, "", side);
    }
    if (p.abilityId == "dauntlessshield" && !p.shieldBoostUsed) {
        p.shieldBoostUsed = true;
        std::map<std::string, int> b;
        b["def"] = 1;
        ApplyBoosts(side, b, "", side);
    }
    if (p.abilityId == "supersweetsyrup" && !p.syrupUsed) {
        p.syrupUsed = true;
        const int foe = 1 - side;
        BattlePokemon& target = team[foe][active[foe]];
        if (!target.fainted) {
            std::map<std::string, int> b;
            b["evasion"] = -1;
            ApplyBoosts(foe, b, "", side);
        }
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
int Battle::IndirectDamage(int side, int amount, const std::string& source) {
    BattlePokemon& p = team[side][active[side]];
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

int Battle::ResidualConditionDamage(int side, int amount, const std::string& source, const std::string& moveId,
                                    int otherSide) {
    BattlePokemon& p = team[side][active[side]];
    if (p.fainted || amount <= 0 || p.abilityId == "magicguard") return 0;
    if (p.itemId == "focusband") rng.Random(10);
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
    // Utility Umbrella: el clima efectivo del portador ignora sol y lluvia (Dry Skin, Rain Dish, Solar Power).
    const Weather effWeather = EffectiveWeatherFor(weather, p);
    if (ab == "dryskin") {
        if (effWeather == Weather::Rain) {
            int amt = maxHp / 8;
            if (amt < 1) amt = 1;
            HealMon(side, amt, "dryskin");
        } else if (effWeather == Weather::Sun) {
            int dmg = maxHp / 8;
            if (dmg < 1) dmg = 1;
            IndirectDamage(side, dmg, "dryskin");
        }
    } else if (ab == "raindish") {
        if (effWeather == Weather::Rain) {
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
        if (effWeather == Weather::Sun) {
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

void Battle::ApplyEntryHazards(int side) {
    BattlePokemon& p = team[side][active[side]];
    if (p.fainted) return;
    const bool boots = (p.itemId == "heavydutyboots");
    const bool grounded = IsGrounded(p);
    const std::vector<std::string> order = sides[side].order; // copia: Toxic Spikes puede absorberse
    for (const std::string& cond : order) {
        if (p.fainted) break;
        if (cond == "stealthrock") {
            if (boots) continue;
            // runEffectiveness(Rock): +1 por tipo debil, -1 por tipo que resiste; clamp -6..6; dano = maxPS * 2^mod / 8
            int typeMod = 0;
            const SpeciesData& sp = data.Species(p.speciesId);
            for (const std::string& dt : sp.types) {
                const TypeData& td = data.Type(dt);
                auto it = td.damageTaken.find("rock");
                const double m = (it != td.damageTaken.end()) ? it->second : 1.0;
                if (m > 1.0) typeMod += 1;
                else if (m < 1.0) typeMod -= 1; // resistencia o inmunidad (Roca no tiene inmunidades)
            }
            if (typeMod > 6) typeMod = 6;
            if (typeMod < -6) typeMod = -6;
            const long long maxHp = p.stats[StatHp];
            const long long num = typeMod >= 0 ? (maxHp << typeMod) : maxHp;
            const long long den = typeMod >= 0 ? 8LL : (8LL << (-typeMod));
            int dmg = static_cast<int>(num / den);
            if (dmg < 1) dmg = 1;
            IndirectDamage(side, dmg, "stealthrock");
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
            if (SpeciesHasType(data, p, "poison")) {
                // Un Veneno no volador absorbe las Toxic Spikes (tambien con Botas Ligeras).
                RemoveSideCondition(side, "toxicspikes", "");
            } else if (SpeciesHasType(data, p, "steel") || boots) {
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

bool Battle::ApplyStatus(int targetSide, Status st, bool quiet) {
    BattlePokemon& p = team[targetSide][active[targetSide]];
    if (p.fainted || st == Status::None) return false;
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
    std::map<int, int> cappedDelta; // delta efectivo tras tope +-6 y TryBoost (Clear Amulet)
    for (const auto& kv : boosts) {
        const int si = StatIndexFromName(kv.first);
        if (si <= StatHp || si >= BoostCount) continue;
        int delta = kv.second;
        // Clear Amulet: bloquea bajadas infligidas por otro (source != target, incluido Sticky Web/Intimidate).
        if (t.itemId == "clearamulet" && sourceSide != targetSide && delta < 0) {
            cappedDelta[si] = 0;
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
    // AfterBoost (Showdown boost()): Adrenaline Orb del objetivo y Mirror Herb del rival.
    if (t.itemId == "adrenalineorb" && !t.fainted && t.hp > 0) {
        auto itAtk = cappedDelta.find(StatAtk);
        const int atkDelta = itAtk == cappedDelta.end() ? 0 : itAtk->second;
        // JS: boost.atk === 0 solo si la clave existe con 0; si no existe (undefined) no bloquea; aqui solo
        // Intimidate trae atk, que siempre existe.
        const bool atkPresent = itAtk != cappedDelta.end();
        if (moveId == "intimidate" && (!atkPresent || atkDelta != 0) && t.boosts[StatSpe] != 6) {
            t.itemId.clear();
            std::map<std::string, int> b;
            b["spe"] = 1;
            ApplyBoosts(targetSide, b, "adrenalineorb", targetSide);
        }
    }
    if (moveId != "mirrorherb") {
        const int foeSide = 1 - targetSide;
        BattlePokemon& mir = team[foeSide][active[foeSide]];
        if (mir.itemId == "mirrorherb" && !mir.fainted && mir.hp > 0) {
            bool any = false;
            for (int si = StatAtk; si < BoostCount; ++si) {
                auto it = cappedDelta.find(si);
                if (it != cappedDelta.end() && it->second > 0) {
                    mir.mirrorHerbBoosts[si] += it->second;
                    mir.mirrorHerbReady = true;
                    any = true;
                }
            }
            (void)any;
        }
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
        if (mv.recoilNum > 0 && att.abilityId != "rockhead" && att.abilityId != "magicguard") {
            int recoil = RoundRatio(static_cast<long long>(capped) * mv.recoilNum, mv.recoilDen);
            if (recoil < 1) recoil = 1;
            if (att.itemId == "focusband") rng.Random(10); // retroceso: misma tirada que el retroceso normal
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
                att.fainted = true;
                Event f;
                f.type = EventType::Faint;
                f.side = attackerSide;
                Emit(f);
                CheckWinner();
            } else {
                RunUpdate();
            }
        }
        if (mv.drainNum > 0 && !att.fainted) {
            const long long num = static_cast<long long>(capped) * mv.drainNum;
            int heal = static_cast<int>((num + mv.drainDen - 1) / mv.drainDen); // Math.ceil
            if (heal <= 0) heal = 1; // heal de Showdown: minimo 1 si hay dano real
            if (att.itemId == "bigroot") heal = ModifyDamage(heal, 5324); // Big Root como en el drenaje normal
            if (heal > 0) {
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
    if (!att.fainted && (mv.id == "rapidspin" || mv.id == "mortalspin")) {
        RunSpinCleanup(attackerSide, mv.id);
    }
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

// Vidasfera (AfterMoveSecondarySelf): retroceso de 1/10 tras un movimiento con exito; Magic Guard lo bloquea.
void Battle::ApplyLifeOrbRecoil(int side) {
    BattlePokemon& att = team[side][active[side]];
    if (att.fainted || att.itemId != "lifeorb" || att.abilityId == "magicguard") return;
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

// eachEvent("Update") de Showdown: recorre ambos activos por velocidad (mas rapido primero) y ejecuta sus
// handlers de objeto (bayas de stats/curacion/estado, Leppa). Sustituye al antiguo TrySitrus.
void Battle::RunUpdate() {
    if (winner >= 0) return;
    int ord[2] = {0, 1};
    const int sp0 = team[0][active[0]].fainted ? -1 : EffectiveSpeed(data, team[0][active[0]], weather);
    const int sp1 = team[1][active[1]].fainted ? -1 : EffectiveSpeed(data, team[1][active[1]], weather);
    if (sp1 > sp0) std::swap(ord[0], ord[1]);
    for (int k = 0; k < 2; ++k) {
        const int s = ord[k];
        BattlePokemon& p = team[s][active[s]];
        if (p.fainted || p.hp <= 0) continue;
        // onUpdate de habilidades (subOrden Ability 7) antes que los objetos (Item 8) del mismo Pokemon:
        // Pastel Veil cura psn/tox; Water Bubble y Thermal Exchange curan quemadura (text = id de habilidad).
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
                e.side = s;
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
                // Confusion por naturaleza en gen9 (Showdown 0.11.11): solo si la naturaleza baja la stat asociada.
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
                sc.side = s;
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
            if (zeroSlot >= 0) {
                p.itemId.clear();
                const int maxpp = data.Move(p.moveIds[zeroSlot]).pp;
                p.pp[zeroSlot] = std::min(p.pp[zeroSlot] + 10, maxpp);
            }
        }
    }
}

bool Battle::ApplyWhiteHerb(int side) {
    BattlePokemon& p = team[side][active[side]];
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
    if (p.fainted || p.itemId != "mirrorherb" || !p.mirrorHerbReady) return false;
    std::map<std::string, int> b;
    for (int i = StatAtk; i < BoostCount; ++i) {
        if (p.mirrorHerbBoosts[i] != 0) b[StatName(i)] = p.mirrorHerbBoosts[i];
    }
    p.itemId.clear();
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
    const int sp0 = team[0][active[0]].fainted ? -1 : EffectiveSpeed(data, team[0][active[0]], weather);
    const int sp1 = team[1][active[1]].fainted ? -1 : EffectiveSpeed(data, team[1][active[1]], weather);
    if (sp1 > sp0) std::swap(ord[0], ord[1]);
    for (int k = 0; k < 2; ++k) ApplyWhiteHerb(ord[k]);
    for (int k = 0; k < 2; ++k) ApplyMirrorHerb(ord[k]);
}

// onAnyAfterMove: se dispara tras cualquier movimiento (exito o fallo) de cualquiera de los activos.
void Battle::ApplyAfterMoveItems() {
    if (winner >= 0) return;
    int ord[2] = {0, 1};
    const int sp0 = team[0][active[0]].fainted ? -1 : EffectiveSpeed(data, team[0][active[0]], weather);
    const int sp1 = team[1][active[1]].fainted ? -1 : EffectiveSpeed(data, team[1][active[1]], weather);
    if (sp1 > sp0) std::swap(ord[0], ord[1]);
    for (int k = 0; k < 2; ++k) {
        const int s = ord[k];
        const BattlePokemon& p = team[s][active[s]];
        if (p.fainted) continue;
        if (p.itemId == "whiteherb") ApplyWhiteHerb(s);
        else if (p.itemId == "mirrorherb") ApplyMirrorHerb(s);
    }
}

// useItem() de Showdown con item.boosts (Weakness Policy, Absorb Bulb, Throat Spray...).
bool Battle::ConsumeUseItem(int side, const std::string& itemId, const std::map<std::string, int>& boosts) {
    BattlePokemon& p = team[side][active[side]];
    if (p.fainted || p.hp <= 0 || p.itemId != itemId) return false;
    p.itemId.clear();
    if (!boosts.empty()) ApplyBoosts(side, boosts, itemId, side);
    return true;
}

void Battle::ResolveAction(int side, int idx) {
    if (winner >= 0) return;
    BattlePokemon& att = team[side][active[side]];
    if (att.fainted) return;
    if (idx < 0 || idx >= 4 || att.moveIds[idx].empty()) return;
    MoveData mv = data.Move(att.moveIds[idx]); // copia: Terrain Pulse / Raging Bull pueden cambiar el tipo
    int moveSlotIdx = idx;
    // M1l-b: OverrideAction de Encore (Showdown runMove, antes de BeforeMove): si el Pokemon tiene Encore activo y
    // el movimiento elegido no es el forzado, se usa el forzado y se gasta SU PP (no el del elegido).
    if (att.encoreTurns > 0 && !att.encoreMoveId.empty() && mv.id != att.encoreMoveId) {
        for (int i = 0; i < 4; ++i) {
            if (att.moveIds[i] == att.encoreMoveId) {
                moveSlotIdx = i;
                mv = data.Move(att.encoreMoveId);
                break;
            }
        }
    }
    const int foe = 1 - side;
    BattlePokemon& def = team[foe][active[foe]];
    actionSelfSwitch = false;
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
    const bool curseSelf = (mv.id == "curse" && !SpeciesHasType(data, att, "ghost")); // onModifyMove: target self
    const bool needsFoeTarget = !curseSelf &&
                                !(mv.target == "self" || mv.target == "allies" || mv.target == "allyTeam" ||
                                  mv.target == "adjacentAllyOrSelf" || mv.target == "all" || mv.target == "foeSide" ||
                                  mv.target == "allySide");
    if (def.fainted && needsFoeTarget) {
        // Sin objetivo (el rival cayo antes de este movimiento: retroceso/Vidasfera/confusion/autodestruccion o
        // trampas al entrar por un pivote). Showdown anuncia el movimiento, gasta PP y falla: cuenta como fallido
        // para Stomping Tantrum/Temper Flare (sondas del pivote con el que entra muerto y de Sunny Day tras KO).
        if (mv.id != "destinybond") clearDestinyBond();
        if (att.pp[moveSlotIdx] > 0) att.pp[moveSlotIdx]--;
        Event u;
        u.type = EventType::MoveUsed;
        u.side = side;
        u.otherSide = foe;
        u.moveId = mv.id;
        Emit(u);
        Event f;
        f.type = EventType::Failed;
        f.side = side;
        f.otherSide = foe;
        f.moveId = mv.id;
        f.text = "notarget";
        Emit(f);
        return;
    }
    auto emitCured = [&](int who, Status st, const std::string& moveId) {
        Event e;
        e.type = EventType::StatusCured;
        e.side = who;
        e.status = st;
        e.moveId = moveId;
        Emit(e);
    };
    // AfterMoveSecondary (Showdown): Kee Berry (golpe fisico) y Maranga Berry (golpe especial) del objetivo,
    // una sola vez por movimiento y antes de AfterMoveSecondarySelf (Vidafera/Shell Bell/Throat Spray).
    auto tryKeeMaranga = [&](int targetSide) {
        BattlePokemon& t = team[targetSide][active[targetSide]];
        if (t.fainted || t.hp <= 0) return;
        if (t.itemId == "keeberry" && mv.category == "Physical") {
            if (mv.id == "present" && mv.healNum > 0) return;
            t.itemId.clear();
            std::map<std::string, int> b;
            b["def"] = 1;
            ApplyBoosts(targetSide, b, "keeberry", targetSide);
        } else if (t.itemId == "marangaberry" && mv.category == "Special") {
            t.itemId.clear();
            std::map<std::string, int> b;
            b["spd"] = 1;
            ApplyBoosts(targetSide, b, "marangaberry", targetSide);
        }
    };

    // --- Antes de moverse, en prioridad Showdown: sueno/congelacion (10) -> flinch (8) -> disable (7) -> taunt (5)
    // -> imprison (4) -> confusion (3) -> paralisis (1) -> destinybond (-1) ---
    if (att.status == Status::Sleep) {
        // Early Bird resta 2 al contador de sueno por turno en vez de 1: si llega a <= 0 se cura y actua.
        att.statusCounter -= (att.abilityId == "earlybird") ? 2 : 1;
        if (att.statusCounter > 0) {
            clearDestinyBond(); // MoveAborted
            Event e;
            e.type = EventType::Failed;
            e.side = side;
            e.moveId = mv.id;
            e.text = "asleep";
            Emit(e);
            return;
        }
        att.statusCounter = 0;
        att.status = Status::None; // se despierta y actua este turno
        emitCured(side, Status::Sleep, "");
    }
    if (att.status == Status::Freeze) {
        // Un movimiento con flags.defrost (Scald, Rueda Fuego...) siempre puede usarse y descongela; si no, 20 %.
        if (mv.defrost || rng.RandomChance(1, 5)) {
            att.status = Status::None;
            emitCured(side, Status::Freeze, "");
        } else {
            clearDestinyBond(); // MoveAborted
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
        clearDestinyBond(); // MoveAborted
        Event e;
        e.type = EventType::Failed;
        e.side = side;
        e.moveId = mv.id;
        e.text = "flinch";
        Emit(e);
        return;
    }
    // M1l-b: BeforeMove de Showdown (prioridades 7/5/4): Disable, Taunt e Imprison comprueban el movimiento efectivo
    // (ya resuelto Encore); abortan sin tiradas, sin gastar PP y sin llegar a MoveUsed.
    if (att.disableTurns > 0 && mv.id == att.disableMoveId) {
        clearDestinyBond();
        Event e;
        e.type = EventType::Failed;
        e.side = side;
        e.otherSide = foe;
        e.moveId = mv.id;
        e.text = "disable";
        Emit(e);
        return;
    }
    if (att.tauntTurns > 0 && mv.category == "Status" && mv.id != "mefirst") {
        clearDestinyBond();
        Event e;
        e.type = EventType::Failed;
        e.side = side;
        e.otherSide = foe;
        e.moveId = mv.id;
        e.text = "taunt";
        Emit(e);
        return;
    }
    if (def.imprison && !def.fainted && mv.id != "struggle") {
        bool knows = false;
        for (const std::string& id : def.moveIds) {
            if (id == mv.id) {
                knows = true;
                break;
            }
        }
        if (knows) {
            clearDestinyBond();
            Event e;
            e.type = EventType::Failed;
            e.side = side;
            e.otherSide = foe;
            e.moveId = mv.id;
            e.text = "imprison";
            Emit(e);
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
            // Banda Focus (onDamage con effectType Move): tira Random(10) y puede salvar con 1 PS.
            if (att.itemId == "focusband") {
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
                att.fainted = true;
                Event f;
                f.type = EventType::Faint;
                f.side = side;
                Emit(f);
                CheckWinner();
            }
            clearDestinyBond(); // MoveAborted (onMoveAborted de destinybond)
            return;
        }
    }
    // Paralisis: 25 % de no atacar (random(4) < 1, como Showdown)
    if (att.status == Status::Paralysis && rng.RandomChance(1, 4)) {
        clearDestinyBond(); // MoveAborted
        Event e;
        e.type = EventType::Failed;
        e.side = side;
        e.moveId = mv.id;
        e.text = "fullyparalyzed";
        Emit(e);
        return;
    }
    // M1l-b: Destiny Bond (onBeforeMovePriority -1): si el usuario va a usar otro movimiento, se retira (silencioso).
    // Si BeforeMove aborta antes, se retira igualmente (onMoveAborted); solo sobrevive al intento de reusar Destiny Bond.
    if (att.destinyBond && mv.id != "destinybond") clearDestinyBond();
    if (att.pp[moveSlotIdx] <= 0) {
        Event e;
        e.type = EventType::Failed;
        e.side = side;
        e.moveId = mv.id;
        e.text = "nop";
        Emit(e);
        return;
    }
    att.pp[moveSlotIdx]--;
    // moveUsed de Showdown: lastMove se fija al gastar PP, aunque luego falle (base de Encore/Disable en M1l-b).
    att.lastMoveId = mv.id;
    // Objetos Choice: se bloquea la ranura usada (volatile choicelock de Showdown; se limpia al cambiar).
    if (att.itemId == "choiceband" || att.itemId == "choicespecs" || att.itemId == "choicescarf") {
        att.choiceLockSlot = moveSlotIdx;
    }
    // Objeto Metronome (volatil metronome, onTryMove prioridad -2): mismo movimiento que el turno anterior y con
    // exito -> incrementa el contador; si no, vuelve a 0. Se pierde al cambiar (SwitchIn).
    if (att.itemId == "metronome") {
        if (att.metronomeLastMove == mv.id && !att.lastTurnMoveFailed) att.metronomeCount++;
        else att.metronomeCount = 0;
        att.metronomeLastMove = mv.id;
    } else {
        att.metronomeLastMove.clear();
        att.metronomeCount = 0;
    }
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

    Event used;
    used.type = EventType::MoveUsed;
    used.side = side;
    used.otherSide = foe;
    used.moveId = mv.id;
    Emit(used);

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

    // onPrepareHit de la familia Protect/Endure (Showdown trySpreadMoveHit -> PrepareHit; el PP ya se desconto):
    // con stall activo consume Random(counter) (randomChance(1, counter)); si falla borra stall, emite -fail y falla.
    // El primer Protect (sin stall) no consume RNG; Detect comparte el volatil protect y el mismo stall.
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
        Event e;
        e.type = EventType::Failed;
        e.side = side;
        e.otherSide = foe;
        e.moveId = mv.id;
        e.text = "psychicterrain";
        Emit(e);
        return;
    }

    // hitStepTryHitEvent (prioridad 3 de los escudos, antes de las habilidades onTryHit de prioridad 0): un
    // escudo activo del objetivo bloquea el movimiento sin tirada de precision/critico/dano ni secundarios.
    // Emite Activate "protect" (Showdown siempre dice "move: Protect") y aplica el efecto de contacto del escudo
    // (aunque el movimiento fuese inmune por tipo); turnMoveResult = 3 (NOT_FAIL: no cuenta como fallido).
    if (OnTryHitTargetsFoe(mv.target) && ShieldBlocksMove(def.protectKind, mv)) {
        Event a;
        a.type = EventType::Activate;
        a.side = foe;
        a.otherSide = side;
        a.moveId = mv.id;
        a.text = "protect";
        Emit(a);
        if (mv.contact) {
            if (def.protectKind == "banefulbunker") {
                ApplyStatus(side, Status::Poison, true); // trySetStatus: falla en silencio si ya tiene estado o es inmune
            } else if (def.protectKind == "burningbulwark") {
                ApplyStatus(side, Status::Burn, true);
            } else if (def.protectKind == "spikyshield") {
                int dmg = att.stats[StatHp] / 8;
                if (dmg < 1) dmg = 1;
                IndirectDamage(side, dmg, "spikyshield"); // Magic Guard del atacante lo bloquea
            } else if (def.protectKind == "kingsshield") {
                std::map<std::string, int> b;
                b["atk"] = -1;
                ApplyBoosts(side, b, "kingsshield", foe);
            } else if (def.protectKind == "obstruct") {
                std::map<std::string, int> b;
                b["def"] = -2;
                ApplyBoosts(side, b, "obstruct", foe);
            } else if (def.protectKind == "silktrap") {
                std::map<std::string, int> b;
                b["spe"] = -1;
                ApplyBoosts(side, b, "silktrap", foe);
            }
        }
        turnMoveResult[side] = 3;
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

    // Inmunidad natural a polvo (Gen >= 6, Showdown hitStepTryImmunity): un tipo Planta (o Overcoat, L2) es
    // inmune a movimientos con flags.powder antes de la inmunidad de tipo y de la precision, sin tiradas.
    if (mv.powder && OnTryHitTargetsFoe(mv.target) && SpeciesHasType(data, def, "grass")) {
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

    // M1l-b: onTryImmunity de Leech Seed (paso TryImmunity de Showdown, antes de precision y del sustituto): los
    // Pokemon de tipo Planta son inmunes (-immune sin tirada de precision; el movimiento cuenta fallido).
    if (mv.id == "leechseed" && OnTryHitTargetsFoe(mv.target) && SpeciesHasType(data, def, "grass")) {
        Event e;
        e.type = EventType::Failed;
        e.side = side;
        e.otherSide = foe;
        e.moveId = mv.id;
        e.text = "typeimmune";
        Emit(e);
        return;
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
        accBase = ModifyAccuracyChain(data, att, def, mv.category == "Physical", accBase, weather, pendingMove[foe] && !def.fainted);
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
                    ApplyBoosts(side, b, "blunderpolicy", side);
                }
                return;
            }
        }
    } else if (!selfStatusMove && !ohkoMove && att.micleBerry) {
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
                    if (st != Status::None) ApplyStatus(foe, st);
                }
                if (def.hp > 0) {
                    if (sec.volatileStatus == "flinch") {
                        // Inner Focus (onTryAddVolatile): bloquea flinch, pero el Random(100) ya se consumio.
                        if (def.abilityId != "innerfocus") def.flinch = true;
                    } else if (sec.volatileStatus == "confusion") {
                        ApplyVolatileConfusion(foe);
                    }
                    if (!sec.boosts.empty()) ApplyBoosts(foe, sec.boosts, mv.id, side);
                }
                if (!sec.selfBoosts.empty() && !att.fainted) ApplyBoosts(side, sec.selfBoosts, mv.id, side);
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
                ApplyBoosts(foe, b, mv.id, side);
            }
            // Weakness Policy: supereficaz neto, no dano fijo y el portador sigue vivo (useItem falla a 0 PS).
            if (!fixedDamage && def.hp > 0 && typeEff > 1.0 && def.itemId == "weaknesspolicy") {
                ConsumeUseItem(foe, "weaknesspolicy", data.items.at("weaknesspolicy").boosts);
            }
            // Reacciones por tipo del golpe (si el portador sobrevivio).
            if (def.hp > 0) {
                if (def.itemId == "absorbbulb" && mv.type == "water") ConsumeUseItem(foe, "absorbbulb", data.items.at("absorbbulb").boosts);
                else if (def.itemId == "luminousmoss" && mv.type == "water") ConsumeUseItem(foe, "luminousmoss", data.items.at("luminousmoss").boosts);
                else if (def.itemId == "cellbattery" && mv.type == "electric") ConsumeUseItem(foe, "cellbattery", data.items.at("cellbattery").boosts);
                else if (def.itemId == "snowball" && mv.type == "ice") ConsumeUseItem(foe, "snowball", data.items.at("snowball").boosts);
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
            // Sustituto (onTryPrimaryHit): el dano fijo se capa al PS del sustituto; sin critico/randomizer.
            if (def.subHp >= 0 && !mv.bypassSub && OnTryHitTargetsFoe(mv.target)) {
                ApplySubstituteDamage(side, foe, mv, dmg);
                turnMoveResult[side] = 1;
                if (!att.fainted && att.itemId == "throatspray" && mv.sound) {
                    ConsumeUseItem(side, "throatspray", data.items.at("throatspray").boosts);
                }
                ApplyLifeOrbRecoil(side); // AfterMoveSecondarySelf: el movimiento tuvo exito
                return;
            }
            // Endure (onDamagePriority -10) antes que Banda Focus: si el dano es letal y hay Endure activo,
            // se activa Endure y el dano queda en hp - 1 (Banda Focus no se gasta).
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
            turnMoveResult[side] = 1;
            // Hit (Sticky Barb), secondaries (King's Rock/Razor Fang) y DamagingHit (Casco, Jaboca/Rowap, globo...).
            if (def.itemId == "stickybarb" && att.itemId.empty() && !att.fainted && mv.contact) {
                def.itemId.clear();
                att.itemId = "stickybarb";
            }
            runSecondaries();
            runDamagingHit(true, 0.0);
            RunUpdate();
            // AfterMoveSecondary (Kee/Maranga) tambien con dano fijo si el objetivo sobrevive.
            tryKeeMaranga(foe);
            if (def.hp == 0) {
                def.fainted = true;
                Event f;
                f.type = EventType::Faint;
                f.side = foe;
                Emit(f);
                // M1l-b: Destiny Bond (onFaint): si el objetivo cae por este movimiento rival, el atacante tambien cae.
                if (def.destinyBond) {
                    Event a;
                    a.type = EventType::Activate;
                    a.side = foe;
                    a.otherSide = side;
                    a.moveId = mv.id;
                    a.text = "destinybond";
                    Emit(a);
                    if (!att.fainted) {
                        att.hp = 0;
                        att.fainted = true;
                        Event fa;
                        fa.type = EventType::Faint;
                        fa.side = side;
                        Emit(fa);
                    }
                }
            }
            if (att.fainted || def.fainted) CheckWinner();
            // AfterMoveSecondarySelf: Shell Bell (totalDamage/8) y Throat Spray (movimientos con sound).
            if (!att.fainted && att.itemId == "shellbell" && dealtFix > 0) {
                int heal = dealtFix / 8;
                if (heal < 1) heal = 1;
                HealMon(side, heal, "shellbell");
            }
            if (!att.fainted && att.itemId == "throatspray" && mv.sound) {
                ConsumeUseItem(side, "throatspray", data.items.at("throatspray").boosts);
            }
            // Vidasfera (AfterMoveSecondarySelf): tambien con dano fijo y aunque el golpe decida el combate.
            ApplyLifeOrbRecoil(side);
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
        int subHits = 0;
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
                                                                  pendingMove[foe] && !def.fainted));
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
            int dmg = CalcDamageImpl(data, att, def, mv, crit, roll, bp, weather, field, true);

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
            if (def.subHp >= 0 && !mv.bypassSub && OnTryHitTargetsFoe(mv.target) && def.hp > 0) {
                ApplySubstituteDamage(side, foe, mv, dmg);
                ++subHits;
                turnMoveResult[side] = 1;
                // Efectos self del movimiento y de los secundarios: se aplican aunque el golpe lo absorba el
                // sustituto (y los Random(100) se consumen igual, incluido King's Rock/Razor Fang); los efectos
                // sobre el objetivo no se aplican (target = null en Showdown; Covert Cloak no filtra al sub).
                if (!mv.selfBoosts.empty()) {
                    const int selfRoll = rng.Random(100);
                    if (mv.selfChance < 0 || selfRoll < mv.selfChance) ApplyBoosts(side, mv.selfBoosts, mv.id, side);
                }
                std::vector<SecondaryData> subSecs;
                if (!mv.secondaries.empty()) subSecs = mv.secondaries;
                else if (mv.secondary.present) subSecs.push_back(mv.secondary);
                if ((att.itemId == "kingsrock" || att.itemId == "razorfang") && mv.category != "Status") {
                    bool hasFlinch = false;
                    for (const SecondaryData& s : subSecs) {
                        if (s.volatileStatus == "flinch") { hasFlinch = true; break; }
                    }
                    if (!hasFlinch) {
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
                if (att.fainted) break; // el retroceso del golpe al sustituto puede debilitar al atacante
                continue;
            }
            // Endure (onDamagePriority -10) antes que Banda Focus: si el dano es letal y hay Endure activo,
            // se activa Endure y el dano queda en hp - 1 (Banda Focus no se gasta; con hp 1 el dano es 0).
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
            turnMoveResult[side] = 1;
            // Hit event (Enigma Berry): tras el dano, si fue supereficaz neto y el portador sigue vivo, come la baya y
            // cura floor(maxPS/4) (min 1). En multigolpe se consume en el primer golpe supereficaz.
            if (def.hp > 0 && eff > 1.0 && def.itemId == "enigmaberry") {
                def.itemId.clear();
                int eh = def.stats[StatHp] / 4;
                if (eh < 1) eh = 1;
                HealMon(foe, eh, "enigmaberry");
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
                    emitCured(foe, Status::Sleep, mv.id);
                } else if (mv.id == "smellingsalts" && def.status == Status::Paralysis) {
                    def.status = Status::None;
                    emitCured(foe, Status::Paralysis, mv.id);
                }
            }
            // M1l-b: trampas parciales (volatileStatus "partiallytrapped" de Showdown en runMoveEffects, tras el
            // dano y antes de self/secondaries): solo si el objetivo sobrevivio y no tenia ya la trampa. Si ya
            // estaba atrapado no se refresca la duracion ni se consume Random(5,7) (addVolatile devuelve false);
            // si el objetivo cae con el golpe tampoco se tira duracion; el golpe absorbido por el sustituto no
            // llega aqui. Ghost recibe el volatil y los tics de dano, pero no queda atrapado (IsTrapped).
            if (mv.volatileStatus == "partiallytrapped" && def.hp > 0 && def.partialTrapTurns == 0) {
                int turns = 0;
                if (att.itemId == "gripclaw") {
                    turns = 8;
                } else {
                    turns = rng.Random(5, 7); // durationCallback de Showdown: random(5,7) -> 5 o 6
                }
                def.partialTrapTurns = turns;
                def.partialTrapMove = mv.id;
                def.partialTrapDivisor = (att.itemId == "bindingband") ? 6 : 8;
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
            // siempre que exista self.boosts; con self.chance solo se aplica si la tirada < chance.
            if (!mv.selfBoosts.empty()) {
                const int selfRoll = rng.Random(100);
                if (mv.selfChance < 0 || selfRoll < mv.selfChance) ApplyBoosts(side, mv.selfBoosts, mv.id, side);
            }
            runSecondaries();
            // DamagingHit: Casco Dentado, Weakness Policy, bulbos, Jaboca/Rowap, pinchazo del Globo Helio.
            runDamagingHit(false, eff);
            // Update de Showdown tras el golpe (eachEvent("Update") dentro de hitStepMoveHitLoop).
            RunUpdate();
            if (def.hp == 0 || att.fainted) break; // el multi-golpe se corta si cae el objetivo o el atacante
        }
        // Rapid Spin / Mortal Spin (onAfterHit de Showdown): tras golpear con dano limpia Leech Seed, las trampas
        // del lado del usuario y partiallytrapped (tambien si el golpe debilita; el atacante debe seguir vivo).
        // AfterSubDamage (golpe absorbido por sustituto) ya se aplica dentro de ApplySubstituteDamage.
        if ((mv.id == "rapidspin" || mv.id == "mortalspin") && hitsDone > 0 && !att.fainted) {
            RunSpinCleanup(side, mv.id);
        }
        // Steel Roller (onHit de Showdown): tras golpear con dano limpia el terreno (tambien si debilita; no si fallo/immune).
        if (mv.id == "steelroller" && hitsDone > 0) {
            ClearTerrain(mv.id);
        }
        // Descongelar al objetivo DESPUES del secundario (Showdown onDamagingHit): tipo Fuego o thawsTarget (Scald...).
        if (hitsDone > 0 && def.hp > 0 && (mv.type == "fire" || mv.thawsTarget) && def.status == Status::Freeze) {
            def.status = Status::None;
            emitCured(foe, Status::Freeze, mv.id);
        }
        if (def.hp == 0) {
            def.fainted = true;
            Event f;
            f.type = EventType::Faint;
            f.side = foe;
            Emit(f);
            // M1l-b: Destiny Bond (onFaint): si el objetivo cae por este movimiento rival, el atacante tambien cae.
            if (def.destinyBond) {
                Event a;
                a.type = EventType::Activate;
                a.side = foe;
                a.otherSide = side;
                a.moveId = mv.id;
                a.text = "destinybond";
                Emit(a);
                if (!att.fainted) {
                    att.hp = 0;
                    att.fainted = true;
                    Event fa;
                    fa.type = EventType::Faint;
                    fa.side = side;
                    Emit(fa);
                }
            }
        }
        if (att.fainted || def.fainted) CheckWinner();
        // selfBoost (Scale Shot, Clanging Scales...): una sola vez tras acertar el movimiento y sin tirada, pero
        // Showdown no lo aplica si el movimiento debilita al objetivo (moveResult falso). Se aplica tambien si
        // el golpe fue absorbido por el sustituto (moveResult true).
        if ((hitsDone > 0 || subHits > 0) && !att.fainted && !def.fainted && !mv.selfBoostBoosts.empty()) {
            ApplyBoosts(side, mv.selfBoostBoosts, mv.id, side);
        }
        // Drenaje (Gen 5+: round(dano real * num / den)) y retroceso (clamp(round(...), 1)); dano real total.
        // Se omiten si el combate ya se decidio (regla M1c), si el atacante cayo (p. ej. Casco Dentado) o si no
        // hubo dano real (solo sustituto o Endure a 1 PS: los golpes al sustituto ya aplicaron su retroceso/drenaje).
        if (winner < 0 && !att.fainted && totalActual > 0) {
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
            if (hitsDone > 0) tryKeeMaranga(foe); // solo si el golpe dano al Pokemon real (no al sustituto)
        }
        // AfterMoveSecondarySelf: Shell Bell (totalDamage/8, min 1) y Throat Spray (movimientos con sound).
        if (hitsDone > 0 && !att.fainted && att.itemId == "shellbell" && totalActual > 0) {
            int heal = totalActual / 8;
            if (heal < 1) heal = 1;
            HealMon(side, heal, "shellbell");
        }
        if ((hitsDone > 0 || subHits > 0) && !att.fainted && att.itemId == "throatspray" && mv.sound) {
            ConsumeUseItem(side, "throatspray", data.items.at("throatspray").boosts);
        }
        // Vidasfera (AfterMoveSecondarySelf): retroceso 1/10 tras el movimiento aunque el golpe decida el combate
        // (sonda life_orb_ko) o lo absorba el sustituto (moveResult true); Magic Guard lo bloquea.
        if (hitsDone > 0 || subHits > 0) ApplyLifeOrbRecoil(side);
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
        if (!SpeciesHasType(data, att, "ghost")) {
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
            att.fainted = true;
            Event f;
            f.type = EventType::Faint;
            f.side = side;
            Emit(f);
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
            if (s2 != side && m.abilityId == "soundproof") {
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
        // Purifying Salt) avisan y el movimiento cuenta exitoso sin volatil; Electric Terrain (grounded) lo bloquea
        // con -activate y el movimiento cuenta fallido. Misty Terrain no bloquea el volatil (solo el sueno al final).
        const std::string& ab = def.abilityId;
        if (ab == "insomnia" || ab == "vitalspirit" || ab == "sweetveil" || ab == "purifyingsalt") {
            Event e;
            e.type = EventType::Failed;
            e.side = side;
            e.otherSide = foe;
            e.moveId = mv.id;
            e.text = "abilityimmune";
            Emit(e);
            turnMoveResult[side] = 1;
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
        const int slot = FindMoveSlot(def, def.lastMoveId);
        bool ok = def.encoreTurns == 0 && slot >= 0 && def.pp[slot] > 0;
        if (ok) {
            const MoveData& lastMv = data.Move(def.lastMoveId);
            if (lastMv.failEncore || lastMv.isZ || lastMv.isMax) ok = false;
        }
        if (!ok) {
            Event e;
            e.type = EventType::Failed;
            e.side = side;
            e.otherSide = foe;
            e.moveId = mv.id;
            e.text = "encore";
            Emit(e);
            return;
        }
        // duracion 3 (+1 si al objetivo no le queda movimiento pendiente en la cola; sin condicion de activeTurns).
        int turns = 3;
        if (!pendingMove[foe]) turns++;
        def.encoreMoveId = def.lastMoveId;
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
        const int slot = FindMoveSlot(def, def.lastMoveId);
        bool validLast = slot >= 0 && def.lastMoveId != "struggle";
        if (validLast) {
            const MoveData& lastMv = data.Move(def.lastMoveId);
            if (lastMv.isZ || lastMv.isMax) validLast = false;
        }
        const bool ok = validLast && def.disableTurns == 0 && def.pp[slot] > 0;
        if (!ok) {
            Event e;
            e.type = EventType::Failed;
            e.side = side;
            e.otherSide = foe;
            e.moveId = mv.id;
            e.text = "disable";
            Emit(e);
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
            if (team[tgt][active[tgt]].abilityId != "innerfocus") {
                team[tgt][active[tgt]].flinch = true;
            }
            didSomething = true;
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
        }
    }
    if (!mv.status.empty()) {
        const Status st = StatusFromCode(mv.status);
        if (st != Status::None) {
            if (ApplyStatus(tgt, st)) didSomething = true;
            else statusMoveFailed = true;
        }
    }
    // Trampas de entrada (Stealth Rock, Spikes, Toxic Spikes, Sticky Web) y pantallas (Reflect, Light Screen,
    // Aurora Veil). Otras sideCondition (Tailwind, Safeguard, Mist...) siguen siendo no-op con exito.
    const bool modeledSide = mv.sideCondition == "stealthrock" || mv.sideCondition == "spikes" ||
                             mv.sideCondition == "toxicspikes" || mv.sideCondition == "stickyweb" ||
                             mv.sideCondition == "reflect" || mv.sideCondition == "lightscreen" ||
                             mv.sideCondition == "auroraveil";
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
    // (antes el rival, luego el propio; orden Spikes, TSpikes, Stealth Rock, Sticky Web); limpia el terreno.
    // Quitar pantallas o limpiar terreno no da exito por si solo (solo la evasion o las trampas); el terreno se
    // limpia aunque el movimiento acabe fallando.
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
    // Movimientos de estado con efectos que el motor modela (etapas, curación, confusión/flinch, focusenergy,
    // estado primario, trampas, pantallas, clima, terreno, Chilly Reception, Defog, escudos Protect/Endure y sustituto).
    const bool modeledShield = IsShieldKind(mv.volatileStatus);
    const bool hasModeledEffect = !mv.boosts.empty() || mv.healNum > 0 ||
                                  mv.volatileStatus == "confusion" || mv.volatileStatus == "flinch" ||
                                  mv.volatileStatus == "focusenergy" || modeledShield ||
                                  mv.volatileStatus == "substitute" ||
                                  !mv.status.empty() || modeledSide || !mv.weather.empty() ||
                                  !mv.terrain.empty() || chilly || mv.id == "defog";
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
        if (chillySelfSwitch && !att.fainted && AnyAliveBench(side)) actionSelfSwitch = true;
    }
    // AfterMoveSecondarySelf (Throat Spray): movimiento de estado con exito y flags.sound (Howl, Noble Roar...).
    if (turnMoveResult[side] == 1 && att.itemId == "throatspray" && mv.sound && !att.fainted) {
        ConsumeUseItem(side, "throatspray", data.items.at("throatspray").boosts);
    }
}

void Battle::ApplyEndOfTurn() {
    // --- Clima (Showdown onFieldResidualOrder 1): se descuenta la duracion; si llega a 0 termina sin tick de upkeep.
    // Si sigue activo: habilidad onWeather y dano de arena/granizo (1/16 trunc, minimo 1 salvo 0) por activo, mas rapido primero.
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
            int ord[2] = {0, 1};
            const int sp0 = team[0][active[0]].fainted ? -1 : EffectiveSpeed(data, team[0][active[0]], weather);
            const int sp1 = team[1][active[1]].fainted ? -1 : EffectiveSpeed(data, team[1][active[1]], weather);
            if (sp1 > sp0) std::swap(ord[0], ord[1]);
            // both actives take the weather tick even if the first one faints (Showdown runs eachEvent("Weather")
            // for every active inside one handler and only then faintMessages/checkWin).
            for (int k = 0; k < 2; ++k) {
                const int s = ord[k];
                BattlePokemon& p = team[s][active[s]];
                if (p.fainted) continue;
                WeatherAbilityTick(s); // onWeather de habilidad (Dry Skin, Rain Dish, Ice Body, Solar Power)
                if (p.fainted) continue;
                if (weather == Weather::Sand) {
                    const bool immune = SpeciesHasType(data, p, "rock") || SpeciesHasType(data, p, "ground") ||
                                        SpeciesHasType(data, p, "steel") || p.abilityId == "sandveil" ||
                                        p.abilityId == "sandrush" || p.abilityId == "sandforce" ||
                                        p.itemId == "safetygoggles";
                    if (!immune) {
                        int dmg = p.stats[StatHp] / 16;
                        if (dmg < 1) dmg = 1;
                        IndirectDamage(s, dmg, "sandstorm");
                    }
                } else if (weather == Weather::Hail) {
                    const bool immune = SpeciesHasType(data, p, "ice") || p.abilityId == "icebody" || p.abilityId == "snowcloak" ||
                                        p.itemId == "safetygoggles";
                    if (!immune) {
                        int dmg = p.stats[StatHp] / 16;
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
            if (p.fainted) continue;
            if (p.itemId == "leftovers") {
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
            } else if (p.itemId == "blacksludge") {
                // Black Sludge (mismo hueco 5,4 que Restos): Veneno cura maxPS/16; el resto pierde maxPS/8
                // (dano indirecto: Magic Guard lo bloquea; Banda Focus tira Random(10) sin salvar).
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
            if (seeded.abilityId == "magicguard") continue;  // dano bloqueado -> sin curacion
            if (seeded.itemId == "focusband") rng.Random(10);
            int amount = seeded.stats[StatHp] / 8;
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
                if (healer.itemId == "bigroot") heal = ModifyDamage(heal, 5324);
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
            if (seeded.hp == 0) {
                seeded.fainted = true;
                Event f;
                f.type = EventType::Faint;
                f.side = s;
                Emit(f);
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
                // Heatproof (onDamage): el dano residual de quemadura se divide entre 2; el minimo 1 se aplica despues.
                if (p.abilityId == "heatproof") dmg /= 2;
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
        if (p.itemId == "focusband") rng.Random(10); // Banda Focus: dano de estado, tira Random(10) pero no salva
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
            int dmg = p.stats[StatHp] / 4;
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
            int dmg = p.stats[StatHp] / (p.partialTrapDivisor > 0 ? p.partialTrapDivisor : 8);
            if (dmg < 1) dmg = 1;
            const std::string trapMove = p.partialTrapMove;
            ResidualConditionDamage(s, dmg, "partiallytrapped", trapMove, srcSide);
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
            team[s][active[s]].fainted = true;
            Event f;
            f.type = EventType::Faint;
            f.side = s;
            Emit(f);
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
    // Habilidades de residual orden 28, suborden 2: Speed Boost (+1 Vel si sigue vivo), mas rapido primero.
    {
        // activeTurns de Showdown: 1 para los iniciales y para el que ya estaba; 0 en el turno en que se entra
        // por cambio voluntario (newlySwitched); los reemplazos entran con newlySwitched=false y si suben.
        const bool sb0 = !team[0][active[0]].fainted && !team[0][active[0]].newlySwitched &&
                         team[0][active[0]].abilityId == "speedboost";
        const bool sb1 = !team[1][active[1]].fainted && !team[1][active[1]].newlySwitched &&
                         team[1][active[1]].abilityId == "speedboost";
        std::vector<int> sb;
        if (sb0) sb.push_back(0);
        if (sb1) sb.push_back(1);
        if (sb.size() == 2) {
            const int sp0 = EffectiveSpeed(data, team[0][active[0]], weather);
            const int sp1 = EffectiveSpeed(data, team[1][active[1]], weather);
            if (sp1 > sp0) std::swap(sb[0], sb[1]);
        }
        for (int s : sb) {
            BattlePokemon& p = team[s][active[s]];
            if (p.fainted) continue;
            std::map<std::string, int> b;
            b["spe"] = 1;
            ApplyBoosts(s, b, "", s);
        }
    }
    // Residual order 28, suborden 3: Flame Orb / Toxic Orb (trySetStatus) y Sticky Barb (dano 1/8), por velocidad.
    if (winner < 0) {
        int ordO[2] = {0, 1};
        const int sp0 = team[0][active[0]].fainted ? -1 : EffectiveSpeed(data, team[0][active[0]], weather);
        const int sp1 = team[1][active[1]].fainted ? -1 : EffectiveSpeed(data, team[1][active[1]], weather);
        if (sp1 > sp0) std::swap(ordO[0], ordO[1]);
        for (int k = 0; k < 2 && winner < 0; ++k) {
            const int s = ordO[k];
            BattlePokemon& p = team[s][active[s]];
            if (p.fainted) continue;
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
    // Residual order 29: White Herb y Mirror Herb (onResidualOrder 29), por velocidad.
    if (winner < 0) {
        int ordI[2] = {0, 1};
        const int sp0 = team[0][active[0]].fainted ? -1 : EffectiveSpeed(data, team[0][active[0]], weather);
        const int sp1 = team[1][active[1]].fainted ? -1 : EffectiveSpeed(data, team[1][active[1]], weather);
        if (sp1 > sp0) std::swap(ordI[0], ordI[1]);
        for (int k = 0; k < 2; ++k) {
            const int s = ordI[k];
            const BattlePokemon& p = team[s][active[s]];
            if (p.fainted) continue;
            if (p.itemId == "whiteherb") ApplyWhiteHerb(s);
            else if (p.itemId == "mirrorherb") ApplyMirrorHerb(s);
        }
    }
    // Micle Berry (onResidual SIN order: ultimo del residual): a <= maxPS/4 se come y da el volatil micleberry
    // (duracion 2: se descuenta en los residuales siguientes y se pierde al consumirse o al cambiar).
    if (winner < 0) {
        int ordM[2] = {0, 1};
        const int sp0 = team[0][active[0]].fainted ? -1 : EffectiveSpeed(data, team[0][active[0]], weather);
        const int sp1 = team[1][active[1]].fainted ? -1 : EffectiveSpeed(data, team[1][active[1]], weather);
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
            if (p.fainted || p.hp <= 0 || p.itemId != "micleberry") continue;
            if (p.hp <= p.stats[StatHp] / 4) {
                p.itemId.clear();
                p.micleBerry = true;
                p.micleBerryTurns = 2;
            }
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
    // Update de Showdown al terminar el residual (capa de eventos): las bayas se comprueban al final del lote,
    // no entre cada dano residual (si un Pokemon cae durante el residual, no come baya).
    if (winner < 0) RunUpdate();
}

void Battle::Step() {
    if (winner >= 0 || !BothChosen()) return;
    events.clear();

    // --- Reanudacion de un pivote a mitad de turno (Chilly Reception): el bando que pivota ya eligio cambio con
    // ChooseSwitch. Se introduce al nuevo activo (trampas, habilidad, semilla, Update), se resuelven los
    // movimientos rivales pendientes y se cierra el turno. No gasta tiradas de mas ni cuenta un turno extra. ---
    if (pivotPending) {
        const int ps = pivotSide;
        if (ps < 0 || ps > 1 || chosen[ps].kind != ChoiceKind::Switch || !IsValidSwitchChoice(ps, chosen[ps].index)) return;
        const int to = chosen[pivotSide].index;
        chosen[0] = Choice{};
        chosen[1] = Choice{};
        pivotPending = false;
        pivotSide = -1;
        std::vector<std::pair<int, int>> remaining = pivotRemaining;
        pivotRemaining.clear();
        SwitchIn(ps, to, true, true, true);
        for (size_t i = 0; i < remaining.size(); ++i) {
            if (winner >= 0) break;
            const int s = remaining[i].first;
            const int idx = remaining[i].second;
            if (team[s][active[s]].fainted) {
                pendingMove[s] = false;
                continue;
            }
            actionSelfSwitch = false;
            ResolveAction(s, idx);
            pendingMove[s] = false;
            if (winner < 0) {
                ApplyAfterMoveItems();
                RunUpdate();
            }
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
    pendingMove[0] = pendingMove[1] = false;
    turnMoveResult[0] = turnMoveResult[1] = 0;

    // FractionalPriority de Showdown (al construir la cola del turno, antes de cambios y movimientos): Quick Claw
    // (Random(5)==0 -> +0.1) y Custap Berry (hp <= maxPS/4: se come y +0.1) se evaluan para CUALQUIER movimiento
    // (el handler recibe priority 0, tambien con prioridad +1); Lagging Tail / Full Incense dan -0.1 sin RNG.
    int frac[2] = {0, 0}; // decimas de prioridad (+1 = +0.1, -1 = -0.1)
    for (int s = 0; s < 2; ++s) {
        if (c[s].kind != ChoiceKind::Move || !IsValidMoveChoice(s, c[s].index)) continue;
        BattlePokemon& p = team[s][active[s]];
        if (p.fainted) continue;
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

    // --- Fase 1: cambios voluntarios (siempre antes que los movimientos) ---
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
        // BeforeSwitchOut (gen >= 5): eachEvent("Update") antes de sacar al activo.
        RunUpdate();
        SwitchIn(sw.side, sw.teamIndex, true, true, false);
    }
    // onAnySwitchIn + eachEvent("Update") de Showdown tras runSwitch (trampas + habilidades) solo si hubo cambios.
    if (!swaps.empty() && winner < 0) {
        ApplySwitchInItems();
        RunUpdate();
    }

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
        prio[s] = MovePriority(data, data.Move(p.moveIds[c[s].index]), p, terrain);
        speed[s] = EffectiveSpeed(data, p, weather);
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
        pendingMove[s] = false;
        // AfterMove (White/Mirror Herb) y eachEvent("Update") tras cada accion de la cola (battle.js).
        if (winner < 0) {
            ApplyAfterMoveItems();
            RunUpdate();
        }
        if (winner < 0 && actionSelfSwitch && !team[s][active[s]].fainted && AnyAliveBench(s)) {
            // Autoconmutacion (Chilly Reception): se pausa el turno y se pide cambio solo al bando que pivota.
            pivotPending = true;
            pivotSide = s;
            pivotRemaining.clear();
            for (int j = k + 1; j < n; ++j) pivotRemaining.push_back({order[j], c[order[j]].index});
            return;
        }
    }

    FinishTurn();
}

// Residual + limpieza de fin de turno + TurnEnd (compartido por el turno normal y la reanudacion de un pivote).
void Battle::FinishTurn() {
    if (winner < 0) ApplyEndOfTurn();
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
        turnMoveResult[s] = 0;
        pendingMove[s] = false;
        // endTurn de Showdown: activeTurns++ para los activos no debilitados tras el residual (0 en el turno de entrada).
        if (!p.fainted) p.activeTurns++;
    }
    turnCount++;

    Event end;
    end.type = EventType::TurnEnd;
    Emit(end);
}

} // namespace cc
