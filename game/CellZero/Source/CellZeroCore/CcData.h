#pragma once

// Datos de juego de Cell Zero (JSON v0 generado en game/CellZero/Data).

#include <map>
#include <string>
#include <vector>

namespace cc {

struct StatBlock {
    int hp = 0, atk = 0, def = 0, spa = 0, spd = 0, spe = 0;
};

struct SpeciesData {
    std::string id, nameEn, nameEs;
    int num = 0;
    std::vector<std::string> types; // ids en minusculas ("electric")
    StatBlock baseStats;
    std::map<std::string, std::string> abilities; // "0","1","H","S" -> nombre EN
    std::map<std::string, std::string> abilityIds; // "0","1","H","S" -> id en minusculas
    double weightkg = 0.0;
    int weighthg = 0; // peso en hectogramos (Showdown getWeight sin habilidades/objetos)
    int gen = 0;
    bool nfe = false; // puede evolucionar (Eviolite)
    std::string forme, baseSpecies, isNonstandard;
    // M1k: Mega/Primal/Ultra/G-Max/Tera-formas
    std::string baseSpeciesId; // id de la especie base (siempre; p. ej. "charizard" para Charizard-Mega-X)
    std::string canGigantamax; // id del G-Max move ("gmaxwildfire") o ""
    std::string requiredItem, requiredMove, changesFrom; // ids en minusculas o ""
    std::vector<std::string> battleOnly; // ids de especies (formas solo de batalla)
    bool isMega = false, isPrimal = false, cannotDynamax = false;
};

struct SecondaryData {
    int chance = 100; // sin chance en los datos = 100 (Showdown: siempre)
    std::string status;         // "par","brn","psn","tox","slp","frz" o ""
    std::string volatileStatus; // "flinch","confusion",...
    std::map<std::string, int> boosts;     // etapas al objetivo
    std::map<std::string, int> selfBoosts; // etapas al usuario (secondary.self.boosts)
    bool present = false; // existe el bloque secondary en los datos (aunque este vacio: se tira random(100) igual)
    bool hasSelf = false; // el secundario tiene bloque self (Covert Cloak lo conserva)
};

struct MoveData {
    std::string id, nameEn, nameEs, type, category; // type minuscula; category: "Physical"/"Special"/"Status"
    int num = 0;
    int basePower = 0;
    int multihitMin = 1, multihitMax = 1; // 1 = un golpe; 2..n fijo; [2,5] aleatorio (muestra de 20 de Showdown)
    bool multiaccuracy = false; // precision (y potencia en Triple Kick/Axel) por golpe de multi-golpe
    bool ignoreEvasion = false; // ignora las etapas de evasion del objetivo (Sacred Sword, Chip Away...)
    bool ignoreDefensive = false; // ignora las etapas de Def/SpD del objetivo (mismos 4 movimientos que ignoreEvasion)
    bool hasAccuracy = false; // false = accuracy true (siempre acierta)
    int accuracy = 0;
    int pp = 0;
    int priority = 0;
    std::string target; // "normal","self","allAdjacentFoes","allies","adjacentAlly",...
    bool ignoreImmunity = false; // true: ignora inmunidad de tipo (por defecto en movimientos de estado salvo Onda Trueno)
    std::vector<std::string> ignoreImmunityTypes; // tipos cuya inmunidad ignora (p. ej. "ground" en Thousand Arrows)
    std::string status; // estado primario que aplica ("brn","par","psn","tox","slp","frz") o ""
    std::string volatileStatus; // volatil primario que aplica (p. ej. "confusion") o ""
    std::string sideCondition;  // trampa/pantalla que pone al lado objetivo ("stealthrock","spikes","toxicspikes","stickyweb","reflect","lightscreen","auroraveil") o ""
    std::string weather;        // clima que pone (id Showdown en minusculas: "sunnyday","raindance","sandstorm","snowscape","hail") o ""
    std::string terrain;        // terreno que pone (id Showdown: "electricterrain","grassyterrain","psychicterrain","mistyterrain") o ""
    bool selfSwitch = false;    // autoconmutacion (Chilly Reception, U-turn, Volt Switch...)
    std::string selfSwitchKind; // "true", "copyvolatile" (Baton Pass) o "shedtail" (Shed Tail) si selfSwitch
    bool forceSwitch = false;   // phazing (Roar, Whirlwind, Dragon Tail, Circle Throw)
    std::string slotCondition;  // slotCondition de Showdown en minusculas ("wish","healingwish","lunardance","revivalblessing") o ""
    bool priorityCharge = false; // priorityChargeCallback (Focus Punch, Chilly Reception, Beak Blast, Shell Trap)
    bool beforeMove = false;    // beforeMoveCallback (Focus Punch, Bide)
    bool callsMove = false;     // callsMove (Metronome, Sleep Talk, Assist, Copycat...)
    bool breaksScreens = false; // rompe Reflect/Light Screen/Aurora Veil del lado objetivo antes del dano (Brick Break, Psychic Fangs, Raging Bull)
    bool sleepUsable = false;   // sleepUsable de Showdown: ejecutable dormido (Sleep Talk, Snore)
    bool noSleepTalk = false;   // flags.nosleeptalk: excluido de Sleep Talk
    bool charge = false;        // flags.charge: excluido de Sleep Talk (movimientos de 2 turnos)
    std::string selfdestruct;   // selfdestruct de Showdown ("always"/"ifHit") o ""
    std::map<std::string, int> boosts; // atk/def/spa/spd/spe/accuracy/evasion -> etapas
    std::map<std::string, int> selfBoosts; // move.self.boosts (al usuario tras golpear; p. ej. Close Combat, Overheat)
    int selfChance = -1;               // move.self.chance: -1 = sin campo (se tira Random(100) y se aplica siempre)
    std::map<std::string, int> selfBoostBoosts; // move.selfBoost.boosts (Scale Shot, Clanging Scales...): tras acertar, sin tirada
    bool thawsTarget = false;          // thawsTarget (Scald, Scorching Sands...): descongela al objetivo al golpear
    int healNum = 0, healDen = 1;      // heal [num, den] (Recover...) o 0 si no cura
    int fixedDamage = -1;              // -1 no; -2 = nivel del usuario (Seismic Toss); >=0 valor fijo (Dragon Rage)
    int drainNum = 0, drainDen = 1;    // drain [num, den] (drenaje: cura al usuario)
    int recoilNum = 0, recoilDen = 1;  // recoil [num, den] (retroceso: dana al usuario)
    bool defrost = false;              // flags.defrost (Scald, Flame Wheel...): puede usarse congelado y lo cura
    bool contact = false;              // flags.contact (Tough Claws, Fluffy)
    // M1g2/M1h3/M1h4: flags de movimiento
    bool bullet = false;               // flags.bullet (Bulletproof)
    bool sound = false;                // flags.sound (Soundproof)
    bool punch = false;                // flags.punch (Iron Fist)
    bool bite = false;                 // flags.bite (Strong Jaw)
    bool pulse = false;                // flags.pulse (Mega Launcher)
    bool slicing = false;              // flags.slicing (Sharpness)
    bool powder = false;               // flags.powder (inmunidad natural de tipo Planta, Overcoat, Safety Goggles)
    bool wind = false;                 // flags.wind (Wind Rider)
    bool heal = false;                 // flags.heal (Triage)
    bool sheerForceActive = false;     // transitorio: Sheer Force elimino secondaries/self del movimiento actual
    bool dance = false;                // M1m: flags.dance (Dancer)
    bool smartTarget = false;          // M1m: smartTarget (Dragon Darts; tambien por id en el motor)
    bool tracksTarget = false;         // M1m: tracksTarget (Snipe Shot; tambien por id en el motor)
    // flags de proteccion/sustituto (M1l-a) y campos de Z/Max/Tera (M1k)
    bool protectFlag = false;          // flags.protect (lo bloquean los escudos de la familia Protect / Max Guard)
    bool bypassSub = false;            // flags.bypasssub (ignora el sustituto)
    bool stallingMove = false;         // stallingMove de Showdown (familia Protect, Endure, Max Guard, Mat Block)
    bool breaksProtect = false;        // breaksProtect de Showdown (Feint, Phantom Force, Shadow Force, Hyperspace Fury/Hole)
    bool failEncore = false;           // flags.failencore (Encore no puede forzar este movimiento)
    std::string nonGhostTarget;        // nonGhostTarget de Showdown (Curse: "self") o ""
    // M1l-f: overrides de stats, robo de etapas y pseudo-clima
    std::string overrideOffensiveStat;   // "def" (Body Press) o "" (por categoria: atk/spa)
    std::string overrideDefensiveStat;   // "def" (Psyshock/Psystrike/Secret Sword) o "" (por categoria: def/spd)
    std::string overrideOffensivePokemon; // "target" (Foul Play: stats/etapas del defensor) o ""
    std::string overrideDefensivePokemon; // "source" (ninguno en gen9) o ""
    bool stealsBoosts = false;         // stealsBoosts de Showdown (Spectral Thief)
    std::string pseudoWeather;         // pseudoWeather de Showdown ("fairylock") o ""
    int maxMovePower = 0;              // maxMove.basePower (0 si no aplica: Z, Max, estado y Struggle)
    int zMoveBasePower = 0;            // zMove.basePower (solo movimientos daninos genericos Z)
    bool hasZMove = false;             // existe el bloque zMove en los datos
    std::map<std::string, int> zMoveBoost; // zMove.boost (Z de estado)
    std::string zMoveEffect;           // zMove.effect (Z de estado)
    bool basePowerCallback = false;    // el movimiento tiene basePowerCallback en Showdown (excepcion boost Tera 60)
    std::string selfVolatileStatus;    // move.self.volatileStatus (p. ej. "mustrecharge")
    SecondaryData secondary;           // bloque secondary (respaldo; Showdown usa secondaries[])
    std::vector<SecondaryData> secondaries; // secondaries[] (Fire Fang, Triple Arrows...): una tirada Random(100) por entrada
    std::string shortDescEn;
    std::string isNonstandard;
    bool isZ = false, isMax = false;
    int critRatio = 1; // 1 = 1/24, 2 = 1/8, 3 = 1/2, 4 = siempre (tabla gen 7+)
    int willCrit = -1; // -1 = no definido (tirar), 0 = nunca, 1 = siempre critico (sin tirada)
    std::string ohko;         // "", "true" (Fissure/Guillotine/Horn Drill), "ice" (Sheer Cold)

    bool IsDamaging() const { return category == "Physical" || category == "Special"; }
    bool TargetsSelf() const { return target == "self"; }
};

struct TypeData {
    std::string id, nameEn, nameEs;
    std::map<std::string, double> damageTaken; // tipo atacante (id) -> multiplicador
};

struct NatureData {
    std::string id, nameEn, nameEs, plus, minus; // plus/minus: "atk","def","spa","spd","spe" o ""
};

struct AbilityData {
    std::string id, nameEn, nameEs, shortDescEn, isNonstandard;
    int num = 0;
};

struct ItemData {
    std::string id, nameEn, nameEs, shortDescEn, isNonstandard;
    int num = 0;
    std::map<std::string, std::string> megaStone; // clave especie (nombre EN normalizado al cargar) -> forma Mega (id)
    std::vector<std::string> itemUser;    // especies (nombres EN, como en Showdown/items.json)
    std::vector<std::string> itemUserIds; // especies (ids normalizados) para el motor (Z especifico / M1k)
    bool isBerry = false;
    bool isGem = false;
    std::map<std::string, int> boosts; // boosts aplicados al consumirse (useItem)
    bool hasFling = false;             // el objeto se puede lanzar con Fling
    int flingBasePower = 0;            // item.fling.basePower
    std::string flingStatus;           // item.fling.status ("brn","par","tox"...) o ""
    std::string flingVolatileStatus;   // item.fling.volatileStatus ("flinch") o ""
    bool hasNaturalGift = false;       // el objeto da tipo/potencia a Natural Gift
    int naturalGiftBasePower = 0;      // item.naturalGift.basePower
    std::string naturalGiftType;       // item.naturalGift.type en minusculas ("psychic","flying"...)
    bool isPrimalOrb = false;
    bool hasZMove = false;
    bool zMoveGeneric = false;         // zMove === true (cristal generico por tipo)
    std::string zMoveName, zMoveType, zMoveFrom; // nombres/valores originales (zMoveType en minusculas)
    std::string zMoveId;               // id del Z move especifico ("" si generico)
    std::string zMoveFromId;           // id del movimiento base requerido ("" si generico)
};

struct CcData {
    std::map<std::string, SpeciesData> species;
    std::map<std::string, MoveData> moves;
    std::map<std::string, TypeData> types;
    std::map<std::string, NatureData> natures;
    std::map<std::string, AbilityData> abilities;
    std::map<std::string, ItemData> items;
    std::string showdownVersion; // meta.json -> showdownVersion (referencia de la instantanea de batalla)
    std::string dataHash;        // meta.json -> dataHash (vacio hasta M1n-b; si existe, la instantanea lo exige)

    const SpeciesData& Species(const std::string& id) const;
    const MoveData& Move(const std::string& id) const;
    const TypeData& Type(const std::string& id) const;
    const NatureData* Nature(const std::string& id) const; // nullptr si id vacio o desconocido
};

// Carga species.json, moves.json, types.json, natures.json, abilities.json, items.json y meta.json de dataDir.
// Lanza std::runtime_error si algo falta o esta mal formado.
CcData LoadCcData(const std::string& dataDir);

} // namespace cc
