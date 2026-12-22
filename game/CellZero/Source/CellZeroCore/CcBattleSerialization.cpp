// Serializacion y restauracion del estado completo de Battle (M1n-a).
//
// Esquema "cellzero.battle" v1 (JSON compacto, claves en orden alfabetico por std::map):
//   format, version, engine{showdown[,dataHash]}, turn, winner, weather, weatherTurns,
//   terrain, terrainTurns, active[2], chosen[2]{kind,index}, pendingMove[2], turnMoveResult[2],
//   pivot{pending,side,remaining[[side,slot]...]}, actionSelfSwitch,
//   sides[2]{hazards{...}, screens{...}, order[...]}, team[2][n]{...}, rng{kind,...}
//
// El inventario de campos esta centralizado en tres sitios:
//   - CollectBattleState / ApplyBattleState: campos de Battle y SideConds.
//   - CollectPokemonState / ApplyPokemonState: campos de BattlePokemon.
//   - Serialize/GetRngState (CcBattle.h) y CcBattle.cpp: estado de Prng / ScriptedRng.
// Al anadir un campo nuevo a Battle/BattlePokemon basta con anadirlo en su Collect/Apply (y, si es nuevo
// en v1, leerlo como opcional con valor por defecto en Apply para no romper instantaneas anteriores).
// events no se serializa (salida del ultimo Step(); tras restaurar Events() esta vacio).

#include "CcBattle.h"
#include "CcJson.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace cc {

namespace {

// --- Construccion de JSON ---

Json MakeObj() { Json j; j.type = Json::Type::Object; return j; }
Json MakeArr() { Json j; j.type = Json::Type::Array; return j; }
Json MakeStr(std::string s) { Json j; j.type = Json::Type::String; j.str = std::move(s); return j; }
Json MakeNum(int v) { Json j; j.type = Json::Type::Number; j.num = static_cast<double>(v); return j; }
Json MakeBool(bool v) { Json j; j.type = Json::Type::Bool; j.b = v; return j; }

std::string Hex16(uint64_t v) {
    char buf[17];
    std::snprintf(buf, sizeof(buf), "%016llx", static_cast<unsigned long long>(v));
    return std::string(buf);
}

Json SixToJson(const int* values) {
    Json o = MakeObj();
    for (int i = 0; i < StatCount; ++i) o.obj[StatName(i)] = MakeNum(values[i]);
    return o;
}

// boosts[StatHp] (indice 0) no lo usa el motor (siempre 0): se serializan las 7 etapas atk..evasion.
Json BoostsToJson(const int* boosts) {
    Json o = MakeObj();
    for (int i = StatAtk; i < BoostCount; ++i) o.obj[StatName(i)] = MakeNum(boosts[i]);
    return o;
}

// INVENTARIO BattlePokemon: todos los campos, en un solo sitio.
Json CollectPokemonState(const BattlePokemon& p) {
    Json o = MakeObj();
    o.obj["ability"] = MakeStr(p.abilityId);
    o.obj["boosts"] = BoostsToJson(p.boosts);
    o.obj["choiceLockSlot"] = MakeNum(p.choiceLockSlot);
    o.obj["confused"] = MakeBool(p.confused);
    o.obj["confusionTime"] = MakeNum(p.confusionTime);
    o.obj["ev"] = SixToJson(p.ev.data());
    o.obj["fainted"] = MakeBool(p.fainted);
    o.obj["flinch"] = MakeBool(p.flinch);
    o.obj["focusEnergy"] = MakeBool(p.focusEnergy);
    o.obj["gemActive"] = MakeBool(p.gemActive);
    o.obj["happiness"] = MakeNum(p.happiness);
    o.obj["hitByFoeThisTurn"] = MakeBool(p.hitByFoeThisTurn);
    o.obj["hp"] = MakeNum(p.hp);
    o.obj["hurtThisTurn"] = MakeBool(p.hurtThisTurn);
    o.obj["item"] = MakeStr(p.itemId);
    o.obj["iv"] = SixToJson(p.iv.data());
    o.obj["lastTurnMoveFailed"] = MakeBool(p.lastTurnMoveFailed);
    o.obj["level"] = MakeNum(p.level);
    o.obj["metronomeCount"] = MakeNum(p.metronomeCount);
    o.obj["metronomeLastMove"] = MakeStr(p.metronomeLastMove);
    o.obj["micleBerry"] = MakeBool(p.micleBerry);
    o.obj["micleBerryTurns"] = MakeNum(p.micleBerryTurns);
    o.obj["mirrorHerbBoosts"] = BoostsToJson(p.mirrorHerbBoosts);
    o.obj["mirrorHerbReady"] = MakeBool(p.mirrorHerbReady);
    Json moves = MakeArr();
    for (int i = 0; i < 4; ++i) moves.arr.push_back(MakeStr(p.moveIds[i]));
    o.obj["moves"] = moves;
    o.obj["nature"] = MakeStr(p.natureId);
    o.obj["newlySwitched"] = MakeBool(p.newlySwitched);
    Json pp = MakeArr();
    for (int i = 0; i < 4; ++i) pp.arr.push_back(MakeNum(p.pp[i]));
    o.obj["pp"] = pp;
    o.obj["shieldBoostUsed"] = MakeBool(p.shieldBoostUsed);
    o.obj["species"] = MakeStr(p.speciesId);
    o.obj["stats"] = SixToJson(p.stats);
    o.obj["status"] = MakeStr(StatusCode(p.status));
    o.obj["statusCounter"] = MakeNum(p.statusCounter);
    o.obj["swordBoostUsed"] = MakeBool(p.swordBoostUsed);
    o.obj["syrupUsed"] = MakeBool(p.syrupUsed);
    o.obj["timesAttacked"] = MakeNum(p.timesAttacked);
    return o;
}

// --- Lectura y validacion estricta ---

[[noreturn]] void Fail(const std::string& path, const std::string& msg) {
    throw std::runtime_error("SaveState v1: " + path + ": " + msg);
}

std::string JoinPath(const std::string& path, const char* key) {
    return path.empty() ? std::string(key) : path + "." + key;
}

const Json& Require(const Json& o, const char* key, const std::string& path) {
    if (!o.IsObject()) Fail(path.empty() ? std::string("$") : path, "se esperaba un objeto");
    const Json* v = o.Find(key);
    if (!v) Fail(JoinPath(path, key), "campo obligatorio ausente");
    return *v;
}

void ExpectObject(const Json& v, const std::string& path) {
    if (!v.IsObject()) Fail(path, "se esperaba un objeto");
}

void ExpectArray(const Json& v, const std::string& path) {
    if (!v.IsArray()) Fail(path, "se esperaba un array");
}

std::string ExpectString(const Json& v, const std::string& path) {
    if (!v.IsString()) Fail(path, "se esperaba una cadena");
    return v.str;
}

bool ExpectBool(const Json& v, const std::string& path) {
    if (!v.IsBool()) Fail(path, "se esperaba un booleano");
    return v.b;
}

int ExpectInt(const Json& v, const std::string& path, int minV, int maxV) {
    if (!v.IsNumber()) Fail(path, "se esperaba un numero entero");
    const double d = v.num;
    if (!std::isfinite(d) || d != std::floor(d)) Fail(path, "se esperaba un numero entero");
    if (d < static_cast<double>(std::numeric_limits<int>::min()) || d > static_cast<double>(std::numeric_limits<int>::max())) {
        Fail(path, "entero fuera de rango");
    }
    const int iv = static_cast<int>(d);
    if (iv < minV || iv > maxV) {
        Fail(path, "valor " + std::to_string(iv) + " fuera de rango [" + std::to_string(minV) + ", " + std::to_string(maxV) + "]");
    }
    return iv;
}

int RequireInt(const Json& o, const char* key, const std::string& path, int minV, int maxV) {
    const std::string p = JoinPath(path, key);
    return ExpectInt(Require(o, key, path), p, minV, maxV);
}

int OptInt(const Json& o, const char* key, const std::string& path, int def, int minV, int maxV) {
    const Json* v = o.Find(key);
    if (!v) return def;
    return ExpectInt(*v, JoinPath(path, key), minV, maxV);
}

std::string RequireString(const Json& o, const char* key, const std::string& path) {
    const std::string p = JoinPath(path, key);
    return ExpectString(Require(o, key, path), p);
}

std::string OptString(const Json& o, const char* key, const std::string& path, const std::string& def) {
    const Json* v = o.Find(key);
    if (!v) return def;
    return ExpectString(*v, JoinPath(path, key));
}

bool RequireBool(const Json& o, const char* key, const std::string& path) {
    const std::string p = JoinPath(path, key);
    return ExpectBool(Require(o, key, path), p);
}

bool OptBool(const Json& o, const char* key, const std::string& path, bool def) {
    const Json* v = o.Find(key);
    if (!v) return def;
    return ExpectBool(*v, JoinPath(path, key));
}

// Lee un objeto con las claves StatName(firstStat .. firstStat+count-1) en out[].
void ReadStatObject(const Json& v, const std::string& path, int minV, int maxV, int* out, int firstStat, int count) {
    ExpectObject(v, path);
    for (int k = 0; k < count; ++k) {
        const int idx = firstStat + k;
        const char* name = StatName(idx);
        const std::string p = path + "." + name;
        const Json* f = v.Find(name);
        if (!f) Fail(p, "campo obligatorio ausente");
        out[idx] = ExpectInt(*f, p, minV, maxV);
    }
}

Status ParseStatusStrict(const std::string& code, const std::string& path) {
    if (code.empty()) return Status::None;
    if (code == "brn") return Status::Burn;
    if (code == "par") return Status::Paralysis;
    if (code == "psn") return Status::Poison;
    if (code == "tox") return Status::BadlyPoisoned;
    if (code == "slp") return Status::Sleep;
    if (code == "frz") return Status::Freeze;
    Fail(path, "estado desconocido '" + code + "'");
}

// INVENTARIO BattlePokemon (lado Apply): lee y valida todos los campos. Los campos anadidos despues del
// esquema v1 inicial (M1g2/M1h3/M1h4) son opcionales con valor por defecto para no romper v1; si estan
// presentes se validan con el mismo rigor. Los 25 campos del v1 original son obligatorios.
BattlePokemon ApplyPokemonState(const CcData& data, const Json& o, const std::string& path) {
    ExpectObject(o, path);
    BattlePokemon p;

    p.speciesId = RequireString(o, "species", path);
    if (data.species.find(p.speciesId) == data.species.end()) Fail(path + ".species", "especie desconocida '" + p.speciesId + "'");
    p.level = RequireInt(o, "level", path, 1, 1000);

    p.natureId = RequireString(o, "nature", path);
    if (!p.natureId.empty() && data.natures.find(p.natureId) == data.natures.end()) {
        Fail(path + ".nature", "naturaleza desconocida '" + p.natureId + "'");
    }

    {
        const Json& mv = Require(o, "moves", path);
        const std::string mp = path + ".moves";
        ExpectArray(mv, mp);
        if (mv.arr.size() != 4) Fail(mp, "se esperaban 4 ranuras (hay " + std::to_string(mv.arr.size()) + ")");
        for (size_t i = 0; i < 4; ++i) {
            const std::string pth = mp + "[" + std::to_string(i) + "]";
            p.moveIds[i] = ExpectString(mv.arr[i], pth);
            if (!p.moveIds[i].empty() && data.moves.find(p.moveIds[i]) == data.moves.end()) {
                Fail(pth, "movimiento desconocido '" + p.moveIds[i] + "'");
            }
        }
    }

    ReadStatObject(Require(o, "iv", path), path + ".iv", 0, 31, p.iv.data(), StatHp, StatCount);
    ReadStatObject(Require(o, "ev", path), path + ".ev", 0, 252, p.ev.data(), StatHp, StatCount);
    ReadStatObject(Require(o, "stats", path), path + ".stats", 1, 1000000, p.stats, StatHp, StatCount);

    p.hp = RequireInt(o, "hp", path, 0, 1000000);
    if (p.hp > p.stats[StatHp]) {
        Fail(path + ".hp", "valor " + std::to_string(p.hp) + " > stats.hp (" + std::to_string(p.stats[StatHp]) + ")");
    }
    p.fainted = RequireBool(o, "fainted", path);
    if (p.fainted && p.hp != 0) Fail(path + ".fainted", "un Pokemon debilitado debe tener hp 0");
    if (!p.fainted && p.hp == 0) Fail(path + ".hp", "hp 0 con fainted=false");

    {
        const Json& ppJ = Require(o, "pp", path);
        const std::string ppPath = path + ".pp";
        ExpectArray(ppJ, ppPath);
        if (ppJ.arr.size() != 4) Fail(ppPath, "se esperaban 4 valores (hay " + std::to_string(ppJ.arr.size()) + ")");
        for (size_t i = 0; i < 4; ++i) {
            const std::string pth = ppPath + "[" + std::to_string(i) + "]";
            p.pp[i] = ExpectInt(ppJ.arr[i], pth, 0, 9999);
            if (p.moveIds[i].empty() && p.pp[i] != 0) Fail(pth, "una ranura vacia debe tener pp 0");
        }
    }

    p.status = ParseStatusStrict(RequireString(o, "status", path), path + ".status");
    p.statusCounter = RequireInt(o, "statusCounter", path, 0, 255);

    for (int i = 0; i < BoostCount; ++i) p.boosts[i] = 0;
    ReadStatObject(Require(o, "boosts", path), path + ".boosts", -6, 6, p.boosts, StatAtk, BoostCount - StatAtk);

    p.confused = RequireBool(o, "confused", path);
    p.confusionTime = RequireInt(o, "confusionTime", path, 0, 255);
    p.flinch = RequireBool(o, "flinch", path);
    p.timesAttacked = RequireInt(o, "timesAttacked", path, 0, 100000000);

    p.abilityId = RequireString(o, "ability", path);
    if (!p.abilityId.empty() && data.abilities.find(p.abilityId) == data.abilities.end()) {
        Fail(path + ".ability", "habilidad desconocida '" + p.abilityId + "'");
    }
    p.itemId = RequireString(o, "item", path);
    if (!p.itemId.empty() && data.items.find(p.itemId) == data.items.end()) {
        Fail(path + ".item", "objeto desconocido '" + p.itemId + "'");
    }
    p.choiceLockSlot = RequireInt(o, "choiceLockSlot", path, -1, 3);

    p.newlySwitched = RequireBool(o, "newlySwitched", path);
    p.hurtThisTurn = RequireBool(o, "hurtThisTurn", path);
    p.hitByFoeThisTurn = RequireBool(o, "hitByFoeThisTurn", path);
    p.lastTurnMoveFailed = RequireBool(o, "lastTurnMoveFailed", path);
    p.happiness = RequireInt(o, "happiness", path, 0, 255);

    // Campos M1g2 / M1h3 / M1h4 (opcionales en v1).
    p.swordBoostUsed = OptBool(o, "swordBoostUsed", path, false);
    p.shieldBoostUsed = OptBool(o, "shieldBoostUsed", path, false);
    p.syrupUsed = OptBool(o, "syrupUsed", path, false);
    p.focusEnergy = OptBool(o, "focusEnergy", path, false);
    p.gemActive = OptBool(o, "gemActive", path, false);
    p.micleBerry = OptBool(o, "micleBerry", path, false);
    p.micleBerryTurns = OptInt(o, "micleBerryTurns", path, 0, 0, 255);
    for (int i = 0; i < BoostCount; ++i) p.mirrorHerbBoosts[i] = 0;
    if (const Json* mh = o.Find("mirrorHerbBoosts")) {
        ReadStatObject(*mh, path + ".mirrorHerbBoosts", -6, 6, p.mirrorHerbBoosts, StatAtk, BoostCount - StatAtk);
    }
    p.mirrorHerbReady = OptBool(o, "mirrorHerbReady", path, false);
    p.metronomeLastMove = OptString(o, "metronomeLastMove", path, "");
    if (!p.metronomeLastMove.empty() && data.moves.find(p.metronomeLastMove) == data.moves.end()) {
        Fail(path + ".metronomeLastMove", "movimiento desconocido '" + p.metronomeLastMove + "'");
    }
    p.metronomeCount = OptInt(o, "metronomeCount", path, 0, 0, 100000000);

    return p;
}

} // namespace

// INVENTARIO Battle/SideConds/RNG: recoge TODO el estado mutable (salvo events) en un Json.
Json Battle::CollectBattleState() const {
    RngState rs;
    if (!rng.GetRngState(rs)) throw std::runtime_error("SaveState: RNG no serializable");
    if (rs.kind == "prng") {
        if (rs.prngState == 0) throw std::runtime_error("SaveState: estado de PRNG invalido (0)");
    } else if (rs.kind == "scripted") {
        if (rs.scriptOverdraws < 0) throw std::runtime_error("SaveState: overdraws de ScriptedRng invalido");
    } else {
        throw std::runtime_error("SaveState: RNG no serializable (kind '" + rs.kind + "')");
    }
    if (data.showdownVersion.empty()) throw std::runtime_error("SaveState: CcData sin showdownVersion (meta.json)");

    Json root = MakeObj();
    root.obj["format"] = MakeStr("cellzero.battle");
    root.obj["version"] = MakeNum(kSaveVersion);

    Json engine = MakeObj();
    engine.obj["showdown"] = MakeStr(data.showdownVersion);
    if (!data.dataHash.empty()) engine.obj["dataHash"] = MakeStr(data.dataHash);
    root.obj["engine"] = engine;

    root.obj["turn"] = MakeNum(turnCount);
    root.obj["winner"] = MakeNum(winner);
    root.obj["weather"] = MakeStr(WeatherCode(weather));
    root.obj["weatherTurns"] = MakeNum(weatherTurns);
    root.obj["terrain"] = MakeStr(TerrainCode(terrain));
    root.obj["terrainTurns"] = MakeNum(terrainTurns);

    Json activeJ = MakeArr();
    activeJ.arr.push_back(MakeNum(active[0]));
    activeJ.arr.push_back(MakeNum(active[1]));
    root.obj["active"] = activeJ;

    Json chosenJ = MakeArr();
    for (int s = 0; s < 2; ++s) {
        const char* kind = chosen[s].kind == ChoiceKind::Move ? "move" : (chosen[s].kind == ChoiceKind::Switch ? "switch" : "none");
        Json c = MakeObj();
        c.obj["kind"] = MakeStr(kind);
        c.obj["index"] = MakeNum(chosen[s].index);
        chosenJ.arr.push_back(c);
    }
    root.obj["chosen"] = chosenJ;

    Json pendingJ = MakeArr();
    pendingJ.arr.push_back(MakeBool(pendingMove[0]));
    pendingJ.arr.push_back(MakeBool(pendingMove[1]));
    root.obj["pendingMove"] = pendingJ;

    Json tmrJ = MakeArr();
    tmrJ.arr.push_back(MakeNum(turnMoveResult[0]));
    tmrJ.arr.push_back(MakeNum(turnMoveResult[1]));
    root.obj["turnMoveResult"] = tmrJ;

    root.obj["actionSelfSwitch"] = MakeBool(actionSelfSwitch);

    Json pivotJ = MakeObj();
    pivotJ.obj["pending"] = MakeBool(pivotPending);
    pivotJ.obj["side"] = MakeNum(pivotSide);
    Json remainingJ = MakeArr();
    for (const std::pair<int, int>& pr : pivotRemaining) {
        Json pair = MakeArr();
        pair.arr.push_back(MakeNum(pr.first));
        pair.arr.push_back(MakeNum(pr.second));
        remainingJ.arr.push_back(pair);
    }
    pivotJ.obj["remaining"] = remainingJ;
    root.obj["pivot"] = pivotJ;

    Json sidesJ = MakeArr();
    for (int s = 0; s < 2; ++s) {
        const SideConds& sc = sides[s];
        Json sj = MakeObj();
        Json hz = MakeObj();
        hz.obj["spikes"] = MakeNum(sc.spikes);
        hz.obj["stealthrock"] = MakeNum(sc.stealthrock);
        hz.obj["stickyweb"] = MakeNum(sc.stickyweb);
        hz.obj["toxicspikes"] = MakeNum(sc.toxicspikes);
        sj.obj["hazards"] = hz;
        Json scr = MakeObj();
        scr.obj["auroraveil"] = MakeNum(sc.auroraVeilTurns);
        scr.obj["lightscreen"] = MakeNum(sc.lightScreenTurns);
        scr.obj["reflect"] = MakeNum(sc.reflectTurns);
        sj.obj["screens"] = scr;
        Json ord = MakeArr();
        for (const std::string& id : sc.order) ord.arr.push_back(MakeStr(id));
        sj.obj["order"] = ord;
        sidesJ.arr.push_back(sj);
    }
    root.obj["sides"] = sidesJ;

    Json teamJ = MakeArr();
    for (int s = 0; s < 2; ++s) {
        Json sideTeam = MakeArr();
        for (const BattlePokemon& p : team[s]) sideTeam.arr.push_back(CollectPokemonState(p));
        teamJ.arr.push_back(sideTeam);
    }
    root.obj["team"] = teamJ;

    Json rngJ = MakeObj();
    rngJ.obj["kind"] = MakeStr(rs.kind);
    if (rs.kind == "prng") {
        rngJ.obj["state"] = MakeStr(Hex16(rs.prngState));
    } else {
        Json vals = MakeArr();
        for (int v : rs.scriptValues) vals.arr.push_back(MakeNum(v));
        rngJ.obj["values"] = vals;
        rngJ.obj["overdraws"] = MakeNum(rs.scriptOverdraws);
    }
    root.obj["rng"] = rngJ;

    return root;
}

// INVENTARIO Battle/SideConds/RNG (lado Apply): valida y aplica. El RNG externo solo se toca al final.
void Battle::ApplyBattleState(const Json& root, bool allowDataMismatch) {
    ExpectObject(root, "$");

    // 1) Formato y version (lo primero de todo).
    const std::string format = ExpectString(Require(root, "format", ""), "format");
    if (format != "cellzero.battle") Fail("format", "formato desconocido '" + format + "' (se esperaba 'cellzero.battle')");
    const int version = ExpectInt(Require(root, "version", ""), "version",
                                  std::numeric_limits<int>::min(), std::numeric_limits<int>::max());
    if (version != kSaveVersion) {
        Fail("version", "version no soportada (" + std::to_string(version) + "; se esperaba " + std::to_string(kSaveVersion) + ")");
    }

    // 2) Referencia de motor/datos.
    const Json& engine = Require(root, "engine", "");
    ExpectObject(engine, "engine");
    const std::string sd = ExpectString(Require(engine, "showdown", "engine"), "engine.showdown");
    if (data.showdownVersion.empty()) Fail("engine.showdown", "CcData sin showdownVersion (meta.json)");
    if (sd != data.showdownVersion) {
        Fail("engine.showdown", "no coincide con los datos ('" + sd + "' != '" + data.showdownVersion + "')");
    }
    const Json* dh = engine.Find("dataHash");
    if (dh && !dh->IsString()) Fail("engine.dataHash", "se esperaba una cadena");
    if (!allowDataMismatch) {
        if (!data.dataHash.empty()) {
            if (!dh || dh->str != data.dataHash) Fail("engine.dataHash", "no coincide con dataHash de los datos");
        } else if (dh && !dh->str.empty()) {
            Fail("engine.dataHash", "la instantanea referencia dataHash pero CcData no lo define");
        }
    }

    const int newTurn = RequireInt(root, "turn", "", 0, 1000000000);
    const int newWinner = RequireInt(root, "winner", "", -1, 1);

    // 3) Clima y terreno (terrain es opcional en v1; por defecto "" / 0).
    const std::string wcode = RequireString(root, "weather", "");
    Weather newWeather = Weather::None;
    if (wcode.empty()) newWeather = Weather::None;
    else if (wcode == "sun") newWeather = Weather::Sun;
    else if (wcode == "rain") newWeather = Weather::Rain;
    else if (wcode == "sand") newWeather = Weather::Sand;
    else if (wcode == "snow") newWeather = Weather::Snow;
    else if (wcode == "hail") newWeather = Weather::Hail;
    else Fail("weather", "clima desconocido '" + wcode + "'");
    const int newWeatherTurns = RequireInt(root, "weatherTurns", "", 0, 8);
    if (newWeather == Weather::None && newWeatherTurns != 0) Fail("weatherTurns", "debe ser 0 si no hay clima");
    if (newWeather != Weather::None && newWeatherTurns < 1) Fail("weatherTurns", "debe ser 1..8 si hay clima");

    const std::string tcode = OptString(root, "terrain", "", "");
    Terrain newTerrain = Terrain::None;
    if (tcode.empty()) newTerrain = Terrain::None;
    else if (tcode == "electric") newTerrain = Terrain::Electric;
    else if (tcode == "grassy") newTerrain = Terrain::Grassy;
    else if (tcode == "psychic") newTerrain = Terrain::Psychic;
    else if (tcode == "misty") newTerrain = Terrain::Misty;
    else Fail("terrain", "terreno desconocido '" + tcode + "'");
    const int newTerrainTurns = OptInt(root, "terrainTurns", "", 0, 0, 8);
    if (newTerrain == Terrain::None && newTerrainTurns != 0) Fail("terrainTurns", "debe ser 0 si no hay terreno");
    if (newTerrain != Terrain::None && newTerrainTurns < 1) Fail("terrainTurns", "debe ser 1..8 si hay terreno");

    // 4) Equipos (1..6 por lado) y estado de cada Pokemon.
    const Json& teamJ = Require(root, "team", "");
    ExpectArray(teamJ, "team");
    if (teamJ.arr.size() != 2) Fail("team", "se esperaban 2 equipos (hay " + std::to_string(teamJ.arr.size()) + ")");
    std::vector<BattlePokemon> newTeam[2];
    for (int s = 0; s < 2; ++s) {
        const std::string sp = "team[" + std::to_string(s) + "]";
        const Json& tj = teamJ.arr[s];
        ExpectArray(tj, sp);
        if (tj.arr.size() < 1 || tj.arr.size() > 6) {
            Fail(sp, "debe tener entre 1 y 6 miembros (hay " + std::to_string(tj.arr.size()) + ")");
        }
        newTeam[s].reserve(tj.arr.size());
        for (size_t i = 0; i < tj.arr.size(); ++i) {
            newTeam[s].push_back(ApplyPokemonState(data, tj.arr[i], sp + "[" + std::to_string(i) + "]"));
        }
    }

    // Coherencia de winner: el bando perdedor debe estar entero debilitado. El ganador puede estar tambien
    // entero debilitado (KO mutuo: CheckWinner declara ganador al primer KO y Vidafera/retroceso puede
    // debilitar despues al ganador); winner == -1 admite ambos vivos o ambos agotados (empate sin ganador).
    bool alive[2] = {false, false};
    for (int s = 0; s < 2; ++s) {
        for (const BattlePokemon& p : newTeam[s]) {
            if (!p.fainted) alive[s] = true;
        }
    }
    if (newWinner == 0 && alive[1]) Fail("winner", "el bando 0 gana pero el bando 1 tiene Pokemon vivos");
    if (newWinner == 1 && alive[0]) Fail("winner", "el bando 1 gana pero el bando 0 tiene Pokemon vivos");
    if (newWinner == -1 && alive[0] != alive[1]) Fail("winner", "sin ganador pero solo un bando tiene Pokemon vivos");

    // 5) Indice activo y elecciones (partial choice permitida antes de Step).
    const Json& activeJ = Require(root, "active", "");
    ExpectArray(activeJ, "active");
    if (activeJ.arr.size() != 2) Fail("active", "se esperaban 2 indices (hay " + std::to_string(activeJ.arr.size()) + ")");
    int newActive[2] = {0, 0};
    for (int s = 0; s < 2; ++s) {
        const int maxIdx = static_cast<int>(newTeam[s].size()) - 1;
        newActive[s] = ExpectInt(activeJ.arr[s], "active[" + std::to_string(s) + "]", 0, maxIdx);
    }

    struct NewChoice {
        int kind = 0; // 0 none, 1 move, 2 switch
        int index = -1;
    };
    NewChoice newChosen[2];
    const Json& chosenJ = Require(root, "chosen", "");
    ExpectArray(chosenJ, "chosen");
    if (chosenJ.arr.size() != 2) Fail("chosen", "se esperaban 2 elecciones (hay " + std::to_string(chosenJ.arr.size()) + ")");
    for (int s = 0; s < 2; ++s) {
        const std::string cp = "chosen[" + std::to_string(s) + "]";
        const Json& cj = chosenJ.arr[s];
        ExpectObject(cj, cp);
        const std::string kind = RequireString(cj, "kind", cp);
        const int idx = RequireInt(cj, "index", cp, -1, 1000000);
        if (kind == "none") {
            if (idx != -1) Fail(cp + ".index", "kind 'none' exige index -1");
            newChosen[s] = {0, -1};
        } else if (kind == "move") {
            if (idx < 0 || idx > 3) Fail(cp + ".index", "kind 'move' exige index 0..3");
            newChosen[s] = {1, idx};
        } else if (kind == "switch") {
            if (idx < 0 || idx >= static_cast<int>(newTeam[s].size())) {
                Fail(cp + ".index", "kind 'switch' exige un indice de equipo valido (0.." + std::to_string(newTeam[s].size() - 1) + ")");
            }
            newChosen[s] = {2, idx};
        } else {
            Fail(cp + ".kind", "tipo de eleccion desconocido '" + kind + "'");
        }
    }

    const Json& pmJ = Require(root, "pendingMove", "");
    ExpectArray(pmJ, "pendingMove");
    if (pmJ.arr.size() != 2) Fail("pendingMove", "se esperaban 2 booleanos (hay " + std::to_string(pmJ.arr.size()) + ")");
    bool newPendingMove[2] = {false, false};
    for (int s = 0; s < 2; ++s) newPendingMove[s] = ExpectBool(pmJ.arr[s], "pendingMove[" + std::to_string(s) + "]");

    const Json& tmrJ = Require(root, "turnMoveResult", "");
    ExpectArray(tmrJ, "turnMoveResult");
    if (tmrJ.arr.size() != 2) Fail("turnMoveResult", "se esperaban 2 valores (hay " + std::to_string(tmrJ.arr.size()) + ")");
    int newTmr[2] = {0, 0};
    for (int s = 0; s < 2; ++s) newTmr[s] = ExpectInt(tmrJ.arr[s], "turnMoveResult[" + std::to_string(s) + "]", 0, 2);

    // 6) Lados: trampas + orden, y pantallas (screens opcional en v1; por defecto 0).
    struct NewSide {
        int stealthrock = 0, spikes = 0, toxicspikes = 0, stickyweb = 0;
        int reflectTurns = 0, lightScreenTurns = 0, auroraVeilTurns = 0;
        std::vector<std::string> order;
    };
    NewSide newSides[2];
    const Json& sidesJ = Require(root, "sides", "");
    ExpectArray(sidesJ, "sides");
    if (sidesJ.arr.size() != 2) Fail("sides", "se esperaban 2 lados (hay " + std::to_string(sidesJ.arr.size()) + ")");
    for (int s = 0; s < 2; ++s) {
        const std::string sp = "sides[" + std::to_string(s) + "]";
        const Json& sj = sidesJ.arr[s];
        ExpectObject(sj, sp);
        NewSide& ns = newSides[s];
        const Json& hz = Require(sj, "hazards", sp);
        const std::string hp = sp + ".hazards";
        ExpectObject(hz, hp);
        ns.stealthrock = RequireInt(hz, "stealthrock", hp, 0, 1);
        ns.spikes = RequireInt(hz, "spikes", hp, 0, 3);
        ns.toxicspikes = RequireInt(hz, "toxicspikes", hp, 0, 2);
        ns.stickyweb = RequireInt(hz, "stickyweb", hp, 0, 1);
        if (const Json* scr = sj.Find("screens")) {
            const std::string scp = sp + ".screens";
            ExpectObject(*scr, scp);
            ns.reflectTurns = OptInt(*scr, "reflect", scp, 0, 0, 8);
            ns.lightScreenTurns = OptInt(*scr, "lightscreen", scp, 0, 0, 8);
            ns.auroraVeilTurns = OptInt(*scr, "auroraveil", scp, 0, 0, 8);
        }
        const Json& ord = Require(sj, "order", sp);
        const std::string op = sp + ".order";
        ExpectArray(ord, op);
        std::set<std::string> seen;
        for (size_t i = 0; i < ord.arr.size(); ++i) {
            const std::string pth = op + "[" + std::to_string(i) + "]";
            const std::string id = ExpectString(ord.arr[i], pth);
            int layers = 0;
            if (id == "stealthrock") layers = ns.stealthrock;
            else if (id == "spikes") layers = ns.spikes;
            else if (id == "toxicspikes") layers = ns.toxicspikes;
            else if (id == "stickyweb") layers = ns.stickyweb;
            else Fail(pth, "trampa desconocida '" + id + "'");
            if (!seen.insert(id).second) Fail(pth, "trampa duplicada '" + id + "'");
            if (layers <= 0) Fail(pth, "la trampa '" + id + "' no tiene capas");
            ns.order.push_back(id);
        }
    }

    // 7) Pivote pendiente (opcional en v1) y flag interno del ultimo ResolveAction.
    bool newPivotPending = false;
    int newPivotSide = -1;
    std::vector<std::pair<int, int>> newPivotRemaining;
    if (const Json* piv = root.Find("pivot")) {
        ExpectObject(*piv, "pivot");
        newPivotPending = RequireBool(*piv, "pending", "pivot");
        newPivotSide = RequireInt(*piv, "side", "pivot", -1, 1);
        const Json& rem = Require(*piv, "remaining", "pivot");
        const std::string rpAll = "pivot.remaining";
        ExpectArray(rem, rpAll);
        for (size_t i = 0; i < rem.arr.size(); ++i) {
            const std::string rp = rpAll + "[" + std::to_string(i) + "]";
            const Json& pair = rem.arr[i];
            ExpectArray(pair, rp);
            if (pair.arr.size() != 2) Fail(rp, "se esperaba [bando, ranura]");
            const int rs = ExpectInt(pair.arr[0], rp + "[0]", 0, 1);
            const int rslot = ExpectInt(pair.arr[1], rp + "[1]", 0, 3);
            newPivotRemaining.push_back({rs, rslot});
        }
        if (!newPivotPending) {
            if (newPivotSide != -1) Fail("pivot.side", "debe ser -1 si no hay pivote pendiente");
            if (!newPivotRemaining.empty()) Fail("pivot.remaining", "debe estar vacio si no hay pivote pendiente");
        } else if (newPivotSide < 0 || newPivotSide > 1) {
            Fail("pivot.side", "debe ser 0 o 1 si hay pivote pendiente");
        }
    }
    const bool newActionSelfSwitch = OptBool(root, "actionSelfSwitch", "", false);

    // 8) RNG: se valida aqui y se aplica al final (cuando todo lo demas ya es valido).
    const Json& rngJ = Require(root, "rng", "");
    ExpectObject(rngJ, "rng");
    RngState rs;
    rs.kind = RequireString(rngJ, "kind", "rng");
    if (rs.kind == "prng") {
        const std::string hex = RequireString(rngJ, "state", "rng");
        if (hex.size() != 16) Fail("rng.state", "se esperaba un hexadecimal de 16 digitos");
        uint64_t v = 0;
        for (char c : hex) {
            int d = -1;
            if (c >= '0' && c <= '9') d = c - '0';
            else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
            else if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
            if (d < 0) Fail("rng.state", "hexadecimal invalido");
            v = (v << 4) | static_cast<uint64_t>(d);
        }
        if (v == 0) Fail("rng.state", "el estado del PRNG no puede ser 0");
        rs.prngState = v;
    } else if (rs.kind == "scripted") {
        const Json& vals = Require(rngJ, "values", "rng");
        const std::string vp = "rng.values";
        ExpectArray(vals, vp);
        rs.scriptValues.reserve(vals.arr.size());
        for (size_t i = 0; i < vals.arr.size(); ++i) {
            rs.scriptValues.push_back(ExpectInt(vals.arr[i], vp + "[" + std::to_string(i) + "]",
                                               std::numeric_limits<int>::min(), std::numeric_limits<int>::max()));
        }
        rs.scriptOverdraws = RequireInt(rngJ, "overdraws", "rng", 0, std::numeric_limits<int>::max());
    } else {
        Fail("rng.kind", "tipo de RNG desconocido '" + rs.kind + "'");
    }

    // 9) Aplicar (todo ya validado).
    team[0] = std::move(newTeam[0]);
    team[1] = std::move(newTeam[1]);
    for (int s = 0; s < 2; ++s) {
        active[s] = newActive[s];
        Choice c;
        c.kind = newChosen[s].kind == 1 ? ChoiceKind::Move : (newChosen[s].kind == 2 ? ChoiceKind::Switch : ChoiceKind::None);
        c.index = newChosen[s].index;
        chosen[s] = c;
        pendingMove[s] = newPendingMove[s];
        turnMoveResult[s] = newTmr[s];
        sides[s].stealthrock = newSides[s].stealthrock;
        sides[s].spikes = newSides[s].spikes;
        sides[s].toxicspikes = newSides[s].toxicspikes;
        sides[s].stickyweb = newSides[s].stickyweb;
        sides[s].reflectTurns = newSides[s].reflectTurns;
        sides[s].lightScreenTurns = newSides[s].lightScreenTurns;
        sides[s].auroraVeilTurns = newSides[s].auroraVeilTurns;
        sides[s].order = std::move(newSides[s].order);
    }
    turnCount = newTurn;
    winner = newWinner;
    weather = newWeather;
    weatherTurns = newWeatherTurns;
    terrain = newTerrain;
    terrainTurns = newTerrainTurns;
    pivotPending = newPivotPending;
    pivotSide = newPivotSide;
    pivotRemaining = std::move(newPivotRemaining);
    actionSelfSwitch = newActionSelfSwitch;
    events.clear();

    // 10) RNG externo: ultimo paso; si el RNG no acepta el estado se lanza sin haberlo modificado.
    if (!rng.SetRngState(rs)) {
        throw std::runtime_error("SaveState v1: rng: el RNG externo no acepta el estado serializado (kind '" + rs.kind + "')");
    }
}

void Battle::LoadFromSave(const Json& root, bool allowDataMismatch) {
    ApplyBattleState(root, allowDataMismatch);
}

std::string Battle::Serialize() const {
    return JsonToString(CollectBattleState());
}

Battle Battle::Restore(const CcData& data, const std::string& json, IBattleRng& rng, bool allowDataMismatch) {
    Json root;
    try {
        root = ParseJson(json);
    } catch (const std::exception& e) {
        throw std::runtime_error(std::string("SaveState v1: JSON invalido: ") + e.what());
    }
    Battle b(data, std::vector<BattlePokemon>{}, std::vector<BattlePokemon>{}, rng);
    b.LoadFromSave(root, allowDataMismatch);
    return b;
}

} // namespace cc
