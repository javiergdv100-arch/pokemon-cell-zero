// Genera los datos v0 de Cell Zero en game/CellZero/Data:
//   - Mecanicas y contenido desde pokemon-showdown@0.11.11 (Dex gen9, MIT)
//   - Nombres oficiales ES desde los CSV de PokeAPI (cacheados en .cache/pokeapi)
// Uso: node game/tools/build_data/build_data.mjs
import fs from "node:fs";
import path from "node:path";
import { execFileSync } from "node:child_process";
import { createRequire } from "node:module";
import { fileURLToPath } from "node:url";

const __dirname = path.dirname(fileURLToPath(import.meta.url));
const CACHE = path.join(__dirname, ".cache");
const SD_DIR = path.join(CACHE, "sd");
const PK_DIR = path.join(CACHE, "pokeapi");
const OUT = path.resolve(__dirname, "..", "..", "CellZero", "Data");
const SD_VERSION = "0.11.11";
const LANG_ES = "7";

const POKEAPI_FILES = [
  "pokemon_species.csv",
  "pokemon_species_names.csv",
  "pokemon_forms.csv",
  "pokemon_form_names.csv",
  "move_names.csv",
  "ability_names.csv",
  "item_names.csv",
  "type_names.csv",
  "nature_names.csv",
];

function ensureShowdown() {
  const pkg = path.join(SD_DIR, "node_modules", "pokemon-showdown", "package.json");
  if (!fs.existsSync(pkg)) {
    fs.mkdirSync(SD_DIR, { recursive: true });
    console.log(`Instalando pokemon-showdown@${SD_VERSION} en .cache/sd ...`);
    execFileSync("npm", ["install", `pokemon-showdown@${SD_VERSION}`, "--no-save", "--ignore-scripts", "--no-audit", "--no-fund"], {
      cwd: SD_DIR,
      stdio: "inherit",
      shell: true,
    });
  }
  const require = createRequire(path.join(SD_DIR, "package.json"));
  return require("pokemon-showdown");
}

async function ensurePokeapi() {
  fs.mkdirSync(PK_DIR, { recursive: true });
  for (const f of POKEAPI_FILES) {
    const p = path.join(PK_DIR, f);
    if (fs.existsSync(p) && fs.statSync(p).size > 0) continue;
    console.log("Descargando PokeAPI", f);
    const res = await fetch("https://raw.githubusercontent.com/PokeAPI/pokeapi/master/data/v2/csv/" + f);
    if (!res.ok) throw new Error(`PokeAPI ${f}: HTTP ${res.status}`);
    fs.writeFileSync(p, Buffer.from(await res.arrayBuffer()));
  }
}

// Parser CSV minimo (comillas dobles, comas y saltos de linea dentro de comillas).
function parseCsv(text) {
  const rows = [];
  let row = [];
  let cur = "";
  let inQ = false;
  for (let i = 0; i < text.length; i++) {
    const c = text[i];
    if (inQ) {
      if (c === '"') {
        if (text[i + 1] === '"') { cur += '"'; i++; } else inQ = false;
      } else cur += c;
    } else if (c === '"') inQ = true;
    else if (c === ",") { row.push(cur); cur = ""; }
    else if (c === "\n") { row.push(cur); rows.push(row); row = []; cur = ""; }
    else if (c !== "\r") cur += c;
  }
  if (cur.length || row.length) { row.push(cur); rows.push(row); }
  return rows;
}

function readCsvObjects(file) {
  const rows = parseCsv(fs.readFileSync(path.join(PK_DIR, file), "utf8"));
  const head = rows[0];
  const out = [];
  for (let i = 1; i < rows.length; i++) {
    if (!rows[i] || rows[i].length < 2) continue;
    const o = {};
    for (let j = 0; j < head.length; j++) o[head[j]] = rows[i][j] ?? "";
    out.push(o);
  }
  return out;
}

const norm = (s) => s.toLowerCase().replace(/[^a-z0-9]/g, "");
const toId = (s) => String(s).toLowerCase().replace(/[^a-z0-9]/g, "");

// PokeAPI pokemon_species.csv (growth_rate_id) -> id de crecimiento del juego.
const GROWTH_RATE_BY_ID = { 1: "slow", 2: "mediumfast", 3: "fast", 4: "mediumslow", 5: "erratic", 6: "fluctuating" };

function loadGrowthRates() {
  const out = new Map(); // num de especie (National Dex) -> growthRate
  for (const r of readCsvObjects("pokemon_species.csv")) {
    const g = GROWTH_RATE_BY_ID[r.growth_rate_id];
    if (!g) throw new Error(`growth_rate_id desconocido: ${r.growth_rate_id} (species ${r.id})`);
    out.set(Number(r.id), g);
  }
  return out;
}

// Base EXP Gen IX fijada en base_exp_gen9.csv (Bulbapedia, lista Gen IX; PokeAPI
// pokemon.csv trae valores antiguos de Gen VII y no se usa para baseExp).
function loadBaseExp() {
  const text = fs.readFileSync(path.join(__dirname, "base_exp_gen9.csv"), "utf8");
  const out = new Map(); // id Showdown -> baseExp
  for (const line of text.split(/\r?\n/).slice(1)) {
    if (!line.trim()) continue;
    const [id, exp] = line.split(",");
    const n = Number(exp);
    if (!id || !Number.isInteger(n) || n <= 0) throw new Error(`base_exp_gen9.csv mal formado: ${line}`);
    out.set(id, n);
  }
  return out;
}

// Movimientos por nivel de un learnset crudo de Showdown: elige la generacion mas alta
// que tenga codigos "NL<n>" para esa especie y devuelve solo los de esa generacion
// (nivel 0 = movimiento de evolucion).
function levelMovesForGen(learnset) {
  let bestGen = -1;
  const parsed = [];
  for (const [mv, codes] of Object.entries(learnset || {})) {
    for (const code of codes) {
      const m = /^(\d+)L(\d+)$/.exec(code);
      if (!m) continue;
      const gen = Number(m[1]);
      parsed.push([gen, mv, Number(m[2])]);
      if (gen > bestGen) bestGen = gen;
    }
  }
  const out = new Map();
  if (bestGen < 0) return out;
  for (const [gen, mv, level] of parsed) {
    if (gen === bestGen) out.set(mv, level);
  }
  return out;
}

function loadPokeapiNames() {
  const names = {
    speciesEs: new Map(), // species_id -> ES
    speciesEn: new Map(),
    formByNorm: new Map(), // identifier sin guiones -> pokemon_form_id
    formEs: new Map(), // pokemon_form_id -> form_name ES
    formEsPokemon: new Map(), // pokemon_form_id -> pokemon_name ES
    moveEs: new Map(), // move_id -> ES
    abilityEs: new Map(), // ability_id -> ES
    itemEs: new Map(), // item_id -> ES
    itemIdByEnName: new Map(), // nombre EN en minusculas -> item_id
    typeEs: new Map(), // type_id -> ES
    typeIdByEnName: new Map(),
    natureEs: new Map(), // nature_id -> ES
    natureIdByEnName: new Map(),
  };

  for (const r of readCsvObjects("pokemon_species_names.csv")) {
    if (r.local_language_id === LANG_ES && r.name) names.speciesEs.set(Number(r.pokemon_species_id), r.name);
    if (r.local_language_id === "9" && r.name) names.speciesEn.set(Number(r.pokemon_species_id), r.name);
  }
  for (const r of readCsvObjects("pokemon_forms.csv")) {
    names.formByNorm.set(norm(r.identifier), Number(r.id));
  }
  for (const r of readCsvObjects("pokemon_form_names.csv")) {
    if (r.local_language_id !== LANG_ES) continue;
    const id = Number(r.pokemon_form_id);
    if (r.form_name) names.formEs.set(id, r.form_name);
    if (r.pokemon_name) names.formEsPokemon.set(id, r.pokemon_name);
  }
  for (const r of readCsvObjects("move_names.csv")) {
    if (r.local_language_id === LANG_ES && r.name) names.moveEs.set(Number(r.move_id), r.name);
  }
  for (const r of readCsvObjects("ability_names.csv")) {
    if (r.local_language_id === LANG_ES && r.name) names.abilityEs.set(Number(r.ability_id), r.name);
  }
  for (const r of readCsvObjects("item_names.csv")) {
    const id = Number(r.item_id);
    if (r.local_language_id === LANG_ES && r.name) names.itemEs.set(id, r.name);
    if (r.local_language_id === "9" && r.name) {
      const k = r.name.toLowerCase();
      if (!names.itemIdByEnName.has(k)) names.itemIdByEnName.set(k, id);
    }
  }
  for (const r of readCsvObjects("type_names.csv")) {
    const id = Number(r.type_id);
    if (r.local_language_id === LANG_ES && r.name) names.typeEs.set(id, r.name);
    if (r.local_language_id === "9" && r.name) names.typeIdByEnName.set(r.name, id);
  }
  for (const r of readCsvObjects("nature_names.csv")) {
    const id = Number(r.nature_id);
    if (r.local_language_id === LANG_ES && r.name) names.natureEs.set(id, r.name);
    if (r.local_language_id === "9" && r.name) names.natureIdByEnName.set(r.name, id);
  }
  return names;
}

// Convierte damageTaken de Showdown (0 normal, 1 debil, 2 resiste, 3 inmune) a multiplicador.
const DMG_MULT = { 0: 1, 1: 2, 2: 0.5, 3: 0 };

function cleanObj(o) {
  return o === undefined || o === null ? undefined : JSON.parse(JSON.stringify(o));
}

function formNameEs(spec, baseEs, names) {
  if (!spec.forme) return baseEs;
  const fid = names.formByNorm.get(norm(spec.id));
  if (fid !== undefined) {
    const full = names.formEsPokemon.get(fid);
    if (full && (full.startsWith(baseEs) || full.includes(baseEs))) return full;
    const fn = names.formEs.get(fid);
    if (fn) {
      if (fn.startsWith(baseEs) || fn.startsWith("Mega-") || fn.startsWith("Mega ")) return fn;
      return `${baseEs} (${fn})`;
    }
  }
  return `${baseEs} (${spec.forme})`;
}

async function main() {
  await ensurePokeapi();
  const { Dex } = ensureShowdown();
  const dex = Dex.mod("gen9");
  const names = loadPokeapiNames();
  const growthRates = loadGrowthRates();
  const baseExpById = loadBaseExp();

  fs.mkdirSync(OUT, { recursive: true });

  // ---- tipos ----
  const allTypes = dex.types.all();
  const typeIdSet = new Set(allTypes.map((t) => t.id));
  const types = allTypes.map((t) => {
    const damageTaken = {};
    for (const [atk, code] of Object.entries(t.damageTaken || {})) {
      const key = atk.toLowerCase();
      if (!typeIdSet.has(key)) continue; // ignora claves de mecanicas (par, brn, prankster, sandstorm...)
      damageTaken[key] = DMG_MULT[code] ?? 1;
    }
    const pid = names.typeIdByEnName.get(t.name);
    return {
      id: t.id,
      nameEn: t.name,
      nameEs: (pid !== undefined && names.typeEs.get(pid)) || t.name,
      damageTaken,
    };
  });

  // ---- especies ----
  const species = [];
  const fallbacks = { speciesBase: 0, speciesForms: 0, moves: 0, abilities: 0, items: 0 };
  for (const s of dex.species.all()) {
    if (s.isNonstandard === "CAP" || s.isNonstandard === "Custom") continue;
    const baseEn = s.baseSpecies || s.name;
    const num = s.num;
    const baseEs = (num > 0 && names.speciesEs.get(num)) || (num > 0 && names.speciesEn.get(num)) || baseEn;
    if (!s.forme && !(num > 0 && names.speciesEs.has(num))) fallbacks.speciesBase++;
    const nameEs = s.forme ? formNameEs(s, baseEs, names) : baseEs;
    if (s.forme && !names.formByNorm.has(norm(s.id))) fallbacks.speciesForms++;
    const growthRate = growthRates.get(num);
    if (!growthRate) throw new Error(`Sin growthRate para ${s.id} (num ${num})`);
    const baseExp = baseExpById.get(s.id);
    if (!baseExp) throw new Error(`Sin baseExp en base_exp_gen9.csv para ${s.id}`);
    const o = {
      id: s.id,
      num,
      nameEn: s.name,
      nameEs,
      types: s.types,
      baseStats: s.baseStats,
      abilities: s.abilities,
      weightkg: s.weightkg,
      weighthg: s.weighthg,
      growthRate,
      baseExp,
      gen: s.gen,
    };
    if (s.forme) o.forme = s.forme;
    if (s.baseSpecies && s.baseSpecies !== s.name) o.baseSpecies = s.baseSpecies;
    if (s.isNonstandard) o.isNonstandard = s.isNonstandard;
    if (s.nfe) o.nfe = true; // puede evolucionar (Eviolite): en Showdown 0.11.11 pokemon.baseSpecies es la propia forma
    // M1k: Mega/Primal/Ultra/G-Max/Tera-formas (ids normalizados)
    o.baseSpeciesId = toId(s.baseSpecies || s.name);
    if (s.isMega) o.isMega = true;
    if (s.isPrimal) o.isPrimal = true;
    if (s.canGigantamax) o.canGigantamax = toId(s.canGigantamax);
    if (s.cannotDynamax) o.cannotDynamax = true;
    if (s.requiredItem) o.requiredItem = toId(s.requiredItem);
    if (s.requiredMove) o.requiredMove = toId(s.requiredMove);
    if (s.changesFrom) o.changesFrom = toId(s.changesFrom);
    if (s.battleOnly) {
      o.battleOnly = (Array.isArray(s.battleOnly) ? s.battleOnly : [s.battleOnly]).map(toId);
    }
    species.push(o);
  }

  // ---- movimientos ----
  // Ojo: dex.moves.all() expande Poder Oculto en 17 variantes que comparten id "hiddenpower";
  // se recorre la tabla cruda para conservar ids unicos (hiddenpower, hiddenpowerbug, ...).
  const moves = [];
  for (const key of Object.keys(dex.data.Moves)) {
    const m = dex.moves.get(key);
    if (!m.exists || m.isNonstandard === "CAP") continue;
    if (!names.moveEs.has(m.num)) fallbacks.moves++;
    const o = {
      id: key,
      num: m.num,
      nameEn: m.name,
      nameEs: names.moveEs.get(m.num) || m.name,
      type: m.type,
      category: m.category,
      basePower: m.basePower,
      accuracy: m.accuracy,
      pp: m.pp,
      priority: m.priority,
      target: m.target,
      ignoreImmunity: m.ignoreImmunity, // bool (true en movimientos de estado salvo Onda Trueno) u objeto {tipo: true}
      critRatio: m.critRatio,
      shortDescEn: m.shortDesc || "",
    };
    for (const k of ["flags", "secondary", "secondaries", "boosts", "status", "volatileStatus", "drain", "recoil", "multihit", "multiaccuracy", "ignoreEvasion", "ignoreDefensive", "zMove", "self", "selfBoost", "heal", "damage", "sideCondition", "weather", "terrain", "selfSwitch", "forceSwitch", "slotCondition", "selfdestruct", "stallingMove", "breaksProtect", "nonGhostTarget", "overrideOffensivePokemon", "overrideOffensiveStat", "overrideDefensivePokemon", "overrideDefensiveStat", "stealsBoosts", "pseudoWeather"]) {
      const v = cleanObj(m[k]);
      if (v !== undefined && v !== "") o[k] = v;
    }
    if (m.sleepUsable) o.sleepUsable = true;
    // Marcadores de callbacks que el motor modela por id (como en la spec M1l §9.1).
    if (m.priorityChargeCallback) o.priorityCharge = true; // Focus Punch, Chilly Reception (+ Beak Blast/Shell Trap sin modelar)
    if (m.beforeMoveCallback) o.beforeMove = true;         // Focus Punch (+ Bide sin modelar)
    if (m.callsMove) o.callsMove = true;                   // Metronome, Sleep Talk... (M1l-c/g)
    // No es un flag estándar de Showdown: Brick Break, Psychic Fangs y Raging Bull rompen pantallas con onTryHit.
    if (typeof m.onTryHit === "function") {
      const src = m.onTryHit.toString();
      if (src.includes('removeSideCondition("reflect")') && src.includes('removeSideCondition("auroraveil")')) o.breaksScreens = true;
    }
    if (m.isZ) o.isZ = true;
    if (m.isMax) o.isMax = true;
    if (m.willCrit !== undefined) o.willCrit = m.willCrit;
    if (m.thawsTarget !== undefined) o.thawsTarget = m.thawsTarget;
    if (m.selfdestruct !== undefined) o.selfdestruct = m.selfdestruct; // "always" (Explosion...) o "ifHit" (Final Gambit...)
    if (m.ohko !== undefined) o.ohko = m.ohko; // true (Fissure/Guillotine/Horn Drill) o "Ice" (Sheer Cold)
    if (m.isNonstandard) o.isNonstandard = m.isNonstandard;
    // M1k: potencia del Max Move (solo movimientos base: no Z ni Max; 594 movimientos)
    if (!m.isZ && !m.isMax && m.maxMove && typeof m.maxMove.basePower === "number") o.maxMovePower = m.maxMove.basePower;
    // Marca de basePowerCallback (necesaria para la excepcion del boost Tera a 60 BP)
    if (typeof m.basePowerCallback === "function") o.basePowerCallback = true;
    moves.push(o);
  }

  // ---- habilidades ----
  const abilities = [];
  for (const a of dex.abilities.all()) {
    if (a.isNonstandard === "CAP") continue;
    if (!names.abilityEs.has(a.num)) fallbacks.abilities++;
    const o = {
      id: a.id,
      num: a.num,
      nameEn: a.name,
      nameEs: names.abilityEs.get(a.num) || a.name,
      rating: a.rating,
      shortDescEn: a.shortDesc || "",
    };
    if (a.isNonstandard) o.isNonstandard = a.isNonstandard;
    abilities.push(o);
  }

  // ---- naturalezas ----
  const natures = dex.natures.all().map((n) => {
    const pid = names.natureIdByEnName.get(n.name);
    return {
      id: n.id,
      nameEn: n.name,
      nameEs: (pid !== undefined && names.natureEs.get(pid)) || n.name,
      plus: n.plus || "",
      minus: n.minus || "",
    };
  });

  // ---- objetos ----
  const items = [];
  for (const it of dex.items.all()) {
    if (it.isNonstandard === "CAP") continue;
    const iid = names.itemIdByEnName.get(it.name.toLowerCase());
    if (iid === undefined) fallbacks.items++;
    const o = {
      id: it.id,
      num: it.num,
      nameEn: it.name,
      nameEs: (iid !== undefined && names.itemEs.get(iid)) || it.name,
      shortDescEn: it.shortDesc || "",
    };
    if (it.megaStone) o.megaStone = cleanObj(it.megaStone);
    if (it.isPrimalOrb) o.isPrimalOrb = true;
    if (Array.isArray(it.itemUser)) o.itemUser = [...it.itemUser];
    if (it.isBerry) o.isBerry = true;
    if (it.isGem) o.isGem = true;
    if (it.boosts) o.boosts = cleanObj(it.boosts);
    if (it.zMove !== undefined) {
      o.zMove = it.zMove;
      if (typeof it.zMove === "string") o.zMoveId = toId(it.zMove);
    }
    if (typeof it.zMoveType === "string") o.zMoveType = it.zMoveType;
    if (typeof it.zMoveFrom === "string") {
      o.zMoveFrom = it.zMoveFrom;
      o.zMoveFromId = toId(it.zMoveFrom);
    }
    if (it.fling) {
      const fl = {};
      if (typeof it.fling.basePower === "number") fl.basePower = it.fling.basePower;
      if (typeof it.fling.status === "string") fl.status = it.fling.status;
      if (typeof it.fling.volatileStatus === "string") fl.volatileStatus = it.fling.volatileStatus;
      if (Object.keys(fl).length) o.fling = fl;
    }
    if (it.naturalGift) o.naturalGift = { basePower: it.naturalGift.basePower, type: it.naturalGift.type };
    if (it.isNonstandard) o.isNonstandard = it.isNonstandard;
    items.push(o);
  }

  // ---- learnsets ----
  // Set completo de movimientos por especie: union de getFullLearnset (propia +
  // preevoluciones + forma base si la forma no tiene learnset propio), todas las
  // generaciones y metodos (L/M/T/E/R/S/V...).
  const learnsets = {};
  let learnCount = 0;
  for (const s of species) {
    const set = new Set();
    for (const { learnset } of dex.species.getFullLearnset(s.id)) {
      for (const mv of Object.keys(learnset)) set.add(mv);
    }
    if (!set.size) continue;
    learnsets[s.id] = [...set].sort();
    learnCount++;
  }

  // ---- learnLevels ----
  // {speciesId: {moveId: level}} con la subida de nivel (nivel 0 = movimiento de
  // evolucion, codigos "NL0"). Para cada especie se usa su propia generacion mas alta
  // con codigos L (Gen 9 si existe; si no, la ultima disponible, p. ej. Gen 8 para
  // especies fuera de SV). Las formas sin codigos L propios (Megas, Rotom-Heat...)
  // heredan de la primera especie de su cadena getFullLearnset con movimientos por nivel.
  const learnLevels = {};
  let learnLevelsCount = 0;
  for (const s of species) {
    let levels = levelMovesForGen(dex.data.Learnsets[s.id] && dex.data.Learnsets[s.id].learnset);
    if (levels.size === 0) {
      for (const { learnset } of dex.species.getFullLearnset(s.id)) {
        const inherited = levelMovesForGen(learnset);
        if (inherited.size > 0) {
          levels = inherited;
          break;
        }
      }
    }
    const o = {};
    for (const mv of [...levels.keys()].sort()) o[mv] = levels.get(mv);
    if (Object.keys(o).length) {
      learnLevels[s.id] = o;
      learnLevelsCount++;
    }
  }

  const meta = {
    showdownVersion: SD_VERSION,
    generatedAt: new Date().toISOString(),
    counts: {
      types: types.length,
      species: species.length,
      moves: moves.length,
      abilities: abilities.length,
      natures: natures.length,
      items: items.length,
      learnsets: learnCount,
      learnLevels: learnLevelsCount,
    },
    sources: {
      showdown: `npm pokemon-showdown@${SD_VERSION} (Dex.mod('gen9'), MIT)`,
      names: "PokeAPI data/v2/csv (es = language id 7; en = 9)",
      growthRate: "PokeAPI data/v2/csv pokemon_species.csv (growth_rate_id)",
      baseExp: "Bulbapedia, List of Pokémon by effort value yield in Generation IX (cacheado en base_exp_gen9.csv)",
    },
    excluded: ["CAP", "Custom"],
    // Elementos sin nombre ES oficial en PokeAPI (caen a EN / composicion base+forma).
    esFallbacks: fallbacks,
  };

  const write = (name, data, pretty) => {
    const p = path.join(OUT, name);
    fs.writeFileSync(p, JSON.stringify(data, null, pretty ? 1 : 0));
    console.log(`${name}: ${(fs.statSync(p).size / 1024).toFixed(0)} KB`);
  };
  write("meta.json", meta, true);
  write("types.json", types, false);
  write("species.json", species, false);
  write("moves.json", moves, false);
  write("abilities.json", abilities, false);
  write("natures.json", natures, true);
  write("items.json", items, false);
  write("learnsets.json", learnsets, false);
  write("learnLevels.json", learnLevels, false);
  console.log("Datos generados en", OUT);
}

main().catch((e) => { console.error(e); process.exit(1); });
