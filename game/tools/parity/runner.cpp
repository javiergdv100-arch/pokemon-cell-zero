// Runner C++ del arnés de paridad de batallas aleatorias (M1n-c).
//
// Uso: CellZeroParityRunner.exe <dataDir> <cases.json> <out.json> [--roundtrip] [--quiet]
//
// Lee los casos generados por random_battles.cjs, juega cada uno con CellZeroCore usando un RNG
// guionizado que registra (base, span, raw, valor) por paso, compara llamada a llamada contra las
// tiradas de Showdown y compara el snapshot canónico contra el dorado de Showdown.
// Salida: 0 = todos los casos OK; 1 = hubo fallos de paridad; 2 = error de uso/E-S/interno.
#include "CcBattle.h"
#include "CcData.h"
#include "CcJson.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <exception>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace {

using cc::Json;

// ---------------------------------------------------------------------------
// Utilidades JSON (CcJson no tiene serializador en main; M1n-a lo añadirá)
// ---------------------------------------------------------------------------

Json JNum(double v) { Json j; j.type = Json::Type::Number; j.num = v; return j; }
Json JStr(std::string v) { Json j; j.type = Json::Type::String; j.str = std::move(v); return j; }
Json JBool(bool v) { Json j; j.type = Json::Type::Bool; j.b = v; return j; }
Json JNull() { return Json{}; }
Json JArr() { Json j; j.type = Json::Type::Array; return j; }
Json JObj() { Json j; j.type = Json::Type::Object; return j; }

void AppendEscaped(const std::string& s, std::string& out) {
    out.push_back('"');
    for (unsigned char c : s) {
        switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\b': out += "\\b"; break;
        case '\f': out += "\\f"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
            if (c < 0x20) {
                char buf[8];
                std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned>(c));
                out += buf;
            } else {
                out.push_back(static_cast<char>(c));
            }
        }
    }
    out.push_back('"');
}

void DumpJson(const Json& j, std::string& out) {
    switch (j.type) {
    case Json::Type::Null: out += "null"; break;
    case Json::Type::Bool: out += j.b ? "true" : "false"; break;
    case Json::Type::Number: {
        const double v = j.num;
        if (!std::isfinite(v)) { out += "null"; break; }
        if (v == std::floor(v) && std::fabs(v) <= 9007199254740992.0) {
            char buf[32];
            std::snprintf(buf, sizeof(buf), "%lld", static_cast<long long>(v));
            out += buf;
        } else {
            char buf[40];
            std::snprintf(buf, sizeof(buf), "%.17g", v);
            out += buf;
        }
        break;
    }
    case Json::Type::String: AppendEscaped(j.str, out); break;
    case Json::Type::Array: {
        out.push_back('[');
        for (size_t i = 0; i < j.arr.size(); ++i) {
            if (i) out.push_back(',');
            DumpJson(j.arr[i], out);
        }
        out.push_back(']');
        break;
    }
    case Json::Type::Object: {
        out.push_back('{');
        bool first = true;
        for (const auto& kv : j.obj) {
            if (!first) out.push_back(',');
            first = false;
            AppendEscaped(kv.first, out);
            out.push_back(':');
            DumpJson(kv.second, out);
        }
        out.push_back('}');
        break;
    }
    }
}

std::string DumpJson(const Json& j) {
    std::string s;
    DumpJson(j, s);
    return s;
}

std::string StrOf(const Json& o, const char* key, const std::string& def = "") {
    const Json* v = o.Find(key);
    return v && v->IsString() ? v->str : def;
}

int IntOf(const Json& o, const char* key, int def = 0) {
    const Json* v = o.Find(key);
    return v && v->IsNumber() ? static_cast<int>(v->num) : def;
}

// ---------------------------------------------------------------------------
// RNG guionizado con registro de llamadas normalizadas
// ---------------------------------------------------------------------------

struct RngCall {
    int base = 0;
    int span = 0;
    int raw = 0;
    int value = 0;
    bool overdrawn = false;
};

class ParityRng : public cc::IBattleRng {
public:
    explicit ParityRng(std::vector<int> values) : queue_(values.begin(), values.end()) {}

    int Random(int from, int to = -1) override {
        int raw = 0;
        bool overdrawn = false;
        if (!queue_.empty()) {
            raw = queue_.front();
            queue_.pop_front();
        } else {
            ++overdraws_;
            overdrawn = true;
        }
        int base = 0;
        int span = 1;
        int value = 0;
        if (to < 0) {
            base = 0;
            span = from <= 1 ? 1 : from;
            if (from <= 1) {
                value = 0;
            } else {
                const int v = raw % from;
                value = v < 0 ? v + from : v;
            }
        } else if (to <= from) {
            base = from;
            span = 1;
            value = from;
        } else {
            base = from;
            span = to - from;
            const int v = raw % span;
            value = from + (v < 0 ? v + span : v);
        }
        calls_.push_back(RngCall{base, span, raw, value, overdrawn});
        return value;
    }

    std::vector<RngCall> TakeCalls() {
        std::vector<RngCall> out;
        out.swap(calls_);
        return out;
    }
    size_t Remaining() const { return queue_.size(); }
    int Overdraws() const { return overdraws_; }

    // Serializacion (M1n-a): la cola de crudos y los overdraws viajan como estado "scripted".
    bool GetRngState(cc::RngState& out) const override {
        out = cc::RngState{};
        out.kind = "scripted";
        out.scriptValues.assign(queue_.begin(), queue_.end());
        out.scriptOverdraws = overdraws_;
        return true;
    }
    bool SetRngState(const cc::RngState& in) override {
        if (in.kind != "scripted" || in.scriptOverdraws < 0) return false;
        queue_.assign(in.scriptValues.begin(), in.scriptValues.end());
        overdraws_ = in.scriptOverdraws;
        return true;
    }

private:
    std::deque<int> queue_;
    int overdraws_ = 0;
    std::vector<RngCall> calls_;
};

// ---------------------------------------------------------------------------
// Snapshot canónico del motor (mismo objeto que emite random_battles.cjs)
// ---------------------------------------------------------------------------

Json BuildEngineSnapshot(const cc::Battle& b) {
    Json root = JObj();
    root.obj["turn"] = JNum(b.TurnCount());
    root.obj["winner"] = JNum(b.Winner());
    root.obj["weather"] = JStr(cc::WeatherCode(b.CurrentWeather()));
    root.obj["weatherTurns"] = JNum(b.WeatherTurnsLeft());
    root.obj["terrain"] = JStr(cc::TerrainCode(b.CurrentTerrain()));
    root.obj["terrainTurns"] = JNum(b.TerrainTurnsLeft());

    Json active = JArr();
    active.arr.push_back(JNum(b.ActiveIndex(0)));
    active.arr.push_back(JNum(b.ActiveIndex(1)));
    root.obj["active"] = active;

    Json sides = JArr();
    for (int s = 0; s < 2; ++s) {
        Json side = JObj();
        Json hazards = JObj();
        for (const char* id : {"spikes", "stealthrock", "stickyweb", "toxicspikes"}) {
            hazards.obj[id] = JNum(b.SideLayers(s, id));
        }
        side.obj["hazards"] = hazards;
        Json screens = JObj();
        for (const char* id : {"reflect", "lightscreen", "auroraveil"}) {
            screens.obj[id] = JNum(b.SideConditionTurnsLeft(s, id));
        }
        side.obj["screens"] = screens;
        sides.arr.push_back(side);
    }
    root.obj["sides"] = sides;

    Json team = JArr();
    for (int s = 0; s < 2; ++s) {
        Json arr = JArr();
        for (int i = 0; i < b.TeamSize(s); ++i) {
            const cc::BattlePokemon& p = b.TeamMember(s, i);
            Json m = JObj();
            m.obj["species"] = JStr(p.speciesId);
            m.obj["hp"] = JNum(p.hp);
            m.obj["maxhp"] = JNum(p.stats[cc::StatHp]);
            // Un debilitado no es observable: Showdown limpia estado/volatile/etapas al debilitar y el
            // motor no; se normalizan a vacio/0 en ambos snapshots.
            m.obj["status"] = JStr(p.fainted ? "" : cc::StatusCode(p.status));
            m.obj["sleepTime"] = JNum((!p.fainted && p.status == cc::Status::Sleep) ? p.statusCounter : 0);
            Json boosts = JArr();
            for (int k = 0; k < 7; ++k) {
                // En Showdown clearVolatile deja las etapas a 0 al debilitar; el motor no las toca
                // (un debilitado no vuelve a combatir). Se normalizan a 0 en ambos snapshots.
                boosts.arr.push_back(JNum(p.fainted ? 0 : p.boosts[cc::StatAtk + k]));
            }
            m.obj["boosts"] = boosts;
            m.obj["fainted"] = JBool(p.fainted);
            m.obj["item"] = JStr(p.itemId);
            m.obj["ability"] = JStr(p.abilityId);
            m.obj["confused"] = JBool(!p.fainted && p.confused);
            m.obj["confusionTime"] = JNum((!p.fainted && p.confused) ? p.confusionTime : 0);
            m.obj["timesAttacked"] = JNum(p.timesAttacked);
            arr.arr.push_back(m);
        }
        team.arr.push_back(arr);
    }
    root.obj["team"] = team;
    return root;
}

// ---------------------------------------------------------------------------
// Diff JSON por rutas
// ---------------------------------------------------------------------------

struct DiffEntry {
    std::string path;
    Json expected;
    Json actual;
};

struct DiffBucket {
    std::vector<DiffEntry> entries;
    size_t limit = 10;
};

void AddDiff(DiffBucket& out, const std::string& path, const Json& exp, const Json& act) {
    if (out.entries.size() >= out.limit) return;
    out.entries.push_back(DiffEntry{path, exp, act});
}

void DiffJson(const Json& exp, const Json& act, const std::string& path, DiffBucket& out) {
    if (out.entries.size() >= out.limit) return;
    if (exp.type != act.type) {
        AddDiff(out, path, exp, act);
        return;
    }
    switch (exp.type) {
    case Json::Type::Null:
        return;
    case Json::Type::Bool:
        if (exp.b != act.b) AddDiff(out, path, exp, act);
        return;
    case Json::Type::Number:
        if (exp.num != act.num) AddDiff(out, path, exp, act);
        return;
    case Json::Type::String:
        if (exp.str != act.str) AddDiff(out, path, exp, act);
        return;
    case Json::Type::Array: {
        if (exp.arr.size() != act.arr.size()) {
            AddDiff(out, path + ".length", JNum(static_cast<double>(exp.arr.size())), JNum(static_cast<double>(act.arr.size())));
        }
        const size_t n = std::min(exp.arr.size(), act.arr.size());
        for (size_t i = 0; i < n && out.entries.size() < out.limit; ++i) {
            DiffJson(exp.arr[i], act.arr[i], path + "[" + std::to_string(i) + "]", out);
        }
        return;
    }
    case Json::Type::Object: {
        for (const auto& kv : exp.obj) {
            if (out.entries.size() >= out.limit) break;
            const std::string child = path.empty() ? kv.first : path + "." + kv.first;
            const auto it = act.obj.find(kv.first);
            if (it == act.obj.end()) AddDiff(out, child, kv.second, JStr("<ausente>"));
            else DiffJson(kv.second, it->second, child, out);
        }
        for (const auto& kv : act.obj) {
            if (out.entries.size() >= out.limit) break;
            if (exp.obj.find(kv.first) == exp.obj.end()) {
                const std::string child = path.empty() ? kv.first : path + "." + kv.first;
                AddDiff(out, child, JStr("<ausente>"), kv.second);
            }
        }
        return;
    }
    }
}

// ---------------------------------------------------------------------------
// Casos
// ---------------------------------------------------------------------------

struct ExpectedDraw {
    int base = 0;
    int span = 0;
    int raw = 0;
};

void ReadExpectedDraws(const Json* drawsJson, std::vector<ExpectedDraw>& out) {
    out.clear();
    if (!drawsJson || !drawsJson->IsArray()) return;
    for (const Json& d : drawsJson->AsArray()) {
        ExpectedDraw e;
        if (d.IsArray()) {
            if (d.arr.size() > 0) e.base = d.arr[0].AsInt();
            if (d.arr.size() > 1) e.span = d.arr[1].AsInt();
            if (d.arr.size() > 2) e.raw = d.arr[2].AsInt();
        }
        out.push_back(e);
    }
}

std::vector<cc::BattlePokemon> ParseTeam(const Json& arr) {
    if (!arr.IsArray()) throw std::runtime_error("teams: se esperaba un array");
    std::vector<cc::BattlePokemon> team;
    for (const Json& o : arr.AsArray()) {
        cc::BattlePokemon p;
        p.speciesId = StrOf(o, "species");
        p.level = IntOf(o, "level", 50);
        p.abilityId = StrOf(o, "abilityId");
        p.itemId = StrOf(o, "itemId");
        p.natureId = StrOf(o, "natureId");
        p.moveIds = {"", "", "", ""};
        if (const Json* mv = o.Find("moves"); mv && mv->IsArray()) {
            for (size_t i = 0; i < mv->AsArray().size() && i < 4; ++i) p.moveIds[i] = mv->AsArray()[i].AsString();
        }
        if (const Json* iv = o.Find("iv"); iv && iv->IsArray()) {
            for (size_t i = 0; i < iv->AsArray().size() && i < 6; ++i) p.iv[i] = iv->AsArray()[i].AsInt(31);
        }
        if (const Json* ev = o.Find("ev"); ev && ev->IsArray()) {
            for (size_t i = 0; i < ev->AsArray().size() && i < 6; ++i) p.ev[i] = ev->AsArray()[i].AsInt(0);
        }
        if (o.Has("happiness")) p.happiness = IntOf(o, "happiness", 255);
        team.push_back(p);
    }
    return team;
}

struct CallDiff {
    bool present = false;
    int index = 0;
    bool hasExpected = false;
    bool hasActual = false;
    std::array<int, 3> expected{0, 0, 0};
    std::array<int, 3> actual{0, 0, 0};
};

struct Failure {
    std::string kind;
    int step = -1;
    std::string stepKind;
    Json choices = JArr();
    CallDiff callDiff;
    std::vector<DiffEntry> stateDiffs;
    int leftover = 0;
};

bool CompareCalls(const std::vector<RngCall>& actual, const std::vector<ExpectedDraw>& expected,
                  CallDiff& diff, std::string& kind) {
    const size_t n = std::max(actual.size(), expected.size());
    for (size_t i = 0; i < n; ++i) {
        if (i >= actual.size()) {
            diff.present = true;
            diff.index = static_cast<int>(i);
            diff.hasExpected = true;
            diff.hasActual = false;
            diff.expected = {expected[i].base, expected[i].span, expected[i].raw};
            kind = "call_mismatch";
            return false;
        }
        if (i >= expected.size()) {
            diff.present = true;
            diff.index = static_cast<int>(i);
            diff.hasExpected = false;
            diff.hasActual = true;
            diff.actual = {actual[i].base, actual[i].span, actual[i].raw};
            kind = actual[i].overdrawn ? "overdraw" : "call_mismatch";
            return false;
        }
        if (actual[i].base != expected[i].base || actual[i].span != expected[i].span || actual[i].raw != expected[i].raw) {
            diff.present = true;
            diff.index = static_cast<int>(i);
            diff.hasExpected = true;
            diff.hasActual = true;
            diff.expected = {expected[i].base, expected[i].span, expected[i].raw};
            diff.actual = {actual[i].base, actual[i].span, actual[i].raw};
            kind = "call_mismatch";
            return false;
        }
    }
    return true;
}

Json CallArray(const std::array<int, 3>& a) {
    Json arr = JArr();
    for (int v : a) arr.arr.push_back(JNum(v));
    return arr;
}

Json FailureToJson(const Failure& f) {
    Json o = JObj();
    o.obj["kind"] = JStr(f.kind);
    o.obj["step"] = JNum(f.step);
    o.obj["stepKind"] = JStr(f.stepKind);
    o.obj["choices"] = f.choices.IsArray() ? f.choices : JArr();
    if (f.callDiff.present) {
        Json cd = JObj();
        cd.obj["index"] = JNum(f.callDiff.index);
        cd.obj["expected"] = f.callDiff.hasExpected ? CallArray(f.callDiff.expected) : JNull();
        cd.obj["actual"] = f.callDiff.hasActual ? CallArray(f.callDiff.actual) : JNull();
        o.obj["firstCallDiff"] = cd;
    } else {
        o.obj["firstCallDiff"] = JNull();
    }
    Json diffs = JArr();
    for (const DiffEntry& d : f.stateDiffs) {
        Json x = JObj();
        x.obj["path"] = JStr(d.path);
        x.obj["expected"] = d.expected;
        x.obj["actual"] = d.actual;
        diffs.arr.push_back(x);
    }
    o.obj["stateDiffs"] = diffs;
    if (f.leftover > 0) o.obj["leftover"] = JNum(f.leftover);
    return o;
}

void PrintFailure(int seed, const Failure& f) {
    std::cout << "FAIL seed " << seed << " paso " << f.step << " (" << f.stepKind << "): " << f.kind << "\n";
    if (f.choices.IsArray() && !f.choices.arr.empty()) {
        std::cout << "  choices: " << DumpJson(f.choices) << "\n";
    } else if (f.choices.IsString()) {
        std::cout << "  detalle: " << f.choices.str << "\n";
    }
    if (f.callDiff.present) {
        std::cout << "  llamada #" << f.callDiff.index << ": esperado "
                  << (f.callDiff.hasExpected ? DumpJson(CallArray(f.callDiff.expected)) : std::string("null"))
                  << " obtenido "
                  << (f.callDiff.hasActual ? DumpJson(CallArray(f.callDiff.actual)) : std::string("null")) << "\n";
    }
    for (const DiffEntry& d : f.stateDiffs) {
        std::cout << "  estado " << d.path << ": esperado " << DumpJson(d.expected)
                  << " obtenido " << DumpJson(d.actual) << "\n";
    }
    if (f.leftover > 0) std::cout << "  tiradas sin consumir: " << f.leftover << "\n";
}

struct CaseResult {
    int seed = 0;
    bool ok = true;
    int stepsCompared = 0;
    long long drawsCompared = 0;
    int roundtripChecks = 0;
    std::vector<Failure> failures;
};

bool rngDebugEvents() {
    static const bool enabled = std::getenv("PARITY_DEBUG_EVENTS") != nullptr;
    return enabled;
}

CaseResult RunCase(const cc::CcData& data, const Json& caseJson, bool roundtrip) {
    CaseResult res;
    res.seed = IntOf(caseJson, "seed");
    const Json* teamsJson = caseJson.Find("teams");
    if (!teamsJson || !teamsJson->IsObject()) throw std::runtime_error("caso sin teams");
    std::vector<cc::BattlePokemon> team1 = ParseTeam(teamsJson->At("p1"));
    std::vector<cc::BattlePokemon> team2 = ParseTeam(teamsJson->At("p2"));

    const Json* stepsJson = caseJson.Find("steps");
    std::vector<ExpectedDraw> startExpected;
    ReadExpectedDraws(caseJson.Find("startDraws"), startExpected);

    struct StepExpect {
        std::string kind;
        std::vector<ExpectedDraw> draws;
    };
    std::vector<StepExpect> expects;
    std::vector<int> raws;
    for (const ExpectedDraw& d : startExpected) raws.push_back(d.raw);
    if (stepsJson && stepsJson->IsArray()) {
        for (const Json& st : stepsJson->AsArray()) {
            StepExpect se;
            se.kind = StrOf(st, "kind", "turn");
            ReadExpectedDraws(st.Find("draws"), se.draws);
            for (const ExpectedDraw& d : se.draws) raws.push_back(d.raw);
            expects.push_back(std::move(se));
        }
    }
    res.drawsCompared = static_cast<long long>(startExpected.size());

    auto rng = std::make_unique<ParityRng>(raws);
    std::unique_ptr<cc::Battle> b;

    // --roundtrip (M1n-a): Serialize -> Restore con un ParityRng nuevo -> comprobar que el snapshot restaurado
    // es identico (y sin events) y que el estado del RNG coincide; la batalla pasa a ser la restaurada.
    auto roundtripNow = [&](Failure& f) {
        if (!roundtrip) return true;
        ++res.roundtripChecks;
        std::string snap;
        try {
            snap = b->Serialize();
        } catch (const std::exception& e) {
            f.kind = "roundtrip_error";
            f.choices = JStr(std::string("Serialize: ") + e.what());
            return false;
        }
        auto rng2 = std::make_unique<ParityRng>(std::vector<int>{});
        try {
            auto b2 = std::make_unique<cc::Battle>(cc::Battle::Restore(data, snap, *rng2));
            if (!b2->Events().empty()) {
                f.kind = "roundtrip_mismatch";
                f.choices = JStr("Events() no esta vacio tras Restore");
                return false;
            }
            if (b2->Serialize() != snap) {
                f.kind = "roundtrip_mismatch";
                f.choices = JStr("Restore->Serialize difiere del snapshot original");
                return false;
            }
            if (rng2->Remaining() != rng->Remaining() || rng2->Overdraws() != rng->Overdraws()) {
                f.kind = "roundtrip_mismatch";
                f.choices = JStr("cola/overdraws del RNG restaurado difiere");
                return false;
            }
            b = std::move(b2);
            rng = std::move(rng2);
            return true;
        } catch (const std::exception& e) {
            f.kind = "roundtrip_error";
            f.choices = JStr(std::string("Restore: ") + e.what());
            return false;
        }
    };

    try {
        b = std::make_unique<cc::Battle>(data, std::move(team1), std::move(team2), *rng);
        b->Start();
        {
            std::vector<RngCall> calls = rng->TakeCalls();
            Failure f;
            f.step = -1;
            f.stepKind = "start";
            std::string kind;
            if (!CompareCalls(calls, startExpected, f.callDiff, kind)) f.kind = kind;
            if (const Json* expStart = caseJson.Find("expectStart")) {
                const Json snap = BuildEngineSnapshot(*b);
                DiffBucket bucket;
                DiffJson(*expStart, snap, "", bucket);
                for (DiffEntry& e : bucket.entries) f.stateDiffs.push_back(std::move(e));
                if (!f.stateDiffs.empty() && f.kind.empty()) f.kind = "state_mismatch";
            }
            if (f.kind.empty()) roundtripNow(f);
            if (!f.kind.empty()) res.failures.push_back(std::move(f));
        }

        for (size_t si = 0; si < expects.size(); ++si) {
            const Json& st = stepsJson->AsArray()[si];
            const Json* choices = st.Find("choices");
            if (choices && choices->IsArray()) {
                for (const Json& c : choices->AsArray()) {
                    const int side = IntOf(c, "side", 0);
                    const std::string kind = StrOf(c, "kind", "move");
                    const int index = IntOf(c, "index", -1);
                    if (kind == "move") b->ChooseMove(side, index);
                    else if (kind == "switch") b->ChooseSwitch(side, index);
                }
            }
            if (!b->BothChosen()) {
                Failure f;
                f.kind = "choice_rejected";
                f.step = static_cast<int>(si);
                f.stepKind = expects[si].kind;
                if (choices) f.choices = *choices;
                res.failures.push_back(std::move(f));
                break;
            }
            // Round-trip tambien con las elecciones ya registradas (chosen[] parcial o completo) antes de Step.
            if (roundtrip) {
                Failure rf;
                rf.step = static_cast<int>(si);
                rf.stepKind = expects[si].kind;
                if (!roundtripNow(rf)) {
                    res.failures.push_back(std::move(rf));
                    break;
                }
            }
            b->Step();
            if (rngDebugEvents()) {
                std::cout << "  [events seed " << res.seed << " paso " << si << "]";
                for (const cc::Event& ev : b->Events()) {
                    std::cout << " {t=" << static_cast<int>(ev.type) << " s=" << ev.side << " mv=" << ev.moveId
                              << " v=" << ev.value << " txt=" << ev.text << "}";
                }
                std::cout << "\n";
            }
            res.stepsCompared++;
            res.drawsCompared += static_cast<long long>(expects[si].draws.size());
            std::vector<RngCall> calls = rng->TakeCalls();
            Failure f;
            f.step = static_cast<int>(si);
            f.stepKind = expects[si].kind;
            if (choices) f.choices = *choices;
            std::string kind;
            if (!CompareCalls(calls, expects[si].draws, f.callDiff, kind)) f.kind = kind;
            if (const Json* expect = st.Find("expect")) {
                const Json snap = BuildEngineSnapshot(*b);
                DiffBucket bucket;
                DiffJson(*expect, snap, "", bucket);
                for (DiffEntry& e : bucket.entries) f.stateDiffs.push_back(std::move(e));
                if (!f.stateDiffs.empty() && f.kind.empty()) f.kind = "state_mismatch";
            }
            if (f.kind.empty()) roundtripNow(f);
            if (!f.kind.empty()) res.failures.push_back(std::move(f));
        }

        if (rng->Remaining() > 0) {
            // Si ya hay fallos de paso, el leftover es consecuencia; solo se reporta como fallo
            // principal cuando no hay ninguno anterior.
            if (res.failures.empty()) {
                Failure f;
                f.kind = "leftover_draws";
                f.step = static_cast<int>(expects.size());
                f.leftover = static_cast<int>(rng->Remaining());
                res.failures.push_back(std::move(f));
            }
        }
    } catch (const std::exception& e) {
        Failure f;
        f.kind = "engine_error";
        f.step = -1;
        f.stepKind = "exception";
        f.choices = JStr(e.what());
        res.failures.push_back(std::move(f));
    }
    res.ok = res.failures.empty();
    return res;
}

Json CaseResultToJson(const CaseResult& r) {
    Json o = JObj();
    o.obj["seed"] = JNum(r.seed);
    o.obj["ok"] = JBool(r.ok);
    o.obj["stepsCompared"] = JNum(r.stepsCompared);
    o.obj["drawsCompared"] = JNum(static_cast<double>(r.drawsCompared));
    o.obj["roundtripChecks"] = JNum(r.roundtripChecks);
    Json failures = JArr();
    for (const Failure& f : r.failures) failures.arr.push_back(FailureToJson(f));
    o.obj["failures"] = failures;
    return o;
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 4) {
        std::cerr << "Uso: CellZeroParityRunner.exe <dataDir> <cases.json> <out.json> [--roundtrip] [--quiet]\n";
        return 2;
    }
    const std::string dataDir = argv[1];
    const std::string casesPath = argv[2];
    const std::string outPath = argv[3];
    bool roundtrip = false;
    bool quiet = false;
    for (int i = 4; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--roundtrip") roundtrip = true;
        else if (a == "--quiet") quiet = true;
        else {
            std::cerr << "Argumento desconocido: " << a << "\n";
            return 2;
        }
    }

    try {
        const cc::CcData data = cc::LoadCcData(dataDir);
        const Json root = cc::ParseJson(cc::ReadTextFile(casesPath));
        if (!root.IsObject()) throw std::runtime_error("casos: se esperaba un objeto raíz");
        const Json* casesJson = root.Find("cases");
        if (!casesJson || !casesJson->IsArray()) throw std::runtime_error("casos: falta el array 'cases'");

        Json out = JObj();
        out.obj["schema"] = JNum(1);
        out.obj["showdown"] = JStr(StrOf(root, "showdown"));
        out.obj["profile"] = JStr(StrOf(root, "profile"));
        out.obj["roundtripRequested"] = JBool(roundtrip);
        out.obj["roundtripSupported"] = JBool(true);
        out.obj["roundtripNote"] = JStr("");

        Json results = JArr();
        int passed = 0;
        int failed = 0;
        int totalSteps = 0;
        long long totalDraws = 0;
        long long totalRoundtrip = 0;
        for (const Json& caseJson : casesJson->AsArray()) {
            CaseResult r = RunCase(data, caseJson, roundtrip);
            if (r.ok) {
                ++passed;
            } else {
                ++failed;
                if (!quiet) {
                    size_t printed = 0;
                    for (const Failure& f : r.failures) {
                        if (printed >= 4) break;
                        PrintFailure(r.seed, f);
                        ++printed;
                    }
                    if (r.failures.size() > printed) {
                        std::cout << "  ... y " << (r.failures.size() - printed) << " fallos mas en la seed " << r.seed << "\n";
                    }
                }
            }
            totalSteps += r.stepsCompared;
            totalDraws += r.drawsCompared;
            totalRoundtrip += r.roundtripChecks;
            results.arr.push_back(CaseResultToJson(r));
        }
        out.obj["cases"] = results;
        out.obj["roundtripChecks"] = JNum(static_cast<double>(totalRoundtrip));
        Json totals = JObj();
        totals.obj["cases"] = JNum(static_cast<double>(results.arr.size()));
        totals.obj["passed"] = JNum(passed);
        totals.obj["failed"] = JNum(failed);
        totals.obj["stepsCompared"] = JNum(totalSteps);
        totals.obj["drawsCompared"] = JNum(static_cast<double>(totalDraws));
        totals.obj["roundtripChecks"] = JNum(static_cast<double>(totalRoundtrip));
        out.obj["totals"] = totals;

        std::ofstream file(outPath, std::ios::binary | std::ios::trunc);
        if (!file) throw std::runtime_error("no se puede escribir " + outPath);
        file << DumpJson(out) << "\n";
        if (!file) throw std::runtime_error("error escribiendo " + outPath);
        file.close();

        if (!quiet) {
            std::cout << "Runner: " << results.arr.size() << " casos, " << passed << " pass, " << failed
                      << " fail; pasos=" << totalSteps << ", tiradas=" << totalDraws;
            if (roundtrip) std::cout << ", roundtrip=" << totalRoundtrip;
            std::cout << "\n";
        }
        return failed == 0 ? 0 : 1;
    } catch (const std::exception& e) {
        std::cerr << "ERROR: " << e.what() << "\n";
        return 2;
    }
}
