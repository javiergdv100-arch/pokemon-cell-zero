// Valida los datos v0 generados en game/CellZero/Data (salida != 0 si algo falla).
// Uso: node game/tools/build_data/check_data.mjs
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const __dirname = path.dirname(fileURLToPath(import.meta.url));
const DATA = path.resolve(__dirname, "..", "..", "CellZero", "Data");

const failures = [];
const ok = (cond, msg) => { if (!cond) failures.push(msg); };
const load = (name) => JSON.parse(fs.readFileSync(path.join(DATA, name), "utf8"));

const files = ["meta.json", "types.json", "species.json", "moves.json", "abilities.json", "natures.json", "items.json", "learnsets.json", "learnLevels.json"];
for (const f of files) ok(fs.existsSync(path.join(DATA, f)), `falta ${f}`);
if (failures.length) { console.error("FALLOS:\n- " + failures.join("\n- ")); process.exit(1); }

const meta = load("meta.json");
const types = load("types.json");
const species = load("species.json");
const moves = load("moves.json");
const abilities = load("abilities.json");
const natures = load("natures.json");
const items = load("items.json");
const learnsets = load("learnsets.json");
const learnLevels = load("learnLevels.json");

// --- tipos ---
ok(types.length === 19, `types: se esperaban 19, hay ${types.length}`);
const T = Object.fromEntries(types.map((t) => [t.id, t]));
ok(T.fire?.nameEs === "Fuego", `Fire ES = ${T.fire?.nameEs}`);
ok(T.water?.nameEs === "Agua", `Water ES = ${T.water?.nameEs}`);
ok(T.stellar?.nameEs === "Astral", `Stellar ES = ${T.stellar?.nameEs}`);
ok(T.water?.damageTaken?.electric === 2, `water<-electric = ${T.water?.damageTaken?.electric}`);
ok(T.water?.damageTaken?.fire === 0.5, `water<-fire = ${T.water?.damageTaken?.fire}`);
ok(T.normal?.damageTaken?.ghost === 0, `normal<-ghost = ${T.normal?.damageTaken?.ghost}`);
ok(T.fire?.damageTaken?.water === 2, `fire<-water = ${T.fire?.damageTaken?.water}`);
for (const t of types) {
  const keys = Object.keys(t.damageTaken || {});
  const bad = keys.filter((k) => !(k in T));
  ok(bad.length === 0, `${t.id}.damageTaken tiene claves que no son tipos: ${bad.join(",")}`);
  ok(keys.length === 19, `${t.id}.damageTaken tiene ${keys.length} claves (se esperaban 19 tipos)`);
}
const dupCount = (arr) => arr.length - new Set(arr).size;

// --- especies ---
ok(species.length >= 1400, `species: se esperaban >=1400, hay ${species.length}`);
const S = Object.fromEntries(species.map((s) => [s.id, s]));
const pika = S.pikachu;
ok(!!pika, "falta pikachu");
if (pika) {
  ok(pika.num === 25, `pikachu num = ${pika.num}`);
  ok(pika.nameEn === "Pikachu" && pika.nameEs === "Pikachu", `pikachu nombre = ${pika.nameEn}/${pika.nameEs}`);
  ok(JSON.stringify(pika.types) === JSON.stringify(["Electric"]), `pikachu types = ${JSON.stringify(pika.types)}`);
  const bs = pika.baseStats || {};
  ok(bs.hp === 35 && bs.atk === 55 && bs.def === 40 && bs.spa === 50 && bs.spd === 50 && bs.spe === 90, `pikachu stats = ${JSON.stringify(bs)}`);
  ok(pika.abilities?.["0"] === "Static" && pika.abilities?.H === "Lightning Rod", `pikachu abilities = ${JSON.stringify(pika.abilities)}`);
  ok(pika.weighthg === 60 && pika.weightkg === 6, `pikachu weighthg/kg = ${pika.weighthg}/${pika.weightkg}`);
  ok(S.snorlax?.weighthg === 4600 && S.mew?.weighthg === 40, `snorlax/mew weighthg = ${S.snorlax?.weighthg}/${S.mew?.weighthg}`);
}
// nfe (Eviolite): species que pueden evolucionar
ok(S.pikachu?.nfe === true && S.chansey?.nfe === true && S.gastly?.nfe === true, `nfe pikachu/chansey/gastly = ${S.pikachu?.nfe}/${S.chansey?.nfe}/${S.gastly?.nfe}`);
ok(S.pikachualola?.nfe === undefined && S.pikachucosplay?.nfe === undefined, `nfe formas de Pikachu (no propias) = ${S.pikachualola?.nfe}/${S.pikachucosplay?.nfe}`);
ok(S.charizard?.nfe === undefined && S.gengar?.nfe === undefined && S.mew?.nfe === undefined, `nfe charizard/gengar/mew = ${S.charizard?.nfe}/${S.gengar?.nfe}/${S.mew?.nfe}`);
ok(species.filter((s) => s.nfe === true).length === 489, `species nfe = ${species.filter((s) => s.nfe === true).length} (se esperaban 489)`);
const cm = S.charizardmegax;
ok(!!cm, "falta charizardmegax");
if (cm) ok(typeof cm.nameEs === "string" && cm.nameEs.length > 0 && /Charizard/.test(cm.nameEs), `charizardmegax nameEs = ${cm.nameEs}`);
ok(!species.some((s) => s.isNonstandard === "CAP" || s.isNonstandard === "Custom"), "hay especies CAP/Custom que se deben excluir");
ok(species.every((s) => s.nameEn && s.nameEs), "hay especies sin nameEn/nameEs");
ok(dupCount(species.map((s) => s.id)) === 0, `species: hay ${dupCount(species.map((s) => s.id))} ids duplicados`);
// M1n: crecimiento y experiencia base (Gen IX)
const growthRates = new Set(["fast", "mediumfast", "mediumslow", "slow", "erratic", "fluctuating"]);
ok(species.every((s) => growthRates.has(s.growthRate)), "hay especies con growthRate invalido o ausente");
ok(species.every((s) => Number.isInteger(s.baseExp) && s.baseExp > 0), "hay especies con baseExp invalido o ausente");
ok(S.bulbasaur?.growthRate === "mediumslow" && S.bulbasaur?.baseExp === 64, `bulbasaur growth/baseExp = ${S.bulbasaur?.growthRate}/${S.bulbasaur?.baseExp}`);
ok(S.charmander?.growthRate === "mediumslow" && S.charmander?.baseExp === 62, `charmander growth/baseExp = ${S.charmander?.growthRate}/${S.charmander?.baseExp}`);
ok(S.charizard?.growthRate === "mediumslow" && S.charizard?.baseExp === 267, `charizard growth/baseExp = ${S.charizard?.growthRate}/${S.charizard?.baseExp}`);
ok(S.venusaur?.growthRate === "mediumslow" && S.venusaur?.baseExp === 263, `venusaur growth/baseExp = ${S.venusaur?.growthRate}/${S.venusaur?.baseExp}`);
ok(S.pikachu?.growthRate === "mediumfast" && S.pikachu?.baseExp === 112, `pikachu growth/baseExp = ${S.pikachu?.growthRate}/${S.pikachu?.baseExp}`);
ok(S.blissey?.growthRate === "fast" && S.blissey?.baseExp === 635, `blissey growth/baseExp = ${S.blissey?.growthRate}/${S.blissey?.baseExp}`);
ok(S.snorlax?.growthRate === "slow" && S.snorlax?.baseExp === 189, `snorlax growth/baseExp = ${S.snorlax?.growthRate}/${S.snorlax?.baseExp}`);
ok(S.mewtwo?.growthRate === "slow" && S.mewtwo?.baseExp === 340, `mewtwo growth/baseExp = ${S.mewtwo?.growthRate}/${S.mewtwo?.baseExp}`);
ok(S.mew?.growthRate === "mediumslow" && S.mew?.baseExp === 300, `mew growth/baseExp = ${S.mew?.growthRate}/${S.mew?.baseExp}`);
ok(S.magikarp?.growthRate === "slow" && S.magikarp?.baseExp === 40, `magikarp growth/baseExp = ${S.magikarp?.growthRate}/${S.magikarp?.baseExp}`);
ok(S.sprigatito?.growthRate === "mediumslow" && S.sprigatito?.baseExp === 62, `sprigatito growth/baseExp = ${S.sprigatito?.growthRate}/${S.sprigatito?.baseExp}`);
ok(S.charizardmegax?.baseExp === 317 && S.venusaurmega?.baseExp === 313, `megas baseExp = ${S.charizardmegax?.baseExp}/${S.venusaurmega?.baseExp}`);
ok(S.charizardgmax?.baseExp === 267 && S.clefablemega?.baseExp === 242, `formas heredadas baseExp = ${S.charizardgmax?.baseExp}/${S.clefablemega?.baseExp}`);
ok(S.pikachupartner?.baseExp === 151 && S.pikachustarter?.baseExp === 86 && S.eeveestarter?.baseExp === 87, `partner/starter baseExp = ${S.pikachupartner?.baseExp}/${S.pikachustarter?.baseExp}/${S.eeveestarter?.baseExp}`);
const grCounts = {};
for (const s of species) grCounts[s.growthRate] = (grCounts[s.growthRate] || 0) + 1;
ok(grCounts.fast === 76 && grCounts.mediumfast === 572 && grCounts.mediumslow === 330 && grCounts.slow === 389 && grCounts.erratic === 35 && grCounts.fluctuating === 14, `growthRate counts = ${JSON.stringify(grCounts)}`);

// --- movimientos ---
ok(moves.length >= 900, `moves: se esperaban >=900, hay ${moves.length}`);
const M = Object.fromEntries(moves.map((m) => [m.id, m]));
const scr = M.scratch;
ok(!!scr, "falta scratch");
if (scr) {
  ok(scr.num === 10 && scr.type === "Normal" && scr.category === "Physical" && scr.basePower === 40 && scr.pp === 35 && scr.accuracy === 100, `scratch datos = ${JSON.stringify({n: scr.num, t: scr.type, c: scr.category, b: scr.basePower, pp: scr.pp, a: scr.accuracy})}`);
  ok(scr.nameEs === "Arañazo", `scratch nameEs = ${scr.nameEs}`);
}
ok(!!M.terablast, "falta terablast");
ok(M.scratch?.target === "normal", `scratch target = ${M.scratch?.target}`);
ok(M.swordsdance?.target === "self", `swordsdance target = ${M.swordsdance?.target}`);
ok(/^(allAdjacent|normal)/.test(M.growl?.target || ""), `growl target = ${M.growl?.target}`);
ok(moves.every((m) => typeof m.target === "string" && m.target.length > 0), "hay movimientos sin target");
ok(moves.every((m) => typeof m.ignoreImmunity === "boolean" || (m.ignoreImmunity && typeof m.ignoreImmunity === "object")), "falta ignoreImmunity en algun movimiento");
ok(M.thunderwave?.ignoreImmunity === false, `thunderwave ignoreImmunity = ${M.thunderwave?.ignoreImmunity}`);
ok(M.growl?.ignoreImmunity === true, `growl ignoreImmunity = ${M.growl?.ignoreImmunity}`);
ok(M.tackle?.ignoreImmunity === false, `tackle ignoreImmunity = ${M.tackle?.ignoreImmunity}`);
ok(M.thousandarrows?.ignoreImmunity?.Ground === true, `thousandarrows ignoreImmunity = ${JSON.stringify(M.thousandarrows?.ignoreImmunity)}`);
ok(M.howl?.target === "allies", `howl target = ${M.howl?.target}`);
ok(M.coaching?.target === "adjacentAlly", `coaching target = ${M.coaching?.target}`);
ok(M.tackle?.critRatio === 1, `tackle critRatio = ${M.tackle?.critRatio}`);
ok(M.stoneedge?.critRatio === 2, `stoneedge critRatio = ${M.stoneedge?.critRatio}`);
ok(M.frostbreath?.willCrit === true, `frostbreath willCrit = ${M.frostbreath?.willCrit}`);
ok(M.tackle?.willCrit === undefined, `tackle willCrit deberia estar ausente, es ${M.tackle?.willCrit}`);
ok(moves.every((m) => typeof m.critRatio === "number"), "hay movimientos sin critRatio numerico");
ok(M.gigadrain?.drain?.[0] === 1 && M.gigadrain?.drain?.[1] === 2, `gigadrain drain = ${JSON.stringify(M.gigadrain?.drain)}`);
ok(M.recover?.heal?.[0] === 1 && M.recover?.heal?.[1] === 2, `recover heal = ${JSON.stringify(M.recover?.heal)}`);
ok(M.closecombat?.self?.boosts?.def === -1 && M.closecombat?.self?.boosts?.spd === -1, `closecombat self = ${JSON.stringify(M.closecombat?.self)}`);
ok(M.overheat?.self?.boosts?.spa === -2, `overheat self = ${JSON.stringify(M.overheat?.self)}`);
ok(M.flamecharge?.secondary?.self?.boosts?.spe === 1, `flamecharge secondary.self = ${JSON.stringify(M.flamecharge?.secondary)}`);
ok(M.psychic?.secondary?.boosts?.spd === -1 && M.psychic?.secondary?.chance === 10, `psychic secondary = ${JSON.stringify(M.psychic?.secondary)}`);
ok(M.airslash?.secondary?.volatileStatus === "flinch" && M.airslash?.secondary?.chance === 30, `airslash secondary = ${JSON.stringify(M.airslash?.secondary)}`);
ok(M.confuseray?.volatileStatus === "confusion", `confuseray volatileStatus = ${M.confuseray?.volatileStatus}`);
ok(M.swagger?.volatileStatus === "confusion" && M.swagger?.boosts?.atk === 2, `swagger = ${JSON.stringify({ v: M.swagger?.volatileStatus, b: M.swagger?.boosts })}`);
ok(M.spore?.status === "slp", `spore status = ${M.spore?.status}`);
ok(M.seismictoss?.damage === "level", `seismictoss damage = ${M.seismictoss?.damage}`);
ok(M.dragonrage?.damage === 40, `dragonrage damage = ${M.dragonrage?.damage}`);
ok(M.scald?.flags?.defrost === 1, `scald flags = ${JSON.stringify(M.scald?.flags)}`);
ok(M.scald?.thawsTarget === true, `scald thawsTarget = ${M.scald?.thawsTarget}`);
ok(M.flamethrower?.thawsTarget === undefined, `flamethrower thawsTarget = ${M.flamethrower?.thawsTarget}`);
ok(M.diamondstorm?.self?.chance === 50 && M.diamondstorm?.self?.boosts?.def === 2, `diamondstorm self = ${JSON.stringify(M.diamondstorm?.self)}`);
ok(M.diamondstorm?.secondary && Object.keys(M.diamondstorm.secondary).length === 0, `diamondstorm secondary = ${JSON.stringify(M.diamondstorm?.secondary)}`);
ok(M.closecombat?.self?.chance === undefined, `closecombat self.chance = ${M.closecombat?.self?.chance}`);
ok(JSON.stringify(M.bulletseed?.multihit) === "[2,5]", `bulletseed multihit = ${JSON.stringify(M.bulletseed?.multihit)}`);
ok(M.doublekick?.multihit === 2, `doublekick multihit = ${JSON.stringify(M.doublekick?.multihit)}`);
ok(M.tackle?.multihit === undefined, `tackle multihit = ${JSON.stringify(M.tackle?.multihit)}`);
ok(Array.isArray(M.firefang?.secondaries) && M.firefang.secondaries.length === 2 && M.firefang.secondaries[0].chance === 10 && M.firefang.secondaries[0].status === "brn" && M.firefang.secondaries[1].volatileStatus === "flinch", `firefang secondaries = ${JSON.stringify(M.firefang?.secondaries)}`);
ok(Array.isArray(M.triplearrows?.secondaries) && M.triplearrows.secondaries.length === 2 && M.triplearrows.secondaries[0].boosts?.def === -1 && M.triplearrows.secondaries[0].chance === 50 && M.triplearrows.secondaries[1].chance === 30, `triplearrows secondaries = ${JSON.stringify(M.triplearrows?.secondaries)}`);
ok(M.psychic?.secondaries?.[0]?.chance === 10 && M.psychic?.secondaries?.[0]?.boosts?.spd === -1, `psychic secondaries = ${JSON.stringify(M.psychic?.secondaries)}`);
ok(M.scaleshot?.selfBoost?.boosts?.def === -1 && M.scaleshot?.selfBoost?.boosts?.spe === 1, `scaleshot selfBoost = ${JSON.stringify(M.scaleshot?.selfBoost)}`);
ok(M.clangingscales?.selfBoost?.boosts?.def === -1, `clangingscales selfBoost = ${JSON.stringify(M.clangingscales?.selfBoost)}`);
ok(M.lowkick?.basePower === 0 && M.eruption?.basePower === 150 && M.storedpower?.basePower === 20, `bp variables = ${JSON.stringify({ lk: M.lowkick?.basePower, er: M.eruption?.basePower, sp: M.storedpower?.basePower })}`);
ok(M.populationbomb?.multiaccuracy === true && M.triplekick?.multiaccuracy === true && M.tripleaxel?.multiaccuracy === true, `multiaccuracy = ${JSON.stringify({ p: M.populationbomb?.multiaccuracy, k: M.triplekick?.multiaccuracy, a: M.tripleaxel?.multiaccuracy })}`);
ok(M.tackle?.multiaccuracy === undefined, `tackle multiaccuracy = ${JSON.stringify(M.tackle?.multiaccuracy)}`);
ok(M.triplekick?.multihit === 3 && M.tripleaxel?.multihit === 3 && M.populationbomb?.multihit === 10, `multiaccuracy multihit = ${JSON.stringify({ k: M.triplekick?.multihit, a: M.tripleaxel?.multihit, p: M.populationbomb?.multihit })}`);
const ignoreEva = moves.filter((m) => m.ignoreEvasion === true).map((m) => m.id).sort();
ok(JSON.stringify(ignoreEva) === JSON.stringify(["chipaway", "darkestlariat", "nihillight", "sacredsword"]), `ignoreEvasion = ${JSON.stringify(ignoreEva)}`);
ok(M.sacredsword?.ignoreEvasion === true && M.tackle?.ignoreEvasion === undefined, `sacredsword ignoreEvasion = ${JSON.stringify(M.sacredsword?.ignoreEvasion)}`);
const ignoreDef = moves.filter((m) => m.ignoreDefensive === true).map((m) => m.id).sort();
ok(JSON.stringify(ignoreDef) === JSON.stringify(["chipaway", "darkestlariat", "nihillight", "sacredsword"]), `ignoreDefensive = ${JSON.stringify(ignoreDef)}`);
ok(M.sacredsword?.ignoreDefensive === true && M.tackle?.ignoreDefensive !== true, `sacredsword ignoreDefensive = ${JSON.stringify(M.sacredsword?.ignoreDefensive)}`);
// M1g2: flags de movimiento usados por habilidades L1 (se exportan ya en moves.json desde flags de Showdown)
const flagIds = (f) => moves.filter((m) => m.flags && m.flags[f]).map((m) => m.id).sort();
ok(flagIds("bullet").length === 26, `moves flags.bullet = ${flagIds("bullet").length} (se esperaban 26)`);
ok(flagIds("sound").length === 33, `moves flags.sound = ${flagIds("sound").length} (se esperaban 33)`);
ok(flagIds("punch").length === 24, `moves flags.punch = ${flagIds("punch").length} (se esperaban 24)`);
ok(flagIds("bite").length === 10, `moves flags.bite = ${flagIds("bite").length} (se esperaban 10)`);
ok(flagIds("pulse").length === 7, `moves flags.pulse = ${flagIds("pulse").length} (se esperaban 7)`);
ok(flagIds("slicing").length === 26, `moves flags.slicing = ${flagIds("slicing").length} (se esperaban 26)`);
ok(flagIds("powder").length === 8, `moves flags.powder = ${flagIds("powder").length} (se esperaban 8)`);
ok(flagIds("wind").length === 17, `moves flags.wind = ${flagIds("wind").length} (se esperaban 17)`);
ok(flagIds("heal").length === 36, `moves flags.heal = ${flagIds("heal").length} (se esperaban 36)`);
ok(M.gigadrain?.flags?.heal === 1 && M.recover?.flags?.heal === 1 && M.gust?.flags?.wind === 1 && M.blizzard?.flags?.wind === 1, "flags heals/wind mal en movimientos de referencia");
ok(JSON.stringify(flagIds("pulse")) === JSON.stringify(["aurasphere", "darkpulse", "dragonpulse", "healpulse", "originpulse", "terrainpulse", "waterpulse"]), `flags.pulse = ${JSON.stringify(flagIds("pulse"))}`);
ok(M.bulletseed?.flags?.bullet === 1 && M.spore?.flags?.powder === 1 && M.drainpunch?.flags?.punch === 1 && M.crunch?.flags?.bite === 1 && M.xscissor?.flags?.slicing === 1 && M.hypervoice?.flags?.sound === 1, "flags L1 mal en movimientos de referencia");
ok(M.tackle?.flags?.bullet === undefined && M.tackle?.flags?.sound === undefined && M.tackle?.flags?.powder === undefined, "tackle no deberia tener flags L1");
// M1i: clima y trampas de entrada (sideCondition / weather)
const sideConds = moves.filter((m) => m.sideCondition !== undefined).map((m) => `${m.id}:${m.sideCondition}`).sort();
ok(JSON.stringify(sideConds) === JSON.stringify(["auroraveil:auroraveil", "craftyshield:craftyshield", "lightscreen:lightscreen", "luckychant:luckychant", "matblock:matblock", "mist:mist", "quickguard:quickguard", "reflect:reflect", "safeguard:safeguard", "spikes:spikes", "stealthrock:stealthrock", "stickyweb:stickyweb", "tailwind:tailwind", "toxicspikes:toxicspikes", "wideguard:wideguard"]), `sideCondition = ${JSON.stringify(sideConds)}`);
const weatherMoves = moves.filter((m) => m.weather !== undefined).map((m) => `${m.id}:${m.weather}`).sort();
ok(JSON.stringify(weatherMoves) === JSON.stringify(["chillyreception:snowscape", "hail:hail", "raindance:RainDance", "sandstorm:Sandstorm", "snowscape:snowscape", "sunnyday:sunnyday"]), `weather moves = ${JSON.stringify(weatherMoves)}`);
// M1j: terreno, autoconmutacion y rotura de pantallas
const terrainMoves = moves.filter((m) => m.terrain !== undefined).map((m) => `${m.id}:${m.terrain}`).sort();
ok(JSON.stringify(terrainMoves) === JSON.stringify(["electricterrain:electricterrain", "grassyterrain:grassyterrain", "mistyterrain:mistyterrain", "psychicterrain:psychicterrain"]), `terrain moves = ${JSON.stringify(terrainMoves)}`);
const selfSwitchMoves = moves.filter((m) => m.selfSwitch).map((m) => m.id).sort();
ok(JSON.stringify(selfSwitchMoves) === JSON.stringify(["batonpass", "chillyreception", "flipturn", "partingshot", "revivalblessing", "shedtail", "teleport", "uturn", "voltswitch"]), `selfSwitch = ${JSON.stringify(selfSwitchMoves)}`);
// M1l-e: phazing, pivotes (modos), priorityCharge, beforeMove, callsMove, slotCondition y flags.protect.
const forceSwitchMoves = moves.filter((m) => m.forceSwitch === true).map((m) => m.id).sort();
ok(JSON.stringify(forceSwitchMoves) === JSON.stringify(["circlethrow", "dragontail", "roar", "whirlwind"]), `forceSwitch = ${JSON.stringify(forceSwitchMoves)}`);
ok(M.batonpass?.selfSwitch === "copyvolatile" && M.shedtail?.selfSwitch === "shedtail", `selfSwitch modos = ${JSON.stringify({ b: M.batonpass?.selfSwitch, s: M.shedtail?.selfSwitch })}`);
ok(M.uturn?.selfSwitch === true && M.voltswitch?.selfSwitch === true && M.flipturn?.selfSwitch === true && M.partingshot?.selfSwitch === true && M.teleport?.selfSwitch === true && M.revivalblessing?.selfSwitch === true, "selfSwitch true mal en pivotes");
const priorityChargeMoves = moves.filter((m) => m.priorityCharge === true).map((m) => m.id).sort();
ok(JSON.stringify(priorityChargeMoves) === JSON.stringify(["beakblast", "chillyreception", "focuspunch", "shelltrap"]), `priorityCharge = ${JSON.stringify(priorityChargeMoves)}`);
const beforeMoveMoves = moves.filter((m) => m.beforeMove === true).map((m) => m.id).sort();
ok(JSON.stringify(beforeMoveMoves) === JSON.stringify(["bide", "focuspunch"]), `beforeMove = ${JSON.stringify(beforeMoveMoves)}`);
const callsMoveMoves = moves.filter((m) => m.callsMove === true).map((m) => m.id).sort();
ok(JSON.stringify(callsMoveMoves) === JSON.stringify(["assist", "copycat", "mefirst", "metronome", "mirrormove", "naturepower", "sleeptalk"]), `callsMove = ${JSON.stringify(callsMoveMoves)}`);
const slotCondMoves = moves.filter((m) => m.slotCondition !== undefined).map((m) => `${m.id}:${String(m.slotCondition).toLowerCase()}`).sort();
ok(JSON.stringify(slotCondMoves) === JSON.stringify(["healingwish:healingwish", "lunardance:lunardance", "revivalblessing:revivalblessing", "wish:wish"]), `slotCondition = ${JSON.stringify(slotCondMoves)}`);
ok(M.roar?.flags?.protect === undefined && M.whirlwind?.flags?.protect === undefined, "roar/whirlwind no deben tener flags.protect");
ok(M.tackle?.flags?.protect === 1 && M.partingshot?.flags?.protect === 1 && M.uturn?.flags?.protect === 1 && M.focuspunch?.flags?.protect === 1 && M.dragontail?.flags?.protect === 1, "flags.protect mal en movimientos con protect");
ok(moves.filter((m) => m.flags?.protect).length === 686, `moves con flags.protect = ${moves.filter((m) => m.flags?.protect).length} (se esperaban 686)`);
ok(JSON.stringify(forceSwitchMoves.map((id) => M[id].priority)) === JSON.stringify([-6, -6, -6, -6]), "prioridad de phazing debe ser -6");
ok(M.focuspunch?.priority === -3 && M.fakeout?.priority === 3 && M.firstimpression?.priority === 2 && M.suckerpunch?.priority === 1 && M.upperhand?.priority === 3 && M.thunderclap?.priority === 1 && M.teleport?.priority === -6, "prioridades M1l-e mal");
ok(M.fakeout?.secondaries?.[0]?.volatileStatus === "flinch" && M.upperhand?.secondaries?.[0]?.volatileStatus === "flinch", "flinch 100% de Fake Out/Upper Hand mal");
const breakScreens = moves.filter((m) => m.breaksScreens === true).map((m) => m.id).sort();
ok(JSON.stringify(breakScreens) === JSON.stringify(["brickbreak", "psychicfangs", "ragingbull"]), `breaksScreens = ${JSON.stringify(breakScreens)}`);
ok(M.chillyreception?.weather === "snowscape" && M.chillyreception?.selfSwitch === true, `chillyreception = ${JSON.stringify({ w: M.chillyreception?.weather, s: M.chillyreception?.selfSwitch })}`);
ok(M.defog?.target === "normal" && M.defog?.accuracy === true, `defog = ${JSON.stringify({ t: M.defog?.target, a: M.defog?.accuracy })}`);
ok(M.rapidspin?.basePower === 50 && M.rapidspin?.secondaries?.[0]?.self?.boosts?.spe === 1, `rapidspin = ${JSON.stringify({ b: M.rapidspin?.basePower, s: M.rapidspin?.secondaries })}`);
ok(M.thunder?.accuracy === 70 && M.hurricane?.accuracy === 70 && M.blizzard?.accuracy === 70, `thunder/hurricane/blizzard acc = ${JSON.stringify({ t: M.thunder?.accuracy, h: M.hurricane?.accuracy, b: M.blizzard?.accuracy })}`);
// M1l-c: dormir/curacion (sleepUsable, slotCondition, selfdestruct, flags nosleeptalk/charge)
const sleepUsableMoves = moves.filter((m) => m.sleepUsable).map((m) => m.id).sort();
ok(JSON.stringify(sleepUsableMoves) === JSON.stringify(["sleeptalk", "snore"]), `sleepUsable = ${JSON.stringify(sleepUsableMoves)}`);
const slotConds = moves.filter((m) => m.slotCondition !== undefined).map((m) => `${m.id}:${m.slotCondition}`).sort();
ok(JSON.stringify(slotConds) === JSON.stringify(["healingwish:healingwish", "lunardance:lunardance", "revivalblessing:revivalblessing", "wish:Wish"]), `slotCondition = ${JSON.stringify(slotConds)}`);
const selfdestructMoves = moves.filter((m) => m.selfdestruct !== undefined).map((m) => `${m.id}:${m.selfdestruct}`).sort();
ok(JSON.stringify(selfdestructMoves) === JSON.stringify(["explosion:always", "finalgambit:ifHit", "healingwish:ifHit", "lunardance:ifHit", "memento:ifHit", "mistyexplosion:always", "selfdestruct:always"]), `selfdestruct = ${JSON.stringify(selfdestructMoves)}`);
ok(M.sleeptalk?.flags?.nosleeptalk === 1 && M.metronome?.flags?.nosleeptalk === 1 && M.focuspunch?.flags?.nosleeptalk === 1, "flags.nosleeptalk mal en sleeptalk/metronome/focuspunch");
ok(M.solarbeam?.flags?.charge === 1 && M.fly?.flags?.charge === 1 && M.dig?.flags?.charge === 1 && M.tackle?.flags?.charge === undefined, "flags.charge mal en solarbeam/fly/dig/tackle");
ok(M.snore?.flags?.sound === 1 && M.snore?.flags?.bypasssub === 1 && M.healbell?.flags?.sound === 1 && M.aromatherapy?.flags?.sound === undefined, "flags sound/bypasssub de snore/healbell/aromatherapy");
ok(M.rest?.accuracy === true && M.painsplit?.accuracy === true && M.bellydrum?.accuracy === true && M.haze?.accuracy === true && M.clearsmog?.accuracy === true && M.healbell?.accuracy === true && M.aromatherapy?.accuracy === true && M.wish?.accuracy === true && M.healingwish?.accuracy === true && M.lunardance?.accuracy === true, "accuracy true mal en movimientos M1l-c");
ok(M.rest?.target === "self" && M.painsplit?.target === "normal" && M.haze?.target === "all" && M.healbell?.target === "allyTeam" && M.aromatherapy?.target === "allyTeam" && M.dreameater?.drain?.[0] === 1 && M.dreameater?.drain?.[1] === 2, "target/drain mal en movimientos M1l-c");
// M1l: familia Protect (stallingMove), rotura de Protect (breaksProtect) y Curse (nonGhostTarget)
const stallMoves = moves.filter((m) => m.stallingMove === true).map((m) => m.id).sort();
ok(JSON.stringify(stallMoves) === JSON.stringify(["banefulbunker", "burningbulwark", "detect", "endure", "kingsshield", "matblock", "maxguard", "obstruct", "protect", "silktrap", "spikyshield"]), `stallingMove = ${JSON.stringify(stallMoves)}`);
const breakProtectMoves = moves.filter((m) => m.breaksProtect === true).map((m) => m.id).sort();
ok(JSON.stringify(breakProtectMoves) === JSON.stringify(["feint", "hyperspacefury", "hyperspacehole", "phantomforce", "shadowforce"]), `breaksProtect = ${JSON.stringify(breakProtectMoves)}`);
ok(M.curse?.nonGhostTarget === "self" && M.tackle?.nonGhostTarget === undefined, `nonGhostTarget = ${JSON.stringify({ curse: M.curse?.nonGhostTarget, tackle: M.tackle?.nonGhostTarget })}`);
ok(M.protect?.stallingMove === true && M.substitute?.stallingMove === undefined && M.detect?.stallingMove === true && M.feint?.breaksProtect === true && M.tackle?.breaksProtect === undefined, "stallingMove/breaksProtect en movimientos de referencia");
// M1l-f: overrides de stats (Foul Play/Body Press/Psyshock/Psystrike/Secret Sword), Spectral Thief y Fairy Lock
const ovOffMon = moves.filter((m) => m.overrideOffensivePokemon !== undefined).map((m) => `${m.id}:${m.overrideOffensivePokemon}`).sort();
ok(JSON.stringify(ovOffMon) === JSON.stringify(["foulplay:target"]), `overrideOffensivePokemon = ${JSON.stringify(ovOffMon)}`);
const ovOffStat = moves.filter((m) => m.overrideOffensiveStat !== undefined).map((m) => `${m.id}:${m.overrideOffensiveStat}`).sort();
ok(JSON.stringify(ovOffStat) === JSON.stringify(["bodypress:def"]), `overrideOffensiveStat = ${JSON.stringify(ovOffStat)}`);
const ovDefStat = moves.filter((m) => m.overrideDefensiveStat !== undefined).map((m) => `${m.id}:${m.overrideDefensiveStat}`).sort();
ok(JSON.stringify(ovDefStat) === JSON.stringify(["psyshock:def", "psystrike:def", "secretsword:def"]), `overrideDefensiveStat = ${JSON.stringify(ovDefStat)}`);
ok(moves.filter((m) => m.overrideDefensivePokemon !== undefined).length === 0, "overrideDefensivePokemon deberia estar vacio en gen9");
const stealBoostMoves = moves.filter((m) => m.stealsBoosts === true).map((m) => m.id).sort();
ok(JSON.stringify(stealBoostMoves) === JSON.stringify(["spectralthief"]), `stealsBoosts = ${JSON.stringify(stealBoostMoves)}`);
const pseudoWeatherMoves = moves.filter((m) => m.pseudoWeather !== undefined).map((m) => `${m.id}:${m.pseudoWeather}`).sort();
ok(JSON.stringify(pseudoWeatherMoves) === JSON.stringify(["fairylock:fairylock", "gravity:gravity", "iondeluge:iondeluge", "magicroom:magicroom", "mudsport:mudsport", "plasmafists:iondeluge", "trickroom:trickroom", "watersport:watersport", "wonderroom:wonderroom"]), `pseudoWeather = ${JSON.stringify(pseudoWeatherMoves)}`);
ok(M.foulplay?.overrideOffensivePokemon === "target" && M.bodypress?.overrideOffensiveStat === "def" && M.psyshock?.overrideDefensiveStat === "def" && M.psystrike?.overrideDefensiveStat === "def" && M.secretsword?.overrideDefensiveStat === "def", "overrides M1l-f mal en movimientos de referencia");
ok(M.tackle?.overrideOffensiveStat === undefined && M.tackle?.overrideDefensiveStat === undefined && M.tackle?.overrideOffensivePokemon === undefined && M.tackle?.stealsBoosts === undefined && M.tackle?.pseudoWeather === undefined, "tackle no deberia tener campos M1l-f");
ok(M.fairylock?.pseudoWeather === "fairylock" && M.fairylock?.target === "all" && M.fairylock?.accuracy === true && M.jawlock?.volatileStatus === undefined && M.octolock?.volatileStatus === "octolock" && M.noretreat?.volatileStatus === "noretreat", "trapping M1l-f mal en datos");
ok(M.knockoff?.onAfterHit === undefined && M.knockoff?.basePower === 65 && M.trick?.accuracy === 100 && M.switcheroo?.accuracy === 100 && M.spiritshackle?.flags?.protect === 1 && M.meanlook?.flags?.protect === undefined && M.spiderweb?.flags?.protect === 1, "knockoff/trick/trapping flags mal");
ok(moves.every((m) => m.nameEn && m.nameEs), "hay movimientos sin nameEn/nameEs");
ok(dupCount(moves.map((m) => m.id)) === 0, `moves: hay ${dupCount(moves.map((m) => m.id))} ids duplicados`);
const hpVariants = moves.filter((m) => m.id.startsWith("hiddenpower"));
ok(hpVariants.length === 17, `variantes de hidden power = ${hpVariants.length} (se esperaban 17)`);
ok(M.hiddenpower?.type === "Normal" && M.hiddenpowerice?.type === "Ice" && M.hiddenpowerice?.nameEn === "Hidden Power Ice", `hidden power variantes mal: ${JSON.stringify({ base: M.hiddenpower?.type, ice: M.hiddenpowerice && [M.hiddenpowerice.nameEn, M.hiddenpowerice.type] })}`);
// M1l-d: OHKO y selfdestruct
ok(M.fissure?.ohko === true && M.guillotine?.ohko === true && M.horndrill?.ohko === true, `ohko true = ${JSON.stringify({ f: M.fissure?.ohko, g: M.guillotine?.ohko, h: M.horndrill?.ohko })}`);
ok(M.sheercold?.ohko === "Ice", `sheercold ohko = ${JSON.stringify(M.sheercold?.ohko)}`);
const ohkoMoves = moves.filter((m) => m.ohko !== undefined).map((m) => m.id).sort();
ok(JSON.stringify(ohkoMoves) === JSON.stringify(["fissure", "guillotine", "horndrill", "sheercold"]), `ohko moves = ${JSON.stringify(ohkoMoves)}`);
ok(M.explosion?.selfdestruct === "always" && M.selfdestruct?.selfdestruct === "always" && M.mistyexplosion?.selfdestruct === "always", `selfdestruct always = ${JSON.stringify({ e: M.explosion?.selfdestruct, s: M.selfdestruct?.selfdestruct, m: M.mistyexplosion?.selfdestruct })}`);
ok(M.finalgambit?.selfdestruct === "ifHit" && M.healingwish?.selfdestruct === "ifHit" && M.lunardance?.selfdestruct === "ifHit" && M.memento?.selfdestruct === "ifHit", `selfdestruct ifHit = ${JSON.stringify({ f: M.finalgambit?.selfdestruct, h: M.healingwish?.selfdestruct, l: M.lunardance?.selfdestruct, m: M.memento?.selfdestruct })}`);

// --- habilidades ---
ok(abilities.length >= 300, `abilities: se esperaban >=300, hay ${abilities.length}`);
const A = Object.fromEntries(abilities.map((a) => [a.id, a]));
ok(A.static?.nameEs === "Electricidad Estática", `static nameEs = ${A.static?.nameEs}`);
ok(A.static?.num === 9, `static num = ${A.static?.num}`);
ok(dupCount(abilities.map((a) => a.id)) === 0, `abilities: hay ${dupCount(abilities.map((a) => a.id))} ids duplicados`);

// --- naturalezas ---
ok(natures.length === 25, `natures: se esperaban 25, hay ${natures.length}`);
const N = Object.fromEntries(natures.map((n) => [n.id, n]));
ok(N.adamant?.plus === "atk" && N.adamant?.minus === "spa", `adamant = ${JSON.stringify(N.adamant)}`);
ok(N.adamant?.nameEs === "Firme", `adamant nameEs = ${N.adamant?.nameEs}`);

// --- objetos ---
ok(items.length >= 500, `items: se esperaban >=500, hay ${items.length}`);
const I = Object.fromEntries(items.map((i) => [i.id, i]));
ok(I.leftovers?.nameEs === "Restos", `leftovers nameEs = ${I.leftovers?.nameEs}`);
ok(!!I.charizarditex, "falta charizarditex");
ok(dupCount(items.map((i) => i.id)) === 0, `items: hay ${dupCount(items.map((i) => i.id))} ids duplicados`);
const idOf = (s) => String(s).toLowerCase().replace(/[^a-z0-9]/g, "");
ok(idOf(Object.keys(I.charizarditex?.megaStone || {})[0] || "") === "charizard" && idOf(I.charizarditex?.megaStone?.Charizard || "") === "charizardmegax", `charizarditex megaStone = ${JSON.stringify(I.charizarditex?.megaStone)}`);
ok(I.normaliumz?.zMoveType === "Normal" && I.normaliumz?.zMove === true, `normaliumz = ${JSON.stringify({ z: I.normaliumz?.zMove, t: I.normaliumz?.zMoveType })}`);
ok(I.snorliumz?.zMove === "Pulverizing Pancake" && I.snorliumz?.zMoveFrom === "Giga Impact", `snorliumz = ${JSON.stringify({ zMove: I.snorliumz?.zMove, zMoveFrom: I.snorliumz?.zMoveFrom })}`);
// M1h2/M1h3/M1h4: flags y boosts de objeto
ok(items.filter((i) => i.isBerry === true).length === 77, `items isBerry = ${items.filter((i) => i.isBerry === true).length} (se esperaban 77)`);
const gems = items.filter((i) => i.isGem === true).map((i) => i.id).sort();
ok(gems.length === 18 && gems[0] === "buggem" && gems[17] === "watergem", `items isGem = ${JSON.stringify(gems)}`);
const itemBoosts = items.filter((i) => i.boosts).map((i) => `${i.id}:${JSON.stringify(i.boosts)}`).sort();
ok(itemBoosts.length === 13, `items boosts = ${itemBoosts.length} (se esperaban 13)`);
ok(I.weaknesspolicy?.boosts?.atk === 2 && I.weaknesspolicy?.boosts?.spa === 2, `weaknesspolicy boosts = ${JSON.stringify(I.weaknesspolicy?.boosts)}`);
ok(I.electricseed?.boosts?.def === 1 && I.psychicseed?.boosts?.spd === 1 && I.roomservice?.boosts?.spe === -1, `seed/roomservice boosts = ${JSON.stringify({ e: I.electricseed?.boosts, p: I.psychicseed?.boosts, r: I.roomservice?.boosts })}`);
ok(I.absorbbulb?.boosts?.spa === 1 && I.throatspray?.boosts?.spa === 1, `absorbbulb/throatspray boosts = ${JSON.stringify({ a: I.absorbbulb?.boosts, t: I.throatspray?.boosts })}`);
ok(I.occaberry?.isBerry === true && I.occaberry?.isGem !== true, `occaberry isBerry = ${I.occaberry?.isBerry}/${I.occaberry?.isGem}`);
ok(I.normalgem?.isGem === true && I.charcoal?.isGem !== true, `normalgem isGem = ${I.normalgem?.isGem}`);
ok(I.lightball?.itemUser?.includes("Pikachu") && I.souldew?.itemUser?.length === 2, `itemUser lightball/souldew = ${JSON.stringify({ l: I.lightball?.itemUser?.length, s: I.souldew?.itemUser })}`);
// M1l-d: Fling y Natural Gift por objeto
ok(items.filter((i) => i.fling).length === 488, `items fling = ${items.filter((i) => i.fling).length} (se esperaban 488)`);
ok(items.filter((i) => i.naturalGift).length === 77, `items naturalGift = ${items.filter((i) => i.naturalGift).length} (se esperaban 77)`);
ok(I.leftovers?.fling?.basePower === 10 && I.lifeorb?.fling?.basePower === 30 && I.eviolite?.fling?.basePower === 40 && I.rockyhelmet?.fling?.basePower === 60 && I.assaultvest?.fling?.basePower === 80, "fling basePower de objetos modelados mal");
ok(I.sitrusberry?.isBerry === true && I.sitrusberry?.fling?.basePower === 10 && I.sitrusberry?.naturalGift?.basePower === 80 && I.sitrusberry?.naturalGift?.type === "Psychic", `sitrusberry fling/naturalGift = ${JSON.stringify(I.sitrusberry)}`);
ok(I.lumberry?.naturalGift?.basePower === 80 && I.lumberry?.naturalGift?.type === "Flying", `lumberry naturalGift = ${JSON.stringify(I.lumberry?.naturalGift)}`);
ok(I.flameorb?.fling?.status === "brn" && I.toxicorb?.fling?.status === "tox" && I.lightball?.fling?.status === "par", `fling status = ${JSON.stringify({ f: I.flameorb?.fling, t: I.toxicorb?.fling, l: I.lightball?.fling })}`);
ok(I.normaliumz?.fling === undefined && I.charizarditex?.fling?.basePower === 80, `fling normaliumz/charizarditex = ${JSON.stringify({ n: I.normaliumz?.fling, c: I.charizarditex?.fling })}`);
ok(items.filter((i) => i.isBerry && !i.naturalGift).length === 0, "hay bayas sin naturalGift");
// flags de movimiento usados por objetos (M1h3/M1h4)
const powderMoves = moves.filter((m) => m.flags?.powder).map((m) => m.id).sort();
ok(JSON.stringify(powderMoves) === JSON.stringify(["cottonspore", "magicpowder", "poisonpowder", "powder", "ragepowder", "sleeppowder", "spore", "stunspore"]), `powder moves = ${JSON.stringify(powderMoves)}`);
ok(moves.filter((m) => m.flags?.sound).length === 33, `sound moves = ${moves.filter((m) => m.flags?.sound).length} (se esperaban 33)`);
ok(moves.filter((m) => m.flags?.punch).length === 24, `punch moves = ${moves.filter((m) => m.flags?.punch).length} (se esperaban 24)`);
ok(M.icepunch?.flags?.punch === 1 && M.icepunch?.flags?.contact === 1 && M.hypervoice?.flags?.sound === 1 && M.spore?.flags?.powder === 1, "flags punch/sound/powder mal");

// M1l-b: volatiles de control, Leech Seed, Curse, trampas parciales, Perish Song, Yawn y Destiny Bond.
const m1lbVolIds = ["leechseed", "curse", "taunt", "encore", "disable", "torment", "imprison", "yawn", "destinybond"];
for (const id of m1lbVolIds) ok(M[id]?.volatileStatus === id, `M1l-b: ${id} volatileStatus = ${M[id]?.volatileStatus}`);
const m1lbPartials = ["bind", "wrap", "firespin", "whirlpool", "sandtomb", "magmastorm", "thundercage", "infestation", "snaptrap", "clamp"];
const m1lbTrapped = moves.filter((m) => m.volatileStatus === "partiallytrapped").map((m) => m.id).sort();
ok(JSON.stringify(m1lbTrapped) === JSON.stringify([...m1lbPartials].sort()), `M1l-b: movimientos partiallytrapped = ${JSON.stringify(m1lbTrapped)}`);
ok(M.perishsong && M.perishsong.target === "all" && M.perishsong.accuracy === true && M.perishsong.flags?.sound === 1 && M.perishsong.flags?.bypasssub === 1 && !M.perishsong.volatileStatus, "M1l-b: perishsong mal");
ok(M.leechseed?.accuracy === 90 && M.leechseed?.flags?.protect === 1 && M.leechseed?.flags?.bypasssub === undefined, "M1l-b: leechseed mal");
ok(M.curse?.nonGhostTarget === "self" && M.curse?.accuracy === true && M.curse?.flags?.bypasssub === 1, "M1l-b: curse mal");
ok(M.yawn?.accuracy === true && M.yawn?.flags?.protect === 1 && M.yawn?.flags?.bypasssub === undefined, "M1l-b: yawn mal");
ok(M.taunt?.flags?.bypasssub === 1 && M.encore?.flags?.bypasssub === 1 && M.disable?.flags?.bypasssub === 1 && M.torment?.flags?.bypasssub === 1, "M1l-b: bypasssub de control mal");
const failEncoreMoves = moves.filter((m) => m.flags?.failencore).map((m) => m.id).sort();
ok(failEncoreMoves.length === 18 && failEncoreMoves.includes("encore") && failEncoreMoves.includes("struggle") && failEncoreMoves.includes("sleeptalk"), `M1l-b: flags.failencore = ${JSON.stringify(failEncoreMoves)}`);
ok(!!I.gripclaw && !!I.bindingband && !!I.bigroot, "M1l-b: faltan gripclaw/bindingband/bigroot en items.json");

// --- M1k: Mega/Primal/Ultra/G-Max/Tera-formas, Z-movimientos y Max moves ---
const ID_RE = /^[a-z0-9]+$/;
const megaSpecies = species.filter((s) => s.isMega === true);
const primalSpecies = species.filter((s) => s.isPrimal === true);
ok(megaSpecies.length === 97, `species isMega = ${megaSpecies.length} (se esperaban 97)`);
ok(primalSpecies.length === 2, `species isPrimal = ${primalSpecies.length} (se esperaban 2)`);
ok(primalSpecies.every((s) => s.isPrimal && s.requiredItem && S[s.changesFrom]), "primigenias sin requiredItem/changesFrom");
ok(S.groudonprimal?.isPrimal === true && S.groudonprimal?.changesFrom === "groudon" && S.groudonprimal?.requiredItem === "redorb", `groudonprimal = ${JSON.stringify(S.groudonprimal && { p: S.groudonprimal.isPrimal, c: S.groudonprimal.changesFrom, r: S.groudonprimal.requiredItem })}`);
ok(S.kyogreprimal?.isPrimal === true && S.kyogreprimal?.changesFrom === "kyogre" && S.kyogreprimal?.requiredItem === "blueorb", "kyogreprimal mal");
ok(S.rayquazamega?.isMega === true && S.rayquazamega?.requiredMove === "dragonascent", `rayquazamega = ${JSON.stringify(S.rayquazamega && { m: S.rayquazamega.isMega, r: S.rayquazamega.requiredMove })}`);
ok(species.filter((s) => s.canGigantamax).length === 41, `species canGigantamax = ${species.filter((s) => s.canGigantamax).length} (se esperaban 41)`);
ok(species.every((s) => s.canGigantamax === undefined || (ID_RE.test(s.canGigantamax) && M[s.canGigantamax]?.isMax === true)), "canGigantamax debe ser id de un Max move existente");
ok(S.charizard?.canGigantamax === "gmaxwildfire" && S.snorlax?.canGigantamax === "gmaxreplenish" && S.alcremie?.canGigantamax === "gmaxfinale", `canGigantamax ejemplos = ${S.charizard?.canGigantamax}/${S.snorlax?.canGigantamax}/${S.alcremie?.canGigantamax}`);
const cannotDyn = species.filter((s) => s.cannotDynamax === true).map((s) => s.id).sort();
ok(JSON.stringify(cannotDyn) === JSON.stringify(["eternatus", "eternatuseternamax", "zacian", "zaciancrowned", "zamazenta", "zamazentacrowned"]), `cannotDynamax = ${JSON.stringify(cannotDyn)}`);
ok(species.filter((s) => s.requiredItem).length === 131, `species requiredItem = ${species.filter((s) => s.requiredItem).length} (se esperaban 131)`);
ok(species.filter((s) => s.requiredMove).length === 3, `species requiredMove = ${species.filter((s) => s.requiredMove).length} (se esperaban 3)`);
ok(species.filter((s) => s.changesFrom).length === 235, `species changesFrom = ${species.filter((s) => s.changesFrom).length} (se esperaban 235)`);
ok(species.filter((s) => s.battleOnly).length === 129, `species battleOnly = ${species.filter((s) => s.battleOnly).length} (se esperaban 129)`);
ok(species.every((s) => Array.isArray(s.battleOnly) ? s.battleOnly.length > 0 && s.battleOnly.every((x) => ID_RE.test(x) && !!S[x]) : s.battleOnly === undefined), "battleOnly debe ser array de ids existentes");
ok(species.every((s) => typeof s.baseSpeciesId === "string" && ID_RE.test(s.baseSpeciesId) && !!S[s.baseSpeciesId]), "baseSpeciesId ausente o invalido");
ok(S.charizardmegax?.baseSpeciesId === "charizard" && S.meowsticf?.baseSpeciesId === "meowstic" && S.zygardecomplete?.baseSpeciesId === "zygarde", "baseSpeciesId ejemplos mal");
ok(JSON.stringify(S.terapagosterastal?.battleOnly) === JSON.stringify(["terapagos"]) && JSON.stringify(S.terapagosstellar?.battleOnly) === JSON.stringify(["terapagos"]), "battleOnly de Terapagos");
ok(JSON.stringify(S.ogerpontealtera?.battleOnly) === JSON.stringify(["ogerpon"]) && JSON.stringify(S.ogerponwellspringtera?.battleOnly) === JSON.stringify(["ogerponwellspring"]) && S.ogerponwellspringtera?.requiredItem === "wellspringmask", "battleOnly/requiredItem de Ogerpon-Tera");
const megaItems = items.filter((i) => i.megaStone);
ok(megaItems.length === 92, `items megaStone = ${megaItems.length} (se esperaban 92)`);
let megaStoneBad = 0;
for (const it of megaItems) {
  const entries = Object.entries(it.megaStone);
  ok(entries.length > 0, `${it.id}: megaStone vacio`);
  for (const [k, v] of entries) {
    const ki = idOf(k), vi = idOf(v);
    if (!ID_RE.test(ki) || !ID_RE.test(vi) || !S[ki] || !S[vi]?.isMega) { megaStoneBad++; break; }
  }
}
ok(megaStoneBad === 0, `megaStone con claves/valores no normalizables o especies invalidas: ${megaStoneBad}`);
ok(idOf(I.magearnite?.megaStone?.Magearna || "") === "magearnamega" && idOf(I.magearnite?.megaStone?.["Magearna-Original"] || "") === "magearnaoriginalmega", `magearnite = ${JSON.stringify(I.magearnite?.megaStone)}`);
ok(idOf(I.tatsugirinite?.megaStone?.["Tatsugiri-Droopy"] || "") === "tatsugiridroopymega" && idOf(I.zygardite?.megaStone?.["Zygarde-Complete"] || "") === "zygardemega", "tatsugirinite/zygardite megaStone mal");
ok(items.filter((i) => i.itemUser).length === 153, `items itemUser = ${items.filter((i) => i.itemUser).length} (se esperaban 153)`);
const badItemUser = [];
for (const it of items) {
  if (!it.itemUser) continue;
  if (!Array.isArray(it.itemUser) || it.itemUser.some((x) => !S[idOf(x)])) badItemUser.push(it.id);
}
ok(badItemUser.length === 0, `itemUser con especies invalidas: ${badItemUser.slice(0, 5).join(",")}`);
ok(I.snorliumz?.itemUser?.map(idOf).includes("snorlax") && I.ultranecroziumz?.itemUser?.map(idOf).includes("necrozmaultra") && I.pikashuniumz?.itemUser?.map(idOf).includes("pikachualola"), "itemUser de cristales Z mal");
ok(I.redorb?.isPrimalOrb === true && I.blueorb?.isPrimalOrb === true && items.filter((i) => i.isPrimalOrb).length === 2, `isPrimalOrb = ${items.filter((i) => i.isPrimalOrb).map((i) => i.id)}`);
ok(I.redorb?.megaStone === undefined && I.blueorb?.megaStone === undefined, "orbes primigenios no deben tener megaStone");
const zItems = items.filter((i) => i.zMove !== undefined);
ok(zItems.length === 35, `items zMove = ${zItems.length} (se esperaban 35)`);
ok(zItems.filter((i) => i.zMove === true).length === 18, `items zMove genericos = ${zItems.filter((i) => i.zMove === true).length} (18)`);
ok(zItems.filter((i) => i.zMove === true).every((i) => typeof i.zMoveType === "string" && i.zMoveType.length > 0), "cristal Z generico sin zMoveType");
ok(zItems.filter((i) => typeof i.zMove === "string").length === 17, `items zMove especificos = ${zItems.filter((i) => typeof i.zMove === "string").length} (17)`);
const zSpecBad = [];
for (const it of zItems) {
  if (typeof it.zMove !== "string") continue;
  if (!it.zMoveId || !ID_RE.test(it.zMoveId) || !M[it.zMoveId]?.isZ) zSpecBad.push(it.id + ":z");
  if (!it.zMoveFromId || !ID_RE.test(it.zMoveFromId) || !M[it.zMoveFromId]) zSpecBad.push(it.id + ":from");
  if (!Array.isArray(it.itemUser) || !it.itemUser.length) zSpecBad.push(it.id + ":user");
}
ok(zSpecBad.length === 0, `cristales Z especificos mal: ${zSpecBad.slice(0, 5).join(",")}`);
ok(I.ultranecroziumz?.zMoveId === "lightthatburnsthesky" && I.ultranecroziumz?.zMoveFromId === "photongeyser", "ultranecroziumz zMoveId/zMoveFromId mal");
ok(M.terablast?.basePower === 80 && M.terablast?.maxMovePower === 130 && M.terablast?.zMove?.basePower === 160 && M.terablast?.isZ === undefined && M.terablast?.isMax === undefined, `terablast = ${JSON.stringify({ b: M.terablast?.basePower, mm: M.terablast?.maxMovePower, z: M.terablast?.zMove, isZ: M.terablast?.isZ, isMax: M.terablast?.isMax })}`);
ok(M.terastarstorm?.basePower === 120 && M.terastarstorm?.maxMovePower === 140 && M.terastarstorm?.isMax === undefined, `terastarstorm = ${JSON.stringify({ b: M.terastarstorm?.basePower, mm: M.terastarstorm?.maxMovePower })}`);
ok(moves.filter((m) => m.isZ === true).length === 35, `moves isZ = ${moves.filter((m) => m.isZ === true).length} (35)`);
ok(moves.filter((m) => m.isMax === true).length === 52, `moves isMax = ${moves.filter((m) => m.isMax === true).length} (52)`);
ok(moves.filter((m) => m.maxMovePower > 0).length === 594, `moves maxMovePower>0 = ${moves.filter((m) => m.maxMovePower > 0).length} (se esperaban 594)`);
const maxMoveMissing = moves.filter((m) => m.category !== "Status" && !m.isZ && !m.isMax && m.id !== "struggle" && !(m.maxMovePower > 0));
ok(maxMoveMissing.length === 0, `movimientos daninos sin maxMovePower: ${maxMoveMissing.slice(0, 5).map((m) => m.id).join(",")}`);
ok(moves.every((m) => (m.isZ || m.isMax || m.category === "Status" || m.id === "struggle") ? m.maxMovePower === undefined : Number.isInteger(m.maxMovePower) && m.maxMovePower > 0), "maxMovePower presente en Z/Max/estado o no entero");
ok(M.flamethrower?.maxMovePower === 130 && M.brickbreak?.maxMovePower === 90 && M.tackle?.maxMovePower === 90 && M.struggle?.maxMovePower === undefined, `maxMovePower ejemplos = ${M.flamethrower?.maxMovePower}/${M.brickbreak?.maxMovePower}/${M.tackle?.maxMovePower}`);
ok(M.eruption?.maxMovePower === 150 && M.vcreate?.maxMovePower === 150 && M.selfdestruct?.maxMovePower === 150 && M.explosion?.maxMovePower === 150, `maxMovePower 150 ejemplos mal`);
ok(moves.filter((m) => m.zMove !== undefined).length === 829, `moves con zMove = ${moves.filter((m) => m.zMove !== undefined).length} (se esperaban 829)`);
ok(moves.filter((m) => m.zMove && m.zMove.boost).length === 163, `zMove.boost = ${moves.filter((m) => m.zMove && m.zMove.boost).length} (163)`);
ok(moves.filter((m) => m.zMove && m.zMove.effect).length === 72, `zMove.effect = ${moves.filter((m) => m.zMove && m.zMove.effect).length} (72)`);
ok(moves.filter((m) => m.zMove && m.zMove.basePower).length === 594, `zMove.basePower = ${moves.filter((m) => m.zMove && m.zMove.basePower).length} (594)`);
ok(M.psychic?.zMove?.basePower === 175 && M.gigaimpact?.zMove?.basePower === 200 && M.extremespeed?.zMove?.basePower === 160 && M.splash?.zMove?.boost?.atk === 3 && M.haze?.zMove?.effect === "heal", "zMove ejemplos mal");
const zStatusMoves = moves.filter((m) => m.category === "Status" && !m.isZ && !m.isMax);
ok(zStatusMoves.filter((m) => m.zMove).length === 235 && zStatusMoves.filter((m) => !m.zMove).length === 34, `estado con/sin zMove = ${zStatusMoves.filter((m) => m.zMove).length}/${zStatusMoves.filter((m) => !m.zMove).length}`);
ok(M.splash?.zMove?.boost?.atk === 3 && M.spore?.zMove?.effect === "clearnegativeboost" && M.memento?.zMove?.effect === "healreplacement" && M.partingshot?.zMove?.effect === "healreplacement" && M.tailwind?.zMove?.effect === "crit2" && M.sing?.zMove?.boost?.spe === 1 && M.destinybond?.zMove?.effect === "redirect" && M.curse?.zMove?.effect === "curse", "zMove efectos concretos mal");
ok(M.protect?.volatileStatus === "protect" && M.protect?.priority === 4 && M.maxguard?.volatileStatus === "maxguard" && M.maxguard?.priority === 4 && M.maxguard?.isMax === true, "protect/maxguard datos mal");
ok(M.tackle?.flags?.protect === 1 && M.protect?.flags?.protect === undefined && M.gmaxwildfire?.flags && Object.keys(M.gmaxwildfire.flags).length === 0, "flags.protect mal");
ok(moves.filter((m) => m.basePowerCallback === true).length >= 50 && M.eruption?.basePowerCallback === true && M.lowkick?.basePowerCallback === true && M.tackle?.basePowerCallback === undefined, `basePowerCallback = ${moves.filter((m) => m.basePowerCallback === true).length}`);
ok(M.maxstrike?.isMax === true && M.maxstrike?.priority === 0 && M.maxguard?.priority === 4 && M.gmaxwildfire?.isMax === true && M.gmaxdrumsolo?.isMax === true, "max moves datos mal");
ok(moves.filter((m) => m.id.startsWith("gmax") && m.isMax).length === 33, `gmax moves = ${moves.filter((m) => m.id.startsWith("gmax") && m.isMax).length} (33)`);
ok(moves.every((m) => m.isMax !== true || (m.accuracy === true && m.priority === (m.id === "maxguard" ? 4 : 0))), "max moves precision/prioridad mal");
ok(M.partingshot?.selfSwitch === true && M.memento?.selfSwitch === undefined, `selfSwitch partingshot/memento = ${JSON.stringify({ p: M.partingshot?.selfSwitch, m: M.memento?.selfSwitch })}`);
ok(M.rapidspin?.flags?.protect === 1 && M.defog?.flags?.protect === 1 && M.stealthrock?.flags?.protect === undefined, "flags.protect mas mal");

// --- learnsets ---
const lsKeys = Object.keys(learnsets);
ok(lsKeys.length >= 1100, `learnsets: se esperaban >=1100 especies, hay ${lsKeys.length}`);
ok(lsKeys.length === species.length, `learnsets: se esperaban ${species.length} especies (set completo), hay ${lsKeys.length}`);
ok(lsKeys.every((id) => !!S[id]), "learnsets: hay especies desconocidas");
ok(Array.isArray(learnsets.pikachu) && learnsets.pikachu.includes("thunderbolt"), "pikachu learnset no incluye thunderbolt");
ok(learnsets.pikachu?.includes("quickattack") && !learnsets.pikachu?.includes("flamethrower"), `pikachu learnset quickattack/flamethrower = ${learnsets.pikachu?.includes("quickattack")}/${learnsets.pikachu?.includes("flamethrower")}`);
ok(learnsets.charizardmegax?.includes("flamethrower"), "charizardmegax no hereda flamethrower");
ok(learnsets.metapod?.includes("tackle") && learnsets.metapod?.includes("stringshot"), "metapod no hereda movimientos de preevolucion (tackle/stringshot)");
ok(learnsets.rotomheat?.includes("overheat") && learnsets.rotomheat?.includes("thunderbolt"), "rotomheat no incluye overheat/thunderbolt");
const badLearnMoves = [];
let unsortedLearn = 0;
for (const [sid, arr] of Object.entries(learnsets)) {
  if (!Array.isArray(arr) || arr.length === 0) { badLearnMoves.push(`${sid}: vacio`); continue; }
  for (let i = 0; i < arr.length; i++) {
    if (!M[arr[i]]) badLearnMoves.push(`${sid}:${arr[i]}`);
    if (i > 0 && !(arr[i - 1] < arr[i])) unsortedLearn++;
  }
}
ok(badLearnMoves.length === 0, `learnsets con movimientos invalidos: ${badLearnMoves.slice(0, 5).join(", ")}`);
ok(unsortedLearn === 0, `learnsets con listas no ordenadas/duplicadas: ${unsortedLearn}`);

// --- learnLevels (M1n): speciesId -> moveId -> nivel (0 = movimiento de evolucion) ---
const llKeys = Object.keys(learnLevels);
ok(llKeys.length === species.length, `learnLevels: se esperaban ${species.length} especies, hay ${llKeys.length}`);
ok(llKeys.every((id) => !!S[id]), "learnLevels: hay especies desconocidas");
ok(meta.counts?.learnLevels === llKeys.length, `meta.counts.learnLevels = ${meta.counts?.learnLevels} (hay ${llKeys.length})`);
ok(learnLevels.bulbasaur?.growl === 1 && learnLevels.bulbasaur?.growth === 6 && learnLevels.bulbasaur?.vinewhip === 3, `bulbasaur niveles 1 = ${JSON.stringify(learnLevels.bulbasaur && { growl: learnLevels.bulbasaur.growl, growth: learnLevels.bulbasaur.growth, vinewhip: learnLevels.bulbasaur.vinewhip })}`);
ok(learnLevels.bulbasaur?.seedbomb === 18 && learnLevels.bulbasaur?.powerwhip === 33 && learnLevels.bulbasaur?.solarbeam === 36, `bulbasaur niveles 2 = ${JSON.stringify(learnLevels.bulbasaur && { seedbomb: learnLevels.bulbasaur.seedbomb, powerwhip: learnLevels.bulbasaur.powerwhip, solarbeam: learnLevels.bulbasaur.solarbeam })}`);
ok(learnLevels.charmander?.ember === 4 && learnLevels.charmander?.flamethrower === 24 && learnLevels.charmander?.flareblitz === 40, `charmander niveles = ${JSON.stringify(learnLevels.charmander)}`);
ok(learnLevels.charmander?.metalclaw === undefined && learnLevels.charmander?.rage === undefined, "charmander incluye movimientos de nivel de generaciones antiguas (metalclaw/rage)");
ok(learnLevels.charizard?.airslash === 0 && learnLevels.charizard?.flamethrower === 30 && learnLevels.charizard?.flareblitz === 62, `charizard niveles = ${JSON.stringify(learnLevels.charizard)}`);
ok(learnLevels.pikachu?.thunderbolt === 36 && learnLevels.pikachu?.agility === 24 && learnLevels.pikachu?.thunder === 44, `pikachu niveles = ${JSON.stringify(learnLevels.pikachu)}`);
ok(JSON.stringify(learnLevels.charizardmegax) === JSON.stringify(learnLevels.charizard), "charizardmegax no hereda los niveles de charizard");
ok(learnLevels.rotomheat?.discharge === 50 && learnLevels.rotomheat?.astonish === 1, `rotomheat niveles heredados = ${JSON.stringify(learnLevels.rotomheat)}`);
ok(learnLevels.metapod?.harden === 0, `metapod niveles (fallback Gen 8) = ${JSON.stringify(learnLevels.metapod)}`);
ok(learnLevels.caterpie?.tackle === 1 && learnLevels.caterpie?.bugbite === 9, `caterpie niveles (fallback Gen 8) = ${JSON.stringify(learnLevels.caterpie)}`);
ok(learnLevels.mew?.psychic === 100 && learnLevels.mew?.aurasphere === 90, `mew niveles = ${JSON.stringify(learnLevels.mew)}`);
const badLevels = [];
for (const [sid, moves] of Object.entries(learnLevels)) {
  if (!moves || typeof moves !== "object" || Array.isArray(moves)) { badLevels.push(`${sid}: no objeto`); continue; }
  for (const [mv, lv] of Object.entries(moves)) {
    if (!Number.isInteger(lv) || lv < 0 || lv > 100) badLevels.push(`${sid}:${mv}=${lv}`);
    if (!learnsets[sid] || !learnsets[sid].includes(mv)) badLevels.push(`${sid}:${mv} fuera de learnsets`);
  }
}
ok(badLevels.length === 0, `learnLevels invalidos: ${badLevels.slice(0, 5).join(", ")}`);

// --- cobertura ES (fallbacks a EN registrados por el generador) ---
// Ojo: muchos nombres de Pokémon son iguales en EN y ES, por eso NO sirve comparar nameEs !== nameEn.
const fb = meta.esFallbacks || {};
ok(fb.speciesBase === 0, `especies base sin nombre ES: ${fb.speciesBase}`);
ok(typeof fb.speciesForms === "number", "falta meta.esFallbacks.speciesForms");
// PokeAPI no tiene nombres para los movimientos G-Max (Gigantamax): se permiten como fallback.
const gmaxMoves = moves.filter((m) => m.id.startsWith("gmax")).length;
ok(fb.moves <= gmaxMoves + Math.floor(moves.length * 0.02), `movimientos sin ES: ${fb.moves} de ${moves.length} (gmax=${gmaxMoves})`);
ok(fb.abilities <= Math.floor(abilities.length * 0.05), `habilidades sin ES: ${fb.abilities} de ${abilities.length}`);
ok(fb.items <= Math.floor(items.length * 0.20), `objetos sin ES: ${fb.items} de ${items.length}`);

if (failures.length) {
  console.error("FALLOS:\n- " + failures.join("\n- "));
  process.exit(1);
}

console.log("Datos v0 OK:", JSON.stringify({
  showdown: meta.showdownVersion,
  counts: { types: types.length, species: species.length, moves: moves.length, abilities: abilities.length, natures: natures.length, items: items.length, learnsets: lsKeys.length, learnLevels: llKeys.length },
  esFallbacks: fb,
  bytes: Object.fromEntries(files.map((f) => [f, fs.statSync(path.join(DATA, f)).size])),
}, null, 1));
process.exit(0);
