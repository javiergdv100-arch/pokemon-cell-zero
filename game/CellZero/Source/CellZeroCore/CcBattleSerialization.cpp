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

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <map>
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
    o.obj["lastTurnMoveSucceeded"] = MakeBool(p.lastTurnMoveSucceeded);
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
    // M1l-a: sustituto/escudos/stall/lastMove/activeTurns y placeholders M1l-b (opcionales en v1 al leer).
    o.obj["sub"] = MakeNum(p.subHp);
    o.obj["protectKind"] = MakeStr(p.protectKind);
    o.obj["stallTurns"] = MakeNum(p.stallTurns);
    o.obj["stallCounter"] = MakeNum(p.stallCounter);
    o.obj["lastMoveId"] = MakeStr(p.lastMoveId);
    o.obj["activeTurns"] = MakeNum(p.activeTurns);
    o.obj["leechSeed"] = MakeBool(p.leechSeed);
    o.obj["partialTrapTurns"] = MakeNum(p.partialTrapTurns);
    o.obj["partialTrapMove"] = MakeStr(p.partialTrapMove);
    o.obj["partialTrapDivisor"] = MakeNum(p.partialTrapDivisor);
    o.obj["partialTrapSourceSide"] = MakeNum(p.partialTrapSourceSide);
    o.obj["partialTrapSourceTeam"] = MakeNum(p.partialTrapSourceTeam);
    // M1k: formas especiales (Mega/Primal/Ultra/Tera), Dynamax/G-Max y volatiles de Z/Tailwind.
    o.obj["baseSpeciesId"] = MakeStr(p.baseSpeciesId);
    o.obj["megaFormId"] = MakeStr(p.megaFormId);
    o.obj["teraType"] = MakeStr(p.teraType);
    o.obj["teraTypeActive"] = MakeStr(p.teraTypeActive);
    o.obj["terastallized"] = MakeBool(p.terastallized);
    o.obj["megad"] = MakeBool(p.megad);
    o.obj["primal"] = MakeBool(p.primal);
    o.obj["gigantamaxFactor"] = MakeBool(p.gigantamaxFactor);
    o.obj["dynamaxed"] = MakeBool(p.dynamaxed);
    o.obj["dynamaxTurns"] = MakeNum(p.dynamaxTurns);
    o.obj["dynamaxLevel"] = MakeNum(p.dynamaxLevel);
    o.obj["baseMaxHp"] = MakeNum(p.baseMaxHp);
    Json stellar = MakeArr();
    for (bool b : p.stellarBoosted) stellar.arr.push_back(MakeBool(b));
    o.obj["stellarBoosted"] = stellar;
    o.obj["gmaxChiStrikeLayers"] = MakeNum(p.gmaxChiStrikeLayers);
    o.obj["followMe"] = MakeBool(p.followMe);
    o.obj["tailwind"] = MakeBool(p.tailwind);
    o.obj["lastMoveBaseId"] = MakeStr(p.lastMoveBaseId);
    o.obj["lastMoveWasZ"] = MakeBool(p.lastMoveWasZ);
    o.obj["lastMoveWasMax"] = MakeBool(p.lastMoveWasMax);
    // M1l-b: volatiles de control, Curse, Perish Song, Yawn y Destiny Bond.
    o.obj["cursed"] = MakeBool(p.cursed);
    o.obj["tauntTurns"] = MakeNum(p.tauntTurns);
    o.obj["encoreMoveId"] = MakeStr(p.encoreMoveId);
    o.obj["encoreTurns"] = MakeNum(p.encoreTurns);
    o.obj["disableMoveId"] = MakeStr(p.disableMoveId);
    o.obj["disableTurns"] = MakeNum(p.disableTurns);
    o.obj["torment"] = MakeBool(p.torment);
    o.obj["imprison"] = MakeBool(p.imprison);
    o.obj["perishTurns"] = MakeNum(p.perishTurns);
    o.obj["yawnTurns"] = MakeNum(p.yawnTurns);
    o.obj["destinyBond"] = MakeBool(p.destinyBond);
    // M1l-d: volatiles de turno / Stockpile / Fling / Counter / Mirror Coat.
    o.obj["stockpileLayers"] = MakeNum(p.stockpileLayers);
    o.obj["stockpileDefDebt"] = MakeNum(p.stockpileDefDebt);
    o.obj["stockpileSpdDebt"] = MakeNum(p.stockpileSpdDebt);
    o.obj["counterArmed"] = MakeBool(p.counterArmed);
    o.obj["counterDamage"] = MakeNum(p.counterDamage);
    o.obj["counterHasTarget"] = MakeBool(p.counterHasTarget);
    o.obj["mirrorCoatArmed"] = MakeBool(p.mirrorCoatArmed);
    o.obj["mirrorCoatDamage"] = MakeNum(p.mirrorCoatDamage);
    o.obj["mirrorCoatHasTarget"] = MakeBool(p.mirrorCoatHasTarget);
    o.obj["lastDamagedByDamage"] = MakeNum(p.lastDamagedByDamage);
    o.obj["lastDamagedByThisTurn"] = MakeBool(p.lastDamagedByThisTurn);
    o.obj["flingPending"] = MakeBool(p.flingPending);
    // M1m: estado multi-ranura / apoyo.
    o.obj["lastMoveTargetSide"] = MakeNum(p.lastMoveTargetSide);
    o.obj["lastMoveTargetSlot"] = MakeNum(p.lastMoveTargetSlot);
    o.obj["lastMoveTargetLoc"] = MakeNum(p.lastMoveTargetLoc);
    o.obj["helpingHandStacks"] = MakeNum(p.helpingHandStacks);
    o.obj["ragePowder"] = MakeBool(p.ragePowder);
    o.obj["followMeOrder"] = MakeNum(p.followMeOrder);
    o.obj["ragePowderOrder"] = MakeNum(p.ragePowderOrder);
    o.obj["allySwitchCounter"] = MakeNum(p.allySwitchCounter);
    o.obj["allySwitchTurns"] = MakeNum(p.allySwitchTurns);
    Json mask = MakeArr();
    mask.arr.push_back(MakeNum(p.attackedByMask[0]));
    mask.arr.push_back(MakeNum(p.attackedByMask[1]));
    o.obj["attackedByMask"] = mask;
    o.obj["lastFoeAttackerSide"] = MakeNum(p.lastFoeAttackerSide);
    o.obj["lastFoeAttackerSlot"] = MakeNum(p.lastFoeAttackerSlot);
    o.obj["leechSeedSourceSide"] = MakeNum(p.leechSeedSourceSide);
    o.obj["leechSeedSourceSlot"] = MakeNum(p.leechSeedSourceSlot);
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

// Mismos 19 tipos Tera validos que Battle::IsValidTeraType (18 tipos + stellar).
bool ValidTeraType(const std::string& type) {
    static const char* types[19] = {"bug", "dark", "dragon", "electric", "fairy", "fighting", "fire", "flying", "ghost",
                                    "grass", "ground", "ice", "normal", "poison", "psychic", "rock", "steel", "water",
                                    "stellar"};
    for (const char* t : types) {
        if (type == t) return true;
    }
    return false;
}

// Cadena opcional que, si no esta vacia, debe ser un tipo Tera valido.
std::string OptTeraType(const Json& o, const char* key, const std::string& path, const std::string& def, bool allowEmpty) {
    const Json* v = o.Find(key);
    if (!v) return def;
    const std::string p = JoinPath(path, key);
    const std::string s = ExpectString(*v, p);
    if (s.empty() && allowEmpty) return s;
    if (!ValidTeraType(s)) Fail(p, "tipo Tera desconocido '" + s + "'");
    return s;
}

std::string OptStatusString(const Json& o, const char* key, const std::string& path, const std::string& def) {
    const Json* v = o.Find(key);
    if (!v) return def;
    const std::string p = JoinPath(path, key);
    const std::string s = ExpectString(*v, p);
    if (!s.empty() && s != "brn" && s != "par" && s != "psn" && s != "tox" && s != "slp" && s != "frz") {
        Fail(p, "estado desconocido '" + s + "'");
    }
    return s;
}

Json IntMapToJson(const std::map<std::string, int>& m) {
    Json o = MakeObj();
    for (const auto& kv : m) o.obj[kv.first] = MakeNum(kv.second);
    return o;
}

std::map<std::string, int> ReadIntMapField(const Json& o, const char* key, const std::string& path) {
    const Json* v = o.Find(key);
    if (!v) return {};
    const std::string p = JoinPath(path, key);
    ExpectObject(*v, p);
    std::map<std::string, int> out;
    for (const auto& kv : v->obj) out[kv.first] = ExpectInt(kv.second, p + "." + kv.first, -1000000, 1000000);
    return out;
}

Json StringArrayToJson(const std::vector<std::string>& v) {
    Json a = MakeArr();
    for (const std::string& s : v) a.arr.push_back(MakeStr(s));
    return a;
}

std::vector<std::string> ReadStringArrayField(const Json& o, const char* key, const std::string& path) {
    const Json* v = o.Find(key);
    if (!v) return {};
    const std::string p = JoinPath(path, key);
    ExpectArray(*v, p);
    std::vector<std::string> out;
    for (size_t i = 0; i < v->arr.size(); ++i) out.push_back(ExpectString(v->arr[i], p + "[" + std::to_string(i) + "]"));
    return out;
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
    // M1l-a (be5ea74): exito real del movimiento anterior (Metronome); opcional en v1, default false.
    p.lastTurnMoveSucceeded = OptBool(o, "lastTurnMoveSucceeded", path, false);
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

    // Campos M1l-a (opcionales en v1; por defecto los mismos valores que BattlePokemon en CcBattle.h).
    // sub = PS restantes del sustituto (-1 sin sustituto; 0..stats.hp; al crearse es floor(maxPS/4), que
    // puede ser 0 si maxPS < 4).
    p.subHp = OptInt(o, "sub", path, -1, -1, p.stats[StatHp]);
    p.protectKind = OptString(o, "protectKind", path, "");
    if (!p.protectKind.empty() && p.protectKind != "protect" && p.protectKind != "banefulbunker" &&
        p.protectKind != "kingsshield" && p.protectKind != "spikyshield" && p.protectKind != "obstruct" &&
        p.protectKind != "burningbulwark" && p.protectKind != "silktrap" && p.protectKind != "endure" &&
        p.protectKind != "maxguard") { // maxguard anadido por M1k
        Fail(path + ".protectKind", "escudo desconocido '" + p.protectKind + "'");
    }
    p.stallTurns = OptInt(o, "stallTurns", path, 0, 0, 1000000);
    p.stallCounter = OptInt(o, "stallCounter", path, 0, 0, 1000000);
    if (p.stallTurns == 0) {
        if (p.stallCounter != 0) Fail(path + ".stallCounter", "debe ser 0 si stallTurns == 0");
    } else {
        const bool validCounter = p.stallCounter == 3 || p.stallCounter == 9 || p.stallCounter == 27 ||
                                  p.stallCounter == 81 || p.stallCounter == 243 || p.stallCounter == 729;
        if (!validCounter) Fail(path + ".stallCounter", "valor " + std::to_string(p.stallCounter) +
                                                             " invalido con stallTurns > 0 (validos: 3, 9, 27, 81, 243, 729)");
    }
    p.lastMoveId = OptString(o, "lastMoveId", path, "");
    if (!p.lastMoveId.empty() && data.moves.find(p.lastMoveId) == data.moves.end()) {
        Fail(path + ".lastMoveId", "movimiento desconocido '" + p.lastMoveId + "'");
    }
    p.activeTurns = OptInt(o, "activeTurns", path, 0, 0, 100000000);
    p.leechSeed = OptBool(o, "leechSeed", path, false);
    p.partialTrapTurns = OptInt(o, "partialTrapTurns", path, 0, 0, 1000000);
    p.partialTrapMove = OptString(o, "partialTrapMove", path, "");
    if (!p.partialTrapMove.empty() && data.moves.find(p.partialTrapMove) == data.moves.end()) {
        Fail(path + ".partialTrapMove", "movimiento desconocido '" + p.partialTrapMove + "'");
    }
    p.partialTrapDivisor = OptInt(o, "partialTrapDivisor", path, 8, 6, 8);
    if (p.partialTrapDivisor != 6 && p.partialTrapDivisor != 8) {
        Fail(path + ".partialTrapDivisor", "debe ser 6 u 8");
    }
    p.partialTrapSourceSide = OptInt(o, "partialTrapSourceSide", path, -1, -1, 1);
    p.partialTrapSourceTeam = OptInt(o, "partialTrapSourceTeam", path, -1, -1, 5);

    // Campos M1k (opcionales en v1; defaults que reproducen un Pokemon normal sin gimmick).
    p.baseSpeciesId = OptString(o, "baseSpeciesId", path, "");
    if (p.baseSpeciesId.empty()) {
        p.baseSpeciesId = p.speciesId;
    } else if (data.species.find(p.baseSpeciesId) == data.species.end()) {
        Fail(path + ".baseSpeciesId", "especie desconocida '" + p.baseSpeciesId + "'");
    }
    p.megaFormId = OptString(o, "megaFormId", path, "");
    if (!p.megaFormId.empty() && data.species.find(p.megaFormId) == data.species.end()) {
        Fail(path + ".megaFormId", "especie desconocida '" + p.megaFormId + "'");
    }
    if (const Json* tt = o.Find("teraType")) {
        p.teraType = ExpectString(*tt, path + ".teraType");
        if (!ValidTeraType(p.teraType)) Fail(path + ".teraType", "tipo Tera desconocido '" + p.teraType + "'");
    } else {
        const SpeciesData& bsp = data.Species(p.baseSpeciesId);
        p.teraType = bsp.types.empty() ? "normal" : bsp.types[0];
    }
    p.terastallized = OptBool(o, "terastallized", path, false);
    p.teraTypeActive = OptTeraType(o, "teraTypeActive", path, "", true);
    if (p.terastallized && p.teraTypeActive.empty()) Fail(path + ".teraTypeActive", "requerido si terastallized=true");
    if (!p.terastallized && !p.teraTypeActive.empty()) Fail(path + ".terastallized", "debe ser true si teraTypeActive no esta vacio");
    p.megad = OptBool(o, "megad", path, false);
    p.primal = OptBool(o, "primal", path, false);
    p.gigantamaxFactor = OptBool(o, "gigantamaxFactor", path, false);
    p.dynamaxed = OptBool(o, "dynamaxed", path, false);
    p.dynamaxTurns = OptInt(o, "dynamaxTurns", path, 0, 0, 3);
    if (!p.dynamaxed && p.dynamaxTurns != 0) Fail(path + ".dynamaxTurns", "debe ser 0 si dynamaxed=false");
    p.dynamaxLevel = OptInt(o, "dynamaxLevel", path, 10, 0, 10);
    p.baseMaxHp = OptInt(o, "baseMaxHp", path, p.stats[StatHp], 1, p.stats[StatHp]);
    if (!p.dynamaxed && p.baseMaxHp != p.stats[StatHp]) {
        Fail(path + ".baseMaxHp", "debe coincidir con stats.hp si dynamaxed=false");
    }
    p.stellarBoosted.fill(false);
    if (const Json* sb = o.Find("stellarBoosted")) {
        const std::string pth = path + ".stellarBoosted";
        ExpectArray(*sb, pth);
        if (sb->arr.size() != 19) Fail(pth, "se esperaban 19 booleanos (hay " + std::to_string(sb->arr.size()) + ")");
        for (size_t i = 0; i < 19; ++i) p.stellarBoosted[i] = ExpectBool(sb->arr[i], pth + "[" + std::to_string(i) + "]");
    }
    p.gmaxChiStrikeLayers = OptInt(o, "gmaxChiStrikeLayers", path, 0, 0, 3);
    p.followMe = OptBool(o, "followMe", path, false);
    p.tailwind = OptBool(o, "tailwind", path, false);
    p.lastMoveBaseId = OptString(o, "lastMoveBaseId", path, "");
    if (!p.lastMoveBaseId.empty() && data.moves.find(p.lastMoveBaseId) == data.moves.end()) {
        Fail(path + ".lastMoveBaseId", "movimiento desconocido '" + p.lastMoveBaseId + "'");
    }
    p.lastMoveWasZ = OptBool(o, "lastMoveWasZ", path, false);
    p.lastMoveWasMax = OptBool(o, "lastMoveWasMax", path, false);

    // Campos M1l-b (opcionales en v1; por defecto los mismos valores que BattlePokemon en CcBattle.h).
    p.cursed = OptBool(o, "cursed", path, false);
    p.tauntTurns = OptInt(o, "tauntTurns", path, 0, 0, 4);
    p.encoreTurns = OptInt(o, "encoreTurns", path, 0, 0, 4);
    p.encoreMoveId = OptString(o, "encoreMoveId", path, "");
    if (!p.encoreMoveId.empty() && data.moves.find(p.encoreMoveId) == data.moves.end()) {
        Fail(path + ".encoreMoveId", "movimiento desconocido '" + p.encoreMoveId + "'");
    }
    if (p.encoreTurns > 0 && p.encoreMoveId.empty()) Fail(path + ".encoreMoveId", "requerido si encoreTurns > 0");
    if (p.encoreTurns == 0 && !p.encoreMoveId.empty()) Fail(path + ".encoreTurns", "debe ser > 0 si encoreMoveId no esta vacio");
    p.disableTurns = OptInt(o, "disableTurns", path, 0, 0, 5);
    p.disableMoveId = OptString(o, "disableMoveId", path, "");
    if (!p.disableMoveId.empty() && data.moves.find(p.disableMoveId) == data.moves.end()) {
        Fail(path + ".disableMoveId", "movimiento desconocido '" + p.disableMoveId + "'");
    }
    if (p.disableTurns > 0 && p.disableMoveId.empty()) Fail(path + ".disableMoveId", "requerido si disableTurns > 0");
    if (p.disableTurns == 0 && !p.disableMoveId.empty()) Fail(path + ".disableTurns", "debe ser > 0 si disableMoveId no esta vacio");
    p.torment = OptBool(o, "torment", path, false);
    p.imprison = OptBool(o, "imprison", path, false);
    p.perishTurns = OptInt(o, "perishTurns", path, 0, 0, 4);
    p.yawnTurns = OptInt(o, "yawnTurns", path, 0, 0, 2);
    p.destinyBond = OptBool(o, "destinyBond", path, false);

    // M1l-d (opcionales en v1; defaults de BattlePokemon).
    p.stockpileLayers = OptInt(o, "stockpileLayers", path, 0, 0, 3);
    p.stockpileDefDebt = OptInt(o, "stockpileDefDebt", path, 0, -100, 100);
    p.stockpileSpdDebt = OptInt(o, "stockpileSpdDebt", path, 0, -100, 100);
    p.counterArmed = OptBool(o, "counterArmed", path, false);
    p.counterDamage = OptInt(o, "counterDamage", path, 0, 0, 1000000);
    p.counterHasTarget = OptBool(o, "counterHasTarget", path, false);
    p.mirrorCoatArmed = OptBool(o, "mirrorCoatArmed", path, false);
    p.mirrorCoatDamage = OptInt(o, "mirrorCoatDamage", path, 0, 0, 1000000);
    p.mirrorCoatHasTarget = OptBool(o, "mirrorCoatHasTarget", path, false);
    p.lastDamagedByDamage = OptInt(o, "lastDamagedByDamage", path, 0, 0, 1000000);
    p.lastDamagedByThisTurn = OptBool(o, "lastDamagedByThisTurn", path, false);
    p.flingPending = OptBool(o, "flingPending", path, false);
    // M1m (opcionales; defaults de BattlePokemon).
    p.lastMoveTargetSide = OptInt(o, "lastMoveTargetSide", path, -1, -1, 1);
    p.lastMoveTargetSlot = OptInt(o, "lastMoveTargetSlot", path, -1, -1, 2);
    p.lastMoveTargetLoc = OptInt(o, "lastMoveTargetLoc", path, 0, -3, 3);
    p.helpingHandStacks = OptInt(o, "helpingHandStacks", path, 0, 0, 2);
    p.ragePowder = OptBool(o, "ragePowder", path, false);
    p.followMeOrder = OptInt(o, "followMeOrder", path, 0, 0, 100000000);
    p.ragePowderOrder = OptInt(o, "ragePowderOrder", path, 0, 0, 100000000);
    p.allySwitchCounter = OptInt(o, "allySwitchCounter", path, 0, 0, 729);
    p.allySwitchTurns = OptInt(o, "allySwitchTurns", path, 0, 0, 2);
    if (const Json* mask = o.Find("attackedByMask")) {
        const std::string mp = path + ".attackedByMask";
        ExpectArray(*mask, mp);
        if (mask->arr.size() != 2) Fail(mp, "se esperaban 2 enteros (hay " + std::to_string(mask->arr.size()) + ")");
        for (size_t i = 0; i < 2; ++i) p.attackedByMask[i] = static_cast<uint8_t>(ExpectInt(mask->arr[i], mp + "[" + std::to_string(i) + "]", 0, 7));
    }
    p.lastFoeAttackerSide = OptInt(o, "lastFoeAttackerSide", path, -1, -1, 1);
    p.lastFoeAttackerSlot = OptInt(o, "lastFoeAttackerSlot", path, -1, -1, 2);
    p.leechSeedSourceSide = OptInt(o, "leechSeedSourceSide", path, -1, -1, 1);
    p.leechSeedSourceSlot = OptInt(o, "leechSeedSourceSlot", path, -1, -1, 2);

    return p;
}

// --- M1k: ActiveMove/MoveData/SecondaryData self-contained (pivotRemaining guarda su ActiveMove) ---
// El MoveData de un ActiveMove puede ser una copia modificada (Z/Max/Tera/Sheer Force), asi que se serializa
// completo en vez de reconstruirlo desde CcData. Todos los campos son opcionales al leer con los defaults de
// MoveData/SecondaryData; si aparecen se validan tipo y rango.

Json CollectSecondary(const SecondaryData& s) {
    Json o = MakeObj();
    o.obj["boosts"] = IntMapToJson(s.boosts);
    o.obj["chance"] = MakeNum(s.chance);
    o.obj["hasSelf"] = MakeBool(s.hasSelf);
    o.obj["present"] = MakeBool(s.present);
    o.obj["selfBoosts"] = IntMapToJson(s.selfBoosts);
    o.obj["status"] = MakeStr(s.status);
    o.obj["volatileStatus"] = MakeStr(s.volatileStatus);
    return o;
}

SecondaryData ApplySecondary(const Json& o, const std::string& path) {
    ExpectObject(o, path);
    SecondaryData s;
    s.chance = OptInt(o, "chance", path, 100, 0, 10000);
    s.status = OptStatusString(o, "status", path, "");
    s.volatileStatus = OptString(o, "volatileStatus", path, "");
    s.boosts = ReadIntMapField(o, "boosts", path);
    s.selfBoosts = ReadIntMapField(o, "selfBoosts", path);
    s.present = OptBool(o, "present", path, false);
    s.hasSelf = OptBool(o, "hasSelf", path, false);
    return s;
}

Json CollectMoveData(const MoveData& m) {
    Json o = MakeObj();
    o.obj["accuracy"] = MakeNum(m.accuracy);
    o.obj["basePower"] = MakeNum(m.basePower);
    o.obj["basePowerCallback"] = MakeBool(m.basePowerCallback);
    o.obj["bite"] = MakeBool(m.bite);
    o.obj["boosts"] = IntMapToJson(m.boosts);
    o.obj["breaksProtect"] = MakeBool(m.breaksProtect);
    o.obj["breaksScreens"] = MakeBool(m.breaksScreens);
    o.obj["bullet"] = MakeBool(m.bullet);
    o.obj["bypassSub"] = MakeBool(m.bypassSub);
    o.obj["category"] = MakeStr(m.category);
    o.obj["contact"] = MakeBool(m.contact);
    o.obj["critRatio"] = MakeNum(m.critRatio);
    o.obj["defrost"] = MakeBool(m.defrost);
    o.obj["drainDen"] = MakeNum(m.drainDen);
    o.obj["drainNum"] = MakeNum(m.drainNum);
    o.obj["failEncore"] = MakeBool(m.failEncore);
    o.obj["fixedDamage"] = MakeNum(m.fixedDamage);
    o.obj["hasAccuracy"] = MakeBool(m.hasAccuracy);
    o.obj["hasZMove"] = MakeBool(m.hasZMove);
    o.obj["healDen"] = MakeNum(m.healDen);
    o.obj["healNum"] = MakeNum(m.healNum);
    o.obj["id"] = MakeStr(m.id);
    o.obj["ignoreDefensive"] = MakeBool(m.ignoreDefensive);
    o.obj["ignoreEvasion"] = MakeBool(m.ignoreEvasion);
    o.obj["ignoreImmunity"] = MakeBool(m.ignoreImmunity);
    o.obj["ignoreImmunityTypes"] = StringArrayToJson(m.ignoreImmunityTypes);
    o.obj["isMax"] = MakeBool(m.isMax);
    o.obj["isNonstandard"] = MakeStr(m.isNonstandard);
    o.obj["isZ"] = MakeBool(m.isZ);
    o.obj["maxMovePower"] = MakeNum(m.maxMovePower);
    o.obj["multiaccuracy"] = MakeBool(m.multiaccuracy);
    o.obj["multihitMax"] = MakeNum(m.multihitMax);
    o.obj["multihitMin"] = MakeNum(m.multihitMin);
    o.obj["nameEn"] = MakeStr(m.nameEn);
    o.obj["nameEs"] = MakeStr(m.nameEs);
    o.obj["nonGhostTarget"] = MakeStr(m.nonGhostTarget);
    o.obj["num"] = MakeNum(m.num);
    o.obj["ohko"] = MakeStr(m.ohko);
    o.obj["powder"] = MakeBool(m.powder);
    o.obj["pp"] = MakeNum(m.pp);
    o.obj["priority"] = MakeNum(m.priority);
    o.obj["protectFlag"] = MakeBool(m.protectFlag);
    o.obj["pulse"] = MakeBool(m.pulse);
    o.obj["punch"] = MakeBool(m.punch);
    o.obj["recoilDen"] = MakeNum(m.recoilDen);
    o.obj["recoilNum"] = MakeNum(m.recoilNum);
    o.obj["secondary"] = CollectSecondary(m.secondary);
    Json secs = MakeArr();
    for (const SecondaryData& s : m.secondaries) secs.arr.push_back(CollectSecondary(s));
    o.obj["secondaries"] = secs;
    o.obj["selfBoostBoosts"] = IntMapToJson(m.selfBoostBoosts);
    o.obj["selfBoosts"] = IntMapToJson(m.selfBoosts);
    o.obj["selfChance"] = MakeNum(m.selfChance);
    o.obj["selfSwitch"] = MakeBool(m.selfSwitch);
    o.obj["selfdestruct"] = MakeStr(m.selfdestruct);
    o.obj["selfVolatileStatus"] = MakeStr(m.selfVolatileStatus);
    o.obj["dance"] = MakeBool(m.dance);
    o.obj["smartTarget"] = MakeBool(m.smartTarget);
    o.obj["tracksTarget"] = MakeBool(m.tracksTarget);
    o.obj["shortDescEn"] = MakeStr(m.shortDescEn);
    o.obj["sideCondition"] = MakeStr(m.sideCondition);
    o.obj["slicing"] = MakeBool(m.slicing);
    o.obj["sound"] = MakeBool(m.sound);
    o.obj["stallingMove"] = MakeBool(m.stallingMove);
    o.obj["status"] = MakeStr(m.status);
    o.obj["target"] = MakeStr(m.target);
    o.obj["terrain"] = MakeStr(m.terrain);
    o.obj["thawsTarget"] = MakeBool(m.thawsTarget);
    o.obj["type"] = MakeStr(m.type);
    o.obj["volatileStatus"] = MakeStr(m.volatileStatus);
    o.obj["weather"] = MakeStr(m.weather);
    o.obj["willCrit"] = MakeNum(m.willCrit);
    o.obj["zMoveBasePower"] = MakeNum(m.zMoveBasePower);
    o.obj["zMoveBoost"] = IntMapToJson(m.zMoveBoost);
    o.obj["zMoveEffect"] = MakeStr(m.zMoveEffect);
    return o;
}

MoveData ApplyMoveData(const Json& o, const std::string& path) {
    ExpectObject(o, path);
    MoveData m;
    m.id = OptString(o, "id", path, "");
    m.nameEn = OptString(o, "nameEn", path, "");
    m.nameEs = OptString(o, "nameEs", path, "");
    m.type = OptString(o, "type", path, "");
    m.category = OptString(o, "category", path, "");
    if (!m.category.empty() && m.category != "Physical" && m.category != "Special" && m.category != "Status") {
        Fail(path + ".category", "categoria desconocida '" + m.category + "'");
    }
    m.num = OptInt(o, "num", path, 0, 0, 1000000);
    m.basePower = OptInt(o, "basePower", path, 0, 0, 100000);
    m.multihitMin = OptInt(o, "multihitMin", path, 1, 0, 1000);
    m.multihitMax = OptInt(o, "multihitMax", path, 1, 0, 1000);
    m.multiaccuracy = OptBool(o, "multiaccuracy", path, false);
    m.ignoreEvasion = OptBool(o, "ignoreEvasion", path, false);
    m.ignoreDefensive = OptBool(o, "ignoreDefensive", path, false);
    m.hasAccuracy = OptBool(o, "hasAccuracy", path, false);
    m.accuracy = OptInt(o, "accuracy", path, 0, 0, 10000);
    m.pp = OptInt(o, "pp", path, 0, 0, 10000);
    m.priority = OptInt(o, "priority", path, 0, -100, 100);
    m.target = OptString(o, "target", path, "");
    m.ignoreImmunity = OptBool(o, "ignoreImmunity", path, false);
    m.ignoreImmunityTypes = ReadStringArrayField(o, "ignoreImmunityTypes", path);
    m.status = OptStatusString(o, "status", path, "");
    m.volatileStatus = OptString(o, "volatileStatus", path, "");
    m.sideCondition = OptString(o, "sideCondition", path, "");
    m.weather = OptString(o, "weather", path, "");
    m.terrain = OptString(o, "terrain", path, "");
    m.selfSwitch = OptBool(o, "selfSwitch", path, false);
    m.breaksScreens = OptBool(o, "breaksScreens", path, false);
    m.boosts = ReadIntMapField(o, "boosts", path);
    m.selfBoosts = ReadIntMapField(o, "selfBoosts", path);
    m.selfChance = OptInt(o, "selfChance", path, -1, -1000, 10000);
    m.selfBoostBoosts = ReadIntMapField(o, "selfBoostBoosts", path);
    m.thawsTarget = OptBool(o, "thawsTarget", path, false);
    m.healNum = OptInt(o, "healNum", path, 0, 0, 10000);
    m.healDen = OptInt(o, "healDen", path, 1, 1, 10000);
    m.fixedDamage = OptInt(o, "fixedDamage", path, -1, -1000000, 1000000);
    m.failEncore = OptBool(o, "failEncore", path, false);
    m.drainNum = OptInt(o, "drainNum", path, 0, 0, 10000);
    m.drainDen = OptInt(o, "drainDen", path, 1, 1, 10000);
    m.recoilNum = OptInt(o, "recoilNum", path, 0, 0, 10000);
    m.recoilDen = OptInt(o, "recoilDen", path, 1, 1, 10000);
    m.defrost = OptBool(o, "defrost", path, false);
    m.contact = OptBool(o, "contact", path, false);
    m.bullet = OptBool(o, "bullet", path, false);
    m.sound = OptBool(o, "sound", path, false);
    m.punch = OptBool(o, "punch", path, false);
    m.bite = OptBool(o, "bite", path, false);
    m.pulse = OptBool(o, "pulse", path, false);
    m.slicing = OptBool(o, "slicing", path, false);
    m.powder = OptBool(o, "powder", path, false);
    m.protectFlag = OptBool(o, "protectFlag", path, false);
    m.bypassSub = OptBool(o, "bypassSub", path, false);
    m.stallingMove = OptBool(o, "stallingMove", path, false);
    m.breaksProtect = OptBool(o, "breaksProtect", path, false);
    m.nonGhostTarget = OptString(o, "nonGhostTarget", path, "");
    m.maxMovePower = OptInt(o, "maxMovePower", path, 0, 0, 100000);
    m.zMoveBasePower = OptInt(o, "zMoveBasePower", path, 0, 0, 100000);
    m.hasZMove = OptBool(o, "hasZMove", path, false);
    m.zMoveBoost = ReadIntMapField(o, "zMoveBoost", path);
    m.zMoveEffect = OptString(o, "zMoveEffect", path, "");
    m.basePowerCallback = OptBool(o, "basePowerCallback", path, false);
    m.selfVolatileStatus = OptString(o, "selfVolatileStatus", path, "");
    if (const Json* s = o.Find("secondary")) m.secondary = ApplySecondary(*s, path + ".secondary");
    if (const Json* secs = o.Find("secondaries")) {
        const std::string pth = path + ".secondaries";
        ExpectArray(*secs, pth);
        for (size_t i = 0; i < secs->arr.size(); ++i) {
            m.secondaries.push_back(ApplySecondary(secs->arr[i], pth + "[" + std::to_string(i) + "]"));
        }
    }
    m.shortDescEn = OptString(o, "shortDescEn", path, "");
    m.isNonstandard = OptString(o, "isNonstandard", path, "");
    m.isZ = OptBool(o, "isZ", path, false);
    m.isMax = OptBool(o, "isMax", path, false);
    m.critRatio = OptInt(o, "critRatio", path, 1, 0, 100);
    m.willCrit = OptInt(o, "willCrit", path, -1, -1, 1);
    m.ohko = OptString(o, "ohko", path, "");
    m.selfdestruct = OptString(o, "selfdestruct", path, "");
    m.dance = OptBool(o, "dance", path, false);
    m.smartTarget = OptBool(o, "smartTarget", path, false);
    m.tracksTarget = OptBool(o, "tracksTarget", path, false);
    return m;
}

Json CollectActiveMove(const ActiveMove& am) {
    Json o = MakeObj();
    o.obj["actionPriority"] = MakeNum(am.actionPriority);
    o.obj["baseMoveId"] = MakeStr(am.baseMoveId);
    o.obj["bypassProtect"] = MakeBool(am.bypassProtect);
    o.obj["ignoreAbility"] = MakeBool(am.ignoreAbility);
    o.obj["isGMax"] = MakeBool(am.isGMax);
    o.obj["isMax"] = MakeBool(am.isMax);
    o.obj["isMaxGuard"] = MakeBool(am.isMaxGuard);
    o.obj["isSpecificZ"] = MakeBool(am.isSpecificZ);
    o.obj["isZ"] = MakeBool(am.isZ);
    o.obj["isZOrMaxPowered"] = MakeBool(am.isZOrMaxPowered);
    o.obj["isZStatus"] = MakeBool(am.isZStatus);
    o.obj["move"] = CollectMoveData(am.move);
    o.obj["sheerForce"] = MakeBool(am.sheerForce);
    o.obj["teraBlastStellarDrop"] = MakeBool(am.teraBlastStellarDrop);
    return o;
}

ActiveMove ApplyActiveMove(const CcData& data, const Json& o, const std::string& path) {
    ExpectObject(o, path);
    ActiveMove am;
    am.move = ApplyMoveData(Require(o, "move", path), path + ".move");
    am.baseMoveId = OptString(o, "baseMoveId", path, "");
    if (!am.baseMoveId.empty() && data.moves.find(am.baseMoveId) == data.moves.end()) {
        Fail(path + ".baseMoveId", "movimiento desconocido '" + am.baseMoveId + "'");
    }
    am.isZ = OptBool(o, "isZ", path, false);
    am.isSpecificZ = OptBool(o, "isSpecificZ", path, false);
    am.isZStatus = OptBool(o, "isZStatus", path, false);
    am.isMax = OptBool(o, "isMax", path, false);
    am.isGMax = OptBool(o, "isGMax", path, false);
    am.isMaxGuard = OptBool(o, "isMaxGuard", path, false);
    am.isZOrMaxPowered = OptBool(o, "isZOrMaxPowered", path, false);
    am.bypassProtect = OptBool(o, "bypassProtect", path, false);
    am.actionPriority = OptInt(o, "actionPriority", path, 0, -100, 100);
    am.sheerForce = OptBool(o, "sheerForce", path, false);
    am.ignoreAbility = OptBool(o, "ignoreAbility", path, false);
    am.teraBlastStellarDrop = OptBool(o, "teraBlastStellarDrop", path, false);
    return am;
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
    root.obj["extremeWeatherSource"] = MakeNum(extremeWeatherSource);
    root.obj["terrain"] = MakeStr(TerrainCode(terrain));
    root.obj["terrainTurns"] = MakeNum(terrainTurns);

    Json activeJ = MakeArr();
    activeJ.arr.push_back(MakeNum(active[0][0]));
    activeJ.arr.push_back(MakeNum(active[1][0]));
    root.obj["active"] = activeJ;

    auto choiceToJson = [](const Choice& ch) {
        const char* kind = ch.kind == ChoiceKind::Move ? "move"
                         : (ch.kind == ChoiceKind::Switch ? "switch"
                         : (ch.kind == ChoiceKind::Shift ? "shift" : "none"));
        Json c = MakeObj();
        c.obj["kind"] = MakeStr(kind);
        c.obj["index"] = MakeNum(ch.index);
        c.obj["targetSide"] = MakeNum(ch.targetSide);
        c.obj["targetSlot"] = MakeNum(ch.targetSlot);
        c.obj["mega"] = MakeBool(ch.mega);
        c.obj["zmove"] = MakeBool(ch.zmove);
        c.obj["tera"] = MakeBool(ch.tera);
        c.obj["dynamax"] = MakeBool(ch.dynamax);
        c.obj["teraType"] = MakeStr(ch.teraType);
        return c;
    };
    Json chosenJ = MakeArr();
    for (int s = 0; s < 2; ++s) chosenJ.arr.push_back(choiceToJson(chosen[s][0]));
    root.obj["chosen"] = chosenJ;

    // M1k: gimmick declarada para el proximo Step (copia en chosen[] al elegir movimiento) y cupos usados.
    auto gimmickToJson = [](const GimmickChoice& gc) {
        Json g = MakeObj();
        g.obj["mega"] = MakeBool(gc.mega);
        g.obj["zmove"] = MakeBool(gc.zmove);
        g.obj["tera"] = MakeBool(gc.tera);
        g.obj["dynamax"] = MakeBool(gc.dynamax);
        g.obj["teraType"] = MakeStr(gc.teraType);
        return g;
    };
    Json pendingGimmickJ = MakeArr();
    for (int s = 0; s < 2; ++s) pendingGimmickJ.arr.push_back(gimmickToJson(pendingGimmick[s][0]));
    root.obj["pendingGimmick"] = pendingGimmickJ;

    auto boolPairToJson = [](const bool pair[2]) {
        Json a = MakeArr();
        a.arr.push_back(MakeBool(pair[0]));
        a.arr.push_back(MakeBool(pair[1]));
        return a;
    };
    root.obj["megaUsed"] = boolPairToJson(megaUsed);
    root.obj["dynamaxUsed"] = boolPairToJson(dynamaxUsed);
    root.obj["teraUsed"] = boolPairToJson(teraUsed);
    root.obj["zMoveUsed"] = boolPairToJson(zMoveUsed);

    Json pendingJ = MakeArr();
    pendingJ.arr.push_back(MakeBool(pendingMove[0][0]));
    pendingJ.arr.push_back(MakeBool(pendingMove[1][0]));
    root.obj["pendingMove"] = pendingJ;

    Json tmrJ = MakeArr();
    tmrJ.arr.push_back(MakeNum(turnMoveResult[0][0]));
    tmrJ.arr.push_back(MakeNum(turnMoveResult[1][0]));
    root.obj["turnMoveResult"] = tmrJ;

    root.obj["actionSelfSwitch"] = MakeBool(actionSelfSwitch);

    Json pivotJ = MakeObj();
    pivotJ.obj["pending"] = MakeBool(pivotPending);
    pivotJ.obj["side"] = MakeNum(pivotSide);
    Json remainingJ = MakeArr();
    for (const PendingMove& pm : pivotRemaining) {
        Json item = MakeObj();
        item.obj["side"] = MakeNum(pm.side);
        item.obj["index"] = MakeNum(pm.index);
        item.obj["activeMove"] = CollectActiveMove(pm.am);
        remainingJ.arr.push_back(item);
    }
    pivotJ.obj["remaining"] = remainingJ;
    root.obj["pivot"] = pivotJ;

    // M1m: estado multi-ranura (solo se emite fuera de singles para conservar intacto el snapshot singles v1).
    if (format != cc::Format::Singles) {
        Json m = MakeObj();
        m.obj["activePerHalf"] = MakeNum(activePerHalf);
        Json mActiveJ = MakeArr();
        Json mChosenJ = MakeArr();
        Json mGimmickJ = MakeArr();
        Json mPendingMoveJ = MakeArr();
        Json mTmrJ = MakeArr();
        Json mReplJ = MakeArr();
        for (int s = 0; s < 2; ++s) {
            Json aRow = MakeArr(), cRow = MakeArr(), gRow = MakeArr(), pmRow = MakeArr(), tmRow = MakeArr(), rdRow = MakeArr();
            for (int sl = 0; sl < activePerHalf; ++sl) {
                aRow.arr.push_back(MakeNum(active[s][sl]));
                cRow.arr.push_back(choiceToJson(chosen[s][sl]));
                gRow.arr.push_back(gimmickToJson(pendingGimmick[s][sl]));
                pmRow.arr.push_back(MakeBool(pendingMove[s][sl]));
                tmRow.arr.push_back(MakeNum(turnMoveResult[s][sl]));
                rdRow.arr.push_back(MakeBool(replacementDone[s][sl]));
            }
            mActiveJ.arr.push_back(aRow);
            mChosenJ.arr.push_back(cRow);
            mGimmickJ.arr.push_back(gRow);
            mPendingMoveJ.arr.push_back(pmRow);
            mTmrJ.arr.push_back(tmRow);
            mReplJ.arr.push_back(rdRow);
        }
        m.obj["active"] = mActiveJ;
        m.obj["chosen"] = mChosenJ;
        m.obj["pendingGimmick"] = mGimmickJ;
        m.obj["pendingMove"] = mPendingMoveJ;
        m.obj["turnMoveResult"] = mTmrJ;
        m.obj["replacementDone"] = mReplJ;
        Json partyJ = MakeArr();
        for (int s = 0; s < 2; ++s) {
            Json row = MakeArr();
            for (int idx : partyOrder[s]) row.arr.push_back(MakeNum(idx));
            partyJ.arr.push_back(row);
        }
        m.obj["partyOrder"] = partyJ;
        m.obj["pivotSlot"] = MakeNum(pivotSlot);
        m.obj["actionSelfSwitchSide"] = MakeNum(actionSelfSwitchSide);
        m.obj["actionSelfSwitchSlot"] = MakeNum(actionSelfSwitchSlot);
        m.obj["effectOrderCounter"] = MakeNum(effectOrderCounter);
        auto queuedToJson = [](const QueuedAction& q) {
            Json o = MakeObj();
            o.obj["side"] = MakeNum(q.side);
            o.obj["teamIndex"] = MakeNum(q.teamIndex);
            o.obj["kind"] = MakeStr(q.kind == ChoiceKind::Move ? "move"
                                    : (q.kind == ChoiceKind::Shift ? "shift"
                                    : (q.kind == ChoiceKind::Switch ? "switch" : "none")));
            o.obj["moveIndex"] = MakeNum(q.moveIndex);
            o.obj["targetLoc"] = MakeNum(q.targetLoc);
            o.obj["originalTargetSide"] = MakeNum(q.originalTargetSide);
            o.obj["originalTargetTeam"] = MakeNum(q.originalTargetTeam);
            o.obj["priorityTenths"] = MakeNum(q.priorityTenths);
            o.obj["fractional"] = MakeNum(q.fractional);
            o.obj["speed"] = MakeNum(q.speed);
            o.obj["order"] = MakeNum(q.order);
            o.obj["seq"] = MakeNum(q.seq);
            o.obj["activeMove"] = CollectActiveMove(q.am);
            return o;
        };
        Json qJ = MakeArr();
        for (const QueuedAction& q : queue) qJ.arr.push_back(queuedToJson(q));
        m.obj["queue"] = qJ;
        Json pqJ = MakeArr();
        for (const QueuedAction& q : pivotQueue) pqJ.arr.push_back(queuedToJson(q));
        m.obj["pivotQueue"] = pqJ;
        root.obj["multi"] = m;
    }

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
        // M1k: efectos G-Max por lado, gmaxsteelsurge, healreplacement (Z) y Tailwind.
        sj.obj["gmaxwildfire"] = MakeNum(sc.gmaxwildfire);
        sj.obj["gmaxvinelash"] = MakeNum(sc.gmaxvinelash);
        sj.obj["gmaxcannonade"] = MakeNum(sc.gmaxcannonade);
        sj.obj["gmaxvolcalith"] = MakeNum(sc.gmaxvolcalith);
        sj.obj["gmaxsteelsurge"] = MakeBool(sc.gmaxsteelsurge);
        sj.obj["healreplacement"] = MakeBool(sc.healreplacement);
        sj.obj["tailwindTurns"] = MakeNum(sc.tailwindTurns);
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

    // 3) Clima y terreno (terrain es opcional en v1; por defecto "" / 0). Climas extremos (M1k): persistentes,
    // sin contador (weatherTurns == 0) y con extremeWeatherSource = bando que los mantiene.
    const std::string wcode = RequireString(root, "weather", "");
    Weather newWeather = Weather::None;
    if (wcode.empty()) newWeather = Weather::None;
    else if (wcode == "sun") newWeather = Weather::Sun;
    else if (wcode == "rain") newWeather = Weather::Rain;
    else if (wcode == "sand") newWeather = Weather::Sand;
    else if (wcode == "snow") newWeather = Weather::Snow;
    else if (wcode == "hail") newWeather = Weather::Hail;
    else if (wcode == "desolateland") newWeather = Weather::DesolateLand;
    else if (wcode == "primordialsea") newWeather = Weather::PrimordialSea;
    else if (wcode == "deltastream") newWeather = Weather::DeltaStream;
    else Fail("weather", "clima desconocido '" + wcode + "'");
    const bool newWeatherExtreme = newWeather == Weather::DesolateLand || newWeather == Weather::PrimordialSea ||
                                   newWeather == Weather::DeltaStream;
    const int newWeatherTurns = RequireInt(root, "weatherTurns", "", 0, 8);
    if (newWeather == Weather::None && newWeatherTurns != 0) Fail("weatherTurns", "debe ser 0 si no hay clima");
    if (newWeatherExtreme && newWeatherTurns != 0) Fail("weatherTurns", "debe ser 0 con clima extremo (persistente)");
    if (newWeather != Weather::None && !newWeatherExtreme && newWeatherTurns < 1) Fail("weatherTurns", "debe ser 1..8 si hay clima");
    const int newExtremeWeatherSource = OptInt(root, "extremeWeatherSource", "", -1, -1, 1);
    if (newWeatherExtreme) {
        if (newExtremeWeatherSource < 0 || newExtremeWeatherSource > 1) {
            Fail("extremeWeatherSource", "debe ser 0 o 1 con clima extremo activo");
        }
    } else if (newExtremeWeatherSource != -1) {
        Fail("extremeWeatherSource", "debe ser -1 si no hay clima extremo");
    }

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

    // 5) Indice activo y elecciones (partial choice permitida antes de Step). Formato legacy singles (slot 0)
    // + objeto opcional "multi" (M1m) con ranuras activas, elecciones, gimmicks, cola y orden de equipo.
    int newActivePerHalf = 1;
    int newActive[2][3] = {{0, -1, -1}, {0, -1, -1}};
    struct NewChoice {
        int kind = 0; // 0 none, 1 move, 2 switch, 3 shift
        int index = -1;
        int targetSide = -1;
        int targetSlot = -1;
        bool mega = false, zmove = false, tera = false, dynamax = false;
        std::string teraType;
    };
    struct NewGimmick {
        bool mega = false, zmove = false, tera = false, dynamax = false;
        std::string teraType;
    };
    NewChoice newChosen[2][3];
    NewGimmick newPendingGimmick[2][3];
    bool newPendingMove[2][3] = {{false, false, false}, {false, false, false}};
    int newTmr[2][3] = {{0, 0, 0}, {0, 0, 0}};
    bool newReplacementDone[2][3] = {{false, false, false}, {false, false, false}};
    std::vector<int> newPartyOrder[2];
    int newPivotSlot = 0;
    int newActionSelfSwitchSide = -1;
    int newActionSelfSwitchSlot = 0;
    int newEffectOrderCounter = 0;
    std::vector<QueuedAction> newQueue, newPivotQueue;

    auto readChoice = [&](const Json& cj, const std::string& cp, int teamSize) {
        ExpectObject(cj, cp);
        const std::string kind = RequireString(cj, "kind", cp);
        const int idx = RequireInt(cj, "index", cp, -1, 1000000);
        NewChoice nc;
        if (kind == "none") {
            if (idx != -1) Fail(cp + ".index", "kind 'none' exige index -1");
            nc = NewChoice{0, -1, -1, -1, false, false, false, false, ""};
        } else if (kind == "move") {
            if (idx < 0 || idx > 3) Fail(cp + ".index", "kind 'move' exige index 0..3");
            nc = NewChoice{1, idx, -1, -1, false, false, false, false, ""};
        } else if (kind == "switch") {
            if (idx < 0 || idx >= teamSize) {
                Fail(cp + ".index", "kind 'switch' exige un indice de equipo valido (0.." + std::to_string(teamSize - 1) + ")");
            }
            nc = NewChoice{2, idx, -1, -1, false, false, false, false, ""};
        } else if (kind == "shift") {
            if (idx != -1 && (idx < 0 || idx > 3)) Fail(cp + ".index", "kind 'shift' exige index -1");
            nc = NewChoice{3, -1, -1, -1, false, false, false, false, ""};
        } else {
            Fail(cp + ".kind", "tipo de eleccion desconocido '" + kind + "'");
        }
        nc.targetSide = OptInt(cj, "targetSide", cp, -1, -1, 1);
        nc.targetSlot = OptInt(cj, "targetSlot", cp, -1, -1, 2);
        if ((nc.targetSide < 0) != (nc.targetSlot < 0)) {
            Fail(cp + ".targetSide", "targetSide y targetSlot deben estar ambos definidos o ambos a -1");
        }
        nc.mega = OptBool(cj, "mega", cp, false);
        nc.zmove = OptBool(cj, "zmove", cp, false);
        nc.tera = OptBool(cj, "tera", cp, false);
        nc.dynamax = OptBool(cj, "dynamax", cp, false);
        nc.teraType = OptTeraType(cj, "teraType", cp, "", true);
        return nc;
    };
    auto readGimmick = [&](const Json& gj, const std::string& gp) {
        ExpectObject(gj, gp);
        NewGimmick ng;
        ng.mega = OptBool(gj, "mega", gp, false);
        ng.zmove = OptBool(gj, "zmove", gp, false);
        ng.tera = OptBool(gj, "tera", gp, false);
        ng.dynamax = OptBool(gj, "dynamax", gp, false);
        ng.teraType = OptTeraType(gj, "teraType", gp, "", true);
        return ng;
    };

    // 5a) Campos legacy (slot 0; obligatorios, conservan el formato v1 singles).
    const Json& activeJ = Require(root, "active", "");
    ExpectArray(activeJ, "active");
    if (activeJ.arr.size() != 2) Fail("active", "se esperaban 2 indices (hay " + std::to_string(activeJ.arr.size()) + ")");
    for (int s = 0; s < 2; ++s) {
        const int maxIdx = static_cast<int>(newTeam[s].size()) - 1;
        newActive[s][0] = ExpectInt(activeJ.arr[s], "active[" + std::to_string(s) + "]", 0, maxIdx);
        newActive[s][1] = -1;
        newActive[s][2] = -1;
    }
    const Json& chosenJ = Require(root, "chosen", "");
    ExpectArray(chosenJ, "chosen");
    if (chosenJ.arr.size() != 2) Fail("chosen", "se esperaban 2 elecciones (hay " + std::to_string(chosenJ.arr.size()) + ")");
    for (int s = 0; s < 2; ++s) {
        const std::string cp = "chosen[" + std::to_string(s) + "]";
        newChosen[s][0] = readChoice(chosenJ.arr[s], cp, static_cast<int>(newTeam[s].size()));
    }
    std::string legacyGimmickTera[2];
    if (const Json* pgJ = root.Find("pendingGimmick")) {
        ExpectArray(*pgJ, "pendingGimmick");
        if (pgJ->arr.size() != 2) Fail("pendingGimmick", "se esperaban 2 objetos (hay " + std::to_string(pgJ->arr.size()) + ")");
        for (int s = 0; s < 2; ++s) {
            const std::string gp = "pendingGimmick[" + std::to_string(s) + "]";
            newPendingGimmick[s][0] = readGimmick(pgJ->arr[s], gp);
        }
    }
    auto readBoolPair = [&](const char* key, bool out[2]) {
        out[0] = false;
        out[1] = false;
        const Json* v = root.Find(key);
        if (!v) return;
        const std::string p = std::string(key);
        ExpectArray(*v, p);
        if (v->arr.size() != 2) Fail(p, "se esperaban 2 booleanos (hay " + std::to_string(v->arr.size()) + ")");
        out[0] = ExpectBool(v->arr[0], p + "[0]");
        out[1] = ExpectBool(v->arr[1], p + "[1]");
    };
    bool newMegaUsed[2] = {false, false};
    bool newDynamaxUsed[2] = {false, false};
    bool newTeraUsed[2] = {false, false};
    bool newZMoveUsed[2] = {false, false};
    readBoolPair("megaUsed", newMegaUsed);
    readBoolPair("dynamaxUsed", newDynamaxUsed);
    readBoolPair("teraUsed", newTeraUsed);
    readBoolPair("zMoveUsed", newZMoveUsed);

    const Json& pmJ = Require(root, "pendingMove", "");
    ExpectArray(pmJ, "pendingMove");
    if (pmJ.arr.size() != 2) Fail("pendingMove", "se esperaban 2 booleanos (hay " + std::to_string(pmJ.arr.size()) + ")");
    for (int s = 0; s < 2; ++s) newPendingMove[s][0] = ExpectBool(pmJ.arr[s], "pendingMove[" + std::to_string(s) + "]");

    const Json& tmrJ = Require(root, "turnMoveResult", "");
    ExpectArray(tmrJ, "turnMoveResult");
    if (tmrJ.arr.size() != 2) Fail("turnMoveResult", "se esperaban 2 valores (hay " + std::to_string(tmrJ.arr.size()) + ")");
    for (int s = 0; s < 2; ++s) newTmr[s][0] = ExpectInt(tmrJ.arr[s], "turnMoveResult[" + std::to_string(s) + "]", 0, 3);

    // 5b) Objeto multi opcional (M1m): amplia el estado anterior a activePerHalf ranuras por bando.
    if (const Json* mJ = root.Find("multi")) {
        ExpectObject(*mJ, "multi");
        newActivePerHalf = RequireInt(*mJ, "activePerHalf", "multi", 1, 3);
        const Json& ma = Require(*mJ, "active", "multi");
        ExpectArray(ma, "multi.active");
        if (ma.arr.size() != 2) Fail("multi.active", "se esperaban 2 filas");
        for (int s = 0; s < 2; ++s) {
            const std::string sp = "multi.active[" + std::to_string(s) + "]";
            const Json& row = ma.arr[s];
            ExpectArray(row, sp);
            if (row.arr.size() != static_cast<size_t>(newActivePerHalf)) {
                Fail(sp, "se esperaban " + std::to_string(newActivePerHalf) + " ranuras");
            }
            for (int sl = 0; sl < newActivePerHalf; ++sl) {
                const int idx = ExpectInt(row.arr[sl], sp + "[" + std::to_string(sl) + "]", -1, static_cast<int>(newTeam[s].size()) - 1);
                newActive[s][sl] = idx;
            }
            for (int sl = newActivePerHalf; sl < 3; ++sl) newActive[s][sl] = -1;
            for (int a = 0; a < newActivePerHalf; ++a) {
                if (newActive[s][a] < 0) continue;
                for (int b = a + 1; b < newActivePerHalf; ++b) {
                    if (newActive[s][a] == newActive[s][b]) Fail(sp, "indice de equipo duplicado en ranuras activas");
                }
            }
        }
        auto readSlotRows = [&](const char* key, const std::string& path) -> const Json* {
            const Json* v = mJ->Find(key);
            if (!v) return nullptr;
            ExpectArray(*v, path);
            if (v->arr.size() != 2) Fail(path, "se esperaban 2 filas");
            for (int s = 0; s < 2; ++s) {
                const std::string sp = path + "[" + std::to_string(s) + "]";
                ExpectArray(v->arr[s], sp);
                if (v->arr[s].arr.size() != static_cast<size_t>(newActivePerHalf)) {
                    Fail(sp, "se esperaban " + std::to_string(newActivePerHalf) + " valores");
                }
            }
            return v;
        };
        if (const Json* mc = readSlotRows("chosen", "multi.chosen")) {
            for (int s = 0; s < 2; ++s) {
                for (int sl = 0; sl < newActivePerHalf; ++sl) {
                    const std::string cp = "multi.chosen[" + std::to_string(s) + "][" + std::to_string(sl) + "]";
                    newChosen[s][sl] = readChoice(mc->arr[s].arr[sl], cp, static_cast<int>(newTeam[s].size()));
                }
            }
        }
        if (const Json* mg = readSlotRows("pendingGimmick", "multi.pendingGimmick")) {
            for (int s = 0; s < 2; ++s) {
                for (int sl = 0; sl < newActivePerHalf; ++sl) {
                    const std::string gp = "multi.pendingGimmick[" + std::to_string(s) + "][" + std::to_string(sl) + "]";
                    newPendingGimmick[s][sl] = readGimmick(mg->arr[s].arr[sl], gp);
                }
            }
        }
        if (const Json* mp = readSlotRows("pendingMove", "multi.pendingMove")) {
            for (int s = 0; s < 2; ++s)
                for (int sl = 0; sl < newActivePerHalf; ++sl)
                    newPendingMove[s][sl] = ExpectBool(mp->arr[s].arr[sl], "multi.pendingMove[" + std::to_string(s) + "][" + std::to_string(sl) + "]");
        }
        if (const Json* mt = readSlotRows("turnMoveResult", "multi.turnMoveResult")) {
            for (int s = 0; s < 2; ++s)
                for (int sl = 0; sl < newActivePerHalf; ++sl)
                    newTmr[s][sl] = ExpectInt(mt->arr[s].arr[sl], "multi.turnMoveResult[" + std::to_string(s) + "][" + std::to_string(sl) + "]", 0, 3);
        }
        if (const Json* mr = readSlotRows("replacementDone", "multi.replacementDone")) {
            for (int s = 0; s < 2; ++s)
                for (int sl = 0; sl < newActivePerHalf; ++sl)
                    newReplacementDone[s][sl] = ExpectBool(mr->arr[s].arr[sl], "multi.replacementDone[" + std::to_string(s) + "][" + std::to_string(sl) + "]");
        }
        if (const Json* po = mJ->Find("partyOrder")) {
            ExpectArray(*po, "multi.partyOrder");
            if (po->arr.size() != 2) Fail("multi.partyOrder", "se esperaban 2 filas");
            for (int s = 0; s < 2; ++s) {
                const std::string sp = "multi.partyOrder[" + std::to_string(s) + "]";
                const Json& row = po->arr[s];
                ExpectArray(row, sp);
                if (row.arr.size() != newTeam[s].size()) Fail(sp, "debe tener un indice por miembro del equipo");
                std::set<int> seen;
                for (size_t i = 0; i < row.arr.size(); ++i) {
                    const int idx = ExpectInt(row.arr[i], sp + "[" + std::to_string(i) + "]", 0, static_cast<int>(newTeam[s].size()) - 1);
                    if (!seen.insert(idx).second) Fail(sp, "indice de equipo duplicado");
                    newPartyOrder[s].push_back(idx);
                }
            }
        }
        newPivotSlot = OptInt(*mJ, "pivotSlot", "multi", 0, 0, 2);
        newActionSelfSwitchSide = OptInt(*mJ, "actionSelfSwitchSide", "multi", -1, -1, 1);
        newActionSelfSwitchSlot = OptInt(*mJ, "actionSelfSwitchSlot", "multi", 0, 0, 2);
        newEffectOrderCounter = OptInt(*mJ, "effectOrderCounter", "multi", 0, 0, 1000000000);
        auto readQueue = [&](const char* key, const std::string& path, std::vector<QueuedAction>& out) {
            const Json* v = mJ->Find(key);
            if (!v) return;
            ExpectArray(*v, path);
            for (size_t i = 0; i < v->arr.size(); ++i) {
                const std::string qp = path + "[" + std::to_string(i) + "]";
                const Json& item = v->arr[i];
                ExpectObject(item, qp);
                QueuedAction q;
                q.side = RequireInt(item, "side", qp, 0, 1);
                const int maxIdx = static_cast<int>(newTeam[q.side].size()) - 1;
                q.teamIndex = RequireInt(item, "teamIndex", qp, 0, maxIdx);
                const std::string kind = RequireString(item, "kind", qp);
                if (kind == "move") q.kind = ChoiceKind::Move;
                else if (kind == "switch") q.kind = ChoiceKind::Switch;
                else if (kind == "shift") q.kind = ChoiceKind::Shift;
                else if (kind == "none") q.kind = ChoiceKind::None;
                else Fail(qp + ".kind", "tipo de accion desconocido '" + kind + "'");
                q.moveIndex = RequireInt(item, "moveIndex", qp, -1, 3);
                q.targetLoc = OptInt(item, "targetLoc", qp, 0, -3, 3);
                q.originalTargetSide = OptInt(item, "originalTargetSide", qp, -1, -1, 1);
                q.originalTargetTeam = OptInt(item, "originalTargetTeam", qp, -1, -1, 5);
                q.priorityTenths = OptInt(item, "priorityTenths", qp, 0, -1000, 1000);
                q.fractional = OptInt(item, "fractional", qp, 0, -10, 10);
                q.speed = OptInt(item, "speed", qp, 0, 0, 1000000);
                q.order = OptInt(item, "order", qp, 200, 0, 1000);
                q.seq = OptInt(item, "seq", qp, 0, 0, 100000);
                q.am = ApplyActiveMove(data, Require(item, "activeMove", qp), qp + ".activeMove");
                out.push_back(std::move(q));
            }
        };
        readQueue("queue", "multi.queue", newQueue);
        readQueue("pivotQueue", "multi.pivotQueue", newPivotQueue);
    }
    // Orden de equipo por defecto si la instantanea es legacy: activo(s) al frente y resto en orden de equipo.
    for (int s = 0; s < 2; ++s) {
        if (newPartyOrder[s].empty()) {
            for (int sl = 0; sl < newActivePerHalf; ++sl) {
                if (newActive[s][sl] >= 0) newPartyOrder[s].push_back(newActive[s][sl]);
            }
            for (int i = 0; i < static_cast<int>(newTeam[s].size()); ++i) {
                if (std::find(newPartyOrder[s].begin(), newPartyOrder[s].end(), i) == newPartyOrder[s].end()) {
                    newPartyOrder[s].push_back(i);
                }
            }
        }
    }

    // 6) Lados: trampas + orden, pantallas y efectos M1k (todos los M1k opcionales con default 0/false).
    struct NewSide {
        int stealthrock = 0, spikes = 0, toxicspikes = 0, stickyweb = 0;
        int reflectTurns = 0, lightScreenTurns = 0, auroraVeilTurns = 0;
        int gmaxwildfire = 0, gmaxvinelash = 0, gmaxcannonade = 0, gmaxvolcalith = 0;
        bool gmaxsteelsurge = false;
        bool healreplacement = false;
        int tailwindTurns = 0;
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
        ns.gmaxwildfire = OptInt(sj, "gmaxwildfire", sp, 0, 0, 4);
        ns.gmaxvinelash = OptInt(sj, "gmaxvinelash", sp, 0, 0, 4);
        ns.gmaxcannonade = OptInt(sj, "gmaxcannonade", sp, 0, 0, 4);
        ns.gmaxvolcalith = OptInt(sj, "gmaxvolcalith", sp, 0, 0, 4);
        ns.gmaxsteelsurge = OptBool(sj, "gmaxsteelsurge", sp, false);
        ns.healreplacement = OptBool(sj, "healreplacement", sp, false);
        ns.tailwindTurns = OptInt(sj, "tailwindTurns", sp, 0, 0, 4);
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
            else if (id == "gmaxsteelsurge") layers = ns.gmaxsteelsurge ? 1 : 0;
            else Fail(pth, "trampa desconocida '" + id + "'");
            if (!seen.insert(id).second) Fail(pth, "trampa duplicada '" + id + "'");
            if (layers <= 0) Fail(pth, "la trampa '" + id + "' no tiene capas");
            ns.order.push_back(id);
        }
    }

    // 7) Pivote pendiente (opcional en v1) y flag interno del ultimo ResolveAction.
    // Formato M1k: pivot.remaining[i] = {side, index, activeMove{...}} (el ActiveMove puede ser Z/Max/Tera).
    // Se acepta tambien el formato v1 anterior [side, slot] y se reconstruye un ActiveMove normal desde CcData.
    bool newPivotPending = false;
    int newPivotSide = -1;
    std::vector<PendingMove> newPivotRemaining;
    if (const Json* piv = root.Find("pivot")) {
        ExpectObject(*piv, "pivot");
        newPivotPending = RequireBool(*piv, "pending", "pivot");
        newPivotSide = RequireInt(*piv, "side", "pivot", -1, 1);
        const Json& rem = Require(*piv, "remaining", "pivot");
        const std::string rpAll = "pivot.remaining";
        ExpectArray(rem, rpAll);
        for (size_t i = 0; i < rem.arr.size(); ++i) {
            const std::string rp = rpAll + "[" + std::to_string(i) + "]";
            const Json& item = rem.arr[i];
            PendingMove pm;
            if (item.IsArray()) {
                if (item.arr.size() != 2) Fail(rp, "se esperaba [bando, ranura]");
                pm.side = ExpectInt(item.arr[0], rp + "[0]", 0, 1);
                pm.index = ExpectInt(item.arr[1], rp + "[1]", 0, 3);
                const BattlePokemon& actor = newTeam[pm.side][newActive[pm.side][0]];
                const std::string& mid = actor.moveIds[pm.index];
                if (mid.empty()) Fail(rp, "ranura de movimiento vacia en formato [bando, ranura]");
                pm.am.move = data.Move(mid);
                pm.am.baseMoveId = mid;
                pm.am.actionPriority = pm.am.move.priority;
            } else {
                ExpectObject(item, rp);
                pm.side = RequireInt(item, "side", rp, 0, 1);
                pm.index = RequireInt(item, "index", rp, 0, 3);
                pm.am = ApplyActiveMove(data, Require(item, "activeMove", rp), rp + ".activeMove");
            }
            newPivotRemaining.push_back(std::move(pm));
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
    this->format = newActivePerHalf >= 3 ? cc::Format::Triples : (newActivePerHalf == 2 ? cc::Format::Doubles : cc::Format::Singles);
    activePerHalf = newActivePerHalf;
    for (int s = 0; s < 2; ++s) {
        for (int sl = 0; sl < kMaxActive; ++sl) {
            active[s][sl] = sl < activePerHalf ? newActive[s][sl] : -1;
            Choice c;
            c.kind = newChosen[s][sl].kind == 1 ? ChoiceKind::Move
                    : (newChosen[s][sl].kind == 2 ? ChoiceKind::Switch
                    : (newChosen[s][sl].kind == 3 ? ChoiceKind::Shift : ChoiceKind::None));
            c.index = newChosen[s][sl].index;
            c.targetSide = newChosen[s][sl].targetSide;
            c.targetSlot = newChosen[s][sl].targetSlot;
            c.mega = newChosen[s][sl].mega;
            c.zmove = newChosen[s][sl].zmove;
            c.tera = newChosen[s][sl].tera;
            c.dynamax = newChosen[s][sl].dynamax;
            c.teraType = newChosen[s][sl].teraType;
            chosen[s][sl] = c;
            pendingGimmick[s][sl].mega = newPendingGimmick[s][sl].mega;
            pendingGimmick[s][sl].zmove = newPendingGimmick[s][sl].zmove;
            pendingGimmick[s][sl].tera = newPendingGimmick[s][sl].tera;
            pendingGimmick[s][sl].dynamax = newPendingGimmick[s][sl].dynamax;
            pendingGimmick[s][sl].teraType = newPendingGimmick[s][sl].teraType;
            pendingMove[s][sl] = newPendingMove[s][sl];
            turnMoveResult[s][sl] = newTmr[s][sl];
            replacementDone[s][sl] = newReplacementDone[s][sl];
        }
        partyOrder[s] = std::move(newPartyOrder[s]);
        megaUsed[s] = newMegaUsed[s];
        dynamaxUsed[s] = newDynamaxUsed[s];
        teraUsed[s] = newTeraUsed[s];
        zMoveUsed[s] = newZMoveUsed[s];
        sides[s].stealthrock = newSides[s].stealthrock;
        sides[s].spikes = newSides[s].spikes;
        sides[s].toxicspikes = newSides[s].toxicspikes;
        sides[s].stickyweb = newSides[s].stickyweb;
        sides[s].reflectTurns = newSides[s].reflectTurns;
        sides[s].lightScreenTurns = newSides[s].lightScreenTurns;
        sides[s].auroraVeilTurns = newSides[s].auroraVeilTurns;
        sides[s].gmaxwildfire = newSides[s].gmaxwildfire;
        sides[s].gmaxvinelash = newSides[s].gmaxvinelash;
        sides[s].gmaxcannonade = newSides[s].gmaxcannonade;
        sides[s].gmaxvolcalith = newSides[s].gmaxvolcalith;
        sides[s].gmaxsteelsurge = newSides[s].gmaxsteelsurge;
        sides[s].healreplacement = newSides[s].healreplacement;
        sides[s].tailwindTurns = newSides[s].tailwindTurns;
        sides[s].order = std::move(newSides[s].order);
    }
    turnCount = newTurn;
    winner = newWinner;
    weather = newWeather;
    weatherTurns = newWeatherTurns;
    extremeWeatherSource = newExtremeWeatherSource;
    terrain = newTerrain;
    terrainTurns = newTerrainTurns;
    pivotPending = newPivotPending;
    pivotSide = newPivotSide;
    pivotSlot = newPivotSlot;
    pivotRemaining = std::move(newPivotRemaining);
    queue = std::move(newQueue);
    pivotQueue = std::move(newPivotQueue);
    actionSelfSwitch = newActionSelfSwitch;
    actionSelfSwitchSide = newActionSelfSwitchSide;
    actionSelfSwitchSlot = newActionSelfSwitchSlot;
    effectOrderCounter = newEffectOrderCounter;
    evActor = SlotRef{-1, -1};
    evTarget = SlotRef{-1, -1};
    evHasContext = false;
    resolvingExternal = false;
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
