// Tests de CellZeroCore v0 (M1a). Los numeros *parity* salen de Showdown real (game/tools/parity/probe.cjs).
#include "CcBattle.h"
#include "CcData.h"
#include "CcJson.h"
#include "CcProgress.h"

#include <cmath>
#include <cstdio>
#include <functional>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using namespace cc;

static std::string gDataDir;
static int gChecks = 0;
static int gFailures = 0;

struct TestCase {
    std::string name;
    std::function<void()> fn;
};
static std::vector<TestCase>& Tests() {
    static std::vector<TestCase> t;
    return t;
}
struct Registrar {
    Registrar(const char* name, std::function<void()> fn) { Tests().push_back({name, std::move(fn)}); }
};

#define TEST(name)                                                   \
    static void Test_##name();                                       \
    static Registrar Reg_##name(#name, Test_##name);                 \
    static void Test_##name()

#define CHECK(cond)                                                            \
    do {                                                                       \
        ++gChecks;                                                             \
        if (!(cond)) {                                                         \
            ++gFailures;                                                       \
            std::printf("  FALLO %s:%d: %s\n", __FILE__, __LINE__, #cond);     \
        }                                                                      \
    } while (0)

static CcData& D() {
    static CcData data = LoadCcData(gDataDir);
    return data;
}

static BattlePokemon Mon(const char* species, int level, std::vector<std::string> moves, const char* nature = "") {
    BattlePokemon p;
    p.speciesId = species;
    p.level = level;
    p.natureId = nature;
    for (size_t i = 0; i < moves.size() && i < 4; ++i) p.moveIds[i] = moves[i];
    return p;
}

static BattlePokemon MonAb(const char* species, int level, const char* ability, std::vector<std::string> moves, const char* nature = "") {
    BattlePokemon p = Mon(species, level, std::move(moves), nature);
    p.abilityId = ability;
    return p;
}

static BattlePokemon MonIt(const char* species, int level, const char* ability, const char* item, std::vector<std::string> moves, const char* nature = "") {
    BattlePokemon p = MonAb(species, level, ability, std::move(moves), nature);
    p.itemId = item;
    return p;
}

// ---------------------------------------------------------------- datos

TEST(json_parser) {
    Json j = ParseJson("{\"a\":[1,true,null,\"x\\u00e9\"],\"b\":-2.5,\"c\":{\"k\":\"v\"}}");
    CHECK(j.At("a").AsArray().size() == 4);
    CHECK(j.At("a").AsArray()[1].AsBool());
    CHECK(j.At("a").AsArray()[2].IsNull());
    CHECK(j.At("a").AsArray()[3].AsString() == "x\xC3\xA9");
    CHECK(j.At("b").AsNumber() == -2.5);
    CHECK(j.At("c").At("k").AsString() == "v");
    bool threw = false;
    try {
        ParseJson("{bad}");
    } catch (const std::exception&) {
        threw = true;
    }
    CHECK(threw);
    threw = false;
    try {
        ParseJson("{\"a\":1} basura");
    } catch (const std::exception&) {
        threw = true;
    }
    CHECK(threw);
}

TEST(data_loads) {
    CcData& d = D();
    CHECK(d.types.size() == 19);
    CHECK(d.species.size() == 1416);
    CHECK(d.moves.size() == 951);
    CHECK(d.natures.size() == 25);
    CHECK(d.abilities.size() == 317);
    CHECK(d.items.size() == 581);

    const SpeciesData& pikachu = d.Species("pikachu");
    CHECK(pikachu.nameEs == "Pikachu");
    CHECK(pikachu.types.size() == 1 && pikachu.types[0] == "electric");
    CHECK(pikachu.baseStats.hp == 35 && pikachu.baseStats.spe == 90);

    const MoveData& scratch = d.Move("scratch");
    CHECK(scratch.nameEs == "Ara\xC3\xB1" "azo");
    CHECK(scratch.basePower == 40 && scratch.hasAccuracy && scratch.accuracy == 100 && scratch.pp == 35);
    CHECK(scratch.category == "Physical" && scratch.type == "normal" && scratch.target == "normal");

    const MoveData& swift = d.Move("swift");
    CHECK(!swift.hasAccuracy); // accuracy: true en Showdown

    const MoveData& tb = d.Move("thunderbolt");
    CHECK(tb.secondary.chance == 10 && tb.secondary.status == "par");

    const MoveData& growl = d.Move("growl");
    CHECK(growl.boosts.size() == 1 && growl.boosts.at("atk") == -1);

    const MoveData& sd = d.Move("swordsdance");
    CHECK(sd.target == "self" && sd.boosts.at("atk") == 2);

    const MoveData& tw = d.Move("thunderwave");
    CHECK(tw.status == "par" && tw.hasAccuracy && tw.accuracy == 90);

    const MoveData& wisp = d.Move("willowisp");
    CHECK(wisp.status == "brn" && wisp.hasAccuracy && wisp.accuracy == 85);
}

// ---------------------------------------------------------------- stats y tipos

TEST(stats) {
    CcData& d = D();
    BattlePokemon p = Mon("pikachu", 50, {"thunderbolt"});
    InitBattlePokemon(d, p);
    CHECK(p.stats[StatHp] == 110 && p.stats[StatAtk] == 75 && p.stats[StatDef] == 60);
    CHECK(p.stats[StatSpa] == 70 && p.stats[StatSpd] == 70 && p.stats[StatSpe] == 110);
    CHECK(p.hp == 110 && p.pp[0] == 15);

    BattlePokemon b = Mon("blastoise", 50, {"surf"});
    InitBattlePokemon(d, b);
    CHECK(b.stats[StatHp] == 154 && b.stats[StatAtk] == 103 && b.stats[StatDef] == 120);
    CHECK(b.stats[StatSpa] == 105 && b.stats[StatSpd] == 125 && b.stats[StatSpe] == 98);

    BattlePokemon modest = Mon("pikachu", 50, {"thunderbolt"}, "modest");
    InitBattlePokemon(d, modest);
    CHECK(modest.stats[StatSpa] == 77 && modest.stats[StatAtk] == 67);

    BattlePokemon zard = Mon("charizard", 50, {"flamethrower"});
    InitBattlePokemon(d, zard);
    CHECK(zard.stats[StatHp] == 153 && zard.stats[StatAtk] == 104 && zard.stats[StatDef] == 98);
    CHECK(zard.stats[StatSpa] == 129 && zard.stats[StatSpd] == 105 && zard.stats[StatSpe] == 120);

    BattlePokemon snorlax = Mon("snorlax", 50, {"tackle"});
    InitBattlePokemon(d, snorlax);
    CHECK(snorlax.stats[StatHp] == 235 && snorlax.stats[StatAtk] == 130 && snorlax.stats[StatDef] == 85);
    CHECK(snorlax.stats[StatSpa] == 85 && snorlax.stats[StatSpd] == 130 && snorlax.stats[StatSpe] == 50);
}

TEST(types) {
    CcData& d = D();
    CHECK(TypeEffectiveness(d, "electric", {"water"}) == 2.0);
    CHECK(TypeEffectiveness(d, "water", {"electric"}) == 1.0);
    CHECK(TypeEffectiveness(d, "normal", {"ghost", "poison"}) == 0.0);
    CHECK(TypeEffectiveness(d, "fire", {"grass", "steel"}) == 4.0);
    CHECK(TypeEffectiveness(d, "electric", {"ground"}) == 0.0);
    CHECK(TypeEffectiveness(d, "ice", {"dragon", "flying"}) == 4.0);
    CHECK(TypeEffectiveness(d, "fighting", {"ghost"}) == 0.0);
}

// ---------------------------------------------------------------- dano (paridad Showdown)

TEST(damage_parity) {
    CcData& d = D();
    BattlePokemon pikachu = Mon("pikachu", 50, {"thunderbolt"});
    BattlePokemon blastoise = Mon("blastoise", 50, {"surf"});
    InitBattlePokemon(d, pikachu);
    InitBattlePokemon(d, blastoise);
    const MoveData& tb = d.Move("thunderbolt");
    const MoveData& surf = d.Move("surf");
    CHECK(CalcDamage(d, pikachu, blastoise, tb, false, 15) == 60);
    CHECK(CalcDamage(d, pikachu, blastoise, tb, false, 0) == 72);
    CHECK(CalcDamage(d, pikachu, blastoise, tb, true, 15) == 90);
    CHECK(CalcDamage(d, blastoise, pikachu, surf, false, 15) == 76);
    CHECK(CalcDamage(d, blastoise, pikachu, surf, false, 0) == 91);

    // Quemadura: Tackle de Snorlax quemado contra Charizard = 15 (sin quemar = 31)
    BattlePokemon zard = Mon("charizard", 50, {"willowisp"});
    BattlePokemon snorlax = Mon("snorlax", 50, {"tackle"});
    InitBattlePokemon(d, zard);
    InitBattlePokemon(d, snorlax);
    const MoveData& tackle = d.Move("tackle");
    CHECK(CalcDamage(d, snorlax, zard, tackle, false, 15) == 31);
    snorlax.status = Status::Burn;
    CHECK(CalcDamage(d, snorlax, zard, tackle, false, 15) == 15);
    snorlax.status = Status::None;

    // +2 Ataque: Scratch de Charmander a Snorlax = 26 (sin boost = 13)
    BattlePokemon charmander = Mon("charmander", 50, {"scratch"});
    InitBattlePokemon(d, charmander);
    const MoveData& scratch = d.Move("scratch");
    CHECK(CalcDamage(d, charmander, snorlax, scratch, false, 15) == 13);
    charmander.boosts[StatAtk] = 2;
    CHECK(CalcDamage(d, charmander, snorlax, scratch, false, 15) == 26);

    // Charge de estado no hace dano
    CHECK(CalcDamage(d, zard, snorlax, d.Move("willowisp"), false, 15) == 0);
}

// ---------------------------------------------------------------- turnos (paridad Showdown)

TEST(turn_bolt_roll15) {
    CcData& d = D();
    ScriptedRng rng({0, 23, 15, 99, 0, 23, 15});
    Battle b(d, Mon("pikachu", 50, {"thunderbolt"}), Mon("blastoise", 50, {"surf"}), rng);
    b.Start();
    b.ChooseMove(0, 0);
    b.ChooseMove(1, 0);
    b.Step();
    CHECK(b.Get(0).hp == 34);
    CHECK(b.Get(1).hp == 94);
    CHECK(b.Get(0).pp[0] == 14);
    CHECK(b.Get(1).pp[0] == 14);
    CHECK(rng.Empty());
    CHECK(b.TurnCount() == 1);
    CHECK(b.Winner() == -1);
    CHECK(b.FindEvent(EventType::Crit) == nullptr);
    const Event* eff = b.FindEvent(EventType::Effectiveness);
    CHECK(eff != nullptr && eff->mult == 2.0);
    int dmgCount = 0;
    for (const Event& e : b.Events()) {
        if (e.type == EventType::Damage) ++dmgCount;
    }
    CHECK(dmgCount == 2);
}

TEST(turn_bolt_roll0) {
    CcData& d = D();
    ScriptedRng rng({0, 23, 0, 99, 0, 23, 0});
    Battle b(d, Mon("pikachu", 50, {"thunderbolt"}), Mon("blastoise", 50, {"surf"}), rng);
    b.Start();
    b.ChooseMove(0, 0);
    b.ChooseMove(1, 0);
    b.Step();
    CHECK(b.Get(0).hp == 19);
    CHECK(b.Get(1).hp == 82);
    CHECK(rng.Empty());
}

TEST(turn_bolt_crit) {
    CcData& d = D();
    ScriptedRng rng({0, 0, 15, 99, 0, 23, 15});
    Battle b(d, Mon("pikachu", 50, {"thunderbolt"}), Mon("blastoise", 50, {"surf"}), rng);
    b.Start();
    b.ChooseMove(0, 0);
    b.ChooseMove(1, 0);
    b.Step();
    CHECK(b.Get(0).hp == 34);
    CHECK(b.Get(1).hp == 64);
    CHECK(b.FindEvent(EventType::Crit) != nullptr);
    CHECK(rng.Empty());
}

TEST(turn_wisp_burn) {
    CcData& d = D();
    ScriptedRng rng({0, 0, 23, 15});
    Battle b(d, Mon("charizard", 50, {"willowisp"}), Mon("snorlax", 50, {"tackle"}), rng);
    b.Start();
    b.ChooseMove(0, 0);
    b.ChooseMove(1, 0);
    b.Step();
    CHECK(b.Get(1).status == Status::Burn);
    CHECK(b.Get(1).hp == 221);   // 235 - 14 de residuo de quemadura
    CHECK(b.Get(0).hp == 138);   // 153 - 15 (Tackle quemado)
    CHECK(b.FindEvent(EventType::StatusApplied) != nullptr);
    const Event* sd = b.FindEvent(EventType::StatusDamage);
    CHECK(sd != nullptr && sd->value == 14 && sd->side == 1);
    CHECK(rng.Empty());
}

TEST(turn_wisp_miss) {
    CcData& d = D();
    ScriptedRng rng({99, 0, 23, 15});
    Battle b(d, Mon("charizard", 50, {"willowisp"}), Mon("snorlax", 50, {"tackle"}), rng);
    b.Start();
    b.ChooseMove(0, 0);
    b.ChooseMove(1, 0);
    b.Step();
    CHECK(b.FindEvent(EventType::Miss) != nullptr);
    CHECK(b.Get(1).status == Status::None);
    CHECK(b.Get(1).hp == 235);
    CHECK(b.Get(0).hp == 122);
    CHECK(rng.Empty());
}

TEST(turn_dance_two_turns) {
    CcData& d = D();
    ScriptedRng rng({0, 23, 15, 0, 23, 15, 0, 23, 15});
    Battle b(d, Mon("charmander", 50, {"swordsdance", "scratch"}), Mon("snorlax", 50, {"tackle"}), rng);
    b.Start();
    // Turno 1: Danza Espada + Placaje de Snorlax
    b.ChooseMove(0, 0);
    b.ChooseMove(1, 0);
    b.Step();
    CHECK(b.Get(0).boosts[StatAtk] == 2);
    CHECK(b.Get(0).hp == 66);
    CHECK(b.Get(1).hp == 235);
    CHECK(b.FindEvent(EventType::Boost) != nullptr);
    // Turno 2: AraÃ±azo con +2 + Placaje
    b.ChooseMove(0, 1);
    b.ChooseMove(1, 0);
    b.Step();
    CHECK(b.Get(1).hp == 209);
    CHECK(b.Get(0).hp == 18);
    CHECK(rng.Empty());
}

TEST(priority_order) {
    CcData& d = D();
    // Snorlax (lento) con Quick Attack (prioridad +1) va antes que Tackle de Blastoise
    ScriptedRng rng({0, 23, 15, 0, 23, 15});
    Battle b(d, Mon("blastoise", 50, {"tackle"}), Mon("snorlax", 50, {"quickattack"}), rng);
    b.Start();
    b.ChooseMove(0, 0);
    b.ChooseMove(1, 0);
    b.Step();
    const Event* mv = b.FindEvent(EventType::MoveUsed);
    CHECK(mv != nullptr && mv->moveId == "quickattack" && mv->side == 1);
    CHECK(b.Get(0).hp == 129);
    CHECK(b.Get(1).hp == 216);
    CHECK(rng.Empty());
}

TEST(immunity_before_accuracy) {
    CcData& d = D();
    // Onda Trueno (Electrico) a Sandshrew (Tierra): inmune SIN gastar tiradas; Scratch de Sandshrew (0,23,15) -> Pikachu 86
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, Mon("pikachu", 50, {"thunderwave"}), Mon("sandshrew", 50, {"scratch"}), rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::None);
        CHECK(b.Get(0).hp == 86);
        CHECK(rng.Empty());
        bool immune = false;
        for (const Event& e : b.Events()) {
            if (e.type == EventType::Failed && e.text == "typeimmune") immune = true;
        }
        CHECK(immune);
    }
    // Tackle (Normal) a Gengar (Fantasma): inmune y 0 tiradas (Gengar hace Splash, que no gasta nada)
    {
        ScriptedRng rng({});
        Battle b(d, Mon("pikachu", 50, {"tackle"}), Mon("gengar", 50, {"splash"}), rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(rng.Empty());
        CHECK(b.Get(1).hp == 135);
        CHECK(b.Get(1).status == Status::None);
    }
}

TEST(status_moves_ignore_type_immunity) {
    CcData& d = D();
    // Growl (Normal, ignoreImmunity=true) baja Ataque a Gengar (Fantasma): solo gasta la tirada de precision 100
    ScriptedRng rng({0});
    Battle b(d, Mon("mew", 50, {"growl"}), Mon("gengar", 50, {"splash"}), rng);
    b.Start();
    b.ChooseMove(0, 0);
    b.ChooseMove(1, 0);
    b.Step();
    CHECK(b.Get(1).boosts[StatAtk] == -1);
    CHECK(b.Get(0).boosts[StatAtk] == 0);
    CHECK(rng.Empty());
}

TEST(fourslash_resist_rounding) {
    CcData& d = D();
    BattlePokemon mew = Mon("mew", 50, {"aerialace"});
    BattlePokemon aron = Mon("aron", 50, {"splash"});
    InitBattlePokemon(d, mew);
    InitBattlePokemon(d, aron);
    CHECK(aron.stats[StatHp] == 125);
    const MoveData& aa = d.Move("aerialace");
    CHECK(!aa.hasAccuracy); // Aerial Ace siempre acierta
    // 0.25x = dos trunc(dmg/2) seguidos (Showdown): 23 -> 11 -> 5
    CHECK(CalcDamage(d, mew, aron, aa, false, 15) == 5);
    // critico (pre-tipo 39): 39 -> 19 -> 9
    CHECK(CalcDamage(d, mew, aron, aa, true, 7) == 9);
    ScriptedRng rng({23, 15});
    Battle b(d, Mon("mew", 50, {"aerialace"}), Mon("aron", 50, {"splash"}), rng);
    b.Start();
    b.ChooseMove(0, 0);
    b.ChooseMove(1, 0);
    b.Step();
    CHECK(b.Get(1).hp == 120);
    CHECK(rng.Empty());
}

TEST(paralysis_after_boosts) {
    CcData& d = D();
    BattlePokemon vap = Mon("vaporeon", 50, {"tackle"});
    InitBattlePokemon(d, vap);
    CHECK(vap.stats[StatSpe] == 85);
    vap.status = Status::Paralysis;
    vap.boosts[StatSpe] = 0;
    CHECK(BoostedStat(d, vap, StatSpe) == 42);
    vap.boosts[StatSpe] = 2;
    CHECK(BoostedStat(d, vap, StatSpe) == 85);
    vap.boosts[StatSpe] = 3;
    CHECK(BoostedStat(d, vap, StatSpe) == 106);
    vap.boosts[StatSpe] = -3;
    CHECK(BoostedStat(d, vap, StatSpe) == 17);
    CHECK(BoostedStat(d, vap, -1) == 0);
}

TEST(boost_targets_singles) {
    CcData& d = D();
    // Howl (target "allies") sube el Ataque del usuario, no del rival
    {
        ScriptedRng rng({});
        Battle b(d, Mon("pikachu", 50, {"howl"}), Mon("snorlax", 50, {"splash"}), rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).boosts[StatAtk] == 1);
        CHECK(b.Get(1).boosts[StatAtk] == 0);
        CHECK(rng.Empty());
    }
    // Coaching (target "adjacentAlly") no tiene objetivo en individuales: falla sin tocar boosts
    {
        ScriptedRng rng({});
        Battle b(d, Mon("pikachu", 50, {"coaching"}), Mon("snorlax", 50, {"splash"}), rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).boosts[StatAtk] == 0 && b.Get(1).boosts[StatAtk] == 0);
        CHECK(b.Get(0).boosts[StatDef] == 0 && b.Get(1).boosts[StatDef] == 0);
        bool noTarget = false;
        for (const Event& e : b.Events()) {
            if (e.type == EventType::Failed && e.text == "notarget") noTarget = true;
        }
        CHECK(noTarget);
    }
}

TEST(toxic_scaling) {
    CcData& d = D();
    ScriptedRng rng({0, 0, 0});
    Battle b(d, Mon("snorlax", 50, {"toxic"}), Mon("blastoise", 50, {"splash"}), rng);
    b.Start();
    const int expected[3] = {145, 127, 100}; // 154 - 9, - 18, - 27 (1/16, 2/16, 3/16)
    for (int t = 0; t < 3; ++t) {
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::BadlyPoisoned);
        CHECK(b.Get(1).hp == expected[t]);
    }
    CHECK(rng.Empty());
}

TEST(residual_order_and_winner) {
    CcData& d = D();
    // Ambos quemados a 1 PS: el mas rapido (Pikachu 110) cae primero -> gana Snorlax (bando 0)
    {
        ScriptedRng rng({});
        Battle b(d, Mon("snorlax", 50, {"splash"}), Mon("pikachu", 50, {"splash"}), rng);
        b.Start();
        b.Mutable(0).status = Status::Burn;
        b.Mutable(0).hp = 1;
        b.Mutable(1).status = Status::Burn;
        b.Mutable(1).hp = 1;
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Winner() == 0);
        CHECK(b.Get(1).fainted && !b.Get(0).fainted);
    }
    // Veneno (orden 9) va antes que quemadura (orden 10): Snorlax (lento) envenenado cae primero -> gana Pikachu (bando 1)
    {
        ScriptedRng rng({});
        Battle b(d, Mon("snorlax", 50, {"splash"}), Mon("pikachu", 50, {"splash"}), rng);
        b.Start();
        b.Mutable(0).status = Status::Poison;
        b.Mutable(0).hp = 1;
        b.Mutable(1).status = Status::Burn;
        b.Mutable(1).hp = 1;
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Winner() == 1);
        CHECK(b.Get(0).fainted && !b.Get(1).fainted);
    }
}

TEST(status_immunities) {
    CcData& d = D();
    // Onda Trueno a un Electrico: pasa el tipo, pero Electrico no se paraliza
    // (cola: empate Random(2)=0, precision de TW=0, Scratch: precision 23, critico 15, dano 0)
    {
        ScriptedRng rng({0, 0, 23, 15, 0});
        Battle b(d, Mon("pikachu", 50, {"thunderwave"}), Mon("pikachu", 50, {"scratch"}), rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::None);
        CHECK(rng.Empty());
    }
    // Will-O-Wisp a Charizard (Fuego): no se quema
    {
        ScriptedRng rng({0, 0, 23, 15});
        Battle b(d, Mon("charizard", 50, {"willowisp"}), Mon("charmander", 50, {"scratch"}), rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::None);
        bool statusImmune = false;
        for (const Event& e : b.Events()) {
            if (e.type == EventType::Failed && e.text == "statusimmune") statusImmune = true;
        }
        CHECK(statusImmune);
        CHECK(rng.Empty());
    }
}

TEST(paralysis_speed_and_fullpara) {
    CcData& d = D();
    // T1: Charmander (85) AraÃ±azo a Snorlax (222); Snorlax (50) Onda Trueno paraliza a Charmander (velocidad 42).
    // T2: Snorlax (50 > 42) va primero y Placaje deja a Charmander a 66; Charmander se queda totalmente paralizado.
    ScriptedRng rng({0, 23, 15, 0, 0, 23, 15, 0});
    Battle b(d, Mon("charmander", 50, {"scratch"}), Mon("snorlax", 50, {"thunderwave", "tackle"}), rng);
    b.Start();
    b.ChooseMove(0, 0);
    b.ChooseMove(1, 0);
    b.Step();
    CHECK(b.Get(1).hp == 222);
    CHECK(b.Get(0).status == Status::Paralysis);
    CHECK(BoostedStat(d, b.Get(0), StatSpe) == 42);
    b.ChooseMove(0, 0);
    b.ChooseMove(1, 1);
    b.Step();
    CHECK(b.Get(0).hp == 66);
    CHECK(b.Get(1).hp == 222);
    bool fullPara = false;
    for (const Event& e : b.Events()) {
        if (e.type == EventType::Failed && e.text == "fullyparalyzed" && e.side == 0) fullPara = true;
    }
    CHECK(fullPara);
    CHECK(rng.Empty());
}

TEST(poison_residual) {
    CcData& d = D();
    // Blastoise Tackle -> Snorlax 207; Snorlax Polvo Veneno -> Blastoise envenenado; residuo 154/8 = 19 -> 135
    ScriptedRng rng({0, 23, 15, 0});
    Battle b(d, Mon("snorlax", 50, {"poisonpowder"}), Mon("blastoise", 50, {"tackle"}), rng);
    b.Start();
    b.ChooseMove(0, 0);
    b.ChooseMove(1, 0);
    b.Step();
    CHECK(b.Get(0).hp == 216);
    CHECK(b.Get(1).status == Status::Poison);
    CHECK(b.Get(1).hp == 135);
    const Event* sd = b.FindEvent(EventType::StatusDamage);
    CHECK(sd != nullptr && sd->value == 19 && sd->side == 1);
    CHECK(rng.Empty());
}

TEST(boost_stage_caps) {
    CcData& d = D();
    // Growl repetido no pasa de -6; a -6 el Ataque de Snorlax (130) queda en 65? (130*2/8=32)
    ScriptedRng rng({0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0});
    Battle b(d, Mon("pikachu", 50, {"growl"}), Mon("snorlax", 50, {"splash"}), rng);
    b.Start();
    for (int i = 0; i < 6; ++i) {
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
    }
    CHECK(b.Get(1).boosts[StatAtk] == -6);
    // 130 con -6 = 130*2/(2+6) = 32
    CHECK(BoostedStat(d, b.Get(1), StatAtk) == 32);
    // Septima vez: BoostFailed
    b.ChooseMove(0, 0);
    b.ChooseMove(1, 0);
    b.Step();
    CHECK(b.FindEvent(EventType::BoostFailed) != nullptr);
    CHECK(b.Get(1).boosts[StatAtk] == -6);
}

// ---------------------------------------------------------------- M1b: equipos, cambios, empates, critRatio

TEST(switch_voluntary) {
    CcData& d = D();
    // Sonda switch_in: T1 Blastoise Tackle->Charmander 89 y Scratch->Blastoise 144;
    // T2 cambio a Pikachu, Tackle de Blastoise golpea al que entra: Pikachu 83/110.
    ScriptedRng rng({0, 23, 15, 0, 23, 15, 0, 23, 15});
    Battle b(d, std::vector<BattlePokemon>{Mon("charmander", 50, {"scratch"}), Mon("pikachu", 50, {"thunderbolt"})},
             std::vector<BattlePokemon>{Mon("blastoise", 50, {"tackle"}), Mon("snorlax", 50, {"tackle"})}, rng);
    b.Start();
    CHECK(b.TeamSize(0) == 2 && b.TeamSize(1) == 2);
    CHECK(b.ActiveIndex(0) == 0 && b.ActiveIndex(1) == 0);
    CHECK(b.TeamMember(0, 1).speciesId == "pikachu");
    b.ChooseMove(0, 0);
    b.ChooseMove(1, 0);
    b.Step();
    CHECK(b.Get(0).hp == 89);
    CHECK(b.Get(1).hp == 144);
    b.ChooseSwitch(0, 1);
    b.ChooseMove(1, 0);
    b.Step();
    CHECK(b.ActiveIndex(0) == 1);
    CHECK(b.Get(0).speciesId == "pikachu");
    CHECK(b.Get(0).hp == 83);
    CHECK(b.Get(1).hp == 144);
    CHECK(!b.Events().empty() && b.Events()[0].type == EventType::Switched && b.Events()[0].side == 0 && b.Events()[0].value == 1);
    CHECK(b.FindEvent(EventType::Damage) != nullptr);
    CHECK(rng.Empty());
}

TEST(ko_and_replacement) {
    CcData& d = D();
    // Sonda ko_replace: T1 Trueno debilita a Blastoise L5; T2 solo reemplazo (0 tiradas); T3 Trueno debilita a Snorlax L5 -> gana p1.
    ScriptedRng rng({0, 23, 15, 99, 0, 23, 15, 99});
    Battle b(d, std::vector<BattlePokemon>{Mon("pikachu", 50, {"thunderbolt"}), Mon("charmander", 50, {"scratch"})},
             std::vector<BattlePokemon>{Mon("blastoise", 5, {"splash"}), Mon("snorlax", 5, {"splash"})}, rng);
    b.Start();
    b.ChooseMove(0, 0);
    b.ChooseMove(1, 0);
    b.Step();
    CHECK(b.Get(1).hp == 0 && b.Get(1).fainted);
    CHECK(b.TeamMember(1, 0).fainted);
    CHECK(b.Winner() == -1);
    CHECK(b.NeedsReplacement(1) && !b.NeedsReplacement(0));
    const int turnAfterKo = b.TurnCount();
    // T2: solo el bando 1 elige cambio; el bando 0 no necesita elegir nada
    b.ChooseSwitch(1, 1);
    CHECK(b.BothChosen());
    b.Step();
    CHECK(b.ActiveIndex(1) == 1);
    CHECK(b.Get(1).speciesId == "snorlax");
    CHECK(b.Get(1).hp == 32);
    CHECK(!b.NeedsReplacement(1));
    CHECK(b.TurnCount() == turnAfterKo); // el reemplazo no cuenta como turno
    CHECK(rng.Remaining() == 4);         // T1 gasto 4 (incluida la tirada secundaria tras el KO); el reemplazo 0
    CHECK(b.FindEvent(EventType::Switched) != nullptr);
    // T3: turno normal; Trueno debilita a Snorlax L5 -> gana bando 0
    b.ChooseMove(0, 0);
    b.ChooseMove(1, 0);
    b.Step();
    CHECK(b.Get(1).hp == 0);
    CHECK(b.Winner() == 0);
    CHECK(rng.Empty());
    CHECK(b.TurnCount() == turnAfterKo + 1);
    // Con ganador decidido, Step no hace nada
    b.ChooseMove(0, 0);
    b.ChooseMove(1, 0);
    b.Step();
    CHECK(rng.Empty());
}

TEST(replacement_clears_other_side_choice) {
    CcData& d = D();
    ScriptedRng rng({0, 23, 15, 99}); // T1: Trueno debilita a Blastoise L5
    Battle b(d, std::vector<BattlePokemon>{Mon("pikachu", 50, {"thunderbolt"}), Mon("charmander", 50, {"scratch"})},
             std::vector<BattlePokemon>{Mon("blastoise", 5, {"splash"}), Mon("snorlax", 5, {"splash"}), Mon("charmander", 5, {"scratch"})}, rng);
    b.Start();
    b.ChooseMove(0, 0);
    b.ChooseMove(1, 0);
    b.Step();
    CHECK(b.NeedsReplacement(1));
    // El driver elige tambien para el bando 0 durante el paso de reemplazo: esa eleccion NO debe sobrevivir
    b.ChooseMove(0, 0);
    b.ChooseSwitch(1, 1);
    CHECK(b.BothChosen());
    b.Step();
    CHECK(b.ActiveIndex(1) == 1);
    CHECK(!b.HasChosen(0));
    CHECK(!b.HasChosen(1));
    // Turno siguiente: solo elige el bando 1 -> no se puede avanzar ni se dispara el Trueno del bando 0
    b.ChooseSwitch(1, 2);
    CHECK(!b.BothChosen());
    b.Step();
    CHECK(b.TurnCount() == 1);
    CHECK(b.Get(0).pp[0] == 14); // solo el Trueno del T1
    CHECK(b.ActiveIndex(1) == 1);
    CHECK(rng.Empty());
}

TEST(switch_choices_invalid) {
    CcData& d = D();
    ScriptedRng rng({0, 23, 15, 0, 23, 15});
    Battle b(d, std::vector<BattlePokemon>{Mon("charmander", 50, {"scratch"}), Mon("pikachu", 50, {"thunderbolt"})},
             std::vector<BattlePokemon>{Mon("blastoise", 50, {"tackle"})}, rng);
    b.Start();
    // Cambiar al activo (indice 0) no es valido -> no se puede avanzar
    b.ChooseSwitch(0, 0);
    b.ChooseMove(1, 0);
    CHECK(!b.BothChosen());
    b.Step();
    CHECK(b.TurnCount() == 0 && rng.Remaining() == 6);
    // Indice fuera de rango
    b.ChooseSwitch(0, 5);
    CHECK(!b.BothChosen());
    // Cambio valido a Pikachu; el rival sigue con su move elegido
    b.ChooseSwitch(0, 1);
    CHECK(b.BothChosen());
    b.Step();
    CHECK(b.ActiveIndex(0) == 1);
    CHECK(b.TurnCount() == 1);
}

TEST(speed_tie) {
    CcData& d = D();
    // Dos Pikachu identicos con Trueno. Primera tirada: Random(2). Con 1 -> va primero el bando 1.
    {
        ScriptedRng rng({1, 0, 23, 15, 99, 0, 23, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{Mon("pikachu", 50, {"thunderbolt"})},
                 std::vector<BattlePokemon>{Mon("pikachu", 50, {"thunderbolt"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        const Event* mv = b.FindEvent(EventType::MoveUsed);
        CHECK(mv != nullptr && mv->side == 1);
        // Trueno de Electrico a Electrico (0.5x): base 41 -> roll 15 = 34 -> STAB 51 -> /2 = 25 -> 110-25 = 85
        CHECK(b.Get(0).hp == 85);
        CHECK(b.Get(1).hp == 85);
        CHECK(rng.Empty());
    }
    // Con 0 -> va primero el bando 0
    {
        ScriptedRng rng({0, 0, 23, 15, 99, 0, 23, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{Mon("pikachu", 50, {"thunderbolt"})},
                 std::vector<BattlePokemon>{Mon("pikachu", 50, {"thunderbolt"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        const Event* mv = b.FindEvent(EventType::MoveUsed);
        CHECK(mv != nullptr && mv->side == 0);
        CHECK(rng.Empty());
    }
}

TEST(stoneedge_critratio_and_willcrit) {
    CcData& d = D();
    // Sonda stoneedge_crit: precisiÃ³n 80 (roll 0), crit 1/8 (raw 0), daÃ±o 15 -> Snorlax 154/235
    {
        ScriptedRng rng({0, 0, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"stoneedge"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 154);
        CHECK(b.FindEvent(EventType::Crit) != nullptr);
        CHECK(rng.Empty());
    }
    // Sonda stoneedge_nocrit: raw 1 -> no crit (1 < 1 falso) -> Snorlax 181/235
    {
        ScriptedRng rng({0, 1, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"stoneedge"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 181);
        CHECK(b.FindEvent(EventType::Crit) == nullptr);
        CHECK(rng.Empty());
    }
    // Frost Breath: willCrit -> critico sin tirada de critico; cola [acc 90, daÃ±o 15] = 2 tiradas
    {
        BattlePokemon mew = Mon("mew", 50, {"frostbreath"});
        BattlePokemon snor = Mon("snorlax", 50, {"splash"});
        InitBattlePokemon(d, mew);
        InitBattlePokemon(d, snor);
        const MoveData& fb = d.Move("frostbreath");
        CHECK(fb.willCrit == 1);
        CHECK(CalcDamage(d, mew, snor, fb, true, 15) == 33);
        ScriptedRng rng({0, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"frostbreath"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 235 - 33);
        CHECK(b.FindEvent(EventType::Crit) != nullptr);
        CHECK(rng.Empty());
    }
}

// ---------------------------------------------------------------- M1c: sueno, congelacion, confusion, flinch, boosts, drenaje, retroceso, curacion, dano fijo

TEST(sleep_spore) {
    CcData& d = D();
    // Sonda sleep_spore: Spore acc (0) y time random(2,5) raw 0 -> 2; Snorlax duerme 1 turno (T1) y en T2 se cura y ataca.
    ScriptedRng rng({0, 0});
    Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"spore", "splash"})},
             std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
    b.Start();
    b.ChooseMove(0, 0);
    b.ChooseMove(1, 0);
    b.Step();
    CHECK(b.Get(1).status == Status::Sleep);
    CHECK(b.FindEvent(EventType::StatusApplied) != nullptr);
    bool asleep = false;
    for (const Event& e : b.Events()) {
        if (e.type == EventType::Failed && e.text == "asleep" && e.side == 1) asleep = true;
    }
    CHECK(asleep);
    bool snorlaxMoved = false;
    for (const Event& e : b.Events()) {
        if (e.type == EventType::MoveUsed && e.side == 1) snorlaxMoved = true;
    }
    CHECK(!snorlaxMoved);
    CHECK(rng.Empty());
    // T2: contador 1 -> 0, se despierta y actua (sin tiradas)
    b.ChooseMove(0, 1);
    b.ChooseMove(1, 0);
    b.Step();
    CHECK(b.Get(1).status == Status::None);
    bool snorlaxActed = false;
    for (const Event& e : b.Events()) {
        if (e.type == EventType::MoveUsed && e.side == 1) snorlaxActed = true;
    }
    CHECK(snorlaxActed);
    CHECK(rng.Empty());
}

TEST(freeze_thaw) {
    CcData& d = D();
    // Sonda freeze_thaw: Ice Beam congela (secundario raw 0); Snorlax no se descongela (raw 3 -> 203/235); T2 thaw (raw 0) y ataca.
    ScriptedRng rng({0, 23, 15, 0, 3, 0});
    Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"icebeam", "splash"})},
             std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
    b.Start();
    b.ChooseMove(0, 0);
    b.ChooseMove(1, 0);
    b.Step();
    CHECK(b.Get(1).hp == 203);
    CHECK(b.Get(1).status == Status::Freeze);
    bool frozen = false;
    for (const Event& e : b.Events()) {
        if (e.type == EventType::Failed && e.text == "frozen" && e.side == 1) frozen = true;
    }
    CHECK(frozen);
    b.ChooseMove(0, 1);
    b.ChooseMove(1, 0);
    b.Step();
    CHECK(b.Get(1).status == Status::None);
    bool snorlaxActed = false;
    for (const Event& e : b.Events()) {
        if (e.type == EventType::MoveUsed && e.side == 1) snorlaxActed = true;
    }
    CHECK(snorlaxActed);
    CHECK(rng.Empty());
}

TEST(confusion_selfhit) {
    CcData& d = D();
    // Sonda confusion_selfhit: Confuse Ray (acc, time random(2,6)=2); Snorlax se golpea (raw 0 < 33; dano random(16)=15 -> 23 de dano);
    // T2: contador 1 -> 0, se le pasa y ataca (sin tiradas).
    ScriptedRng rng({0, 0, 0, 15});
    Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"confuseray", "splash"})},
             std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
    b.Start();
    b.ChooseMove(0, 0);
    b.ChooseMove(1, 0);
    b.Step();
    CHECK(b.Get(1).hp == 212);
    CHECK(b.Get(1).confused);
    bool selfHit = false;
    for (const Event& e : b.Events()) {
        if (e.type == EventType::Damage && e.moveId == "confusion" && e.side == 1) selfHit = true;
    }
    CHECK(selfHit);
    CHECK(rng.Empty());
    b.ChooseMove(0, 1);
    b.ChooseMove(1, 0);
    b.Step();
    CHECK(!b.Get(1).confused);
    CHECK(b.Get(1).hp == 212);
    bool snorlaxMoved = false;
    for (const Event& e : b.Events()) {
        if (e.type == EventType::MoveUsed && e.side == 1) snorlaxMoved = true;
    }
    CHECK(snorlaxMoved);
    CHECK(rng.Empty());
}

TEST(confusion_selfhit_burn) {
    CcData& d = D();
    // Sonda confusion_burn: T1 Will-O-Wisp quema (221/235); T2 Confuse Ray y autogolpe de 23 (NO lo reduce la quemadura) + residual 14 -> 184.
    ScriptedRng rng({0, 0, 0, 0, 15});
    Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"willowisp", "confuseray", "splash"})},
             std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
    b.Start();
    b.ChooseMove(0, 0);
    b.ChooseMove(1, 0);
    b.Step();
    CHECK(b.Get(1).status == Status::Burn);
    CHECK(b.Get(1).hp == 221);
    b.ChooseMove(0, 1);
    b.ChooseMove(1, 0);
    b.Step();
    CHECK(b.Get(1).status == Status::Burn);
    CHECK(b.Get(1).hp == 184);
    CHECK(rng.Empty());
}

TEST(flinch_air_slash) {
    CcData& d = D();
    // Sonda flinch_air_slash: Air Slash (30%) hace retroceder a Snorlax; al final del turno el flag se limpia.
    ScriptedRng rng({0, 23, 15, 0});
    Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"airslash"})},
             std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
    b.Start();
    b.ChooseMove(0, 0);
    b.ChooseMove(1, 0);
    b.Step();
    CHECK(b.Get(1).hp == 208);
    bool flinched = false;
    for (const Event& e : b.Events()) {
        if (e.type == EventType::Failed && e.text == "flinch" && e.side == 1) flinched = true;
    }
    CHECK(flinched);
    CHECK(!b.Get(1).flinch);
    CHECK(rng.Empty());
}

TEST(secondary_boosts_and_self) {
    CcData& d = D();
    // Sonda psychic_spdef_drop: Psychic 48 de dano y SpD -1 al objetivo (secundario 10% raw 0).
    {
        ScriptedRng rng({0, 23, 15, 0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"psychic"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 187);
        CHECK(b.Get(1).boosts[StatSpd] == -1);
        CHECK(b.Get(0).boosts[StatSpd] == 0);
        CHECK(rng.Empty());
    }
    // Sonda flame_charge_self_speed: Flame Charge 28 de dano y Velocidad +1 propia (secundario.self, chance 100, tira random(100)).
    {
        ScriptedRng rng({0, 23, 15, 0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"flamecharge"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 207);
        CHECK(b.Get(0).boosts[StatSpe] == 1);
        CHECK(b.Get(1).boosts[StatSpe] == 0);
        CHECK(rng.Empty());
    }
    // Close Combat: self.boosts (Def -1, SpD -1) siempre que acierta; Showdown tira Random(100) por el self drop
    {
        ScriptedRng rng({0, 23, 15, 0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"closecombat"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).boosts[StatDef] == -1);
        CHECK(b.Get(0).boosts[StatSpd] == -1);
        CHECK(rng.Empty());
    }
}

TEST(self_chance_diamondstorm) {
    CcData& d = D();
    // Sonda diamondstorm: tiradas [acc, crit, dmg, self (raw), secondary vacio (raw)]. self.chance 50 -> +2 Def si raw < 50.
    {
        ScriptedRng rng({0, 23, 15, 0, 0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"diamondstorm"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 181);
        CHECK(b.Get(0).boosts[StatDef] == 2);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({0, 23, 15, 99, 0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"diamondstorm"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 181);
        CHECK(b.Get(0).boosts[StatDef] == 0);
        CHECK(rng.Empty());
    }
}

TEST(thaw_target_moves) {
    CcData& d = D();
    // Sonda scald_thaw: T1 Ice Beam congela (203, frz; raw 3 no descongela); T2 Scald (thawsTarget) hace 28 -> 175 y descongela.
    {
        ScriptedRng rng({0, 23, 15, 0, 3, 0, 23, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"icebeam", "scald"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::Freeze);
        CHECK(b.Get(1).hp == 203);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 175);
        CHECK(b.Get(1).status == Status::None);
        CHECK(rng.Empty());
    }
    // Sonda flamethrower_frozen: el secundario brn se resuelve con el objetivo aun congelado (falla) y despues se descongela -> 171 y sin quemadura.
    {
        ScriptedRng rng({0, 23, 15, 0, 3, 0, 23, 15, 0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"icebeam", "flamethrower"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::Freeze);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 171);
        CHECK(b.Get(1).status == Status::None);
        CHECK(rng.Empty());
    }
}

TEST(drain_recoil_heal) {
    CcData& d = D();
    // Sonda gigadrain_heal: T1 Tackle de Snorlax deja a Mew a 150; T2 Giga Drain 27 y cura round(27/2)=14 -> Mew 164, Snorlax 208
    {
        ScriptedRng rng({0, 23, 15, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"splash", "gigadrain"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 150);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).hp == 208);
        CHECK(b.Get(0).hp == 164);
        const Event* drain = b.FindEvent(EventType::Drain);
        CHECK(drain != nullptr && drain->value == 14 && drain->side == 0);
        CHECK(rng.Empty());
    }
    // Sonda bravebird_recoil: 64 de dano y retroceso round(64*33/100)=21 -> Mew 154, Snorlax 171
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"bravebird"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 171);
        CHECK(b.Get(0).hp == 154);
        const Event* recoil = b.FindEvent(EventType::Recoil);
        CHECK(recoil != nullptr && recoil->value == 21 && recoil->side == 0);
        CHECK(rng.Empty());
    }
    // Sonda recover_heal: T1 Mew 150; T2 Recover -> 175 (tope); T3 Recover a tope -> falla "heal"
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"splash", "recover"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 150);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(0).hp == 175);
        CHECK(b.FindEvent(EventType::Heal) != nullptr);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(0).hp == 175);
        bool healFail = false;
        for (const Event& e : b.Events()) {
            if (e.type == EventType::Failed && e.text == "heal" && e.moveId == "recover") healFail = true;
        }
        CHECK(healFail);
        CHECK(rng.Empty());
    }
}

TEST(fixed_damage_moves) {
    CcData& d = D();
    // Sonda seismic_toss: solo la tirada de precision; dano = nivel (50) -> Snorlax 185
    {
        ScriptedRng rng({0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"seismictoss"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 185);
        CHECK(b.FindEvent(EventType::Crit) == nullptr);
        CHECK(rng.Empty());
    }
    // Sonda dragon_rage: 40 fijo -> Snorlax 195, una sola tirada
    {
        ScriptedRng rng({0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"dragonrage"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 195);
        CHECK(rng.Empty());
    }
}

// ---------------------------------------------------------------- M1d: multi-golpe, secondaries[], potencia variable

static int CountEvents(const Battle& b, EventType type, int side = -1) {
    int n = 0;
    for (const Event& e : b.Events()) {
        if (e.type == type && (side < 0 || e.side == side)) ++n;
    }
    return n;
}

TEST(multihit_bullet_seed_counts) {
    CcData& d = D();
    // Sonda bullet_seed: Mew Bullet Seed [2,5] vs Snorlax; tirada de conteo Random(20):
    // 0-6 -> 2 golpes, 7-13 -> 3, 14-16 -> 4, 17-19 -> 5 (muestra de Showdown: 7x2,7x3,3x4,3x5).
    // Cada golpe: crit Random(24) raw 23 y dano Random(16) raw 15 => 14 por golpe.
    struct Case { int raw; int hp; int hits; };
    const Case cases[] = {{0, 207, 2}, {7, 193, 3}, {14, 179, 4}, {17, 165, 5}};
    for (const Case& c : cases) {
        std::vector<int> q{0, c.raw};
        for (int h = 0; h < c.hits; ++h) {
            q.push_back(23);
            q.push_back(15);
        }
        ScriptedRng rng(q);
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"bulletseed"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == c.hp);
        CHECK(CountEvents(b, EventType::Damage, 1) == c.hits);
        CHECK(rng.Empty());
    }
}

TEST(multihit_fixed_and_secondaries) {
    CcData& d = D();
    // Sonda double_kick: 2 golpes fijos, sin tirada de conteo; 34 x 2 = 68 -> Snorlax 167
    {
        ScriptedRng rng({0, 23, 15, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"doublekick"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 167);
        CHECK(CountEvents(b, EventType::Damage, 1) == 2);
        CHECK(rng.Empty());
    }
    // Sonda double_iron_bash: por golpe crit, dano y el secundario (flinch 30%): 7 tiradas, 2 x 33 -> Snorlax 169 y flinch
    {
        ScriptedRng rng({0, 23, 15, 0, 23, 15, 0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"doubleironbash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 169);
        CHECK(CountEvents(b, EventType::Damage, 1) == 2);
        bool flinched = false;
        for (const Event& e : b.Events()) {
            if (e.type == EventType::Failed && e.text == "flinch" && e.side == 1) flinched = true;
        }
        CHECK(flinched);
        CHECK(rng.Empty());
    }
    // Sonda double_iron_bash_ko: el primer golpe debilita a Snorlax L5; se tira su secundario (raw 0) y NO hay segundo golpe
    {
        ScriptedRng rng({0, 23, 15, 0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"doubleironbash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 5, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 0 && b.Get(1).fainted);
        CHECK(b.Winner() == 0);
        CHECK(CountEvents(b, EventType::Damage, 1) == 1);
        CHECK(rng.Empty());
    }
    // Sonda twineedle: 2 golpes (11 cada uno) y psn 20% por golpe (raw 0); residual 19 -> Blastoise 113 y envenenado
    {
        ScriptedRng rng({0, 23, 15, 0, 23, 15, 0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"twineedle"})},
                 std::vector<BattlePokemon>{Mon("blastoise", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::Poison);
        CHECK(b.Get(1).hp == 113);
        CHECK(rng.Empty());
    }
}

TEST(secondaries_array) {
    CcData& d = D();
    // Sonda fire_fang: 35 de dano y dos tiradas (brn 10% raw 0, flinch 10% raw 0) -> 200, quema residual 14 -> 186 y flinch
    {
        ScriptedRng rng({0, 23, 15, 0, 0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"firefang"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 186);
        CHECK(b.Get(1).status == Status::Burn);
        bool flinched = false;
        for (const Event& e : b.Events()) {
            if (e.type == EventType::Failed && e.text == "flinch" && e.side == 1) flinched = true;
        }
        CHECK(flinched);
        CHECK(rng.Empty());
    }
    // Sonda fire_fang_flinch_only: primera tirada 99 (no quema), segunda 0 (flinch) -> 200 sin estado
    {
        ScriptedRng rng({0, 23, 15, 99, 0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"firefang"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 200);
        CHECK(b.Get(1).status == Status::None);
        CHECK(CountEvents(b, EventType::Failed, 1) >= 1);
        CHECK(rng.Empty());
    }
    // Sonda fire_fang_ko: con el objetivo debilitado se tiran igualmente los dos secundarios (5 tiradas), sin aplicar estado
    {
        ScriptedRng rng({0, 23, 15, 0, 0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"firefang"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 5, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 0 && b.Get(1).fainted);
        CHECK(b.Get(1).status == Status::None);
        CHECK(CountEvents(b, EventType::StatusApplied, 1) == 0);
        CHECK(rng.Empty());
    }
    // Sonda triple_arrows: critRatio 2 (Random(8) raw 23 -> 7), 96 de dano, Def -1 (50%) y flinch (30%) -> 139
    {
        ScriptedRng rng({0, 23, 15, 0, 0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"triplearrows"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 139);
        CHECK(b.Get(1).boosts[StatDef] == -1);
        CHECK(CountEvents(b, EventType::Failed, 1) >= 1);
        CHECK(rng.Empty());
    }
}

TEST(multihit_ko_stops) {
    CcData& d = D();
    // Sonda bullet_seed_ko: 2 golpes potenciales, pero el primero debilita a Snorlax L5: solo 4 tiradas (acc, conteo, crit, dano)
    ScriptedRng rng({0, 0, 23, 15});
    Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"bulletseed"})},
             std::vector<BattlePokemon>{Mon("snorlax", 5, {"splash"})}, rng);
    b.Start();
    b.ChooseMove(0, 0);
    b.ChooseMove(1, 0);
    b.Step();
    CHECK(b.Get(1).hp == 0 && b.Get(1).fainted);
    CHECK(b.Winner() == 0);
    CHECK(CountEvents(b, EventType::Damage, 1) == 1);
    CHECK(rng.Empty());
}

TEST(selfboost_after_move) {
    CcData& d = D();
    // Sonda scaleshot: 5 golpes (conteo raw 17; sin tirada propia del selfBoost) -> Snorlax 165; Mew Def -1, Vel +1
    {
        ScriptedRng rng({0, 17, 23, 15, 23, 15, 23, 15, 23, 15, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"scaleshot"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 165);
        CHECK(b.Get(0).boosts[StatDef] == -1);
        CHECK(b.Get(0).boosts[StatSpe] == 1);
        CHECK(CountEvents(b, EventType::Damage, 1) == 5);
        CHECK(rng.Empty());
    }
    // Sonda clangingscales: 39 de dano -> Snorlax 196; Mew Def -1 sin tirada extra
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"clangingscales"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 196);
        CHECK(b.Get(0).boosts[StatDef] == -1);
        CHECK(rng.Empty());
    }
}

TEST(variable_bp_weight) {
    CcData& d = D();
    // Sonda low_kick: Snorlax (460 kg) -> 120 BP; 128 de dano -> Snorlax 107
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"lowkick"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 107);
        CHECK(rng.Empty());
    }
    // Sonda low_kick_light: Mew (4 kg) -> 20 BP; 4 de dano -> Mew 171
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("snorlax", 50, {"lowkick"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 171);
        CHECK(rng.Empty());
    }
    // Sonda grass_knot: Snorlax 460 kg -> 120 BP, 42 de dano -> Snorlax 193
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"grassknot"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 193);
        CHECK(rng.Empty());
    }
    // Sonda heavy_slam_big: Snorlax 460 kg vs Mew 4 kg (ratio 115 >= 5) -> 120 BP; 50 de dano -> Mew 125
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("snorlax", 50, {"heavyslam"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 125);
        CHECK(rng.Empty());
    }
    // Sonda heavy_slam_small: Mew 4 kg vs Snorlax 460 kg (ratio < 2) -> 40 BP; 22 de dano -> Snorlax 213
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"heavyslam"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 213);
        CHECK(rng.Empty());
    }
    // Sonda heat_crash: misma formula que Heavy Slam; Snorlax -> Mew 50 de dano -> 125
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("snorlax", 50, {"heatcrash"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 125);
        CHECK(rng.Empty());
    }
}

TEST(variable_bp_hp_and_boosts) {
    CcData& d = D();
    // Sonda stored_power: T1 Swords Dance (+2 Atk, sin tiradas); T2 Stored Power 20 + 20*2 = 60 BP -> Snorlax 202
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"swordsdance", "storedpower"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).boosts[StatAtk] == 2);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 202);
        CHECK(rng.Empty());
    }
    // Sonda coil_stored_power: Coil (+1 Atk, Def, precision) -> 3 etapas positivas (incluye precision) => 80 BP -> Snorlax 193
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"coil", "storedpower"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).boosts[StatAtk] == 1);
        CHECK(b.Get(0).boosts[StatDef] == 1);
        CHECK(b.Get(0).boosts[StatAccuracy] == 1);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 193);
        CHECK(rng.Empty());
    }
    // Sonda power_trip: fisico, 20 + 20*2 = 60 BP con +2 Atk -> 64 de dano -> Snorlax 171
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"swordsdance", "powertrip"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 171);
        CHECK(rng.Empty());
    }
    // Sonda eruption: T1 Tackle de Snorlax -> Mew 150/175; T2 Eruption 150*150/175 = 128 BP -> Snorlax 190
    {
        ScriptedRng rng({0, 23, 15, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"splash", "eruption"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 150);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).hp == 190);
        CHECK(rng.Empty());
    }
    // Sonda dragon_energy: mismo callback que Eruption (150Ã—PS/maxPS): T2 150/175 -> 128 BP -> Snorlax 190
    {
        ScriptedRng rng({0, 23, 15, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"splash", "dragonenergy"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 150);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).hp == 190);
        CHECK(rng.Empty());
    }
    // Sonda waterspout: a PS lleno 150 BP -> Snorlax 183
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"waterspout"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 183);
        CHECK(rng.Empty());
    }
    // Sonda hard_press: T1 Seismic Toss -> Snorlax 185/235; T2 Hard Press = 78 BP -> Snorlax 143
    {
        ScriptedRng rng({0, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"seismictoss", "hardpress"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 185);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 143);
        CHECK(rng.Empty());
    }
}

TEST(switch_resets_accuracy_boosts) {
    CcData& d = D();
    // Coil sube Atk, Def y precision; al cambiar se pierden todas las etapas (incluidas precision/evasion) sin tiradas.
    ScriptedRng rng({});
    Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"coil", "splash"}), Mon("pikachu", 50, {"splash"})},
             std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
    b.Start();
    b.ChooseMove(0, 0);
    b.ChooseMove(1, 0);
    b.Step();
    CHECK(b.Get(0).boosts[StatAtk] == 1);
    CHECK(b.Get(0).boosts[StatAccuracy] == 1);
    b.ChooseSwitch(0, 1);
    b.ChooseMove(1, 0);
    b.Step();
    CHECK(b.ActiveIndex(0) == 1);
    CHECK(b.TeamMember(0, 0).boosts[StatAtk] == 0);
    CHECK(b.TeamMember(0, 0).boosts[StatDef] == 0);
    CHECK(b.TeamMember(0, 0).boosts[StatAccuracy] == 0);
    CHECK(b.TeamMember(0, 0).boosts[StatEvasion] == 0);
    CHECK(rng.Empty());
}

TEST(unsupported_zero_bp_moves) {
    CcData& d = D();
    // Bide (L3, basePower 0 sin callback soportado): falla con "nobp" sin tiradas (accuracy true), sin critico ni dano.
    ScriptedRng rng({});
    Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"bide"})},
             std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
    b.Start();
    b.ChooseMove(0, 0);
    b.ChooseMove(1, 0);
    b.Step();
    bool nobp = false;
    for (const Event& e : b.Events()) {
        if (e.type == EventType::Failed && e.text == "nobp" && e.moveId == "bide" && e.side == 0) nobp = true;
    }
    CHECK(nobp);
    CHECK(CountEvents(b, EventType::Damage) == 0);
    CHECK(CountEvents(b, EventType::Crit) == 0);
    CHECK(b.Get(1).hp == 235);
    CHECK(rng.Empty());
}

// ---------------------------------------------------------------- M1e: precision/evasion, multiaccuracy y callbacks

TEST(accuracy_stages) {
    CcData& d = D();
    // Sonda acc_sand_attack_hit: Sand Attack baja precision -1; Tackle 100 con -1 -> 75; raw 74 acierta, 75 falla.
    {
        ScriptedRng rng({0, 74, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"splash", "tackle"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"sandattack", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).boosts[StatAccuracy] == -1);
        CHECK(b.Get(1).hp == 235);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).hp == 213);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({0, 75});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"splash", "tackle"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"sandattack", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).hp == 235);
        CHECK(b.FindEvent(EventType::Miss) != nullptr);
        CHECK(rng.Empty());
    }
    // Sonda evasion_double_team_hit/miss: Double Team +1 evasion; Tackle 100 -> 75 (raw 74 acierta -> Mew 150; raw 75 falla -> 175).
    {
        ScriptedRng rng({74, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"doubleteam", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).boosts[StatEvasion] == 1);
        CHECK(b.Get(0).hp == 150);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({75});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"doubleteam", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 175);
        CHECK(b.FindEvent(EventType::Miss) != nullptr);
        CHECK(rng.Empty());
    }
    // Sonda ignore_evasion_sacred_sword: Mew +1 evasion y Sacred Sword (ignoreEvasion) acierta igual con raw 99 -> Mew 157.
    {
        ScriptedRng rng({99, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash", "sacredsword"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"doubleteam", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).boosts[StatEvasion] == 1);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).hp == 157);
        CHECK(rng.Empty());
    }
    // Sonda ignore_defensive_sacred_sword: Mew Coil (+1 Def); Sacred Sword (ignoreDefensive) ignora las etapas de Def -> Mew 157.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash", "sacredsword"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"coil", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).boosts[StatDef] == 1);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).hp == 157);
        CHECK(b.Get(1).boosts[StatDef] == 1);
        CHECK(rng.Empty());
    }
}

TEST(accuracy_special_cases) {
    CcData& d = D();
    // Sonda toxic_poison_user: usuario Veneno (Ekans) usa Toxic -> siempre acierta sin tirada; Blastoise 145 tox.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("ekans", 50, {"toxic"})},
                 std::vector<BattlePokemon>{Mon("blastoise", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::BadlyPoisoned);
        CHECK(b.Get(1).hp == 145);
        CHECK(rng.Remaining() == 0);
    }
    // Sonda toxic_normal_user: usuario no Veneno tira precision (raw 0) -> Blastoise 145 tox.
    {
        ScriptedRng rng({0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"toxic"})},
                 std::vector<BattlePokemon>{Mon("blastoise", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::BadlyPoisoned);
        CHECK(b.Get(1).hp == 145);
        CHECK(rng.Empty());
    }
    // Showdown hitStepAccuracy: movimiento de estado con objetivo propio y precision numerica (Clangorous Soul) no tira precision.
    {
        ScriptedRng rng({99});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"clangoroussoul"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).boosts[StatAtk] == 1);
        CHECK(b.Get(0).boosts[StatSpe] == 1);
        CHECK(rng.Remaining() == 1); // la tirada 99 no se consumio
    }
}

TEST(multiaccuracy_moves) {
    CcData& d = D();
    // Sonda triple_kick_full: 3 golpes (10/20/30 BP), cada uno con precision 90, critico y dano -> Snorlax 167.
    {
        ScriptedRng rng({0, 23, 15, 0, 23, 15, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"triplekick"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 167);
        CHECK(CountEvents(b, EventType::Damage, 1) == 3);
        CHECK(rng.Empty());
    }
    // Sonda triple_kick_miss2: el segundo golpe falla (raw 90 no < 90) y corta el movimiento -> Snorlax 223, 1 golpe.
    {
        ScriptedRng rng({0, 23, 15, 90});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"triplekick"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 223);
        CHECK(CountEvents(b, EventType::Damage, 1) == 1);
        CHECK(b.FindEvent(EventType::Miss) != nullptr);
        CHECK(rng.Empty());
    }
    // Sonda triple_axel_evasion: Mew +1 evasion. Golpe 1 precision combinada 90*3/4=67 (raw 66 acierta);
    // golpes 2+ usan boostTable: 90/(4/3)=67.5 (raw 67 acierta!); golpe 3 raw 90 falla -> Mew 149, 2 golpes.
    {
        ScriptedRng rng({66, 23, 15, 67, 23, 15, 90});
        Battle b(d, std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash", "tripleaxel"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"doubleteam", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).boosts[StatEvasion] == 1);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).hp == 149);
        CHECK(CountEvents(b, EventType::Damage, 1) == 2);
        CHECK(b.FindEvent(EventType::Miss) != nullptr);
        CHECK(rng.Empty());
    }
    // Sonda population_bomb_10: 10 golpes de 20 BP, cada uno con precision 90 (raw 0), critico y dano -> Snorlax 125.
    {
        std::vector<int> q;
        for (int i = 0; i < 10; ++i) { q.push_back(0); q.push_back(23); q.push_back(15); }
        ScriptedRng rng(q);
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"populationbomb"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 125);
        CHECK(CountEvents(b, EventType::Damage, 1) == 10);
        CHECK(rng.Empty());
    }
    // Sonda population_bomb_miss3: tras 2 golpes, la tirada 90 falla el tercero -> Snorlax 213, 2 golpes.
    {
        ScriptedRng rng({0, 23, 15, 0, 23, 15, 90});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"populationbomb"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 213);
        CHECK(CountEvents(b, EventType::Damage, 1) == 2);
        CHECK(b.FindEvent(EventType::Miss) != nullptr);
        CHECK(rng.Empty());
    }
}

TEST(callback_status_bp) {
    CcData& d = D();
    // Sonda hex_plain / hex_burn: Hex 65 BP sin estado (Blastoise 130) y 130 BP con quemadura (145 -> 89 tras residual 9).
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"hex"})},
                 std::vector<BattlePokemon>{Mon("blastoise", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 130);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({0, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"willowisp", "hex"})},
                 std::vector<BattlePokemon>{Mon("blastoise", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::Burn);
        CHECK(b.Get(1).hp == 145);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 89);
        CHECK(rng.Empty());
    }
    // Sonda infernal_parade_plain/burn: 60 BP sin estado (Blastoise 132) y 120 BP con quemadura (145 -> 92); tirada de secundario 99.
    {
        ScriptedRng rng({0, 23, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"infernalparade"})},
                 std::vector<BattlePokemon>{Mon("blastoise", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 132);
        CHECK(b.Get(1).status == Status::None);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({0, 0, 23, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"willowisp", "infernalparade"})},
                 std::vector<BattlePokemon>{Mon("blastoise", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::Burn);
        CHECK(b.Get(1).hp == 145);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 92);
        CHECK(rng.Empty());
    }
    // Sonda smelling_salts_para: Blastoise paralizado; Smelling Salts 140 BP lo cura tras el golpe (154 -> 60, sin estado).
    {
        ScriptedRng rng({0, 3, 1, 23});
        Battle b(d, std::vector<BattlePokemon>{Mon("snorlax", 50, {"thunderwave", "smellingsalts", "splash"})},
                 std::vector<BattlePokemon>{Mon("blastoise", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::Paralysis);
        CHECK(b.Get(1).hp == 154);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 60);
        CHECK(b.Get(1).status == Status::None);
        CHECK(rng.Empty());
    }
    // Sonda wake_up_slap_sleep: Snorlax dormido; Wake-Up Slap 140 BP lo despierta tras el golpe (235 -> 87) y Snorlax actua.
    {
        ScriptedRng rng({0, 0, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"spore", "wakeupslap"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::Sleep);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 87);
        CHECK(b.Get(1).status == Status::None);
        bool snorlaxActed = false;
        for (const Event& e : b.Events()) {
            if (e.type == EventType::MoveUsed && e.side == 1) snorlaxActed = true;
        }
        CHECK(snorlaxActed);
        CHECK(rng.Empty());
    }
    // Sondas smelling_salts_plain / wake_up_slap_plain: sin el estado que dobla, 70 BP -> Blastoise 111 (con STAB) / 127.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("snorlax", 50, {"smellingsalts"})},
                 std::vector<BattlePokemon>{Mon("blastoise", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 111);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"wakeupslap"})},
                 std::vector<BattlePokemon>{Mon("blastoise", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 127);
        CHECK(rng.Empty());
    }
    // Sonda facade_plain / facade_burn: Facade 70 BP sano (Mew 132) y 140 BP quemado ignorando la quemadura (Mew 90, Snorlax 207).
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"facade"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 132);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({0, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"willowisp", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"facade", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).status == Status::Burn);
        CHECK(b.Get(1).hp == 221);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 90);
        CHECK(b.Get(1).hp == 207);
        CHECK(rng.Empty());
    }
}

TEST(callback_hp_speed_boost_bp) {
    CcData& d = D();
    // Sonda flail_low_hp: 3 Seismic Toss (Mew 25/175) y Flail (ratio floor(25*48/175)=6 <10 -> 100 BP) -> Snorlax 181.
    {
        ScriptedRng rng({0, 0, 0, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"splash", "flail"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"seismictoss", "splash"})}, rng);
        b.Start();
        for (int i = 0; i < 3; ++i) {
            b.ChooseMove(0, 0);
            b.ChooseMove(1, 0);
            b.Step();
        }
        CHECK(b.Get(0).hp == 25);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).hp == 181);
        CHECK(rng.Empty());
    }
    // Sonda reversal_low_hp: mismo 100 BP, Fighting 2x vs Normal -> Snorlax 127.
    {
        ScriptedRng rng({0, 0, 0, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"splash", "reversal"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"seismictoss", "splash"})}, rng);
        b.Start();
        for (int i = 0; i < 3; ++i) {
            b.ChooseMove(0, 0);
            b.ChooseMove(1, 0);
            b.Step();
        }
        CHECK(b.Get(0).hp == 25);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).hp == 127);
        CHECK(rng.Empty());
    }
    // Sonda crush_grip_bp / wring_out_bp: 120 BP escalado con PS del rival (Snorlax 185/235 -> 94 BP); 185 -> 134 (fisico) / 151 (especial).
    {
        ScriptedRng rng({0, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"seismictoss", "crushgrip"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 185);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 134);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({0, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"seismictoss", "wringout"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 185);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 151);
        CHECK(rng.Empty());
    }
    // Sonda gyro_ball_basic: Snorlax (Vel 50) vs Mew (120): floor(25*120/50)+1 = 61 BP -> Mew 149.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("snorlax", 50, {"gyroball"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 149);
        CHECK(rng.Empty());
    }
    // Sonda gyro_ball_cap: dos Agility (Mew +4 Vel = 360): floor(25*360/50)+1 = 181 -> tope 150 BP -> Mew 113.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash", "gyroball"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"agility", "splash"})}, rng);
        b.Start();
        for (int i = 0; i < 2; ++i) {
            b.ChooseMove(0, 0);
            b.ChooseMove(1, 0);
            b.Step();
        }
        CHECK(b.Get(1).boosts[StatSpe] == 4);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).hp == 113);
        CHECK(rng.Empty());
    }
    // Sonda electro_ball_fast: Mew (120) / Snorlax (50) = 2 -> 80 BP -> Snorlax 207.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"electroball"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 207);
        CHECK(rng.Empty());
    }
    // Sonda electro_ball_slow: Snorlax (50) / Mew (120) = 0 -> 40 BP -> Mew 164.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("snorlax", 50, {"electroball"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 164);
        CHECK(rng.Empty());
    }
    // Sonda acrobatics_plain: sin objeto en v0 -> 110 BP -> Snorlax 176.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"acrobatics"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 176);
        CHECK(rng.Empty());
    }
    // Sonda punishment: Mew +2 Atk -> Punishment 60 + 20*2 = 100 BP, Dark 2x vs Psychic -> Mew 93.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"swordsdance", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash", "punishment"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).boosts[StatAtk] == 2);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(0).hp == 93);
        CHECK(rng.Empty());
    }
    // Sonda punishment_cap: Mew con 8 etapas positivas (2 Coil + Swords Dance: Atk 4, Def 2, Precision 2) -> Punishment 200 BP (tope),
    // pero la Def +2 de Mew sigue aplicando -> Mew 93.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash", "punishment"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"coil", "swordsdance", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).boosts[StatAtk] == 4);
        CHECK(b.Get(1).boosts[StatDef] == 2);
        CHECK(b.Get(1).boosts[StatAccuracy] == 2);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 2);
        b.Step();
        CHECK(b.Get(1).hp == 93);
        CHECK(rng.Empty());
    }
    // Gyro Ball con velocidad del usuario 0: Showdown (!isFinite -> power 1) => 1 BP -> Mew 174.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("snorlax", 50, {"gyroball"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"splash"})}, rng);
        b.Start();
        b.Mutable(0).stats[StatSpe] = 0;
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 174);
        CHECK(rng.Empty());
    }
    // Electro Ball con velocidad del objetivo 0: ratio Infinity -> 0 => 40 BP -> Snorlax 220.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"electroball"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.Mutable(1).stats[StatSpe] = 0;
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 220);
        CHECK(rng.Empty());
    }
    // Sonda rage_fist_base: sin golpes recibidos 50 BP -> Blastoise 134.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"ragefist"})},
                 std::vector<BattlePokemon>{Mon("blastoise", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 134);
        CHECK(rng.Empty());
    }
    // Sonda rage_fist_hits: Double Kick acierta 2 golpes a Snorlax (timesAttacked=2); Rage Fist 50+50*2 = 150 BP -> Mew 51.
    {
        ScriptedRng rng({0, 23, 15, 23, 15, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash", "ragefist"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"doublekick", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 167);
        CHECK(b.Get(0).timesAttacked == 2);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).hp == 51);
        CHECK(rng.Empty());
    }
}

TEST(rage_fist_fixed_damage_and_caps) {
    CcData& d = D();
    // Sonda seismic_toss_rage_fist: Seismic Toss (dano fijo) tambien suma timesAttacked -> Rage Fist 100 BP -> Mew 93.
    {
        ScriptedRng rng({0, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash", "ragefist"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"seismictoss", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 185);
        CHECK(b.Get(0).timesAttacked == 1);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).hp == 93);
        CHECK(rng.Empty());
    }
    // Sonda rage_fist_cap: Snorlax L100 recibe 4 Double Kick (8 golpes, timesAttacked 8) -> Rage Fist tope 350 BP -> Mew 0.
    {
        std::vector<int> q;
        for (int i = 0; i < 4; ++i) {
            q.push_back(0); q.push_back(23); q.push_back(15); q.push_back(23); q.push_back(15);
        }
        q.push_back(0); q.push_back(23); q.push_back(15);
        ScriptedRng rng(q);
        Battle b(d, std::vector<BattlePokemon>{Mon("snorlax", 100, {"splash", "ragefist"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"doublekick", "splash"})}, rng);
        b.Start();
        for (int i = 0; i < 4; ++i) {
            b.ChooseMove(0, 0);
            b.ChooseMove(1, 0);
            b.Step();
        }
        CHECK(b.Get(0).hp == 317);
        CHECK(b.Get(0).timesAttacked == 8);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).hp == 0);
        CHECK(b.Winner() == 0);
        CHECK(rng.Empty());
    }
    // timesAttacked persiste al cambiar (Showdown 0.11.11 no lo reinicia): Snorlax sale, vuelve y Rage Fist sigue a 150 BP -> Mew 51.
    {
        ScriptedRng rng({0, 23, 15, 23, 15, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash", "ragefist"}), Mon("pikachu", 50, {"splash"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"doublekick", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 167);
        CHECK(b.Get(0).timesAttacked == 2);
        b.ChooseSwitch(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.ActiveIndex(0) == 1);
        CHECK(b.TeamMember(0, 0).timesAttacked == 2);
        b.ChooseSwitch(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.ActiveIndex(0) == 0);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).hp == 51);
        CHECK(rng.Empty());
    }
}

TEST(last_respects_fainted_allies) {
    CcData& d = D();
    // Sonda last_respects: T1 Blastoise debilita a Mew L5; T2 entra Pikachu (sin turno); T3 Last Respects 50+50*1 = 100 BP -> Blastoise 130.
    ScriptedRng rng({0, 23, 15, 0, 23, 15});
    Battle b(d, std::vector<BattlePokemon>{Mon("mew", 5, {"splash"}), Mon("pikachu", 50, {"lastrespects"})},
             std::vector<BattlePokemon>{Mon("blastoise", 50, {"tackle", "splash"})}, rng);
    b.Start();
    b.ChooseMove(0, 0);
    b.ChooseMove(1, 0);
    b.Step();
    CHECK(b.Get(0).fainted);
    CHECK(b.Winner() < 0);
    CHECK(b.NeedsReplacement(0));
    CHECK(b.TurnCount() == 1);
    b.ChooseSwitch(0, 1);
    b.Step();
    CHECK(b.ActiveIndex(0) == 1);
    CHECK(b.Get(0).speciesId == "pikachu");
    CHECK(b.TurnCount() == 1);
    b.ChooseMove(0, 0);
    b.ChooseMove(1, 1);
    b.Step();
    CHECK(b.Get(1).hp == 130);
    CHECK(rng.Empty());
}

// ---------------------------------------------------------------- M1f: estado de turno, felicidad, Trump Card y StatusCured

static int CountStatusCured(const Battle& b, int side, Status st) {
    int n = 0;
    for (const Event& e : b.Events()) {
        if (e.type == EventType::StatusCured && e.side == side && e.status == st) ++n;
    }
    return n;
}

static const Event* FindStatusCured(const Battle& b, int side, Status st) {
    for (const Event& e : b.Events()) {
        if (e.type == EventType::StatusCured && e.side == side && e.status == st) return &e;
    }
    return nullptr;
}

TEST(turn_callbacks_target) {
    CcData& d = D();
    // Sonda payback_t1: turno 1, Mew ya actuo (Splash) y no es recien cambiado -> Payback 100 BP -> Mew 93.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("snorlax", 50, {"payback"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 93);
        CHECK(rng.Empty());
    }
    // Sonda payback_t2: turno 2, Mew ya actuo y no es recien cambiado -> 100 BP -> Mew 93.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash", "payback"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 93);
        CHECK(rng.Empty());
    }
    // Sonda payback_vs_switch: el objetivo entra este turno (newlySwitched) -> Payback NO dobla (50 BP) -> Blastoise 133.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("snorlax", 50, {"payback"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"splash"}), Mon("blastoise", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseSwitch(1, 1);
        b.Step();
        CHECK(b.ActiveIndex(1) == 1);
        CHECK(b.Get(1).hp == 133);
        CHECK(rng.Empty());
    }
    // Sonda bolt_beak_first: Bolt Beak 170 BP si el objetivo aun no ha movido (willMove) -> Snorlax 145.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"boltbeak"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 145);
        CHECK(rng.Empty());
    }
    // Sonda bolt_beak_after_target_acted: en el turno 2 Mew ya movio -> Bolt Beak 85 BP -> Mew 140.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash", "boltbeak"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 140);
        CHECK(rng.Empty());
    }
    // Sonda bolt_beak_vs_switch: objetivo recien cambiado -> 170 BP, Electric 2x contra Blastoise -> 26.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"boltbeak"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"}), Mon("blastoise", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseSwitch(1, 1);
        b.Step();
        CHECK(b.Get(1).hp == 26);
        CHECK(rng.Empty());
    }
    // Sonda fishious_rend_first: misma regla que Bolt Beak (170 BP) -> Snorlax 145.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"fishiousrend"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 145);
        CHECK(rng.Empty());
    }
}

TEST(callbacks_damaged_this_turn) {
    CcData& d = D();
    // Sonda avalanche_plain / revenge_plain: sin haber recibido dano del rival este turno -> 60 BP -> Mew 150 / 163.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("snorlax", 50, {"avalanche"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 150);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("snorlax", 50, {"revenge"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 163);
        CHECK(rng.Empty());
    }
    // Sonda avalanche_hit: Mew Tackle golpea a Snorlax y luego Snorlax usa Avalanche (120 BP) -> Mew 125 (Snorlax 213).
    {
        ScriptedRng rng({0, 23, 15, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash", "avalanche"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 213);
        CHECK(b.Get(1).hp == 125);
        CHECK(rng.Empty());
    }
    // Sonda revenge_hit: mismo caso con Revenge (120 BP, Fighting resistido 0.5x) -> Mew 150 (Snorlax 213).
    {
        ScriptedRng rng({0, 23, 15, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash", "revenge"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 213);
        CHECK(b.Get(1).hp == 150);
        CHECK(rng.Empty());
    }
    // Sonda assurance_plain: objetivo sin dano previo este turno -> 60 BP, Dark 2x -> Mew 125.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("snorlax", 50, {"assurance"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 125);
        CHECK(rng.Empty());
    }
    // Sonda assurance_confusion: T1 Confuse Ray; T2 Mew se golpea a si mismo (hurtThisTurn) y Assurance dobla (120 BP) -> Mew 59.
    {
        ScriptedRng rng({0, 0, 0, 15, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("snorlax", 50, {"confuseray", "assurance"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).confused);
        CHECK(b.Get(1).hp == 175);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 59);
        CHECK(rng.Empty());
    }
}

TEST(callbacks_last_turn_failed) {
    CcData& d = D();
    // Sonda stomping_tantrum_after_miss: T1 Stone Edge falla (raw 99); T2 Stomping Tantrum 150 BP -> Snorlax 155.
    {
        ScriptedRng rng({99, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"stoneedge", "stompingtantrum"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 235);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 155);
        CHECK(rng.Empty());
    }
    // Sonda stomping_tantrum_after_hit: tras un movimiento con exito, 75 BP -> Snorlax 173 (tras Tackle a 213).
    {
        ScriptedRng rng({0, 23, 15, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"tackle", "stompingtantrum"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 213);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 173);
        CHECK(rng.Empty());
    }
    // Sonda stomping_tantrum_after_flinch: Fake Out hace retroceder a Mew (su Splash falla); T2 Stomping Tantrum 150 BP -> Snorlax 155.
    {
        ScriptedRng rng({0, 23, 15, 0, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("snorlax", 50, {"fakeout", "splash"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"splash", "stompingtantrum"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 150);
        bool flinched = false;
        for (const Event& e : b.Events()) {
            if (e.type == EventType::Failed && e.text == "flinch" && e.side == 1) flinched = true;
        }
        CHECK(flinched);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(0).hp == 155);
        CHECK(b.Get(1).hp == 150);
        CHECK(rng.Empty());
    }
    // Sonda stomping_tantrum_after_status_fail: Toxic falla contra Registeel (Acero); T2 Stomping Tantrum 150 BP -> Registeel 75.
    {
        ScriptedRng rng({0, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"toxic", "stompingtantrum"})},
                 std::vector<BattlePokemon>{Mon("registeel", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::None);
        CHECK(b.Get(1).hp == 155);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 75);
        CHECK(rng.Empty());
    }
    // Sonda stomping_tantrum_after_immune: Thunder Wave inmune contra Sandshrew (Tierra, sin tiradas); T2 Stomping Tantrum 150 BP -> 60.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"thunderwave", "stompingtantrum"})},
                 std::vector<BattlePokemon>{Mon("sandshrew", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::None);
        CHECK(b.Get(1).hp == 125);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 60);
        CHECK(rng.Empty());
    }
    // Sonda temper_flare_after_miss: Temper Flare 150 BP tras fallar Stone Edge -> Snorlax 155.
    {
        ScriptedRng rng({99, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"stoneedge", "temperflare"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 155);
        CHECK(rng.Empty());
    }
    // Sonda stomping_tantrum_after_splash: Splash no cuenta como movimiento fallido -> Stomping Tantrum 75 BP -> Snorlax 195.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"splash", "stompingtantrum"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 195);
        CHECK(rng.Empty());
    }
    // Sonda stomping_tantrum_after_status_success: Swords Dance tiene exito (+2 Atk); Stomping Tantrum 75 BP -> Snorlax 155.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"swordsdance", "stompingtantrum"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).boosts[StatAtk] == 2);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 155);
        CHECK(rng.Empty());
    }
    // Sonda stomping_tantrum_after_protect: Protect con exito (M1l-a) -> Stomping Tantrum 75 BP -> 195.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"protect", "stompingtantrum"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 195);
        CHECK(rng.Empty());
    }
    // Sonda toxicthread_on_poisoned_blastoise: T1 Toxic (145); T2 Toxic Thread baja Velocidad pero el veneno falla
    // -> movimiento fallido; residual 18 -> 127; T3 Stomping Tantrum 150 BP (57) + residual 27 -> Blastoise 43.
    {
        ScriptedRng rng({0, 0, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"toxic", "toxicthread", "stompingtantrum"})},
                 std::vector<BattlePokemon>{Mon("blastoise", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::BadlyPoisoned);
        CHECK(b.Get(1).hp == 145);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).boosts[StatSpe] == -1);
        CHECK(b.Get(1).status == Status::BadlyPoisoned);
        CHECK(b.Get(1).hp == 127);
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 43);
        CHECK(rng.Empty());
    }
}

TEST(replacement_clears_newly_switched) {
    CcData& d = D();
    // Sonda payback_after_replacement: T1 Tackle debilita a Mew L5; T2 entra Blastoise (reemplazo); T3 Blastoise ya actuo
    // y NO es newlySwitched (Showdown lo limpia en el endTurn del reemplazo) -> Payback 100 BP -> Blastoise 113/154.
    {
        ScriptedRng rng({0, 23, 15, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "payback"})},
                 std::vector<BattlePokemon>{Mon("mew", 5, {"splash"}), Mon("blastoise", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).fainted);
        CHECK(b.NeedsReplacement(1));
        b.ChooseSwitch(1, 1);
        b.Step();
        CHECK(b.Get(1).speciesId == "blastoise");
        CHECK(!b.Get(1).newlySwitched);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 113);
        CHECK(rng.Empty());
    }
    // Sonda bolt_beak_vs_replacement_after_acts: T3 Blastoise actua primero (Splash) y no es newlySwitched
    // -> Bolt Beak 85 BP (Electric 2x) -> Blastoise 84/154.
    {
        ScriptedRng rng({0, 23, 15, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "boltbeak"})},
                 std::vector<BattlePokemon>{Mon("mew", 5, {"splash"}), Mon("blastoise", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.NeedsReplacement(1));
        b.ChooseSwitch(1, 1);
        b.Step();
        CHECK(!b.Get(1).newlySwitched);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 84);
        CHECK(rng.Empty());
    }
}

TEST(happiness_and_trump_card) {
    CcData& d = D();
    // Sondas return/frustration con felicidad 255 (por defecto) y 0: BP 102 vs 1.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"return"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 180);
        CHECK(rng.Empty());
    }
    {
        BattlePokemon mew = Mon("mew", 50, {"return"});
        mew.happiness = 0;
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{mew},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 234);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"frustration"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 234);
        CHECK(rng.Empty());
    }
    {
        BattlePokemon mew = Mon("mew", 50, {"frustration"});
        mew.happiness = 0;
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{mew},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 180);
        CHECK(rng.Empty());
    }
    // Sondas pikapapow_default (102 BP, 199) y veeveevolley_zero (1 BP, 234): precision true, sin tirada de precision.
    {
        ScriptedRng rng({23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"pikapapow"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 199);
        CHECK(rng.Empty());
    }
    {
        BattlePokemon mew = Mon("mew", 50, {"veeveevolley"});
        mew.happiness = 0;
        ScriptedRng rng({23, 15});
        Battle b(d, std::vector<BattlePokemon>{mew},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 234);
        CHECK(rng.Empty());
    }
    // Sonda trump_card: 5 usos (PP 4,3,2,1,0 tras gastar) -> BP 40,50,60,80,200 -> Snorlax 220,202,180,152,82.
    {
        ScriptedRng rng({23, 15, 23, 15, 23, 15, 23, 15, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"trumpcard"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        const int expected[5] = {220, 202, 180, 152, 82};
        for (int t = 0; t < 5; ++t) {
            b.ChooseMove(0, 0);
            b.ChooseMove(1, 0);
            b.Step();
            CHECK(b.Get(1).hp == expected[t]);
        }
        CHECK(rng.Empty());
    }
}

TEST(status_cured_events) {
    CcData& d = D();
    // Congelacion que se cura sola al intentar moverse (sonda freeze_thaw) -> StatusCured Freeze.
    {
        ScriptedRng rng({0, 23, 15, 0, 3, 0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"icebeam", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::Freeze);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::None);
        CHECK(CountStatusCured(b, 1, Status::Freeze) == 1);
        const Event* sc = FindStatusCured(b, 1, Status::Freeze);
        CHECK(sc != nullptr && sc->moveId.empty());
        CHECK(rng.Empty());
    }
    // Sueno que despierta al agotarse el contador (sonda sleep_spore) -> StatusCured Sleep (sin moveId).
    {
        ScriptedRng rng({0, 0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"spore", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::Sleep);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::None);
        CHECK(CountStatusCured(b, 1, Status::Sleep) == 1);
        const Event* sc = FindStatusCured(b, 1, Status::Sleep);
        CHECK(sc != nullptr && sc->moveId.empty());
        CHECK(rng.Empty());
    }
    // Descongelar al objetivo con Scald (sonda scald_thaw) -> StatusCured Freeze con moveId "scald".
    {
        ScriptedRng rng({0, 23, 15, 0, 3, 0, 23, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"icebeam", "scald"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::Freeze);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::None);
        CHECK(CountStatusCured(b, 1, Status::Freeze) == 1);
        const Event* sc = FindStatusCured(b, 1, Status::Freeze);
        CHECK(sc != nullptr && sc->moveId == "scald");
        CHECK(rng.Empty());
    }
    // Sonda defrost_self_thaw: Mew congelado usa Scald (flags.defrost): se descongela el mismo (StatusCured lado 0, sin
    // moveId) y golpea a Snorlax (235 -> 207).
    {
        ScriptedRng rng({0, 23, 15, 0, 0, 23, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{Mon("snorlax", 50, {"icebeam", "splash"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"splash", "scald"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::Freeze);
        CHECK(b.Get(1).hp == 150);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).status == Status::None);
        CHECK(b.Get(0).hp == 207);
        const Event* sc = FindStatusCured(b, 1, Status::Freeze);
        CHECK(sc != nullptr && sc->moveId.empty());
        CHECK(rng.Empty());
    }
    // Smelling Salts cura la paralisis (sonda smelling_salts_para) -> StatusCured Paralysis con moveId "smellingsalts".
    {
        ScriptedRng rng({0, 3, 1, 23});
        Battle b(d, std::vector<BattlePokemon>{Mon("snorlax", 50, {"thunderwave", "smellingsalts", "splash"})},
                 std::vector<BattlePokemon>{Mon("blastoise", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::Paralysis);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::None);
        CHECK(CountStatusCured(b, 1, Status::Paralysis) == 1);
        const Event* sc = FindStatusCured(b, 1, Status::Paralysis);
        CHECK(sc != nullptr && sc->moveId == "smellingsalts");
        CHECK(rng.Empty());
    }
    // Wake-Up Slap despierta al objetivo (sonda wake_up_slap_sleep) -> StatusCured Sleep con moveId "wakeupslap".
    {
        ScriptedRng rng({0, 0, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"spore", "wakeupslap"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::Sleep);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::None);
        CHECK(CountStatusCured(b, 1, Status::Sleep) == 1);
        const Event* sc = FindStatusCured(b, 1, Status::Sleep);
        CHECK(sc != nullptr && sc->moveId == "wakeupslap");
        CHECK(rng.Empty());
    }
}

// ---------------------------------------------------------------- M1g: habilidades

TEST(ability_damage_modifiers) {
    CcData& d = D();
    // Sondas huge_power / pure_power: Atk x2 -> Tackle de Mew a Snorlax 192 (43).
    for (const char* ab : {"hugepower", "purepower"}) {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, ab, {"tackle"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 192);
        CHECK(rng.Empty());
    }
    // Sonda guts_burn: T1 Will-O-Wisp (Snorlax 221 brn); T2 Tackle con Guts (Atk x1.5 sin reducir por quemadura) -> Mew 138, Snorlax 207.
    {
        ScriptedRng rng({0, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"willowisp", "splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "guts", {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).status == Status::Burn);
        CHECK(b.Get(1).hp == 221);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 138);
        CHECK(b.Get(1).hp == 207);
        CHECK(rng.Empty());
    }
    // Sondas technician_low (Tackle 40 -> 60 BP, Snorlax 202) y technician_high (Return 102 BP sin boost, Snorlax 180).
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "technician", {"tackle"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 202);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "technician", {"return"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 180);
        CHECK(rng.Empty());
    }
    // Sonda adaptability: Tackle de Snorlax con STAB x2 -> Mew 141.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, "adaptability", {"tackle"})},
                 std::vector<BattlePokemon>{MonAb("mew", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 141);
        CHECK(rng.Empty());
    }
    // Sonda tough_claws: Tackle (contacto) 40 -> 52 BP -> Snorlax 207.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "toughclaws", {"tackle"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 207);
        CHECK(rng.Empty());
    }
    // Sonda rock_head: Double-Edge de Snorlax pega (Mew 100) pero sin retroceso (Snorlax 235).
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, "rockhead", {"doubleedge"})},
                 std::vector<BattlePokemon>{MonAb("mew", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 100);
        CHECK(b.Get(0).hp == 235);
        CHECK(rng.Empty());
    }
    // Sonda magic_guard: quemado sin residual (235) y Double-Edge sin retroceso (Snorlax 235; Mew 138 por golpe quemado).
    {
        ScriptedRng rng({0, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"willowisp", "splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "magicguard", {"doubleedge", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).status == Status::Burn);
        CHECK(b.Get(1).hp == 235);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 138);
        CHECK(b.Get(1).hp == 235);
        CHECK(rng.Empty());
    }
    // Sondas multiscale y shadow_shield: Tackle a PS lleno se reduce a la mitad -> Snorlax 224.
    for (const char* ab : {"multiscale", "shadowshield"}) {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"tackle"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, ab, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 224);
        CHECK(rng.Empty());
    }
    // Sondas filter y solid_rock: Thunderbolt supereficaz a Blastoise con 0.75x -> Blastoise 103.
    for (const char* ab : {"filter", "solidrock"}) {
        ScriptedRng rng({0, 23, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"thunderbolt"})},
                 std::vector<BattlePokemon>{MonAb("blastoise", 50, ab, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 103);
        CHECK(rng.Empty());
    }
    // Sonda thick_fat: Flamethrower contra Thick Fat (SpA a la mitad) -> Snorlax 218.
    {
        ScriptedRng rng({0, 23, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"flamethrower"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "thickfat", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 218);
        CHECK(rng.Empty());
    }
    // Sondas fluffy_contact (Tackle a la mitad -> 224) y fluffy_fire (Flamethrower al doble -> 171).
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"tackle"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "fluffy", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 224);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({0, 23, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"flamethrower"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "fluffy", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 171);
        CHECK(rng.Empty());
    }
}

TEST(ability_type_immunities) {
    CcData& d = D();
    auto hasFailed = [](const Battle& b, const char* text) {
        for (const Event& e : b.Events()) {
            if (e.type == EventType::Failed && e.text == text) return true;
        }
        return false;
    };
    // Sonda levitate: Earthquake no toca a Mew (inmune antes de la precision, sin tiradas).
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"earthquake"})},
                 std::vector<BattlePokemon>{MonAb("mew", 50, "levitate", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 175);
        CHECK(hasFailed(b, "typeimmune"));
        CHECK(rng.Empty());
    }
    // Sondas water_absorb / volt_absorb / earth_eater: dos Seismic Toss (135/235) y luego absorben sin tirada y curan 58 -> 193.
    struct AbsorbCase { const char* ability; const char* move; };
    for (const AbsorbCase& c : {AbsorbCase{"waterabsorb", "surf"}, AbsorbCase{"voltabsorb", "thunderbolt"}, AbsorbCase{"eartheater", "earthquake"}}) {
        ScriptedRng rng({0, 0});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"seismictoss", c.move})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, c.ability, {"splash"})}, rng);
        b.Start();
        for (int t = 0; t < 2; ++t) {
            b.ChooseMove(0, 0);
            b.ChooseMove(1, 0);
            b.Step();
        }
        CHECK(b.Get(1).hp == 135);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 193);
        const Event* heal = b.FindEvent(EventType::Heal);
        CHECK(heal != nullptr && heal->value == 58 && heal->side == 1);
        CHECK(hasFailed(b, "abilityimmune"));
        CHECK(rng.Empty());
    }
    // Sonda dry_skin: Surf absorbido a PS lleno (235, sin tirada); Flamethrower x1.25 -> Snorlax 196.
    {
        ScriptedRng rng({0, 23, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"surf", "flamethrower"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "dryskin", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 235);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 196);
        CHECK(rng.Empty());
    }
    // Sondas sap_sipper (+1 Atk), lightning_rod (+1 SpA), storm_drain (+1 SpA) y motor_drive (+1 Vel): inmunes sin tiradas.
    struct BoostCase { const char* ability; const char* move; int stat; };
    for (const BoostCase& c : {BoostCase{"sapsipper", "vinewhip", StatAtk}, BoostCase{"lightningrod", "thunderbolt", StatSpa},
                               BoostCase{"stormdrain", "surf", StatSpa}, BoostCase{"motordrive", "thunderbolt", StatSpe}}) {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {c.move})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, c.ability, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 235);
        CHECK(b.Get(1).boosts[c.stat] == 1);
        CHECK(hasFailed(b, "abilityimmune"));
        CHECK(rng.Empty());
    }
    // Sonda wonder_guard: Tackle neutral bloqueado sin tirada (235); Aura Sphere supereficaz 2x acierta -> Snorlax 179.
    {
        ScriptedRng rng({23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"tackle", "aurasphere"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "wonderguard", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 235);
        CHECK(hasFailed(b, "abilityimmune"));
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 179);
        CHECK(rng.Empty());
    }
}

TEST(ability_status_immunities) {
    CcData& d = D();
    // Sondas: Immunity (Toxic), Limber (Thunder Wave), Water Veil (Will-O-Wisp), Insomnia/Vital Spirit (Spore), Own Tempo (Confuse Ray).
    {
        ScriptedRng rng({0});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"toxic"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "immunity", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::None);
        CHECK(b.Get(1).hp == 235);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({0});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"thunderwave"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "limber", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::None);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({0});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"willowisp"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "waterveil", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::None);
        CHECK(rng.Empty());
    }
    // Magma Armor: Ice Beam pega (Snorlax 203) pero la congelacion falla.
    {
        ScriptedRng rng({0, 23, 15, 0});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"icebeam"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "magmaarmor", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 203);
        CHECK(b.Get(1).status == Status::None);
        CHECK(rng.Empty());
    }
    // Insomnia / Vital Spirit: Spore falla sin gastar la tirada de duracion del sueno.
    for (const char* ab : {"insomnia", "vitalspirit"}) {
        ScriptedRng rng({0});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"spore"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, ab, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::None);
        CHECK(rng.Empty());
    }
    // Own Tempo: Confuse Ray falla sin gastar la tirada de duracion de la confusion.
    {
        ScriptedRng rng({0});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"confuseray"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "owntempo", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(!b.Get(1).confused);
        CHECK(rng.Empty());
    }
}

TEST(ability_switch_and_residual) {
    CcData& d = D();
    // Sonda natural_cure: T1 Toxic (Snorlax 221 tox); T2 cambia a Blastoise -> Snorlax se cura al salir; T3 vuelve Snorlax sin estado.
    {
        ScriptedRng rng({0});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"toxic", "splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "naturalcure", {"splash"}), MonAb("blastoise", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::BadlyPoisoned);
        CHECK(b.Get(1).hp == 221);
        b.ChooseMove(0, 1);
        b.ChooseSwitch(1, 1);
        b.Step();
        CHECK(b.ActiveIndex(1) == 1);
        CHECK(b.TeamMember(1, 0).status == Status::None);
        CHECK(CountStatusCured(b, 1, Status::BadlyPoisoned) == 1);
        b.ChooseMove(0, 1);
        b.ChooseSwitch(1, 0);
        b.Step();
        CHECK(b.ActiveIndex(1) == 0);
        CHECK(b.Get(1).status == Status::None);
        CHECK(b.Get(1).hp == 221);
        CHECK(rng.Empty());
    }
    // Sonda shed_skin_cure: Toxic entra, Shed Skin (raw 0 < 33) cura antes del residual -> Snorlax 235 sin estado.
    {
        ScriptedRng rng({0, 0});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"toxic"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "shedskin", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::None);
        CHECK(b.Get(1).hp == 235);
        CHECK(CountStatusCured(b, 1, Status::BadlyPoisoned) == 1);
        CHECK(rng.Empty());
    }
    // Sonda shed_skin_fail: raw 99 no cura -> residual toxico 14 -> Snorlax 221 tox.
    {
        ScriptedRng rng({0, 99});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"toxic"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "shedskin", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::BadlyPoisoned);
        CHECK(b.Get(1).hp == 221);
        CHECK(CountStatusCured(b, 1, Status::BadlyPoisoned) == 0);
        CHECK(rng.Empty());
    }
    // Sonda intimidate_initial: Snorlax Intimidate baja Atk -1 a Mew al iniciar.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, "intimidate", {"splash"})},
                 std::vector<BattlePokemon>{MonAb("mew", 50, "", {"splash"})}, rng);
        b.Start();
        CHECK(b.Get(1).boosts[StatAtk] == -1);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).boosts[StatAtk] == -1);
        CHECK(rng.Empty());
    }
    // Sonda intimidate_switch: T2 ambos cambian; al entrar Snorlax (Intimidate) baja Atk -1 a Pikachu.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"splash"}), MonAb("pikachu", 50, "", {"splash"})},
                 std::vector<BattlePokemon>{MonAb("blastoise", 50, "", {"splash"}), MonAb("snorlax", 50, "intimidate", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseSwitch(0, 1);
        b.ChooseSwitch(1, 1);
        b.Step();
        CHECK(b.Get(0).speciesId == "pikachu");
        CHECK(b.Get(1).speciesId == "snorlax");
        CHECK(b.Get(0).boosts[StatAtk] == -1);
        CHECK(b.Get(1).boosts[StatAtk] == 0);
        CHECK(rng.Empty());
    }
    // Sonda intimidate_owntempo: Own Tempo es inmune a Intimidate.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, "intimidate", {"splash"})},
                 std::vector<BattlePokemon>{MonAb("mew", 50, "owntempo", {"splash"})}, rng);
        b.Start();
        CHECK(b.Get(1).boosts[StatAtk] == 0);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).boosts[StatAtk] == 0);
        CHECK(rng.Empty());
    }
}

TEST(ability_review_regressions) {
    CcData& d = D();
    auto hasFailed = [](const Battle& b, const char* text) {
        for (const Event& e : b.Events()) {
            if (e.type == EventType::Failed && e.text == text) return true;
        }
        return false;
    };
    // Sonda thousand_arrows_levitate: Thousand Arrows ignora la inmunidad a Tierra (Levitate) -> Mew 138.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"thousandarrows"})},
                 std::vector<BattlePokemon>{MonAb("mew", 50, "levitate", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 138);
        CHECK(!hasFailed(b, "typeimmune"));
        CHECK(rng.Empty());
    }
    // Sonda thousand_arrows_flying: Thousand Arrows tambien da a Pidgeot (Normal/Volador) -> 111.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"thousandarrows"})},
                 std::vector<BattlePokemon>{MonAb("pidgeot", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 111);
        CHECK(rng.Empty());
    }
    // Sondas de lado/campo: Spikes (foeSide), Water Sport (all) y Rain Dance (all) NO disparan habilidades onTryHit.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"spikes"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "eartheater", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 235);
        CHECK(b.FindEvent(EventType::Heal) == nullptr);
        CHECK(!hasFailed(b, "abilityimmune"));
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"watersport"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "stormdrain", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 235);
        CHECK(b.Get(1).boosts[StatSpa] == 0);
        CHECK(!hasFailed(b, "abilityimmune"));
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"raindance"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "waterabsorb", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 235);
        CHECK(b.FindEvent(EventType::Heal) == nullptr);
        CHECK(!hasFailed(b, "abilityimmune"));
        CHECK(rng.Empty());
    }
    // Sonda volt_absorb_thunderwave: Volt Absorb tambien absorbe movimientos de estado electricos (sin tirada de precision).
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"thunderwave"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "voltabsorb", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::None);
        CHECK(b.Get(1).hp == 235);
        CHECK(hasFailed(b, "abilityimmune"));
        CHECK(rng.Empty());
    }
    // Sonda fluffy_fire_contact: Fire Punch (Fuego y contacto) contra Fluffy: x2 y x0.5 se anulan -> Snorlax 195.
    {
        ScriptedRng rng({0, 23, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"firepunch"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "fluffy", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 195);
        CHECK(rng.Empty());
    }
    // Sondas technician: Low Kick a Mew (20 BP -> 30 con Technician) -> Mew 169; Flame Charge + Dry Skin (Technician
    // ve 50 BP y luego se encadena el x1.25 de Dry Skin) -> Snorlax 184 y Vel +1 del usuario.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, "technician", {"lowkick"})},
                 std::vector<BattlePokemon>{MonAb("mew", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 169);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({0, 23, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "technician", {"flamecharge"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "dryskin", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 184);
        CHECK(b.Get(0).boosts[StatSpe] == 1);
        CHECK(rng.Empty());
    }
    // Sonda guts_thick_fat: Ursaring Guts (Atk EV 20 = 153) quemado usa Fire Punch contra Snorlax Thick Fat (Def IV 28 = 84):
    // los modificadores se encadenan como Showdown (Guts 1.5 * Thick Fat 0.5 = 3073/4096) -> 47 de dano (Snorlax 188).
    {
        BattlePokemon urs = MonAb("ursaring", 50, "guts", {"firepunch", "splash"});
        urs.ev[StatAtk] = 20;
        BattlePokemon snor = MonAb("snorlax", 50, "thickfat", {"willowisp", "splash"});
        snor.iv[StatDef] = 28;
        ScriptedRng rng({0, 0, 23, 0, 99});
        Battle b(d, std::vector<BattlePokemon>{urs}, std::vector<BattlePokemon>{snor}, rng);
        b.Start();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).status == Status::Burn);
        CHECK(b.Get(0).hp == 155);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).hp == 188);
        CHECK(b.Get(0).hp == 145);
        CHECK(rng.Empty());
    }
    // Magic Guard: el contador de toxico sigue subiendo aunque no reciba dano residual.
    {
        ScriptedRng rng({0});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"toxic", "splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "magicguard", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::BadlyPoisoned);
        CHECK(b.Get(1).hp == 235);
        CHECK(b.Get(1).statusCounter == 2);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 235);
        CHECK(b.Get(1).statusCounter == 3);
        CHECK(rng.Empty());
    }
    // Shed Skin con ambos activos: el mas rapido (Mew) tira primero (raw 0 cura); Snorlax (raw 99) no cura y recibe residual.
    {
        ScriptedRng rng({0, 99});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, "shedskin", {"splash"})},
                 std::vector<BattlePokemon>{MonAb("mew", 50, "shedskin", {"splash"})}, rng);
        b.Start();
        b.Mutable(0).status = Status::Poison;
        b.Mutable(1).status = Status::Poison;
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::None);
        CHECK(b.Get(0).status == Status::Poison);
        CHECK(b.Get(0).hp == 235 - 235 / 8);
        CHECK(rng.Empty());
    }
    // Intimidate en reemplazo de un solo lado: entra Tauros (Intimidate) y baja Atk -1 a Blastoise.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"splash"}), MonAb("tauros", 50, "intimidate", {"splash"})},
                 std::vector<BattlePokemon>{MonAb("blastoise", 50, "", {"tackle"})}, rng);
        b.Start();
        b.Mutable(0).hp = 1;
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).fainted);
        CHECK(b.NeedsReplacement(0));
        b.ChooseSwitch(0, 1);
        b.Step();
        CHECK(b.Get(0).speciesId == "tauros");
        CHECK(b.Get(1).boosts[StatAtk] == -1);
        CHECK(rng.Empty());
    }
    // Intimidate con reemplazo de AMBOS bandos a la vez: primero entran los dos y luego se dispara Intimidate
    // (si no, el bando 0 veria al rival aun debilitado y perderia el -1 Atk a Pikachu).
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"doubleedge"}), MonAb("tauros", 50, "intimidate", {"splash"})},
                 std::vector<BattlePokemon>{MonAb("mew", 50, "", {"splash"}), MonAb("pikachu", 50, "", {"splash"})}, rng);
        b.Start();
        b.Mutable(0).hp = 1;
        b.Mutable(1).hp = 1;
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).fainted && b.Get(1).fainted);
        CHECK(b.Winner() == -1);
        CHECK(b.NeedsReplacement(0) && b.NeedsReplacement(1));
        b.ChooseSwitch(0, 1);
        b.ChooseSwitch(1, 1);
        b.Step();
        CHECK(b.Get(0).speciesId == "tauros");
        CHECK(b.Get(1).speciesId == "pikachu");
        CHECK(b.Get(1).boosts[StatAtk] == -1);
        CHECK(rng.Empty());
    }
}

// ---------------------------------------------------------------- M1h: objetos

TEST(item_damage_residual_and_berry) {
    CcData& d = D();
    CHECK(d.Species("pikachu").nfe && d.Species("chansey").nfe);
    CHECK(!d.Species("charizard").nfe && !d.Species("mew").nfe);
    // Sonda leftovers: Tackle deja a Snorlax 213 y Restos cura 235/16=14 -> 227.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"tackle"})},
                 std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "leftovers", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 227);
        const Event* heal = b.FindEvent(EventType::Heal);
        CHECK(heal != nullptr && heal->value == 14 && heal->side == 1);
        CHECK(rng.Empty());
    }
    // Sonda life_orb: dano x1.3 (Snorlax 206) y retroceso 175/10=17 (Mew 158).
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonIt("mew", 50, "", "lifeorb", {"tackle"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 206);
        CHECK(b.Get(0).hp == 158);
        CHECK(rng.Empty());
    }
    // Sonda life_orb_miss: si falla no hay retroceso.
    {
        ScriptedRng rng({99});
        Battle b(d, std::vector<BattlePokemon>{MonIt("mew", 50, "", "lifeorb", {"stoneedge"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 235);
        CHECK(b.Get(0).hp == 175);
        CHECK(rng.Empty());
    }
    // Sonda life_orb_ko: el retroceso de Vidasfera se aplica aunque el golpe debilite al objetivo.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonIt("mew", 50, "", "lifeorb", {"tackle"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 5, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).fainted);
        CHECK(b.Winner() == 0);
        CHECK(b.Get(0).hp == 158);
        CHECK(rng.Empty());
    }
    // Sonda life_orb_magic_guard: Magic Guard bloquea el retroceso de Vidasfera (Mew 175); el dano x1.3 sigue (206).
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonIt("mew", 50, "magicguard", "lifeorb", {"tackle"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 206);
        CHECK(b.Get(0).hp == 175);
        CHECK(rng.Empty());
    }
    // Sonda expert_belt: Thunderbolt supereficaz x1.2 -> Blastoise 72.
    {
        ScriptedRng rng({0, 23, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{MonIt("mew", 50, "", "expertbelt", {"thunderbolt"})},
                 std::vector<BattlePokemon>{MonAb("blastoise", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 72);
        CHECK(b.Get(1).status == Status::None);
        CHECK(rng.Empty());
    }
    // Sonda choice_band: Snorlax con Cinta Elegida (Atk x1.5) -> Mew 138.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "choiceband", {"tackle"})},
                 std::vector<BattlePokemon>{MonAb("mew", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 138);
        CHECK(rng.Empty());
    }
    // Sonda choice_specs: Mew con Gafas Elegidas (SpA x1.5) -> Flamethrower deja a Snorlax 188.
    {
        ScriptedRng rng({0, 23, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{MonIt("mew", 50, "", "choicespecs", {"flamethrower"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 188);
        CHECK(rng.Empty());
    }
    // Sonda assault_vest: Snorlax con Chaleco Asalto (SpD x1.5) recibe Flamethrower -> 213; su Tackle deja a Mew 150.
    {
        ScriptedRng rng({0, 23, 15, 99, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"flamethrower"})},
                 std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "assaultvest", {"tackle"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 213);
        CHECK(b.Get(0).hp == 150);
        CHECK(rng.Empty());
    }
    // Sonda eviolite_pikachu: Pikachu (NFE) con Mineral Evolucion (Def x1.5) -> Tackle deja 89/110.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"tackle"})},
                 std::vector<BattlePokemon>{MonIt("pikachu", 50, "", "eviolite", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 89);
        CHECK(rng.Empty());
    }
    // Sonda rocky_helmet: Tackle (contacto) contra Casco Dentado: Snorlax 213 y Mew pierde 175/6=29 -> 146.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"tackle"})},
                 std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "rockyhelmet", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 213);
        CHECK(b.Get(0).hp == 146);
        CHECK(rng.Empty());
    }
    // Casco Dentado con atacante Magic Guard: el dano del casco es indirecto y se bloquea (Mew 175).
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "magicguard", {"tackle"})},
                 std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "rockyhelmet", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 213);
        CHECK(b.Get(0).hp == 175);
        CHECK(rng.Empty());
    }
    // Sonda sitrus_berry: High Jump Kick deja a Snorlax 97 (<= 117); Baya Zidra cura 235/4=58 -> 155 y se consume.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"highjumpkick"})},
                 std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "sitrusberry", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 155);
        CHECK(b.Get(1).itemId.empty());
        const Event* heal = b.FindEvent(EventType::Heal);
        CHECK(heal != nullptr && heal->value == 58 && heal->side == 1);
        CHECK(rng.Empty());
    }
}

TEST(item_focus_sash_and_lum) {
    CcData& d = D();
    // Sonda focus_sash: Mew L5 (26 PS) con Banda Focus sobrevive a 1 con el golpe letal (banda consumida) y cae al siguiente.
    {
        ScriptedRng rng({0, 23, 15, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"tackle"})},
                 std::vector<BattlePokemon>{MonIt("mew", 5, "", "focussash", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 1);
        CHECK(!b.Get(1).fainted);
        CHECK(b.Get(1).itemId.empty());
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 0 && b.Get(1).fainted);
        CHECK(b.Winner() == 0);
        CHECK(rng.Empty());
    }
    // Sonda lum_berry_toxic: Toxic envenena y Baya Ziuela cura al instante (Snorlax 235 sin estado, baya consumida).
    {
        ScriptedRng rng({0});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"toxic"})},
                 std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "lumberry", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::None);
        CHECK(b.Get(1).hp == 235);
        CHECK(b.Get(1).itemId.empty());
        CHECK(CountStatusCured(b, 1, Status::BadlyPoisoned) == 1);
        CHECK(rng.Empty());
    }
    // Sonda lum_berry_confusion: Confuse Ray gasta la tirada de duracion (raw 0) y Baya Ziuela quita la confusion.
    {
        ScriptedRng rng({0, 0});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"confuseray"})},
                 std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "lumberry", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(!b.Get(1).confused);
        CHECK(b.Get(1).itemId.empty());
        CHECK(rng.Empty());
    }
}

TEST(item_choice_and_vest_restrictions) {
    CcData& d = D();
    // Objeto Choice: tras usar Tackle queda bloqueado a esa ranura (no puede elegir Splash); al cambiar y volver se limpia.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "choiceband", {"tackle", "splash"}), MonAb("pikachu", 50, "", {"splash"})},
                 std::vector<BattlePokemon>{MonAb("mew", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).choiceLockSlot == 0);
        CHECK(b.Get(1).hp == 138);
        b.ChooseMove(0, 1); // Splash bloqueado por Choice
        b.ChooseMove(1, 0);
        CHECK(!b.BothChosen());
        b.ChooseMove(0, 0); // Tackle permitido
        CHECK(b.BothChosen());
        // Sale a Pikachu y vuelve: sin bloqueo.
        b.ChooseSwitch(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.ActiveIndex(0) == 1);
        b.ChooseSwitch(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.ActiveIndex(0) == 0);
        CHECK(b.Get(0).choiceLockSlot == -1);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        CHECK(b.BothChosen());
        CHECK(rng.Empty());
    }
    // Chaleco Asalto: no permite elegir movimientos de estado.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "assaultvest", {"tackle", "splash"})},
                 std::vector<BattlePokemon>{MonAb("mew", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 1); // Splash (estado) prohibido
        b.ChooseMove(1, 0);
        CHECK(!b.BothChosen());
        b.ChooseMove(0, 0); // Tackle valido
        CHECK(b.BothChosen());
    }
    // Sonda choice_scarf_order: Snorlax (Vel 50) con PaÃ±uelo Elegido (75) va antes que Rhydon (60):
    // Snorlax Tackle acierta con raw 75 (<100) y luego Rhydon usa Double Team (evasion +1) -> Rhydon 169.
    {
        ScriptedRng rng({75, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "choicescarf", {"tackle"})},
                 std::vector<BattlePokemon>{MonAb("rhydon", 50, "", {"doubleteam", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 169);
        CHECK(b.Get(1).boosts[StatEvasion] == 1);
        CHECK(rng.Empty());
    }
}

TEST(item_review_regressions) {
    CcData& d = D();
    // Sonda acrobatics_item: con objeto (Restos) Acrobatics no dobla (55 BP) -> Snorlax 205.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonIt("mew", 50, "", "leftovers", {"acrobatics"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 205);
        CHECK(rng.Empty());
    }
    // Sonda eviolite_pikachu_alola: Pikachu-Alola NO tiene nfe propio; en Showdown 0.11.11 pokemon.baseSpecies es la
    // propia forma, asi que Eviolite NO se aplica (sin boost: 31 de dano -> 79/110). Solo las 489 especies con nfe.
    {
        CHECK(!d.Species("pikachualola").nfe);
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"tackle"})},
                 std::vector<BattlePokemon>{MonIt("pikachualola", 50, "", "eviolite", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 79);
        CHECK(rng.Empty());
    }
    // Sonda sitrus_after_recoil: Snorlax 135 usa Double-Edge (retroceso 25 -> 110 <= 117) y la Baya Zidra cura 58 -> 168.
    {
        ScriptedRng rng({0, 0, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "sitrusberry", {"splash", "doubleedge"})},
                 std::vector<BattlePokemon>{MonAb("mew", 50, "", {"seismictoss", "splash"})}, rng);
        b.Start();
        for (int t = 0; t < 2; ++t) {
            b.ChooseMove(0, 0);
            b.ChooseMove(1, 0);
            b.Step();
        }
        CHECK(b.Get(0).hp == 135);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(0).hp == 168);
        CHECK(b.Get(0).itemId.empty());
        CHECK(b.Get(1).hp == 100);
        CHECK(rng.Empty());
    }
    // Sonda sitrus_burn_residual: T1-T3 Seismic Toss (185->135->85) + quemadura 14 (221->157->93) y Baya Zidra cura 58 -> 151.
    {
        ScriptedRng rng({0, 0, 0});
        Battle b(d, std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "sitrusberry", {"splash"})},
                 std::vector<BattlePokemon>{MonAb("mew", 50, "", {"willowisp", "seismictoss"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).status == Status::Burn);
        CHECK(b.Get(0).hp == 221);
        for (int t = 0; t < 2; ++t) {
            b.ChooseMove(0, 0);
            b.ChooseMove(1, 1);
            b.Step();
        }
        CHECK(b.Get(0).status == Status::Burn);
        CHECK(b.Get(0).hp == 151);
        CHECK(b.Get(0).itemId.empty());
        CHECK(rng.Empty());
    }
    // Baya Zidra tras autogolpe de confusion: Snorlax a 100 se golpea (23 -> 77) y cura 58 -> 135.
    {
        ScriptedRng rng({0, 15});
        Battle b(d, std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "sitrusberry", {"splash"})},
                 std::vector<BattlePokemon>{MonAb("mew", 50, "", {"splash"})}, rng);
        b.Start();
        b.Mutable(0).hp = 100;
        b.Mutable(0).confused = true;
        b.Mutable(0).confusionTime = 2;
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 135);
        CHECK(b.Get(0).itemId.empty());
        CHECK(rng.Empty());
    }
    // Sonda odd_speed_scarf_para: Snorlax Vel 49 (IV 29) + PaÃ±uelo = 73; paralizado 73*50/100 = 36 (no 37).
    // El otro Snorlax (IV 4) tiene 37 y va primero: T2 solo gasta la tirada de paralisis total (Random(4)), sin empate Random(2).
    {
        BattlePokemon p1 = MonIt("snorlax", 50, "", "choicescarf", {"splash"});
        p1.iv[StatSpe] = 29;
        BattlePokemon p2 = MonAb("snorlax", 50, "", {"thunderwave", "splash"});
        p2.iv[StatSpe] = 4;
        ScriptedRng rng({0, 0});
        Battle b(d, std::vector<BattlePokemon>{p1}, std::vector<BattlePokemon>{p2}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).status == Status::Paralysis);
        CHECK(EffectiveSpeed(d, b.Get(0)) == 36);
        CHECK(EffectiveSpeed(d, b.Get(1)) == 37);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(rng.Empty());
    }
}

// ---------------------------------------------------------------- M1i: clima y trampas

TEST(weather_fields_and_basic_duration) {
    CcData& d = D();
    // Datos: sideCondition / weather en moves.json
    CHECK(d.Move("stealthrock").sideCondition == "stealthrock");
    CHECK(d.Move("spikes").sideCondition == "spikes");
    CHECK(d.Move("toxicspikes").sideCondition == "toxicspikes");
    CHECK(d.Move("stickyweb").sideCondition == "stickyweb");
    CHECK(d.Move("tackle").sideCondition.empty());
    CHECK(d.Move("raindance").weather == "raindance");
    CHECK(d.Move("sunnyday").weather == "sunnyday");
    CHECK(d.Move("sandstorm").weather == "sandstorm");
    CHECK(d.Move("snowscape").weather == "snowscape");
    CHECK(d.Move("hail").weather == "hail");
    CHECK(d.Move("thunder").weather.empty());
    CHECK(WeatherFromCode("sun") == Weather::Sun && WeatherFromCode("RainDance") == Weather::Rain);
    CHECK(WeatherFromCode("sandstorm") == Weather::Sand && WeatherFromCode("snowscape") == Weather::Snow);
    CHECK(WeatherFromCode("hail") == Weather::Hail && WeatherFromCode("") == Weather::None);
    CHECK(std::string(WeatherCode(Weather::Sun)) == "sun" && std::string(WeatherCode(Weather::None)).empty());

    // Sonda rain_duration_watergun: lluvia activa T1..T5 (T2..T5 Water Gun 22) y T6/T7 sin lluvia (15)
    {
        // RNG guionizado por turno: [0, 23, 15] en cada Water Gun (precision 100, critico 24 y dano 16)
        ScriptedRng rng({0, 23, 15, 0, 23, 15, 0, 23, 15, 0, 23, 15, 0, 23, 15, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"raindance", "watergun"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.CurrentWeather() == Weather::Rain && b.WeatherTurnsLeft() == 4);
        const Event* we = b.FindEvent(EventType::Weather);
        CHECK(we != nullptr && we->text == "rain" && we->value == 5);
        const int expectHp[6] = {213, 191, 169, 147, 132, 117};
        for (int t = 0; t < 6; ++t) {
            if (t == 4) CHECK(b.WeatherTurnsLeft() == 0 && b.CurrentWeather() == Weather::None);
            if (t == 5) CHECK(b.WeatherTurnsLeft() == 0 && b.CurrentWeather() == Weather::None);
            // T2..T7 con la cola: [0, 23, 15] (precision 100, critico 24 y dano 16)
            b.ChooseMove(0, 1);
            b.ChooseMove(1, 0);
            b.Step();
            CHECK(b.Get(1).hp == expectHp[t]);
            CHECK(b.TurnCount() == 2 + t);
        }
        CHECK(rng.Empty());
    }
    // Sonda sun_duration_flamethrower: Fuego x1.5 T2..T5 (48) y normal T6..T7 (32; KO en T7)
    {
        ScriptedRng rng({0, 23, 15, 99, 0, 23, 15, 99, 0, 23, 15, 99, 0, 23, 15, 99, 0, 23, 15, 99, 0, 23, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"sunnyday", "flamethrower"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.CurrentWeather() == Weather::Sun && b.WeatherTurnsLeft() == 4);
        const int expectHp[6] = {187, 139, 91, 43, 11, 0};
        for (int t = 0; t < 6; ++t) {
            if (t == 4) CHECK(b.CurrentWeather() == Weather::None && b.WeatherTurnsLeft() == 0);
            b.ChooseMove(0, 1);
            b.ChooseMove(1, 0);
            b.Step();
            CHECK(b.Get(1).hp == expectHp[t]);
        }
        CHECK(b.Get(1).fainted && b.Winner() == 0);
        CHECK(rng.Empty());
    }
    // Sonda weather_damage_modifiers: sol = Agua a la mitad (235->228); lluvia = Fuego a la mitad (228->212)
    {
        ScriptedRng rng({0, 23, 15, 0, 23, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"sunnyday", "watergun", "raindance", "flamethrower"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 228);
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.CurrentWeather() == Weather::Rain);
        b.ChooseMove(0, 3);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 212);
        CHECK(rng.Empty());
    }
    // Sonda rain_twice_tantrum: repetir el mismo clima falla (sin RNG) y Stomping Tantrum del turno siguiente dobla (80)
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"raindance", "stompingtantrum"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.FindEvent(EventType::Failed) != nullptr);
        CHECK(b.CurrentWeather() == Weather::Rain && b.WeatherTurnsLeft() == 3);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 155);
        CHECK(rng.Empty());
    }
}

TEST(weather_residuals_stats_and_hydro) {
    CcData& d = D();
    // Sonda sand_residual_duration: Mew 175 pierde 10 (175/16) en T1..T4 y Rhydon (Tierra/Roca) es inmune; T5/T6 sin arena
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"sandstorm", "splash"})},
                 std::vector<BattlePokemon>{MonAb("rhydon", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 165 && b.Get(1).hp == 180);
        CHECK(b.CurrentWeather() == Weather::Sand && b.WeatherTurnsLeft() == 4);
        const int expectMew[5] = {155, 145, 135, 135, 135};
        for (int t = 0; t < 5; ++t) {
            b.ChooseMove(0, 1);
            b.ChooseMove(1, 0);
            b.Step();
            CHECK(b.Get(0).hp == expectMew[t]);
            CHECK(b.Get(1).hp == 180);
        }
        CHECK(b.CurrentWeather() == Weather::None && b.WeatherTurnsLeft() == 0);
        CHECK(rng.Empty());
    }
    // Sonda sand_leftovers_burn: residual clima (10) -> Restos (+10) -> quemadura (10): T1 165, T2 155
    {
        ScriptedRng rng({0});
        Battle b(d, std::vector<BattlePokemon>{MonIt("mew", 50, "", "leftovers", {"sandstorm", "splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"willowisp", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).status == Status::Burn && b.Get(0).hp == 165 && b.Get(1).hp == 221);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(0).hp == 155 && b.Get(1).hp == 207);
        CHECK(rng.Empty());
    }
    // Sonda hail_residual_duration: granizo 1/16 durante T1..T4 (Mew 165..135, Snorlax 221..179) y luego se va
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"hail", "splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.CurrentWeather() == Weather::Hail && b.Get(0).hp == 165 && b.Get(1).hp == 221);
        const int expectMew[5] = {155, 145, 135, 135, 135};
        const int expectSnor[5] = {207, 193, 179, 179, 179};
        for (int t = 0; t < 5; ++t) {
            b.ChooseMove(0, 1);
            b.ChooseMove(1, 0);
            b.Step();
            CHECK(b.Get(0).hp == expectMew[t] && b.Get(1).hp == expectSnor[t]);
        }
        CHECK(b.CurrentWeather() == Weather::None);
        CHECK(rng.Empty());
    }
    // Sonda snow_def_ice: nieve sin dano residual y Def x1.5 a Glalie (Tackle 155->134)
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"snowscape", "tackle"})},
                 std::vector<BattlePokemon>{MonAb("glalie", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.CurrentWeather() == Weather::Snow);
        CHECK(b.Get(0).hp == 235 && b.Get(1).hp == 155);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 134);
        CHECK(rng.Empty());
    }
    // Sonda sand_spdef_rock: arena da SpD x1.5 a Rhydon (Psychic 180->117 en vez de 94)
    {
        ScriptedRng rng({0, 23, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"sandstorm", "psychic"})},
                 std::vector<BattlePokemon>{MonAb("rhydon", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 165 && b.Get(1).hp == 180);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 117 && b.Get(0).hp == 155);
        CHECK(rng.Empty());
    }
    // CalcDamage con clima: mismos dorados que las sondas y sin clima
    {
        BattlePokemon snor = MonAb("snorlax", 50, "", {"tackle"});
        BattlePokemon glalie = MonAb("glalie", 50, "", {"splash"});
        BattlePokemon mew = MonAb("mew", 50, "", {"watergun", "flamethrower"});
        BattlePokemon rhy = MonAb("rhydon", 50, "", {"splash"});
        InitBattlePokemon(d, snor);
        InitBattlePokemon(d, glalie);
        InitBattlePokemon(d, mew);
        InitBattlePokemon(d, rhy);
        const MoveData& tackle = d.Move("tackle");
        CHECK(CalcDamage(d, snor, glalie, tackle, false, 15) == 30);
        CHECK(CalcDamage(d, snor, glalie, tackle, false, 15, -1, Weather::Snow) == 21);
        CHECK(CalcDamage(d, mew, snor, d.Move("watergun"), false, 15) == 15);
        CHECK(CalcDamage(d, mew, snor, d.Move("watergun"), false, 15, -1, Weather::Rain) == 22);
        CHECK(CalcDamage(d, mew, snor, d.Move("watergun"), false, 15, -1, Weather::Sun) == 7);
        CHECK(CalcDamage(d, mew, snor, d.Move("flamethrower"), false, 15) == 32);
        CHECK(CalcDamage(d, mew, snor, d.Move("flamethrower"), false, 15, -1, Weather::Sun) == 48);
        CHECK(CalcDamage(d, mew, snor, d.Move("flamethrower"), false, 15, -1, Weather::Rain) == 16);
        CHECK(CalcDamage(d, mew, rhy, d.Move("psychic"), false, 15) == 94);
        CHECK(CalcDamage(d, mew, rhy, d.Move("psychic"), false, 15, -1, Weather::Sand) == 63);
        // Hydro Steam en sol x1.5 (no x0.5): 235->192
        CHECK(CalcDamage(d, mew, snor, d.Move("hydrosteam"), false, 15, -1, Weather::Sun) == 43);
        CHECK(CalcDamage(d, mew, snor, d.Move("hydrosteam"), false, 15, -1, Weather::Rain) == 43);
    }
    // Sonda hydrosteam_sun: Hydro Steam en sol deja a Snorlax en 192
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"sunnyday", "hydrosteam"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 192);
        CHECK(rng.Empty());
    }
}

TEST(weather_accuracy_and_abilities) {
    CcData& d = D();
    // Sonda thunder_rain_hit: en lluvia Trueno acierta sin tirada de precision (solo critico/dano/secundario)
    {
        ScriptedRng rng({23, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"raindance", "thunder"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 196);
        CHECK(rng.Empty());
    }
    // Sondas thunder_sun_hit50 / thunder_sun_miss50: en sol la precision es 50 (raw 49 acierta, 50 falla)
    {
        ScriptedRng rng({49, 23, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"sunnyday", "thunder"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 196);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({50});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"sunnyday", "thunder"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 235);
        CHECK(b.FindEvent(EventType::Miss) != nullptr);
        CHECK(rng.Empty());
    }
    // Sonda hurricane_rain_hit / hurricane_sun_miss50
    {
        ScriptedRng rng({23, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"raindance", "hurricane"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 196);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({50});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"sunnyday", "hurricane"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 235 && b.FindEvent(EventType::Miss) != nullptr);
        CHECK(rng.Empty());
    }
    // Sonda blizzard_plain_hit70 / blizzard_snow_hit / blizzard_hail_hit
    {
        ScriptedRng rng({69, 23, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"blizzard"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 196);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({23, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"snowscape", "blizzard"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 196);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({23, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"hail", "blizzard"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 165 && b.Get(1).hp == 221);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 155 && b.Get(1).hp == 168); // 221 - 39 (Blizzard) - 14 (granizo)
        CHECK(rng.Empty());
    }
    // Sonda sun_blocks_freeze: en sol Ice Beam hace dano pero el secundario de congelacion falla
    {
        ScriptedRng rng({0, 23, 15, 0});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"sunnyday", "icebeam"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 203 && b.Get(1).status == Status::None);
        CHECK(rng.Empty());
    }
    // Sondas sandveil_accuracy / snowcloak_accuracy: precision 100 -> 80 (raw 79 acierta, 80 falla)
    {
        ScriptedRng rng({79, 23, 15, 80});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"sandstorm", "tackle"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "sandveil", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 165 && b.Get(1).hp == 235); // Sand Veil: inmune al dano de arena
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 213 && b.Get(0).hp == 155);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 213 && b.FindEvent(EventType::Miss) != nullptr);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({79, 23, 15, 80});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"snowscape", "tackle"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "snowcloak", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 175 && b.Get(1).hp == 235);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 213);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 213 && b.FindEvent(EventType::Miss) != nullptr);
        CHECK(rng.Empty());
    }
}

TEST(weather_abilities_setters_residuals_and_speed) {
    CcData& d = D();
    // Sonda weather_leads_order: lideres Blastoise Drizzle (98) y Snorlax Drought (50): gana el lento (sol);
    // ambos Water Gun a la mitad -> Snorlax 226, Blastoise 152
    {
        ScriptedRng rng({0, 23, 15, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, "drought", {"watergun"})},
                 std::vector<BattlePokemon>{MonAb("blastoise", 50, "drizzle", {"watergun"})}, rng);
        b.Start();
        CHECK(b.CurrentWeather() == Weather::Sun);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 226 && b.Get(1).hp == 152);
        CHECK(rng.Empty());
    }
    // Sonda drizzle_switch: cambio voluntario a Snorlax Drizzle; lluvia activa antes del movimiento rival (Water Gun 30)
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"splash"}), MonAb("snorlax", 50, "drizzle", {"splash"})},
                 std::vector<BattlePokemon>{MonAb("blastoise", 50, "", {"watergun"})}, rng);
        b.Start();
        b.ChooseSwitch(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.CurrentWeather() == Weather::Rain && b.WeatherTurnsLeft() == 4);
        CHECK(b.Get(0).hp == 205 && b.Get(0).speciesId == "snorlax");
        CHECK(rng.Empty());
    }
    // Sonda drought_switch: Drought al entrar; Water Gun rival a la mitad (235->226)
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"splash"}), MonAb("snorlax", 50, "drought", {"splash"})},
                 std::vector<BattlePokemon>{MonAb("blastoise", 50, "", {"watergun"})}, rng);
        b.Start();
        b.ChooseSwitch(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.CurrentWeather() == Weather::Sun);
        CHECK(b.Get(0).hp == 226);
        CHECK(rng.Empty());
    }
    // Sonda sandstream_switch: Sand Stream al entrar; fin de turno dana al rival (Mew 165) y Rhydon (Tierra) queda a 180
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"splash"}), MonAb("rhydon", 50, "sandstream", {"splash"})},
                 std::vector<BattlePokemon>{MonAb("mew", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseSwitch(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.CurrentWeather() == Weather::Sand);
        CHECK(b.Get(0).hp == 180 && b.Get(1).hp == 165);
        CHECK(rng.Empty());
    }
    // Sonda snowwarning_switch: Snow Warning al entrar; Tackle rival con Def x1.5 de Glalie (155->134)
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"splash"}), MonAb("glalie", 50, "snowwarning", {"splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"tackle"})}, rng);
        b.Start();
        b.ChooseSwitch(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.CurrentWeather() == Weather::Snow);
        CHECK(b.Get(0).hp == 134 && b.Get(1).hp == 235);
        CHECK(rng.Empty());
    }
    // Sonda hazard_then_weather_ability: primero Stealth Rock (206) y despues Sand Stream; fin de turno arena a ambos
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"stealthrock", "splash"})},
                 std::vector<BattlePokemon>{MonAb("blastoise", 50, "", {"splash"}), MonAb("snorlax", 50, "sandstream", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseSwitch(1, 1);
        b.Step();
        CHECK(b.CurrentWeather() == Weather::Sand);
        CHECK(b.Get(1).speciesId == "snorlax" && b.Get(1).hp == 192 && b.Get(0).hp == 165);
        // Stealth Rock antes que el clima
        int rockAt = -1, weatherAt = -1;
        for (int i = 0; i < static_cast<int>(b.Events().size()); ++i) {
            const Event& e = b.Events()[i];
            if (e.type == EventType::Damage && e.text == "stealthrock" && rockAt < 0) rockAt = i;
            if (e.type == EventType::Weather && e.text == "sand" && weatherAt < 0) weatherAt = i;
        }
        CHECK(rockAt >= 0 && weatherAt > rockAt);
        CHECK(rng.Empty());
    }
    // Sondas dryskin_rain_heal / dryskin_sun_damage / raindish_rain_heal / icebody_hail_heal / solarpower_sun
    // (Seismic Toss tiene precision numerica: un Random(100) por uso)
    {
        ScriptedRng rng({0, 0});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"raindance", "seismictoss"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "dryskin", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 235);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 214); // 185 + 29
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 193); // 164 + 29
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({0});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"sunnyday", "seismictoss"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "dryskin", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 206); // 235 - 29
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 127); // 206 - 50 - 29
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({0, 0});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"raindance", "seismictoss"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "raindish", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 199); // 185 + 14
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 163); // 149 + 14
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({0, 0});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"hail", "seismictoss"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "icebody", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 165 && b.Get(1).hp == 235); // Ice Body: inmune al granizo
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 155 && b.Get(1).hp == 199);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 145 && b.Get(1).hp == 163);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, "solarpower", {"sunnyday", "swift"})},
                 std::vector<BattlePokemon>{MonAb("mew", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 206 && b.Get(1).hp == 175); // 235 - 29
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 139); // Swift con SpA x1.5
        CHECK(b.Get(0).hp == 177); // 206 - 29
        CHECK(rng.Empty());
    }
    // Sonda hydration_rain: Hydration cura el toxico en lluvia antes del residual (235 sin estado)
    {
        ScriptedRng rng({0, 0});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, "hydration", {"raindance", "splash"})},
                 std::vector<BattlePokemon>{MonAb("mew", 50, "", {"toxic", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).status == Status::None && b.Get(0).hp == 235);
        CHECK(b.CurrentWeather() == Weather::Rain);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).status == Status::None && b.Get(0).hp == 235);
        CHECK(rng.Empty());
    }
    // Sondas swiftswim_order / chlorophyll_order / sandrush_order / slushrush_order:
    // Vel x2 con clima (Snorlax 50 -> 100) le hace ir antes que Rhydon (60) y acertar el Tackle con raw 76 (<100);
    // T1 (sin clima aun) va despues y el Tackle usa raw 0.
    const char* speedAb[] = {"swiftswim", "chlorophyll", "sandrush", "slushrush"};
    const char* weatherMove[] = {"raindance", "sunnyday", "sandstorm", "snowscape"};
    for (int k = 0; k < 4; ++k) {
        ScriptedRng rng({0, 23, 15, 76, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, speedAb[k], {"tackle", "splash"})},
                 std::vector<BattlePokemon>{MonAb("rhydon", 50, "", {weatherMove[k], "doubleteam", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 169);
        CHECK(b.Get(0).hp == 235); // Sand Rush tambien es inmune a la arena
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).hp == 158);
        CHECK(b.Get(1).boosts[StatEvasion] == 1);
        CHECK(rng.Empty());
    }
    // EffectiveSpeed con clima: Snorlax 50 con Swift Swim en lluvia = 100; con Scarf y paralisis = (50*3 -> 150) /2 = 75
    {
        BattlePokemon p = MonAb("snorlax", 50, "swiftswim", {"splash"});
        InitBattlePokemon(d, p);
        CHECK(EffectiveSpeed(d, p) == 50);
        CHECK(EffectiveSpeed(d, p, Weather::Rain) == 100);
        p.status = Status::Paralysis;
        CHECK(EffectiveSpeed(d, p, Weather::Rain) == 50);
        p.itemId = "choicescarf";
        CHECK(EffectiveSpeed(d, p, Weather::Rain) == 75); // 50 * 1.5 = 75, *2 = 150, /2 = 75
        p.status = Status::None;
        CHECK(EffectiveSpeed(d, p, Weather::Rain) == 150);
    }
    // Sonda sandforce_accelerock: Roca x1.3 en arena (Accelerock 221->155) y Tackle sin bonus (155->113)
    {
        ScriptedRng rng({0, 23, 15, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("rhydon", 50, "sandforce", {"sandstorm", "accelerock", "tackle"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 180 && b.Get(1).hp == 221);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 155);
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 113);
        CHECK(b.Get(0).hp == 180); // Sand Force: inmune a la arena
        CHECK(rng.Empty());
    }
}

TEST(weather_rocks) {
    CcData& d = D();
    // Sonda heatrock_duration: Heat Rock alarga Sunny Day a 8 turnos (Agua a la mitad T2..T8; T9 normal)
    {
        ScriptedRng rng({0, 23, 15, 0, 23, 15, 0, 23, 15, 0, 23, 15, 0, 23, 15, 0, 23, 15, 0, 23, 15, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonIt("mew", 50, "", "heatrock", {"sunnyday", "watergun"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.WeatherTurnsLeft() == 7);
        const int expectHp[8] = {228, 221, 214, 207, 200, 193, 186, 171};
        for (int t = 0; t < 8; ++t) {
            b.ChooseMove(0, 1);
            b.ChooseMove(1, 0);
            b.Step();
            CHECK(b.Get(1).hp == expectHp[t]);
        }
        CHECK(b.CurrentWeather() == Weather::None);
        CHECK(rng.Empty());
    }
    // Sonda damp_rock_drizzle: Damp Rock + Drizzle (8 turnos): Dragonite recibe 15 T1..T8 y 10 en T9
    {
        ScriptedRng rng({0, 23, 15, 0, 23, 15, 0, 23, 15, 0, 23, 15, 0, 23, 15, 0, 23, 15, 0, 23, 15, 0, 23, 15, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"splash"}), MonIt("dragonite", 50, "drizzle", "damprock", {"splash"})},
                 std::vector<BattlePokemon>{MonAb("blastoise", 50, "", {"watergun"})}, rng);
        b.Start();
        b.ChooseSwitch(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.CurrentWeather() == Weather::Rain && b.WeatherTurnsLeft() == 7);
        CHECK(b.Get(0).hp == 151);
        const int expectHp[8] = {136, 121, 106, 91, 76, 61, 46, 36};
        for (int t = 0; t < 8; ++t) {
            b.ChooseMove(0, 0);
            b.ChooseMove(1, 0);
            b.Step();
            CHECK(b.Get(0).hp == expectHp[t]);
        }
        CHECK(b.CurrentWeather() == Weather::None);
        CHECK(rng.Empty());
    }
    // Sonda icyrock_snowwarning: Icy Rock + Snow Warning (8 turnos): Blizzard acierta sin tirada T1..T8 y falla con raw 99 en T9
    {
        ScriptedRng rng({23, 15, 99, 23, 15, 99, 23, 15, 99, 23, 15, 99, 23, 15, 99,
                         23, 15, 99, 23, 15, 99, 99});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"splash"}), MonIt("blissey", 50, "snowwarning", "icyrock", {"splash"})},
                 std::vector<BattlePokemon>{MonAb("blastoise", 50, "", {"blizzard"}), MonAb("mew", 50, "", {"blizzard"})}, rng);
        b.Start();
        b.ChooseSwitch(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.CurrentWeather() == Weather::Snow && b.WeatherTurnsLeft() == 7);
        CHECK(b.Get(0).hp == 302);
        for (int t = 0; t < 4; ++t) { // T2..T5
            b.ChooseMove(0, 0);
            b.ChooseMove(1, 0);
            b.Step();
        }
        CHECK(b.Get(0).hp == 190 && b.WeatherTurnsLeft() == 3);
        b.ChooseMove(0, 0);
        b.ChooseSwitch(1, 1); // T6: Blastoise sale, entra Mew
        b.Step();
        CHECK(b.Get(1).speciesId == "mew" && b.Get(1).hp == 175 && b.Get(0).hp == 190);
        for (int t = 0; t < 2; ++t) { // T7, T8
            b.ChooseMove(0, 0);
            b.ChooseMove(1, 0);
            b.Step();
        }
        CHECK(b.Get(0).hp == 124);
        CHECK(b.CurrentWeather() == Weather::None);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0); // T9: sin nieve, Blizzard 70% con raw 99 falla
        b.Step();
        CHECK(b.Get(0).hp == 124 && b.FindEvent(EventType::Miss) != nullptr);
        CHECK(rng.Empty());
    }
    // Sonda smoothrock_sandstream: Smooth Rock + Sand Stream (8 turnos): Mew 221..137 (7 ticks) y en T8/T9 ya no hay arena
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"splash"}), MonIt("rhydon", 50, "sandstream", "smoothrock", {"splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseSwitch(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.CurrentWeather() == Weather::Sand && b.WeatherTurnsLeft() == 7);
        CHECK(b.Get(1).hp == 221);
        const int expectHp[8] = {207, 193, 179, 165, 151, 137, 137, 137};
        for (int t = 0; t < 8; ++t) {
            b.ChooseMove(0, 0);
            b.ChooseMove(1, 0);
            b.Step();
            CHECK(b.Get(1).hp == expectHp[t]);
            CHECK(b.Get(0).hp == 180);
        }
        CHECK(b.CurrentWeather() == Weather::None);
        CHECK(rng.Empty());
    }
}

TEST(hazards_entry_and_layers) {
    CcData& d = D();
    // Sonda hazards_all_switch: las 4 trampas (1 capa); Blastoise 135(SR)->116(Spikes)->psn(TSpikes) y Vel -1 (Web), residual 97;
    // Pidgeot (Volador) solo recibe SR x2: 119/158
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"stealthrock", "spikes", "toxicspikes", "stickyweb"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"}), MonAb("blastoise", 50, "", {"splash"}), MonAb("pidgeot", 50, "", {"splash"})}, rng);
        b.Start();
        const int moves[4] = {0, 1, 2, 3};
        for (int t = 0; t < 4; ++t) {
            b.ChooseMove(0, moves[t]);
            b.ChooseMove(1, 0);
            b.Step();
        }
        CHECK(b.SideLayers(1, "stealthrock") == 1 && b.SideLayers(1, "spikes") == 1);
        CHECK(b.SideLayers(1, "toxicspikes") == 1 && b.SideLayers(1, "stickyweb") == 1);
        CHECK(b.SideLayers(0, "stealthrock") == 0);
        b.ChooseMove(0, 0); // Stealth Rock repetido: falla
        b.ChooseSwitch(1, 1);
        b.Step();
        CHECK(b.Get(1).speciesId == "blastoise" && b.Get(1).hp == 97);
        CHECK(b.Get(1).status == Status::Poison && b.Get(1).boosts[StatSpe] == -1);
        b.ChooseMove(0, 0);
        b.ChooseSwitch(1, 2);
        b.Step();
        CHECK(b.Get(1).speciesId == "pidgeot" && b.Get(1).hp == 119);
        CHECK(b.Get(1).status == Status::None && b.Get(1).boosts[StatSpe] == 0);
        CHECK(rng.Empty());
    }
    // Sonda spikes_toxicspikes_max: Spikes 3 capas (4a falla) y TSpikes 2 capas (3a falla);
    // Blastoise 154->116 (38 de Spikes 6/24) + tox + residual 9 -> 107; Pidgeot 158 ileso
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"spikes", "toxicspikes", "splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"}), MonAb("blastoise", 50, "", {"splash"}), MonAb("pidgeot", 50, "", {"splash"})}, rng);
        b.Start();
        for (int t = 0; t < 3; ++t) {
            b.ChooseMove(0, 0);
            b.ChooseMove(1, 0);
            b.Step();
        }
        CHECK(b.SideLayers(1, "spikes") == 3);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.SideLayers(1, "spikes") == 3 && b.FindEvent(EventType::Failed) != nullptr);
        for (int t = 0; t < 2; ++t) {
            b.ChooseMove(0, 1);
            b.ChooseMove(1, 0);
            b.Step();
        }
        CHECK(b.SideLayers(1, "toxicspikes") == 2);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.SideLayers(1, "toxicspikes") == 2);
        b.ChooseMove(0, 2);
        b.ChooseSwitch(1, 1);
        b.Step();
        CHECK(b.Get(1).speciesId == "blastoise" && b.Get(1).hp == 107 && b.Get(1).status == Status::BadlyPoisoned);
        CHECK(b.Get(1).statusCounter == 2); // Showdown incrementa la etapa del toxico tras el residual
        b.ChooseMove(0, 2);
        b.ChooseSwitch(1, 2);
        b.Step();
        CHECK(b.Get(1).speciesId == "pidgeot" && b.Get(1).hp == 158 && b.Get(1).status == Status::None);
        CHECK(rng.Empty());
    }
    // Sonda toxicspikes_interactions: Gengar (Veneno) absorbe; Registeel (Acero) ignora; Pidgeot (Volador) y
    // Mew (Levitate) no se ven afectados; Snorlax (Normal) se envenena con la capa que queda
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"toxicspikes", "spikes", "splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"}), MonAb("gengar", 50, "", {"splash"}), MonAb("registeel", 50, "", {"splash"}),
                                            MonAb("pidgeot", 50, "", {"splash"}), MonAb("mew", 50, "levitate", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.SideLayers(1, "toxicspikes") == 1 && b.SideLayers(1, "spikes") == 1);
        b.ChooseMove(0, 2);
        b.ChooseSwitch(1, 1); // T3: Gengar absorbe Toxic Spikes y recibe Spikes (135->119)
        b.Step();
        CHECK(b.Get(1).speciesId == "gengar" && b.Get(1).hp == 119 && b.Get(1).status == Status::None);
        CHECK(b.SideLayers(1, "toxicspikes") == 0 && b.SideLayers(1, "spikes") == 1);
        b.ChooseMove(0, 0);
        b.ChooseSwitch(1, 2); // T4: Registeel ignora TSpikes (1 capa) y recibe Spikes (155->136)
        b.Step();
        CHECK(b.Get(1).speciesId == "registeel" && b.Get(1).hp == 136 && b.Get(1).status == Status::None);
        CHECK(b.SideLayers(1, "toxicspikes") == 1);
        b.ChooseMove(0, 2);
        b.ChooseSwitch(1, 3); // T5: Pidgeot (Volador) ileso
        b.Step();
        CHECK(b.Get(1).speciesId == "pidgeot" && b.Get(1).hp == 158 && b.Get(1).status == Status::None);
        b.ChooseMove(0, 2);
        b.ChooseSwitch(1, 4); // T6: Mew con Levitate no es volador: SR/Spikes/TSpikes no le afectan
        b.Step();
        CHECK(b.Get(1).speciesId == "mew" && b.Get(1).hp == 175 && b.Get(1).status == Status::None);
        b.ChooseMove(0, 2);
        b.ChooseSwitch(1, 0); // T7: Snorlax (Normal) -> Spikes 29 (235->206) y toxico de 1 capa (residual 29 -> 177)
        b.Step();
        CHECK(b.Get(1).speciesId == "snorlax" && b.Get(1).hp == 177 && b.Get(1).status == Status::Poison);
        CHECK(rng.Empty());
    }
    // Sonda stealthrock_types: Charizard 4x (153->77), Blastoise neutro (154->135), Rhydon 0.5x (180->169), Snorlax neutro (235->206)
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"stealthrock", "splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"}), MonAb("charizard", 50, "", {"splash"}),
                                            MonAb("blastoise", 50, "", {"splash"}), MonAb("rhydon", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseSwitch(1, 1);
        b.Step();
        CHECK(b.Get(1).speciesId == "charizard" && b.Get(1).hp == 77);
        b.ChooseMove(0, 1);
        b.ChooseSwitch(1, 2);
        b.Step();
        CHECK(b.Get(1).speciesId == "blastoise" && b.Get(1).hp == 135);
        b.ChooseMove(0, 1);
        b.ChooseSwitch(1, 3);
        b.Step();
        CHECK(b.Get(1).speciesId == "rhydon" && b.Get(1).hp == 169);
        b.ChooseMove(0, 1);
        b.ChooseSwitch(1, 0);
        b.Step();
        CHECK(b.Get(1).speciesId == "snorlax" && b.Get(1).hp == 206);
        CHECK(rng.Empty());
    }
    // Sonda hazards_magicguard: Magic Guard bloquea SR/Spikes (235) pero Toxic Spikes envenena y Web baja Vel
    // (T1..T4 Mew vs Mew empatan a velocidad: Random(2) = 0 -> sin intercambio de orden)
    {
        ScriptedRng rng({0, 0, 0, 0});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"stealthrock", "spikes", "toxicspikes", "stickyweb"})},
                 std::vector<BattlePokemon>{MonAb("mew", 50, "", {"splash"}), MonAb("snorlax", 50, "magicguard", {"splash"})}, rng);
        b.Start();
        for (int t = 0; t < 4; ++t) {
            b.ChooseMove(0, t);
            b.ChooseMove(1, 0);
            b.Step();
        }
        b.ChooseMove(0, 0);
        b.ChooseSwitch(1, 1);
        b.Step();
        CHECK(b.Get(1).speciesId == "snorlax" && b.Get(1).hp == 235 && b.Get(1).status == Status::Poison);
        CHECK(b.Get(1).boosts[StatSpe] == -1);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // residual de veneno bloqueado por Magic Guard
        CHECK(b.Get(1).hp == 235);
        CHECK(rng.Empty());
    }
    // Sonda hazards_boots: Botas Ligeras ignora las 4 trampas (235, sin estado, sin Vel -1)
    // (T1..T4 Mew vs Mew empatan a velocidad: Random(2) = 0 -> sin intercambio)
    {
        ScriptedRng rng({0, 0, 0, 0});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"stealthrock", "spikes", "toxicspikes", "stickyweb"})},
                 std::vector<BattlePokemon>{MonAb("mew", 50, "", {"splash"}), MonIt("snorlax", 50, "", "heavydutyboots", {"splash"})}, rng);
        b.Start();
        for (int t = 0; t < 4; ++t) {
            b.ChooseMove(0, t);
            b.ChooseMove(1, 0);
            b.Step();
        }
        b.ChooseMove(0, 0);
        b.ChooseSwitch(1, 1);
        b.Step();
        CHECK(b.Get(1).speciesId == "snorlax" && b.Get(1).hp == 235 && b.Get(1).status == Status::None);
        CHECK(b.Get(1).boosts[StatSpe] == 0);
        CHECK(rng.Empty());
    }
    // Pantallas y otras sideCondition no modeladas (Reflect, Light Screen, Tailwind...): no-op con exito (no cuentan
    // como movimiento fallido para Stomping Tantrum/Temper Flare). Stomping Tantrum: 75 BP -> Snorlax 195 (40 de dano).
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"reflect", "stompingtantrum"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 195);
        CHECK(rng.Empty());
    }
    // Sonda stealthrock_twice_tantrum: Stealth Rock repetido falla y Stomping Tantrum del turno siguiente dobla (80)
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"stealthrock", "stompingtantrum"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.SideLayers(1, "stealthrock") == 1);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 155);
        CHECK(rng.Empty());
    }
}

TEST(hazards_defog_and_rapidspin) {
    CcData& d = D();
    // Sonda defog_clears: evasion -1 al rival, limpia las trampas de ambos lados; los cambios entran ilesos
    // (T1..T3 Mew vs Mew empatan a velocidad: Random(2) = 0 -> sin intercambio)
    {
        ScriptedRng rng({0, 0, 0});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"stealthrock", "spikes", "defog", "splash"}), MonAb("snorlax", 50, "", {"splash"})},
                 std::vector<BattlePokemon>{MonAb("mew", 50, "", {"stealthrock", "spikes", "splash"}), MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.SideLayers(0, "stealthrock") == 1 && b.SideLayers(1, "stealthrock") == 1);
        CHECK(b.SideLayers(0, "spikes") == 1 && b.SideLayers(1, "spikes") == 1);
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 2);
        b.Step();
        CHECK(b.Get(1).boosts[StatEvasion] == -1);
        CHECK(b.SideLayers(0, "stealthrock") == 0 && b.SideLayers(1, "stealthrock") == 0);
        CHECK(b.SideLayers(0, "spikes") == 0 && b.SideLayers(1, "spikes") == 0);
        // Orden de limpieza: lado rival (spikes, stealthrock) y luego propio (spikes, stealthrock)
        std::vector<std::string> removed;
        for (const Event& e : b.Events()) {
            if (e.type == EventType::SideCondition && e.value == 0) removed.push_back(std::to_string(e.side) + ":" + e.text);
        }
        CHECK(removed.size() == 4);
        if (removed.size() == 4) {
            CHECK(removed[0] == "1:spikes" && removed[1] == "1:stealthrock" && removed[2] == "0:spikes" && removed[3] == "0:stealthrock");
        }
        b.ChooseMove(0, 3);
        b.ChooseSwitch(1, 1);
        b.Step();
        CHECK(b.Get(1).speciesId == "snorlax" && b.Get(1).hp == 235);
        b.ChooseSwitch(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).speciesId == "snorlax" && b.Get(0).hp == 235);
        CHECK(rng.Empty());
    }
    // Sonda defog_six_then_fail_tantrum: 6 Defog bajan evasion a -6; el 7o falla y Stomping Tantrum del turno siguiente dobla (80)
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"defog", "stompingtantrum"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        for (int t = 0; t < 6; ++t) {
            b.ChooseMove(0, 0);
            b.ChooseMove(1, 0);
            b.Step();
            CHECK(b.Get(1).boosts[StatEvasion] == -(t + 1));
        }
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).boosts[StatEvasion] == -6);
        CHECK(b.FindEvent(EventType::Failed) != nullptr);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 155);
        CHECK(rng.Empty());
    }
    // Sonda rapidspin_clears: Rapid Spin (50, +1 Vel propio, raw 0 en el secundario) deja a Mew 144 y limpia las trampas del usuario; Mew entra a 175
    {
        ScriptedRng rng({0, 23, 15, 0});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"rapidspin", "splash"}), MonAb("mew", 50, "", {"splash"})},
                 std::vector<BattlePokemon>{MonAb("mew", 50, "", {"stealthrock", "spikes", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.SideLayers(0, "stealthrock") == 1 && b.SideLayers(0, "spikes") == 1);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 2);
        b.Step();
        CHECK(b.Get(1).hp == 144);
        CHECK(b.Get(0).boosts[StatSpe] == 1);
        CHECK(b.SideLayers(0, "stealthrock") == 0 && b.SideLayers(0, "spikes") == 0);
        // Orden: boost de Velocidad antes que la limpieza de trampas (spikes y luego stealthrock)
        std::vector<std::string> seq;
        for (const Event& e : b.Events()) {
            if (e.type == EventType::Boost && e.stat == "spe") seq.push_back("boost");
            if (e.type == EventType::SideCondition && e.value == 0) seq.push_back(e.text);
        }
        CHECK(seq.size() == 3 && seq[0] == "boost" && seq[1] == "spikes" && seq[2] == "stealthrock");
        b.ChooseSwitch(0, 1);
        b.ChooseMove(1, 2);
        b.Step();
        CHECK(b.Get(0).speciesId == "mew" && b.Get(0).hp == 175);
        CHECK(rng.Empty());
    }
    // Sonda rapidspin_ko_clears: Rapid Spin debilita a Mew L5 y aun asi limpia las trampas; tras reemplazo Mew entra ileso
    {
        ScriptedRng rng({0, 23, 15, 0});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"rapidspin", "splash"}), MonAb("mew", 50, "", {"splash"})},
                 std::vector<BattlePokemon>{MonAb("mew", 5, "", {"stealthrock", "spikes", "splash"}), MonAb("blastoise", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 2);
        b.Step();
        CHECK(b.Get(1).hp == 0 && b.Get(1).fainted && b.Winner() == -1);
        CHECK(b.NeedsReplacement(1));
        CHECK(b.SideLayers(0, "stealthrock") == 0 && b.SideLayers(0, "spikes") == 0);
        CHECK(b.Get(0).boosts[StatSpe] == 1);
        b.ChooseSwitch(1, 1);
        b.Step();
        CHECK(b.Get(1).speciesId == "blastoise" && b.Get(1).hp == 154);
        b.ChooseSwitch(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).speciesId == "mew" && b.Get(0).hp == 175);
        CHECK(rng.Empty());
    }
    // Sonda rapidspin_ghost: contra Fantasma (inmune a Normal) falla sin tiradas, no hay boost ni limpieza y Mew entra con SR (154)
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"rapidspin", "splash"}), MonAb("mew", 50, "", {"splash"})},
                 std::vector<BattlePokemon>{MonAb("gengar", 50, "", {"stealthrock", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).hp == 135 && b.Get(0).boosts[StatSpe] == 0 && b.SideLayers(0, "stealthrock") == 1);
        CHECK(b.FindEvent(EventType::Failed) != nullptr);
        b.ChooseSwitch(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(0).speciesId == "mew" && b.Get(0).hp == 154);
        CHECK(rng.Empty());
    }
}

// Regresiones de la revisiÃ³n fresca M1i
TEST(m1i_review_regressions) {
    CcData& d = D();
    // 1) Clima + objeto en SpD: el clima hace modify inmediato y el objeto (Eviolite/Chaleco) se aplica despues.
    // Sonda sand_eviolite_spdef: Snipe Shot de Starmie a Rhydon con Mineral Evolucion en arena -> 180 -> 24 (156).
    {
        BattlePokemon starmie = MonAb("starmie", 50, "", {"snipeshot"});
        BattlePokemon rhyEv = MonIt("rhydon", 50, "", "eviolite", {"splash"});
        BattlePokemon rhy = MonAb("rhydon", 50, "", {"splash"});
        InitBattlePokemon(d, starmie);
        InitBattlePokemon(d, rhyEv);
        InitBattlePokemon(d, rhy);
        CHECK(CalcDamage(d, starmie, rhyEv, d.Move("snipeshot"), false, 15, -1, Weather::Sand) == 156);
        CHECK(CalcDamage(d, starmie, rhyEv, d.Move("snipeshot"), false, 15) == 228);
        CHECK(CalcDamage(d, starmie, rhy, d.Move("snipeshot"), false, 15, -1, Weather::Sand) == 228);
    }
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("starmie", 50, "", {"sandstorm", "snipeshot"})},
                 std::vector<BattlePokemon>{MonIt("rhydon", 50, "", "eviolite", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 127 && b.Get(1).hp == 180);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 24 && b.Get(0).hp == 119);
        CHECK(rng.Empty());
    }
    // Sonda sand_assaultvest_spdef: mismo resultado con Chaleco Asalto (Rhydon usa Tackle para poder elegir movimiento)
    {
        ScriptedRng rng({0, 23, 15, 0, 23, 15, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("starmie", 50, "", {"sandstorm", "snipeshot"})},
                 std::vector<BattlePokemon>{MonIt("rhydon", 50, "", "assaultvest", {"tackle"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 105 && b.Get(1).hp == 180);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 24 && b.Get(0).hp == 75);
        CHECK(rng.Empty());
    }
    // 2) Sand Veil/Snow Cloak con multiaccuracy: golpes >1 usan move.accuracy con la tabla de etapas sin truncar y
    // ModifyAccuracy solo si el resultado es entero. Evasion +1: 67.5 -> raw 67 acierta, 68 falla (Snorlax 124 / 166).
    {
        ScriptedRng rng({0, 23, 15, 67, 23, 15, 67, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"sandstorm", "tripleaxel"})},
                 std::vector<BattlePokemon>{MonAb("mew", 50, "sandveil", {"doubleteam", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 221 && b.Get(1).hp == 175 && b.Get(1).boosts[StatEvasion] == 1);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).hp == 124 && b.Get(0).hp == 207);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({0, 23, 15, 68});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"sandstorm", "tripleaxel"})},
                 std::vector<BattlePokemon>{MonAb("mew", 50, "sandveil", {"doubleteam", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).hp == 166 && b.FindEvent(EventType::Miss) != nullptr);
        CHECK(rng.Empty());
    }
    // Evasion +2: 90/(5/3)=54 entero -> ModifyAccuracy 54 -> 43 (raw 42 acierta, 43 falla)
    {
        ScriptedRng rng({0, 23, 15, 42, 23, 15, 42, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"sandstorm", "tripleaxel", "splash"})},
                 std::vector<BattlePokemon>{MonAb("mew", 50, "sandveil", {"doubleteam", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 207 && b.Get(1).boosts[StatEvasion] == 2);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).hp == 124 && b.Get(0).hp == 193);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({0, 23, 15, 43});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"sandstorm", "tripleaxel", "splash"})},
                 std::vector<BattlePokemon>{MonAb("mew", 50, "sandveil", {"doubleteam", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).hp == 166 && b.FindEvent(EventType::Miss) != nullptr);
        CHECK(rng.Empty());
    }
    // Snow Cloak sin etapas: golpes >1 90 -> ModifyAccuracy 72 entero -> raw 71 acierta, 72 falla (124 / 166)
    {
        ScriptedRng rng({0, 23, 15, 71, 23, 15, 71, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"snowscape", "tripleaxel"})},
                 std::vector<BattlePokemon>{MonAb("mew", 50, "snowcloak", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 124 && b.Get(0).hp == 235);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({0, 23, 15, 72});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"snowscape", "tripleaxel"})},
                 std::vector<BattlePokemon>{MonAb("mew", 50, "snowcloak", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 166 && b.FindEvent(EventType::Miss) != nullptr);
        CHECK(rng.Empty());
    }
    // 3) Baya Zidra = Update de Showdown: no salta entre trampas. Volcarona 110/160 con SR (80) + Spikes 3 (40) entra y cae sin baya.
    {
        ScriptedRng rng({0});
        Battle b(d, std::vector<BattlePokemon>{MonAb("jolteon", 50, "", {"seismictoss", "stealthrock", "spikes", "splash"})},
                 std::vector<BattlePokemon>{MonIt("volcarona", 50, "", "sitrusberry", {"splash"}), MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 110);
        for (int t = 0; t < 4; ++t) { // T2 SR, T3-T5 Spikes x3
            b.ChooseMove(0, t == 0 ? 1 : 2);
            b.ChooseMove(1, 0);
            b.Step();
        }
        CHECK(b.SideLayers(1, "stealthrock") == 1 && b.SideLayers(1, "spikes") == 3);
        b.ChooseMove(0, 3);
        b.ChooseSwitch(1, 1); // T6 entra Snorlax: SR 29 + Spikes 58 -> 148
        b.Step();
        CHECK(b.Get(1).speciesId == "snorlax" && b.Get(1).hp == 148);
        b.ChooseMove(0, 3);
        b.ChooseSwitch(1, 0); // T7 vuelve Volcarona: SR 80 (30) + Spikes 40 -> 0; sin comer baya
        b.Step();
        CHECK(b.Get(1).speciesId == "volcarona" && b.Get(1).hp == 0 && b.Get(1).fainted);
        CHECK(b.TeamMember(1, 0).itemId == "sitrusberry");
        CHECK(b.Winner() == -1 && b.NeedsReplacement(1));
        CHECK(rng.Empty());
    }
    // Sonda sitrus_hazards_sr_only: con solo SR, Volcarona 110 -> 30 y el Update posterior come la Baya Zidra (+40 -> 70)
    {
        ScriptedRng rng({0});
        Battle b(d, std::vector<BattlePokemon>{MonAb("jolteon", 50, "", {"seismictoss", "stealthrock", "splash", "spikes"})},
                 std::vector<BattlePokemon>{MonIt("volcarona", 50, "", "sitrusberry", {"splash"}), MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 110);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 2);
        b.ChooseSwitch(1, 1);
        b.Step();
        CHECK(b.Get(1).speciesId == "snorlax" && b.Get(1).hp == 206);
        b.ChooseMove(0, 2);
        b.ChooseSwitch(1, 0);
        b.Step();
        CHECK(b.Get(1).speciesId == "volcarona" && b.Get(1).hp == 70 && b.Get(1).itemId.empty());
        CHECK(rng.Empty());
    }
    // 4) Reemplazo simultaneo con Sticky Web en el lado de p1 (sonda replacement_web_weather_order):
    // el orden de las habilidades usa la velocidad ANTES de las trampas (Rhydon 60 > Snorlax 50): Web (-1 Vel) -> Drizzle -> Drought. Gana sol.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("magikarp", 5, "", {"splash"}), MonAb("rhydon", 50, "drizzle", {"splash"})},
                 std::vector<BattlePokemon>{MonAb("mew", 5, "", {"stickyweb", "doubleedge"}), MonAb("snorlax", 50, "drought", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.SideLayers(0, "stickyweb") == 1);
        // T2: Mew L5 (16 Vel) usa Double-Edge (11 de dano, sin STAB) contra Magikarp (11 PS) y cae por retroceso (Mew a 1 PS)
        b.Mutable(0).hp = 11;
        b.Mutable(1).hp = 1;
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(0).fainted && b.Get(1).fainted && b.Winner() == -1);
        CHECK(b.NeedsReplacement(0) && b.NeedsReplacement(1));
        b.ChooseSwitch(0, 1);
        b.ChooseSwitch(1, 1);
        b.Step();
        CHECK(b.Get(0).speciesId == "rhydon" && b.Get(1).speciesId == "snorlax");
        CHECK(b.CurrentWeather() == Weather::Sun);
        CHECK(b.Get(0).boosts[StatSpe] == -1 && b.Get(1).boosts[StatSpe] == 0);
        int webAt = -1, rainAt = -1, sunAt = -1;
        for (int i = 0; i < static_cast<int>(b.Events().size()); ++i) {
            const Event& e = b.Events()[i];
            if (e.type == EventType::Boost && e.moveId == "stickyweb" && e.side == 0 && webAt < 0) webAt = i;
            if (e.type == EventType::Weather && e.text == "rain" && e.side == 0 && rainAt < 0) rainAt = i;
            if (e.type == EventType::Weather && e.text == "sun" && e.side == 1 && sunAt < 0) sunAt = i;
        }
        CHECK(webAt >= 0 && rainAt > webAt && sunAt > rainAt);
        CHECK(rng.Empty());
    }
    // 5) Minimo 1 en dano/curacion de clima con maxPS < 16 (nivel 1): arena quita 1 a Mew L1 (13) y Snorlax L1 (14)
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 1, "", {"sandstorm", "splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 1, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 12 && b.Get(1).hp == 13);
        const int expectMew[4] = {11, 10, 9, 9};
        const int expectSnor[4] = {12, 11, 10, 10};
        for (int t = 0; t < 4; ++t) {
            b.ChooseMove(0, 1);
            b.ChooseMove(1, 0);
            b.Step();
            CHECK(b.Get(0).hp == expectMew[t] && b.Get(1).hp == expectSnor[t]);
        }
        CHECK(rng.Empty());
    }
    // Sonda lowhp_raindish_min1: Rain Dish con maxPS 14 cura 1 (14/16 = 0 -> minimo 1): Tackle deja 12 y cura a 13
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 1, "", {"raindance", "tackle"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 1, "raindish", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.CurrentWeather() == Weather::Rain && b.Get(1).hp == 14);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 13);
        CHECK(rng.Empty());
    }
}

// ---- M1n: EXP/niveles/learnsets ----

TEST(progress_exp_tables) {
    struct Row {
        GrowthRate g;
        const char* id;
        int exp[11]; // niveles 1,2,5,10,15,25,36,50,68,98,100 (Bulbapedia Gen V+ / PokeAPI experience.csv)
    };
    const int keyLevels[11] = {1, 2, 5, 10, 15, 25, 36, 50, 68, 98, 100};
    const Row rows[6] = {
        {GrowthRate::Erratic, "erratic", {0, 15, 237, 1800, 5737, 23437, 59719, 125000, 257834, 583539, 600000}},
        {GrowthRate::Fast, "fast", {0, 6, 100, 800, 2700, 12500, 37324, 100000, 251545, 752953, 800000}},
        {GrowthRate::MediumFast, "mediumfast", {0, 8, 125, 1000, 3375, 15625, 46656, 125000, 314432, 941192, 1000000}},
        {GrowthRate::MediumSlow, "mediumslow", {0, 9, 135, 560, 2035, 11735, 40007, 117360, 314618, 995030, 1059860}},
        {GrowthRate::Slow, "slow", {0, 10, 156, 1250, 4218, 19531, 58320, 156250, 393040, 1176490, 1250000}},
        {GrowthRate::Fluctuating, "fluctuating", {0, 4, 65, 540, 1957, 12187, 46656, 142500, 415050, 1524731, 1640000}},
    };
    for (const Row& r : rows) {
        CHECK(std::string(GrowthRateId(r.g)) == r.id);
        CHECK(GrowthRateFromId(r.id) == r.g);
        for (int i = 0; i < 11; ++i) {
            const int got = ExpForLevel(r.g, keyLevels[i]);
            if (got != r.exp[i]) {
                std::printf("  ExpForLevel(%s, %d) = %d, esperado %d\n", r.id, keyLevels[i], got, r.exp[i]);
            }
            CHECK(got == r.exp[i]);
        }
    }
    bool threw = false;
    try {
        GrowthRateFromId("medium");
    } catch (const std::exception&) {
        threw = true;
    }
    CHECK(threw);
    threw = false;
    try {
        GrowthRateFromId("");
    } catch (const std::exception&) {
        threw = true;
    }
    CHECK(threw);
}

TEST(progress_level_for_exp_roundtrip) {
    const GrowthRate rates[6] = {GrowthRate::Erratic, GrowthRate::Fast, GrowthRate::MediumFast,
                                 GrowthRate::MediumSlow, GrowthRate::Slow, GrowthRate::Fluctuating};
    for (GrowthRate g : rates) {
        int prev = -1;
        for (int level = 1; level <= 100; ++level) {
            const int e = ExpForLevel(g, level);
            CHECK(e > prev); // estrictamente creciente
            CHECK(LevelForExp(g, e) == level); // ida y vuelta exacta
            if (level < 100) {
                const int next = ExpForLevel(g, level + 1);
                CHECK(ExpToNextLevel(g, level) == next - e);
                CHECK(LevelForExp(g, next - 1) == level); // umbral superior
                CHECK(LevelForExp(g, e + 1) == level);    // umbral inferior
            }
            prev = e;
        }
        CHECK(ExpForLevel(g, 1) == 0);
        CHECK(ExpToNextLevel(g, 100) == 0);
        CHECK(ExpToNextLevel(g, 150) == 0);
        CHECK(ExpToNextLevel(g, 0) == ExpToNextLevel(g, 1));
        CHECK(LevelForExp(g, -1) == 1);
        CHECK(LevelForExp(g, ExpForLevel(g, 100)) == 100);
        CHECK(LevelForExp(g, ExpForLevel(g, 100) + 123456) == 100);
        CHECK(ExpForLevel(g, 0) == 0);
        CHECK(ExpForLevel(g, -5) == 0);
        CHECK(ExpForLevel(g, 101) == ExpForLevel(g, 100));
    }
}

TEST(progress_exp_gain) {
    // Formula oficial Gen VII-IX (escalada): floor(b*L/5) * ((2L+10)/(L+Lp+10))^2.5 + 1,
    // redondeo mitad hacia abajo, sin x1.5 por entrenador ni reparto entre participantes.
    CHECK(ExpGain(64, 5, 5) == 65);       // mismo nivel: 64 + 1
    CHECK(ExpGain(64, 5, 10) == 38);      // ganador 5 niveles por encima
    CHECK(ExpGain(64, 50, 10) == 1982);   // ganador muy por debajo del rival
    CHECK(ExpGain(635, 50, 50) == 6351);  // Blissey L50 vs L50
    CHECK(ExpGain(635, 75, 50) == 14567); // ceil con redondeo mitad hacia abajo
    CHECK(ExpGain(267, 50, 50) == 2671);
    CHECK(ExpGain(112, 20, 15) == 584);
    CHECK(ExpGain(112, 20, 30) == 285);
    CHECK(ExpGain(340, 70, 70) == 4761);
    CHECK(ExpGain(64, 100, 1) == 6303);
    CHECK(ExpGain(1, 1, 100) == 1); // base 0 + 1
    CHECK(ExpGain(0, 50, 50) == 0);
    CHECK(ExpGain(-10, 50, 50) == 0);
    // Niveles fuera de rango se limitan a 1..100
    CHECK(ExpGain(64, 0, 0) == ExpGain(64, 1, 1));
    CHECK(ExpGain(64, 150, 50) == ExpGain(64, 100, 50));
    CHECK(ExpGain(64, 50, 150) == ExpGain(64, 50, 100));

    // Formula plana historica (alternativa): floor(b*L/7), /participantes, x1.5 entrenador.
    CHECK(ExpGainFlat(64, 5, 1, false) == 45);
    CHECK(ExpGainFlat(64, 5, 1, true) == 67);
    CHECK(ExpGainFlat(64, 5, 3, false) == 15);
    CHECK(ExpGainFlat(64, 5, 3, true) == 22);
    CHECK(ExpGainFlat(112, 20, 2, false) == 160);
    CHECK(ExpGainFlat(112, 20, 2, true) == 240);
    CHECK(ExpGainFlat(112, 20, 4, false) == 80);
    CHECK(ExpGainFlat(112, 20, 4, true) == 120);
    CHECK(ExpGainFlat(64, 1, 10, false) == 0); // sin minimo artificial al repartir
    CHECK(ExpGainFlat(64, 5, 0, false) == 45); // participantes < 1 -> 1
    CHECK(ExpGainFlat(64, 5, -3, true) == 67);
    CHECK(ExpGainFlat(0, 5, 1, true) == 0);
    CHECK(ExpGainFlat(64, 0, 1, false) == 9);
    CHECK(ExpGainFlat(64, 101, 1, false) == 914);
}

TEST(progress_species_growth_and_base_exp) {
    Json root = ParseJson(ReadTextFile(gDataDir + "/species.json"));
    CHECK(root.IsArray());
    CHECK(root.AsArray().size() == 1416);
    int counts[6] = {0, 0, 0, 0, 0, 0};
    int badGrowth = 0;
    int badExp = 0;
    std::map<std::string, std::pair<std::string, int>> got;
    for (const Json& o : root.AsArray()) {
        const std::string id = o.At("id").AsString();
        const Json* g = o.Find("growthRate");
        const Json* b = o.Find("baseExp");
        if (!g || !g->IsString()) {
            ++badGrowth;
            continue;
        }
        GrowthRate gr;
        try {
            gr = GrowthRateFromId(g->str);
        } catch (const std::exception&) {
            ++badGrowth;
            continue;
        }
        ++counts[static_cast<int>(gr)];
        if (!b || !b->IsNumber() || b->num <= 0 || static_cast<double>(b->AsInt()) != b->num) {
            ++badExp;
            continue;
        }
        got[id] = {g->str, b->AsInt()};
    }
    CHECK(badGrowth == 0);
    CHECK(badExp == 0);
    CHECK(counts[static_cast<int>(GrowthRate::Erratic)] == 35);
    CHECK(counts[static_cast<int>(GrowthRate::Fast)] == 76);
    CHECK(counts[static_cast<int>(GrowthRate::MediumFast)] == 572);
    CHECK(counts[static_cast<int>(GrowthRate::MediumSlow)] == 330);
    CHECK(counts[static_cast<int>(GrowthRate::Slow)] == 389);
    CHECK(counts[static_cast<int>(GrowthRate::Fluctuating)] == 14);

    // Valores Gen IX (Bulbapedia); p. ej. Charizard 267 (no 240), Blissey 635, Mewtwo 340.
    const std::pair<const char*, std::pair<const char*, int>> expect[] = {
        {"bulbasaur", {"mediumslow", 64}},
        {"charmander", {"mediumslow", 62}},
        {"charizard", {"mediumslow", 267}},
        {"venusaur", {"mediumslow", 263}},
        {"pikachu", {"mediumfast", 112}},
        {"blissey", {"fast", 635}},
        {"clefable", {"fast", 242}},
        {"snorlax", {"slow", 189}},
        {"mewtwo", {"slow", 340}},
        {"mew", {"mediumslow", 300}},
        {"magikarp", {"slow", 40}},
        {"dragapult", {"slow", 300}},
        {"sprigatito", {"mediumslow", 62}},
        {"eevee", {"mediumfast", 65}},
        {"charizardmegax", {"mediumslow", 317}},
        {"charizardgmax", {"mediumslow", 267}},
        {"clefablemega", {"fast", 242}},
        {"pikachupartner", {"mediumfast", 151}},
        {"pikachustarter", {"mediumfast", 86}},
        {"eeveestarter", {"mediumfast", 87}},
        {"venusaurmega", {"mediumslow", 313}},
    };
    for (const auto& e : expect) {
        auto it = got.find(e.first);
        if (it == got.end() || it->second.first != e.second.first || it->second.second != e.second.second) {
            std::printf("  species %s: growthRate/baseExp inesperado\n", e.first);
        }
        CHECK(it != got.end() && it->second.first == e.second.first && it->second.second == e.second.second);
    }
}

TEST(progress_learnsets) {
    LearnsetTable t = LearnsetTable::Load(gDataDir);
    CHECK(t.HasSpecies("pikachu"));
    CHECK(t.HasSpecies("bulbasaur"));
    CHECK(t.HasSpecies("charizardmegax"));
    CHECK(!t.HasSpecies("especiequenoexiste"));

    // Set completo (cualquier metodo/generacion); formas heredan de base/preevolucion.
    CHECK(t.CanLearn("pikachu", "thunderbolt"));
    CHECK(t.CanLearn("pikachu", "quickattack"));
    CHECK(!t.CanLearn("pikachu", "flamethrower"));
    CHECK(!t.CanLearn("pikachu", "noexiste"));
    CHECK(t.CanLearn("bulbasaur", "growl"));
    CHECK(t.CanLearn("bulbasaur", "solarbeam"));
    CHECK(!t.CanLearn("bulbasaur", "flamethrower"));
    CHECK(!t.CanLearn("especiequenoexiste", "tackle"));
    CHECK(t.CanLearn("charizardmegax", "flamethrower")); // forma sin learnset propio
    CHECK(t.CanLearn("metapod", "tackle"));             // preevolucion (Caterpie)
    CHECK(t.CanLearn("metapod", "stringshot"));
    CHECK(t.CanLearn("rotomheat", "thunderbolt"));      // cadena de forma (Rotom)
    CHECK(t.CanLearn("rotomheat", "overheat"));

    // Niveles por subida de nivel (Gen 9; 0 = movimiento de evolucion).
    CHECK(t.LearnLevel("bulbasaur", "growl") == 1);
    CHECK(t.LearnLevel("bulbasaur", "tackle") == 1);
    CHECK(t.LearnLevel("bulbasaur", "vinewhip") == 3);
    CHECK(t.LearnLevel("bulbasaur", "growth") == 6);
    CHECK(t.LearnLevel("bulbasaur", "leechseed") == 9);
    CHECK(t.LearnLevel("bulbasaur", "seedbomb") == 18);
    CHECK(t.LearnLevel("bulbasaur", "powerwhip") == 33);
    CHECK(t.LearnLevel("bulbasaur", "solarbeam") == 36);
    CHECK(t.LearnLevel("bulbasaur", "flamethrower") == -1);
    CHECK(t.LearnLevel("bulbasaur", "noexiste") == -1);
    CHECK(t.LearnLevel("charmander", "ember") == 4);
    CHECK(t.LearnLevel("charmander", "flamethrower") == 24);
    CHECK(t.LearnLevel("charmander", "metalclaw") == -1); // codigo Gen 3 no cuenta en Gen 9
    CHECK(t.LearnLevel("charizard", "airslash") == 0);    // movimiento de evolucion (9L0)
    CHECK(t.LearnLevel("charizard", "flamethrower") == 30);
    CHECK(t.LearnLevel("charizardmegax", "airslash") == 0); // heredado de Charizard
    CHECK(t.LearnLevel("pikachu", "thunderbolt") == 36);
    CHECK(t.LearnLevel("pikachu", "agility") == 24); // Gen 9 (no 7L45)
    CHECK(t.LearnLevel("rotomheat", "discharge") == 50); // heredado de Rotom
    CHECK(t.LearnLevel("metapod", "harden") == 0);       // fallback Gen 8
    CHECK(t.LearnLevel("caterpie", "bugbite") == 9);
    CHECK(t.LearnLevel("especiequenoexiste", "tackle") == -1);

    CHECK((t.MovesLearnedAtLevel("bulbasaur", 1) == std::vector<std::string>{"growl", "tackle"}));
    CHECK((t.MovesLearnedAtLevel("bulbasaur", 18) == std::vector<std::string>{"seedbomb"}));
    CHECK((t.MovesLearnedAtLevel("bulbasaur", 0).empty()));
    CHECK((t.MovesLearnedAtLevel("charizard", 0) == std::vector<std::string>{"airslash"}));
    CHECK((t.MovesLearnedAtLevel("charizard", 1) == std::vector<std::string>{"dragonclaw", "ember", "growl", "heatwave", "scratch", "smokescreen"}));
    CHECK(t.MovesLearnedAtLevel("bulbasaur", 101).empty());
    CHECK(t.MovesLearnedAtLevel("especiequenoexiste", 1).empty());

    const std::vector<std::pair<int, std::string>> betweenExpected = {
        {1, "growl"}, {1, "tackle"}, {3, "vinewhip"}, {6, "growth"}, {9, "leechseed"}};
    CHECK((t.MovesLearnedBetween("bulbasaur", 1, 9) == betweenExpected));
    CHECK(t.MovesLearnedBetween("bulbasaur", 10, 1).empty());
    CHECK(t.MovesLearnedBetween("especiequenoexiste", 1, 100).empty());
    const auto withZero = t.MovesLearnedBetween("charizard", 0, 1);
    CHECK(withZero.size() == 7);
    CHECK(!withZero.empty() && withZero.front() == std::make_pair(0, std::string("airslash")));
    CHECK((t.MovesLearnedBetween("bulbasaur", 0, 0).empty()));
}

// ---------------------------------------------------------------- M1j: terreno, pantallas y Chilly Reception

TEST(m1j_terrain_durations_and_setters) {
    CcData& d = D();
    // Datos M1j: terrain, selfSwitch y breaksScreens
    CHECK(d.Move("electricterrain").terrain == "electricterrain" && d.Move("grassyterrain").terrain == "grassyterrain");
    CHECK(d.Move("psychicterrain").terrain == "psychicterrain" && d.Move("mistyterrain").terrain == "mistyterrain");
    CHECK(d.Move("chillyreception").selfSwitch && d.Move("chillyreception").weather == "snowscape");
    CHECK(d.Move("brickbreak").breaksScreens && d.Move("psychicfangs").breaksScreens && d.Move("ragingbull").breaksScreens);
    CHECK(!d.Move("tackle").breaksScreens && !d.Move("uturn").breaksScreens);
    CHECK(d.Move("uturn").selfSwitch && d.Move("voltswitch").selfSwitch && !d.Move("tackle").selfSwitch);

    // Sonda m1j_terrain_same_fail_tantrum: EV dura 5 (termina en T5); repetir falla; Stomping Tantrum siguiente dobla -> 155
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"electricterrain", "stompingtantrum", "splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        CHECK(b.CurrentTerrain() == Terrain::None && b.TerrainTurnsLeft() == 0);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.CurrentTerrain() == Terrain::Electric && b.TerrainTurnsLeft() == 4);
        const Event* te = b.FindEvent(EventType::Terrain);
        CHECK(te && te->text == "electric" && te->value == 5 && te->side == 0 && te->moveId == "electricterrain");
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.CurrentTerrain() == Terrain::Electric && b.TerrainTurnsLeft() == 3);
        CHECK(b.FindEvent(EventType::Failed) != nullptr);
        CHECK(b.Get(1).hp == 235);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 155);
        CHECK(rng.Empty());
    }
    // Sonda m1j_terrain_overwrite_expire: EV T1, Grassy T3 lo sustituye y reinicia (termina en T7)
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"electricterrain", "grassyterrain", "splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // T1
        CHECK(b.CurrentTerrain() == Terrain::Electric && b.TerrainTurnsLeft() == 4);
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 0);
        b.Step(); // T2
        CHECK(b.CurrentTerrain() == Terrain::Electric && b.TerrainTurnsLeft() == 3);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // T3
        CHECK(b.CurrentTerrain() == Terrain::Grassy && b.TerrainTurnsLeft() == 4);
        const int expectTurns[5] = {3, 2, 1, 0, 0};
        for (int t = 0; t < 5; ++t) { // T4..T8
            b.ChooseMove(0, 2);
            b.ChooseMove(1, 0);
            b.Step();
            if (t < 3) {
                CHECK(b.CurrentTerrain() == Terrain::Grassy && b.TerrainTurnsLeft() == expectTurns[t]);
            } else if (t == 3) { // T7: termina el residual
                CHECK(b.CurrentTerrain() == Terrain::None && b.TerrainTurnsLeft() == 0);
                const Event* te = b.FindEvent(EventType::Terrain);
                CHECK(te && te->text == "none" && te->value == 0);
            } else {
                CHECK(b.CurrentTerrain() == Terrain::None);
            }
        }
        CHECK(rng.Empty());
    }
    // Sonda m1j_terrain_surge_leads_extender: lÃ­deres por velocidad (Blastoise 98 EV, Snorlax 50 Grassy+Extender):
    // gana Grassy y dura 8 turnos (termina en T8)
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonIt("snorlax", 50, "grassysurge", "terrainextender", {"splash"})},
                 std::vector<BattlePokemon>{MonAb("blastoise", 50, "electricsurge", {"splash"})}, rng);
        b.Start();
        CHECK(b.CurrentTerrain() == Terrain::Grassy && b.TerrainTurnsLeft() == 8);
        for (int t = 0; t < 8; ++t) { // T1..T8
            b.ChooseMove(0, 0);
            b.ChooseMove(1, 0);
            b.Step();
            if (t < 7) CHECK(b.CurrentTerrain() == Terrain::Grassy && b.TerrainTurnsLeft() == 7 - t);
            else CHECK(b.CurrentTerrain() == Terrain::None && b.TerrainTurnsLeft() == 0);
        }
        CHECK(rng.Empty());
    }
    // Sonda m1j_terrain_surge_same_no_reset: Electric Surge con EV ya activo no reinicia (termina en T5)
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"electricterrain", "splash"}), MonAb("raichu", 50, "electricsurge", {"splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.CurrentTerrain() == Terrain::Electric && b.TerrainTurnsLeft() == 4);
        b.ChooseSwitch(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // T2: entrada de Raichu
        CHECK(b.Get(0).speciesId == "raichu");
        CHECK(b.CurrentTerrain() == Terrain::Electric && b.TerrainTurnsLeft() == 3);
        const int expectTurns[3] = {2, 1, 0};
        for (int t = 0; t < 3; ++t) { // T3..T5
            b.ChooseMove(0, 0); // Raichu solo tiene splash en la ranura 0
            b.ChooseMove(1, 0);
            b.Step();
            if (t < 2) CHECK(b.CurrentTerrain() == Terrain::Electric && b.TerrainTurnsLeft() == expectTurns[t]);
            else CHECK(b.CurrentTerrain() == Terrain::None && b.TerrainTurnsLeft() == 0);
        }
        CHECK(rng.Empty());
    }
    // Sonda m1j_terrain_extender_move: Terrain Extender en el movimiento -> 8 turnos (termina en T8)
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonIt("mew", 50, "", "terrainextender", {"electricterrain", "splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        const Event* te = b.FindEvent(EventType::Terrain);
        CHECK(te && te->value == 8);
        CHECK(b.CurrentTerrain() == Terrain::Electric && b.TerrainTurnsLeft() == 7);
        for (int t = 0; t < 6; ++t) { // T2..T7
            b.ChooseMove(0, 1);
            b.ChooseMove(1, 0);
            b.Step();
            CHECK(b.CurrentTerrain() == Terrain::Electric && b.TerrainTurnsLeft() == 6 - t);
        }
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // T8
        CHECK(b.CurrentTerrain() == Terrain::None && b.TerrainTurnsLeft() == 0);
        CHECK(b.Get(0).itemId == "terrainextender");
        CHECK(rng.Empty());
    }
}

TEST(m1j_terrain_field_effects) {
    CcData& d = D();
    // Sonda m1j_electric_terrain_sleep: Spore bloqueado a grounded sin tirada de duracion; Thunderbolt x1.3 (41 -> 194);
    // Pidgeot volador si duerme (Spore con duracion Random(2,5))
    {
        ScriptedRng rng({0, 0, 23, 15, 99, 0, 0});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"electricterrain", "spore", "thunderbolt", "splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"}), MonAb("pidgeot", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // T1
        CHECK(b.CurrentTerrain() == Terrain::Electric && b.TerrainTurnsLeft() == 4);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // T2 Spore bloqueado
        CHECK(b.Get(1).status == Status::None && b.FindEvent(EventType::Failed) != nullptr);
        CHECK(b.TerrainTurnsLeft() == 3);
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 0);
        b.Step(); // T3 Thunderbolt
        CHECK(b.Get(1).hp == 194 && b.Get(1).status == Status::None);
        CHECK(b.TerrainTurnsLeft() == 2);
        b.ChooseMove(0, 3);
        b.ChooseSwitch(1, 1);
        b.Step(); // T4 entra Pidgeot
        CHECK(b.Get(1).speciesId == "pidgeot" && b.Get(1).hp == 158 && b.TerrainTurnsLeft() == 1);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // T5 Spore a Pidgeot
        CHECK(b.Get(1).status == Status::Sleep && b.Get(1).statusCounter == 2);
        CHECK(b.CurrentTerrain() == Terrain::None);
        CHECK(rng.Empty());
    }
    // Sonda m1j_misty_terrain: Toxic/Confusion bloqueados a grounded sin RNG de duracion; Dragon Pulse x0.5 (16 -> 219);
    // Pidgeot volador recibe toxico (149) y Dragon Pulse normal (106 -> 88 tras toxico)
    {
        ScriptedRng rng({0, 0, 0, 23, 15, 0, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"mistyterrain", "toxic", "confuseray", "dragonpulse"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"}), MonAb("pidgeot", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // T1
        CHECK(b.CurrentTerrain() == Terrain::Misty && b.TerrainTurnsLeft() == 4);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // T2 Toxic bloqueado
        CHECK(b.Get(1).status == Status::None && b.FindEvent(EventType::Failed) != nullptr);
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 0);
        b.Step(); // T3 Confusion bloqueada
        CHECK(!b.Get(1).confused && b.FindEvent(EventType::Failed) != nullptr);
        b.ChooseMove(0, 3);
        b.ChooseMove(1, 0);
        b.Step(); // T4 Dragon Pulse
        CHECK(b.Get(1).hp == 219);
        b.ChooseMove(0, 1);
        b.ChooseSwitch(1, 1);
        b.Step(); // T5 Pidgeot entra y recibe Toxic
        CHECK(b.Get(1).speciesId == "pidgeot" && b.Get(1).status == Status::BadlyPoisoned && b.Get(1).hp == 149);
        CHECK(b.CurrentTerrain() == Terrain::None);
        b.ChooseMove(0, 3);
        b.ChooseMove(1, 0);
        b.Step(); // T6 Dragon Pulse a Pidgeot (sin halvar)
        CHECK(b.Get(1).hp == 88);
        CHECK(rng.Empty());
    }
    // Sonda m1j_psychic_terrain_priority: Fake Out/Quick Attack bloqueados sin tiradas; cuentan como fallo (Stomping 150 BP -> 62)
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "psychicsurge", {"splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"fakeout", "quickattack", "stompingtantrum", "splash"})}, rng);
        b.Start();
        CHECK(b.CurrentTerrain() == Terrain::Psychic && b.TerrainTurnsLeft() == 5);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // T1 Fake Out bloqueado
        CHECK(b.Get(0).hp == 175 && b.FindEvent(EventType::Failed) != nullptr && b.TerrainTurnsLeft() == 4);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step(); // T2 Quick Attack bloqueado
        CHECK(b.Get(0).hp == 175 && b.FindEvent(EventType::Failed) != nullptr && b.TerrainTurnsLeft() == 3);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 2);
        b.Step(); // T3 Stomping Tantrum dobla
        CHECK(b.Get(0).hp == 113);
        CHECK(rng.Empty());
    }
    // Sonda m1j_psychic_terrain_airborne: Pidgeot (121, volador) bloqueado contra Mew grounded; Mew grounded si golpea a Pidgeot
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "psychicsurge", {"quickattack", "splash"})},
                 std::vector<BattlePokemon>{MonAb("pidgeot", 50, "", {"quickattack", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 175 && b.Get(1).hp == 138);
        CHECK(b.FindEvent(EventType::Failed) != nullptr);
        CHECK(rng.Empty());
    }
    // Sonda m1j_psychic_terrain_boost: Psychic x1.3 BP con STAB (235 -> 174) y el terreno de Psychic Surge termina en T5
    {
        ScriptedRng rng({0, 23, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "psychicsurge", {"psychic", "splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 174 && b.Get(1).boosts[StatSpd] == 0);
        CHECK(b.TerrainTurnsLeft() == 4);
        for (int t = 0; t < 3; ++t) {
            b.ChooseMove(0, 1);
            b.ChooseMove(1, 0);
            b.Step();
            CHECK(b.TerrainTurnsLeft() == 3 - t);
        }
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.CurrentTerrain() == Terrain::None && b.TerrainTurnsLeft() == 0);
        CHECK(rng.Empty());
    }
    // Sonda m1j_grassy_heal_and_moves: EQ x0.5, Energy Ball x1.3, cura Grassy 1/16 antes de Restos (14+14) y en el ultimo turno (T5)
    {
        ScriptedRng rng({0, 23, 15, 0, 23, 15, 99, 0, 23, 15, 99, 0, 23, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"grassyterrain", "swordsdance", "earthquake", "energyball"})},
                 std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "leftovers", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // T1
        CHECK(b.CurrentTerrain() == Terrain::Grassy && b.TerrainTurnsLeft() == 4);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // T2
        CHECK(b.Get(0).boosts[StatAtk] == 2);
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 0);
        b.Step(); // T3 Earthquake
        CHECK(b.Get(1).hp == 209);
        {
            std::vector<std::pair<std::string, int>> heals;
            for (const Event& e : b.Events()) {
                if (e.type == EventType::Heal) heals.push_back({e.text, e.value});
            }
            CHECK(heals.size() == 2 && heals[0].first == "grassyterrain" && heals[0].second == 14);
            CHECK(heals.size() == 2 && heals[1].first == "leftovers" && heals[1].second == 14);
        }
        b.ChooseMove(0, 3);
        b.ChooseMove(1, 0);
        b.Step(); // T4 Energy Ball
        CHECK(b.Get(1).hp == 196);
        CHECK(b.Get(1).boosts[StatSpd] == 0);
        b.ChooseMove(0, 3);
        b.ChooseMove(1, 0);
        b.Step(); // T5 ultimo turno del terreno: aun cura
        CHECK(b.Get(1).hp == 183);
        CHECK(b.CurrentTerrain() == Terrain::None && b.TerrainTurnsLeft() == 0);
        {
            bool grassyHeal = false;
            for (const Event& e : b.Events()) {
                if (e.type == EventType::Heal && e.text == "grassyterrain" && e.value == 14) grassyHeal = true;
            }
            CHECK(grassyHeal);
            const Event* te = b.FindEvent(EventType::Terrain);
            CHECK(te && te->text == "none");
        }
        b.ChooseMove(0, 3);
        b.ChooseMove(1, 0);
        b.Step(); // T6 sin terreno: solo Restos
        CHECK(b.Get(1).hp == 165);
        CHECK(rng.Empty());
    }
    // Sonda m1j_grassy_lowhp_min1: maxPS 14, Tackle 14->12 y curacion minima 1 -> 13
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 1, "", {"grassyterrain", "tackle"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 1, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 13);
        bool healedOne = false;
        for (const Event& e : b.Events()) {
            if (e.type == EventType::Heal && e.text == "grassyterrain" && e.value == 1) healedOne = true;
        }
        CHECK(healedOne);
        CHECK(rng.Empty());
    }
    // Sonda m1j_grassy_grounded_only: Pidgeot (volador) no recibe la curacion de Grassy Terrain
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"grassyterrain", "tackle"})},
                 std::vector<BattlePokemon>{MonAb("pidgeot", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.CurrentTerrain() == Terrain::Grassy);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 138);
        bool anyGrassyHeal = false;
        for (const Event& e : b.Events()) {
            if (e.type == EventType::Heal && e.text == "grassyterrain") anyGrassyHeal = true;
        }
        CHECK(!anyGrassyHeal);
        CHECK(rng.Empty());
    }
}

TEST(m1j_seeds_and_terrain_items) {
    CcData& d = D();
    // Sonda m1j_seeds_terrain_change: semillas al cambiar el terreno (TerrainChange) para ambos activos (def +1, consumidas);
    // Pidgeot volador con Electric Seed no la gasta en Grassy y si al poner Electric Terrain (sin requisito grounded)
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonIt("mew", 50, "", "electricseed", {"electricterrain", "splash"})},
                 std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "grassyseed", {"grassyterrain", "splash"}),
                                            MonIt("pidgeot", 50, "", "electricseed", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // T1
        CHECK(b.CurrentTerrain() == Terrain::Grassy);
        CHECK(b.Get(0).boosts[StatDef] == 1 && b.Get(0).itemId.empty());
        CHECK(b.Get(1).boosts[StatDef] == 1 && b.Get(1).itemId.empty());
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // T2 Grassy repetido falla
        CHECK(b.FindEvent(EventType::Failed) != nullptr);
        CHECK(b.TerrainTurnsLeft() == 3);
        b.ChooseMove(0, 0);
        b.ChooseSwitch(1, 1);
        b.Step(); // T3 entra Pidgeot; Mew pone Electric Terrain y Pidgeot consume Electric Seed
        CHECK(b.Get(1).speciesId == "pidgeot");
        CHECK(b.CurrentTerrain() == Terrain::Electric && b.TerrainTurnsLeft() == 4);
        CHECK(b.Get(1).boosts[StatDef] == 1 && b.Get(1).itemId.empty());
        CHECK(rng.Empty());
    }
    // Sonda m1j_seed_entry_and_surge: Raichu (Surge) y Pidgeot @Electric Seed cambian; Electric Surge activa el terreno,
    // Pidgeot pisa Stealth Rock (158->119) y despues consume la semilla (def +1)
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"stealthrock", "splash"}), MonAb("raichu", 50, "electricsurge", {"splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"}), MonIt("pidgeot", 50, "", "electricseed", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.SideLayers(1, "stealthrock") == 1);
        b.ChooseSwitch(0, 1);
        b.ChooseSwitch(1, 1);
        b.Step();
        CHECK(b.Get(0).speciesId == "raichu" && b.Get(1).speciesId == "pidgeot");
        CHECK(b.CurrentTerrain() == Terrain::Electric);
        CHECK(b.Get(1).hp == 119 && b.Get(1).boosts[StatDef] == 1 && b.Get(1).itemId.empty());
        CHECK(rng.Empty());
    }
    // Sonda m1j_seed_max_boost: Def +6, la semilla se consume igualmente y la etapa no cambia
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"electricterrain", "splash"})},
                 std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "electricseed", {"irondefense", "splash"})}, rng);
        b.Start();
        for (int t = 0; t < 3; ++t) {
            b.ChooseMove(0, 1);
            b.ChooseMove(1, 0);
            b.Step();
        }
        CHECK(b.Get(1).boosts[StatDef] == 6 && b.Get(1).itemId == "electricseed");
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).boosts[StatDef] == 6 && b.Get(1).itemId.empty());
        CHECK(b.FindEvent(EventType::BoostFailed) != nullptr);
        CHECK(rng.Empty());
    }
}

TEST(m1j_terrain_dependent_moves) {
    CcData& d = D();
    auto ones = [](int n) { // n tiradas de ataque que aciertan sin critico con roll 15
        std::vector<int> v;
        for (int i = 0; i < n; ++i) { v.push_back(0); v.push_back(23); v.push_back(15); }
        return v;
    };
    // Sonda m1j_rising_voltage: 25 de dano sin terreno (210); x2 BP + x1.3 vs grounded (147); vs Pidgeot volador (66)
    {
        ScriptedRng rng(ones(3));
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"electricterrain", "risingvoltage", "splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"}), MonAb("pidgeot", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 210);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 147);
        b.ChooseMove(0, 1);
        b.ChooseSwitch(1, 1);
        b.Step();
        CHECK(b.Get(1).speciesId == "pidgeot" && b.Get(1).hp == 66);
        CHECK(rng.Empty());
    }
    // Sonda m1j_expanding_force: 42 en T1 (193); con Psychic Terrain x1.3 x1.5 (111)
    {
        ScriptedRng rng(ones(2));
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"psychicterrain", "expandingforce", "splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 193);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 111);
        CHECK(rng.Empty());
    }
    // Sonda m1j_terrain_pulse: Normal 50 (217); Electrico 100 x1.3 (172); Herboso 100 x1.3 (155)
    {
        ScriptedRng rng(ones(3));
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"terrainpulse", "electricterrain", "grassyterrain", "splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 217);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 172);
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 186); // curacion de Grassy Terrain
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 155);
        CHECK(rng.Empty());
    }
    // Sonda m1j_terrain_pulse_psymist: Psiquico 100 x1.3 + STAB (168); Hada 100 sin boost (133)
    {
        ScriptedRng rng(ones(2));
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"terrainpulse", "psychicterrain", "mistyterrain", "splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 168);
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 133);
        CHECK(rng.Empty());
    }
    // Sonda m1j_terrain_pulse_flying: Pidgeot volador no dobla BP ni cambia tipo (Mew 153)
    {
        ScriptedRng rng(ones(1));
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"electricterrain", "splash"})},
                 std::vector<BattlePokemon>{MonAb("pidgeot", 50, "", {"terrainpulse", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 153);
        CHECK(rng.Empty());
    }
    // Sonda m1j_terrain_flying_attacker: Pidgeot volador con Thunderbolt no recibe x1.3 (Mew 149)
    {
        ScriptedRng rng({0, 23, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"electricterrain", "splash"})},
                 std::vector<BattlePokemon>{MonAb("pidgeot", 50, "", {"thunderbolt", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 149);
        CHECK(rng.Empty());
    }
    // Sondas m1j_misty_explosion / _no_terrain: x1.5 en Misty Terrain (Snorlax 183) y 100 BP sin terreno (200).
    // selfdestruct: always debilita al usuario (M1l-d): Mew cae y gana p2.
    {
        ScriptedRng rng(ones(1));
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"mistyterrain", "mistyexplosion"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 183);
        CHECK(b.Get(0).fainted);
        CHECK(b.Winner() == 1);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng(ones(1));
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"mistyexplosion"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 200);
        CHECK(b.Get(0).fainted);
        CHECK(b.Winner() == 1);
        CHECK(rng.Empty());
    }
    // Sonda m1j_grassy_glide_priority: sin terreno Blastoise (98) antes que Snorlax (50); con Grassy, Grassy Glide (+1) primero
    {
        ScriptedRng rng({0, 23, 15, 0, 23, 15, 0, 23, 15, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("blastoise", 50, "", {"grassyterrain", "tackle", "splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"grassyglide", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // T1
        CHECK(b.Get(1).hp == 216 && b.Get(0).hp == 108);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step(); // T2 Grassy Terrain: cura 9 y 14
        CHECK(b.CurrentTerrain() == Terrain::Grassy);
        CHECK(b.Get(0).hp == 117 && b.Get(1).hp == 230);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // T3
        CHECK(b.Get(0).hp == 66 && b.Get(1).hp == 225);
        {
            std::vector<std::string> moves;
            for (const Event& e : b.Events()) {
                if (e.type == EventType::MoveUsed) moves.push_back(e.moveId);
            }
            CHECK(moves.size() == 2 && moves[0] == "grassyglide" && moves[1] == "tackle");
        }
        CHECK(rng.Empty());
    }
    // Sonda m1j_grassy_glide_flying: Pidgey volador (81) no gana prioridad: Mew Tackle va antes; Mew cura 10 (173)
    {
        ScriptedRng rng({0, 23, 15, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"grassyterrain", "tackle", "splash"})},
                 std::vector<BattlePokemon>{MonAb("pidgey", 50, "", {"grassyglide", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 84 && b.Get(0).hp == 173);
        {
            std::vector<std::string> moves;
            for (const Event& e : b.Events()) {
                if (e.type == EventType::MoveUsed) moves.push_back(e.moveId);
            }
            CHECK(moves.size() == 2 && moves[0] == "tackle" && moves[1] == "grassyglide");
        }
        CHECK(rng.Empty());
    }
    // Sonda m1j_steel_roller: falla sin terreno (sin RNG; Stomping dobla 155); con terreno 130 BP (69 -> 100) y lo limpia
    // antes del residual; Grassy en T5 cura a 114; contra Shedinja (Wonder Guard) inmune y no limpia
    {
        ScriptedRng rng({0, 23, 15, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"steelroller", "grassyterrain", "stompingtantrum", "splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"}), MonAb("shedinja", 50, "wonderguard", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // T1 falla sin terreno
        CHECK(b.FindEvent(EventType::Failed) != nullptr && b.Get(1).hp == 235);
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 0);
        b.Step(); // T2 Stomping dobla
        CHECK(b.Get(1).hp == 155);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // T3 Grassy Terrain: 155+14=169
        CHECK(b.CurrentTerrain() == Terrain::Grassy && b.Get(1).hp == 169);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // T4 Steel Roller: 169-69=100 y limpia el terreno (sin curacion)
        CHECK(b.Get(1).hp == 100);
        CHECK(b.CurrentTerrain() == Terrain::None && b.TerrainTurnsLeft() == 0);
        const Event* te = b.FindEvent(EventType::Terrain);
        CHECK(te && te->text == "none" && te->moveId == "steelroller");
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // T5 Grassy: 100+14=114
        CHECK(b.CurrentTerrain() == Terrain::Grassy && b.Get(1).hp == 114);
        b.ChooseMove(0, 0);
        b.ChooseSwitch(1, 1);
        b.Step(); // T6 Shedinja inmune por Wonder Guard; el terreno sigue
        CHECK(b.Get(1).speciesId == "shedinja" && b.Get(1).hp == b.Get(1).stats[StatHp]);
        CHECK(b.FindEvent(EventType::Failed) != nullptr);
        CHECK(b.CurrentTerrain() == Terrain::Grassy);
        CHECK(rng.Empty());
    }
    // Sonda m1j_steel_roller_ko: debilita a Blastoise L5 y aun asi limpia el terreno (gana p1)
    {
        ScriptedRng rng(ones(1));
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"grassyterrain", "steelroller"})},
                 std::vector<BattlePokemon>{MonAb("blastoise", 5, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 0 && b.Get(1).fainted && b.Winner() == 0);
        CHECK(b.CurrentTerrain() == Terrain::None && b.TerrainTurnsLeft() == 0);
        const Event* te = b.FindEvent(EventType::Terrain);
        CHECK(te && te->text == "none" && te->moveId == "steelroller");
        CHECK(rng.Empty());
    }
    // Sonda m1j_psyblade: 17 sin terreno (158); x1.5 en EV (25 -> 133); Pidgeot volador tambien recibe x1.5 (19 -> 114)
    {
        ScriptedRng rng(ones(3));
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"electricterrain", "splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"psyblade", "splash"}), MonAb("pidgeot", 50, "", {"psyblade"})}, rng);
        b.Start();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 158);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 133);
        b.ChooseMove(0, 1);
        b.ChooseSwitch(1, 1);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).speciesId == "pidgeot" && b.Get(0).hp == 114);
        CHECK(rng.Empty());
    }
    // Sonda m1j_magnitude_bulldoze: Magnitude Random(100) antes de precision (10 BP -> 229); en Grassy 150 BP x0.5 (195 +14 = 209);
    // Bulldoze 60 x0.5 y Vel -1 (192 +14 = 206)
    {
        ScriptedRng rng({0, 0, 23, 15, 99, 0, 23, 15, 0, 23, 15, 0});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"grassyterrain", "magnitude", "bulldoze"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // T1
        CHECK(b.Get(1).hp == 229);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // T2 Grassy: 229+14 -> 235
        CHECK(b.CurrentTerrain() == Terrain::Grassy && b.Get(1).hp == 235);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // T3 Magnitude 150 BP a la mitad: 235-40=195, cura +14 -> 209
        CHECK(b.Get(1).hp == 209);
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 0);
        b.Step(); // T4 Bulldoze: 209-17=192, Vel -1, cura +14 -> 206
        CHECK(b.Get(1).hp == 206 && b.Get(1).boosts[StatSpe] == -1);
        CHECK(rng.Empty());
    }
}

TEST(m1j_screens_and_defog) {
    CcData& d = D();
    auto ones = [](int n) {
        std::vector<int> v;
        for (int i = 0; i < n; ++i) { v.push_back(0); v.push_back(23); v.push_back(15); }
        return v;
    };
    // CalcDamage directo: Reflect fisico x0.5 (Tackle 25 -> 12), crit lo ignora (39), reflex+AV no apilan (12), AV especial (37 -> 18)
    {
        BattlePokemon snorlax = Mon("snorlax", 50, {"tackle", "hypervoice"});
        BattlePokemon mew = Mon("mew", 50, {"splash"});
        InitBattlePokemon(d, snorlax);
        InitBattlePokemon(d, mew);
        FieldMods refl; refl.reflect = true;
        FieldMods av; av.auroraVeil = true;
        FieldMods reflAv; reflAv.reflect = true; reflAv.auroraVeil = true;
        FieldMods ls; ls.lightScreen = true;
        FieldMods lsAv; lsAv.lightScreen = true; lsAv.auroraVeil = true;
        const MoveData& tackle = d.Move("tackle");
        const MoveData& hyper = d.Move("hypervoice");
        CHECK(CalcDamage(d, snorlax, mew, tackle, false, 15) == 25);
        CHECK(CalcDamage(d, snorlax, mew, tackle, false, 15, -1, Weather::None, refl) == 12);
        CHECK(CalcDamage(d, snorlax, mew, tackle, true, 15, -1, Weather::None, refl) == 39);
        CHECK(CalcDamage(d, snorlax, mew, tackle, false, 15, -1, Weather::None, reflAv) == 12);
        CHECK(CalcDamage(d, snorlax, mew, tackle, true, 15, -1, Weather::None, reflAv) == 39);
        CHECK(CalcDamage(d, snorlax, mew, tackle, false, 15, -1, Weather::None, av) == 12);
        CHECK(CalcDamage(d, snorlax, mew, tackle, false, 15, -1, Weather::None, ls) == 25); // Light Screen no afecta fisico
        CHECK(CalcDamage(d, snorlax, mew, hyper, false, 15) == 37);
        CHECK(CalcDamage(d, snorlax, mew, hyper, false, 15, -1, Weather::None, ls) == 18);
        CHECK(CalcDamage(d, snorlax, mew, hyper, false, 15, -1, Weather::None, lsAv) == 18);
        CHECK(CalcDamage(d, snorlax, mew, hyper, false, 15, -1, Weather::None, refl) == 37); // Reflect no afecta especial
        CHECK(CalcDamage(d, snorlax, mew, hyper, true, 15, -1, Weather::None, ls) == 57); // crit ignora Light Screen
    }
    // Sonda m1j_screens_reflect_lightscreen: Reflect x0.5 (12), repetir falla, LS x0.5 (18); Reflect termina en T5 y LS en T7
    {
        ScriptedRng rng(ones(8));
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"reflect", "lightscreen", "splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"tackle", "hypervoice", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // T1
        CHECK(b.Get(0).hp == 163 && b.SideLayers(0, "reflect") == 1 && b.SideLayers(0, "lightscreen") == 0);
        CHECK(b.SideConditionTurnsLeft(0, "reflect") == 4);
        CHECK(b.SideLayers(1, "reflect") == 0);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // T2 repetir falla
        CHECK(b.Get(0).hp == 151 && b.FindEvent(EventType::Failed) != nullptr);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step(); // T3 Light Screen
        CHECK(b.Get(0).hp == 133 && b.SideLayers(0, "lightscreen") == 1 && b.SideLayers(0, "reflect") == 1);
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 1);
        b.Step(); // T4
        CHECK(b.Get(0).hp == 115 && b.SideConditionTurnsLeft(0, "lightscreen") == 3);
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 0);
        b.Step(); // T5: Reflect aun reduce y termina al final
        CHECK(b.Get(0).hp == 103 && b.SideLayers(0, "reflect") == 0 && b.SideLayers(0, "lightscreen") == 1);
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 0);
        b.Step(); // T6
        CHECK(b.Get(0).hp == 78);
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 0);
        b.Step(); // T7: Light Screen termina al final
        CHECK(b.Get(0).hp == 53 && b.SideLayers(0, "lightscreen") == 0);
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 0);
        b.Step(); // T8 sin pantallas
        CHECK(b.Get(0).hp == 28);
        CHECK(rng.Empty());
    }
    // Sonda m1j_screen_crit: critico ignora Reflect (12 -> 39 de dano: 163 -> 124)
    {
        ScriptedRng rng({0, 23, 15, 0, 0, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"reflect", "splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 163);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 124 && b.FindEvent(EventType::Crit) != nullptr && b.SideLayers(0, "reflect") == 1);
        CHECK(rng.Empty());
    }
    // Sonda m1j_aurora_veil: falla sin nieve; en nieve reduce fisico y especial; repetir falla; Brick Break la rompe antes del dano
    {
        ScriptedRng rng(ones(4));
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"snowscape", "auroraveil", "splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"tackle", "hypervoice", "brickbreak", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 3);
        b.Step(); // T1 falla sin clima
        CHECK(b.FindEvent(EventType::Failed) != nullptr && b.SideLayers(0, "auroraveil") == 0 && b.Get(0).hp == 175);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // T2 nieve + Tackle sin AV (150)
        CHECK(b.CurrentWeather() == Weather::Snow && b.Get(0).hp == 150);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step(); // T3 AV + Hyper Voice (18 -> 132)
        CHECK(b.SideLayers(0, "auroraveil") == 1 && b.Get(0).hp == 132);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // T4 repetir falla; Tackle x0.5 (12 -> 120)
        CHECK(b.FindEvent(EventType::Failed) != nullptr && b.Get(0).hp == 120 && b.SideLayers(0, "auroraveil") == 1);
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 2);
        b.Step(); // T5 Brick Break rompe AV antes del dano (15 -> 105)
        CHECK(b.Get(0).hp == 105 && b.SideLayers(0, "auroraveil") == 0);
        CHECK(rng.Empty());
    }
    // Sonda m1j_aurora_veil_hail: Aurora Veil funciona con granizo
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"auroraveil", "splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"hail", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.CurrentWeather() == Weather::Hail && b.SideLayers(0, "auroraveil") == 0);
        CHECK(b.Get(0).hp == 165 && b.Get(1).hp == 221);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.SideLayers(0, "auroraveil") == 1 && b.Get(0).hp == 155 && b.Get(1).hp == 207);
        CHECK(rng.Empty());
    }
    // Sonda m1j_screens_reflect_av: Reflect + Aurora Veil coexisten sin apilar (fisico 12, especial 18); Brick Break rompe ambas
    {
        ScriptedRng rng(ones(3));
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"snowscape", "reflect", "auroraveil", "splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"tackle", "hypervoice", "brickbreak", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 3);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 3);
        b.Step();
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 3);
        b.Step();
        CHECK(b.SideLayers(0, "reflect") == 1 && b.SideLayers(0, "auroraveil") == 1);
        b.ChooseMove(0, 3);
        b.ChooseMove(1, 0);
        b.Step(); // T4 Tackle: 12 (no 6)
        CHECK(b.Get(0).hp == 163 && b.SideLayers(0, "reflect") == 1 && b.SideLayers(0, "auroraveil") == 1);
        b.ChooseMove(0, 3);
        b.ChooseMove(1, 1);
        b.Step(); // T5 Hyper Voice: 18 (AV)
        CHECK(b.Get(0).hp == 145);
        b.ChooseMove(0, 3);
        b.ChooseMove(1, 2);
        b.Step(); // T6 Brick Break: rompe ambas antes del dano (15 -> 130)
        CHECK(b.Get(0).hp == 130 && b.SideLayers(0, "reflect") == 0 && b.SideLayers(0, "auroraveil") == 0);
        CHECK(rng.Empty());
    }
    // Sonda m1j_screens_lightclay: con Light Clay Reflect (T2), Light Screen (T3) y Aurora Veil (T4) duran 8 turnos
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonIt("mew", 50, "", "lightclay", {"snowscape", "reflect", "lightscreen", "auroraveil"}),
                                                MonAb("pikachu", 50, "", {"splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        const int mv[4] = {0, 1, 2, 3};
        for (int t = 0; t < 4; ++t) {
            b.ChooseMove(0, mv[t]);
            b.ChooseMove(1, 0);
            b.Step();
        }
        CHECK(b.SideLayers(0, "reflect") == 1 && b.SideLayers(0, "lightscreen") == 1 && b.SideLayers(0, "auroraveil") == 1);
        CHECK(b.SideConditionTurnsLeft(0, "reflect") == 5); // puesto en T2: 8-3 (T2,T3,T4)
        b.ChooseSwitch(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // T5
        CHECK(b.SideLayers(0, "reflect") == 1 && b.SideLayers(0, "lightscreen") == 1 && b.SideLayers(0, "auroraveil") == 1);
        for (int t = 6; t <= 11; ++t) { // T6..T11
            b.ChooseMove(0, 0);
            b.ChooseMove(1, 0);
            b.Step();
            if (t < 9) CHECK(b.SideLayers(0, "reflect") == 1);
            else if (t == 9) CHECK(b.SideLayers(0, "reflect") == 0);
            if (t < 10) CHECK(b.SideLayers(0, "lightscreen") == 1);
            else if (t == 10) CHECK(b.SideLayers(0, "lightscreen") == 0);
            if (t < 11) CHECK(b.SideLayers(0, "auroraveil") == 1);
            else CHECK(b.SideLayers(0, "auroraveil") == 0);
        }
        CHECK(rng.Empty());
    }
    // Sonda m1j_screens_break: Brick Break (15) y Psychic Fangs (17) rompen Reflect + Light Screen antes del dano
    {
        ScriptedRng rng(ones(2));
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"reflect", "lightscreen", "splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"brickbreak", "psychicfangs", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 2);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 2);
        b.Step();
        CHECK(b.SideLayers(0, "reflect") == 1 && b.SideLayers(0, "lightscreen") == 1);
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 160 && b.SideLayers(0, "reflect") == 0 && b.SideLayers(0, "lightscreen") == 0);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 2);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 2);
        b.Step();
        CHECK(b.SideLayers(0, "reflect") == 1 && b.SideLayers(0, "lightscreen") == 1);
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(0).hp == 143 && b.SideLayers(0, "reflect") == 0 && b.SideLayers(0, "lightscreen") == 0);
        CHECK(rng.Empty());
    }
    // Sonda m1j_brickbreak_miss_immune: Brick Break que falla por precision no rompe Reflect; Gengar (Fantasma) es inmune
    {
        ScriptedRng rng({99});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"reflect", "doubleteam", "splash"}), MonAb("gengar", 50, "", {"splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"brickbreak", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 0);
        b.Step(); // T3 fallo por precision (raw 99)
        CHECK(b.Get(0).hp == 175 && b.FindEvent(EventType::Miss) != nullptr && b.SideLayers(0, "reflect") == 1);
        b.ChooseSwitch(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // T4 Gengar inmune a Lucha
        CHECK(b.Get(0).speciesId == "gengar" && b.Get(0).hp == 135);
        CHECK(b.FindEvent(EventType::Failed) != nullptr && b.SideLayers(0, "reflect") == 1);
        CHECK(rng.Empty());
    }
    // Sonda m1j_raging_bull: Raging Bull de Tauros-Paldea-Combat (Lucha, STAB) rompe Reflex/Light Screen y hace 55 (154 -> 99)
    {
        ScriptedRng rng(ones(1));
        Battle b(d, std::vector<BattlePokemon>{MonAb("blastoise", 50, "", {"reflect", "lightscreen", "splash"})},
                 std::vector<BattlePokemon>{MonAb("taurospaldeacombat", 50, "", {"ragingbull", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 99 && b.SideLayers(0, "reflect") == 0 && b.SideLayers(0, "lightscreen") == 0);
        CHECK(rng.Empty());
    }
    // Sonda m1j_defog_removes_screens_and_terrain: Defog quita Reflect/Light Screen y trampas del rival, y limpia el terreno
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"stealthrock", "defog", "electricterrain", "splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"reflect", "lightscreen", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // T1
        b.ChooseMove(0, 3);
        b.ChooseMove(1, 1);
        b.Step(); // T2
        CHECK(b.SideLayers(1, "stealthrock") == 1 && b.SideLayers(1, "reflect") == 1 && b.SideLayers(1, "lightscreen") == 1);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 2);
        b.Step(); // T3 Defog
        CHECK(b.SideLayers(1, "stealthrock") == 0 && b.SideLayers(1, "reflect") == 0 && b.SideLayers(1, "lightscreen") == 0);
        CHECK(b.Get(1).boosts[StatEvasion] == -1);
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 2);
        b.Step(); // T4 Electric Terrain
        CHECK(b.CurrentTerrain() == Terrain::Electric);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 2);
        b.Step(); // T5 Defog limpia el terreno y sube evasion a -2
        CHECK(b.CurrentTerrain() == Terrain::None && b.Get(1).boosts[StatEvasion] == -2);
        CHECK(b.FindEvent(EventType::Failed) == nullptr);
        CHECK(rng.Empty());
    }
    // Sonda m1j_defog_fail_cases: quitar solo Reflect o solo terreno no da exito (Stomping Tantrum dobla: 155 y 75)
    {
        ScriptedRng rng({0, 23, 15, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"defog", "stompingtantrum", "electricterrain", "splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"reflect", "splash"})}, rng);
        b.Start();
        for (int t = 0; t < 6; ++t) {
            b.ChooseMove(0, 0);
            b.ChooseMove(1, 1);
            b.Step();
        }
        CHECK(b.Get(1).boosts[StatEvasion] == -6);
        b.ChooseMove(0, 3);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.SideLayers(1, "reflect") == 1);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step(); // quita Reflect pero falla
        CHECK(b.SideLayers(1, "reflect") == 0 && b.FindEvent(EventType::Failed) != nullptr);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).hp == 155);
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.CurrentTerrain() == Terrain::Electric);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step(); // limpia terreno pero falla
        CHECK(b.CurrentTerrain() == Terrain::None && b.FindEvent(EventType::Failed) != nullptr);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).hp == 75);
        CHECK(rng.Empty());
    }
    // Sonda m1j_defog_own_screens: Defog no quita las pantallas propias y si las del rival y trampas de ambos lados
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"reflect", "stealthrock", "defog", "splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"stealthrock", "reflect", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.SideLayers(0, "reflect") == 1 && b.SideLayers(1, "reflect") == 1);
        CHECK(b.SideLayers(0, "stealthrock") == 1 && b.SideLayers(1, "stealthrock") == 1);
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 2);
        b.Step();
        CHECK(b.SideLayers(0, "reflect") == 1); // pantalla propia intacta
        CHECK(b.SideLayers(1, "reflect") == 0);
        CHECK(b.SideLayers(0, "stealthrock") == 0 && b.SideLayers(1, "stealthrock") == 0);
        CHECK(b.Get(1).boosts[StatEvasion] == -1);
        CHECK(rng.Empty());
    }
}

TEST(m1j_chilly_reception) {
    CcData& d = D();
    // Sonda m1j_chilly_faster_pivot: Blastoise (98) > Snorlax (50): Chilly pone nieve y pausa; Pikachu entra y recibe Tackle (59)
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("blastoise", 50, "", {"chillyreception", "splash"}), MonAb("pikachu", 50, "", {"splash"}),
                                                MonAb("snorlax", 50, "", {"splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // T1: Chilly Reception, turno pausado
        CHECK(b.CurrentWeather() == Weather::Snow && b.WeatherTurnsLeft() == 5);
        CHECK(b.Get(0).speciesId == "blastoise" && b.Get(0).hp == 154);
        CHECK(b.Get(1).hp == 235); // Snorlax aun no ha movido
        CHECK(b.NeedsPivotSwitch(0) && !b.NeedsPivotSwitch(1));
        CHECK(!b.BothChosen() && b.TurnCount() == 0);
        b.ChooseSwitch(0, 0); // no se puede elegir al activo
        CHECK(!b.BothChosen());
        b.ChooseSwitch(0, 1); // Pikachu (indice fijo de equipo)
        CHECK(b.BothChosen());
        b.Step(); // reanuda: entra Pikachu, Tackle pendiente de Snorlax, residual y fin de turno
        CHECK(b.Get(0).speciesId == "pikachu" && b.Get(0).hp == 59);
        CHECK(b.Get(1).hp == 235);
        CHECK(b.CurrentWeather() == Weather::Snow && b.WeatherTurnsLeft() == 4);
        CHECK(b.TurnCount() == 1 && !b.NeedsPivotSwitch(0) && !b.NeedsPivotSwitch(1));
        CHECK(b.FindEvent(EventType::Switched) != nullptr);
        CHECK(rng.Empty());
    }
    // Sonda m1j_chilly_slower_pivot: Rhydon (60) golpea primero (Slowbro 152), luego Chilly pausa; Pikachu entra sin movimientos rivales
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("slowbro", 50, "", {"chillyreception", "splash"}), MonAb("pikachu", 50, "", {"splash"})},
                 std::vector<BattlePokemon>{MonAb("rhydon", 50, "", {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).speciesId == "slowbro" && b.Get(0).hp == 152);
        CHECK(b.CurrentWeather() == Weather::Snow && b.WeatherTurnsLeft() == 5);
        CHECK(b.NeedsPivotSwitch(0) && b.TurnCount() == 0);
        b.ChooseSwitch(0, 1);
        b.Step();
        CHECK(b.Get(0).speciesId == "pikachu" && b.Get(0).hp == 110);
        CHECK(b.CurrentWeather() == Weather::Snow && b.WeatherTurnsLeft() == 4);
        CHECK(b.TurnCount() == 1);
        CHECK(rng.Empty());
    }
    // Sonda m1j_chilly_hazards: pivote contra Stealth Rock (Pikachu 110 -> 97) y Tackle pendiente (97 -> 46)
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("blastoise", 50, "", {"chillyreception", "splash"}), MonAb("pikachu", 50, "", {"splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"stealthrock", "tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.SideLayers(0, "stealthrock") == 1);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step(); // Chilly Reception pausa
        CHECK(b.NeedsPivotSwitch(0) && b.Get(0).hp == 154 && b.TurnCount() == 1);
        b.ChooseSwitch(0, 1);
        b.Step();
        CHECK(b.Get(0).speciesId == "pikachu" && b.Get(0).hp == 46);
        CHECK(b.CurrentWeather() == Weather::Snow && b.TurnCount() == 2);
        CHECK(rng.Empty());
    }
    // Sonda m1j_chilly_icyrock_snowwarning: Icy Rock (8 turnos) + Pikachu Snow Warning al entrar con nieve activa no reinicia (termina T8)
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonIt("blastoise", 50, "", "icyrock", {"chillyreception", "splash"}), MonAb("pikachu", 50, "snowwarning", {"splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.CurrentWeather() == Weather::Snow && b.WeatherTurnsLeft() == 8 && b.NeedsPivotSwitch(0));
        b.ChooseSwitch(0, 1);
        b.Step(); // T1 termina; Snow Warning no reinicia
        CHECK(b.Get(0).speciesId == "pikachu");
        CHECK(b.CurrentWeather() == Weather::Snow && b.WeatherTurnsLeft() == 7 && b.TurnCount() == 1);
        for (int t = 2; t <= 8; ++t) {
            b.ChooseMove(0, 0);
            b.ChooseMove(1, 0);
            b.Step();
            if (t < 8) CHECK(b.CurrentWeather() == Weather::Snow && b.WeatherTurnsLeft() == 8 - t);
            else CHECK(b.CurrentWeather() == Weather::None && b.WeatherTurnsLeft() == 0);
        }
        CHECK(rng.Empty());
    }
    // Sonda m1j_chilly_snow_already: con nieve ya activa y banca, el clima falla pero Chilly Reception autoconmuta igual
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonAb("blastoise", 50, "", {"chillyreception", "snowscape", "splash"}), MonAb("pikachu", 50, "", {"splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.CurrentWeather() == Weather::Snow && b.WeatherTurnsLeft() == 4);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.NeedsPivotSwitch(0) && b.TurnCount() == 1);
        CHECK(b.CurrentWeather() == Weather::Snow && b.WeatherTurnsLeft() == 4);
        CHECK(b.FindEvent(EventType::Failed) == nullptr);
        b.ChooseSwitch(0, 1);
        b.Step();
        CHECK(b.Get(0).speciesId == "pikachu" && b.TurnCount() == 2);
        CHECK(b.CurrentWeather() == Weather::Snow && b.WeatherTurnsLeft() == 3);
        CHECK(rng.Empty());
    }
    // Sonda m1j_chilly_nobench: sin banca y sin nieve pone nieve y no pide cambio (exito); Stomping normal (201);
    // con nieve activa y sin banca falla; Stomping dobla (133)
    {
        ScriptedRng rng({0, 23, 15, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("blastoise", 50, "", {"chillyreception", "stompingtantrum"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.CurrentWeather() == Weather::Snow && b.WeatherTurnsLeft() == 4);
        CHECK(!b.NeedsPivotSwitch(0) && b.TurnCount() == 1 && b.FindEvent(EventType::Failed) == nullptr);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 201);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.FindEvent(EventType::Failed) != nullptr && !b.NeedsPivotSwitch(0));
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 133);
        CHECK(rng.Empty());
    }
}

// Regresiones de la revisión fresca M1j
TEST(m1j_review_regressions) {
    CcData& d = D();
    // 1) Con pivote pendiente SOLO vale ChooseSwitch valido: ChooseMove (activo, u otra ranura) no es indice de equipo.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonAb("blastoise", 50, "", {"chillyreception", "splash", "tackle", "skullbash"}), MonAb("pikachu", 50, "", {"splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.NeedsPivotSwitch(0));
        b.ChooseMove(0, 0); // movimiento, no cambio
        CHECK(!b.BothChosen());
        b.ChooseMove(0, 3); // ranura valida como movimiento pero indice 3 fuera del equipo de 2
        CHECK(!b.BothChosen());
        b.Step(); // no debe hacer nada ni corromper el estado
        CHECK(b.Get(0).speciesId == "blastoise" && b.Get(0).hp == 154 && b.NeedsPivotSwitch(0));
        b.ChooseSwitch(0, 0); // mismo activo: invalido
        CHECK(!b.BothChosen());
        b.ChooseSwitch(0, 1);
        CHECK(b.BothChosen());
        b.Step();
        CHECK(b.Get(0).speciesId == "pikachu" && b.TurnCount() == 1);
        CHECK(rng.Empty());
    }
    // 2) Pivote cuyo entrante muere por trampas: el movimiento rival pendiente se resuelve sin objetivo
    // (MoveUsed + Failed "notarget", gasta PP y cuenta como fallido: Stomping Tantrum del turno siguiente dobla).
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("blissey", 50, "", {"chillyreception", "splash"}), MonAb("pikachu", 50, "", {"splash"}),
                                               MonAb("mew", 50, "", {"splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"stealthrock", "spikes", "stompingtantrum", "splash"})}, rng);
        b.Start();
        // T1 SR; T2-T4 Spikes x3 (Blissey 55 > Snorlax 50: Blissey usa Splash y Snorlax pone trampas)
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        for (int t = 0; t < 3; ++t) {
            b.ChooseMove(0, 1);
            b.ChooseMove(1, 1);
            b.Step();
        }
        CHECK(b.SideLayers(0, "stealthrock") == 1 && b.SideLayers(0, "spikes") == 3);
        // T5/T7 entran Pikachu (110 - 13 - 27 = 70 -> 30); T6/T8 vuelve Blissey (330 - 41 - 82 = 207 -> 84)
        for (int round = 0; round < 2; ++round) {
            b.ChooseSwitch(0, 1);
            b.ChooseMove(1, 3);
            b.Step();
            CHECK(b.Get(0).speciesId == "pikachu" && b.Get(0).hp == (round == 0 ? 70 : 30));
            b.ChooseSwitch(0, 0);
            b.ChooseMove(1, 3);
            b.Step();
            CHECK(b.Get(0).speciesId == "blissey" && b.Get(0).hp == (round == 0 ? 207 : 84));
        }
        // T9: Chilly Reception (pausa) y Snorlax elige Stomping Tantrum; al entrar Pikachu cae (30 - 40)
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 2);
        b.Step();
        CHECK(b.NeedsPivotSwitch(0) && b.Get(1).pp[2] == 10);
        b.ChooseSwitch(0, 1);
        b.Step();
        CHECK(b.Get(0).speciesId == "pikachu" && b.Get(0).hp == 0 && b.Get(0).fainted);
        CHECK(b.Get(1).pp[2] == 9); // el movimiento pendiente gasta PP
        const Event* fail = b.FindEvent(EventType::Failed);
        CHECK(fail != nullptr && fail->text == "notarget" && fail->side == 1);
        CHECK(b.TurnCount() == 9 && b.NeedsReplacement(0));
        // T10: entra Mew (175 - 21 - 43 = 111)
        b.ChooseSwitch(0, 2);
        b.Step();
        CHECK(b.Get(0).speciesId == "mew" && b.Get(0).hp == 111);
        // T11: Stomping Tantrum dobla (150 BP, Ground sin STAB -> 62) por el fallo del turno anterior: Mew 111 -> 49
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 2);
        b.Step();
        CHECK(b.Get(0).hp == 49 && b.Get(1).pp[2] == 8);
        CHECK(rng.Empty());
    }
    // 3) selfSwitch con valores de cadena ("copyvolatile"/"shedtail") se carga como true
    CHECK(d.Move("batonpass").selfSwitch == true && d.Move("shedtail").selfSwitch == true);
    CHECK(d.Move("chillyreception").selfSwitch == true && d.Move("splash").selfSwitch == false);
}

// Regresiones del arnés de paridad aleatoria (M1n-c): bugs reales encontrados
TEST(parity_random_regressions) {
    CcData& d = D();
    // 1) Eficacia de tipos por exponente sumado (sonda type_mod_iceshard_charizard): Hielo vs Fuego/Volador = neutro
    // exacto sin /2 intermedio: Snorlax Ice Shard a Charizard 153 -> 130 (23 de dano)
    {
        ScriptedRng rng({0, 23, 6});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"iceshard"})},
                 std::vector<BattlePokemon>{MonAb("charizard", 50, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 130);
        CHECK(rng.Empty());
    }
    // 2) Crítico ignora la Def +2 del rival (sonda crit_ignores_def_boost): Mew Tackle crítico 235 -> 202 (33)
    {
        ScriptedRng rng({0, 0, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"splash", "tackle"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"irondefense", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).boosts[StatDef] == 2);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).hp == 202);
        CHECK(b.FindEvent(EventType::Crit) != nullptr);
        CHECK(rng.Empty());
    }
    // 3) Crítico ignora el Atk -1 del atacante (sonda crit_ignores_neg_atk): Mew Tackle crítico 235 -> 202 (33)
    {
        ScriptedRng rng({0, 0, 0, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"splash", "tackle"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"growl", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).boosts[StatAtk] == -1);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).hp == 202);
        CHECK(rng.Empty());
    }
    // 4) El rival rápido cae a mitad de turno (Casco Dentado) y el movimiento de campo del lento (Sunny Day) se
    // resuelve igual (sonda sunnyday_after_fast_recoil_ko)
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "rockyhelmet", {"sunnyday", "splash"})},
                 std::vector<BattlePokemon>{MonAb("mew", 50, "", {"doubleedge", "splash"}), MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        b.Mutable(1).hp = 1;
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).speciesId == "mew" && b.Get(1).fainted);
        CHECK(b.Get(0).hp == 171);
        CHECK(b.CurrentWeather() == Weather::Sun && b.WeatherTurnsLeft() == 4);
        CHECK(b.Winner() == -1 && b.NeedsReplacement(1));
        CHECK(rng.Empty());
    }
    // 5) selfBoost no se aplica si el movimiento debilita (sonda scaleshot_ko_selfboost): Snorlax L5 cae y Mew sigue a 0
    {
        ScriptedRng rng({0, 23, 15, 0});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "", {"scaleshot"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 5, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).fainted && b.Winner() == 0);
        CHECK(b.Get(0).boosts[StatDef] == 0 && b.Get(0).boosts[StatSpe] == 0);
        CHECK(rng.Empty());
    }
    // 6) El último Pokémon de p1 cae por granizo (sonda hail_tick_after_last_mon_faints) y el rival recibe su tick
    // igualmente antes de cerrar el combate: Snorlax 235 -> 221 y gana p2
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonAb("shedinja", 50, "", {"hail"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"splash"})}, rng);
        b.Start();
        b.Mutable(0).hp = 1; // Shedinja real tiene 1 PS (el motor aun no le aplica esa regla)
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).fainted && b.Winner() == 1);
        CHECK(b.Get(1).hp == 221);
        CHECK(rng.Empty());
    }
}

// ---------------------------------------------------------------- M1g2: habilidades L1

static bool M1g2Failed(const Battle& b, const char* text, int side = -1) {
    for (const Event& e : b.Events()) {
        if (e.type == EventType::Failed && e.text == text && (side < 0 || e.side == side)) return true;
    }
    return false;
}

TEST(m1g2_abilities_a_damage_mods) {
    CcData& d = D();
    // Sondas m1g2_hustle_tackle (37 de dano; p2 117/154) y m1g2_hustle_base (25; p2 129/154).
    // Hustle hace modify directo de Atk x1.5 antes de la cadena de modificadores.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, "hustle", {"tackle"})},
                 std::vector<BattlePokemon>{Mon("blastoise", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 235 && b.Get(1).hp == 117);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle"})},
                 std::vector<BattlePokemon>{Mon("blastoise", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 235 && b.Get(1).hp == 129);
        CHECK(rng.Empty());
    }
    // Sonda m1g2_hustle_choiceband: Hustle directo + Cinta Elegida (p2 99/154).
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonIt("snorlax", 50, "hustle", "choiceband", {"tackle"})},
                 std::vector<BattlePokemon>{Mon("blastoise", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 99);
        CHECK(rng.Empty());
    }
    // Sondas m1g2_hustle_acc_hit (Body Slam 100 -> 80: raw 79 acierta, 78 de dano y sin paralisis) y _miss (80 falla).
    {
        ScriptedRng rng({79, 23, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, "hustle", {"bodyslam"})},
                 std::vector<BattlePokemon>{Mon("blastoise", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 76 && b.Get(1).status == Status::None);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({80});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, "hustle", {"bodyslam"})},
                 std::vector<BattlePokemon>{Mon("blastoise", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 154 && b.FindEvent(EventType::Miss) != nullptr);
        CHECK(rng.Empty());
    }
    // Sondas fur_coat_tackle (11 de dano; p2 225/235) y _base (19; p2 216/235).
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("blastoise", 50, {"tackle"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "furcoat", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 225);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("blastoise", 50, {"tackle"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 216);
        CHECK(rng.Empty());
    }
    // Sondas m1g2_marvelscale (paralizado: Def x1.5; Tackle de Mew 15 -> p2 220) y _base (22 -> p2 213).
    for (bool marvel : {true, false}) {
        ScriptedRng rng({0, 3, 0, 23, 15, 3});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"thunderwave", "tackle"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, marvel ? "marvelscale" : "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::Paralysis && b.Get(1).hp == 235);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::Paralysis);
        CHECK(b.Get(1).hp == (marvel ? 220 : 213));
        CHECK(rng.Empty());
    }
    // Sondas m1g2_icescales_psychic (24 de dano; p2 211/235) y _base (48; p2 187/235).
    for (bool ab : {true, false}) {
        ScriptedRng rng({0, 23, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"psychic"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, ab ? "icescales" : "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == (ab ? 211 : 187));
        CHECK(rng.Empty());
    }
    // Sonda m1g2_transistor_thunderbolt: Transistor x5325/4096 (41 de dano; p2 194/235).
    {
        ScriptedRng rng({0, 23, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "transistor", {"thunderbolt"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 194);
        CHECK(rng.Empty());
    }
    // Sonda m1g2_dragonsmaw_dragonclaw: Dragon's Maw x1.5 (64; p2 171/235).
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "dragonsmaw", {"dragonclaw"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 171);
        CHECK(rng.Empty());
    }
    // Sonda m1g2_steelworker_ironhead: Steelworker x1.5 (64; p2 171/235).
    {
        ScriptedRng rng({0, 23, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "steelworker", {"ironhead"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 171);
        CHECK(rng.Empty());
    }
    // Sonda m1g2_rockypayload_rockslide: Rocky Payload x1.5 (60 de dano; p2 175/235).
    {
        ScriptedRng rng({0, 23, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "rockypayload", {"rockslide"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 175);
        CHECK(rng.Empty());
    }
    // Sondas m1g2_waterbubble_waterpulse (42; p2 193/235) y _base (22; p2 213/235).
    for (bool ab : {true, false}) {
        ScriptedRng rng({0, 23, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, ab ? "waterbubble" : "", {"waterpulse"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == (ab ? 193 : 213));
        CHECK(rng.Empty());
    }
    // Sonda m1g2_waterbubble_fire_in: Fuego recibido x0.5 (17; p2 218/235).
    {
        ScriptedRng rng({0, 23, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"flamethrower"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "waterbubble", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 218);
        CHECK(rng.Empty());
    }
    // Sonda m1g2_waterbubble_burn: inmune a quemadura (status "" y sin residual).
    {
        ScriptedRng rng({0});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, "waterbubble", {"splash"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"willowisp"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).status == Status::None && b.Get(0).hp == 235);
        CHECK(M1g2Failed(b, "statusimmune"));
        CHECK(rng.Empty());
    }
    // Sonda m1g2_heatproof_flamethrower: Fuego recibido x0.5 (17; p2 218/235).
    {
        ScriptedRng rng({0, 23, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"flamethrower"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "heatproof", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 218);
        CHECK(rng.Empty());
    }
    // Sonda m1g2_heatproof_burn: quemadura 14/2 = 7 -> Snorlax 228/235.
    {
        ScriptedRng rng({0});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, "heatproof", {"splash"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"willowisp"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).status == Status::Burn && b.Get(0).hp == 228);
        CHECK(rng.Empty());
    }
    // Sonda m1g2_purifyingsalt_shadowball: Fantasma recibido x0.5 (15 de dano; Blastoise 139/154).
    {
        ScriptedRng rng({0, 23, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"shadowball"})},
                 std::vector<BattlePokemon>{MonAb("blastoise", 50, "purifyingsalt", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 139);
        CHECK(rng.Empty());
    }
    // Sonda m1g2_purifyingsalt_toxic: inmune a todos los estados primarios.
    {
        ScriptedRng rng({0});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, "purifyingsalt", {"splash"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"toxic"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).status == Status::None && b.Get(0).hp == 235);
        CHECK(M1g2Failed(b, "statusimmune"));
        CHECK(rng.Empty());
    }
    // Sondas m1g2_flareboost_ember (quemado especial x1.5 BP: 22 -> p2 213) y _base (15 -> p2 220).
    for (bool ab : {true, false}) {
        ScriptedRng rng({0, 0, 23, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, ab ? "flareboost" : "", {"splash", "ember"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"willowisp", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).status == Status::Burn && b.Get(0).hp == 165);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).hp == (ab ? 213 : 220) && b.Get(1).status == Status::None);
        CHECK(b.Get(0).hp == 155);
        CHECK(rng.Empty());
    }
    // Sondas m1g2_toxicboost_tackle (psn/tox fisico x1.5 BP: 37 -> p2 117) y _base (25 -> p2 129);
    // residual toxico de Snorlax 221 -> 193 en T2.
    for (bool ab : {true, false}) {
        ScriptedRng rng({0, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, ab ? "toxicboost" : "", {"splash", "tackle"})},
                 std::vector<BattlePokemon>{Mon("blastoise", 50, {"toxic", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).status == Status::BadlyPoisoned && b.Get(0).hp == 221 && b.Get(1).hp == 154);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).hp == (ab ? 117 : 129) && b.Get(0).hp == 193);
        CHECK(rng.Empty());
    }
    // Sondas m1g2_tintedlens_aron (poco eficaz x2: 8 -> Aron 117/125) y _base (4 -> 121/125).
    for (bool ab : {true, false}) {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, ab ? "tintedlens" : "", {"tackle"})},
                 std::vector<BattlePokemon>{Mon("aron", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == (ab ? 117 : 121));
        CHECK(rng.Empty());
    }
    // Sondas m1g2_neuroforce_brickbreak (supereficaz x1.25: 100 -> p2 135) y _base (80 -> p2 155).
    for (bool ab : {true, false}) {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, ab ? "neuroforce" : "", {"brickbreak"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == (ab ? 135 : 155));
        CHECK(rng.Empty());
    }
    // Sonda m1g2_prismarmor_brickbreak: supereficaz x0.75 (60 -> p2 175/235).
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"brickbreak"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "prismarmor", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 175);
        CHECK(rng.Empty());
    }
    // Sondas m1g2_sniper_crit (critico x1.5 extra: 58 -> Blastoise 96/154) y _base (39 -> 115/154).
    for (bool ab : {true, false}) {
        ScriptedRng rng({0, 0, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, ab ? "sniper" : "", {"tackle"})},
                 std::vector<BattlePokemon>{Mon("blastoise", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == (ab ? 96 : 115));
        CHECK(CountEvents(b, EventType::Crit, 1) == 1);
        CHECK(rng.Empty());
    }
    // Sondas m1g2_defeatist_tackle (Mew Close Combat deja a Snorlax a 107 <= 235/2: Tackle 19 -> Mew 156)
    // y _base (Tackle 37 -> Mew 138). Mew queda Def/SpD -1 por Close Combat.
    for (bool ab : {true, false}) {
        ScriptedRng rng({0, 23, 15, 0, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, ab ? "defeatist" : "", {"tackle"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"closecombat"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 107 && b.Get(1).hp == (ab ? 156 : 138));
        CHECK(b.Get(1).boosts[StatDef] == -1 && b.Get(1).boosts[StatSpd] == -1);
        CHECK(rng.Empty());
    }
    // Sondas m1g2_blaze_flamethrower (Snorlax 35 <= 235/3: 36 de dano -> Mew 139) y _base (25 -> Mew 150).
    // Cuatro Seismic Toss de Mew (50 cada uno) dejan a Snorlax en 35.
    for (bool ab : {true, false}) {
        ScriptedRng rng({0, 0, 0, 0, 0, 23, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, ab ? "blaze" : "", {"splash", "splash", "splash", "flamethrower"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"seismictoss"})}, rng);
        b.Start();
        for (int t = 0; t < 3; ++t) {
            b.ChooseMove(0, 0);
            b.ChooseMove(1, 0);
            b.Step();
        }
        CHECK(b.Get(0).hp == 85);
        b.ChooseMove(0, 3);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 35 && b.Get(1).hp == (ab ? 139 : 150));
        CHECK(rng.Empty());
    }
    // Sondas m1g2_torrent_surf (36 -> Mew 139), m1g2_overgrow_energyball (36 -> 139) y m1g2_swarm_xscissor (100 -> 75).
    struct BoostCase { const char* ability; const char* move; int mewHp; bool secondary; };
    for (const BoostCase& c : {BoostCase{"torrent", "surf", 139, false}, BoostCase{"overgrow", "energyball", 139, true},
                               BoostCase{"swarm", "xscissor", 75, false}}) {
        std::vector<int> q{0, 0, 0, 0, 0, 23, 15};
        if (c.secondary) q.push_back(99); // Energy Ball: tirada del secundario 10% (no baja SpD)
        ScriptedRng rng(q);
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, c.ability, {"splash", "splash", "splash", c.move})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"seismictoss"})}, rng);
        b.Start();
        for (int t = 0; t < 3; ++t) {
            b.ChooseMove(0, 0);
            b.ChooseMove(1, 0);
            b.Step();
        }
        b.ChooseMove(0, 3);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 35 && b.Get(1).hp == c.mewHp);
        CHECK(rng.Empty());
    }
    // Sonda m1g2_ironfist_drainpunch: Iron Fist x4915/4096 a puñetazo (96 -> Snorlax 139/235).
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "ironfist", {"drainpunch"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 139 && b.Get(0).hp == 175); // ya a PS lleno: no cura
        CHECK(rng.Empty());
    }
    // Sonda m1g2_strongjaw_crunch: Strong Jaw x1.5 a mordisco (64 -> Snorlax 171/235).
    {
        ScriptedRng rng({0, 23, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "strongjaw", {"crunch"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 171);
        CHECK(rng.Empty());
    }
    // Sonda m1g2_megalauncher_aurasphere: Mega Launcher x1.5 a pulso; Aura Sphere acierta sin tirada (84 -> Snorlax 151).
    {
        ScriptedRng rng({23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "megalauncher", {"aurasphere"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 151);
        CHECK(rng.Empty());
    }
    // Sonda m1g2_sharpness_xscissor: Sharpness x1.5 a corte (64 -> Snorlax 171/235).
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "sharpness", {"xscissor"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 171);
        CHECK(rng.Empty());
    }
    // Sonda m1g2_steelyspirit_ironhead: Steely Spirit x1.5 BP a Acero (64 -> Snorlax 171/235).
    {
        ScriptedRng rng({0, 23, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "steelyspirit", {"ironhead"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 171);
        CHECK(rng.Empty());
    }
    // Sonda m1g2_skilllink_bulletseed: 5 golpes sin Random(20) (70 -> Snorlax 165/235).
    {
        std::vector<int> q{0};
        for (int h = 0; h < 5; ++h) { q.push_back(23); q.push_back(15); }
        ScriptedRng rng(q);
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "skilllink", {"bulletseed"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 165 && CountEvents(b, EventType::Damage, 1) == 5);
        CHECK(rng.Empty());
    }
    // Sonda m1g2_skilllink_populationbomb: 10 golpes sin precision por golpe (110 -> Snorlax 125/235).
    {
        std::vector<int> q{0};
        for (int h = 0; h < 10; ++h) { q.push_back(23); q.push_back(15); }
        ScriptedRng rng(q);
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "skilllink", {"populationbomb"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 125 && CountEvents(b, EventType::Damage, 1) == 10);
        CHECK(rng.Empty());
    }
    // Umbrales directos con CalcDamage: Blaze (<= maxPS/3), Defeatist (<= maxPS/2, Atk y SpA), Water Bubble (Atk y SpA).
    {
        BattlePokemon mew = Mon("mew", 50, {"splash"});
        InitBattlePokemon(d, mew);
        BattlePokemon sn = MonAb("snorlax", 50, "blaze", {"flamethrower"});
        InitBattlePokemon(d, sn);
        BattlePokemon snNo = Mon("snorlax", 50, {"flamethrower"});
        InitBattlePokemon(d, snNo);
        const MoveData& ft = d.Move("flamethrower");
        sn.hp = 78;
        const int blazeOn = CalcDamage(d, sn, mew, ft, false, 15);
        sn.hp = 79;
        const int blazeOff = CalcDamage(d, sn, mew, ft, false, 15);
        snNo.hp = 78;
        const int base = CalcDamage(d, snNo, mew, ft, false, 15);
        CHECK(blazeOn > base && blazeOff == base);
        // Defeatist: 117 = floor(235/2) activo; 118 no; afecta a Tackle (Atk) y Flamethrower (SpA).
        BattlePokemon df = MonAb("snorlax", 50, "defeatist", {"tackle", "flamethrower"});
        InitBattlePokemon(d, df);
        const MoveData& tackle = d.Move("tackle");
        df.hp = 117;
        const int dfAtk = CalcDamage(d, df, mew, tackle, false, 15);
        const int dfSpa = CalcDamage(d, df, mew, ft, false, 15);
        df.hp = 118;
        const int dfAtkOff = CalcDamage(d, df, mew, tackle, false, 15);
        const int dfSpaOff = CalcDamage(d, df, mew, ft, false, 15);
        BattlePokemon dfNo = Mon("snorlax", 50, {"tackle", "flamethrower"});
        InitBattlePokemon(d, dfNo);
        dfNo.hp = 117;
        CHECK(dfAtk < CalcDamage(d, dfNo, mew, tackle, false, 15));
        CHECK(dfSpa < CalcDamage(d, dfNo, mew, ft, false, 15));
        CHECK(dfAtkOff == CalcDamage(d, dfNo, mew, tackle, false, 15));
        CHECK(dfSpaOff == CalcDamage(d, dfNo, mew, ft, false, 15));
        // Water Bubble: +2 en Atk/SpA para movimientos de Agua (fisico y especial).
        BattlePokemon wb = MonAb("snorlax", 50, "waterbubble", {"waterfall", "waterpulse"});
        InitBattlePokemon(d, wb);
        BattlePokemon wbNo = Mon("snorlax", 50, {"waterfall", "waterpulse"});
        InitBattlePokemon(d, wbNo);
        CHECK(CalcDamage(d, wb, mew, d.Move("waterfall"), false, 15) > CalcDamage(d, wbNo, mew, d.Move("waterfall"), false, 15));
        CHECK(CalcDamage(d, wb, mew, d.Move("waterpulse"), false, 15) > CalcDamage(d, wbNo, mew, d.Move("waterpulse"), false, 15));
    }
}

TEST(m1g2_abilities_b_immunities_status) {
    CcData& d = D();
    // Sonda m1g2_bulletproof: Bullet Seed inmune sin tiradas (T1 sin RNG; T2 Tackle 22 -> 213).
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"bulletseed", "tackle"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "bulletproof", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 235 && M1g2Failed(b, "abilityimmune"));
        CHECK(rng.Remaining() == 3);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 213);
        CHECK(rng.Empty());
    }
    // Sonda m1g2_soundproof: Hyper Voice inmune sin tiradas (T2 Tackle 22 -> 213).
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"hypervoice", "tackle"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "soundproof", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 235 && M1g2Failed(b, "abilityimmune"));
        CHECK(rng.Remaining() == 3);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 213);
        CHECK(rng.Empty());
    }
    // Sonda m1g2_wellbakedbody: Flamethrower inmune (sin RNG), Def +2; Tackle con Def +2 hace 11 (224).
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"flamethrower", "tackle"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "wellbakedbody", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 235 && b.Get(1).boosts[StatDef] == 2 && M1g2Failed(b, "abilityimmune"));
        CHECK(rng.Remaining() == 3);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 224 && b.Get(1).boosts[StatDef] == 2);
        CHECK(rng.Empty());
    }
    // Sonda m1g2_powder_grass: Spore (polvo) inmune contra tipo Planta antes de precision, sin RNG.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("snorlax", 50, {"spore"})},
                 std::vector<BattlePokemon>{Mon("bulbasaur", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::None && b.Get(1).hp == 120);
        CHECK(M1g2Failed(b, "typeimmune"));
        CHECK(rng.Empty());
    }
    // Sonda m1g2_thermalexchange_burn: inmune a quemadura (sin residual).
    {
        ScriptedRng rng({0});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, "thermalexchange", {"splash"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"willowisp"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).status == Status::None && b.Get(0).hp == 235);
        CHECK(M1g2Failed(b, "statusimmune"));
        CHECK(rng.Empty());
    }
    // Sonda m1g2_thermalexchange_firehit: Flamethrower hace 32 (Snorlax 203) y sube Atk +1 sin quemar.
    {
        ScriptedRng rng({0, 23, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"flamethrower"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "thermalexchange", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 203 && b.Get(1).status == Status::None);
        CHECK(b.Get(1).boosts[StatAtk] == 1);
        CHECK(rng.Empty());
    }
    // Sonda m1g2_sweetveil: bloquea sueno (sin Random(2,5)); T2 Will-O-Wisp si quema (brn, 221 tras residual).
    {
        ScriptedRng rng({0, 0});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, "sweetveil", {"splash"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"spore", "willowisp"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).status == Status::None && b.Get(0).hp == 235);
        CHECK(M1g2Failed(b, "statusimmune"));
        CHECK(rng.Remaining() == 1);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(0).status == Status::Burn && b.Get(0).hp == 221);
        CHECK(rng.Empty());
    }
    // Sonda m1g2_pastelveil: bloquea psn/tox (sin Random de duracion; el shuffle 0-2 de Showdown no lo consume el motor);
    // T2 Will-O-Wisp si quema (221). Ademas cura psn/tox al entrar y cuando entra cualquier Pokemon.
    {
        ScriptedRng rng({0, 0});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, "pastelveil", {"splash"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"toxic", "willowisp"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).status == Status::None && b.Get(0).hp == 235);
        CHECK(M1g2Failed(b, "statusimmune"));
        CHECK(rng.Remaining() == 1);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(0).status == Status::Burn && b.Get(0).hp == 221);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, "pastelveil", {"splash"}), Mon("blastoise", 50, {"splash"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"splash"})}, rng);
        b.Start();
        b.Mutable(0).status = Status::Poison;
        b.ChooseSwitch(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // BeforeSwitchOut Update (M1h): Pastel Veil cura al portador antes de salir
        CHECK(b.TeamMember(0, 0).status == Status::None);
        CHECK(FindStatusCured(b, 0, Status::Poison) != nullptr);
        b.ChooseSwitch(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).speciesId == "snorlax" && b.Get(0).status == Status::None);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, "pastelveil", {"splash"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"splash"}), Mon("blastoise", 50, {"splash"})}, rng);
        b.Start();
        b.Mutable(0).status = Status::BadlyPoisoned;
        b.Mutable(0).statusCounter = 1;
        b.ChooseMove(0, 0);
        b.ChooseSwitch(1, 1); // entra el rival: onAnySwitchIn del portador lo cura
        b.Step();
        CHECK(b.Get(0).status == Status::None);
        CHECK(rng.Empty());
    }
    // Sonda m1g2_purifyingsalt_confusion: Purifying Salt no bloquea confusion: Confuse Ray aplica confusion
    // (duracion 2) y el raw 99 evita el autogolpe; Snorlax sigue confuso tras actuar y a 235 de PS.
    {
        ScriptedRng rng({0, 0, 99});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, "purifyingsalt", {"splash"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"confuseray"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).confused && b.Get(0).hp == 235);
        CHECK(!M1g2Failed(b, "statusimmune"));
        CHECK(rng.Empty());
    }
    // Sonda m1g2_regenerator: T1 Close Combat deja a Snorlax a 107; T2 cambia a Blastoise (cura 78 -> 185);
    // T3 vuelve a entrar con 185/235.
    {
        ScriptedRng rng({0, 23, 15, 0});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, "regenerator", {"splash"}), Mon("blastoise", 50, {"splash"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"closecombat", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 107);
        b.ChooseSwitch(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        const Event* heal = b.FindEvent(EventType::Heal);
        CHECK(heal != nullptr && heal->side == 0 && heal->text == "regenerator" && heal->value == 78);
        CHECK(b.Get(0).speciesId == "blastoise" && b.Get(0).hp == 154);
        CHECK(b.TeamMember(0, 0).hp == 185);
        b.ChooseSwitch(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(0).speciesId == "snorlax" && b.Get(0).hp == 185);
        CHECK(rng.Empty());
    }
    // Sondas m1g2_earlybird_spore (duracion 2: T1 duerme tras actuar; T2 Early Bird resta 2, cura y actua)
    // y m1g2_earlybird_base (T2 sigue dormido).
    for (bool early : {true, false}) {
        ScriptedRng rng({0, 0});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, early ? "earlybird" : "", {"splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"spore", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).status == Status::Sleep && b.Get(0).statusCounter == 2);
        CHECK(rng.Empty());
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        if (early) {
            CHECK(b.Get(0).status == Status::None);
            CHECK(FindStatusCured(b, 0, Status::Sleep) != nullptr);
            CHECK(!M1g2Failed(b, "asleep", 0));
        } else {
            CHECK(b.Get(0).status == Status::Sleep);
            CHECK(M1g2Failed(b, "asleep", 0));
        }
        CHECK(rng.Empty());
    }
    // Sondas m1g2_innerfocus_fakeout (consume la tirada 100 del flinch pero no aplica flinch: Snorlax actua)
    // y m1g2_fakeout_base (sin Inner Focus: cant flinch).
    for (bool inner : {true, false}) {
        ScriptedRng rng({0, 23, 15, 0});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, inner ? "innerfocus" : "", {"splash"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"fakeout"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 213);
        CHECK(M1g2Failed(b, "flinch", 0) == !inner);
        CHECK(rng.Empty());
    }
}

TEST(m1g2_abilities_c_crit_accuracy) {
    CcData& d = D();
    // Sondas m1g2_battlearmor_crit (consume Random(24) raw 0 pero anula el critico: 25 de dano, Blastoise 129)
    // y m1g2_battlearmor_base (critico: 39 de dano, Blastoise 115).
    for (int mode = 0; mode < 3; ++mode) {
        const char* ab = mode == 0 ? "battlearmor" : (mode == 1 ? "shellarmor" : "");
        ScriptedRng rng({0, 0, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle"})},
                 std::vector<BattlePokemon>{MonAb("blastoise", 50, ab, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        const bool crit = (mode == 2);
        CHECK(b.Get(1).hp == (crit ? 115 : 129));
        CHECK(CountEvents(b, EventType::Crit) == (crit ? 1 : 0));
        CHECK(rng.Empty());
    }
    // Sondas m1g2_superluck_crit (Random(8) raw 0 critica: 115) y _nocrit (raw 1: 129).
    {
        ScriptedRng rng({0, 0, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, "superluck", {"tackle"})},
                 std::vector<BattlePokemon>{Mon("blastoise", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 115 && CountEvents(b, EventType::Crit) == 1);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({0, 1, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, "superluck", {"tackle"})},
                 std::vector<BattlePokemon>{Mon("blastoise", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 129 && CountEvents(b, EventType::Crit) == 0);
        CHECK(rng.Empty());
    }
    // Sonda m1g2_merciless: T1 Toxic (Snorlax tox, residual 14 -> 221); T2 Tackle critico garantizado
    // (consume Random(1): 33 -> 188, residual tox 28 -> 160).
    {
        ScriptedRng rng({0, 0, 0, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "merciless", {"toxic", "tackle"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::BadlyPoisoned && b.Get(1).hp == 221);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 160 && CountEvents(b, EventType::Crit, 1) == 1);
        CHECK(rng.Empty());
    }
    // Sondas m1g2_compoundeyes_hit (Hypnosis 60 -> 78: raw 77 acierta; duerme 2) y _miss (78 falla).
    {
        ScriptedRng rng({77, 0});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, "compoundeyes", {"hypnosis"})},
                 std::vector<BattlePokemon>{Mon("blastoise", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::Sleep && b.Get(1).statusCounter == 2);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({78});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, "compoundeyes", {"hypnosis"})},
                 std::vector<BattlePokemon>{Mon("blastoise", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::None && b.FindEvent(EventType::Miss) != nullptr);
        CHECK(rng.Empty());
    }
    // Sondas m1g2_victorystar_hit (Hypnosis 60 -> 66: raw 65 acierta; duerme 2) y _miss (66 falla).
    {
        ScriptedRng rng({65, 0});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, "victorystar", {"hypnosis"})},
                 std::vector<BattlePokemon>{Mon("blastoise", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::Sleep && b.Get(1).statusCounter == 2);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({66});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, "victorystar", {"hypnosis"})},
                 std::vector<BattlePokemon>{Mon("blastoise", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::None && b.FindEvent(EventType::Miss) != nullptr);
        CHECK(rng.Empty());
    }
}

TEST(m1g2_abilities_d_entry_speed) {
    CcData& d = D();
    // Sonda m1g2_intrepidsword_once: +1 Atk al entrar la primera vez; al volver a entrar no se repite (Atk 0).
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "intrepidsword", {"splash"}), Mon("blastoise", 50, {"splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        CHECK(b.Get(0).speciesId == "mew" && b.Get(0).boosts[StatAtk] == 1);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).boosts[StatAtk] == 1);
        b.ChooseSwitch(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).speciesId == "blastoise" && b.Get(0).boosts[StatAtk] == 0);
        b.ChooseSwitch(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).speciesId == "mew" && b.Get(0).boosts[StatAtk] == 0);
        CHECK(rng.Empty());
    }
    // Sonda m1g2_dauntlessshield_once: +1 Def solo la primera entrada.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "dauntlessshield", {"splash"}), Mon("blastoise", 50, {"splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        CHECK(b.Get(0).boosts[StatDef] == 1);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseSwitch(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).speciesId == "blastoise" && b.Get(0).boosts[StatDef] == 0);
        b.ChooseSwitch(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).speciesId == "mew" && b.Get(0).boosts[StatDef] == 0);
        CHECK(rng.Empty());
    }
    // Sonda m1g2_supersweetsyrup_once: evasion -1 al rival la primera vez; al volver a entrar sigue en -1.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "supersweetsyrup", {"splash"}), Mon("blastoise", 50, {"splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        CHECK(b.Get(1).boosts[StatEvasion] == -1);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).boosts[StatEvasion] == -1);
        b.ChooseSwitch(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).speciesId == "blastoise" && b.Get(1).boosts[StatEvasion] == -1);
        b.ChooseSwitch(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).speciesId == "mew" && b.Get(1).boosts[StatEvasion] == -1);
        CHECK(rng.Empty());
    }
    // Sonda m1g2_speedboost: residual 28/2 +1 Vel por turno (T1 +1, T2 +2).
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "speedboost", {"splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).boosts[StatSpe] == 1);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).boosts[StatSpe] == 2);
        CHECK(rng.Empty());
    }
    // Sonda m1g2_speedboost_switch: Pikachu con Speed Boost entra por cambio voluntario en T2 (activeTurns 0:
    // no sube en el residual de T2); en el residual de T3 sube +1.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"splash"}), MonAb("pikachu", 50, "speedboost", {"splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // T1
        CHECK(b.Get(0).boosts[StatSpe] == 0);
        b.ChooseSwitch(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // T2: entra Pikachu
        CHECK(b.Get(0).speciesId == "pikachu" && b.Get(0).boosts[StatSpe] == 0);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // T3
        CHECK(b.Get(0).boosts[StatSpe] == 1);
        CHECK(rng.Empty());
    }
}

TEST(m1g2_abilities_data_flags) {
    CcData& d = D();
    // Las 47 habilidades L1 de la matriz existen en abilities.json.
    const char* l1[] = {
        "blaze", "defeatist", "dragonsmaw", "flareboost", "furcoat", "heatproof", "hustle", "icescales", "ironfist",
        "marvelscale", "megalauncher", "neuroforce", "overgrow", "prismarmor", "rockypayload", "sharpness", "skilllink",
        "sniper", "steelworker", "steelyspirit", "strongjaw", "swarm", "tintedlens", "torrent", "toxicboost", "transistor",
        "waterbubble", "bulletproof", "earlybird", "innerfocus", "pastelveil", "purifyingsalt", "regenerator", "soundproof",
        "sweetveil", "thermalexchange", "wellbakedbody", "battlearmor", "compoundeyes", "merciless", "shellarmor", "superluck",
        "victorystar", "dauntlessshield", "intrepidsword", "speedboost", "supersweetsyrup",
    };
    int l1Count = 0;
    for (const char* id : l1) {
        ++l1Count;
        CHECK(d.abilities.count(id) == 1);
    }
    CHECK(l1Count == 47);
    // Flags de movimiento parseados en MoveData.
    CHECK(d.Move("bulletseed").bullet && d.Move("aurasphere").bullet);
    CHECK(d.Move("hypervoice").sound && !d.Move("tackle").sound);
    CHECK(d.Move("drainpunch").punch && !d.Move("tackle").punch);
    CHECK(d.Move("crunch").bite && !d.Move("tackle").bite);
    CHECK(d.Move("waterpulse").pulse && d.Move("aurasphere").pulse && !d.Move("tackle").pulse);
    CHECK(d.Move("xscissor").slicing && !d.Move("tackle").slicing);
    CHECK(d.Move("spore").powder && d.Move("sleeppowder").powder && !d.Move("tackle").powder);
    CHECK(d.Move("tackle").contact && !d.Move("tackle").bullet);
}

// ---------------------------------------------------------------- M1h2/M1h3: objetos (segundo y tercer lote)

static std::vector<int> OneHitQueue(const MoveData& mv) {
    std::vector<int> q;
    if (mv.hasAccuracy) q.push_back(0);
    q.push_back(1);  // critico no (critMult 24)
    q.push_back(15); // randomizer
    const size_t nsec = !mv.secondaries.empty() ? mv.secondaries.size() : (mv.secondary.present ? 1 : 0);
    for (size_t i = 0; i < nsec; ++i) q.push_back(99);
    return q;
}

TEST(m1h2_type_boost_items) {
    CcData& d = D();
    auto run1 = [&](BattlePokemon a, BattlePokemon b, std::vector<int> q) {
        ScriptedRng rng(q);
        Battle bt(d, std::vector<BattlePokemon>{a}, std::vector<BattlePokemon>{b}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(rng.Empty());
        return bt.Get(1).hp;
    };
    // Sondas m1h2_*: cintas/placas/inciensos 1.2x (4915/4096) en BasePower prioridad 15.
    CHECK(run1(MonIt("charizard", 50, "", "charcoal", {"flamethrower"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15, 99}) == 174);
    CHECK(run1(Mon("charizard", 50, {"flamethrower"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15, 99}) == 184);
    CHECK(run1(MonIt("scizor", 50, "technician", "metalcoat", {"bulletpunch"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15}) == 163);
    CHECK(run1(MonAb("scizor", 50, "technician", {"bulletpunch"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15}) == 175);
    CHECK(run1(MonIt("scizor", 50, "swarm", "metalcoat", {"bulletpunch"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15}) == 186);
    CHECK(run1(MonAb("scizor", 50, "swarm", {"bulletpunch"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15}) == 193);
    // Muscle Band (prioridad 16, 4505) ya entra en el mismo orden que las cintas (15).
    CHECK(run1(MonIt("scizor", 50, "technician", "muscleband", {"bulletpunch"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15}) == 168);
    // Placa Pixie: 1.2x para cualquier portador (Mew Dazzling Gleam).
    CHECK(run1(MonIt("mew", 50, "", "pixieplate", {"dazzlinggleam"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15}) == 201);
    CHECK(run1(Mon("mew", 50, {"dazzlinggleam"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15}) == 207);
    CHECK(run1(MonIt("mew", 50, "", "magnet", {"thunderbolt"}), Mon("blastoise", 50, {"splash"}), {0, 1, 15, 99}) == 76);
    CHECK(run1(Mon("mew", 50, {"thunderbolt"}), Mon("blastoise", 50, {"splash"}), {0, 1, 15, 99}) == 86);
    CHECK(run1(MonIt("mew", 50, "", "silkscarf", {"tackle"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15}) == 209);
    CHECK(run1(MonIt("mew", 50, "", "softsand", {"earthquake"}), Mon("blastoise", 50, {"splash"}), {0, 1, 15}) == 109);
    CHECK(run1(MonIt("mew", 50, "", "spelltag", {"shadowball"}), Mon("blastoise", 50, {"splash"}), {0, 1, 15, 99}) == 119);
    CHECK(run1(Mon("mew", 50, {"shadowball"}), Mon("blastoise", 50, {"splash"}), {0, 1, 15, 99}) == 125);
    CHECK(run1(MonIt("mew", 50, "", "oddincense", {"psychic"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15, 99}) == 178);
    CHECK(run1(Mon("mew", 50, {"psychic"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15, 99}) == 187);
    CHECK(run1(MonIt("mew", 50, "", "rockincense", {"rockslide"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15, 99}) == 187);
    CHECK(run1(Mon("mew", 50, {"rockslide"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15, 99}) == 195);
    CHECK(run1(MonIt("mew", 50, "", "roseincense", {"energyball"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15, 99}) == 197);
    CHECK(run1(MonIt("mew", 50, "", "seaincense", {"surf"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15}) == 197);
    CHECK(run1(MonIt("mew", 50, "", "waveincense", {"watergun"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15}) == 218);
    // Datos: flags isBerry/isGem/boosts e itemUser cargados.
    CHECK(d.items.at("charcoal").isGem == false && d.items.at("charcoal").isBerry == false);
    CHECK(d.items.at("occaberry").isBerry && !d.items.at("occaberry").isGem);
    CHECK(d.items.at("normalgem").isGem && d.items.at("normalgem").boosts.empty());
    CHECK(d.items.at("weaknesspolicy").boosts.at("atk") == 2 && d.items.at("weaknesspolicy").boosts.at("spa") == 2);
    CHECK(d.items.at("throatspray").boosts.at("spa") == 1 && d.items.at("adrenalineorb").boosts.at("spe") == 1);
    CHECK(d.items.at("lightball").itemUser.size() == 16 && d.items.at("leek").itemUser.size() == 3);
    CHECK(d.Move("spore").powder && d.Move("hypervoice").sound && d.Move("icepunch").punch);
}

TEST(m1h2_orbs_and_masks) {
    CcData& d = D();
    auto run1 = [&](BattlePokemon a, BattlePokemon b, std::vector<int> q) {
        ScriptedRng rng(q);
        Battle bt(d, std::vector<BattlePokemon>{a}, std::vector<BattlePokemon>{b}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(rng.Empty());
        return bt.Get(1).hp;
    };
    // Sondas m1h2_adamantorb_*, m1h2_lustrous*, m1h2_griseous*, m1h2_souldew*, m1h2_*mask*.
    CHECK(run1(MonIt("dialga", 50, "", "adamantorb", {"dragonclaw"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15}) == 145);
    CHECK(run1(Mon("dialga", 50, {"dragonclaw"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15}) == 160);
    CHECK(run1(MonIt("mew", 50, "", "adamantorb", {"dragonclaw"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15}) == 192);
    // Adamant Orb solo potencia Acero/Dragon: Flamethrower de Dialga no cambia (190 con y sin orbe).
    CHECK(run1(MonIt("dialga", 50, "", "adamantorb", {"flamethrower"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15, 99}) == 190);
    CHECK(run1(Mon("dialga", 50, {"flamethrower"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15, 99}) == 190);
    CHECK(run1(MonIt("dialga", 50, "", "adamantcrystal", {"dragonclaw"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15}) == 145);
    CHECK(run1(MonIt("palkia", 50, "", "lustrousorb", {"surf"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15}) == 154);
    CHECK(run1(MonIt("palkia", 50, "", "lustrousglobe", {"surf"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15}) == 154);
    // Giratina-Origin (SpA 120) y Giratina (SpA 100) comparten num 487: el orbe potencia a ambos.
    CHECK(run1(MonIt("giratinaorigin", 50, "", "griseousorb", {"shadowball"}), Mon("blastoise", 50, {"splash"}), {0, 1, 15, 99}) == 93);
    CHECK(run1(MonIt("giratina", 50, "", "griseouscore", {"shadowball"}), Mon("blastoise", 50, {"splash"}), {0, 1, 15, 99}) == 102);
    // Soul Dew: Latios/Latias, Psiquico/Dragon (1.2x en gen9).
    CHECK(run1(MonIt("latios", 50, "", "souldew", {"dragonpulse"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15}) == 168);
    CHECK(run1(Mon("latios", 50, {"dragonpulse"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15}) == 178);
    // Mascaras: solo la forma concreta de Ogerpon (Teal con mascara no recibe el 1.2x).
    CHECK(run1(MonIt("ogerponwellspring", 50, "", "wellspringmask", {"tackle"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15}) == 205);
    CHECK(run1(Mon("ogerponwellspring", 50, {"tackle"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15}) == 210);
    CHECK(run1(MonIt("ogerpon", 50, "", "wellspringmask", {"tackle"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15}) == 210);
    CHECK(run1(MonIt("ogerponhearthflame", 50, "", "hearthflamemask", {"tackle"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15}) == 205);
    CHECK(run1(Mon("ogerponhearthflame", 50, {"tackle"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15}) == 210);
    CHECK(run1(MonIt("ogerponcornerstone", 50, "", "cornerstonemask", {"tackle"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15}) == 205);
    CHECK(run1(Mon("ogerponcornerstone", 50, {"tackle"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15}) == 210);
}

TEST(m1h2_resist_berries) {
    CcData& d = D();
    auto run1 = [&](BattlePokemon a, BattlePokemon b, std::vector<int> q) {
        ScriptedRng rng(q);
        Battle bt(d, std::vector<BattlePokemon>{a}, std::vector<BattlePokemon>{b}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(rng.Empty());
        return bt;
    };
    // Goldens de sonda Showdown.
    {
        Battle bt = run1(Mon("charizard", 50, {"flamethrower"}), MonIt("scizor", 50, "", "occaberry", {"splash"}), {0, 1, 15, 99});
        CHECK(bt.Get(1).hp == 11 && bt.Get(1).itemId.empty());
        Battle bt2 = run1(Mon("charizard", 50, {"flamethrower"}), MonIt("snorlax", 50, "", "occaberry", {"splash"}), {0, 1, 15, 99});
        CHECK(bt2.Get(1).hp == 184 && bt2.Get(1).itemId == "occaberry");
        Battle bt3 = run1(Mon("charizard", 50, {"ember"}), MonIt("scizor", 50, "", "occaberry", {"splash"}), {0, 0, 15, 99});
        CHECK(bt3.Get(1).hp == 55 && bt3.Get(1).itemId.empty()); // critico x0.5, baya consumida
        Battle bt4 = run1(Mon("mew", 50, {"tackle"}), MonIt("snorlax", 50, "", "chilanberry", {"splash"}), {0, 1, 15});
        CHECK(bt4.Get(1).hp == 224 && bt4.Get(1).itemId.empty());
        Battle bt5 = run1(Mon("mew", 50, {"tackle"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15});
        CHECK(bt5.Get(1).hp == 213);
        Battle bt6 = run1(Mon("mew", 50, {"tackle"}), MonIt("aggron", 50, "", "chilanberry", {"splash"}), {0, 1, 15});
        CHECK(bt6.Get(1).hp == 144 && bt6.Get(1).itemId.empty());
        Battle bt7 = run1(Mon("mew", 50, {"tackle"}), Mon("aggron", 50, {"splash"}), {0, 1, 15});
        CHECK(bt7.Get(1).hp == 143);
        Battle bt8 = run1(Mon("mew", 50, {"iciclespear"}), MonIt("dragonite", 50, "", "yacheberry", {"splash"}), {0, 0, 1, 15, 1, 15});
        CHECK(bt8.Get(1).hp == 100 && bt8.Get(1).itemId.empty());
        Battle bt9 = run1(Mon("mew", 50, {"iciclespear"}), Mon("dragonite", 50, {"splash"}), {0, 0, 1, 15, 1, 15});
        CHECK(bt9.Get(1).hp == 78);
        // Hielo x0.5 (Agua) * x2 (Tierra) = neutro (typeMod 0): Yache no se consume.
        Battle bt10 = run1(Mon("mew", 50, {"icebeam"}), MonIt("quagsire", 50, "", "yacheberry", {"splash"}), {0, 1, 15, 99});
        CHECK(bt10.Get(1).hp == 122 && bt10.Get(1).itemId == "yacheberry");
        // Dano fijo: no pasa por ModifyDamage -> Chilan intacta.
        Battle bt11 = run1(Mon("mew", 50, {"seismictoss"}), MonIt("snorlax", 50, "", "chilanberry", {"splash"}), {0});
        CHECK(bt11.Get(1).hp == 185 && bt11.Get(1).itemId == "chilanberry");
    }
    // Las 18 bayas: cada una reduce y se consume con su tipo (y solo con el) en un golpe supereficaz.
    struct BerryCase { const char* berry; const char* move; const char* def; };
    static const BerryCase cases[] = {
        {"occaberry", "flamethrower", "scizor"}, {"passhoberry", "watergun", "charizard"},
        {"wacanberry", "thunderbolt", "blastoise"}, {"rindoberry", "energyball", "blastoise"},
        {"yacheberry", "icebeam", "dragonite"}, {"chopleberry", "brickbreak", "snorlax"},
        {"kebiaberry", "sludgebomb", "clefable"}, {"shucaberry", "earthquake", "aggron"},
        {"cobaberry", "airslash", "venusaur"}, {"payapaberry", "psychic", "machamp"},
        {"tangaberry", "bugbuzz", "slowbro"}, {"chartiberry", "rockslide", "charizard"},
        {"kasibberry", "shadowball", "slowbro"}, {"habanberry", "dragonclaw", "dragonite"},
        {"colburberry", "crunch", "slowbro"}, {"babiriberry", "ironhead", "clefable"},
        {"roseliberry", "dazzlinggleam", "dragonite"}, {"chilanberry", "tackle", "snorlax"},
    };
    for (const BerryCase& bc : cases) {
        CHECK(d.items.at(bc.berry).isBerry);
        const MoveData& mv = d.Move(bc.move);
        std::vector<int> q = OneHitQueue(mv);
        ScriptedRng rng(q);
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 5, {bc.move})},
                 std::vector<BattlePokemon>{MonIt(bc.def, 50, "", bc.berry, {"splash"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(bt.Get(1).itemId.empty());
        CHECK(bt.Get(1).hp < bt.Get(1).stats[StatHp]);
        CHECK(rng.Empty());
        // Un movimiento de otro tipo (Tackle) no la consume (salvo Chilan, que es Normal).
        ScriptedRng rng2({0, 1, 15});
        Battle bt2(d, std::vector<BattlePokemon>{Mon("mew", 50, {"tackle"})},
                   std::vector<BattlePokemon>{MonIt("snorlax", 50, "", bc.berry, {"splash"})}, rng2);
        bt2.Start();
        bt2.ChooseMove(0, 0);
        bt2.ChooseMove(1, 0);
        bt2.Step();
        if (std::string(bc.berry) == "chilanberry") CHECK(bt2.Get(1).itemId.empty());
        else CHECK(bt2.Get(1).itemId == bc.berry);
        CHECK(rng2.Empty());
    }
}

TEST(m1h2_gems) {
    CcData& d = D();
    auto run = [&](BattlePokemon a, BattlePokemon b, std::vector<int> q) {
        ScriptedRng rng(q);
        Battle bt(d, std::vector<BattlePokemon>{a}, std::vector<BattlePokemon>{b}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(rng.Empty());
        return bt;
    };
    // Sondas m1h2_*gem*: la gema se consume en TryPrimaryHit y el volatil potencia todo el movimiento (multigolpe).
    {
        Battle bt = run(MonIt("mew", 50, "", "normalgem", {"doublehit"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15, 1, 15});
        CHECK(bt.Get(1).hp == 185 && bt.Get(0).itemId.empty());
        Battle bt2 = run(Mon("mew", 50, {"doublehit"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15, 1, 15});
        CHECK(bt2.Get(1).hp == 197);
        Battle bt3 = run(MonIt("mew", 50, "", "normalgem", {"tackle"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15});
        CHECK(bt3.Get(1).hp == 207 && bt3.Get(0).itemId.empty());
        // Inmunidad de tipo: no se consume ni hay tiradas.
        Battle bt4 = run(MonIt("mew", 50, "", "normalgem", {"tackle"}), Mon("gengar", 50, {"splash"}), {});
        CHECK(bt4.Get(1).hp == 135 && bt4.Get(0).itemId == "normalgem");
        // Fallo de precision: no se consume.
        Battle bt5 = run(MonIt("mew", 50, "", "normalgem", {"doublehit"}), Mon("snorlax", 50, {"splash"}), {99});
        CHECK(bt5.Get(1).hp == 235 && bt5.Get(0).itemId == "normalgem");
        // Dos turnos: T1 con gema (41), T2 sin gema (32) frente a no-item 32+32.
        ScriptedRng rng({0, 1, 15, 99, 0, 1, 15, 99});
        Battle bt6(d, std::vector<BattlePokemon>{MonIt("mew", 50, "", "firegem", {"flamethrower"})},
                   std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        bt6.Start();
        bt6.ChooseMove(0, 0);
        bt6.ChooseMove(1, 0);
        bt6.Step();
        CHECK(bt6.Get(1).hp == 194 && bt6.Get(0).itemId.empty());
        bt6.ChooseMove(0, 0);
        bt6.ChooseMove(1, 0);
        bt6.Step();
        CHECK(bt6.Get(1).hp == 162);
        CHECK(rng.Empty());
        ScriptedRng rng2({0, 1, 15, 99, 0, 1, 15, 99});
        Battle bt7(d, std::vector<BattlePokemon>{Mon("mew", 50, {"flamethrower"})},
                   std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng2);
        bt7.Start();
        for (int t = 0; t < 2; ++t) {
            bt7.ChooseMove(0, 0);
            bt7.ChooseMove(1, 0);
            bt7.Step();
        }
        CHECK(bt7.Get(1).hp == 171);
        CHECK(rng2.Empty());
    }
    // Las 18 gemas se consumen con su tipo (y no con Tackle si no son Normal).
    struct GemCase { const char* gem; const char* move; const char* def; };
    static const GemCase gemCases[] = {
        {"normalgem", "tackle", "snorlax"}, {"firegem", "flamethrower", "snorlax"}, {"watergem", "watergun", "snorlax"},
        {"electricgem", "thunderbolt", "snorlax"}, {"grassgem", "energyball", "snorlax"}, {"icegem", "icebeam", "snorlax"},
        {"fightinggem", "brickbreak", "snorlax"}, {"poisongem", "sludgebomb", "snorlax"}, {"groundgem", "earthquake", "snorlax"},
        {"flyinggem", "airslash", "snorlax"}, {"psychicgem", "psychic", "snorlax"}, {"buggem", "bugbuzz", "snorlax"},
        {"rockgem", "rockslide", "snorlax"}, {"ghostgem", "shadowball", "blastoise"}, {"dragongem", "dragonclaw", "snorlax"},
        {"darkgem", "crunch", "snorlax"}, {"steelgem", "ironhead", "snorlax"}, {"fairygem", "dazzlinggleam", "snorlax"},
    };
    for (const GemCase& gc : gemCases) {
        CHECK(d.items.at(gc.gem).isGem);
        const MoveData& mv = d.Move(gc.move);
        ScriptedRng rng(OneHitQueue(mv));
        Battle bt(d, std::vector<BattlePokemon>{MonIt("mew", 50, "", gc.gem, {gc.move})},
                 std::vector<BattlePokemon>{Mon(gc.def, 50, {"splash"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(bt.Get(0).itemId.empty());
        CHECK(bt.Get(1).hp < bt.Get(1).stats[StatHp]);
        CHECK(rng.Empty());
        if (std::string(gc.gem) != "normalgem") {
            ScriptedRng rng2({0, 1, 15});
            Battle bt2(d, std::vector<BattlePokemon>{MonIt("mew", 50, "", gc.gem, {"tackle"})},
                      std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng2);
            bt2.Start();
            bt2.ChooseMove(0, 0);
            bt2.ChooseMove(1, 0);
            bt2.Step();
            CHECK(bt2.Get(0).itemId == gc.gem);
            CHECK(rng2.Empty());
        }
    }
}

TEST(m1h3_stat_and_heal_berries) {
    CcData& d = D();
    auto splashTurn = [&](BattlePokemon a, BattlePokemon b, std::vector<int> q) {
        ScriptedRng rng(q);
        Battle bt(d, std::vector<BattlePokemon>{a}, std::vector<BattlePokemon>{b}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(rng.Empty());
        return bt;
    };
    // Umbrales exactos con maxPS 235: mitad 117 (si) / 118 (no); cuarto 58 / 59.
    {
        ScriptedRng rn({});
        Battle b1(d, std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "oranberry", {"splash"})},
                   std::vector<BattlePokemon>{Mon("mew", 50, {"splash"})}, rn);
        b1.Start();
        b1.Mutable(0).hp = 117;
        b1.ChooseMove(0, 0);
        b1.ChooseMove(1, 0);
        b1.Step();
        CHECK(b1.Get(0).hp == 127 && b1.Get(0).itemId.empty() && rn.Empty());
        ScriptedRng rn2({});
        Battle b2(d, std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "oranberry", {"splash"})},
                   std::vector<BattlePokemon>{Mon("mew", 50, {"splash"})}, rn2);
        b2.Start();
        b2.Mutable(0).hp = 118;
        b2.ChooseMove(0, 0);
        b2.ChooseMove(1, 0);
        b2.Step();
        CHECK(b2.Get(0).hp == 118 && b2.Get(0).itemId == "oranberry" && rn2.Empty());
        ScriptedRng rs({});
        Battle s1(d, std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "sitrusberry", {"splash"})},
                   std::vector<BattlePokemon>{Mon("mew", 50, {"splash"})}, rs);
        s1.Start();
        s1.Mutable(0).hp = 117;
        s1.ChooseMove(0, 0);
        s1.ChooseMove(1, 0);
        s1.Step();
        CHECK(s1.Get(0).hp == 175 && s1.Get(0).itemId.empty() && rs.Empty());
        ScriptedRng rs2({});
        Battle s2(d, std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "sitrusberry", {"splash"})},
                   std::vector<BattlePokemon>{Mon("mew", 50, {"splash"})}, rs2);
        s2.Start();
        s2.Mutable(0).hp = 118;
        s2.ChooseMove(0, 0);
        s2.ChooseMove(1, 0);
        s2.Step();
        CHECK(s2.Get(0).hp == 118 && s2.Get(0).itemId == "sitrusberry" && rs2.Empty());
    }
    // Aguav: 4 Seismic Toss -> 35 -> come -> 113 (cura floor(235/3)=78).
    {
        ScriptedRng rng({0, 0, 0, 0});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"seismictoss"})},
                  std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "aguavberry", {"splash"})}, rng);
        bt.Start();
        for (int t = 0; t < 4; ++t) {
            bt.ChooseMove(0, 0);
            bt.ChooseMove(1, 0);
            bt.Step();
            if (t < 3) CHECK(bt.Get(1).hp == 185 - 50 * t);
        }
        CHECK(bt.Get(1).hp == 113 && bt.Get(1).itemId.empty());
        CHECK(rng.Empty());
    }
    // Figy con naturaleza Modest (-Atk): T4 come, cura 78 y se confunde (Random(2,6) raw 0 => 2); su accion
    // en el mismo turno: 33% raw 0 -> autogolpe 26 -> 87.
    {
        ScriptedRng rng({0, 0, 0, 0, 0, 0, 0});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"seismictoss"})},
                  std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "figyberry", {"splash"}, "modest")}, rng);
        bt.Start();
        for (int t = 0; t < 3; ++t) {
            bt.ChooseMove(0, 0);
            bt.ChooseMove(1, 0);
            bt.Step();
        }
        CHECK(bt.Get(1).hp == 85);
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(bt.Get(1).hp == 87 && bt.Get(1).itemId.empty() && bt.Get(1).confused);
        CHECK(rng.Empty());
    }
    // Figy con Own Tempo: cura igual (113) y bloquea confusion sin consumir Random(2,6).
    {
        ScriptedRng rng({0, 0, 0, 0});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"seismictoss"})},
                  std::vector<BattlePokemon>{MonIt("snorlax", 50, "owntempo", "figyberry", {"splash"}, "modest")}, rng);
        bt.Start();
        for (int t = 0; t < 4; ++t) {
            bt.ChooseMove(0, 0);
            bt.ChooseMove(1, 0);
            bt.Step();
        }
        CHECK(bt.Get(1).hp == 113 && bt.Get(1).itemId.empty() && !bt.Get(1).confused);
        CHECK(rng.Empty());
    }
    // Naturalezas de las 5 bayas curativas: coincide minus -> confusion; si no, no.
    struct HealNature { const char* berry; const char* confuseNature; const char* safeNature; };
    static const HealNature healNatures[] = {
        {"aguavberry", "lax", "modest"}, {"wikiberry", "adamant", "mild"}, {"magoberry", "brave", "timid"},
        {"figyberry", "modest", "lax"}, {"iapapaberry", "mild", "brave"},
    };
    for (const HealNature& hn : healNatures) {
        {
            ScriptedRng rng({0, 99}); // confusion Random(2,6) raw 0 -> 2; luego chequeo 33% raw 99 (no autogolpe)
            Battle bt(d, std::vector<BattlePokemon>{MonIt("snorlax", 50, "", hn.berry, {"splash"}, hn.confuseNature)},
                      std::vector<BattlePokemon>{Mon("mew", 50, {"splash"})}, rng);
            bt.Start();
            bt.Mutable(0).hp = 30;
            bt.ChooseMove(0, 0);
            bt.ChooseMove(1, 0);
            bt.Step();
            CHECK(bt.Get(0).hp == 108 && bt.Get(0).itemId.empty());
            CHECK(bt.Get(0).confused);
            CHECK(rng.Empty());
        }
        {
            ScriptedRng rng({});
            Battle bt(d, std::vector<BattlePokemon>{MonIt("snorlax", 50, "", hn.berry, {"splash"}, hn.safeNature)},
                      std::vector<BattlePokemon>{Mon("mew", 50, {"splash"})}, rng);
            bt.Start();
            bt.Mutable(0).hp = 30;
            bt.ChooseMove(0, 0);
            bt.ChooseMove(1, 0);
            bt.Step();
            CHECK(bt.Get(0).hp == 108 && bt.Get(0).itemId.empty() && !bt.Get(0).confused);
            CHECK(rng.Empty());
        }
    }
    // Starf: cuarto -> Random(5) decide stat (+2): raw 0 Atk, raw 1 Def; todo a +6 no tira y se consume igual.
    {
        ScriptedRng rng({0, 0, 0, 0, 0});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"seismictoss"})},
                  std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "starfberry", {"splash"})}, rng);
        bt.Start();
        for (int t = 0; t < 4; ++t) {
            bt.ChooseMove(0, 0);
            bt.ChooseMove(1, 0);
            bt.Step();
        }
        CHECK(bt.Get(1).hp == 35 && bt.Get(1).boosts[StatAtk] == 2 && bt.Get(1).itemId.empty());
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({0, 0, 0, 0, 1});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"seismictoss"})},
                  std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "starfberry", {"splash"})}, rng);
        bt.Start();
        for (int t = 0; t < 4; ++t) {
            bt.ChooseMove(0, 0);
            bt.ChooseMove(1, 0);
            bt.Step();
        }
        CHECK(bt.Get(1).hp == 35 && bt.Get(1).boosts[StatDef] == 2 && bt.Get(1).itemId.empty());
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({});
        Battle bt(d, std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "starfberry", {"splash"})},
                  std::vector<BattlePokemon>{Mon("mew", 50, {"splash"})}, rng);
        bt.Start();
        for (int i = StatAtk; i < BoostCount; ++i) bt.Mutable(0).boosts[i] = 6;
        bt.Mutable(0).hp = 30;
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(bt.Get(0).itemId.empty());
        for (int i = StatAtk; i < BoostCount; ++i) CHECK(bt.Get(0).boosts[i] == 6);
        CHECK(rng.Empty());
    }
    // Lansat: come al cuarto -> focusenergy (+2 critRatio): Tackle tira Random(2) (raw 0 crit) -> Mew 136.
    {
        ScriptedRng rng({0, 0, 15});
        Battle bt(d, std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "lansatberry", {"tackle"})},
                  std::vector<BattlePokemon>{Mon("mew", 50, {"splash"})}, rng);
        bt.Start();
        bt.Mutable(0).hp = 30;
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(bt.Get(0).focusEnergy && bt.Get(0).itemId.empty());
        CHECK(bt.Get(1).hp == 136);
        CHECK(rng.Empty());
    }
    // Focus Energy (movimiento) activa el mismo volatil.
    {
        ScriptedRng rng({});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"focusenergy"})},
                  std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(bt.Get(0).focusEnergy);
        CHECK(rng.Empty());
    }
    // Leppa: al gastar el ultimo PP, el Update posterior restaura 10 PP (tope = pp base del motor).
    {
        ScriptedRng rng({0, 1, 15});
        Battle bt(d, std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "leppaberry", {"tackle"})},
                  std::vector<BattlePokemon>{Mon("mew", 50, {"splash"})}, rng);
        bt.Start();
        bt.Mutable(0).pp[0] = 1;
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(bt.Get(0).pp[0] == 10 && bt.Get(0).itemId.empty());
        CHECK(bt.Get(1).hp == 150);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({});
        Battle bt(d, std::vector<BattlePokemon>{MonIt("mew", 50, "", "leppaberry", {"recover"})},
                  std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        bt.Start();
        bt.Mutable(0).pp[0] = 0;
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(bt.Get(0).pp[0] == 5 && bt.Get(0).itemId.empty()); // 5 PP base en el motor; min(0+10, 5)
        CHECK(rng.Empty());
    }
    // Kee/Maranga: se disparan en AfterMoveSecondary (una vez por movimiento, no por golpe).
    {
        Battle bt = splashTurn(Mon("mew", 50, {"tackle"}), MonIt("snorlax", 50, "", "keeberry", {"splash"}), {0, 1, 15});
        CHECK(bt.Get(1).hp == 213 && bt.Get(1).boosts[StatDef] == 1 && bt.Get(1).itemId.empty());
        Battle bt2 = splashTurn(Mon("mew", 50, {"watergun"}), MonIt("snorlax", 50, "", "keeberry", {"splash"}), {0, 1, 15});
        CHECK(bt2.Get(1).hp == 220 && bt2.Get(1).boosts[StatDef] == 0 && bt2.Get(1).itemId == "keeberry");
        Battle bt3 = splashTurn(Mon("mew", 50, {"watergun"}), MonIt("snorlax", 50, "", "marangaberry", {"splash"}), {0, 1, 15});
        CHECK(bt3.Get(1).hp == 220 && bt3.Get(1).boosts[StatSpd] == 1 && bt3.Get(1).itemId.empty());
        Battle bt4 = splashTurn(Mon("mew", 50, {"tackle"}), MonIt("snorlax", 50, "", "marangaberry", {"splash"}), {0, 1, 15});
        CHECK(bt4.Get(1).hp == 213 && bt4.Get(1).boosts[StatSpd] == 0 && bt4.Get(1).itemId == "marangaberry");
        Battle bt5 = splashTurn(Mon("mew", 50, {"bulletseed"}), MonIt("snorlax", 50, "", "keeberry", {"splash"}), {0, 0, 1, 15, 1, 15});
        CHECK(bt5.Get(1).hp == 207 && bt5.Get(1).boosts[StatDef] == 1 && bt5.Get(1).itemId.empty());
        // Dano fijo (Seismic Toss es Fisico): Kee se activa si el objetivo sobrevive.
        Battle bt6 = splashTurn(Mon("mew", 50, {"seismictoss"}), MonIt("snorlax", 50, "", "keeberry", {"splash"}), {0});
        CHECK(bt6.Get(1).hp == 185 && bt6.Get(1).boosts[StatDef] == 1 && bt6.Get(1).itemId.empty());
    }
}

TEST(m1h3_status_berries) {
    CcData& d = D();
    auto run = [&](const char* attackerMove, const char* item, std::vector<int> q) {
        ScriptedRng rng(q);
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {attackerMove})},
                  std::vector<BattlePokemon>{MonIt("snorlax", 50, "", item, {"tackle"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(rng.Empty());
        return bt;
    };
    // Sondas m1h3_chesto_spore / cheri_twave / rawst_wisp / pecha_toxic / persim_confuse / aspear_icebeam.
    {
        Battle b = run("spore", "chestoberry", {0, 0, 0, 1, 15});
        CHECK(b.Get(1).status == Status::None && b.Get(1).itemId.empty() && b.Get(0).hp == 150);
        Battle b2 = run("thunderwave", "cheriberry", {0, 0, 1, 15});
        CHECK(b2.Get(1).status == Status::None && b2.Get(1).itemId.empty() && b2.Get(0).hp == 150);
        Battle b3 = run("willowisp", "rawstberry", {0, 0, 1, 15});
        CHECK(b3.Get(1).status == Status::None && b3.Get(1).itemId.empty() && b3.Get(0).hp == 150);
        Battle b4 = run("toxic", "pechaberry", {0, 0, 1, 15});
        CHECK(b4.Get(1).status == Status::None && b4.Get(1).itemId.empty() && b4.Get(0).hp == 150);
        Battle b5 = run("confuseray", "persimberry", {0, 0, 0, 1, 15});
        CHECK(!b5.Get(1).confused && b5.Get(1).itemId.empty() && b5.Get(0).hp == 150);
        Battle b6 = run("icebeam", "aspearberry", {0, 1, 15, 0, 0, 1, 15});
        CHECK(b6.Get(1).status == Status::None && b6.Get(1).itemId.empty() && b6.Get(0).hp == 150);
        CHECK(b6.Get(1).hp == 203);
        CHECK(b6.FindEvent(EventType::StatusCured) != nullptr);
    }
    // Baya de estado equivocada no cura ni se consume (Rawst con paralisis).
    {
        ScriptedRng rng({0, 1}); // Thunder Wave acc 0; Snorlax intenta Splash y tira paralisis total (raw 1: no)
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"thunderwave"})},
                  std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "rawstberry", {"splash"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(bt.Get(1).status == Status::Paralysis && bt.Get(1).itemId == "rawstberry");
        CHECK(rng.Empty());
    }
}

TEST(m1h3_herbs_cloak_goggles_amulet) {
    CcData& d = D();
    auto run = [&](BattlePokemon a, BattlePokemon b, std::vector<int> q) {
        ScriptedRng rng(q);
        Battle bt(d, std::vector<BattlePokemon>{a}, std::vector<BattlePokemon>{b}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(rng.Empty());
        return bt;
    };
    // --- White Herb ---
    {
        Battle bt = run(MonIt("mew", 50, "", "whiteherb", {"closecombat"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15, 0});
        CHECK(bt.Get(1).hp == 107);
        CHECK(bt.Get(0).boosts[StatDef] == 0 && bt.Get(0).boosts[StatSpd] == 0 && bt.Get(0).itemId.empty());
    }
    { // Overheat T1 restaura SpA; T2 sin hierba queda -2 (mismo dano ambos turnos: 45).
        ScriptedRng rng({0, 1, 15, 0, 0, 1, 15, 0});
        Battle bt(d, std::vector<BattlePokemon>{MonIt("mew", 50, "", "whiteherb", {"overheat"})},
                  std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(bt.Get(1).hp == 190 && bt.Get(0).boosts[StatSpa] == 0 && bt.Get(0).itemId.empty());
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(bt.Get(1).hp == 145 && bt.Get(0).boosts[StatSpa] == -2);
        CHECK(rng.Empty());
    }
    { // Growl rival: White Herb restaura antes de que Snorlax actue (Tackle a Atk 0 -> Mew 150).
        Battle bt = run(Mon("mew", 50, {"growl"}), MonIt("snorlax", 50, "", "whiteherb", {"tackle"}), {0, 0, 1, 15});
        CHECK(bt.Get(1).boosts[StatAtk] == 0 && bt.Get(1).itemId.empty() && bt.Get(0).hp == 150);
    }
    { // Sticky Web al entrar: -1 Vel -> White Herb -> 0 y consumida.
        ScriptedRng rng({});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"stickyweb", "splash"})},
                  std::vector<BattlePokemon>{Mon("pikachu", 50, {"splash"}), MonIt("snorlax", 50, "", "whiteherb", {"splash"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        bt.ChooseMove(0, 1);
        bt.ChooseSwitch(1, 1);
        bt.Step();
        CHECK(bt.Get(1).speciesId == "snorlax" && bt.Get(1).boosts[StatSpe] == 0 && bt.Get(1).itemId.empty());
        CHECK(rng.Empty());
    }
    { // Cambio del rival a Arcanine (Intimidate): -1 Atk -> White Herb -> 0 antes de que actue Snorlax.
        ScriptedRng rng({0, 1, 15});
        Battle bt(d, std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "whiteherb", {"tackle", "splash"})},
                  std::vector<BattlePokemon>{Mon("pikachu", 50, {"splash"}), MonAb("arcanine", 50, "intimidate", {"splash"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 1);
        bt.ChooseMove(1, 0);
        bt.Step();
        bt.ChooseMove(0, 0);
        bt.ChooseSwitch(1, 1);
        bt.Step();
        CHECK(bt.Get(0).boosts[StatAtk] == 0 && bt.Get(0).itemId.empty());
        CHECK(bt.Get(1).speciesId == "arcanine" && bt.Get(1).hp == 135);
        CHECK(rng.Empty());
    }
    { // Lider inicial: Intimidate rival -> White Herb restaura y se consume; control sin hierba queda -1.
        ScriptedRng rng({});
        Battle bt(d, std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "whiteherb", {"splash"})},
                  std::vector<BattlePokemon>{MonAb("arcanine", 50, "intimidate", {"splash"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(bt.Get(0).boosts[StatAtk] == 0 && bt.Get(0).itemId.empty());
        CHECK(rng.Empty());
        ScriptedRng rng2({});
        Battle bt2(d, std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})},
                   std::vector<BattlePokemon>{MonAb("arcanine", 50, "intimidate", {"splash"})}, rng2);
        bt2.Start();
        bt2.ChooseMove(0, 0);
        bt2.ChooseMove(1, 0);
        bt2.Step();
        CHECK(bt2.Get(0).boosts[StatAtk] == -1);
        CHECK(rng2.Empty());
    }
    // --- Mirror Herb ---
    { // Copia Swords Dance (+2 Atk) tras el movimiento del rival y se consume.
        Battle bt = run(MonIt("snorlax", 50, "", "mirrorherb", {"splash"}), Mon("mew", 50, {"swordsdance"}), {});
        CHECK(bt.Get(0).boosts[StatAtk] == 2 && bt.Get(0).itemId.empty());
    }
    { // Dragon Dance: copia +1 Atk y +1 Vel.
        Battle bt = run(MonIt("snorlax", 50, "", "mirrorherb", {"splash"}), Mon("mew", 50, {"dragondance"}), {});
        CHECK(bt.Get(0).boosts[StatAtk] == 1 && bt.Get(0).boosts[StatSpe] == 1 && bt.Get(0).itemId.empty());
    }
    { // Subidas propias: no se copian ni consume.
        Battle bt = run(MonIt("snorlax", 50, "", "mirrorherb", {"swordsdance"}), Mon("mew", 50, {"splash"}), {});
        CHECK(bt.Get(0).boosts[StatAtk] == 2 && bt.Get(0).itemId == "mirrorherb");
    }
    { // Sticky Web (bajada): no copia ni consume.
        ScriptedRng rng({});
        Battle bt(d, std::vector<BattlePokemon>{Mon("pikachu", 50, {"splash"}), MonIt("snorlax", 50, "", "mirrorherb", {"splash"})},
                  std::vector<BattlePokemon>{Mon("mew", 50, {"stickyweb", "splash"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        bt.ChooseSwitch(0, 1);
        bt.ChooseMove(1, 1);
        bt.Step();
        CHECK(bt.Get(0).speciesId == "snorlax" && bt.Get(0).boosts[StatSpe] == -1 && bt.Get(0).itemId == "mirrorherb");
        CHECK(rng.Empty());
    }
    { // Al tope +6: consume igualmente y el boost queda en +0.
        ScriptedRng rng({});
        Battle bt(d, std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "mirrorherb", {"swordsdance", "splash"})},
                  std::vector<BattlePokemon>{Mon("mew", 50, {"splash", "swordsdance"})}, rng);
        bt.Start();
        for (int t = 0; t < 3; ++t) {
            bt.ChooseMove(0, 0);
            bt.ChooseMove(1, 0);
            bt.Step();
        }
        CHECK(bt.Get(0).boosts[StatAtk] == 6);
        bt.ChooseMove(0, 1);
        bt.ChooseMove(1, 1);
        bt.Step();
        CHECK(bt.Get(0).boosts[StatAtk] == 6 && bt.Get(0).itemId.empty());
        CHECK(bt.Get(1).boosts[StatAtk] == 2);
        CHECK(rng.Empty());
    }
    { // Copia el delta ya topado del rival: Mew a +5 usa Swords Dance (+1 real) -> Mirror Herb copia +1.
        ScriptedRng rng({});
        Battle bt(d, std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "mirrorherb", {"splash"})},
                  std::vector<BattlePokemon>{Mon("mew", 50, {"swordsdance"})}, rng);
        bt.Start();
        bt.Mutable(1).boosts[StatAtk] = 5;
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(bt.Get(1).boosts[StatAtk] == 6);
        CHECK(bt.Get(0).boosts[StatAtk] == 1 && bt.Get(0).itemId.empty());
        CHECK(rng.Empty());
    }
    // --- Covert Cloak ---
    { // Rock Slide vs Covert Cloak: sin tirada de flinch; Snorlax Tacklea ese turno.
        Battle bt = run(Mon("mew", 50, {"rockslide"}), MonIt("snorlax", 50, "", "covertcloak", {"tackle"}), {0, 1, 15, 0, 1, 15});
        CHECK(bt.Get(1).hp == 195 && bt.Get(0).hp == 150);
    }
    { // Sin capa: tirada de flinch 30% (raw 0) y Snorlax no se mueve.
        Battle bt = run(Mon("mew", 50, {"rockslide"}), Mon("snorlax", 50, {"tackle"}), {0, 1, 15, 0});
        CHECK(bt.Get(1).hp == 195 && bt.Get(0).hp == 175);
    }
    { // Secundario con self (Flame Charge): no se filtra; se tira Random(100) y sube Vel.
        Battle bt = run(Mon("mew", 50, {"flamecharge"}), MonIt("snorlax", 50, "", "covertcloak", {"splash"}), {0, 1, 15, 0});
        CHECK(bt.Get(0).boosts[StatSpe] == 1 && bt.Get(1).hp == 207);
    }
    // --- Safety Goggles ---
    { // Spore (polvo): bloqueado en TryHit antes de precision, sin tiradas.
        ScriptedRng rng({});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"spore"})},
                  std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "safetygoggles", {"splash"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(bt.Get(1).status == Status::None && bt.Get(1).hp == 235);
        CHECK(rng.Empty());
    }
    { // Dano de arena: inmune con gafas; Mew 175 -> 165 -> 155.
        ScriptedRng rng({});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"sandstorm", "splash"})},
                  std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "safetygoggles", {"splash"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(bt.Get(0).hp == 165 && bt.Get(1).hp == 235);
        bt.ChooseMove(0, 1);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(bt.Get(0).hp == 155 && bt.Get(1).hp == 235);
        CHECK(rng.Empty());
    }
    { // No protege de movimientos de estado que no son polvo (Thunder Wave).
        ScriptedRng rng({0, 1}); // Thunder Wave acc 0; Snorlax paralizado intenta Splash: random(4) raw 1 (no lo paraliza)
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"thunderwave"})},
                  std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "safetygoggles", {"splash"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(bt.Get(1).status == Status::Paralysis);
        CHECK(rng.Empty());
    }
    // --- Clear Amulet ---
    { // Growl bloqueado: no baja y el movimiento falla.
        ScriptedRng rng({0});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"growl"})},
                  std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "clearamulet", {"splash"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(bt.Get(1).boosts[StatAtk] == 0 && bt.Get(1).itemId == "clearamulet");
        CHECK(bt.FindEvent(EventType::Failed) != nullptr);
        CHECK(rng.Empty());
    }
    { // Sticky Web bloqueada (source = rival).
        ScriptedRng rng({});
        Battle bt(d, std::vector<BattlePokemon>{Mon("pikachu", 50, {"splash"}), MonIt("snorlax", 50, "", "clearamulet", {"splash"})},
                  std::vector<BattlePokemon>{Mon("mew", 50, {"stickyweb", "splash"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        bt.ChooseSwitch(0, 1);
        bt.ChooseMove(1, 1);
        bt.Step();
        CHECK(bt.Get(0).speciesId == "snorlax" && bt.Get(0).boosts[StatSpe] == 0 && bt.Get(0).itemId == "clearamulet");
        CHECK(rng.Empty());
    }
    { // Bajadas propias (Close Combat) no se bloquean.
        Battle bt = run(MonIt("mew", 50, "", "clearamulet", {"closecombat"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15, 0});
        CHECK(bt.Get(0).boosts[StatDef] == -1 && bt.Get(0).boosts[StatSpd] == -1 && bt.Get(0).itemId == "clearamulet");
        CHECK(bt.Get(1).hp == 107);
    }
    { // Secundario de bajada (Shadow Ball): la tirada se consume pero SpD no baja.
        Battle bt = run(Mon("mew", 50, {"shadowball"}), MonIt("blastoise", 50, "", "clearamulet", {"splash"}), {0, 1, 15, 0});
        CHECK(bt.Get(1).hp == 125 && bt.Get(1).boosts[StatSpd] == 0 && bt.Get(1).itemId == "clearamulet");
    }
    { // Intimidate bloqueado al entrar.
        ScriptedRng rng({});
        Battle bt(d, std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "clearamulet", {"splash"})},
                  std::vector<BattlePokemon>{MonAb("arcanine", 50, "intimidate", {"splash"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(bt.Get(0).boosts[StatAtk] == 0 && bt.Get(0).itemId == "clearamulet");
        CHECK(rng.Empty());
    }
}

// ---------------------------------------------------------------- M1h4/M1h5: objetos (cuarto/quinto lote)

static std::vector<int> MoveSides(const Battle& b) {
    std::vector<int> v;
    for (const Event& e : b.Events()) {
        if (e.type == EventType::MoveUsed) v.push_back(e.side);
    }
    return v;
}

TEST(m1h4_accuracy_crit_and_power) {
    CcData& d = D();
    auto run = [&](BattlePokemon a, BattlePokemon b, std::vector<int> q) {
        ScriptedRng rng(q);
        Battle bt(d, std::vector<BattlePokemon>{a}, std::vector<BattlePokemon>{b}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(rng.Empty());
        return bt;
    };
    // Sondas m1h4_scopelens_*/razorclaw_crit: +1 critRatio (1/8).
    {
        Battle bt = run(MonIt("mew", 50, "", "scopelens", {"tackle"}), Mon("snorlax", 50, {"splash"}), {0, 0, 15});
        CHECK(bt.Get(1).hp == 202);
        Battle bt2 = run(MonIt("mew", 50, "", "scopelens", {"tackle"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15});
        CHECK(bt2.Get(1).hp == 213);
        Battle bt3 = run(MonIt("mew", 50, "", "razorclaw", {"tackle"}), Mon("snorlax", 50, {"splash"}), {0, 0, 15});
        CHECK(bt3.Get(1).hp == 202);
    }
    // Muscle Band / Wise Glasses (prioridad 16, 4505).
    CHECK(run(MonIt("mew", 50, "", "muscleband", {"tackle"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15}).Get(1).hp == 211);
    CHECK(run(Mon("mew", 50, {"tackle"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15}).Get(1).hp == 213);
    CHECK(run(MonIt("mew", 50, "", "wiseglasses", {"psychic"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15, 99}).Get(1).hp == 183);
    // Precision: Wide Lens 80->88; Bright Powder 80->72; ambos encadenados 4054 -> 79; Zoom Lens 80->96 si mueve
    // segundo y 80 si mueve primero; Lax Incense igual que Bright Powder.
    {
        Battle bt = run(MonIt("mew", 50, "", "widelens", {"hydropump"}), Mon("snorlax", 50, {"splash"}), {87, 1, 15});
        CHECK(bt.Get(1).hp == 196);
        Battle bt2 = run(MonIt("mew", 50, "", "widelens", {"hydropump"}), Mon("snorlax", 50, {"splash"}), {88});
        CHECK(bt2.Get(1).hp == 235 && bt2.FindEvent(EventType::Miss) != nullptr);
        Battle bt3 = run(Mon("mew", 50, {"hydropump"}), MonIt("snorlax", 50, "", "brightpowder", {"splash"}), {71, 1, 15});
        CHECK(bt3.Get(1).hp == 196);
        Battle bt4 = run(Mon("mew", 50, {"hydropump"}), MonIt("snorlax", 50, "", "brightpowder", {"splash"}), {72});
        CHECK(bt4.Get(1).hp == 235);
        Battle bt5 = run(MonIt("mew", 50, "", "widelens", {"hydropump"}), MonIt("snorlax", 50, "", "brightpowder", {"splash"}), {78, 1, 15});
        CHECK(bt5.Get(1).hp == 196);
        Battle bt6 = run(MonIt("mew", 50, "", "widelens", {"hydropump"}), MonIt("snorlax", 50, "", "brightpowder", {"splash"}), {79});
        CHECK(bt6.Get(1).hp == 235);
        Battle bt7 = run(Mon("mew", 50, {"hydropump"}), MonIt("snorlax", 50, "", "laxincense", {"splash"}), {71, 1, 15});
        CHECK(bt7.Get(1).hp == 196);
        Battle bt8 = run(Mon("mew", 50, {"hydropump"}), MonIt("snorlax", 50, "", "laxincense", {"splash"}), {72});
        CHECK(bt8.Get(1).hp == 235);
        // Zoom Lens: Snorlax (lento) mueve despues de Mew Splash -> 80->96 (95 acierta / 96 falla).
        Battle bt9 = run(MonIt("snorlax", 50, "", "zoomlens", {"hydropump"}), Mon("mew", 50, {"splash"}), {95, 1, 15});
        CHECK(bt9.Get(1).hp == 145);
        Battle bt10 = run(MonIt("snorlax", 50, "", "zoomlens", {"hydropump"}), Mon("mew", 50, {"splash"}), {96});
        CHECK(bt10.Get(1).hp == 175);
        // Mew con Zoom Lens mueve primero: 80 sin modificar; raw 80 falla.
        Battle bt11 = run(MonIt("mew", 50, "", "zoomlens", {"hydropump"}), Mon("snorlax", 50, {"splash"}), {80});
        CHECK(bt11.Get(1).hp == 235);
    }
    // Blunder Policy: fallo de precision -> consume y +2 Velocidad; inmunidad de tipo no lo dispara.
    {
        Battle bt = run(MonIt("mew", 50, "", "blunderpolicy", {"hydropump"}), Mon("snorlax", 50, {"splash"}), {99});
        CHECK(bt.Get(0).boosts[StatSpe] == 2 && bt.Get(0).itemId.empty() && bt.Get(1).hp == 235);
        Battle bt2 = run(MonIt("mew", 50, "", "blunderpolicy", {"thunderwave"}), Mon("sandshrew", 50, {"splash"}), {});
        CHECK(bt2.Get(0).boosts[StatSpe] == 0 && bt2.Get(0).itemId == "blunderpolicy");
    }
}

TEST(m1h4_flinch_loadeddice_focusband) {
    CcData& d = D();
    auto run = [&](BattlePokemon a, BattlePokemon b, std::vector<int> q) {
        ScriptedRng rng(q);
        Battle bt(d, std::vector<BattlePokemon>{a}, std::vector<BattlePokemon>{b}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(rng.Empty());
        return bt;
    };
    // King's Rock / Razor Fang: anaden flinch 10% tras los secundarios; no lo anaden si ya hay flinch.
    {
        Battle bt = run(MonIt("mew", 50, "", "kingsrock", {"firepunch"}), Mon("snorlax", 50, {"tackle"}), {0, 1, 15, 0, 0});
        CHECK(bt.Get(1).hp == 181 && bt.Get(1).status == Status::Burn && bt.Get(0).hp == 175);
        Battle bt2 = run(MonIt("mew", 50, "", "kingsrock", {"firepunch"}), Mon("snorlax", 50, {"tackle"}), {0, 1, 15, 99, 0});
        CHECK(bt2.Get(1).hp == 195 && bt2.Get(1).status == Status::None && bt2.Get(0).hp == 175);
        Battle bt3 = run(MonIt("mew", 50, "", "kingsrock", {"ironhead"}), Mon("snorlax", 50, {"tackle"}), {0, 1, 15, 0});
        CHECK(bt3.Get(1).hp == 192 && bt3.Get(0).hp == 175);
        Battle bt4 = run(MonIt("mew", 50, "", "kingsrock", {"bulletseed"}), Mon("snorlax", 50, {"tackle"}), {0, 0, 1, 15, 0, 1, 15, 99});
        CHECK(bt4.Get(1).hp == 207 && bt4.Get(0).hp == 175);
        Battle bt5 = run(MonIt("mew", 50, "", "kingsrock", {"growl"}), Mon("snorlax", 50, {"splash"}), {0});
        CHECK(bt5.Get(1).boosts[StatAtk] == -1);
        Battle bt6 = run(MonIt("mew", 50, "", "kingsrock", {"seismictoss"}), Mon("snorlax", 50, {"tackle"}), {0, 0});
        CHECK(bt6.Get(1).hp == 185 && bt6.Get(0).hp == 175);
        Battle bt7 = run(MonIt("mew", 50, "", "kingsrock", {"stoneaxe"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15, 99, 99});
        CHECK(bt7.Get(1).hp == 200);
        Battle bt8 = run(MonIt("mew", 50, "", "razorfang", {"tackle"}), Mon("snorlax", 50, {"tackle"}), {0, 1, 15, 0});
        CHECK(bt8.Get(1).hp == 213 && bt8.Get(0).hp == 175);
        // Covert Cloak filtra tambien el flinch anadido: sin tiradas de secundario.
        Battle bt9 = run(MonIt("mew", 50, "", "kingsrock", {"firepunch"}), MonIt("snorlax", 50, "", "covertcloak", {"splash"}), {0, 1, 15});
        CHECK(bt9.Get(1).hp == 195 && bt9.Get(1).status == Status::None);
    }
    // Loaded Dice: 2-5 golpes (Random(20); Random(2) solo si <4); Population Bomb 10-Random(7); anula multiaccuracy.
    {
        Battle bt = run(MonIt("mew", 50, "", "loadeddice", {"bulletseed"}), Mon("snorlax", 50, {"splash"}),
                        {0, 0, 0, 1, 15, 1, 15, 1, 15, 1, 15, 1, 15});
        CHECK(bt.Get(1).hp == 165);
        Battle bt2 = run(MonIt("mew", 50, "", "loadeddice", {"bulletseed"}), Mon("snorlax", 50, {"splash"}),
                         {0, 13, 1, 1, 15, 1, 15, 1, 15, 1, 15});
        CHECK(bt2.Get(1).hp == 179);
        Battle bt3 = run(MonIt("mew", 50, "", "loadeddice", {"bulletseed"}), Mon("snorlax", 50, {"splash"}),
                         {0, 14, 1, 15, 1, 15, 1, 15, 1, 15});
        CHECK(bt3.Get(1).hp == 179);
        Battle bt4 = run(MonIt("mew", 50, "", "loadeddice", {"populationbomb"}), Mon("snorlax", 50, {"splash"}),
                         {0, 3, 1, 15, 1, 15, 1, 15, 1, 15, 1, 15, 1, 15, 1, 15});
        CHECK(bt4.Get(1).hp == 158);
        Battle bt5 = run(MonIt("mew", 50, "", "loadeddice", {"populationbomb"}), Mon("snorlax", 50, {"splash"}),
                         {0, 6, 1, 15, 1, 15, 1, 15, 1, 15});
        CHECK(bt5.Get(1).hp == 191);
        Battle bt6 = run(MonIt("mew", 50, "", "loadeddice", {"tripleaxel"}), Mon("snorlax", 50, {"splash"}),
                         {0, 1, 15, 1, 15, 1, 15});
        CHECK(bt6.Get(1).hp == 169);
    }
    // Focus Band: Random(10) en cada paquete de dano; raw 0 + letal + movimiento -> sobrevive con 1 PS.
    {
        ScriptedRng rng({0, 1, 0, 1, 0, 1, 0, 1, 0, 0});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"seismictoss"})},
                  std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "focusband", {"splash"})}, rng);
        bt.Start();
        for (int t = 0; t < 4; ++t) {
            bt.ChooseMove(0, 0);
            bt.ChooseMove(1, 0);
            bt.Step();
        }
        CHECK(bt.Get(1).hp == 35);
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(bt.Get(1).hp == 1 && bt.Get(1).itemId == "focusband");
        CHECK(rng.Empty());
        ScriptedRng rng2({0, 1, 0, 1, 0, 1, 0, 1, 0, 1});
        Battle bt2(d, std::vector<BattlePokemon>{Mon("mew", 50, {"seismictoss"})},
                   std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "focusband", {"splash"})}, rng2);
        bt2.Start();
        for (int t = 0; t < 5; ++t) {
            bt2.ChooseMove(0, 0);
            bt2.ChooseMove(1, 0);
            bt2.Step();
        }
        CHECK(bt2.Get(1).hp == 0 && bt2.Get(1).fainted && bt2.Winner() == 0);
        CHECK(rng2.Empty());
    }
    { // A 1 PS, Bullet Seed de 2 golpes: cada golpe tira Random(10) y Focus Band salva (dano 0) dos veces.
        ScriptedRng rng({0, 1, 0, 1, 0, 1, 0, 1, 0, 0, 0, 0, 1, 15, 0, 1, 15, 0});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"seismictoss", "bulletseed"})},
                  std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "focusband", {"splash"})}, rng);
        bt.Start();
        for (int t = 0; t < 4; ++t) { bt.ChooseMove(0, 0); bt.ChooseMove(1, 0); bt.Step(); }
        bt.ChooseMove(0, 0); bt.ChooseMove(1, 0); bt.Step();
        CHECK(bt.Get(1).hp == 1);
        bt.ChooseMove(0, 1); bt.ChooseMove(1, 0); bt.Step();
        CHECK(bt.Get(1).hp == 1 && !bt.Get(1).fainted);
        CHECK(rng.Empty());
    }
    { // Residuo de quemadura: Focus Band tira Random(10) aunque no pueda salvar (T1 221, T2 207, T3 193).
        ScriptedRng rng({0, 0, 0, 0});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"willowisp", "splash"})},
                  std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "focusband", {"splash"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0); bt.ChooseMove(1, 0); bt.Step();
        CHECK(bt.Get(1).hp == 221 && bt.Get(1).status == Status::Burn);
        bt.ChooseMove(0, 1); bt.ChooseMove(1, 0); bt.Step();
        CHECK(bt.Get(1).hp == 207);
        bt.ChooseMove(0, 1); bt.ChooseMove(1, 0); bt.Step();
        CHECK(bt.Get(1).hp == 193);
        CHECK(rng.Empty());
    }
}

TEST(m1h4_turn_order_metronome_micle) {
    CcData& d = D();
    // Quick Claw: Random(5) al inicio del turno; raw 0 -> +0.1 y mueve primero; falla raw 1 -> orden normal.
    {
        ScriptedRng rng({0, 0, 1, 15, 0, 1, 15});
        Battle bt(d, std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "quickclaw", {"tackle"})},
                  std::vector<BattlePokemon>{Mon("mew", 50, {"tackle"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0); bt.ChooseMove(1, 0); bt.Step();
        CHECK(bt.Get(0).hp == 213 && bt.Get(1).hp == 150);
        std::vector<int> ms = MoveSides(bt);
        CHECK(ms.size() == 2 && ms[0] == 0 && ms[1] == 1);
        CHECK(rng.Empty());
        ScriptedRng rng2({1, 0, 1, 15, 0, 1, 15});
        Battle bt2(d, std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "quickclaw", {"tackle"})},
                   std::vector<BattlePokemon>{Mon("mew", 50, {"tackle"})}, rng2);
        bt2.Start();
        bt2.ChooseMove(0, 0); bt2.ChooseMove(1, 0); bt2.Step();
        CHECK(bt2.Get(0).hp == 213 && bt2.Get(1).hp == 150);
        std::vector<int> ms2 = MoveSides(bt2);
        CHECK(ms2.size() == 2 && ms2[0] == 1 && ms2[1] == 0);
        CHECK(rng2.Empty());
        // Quirk: tambien tira/activa con prioridad +1 (Quick Attack); QA va primero de todos modos.
        ScriptedRng rng3({0, 0, 1, 15, 0, 1, 15});
        Battle bt3(d, std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "quickclaw", {"quickattack"})},
                   std::vector<BattlePokemon>{Mon("mew", 50, {"tackle"})}, rng3);
        bt3.Start();
        bt3.ChooseMove(0, 0); bt3.ChooseMove(1, 0); bt3.Step();
        CHECK(bt3.Get(0).hp == 213 && bt3.Get(1).hp == 150);
        std::vector<int> ms3 = MoveSides(bt3);
        CHECK(ms3.size() == 2 && ms3[0] == 0);
        CHECK(rng3.Empty());
    }
    // Lagging Tail / Full Incense: -0.1 sin RNG (Mew mas rapido pasa a mover despues de Snorlax).
    {
        for (const char* item : {"laggingtail", "fullincense"}) {
            ScriptedRng rng({0, 1, 15, 0, 1, 15});
            Battle bt(d, std::vector<BattlePokemon>{MonIt("mew", 50, "", item, {"tackle"})},
                      std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle"})}, rng);
            bt.Start();
            bt.ChooseMove(0, 0); bt.ChooseMove(1, 0); bt.Step();
            CHECK(bt.Get(0).hp == 150 && bt.Get(1).hp == 213);
            std::vector<int> ms = MoveSides(bt);
            CHECK(ms.size() == 2 && ms[0] == 1 && ms[1] == 0);
            CHECK(rng.Empty());
        }
    }
    // Custap Berry: se come al elegir movimiento si hp <= maxPS/4 (no en Update ni residual); +0.1.
    {
        ScriptedRng rng({0, 0, 0, 0, 0, 1, 15, 0, 1, 15});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"seismictoss", "tackle"})},
                  std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "custapberry", {"splash", "tackle"})}, rng);
        bt.Start();
        for (int t = 0; t < 4; ++t) {
            bt.ChooseMove(0, 0); bt.ChooseMove(1, 0); bt.Step();
        }
        CHECK(bt.Get(1).hp == 35 && bt.Get(1).itemId == "custapberry");
        bt.ChooseMove(0, 1); bt.ChooseMove(1, 1); bt.Step();
        CHECK(bt.Get(0).hp == 150 && bt.Get(1).hp == 13 && bt.Get(1).itemId.empty());
        std::vector<int> ms = MoveSides(bt);
        CHECK(ms.size() == 2 && ms[0] == 1 && ms[1] == 0);
        CHECK(rng.Empty());
        // Quick Attack tambien dispara Custap.
        ScriptedRng rng2({0, 0, 0, 0, 0, 1, 15, 0, 1, 15});
        Battle bt2(d, std::vector<BattlePokemon>{Mon("mew", 50, {"seismictoss", "tackle"})},
                   std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "custapberry", {"splash", "quickattack"})}, rng2);
        bt2.Start();
        for (int t = 0; t < 4; ++t) { bt2.ChooseMove(0, 0); bt2.ChooseMove(1, 0); bt2.Step(); }
        bt2.ChooseMove(0, 1); bt2.ChooseMove(1, 1); bt2.Step();
        CHECK(bt2.Get(0).hp == 150 && bt2.Get(1).hp == 13 && bt2.Get(1).itemId.empty());
        std::vector<int> ms2 = MoveSides(bt2);
        CHECK(ms2.size() == 2 && ms2[0] == 1);
        CHECK(rng2.Empty());
        // Umbral 58/59 (maxPS 235).
        ScriptedRng rng3({});
        Battle b58(d, std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "custapberry", {"splash"})},
                    std::vector<BattlePokemon>{Mon("mew", 50, {"splash"})}, rng3);
        b58.Start();
        b58.Mutable(0).hp = 58;
        b58.ChooseMove(0, 0); b58.ChooseMove(1, 0); b58.Step();
        CHECK(b58.Get(0).itemId.empty());
        std::vector<int> ms58 = MoveSides(b58);
        CHECK(ms58.size() == 2 && ms58[0] == 0);
        CHECK(rng3.Empty());
        ScriptedRng rng4({});
        Battle b59(d, std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "custapberry", {"splash"})},
                    std::vector<BattlePokemon>{Mon("mew", 50, {"splash"})}, rng4);
        b59.Start();
        b59.Mutable(0).hp = 59;
        b59.ChooseMove(0, 0); b59.ChooseMove(1, 0); b59.Step();
        CHECK(b59.Get(0).itemId == "custapberry");
        std::vector<int> ms59 = MoveSides(b59);
        CHECK(ms59.size() == 2 && ms59[0] == 1);
        CHECK(rng4.Empty());
    }
    // Objeto Metronome: 1x, 1.2x, 1.4x, 1.6x en usos consecutivos con exito (22, 26, 31, 35 de dano).
    {
        ScriptedRng rng({0, 1, 15, 0, 1, 15, 0, 1, 15, 0, 1, 15});
        Battle bt(d, std::vector<BattlePokemon>{MonIt("mew", 50, "", "metronome", {"tackle"})},
                  std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        bt.Start();
        const int expected[4] = {213, 187, 156, 121};
        for (int t = 0; t < 4; ++t) {
            bt.ChooseMove(0, 0); bt.ChooseMove(1, 0); bt.Step();
            CHECK(bt.Get(1).hp == expected[t]);
        }
        CHECK(rng.Empty());
    }
    // Micle Berry: se come en el residual (ultimo) a <= maxPS/4; T5 Thunder 70 -> 84 (83 acierta / 84 falla).
    {
        ScriptedRng rng({0, 0, 0, 0, 83, 1, 15, 99});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"seismictoss", "splash"})},
                  std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "micleberry", {"splash", "thunder"})}, rng);
        bt.Start();
        for (int t = 0; t < 4; ++t) { bt.ChooseMove(0, 0); bt.ChooseMove(1, 0); bt.Step(); }
        CHECK(bt.Get(1).hp == 35 && bt.Get(1).itemId.empty() && bt.Get(1).micleBerry);
        bt.ChooseMove(0, 1); bt.ChooseMove(1, 1); bt.Step();
        CHECK(bt.Get(0).hp == 145 && !bt.Get(1).micleBerry);
        CHECK(rng.Empty());
        ScriptedRng rng2({0, 0, 0, 0, 84});
        Battle bt2(d, std::vector<BattlePokemon>{Mon("mew", 50, {"seismictoss", "splash"})},
                   std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "micleberry", {"splash", "thunder"})}, rng2);
        bt2.Start();
        for (int t = 0; t < 4; ++t) { bt2.ChooseMove(0, 0); bt2.ChooseMove(1, 0); bt2.Step(); }
        bt2.ChooseMove(0, 1); bt2.ChooseMove(1, 1); bt2.Step();
        CHECK(bt2.Get(0).hp == 175 && !bt2.Get(1).micleBerry && bt2.FindEvent(EventType::Miss) != nullptr);
        CHECK(rng2.Empty());
    }
}

TEST(m1h4_reaction_and_recovery_items) {
    CcData& d = D();
    auto run = [&](BattlePokemon a, BattlePokemon b, std::vector<int> q) {
        ScriptedRng rng(q);
        Battle bt(d, std::vector<BattlePokemon>{a}, std::vector<BattlePokemon>{b}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(rng.Empty());
        return bt;
    };
    // Big Root: Giga Drain cura 14 -> 18 (5324/4096) sobre dano 27.
    {
        ScriptedRng rng({0, 1, 15, 0, 1, 15});
        Battle bt(d, std::vector<BattlePokemon>{MonIt("mew", 50, "", "bigroot", {"splash", "gigadrain"})},
                  std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0); bt.ChooseMove(1, 0); bt.Step();
        CHECK(bt.Get(0).hp == 150);
        bt.ChooseMove(0, 1); bt.ChooseMove(1, 1); bt.Step();
        CHECK(bt.Get(1).hp == 208 && bt.Get(0).hp == 168);
        CHECK(rng.Empty());
        ScriptedRng rng2({0, 1, 15, 0, 1, 15});
        Battle bt2(d, std::vector<BattlePokemon>{Mon("mew", 50, {"splash", "gigadrain"})},
                   std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng2);
        bt2.Start();
        bt2.ChooseMove(0, 0); bt2.ChooseMove(1, 0); bt2.Step();
        bt2.ChooseMove(0, 1); bt2.ChooseMove(1, 1); bt2.Step();
        CHECK(bt2.Get(1).hp == 208 && bt2.Get(0).hp == 164);
        CHECK(rng2.Empty());
    }
    // Shell Bell: cura floor(dano total/8) minimo 1 (Tackle 22 -> +2; Bullet Seed 28 -> +3).
    { // hp inicial 150 via Mutable antes de la accion (Mew splashea? Mew faster: Mew ataca y cura; Snorlax splash)
        ScriptedRng rng({0, 1, 15});
        Battle bt(d, std::vector<BattlePokemon>{MonIt("mew", 50, "", "shellbell", {"tackle"})},
                  std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        bt.Start();
        bt.Mutable(0).hp = 150;
        bt.ChooseMove(0, 0); bt.ChooseMove(1, 0); bt.Step();
        CHECK(bt.Get(1).hp == 213 && bt.Get(0).hp == 152);
        CHECK(rng.Empty());
        ScriptedRng rng2({0, 0, 1, 15, 1, 15});
        Battle bt2(d, std::vector<BattlePokemon>{MonIt("mew", 50, "", "shellbell", {"bulletseed"})},
                   std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng2);
        bt2.Start();
        bt2.Mutable(0).hp = 150;
        bt2.ChooseMove(0, 0); bt2.ChooseMove(1, 0); bt2.Step();
        CHECK(bt2.Get(1).hp == 207 && bt2.Get(0).hp == 153);
        CHECK(rng2.Empty());
    }
    // Throat Spray: tras movimiento con sound y exito (daniino o estado) consume y sube SpA +1; fallo/inmune no.
    {
        Battle bt = run(MonIt("mew", 50, "", "throatspray", {"hypervoice"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15});
        CHECK(bt.Get(1).hp == 203 && bt.Get(0).boosts[StatSpa] == 1 && bt.Get(0).itemId.empty());
        Battle bt2 = run(MonIt("mew", 50, "", "throatspray", {"howl"}), Mon("snorlax", 50, {"splash"}), {});
        CHECK(bt2.Get(0).boosts[StatAtk] == 1 && bt2.Get(0).boosts[StatSpa] == 1 && bt2.Get(0).itemId.empty());
        Battle bt3 = run(MonIt("mew", 50, "", "throatspray", {"tackle"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15});
        CHECK(bt3.Get(0).boosts[StatSpa] == 0 && bt3.Get(0).itemId == "throatspray");
        Battle bt4 = run(MonIt("mew", 50, "", "throatspray", {"hypervoice"}), Mon("gengar", 50, {"splash"}), {});
        CHECK(bt4.Get(1).hp == 135 && bt4.Get(0).itemId == "throatspray");
    }
    // Weakness Policy: DamagingHit supereficaz -> Atk+2/SpA+2; no con neutro ni dano fijo; no si cae.
    {
        Battle bt = run(Mon("pikachu", 50, {"thunderbolt"}), MonIt("blastoise", 50, "", "weaknesspolicy", {"splash"}), {0, 1, 15, 99});
        CHECK(bt.Get(1).hp == 94 && bt.Get(1).boosts[StatAtk] == 2 && bt.Get(1).boosts[StatSpa] == 2 && bt.Get(1).itemId.empty());
        Battle bt2 = run(Mon("mew", 50, {"bulletseed"}), MonIt("blastoise", 50, "", "weaknesspolicy", {"splash"}), {0, 0, 1, 15, 1, 15});
        CHECK(bt2.Get(1).hp == 110 && bt2.Get(1).boosts[StatAtk] == 2 && bt2.Get(1).itemId.empty());
        Battle bt3 = run(Mon("pikachu", 50, {"thunderbolt"}), MonIt("blastoise", 5, "", "weaknesspolicy", {"splash"}), {0, 1, 15, 99});
        CHECK(bt3.Get(1).hp == 0 && bt3.Get(1).itemId == "weaknesspolicy" && bt3.Get(1).boosts[StatAtk] == 0);
        Battle bt4 = run(Mon("mew", 50, {"seismictoss"}), MonIt("snorlax", 50, "", "weaknesspolicy", {"splash"}), {0});
        CHECK(bt4.Get(1).hp == 185 && bt4.Get(1).itemId == "weaknesspolicy");
        Battle bt5 = run(Mon("mew", 50, {"watergun"}), MonIt("snorlax", 50, "", "weaknesspolicy", {"splash"}), {0, 1, 15});
        CHECK(bt5.Get(1).itemId == "weaknesspolicy");
    }
    // Absorb Bulb / Cell Battery / Luminous Moss / Snowball.
    {
        Battle bt = run(Mon("mew", 50, {"watergun"}), MonIt("snorlax", 50, "", "absorbbulb", {"splash"}), {0, 1, 15});
        CHECK(bt.Get(1).hp == 220 && bt.Get(1).boosts[StatSpa] == 1 && bt.Get(1).itemId.empty());
        Battle bt2 = run(Mon("mew", 50, {"thunderbolt"}), MonIt("snorlax", 50, "", "cellbattery", {"splash"}), {0, 1, 15, 99});
        CHECK(bt2.Get(1).hp == 203 && bt2.Get(1).boosts[StatAtk] == 1 && bt2.Get(1).itemId.empty());
        Battle bt3 = run(Mon("mew", 50, {"icebeam"}), MonIt("snorlax", 50, "", "snowball", {"splash"}), {0, 1, 15, 99});
        CHECK(bt3.Get(1).hp == 203 && bt3.Get(1).boosts[StatAtk] == 1 && bt3.Get(1).itemId.empty());
        Battle bt4 = run(Mon("mew", 50, {"watergun"}), MonIt("snorlax", 50, "", "luminousmoss", {"splash"}), {0, 1, 15});
        CHECK(bt4.Get(1).hp == 220 && bt4.Get(1).boosts[StatSpd] == 1 && bt4.Get(1).itemId.empty());
        Battle bt5 = run(Mon("mew", 50, {"tackle"}), MonIt("snorlax", 50, "", "absorbbulb", {"splash"}), {0, 1, 15});
        CHECK(bt5.Get(1).boosts[StatSpa] == 0 && bt5.Get(1).itemId == "absorbbulb");
        Battle bt6 = run(Mon("mew", 50, {"watergun"}), MonIt("snorlax", 5, "", "absorbbulb", {"splash"}), {0, 1, 15});
        CHECK(bt6.Get(1).fainted && bt6.Get(1).itemId == "absorbbulb");
    }
    // Enigma Berry: tras golpe supereficaz cura floor(maxPS/4)=42; neutro no; dano fijo no; KO no consume.
    {
        Battle bt = run(Mon("mew", 50, {"shadowball"}), MonIt("slowbro", 50, "", "enigmaberry", {"splash"}), {0, 1, 15, 99});
        CHECK(bt.Get(1).hp == 138 && bt.Get(1).itemId.empty());
        Battle bt2 = run(Mon("mew", 50, {"watergun"}), MonIt("slowbro", 50, "", "enigmaberry", {"splash"}), {0, 1, 15});
        CHECK(bt2.Get(1).hp == 161 && bt2.Get(1).itemId == "enigmaberry");
        Battle bt3 = run(Mon("mew", 50, {"seismictoss"}), MonIt("snorlax", 50, "", "enigmaberry", {"splash"}), {0});
        CHECK(bt3.Get(1).hp == 185 && bt3.Get(1).itemId == "enigmaberry");
        Battle bt4 = run(Mon("mew", 50, {"shadowball"}), MonIt("slowbro", 5, "", "enigmaberry", {"splash"}), {0, 1, 15, 99});
        CHECK(bt4.Get(1).fainted && bt4.Get(1).itemId == "enigmaberry");
    }
    // Jaboca (fisico) / Rowap (especial): floor(maxPS atacante/8)=21; Magic Guard no recibe ni consume.
    {
        Battle bt = run(Mon("mew", 50, {"tackle"}), MonIt("snorlax", 50, "", "jabocaberry", {"splash"}), {0, 1, 15});
        CHECK(bt.Get(1).hp == 213 && bt.Get(0).hp == 154 && bt.Get(1).itemId.empty());
        Battle bt2 = run(Mon("mew", 50, {"watergun"}), MonIt("snorlax", 50, "", "jabocaberry", {"splash"}), {0, 1, 15});
        CHECK(bt2.Get(1).hp == 220 && bt2.Get(0).hp == 175 && bt2.Get(1).itemId == "jabocaberry");
        Battle bt3 = run(Mon("mew", 50, {"watergun"}), MonIt("snorlax", 50, "", "rowapberry", {"splash"}), {0, 1, 15});
        CHECK(bt3.Get(1).hp == 220 && bt3.Get(0).hp == 154 && bt3.Get(1).itemId.empty());
        Battle bt4 = run(Mon("mew", 50, {"tackle"}), MonIt("snorlax", 50, "", "rowapberry", {"splash"}), {0, 1, 15});
        CHECK(bt4.Get(1).hp == 213 && bt4.Get(0).hp == 175 && bt4.Get(1).itemId == "rowapberry");
        Battle bt5 = run(MonAb("mew", 50, "magicguard", {"tackle"}), MonIt("snorlax", 50, "", "jabocaberry", {"splash"}), {0, 1, 15});
        CHECK(bt5.Get(1).hp == 213 && bt5.Get(0).hp == 175 && bt5.Get(1).itemId == "jabocaberry");
    }
    // Adrenaline Orb: Intimidate -> Atk -1 y Spe +1 (consume); si Spe ya esta a +6 no consume.
    {
        ScriptedRng rng({});
        Battle bt(d, std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "adrenalineorb", {"splash"})},
                  std::vector<BattlePokemon>{MonAb("arcanine", 50, "intimidate", {"splash"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0); bt.ChooseMove(1, 0); bt.Step();
        CHECK(bt.Get(0).boosts[StatAtk] == -1 && bt.Get(0).boosts[StatSpe] == 1 && bt.Get(0).itemId.empty());
        CHECK(rng.Empty());
        ScriptedRng rng2({});
        Battle bt2(d, std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "adrenalineorb", {"splash"})},
                   std::vector<BattlePokemon>{Mon("pikachu", 50, {"splash"}), MonAb("arcanine", 50, "intimidate", {"splash"})}, rng2);
        bt2.Start();
        bt2.Mutable(0).boosts[StatSpe] = 6;
        bt2.ChooseMove(0, 0); bt2.ChooseSwitch(1, 1); bt2.Step();
        CHECK(bt2.Get(0).boosts[StatAtk] == -1 && bt2.Get(0).boosts[StatSpe] == 6 && bt2.Get(0).itemId == "adrenalineorb");
        CHECK(rng2.Empty());
    }
    // Black Sludge: Veneno (Muk 180) cura 11 por turno; no-Veneno (Snorlax) pierde 29; Magic Guard bloquea el dano.
    {
        ScriptedRng rng({0, 0});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"seismictoss"})},
                  std::vector<BattlePokemon>{MonIt("muk", 50, "", "blacksludge", {"splash"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0); bt.ChooseMove(1, 0); bt.Step();
        CHECK(bt.Get(1).hp == 141);
        bt.ChooseMove(0, 0); bt.ChooseMove(1, 0); bt.Step();
        CHECK(bt.Get(1).hp == 102);
        CHECK(rng.Empty());
        Battle bt2 = run(Mon("mew", 50, {"seismictoss"}), MonIt("snorlax", 50, "", "blacksludge", {"splash"}), {0});
        CHECK(bt2.Get(1).hp == 156);
        Battle bt3 = run(Mon("mew", 50, {"seismictoss"}), MonIt("snorlax", 50, "magicguard", "blacksludge", {"splash"}), {0});
        CHECK(bt3.Get(1).hp == 185);
    }
    // Flame Orb / Toxic Orb: residual 28/3 (no dana el mismo turno); Fire no se quema; Magic Guard no impide el estado.
    {
        ScriptedRng rng({});
        Battle bt(d, std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "flameorb", {"splash"})},
                  std::vector<BattlePokemon>{Mon("mew", 50, {"splash"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0); bt.ChooseMove(1, 0); bt.Step();
        CHECK(bt.Get(0).status == Status::Burn && bt.Get(0).hp == 235);
        bt.ChooseMove(0, 0); bt.ChooseMove(1, 0); bt.Step();
        CHECK(bt.Get(0).hp == 221);
        bt.ChooseMove(0, 0); bt.ChooseMove(1, 0); bt.Step();
        CHECK(bt.Get(0).hp == 207);
        CHECK(rng.Empty());
        ScriptedRng rng2({});
        Battle bt2(d, std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "toxicorb", {"splash"})},
                   std::vector<BattlePokemon>{Mon("mew", 50, {"splash"})}, rng2);
        bt2.Start();
        bt2.ChooseMove(0, 0); bt2.ChooseMove(1, 0); bt2.Step();
        CHECK(bt2.Get(0).status == Status::BadlyPoisoned && bt2.Get(0).hp == 235);
        bt2.ChooseMove(0, 0); bt2.ChooseMove(1, 0); bt2.Step();
        CHECK(bt2.Get(0).hp == 221);
        bt2.ChooseMove(0, 0); bt2.ChooseMove(1, 0); bt2.Step();
        CHECK(bt2.Get(0).hp == 193);
        CHECK(rng2.Empty());
        ScriptedRng rng3({});
        Battle bt3(d, std::vector<BattlePokemon>{MonIt("charizard", 50, "", "flameorb", {"splash"})},
                   std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng3);
        bt3.Start();
        bt3.ChooseMove(0, 0); bt3.ChooseMove(1, 0); bt3.Step();
        CHECK(bt3.Get(0).status == Status::None);
        CHECK(rng3.Empty());
        // Magic Guard: Toxic Orb si envenena (el dano residual lo bloquea).
        ScriptedRng rng4({});
        Battle bt4(d, std::vector<BattlePokemon>{MonIt("snorlax", 50, "magicguard", "toxicorb", {"splash"})},
                   std::vector<BattlePokemon>{Mon("mew", 50, {"splash"})}, rng4);
        bt4.Start();
        bt4.ChooseMove(0, 0); bt4.ChooseMove(1, 0); bt4.Step();
        CHECK(bt4.Get(0).status == Status::BadlyPoisoned);
        bt4.ChooseMove(0, 0); bt4.ChooseMove(1, 0); bt4.Step();
        CHECK(bt4.Get(0).hp == 235);
        CHECK(rng4.Empty());
    }
    // Sticky Barb: residual 1/8 (29) y transferencia por contacto si el atacante no lleva objeto.
    {
        Battle bt = run(MonIt("snorlax", 50, "", "stickybarb", {"splash"}), Mon("mew", 50, {"splash"}), {});
        CHECK(bt.Get(0).hp == 206);
        Battle bt2 = run(Mon("mew", 50, {"tackle"}), MonIt("snorlax", 50, "", "stickybarb", {"splash"}), {0, 1, 15});
        CHECK(bt2.Get(1).hp == 213 && bt2.Get(0).hp == 154);
        CHECK(bt2.Get(0).itemId == "stickybarb" && bt2.Get(1).itemId.empty());
    }
}

TEST(m1h4_air_umbrella_contact_optional) {
    CcData& d = D();
    auto run = [&](BattlePokemon a, BattlePokemon b, std::vector<int> q) {
        ScriptedRng rng(q);
        Battle bt(d, std::vector<BattlePokemon>{a}, std::vector<BattlePokemon>{b}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(rng.Empty());
        return bt;
    };
    // --- Air Balloon ---
    {
        Battle bt = run(Mon("mew", 50, {"earthquake"}), MonIt("snorlax", 50, "", "airballoon", {"splash"}), {});
        CHECK(bt.Get(1).hp == 235 && bt.Get(1).itemId == "airballoon");
        ScriptedRng rng({0, 1, 15, 0, 1, 15});
        Battle bt2(d, std::vector<BattlePokemon>{Mon("mew", 50, {"tackle", "earthquake"})},
                   std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "airballoon", {"splash"})}, rng);
        bt2.Start();
        bt2.ChooseMove(0, 0); bt2.ChooseMove(1, 0); bt2.Step();
        CHECK(bt2.Get(1).hp == 213 && bt2.Get(1).itemId.empty());
        bt2.ChooseMove(0, 1); bt2.ChooseMove(1, 0); bt2.Step();
        CHECK(bt2.Get(1).hp == 159);
        CHECK(rng.Empty());
        Battle bt3 = run(Mon("mew", 50, {"thousandarrows"}), MonIt("snorlax", 50, "", "airballoon", {"splash"}), {0, 1, 15});
        CHECK(bt3.Get(1).hp == 187 && bt3.Get(1).itemId.empty());
        // Con SR + Spikes + TSpikes + Web en su lado: solo recibe SR (29), globo intacto.
        ScriptedRng rng4({});
        Battle bt4(d, std::vector<BattlePokemon>{Mon("mew", 50, {"stealthrock", "spikes", "toxicspikes", "stickyweb"})},
                   std::vector<BattlePokemon>{Mon("pikachu", 50, {"splash"}), MonIt("snorlax", 50, "", "airballoon", {"splash"})}, rng4);
        bt4.Start();
        for (int t = 0; t < 4; ++t) {
            bt4.ChooseMove(0, t);
            bt4.ChooseMove(1, 0);
            bt4.Step();
        }
        bt4.ChooseMove(0, 0);
        bt4.ChooseSwitch(1, 1);
        bt4.Step();
        CHECK(bt4.Get(1).speciesId == "snorlax" && bt4.Get(1).hp == 206 && bt4.Get(1).itemId == "airballoon");
        CHECK(bt4.Get(1).boosts[StatSpe] == 0);
        CHECK(rng4.Empty());
    }
    // --- Utility Umbrella ---
    {
        // Danio de Fuego/Agua en sol usa el clima efectivo del defensor; paraguas en atacante no cambia dano.
        Battle bt = run(MonAb("charizard", 50, "drought", {"flamethrower"}), MonIt("snorlax", 50, "", "utilityumbrella", {"splash"}), {0, 1, 15, 99});
        CHECK(bt.Get(1).hp == 184);
        Battle bt2 = run(MonAb("charizard", 50, "drought", {"flamethrower"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15, 99});
        CHECK(bt2.Get(1).hp == 159);
        Battle bt3 = run(MonIt("charizard", 50, "drought", "utilityumbrella", {"flamethrower"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15, 99});
        CHECK(bt3.Get(1).hp == 159);
        Battle bt4 = run(MonAb("blastoise", 50, "drought", {"watergun"}), MonIt("snorlax", 50, "", "utilityumbrella", {"splash"}), {0, 1, 15});
        CHECK(bt4.Get(1).hp == 216);
        Battle bt5 = run(MonAb("blastoise", 50, "drought", {"watergun"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15});
        CHECK(bt5.Get(1).hp == 226);
    }
    { // Thunder/Hurricane miran el clima efectivo del objetivo: lluvia con paraguas = precision 70 (tira).
        // Rain Dance + Thunder con objetivo Utility Umbrella: T1 sin RNG, T2 consume [0,1,15,99] (prec 70 tirada).
        ScriptedRng rng({0, 1, 15, 99});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"raindance", "thunder"})},
                  std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "utilityumbrella", {"splash"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0); bt.ChooseMove(1, 0); bt.Step();
        bt.ChooseMove(0, 1); bt.ChooseMove(1, 0); bt.Step();
        CHECK(bt.Get(1).hp == 196);
        CHECK(rng.Empty());
        ScriptedRng rng2({1, 15, 99});
        Battle bt2(d, std::vector<BattlePokemon>{Mon("mew", 50, {"raindance", "thunder"})},
                   std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng2);
        bt2.Start();
        bt2.ChooseMove(0, 0); bt2.ChooseMove(1, 0); bt2.Step();
        bt2.ChooseMove(0, 1); bt2.ChooseMove(1, 0); bt2.Step();
        CHECK(bt2.Get(1).hp == 196);
        CHECK(rng2.Empty());
    }
    { // Sol + Thunder: objetivo con paraguas 70 (raw 69 acierta); sin paraguas 50 (raw 49 acierta).
        ScriptedRng rng({69, 1, 15, 99});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"sunnyday", "thunder"})},
                  std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "utilityumbrella", {"splash"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0); bt.ChooseMove(1, 0); bt.Step();
        bt.ChooseMove(0, 1); bt.ChooseMove(1, 0); bt.Step();
        CHECK(bt.Get(1).hp == 196);
        CHECK(rng.Empty());
        ScriptedRng rng2({49, 1, 15, 99});
        Battle bt2(d, std::vector<BattlePokemon>{Mon("mew", 50, {"sunnyday", "thunder"})},
                   std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng2);
        bt2.Start();
        bt2.ChooseMove(0, 0); bt2.ChooseMove(1, 0); bt2.Step();
        bt2.ChooseMove(0, 1); bt2.ChooseMove(1, 0); bt2.Step();
        CHECK(bt2.Get(1).hp == 196);
        CHECK(rng2.Empty());
    }
    { // Sol + Ice Beam: con paraguas en el objetivo se congela y se descongela en su accion ([5,0]); sin, inmune.
        ScriptedRng rng({0, 1, 15, 0, 0});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"sunnyday", "icebeam"})},
                  std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "utilityumbrella", {"splash"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0); bt.ChooseMove(1, 0); bt.Step();
        bt.ChooseMove(0, 1); bt.ChooseMove(1, 0); bt.Step();
        CHECK(bt.Get(1).hp == 203 && bt.Get(1).status == Status::None);
        CHECK(rng.Empty());
        ScriptedRng rng2({0, 1, 15, 0});
        Battle bt2(d, std::vector<BattlePokemon>{Mon("mew", 50, {"sunnyday", "icebeam"})},
                   std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng2);
        bt2.Start();
        bt2.ChooseMove(0, 0); bt2.ChooseMove(1, 0); bt2.Step();
        bt2.ChooseMove(0, 1); bt2.ChooseMove(1, 0); bt2.Step();
        CHECK(bt2.Get(1).hp == 203 && bt2.Get(1).status == Status::None);
        CHECK(rng2.Empty());
    }
    { // Solar Power: con paraguas no pierde PS en sol (T1 y T2 235); sin paraguas 206 y 177.
        ScriptedRng rng({});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"sunnyday", "splash"})},
                  std::vector<BattlePokemon>{MonIt("snorlax", 50, "solarpower", "utilityumbrella", {"splash"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0); bt.ChooseMove(1, 0); bt.Step();
        CHECK(bt.Get(1).hp == 235);
        bt.ChooseMove(0, 1); bt.ChooseMove(1, 0); bt.Step();
        CHECK(bt.Get(1).hp == 235);
        CHECK(rng.Empty());
        ScriptedRng rng2({});
        Battle bt2(d, std::vector<BattlePokemon>{Mon("mew", 50, {"sunnyday", "splash"})},
                   std::vector<BattlePokemon>{MonAb("snorlax", 50, "solarpower", {"splash"})}, rng2);
        bt2.Start();
        bt2.ChooseMove(0, 0); bt2.ChooseMove(1, 0); bt2.Step();
        CHECK(bt2.Get(1).hp == 206);
        bt2.ChooseMove(0, 1); bt2.ChooseMove(1, 0); bt2.Step();
        CHECK(bt2.Get(1).hp == 177);
        CHECK(rng2.Empty());
    }
    { // Dry Skin en lluvia: con paraguas no cura (213); sin paraguas cura hasta 235.
        ScriptedRng rng({0, 1, 15});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"tackle", "raindance"})},
                  std::vector<BattlePokemon>{MonIt("snorlax", 50, "dryskin", "utilityumbrella", {"splash"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0); bt.ChooseMove(1, 0); bt.Step();
        CHECK(bt.Get(1).hp == 213);
        // T2 Rain Dance no consume RNG (la cola ya esta vacia)
        bt.ChooseMove(0, 1); bt.ChooseMove(1, 0); bt.Step();
        CHECK(bt.Get(1).hp == 213);
        CHECK(rng.Empty());
        ScriptedRng rng2({0, 1, 15});
        Battle bt2(d, std::vector<BattlePokemon>{Mon("mew", 50, {"tackle", "raindance"})},
                   std::vector<BattlePokemon>{MonAb("snorlax", 50, "dryskin", {"splash"})}, rng2);
        bt2.Start();
        bt2.ChooseMove(0, 0); bt2.ChooseMove(1, 0); bt2.Step();
        bt2.ChooseMove(0, 1); bt2.ChooseMove(1, 0); bt2.Step();
        CHECK(bt2.Get(1).hp == 235);
        CHECK(rng2.Empty());
    }
    { // Swift Swim: en lluvia con paraguas Kingdra (105) no dobla y Mew (120) mueve primero; sin paraguas va antes.
        for (int withUmbrella = 1; withUmbrella >= 0; --withUmbrella) {
            ScriptedRng rng({0, 1, 15, 0, 1, 15});
            const char* item = withUmbrella ? "utilityumbrella" : "";
            Battle bt(d, std::vector<BattlePokemon>{MonIt("kingdra", 50, "swiftswim", item, {"splash", "tackle"})},
                      std::vector<BattlePokemon>{Mon("mew", 50, {"raindance", "tackle"})}, rng);
            bt.Start();
            bt.ChooseMove(0, 0); bt.ChooseMove(1, 0); bt.Step();
            bt.ChooseMove(0, 1); bt.ChooseMove(1, 1); bt.Step();
            CHECK(bt.Get(0).hp == 133 && bt.Get(1).hp == 160);
            std::vector<int> ms = MoveSides(bt);
            CHECK(ms.size() == 2);
            if (withUmbrella) CHECK(ms[0] == 1);
            else CHECK(ms[0] == 0);
            CHECK(rng.Empty());
        }
    }
    // --- Punching Glove / Protective Pads ---
    {
        Battle bt = run(MonIt("perrserker", 50, "toughclaws", "punchingglove", {"icepunch"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15, 99});
        CHECK(bt.Get(1).hp == 187);
        Battle bt2 = run(MonAb("perrserker", 50, "toughclaws", {"icepunch"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15, 99});
        CHECK(bt2.Get(1).hp == 179);
        Battle bt3 = run(MonIt("perrserker", 50, "", "punchingglove", {"icepunch"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15, 99});
        CHECK(bt3.Get(1).hp == 187);
        Battle bt4 = run(Mon("perrserker", 50, {"icepunch"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15, 99});
        CHECK(bt4.Get(1).hp == 191);
        Battle bt5 = run(MonIt("mew", 50, "", "punchingglove", {"icepunch"}), MonIt("snorlax", 50, "", "rockyhelmet", {"splash"}), {0, 1, 15, 99});
        CHECK(bt5.Get(0).hp == 175 && bt5.Get(1).hp == 190);
        Battle bt6 = run(MonIt("mew", 50, "", "protectivepads", {"tackle"}), MonIt("snorlax", 50, "", "rockyhelmet", {"splash"}), {0, 1, 15});
        CHECK(bt6.Get(0).hp == 175 && bt6.Get(1).hp == 213);
        Battle bt7 = run(Mon("mew", 50, {"tackle"}), MonIt("snorlax", 50, "", "rockyhelmet", {"splash"}), {0, 1, 15});
        CHECK(bt7.Get(0).hp == 146 && bt7.Get(1).hp == 213);
    }
    // --- Opcionales: Iron Ball, Macho Brace/Power items, Float Stone, Ring Target ---
    {
        ScriptedRng rng({0, 1, 15, 0, 1, 15});
        Battle bt(d, std::vector<BattlePokemon>{MonIt("mew", 50, "", "ironball", {"tackle"})},
                  std::vector<BattlePokemon>{Mon("marowak", 50, {"tackle"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0); bt.ChooseMove(1, 0); bt.Step();
        CHECK(bt.Get(0).hp == 162 && bt.Get(1).hp == 120);
        std::vector<int> ms = MoveSides(bt);
        CHECK(ms.size() == 2 && ms[0] == 1);
        CHECK(rng.Empty());
        Battle bt2 = run(Mon("mew", 50, {"earthquake"}), MonIt("pidgeot", 50, "", "ironball", {"splash"}), {0, 1, 15});
        CHECK(bt2.Get(1).hp == 110);
        Battle bt3 = run(Mon("mew", 50, {"earthquake"}), MonIt("gengar", 50, "levitate", "ironball", {"splash"}), {0, 1, 15});
        CHECK(bt3.Get(1).hp == 21);
        for (const char* item : {"machobrace", "powerbracer", "poweranklet", "powerband", "powerbelt", "powerlens", "powerweight"}) {
            ScriptedRng rngP({0, 1, 15, 0, 1, 15});
            Battle btP(d, std::vector<BattlePokemon>{MonIt("mew", 50, "", item, {"tackle"})},
                       std::vector<BattlePokemon>{Mon("marowak", 50, {"tackle"})}, rngP);
            btP.Start();
            btP.ChooseMove(0, 0); btP.ChooseMove(1, 0); btP.Step();
            std::vector<int> msP = MoveSides(btP);
            CHECK(msP.size() == 2 && msP[0] == 1);
            CHECK(btP.Get(0).hp == 162 && btP.Get(1).hp == 120);
            CHECK(rngP.Empty());
        }
        Battle bt4 = run(Mon("mew", 50, {"lowkick"}), MonIt("regirock", 50, "", "floatstone", {"splash"}), {0, 1, 15});
        CHECK(bt4.Get(1).hp == 111);
        Battle bt5 = run(Mon("mew", 50, {"lowkick"}), Mon("regirock", 50, {"splash"}), {0, 1, 15});
        CHECK(bt5.Get(1).hp == 105);
        Battle bt6 = run(Mon("mew", 50, {"tackle"}), MonIt("gengar", 50, "", "ringtarget", {"splash"}), {0, 1, 15});
        CHECK(bt6.Get(1).hp == 112);
        Battle bt7 = run(Mon("mew", 50, {"earthquake"}), MonIt("pidgeot", 50, "", "ringtarget", {"splash"}), {0, 1, 15});
        CHECK(bt7.Get(1).hp == 110);
        Battle bt8 = run(Mon("mew", 50, {"thunderbolt"}), MonIt("sandshrew", 50, "", "ringtarget", {"splash"}), {0, 1, 15, 0, 0});
        CHECK(bt8.Get(1).hp == 43 && bt8.Get(1).status == Status::Paralysis);
        // Ring Target NO anula Levitate (Tierra sigue siendo inmune) ni Air Balloon.
        Battle bt9 = run(Mon("mew", 50, {"earthquake"}), MonIt("gengar", 50, "levitate", "ringtarget", {"splash"}), {});
        CHECK(bt9.Get(1).hp == 135);
    }
}

TEST(m1h5_species_items) {
    CcData& d = D();
    auto run = [&](BattlePokemon a, BattlePokemon b, std::vector<int> q) {
        ScriptedRng rng(q);
        Battle bt(d, std::vector<BattlePokemon>{a}, std::vector<BattlePokemon>{b}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(rng.Empty());
        return bt;
    };
    // Light Ball (Pikachu y formas; no Raichu/Pichu): Atk y SpA x2.
    {
        CHECK(run(MonIt("pikachu", 50, "", "lightball", {"thunderbolt"}), Mon("blastoise", 50, {"splash"}), {0, 1, 15, 99}).Get(1).hp == 38);
        CHECK(run(Mon("pikachu", 50, {"thunderbolt"}), Mon("blastoise", 50, {"splash"}), {0, 1, 15, 99}).Get(1).hp == 94);
        CHECK(run(MonIt("pikachualola", 50, "", "lightball", {"thunderbolt"}), Mon("blastoise", 50, {"splash"}), {0, 1, 15, 99}).Get(1).hp == 38);
        CHECK(run(MonIt("raichu", 50, "", "lightball", {"thunderbolt"}), Mon("blastoise", 50, {"splash"}), {0, 1, 15, 99}).Get(1).hp == 64);
        CHECK(run(MonIt("pikachu", 50, "", "lightball", {"tackle"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15}).Get(1).hp == 207);
        CHECK(run(Mon("pikachu", 50, {"tackle"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15}).Get(1).hp == 221);
        CHECK(run(MonIt("pichu", 50, "", "lightball", {"tackle"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15}).Get(1).hp ==
              run(Mon("pichu", 50, {"tackle"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15}).Get(1).hp);
    }
    // Thick Club (Cubone/Marowak y Marowak-Alola): Atk x2.
    {
        CHECK(run(MonIt("marowak", 50, "", "thickclub", {"earthquake"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15}).Get(1).hp == 102);
        CHECK(run(Mon("marowak", 50, {"earthquake"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15}).Get(1).hp == 168);
        CHECK(run(MonIt("marowakalola", 50, "", "thickclub", {"earthquake"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15}).Get(1).hp == 146);
        Battle c1 = run(MonIt("cubone", 50, "", "thickclub", {"earthquake"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15});
        Battle c2 = run(Mon("cubone", 50, {"earthquake"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15});
        CHECK(c1.Get(1).hp < c2.Get(1).hp);
    }
    // Deep Sea Tooth (SpA x2 de Clamperl) y Deep Sea Scale (SpD x2 de Clamperl).
    {
        CHECK(run(MonIt("clamperl", 50, "", "deepseatooth", {"watergun"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15}).Get(1).hp == 202);
        CHECK(run(Mon("clamperl", 50, {"watergun"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15}).Get(1).hp == 219);
        CHECK(run(Mon("mew", 50, {"psychic"}), MonIt("clamperl", 50, "", "deepseascale", {"splash"}), {0, 1, 15, 99}).Get(1).hp == 68);
        CHECK(run(Mon("mew", 50, {"psychic"}), Mon("clamperl", 50, {"splash"}), {0, 1, 15, 99}).Get(1).hp == 28);
    }
    // Metal Powder (Def x2 de Ditto) y Quick Powder (Vel x2 de Ditto: mueve antes que Pikachu 110).
    {
        CHECK(run(Mon("mew", 50, {"tackle"}), MonIt("ditto", 50, "", "metalpowder", {"splash"}), {0, 1, 15}).Get(1).hp == 109);
        CHECK(run(Mon("mew", 50, {"tackle"}), Mon("ditto", 50, {"splash"}), {0, 1, 15}).Get(1).hp == 95);
        ScriptedRng rng({0, 1, 15, 0, 1, 15});
        Battle bt(d, std::vector<BattlePokemon>{MonIt("ditto", 50, "", "quickpowder", {"tackle"})},
                  std::vector<BattlePokemon>{Mon("pikachu", 50, {"tackle"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0); bt.ChooseMove(1, 0); bt.Step();
        CHECK(bt.Get(0).hp == 106 && bt.Get(1).hp == 85);
        std::vector<int> ms = MoveSides(bt);
        CHECK(ms.size() == 2 && ms[0] == 0);
        CHECK(rng.Empty());
        ScriptedRng rng2({0, 1, 15, 0, 1, 15});
        Battle bt2(d, std::vector<BattlePokemon>{Mon("ditto", 50, {"tackle"})},
                   std::vector<BattlePokemon>{Mon("pikachu", 50, {"tackle"})}, rng2);
        bt2.Start();
        bt2.ChooseMove(0, 0); bt2.ChooseMove(1, 0); bt2.Step();
        std::vector<int> ms2 = MoveSides(bt2);
        CHECK(ms2.size() == 2 && ms2[0] == 1);
        CHECK(rng2.Empty());
    }
    // Lucky Punch (Chansey; no Blissey): +2 critRatio (1/2 -> Random(2)); con raw 2 Chansey critica y Blissey no.
    {
        Battle bt = run(MonIt("chansey", 50, "", "luckypunch", {"tackle"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15});
        CHECK(bt.Get(1).hp == 228);
        Battle bt2 = run(MonIt("blissey", 50, "", "luckypunch", {"tackle"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15});
        CHECK(bt2.Get(1).hp == 226);
        Battle bt3 = run(MonIt("chansey", 50, "", "luckypunch", {"tackle"}), Mon("snorlax", 50, {"splash"}), {0, 2, 15});
        Battle bt4 = run(Mon("chansey", 50, {"tackle"}), Mon("snorlax", 50, {"splash"}), {0, 2, 15});
        Battle bt5 = run(MonIt("blissey", 50, "", "luckypunch", {"tackle"}), Mon("snorlax", 50, {"splash"}), {0, 2, 15});
        CHECK(bt3.Get(1).hp < bt4.Get(1).hp); // Chansey con Lucky Punch critica con raw 2 (Random(2) -> 0)
        CHECK(bt5.Get(1).hp == bt2.Get(1).hp); // Blissey con raw 2 no critica (Random(24) -> 2)
    }
    // Stick / Leek: +2 critRatio para Farfetch'd (Stick y Leek), Farfetch'd-Galar (Leek) y Sirfetch'd (Leek).
    {
        Battle base = run(Mon("mew", 50, {"tackle"}), Mon("snorlax", 50, {"splash"}), {0, 1, 15});
        CHECK(base.Get(1).hp == 213);
        Battle sir1 = run(MonIt("sirfetchd", 50, "", "leek", {"tackle"}), Mon("snorlax", 50, {"splash"}), {0, 2, 15});
        Battle sir2 = run(Mon("sirfetchd", 50, {"tackle"}), Mon("snorlax", 50, {"splash"}), {0, 2, 15});
        CHECK(sir1.Get(1).hp < sir2.Get(1).hp);
        Battle fa1 = run(MonIt("farfetchd", 50, "", "stick", {"tackle"}), Mon("snorlax", 50, {"splash"}), {0, 2, 15});
        Battle fa2 = run(Mon("farfetchd", 50, {"tackle"}), Mon("snorlax", 50, {"splash"}), {0, 2, 15});
        CHECK(fa1.Get(1).hp < fa2.Get(1).hp);
        Battle fg1 = run(MonIt("farfetchdgalar", 50, "", "leek", {"tackle"}), Mon("snorlax", 50, {"splash"}), {0, 2, 15});
        Battle fg2 = run(Mon("farfetchdgalar", 50, {"tackle"}), Mon("snorlax", 50, {"splash"}), {0, 2, 15});
        CHECK(fg1.Get(1).hp < fg2.Get(1).hp);
        Battle mewLeek = run(MonIt("mew", 50, "", "leek", {"tackle"}), Mon("snorlax", 50, {"splash"}), {0, 2, 15});
        Battle mewPlain = run(Mon("mew", 50, {"tackle"}), Mon("snorlax", 50, {"splash"}), {0, 2, 15});
        CHECK(mewLeek.Get(1).hp == mewPlain.Get(1).hp);
    }
}

// ---------------------------------------------------------------- M1l-e: phazing, pivotes, prioridad, Focus Punch

static bool HasFailedText(const Battle& b, int side, const char* text) {
    for (const Event& e : b.Events()) {
        if (e.type == EventType::Failed && e.side == side && e.text == text) return true;
    }
    return false;
}

static bool HasSwitchedFrom(const Battle& b, int side, const char* moveId, int teamIndex = -1, const char* species = nullptr) {
    for (const Event& e : b.Events()) {
        if (e.type != EventType::Switched || e.side != side || e.moveId != moveId) continue;
        if (teamIndex >= 0 && e.value != teamIndex) continue;
        if (species && e.text != species) continue;
        return true;
    }
    return false;
}

TEST(m1le_phazing_roar_whirlwind) {
    CcData& d = D();
    // Sonda m1le_roar_drag_2bench: Snorlax Tackle (prio 0) pega antes que Roar (-6): Mew 175->150; Roar arrastra con
    // Random(2) raw 0 -> Pikachu (indice fijo 1).
    {
        ScriptedRng rng({0, 23, 15, 0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"roar", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"}), Mon("pikachu", 50, {"splash"}), Mon("blastoise", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 150);
        CHECK(b.Get(1).speciesId == "pikachu" && b.ActiveIndex(1) == 1 && b.Get(1).hp == 110);
        CHECK(HasSwitchedFrom(b, 1, "drag", 1, "pikachu"));
        CHECK(!b.NeedsPivotSwitch(1) && b.TurnCount() == 1);
        CHECK(rng.Empty());
    }
    // Whirlwind con banca de 3 y Random(2) raw 1 -> Blastoise (indice 2); una sola tirada (Snorlax Splash no tira).
    {
        ScriptedRng rng({1});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"whirlwind", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"}), Mon("pikachu", 50, {"splash"}), Mon("blastoise", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).speciesId == "blastoise" && b.ActiveIndex(1) == 2 && b.Get(1).hp == 154);
        CHECK(b.Get(0).hp == 175 && rng.Empty());
    }
    // Sonda m1le_roar_no_bench: sin banca el movimiento falla (-fail, fallido, sin tiradas): Stomping Tantrum dobla
    // (235 -> 155 = 80).
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"roar", "stompingtantrum"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(HasFailedText(b, 0, "noeffect"));
        CHECK(b.Get(1).speciesId == "snorlax" && b.Get(1).hp == 235);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 155);
        CHECK(rng.Empty());
    }
    // Sonda m1le_roar_soundproof: Soundproof (flags.sound) es inmune antes de precision: Roar falla (Stomping dobla).
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"roar", "stompingtantrum"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "soundproof", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(HasFailedText(b, 0, "abilityimmune"));
        CHECK(b.Get(1).hp == 235);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 155);
        CHECK(rng.Empty());
    }
    // possibleSwitches excluye debilitados y activos: Pikachu L5 cae con Swift (accuracy true, sin tirada de precision),
    // entra Snorlax por reemplazo y Whirlwind solo puede arrastrar a Blastoise (Random(1) consumido igualmente).
    {
        ScriptedRng rng({23, 15, 0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"swift", "roar", "splash"})},
                 std::vector<BattlePokemon>{Mon("pikachu", 5, {"splash"}), Mon("snorlax", 50, {"splash"}), Mon("blastoise", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // Swift debilita a Pikachu
        CHECK(b.TeamMember(1, 0).fainted && b.NeedsReplacement(1) && b.TurnCount() == 1);
        b.ChooseSwitch(1, 1);
        b.Step(); // reemplazo: Snorlax
        CHECK(b.Get(1).speciesId == "snorlax" && b.TurnCount() == 1);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // Roar: banca viva = Blastoise (indice 2)
        CHECK(b.Get(1).speciesId == "blastoise" && b.ActiveIndex(1) == 2);
        CHECK(rng.Empty());
    }
}

TEST(m1le_dragontail_forces_switch_only_alive) {
    CcData& d = D();
    // Sonda m1le_dragontail_drag: 90 % de precision, dano 33 (235 -> 202), Random(2) raw 1 -> Blastoise (indice 2).
    {
        ScriptedRng rng({0, 23, 15, 1});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"dragontail", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"}), Mon("pikachu", 50, {"splash"}), Mon("blastoise", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).speciesId == "blastoise" && b.ActiveIndex(1) == 2 && b.Get(1).hp == 154);
        CHECK(b.TeamMember(1, 0).hp == 202 && b.TurnCount() == 1);
        CHECK(HasSwitchedFrom(b, 1, "drag", 2, "blastoise"));
        CHECK(rng.Empty());
    }
    // Sonda m1le_dragontail_ko_no_drag: si el golpe debilita (Snorlax L5) no hay arrastre ni Random de drag.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"dragontail", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 5, {"splash"}), Mon("pikachu", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).fainted && b.Get(1).speciesId == "snorlax");
        CHECK(b.NeedsReplacement(1) && b.TurnCount() == 1);
        b.ChooseSwitch(1, 1);
        b.Step();
        CHECK(b.Get(1).speciesId == "pikachu" && b.Get(1).hp == 110 && b.TurnCount() == 1);
        CHECK(rng.Empty());
    }
    // Sonda m1le_dragontail_miss: fallo de precision (90 %, raw 99): sin dano ni arrastre; Stomping Tantrum dobla (155).
    {
        ScriptedRng rng({99, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"dragontail", "stompingtantrum"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"}), Mon("pikachu", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).speciesId == "snorlax" && b.Get(1).hp == 235 && b.ActiveIndex(1) == 0);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 155);
        CHECK(rng.Empty());
    }
    // Sonda m1le_dragontail_hazards: SR + 1 capa Spikes en el lado rival: el arrastrado (Pikachu) 110 -> 97 -> 84.
    {
        ScriptedRng rng({0, 23, 15, 0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"stealthrock", "spikes", "dragontail"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"}), Mon("pikachu", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).speciesId == "pikachu" && b.Get(1).hp == 84);
        CHECK(b.TurnCount() == 3 && rng.Empty());
    }
    // Dragon Tail mas rapido que Circle Throw del rival (ambos -6): drag y la accion pendiente del arrastrado se
    // cancela (Pikachu no ataca; Mew 175). Sonda m1le_dragontail_cancels_action.
    {
        ScriptedRng rng({0, 23, 15, 0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"dragontail", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"circlethrow", "splash"}), Mon("pikachu", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 175);
        CHECK(b.Get(1).speciesId == "pikachu" && b.TeamMember(1, 0).hp == 202);
        CHECK(rng.Empty());
    }
    // Casco Dentado: el usuario cae DESPUES de marcar forceSwitchFlag (Showdown 0.11.11): el rival es arrastrado igual.
    {
        ScriptedRng rng({0, 23, 15, 0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"dragontail", "splash"}), Mon("pikachu", 50, {"splash"})},
                 std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "rockyhelmet", {"splash"}), Mon("pikachu", 50, {"splash"})}, rng);
        b.Start();
        b.Mutable(0).hp = 10;
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).speciesId == "pikachu" && b.Get(1).hp == 110);
        CHECK(b.TeamMember(0, 0).fainted && b.NeedsReplacement(0));
        CHECK(rng.Empty());
    }
}

TEST(m1le_uturn_pivot_midturn_and_hazards) {
    CcData& d = D();
    // Sonda m1le_uturn_pivot: Mew U-turn 38 (Snorlax 235 -> 197), pausa con NeedsPivotSwitch(0), solo ChooseSwitch
    // valido; al reanudar entra Pikachu y el Tackle pendiente de Snorlax lo golpea (110 -> 59).
    {
        ScriptedRng rng({0, 23, 15, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"uturn", "splash"}), Mon("pikachu", 50, {"thunderbolt", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 197 && b.Get(0).speciesId == "mew" && b.Get(0).hp == 175);
        CHECK(b.NeedsPivotSwitch(0) && !b.NeedsPivotSwitch(1) && !b.NeedsRevivalChoice(0));
        CHECK(!b.BothChosen() && b.TurnCount() == 0);
        b.ChooseSwitch(0, 0);
        CHECK(!b.BothChosen()); // no se puede elegir al activo
        b.ChooseMove(0, 0);
        CHECK(!b.BothChosen()); // ni un movimiento durante el pivote
        b.ChooseSwitch(0, 1);
        CHECK(b.BothChosen());
        b.Step();
        CHECK(b.Get(0).speciesId == "pikachu" && b.Get(0).hp == 59);
        CHECK(b.Get(1).hp == 197 && b.TurnCount() == 1 && !b.NeedsPivotSwitch(0));
        CHECK(HasSwitchedFrom(b, 0, "uturn", 1, "pikachu"));
        CHECK(rng.Empty());
    }
    // Sonda m1le_uturn_no_bench: sin banca U-turn hace dano y no pausa; cuenta como exito (Stomping Tantrum 40: 197 -> 157).
    {
        ScriptedRng rng({0, 23, 15, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"uturn", "stompingtantrum"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(!b.NeedsPivotSwitch(0) && b.Get(1).hp == 197 && b.TurnCount() == 1);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 157);
        CHECK(rng.Empty());
    }
    // Sonda m1le_uturn_ko_pivot: U-turn debilita a Snorlax L5 y aun asi pivotea; tras entrar Pikachu, p2 reemplaza
    // con Blastoise sin gastar turno extra (TurnCount sigue 1).
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"uturn", "splash"}), Mon("pikachu", 50, {"splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 5, {"tackle", "splash"}), Mon("blastoise", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).fainted && b.NeedsPivotSwitch(0) && b.TurnCount() == 0);
        b.ChooseSwitch(0, 1);
        b.Step();
        CHECK(b.Get(0).speciesId == "pikachu" && b.TurnCount() == 1);
        CHECK(b.NeedsReplacement(1) && !b.NeedsPivotSwitch(0));
        b.ChooseSwitch(1, 1);
        b.Step();
        CHECK(b.Get(1).speciesId == "blastoise" && b.Get(1).hp == 154 && b.TurnCount() == 1);
        CHECK(rng.Empty());
    }
    // Volt Switch inmune contra Sandshrew (Tierra): sin pivote y fallido (Stomping Tantrum dobla: 125 -> 60).
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"voltswitch", "stompingtantrum"}), Mon("pikachu", 50, {"splash"})},
                 std::vector<BattlePokemon>{Mon("sandshrew", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(!b.NeedsPivotSwitch(0) && b.Get(1).hp == 125 && b.Get(0).speciesId == "mew");
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 60);
        CHECK(rng.Empty());
    }
    // Sondas m1le_voltswitch_pivot / m1le_flipturn_pivot: dano con STAB/poder propios y pivote; el Tackle pendiente
    // golpea al que entra (Pikachu 59).
    {
        ScriptedRng rng({0, 23, 15, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"voltswitch", "splash"}), Mon("pikachu", 50, {"splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 210 && b.NeedsPivotSwitch(0));
        b.ChooseSwitch(0, 1);
        b.Step();
        CHECK(b.Get(0).speciesId == "pikachu" && b.Get(0).hp == 59 && b.TurnCount() == 1);
        CHECK(HasSwitchedFrom(b, 0, "voltswitch"));
        CHECK(rng.Empty());

        ScriptedRng rng2({0, 23, 15, 0, 23, 15});
        Battle b2(d, std::vector<BattlePokemon>{Mon("mew", 50, {"flipturn", "splash"}), Mon("pikachu", 50, {"splash"})},
                  std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng2);
        b2.Start();
        b2.ChooseMove(0, 0);
        b2.ChooseMove(1, 0);
        b2.Step();
        CHECK(b2.Get(1).hp == 202 && b2.NeedsPivotSwitch(0));
        b2.ChooseSwitch(0, 1);
        b2.Step();
        CHECK(b2.Get(0).speciesId == "pikachu" && b2.Get(0).hp == 59 && b2.TurnCount() == 1);
        CHECK(HasSwitchedFrom(b2, 0, "flipturn"));
        CHECK(rng2.Empty());
    }
    // Sonda m1le_uturn_lifeorb: Life Orb (dano 49: 235 -> 186; retroceso 17: Mew 175 -> 158) y pivote; al reanudar,
    // Tackle pendiente a Pikachu (59).
    {
        ScriptedRng rng({0, 23, 15, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonIt("mew", 50, "", "lifeorb", {"uturn", "splash"}), Mon("pikachu", 50, {"splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 186 && b.Get(0).hp == 158 && b.NeedsPivotSwitch(0));
        b.ChooseSwitch(0, 1);
        b.Step();
        CHECK(b.Get(0).speciesId == "pikachu" && b.Get(0).hp == 59);
        CHECK(b.TeamMember(0, 0).hp == 158 && b.TurnCount() == 1);
        CHECK(rng.Empty());
    }
    // Life Orb debilita al usuario con el retroceso: NO hay pivote; reemplazo normal.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonIt("mew", 50, "", "lifeorb", {"uturn", "splash"}), Mon("pikachu", 50, {"splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.Mutable(0).hp = 10;
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 186 && b.Get(0).fainted);
        CHECK(!b.NeedsPivotSwitch(0) && b.NeedsReplacement(0) && b.TurnCount() == 1);
        CHECK(rng.Empty());
    }
    // Casco Dentado debilita a Mew con U-turn: tampoco hay pivote (reemplazo normal).
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"uturn", "splash"}), Mon("pikachu", 50, {"splash"})},
                 std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "rockyhelmet", {"splash"})}, rng);
        b.Start();
        b.Mutable(0).hp = 10;
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 197 && b.Get(0).fainted);
        CHECK(!b.NeedsPivotSwitch(0) && b.NeedsReplacement(0));
        CHECK(rng.Empty());
    }
    // Sonda m1le_uturn_hazards: Stealth Rock en el lado de p1: Pikachu entra por el pivote y recibe 13 (110 -> 97).
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"splash", "uturn"}), Mon("pikachu", 50, {"splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"stealthrock", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.SideLayers(0, "stealthrock") == 1);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.NeedsPivotSwitch(0) && b.Get(0).speciesId == "mew");
        b.ChooseSwitch(0, 1);
        b.Step();
        CHECK(b.Get(0).speciesId == "pikachu" && b.Get(0).hp == 97 && b.TurnCount() == 2);
        CHECK(rng.Empty());
    }
}

TEST(m1le_parting_shot_conditional_pivot) {
    CcData& d = D();
    // Sonda m1le_partingshot: Parting Shot (1 tirada de precision) baja Atk y SpA -1 (sin tiradas de boost) y pivotea;
    // Pikachu entra y recibe el Tackle pendiente (110 -> 77).
    {
        ScriptedRng rng({0, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"partingshot", "splash"}), Mon("pikachu", 50, {"splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).boosts[StatAtk] == -1 && b.Get(1).boosts[StatSpa] == -1);
        CHECK(b.NeedsPivotSwitch(0) && b.Get(1).hp == 235 && !b.NeedsRevivalChoice(0));
        b.ChooseSwitch(0, 1);
        b.Step();
        CHECK(b.Get(0).speciesId == "pikachu" && b.Get(0).hp == 77);
        CHECK(HasSwitchedFrom(b, 0, "partingshot", 1, "pikachu"));
        CHECK(b.TurnCount() == 1 && rng.Empty());
    }
    // Sonda m1le_partingshot_clearamulet: Clear Amulet bloquea ambas bajadas; Showdown NO da el movimiento por fallido
    // (Stomping Tantrum siguiente 40: 235 -> 195) y no hay pivote.
    {
        ScriptedRng rng({0, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"partingshot", "stompingtantrum"}), Mon("pikachu", 50, {"splash"})},
                 std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "clearamulet", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(!b.NeedsPivotSwitch(0) && b.Get(0).speciesId == "mew" && b.Get(1).boosts[StatAtk] == 0 && b.Get(1).boosts[StatSpa] == 0);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 195);
        CHECK(rng.Empty());
    }
    // Objetivo ya a -6 en Atk y SpA: nada cambia, sin pivote y sin fallo (Stomping Tantrum 40: 235 -> 195).
    {
        ScriptedRng rng({0, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"partingshot", "stompingtantrum"}), Mon("pikachu", 50, {"splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.Mutable(1).boosts[StatAtk] = -6;
        b.Mutable(1).boosts[StatSpa] = -6;
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(!b.NeedsPivotSwitch(0) && b.Get(1).boosts[StatAtk] == -6 && b.Get(1).boosts[StatSpa] == -6);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 195);
        CHECK(rng.Empty());
    }
    // Sonda m1le_partingshot_no_bench: sin banca baja las etapas, no pivotea y cuenta como exito (Stomping 195).
    {
        ScriptedRng rng({0, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"partingshot", "stompingtantrum"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(!b.NeedsPivotSwitch(0) && b.Get(1).boosts[StatAtk] == -1 && b.Get(1).boosts[StatSpa] == -1);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 195);
        CHECK(rng.Empty());
    }
    // Sonda m1le_partingshot_soundproof: Soundproof lo inmuniza sin tiradas; fallido (Stomping dobla: 155).
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"partingshot", "stompingtantrum"}), Mon("pikachu", 50, {"splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "soundproof", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(HasFailedText(b, 0, "abilityimmune") && !b.NeedsPivotSwitch(0) && b.Get(1).hp == 235);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 155);
        CHECK(rng.Empty());
    }
    // Fallo de precision (100 % de base, evasion +1 del objetivo = 75 %): raw 99 falla; no baja nada, no pivotea y
    // el movimiento cuenta como fallido (Stomping Tantrum dobla con raw 0: 235 -> 155).
    {
        ScriptedRng rng({99, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"partingshot", "stompingtantrum"}), Mon("pikachu", 50, {"splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.Mutable(1).boosts[StatEvasion] = 1;
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(!b.NeedsPivotSwitch(0) && b.Get(1).boosts[StatAtk] == 0);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 155); // 80 doblado con evasion +1 restante (raw 0 acierta)
        CHECK(rng.Empty());
    }
}

TEST(m1le_teleport_chilly_batonpass_revival) {
    CcData& d = D();
    // Sonda m1le_teleport_pivot: prioridad -6: el Tackle de Snorlax pega antes (Mew 175 -> 150); luego pausa y entra
    // Pikachu sin que Snorlax vuelva a actuar.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"teleport", "splash"}), Mon("pikachu", 50, {"splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 150 && b.NeedsPivotSwitch(0) && b.TurnCount() == 0);
        b.ChooseSwitch(0, 1);
        b.Step();
        CHECK(b.Get(0).speciesId == "pikachu" && b.Get(0).hp == 110 && b.TurnCount() == 1);
        CHECK(HasSwitchedFrom(b, 0, "teleport"));
        CHECK(rng.Empty());
    }
    // Sonda m1le_teleport_no_bench: sin banca falla (-fail, sin tiradas); Stomping Tantrum dobla (155).
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"teleport", "stompingtantrum"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(!b.NeedsPivotSwitch(0) && HasFailedText(b, 0, "noeffect"));
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 155);
        CHECK(rng.Empty());
    }
    // Sonda m1le_chilly_prepare_pivot: Prepare "chillyreception" (-prepare [premajor]), nieve, pausa; Pikachu entra y
    // recibe el Tackle pendiente (59); nieve 4 turnos restantes.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"chillyreception", "splash"}), Mon("pikachu", 50, {"splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        bool sawPrepare = false;
        for (const Event& e : b.Events()) if (e.type == EventType::Prepare && e.side == 0 && e.text == "chillyreception") sawPrepare = true;
        CHECK(sawPrepare && b.CurrentWeather() == Weather::Snow && b.NeedsPivotSwitch(0));
        b.ChooseSwitch(0, 1);
        b.Step();
        CHECK(b.Get(0).speciesId == "pikachu" && b.Get(0).hp == 59);
        CHECK(b.CurrentWeather() == Weather::Snow && b.WeatherTurnsLeft() == 4 && b.TurnCount() == 1);
        CHECK(HasSwitchedFrom(b, 0, "chillyreception"));
        CHECK(rng.Empty());
    }
    // Chilly Reception dormido: -prepare se emite ANTES de cant slp; duerme, no hay pausa ni tiradas.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"chillyreception", "splash"}), Mon("pikachu", 50, {"splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.Mutable(0).status = Status::Sleep;
        b.Mutable(0).statusCounter = 2;
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        int idxPrepare = -1, idxAsleep = -1;
        for (int i = 0; i < static_cast<int>(b.Events().size()); ++i) {
            const Event& e = b.Events()[i];
            if (e.type == EventType::Prepare && e.text == "chillyreception") idxPrepare = i;
            if (e.type == EventType::Failed && e.text == "asleep") idxAsleep = i;
        }
        CHECK(idxPrepare >= 0 && idxAsleep >= 0 && idxPrepare < idxAsleep);
        CHECK(!b.NeedsPivotSwitch(0) && b.CurrentWeather() == Weather::None && b.TurnCount() == 1);
        CHECK(rng.Empty());
    }
    // Sonda m1le_batonpass_pivot: Swords Dance (+2 Atk) y Baton Pass: Pikachu hereda +2 Atk y recibe el Tackle (59).
    {
        ScriptedRng rng({0, 23, 15, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"swordsdance", "batonpass"}), Mon("pikachu", 50, {"splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).boosts[StatAtk] == 2 && b.Get(0).hp == 150);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.NeedsPivotSwitch(0) && b.Get(1).hp == 235);
        b.ChooseSwitch(0, 1);
        b.Step();
        CHECK(b.Get(0).speciesId == "pikachu" && b.Get(0).hp == 59 && b.Get(0).boosts[StatAtk] == 2);
        CHECK(b.TeamMember(0, 0).boosts[StatAtk] == 0);
        CHECK(HasSwitchedFrom(b, 0, "batonpass", 1, "pikachu"));
        CHECK(b.TurnCount() == 2 && rng.Empty());
    }
    // Sonda m1le_batonpass_no_bench: sin banca Baton Pass falla (-fail) y Stomping Tantrum dobla (11 -> 76 con +2 Atk).
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"swordsdance", "batonpass", "stompingtantrum"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(!b.NeedsPivotSwitch(0) && HasFailedText(b, 0, "noeffect"));
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 76);
        CHECK(rng.Empty());
    }
    // Baton Pass copia tambien confusion (con su duracion restante) y focusenergy (noCopy=false en Showdown).
    {
        ScriptedRng rng({0, 0, 99});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"focusenergy", "batonpass", "splash"}), Mon("pikachu", 50, {"splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"confuseray", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // Focus Energy; Confuse Ray (acc 0, Random(2,6) raw 0 -> 2)
        CHECK(b.Get(0).focusEnergy && b.Get(0).confused && b.Get(0).confusionTime == 2);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step(); // confusion 2->1, Random(100) raw 99 no se golpea; Baton Pass pausa
        CHECK(b.NeedsPivotSwitch(0) && b.Get(1).hp == 235);
        b.ChooseSwitch(0, 1);
        b.Step();
        CHECK(b.Get(0).speciesId == "pikachu" && b.Get(0).focusEnergy && b.Get(0).confused && b.Get(0).confusionTime == 1);
        CHECK(!b.TeamMember(0, 0).focusEnergy && !b.TeamMember(0, 0).confused);
        CHECK(b.TurnCount() == 2 && rng.Empty());
    }
    // Sonda m1le_shedtail_basic (M1l-a): Shed Tail con banca: sube sustituto (floor(175/4)=43) y paga
    // ceil(175/2)=88 (175 -> 87); pausa; Pikachu entra y hereda el sustituto (43) y el Tackle pendiente de Snorlax
    // lo rompe sin tocar sus PS. PP 10 -> 9.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"shedtail", "splash"}), Mon("pikachu", 50, {"splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 87 && b.Get(0).subHp == 43 && b.Get(0).pp[0] == 9);
        CHECK(!HasFailedText(b, 0, "substitute"));
        CHECK(b.NeedsPivotSwitch(0) && !b.NeedsRevivalChoice(0) && b.TurnCount() == 0 && b.Get(1).hp == 235);
        CHECK(b.SubstituteHp(0) == 43);
        b.ChooseSwitch(0, 1);
        b.Step();
        CHECK(b.Get(0).speciesId == "pikachu" && b.Get(0).hp == 110 && b.Get(0).subHp == -1);
        CHECK(HasSwitchedFrom(b, 0, "shedtail", 1, "pikachu"));
        CHECK(b.TeamMember(0, 0).subHp == -1 && b.TeamMember(0, 0).hp == 87);
        CHECK(b.Get(1).hp == 235 && b.TurnCount() == 1);
        CHECK(rng.Empty());
    }
    // Sondas m1le_shedtail_no_bench / _has_sub / _weak: onTryHit falla (-fail, fallido: Stomping Tantrum dobla
    // 235 -> 155; PP gastado, sin pagar PS ni pivotar) sin banca, con sustituto propio o con hp <= ceil(maxPS/2).
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"shedtail", "stompingtantrum"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(HasFailedText(b, 0, "noeffect") && b.Get(0).hp == 175 && b.Get(0).subHp == -1 && b.Get(0).pp[0] == 9);
        CHECK(!b.NeedsPivotSwitch(0));
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 155);
        CHECK(rng.Empty());
    }
    {
        // Con sustituto propio: falla ("substitute", fallido -> Stomping dobla).
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"substitute", "shedtail", "stompingtantrum"}), Mon("pikachu", 50, {"splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // Substitute: Mew 175 -> 132, sub 43
        CHECK(b.Get(0).hp == 132 && b.Get(0).subHp == 43);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // Shed Tail falla por tener sustituto
        CHECK(HasFailedText(b, 0, "substitute") && b.Get(0).hp == 132 && b.Get(0).subHp == 43);
        CHECK(!b.NeedsPivotSwitch(0) && b.Get(0).pp[1] == 9);
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 155);
        CHECK(rng.Empty());
    }
    {
        // HP <= ceil(maxPS/2): Mew a 75 (4 Tackles de 25): falla ("weak", fallido -> Stomping dobla).
        ScriptedRng rng({0, 23, 15, 0, 23, 15, 0, 23, 15, 0, 23, 15, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"shedtail", "splash", "stompingtantrum"}), Mon("pikachu", 50, {"splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        for (int t = 0; t < 4; ++t) {
            b.ChooseMove(0, 1);
            b.ChooseMove(1, 0);
            b.Step();
        }
        CHECK(b.Get(0).hp == 75);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(HasFailedText(b, 0, "weak") && b.Get(0).hp == 75 && b.Get(0).subHp == -1 && !b.NeedsPivotSwitch(0));
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).hp == 155);
        CHECK(rng.Empty());
    }
    // Sonda m1le_revival_blessing: Pikachu L5 cae, entra Mew por reemplazo; Revival Blessing pausa pidiendo un
    // debilitado (NeedsRevivalChoice): se elige Pikachu (indice 0), se revive con floor(20/2)=10, Mew sigue activo y
    // el Tackle pendiente de Snorlax golpea a Mew (175 -> 150).
    {
        ScriptedRng rng({0, 23, 15, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("pikachu", 5, {"splash"}), Mon("mew", 50, {"revivalblessing", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // Pikachu cae
        CHECK(b.TeamMember(0, 0).fainted && b.NeedsReplacement(0) && b.TurnCount() == 1);
        b.ChooseSwitch(0, 1);
        b.Step(); // reemplazo: Mew
        CHECK(b.Get(0).speciesId == "mew" && b.TurnCount() == 1);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // Revival Blessing: pausa pidiendo debilitado
        CHECK(b.NeedsPivotSwitch(0) && b.NeedsRevivalChoice(0) && b.TurnCount() == 1);
        b.ChooseSwitch(0, 1);
        CHECK(!b.BothChosen()); // el activo (Mew) no vale
        b.ChooseSwitch(0, 0);
        CHECK(b.BothChosen()); // Pikachu debilitado si
        b.Step();
        CHECK(!b.TeamMember(0, 0).fainted && b.TeamMember(0, 0).hp == 10 && b.TeamMember(0, 0).status == Status::None);
        CHECK(b.Get(0).speciesId == "mew" && b.Get(0).hp == 150);
        CHECK(b.TeamMember(0, 1).pp[0] == 0); // PP de Revival Blessing gastado
        CHECK(b.TurnCount() == 2 && !b.NeedsPivotSwitch(0) && !b.NeedsRevivalChoice(0));
        bool sawHeal = false;
        for (const Event& e : b.Events()) {
            if (e.type == EventType::Heal && e.side == 0 && e.moveId == "revivalblessing" && e.text == "pikachu" && e.value == 10) sawHeal = true;
        }
        CHECK(sawHeal);
        CHECK(!HasSwitchedFrom(b, 0, "revivalblessing"));
        CHECK(rng.Empty());
    }
    // Sonda m1le_revival_no_fainted: sin ningun debilitado falla (-fail, sin tiradas); Stomping Tantrum dobla (155).
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"revivalblessing", "stompingtantrum"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(!b.NeedsPivotSwitch(0) && HasFailedText(b, 0, "noeffect") && b.Get(0).pp[0] == 0);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 155);
        CHECK(rng.Empty());
    }
}

TEST(m1le_suckerpunch_upperhand_thunderclap) {
    CcData& d = D();
    // Sonda m1le_suckerpunch_vs_tackle: Sucker Punch (+1) acierta contra un Tackle pendiente: Snorlax 235 -> 197;
    // luego el Tackle golpea a Mew (175 -> 150). PP 8 -> 7.
    {
        ScriptedRng rng({0, 23, 15, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"suckerpunch", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 197 && b.Get(0).hp == 150 && b.Get(0).pp[0] == 4); // PP base 5 -> 4
        CHECK(!HasFailedText(b, 0, "noeffect"));
        CHECK(rng.Empty());
    }
    // Sonda m1le_suckerpunch_status_fail: contra Swords Dance falla sin tiradas (PP 8 -> 7, fallido: Stomping dobla
    // 235 -> 155) y Snorlax sube Atk +2.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"suckerpunch", "stompingtantrum"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"swordsdance", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(HasFailedText(b, 0, "noeffect") && b.Get(0).pp[0] == 4 && b.Get(1).boosts[StatAtk] == 2);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).hp == 155);
        CHECK(rng.Empty());
    }
    // Sonda m1le_suckerpunch_already_moved: Mew Quick Attack (+1, mas rapido) actua antes; Snorlax Sucker Punch falla.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("snorlax", 50, {"suckerpunch", "splash"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"quickattack", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 213 && b.Get(1).hp == 175 && HasFailedText(b, 0, "noeffect"));
        CHECK(b.Get(0).pp[0] == 4); // PP base 5 -> 4 aunque falle
        CHECK(rng.Empty());
    }
    // Sonda m1le_suckerpunch_vs_switch: si el rival cambia, Sucker Punch falla sin tiradas.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"suckerpunch", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"}), Mon("pikachu", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseSwitch(1, 1);
        b.Step();
        CHECK(b.Get(1).speciesId == "pikachu" && HasFailedText(b, 0, "noeffect") && b.Get(1).hp == 110);
        CHECK(rng.Empty());
    }
    // Sonda m1le_suckerpunch_sleeping_foe: el rival duerme (Spore 3 turnos) pero tiene Tackle pendiente: Sucker Punch
    // acierta (197) y luego Snorlax sigue dormido (cant slp, sin tiradas).
    {
        ScriptedRng rng({0, 1, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"spore", "suckerpunch", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // Spore: acc 0, Random(2,5) raw 1 -> 3; Snorlax duerme (3 -> 2)
        CHECK(b.Get(1).status == Status::Sleep && b.Get(1).statusCounter == 2 && b.Get(1).hp == 235);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // Sucker Punch acierta; Snorlax duerme (2 -> 1)
        CHECK(b.Get(1).hp == 197 && b.Get(1).status == Status::Sleep && b.Get(0).hp == 175);
        CHECK(HasFailedText(b, 1, "asleep"));
        CHECK(rng.Empty());
    }
    // Sonda m1le_upperhand_thunderclap: Upper Hand (+3) contra Quick Attack (+1) acierta (70: 235 -> 165), tira el
    // flinch (Random(100)) y Snorlax no se mueve; contra Tackle (prio 0) falla y el Tackle golpea (175 -> 150).
    {
        ScriptedRng rng({0, 23, 15, 99, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"upperhand", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"quickattack", "tackle"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 165 && HasFailedText(b, 1, "flinch") && b.Get(0).hp == 175);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(HasFailedText(b, 0, "noeffect") && b.Get(0).hp == 150 && b.Get(1).hp == 165);
        CHECK(rng.Empty());
    }
    // Sonda m1le_thunderclap_vs_tackle: Thunderclap (+1) acierta con Tackle pendiente: Snorlax 235 -> 210; Tackle 150.
    {
        ScriptedRng rng({0, 23, 15, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"thunderclap", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 210 && b.Get(0).hp == 150);
        CHECK(rng.Empty());
    }
}

TEST(m1le_focuspunch_focus_break) {
    CcData& d = D();
    // Sonda m1le_focuspunch_splash: Prepare "focuspunch" (-singleturn) al inicio; prioridad -3: ataca al final y
    // debilita 160 (Snorlax 235 -> 75). PP 32 -> 31.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"focuspunch", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        bool sawPrepare = false;
        for (const Event& e : b.Events()) if (e.type == EventType::Prepare && e.side == 0 && e.text == "focuspunch") sawPrepare = true;
        CHECK(sawPrepare && b.Get(1).hp == 75 && b.Get(0).pp[0] == 19 && b.Get(0).activeMoveActions == 1);
        CHECK(rng.Empty());
    }
    // Sonda m1le_focuspunch_break: el Tackle rival (prio 0, aunque Snorlax sea mas lento) rompe el foco; Focus Punch
    // no se ejecuta, NO gasta PP (32) y cuenta como fallido (Stomping Tantrum dobla: 235 -> 155).
    {
        ScriptedRng rng({0, 23, 15, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"focuspunch", "stompingtantrum"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 150 && b.Get(0).pp[0] == 20 && b.Get(1).hp == 235); // PP base 20 intacto al perder foco
        CHECK(HasFailedText(b, 0, "focuspunch"));
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).hp == 155);
        CHECK(rng.Empty());
    }
    // Focus Punch contra Swords Dance (movimiento de estado): no rompe el foco; golpea al final (75) y SD sube +2.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"focuspunch", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"swordsdance", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 75 && b.Get(1).boosts[StatAtk] == 2 && !HasFailedText(b, 0, "focuspunch"));
        CHECK(rng.Empty());
    }
    // Sonda m1le_focuspunch_vs_switch: si el rival cambia, Focus Punch golpea al que entra (Pikachu 110 -> 0).
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"focuspunch", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"}), Mon("pikachu", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseSwitch(1, 1);
        b.Step();
        CHECK(b.Get(1).speciesId == "pikachu" && b.Get(1).fainted && b.NeedsReplacement(1));
        CHECK(!HasFailedText(b, 0, "focuspunch"));
        CHECK(rng.Empty());
    }
    // Sonda m1le_focuspunch_vs_suckerpunch: Sucker Punch (+1) golpea antes (Mew 175 -> 117) y rompe el foco: cant
    // Focus Punch y PP intacto (32). Sucker Punch 8 -> 7.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"focuspunch", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"suckerpunch", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 117 && b.Get(0).pp[0] == 20 && b.Get(1).pp[0] == 4);
        CHECK(HasFailedText(b, 0, "focuspunch"));
        CHECK(rng.Empty());
    }
    // Dano fijo (Seismic Toss) tambien rompe el foco (fallo, sin PP).
    {
        ScriptedRng rng({0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"focuspunch", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"seismictoss", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 125 && b.Get(0).pp[0] == 20 && HasFailedText(b, 0, "focuspunch"));
        CHECK(rng.Empty());
    }
    // Focus Punch dormido: el priorityCharge emite Prepare al inicio del turno y luego duerme (sin atacar, sin PP).
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"focuspunch", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.Mutable(0).status = Status::Sleep;
        b.Mutable(0).statusCounter = 5;
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        int idxPrepare = -1, idxAsleep = -1;
        for (int i = 0; i < static_cast<int>(b.Events().size()); ++i) {
            const Event& e = b.Events()[i];
            if (e.type == EventType::Prepare && e.text == "focuspunch") idxPrepare = i;
            if (e.type == EventType::Failed && e.text == "asleep") idxAsleep = i;
        }
        CHECK(idxPrepare >= 0 && idxAsleep > idxPrepare && b.Get(0).pp[0] == 20 && b.Get(1).hp == 235);
        CHECK(rng.Empty());
    }
}

TEST(m1le_fakeout_firstimpression_matblock) {
    CcData& d = D();
    // Sonda m1le_fakeout_firstimpression: T1 Fake Out (+3) 22 (Snorlax 235 -> 213) y flinch 100% (Random(100) 99);
    // T2 First Impression falla sin tiradas (hint/firstturn, PP 16 -> 15) y Tackle golpea (Mew 175 -> 150); T3 cambio a
    // Pikachu que recibe Tackle (59); T4 Fake Out de Pikachu vuelve a funcionar (213 -> 199, flinch).
    {
        ScriptedRng rng({0, 23, 15, 99, 0, 23, 15, 0, 23, 15, 0, 23, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"fakeout", "firstimpression", "splash"}), Mon("pikachu", 50, {"fakeout", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 213 && HasFailedText(b, 1, "flinch") && b.Get(0).pp[0] == 9); // PP base 10 -> 9
        CHECK(b.Get(1).activeMoveActions == 1);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(HasFailedText(b, 0, "firstturn") && b.Get(0).pp[1] == 9 && b.Get(0).hp == 150 && b.Get(1).hp == 213);
        b.ChooseSwitch(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).speciesId == "pikachu" && b.Get(0).hp == 59 && b.Get(0).activeMoveActions == 0);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 199 && HasFailedText(b, 1, "flinch") && b.Get(0).activeMoveActions == 1);
        CHECK(rng.Empty());
    }
    // Sonda m1le_fakeout_fullpara: T2 Fake Out queda totalmente paralizado (Random(4) raw 0; activeMoveActions 1, PP 16
    // sin gastar); T3 no se paraliza (raw 1) pero ya es la 2.a accion de movimiento: falla "firstturn" y gasta PP (15).
    {
        ScriptedRng rng({0, 1});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"fakeout", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.Mutable(0).status = Status::Paralysis;
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 175 && b.Get(0).pp[0] == 10 && b.Get(0).activeMoveActions == 1); // full para: PP base 10 intacto
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(HasFailedText(b, 0, "firstturn") && b.Get(0).pp[0] == 9 && b.Get(1).hp == 235);
        CHECK(rng.Empty());
    }
    // Sonda m1le_matblock: Mat Block (Mew mas rapido) bloquea el Tackle sin tiradas (Failed "matblock" en el atacante,
    // moveThisTurnResult NOT_FAIL) y se limpia al final del turno; T2 Mat Block vuelve a fallar por firstturn y
    // Swords Dance sube +2; T3 el Tackle de Snorlax (+2) ya no se bloquea: Mew 175 -> 124.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"matblock", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "swordsdance"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        bool sawSideCond = false;
        for (const Event& e : b.Events()) if (e.type == EventType::SideCondition && e.side == 0 && e.text == "matblock" && e.value == 1) sawSideCond = true;
        CHECK(sawSideCond && HasFailedText(b, 1, "matblock") && b.Get(0).hp == 175 && b.Get(1).hp == 235);
        CHECK(b.SideLayers(0, "matblock") == 0); // dura solo el turno en que se usa
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(HasFailedText(b, 0, "firstturn") && b.Get(1).boosts[StatAtk] == 2);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 124 && b.TurnCount() == 3);
        CHECK(rng.Empty());
    }
    // Sonda m1le_matblock_notfail_tantrum: el bloqueo de Mat Block es NOT_FAIL: el Stomping Tantrum del rival al turno
    // siguiente NO dobla (Mew 175 -> 144).
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"matblock", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "stompingtantrum"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(HasFailedText(b, 1, "matblock") && b.Get(0).hp == 175);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(0).hp == 144);
        CHECK(rng.Empty());
    }
    // Sonda m1le_matblock_status_pass: Mat Block no bloquea movimientos de estado (Thunder Wave paraliza).
    {
        ScriptedRng rng({0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"matblock", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"thunderwave", "tackle"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).status == Status::Paralysis && b.Get(0).hp == 175 && !HasFailedText(b, 1, "matblock"));
        CHECK(rng.Empty());
    }
    // Sonda m1le_matblock_slow_fail: si el usuario es la ultima accion de la cola (Snorlax lento) Mat Block falla
    // (queue.willAct() false): el Tackle de Mew pega antes (235 -> 213) y al turno siguiente tampoco protege (191).
    {
        ScriptedRng rng({0, 23, 15, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("snorlax", 50, {"matblock", "splash"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(HasFailedText(b, 0, "noeffect") && b.SideLayers(0, "matblock") == 0 && b.Get(0).hp == 213);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 191);
        CHECK(rng.Empty());
    }
}



// ---------------------------------------------------------------- M1l-a: familia Protect, Endure y sustituto

static bool M1lFailed(const Battle& b, const char* text, int side = -1, const char* moveId = nullptr) {
    for (const Event& e : b.Events()) {
        if (e.type != EventType::Failed) continue;
        if (side >= 0 && e.side != side) continue;
        if (std::string(e.text) != text) continue;
        if (moveId && e.moveId != moveId) continue;
        return true;
    }
    return false;
}

static const Event* M1lVolatile(const Battle& b, int side, const char* text, int value) {
    for (const Event& e : b.Events()) {
        if (e.type == EventType::Volatile && e.side == side && e.text == text && e.value == value) return &e;
    }
    return nullptr;
}

static const Event* M1lActivate(const Battle& b, int side, const char* text, const char* moveId = nullptr) {
    for (const Event& e : b.Events()) {
        if (e.type != EventType::Activate) continue;
        if (side >= 0 && e.side != side) continue;
        if (std::string(e.text) != text) continue;
        if (moveId && e.moveId != moveId) continue;
        return &e;
    }
    return nullptr;
}

static int M1lCountText(const Battle& b, EventType type, const char* text, int side = -1) {
    int n = 0;
    for (const Event& e : b.Events()) {
        if (e.type == type && e.side == side && e.text == text) ++n;
    }
    return n;
}

TEST(m1l_protect_stall_and_blocks) {
    CcData& d = D();
    // Datos M1l: stallingMove / breaksProtect / nonGhostTarget / flags.protect / flags.bypasssub.
    CHECK(d.Move("protect").stallingMove && d.Move("detect").stallingMove && d.Move("banefulbunker").stallingMove);
    CHECK(d.Move("kingsshield").stallingMove && d.Move("spikyshield").stallingMove && d.Move("obstruct").stallingMove);
    CHECK(d.Move("burningbulwark").stallingMove && d.Move("silktrap").stallingMove && d.Move("endure").stallingMove);
    CHECK(d.Move("maxguard").stallingMove && !d.Move("substitute").stallingMove && !d.Move("tackle").stallingMove);
    CHECK(d.Move("feint").breaksProtect && d.Move("phantomforce").breaksProtect && !d.Move("tackle").breaksProtect);
    CHECK(d.Move("curse").nonGhostTarget == "self" && d.Move("tackle").nonGhostTarget.empty());
    CHECK(d.Move("tackle").protectFlag && d.Move("toxic").protectFlag && !d.Move("feint").protectFlag);
    CHECK(d.Move("defog").bypassSub && !d.Move("tackle").bypassSub);

    // Sonda m1l_protect_stall_rng (sin los shuffles de residuales de Showdown): Protect vs Tackle.
    {
        ScriptedRng rng({0, 8, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"protect", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // T1: Protect (sin tirada) bloquea Tackle sin tirada; stall 3, dur 1 tras residual
        CHECK(b.Get(0).hp == 175);
        CHECK(b.Get(0).protectKind.empty());
        CHECK(b.Get(0).stallCounter == 3 && b.Get(0).stallTurns == 1);
        CHECK(b.Get(1).lastTurnMoveFailed == false); // bloqueado = NOT_FAIL (no fallido)
        CHECK(b.Get(1).lastMoveId == "tackle" && b.Get(0).lastMoveId == "protect");
        const Event* act = M1lActivate(b, 0, "protect", "tackle");
        CHECK(act != nullptr && act->otherSide == 1);
        CHECK(M1lVolatile(b, 0, "protect", 1) != nullptr);
        CHECK(M1lVolatile(b, 0, "protect", 0) != nullptr); // fin de turno (duracion 1)
        CHECK(M1lVolatile(b, 0, "stall", 3) != nullptr);
        CHECK(rng.Remaining() == 5); // quedan las tiradas de T2 (0) y T3 (8, 0, 23, 15)
        // T2: Protect consecutivo consume Random(3) raw 0 -> exito, contador 9.
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 175 && b.Get(0).stallCounter == 9 && b.Get(0).stallTurns == 1);
        CHECK(rng.Remaining() == 4);
        // T3: Protect con Random(9) raw 8 falla; borra stall y Tackle (0,23,15) hace 25 -> Mew 150.
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(M1lFailed(b, "stall", 0, "protect"));
        CHECK(b.Get(0).stallCounter == 0 && b.Get(0).stallTurns == 0 && b.Get(0).protectKind.empty());
        CHECK(b.Get(0).hp == 150);
        CHECK(b.Get(0).lastTurnMoveFailed == true && b.Get(1).lastTurnMoveFailed == false);
        CHECK(rng.Empty());
        // T4: tras el fallo, Protect vuelve a ser 100 % (sin tirada); contador 3.
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 150 && b.Get(0).stallCounter == 3 && b.Get(0).stallTurns == 1);
        CHECK(rng.Empty());
        // T5: turno de pausa (Splash vs Splash): stall dura 2 -> 1 -> 0 y se borra.
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(0).stallTurns == 0 && b.Get(0).stallCounter == 0);
        CHECK(rng.Empty());
        // T6: Protect tras la pausa: 100 % sin tirada, contador 3 otra vez.
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(0).stallCounter == 3 && b.Get(0).stallTurns == 1);
        CHECK(rng.Empty());
    }
    // Protect vs Tackle en el mismo turno con ChooseSwitch? no: Detect comparte volatil protect y stall.
    {
        ScriptedRng rng({0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"detect", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // T1 Detect: protectKind protect, stall 3
        CHECK(b.Get(0).hp == 175 && b.Get(0).stallCounter == 3);
        CHECK(M1lVolatile(b, 0, "protect", 1) != nullptr && M1lVolatile(b, 0, "protect", 1)->moveId == "detect");
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // T2 Detect consume Random(3) raw 0 -> exito, contador 9
        CHECK(b.Get(0).hp == 175 && b.Get(0).stallCounter == 9);
        CHECK(rng.Empty());
    }
    // Tackle bloqueado por Protect no cuenta como fallido: Stomping Tantrum siguiente = 75 BP -> Mew 144.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "stompingtantrum"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"protect", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 235 && b.Get(1).hp == 175 && b.Get(0).lastTurnMoveFailed == false);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).hp == 144); // 175 - 31
        CHECK(rng.Empty());
    }
    // Protect fallido por stall SI cuenta como fallido: Snorlax Protect (T1 exito) y Protect consecutivo que falla
    // (T2, Random(3) raw 8); T3 Stomping Tantrum dobla a 150 BP -> Mew 175 - 62 = 113 (dorado Showdown).
    {
        ScriptedRng rng({8, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("snorlax", 50, {"protect", "splash", "stompingtantrum"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // T1 Protect
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // T2 Protect falla por stall (raw 8 de Random(3))
        CHECK(b.Get(0).lastTurnMoveFailed == true && b.Get(0).stallCounter == 0);
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 0);
        b.Step(); // T3 Stomping Tantrum 150 BP
        CHECK(b.Get(1).hp == 113);
        CHECK(rng.Empty());
    }
}

TEST(m1l_protect_family_contact_effects) {
    CcData& d = D();
    // Sonda m1l_protect_spiky: Spiky Shield bloquea Tackle y dana 29 (floor(235/8)) al atacante.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"spikyshield", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 175 && b.Get(1).hp == 206);
        CHECK(b.Get(0).protectKind.empty());
        CHECK(M1lVolatile(b, 0, "spikyshield", 1) != nullptr);
        const Event* dmg = nullptr;
        for (const Event& e : b.Events()) if (e.type == EventType::Damage && e.side == 1 && e.text == "spikyshield") dmg = &e;
        CHECK(dmg != nullptr && dmg->value == 29);
        CHECK(M1lActivate(b, 0, "protect", "tackle") != nullptr);
        CHECK(b.Get(1).lastTurnMoveFailed == false);
        CHECK(rng.Empty());
    }
    // Magic Guard bloquea el dano de Spiky Shield.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"spikyshield", "splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "magicguard", {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 175 && b.Get(1).hp == 235);
        bool spiky = false;
        for (const Event& e : b.Events()) if (e.type == EventType::Damage && e.text == "spikyshield") spiky = true;
        CHECK(!spiky && M1lActivate(b, 0, "protect", "tackle") != nullptr);
        CHECK(rng.Empty());
    }
    // Movimiento sin contacto: Spiky Shield bloquea pero no dana.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"spikyshield", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"watergun", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 175 && b.Get(1).hp == 235);
        CHECK(M1lActivate(b, 0, "protect", "watergun") != nullptr);
        CHECK(rng.Empty());
    }
    // Baneful Bunker: veneno al contacto (psn, residual 29 -> 206).
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"banefulbunker", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 175 && b.Get(1).status == Status::Poison && b.Get(1).hp == 206);
        CHECK(rng.Empty());
    }
    // Baneful Bunker contra Acero (inmune a veneno): falla en silencio (sin Failed).
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"banefulbunker", "splash"})},
                 std::vector<BattlePokemon>{Mon("registeel", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 175 && b.Get(1).status == Status::None && b.Get(1).hp == b.Get(1).stats[StatHp]);
        CHECK(CountEvents(b, EventType::Failed) == 0);
        CHECK(M1lActivate(b, 0, "protect", "tackle") != nullptr);
        CHECK(rng.Empty());
    }
    // King's Shield: Atk -1 al contacto; no bloquea estados (probado aparte).
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"kingsshield", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 175 && b.Get(1).hp == 235 && b.Get(1).boosts[StatAtk] == -1);
        CHECK(M1lVolatile(b, 0, "kingsshield", 1) != nullptr);
        CHECK(rng.Empty());
    }
    // Obstruct: Def -2.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"obstruct", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 175 && b.Get(1).boosts[StatDef] == -2);
        CHECK(rng.Empty());
    }
    // Silk Trap: Vel -1.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"silktrap", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 175 && b.Get(1).boosts[StatSpe] == -1);
        CHECK(rng.Empty());
    }
    // Burning Bulwark: quemadura al contacto (brn, residual 14 -> 221); no inmuniza Fuego.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"burningbulwark", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 175 && b.Get(1).status == Status::Burn && b.Get(1).hp == 221);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"burningbulwark", "splash"})},
                 std::vector<BattlePokemon>{Mon("charizard", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 175 && b.Get(1).status == Status::None && b.Get(1).hp == b.Get(1).stats[StatHp]);
        CHECK(CountEvents(b, EventType::Failed) == 0);
        CHECK(rng.Empty());
    }
}

TEST(m1l_protect_status_move_rules) {
    CcData& d = D();
    // Sonda m1l_protect_vs_status T1: Protect bloquea Toxic SIN tirada de precision.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"protect", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"toxic", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 175 && b.Get(0).status == Status::None);
        CHECK(M1lActivate(b, 0, "protect", "toxic") != nullptr);
        CHECK(b.Get(1).lastTurnMoveFailed == false);
        CHECK(rng.Empty());
    }
    // King's Shield deja pasar Toxic (estado con flags.protect): Random(100) raw 0; tox residual 10 -> 165.
    {
        ScriptedRng rng({0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"kingsshield", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"toxic", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).status == Status::BadlyPoisoned && b.Get(0).hp == 165);
        CHECK(M1lActivate(b, 0, "protect", "toxic") == nullptr);
        CHECK(rng.Empty());
    }
    // Spiky Shield bloquea Will-O-Wisp (bloquea estados) sin tirada de precision.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"spikyshield", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"willowisp", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).status == Status::None && b.Get(0).hp == 175);
        CHECK(M1lActivate(b, 0, "protect", "willowisp") != nullptr);
        CHECK(rng.Empty());
    }
    // Obstruct tampoco bloquea estados: Toxic entra (acc 0) -> Mew tox 165.
    {
        ScriptedRng rng({0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"obstruct", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"toxic", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).status == Status::BadlyPoisoned && b.Get(0).hp == 165);
        CHECK(rng.Empty());
    }
    // King's Shield SI bloquea dano (Tackle) sin consumir precision ni critico; Atk -1.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"kingsshield", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 175 && b.Get(1).boosts[StatAtk] == -1 && CountEvents(b, EventType::Crit) == 0);
        CHECK(rng.Empty());
    }
}

TEST(m1l_feint_breaks_protect_and_resets_stall) {
    CcData& d = D();
    // Sonda m1l_feint_breaks_protect: Feint (acc 0, crit 23, roll 15) rompe Protect y quita stall.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"protect", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"feint", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 156);
        CHECK(M1lActivate(b, 0, "feint", "feint") != nullptr);
        CHECK(b.Get(0).protectKind.empty() && b.Get(0).stallCounter == 0 && b.Get(0).stallTurns == 0);
        CHECK(M1lVolatile(b, 0, "protect", 0) != nullptr && M1lVolatile(b, 0, "stall", 0) != nullptr);
        CHECK(b.Get(1).lastTurnMoveFailed == false);
        CHECK(rng.Empty());
        // T2: Protect sin tirada de stall (contador 3).
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(0).stallCounter == 3);
        CHECK(rng.Empty());
    }
    // Feint contra Gengar (Fantasma): inmunidad de tipo antes de precision/rotura; Protect intacto en el turno.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("gengar", 50, {"protect", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"feint", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == b.Get(0).stats[StatHp]);
        CHECK(M1lActivate(b, 0, "feint") == nullptr);
        CHECK(M1lFailed(b, "typeimmune", 1, "feint"));
        CHECK(b.Get(0).stallCounter == 3); // el Protect de Gengar si se aplico
        CHECK(b.Get(1).lastTurnMoveFailed == true);
        CHECK(rng.Empty());
    }
    // Feint contra King's Shield: rompe el escudo y el atacante NO recibe Atk -1.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"kingsshield", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"feint", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 156 && b.Get(1).boosts[StatAtk] == 0);
        CHECK(M1lActivate(b, 0, "feint", "feint") != nullptr);
        CHECK(rng.Empty());
    }
}

TEST(m1l_substitute_cost_and_blocks) {
    CcData& d = D();
    // Sonda m1l_sub_cost: Snorlax 235 -> 177 con sustituto de 58 PS; sin RNG.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("snorlax", 50, {"substitute", "splash"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 177 && b.Get(0).subHp == 58 && b.SubstituteHp(0) == 58 && b.SubstituteHp(1) == -1);
        CHECK(b.Get(0).lastTurnMoveFailed == false);
        const Event* v = M1lVolatile(b, 0, "substitute", 58);
        CHECK(v != nullptr && v->moveId == "substitute");
        CHECK(M1lCountText(b, EventType::Damage, "substitute", 0) == 1);
        CHECK(rng.Empty());
        // T2: segundo Substitute falla (text "substitute"), cuenta como fallido.
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 177 && b.Get(0).subHp == 58);
        CHECK(M1lFailed(b, "substitute", 0, "substitute"));
        CHECK(b.Get(0).lastTurnMoveFailed == true);
        CHECK(rng.Empty());
    }
    // PS <= maxPS/4 falla [weak]; con 59 PS funciona y deja 1 PS (Snorlax 235).
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("snorlax", 50, {"substitute", "splash"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"splash"})}, rng);
        b.Start();
        b.Mutable(0).hp = 58;
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 58 && b.Get(0).subHp == -1);
        CHECK(M1lFailed(b, "weak", 0, "substitute"));
        CHECK(b.Get(0).lastTurnMoveFailed == true);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("snorlax", 50, {"substitute", "splash"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"splash"})}, rng);
        b.Start();
        b.Mutable(0).hp = 59;
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 1 && b.Get(0).subHp == 58);
        CHECK(b.Get(0).lastTurnMoveFailed == false);
        CHECK(rng.Empty());
    }
    // maxPS === 1 (Shedinja): falla [weak].
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("shedinja", 50, {"substitute", "splash"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"splash"})}, rng);
        b.Start();
        b.Mutable(0).stats[StatHp] = 1;
        b.Mutable(0).hp = 1;
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 1 && b.Get(0).subHp == -1);
        CHECK(M1lFailed(b, "weak", 0, "substitute"));
        CHECK(rng.Empty());
    }
    // Sonda m1l_sub_psychic: Psychic vs sub consume acc/crit/roll/secundario; sub 58 -> 10; sin bajar SpD.
    {
        ScriptedRng rng({0, 23, 15, 0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"splash", "psychic"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"substitute", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 177 && b.Get(1).subHp == 58);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).hp == 177 && b.Get(1).subHp == 10);
        CHECK(b.Get(1).boosts[StatSpd] == 0);
        const Event* act = M1lActivate(b, 1, "substitute", "psychic");
        CHECK(act != nullptr && act->value == 48 && act->otherSide == 0);
        CHECK(M1lCountText(b, EventType::Damage, "psychic", 1) == 0);
        CHECK(b.Get(0).lastTurnMoveFailed == false);
        CHECK(rng.Empty());
    }
    // Thunder Wave vs sub: consume precision (0), -fail, sin estado; moveThisTurnResult sigue siendo exito
    // (verificado en Showdown 0.11.11: lastMoveLastTurnResult=true).
    {
        ScriptedRng rng({0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"splash", "thunderwave"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"substitute", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).status == Status::None && b.Get(1).subHp == 58 && b.Get(1).hp == 177);
        CHECK(M1lFailed(b, "substitute", 0, "thunderwave"));
        CHECK(b.Get(0).lastTurnMoveFailed == false);
        CHECK(rng.Empty());
    }
    // Flame Charge vs sub: sub 58 -> 30 y Mew sube Vel +1 a traves del sub (self del secundario).
    {
        ScriptedRng rng({0, 23, 15, 0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"splash", "flamecharge"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"substitute", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).subHp == 30 && b.Get(1).hp == 177);
        CHECK(b.Get(0).boosts[StatSpe] == 1);
        CHECK(M1lActivate(b, 1, "substitute", "flamecharge") != nullptr &&
              M1lActivate(b, 1, "substitute", "flamecharge")->value == 28);
        CHECK(rng.Empty());
    }
    // Close Combat vs sub: lo rompe y aplica self.boosts (Def -1, SpD -1) con su Random(100).
    {
        ScriptedRng rng({0, 23, 15, 0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"splash", "closecombat"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"substitute", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).subHp == -1 && b.Get(1).hp == 177);
        CHECK(b.Get(0).boosts[StatDef] == -1 && b.Get(0).boosts[StatSpd] == -1);
        CHECK(M1lVolatile(b, 1, "substitute", 0) != nullptr);
        CHECK(rng.Empty());
    }
    // Movimientos propios no los bloquea el sustituto: Swords Dance sube Atk +2.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"substitute", "swordsdance"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).boosts[StatAtk] == 2 && b.Get(0).subHp == 43 && b.Get(0).hp == 132);
        CHECK(rng.Empty());
    }
}

TEST(m1l_substitute_multihit_and_bypass) {
    CcData& d = D();
    // Sonda m1l_sub_bulletseed: 2 golpes de 14 al sub (58 -> 44 -> 30), dos activaciones, sin dano real.
    {
        ScriptedRng rng({0, 0, 23, 15, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"splash", "bulletseed"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"substitute", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).hp == 177 && b.Get(1).subHp == 30);
        CHECK(M1lActivate(b, 1, "substitute", "bulletseed") != nullptr &&
              M1lActivate(b, 1, "substitute", "bulletseed")->value == 14);
        CHECK(M1lCountText(b, EventType::Activate, "substitute", 1) == 2);
        CHECK(b.Get(0).lastTurnMoveFailed == false);
        CHECK(rng.Empty());
    }
    // 5 golpes con critico y roll 0 (25): 2 activaciones (58->33->8), el 3er golpe rompe el sub y el 4o/5o
    // golpean a Snorlax (177 -> 152 -> 127).
    {
        ScriptedRng rng({0, 17, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"splash", "bulletseed"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"substitute", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).subHp == -1 && b.Get(1).hp == 127);
        CHECK(M1lCountText(b, EventType::Activate, "substitute", 1) == 2);
        CHECK(M1lVolatile(b, 1, "substitute", 0) != nullptr);
        CHECK(CountEvents(b, EventType::Crit) == 5);
        CHECK(M1lCountText(b, EventType::Damage, "", 1) == 2);
        CHECK(rng.Empty());
    }
    // Hyper Voice (flags.bypasssub): atraviesa el sustituto y dana a Snorlax 177 -> 145 (32); sub intacto.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"splash", "hypervoice"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"substitute", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).hp == 145 && b.Get(1).subHp == 58);
        CHECK(M1lCountText(b, EventType::Activate, "substitute", 1) == 0);
        CHECK(rng.Empty());
    }
    // Retroceso con el dano capeado por el sub: Double-Edge rompe el sub de 58 y Mew pierde round(58*33/100)=19.
    {
        ScriptedRng rng({0, 23, 0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"splash", "doubleedge"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"substitute", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).subHp == -1 && b.Get(1).hp == 177);
        CHECK(b.Get(0).hp == 156);
        const Event* rc = b.FindEvent(EventType::Recoil);
        CHECK(rc != nullptr && rc->value == 19 && rc->moveId == "doubleedge");
        CHECK(rng.Empty());
    }
    // Drenaje con el dano capeado y redondeo ceil: Draining Kiss 19 -> sub 58->39; cura ceil(19*3/4)=15 (100->115).
    {
        ScriptedRng rng({0, 23, 10});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"splash", "drainingkiss"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"substitute", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.Mutable(0).hp = 100;
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).subHp == 39);
        CHECK(b.Get(0).hp == 115);
        const Event* dr = b.FindEvent(EventType::Drain);
        CHECK(dr != nullptr && dr->value == 15);
        CHECK(rng.Empty());
    }
    // Drenaje con sub casi roto: sub 5, Giga Drain 27 -> dana 5, rompe y cura ceil(5/2)=3 (100 -> 103).
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"splash", "gigadrain"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"substitute", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.Mutable(0).hp = 100;
        b.Mutable(1).subHp = 5;
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).subHp == -1 && b.Get(1).hp == 177);
        CHECK(b.Get(0).hp == 103);
        const Event* dr = b.FindEvent(EventType::Drain);
        CHECK(dr != nullptr && dr->value == 3);
        CHECK(rng.Empty());
    }
}

TEST(m1l_substitute_defog_rapidspin_and_switch) {
    CcData& d = D();
    // Sonda m1l_defog_vs_sub: Defog (bypasssub) limpia Spikes de p2 sin bajar evasion; al repetir falla.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"spikes", "defog", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"substitute", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.SideLayers(1, "spikes") == 1 && b.Get(1).subHp == 58 && b.Get(1).hp == 177);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.SideLayers(1, "spikes") == 0);
        CHECK(b.Get(1).boosts[StatEvasion] == 0 && b.Get(1).subHp == 58);
        CHECK(b.Get(0).lastTurnMoveFailed == false);
        CHECK(rng.Empty());
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(M1lFailed(b, "noeffect", 0, "defog"));
        CHECK(b.Get(0).lastTurnMoveFailed == true);
        CHECK(b.Get(1).boosts[StatEvasion] == 0);
        CHECK(rng.Empty());
    }
    // Sonda m1l_sub_rapidspin_seed: Rapid Spin contra sub sube Vel +1, quita Leech Seed y Spikes del usuario.
    {
        ScriptedRng rng({0, 23, 15, 0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"substitute", "rapidspin", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"spikes", "substitute", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // T1 Mew Sub (132, 43) y Snorlax Spikes en el lado de Mew
        CHECK(b.Get(0).hp == 132 && b.Get(0).subHp == 43 && b.SideLayers(0, "spikes") == 1);
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 1);
        b.Step(); // T2 Snorlax Sub (177, 58)
        CHECK(b.Get(1).subHp == 58 && b.Get(1).hp == 177);
        // M1l-b: Leech Seed y partiallytrapped ya son funcionales; se fijan aqui (no antes del residual de T2) para
        // que el drenaje de Leech Seed no cure a Snorlax antes de los dorados de este bloque de M1l-a.
        b.Mutable(0).leechSeed = true;
        b.Mutable(0).partialTrapTurns = 2;
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 2);
        b.Step(); // T3 Rapid Spin vs sub
        CHECK(b.Get(1).subHp == 30 && b.Get(1).hp == 177);
        CHECK(b.Get(0).boosts[StatSpe] == 1 && b.Get(0).subHp == 43);
        CHECK(b.Get(0).leechSeed == false && b.Get(0).partialTrapTurns == 0 && b.SideLayers(0, "spikes") == 0);
        CHECK(M1lActivate(b, 1, "substitute", "rapidspin") != nullptr);
        CHECK(rng.Empty());
    }
    // Rapid Spin con golpe real: quita Leech Seed del usuario (placeholder M1l-b) y limpia trampas; 28 a Snorlax.
    {
        ScriptedRng rng({0, 23, 15, 0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"rapidspin", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.Mutable(0).leechSeed = true;
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 207 && b.Get(0).boosts[StatSpe] == 1);
        CHECK(b.Get(0).leechSeed == false);
        CHECK(rng.Empty());
    }
    // Sustituto: coste no dispara Sitrus en el acto; el Update de fin de turno si (118 -> 60 -> 118).
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "sitrusberry", {"substitute", "splash"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"splash"})}, rng);
        b.Start();
        b.Mutable(0).hp = 118;
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 118 && b.Get(0).subHp == 58 && b.Get(0).itemId.empty());
        const Event* h = b.FindEvent(EventType::Heal);
        CHECK(h != nullptr && h->text == "sitrusberry" && h->value == 58);
        CHECK(rng.Empty());
    }
    // Banda Focus intacta al romper el sub; luego un golpe letal a PS lleno la consume (Snorlax 1 PS).
    {
        ScriptedRng rng({0, 23, 15, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"tackle", "doubleedge", "splash"})},
                 std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "focussash", {"substitute", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 0);
        b.Step(); // T1 Snorlax Sub (177, 58)
        b.Mutable(1).hp = 235; // curado a tope con el sub activo (p. ej. Recover)
        b.Mutable(0).boosts[StatAtk] = 6;
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step(); // T2 Tackle +6 rompe el sub: Sash sigue
        CHECK(b.Get(1).subHp == -1 && b.Get(1).hp == 235 && b.Get(1).itemId == "focussash");
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step(); // T3 Double-Edge +6 letal: Sash -> 1 PS, Mew retroceso 77 (98)
        CHECK(b.Get(1).hp == 1 && b.Get(1).itemId.empty());
        CHECK(b.Get(0).hp == 98);
        CHECK(rng.Empty());
    }
    // Al cambiar se pierde el sustituto (y protect/stall/lastMoveId) sin eventos; el entrante entra limpio.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("snorlax", 50, {"substitute", "splash"}), Mon("blastoise", 50, {"splash"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).subHp == 58 && b.Get(0).hp == 177);
        b.Mutable(0).protectKind = "kingsshield";
        b.Mutable(0).stallTurns = 2;
        b.Mutable(0).stallCounter = 9;
        b.Mutable(0).leechSeed = true;
        b.Mutable(0).partialTrapTurns = 3;
        b.ChooseSwitch(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).speciesId == "blastoise" && b.Get(0).subHp == -1 && b.Get(0).protectKind.empty());
        CHECK(b.Get(0).stallTurns == 0 && b.Get(0).stallCounter == 0 && b.Get(0).lastMoveId.empty());
        const BattlePokemon& out = b.TeamMember(0, 0);
        CHECK(out.speciesId == "snorlax" && out.subHp == -1 && out.protectKind.empty() && out.stallTurns == 0);
        CHECK(out.stallCounter == 0 && out.lastMoveId.empty() && out.leechSeed == false && out.partialTrapTurns == 0);
        CHECK(rng.Empty());
    }
    // Dano indirecto atraviesa el sustituto (quemadura residual); el sub sigue a 58.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("snorlax", 50, {"substitute", "splash"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"splash"})}, rng);
        b.Start();
        b.Mutable(0).status = Status::Burn;
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 163 && b.Get(0).subHp == 58); // 235-58=177; residual de quemadura 14 -> 163
        CHECK(rng.Empty());
    }
}

TEST(m1l_endure_and_stall_shared) {
    CcData& d = D();
    // Sonda m1l_endure_low_level: Mew L5 (26 PS) Endure vs Tackle (roll 0) sobrevive con 1 PS.
    {
        ScriptedRng rng({0, 23, 0, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 5, {"endure", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        CHECK(b.Get(0).stats[StatHp] == 26);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 1 && b.Get(0).protectKind.empty());
        CHECK(b.Get(0).stallCounter == 3 && b.Get(0).stallTurns == 1);
        const Event* act = M1lActivate(b, 0, "endure", "tackle");
        CHECK(act != nullptr && act->otherSide == 1);
        CHECK(M1lVolatile(b, 0, "endure", 1) != nullptr);
        CHECK(rng.Remaining() == 3); // quedan las tiradas de T2 (0, 23, 15)
        // T2: sin Endure (Splash) Tackle lo debilita.
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).fainted && b.Get(0).hp == 0 && b.Winner() == 1);
        CHECK(rng.Empty());
    }
    // Endure vs multi-golpe: Bullet Seed 2 golpes letales: activa Endure en ambos y queda a 1 PS.
    {
        ScriptedRng rng({0, 0, 23, 15, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 5, {"endure", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"bulletseed", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 1);
        CHECK(M1lCountText(b, EventType::Activate, "endure", 0) == 2);
        CHECK(rng.Empty());
    }
    // Endure tiene prioridad sobre Banda Focus: a PS lleno con Endure + Sash, Endure salva y la Sash no se gasta.
    {
        ScriptedRng rng({0, 23, 0});
        Battle b(d, std::vector<BattlePokemon>{MonIt("mew", 5, "", "focussash", {"endure", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 1 && b.Get(0).itemId == "focussash");
        CHECK(M1lActivate(b, 0, "endure", "tackle") != nullptr);
        CHECK(rng.Empty());
    }
    // Endure y Protect comparten stall: T1 Protect (counter 3); T2 Endure consume Random(3) raw 0 -> counter 9;
    // T3 Endure consume Random(9) raw 8 -> falla y borra stall.
    {
        ScriptedRng rng({0, 8, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"protect", "endure", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(0).stallCounter == 3);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(0).stallCounter == 9 && b.Get(0).hp == 175);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(M1lFailed(b, "stall", 0, "endure"));
        CHECK(b.Get(0).stallCounter == 0 && b.Get(0).hp == 150);
        CHECK(b.Get(0).lastTurnMoveFailed == true);
        CHECK(rng.Empty());
    }
}

// Regresiones de la revision fresca M1g2 (habilidades L1)
TEST(m1g2_review_regressions) {
    CcData& d = D();
    // Adrenaline Orb con habilidades que borran boost.atk de Intimidate (Inner Focus/Own Tempo/Oblivious/Scrappy):
    // Showdown deja boost.atk undefined (!== 0) -> consume el objeto y sube Velocidad +1; Atk no baja.
    for (const char* ab : {"innerfocus", "owntempo", "oblivious", "scrappy"}) {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonIt("snorlax", 50, ab, "adrenalineorb", {"splash"})},
                 std::vector<BattlePokemon>{MonAb("arcanine", 50, "intimidate", {"splash"})}, rng);
        b.Start();
        CHECK(b.Get(0).boosts[StatAtk] == 0);
        CHECK(b.Get(0).boosts[StatSpe] == 1);
        CHECK(b.Get(0).itemId.empty());
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(rng.Empty());
    }
    // A Atk -6 el boost queda en 0 antes de TryBoost: la habilidad no borra la clave y el objeto no se activa.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonIt("snorlax", 50, "innerfocus", "adrenalineorb", {"splash"})},
                 std::vector<BattlePokemon>{Mon("pikachu", 50, {"splash"}), MonAb("arcanine", 50, "intimidate", {"splash"})}, rng);
        b.Start();
        b.Mutable(0).boosts[StatAtk] = -6;
        b.ChooseMove(0, 0);
        b.ChooseSwitch(1, 1);
        b.Step();
        CHECK(b.Get(0).boosts[StatAtk] == -6);
        CHECK(b.Get(0).boosts[StatSpe] == 0);
        CHECK(b.Get(0).itemId == "adrenalineorb");
        CHECK(rng.Empty());
    }
    // Solar Power usa el clima efectivo del portador: con Utility Umbrella no hay sol (ni x1.5 al dano ni residual
    // de 1/8). Sin paraguas: Snorlax 164 y Mew 154 (residual 21); con paraguas: Snorlax 187 y Mew 175.
    {
        ScriptedRng rngU({0, 1, 15, 99});
        Battle bu(d, std::vector<BattlePokemon>{MonIt("mew", 50, "solarpower", "utilityumbrella", {"flamethrower"})},
                  std::vector<BattlePokemon>{MonAb("snorlax", 50, "drought", {"splash"})}, rngU);
        bu.Start();
        bu.ChooseMove(0, 0);
        bu.ChooseMove(1, 0);
        bu.Step();
        CHECK(bu.Get(1).hp == 187);
        CHECK(bu.Get(0).hp == 175);
        CHECK(rngU.Empty());
        ScriptedRng rngN({0, 1, 15, 99});
        Battle bn(d, std::vector<BattlePokemon>{MonAb("mew", 50, "solarpower", {"flamethrower"})},
                  std::vector<BattlePokemon>{MonAb("snorlax", 50, "drought", {"splash"})}, rngN);
        bn.Start();
        bn.ChooseMove(0, 0);
        bn.ChooseMove(1, 0);
        bn.Step();
        CHECK(bn.Get(1).hp == 164);
        CHECK(bn.Get(0).hp == 154);
        CHECK(rngN.Empty());
    }
    // Freeze-Dry (onEffectiveness: Agua debil x2): Tinted Lens no aplica (2x -> 102), Neuroforce x1.25 (89),
    // sin habilidad 102; vs Swampert (Agua/Tierra) 4x -> 59.
    {
        auto fdHp = [&](const char* ability, const char* species, ScriptedRng& rng) {
            Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, ability, {"freezedry"})},
                     std::vector<BattlePokemon>{MonAb(species, 50, "runaway", {"splash"})}, rng);
            b.Start();
            b.ChooseMove(0, 0);
            b.ChooseMove(1, 0);
            b.Step();
            return b.Get(1).hp;
        };
        ScriptedRng r1({0, 1, 15, 99});
        CHECK(fdHp("tintedlens", "blastoise", r1) == 102);
        CHECK(r1.Empty());
        ScriptedRng r2({0, 1, 15, 99});
        CHECK(fdHp("neuroforce", "blastoise", r2) == 89);
        CHECK(r2.Empty());
        ScriptedRng r3({0, 1, 15, 99});
        CHECK(fdHp("runaway", "blastoise", r3) == 102);
        CHECK(r3.Empty());
        ScriptedRng r4({0, 1, 15, 99});
        CHECK(fdHp("runaway", "swampert", r4) == 59);
        CHECK(r4.Empty());
    }
    // Flying Press (onEffectiveness: Lucha + Volador por tipo): Aggron (Acero/Roca) neutro -> 122 (con Tinted Lens
    // tampoco cambia); Tyranitar (Roca/Siniestro) 2x -> 105; Gengar inmune (135).
    {
        auto fpHp = [&](const char* ability, const char* species, ScriptedRng& rng) {
            Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, ability, {"flyingpress"})},
                     std::vector<BattlePokemon>{MonAb(species, 50, "runaway", {"splash"})}, rng);
            b.Start();
            b.ChooseMove(0, 0);
            b.ChooseMove(1, 0);
            b.Step();
            return b.Get(1).hp;
        };
        ScriptedRng r1({0, 1, 15});
        CHECK(fpHp("runaway", "aggron", r1) == 122);
        CHECK(r1.Empty());
        ScriptedRng r2({0, 1, 15});
        CHECK(fpHp("tintedlens", "aggron", r2) == 122);
        CHECK(r2.Empty());
        ScriptedRng r3({0, 1, 15});
        CHECK(fpHp("runaway", "tyranitar", r3) == 105);
        CHECK(r3.Empty());
        ScriptedRng r4({}); // inmune antes de la tirada de precision: no consume RNG
        CHECK(fpHp("runaway", "gengar", r4) == 135);
        CHECK(r4.Empty());
    }
}

// Regresiones de la revision fresca de objetos M1h2-M1h5
TEST(items_review_regressions) {
    CcData& d = D();
    // Hydration usa el clima efectivo: con Utility Umbrella en lluvia no cura la quemadura; sin paraguas si.
    {
        ScriptedRng rng({0});
        Battle b(d, std::vector<BattlePokemon>{MonIt("blastoise", 50, "hydration", "utilityumbrella", {"splash"})},
                 std::vector<BattlePokemon>{MonAb("pelipper", 50, "drizzle", {"willowisp", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).status == Status::Burn);
        CHECK(rng.Empty());
        ScriptedRng rngN({0});
        Battle bn(d, std::vector<BattlePokemon>{MonAb("blastoise", 50, "hydration", {"splash"})},
                  std::vector<BattlePokemon>{MonAb("pelipper", 50, "drizzle", {"willowisp", "splash"})}, rngN);
        bn.Start();
        bn.ChooseMove(0, 0);
        bn.ChooseMove(1, 0);
        bn.Step();
        CHECK(bn.Get(0).status == Status::None);
        CHECK(rngN.Empty());
    }
    // Micle Berry no se consume con movimientos de lado (Stealth Rock, foeSide): sigue activo para el Thunder
    // siguiente (70 x 1.2 = 84; raw 83 acierta: Mew 175 -> 145).
    {
        ScriptedRng rng({0, 0, 0, 0, 83, 1, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"seismictoss", "splash"})},
                 std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "micleberry", {"splash", "stealthrock", "thunder"})}, rng);
        b.Start();
        for (int t = 0; t < 4; ++t) { b.ChooseMove(0, 0); b.ChooseMove(1, 0); b.Step(); }
        CHECK(b.Get(1).hp == 35 && b.Get(1).itemId.empty() && b.Get(1).micleBerry);
        b.ChooseMove(0, 1); // Mew Splash
        b.ChooseMove(1, 1); // Snorlax Stealth Rock (foeSide): no pasa por hitStepAccuracy
        b.Step();
        CHECK(b.Get(1).micleBerry);
        CHECK(b.Get(0).hp == 175);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 2); // Thunder
        b.Step();
        CHECK(b.Get(0).hp == 145 && !b.Get(1).micleBerry);
        CHECK(rng.Empty());
    }
    // Mascaras de Ogerpon: las formas -Tera existentes en species.json tambien reciben x1.2 (Tackle 30 vs 25).
    {
        auto tackleHp = [&](const char* species, const char* item, ScriptedRng& rng) {
            Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 50, "runaway", {"splash"})},
                     std::vector<BattlePokemon>{MonIt(species, 50, "runaway", item, {"tackle"})}, rng);
            b.Start();
            b.ChooseMove(0, 0);
            b.ChooseMove(1, 0);
            b.Step();
            return b.Get(0).hp;
        };
        ScriptedRng r1({0, 1, 15});
        CHECK(tackleHp("ogerponwellspringtera", "wellspringmask", r1) == 205);
        CHECK(r1.Empty());
        ScriptedRng r2({0, 1, 15});
        CHECK(tackleHp("ogerponhearthflametera", "hearthflamemask", r2) == 205);
        CHECK(r2.Empty());
        ScriptedRng r3({0, 1, 15});
        CHECK(tackleHp("ogerponcornerstonetera", "cornerstonemask", r3) == 205);
        CHECK(r3.Empty());
        ScriptedRng r4({0, 1, 15});
        CHECK(tackleHp("ogerponwellspringtera", "", r4) == 210);
        CHECK(r4.Empty());
    }
}

// Regresiones de la revision fresca M1l-a (Protect/Sustituto/stall)
TEST(m1la_review_regressions) {
    CcData& d = D();
    // 1) Baya de resistencia contra sustituto: no reduce ni se consume (Chilan; Tackle 22 al sub 58 -> 36).
    {
        ScriptedRng rng({0, 1, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"splash", "tackle"})},
                 std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "chilanberry", {"substitute", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).subHp == 58);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).subHp == 36 && b.Get(1).itemId == "chilanberry");
        CHECK(rng.Empty());
    }
    // 2) Efectos de contacto de escudos con contacto efectivo (Protective Pads / Punching Glove).
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonIt("mew", 50, "", "protectivepads", {"tackle"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"kingsshield"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).boosts[StatAtk] == 0 && b.Get(1).hp == 235);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonIt("mew", 50, "", "protectivepads", {"tackle"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"spikyshield"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 175);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonIt("mew", 50, "", "protectivepads", {"tackle"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"banefulbunker"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).status == Status::None);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonIt("mew", 50, "", "punchingglove", {"icepunch"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"burningbulwark"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).status == Status::None);
        CHECK(rng.Empty());
        ScriptedRng rng2({});
        Battle b2(d, std::vector<BattlePokemon>{MonIt("mew", 50, "", "punchingglove", {"tackle"})},
                  std::vector<BattlePokemon>{Mon("snorlax", 50, {"kingsshield"})}, rng2);
        b2.Start();
        b2.ChooseMove(0, 0);
        b2.ChooseMove(1, 0);
        b2.Step();
        CHECK(b2.Get(0).boosts[StatAtk] == -1); // Tackle no es puno: el guante no borra el contacto
        CHECK(rng2.Empty());
    }
    // 3) Intimidate y Supersweet Syrup no atraviesan el sustituto (inmune; sin Adrenaline Orb/AfterBoost).
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonIt("mew", 50, "", "adrenalineorb", {"substitute", "splash"})},
                 std::vector<BattlePokemon>{Mon("pikachu", 50, {"splash"}), MonAb("snorlax", 50, "intimidate", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).subHp >= 0);
        b.ChooseMove(0, 1);
        b.ChooseSwitch(1, 1);
        b.Step();
        CHECK(b.Get(0).boosts[StatAtk] == 0 && b.Get(0).boosts[StatSpe] == 0 && b.Get(0).itemId == "adrenalineorb");
        CHECK(rng.Empty());
        ScriptedRng rng2({});
        Battle b2(d, std::vector<BattlePokemon>{Mon("mew", 50, {"substitute", "splash"})},
                  std::vector<BattlePokemon>{Mon("pikachu", 50, {"splash"}), MonAb("snorlax", 50, "supersweetsyrup", {"splash"})}, rng2);
        b2.Start();
        b2.ChooseMove(0, 0);
        b2.ChooseMove(1, 0);
        b2.Step();
        CHECK(b2.Get(0).subHp >= 0);
        b2.ChooseMove(0, 1);
        b2.ChooseSwitch(1, 1);
        b2.Step();
        CHECK(b2.Get(0).boosts[StatEvasion] == 0);
        CHECK(rng2.Empty());
    }
    // 4) Metronome (objeto) no cuenta como exito un movimiento bloqueado por escudo (NOT_FAIL reinicia contador).
    {
        ScriptedRng rng({0, 1, 15});
        Battle b(d, std::vector<BattlePokemon>{MonIt("mew", 50, "", "metronome", {"tackle"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"protect", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // T1: Protect bloquea Tackle (NOT_FAIL, sin RNG)
        CHECK(b.Get(1).hp == 235);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step(); // T2: Tackle real sin acumular Metronome (22: Snorlax 213)
        CHECK(b.Get(1).hp == 213);
        CHECK(b.Get(0).metronomeCount == 0);
        CHECK(rng.Empty());
    }
    // 5) onAfterSubDamage: Globo Helio se pincha al absorber el sub; Steel Roller limpia el terreno al golpear sub.
    {
        ScriptedRng rng({0, 1, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"splash", "tackle"})},
                 std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "airballoon", {"substitute", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).subHp == 36 && b.Get(1).itemId.empty());
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({0, 1, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"electricterrain", "steelroller"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"substitute", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.CurrentTerrain() == Terrain::Electric);
        CHECK(b.Get(1).subHp >= 0);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.CurrentTerrain() == Terrain::None);
        CHECK(rng.Empty());
    }
    // 6) Dano fijo contra sustituto consume King's Rock/Razor Fang (Random(100) del flinch) igual que Showdown.
    {
        ScriptedRng rng({0, 0});
        Battle b(d, std::vector<BattlePokemon>{MonIt("mew", 50, "", "kingsrock", {"splash", "seismictoss"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"substitute", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).subHp == 8); // 58 - 50
        CHECK(rng.Empty());
    }
    // 7) [notarget]: Showdown registra lastMove aunque el objetivo ya haya caido (base de Encore/Disable/Torment).
    {
        ScriptedRng rng({0, 1, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("shedinja", 50, {"tackle"}), Mon("mew", 50, {"splash"})},
                 std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "rockyhelmet", {"tackle"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).fainted); // Shedinja cae por Casco Dentado
        CHECK(b.Get(1).lastMoveId == "tackle");
        CHECK(b.Get(1).pp[0] == 34); // Tackle 35 -> 34 (gasta PP en [notarget])
        CHECK(rng.Empty());
    }
}

// ================================================================ M1k
// Mega/Primal/Ultra, Teracristalizacion (incl. Stellar), Z-movimientos y Dynamax/Gigantamax.

static BattlePokemon MK(const char* species, const char* ability, const char* item, std::vector<std::string> moves,
                        std::array<int, 6> ev = {0, 0, 0, 0, 0, 0}, const char* tera = "") {
    BattlePokemon p = Mon(species, 50, std::move(moves));
    if (ability) p.abilityId = ability;
    if (item) p.itemId = item;
    p.ev = ev;
    if (tera) p.teraType = tera;
    return p;
}

static int CountEventsM1k(const Battle& b, EventType t) {
    int n = 0;
    for (const Event& e : b.Events()) {
        if (e.type == t) ++n;
    }
    return n;
}

static std::vector<std::string> MoveUsedIdsM1k(const Battle& b) {
    std::vector<std::string> out;
    for (const Event& e : b.Events()) {
        if (e.type == EventType::MoveUsed) out.push_back(e.moveId);
    }
    return out;
}

static bool HasEventTextM1k(const Battle& b, EventType t, const std::string& text) {
    for (const Event& e : b.Events()) {
        if (e.type == t && e.text == text) return true;
    }
    return false;
}

TEST(m1k_data_validation) {
    CcData& d = D();
    int megas = 0, primals = 0, gmax = 0, cannotDyn = 0, battleOnly = 0, reqItem = 0, reqMove = 0, changesFrom = 0;
    for (const auto& kv : d.species) {
        const SpeciesData& s = kv.second;
        if (s.isMega) ++megas;
        if (s.isPrimal) ++primals;
        if (!s.canGigantamax.empty()) ++gmax;
        if (s.cannotDynamax) ++cannotDyn;
        if (!s.battleOnly.empty()) ++battleOnly;
        if (!s.requiredItem.empty()) ++reqItem;
        if (!s.requiredMove.empty()) ++reqMove;
        if (!s.changesFrom.empty()) ++changesFrom;
        CHECK(!s.baseSpeciesId.empty());
    }
    CHECK(megas == 97);
    CHECK(primals == 2);
    CHECK(gmax == 41);
    CHECK(cannotDyn == 6);
    CHECK(battleOnly == 129);
    CHECK(reqItem == 131);
    CHECK(reqMove == 3);
    CHECK(changesFrom == 235);
    const SpeciesData& zardMega = d.Species("charizardmegax");
    CHECK(zardMega.isMega && zardMega.baseSpeciesId == "charizard" && zardMega.types.size() == 2);
    CHECK(zardMega.abilityIds.at("0") == "toughclaws");
    const SpeciesData& gprimal = d.Species("groudonprimal");
    CHECK(gprimal.isPrimal && gprimal.changesFrom == "groudon" && gprimal.requiredItem == "redorb");
    CHECK(gprimal.abilityIds.at("0") == "desolateland");
    const SpeciesData& kprimal = d.Species("kyogreprimal");
    CHECK(kprimal.isPrimal && kprimal.abilityIds.at("0") == "primordialsea");
    const SpeciesData& rayMega = d.Species("rayquazamega");
    CHECK(rayMega.isMega && rayMega.requiredMove == "dragonascent");
    CHECK(d.Species("charizard").canGigantamax == "gmaxwildfire");
    CHECK(d.Species("zacian").cannotDynamax && d.Species("eternatus").cannotDynamax);
    CHECK(d.Species("terapagosterastal").battleOnly.size() == 1 && d.Species("terapagosterastal").battleOnly[0] == "terapagos");

    int megaItems = 0, primalOrbs = 0, zItems = 0, zGeneric = 0, zSpecific = 0, itemUserItems = 0;
    for (const auto& kv : d.items) {
        const ItemData& it = kv.second;
        if (!it.megaStone.empty()) ++megaItems;
        if (it.isPrimalOrb) ++primalOrbs;
        if (it.hasZMove) {
            ++zItems;
            if (it.zMoveGeneric) ++zGeneric;
            if (!it.zMoveId.empty()) ++zSpecific;
        }
        if (!it.itemUser.empty()) ++itemUserItems;
    }
    CHECK(megaItems == 92);
    CHECK(primalOrbs == 2);
    CHECK(zItems == 35);
    CHECK(zGeneric == 18);
    CHECK(zSpecific == 17);
    CHECK(itemUserItems == 153);
    CHECK(d.items.at("charizarditex").megaStone.at("charizard") == "charizardmegax");
    CHECK(d.items.at("redorb").isPrimalOrb && d.items.at("redorb").megaStone.empty());
    CHECK(d.items.at("normaliumz").hasZMove && d.items.at("normaliumz").zMoveGeneric && d.items.at("normaliumz").zMoveType == "normal");
    const ItemData& snorlium = d.items.at("snorliumz");
    CHECK(!snorlium.zMoveGeneric && snorlium.zMoveId == "pulverizingpancake" && snorlium.zMoveFromId == "gigaimpact");
    CHECK(snorlium.itemUser.size() == 1 && snorlium.itemUser[0] == "Snorlax");
    CHECK(snorlium.itemUserIds.size() == 1 && snorlium.itemUserIds[0] == "snorlax");
    const ItemData& ultranec = d.items.at("ultranecroziumz");
    CHECK(ultranec.zMoveId == "lightthatburnsthesky" && ultranec.zMoveFromId == "photongeyser");
    CHECK(ultranec.itemUser.size() == 1 && ultranec.itemUser[0] == "Necrozma-Ultra");
    CHECK(ultranec.itemUserIds.size() == 1 && ultranec.itemUserIds[0] == "necrozmaultra");

    int maxMovePowerMoves = 0, zMoveMoves = 0, isZMoves = 0, isMaxMoves = 0;
    for (const auto& kv : d.moves) {
        const MoveData& m = kv.second;
        if (m.maxMovePower > 0) ++maxMovePowerMoves;
        if (m.hasZMove) ++zMoveMoves;
        if (m.isZ) ++isZMoves;
        if (m.isMax) ++isMaxMoves;
    }
    CHECK(maxMovePowerMoves == 594);
    CHECK(zMoveMoves == 829);
    CHECK(isZMoves == 35);
    CHECK(isMaxMoves == 52);
    CHECK(d.Move("flamethrower").maxMovePower == 130);
    CHECK(d.Move("psychic").hasZMove && d.Move("psychic").zMoveBasePower == 175);
    CHECK(d.Move("splash").hasZMove && d.Move("splash").zMoveBoost.at("atk") == 3);
    CHECK(d.Move("haze").hasZMove && d.Move("haze").zMoveEffect == "heal");
    const MoveData& partingshot = d.Move("partingshot");
    CHECK(partingshot.hasZMove && partingshot.zMoveEffect == "healreplacement" && partingshot.protectFlag && partingshot.selfSwitch);
    CHECK(!d.Move("protect").protectFlag);
    CHECK(d.Move("tackle").protectFlag && d.Move("tackle").maxMovePower == 90);
    CHECK(d.Move("terablast").basePower == 80 && d.Move("terablast").maxMovePower == 130 && d.Move("terablast").zMoveBasePower == 160);
    CHECK(d.Move("eruption").basePowerCallback && d.Move("eruption").maxMovePower == 150);
    CHECK(d.Move("maxguard").isMax && d.Move("maxguard").priority == 4 && d.Move("maxstrike").isMax && d.Move("gmaxwildfire").isMax);
}

TEST(m1k_mega_stats_and_ability_start) {
    CcData& d = D();
    // Garchomp 0 EV @ Garchompite vs Snorlax 252 Atk Tackle (33: 183->150); Mega conserva 150/183,
    // stats {190,135,140,115,112}, habilidad Sand Force; Dragon Claw 102 a Snorlax 0 EV (235->133).
    {
        ScriptedRng rng({0, 15, 15, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MK("garchomp", "runaway", "garchompite", {"dragonclaw", "splash"})},
                 std::vector<BattlePokemon>{MK("snorlax", "runaway", "", {"tackle", "splash"}, {0, 252, 0, 0, 0, 0})}, rng);
        b.Start();
        CHECK(b.CanMegaEvolve(0));
        CHECK(!b.CanTerastallize(0)); // piedra Mega bloquea Tera
        CHECK(!b.CanDynamax(0));
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // T1 Tackle 33
        CHECK(b.Get(0).hp == 150 && b.Get(0).stats[StatHp] == 183);
        CHECK(!b.CanMegaEvolve(1));
        CHECK(b.SetMegaChoice(0));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step(); // T2 Mega + Dragon Claw 102
        const BattlePokemon& g = b.Get(0);
        CHECK(g.speciesId == "garchompmega");
        CHECK(g.abilityId == "sandforce");
        CHECK(g.stats[StatAtk] == 190 && g.stats[StatDef] == 135 && g.stats[StatSpa] == 140);
        CHECK(g.stats[StatSpd] == 115 && g.stats[StatSpe] == 112);
        CHECK(g.hp == 150 && g.stats[StatHp] == 183);
        CHECK(g.itemId == "garchompite");
        CHECK(g.megad && b.MegaUsed(0));
        CHECK(b.Get(1).hp == 133);
        CHECK(b.FindEvent(EventType::Mega) != nullptr && b.FindEvent(EventType::FormeChange) != nullptr);
        CHECK(rng.Empty());
    }
    // Manectric Mega: Intimidate baja Atk rival -1 (Start de la habilidad nueva al Mega).
    {
        ScriptedRng rng({});
        Battle b(d, MK("manectric", "runaway", "manectite", {"splash"}), MK("snorlax", "runaway", "", {"splash"}), rng);
        b.Start();
        CHECK(b.SetMegaChoice(0));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).speciesId == "manectricmega" && b.Get(0).abilityId == "intimidate");
        CHECK(b.Get(1).boosts[StatAtk] == -1);
        CHECK(b.FindEvent(EventType::Mega) != nullptr && b.FindEvent(EventType::Boost) != nullptr);
        CHECK(rng.Empty());
    }
    // Charizard @ Charizardite Y: Drought activa sol antes del movimiento del mismo turno.
    {
        ScriptedRng rng({0, 23, 15, 99});
        Battle b(d, MK("charizard", "runaway", "charizarditey", {"flamethrower", "splash"}, {0, 0, 0, 252, 0, 0}),
                 MK("snorlax", "runaway", "", {"splash"}), rng);
        b.Start();
        CHECK(b.SetMegaChoice(0));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).speciesId == "charizardmegay" && b.Get(0).abilityId == "drought");
        CHECK(b.CurrentWeather() == Weather::Sun);
        CHECK(b.Get(1).hp == 109); // 235 - 126 (Flamethrower en sol)
        int weatherIdx = -1, moveIdx = -1;
        for (int i = 0; i < static_cast<int>(b.Events().size()); ++i) {
            if (b.Events()[i].type == EventType::Weather && weatherIdx < 0) weatherIdx = i;
            if (b.Events()[i].type == EventType::MoveUsed && moveIdx < 0) moveIdx = i;
        }
        CHECK(weatherIdx >= 0 && moveIdx > weatherIdx);
        CHECK(rng.Empty());
    }
    // Mega 1 por bando: segundo portador de piedra (Pidgeot) no puede Mega tras usarla Beedrill.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MK("beedrill", "runaway", "beedrillite", {"splash"}),
                                                MK("pidgeot", "runaway", "pidgeotite", {"splash"})},
                 std::vector<BattlePokemon>{MK("mew", "runaway", "", {"splash"})}, rng);
        b.Start();
        CHECK(b.SetMegaChoice(0));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).speciesId == "beedrillmega" && b.MegaUsed(0));
        CHECK(!b.CanMegaEvolve(0));
        b.ChooseSwitch(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).speciesId == "pidgeot");
        CHECK(!b.CanMegaEvolve(0));
        CHECK(!b.SetMegaChoice(0));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).speciesId == "pidgeot" && b.Get(0).megad == false);
        CHECK(rng.Empty());
    }
    // Orden: la velocidad de la forma Mega cuenta en el mismo turno (Beedrill-Mega 145 > Mew 120); sin Mega, Mew primero.
    {
        ScriptedRng rng({});
        Battle b(d, MK("beedrill", "runaway", "beedrillite", {"splash"}), MK("mew", "runaway", "", {"splash"}), rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        auto ids = MoveUsedIdsM1k(b);
        CHECK(ids.size() == 2 && ids[0] == "splash");
        // sin mega: mismo movimiento; para distinguir el orden usamos eventos con side
        CHECK(b.Get(0).speciesId == "beedrill");
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({});
        Battle b(d, MK("beedrill", "runaway", "beedrillite", {"splash"}), MK("mew", "runaway", "", {"splash"}), rng);
        b.Start();
        b.SetMegaChoice(0);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        std::vector<int> order;
        for (const Event& e : b.Events()) {
            if (e.type == EventType::MoveUsed) order.push_back(e.side);
        }
        CHECK(order.size() == 2 && order[0] == 0 && order[1] == 1); // Beedrill Mega va antes que Mew
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({});
        Battle b(d, MK("beedrill", "runaway", "beedrillite", {"splash"}), MK("mew", "runaway", "", {"splash"}), rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        std::vector<int> order;
        for (const Event& e : b.Events()) {
            if (e.type == EventType::MoveUsed) order.push_back(e.side);
        }
        CHECK(order.size() == 2 && order[0] == 1 && order[1] == 0); // sin Mega: Mew (120) > Beedrill (75)
        CHECK(rng.Empty());
    }
}

TEST(m1k_primal_rayquaza_and_ultra) {
    CcData& d = D();
    // Groudon @ Red Orb entra con Stealth Rock en su lado: SR con tipo base Tierra = 10 (175->165); luego
    // detailschange/primal y Desolate Land. No consume Mega (Beedrill del bando sigue pudiendo Mega).
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MK("mew", "runaway", "", {"splash"}), MK("groudon", "runaway", "redorb", {"splash"}),
                                                MK("beedrill", "runaway", "beedrillite", {"splash"})},
                 std::vector<BattlePokemon>{MK("snorlax", "runaway", "", {"stealthrock", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // T1 SR
        CHECK(b.SideLayers(0, "stealthrock") == 1);
        b.ChooseSwitch(0, 1);
        b.ChooseMove(1, 1);
        b.Step(); // T2 entra Groudon
        const BattlePokemon& gr = b.Get(0);
        CHECK(gr.speciesId == "groudonprimal" && gr.primal && gr.abilityId == "desolateland");
        CHECK(gr.hp == 165 && gr.stats[StatHp] == 175);
        CHECK(b.CurrentWeather() == Weather::DesolateLand);
        CHECK(!b.CanTerastallize(0) && !b.CanDynamax(0));
        CHECK(!b.MegaUsed(0));
        const Event* primalEv = b.FindEvent(EventType::Primal);
        CHECK(primalEv != nullptr && primalEv->text == "redorb" && primalEv->moveId == "groudonprimal");
        b.ChooseSwitch(0, 2);
        b.ChooseMove(1, 1);
        b.Step(); // T3 entra Beedrill: SR (Roca 2x vs Bicho) 35 -> 105; Mega sigue disponible
        CHECK(b.Get(0).speciesId == "beedrill" && b.Get(0).hp == 105);
        CHECK(b.CurrentWeather() == Weather::None); // el clima extremo termina al salir su fuente (Groudon)
        CHECK(b.CanMegaEvolve(0));
        CHECK(rng.Empty());
    }
    // Kyogre @ Blue Orb al inicio -> Kyogreprimal / Primordial Sea; un movimiento de Fuego rival falla.
    {
        ScriptedRng rng({});
        Battle b(d, MK("kyogre", "runaway", "blueorb", {"splash"}),
                 MK("groudon", "runaway", "", {"flamethrower"}, {0, 0, 0, 0, 0, 4}), rng);
        b.Start();
        CHECK(b.Get(0).speciesId == "kyogreprimal" && b.Get(0).primal && b.Get(0).abilityId == "primordialsea");
        CHECK(b.CurrentWeather() == Weather::PrimordialSea);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(HasEventTextM1k(b, EventType::Failed, "primordialsea"));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(rng.Empty());
    }
    // Groudon primal bloquea movimientos de Agua (Origin Pulse de Kyogre sin orbe; Drizzle no sustituye clima extremo).
    {
        ScriptedRng rng({});
        Battle b(d, MK("groudon", "runaway", "redorb", {"splash"}),
                 MK("kyogre", "drizzle", "", {"originpulse"}, {0, 0, 0, 0, 0, 4}), rng);
        b.Start();
        CHECK(b.Get(0).speciesId == "groudonprimal" && b.CurrentWeather() == Weather::DesolateLand);
        const int before = b.Get(1).hp;
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(HasEventTextM1k(b, EventType::Failed, "desolateland"));
        CHECK(b.Get(0).hp == 175); // Origin Pulse no hace dano
        CHECK(b.Get(1).hp == before);
        CHECK(rng.Empty());
    }
    // Rayquaza: sin Ascenso Draco no Mega; con Ascenso Draco y sin cristal Z si; con Normalium Z no Mega, no Tera,
    // y Breakneck Blitz para Extreme Speed.
    {
        ScriptedRng rng({});
        Battle b(d, MK("rayquaza", "runaway", "", {"extremespeed", "splash"}), MK("snorlax", "runaway", "", {"splash"}), rng);
        b.Start();
        CHECK(!b.CanMegaEvolve(0));
        CHECK(b.CanTerastallize(0));
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({});
        Battle b(d, MK("rayquaza", "runaway", "", {"dragonascent", "splash"}), MK("snorlax", "runaway", "", {"splash"}), rng);
        b.Start();
        CHECK(b.CanMegaEvolve(0));
        CHECK(b.SetMegaChoice(0));
        b.ChooseMove(0, 1); // Splash (evita tiradas de Dragon Ascent)
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).speciesId == "rayquazamega" && b.Get(0).abilityId == "deltastream");
        CHECK(b.CurrentWeather() == Weather::DeltaStream);
        CHECK(b.MegaUsed(0));
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({});
        Battle b(d, MK("rayquaza", "runaway", "normaliumz", {"dragonascent", "extremespeed"}),
                 MK("snorlax", "runaway", "", {"splash"}), rng);
        b.Start();
        CHECK(!b.CanMegaEvolve(0));
        CHECK(!b.CanTerastallize(0));
        CHECK(!b.CanDynamax(0));
        CHECK(b.CanMegaEvolve(0) == false && b.HasAnyZMove(0));
        CHECK(!b.GetZMove(0, 0).valid); // Dragon Ascent no es Normal
        const ZMoveInfo zi = b.GetZMove(0, 1);
        CHECK(zi.valid && zi.moveId == "breakneckblitz" && zi.displayName == "Breakneck Blitz");
        CHECK(zi.basePower == 160 && zi.type == "normal" && zi.category == "Physical");
        CHECK(b.SetZMoveChoice(0));
        CHECK(rng.Empty());
    }
    // Ultra Burst: Necrozma-Dusk-Mane + Ultranecrozium Z -> Necrozma-Ultra (Neuroforce), desbloquea su Z
    // Light That Burns the Sky (200 BP Psiquico, ignora habilidad): 162 a Snorlax 252 PS (267->105).
    {
        ScriptedRng rng({23, 15});
        Battle b(d, MK("necrozmaduskmane", "runaway", "ultranecroziumz", {"splash", "photongeyser"}),
                 MK("snorlax", "runaway", "", {"splash"}, {252, 0, 0, 0, 0, 4}), rng);
        b.Start();
        CHECK(b.CanUltraBurst(0));
        CHECK(!b.GetZMove(0, 1).valid); // antes de Ultra el itemUser (Necrozma-Ultra) no coincide
        CHECK(b.SetMegaChoice(0));
        b.ChooseMove(0, 0); // Splash
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).speciesId == "necrozmaultra" && b.Get(0).abilityId == "neuroforce");
        CHECK(b.Get(0).megad && b.MegaUsed(0));
        CHECK(b.FindEvent(EventType::UltraBurst) != nullptr);
        CHECK(!b.CanMegaEvolve(0) && !b.CanUltraBurst(0) && !b.CanTerastallize(0));
        const ZMoveInfo zi = b.GetZMove(0, 1);
        CHECK(zi.valid && zi.isSpecific && zi.moveId == "lightthatburnsthesky" && zi.basePower == 200 && zi.type == "psychic");
        CHECK(b.SetZMoveChoice(0));
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // T2 Light That Burns the Sky 162
        CHECK(b.Get(1).hp == 105);
        CHECK(b.ZMoveUsed(0));
        const Event* mu = b.FindEvent(EventType::MoveUsed);
        CHECK(mu != nullptr && mu->moveId == "lightthatburnsthesky");
        CHECK(b.FindEvent(EventType::ZBroken) == nullptr);
        CHECK(rng.Empty());
    }
}

TEST(m1k_tera_stab_defense_and_grounded) {
    CcData& d = D();
    auto runFlame = [&](const std::string& tera, int expectedHp) {
        ScriptedRng rng({0, 23, 15, 99});
        Battle b(d, MK("charizard", "runaway", "", {"flamethrower"}, {0, 0, 0, 252, 0, 0}, tera.c_str()),
                 MK("snorlax", "runaway", "", {"splash"}), rng);
        b.Start();
        if (!tera.empty()) {
            CHECK(b.SetTeraChoice(0, tera));
            b.ChooseMove(0, 0);
        } else {
            b.ChooseMove(0, 0);
        }
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == expectedHp);
        if (!tera.empty()) {
            CHECK(b.Get(0).terastallized && b.Get(0).teraTypeActive == tera && b.TeraUsed(0));
        }
        CHECK(rng.Empty());
    };
    runFlame("", 171);         // sin Tera 64
    runFlame("fire", 149);     // Tera Fuego 86
    runFlame("electric", 171); // Tera Electrico 64 (STAB original 1.5 conservado)
    // Defensa: Snorlax 252 PS (267) Teracristaliza; Mew 252 SpA Surf / Thunderbolt.
    auto runSurf = [&](const std::string& tera, int expectedHp) {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, MK("mew", "runaway", "", {"surf"}, {0, 0, 0, 252, 0, 0}),
                 MK("snorlax", "runaway", "", {"splash"}, {252, 0, 0, 0, 0, 0}, tera.c_str()), rng);
        b.Start();
        b.ChooseMove(0, 0);
        if (!tera.empty()) CHECK(b.SetTeraChoice(1, tera));
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == expectedHp);
        CHECK(b.Get(1).terastallized && b.Get(1).teraTypeActive == tera);
        CHECK(rng.Empty());
    };
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, MK("mew", "runaway", "", {"surf"}, {0, 0, 0, 252, 0, 0}),
                 MK("snorlax", "runaway", "", {"splash"}, {252, 0, 0, 0, 0, 0}), rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 227); // sin Tera 40
        CHECK(rng.Empty());
    }
    runSurf("fire", 187);  // Tera Fuego: 80 (x2)
    runSurf("grass", 247); // Tera Planta: 20 (x0.5)
    {
        ScriptedRng rng({});
        Battle b(d, MK("mew", "runaway", "", {"thunderbolt"}, {0, 0, 0, 252, 0, 0}),
                 MK("snorlax", "runaway", "", {"splash"}, {252, 0, 0, 0, 0, 0}, "Ground"), rng);
        b.Start();
        b.ChooseMove(0, 0);
        CHECK(b.SetTeraChoice(1, "ground"));
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 267);
        CHECK(HasEventTextM1k(b, EventType::Failed, "typeimmune"));
        CHECK(rng.Empty());
    }
    // Adaptabilidad (Crawdaunt 252 Atk): Crabhammer 154 / Tera Agua 173 / Tera Acero 115; Iron Head Tera Acero 124 / sin Tera 62.
    auto runCraw = [&](const std::string& tera, int moveIdx, const std::string& moveName, int expectedHp, bool secondary) {
        ScriptedRng rng(secondary ? std::vector<int>{0, 23, 15, 99} : std::vector<int>{0, 23, 15});
        Battle b(d, MK("crawdaunt", "adaptability", "", {moveName}, {0, 252, 0, 0, 0, 0}, tera.c_str()),
                 MK("snorlax", "runaway", "", {"splash"}), rng);
        b.Start();
        if (!tera.empty()) CHECK(b.SetTeraChoice(0, tera));
        b.ChooseMove(0, moveIdx);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == expectedHp);
        CHECK(rng.Empty());
    };
    runCraw("", 0, "crabhammer", 81, false);
    runCraw("water", 0, "crabhammer", 62, false);
    runCraw("steel", 0, "crabhammer", 120, false);
    runCraw("steel", 0, "ironhead", 111, true);
    runCraw("", 0, "ironhead", 173, true);
    // Grounded/hazards: Mew EQ 252 Atk; Pidgeot 158 (sin Tera inmune, Tera Normal 61); Blastoise 154 (sin Tera 48,
    // Tera Volador inmune); Pidgeot Tera Normal que sale y vuelve con 1 capa Spikes recibe 19.
    {
        ScriptedRng rng({});
        Battle b(d, MK("mew", "runaway", "", {"earthquake"}, {0, 252, 0, 0, 0, 0}),
                 MK("pidgeot", "runaway", "", {"splash"}, {0, 0, 0, 0, 0, 0}, "Normal"), rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 158);
        CHECK(HasEventTextM1k(b, EventType::Failed, "typeimmune"));
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, MK("mew", "runaway", "", {"earthquake"}, {0, 252, 0, 0, 0, 0}),
                 MK("pidgeot", "runaway", "", {"splash"}, {0, 0, 0, 0, 0, 0}, "Normal"), rng);
        b.Start();
        b.ChooseMove(0, 0);
        CHECK(b.SetTeraChoice(1, "normal"));
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 97);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, MK("mew", "runaway", "", {"earthquake"}, {0, 252, 0, 0, 0, 0}),
                 MK("blastoise", "runaway", "", {"splash"}), rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 106);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({});
        Battle b(d, MK("mew", "runaway", "", {"earthquake"}, {0, 252, 0, 0, 0, 0}),
                 MK("blastoise", "runaway", "", {"splash"}, {0, 0, 0, 0, 0, 0}, "Flying"), rng);
        b.Start();
        b.ChooseMove(0, 0);
        CHECK(b.SetTeraChoice(1, "flying"));
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 154);
        CHECK(HasEventTextM1k(b, EventType::Failed, "typeimmune"));
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MK("mew", "runaway", "", {"spikes", "splash"})},
                 std::vector<BattlePokemon>{MK("pidgeot", "runaway", "", {"splash"}, {0, 0, 0, 0, 0, 0}, "Normal"),
                                             MK("blastoise", "runaway", "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        CHECK(b.SetTeraChoice(1, "normal"));
        b.ChooseMove(1, 0);
        b.Step(); // T1 Spikes + Pidgeot Tera Normal
        CHECK(b.SideLayers(1, "spikes") == 1 && b.Get(1).terastallized);
        b.ChooseMove(0, 1);
        b.ChooseSwitch(1, 1);
        b.Step(); // T2 entra Blastoise: Spikes 19 -> 135
        CHECK(b.Get(1).speciesId == "blastoise" && b.Get(1).hp == 135);
        b.ChooseMove(0, 1);
        b.ChooseSwitch(1, 0);
        b.Step(); // T3 vuelve Pidgeot Tera Normal: Spikes 19 -> 139
        CHECK(b.Get(1).speciesId == "pidgeot" && b.Get(1).hp == 139);
        CHECK(b.Get(1).terastallized && b.Get(1).teraTypeActive == "normal");
        CHECK(rng.Empty());
    }
}

TEST(m1k_tera_blast_and_stellar_once) {
    CcData& d = D();
    // Tera Blast: Mew 252 SpA sin Tera 36; Tera Fuego 54; Charizard 252 SpA Tera Fuego 76;
    // Mew 252 Atk (0 SpA) Tera Acero 81; Mew 252 SpA Tera Stellar 54 + atk/spa -1; vs Snorlax Tera Normal 108.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, MK("mew", "runaway", "", {"terablast"}, {0, 0, 0, 252, 0, 0}),
                 MK("snorlax", "runaway", "", {"splash"}), rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 199); // 36
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, MK("mew", "runaway", "", {"terablast"}, {0, 0, 0, 252, 0, 0}, "Fire"),
                 MK("snorlax", "runaway", "", {"splash"}), rng);
        b.Start();
        CHECK(b.SetTeraChoice(0, "fire"));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 181); // 54
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, MK("charizard", "runaway", "", {"terablast"}, {0, 0, 0, 252, 0, 0}, "Fire"),
                 MK("snorlax", "runaway", "", {"splash"}), rng);
        b.Start();
        CHECK(b.SetTeraChoice(0, "fire"));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 159); // 76
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, MK("mew", "runaway", "", {"terablast"}, {0, 252, 0, 0, 0, 0}, "Steel"),
                 MK("snorlax", "runaway", "", {"splash"}), rng);
        b.Start();
        CHECK(b.SetTeraChoice(0, "steel"));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 154); // 81 fisico
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({0, 23, 15, 0});
        Battle b(d, MK("mew", "runaway", "", {"terablast"}, {0, 0, 0, 252, 0, 0}, "Stellar"),
                 MK("snorlax", "runaway", "", {"splash"}), rng);
        b.Start();
        CHECK(b.SetTeraChoice(0, "stellar"));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 181); // 54
        CHECK(b.Get(0).boosts[StatAtk] == -1 && b.Get(0).boosts[StatSpa] == -1);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({0, 23, 15, 0});
        Battle b(d, MK("mew", "runaway", "", {"terablast"}, {0, 0, 0, 252, 0, 0}, "Stellar"),
                 MK("snorlax", "runaway", "", {"splash"}, {0, 0, 0, 0, 0, 0}, "Normal"), rng);
        b.Start();
        CHECK(b.SetTeraChoice(0, "stellar"));
        CHECK(b.SetTeraChoice(1, "normal"));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 127); // 108
        CHECK(b.Get(0).boosts[StatAtk] == -1 && b.Get(0).boosts[StatSpa] == -1);
        CHECK(rng.Empty());
    }
    // Swords Dance (+2 Atk) -> Tera Fire Tera Blast pasa a Fisico (Atk 240 > SpA 120): 127 (235->108).
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, MK("mew", "runaway", "", {"swordsdance", "terablast"}, {0, 0, 0, 0, 0, 0}, "Fire"),
                 MK("snorlax", "runaway", "", {"splash"}), rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).boosts[StatAtk] == 2);
        CHECK(b.SetTeraChoice(0, "fire"));
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 108);
        CHECK(rng.Empty());
    }
    // Mew Tera Stellar vs Blissey 252/252: Swift 23->19; Psychic 56->42; Thunderbolt 34->28;
    // persiste al cambiar y volver: Swift 19.
    {
        ScriptedRng rng({23, 15, 23, 15, 0, 23, 15, 99, 0, 23, 15, 99, 0, 23, 15, 99, 0, 23, 15, 99, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MK("mew", "runaway", "", {"swift", "psychic", "thunderbolt", "splash"},
                                                    {0, 0, 0, 252, 0, 0}, "Stellar"),
                                                MK("pikachu", "runaway", "", {"splash"})},
                 std::vector<BattlePokemon>{MK("blissey", "runaway", "", {"splash"}, {252, 0, 0, 0, 252, 0})}, rng);
        b.Start();
        CHECK(b.SetTeraChoice(0, "stellar"));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 339);
        CHECK(b.Get(0).stellarBoosted[12]); // normal
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 320);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 264);
        CHECK(b.Get(0).stellarBoosted[14]); // psychic
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 222);
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 188);
        CHECK(b.Get(0).stellarBoosted[3]); // electric
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 160);
        b.ChooseSwitch(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).speciesId == "pikachu");
        CHECK(!b.CanTerastallize(0) && b.TeraUsed(0));
        b.ChooseSwitch(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).speciesId == "mew" && b.Get(0).terastallized && b.Get(0).teraTypeActive == "stellar");
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 141);
        CHECK(rng.Empty());
    }
    // Tera boost a 60 BP: Ember Tera Fuego 56 vs sin Tera 28; Quick Attack Tera Normal 42 (prioridad >0 no boost);
    // Fury Swipes 2x19 (multi-golpe no boost).
    {
        ScriptedRng rng({0, 23, 15, 99});
        Battle b(d, MK("charizard", "runaway", "", {"ember"}, {0, 0, 0, 252, 0, 0}, "Fire"),
                 MK("snorlax", "runaway", "", {"splash"}), rng);
        b.Start();
        CHECK(b.SetTeraChoice(0, "fire"));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 179); // 56
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({0, 23, 15, 99});
        Battle b(d, MK("charizard", "runaway", "", {"ember"}, {0, 0, 0, 252, 0, 0}),
                 MK("snorlax", "runaway", "", {"splash"}), rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 207); // 28
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, MK("mew", "runaway", "", {"quickattack"}, {0, 252, 0, 0, 0, 0}, "Normal"),
                 MK("snorlax", "runaway", "", {"splash"}), rng);
        b.Start();
        CHECK(b.SetTeraChoice(0, "normal"));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 193); // 42
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({0, 6, 23, 15, 23, 15});
        Battle b(d, MK("mew", "runaway", "", {"furyswipes"}, {0, 252, 0, 0, 0, 0}, "Normal"),
                 MK("snorlax", "runaway", "", {"splash"}), rng);
        b.Start();
        CHECK(b.SetTeraChoice(0, "normal"));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 197); // 2 x 19
        CHECK(rng.Empty());
    }
    // Persistencia de Tera y una Tera por bando.
    {
        ScriptedRng rng({0, 23, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{MK("charizard", "runaway", "", {"flamethrower", "splash"}, {0, 0, 0, 252, 0, 0}, "Fire"),
                                                MK("pikachu", "runaway", "", {"splash"})},
                 std::vector<BattlePokemon>{MK("snorlax", "runaway", "", {"splash"})}, rng);
        b.Start();
        CHECK(b.SetTeraChoice(0, "fire"));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).terastallized && b.TeraUsed(0));
        b.ChooseSwitch(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).speciesId == "pikachu");
        CHECK(!b.CanTerastallize(0));
        CHECK(!b.SetTeraChoice(0, "water"));
        CHECK(b.SetTeraChoice(0, "") == false);
        b.ChooseSwitch(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).speciesId == "charizard" && b.Get(0).terastallized && b.Get(0).teraTypeActive == "fire");
        CHECK(b.SetTeraChoice(0, "") == false);
        CHECK(!b.SetTeraChoice(0, "banana"));
        CHECK(rng.Empty());
    }
}

TEST(m1k_z_generic_and_status_effects) {
    CcData& d = D();
    // Z generico Psiquico: Shattered Psyche 175 BP -> 117 (235->118); PP base 10->9; zMoveUsed; luego Psychic 60.
    {
        ScriptedRng rng({23, 15, 0, 23, 15, 99});
        Battle b(d, MK("mew", "runaway", "psychiumz", {"splash", "psychic"}, {0, 0, 0, 252, 0, 0}),
                 MK("snorlax", "runaway", "", {"splash"}), rng);
        b.Start();
        CHECK(b.HasAnyZMove(0));
        const ZMoveInfo zi = b.GetZMove(0, 1);
        CHECK(zi.valid && zi.moveId == "shatteredpsyche" && zi.basePower == 175);
        CHECK(b.SetZMoveChoice(0));
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 118);
        CHECK(b.Get(0).pp[1] == 9);
        CHECK(b.ZMoveUsed(0));
        CHECK(!b.HasAnyZMove(0) && !b.SetZMoveChoice(0));
        // ZPower antes de MoveUsed
        int zp = -1, mu = -1;
        for (int i = 0; i < static_cast<int>(b.Events().size()); ++i) {
            if (b.Events()[i].type == EventType::ZPower && zp < 0) zp = i;
            if (b.Events()[i].type == EventType::MoveUsed && b.Events()[i].moveId == "shatteredpsyche") mu = i;
        }
        CHECK(zp >= 0 && mu > zp);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 58); // Psychic normal 60
        CHECK(b.Get(0).pp[1] == 8);
        CHECK(rng.Empty());
    }
    // Z-Splash: +3 Atk.
    {
        ScriptedRng rng({});
        Battle b(d, MK("mew", "runaway", "normaliumz", {"splash"}), MK("snorlax", "runaway", "", {"splash"}), rng);
        b.Start();
        CHECK(b.SetZMoveChoice(0));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).boosts[StatAtk] == 3 && b.ZMoveUsed(0));
        CHECK(rng.Empty());
    }
    // Z-Swords Dance: Atk -1 (Growl) -> clearnegativeboost y +2 base -> Atk +2.
    {
        ScriptedRng rng({0});
        Battle b(d, MK("mew", "runaway", "normaliumz", {"swordsdance", "splash"}),
                 MK("snorlax", "runaway", "", {"growl", "splash"}), rng);
        b.Start();
        b.ChooseMove(0, 1); // Splash
        b.ChooseMove(1, 0); // Growl: Atk -1
        b.Step();
        CHECK(b.Get(0).boosts[StatAtk] == -1);
        CHECK(b.SetZMoveChoice(0));
        b.ChooseMove(0, 0); // Z-Swords Dance
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(0).boosts[StatAtk] == 2);
        CHECK(b.FindEvent(EventType::ClearNegativeBoost) != nullptr);
        CHECK(rng.Empty());
    }
    // Z-Haze: Mew 207 HP baja a 182 por Tackle; Snorlax +2 Atk; Z-Haze cura a 207 y limpia boosts.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, MK("mew", "runaway", "iciumz", {"haze", "splash"}, {252, 0, 0, 0, 0, 0}),
                 MK("snorlax", "runaway", "", {"tackle", "swordsdance", "splash"}), rng);
        b.Start();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // T1 207 -> 182
        CHECK(b.Get(0).hp == 182);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step(); // T2 Swords Dance
        CHECK(b.Get(1).boosts[StatAtk] == 2);
        CHECK(b.SetZMoveChoice(0));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 2);
        b.Step(); // T3 Z-Haze
        CHECK(b.Get(0).hp == 207);
        CHECK(b.Get(1).boosts[StatAtk] == 0 && b.Get(0).boosts[StatAtk] == 0);
        CHECK(b.FindEvent(EventType::ClearAllBoosts) != nullptr && b.FindEvent(EventType::Heal) != nullptr);
        CHECK(rng.Empty());
    }
    // Z-Tailwind: Focus Energy + Tailwind (4 turnos; tras T1 queda 3) y la Velocidad se dobla.
    {
        ScriptedRng rng({});
        Battle b(d, MK("mew", "runaway", "flyiniumz", {"tailwind"}), MK("snorlax", "runaway", "", {"splash"}), rng);
        b.Start();
        CHECK(b.SetZMoveChoice(0));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).focusEnergy);
        CHECK(b.SideLayers(0, "tailwind") == 1 && b.SideConditionTurnsLeft(0, "tailwind") == 3);
        CHECK(b.Get(0).tailwind);
        CHECK(EffectiveSpeed(d, b.Get(0), Weather::None) == 240); // 120 x2
        CHECK(rng.Empty());
    }
    // Z-Sing fallo de precision (roll 99): -miss pero Spe +1 [zeffect]; el Z se gasta.
    {
        ScriptedRng rng({99});
        Battle b(d, MK("mew", "runaway", "normaliumz", {"sing"}), MK("snorlax", "runaway", "", {"splash"}), rng);
        b.Start();
        CHECK(b.SetZMoveChoice(0));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).boosts[StatSpe] == 1);
        CHECK(b.FindEvent(EventType::Miss) != nullptr);
        CHECK(b.ZMoveUsed(0));
        CHECK(rng.Empty());
    }
    // Z-Parting Shot: healreplacement; rival Atk/SpA -1; cambio forzado; el reemplazo herido se cura a tope.
    {
        ScriptedRng rng({0, 23, 15, 99, 0});
        Battle b(d, std::vector<BattlePokemon>{MK("snorlax", "runaway", "", {"splash"}),
                                                MK("mew", "runaway", "darkiniumz", {"partingshot", "splash"})},
                 std::vector<BattlePokemon>{MK("snorlax", "runaway", "", {"psychic", "splash"}, {0, 0, 0, 252, 0, 4})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // T1 Psychic 31 -> Snorlax 204/235 (Snorlax rival 51 > 50)
        CHECK(b.Get(0).hp == 204);
        b.ChooseSwitch(0, 1);
        b.ChooseMove(1, 1);
        b.Step(); // T2 entra Mew
        CHECK(b.Get(0).speciesId == "mew");
        CHECK(b.SetZMoveChoice(0) && b.SetMegaChoice(0) == false);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step(); // T3 Z-Parting Shot
        CHECK(b.Get(1).boosts[StatAtk] == -1 && b.Get(1).boosts[StatSpa] == -1);
        CHECK(b.SideLayers(0, "healreplacement") == 1);
        CHECK(b.FindEvent(EventType::HealReplacement) != nullptr);
        CHECK(b.NeedsPivotSwitch(0));
        b.ChooseSwitch(0, 0);
        b.Step(); // T4 reemplazo: Snorlax curado a 235/235
        CHECK(b.Get(0).speciesId == "snorlax" && b.Get(0).hp == 235);
        CHECK(b.SideLayers(0, "healreplacement") == 0);
        CHECK(HasEventTextM1k(b, EventType::Heal, "healreplacement"));
        CHECK(rng.Empty());
    }
}

TEST(m1k_z_specific_protect_priority_and_sheerforce) {
    CcData& d = D();
    // Snorlium Z: Giga Impact -> Pulverizing Pancake 210 BP hace 132 (267->135) y no deja recarga; Giga Impact
    // normal 90... (150 BP) hace 94 (135->41).
    {
        ScriptedRng rng({23, 15, 0, 23, 15});
        Battle b(d, MK("snorlax", "runaway", "snorliumz", {"gigaimpact", "splash"}),
                 MK("snorlax", "runaway", "", {"splash"}, {252, 0, 252, 0, 0, 4}), rng);
        b.Start();
        const ZMoveInfo zi = b.GetZMove(0, 0);
        CHECK(zi.valid && zi.isSpecific && zi.moveId == "pulverizingpancake" && zi.basePower == 210);
        CHECK(!b.GetZMove(0, 1).valid); // Splash no es Giga Impact
        CHECK(b.SetZMoveChoice(0));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 135);
        CHECK(b.ZMoveUsed(0));
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // T2 Splash sin recarga
        CHECK(b.Get(1).hp == 135);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // T3 Giga Impact normal 94 -> 41
        CHECK(b.Get(1).hp == 41);
        CHECK(rng.Empty());
    }
    // Z-Psychic contra Protect: atraviesa al 25 % (117 -> 29; 235->206) con -zbroken.
    {
        ScriptedRng rng({23, 15});
        Battle b(d, MK("mew", "runaway", "psychiumz", {"psychic"}, {0, 0, 0, 252, 0, 0}),
                 MK("snorlax", "runaway", "", {"protect"}), rng);
        b.Start();
        CHECK(b.SetZMoveChoice(0));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 206);
        CHECK(b.FindEvent(EventType::ZBroken) != nullptr);
        CHECK(HasEventTextM1k(b, EventType::Volatile, "protect")); // M1l-a: escudo creado (Z lo atraviesa sin Activate)
        CHECK(b.ZMoveUsed(0) && b.Get(0).pp[0] == 9);
        CHECK(rng.Empty());
    }
    // Z-Parting Shot contra Protect: healreplacement si, sin -unboost y sin cambio.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MK("snorlax", "runaway", "darkiniumz", {"partingshot"}),
                                                MK("mew", "runaway", "", {"splash"})},
                 std::vector<BattlePokemon>{MK("mew", "runaway", "", {"protect"})}, rng);
        b.Start();
        CHECK(b.SetZMoveChoice(0));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.SideLayers(0, "healreplacement") == 1);
        CHECK(b.Get(1).boosts[StatAtk] == 0 && b.Get(1).boosts[StatSpa] == 0);
        CHECK(b.Get(0).speciesId == "snorlax" && !b.NeedsPivotSwitch(0));
        CHECK(HasEventTextM1k(b, EventType::Activate, "protect"));
        CHECK(rng.Empty());
    }
    // Prioridad: Z danino no conserva la prioridad del base (Extreme Speed + Normalium Z -> Breakneck Blitz
    // prioridad 0): Pikachu rápido con Quick Attack (+1) va primero (Mew 175->164) y luego Breakneck Blitz KO.
    {
        ScriptedRng rng({0, 23, 15, 23, 15});
        Battle b(d, MK("mew", "runaway", "normaliumz", {"extremespeed"}),
                 MK("pikachu", "runaway", "", {"quickattack"}, {0, 0, 0, 0, 0, 252}), rng);
        b.Start();
        CHECK(b.SetZMoveChoice(0));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 164);
        CHECK(b.Winner() == 0);
        auto ids = MoveUsedIdsM1k(b);
        CHECK(ids.size() == 2 && ids[0] == "quickattack" && ids[1] == "breakneckblitz");
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({0, 23, 15, 0, 23, 15});
        Battle b(d, MK("mew", "runaway", "", {"extremespeed"}),
                 MK("pikachu", "runaway", "", {"quickattack"}, {0, 0, 0, 0, 0, 252}), rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 164 && b.Get(1).hp == 49);
        auto ids = MoveUsedIdsM1k(b);
        CHECK(ids.size() == 2 && ids[0] == "extremespeed" && ids[1] == "quickattack");
        CHECK(rng.Empty());
    }
    // Sheer Force: no boostea Z (Acid Downpour 105 con Sheer Force = Poison Point; 235->130) y si el base:
    // Sludge Bomb Sheer Force 70 (235->165, sin tirada de secundario) vs Poison Point 54 (235->181).
    {
        ScriptedRng rng({23, 15});
        Battle b(d, MK("nidoking", "sheerforce", "poisoniumz", {"sludgebomb"}, {0, 0, 0, 252, 0, 0}),
                 MK("snorlax", "runaway", "", {"splash"}), rng);
        b.Start();
        CHECK(b.SetZMoveChoice(0));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 130);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({23, 15});
        Battle b(d, MK("nidoking", "poisonpoint", "poisoniumz", {"sludgebomb"}, {0, 0, 0, 252, 0, 0}),
                 MK("snorlax", "runaway", "", {"splash"}), rng);
        b.Start();
        CHECK(b.SetZMoveChoice(0));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 130);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, MK("nidoking", "sheerforce", "", {"sludgebomb"}, {0, 0, 0, 252, 0, 0}),
                 MK("snorlax", "runaway", "", {"splash"}), rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 165);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({0, 23, 15, 99});
        Battle b(d, MK("nidoking", "poisonpoint", "", {"sludgebomb"}, {0, 0, 0, 252, 0, 0}),
                 MK("snorlax", "runaway", "", {"splash"}), rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 181);
        CHECK(rng.Empty());
    }
}

TEST(m1k_dyna_hp_duration_and_rounding) {
    CcData& d = D();
    // Formulacion exacta de PS: T1 Tackle 43 -> 192/235; T2 Dynamax -> 384/470; Max Strike 112 (235->123);
    // Tackle 43 -> 341/470; T3 Max Guard (1er uso, sin RNG); T4 Max Guard (Random(3)) -> al expirar cura 171/235.
    {
        ScriptedRng rng({0, 0, 23, 15, 0, 23, 15, 0, 23, 15, 0});
        Battle b(d, MK("snorlax", "runaway", "", {"splash", "strength"}),
                 MK("snorlax", "runaway", "", {"tackle", "splash"}, {0, 252, 0, 0, 0, 0}), rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // T1 Tackle 43 -> 192
        CHECK(b.Get(0).hp == 192 && b.Get(0).stats[StatHp] == 235);
        CHECK(b.CanDynamax(0));
        CHECK(b.SetDynamaxChoice(0));
        b.ChooseMove(0, 1); // Strength -> Max Strike
        b.ChooseMove(1, 0);
        b.Step(); // T2 Dynamax
        CHECK(b.IsDynamaxed(0) && b.Get(0).hp == 341 && b.Get(0).stats[StatHp] == 470 && b.Get(0).baseMaxHp == 235);
        CHECK(b.DynamaxUsed(0) && b.Get(0).dynamaxTurns == 1 && b.DynamaxTurnsLeft(0) == 2);
        CHECK(b.Get(1).hp == 123 && b.Get(1).boosts[StatSpe] == -1);
        CHECK(b.FindEvent(EventType::DynamaxStart) != nullptr);
        CHECK(b.Get(0).choiceLockSlot == -1);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step(); // T3 Max Guard
        CHECK(b.IsDynamaxed(0) && b.Get(0).hp == 341 && b.Get(0).dynamaxTurns == 2);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step(); // T4 Max Guard (stall Random(3)=0), expira al final
        CHECK(b.DynamaxTurnsLeft(0) == 0 && !b.IsDynamaxed(0));
        CHECK(b.Get(0).hp == 171 && b.Get(0).stats[StatHp] == 235 && b.Get(0).dynamaxTurns == 0);
        CHECK(b.FindEvent(EventType::DynamaxEnd) != nullptr);
        CHECK(rng.Empty());
    }
}

TEST(m1k_dyna_duration_and_max_effects) {
    CcData& d = D();
    // Duracion y PS: Strength 63 (267->204); Dynamax 235->470; Max Strike 102 (204->102) y Vel -1;
    // Max Guard T3/T4 (2.º Max Guard consume Random(3)); expira al final del 3.er turno y restaura 235/235.
    {
        ScriptedRng rng({0, 23, 15, 23, 15, 0});
        Battle b(d, MK("snorlax", "runaway", "", {"strength", "splash"}, {0, 252, 0, 0, 0, 0}),
                 MK("snorlax", "runaway", "", {"splash"}, {252, 0, 252, 0, 0, 4}), rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // T1 Strength 63
        CHECK(b.Get(1).hp == 204);
        CHECK(b.SetDynamaxChoice(0));
        b.ChooseMove(0, 0); // Strength -> Max Strike
        b.ChooseMove(1, 0);
        b.Step(); // T2 Dynamax + Max Strike 102
        CHECK(b.Get(1).hp == 102 && b.Get(1).boosts[StatSpe] == -1);
        CHECK(b.Get(0).hp == 470 && b.Get(0).stats[StatHp] == 470 && b.Get(0).baseMaxHp == 235);
        CHECK(b.Get(0).dynamaxed && b.Get(0).dynamaxTurns == 1 && b.DynamaxTurnsLeft(0) == 2 && b.DynamaxUsed(0));
        const Event* ds = b.FindEvent(EventType::DynamaxStart);
        CHECK(ds != nullptr && ds->value == 470);
        b.ChooseMove(0, 1); // Splash -> Max Guard
        b.ChooseMove(1, 0);
        b.Step(); // T3 Max Guard (1.er uso: sin RNG)
        CHECK(b.Get(0).dynamaxed && b.Get(0).dynamaxTurns == 2 && b.Get(0).hp == 470);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // T4 Max Guard (Random(3)) + expiracion
        CHECK(!b.Get(0).dynamaxed && b.Get(0).dynamaxTurns == 0 && b.DynamaxTurnsLeft(0) == 0);
        CHECK(b.Get(0).hp == 235 && b.Get(0).stats[StatHp] == 235);
        const Event* de = b.FindEvent(EventType::DynamaxEnd);
        CHECK(de != nullptr && de->value == 235);
        CHECK(rng.Empty());
    }
    // Efectos Max: Max Knuckle 94 + Atk +1; Max Airstream 86 + Vel +1; Max Flare 91 + sol y siguiente 136.
    {
        ScriptedRng rng({23, 15, 23, 15});
        Battle b(d, MK("snorlax", "runaway", "", {"brickbreak", "aerialace", "splash"}, {0, 252, 0, 0, 0, 0}),
                 MK("snorlax", "runaway", "", {"splash"}, {252, 0, 252, 0, 0, 4}), rng);
        b.Start();
        CHECK(b.SetDynamaxChoice(0));
        b.ChooseMove(0, 0); // Brick Break -> Max Knuckle
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 173); // 94 (x2 vs Normal)
        CHECK(b.Get(0).boosts[StatAtk] == 1 && b.Get(0).hp == 470);
        b.ChooseMove(0, 1); // Aerial Ace -> Max Airstream
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 87); // 86
        CHECK(b.Get(0).boosts[StatSpe] == 1);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({23, 15, 23, 15});
        Battle b(d, MK("charizard", "runaway", "", {"flamethrower", "splash"}, {0, 0, 0, 252, 0, 0}),
                 MK("snorlax", "runaway", "", {"splash"}), rng);
        b.Start();
        CHECK(b.SetDynamaxChoice(0));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 144); // 91
        CHECK(b.CurrentWeather() == Weather::Sun && b.WeatherTurnsLeft() == 4);
        CHECK(b.Get(0).hp == 306 && b.Get(0).stats[StatHp] == 306);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 8); // 136 en sol
        CHECK(rng.Empty());
    }
    // G-Max Wildfire (Charizard con gigantamax): 64 a Blissey 252 PS/252 SpD y 4 ticks de baseMaxHp/6 = 60:
    // 362 -> 298 -> 238 -> 178 -> 118 -> 58; la side condition termina tras el 4.º tick.
    {
        ScriptedRng rng({23, 15, 0});
        Battle b(d, MK("charizard", "runaway", "", {"flamethrower", "splash"}, {0, 0, 0, 252, 0, 0}),
                 MK("blissey", "runaway", "", {"splash"}, {252, 0, 0, 0, 252, 0}), rng);
        b.Mutable(0).gigantamaxFactor = true;
        b.Start();
        CHECK(b.CanGigantamax(0) && b.GetMaxMove(0, 0).moveId == "gmaxwildfire" && b.GetMaxMove(0, 0).isGmax);
        CHECK(b.GetMaxMove(0, 1).moveId == "maxguard" && b.GetMaxMove(0, 1).isMaxGuard);
        CHECK(b.SetDynamaxChoice(0));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 238 && b.SideLayers(1, "gmaxwildfire") == 1 && b.SideConditionTurnsLeft(1, "gmaxwildfire") == 3);
        const Event* ds = b.FindEvent(EventType::DynamaxStart);
        CHECK(ds != nullptr && ds->text == "gmax");
        b.ChooseMove(0, 1); // Splash -> Max Guard (1.er uso)
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 178 && b.SideConditionTurnsLeft(1, "gmaxwildfire") == 2);
        b.ChooseMove(0, 1); // Splash -> Max Guard (2.º: Random(3))
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 118 && b.SideConditionTurnsLeft(1, "gmaxwildfire") == 1);
        CHECK(!b.IsDynamaxed(0)); // expiro al final del 3.er turno (T3)
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // T4: 4.º tick y fin de la side condition
        CHECK(b.Get(1).hp == 58 && b.SideLayers(1, "gmaxwildfire") == 0);
        CHECK(rng.Empty());
    }
    // G-Max Steelsurge: deja la trampa Acero en el lado rival; Togekiss 160 PS entra y recibe 40 (Acero 2x vs Hada).
    {
        ScriptedRng rng({23, 15});
        Battle b(d, std::vector<BattlePokemon>{MK("copperajah", "runaway", "", {"ironhead", "splash"}, {0, 0, 0, 0, 0, 4})},
                 std::vector<BattlePokemon>{MK("snorlax", "runaway", "", {"splash"}),
                                             MK("togekiss", "runaway", "", {"splash"})}, rng);
        b.Mutable(0).gigantamaxFactor = true;
        b.Start();
        CHECK(b.SetDynamaxChoice(0));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.SideLayers(1, "gmaxsteelsurge") == 1);
        b.ChooseMove(0, 1); // Max Guard
        b.ChooseSwitch(1, 1); // Togekiss
        b.Step();
        CHECK(b.Get(1).speciesId == "togekiss" && b.Get(1).hp == 120);
        CHECK(rng.Empty());
    }
    // Seleccion G-Max por tipo: Charizard con flag G y Flamethrower -> G-Max Wildfire (BP 130); Air Slash -> Max Airstream;
    // sin flag -> Max Flare.
    {
        ScriptedRng rng({});
        BattlePokemon g = MK("charizard", "runaway", "", {"flamethrower", "airslash"}, {0, 0, 0, 252, 0, 0});
        g.gigantamaxFactor = true;
        Battle b(d, g, MK("snorlax", "runaway", "", {"splash"}), rng);
        b.Start();
        const MaxMoveInfo m0 = b.GetMaxMove(0, 0);
        const MaxMoveInfo m1 = b.GetMaxMove(0, 1);
        CHECK(m0.valid && m0.isGmax && m0.moveId == "gmaxwildfire" && m0.basePower == 130 && m0.type == "fire");
        CHECK(m1.valid && !m1.isGmax && m1.moveId == "maxairstream" && m1.basePower == 130 && m1.type == "flying");
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({});
        Battle b(d, MK("charizard", "runaway", "", {"flamethrower"}, {0, 0, 0, 252, 0, 0}),
                 MK("snorlax", "runaway", "", {"splash"}), rng);
        b.Start();
        CHECK(!b.CanGigantamax(0));
        const MaxMoveInfo m0 = b.GetMaxMove(0, 0);
        CHECK(m0.valid && !m0.isGmax && m0.moveId == "maxflare" && m0.basePower == 130);
        CHECK(rng.Empty());
    }
    // G-Max Chi Strike (Machamp): capas 1..3 en el usuario.
    {
        ScriptedRng rng({23, 15, 23, 15, 23, 15});
        Battle b(d, MK("machamp", "runaway", "", {"brickbreak", "splash"}),
                 MK("snorlax", "runaway", "", {"splash"}, {252, 0, 252, 0, 0, 4}), rng);
        b.Mutable(0).gigantamaxFactor = true;
        b.Start();
        CHECK(b.SetDynamaxChoice(0));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).gmaxChiStrikeLayers == 1 && b.Get(1).hp == 135);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).gmaxChiStrikeLayers == 2 && b.Get(1).hp == 3);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).gmaxChiStrikeLayers == 3 && b.Get(1).hp == 0 && b.Get(1).fainted);
        CHECK(rng.Empty());
    }
    // G-Max Finale (Alcremie): cura maxPS/6 (con Dynamax: 280/6 = 46) tras golpear.
    {
        ScriptedRng rng({0, 23, 15, 23, 15});
        Battle b(d, MK("alcremie", "runaway", "", {"moonblast", "splash"}),
                 MK("snorlax", "runaway", "", {"tackle", "splash"}), rng);
        b.Mutable(0).gigantamaxFactor = true;
        b.Start();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // T1 Tackle 33 -> 107/140
        CHECK(b.Get(0).hp == 107);
        CHECK(b.SetDynamaxChoice(0));
        b.ChooseMove(0, 0); // Moonblast -> G-Max Finale
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(0).stats[StatHp] == 280 && b.Get(0).hp == 260); // 214 + 46
        CHECK(rng.Empty());
    }
    // G-Max Befuddle: random(3) -> 0 slp / 1 par / 2 psn; G-Max Stun Shock: random(2) -> 0 par / 1 psn.
    {
        ScriptedRng rng({23, 15, 1, 1});
        Battle b(d, MK("butterfree", "runaway", "", {"bugbuzz", "splash"}),
                 MK("snorlax", "runaway", "", {"splash"}), rng);
        b.Mutable(0).gigantamaxFactor = true;
        b.Start();
        CHECK(b.SetDynamaxChoice(0));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::Paralysis);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({23, 15, 1});
        Battle b(d, MK("toxtricity", "runaway", "", {"thunderbolt", "splash"}),
                 MK("snorlax", "runaway", "", {"splash"}), rng);
        b.Mutable(0).gigantamaxFactor = true;
        b.Start();
        CHECK(b.SetDynamaxChoice(0));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::Poison);
        CHECK(rng.Empty());
    }
    // G-Max Resonance (Lapras): Aurora Veil en el lado propio.
    {
        ScriptedRng rng({23, 15});
        Battle b(d, MK("lapras", "runaway", "", {"icebeam", "splash"}),
                 MK("snorlax", "runaway", "", {"splash"}), rng);
        b.Mutable(0).gigantamaxFactor = true;
        b.Start();
        CHECK(b.SetDynamaxChoice(0));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.SideLayers(0, "auroraveil") == 1);
        CHECK(rng.Empty());
    }
    // G-Max Malodor / Volt Crash: estado al rival con trySetStatus silencioso.
    {
        ScriptedRng rng({23, 15});
        Battle b(d, MK("garbodor", "runaway", "", {"gunkshot", "splash"}),
                 MK("snorlax", "runaway", "", {"splash"}), rng);
        b.Mutable(0).gigantamaxFactor = true;
        b.Start();
        CHECK(b.SetDynamaxChoice(0));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::Poison);
        CHECK(rng.Empty());
    }
}

TEST(m1k_maxguard_protect_and_dynamax_items) {
    CcData& d = D();
    // Protect vs Max Strike: atraviesa al 25 % (102 -> 25; 267->242), -zbroken, y el efecto Max (Vel -1) se aplica.
    {
        ScriptedRng rng({23, 15});
        Battle b(d, MK("snorlax", "runaway", "", {"strength"}, {0, 252, 0, 0, 0, 0}),
                 MK("snorlax", "runaway", "", {"protect", "splash"}, {252, 0, 252, 0, 0, 4}), rng);
        b.Start();
        CHECK(b.SetDynamaxChoice(0));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 242);
        CHECK(b.FindEvent(EventType::ZBroken) != nullptr);
        CHECK(HasEventTextM1k(b, EventType::Volatile, "protect")); // M1l-a: escudo creado; Max lo atraviesa
        CHECK(b.Get(1).boosts[StatSpe] == -1);
        CHECK(rng.Empty());
    }
    // Max Guard bloquea Max Strike integramente (0 dano, sin -zbroken, sin efectos).
    {
        ScriptedRng rng({});
        Battle b(d, MK("snorlax", "runaway", "", {"splash"}),
                 MK("snorlax", "runaway", "", {"strength", "splash"}, {0, 252, 0, 0, 0, 4}), rng);
        b.Start();
        CHECK(b.SetDynamaxChoice(0));
        CHECK(b.SetDynamaxChoice(1));
        b.ChooseMove(0, 0); // Splash -> Max Guard
        b.ChooseMove(1, 0); // Strength -> Max Strike
        b.Step();
        CHECK(b.Get(0).hp == 470 && b.Get(1).hp == 470);
        CHECK(HasEventTextM1k(b, EventType::Activate, "maxguard"));
        CHECK(b.FindEvent(EventType::ZBroken) == nullptr);
        CHECK(rng.Empty());
    }
    // Max Knuckle contra Gengar (Fantasma, inmune a Lucha): falla por inmunidad y NO da el +1 Atk.
    {
        ScriptedRng rng({});
        Battle b(d, MK("snorlax", "runaway", "", {"brickbreak"}, {0, 252, 0, 0, 0, 0}),
                 MK("gengar", "runaway", "", {"splash"}), rng);
        b.Start();
        CHECK(b.SetDynamaxChoice(0));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 135);
        CHECK(b.Get(0).boosts[StatAtk] == 0);
        CHECK(HasEventTextM1k(b, EventType::Failed, "typeimmune"));
        CHECK(rng.Empty());
    }
    // Max Flare a traves de Protect: 25 % de 91 = 23 (235->212) y pone sol igualmente.
    {
        ScriptedRng rng({23, 15});
        Battle b(d, MK("charizard", "runaway", "", {"flamethrower"}, {0, 0, 0, 252, 0, 0}),
                 MK("snorlax", "runaway", "", {"protect"}), rng);
        b.Start();
        CHECK(b.SetDynamaxChoice(0));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 212);
        CHECK(b.CurrentWeather() == Weather::Sun);
        CHECK(b.FindEvent(EventType::ZBroken) != nullptr);
        CHECK(rng.Empty());
    }
    // Choice Band: Strength normal 94 (CB x1.5); Max Strike 102 (boost suprimido); lock ignorado/limpiado al
    // Dynamax; primer movimiento normal tras expirar vuelve a fijar el lock.
    {
        ScriptedRng rng({0, 23, 15, 23, 15, 0});
        Battle b(d, MK("snorlax", "runaway", "choiceband", {"strength", "splash"}, {0, 252, 0, 0, 0, 0}),
                 MK("snorlax", "runaway", "", {"splash"}, {252, 0, 252, 0, 0, 4}), rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // T1 Strength con Choice Band 94
        CHECK(b.Get(1).hp == 173 && b.Get(0).choiceLockSlot == 0);
        CHECK(b.SetDynamaxChoice(0));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // T2 Max Strike 102 = sin objeto
        CHECK(b.Get(1).hp == 71 && b.Get(0).choiceLockSlot == -1);
        b.ChooseMove(0, 1); // Splash -> Max Guard (permitido; el lock de Choice se ignora)
        b.ChooseMove(1, 0);
        CHECK(b.BothChosen());
        b.Step(); // T3 Max Guard
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        CHECK(b.BothChosen());
        b.Step(); // T4 Max Guard (Random(3)) + expira
        CHECK(!b.IsDynamaxed(0) && b.Get(0).choiceLockSlot == -1);
        b.ChooseMove(0, 1); // T5 primer movimiento normal con Choice: Splash fija el lock en la ranura 1
        b.ChooseMove(1, 0);
        CHECK(b.BothChosen());
        b.Step();
        CHECK(b.Get(0).choiceLockSlot == 1 && b.Get(1).hp == 71);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        CHECK(!b.BothChosen()); // Strength bloqueado por Choice
        CHECK(rng.Empty());
    }
    // Chaleco Asalto: Max Guard no disponible; Max Strike si; SpD x1.5 sigue aplicando (no se prueba dano especial aqui).
    {
        ScriptedRng rng({23, 15});
        Battle b(d, MK("snorlax", "runaway", "assaultvest", {"strength", "splash"}),
                 MK("snorlax", "runaway", "", {"splash"}, {0, 0, 0, 0, 0, 4}), rng);
        b.Start();
        CHECK(b.GetMaxMove(0, 0).valid && b.GetMaxMove(0, 0).moveId == "maxstrike");
        CHECK(!b.GetMaxMove(0, 1).valid); // estado + Chaleco Asalto -> sin Max Guard
        CHECK(b.CanDynamax(0));
        CHECK(b.SetDynamaxChoice(0));
        b.ChooseMove(0, 1); // invalido: Splash -> Max Guard deshabilitado
        b.ChooseMove(1, 0);
        CHECK(!b.BothChosen());
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        CHECK(b.BothChosen());
        b.Step();
        CHECK(b.Get(1).hp == 123); // Max Strike 112 (235->123)
        CHECK(b.Get(0).stats[StatHp] == 470);
        CHECK(rng.Empty());
    }
    // Flinch bloqueado en Dynamax: Air Slash (30 %) hace dano pero Snorlax usa Max Strike igualmente.
    {
        ScriptedRng rng({0, 23, 15, 0, 23, 15});
        Battle b(d, MK("mew", "runaway", "", {"airslash"}),
                 MK("snorlax", "runaway", "", {"strength", "splash"}), rng);
        b.Start();
        CHECK(b.SetDynamaxChoice(1));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 443); // 470 - 27
        CHECK(b.Get(0).hp == 96);  // 175 - 79 (Max Strike si se uso)
        auto ids = MoveUsedIdsM1k(b);
        CHECK(ids.size() == 2 && ids[0] == "airslash" && ids[1] == "maxstrike");
        CHECK(rng.Empty());
    }
    // Movimientos de peso y OHKO fallan contra un objetivo Dynamaxed (sin tiradas de precision).
    {
        ScriptedRng rng({23, 15});
        Battle b(d, MK("mew", "runaway", "", {"lowkick"}),
                 MK("snorlax", "runaway", "", {"strength", "splash"}), rng);
        b.Start();
        CHECK(b.SetDynamaxChoice(1));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(HasEventTextM1k(b, EventType::Failed, "dynamax"));
        CHECK(b.Get(1).hp == 470 && b.Get(0).hp == 96);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({23, 15});
        Battle b(d, MK("mew", "runaway", "", {"fissure"}),
                 MK("snorlax", "runaway", "", {"strength", "splash"}), rng);
        b.Start();
        CHECK(b.SetDynamaxChoice(1));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(HasEventTextM1k(b, EventType::Failed, "ohko"));
        CHECK(b.Get(1).hp == 470 && b.Get(0).hp == 96);
        CHECK(rng.Empty());
    }
    // Cambio voluntario termina Dynamax: 427/470 -> cambio: -end Dynamax, -heal 214/235; cupo sigue gastado.
    {
        ScriptedRng rng({0, 23, 15, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MK("snorlax", "runaway", "", {"strength", "splash"}),
                                                MK("pikachu", "runaway", "", {"splash"})},
                 std::vector<BattlePokemon>{MK("snorlax", "runaway", "", {"tackle", "splash"}, {0, 252, 0, 0, 0, 4})}, rng);
        b.Start();
        CHECK(b.SetDynamaxChoice(0));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // T1: Tackle 43 (470->427), Max Strike 112 (235->123)
        CHECK(b.Get(0).hp == 427 && b.Get(0).stats[StatHp] == 470 && b.Get(1).hp == 123);
        b.ChooseSwitch(0, 1);
        b.ChooseMove(1, 1);
        b.Step(); // T2: cambio -> termina Dynamax y cura a 214/235
        CHECK(b.Get(0).speciesId == "pikachu");
        const BattlePokemon& bench = b.TeamMember(0, 0);
        CHECK(bench.hp == 214 && bench.stats[StatHp] == 235 && !bench.dynamaxed && bench.dynamaxTurns == 0);
        const Event* de = b.FindEvent(EventType::DynamaxEnd);
        CHECK(de != nullptr && de->value == 214);
        CHECK(b.DynamaxUsed(0) && !b.CanDynamax(0) && !b.SetDynamaxChoice(0));
        CHECK(rng.Empty());
    }
    // Shedinja: no duplica PS (1/1); Max Guard funciona; al expirar sigue 1/1.
    {
        ScriptedRng rng({0, 0});
        Battle b(d, MK("shedinja", "wonderguard", "", {"splash"}),
                 MK("snorlax", "runaway", "", {"splash"}), rng);
        b.Start();
        CHECK(b.SetDynamaxChoice(0));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).dynamaxed && b.Get(0).hp == 1 && b.Get(0).stats[StatHp] == 1);
        CHECK(b.GetMaxMove(0, 0).isMaxGuard);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).dynamaxTurns == 2 && b.Get(0).hp == 1);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(!b.Get(0).dynamaxed && b.Get(0).hp == 1 && b.Get(0).stats[StatHp] == 1);
        CHECK(rng.Empty());
    }
}

TEST(m1k_dyna_sleep_and_cellzero_exclusions) {
    CcData& d = D();
    // Dynamax declarado dormido: se activa, pierde el turno, el contador avanza y dura sus 3 turnos;
    // al despertar (T4) usa Max Strike y al final del turno expira.
    {
        ScriptedRng rng({0, 2, 23, 15});
        Battle b(d, MK("mew", "runaway", "", {"spore", "splash"}),
                 MK("snorlax", "runaway", "", {"strength", "splash"}), rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // T1 Spore: sueno 4 turnos; Snorlax pierde el turno (contador 3)
        CHECK(b.Get(1).status == Status::Sleep && b.Get(1).statusCounter == 3);
        CHECK(b.SetDynamaxChoice(1));
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // T2 dormido: Dynamax se activa (470) y pierde el turno; dynamaxTurns 1
        CHECK(b.Get(1).dynamaxed && b.Get(1).hp == 470 && b.Get(1).dynamaxTurns == 1);
        CHECK(b.Get(1).status == Status::Sleep && b.Get(1).statusCounter == 2);
        CHECK(b.Get(1).pp[0] == 15); // no se desconto PP
        CHECK(b.DynamaxUsed(1));
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // T3 dormido; dynamaxTurns 2
        CHECK(b.Get(1).dynamaxed && b.Get(1).dynamaxTurns == 2 && b.Get(1).statusCounter == 1);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // T4 despierta, Max Strike (Mew 175->94), expira Dynamax al final (235/235)
        CHECK(b.Get(1).status == Status::None);
        CHECK(b.Get(0).hp == 96);
        CHECK(!b.Get(1).dynamaxed && b.Get(1).hp == 235 && b.Get(1).stats[StatHp] == 235);
        CHECK(b.FindEvent(EventType::StatusCured) != nullptr && b.FindEvent(EventType::DynamaxEnd) != nullptr);
        CHECK(rng.Empty());
    }
    // Mega bloquea Dynamax en el bando (mismo Pokemon y otro Pokemon del equipo).
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MK("beedrill", "runaway", "beedrillite", {"splash"}),
                                                MK("snorlax", "runaway", "", {"splash"})},
                 std::vector<BattlePokemon>{MK("mew", "runaway", "", {"splash"})}, rng);
        b.Start();
        CHECK(b.CanMegaEvolve(0));
        CHECK(!b.CanDynamax(0)); // porta piedra Mega
        CHECK(b.SetMegaChoice(0));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.MegaUsed(0) && b.Get(0).speciesId == "beedrillmega");
        CHECK(!b.CanDynamax(0) && !b.SetDynamaxChoice(0));
        b.ChooseSwitch(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).speciesId == "snorlax");
        CHECK(!b.CanDynamax(0) && !b.SetDynamaxChoice(0)); // megaUsed[0] bloquea Dynamax del bando
        CHECK(!b.MegaUsed(1));
        CHECK(rng.Empty());
    }
    // Dynamax bloquea Mega en el bando (otro Pokemon con piedra tras usar Dynamax).
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MK("snorlax", "runaway", "", {"splash"}),
                                                MK("beedrill", "runaway", "beedrillite", {"splash"})},
                 std::vector<BattlePokemon>{MK("mew", "runaway", "", {"splash"})}, rng);
        b.Start();
        CHECK(b.CanDynamax(0) && b.SetDynamaxChoice(0));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).dynamaxed && b.Get(0).hp == 470);
        CHECK(!b.CanTerastallize(0)); // mismo Pokemon no puede Tera mientras esta Dynamaxed
        CHECK(!b.SetTeraChoice(0, "normal"));
        b.ChooseSwitch(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).speciesId == "beedrill" && b.Get(0).hp == 140);
        CHECK(b.DynamaxUsed(0) && !b.CanMegaEvolve(0) && !b.SetMegaChoice(0)); // dynamaxUsed[0] bloquea Mega
        CHECK(b.FindEvent(EventType::DynamaxEnd) != nullptr);
        CHECK(rng.Empty());
    }
    // Tera y Dynamax no coexisten en el mismo Pokemon; otro Pokemon del bando si puede Dynamax (cupo libre).
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MK("charizard", "runaway", "", {"splash"}, {0, 0, 0, 0, 0, 0}, "Fire"),
                                                MK("snorlax", "runaway", "", {"splash"})},
                 std::vector<BattlePokemon>{MK("snorlax", "runaway", "", {"splash"})}, rng);
        b.Start();
        CHECK(b.CanDynamax(0) && b.CanTerastallize(0));
        CHECK(b.SetTeraChoice(0, "fire"));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).terastallized && b.Get(0).teraTypeActive == "fire" && b.TeraUsed(0));
        CHECK(!b.CanDynamax(0) && !b.SetDynamaxChoice(0));
        CHECK(!b.DynamaxUsed(0));
        b.ChooseSwitch(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).speciesId == "snorlax");
        CHECK(b.CanDynamax(0)); // Tera usada por el bando no impide Dynamax con otro Pokemon
        CHECK(!b.CanTerastallize(0) && !b.SetTeraChoice(0, "water")); // cupo Tera del bando gastado
        CHECK(b.SetDynamaxChoice(0));
        b.ClearGimmickChoices(0);
        CHECK(rng.Empty());
    }
    // Cristal Z bloquea Tera y Dynamax (mismo objeto); Z y Tera no coexisten; 1 Z por bando.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MK("mew", "runaway", "normaliumz", {"splash"}),
                                                MK("pikachu", "runaway", "normaliumz", {"splash"})},
                 std::vector<BattlePokemon>{MK("snorlax", "runaway", "", {"splash"})}, rng);
        b.Start();
        CHECK(b.HasAnyZMove(0) && b.CanDynamax(0) == false && b.CanTerastallize(0) == false);
        CHECK(!b.SetTeraChoice(0, "fire") && !b.SetDynamaxChoice(0));
        CHECK(b.SetZMoveChoice(0));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).boosts[StatAtk] == 3 && b.ZMoveUsed(0));
        CHECK(!b.HasAnyZMove(0) && !b.SetZMoveChoice(0));
        b.ChooseSwitch(0, 1); // Pikachu con Normalium Z en banca
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).speciesId == "pikachu");
        CHECK(!b.HasAnyZMove(0) && !b.SetZMoveChoice(0)); // cupo Z del bando gastado
        CHECK(rng.Empty());
    }
    // Validaciones de setters y tipos Tera.
    {
        ScriptedRng rng({});
        Battle b(d, MK("mew", "runaway", "", {"splash"}), MK("snorlax", "runaway", "", {"splash"}), rng);
        b.Start();
        CHECK(!b.SetMegaChoice(0));
        CHECK(!b.SetTeraChoice(0, "banana"));
        CHECK(b.SetTeraChoice(0, ""));
        b.ClearGimmickChoices(0);
        CHECK(b.SetTeraChoice(0, "STELLAR"));
        CHECK(b.SetTeraChoice(0, "fire")); // SetXChoice reemplaza la declaracion anterior (mutuamente excluyentes)
        CHECK(b.SetTeraChoice(0, "stellar"));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).terastallized && b.Get(0).teraTypeActive == "stellar");
        CHECK(rng.Empty());
    }
}

// ---------------------------------------------------------------- M1l-b: volatiles de control, Leech Seed, Curse,
// trampas parciales, Perish Song, Yawn y Destiny Bond

static bool M1lbHasEventText(const Battle& b, EventType type, const char* text) {
    for (const Event& e : b.Events()) {
        if (e.type == type && e.text == text) return true;
    }
    return false;
}

TEST(m1lb_data_and_leech_seed_basic) {
    CcData& d = D();
    // Datos M1l-b: flags.failencore, volatileStatus y objetos de las trampas parciales.
    CHECK(d.Move("encore").failEncore && d.Move("struggle").failEncore && d.Move("sleeptalk").failEncore);
    CHECK(!d.Move("tackle").failEncore && !d.Move("disable").failEncore && !d.Move("leechseed").failEncore);
    CHECK(d.Move("leechseed").accuracy == 90 && d.Move("leechseed").volatileStatus == "leechseed");
    CHECK(d.Move("curse").nonGhostTarget == "self" && d.Move("curse").volatileStatus == "curse");
    static const char* partials[10] = {"bind", "wrap", "firespin", "whirlpool", "sandtomb",
                                       "magmastorm", "thundercage", "infestation", "snaptrap", "clamp"};
    for (const char* id : partials) {
        CHECK(d.Move(id).volatileStatus == "partiallytrapped");
        CHECK(d.Move(id).IsDamaging());
    }
    CHECK(d.Move("yawn").volatileStatus == "yawn" && !d.Move("yawn").hasAccuracy);
    CHECK(d.Move("perishsong").volatileStatus.empty() && d.Move("perishsong").sound);
    CHECK(d.items.count("gripclaw") == 1 && d.items.count("bindingband") == 1);

    // Sonda m1lb_leechseed_basic: T1 Leech Seed (acc 0) y Tackle [0,23,15]: Mew 150; residual Snorlax 235-29=206,
    // Mew cura 29 (cap 175). T2 Splash: Snorlax 177 (Mew lleno: sin evento Heal). T3 Tackle y residual: Snorlax 148.
    {
        ScriptedRng rng({0, 0, 23, 15, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"leechseed", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 175 && b.Get(1).hp == 206 && b.Get(1).leechSeed && b.IsSeeded(1));
        CHECK(b.Get(0).lastTurnMoveFailed == false && b.Get(1).lastTurnMoveFailed == false);
        CHECK(M1lVolatile(b, 1, "leechseed", 1) != nullptr);
        CHECK(M1lCountText(b, EventType::Heal, "leechseed", 0) == 1);
        int healValue = -1;
        for (const Event& e : b.Events()) {
            if (e.type == EventType::Heal && e.text == "leechseed") healValue = e.value;
        }
        CHECK(healValue == 25); // curado real con tope en 175
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(0).hp == 175 && b.Get(1).hp == 177);
        CHECK(M1lCountText(b, EventType::Heal, "leechseed", 0) == 0); // Mew lleno: sin Heal nuevo
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 175 && b.Get(1).hp == 148);
        CHECK(M1lCountText(b, EventType::Heal, "leechseed", 0) == 1);
        CHECK(rng.Empty());
    }
    // Leech Seed contra tipo Planta: inmune antes de precision (sin tirada), fallido.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"leechseed", "splash"})},
                 std::vector<BattlePokemon>{Mon("bulbasaur", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(M1lFailed(b, "typeimmune", 0, "leechseed"));
        CHECK(!b.Get(1).leechSeed && b.Get(0).lastTurnMoveFailed == true);
        CHECK(rng.Empty());
    }
    // Leech Seed repetido sobre un objetivo ya sembrado: gasta precision y falla; no refresca.
    {
        ScriptedRng rng({0, 0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"leechseed", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 206 && b.Get(1).leechSeed);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(M1lFailed(b, "already", 0, "leechseed"));
        CHECK(b.Get(0).lastTurnMoveFailed == true && b.Get(1).hp == 177);
        CHECK(rng.Empty());
    }
    // Leech Seed contra sustituto: consume precision, falla (-fail) pero el movimiento cuenta exitoso (NOT_FAIL de
    // Showdown verificado: moveLastTurnResult true), sin volatil.
    {
        ScriptedRng rng({0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"splash", "leechseed"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"substitute", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).subHp == 58 && b.Get(1).hp == 177);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(M1lFailed(b, "substitute", 0, "leechseed"));
        CHECK(!b.Get(1).leechSeed && b.Get(0).lastTurnMoveFailed == false);
        CHECK(b.Get(1).subHp == 58 && b.Get(1).hp == 177);
        CHECK(rng.Empty());
    }
}

TEST(m1lb_leech_seed_interactions) {
    CcData& d = D();
    // Magic Guard en el sembrado bloquea el drenaje (sin dano ni curacion).
    {
        ScriptedRng rng({0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"leechseed", "splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "magicguard", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 235 && b.Get(1).leechSeed && b.IsSeeded(1));
        CHECK(!M1lbHasEventText(b, EventType::Damage, "leechseed"));
        CHECK(!M1lbHasEventText(b, EventType::Heal, "leechseed"));
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 235 && b.Get(0).hp == 175);
        CHECK(rng.Empty());
    }
    // Big Root en el lado que cura: 29 * 5324/4096 = 38; Mew 132 -> 170 tras T2 y tope 175 (cura 5) tras T3.
    {
        ScriptedRng rng({0, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonIt("mew", 50, "", "bigroot", {"substitute", "leechseed", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash", "tackle"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 132 && b.Get(0).subHp == 43);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step(); // Tackle de Snorlax absorbe el sustituto
        CHECK(b.Get(1).hp == 206 && b.Get(0).hp == 170);
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 177 && b.Get(0).hp == 175);
        CHECK(rng.Empty());
    }
    // Si el sembrador cambia, el nuevo activo de su lado recibe la curacion (Pikachu 59 -> 88).
    {
        ScriptedRng rng({0, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"leechseed", "splash"}), Mon("pikachu", 50, {"splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).hp == 206);
        b.ChooseSwitch(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 88 && b.Get(1).hp == 177 && b.Get(1).leechSeed);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(0).hp == 110 && b.Get(1).hp == 148);
        CHECK(rng.Empty());
    }
    // El objetivo sembrado que cambia pierde Leech Seed en silencio; el que entra no hereda nada.
    {
        ScriptedRng rng({0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"leechseed", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"}), Mon("blastoise", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 206 && b.Get(1).leechSeed);
        b.ChooseMove(0, 1);
        b.ChooseSwitch(1, 1);
        b.Step();
        CHECK(b.TeamMember(1, 0).leechSeed == false && b.Get(1).leechSeed == false);
        CHECK(b.Get(1).hp == 154 && b.Get(0).hp == 175);
        CHECK(rng.Empty());
    }
    // Rapid Spin elimina Leech Seed del usuario (y sube Velocidad +1); el residual ya no drena.
    {
        ScriptedRng rng({0, 0, 23, 15, 0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"rapidspin", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"leechseed", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // Snorlax siembra a Mew: Mew 154
        CHECK(b.Get(0).hp == 154 && b.Get(0).leechSeed);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step(); // Rapid Spin: dano 28 (Snorlax 207), +1 Vel, quita Leech Seed
        CHECK(b.Get(1).hp == 207 && b.Get(0).leechSeed == false);
        CHECK(b.Get(0).boosts[StatSpe] == 1 && b.Get(0).hp == 154);
        CHECK(M1lVolatile(b, 0, "leechseed", 0) != nullptr);
        CHECK(rng.Empty());
    }
    // Drenaje letal: el dano real se capa al PS restante (3) y cura esa misma cantidad antes de resolver el Faint.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.Mutable(0).hp = 50;
        b.Mutable(1).hp = 3;
        b.Mutable(1).leechSeed = true;
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 0 && b.Get(1).fainted && b.Get(0).hp == 53);
        CHECK(b.Winner() == 0);
        int idxDmg = -1, idxHeal = -1, idxFaint = -1;
        for (int i = 0; i < static_cast<int>(b.Events().size()); ++i) {
            const Event& e = b.Events()[i];
            if (e.type == EventType::Damage && e.text == "leechseed" && idxDmg < 0) idxDmg = i;
            if (e.type == EventType::Heal && e.text == "leechseed" && idxHeal < 0) idxHeal = i;
            if (e.type == EventType::Faint && e.side == 1 && idxFaint < 0) idxFaint = i;
        }
        CHECK(idxDmg >= 0 && idxHeal > idxDmg && idxFaint > idxHeal);
        CHECK(b.Events()[idxDmg].value == 3 && b.Events()[idxHeal].value == 3);
        CHECK(rng.Empty());
    }
}

TEST(m1lb_partial_trap_durations_and_rng) {
    CcData& d = D();
    // Sonda m1lb_bind_duration5: Bind [acc 0, crit 23, roll 15, duracion 0 -> 5]. Dano 9 (235 -> 226) y residual
    // 29: T1 197 (dur 4), T2 168 (3), T3 139 (2), T4 110 (1), T5 -end sin dano, T6 libre.
    {
        ScriptedRng rng({0, 23, 15, 0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"bind", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 197 && b.PartialTrapTurns(1) == 4 && b.PartialTrapMove(1) == "bind");
        CHECK(b.IsTrapped(1) == true && b.Get(0).lastTurnMoveFailed == false);
        CHECK(M1lActivate(b, 1, "partiallytrapped", "bind") != nullptr);
        CHECK(M1lVolatile(b, 1, "partiallytrapped", 5) != nullptr);
        const int expectHp[4] = {168, 139, 110, 110};
        const int expectTurns[4] = {3, 2, 1, 0};
        for (int i = 0; i < 4; ++i) {
            b.ChooseMove(0, 1);
            b.ChooseMove(1, 0);
            b.Step();
            CHECK(b.Get(1).hp == expectHp[i] && b.PartialTrapTurns(1) == expectTurns[i]);
        }
        CHECK(b.IsTrapped(1) == false);
        CHECK(M1lVolatile(b, 1, "partiallytrapped", 0) != nullptr);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 110);
        CHECK(rng.Empty());
    }
    // Duracion 6 (raw 1): 5 tics (T1..T5, 197/168/139/110/81) y fin en el residual T6 sin dano (81).
    {
        ScriptedRng rng({0, 23, 15, 1});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"bind", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 197 && b.PartialTrapTurns(1) == 5);
        const int expectHp[5] = {168, 139, 110, 81, 81};
        const int expectTurns[5] = {4, 3, 2, 1, 0};
        for (int i = 0; i < 5; ++i) {
            b.ChooseMove(0, 1);
            b.ChooseMove(1, 0);
            b.Step();
            CHECK(b.Get(1).hp == expectHp[i] && b.PartialTrapTurns(1) == expectTurns[i]);
        }
        CHECK(rng.Empty());
    }
    // Grip Claw: duracion 8 sin tirada Random(5,7); 7 tics (226-7*29 = 23) y -end en T8 sin dano.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonIt("mew", 50, "", "gripclaw", {"bind", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 197 && b.PartialTrapTurns(1) == 7);
        CHECK(M1lVolatile(b, 1, "partiallytrapped", 8) != nullptr);
        for (int i = 0; i < 6; ++i) {
            b.ChooseMove(0, 1);
            b.ChooseMove(1, 0);
            b.Step();
            CHECK(b.PartialTrapTurns(1) == 6 - i);
        }
        CHECK(b.Get(1).hp == 23 && b.PartialTrapTurns(1) == 1);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 23 && b.PartialTrapTurns(1) == 0 && b.IsTrapped(1) == false);
        CHECK(rng.Empty());
    }
    // Binding Band: divisor 6 -> residual floor(235/6) = 39 (T1 hit 9: 226 -> 187; T2 -> 148).
    {
        ScriptedRng rng({0, 23, 15, 0});
        Battle b(d, std::vector<BattlePokemon>{MonIt("mew", 50, "", "bindingband", {"bind", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 187);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 148);
        CHECK(rng.Empty());
    }
    // Ya atrapado: un segundo Bind hace dano pero no refresca duracion, no emite -activate y no consume Random(5,7).
    {
        ScriptedRng rng({0, 23, 15, 0, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"bind", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 197 && b.PartialTrapTurns(1) == 4);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 159 && b.PartialTrapTurns(1) == 3); // 197 - 9 - 29
        CHECK(M1lCountText(b, EventType::Activate, "partiallytrapped") == 0); // T2: no emite -activate nuevo
        CHECK(b.PartialTrapMove(1) == "bind");
        CHECK(rng.Empty());
    }
    // Objetivo debilitado por el golpe: no se aplica la trampa ni se consume Random(5,7) (cola exacta [0,23,15]).
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 100, {"bind", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 1, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 0 && b.Get(1).fainted && b.Winner() == 0);
        CHECK(b.PartialTrapTurns(1) == 0 && M1lActivate(b, 1, "partiallytrapped", "bind") == nullptr);
        CHECK(rng.Empty());
    }
}

TEST(m1lb_partial_trap_trapping_and_cleanup) {
    CcData& d = D();
    // Objetivo Fantasma: recibe el volatil y los tics de dano, pero no queda atrapado y puede cambiar.
    {
        ScriptedRng rng({0, 23, 15, 0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"infestation", "splash"})},
                 std::vector<BattlePokemon>{Mon("dragapult", 50, {"splash"}), Mon("blastoise", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 138 && b.PartialTrapTurns(1) == 4); // 163 - 5 - 20
        CHECK(b.IsTrapped(1) == false);
        b.ChooseMove(0, 1);
        b.ChooseSwitch(1, 1);
        CHECK(b.BothChosen()); // Fantasma no atrapado: el cambio voluntario es legal
        b.Step();
        CHECK(b.Get(1).hp == 154 && b.TeamMember(1, 0).partialTrapTurns == 0);
        CHECK(rng.Empty());
    }
    // Atrapado no Fantasma: el cambio voluntario se rechaza (BothChosen false); tras elegir movimiento avanza.
    {
        ScriptedRng rng({0, 23, 15, 0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"bind", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"}), Mon("blastoise", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.IsTrapped(1) == true && b.PartialTrapTurns(1) == 4);
        b.ChooseMove(0, 1);
        b.ChooseSwitch(1, 1);
        CHECK(!b.BothChosen());
        b.ChooseMove(1, 0);
        CHECK(b.BothChosen());
        b.Step();
        CHECK(b.Get(1).hp == 168 && b.IsTrapped(1) == true);
        CHECK(rng.Empty());
    }
    // Snap Trap contra Planta: Showdown 0.11.11 no tiene inmunidad Planta (golpea 5, atrapa y drena 15).
    {
        ScriptedRng rng({0, 23, 15, 0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"snaptrap", "splash"})},
                 std::vector<BattlePokemon>{Mon("bulbasaur", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 100 && b.IsTrapped(1) == true && b.PartialTrapTurns(1) == 4);
        CHECK(rng.Empty());
    }
    // La fuente sale del campo: el residual borra la trampa en silencio y no hace dano.
    {
        ScriptedRng rng({0, 23, 15, 1});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"bind", "splash"}), Mon("pikachu", 50, {"splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 197 && b.IsTrapped(1) == true);
        b.ChooseSwitch(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 197 && b.PartialTrapTurns(1) == 0 && b.IsTrapped(1) == false);
        CHECK(M1lVolatile(b, 1, "partiallytrapped", 0) != nullptr);
        CHECK(rng.Empty());
    }
    // El sustituto absorbe el golpe: no aplica la trampa ni consume duracion; el sub conserva PS.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"splash", "bind"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"substitute", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).subHp == 58 && b.Get(1).hp == 177);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).subHp < 58 && b.Get(1).subHp > 0 && b.Get(1).hp == 177);
        CHECK(b.PartialTrapTurns(1) == 0 && b.IsTrapped(1) == false);
        CHECK(M1lActivate(b, 1, "partiallytrapped", "bind") == nullptr);
        CHECK(rng.Empty());
    }
    // Rapid Spin elimina la propia trampa parcial antes del residual (no hay tick); Snorlax 226 y +1 Vel.
    {
        ScriptedRng rng({0, 23, 15, 0, 0, 23, 15, 0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"bind", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"rapidspin", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 226 && b.PartialTrapTurns(1) == 0 && b.IsTrapped(1) == false);
        CHECK(b.Get(1).boosts[StatSpe] == 1);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).hp == 226);
        CHECK(rng.Empty());
    }
    // Crear sustituto quita la propia trampa parcial en silencio; el coste 58 se descuenta y no hay tick (139).
    {
        ScriptedRng rng({0, 23, 15, 0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"bind", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"substitute", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).hp == 197 && b.PartialTrapTurns(1) == 4);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 139 && b.Get(1).subHp == 58);
        CHECK(b.PartialTrapTurns(1) == 0 && b.IsTrapped(1) == false);
        CHECK(rng.Empty());
    }
    // Magic Guard bloquea el dano residual de la trampa (no el golpe del movimiento); la trampa sigue activa.
    {
        ScriptedRng rng({0, 23, 15, 0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"bind", "splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "magicguard", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 226 && b.PartialTrapTurns(1) == 4 && b.IsTrapped(1) == true);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 226 && b.PartialTrapTurns(1) == 3);
        CHECK(rng.Empty());
    }
}

TEST(m1lb_curse_forms) {
    CcData& d = D();
    // Sonda m1lb_curse_ghost_basic: Gengar (135) usa Curse: pierde 67 (68), Snorlax maldito pierde 58 (177/119/61).
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("gengar", 50, {"curse", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        CHECK(b.Get(0).hp == 135);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 68 && b.Get(1).hp == 177 && b.Get(1).cursed && b.IsCursed(1));
        CHECK(M1lVolatile(b, 1, "curse", 1) != nullptr);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 119);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 61);
        CHECK(rng.Empty());
    }
    // Curse atraviesa sustituto (bypasssub): maldice al Pokemon, el sub queda intacto y el residual drena al Pokemon.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("gengar", 50, {"curse", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"substitute", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // Snorlax sub: 177, sub 58
        CHECK(b.Get(1).subHp == 58 && b.Get(1).hp == 177);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(0).hp == 68 && b.Get(1).cursed && b.Get(1).subHp == 58);
        CHECK(b.Get(1).hp == 119); // 177 - 58 (dano al Pokemon, no al sub)
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(M1lFailed(b, "already", 0, "curse"));
        CHECK(b.Get(0).hp == 68 && b.Get(1).hp == 61); // no vuelve a pagar PS y el residual sigue
        CHECK(rng.Empty());
    }
    // Curse Fantasma puede debilitar al usuario por el coste directo (verificado en Showdown 0.11.11).
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("gengar", 50, {"curse", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.Mutable(0).hp = 59;
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 0 && b.Get(0).fainted && b.Winner() == 1);
        CHECK(b.Get(1).cursed && b.Get(1).hp == 235);
        CHECK(rng.Empty());
    }
    // Usuario no Fantasma: +1 Atk, +1 Def, -1 Vel, consume Random(100) (selfDrops) y no aplica curse.
    {
        ScriptedRng rng({0, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"curse", "tackle"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).boosts[StatAtk] == 1 && b.Get(0).boosts[StatDef] == 1 && b.Get(0).boosts[StatSpe] == -1);
        CHECK(!b.Get(1).cursed && b.Get(0).lastTurnMoveFailed == false);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 202); // Tackle con Atk +1: 33
        CHECK(rng.Empty());
    }
    // Magic Guard bloquea el residual de Curse; el volatil sigue aplicado.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("gengar", 50, {"curse", "splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "magicguard", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 235 && b.Get(1).cursed && b.Get(0).hp == 68);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 235);
        CHECK(rng.Empty());
    }
    // Cambiar al objetivo maldito limpia Curse en silencio.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("gengar", 50, {"curse", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"}), Mon("blastoise", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 177 && b.Get(1).cursed);
        b.ChooseMove(0, 1);
        b.ChooseSwitch(1, 1);
        b.Step();
        CHECK(b.Get(1).hp == 154 && b.Get(1).cursed == false && b.TeamMember(1, 0).cursed == false);
        CHECK(rng.Empty());
    }
}

TEST(m1lb_taunt) {
    CcData& d = D();
    // Sonda m1lb_taunt_basic: Taunt (acc 0) antes de que Snorlax actue -> duracion 3; Swords Dance cant;
    // T2/T3 Tackle permitido y -end al final de T3; T4 Swords Dance libre.
    {
        ScriptedRng rng({0, 0, 23, 15, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"taunt", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"swordsdance", "tackle"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).boosts[StatAtk] == 0 && b.Get(1).tauntTurns == 2 && b.IsTaunted(1));
        CHECK(M1lFailed(b, "taunt", 1, "swordsdance"));
        CHECK(b.Get(1).lastTurnMoveFailed == true && b.Get(0).lastTurnMoveFailed == false);
        CHECK(M1lVolatile(b, 1, "taunt", 3) != nullptr);
        // Mientras dura Taunt, un movimiento de estado no es una eleccion valida.
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        CHECK(!b.BothChosen());
        b.ChooseMove(1, 1);
        CHECK(b.BothChosen());
        b.Step();
        CHECK(b.Get(0).hp == 150 && b.Get(1).tauntTurns == 1);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(0).hp == 125 && b.Get(1).tauntTurns == 0 && !b.IsTaunted(1));
        CHECK(M1lVolatile(b, 1, "taunt", 0) != nullptr);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        CHECK(b.BothChosen());
        b.Step();
        CHECK(b.Get(1).boosts[StatAtk] == 2);
        CHECK(rng.Empty());
    }
    // Ya taunted: gasta la precision y falla; no refresca duracion.
    {
        ScriptedRng rng({0, 0, 23, 15, 0, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"taunt", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"taunt", "tackle"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).hp == 235 && b.Get(0).hp == 150 && b.Get(1).tauntTurns == 2);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(M1lFailed(b, "already", 0, "taunt"));
        CHECK(b.Get(0).lastTurnMoveFailed == true && b.Get(1).tauntTurns == 1);
        CHECK(b.Get(0).hp == 125);
        CHECK(rng.Empty());
    }
    // Objetivo que ya actuo este turno: duracion 4 (bloquea T2..T4; -end al final de T4).
    {
        ScriptedRng rng({0, 23, 15, 0, 0, 23, 15, 0, 23, 15, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"tackle", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"taunt", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // Mew Tackle 22 -> Snorlax 213; Snorlax Taunt a Mew (ya actuo): dur 4
        CHECK(b.Get(1).hp == 213 && b.Get(0).tauntTurns == 3 && b.IsTaunted(0));
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        CHECK(!b.BothChosen()); // Splash (estado) bloqueado por Taunt
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        CHECK(b.BothChosen());
        b.Step();
        CHECK(b.Get(1).hp == 191 && b.Get(0).tauntTurns == 2);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).hp == 169 && b.Get(0).tauntTurns == 1);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).hp == 147 && b.Get(0).tauntTurns == 0);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        CHECK(b.BothChosen());
        b.Step();
        CHECK(rng.Empty());
    }
    // Taunt atraviesa sustituto (flags.bypasssub) y bloquea el Splash del objetivo en el mismo turno.
    {
        ScriptedRng rng({0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"splash", "taunt"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"substitute", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).subHp == 58 && b.Get(1).hp == 177);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).tauntTurns == 2 && b.IsTaunted(1) && b.Get(1).subHp == 58);
        CHECK(M1lFailed(b, "taunt", 1, "splash"));
        CHECK(b.Get(1).lastTurnMoveFailed == true);
        CHECK(rng.Empty());
    }
}

TEST(m1lb_encore) {
    CcData& d = D();
    // Sonda m1lb_encore_basic: T2 Mew Encore (acc 0) sobre Snorlax que habia elegido Splash -> usa Tackle forzado
    // (gasta SU PP); duracion 3 (T2 residual 2, T3 1, T4 -end); T5 libre.
    {
        ScriptedRng rng({0, 23, 15, 0, 0, 23, 15, 0, 23, 15, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"encore", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // T1 Snorlax Tackle: Mew 150, pp Tackle 34
        CHECK(b.Get(0).hp == 150 && b.Get(1).pp[0] == 34 && b.Get(1).lastMoveId == "tackle");
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1); // Snorlax elige Splash; Encore lo fuerza a Tackle
        b.Step();
        CHECK(b.Get(0).hp == 125);
        CHECK(b.Get(1).encoreTurns == 2 && b.EncoredMove(1) == "tackle" && b.IsEncored(1));
        CHECK(b.Get(1).pp[0] == 33 && b.Get(1).pp[1] == 40); // PP del forzado, no del elegido
        CHECK(b.Get(1).lastMoveId == "tackle");
        CHECK(M1lVolatile(b, 1, "encore", 3) != nullptr);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 100 && b.Get(1).encoreTurns == 1 && b.Get(1).pp[0] == 32);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 75 && b.Get(1).encoreTurns == 0 && b.EncoredMove(1).empty());
        CHECK(M1lVolatile(b, 1, "encore", 0) != nullptr);
        // Mientras Encore esta activo, otro movimiento es una eleccion invalida.
        // (comprobado en el bloque siguiente con Encore activo)
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).lastMoveId == "splash" && b.Get(1).pp[1] == 39);
        CHECK(rng.Empty());
    }
    // Duracion 4 si el objetivo ya actuo: Encore de Snorlax lento sobre Mew (T2) -> ed 3,2,1 y -end en T5.
    {
        ScriptedRng rng({0, 23, 15, 0, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"tackle", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"encore", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step(); // T1 Mew Tackle: Snorlax 213
        CHECK(b.Get(1).hp == 213);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // T2 Mew Splash (ya actuo), Snorlax Encore: dur 4 -> ed 3 tras residual
        CHECK(b.Get(0).encoreTurns == 3 && b.EncoredMove(0) == "splash" && b.Get(0).lastMoveId == "splash");
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        CHECK(!b.BothChosen()); // Tackle no es el movimiento forzado (Splash)
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        CHECK(b.BothChosen());
        b.Step();
        CHECK(b.Get(0).encoreTurns == 2);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(0).encoreTurns == 1);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(0).encoreTurns == 0 && M1lVolatile(b, 0, "encore", 0) != nullptr);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        CHECK(b.BothChosen());
        b.Step();
        CHECK(b.Get(1).hp == 191);
        CHECK(rng.Empty());
    }
    // Fallos de Encore: sin ultimo movimiento (gasta precision), y ultimo movimiento con flags.failencore
    // (Sleep Talk: failEncore en datos). Ambos fallan (-fail) y cuentan como fallidos.
    {
        ScriptedRng rng({0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"encore", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(M1lFailed(b, "encore", 0, "encore"));
        CHECK(b.Get(0).lastTurnMoveFailed == true && !b.Get(1).encoreTurns);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 5, {"sleeptalk", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"encore", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0); // Mew Sleep Talk (sin efecto modelado; fija lastMoveId aunque falle en Showdown)
        b.ChooseMove(1, 1);
        b.Step(); // Snorlax mas rapido: Splash; Mew Sleep Talk
        CHECK(b.Get(0).lastMoveId == "sleeptalk");
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // Snorlax Encore (acc 0) falla por failencore del ultimo movimiento de Mew
        CHECK(M1lFailed(b, "encore", 1, "encore"));
        CHECK(b.Get(1).lastTurnMoveFailed == true && !b.Get(0).encoreTurns);
        CHECK(rng.Empty());
    }
    // Encore atraviesa sustituto; cambiar al objetivo lo limpia en silencio.
    {
        ScriptedRng rng({0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"splash", "encore"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"substitute", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step(); // T2 Snorlax Splash (lastMove); sub 58 intacto
        CHECK(b.Get(1).subHp == 58 && b.Get(1).lastMoveId == "splash");
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step(); // T3 Mew Encore (acc 0) atraviesa el sub
        CHECK(b.Get(1).encoreTurns == 2 && b.EncoredMove(1) == "splash" && b.Get(1).subHp == 58);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({0, 23, 15, 0, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"encore", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"}), Mon("blastoise", 50, {"splash"})},
                 rng);
        b.Start();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step(); // T2 Encore + Tackle forzado
        CHECK(b.Get(1).encoreTurns == 2);
        b.ChooseMove(0, 1);
        b.ChooseSwitch(1, 1);
        CHECK(b.BothChosen());
        b.Step();
        CHECK(b.Get(1).speciesId == "blastoise" && b.TeamMember(1, 0).encoreTurns == 0);
        CHECK(rng.Empty());
    }
}

TEST(m1lb_disable_and_torment) {
    CcData& d = D();
    // Sonda m1lb_disable_basic: Disable (acc 0) sobre Snorlax que habia usado Tackle y elige Tackle: cant Disable
    // en T2 (dur 4 -> residual 3); T3/T4/T5 bloqueado; -end al final de T5; T6 libre.
    {
        ScriptedRng rng({0, 23, 15, 0, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"disable", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // T1 Tackle: Mew 150
        CHECK(b.Get(0).hp == 150 && b.Get(1).lastMoveId == "tackle");
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // T2 Disable: cant Tackle
        CHECK(M1lFailed(b, "disable", 1, "tackle"));
        CHECK(b.Get(1).disableTurns == 3 && b.DisabledMove(1) == "tackle" && b.IsDisabled(1));
        CHECK(b.Get(1).lastTurnMoveFailed == true && b.Get(0).hp == 150);
        CHECK(M1lVolatile(b, 1, "disable", 4) != nullptr);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        CHECK(!b.BothChosen()); // Tackle deshabilitado no es eleccion valida
        b.ChooseMove(1, 1);
        CHECK(b.BothChosen());
        b.Step();
        CHECK(b.Get(1).disableTurns == 2);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).disableTurns == 1);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).disableTurns == 0 && b.DisabledMove(1).empty());
        CHECK(M1lVolatile(b, 1, "disable", 0) != nullptr);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        CHECK(b.BothChosen());
        b.Step();
        CHECK(b.Get(0).hp == 125);
        CHECK(rng.Empty());
    }
    // Objetivo que ya actuo: duracion 5 (sin duration-- en onStart): ed 4 tras residual T1, -end al final de T5.
    {
        ScriptedRng rng({0, 23, 15, 0, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"tackle", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"disable", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // T1 Mew Tackle 22 (Snorlax 213); Snorlax Disable (Mew ya actuo): 5 -> residual 4
        CHECK(b.Get(1).hp == 213 && b.Get(0).disableTurns == 4 && b.DisabledMove(0) == "tackle");
        for (int i = 0; i < 4; ++i) {
            b.ChooseMove(0, 1);
            b.ChooseMove(1, 1);
            b.Step();
        }
        CHECK(b.Get(0).disableTurns == 0 && M1lVolatile(b, 0, "disable", 0) != nullptr);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        CHECK(b.BothChosen());
        b.Step();
        CHECK(b.Get(1).hp == 191);
        CHECK(rng.Empty());
    }
    // Disable sin ultimo movimiento: gasta la precision y falla.
    {
        ScriptedRng rng({0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"disable", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(M1lFailed(b, "disable", 0, "disable"));
        CHECK(b.Get(0).lastTurnMoveFailed == true && !b.Get(0).disableTurns);
        CHECK(rng.Empty());
    }
    // Torment: no tiene BeforeMove -> el Tackle ya elegido en el mismo turno se ejecuta; T2 Tackle deshabilitado
    // (Splash), T3 Splash deshabilitado (Tackle); persiste hasta cambiar.
    {
        ScriptedRng rng({0, 0, 23, 15, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"torment", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // T1 Torment acc 0; Snorlax Tackle se ejecuta igualmente -> Mew 150
        CHECK(b.Get(0).hp == 150 && b.Get(1).torment && b.HasTorment(1));
        CHECK(b.Get(1).lastMoveId == "tackle");
        CHECK(M1lVolatile(b, 1, "torment", 1) != nullptr);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        CHECK(!b.BothChosen()); // Tackle = lastMove deshabilitado
        b.ChooseMove(1, 1);
        CHECK(b.BothChosen());
        b.Step();
        CHECK(b.Get(1).lastMoveId == "splash");
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        CHECK(!b.BothChosen()); // Splash = lastMove deshabilitado
        b.ChooseMove(1, 0);
        CHECK(b.BothChosen());
        b.Step();
        CHECK(b.Get(0).hp == 125);
        CHECK(rng.Empty());
    }
    // Torment repetido: gasta precision y falla; un movimiento distinto sigue permitido. Cambiar limpia Torment.
    {
        ScriptedRng rng({0, 0, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"torment", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash", "tackle"}), Mon("blastoise", 50, {"splash"})},
                 rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // T1 Torment; Snorlax Splash
        CHECK(b.Get(1).torment && b.Get(1).lastMoveId == "splash");
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step(); // T2 Torment falla (acc 0); Snorlax Tackle permitido -> Mew 150
        CHECK(M1lFailed(b, "already", 0, "torment"));
        CHECK(b.Get(0).lastTurnMoveFailed == true && b.Get(0).hp == 150);
        b.ChooseMove(0, 1);
        b.ChooseSwitch(1, 1);
        CHECK(b.BothChosen());
        b.Step();
        CHECK(b.Get(1).speciesId == "blastoise" && b.TeamMember(1, 0).torment == false);
        CHECK(rng.Empty());
    }
}

TEST(m1lb_imprison) {
    CcData& d = D();
    // Sonda m1lb_imprison_basic: Imprison (self, sin RNG); el Tackle ya elegido por Snorlax se bloquea en BeforeMove;
    // despues, los movimientos que Mew conoce no son elecciones validas para Snorlax.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"imprison", "tackle", "splash", "protect"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "swordsdance", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).imprison && b.HasImprison(0));
        CHECK(M1lVolatile(b, 0, "imprison", 1) != nullptr);
        CHECK(M1lFailed(b, "imprison", 1, "tackle"));
        CHECK(b.Get(1).lastTurnMoveFailed == true && b.Get(1).boosts[StatAtk] == 0);
        // Imprison bloquea Tackle y Splash, pero no Swords Dance (Mew no lo conoce).
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 0);
        CHECK(!b.BothChosen());
        b.ChooseMove(1, 2);
        CHECK(!b.BothChosen());
        b.ChooseMove(1, 1);
        CHECK(b.BothChosen());
        b.Step();
        CHECK(b.Get(1).boosts[StatAtk] == 2);
        CHECK(rng.Empty());
    }
    // Imprison bloquea tambien movimientos de estado compartidos (cant con el movimiento elegido).
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"imprison", "swordsdance"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"swordsdance", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(M1lFailed(b, "imprison", 1, "swordsdance"));
        CHECK(b.Get(1).boosts[StatAtk] == 0 && b.Get(1).lastTurnMoveFailed == true);
        b.ChooseMove(0, 1); // Mew Swords Dance (no le afecta el Imprison propio)
        b.ChooseMove(1, 1); // Splash no lo conoce Mew -> permitido
        CHECK(b.BothChosen());
        b.Step();
        CHECK(b.Get(0).boosts[StatAtk] == 2 && b.Get(1).lastTurnMoveFailed == false);
        CHECK(rng.Empty());
    }
    // Al cambiar el usuario de Imprison se limpia en silencio y el rival recupera sus movimientos.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"imprison", "tackle"}), Mon("pikachu", 50, {"splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step(); // T1 Snorlax Splash (permitido: Mew no conoce Splash)
        CHECK(b.Get(1).lastTurnMoveFailed == false && b.Get(0).imprison);
        b.ChooseSwitch(0, 1);
        b.ChooseMove(1, 1);
        CHECK(b.BothChosen());
        b.Step(); // T2 Mew -> Pikachu; Snorlax Splash
        CHECK(b.Get(0).speciesId == "pikachu" && !b.HasImprison(0) && b.TeamMember(0, 0).imprison == false);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        CHECK(b.BothChosen());
        b.Step(); // T3 Snorlax Tackle permitido de nuevo
        CHECK(b.Get(0).hp == 59); // Pikachu 110 - 51
        CHECK(rng.Empty());
    }
    // Reutilizar Imprison falla (-fail) y no consume RNG.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"imprison", "tackle"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.HasImprison(0));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(M1lFailed(b, "already", 0, "imprison"));
        CHECK(b.Get(0).lastTurnMoveFailed == true && b.HasImprison(0));
        CHECK(rng.Empty());
    }
}

TEST(m1lb_perish_song) {
    CcData& d = D();
    // Sonda m1lb_perishsong_both_faint: T1 Perish Song da perish3 a ambos y -fieldactivate; residual T1 perish3,
    // T2 perish2, T3 perish1, T4 perish0 y ambos caen (en el motor v0: empate sin ganador).
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"perishsong", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.PerishTurns(0) == 3 && b.PerishTurns(1) == 3);
        CHECK(M1lVolatile(b, 0, "perish3", 3) != nullptr && M1lVolatile(b, 1, "perish3", 3) != nullptr);
        CHECK(M1lActivate(b, 0, "perishsong", "perishsong") != nullptr);
        CHECK(b.Get(0).lastTurnMoveFailed == false);
        // T2 -> perish2 (dur 3->2), T3 -> perish1 (2->1), T4 -> perish0 (1->0) y ambos caen.
        for (int turn = 0; turn < 3; ++turn) {
            b.ChooseMove(0, 1);
            b.ChooseMove(1, 0);
            b.Step();
            if (turn == 0) {
                CHECK(b.PerishTurns(0) == 2 && b.PerishTurns(1) == 2);
                CHECK(M1lCountText(b, EventType::Volatile, "perish2", 0) == 1);
                CHECK(M1lCountText(b, EventType::Volatile, "perish2", 1) == 1);
            } else if (turn == 1) {
                CHECK(b.PerishTurns(0) == 1 && b.PerishTurns(1) == 1);
                CHECK(M1lCountText(b, EventType::Volatile, "perish1", 0) == 1);
                CHECK(M1lCountText(b, EventType::Volatile, "perish1", 1) == 1);
            } else {
                CHECK(b.Get(0).fainted && b.Get(1).fainted && b.Get(0).hp == 0 && b.Get(1).hp == 0);
                CHECK(b.Winner() == -1); // v0: equipo contra equipo agotado, sin ganador
                CHECK(M1lCountText(b, EventType::Volatile, "perish0", 0) == 1);
                CHECK(M1lCountText(b, EventType::Volatile, "perish0", 1) == 1);
                CHECK(M1lCountText(b, EventType::Faint, "", 0) == 1);
                CHECK(M1lCountText(b, EventType::Faint, "", 1) == 1);
            }
        }
        CHECK(rng.Empty());
    }
    // Soundproof rival: solo el usuario recibe perish (el rival se salva); el usuario cae en T4 y gana el rival.
    // Soundproof en el propio usuario no lo protege de su Perish Song (target === source).
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"perishsong", "splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "soundproof", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.PerishTurns(0) == 3 && b.PerishTurns(1) == 0);
        CHECK(M1lFailed(b, "abilityimmune", 0, "perishsong"));
        for (int i = 0; i < 3; ++i) {
            b.ChooseMove(0, 1);
            b.ChooseMove(1, 0);
            b.Step();
        }
        CHECK(b.Get(0).fainted && !b.Get(1).fainted && b.Winner() == 1);
        CHECK(b.Get(1).hp == 235);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MonAb("mew", 50, "soundproof", {"perishsong", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.PerishTurns(0) == 3 && b.PerishTurns(1) == 3);
        CHECK(rng.Empty());
    }
    // Repetir Perish Song cuando ambos ya lo tienen falla (-fail) y no reinicia contadores.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"perishsong", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // T1: perishTurns 3 tras residual
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // T2: Perish Song falla; el residual emite perish2 y deja turns 2
        CHECK(M1lFailed(b, "perishsong", 0, "perishsong"));
        CHECK(b.Get(0).lastTurnMoveFailed == true);
        CHECK(b.PerishTurns(0) == 2 && b.PerishTurns(1) == 2);
        CHECK(M1lCountText(b, EventType::Volatile, "perish2", 0) == 1);
        CHECK(M1lCountText(b, EventType::Volatile, "perish2", 1) == 1);
        CHECK(rng.Empty());
    }
    // Cambiar de ambos activos limpia perishsong (no caen tras T4); Perish Song atraviesa sustituto.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"perishsong", "splash"}), Mon("pikachu", 50, {"splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"}), Mon("blastoise", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.PerishTurns(0) == 3 && b.PerishTurns(1) == 3);
        b.ChooseSwitch(0, 1);
        b.ChooseSwitch(1, 1);
        b.Step();
        CHECK(b.Get(0).speciesId == "pikachu" && b.Get(1).speciesId == "blastoise");
        CHECK(b.TeamMember(0, 0).perishTurns == 0 && b.TeamMember(1, 0).perishTurns == 0);
        for (int i = 0; i < 3; ++i) {
            b.ChooseMove(0, 0);
            b.ChooseMove(1, 0);
            b.Step();
        }
        CHECK(!b.Get(0).fainted && !b.Get(1).fainted && b.Winner() == -1);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"splash", "perishsong"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"substitute", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).subHp == 58);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.PerishTurns(0) == 3 && b.PerishTurns(1) == 3 && b.Get(1).subHp == 58);
        CHECK(rng.Empty());
    }
}

TEST(m1lb_yawn) {
    CcData& d = D();
    // Sonda m1lb_yawn_basic: Yawn (accuracy true: sin tirada) da yawn (dur 2); residual T1 deja dur 1; al final de T2
    // -end silencioso + slp con Random(2,5) raw 0 -> 2; T3 duerme (counter 2->1, cant slp); T4 despierta y actua.
    {
        ScriptedRng rng({0, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"yawn", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).yawnTurns == 1 && b.YawnTurns(1) == 1);
        CHECK(M1lVolatile(b, 1, "yawn", 2) != nullptr);
        CHECK(b.Get(1).status == Status::None && b.Get(0).lastTurnMoveFailed == false);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).status == Status::Sleep && b.Get(1).statusCounter == 2);
        CHECK(b.Get(1).yawnTurns == 0 && M1lVolatile(b, 1, "yawn", 0) != nullptr);
        CHECK(rng.Remaining() == 3); // la tirada de T4 sigue en cola
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::Sleep && b.Get(1).statusCounter == 1);
        CHECK(M1lFailed(b, "asleep", 1, "tackle"));
        CHECK(b.Get(0).hp == 175);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::None && b.Get(0).hp == 150);
        CHECK(M1lCountText(b, EventType::StatusCured, "", 1) >= 1);
        CHECK(rng.Empty());
    }
    // Ya con estado primario: Yawn falla sin tiradas (accuracy true).
    {
        ScriptedRng rng({0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"willowisp", "yawn", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::Burn && b.Get(1).hp == 221);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(M1lFailed(b, "yawn", 0, "yawn"));
        CHECK(b.Get(0).lastTurnMoveFailed == true && b.Get(1).yawnTurns == 0);
        CHECK(b.Get(1).hp == 207);
        CHECK(rng.Empty());
    }
    // Si el objetivo recibe estado antes del final de Yawn, el trySetStatus final falla en silencio (sin Random(2,5)).
    {
        ScriptedRng rng({0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"yawn", "willowisp", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).status == Status::Burn && b.Get(1).yawnTurns == 0);
        CHECK(b.Get(1).hp == 221); // solo burn (14)
        CHECK(M1lVolatile(b, 1, "yawn", 0) != nullptr);
        CHECK(rng.Empty());
    }
    // Cambiar al objetivo limpia yawn (no se duerme); repetir Yawn sobre yawn activo falla pero el residual duerme.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"yawn", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"}), Mon("blastoise", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).yawnTurns == 1);
        b.ChooseMove(0, 1);
        b.ChooseSwitch(1, 1);
        b.Step();
        CHECK(b.Get(1).speciesId == "blastoise" && b.Get(1).status == Status::None);
        CHECK(b.TeamMember(1, 0).yawnTurns == 0);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"yawn", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(M1lFailed(b, "yawn", 0, "yawn"));
        CHECK(b.Get(0).lastTurnMoveFailed == true);
        CHECK(b.Get(1).status == Status::Sleep && b.Get(1).statusCounter == 2); // el residual T2 si duerme
        CHECK(rng.Empty());
    }
    // Protect bloquea Yawn (estado con flags.protect): NOT_FAIL, sin volatil y sin contar como fallido para el atacante.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"yawn", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"protect", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(M1lActivate(b, 1, "protect", "yawn") != nullptr);
        CHECK(b.Get(1).yawnTurns == 0 && b.Get(1).status == Status::None);
        CHECK(b.Get(0).lastTurnMoveFailed == false);
        CHECK(rng.Empty());
    }
    // Sustituto bloquea Yawn (sin bypasssub), sin tirada de precision (accuracy true) y cuenta exitoso (NOT_FAIL).
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"splash", "yawn"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"substitute", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(M1lFailed(b, "substitute", 0, "yawn"));
        CHECK(b.Get(1).yawnTurns == 0 && b.Get(1).subHp == 58);
        CHECK(b.Get(0).lastTurnMoveFailed == false);
        CHECK(rng.Empty());
    }
    // Habilidades que bloquean Yawn (onTryAddVolatile): avisan, no aplican volatil y el movimiento cuenta exitoso.
    static const char* yawnAbilities[4] = {"insomnia", "vitalspirit", "sweetveil", "purifyingsalt"};
    for (const char* ab : yawnAbilities) {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"yawn", "splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, ab, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(M1lFailed(b, "abilityimmune", 0, "yawn"));
        CHECK(b.Get(1).yawnTurns == 0 && b.Get(1).status == Status::None);
        CHECK(b.Get(0).lastTurnMoveFailed == false);
        CHECK(rng.Empty());
    }
    // Terrenos: Electric Terrain (grounded) bloquea el volatil de Yawn y el movimiento falla; Misty Terrain deja
    // aplicar yawn pero el trySetStatus del residual falla en silencio (sin sueno y sin Random(2,5)).
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"electricterrain", "yawn", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.CurrentTerrain() == Terrain::Electric);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(M1lFailed(b, "electricterrain", 0, "yawn"));
        CHECK(b.Get(1).yawnTurns == 0 && b.Get(0).lastTurnMoveFailed == true);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"mistyterrain", "yawn", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).yawnTurns == 1);
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).yawnTurns == 0 && b.Get(1).status == Status::None);
        CHECK(rng.Empty());
    }
}

TEST(m1lb_destiny_bond) {
    CcData& d = D();
    // Sonda m1lb_destinybond_same_turn: Mew L20 (76 PS) usa Destiny Bond y Snorlax L50 lo debilita con Tackle
    // critico el mismo turno: DB se activa y arrastra a Snorlax (motor v0: ambos debilitados -> sin ganador).
    {
        ScriptedRng rng({0, 0, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 20, {"destinybond", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        CHECK(b.Get(0).stats[StatHp] == 76);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 0 && b.Get(0).fainted && b.Get(1).hp == 0 && b.Get(1).fainted);
        CHECK(b.Winner() == -1);
        CHECK(M1lVolatile(b, 0, "destinybond", 1) != nullptr);
        CHECK(M1lActivate(b, 0, "destinybond", "tackle") != nullptr);
        // Orden: Faint Mew -> Activate Destiny Bond -> Faint Snorlax.
        int iFaint0 = -1, iAct = -1, iFaint1 = -1;
        for (int i = 0; i < static_cast<int>(b.Events().size()); ++i) {
            const Event& e = b.Events()[i];
            if (e.type == EventType::Faint && e.side == 0 && iFaint0 < 0) iFaint0 = i;
            if (e.type == EventType::Activate && e.text == "destinybond" && iAct < 0) iAct = i;
            if (e.type == EventType::Faint && e.side == 1 && iFaint1 < 0) iFaint1 = i;
        }
        CHECK(iFaint0 >= 0 && iAct > iFaint0 && iFaint1 > iAct);
        CHECK(rng.Empty());
    }
    // Usar otro movimiento quita Destiny Bond antes de atacar: el golpe letal posterior ya no arrastra al rival.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 5, {"destinybond", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.HasDestinyBond(0) && M1lVolatile(b, 0, "destinybond", 1) != nullptr);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(!b.HasDestinyBond(0) && M1lVolatile(b, 0, "destinybond", 0) != nullptr);
        CHECK(b.Get(0).hp == 26 && b.Get(1).hp == 235);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).fainted && !b.Get(1).fainted && b.Get(1).hp == 235 && b.Winner() == 1);
        CHECK(M1lActivate(b, 0, "destinybond", "tackle") == nullptr);
        CHECK(rng.Empty());
    }
    // Reusar Destiny Bond con el volatil activo lo quita y falla (-fail, sin [still] visible pero fallido).
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 5, {"destinybond", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.HasDestinyBond(0));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(M1lFailed(b, "destinybond", 0, "destinybond"));
        CHECK(!b.HasDestinyBond(0) && b.Get(0).lastTurnMoveFailed == true);
        CHECK(M1lVolatile(b, 0, "destinybond", 0) != nullptr);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).fainted && !b.Get(1).fainted && b.Winner() == 1);
        CHECK(M1lActivate(b, 0, "destinybond", "tackle") == nullptr);
        CHECK(rng.Empty());
    }
    // Abortar antes de moverse (dormido) tambien quita Destiny Bond (onMoveAborted).
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"destinybond", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.HasDestinyBond(0));
        b.Mutable(0).status = Status::Sleep;
        b.Mutable(0).statusCounter = 2;
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).status == Status::Sleep && b.Get(0).statusCounter == 1);
        CHECK(M1lFailed(b, "asleep", 0, "splash"));
        CHECK(!b.HasDestinyBond(0));
        CHECK(rng.Empty());
    }
    // Autogolpe de confusion: no es un movimiento rival (effect no es Move); Mew cae y Snorlax sobrevive.
    {
        ScriptedRng rng({0, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"destinybond", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.HasDestinyBond(0));
        b.Mutable(0).hp = 1;
        b.Mutable(0).confused = true;
        b.Mutable(0).confusionTime = 2;
        // T2 confusion: Random(100)=0 -> autogolpe, Random(16)=15; el dano lo debilita (sin DB).
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).fainted && !b.Get(1).fainted && b.Get(1).hp == 235 && b.Winner() == 1);
        CHECK(M1lActivate(b, 0, "destinybond", "confusion") == nullptr);
        CHECK(!b.HasDestinyBond(0));
        CHECK(rng.Empty());
    }
}

TEST(m1lb_destiny_bond_multihit_and_cleanup) {
    CcData& d = D();
    // Multi-golpe: Bullet Seed letal en el primer golpe dispara DB y corta el bucle (solo 1 critico/roll consumidos).
    {
        ScriptedRng rng({0, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"bulletseed", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"destinybond", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // T1: Mew Splash, Snorlax Destiny Bond
        CHECK(b.HasDestinyBond(1));
        b.Mutable(1).hp = 5;
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step(); // T2: Bullet Seed letal en el primer golpe -> DB arrastra a Mew y corta el 2o golpe
        CHECK(b.Get(1).fainted && b.Get(0).fainted);
        CHECK(M1lActivate(b, 1, "destinybond", "bulletseed") != nullptr);
        CHECK(b.Winner() == -1);
        CHECK(rng.Empty());
    }
    // Al cambiar el usuario se limpia Destiny Bond en silencio.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"destinybond", "splash"}), Mon("pikachu", 50, {"splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.HasDestinyBond(0));
        b.ChooseSwitch(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.TeamMember(0, 0).destinyBond == false && !b.HasDestinyBond(0));
        CHECK(rng.Empty());
    }
}

// ---------------------------------------------------------------- serializacion (M1n-a)

// Helpers de JSON para mutar instantaneas en los tests de corrupcion.
static Json TNum(double v) { Json j; j.type = Json::Type::Number; j.num = v; return j; }
static Json TStr(std::string s) { Json j; j.type = Json::Type::String; j.str = std::move(s); return j; }
static Json TBool(bool b) { Json j; j.type = Json::Type::Bool; j.b = b; return j; }
static Json TNull() { return Json{}; }
static Json TArr() { Json j; j.type = Json::Type::Array; return j; }
static Json TObj() { Json j; j.type = Json::Type::Object; return j; }

static bool SameBattlePokemon(const BattlePokemon& a, const BattlePokemon& b) {
    if (a.speciesId != b.speciesId || a.level != b.level || a.natureId != b.natureId) return false;
    if (a.moveIds != b.moveIds || a.iv != b.iv || a.ev != b.ev) return false;
    for (int i = 0; i < StatCount; ++i) {
        if (a.stats[i] != b.stats[i]) return false;
    }
    if (a.hp != b.hp) return false;
    for (int i = 0; i < 4; ++i) {
        if (a.pp[i] != b.pp[i]) return false;
    }
    if (a.status != b.status || a.statusCounter != b.statusCounter) return false;
    for (int i = 0; i < BoostCount; ++i) {
        if (a.boosts[i] != b.boosts[i] || a.mirrorHerbBoosts[i] != b.mirrorHerbBoosts[i]) return false;
    }
    return a.fainted == b.fainted && a.confused == b.confused && a.confusionTime == b.confusionTime &&
           a.flinch == b.flinch && a.timesAttacked == b.timesAttacked && a.abilityId == b.abilityId &&
           a.itemId == b.itemId && a.choiceLockSlot == b.choiceLockSlot &&
           a.newlySwitched == b.newlySwitched && a.hurtThisTurn == b.hurtThisTurn &&
           a.hitByFoeThisTurn == b.hitByFoeThisTurn && a.lastTurnMoveFailed == b.lastTurnMoveFailed &&
           a.happiness == b.happiness && a.swordBoostUsed == b.swordBoostUsed &&
           a.shieldBoostUsed == b.shieldBoostUsed && a.syrupUsed == b.syrupUsed &&
           a.focusEnergy == b.focusEnergy && a.gemActive == b.gemActive &&
           a.micleBerry == b.micleBerry && a.micleBerryTurns == b.micleBerryTurns &&
           a.mirrorHerbReady == b.mirrorHerbReady && a.metronomeLastMove == b.metronomeLastMove &&
           a.metronomeCount == b.metronomeCount && a.subHp == b.subHp && a.protectKind == b.protectKind &&
           a.stallTurns == b.stallTurns && a.stallCounter == b.stallCounter && a.lastMoveId == b.lastMoveId &&
           a.activeTurns == b.activeTurns && a.leechSeed == b.leechSeed &&
           a.partialTrapTurns == b.partialTrapTurns && a.partialTrapMove == b.partialTrapMove &&
           a.partialTrapDivisor == b.partialTrapDivisor && a.partialTrapSourceSide == b.partialTrapSourceSide &&
           a.partialTrapSourceTeam == b.partialTrapSourceTeam && a.baseSpeciesId == b.baseSpeciesId &&
           a.megaFormId == b.megaFormId && a.teraType == b.teraType && a.teraTypeActive == b.teraTypeActive &&
           a.terastallized == b.terastallized && a.megad == b.megad && a.primal == b.primal &&
           a.gigantamaxFactor == b.gigantamaxFactor && a.dynamaxed == b.dynamaxed && a.dynamaxTurns == b.dynamaxTurns &&
           a.dynamaxLevel == b.dynamaxLevel && a.baseMaxHp == b.baseMaxHp && a.stellarBoosted == b.stellarBoosted &&
           a.gmaxChiStrikeLayers == b.gmaxChiStrikeLayers && a.followMe == b.followMe && a.tailwind == b.tailwind &&
           a.lastMoveBaseId == b.lastMoveBaseId && a.lastMoveWasZ == b.lastMoveWasZ && a.lastMoveWasMax == b.lastMoveWasMax &&
           a.cursed == b.cursed && a.tauntTurns == b.tauntTurns && a.encoreMoveId == b.encoreMoveId &&
           a.encoreTurns == b.encoreTurns && a.disableMoveId == b.disableMoveId && a.disableTurns == b.disableTurns &&
           a.torment == b.torment && a.imprison == b.imprison && a.perishTurns == b.perishTurns &&
           a.yawnTurns == b.yawnTurns && a.destinyBond == b.destinyBond &&
           a.stockpileLayers == b.stockpileLayers && a.stockpileDefDebt == b.stockpileDefDebt &&
           a.stockpileSpdDebt == b.stockpileSpdDebt && a.counterArmed == b.counterArmed &&
           a.counterDamage == b.counterDamage && a.counterHasTarget == b.counterHasTarget &&
           a.mirrorCoatArmed == b.mirrorCoatArmed && a.mirrorCoatDamage == b.mirrorCoatDamage &&
           a.mirrorCoatHasTarget == b.mirrorCoatHasTarget && a.lastDamagedByDamage == b.lastDamagedByDamage &&
           a.lastDamagedByThisTurn == b.lastDamagedByThisTurn && a.flingPending == b.flingPending &&
           a.activeMoveActions == b.activeMoveActions && a.focusPunch == b.focusPunch &&
           a.focusPunchLost == b.focusPunchLost && a.chillyPrepare == b.chillyPrepare &&
           a.forceSwitchFlag == b.forceSwitchFlag &&
           a.lastTurnMoveSucceeded == b.lastTurnMoveSucceeded;
}

static bool SameEvent(const Event& a, const Event& b) {
    return a.type == b.type && a.side == b.side && a.otherSide == b.otherSide && a.moveId == b.moveId &&
           a.value == b.value && a.mult == b.mult && a.status == b.status && a.stat == b.stat && a.text == b.text;
}

static bool SameEvents(const std::vector<Event>& a, const std::vector<Event>& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (!SameEvent(a[i], b[i])) return false;
    }
    return true;
}

static bool RestoreThrows(const CcData& d, const Json& root, IBattleRng& rng, const std::string& expectedSubstr = "") {
    bool threw = false;
    std::string msg;
    try {
        Battle b = Battle::Restore(d, JsonToString(root), rng);
        (void)b;
    } catch (const std::exception& e) {
        threw = true;
        msg = e.what();
    }
    if (!threw) {
        std::printf("  (Restore no lanzo excepcion; se esperaba contener: %s)\n", expectedSubstr.c_str());
        return false;
    }
    if (!expectedSubstr.empty() && msg.find(expectedSubstr) == std::string::npos) {
        std::printf("  (mensaje inesperado: %s; se esperaba contener: %s)\n", msg.c_str(), expectedSubstr.c_str());
        return false;
    }
    return true;
}

// Eleccion determinista para continuar batallas en los tests de round-trip: usa movimientos validos
// (respeta choiceLockSlot y PP > 0) y, si hay que reemplazar/pivotar, el primer miembro vivo de la banca.
static bool SaveChooseSide(Battle& b, int s, int variant, int step) {
    const BattlePokemon& p = b.Get(s);
    if (p.fainted) return false;
    int slot = -1;
    if (p.choiceLockSlot >= 0 && !p.moveIds[p.choiceLockSlot].empty()) {
        slot = p.choiceLockSlot;
    } else {
        for (int k = 0; k < 4; ++k) {
            const int idx = (step + s * 2 + variant + k) % 4;
            if (!p.moveIds[idx].empty() && p.pp[idx] > 0) { slot = idx; break; }
        }
    }
    if (slot < 0) {
        for (int k = 0; k < 4; ++k) {
            if (!p.moveIds[k].empty()) { slot = k; break; }
        }
    }
    if (slot < 0) return false;
    b.ChooseMove(s, slot);
    return true;
}

static void SaveAutoChoose(Battle& b, int variant, int step) {
    if (b.Winner() >= 0) return;
    if (b.NeedsReplacement(0) || b.NeedsReplacement(1)) {
        for (int s = 0; s < 2; ++s) {
            if (!b.NeedsReplacement(s)) continue;
            for (int i = 0; i < b.TeamSize(s); ++i) {
                if (i != b.ActiveIndex(s) && !b.TeamMember(s, i).fainted) { b.ChooseSwitch(s, i); break; }
            }
        }
        return;
    }
    if (b.NeedsPivotSwitch(0) || b.NeedsPivotSwitch(1)) {
        for (int s = 0; s < 2; ++s) {
            if (!b.NeedsPivotSwitch(s)) continue;
            for (int i = 0; i < b.TeamSize(s); ++i) {
                if (i != b.ActiveIndex(s) && !b.TeamMember(s, i).fainted) { b.ChooseSwitch(s, i); break; }
            }
        }
        return;
    }
    for (int s = 0; s < 2; ++s) {
        if (SaveChooseSide(b, s, variant, step)) continue;
        for (int i = 0; i < b.TeamSize(s); ++i) {
            if (i != b.ActiveIndex(s) && !b.TeamMember(s, i).fainted) { b.ChooseSwitch(s, i); break; }
        }
    }
}

TEST(json_dump_roundtrip) {
    Json j = TObj();
    j.obj["b"] = TArr();
    j.obj["b"].arr.push_back(TNum(1));
    j.obj["b"].arr.push_back(TBool(true));
    j.obj["b"].arr.push_back(TNull());
    j.obj["b"].arr.push_back(TStr("x\"y\\z\n\t\xC3\xA9"));
    j.obj["a"] = TNum(42);
    j.obj["c"] = TNum(-2.5);
    const std::string s = JsonToString(j);
    CHECK(s.rfind("{\"a\":42,\"b\":[1,true,null,", 0) == 0);
    CHECK(s.find("\"c\":-2.5}") != std::string::npos);
    const Json r = ParseJson(s);
    CHECK(r.At("a").AsInt() == 42);
    CHECK(r.At("c").AsNumber() == -2.5);
    const std::vector<Json>& arr = r.At("b").AsArray();
    CHECK(arr.size() == 4);
    CHECK(arr[0].IsNumber() && arr[0].AsNumber() == 1.0);
    CHECK(arr[1].IsBool() && arr[1].AsBool());
    CHECK(arr[2].IsNull());
    CHECK(arr[3].AsString() == "x\"y\\z\n\t\xC3\xA9");

    const std::string weird = "a\"b\\c\bd\fe\nf\rg\th\x01i\x1Fj\xC3\xB1\xE2\x9C\x93";
    CHECK(ParseJson(JsonToString(TStr(weird))).AsString() == weird);
    const std::string ctrlDump = JsonToString(TStr(std::string("a\x01\n", 3)));
    CHECK(ctrlDump == "\"a\\u0001\\n\"");

    CHECK(JsonToString(TNum(0)) == "0");
    CHECK(JsonToString(TNum(-7)) == "-7");
    CHECK(JsonToString(TNum(9007199254740992.0)) == "9007199254740992");
    CHECK(ParseJson(JsonToString(TNum(1.25))).AsNumber() == 1.25);
    CHECK(ParseJson(JsonToString(TNum(1e-9))).AsNumber() == 1e-9);
    CHECK(ParseJson(JsonToString(TNum(-123456.789))).AsNumber() == -123456.789);

    Json o = TObj();
    o.obj["z"] = TNum(1);
    o.obj["a"] = TNum(2);
    o.obj["m"] = TNum(3);
    CHECK(JsonToString(o) == "{\"a\":2,\"m\":3,\"z\":1}");
    CHECK(JsonToString(TArr()) == "[]");
    CHECK(JsonToString(TObj()) == "{}");

    const std::string pretty = JsonToString(j, true);
    CHECK(pretty.find('\n') != std::string::npos);
    CHECK(JsonToString(ParseJson(pretty)) == s);
    CHECK(JsonToString(TArr(), true) == "[]");
    CHECK(JsonToString(TObj(), true) == "{}");

    bool threw = false;
    try { JsonToString(TNum(std::numeric_limits<double>::infinity())); } catch (const std::exception&) { threw = true; }
    CHECK(threw);
    threw = false;
    try { JsonToString(TNum(std::numeric_limits<double>::quiet_NaN())); } catch (const std::exception&) { threw = true; }
    CHECK(threw);
    threw = false;
    try { Json bad; bad.type = static_cast<Json::Type>(99); JsonToString(bad); } catch (const std::exception&) { threw = true; }
    CHECK(threw);
}

TEST(prng_state_get_set) {
    Prng a(12345);
    for (int i = 0; i < 100; ++i) a.Random(1000);
    Prng b(1);
    b.SetState(a.State());
    for (int i = 0; i < 100; ++i) {
        const int va = a.Random(1000);
        const int vb = b.Random(1000);
        CHECK(va == vb);
    }
    CHECK(a.State() == b.State());
    const uint64_t saved = b.State();
    Prng c(5);
    c.SetState(saved);
    for (int i = 0; i < 50; ++i) {
        const int va = b.Random(2, 100);
        const int vb = c.Random(2, 100);
        CHECK(va == vb);
        const bool ca = b.RandomChance(1, 4);
        const bool cb = c.RandomChance(1, 4);
        CHECK(ca == cb);
    }
    const uint64_t before = c.State();
    bool threw = false;
    bool invalidArg = false;
    try {
        c.SetState(0);
    } catch (const std::invalid_argument&) {
        threw = true;
        invalidArg = true;
    } catch (const std::exception&) {
        threw = true;
    }
    CHECK(threw && invalidArg);
    CHECK(c.State() == before);
    Prng z(0);
    Prng def;
    CHECK(z.State() != 0 && def.State() != 0);
    for (int i = 0; i < 20; ++i) {
        const int v1 = z.Random(100);
        const int v2 = def.Random(100);
        CHECK(v1 == v2);
    }
    CHECK(z.State() == def.State());
}

TEST(rng_state_roundtrip) {
    Prng p(42);
    Prng p2(7);
    for (int i = 0; i < 10; ++i) p.Random(100);
    RngState st;
    CHECK(p.GetRngState(st));
    CHECK(st.kind == "prng" && st.prngState == p.State() && st.scriptValues.empty() && st.scriptOverdraws == 0);
    CHECK(p2.SetRngState(st));
    CHECK(p2.State() == p.State());
    for (int i = 0; i < 50; ++i) {
        const int va = p.Random(500);
        const int vb = p2.Random(500);
        CHECK(va == vb);
    }
    // Estado con bit alto (se serializa como hex de 16 digitos, sin perder precision)
    p2.SetState(0xFEDCBA9876543210ull);
    RngState high;
    CHECK(p2.GetRngState(high) && high.prngState == 0xFEDCBA9876543210ull);

    ScriptedRng s({1, 2, 3, 4, 5, 6});
    s.Random(10);
    RngState ss;
    CHECK(s.GetRngState(ss));
    CHECK(ss.kind == "scripted" && ss.scriptValues.size() == 5 && ss.scriptOverdraws == 0);
    CHECK((ss.scriptValues == std::vector<int>{2, 3, 4, 5, 6}));
    // tipo cruzado falla sin tocar el RNG
    const uint64_t p2State = p2.State();
    CHECK(!p2.SetRngState(ss));
    CHECK(p2.State() == p2State);
    const size_t sRemBefore = s.Remaining();
    CHECK(!s.SetRngState(st));
    CHECK(s.Remaining() == sRemBefore && s.Overdraws() == 0);
    CHECK(sRemBefore == 5);

    // Cola vacia con overdraws > 0 se conserva (Empty() sigue false)
    ScriptedRng e({5});
    CHECK(e.Random(10) == 5);
    CHECK(e.Empty());
    CHECK(e.Random(10) == 0);
    CHECK(!e.Empty() && e.Remaining() == 0 && e.Overdraws() == 1);
    RngState es;
    CHECK(e.GetRngState(es));
    CHECK(es.kind == "scripted" && es.scriptValues.empty() && es.scriptOverdraws == 1);
    ScriptedRng e2({9});
    CHECK(e2.SetRngState(es));
    CHECK(e2.Remaining() == 0 && e2.Overdraws() == 1 && !e2.Empty());
    CHECK(e2.Random(10) == 0 && e2.Overdraws() == 2);

    // Estados invalidos rechazados sin modificar
    RngState bad;
    bad.kind = "prng";
    bad.prngState = 0;
    CHECK(!p2.SetRngState(bad));
    CHECK(p2.State() == p2State);
    bad.kind = "scripted";
    bad.scriptOverdraws = -1;
    CHECK(!e2.SetRngState(bad));
    CHECK(e2.Overdraws() == 2);
    bad.kind = "otro";
    CHECK(!p2.SetRngState(bad));
    CHECK(!e2.SetRngState(bad));

    // RemainingValues / SetValues
    ScriptedRng q({9, 8, 7});
    CHECK(q.Random(100) == 9);
    CHECK((q.RemainingValues() == std::vector<int>{8, 7}));
    q.SetValues({1, 2, 3, 4}, 2);
    CHECK(q.Remaining() == 4 && q.Overdraws() == 2 && !q.Empty());
    bool threw = false;
    try { q.SetValues({1}, -1); } catch (const std::invalid_argument&) { threw = true; } catch (const std::exception&) { threw = true; }
    CHECK(threw);
    CHECK(q.Remaining() == 4 && q.Overdraws() == 2);
    q.SetValues({});
    CHECK(q.Remaining() == 0 && q.Overdraws() == 0 && q.Empty());
}

TEST(save_initial_and_determinism) {
    CcData& d = D();
    CHECK(!d.showdownVersion.empty());
    Prng rng(20261222);
    Battle b(d, std::vector<BattlePokemon>{Mon("pikachu", 50, {"thunderbolt", "quickattack"})},
             std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
    b.Start();
    const std::string s1 = b.Serialize();
    const std::string s2 = b.Serialize();
    CHECK(s1 == s2);
    const Json root = ParseJson(s1);
    CHECK(root.At("format").AsString() == "cellzero.battle");
    CHECK(root.At("version").AsInt() == 1);
    CHECK(root.At("turn").AsInt() == 0 && root.At("winner").AsInt() == -1);
    CHECK(root.At("engine").At("showdown").AsString() == d.showdownVersion);
    if (d.dataHash.empty()) CHECK(!root.At("engine").Has("dataHash"));
    else CHECK(root.At("engine").At("dataHash").AsString() == d.dataHash);
    CHECK(root.At("weather").AsString() == "" && root.At("weatherTurns").AsInt() == 0);
    CHECK(root.At("terrain").AsString() == "" && root.At("terrainTurns").AsInt() == 0);
    CHECK(root.At("active").AsArray().size() == 2 && root.At("active").AsArray()[0].AsInt() == 0);
    CHECK(root.At("chosen").AsArray().size() == 2);
    CHECK(root.At("chosen").AsArray()[0].At("kind").AsString() == "none" && root.At("chosen").AsArray()[0].At("index").AsInt() == -1);
    CHECK(root.At("pendingMove").AsArray().size() == 2 && root.At("turnMoveResult").AsArray().size() == 2);
    CHECK(root.At("pivot").At("pending").AsBool() == false && root.At("pivot").At("side").AsInt() == -1);
    CHECK(root.At("rng").At("kind").AsString() == "prng");
    CHECK(root.At("rng").At("state").AsString().size() == 16);

    const std::vector<std::string> expectedOrder = {
        "actionSelfSwitch", "actionSelfSwitchKind", "actionSelfSwitchMoveId", "active", "chosen", "dynamaxUsed", "engine",
        "extremeWeatherSource", "format", "megaUsed", "partyOrder", "pendingGimmick", "pendingMove", "pendingMoveIdx",
        "pivot", "queueWillAct", "rng", "sides", "team", "teraUsed", "terrain", "terrainTurns", "turn", "turnMoveResult",
        "version", "weather", "weatherTurns", "winner", "zMoveUsed"};
    std::vector<std::string> actualOrder;
    for (const auto& kv : root.obj) actualOrder.push_back(kv.first);
    CHECK(actualOrder == expectedOrder);

    Prng rng2(999);
    Battle r = Battle::Restore(d, s1, rng2);
    CHECK(r.Serialize() == s1);
    CHECK(rng2.State() == rng.State());
    CHECK(r.Events().empty());
    CHECK(r.TurnCount() == 0 && r.Winner() == -1 && r.TeamSize(0) == 1 && r.TeamSize(1) == 1);
    CHECK(r.TeamMember(0, 0).speciesId == "pikachu" && r.TeamMember(0, 0).stats[StatHp] == 110);
    CHECK(SameBattlePokemon(r.TeamMember(0, 0), b.TeamMember(0, 0)));
    CHECK(SameBattlePokemon(r.TeamMember(1, 0), b.TeamMember(1, 0)));

    // ScriptedRng: mismo round-trip y cola intacta
    ScriptedRng srng({0, 1, 15, 99});
    Battle sb(d, std::vector<BattlePokemon>{Mon("pikachu", 50, {"thunderbolt"})},
              std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle"})}, srng);
    sb.Start();
    const std::string ss = sb.Serialize();
    const Json sroot = ParseJson(ss);
    CHECK(sroot.At("rng").At("kind").AsString() == "scripted");
    CHECK(sroot.At("rng").At("values").AsArray().size() == 4);
    CHECK(sroot.At("rng").At("overdraws").AsInt() == 0);
    ScriptedRng srng2({});
    Battle sr = Battle::Restore(d, ss, srng2);
    CHECK(sr.Serialize() == ss);
    CHECK(srng2.Remaining() == 4 && srng2.Overdraws() == 0 && !srng2.Empty());
    CHECK((srng2.RemainingValues() == std::vector<int>{0, 1, 15, 99}));

    // Prng con bit alto: hex de 16 digitos y mismas tiradas tras restaurar
    Prng hi(1);
    hi.SetState(0xFEDCBA9876543210ull);
    Battle hb(d, std::vector<BattlePokemon>{Mon("pikachu", 50, {"tackle"})},
              std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, hi);
    hb.Start();
    const std::string hs = hb.Serialize();
    CHECK(ParseJson(hs).At("rng").At("state").AsString() == "fedcba9876543210");
    Prng hi2(2);
    Battle hr = Battle::Restore(d, hs, hi2);
    CHECK(hi2.State() == 0xFEDCBA9876543210ull);
    for (int i = 0; i < 20; ++i) {
        const int va = hi.Random(1000);
        const int vb = hi2.Random(1000);
        CHECK(va == vb);
    }

    // RNG no serializable: ni Serialize ni Restore lo aceptan
    struct OpaqueRng : IBattleRng {
        int Random(int from, int to = -1) override {
            (void)from;
            (void)to;
            return 0;
        }
    };
    OpaqueRng opaque;
    Battle ob(d, std::vector<BattlePokemon>{Mon("pikachu", 50, {"tackle"})},
              std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, opaque);
    ob.Start();
    bool threw = false;
    try { ob.Serialize(); } catch (const std::exception&) { threw = true; }
    CHECK(threw);
    threw = false;
    try { Battle rr = Battle::Restore(d, s1, opaque); (void)rr; } catch (const std::exception&) { threw = true; }
    CHECK(threw);
}

TEST(save_roundtrip_prng_continues_identically) {
    CcData& d = D();
    auto makeTeams = [&]() {
        std::vector<BattlePokemon> t0 = {
            MonIt("mew", 50, "", "choiceband", {"psychic", "tackle", "stealthrock", "swordsdance"}),
            MonIt("snorlax", 50, "", "leftovers", {"bodyslam", "earthquake", "rest", "splash"}),
            MonIt("ninetales", 50, "", "heatrock", {"sunnyday", "flamethrower", "willowisp", "reflect"})};
        std::vector<BattlePokemon> t1 = {
            MonIt("blastoise", 50, "", "leftovers", {"surf", "toxic", "rapidspin", "lightscreen"}),
            MonIt("snorlax", 50, "", "chestoberry", {"bodyslam", "rest", "splash", "earthquake"}),
            MonIt("skarmory", 50, "", "leftovers", {"spikes", "stealthrock", "toxic", "tackle"})};
        return std::make_pair(std::move(t0), std::move(t1));
    };
    auto [t0, t1] = makeTeams();
    Prng rng(20261222);
    Battle b(d, std::move(t0), std::move(t1), rng);
    b.Start();
    for (int step = 0; step < 2; ++step) {
        SaveAutoChoose(b, 0, step);
        CHECK(b.BothChosen());
        b.Step();
    }
    CHECK(b.Winner() == -1);
    const std::string snap = b.Serialize();

    std::vector<std::vector<Event>> eventsA;
    for (int step = 0; step < 3; ++step) {
        SaveAutoChoose(b, 0, step + 2);
        CHECK(b.BothChosen());
        b.Step();
        eventsA.push_back(b.Events());
    }
    const std::string finalA = b.Serialize();
    const uint64_t stateA = rng.State();

    Prng rngR(999);
    Battle r = Battle::Restore(d, snap, rngR);
    CHECK(r.Serialize() == snap);
    for (int step = 0; step < 3; ++step) {
        SaveAutoChoose(r, 0, step + 2);
        CHECK(r.BothChosen());
        r.Step();
        CHECK(SameEvents(r.Events(), eventsA[step]));
    }
    CHECK(r.Serialize() == finalA);
    CHECK(rngR.State() == stateA);
    CHECK(r.Winner() == b.Winner() && r.TurnCount() == b.TurnCount());

    // Rama distinta (cambio voluntario en el primer paso de la continuacion): dos restauraciones de la misma
    // instantanea con PRNG distinto deben evolucionar identicas (mismas elecciones, eventos, estado y RNG).
    Prng rngB1(111);
    Prng rngB2(222);
    Battle b1 = Battle::Restore(d, snap, rngB1);
    Battle b2 = Battle::Restore(d, snap, rngB2);
    for (int step = 0; step < 3; ++step) {
        for (Battle* pb : {&b1, &b2}) {
            if (step == 0 && !pb->NeedsReplacement(0) && !pb->NeedsReplacement(1) &&
                !pb->NeedsPivotSwitch(0) && !pb->NeedsPivotSwitch(1)) {
                int bench = -1;
                for (int i = 0; i < pb->TeamSize(0); ++i) {
                    if (i != pb->ActiveIndex(0) && !pb->TeamMember(0, i).fainted) { bench = i; break; }
                }
                if (bench >= 0) {
                    pb->ChooseSwitch(0, bench);
                    if (!SaveChooseSide(*pb, 1, 1, 0)) {
                        for (int i = 0; i < pb->TeamSize(1); ++i) {
                            if (i != pb->ActiveIndex(1) && !pb->TeamMember(1, i).fainted) { pb->ChooseSwitch(1, i); break; }
                        }
                    }
                } else {
                    SaveAutoChoose(*pb, 1, step);
                }
            } else {
                SaveAutoChoose(*pb, 1, step);
            }
            CHECK(pb->BothChosen());
            pb->Step();
        }
        CHECK(SameEvents(b1.Events(), b2.Events()));
    }
    CHECK(b1.Serialize() == b2.Serialize());
    CHECK(rngB1.State() == rngB2.State());
}

TEST(save_roundtrip_scripted_continues_identically) {
    CcData& d = D();
    auto makeTeams = [&]() {
        return std::make_pair(
            std::vector<BattlePokemon>{
                MonIt("mew", 50, "", "leftovers", {"psychic", "tackle", "stealthrock", "swordsdance"}),
                MonIt("snorlax", 50, "", "leftovers", {"bodyslam", "earthquake", "rest", "splash"})},
            std::vector<BattlePokemon>{
                MonIt("blastoise", 50, "", "leftovers", {"surf", "toxic", "rapidspin", "lightscreen"}),
                MonIt("snorlax", 50, "", "chestoberry", {"bodyslam", "rest", "splash", "earthquake"})});
    };
    auto buildValues = [](int n) {
        std::vector<int> v;
        v.reserve(static_cast<size_t>(n));
        for (int i = 0; i < n; ++i) v.push_back((i * 37 + 11) % 100);
        return v;
    };
    // 1) Medir el consumo exacto de 5 turnos con una cola sobrada (mismos valores que la partida real).
    const std::vector<int> big = buildValues(4000);
    int consumed = 0;
    {
        auto [t0, t1] = makeTeams();
        ScriptedRng rng(big);
        Battle b(d, std::move(t0), std::move(t1), rng);
        b.Start();
        for (int step = 0; step < 5; ++step) {
            SaveAutoChoose(b, 2, step);
            CHECK(b.BothChosen());
            b.Step();
        }
        CHECK(rng.Overdraws() == 0);
        CHECK(b.Winner() == -1);
        consumed = static_cast<int>(big.size() - rng.Remaining());
        CHECK(consumed > 0 && consumed < static_cast<int>(big.size()));
    }
    // 2) Partida con la cola exacta: 2 turnos -> snapshot -> 3 turnos en original y restaurado.
    const std::vector<int> vals(big.begin(), big.begin() + consumed);
    auto [u0, u1] = makeTeams();
    ScriptedRng rng(vals);
    Battle b(d, std::move(u0), std::move(u1), rng);
    b.Start();
    for (int step = 0; step < 2; ++step) {
        SaveAutoChoose(b, 2, step);
        CHECK(b.BothChosen());
        b.Step();
    }
    CHECK(!rng.Empty() && rng.Remaining() > 0);
    const std::string snap = b.Serialize();
    const Json root = ParseJson(snap);
    CHECK(root.At("rng").At("kind").AsString() == "scripted");
    CHECK(root.At("rng").At("values").AsArray().size() == rng.Remaining());
    CHECK(root.At("rng").At("overdraws").AsInt() == 0);
    {
        const std::vector<int> remValues = rng.RemainingValues();
        bool remOk = remValues.size() == root.At("rng").At("values").AsArray().size();
        for (size_t i = 0; remOk && i < remValues.size(); ++i) {
            if (root.At("rng").At("values").AsArray()[i].AsInt() != remValues[i]) remOk = false;
            if (remValues[i] != vals[consumed - static_cast<int>(remValues.size()) + static_cast<int>(i)]) remOk = false;
        }
        CHECK(remOk);
    }
    std::vector<std::vector<Event>> evs;
    for (int step = 0; step < 3; ++step) {
        SaveAutoChoose(b, 2, step + 2);
        CHECK(b.BothChosen());
        b.Step();
        evs.push_back(b.Events());
    }
    CHECK(rng.Empty());
    const std::string finalSnap = b.Serialize();
    CHECK(rng.Remaining() == 0 && rng.Overdraws() == 0);

    ScriptedRng rngR({});
    Battle r = Battle::Restore(d, snap, rngR);
    CHECK(r.Serialize() == snap);
    CHECK(rngR.Remaining() == root.At("rng").At("values").AsArray().size() && rngR.Overdraws() == 0);
    for (int step = 0; step < 3; ++step) {
        SaveAutoChoose(r, 2, step + 2);
        CHECK(r.BothChosen());
        r.Step();
        CHECK(SameEvents(r.Events(), evs[step]));
    }
    CHECK(rngR.Empty());
    CHECK(rngR.Remaining() == rng.Remaining() && rngR.Overdraws() == rng.Overdraws());
    CHECK(r.Serialize() == finalSnap);

    // 3) Overdraws: cola vacia -> overdraws se conservan en el snapshot y al restaurar (Empty() sigue false).
    auto [w0, w1] = makeTeams();
    ScriptedRng wrng({});
    Battle w(d, std::move(w0), std::move(w1), wrng);
    w.Start();
    SaveAutoChoose(w, 2, 0);
    CHECK(w.BothChosen());
    w.Step();
    CHECK(wrng.Overdraws() > 0 && wrng.Remaining() == 0 && !wrng.Empty());
    const std::string wsnap = w.Serialize();
    const Json wroot = ParseJson(wsnap);
    CHECK(wroot.At("rng").At("overdraws").AsInt() == wrng.Overdraws());
    CHECK(wroot.At("rng").At("values").AsArray().empty());
    ScriptedRng wrngR({});
    Battle wr = Battle::Restore(d, wsnap, wrngR);
    CHECK(wr.Serialize() == wsnap);
    CHECK(wrngR.Overdraws() == wrng.Overdraws() && wrngR.Empty() == wrng.Empty() && !wrngR.Empty());
    const int beforeOver = wrng.Overdraws();
    CHECK(wrngR.Random(5) == 0);
    CHECK(wrngR.Overdraws() == beforeOver + 1);
}

TEST(save_roundtrip_preserves_all_fields) {
    CcData& d = D();
    ScriptedRng rng(std::vector<int>(200, 0));
    Battle b(d,
             std::vector<BattlePokemon>{Mon("mew", 50, {"stickyweb", "spikes", "stealthrock", "toxicspikes"}),
                                        MonAb("blastoise", 50, "electricsurge", {"reflect", "lightscreen", "sunnyday", "tackle"})},
             std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
    b.Start();
    // T1-T7: las 4 trampas en lado 1 en orden no alfabetico [stickyweb, spikes, stealthrock, toxicspikes]
    b.ChooseMove(0, 0); b.ChooseMove(1, 0); b.Step();
    for (int k = 0; k < 3; ++k) { b.ChooseMove(0, 1); b.ChooseMove(1, 0); b.Step(); }
    b.ChooseMove(0, 2); b.ChooseMove(1, 0); b.Step();
    for (int k = 0; k < 2; ++k) { b.ChooseMove(0, 3); b.ChooseMove(1, 0); b.Step(); }
    CHECK(b.TurnCount() == 7);
    CHECK(b.SideLayers(1, "stickyweb") == 1 && b.SideLayers(1, "spikes") == 3);
    CHECK(b.SideLayers(1, "stealthrock") == 1 && b.SideLayers(1, "toxicspikes") == 2);

    // T8: entra Blastoise (Electric Surge -> Electric Terrain 5); T9 Reflect; T10 Light Screen; T11 Sunny Day
    b.ChooseSwitch(0, 1); b.ChooseMove(1, 0); b.Step();
    CHECK(b.Get(0).speciesId == "blastoise" && b.CurrentTerrain() == Terrain::Electric && b.TerrainTurnsLeft() > 0);
    b.ChooseMove(0, 0); b.ChooseMove(1, 0); b.Step();
    b.ChooseMove(0, 1); b.ChooseMove(1, 0); b.Step();
    b.ChooseMove(0, 2); b.ChooseMove(1, 0); b.Step();
    CHECK(b.TurnCount() == 11);
    CHECK(b.CurrentWeather() == Weather::Sun && b.WeatherTurnsLeft() > 0);
    CHECK(b.CurrentTerrain() == Terrain::Electric && b.TerrainTurnsLeft() > 0);
    CHECK(b.SideConditionTurnsLeft(0, "reflect") > 0 && b.SideConditionTurnsLeft(0, "lightscreen") > 0);

    // T12: Snorlax a 1 PS y Tackle lo debilita -> winner = 0 (sin residual: clima/terreno/pantallas no bajan)
    b.Mutable(1).hp = 1;
    b.ChooseMove(0, 3); b.ChooseMove(1, 0); b.Step();
    CHECK(b.Get(1).fainted && b.Get(1).hp == 0 && b.Winner() == 0 && b.TurnCount() == 12);

    // Estado no por defecto en TODOS los campos de los activos (Blastoise aleatorio y Snorlax debilitado).
    BattlePokemon& p0 = b.Mutable(0);
    p0.status = Status::Burn;
    p0.statusCounter = 3;
    const int boosts0[BoostCount] = {0, -2, 1, 3, -1, 4, -3, 2};
    const int mirror0[BoostCount] = {0, 1, 2, 3, 4, 5, 6, 5};
    for (int i = 0; i < BoostCount; ++i) { p0.boosts[i] = boosts0[i]; p0.mirrorHerbBoosts[i] = mirror0[i]; }
    p0.confused = true;
    p0.confusionTime = 2;
    p0.flinch = true;
    p0.timesAttacked = 4;
    p0.abilityId = "torrent";
    p0.itemId = "choiceband";
    p0.choiceLockSlot = 0;
    p0.newlySwitched = true;
    p0.hurtThisTurn = true;
    p0.hitByFoeThisTurn = true;
    p0.lastTurnMoveFailed = true;
    p0.lastTurnMoveSucceeded = true;
    p0.happiness = 37;
    p0.swordBoostUsed = true;
    p0.shieldBoostUsed = true;
    p0.syrupUsed = true;
    p0.focusEnergy = true;
    p0.gemActive = true;
    p0.micleBerry = true;
    p0.micleBerryTurns = 1;
    p0.mirrorHerbReady = true;
    p0.metronomeLastMove = "tackle";
    p0.metronomeCount = 3;
    p0.subHp = 17;
    p0.protectKind = "kingsshield";
    p0.stallTurns = 2;
    p0.stallCounter = 9;
    p0.lastMoveId = "tackle";
    p0.activeTurns = 5;
    p0.leechSeed = true;
    p0.partialTrapTurns = 4;
    p0.partialTrapMove = "bind";
    p0.partialTrapDivisor = 6;
    p0.partialTrapSourceSide = 1;
    p0.partialTrapSourceTeam = 0;
    p0.pp[0] = 7; p0.pp[1] = 9; p0.pp[2] = 4; p0.pp[3] = 11;
    // M1k: Tera activo, Mega, Dynamax con turnos restantes, PS maximos efectivos 284 (= floor(154*37/20)),
    // Tera Stellar parcial, G-Max Chi Strike, followMe, tailwind y tracking de ultimo movimiento.
    p0.baseSpeciesId = "blastoise";
    p0.megaFormId = "blastoisemega";
    p0.teraType = "water";
    p0.terastallized = true;
    p0.teraTypeActive = "water";
    p0.megad = true;
    p0.primal = false;
    p0.gigantamaxFactor = true;
    p0.dynamaxed = true;
    p0.dynamaxTurns = 2;
    p0.dynamaxLevel = 7;
    p0.baseMaxHp = 154;
    p0.stats[StatHp] = 284;
    p0.hp = 200;
    p0.stellarBoosted[0] = true;
    p0.stellarBoosted[5] = true;
    p0.stellarBoosted[18] = true;
    p0.gmaxChiStrikeLayers = 2;
    p0.followMe = true;
    p0.tailwind = true;
    p0.lastMoveBaseId = "tackle";
    p0.lastMoveWasZ = true;
    p0.lastMoveWasMax = false;
    // M1l-b: volatiles de control, Curse, Perish Song, Yawn y Destiny Bond.
    p0.cursed = true;
    p0.tauntTurns = 3;
    p0.encoreMoveId = "tackle";
    p0.encoreTurns = 2;
    p0.disableMoveId = "reflect";
    p0.disableTurns = 4;
    p0.torment = true;
    p0.imprison = true;
    p0.perishTurns = 3;
    p0.yawnTurns = 1;
    p0.destinyBond = true;
    // M1l-d: Stockpile, Counter/Mirror Coat armados, ultimo dano rival del turno y Fling pendiente.
    p0.stockpileLayers = 2;
    p0.stockpileDefDebt = -1;
    p0.stockpileSpdDebt = -2;
    p0.counterArmed = true;
    p0.counterDamage = 44;
    p0.counterHasTarget = true;
    p0.mirrorCoatArmed = true;
    p0.mirrorCoatDamage = 30;
    p0.mirrorCoatHasTarget = false;
    p0.lastDamagedByDamage = 22;
    p0.lastDamagedByThisTurn = true;
    p0.flingPending = true;
    // M1l-e: contador de acciones, focuspunch/chilly prepare y phazing pendiente.
    p0.activeMoveActions = 4;
    p0.focusPunch = true;
    p0.focusPunchLost = true;
    p0.chillyPrepare = true;
    p0.forceSwitchFlag = true;

    BattlePokemon& p1 = b.Mutable(1);
    p1.status = Status::BadlyPoisoned;
    p1.statusCounter = 9;
    const int boosts1[BoostCount] = {0, 5, -4, 2, -3, 1, -1, -5};
    const int mirror1[BoostCount] = {0, 5, 4, 3, 2, 1, 1, 6};
    for (int i = 0; i < BoostCount; ++i) { p1.boosts[i] = boosts1[i]; p1.mirrorHerbBoosts[i] = mirror1[i]; }
    p1.confused = true;
    p1.confusionTime = 1;
    p1.flinch = false;
    p1.timesAttacked = 9;
    p1.abilityId = "thickfat";
    p1.itemId = "chestoberry";
    p1.choiceLockSlot = 1;
    p1.newlySwitched = true;
    p1.hurtThisTurn = true;
    p1.hitByFoeThisTurn = true;
    p1.lastTurnMoveFailed = true;
    p1.happiness = 13;
    p1.swordBoostUsed = true;
    p1.shieldBoostUsed = true;
    p1.syrupUsed = true;
    p1.focusEnergy = true;
    p1.gemActive = true;
    p1.micleBerry = true;
    p1.micleBerryTurns = 2;
    p1.mirrorHerbReady = true;
    p1.metronomeLastMove = "splash";
    p1.metronomeCount = 7;
    p1.subHp = 0;
    p1.protectKind = "endure";
    p1.stallTurns = 1;
    p1.stallCounter = 3;
    p1.lastMoveId = "splash";
    p1.activeTurns = 3;
    p1.leechSeed = true;
    p1.partialTrapTurns = 2;
    p1.partialTrapMove = "wrap";
    p1.partialTrapDivisor = 8;
    p1.partialTrapSourceSide = 0;
    p1.partialTrapSourceTeam = 0;
    p1.pp[0] = 3;
    // M1k en el debilitado: valores alternativos (sin Dynamax, Tera configurado sin activar, tracking Z/Max).
    p1.baseSpeciesId = "snorlax";
    p1.megaFormId = "";
    p1.teraType = "normal";
    p1.terastallized = false;
    p1.teraTypeActive = "";
    p1.megad = false;
    p1.primal = true;
    p1.gigantamaxFactor = false;
    p1.dynamaxed = false;
    p1.dynamaxTurns = 0;
    p1.dynamaxLevel = 3;
    p1.baseMaxHp = 235;
    p1.stellarBoosted[2] = true;
    p1.stellarBoosted[17] = true;
    p1.gmaxChiStrikeLayers = 3;
    p1.followMe = false;
    p1.tailwind = false;
    p1.lastMoveBaseId = "splash";
    p1.lastMoveWasZ = false;
    p1.lastMoveWasMax = true;
    p1.cursed = true;
    p1.tauntTurns = 1;
    p1.encoreMoveId = "splash";
    p1.encoreTurns = 4;
    p1.disableMoveId = "splash";
    p1.disableTurns = 5;
    p1.torment = false;
    p1.imprison = false;
    p1.perishTurns = 1;
    p1.yawnTurns = 2;
    p1.destinyBond = false;
    p1.stockpileLayers = 1;
    p1.stockpileDefDebt = 0;
    p1.stockpileSpdDebt = -1;
    p1.counterArmed = false;
    p1.counterDamage = 0;
    p1.counterHasTarget = false;
    p1.mirrorCoatArmed = false;
    p1.mirrorCoatDamage = 0;
    p1.mirrorCoatHasTarget = false;
    p1.lastDamagedByDamage = 0;
    p1.lastDamagedByThisTurn = false;
    p1.flingPending = false;
    p1.activeMoveActions = 2;
    p1.focusPunch = false;
    p1.focusPunchLost = false;
    p1.chillyPrepare = false;
    p1.forceSwitchFlag = false;

    const BattlePokemon orig0 = b.TeamMember(0, 1);
    const BattlePokemon orig1 = b.TeamMember(1, 0);
    const std::string snap = b.Serialize();
    const Json root = ParseJson(snap);
    CHECK(root.At("pivot").At("pending").AsBool() == false);
    const std::vector<Json>& ord = root.At("sides").AsArray()[1].At("order").AsArray();
    std::vector<std::string> orderIds;
    for (const Json& x : ord) orderIds.push_back(x.AsString());
    CHECK((orderIds == std::vector<std::string>{"stickyweb", "spikes", "stealthrock", "toxicspikes"}));
    CHECK(root.At("sides").AsArray()[0].At("hazards").At("spikes").AsInt() == 0);
    CHECK(root.At("weather").AsString() == "sun");
    CHECK(root.At("terrain").AsString() == "electric");
    CHECK(root.At("sides").AsArray()[0].At("screens").At("reflect").AsInt() > 0);
    CHECK(root.At("sides").AsArray()[0].At("screens").At("lightscreen").AsInt() > 0);
    CHECK(root.At("sides").AsArray()[0].At("screens").At("auroraveil").AsInt() == 0);
    CHECK(root.At("team").AsArray()[0].AsArray()[0].At("item").AsString() == ""); // Mew sin objeto
    CHECK(root.At("team").AsArray()[0].AsArray()[1].At("sub").AsInt() == 17);
    CHECK(root.At("team").AsArray()[0].AsArray()[1].At("protectKind").AsString() == "kingsshield");
    CHECK(root.At("team").AsArray()[0].AsArray()[1].At("partialTrapMove").AsString() == "bind");
    CHECK(root.At("team").AsArray()[0].AsArray()[1].At("teraTypeActive").AsString() == "water");
    CHECK(root.At("team").AsArray()[0].AsArray()[1].At("dynamaxed").AsBool());
    CHECK(root.At("team").AsArray()[0].AsArray()[1].At("baseMaxHp").AsInt() == 154);
    CHECK(root.At("team").AsArray()[1].AsArray()[0].At("lastMoveWasMax").AsBool());
    CHECK(root.At("team").AsArray()[0].AsArray()[1].At("stockpileLayers").AsInt() == 2);
    CHECK(root.At("team").AsArray()[0].AsArray()[1].At("counterArmed").AsBool());
    CHECK(root.At("team").AsArray()[0].AsArray()[1].At("flingPending").AsBool());
    CHECK(root.At("partyOrder").AsArray()[0].AsArray()[0].AsInt() == 1); // activo (Blastoise) en [0]
    CHECK(root.At("partyOrder").AsArray()[0].AsArray()[1].AsInt() == 0);
    CHECK(root.At("partyOrder").AsArray()[1].AsArray()[0].AsInt() == 0);

    ScriptedRng rng2({});
    Battle r = Battle::Restore(d, snap, rng2);
    CHECK(r.Serialize() == snap);
    CHECK(r.TurnCount() == 12 && r.Winner() == 0);
    CHECK(r.ActiveIndex(0) == 1 && r.ActiveIndex(1) == 0);
    CHECK(r.TeamSize(0) == 2 && r.TeamSize(1) == 1);
    CHECK(r.CurrentWeather() == Weather::Sun && r.WeatherTurnsLeft() == b.WeatherTurnsLeft());
    CHECK(r.CurrentTerrain() == Terrain::Electric && r.TerrainTurnsLeft() == b.TerrainTurnsLeft());
    CHECK(r.WeatherTurnsLeft() > 0 && r.TerrainTurnsLeft() > 0);
    for (const char* id : {"stealthrock", "spikes", "toxicspikes", "stickyweb"}) {
        CHECK(r.SideLayers(0, id) == 0 && r.SideLayers(1, id) == b.SideLayers(1, id));
    }
    for (const char* id : {"reflect", "lightscreen", "auroraveil"}) {
        CHECK(r.SideConditionTurnsLeft(0, id) == b.SideConditionTurnsLeft(0, id));
        CHECK(r.SideConditionTurnsLeft(1, id) == 0);
    }
    CHECK(SameBattlePokemon(r.TeamMember(0, 0), b.TeamMember(0, 0)));
    CHECK(SameBattlePokemon(r.TeamMember(0, 1), orig0));
    CHECK(SameBattlePokemon(r.TeamMember(1, 0), orig1));

    const BattlePokemon& r0 = r.TeamMember(0, 1);
    CHECK(r0.status == Status::Burn && r0.statusCounter == 3);
    CHECK(r0.hp == b.TeamMember(0, 1).hp && r0.hp > 0 && r0.hp < r0.stats[StatHp]);
    CHECK(r0.boosts[StatAtk] == -2 && r0.boosts[StatDef] == 1 && r0.boosts[StatSpa] == 3 &&
          r0.boosts[StatSpd] == -1 && r0.boosts[StatSpe] == 4 && r0.boosts[StatAccuracy] == -3 && r0.boosts[StatEvasion] == 2);
    CHECK(r0.mirrorHerbBoosts[StatAtk] == 1 && r0.mirrorHerbBoosts[StatDef] == 2 && r0.mirrorHerbBoosts[StatSpa] == 3 &&
          r0.mirrorHerbBoosts[StatSpd] == 4 && r0.mirrorHerbBoosts[StatSpe] == 5 && r0.mirrorHerbBoosts[StatAccuracy] == 6 &&
          r0.mirrorHerbBoosts[StatEvasion] == 5);
    CHECK(r0.confused && r0.confusionTime == 2 && r0.flinch && r0.timesAttacked == 4);
    CHECK(r0.abilityId == "torrent" && r0.itemId == "choiceband" && r0.choiceLockSlot == 0);
    CHECK(r0.newlySwitched && r0.hurtThisTurn && r0.hitByFoeThisTurn && r0.lastTurnMoveFailed && r0.happiness == 37);
    CHECK(r0.lastTurnMoveSucceeded && !r.TeamMember(1, 0).lastTurnMoveSucceeded); // M1l-a (be5ea74): true/false preservados
    CHECK(r0.swordBoostUsed && r0.shieldBoostUsed && r0.syrupUsed && r0.focusEnergy && r0.gemActive);
    CHECK(r0.micleBerry && r0.micleBerryTurns == 1 && r0.mirrorHerbReady);
    CHECK(r0.metronomeLastMove == "tackle" && r0.metronomeCount == 3);
    CHECK(r0.subHp == 17 && r.SubstituteHp(0) == 17 && r0.protectKind == "kingsshield");
    CHECK(r0.stallTurns == 2 && r0.stallCounter == 9 && r0.lastMoveId == "tackle" && r0.activeTurns == 5);
    CHECK(r0.leechSeed && r0.partialTrapTurns == 4 && r0.partialTrapMove == "bind");
    CHECK(r0.partialTrapDivisor == 6 && r0.partialTrapSourceSide == 1 && r0.partialTrapSourceTeam == 0);
    CHECK(r0.pp[0] == 7 && r0.pp[1] == 9 && r0.pp[2] == 4 && r0.pp[3] == 11);
    const BattlePokemon& r1 = r.TeamMember(1, 0);
    CHECK(r1.fainted && r1.hp == 0 && r1.status == Status::BadlyPoisoned && r1.statusCounter == 9);
    CHECK(r1.abilityId == "thickfat" && r1.itemId == "chestoberry" && r1.choiceLockSlot == 1);
    CHECK(r1.boosts[StatAtk] == 5 && r1.boosts[StatDef] == -4 && r1.boosts[StatSpa] == 2 &&
          r1.boosts[StatSpd] == -3 && r1.boosts[StatSpe] == 1 && r1.boosts[StatAccuracy] == -1 && r1.boosts[StatEvasion] == -5);
    CHECK(r1.mirrorHerbBoosts[StatAtk] == 5 && r1.mirrorHerbBoosts[StatEvasion] == 6);
    CHECK(r1.confused && r1.confusionTime == 1 && !r1.flinch && r1.timesAttacked == 9);
    CHECK(r1.swordBoostUsed && r1.shieldBoostUsed && r1.syrupUsed && r1.focusEnergy && r1.gemActive);
    CHECK(r1.micleBerry && r1.micleBerryTurns == 2 && r1.mirrorHerbReady && r1.metronomeLastMove == "splash" &&
          r1.metronomeCount == 7 && r1.pp[0] == 3);
    CHECK(r1.subHp == 0 && r.SubstituteHp(1) == 0 && r1.protectKind == "endure");
    CHECK(r1.stallTurns == 1 && r1.stallCounter == 3 && r1.lastMoveId == "splash" && r1.activeTurns == 3);
    CHECK(r1.leechSeed && r1.partialTrapTurns == 2 && r1.partialTrapMove == "wrap");
    CHECK(r1.partialTrapDivisor == 8 && r1.partialTrapSourceSide == 0 && r1.partialTrapSourceTeam == 0);
    CHECK(r0.baseSpeciesId == "blastoise" && r0.megaFormId == "blastoisemega" && r0.megad && !r0.primal);
    CHECK(r0.teraType == "water" && r0.terastallized && r0.teraTypeActive == "water" && r.IsTerastallized(0));
    CHECK(r0.dynamaxed && r.IsDynamaxed(0) && r0.dynamaxTurns == 2 && r.DynamaxTurnsLeft(0) == 1);
    CHECK(r0.dynamaxLevel == 7 && r0.baseMaxHp == 154 && r0.stats[StatHp] == 284 && r0.hp == 200);
    CHECK(r0.gigantamaxFactor && r0.gmaxChiStrikeLayers == 2 && r0.followMe && r0.tailwind);
    CHECK(r0.stellarBoosted[0] && r0.stellarBoosted[5] && !r0.stellarBoosted[1] && r0.stellarBoosted[18]);
    CHECK(r0.lastMoveBaseId == "tackle" && r0.lastMoveWasZ && !r0.lastMoveWasMax);
    CHECK(r1.baseSpeciesId == "snorlax" && r1.megaFormId.empty() && !r1.megad && r1.primal);
    CHECK(r1.teraType == "normal" && !r1.terastallized && r1.teraTypeActive.empty() && !r.IsTerastallized(1));
    CHECK(!r1.dynamaxed && r1.dynamaxTurns == 0 && r1.dynamaxLevel == 3 && r1.baseMaxHp == 235);
    CHECK(r1.stellarBoosted[2] && r1.stellarBoosted[17] && !r1.stellarBoosted[0]);
    CHECK(r1.gmaxChiStrikeLayers == 3 && !r1.followMe && !r1.tailwind);
    CHECK(r1.lastMoveBaseId == "splash" && !r1.lastMoveWasZ && r1.lastMoveWasMax);
    CHECK(r0.cursed && r0.tauntTurns == 3 && r0.encoreMoveId == "tackle" && r0.encoreTurns == 2);
    CHECK(r0.disableMoveId == "reflect" && r0.disableTurns == 4 && r0.torment && r0.imprison);
    CHECK(r0.perishTurns == 3 && r0.yawnTurns == 1 && r0.destinyBond);
    CHECK(r1.cursed && r1.tauntTurns == 1 && r1.encoreMoveId == "splash" && r1.encoreTurns == 4);
    CHECK(r1.disableMoveId == "splash" && r1.disableTurns == 5 && !r1.torment && !r1.imprison);
    CHECK(r1.perishTurns == 1 && r1.yawnTurns == 2 && !r1.destinyBond);
    CHECK(r0.stockpileLayers == 2 && r0.stockpileDefDebt == -1 && r0.stockpileSpdDebt == -2 && r0.counterArmed &&
          r0.counterDamage == 44 && r0.counterHasTarget && r0.mirrorCoatArmed && r0.mirrorCoatDamage == 30 &&
          !r0.mirrorCoatHasTarget && r0.lastDamagedByDamage == 22 && r0.lastDamagedByThisTurn && r0.flingPending);
    CHECK(r1.stockpileLayers == 1 && r1.stockpileDefDebt == 0 && r1.stockpileSpdDebt == -1 && !r1.counterArmed &&
          r1.counterDamage == 0 && !r1.counterHasTarget && !r1.mirrorCoatArmed && r1.mirrorCoatDamage == 0 &&
          !r1.mirrorCoatHasTarget && r1.lastDamagedByDamage == 0 && !r1.lastDamagedByThisTurn && !r1.flingPending);
    CHECK(r.Events().empty());

    // Batalla terminada: Step no hace nada
    r.Step();
    CHECK(r.Winner() == 0 && r.TurnCount() == 12 && r.Events().empty() && r.Serialize() == snap);
    r.ChooseMove(0, 0);
    r.Step();
    CHECK(r.Winner() == 0 && r.TurnCount() == 12 && r.Events().empty());
}

TEST(save_roundtrip_mid_choice_and_replacement) {
    CcData& d = D();
    // (a) Eleccion parcial: solo el lado 0 ha elegido movimiento
    {
        ScriptedRng rng1({0, 1, 15, 99, 0, 1, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("pikachu", 50, {"thunderbolt"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle"})}, rng1);
        b.Start();
        b.ChooseMove(0, 0);
        CHECK(b.HasChosen(0) && !b.HasChosen(1) && !b.BothChosen());
        const std::string snap = b.Serialize();
        const Json root = ParseJson(snap);
        CHECK(root.At("chosen").AsArray()[0].At("kind").AsString() == "move");
        CHECK(root.At("chosen").AsArray()[0].At("index").AsInt() == 0);
        CHECK(root.At("chosen").AsArray()[1].At("kind").AsString() == "none");
        CHECK(root.At("chosen").AsArray()[1].At("index").AsInt() == -1);
        ScriptedRng rng2({});
        Battle r = Battle::Restore(d, snap, rng2);
        CHECK(r.HasChosen(0) && !r.HasChosen(1));
        CHECK(r.Serialize() == snap);
        r.ChooseMove(1, 0);
        b.ChooseMove(1, 0);
        CHECK(b.BothChosen() && r.BothChosen());
        b.Step();
        r.Step();
        CHECK(SameEvents(b.Events(), r.Events()));
        CHECK(b.Serialize() == r.Serialize());
        CHECK(rng1.Empty() && rng2.Empty());
    }
    // (b) Reemplazo obligatorio en el lado 1 tras debilitar a su activo
    {
        ScriptedRng rng3({0, 1, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"psychic"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 5, "", {"splash"}), Mon("pikachu", 50, {"splash"})}, rng3);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).fainted && b.Winner() == -1 && b.NeedsReplacement(1) && !b.NeedsReplacement(0));
        CHECK(b.TurnCount() == 1); // el turno en que cae el activo si cuenta; el reemplazo (siguiente Step) no
        const std::string snap = b.Serialize();
        ScriptedRng rng4({});
        Battle r = Battle::Restore(d, snap, rng4);
        CHECK(r.Serialize() == snap);
        CHECK(r.NeedsReplacement(1) && !r.NeedsReplacement(0) && r.Winner() == -1 && r.TurnCount() == 1);
        CHECK(r.ActiveIndex(1) == 0 && r.TeamMember(1, 0).fainted && !r.TeamMember(1, 1).fainted);
        b.ChooseSwitch(1, 1);
        r.ChooseSwitch(1, 1);
        CHECK(b.BothChosen() && r.BothChosen());
        b.Step();
        r.Step();
        CHECK(SameEvents(b.Events(), r.Events()));
        CHECK(r.Serialize() == b.Serialize());
        CHECK(r.ActiveIndex(1) == 1 && r.Get(1).speciesId == "pikachu");
        CHECK(r.TurnCount() == 1 && r.Winner() == -1);
        CHECK(rng3.Empty() && rng4.Empty());
    }
}

TEST(save_roundtrip_m1l_d_state) {
    CcData& d = D();
    // (a) Stockpile -> snapshot -> restaurar -> Spit Up (1 capa = 100 BP): mismo resultado y boosts retirados.
    {
        std::vector<int> q = {0, 1, 15};
        ScriptedRng rng(q);
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"stockpile", "spitup"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0); b.ChooseMove(1, 0); b.Step();
        CHECK(b.Get(0).stockpileLayers == 1 && b.Get(0).stockpileDefDebt == -1 && b.Get(0).stockpileSpdDebt == -1);
        CHECK(b.Get(0).boosts[StatDef] == 1 && b.Get(0).boosts[StatSpd] == 1);
        const std::string snap = b.Serialize();
        const Json root = ParseJson(snap);
        CHECK(root.At("team").AsArray()[0].AsArray()[0].At("stockpileLayers").AsInt() == 1);
        CHECK(root.At("team").AsArray()[0].AsArray()[0].At("stockpileDefDebt").AsInt() == -1);
        ScriptedRng rngR(q);
        Battle r = Battle::Restore(d, snap, rngR);
        CHECK(r.Serialize() == snap);
        CHECK(SameBattlePokemon(r.TeamMember(0, 0), b.TeamMember(0, 0)));
        CHECK(r.Get(0).stockpileLayers == 1 && r.Get(0).boosts[StatDef] == 1 && r.Get(0).boosts[StatSpd] == 1);
        b.ChooseMove(0, 1); b.ChooseMove(1, 0);
        r.ChooseMove(0, 1); r.ChooseMove(1, 0);
        CHECK(b.BothChosen() && r.BothChosen());
        b.Step(); r.Step();
        CHECK(SameEvents(b.Events(), r.Events()));
        CHECK(b.Get(0).stockpileLayers == 0 && r.Get(0).stockpileLayers == 0);
        CHECK(b.Get(1).hp == r.Get(1).hp && r.Get(1).hp < 235);
        CHECK(b.Get(0).boosts[StatDef] == 0 && r.Get(0).boosts[StatDef] == 0);
        CHECK(r.Serialize() == b.Serialize());
        CHECK(rng.Empty() && rngR.Empty());
    }
    // (b) Beat Up tras restaurar con partyOrder cambiado por un cambio: mismos 3 golpes y mismo dano.
    {
        // T3: Snorlax vs Snorlax empatan a velocidad: Random(2) de desempate + precision + 3 x (critico, dano).
        std::vector<int> q = {0, 0, 1, 15, 1, 15, 1, 15};
        ScriptedRng rng(q);
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"splash"}), Mon("snorlax", 50, {"splash", "beatup"}), Mon("pikachu", 50, {"splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0); b.ChooseMove(1, 0); b.Step();
        b.ChooseSwitch(0, 1); b.ChooseMove(1, 0); b.Step();
        CHECK(b.Get(0).speciesId == "snorlax");
        const std::string snap = b.Serialize();
        const Json root = ParseJson(snap);
        const std::vector<Json>& po = root.At("partyOrder").AsArray()[0].AsArray();
        CHECK(po.size() == 3 && po[0].AsInt() == 1 && po[1].AsInt() == 0 && po[2].AsInt() == 2);
        ScriptedRng rngR(q);
        Battle r = Battle::Restore(d, snap, rngR);
        CHECK(r.Serialize() == snap);
        CHECK(SameBattlePokemon(r.TeamMember(0, 0), b.TeamMember(0, 0)));
        b.ChooseMove(0, 1); b.ChooseMove(1, 0);
        r.ChooseMove(0, 1); r.ChooseMove(1, 0);
        CHECK(b.BothChosen() && r.BothChosen());
        b.Step(); r.Step();
        CHECK(SameEvents(b.Events(), r.Events()));
        CHECK(b.Get(1).hp == r.Get(1).hp && r.Get(1).hp < 235);
        CHECK(r.Serialize() == b.Serialize());
        CHECK(rng.Empty() && rngR.Empty());
    }
    // (c) Pivote pendiente con Explosion (selfdestruct always) y con OHKO (Fissure): el ActiveMove conserva los campos.
    {
        std::vector<int> q = {0, 1, 15};
        ScriptedRng rng(q);
        Battle b(d, std::vector<BattlePokemon>{MonAb("blastoise", 50, "", {"chillyreception", "splash"}), MonAb("pikachu", 50, "", {"splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"explosion"})}, rng);
        b.Start();
        b.ChooseMove(0, 0); b.ChooseMove(1, 0); b.Step();
        CHECK(b.NeedsPivotSwitch(0));
        const std::string snap = b.Serialize();
        const Json root = ParseJson(snap);
        const Json& amv = root.At("pivot").At("remaining").AsArray()[0].At("activeMove");
        CHECK(amv.At("move").At("selfdestruct").AsString() == "always");
        CHECK(amv.At("move").At("ohko").AsString() == "");
        ScriptedRng rngR(q);
        Battle r = Battle::Restore(d, snap, rngR);
        CHECK(r.Serialize() == snap);
        b.ChooseSwitch(0, 1); r.ChooseSwitch(0, 1);
        CHECK(b.BothChosen() && r.BothChosen());
        b.Step(); r.Step();
        CHECK(SameEvents(b.Events(), r.Events()));
        CHECK(b.Get(1).fainted && r.Get(1).fainted && b.Winner() == r.Winner());
        CHECK(r.Serialize() == b.Serialize());
        CHECK(rng.Empty() && rngR.Empty());
    }
    {
        std::vector<int> q = {0};
        ScriptedRng rng(q);
        Battle b(d, std::vector<BattlePokemon>{MonAb("blastoise", 50, "", {"chillyreception", "splash"}), MonAb("pikachu", 50, "", {"splash"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"fissure"})}, rng);
        b.Start();
        b.ChooseMove(0, 0); b.ChooseMove(1, 0); b.Step();
        CHECK(b.NeedsPivotSwitch(0));
        const std::string snap = b.Serialize();
        const Json root = ParseJson(snap);
        const Json& amv = root.At("pivot").At("remaining").AsArray()[0].At("activeMove");
        CHECK(amv.At("move").At("ohko").AsString() == "true");
        ScriptedRng rngR(q);
        Battle r = Battle::Restore(d, snap, rngR);
        CHECK(r.Serialize() == snap);
        b.ChooseSwitch(0, 1); r.ChooseSwitch(0, 1);
        CHECK(b.BothChosen() && r.BothChosen());
        b.Step(); r.Step();
        CHECK(SameEvents(b.Events(), r.Events()));
        CHECK(b.Get(0).fainted && r.Get(0).fainted && b.Winner() == r.Winner());
        CHECK(r.Serialize() == b.Serialize());
        CHECK(rng.Empty() && rngR.Empty());
    }
}

TEST(save_roundtrip_probe_pivot) {
    CcData& d = D();
    // Sonda real de probe.cjs m1j_chilly_faster_pivot: Chilly Reception pausa el turno y deja el Tackle de
    // Snorlax pendiente en pivotRemaining; las 3 tiradas del Tackle siguen en la cola del RNG.
    ScriptedRng rng({0, 23, 15});
    Battle b(d, std::vector<BattlePokemon>{MonAb("blastoise", 50, "", {"chillyreception", "splash"}), MonAb("pikachu", 50, "", {"splash"})},
             std::vector<BattlePokemon>{MonAb("snorlax", 50, "", {"tackle", "splash"})}, rng);
    b.Start();
    b.ChooseMove(0, 0);
    b.ChooseMove(1, 0);
    b.Step();
    CHECK(b.NeedsPivotSwitch(0) && !b.NeedsPivotSwitch(1));
    CHECK(b.CurrentWeather() == Weather::Snow && b.WeatherTurnsLeft() == 5);
    CHECK(b.TurnCount() == 0 && b.Get(1).hp == 235);
    const std::string snap = b.Serialize();
    const Json root = ParseJson(snap);
    CHECK(root.At("pivot").At("pending").AsBool());
    CHECK(root.At("pivot").At("side").AsInt() == 0);
    CHECK(root.At("pivot").At("remaining").AsArray().size() == 1);
    CHECK(root.At("pivot").At("remaining").AsArray()[0].At("side").AsInt() == 1);
    CHECK(root.At("pivot").At("remaining").AsArray()[0].At("index").AsInt() == 0);
    CHECK(root.At("pivot").At("remaining").AsArray()[0].Has("activeMove"));
    CHECK(root.At("actionSelfSwitch").AsBool());
    CHECK(root.At("rng").At("kind").AsString() == "scripted");
    CHECK(root.At("rng").At("values").AsArray().size() == 3);
    ScriptedRng rngR({});
    Battle r = Battle::Restore(d, snap, rngR);
    CHECK(r.Serialize() == snap);
    CHECK(r.NeedsPivotSwitch(0) && !r.NeedsPivotSwitch(1));
    CHECK(r.CurrentWeather() == Weather::Snow && r.WeatherTurnsLeft() == 5 && r.TurnCount() == 0);
    CHECK(!r.BothChosen());
    r.ChooseSwitch(0, 0);
    CHECK(!r.BothChosen());
    b.ChooseSwitch(0, 1);
    r.ChooseSwitch(0, 1);
    CHECK(b.BothChosen() && r.BothChosen());
    b.Step();
    r.Step();
    // Dorados de la sonda m1j_chilly_faster_pivot
    CHECK(b.Get(0).speciesId == "pikachu" && b.Get(0).hp == 59);
    CHECK(r.Get(0).speciesId == "pikachu" && r.Get(0).hp == 59);
    CHECK(b.Get(1).hp == 235 && r.Get(1).hp == 235);
    CHECK(b.CurrentWeather() == Weather::Snow && b.WeatherTurnsLeft() == 4);
    CHECK(r.CurrentWeather() == Weather::Snow && r.WeatherTurnsLeft() == 4);
    CHECK(b.TurnCount() == 1 && r.TurnCount() == 1);
    CHECK(!r.NeedsPivotSwitch(0) && !r.NeedsPivotSwitch(1));
    CHECK(SameEvents(b.Events(), r.Events()));
    CHECK(r.Serialize() == b.Serialize());
    CHECK(rng.Empty() && rngR.Empty());
}

TEST(save_roundtrip_after_end) {
    CcData& d = D();
    // 1v1: Mew debilita a Snorlax nivel 5 -> winner = 0
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"tackle"})},
                 std::vector<BattlePokemon>{MonAb("snorlax", 5, "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Winner() == 0 && b.Get(1).fainted && b.Get(1).hp == 0);
        const std::string snap = b.Serialize();
        ScriptedRng rng2({});
        Battle r = Battle::Restore(d, snap, rng2);
        CHECK(r.Serialize() == snap);
        CHECK(r.Winner() == 0 && r.TurnCount() == 1 && r.TeamSize(0) == 1 && r.TeamSize(1) == 1);
        CHECK(r.TeamMember(0, 0).fainted == false && r.TeamMember(1, 0).fainted == true);
        CHECK(SameBattlePokemon(r.TeamMember(0, 0), b.TeamMember(0, 0)));
        CHECK(SameBattlePokemon(r.TeamMember(1, 0), b.TeamMember(1, 0)));
        CHECK(!r.BothChosen());
        r.Step();
        CHECK(r.Winner() == 0 && r.TurnCount() == 1 && r.Events().empty() && r.Serialize() == snap);
        r.ChooseMove(0, 0);
        r.ChooseMove(1, 0);
        CHECK(!r.BothChosen());
        r.Step();
        CHECK(r.Winner() == 0 && r.TurnCount() == 1 && r.Events().empty());
    }
    // Mismo escenario con los bandos intercambiados -> winner = 1
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonAb("snorlax", 5, "", {"splash"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"tackle"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Winner() == 1);
        const std::string snap = b.Serialize();
        ScriptedRng rng2({});
        Battle r = Battle::Restore(d, snap, rng2);
        CHECK(r.Winner() == 1 && r.Serialize() == snap);
    }
}

TEST(save_restore_rejects_invalid) {
    CcData& d = D();
    Prng prng(777);
    Battle base(d, std::vector<BattlePokemon>{Mon("mew", 50, {"tackle", "quickattack"}), Mon("snorlax", 50, {"tackle"})},
                std::vector<BattlePokemon>{Mon("blastoise", 50, {"splash", "tackle"}), Mon("snorlax", 50, {"splash"})}, prng);
    base.Start();
    base.ChooseMove(0, 0);
    base.ChooseMove(1, 0);
    base.Step();
    CHECK(base.Winner() == -1);
    const std::string baseSnap = base.Serialize();
    const Json baseJson = ParseJson(baseSnap);

    Prng target(4242);
    const uint64_t targetState = target.State();
    auto Rejects = [&](const Json& root, const std::string& why) {
        const bool ok = RestoreThrows(d, root, target, why);
        CHECK(ok);
        CHECK(target.State() == targetState);
    };
    ScriptedRng targetSc({9, 9});
    auto RejectsSc = [&](const Json& root, const std::string& why) {
        const bool ok = RestoreThrows(d, root, targetSc, why);
        CHECK(ok);
        CHECK(targetSc.Remaining() == 2 && targetSc.Overdraws() == 0);
        CHECK((targetSc.RemainingValues() == std::vector<int>{9, 9}));
    };

    // JSON invalido / raiz no objeto
    {
        bool threw = false;
        std::string msg;
        try { Battle z = Battle::Restore(d, "{esto no es json", target); (void)z; } catch (const std::exception& e) { threw = true; msg = e.what(); }
        CHECK(threw && msg.find("JSON") != std::string::npos);
        CHECK(target.State() == targetState);
        threw = false;
        try { Battle z = Battle::Restore(d, "[]", target); (void)z; } catch (const std::exception& e) { threw = true; msg = e.what(); }
        CHECK(threw && msg.find("$") != std::string::npos);
        CHECK(target.State() == targetState);
        threw = false;
        try { Battle z = Battle::Restore(d, "", target); (void)z; } catch (const std::exception&) { threw = true; }
        CHECK(threw);
        CHECK(target.State() == targetState);
    }
    // format / version
    { Json m = baseJson; m.obj["format"] = TStr("cellzero.battle2"); Rejects(m, "format"); }
    { Json m = baseJson; m.obj.erase("format"); Rejects(m, "format"); }
    { Json m = baseJson; m.obj["format"] = TNum(1); Rejects(m, "format"); }
    { Json m = baseJson; m.obj["version"] = TNum(2); Rejects(m, "version no soportada"); }
    { Json m = baseJson; m.obj["version"] = TNum(0); Rejects(m, "version"); }
    { Json m = baseJson; m.obj["version"] = TNum(1.5); Rejects(m, "version"); }
    { Json m = baseJson; m.obj["version"] = TStr("1"); Rejects(m, "version"); }
    { Json m = baseJson; m.obj.erase("version"); Rejects(m, "version"); }
    // engine / datos
    { Json m = baseJson; m.obj.erase("engine"); Rejects(m, "engine"); }
    { Json m = baseJson; m.obj["engine"] = TStr("x"); Rejects(m, "engine"); }
    { Json m = baseJson; m.obj["engine"].obj.erase("showdown"); Rejects(m, "engine.showdown"); }
    { Json m = baseJson; m.obj["engine"].obj["showdown"] = TStr("0.0.1"); Rejects(m, "engine.showdown"); }
    { Json m = baseJson; m.obj["engine"].obj["showdown"] = TNum(1); Rejects(m, "engine.showdown"); }
    {
        Json m = baseJson;
        m.obj["engine"].obj["dataHash"] = TStr("deadbeef00000000");
        if (d.dataHash != "deadbeef00000000") Rejects(m, "engine.dataHash");
        Prng relax(1);
        bool ok = true;
        try { Battle z = Battle::Restore(d, JsonToString(m), relax, true); (void)z; } catch (const std::exception&) { ok = false; }
        CHECK(ok);
        m.obj["engine"].obj["dataHash"] = TNum(5);
        Rejects(m, "engine.dataHash");
    }
    // turn / winner
    { Json m = baseJson; m.obj["turn"] = TNum(-1); Rejects(m, "turn"); }
    { Json m = baseJson; m.obj["turn"] = TNum(1.5); Rejects(m, "turn"); }
    { Json m = baseJson; m.obj["turn"] = TStr("3"); Rejects(m, "turn"); }
    { Json m = baseJson; m.obj.erase("turn"); Rejects(m, "turn"); }
    { Json m = baseJson; m.obj["winner"] = TNum(2); Rejects(m, "winner"); }
    { Json m = baseJson; m.obj["winner"] = TNum(-2); Rejects(m, "winner"); }
    { Json m = baseJson; m.obj["winner"] = TNum(0); Rejects(m, "winner"); } // bando 1 sigue vivo
    {
        Json m = baseJson;
        for (Json& mon : m.obj["team"].arr[1].arr) { mon.obj["hp"] = TNum(0); mon.obj["fainted"] = TBool(true); }
        Rejects(m, "winner"); // winner -1 con solo un bando agotado
        m.obj["winner"] = TNum(0); // coherente: bando 1 agotado -> aceptado
        Prng tmp(5);
        bool ok = true;
        try { Battle z = Battle::Restore(d, JsonToString(m), tmp); (void)z; } catch (const std::exception&) { ok = false; }
        CHECK(ok);
    }
    // weather / terrain
    { Json m = baseJson; m.obj["weather"] = TStr("SunnyDay"); Rejects(m, "weather"); }
    { Json m = baseJson; m.obj["weather"] = TStr("fog"); Rejects(m, "weather"); }
    { Json m = baseJson; m.obj["weather"] = TNum(1); Rejects(m, "weather"); }
    { Json m = baseJson; m.obj["weather"] = TStr("sun"); Rejects(m, "weatherTurns"); }
    { Json m = baseJson; m.obj["weather"] = TStr("sun"); m.obj["weatherTurns"] = TNum(9); Rejects(m, "weatherTurns"); }
    { Json m = baseJson; m.obj["weatherTurns"] = TNum(-1); Rejects(m, "weatherTurns"); }
    { Json m = baseJson; m.obj["weatherTurns"] = TNum(3); Rejects(m, "weatherTurns"); }
    { Json m = baseJson; m.obj["terrain"] = TStr("electricterrain"); Rejects(m, "terrain"); }
    { Json m = baseJson; m.obj["terrain"] = TStr("electric"); Rejects(m, "terrainTurns"); }
    { Json m = baseJson; m.obj["terrain"] = TStr("electric"); m.obj["terrainTurns"] = TNum(9); Rejects(m, "terrainTurns"); }
    { Json m = baseJson; m.obj["terrainTurns"] = TNum(2); Rejects(m, "terrainTurns"); }
    { Json m = baseJson; m.obj["terrain"] = TNum(1); Rejects(m, "terrain"); }
    // M1k: climas extremos (persistentes, weatherTurns 0, extremeWeatherSource 0/1)
    { Json m = baseJson; m.obj["weather"] = TStr("desolateland"); m.obj["weatherTurns"] = TNum(5); Rejects(m, "weatherTurns"); }
    { Json m = baseJson; m.obj["weather"] = TStr("primordialsea"); Rejects(m, "extremeWeatherSource"); }
    { Json m = baseJson; m.obj["weather"] = TStr("deltastream"); Rejects(m, "extremeWeatherSource"); }
    { Json m = baseJson; m.obj["weather"] = TStr("desolateland"); m.obj["extremeWeatherSource"] = TNum(2); Rejects(m, "extremeWeatherSource"); }
    { Json m = baseJson; m.obj["weather"] = TStr("desolateland"); m.obj["weatherTurns"] = TNum(0); m.obj["extremeWeatherSource"] = TNum(-1); Rejects(m, "extremeWeatherSource"); }
    { Json m = baseJson; m.obj["extremeWeatherSource"] = TNum(0); Rejects(m, "extremeWeatherSource"); } // sin clima extremo
    {
        Json m = baseJson;
        m.obj["weather"] = TStr("desolateland");
        m.obj["weatherTurns"] = TNum(0);
        m.obj["extremeWeatherSource"] = TNum(0);
        Prng tmp(5);
        bool ok = true;
        std::string out;
        try { Battle z = Battle::Restore(d, JsonToString(m), tmp); out = z.Serialize(); } catch (const std::exception&) { ok = false; }
        CHECK(ok && out == JsonToString(m));
    }
    // sides: trampas, orden y pantallas
    { Json m = baseJson; m.obj["sides"].arr.pop_back(); Rejects(m, "sides"); }
    { Json m = baseJson; m.obj["sides"].arr[0] = TNum(1); Rejects(m, "sides[0]"); }
    { Json m = baseJson; m.obj["sides"].arr[0].obj.erase("hazards"); Rejects(m, "sides[0].hazards"); }
    { Json m = baseJson; m.obj["sides"].arr[0].obj["hazards"].obj.erase("stealthrock"); Rejects(m, "sides[0].hazards.stealthrock"); }
    { Json m = baseJson; m.obj["sides"].arr[0].obj["hazards"].obj["spikes"] = TNum(4); Rejects(m, "sides[0].hazards.spikes"); }
    { Json m = baseJson; m.obj["sides"].arr[0].obj["hazards"].obj["spikes"] = TNum(-1); Rejects(m, "sides[0].hazards.spikes"); }
    { Json m = baseJson; m.obj["sides"].arr[0].obj["hazards"].obj["stealthrock"] = TNum(2); Rejects(m, "sides[0].hazards.stealthrock"); }
    { Json m = baseJson; m.obj["sides"].arr[0].obj["hazards"].obj["toxicspikes"] = TNum(3); Rejects(m, "sides[0].hazards.toxicspikes"); }
    { Json m = baseJson; m.obj["sides"].arr[0].obj["hazards"].obj["stickyweb"] = TNum(2); Rejects(m, "sides[0].hazards.stickyweb"); }
    { Json m = baseJson; m.obj["sides"].arr[0].obj["hazards"].obj["spikes"] = TNum(1.5); Rejects(m, "sides[0].hazards.spikes"); }
    { Json m = baseJson; m.obj["sides"].arr[0].obj.erase("order"); Rejects(m, "sides[0].order"); }
    { Json m = baseJson; m.obj["sides"].arr[0].obj["order"] = TStr("x"); Rejects(m, "sides[0].order"); }
    { Json m = baseJson; m.obj["sides"].arr[0].obj["order"].arr.push_back(TStr("tailwind")); Rejects(m, "sides[0].order[0]"); }
    { Json m = baseJson; m.obj["sides"].arr[0].obj["order"].arr.push_back(TNum(1)); Rejects(m, "sides[0].order[0]"); }
    {
        Json m = baseJson;
        m.obj["sides"].arr[0].obj["hazards"].obj["spikes"] = TNum(1);
        m.obj["sides"].arr[0].obj["order"].arr.push_back(TStr("spikes"));
        m.obj["sides"].arr[0].obj["order"].arr.push_back(TStr("spikes"));
        Rejects(m, "sides[0].order[1]");
    }
    {
        Json m = baseJson;
        m.obj["sides"].arr[0].obj["order"].arr.push_back(TStr("stealthrock")); // capas 0
        Rejects(m, "sides[0].order[0]");
    }
    {
        Json m = baseJson;
        m.obj["sides"].arr[0].obj["screens"] = TNum(1);
        Rejects(m, "sides[0].screens");
    }
    {
        Json m = baseJson;
        m.obj["sides"].arr[0].obj["screens"].obj["reflect"] = TNum(9);
        Rejects(m, "sides[0].screens.reflect");
    }
    {
        Json m = baseJson;
        m.obj["sides"].arr[0].obj["screens"].obj["lightscreen"] = TNum(-1);
        Rejects(m, "sides[0].screens.lightscreen");
    }
    // M1k: efectos de lado (G-Max, gmaxsteelsurge, healreplacement, tailwind)
    { Json m = baseJson; m.obj["sides"].arr[0].obj["gmaxwildfire"] = TNum(5); Rejects(m, "sides[0].gmaxwildfire"); }
    { Json m = baseJson; m.obj["sides"].arr[0].obj["gmaxvinelash"] = TNum(-1); Rejects(m, "sides[0].gmaxvinelash"); }
    { Json m = baseJson; m.obj["sides"].arr[0].obj["gmaxcannonade"] = TNum(5); Rejects(m, "sides[0].gmaxcannonade"); }
    { Json m = baseJson; m.obj["sides"].arr[1].obj["gmaxvolcalith"] = TNum(-1); Rejects(m, "sides[1].gmaxvolcalith"); }
    { Json m = baseJson; m.obj["sides"].arr[0].obj["gmaxsteelsurge"] = TNum(1); Rejects(m, "sides[0].gmaxsteelsurge"); }
    { Json m = baseJson; m.obj["sides"].arr[0].obj["healreplacement"] = TNum(1); Rejects(m, "sides[0].healreplacement"); }
    { Json m = baseJson; m.obj["sides"].arr[0].obj["tailwindTurns"] = TNum(5); Rejects(m, "sides[0].tailwindTurns"); }
    { Json m = baseJson; m.obj["sides"].arr[0].obj["tailwindTurns"] = TNum(-1); Rejects(m, "sides[0].tailwindTurns"); }
    {
        Json m = baseJson;
        m.obj["sides"].arr[0].obj["order"].arr.push_back(TStr("gmaxsteelsurge")); // sin gmaxsteelsurge=true
        Rejects(m, "sides[0].order[0]");
    }
    {
        Json m = baseJson;
        m.obj["sides"].arr[0].obj["gmaxsteelsurge"] = TBool(true);
        m.obj["sides"].arr[0].obj["order"].arr.push_back(TStr("gmaxsteelsurge"));
        Prng tmp(5);
        bool ok = true;
        std::string out;
        try { Battle z = Battle::Restore(d, JsonToString(m), tmp); out = z.Serialize(); } catch (const std::exception&) { ok = false; }
        CHECK(ok && out == JsonToString(m));
    }
    // team / campos de Pokemon
    { Json m = baseJson; m.obj["team"].arr.pop_back(); Rejects(m, "team"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr.clear(); Rejects(m, "team[0]"); }
    {
        Json m = baseJson;
        while (m.obj["team"].arr[0].arr.size() < 7) m.obj["team"].arr[0].arr.push_back(m.obj["team"].arr[0].arr[0]);
        Rejects(m, "team[0]");
    }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0] = TNum(1); Rejects(m, "team[0][0]"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["species"] = TStr("missingno"); Rejects(m, "team[0][0].species"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["species"] = TNum(1); Rejects(m, "team[0][0].species"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["level"] = TNum(0); Rejects(m, "team[0][0].level"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["level"] = TNum(1001); Rejects(m, "team[0][0].level"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["level"] = TNum(50.5); Rejects(m, "team[0][0].level"); }
    { Json m = baseJson; m.obj["team"].arr[1].arr[0].obj["nature"] = TStr("naturalezaFalsa"); Rejects(m, "team[1][0].nature"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["moves"].arr[1] = TStr("movfalso"); Rejects(m, "team[0][0].moves[1]"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["moves"].arr.pop_back(); Rejects(m, "team[0][0].moves"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["moves"].arr[0] = TNum(1); Rejects(m, "team[0][0].moves[0]"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["iv"].obj.erase("spe"); Rejects(m, "team[0][0].iv.spe"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["iv"].obj["spa"] = TNum(32); Rejects(m, "team[0][0].iv.spa"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["iv"].obj["atk"] = TNum(-1); Rejects(m, "team[0][0].iv.atk"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["iv"] = TNum(1); Rejects(m, "team[0][0].iv"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["ev"].obj.erase("hp"); Rejects(m, "team[0][0].ev.hp"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["ev"].obj["spe"] = TNum(253); Rejects(m, "team[0][0].ev.spe"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["ev"].obj["def"] = TNum(-1); Rejects(m, "team[0][0].ev.def"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["stats"].obj["hp"] = TNum(0); Rejects(m, "team[0][0].stats.hp"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["stats"].obj["atk"] = TNum(-5); Rejects(m, "team[0][0].stats.atk"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["stats"].obj.erase("spe"); Rejects(m, "team[0][0].stats.spe"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["stats"].obj["def"] = TNum(10.5); Rejects(m, "team[0][0].stats.def"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["hp"] = TNum(9999); Rejects(m, "team[0][0].hp"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["hp"] = TNum(-1); Rejects(m, "team[0][0].hp"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["hp"] = TNum(0); Rejects(m, "team[0][0].hp"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["fainted"] = TBool(true); Rejects(m, "team[0][0].fainted"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["pp"].arr[2] = TNum(1); Rejects(m, "team[0][0].pp[2]"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["pp"].arr[0] = TNum(-1); Rejects(m, "team[0][0].pp[0]"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["pp"].arr[0] = TNum(10000); Rejects(m, "team[0][0].pp[0]"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["pp"].arr.pop_back(); Rejects(m, "team[0][0].pp"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["pp"].arr[0] = TStr("x"); Rejects(m, "team[0][0].pp[0]"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["status"] = TStr("fnt"); Rejects(m, "team[0][0].status"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["status"] = TStr("BRN"); Rejects(m, "team[0][0].status"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["statusCounter"] = TNum(256); Rejects(m, "team[0][0].statusCounter"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["statusCounter"] = TNum(-1); Rejects(m, "team[0][0].statusCounter"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["boosts"].obj.erase("atk"); Rejects(m, "team[0][0].boosts.atk"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["boosts"].obj["atk"] = TNum(7); Rejects(m, "team[0][0].boosts.atk"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["boosts"].obj["def"] = TNum(-7); Rejects(m, "team[0][0].boosts.def"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["boosts"] = TArr(); Rejects(m, "team[0][0].boosts"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["boosts"].obj["accuracy"] = TNum(1.5); Rejects(m, "team[0][0].boosts.accuracy"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["confused"] = TNum(1); Rejects(m, "team[0][0].confused"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["confusionTime"] = TNum(-1); Rejects(m, "team[0][0].confusionTime"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["confusionTime"] = TNum(256); Rejects(m, "team[0][0].confusionTime"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["flinch"] = TNum(1); Rejects(m, "team[0][0].flinch"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["timesAttacked"] = TNum(-1); Rejects(m, "team[0][0].timesAttacked"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["timesAttacked"] = TNum(1.5); Rejects(m, "team[0][0].timesAttacked"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["ability"] = TStr("habilidadFalsa"); Rejects(m, "team[0][0].ability"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["ability"] = TNum(1); Rejects(m, "team[0][0].ability"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["item"] = TStr("objetoFalso"); Rejects(m, "team[0][0].item"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["item"] = TNum(1); Rejects(m, "team[0][0].item"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["choiceLockSlot"] = TNum(-2); Rejects(m, "team[0][0].choiceLockSlot"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["choiceLockSlot"] = TNum(4); Rejects(m, "team[0][0].choiceLockSlot"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["choiceLockSlot"] = TNum(1.5); Rejects(m, "team[0][0].choiceLockSlot"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["newlySwitched"] = TNum(1); Rejects(m, "team[0][0].newlySwitched"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["hurtThisTurn"] = TStr("true"); Rejects(m, "team[0][0].hurtThisTurn"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["hitByFoeThisTurn"] = TNum(0); Rejects(m, "team[0][0].hitByFoeThisTurn"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["lastTurnMoveFailed"] = TNum(1); Rejects(m, "team[0][0].lastTurnMoveFailed"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["lastTurnMoveSucceeded"] = TNum(1); Rejects(m, "team[0][0].lastTurnMoveSucceeded"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["lastTurnMoveSucceeded"] = TStr("si"); Rejects(m, "team[0][0].lastTurnMoveSucceeded"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["happiness"] = TNum(-1); Rejects(m, "team[0][0].happiness"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["happiness"] = TNum(256); Rejects(m, "team[0][0].happiness"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["happiness"] = TNum(1.5); Rejects(m, "team[0][0].happiness"); }
    // campos nuevos (M1g2/M1h3/M1h4)
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["swordBoostUsed"] = TNum(1); Rejects(m, "team[0][0].swordBoostUsed"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["shieldBoostUsed"] = TStr("x"); Rejects(m, "team[0][0].shieldBoostUsed"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["syrupUsed"] = TNum(0); Rejects(m, "team[0][0].syrupUsed"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["focusEnergy"] = TNum(1); Rejects(m, "team[0][0].focusEnergy"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["gemActive"] = TStr("no"); Rejects(m, "team[0][0].gemActive"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["micleBerry"] = TNum(1); Rejects(m, "team[0][0].micleBerry"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["micleBerryTurns"] = TNum(-1); Rejects(m, "team[0][0].micleBerryTurns"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["micleBerryTurns"] = TNum(256); Rejects(m, "team[0][0].micleBerryTurns"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["mirrorHerbBoosts"] = TNum(1); Rejects(m, "team[0][0].mirrorHerbBoosts"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["mirrorHerbBoosts"].obj["atk"] = TNum(7); Rejects(m, "team[0][0].mirrorHerbBoosts.atk"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["mirrorHerbBoosts"].obj.erase("evasion"); Rejects(m, "team[0][0].mirrorHerbBoosts.evasion"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["mirrorHerbReady"] = TNum(1); Rejects(m, "team[0][0].mirrorHerbReady"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["metronomeLastMove"] = TStr("movfalso"); Rejects(m, "team[0][0].metronomeLastMove"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["metronomeLastMove"] = TNum(1); Rejects(m, "team[0][0].metronomeLastMove"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["metronomeCount"] = TNum(-1); Rejects(m, "team[0][0].metronomeCount"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["metronomeCount"] = TNum(1.5); Rejects(m, "team[0][0].metronomeCount"); }
    // campos M1l-a (sustituto, escudos/stall, lastMoveId, activeTurns, placeholders M1l-b)
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["sub"] = TNum(-2); Rejects(m, "team[0][0].sub"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["sub"] = TNum(9999); Rejects(m, "team[0][0].sub"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["sub"] = TNum(1.5); Rejects(m, "team[0][0].sub"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["sub"] = TStr("1"); Rejects(m, "team[0][0].sub"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["protectKind"] = TStr("escudoFalso"); Rejects(m, "team[0][0].protectKind"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["protectKind"] = TNum(1); Rejects(m, "team[0][0].protectKind"); }
    {
        Json m = baseJson;
        m.obj["team"].arr[0].arr[0].obj["protectKind"] = TStr("maxguard"); // M1k: Max Guard valido
        Prng tmp(5);
        bool ok = true;
        std::string out;
        try { Battle z = Battle::Restore(d, JsonToString(m), tmp); out = z.Serialize(); } catch (const std::exception&) { ok = false; }
        CHECK(ok && out == JsonToString(m));
    }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["stallTurns"] = TNum(-1); Rejects(m, "team[0][0].stallTurns"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["stallTurns"] = TNum(1.5); Rejects(m, "team[0][0].stallTurns"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["stallCounter"] = TNum(-1); Rejects(m, "team[0][0].stallCounter"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["stallCounter"] = TNum(3); Rejects(m, "team[0][0].stallCounter"); } // sin stallTurns
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["stallTurns"] = TNum(1); Rejects(m, "team[0][0].stallCounter"); } // contador 0
    {
        Json m = baseJson;
        m.obj["team"].arr[0].arr[0].obj["stallTurns"] = TNum(1);
        m.obj["team"].arr[0].arr[0].obj["stallCounter"] = TNum(5);
        Rejects(m, "team[0][0].stallCounter");
    }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["lastMoveId"] = TStr("movfalso"); Rejects(m, "team[0][0].lastMoveId"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["lastMoveId"] = TNum(1); Rejects(m, "team[0][0].lastMoveId"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["activeTurns"] = TNum(-1); Rejects(m, "team[0][0].activeTurns"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["activeTurns"] = TNum(1.5); Rejects(m, "team[0][0].activeTurns"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["leechSeed"] = TNum(1); Rejects(m, "team[0][0].leechSeed"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["partialTrapTurns"] = TNum(-1); Rejects(m, "team[0][0].partialTrapTurns"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["partialTrapTurns"] = TNum(1.5); Rejects(m, "team[0][0].partialTrapTurns"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["partialTrapMove"] = TStr("movfalso"); Rejects(m, "team[0][0].partialTrapMove"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["partialTrapMove"] = TNum(1); Rejects(m, "team[0][0].partialTrapMove"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["partialTrapDivisor"] = TNum(7); Rejects(m, "team[0][0].partialTrapDivisor"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["partialTrapDivisor"] = TNum(5); Rejects(m, "team[0][0].partialTrapDivisor"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["partialTrapDivisor"] = TNum(1.5); Rejects(m, "team[0][0].partialTrapDivisor"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["partialTrapSourceSide"] = TNum(-2); Rejects(m, "team[0][0].partialTrapSourceSide"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["partialTrapSourceSide"] = TNum(2); Rejects(m, "team[0][0].partialTrapSourceSide"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["partialTrapSourceTeam"] = TNum(-2); Rejects(m, "team[0][0].partialTrapSourceTeam"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["partialTrapSourceTeam"] = TNum(6); Rejects(m, "team[0][0].partialTrapSourceTeam"); }
    // campos M1k de BattlePokemon (Mega/Primal/Tera/Dynamax/G-Max/Z/tracking)
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["baseSpeciesId"] = TStr("especieFalsa"); Rejects(m, "team[0][0].baseSpeciesId"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["megaFormId"] = TStr("especieFalsa"); Rejects(m, "team[0][0].megaFormId"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["teraType"] = TStr("banana"); Rejects(m, "team[0][0].teraType"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["teraType"] = TStr(""); Rejects(m, "team[0][0].teraType"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["teraType"] = TNum(1); Rejects(m, "team[0][0].teraType"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["teraTypeActive"] = TStr("banana"); Rejects(m, "team[0][0].teraTypeActive"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["terastallized"] = TBool(true); Rejects(m, "team[0][0].teraTypeActive"); } // sin teraTypeActive
    {
        Json m = baseJson;
        m.obj["team"].arr[0].arr[0].obj["teraTypeActive"] = TStr("fire"); // terastallized=false
        Rejects(m, "team[0][0].terastallized");
    }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["terastallized"] = TNum(1); Rejects(m, "team[0][0].terastallized"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["megad"] = TNum(1); Rejects(m, "team[0][0].megad"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["primal"] = TStr("no"); Rejects(m, "team[0][0].primal"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["gigantamaxFactor"] = TNum(1); Rejects(m, "team[0][0].gigantamaxFactor"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["dynamaxed"] = TNum(1); Rejects(m, "team[0][0].dynamaxed"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["dynamaxTurns"] = TNum(-1); Rejects(m, "team[0][0].dynamaxTurns"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["dynamaxTurns"] = TNum(4); Rejects(m, "team[0][0].dynamaxTurns"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["dynamaxTurns"] = TNum(1); Rejects(m, "team[0][0].dynamaxTurns"); } // sin dynamaxed
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["dynamaxLevel"] = TNum(-1); Rejects(m, "team[0][0].dynamaxLevel"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["dynamaxLevel"] = TNum(11); Rejects(m, "team[0][0].dynamaxLevel"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["baseMaxHp"] = TNum(0); Rejects(m, "team[0][0].baseMaxHp"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["baseMaxHp"] = TNum(9999); Rejects(m, "team[0][0].baseMaxHp"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["baseMaxHp"] = TNum(50); Rejects(m, "team[0][0].baseMaxHp"); } // != stats.hp sin dynamax
    {
        Json m = baseJson;
        m.obj["team"].arr[0].arr[0].obj["stellarBoosted"].arr.pop_back();
        Rejects(m, "team[0][0].stellarBoosted");
    }
    {
        Json m = baseJson;
        m.obj["team"].arr[0].arr[0].obj["stellarBoosted"].arr[0] = TNum(1);
        Rejects(m, "team[0][0].stellarBoosted[0]");
    }
    {
        Json m = baseJson;
        m.obj["team"].arr[0].arr[0].obj["stellarBoosted"] = TNum(1);
        Rejects(m, "team[0][0].stellarBoosted");
    }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["gmaxChiStrikeLayers"] = TNum(-1); Rejects(m, "team[0][0].gmaxChiStrikeLayers"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["gmaxChiStrikeLayers"] = TNum(4); Rejects(m, "team[0][0].gmaxChiStrikeLayers"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["followMe"] = TNum(1); Rejects(m, "team[0][0].followMe"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["tailwind"] = TNum(1); Rejects(m, "team[0][0].tailwind"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["lastMoveBaseId"] = TStr("movfalso"); Rejects(m, "team[0][0].lastMoveBaseId"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["lastMoveBaseId"] = TNum(1); Rejects(m, "team[0][0].lastMoveBaseId"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["lastMoveWasZ"] = TNum(1); Rejects(m, "team[0][0].lastMoveWasZ"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["lastMoveWasMax"] = TStr("x"); Rejects(m, "team[0][0].lastMoveWasMax"); }
    // campos M1l-b de BattlePokemon (volatiles de control, Curse, Perish Song, Yawn y Destiny Bond)
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["cursed"] = TNum(1); Rejects(m, "team[0][0].cursed"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["tauntTurns"] = TNum(-1); Rejects(m, "team[0][0].tauntTurns"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["tauntTurns"] = TNum(5); Rejects(m, "team[0][0].tauntTurns"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["encoreTurns"] = TNum(-1); Rejects(m, "team[0][0].encoreTurns"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["encoreTurns"] = TNum(5); Rejects(m, "team[0][0].encoreTurns"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["encoreTurns"] = TNum(1); Rejects(m, "team[0][0].encoreMoveId"); } // sin move
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["encoreMoveId"] = TStr("movfalso"); Rejects(m, "team[0][0].encoreMoveId"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["encoreMoveId"] = TNum(1); Rejects(m, "team[0][0].encoreMoveId"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["encoreMoveId"] = TStr("tackle"); Rejects(m, "team[0][0].encoreTurns"); } // turns 0
    {
        Json m = baseJson;
        m.obj["team"].arr[0].arr[0].obj["encoreTurns"] = TNum(3);
        m.obj["team"].arr[0].arr[0].obj["encoreMoveId"] = TStr("tackle");
        m.obj["team"].arr[0].arr[0].obj["disableTurns"] = TNum(4);
        m.obj["team"].arr[0].arr[0].obj["disableMoveId"] = TStr("quickattack");
        Prng tmp(5);
        bool ok = true;
        std::string out;
        try { Battle z = Battle::Restore(d, JsonToString(m), tmp); out = z.Serialize(); } catch (const std::exception&) { ok = false; }
        CHECK(ok && out == JsonToString(m));
    }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["disableTurns"] = TNum(-1); Rejects(m, "team[0][0].disableTurns"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["disableTurns"] = TNum(6); Rejects(m, "team[0][0].disableTurns"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["disableTurns"] = TNum(1); Rejects(m, "team[0][0].disableMoveId"); } // sin move
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["disableMoveId"] = TStr("movfalso"); Rejects(m, "team[0][0].disableMoveId"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["disableMoveId"] = TNum(1); Rejects(m, "team[0][0].disableMoveId"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["disableMoveId"] = TStr("tackle"); Rejects(m, "team[0][0].disableTurns"); } // turns 0
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["torment"] = TNum(1); Rejects(m, "team[0][0].torment"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["imprison"] = TStr("x"); Rejects(m, "team[0][0].imprison"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["perishTurns"] = TNum(-1); Rejects(m, "team[0][0].perishTurns"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["perishTurns"] = TNum(5); Rejects(m, "team[0][0].perishTurns"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["yawnTurns"] = TNum(-1); Rejects(m, "team[0][0].yawnTurns"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["yawnTurns"] = TNum(3); Rejects(m, "team[0][0].yawnTurns"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["destinyBond"] = TNum(1); Rejects(m, "team[0][0].destinyBond"); }
    // active / chosen / pendingMove / turnMoveResult
    { Json m = baseJson; m.obj["active"].arr[0] = TNum(5); Rejects(m, "active[0]"); }
    { Json m = baseJson; m.obj["active"].arr[0] = TNum(-1); Rejects(m, "active[0]"); }
    { Json m = baseJson; m.obj["active"].arr.pop_back(); Rejects(m, "active"); }
    { Json m = baseJson; m.obj["active"] = TNum(1); Rejects(m, "active"); }
    { Json m = baseJson; m.obj["chosen"].arr[0].obj["kind"] = TStr("dance"); Rejects(m, "chosen[0].kind"); }
    { Json m = baseJson; m.obj["chosen"].arr[0].obj["kind"] = TNum(1); Rejects(m, "chosen[0].kind"); }
    { Json m = baseJson; m.obj["chosen"].arr[0].obj["kind"] = TStr("none"); m.obj["chosen"].arr[0].obj["index"] = TNum(0); Rejects(m, "chosen[0].index"); }
    { Json m = baseJson; m.obj["chosen"].arr[0].obj["kind"] = TStr("move"); m.obj["chosen"].arr[0].obj["index"] = TNum(4); Rejects(m, "chosen[0].index"); }
    { Json m = baseJson; m.obj["chosen"].arr[0].obj["kind"] = TStr("move"); m.obj["chosen"].arr[0].obj["index"] = TNum(-1); Rejects(m, "chosen[0].index"); }
    { Json m = baseJson; m.obj["chosen"].arr[0].obj["kind"] = TStr("switch"); m.obj["chosen"].arr[0].obj["index"] = TNum(2); Rejects(m, "chosen[0].index"); }
    { Json m = baseJson; m.obj["chosen"].arr[0].obj.erase("index"); Rejects(m, "chosen[0].index"); }
    { Json m = baseJson; m.obj["chosen"].arr.pop_back(); Rejects(m, "chosen"); }
    // M1k: gimmick en chosen / pendingGimmick / cupos usados
    { Json m = baseJson; m.obj["chosen"].arr[0].obj["mega"] = TNum(1); Rejects(m, "chosen[0].mega"); }
    { Json m = baseJson; m.obj["chosen"].arr[0].obj["zmove"] = TStr("si"); Rejects(m, "chosen[0].zmove"); }
    { Json m = baseJson; m.obj["chosen"].arr[0].obj["tera"] = TNum(1); Rejects(m, "chosen[0].tera"); }
    { Json m = baseJson; m.obj["chosen"].arr[0].obj["dynamax"] = TNum(1); Rejects(m, "chosen[0].dynamax"); }
    { Json m = baseJson; m.obj["chosen"].arr[0].obj["teraType"] = TStr("banana"); Rejects(m, "chosen[0].teraType"); }
    { Json m = baseJson; m.obj["chosen"].arr[0].obj["teraType"] = TNum(1); Rejects(m, "chosen[0].teraType"); }
    {
        Json m = baseJson;
        m.obj["chosen"].arr[0].obj["kind"] = TStr("move");
        m.obj["chosen"].arr[0].obj["index"] = TNum(0);
        m.obj["chosen"].arr[0].obj["mega"] = TBool(true);
        m.obj["chosen"].arr[0].obj["teraType"] = TStr("fire");
        m.obj["chosen"].arr[0].obj["tera"] = TBool(true); // la gimmick viaja con la eleccion parcial
        Prng tmp(5);
        bool ok = true;
        std::string out;
        try { Battle z = Battle::Restore(d, JsonToString(m), tmp); out = z.Serialize(); } catch (const std::exception&) { ok = false; }
        CHECK(ok && out == JsonToString(m));
    }
    { Json m = baseJson; m.obj["pendingGimmick"] = TNum(1); Rejects(m, "pendingGimmick"); }
    { Json m = baseJson; m.obj["pendingGimmick"].arr.pop_back(); Rejects(m, "pendingGimmick"); }
    { Json m = baseJson; m.obj["pendingGimmick"].arr[0] = TNum(1); Rejects(m, "pendingGimmick[0]"); }
    { Json m = baseJson; m.obj["pendingGimmick"].arr[0].obj["mega"] = TNum(1); Rejects(m, "pendingGimmick[0].mega"); }
    { Json m = baseJson; m.obj["pendingGimmick"].arr[0].obj["dynamax"] = TStr("x"); Rejects(m, "pendingGimmick[0].dynamax"); }
    { Json m = baseJson; m.obj["pendingGimmick"].arr[0].obj["teraType"] = TStr("banana"); Rejects(m, "pendingGimmick[0].teraType"); }
    {
        Json m = baseJson;
        m.obj["pendingGimmick"].arr[1].obj["tera"] = TBool(true);
        m.obj["pendingGimmick"].arr[1].obj["teraType"] = TStr("stellar");
        Prng tmp(5);
        bool ok = true;
        std::string out;
        try { Battle z = Battle::Restore(d, JsonToString(m), tmp); out = z.Serialize(); } catch (const std::exception&) { ok = false; }
        CHECK(ok && out == JsonToString(m));
    }
    { Json m = baseJson; m.obj["megaUsed"] = TNum(1); Rejects(m, "megaUsed"); }
    { Json m = baseJson; m.obj["megaUsed"].arr.pop_back(); Rejects(m, "megaUsed"); }
    { Json m = baseJson; m.obj["megaUsed"].arr[0] = TNum(1); Rejects(m, "megaUsed[0]"); }
    { Json m = baseJson; m.obj["dynamaxUsed"].arr[1] = TStr("no"); Rejects(m, "dynamaxUsed[1]"); }
    { Json m = baseJson; m.obj["teraUsed"] = TArr(); Rejects(m, "teraUsed"); }
    { Json m = baseJson; m.obj["zMoveUsed"].arr[0] = TNum(0); Rejects(m, "zMoveUsed[0]"); }
    { Json m = baseJson; m.obj["pendingMove"].arr.pop_back(); Rejects(m, "pendingMove"); }
    { Json m = baseJson; m.obj["pendingMove"].arr[0] = TNum(1); Rejects(m, "pendingMove[0]"); }
    { Json m = baseJson; m.obj["turnMoveResult"].arr[0] = TNum(4); Rejects(m, "turnMoveResult[0]"); }
    { Json m = baseJson; m.obj["turnMoveResult"].arr[0] = TNum(0.5); Rejects(m, "turnMoveResult[0]"); }
    { Json m = baseJson; m.obj["turnMoveResult"].arr.pop_back(); Rejects(m, "turnMoveResult"); }
    {
        // 3 = NOT_FAIL (bloqueado por escudo, M1l-a) es valido
        Json m = baseJson;
        m.obj["turnMoveResult"].arr[0] = TNum(3);
        Prng tmp(5);
        bool ok = true;
        std::string out;
        try {
            Battle z = Battle::Restore(d, JsonToString(m), tmp);
            out = z.Serialize();
        } catch (const std::exception&) {
            ok = false;
        }
        CHECK(ok && out == JsonToString(m));
    }
    // pivot / actionSelfSwitch
    { Json m = baseJson; m.obj["pivot"] = TNum(1); Rejects(m, "pivot"); }
    { Json m = baseJson; m.obj["pivot"].obj["pending"] = TNum(1); Rejects(m, "pivot.pending"); }
    { Json m = baseJson; m.obj["pivot"].obj["pending"] = TBool(true); m.obj["pivot"].obj["side"] = TNum(-1); Rejects(m, "pivot.side"); }
    { Json m = baseJson; m.obj["pivot"].obj["side"] = TNum(0); Rejects(m, "pivot.side"); }
    { Json m = baseJson; m.obj["pivot"].obj["remaining"].arr.push_back(TArr()); m.obj["pivot"].obj["remaining"].arr[0].arr.push_back(TNum(0)); m.obj["pivot"].obj["remaining"].arr[0].arr.push_back(TNum(0)); Rejects(m, "pivot.remaining"); }
    {
        Json m = baseJson;
        m.obj["pivot"].obj["pending"] = TBool(true);
        m.obj["pivot"].obj["side"] = TNum(0);
        m.obj["pivot"].obj["remaining"] = TArr();
        m.obj["pivot"].obj["remaining"].arr.push_back(TArr());
        m.obj["pivot"].obj["remaining"].arr[0].arr.push_back(TNum(2));
        m.obj["pivot"].obj["remaining"].arr[0].arr.push_back(TNum(0));
        Rejects(m, "pivot.remaining[0][0]");
    }
    {
        Json m = baseJson;
        m.obj["pivot"].obj["pending"] = TBool(true);
        m.obj["pivot"].obj["side"] = TNum(0);
        m.obj["pivot"].obj["remaining"] = TArr();
        m.obj["pivot"].obj["remaining"].arr.push_back(TArr());
        m.obj["pivot"].obj["remaining"].arr[0].arr.push_back(TNum(0));
        m.obj["pivot"].obj["remaining"].arr[0].arr.push_back(TNum(4));
        Rejects(m, "pivot.remaining[0][1]");
    }
    {
        Json m = baseJson;
        m.obj["pivot"].obj["pending"] = TBool(true);
        m.obj["pivot"].obj["side"] = TNum(0);
        m.obj["pivot"].obj["remaining"] = TArr();
        m.obj["pivot"].obj["remaining"].arr.push_back(TArr());
        m.obj["pivot"].obj["remaining"].arr[0].arr.push_back(TNum(0));
        Rejects(m, "pivot.remaining[0]");
    }
    // M1k: pivot.remaining en formato objeto {side,index,activeMove}; se acepta tambien el formato viejo [side,slot].
    {
        // Formato viejo [1, 0] -> reconstruye ActiveMove normal desde CcData y se reemite como objeto.
        Json m = baseJson;
        m.obj["pivot"].obj["pending"] = TBool(true);
        m.obj["pivot"].obj["side"] = TNum(0);
        m.obj["pivot"].obj["remaining"] = TArr();
        Json pair = TArr();
        pair.arr.push_back(TNum(1));
        pair.arr.push_back(TNum(0));
        m.obj["pivot"].obj["remaining"].arr.push_back(pair);
        Prng tmp(5);
        bool ok = true;
        std::string out;
        bool pivotOk = false;
        try {
            Battle z = Battle::Restore(d, JsonToString(m), tmp);
            out = z.Serialize();
            pivotOk = z.NeedsPivotSwitch(0);
        } catch (const std::exception&) {
            ok = false;
        }
        CHECK(ok && pivotOk && out.find("\"activeMove\"") != std::string::npos);
    }
    {
        // ActiveMove minimo valido (MoveData admite defaults) en formato objeto.
        Json am = TObj();
        am.obj["actionPriority"] = TNum(0);
        am.obj["baseMoveId"] = TStr("tackle");
        am.obj["isZ"] = TBool(false);
        am.obj["move"] = TObj();
        am.obj["move"].obj["id"] = TStr("tackle");
        am.obj["move"].obj["category"] = TStr("Physical");
        am.obj["move"].obj["basePower"] = TNum(40);
        Json m = baseJson;
        m.obj["pivot"].obj["pending"] = TBool(true);
        m.obj["pivot"].obj["side"] = TNum(0);
        m.obj["pivot"].obj["remaining"] = TArr();
        Json item = TObj();
        item.obj["side"] = TNum(1);
        item.obj["index"] = TNum(0);
        item.obj["activeMove"] = am;
        m.obj["pivot"].obj["remaining"].arr.push_back(item);
        Prng tmp(5);
        bool ok = true;
        bool pivotOk = false;
        try {
            Battle z = Battle::Restore(d, JsonToString(m), tmp);
            pivotOk = z.NeedsPivotSwitch(0);
            // Re-serializar y restaurar de nuevo debe ser estable (ActiveMove completo reemitido).
            const std::string s2 = z.Serialize();
            Prng tmp2(6);
            Battle z2 = Battle::Restore(d, s2, tmp2);
            ok = z2.Serialize() == s2;
        } catch (const std::exception&) {
            ok = false;
        }
        CHECK(ok && pivotOk);
    }
    {
        auto WithActiveMove = [&](const std::function<void(Json&)>& make) {
            Json m = baseJson;
            Json am = TObj();
            am.obj["actionPriority"] = TNum(0);
            am.obj["baseMoveId"] = TStr("tackle");
            am.obj["move"] = TObj();
            am.obj["move"].obj["id"] = TStr("tackle");
            am.obj["move"].obj["category"] = TStr("Physical");
            am.obj["move"].obj["basePower"] = TNum(40);
            make(am);
            m.obj["pivot"].obj["pending"] = TBool(true);
            m.obj["pivot"].obj["side"] = TNum(0);
            m.obj["pivot"].obj["remaining"] = TArr();
            Json item = TObj();
            item.obj["side"] = TNum(1);
            item.obj["index"] = TNum(0);
            item.obj["activeMove"] = am;
            m.obj["pivot"].obj["remaining"].arr.push_back(item);
            return m;
        };
        {
            Json m = baseJson;
            m.obj["pivot"].obj["pending"] = TBool(true);
            m.obj["pivot"].obj["side"] = TNum(0);
            m.obj["pivot"].obj["remaining"] = TArr();
            Json item = TObj();
            item.obj["side"] = TNum(1);
            item.obj["index"] = TNum(0);
            m.obj["pivot"].obj["remaining"].arr.push_back(item);
            Rejects(m, "pivot.remaining[0].activeMove");
        }
        Rejects(WithActiveMove([](Json& am) { am.obj["baseMoveId"] = TStr("movfalso"); }), "pivot.remaining[0].activeMove.baseMoveId");
        Rejects(WithActiveMove([](Json& am) { am.obj["isZ"] = TNum(1); }), "pivot.remaining[0].activeMove.isZ");
        Rejects(WithActiveMove([](Json& am) { am.obj["actionPriority"] = TNum(1000); }), "pivot.remaining[0].activeMove.actionPriority");
        Rejects(WithActiveMove([](Json& am) { am.obj.erase("move"); }), "pivot.remaining[0].activeMove.move");
        Rejects(WithActiveMove([](Json& am) { am.obj["move"].obj["category"] = TStr("Rara"); }), "pivot.remaining[0].activeMove.move.category");
        Rejects(WithActiveMove([](Json& am) { am.obj["move"].obj["basePower"] = TNum(-1); }), "pivot.remaining[0].activeMove.move.basePower");
        Rejects(WithActiveMove([](Json& am) { am.obj["move"].obj["boosts"] = TNum(1); }), "pivot.remaining[0].activeMove.move.boosts");
        Rejects(WithActiveMove([](Json& am) { am.obj["move"].obj["secondary"] = TNum(1); }), "pivot.remaining[0].activeMove.move.secondary");
        {
            Json m = WithActiveMove([](Json& am) { am.obj["move"].obj["secondaries"] = TArr(); am.obj["move"].obj["secondaries"].arr.push_back(TNum(2)); });
            Rejects(m, "pivot.remaining[0].activeMove.move.secondaries[0]");
        }
    }
    { Json m = baseJson; m.obj["actionSelfSwitch"] = TNum(1); Rejects(m, "actionSelfSwitch"); }
    // rng (snapshot base = prng)
    { Json m = baseJson; m.obj.erase("rng"); Rejects(m, "rng"); }
    { Json m = baseJson; m.obj["rng"] = TStr("x"); Rejects(m, "rng"); }
    { Json m = baseJson; m.obj["rng"].obj["kind"] = TStr("drand"); Rejects(m, "rng.kind"); }
    { Json m = baseJson; m.obj["rng"].obj.erase("kind"); Rejects(m, "rng.kind"); }
    { Json m = baseJson; m.obj["rng"].obj["kind"] = TNum(1); Rejects(m, "rng.kind"); }
    { Json m = baseJson; m.obj["rng"].obj.erase("state"); Rejects(m, "rng.state"); }
    { Json m = baseJson; m.obj["rng"].obj["state"] = TStr("0"); Rejects(m, "rng.state"); }
    { Json m = baseJson; m.obj["rng"].obj["state"] = TStr("0000000000000000"); Rejects(m, "rng.state"); }
    { Json m = baseJson; m.obj["rng"].obj["state"] = TStr("zzzzzzzzzzzzzzzz"); Rejects(m, "rng.state"); }
    { Json m = baseJson; m.obj["rng"].obj["state"] = TStr("5a3c1f0e9b7d246"); Rejects(m, "rng.state"); }
    { Json m = baseJson; m.obj["rng"].obj["state"] = TStr("5a3c1f0e9b7d2468x"); Rejects(m, "rng.state"); }
    { Json m = baseJson; m.obj["rng"].obj["state"] = TNum(1); Rejects(m, "rng.state"); }
    // kind prng con valores de scripted: se ignoran los desconocidos; kind scripted exige values/overdraws
    {
        Json m = baseJson;
        m.obj["rng"].obj["kind"] = TStr("scripted");
        Rejects(m, "rng.values");
    }
    {
        Json m = baseJson;
        m.obj["rng"].obj["kind"] = TStr("scripted");
        m.obj["rng"].obj["values"] = TArr();
        Rejects(m, "rng.overdraws");
    }
    // RNG guionizado: snapshot valido para probar corrupciones de scripted y tipo cruzado
    ScriptedRng srng({1, 2, 3});
    Battle sbase(d, std::vector<BattlePokemon>{Mon("pikachu", 50, {"tackle"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, srng);
    sbase.Start();
    const std::string scriptedSnap = sbase.Serialize();
    const Json scriptedJson = ParseJson(scriptedSnap);
    {
        Json m = scriptedJson;
        m.obj["rng"].obj["values"] = TNum(1);
        RejectsSc(m, "rng.values");
    }
    {
        Json m = scriptedJson;
        m.obj["rng"].obj["values"].arr[0] = TNum(1.5);
        RejectsSc(m, "rng.values[0]");
    }
    {
        Json m = scriptedJson;
        m.obj["rng"].obj["values"].arr[0] = TStr("1");
        RejectsSc(m, "rng.values[0]");
    }
    {
        Json m = scriptedJson;
        m.obj["rng"].obj["values"].arr[0] = TNum(2147483648.0);
        RejectsSc(m, "rng.values[0]");
    }
    {
        Json m = scriptedJson;
        m.obj["rng"].obj["overdraws"] = TNum(-1);
        RejectsSc(m, "rng.overdraws");
    }
    {
        Json m = scriptedJson;
        m.obj["rng"].obj["overdraws"] = TNum(1.5);
        RejectsSc(m, "rng.overdraws");
    }
    {
        Json m = scriptedJson;
        m.obj["rng"].obj.erase("values");
        RejectsSc(m, "rng.values");
    }
    // tipo de RNG cruzado: deja ambos RNG externos intactos
    CHECK(RestoreThrows(d, baseJson, targetSc, "rng"));
    CHECK(targetSc.Remaining() == 2 && targetSc.Overdraws() == 0 && (targetSc.RemainingValues() == std::vector<int>{9, 9}));
    {
        Prng tp(99);
        const uint64_t ts = tp.State();
        CHECK(RestoreThrows(d, scriptedJson, tp, "rng"));
        CHECK(tp.State() == ts);
    }
    // M1l-d / revision M1n-a: campos de Stockpile/Counter/fling, partyOrder y MoveData.ohko/selfdestruct del pivote
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["stockpileLayers"] = TNum(4); Rejects(m, "stockpileLayers"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["stockpileLayers"] = TNum(1); m.obj["team"].arr[0].arr[0].obj["stockpileDefDebt"] = TNum(-2); Rejects(m, "stockpileDefDebt"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["stockpileSpdDebt"] = TNum(-1); Rejects(m, "stockpileLayers"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["stockpileLayers"] = TNum(1); m.obj["team"].arr[0].arr[0].obj["stockpileSpdDebt"] = TNum(-2); Rejects(m, "stockpileSpdDebt"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["stockpileDefDebt"] = TNum(1); Rejects(m, "stockpileDefDebt"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["counterHasTarget"] = TBool(true); Rejects(m, "counterHasTarget"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["counterDamage"] = TNum(-1); Rejects(m, "counterDamage"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["mirrorCoatHasTarget"] = TBool(true); Rejects(m, "mirrorCoatHasTarget"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["mirrorCoatArmed"] = TBool(true); m.obj["team"].arr[0].arr[0].obj["mirrorCoatDamage"] = TNum(1.5); Rejects(m, "mirrorCoatDamage"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["lastDamagedByDamage"] = TNum(3); Rejects(m, "lastDamagedByDamage"); }
    { Json m = baseJson; m.obj["team"].arr[0].arr[0].obj["lastDamagedByDamage"] = TNum(3); m.obj["team"].arr[0].arr[0].obj["lastDamagedByThisTurn"] = TBool(true); m.obj["team"].arr[0].arr[0].obj["flingPending"] = TNum(1); Rejects(m, "flingPending"); }
    { Json m = baseJson; m.obj["partyOrder"] = TStr("x"); Rejects(m, "partyOrder"); }
    { Json m = baseJson; m.obj["partyOrder"].arr[0].arr.pop_back(); Rejects(m, "partyOrder[0]"); }
    { Json m = baseJson; m.obj["partyOrder"].arr[0].arr[1] = TNum(0); Rejects(m, "partyOrder[0]"); }
    { Json m = baseJson; m.obj["partyOrder"].arr[0].arr[0] = TNum(1); m.obj["partyOrder"].arr[0].arr[1] = TNum(0); Rejects(m, "partyOrder[0]"); }
    {
        auto pivotWithMove = [&](const Json& move) {
            Json am = TObj();
            am.obj["actionPriority"] = TNum(0);
            am.obj["baseMoveId"] = TStr("tackle");
            am.obj["isZ"] = TBool(false);
            am.obj["move"] = move;
            Json m = baseJson;
            m.obj["pivot"].obj["pending"] = TBool(true);
            m.obj["pivot"].obj["side"] = TNum(0);
            m.obj["pivot"].obj["remaining"] = TArr();
            Json item = TObj();
            item.obj["side"] = TNum(1);
            item.obj["index"] = TNum(0);
            item.obj["activeMove"] = am;
            m.obj["pivot"].obj["remaining"].arr.push_back(item);
            return m;
        };
        Json mv = TObj();
        mv.obj["id"] = TStr("tackle");
        mv.obj["category"] = TStr("Physical");
        mv.obj["basePower"] = TNum(40);
        { Json bad = mv; bad.obj["ohko"] = TStr("si"); Json m = pivotWithMove(bad); Rejects(m, "ohko"); }
        { Json bad = mv; bad.obj["selfdestruct"] = TStr("nunca"); Json m = pivotWithMove(bad); Rejects(m, "selfdestruct"); }
        {
            Json good = mv;
            good.obj["ohko"] = TStr("ice");
            good.obj["selfdestruct"] = TStr("always");
            Json m = pivotWithMove(good);
            Prng tmp(5);
            bool ok = true;
            std::string out;
            try { Battle z = Battle::Restore(d, JsonToString(m), tmp); out = z.Serialize(); } catch (const std::exception&) { ok = false; }
            CHECK(ok && out.find("\"ohko\":\"ice\"") != std::string::npos && out.find("\"selfdestruct\":\"always\"") != std::string::npos);
        }
    }
    // campos desconocidos se ignoran; campos opcionales nuevos ausentes toman su valor por defecto
    {
        Json m = baseJson;
        m.obj["campoDesconocido"] = TNum(1);
        m.obj["engine"].obj["extra"] = TNum(2);
        m.obj["sides"].arr[0].obj["extra"] = TStr("x");
        m.obj["team"].arr[0].arr[0].obj["extra"] = TBool(true);
        Prng tmp(5);
        Battle r = Battle::Restore(d, JsonToString(m), tmp);
        CHECK(r.Serialize() == baseSnap);
    }
    {
        // Compatibilidad v1: sin los campos opcionales (M1g2/M1h3/M1h4, M1l-a, terreno/pantallas/pivote) una
        // instantanea de Start() (todo en valores por defecto) restaura igual y vuelve a serializar byte a byte.
        Prng fp(5);
        Battle fresh(d, std::vector<BattlePokemon>{Mon("mew", 50, {"tackle", "quickattack"}), Mon("snorlax", 50, {"tackle"})},
                     std::vector<BattlePokemon>{Mon("blastoise", 50, {"splash", "tackle"}), Mon("snorlax", 50, {"splash"})}, fp);
        fresh.Start();
        fresh.Mutable(0).activeTurns = 0; // M1l-b marca 1 a los iniciales; aqui se prueba el default 0 al omitirlo
        const std::string freshSnap = fresh.Serialize();
        Json m = ParseJson(freshSnap);
        Json& mp = m.obj["team"].arr[0].arr[0];
        for (const char* key : {"swordBoostUsed", "shieldBoostUsed", "syrupUsed", "focusEnergy", "gemActive", "micleBerry",
                                "micleBerryTurns", "mirrorHerbBoosts", "mirrorHerbReady", "metronomeLastMove", "metronomeCount",
                                "sub", "protectKind", "stallTurns", "stallCounter", "lastMoveId", "activeTurns", "leechSeed",
                                "partialTrapTurns", "partialTrapMove", "partialTrapDivisor", "partialTrapSourceSide",
                                "partialTrapSourceTeam", "baseSpeciesId", "megaFormId", "teraType", "teraTypeActive",
                                "terastallized", "megad", "primal", "gigantamaxFactor", "dynamaxed", "dynamaxTurns",
                                "dynamaxLevel", "baseMaxHp", "stellarBoosted", "gmaxChiStrikeLayers", "followMe", "tailwind",
                                "lastMoveBaseId", "lastMoveWasZ", "lastMoveWasMax", "cursed", "tauntTurns", "encoreMoveId",
                                "encoreTurns", "disableMoveId", "disableTurns", "torment", "imprison", "perishTurns",
                                "yawnTurns", "destinyBond", "lastTurnMoveSucceeded", "stockpileLayers", "stockpileDefDebt",
                                "stockpileSpdDebt", "counterArmed", "counterDamage", "counterHasTarget", "mirrorCoatArmed",
                                "mirrorCoatDamage", "mirrorCoatHasTarget", "lastDamagedByDamage", "lastDamagedByThisTurn",
                                "flingPending"}) {
            mp.obj.erase(key);
        }
        m.obj.erase("partyOrder");
        m.obj.erase("terrain");
        m.obj.erase("terrainTurns");
        m.obj.erase("actionSelfSwitch");
        m.obj.erase("pivot");
        m.obj.erase("pendingGimmick");
        m.obj.erase("megaUsed");
        m.obj.erase("dynamaxUsed");
        m.obj.erase("teraUsed");
        m.obj.erase("zMoveUsed");
        m.obj.erase("extremeWeatherSource");
        for (int s = 0; s < 2; ++s) {
            m.obj["sides"].arr[s].obj.erase("screens");
            for (const char* key : {"gmaxwildfire", "gmaxvinelash", "gmaxcannonade", "gmaxvolcalith", "gmaxsteelsurge",
                                    "healreplacement", "tailwindTurns"}) {
                m.obj["sides"].arr[s].obj.erase(key);
            }
        }
        Prng tmp(5);
        Battle r = Battle::Restore(d, JsonToString(m), tmp);
        CHECK(!r.TeamMember(0, 0).focusEnergy && !r.TeamMember(0, 0).swordBoostUsed && r.TeamMember(0, 0).metronomeCount == 0);
        CHECK(r.TeamMember(0, 0).metronomeLastMove.empty() && !r.TeamMember(0, 0).mirrorHerbReady);
        CHECK(!r.TeamMember(0, 0).lastTurnMoveSucceeded && !r.TeamMember(0, 0).lastTurnMoveFailed);
        CHECK(r.TeamMember(0, 0).subHp == -1 && r.SubstituteHp(0) == -1);
        CHECK(r.TeamMember(0, 0).protectKind.empty() && r.TeamMember(0, 0).stallTurns == 0 &&
              r.TeamMember(0, 0).stallCounter == 0);
        CHECK(r.TeamMember(0, 0).lastMoveId.empty() && r.TeamMember(0, 0).activeTurns == 0 && !r.TeamMember(0, 0).leechSeed);
        CHECK(r.TeamMember(0, 0).partialTrapTurns == 0 && r.TeamMember(0, 0).partialTrapMove.empty() &&
              r.TeamMember(0, 0).partialTrapDivisor == 8 && r.TeamMember(0, 0).partialTrapSourceSide == -1 &&
              r.TeamMember(0, 0).partialTrapSourceTeam == -1);
        CHECK(r.TeamMember(0, 0).baseSpeciesId == "mew" && r.TeamMember(0, 0).megaFormId.empty());
        CHECK(r.TeamMember(0, 0).teraType == "psychic" && r.TeamMember(0, 0).teraTypeActive.empty() &&
              !r.TeamMember(0, 0).terastallized);
        CHECK(!r.TeamMember(0, 0).megad && !r.TeamMember(0, 0).primal && !r.TeamMember(0, 0).gigantamaxFactor);
        CHECK(!r.TeamMember(0, 0).dynamaxed && r.TeamMember(0, 0).dynamaxTurns == 0 && r.TeamMember(0, 0).dynamaxLevel == 10);
        CHECK(r.TeamMember(0, 0).baseMaxHp == r.TeamMember(0, 0).stats[StatHp]);
        {
            bool stellarDefault = true;
            for (bool b : r.TeamMember(0, 0).stellarBoosted) {
                if (b) stellarDefault = false;
            }
            CHECK(stellarDefault);
        }
        CHECK(r.TeamMember(0, 0).gmaxChiStrikeLayers == 0 && !r.TeamMember(0, 0).followMe && !r.TeamMember(0, 0).tailwind);
        CHECK(r.TeamMember(0, 0).lastMoveBaseId.empty() && !r.TeamMember(0, 0).lastMoveWasZ && !r.TeamMember(0, 0).lastMoveWasMax);
        CHECK(!r.TeamMember(0, 0).cursed && r.TeamMember(0, 0).tauntTurns == 0 && r.TeamMember(0, 0).encoreTurns == 0 &&
              r.TeamMember(0, 0).encoreMoveId.empty() && r.TeamMember(0, 0).disableTurns == 0 &&
              r.TeamMember(0, 0).disableMoveId.empty());
        CHECK(!r.TeamMember(0, 0).torment && !r.TeamMember(0, 0).imprison && r.TeamMember(0, 0).perishTurns == 0 &&
              r.TeamMember(0, 0).yawnTurns == 0 && !r.TeamMember(0, 0).destinyBond);
        CHECK(r.TeamMember(0, 0).stockpileLayers == 0 && r.TeamMember(0, 0).stockpileDefDebt == 0 &&
              r.TeamMember(0, 0).stockpileSpdDebt == 0 && !r.TeamMember(0, 0).counterArmed &&
              r.TeamMember(0, 0).counterDamage == 0 && !r.TeamMember(0, 0).counterHasTarget &&
              !r.TeamMember(0, 0).mirrorCoatArmed && r.TeamMember(0, 0).mirrorCoatDamage == 0 &&
              !r.TeamMember(0, 0).mirrorCoatHasTarget && r.TeamMember(0, 0).lastDamagedByDamage == 0 &&
              !r.TeamMember(0, 0).lastDamagedByThisTurn && !r.TeamMember(0, 0).flingPending);
        CHECK(!r.MegaUsed(0) && !r.MegaUsed(1) && !r.DynamaxUsed(0) && !r.TeraUsed(0) && !r.ZMoveUsed(0));
        CHECK(r.SideLayers(0, "tailwind") == 0 && r.SideLayers(0, "healreplacement") == 0 &&
              r.SideLayers(0, "gmaxsteelsurge") == 0);
        CHECK(r.SideConditionTurnsLeft(0, "gmaxwildfire") == 0 && r.SideConditionTurnsLeft(0, "tailwind") == 0);
        CHECK(r.CurrentTerrain() == Terrain::None && r.TerrainTurnsLeft() == 0);
        CHECK(r.SideConditionTurnsLeft(0, "reflect") == 0 && !r.NeedsPivotSwitch(0));
        CHECK(r.Winner() == fresh.Winner() && r.TurnCount() == fresh.TurnCount());
        CHECK(r.Serialize() == freshSnap);
        CHECK(r.Serialize() != JsonToString(m)); // los campos opcionales ausentes se reemiten con su defecto
    }
}

TEST(save_roundtrip_m1l_substitute_and_protect) {
    CcData& d = D();
    // Flujo real M1l-a (sondas m1l_sub_cost / m1l_sub_psychic y m1l_protect_stall_rng):
    // T1 Snorlax crea sustituto (235 -> 177, sub 58); T2 Psychic de Mew lo deja en 10; T3 Protect (stall 3).
    ScriptedRng rng({0, 23, 15, 0, 0});
    Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"splash", "psychic"})},
             std::vector<BattlePokemon>{Mon("snorlax", 50, {"substitute", "protect", "splash"})}, rng);
    b.Start();
    b.ChooseMove(0, 0); b.ChooseMove(1, 0); b.Step(); // T1: sin RNG
    CHECK(b.Get(1).hp == 177 && b.Get(1).subHp == 58 && b.SubstituteHp(1) == 58 && b.SubstituteHp(0) == -1);
    CHECK(b.Get(1).lastMoveId == "substitute" && b.Get(1).activeTurns == 2 && !b.Get(1).leechSeed); // M1l-b: iniciales = 1 + turno
    CHECK(b.Get(1).lastTurnMoveSucceeded && b.Get(0).lastTurnMoveSucceeded);
    CHECK(rng.Remaining() == 5);
    b.ChooseMove(0, 1); b.ChooseMove(1, 2); b.Step(); // T2: Psychic vs sustituto 58 -> 10 (4 tiradas)
    CHECK(b.Get(1).hp == 177 && b.Get(1).subHp == 10 && b.Get(1).boosts[StatSpd] == 0);
    CHECK(b.Get(0).lastMoveId == "psychic" && b.Get(1).lastMoveId == "splash" && b.Get(1).activeTurns == 3);
    CHECK(rng.Remaining() == 1);
    b.ChooseMove(0, 0); b.ChooseMove(1, 1); b.Step(); // T3: Protect (primer uso, sin tirada) -> stall 3, dur 1 tras residual
    CHECK(b.Get(1).subHp == 10 && b.Get(1).protectKind.empty() && b.Get(1).stallTurns == 1 && b.Get(1).stallCounter == 3);
    CHECK(b.Get(1).lastMoveId == "protect" && b.Get(1).activeTurns == 4 && b.Get(0).lastMoveId == "splash");
    CHECK(b.Get(1).lastTurnMoveSucceeded && b.Get(0).lastTurnMoveSucceeded);
    CHECK(b.Get(1).hp == 177 && b.Get(0).hp == 175);
    CHECK(rng.Remaining() == 1); // queda el raw 0 para el Protect consecutivo de T4
    const std::string snap = b.Serialize();
    const Json root = ParseJson(snap);
    CHECK(root.At("team").AsArray()[1].AsArray()[0].At("sub").AsInt() == 10);
    CHECK(root.At("team").AsArray()[1].AsArray()[0].At("stallTurns").AsInt() == 1);
    CHECK(root.At("team").AsArray()[1].AsArray()[0].At("stallCounter").AsInt() == 3);
    CHECK(root.At("team").AsArray()[1].AsArray()[0].At("lastMoveId").AsString() == "protect");
    CHECK(root.At("team").AsArray()[1].AsArray()[0].At("activeTurns").AsInt() == 4);
    ScriptedRng rngR({});
    Battle r = Battle::Restore(d, snap, rngR);
    CHECK(r.Serialize() == snap);
    CHECK(r.SubstituteHp(1) == 10 && r.Get(1).stallTurns == 1 && r.Get(1).stallCounter == 3 &&
          r.Get(1).lastMoveId == "protect" && r.Get(1).activeTurns == 4);
    CHECK(SameBattlePokemon(r.TeamMember(0, 0), b.TeamMember(0, 0)));
    CHECK(SameBattlePokemon(r.TeamMember(1, 0), b.TeamMember(1, 0)));
    // T4: Protect consecutivo (Random(3) raw 0 -> exito, contador 9) en original y restaurado
    for (Battle* pb : {&b, &r}) {
        pb->ChooseMove(0, 0);
        pb->ChooseMove(1, 1);
        CHECK(pb->BothChosen());
        pb->Step();
    }
    CHECK(SameEvents(b.Events(), r.Events()));
    CHECK(r.Get(1).stallTurns == 1 && r.Get(1).stallCounter == 9 && r.Get(1).lastMoveId == "protect");
    CHECK(r.Get(1).subHp == 10 && r.Get(1).activeTurns == 5 && r.Get(0).activeTurns == 5);
    CHECK(rng.Empty() && rngR.Empty());
    CHECK(r.Serialize() == b.Serialize());
}

TEST(save_roundtrip_m1k_gimmicks) {
    CcData& d = D();
    // (a) Mega Garchomp: T1 Tackle 33; T2 SetMegaChoice + Dragon Claw 102; snapshot; restaurar y jugar T3.
    {
        ScriptedRng rng({0, 15, 15, 0, 23, 15, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MK("garchomp", "runaway", "garchompite", {"dragonclaw", "splash"})},
                 std::vector<BattlePokemon>{MK("snorlax", "runaway", "", {"tackle", "splash"}, {0, 252, 0, 0, 0, 0})}, rng);
        b.Start();
        b.ChooseMove(0, 1); b.ChooseMove(1, 0); b.Step(); // T1
        CHECK(b.Get(0).hp == 150 && b.Get(0).stats[StatHp] == 183);
        CHECK(b.SetMegaChoice(0));
        b.ChooseMove(0, 0); b.ChooseMove(1, 1); b.Step(); // T2 Mega + Dragon Claw
        CHECK(b.Get(0).speciesId == "garchompmega" && b.Get(0).megad && b.MegaUsed(0) && b.Get(1).hp == 133);
        CHECK(b.Get(0).megaFormId == "garchompmega" && b.Get(0).baseSpeciesId == "garchomp" && b.Get(0).abilityId == "sandforce");
        const std::string snap = b.Serialize();
        const Json mroot = ParseJson(snap);
        CHECK(mroot.At("megaUsed").AsArray()[0].AsBool());
        CHECK(mroot.At("team").AsArray()[0].AsArray()[0].At("baseSpeciesId").AsString() == "garchomp");
        ScriptedRng rngR({});
        Battle r = Battle::Restore(d, snap, rngR);
        CHECK(r.Serialize() == snap);
        CHECK(r.MegaUsed(0) && r.Get(0).megad && r.Get(0).speciesId == "garchompmega");
        CHECK(r.Get(0).megaFormId == "garchompmega" && r.Get(0).abilityId == "sandforce" && r.Get(0).stats[StatAtk] == 190);
        CHECK(SameBattlePokemon(r.TeamMember(0, 0), b.TeamMember(0, 0)));
        CHECK(SameBattlePokemon(r.TeamMember(1, 0), b.TeamMember(1, 0)));
        for (Battle* pb : {&b, &r}) {
            pb->ChooseMove(0, 1);
            pb->ChooseMove(1, 0);
            CHECK(pb->BothChosen());
            pb->Step();
        }
        CHECK(SameEvents(b.Events(), r.Events()));
        CHECK(r.Serialize() == b.Serialize());
        CHECK(rng.Empty() && rngR.Empty());
    }
    // (b) Z-movimiento: Mew @ Psychium Z; T1 Z Psychic (Shattered Psyche 235->118, PP 10->9); T2 Psychic normal
    // (->58, PP 9->8); snapshot con zMoveUsed; restaurar y T3 Psychic normal (KO 58->0, winner 0).
    {
        ScriptedRng rng({23, 15, 0, 23, 15, 99, 0, 23, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{MK("mew", "runaway", "psychiumz", {"splash", "psychic"}, {0, 0, 0, 252, 0, 0})},
                 std::vector<BattlePokemon>{MK("snorlax", "runaway", "", {"splash"})}, rng);
        b.Start();
        CHECK(b.SetZMoveChoice(0));
        b.ChooseMove(0, 1); b.ChooseMove(1, 0); b.Step(); // T1 Z
        CHECK(b.Get(1).hp == 118 && b.ZMoveUsed(0) && b.Get(0).pp[1] == 9);
        b.ChooseMove(0, 1); b.ChooseMove(1, 0); b.Step(); // T2 Psychic normal
        CHECK(b.Get(1).hp == 58 && b.Get(0).pp[1] == 8 && rng.Remaining() == 4);
        const std::string snap = b.Serialize();
        const Json root = ParseJson(snap);
        CHECK(root.At("zMoveUsed").AsArray()[0].AsBool() && !root.At("teraUsed").AsArray()[0].AsBool());
        ScriptedRng rngR({});
        Battle r = Battle::Restore(d, snap, rngR);
        CHECK(r.Serialize() == snap);
        CHECK(r.ZMoveUsed(0) && !r.TeraUsed(0) && r.Get(0).pp[1] == 8);
        CHECK(SameBattlePokemon(r.TeamMember(0, 0), b.TeamMember(0, 0)));
        CHECK(SameBattlePokemon(r.TeamMember(1, 0), b.TeamMember(1, 0)));
        for (Battle* pb : {&b, &r}) {
            pb->ChooseMove(0, 1);
            pb->ChooseMove(1, 0);
            CHECK(pb->BothChosen());
            pb->Step();
        }
        CHECK(SameEvents(b.Events(), r.Events()));
        CHECK(r.Winner() == 0 && b.Winner() == 0 && r.Get(1).fainted);
        CHECK(r.Serialize() == b.Serialize());
        CHECK(rng.Empty() && rngR.Empty());
    }
    // (b2) Tera: Charizard tera Fuego; T1 flamethrower Tera (Snorlax 235->149, 86); snapshot con terastallized y
    // teraTypeActive; restaurar y T2 flamethrower Tera (149->63) en original y restaurado.
    {
        ScriptedRng rng({0, 23, 15, 99, 0, 23, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{MK("charizard", "runaway", "", {"flamethrower"}, {0, 0, 0, 252, 0, 0}, "fire")},
                 std::vector<BattlePokemon>{MK("snorlax", "runaway", "", {"splash"})}, rng);
        b.Start();
        CHECK(b.SetTeraChoice(0, "fire"));
        b.ChooseMove(0, 0); b.ChooseMove(1, 0); b.Step(); // T1 Tera + Flamethrower
        CHECK(b.Get(0).terastallized && b.Get(0).teraTypeActive == "fire" && b.Get(0).teraType == "fire" && b.TeraUsed(0));
        CHECK(b.Get(1).hp == 149 && rng.Remaining() == 4);
        const std::string snap = b.Serialize();
        const Json root = ParseJson(snap);
        CHECK(root.At("teraUsed").AsArray()[0].AsBool());
        CHECK(root.At("team").AsArray()[0].AsArray()[0].At("terastallized").AsBool());
        CHECK(root.At("team").AsArray()[0].AsArray()[0].At("teraTypeActive").AsString() == "fire");
        ScriptedRng rngR({});
        Battle r = Battle::Restore(d, snap, rngR);
        CHECK(r.Serialize() == snap);
        CHECK(r.IsTerastallized(0) && r.TeraUsed(0) && r.Get(0).teraTypeActive == "fire" && !r.MegaUsed(0));
        CHECK(SameBattlePokemon(r.TeamMember(0, 0), b.TeamMember(0, 0)));
        CHECK(SameBattlePokemon(r.TeamMember(1, 0), b.TeamMember(1, 0)));
        for (Battle* pb : {&b, &r}) {
            pb->ChooseMove(0, 0);
            pb->ChooseMove(1, 0);
            CHECK(pb->BothChosen());
            pb->Step();
        }
        CHECK(SameEvents(b.Events(), r.Events()));
        CHECK(b.Get(1).hp == 63 && r.Get(1).hp == 63 && r.Winner() == -1);
        CHECK(r.Serialize() == b.Serialize());
        CHECK(rng.Empty() && rngR.Empty());
    }
    // (c) G-Max Wildfire + Dynamax + Max Guard: Charizard G-Max vs Blissey; snapshot tras T1 (dynamaxed, 2 turnos
    // restantes, gmaxwildfire 3); continuar T2 (Max Guard) y T3 (Max Guard con Random(3)=0, expira Dynamax).
    {
        ScriptedRng rng({23, 15, 0});
        Battle b(d, std::vector<BattlePokemon>{MK("charizard", "runaway", "", {"flamethrower", "splash"}, {0, 0, 0, 252, 0, 0})},
                 std::vector<BattlePokemon>{MK("blissey", "runaway", "", {"splash"}, {252, 0, 0, 0, 252, 0})}, rng);
        b.Mutable(0).gigantamaxFactor = true;
        b.Start();
        CHECK(b.SetDynamaxChoice(0));
        b.ChooseMove(0, 0); b.ChooseMove(1, 0); b.Step(); // T1 G-Max Wildfire
        CHECK(b.IsDynamaxed(0) && b.Get(0).dynamaxTurns == 1 && b.DynamaxTurnsLeft(0) == 2 && b.DynamaxUsed(0));
        CHECK(b.Get(1).hp == 238 && b.SideLayers(1, "gmaxwildfire") == 1 && b.SideConditionTurnsLeft(1, "gmaxwildfire") == 3);
        CHECK(b.Get(0).baseMaxHp == 153 && b.Get(0).stats[StatHp] == 306 && b.Get(0).hp == 306);
        CHECK(rng.Remaining() == 1);
        const std::string snap = b.Serialize();
        const Json root = ParseJson(snap);
        CHECK(root.At("team").AsArray()[0].AsArray()[0].At("dynamaxed").AsBool());
        CHECK(root.At("sides").AsArray()[1].At("gmaxwildfire").AsInt() == 3);
        ScriptedRng rngR({});
        Battle r = Battle::Restore(d, snap, rngR);
        CHECK(r.Serialize() == snap);
        CHECK(r.IsDynamaxed(0) && r.DynamaxTurnsLeft(0) == 2 && r.DynamaxUsed(0) && r.Get(0).gigantamaxFactor);
        CHECK(r.Get(0).baseMaxHp == 153 && r.Get(0).stats[StatHp] == 306);
        CHECK(r.SideConditionTurnsLeft(1, "gmaxwildfire") == 3 && r.SideLayers(1, "gmaxwildfire") == 1);
        CHECK(SameBattlePokemon(r.TeamMember(0, 0), b.TeamMember(0, 0)));
        CHECK(SameBattlePokemon(r.TeamMember(1, 0), b.TeamMember(1, 0)));
        for (Battle* pb : {&b, &r}) {
            pb->ChooseMove(0, 1);
            pb->ChooseMove(1, 0);
            CHECK(pb->BothChosen());
            pb->Step();
        }
        CHECK(SameEvents(b.Events(), r.Events()));
        CHECK(b.Get(1).hp == 178 && r.Get(1).hp == 178 && r.SideConditionTurnsLeft(1, "gmaxwildfire") == 2);
        for (Battle* pb : {&b, &r}) {
            pb->ChooseMove(0, 1);
            pb->ChooseMove(1, 0);
            CHECK(pb->BothChosen());
            pb->Step();
        }
        CHECK(SameEvents(b.Events(), r.Events()));
        CHECK(!b.IsDynamaxed(0) && !r.IsDynamaxed(0) && r.Get(1).hp == 118 && b.Get(1).hp == 118);
        CHECK(r.Serialize() == b.Serialize());
        CHECK(rng.Empty() && rngR.Empty());
    }
    // (d) Clima extremo (Groudon @ Red Orb -> Desolate Land persistente) y Tailwind: snapshot tras T2, restaurar
    // y comprobar que al salir la fuente el clima extremo termina y Tailwind sigue su contador.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{MK("mew", "runaway", "", {"tailwind", "splash"}),
                                                MK("groudon", "runaway", "redorb", {"splash"})},
                 std::vector<BattlePokemon>{MK("snorlax", "runaway", "", {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0); b.ChooseMove(1, 0); b.Step(); // T1 Tailwind (lado 0; queda en 3 tras el residual)
        CHECK(b.SideLayers(0, "tailwind") == 1 && b.SideConditionTurnsLeft(0, "tailwind") == 3 && b.Get(0).tailwind);
        CHECK(rng.Empty());
        b.ChooseSwitch(0, 1); b.ChooseMove(1, 0); b.Step(); // T2 entra Groudon -> Groudon-Primal + Desolate Land
        CHECK(b.Get(0).speciesId == "groudonprimal" && b.Get(0).primal && b.Get(0).abilityId == "desolateland");
        CHECK(b.CurrentWeather() == Weather::DesolateLand && b.WeatherTurnsLeft() == 0);
        CHECK(b.SideConditionTurnsLeft(0, "tailwind") == 2);
        const std::string snap = b.Serialize();
        const Json root = ParseJson(snap);
        CHECK(root.At("weather").AsString() == "desolateland" && root.At("extremeWeatherSource").AsInt() == 0);
        CHECK(root.At("sides").AsArray()[0].At("tailwindTurns").AsInt() == 2);
        ScriptedRng rngR({});
        Battle r = Battle::Restore(d, snap, rngR);
        CHECK(r.Serialize() == snap);
        CHECK(r.CurrentWeather() == Weather::DesolateLand && r.WeatherTurnsLeft() == 0);
        CHECK(r.Get(0).speciesId == "groudonprimal" && r.Get(0).primal && r.SideConditionTurnsLeft(0, "tailwind") == 2);
        CHECK(SameBattlePokemon(r.TeamMember(0, 0), b.TeamMember(0, 0)));
        CHECK(SameBattlePokemon(r.TeamMember(0, 1), b.TeamMember(0, 1)));
        for (Battle* pb : {&b, &r}) {
            pb->ChooseSwitch(0, 0);
            pb->ChooseMove(1, 0);
            CHECK(pb->BothChosen());
            pb->Step();
        }
        CHECK(SameEvents(b.Events(), r.Events()));
        CHECK(r.CurrentWeather() == Weather::None && r.WeatherTurnsLeft() == 0);
        CHECK(r.SideConditionTurnsLeft(0, "tailwind") == 1);
        CHECK(r.Get(0).tailwind);
        CHECK(r.Serialize() == b.Serialize());
        CHECK(rng.Empty() && rngR.Empty());
    }
}

// ---------------------------------------------------------------- M1l-d: movimientos daninos con basePower 0

TEST(m1ld_ohko_accuracy_level_type_sash) {
    CcData& d = D();
    CHECK(d.Move("fissure").ohko == "true");
    CHECK(d.Move("guillotine").ohko == "true");
    CHECK(d.Move("horndrill").ohko == "true");
    CHECK(d.Move("sheercold").ohko == "ice");
    CHECK(d.Move("tackle").ohko.empty());
    auto run1 = [&](BattlePokemon a, BattlePokemon b, std::vector<int> q) {
        ScriptedRng rng(q);
        Battle bt(d, std::vector<BattlePokemon>{a}, std::vector<BattlePokemon>{b}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(rng.Empty());
        return bt;
    };
    // Sonda m1ld_ohko_fissure_hit: Mew Fisura vs Snorlax mismo nivel, raw 0 (<30) acierta, sin crit/roll.
    {
        Battle bt = run1(Mon("mew", 50, {"fissure"}), Mon("snorlax", 50, {"splash"}), {0});
        CHECK(bt.Get(1).fainted && bt.Get(1).hp == 0);
        CHECK(bt.Winner() == 0);
    }
    // Sonda m1ld_ohko_fissure_miss: raw 30 no < 30.
    {
        Battle bt = run1(Mon("mew", 50, {"fissure"}), Mon("snorlax", 50, {"splash"}), {30});
        CHECK(!bt.Get(1).fainted && bt.Get(1).hp == 235);
        CHECK(bt.FindEvent(EventType::Miss) != nullptr);
        CHECK(bt.Winner() == -1);
        CHECK(bt.Get(0).lastTurnMoveFailed);
    }
    // Sondas m1ld_ohko_level_boost: L50 vs L5 accuracy 30 + 45 = 75: raw 74 acierta, 75 falla.
    {
        Battle hit = run1(Mon("mew", 50, {"fissure"}), Mon("snorlax", 5, {"splash"}), {74});
        CHECK(hit.Get(1).fainted && hit.Winner() == 0);
        Battle miss = run1(Mon("mew", 50, {"fissure"}), Mon("snorlax", 5, {"splash"}), {75});
        CHECK(!miss.Get(1).fainted && miss.Get(1).hp == 32);
        CHECK(miss.FindEvent(EventType::Miss) != nullptr);
    }
    // Sonda m1ld_ohko_level_immune: L5 vs L50 -> -immune [ohko] sin tirada.
    {
        ScriptedRng rng({});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 5, {"fissure"})},
                  std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        bool imm = false;
        for (const Event& e : bt.Events()) {
            if (e.type == EventType::Failed && e.text == "ohkoimmune" && e.moveId == "fissure" && e.side == 0) imm = true;
        }
        CHECK(imm);
        CHECK(bt.Get(1).hp == 235);
        CHECK(bt.Get(0).lastTurnMoveFailed);
        CHECK(rng.Empty());
    }
    // Sheer Cold: usuario no Hielo accuracy 20 (raw 19 acierta / 20 falla); usuario Hielo accuracy 30 (29 acierta / 30 falla).
    CHECK(run1(Mon("mew", 50, {"sheercold"}), Mon("snorlax", 50, {"splash"}), {19}).Get(1).fainted);
    {
        Battle miss = run1(Mon("mew", 50, {"sheercold"}), Mon("snorlax", 50, {"splash"}), {20});
        CHECK(!miss.Get(1).fainted && miss.FindEvent(EventType::Miss) != nullptr);
    }
    CHECK(run1(Mon("glalie", 50, {"sheercold"}), Mon("snorlax", 50, {"splash"}), {29}).Get(1).fainted);
    {
        Battle miss = run1(Mon("glalie", 50, {"sheercold"}), Mon("snorlax", 50, {"splash"}), {30});
        CHECK(!miss.Get(1).fainted && miss.FindEvent(EventType::Miss) != nullptr);
    }
    // Sheer Cold contra objetivo Hielo: -immune [ohko] sin tirada (tambien si el usuario es Hielo).
    // Objetivo Spheal (Hielo/Agua, mas lento que Mew y Glalie) para evitar empate de velocidad.
    {
        for (const char* user : {"mew", "glalie"}) {
            ScriptedRng rng({});
            Battle bt(d, std::vector<BattlePokemon>{Mon(user, 50, {"sheercold"})},
                      std::vector<BattlePokemon>{Mon("spheal", 50, {"splash"})}, rng);
            bt.Start();
            bt.ChooseMove(0, 0);
            bt.ChooseMove(1, 0);
            bt.Step();
            bool imm = false;
            for (const Event& e : bt.Events()) {
                if (e.type == EventType::Failed && e.text == "ohkoimmune" && e.moveId == "sheercold") imm = true;
            }
            CHECK(imm);
            CHECK(!bt.Get(1).fainted && bt.Get(1).hp == 145);
            CHECK(rng.Empty());
        }
    }
    // Fissure contra Volador: inmunidad de tipo antes de precision, sin tirada.
    {
        ScriptedRng rng({});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"fissure"})},
                  std::vector<BattlePokemon>{Mon("pidgeot", 50, {"splash"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        bool typeImm = false;
        for (const Event& e : bt.Events()) {
            if (e.type == EventType::Failed && e.text == "typeimmune" && e.moveId == "fissure") typeImm = true;
        }
        CHECK(typeImm);
        CHECK(bt.Get(1).hp == 158);
        CHECK(rng.Empty());
    }
    // Sonda m1ld_ohko_focus_sash: Banda Focus deja 1 PS a PS lleno y se consume, sin debilitar.
    {
        Battle bt = run1(Mon("mew", 50, {"fissure"}), MonIt("snorlax", 50, "", "focussash", {"splash"}), {0});
        CHECK(bt.Get(1).hp == 1 && !bt.Get(1).fainted);
        CHECK(bt.Get(1).itemId.empty());
        CHECK(bt.Winner() == -1);
    }
    // Los OHKO ignoran etapas de precision/evasion (raw 29 acierta con evasion +6 o precision -6).
    {
        ScriptedRng rng({29});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"fissure"})},
                  std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        bt.Start();
        bt.Mutable(1).boosts[StatEvasion] = 6;
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(bt.Get(1).fainted);
        CHECK(rng.Empty());
        ScriptedRng rng2({29});
        Battle bt2(d, std::vector<BattlePokemon>{Mon("mew", 50, {"fissure"})},
                   std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng2);
        bt2.Start();
        bt2.Mutable(0).boosts[StatAccuracy] = -6;
        bt2.ChooseMove(0, 0);
        bt2.ChooseMove(1, 0);
        bt2.Step();
        CHECK(bt2.Get(1).fainted);
        CHECK(rng2.Empty());
    }
}

TEST(m1ld_counter_mirrorcoat_metalburst_comeuppance) {
    CcData& d = D();
    auto run1 = [&](BattlePokemon a, BattlePokemon b, std::vector<int> q) {
        ScriptedRng rng(q);
        Battle bt(d, std::vector<BattlePokemon>{a}, std::vector<BattlePokemon>{b}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(rng.Empty());
        return bt;
    };
    // Sonda m1ld_counter_tackle: Snorlax Tackle 25 (Mew 150) y Mew Counter 50 (Snorlax 185).
    {
        Battle bt = run1(Mon("mew", 50, {"counter"}), Mon("snorlax", 50, {"tackle"}), {0, 23, 15, 0});
        CHECK(bt.Get(0).hp == 150 && bt.Get(1).hp == 185);
    }
    // Sonda m1ld_counter_fail: sin dano fisico recibido este turno falla antes de la precision.
    {
        ScriptedRng rng({});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"counter"})},
                  std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        bool fail = false;
        for (const Event& e : bt.Events()) {
            if (e.type == EventType::Failed && e.moveId == "counter" && e.side == 0 && e.text == "noeffect") fail = true;
        }
        CHECK(fail);
        CHECK(bt.Get(0).lastTurnMoveFailed && bt.Get(0).hp == 175 && bt.Get(1).hp == 235);
        CHECK(rng.Empty());
    }
    // Sonda m1ld_counter_ghost: Gengar Shadow Claw 56 a Mew y Counter inmuno por tipo (Fantasma) sin precision.
    {
        ScriptedRng rng({0, 7, 15});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"counter"})},
                  std::vector<BattlePokemon>{Mon("gengar", 50, {"shadowclaw"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        bool imm = false;
        for (const Event& e : bt.Events()) {
            if (e.type == EventType::Failed && e.text == "typeimmune" && e.moveId == "counter") imm = true;
        }
        CHECK(imm);
        CHECK(bt.Get(0).hp == 119 && bt.Get(1).hp == 135);
        CHECK(rng.Empty());
    }
    // Counter con multigolpe (Bullet Seed 2x11): devuelve 2 x ultimo golpe = 22.
    {
        Battle bt = run1(Mon("mew", 50, {"counter"}), Mon("snorlax", 50, {"bulletseed"}), {0, 0, 23, 15, 23, 15, 0});
        CHECK(bt.Get(0).hp == 153 && bt.Get(1).hp == 213);
    }
    // Counter tras dano fijo fisico (Seismic Toss 50 -> 100).
    {
        Battle bt = run1(Mon("mew", 50, {"counter"}), Mon("snorlax", 50, {"seismictoss"}), {0, 0});
        CHECK(bt.Get(0).hp == 125 && bt.Get(1).hp == 135);
    }
    // Sonda m1ld_mirrorcoat_swift: Swift critico 40 a Mew -> Mirror Coat 80 a Snorlax (155).
    {
        Battle bt = run1(Mon("mew", 50, {"mirrorcoat"}), Mon("snorlax", 50, {"swift"}), {0, 23, 0});
        CHECK(bt.Get(0).hp == 135 && bt.Get(1).hp == 155);
    }
    // Mirror Coat tras dano fijo especial (Night Shade 50 -> 100).
    {
        Battle bt = run1(Mon("mew", 50, {"mirrorcoat"}), Mon("snorlax", 50, {"nightshade"}), {0, 0});
        CHECK(bt.Get(0).hp == 125 && bt.Get(1).hp == 135);
    }
    // Sonda m1ld_metalburst: Mew Tackle 22 (Snorlax 213) y Metal Burst 33 (Mew 142).
    {
        Battle bt = run1(Mon("mew", 50, {"tackle"}), Mon("snorlax", 50, {"metalburst"}), {0, 23, 15, 0});
        CHECK(bt.Get(0).hp == 142 && bt.Get(1).hp == 213);
    }
    // Sonda m1ld_metalburst_fail: Mew mas rapido usa Metal Burst sin dano previo -> falla sin tirada.
    {
        ScriptedRng rng({});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"metalburst"})},
                  std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        bool fail = false;
        for (const Event& e : bt.Events()) {
            if (e.type == EventType::Failed && e.moveId == "metalburst" && e.side == 0 && e.text == "noeffect") fail = true;
        }
        CHECK(fail);
        CHECK(bt.Get(0).lastTurnMoveFailed && bt.Get(0).hp == 175 && bt.Get(1).hp == 235);
        CHECK(rng.Empty());
    }
    // Metal Burst tras dano fijo (Seismic Toss 50 -> 75).
    {
        Battle bt = run1(Mon("mew", 50, {"seismictoss"}), Mon("snorlax", 50, {"metalburst"}), {0, 0});
        CHECK(bt.Get(0).hp == 100 && bt.Get(1).hp == 185);
    }
    // Sonda m1ld_comeuppance: identico a Metal Burst.
    {
        Battle bt = run1(Mon("mew", 50, {"tackle"}), Mon("snorlax", 50, {"comeuppance"}), {0, 23, 15, 0});
        CHECK(bt.Get(0).hp == 142 && bt.Get(1).hp == 213);
    }
    // lastDamagedBy se reinicia cada turno: T2 Metal Burst falla aunque T1 hubiera recibido dano.
    {
        ScriptedRng rng({0, 23, 15, 0});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"tackle", "splash"})},
                  std::vector<BattlePokemon>{Mon("snorlax", 50, {"metalburst"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(bt.Get(0).hp == 142 && bt.Get(1).hp == 213);
        bt.ChooseMove(0, 1);
        bt.ChooseMove(1, 0);
        bt.Step();
        bool fail = false;
        for (const Event& e : bt.Events()) {
            if (e.type == EventType::Failed && e.moveId == "metalburst" && e.side == 1 && e.text == "noeffect") fail = true;
        }
        CHECK(fail);
        CHECK(bt.Get(0).hp == 142 && bt.Get(1).hp == 213);
        CHECK(rng.Empty());
    }
}

TEST(m1ld_fixed_fraction_moves) {
    CcData& d = D();
    auto run1 = [&](BattlePokemon a, BattlePokemon b, std::vector<int> q, int hpA = -1, int hpB = -1) {
        ScriptedRng rng(q);
        Battle bt(d, std::vector<BattlePokemon>{a}, std::vector<BattlePokemon>{b}, rng);
        bt.Start();
        if (hpA >= 0) bt.Mutable(0).hp = hpA;
        if (hpB >= 0) bt.Mutable(1).hp = hpB;
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(rng.Empty());
        return bt;
    };
    // Sonda m1ld_endeavor: Mew 50 vs Snorlax 235 -> 185 de dano (Snorlax 50).
    {
        Battle bt = run1(Mon("mew", 50, {"endeavor"}), Mon("snorlax", 50, {"splash"}), {0}, 50);
        CHECK(bt.Get(1).hp == 50 && bt.Get(0).hp == 50);
    }
    // Endeavor con PS iguales: -immune antes de precision, sin tirada.
    {
        ScriptedRng rng({});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"endeavor"})},
                  std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        bt.Start();
        bt.Mutable(0).hp = 50;
        bt.Mutable(1).hp = 50;
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        bool imm = false;
        for (const Event& e : bt.Events()) {
            if (e.type == EventType::Failed && e.text == "immune" && e.moveId == "endeavor" && e.side == 0) imm = true;
        }
        CHECK(imm);
        CHECK(bt.Get(1).hp == 50 && bt.Get(0).lastTurnMoveFailed);
        CHECK(rng.Empty());
    }
    // Endeavor contra Fantasma: inmunidad de tipo Normal sin tirada.
    {
        ScriptedRng rng({});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"endeavor"})},
                  std::vector<BattlePokemon>{Mon("gengar", 50, {"splash"})}, rng);
        bt.Start();
        bt.Mutable(0).hp = 50;
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        bool imm = false;
        for (const Event& e : bt.Events()) {
            if (e.type == EventType::Failed && e.text == "typeimmune" && e.moveId == "endeavor") imm = true;
        }
        CHECK(imm);
        CHECK(bt.Get(1).hp == 135 && bt.Get(0).hp == 50);
        CHECK(rng.Empty());
    }
    // Sondas m1ld_superfang / ruination / naturesmadness: 235 -> 118 (117 de dano).
    CHECK(run1(Mon("mew", 50, {"superfang"}), Mon("snorlax", 50, {"splash"}), {0}).Get(1).hp == 118);
    CHECK(run1(Mon("mew", 50, {"ruination"}), Mon("snorlax", 50, {"splash"}), {0}).Get(1).hp == 118);
    CHECK(run1(Mon("mew", 50, {"naturesmadness"}), Mon("snorlax", 50, {"splash"}), {0}).Get(1).hp == 118);
    // Super Fang contra Fantasma: inmuno sin tirada.
    {
        ScriptedRng rng({});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"superfang"})},
                  std::vector<BattlePokemon>{Mon("gengar", 50, {"splash"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        bool imm = false;
        for (const Event& e : bt.Events()) {
            if (e.type == EventType::Failed && e.text == "typeimmune" && e.moveId == "superfang") imm = true;
        }
        CHECK(imm);
        CHECK(bt.Get(1).hp == 135);
        CHECK(rng.Empty());
    }
    // Con 1 PS, Super Fang hace 1 (clamp minimo 1) y debilita.
    {
        Battle bt = run1(Mon("mew", 50, {"superfang"}), Mon("snorlax", 50, {"splash"}), {0}, -1, 1);
        CHECK(bt.Get(1).fainted && bt.Get(1).hp == 0 && bt.Winner() == 0);
    }
    // Sonda m1ld_psywave: raw 99 -> random(50,151)=149; 149*50/100=74.5 -> 74 (Snorlax 161).
    CHECK(run1(Mon("mew", 50, {"psywave"}), Mon("snorlax", 50, {"splash"}), {0, 99}).Get(1).hp == 161);
    // Psywave raw 0 -> 50*50/100=25 (Snorlax 210).
    CHECK(run1(Mon("mew", 50, {"psywave"}), Mon("snorlax", 50, {"splash"}), {0, 0}).Get(1).hp == 210);
    // Psywave contra Siniestro (inmune a Psiquico): sin tirada.
    {
        ScriptedRng rng({});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"psywave"})},
                  std::vector<BattlePokemon>{Mon("umbreon", 50, {"splash"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        bool imm = false;
        for (const Event& e : bt.Events()) {
            if (e.type == EventType::Failed && e.text == "typeimmune" && e.moveId == "psywave") imm = true;
        }
        CHECK(imm);
        CHECK(bt.Get(1).hp == 170);
        CHECK(rng.Empty());
    }
}

TEST(m1ld_final_gambit_and_explosion) {
    CcData& d = D();
    CHECK(d.Move("explosion").selfdestruct == "always");
    CHECK(d.Move("selfdestruct").selfdestruct == "always");
    CHECK(d.Move("mistyexplosion").selfdestruct == "always");
    CHECK(d.Move("finalgambit").selfdestruct == "ifhit");
    auto run1 = [&](BattlePokemon a, BattlePokemon b, std::vector<int> q, int hpA = -1, int hpB = -1, int evaB = 0) {
        ScriptedRng rng(q);
        Battle bt(d, std::vector<BattlePokemon>{a}, std::vector<BattlePokemon>{b}, rng);
        bt.Start();
        if (hpA >= 0) bt.Mutable(0).hp = hpA;
        if (hpB >= 0) bt.Mutable(1).hp = hpB;
        if (evaB) bt.Mutable(1).boosts[StatEvasion] = evaB;
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(rng.Empty());
        return bt;
    };
    // Sonda m1ld_finalgambit: Mew 50 sacrifica su PS -> 50 de dano (Snorlax 185) y cae; gana p2.
    {
        Battle bt = run1(Mon("mew", 50, {"finalgambit"}), Mon("snorlax", 50, {"splash"}), {0}, 50);
        CHECK(bt.Get(1).hp == 185 && bt.Get(0).fainted && bt.Get(0).hp == 0);
        CHECK(bt.Winner() == 1);
    }
    // Final Gambit a PS lleno: 175 de dano (Snorlax 60).
    {
        Battle bt = run1(Mon("mew", 50, {"finalgambit"}), Mon("snorlax", 50, {"splash"}), {0});
        CHECK(bt.Get(1).hp == 60 && bt.Get(0).fainted && bt.Winner() == 1);
    }
    // Sonda m1ld_finalgambit_ghost: contra Fantasma es inmune antes de precision y el usuario NO cae.
    {
        ScriptedRng rng({});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"finalgambit"})},
                  std::vector<BattlePokemon>{Mon("gengar", 50, {"splash"})}, rng);
        bt.Start();
        bt.Mutable(0).hp = 50;
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        bool imm = false;
        for (const Event& e : bt.Events()) {
            if (e.type == EventType::Failed && e.text == "typeimmune" && e.moveId == "finalgambit") imm = true;
        }
        CHECK(imm);
        CHECK(bt.Get(0).hp == 50 && !bt.Get(0).fainted);
        CHECK(bt.Get(1).hp == 135);
        CHECK(rng.Empty());
    }
    // Final Gambit que falla precision: el usuario NO cae.
    {
        Battle bt = run1(Mon("mew", 50, {"finalgambit"}), Mon("snorlax", 50, {"splash"}), {99}, 50, -1, 1);
        CHECK(!bt.Get(0).fainted && bt.Get(0).hp == 50);
        CHECK(bt.Get(1).hp == 235 && bt.FindEvent(EventType::Miss) != nullptr);
    }
    // Final Gambit con ambos equipos agotados: v0 deja winner = -1 (empate, divergencia conocida con Showdown).
    {
        Battle bt = run1(Mon("mew", 50, {"finalgambit"}), Mon("snorlax", 50, {"splash"}), {0}, 50, 50);
        CHECK(bt.Get(0).fainted && bt.Get(1).fainted);
        CHECK(bt.Winner() == -1);
    }
    // Sonda m1ld_explosion: 250 BP fisico Normal sin mitad de Def; Mew cae y Snorlax 102.
    {
        Battle bt = run1(Mon("mew", 50, {"explosion"}), Mon("snorlax", 50, {"splash"}), {0, 23, 15});
        CHECK(bt.Get(1).hp == 102 && bt.Get(0).fainted && bt.Winner() == 1);
    }
    // Sonda m1ld_explosion_ghost: Normal inmune a Fantasma pero el usuario cae igual; sin precision.
    {
        ScriptedRng rng({});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"explosion"})},
                  std::vector<BattlePokemon>{Mon("gengar", 50, {"splash"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        bool imm = false;
        for (const Event& e : bt.Events()) {
            if (e.type == EventType::Failed && e.text == "typeimmune" && e.moveId == "explosion") imm = true;
        }
        CHECK(imm);
        CHECK(bt.Get(0).fainted && bt.Get(1).hp == 135 && bt.Winner() == 1);
        CHECK(rng.Empty());
    }
    // Explosion que falla precision (evasion +1, raw 99): el usuario cae igual y no hay crit/roll.
    {
        Battle bt = run1(Mon("mew", 50, {"explosion"}), Mon("snorlax", 50, {"splash"}), {99}, -1, -1, 1);
        CHECK(bt.FindEvent(EventType::Miss) != nullptr);
        CHECK(bt.Get(0).fainted && bt.Get(1).hp == 235 && bt.Winner() == 1);
    }
    // Sonda m1ld_selfdestruct: 200 BP -> Snorlax 128, usuario cae.
    {
        Battle bt = run1(Mon("mew", 50, {"selfdestruct"}), Mon("snorlax", 50, {"splash"}), {0, 23, 15});
        CHECK(bt.Get(1).hp == 128 && bt.Get(0).fainted && bt.Winner() == 1);
    }
    // Sonda m1ld_mistyexplosion: 100 BP Hada -> Snorlax 200, usuario cae.
    {
        Battle bt = run1(Mon("mew", 50, {"mistyexplosion"}), Mon("snorlax", 50, {"splash"}), {0, 23, 15});
        CHECK(bt.Get(1).hp == 200 && bt.Get(0).fainted && bt.Winner() == 1);
    }
}

TEST(m1ld_beatup_allies_and_bp) {
    CcData& d = D();
    // Sonda m1ld_beatup_3: Mew + Snorlax + Pikachu -> 3 golpes BP 15/16/10, danos 9+9+6 = 24 (Snorlax 211).
    {
        ScriptedRng rng({0, 23, 15, 23, 15, 23, 15});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"beatup"}), Mon("snorlax", 50, {"splash"}), Mon("pikachu", 50, {"splash"})},
                  std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(bt.Get(1).hp == 211);
        CHECK(CountEvents(bt, EventType::Crit) == 0);
        std::vector<int> dmgs;
        for (const Event& e : bt.Events()) if (e.type == EventType::Damage && e.side == 1) dmgs.push_back(e.value);
        CHECK(dmgs.size() == 3);
        if (dmgs.size() == 3) CHECK(dmgs[0] == 9 && dmgs[1] == 9 && dmgs[2] == 6);
        CHECK(rng.Empty());
    }
    // Sonda m1ld_beatup_1: solo Mew -> 1 golpe BP 15, dano 9 (Snorlax 226).
    {
        ScriptedRng rng({0, 23, 15});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"beatup"})},
                  std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(bt.Get(1).hp == 226);
        CHECK(rng.Empty());
    }
    // Sonda m1ld_beatup_order: tras cambiar a Mew (team Rayquaza, Mew, Pikachu), el orden es Mew(15), Rayquaza(20), Pikachu(10);
    // danos 9 + 11 + 6 = 26 (Snorlax 209). El activo va primero (side.pokemon[0] de Showdown).
    {
        ScriptedRng rng({0, 23, 15, 23, 15, 23, 15});
        Battle bt(d, std::vector<BattlePokemon>{Mon("rayquaza", 50, {"splash"}), Mon("mew", 50, {"beatup"}), Mon("pikachu", 50, {"splash"})},
                  std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        bt.Start();
        bt.ChooseSwitch(0, 1);
        bt.ChooseMove(1, 0);
        bt.Step();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(bt.Get(1).hp == 209);
        std::vector<int> dmgs;
        for (const Event& e : bt.Events()) if (e.type == EventType::Damage && e.side == 1) dmgs.push_back(e.value);
        CHECK(dmgs.size() == 3);
        if (dmgs.size() == 3) CHECK(dmgs[0] == 9 && dmgs[1] == 11 && dmgs[2] == 6);
        CHECK(rng.Empty());
    }
    // Aliado con estado excluido (Snorlax quemado): tras cambiar y volver a Mew, Beat Up solo golpea con Mew y Pikachu
    // (BP 15 y 10; Dark es supereficaz contra el Slowpoke Psiquico del rival: 18+12=30). Slowpoke (35) evita empates
    // de velocidad con Mew (120) y Snorlax (50).
    {
        ScriptedRng rng({0, 0, 23, 15, 23, 15});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"beatup"}), Mon("snorlax", 50, {"splash"}), Mon("pikachu", 50, {"splash"})},
                  std::vector<BattlePokemon>{Mon("slowpoke", 50, {"willowisp", "splash"})}, rng);
        bt.Start();
        bt.ChooseSwitch(0, 1); // entra Snorlax (team index 1)
        bt.ChooseMove(1, 0);   // p2 Slowpoke Will-O-Wisp (raw 0 acierta) -> Snorlax brn
        bt.Step();
        CHECK(bt.TeamMember(0, 1).status == Status::Burn);
        bt.ChooseSwitch(0, 0); // vuelve Mew (team index 0)
        bt.ChooseMove(1, 1);
        bt.Step();
        CHECK(bt.ActiveIndex(0) == 0);
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 1);
        bt.Step();
        CHECK(bt.Get(1).hp == bt.Get(1).stats[StatHp] - 30);
        std::vector<int> dmgs;
        for (const Event& e : bt.Events()) if (e.type == EventType::Damage && e.side == 1) dmgs.push_back(e.value);
        CHECK(dmgs.size() == 2);
        if (dmgs.size() == 2) CHECK(dmgs[0] == 18 && dmgs[1] == 12);
        CHECK(rng.Empty());
    }
    // El usuario con estado SI cuenta (aunque este quemado): 3 golpes con dano reducido por quemadura 4+4+3=11 -> Snorlax 224.
    {
        ScriptedRng rng({0, 23, 15, 23, 15, 23, 15});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"beatup"}), Mon("snorlax", 50, {"splash"}), Mon("pikachu", 50, {"splash"})},
                  std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        bt.Start();
        bt.Mutable(0).status = Status::Burn;
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(bt.Get(1).hp == 224);
        std::vector<int> dmgs;
        for (const Event& e : bt.Events()) if (e.type == EventType::Damage && e.side == 1) dmgs.push_back(e.value);
        CHECK(dmgs.size() == 3);
        if (dmgs.size() == 3) CHECK(dmgs[0] == 4 && dmgs[1] == 4 && dmgs[2] == 3);
        CHECK(rng.Empty());
    }
}

TEST(m1ld_magnitude_present_rng) {
    CcData& d = D();
    auto run1 = [&](BattlePokemon a, BattlePokemon b, std::vector<int> q, int hpB = -1) {
        ScriptedRng rng(q);
        Battle bt(d, std::vector<BattlePokemon>{a}, std::vector<BattlePokemon>{b}, rng);
        bt.Start();
        if (hpB >= 0) bt.Mutable(1).hp = hpB;
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(rng.Empty());
        return bt;
    };
    // Magnitude ya calculaba BP; ahora emite Activate con el numero (raw 99 -> magnitud 10, BP 150, dano 80 -> 155).
    {
        Battle bt = run1(Mon("mew", 50, {"magnitude"}), Mon("snorlax", 50, {"splash"}), {99, 0, 23, 15});
        CHECK(bt.Get(1).hp == 155);
        bool act = false;
        for (const Event& e : bt.Events()) {
            if (e.type == EventType::Activate && e.moveId == "magnitude" && e.side == 0 && e.value == 10) act = true;
        }
        CHECK(act);
    }
    // Magnitude raw 0 -> magnitud 4 / 10 BP -> 235 - 6 = 229.
    {
        Battle bt = run1(Mon("mew", 50, {"magnitude"}), Mon("snorlax", 50, {"splash"}), {0, 0, 23, 15});
        CHECK(bt.Get(1).hp == 229);
        bool act = false;
        for (const Event& e : bt.Events()) {
            if (e.type == EventType::Activate && e.moveId == "magnitude" && e.side == 0 && e.value == 4) act = true;
        }
        CHECK(act);
    }
    // Sonda m1ld_present_heal: raw 0 -> rama curacion (Random(10) y Random(100)); Snorlax 100 -> 159 (+59).
    {
        Battle bt = run1(Mon("mew", 50, {"present"}), Mon("snorlax", 50, {"splash"}), {0, 0}, 100);
        CHECK(bt.Get(1).hp == 159);
        bool heal = false;
        for (const Event& e : bt.Events()) {
            if (e.type == EventType::Heal && e.side == 1 && e.moveId == "present" && e.value == 59) heal = true;
        }
        CHECK(heal);
    }
    // Present heal a PS lleno: -fail heal y movimiento fallido (lastTurnMoveFailed).
    {
        ScriptedRng rng({0, 0});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"present"})},
                  std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        bool healFail = false;
        for (const Event& e : bt.Events()) {
            if (e.type == EventType::Failed && e.moveId == "present" && e.text == "heal" && e.side == 0) healFail = true;
        }
        CHECK(healFail);
        CHECK(bt.Get(1).hp == 235 && bt.Get(0).lastTurnMoveFailed);
        CHECK(rng.Empty());
    }
    // Sondas present_damage: raw 5 -> 40 BP (dano 22 -> 213), raw 6 -> 80 BP (43 -> 192), raw 9 -> 120 BP (64 -> 171).
    CHECK(run1(Mon("mew", 50, {"present"}), Mon("snorlax", 50, {"splash"}), {5, 0, 23, 15}).Get(1).hp == 213);
    CHECK(run1(Mon("mew", 50, {"present"}), Mon("snorlax", 50, {"splash"}), {6, 0, 23, 15}).Get(1).hp == 192);
    CHECK(run1(Mon("mew", 50, {"present"}), Mon("snorlax", 50, {"splash"}), {9, 0, 23, 15}).Get(1).hp == 171);
    // Present fallo de precision: consumidas Random(10) y Random(100), sin dano.
    {
        Battle bt = run1(Mon("mew", 50, {"present"}), Mon("snorlax", 50, {"splash"}), {5, 99});
        CHECK(bt.Get(1).hp == 235);
        CHECK(bt.FindEvent(EventType::Miss) != nullptr);
    }
    // Present contra Fantasma: Random(10) se consume en onModifyMove, luego inmunidad de tipo sin tirada de precision.
    {
        ScriptedRng rng({5});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"present"})},
                  std::vector<BattlePokemon>{Mon("gengar", 50, {"splash"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        bool imm = false;
        for (const Event& e : bt.Events()) {
            if (e.type == EventType::Failed && e.text == "typeimmune" && e.moveId == "present") imm = true;
        }
        CHECK(imm);
        CHECK(bt.Get(1).hp == 135 && bt.Get(0).lastTurnMoveFailed);
        CHECK(rng.Empty());
    }
}

TEST(m1ld_fling_natural_gift_items) {
    CcData& d = D();
    CHECK(d.items.at("leftovers").hasFling && d.items.at("leftovers").flingBasePower == 10);
    CHECK(d.items.at("lifeorb").flingBasePower == 30);
    CHECK(d.items.at("eviolite").flingBasePower == 40);
    CHECK(d.items.at("rockyhelmet").flingBasePower == 60);
    CHECK(d.items.at("assaultvest").flingBasePower == 80);
    CHECK(d.items.at("sitrusberry").hasFling && d.items.at("sitrusberry").isBerry);
    CHECK(d.items.at("sitrusberry").hasNaturalGift && d.items.at("sitrusberry").naturalGiftBasePower == 80 &&
          d.items.at("sitrusberry").naturalGiftType == "psychic");
    CHECK(d.items.at("lumberry").naturalGiftBasePower == 80 && d.items.at("lumberry").naturalGiftType == "flying");
    CHECK(!d.items.at("leftovers").hasNaturalGift);
    CHECK(!d.items.at("normaliumz").hasFling);
    CHECK(d.items.at("flameorb").flingStatus == "brn");
    auto run1 = [&](BattlePokemon a, BattlePokemon b, std::vector<int> q, int hpB = -1, Status stB = Status::None, int atkB = 0) {
        ScriptedRng rng(q);
        Battle bt(d, std::vector<BattlePokemon>{a}, std::vector<BattlePokemon>{b}, rng);
        bt.Start();
        if (hpB >= 0) bt.Mutable(1).hp = hpB;
        if (stB != Status::None) bt.Mutable(1).status = stB;
        if (atkB) bt.Mutable(1).boosts[StatAtk] = atkB;
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(rng.Empty());
        return bt;
    };
    // Sonda m1ld_fling_leftovers: BP 10, dano 6 (Snorlax 229), objeto consumido tras el golpe.
    {
        Battle bt = run1(MonIt("mew", 50, "", "leftovers", {"fling"}), Mon("snorlax", 50, {"splash"}), {0, 23, 15});
        CHECK(bt.Get(1).hp == 229);
        CHECK(bt.Get(0).itemId.empty());
        bool itemEv = false;
        for (const Event& e : bt.Events()) {
            if (e.type == EventType::Item && e.side == 0 && e.moveId == "fling" && e.text == "leftovers") itemEv = true;
        }
        CHECK(itemEv);
    }
    // Fling sin objeto o con objeto sin fling (Normalium Z): falla en onPrepareHit sin tirada.
    {
        ScriptedRng rng({});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"fling"})},
                  std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        bool fail = false;
        for (const Event& e : bt.Events()) {
            if (e.type == EventType::Failed && e.moveId == "fling" && e.text == "noitem" && e.side == 0) fail = true;
        }
        CHECK(fail);
        CHECK(bt.Get(1).hp == 235);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({});
        Battle bt(d, std::vector<BattlePokemon>{MonIt("mew", 50, "", "normaliumz", {"fling"})},
                  std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(bt.Get(1).hp == 235);
        CHECK(bt.Get(0).itemId == "normaliumz");
        CHECK(rng.Empty());
    }
    // Fling Baya Zidra: dano 6 (100 -> 94) y cura al objetivo 58 (floor(235/4)) -> 152.
    {
        Battle bt = run1(MonIt("mew", 50, "", "sitrusberry", {"fling"}), Mon("snorlax", 50, {"splash"}), {0, 23, 15}, 100);
        CHECK(bt.Get(1).hp == 152);
        CHECK(bt.Get(0).itemId.empty());
    }
    // Fling Baya Zidra a PS lleno: cura solo lo perdido (229 -> 235).
    {
        Battle bt = run1(MonIt("mew", 50, "", "sitrusberry", {"fling"}), Mon("snorlax", 50, {"splash"}), {0, 23, 15});
        CHECK(bt.Get(1).hp == 235 && bt.Get(0).itemId.empty());
    }
    // Fling Baya Ziuela quema al objetivo (cura estado).
    {
        Battle bt = run1(MonIt("mew", 50, "", "lumberry", {"fling"}), Mon("snorlax", 50, {"splash"}), {0, 23, 15}, -1, Status::Burn);
        CHECK(bt.Get(1).hp == 229 && bt.Get(1).status == Status::None);
        CHECK(bt.Get(0).itemId.empty());
    }
    // Fling Llama Gema: BP 30, dano 17 (235 -> 218), quemadura (Random(100) del secundario) y residual 14 -> 204.
    {
        Battle bt = run1(MonIt("mew", 50, "", "flameorb", {"fling"}), Mon("snorlax", 50, {"splash"}), {0, 23, 15, 0});
        CHECK(bt.Get(1).hp == 204 && bt.Get(1).status == Status::Burn);
        CHECK(bt.Get(0).itemId.empty());
    }
    // Fling que falla precision: el objeto se consume igualmente (volatil fling onUpdate).
    {
        ScriptedRng rng({99});
        Battle bt(d, std::vector<BattlePokemon>{MonIt("mew", 50, "", "leftovers", {"fling"})},
                  std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        bt.Start();
        bt.Mutable(1).boosts[StatEvasion] = 1;
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(bt.FindEvent(EventType::Miss) != nullptr);
        CHECK(bt.Get(1).hp == 235 && bt.Get(0).itemId.empty());
        CHECK(rng.Empty());
    }
    // Fling Hierba Blanca: limpia las bajadas de etapas del objetivo sin eventos Boost.
    {
        Battle bt = run1(MonIt("mew", 50, "", "whiteherb", {"fling"}), Mon("snorlax", 50, {"splash"}), {0, 23, 15}, -1, Status::None, -2);
        CHECK(bt.Get(1).hp == 229 && bt.Get(1).boosts[StatAtk] == 0);
        CHECK(bt.Get(0).itemId.empty());
    }
    // Sonda m1ld_naturalgift_sitrus: Baya Zidra -> Psiquico 80 BP con STAB de Mew, dano 64 (235 -> 171); objeto consumido.
    {
        Battle bt = run1(MonIt("mew", 50, "", "sitrusberry", {"naturalgift"}), Mon("snorlax", 50, {"splash"}), {0, 23, 15});
        CHECK(bt.Get(1).hp == 171 && bt.Get(0).itemId.empty());
    }
    // Sonda m1ld_naturalgift_lum: Baya Ziuela -> Volador 80 BP sin STAB, dano 43 (235 -> 192).
    {
        Battle bt = run1(MonIt("mew", 50, "", "lumberry", {"naturalgift"}), Mon("snorlax", 50, {"splash"}), {0, 23, 15});
        CHECK(bt.Get(1).hp == 192 && bt.Get(0).itemId.empty());
    }
    // Natural Gift sin objeto o con objeto sin naturalGift (Restos): falla sin tirada y NO consume Restos.
    {
        ScriptedRng rng({});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"naturalgift"})},
                  std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        bool fail = false;
        for (const Event& e : bt.Events()) {
            if (e.type == EventType::Failed && e.moveId == "naturalgift" && e.text == "noitem") fail = true;
        }
        CHECK(fail && bt.Get(1).hp == 235);
        CHECK(rng.Empty());
        ScriptedRng rng2({});
        Battle bt2(d, std::vector<BattlePokemon>{MonIt("mew", 50, "", "leftovers", {"naturalgift"})},
                   std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng2);
        bt2.Start();
        bt2.ChooseMove(0, 0);
        bt2.ChooseMove(1, 0);
        bt2.Step();
        CHECK(bt2.Get(1).hp == 235 && bt2.Get(0).itemId == "leftovers");
        CHECK(rng2.Empty());
    }
    // Sonda m1ld_naturalgift_immune: Baya Zidra (Psiquico) contra Umbreon (Siniestro inmune): consume la baya y
    // falla por inmunidad de tipo sin tirada de precision.
    {
        ScriptedRng rng({});
        Battle bt(d, std::vector<BattlePokemon>{MonIt("mew", 50, "", "sitrusberry", {"naturalgift"})},
                  std::vector<BattlePokemon>{Mon("umbreon", 50, {"splash"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        bool imm = false;
        for (const Event& e : bt.Events()) {
            if (e.type == EventType::Failed && e.text == "typeimmune" && e.moveId == "naturalgift") imm = true;
        }
        CHECK(imm);
        CHECK(bt.Get(0).itemId.empty());
        CHECK(bt.Get(1).hp == 170);
        CHECK(rng.Empty());
    }
}

TEST(m1ld_stockpile_spitup_swallow) {
    CcData& d = D();
    // Stockpile x2 + Spit Up (BP 200, dano 70 -> Snorlax 165); deshace Def/SpD +2 y termina el volatil.
    {
        ScriptedRng rng({0, 23, 15});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"stockpile", "spitup"})},
                  std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(bt.Get(0).boosts[StatDef] == 1 && bt.Get(0).boosts[StatSpd] == 1 && bt.Get(0).stockpileLayers == 1);
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(bt.Get(0).boosts[StatDef] == 2 && bt.Get(0).boosts[StatSpd] == 2 && bt.Get(0).stockpileLayers == 2);
        bt.ChooseMove(0, 1);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(bt.Get(1).hp == 165);
        CHECK(bt.Get(0).boosts[StatDef] == 0 && bt.Get(0).boosts[StatSpd] == 0 && bt.Get(0).stockpileLayers == 0);
        int starts = 0, ends = 0;
        for (const Event& e : bt.Events()) {
            if (e.type == EventType::Volatile && e.text == "stockpile") {
                if (e.value > 0) ++starts;
                if (e.value == 0) ++ends;
            }
        }
        CHECK(ends == 1);
        CHECK(rng.Empty());
    }
    // Spit Up con 1 capa: BP 100, dano 35 -> Snorlax 200.
    {
        ScriptedRng rng({0, 23, 15});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"stockpile", "spitup"})},
                  std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        bt.ChooseMove(0, 1);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(bt.Get(1).hp == 200 && bt.Get(0).stockpileLayers == 0);
        CHECK(bt.Get(0).boosts[StatDef] == 0 && bt.Get(0).boosts[StatSpd] == 0);
        CHECK(rng.Empty());
    }
    // Spit Up con 3 capas: BP 300, dano 104 -> Snorlax 131.
    {
        ScriptedRng rng({0, 23, 15});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"stockpile", "spitup"})},
                  std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        bt.Start();
        for (int i = 0; i < 3; ++i) {
            bt.ChooseMove(0, 0);
            bt.ChooseMove(1, 0);
            bt.Step();
        }
        CHECK(bt.Get(0).stockpileLayers == 3 && bt.Get(0).boosts[StatDef] == 3 && bt.Get(0).boosts[StatSpd] == 3);
        bt.ChooseMove(0, 1);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(bt.Get(1).hp == 131 && bt.Get(0).stockpileLayers == 0);
        CHECK(bt.Get(0).boosts[StatDef] == 0 && bt.Get(0).boosts[StatSpd] == 0);
        CHECK(rng.Empty());
    }
    // Spit Up y Swallow sin Stockpile: fallan en onTry sin tiradas ni precision.
    for (const char* mv : {"spitup", "swallow"}) {
        ScriptedRng rng({});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {mv})},
                  std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        bool fail = false;
        for (const Event& e : bt.Events()) {
            if (e.type == EventType::Failed && e.moveId == mv && e.text == "noeffect" && e.side == 0) fail = true;
        }
        CHECK(fail && bt.Get(0).lastTurnMoveFailed);
        CHECK(rng.Empty());
    }
    // Stockpile al maximo (3 capas): la 4a falla sin tiradas y conserva capas y etapas.
    {
        ScriptedRng rng({});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"stockpile"})},
                  std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        bt.Start();
        for (int i = 0; i < 3; ++i) {
            bt.ChooseMove(0, 0);
            bt.ChooseMove(1, 0);
            bt.Step();
        }
        CHECK(bt.Get(0).stockpileLayers == 3);
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        bool fail = false;
        for (const Event& e : bt.Events()) {
            if (e.type == EventType::Failed && e.moveId == "stockpile" && e.text == "noeffect" && e.side == 0) fail = true;
        }
        CHECK(fail);
        CHECK(bt.Get(0).stockpileLayers == 3 && bt.Get(0).boosts[StatDef] == 3 && bt.Get(0).boosts[StatSpd] == 3);
        CHECK(bt.Get(0).lastTurnMoveFailed);
        CHECK(rng.Empty());
    }
    // Spit Up contra Fantasma: inmunidad de tipo (sin tirada) pero consume Stockpile y deshace etapas.
    {
        ScriptedRng rng({});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"stockpile", "spitup"})},
                  std::vector<BattlePokemon>{Mon("gengar", 50, {"splash"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        bt.ChooseMove(0, 1);
        bt.ChooseMove(1, 0);
        bt.Step();
        bool imm = false;
        for (const Event& e : bt.Events()) {
            if (e.type == EventType::Failed && e.text == "typeimmune" && e.moveId == "spitup") imm = true;
        }
        CHECK(imm);
        CHECK(bt.Get(1).hp == 135);
        CHECK(bt.Get(0).stockpileLayers == 0);
        CHECK(bt.Get(0).boosts[StatDef] == 0 && bt.Get(0).boosts[StatSpd] == 0);
        CHECK(rng.Empty());
    }
    // Spit Up que falla precision: consume igualmente Stockpile y deshace etapas.
    {
        ScriptedRng rng({99});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"stockpile", "spitup"})},
                  std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        bt.Mutable(1).boosts[StatEvasion] = 1;
        bt.ChooseMove(0, 1);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(bt.FindEvent(EventType::Miss) != nullptr);
        CHECK(bt.Get(1).hp == 235);
        CHECK(bt.Get(0).stockpileLayers == 0);
        CHECK(bt.Get(0).boosts[StatDef] == 0 && bt.Get(0).boosts[StatSpd] == 0);
        CHECK(rng.Empty());
    }
    // Swallow a PS lleno con Stockpile: emite -fail heal, consume Stockpile/etapas, pero el movimiento cuenta como
    // exitoso (Stomping Tantrum siguiente no dobla: 75 BP -> 40 de dano, Snorlax 195).
    {
        ScriptedRng rng({0, 23, 15});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"stockpile", "swallow", "stompingtantrum"})},
                  std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        bt.ChooseMove(0, 1);
        bt.ChooseMove(1, 0);
        bt.Step();
        bool healFail = false;
        for (const Event& e : bt.Events()) {
            if (e.type == EventType::Failed && e.moveId == "swallow" && e.text == "heal" && e.side == 0) healFail = true;
        }
        CHECK(healFail);
        CHECK(bt.Get(0).stockpileLayers == 0 && bt.Get(0).boosts[StatDef] == 0 && bt.Get(0).boosts[StatSpd] == 0);
        CHECK(!bt.Get(0).lastTurnMoveFailed);
        bt.ChooseMove(0, 2);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(bt.Get(1).hp == 195);
        CHECK(rng.Empty());
    }
    // Swallow cura 25/50/100 % con modify(maxPS, 1024/2048/4096): 1 capa 100 -> +44 = 144; 2 capas 75 -> +87 = 162;
    // 3 capas 10 -> +175 = 175.
    {
        ScriptedRng rng({});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"stockpile", "swallow"})},
                  std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        bt.Start();
        bt.Mutable(0).hp = 100;
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        bt.ChooseMove(0, 1);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(bt.Get(0).hp == 144 && bt.Get(0).stockpileLayers == 0);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"stockpile", "swallow"})},
                  std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        bt.Mutable(0).hp = 75;
        bt.ChooseMove(0, 1);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(bt.Get(0).hp == 162 && bt.Get(0).stockpileLayers == 0);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"stockpile", "swallow"})},
                  std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        bt.Start();
        for (int i = 0; i < 3; ++i) {
            bt.ChooseMove(0, 0);
            bt.ChooseMove(1, 0);
            bt.Step();
        }
        bt.Mutable(0).hp = 10;
        bt.ChooseMove(0, 1);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(bt.Get(0).hp == 175 && bt.Get(0).stockpileLayers == 0);
        CHECK(rng.Empty());
    }
    // Deuda de etapas: con Def ya +6, Stockpile solo sube SpD (+1) y al terminar solo deshace SpD (Def sigue +6).
    {
        ScriptedRng rng({});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"stockpile", "swallow"})},
                  std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        bt.Start();
        bt.Mutable(0).boosts[StatDef] = 6;
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(bt.Get(0).boosts[StatDef] == 6 && bt.Get(0).boosts[StatSpd] == 1);
        bt.ChooseMove(0, 1);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(bt.Get(0).boosts[StatDef] == 6 && bt.Get(0).boosts[StatSpd] == 0);
        CHECK(bt.Get(0).stockpileLayers == 0);
        CHECK(rng.Empty());
    }
    // Al cambiar se pierde Stockpile (y no queda deuda pendiente).
    {
        ScriptedRng rng({});
        Battle bt(d, std::vector<BattlePokemon>{Mon("mew", 50, {"stockpile"}), Mon("pikachu", 50, {"splash"})},
                  std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        bt.Start();
        bt.ChooseMove(0, 0);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(bt.Get(0).stockpileLayers == 1);
        bt.ChooseSwitch(0, 1);
        bt.ChooseMove(1, 0);
        bt.Step();
        CHECK(bt.TeamMember(0, 0).stockpileLayers == 0);
        CHECK(bt.TeamMember(0, 0).boosts[StatDef] == 0 && bt.TeamMember(0, 0).boosts[StatSpd] == 0);
        CHECK(bt.Get(0).stockpileLayers == 0);
        CHECK(rng.Empty());
    }
}


// M1l-d x M1k/M1l-a: Protect/Max Guard, sustituto, Dynamax, Z-moves y Tera.
TEST(m1ld_merge_interactions) {
    CcData& d = D();
    // Explosion contra Protect: el usuario cae por selfdestruct: "always" antes del escudo; el golpe se bloquea
    // (Activate "protect", NOT_FAIL = 3), sin tirada de precision ni dano, y gana el rival.
    {
        ScriptedRng rng({});
        Battle b(d, MK("mew", "runaway", "", {"explosion"}), MK("snorlax", "runaway", "", {"protect"}), rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).fainted && b.Get(0).hp == 0);
        CHECK(b.Get(1).hp == 235 && !b.Get(1).fainted);
        CHECK(b.Winner() == 1);
        bool act = false;
        for (const Event& e : b.Events()) {
            if (e.type == EventType::Activate && e.text == "protect" && e.side == 1 && e.moveId == "explosion") act = true;
        }
        CHECK(act);
        CHECK(!b.Get(0).lastTurnMoveFailed); // turnMoveResult 3 (NOT_FAIL)
        CHECK(rng.Empty());
    }
    // Final Gambit contra Protect: no llega al damageCallback -> el usuario NO cae; bloqueado sin precision.
    {
        ScriptedRng rng({});
        Battle b(d, MK("mew", "runaway", "", {"finalgambit"}), MK("snorlax", "runaway", "", {"protect"}), rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(!b.Get(0).fainted && b.Get(0).hp == 175);
        CHECK(b.Get(1).hp == 235 && b.Winner() == -1);
        CHECK(!b.Get(0).lastTurnMoveFailed);
        CHECK(rng.Empty());
    }
    // OHKO contra objetivo Dynamaxed: M1k lo bloquea antes de la precision (Failed "ohko", sin tiradas de Fissure).
    // Snorlax usa Tackle (Max Strike, prioridad 0): Mew (mas rapido) falla Fissure y luego come Max Strike (crit/roll).
    {
        ScriptedRng rng({23, 15});
        Battle b(d, MK("mew", "runaway", "", {"fissure"}), MK("snorlax", "runaway", "", {"tackle"}), rng);
        b.Start();
        CHECK(b.SetDynamaxChoice(1));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).dynamaxed && !b.Get(1).fainted);
        bool fail = false;
        for (const Event& e : b.Events()) {
            if (e.type == EventType::Failed && e.text == "ohko" && e.moveId == "fissure" && e.side == 0) fail = true;
        }
        CHECK(fail);
        CHECK(b.Get(0).hp < 175);
        CHECK(rng.Empty());
    }
    // Counter devuelve el dano de un Z-move fisico (Breakneck Blitz de Snorlax con Normalium Z):
    // Z sin tirada de precision: crit raw 23 y roll raw 15 -> 61 a Mew (175->114); Counter (acc raw 0) devuelve 122
    // a Snorlax (235->113).
    {
        ScriptedRng rng({23, 15, 0});
        Battle b(d, MK("mew", "runaway", "", {"counter"}), MK("snorlax", "runaway", "normaliumz", {"tackle"}), rng);
        b.Start();
        CHECK(b.SetZMoveChoice(1));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 114 && b.Get(1).hp == 113);
        CHECK(b.FindEvent(EventType::ZPower) != nullptr);
        CHECK(rng.Empty());
    }
    // Z-move como movimiento base de Explosion (Breakneck Blitz 200 BP): NO dispara selfdestruct: "always" (el
    // ActiveMove Z es otro movimiento); Mew sobrevive, hay ZPower y ZMoveUsed.
    {
        ScriptedRng rng({23, 15});
        Battle b(d, MK("mew", "runaway", "normaliumz", {"explosion"}), MK("snorlax", "runaway", "", {"splash"}), rng);
        b.Start();
        CHECK(b.SetZMoveChoice(0));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(!b.Get(0).fainted && b.Get(0).hp == 175);
        CHECK(b.Get(1).hp < 235 && b.FindEvent(EventType::ZPower) != nullptr && b.ZMoveUsed(0));
        CHECK(rng.Empty());
    }
    // Fling Baya Zidra contra sustituto: el golpe va al sub (58->52), NO cura al Pokemon real (177), NO se come la
    // baya en el objetivo y el objeto de Mew se consume en el Update.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, MK("mew", "runaway", "sitrusberry", {"splash", "fling"}),
                 MK("snorlax", "runaway", "", {"substitute", "splash"}), rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 177 && b.Get(1).subHp == 58);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).hp == 177 && b.Get(1).subHp == 52);
        CHECK(b.Get(0).itemId.empty());
        CHECK(CountEvents(b, EventType::Heal) == 0);
        CHECK(rng.Empty());
    }
    // Spit Up contra sustituto: consume Stockpile (capas y boosts a 0) y dana al sub (58->23) sin tocar el PS real.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, MK("mew", "runaway", "", {"stockpile", "spitup"}),
                 MK("snorlax", "runaway", "", {"substitute", "splash"}), rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).stockpileLayers == 1 && b.Get(1).hp == 177 && b.Get(1).subHp == 58);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(0).stockpileLayers == 0);
        CHECK(b.Get(0).boosts[StatDef] == 0 && b.Get(0).boosts[StatSpd] == 0);
        CHECK(b.Get(1).hp == 177 && b.Get(1).subHp == 23);
        CHECK(rng.Empty());
    }
    // Counter no debe alimentarse de golpes absorbidos por el sustituto: T1 Mew Sustituto (43 PS) y Tackle de Snorlax
    // al sub (43->18); T2 Mew Counter y Tackle rompe el sub (18->0) sin tocar a Mew -> Counter falla sin tirada.
    {
        ScriptedRng rng({0, 23, 15, 0, 23, 15});
        Battle b(d, MK("mew", "runaway", "", {"substitute", "counter"}), MK("snorlax", "runaway", "", {"tackle"}), rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 132 && b.Get(0).subHp == 18);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        bool fail = false;
        for (const Event& e : b.Events()) {
            if (e.type == EventType::Failed && e.moveId == "counter" && e.side == 0 && e.text == "noeffect") fail = true;
        }
        CHECK(fail);
        CHECK(b.Get(0).hp == 132 && b.Get(0).subHp == -1);
        CHECK(b.Get(1).hp == 235);
        CHECK(rng.Empty());
    }
    // Tera: objetivo Snorlax Teracristalizado a Hielo -> Sheer Cold inmune [ohko] sin tirada; usuario Mew Tera Hielo
    // usa Sheer Cold con accuracy 30 (raw 29 acierta, sin penalizacion de no-Hielo).
    {
        ScriptedRng rng({});
        Battle b(d, MK("mew", "runaway", "", {"sheercold"}),
                 MK("snorlax", "runaway", "", {"splash"}, {0, 0, 0, 0, 0, 0}, "ice"), rng);
        b.Start();
        CHECK(b.SetTeraChoice(1, "ice"));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).terastallized && b.Get(1).teraTypeActive == "ice");
        bool imm = false;
        for (const Event& e : b.Events()) {
            if (e.type == EventType::Failed && e.text == "ohkoimmune" && e.moveId == "sheercold") imm = true;
        }
        CHECK(imm && b.Get(1).hp == 235);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({29});
        Battle b(d, MK("mew", "runaway", "", {"sheercold"}, {0, 0, 0, 0, 0, 0}, "ice"),
                 MK("snorlax", "runaway", "", {"splash"}), rng);
        b.Start();
        CHECK(b.SetTeraChoice(0, "ice"));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).terastallized && b.Get(0).teraTypeActive == "ice");
        CHECK(b.Get(1).fainted && b.Winner() == 0);
        CHECK(rng.Empty());
    }
}


// M1l-d x M1l-b: Destiny Bond con selfdestruct/BP0, BeforeMove antes de selfdestruct, Taunt/Encore/Disable
// con Stockpile/Swallow/Spit Up/Fling y residuales de Leech Seed/Curse junto a Beat Up.
TEST(m1ld_m1lb_interactions) {
    CcData& d = D();
    auto hasActivate = [](const Battle& b, int side, const char* text, const char* moveId) {
        for (const Event& e : b.Events()) {
            if (e.type == EventType::Activate && e.side == side && e.text == text && e.moveId == moveId) return true;
        }
        return false;
    };
    // DB de Mew (mas rapido) + Explosion de Snorlax que lo debilita: DB se activa al caer Mew; Snorlax ya cayo
    // por selfdestruct; ambos debilitados (v0: winner -1).
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, MK("mew", "runaway", "", {"destinybond"}), MK("snorlax", "runaway", "", {"explosion"}), rng);
        b.Start();
        b.Mutable(0).hp = 100;
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).fainted && b.Get(1).fainted);
        CHECK(hasActivate(b, 0, "destinybond", "explosion"));
        CHECK(b.Winner() == -1);
        CHECK(rng.Empty());
    }
    // DB de Mew + Final Gambit de Snorlax que lo debilita: se activa DB aunque Snorlax caiga por su propio movimiento.
    {
        ScriptedRng rng({0});
        Battle b(d, MK("mew", "runaway", "", {"destinybond"}), MK("snorlax", "runaway", "", {"finalgambit"}), rng);
        b.Start();
        b.Mutable(0).hp = 100;
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).fainted && b.Get(1).fainted);
        CHECK(hasActivate(b, 0, "destinybond", "finalgambit"));
        CHECK(b.Winner() == -1);
        CHECK(rng.Empty());
    }
    // DB activo en Snorlax (T1) y Mew lo debilita con Explosion (T2): DB se activa; Mew ya cayo por selfdestruct.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, MK("mew", "runaway", "", {"splash", "explosion"}), MK("snorlax", "runaway", "", {"destinybond", "splash"}), rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.HasDestinyBond(1));
        b.Mutable(1).hp = 100;
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(0).fainted && b.Get(1).fainted);
        CHECK(hasActivate(b, 1, "destinybond", "explosion"));
        CHECK(b.Winner() == -1);
        CHECK(rng.Empty());
    }
    // DB activo en Snorlax y Mew lo debilita con Final Gambit (175 de dano contra 100 PS): DB se activa; Mew ya cayo.
    {
        ScriptedRng rng({0});
        Battle b(d, MK("mew", "runaway", "", {"splash", "finalgambit"}), MK("snorlax", "runaway", "", {"destinybond", "splash"}), rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.Mutable(1).hp = 100;
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(0).fainted && b.Get(1).fainted);
        CHECK(hasActivate(b, 1, "destinybond", "finalgambit"));
        CHECK(b.Winner() == -1);
        CHECK(rng.Empty());
    }
    // DB activo en Snorlax y Mew lo debilita con OHKO (Fissure): DB arrastra a Mew (muere el atacante).
    {
        ScriptedRng rng({0});
        Battle b(d, MK("mew", "runaway", "", {"splash", "fissure"}), MK("snorlax", "runaway", "", {"destinybond", "splash"}), rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(0).fainted && b.Get(1).fainted);
        CHECK(hasActivate(b, 1, "destinybond", "fissure"));
        CHECK(b.Winner() == -1);
        CHECK(rng.Empty());
    }
    // DB activo en Snorlax y Mew lo debilita con Fling (Iron Ball 130 BP contra 20 PS): DB arrastra a Mew.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, MK("mew", "runaway", "ironball", {"splash", "fling"}), MK("snorlax", "runaway", "", {"destinybond", "splash"}), rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.Mutable(1).hp = 20;
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(0).fainted && b.Get(1).fainted);
        CHECK(hasActivate(b, 1, "destinybond", "fling"));
        CHECK(b.Winner() == -1);
        CHECK(rng.Empty());
    }
    // DB activo en Snorlax y Mew lo debilita con Beat Up (9 de dano contra 9 PS): DB arrastra a Mew.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, MK("mew", "runaway", "", {"splash", "beatup"}), MK("snorlax", "runaway", "", {"destinybond", "splash"}), rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        b.Mutable(1).hp = 9;
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(0).fainted && b.Get(1).fainted);
        CHECK(hasActivate(b, 1, "destinybond", "beatup"));
        CHECK(b.Winner() == -1);
        CHECK(rng.Empty());
    }
    // BeforeMove antes de selfdestruct: paralizado (Random(4)=0) o dormido, Explosion NO llega a MoveUsed: el usuario
    // no cae y el rival queda intacto (sin tirada de precision/critico).
    {
        ScriptedRng rng({0});
        Battle b(d, MK("mew", "runaway", "", {"explosion"}), MK("snorlax", "runaway", "", {"splash"}), rng);
        b.Start();
        b.Mutable(0).status = Status::Paralysis;
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(!b.Get(0).fainted && b.Get(0).hp == 175);
        CHECK(b.Get(1).hp == 235 && b.Winner() == -1);
        CHECK(b.Get(0).lastTurnMoveFailed);
        CHECK(rng.Empty());
    }
    {
        ScriptedRng rng({});
        Battle b(d, MK("mew", "runaway", "", {"explosion"}), MK("snorlax", "runaway", "", {"splash"}), rng);
        b.Start();
        b.Mutable(0).status = Status::Sleep;
        b.Mutable(0).statusCounter = 2;
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(!b.Get(0).fainted && b.Get(0).hp == 175);
        CHECK(b.Get(1).hp == 235 && b.Winner() == -1);
        CHECK(rng.Empty());
    }
    // Taunt no bloquea Explosion (danino): T1 Mew Taunt + Snorlax Splash bloqueado; T2 Snorlax Explosion se ejecuta,
    // Mew sobrevive con 22 y Snorlax cae (gana p2).
    {
        ScriptedRng rng({0, 0, 23, 15});
        Battle b(d, MK("snorlax", "runaway", "", {"splash", "explosion"}), MK("mew", "runaway", "", {"taunt", "splash"}), rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.IsTaunted(0));
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(0).fainted && b.Get(1).hp == 22 && b.Winner() == 1);
        CHECK(rng.Empty());
    }
    // Taunt + Stockpile/Swallow/Spit Up: T2 Taunt bloquea Swallow (sigue Stockpile 1 y no cura); T3 Spit Up (daniño)
    // se ejecuta aunque el usuario siga taunteado, hace 42 y consume Stockpile.
    {
        ScriptedRng rng({0, 0, 23, 15});
        Battle b(d, MK("snorlax", "runaway", "", {"stockpile", "swallow", "spitup"}),
                 MK("mew", "runaway", "", {"taunt", "splash"}), rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(0).stockpileLayers == 1 && b.Get(0).boosts[StatDef] == 1 && b.Get(0).boosts[StatSpd] == 1);
        b.Mutable(0).hp = 100;
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 100 && b.Get(0).stockpileLayers == 1);
        CHECK(b.IsTaunted(0));
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).hp == 133);
        CHECK(b.Get(0).stockpileLayers == 0 && b.Get(0).boosts[StatDef] == 0 && b.Get(0).boosts[StatSpd] == 0);
        CHECK(rng.Empty());
    }
    // Encore fuerza Stockpile cuando Snorlax habia elegido Swallow: T2 sube a 2 capas.
    {
        ScriptedRng rng({0});
        Battle b(d, MK("snorlax", "runaway", "", {"stockpile", "swallow"}),
                 MK("mew", "runaway", "", {"encore", "splash"}), rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(0).stockpileLayers == 1);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).stockpileLayers == 2 && b.Get(0).boosts[StatDef] == 2 && b.Get(0).boosts[StatSpd] == 2);
        CHECK(rng.Empty());
    }
    // Disable de Stockpile: T2 Mew Disable (mas rapido) y Snorlax no puede usar Stockpile (antes de MoveUsed): 1 capa.
    {
        ScriptedRng rng({0});
        Battle b(d, MK("snorlax", "runaway", "", {"stockpile", "swallow"}),
                 MK("mew", "runaway", "", {"disable", "splash"}), rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).stockpileLayers == 1 && b.Get(0).boosts[StatDef] == 1 && b.Get(0).boosts[StatSpd] == 1);
        CHECK(rng.Empty());
    }
    // Fling es daniño: Taunt de Mew no lo bloquea; Snorlax lanza Restos (10 de dano -> Mew 165) y consume el objeto.
    {
        ScriptedRng rng({0, 0, 23, 15});
        Battle b(d, MK("snorlax", "runaway", "leftovers", {"fling"}), MK("mew", "runaway", "", {"taunt", "splash"}), rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 165 && b.Get(0).itemId.empty());
        CHECK(!b.Get(0).lastTurnMoveFailed);
        CHECK(rng.Empty());
    }
    // Beat Up y residuales de M1l-b: Leech Seed (29) y Curse (58) sobre Snorlax tras el golpe de 9 (235-9-29-58=139).
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, MK("mew", "runaway", "", {"beatup"}), MK("snorlax", "runaway", "", {"splash"}), rng);
        b.Start();
        b.Mutable(1).leechSeed = true;
        b.Mutable(1).cursed = true;
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 139);
        CHECK(b.Get(0).hp == 175);
        CHECK(rng.Empty());
    }
}

// ---------------------------------------------------------------- M1l-e + M1l-a: Shed Tail/Baton Pass con sustituto, sub vs pivotes/phazing

TEST(m1le_shedtail_batonpass_substitute) {
    CcData& d = D();
    // Sonda m1le_shedtail_sub_inherited: Mew Shed Tail (87, sub 43) y el Tackle pendiente de Pikachu (110 < 120)
    // golpea al Pikachu que entra: hereda el sustituto con 43 PS y cada Tackle (20) lo reduce (43 -> 23 -> 3 -> roto)
    // sin tocar los PS de Pikachu (110).
    {
        ScriptedRng rng({0, 23, 15, 0, 23, 15, 0, 23, 15});
        // Pikachu de p1 con Pañuelo Elegido (Vel 165) para evitar el empate de velocidad con el Pikachu de p2.
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"shedtail", "splash"}), MonIt("pikachu", 50, "", "choicescarf", {"splash"})},
                 std::vector<BattlePokemon>{Mon("pikachu", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // Shed Tail; Tackle de Pikachu queda pendiente
        CHECK(b.Get(0).hp == 87 && b.SubstituteHp(0) == 43 && b.NeedsPivotSwitch(0));
        b.ChooseSwitch(0, 1);
        b.Step(); // entra Pikachu con el sub 43; Tackle pendiente: 43 -> 23
        CHECK(b.Get(0).speciesId == "pikachu" && b.Get(0).hp == 110 && b.SubstituteHp(0) == 23);
        CHECK(HasSwitchedFrom(b, 0, "shedtail", 1, "pikachu"));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // Tackle: 23 -> 3
        CHECK(b.Get(0).hp == 110 && b.SubstituteHp(0) == 3);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // Tackle: rompe el sub (3 -> 0), Pikachu intacto
        CHECK(b.Get(0).hp == 110 && b.SubstituteHp(0) == -1);
        CHECK(b.TurnCount() == 3);
        CHECK(rng.Empty());
    }
    // Sondas m1le_batonpass_sub y m1le_batonpass_sub_damaged: Sustituto de Mew (43) danado por Tackle (43 -> 18),
    // luego Swords Dance (+2 Atk) y Baton Pass: Pikachu hereda Atk +2 y el sustituto con 18 PS; Mew queda limpio.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"substitute", "swordsdance", "batonpass"}), Mon("pikachu", 50, {"splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // Mew Substitute (132, sub 43); Snorlax Tackle pega al sub: 43 -> 18
        CHECK(b.Get(0).hp == 132 && b.SubstituteHp(0) == 18 && b.Get(1).hp == 235);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step(); // Swords Dance
        CHECK(b.Get(0).boosts[StatAtk] == 2 && b.SubstituteHp(0) == 18);
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 1);
        b.Step(); // Baton Pass: pausa
        CHECK(b.NeedsPivotSwitch(0) && !b.NeedsRevivalChoice(0) && b.Get(0).speciesId == "mew");
        b.ChooseSwitch(0, 1);
        b.Step();
        CHECK(b.Get(0).speciesId == "pikachu" && b.Get(0).hp == 110);
        CHECK(b.Get(0).boosts[StatAtk] == 2 && b.SubstituteHp(0) == 18);
        CHECK(b.TeamMember(0, 0).subHp == -1 && b.TeamMember(0, 0).boosts[StatAtk] == 0);
        CHECK(HasSwitchedFrom(b, 0, "batonpass", 1, "pikachu"));
        CHECK(b.TurnCount() == 3 && rng.Empty());
    }
    // Sonda m1le_uturn_vs_sub: U-turn contra un sustituto hace 38 (sub 58 -> 20, Snorlax intacto 177) y AUN ASI
    // pivotea (el movimiento tuvo exito al golpear al sub); entra Pikachu.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"uturn", "splash"}), Mon("pikachu", 50, {"splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"substitute", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // Snorlax Substitute: 235 -> 177, sub 58
        CHECK(b.Get(1).hp == 177 && b.Get(1).subHp == 58);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step(); // U-turn al sub: 58 -> 20; pivote
        CHECK(b.Get(1).hp == 177 && b.Get(1).subHp == 20 && b.NeedsPivotSwitch(0));
        b.ChooseSwitch(0, 1);
        b.Step();
        CHECK(b.Get(0).speciesId == "pikachu" && b.Get(0).hp == 110 && b.TurnCount() == 2);
        CHECK(b.Get(1).hp == 177 && b.Get(1).subHp == 20);
        CHECK(rng.Empty());
    }
    // Sonda m1le_dragontail_vs_sub: Dragon Tail contra el sustituto (33) lo dana (58 -> 25) y lo rompe en el 2.o
    // golpe, pero NO arrastra (el objetivo del golpe fue el sustituto): p2 sigue con Snorlax (177) todo el tiempo.
    {
        ScriptedRng rng({0, 23, 15, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"dragontail", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"substitute", "splash"}), Mon("pikachu", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // Snorlax Substitute
        CHECK(b.Get(1).hp == 177 && b.Get(1).subHp == 58);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step(); // Dragon Tail al sub: 58 -> 25, sin drag
        CHECK(b.Get(1).speciesId == "snorlax" && b.ActiveIndex(1) == 0 && b.Get(1).hp == 177 && b.Get(1).subHp == 25);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step(); // Dragon Tail rompe el sub (25 -> 0), sin drag
        CHECK(b.Get(1).speciesId == "snorlax" && b.ActiveIndex(1) == 0 && b.Get(1).hp == 177 && b.Get(1).subHp == -1);
        CHECK(b.TurnCount() == 3 && rng.Empty());
    }
    // Sonda m1le_focuspunch_vs_sub: Mew con sustituto (43 -> 18) usa Focus Punch; el Tackle rival rompe el sub (18)
    // pero NO le hace perder el foco: Focus Punch acierta (Snorlax 235 -> 75); Mew 132 intacto.
    {
        ScriptedRng rng({0, 23, 15, 0, 23, 15, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"substitute", "focuspunch", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // Substitute (132, sub 43); Tackle al sub: 43 -> 18
        CHECK(b.Get(0).hp == 132 && b.SubstituteHp(0) == 18);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // Focus Punch: Tackle rompe el sub (18), no hay Hit al Pokemon -> no pierde foco; golpea 160
        CHECK(b.Get(0).hp == 132 && b.SubstituteHp(0) == -1 && b.Get(1).hp == 75);
        CHECK(!HasFailedText(b, 0, "focuspunch") && b.Get(0).pp[1] == 19);
        CHECK(b.TurnCount() == 2 && rng.Empty());
    }
    // Sonda m1le_focuspunch_vs_protect: Focus Punch (-3) contra Protect (+4): el escudo lo bloquea (Activate protect,
    // NOT_FAIL) sin hacerle perder el foco (no hay Failed "focuspunch") y gasta PP (20 -> 19).
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"focuspunch", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"protect", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 175 && b.Get(1).hp == 235 && b.Get(0).pp[0] == 19);
        CHECK(!HasFailedText(b, 0, "focuspunch"));
        bool sawProtect = false;
        for (const Event& e : b.Events()) {
            if (e.type == EventType::Activate && e.side == 1 && e.text == "protect") sawProtect = true;
        }
        CHECK(sawProtect);
        CHECK(b.TurnCount() == 1 && rng.Empty());
    }
}

// ================================================================ M1l-e + M1l-b: interacciones
// Trapping (partiallytrapped) vs pivotes y phazing. Sondas m1le_trap_* / m1le_phaze_* (Showdown 0.11.11).
TEST(m1le_m1lb_trapping_pivots_phazing) {
    CcData& d = D();
    // Sonda m1le_trap_uturn: Mew atrapado por Bind usa U-turn: el pivote se ejecuta (requestState switch de Showdown
    // no comprueba trapped) y el cambio forzado por pivote se acepta; el cambio voluntario normal se rechaza.
    {
        ScriptedRng rng({0, 23, 15, 0, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"splash", "uturn", "swordsdance"}), Mon("pikachu", 50, {"splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"bind", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 0);
        b.Step(); // Swords Dance + Bind (acc 0, crit 23, dmg 15, dur 0 -> 5): Mew 144 atrapado (dur 4)
        CHECK(b.Get(0).hp == 144 && b.IsTrapped(0) && b.PartialTrapTurns(0) == 4 && b.PartialTrapMove(0) == "bind");
        b.ChooseSwitch(0, 1); // cambio voluntario estando atrapado: no es valido
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.TurnCount() == 1 && b.Get(0).speciesId == "mew" && b.Get(1).hp == 235);
        b.ChooseMove(0, 1); // U-turn
        b.ChooseMove(1, 1);
        b.Step(); // U-turn pega (Snorlax 161) y pausa el turno
        CHECK(b.NeedsPivotSwitch(0) && !b.NeedsRevivalChoice(0) && b.Get(1).hp == 161 && b.Get(0).speciesId == "mew");
        b.ChooseSwitch(0, 1); // pivote de un Pokemon atrapado: aceptado
        b.Step(); // entra Pikachu (110); Snorlax ejecuta su Splash pendiente; residual limpia partiallytrapped de Mew
        CHECK(b.Get(0).speciesId == "pikachu" && b.Get(0).hp == 110 && b.Get(1).hp == 161);
        CHECK(HasSwitchedFrom(b, 0, "uturn", 1, "pikachu"));
        CHECK(!b.IsTrapped(0) && b.PartialTrapTurns(0) == 0 && b.TeamMember(0, 0).partialTrapTurns == 0);
        CHECK(b.TurnCount() == 2 && rng.Empty());
    }
    // Sonda m1le_trap_batonpass: Baton Pass estando atrapado pivotea y Pikachu hereda boosts (+2 Atk) y
    // partiallytrapped (dur 4 -> 3 en el residual de T2, drena floor(110/8)=13: 110 -> 97; T4 -> 84).
    {
        ScriptedRng rng({0, 23, 15, 0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"splash", "batonpass", "swordsdance"}), Mon("pikachu", 50, {"splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"bind", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 0);
        b.Step(); // Mew 144 atrapado (dur 4), Atk +2
        CHECK(b.Get(0).hp == 144 && b.IsTrapped(0) && b.Get(0).boosts[StatAtk] == 2);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step(); // Baton Pass: pausa
        CHECK(b.NeedsPivotSwitch(0) && b.Get(0).speciesId == "mew");
        b.ChooseSwitch(0, 1);
        b.Step(); // Pikachu: sube +2 Atk y partiallytrapped; residual 13 -> 97, dur 3
        CHECK(b.Get(0).speciesId == "pikachu" && b.Get(0).hp == 97 && b.Get(0).boosts[StatAtk] == 2);
        CHECK(b.IsTrapped(0) && b.PartialTrapTurns(0) == 3 && b.PartialTrapMove(0) == "bind");
        CHECK(b.TeamMember(0, 0).partialTrapTurns == 0 && b.TeamMember(0, 0).boosts[StatAtk] == 0);
        CHECK(HasSwitchedFrom(b, 0, "batonpass", 1, "pikachu"));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(0).hp == 84 && b.PartialTrapTurns(0) == 2);
        CHECK(rng.Empty());
    }
    // Sonda m1le_trap_shedtail: Shed Tail estando atrapado quita partiallytrapped en silencio (Volatile end con el
    // movimiento Bind), crea sustituto 43 y paga ceil(175/2)=88 (144 -> 56); Pikachu solo hereda el sustituto.
    {
        ScriptedRng rng({0, 23, 15, 0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"splash", "shedtail", "swordsdance"}), Mon("pikachu", 50, {"splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"bind", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 144 && b.IsTrapped(0));
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step(); // Shed Tail
        CHECK(b.Get(0).hp == 56 && b.SubstituteHp(0) == 43 && b.NeedsPivotSwitch(0));
        CHECK(!b.IsTrapped(0) && b.PartialTrapTurns(0) == 0);
        const Event* pv = M1lVolatile(b, 0, "partiallytrapped", 0);
        CHECK(pv != nullptr && pv->moveId == "bind");
        b.ChooseSwitch(0, 1);
        b.Step();
        CHECK(b.Get(0).speciesId == "pikachu" && b.Get(0).hp == 110 && b.SubstituteHp(0) == 43);
        CHECK(!b.IsTrapped(0) && b.PartialTrapTurns(0) == 0 && b.Get(0).boosts[StatAtk] == 0);
        CHECK(HasSwitchedFrom(b, 0, "shedtail", 1, "pikachu"));
        CHECK(rng.Empty());
    }
    // Sonda m1le_phaze_trapped_roar: Roar arrastra a un objetivo atrapado (dragIn ignora trapped), limpia su
    // partiallytrapped y el entrante no hereda nada.
    {
        ScriptedRng rng({0, 23, 15, 0, 0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"bind", "roar", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"}), Mon("pikachu", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 197 && b.IsTrapped(1) && b.PartialTrapTurns(1) == 4);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // Roar (-6): Snorlax Splash primero, luego drag (Random(1) 0)
        CHECK(b.Get(1).speciesId == "pikachu" && b.Get(1).hp == 110);
        CHECK(HasSwitchedFrom(b, 1, "drag", 1, "pikachu"));
        CHECK(b.TeamMember(1, 0).partialTrapTurns == 0 && !b.IsTrapped(1));
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 110 && b.Get(0).hp == 175 && rng.Empty());
    }
    // Sonda m1le_phaze_trapped_dragontail: Dragon Tail contra un objetivo atrapado hace dano y lo arrastra; el
    // arrastrado pierde partiallytrapped.
    {
        ScriptedRng rng({0, 23, 15, 0, 0, 23, 15, 0});
        Battle b(d, std::vector<BattlePokemon>{Mon("snorlax", 50, {"bind", "dragontail", "splash"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"splash"}), Mon("pikachu", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // Bind: Mew 144 atrapado
        CHECK(b.Get(1).hp == 144 && b.IsTrapped(1));
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // Dragon Tail (acc 0, crit 23, dmg 15): Mew 119 y drag a Pikachu
        CHECK(b.Get(1).speciesId == "pikachu" && b.Get(1).hp == 110);
        CHECK(b.TeamMember(1, 0).hp == 119 && b.TeamMember(1, 0).partialTrapTurns == 0);
        CHECK(HasSwitchedFrom(b, 1, "drag", 1, "pikachu"));
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 110 && rng.Empty());
    }
    // Sonda m1le_phaze_leechseed_curse_taunt_roar: Snorlax con Leech Seed, Curse y Taunt es arrastrado por Roar;
    // Pikachu entra con 110 PS y sin residuales (Leach Seed/Curse/Taunt se limpian al salir).
    {
        ScriptedRng rng({0, 0, 0});
        Battle b(d, std::vector<BattlePokemon>{Mon("gengar", 50, {"leechseed", "curse", "taunt", "roar"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash", "tackle"}), Mon("pikachu", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // Leech Seed (acc 0): Snorlax 206, Gengar lleno 135
        CHECK(b.Get(1).hp == 206 && b.Get(0).hp == 135 && b.IsSeeded(1));
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // Curse Fantasma: Gengar 68 -> 97 (drenaje 29); Snorlax 177 -> 119 (curse 58)
        CHECK(b.Get(0).hp == 97 && b.Get(1).hp == 119 && b.IsCursed(1));
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 0);
        b.Step(); // Taunt (acc 0) antes de Splash: cant Taunt; residual drena 29 (32) y cura 29 (126)
        CHECK(b.IsTaunted(1) && b.Get(0).hp == 126 && b.Get(1).hp == 32);
        CHECK(HasFailedText(b, 1, "taunt"));
        b.ChooseMove(0, 3);
        b.ChooseMove(1, 1);
        b.Step(); // Tackle inmune (Normal vs Fantasma, sin tiradas) y Roar arrastra (Random(1) 0)
        CHECK(b.Get(1).speciesId == "pikachu" && b.Get(1).hp == 110 && b.Get(0).hp == 126);
        CHECK(HasSwitchedFrom(b, 1, "drag", 1, "pikachu"));
        const BattlePokemon& snorlax = b.TeamMember(1, 0);
        CHECK(!snorlax.leechSeed && !snorlax.cursed && snorlax.tauntTurns == 0 && snorlax.partialTrapTurns == 0);
        CHECK(!b.IsSeeded(1) && !b.IsCursed(1) && !b.IsTaunted(1));
        CHECK(rng.Empty());
    }
}

// Baton Pass con volatiles de M1l-b (copyVolatileFrom sin noCopy): Leech Seed, Curse, Perish Song, Taunt (Z-Baton
// Pass), partiallytrapped (ver test anterior) y micleberry (M1h). NO copia Encore/Disable/Torment/Imprison/Yawn/
// Destiny Bond (noCopy en Showdown).
TEST(m1le_m1lb_batonpass_volatiles) {
    CcData& d = D();
    // Sonda m1le_batonpass_leechseed: Pikachu hereda +2 Atk y Leech Seed: 110 -> 97 (T4 residual) -> 84 (T5).
    {
        ScriptedRng rng({0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"splash", "swordsdance", "batonpass"}), Mon("pikachu", 50, {"splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"leechseed", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // Leech Seed (acc 0): Mew 154 sembrado
        CHECK(b.Get(0).hp == 154 && b.IsSeeded(0));
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(0).hp == 133 && b.Get(0).boosts[StatAtk] == 2);
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 1);
        b.Step(); // Baton Pass: pausa
        CHECK(b.NeedsPivotSwitch(0) && b.Get(0).speciesId == "mew");
        b.ChooseSwitch(0, 1);
        b.Step(); // Pikachu hereda Atk+2 y Leech Seed; residual 13 -> 97
        CHECK(b.Get(0).speciesId == "pikachu" && b.Get(0).hp == 97 && b.Get(0).boosts[StatAtk] == 2);
        CHECK(b.IsSeeded(0) && !b.TeamMember(0, 0).leechSeed && b.TeamMember(0, 0).boosts[StatAtk] == 0);
        CHECK(HasSwitchedFrom(b, 0, "batonpass", 1, "pikachu"));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(0).hp == 84);
        CHECK(rng.Empty());
    }
    // Sonda m1le_batonpass_curse: Pikachu hereda Curse Fantasma: 110 -> 83 -> 56.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"splash", "swordsdance", "batonpass"}), Mon("pikachu", 50, {"splash"})},
                 std::vector<BattlePokemon>{Mon("gengar", 50, {"curse", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // Gengar 68, Mew 132 maldito
        CHECK(b.Get(1).hp == 68 && b.Get(0).hp == 132 && b.IsCursed(0));
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(0).hp == 89 && b.Get(0).boosts[StatAtk] == 2);
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.NeedsPivotSwitch(0));
        b.ChooseSwitch(0, 1);
        b.Step(); // Pikachu 83 (residual 27) y maldito
        CHECK(b.Get(0).speciesId == "pikachu" && b.Get(0).hp == 83 && b.Get(0).boosts[StatAtk] == 2 && b.IsCursed(0));
        CHECK(!b.TeamMember(0, 0).cursed);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(0).hp == 56);
        CHECK(rng.Empty());
    }
    // Sonda m1le_batonpass_perish: Pikachu hereda Perish Song con su contador; ambos caen en el residual 24 de T5 y
    // gana p1 (Mew sigue vivo en la banca).
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"splash", "batonpass"}), Mon("pikachu", 50, {"splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"perishsong", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // Perish Song: ambos perish3
        CHECK(b.PerishTurns(0) == 3 && b.PerishTurns(1) == 3);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step(); // Baton Pass: pausa (Perish 3 en Mew)
        CHECK(b.NeedsPivotSwitch(0) && b.PerishTurns(0) == 3);
        b.ChooseSwitch(0, 1);
        b.Step(); // Pikachu hereda perish 3; residual 24 -> perish2 ambos
        CHECK(b.Get(0).speciesId == "pikachu" && b.Get(0).hp == 110);
        CHECK(b.PerishTurns(0) == 2 && b.PerishTurns(1) == 2 && b.TeamMember(0, 0).perishTurns == 0);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.PerishTurns(0) == 1 && b.PerishTurns(1) == 1 && b.Winner() == -1);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step(); // perish0 en ambos: Pikachu y Snorlax caen; p1 tiene a Mew -> gana p1
        CHECK(b.Get(0).fainted && b.Get(1).fainted && b.Winner() == 0);
        CHECK(rng.Empty());
    }
    // Sonda m1le_batonpass_z_taunt: Z-Baton Pass (Normalium Z) atraviesa Taunt (isZ salta el BeforeMove de Taunt)
    // y copia Taunt al entrante: Pikachu queda taunted 2 turnos (3 copiados -> residual 15 -> 2); Splash invalido.
    {
        ScriptedRng rng({0});
        Battle b(d, std::vector<BattlePokemon>{MonIt("mew", 50, "", "normaliumz", {"batonpass", "splash"}), Mon("pikachu", 50, {"splash"})},
                 std::vector<BattlePokemon>{MK("mew", "runaway", "", {"taunt", "splash"}, {0, 0, 0, 0, 0, 252})}, rng);
        b.Start();
        CHECK(b.SetZMoveChoice(0));
        b.ChooseMove(0, 0); // Z-Baton Pass
        b.ChooseMove(1, 0); // Taunt (Mew rival con 252 EV Vel: va primero)
        b.Step();
        CHECK(b.NeedsPivotSwitch(0) && b.ZMoveUsed(0));
        CHECK(b.Get(0).tauntTurns == 3 && b.Get(0).lastMoveId == "batonpass");
        b.ChooseSwitch(0, 1);
        b.Step(); // entra Pikachu con Taunt copiado; residual 15 -> 2
        CHECK(b.Get(0).speciesId == "pikachu" && b.Get(0).hp == 110);
        CHECK(b.IsTaunted(0) && b.TauntTurns(0) == 2 && b.TeamMember(0, 0).tauntTurns == 0);
        CHECK(HasSwitchedFrom(b, 0, "batonpass", 1, "pikachu"));
        const int turn = b.TurnCount();
        b.ChooseMove(0, 0); // Splash (Status) bloqueado por Taunt: eleccion invalida
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.TurnCount() == turn && b.Get(0).speciesId == "pikachu");
        CHECK(rng.Empty());
    }
    // Sonda m1le_batonpass_micle: Mew (PS 10) come Micle Berry en el residual; Baton Pass copia micleberry a Pikachu
    // (2 turnos -> 1 tras el residual); Thunderbolt con tirada 83 acierta (70 -> 84) y hace 28 (Snorlax 207).
    {
        ScriptedRng rng({83, 23, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{MonIt("mew", 50, "", "micleberry", {"splash", "batonpass"}), Mon("pikachu", 50, {"thunderbolt", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.Mutable(0).hp = 10;
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // residual: come Micle Berry
        CHECK(b.Get(0).itemId.empty() && b.Get(0).micleBerry && b.Get(0).micleBerryTurns == 2);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.NeedsPivotSwitch(0));
        b.ChooseSwitch(0, 1);
        b.Step(); // Pikachu hereda micleberry (2 -> 1 en el residual)
        CHECK(b.Get(0).speciesId == "pikachu" && b.Get(0).micleBerry && b.Get(0).micleBerryTurns == 1);
        CHECK(!b.TeamMember(0, 0).micleBerry);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // Thunderbolt (Micle: 70 -> 84; roll 83 acierta): Snorlax 207
        CHECK(b.Get(1).hp == 207 && !b.Get(0).micleBerry);
        CHECK(rng.Empty());
    }
}

// Legalidad M1l-b (Encore/Disable/Imprison/Torment/Taunt) + M1l-e (Focus Punch, ajuste de PP, Fake Out).
TEST(m1le_m1lb_focuspunch_and_choice) {
    CcData& d = D();
    // Sonda m1le_fp_disable_stomping: T1 Focus Punch (Snorlax 75, PP 20->19); T2 Disable (acc 0) llega antes del
    // BeforeMove de Focus Punch: priorityCharge ya emitio -singleturn, pero el movimiento se aborta sin gastar PP
    // (19) y cuenta fallido -> T3 Stomping Tantrum dobla BP (150) y debilita a Snorlax (75 -> 0).
    {
        ScriptedRng rng({0, 23, 15, 0, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"focuspunch", "splash", "stompingtantrum"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"disable", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).hp == 75 && b.Get(0).pp[0] == 19 && b.Get(0).lastTurnMoveFailed == false);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // Disable + Focus Punch abortado
        CHECK(b.Get(1).hp == 75 && b.Get(0).pp[0] == 19); // sin gastar PP
        CHECK(b.IsDisabled(0) && b.DisabledMove(0) == "focuspunch" && b.Get(0).lastTurnMoveFailed == true);
        CHECK(HasFailedText(b, 0, "disable"));
        bool sawPrepare = false;
        for (const Event& e : b.Events()) {
            if (e.type == EventType::Prepare && e.side == 0 && e.text == "focuspunch") sawPrepare = true;
        }
        CHECK(sawPrepare);
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 1);
        b.Step(); // Stomping Tantrum doblado: KO
        CHECK(b.Get(1).hp == 0 && b.Get(1).fainted && b.Winner() == 0 && b.Get(0).lastTurnMoveFailed == false);
        CHECK(rng.Empty());
    }
    // Sonda m1le_fp_imprison: Mew rival (252 EV Vel) usa Imprison en el turno en que Mew elige Focus Punch: el
    // BeforeMove de Imprison lo aborta sin gastar PP; T3 Thunderbolt (no encarcelado) hace 34 (175 -> 141).
    {
        ScriptedRng rng({0, 23, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"focuspunch", "thunderbolt", "splash"})},
                 std::vector<BattlePokemon>{MK("mew", "runaway", "", {"imprison", "focuspunch", "splash"}, {0, 0, 0, 0, 0, 252})}, rng);
        b.Start();
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 2);
        b.Step();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // Imprison + Focus Punch abortado
        CHECK(b.Get(1).imprison && b.HasImprison(1));
        CHECK(b.Get(0).pp[0] == 20 && b.Get(0).lastTurnMoveFailed == true);
        CHECK(HasFailedText(b, 0, "imprison"));
        bool sawPrepare = false;
        for (const Event& e : b.Events()) {
            if (e.type == EventType::Prepare && e.side == 0 && e.text == "focuspunch") sawPrepare = true;
        }
        CHECK(sawPrepare);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 2);
        b.Step();
        CHECK(b.Get(1).hp == 141 && b.Get(0).hp == 175 && b.Get(0).lastTurnMoveFailed == false);
        CHECK(rng.Empty());
    }
    // Sonda m1le_fp_torment_midturn: Torment (acc 0) se aplica en el mismo turno que Focus Punch elegido; como
    // Torment no tiene BeforeMove, Focus Punch golpea igual (235 -> 75, PP 20 -> 19); T3 ya no se puede elegir
    // Focus Punch (Torment bloquea lastMove) y Splash funciona.
    {
        ScriptedRng rng({0, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"focuspunch", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"torment", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.HasTorment(0) && b.Get(1).hp == 75 && b.Get(0).pp[0] == 19 && b.Get(0).lastTurnMoveFailed == false);
        const int turn = b.TurnCount();
        b.ChooseMove(0, 0); // invalido por Torment
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.TurnCount() == turn && b.Get(1).hp == 75);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.TurnCount() == turn + 1 && b.Get(1).hp == 75);
        CHECK(rng.Empty());
    }
    // Sonda m1le_fp_encore_override: Mew elige Focus Punch; priorityCharge emite -singleturn al inicio del turno;
    // Encore (acc 0) fuerza Splash (OverrideAction) y Focus Punch no gasta PP ni falla.
    {
        ScriptedRng rng({0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"focuspunch", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"encore", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        const int fpPp = b.Get(0).pp[0];
        const int splashPp = b.Get(0).pp[1];
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step(); // Encore fuerza Splash
        CHECK(b.EncoredMove(0) == "splash" && b.Get(0).pp[0] == fpPp && b.Get(0).pp[1] == splashPp - 1);
        CHECK(b.Get(0).lastTurnMoveFailed == false);
        bool sawPrepare = false;
        for (const Event& e : b.Events()) {
            if (e.type == EventType::Prepare && e.side == 0 && e.text == "focuspunch") sawPrepare = true;
        }
        CHECK(sawPrepare);
        CHECK(rng.Empty());
    }
    // Sonda m1le_fp_encore_forced: Snorlax elige Splash y Encore (acc 0) fuerza Focus Punch: sin priorityCharge no
    // hay -singleturn; Focus Punch se ejecuta igual y gasta SU PP (Mew 175 -> 144 -> 108).
    {
        ScriptedRng rng({0, 23, 15, 0, 23, 15, 0});
        Battle b(d, std::vector<BattlePokemon>{Mon("snorlax", 50, {"focuspunch", "splash"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"encore", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).hp == 144 && b.Get(0).lastTurnMoveFailed == false);
        const int fpPp = b.Get(0).pp[0];
        const int splashPp = b.Get(0).pp[1];
        bool sawPrepare = false;
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        for (const Event& e : b.Events()) {
            if (e.type == EventType::Prepare && e.side == 0 && e.text == "focuspunch") sawPrepare = true;
        }
        CHECK(!sawPrepare);
        CHECK(b.Get(1).hp == 108 && b.Get(0).pp[0] == fpPp - 1 && b.Get(0).pp[1] == splashPp);
        CHECK(b.EncoredMove(0) == "focuspunch");
        CHECK(rng.Empty());
    }
    // Sonda m1le_fp_leechseed_no_break: Leech Seed (estado) no rompe el foco de Focus Punch; residual drena 21
    // (Mew 154, cura a Snorlax 75 -> 96) y T2 deja Mew 133 / Snorlax 117.
    {
        ScriptedRng rng({0, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"focuspunch", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"leechseed", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 154 && b.Get(1).hp == 96 && b.IsSeeded(0));
        CHECK(!HasFailedText(b, 0, "focuspunch") && b.Get(0).lastTurnMoveFailed == false);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(0).hp == 133 && b.Get(1).hp == 117);
        CHECK(rng.Empty());
    }
    // Sonda m1le_fakeout_encore: Encore (acc 0) fuerza Fake Out en el turno 2 -> activeMoveActions=2 > 1: onTry
    // falla firstturn, pero el PP del movimiento forzado se gasta antes (Splash no se gasta).
    {
        ScriptedRng rng({0, 23, 15, 0, 0});
        Battle b(d, std::vector<BattlePokemon>{Mon("munchlax", 50, {"fakeout", "splash"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"encore", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step(); // Fake Out (primer turno): Mew 154 y flinch
        CHECK(b.Get(1).hp == 154 && b.Get(0).lastTurnMoveFailed == false);
        const int fakeOutPp = b.Get(0).pp[0];
        const int splashPp = b.Get(0).pp[1];
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // Encore fuerza Fake Out -> firstturn
        CHECK(HasFailedText(b, 0, "firstturn") && b.Get(0).lastTurnMoveFailed == true);
        CHECK(b.Get(1).hp == 154 && b.Get(0).pp[0] == fakeOutPp - 1 && b.Get(0).pp[1] == splashPp);
        CHECK(b.TurnCount() == 2 && rng.Empty());
    }
}

// Mat Block (M1l-e) vs Z/Max (M1k) y Sucker Punch/Upper Hand vs Encore (M1l-b).
TEST(m1le_m1lb_matblock_and_sucker) {
    CcData& d = D();
    // Sonda m1le_matblock_z: Breakneck Blitz atraviesa Mat Block con bypassProtect: -zbroken y dano x0.25 (160).
    {
        ScriptedRng rng({23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"matblock", "splash"})},
                 std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "normaliumz", {"tackle", "splash"})}, rng);
        b.Start();
        CHECK(b.SetZMoveChoice(1));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 160 && b.Get(1).hp == 235);
        CHECK(b.FindEvent(EventType::ZBroken) != nullptr && !HasFailedText(b, 1, "matblock"));
        CHECK(b.Get(1).lastTurnMoveFailed == false && b.TurnCount() == 1);
        CHECK(rng.Empty());
    }
    // Sonda m1le_matblock_max: Max Strike atraviesa Mat Block con bypassProtect: -zbroken, dano x0.25 (161) y su
    // efecto secundario (Vel -1) se aplica; Snorlax Dynamaxed 470.
    {
        ScriptedRng rng({23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"matblock", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        CHECK(b.SetDynamaxChoice(1));
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 161 && b.Get(0).boosts[StatSpe] == -1 && b.Get(1).hp == 470 && b.Get(1).dynamaxed);
        CHECK(b.FindEvent(EventType::ZBroken) != nullptr && !HasFailedText(b, 1, "matblock"));
        CHECK(rng.Empty());
    }
    // Sonda m1le_sucker_vs_encore_status: objetivo encorado a Splash (estado): Sucker Punch falla noeffect sin
    // tiradas; el Splash encorado se ejecuta.
    {
        ScriptedRng rng({0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"suckerpunch", "encore", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash", "tackle"})}, rng);
        b.Start();
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 0);
        b.Step();
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // Encore (acc 0) a Splash
        CHECK(b.EncoredMove(1) == "splash");
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(HasFailedText(b, 0, "noeffect") && b.Get(1).hp == 235 && b.Get(0).lastTurnMoveFailed == true);
        CHECK(b.Get(1).lastTurnMoveFailed == false && rng.Empty());
    }
    // Sonda m1le_sucker_vs_encore_damaging: objetivo encorado a Tackle: Sucker Punch acierta (Snorlax 197) y el
    // Tackle encorado golpea despues (Mew 100).
    {
        ScriptedRng rng({0, 23, 15, 0, 0, 23, 15, 0, 23, 15, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"suckerpunch", "encore", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 2);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 150 && b.Get(1).hp == 235);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.EncoredMove(1) == "tackle" && b.Get(0).hp == 125);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 100 && b.Get(1).hp == 197 && b.Get(0).lastTurnMoveFailed == false);
        CHECK(rng.Empty());
    }
    // Sonda m1le_upperhand_vs_priority: Upper Hand (+3) contra Quick Attack (+1) pendiente: acierta (Snorlax 165)
    // y flincha (secundario 100%: Random(100) 0), cancelando el Quick Attack.
    {
        ScriptedRng rng({0, 23, 15, 0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"upperhand", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"quickattack", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 165 && HasFailedText(b, 1, "flinch"));
        CHECK(b.Get(1).lastTurnMoveFailed == true && b.Get(0).lastTurnMoveFailed == false);
        CHECK(rng.Empty());
    }
}

// ================================================================ M1l-e x M1l-d (sondas m1le_* de interaccion)
// Sucker/Upper/Focus Punch/Mat Block/Stockpile contra BP0/OHKO/Explosion/Final Gambit (Showdown 0.11.11).
TEST(m1le_m1ld_interactions) {
    CcData& d = D();
    // Sonda m1le_sucker_vs_explosion: Sucker Punch (+1) acierta a Snorlax (235->197) antes de Explosion; Explosion
    // deja Mew a 22, Snorlax cae por selfdestruct "always" y gana p1.
    {
        ScriptedRng rng({0, 23, 15, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"suckerpunch", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"explosion", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 22 && b.Get(1).hp == 0 && b.Get(1).fainted && b.Winner() == 0);
        CHECK(b.Get(0).lastTurnMoveFailed == false);
        CHECK(rng.Empty());
    }
    // Sonda m1le_sucker_vs_ohko: Sucker Punch acierta contra Fissure (197); Fissure falla por precision (99).
    {
        ScriptedRng rng({0, 23, 15, 99});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"suckerpunch", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"fissure", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 175 && b.Get(1).hp == 197 && !b.Get(1).fainted);
        CHECK(b.Get(0).lastTurnMoveFailed == false && b.Get(1).lastTurnMoveFailed == true);
        CHECK(rng.Empty());
    }
    // Sonda m1le_upperhand_vs_explosion: Upper Hand falla noeffect contra Explosion (prioridad 0); Explosion deja
    // Mew a 22 y Snorlax cae (gana p1).
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"upperhand", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"explosion", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(HasFailedText(b, 0, "noeffect") && b.Get(0).lastTurnMoveFailed == true);
        CHECK(b.Get(0).hp == 22 && b.Get(1).fainted && b.Winner() == 0);
        CHECK(rng.Empty());
    }
    // Sonda m1le_sucker_vs_finalgambit: Sucker Punch acierta (197); Final Gambit hace 197 (Banda Focus -> 1) y
    // Snorlax cae (selfdestruct "ifHit"); gana p1.
    {
        ScriptedRng rng({0, 23, 15, 0});
        Battle b(d, std::vector<BattlePokemon>{MonIt("mew", 50, "", "focussash", {"suckerpunch", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"finalgambit", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 1 && b.Get(0).itemId.empty() && b.Get(1).fainted && b.Winner() == 0);
        CHECK(rng.Empty());
    }
    // Sonda m1le_fp_vs_explosion (con banca): Explosion golpea (Mew 22), Snorlax cae y el BeforeMove de Focus Punch
    // (lostFocus) aborta sin gastar PP antes del chequeo de objetivo muerto (no hay [notarget]).
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonIt("mew", 50, "", "focussash", {"focuspunch", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"explosion", "splash"}), Mon("blastoise", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 22 && b.Get(1).fainted && b.Winner() == -1);
        CHECK(b.Get(0).pp[0] == 20 && b.Get(0).lastTurnMoveFailed == true);
        CHECK(HasFailedText(b, 0, "focuspunch") && !HasFailedText(b, 0, "notarget"));
        CHECK(rng.Empty());
    }
    // Sonda m1le_fp_vs_explosion_ghost: Gengar inmune a Explosion no pierde foco; sin objetivo vivo Focus Punch
    // falla [notarget] (gasta PP, fallido).
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("gengar", 50, {"focuspunch", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"explosion", "splash"}), Mon("blastoise", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 135 && b.Get(1).fainted && b.Winner() == -1);
        CHECK(b.Get(0).pp[0] == 19 && b.Get(0).lastTurnMoveFailed == true && HasFailedText(b, 0, "notarget"));
        CHECK(rng.Empty());
    }
    // Sonda m1le_fp_vs_superfang: Super Fang (acc 0) hace floor(175/2)=87 (Mew 88) y rompe el foco (sin PP).
    {
        ScriptedRng rng({0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"focuspunch", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"superfang", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 88 && b.Get(0).pp[0] == 20 && b.Get(0).lastTurnMoveFailed == true);
        CHECK(HasFailedText(b, 0, "focuspunch") && b.Get(1).lastTurnMoveFailed == false);
        CHECK(rng.Empty());
    }
    // Sonda m1le_matblock_vs_explosion: Mat Block bloquea el dano (Failed matblock, NOT_FAIL=3) pero selfdestruct
    // "always" debilita a Snorlax igualmente; Mew 175, gana p1; lastTurnMoveFailed=false y lastTurnMoveSucceeded=false.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"matblock", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"explosion", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 175 && b.Get(1).fainted && b.Winner() == 0);
        CHECK(HasFailedText(b, 1, "matblock") && b.Get(1).lastTurnMoveFailed == false);
        CHECK(b.Get(1).lastTurnMoveSucceeded == false);
        CHECK(rng.Empty());
    }
    // Sonda m1le_matblock_vs_ohko: Mat Block bloquea Fissure antes de la precision (sin RNG; ambos intactos).
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"matblock", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"fissure", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 175 && b.Get(1).hp == 235 && !b.Get(1).fainted);
        CHECK(HasFailedText(b, 1, "matblock") && b.Get(1).lastTurnMoveFailed == false);
        CHECK(rng.Empty());
    }
    // Sonda m1le_matblock_vs_finalgambit: al bloquearse Final Gambit no es "hit" y Snorlax NO cae (235).
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"matblock", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"finalgambit", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 175 && b.Get(1).hp == 235 && !b.Get(1).fainted);
        CHECK(HasFailedText(b, 1, "matblock") && b.Get(1).lastTurnMoveFailed == false);
        CHECK(rng.Empty());
    }
    // Sonda m1le_fp_vs_matblock: Focus Punch bloqueado por Mat Block (NOT_FAIL): no pierde foco (sin Failed
    // focuspunch), gasta PP (20 -> 19), lastTurnMoveFailed = false.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"focuspunch", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"matblock", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 175 && b.Get(1).hp == 235);
        CHECK(b.Get(0).pp[0] == 19 && b.Get(0).lastTurnMoveFailed == false);
        CHECK(HasFailedText(b, 0, "matblock") && !HasFailedText(b, 0, "focuspunch"));
        CHECK(rng.Empty());
    }
    // Sonda m1le_batonpass_stockpile: Stockpile es noCopy; Pikachu hereda los boosts +1 Def/+1 SpD pero no
    // stockpile: Spit Up falla noeffect.
    {
        ScriptedRng rng({});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"stockpile", "batonpass"}), Mon("pikachu", 50, {"spitup", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).stockpileLayers == 1 && b.Get(0).boosts[StatDef] == 1 && b.Get(0).boosts[StatSpd] == 1);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.NeedsPivotSwitch(0));
        b.ChooseSwitch(0, 1);
        b.Step();
        CHECK(b.Get(0).speciesId == "pikachu" && b.Get(0).boosts[StatDef] == 1 && b.Get(0).boosts[StatSpd] == 1);
        CHECK(b.Get(0).stockpileLayers == 0 && b.TeamMember(0, 0).stockpileLayers == 0);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(HasFailedText(b, 0, "noeffect") && b.Get(0).lastTurnMoveFailed == true && b.Get(1).hp == 235);
        CHECK(rng.Empty());
    }
    // Sonda m1le_metronome_item_vs_matblock: el bloqueo por Mat Block (NOT_FAIL) reinicia el contador del objeto
    // Metronome como un escudo: T1 25 (150), T2 30 con boost (145), T3 bloqueado, T4 25 otra vez (120).
    {
        ScriptedRng rng({0, 23, 15, 0, 23, 15, 0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "metronome", {"tackle", "splash"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"splash"}), Mon("mew", 50, {"matblock", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 150 && b.Get(0).metronomeCount == 0);
        b.ChooseMove(0, 0);
        b.ChooseSwitch(1, 1);
        b.Step();
        CHECK(b.Get(1).speciesId == "mew" && b.Get(1).hp == 145 && b.Get(0).metronomeCount == 1);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 145 && b.Get(0).lastTurnMoveFailed == false && b.Get(0).lastTurnMoveSucceeded == false);
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step();
        CHECK(b.Get(1).hp == 120 && b.Get(0).metronomeCount == 0);
        CHECK(rng.Empty());
    }
    // Sonda m1le_sucker_vs_counter: Sucker Punch acierta (197); Counter (prio -5) devuelve 2x38=76 (Mew 99).
    {
        ScriptedRng rng({0, 23, 15, 0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"suckerpunch", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"counter", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 99 && b.Get(1).hp == 197);
        CHECK(b.Get(0).lastTurnMoveFailed == false && b.Get(1).lastTurnMoveFailed == false);
        CHECK(rng.Empty());
    }
    // Sonda m1le_upperhand_vs_aquajet: Upper Hand (+3) acierta contra Aqua Jet (+1) (Snorlax 165) y flincha.
    {
        ScriptedRng rng({0, 23, 15, 0});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"upperhand", "splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"aquajet", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(1).hp == 165 && HasFailedText(b, 1, "flinch"));
        CHECK(b.Get(1).lastTurnMoveFailed == true && b.Get(0).lastTurnMoveFailed == false);
        CHECK(rng.Empty());
    }
    // Sonda m1le_magnitude_vs_fainted_target: Snorlax (Banda Focus) recibe Explosion (102), Mew cae, y su Magnitude
    // contra el objetivo muerto consume Random(100) de ModifyMove (Activate Magnitude 4), gasta PP y falla notarget.
    {
        ScriptedRng rng({0, 23, 15, 0});
        Battle b(d, std::vector<BattlePokemon>{MonIt("snorlax", 50, "", "focussash", {"magnitude", "splash"})},
                 std::vector<BattlePokemon>{Mon("mew", 50, {"explosion", "splash"}), Mon("blastoise", 50, {"splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 0);
        b.Step();
        CHECK(b.Get(0).hp == 102 && b.Get(1).fainted && b.Winner() == -1);
        CHECK(HasFailedText(b, 0, "notarget") && b.Get(0).lastTurnMoveFailed == true);
        bool sawMag = false;
        for (const Event& e : b.Events()) {
            if (e.type == EventType::Activate && e.side == 0 && e.text == "magnitude" && e.value == 4) sawMag = true;
        }
        CHECK(sawMag);
        CHECK(rng.Empty());
    }
}

// M1n-a + M1l-e: campos M1l-e serializados (opcionales v1), Mat Block activo, pivote Baton Pass con accion rival
// pendiente (ActiveMove + pendingMoveIdx) y Revival Blessing (NeedsRevivalChoice), mas corrupcion basica.
TEST(m1n_m1le_roundtrip_and_corruption) {
    CcData& d = D();
    // 1) Campos por Pokemon/Battle (activeMoveActions, focuspunch/chilly/forceSwitch, M1l-d) y Mat Block activo.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"tackle", "splash"}), Mon("pikachu", 50, {"splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"splash"})}, rng);
        b.Start();
        BattlePokemon& p = b.Mutable(0);
        p.activeMoveActions = 3;
        p.focusPunch = true;
        p.focusPunchLost = true;
        p.chillyPrepare = true;
        p.forceSwitchFlag = true;
        p.stockpileLayers = 2;
        p.stockpileDefDebt = -1;
        p.stockpileSpdDebt = -2;
        p.counterArmed = true;
        p.counterDamage = 77;
        p.counterHasTarget = true;
        p.mirrorCoatArmed = true;
        p.mirrorCoatDamage = 88;
        p.mirrorCoatHasTarget = true;
        p.lastDamagedByDamage = 44;
        p.lastDamagedByThisTurn = true;
        p.flingPending = true;
        const std::string snap = b.Serialize();
        ScriptedRng rng2({});
        Battle r = Battle::Restore(d, snap, rng2);
        CHECK(r.Serialize() == snap);
        CHECK(SameBattlePokemon(r.TeamMember(0, 0), b.TeamMember(0, 0)));
        const BattlePokemon& rp = r.TeamMember(0, 0);
        CHECK(rp.activeMoveActions == 3 && rp.focusPunch && rp.focusPunchLost && rp.chillyPrepare && rp.forceSwitchFlag);
        CHECK(rp.stockpileLayers == 2 && rp.stockpileDefDebt == -1 && rp.stockpileSpdDebt == -2 &&
              rp.counterArmed && rp.counterDamage == 77 && rp.counterHasTarget && rp.mirrorCoatArmed &&
              rp.mirrorCoatDamage == 88 && rp.mirrorCoatHasTarget && rp.lastDamagedByDamage == 44 &&
              rp.lastDamagedByThisTurn && rp.flingPending);
        // Mat Block activo + queueWillAct en el JSON (mutado sobre la instantanea; no hay API publica para fijarlo).
        Json root = ParseJson(snap);
        root.obj["sides"].arr[0].obj["matBlock"] = TBool(true);
        root.obj["queueWillAct"] = TBool(false);
        const std::string snapMb = JsonToString(root);
        ScriptedRng rng3({});
        Battle rmb = Battle::Restore(d, snapMb, rng3);
        CHECK(rmb.SideLayers(0, "matblock") == 1 && rmb.SideLayers(1, "matblock") == 0);
        CHECK(rmb.Serialize() == snapMb);
        CHECK(root.obj["sides"].arr[1].obj.at("matBlock").AsBool() == false);
        // Corrupcion: rangos/tipos invalidos y enums desconocidos.
        Json bad = ParseJson(snap);
        bad.obj["team"].arr[0].arr[0].obj["activeMoveActions"] = TNum(-1);
        CHECK(RestoreThrows(d, bad, rng3, "activeMoveActions"));
        bad = ParseJson(snap);
        bad.obj["team"].arr[0].arr[0].obj["focusPunch"] = TStr("si");
        CHECK(RestoreThrows(d, bad, rng3, "focusPunch"));
        bad = ParseJson(snap);
        bad.obj["sides"].arr[0].obj["matBlock"] = TStr("si");
        CHECK(RestoreThrows(d, bad, rng3, "matBlock"));
        bad = ParseJson(snap);
        bad.obj["actionSelfSwitchKind"] = TStr("raro");
        CHECK(RestoreThrows(d, bad, rng3, "actionSelfSwitchKind"));
        bad = ParseJson(snap);
        bad.obj["pendingMoveIdx"].arr[0] = TNum(9);
        CHECK(RestoreThrows(d, bad, rng3, "pendingMoveIdx"));
        bad = ParseJson(snap);
        bad.obj["queueWillAct"] = TStr("no");
        CHECK(RestoreThrows(d, bad, rng3, "queueWillAct"));
        bad = ParseJson(snap);
        bad.obj["team"].arr[0].arr[0].obj["stockpileLayers"] = TNum(4);
        CHECK(RestoreThrows(d, bad, rng3, "stockpileLayers"));
        // Compatibilidad v1: sin los campos opcionales M1l-e (y sin matBlock) se restaura con defaults.
        Json old = ParseJson(snap);
        old.obj.erase("pendingMoveIdx");
        old.obj.erase("actionSelfSwitchKind");
        old.obj.erase("actionSelfSwitchMoveId");
        old.obj.erase("queueWillAct");
        old.obj["sides"].arr[0].obj.erase("matBlock");
        old.obj["sides"].arr[1].obj.erase("matBlock");
        const char* pkeys[] = {"activeMoveActions", "focusPunch", "focusPunchLost", "chillyPrepare", "forceSwitchFlag",
                               "stockpileLayers", "stockpileDefDebt", "stockpileSpdDebt", "counterArmed", "counterDamage",
                               "counterHasTarget", "mirrorCoatArmed", "mirrorCoatDamage", "mirrorCoatHasTarget",
                               "lastDamagedByDamage", "lastDamagedByThisTurn", "flingPending"};
        for (const char* k : pkeys) old.obj["team"].arr[0].arr[0].obj.erase(k);
        for (const char* k : pkeys) old.obj["team"].arr[1].arr[0].obj.erase(k);
        ScriptedRng rngOld({});
        Battle rold = Battle::Restore(d, JsonToString(old), rngOld);
        CHECK(rold.TeamMember(0, 0).activeMoveActions == 0 && !rold.TeamMember(0, 0).focusPunch &&
              !rold.TeamMember(0, 0).stockpileLayers && rold.SideLayers(0, "matblock") == 0);
    }
    // 2) Pivote Baton Pass: roundtrip con pivotKind/pivotMoveId, pendingMoveIdx y ActiveMove rival pendiente.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"swordsdance", "batonpass", "splash"}), Mon("pikachu", 50, {"splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step(); // Swords Dance (+2 Atk) y Splash
        CHECK(b.Get(0).boosts[StatAtk] == 2 && b.Get(0).pp[1] == 40);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // Baton Pass: pausa con Tackle de Snorlax pendiente
        CHECK(b.NeedsPivotSwitch(0) && !b.NeedsRevivalChoice(0));
        const std::string snap = b.Serialize();
        const Json root = ParseJson(snap);
        CHECK(root.At("pivot").At("pending").AsBool() && root.At("pivot").At("side").AsInt() == 0);
        CHECK(root.At("pivot").At("kind").AsString() == "copyvolatile" && root.At("pivot").At("moveId").AsString() == "batonpass");
        CHECK(root.At("pendingMove").AsArray()[1].AsBool() && root.At("pendingMoveIdx").AsArray()[1].AsInt() == 0);
        CHECK(root.At("pendingMoveIdx").AsArray()[0].AsInt() == -1);
        CHECK(root.At("actionSelfSwitchKind").AsString() == "copyvolatile");
        ScriptedRng rngR({0, 23, 15});
        Battle r = Battle::Restore(d, snap, rngR);
        CHECK(r.NeedsPivotSwitch(0) && r.Serialize() == snap);
        b.ChooseSwitch(0, 1);
        b.Step();
        r.ChooseSwitch(0, 1);
        r.Step();
        CHECK(b.Get(0).speciesId == "pikachu" && r.Get(0).speciesId == "pikachu");
        CHECK(b.Get(0).boosts[StatAtk] == 2 && r.Get(0).boosts[StatAtk] == 2);
        CHECK(b.Get(0).hp < 110 && r.Get(0).hp == b.Get(0).hp);
        CHECK(HasSwitchedFrom(r, 0, "batonpass", 1, "pikachu"));
        CHECK(r.Serialize() == b.Serialize());
        CHECK(rng.Empty() && rngR.Empty());
        // Variante v1 sin pendingMoveIdx (instantanea previa a M1l-e): se reconstruye desde pendingMove/chosen y
        // la accion pendiente de Snorlax sigue ejecutandose.
        Json old = ParseJson(snap);
        old.obj.erase("pendingMoveIdx");
        ScriptedRng rngO({0, 23, 15});
        Battle ro = Battle::Restore(d, JsonToString(old), rngO);
        ro.ChooseSwitch(0, 1);
        ro.Step();
        CHECK(ro.Get(0).speciesId == "pikachu" && ro.Get(0).hp == b.Get(0).hp && HasSwitchedFrom(ro, 0, "batonpass", 1, "pikachu"));
        CHECK(rngO.Empty());
    }
    // 3) Revival Blessing: NeedsRevivalChoice + select fainted bench, serializacion mid-pausa y continuacion.
    {
        ScriptedRng rng({0, 23, 15});
        Battle b(d, std::vector<BattlePokemon>{Mon("mew", 50, {"splash", "revivalblessing"}), Mon("pikachu", 5, {"splash"})},
                 std::vector<BattlePokemon>{Mon("snorlax", 50, {"tackle", "splash"})}, rng);
        b.Start();
        b.ChooseMove(0, 0);
        b.ChooseMove(1, 1);
        b.Step(); // T1 Splash/Splash
        b.ChooseSwitch(0, 1);
        b.ChooseMove(1, 0);
        b.Step(); // T2 Mew sale, entra Pikachu L5 y Tackle lo debilita (acc 0, crit 23, dmg 15)
        CHECK(b.Get(0).speciesId == "pikachu" && b.Get(0).fainted && b.NeedsReplacement(0));
        b.ChooseSwitch(0, 0);
        b.Step(); // T3 reemplazo: vuelve Mew; Pikachu sigue debilitado en la banca
        CHECK(b.Get(0).speciesId == "mew" && !b.NeedsReplacement(0) && b.TeamMember(0, 1).fainted);
        b.ChooseMove(0, 1);
        b.ChooseMove(1, 1);
        b.Step(); // T4 Revival Blessing: pausa pidiendo un debilitado (Snorlax Splash queda pendiente)
        CHECK(b.NeedsPivotSwitch(0) && b.NeedsRevivalChoice(0) && b.Get(0).speciesId == "mew");
        const std::string snap = b.Serialize();
        const Json root = ParseJson(snap);
        CHECK(root.At("pivot").At("kind").AsString() == "revival" && root.At("pivot").At("moveId").AsString() == "revivalblessing");
        CHECK(root.At("actionSelfSwitchKind").AsString() == "revival");
        ScriptedRng rngR({});
        Battle r = Battle::Restore(d, snap, rngR);
        CHECK(r.NeedsRevivalChoice(0) && r.NeedsPivotSwitch(0) && r.Serialize() == snap);
        b.ChooseSwitch(0, 1); // indice de Pikachu debilitado en la banca
        r.ChooseSwitch(0, 1);
        b.Step();
        r.Step();
        CHECK(b.Get(0).speciesId == "mew" && r.Get(0).speciesId == "mew");
        CHECK(!b.TeamMember(0, 1).fainted && !r.TeamMember(0, 1).fainted);
        CHECK(b.TeamMember(0, 1).hp == 10 && r.TeamMember(0, 1).hp == 10);
        CHECK(b.Get(1).hp == 235 && r.Get(1).hp == 235);
        CHECK(r.Serialize() == b.Serialize() && rng.Empty() && rngR.Empty());
        // Corrupcion: pivot.kind desconocido y revival con moveId incoherente.
        Json bad = ParseJson(snap);
        bad.obj["pivot"].obj["kind"] = TStr("otro");
        CHECK(RestoreThrows(d, bad, rngR, "pivot.kind"));
        bad = ParseJson(snap);
        bad.obj["pivot"].obj["moveId"] = TStr("batonpass");
        CHECK(RestoreThrows(d, bad, rngR, "pivot.moveId"));
    }
}

int main(int argc, char** argv) {
    if (argc < 2) {
        std::printf("Uso: CellZeroCoreTests <ruta a game/CellZero/Data>\n");
        return 2;
    }
    gDataDir = argv[1];
    std::printf("CellZeroCoreTests (%zu tests)\n", Tests().size());
    for (const TestCase& t : Tests()) {
        const int before = gFailures;
        try {
            t.fn();
        } catch (const std::exception& ex) {
            ++gFailures;
            std::printf("  EXCEPCION en %s: %s\n", t.name.c_str(), ex.what());
        }
        std::printf("[%s] %s\n", gFailures == before ? "OK  " : "FAIL", t.name.c_str());
    }
    std::printf("\n%zu tests, %d comprobaciones, %d fallos\n", Tests().size(), gChecks, gFailures);
    return gFailures == 0 ? 0 : 1;
}

