// Arnés de paridad de batallas aleatorias contra Showdown 0.11.11 (M1n-c).
//
// Genera casos deterministas (equipos, decisiones y tiradas), juega cada batalla en Showdown con
// b.prng.random sustituido por un generador guionizado que registra (base, span, raw) por paso,
// guarda los snapshots dorados de Showdown y ejecuta el mismo caso en CellZeroCore (runner C++).
//
// Uso:
//   node game/tools/parity/random_battles.cjs --profile p0 --cases 100 --seed 20261222
//   node game/tools/parity/random_battles.cjs --profile all --cases 100
//   node game/tools/parity/random_battles.cjs --profile p1 --case 20261231 --cases 1
//
// Salida: .cache/random_cases.json, .cache/runner_out.json, .cache/random_report.json,
// .cache/failures/<seed>.json (con --profile all se usa el sufijo _<perfil>).
"use strict";

const fs = require("node:fs");
const path = require("node:path");
const { spawnSync } = require("node:child_process");

const SD_VERSION = "0.11.11";
const HERE = __dirname;
const REPO_ROOT = path.resolve(HERE, "..", "..", "..");
const DATA_DIR = path.join(REPO_ROOT, "game", "CellZero", "Data");
const CACHE_DIR = path.join(HERE, ".cache");
const SD_CACHE_LOCAL = path.join(CACHE_DIR, "sd");
const SD_PKG = process.env.SD_CACHE
  ? path.join(process.env.SD_CACHE, "node_modules", "pokemon-showdown")
  : path.join(SD_CACHE_LOCAL, "node_modules", "pokemon-showdown");
const RUNNER_EXE = path.join(HERE, "bin", "CellZeroParityRunner.exe");
const BUILD_RUNNER = path.join(HERE, "build_runner.ps1");

// ---------------------------------------------------------------------------
// Showdown y datos
// ---------------------------------------------------------------------------

function loadShowdown() {
  if (!fs.existsSync(SD_PKG)) {
    fs.mkdirSync(SD_CACHE_LOCAL, { recursive: true });
    console.log("Instalando pokemon-showdown@" + SD_VERSION + " en .cache/sd ...");
    const npm = process.platform === "win32" ? "npm.cmd" : "npm";
    const r = spawnSync(npm, ["install", "pokemon-showdown@" + SD_VERSION, "--no-save", "--ignore-scripts", "--no-audit", "--no-fund"], {
      cwd: SD_CACHE_LOCAL,
      stdio: "inherit",
      shell: process.platform === "win32",
    });
    if (r.status !== 0) throw new Error("No se pudo instalar pokemon-showdown@" + SD_VERSION + " (código " + r.status + ")");
  }
  return require(SD_PKG);
}

const SHOWDOWN = loadShowdown();
const { Battle, Teams, Dex } = SHOWDOWN;
const dex = Dex.mod("gen9");

function loadArray(name) {
  const arr = JSON.parse(fs.readFileSync(path.join(DATA_DIR, name), "utf8"));
  if (!Array.isArray(arr)) throw new Error(name + ": se esperaba un array");
  return arr;
}

const DATA = {
  species: new Map(loadArray("species.json").map((x) => [x.id, x])),
  moves: new Map(loadArray("moves.json").map((x) => [x.id, x])),
  abilities: new Map(loadArray("abilities.json").map((x) => [x.id, x])),
  items: new Map(loadArray("items.json").map((x) => [x.id, x])),
  natures: new Map(loadArray("natures.json").map((x) => [x.id, x])),
  meta: JSON.parse(fs.readFileSync(path.join(DATA_DIR, "meta.json"), "utf8")),
};

// ---------------------------------------------------------------------------
// RNG determinista del generador (separado del RNG de batalla)
// ---------------------------------------------------------------------------

function splitmix32(seed) {
  let a = seed >>> 0;
  return function next() {
    a = (a + 0x9e3779b9) >>> 0;
    let t = a ^ (a >>> 16);
    t = Math.imul(t, 0x21f0aaad) >>> 0;
    t = t ^ (t >>> 15);
    t = Math.imul(t, 0x735a2d97) >>> 0;
    return (t ^ (t >>> 15)) >>> 0;
  };
}

function stream(seed, tag) {
  return splitmix32((seed ^ Math.imul(tag, 0x9e3779b9)) >>> 0);
}

const pick = (rng, n) => rng() % n;

// ---------------------------------------------------------------------------
// Pools y perfiles
// ---------------------------------------------------------------------------

const P0_SPECIES = ["snorlax", "rhydon", "machamp", "blastoise", "pikachu", "charizard", "alakazam", "crobat"];

// Daño puro: 100 % de precisión (o accuracy true), sin secundarios, sin multigolpe, BP fijo,
// sin callbacks de estado/potencia. Validado en validateProfile ("pureDamage": true).
const P0_MOVES = [
  "tackle", "scratch", "pound", "quickattack", "strength", "swift", "hypervoice",
  "watergun", "surf", "aquajet", "vinewhip", "leafage", "magicalleaf", "shockwave", "overdrive",
  "iceshard", "machpunch", "vacuumwave", "earthquake", "gust", "wingattack", "aerialace",
  "xscissor", "powergem", "accelerock", "shadowsneak", "shadowpunch", "dragonclaw", "dragonpulse",
  "dragonhammer", "brutalswing", "bulletpunch", "smartstrike", "dazzlinggleam", "fairywind",
  "disarmingvoice",
];

const P1_SPECIES = [
  "ferrothorn", "snorlax", "rhydon", "conkeldurr", "machamp", "tyranitar", "scizor", "corviknight",
  "heatran", "blastoise", "gyarados", "gholdengo", "pikachu", "charizard", "garchomp", "alakazam",
  "weavile", "crobat",
];

// M1g-M1j sobre P0: estados, cambios, secundarios, drenaje/retroceso, daño fijo, multi-golpe,
// multiaccuracy, potencia variable y callbacks de estado/potencia (todos cubiertos por probe.cjs
// o data-driven equivalentes). Fuera: Trump Card (depende de PP Ups), movimientos de dos turnos,
// autoconmutación (salvo Chilly Reception en P2), trampas/objetos de recuperación no modelados...
const P1_EXTRA_MOVES = [
  // cambios y estados
  "swordsdance", "bulkup", "calmmind", "nastyplot", "dragondance", "irondefense", "amnesia", "agility",
  "coil", "howl", "growl", "leer", "tailwhip", "charm", "screech", "sandattack", "doubleteam",
  "willowisp", "thunderwave", "toxic", "toxicthread", "hypnosis", "confuseray", "recover", "softboiled",
  "slackoff", "splash",
  // daño con secundarios (estado/etapas/flinch/confusión)
  "thunderbolt", "icebeam", "flamethrower", "psychic", "shadowball", "energyball", "sludgewave",
  "moonblast", "flashcannon", "airslash", "ironhead", "crunch", "rockslide", "firefang", "triplearrows",
  "diamondstorm", "flamecharge", "closecombat", "scaleshot", "clangingscales", "scald", "discharge",
  "bodyslam", "poisonjab", "zenheadbutt", "waterpulse",
  // drenaje / retroceso
  "gigadrain", "drainpunch", "hornleech", "doubleedge", "bravebird", "flareblitz",
  // daño fijo
  "seismictoss", "nightshade", "dragonrage",
  // multi-golpe y multiaccuracy
  "bulletseed", "doublekick", "doubleironbash", "twineedle", "iciclespear", "rockblast",
  "triplekick", "tripleaxel", "populationbomb",
  // potencia variable / callbacks
  "lowkick", "grassknot", "heavyslam", "heatcrash", "storedpower", "powertrip", "eruption", "waterspout",
  "dragonenergy", "hardpress", "gyroball", "electroball", "acrobatics", "punishment", "lastrespects",
  "ragefist", "flail", "reversal", "crushgrip", "wringout", "return", "frustration", "pikapapow",
  "veeveevolley",
  // callbacks de estado de turno
  "boltbeak", "fishiousrend", "payback", "avalanche", "revenge", "assurance", "stompingtantrum",
  "temperflare", "hex", "infernalparade", "smellingsalts", "wakeupslap", "facade",
];

const P1_MOVES = [...P0_MOVES, ...P1_EXTRA_MOVES];

const P2_EXTRA_SPECIES = [
  "dusclops", "chansey", "clefable", "metagross", "dragonite", "gengar", "baxcalibur", "fluttermane",
];

const P2_SPECIES = [...P1_SPECIES, ...P2_EXTRA_SPECIES];

// Campo (M1i/M1j) + control de trampas/pantallas + pivote Chilly Reception.
const P2_EXTRA_MOVES = [
  "sunnyday", "raindance", "sandstorm", "snowscape", "hail",
  "electricterrain", "grassyterrain", "psychicterrain", "mistyterrain",
  "stealthrock", "spikes", "toxicspikes", "stickyweb",
  "reflect", "lightscreen", "auroraveil",
  "defog", "rapidspin", "brickbreak", "psychicfangs", "ragingbull", "chillyreception",
  "thunder", "hurricane", "blizzard", "hydrosteam", "risingvoltage", "expandingforce",
  "grassyglide", "terrainpulse", "steelroller", "psyblade", "magnitude", "bulldoze",
];

const P2_MOVES = [...P1_MOVES, ...P2_EXTRA_MOVES];

const P2_ABILITIES = [
  "hugepower", "purepower", "guts", "technician", "adaptability", "toughclaws", "rockhead", "magicguard",
  "multiscale", "shadowshield", "filter", "solidrock", "thickfat", "fluffy",
  "levitate", "waterabsorb", "voltabsorb", "eartheater", "dryskin", "sapsipper", "lightningrod",
  "stormdrain", "motordrive", "wonderguard",
  "immunity", "limber", "waterveil", "magmaarmor", "insomnia", "vitalspirit", "owntempo", "naturalcure",
  "shedskin", "intimidate",
  "drizzle", "drought", "sandstream", "snowwarning",
  "swiftswim", "chlorophyll", "sandrush", "slushrush", "sandveil", "snowcloak", "sandforce", "raindish",
  "icebody", "solarpower", "hydration",
  "electricsurge", "grassysurge", "psychicsurge", "mistysurge",
];

const P2_ITEMS = [
  "leftovers", "lifeorb", "choiceband", "choicespecs", "choicescarf", "assaultvest", "eviolite",
  "focussash", "expertbelt", "rockyhelmet", "sitrusberry", "lumberry", "heavydutyboots",
  "heatrock", "damprock", "smoothrock", "icyrock", "lightclay", "terrainextender",
  "electricseed", "grassyseed", "psychicseed", "mistyseed",
];

const BASE_PROFILE = {
  teamSizes: [1, 1],
  levels: [50, 50],
  species: P0_SPECIES,
  moves: P0_MOVES,
  abilities: ["runaway"],
  inertAbilityPercent: 0,
  items: [],
  noItemPercent: 0,
  natures: [""],
  neutralNaturePercent: 0,
  evMode: "zero",
  switchProb: 0,
  maxSteps: 30,
  allowSpeedTies: false,
  pureDamage: false,
  uniqueNeutralSpeeds: false,
};

const PROFILES = {
  p0: {
    ...BASE_PROFILE,
    name: "P0 básico",
    teamSizes: [1, 1],
    species: P0_SPECIES,
    moves: P0_MOVES,
    maxSteps: 20,
    pureDamage: true,
    uniqueNeutralSpeeds: true,
  },
  p1: {
    ...BASE_PROFILE,
    name: "P1 estados",
    teamSizes: [1, 3],
    species: P1_SPECIES,
    moves: P1_MOVES,
    switchProb: 20,
    maxSteps: 30,
    uniqueNeutralSpeeds: true,
  },
  p2: {
    ...BASE_PROFILE,
    name: "P2 campo",
    teamSizes: [1, 3],
    species: P2_SPECIES,
    moves: P2_MOVES,
    abilities: P2_ABILITIES,
    inertAbilityPercent: 20,
    items: P2_ITEMS,
    noItemPercent: 15,
    natures: [...DATA.natures.keys()],
    neutralNaturePercent: 50,
    evMode: "varied",
    switchProb: 20,
    maxSteps: 30,
    uniqueNeutralSpeeds: true,
  },
  p3: {
    ...BASE_PROFILE,
    name: "P3 modelado",
    teamSizes: [2, 6],
    species: P2_SPECIES,
    moves: P2_MOVES,
    abilities: P2_ABILITIES,
    inertAbilityPercent: 20,
    items: P2_ITEMS,
    noItemPercent: 15,
    natures: [...DATA.natures.keys()],
    neutralNaturePercent: 50,
    evMode: "varied",
    switchProb: 25,
    maxSteps: 30,
    uniqueNeutralSpeeds: true,
  },
};

function neutralSpeedAt50(speciesId) {
  const sp = DATA.species.get(speciesId);
  if (!sp) return null;
  return Math.floor(((2 * sp.baseStats.spe + 31) * 50) / 100) + 5;
}

function validateProfile(key, profile) {
  const errors = [];
  const species = profile.species;
  for (const id of species) {
    if (!DATA.species.has(id)) errors.push("especie desconocida en Data: " + id);
    if (!dex.species.get(id).exists) errors.push("especie desconocida en Dex: " + id);
  }
  if (profile.uniqueNeutralSpeeds) {
    const seen = new Map();
    for (const id of species) {
      const s = neutralSpeedAt50(id);
      if (seen.has(s)) errors.push(`velocidad neutra L50 repetida (${s}): ${seen.get(s)} y ${id}`);
      seen.set(s, id);
    }
  }
  for (const id of profile.moves) {
    const m = DATA.moves.get(id);
    if (!m) { errors.push("movimiento desconocido en Data: " + id); continue; }
    if (!dex.moves.get(id).exists) errors.push("movimiento desconocido en Dex: " + id);
    if (profile.pureDamage) {
      const bad = [];
      if (m.category !== "Physical" && m.category !== "Special") bad.push("category=" + m.category);
      if (!(m.basePower > 0)) bad.push("basePower=" + m.basePower);
      if (!(m.accuracy === true || m.accuracy === 100)) bad.push("accuracy=" + m.accuracy);
      for (const k of ["secondary", "secondaries", "boosts", "selfBoosts", "selfBoost", "heal", "drain", "recoil", "damage", "status", "volatileStatus", "sideCondition", "weather", "terrain", "multihit"]) {
        if (m[k] !== undefined) bad.push(k);
      }
      for (const k of ["multiaccuracy", "selfSwitch", "breaksScreens", "thawsTarget", "ignoreEvasion", "ignoreDefensive", "forceSwitch", "selfdestruct", "ohko", "recharge", "charge"]) {
        if (m[k] === true) bad.push(k);
      }
      if (m.selfChance !== undefined && m.selfChance >= 0) bad.push("selfChance");
      if (m.critRatio && m.critRatio > 1) bad.push("critRatio=" + m.critRatio);
      if (bad.length) errors.push("movimiento no puro para P0: " + id + " (" + bad.join(", ") + ")");
    }
  }
  for (const id of profile.abilities) {
    if (id !== "runaway" && !DATA.abilities.has(id)) errors.push("habilidad desconocida en Data: " + id);
    if (!dex.abilities.get(id).exists) errors.push("habilidad desconocida en Dex: " + id);
  }
  for (const id of profile.items) {
    if (!DATA.items.has(id)) errors.push("objeto desconocido en Data: " + id);
    if (!dex.items.get(id).exists) errors.push("objeto desconocido en Dex: " + id);
  }
  for (const id of profile.natures) {
    if (id && !DATA.natures.has(id)) errors.push("naturaleza desconocida en Data: " + id);
  }
  if (errors.length) {
    throw new Error(`Perfil ${key}: pools inválidos:\n  - ` + errors.join("\n  - "));
  }
}

for (const [key, profile] of Object.entries(PROFILES)) validateProfile(key, profile);

// ---------------------------------------------------------------------------
// Generación de equipos
// ---------------------------------------------------------------------------

function pickGender(sp, rng) {
  if (sp.gender === "M" || sp.gender === "F" || sp.gender === "N") return sp.gender;
  const ratio = sp.genderRatio || { M: 0.5, F: 0.5 };
  if (ratio.M >= 1) return "M";
  if (ratio.F >= 1) return "F";
  return rng() / 4294967296 < ratio.M ? "M" : "F";
}

function generateTeam(profile, rng, usedSpecies) {
  const [minSize, maxSize] = profile.teamSizes;
  const size = minSize + pick(rng, maxSize - minSize + 1);
  const team = [];
  for (let i = 0; i < size; i++) {
    const candidates = profile.species.filter((id) => !usedSpecies.has(id));
    if (!candidates.length) throw new Error("pool de especies agotado");
    const speciesId = candidates[pick(rng, candidates.length)];
    usedSpecies.add(speciesId);
    const level = profile.levels[0] + pick(rng, profile.levels[1] - profile.levels[0] + 1);

    let abilityId;
    if (profile.abilities.length === 1) abilityId = profile.abilities[0];
    else if (pick(rng, 100) < profile.inertAbilityPercent) abilityId = "runaway";
    else abilityId = profile.abilities[pick(rng, profile.abilities.length)];

    let itemId = "";
    if (profile.items.length && pick(rng, 100) >= profile.noItemPercent) {
      itemId = profile.items[pick(rng, profile.items.length)];
    }

    let natureId = "";
    if (profile.natures.length > 1 || (profile.natures.length === 1 && profile.natures[0] !== "")) {
      const neutral = pick(rng, 100) < profile.neutralNaturePercent;
      if (!neutral) {
        const poolN = profile.natures.filter((n) => n !== "" && DATA.natures.get(n) && DATA.natures.get(n).plus);
        natureId = poolN[pick(rng, poolN.length)];
      }
    }

    const ev = [0, 0, 0, 0, 0, 0];
    if (profile.evMode === "varied" && pick(rng, 100) < 50) {
      const a = pick(rng, 6);
      let b = pick(rng, 5);
      if (b >= a) b++;
      ev[a] = 252;
      ev[b] = 252;
    }

    const maxMoves = Math.min(4, profile.moves.length);
    const desired = 1 + pick(rng, maxMoves);
    const damaging = profile.moves.filter((id) => DATA.moves.get(id).category !== "Status");
    const chosen = [damaging[pick(rng, damaging.length)]];
    let guard = 0;
    while (chosen.length < desired && guard++ < 100) {
      const cand = profile.moves[pick(rng, profile.moves.length)];
      if (!chosen.includes(cand)) chosen.push(cand);
    }
    for (let k = chosen.length - 1; k > 0; k--) {
      const j = pick(rng, k + 1);
      [chosen[k], chosen[j]] = [chosen[j], chosen[k]];
    }
    const moves4 = [chosen[0] || "", chosen[1] || "", chosen[2] || "", chosen[3] || ""];
    team.push({
      species: speciesId,
      level,
      abilityId,
      itemId,
      natureId,
      moves: moves4,
      iv: [31, 31, 31, 31, 31, 31],
      ev,
    });
  }
  return team;
}

function generateTeams(profile, rng) {
  const used = new Set();
  return { p1: generateTeam(profile, rng, used), p2: generateTeam(profile, rng, used) };
}

function toShowdownSet(mon, rng) {
  const sp = dex.species.get(mon.species);
  const set = {
    species: sp.name,
    level: mon.level,
    ability: dex.abilities.get(mon.abilityId).name,
    moves: mon.moves.filter(Boolean).map((id) => dex.moves.get(id).name),
    ivs: { hp: mon.iv[0], atk: mon.iv[1], def: mon.iv[2], spa: mon.iv[3], spd: mon.iv[4], spe: mon.iv[5] },
    evs: { hp: mon.ev[0], atk: mon.ev[1], def: mon.ev[2], spa: mon.ev[3], spd: mon.ev[4], spe: mon.ev[5] },
    shiny: false,
    gender: pickGender(sp, rng),
  };
  if (mon.itemId) set.item = dex.items.get(mon.itemId).name;
  if (mon.natureId) set.nature = dex.natures.get(mon.natureId).name;
  return set;
}

// ---------------------------------------------------------------------------
// Snapshot canónico Showdown
// ---------------------------------------------------------------------------

const WEATHER_TO_ENGINE = {
  "": "", sunnyday: "sun", raindance: "rain", sandstorm: "sand", snowscape: "snow", snow: "snow", hail: "hail",
};
const TERRAIN_TO_ENGINE = {
  "": "", electricterrain: "electric", grassyterrain: "grassy", psychicterrain: "psychic", mistyterrain: "misty",
};
const SIDE_HAZARDS = ["spikes", "stealthrock", "stickyweb", "toxicspikes"];
const SIDE_SCREENS = ["reflect", "lightscreen", "auroraveil"];
const BOOST_KEYS = ["atk", "def", "spa", "spd", "spe", "accuracy", "evasion"];

function showdownSideSnapshot(side) {
  const sc = side.sideConditions;
  const hazards = {};
  for (const id of SIDE_HAZARDS) {
    const c = sc[id];
    if (!c) hazards[id] = 0;
    else if (id === "spikes" || id === "toxicspikes") hazards[id] = c.layers || 0;
    else hazards[id] = 1;
  }
  const screens = {};
  for (const id of SIDE_SCREENS) screens[id] = sc[id] ? (sc[id].duration || 0) : 0;
  return { hazards, screens };
}

function showdownMonSnapshot(p) {
  const fainted = !!p.fainted;
  const rawStatus = p.status || "";
  // Showdown marca 'fnt' al debilitar en algunos caminos; el estado de un debilitado no es observable.
  const status = fainted || rawStatus === "fnt" ? "" : rawStatus;
  const boosts = BOOST_KEYS.map((k) => (fainted ? 0 : (p.boosts[k] || 0)));
  const rapid = p.volatiles && p.volatiles.confusion;
  const confused = !fainted && !!rapid;
  const sleepTime = !fainted && status === "slp" ? (p.statusState.time || 0) : 0;
  return {
    species: p.species.id,
    hp: p.hp,
    maxhp: p.maxhp,
    status,
    sleepTime,
    boosts,
    fainted,
    item: p.item || "",
    ability: p.ability || "",
    confused,
    confusionTime: confused ? (rapid.time || 0) : 0,
    timesAttacked: p.timesAttacked || 0,
  };
}

function showdownSnapshot(b, order, completedTurns) {
  const weatherId = b.field.weather || "";
  const terrainId = b.field.terrain || "";
  const weather = WEATHER_TO_ENGINE[weatherId];
  const terrain = TERRAIN_TO_ENGINE[terrainId];
  if (weather === undefined) throw new Error("clima Showdown desconocido: " + weatherId);
  if (terrain === undefined) throw new Error("terreno Showdown desconocido: " + terrainId);
  const winner = b.winner === "p1" ? 0 : b.winner === "p2" ? 1 : -1;
  return {
    turn: completedTurns,
    winner,
    weather,
    weatherTurns: weatherId ? (b.field.weatherState.duration || 0) : 0,
    terrain,
    terrainTurns: terrainId ? (b.field.terrainState.duration || 0) : 0,
    active: [order[0].indexOf(b.sides[0].active[0]), order[1].indexOf(b.sides[1].active[0])],
    sides: [showdownSideSnapshot(b.sides[0]), showdownSideSnapshot(b.sides[1])],
    team: [
      order[0].map(showdownMonSnapshot),
      order[1].map(showdownMonSnapshot),
    ],
  };
}

// ---------------------------------------------------------------------------
// Generación/ejecución de un caso en Showdown
// ---------------------------------------------------------------------------

function sideMustSwitch(side) {
  const req = side.activeRequest;
  return !!(req && req.forceSwitch && req.forceSwitch[0]);
}

// Petición de cambio a mitad de turno (Chilly Reception): el activo que debe cambiar sigue vivo.
function isPivotPause(b) {
  if (b.requestState !== "switch") return false;
  for (const side of b.sides) {
    if (sideMustSwitch(side) && side.active[0] && !side.active[0].fainted) return true;
  }
  return false;
}

function playShowdownCase(caseSeed, profile, opts) {
  const teamRng = stream(caseSeed, 0x11);
  const playRng = stream(caseSeed, 0x22);
  const drawRng = stream(caseSeed, 0x33);

  const teams = generateTeams(profile, teamRng);
  const sdTeams = {
    p1: teams.p1.map((m) => toShowdownSet(m, teamRng)),
    p2: teams.p2.map((m) => toShowdownSet(m, teamRng)),
  };
  // PP base del motor por Pokémon/ranura. Showdown usa PP máximos (PP Ups x1,6) y el motor PP base: para
  // que la diferencia de PP Ups no cambie las decisiones (diferencia conocida, ver plan), el driver no
  // elige una ranura cuyo PP base en el motor ya se haya agotado.
  const enginePp = [
    teams.p1.map((m) => m.moves.map((id) => (id ? DATA.moves.get(id).pp : 0))),
    teams.p2.map((m) => m.moves.map((id) => (id ? DATA.moves.get(id).pp : 0))),
  ];

  const b = new Battle({ formatid: "gen9customgame" });
  let phaseCalls = [];
  let floatSeen = false;
  let shuffleSeen = 0;
  b.prng.random = (from, to) => {
    const raw = drawRng() & 0x7fffffff;
    if (from === undefined) {
      floatSeen = true;
      phaseCalls.push([-1, -1, raw]);
      return raw / 4294967296;
    }
    let base;
    let span;
    let value;
    if (to === undefined) {
      base = 0;
      span = from <= 0 ? 1 : from;
      value = from <= 0 ? 0 : raw % from;
    } else if (to <= from) {
      base = from;
      span = 1;
      value = from;
    } else {
      base = from;
      span = to - from;
      value = from + (raw % (to - from));
    }
    phaseCalls.push([base, span, raw]);
    return value;
  };
  const origShuffle = b.prng.shuffle.bind(b.prng);
  b.prng.shuffle = (items, start, end) => {
    shuffleSeen++;
    return origShuffle(items, start, end);
  };

  const fail = (reason, error) => ({ skip: reason, error: String(error || "") });

  try {
    b.setPlayer("p1", { name: "p1", team: Teams.pack(sdTeams.p1) });
    b.setPlayer("p2", { name: "p2", team: Teams.pack(sdTeams.p2) });
    if (b.requestState === "teampreview") {
      if (!b.choose("p1", "team 1")) return fail("showdown_error", "team preview p1 rechazado");
      if (!b.choose("p2", "team 1")) return fail("showdown_error", "team preview p2 rechazado");
    }
  } catch (e) {
    return fail("showdown_error", e && e.stack ? e.stack : e);
  }
  if (floatSeen) return fail("unsupported_float_random");
  if (!profile.allowSpeedTies && shuffleSeen > 0) return fail("speed_tie");
  if (b.requestState !== "move") return fail("showdown_error", "requestState tras inicio: " + b.requestState);

  const order = [[...b.sides[0].pokemon], [...b.sides[1].pokemon]];
  for (const s of [0, 1]) {
    const expected = (s === 0 ? teams.p1 : teams.p2).map((m) => m.species);
    const got = order[s].map((p) => p.species.id);
    if (expected.length !== got.length || expected.some((x, i) => x !== got[i])) {
      return fail("showdown_error", `orden de side.pokemon no coincide con el equipo original: ${got.join(",")} vs ${expected.join(",")}`);
    }
  }

  const startDraws = phaseCalls.slice();
  phaseCalls = [];
  const caseObj = {
    seed: caseSeed,
    teams,
    startDraws,
    expectStart: showdownSnapshot(b, order, 0),
    steps: [],
  };
  const logs = [];
  const maxSteps = opts.maxSteps || profile.maxSteps;
  let completedTurns = 0;
  let truncatedReason = "";

  while (!b.ended && caseObj.steps.length < maxSteps) {
    const state = b.requestState;
    if (state !== "move" && state !== "switch") {
      return fail("showdown_error", "requestState inesperado: " + state);
    }
    const isSwitchReq = state === "switch";
    const wasPivot = isSwitchReq && isPivotPause(b);
    const choices = [];
    const inputs = [];

    if (!isSwitchReq) {
      for (let s = 0; s < 2; s++) {
        const side = b.sides[s];
        const req = side.activeRequest;
        const activeMon = side.active[0];
        if (!req || !req.active || !req.active[0]) return fail("showdown_error", "sin petición de movimiento para el bando " + s);
        const engineIdx = order[s].indexOf(activeMon);
        const engineMon = teams[s === 0 ? "p1" : "p2"][engineIdx];
        const moveSlots = [];
        req.active[0].moves.forEach((m, slot) => {
          if (m && !m.disabled && engineMon.moves[slot] === m.id && enginePp[s][engineIdx][slot] > 0) moveSlots.push(slot);
        });
        const bench = [];
        for (let pos = 1; pos < side.pokemon.length; pos++) {
          if (!side.pokemon[pos].fainted) bench.push({ pos, pk: side.pokemon[pos] });
        }
        let kind;
        let index;
        let input;
        if (bench.length && pick(playRng, 100) < profile.switchProb) {
          const chosen = bench[pick(playRng, bench.length)];
          kind = "switch";
          index = order[s].indexOf(chosen.pk);
          input = "switch " + (chosen.pos + 1);
        } else if (moveSlots.length) {
          const slot = moveSlots[pick(playRng, moveSlots.length)];
          enginePp[s][engineIdx][slot]--;
          kind = "move";
          index = slot;
          input = "move " + (slot + 1);
        } else if (bench.length) {
          const chosen = bench[pick(playRng, bench.length)];
          kind = "switch";
          index = order[s].indexOf(chosen.pk);
          input = "switch " + (chosen.pos + 1);
        } else if (caseObj.steps.length > 0) {
          // Diferencia conocida de PP Ups: el motor ya agotó el PP base de todas sus ranuras mientras
          // Showdown aún tiene PP máximo. El caso se trunca aquí (los pasos jugados siguen siendo válidos).
          truncatedReason = "pp_motor_agotado";
          break;
        } else {
          const reqInfo = (req.active[0].moves || []).map((m, i) => `${i}:${m.id}:${m.disabled ? "off" : "on"}:pp${m.pp}`).join(",");
          return fail("no_valid_choice", `bando ${s} (${engineMon.species}, activo ${engineMon.moves.filter(Boolean).join("/")}, ppMotor=${JSON.stringify(enginePp[s][engineIdx])}, req=[${reqInfo}]) sin movimientos habilitados ni banca`);
        }
        choices.push({ side: s, kind, index });
        inputs.push({ side: s, input });
      }
    } else {
      for (let s = 0; s < 2; s++) {
        const side = b.sides[s];
        if (!sideMustSwitch(side)) continue;
        const bench = [];
        for (let pos = 1; pos < side.pokemon.length; pos++) {
          if (!side.pokemon[pos].fainted) bench.push({ pos, pk: side.pokemon[pos] });
        }
        if (!bench.length) return fail("showdown_error", "cambio forzado sin banca viva en el bando " + s);
        const chosen = bench[pick(playRng, bench.length)];
        choices.push({ side: s, kind: "switch", index: order[s].indexOf(chosen.pk) });
        inputs.push({ side: s, input: "switch " + (chosen.pos + 1) });
      }
      if (!choices.length) return fail("showdown_error", "petición switch sin bandos que cambien");
    }
    if (truncatedReason) break;

    phaseCalls = [];
    floatSeen = false;
    shuffleSeen = 0;
    const logStart = b.log.length;
    for (const { side, input } of inputs) {
      const ok = b.choose(side === 0 ? "p1" : "p2", input);
      if (!ok) {
        const msg = (b.sides[side].choice && b.sides[side].choice.error) || ("choose rechazado: " + input);
        return fail("showdown_error", msg);
      }
    }
    if (floatSeen) return fail("unsupported_float_random");
    if (!profile.allowSpeedTies && shuffleSeen > 0) return fail("speed_tie");

    const pausedForPivot = isPivotPause(b);
    if (isSwitchReq) {
      if (wasPivot) completedTurns++;
    } else if (!pausedForPivot) {
      completedTurns++;
    }

    const logLines = b.log
      .slice(logStart)
      .filter((l) => l.startsWith("|") && !l.startsWith("|t:") && l !== "|")
      .map((l) => l.replace(/\|p[12]a: /g, "|"));
    caseObj.steps.push({
      kind: isSwitchReq ? "switch" : "turn",
      choices,
      draws: phaseCalls.slice(),
      expect: showdownSnapshot(b, order, completedTurns),
    });
    logs.push(logLines.slice(-12));
  }

  if (truncatedReason) caseObj.truncated = truncatedReason;
  return { case: caseObj, logs };
}

// ---------------------------------------------------------------------------
// Generación de la tanda
// ---------------------------------------------------------------------------

const SKIP_KEYS = ["speed_tie", "unsupported_float_random", "showdown_error", "no_valid_choice"];

function generateCases(key, profile, baseSeed, count, singleSeed, opts) {
  const cases = [];
  const logsBySeed = new Map();
  const skipped = Object.fromEntries(SKIP_KEYS.map((k) => [k, 0]));
  const skippedSeeds = [];
  const maxAttempts = singleSeed !== null ? 1 : count * 4 + 200;
  let attempt = 0;
  while (cases.length < count && attempt < maxAttempts) {
    const seed = singleSeed !== null ? singleSeed : baseSeed + attempt;
    attempt++;
    const res = playShowdownCase(seed, profile, opts);
    if (res.skip) {
      skipped[res.skip] = (skipped[res.skip] || 0) + 1;
      skippedSeeds.push({ seed, reason: res.skip, error: res.error || "" });
      if (opts.verbose) console.log(`  [skip] seed ${seed}: ${res.skip}${res.error ? " (" + res.error + ")" : ""}`);
      continue;
    }
    cases.push(res.case);
    logsBySeed.set(seed, res.logs);
  }
  return { cases, logsBySeed, skipped, skippedSeeds, attempts: attempt, exhausted: cases.length < count };
}

// ---------------------------------------------------------------------------
// Runner C++
// ---------------------------------------------------------------------------

function ensureRunner() {
  if (fs.existsSync(RUNNER_EXE)) return;
  console.log("Runner no encontrado; compilando con build_runner.ps1 ...");
  const r = spawnSync("powershell", ["-NoProfile", "-ExecutionPolicy", "Bypass", "-File", BUILD_RUNNER], { encoding: "utf8", stdio: "inherit" });
  if (r.status !== 0 || !fs.existsSync(RUNNER_EXE)) {
    throw new Error("No se pudo compilar el runner (build_runner.ps1 salió con " + r.status + ")");
  }
}

function runCaseSet(profileKey, profile, opts, suffix) {
  fs.mkdirSync(CACHE_DIR, { recursive: true });
  const casesPath = path.join(CACHE_DIR, `random_cases${suffix}.json`);
  const outPath = path.join(CACHE_DIR, `runner_out${suffix}.json`);
  const reportPath = path.join(CACHE_DIR, `random_report${suffix}.json`);

  const t0 = Date.now();
  const gen = generateCases(profileKey, profile, opts.seed, opts.cases, opts.caseSeed, opts);
  const genMs = Date.now() - t0;
  const casesFile = {
    schema: 1,
    profile: profileKey,
    baseSeed: opts.seed,
    showdown: SD_VERSION,
    cases: gen.cases,
  };
  fs.writeFileSync(casesPath, JSON.stringify(casesFile));
  if (opts.verbose) console.log(`  ${gen.cases.length} casos generados en ${genMs} ms (${gen.attempts} intentos)`);

  if (opts.noRun) {
    console.log(`Casos escritos en ${casesPath}; --no-run activo, no se ejecuta el runner.`);
    return null;
  }

  ensureRunner();
  const args = [DATA_DIR, casesPath, outPath];
  if (opts.roundtrip) args.push("--roundtrip");
  const t1 = Date.now();
  const r = spawnSync(RUNNER_EXE, args, { encoding: "utf8", maxBuffer: 64 * 1024 * 1024 });
  const runMs = Date.now() - t1;
  if (r.error) throw r.error;
  if (r.status !== 0 && r.status !== 1) {
    if (r.stdout) process.stdout.write(r.stdout);
    if (r.stderr) process.stderr.write(r.stderr);
    throw new Error("El runner falló con código " + r.status);
  }
  if (r.stderr) process.stderr.write(r.stderr);

  const runnerOut = JSON.parse(fs.readFileSync(outPath, "utf8"));
  const bySeed = new Map(gen.cases.map((c) => [c.seed, c]));
  const failuresDir = path.join(CACHE_DIR, "failures");
  fs.mkdirSync(failuresDir, { recursive: true });

  const report = {
    schema: 1,
    showdown: SD_VERSION,
    profile: profileKey,
    profileName: profile.name,
    baseSeed: opts.seed,
    casesRequested: opts.caseSeed !== null ? 1 : opts.cases,
    casesRun: runnerOut.totals.cases,
    casesPassed: runnerOut.totals.passed,
    casesFailed: runnerOut.totals.failed,
    casesSkipped: gen.skipped,
    skippedSeeds: gen.skippedSeeds,
    generationAttempts: gen.attempts,
    stepsCompared: runnerOut.totals.stepsCompared,
    drawsCompared: runnerOut.totals.drawsCompared,
    casesTruncated: gen.cases.filter((c) => c.truncated).length,
    timingMs: { generation: genMs, runner: runMs },
    roundtrip: runnerOut.roundtripRequested
      ? (runnerOut.roundtripSupported ? "ok" : (runnerOut.roundtripNote || "no disponible"))
      : "no solicitado",
    roundtripChecks: runnerOut.roundtripChecks || 0,
    failures: [],
  };

  for (const rc of runnerOut.cases) {
    if (rc.ok) continue;
    const caseObj = bySeed.get(rc.seed);
    const logs = gen.logsBySeed.get(rc.seed) || [];
    // El informe guarda el primer fallo de cada caso (la divergencia raíz); los fallos
    // posteriores suelen ser cascada. El detalle completo queda en failures/<seed>.json.
    for (const f of rc.failures.slice(0, 1)) {
      const stepLog = f.step >= 0 ? (logs[f.step] || []) : [];
      const hasCallDiff = !!f.firstCallDiff;
      const hasStateDiff = !!(f.stateDiffs && f.stateDiffs.length);
      const detail = {
        seed: rc.seed,
        kind: f.kind,
        step: f.step,
        stepKind: f.stepKind || "",
        choices: f.choices || [],
        firstCallDiff: f.firstCallDiff || null,
        stateDiffs: f.stateDiffs || [],
        leftover: f.leftover || 0,
        pista: hasCallDiff && hasStateDiff ? "consumo_rng+reglas" : (hasCallDiff ? "consumo_rng" : "reglas"),
        extraFailureSteps: rc.failures.length - 1,
        showdownLog: stepLog,
      };
      report.failures.push(detail);
    }
    const failureFile = suffix ? `${profileKey}_${rc.seed}.json` : `${rc.seed}.json`;
    fs.writeFileSync(
      path.join(failuresDir, failureFile),
      JSON.stringify({ seed: rc.seed, profile: profileKey, case: caseObj, result: rc, logs }, null, 1)
    );
  }

  fs.writeFileSync(reportPath, JSON.stringify(report, null, 1));

  const skipStr = Object.entries(report.casesSkipped).map(([k, v]) => `${k}=${v}`).join(", ");
  console.log(
    `[${profileKey.toUpperCase()}] ${report.casesRun} ejecutados / ${report.casesRequested} pedidos: ` +
    `${report.casesPassed} pass, ${report.casesFailed} fail; skips: ${skipStr}; ` +
    `pasos=${report.stepsCompared}, tiradas=${report.drawsCompared} (gen ${genMs} ms, runner ${runMs} ms)`
  );
  if (report.roundtrip !== "no solicitado") console.log(`  roundtrip: ${report.roundtrip} (${report.roundtripChecks} comprobaciones Serialize/Restore)`);
  if (report.casesFailed > 0) {
    const byKind = {};
    for (const f of report.failures) byKind[f.kind] = (byKind[f.kind] || 0) + 1;
    console.log("  fallos por tipo: " + Object.entries(byKind).map(([k, v]) => `${k}=${v}`).join(", "));
    const first = report.failures[0];
    console.log(`  primer fallo: seed ${first.seed} ${first.kind} paso ${first.step} (${first.stepKind})`);
  }
  if (gen.exhausted) console.log(`  AVISO: la tanda se agotó tras ${gen.attempts} intentos (demasiados skips)`);

  return { report, reportPath, runnerStdout: r.stdout || "", exitCode: r.status };
}

// ---------------------------------------------------------------------------
// CLI
// ---------------------------------------------------------------------------

function parseArgs(argv) {
  const opts = {
    profile: "p0",
    cases: 100,
    seed: 20261222,
    caseSeed: null,
    roundtrip: false,
    verbose: false,
    noRun: false,
    maxSteps: null,
  };
  for (let i = 2; i < argv.length; i++) {
    const a = argv[i];
    const next = () => {
      if (i + 1 >= argv.length) throw new Error("Falta valor para " + a);
      return argv[++i];
    };
    if (a === "--profile") opts.profile = next().toLowerCase();
    else if (a === "--cases") opts.cases = Math.max(1, parseInt(next(), 10));
    else if (a === "--seed") opts.seed = parseInt(next(), 10) >>> 0;
    else if (a === "--case") { opts.caseSeed = parseInt(next(), 10) >>> 0; }
    else if (a === "--roundtrip") opts.roundtrip = true;
    else if (a === "--verbose" || a === "-v") opts.verbose = true;
    else if (a === "--no-run") opts.noRun = true;
    else if (a === "--max-steps") opts.maxSteps = Math.max(1, parseInt(next(), 10));
    else if (a === "--help" || a === "-h") { printHelp(); process.exit(0); }
    else throw new Error("Opción desconocida: " + a);
  }
  if (!opts.profile) throw new Error("Perfil vacío");
  return opts;
}

function printHelp() {
  console.log(`Uso: node game/tools/parity/random_battles.cjs [opciones]
  --profile <p0|p1|p2|p3|all>  perfil de contenido (por defecto p0)
  --cases <N>                  número de casos válidos (por defecto 100)
  --seed <S>                   semilla base (por defecto 20261222)
  --case <S>                   ejecuta solo la semilla S (reproducir un fallo)
  --roundtrip                  pasa --roundtrip al runner (Serialize/Restore en cada paso)
  --max-steps <N>              tope de pasos por caso (por defecto el del perfil)
  --no-run                     solo genera random_cases.json
  --verbose                    detalle de generación y skips`);
}

function main() {
  let opts;
  try {
    opts = parseArgs(process.argv);
  } catch (e) {
    console.error(String(e.message || e));
    printHelp();
    process.exit(2);
  }
  const profiles = opts.profile === "all" ? ["p0", "p1", "p2", "p3"] : [opts.profile];
  for (const p of profiles) {
    if (!PROFILES[p]) {
      console.error(`Perfil desconocido: ${p} (válidos: p0, p1, p2, p3, all)`);
      process.exit(2);
    }
  }
  const multi = profiles.length > 1;
  const summaries = [];
  let anyFail = false;
  for (const key of profiles) {
    const suffix = multi ? "_" + key : "";
    let res;
    try {
      res = runCaseSet(key, PROFILES[key], opts, suffix);
    } catch (e) {
      console.error(`[${key}] ERROR: ${e && e.stack ? e.stack : e}`);
      process.exit(2);
    }
    if (!res) continue;
    summaries.push(res.report);
    if (res.exitCode !== 0 || res.report.casesFailed > 0) {
      anyFail = true;
      // Mostrar el diff legible que imprime el runner (ya incluye esperado/actual por caso).
      if (res.runnerStdout) process.stdout.write(res.runnerStdout);
    }
  }
  if (multi && summaries.length) {
    console.log("\nResumen por perfil:");
    for (const r of summaries) {
      const skips = Object.entries(r.casesSkipped).filter(([, v]) => v > 0).map(([k, v]) => `${k}=${v}`).join(",") || "0";
      console.log(`  ${r.profile.toUpperCase()}: run=${r.casesRun}/${r.casesRequested} pass=${r.casesPassed} fail=${r.casesFailed} skips=[${skips}] pasos=${r.stepsCompared} tiradas=${r.drawsCompared}`);
    }
  }
  process.exit(anyFail ? 1 : 0);
}

if (require.main === module) main();

module.exports = { PROFILES, DATA, playShowdownCase, generateCases, showdownSnapshot };
