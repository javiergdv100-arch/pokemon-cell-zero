// Sonda de paridad con Showdown (RNG guionizado): saca los numeros dorados que el nucleo C++ debe reproducir.
// Uso: node game/tools/parity/probe.cjs
// Instala pokemon-showdown@0.11.11 en .cache/sd si no esta (ignorada por git).
const fs = require("node:fs");
const path = require("node:path");
const { execFileSync } = require("node:child_process");

const SD_VERSION = "0.11.11";
const CACHE = path.join(__dirname, ".cache", "sd");
const SD_PKG = process.env.SD_CACHE ? path.join(process.env.SD_CACHE, "node_modules", "pokemon-showdown") : path.join(CACHE, "node_modules", "pokemon-showdown");

function loadShowdown() {
  if (!fs.existsSync(SD_PKG)) {
    fs.mkdirSync(CACHE, { recursive: true });
    console.log("Instalando pokemon-showdown@" + SD_VERSION + " en .cache/sd ...");
    const npm = process.platform === "win32" ? "npm.cmd" : "npm";
    execFileSync(npm, ["install", "pokemon-showdown@" + SD_VERSION, "--no-save", "--ignore-scripts", "--no-audit", "--no-fund"], { cwd: CACHE, stdio: "inherit" });
  }
  return require(SD_PKG);
}

const { Battle, Teams } = loadShowdown();
const pack = (team) => Teams.pack(team);

function snapshot(p, withPp = false) {
  if (!p) return null;
  const s = { hp: p.hp, maxhp: p.maxhp, status: p.status || "", boosts: { ...p.boosts } };
  if (withPp) s.pp = p.moveSlots.map((m) => m.pp);
  return s;
}

// Prepara estado de un Pokemon en Showdown (equivalente a Battle::Mutable del motor; bench usa indices 0-based de side.pokemon).
function applyMonState(p, st) {
  if (!p || !st) return;
  if (st.hp !== undefined) p.hp = st.hp;
  if (st.status !== undefined) {
    p.status = st.status;
    if (st.status === "slp") {
      p.statusState = { id: "slp", target: p, time: st.time ?? 2, startTime: st.startTime ?? st.time ?? 2 };
    } else if (st.status === "tox") {
      p.statusState = { id: "tox", target: p, stage: st.stage ?? 1 };
    } else if (st.status) {
      p.statusState = { id: st.status, target: p };
    } else {
      p.statusState = { id: "", target: p };
    }
  }
  if (st.time !== undefined && p.statusState) {
    p.statusState.time = st.time;
    p.statusState.startTime = st.startTime ?? st.time;
  }
  if (st.boosts) Object.assign(p.boosts, st.boosts);
  if (st.pp) {
    for (const [id, n] of Object.entries(st.pp)) {
      const ms = p.moveSlots.find((m) => m.id === id);
      if (ms) ms.pp = n;
    }
  }
  if (st.item !== undefined) p.item = st.item;
}
function applyPrep(b, prep) {
  if (!prep) return;
  for (const side of ["p1", "p2"]) {
    if (prep[side]) applyMonState(b[side].active[0], prep[side]);
  }
  if (prep.bench) {
    for (const side of ["p1", "p2"]) {
      const list = prep.bench[side];
      if (!list) continue;
      for (const [idx, st] of Object.entries(list)) applyMonState(b[side].pokemon[Number(idx)], st);
    }
  }
}

// teams: {p1:[...], p2:[...]}; turns: [{choices:[["p1","move 1"],["p2","move 1"]], queue:[...]}]
// Tercer argumento (M1m): string de formato (compat M1k: gen9nationaldexag, gen8customgame...) o
// opts = { formatid: "gen9doublescustomgame" | "gen6triplescustomgame" | ... }. Con formatid multi
// (distinto de gen9customgame) se anaden p1slots/p2slots/requestState/p1request/p2request/logFull.
// Opcional por turno: hp:{p1,p2} (PS del activo), prep:{p1,p2,bench:{p1:{idx:{...}},p2:{...}}}, showpp:true.
// format opcional (por defecto gen9customgame; M1k usa gen9nationaldexag y gen8customgame)
function runScenario(teams, turns, opts = {}) {
  let format = "gen9customgame";
  let multiOut = false;
  if (typeof opts === "string") {
    format = opts;
  } else if (opts && typeof opts === "object") {
    format = opts.formatid || "gen9customgame";
    multiOut = Boolean(opts.formatid && opts.formatid !== "gen9customgame");
  }
  const b = new Battle({ formatid: format });
  b.setPlayer("p1", { name: "A", team: pack(teams.p1) });
  b.setPlayer("p2", { name: "B", team: pack(teams.p2) });
  if (b.requestState === "teampreview") { b.choose("p1", "team 1"); b.choose("p2", "team 1"); }
  const out = [];
  for (const turn of turns) {
    if (turn.prep) applyPrep(b, turn.prep);
    const queue = [...turn.queue];
    const calls = [];
    b.prng.random = (from, to) => {
      const raw = queue.length ? queue.shift() : 0;
      let v;
      if (from === undefined) v = raw / 100;
      else if (to === undefined) v = raw % from;
      else v = from + (raw % (to - from));
      calls.push([from === undefined ? "f" : from, to, raw, v]);
      return v;
    };
    if (turn.hp) {
      if (Array.isArray(turn.hp)) {
        for (const [side, slot, hp] of turn.hp) {
          const sideObj = side === "p1" ? b.p1 : b.p2;
          const p = sideObj.active[slot];
          if (p) p.sethp(hp);
        }
      } else {
        for (const side of ["p1", "p2"]) {
          if (turn.hp[side] !== undefined && b[side].active[0]) b[side].active[0].hp = turn.hp[side];
        }
      }
    }
    b.log.length = 0;
    for (const [side, choice] of turn.choices) b.choose(side, choice);
    const entry = {
      calls,
      queueLeft: queue,
      p1: snapshot(b.p1.active[0], !!turn.showpp),
      p2: snapshot(b.p2.active[0], !!turn.showpp),
      events: b.log.filter((l) => l.startsWith("|") && !l.startsWith("|t:") && l !== "|").map((l) => l.replace(/\|p[12]a: /g, "|")).slice(-14),
    };
    if (multiOut) {
      entry.p1slots = b.p1.active.map((p) => snapshot(p));
      entry.p2slots = b.p2.active.map((p) => snapshot(p));
      entry.requestState = b.requestState || "";
      entry.p1request = b.p1.activeRequest ? { forceSwitch: b.p1.activeRequest.forceSwitch || null } : null;
      entry.p2request = b.p2.activeRequest ? { forceSwitch: b.p2.activeRequest.forceSwitch || null } : null;
      entry.logFull = b.log.filter((l) => l.startsWith("|") && !l.startsWith("|t:") && !l.startsWith("|debug|") && l !== "|").slice(-60);
    }
    out.push(entry);
  }
  return { turns: out, winner: b.winner || "" };
}

const TEAMS = {
  bolt: {
    p1: [{ species: "Pikachu", level: 50, ability: "Static", moves: ["thunderbolt", "quickattack"] }],
    p2: [{ species: "Blastoise", level: 50, moves: ["surf", "tackle"] }],
  },
  burn: {
    p1: [{ species: "Charizard", level: 50, moves: ["willowisp"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["tackle"] }],
  },
  dance: {
    p1: [{ species: "Charmander", level: 50, moves: ["swordsdance", "scratch"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["tackle"] }],
  },
};

// Helpers M1j: habilidad Run Away inerte por defecto (evita Static, Intimidate, etc. de la especie).
const m1jMon = (species, ability, item, moves, extra = {}) => {
  const m = { species, level: 50, ability, moves, ...extra };
  if (item) m.item = item;
  return m;
};
const m1j = (species, moves, extra = {}) => m1jMon(species, "Run Away", undefined, moves, extra);
const m1h = (species, item, moves, extra = {}) => m1jMon(species, "Run Away", item, moves, extra);
const m1hAb = (species, ability, item, moves, extra = {}) => m1jMon(species, ability, item, moves, extra);
const m1m = (species, ability, moves, extra = {}) => ({ level: 50, species, ability, moves, ...extra });

const SCENARIOS = {
  // Pikachu Thunderbolt -> Blastoise y Blastoise Surf -> Pikachu, sin critico, roll 15 / roll 0
  bolt_roll15: [TEAMS.bolt, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 99, 0, 23, 15] }]],
  bolt_roll0: [TEAMS.bolt, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 0, 99, 0, 23, 0] }]],
  // critico de Thunderbolt (crit roll 0 => 0<1 crit)
  bolt_crit: [TEAMS.bolt, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0, 15, 99, 0, 23, 15] }]],
  // fallo de Thunderbolt por precision (roll 99 no < 100? 100% siempre acierta) -> usar Surf y Will-O-Wisp (85%)
  wisp_burn: [TEAMS.burn, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0, 23, 15] }]],
  wisp_miss: [TEAMS.burn, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [99, 0, 23, 15] }]],
  // Swords Dance (+2 Atk) y al turno siguiente Scratch con el Atk subido
  dance_two_turns: [TEAMS.dance, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15, 0, 23, 15] },
  ]],
  // Snorlax con Quick Attack (prioridad +1) va antes que Blastoise aunque sea mas lento; Tackle de Blastoise no tiene STAB
  tackle_quick: [{
    p1: [{ species: "Blastoise", level: 50, moves: ["tackle"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["quickattack"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0, 23, 15] }]],
  // Charmander (85) es paralizado por Onda Trueno de Snorlax (50) y al turno siguiente va despues y se queda totalmente paralizado
  para_charmander: [{
    p1: [{ species: "Charmander", level: 50, moves: ["scratch"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["thunderwave", "tackle"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [0, 23, 15, 0] },
  ]],
  // Inmunidad de tipo ANTES de la tirada de precision: Onda Trueno a Sandshrew (Tierra) no gasta tiradas
  twave_sandshrew: [{
    p1: [{ species: "Pikachu", level: 50, moves: ["thunderwave"] }],
    p2: [{ species: "Sandshrew", level: 50, moves: ["scratch"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 9] }]],
  // (la 4a tirada es la habilidad Static de Pikachu al recibir Scratch: random(10)=9, no paraliza)
  // Los movimientos de estado ignoran la inmunidad de tipo por defecto: Gru├▒ido (Normal) baja Ataque a Gengar (Fantasma)
  growl_gengar: [{
    p1: [{ species: "Mew", level: 50, moves: ["growl"] }],
    p2: [{ species: "Gengar", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] }]],
  // Doble resistencia (0.25x): Mew Aerial Ace (Normal 60, accuracy true) contra Aron (Acero/Roca), sin crit y roll 15
  aerial_aron: [{
    p1: [{ species: "Mew", level: 50, moves: ["aerialace"] }],
    p2: [{ species: "Aron", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [23, 15] }]],
  // Toxico: Blastoise 154 PS recibe 1/16, 2/16, 3/16 (9, 18, 27) con residual 145 -> 127 -> 100
  toxic_three_turns: [{
    p1: [{ species: "Snorlax", level: 50, moves: ["toxic"] }],
    p2: [{ species: "Blastoise", level: 50, moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
  ]],
  // Howl (target "allies") sube el Ataque del usuario, no del rival
  howl_allies: [{
    p1: [{ species: "Pikachu", level: 50, moves: ["howl"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] }]],
  // Cambio voluntario: T1 Blastoise (98) Tackle -> Charmander 66; Charmander Scratch -> Blastoise 144.
  // T2 p1 cambia a Pikachu y Tackle de Blastoise (ya colocado) golpea al que entra: Pikachu 83/110.
  switch_in: [{
    p1: [{ species: "Charmander", level: 50, moves: ["scratch"] }, { species: "Pikachu", level: 50, moves: ["thunderbolt"] }],
    p2: [{ species: "Blastoise", level: 50, moves: ["tackle"] }, { species: "Snorlax", level: 50, moves: ["tackle"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0, 23, 15] },
    { choices: [["p1", "switch 2"], ["p2", "move 1"]], queue: [0, 23, 15, 9] },
  ]],
  // KO y reemplazo: T1 Pikachu debilita a Blastoise L5; T2 SOLO el cambio forzado de p2 (sin tiradas);
  // T3 turno normal con Snorlax L5 dentro: Trueno lo debilita -> gana p1.
  ko_replace: [{
    p1: [{ species: "Pikachu", level: 50, moves: ["thunderbolt"] }, { species: "Charmander", level: 50, moves: ["scratch"] }],
    p2: [{ species: "Blastoise", level: 5, moves: ["splash"] }, { species: "Snorlax", level: 5, moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 99] },
    { choices: [["p2", "switch 2"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 99] },
  ]],
  // Critico con critRatio 2 (Stone Edge -> 1/8): primer raw 0 critica; raw 1 no
  stoneedge_crit: [{
    p1: [{ species: "Mew", level: 50, moves: ["stoneedge"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0, 15] }]],
  stoneedge_nocrit: [{
    p1: [{ species: "Mew", level: 50, moves: ["stoneedge"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  // M1c: sueno (Spore: acc random(100), time random(2,5)=2+raw%3; Snorlax pierde 1 turno y al siguiente se cura y ataca)
  sleep_spore: [{
    p1: [{ species: "Mew", level: 50, moves: ["spore", "splash"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
  ]],
  // Congelacion: Ice Beam congela (secundario 10% raw 0); Snorlax no se descongela (raw 3); T2 thaw (raw 0) y ataca
  freeze_thaw: [{
    p1: [{ species: "Mew", level: 50, moves: ["icebeam", "splash"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0, 3] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0] },
  ]],
  // Confusion: Confuse Ray (acc, time=random(2,6)=2+raw%4); Snorlax se golpea a si mismo (raw 0 < 33; dano random(16) raw 15); T2 se le pasa
  confusion_selfhit: [{
    p1: [{ species: "Mew", level: 50, moves: ["confuseray", "splash"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0, 0, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
  ]],
  // Flinch: Air Slash (30%) hace retroceder a Snorlax (raw 0)
  flinch_air_slash: [{
    p1: [{ species: "Mew", level: 50, moves: ["airslash"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0] }]],
  // Secundario con boosts al objetivo: Psychic 10% baja SpD (raw 0)
  psychic_spdef_drop: [{
    p1: [{ species: "Mew", level: 50, moves: ["psychic"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0] }]],
  // Secundario.self: Flame Charge sube Velocidad del usuario (+1)
  flame_charge_self_speed: [{
    p1: [{ species: "Mew", level: 50, moves: ["flamecharge"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0] }]],
  // Drenaje: T1 Tackle de Snorlax deja a Mew a 145; T2 Giga Drain hace 27 y cura 13 -> Mew 158, Snorlax 208
  gigadrain_heal: [{
    p1: [{ species: "Mew", level: 50, moves: ["splash", "gigadrain"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["tackle", "splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 23, 15] },
  ]],
  // Retroceso: Brave Bird 64 de dano y 21 de retroceso (round(64*33/100))
  bravebird_recoil: [{
    p1: [{ species: "Mew", level: 50, moves: ["bravebird"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  // Curacion: T1 Mew 145; T2 Recover -> 175 (tope); T3 Recover a PS lleno -> falla
  recover_heal: [{
    p1: [{ species: "Mew", level: 50, moves: ["splash", "recover"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["tackle", "splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
  ]],
  // Dano fijo: Seismic Toss = nivel (50) y Dragon Rage = 40; sin tirada de critico/dano
  seismic_toss: [{
    p1: [{ species: "Mew", level: 50, moves: ["seismictoss"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] }]],
  dragon_rage: [{
    p1: [{ species: "Mew", level: 50, moves: ["dragonrage"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] }]],
  // Confusion con quemadura: el autogolpe NO se reduce por quemadura (23), luego residual 14 -> 198
  confusion_burn: [{
    p1: [{ species: "Mew", level: 50, moves: ["willowisp", "confuseray", "splash"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 0, 0, 15] },
  ]],
  // Diamond Storm: self.chance 50 (+2 Def) y secondary vacio {}: comprobar tiradas consumidas y si sube Def
  diamondstorm_self_yes: [{
    p1: [{ species: "Mew", level: 50, moves: ["diamondstorm"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0, 0] }]],
  diamondstorm_self_no: [{
    p1: [{ species: "Mew", level: 50, moves: ["diamondstorm"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0, 99] }]],
  closecombat_calls: [{
    p1: [{ species: "Mew", level: 50, moves: ["closecombat"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0] }]],
  // thawsTarget: Snorlax congelado (T1 Ice Beam, frz raw 3) recibe Scald (T2) y se descongela
  scald_thaw: [{
    p1: [{ species: "Mew", level: 50, moves: ["icebeam", "scald"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0, 3] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15, 99] },
  ]],
  // Fuego a congelado: Flamethrower con secundario brn raw 0 -> el brn falla mientras esta congelado y luego se descongela
  flamethrower_frozen: [{
    p1: [{ species: "Mew", level: 50, moves: ["icebeam", "flamethrower"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0, 3] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15, 0] },
  ]],
  // M1d: multi-golpe 2-5 (Bullet Seed) y fijo (Double Kick)
  bullet_seed: [{
    p1: [{ species: "Mew", level: 50, moves: ["bulletseed"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0, 23, 15, 23, 15, 23, 15, 23, 15, 23, 15, 23, 15] }]],
  double_kick: [{
    p1: [{ species: "Mew", level: 50, moves: ["doublekick"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 23, 15] }]],
  // secondaries[]: Fire Fang (10% brn + 10% flinch) y Triple Arrows (50% Def-1 + 30% flinch; critRatio 2)
  fire_fang: [{
    p1: [{ species: "Mew", level: 50, moves: ["firefang"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0, 0] }]],
  triple_arrows: [{
    p1: [{ species: "Mew", level: 50, moves: ["triplearrows"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0, 0] }]],
  // Potencia variable
  low_kick: [{
    p1: [{ species: "Mew", level: 50, moves: ["lowkick"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  grass_knot: [{
    p1: [{ species: "Mew", level: 50, moves: ["grassknot"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  heavy_slam_big: [{
    p1: [{ species: "Snorlax", level: 50, moves: ["heavyslam"] }],
    p2: [{ species: "Mew", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  heavy_slam_small: [{
    p1: [{ species: "Mew", level: 50, moves: ["heavyslam"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  stored_power: [{
    p1: [{ species: "Mew", level: 50, moves: ["swordsdance", "storedpower"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  eruption: [{
    p1: [{ species: "Mew", level: 50, moves: ["splash", "eruption"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["tackle", "splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 23, 15] },
  ]],
  dragon_energy: [{
    p1: [{ species: "Mew", level: 50, moves: ["splash", "dragonenergy"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["tackle", "splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 23, 15] },
  ]],
  hard_press: [{
    p1: [{ species: "Mew", level: 50, moves: ["seismictoss", "hardpress"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // M1d extra: multi-golpe con secondaries[] por golpe (Double Iron Bash 2 golpes, Twineedle), KO y selfBoost
  double_iron_bash: [{
    p1: [{ species: "Mew", level: 50, moves: ["doubleironbash"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0, 23, 15, 0] }]],
  double_iron_bash_ko: [{
    p1: [{ species: "Mew", level: 50, moves: ["doubleironbash"] }],
    p2: [{ species: "Snorlax", level: 5, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0, 23, 15] }]],
  twineedle: [{
    p1: [{ species: "Mew", level: 50, moves: ["twineedle"] }],
    p2: [{ species: "Blastoise", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0, 23, 15, 0] }]],
  fire_fang_ko: [{
    p1: [{ species: "Mew", level: 50, moves: ["firefang"] }],
    p2: [{ species: "Snorlax", level: 5, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0, 0] }]],
  fire_fang_flinch_only: [{
    p1: [{ species: "Mew", level: 50, moves: ["firefang"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 99, 0] }]],
  bullet_seed_ko: [{
    p1: [{ species: "Mew", level: 50, moves: ["bulletseed"] }],
    p2: [{ species: "Snorlax", level: 5, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0, 23, 15, 23, 15, 23, 15, 23, 15, 23, 15, 23, 15] }]],
  // selfBoost (sin tirada, una vez tras el movimiento): Scale Shot (2-5 golpes; Def -1, Vel +1) y Clanging Scales (Def -1)
  scaleshot: [{
    p1: [{ species: "Mew", level: 50, moves: ["scaleshot"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 17, 23, 15, 23, 15, 23, 15, 23, 15, 23, 15] }]],
  clangingscales: [{
    p1: [{ species: "Mew", level: 50, moves: ["clangingscales"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  // Potencia variable extra
  coil_stored_power: [{
    p1: [{ species: "Mew", level: 50, moves: ["coil", "storedpower"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  power_trip: [{
    p1: [{ species: "Mew", level: 50, moves: ["swordsdance", "powertrip"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  waterspout: [{
    p1: [{ species: "Mew", level: 50, moves: ["waterspout"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  heat_crash: [{
    p1: [{ species: "Snorlax", level: 50, moves: ["heatcrash"] }],
    p2: [{ species: "Mew", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  low_kick_light: [{
    p1: [{ species: "Snorlax", level: 50, moves: ["lowkick"] }],
    p2: [{ species: "Mew", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  // M1e: precision/evasion en la tirada (Sand Attack -1 precision; Double Team +1 evasion; Sacred Sword ignora evasion)
  acc_sand_attack_hit: [{
    p1: [{ species: "Mew", level: 50, moves: ["splash", "tackle"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["sandattack", "splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [74, 23, 15] },
  ]],
  acc_sand_attack_miss: [{
    p1: [{ species: "Mew", level: 50, moves: ["splash", "tackle"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["sandattack", "splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [75] },
  ]],
  evasion_double_team_hit: [{
    p1: [{ species: "Mew", level: 50, moves: ["doubleteam", "splash"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["tackle", "splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [74, 23, 15] }]],
  evasion_double_team_miss: [{
    p1: [{ species: "Mew", level: 50, moves: ["doubleteam", "splash"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["tackle", "splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [75] }]],
  ignore_evasion_sacred_sword: [{
    p1: [{ species: "Snorlax", level: 50, moves: ["splash", "sacredsword"] }],
    p2: [{ species: "Mew", level: 50, moves: ["doubleteam", "splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [99, 23, 15] },
  ]],
  toxic_poison_user: [{
    p1: [{ species: "Ekans", level: 50, moves: ["toxic"] }],
    p2: [{ species: "Blastoise", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  toxic_normal_user: [{
    p1: [{ species: "Mew", level: 50, moves: ["toxic"] }],
    p2: [{ species: "Blastoise", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] }]],
  // multiaccuracy: Population Bomb (10 golpes), Triple Kick (10/20/30), Triple Axel (20/40/60) y boostTable por golpe
  triple_kick_full: [{
    p1: [{ species: "Mew", level: 50, moves: ["triplekick"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0, 23, 15, 0, 23, 15] }]],
  triple_kick_miss2: [{
    p1: [{ species: "Mew", level: 50, moves: ["triplekick"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 90] }]],
  triple_axel_evasion: [{
    p1: [{ species: "Snorlax", level: 50, moves: ["splash", "tripleaxel"] }],
    p2: [{ species: "Mew", level: 50, moves: ["doubleteam", "splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [66, 23, 15, 67, 23, 15, 90] },
  ]],
  population_bomb_10: [{
    p1: [{ species: "Mew", level: 50, moves: ["populationbomb"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0, 23, 15, 0, 23, 15, 0, 23, 15, 0, 23, 15, 0, 23, 15, 0, 23, 15, 0, 23, 15, 0, 23, 15, 0, 23, 15] }]],
  population_bomb_miss3: [{
    p1: [{ species: "Mew", level: 50, moves: ["populationbomb"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0, 23, 15, 90] }]],
  // callbacks M1e
  hex_plain: [{
    p1: [{ species: "Mew", level: 50, moves: ["hex"] }],
    p2: [{ species: "Blastoise", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  hex_burn: [{
    p1: [{ species: "Mew", level: 50, moves: ["willowisp", "hex"] }],
    p2: [{ species: "Blastoise", level: 50, moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  infernal_parade_plain: [{
    p1: [{ species: "Mew", level: 50, moves: ["infernalparade"] }],
    p2: [{ species: "Blastoise", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 99] }]],
  infernal_parade_burn: [{
    p1: [{ species: "Mew", level: 50, moves: ["willowisp", "infernalparade"] }],
    p2: [{ species: "Blastoise", level: 50, moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15, 99] },
  ]],
  smelling_salts_para: [{
    p1: [{ species: "Snorlax", level: 50, moves: ["thunderwave", "smellingsalts", "splash"] }],
    p2: [{ species: "Blastoise", level: 50, moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [3, 1, 23] },
  ]],
  wake_up_slap_sleep: [{
    p1: [{ species: "Mew", level: 50, moves: ["spore", "wakeupslap"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  facade_plain: [{
    p1: [{ species: "Mew", level: 50, moves: ["splash"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["facade"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  facade_burn: [{
    p1: [{ species: "Mew", level: 50, moves: ["willowisp", "splash"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["facade", "splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  flail_low_hp: [{
    p1: [{ species: "Mew", level: 50, moves: ["splash", "flail"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["seismictoss", "splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 23, 15] },
  ]],
  reversal_low_hp: [{
    p1: [{ species: "Mew", level: 50, moves: ["splash", "reversal"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["seismictoss", "splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 23, 15] },
  ]],
  crush_grip_bp: [{
    p1: [{ species: "Mew", level: 50, moves: ["seismictoss", "crushgrip"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  wring_out_bp: [{
    p1: [{ species: "Mew", level: 50, moves: ["seismictoss", "wringout"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  gyro_ball_basic: [{
    p1: [{ species: "Snorlax", level: 50, moves: ["gyroball"] }],
    p2: [{ species: "Mew", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  gyro_ball_cap: [{
    p1: [{ species: "Snorlax", level: 50, moves: ["splash", "gyroball"] }],
    p2: [{ species: "Mew", level: 50, moves: ["agility", "splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 23, 15] },
  ]],
  electro_ball_fast: [{
    p1: [{ species: "Mew", level: 50, moves: ["electroball"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  electro_ball_slow: [{
    p1: [{ species: "Snorlax", level: 50, moves: ["electroball"] }],
    p2: [{ species: "Mew", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  acrobatics_plain: [{
    p1: [{ species: "Mew", level: 50, moves: ["acrobatics"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  punishment: [{
    p1: [{ species: "Mew", level: 50, moves: ["swordsdance", "splash"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash", "punishment"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 23, 15] },
  ]],
  last_respects: [{
    p1: [{ species: "Mew", level: 5, moves: ["splash"] }, { species: "Pikachu", level: 50, moves: ["lastrespects"] }],
    p2: [{ species: "Blastoise", level: 50, moves: ["tackle", "splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "switch 2"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [0, 23, 15] },
  ]],
  rage_fist_base: [{
    p1: [{ species: "Mew", level: 50, moves: ["ragefist"] }],
    p2: [{ species: "Blastoise", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  rage_fist_hits: [{
    p1: [{ species: "Snorlax", level: 50, moves: ["splash", "ragefist"] }],
    p2: [{ species: "Mew", level: 50, moves: ["doublekick", "splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 23, 15] },
  ]],
  // Revision M1e: dano fijo tambien suma timesAttacked (Rage Fist 100 BP tras Seismic Toss)
  seismic_toss_rage_fist: [{
    p1: [{ species: "Snorlax", level: 50, moves: ["splash", "ragefist"] }],
    p2: [{ species: "Mew", level: 50, moves: ["seismictoss", "splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 23, 15] },
  ]],
  // ignoreDefensive: Sacred Sword ignora las etapas de Def del objetivo (Mew +1 Def con Coil)
  ignore_defensive_sacred_sword: [{
    p1: [{ species: "Snorlax", level: 50, moves: ["splash", "sacredsword"] }],
    p2: [{ species: "Mew", level: 50, moves: ["coil", "splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 23, 15] },
  ]],
  // Topes: Rage Fist 350 (Snorlax L100 recibe 4 Double Kick = 8 golpes) y Punishment 200 (Mew con 8 etapas positivas)
  rage_fist_cap: [{
    p1: [{ species: "Snorlax", level: 100, moves: ["splash", "ragefist"] }],
    p2: [{ species: "Mew", level: 50, moves: ["doublekick", "splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 23, 15] },
  ]],
  punishment_cap: [{
    p1: [{ species: "Snorlax", level: 50, moves: ["splash", "punishment"] }],
    p2: [{ species: "Mew", level: 50, moves: ["coil", "swordsdance", "splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 3"]], queue: [0, 23, 15] },
  ]],
  // Sin estado: Smelling Salts 70 BP y Wake-Up Slap 70 BP
  smelling_salts_plain: [{
    p1: [{ species: "Snorlax", level: 50, moves: ["smellingsalts"] }],
    p2: [{ species: "Blastoise", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  wake_up_slap_plain: [{
    p1: [{ species: "Mew", level: 50, moves: ["wakeupslap"] }],
    p2: [{ species: "Blastoise", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  // M1f: estado de turno (newlySwitched, willMove, attackedBy, hurtThisTurn, moveLastTurnResult)
  payback_t1: [{
    p1: [{ species: "Snorlax", level: 50, moves: ["payback"] }],
    p2: [{ species: "Mew", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  payback_t2: [{
    p1: [{ species: "Snorlax", level: 50, moves: ["splash", "payback"] }],
    p2: [{ species: "Mew", level: 50, moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  payback_vs_switch: [{
    p1: [{ species: "Snorlax", level: 50, moves: ["payback"] }],
    p2: [{ species: "Mew", level: 50, moves: ["splash"] }, { species: "Blastoise", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "switch 2"]], queue: [0, 23, 15] }]],
  bolt_beak_first: [{
    p1: [{ species: "Mew", level: 50, moves: ["boltbeak"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  bolt_beak_after_target_acted: [{
    p1: [{ species: "Snorlax", level: 50, moves: ["splash", "boltbeak"] }],
    p2: [{ species: "Mew", level: 50, moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  bolt_beak_vs_switch: [{
    p1: [{ species: "Mew", level: 50, moves: ["boltbeak"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }, { species: "Blastoise", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "switch 2"]], queue: [0, 23, 15] }]],
  fishious_rend_first: [{
    p1: [{ species: "Mew", level: 50, moves: ["fishiousrend"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  avalanche_plain: [{
    p1: [{ species: "Snorlax", level: 50, moves: ["avalanche"] }],
    p2: [{ species: "Mew", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  avalanche_hit: [{
    p1: [{ species: "Snorlax", level: 50, moves: ["splash", "avalanche"] }],
    p2: [{ species: "Mew", level: 50, moves: ["tackle", "splash"] }],
  }, [{ choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15, 0, 23, 15] }]],
  revenge_plain: [{
    p1: [{ species: "Snorlax", level: 50, moves: ["revenge"] }],
    p2: [{ species: "Mew", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  revenge_hit: [{
    p1: [{ species: "Snorlax", level: 50, moves: ["splash", "revenge"] }],
    p2: [{ species: "Mew", level: 50, moves: ["tackle", "splash"] }],
  }, [{ choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15, 0, 23, 15] }]],
  assurance_plain: [{
    p1: [{ species: "Snorlax", level: 50, moves: ["assurance"] }],
    p2: [{ species: "Mew", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  assurance_confusion: [{
    p1: [{ species: "Snorlax", level: 50, moves: ["confuseray", "assurance"] }],
    p2: [{ species: "Mew", level: 50, moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 15, 0, 23, 15] },
  ]],
  stomping_tantrum_after_miss: [{
    p1: [{ species: "Mew", level: 50, moves: ["stoneedge", "stompingtantrum"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [99] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  stomping_tantrum_after_hit: [{
    p1: [{ species: "Mew", level: 50, moves: ["tackle", "stompingtantrum"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  stomping_tantrum_after_flinch: [{
    p1: [{ species: "Snorlax", level: 50, moves: ["fakeout", "splash"] }],
    p2: [{ species: "Mew", level: 50, moves: ["splash", "stompingtantrum"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 23, 15] },
  ]],
  stomping_tantrum_after_status_fail: [{
    p1: [{ species: "Mew", level: 50, moves: ["toxic", "stompingtantrum"] }],
    p2: [{ species: "Registeel", level: 50, moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  stomping_tantrum_after_immune: [{
    p1: [{ species: "Mew", level: 50, moves: ["thunderwave", "stompingtantrum"] }],
    p2: [{ species: "Sandshrew", level: 50, moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  temper_flare_after_miss: [{
    p1: [{ species: "Mew", level: 50, moves: ["stoneedge", "temperflare"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [99] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  return_default: [{
    p1: [{ species: "Mew", level: 50, moves: ["return"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  return_happiness0: [{
    p1: [{ species: "Mew", level: 50, happiness: 0, moves: ["return"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  frustration_default: [{
    p1: [{ species: "Mew", level: 50, moves: ["frustration"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  frustration_happiness0: [{
    p1: [{ species: "Mew", level: 50, happiness: 0, moves: ["frustration"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  pikapapow_default: [{
    p1: [{ species: "Mew", level: 50, moves: ["pikapapow"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [23, 15] }]],
  veeveevolley_zero: [{
    p1: [{ species: "Mew", level: 50, happiness: 0, moves: ["veeveevolley"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [23, 15] }]],
  trump_card: [{
    p1: [{ species: "Mew", level: 50, moves: ["trumpcard"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [23, 15] },
  ]],
  // Revision M1f: reemplazo no queda newlySwitched en el turno siguiente; estados sin efecto cuentan como exito
  payback_after_replacement: [{
    p1: [{ species: "Snorlax", level: 50, moves: ["tackle", "payback"] }],
    p2: [{ species: "Mew", level: 5, moves: ["splash"] }, { species: "Blastoise", level: 50, moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p2", "switch 2"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  bolt_beak_vs_replacement_after_acts: [{
    p1: [{ species: "Snorlax", level: 50, moves: ["tackle", "boltbeak"] }],
    p2: [{ species: "Mew", level: 5, moves: ["splash"] }, { species: "Blastoise", level: 50, moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p2", "switch 2"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  stomping_tantrum_after_splash: [{
    p1: [{ species: "Mew", level: 50, moves: ["splash", "stompingtantrum"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  stomping_tantrum_after_status_success: [{
    p1: [{ species: "Mew", level: 50, moves: ["swordsdance", "stompingtantrum"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  stomping_tantrum_after_protect: [{
    p1: [{ species: "Mew", level: 50, moves: ["protect", "stompingtantrum"] }],
    p2: [{ species: "Snorlax", level: 50, moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  toxicthread_on_poisoned_blastoise: [{
    p1: [{ species: "Mew", level: 50, moves: ["toxic", "toxicthread", "stompingtantrum"] }],
    p2: [{ species: "Blastoise", level: 50, moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  defrost_self_thaw: [{
    p1: [{ species: "Snorlax", level: 50, moves: ["icebeam", "splash"] }],
    p2: [{ species: "Mew", level: 50, moves: ["splash", "scald"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 23, 15, 99] },
  ]],
  // M1g: habilidades (Run Away = inerte para el resto de Pokemon)
  huge_power: [{
    p1: [{ species: "Mew", level: 50, ability: "Huge Power", moves: ["tackle"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  pure_power: [{
    p1: [{ species: "Mew", level: 50, ability: "Pure Power", moves: ["tackle"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  guts_burn: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["willowisp", "splash"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Guts", moves: ["tackle", "splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  technician_low: [{
    p1: [{ species: "Mew", level: 50, ability: "Technician", moves: ["tackle"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  technician_high: [{
    p1: [{ species: "Mew", level: 50, ability: "Technician", moves: ["return"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  adaptability: [{
    p1: [{ species: "Snorlax", level: 50, ability: "Adaptability", moves: ["tackle"] }],
    p2: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  tough_claws: [{
    p1: [{ species: "Mew", level: 50, ability: "Tough Claws", moves: ["tackle"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  rock_head: [{
    p1: [{ species: "Snorlax", level: 50, ability: "Rock Head", moves: ["doubleedge"] }],
    p2: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  magic_guard: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["willowisp", "splash"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Magic Guard", moves: ["doubleedge", "splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  multiscale: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["tackle"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Multiscale", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  shadow_shield: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["tackle"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Shadow Shield", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  filter: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["thunderbolt"] }],
    p2: [{ species: "Blastoise", level: 50, ability: "Filter", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 99] }]],
  solid_rock: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["thunderbolt"] }],
    p2: [{ species: "Blastoise", level: 50, ability: "Solid Rock", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 99] }]],
  thick_fat: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["flamethrower"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Thick Fat", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 99] }]],
  fluffy_contact: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["tackle"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Fluffy", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  fluffy_fire: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["flamethrower"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Fluffy", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 99] }]],
  levitate: [{
    p1: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["earthquake"] }],
    p2: [{ species: "Mew", level: 50, ability: "Levitate", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  water_absorb: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["seismictoss", "surf"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Water Absorb", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
  ]],
  volt_absorb: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["seismictoss", "thunderbolt"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Volt Absorb", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
  ]],
  dry_skin: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["surf", "flamethrower"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Dry Skin", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15, 99] },
  ]],
  earth_eater: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["seismictoss", "earthquake"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Earth Eater", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
  ]],
  sap_sipper: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["vinewhip"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Sap Sipper", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  lightning_rod: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["thunderbolt"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Lightning Rod", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  storm_drain: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["surf"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Storm Drain", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  motor_drive: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["thunderbolt"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Motor Drive", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  wonder_guard: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["tackle", "aurasphere"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Wonder Guard", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [23, 15] },
  ]],
  ability_immunity_poison: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["toxic"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Immunity", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] }]],
  ability_limber: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["thunderwave"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Limber", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] }]],
  ability_water_veil: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["willowisp"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Water Veil", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] }]],
  ability_magma_armor: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["icebeam"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Magma Armor", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0] }]],
  ability_insomnia: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["spore"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Insomnia", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] }]],
  ability_vital_spirit: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["spore"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Vital Spirit", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] }]],
  ability_own_tempo: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["confuseray"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Own Tempo", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] }]],
  natural_cure: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["toxic", "splash"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Natural Cure", moves: ["splash"] }, { species: "Blastoise", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "switch 2"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "switch 2"]], queue: [] },
  ]],
  shed_skin_cure: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["toxic"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Shed Skin", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0] }]],
  shed_skin_fail: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["toxic"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Shed Skin", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 99] }]],
  intimidate_initial: [{
    p1: [{ species: "Snorlax", level: 50, ability: "Intimidate", moves: ["splash"] }],
    p2: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  intimidate_switch: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["splash"] }, { species: "Pikachu", level: 50, ability: "Run Away", moves: ["splash"] }],
    p2: [{ species: "Blastoise", level: 50, ability: "Run Away", moves: ["splash"] }, { species: "Snorlax", level: 50, ability: "Intimidate", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "switch 2"], ["p2", "switch 2"]], queue: [] },
  ]],
  intimidate_owntempo: [{
    p1: [{ species: "Snorlax", level: 50, ability: "Intimidate", moves: ["splash"] }],
    p2: [{ species: "Mew", level: 50, ability: "Own Tempo", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  // Revision M1g: Thousand Arrows vs Levitate/Flying, movimientos de lado/campo no disparan onTryHit,
  // Fluffy fuego+contacto, Technician con Low Kick y con Dry Skin, Volt Absorb vs Thunder Wave, Guts+Thick Fat encadenado
  thousand_arrows_levitate: [{
    p1: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["thousandarrows"] }],
    p2: [{ species: "Mew", level: 50, ability: "Levitate", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  thousand_arrows_flying: [{
    p1: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["thousandarrows"] }],
    p2: [{ species: "Pidgeot", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  spikes_earth_eater: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["spikes"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Earth Eater", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  water_sport_storm_drain: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["watersport"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Storm Drain", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  rain_dance_water_absorb: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["raindance"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Water Absorb", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  fluffy_fire_contact: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["firepunch"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Fluffy", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 99] }]],
  technician_low_kick: [{
    p1: [{ species: "Snorlax", level: 50, ability: "Technician", moves: ["lowkick"] }],
    p2: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  technician_dry_skin_flamecharge: [{
    p1: [{ species: "Mew", level: 50, ability: "Technician", moves: ["flamecharge"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Dry Skin", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 99] }]],
  volt_absorb_thunderwave: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["thunderwave"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Volt Absorb", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  guts_thick_fat: [{
    p1: [{ species: "Ursaring", level: 50, ability: "Guts", moves: ["firepunch", "splash"], evs: { atk: 20 } }],
    p2: [{ species: "Snorlax", level: 50, ability: "Thick Fat", moves: ["willowisp", "splash"], ivs: { def: 28 } }],
  }, [
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [0, 23, 0, 99] },
  ]],
  // M1h: objetos
  leftovers: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["tackle"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", item: "Leftovers", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  life_orb: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", item: "Life Orb", moves: ["tackle"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  life_orb_miss: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", item: "Life Orb", moves: ["stoneedge"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [99] }]],
  life_orb_ko: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", item: "Life Orb", moves: ["tackle"] }],
    p2: [{ species: "Snorlax", level: 5, ability: "Run Away", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  life_orb_magic_guard: [{
    p1: [{ species: "Mew", level: 50, ability: "Magic Guard", item: "Life Orb", moves: ["tackle"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  choice_band: [{
    p1: [{ species: "Snorlax", level: 50, ability: "Run Away", item: "Choice Band", moves: ["tackle"] }],
    p2: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  choice_specs: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", item: "Choice Specs", moves: ["flamethrower"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 99] }]],
  choice_scarf_order: [{
    p1: [{ species: "Snorlax", level: 50, ability: "Run Away", item: "Choice Scarf", moves: ["tackle"] }],
    p2: [{ species: "Rhydon", level: 50, ability: "Run Away", moves: ["doubleteam", "splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [75, 23, 15] }]],
  assault_vest: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["flamethrower"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", item: "Assault Vest", moves: ["tackle"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 99, 0, 23, 15] }]],
  eviolite_pikachu: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["tackle"] }],
    p2: [{ species: "Pikachu", level: 50, ability: "Run Away", item: "Eviolite", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  focus_sash: [{
    p1: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["tackle"] }],
    p2: [{ species: "Mew", level: 5, ability: "Run Away", item: "Focus Sash", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  expert_belt: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", item: "Expert Belt", moves: ["thunderbolt"] }],
    p2: [{ species: "Blastoise", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 99] }]],
  rocky_helmet: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["tackle"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", item: "Rocky Helmet", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  sitrus_berry: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["highjumpkick"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", item: "Sitrus Berry", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  lum_berry_toxic: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["toxic"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", item: "Lum Berry", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] }]],
  lum_berry_confusion: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["confuseray"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", item: "Lum Berry", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0] }]],
  // Revision M1h: Acrobatics con objeto, Baya Zidra tras retroceso/residual, Eviolite en forma NFE,
  // velocidad impar con Pa├▒uelo + paralisis (49*1.5=73 -> 36, no 37)
  acrobatics_item: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", item: "Leftovers", moves: ["acrobatics"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  eviolite_pikachu_alola: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["tackle"] }],
    p2: [{ species: "Pikachu-Alola", level: 50, ability: "Run Away", item: "Eviolite", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  sitrus_after_recoil: [{
    p1: [{ species: "Snorlax", level: 50, ability: "Run Away", item: "Sitrus Berry", moves: ["splash", "doubleedge"] }],
    p2: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["seismictoss", "splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 23, 15] },
  ]],
  sitrus_burn_residual: [{
    p1: [{ species: "Snorlax", level: 50, ability: "Run Away", item: "Sitrus Berry", moves: ["splash"] }],
    p2: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["willowisp", "seismictoss"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [0] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [0] },
  ]],
  odd_speed_scarf_para: [{
    p1: [{ species: "Snorlax", level: 50, ability: "Run Away", item: "Choice Scarf", ivs: { spe: 29 }, moves: ["splash"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", ivs: { spe: 4 }, moves: ["thunderwave", "splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
  ]],
  // ---- M1i: clima ----
  // Rain Dance (T1) y Water Gun T2..T7: lluvia activa T1..T5 (T2..T5 potenciado), T6+ normal
  rain_duration_watergun: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["raindance", "watergun"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // Sol: Flamethrower potenciado T2..T5 y normal T6..T7
  sun_duration_flamethrower: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["sunnyday", "flamethrower"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    ...[0, 0, 0, 0, 0, 0].map(() => ({ choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15, 99] })),
  ]],
  // Sol: Water Gun a la mitad (T2) y Rain: Flamethrower a la mitad (T3)
  weather_damage_modifiers: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["sunnyday", "watergun", "raindance", "flamethrower"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 4"], ["p2", "move 1"]], queue: [0, 23, 15, 99] },
  ]],
  // Mismo clima dos veces falla y Stomping Tantrum del turno siguiente dobla (150 BP)
  rain_twice_tantrum: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["raindance", "stompingtantrum"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // Arena: Mew 175 pierde 10 por turno T1..T4 y Rhydon (Tierra/Roca) es inmune; T5 y T6 ya no hay arena
  sand_residual_duration: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["sandstorm", "splash"] }],
    p2: [{ species: "Rhydon", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    ...[0, 1, 2, 3, 4].map(() => ({ choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] })),
  ]],
  // Orden residual en arena: clima (10) -> Restos (+10) -> quemadura (10)
  sand_leftovers_burn: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", item: "Leftovers", moves: ["sandstorm", "splash"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["willowisp", "splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
  ]],
  // Nieve: sin da├▒o residual y Def x1.5 a los tipo Hielo (Glalie recibe Tackle)
  snow_def_ice: [{
    p1: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["snowscape", "tackle"] }],
    p2: [{ species: "Glalie", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // Granizo: da├▒o residual 1/16 a no Hielo durante 4 fines de turno (T1..T4) y luego se va
  hail_residual_duration: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["hail", "splash"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    ...[0, 1, 2, 3, 4].map(() => ({ choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] })),
  ]],
  // Arena: Defensa Especial x1.5 a Rhydon (Roca) contra Psychic
  sand_spdef_rock: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["sandstorm", "psychic"] }],
    p2: [{ species: "Rhydon", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15, 99] },
  ]],
  // Thunder y Hurricane: lluvia = precision true (sin tirada); sol = 50
  thunder_rain_hit: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["raindance", "thunder"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [23, 15, 99] },
  ]],
  thunder_sun_hit50: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["sunnyday", "thunder"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [49, 23, 15, 99] },
  ]],
  thunder_sun_miss50: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["sunnyday", "thunder"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [50] },
  ]],
  hurricane_rain_hit: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["raindance", "hurricane"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [23, 15, 99] },
  ]],
  hurricane_sun_miss50: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["sunnyday", "hurricane"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [50] },
  ]],
  // Blizzard: 70 normal; 100% (sin tirada) en nieve y granizo
  blizzard_plain_hit70: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["blizzard"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [69, 23, 15, 99] }]],
  blizzard_snow_hit: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["snowscape", "blizzard"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [23, 15, 99] },
  ]],
  blizzard_hail_hit: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["hail", "blizzard"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [23, 15, 99] },
  ]],
  // El sol impide congelar (secundario de Ice Beam falla con raw 0)
  sun_blocks_freeze: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["sunnyday", "icebeam"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15, 0] },
  ]],
  // Hydro Steam: en sol x1.5 (no x0.5 como Agua)
  hydrosteam_sun: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["sunnyday", "hydrosteam"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // Habilidades de clima al entrar: Drizzle (cambio) -> Water Gun rival potenciado el mismo turno
  drizzle_switch: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["splash"] }, { species: "Snorlax", level: 50, ability: "Drizzle", moves: ["splash"] }],
    p2: [{ species: "Blastoise", level: 50, ability: "Run Away", moves: ["watergun"] }],
  }, [{ choices: [["p1", "switch 2"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  drought_switch: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["splash"] }, { species: "Snorlax", level: 50, ability: "Drought", moves: ["splash"] }],
    p2: [{ species: "Blastoise", level: 50, ability: "Run Away", moves: ["watergun"] }],
  }, [{ choices: [["p1", "switch 2"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  sandstream_switch: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["splash"] }, { species: "Rhydon", level: 50, ability: "Sand Stream", moves: ["splash"] }],
    p2: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [{ choices: [["p1", "switch 2"], ["p2", "move 1"]], queue: [] }]],
  snowwarning_switch: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["splash"] }, { species: "Glalie", level: 50, ability: "Snow Warning", moves: ["splash"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["tackle"] }],
  }, [{ choices: [["p1", "switch 2"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  // Dry Skin con clima: lluvia cura 1/8; sol dana 1/8
  dryskin_rain_heal: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["raindance", "seismictoss"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Dry Skin", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0] },
  ]],
  dryskin_sun_damage: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["sunnyday", "seismictoss"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Dry Skin", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0] },
  ]],
  raindish_rain_heal: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["raindance", "seismictoss"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Rain Dish", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0] },
  ]],
  icebody_hail_heal: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["hail", "seismictoss"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Ice Body", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0] },
  ]],
  solarpower_sun: [{
    p1: [{ species: "Snorlax", level: 50, ability: "Solar Power", moves: ["sunnyday", "swift"] }],
    p2: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [23, 15] },
  ]],
  hydration_rain: [{
    p1: [{ species: "Snorlax", level: 50, ability: "Hydration", moves: ["raindance", "splash"] }],
    p2: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["toxic", "splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0] },
  ]],
  // Velocidades de clima x2 (orden): Snorlax 50 pasa a 100 y va antes que Rhydon 60 solo con el clima activo
  swiftswim_order: [{
    p1: [{ species: "Snorlax", level: 50, ability: "Swift Swim", moves: ["tackle", "splash"] }],
    p2: [{ species: "Rhydon", level: 50, ability: "Run Away", moves: ["raindance", "doubleteam", "splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [76, 23, 15] },
  ]],
  chlorophyll_order: [{
    p1: [{ species: "Snorlax", level: 50, ability: "Chlorophyll", moves: ["tackle", "splash"] }],
    p2: [{ species: "Rhydon", level: 50, ability: "Run Away", moves: ["sunnyday", "doubleteam", "splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [76, 23, 15] },
  ]],
  sandrush_order: [{
    p1: [{ species: "Snorlax", level: 50, ability: "Sand Rush", moves: ["tackle", "splash"] }],
    p2: [{ species: "Rhydon", level: 50, ability: "Run Away", moves: ["sandstorm", "doubleteam", "splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [76, 23, 15] },
  ]],
  slushrush_order: [{
    p1: [{ species: "Snorlax", level: 50, ability: "Slush Rush", moves: ["tackle", "splash"] }],
    p2: [{ species: "Rhydon", level: 50, ability: "Run Away", moves: ["snowscape", "doubleteam", "splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [76, 23, 15] },
  ]],
  // Rocas de clima: Heat Rock alarga Sunny Day a 8 turnos (Agua a la mitad T2..T8, normal T9)
  heatrock_duration: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", item: "Heat Rock", moves: ["sunnyday", "watergun"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    ...[0, 1, 2, 3, 4, 5, 6, 7].map(() => ({ choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] })),
  ]],
  // Damp Rock + Drizzle: la lluvia de la habilidad tambien dura 8 turnos (T1..T8 potenciado, T9 normal)
  damp_rock_drizzle: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["splash"] }, { species: "Dragonite", level: 50, ability: "Drizzle", item: "Damp Rock", moves: ["splash"] }],
    p2: [{ species: "Blastoise", level: 50, ability: "Run Away", moves: ["watergun"] }],
  }, [
    { choices: [["p1", "switch 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    ...[0, 1, 2, 3, 4, 5, 6, 7].map(() => ({ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] })),
  ]],
  // Otras rocas (prueba de duracion 8): Icy Rock + Snow Warning, Smooth Rock + Sand Stream
  icyrock_snowwarning: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["splash"] }, { species: "Blissey", level: 50, ability: "Snow Warning", item: "Icy Rock", moves: ["splash"] }],
    p2: [{ species: "Blastoise", level: 50, ability: "Run Away", moves: ["blizzard"] }, { species: "Mew", level: 50, ability: "Run Away", moves: ["blizzard"] }],
  }, [
    { choices: [["p1", "switch 2"], ["p2", "move 1"]], queue: [23, 15, 99] },
    ...[0, 1, 2, 3].map(() => ({ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [23, 15, 99] })), // T2..T5 (5 PP)
    { choices: [["p1", "move 1"], ["p2", "switch 2"]], queue: [] }, // T6 entra Mew
    ...[0, 1].map(() => ({ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [23, 15, 99] })), // T7..T8
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [99] }, // T9: nieve terminada -> Blizzard 70% falla con raw 99
  ]],
  smoothrock_sandstream: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["splash"] }, { species: "Rhydon", level: 50, ability: "Sand Stream", item: "Smooth Rock", moves: ["splash"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [
    { choices: [["p1", "switch 2"], ["p2", "move 1"]], queue: [] },
    ...[0, 1, 2, 3, 4, 5, 6, 7].map(() => ({ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] })),
  ]],
  // Sand Force: Roca x1.3 en arena (Accelerock) y Tackle sin bonus
  sandforce_accelerock: [{
    p1: [{ species: "Rhydon", level: 50, ability: "Sand Force", moves: ["sandstorm", "accelerock", "tackle"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // Sand Veil / Snow Cloak: precision 100 -> 80 (raw 79 acierta, 80 falla)
  sandveil_accuracy: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["sandstorm", "tackle"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Sand Veil", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [79, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [80] },
  ]],
  snowcloak_accuracy: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["snowscape", "tackle"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Snow Cloak", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [79, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [80] },
  ]],
  // ---- M1i: trampas ----
  // Las 4 trampas (1 capa cada una): Blastoise entra y recibe SR + Spikes + psn (TSpikes) + Vel -1 (Web);
  // Pidgeot (Volador) solo recibe SR (x2)
  hazards_all_switch: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["stealthrock", "spikes", "toxicspikes", "stickyweb"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["splash"] }, { species: "Blastoise", level: 50, ability: "Run Away", moves: ["splash"] }, { species: "Pidgeot", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 4"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "switch 2"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "switch 3"]], queue: [] },
  ]],
  // Spikes 3 capas (4a falla) y Toxic Spikes 2 capas (3a falla): Blastoise 154 recibe 38 (6/24) y tox
  spikes_toxicspikes_max: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["spikes", "toxicspikes", "splash"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["splash"] }, { species: "Blastoise", level: 50, ability: "Run Away", moves: ["splash"] }, { species: "Pidgeot", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 3"], ["p2", "switch 2"]], queue: [] },
    { choices: [["p1", "move 3"], ["p2", "switch 3"]], queue: [] },
  ]],
  // Toxic Spikes: Gengar (Veneno) las absorbe; Registeel (Acero) las ignora; Pidgeot y Mew con Levitate no se ven afectados;
  // Snorlax (Normal) se envenena con la capa que queda
  toxicspikes_interactions: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["toxicspikes", "spikes", "splash"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["splash"] }, { species: "Gengar", level: 50, ability: "Run Away", moves: ["splash"] }, { species: "Registeel", level: 50, ability: "Run Away", moves: ["splash"] }, { species: "Pidgeot", level: 50, ability: "Run Away", moves: ["splash"] }, { species: "Mew", level: 50, ability: "Levitate", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 3"], ["p2", "switch 2"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "switch 3"]], queue: [] },
    { choices: [["p1", "move 3"], ["p2", "switch 4"]], queue: [] },
    { choices: [["p1", "move 3"], ["p2", "switch 5"]], queue: [] },
    { choices: [["p1", "move 3"], ["p2", "switch 2"]], queue: [] },
  ]],
  // Stealth Rock por tipos: Charizard 4x (153/2 -> 76), Blastoise neutro (19), Rhydon 0.5x (11), Snorlax neutro (29)
  stealthrock_types: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["stealthrock", "splash"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["splash"] }, { species: "Charizard", level: 50, ability: "Run Away", moves: ["splash"] }, { species: "Blastoise", level: 50, ability: "Run Away", moves: ["splash"] }, { species: "Rhydon", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "switch 2"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "switch 3"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "switch 4"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "switch 2"]], queue: [] },
  ]],
  // Magic Guard: SR y Spikes no le hacen dano, pero Toxic Spikes si lo envenenan y Sticky Web baja Vel
  hazards_magicguard: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["stealthrock", "spikes", "toxicspikes", "stickyweb"] }],
    p2: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["splash"] }, { species: "Snorlax", level: 50, ability: "Magic Guard", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 4"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "switch 2"]], queue: [] },
  ]],
  // Botas Ligeras: ignora todas las trampas (SR, Spikes, TSpikes, Web)
  hazards_boots: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["stealthrock", "spikes", "toxicspikes", "stickyweb"] }],
    p2: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["splash"] }, { species: "Snorlax", level: 50, ability: "Run Away", item: "Heavy-Duty Boots", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 4"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "switch 2"]], queue: [] },
  ]],
  // Defog: evasion -1 al rival y limpia las trampas de ambos lados (Snorlax entra ileso)
  defog_clears: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["stealthrock", "spikes", "defog", "splash"] }, { species: "Snorlax", level: 50, ability: "Run Away", moves: ["splash"] }],
    p2: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["stealthrock", "spikes", "splash"] }, { species: "Snorlax", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 3"], ["p2", "move 3"]], queue: [] },
    { choices: [["p1", "move 4"], ["p2", "switch 2"]], queue: [] },
    { choices: [["p1", "switch 2"], ["p2", "move 1"]], queue: [] },
  ]],
  // Defog 6 veces baja evasion hasta -6; la 7a falla y Stomping Tantrum del turno siguiente dobla (150 BP)
  defog_six_then_fail_tantrum: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["defog", "stompingtantrum"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [
    ...Array.from({ length: 6 }, () => ({ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] })),
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // Rapid Spin: golpea (Normal 50, Vel +1 propio) y limpia las trampas del lado del usuario; luego Mew entra ileso
  rapidspin_clears: [{
    p1: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["rapidspin", "splash"] }, { species: "Mew", level: 50, ability: "Run Away", moves: ["splash"] }],
    p2: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["stealthrock", "spikes", "splash"] }],
  }, [
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 3"]], queue: [0, 23, 15, 0] },
    { choices: [["p1", "switch 2"], ["p2", "move 3"]], queue: [] },
  ]],
  // Rapid Spin debilita al objetivo (Mew L5) y aun asi limpia las trampas
  rapidspin_ko_clears: [{
    p1: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["rapidspin", "splash"] }, { species: "Mew", level: 50, ability: "Run Away", moves: ["splash"] }],
    p2: [{ species: "Mew", level: 5, ability: "Run Away", moves: ["stealthrock", "spikes", "splash"] }, { species: "Blastoise", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 3"]], queue: [0, 23, 15, 0] },
    { choices: [["p2", "switch 2"]], queue: [] },
    { choices: [["p1", "switch 2"], ["p2", "move 1"]], queue: [] },
  ]],
  // Rapid Spin contra Fantasma (inmune a Normal): falla, no hay boost ni limpieza y Mew entra con SR
  rapidspin_ghost: [{
    p1: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["rapidspin", "splash"] }, { species: "Mew", level: 50, ability: "Run Away", moves: ["splash"] }],
    p2: [{ species: "Gengar", level: 50, ability: "Run Away", moves: ["stealthrock", "splash"] }],
  }, [
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "switch 2"], ["p2", "move 2"]], queue: [] },
  ]],
  // Lideres con habilidad de clima: el mas rapido (Blastoise Drizzle 98) pone lluvia y luego el lento (Snorlax Drought 50) la sustituye por sol
  weather_leads_order: [{
    p1: [{ species: "Snorlax", level: 50, ability: "Drought", moves: ["watergun"] }],
    p2: [{ species: "Blastoise", level: 50, ability: "Drizzle", moves: ["watergun"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0, 23, 15] }]],
  // Entrada con trampa + habilidad de clima: primero Stealth Rock y despues Sand Stream; al final del turno arena a ambos
  hazard_then_weather_ability: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["stealthrock", "splash"] }],
    p2: [{ species: "Blastoise", level: 50, ability: "Run Away", moves: ["splash"] }, { species: "Snorlax", level: 50, ability: "Sand Stream", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "switch 2"]], queue: [] },
  ]],
  // ---- M1i revisi├│n: casos borde verificados contra Showdown ----
  // Clima + objeto en SpD/Def: el clima (prioridad 10) hace modify inmediato y el objeto (Eviolite/Chaleco, chainModify)
  // se aplica despues sobre el valor ya modificado. Snipe Shot (Agua 80 especial) de Starmie a Rhydon en arena.
  sand_eviolite_spdef: [{
    p1: [{ species: "Starmie", level: 50, ability: "Run Away", moves: ["sandstorm", "snipeshot"] }],
    p2: [{ species: "Rhydon", level: 50, ability: "Run Away", item: "Eviolite", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  sand_assaultvest_spdef: [{
    p1: [{ species: "Starmie", level: 50, ability: "Run Away", moves: ["sandstorm", "snipeshot"] }],
    p2: [{ species: "Rhydon", level: 50, ability: "Run Away", item: "Assault Vest", moves: ["tackle"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15, 0, 23, 15] },
  ]],
  // Sand Veil + multiaccuracy (Triple Axel 90): golpe 1 con etapas truncadas; golpes >1 con tabla sin truncar y
  // ModifyAccuracy despues (solo si el resultado es entero). Evasion +1: 90/(4/3)=67.5 -> sin ModifyAccuracy (67 acierta, 68 falla).
  sandveil_tripleaxel_eva1_hit67: [{
    p1: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["sandstorm", "tripleaxel"] }],
    p2: [{ species: "Mew", level: 50, ability: "Sand Veil", moves: ["doubleteam", "splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 23, 15, 67, 23, 15, 67, 23, 15] },
  ]],
  sandveil_tripleaxel_eva1_miss68: [{
    p1: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["sandstorm", "tripleaxel"] }],
    p2: [{ species: "Mew", level: 50, ability: "Sand Veil", moves: ["doubleteam", "splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 23, 15, 68] },
  ]],
  // Evasion +2: 90/(5/3)=54 entero -> ModifyAccuracy 54 -> 43 (42 acierta, 43 falla)
  sandveil_tripleaxel_eva2_hit42: [{
    p1: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["sandstorm", "tripleaxel", "splash"] }],
    p2: [{ species: "Mew", level: 50, ability: "Sand Veil", moves: ["doubleteam", "splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 23, 15, 42, 23, 15, 42, 23, 15] },
  ]],
  sandveil_tripleaxel_eva2_miss43: [{
    p1: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["sandstorm", "tripleaxel", "splash"] }],
    p2: [{ species: "Mew", level: 50, ability: "Sand Veil", moves: ["doubleteam", "splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 23, 15, 43] },
  ]],
  // Snow Cloak sin etapas: golpes >1 90 -> ModifyAccuracy 72 entero -> raw 71 acierta, 72 falla
  snowcloak_tripleaxel_hit71: [{
    p1: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["snowscape", "tripleaxel"] }],
    p2: [{ species: "Mew", level: 50, ability: "Snow Cloak", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15, 71, 23, 15, 71, 23, 15] },
  ]],
  snowcloak_tripleaxel_miss72: [{
    p1: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["snowscape", "tripleaxel"] }],
    p2: [{ species: "Mew", level: 50, ability: "Snow Cloak", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15, 72] },
  ]],
  // Baya Zidra (Update de Showdown): no salta entre trampas. Volcarona 110/160 con SR (80) + Spikes 3 (40) entra y cae sin comer baya.
  sitrus_hazards_ko: [{
    p1: [{ species: "Jolteon", level: 50, ability: "Run Away", moves: ["seismictoss", "stealthrock", "spikes", "splash"] }],
    p2: [{ species: "Volcarona", level: 50, ability: "Run Away", item: "Sitrus Berry", moves: ["splash"] }, { species: "Snorlax", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 4"], ["p2", "switch 2"]], queue: [] },
    { choices: [["p1", "move 4"], ["p2", "switch 2"]], queue: [] },
  ]],
  // Con solo SR: Volcarona 110 -> 30 tras SR y despues Update come Baya Zidra y cura 40 -> 70
  sitrus_hazards_sr_only: [{
    p1: [{ species: "Jolteon", level: 50, ability: "Run Away", moves: ["seismictoss", "stealthrock", "splash", "spikes"] }],
    p2: [{ species: "Volcarona", level: 50, ability: "Run Away", item: "Sitrus Berry", moves: ["splash"] }, { species: "Snorlax", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 3"], ["p2", "switch 2"]], queue: [] },
    { choices: [["p1", "move 3"], ["p2", "switch 2"]], queue: [] },
  ]],
  // Reemplazo simultaneo con Sticky Web en el lado de p1: orden de habilidades con la velocidad ANTES de las trampas
  // (Rhydon 60 > Snorlax 50): Web (-1 Vel) -> Drizzle (lluvia) -> Drought (sol). Gana sol.
  replacement_web_weather_order: [{
    p1: [{ species: "Magikarp", level: 5, ability: "Run Away", moves: ["splash"] }, { species: "Rhydon", level: 50, ability: "Drizzle", moves: ["splash"] }],
    p2: [{ species: "Mew", level: 5, ability: "Run Away", moves: ["stickyweb", "explosion"] }, { species: "Snorlax", level: 50, ability: "Drought", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [0, 23, 15] },
    { choices: [["p1", "switch 2"], ["p2", "switch 2"]], queue: [] },
  ]],
  // Minimo 1 en dano/curacion de clima con maxPS < 16 (nivel 1): Mew L1 (13 PS) y Snorlax L1 (14 PS) en arena pierden 1 por tick
  lowhp_weather_min1: [{
    p1: [{ species: "Mew", level: 1, ability: "Run Away", moves: ["sandstorm", "splash"] }],
    p2: [{ species: "Snorlax", level: 1, ability: "Run Away", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    ...[0, 1, 2, 3].map(() => ({ choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] })),
  ]],
  // Rain Dish con maxPS 14: Tackle de Mew L1 lo deja a 11 y la lluvia cura 1 (maxPS/16 = 0 -> minimo 1) -> 12
  lowhp_raindish_min1: [{
    p1: [{ species: "Mew", level: 1, ability: "Run Away", moves: ["raindance", "tackle"] }],
    p2: [{ species: "Snorlax", level: 1, ability: "Rain Dish", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // ---- Revisi├│n de paridad (arn├®s aleatorio): bugs reales corregidos ----
  // Eficacia de tipos: Snorlax Ice Shard a Charizard (Hielo vs Fuego x0.5 y vs Volador x2 = neutro exacto): 23 de dano
  type_mod_iceshard_charizard: [{
    p1: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["iceshard"] }],
    p2: [{ species: "Charizard", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 6] }]],
  // Cr├¡tico ignora la Def +2 del rival (Snorlax Iron Defense): Mew Tackle cr├¡tico -> 33 (235 -> 202; sin ignorar ser├¡a 17)
  crit_ignores_def_boost: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["splash", "tackle"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["irondefense", "splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 0, 15] },
  ]],
  // Cr├¡tico ignora el Atk -1 del atacante (Growl de Snorlax): Mew Tackle cr├¡tico -> 33 (235 -> 202; sin ignorar 22)
  crit_ignores_neg_atk: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["splash", "tackle"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["growl", "splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 0, 15] },
  ]],
  // El rival rapido cae por retroceso+Casco antes de que el lento use un movimiento de campo: Sunny Day se resuelve igual
  sunnyday_after_fast_recoil_ko: [{
    p1: [{ species: "Snorlax", level: 50, ability: "Run Away", item: "Rocky Helmet", moves: ["sunnyday", "splash"] }],
    p2: [{ species: "Shedinja", level: 50, ability: "Run Away", moves: ["doubleedge", "splash"] }, { species: "Snorlax", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  // selfBoost no se aplica si el movimiento debilita (Mew Scale Shot KO a Snorlax L5): Mew sin cambios de etapas
  scaleshot_ko_selfboost: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["scaleshot"] }],
    p2: [{ species: "Snorlax", level: 5, ability: "Run Away", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  // El ultimo Pokemon de p1 cae por granizo y aun asi el rival recibe su tick de granizo antes de cerrar el combate
  hail_tick_after_last_mon_faints: [{
    p1: [{ species: "Shedinja", level: 50, ability: "Run Away", moves: ["hail"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  // Stealth Rock repetido falla y Stomping Tantrum del turno siguiente dobla (150 BP)
  stealthrock_twice_tantrum: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["stealthrock", "stompingtantrum"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],

  // ---- M1j: terreno ----
  // Mismo terreno falla (sin RNG); Stomping Tantrum del turno siguiente dobla (150 BP: Snorlax 235 -> 155)
  m1j_terrain_same_fail_tantrum: [{
    p1: [m1j("Mew", ["electricterrain", "stompingtantrum", "splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // Otro terreno sustituye y reinicia duracion: EV T1 (termina T5), Grassy T3 (termina T7)
  m1j_terrain_overwrite_expire: [{
    p1: [m1j("Mew", ["electricterrain", "grassyterrain", "splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    ...[0, 1, 2, 3, 4].map(() => ({ choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [] })),
  ]],
  // Habilidades Surge al entrar: Blastoise (Electric Surge, 98) y Snorlax (Grassy Surge + Terrain Extender, 50):
  // el lento sustituye -> Grassy Terrain 8 turnos (termina T8)
  m1j_terrain_surge_leads_extender: [{
    p1: [m1jMon("Snorlax", "Grassy Surge", "Terrain Extender", ["splash"])],
    p2: [m1jMon("Blastoise", "Electric Surge", undefined, ["splash"])],
  }, [
    ...[0, 1, 2, 3, 4, 5, 6, 7].map(() => ({ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] })),
  ]],
  // Electric Surge con el mismo terreno activo no reinicia la duracion (EV puesto en T1 termina en T5)
  m1j_terrain_surge_same_no_reset: [{
    p1: [m1j("Mew", ["electricterrain", "splash"]), m1jMon("Raichu", "Electric Surge", undefined, ["splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "switch 2"], ["p2", "move 1"]], queue: [] },
    ...[0, 1, 2, 3].map(() => ({ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] })),
  ]],
  // Terrain Extender en el movimiento: EV T1 dura 8 turnos (termina T8)
  m1j_terrain_extender_move: [{
    p1: [m1jMon("Mew", "Run Away", "Terrain Extender", ["electricterrain", "splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    ...[0, 1, 2, 3, 4, 5, 6, 7].map((i) => ({ choices: [["p1", i === 0 ? "move 1" : "move 2"], ["p2", "move 1"]], queue: [] })),
  ]],
  // Electric Terrain: Spore bloqueado a grounded (sin tirada de duracion), permitido a Pidgeot volador;
  // Thunderbolt de Mew grounded con boost x1.3
  m1j_electric_terrain_sleep: [{
    p1: [m1j("Mew", ["electricterrain", "spore", "thunderbolt", "splash"])],
    p2: [m1j("Snorlax", ["splash"]), m1j("Pidgeot", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [0, 23, 15, 99] },
    { choices: [["p1", "move 4"], ["p2", "switch 2"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 0] },
  ]],
  // Misty Terrain: Toxic y Confusion bloqueados a grounded (sin RNG de duracion), Dragon Pulse x0.5;
  // Pidgeot (no grounded) recibe Toxic y Dragon Pulse normal
  m1j_misty_terrain: [{
    p1: [m1j("Mew", ["mistyterrain", "toxic", "confuseray", "dragonpulse"])],
    p2: [m1j("Snorlax", ["splash"]), m1j("Pidgeot", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 4"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "switch 2"]], queue: [0] },
    { choices: [["p1", "move 4"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // Psychic Surge al inicio: Fake Out y Quick Attack bloqueados sin tiradas y cuentan como fallo (Stomping 150 BP -> 62)
  m1j_psychic_terrain_priority: [{
    p1: [m1jMon("Mew", "Psychic Surge", undefined, ["splash"])],
    p2: [m1j("Snorlax", ["fakeout", "quickattack", "stompingtantrum", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 3"]], queue: [0, 23, 15] },
  ]],
  // Psychic Terrain bloquea al objetivo grounded aunque el atacante sea volador; Mew grounded si golpea a Pidgeot volador
  m1j_psychic_terrain_airborne: [{
    p1: [m1jMon("Mew", "Psychic Surge", undefined, ["quickattack", "splash"])],
    p2: [m1j("Pidgeot", ["quickattack", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // Psychic Terrain boost x1.3 a movimientos Psiquicos de atacante grounded (Psychic con STAB) y caduca en T5
  m1j_psychic_terrain_boost: [{
    p1: [m1jMon("Mew", "Psychic Surge", undefined, ["psychic", "splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 99] },
    ...[0, 1, 2, 3].map(() => ({ choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] })),
  ]],
  // Grassy Terrain: Earthquake a la mitad, Energy Ball x1.3, curacion 1/16 antes de Restos y tambien el ultimo turno (T5)
  m1j_grassy_heal_and_moves: [{
    p1: [m1j("Mew", ["grassyterrain", "swordsdance", "earthquake", "energyball"])],
    p2: [m1jMon("Snorlax", "Run Away", "Leftovers", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 4"], ["p2", "move 1"]], queue: [0, 23, 15, 99] },
    { choices: [["p1", "move 4"], ["p2", "move 1"]], queue: [0, 23, 15, 99] },
    { choices: [["p1", "move 4"], ["p2", "move 1"]], queue: [0, 23, 15, 99] },
  ]],
  // Grassy Terrain con maxPS 14: Tackle deja a Snorlax a 12 y la curacion es minimo 1 -> 13
  m1j_grassy_lowhp_min1: [{
    p1: [m1jMon("Mew", "Run Away", undefined, ["grassyterrain", "tackle"], { level: 1 })],
    p2: [m1jMon("Snorlax", "Run Away", undefined, ["splash"], { level: 1 })],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // Grassy Terrain no cura a Pidgeot (volador)
  m1j_grassy_grounded_only: [{
    p1: [m1j("Mew", ["grassyterrain", "tackle"])],
    p2: [m1j("Pidgeot", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // Semillas: al poner el terreno (TerrainChange) las consumen ambos activos (Mew Electric Seed, Snorlax Grassy Seed);
  // al cambiar a Pidgeot (volador) con Grassy activo no se consume; al poner Electric Terrain la consume tambien (sin grounded)
  m1j_seeds_terrain_change: [{
    p1: [m1jMon("Mew", "Run Away", "Electric Seed", ["electricterrain", "splash"])],
    p2: [m1jMon("Snorlax", "Run Away", "Grassy Seed", ["grassyterrain", "splash"]), m1jMon("Pidgeot", "Run Away", "Electric Seed", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "switch 2"]], queue: [] },
  ]],
  // Semilla al entrar: Raichu (Electric Surge, 130) y Pidgeot @Electric Seed (121) cambian; Electric Surge pone terreno
  // antes de que Pidgeot pise Stealth Rock y luego la semilla se consume tras las trampas
  m1j_seed_entry_and_surge: [{
    p1: [m1j("Mew", ["stealthrock", "splash"]), m1jMon("Raichu", "Electric Surge", undefined, ["splash"])],
    p2: [m1j("Snorlax", ["splash"]), m1jMon("Pidgeot", "Run Away", "Electric Seed", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "switch 2"], ["p2", "switch 2"]], queue: [] },
  ]],
  // Semilla con Def ya a +6: se consume igualmente y el boost no cambia (def 6)
  m1j_seed_max_boost: [{
    p1: [m1j("Mew", ["electricterrain", "splash"])],
    p2: [m1jMon("Snorlax", "Run Away", "Electric Seed", ["irondefense", "splash"])],
  }, [
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
  ]],
  // Rising Voltage: 70 BP sin terreno (Snorlax 210), x2 + x1.3 vs grounded (147), sin x2 vs Pidgeot volador (66)
  m1j_rising_voltage: [{
    p1: [m1j("Mew", ["electricterrain", "risingvoltage", "splash"])],
    p2: [m1j("Snorlax", ["splash"]), m1j("Pidgeot", ["splash"])],
  }, [
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "switch 2"]], queue: [0, 23, 15] },
  ]],
  // Expanding Force: 80 BP sin terreno (193), x1.3 terreno x1.5 movimiento en Psychic Terrain (111)
  m1j_expanding_force: [{
    p1: [m1j("Mew", ["psychicterrain", "expandingforce", "splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // Terrain Pulse: sin terreno Normal 50 BP (Snorlax 217), Electrico y Herboso 100 BP y x1.3 (172 y 155)
  m1j_terrain_pulse: [{
    p1: [m1j("Mew", ["terrainpulse", "electricterrain", "grassyterrain", "splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // Terrain Pulse Psiquico (100 BP x1.3 y STAB) y Hada (100 BP sin boost)
  m1j_terrain_pulse_psymist: [{
    p1: [m1j("Mew", ["terrainpulse", "psychicterrain", "mistyterrain", "splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // Terrain Pulse con usuario volador: no dobla potencia ni cambia de tipo (sigue Normal 50 BP: Mew 153)
  m1j_terrain_pulse_flying: [{
    p1: [m1j("Mew", ["electricterrain", "splash"])],
    p2: [m1j("Pidgeot", ["terrainpulse", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // Atacante volador no recibe el boost x1.3 de Electric Terrain (Pidgeot Thunderbolt a Mew)
  m1j_terrain_flying_attacker: [{
    p1: [m1j("Mew", ["electricterrain", "splash"])],
    p2: [m1j("Pidgeot", ["thunderbolt", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15, 99] },
  ]],
  // Misty Explosion en Misty Terrain: 100 BP x1.5 (Snorlax 183); el usuario cae por selfdestruct (Mew fnt)
  m1j_misty_explosion: [{
    p1: [m1j("Mew", ["mistyterrain", "mistyexplosion"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // Misty Explosion sin terreno: 100 BP (Snorlax 200)
  m1j_misty_explosion_no_terrain: [{
    p1: [m1j("Mew", ["mistyexplosion"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // Grassy Glide: sin terreno Blastoise (98) va antes que Snorlax (50); con Grassy Terrain Snorlax (+1 prioridad) va antes
  m1j_grassy_glide_priority: [{
    p1: [m1j("Blastoise", ["grassyterrain", "tackle", "splash"])],
    p2: [m1j("Snorlax", ["grassyglide", "splash"])],
  }, [
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15, 0, 23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15, 0, 23, 15] },
  ]],
  // Grassy Glide con usuario volador (Pidgey, 81 < Mew 120) no gana prioridad: Mew Tackle va primero
  m1j_grassy_glide_flying: [{
    p1: [m1j("Mew", ["grassyterrain", "tackle", "splash"])],
    p2: [m1j("Pidgey", ["grassyglide", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15, 0, 23, 15] },
  ]],
  // Steel Roller: falla sin terreno (sin tirada; Stomping Tantrum siguiente dobla: Snorlax 155); con terreno golpea 130 BP
  // y lo limpia antes del residual; contra Shedinja (Wonder Guard) es inmune y deja el terreno
  m1j_steel_roller: [{
    p1: [m1j("Mew", ["steelroller", "grassyterrain", "stompingtantrum", "splash"])],
    p2: [m1j("Snorlax", ["splash"]), m1jMon("Shedinja", "Wonder Guard", undefined, ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "switch 2"]], queue: [] },
  ]],
  // Steel Roller debilita a Blastoise L5 y aun asi limpia el terreno
  m1j_steel_roller_ko: [{
    p1: [m1j("Mew", ["grassyterrain", "steelroller"])],
    p2: [m1jMon("Blastoise", "Run Away", undefined, ["splash"], { level: 5 })],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // Psyblade: 80 BP sin terreno (Mew 158); x1.5 en Electric Terrain (Mew 133); tambien con usuario volador (Pidgeot: Mew 114)
  m1j_psyblade: [{
    p1: [m1j("Mew", ["electricterrain", "splash"])],
    p2: [m1j("Snorlax", ["psyblade", "splash"]), m1j("Pidgeot", ["psyblade"])],
  }, [
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "switch 2"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // Magnitude: Random(100) antes de precision (raw 0 -> 10 BP: Snorlax 229); en Grassy Terrain 150 BP x0.5 -> 40 de dano;
  // Bulldoze 60 BP x0.5 y baja Vel -1
  m1j_magnitude_bulldoze: [{
    p1: [m1j("Mew", ["grassyterrain", "magnitude", "bulldoze"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 0, 23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [99, 0, 23, 15] },
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [0, 23, 15, 0] },
  ]],

  // ---- M1j: pantallas ----
  // Reflect (fisico x0.5) y Light Screen (especial x0.5): repetir falla; Reflect termina en T5 y LS en T7
  m1j_screens_reflect_lightscreen: [{
    p1: [m1j("Mew", ["reflect", "lightscreen", "splash"])],
    p2: [m1j("Snorlax", ["tackle", "hypervoice", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 3"], ["p2", "move 2"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // Critico ignora Reflect (Tackle critico 39: Mew 163 -> 124)
  m1j_screen_crit: [{
    p1: [m1j("Mew", ["reflect", "splash"])],
    p2: [m1j("Snorlax", ["tackle", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 0, 15] },
  ]],
  // Aurora Veil: falla sin nieve/hail; en nieve reduce fisico y especial; repetir falla; Brick Break la rompe antes del dano
  m1j_aurora_veil: [{
    p1: [m1j("Mew", ["snowscape", "auroraveil", "splash"])],
    p2: [m1j("Snorlax", ["tackle", "hypervoice", "brickbreak", "splash"])],
  }, [
    { choices: [["p1", "move 2"], ["p2", "move 4"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 3"], ["p2", "move 3"]], queue: [0, 23, 15] },
  ]],
  // Aurora Veil funciona con granizo (Hail)
  m1j_aurora_veil_hail: [{
    p1: [m1j("Mew", ["auroraveil", "splash"])],
    p2: [m1j("Snorlax", ["hail", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
  ]],
  // Reflect + Aurora Veil coexisten sin apilar: fisico x0.5 (Tackle 12), especial x0.5 (Hyper Voice 18, AV);
  // Brick Break rompe ambas antes del dano (15)
  m1j_screens_reflect_av: [{
    p1: [m1j("Mew", ["snowscape", "reflect", "auroraveil", "splash"])],
    p2: [m1j("Snorlax", ["tackle", "hypervoice", "brickbreak", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 4"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 4"]], queue: [] },
    { choices: [["p1", "move 3"], ["p2", "move 4"]], queue: [] },
    { choices: [["p1", "move 4"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 4"], ["p2", "move 2"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 4"], ["p2", "move 3"]], queue: [0, 23, 15] },
  ]],
  // Light Clay: Reflect (T2), Light Screen (T3) y Aurora Veil (T4) duran 8 turnos (terminan T9, T10, T11);
  // Mew pasa a Pikachu en T5 (sin empate de velocidad con Snorlax) para no repetir movimientos
  m1j_screens_lightclay: [{
    p1: [m1jMon("Mew", "Run Away", "Light Clay", ["snowscape", "reflect", "lightscreen", "auroraveil"]), m1j("Pikachu", ["splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 4"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "switch 2"], ["p2", "move 1"]], queue: [] },
    ...[0, 1, 2, 3, 4, 5].map(() => ({ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] })),
  ]],
  // Brick Break y Psychic Fangs rompen Reflect + Light Screen antes del dano
  m1j_screens_break: [{
    p1: [m1j("Mew", ["reflect", "lightscreen", "splash"])],
    p2: [m1j("Snorlax", ["brickbreak", "psychicfangs", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 3"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 3"]], queue: [] },
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 3"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 3"]], queue: [] },
    { choices: [["p1", "move 3"], ["p2", "move 2"]], queue: [0, 23, 15] },
  ]],
  // Brick Break que falla por precision (evasion +1, raw 99) no rompe Reflect; contra Gengar (Fantasma, inmune a Lucha) tampoco
  m1j_brickbreak_miss_immune: [{
    p1: [m1j("Mew", ["reflect", "doubleteam", "splash"]), m1j("Gengar", ["splash"])],
    p2: [m1j("Snorlax", ["brickbreak", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [99] },
    { choices: [["p1", "switch 2"], ["p2", "move 1"]], queue: [] },
  ]],
  // Raging Bull de Tauros-Paldea-Combat (tipo Lucha) rompe Reflect + Light Screen antes del dano (Blastoise 154 -> 99)
  m1j_raging_bull: [{
    p1: [m1j("Blastoise", ["reflect", "lightscreen", "splash"])],
    p2: [m1j("Tauros-Paldea-Combat", ["ragingbull", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // Defog quita Reflect/Light Screen/Aurora Veil y trampas del lado rival, la trampa propia y limpia el terreno;
  // Defog con evasion -6 y solo Reflect/trampas/terreno falla (Stomping Tantrum dobla) pero limpia pantallas/terreno
  m1j_defog_removes_screens_and_terrain: [{
    p1: [m1j("Mew", ["stealthrock", "defog", "electricterrain", "splash"])],
    p2: [m1j("Snorlax", ["reflect", "lightscreen", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 4"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 3"]], queue: [] },
    { choices: [["p1", "move 3"], ["p2", "move 3"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 3"]], queue: [] },
  ]],
  m1j_defog_fail_cases: [{
    p1: [m1j("Mew", ["defog", "stompingtantrum", "electricterrain", "splash"])],
    p2: [m1j("Snorlax", ["reflect", "splash"])],
  }, [
    ...[0, 1, 2, 3, 4, 5].map(() => ({ choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] })),
    { choices: [["p1", "move 4"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 3"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 23, 15] },
  ]],
  // Defog no quita las pantallas propias (Reflect de p1 sigue); quita las del rival y trampas de ambos lados
  m1j_defog_own_screens: [{
    p1: [m1j("Mew", ["reflect", "stealthrock", "defog", "splash"])],
    p2: [m1j("Snorlax", ["stealthrock", "reflect", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 3"], ["p2", "move 3"]], queue: [] },
  ]],

  // ---- M1j: Chilly Reception ----
  // Mas rapido (Blastoise 98 > Snorlax 50): pone nieve y pausa pidiendo cambio; Pikachu entra y recibe Tackle (110 -> 59)
  m1j_chilly_faster_pivot: [{
    p1: [m1j("Blastoise", ["chillyreception", "splash"]), m1j("Pikachu", ["splash"]), m1j("Snorlax", ["splash"])],
    p2: [m1j("Snorlax", ["tackle", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "switch 2"]], queue: [0, 23, 15] },
  ]],
  // Mas lento (Slowbro 50? Rhydon 60): Rhydon pega primero (Slowbro 152), luego Chilly pide cambio; Pikachu entra y termina el turno
  m1j_chilly_slower_pivot: [{
    p1: [m1j("Slowbro", ["chillyreception", "splash"]), m1j("Pikachu", ["splash"])],
    p2: [m1j("Rhydon", ["tackle", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "switch 2"]], queue: [] },
  ]],
  // Pivote contra trampas: Pikachu entra con Stealth Rock (110 -> 97) y luego recibe Tackle (46)
  m1j_chilly_hazards: [{
    p1: [m1j("Blastoise", ["chillyreception", "splash"]), m1j("Pikachu", ["splash"])],
    p2: [m1j("Snorlax", ["stealthrock", "tackle", "splash"])],
  }, [
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "switch 2"]], queue: [0, 23, 15] },
  ]],
  // Chilly Reception con Icy Rock (8 turnos) y Pikachu con Snow Warning al entrar: misma nieve, no reinicia (termina T8)
  m1j_chilly_icyrock_snowwarning: [{
    p1: [m1jMon("Blastoise", "Run Away", "Icy Rock", ["chillyreception", "splash"]), m1jMon("Pikachu", "Snow Warning", undefined, ["splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "switch 2"]], queue: [] },
    ...[0, 1, 2, 3, 4, 5, 6, 7].map(() => ({ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] })),
  ]],
  // Chilly Reception con nieve ya activa y banca: el clima falla pero autoconmuta igual (sin fallo)
  m1j_chilly_snow_already: [{
    p1: [m1j("Blastoise", ["chillyreception", "snowscape", "splash"]), m1j("Pikachu", ["splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "switch 2"]], queue: [] },
  ]],
  // Sin banca: nieve no activa -> pone nieve y no cambia (exito); Stomping normal; con nieve ya activa -> falla y Stomping dobla
  m1j_chilly_nobench: [{
    p1: [m1j("Blastoise", ["chillyreception", "stompingtantrum"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],

  // ---- M1k: Mega/Primal/Ultra (gen9nationaldexag) ----
  m1k_mega_order: [{
    p1: [m1jMon("Beedrill", "Swarm", "Beedrillite", ["splash"])],
    p2: [m1j("Mew", ["splash"])],
  }, [{ choices: [["p1", "move 1 mega"], ["p2", "move 1"]], queue: [] }], "gen9nationaldexag"],
  m1k_mega_order_control: [{
    p1: [m1jMon("Beedrill", "Swarm", "Beedrillite", ["splash"])],
    p2: [m1j("Mew", ["splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }], "gen9nationaldexag"],
  m1k_mega_stats_garchomp: [{
    p1: [m1jMon("Garchomp", "Sand Veil", "Garchompite", ["dragonclaw", "splash"])],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["tackle", "splash"], evs: { atk: 252 } }],
  }, [
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 15, 15] },
    { choices: [["p1", "move 1 mega"], ["p2", "move 2"]], queue: [0, 23, 15] },
  ], "gen9nationaldexag"],
  m1k_mega_manectric: [{
    p1: [m1jMon("Manectric", "Static", "Manectite", ["splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [{ choices: [["p1", "move 1 mega"], ["p2", "move 1"]], queue: [] }], "gen9nationaldexag"],
  m1k_mega_charizard_y: [{
    p1: [{ species: "Charizard", level: 50, ability: "Blaze", item: "Charizardite Y", moves: ["flamethrower", "splash"], evs: { spa: 252 } }],
    p2: [m1j("Snorlax", ["splash"])],
  }, [{ choices: [["p1", "move 1 mega"], ["p2", "move 1"]], queue: [0, 23, 15, 99] }], "gen9nationaldexag"],
  m1k_mega_rayquaza: [{
    p1: [m1jMon("Rayquaza", "Air Lock", "", ["dragonascent", "splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [{ choices: [["p1", "move 2 mega"], ["p2", "move 1"]], queue: [] }], "gen9nationaldexag"],
  m1k_ultra_burst: [{
    p1: [m1jMon("Necrozma-Dusk-Mane", "Prism Armor", "Ultranecrozium Z", ["splash", "photongeyser"])],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["splash"], evs: { hp: 252, spe: 4 } }],
  }, [
    { choices: [["p1", "move 1 ultra"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2 zmove"], ["p2", "move 1"]], queue: [23, 15] },
  ], "gen9nationaldexag"],
  m1k_primal_groudon_sr: [{
    p1: [m1j("Mew", ["splash"]), m1jMon("Groudon", "Drought", "Red Orb", ["splash"]), m1jMon("Beedrill", "Swarm", "Beedrillite", ["splash"])],
    p2: [m1j("Snorlax", ["stealthrock", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "switch 2"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "switch 3"], ["p2", "move 2"]], queue: [] },
  ], "gen9nationaldexag"],
  m1k_primal_desolate_land: [{
    p1: [m1jMon("Groudon", "Drought", "Red Orb", ["splash"])],
    p2: [{ species: "Kyogre", level: 50, ability: "Drizzle", moves: ["originpulse"], evs: { spe: 4 } }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }], "gen9nationaldexag"],

  // ---- M1k: Teracristalizacion ----
  m1k_tera_charizard_none: [{
    p1: [{ species: "Charizard", level: 50, ability: "Run Away", moves: ["flamethrower"], evs: { spa: 252 } }],
    p2: [m1j("Snorlax", ["splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 99] }], "gen9nationaldexag"],
  m1k_tera_charizard_fire: [{
    p1: [{ species: "Charizard", level: 50, ability: "Run Away", teraType: "Fire", moves: ["flamethrower"], evs: { spa: 252 } }],
    p2: [m1j("Snorlax", ["splash"])],
  }, [{ choices: [["p1", "move 1 terastallize"], ["p2", "move 1"]], queue: [0, 23, 15, 99] }], "gen9nationaldexag"],
  m1k_tera_charizard_electric: [{
    p1: [{ species: "Charizard", level: 50, ability: "Run Away", teraType: "Electric", moves: ["flamethrower"], evs: { spa: 252 } }],
    p2: [m1j("Snorlax", ["splash"])],
  }, [{ choices: [["p1", "move 1 terastallize"], ["p2", "move 1"]], queue: [0, 23, 15, 99] }], "gen9nationaldexag"],
  m1k_tera_defense_fire: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["surf"], evs: { spa: 252 } }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", teraType: "Fire", moves: ["splash"], evs: { hp: 252 } }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1 terastallize"]], queue: [0, 23, 15] }], "gen9nationaldexag"],
  m1k_tera_defense_grass: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["surf"], evs: { spa: 252 } }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", teraType: "Grass", moves: ["splash"], evs: { hp: 252 } }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1 terastallize"]], queue: [0, 23, 15] }], "gen9nationaldexag"],
  m1k_tera_defense_ground_immune: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["thunderbolt"], evs: { spa: 252 } }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", teraType: "Ground", moves: ["splash"], evs: { hp: 252 } }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1 terastallize"]], queue: [] }], "gen9nationaldexag"],
  m1k_tera_adaptability: [{
    p1: [{ species: "Crawdaunt", level: 50, ability: "Adaptability", teraType: "Water", moves: ["crabhammer"], evs: { atk: 252 } }],
    p2: [m1j("Snorlax", ["splash"])],
  }, [{ choices: [["p1", "move 1 terastallize"], ["p2", "move 1"]], queue: [0, 23, 15] }], "gen9nationaldexag"],
  m1k_tera_blast_fire: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", teraType: "Fire", moves: ["terablast"], evs: { spa: 252 } }],
    p2: [m1j("Snorlax", ["splash"])],
  }, [{ choices: [["p1", "move 1 terastallize"], ["p2", "move 1"]], queue: [0, 23, 15] }], "gen9nationaldexag"],
  m1k_tera_blast_stellar: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", teraType: "Stellar", moves: ["terablast"], evs: { spa: 252 } }],
    p2: [m1j("Snorlax", ["splash"])],
  }, [{ choices: [["p1", "move 1 terastallize"], ["p2", "move 1"]], queue: [0, 23, 15, 0] }], "gen9nationaldexag"],
  m1k_tera_stellar_once: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", teraType: "Stellar", moves: ["swift", "psychic", "thunderbolt", "splash"], evs: { spa: 252 } }],
    p2: [{ species: "Blissey", level: 50, ability: "Run Away", moves: ["splash"], evs: { hp: 252, spd: 252 } }],
  }, [
    { choices: [["p1", "move 1 terastallize"], ["p2", "move 1"]], queue: [23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15, 99] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15, 99] },
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [0, 23, 15, 99] },
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [0, 23, 15, 99] },
  ], "gen9nationaldexag"],
  m1k_tera_grounded_pidgeot: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", moves: ["earthquake"], evs: { atk: 252 } }],
    p2: [{ species: "Pidgeot", level: 50, ability: "Run Away", teraType: "Normal", moves: ["splash"] }],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1 terastallize"]], queue: [0, 23, 15] }], "gen9nationaldexag"],
  m1k_tera_grounded_spikes: [{
    p1: [m1j("Mew", ["spikes", "splash"])],
    p2: [
      { species: "Pidgeot", level: 50, ability: "Run Away", teraType: "Normal", moves: ["splash"] },
      { species: "Blastoise", level: 50, ability: "Run Away", moves: ["splash"] },
    ],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1 terastallize"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "switch 2"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "switch 2"]], queue: [] },
  ], "gen9nationaldexag"],
  m1k_tera_lowbp_ember: [{
    p1: [{ species: "Charizard", level: 50, ability: "Run Away", teraType: "Fire", moves: ["ember"], evs: { spa: 252 } }],
    p2: [m1j("Snorlax", ["splash"])],
  }, [{ choices: [["p1", "move 1 terastallize"], ["p2", "move 1"]], queue: [0, 23, 15, 99] }], "gen9nationaldexag"],
  m1k_tera_lowbp_furyswipes: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", teraType: "Normal", moves: ["furyswipes"], evs: { atk: 252 } }],
    p2: [m1j("Snorlax", ["splash"])],
  }, [{ choices: [["p1", "move 1 terastallize"], ["p2", "move 1"]], queue: [0, 6, 23, 15, 23, 15] }], "gen9nationaldexag"],

  // ---- M1k: Z-movimientos ----
  m1k_z_psychic: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", item: "Psychium Z", moves: ["splash", "psychic"], evs: { spa: 252 } }],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 2 zmove"], ["p2", "move 1"]], queue: [23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15, 99] },
  ], "gen9nationaldexag"],
  m1k_z_splash: [{
    p1: [m1jMon("Mew", "Run Away", "Normalium Z", ["splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [{ choices: [["p1", "move 1 zmove"], ["p2", "move 1"]], queue: [] }], "gen9nationaldexag"],
  m1k_z_swords_dance: [{
    p1: [m1jMon("Mew", "Run Away", "Normalium Z", ["swordsdance", "splash"])],
    p2: [m1j("Snorlax", ["growl", "splash"])],
  }, [
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 1 zmove"], ["p2", "move 2"]], queue: [] },
  ], "gen9nationaldexag"],
  m1k_z_haze: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", item: "Icium Z", moves: ["haze", "splash"], evs: { hp: 252 } }],
    p2: [m1j("Snorlax", ["tackle", "swordsdance", "splash"])],
  }, [
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 1 zmove"], ["p2", "move 3"]], queue: [] },
  ], "gen9nationaldexag"],
  m1k_z_tailwind: [{
    p1: [m1jMon("Mew", "Run Away", "Flyinium Z", ["tailwind"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [{ choices: [["p1", "move 1 zmove"], ["p2", "move 1"]], queue: [] }], "gen9nationaldexag"],
  m1k_z_sing_miss: [{
    p1: [m1jMon("Mew", "Run Away", "Normalium Z", ["sing"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [{ choices: [["p1", "move 1 zmove"], ["p2", "move 1"]], queue: [99] }], "gen9nationaldexag"],
  m1k_z_parting_shot: [{
    p1: [
      m1j("Snorlax", ["splash"]),
      { species: "Mew", level: 50, ability: "Run Away", item: "Darkinium Z", moves: ["partingshot", "splash"] },
    ],
    p2: [{ species: "Pikachu", level: 50, ability: "Run Away", moves: ["psychic", "splash"], evs: { spa: 252, spe: 252 } }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 99] },
    { choices: [["p1", "switch 2"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 1 zmove"], ["p2", "move 2"]], queue: [0] },
    { choices: [["p1", "switch 2"]], queue: [] },
  ], "gen9nationaldexag"],
  m1k_z_snorlium: [{
    p1: [m1jMon("Snorlax", "Run Away", "Snorlium Z", ["gigaimpact", "splash"])],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["splash"], evs: { hp: 252, def: 252, spe: 4 } }],
  }, [{ choices: [["p1", "move 1 zmove"], ["p2", "move 1"]], queue: [23, 15] }], "gen9nationaldexag"],
  m1k_z_psychic_vs_protect: [{
    p1: [{ species: "Mew", level: 50, ability: "Run Away", item: "Psychium Z", moves: ["psychic"], evs: { spa: 252 } }],
    p2: [m1j("Snorlax", ["protect"])],
  }, [{ choices: [["p1", "move 1 zmove"], ["p2", "move 1"]], queue: [23, 15] }], "gen9nationaldexag"],
  m1k_z_parting_vs_protect: [{
    p1: [m1jMon("Snorlax", "Run Away", "Darkinium Z", ["partingshot"])],
    p2: [m1j("Mew", ["protect"])],
  }, [{ choices: [["p1", "move 1 zmove"], ["p2", "move 1"]], queue: [] }], "gen9nationaldexag"],
  m1k_z_sheerforce: [{
    p1: [{ species: "Nidoking", level: 50, ability: "Sheer Force", item: "Poisonium Z", moves: ["sludgebomb"], evs: { spa: 252 } }],
    p2: [m1j("Snorlax", ["splash"])],
  }, [{ choices: [["p1", "move 1 zmove"], ["p2", "move 1"]], queue: [23, 15] }], "gen9nationaldexag"],
  m1k_z_sheerforce_base: [{
    p1: [{ species: "Nidoking", level: 50, ability: "Sheer Force", moves: ["sludgebomb"], evs: { spa: 252 } }],
    p2: [m1j("Snorlax", ["splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }], "gen9nationaldexag"],
  m1k_z_priority: [{
    p1: [m1jMon("Mew", "Run Away", "Normalium Z", ["extremespeed"])],
    p2: [{ species: "Pikachu", level: 50, ability: "Run Away", moves: ["quickattack"], evs: { spe: 252 } }],
  }, [{ choices: [["p1", "move 1 zmove"], ["p2", "move 1"]], queue: [0, 23, 15, 23, 15] }], "gen9nationaldexag"],

  // ---- M1k: Dynamax / G-Max (gen8customgame) ----
  m1k_dyna_duration: [{
    p1: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["strength", "splash"], evs: { atk: 252 } }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["splash"], evs: { hp: 252, def: 252, spe: 4 } }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1 dynamax"], ["p2", "move 1"]], queue: [23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0] },
  ], "gen8customgame"],
  m1k_dyna_hp_rounding: [{
    p1: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["splash", "strength"], evs: { spe: 4 } }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["tackle", "splash"], evs: { atk: 252 } }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2 dynamax"], ["p2", "move 1"]], queue: [23, 15, 0, 23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [0] },
  ], "gen8customgame"],
  m1k_dyna_max_effects: [{
    p1: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["brickbreak", "aerialace", "splash"], evs: { atk: 252 } }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["splash"], evs: { hp: 252, def: 252, spe: 4 } }],
  }, [
    { choices: [["p1", "move 1 dynamax"], ["p2", "move 1"]], queue: [23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [23, 15] },
  ], "gen8customgame"],
  m1k_dyna_max_flare: [{
    p1: [{ species: "Charizard", level: 50, ability: "Run Away", moves: ["flamethrower", "splash"], evs: { spa: 252 } }],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1 dynamax"], ["p2", "move 1"]], queue: [23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [23, 15] },
  ], "gen8customgame"],
  m1k_dyna_gmax_wildfire: [{
    p1: [{ species: "Charizard", level: 50, ability: "Run Away", gigantamax: true, moves: ["flamethrower", "splash"], evs: { spa: 252 } }],
    p2: [{ species: "Blissey", level: 50, ability: "Run Away", moves: ["splash"], evs: { hp: 252, spd: 252 } }],
  }, [
    { choices: [["p1", "move 1 dynamax"], ["p2", "move 1"]], queue: [23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
  ], "gen8customgame"],
  m1k_dyna_gmax_steelsurge: [{
    p1: [{ species: "Copperajah", level: 50, ability: "Run Away", gigantamax: true, moves: ["ironhead", "splash"], evs: { spe: 4 } }],
    p2: [m1j("Snorlax", ["splash"]), m1j("Togekiss", ["splash"])],
  }, [
    { choices: [["p1", "move 1 dynamax"], ["p2", "move 1"]], queue: [23, 15] },
    { choices: [["p1", "move 2"], ["p2", "switch 2"]], queue: [] },
  ], "gen8customgame"],
  m1k_dyna_protect: [{
    p1: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["strength"], evs: { atk: 252 } }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["protect", "splash"], evs: { hp: 252, def: 252, spe: 4 } }],
  }, [{ choices: [["p1", "move 1 dynamax"], ["p2", "move 1"]], queue: [23, 15] }], "gen8customgame"],
  m1k_dyna_maxguard: [{
    p1: [m1j("Snorlax", ["splash"])],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["strength", "splash"], evs: { atk: 252, spe: 4 } }],
  }, [{ choices: [["p1", "move 1 dynamax"], ["p2", "move 1 dynamax"]], queue: [] }], "gen8customgame"],
  m1k_dyna_choice_band: [{
    p1: [{ species: "Snorlax", level: 50, ability: "Run Away", item: "Choice Band", moves: ["strength", "splash"], evs: { atk: 252 } }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["splash"], evs: { hp: 252, def: 252, spe: 4 } }],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1 dynamax"], ["p2", "move 1"]], queue: [23, 15] },
  ], "gen8customgame"],
  m1k_dyna_switch_ends: [{
    p1: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["strength", "splash"] }, m1j("Pikachu", ["splash"])],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["tackle", "splash"], evs: { atk: 252, spe: 4 } }],
  }, [
    { choices: [["p1", "move 1 dynamax"], ["p2", "move 1"]], queue: [0, 23, 15, 23, 15] },
    { choices: [["p1", "switch 2"], ["p2", "move 2"]], queue: [] },
  ], "gen8customgame"],
  m1k_dyna_shedinja: [{
    p1: [m1jMon("Shedinja", "Wonder Guard", "", ["splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1 dynamax"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
  ], "gen8customgame"],
  m1k_dyna_sleep: [{
    p1: [m1j("Mew", ["spore", "splash"])],
    p2: [m1j("Snorlax", ["strength", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 2] },
    { choices: [["p1", "move 2"], ["p2", "move 1 dynamax"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [23, 15] },
  ], "gen8customgame"],
  m1k_dyna_gmax_chi: [{
    p1: [{ species: "Machamp", level: 50, ability: "Run Away", gigantamax: true, moves: ["brickbreak", "splash"] }],
    p2: [{ species: "Snorlax", level: 50, ability: "Run Away", moves: ["splash"], evs: { hp: 252, def: 252, spe: 4 } }],
  }, [
    { choices: [["p1", "move 1 dynamax"], ["p2", "move 1"]], queue: [23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [23, 15] },
  ], "gen8customgame"],
  m1k_dyna_gmax_finale: [{
    p1: [{ species: "Alcremie", level: 50, ability: "Run Away", gigantamax: true, moves: ["moonblast", "splash"] }],
    p2: [m1j("Snorlax", ["tackle", "splash"])],
  }, [
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1 dynamax"], ["p2", "move 2"]], queue: [23, 15] },
  ], "gen8customgame"],

  // ---- M1g2: habilidades L1 (Lote A/B/C/D). Dorados de Showdown 0.11.11; colas estaticas. ----
  // m1g2_hustle_tackle
  m1g2_hustle_tackle: [{
    p1: [m1jMon("Snorlax", "Hustle", undefined, ["tackle"])],
    p2: [m1j("Blastoise", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // m1g2_hustle_base
  m1g2_hustle_base: [{
    p1: [m1j("Snorlax", ["tackle"])],
    p2: [m1j("Blastoise", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // m1g2_hustle_choiceband
  m1g2_hustle_choiceband: [{
    p1: [m1jMon("Snorlax", "Hustle", "Choice Band", ["tackle"])],
    p2: [m1j("Blastoise", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // m1g2_hustle_acc_hit
  m1g2_hustle_acc_hit: [{
    p1: [m1jMon("Snorlax", "Hustle", undefined, ["bodyslam"])],
    p2: [m1j("Blastoise", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [79, 23, 15, 99] },
  ]],
  // m1g2_hustle_acc_miss
  m1g2_hustle_acc_miss: [{
    p1: [m1jMon("Snorlax", "Hustle", undefined, ["bodyslam"])],
    p2: [m1j("Blastoise", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [80] },
  ]],
  // m1g2_furcoat_tackle
  m1g2_furcoat_tackle: [{
    p1: [m1j("Blastoise", ["tackle"])],
    p2: [m1jMon("Snorlax", "Fur Coat", undefined, ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // m1g2_furcoat_base
  m1g2_furcoat_base: [{
    p1: [m1j("Blastoise", ["tackle"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // m1g2_marvelscale
  m1g2_marvelscale: [{
    p1: [m1j("Mew", ["thunderwave", "tackle"])],
    p2: [m1jMon("Snorlax", "Marvel Scale", undefined, ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 3] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15, 3] },
  ]],
  // m1g2_marvelscale_base
  m1g2_marvelscale_base: [{
    p1: [m1j("Mew", ["thunderwave", "tackle"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 3] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15, 3] },
  ]],
  // m1g2_icescales_psychic
  m1g2_icescales_psychic: [{
    p1: [m1j("Mew", ["psychic"])],
    p2: [m1jMon("Snorlax", "Ice Scales", undefined, ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 99] },
  ]],
  // m1g2_icescales_base
  m1g2_icescales_base: [{
    p1: [m1j("Mew", ["psychic"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 99] },
  ]],
  // m1g2_transistor_thunderbolt
  m1g2_transistor_thunderbolt: [{
    p1: [m1jMon("Mew", "Transistor", undefined, ["thunderbolt"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 99] },
  ]],
  // m1g2_dragonsmaw_dragonclaw
  m1g2_dragonsmaw_dragonclaw: [{
    p1: [m1jMon("Mew", "Dragon's Maw", undefined, ["dragonclaw"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // m1g2_steelworker_ironhead
  m1g2_steelworker_ironhead: [{
    p1: [m1jMon("Mew", "Steelworker", undefined, ["ironhead"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 99] },
  ]],
  // m1g2_rockypayload_rockslide
  m1g2_rockypayload_rockslide: [{
    p1: [m1jMon("Mew", "Rocky Payload", undefined, ["rockslide"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 99] },
  ]],
  // m1g2_waterbubble_waterpulse
  m1g2_waterbubble_waterpulse: [{
    p1: [m1jMon("Mew", "Water Bubble", undefined, ["waterpulse"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 99] },
  ]],
  // m1g2_waterbubble_base
  m1g2_waterbubble_base: [{
    p1: [m1j("Mew", ["waterpulse"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 99] },
  ]],
  // m1g2_waterbubble_fire_in
  m1g2_waterbubble_fire_in: [{
    p1: [m1j("Mew", ["flamethrower"])],
    p2: [m1jMon("Snorlax", "Water Bubble", undefined, ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 99] },
  ]],
  // m1g2_heatproof_flamethrower
  m1g2_heatproof_flamethrower: [{
    p1: [m1j("Mew", ["flamethrower"])],
    p2: [m1jMon("Snorlax", "Heatproof", undefined, ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 99] },
  ]],
  // m1g2_waterbubble_burn
  m1g2_waterbubble_burn: [{
    p1: [m1jMon("Snorlax", "Water Bubble", undefined, ["splash"])],
    p2: [m1j("Mew", ["willowisp"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
  ]],
  // m1g2_heatproof_burn
  m1g2_heatproof_burn: [{
    p1: [m1jMon("Snorlax", "Heatproof", undefined, ["splash"])],
    p2: [m1j("Mew", ["willowisp"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
  ]],
  // m1g2_purifyingsalt_shadowball
  m1g2_purifyingsalt_shadowball: [{
    p1: [m1j("Mew", ["shadowball"])],
    p2: [m1jMon("Blastoise", "Purifying Salt", undefined, ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 99] },
  ]],
  // m1g2_purifyingsalt_toxic
  m1g2_purifyingsalt_toxic: [{
    p1: [m1jMon("Snorlax", "Purifying Salt", undefined, ["splash"])],
    p2: [m1j("Mew", ["toxic"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
  ]],
  // m1g2_flareboost_ember
  m1g2_flareboost_ember: [{
    p1: [m1jMon("Mew", "Flare Boost", undefined, ["splash", "ember"])],
    p2: [m1j("Snorlax", ["willowisp", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 23, 15, 99] },
  ]],
  // m1g2_flareboost_base
  m1g2_flareboost_base: [{
    p1: [m1j("Mew", ["splash", "ember"])],
    p2: [m1j("Snorlax", ["willowisp", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 23, 15, 99] },
  ]],
  // m1g2_toxicboost_tackle
  m1g2_toxicboost_tackle: [{
    p1: [m1jMon("Snorlax", "Toxic Boost", undefined, ["splash", "tackle"])],
    p2: [m1j("Blastoise", ["toxic", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 23, 15] },
  ]],
  // m1g2_toxicboost_base
  m1g2_toxicboost_base: [{
    p1: [m1j("Snorlax", ["splash", "tackle"])],
    p2: [m1j("Blastoise", ["toxic", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 23, 15] },
  ]],
  // m1g2_tintedlens_aron
  m1g2_tintedlens_aron: [{
    p1: [m1jMon("Mew", "Tinted Lens", undefined, ["tackle"])],
    p2: [m1j("Aron", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // m1g2_tintedlens_base
  m1g2_tintedlens_base: [{
    p1: [m1j("Mew", ["tackle"])],
    p2: [m1j("Aron", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // m1g2_neuroforce_brickbreak
  m1g2_neuroforce_brickbreak: [{
    p1: [m1jMon("Mew", "Neuroforce", undefined, ["brickbreak"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // m1g2_neuroforce_base
  m1g2_neuroforce_base: [{
    p1: [m1j("Mew", ["brickbreak"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // m1g2_prismarmor_brickbreak
  m1g2_prismarmor_brickbreak: [{
    p1: [m1j("Mew", ["brickbreak"])],
    p2: [m1jMon("Snorlax", "Prism Armor", undefined, ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // m1g2_sniper_crit
  m1g2_sniper_crit: [{
    p1: [m1jMon("Snorlax", "Sniper", undefined, ["tackle"])],
    p2: [m1j("Blastoise", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0, 15] },
  ]],
  // m1g2_sniper_base
  m1g2_sniper_base: [{
    p1: [m1j("Snorlax", ["tackle"])],
    p2: [m1j("Blastoise", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0, 15] },
  ]],
  // m1g2_defeatist_tackle
  m1g2_defeatist_tackle: [{
    p1: [m1jMon("Snorlax", "Defeatist", undefined, ["tackle"])],
    p2: [m1j("Mew", ["closecombat"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0, 0, 23, 15] },
  ]],
  // m1g2_defeatist_base
  m1g2_defeatist_base: [{
    p1: [m1j("Snorlax", ["tackle"])],
    p2: [m1j("Mew", ["closecombat"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0, 0, 23, 15] },
  ]],
  // m1g2_blaze_flamethrower
  m1g2_blaze_flamethrower: [{
    p1: [m1jMon("Snorlax", "Blaze", undefined, ["splash", "splash", "splash", "flamethrower"])],
    p2: [m1j("Mew", ["seismictoss"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 4"], ["p2", "move 1"]], queue: [0, 0, 23, 15, 99] },
  ]],
  // m1g2_blaze_base
  m1g2_blaze_base: [{
    p1: [m1j("Snorlax", ["splash", "splash", "splash", "flamethrower"])],
    p2: [m1j("Mew", ["seismictoss"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 4"], ["p2", "move 1"]], queue: [0, 0, 23, 15, 99] },
  ]],
  // m1g2_torrent_surf
  m1g2_torrent_surf: [{
    p1: [m1jMon("Snorlax", "Torrent", undefined, ["splash", "splash", "splash", "surf"])],
    p2: [m1j("Mew", ["seismictoss"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 4"], ["p2", "move 1"]], queue: [0, 0, 23, 15] },
  ]],
  // m1g2_overgrow_energyball
  m1g2_overgrow_energyball: [{
    p1: [m1jMon("Snorlax", "Overgrow", undefined, ["splash", "splash", "splash", "energyball"])],
    p2: [m1j("Mew", ["seismictoss"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 4"], ["p2", "move 1"]], queue: [0, 0, 23, 15, 99] },
  ]],
  // m1g2_swarm_xscissor
  m1g2_swarm_xscissor: [{
    p1: [m1jMon("Snorlax", "Swarm", undefined, ["splash", "splash", "splash", "xscissor"])],
    p2: [m1j("Mew", ["seismictoss"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 4"], ["p2", "move 1"]], queue: [0, 0, 23, 15] },
  ]],
  // m1g2_ironfist_drainpunch
  m1g2_ironfist_drainpunch: [{
    p1: [m1jMon("Mew", "Iron Fist", undefined, ["drainpunch"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // m1g2_strongjaw_crunch
  m1g2_strongjaw_crunch: [{
    p1: [m1jMon("Mew", "Strong Jaw", undefined, ["crunch"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 99] },
  ]],
  // m1g2_megalauncher_aurasphere
  m1g2_megalauncher_aurasphere: [{
    p1: [m1jMon("Mew", "Mega Launcher", undefined, ["aurasphere"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [23, 15] },
  ]],
  // m1g2_sharpness_xscissor
  m1g2_sharpness_xscissor: [{
    p1: [m1jMon("Mew", "Sharpness", undefined, ["xscissor"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // m1g2_steelyspirit_ironhead
  m1g2_steelyspirit_ironhead: [{
    p1: [m1jMon("Mew", "Steely Spirit", undefined, ["ironhead"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 99] },
  ]],
  // m1g2_skilllink_bulletseed
  m1g2_skilllink_bulletseed: [{
    p1: [m1jMon("Mew", "Skill Link", undefined, ["bulletseed"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 23, 15, 23, 15, 23, 15, 23, 15] },
  ]],
  // m1g2_skilllink_populationbomb
  m1g2_skilllink_populationbomb: [{
    p1: [m1jMon("Mew", "Skill Link", undefined, ["populationbomb"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 23, 15, 23, 15, 23, 15, 23, 15, 23, 15, 23, 15, 23, 15, 23, 15, 23, 15] },
  ]],
  // m1g2_bulletproof
  m1g2_bulletproof: [{
    p1: [m1j("Mew", ["bulletseed", "tackle"])],
    p2: [m1jMon("Snorlax", "Bulletproof", undefined, ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // m1g2_soundproof
  m1g2_soundproof: [{
    p1: [m1j("Mew", ["hypervoice", "tackle"])],
    p2: [m1jMon("Snorlax", "Soundproof", undefined, ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // m1g2_wellbakedbody
  m1g2_wellbakedbody: [{
    p1: [m1j("Mew", ["flamethrower", "tackle"])],
    p2: [m1jMon("Snorlax", "Well-Baked Body", undefined, ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // m1g2_thermalexchange_burn
  m1g2_thermalexchange_burn: [{
    p1: [m1jMon("Snorlax", "Thermal Exchange", undefined, ["splash"])],
    p2: [m1j("Mew", ["willowisp"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
  ]],
  // m1g2_thermalexchange_firehit
  m1g2_thermalexchange_firehit: [{
    p1: [m1j("Mew", ["flamethrower"])],
    p2: [m1jMon("Snorlax", "Thermal Exchange", undefined, ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 99] },
  ]],
  // m1g2_sweetveil
  m1g2_sweetveil: [{
    p1: [m1jMon("Snorlax", "Sweet Veil", undefined, ["splash"])],
    p2: [m1j("Mew", ["spore", "willowisp"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [0] },
  ]],
  // m1g2_pastelveil: Showdown consume dos shuffles 0-2 (onSetStatus + onAllySetStatus del mismo portador)
  m1g2_pastelveil: [{
    p1: [m1jMon("Snorlax", "Pastel Veil", undefined, ["splash"])],
    p2: [m1j("Mew", ["toxic", "willowisp"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [0, 0] },
  ]],
  // m1g2_purifyingsalt_confusion
  m1g2_purifyingsalt_confusion: [{
    p1: [m1jMon("Snorlax", "Purifying Salt", undefined, ["splash"])],
    p2: [m1j("Mew", ["confuseray"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0, 99] },
  ]],
  // m1g2_regenerator
  m1g2_regenerator: [{
    p1: [m1jMon("Snorlax", "Regenerator", undefined, ["splash"]), m1j("Blastoise", ["splash"])],
    p2: [m1j("Mew", ["closecombat", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0] },
    { choices: [["p1", "switch 2"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "switch 2"], ["p2", "move 2"]], queue: [] },
  ]],
  // m1g2_earlybird_spore
  m1g2_earlybird_spore: [{
    p1: [m1jMon("Mew", "Early Bird", undefined, ["splash"])],
    p2: [m1j("Snorlax", ["spore", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
  ]],
  // m1g2_earlybird_base
  m1g2_earlybird_base: [{
    p1: [m1j("Mew", ["splash"])],
    p2: [m1j("Snorlax", ["spore", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
  ]],
  // m1g2_innerfocus_fakeout
  m1g2_innerfocus_fakeout: [{
    p1: [m1jMon("Snorlax", "Inner Focus", undefined, ["splash"])],
    p2: [m1j("Mew", ["fakeout"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0] },
  ]],
  // m1g2_fakeout_base
  m1g2_fakeout_base: [{
    p1: [m1j("Snorlax", ["splash"])],
    p2: [m1j("Mew", ["fakeout"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0] },
  ]],
  // m1g2_battlearmor_crit
  m1g2_battlearmor_crit: [{
    p1: [m1j("Snorlax", ["tackle"])],
    p2: [m1jMon("Blastoise", "Battle Armor", undefined, ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0, 15] },
  ]],
  // m1g2_battlearmor_base
  m1g2_battlearmor_base: [{
    p1: [m1j("Snorlax", ["tackle"])],
    p2: [m1j("Blastoise", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0, 15] },
  ]],
  // m1g2_shellarmor_crit
  m1g2_shellarmor_crit: [{
    p1: [m1j("Snorlax", ["tackle"])],
    p2: [m1jMon("Blastoise", "Shell Armor", undefined, ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0, 15] },
  ]],
  // m1g2_superluck_crit
  m1g2_superluck_crit: [{
    p1: [m1jMon("Snorlax", "Super Luck", undefined, ["tackle"])],
    p2: [m1j("Blastoise", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0, 15] },
  ]],
  // m1g2_superluck_nocrit
  m1g2_superluck_nocrit: [{
    p1: [m1jMon("Snorlax", "Super Luck", undefined, ["tackle"])],
    p2: [m1j("Blastoise", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] },
  ]],
  // m1g2_merciless
  m1g2_merciless: [{
    p1: [m1jMon("Mew", "Merciless", undefined, ["toxic", "tackle"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 0, 15] },
  ]],
  // m1g2_compoundeyes_hit
  m1g2_compoundeyes_hit: [{
    p1: [m1jMon("Snorlax", "Compound Eyes", undefined, ["hypnosis"])],
    p2: [m1j("Blastoise", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [77, 0] },
  ]],
  // m1g2_compoundeyes_miss
  m1g2_compoundeyes_miss: [{
    p1: [m1jMon("Snorlax", "Compound Eyes", undefined, ["hypnosis"])],
    p2: [m1j("Blastoise", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [78] },
  ]],
  // m1g2_victorystar_hit
  m1g2_victorystar_hit: [{
    p1: [m1jMon("Snorlax", "Victory Star", undefined, ["hypnosis"])],
    p2: [m1j("Blastoise", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [65, 0] },
  ]],
  // m1g2_victorystar_miss
  m1g2_victorystar_miss: [{
    p1: [m1jMon("Snorlax", "Victory Star", undefined, ["hypnosis"])],
    p2: [m1j("Blastoise", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [66] },
  ]],
  // m1g2_intrepidsword_once
  m1g2_intrepidsword_once: [{
    p1: [m1jMon("Mew", "Intrepid Sword", undefined, ["splash"]), m1j("Blastoise", ["splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "switch 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "switch 2"], ["p2", "move 1"]], queue: [] },
  ]],
  // m1g2_dauntlessshield_once
  m1g2_dauntlessshield_once: [{
    p1: [m1jMon("Mew", "Dauntless Shield", undefined, ["splash"]), m1j("Blastoise", ["splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "switch 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "switch 2"], ["p2", "move 1"]], queue: [] },
  ]],
  // m1g2_supersweetsyrup_once
  m1g2_supersweetsyrup_once: [{
    p1: [m1jMon("Mew", "Supersweet Syrup", undefined, ["splash"]), m1j("Blastoise", ["splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "switch 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "switch 2"], ["p2", "move 1"]], queue: [] },
  ]],
  // m1g2_speedboost
  m1g2_speedboost: [{
    p1: [m1jMon("Mew", "Speed Boost", undefined, ["splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
  ]],
  // m1g2_powder_grass
  m1g2_powder_grass: [{
    p1: [m1j("Snorlax", ["spore"])],
    p2: [m1j("Bulbasaur", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
  ]],
  // m1g2_speedboost_switch
  m1g2_speedboost_switch: [{
    p1: [m1j("Mew", ["splash"]), m1jMon("Pikachu", "Speed Boost", undefined, ["splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "switch 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
  ]],
  // ================= M1h2: cintas/placas/inciensos/orbes/mascaras, gemas y bayas de resistencia =================
  m1h2_charcoal_ft: [{ p1: [m1h("Charizard", "Charcoal", ["flamethrower"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 99] }]],
  m1h2_noitem_ft: [{ p1: [m1h("Charizard", undefined, ["flamethrower"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 99] }]],
  m1h2_scizor_tech_metalcoat: [{ p1: [m1hAb("Scizor", "Technician", "Metal Coat", ["bulletpunch"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h2_scizor_tech_noitem: [{ p1: [m1hAb("Scizor", "Technician", undefined, ["bulletpunch"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h2_scizor_swarm_metalcoat: [{ p1: [m1hAb("Scizor", "Swarm", "Metal Coat", ["bulletpunch"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h2_scizor_swarm_noitem: [{ p1: [m1hAb("Scizor", "Swarm", undefined, ["bulletpunch"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h2_scizor_tech_muscleband: [{ p1: [m1hAb("Scizor", "Technician", "Muscle Band", ["bulletpunch"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h2_pixieplate_gleam: [{ p1: [m1h("Mew", "Pixie Plate", ["dazzlinggleam"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h2_noitem_gleam: [{ p1: [m1h("Mew", undefined, ["dazzlinggleam"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h2_magnet_tbolt: [{ p1: [m1h("Mew", "Magnet", ["thunderbolt"])], p2: [m1h("Blastoise", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 99] }]],
  m1h2_nomagnet_tbolt: [{ p1: [m1h("Mew", undefined, ["thunderbolt"])], p2: [m1h("Blastoise", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 99] }]],
  m1h2_silkscarf_tackle: [{ p1: [m1h("Mew", "Silk Scarf", ["tackle"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h2_softsand_eq: [{ p1: [m1h("Mew", "Soft Sand", ["earthquake"])], p2: [m1h("Blastoise", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h2_spelltag_shadowball: [{ p1: [m1h("Mew", "Spell Tag", ["shadowball"])], p2: [m1h("Blastoise", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 99] }]],
  m1h2_nospelltag_shadowball: [{ p1: [m1h("Mew", undefined, ["shadowball"])], p2: [m1h("Blastoise", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 99] }]],
  m1h2_oddincense_psychic: [{ p1: [m1h("Mew", "Odd Incense", ["psychic"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 99] }]],
  m1h2_noitem_psychic: [{ p1: [m1h("Mew", undefined, ["psychic"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 99] }]],
  m1h2_rockincense_rockslide: [{ p1: [m1h("Mew", "Rock Incense", ["rockslide"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 99] }]],
  m1h2_noincense_rockslide: [{ p1: [m1h("Mew", undefined, ["rockslide"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 99] }]],
  m1h2_roseincense_energyball: [{ p1: [m1h("Mew", "Rose Incense", ["energyball"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 99] }]],
  m1h2_seaincense_surf: [{ p1: [m1h("Mew", "Sea Incense", ["surf"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h2_waveincense_watergun: [{ p1: [m1h("Mew", "Wave Incense", ["watergun"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h2_adamantorb_dialga: [{ p1: [m1h("Dialga", "Adamant Orb", ["dragonclaw"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h2_dialga_noitem: [{ p1: [m1h("Dialga", undefined, ["dragonclaw"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h2_adamantorb_mew: [{ p1: [m1h("Mew", "Adamant Orb", ["dragonclaw"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h2_adamantorb_dialga_ft: [{ p1: [m1h("Dialga", "Adamant Orb", ["flamethrower"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 99] }]],
  m1h2_dialga_ft_noitem: [{ p1: [m1h("Dialga", undefined, ["flamethrower"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 99] }]],
  m1h2_adamantcrystal_dialga: [{ p1: [m1h("Dialga", "Adamant Crystal", ["dragonclaw"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h2_lustrousorb_palkia: [{ p1: [m1h("Palkia", "Lustrous Orb", ["surf"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h2_lustrousglobe_palkia: [{ p1: [m1h("Palkia", "Lustrous Globe", ["surf"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h2_griseousorb_giratina: [{ p1: [m1h("Giratina-Origin", "Griseous Orb", ["shadowball"])], p2: [m1h("Blastoise", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 99] }]],
  m1h2_griseouscore_giratina: [{ p1: [m1h("Giratina", "Griseous Core", ["shadowball"])], p2: [m1h("Blastoise", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 99] }]],
  m1h2_souldew_latios: [{ p1: [m1h("Latios", "Soul Dew", ["dragonpulse"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h2_nosouldew_latios: [{ p1: [m1h("Latios", undefined, ["dragonpulse"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h2_wellspringmask_ogerpon: [{ p1: [m1h("Ogerpon-Wellspring", "Wellspring Mask", ["tackle"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h2_noitem_ogerpon_wellspring: [{ p1: [m1h("Ogerpon-Wellspring", undefined, ["tackle"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h2_wellspringmask_teal: [{ p1: [m1h("Ogerpon", "Wellspring Mask", ["tackle"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h2_hearthflamemask_ogerpon: [{ p1: [m1h("Ogerpon-Hearthflame", "Hearthflame Mask", ["tackle"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h2_noitem_ogerpon_hearthflame: [{ p1: [m1h("Ogerpon-Hearthflame", undefined, ["tackle"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h2_cornerstonemask_ogerpon: [{ p1: [m1h("Ogerpon-Cornerstone", "Cornerstone Mask", ["tackle"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h2_noitem_ogerpon_cornerstone: [{ p1: [m1h("Ogerpon-Cornerstone", undefined, ["tackle"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h2_occa_super: [{ p1: [m1h("Charizard", undefined, ["flamethrower"])], p2: [m1h("Scizor", "Occa Berry", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 99] }]],
  m1h2_occa_neutral: [{ p1: [m1h("Charizard", undefined, ["flamethrower"])], p2: [m1h("Snorlax", "Occa Berry", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 99] }]],
  m1h2_occa_crit: [{ p1: [m1h("Charizard", undefined, ["ember"])], p2: [m1h("Scizor", "Occa Berry", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0, 15, 99] }]],
  m1h2_chilan_tackle: [{ p1: [m1h("Mew", undefined, ["tackle"])], p2: [m1h("Snorlax", "Chilan Berry", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h2_nochilan_tackle: [{ p1: [m1h("Mew", undefined, ["tackle"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h2_chilan_aggron: [{ p1: [m1h("Mew", undefined, ["tackle"])], p2: [m1h("Aggron", "Chilan Berry", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h2_nochilan_aggron: [{ p1: [m1h("Mew", undefined, ["tackle"])], p2: [m1h("Aggron", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h2_yache_multihit: [{ p1: [m1h("Mew", undefined, ["iciclespear"])], p2: [m1h("Dragonite", "Yache Berry", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0, 1, 15, 1, 15] }]],
  m1h2_noyache_multihit: [{ p1: [m1h("Mew", undefined, ["iciclespear"])], p2: [m1h("Dragonite", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0, 1, 15, 1, 15] }]],
  m1h2_yache_netzero: [{ p1: [m1h("Mew", undefined, ["icebeam"])], p2: [m1h("Quagsire", "Yache Berry", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 99] }]],
  m1h2_chilan_seismictoss: [{ p1: [m1h("Mew", undefined, ["seismictoss"])], p2: [m1h("Snorlax", "Chilan Berry", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] }]],
  m1h2_normalgem_doublehit: [{ p1: [m1h("Mew", "Normal Gem", ["doublehit"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 1, 15] }]],
  m1h2_nogem_doublehit: [{ p1: [m1h("Mew", undefined, ["doublehit"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 1, 15] }]],
  m1h2_normalgem_tackle: [{ p1: [m1h("Mew", "Normal Gem", ["tackle"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h2_normalgem_ghost: [{ p1: [m1h("Mew", "Normal Gem", ["tackle"])], p2: [m1h("Gengar", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  m1h2_firegem_ft: [{ p1: [m1h("Mew", "Fire Gem", ["flamethrower"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 99] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 99] },
    ]],
  m1h2_noitem_ft2: [{ p1: [m1h("Mew", undefined, ["flamethrower"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 99] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 99] },
    ]],

  // ================= M1h3: bayas de stats/curacion/estado + hierbas/soporte =================
  m1h3_oran_117: [{ p1: [m1h("Snorlax", "Oran Berry", ["splash"])], p2: [m1h("Mew", undefined, ["splash"])] },
    [{ hp: { p1: 117 }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  m1h3_oran_118: [{ p1: [m1h("Snorlax", "Oran Berry", ["splash"])], p2: [m1h("Mew", undefined, ["splash"])] },
    [{ hp: { p1: 118 }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  m1h3_sitrus_117: [{ p1: [m1h("Snorlax", "Sitrus Berry", ["splash"])], p2: [m1h("Mew", undefined, ["splash"])] },
    [{ hp: { p1: 117 }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  m1h3_sitrus_118: [{ p1: [m1h("Snorlax", "Sitrus Berry", ["splash"])], p2: [m1h("Mew", undefined, ["splash"])] },
    [{ hp: { p1: 118 }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  m1h3_aguav_4toss: [{ p1: [m1h("Mew", undefined, ["seismictoss"])], p2: [m1h("Snorlax", "Aguav Berry", ["splash"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    ]],
  m1h3_figy_modest: [{ p1: [m1h("Mew", undefined, ["seismictoss"])], p2: [m1h("Snorlax", "Figy Berry", ["splash"], { nature: "Modest" })] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0, 0, 0] },
    ]],
  m1h3_figy_owntempo: [{ p1: [m1h("Mew", undefined, ["seismictoss"])], p2: [m1hAb("Snorlax", "Own Tempo", "Figy Berry", ["splash"], { nature: "Modest" })] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    ]],
  m1h3_chesto_spore: [{ p1: [m1h("Mew", undefined, ["spore"])], p2: [m1h("Snorlax", "Chesto Berry", ["tackle"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0, 0, 1, 15] }]],
  m1h3_cheri_twave: [{ p1: [m1h("Mew", undefined, ["thunderwave"])], p2: [m1h("Snorlax", "Cheri Berry", ["tackle"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0, 1, 15] }]],
  m1h3_rawst_wisp: [{ p1: [m1h("Mew", undefined, ["willowisp"])], p2: [m1h("Snorlax", "Rawst Berry", ["tackle"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0, 1, 15] }]],
  m1h3_pecha_toxic: [{ p1: [m1h("Mew", undefined, ["toxic"])], p2: [m1h("Snorlax", "Pecha Berry", ["tackle"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0, 1, 15] }]],
  m1h3_persim_confuse: [{ p1: [m1h("Mew", undefined, ["confuseray"])], p2: [m1h("Snorlax", "Persim Berry", ["tackle"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0, 0, 1, 15] }]],
  m1h3_aspear_icebeam: [{ p1: [m1h("Mew", undefined, ["icebeam"])], p2: [m1h("Snorlax", "Aspear Berry", ["tackle"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 0, 0, 1, 15] }]],
  m1h3_liechi_58: [{ p1: [m1h("Snorlax", "Liechi Berry", ["splash"])], p2: [m1h("Mew", undefined, ["splash"])] },
    [{ hp: { p1: 58 }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  m1h3_liechi_59: [{ p1: [m1h("Snorlax", "Liechi Berry", ["splash"])], p2: [m1h("Mew", undefined, ["splash"])] },
    [{ hp: { p1: 59 }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  m1h3_starf_atk: [{ p1: [m1h("Mew", undefined, ["seismictoss"])], p2: [m1h("Snorlax", "Starf Berry", ["splash"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0] },
    ]],
  m1h3_starf_def: [{ p1: [m1h("Mew", undefined, ["seismictoss"])], p2: [m1h("Snorlax", "Starf Berry", ["splash"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1] },
    ]],
  m1h3_lansat_crit: [{ p1: [m1h("Snorlax", "Lansat Berry", ["tackle"])], p2: [m1h("Mew", undefined, ["splash"])] },
    [{ hp: { p1: 30 }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0, 15] }]],
  m1h3_kee_physical: [{ p1: [m1h("Mew", undefined, ["tackle"])], p2: [m1h("Snorlax", "Kee Berry", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h3_kee_watergun: [{ p1: [m1h("Mew", undefined, ["watergun"])], p2: [m1h("Snorlax", "Kee Berry", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h3_maranga_watergun: [{ p1: [m1h("Mew", undefined, ["watergun"])], p2: [m1h("Snorlax", "Maranga Berry", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h3_kee_bulletseed: [{ p1: [m1h("Mew", undefined, ["bulletseed"])], p2: [m1h("Snorlax", "Kee Berry", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0, 1, 15, 1, 15] }]],
  m1h3_whiteherb_cc: [{ p1: [m1h("Mew", "White Herb", ["closecombat"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 0] }]],
  m1h3_whiteherb_overheat: [{ p1: [m1h("Mew", "White Herb", ["overheat"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 0] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 0] },
    ]],
  m1h3_whiteherb_growl: [{ p1: [m1h("Mew", undefined, ["growl"])], p2: [m1h("Snorlax", "White Herb", ["tackle"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0, 1, 15] }]],
  m1h3_whiteherb_web: [{
    p1: [m1h("Mew", undefined, ["stickyweb", "splash"])],
    p2: [m1h("Pikachu", undefined, ["splash"]), m1h("Snorlax", "White Herb", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "switch 2"]], queue: [] },
  ]],
  m1h3_whiteherb_intimidate_switch: [{
    p1: [m1h("Snorlax", "White Herb", ["tackle", "splash"])],
    p2: [m1h("Pikachu", undefined, ["splash"]), m1hAb("Arcanine", "Intimidate", undefined, ["splash"])],
  }, [
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "switch 2"]], queue: [0, 1, 15] },
  ]],
  m1h3_whiteherb_intimidate_lead: [{ p1: [m1h("Snorlax", "White Herb", ["splash"])], p2: [m1hAb("Arcanine", "Intimidate", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  m1h3_mirrorherb_swordsdance: [{ p1: [m1h("Snorlax", "Mirror Herb", ["splash"])], p2: [m1h("Mew", undefined, ["swordsdance", "splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  m1h3_mirrorherb_dragondance: [{ p1: [m1h("Snorlax", "Mirror Herb", ["splash"])], p2: [m1h("Mew", undefined, ["dragondance", "splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  m1h3_mirrorherb_own_swordsdance: [{ p1: [m1h("Snorlax", "Mirror Herb", ["swordsdance", "splash"])], p2: [m1h("Mew", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  m1h3_mirrorherb_web: [{
    p1: [m1h("Pikachu", undefined, ["splash"]), m1h("Snorlax", "Mirror Herb", ["splash"])],
    p2: [m1h("Mew", undefined, ["stickyweb", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "switch 2"], ["p2", "move 2"]], queue: [] },
  ]],
  m1h3_mirrorherb_cap: [{
    p1: [m1h("Snorlax", "Mirror Herb", ["swordsdance", "splash"])],
    p2: [m1h("Mew", undefined, ["splash", "swordsdance"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
  ]],
  m1h3_cloak_rockslide: [{ p1: [m1h("Mew", undefined, ["rockslide"])], p2: [m1h("Snorlax", "Covert Cloak", ["tackle"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 0, 1, 15] }]],
  m1h3_nocloak_rockslide: [{ p1: [m1h("Mew", undefined, ["rockslide"])], p2: [m1h("Snorlax", undefined, ["tackle"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 0] }]],
  m1h3_cloak_flamecharge: [{ p1: [m1h("Mew", undefined, ["flamecharge"])], p2: [m1h("Snorlax", "Covert Cloak", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 0] }]],
  m1h3_cloak_kingsrock_firepunch: [{ p1: [m1h("Mew", "King's Rock", ["firepunch"])], p2: [m1h("Snorlax", "Covert Cloak", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h3_goggles_spore: [{ p1: [m1h("Mew", undefined, ["spore"])], p2: [m1h("Snorlax", "Safety Goggles", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  m1h3_goggles_sand: [{ p1: [m1h("Mew", undefined, ["sandstorm", "splash"])], p2: [m1h("Snorlax", "Safety Goggles", ["splash"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
      { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    ]],
  m1h3_amulet_growl: [{ p1: [m1h("Mew", undefined, ["growl"])], p2: [m1h("Snorlax", "Clear Amulet", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] }]],
  m1h3_amulet_web: [{
    p1: [m1h("Pikachu", undefined, ["splash"]), m1h("Snorlax", "Clear Amulet", ["splash"])],
    p2: [m1h("Mew", undefined, ["stickyweb", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "switch 2"], ["p2", "move 2"]], queue: [] },
  ]],
  m1h3_amulet_closecombat: [{ p1: [m1h("Mew", "Clear Amulet", ["closecombat"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 0] }]],
  m1h3_amulet_shadowball: [{ p1: [m1h("Mew", undefined, ["shadowball"])], p2: [m1h("Blastoise", "Clear Amulet", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 0] }]],
  m1h3_amulet_intimidate: [{ p1: [m1h("Snorlax", "Clear Amulet", ["splash"])], p2: [m1hAb("Arcanine", "Intimidate", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  m1h3_micle_83: [{ p1: [m1h("Mew", undefined, ["seismictoss", "splash"])], p2: [m1h("Snorlax", "Micle Berry", ["splash", "thunder"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
      { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [83, 1, 15, 99] },
    ]],
  m1h3_micle_84: [{ p1: [m1h("Mew", undefined, ["seismictoss", "splash"])], p2: [m1h("Snorlax", "Micle Berry", ["splash", "thunder"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
      { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [84] },
    ]],

  // ================= M1h4: precision/critico, flinch/RNG/turno, reaccion, soporte y opcionales =================
  m1h4_scopelens_crit: [{ p1: [m1h("Mew", "Scope Lens", ["tackle"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0, 15] }]],
  m1h4_scopelens_nocrit: [{ p1: [m1h("Mew", "Scope Lens", ["tackle"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h4_razorclaw_crit: [{ p1: [m1h("Mew", "Razor Claw", ["tackle"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0, 15] }]],
  m1h4_muscleband_tackle: [{ p1: [m1h("Mew", "Muscle Band", ["tackle"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h4_noitem_tackle: [{ p1: [m1h("Mew", undefined, ["tackle"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h4_wiseglasses_psychic: [{ p1: [m1h("Mew", "Wise Glasses", ["psychic"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 99] }]],
  m1h4_widelens_hydro: [{ p1: [m1h("Mew", "Wide Lens", ["hydropump"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [87, 1, 15] }]],
  m1h4_widelens_hydro_miss: [{ p1: [m1h("Mew", "Wide Lens", ["hydropump"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [88] }]],
  m1h4_brightpowder_hydro: [{ p1: [m1h("Mew", undefined, ["hydropump"])], p2: [m1h("Snorlax", "Bright Powder", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [71, 1, 15] }]],
  m1h4_brightpowder_hydro_miss: [{ p1: [m1h("Mew", undefined, ["hydropump"])], p2: [m1h("Snorlax", "Bright Powder", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [72] }]],
  m1h4_widelens_brightpowder: [{ p1: [m1h("Mew", "Wide Lens", ["hydropump"])], p2: [m1h("Snorlax", "Bright Powder", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [78, 1, 15] }]],
  m1h4_widelens_brightpowder_miss: [{ p1: [m1h("Mew", "Wide Lens", ["hydropump"])], p2: [m1h("Snorlax", "Bright Powder", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [79] }]],
  m1h4_zoomlens_slow: [{ p1: [m1h("Snorlax", "Zoom Lens", ["hydropump"])], p2: [m1h("Mew", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [95, 1, 15] }]],
  m1h4_zoomlens_slow_miss: [{ p1: [m1h("Snorlax", "Zoom Lens", ["hydropump"])], p2: [m1h("Mew", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [96] }]],
  m1h4_zoomlens_fast: [{ p1: [m1h("Mew", "Zoom Lens", ["hydropump"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [80] }]],
  m1h4_blunderpolicy_miss: [{ p1: [m1h("Mew", "Blunder Policy", ["hydropump"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [99] }]],
  m1h4_blunderpolicy_immune: [{ p1: [m1h("Mew", "Blunder Policy", ["thunderwave"])], p2: [m1h("Sandshrew", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  m1h4_metronome_item: [{ p1: [m1h("Mew", "Metronome", ["tackle"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] },
    ]],
  m1h4_kingsrock_firepunch: [{ p1: [m1h("Mew", "King's Rock", ["firepunch"])], p2: [m1h("Snorlax", undefined, ["tackle"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 0, 0] }]],
  m1h4_kingsrock_firepunch_flinch: [{ p1: [m1h("Mew", "King's Rock", ["firepunch"])], p2: [m1h("Snorlax", undefined, ["tackle"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 99, 0] }]],
  m1h4_kingsrock_ironhead: [{ p1: [m1h("Mew", "King's Rock", ["ironhead"])], p2: [m1h("Snorlax", undefined, ["tackle"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 0] }]],
  m1h4_kingsrock_bulletseed: [{ p1: [m1h("Mew", "King's Rock", ["bulletseed"])], p2: [m1h("Snorlax", undefined, ["tackle"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0, 1, 15, 0, 1, 15, 99] }]],
  m1h4_kingsrock_growl: [{ p1: [m1h("Mew", "King's Rock", ["growl"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] }]],
  m1h4_kingsrock_seismictoss: [{ p1: [m1h("Mew", "King's Rock", ["seismictoss"])], p2: [m1h("Snorlax", undefined, ["tackle"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0] }]],
  m1h4_kingsrock_stoneaxe: [{ p1: [m1h("Mew", "King's Rock", ["stoneaxe"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 99, 99] }]],
  m1h4_loadeddice_bs_5: [{ p1: [m1h("Mew", "Loaded Dice", ["bulletseed"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0, 0, 1, 15, 1, 15, 1, 15, 1, 15, 1, 15] }]],
  m1h4_loadeddice_bs_r13: [{ p1: [m1h("Mew", "Loaded Dice", ["bulletseed"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 13, 1, 1, 15, 1, 15, 1, 15, 1, 15] }]],
  m1h4_loadeddice_bs_r14: [{ p1: [m1h("Mew", "Loaded Dice", ["bulletseed"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 14, 1, 15, 1, 15, 1, 15, 1, 15] }]],
  m1h4_loadeddice_popbomb: [{ p1: [m1h("Mew", "Loaded Dice", ["populationbomb"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 3, 1, 15, 1, 15, 1, 15, 1, 15, 1, 15, 1, 15, 1, 15] }]],
  m1h4_loadeddice_popbomb_r6: [{ p1: [m1h("Mew", "Loaded Dice", ["populationbomb"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 6, 1, 15, 1, 15, 1, 15, 1, 15] }]],
  m1h4_loadeddice_tripleaxel: [{ p1: [m1h("Mew", "Loaded Dice", ["tripleaxel"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 1, 15, 1, 15] }]],
  m1h4_focusband_lethal: [{ p1: [m1h("Mew", undefined, ["seismictoss"])], p2: [m1h("Snorlax", "Focus Band", ["splash"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0] },
    ]],
  m1h4_focusband_fail: [{ p1: [m1h("Mew", undefined, ["seismictoss"])], p2: [m1h("Snorlax", "Focus Band", ["splash"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1] },
    ]],
  m1h4_focusband_1hp: [{ p1: [m1h("Mew", undefined, ["seismictoss", "bulletseed"])], p2: [m1h("Snorlax", "Focus Band", ["splash"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0] },
      { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 0, 1, 15, 0, 1, 15, 0] },
    ]],
  m1h4_focusband_burn: [{ p1: [m1h("Mew", undefined, ["willowisp", "splash"])], p2: [m1h("Snorlax", "Focus Band", ["splash"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0] },
      { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0] },
      { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0] },
    ]],
  m1h4_quickclaw_first: [{ p1: [m1h("Snorlax", "Quick Claw", ["tackle"])], p2: [m1h("Mew", undefined, ["tackle"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0, 1, 15, 0, 1, 15] }]],
  m1h4_quickclaw_fail: [{ p1: [m1h("Snorlax", "Quick Claw", ["tackle"])], p2: [m1h("Mew", undefined, ["tackle"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [1, 0, 1, 15, 0, 1, 15] }]],
  m1h4_quickclaw_quickattack: [{ p1: [m1h("Snorlax", "Quick Claw", ["quickattack"])], p2: [m1h("Mew", undefined, ["tackle"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0, 1, 15, 0, 1, 15] }]],
  m1h4_laggingtail_order: [{ p1: [m1h("Mew", "Lagging Tail", ["tackle"])], p2: [m1h("Snorlax", undefined, ["tackle"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 0, 1, 15] }]],
  m1h4_fullincense_order: [{ p1: [m1h("Mew", "Full Incense", ["tackle"])], p2: [m1h("Snorlax", undefined, ["tackle"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 0, 1, 15] }]],
  m1h4_custap_order: [{ p1: [m1h("Mew", undefined, ["seismictoss", "tackle"])], p2: [m1h("Snorlax", "Custap Berry", ["splash", "tackle"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
      { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 1, 15, 0, 1, 15] },
    ]],
  m1h4_custap_quickattack: [{ p1: [m1h("Mew", undefined, ["seismictoss", "tackle"])], p2: [m1h("Snorlax", "Custap Berry", ["splash", "quickattack"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
      { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 1, 15, 0, 1, 15] },
    ]],
  m1h4_bigroot_gigadrain: [{ p1: [m1h("Mew", "Big Root", ["splash", "gigadrain"])], p2: [m1h("Snorlax", undefined, ["tackle", "splash"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] },
      { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 1, 15] },
    ]],
  m1h4_nobigroot_gigadrain: [{ p1: [m1h("Mew", undefined, ["splash", "gigadrain"])], p2: [m1h("Snorlax", undefined, ["tackle", "splash"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] },
      { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 1, 15] },
    ]],
  m1h4_shellbell_tackle: [{ p1: [m1h("Mew", "Shell Bell", ["tackle"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ hp: { p1: 150 }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h4_shellbell_bulletseed: [{ p1: [m1h("Mew", "Shell Bell", ["bulletseed"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ hp: { p1: 150 }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0, 1, 15, 1, 15] }]],
  m1h4_throatspray_hypervoice: [{ p1: [m1h("Mew", "Throat Spray", ["hypervoice"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h4_throatspray_howl: [{ p1: [m1h("Mew", "Throat Spray", ["howl"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  m1h4_weaknesspolicy_thunderbolt: [{ p1: [m1h("Pikachu", undefined, ["thunderbolt"])], p2: [m1h("Blastoise", "Weakness Policy", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 99] }]],
  m1h4_weaknesspolicy_bulletseed: [{ p1: [m1h("Mew", undefined, ["bulletseed"])], p2: [m1h("Blastoise", "Weakness Policy", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0, 1, 15, 1, 15] }]],
  m1h4_weaknesspolicy_ko: [{ p1: [m1h("Pikachu", undefined, ["thunderbolt"])], p2: [m1h("Blastoise", "Weakness Policy", ["splash"], { level: 5 })] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 99] }]],
  m1h4_weaknesspolicy_seismictoss: [{ p1: [m1h("Mew", undefined, ["seismictoss"])], p2: [m1h("Snorlax", "Weakness Policy", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] }]],
  m1h4_absorbbulb: [{ p1: [m1h("Mew", undefined, ["watergun"])], p2: [m1h("Snorlax", "Absorb Bulb", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h4_cellbattery: [{ p1: [m1h("Mew", undefined, ["thunderbolt"])], p2: [m1h("Snorlax", "Cell Battery", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 99] }]],
  m1h4_snowball: [{ p1: [m1h("Mew", undefined, ["icebeam"])], p2: [m1h("Snorlax", "Snowball", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 99] }]],
  m1h4_luminousmoss: [{ p1: [m1h("Mew", undefined, ["watergun"])], p2: [m1h("Snorlax", "Luminous Moss", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h4_enigma_slowbro: [{ p1: [m1h("Mew", undefined, ["shadowball"])], p2: [m1h("Slowbro", "Enigma Berry", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 99] }]],
  m1h4_enigma_not: [{ p1: [m1h("Mew", undefined, ["watergun"])], p2: [m1h("Slowbro", "Enigma Berry", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h4_jaboca_physical: [{ p1: [m1h("Mew", undefined, ["tackle"])], p2: [m1h("Snorlax", "Jaboca Berry", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h4_jaboca_special: [{ p1: [m1h("Mew", undefined, ["watergun"])], p2: [m1h("Snorlax", "Jaboca Berry", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h4_rowap_special: [{ p1: [m1h("Mew", undefined, ["watergun"])], p2: [m1h("Snorlax", "Rowap Berry", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h4_rowap_physical: [{ p1: [m1h("Mew", undefined, ["tackle"])], p2: [m1h("Snorlax", "Rowap Berry", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h4_adrenaline_lead: [{ p1: [m1h("Snorlax", "Adrenaline Orb", ["splash"])], p2: [m1hAb("Arcanine", "Intimidate", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  m1h4_airballoon_eq: [{ p1: [m1h("Mew", undefined, ["earthquake"])], p2: [m1h("Snorlax", "Air Balloon", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  m1h4_airballoon_tackle_eq: [{ p1: [m1h("Mew", undefined, ["tackle", "earthquake"])], p2: [m1h("Snorlax", "Air Balloon", ["splash"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] },
      { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 1, 15] },
    ]],
  m1h4_airballoon_arrows: [{ p1: [m1h("Mew", undefined, ["thousandarrows"])], p2: [m1h("Snorlax", "Air Balloon", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h4_airballoon_hazards: [{
    p1: [m1h("Mew", undefined, ["stealthrock", "spikes", "toxicspikes", "stickyweb"])],
    p2: [m1h("Pikachu", undefined, ["splash"]), m1h("Snorlax", "Air Balloon", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 4"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "switch 2"]], queue: [] },
  ]],
  m1h4_umbrella_sun_def: [{ p1: [m1hAb("Charizard", "Drought", undefined, ["flamethrower"])], p2: [m1h("Snorlax", "Utility Umbrella", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 99] }]],
  m1h4_umbrella_sun_none: [{ p1: [m1hAb("Charizard", "Drought", undefined, ["flamethrower"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 99] }]],
  m1h4_umbrella_sun_att: [{ p1: [m1hAb("Charizard", "Drought", "Utility Umbrella", ["flamethrower"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 99] }]],
  m1h4_umbrella_water_sun: [{ p1: [m1hAb("Blastoise", "Drought", undefined, ["watergun"])], p2: [m1h("Snorlax", "Utility Umbrella", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h4_umbrella_water_sun_none: [{ p1: [m1hAb("Blastoise", "Drought", undefined, ["watergun"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h4_umbrella_rain_thunder_target: [{ p1: [m1h("Mew", undefined, ["raindance", "thunder"])], p2: [m1h("Snorlax", "Utility Umbrella", ["splash"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
      { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 1, 15, 99] },
    ]],
  m1h4_umbrella_rain_thunder_none: [{ p1: [m1h("Mew", undefined, ["raindance", "thunder"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
      { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [1, 15, 99] },
    ]],
  m1h4_umbrella_sun_thunder_target: [{ p1: [m1h("Mew", undefined, ["sunnyday", "thunder"])], p2: [m1h("Snorlax", "Utility Umbrella", ["splash"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
      { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [69, 1, 15, 99] },
    ]],
  m1h4_umbrella_sun_thunder_none: [{ p1: [m1h("Mew", undefined, ["sunnyday", "thunder"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
      { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [49, 1, 15, 99] },
    ]],
  m1h4_umbrella_sun_freeze: [{ p1: [m1h("Mew", undefined, ["sunnyday", "icebeam"])], p2: [m1h("Snorlax", "Utility Umbrella", ["splash"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
      { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 1, 15, 0, 0] },
    ]],
  m1h4_umbrella_sun_freeze_none: [{ p1: [m1h("Mew", undefined, ["sunnyday", "icebeam"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
      { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 1, 15, 0] },
    ]],
  m1h4_umbrella_solarpower: [{ p1: [m1h("Mew", undefined, ["sunnyday", "splash"])], p2: [m1hAb("Snorlax", "Solar Power", "Utility Umbrella", ["splash"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
      { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    ]],
  m1h4_umbrella_solarpower_none: [{ p1: [m1h("Mew", undefined, ["sunnyday", "splash"])], p2: [m1hAb("Snorlax", "Solar Power", undefined, ["splash"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
      { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    ]],
  m1h4_umbrella_dryskin_rain: [{ p1: [m1h("Mew", undefined, ["tackle", "raindance"])], p2: [m1hAb("Snorlax", "Dry Skin", "Utility Umbrella", ["splash"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] },
      { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    ]],
  m1h4_umbrella_dryskin_rain_none: [{ p1: [m1h("Mew", undefined, ["tackle", "raindance"])], p2: [m1hAb("Snorlax", "Dry Skin", undefined, ["splash"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] },
      { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    ]],
  m1h4_umbrella_swiftswim: [{
    p1: [m1hAb("Kingdra", "Swift Swim", "Utility Umbrella", ["splash", "tackle"])],
    p2: [m1h("Mew", undefined, ["raindance", "tackle"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 1, 15, 0, 1, 15] },
  ]],
  m1h4_no_umbrella_swiftswim: [{
    p1: [m1hAb("Kingdra", "Swift Swim", undefined, ["splash", "tackle"])],
    p2: [m1h("Mew", undefined, ["raindance", "tackle"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 1, 15, 0, 1, 15] },
  ]],
  m1h4_punchglove_perrserker: [{ p1: [m1hAb("Perrserker", "Tough Claws", "Punching Glove", ["icepunch"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 99] }]],
  m1h4_perrserker_noglove: [{ p1: [m1hAb("Perrserker", "Tough Claws", undefined, ["icepunch"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 99] }]],
  m1h4_punchglove_noability: [{ p1: [m1h("Perrserker", "Punching Glove", ["icepunch"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 99] }]],
  m1h4_noability_icepunch: [{ p1: [m1h("Perrserker", undefined, ["icepunch"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 99] }]],
  m1h4_punchglove_helmet: [{ p1: [m1h("Mew", "Punching Glove", ["icepunch"])], p2: [m1h("Snorlax", "Rocky Helmet", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 99] }]],
  m1h4_pads_helmet: [{ p1: [m1h("Mew", "Protective Pads", ["tackle"])], p2: [m1h("Snorlax", "Rocky Helmet", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h4_nopads_helmet: [{ p1: [m1h("Mew", undefined, ["tackle"])], p2: [m1h("Snorlax", "Rocky Helmet", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h4_blacksludge_muk: [{ p1: [m1h("Mew", undefined, ["seismictoss"])], p2: [m1h("Muk", "Black Sludge", ["splash"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    ]],
  m1h4_blacksludge_snorlax: [{ p1: [m1h("Mew", undefined, ["seismictoss"])], p2: [m1h("Snorlax", "Black Sludge", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] }]],
  m1h4_flameorb_burn: [{ p1: [m1h("Snorlax", "Flame Orb", ["splash"])], p2: [m1h("Mew", undefined, ["splash"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    ]],
  m1h4_toxicorb: [{ p1: [m1h("Snorlax", "Toxic Orb", ["splash"])], p2: [m1h("Mew", undefined, ["splash"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    ]],
  m1h4_flameorb_fire: [{ p1: [m1h("Charizard", "Flame Orb", ["splash"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    ]],
  m1h4_stickybarb_residual: [{ p1: [m1h("Snorlax", "Sticky Barb", ["splash"])], p2: [m1h("Mew", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  m1h4_stickybarb_transfer: [{ p1: [m1h("Mew", undefined, ["tackle"])], p2: [m1h("Snorlax", "Sticky Barb", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h4_ironball_order: [{ p1: [m1h("Mew", "Iron Ball", ["tackle"])], p2: [m1h("Marowak", undefined, ["tackle"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 0, 1, 15] }]],
  m1h4_ironball_ground: [{ p1: [m1h("Mew", undefined, ["earthquake"])], p2: [m1h("Pidgeot", "Iron Ball", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h4_ironball_levitate: [{ p1: [m1h("Mew", undefined, ["earthquake"])], p2: [m1hAb("Gengar", "Levitate", "Iron Ball", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h4_machobrace_order: [{ p1: [m1h("Mew", "Macho Brace", ["tackle"])], p2: [m1h("Marowak", undefined, ["tackle"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 0, 1, 15] }]],
  m1h4_powerbracer_order: [{ p1: [m1h("Mew", "Power Bracer", ["tackle"])], p2: [m1h("Marowak", undefined, ["tackle"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 0, 1, 15] }]],
  m1h4_floatstone_lowkick: [{ p1: [m1h("Mew", undefined, ["lowkick"])], p2: [m1h("Regirock", "Float Stone", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h4_nofloatstone_lowkick: [{ p1: [m1h("Mew", undefined, ["lowkick"])], p2: [m1h("Regirock", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h4_ringtarget_gengar: [{ p1: [m1h("Mew", undefined, ["tackle"])], p2: [m1h("Gengar", "Ring Target", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h4_ringtarget_pidgeot: [{ p1: [m1h("Mew", undefined, ["earthquake"])], p2: [m1h("Pidgeot", "Ring Target", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h4_ringtarget_sandshrew: [{ p1: [m1h("Mew", undefined, ["thunderbolt"])], p2: [m1h("Sandshrew", "Ring Target", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 0, 0] }]],
  m1h3_intimidate_lead_noherb: [{ p1: [m1h("Snorlax", undefined, ["splash"])], p2: [m1hAb("Arcanine", "Intimidate", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],

  // ================= M1h5: objetos de especie =================
  m1h5_lightball_tbolt: [{ p1: [m1h("Pikachu", "Light Ball", ["thunderbolt"])], p2: [m1h("Blastoise", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 99] }]],
  m1h5_nolightball_tbolt: [{ p1: [m1h("Pikachu", undefined, ["thunderbolt"])], p2: [m1h("Blastoise", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 99] }]],
  m1h5_lightball_pikachualola: [{ p1: [m1h("Pikachu-Alola", "Light Ball", ["thunderbolt"])], p2: [m1h("Blastoise", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 99] }]],
  m1h5_lightball_raichu: [{ p1: [m1h("Raichu", "Light Ball", ["thunderbolt"])], p2: [m1h("Blastoise", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 99] }]],
  m1h5_thickclub_eq: [{ p1: [m1h("Marowak", "Thick Club", ["earthquake"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h5_nothickclub_eq: [{ p1: [m1h("Marowak", undefined, ["earthquake"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h5_thickclub_marowakalola: [{ p1: [m1h("Marowak-Alola", "Thick Club", ["earthquake"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h5_deepseatooth_wg: [{ p1: [m1h("Clamperl", "Deep Sea Tooth", ["watergun"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h5_nodeepseatooth_wg: [{ p1: [m1h("Clamperl", undefined, ["watergun"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h5_deepseascale_psychic: [{ p1: [m1h("Mew", undefined, ["psychic"])], p2: [m1h("Clamperl", "Deep Sea Scale", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 99] }]],
  m1h5_nodeepseascale_psychic: [{ p1: [m1h("Mew", undefined, ["psychic"])], p2: [m1h("Clamperl", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 99] }]],
  m1h5_quickpowder_order: [{ p1: [m1h("Ditto", "Quick Powder", ["tackle"])], p2: [m1h("Pikachu", undefined, ["tackle"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 0, 1, 15] }]],
  m1h5_noquickpowder_order: [{ p1: [m1h("Ditto", undefined, ["tackle"])], p2: [m1h("Pikachu", undefined, ["tackle"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 0, 1, 15] }]],
  m1h5_luckypunch_chansey: [{ p1: [m1h("Chansey", "Lucky Punch", ["tackle"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h5_luckypunch_blissey: [{ p1: [m1h("Blissey", "Lucky Punch", ["tackle"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h5_leek_sirfetchd: [{ p1: [m1h("Sirfetch'd", "Leek", ["tackle"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h5_stick_farfetchd: [{ p1: [m1h("Farfetch'd", "Stick", ["tackle"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h5_metalpowder_tackle: [{ p1: [m1h("Mew", undefined, ["tackle"])], p2: [m1h("Ditto", "Metal Powder", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h5_nometalpowder_tackle: [{ p1: [m1h("Mew", undefined, ["tackle"])], p2: [m1h("Ditto", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h5_lightball_tackle: [{ p1: [m1h("Pikachu", "Light Ball", ["tackle"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h5_nolightball_tackle: [{ p1: [m1h("Pikachu", undefined, ["tackle"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] }]],
  m1h3_leppa_pp: [{ p1: [m1h("Mew", "Leppa Berry", ["recover"])], p2: [m1h("Snorlax", undefined, ["splash"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    ]],

  // ---------------- M1l-a: familia Protect/Endure y Sustituto ----------------
  // Nota: Showdown consume un PRNG.shuffle en el residual cuando hay handlers empatados sin onResidualOrder
  // (protect + stall -> random(0,2); + psn/brn -> random(1,3)). En las colas va al final del turno con raw 0;
  // el motor C++ no consume esas tiradas (tests con ScriptedRng sin ellas).
  // m1l_protect_stall_rng: T1 Protect (sin RNG) bloquea Tackle; T2 Protect Random(3)=0 ok (counter 9);
  // T3 Random(9)=8 falla, borra stall y Tackle hace 25 (Mew 150); T4 Protect ok (counter 3); T5 pausa borra stall;
  // T6 Protect 100 % sin tirada (counter 3).
  m1l_protect_stall_rng: [{
    p1: [m1j("Mew", ["protect", "splash"])],
    p2: [m1j("Snorlax", ["tackle", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [8, 0, 23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [0] },
  ]],
  // m1l_protect_spiky: Spiky Shield bloquea Tackle y dana 29 (floor(235/8)) -> Snorlax 206.
  m1l_protect_spiky: [{
    p1: [m1j("Mew", ["spikyshield", "splash"])],
    p2: [m1j("Snorlax", ["tackle", "splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] }]],
  // m1l_protect_spiky_magicguard: Magic Guard bloquea el dano de Spiky Shield (Snorlax 235).
  m1l_protect_spiky_magicguard: [{
    p1: [m1j("Mew", ["spikyshield", "splash"])],
    p2: [m1jMon("Snorlax", "Magic Guard", undefined, ["tackle", "splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] }]],
  // m1l_protect_baneful: Baneful Bunker envenena al contacto (Snorlax psn, residual 29 -> 206).
  m1l_protect_baneful: [{
    p1: [m1j("Mew", ["banefulbunker", "splash"])],
    p2: [m1j("Snorlax", ["tackle", "splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] }]],
  // m1l_protect_kingshield: King's Shield baja Atk -1 al contacto.
  m1l_protect_kingshield: [{
    p1: [m1j("Mew", ["kingsshield", "splash"])],
    p2: [m1j("Snorlax", ["tackle", "splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] }]],
  // m1l_protect_obstruct: Obstruct baja Def -2 al contacto.
  m1l_protect_obstruct: [{
    p1: [m1j("Mew", ["obstruct", "splash"])],
    p2: [m1j("Snorlax", ["tackle", "splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] }]],
  // m1l_protect_silktrap: Silk Trap baja Vel -1 al contacto.
  m1l_protect_silktrap: [{
    p1: [m1j("Mew", ["silktrap", "splash"])],
    p2: [m1j("Snorlax", ["tackle", "splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] }]],
  // m1l_protect_burningbulwark: Burning Bulwark quema al contacto (Snorlax brn, residual 14 -> 221).
  m1l_protect_burningbulwark: [{
    p1: [m1j("Mew", ["burningbulwark", "splash"])],
    p2: [m1j("Snorlax", ["tackle", "splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] }]],
  // m1l_protect_vs_status: T1 Protect bloquea Toxic sin tirada; T2 King's Shield deja pasar Toxic (acc 0; Mew tox
  // 165); T3 Spiky Shield bloquea Will-O-Wisp (sin tirada; tox 145); T4 Protect bloquea Toxic (tox 115).
  m1l_protect_vs_status: [{
    p1: [m1j("Mew", ["protect", "kingsshield", "spikyshield", "splash"])],
    p2: [m1j("Snorlax", ["toxic", "willowisp", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 0, 0] },
    { choices: [["p1", "move 3"], ["p2", "move 2"]], queue: [0, 0] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0] },
  ]],
  // m1l_feint_breaks_protect: Feint [acc 0, crit 23, roll 15] rompe Protect (Mew 156) y quita stall; T2 Protect
  // vuelve a ser 100 % sin tirada.
  m1l_feint_breaks_protect: [{
    p1: [m1j("Mew", ["protect", "splash"])],
    p2: [m1j("Snorlax", ["feint", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [0] },
  ]],
  // m1l_stomping_after_protect_block: Tackle bloqueado por Protect (NOT_FAIL, no fallido) -> Stomping Tantrum
  // siguiente a 75 BP: [acc 0, crit 23, roll 15] -> Mew 144.
  m1l_stomping_after_protect_block: [{
    p1: [m1j("Snorlax", ["tackle", "stompingtantrum"])],
    p2: [m1j("Mew", ["protect", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 23, 15] },
  ]],
  // m1l_sub_cost: Snorlax 235 -> 177 con sustituto de 58 PS; sin RNG.
  m1l_sub_cost: [{
    p1: [m1j("Snorlax", ["substitute", "splash"])],
    p2: [m1j("Mew", ["splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  // m1l_sub_already_fails: segundo Substitute falla (-fail move: Substitute) y cuenta como fallido.
  m1l_sub_already_fails: [{
    p1: [m1j("Snorlax", ["substitute", "splash"])],
    p2: [m1j("Mew", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
  ]],
  // m1l_sub_weak: Snorlax con sub (177) recibe Seismic Toss 3 veces (sub 58->8, rompe, Snorlax 127->77->27) y
  // luego Substitute falla [weak] (27 <= 58).
  m1l_sub_weak: [{
    p1: [m1j("Mew", ["splash", "seismictoss"])],
    p2: [m1j("Snorlax", ["substitute", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
  ]],
  // m1l_sub_psychic: Psychic vs sub [acc 0, crit 23, roll 15, sec 0]: sub 58 -> 10 (48); sin bajar SpD.
  m1l_sub_psychic: [{
    p1: [m1j("Mew", ["splash", "psychic"])],
    p2: [m1j("Snorlax", ["substitute", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 23, 15, 0] },
  ]],
  // m1l_sub_bulletseed: 2 golpes de 14 al sub (58 -> 30), dos activaciones Substitute [damage].
  m1l_sub_bulletseed: [{
    p1: [m1j("Mew", ["splash", "bulletseed"])],
    p2: [m1j("Snorlax", ["substitute", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 0, 23, 15, 23, 15] },
  ]],
  // m1l_sub_bulletseed_break: 5 golpes criticos de 25: 2 activaciones (58->33->8), el 3o rompe el sub y el 4o/5o
  // golpean a Snorlax (177 -> 152 -> 127); -hitcount 5.
  m1l_sub_bulletseed_break: [{
    p1: [m1j("Mew", ["splash", "bulletseed"])],
    p2: [m1j("Snorlax", ["substitute", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 17, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0] },
  ]],
  // m1l_sub_twave: Thunder Wave vs sub consume Random(100) raw 0 y falla (-fail Mew + [still]), sin estado.
  m1l_sub_twave: [{
    p1: [m1j("Mew", ["splash", "thunderwave"])],
    p2: [m1j("Snorlax", ["substitute", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0] },
  ]],
  // m1l_sub_hypervoice: Hyper Voice (bypasssub) atraviesa el sub y dana a Snorlax 177 -> 145 (32).
  m1l_sub_hypervoice: [{
    p1: [m1j("Mew", ["splash", "hypervoice"])],
    p2: [m1j("Snorlax", ["substitute", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 23, 15] },
  ]],
  // m1l_sub_flamecharge: Flame Charge vs sub: sub 58 -> 30 y Mew sube Vel +1 a traves del sub.
  m1l_sub_flamecharge: [{
    p1: [m1j("Mew", ["splash", "flamecharge"])],
    p2: [m1j("Snorlax", ["substitute", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 23, 15, 0] },
  ]],
  // m1l_sub_closecombat: Close Combat rompe el sub y aplica self.boosts (Def -1, SpD -1) con Random(100)=0.
  m1l_sub_closecombat: [{
    p1: [m1j("Mew", ["splash", "closecombat"])],
    p2: [m1j("Snorlax", ["substitute", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 23, 15, 0] },
  ]],
  // m1l_sub_doubleedge: Double-Edge rompe el sub (dano capeado 58) y Mew recibe retroceso round(58*33/100)=19.
  m1l_sub_doubleedge: [{
    p1: [m1j("Mew", ["splash", "doubleedge"])],
    p2: [m1j("Snorlax", ["substitute", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 23, 0] },
  ]],
  // m1l_sub_gigadrain: Snorlax Tackle deja a Mew 150; Snorlax sub; Giga Drain al sub hace 27 (sub 58->31) y cura
  // ceil(27/2)=14 -> Mew 164.
  m1l_sub_gigadrain: [{
    p1: [m1j("Mew", ["splash", "gigadrain"])],
    p2: [m1j("Snorlax", ["tackle", "substitute", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 3"]], queue: [0, 23, 15] },
  ]],
  // m1l_sub_rapidspin_seed: Leech Seed en Mew (T1) + subs de ambos (T2; Mew 90, Snorlax 198); T3 Rapid Spin
  // contra el sub: quita Leech Seed, limpia y Mew +1 Vel; sub de Snorlax 58 -> 30.
  m1l_sub_rapidspin_seed: [{
    p1: [m1j("Mew", ["splash", "substitute", "rapidspin"])],
    p2: [m1j("Snorlax", ["leechseed", "substitute", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 3"], ["p2", "move 3"]], queue: [0, 23, 15, 0] },
  ]],
  // m1l_defog_vs_sub: Spikes en p2 + sub de Snorlax; Defog (bypasssub) limpia Spikes sin bajar evasion; repetir falla.
  m1l_defog_vs_sub: [{
    p1: [m1j("Mew", ["spikes", "defog", "splash"])],
    p2: [m1j("Snorlax", ["substitute", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
  ]],
  // m1l_sub_switch_clear: Snorlax crea sustituto y cambia a Blastoise: el sub se pierde (sin -end).
  m1l_sub_switch_clear: [{
    p1: [m1j("Snorlax", ["substitute", "splash"]), m1j("Blastoise", ["splash"])],
    p2: [m1j("Mew", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "switch 2"], ["p2", "move 1"]], queue: [] },
  ]],
  // m1l_sub_sash_break: Snorlax Sash + sub, curado a 235 con Recover; Mew +6 Atk rompe el sub con Tackle (Sash
  // intacta) y Double-Edge letal consume la Banda Focus (Snorlax 1 PS; Mew retroceso 77 -> 98).
  m1l_sub_sash_break: [{
    p1: [m1j("Mew", ["swordsdance", "tackle", "doubleedge", "splash"])],
    p2: [m1jMon("Snorlax", "Run Away", "focussash", ["substitute", "recover", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 3"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 3"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 3"], ["p2", "move 3"]], queue: [0, 23, 15] },
  ]],
  // m1l_endure_low_level: Mew L5 (26 PS) Endure vs Tackle [acc 0, crit 23, roll 0]: sobrevive con 1 PS;
  // T2 sin Endure Tackle lo debilita (gana p2).
  m1l_endure_low_level: [{
    p1: [m1j("Mew", ["endure", "splash"], { level: 5 })],
    p2: [m1j("Snorlax", ["tackle", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 0, 0] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // m1l_endure_multihit: Mew L5 Endure vs Bullet Seed 2 golpes [acc 0, count 0->2, crit 23/roll 15 x2]: Endure
  // se activa en ambos golpes y Mew queda a 1 PS.
  m1l_endure_multihit: [{
    p1: [m1j("Mew", ["endure", "splash"], { level: 5 })],
    p2: [m1j("Snorlax", ["bulletseed", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0, 23, 15, 23, 15, 0] },
  ]],
  // Regresiones revision fresca M1g2 (habilidades L1)
  // Adrenaline Orb + Inner Focus vs Intimidate: Showdown borra boost.atk (undefined !== 0) -> consume el objeto y Spe +1.
  l1rev_orb_innerfocus: [{
    p1: [m1hAb("Snorlax", "Inner Focus", "Adrenaline Orb", ["splash"])],
    p2: [m1hAb("Arcanine", "Intimidate", undefined, ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
  ]],
  // Solar Power usa effectiveWeather: con Utility Umbrella no hay sol (Snorlax 187, Mew 175); sin paraguas 164 y Mew 154.
  l1rev_solar_umbrella: [{
    p1: [m1hAb("Mew", "Solar Power", "Utility Umbrella", ["flamethrower"])],
    p2: [m1hAb("Snorlax", "Drought", undefined, ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 99] },
  ]],
  l1rev_solar_noumbrella: [{
    p1: [m1hAb("Mew", "Solar Power", undefined, ["flamethrower"])],
    p2: [m1hAb("Snorlax", "Drought", undefined, ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 99] },
  ]],
  // Freeze-Dry onEffectiveness (Agua debil x2): Tinted Lens no aplica (Blastoise 102); Neuroforce x1.25 (89).
  l1rev_fd_tintedlens: [{
    p1: [m1hAb("Mew", "Tinted Lens", undefined, ["freezedry"])],
    p2: [m1hAb("Blastoise", "Run Away", undefined, ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 99] },
  ]],
  l1rev_fd_neuroforce: [{
    p1: [m1hAb("Mew", "Neuroforce", undefined, ["freezedry"])],
    p2: [m1hAb("Blastoise", "Run Away", undefined, ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15, 99] },
  ]],
  // Flying Press onEffectiveness (Lucha + Volador): Aggron (Acero/Roca) neutro 122 (Tinted Lens igual); Tyranitar 2x 105.
  l1rev_fp_aggron: [{
    p1: [m1hAb("Mew", "Tinted Lens", undefined, ["flyingpress"])],
    p2: [m1hAb("Aggron", "Run Away", undefined, ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] },
  ]],
  l1rev_fp_tyranitar: [{
    p1: [m1hAb("Mew", "Run Away", undefined, ["flyingpress"])],
    p2: [m1hAb("Tyranitar", "Run Away", undefined, ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] },
  ]],
  // ---- M1l-f: trapping familiar, Knock Off/Trick, overrides de stats, soporte y movimientos simples ----
  // Mean Look vs Dragapult Ghost: falla sin tirada (-fail Mew).
  m1lf_meanlook_ghost: [{
    p1: [m1j("Mew", ["meanlook", "splash"])],
    p2: [m1j("Dragapult", ["splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  // Mean Look atrapa a Snorlax (T1) y lo libera cuando Mew cambia a Pikachu (T3); T4 Snorlax cambia libremente.
  m1lf_meanlook_free: [{
    p1: [m1j("Mew", ["meanlook", "splash"]), m1j("Pikachu", ["splash"])],
    p2: [m1j("Snorlax", ["splash"]), m1j("Pikachu", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "switch 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "switch 2"]], queue: [] },
  ]],
  // Spider Web (flags.protect) bloqueado por Protect; Mean Look (sin flag) atraviesa Protect y atrapa.
  m1lf_spiderweb_protect: [{
    p1: [m1j("Mew", ["spiderweb", "splash"])],
    p2: [m1j("Snorlax", ["protect", "splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] }]],
  m1lf_meanlook_protect: [{
    p1: [m1j("Mew", ["meanlook", "splash"])],
    p2: [m1j("Snorlax", ["protect", "splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  // Jaw Lock [acc0, crit23, rol15]: 192/235 y ambos atrapados; contra Dragapult Ghost: Mew atrapado, Dragapult no.
  m1lf_jawlock: [{
    p1: [m1j("Mew", ["jawlock", "splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  m1lf_jawlock_ghost: [{
    p1: [m1j("Mew", ["jawlock", "splash"])],
    p2: [m1j("Dragapult", ["splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  // Spirit Shackle vs Pikachu [acc0, crit23, rol15, sec0]: 49/110 y atrapado.
  m1lf_spiritshackle: [{
    p1: [m1j("Mew", ["spiritshackle", "splash"])],
    p2: [m1j("Pikachu", ["splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0] }]],
  // Thousand Waves vs Snorlax: 187/235 y atrapado; vs Dragapult Ghost: 119/163 sin atrapar; vs Pidgeot inmune.
  m1lf_thousandwaves: [{
    p1: [m1j("Mew", ["thousandwaves", "splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  m1lf_thousandwaves_ghost: [{
    p1: [m1j("Mew", ["thousandwaves", "splash"])],
    p2: [m1j("Dragapult", ["splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  m1lf_thousandwaves_flying: [{
    p1: [m1j("Mew", ["thousandwaves", "splash"])],
    p2: [m1j("Pidgeot", ["splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  // Octolock: -1 Def/-1 SpD en cada residual; al cambiar Mew a Pikachu se elimina silenciosamente en el residual.
  m1lf_octolock: [{
    p1: [m1j("Mew", ["octolock", "splash"]), m1j("Pikachu", ["splash"])],
    p2: [m1j("Snorlax", ["splash"]), m1j("Pikachu", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "switch 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "switch 2"]], queue: [] },
  ]],
  m1lf_octolock_ghost: [{
    p1: [m1j("Mew", ["octolock", "splash"])],
    p2: [m1j("Dragapult", ["splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] }]],
  // No Retreat estando ya atrapado por Mean Look: sube los 5 stats (+1) sin anadir noretreat.
  m1lf_noretreat_trapped: [{
    p1: [m1j("Mew", ["noretreat", "splash"])],
    p2: [m1j("Snorlax", ["meanlook", "splash"])],
  }, [
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
  ]],
  // Fairy Lock: T1 lo activa; T2 repetirlo falla y Sno... Snorlax hace Splash; T3 caducado y Snorlax puede cambiar.
  m1lf_fairylock: [{
    p1: [m1j("Mew", ["fairylock", "splash"]), m1j("Pikachu", ["splash"])],
    p2: [m1j("Snorlax", ["splash"]), m1j("Pikachu", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "switch 2"]], queue: [] },
  ]],
  // Knock Off con Restos [0,23,15]: 52 (183/235) y quita Leftovers; sin objeto 35 (200); KO quita igualmente.
  m1lf_knockoff: [{
    p1: [m1j("Mew", ["knockoff", "splash"])],
    p2: [m1h("Snorlax", "Leftovers", ["splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  m1lf_knockoff_sub: [{
    p1: [m1j("Mew", ["knockoff", "splash"])],
    p2: [m1h("Snorlax", "Leftovers", ["substitute", "splash"])],
  }, [
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [0, 23, 15] },
  ]],
  m1lf_knockoff_ko: [{
    p1: [m1j("Mew", ["knockoff", "splash"])],
    p2: [m1h("Snorlax", "Leftovers", ["splash"], { level: 5 })],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  m1lf_knockoff_helmet: [{
    p1: [m1j("Mew", ["knockoff", "splash"])],
    p2: [m1h("Snorlax", "Rocky Helmet", ["splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  // Trick: Mew Choice Band <-> Snorlax Leftovers; Snorlax queda bloqueado a Splash; con un lado vacio y ambos vacios.
  m1lf_trick: [{
    p1: [m1h("Mew", "Choice Band", ["trick", "splash"])],
    p2: [m1h("Snorlax", "Leftovers", ["tackle", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
  ]],
  m1lf_trick_one_empty: [{
    p1: [m1h("Mew", "Choice Band", ["trick", "splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] }]],
  m1lf_trick_both_empty: [{
    p1: [m1j("Mew", ["trick", "splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] }]],
  // Spectral Thief: Blastoise Swords Dance (+2 Atk) y Mew lo roba antes del dano (68: 86/154).
  m1lf_spectralthief: [{
    p1: [m1j("Mew", ["spectralthief", "splash"])],
    p2: [m1j("Blastoise", ["swordsdance", "splash"])],
  }, [
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [0, 23, 15] },
  ]],
  m1lf_spectralthief_immune: [{
    p1: [m1j("Mew", ["spectralthief", "splash"])],
    p2: [m1j("Snorlax", ["swordsdance", "splash"])],
  }, [
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [0, 23, 15] },
  ]],
  // Overrides de stats: Body Press 86 (149/235) / Choice Band 128 (107/235); Foul Play con Snorlax +2 Atk 109 (126/235);
  // Psyshock 64 (171/235); Psystrike 81 (154/235); Secret Sword 90 (145/235).
  m1lf_bodypress: [{
    p1: [m1j("Mew", ["bodypress", "splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  m1lf_bodypress_band: [{
    p1: [m1h("Mew", "Choice Band", ["bodypress", "splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  m1lf_foulplay: [{
    p1: [m1j("Mew", ["foulplay", "splash"])],
    p2: [m1j("Snorlax", ["swordsdance", "splash"])],
  }, [
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [0, 23, 15] },
  ]],
  m1lf_psyshock: [{
    p1: [m1j("Mew", ["psyshock", "splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  m1lf_psystrike: [{
    p1: [m1j("Mew", ["psystrike", "splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  m1lf_secretsword: [{
    p1: [m1j("Mew", ["secretsword", "splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  // Purify: cura el tox de Snorlax; Strength Sap con Snorlax +2 Atk; Core Enforcer frena Levitate de Bronzong.
  m1lf_purify: [{
    p1: [m1j("Mew", ["purify", "toxic"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
  ]],
  m1lf_strengthsap: [{
    p1: [m1j("Mew", ["strengthsap", "splash"])],
    p2: [m1j("Snorlax", ["swordsdance", "splash"])],
  }, [
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [0] },
  ]],
  m1lf_coreenforcer_levitate: [{
    p1: [m1j("Snorlax", ["coreenforcer", "earthquake", "splash"])],
    p2: [m1jMon("Bronzong", "Levitate", undefined, ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1lf_coreenforcer_fast: [{
    p1: [m1j("Mew", ["coreenforcer", "splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  // Tidy Up quita sustituto rival y Spikes; Mortal Spin dana (17), envenena (99), limpia Stealth Rock propio.
  m1lf_tidyup: [{
    p1: [m1j("Mew", ["spikes", "tidyup", "splash"])],
    p2: [m1j("Snorlax", ["substitute", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
  ]],
  m1lf_mortalspin: [{
    p1: [m1j("Mew", ["splash", "mortalspin"])],
    p2: [m1j("Snorlax", ["stealthrock", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 23, 15, 99] },
  ]],
  // Take Heart cura brn y sube SpA/SpD; Jungle/Lunar Blessing curan 44 (150->175).
  m1lf_takeheart: [{
    p1: [m1j("Mew", ["takeheart", "splash"])],
    p2: [m1j("Chandelure", ["willowisp", "splash"])],
  }, [
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
  ]],
  m1lf_blessings: [{
    p1: [m1j("Mew", ["junglehealing", "lunarblessing", "splash"])],
    p2: [m1j("Snorlax", ["tackle", "splash"])],
  }, [
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
  ]],
  // Weather heals con Blissey (330): Synthesis en sol +220 (33->253); Shore Up en arena +220 (92->312, residual 20->292).
  m1lf_synthesis_sun: [{
    p1: [m1j("Blissey", ["synthesis", "splash"])],
    p2: [m1jMon("Snorlax", "Drought", undefined, ["tackle", "splash"])],
  }, [
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
  ]],
  m1lf_shoreup_sand: [{
    p1: [m1j("Blissey", ["shoreup", "splash"])],
    p2: [m1jMon("Snorlax", "Sand Stream", undefined, ["tackle", "splash"])],
  }, [
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
  ]],
  m1lf_synthesis_rain: [{
    p1: [m1j("Blissey", ["synthesis", "splash"])],
    p2: [m1jMon("Snorlax", "Drizzle", undefined, ["tackle", "splash"])],
  }, [
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
  ]],
  // Growth en sol +2/+2 Atk/SpA; Poltergeist sin objeto falla sin RNG; con objeto -activate y 83 (27/110).
  m1lf_growth_sun: [{
    p1: [m1j("Mew", ["growth", "splash"])],
    p2: [m1jMon("Snorlax", "Drought", undefined, ["splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  m1lf_growth: [{
    p1: [m1j("Mew", ["growth", "splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  m1lf_poltergeist_noitem: [{
    p1: [m1j("Mew", ["poltergeist", "splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  m1lf_poltergeist: [{
    p1: [m1j("Mew", ["poltergeist", "splash"])],
    p2: [m1h("Pikachu", "Leftovers", ["splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  // Clangorous Soul 175->118 (-57) y Fillet Away 175->88 (-87), +1/+2 a los boosts.
  m1lf_clangoroussoul: [{
    p1: [m1j("Mew", ["clangoroussoul", "splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  m1lf_filletaway: [{
    p1: [m1j("Mew", ["filletaway", "splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  // Lash Out: T1 Growl (acc 0) + Lash Out (acc 23, crit 15, rol 0 = 100%) x2 -> 98 (Mew 77); T2 sin bajada 42 (35).
  m1lf_lashout: [{
    p1: [m1j("Mew", ["growl", "splash"])],
    p2: [m1j("Snorlax", ["lashout", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // Retaliate: Pikachu L5 cae por Seismic Toss [0]; T3 Retaliate x2 (Mew 90); T4 sin boost (Mew 47).
  m1lf_retaliate: [{
    p1: [m1j("Mew", ["seismictoss", "splash"])],
    p2: [m1j("Pikachu", ["splash"], { level: 5 }), m1j("Snorlax", ["retaliate", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "switch 2"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // Brine: Blastoise lleno 12 (142/154); tras 2 Night Shade [50] -> 54 (<= mitad): 23 (31/154).
  m1lf_brine_low: [{
    p1: [m1j("Mew", ["nightshade", "brine"])],
    p2: [m1j("Blastoise", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // Venoshock: 23 sin estado (212); con tox 45 (198->153) y residual 28 -> 125.
  m1lf_venoshock: [{
    p1: [m1j("Mew", ["venoshock", "toxic"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // Fell Stinger debilita a Snorlax L5 y gana +3 Atk.
  m1lf_fellstinger: [{
    p1: [m1j("Mew", ["fellstinger", "splash"])],
    p2: [m1j("Snorlax", ["splash"], { level: 5 })],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  // Thief / Covet roban Restos (33: 202/235); Corrosive Gas quita Restos; Incinerate quema Sitrus (213/235).
  m1lf_thief: [{
    p1: [m1j("Mew", ["thief", "splash"])],
    p2: [m1h("Snorlax", "Leftovers", ["splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  m1lf_covet: [{
    p1: [m1j("Mew", ["covet", "splash"])],
    p2: [m1h("Snorlax", "Leftovers", ["splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  m1lf_corrosivegas: [{
    p1: [m1j("Mew", ["corrosivegas", "splash"])],
    p2: [m1h("Snorlax", "Leftovers", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
  ]],
  m1lf_incinerate: [{
    p1: [m1j("Mew", ["incinerate", "splash"])],
    p2: [m1h("Snorlax", "Sitrus Berry", ["splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  // Pluck roba y come la Sitrus de Snorlax (Mew 150 -> 175).
  m1lf_pluck: [{
    p1: [m1j("Mew", ["pluck", "splash"])],
    p2: [m1h("Snorlax", "Sitrus Berry", ["tackle", "splash"])],
  }, [
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [0, 23, 15] },
  ]],
  // Stone Axe / Ceaseless Edge: 35 (200/235) + Stealth Rock / Spikes en el lado rival (tirada extra del secundario vacio).
  m1lf_stoneaxe: [{
    p1: [m1j("Mew", ["stoneaxe", "splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0] }]],
  m1lf_ceaselessedge: [{
    p1: [m1j("Mew", ["ceaselessedge", "splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0] }]],
  // Psych Up copia +2 Atk de Snorlax; Spite resta 4 PP de Tackle y luego de Splash; Synchronoise vs Exeggutor 42.
  m1lf_psychup: [{
    p1: [m1j("Mew", ["psychup", "splash"])],
    p2: [m1j("Snorlax", ["swordsdance", "splash"])],
  }, [
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
  ]],
  m1lf_spite: [{
    p1: [m1j("Mew", ["spite", "splash"])],
    p2: [m1j("Snorlax", ["tackle", "splash"])],
  }, [
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [0] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [0] },
  ]],
  m1lf_synchronoise: [{
    p1: [m1j("Mew", ["synchronoise", "splash"])],
    p2: [m1j("Exeggutor", ["splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  m1lf_synchronoise_immune: [{
    p1: [m1j("Mew", ["synchronoise", "splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  // Floral Healing (curan al rival): 3 Dragon Rage (115/235) y Floral +118 -> 233/235.
  m1lf_floral_heal: [{
    p1: [m1j("Mew", ["dragonrage", "floralhealing", "splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
  ]],
  // Sappy Seed (M1l-f x M1l-b): 54 (181/235) + Leech Seed; residual 29 -> 152; vs Planta (Exeggutor) 22 (148) sin semilla.
  m1lf_sappyseed: [{
    p1: [m1j("Mew", ["sappyseed", "splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  m1lf_sappyseed_grass: [{
    p1: [m1j("Mew", ["sappyseed", "splash"])],
    p2: [m1j("Exeggutor", ["splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  // ================= M1l-c: dormir, curacion y estados de equipo =================
  // Rest: Snorlax 100 -> 235, Random(2,5) raw0 consumido (se sobrescribe a 3); T2/T3 cant slp; T4 despierta y actua.
  m1lc_rest_cycle: [{ p1: [m1j("Mew", ["splash"])], p2: [m1j("Snorlax", ["rest", "splash"])] }, [
    { prep: { p2: { hp: 100 } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
  ]],
  m1lc_rest_fullhp: [{ p1: [m1j("Mew", ["splash"])], p2: [m1j("Snorlax", ["rest"])] }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
  ]],
  m1lc_rest_insomnia: [{ p1: [m1j("Mew", ["splash"])], p2: [m1jMon("Snorlax", "Insomnia", undefined, ["rest"])] }, [
    { prep: { p2: { hp: 100 } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
  ]],
  m1lc_rest_vitalspirit: [{ p1: [m1j("Mew", ["splash"])], p2: [m1jMon("Snorlax", "Vital Spirit", undefined, ["rest"])] }, [
    { prep: { p2: { hp: 100 } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
  ]],
  m1lc_rest_sweetveil: [{ p1: [m1j("Mew", ["splash"])], p2: [m1jMon("Snorlax", "Sweet Veil", undefined, ["rest"])] }, [
    { prep: { p2: { hp: 100 } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
  ]],
  m1lc_rest_lum: [{ p1: [m1j("Mew", ["splash"])], p2: [m1h("Snorlax", "Lum Berry", ["rest"])] }, [
    { prep: { p2: { hp: 100 } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
  ]],
  m1lc_rest_electricterrain: [{ p1: [m1j("Mew", ["electricterrain", "splash"])], p2: [m1j("Snorlax", ["rest", "splash"])] }, [
    { prep: { p2: { hp: 100 } }, choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
  ]],
  // Sleep Talk: T1 Random(3)=0 -> Tackle (Mew 175->150); T2 Random(3)=1 -> Snore 21 (150->129) + flinch 99; T3 despierta y falla.
  m1lc_sleep_talk: [{ p1: [m1j("Mew", ["splash"])], p2: [m1j("Snorlax", ["sleeptalk", "tackle", "snore", "rest"])] }, [
    { prep: { p2: { status: "slp", time: 3 } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0, 23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [1, 0, 23, 15, 99] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
  ]],
  m1lc_sleep_talk_rest: [{ p1: [m1j("Mew", ["splash"])], p2: [m1j("Snorlax", ["sleeptalk", "rest"])] }, [
    { prep: { p2: { hp: 100, status: "slp", time: 3 } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [1] },
  ]],
  m1lc_sleep_talk_no_eligible: [{ p1: [m1j("Mew", ["splash"])], p2: [m1j("Snorlax", ["sleeptalk", "focuspunch", "solarbeam", "celebrate"])] }, [
    { prep: { p2: { status: "slp", time: 3 } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
  ]],
  m1lc_sleep_talk_awake: [{ p1: [m1j("Mew", ["splash"])], p2: [m1j("Snorlax", ["sleeptalk", "tackle"])] }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
  ]],
  m1lc_sleep_talk_pp0: [{ p1: [m1j("Mew", ["splash"])], p2: [m1j("Snorlax", ["sleeptalk", "tackle"])] }, [
    { prep: { p2: { status: "slp", time: 2, pp: { tackle: 0 } } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0, 23, 15] },
  ]],
  m1lc_sleep_talk_snore_soundproof: [{ p1: [m1jMon("Mew", "Soundproof", undefined, ["splash"])], p2: [m1j("Snorlax", ["sleeptalk", "snore"])] }, [
    { prep: { p2: { status: "slp", time: 3 } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
  ]],
  // Snore: dormido contra Shuckle mas lento, 5 de dano y flinch 30% (raw 0) que evita Splash; despierto falla sin RNG.
  m1lc_snore_sleep_flinch: [{ p1: [m1j("Snorlax", ["snore"])], p2: [m1j("Shuckle", ["splash"])] }, [
    { prep: { p1: { status: "slp", time: 4 } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0] },
  ]],
  m1lc_snore_awake: [{ p1: [m1j("Mew", ["splash"])], p2: [m1j("Snorlax", ["snore"])] }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
  ]],
  m1lc_snore_soundproof: [{ p1: [m1jMon("Mew", "Soundproof", undefined, ["splash"])], p2: [m1j("Snorlax", ["snore"])] }, [
    { prep: { p2: { status: "slp", time: 4 } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
  ]],
  // Dream Eater: despierto -immune sin tirada; dormido 52 de dano y drena 26; Dark inmune antes de TryImmunity.
  m1lc_dreameater_awake: [{ p1: [m1j("Mew", ["dreameater"])], p2: [m1j("Snorlax", ["splash"])] }, [
    { prep: { p1: { hp: 100 } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
  ]],
  m1lc_dreameater_sleep: [{ p1: [m1j("Mew", ["dreameater"])], p2: [m1j("Snorlax", ["splash"])] }, [
    { prep: { p1: { hp: 100 }, p2: { status: "slp", time: 4 } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1lc_dreameater_dark: [{ p1: [m1j("Mew", ["dreameater"])], p2: [m1j("Umbreon", ["splash"])] }, [
    { prep: { p2: { status: "slp", time: 4 } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
  ]],
  // Pain Split: 100/235 -> 167/167; 30/10 -> 20/20; 330/14 -> 172/14 (clamp); Ghost no es inmune.
  m1lc_painsplit_equal: [{ p1: [m1j("Mew", ["painsplit", "splash"])], p2: [m1j("Snorlax", ["splash"])] }, [
    { prep: { p1: { hp: 100 } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
  ]],
  m1lc_painsplit_low: [{ p1: [m1j("Mew", ["painsplit"])], p2: [m1j("Snorlax", ["splash"])] }, [
    { prep: { p1: { hp: 30 }, p2: { hp: 10 } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
  ]],
  m1lc_painsplit_clamp: [{ p1: [m1j("Blissey", ["painsplit"])], p2: [{ species: "Snorlax", level: 1, ability: "Run Away", moves: ["splash"] }] }, [
    { prep: { p1: { hp: 330 } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
  ]],
  m1lc_painsplit_ghost: [{ p1: [m1j("Mew", ["painsplit"])], p2: [m1j("Gengar", ["splash"])] }, [
    { prep: { p1: { hp: 100 }, p2: { hp: 130 } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
  ]],
  // Belly Drum: 118 -> 1 y SetBoost Atk +6; T2 Tackle con +6 hace 99 (Mew 175 -> 76); 117 falla; Atk +6 falla.
  m1lc_bellydrum_ok: [{ p1: [m1j("Mew", ["splash"])], p2: [m1j("Snorlax", ["bellydrum", "tackle"])] }, [
    { prep: { p2: { hp: 118 } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [0, 23, 15] },
  ]],
  m1lc_bellydrum_117: [{ p1: [m1j("Mew", ["splash"])], p2: [m1j("Snorlax", ["bellydrum"])] }, [
    { prep: { p2: { hp: 117 } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
  ]],
  m1lc_bellydrum_atk6: [{ p1: [m1j("Mew", ["splash"])], p2: [m1j("Snorlax", ["bellydrum"])] }, [
    { prep: { p2: { hp: 200, boosts: { atk: 6 } } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
  ]],
  m1lc_bellydrum_mirrorherb: [{ p1: [m1h("Mew", "Mirror Herb", ["splash"])], p2: [m1j("Snorlax", ["bellydrum"])] }, [
    { prep: { p2: { hp: 118 } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
  ]],
  // Haze limpia todo (ambos lados, precision/evasion); Clear Smog limpia solo al objetivo tras el dano (crit raw0, roll raw23->7: 235->191).
  m1lc_haze: [{ p1: [m1j("Mew", ["haze", "splash"])], p2: [m1j("Snorlax", ["splash"])] }, [
    { prep: { p1: { boosts: { atk: 2, evasion: 1 } }, p2: { boosts: { def: 2, spd: -1 } } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
  ]],
  m1lc_clearsmog: [{ p1: [m1j("Mew", ["clearsmog", "swordsdance"])], p2: [m1j("Snorlax", ["splash"])] }, [
    { prep: { p1: { boosts: { atk: 2 } }, p2: { boosts: { def: 2, spd: -1 } } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23] },
  ]],
  m1lc_clearsmog_steel: [{ p1: [m1j("Mew", ["clearsmog"])], p2: [m1j("Registeel", ["splash"])] }, [
    { prep: { p2: { boosts: { def: 2 } } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
  ]],
  m1lc_clearsmog_ko: [{ p1: [m1j("Mew", ["clearsmog"])], p2: [{ species: "Snorlax", level: 5, ability: "Run Away", moves: ["splash"] }] }, [
    { prep: { p2: { boosts: { def: 2 } } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23] },
  ]],
  // Heal Bell / Aromatherapy: curan todo el equipo (incluidos banca con Soundproof/Sap Sipper: en banca se ignoran
  // las habilidades) y fallan si no hay nada que curar. Throat Spray se activa con Heal Bell (sound).
  m1lc_healbell_party: [{ p1: [m1j("Mew", ["healbell", "splash"]), m1j("Pikachu", ["splash"]), m1j("Snorlax", ["splash"])], p2: [m1j("Jolteon", ["toxic", "willowisp", "splash"])] }, [
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "switch 2"], ["p2", "move 2"]], queue: [0] },
    { choices: [["p1", "switch 3"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "switch 2"], ["p2", "move 3"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 3"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 3"]], queue: [] },
  ]],
  m1lc_healbell_soundproof: [{ p1: [m1j("Mew", ["healbell"]), m1jMon("Pikachu", "Soundproof", undefined, ["splash"]), m1j("Snorlax", ["splash"])], p2: [m1j("Snorlax", ["splash"])] }, [
    { prep: { p1: { status: "psn" }, bench: { p1: { 1: { status: "brn" }, 2: { status: "tox", stage: 3 } } } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
  ]],
  m1lc_healbell_nothing: [{ p1: [m1j("Mew", ["healbell"])], p2: [m1j("Snorlax", ["splash"])] }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
  ]],
  m1lc_healbell_throatspray: [{ p1: [m1h("Mew", "Throat Spray", ["healbell"]), m1j("Pikachu", ["splash"])], p2: [m1j("Snorlax", ["splash"])] }, [
    { prep: { p1: { status: "psn" }, bench: { p1: { 1: { status: "brn" } } } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
  ]],
  m1lc_aromatherapy_party: [{ p1: [m1j("Mew", ["aromatherapy"]), m1jMon("Pikachu", "Sap Sipper", undefined, ["splash"]), m1j("Snorlax", ["splash"])], p2: [m1j("Snorlax", ["splash"])] }, [
    { prep: { p1: { status: "psn" }, bench: { p1: { 1: { status: "brn" }, 2: { status: "tox" } } } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
  ]],
  m1lc_aromatherapy_nothing: [{ p1: [m1j("Mew", ["aromatherapy"])], p2: [m1j("Snorlax", ["splash"])] }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
  ]],
  // Wish: T1 Mew 100; T2 repetir Wish falla y el residual cura 75 -> 175; T3 no repite.
  m1lc_wish_basic: [{ p1: [m1j("Mew", ["wish", "splash"])], p2: [m1j("Snorlax", ["splash"])] }, [
    { prep: { p1: { hp: 100 } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
  ]],
  m1lc_wish_switch: [{ p1: [m1j("Mew", ["wish", "splash"]), m1j("Pikachu", ["splash"])], p2: [m1j("Snorlax", ["splash"])] }, [
    { prep: { p1: { hp: 100 }, bench: { p1: { 1: { hp: 50 } } } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "switch 2"], ["p2", "move 1"]], queue: [] },
  ]],
  m1lc_wish_full: [{ p1: [m1j("Mew", ["wish", "splash"]), m1j("Pikachu", ["splash"])], p2: [m1j("Snorlax", ["splash"])] }, [
    { prep: { p1: { hp: 100 } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "switch 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
  ]],
  m1lc_wish_residual_order: [{ p1: [m1h("Mew", "Leftovers", ["wish", "splash"])], p2: [m1j("Snorlax", ["splash"])] }, [
    { prep: { p1: { hp: 100, status: "brn" } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
  ]],
  // Healing Wish con SR en p1: Pikachu 20 psn en banca entra y se cura a 110 ANTES de SR (-> 97/110) y sin psn.
  m1lc_healingwish_sr: [{ p1: [m1j("Mew", ["splash", "healingwish"]), m1j("Pikachu", ["splash"])], p2: [m1j("Snorlax", ["stealthrock", "splash"])] }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
    { prep: { bench: { p1: { 1: { hp: 20, status: "psn" } } } }, choices: [["p1", "switch 2"]], queue: [] },
  ]],
  m1lc_healingwish_nobench: [{ p1: [m1j("Mew", ["healingwish"])], p2: [m1j("Snorlax", ["splash"])] }, [
    { prep: { p1: { hp: 50 } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
  ]],
  m1lc_healingwish_full_keeps: [{ p1: [m1j("Mew", ["healingwish"]), m1j("Pikachu", ["splash"]), m1j("Snorlax", ["splash"])], p2: [m1j("Blastoise", ["splash"])] }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "switch 2"]], queue: [] },
    { prep: { bench: { p1: { 2: { hp: 100 } } } }, choices: [["p1", "switch 3"], ["p2", "move 1"]], queue: [] },
  ]],
  m1lc_healingwish_slot_exists: [{ p1: [m1j("Mew", ["healingwish"]), m1j("Pikachu", ["healingwish"]), m1j("Snorlax", ["splash"])], p2: [m1j("Blastoise", ["splash"])] }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "switch 2"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { prep: { bench: { p1: { 2: { hp: 100 } } } }, choices: [["p1", "switch 3"]], queue: [] },
  ]],
  // Lunar Dance: Pikachu en banca 50 PS brn con PP gastado; Mew cae; Pikachu entra 110 PS sin estado y PP al maximo de Showdown.
  m1lc_lunardance_pp: [{ p1: [m1j("Mew", ["lunardance", "splash"]), m1j("Pikachu", ["thunderbolt", "tackle"])], p2: [m1j("Snorlax", ["splash"])] }, [
    { prep: { bench: { p1: { 1: { hp: 50, status: "brn", pp: { thunderbolt: 5, tackle: 10 } } } } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { prep: { bench: { p1: { 1: { pp: { thunderbolt: 5, tackle: 10 } } } } }, choices: [["p1", "switch 2"]], queue: [], showpp: true },
  ]],
  // ================= M1l-c x M1l-d: Sleep Talk con Bide/movimientos BP0/selfdestruct =================
  // Bide tiene flags.nosleeptalk: unico movimiento aparte de Sleep Talk en el set -> sin elegibles (-fail, sin RNG).
  m1lc_st_bide_excluded: [{ p1: [m1j("Mew", ["splash"])], p2: [m1j("Snorlax", ["sleeptalk", "bide"])] }, [
    { prep: { p2: { status: "slp", time: 4 } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
  ]],
  // Sleep Talk -> Stockpile (Random(2)=0) y al turno siguiente -> Spit Up (Random(2)=1): BP 100 y consume Stockpile.
  m1lc_st_stockpile_spitup: [{ p1: [m1j("Mew", ["splash"])], p2: [m1j("Snorlax", ["sleeptalk", "stockpile", "spitup"])] }, [
    { prep: { p2: { status: "slp", time: 4 } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [1, 0, 23, 15] },
  ]],
  // Sleep Talk -> Spit Up/Swallow sin capas: fallan noeffect (resultado del movimiento llamado).
  m1lc_st_spitup_nostock: [{ p1: [m1j("Mew", ["splash"])], p2: [m1j("Snorlax", ["sleeptalk", "spitup"])] }, [
    { prep: { p2: { status: "slp", time: 3 } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
  ]],
  // Sleep Talk -> Explosion (selfdestruct always): el usuario cae antes del dano y Mew recibe el golpe.
  m1lc_st_explosion: [{ p1: [m1j("Mew", ["splash"])], p2: [m1j("Snorlax", ["sleeptalk", "explosion"])] }, [
    { prep: { p2: { status: "slp", time: 3 } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0, 23, 15] },
  ]],
  // Sleep Talk -> Final Gambit (selfdestruct ifHit): ambos caen (dano = PS actual de Snorlax antes del golpe).
  m1lc_st_finalgambit: [{ p1: [m1j("Mew", ["splash"])], p2: [m1j("Snorlax", ["sleeptalk", "finalgambit"])] }, [
    { prep: { p2: { status: "slp", time: 3 } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
  ]],
  // Sleep Talk -> Fling sin objeto: falla noitem sin tiradas extra.
  m1lc_st_fling_noitem: [{ p1: [m1j("Mew", ["splash"])], p2: [m1j("Snorlax", ["sleeptalk", "fling"])] }, [
    { prep: { p2: { status: "slp", time: 3 } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
  ]],
  // Sleep Talk -> Healing Wish con banca: Snorlax cae y Pikachu en banca (50 PS brn) entra curado.
  m1lc_st_healingwish: [{ p1: [m1j("Snorlax", ["sleeptalk", "healingwish"]), m1j("Pikachu", ["splash"])], p2: [m1j("Mew", ["splash"])] }, [
    { prep: { p1: { status: "slp", time: 3 }, bench: { p1: { 1: { hp: 50, status: "brn" } } } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "switch 2"], ["p2", "move 1"]], queue: [] },
  ]],
  // ================= M1l-c x M1l-f: Sleep Talk con movimientos M1l-f, Gastro Acid y Retaliate =================
  // Sleep Talk -> Knock Off (unico elegible, Random(1)=0): dano con objeto y lo quita (Mew Leftovers); Snorlax duerme.
  m1lc_st_knockoff: [{ p1: [m1h("Mew", "Leftovers", ["splash"])], p2: [m1j("Snorlax", ["sleeptalk", "knockoff"])] }, [
    { prep: { p2: { status: "slp", time: 3 } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0, 23, 15] },
  ]],
  // Sleep Talk -> Trick (accuracy 100): intercambia Choice Band (Mew) y Leftovers (Snorlax).
  m1lc_st_trick: [{ p1: [m1h("Mew", "Choice Band", ["splash"])], p2: [m1h("Snorlax", "Leftovers", ["sleeptalk", "trick"])] }, [
    { prep: { p2: { status: "slp", time: 3 } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0] },
  ]],
  // Sleep Talk -> Strength Sap: Mew Atk -1 y Snorlax (100 PS) cura la stat Atk de Mew.
  m1lc_st_strengthsap: [{ p1: [m1j("Mew", ["splash"])], p2: [m1j("Snorlax", ["sleeptalk", "strengthsap"])] }, [
    { prep: { p2: { hp: 100, status: "slp", time: 3 } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0] },
  ]],
  // Sleep Talk -> Core Enforcer contra Bronzong (Levitate, ya movio): Gastro Acid suprime Levitate.
  m1lc_st_coreenforcer: [{ p1: [m1j("Snorlax", ["sleeptalk", "coreenforcer"])], p2: [m1jMon("Bronzong", "Levitate", undefined, ["splash"])] }, [
    { prep: { p1: { status: "slp", time: 3 } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0, 23, 15] },
  ]],
  // Sleep Talk -> Poltergeist contra Mew con Leftovers: -activate y dano; Leftovers cura al final.
  m1lc_st_poltergeist: [{ p1: [m1j("Snorlax", ["sleeptalk", "poltergeist"])], p2: [m1h("Mew", "Leftovers", ["splash"])] }, [
    { prep: { p1: { status: "slp", time: 3 } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0, 23, 15] },
  ]],
  // Sleep Talk -> Purify sobre Mew quemado: cura el estado y Snorlax (100 PS) cura ceil(maxPS/2) = 118 -> 218.
  m1lc_st_purify: [{ p1: [m1j("Mew", ["splash"])], p2: [m1j("Snorlax", ["sleeptalk", "purify"])] }, [
    { prep: { p1: { status: "brn" }, p2: { hp: 100, status: "slp", time: 3 } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
  ]],
  // Rest con Insomnia + Gastro Acid: Core Enforcer de Mew L5 (mas lento, Snorlax ya movio) suprime Insomnia; T2 Rest duerme.
  m1lc_rest_gastroacid: [{ p1: [m1j("Mew", ["coreenforcer", "splash"], { level: 5 })], p2: [m1jMon("Snorlax", "Insomnia", undefined, ["splash", "rest"])] }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { prep: { p2: { hp: 100 } }, choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0] },
  ]],
  // Healing Wish de Mew (cae) y T2 entra Snorlax con Retaliate: T3 Retaliate x2 (faintedLastTurn) y T4 sin boost.
  m1lc_healingwish_retaliate: [{ p1: [m1j("Mew", ["healingwish"]), m1j("Snorlax", ["retaliate", "splash"], { level: 5 })], p2: [m1j("Blissey", ["splash"])] }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "switch 2"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // ================= M1l-c x M1l-e: [notarget] reordenado, pivotes, Baton Pass, Z-HealReplacement y Revival =================
  // Sleep Talk -> Tackle con el rival ya debilitado (Mew Explosion): notarget sin gastar PP de Tackle ni lastMove.
  m1lc_st_notarget_foefaint: [{ p1: [m1j("Snorlax", ["sleeptalk", "tackle"])], p2: [m1j("Mew", ["explosion", "splash"]), m1j("Snorlax", ["splash"])] }, [
    { prep: { p1: { status: "slp", time: 3 } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0] },
  ]],
  // Sleep Talk -> U-turn: dana a Mew y pivotea a Pikachu; sin gastar PP de U-turn ni fijar lastMove.
  m1lc_st_uturn_pivot: [{ p1: [m1j("Snorlax", ["sleeptalk", "uturn"]), m1j("Pikachu", ["splash"])], p2: [m1j("Mew", ["splash"])] }, [
    { prep: { p1: { status: "slp", time: 3 } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0, 23, 15] },
    { choices: [["p1", "switch 2"]], queue: [] },
  ]],
  // Wish T1, U-turn T2 a Snorlax (50 PS en banca): el residual del turno 2 cura a Snorlax 50 -> 137.
  m1lc_wish_uturn_pivot: [{ p1: [m1j("Mew", ["wish", "uturn", "splash"]), m1j("Snorlax", ["splash"])], p2: [m1j("Blissey", ["splash"])] }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { prep: { bench: { p1: { 1: { hp: 50 } } } }, choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "switch 2"]], queue: [] },
  ]],
  // Healing Wish T1 (Pikachu lleno no la consume), Z-Parting Shot T3 (healreplacement) y T4 entra Snorlax 100 PS: orden de
  // insercion healingwish -> healreplacement (Showdown: Healing Wish cura y consume; healreplacement no cura y se consume).
  m1lc_healingwish_healreplacement_order: [{
    p1: [m1j("Mew", ["healingwish"]), m1jMon("Pikachu", "Run Away", "Darkinium Z", ["partingshot", "splash"]), m1j("Snorlax", ["splash"])],
    p2: [m1j("Blissey", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "switch 2"]], queue: [] },
    { choices: [["p1", "move 1 zmove"], ["p2", "move 1"]], queue: [0] },
    { prep: { bench: { p1: { 2: { hp: 100 } } } }, choices: [["p1", "switch 3"]], queue: [] },
  ], "gen9nationaldexag"],
  // Sleep Talk -> Baton Pass: pasa +2 Atk a Pikachu y pivotea; sin gastar PP/lastMove de Baton Pass.
  m1lc_st_batonpass: [{ p1: [m1j("Snorlax", ["sleeptalk", "batonpass"]), m1j("Pikachu", ["splash"])], p2: [m1j("Mew", ["splash"])] }, [
    { prep: { p1: { status: "slp", time: 3, boosts: { atk: 2 } } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "switch 2"]], queue: [] },
  ]],
  // Revival Blessing con Healing Wish pendiente: Pikachu L5 cae T1, Mew1 Healing Wish cae T3 (Mew2 entra lleno T4 y el slot
  // persiste), Mew2 revive a Pikachu T5-T6 y T7 entra Pikachu a media vida curado por Healing Wish.
  m1lc_revival_healingwish: [{
    p1: [m1j("Pikachu", ["splash"], { level: 5 }), m1j("Mew", ["healingwish", "splash"]), m1j("Mew", ["revivalblessing", "splash"])],
    p2: [m1j("Snorlax", ["tackle", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "switch 2"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "switch 3"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "switch 2"]], queue: [] },
    { choices: [["p1", "switch 2"], ["p2", "move 2"]], queue: [] },
  ]],
  // Sleep Talk -> Chilly Reception: cambia a nieve y pivotea sin emitir -prepare (BeforeMove omitido en llamados).
  m1lc_st_chillyreception: [{ p1: [m1j("Snorlax", ["sleeptalk", "chillyreception"]), m1j("Pikachu", ["splash"])], p2: [m1j("Mew", ["splash"])] }, [
    { prep: { p1: { status: "slp", time: 3 } }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "switch 2"]], queue: [] },
  ]],
  // ================= M1l-d: movimientos daninos con basePower 0 =================
  m1ld_ohko_fissure_hit: [{ p1: [m1j("Mew", ["fissure"])], p2: [m1j("Snorlax", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] }]],
  m1ld_ohko_fissure_miss: [{ p1: [m1j("Mew", ["fissure"])], p2: [m1j("Snorlax", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [30] }]],
  m1ld_ohko_level_boost: [{ p1: [m1j("Mew", ["fissure"])], p2: [m1j("Snorlax", ["splash"], { level: 5 })] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [74] }]],
  m1ld_ohko_level_miss: [{ p1: [m1j("Mew", ["fissure"])], p2: [m1j("Snorlax", ["splash"], { level: 5 })] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [75] }]],
  m1ld_ohko_level_immune: [{ p1: [m1j("Mew", ["fissure"], { level: 5 })], p2: [m1j("Snorlax", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  m1ld_ohko_sheercold_ice_immune: [{ p1: [m1j("Mew", ["sheercold"])], p2: [m1j("Glalie", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  m1ld_ohko_sheercold_acc20: [{ p1: [m1j("Mew", ["sheercold"])], p2: [m1j("Snorlax", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [19] }]],
  m1ld_ohko_sheercold_iceuser_29: [{ p1: [m1j("Glalie", ["sheercold"])], p2: [m1j("Snorlax", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [29] }]],
  m1ld_ohko_focus_sash: [{ p1: [m1j("Mew", ["fissure"])], p2: [m1h("Snorlax", "Focus Sash", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] }]],
  m1ld_ohko_flying_immune: [{ p1: [m1j("Mew", ["fissure"])], p2: [m1j("Pidgeot", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  m1ld_ohko_evasion: [{ p1: [m1j("Mew", ["splash", "fissure"])], p2: [m1j("Snorlax", ["doubleteam", "splash"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
      { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [29] },
    ]],
  m1ld_counter_tackle: [{ p1: [m1j("Mew", ["counter"])], p2: [m1j("Snorlax", ["tackle"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0] }]],
  m1ld_counter_fail: [{ p1: [m1j("Mew", ["counter"])], p2: [m1j("Snorlax", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  m1ld_counter_ghost: [{ p1: [m1j("Mew", ["counter"])], p2: [m1j("Gengar", ["shadowclaw"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 7, 15] }]],
  m1ld_counter_bulletseed: [{ p1: [m1j("Mew", ["counter"])], p2: [m1j("Snorlax", ["bulletseed"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0, 23, 15, 23, 15, 0] }]],
  m1ld_counter_seismictoss: [{ p1: [m1j("Mew", ["counter"])], p2: [m1j("Snorlax", ["seismictoss"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0] }]],
  m1ld_mirrorcoat_swift: [{ p1: [m1j("Mew", ["mirrorcoat"])], p2: [m1j("Snorlax", ["swift"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 0] }]],
  m1ld_mirrorcoat_nightshade: [{ p1: [m1j("Mew", ["mirrorcoat"])], p2: [m1j("Snorlax", ["nightshade"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0] }]],
  m1ld_metalburst: [{ p1: [m1j("Mew", ["tackle"])], p2: [m1j("Snorlax", ["metalburst"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0] }]],
  m1ld_metalburst_fail: [{ p1: [m1j("Mew", ["metalburst"])], p2: [m1j("Snorlax", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  m1ld_metalburst_seismictoss: [{ p1: [m1j("Mew", ["seismictoss"])], p2: [m1j("Snorlax", ["metalburst"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0] }]],
  m1ld_comeuppance: [{ p1: [m1j("Mew", ["tackle"])], p2: [m1j("Snorlax", ["comeuppance"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0] }]],
  m1ld_metalburst_next_turn_fail: [{ p1: [m1j("Mew", ["tackle", "splash"])], p2: [m1j("Snorlax", ["metalburst"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0] },
      { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    ]],
  m1ld_endeavor_equal: [{ p1: [m1j("Mew", ["splash", "endeavor"])], p2: [m1j("Snorlax", ["seismictoss", "splash"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
      { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0] },
      { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
    ]],
  m1ld_endeavor_ghost: [{ p1: [m1j("Mew", ["endeavor"])], p2: [m1j("Gengar", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  m1ld_finalgambit: [{ p1: [m1j("Mew", ["finalgambit"])], p2: [m1j("Snorlax", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] }]],
  m1ld_finalgambit_ghost: [{ p1: [m1j("Mew", ["finalgambit"])], p2: [m1j("Gengar", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  m1ld_explosion: [{ p1: [m1j("Mew", ["explosion"])], p2: [m1j("Snorlax", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  m1ld_explosion_ghost: [{ p1: [m1j("Mew", ["explosion"])], p2: [m1j("Gengar", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  m1ld_selfdestruct: [{ p1: [m1j("Mew", ["selfdestruct"])], p2: [m1j("Snorlax", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  m1ld_mistyexplosion: [{ p1: [m1j("Mew", ["mistyexplosion"])], p2: [m1j("Snorlax", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  m1ld_beatup_3: [{
    p1: [m1j("Mew", ["beatup"]), m1j("Snorlax", ["splash"]), m1j("Pikachu", ["splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 23, 15, 23, 15] }]],
  m1ld_beatup_1: [{ p1: [m1j("Mew", ["beatup"])], p2: [m1j("Snorlax", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  m1ld_beatup_order: [{
    p1: [m1j("Rayquaza", ["splash"]), m1j("Mew", ["beatup"]), m1j("Pikachu", ["splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "switch 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 23, 15, 23, 15] },
  ]],
  m1ld_magnitude: [{ p1: [m1j("Mew", ["magnitude"])], p2: [m1j("Snorlax", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [99, 0, 23, 15] }]],
  m1ld_present_heal: [{ p1: [m1j("Mew", ["seismictoss", "present"])], p2: [m1j("Snorlax", ["splash"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
      { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 0] },
    ]],
  m1ld_present_heal_full: [{ p1: [m1j("Mew", ["present"])], p2: [m1j("Snorlax", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0] }]],
  m1ld_present_damage40: [{ p1: [m1j("Mew", ["present"])], p2: [m1j("Snorlax", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [5, 0, 23, 15] }]],
  m1ld_present_damage80: [{ p1: [m1j("Mew", ["present"])], p2: [m1j("Snorlax", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [6, 0, 23, 15] }]],
  m1ld_present_damage120: [{ p1: [m1j("Mew", ["present"])], p2: [m1j("Snorlax", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [9, 0, 23, 15] }]],
  m1ld_present_miss: [{ p1: [m1j("Mew", ["present"])], p2: [m1j("Snorlax", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [5, 99] }]],
  m1ld_present_ghost: [{ p1: [m1j("Mew", ["present"])], p2: [m1j("Gengar", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [5] }]],
  m1ld_psywave: [{ p1: [m1j("Mew", ["psywave"])], p2: [m1j("Snorlax", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 99] }]],
  m1ld_superfang: [{ p1: [m1j("Mew", ["superfang"])], p2: [m1j("Snorlax", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] }]],
  m1ld_superfang_ghost: [{ p1: [m1j("Mew", ["superfang"])], p2: [m1j("Gengar", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  m1ld_ruination: [{ p1: [m1j("Mew", ["ruination"])], p2: [m1j("Snorlax", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] }]],
  m1ld_naturesmadness: [{ p1: [m1j("Mew", ["naturesmadness"])], p2: [m1j("Snorlax", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] }]],
  m1ld_fling_leftovers: [{ p1: [m1h("Mew", "Leftovers", ["fling"])], p2: [m1j("Snorlax", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  m1ld_fling_noitem: [{ p1: [m1j("Mew", ["fling"])], p2: [m1j("Snorlax", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  m1ld_fling_sitrus_heal: [{ p1: [m1h("Mew", "Sitrus Berry", ["seismictoss", "fling"])], p2: [m1j("Snorlax", ["splash"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
      { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    ]],
  m1ld_fling_flameorb: [{ p1: [m1h("Mew", "Flame Orb", ["fling"])], p2: [m1j("Snorlax", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0] }]],
  m1ld_fling_miss_consumes: [{ p1: [m1h("Mew", "Sitrus Berry", ["splash", "fling"])], p2: [m1j("Snorlax", ["doubleteam", "splash"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
      { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [99] },
    ]],
  m1ld_fling_whiteherb: [{ p1: [m1h("Mew", "White Herb", ["growl", "fling"])], p2: [m1j("Snorlax", ["splash"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
      { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    ]],
  m1ld_naturalgift_sitrus: [{ p1: [m1h("Mew", "Sitrus Berry", ["naturalgift"])], p2: [m1j("Snorlax", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  m1ld_naturalgift_lum: [{ p1: [m1h("Mew", "Lum Berry", ["naturalgift"])], p2: [m1j("Snorlax", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  m1ld_naturalgift_noitem: [{ p1: [m1j("Mew", ["naturalgift"])], p2: [m1j("Snorlax", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  m1ld_naturalgift_leftovers: [{ p1: [m1h("Mew", "Leftovers", ["naturalgift"])], p2: [m1j("Snorlax", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  m1ld_naturalgift_immune: [{ p1: [m1h("Mew", "Sitrus Berry", ["naturalgift"])], p2: [m1j("Umbreon", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  m1ld_stockpile_spitup: [{ p1: [m1j("Mew", ["stockpile", "spitup"])], p2: [m1j("Snorlax", ["splash"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
      { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    ]],
  m1ld_stockpile_spitup_1: [{ p1: [m1j("Mew", ["stockpile", "spitup"])], p2: [m1j("Snorlax", ["splash"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
      { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    ]],
  m1ld_stockpile_spitup_3: [{ p1: [m1j("Mew", ["stockpile", "spitup"])], p2: [m1j("Snorlax", ["splash"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
      { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    ]],
  m1ld_spitup_nostockpile: [{ p1: [m1j("Mew", ["spitup"])], p2: [m1j("Snorlax", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  m1ld_swallow_nostockpile: [{ p1: [m1j("Mew", ["swallow"])], p2: [m1j("Snorlax", ["splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  m1ld_stockpile_max: [{ p1: [m1j("Mew", ["stockpile"])], p2: [m1j("Snorlax", ["splash"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    ]],
  m1ld_spitup_ghost: [{ p1: [m1j("Mew", ["stockpile", "spitup"])], p2: [m1j("Gengar", ["splash"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
      { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    ]],
  m1ld_stockpile_swallow_full: [{ p1: [m1j("Mew", ["stockpile", "swallow", "stompingtantrum"])], p2: [m1j("Snorlax", ["splash"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
      { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
      { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [0, 23, 15] },
    ]],
  m1ld_stockpile_swallow_heal: [{ p1: [m1j("Mew", ["stockpile", "swallow"])], p2: [m1j("Snorlax", ["tackle"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
      { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    ]],
  m1ld_stockpile2_swallow: [{ p1: [m1j("Mew", ["stockpile", "swallow"])], p2: [m1j("Snorlax", ["seismictoss"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
      { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0] },
    ]],
  // Regresiones revision fresca de objetos M1h2-M1h5
  // Hydration usa el clima efectivo: con Utility Umbrella en lluvia no cura la quemadura (sigue brn); sin paraguas si.
  itemsrev_hydration_umbrella: [{
    p1: [m1hAb("Blastoise", "Hydration", "Utility Umbrella", ["splash"])],
    p2: [m1hAb("Pelipper", "Drizzle", undefined, ["willowisp", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
  ]],
  itemsrev_hydration_noumbrella: [{
    p1: [m1hAb("Blastoise", "Hydration", undefined, ["splash"])],
    p2: [m1hAb("Pelipper", "Drizzle", undefined, ["willowisp", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
  ]],
  // Micle Berry con Stealth Rock (foeSide): no pasa por hitStepAccuracy, no consume Micle; Thunder (84 con Micle) acierta con 83.
  itemsrev_micle_stealthrock: [{
    p1: [m1h("Mew", undefined, ["splash"])],
    p2: [m1h("Snorlax", "Micle Berry", ["splash", "stealthrock", "thunder"])],
  }, [
    { hp: { p2: 30 }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 3"]], queue: [83, 1, 15, 99] },
  ]],
  // Mascara de Ogerpon: la forma -Tera existente tambien recibe x1.2 (Tackle 30 vs 25: Snorlax 205 vs 210).
  itemsrev_ogerpon_tera_mask: [{
    p1: [m1h("Ogerpon-Wellspring-Tera", "Wellspring Mask", ["tackle"])],
    p2: [m1h("Snorlax", undefined, ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1, 15] },
  ]],
  m1m_doubles_surf_spread: [{ p1: [m1m("Mew", "Run Away", ["surf"]), m1m("Snorlax", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])], p2: [m1m("Pikachu", "Run Away", ["splash"]), m1m("Blastoise", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])] }, [
    { choices: [["p1","move 1, move 1"],["p2","move 1, move 1"]], queue: [0,0,0,0,0,0,0,23,15,23,15,23,15] },
  ], { formatid: "gen9doublescustomgame" }],
  m1m_doubles_eq_spread: [{ p1: [m1m("Mew", "Run Away", ["earthquake"]), m1m("Snorlax", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])], p2: [m1m("Pikachu", "Run Away", ["splash"]), m1m("Blastoise", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])] }, [
    { choices: [["p1","move 1, move 1"],["p2","move 1, move 1"]], queue: [0,0,0,0,0,0,0,23,15,23,15,23,15] },
  ], { formatid: "gen9doublescustomgame" }],
  m1m_doubles_dgleam_2foes: [{ p1: [m1m("Mew", "Run Away", ["dazzlinggleam"]), m1m("Snorlax", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])], p2: [m1m("Pikachu", "Run Away", ["splash"]), m1m("Blastoise", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])] }, [
    { choices: [["p1","move 1, move 1"],["p2","move 1, move 1"]], queue: [0,0,0,0,0,0,23,15,23,15] },
  ], { formatid: "gen9doublescustomgame" }],
  m1m_doubles_makeitrain: [{ p1: [m1m("Mew", "Run Away", ["makeitrain"]), m1m("Snorlax", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])], p2: [m1m("Blissey", "Run Away", ["splash"]), m1m("Blastoise", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])] }, [
    { choices: [["p1","move 1, move 1"],["p2","move 1, move 1"]], queue: [0,0,0,0,0,0,23,15,23,15,0] },
  ], { formatid: "gen9doublescustomgame" }],
  m1m_doubles_followme: [{ p1: [m1m("Mew", "Run Away", ["thunderbolt"]), m1m("Snorlax", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])], p2: [m1m("Clefable", "Run Away", ["followme"]), m1m("Blastoise", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])] }, [
    { choices: [["p1","move 1 +2, move 1"],["p2","move 1, move 1"]], queue: [0,23,15,99] },
  ], { formatid: "gen9doublescustomgame" }],
  m1m_doubles_two_followme: [{ p1: [m1m("Mew", "Run Away", ["thunderbolt"]), m1m("Snorlax", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])], p2: [m1m("Clefable", "Run Away", ["followme"]), m1m("Togekiss", "Run Away", ["followme"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])] }, [
    { choices: [["p1","move 1 +2, move 1"],["p2","move 1, move 1"]], queue: [0,23,15,99] },
  ], { formatid: "gen9doublescustomgame" }],
  m1m_doubles_ragepowder: [{ p1: [m1m("Mew", "Run Away", ["tackle"]), m1m("Charmander", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])], p2: [m1m("Amoonguss", "Run Away", ["ragepowder"]), m1m("Blastoise", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])] }, [
    { choices: [["p1","move 1 +2, move 1"],["p2","move 1, move 1"]], queue: [0,23,15] },
  ], { formatid: "gen9doublescustomgame" }],
  m1m_doubles_ragepowder_overcoat: [{ p1: [m1m("Venusaur", "Overcoat", ["tackle"]), m1m("Charmander", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])], p2: [m1m("Amoonguss", "Run Away", ["ragepowder"]), m1m("Blastoise", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])] }, [
    { choices: [["p1","move 1 +2, move 1"],["p2","move 1, move 1"]], queue: [0,23,15] },
  ], { formatid: "gen9doublescustomgame" }],
  m1m_doubles_lightningrod: [{ p1: [m1m("Mew", "Run Away", ["thunderbolt"]), m1m("Snorlax", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])], p2: [m1m("Raichu", "Lightning Rod", ["splash"]), m1m("Blastoise", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])] }, [
    { choices: [["p1","move 1 +2, move 1"],["p2","move 1, move 1"]], queue: [] },
  ], { formatid: "gen9doublescustomgame" }],
  m1m_doubles_stormdrain_ally: [{ p1: [m1m("Raichu", "Storm Drain", ["splash"]), m1m("Blastoise", "Run Away", ["watergun"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])], p2: [m1m("Mew", "Run Away", ["splash"]), m1m("Snorlax", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])] }, [
    { choices: [["p1","move 1, move 1 +1"],["p2","move 1, move 1"]], queue: [] },
  ], { formatid: "gen9doublescustomgame" }],
  m1m_doubles_discharge_lr: [{ p1: [m1m("Mew", "Run Away", ["discharge"]), m1m("Snorlax", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])], p2: [m1m("Raichu", "Lightning Rod", ["splash"]), m1m("Blastoise", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])] }, [
    { choices: [["p1","move 1, move 1"],["p2","move 1, move 1"]], queue: [0,0,0,0,0,0,0,23,15,23,15,99,99] },
  ], { formatid: "gen9doublescustomgame" }],
  m1m_doubles_intimidate: [{ p1: [m1m("Arcanine", "Intimidate", ["splash"]), m1m("Snorlax", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])], p2: [m1m("Pikachu", "Run Away", ["splash"]), m1m("Blastoise", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])] }, [
    { choices: [["p1","move 1, move 1"],["p2","move 1, move 1"]], queue: [] },
  ], { formatid: "gen9doublescustomgame" }],
  m1m_doubles_intimidate_defiant: [{ p1: [m1m("Arcanine", "Intimidate", ["splash"]), m1m("Snorlax", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])], p2: [m1m("Bisharp", "Defiant", ["splash"]), m1m("Blissey", "Competitive", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])] }, [
    { choices: [["p1","move 1, move 1"],["p2","move 1, move 1"]], queue: [] },
  ], { formatid: "gen9doublescustomgame" }],
  m1m_doubles_friendguard: [{ p1: [m1m("Mew", "Run Away", ["dazzlinggleam"]), m1m("Charmander", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])], p2: [m1m("Blissey", "Friend Guard", ["splash"]), m1m("Snorlax", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])] }, [
    { choices: [["p1","move 1, move 1"],["p2","move 1, move 1"]], queue: [0,0,0,0,0,0,23,15,23,15] },
  ], { formatid: "gen9doublescustomgame" }],
  m1m_doubles_battery: [{ p1: [m1m("Mew", "Run Away", ["thunderbolt"]), m1m("Charmander", "Battery", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])], p2: [m1m("Snorlax", "Run Away", ["splash"]), m1m("Blastoise", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])] }, [
    { choices: [["p1","move 1 +1, move 1"],["p2","move 1, move 1"]], queue: [0,23,15,99] },
  ], { formatid: "gen9doublescustomgame" }],
  m1m_doubles_powerspot: [{ p1: [m1m("Mew", "Run Away", ["thunderbolt"]), m1m("Charmander", "Power Spot", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])], p2: [m1m("Snorlax", "Run Away", ["splash"]), m1m("Blastoise", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])] }, [
    { choices: [["p1","move 1 +1, move 1"],["p2","move 1, move 1"]], queue: [0,23,15,99] },
  ], { formatid: "gen9doublescustomgame" }],
  m1m_doubles_healer: [{ p1: [m1m("Blissey", "Healer", ["splash"]), m1m("Snorlax", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])], p2: [m1m("Mew", "Run Away", ["willowisp"]), m1m("Blastoise", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])] }, [
    { choices: [["p1","move 1, move 1"],["p2","move 1 +2, move 1"]], queue: [0,0] },
  ], { formatid: "gen9doublescustomgame" }],
  m1m_doubles_sweetveil: [{ p1: [m1m("Mew", "Run Away", ["spore"]), m1m("Charmander", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])], p2: [m1m("Blissey", "Sweet Veil", ["splash"]), m1m("Snorlax", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])] }, [
    { choices: [["p1","move 1 +2, move 1"],["p2","move 1, move 1"]], queue: [0] },
  ], { formatid: "gen9doublescustomgame" }],
  m1m_doubles_flowerveil: [{ p1: [m1m("Mew", "Run Away", ["growl"]), m1m("Snorlax", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])], p2: [m1m("Blissey", "Run Away", ["splash"]), m1m("Venusaur", "Flower Veil", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])] }, [
    { choices: [["p1","move 1, move 1"],["p2","move 1, move 1"]], queue: [0,0,0,0,0,0] },
  ], { formatid: "gen9doublescustomgame" }],
  m1m_doubles_helpinghand_surf: [{ p1: [m1m("Mew", "Run Away", ["helpinghand"]), m1m("Pikachu", "Run Away", ["surf"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])], p2: [m1m("Snorlax", "Run Away", ["splash"]), m1m("Blastoise", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])] }, [
    { choices: [["p1","move 1 -2, move 1"],["p2","move 1, move 1"]], queue: [0,0,0,0,0,0,0,0,23,15,23,15,23,15] },
  ], { formatid: "gen9doublescustomgame" }],
  m1m_doubles_howl: [{ p1: [m1m("Mew", "Run Away", ["howl"]), m1m("Pikachu", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])], p2: [m1m("Snorlax", "Run Away", ["splash"]), m1m("Blastoise", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])] }, [
    { choices: [["p1","move 1, move 1"],["p2","move 1, move 1"]], queue: [0,0,0,0] },
  ], { formatid: "gen9doublescustomgame" }],
  m1m_doubles_decorate_healpulse: [{ p1: [m1m("Mew", "Run Away", ["decorate","healpulse"]), m1m("Pikachu", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])], p2: [m1m("Snorlax", "Run Away", ["splash"]), m1m("Blastoise", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])] }, [
    { choices: [["p1","move 1 -2, move 1"],["p2","move 1, move 1"]], queue: [], hp: [["p1",1,83]] },
    { choices: [["p1","move 2 -2, move 1"],["p2","move 1, move 1"]], queue: [] },
  ], { formatid: "gen9doublescustomgame" }],
  m1m_doubles_dancer: [{ p1: [m1m("Mew", "Run Away", ["swordsdance"]), m1m("Oricorio", "Dancer", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])], p2: [m1m("Snorlax", "Run Away", ["splash"]), m1m("Blastoise", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])] }, [
    { choices: [["p1","move 1, move 1"],["p2","move 1, move 1"]], queue: [] },
  ], { formatid: "gen9doublescustomgame" }],
  m1m_doubles_afteryou: [{ p1: [m1m("Mew", "Run Away", ["afteryou"]), m1m("Snorlax", "Run Away", ["tackle"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])], p2: [m1m("Pikachu", "Run Away", ["splash"]), m1m("Blastoise", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])] }, [
    { choices: [["p1","move 1 -2, move 1 +1"],["p2","move 1, move 1"]], queue: [0,23,15] },
  ], { formatid: "gen9doublescustomgame" }],
  m1m_doubles_instruct: [{ p1: [m1m("Mew", "Run Away", ["splash","instruct"]), m1m("Snorlax", "Run Away", ["tackle","splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])], p2: [m1m("Blastoise", "Run Away", ["splash"]), m1m("Pikachu", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])] }, [
    { choices: [["p1","move 1, move 1 +1"],["p2","move 1, move 1"]], queue: [0,23,15] },
    { choices: [["p1","move 2 -2, move 1 +1"],["p2","move 1, move 1"]], queue: [0,23,15,0,23,15] },
  ], { formatid: "gen9doublescustomgame" }],
  m1m_doubles_allyswitch: [{ p1: [m1m("Mew", "Run Away", ["allyswitch"]), m1m("Snorlax", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])], p2: [m1m("Blastoise", "Run Away", ["splash"]), m1m("Pikachu", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])] }, [
    { choices: [["p1","move 1, move 1"],["p2","move 1, move 1"]], queue: [] },
    { choices: [["p1","move 1, move 1"],["p2","move 1, move 1"]], queue: [0] },
    { choices: [["p1","move 1, move 1"],["p2","move 1, move 1"]], queue: [0] },
  ], { formatid: "gen9doublescustomgame" }],
  m1m_doubles_retarget: [{ p1: [m1m("Regieleki", "Run Away", ["thunderbolt"]), m1m("Mew", "Run Away", ["tackle"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])], p2: [m1m("Pikachu", "Run Away", ["splash"], {"level":5}), m1m("Blastoise", "Run Away", ["splash"]), m1m("Caterpie", "Run Away", ["splash"]), m1m("Weedle", "Run Away", ["splash"])] }, [
    { choices: [["p1","move 1 +1, move 1 +1"],["p2","move 1, move 1"]], queue: [0,23,15,99,0,0,0,23,15] },
  ], { formatid: "gen9doublescustomgame" }],
  m1m_doubles_ko_replace_both: [{ p1: [m1m("Mew", "Run Away", ["dazzlinggleam"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"]), m1m("Caterpie", "Run Away", ["splash"])], p2: [m1m("Blastoise", "Run Away", ["splash"], {"level":5}), m1m("Pikachu", "Run Away", ["splash"], {"level":5}), m1m("Pidgeot", "Run Away", ["splash"]), m1m("Blissey", "Run Away", ["splash"])] }, [
    { choices: [["p1","move 1, move 1"],["p2","move 1, move 1"]], queue: [0,0,0,0,0,0,23,15,23,15] },
    { choices: [["p2","switch 3, switch 4"]], queue: [] },
  ], { formatid: "gen9doublescustomgame" }],
  m1m_triples_eq_edge: [{ p1: [m1m("Mew", "Run Away", ["earthquake"]), m1m("Pikachu", "Run Away", ["splash"]), m1m("Blastoise", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"]), m1m("Caterpie", "Run Away", ["splash"])], p2: [m1m("Pidgeot", "Run Away", ["splash"]), m1m("Blissey", "Run Away", ["splash"]), m1m("Snorlax", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"]), m1m("Caterpie", "Run Away", ["splash"])] }, [
    { choices: [["p1","move 1, move 1, move 1"],["p2","move 1, move 1, move 1"]], queue: [0,0,0,0,0,0,15,15,15,15,15,15] },
  ], { formatid: "gen6triplescustomgame" }],
  m1m_triples_eq_center: [{ p1: [m1m("Pikachu", "Run Away", ["splash"]), m1m("Mew", "Run Away", ["earthquake"]), m1m("Blastoise", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"]), m1m("Caterpie", "Run Away", ["splash"])], p2: [m1m("Pidgeot", "Run Away", ["splash"]), m1m("Blissey", "Run Away", ["splash"]), m1m("Snorlax", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"]), m1m("Caterpie", "Run Away", ["splash"])] }, [
    { choices: [["p1","move 1, move 1, move 1"],["p2","move 1, move 1, move 1"]], queue: [0,0,0,0,0,0,0,15,15,15,15,15,15,15,15] },
  ], { formatid: "gen6triplescustomgame" }],
  m1m_triples_dgleam_edge: [{ p1: [m1m("Mew", "Run Away", ["dazzlinggleam"]), m1m("Pikachu", "Run Away", ["splash"]), m1m("Blastoise", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"]), m1m("Caterpie", "Run Away", ["splash"])], p2: [m1m("Pidgeot", "Run Away", ["splash"]), m1m("Blissey", "Run Away", ["splash"]), m1m("Snorlax", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"]), m1m("Caterpie", "Run Away", ["splash"])] }, [
    { choices: [["p1","move 1, move 1, move 1"],["p2","move 1, move 1, move 1"]], queue: [0,0,0,0,0,15,15,15,15] },
  ], { formatid: "gen6triplescustomgame" }],
  m1m_triples_dgleam_center: [{ p1: [m1m("Pikachu", "Run Away", ["splash"]), m1m("Mew", "Run Away", ["dazzlinggleam"]), m1m("Blastoise", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"]), m1m("Caterpie", "Run Away", ["splash"])], p2: [m1m("Pidgeot", "Run Away", ["splash"]), m1m("Blissey", "Run Away", ["splash"]), m1m("Snorlax", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"]), m1m("Caterpie", "Run Away", ["splash"])] }, [
    { choices: [["p1","move 1, move 1, move 1"],["p2","move 1, move 1, move 1"]], queue: [0,0,0,0,0,0,15,15,15,15,15,15] },
  ], { formatid: "gen6triplescustomgame" }],
  m1m_triples_shift: [{ p1: [m1m("Mew", "Run Away", ["splash"]), m1m("Pikachu", "Run Away", ["splash"]), m1m("Blastoise", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"]), m1m("Caterpie", "Run Away", ["splash"])], p2: [m1m("Talonflame", "Run Away", ["splash"]), m1m("Blissey", "Run Away", ["splash"]), m1m("Snorlax", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"]), m1m("Caterpie", "Run Away", ["splash"])] }, [
    { choices: [["p1","shift, move 1, move 1"],["p2","move 1, move 1, move 1"]], queue: [] },
  ], { formatid: "gen6triplescustomgame" }],
  m1m_doubles_intimidate_switch: [{ p1: [m1m("Arcanine", "Intimidate", ["splash"]), m1m("Snorlax", "Run Away", ["splash"]), m1m("Mew", "Intimidate", ["splash"]), m1m("Magikarp", "Run Away", ["splash"])], p2: [m1m("Pikachu", "Run Away", ["splash"]), m1m("Blastoise", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])] }, [
    { choices: [["p1","move 1, move 1"],["p2","move 1, move 1"]], queue: [] },
    { choices: [["p1","switch 3, move 1"],["p2","move 1, move 1"]], queue: [] },
  ], { formatid: "gen9doublescustomgame" }],
  m1m_doubles_ko_replace_one: [{ p1: [m1m("Mew", "Run Away", ["psychic","splash"]), m1m("Snorlax", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])], p2: [m1m("Blastoise", "Run Away", ["splash"], {"level":5}), m1m("Pikachu", "Run Away", ["splash"]), m1m("Pidgeot", "Run Away", ["splash"]), m1m("Blissey", "Run Away", ["splash"])] }, [
    { choices: [["p1","move 1 +1, move 1"],["p2","move 1, move 1"]], queue: [0,23,15,99] },
    { choices: [["p2","switch 3"]], queue: [] },
  ], { formatid: "gen9doublescustomgame" }],
  m1m_doubles_ko_replace_order: [{ p1: [m1m("Mew", "Run Away", ["dazzlinggleam","splash"]), m1m("Snorlax", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])], p2: [m1m("Blastoise", "Run Away", ["splash"], {"level":5}), m1m("Pikachu", "Run Away", ["splash"], {"level":5}), m1m("Pidgeot", "Run Away", ["splash"]), m1m("Blissey", "Run Away", ["splash"])] }, [
    { choices: [["p1","move 1, move 1"],["p2","move 1, move 1"]], queue: [0,0,0,0,0,0,23,15,23,15] },
    { choices: [["p2","switch 4, switch 3"]], queue: [] },
  ], { formatid: "gen9doublescustomgame" }],
  m1m_doubles_ko_replace_partial: [{ p1: [m1m("Mew", "Run Away", ["dazzlinggleam","splash"]), m1m("Snorlax", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])], p2: [m1m("Blastoise", "Run Away", ["splash"], {"level":5}), m1m("Pikachu", "Run Away", ["splash"], {"level":5}), m1m("Pidgeot", "Run Away", ["splash"])] }, [
    { choices: [["p1","move 1, move 1"],["p2","move 1, move 1"]], queue: [0,0,0,0,0,0,23,15,23,15] },
    { choices: [["p2","switch 3, pass"]], queue: [] },
  ], { formatid: "gen9doublescustomgame" }],
  m1m_doubles_ko_replace_pass_first: [{ p1: [m1m("Mew", "Run Away", ["dazzlinggleam","splash"]), m1m("Snorlax", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])], p2: [m1m("Blastoise", "Run Away", ["splash"], {"level":5}), m1m("Pikachu", "Run Away", ["splash"], {"level":5}), m1m("Pidgeot", "Run Away", ["splash"])] }, [
    { choices: [["p1","move 1, move 1"],["p2","move 1, move 1"]], queue: [0,0,0,0,0,0,23,15,23,15] },
    { choices: [["p2","pass, switch 3"]], queue: [] },
  ], { formatid: "gen9doublescustomgame" }],
  m1m_doubles_ko_no_bench_win: [{ p1: [m1m("Mew", "Run Away", ["dazzlinggleam"]), m1m("Snorlax", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"])], p2: [m1m("Blastoise", "Run Away", ["splash"], {"level":5}), m1m("Pikachu", "Run Away", ["splash"], {"level":5})] }, [
    { choices: [["p1","move 1, move 1"],["p2","move 1, move 1"]], queue: [0,0,0,0,0,0,23,15,23,15] },
  ], { formatid: "gen9doublescustomgame" }],
  m1m_triples_intimidate_edge: [{ p1: [m1m("Arcanine", "Intimidate", ["splash"]), m1m("Pikachu", "Run Away", ["splash"]), m1m("Blastoise", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"]), m1m("Caterpie", "Run Away", ["splash"])], p2: [m1m("Mew", "Run Away", ["splash"]), m1m("Blissey", "Run Away", ["splash"]), m1m("Snorlax", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"]), m1m("Caterpie", "Run Away", ["splash"])] }, [
    { choices: [["p1","move 1, move 1, move 1"],["p2","move 1, move 1, move 1"]], queue: [] },
  ], { formatid: "gen6triplescustomgame" }],
  m1m_triples_intimidate_center: [{ p1: [m1m("Pikachu", "Run Away", ["splash"]), m1m("Arcanine", "Intimidate", ["splash"]), m1m("Blastoise", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"]), m1m("Caterpie", "Run Away", ["splash"])], p2: [m1m("Mew", "Run Away", ["splash"]), m1m("Blissey", "Run Away", ["splash"]), m1m("Snorlax", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"]), m1m("Caterpie", "Run Away", ["splash"])] }, [
    { choices: [["p1","move 1, move 1, move 1"],["p2","move 1, move 1, move 1"]], queue: [] },
  ], { formatid: "gen6triplescustomgame" }],
  m1m_triples_healpulse_any: [{ p1: [m1m("Mew", "Run Away", ["healpulse","splash"]), m1m("Pikachu", "Run Away", ["splash"]), m1m("Blastoise", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"]), m1m("Caterpie", "Run Away", ["splash"])], p2: [m1m("Pidgeot", "Run Away", ["splash"]), m1m("Blissey", "Run Away", ["splash"]), m1m("Snorlax", "Run Away", ["splash"]), m1m("Magikarp", "Run Away", ["splash"]), m1m("Feebas", "Run Away", ["splash"]), m1m("Caterpie", "Run Away", ["splash"])] }, [
    { choices: [["p1","move 1 -3, move 1, move 1"],["p2","move 1, move 1, move 1"]], queue: [], hp: [["p1",2,50]] },
  ], { formatid: "gen6triplescustomgame" }],
// ================= M1l-b: Leech Seed, Curse, trampas parciales, Taunt/Encore/Disable/Torment/Imprison,
  // Perish Song, Yawn y Destiny Bond (dorados de Showdown 0.11.11) =================
  // m1lb_leechseed_basic: T1 Leech Seed (acc 0) y Tackle [0,23,15]: Mew 150 -> drena 29 a Snorlax (206) y cura a
  // Mew 25 (cap 175); T2 ambos Splash: Snorlax 177 (Mew lleno, sin -heal); T3 Tackle y residual: Snorlax 148.
  m1lb_leechseed_basic: [{
    p1: [m1j("Mew", ["leechseed", "splash"])],
    p2: [m1j("Snorlax", ["tackle", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // m1lb_leechseed_grass_immune: tipo Planta inmune antes de precision (sin tirada); movimiento fallido.
  m1lb_leechseed_grass_immune: [{
    p1: [m1j("Mew", ["leechseed", "splash"])],
    p2: [m1j("Bulbasaur", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
  ]],
  // m1lb_leechseed_already: repetir Leech Seed gasta precision (2 tiradas) y falla; el drenaje sigue (177).
  m1lb_leechseed_already: [{
    p1: [m1j("Mew", ["leechseed", "splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
  ]],
  // m1lb_leechseed_sub_blocks: el sustituto para Leech Seed (sin bypasssub): gasta precision y falla (-fail).
  m1lb_leechseed_sub_blocks: [{
    p1: [m1j("Mew", ["splash", "leechseed"])],
    p2: [m1j("Snorlax", ["substitute", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0] },
  ]],
  // m1lb_leechseed_magicguard: Magic Guard bloquea el drenaje (sin dano ni curacion; Snorlax 235).
  m1lb_leechseed_magicguard: [{
    p1: [m1j("Mew", ["leechseed", "splash"])],
    p2: [m1jMon("Snorlax", "Magic Guard", undefined, ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
  ]],
  // m1lb_leechseed_bigroot: Mew con Big Root y sustituto (132); T2 Leech Seed + Tackle al sub y residual:
  // Snorlax 206 y Mew cura modify(29, 5324/4096)=38 -> 170; T3 Snorlax 177 y Mew 175 (cura 5).
  m1lb_leechseed_bigroot: [{
    p1: [m1jMon("Mew", "Run Away", "bigroot", ["substitute", "leechseed", "splash"])],
    p2: [m1j("Snorlax", ["splash", "tackle"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 0, 23, 15] },
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [] },
  ]],
  // m1lb_leechseed_seeder_switch: si el sembrador cambia, Pikachu (59 tras Tackle) recibe la curacion 29 -> 88.
  m1lb_leechseed_seeder_switch: [{
    p1: [m1j("Mew", ["leechseed", "splash"]), m1j("Pikachu", ["splash"])],
    p2: [m1j("Snorlax", ["tackle", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [0] },
    { choices: [["p1", "switch 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
  ]],
  // m1lb_leechseed_target_switch: el sembrado que cambia pierde Leech Seed en silencio.
  m1lb_leechseed_target_switch: [{
    p1: [m1j("Mew", ["leechseed", "splash"])],
    p2: [m1j("Snorlax", ["splash"]), m1j("Blastoise", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "switch 2"]], queue: [] },
  ]],
  // m1lb_leechseed_rapidspin: Snorlax siembra a Mew (154); Mew Rapid Spin (acc0, crit23, roll15, sec0) quita
  // Leech Seed, sube Vel +1 y hace 28 a Snorlax (207).
  m1lb_leechseed_rapidspin: [{
    p1: [m1j("Mew", ["rapidspin", "splash"])],
    p2: [m1j("Snorlax", ["leechseed", "splash"])],
  }, [
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [0, 23, 15, 0] },
  ]],
  // m1lb_bind_duration5: Bind [acc 0, crit 23, roll 15, duracion 0 -> 5]: golpe 9 (226) y tics de 29 en T1..T4
  // (197, 168, 139, 110); -end en T5 sin dano; T6 libre.
  m1lb_bind_duration5: [{
    p1: [m1j("Mew", ["bind", "splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
  ]],
  // m1lb_bind_duration6: duracion raw 1 -> 6: tics T1..T5 (197, 168, 139, 110, 81) y -end en T6 sin dano.
  m1lb_bind_duration6: [{
    p1: [m1j("Mew", ["bind", "splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 1] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
  ]],
  // m1lb_bind_gripclaw: Grip Claw fija duracion 8 sin tirada Random(5,7); 7 tics (226-7*29=23) y -end en T8.
  m1lb_bind_gripclaw: [{
    p1: [m1jMon("Mew", "Run Away", "gripclaw", ["bind", "splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
  ]],
  // m1lb_bind_bindingband: Binding Band -> dano residual floor(235/6)=39: T1 226 -> 187; T2 -> 148.
  m1lb_bind_bindingband: [{
    p1: [m1jMon("Mew", "Run Away", "bindingband", ["bind", "splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
  ]],
  // m1lb_bind_ghost_switch: Infestation a Dragapult (Fantasma): recibe volatil y tics (163-5-20=138) pero NO
  // queda atrapado (isTrapped false): T2 puede cambiar a Blastoise.
  m1lb_bind_ghost_switch: [{
    p1: [m1j("Mew", ["infestation", "splash"])],
    p2: [m1j("Dragapult", ["splash"]), m1j("Blastoise", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0] },
    { choices: [["p1", "move 2"], ["p2", "switch 2"]], queue: [] },
  ]],
  // m1lb_bind_already: segundo Bind sobre Snorlax ya atrapado: hace 9 (188) y residual 29 (159), pero no refresca
  // duracion ni emite -activate ni consume Random(5,7).
  m1lb_bind_already: [{
    p1: [m1j("Mew", ["bind", "splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // m1lb_bind_source_switch: la fuente cambia a Pikachu: el residual borra la trampa en silencio sin dano (197).
  m1lb_bind_source_switch: [{
    p1: [m1j("Mew", ["bind", "splash"]), m1j("Pikachu", ["splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 1] },
    { choices: [["p1", "switch 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
  ]],
  // m1lb_bind_sub_absorbs: el sustituto absorbe Bind: sin volatil, sin duracion (no consume [5,7]) y sin tick.
  m1lb_bind_sub_absorbs: [{
    p1: [m1j("Mew", ["splash", "bind"])],
    p2: [m1j("Snorlax", ["substitute", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
  ]],
  // m1lb_snaptrap_grass: en Showdown 0.11.11 Snap Trap no tiene inmunidad Planta: golpea 5 (115) y atrapa;
  // residual 15 (120/8) -> 100.
  m1lb_snaptrap_grass: [{
    p1: [m1j("Mew", ["snaptrap", "splash"])],
    p2: [m1j("Bulbasaur", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
  ]],
  // m1lb_bind_faint: Mew L100 Bind debilita a Snorlax L1 (14): sin tirada de duracion (cola solo [acc, crit, roll]).
  m1lb_bind_faint: [{
    p1: [m1j("Mew", ["bind", "splash"], { level: 100 })],
    p2: [m1j("Snorlax", ["splash"], { level: 1 })],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // m1lb_bind_rapidspin: Rapid Spin de Snorlax (acc0, crit23, roll15, sec0) le quita su Bind antes del residual:
  // Snorlax 226 y +1 Vel, sin tick posterior.
  m1lb_bind_rapidspin: [{
    p1: [m1j("Mew", ["bind", "splash"])],
    p2: [m1j("Snorlax", ["rapidspin", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0, 0, 23, 15, 0] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
  ]],
  // m1lb_bind_sub_removes: Snorlax atrapado (197) crea sustituto en T2: quita la trampa en silencio y paga 58
  // (139); ya no hay tick de la trampa.
  m1lb_bind_sub_removes: [{
    p1: [m1j("Mew", ["bind", "splash"])],
    p2: [m1j("Snorlax", ["substitute", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [0, 23, 15, 0] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
  ]],
  // m1lb_curse_ghost: Gengar (135) usa Curse: pierde floor(135/2)=67 -> 68; Snorlax maldito pierde 58 por
  // residual (177, 119, 61). Sin RNG.
  m1lb_curse_ghost: [{
    p1: [m1j("Gengar", ["curse", "splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
  ]],
  // m1lb_curse_ghost_already: Curse repetido sobre un objetivo ya maldito falla (-fail) y no cuesta PS (68);
  // el residual sigue (119).
  m1lb_curse_ghost_already: [{
    p1: [m1j("Gengar", ["curse", "splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
  ]],
  // m1lb_curse_nonghost: Mew (no Fantasma) usa Curse: Random(100) y +1 Atk/+1 Def/-1 Vel; T2 Tackle con Atk+1
  // hace 33 (Snorlax 202).
  m1lb_curse_nonghost: [{
    p1: [m1j("Mew", ["curse", "tackle"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // m1lb_curse_ghost_magicguard: Magic Guard bloquea el residual de Curse (Snorlax 235).
  m1lb_curse_ghost_magicguard: [{
    p1: [m1j("Gengar", ["curse", "splash"])],
    p2: [m1jMon("Snorlax", "Magic Guard", undefined, ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
  ]],
  // m1lb_curse_ghost_switch: cambiar al objetivo maldito limpia Curse en silencio (Blastoise 154 intacto).
  m1lb_curse_ghost_switch: [{
    p1: [m1j("Gengar", ["curse", "splash"])],
    p2: [m1j("Snorlax", ["splash"]), m1j("Blastoise", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "switch 2"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
  ]],
  // m1lb_curse_bypasssub: Curse atraviesa el sustituto (bypasssub): maldice al Pokemon (177 -> 119 -> 61) con el
  // sub intacto; el segundo Curse falla sin coste de PS.
  m1lb_curse_bypasssub: [{
    p1: [m1j("Gengar", ["curse", "splash"])],
    p2: [m1j("Snorlax", ["substitute", "splash"])],
  }, [
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
  ]],
  // m1lb_curse_ghost_self_ko: Gengar (59 tras dos Astonish) usa Curse: paga 67 y se debilita; Snorlax queda
  // maldito y gana (win B). Verificado en Showdown 0.11.11: el coste directo puede debilitar al usuario.
  m1lb_curse_ghost_self_ko: [{
    p1: [m1j("Gengar", ["curse", "splash"])],
    p2: [m1j("Snorlax", ["astonish", "splash"])],
  }, [
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15, 0] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15, 0] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
  ]],
  // m1lb_taunt_basic: T1 Taunt (acc 0) antes de que Snorlax actue: duracion 3 y Swords Dance cant; T2/T3 Tackle
  // permitido (Mew 150/125) y -end al final de T3; T4 Swords Dance libre (+2 Atk).
  m1lb_taunt_basic: [{
    p1: [m1j("Mew", ["taunt", "splash"])],
    p2: [m1j("Snorlax", ["swordsdance", "tackle"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
  ]],
  // m1lb_taunt_duration4: objetivo que ya actuo (Mew Splash) -> Taunt dura 4: bloquea T2..T4; T2..T4 Mew usa Tackle
  // (Mew 213/191/169; Snorlax 147 al final de T4); T5 Splash permitido.
  m1lb_taunt_duration4: [{
    p1: [m1j("Mew", ["splash", "tackle"])],
    p2: [m1j("Snorlax", ["taunt", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
  ]],
  // m1lb_taunt_already: segundo Taunt (acc 0) falla (-fail) sin refrescar duracion; Snorlax Tackle permitido.
  m1lb_taunt_already: [{
    p1: [m1j("Mew", ["taunt", "splash"])],
    p2: [m1j("Snorlax", ["taunt", "tackle"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [0, 0, 23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [0, 0, 23, 15] },
  ]],
  // m1lb_taunt_bypass_sub: Taunt atraviesa el sustituto (bypasssub) y bloquea el Splash del objetivo.
  m1lb_taunt_bypass_sub: [{
    p1: [m1j("Mew", ["splash", "taunt"])],
    p2: [m1j("Snorlax", ["substitute", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0] },
  ]],
  // m1lb_encore_basic: T2 Encore (acc 0) sobre Snorlax que habia elegido Splash -> usa Tackle forzado (gasta su
  // PP: Tackle 33, Splash 40); duracion 3 (T2 100, T3 75, T4 -end) y T5 Splash libre.
  m1lb_encore_basic: [{
    p1: [m1j("Mew", ["encore", "splash"])],
    p2: [m1j("Snorlax", ["tackle", "splash"])],
  }, [
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [0, 0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
  ]],
  // m1lb_encore_duration4: Encore de Snorlax lento sobre Mew que ya uso Splash: duracion 4 (ed 3 tras T2, -end al
  // final de T5); Mew obligado a Splash T3..T5; T6 Tackle libre (Snorlax 213 -> 191).
  m1lb_encore_duration4: [{
    p1: [m1j("Mew", ["tackle", "splash"])],
    p2: [m1j("Snorlax", ["encore", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [0, 23, 15] },
  ]],
  // m1lb_encore_fail_no_lastmove: Encore sin ultimo movimiento gasta la precision y falla (-fail).
  m1lb_encore_fail_no_lastmove: [{
    p1: [m1j("Mew", ["encore", "splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
  ]],
  // m1lb_encore_fail_failencore: Encore sobre Mew cuyo ultimo movimiento es Sleep Talk (flags.failencore) falla.
  m1lb_encore_fail_failencore: [{
    p1: [m1j("Mew", ["sleeptalk", "splash"], { level: 5 })],
    p2: [m1j("Snorlax", ["encore", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0] },
  ]],
  // m1lb_encore_switch: T2 Encore + Tackle forzado; T3 Snorlax cambia a Blastoise y pierde Encore en silencio.
  m1lb_encore_switch: [{
    p1: [m1j("Mew", ["encore", "splash"])],
    p2: [m1j("Snorlax", ["tackle", "splash"]), m1j("Blastoise", ["splash"])],
  }, [
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [0, 0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "switch 2"]], queue: [] },
  ]],
  // m1lb_encore_sub_bypass: Encore atraviesa el sustituto de Snorlax (bypasssub) y lo encierra en Splash.
  m1lb_encore_sub_bypass: [{
    p1: [m1j("Mew", ["splash", "encore"])],
    p2: [m1j("Snorlax", ["substitute", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
  ]],
  // m1lb_disable_basic: T2 Disable (acc 0) sobre Snorlax que eligio Tackle -> cant Disable (dur 4, residual 3);
  // T3..T5 bloqueado (Splash), -end al final de T5; T6 Tackle libre (Mew 125).
  m1lb_disable_basic: [{
    p1: [m1j("Mew", ["disable", "splash"])],
    p2: [m1j("Snorlax", ["tackle", "splash"])],
  }, [
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // m1lb_disable_after_moved: objetivo que ya actuo (Mew Tackle): Disable dura 5 (dd 4 tras T1; -end al final de
  // T5); T6 Mew Tackle libre (Snorlax 213 -> 191).
  m1lb_disable_after_moved: [{
    p1: [m1j("Mew", ["tackle", "splash"])],
    p2: [m1j("Snorlax", ["disable", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [0, 23, 15] },
  ]],
  // m1lb_disable_fail_no_lastmove: Disable sin ultimo movimiento gasta la precision y falla (-fail).
  m1lb_disable_fail_no_lastmove: [{
    p1: [m1j("Mew", ["disable", "splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
  ]],
  // m1lb_disable_switch: T2 Disable sobre el Tackle previo de Snorlax (Snorlax usa Splash); T3 cambia a Blastoise
  // y Disable se limpia en silencio.
  m1lb_disable_switch: [{
    p1: [m1j("Mew", ["disable", "splash"])],
    p2: [m1j("Snorlax", ["tackle", "splash"]), m1j("Blastoise", ["tackle"])],
  }, [
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "switch 2"]], queue: [] },
  ]],
  // m1lb_torment_basic: Torment no tiene BeforeMove: el Tackle ya elegido en T1 se ejecuta (Mew 150); T2 Tackle
  // deshabilitado (Splash); T3 Splash deshabilitado (Tackle, Mew 125).
  m1lb_torment_basic: [{
    p1: [m1j("Mew", ["torment", "splash"])],
    p2: [m1j("Snorlax", ["tackle", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // m1lb_torment_already: segundo Torment falla (-fail, gasta acc 0); Snorlax usar Tackle sigue permitido.
  m1lb_torment_already: [{
    p1: [m1j("Mew", ["torment", "splash"])],
    p2: [m1j("Snorlax", ["splash", "tackle"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [0, 0, 23, 15] },
  ]],
  // m1lb_imprison_basic: T1 Imprison (self, sin RNG) bloquea el Tackle ya elegido (cant Imprison Tackle); T2
  // Snorlax solo puede usar Swords Dance (Mew no lo conoce) mientras Mew hace Splash; T3 Tackle de Mew (22) y
  // Swords Dance (+2).
  m1lb_imprison_basic: [{
    p1: [m1j("Mew", ["imprison", "tackle", "splash", "protect"])],
    p2: [m1j("Snorlax", ["tackle", "swordsdance", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 3"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 23, 15] },
  ]],
  // m1lb_imprison_switch: T1 Imprison + Snorlax Splash (permitido); T2 Mew cambia a Pikachu y Snorlax Splash;
  // T3 sin Imprison, Tackle de Snorlax vuelve a ser legal (Pikachu 110 -> 59).
  m1lb_imprison_switch: [{
    p1: [m1j("Mew", ["imprison", "tackle"]), m1j("Pikachu", ["splash"])],
    p2: [m1j("Snorlax", ["tackle", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "switch 2"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // m1lb_perish_both: T1 Perish Song da perish3 a ambos y -fieldactivate; residual T1 perish3, T2 perish2,
  // T3 perish1, T4 perish0 y ambos caen (win B).
  m1lb_perish_both: [{
    p1: [m1j("Mew", ["perishsong", "splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
  ]],
  // m1lb_perish_soundproof: Snorlax con Soundproof es inmune (-immune); solo Mew recibe perish y cae en T4 (win B).
  m1lb_perish_soundproof: [{
    p1: [m1j("Mew", ["perishsong", "splash"])],
    p2: [m1jMon("Snorlax", "Soundproof", undefined, ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
  ]],
  // m1lb_perish_switch: ambos cambian en T2 y pierden perishsong en silencio; sobreviven mas alla de T4.
  m1lb_perish_switch: [{
    p1: [m1j("Mew", ["perishsong", "splash"]), m1j("Pikachu", ["splash"])],
    p2: [m1j("Snorlax", ["splash"]), m1j("Blastoise", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "switch 2"], ["p2", "switch 2"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
  ]],
  // m1lb_perish_already: repetir Perish Song con ambos ya marcados falla (-fail) sin reiniciar; el residual T2
  // sigue emitiendo perish2 y deja duracion 2.
  m1lb_perish_already: [{
    p1: [m1j("Mew", ["perishsong", "splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
  ]],
  // m1lb_yawn_basic: Yawn (accuracy true: sin tirada) aplica yawn (dur 2 -> 1 tras residual T1); al final de T2
  // -end silencioso + slp con Random(2,5) raw 0 -> 2; T3 duerme (time 2->1, cant slp); T4 despierta y Tackle
  // (Mew 150).
  m1lb_yawn_basic: [{
    p1: [m1j("Mew", ["yawn", "splash"])],
    p2: [m1j("Snorlax", ["tackle", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // m1lb_yawn_already_status: objetivo quemado -> Yawn falla (-fail) sin tiradas.
  m1lb_yawn_already_status: [{
    p1: [m1j("Mew", ["willowisp", "yawn", "splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
  ]],
  // m1lb_yawn_after_status: si el objetivo se quema antes de que expire Yawn, el trySetStatus final falla en
  // silencio (sin Random(2,5)); Snorlax queda brn (221).
  m1lb_yawn_after_status: [{
    p1: [m1j("Mew", ["yawn", "willowisp", "splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [] },
  ]],
  // m1lb_yawn_switch: Snorlax cambia a Blastoise en T2: yawn se limpia y no hay sueno.
  m1lb_yawn_switch: [{
    p1: [m1j("Mew", ["yawn", "splash"])],
    p2: [m1j("Snorlax", ["splash"]), m1j("Blastoise", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "switch 2"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
  ]],
  // m1lb_yawn_protect: Protect (prioridad +4) bloquea Yawn (-activate move: Protect), sin volatil; el residual
  // de protect+stall consume el shuffle random(0,2) raw 0 de Showdown.
  m1lb_yawn_protect: [{
    p1: [m1j("Mew", ["yawn", "splash"])],
    p2: [m1j("Snorlax", ["protect", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
  ]],
  // m1lb_yawn_sub: el sustituto bloquea Yawn (sin bypasssub) sin tirada de precision; -fail y sin volatil.
  m1lb_yawn_sub: [{
    p1: [m1j("Mew", ["splash", "yawn"])],
    p2: [m1j("Snorlax", ["substitute", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
  ]],
  // m1lb_yawn_insomnia: Insomnia bloquea yawn en onTryAddVolatile (-immune), sin volatil y con el movimiento
  // fallido (moveLastTurnResult false; revision M1l-b: Stomping Tantrum dobla al turno siguiente).
  m1lb_yawn_insomnia: [{
    p1: [m1j("Mew", ["yawn", "splash"])],
    p2: [m1jMon("Snorlax", "Insomnia", undefined, ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
  ]],
  // m1lb_yawn_electric_terrain: Electric Terrain (grounded) bloquea el volatil de Yawn (-activate move:
  // Electric Terrain) y el movimiento cuenta fallido (lastMoveLastTurnResult false).
  m1lb_yawn_electric_terrain: [{
    p1: [m1j("Mew", ["electricterrain", "yawn", "splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [] },
  ]],
  // m1lb_yawn_misty_terrain: Misty Terrain deja aplicar yawn pero al final bloquea slp (-activate Misty
  // Terrain), sin sueno ni Random(2,5).
  m1lb_yawn_misty_terrain: [{
    p1: [m1j("Mew", ["mistyterrain", "yawn", "splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [] },
  ]],
  // m1lb_destinybond_same_turn: Mew L20 (76 PS) usa Destiny Bond y Snorlax lo debilita con Tackle critico
  // [acc 0, crit 0, roll 15]: -activate Mew move: Destiny Bond, cae Snorlax y gana p2 (win B).
  m1lb_destinybond_same_turn: [{
    p1: [m1j("Mew", ["destinybond", "splash"], { level: 20 })],
    p2: [m1j("Snorlax", ["tackle", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0, 15] },
  ]],
  // m1lb_destinybond_removed: T2 Mew usa Splash y quita Destiny Bond; T3 el Tackle de Snorlax lo debilita sin
  // arrastrar al rival (gana p2).
  m1lb_destinybond_removed: [{
    p1: [m1j("Mew", ["destinybond", "splash"], { level: 5 })],
    p2: [m1j("Snorlax", ["tackle", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // m1lb_destinybond_recast_fails: T2 reusar Destiny Bond lo quita y falla (-fail); T3 el Tackle letal ya no lo
  // activa (gana p2).
  m1lb_destinybond_recast_fails: [{
    p1: [m1j("Mew", ["destinybond", "splash"], { level: 5 })],
    p2: [m1j("Snorlax", ["tackle", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // ---------------- M1l-e: phazing, pivotes, Sucker/Focus Punch, Fake Out, First Impression, Mat Block ----------------
  // Phazing: Roar (prio -6) atraviesa Protect (flags.protect ausente) y arrastra con Random(n) entre la banca viva.
  m1le_roar_vs_protect_drag: [{
    p1: [m1j("Mew", ["roar"])],
    p2: [m1j("Snorlax", ["protect"]), m1j("Pikachu", ["splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] }]],
  m1le_roar_drag_2bench: [{
    p1: [m1j("Mew", ["roar", "splash"])],
    p2: [m1j("Snorlax", ["tackle", "splash"]), m1j("Pikachu", ["splash"]), m1j("Blastoise", ["splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0] }]],
  m1le_roar_no_bench: [{
    p1: [m1j("Mew", ["roar", "stompingtantrum"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1le_roar_soundproof: [{
    p1: [m1j("Mew", ["roar", "stompingtantrum"])],
    p2: [m1hAb("Snorlax", "Soundproof", undefined, ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1le_dragontail_drag: [{
    p1: [m1j("Mew", ["dragontail", "splash"])],
    p2: [m1j("Snorlax", ["splash"]), m1j("Pikachu", ["splash"]), m1j("Blastoise", ["splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 1] }]],
  m1le_dragontail_ko_no_drag: [{
    p1: [m1j("Mew", ["dragontail", "splash"])],
    p2: [m1j("Snorlax", ["splash"], { level: 5 }), m1j("Pikachu", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p2", "switch 2"]], queue: [] },
  ]],
  m1le_dragontail_miss: [{
    p1: [m1j("Mew", ["dragontail", "stompingtantrum"])],
    p2: [m1j("Snorlax", ["splash"]), m1j("Pikachu", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [99] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1le_dragontail_hazards: [{
    p1: [m1j("Mew", ["stealthrock", "spikes", "dragontail"])],
    p2: [m1j("Snorlax", ["splash"]), m1j("Pikachu", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [0, 23, 15, 0] },
  ]],
  // Dragon Tail (-6) mas rapido que Circle Throw (-6) del rival: arrastra a Pikachu y la accion pendiente de Snorlax
  // se cancela (Pikachu no ataca; Mew queda a 175).
  m1le_dragontail_cancels_action: [{
    p1: [m1j("Mew", ["dragontail", "splash"])],
    p2: [m1j("Snorlax", ["circlethrow", "splash"]), m1j("Pikachu", ["tackle", "splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0] }]],
  // Pivotes: U-turn (fisico), Volt Switch (especial), Flip Turn (fisico), Parting Shot, Teleport, Baton Pass, Revival Blessing.
  m1le_uturn_pivot: [{
    p1: [m1j("Mew", ["uturn", "splash"]), m1j("Pikachu", ["thunderbolt", "splash"])],
    p2: [m1j("Snorlax", ["tackle", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "switch 2"]], queue: [0, 23, 15] },
  ]],
  m1le_uturn_no_bench: [{
    p1: [m1j("Mew", ["uturn", "stompingtantrum"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1le_uturn_ko_pivot: [{
    p1: [m1j("Mew", ["uturn", "splash"]), m1j("Pikachu", ["splash"])],
    p2: [m1j("Snorlax", ["tackle", "splash"], { level: 5 }), m1j("Blastoise", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "switch 2"]], queue: [] },
    { choices: [["p2", "switch 2"]], queue: [] },
  ]],
  m1le_uturn_lifeorb: [{
    p1: [m1h("Mew", "Life Orb", ["uturn", "splash"]), m1j("Pikachu", ["splash"])],
    p2: [m1j("Snorlax", ["tackle", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "switch 2"]], queue: [0, 23, 15] },
  ]],
  m1le_uturn_hazards: [{
    p1: [m1j("Mew", ["splash", "uturn"]), m1j("Pikachu", ["splash"])],
    p2: [m1j("Snorlax", ["stealthrock", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 23, 15] },
    { choices: [["p1", "switch 2"]], queue: [] },
  ]],
  m1le_uturn_immune_voltswitch: [{
    p1: [m1j("Mew", ["voltswitch", "splash"]), m1j("Pikachu", ["splash"])],
    p2: [m1j("Sandshrew", ["splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  m1le_voltswitch_pivot: [{
    p1: [m1j("Mew", ["voltswitch", "splash"]), m1j("Pikachu", ["splash"])],
    p2: [m1j("Snorlax", ["tackle", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "switch 2"]], queue: [0, 23, 15] },
  ]],
  m1le_flipturn_pivot: [{
    p1: [m1j("Mew", ["flipturn", "splash"]), m1j("Pikachu", ["splash"])],
    p2: [m1j("Snorlax", ["tackle", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "switch 2"]], queue: [0, 23, 15] },
  ]],
  m1le_partingshot: [{
    p1: [m1j("Mew", ["partingshot", "splash"]), m1j("Pikachu", ["splash"])],
    p2: [m1j("Snorlax", ["tackle", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "switch 2"]], queue: [0, 23, 15] },
  ]],
  m1le_partingshot_clearamulet: [{
    p1: [m1j("Mew", ["partingshot", "stompingtantrum"]), m1j("Pikachu", ["splash"])],
    p2: [m1h("Snorlax", "Clear Amulet", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1le_partingshot_no_bench: [{
    p1: [m1j("Mew", ["partingshot", "stompingtantrum"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1le_partingshot_soundproof: [{
    p1: [m1j("Mew", ["partingshot", "stompingtantrum"]), m1j("Pikachu", ["splash"])],
    p2: [m1hAb("Snorlax", "Soundproof", undefined, ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1le_teleport_pivot: [{
    p1: [m1j("Mew", ["teleport", "splash"]), m1j("Pikachu", ["splash"])],
    p2: [m1j("Snorlax", ["tackle", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "switch 2"]], queue: [] },
  ]],
  m1le_teleport_no_bench: [{
    p1: [m1j("Mew", ["teleport", "stompingtantrum"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1le_chilly_prepare_pivot: [{
    p1: [m1j("Mew", ["chillyreception", "splash"]), m1j("Pikachu", ["splash"])],
    p2: [m1j("Snorlax", ["tackle", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "switch 2"]], queue: [0, 23, 15] },
  ]],
  m1le_batonpass_pivot: [{
    p1: [m1j("Mew", ["swordsdance", "batonpass"]), m1j("Pikachu", ["splash"])],
    p2: [m1j("Snorlax", ["tackle", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "switch 2"]], queue: [0, 23, 15] },
  ]],
  m1le_batonpass_no_bench: [{
    p1: [m1j("Mew", ["swordsdance", "batonpass", "stompingtantrum"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1le_shedtail_basic: [{
    p1: [m1j("Mew", ["shedtail", "splash"]), m1j("Pikachu", ["splash"])],
    p2: [m1j("Snorlax", ["tackle", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "switch 2"]], queue: [0, 23, 15] },
  ]],
  m1le_revival_blessing: [{
    p1: [m1j("Pikachu", ["splash"], { level: 5 }), m1j("Mew", ["revivalblessing", "splash"])],
    p2: [m1j("Snorlax", ["tackle", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "switch 2"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "switch 2"]], queue: [] },
  ]],
  m1le_revival_no_fainted: [{
    p1: [m1j("Mew", ["revivalblessing", "stompingtantrum"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // Sucker Punch / Upper Hand / Thunderclap.
  m1le_suckerpunch_vs_tackle: [{
    p1: [m1j("Mew", ["suckerpunch", "splash"])],
    p2: [m1j("Snorlax", ["tackle", "splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0, 23, 15] }]],
  m1le_suckerpunch_status_fail: [{
    p1: [m1j("Mew", ["suckerpunch", "stompingtantrum"])],
    p2: [m1j("Snorlax", ["swordsdance", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 23, 15] },
  ]],
  m1le_suckerpunch_already_moved: [{
    p1: [m1j("Snorlax", ["suckerpunch", "splash"])],
    p2: [m1j("Mew", ["quickattack", "splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  m1le_suckerpunch_vs_switch: [{
    p1: [m1j("Mew", ["suckerpunch", "splash"])],
    p2: [m1j("Snorlax", ["tackle", "splash"]), m1j("Pikachu", ["splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "switch 2"]], queue: [] }]],
  m1le_suckerpunch_sleeping_foe: [{
    p1: [m1j("Mew", ["spore", "suckerpunch", "splash"])],
    p2: [m1j("Snorlax", ["tackle", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 1] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1le_upperhand_thunderclap: [{
    p1: [m1j("Mew", ["upperhand", "splash"])],
    p2: [m1j("Snorlax", ["quickattack", "tackle"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 99] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [0, 23, 15] },
  ]],
  m1le_thunderclap_vs_tackle: [{
    p1: [m1j("Mew", ["thunderclap", "splash"])],
    p2: [m1j("Snorlax", ["tackle", "splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0, 23, 15] }]],
  // Focus Punch: priorityCharge al inicio del turno, -3 de prioridad, pierde foco con dano rival (sin gastar PP).
  m1le_focuspunch_splash: [{
    p1: [m1j("Mew", ["focuspunch", "splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  m1le_focuspunch_break: [{
    p1: [m1j("Mew", ["focuspunch", "stompingtantrum"])],
    p2: [m1j("Snorlax", ["tackle", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 23, 15] },
  ]],
  m1le_focuspunch_vs_suckerpunch: [{
    p1: [m1j("Mew", ["focuspunch", "splash"])],
    p2: [m1j("Snorlax", ["suckerpunch", "splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  m1le_focuspunch_vs_switch: [{
    p1: [m1j("Mew", ["focuspunch", "splash"])],
    p2: [m1j("Snorlax", ["splash"]), m1j("Pikachu", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "switch 2"]], queue: [0, 23, 15] },
    { choices: [["p2", "switch 2"]], queue: [] },
  ]],
  // Fake Out / First Impression (solo primera accion de movimiento desde que entra) y Mat Block.
  m1le_fakeout_firstimpression: [{
    p1: [m1j("Mew", ["fakeout", "firstimpression", "splash"]), m1j("Pikachu", ["fakeout", "splash"])],
    p2: [m1j("Snorlax", ["tackle", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 99] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "switch 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 99] },
  ]],
  m1le_fakeout_fullpara: [{
    p1: [m1j("Mew", ["splash", "fakeout"])],
    p2: [m1j("Snorlax", ["thunderwave", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [1] },
  ]],
  m1le_matblock: [{
    p1: [m1j("Mew", ["matblock", "splash"])],
    p2: [m1j("Snorlax", ["tackle", "swordsdance"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1le_matblock_status_pass: [{
    p1: [m1j("Mew", ["matblock", "splash"])],
    p2: [m1j("Snorlax", ["thunderwave", "tackle"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] }]],
  m1le_matblock_notfail_tantrum: [{
    p1: [m1j("Mew", ["matblock", "splash"])],
    p2: [m1j("Snorlax", ["tackle", "stompingtantrum"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 23, 15] },
  ]],
  m1le_matblock_slow_fail: [{
    p1: [m1j("Snorlax", ["matblock", "splash"])],
    p2: [m1j("Mew", ["tackle", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // M1l-e con M1l-a (Sustituto): Shed Tail, Baton Pass con sub, U-turn/Dragon Tail contra sub y Focus Punch vs sub/Protect.
  m1le_shedtail_no_bench: [{
    p1: [m1j("Mew", ["shedtail", "stompingtantrum"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1le_shedtail_weak: [{
    p1: [m1j("Mew", ["shedtail", "splash", "stompingtantrum"]), m1j("Pikachu", ["splash"])],
    p2: [m1j("Snorlax", ["tackle", "splash"])],
  }, [
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 3"], ["p2", "move 2"]], queue: [0, 23, 15] },
  ]],
  m1le_shedtail_has_sub: [{
    p1: [m1j("Mew", ["substitute", "shedtail", "stompingtantrum"]), m1j("Pikachu", ["splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1le_shedtail_sub_inherited: [{
    p1: [m1j("Mew", ["shedtail", "splash"]), m1j("Pikachu", ["splash"])],
    p2: [m1j("Pikachu", ["quickattack", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "switch 2"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1le_batonpass_sub: [{
    p1: [m1j("Mew", ["substitute", "swordsdance", "batonpass"]), m1j("Pikachu", ["splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "switch 2"]], queue: [] },
  ]],
  m1le_batonpass_sub_damaged: [{
    p1: [m1j("Mew", ["substitute", "batonpass"]), m1j("Pikachu", ["splash"])],
    p2: [m1j("Snorlax", ["tackle", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "switch 2"]], queue: [] },
  ]],
  m1le_uturn_vs_sub: [{
    p1: [m1j("Mew", ["uturn", "splash"]), m1j("Pikachu", ["splash"])],
    p2: [m1j("Snorlax", ["substitute", "splash"])],
  }, [
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [0, 23, 15] },
    { choices: [["p1", "switch 2"]], queue: [] },
  ]],
  m1le_dragontail_vs_sub: [{
    p1: [m1j("Mew", ["dragontail", "splash"])],
    p2: [m1j("Snorlax", ["substitute", "splash"]), m1j("Pikachu", ["splash"])],
  }, [
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [0, 23, 15] },
  ]],
  m1le_focuspunch_vs_sub: [{
    p1: [m1j("Mew", ["substitute", "focuspunch", "splash"])],
    p2: [m1j("Snorlax", ["tackle", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15, 0, 23, 15] },
  ]],
  m1le_focuspunch_vs_protect: [{
    p1: [m1j("Mew", ["focuspunch", "splash"])],
    p2: [m1j("Snorlax", ["protect", "splash"])],
  }, [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] }]],
  // ---------------- M1l-e + M1l-b: trapping vs pivotes/phazing, Baton Pass con volatiles M1l-b, legalidad -----------------
  // Trapping (partiallytrapped) NO impide U-turn/Volt Switch/Flip Turn/Parting Shot/Teleport/Chilly Reception/Baton Pass/
  // Shed Tail en Showdown 0.11.11: el pivote se ejecuta y el |switch| posterior (requestState switch) no comprueba trapped.
  m1le_trap_uturn: [{
    p1: [m1j("Mew", ["splash", "uturn", "swordsdance"]), m1j("Pikachu", ["splash"])],
    p2: [m1j("Snorlax", ["bind", "splash"])],
  }, [
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [0, 23, 15, 0] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 23, 15] },
    { choices: [["p1", "switch 2"]], queue: [] },
  ]],
  m1le_trap_voltswitch: [{
    p1: [m1j("Mew", ["splash", "voltswitch", "swordsdance"]), m1j("Pikachu", ["splash"])],
    p2: [m1j("Snorlax", ["bind", "splash"])],
  }, [
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [0, 23, 15, 0] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 23, 15] },
    { choices: [["p1", "switch 2"]], queue: [] },
  ]],
  m1le_trap_flipturn: [{
    p1: [m1j("Mew", ["splash", "flipturn", "swordsdance"]), m1j("Pikachu", ["splash"])],
    p2: [m1j("Snorlax", ["bind", "splash"])],
  }, [
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [0, 23, 15, 0] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 23, 15] },
    { choices: [["p1", "switch 2"]], queue: [] },
  ]],
  m1le_trap_partingshot: [{
    p1: [m1j("Mew", ["splash", "partingshot", "swordsdance"]), m1j("Pikachu", ["splash"])],
    p2: [m1j("Snorlax", ["bind", "splash"])],
  }, [
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [0, 23, 15, 0] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0] },
    { choices: [["p1", "switch 2"]], queue: [] },
  ]],
  m1le_trap_teleport: [{
    p1: [m1j("Mew", ["splash", "teleport", "swordsdance"]), m1j("Pikachu", ["splash"])],
    p2: [m1j("Snorlax", ["bind", "splash"])],
  }, [
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [0, 23, 15, 0] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "switch 2"]], queue: [] },
  ]],
  m1le_trap_chilly: [{
    p1: [m1j("Mew", ["splash", "chillyreception", "swordsdance"]), m1j("Pikachu", ["splash"])],
    p2: [m1j("Snorlax", ["bind", "splash"])],
  }, [
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [0, 23, 15, 0] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "switch 2"]], queue: [] },
  ]],
  // Baton Pass estando atrapado: pivotea y el entrante hereda partiallytrapped (duracion restante y fuente) ademas de boosts.
  m1le_trap_batonpass: [{
    p1: [m1j("Mew", ["splash", "batonpass", "swordsdance"]), m1j("Pikachu", ["splash"])],
    p2: [m1j("Snorlax", ["bind", "splash"])],
  }, [
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [0, 23, 15, 0] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "switch 2"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
  ]],
  // Shed Tail estando atrapado: quita partiallytrapped en silencio, crea sustituto 43 y paga 88 (144 -> 56).
  m1le_trap_shedtail: [{
    p1: [m1j("Mew", ["splash", "shedtail", "swordsdance"]), m1j("Pikachu", ["splash"])],
    p2: [m1j("Snorlax", ["bind", "splash"])],
  }, [
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [0, 23, 15, 0] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "switch 2"]], queue: [] },
  ]],
  // Phazing contra objetivo atrapado: Roar (y Dragon Tail) arrastran igual (dragIn ignora trapped) y limpian volatiles.
  m1le_phaze_trapped_roar: [{
    p1: [m1j("Mew", ["bind", "roar", "splash"])],
    p2: [m1j("Snorlax", ["splash"]), m1j("Pikachu", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [] },
  ]],
  m1le_phaze_trapped_dragontail: [{
    p1: [m1j("Snorlax", ["bind", "dragontail", "splash"])],
    p2: [m1j("Mew", ["splash"]), m1j("Pikachu", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15, 0] },
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [] },
  ]],
  // Roar sobre Snorlax con Leech Seed + Curse + Taunt: arrastra a Pikachu (110 intacto, sin residuales heredados).
  m1le_phaze_leechseed_curse_taunt_roar: [{
    p1: [m1j("Gengar", ["leechseed", "curse", "taunt", "roar"])],
    p2: [m1j("Snorlax", ["splash", "tackle"]), m1j("Pikachu", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 4"], ["p2", "move 2"]], queue: [0] },
  ]],
  // Baton Pass copia Leech Seed (Pikachu 110 -> 97 -> 84) y boosts (+2 Atk).
  m1le_batonpass_leechseed: [{
    p1: [m1j("Mew", ["splash", "swordsdance", "batonpass"]), m1j("Pikachu", ["splash"])],
    p2: [m1j("Snorlax", ["leechseed", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 3"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "switch 2"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
  ]],
  // Baton Pass copia Curse Fantasma (Pikachu 110 -> 83 -> 56) y boosts.
  m1le_batonpass_curse: [{
    p1: [m1j("Mew", ["splash", "swordsdance", "batonpass"]), m1j("Pikachu", ["splash"])],
    p2: [m1j("Gengar", ["curse", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 3"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "switch 2"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
  ]],
  // Baton Pass copia Perish Song con su contador: Pikachu y Snorlax caen en el residual 24 de T5 (gana p1).
  m1le_batonpass_perish: [{
    p1: [m1j("Mew", ["splash", "batonpass"]), m1j("Pikachu", ["splash"])],
    p2: [m1j("Snorlax", ["perishsong", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "switch 2"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
  ]],
  // Z-Baton Pass (Mew Normalium Z) atraviesa Taunt y copia Taunt al entrar Pikachu (Showdown: T1 Taunt, Z-Baton Pass).
  m1le_batonpass_z_taunt: [{
    p1: [m1h("Mew", "Normalium Z", ["batonpass", "splash"]), m1j("Pikachu", ["splash"])],
    p2: [m1h("Mew", "Choice Scarf", ["taunt", "splash"])],
  }, [
    { choices: [["p1", "move 1 zmove"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "switch 2"]], queue: [] },
  ], "gen9nationaldexag"],
  // Baton Pass copia micleberry: Mew come Micle Berry (PS 10), Baton Pass a Pikachu; Thunderbolt con tirada 83 acierta
  // (70 -> 84 con Micle) y hace 28 (Snorlax 235 -> 207).
  m1le_batonpass_micle: [{
    p1: [m1h("Mew", "Micle Berry", ["splash", "batonpass"]), m1j("Pikachu", ["thunderbolt", "splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { hp: { p1: 10 }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "switch 2"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [83, 23, 15, 99] },
  ]],
  // Focus Punch + M1l-b: Disable aborta en BeforeMove tras el priorityCharge, sin gastar PP; Stomping Tantrum siguiente
  // dobla BP (150) y debilita a Snorlax (75 -> 0).
  m1le_fp_disable_stomping: [{
    p1: [m1j("Mew", ["focuspunch", "splash", "stompingtantrum"])],
    p2: [m1j("Snorlax", ["disable", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 3"], ["p2", "move 2"]], queue: [0, 23, 15] },
  ]],
  // Focus Punch + Imprison aplicado en el mismo turno (Mew rival con EV Vel): BeforeMove aborta sin gastar PP;
  // T3 Thunderbolt (no encarcelado) hace 34 (175 -> 141).
  m1le_fp_imprison: [{
    p1: [m1j("Mew", ["focuspunch", "thunderbolt", "splash"])],
    p2: [m1j("Mew", ["imprison", "focuspunch", "splash"], { evs: { spe: 252 } })],
  }, [
    { choices: [["p1", "move 3"], ["p2", "move 3"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 3"]], queue: [0, 23, 15, 99] },
  ]],
  // Focus Punch + Torment en el mismo turno: Torment no tiene BeforeMove, Focus Punch golpea (235 -> 75).
  m1le_fp_torment_midturn: [{
    p1: [m1j("Mew", ["focuspunch", "splash"])],
    p2: [m1j("Snorlax", ["torment", "splash"])],
  }, [
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
  ]],
  // Encore sobre un Focus Punch elegido en el mismo turno: priorityCharge emite -singleturn igualmente (107), Encore
  // fuerza Splash (OverrideAction) y Focus Punch no gasta PP.
  m1le_fp_encore_override: [{
    p1: [m1j("Mew", ["focuspunch", "splash"])],
    p2: [m1j("Snorlax", ["encore", "splash"])],
  }, [
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
  ]],
  // Encore fuerza Focus Punch cuando se habia elegido Splash: sin priorityCharge no hay -singleturn ni volatil, pero
  // Focus Punch se ejecuta igual (Mew 175 -> 144 -> 108).
  m1le_fp_encore_forced: [{
    p1: [m1j("Snorlax", ["focuspunch", "splash"])],
    p2: [m1j("Mew", ["encore", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15, 0] },
  ]],
  // Un movimiento de estado (Leech Seed) no rompe el foco de Focus Punch; el drenaje posterior deja Mew 154, Snorlax 96.
  m1le_fp_leechseed_no_break: [{
    p1: [m1j("Mew", ["focuspunch", "splash"])],
    p2: [m1j("Snorlax", ["leechseed", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
  ]],
  // Encore fuerza Fake Out en el turno 2: activeMoveActions = 2 > 1 -> onTry falla firstturn (gasta PP de Fake Out).
  m1le_fakeout_encore: [{
    p1: [m1j("Munchlax", ["fakeout", "splash"])],
    p2: [m1j("Mew", ["encore", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [0, 23, 15, 0] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0] },
  ]],
  // Mat Block vs Z/Max (M1k): Breakneck Blitz / Max Strike pasan (checkMoveBypassesProtect) con bypassProtect:
  // -zbroken y dano x0.25 (Mew 175 -> 160 / 161; Max Strike ademas baja Vel -1).
  m1le_matblock_z: [{
    p1: [m1j("Mew", ["matblock", "splash"])],
    p2: [m1h("Snorlax", "Normalium Z", ["tackle", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1 zmove"]], queue: [23, 15] },
  ], "gen9nationaldexag"],
  m1le_matblock_max: [{
    p1: [m1j("Mew", ["matblock", "splash"])],
    p2: [m1j("Snorlax", ["tackle", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1 dynamax"]], queue: [23, 15] },
  ], "gen8customgame"],
  // Sucker Punch vs objetivo encorado a estado: falla (-fail, sin tiradas); encorado a Tackle: acierta (Snorlax 197)
  // y Tackle encorado golpea despues (Mew 100). Upper Hand vs Quick Attack (+1): acierta (Snorlax 165) y flincha.
  m1le_sucker_vs_encore_status: [{
    p1: [m1j("Mew", ["suckerpunch", "encore", "splash"])],
    p2: [m1j("Snorlax", ["splash", "tackle"])],
  }, [
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
  ]],
  m1le_sucker_vs_encore_damaging: [{
    p1: [m1j("Mew", ["suckerpunch", "encore", "splash"])],
    p2: [m1j("Snorlax", ["tackle", "splash"])],
  }, [
    { choices: [["p1", "move 3"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 0, 23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0, 23, 15] },
  ]],
  m1le_upperhand_vs_priority: [{
    p1: [m1j("Mew", ["upperhand", "splash"])],
    p2: [m1j("Snorlax", ["quickattack", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0] },
  ]],

  // ================= M1l-d x M1l-b: Destiny Bond, BeforeMove/selfdestruct, Taunt/Encore/Disable =================
  m1ld_db_vs_explosion: [{ p1: [m1j("Mew", ["destinybond"])], p2: [m1j("Snorlax", ["explosion"])] },
    [{ hp: { p1: 100 }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] }]],
  m1ld_db_vs_finalgambit: [{ p1: [m1j("Mew", ["destinybond"])], p2: [m1j("Snorlax", ["finalgambit"])] },
    [{ hp: { p1: 100 }, choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] }]],
  m1ld_db_snorlax_vs_explosion: [{ p1: [m1j("Mew", ["splash", "explosion"])], p2: [m1j("Snorlax", ["destinybond"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
      { hp: { p2: 100 }, choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    ]],
  m1ld_db_snorlax_vs_finalgambit: [{ p1: [m1j("Mew", ["splash", "finalgambit"])], p2: [m1j("Snorlax", ["destinybond"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
      { hp: { p2: 100 }, choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0] },
    ]],
  m1ld_db_vs_ohko: [{ p1: [m1j("Mew", ["splash", "fissure"])], p2: [m1j("Snorlax", ["destinybond"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
      { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0] },
    ]],
  m1ld_db_vs_fling: [{ p1: [m1h("Mew", "Iron Ball", ["splash", "fling"])], p2: [m1j("Snorlax", ["destinybond"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
      { hp: { p2: 20 }, choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    ]],
  m1ld_db_vs_beatup: [{ p1: [m1j("Mew", ["splash", "beatup"])], p2: [m1j("Snorlax", ["destinybond"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
      { hp: { p2: 9 }, choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0, 23, 15] },
    ]],
  m1ld_explosion_para_abort: [{ p1: [m1j("Mew", ["splash", "explosion"])], p2: [m1j("Snorlax", ["thunderwave", "splash"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
      { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0] },
    ]],
  m1ld_explosion_sleep_abort: [{ p1: [m1j("Mew", ["splash", "explosion"])], p2: [m1j("Snorlax", ["spore", "splash"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 2] },
      { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [] },
    ]],
  m1ld_explosion_taunt_allowed: [{ p1: [m1j("Snorlax", ["splash", "explosion"])], p2: [m1j("Mew", ["taunt", "splash"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
      { choices: [["p1", "move 2"], ["p2", "move 2"]], queue: [0, 23, 15] },
    ]],
  m1ld_taunt_stockpile_swallow_spitup: [{ p1: [m1j("Snorlax", ["stockpile", "swallow", "spitup"])], p2: [m1j("Mew", ["taunt", "splash"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
      { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0] },
      { choices: [["p1", "move 3"], ["p2", "move 2"]], queue: [0, 23, 15] },
    ]],
  m1ld_encore_stockpile: [{ p1: [m1j("Snorlax", ["stockpile", "swallow"])], p2: [m1j("Mew", ["encore", "splash"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
      { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [0] },
    ]],
  m1ld_disable_stockpile: [{ p1: [m1j("Snorlax", ["stockpile", "swallow"])], p2: [m1j("Mew", ["disable", "splash"])] },
    [
      { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [] },
      { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
    ]],
  m1ld_fling_taunt: [{ p1: [m1h("Snorlax", "Leftovers", ["fling"])], p2: [m1j("Mew", ["taunt", "splash"])] },
    [{ choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 0, 23, 15] }]],
  // ================= M1g3: habilidades L2 =================
  m1g3_analytic_slow: [{ p1: [{"species":"Snorlax","level":50,"ability":"Analytic","moves":["tackle"]}], p2: [{"species":"Mew","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_analytic_base: [{ p1: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["tackle"]}], p2: [{"species":"Mew","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_analytic_fast: [{ p1: [{"species":"Mew","level":50,"ability":"Analytic","moves":["tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_darkaura_pulse: [{ p1: [{"species":"Mew","level":50,"ability":"Dark Aura","moves":["darkpulse"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [99, 23, 15, 99] },
  ]],
  m1g3_darkaura_base: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["darkpulse"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [99, 23, 15, 99] },
  ]],
  m1g3_aurabreak_dark: [{ p1: [{"species":"Mew","level":50,"ability":"Dark Aura","moves":["darkpulse"]}], p2: [{"species":"Snorlax","level":50,"ability":"Aura Break","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [99, 23, 15, 99] },
  ]],
  m1g3_fairyaura_moonblast: [{ p1: [{"species":"Mew","level":50,"ability":"Fairy Aura","moves":["moonblast"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [99, 23, 15, 99] },
  ]],
  m1g3_tablets: [{ p1: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Tablets of Ruin","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 0, 0, 0, 0, 23, 15, 0, 0, 0, 0, 0, 0, 0] },
  ]],
  m1g3_tablets_base: [{ p1: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 0, 0, 0, 0, 23, 15, 0, 0, 0, 0, 0, 0, 0] },
  ]],
  m1g3_tablets_both: [{ p1: [{"species":"Snorlax","level":50,"ability":"Tablets of Ruin","moves":["tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Tablets of Ruin","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 0, 0, 0, 0, 23, 0, 15, 0, 0, 0, 0, 0, 0, 0] },
  ]],
  m1g3_sword: [{ p1: [{"species":"Snorlax","level":50,"ability":"Sword of Ruin","moves":["tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 0, 0, 0, 0, 23, 15, 0, 0, 0, 0, 0, 0, 0] },
  ]],
  m1g3_beads: [{ p1: [{"species":"Mew","level":50,"ability":"Beads of Ruin","moves":["psychic"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [99, 23, 15, 99] },
  ]],
  m1g3_beads_base: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["psychic"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [99, 23, 15, 99] },
  ]],
  m1g3_vessel: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["psychic"]}], p2: [{"species":"Snorlax","level":50,"ability":"Vessel of Ruin","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [99, 23, 15, 99] },
  ]],
  m1g3_heavymetal_lowkick: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["lowkick"]}], p2: [{"species":"Charizard","level":50,"ability":"Heavy Metal","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 0, 0, 0, 0, 23, 15, 0, 0, 0, 0, 0, 0, 0] },
  ]],
  m1g3_heavymetal_base: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["lowkick"]}], p2: [{"species":"Charizard","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 0, 0, 0, 0, 23, 15, 0, 0, 0, 0, 0, 0, 0] },
  ]],
  m1g3_lightmetal_lowkick: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["lowkick"]}], p2: [{"species":"Gyarados","level":50,"ability":"Light Metal","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_lightmetal_base: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["lowkick"]}], p2: [{"species":"Gyarados","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_longreach_helmet: [{ p1: [{"species":"Mew","level":50,"ability":"Long Reach","moves":["tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","item":"Rocky Helmet","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_longreach_base: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","item":"Rocky Helmet","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_orichalcum_tackle: [{ p1: [{"species":"Snorlax","level":50,"ability":"Orichalcum Pulse","moves":["tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 0, 0, 0, 0, 23, 15, 0, 0, 0, 0, 0, 0, 0, 0, 0] },
  ]],
  m1g3_punkrock_att: [{ p1: [{"species":"Mew","level":50,"ability":"Punk Rock","moves":["hypervoice"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_punkrock_def: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["hypervoice"]}], p2: [{"species":"Snorlax","level":50,"ability":"Punk Rock","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_punkrock_both: [{ p1: [{"species":"Mew","level":50,"ability":"Punk Rock","moves":["hypervoice"]}], p2: [{"species":"Snorlax","level":50,"ability":"Punk Rock","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_punkrock_base: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["hypervoice"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_reckless_doubleedge: [{ p1: [{"species":"Snorlax","level":50,"ability":"Reckless","moves":["doubleedge"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 0, 0, 0, 0, 23, 15, 0, 0, 0, 0, 0, 0, 0] },
  ]],
  m1g3_reckless_doubleedge_base: [{ p1: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["doubleedge"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 0, 0, 0, 0, 23, 15, 0, 0, 0, 0, 0, 0, 0] },
  ]],
  m1g3_reckless_hjk: [{ p1: [{"species":"Mew","level":50,"ability":"Reckless","moves":["highjumpkick"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_reckless_hjk_base: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["highjumpkick"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_serenegrace_59: [{ p1: [{"species":"Snorlax","level":50,"ability":"Serene Grace","moves":["bodyslam"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 0, 0, 0, 59, 23, 15, 59, 0, 0, 0, 3] },
  ]],
  m1g3_serenegrace_60: [{ p1: [{"species":"Snorlax","level":50,"ability":"Serene Grace","moves":["bodyslam"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 0, 0, 0, 60, 23, 15, 60, 0, 0, 0, 0, 0, 0, 0] },
  ]],
  m1g3_sheerforce_lo: [{ p1: [{"species":"Snorlax","level":50,"ability":"Sheer Force","item":"Life Orb","moves":["bodyslam"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 0, 0, 0, 0, 23, 15, 0, 0, 0, 0, 0, 0, 0] },
  ]],
  m1g3_sheerforce_lo_base: [{ p1: [{"species":"Snorlax","level":50,"ability":"Run Away","item":"Life Orb","moves":["bodyslam"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 0, 0, 0, 0, 23, 15, 0, 0, 0, 0, 3] },
  ]],
  m1g3_stench_9: [{ p1: [{"species":"Mew","level":50,"ability":"Stench","moves":["tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [9, 23, 15, 9] },
  ]],
  m1g3_stench_10: [{ p1: [{"species":"Mew","level":50,"ability":"Stench","moves":["tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [10, 23, 15, 10] },
  ]],
  m1g3_stakeout_switch: [{ p1: [{"species":"Snorlax","level":50,"ability":"Stakeout","moves":["tackle","splash"]}], p2: [{"species":"Mew","level":50,"ability":"Run Away","moves":["splash"]},{"species":"Snorlax","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "switch 2"]], queue: [0, 0, 0, 0, 23, 15, 0, 0, 0, 0] },
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 0, 0, 0, 0, 23, 15, 0, 0, 0, 0, 0, 0, 0] },
  ]],
  m1g3_supremeoverlord: [{ p1: [{"species":"Magikarp","level":1,"ability":"Run Away","moves":["splash"]},{"species":"Snorlax","level":50,"ability":"Supreme Overlord","moves":["tackle","splash"]}], p2: [{"species":"Mew","level":50,"ability":"Run Away","moves":["tackle","splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "switch 2"],["p2", "move 2"]], queue: [] },
    { choices: [["p1", "move 1"],["p2", "move 2"]], queue: [0, 23, 15] },
  ]],
  m1g3_static_2: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Static","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15, 2] },
  ]],
  m1g3_static_3: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Static","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15, 3] },
  ]],
  m1g3_effectspore_10: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Effect Spore","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [10, 23, 15, 10, 0] },
  ]],
  m1g3_effectspore_11: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Effect Spore","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [11, 23, 15, 11] },
  ]],
  m1g3_effectspore_20: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Effect Spore","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [20, 23, 15, 20] },
  ]],
  m1g3_effectspore_21: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Effect Spore","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [21, 23, 15, 21] },
  ]],
  m1g3_effectspore_29: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Effect Spore","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [29, 23, 15, 29] },
  ]],
  m1g3_effectspore_30: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Effect Spore","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [30, 23, 15, 30] },
  ]],
  m1g3_effectspore_grass: [{ p1: [{"species":"Bulbasaur","level":50,"ability":"Run Away","moves":["tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Effect Spore","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_shielddust: [{ p1: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["bodyslam"]}], p2: [{"species":"Mew","level":50,"ability":"Shield Dust","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_shielddust_base: [{ p1: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["bodyslam"]}], p2: [{"species":"Mew","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15, 0] },
  ]],
  m1g3_roughskin_helmet: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Rough Skin","item":"Rocky Helmet","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_aftermath_ko: [{ p1: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["tackle"]}], p2: [{"species":"Snorlax","level":1,"ability":"Aftermath","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_aftermath_nocontact: [{ p1: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["earthquake"]}], p2: [{"species":"Snorlax","level":1,"ability":"Aftermath","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_gooey_ko: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["tackle"]}], p2: [{"species":"Snorlax","level":1,"ability":"Gooey","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_stamina_alive: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Stamina","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_stamina_ko: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["tackle"]}], p2: [{"species":"Snorlax","level":1,"ability":"Stamina","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_synchronize_flamebody: [{ p1: [{"species":"Snorlax","level":50,"ability":"Synchronize","moves":["tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Flame Body","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 0, 0, 0, 0, 23, 15, 0, 0, 0, 0, 0, 0, 0, 0, 0] },
  ]],
  m1g3_toxicdebris: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Toxic Debris","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_sandspit: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Sand Spit","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_corrosion_toxic: [{ p1: [{"species":"Snorlax","level":50,"ability":"Corrosion","moves":["toxic"]}], p2: [{"species":"Aron","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0] },
  ]],
  m1g3_corrosion_base: [{ p1: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["toxic"]}], p2: [{"species":"Aron","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 0, 0, 0, 0, 0, 0, 0, 0, 0] },
  ]],
  m1g3_poisonheal: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["tackle","toxic","splash"]}], p2: [{"species":"Snorlax","level":50,"ability":"Poison Heal","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"],["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 3"],["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 3"],["p2", "move 1"]], queue: [] },
  ]],
  m1g3_earlybird_runaway: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["splash"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["spore","splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 0] },
    { choices: [["p1", "move 1"],["p2", "move 2"]], queue: [] },
  ]],
  m1g3_earlybird: [{ p1: [{"species":"Mew","level":50,"ability":"Early Bird","moves":["splash"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["spore","splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 0] },
    { choices: [["p1", "move 1"],["p2", "move 2"]], queue: [] },
  ]],
  m1g3_quickfeet_runaway: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["tackle","splash"]}], p2: [{"species":"Blastoise","level":50,"ability":"Run Away","moves":["thunderwave","tackle"]}] }, [
    { choices: [["p1", "move 2"],["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 1"],["p2", "move 2"]], queue: [0, 23, 15, 3, 0, 23, 15] },
  ]],
  m1g3_quickfeet: [{ p1: [{"species":"Mew","level":50,"ability":"Quick Feet","moves":["tackle","splash"]}], p2: [{"species":"Blastoise","level":50,"ability":"Run Away","moves":["thunderwave","tackle"]}] }, [
    { choices: [["p1", "move 2"],["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 1"],["p2", "move 2"]], queue: [3, 0, 23, 15, 0, 23, 15] },
  ]],
  m1g3_slowstart: [{ p1: [{"species":"Mew","level":50,"ability":"Slow Start","moves":["tackle","splash"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_truant: [{ p1: [{"species":"Mew","level":50,"ability":"Truant","moves":["splash"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
  ]],
  m1g3_liquidooze: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["gigadrain"]}], p2: [{"species":"Snorlax","level":50,"ability":"Liquid Ooze","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_liquidooze_base: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["gigadrain"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_leafguard_sun: [{ p1: [{"species":"Snorlax","level":50,"ability":"Leaf Guard","moves":["splash"]}], p2: [{"species":"Ninetales","level":50,"ability":"Drought","moves":["willowisp"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0] },
  ]],
  m1g3_leafguard_nosun: [{ p1: [{"species":"Snorlax","level":50,"ability":"Leaf Guard","moves":["splash"]}], p2: [{"species":"Ninetales","level":50,"ability":"Run Away","moves":["willowisp"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0] },
  ]],
  m1g3_innerfocus_fakeout: [{ p1: [{"species":"Snorlax","level":50,"ability":"Inner Focus","moves":["tackle"]}], p2: [{"species":"Mew","level":50,"ability":"Run Away","moves":["fakeout"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15, 0, 0, 23, 15] },
  ]],
  m1g3_innerfocus_fakeout_base: [{ p1: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["tackle"]}], p2: [{"species":"Mew","level":50,"ability":"Run Away","moves":["fakeout"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15, 0] },
  ]],
  m1g3_sturdy_survive: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["tackle"]}], p2: [{"species":"Snorlax","level":1,"ability":"Sturdy","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_unnerve_sitrus: [{ p1: [{"species":"Snorlax","level":50,"ability":"Run Away","item":"Sitrus Berry","moves":["splash"]}], p2: [{"species":"Mew","level":50,"ability":"Unnerve","item":"Choice Band","moves":["tackle"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_unnerve_sitrus_base: [{ p1: [{"species":"Snorlax","level":50,"ability":"Run Away","item":"Sitrus Berry","moves":["splash"]}], p2: [{"species":"Mew","level":50,"ability":"Run Away","item":"Choice Band","moves":["tackle"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_unburden_sitrus: [{ p1: [{"species":"Snorlax","level":50,"ability":"Unburden","item":"Sitrus Berry","moves":["splash"]}], p2: [{"species":"Mew","level":50,"ability":"Run Away","item":"Choice Band","moves":["tackle"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_klutz_choiceband: [{ p1: [{"species":"Mew","level":50,"ability":"Klutz","item":"Choice Band","moves":["tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_klutz_choiceband_base: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","item":"Choice Band","moves":["tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_synch_lum_order: [{ p1: [{"species":"Snorlax","level":50,"ability":"Synchronize","item":"Lum Berry","moves":["splash"]}], p2: [{"species":"Mew","level":50,"ability":"Run Away","moves":["willowisp"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0] },
  ]],
  m1g3_angerpoint_crit: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Anger Point","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 0, 15] },
  ]],
  m1g3_angerpoint_nocrit: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Anger Point","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_angershell: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["closecombat"]}], p2: [{"species":"Snorlax","level":50,"ability":"Anger Shell","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 0, 0] },
  ]],
  m1g3_berserk: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["closecombat"]}], p2: [{"species":"Snorlax","level":50,"ability":"Berserk","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 0, 0] },
  ]],
  m1g3_baddreams: [{ p1: [{"species":"Mew","level":50,"ability":"Bad Dreams","moves":["spore"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 0] },
  ]],
  m1g3_moody: [{ p1: [{"species":"Snorlax","level":50,"ability":"Moody","moves":["splash"]}], p2: [{"species":"Mew","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 0] },
  ]],
  m1g3_damp_aftermath: [{ p1: [{"species":"Snorlax","level":50,"ability":"Damp","moves":["tackle"]}], p2: [{"species":"Snorlax","level":1,"ability":"Aftermath","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_flashfire_immune: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["flamethrower","tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Flash Fire","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_flashfire_boost: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["flamethrower","splash"]}], p2: [{"species":"Snorlax","level":50,"ability":"Flash Fire","moves":["splash","flamethrower"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"],["p2", "move 2"]], queue: [99, 23, 15, 99] },
  ]],
  m1g3_flashfire_base: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["splash"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["flamethrower"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [99, 23, 15, 99] },
  ]],
  m1g3_flowerveil: [{ p1: [{"species":"Meganium","level":50,"ability":"Flower Veil","moves":["splash"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["toxic","growl"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 1"],["p2", "move 2"]], queue: [0] },
  ]],
  m1g3_goodasgold: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["thunderwave","tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Good as Gold","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_goodasgold_sr: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["stealthrock"]}], p2: [{"species":"Snorlax","level":50,"ability":"Good as Gold","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
  ]],
  m1g3_windrider: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["gust","tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Wind Rider","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_overcoat_spore: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["spore","tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Overcoat","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_poisonpoint_2: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Poison Point","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15, 2] },
  ]],
  m1g3_poisonpoint_3: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Poison Point","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15, 3] },
  ]],
  m1g3_poisontouch_2: [{ p1: [{"species":"Mew","level":50,"ability":"Poison Touch","moves":["tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15, 2] },
  ]],
  m1g3_poisontouch_3: [{ p1: [{"species":"Mew","level":50,"ability":"Poison Touch","moves":["tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15, 3] },
  ]],
  m1g3_poisontouch_shielddust: [{ p1: [{"species":"Mew","level":50,"ability":"Poison Touch","moves":["tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Shield Dust","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_toxicchain_2: [{ p1: [{"species":"Mew","level":50,"ability":"Toxic Chain","moves":["tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15, 2] },
  ]],
  m1g3_mummy: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Mummy","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_lingeringaroma: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Lingering Aroma","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_wanderingspirit: [{ p1: [{"species":"Mew","level":50,"ability":"Huge Power","moves":["tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Wandering Spirit","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_rattled_bite: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["bite"]}], p2: [{"species":"Snorlax","level":50,"ability":"Rattled","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [99, 23, 15, 99] },
  ]],
  m1g3_rattled_intimidate: [{ p1: [{"species":"Mew","level":50,"ability":"Rattled","moves":["splash"]}], p2: [{"species":"Snorlax","level":50,"ability":"Intimidate","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
  ]],
  m1g3_justified: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["bite"]}], p2: [{"species":"Snorlax","level":50,"ability":"Justified","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [99, 23, 15, 99] },
  ]],
  m1g3_steamengine: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["watergun"]}], p2: [{"species":"Snorlax","level":50,"ability":"Steam Engine","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_watercompaction: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["watergun"]}], p2: [{"species":"Snorlax","level":50,"ability":"Water Compaction","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_weakarmor: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Weak Armor","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_cottondown: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Cotton Down","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_tanglinghair: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Tangling Hair","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_steadfast: [{ p1: [{"species":"Snorlax","level":50,"ability":"Steadfast","moves":["tackle"]}], p2: [{"species":"Mew","level":50,"ability":"Run Away","moves":["fakeout"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15, 0] },
  ]],
  m1g3_moxie_last: [{ p1: [{"species":"Mew","level":50,"ability":"Moxie","moves":["tackle"]}], p2: [{"species":"Snorlax","level":1,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_moxie: [{ p1: [{"species":"Mew","level":50,"ability":"Moxie","moves":["tackle"]}], p2: [{"species":"Snorlax","level":1,"ability":"Run Away","moves":["splash"]},{"species":"Mew","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_grimneigh: [{ p1: [{"species":"Mew","level":50,"ability":"Grim Neigh","moves":["tackle"]}], p2: [{"species":"Snorlax","level":1,"ability":"Run Away","moves":["splash"]},{"species":"Mew","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_chillingneigh: [{ p1: [{"species":"Mew","level":50,"ability":"Chilling Neigh","moves":["tackle"]}], p2: [{"species":"Snorlax","level":1,"ability":"Run Away","moves":["splash"]},{"species":"Mew","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_beastboost: [{ p1: [{"species":"Mew","level":50,"ability":"Beast Boost","moves":["tackle"]}], p2: [{"species":"Snorlax","level":1,"ability":"Run Away","moves":["splash"]},{"species":"Mew","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_soulheart: [{ p1: [{"species":"Mew","level":50,"ability":"Soul-Heart","moves":["tackle"]}], p2: [{"species":"Snorlax","level":1,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_armortail: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["quickattack","tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Armor Tail","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_dazzling: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["quickattack","tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Dazzling","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_queenlymajesty: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["quickattack","tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Queenly Majesty","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_galewings: [{ p1: [{"species":"Snorlax","level":50,"ability":"Gale Wings","moves":["aerialace","splash"]}], p2: [{"species":"Mew","level":50,"ability":"Run Away","moves":["splash","tackle"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [23, 15] },
    { choices: [["p1", "move 2"],["p2", "move 2"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [23, 15] },
  ]],
  m1g3_gorillatactics: [{ p1: [{"species":"Snorlax","level":50,"ability":"Gorilla Tactics","moves":["tackle"]}], p2: [{"species":"Mew","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_gorillatactics_base: [{ p1: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["tackle"]}], p2: [{"species":"Mew","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_noguard_inferno: [{ p1: [{"species":"Snorlax","level":50,"ability":"No Guard","moves":["inferno"]}], p2: [{"species":"Mew","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [23, 15, 99] },
  ]],
  m1g3_noguard_hypnosis: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["hypnosis"]}], p2: [{"species":"Snorlax","level":50,"ability":"No Guard","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0] },
  ]],
  m1g3_prankster_twave: [{ p1: [{"species":"Snorlax","level":50,"ability":"Prankster","moves":["thunderwave"]}], p2: [{"species":"Mew","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 3] },
  ]],
  m1g3_prankster_dark: [{ p1: [{"species":"Snorlax","level":50,"ability":"Prankster","moves":["thunderwave"]}], p2: [{"species":"Umbreon","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
  ]],
  m1g3_quickdraw_2: [{ p1: [{"species":"Snorlax","level":50,"ability":"Quick Draw","moves":["tackle"]}], p2: [{"species":"Mew","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [2, 0, 23, 15] },
  ]],
  m1g3_quickdraw_3: [{ p1: [{"species":"Snorlax","level":50,"ability":"Quick Draw","moves":["tackle"]}], p2: [{"species":"Mew","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [3, 0, 23, 15] },
  ]],
  m1g3_stall: [{ p1: [{"species":"Mew","level":50,"ability":"Stall","moves":["tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["tackle"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15, 0, 23, 15] },
  ]],
  m1g3_tangledfeet_29: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["confuseray","hypnosis"]}], p2: [{"species":"Snorlax","level":50,"ability":"Tangled Feet","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 0, 99] },
    { choices: [["p1", "move 2"],["p2", "move 1"]], queue: [29, 0] },
  ]],
  m1g3_tangledfeet_30: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["confuseray","hypnosis"]}], p2: [{"species":"Snorlax","level":50,"ability":"Tangled Feet","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 0, 99] },
    { choices: [["p1", "move 2"],["p2", "move 1"]], queue: [30] },
  ]],
  m1g3_triage: [{ p1: [{"species":"Snorlax","level":50,"ability":"Triage","moves":["gigadrain"]}], p2: [{"species":"Mew","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_wonderskin_49: [{ p1: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["thunderwave"]}], p2: [{"species":"Mew","level":50,"ability":"Wonder Skin","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [49] },
  ]],
  m1g3_wonderskin_50: [{ p1: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["thunderwave"]}], p2: [{"species":"Mew","level":50,"ability":"Wonder Skin","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [50] },
  ]],
  m1g3_airlock_sand: [{ p1: [{"species":"Snorlax","level":50,"ability":"Air Lock","moves":["splash"]},{"species":"Mew","level":50,"ability":"Run Away","moves":["splash"]}], p2: [{"species":"Snorlax","level":50,"ability":"Sand Stream","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0] },
    { choices: [["p1", "switch 2"],["p2", "move 1"]], queue: [0, 0, 0, 0] },
  ]],
  m1g3_cloudnine_sand: [{ p1: [{"species":"Snorlax","level":50,"ability":"Cloud Nine","moves":["splash"]},{"species":"Mew","level":50,"ability":"Run Away","moves":["splash"]}], p2: [{"species":"Snorlax","level":50,"ability":"Sand Stream","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0] },
    { choices: [["p1", "switch 2"],["p2", "move 1"]], queue: [0, 0, 0, 0] },
  ]],
  m1g3_bigpecks: [{ p1: [{"species":"Mew","level":50,"ability":"Big Pecks","moves":["splash"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["tailwhip","growl"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 1"],["p2", "move 2"]], queue: [0] },
  ]],
  m1g3_hypercutter: [{ p1: [{"species":"Mew","level":50,"ability":"Hyper Cutter","moves":["splash"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["growl"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0] },
  ]],
  m1g3_clearbody: [{ p1: [{"species":"Mew","level":50,"ability":"Clear Body","moves":["splash","closecombat"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["growl","splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"],["p2", "move 2"]], queue: [0, 23, 15, 0] },
  ]],
  m1g3_whitesmoke: [{ p1: [{"species":"Mew","level":50,"ability":"White Smoke","moves":["splash"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["growl"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0] },
  ]],
  m1g3_fullmetalbody: [{ p1: [{"species":"Mew","level":50,"ability":"Full Metal Body","moves":["splash"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["growl"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0] },
  ]],
  m1g3_keeneye_evasion: [{ p1: [{"species":"Mew","level":50,"ability":"Keen Eye","moves":["tackle","splash"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["doubleteam","splash"]}] }, [
    { choices: [["p1", "move 2"],["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"],["p2", "move 2"]], queue: [80, 23, 15] },
  ]],
  m1g3_keeneye_evasion_base: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["tackle","splash"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["doubleteam","splash"]}] }, [
    { choices: [["p1", "move 2"],["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"],["p2", "move 2"]], queue: [80] },
  ]],
  m1g3_keeneye_sandattack: [{ p1: [{"species":"Mew","level":50,"ability":"Keen Eye","moves":["splash"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["sandattack"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0] },
  ]],
  m1g3_mindseye_tackle: [{ p1: [{"species":"Mew","level":50,"ability":"Mind's Eye","moves":["tackle"]}], p2: [{"species":"Gengar","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_scrappy_tackle: [{ p1: [{"species":"Mew","level":50,"ability":"Scrappy","moves":["tackle"]}], p2: [{"species":"Gengar","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_scrappy_base: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["tackle"]}], p2: [{"species":"Gengar","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
  ]],
  m1g3_mindseye_intimidate: [{ p1: [{"species":"Mew","level":50,"ability":"Mind's Eye","moves":["splash"]}], p2: [{"species":"Snorlax","level":50,"ability":"Intimidate","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
  ]],
  m1g3_download_snorlax: [{ p1: [{"species":"Mew","level":50,"ability":"Download","moves":["splash"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
  ]],
  m1g3_download_cloyster: [{ p1: [{"species":"Mew","level":50,"ability":"Download","moves":["splash"]}], p2: [{"species":"Cloyster","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
  ]],
  m1g3_contrary_swords: [{ p1: [{"species":"Mew","level":50,"ability":"Contrary","moves":["swordsdance","tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_contrary_base: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["swordsdance","tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_contrary_intimidate: [{ p1: [{"species":"Mew","level":50,"ability":"Contrary","moves":["splash"]}], p2: [{"species":"Snorlax","level":50,"ability":"Intimidate","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
  ]],
  m1g3_simple_swords: [{ p1: [{"species":"Mew","level":50,"ability":"Simple","moves":["swordsdance","tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_defiant_growl: [{ p1: [{"species":"Mew","level":50,"ability":"Defiant","moves":["splash"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["growl"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0] },
  ]],
  m1g3_competitive_growl: [{ p1: [{"species":"Mew","level":50,"ability":"Competitive","moves":["splash"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["growl"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0] },
  ]],
  m1g3_defiant_intimidate: [{ p1: [{"species":"Mew","level":50,"ability":"Defiant","moves":["splash"]}], p2: [{"species":"Snorlax","level":50,"ability":"Intimidate","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
  ]],
  m1g3_defiant_selfdrop: [{ p1: [{"species":"Mew","level":50,"ability":"Defiant","moves":["closecombat"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15, 0] },
  ]],
  m1g3_guarddog_intimidate: [{ p1: [{"species":"Mew","level":50,"ability":"Guard Dog","moves":["splash"]}], p2: [{"species":"Snorlax","level":50,"ability":"Intimidate","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
  ]],
  m1g3_mirrorarmor_growl: [{ p1: [{"species":"Mew","level":50,"ability":"Mirror Armor","moves":["splash"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["growl"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0] },
  ]],
  m1g3_opportunist_swords: [{ p1: [{"species":"Mew","level":50,"ability":"Opportunist","moves":["splash"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["swordsdance"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
  ]],
  m1g3_unaware_attacker: [{ p1: [{"species":"Mew","level":50,"ability":"Unaware","moves":["swordsdance","tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Unaware","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_unaware_attacker_base: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["swordsdance","tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Unaware","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_unaware_defender: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["splash","tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Unaware","moves":["irondefense","splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"],["p2", "move 2"]], queue: [0, 23, 15] },
  ]],
  m1g3_unaware_defender_base: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["splash","tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["irondefense","splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"],["p2", "move 2"]], queue: [0, 23, 15] },
  ]],
  m1g3_unaware_attacker: [{ p1: [{"species":"Mew","level":50,"ability":"Unaware","moves":["splash","tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["irondefense","splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"],["p2", "move 2"]], queue: [0, 23, 15] },
  ]],
  m1g3_unaware_attacker_base: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["splash","tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["irondefense","splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"],["p2", "move 2"]], queue: [0, 23, 15] },
  ]],
  m1g3_unaware_defender: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["swordsdance","tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Unaware","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_unaware_defender_base: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["swordsdance","tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_poisontouch_pads_def: [{ p1: [{"species":"Mew","level":50,"ability":"Poison Touch","moves":["tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","item":"Protective Pads","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_poisontouch_pads_att: [{ p1: [{"species":"Mew","level":50,"ability":"Poison Touch","item":"Protective Pads","moves":["tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15, 0] },
  ]],
  m1g3_soulheart_two: [{ p1: [{"species":"Mew","level":50,"ability":"Soul-Heart","moves":["tackle"]}], p2: [{"species":"Snorlax","level":1,"ability":"Run Away","moves":["splash"]},{"species":"Mew","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_sheerforce_kingsrock: [{ p1: [{"species":"Snorlax","level":50,"ability":"Sheer Force","item":"King's Rock","moves":["bodyslam"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 0, 0, 0, 0, 23, 15, 0, 0, 0, 0, 0, 0] },
  ]],
  m1g3_effspore_goggles: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","item":"Safety Goggles","moves":["tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Effect Spore","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [10, 23, 15] },
  ]],
  m1g3_effspore_overcoat: [{ p1: [{"species":"Mew","level":50,"ability":"Overcoat","moves":["tackle"]}], p2: [{"species":"Snorlax","level":50,"ability":"Effect Spore","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [10, 23, 15] },
  ]],
  m1g3_pecharunt_puppeteer: [{ p1: [{"species":"Pecharunt","level":50,"ability":"Poison Puppeteer","moves":["toxic"]}], p2: [{"species":"Mew","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0] },
  ]],
  m1g3_pecharunt_lum: [{ p1: [{"species":"Pecharunt","level":50,"ability":"Poison Puppeteer","moves":["toxic"]}], p2: [{"species":"Mew","level":50,"ability":"Run Away","item":"Lum Berry","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0] },
  ]],
  m1g3_klutz_leftovers: [{ p1: [{"species":"Snorlax","level":50,"ability":"Klutz","item":"Leftovers","moves":["splash"]}], p2: [{"species":"Mew","level":50,"ability":"Run Away","moves":["tackle"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_klutz_leftovers_base: [{ p1: [{"species":"Snorlax","level":50,"ability":"Run Away","item":"Leftovers","moves":["splash"]}], p2: [{"species":"Mew","level":50,"ability":"Run Away","moves":["tackle"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_overcoat_sand: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["sandstorm"]}], p2: [{"species":"Snorlax","level":50,"ability":"Overcoat","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
  ]],
  m1g3_soulheart_single: [{ p1: [{"species":"Mew","level":50,"ability":"Soul-Heart","moves":["tackle"]}], p2: [{"species":"Snorlax","level":1,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_klutz_boots: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["splash"]},{"species":"Snorlax","level":50,"ability":"Klutz","item":"Heavy-Duty Boots","moves":["splash"]}], p2: [{"species":"Mew","level":50,"ability":"Run Away","moves":["stealthrock","splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 0, 0, 0, 0, 0, 0, 0, 0] },
    { choices: [["p1", "switch 2"],["p2", "move 2"]], queue: [0, 0, 0] },
  ]],
  m1g3_klutz_boots_base: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["splash"]},{"species":"Snorlax","level":50,"ability":"Run Away","item":"Heavy-Duty Boots","moves":["splash"]}], p2: [{"species":"Mew","level":50,"ability":"Run Away","moves":["stealthrock","splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 0, 0, 0, 0, 0, 0, 0, 0] },
    { choices: [["p1", "switch 2"],["p2", "move 2"]], queue: [0, 0, 0] },
  ]],
  m1g3_innardsout_ko: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["tackle"]}], p2: [{"species":"Snorlax","level":1,"ability":"Innards Out","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_innardsout_multi: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["doublekick"]}], p2: [{"species":"Snorlax","level":1,"ability":"Innards Out","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  m1g3_berserk_sitrus: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["closecombat"]}], p2: [{"species":"Snorlax","level":50,"ability":"Berserk","item":"Sitrus Berry","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 0, 0] },
  ]],
  m1g3_quickdraw_both_2: [{ p1: [{"species":"Snorlax","level":50,"ability":"Quick Draw","moves":["tackle"]}], p2: [{"species":"Mew","level":50,"ability":"Quick Draw","moves":["tackle"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [2, 2, 0, 23, 15, 0, 23, 15] },
  ]],
  m1g3_quickdraw_both_fail: [{ p1: [{"species":"Snorlax","level":50,"ability":"Quick Draw","moves":["tackle"]}], p2: [{"species":"Mew","level":50,"ability":"Quick Draw","moves":["tackle"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [9, 9, 0, 23, 15, 0, 23, 15] },
  ]],
  // ================= M1g3 x M1l-b/M1l-d/M1k: interacciones (dorados Showdown 0.11.11) =================
  // Sturdy vs OHKO: Fissure de Mew contra Snorlax Sturdy -> inmune sin tirada (p2 235, sin RNG).
  m1g3_sturdy_ohko: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["fissure"]}], p2: [{"species":"Snorlax","level":50,"ability":"Sturdy","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
  ]],
  // Sturdy vs Sheer Cold (usuario no Hielo): Sturdy bloquea antes de precision (sin RNG).
  m1g3_sturdy_ohko_sheercold: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["sheercold"]}], p2: [{"species":"Snorlax","level":50,"ability":"Sturdy","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
  ]],
  // Banda Focus vs OHKO: Fissure acierta (raw 0), Banda Focus sobrevive con 1 PS y se consume.
  m1g3_sash_ohko: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["fissure"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","item":"Focus Sash","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0] },
  ]],
  // Damp vs Explosion: cancela el movimiento (Mew no cae, Snorlax 235, sin RNG).
  m1g3_damp_explosion: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["explosion"]}], p2: [{"species":"Snorlax","level":50,"ability":"Damp","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
  ]],
  // Damp vs Explosion propia: el portador de Damp usando Explosion tambien se cancela.
  m1g3_damp_self_explosion: [{ p1: [{"species":"Snorlax","level":50,"ability":"Damp","moves":["explosion"]}], p2: [{"species":"Mew","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
  ]],
  // Damp vs Misty Explosion.
  m1g3_damp_mistyexplosion: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["mistyexplosion"]}], p2: [{"species":"Snorlax","level":50,"ability":"Damp","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
  ]],
  // Damp cancela Explosion (fallo) -> Stomping Tantrum siguiente dobla (Snorlax 155).
  m1g3_damp_then_tantrum: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["explosion","stompingtantrum"]}], p2: [{"species":"Snorlax","level":50,"ability":"Damp","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // Innards Out vs OHKO: Fissure de Mew L100 a Snorlax L1 Innards Out; el dano (16) rebota a Mew (159).
  m1g3_innards_ohko: [{ p1: [{"species":"Mew","level":100,"ability":"Run Away","moves":["fissure"]}], p2: [{"species":"Snorlax","level":1,"ability":"Innards Out","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0] },
  ]],
  // Good as Gold vs Taunt: inmune; T2 Swords Dance sube Atk +2.
  m1g3_gag_taunt: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["taunt","splash"]}], p2: [{"species":"Snorlax","level":50,"ability":"Good as Gold","moves":["splash","swordsdance"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"],["p2", "move 2"]], queue: [] },
  ]],
  // Good as Gold vs Leech Seed: inmune (sin drenaje residual; Snorlax 235 y Atk +2 en T2).
  m1g3_gag_leechseed: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["leechseed","splash"]}], p2: [{"species":"Snorlax","level":50,"ability":"Good as Gold","moves":["splash","swordsdance"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"],["p2", "move 2"]], queue: [] },
  ]],
  // Good as Gold vs Yawn: inmune y fallido -> Stomping Tantrum siguiente dobla (Snorlax 155).
  m1g3_gag_yawn_tantrum: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["yawn","stompingtantrum"]}], p2: [{"species":"Snorlax","level":50,"ability":"Good as Gold","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // Good as Gold vs Perish Song: solo Mew recibe perishsong; al final del T4 Mew cae y Snorlax queda a 235.
  m1g3_gag_perishsong: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["perishsong","splash"]}], p2: [{"species":"Snorlax","level":50,"ability":"Good as Gold","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"],["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"],["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"],["p2", "move 1"]], queue: [] },
  ]],
  // Good as Gold vs Curse Fantasma: Gengar paga? No: inmune y sin coste de PS (Gengar 135); T2 Snorlax +2 Atk.
  m1g3_gag_curse_ghost: [{ p1: [{"species":"Gengar","level":50,"ability":"Run Away","moves":["curse","splash"]}], p2: [{"species":"Snorlax","level":50,"ability":"Good as Gold","moves":["splash","swordsdance"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"],["p2", "move 2"]], queue: [] },
  ]],
  // Leaf Guard + sol vs Yawn: bloquea el volatil y el movimiento falla -> Stomping Tantrum dobla (Snorlax 165).
  m1g3_yawn_leafguard_sun: [{ p1: [{"species":"Torkoal","level":50,"ability":"Drought","moves":["yawn","stompingtantrum"]}], p2: [{"species":"Snorlax","level":50,"ability":"Leaf Guard","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // Flower Veil (tipo Planta) vs Yawn: bloquea el volatil y el movimiento falla -> Stomping Tantrum dobla (Meganium 124).
  m1g3_yawn_flowerveil: [{ p1: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["yawn","stompingtantrum"]}], p2: [{"species":"Meganium","level":50,"ability":"Flower Veil","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // Synchronize + Baneful Bunker: Tackle de Snorlax Synchronize es envenenado y Synchronize envenena a Mew.
  m1g3_sync_bunker: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["banefulbunker","splash"]}], p2: [{"species":"Snorlax","level":50,"ability":"Synchronize","moves":["tackle","splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"],["p2", "move 2"]], queue: [] },
  ]],
  // Synchronize + Burning Bulwark: idem con quemadura.
  m1g3_sync_bulwark: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["burningbulwark","splash"]}], p2: [{"species":"Snorlax","level":50,"ability":"Synchronize","moves":["tackle","splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"],["p2", "move 2"]], queue: [] },
  ]],
  // Poison Puppeteer + Toxic: Pecharunt envenena (tox) y confunde; residual de confusion (raw 0: 2 turnos, se golpea).
  m1g3_puppeteer_toxic: [{ p1: [{"species":"Pecharunt","level":50,"ability":"Poison Puppeteer","moves":["toxic","splash"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 0, 0] },
    { choices: [["p1", "move 2"],["p2", "move 1"]], queue: [] },
  ]],
  // Corrosion + Toxic contra Acero (Registeel): tox 146 tras residual T1.
  m1g3_corrosion_toxic_steel: [{ p1: [{"species":"Mew","level":50,"ability":"Corrosion","moves":["toxic"]}], p2: [{"species":"Registeel","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0] },
  ]],
  // Corrosion + Toxic contra Veneno (Gengar): tox 127 tras residual T1.
  m1g3_corrosion_toxic_poison: [{ p1: [{"species":"Mew","level":50,"ability":"Corrosion","moves":["toxic"]}], p2: [{"species":"Gengar","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0] },
  ]],
  // Poison Heal + tox: cura 1/8 (235/8=29) en vez de danar; T1 100->129, T2 129->158 (el contador de tox sube pero cura fijo).
  m1g3_poisonheal_toxic: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["toxic","splash"]}], p2: [{"species":"Snorlax","level":50,"ability":"Poison Heal","moves":["splash"]}] }, [
    { hp: { p2: 100 }, choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"],["p2", "move 1"]], queue: [] },
  ]],
  // Synchronize + Static: Tackle de Snorlax Synchronize y Mew Static -> ambos paralisis (Mew 150, Snorlax 235).
  m1g3_sync_static: [{ p1: [{"species":"Mew","level":50,"ability":"Static","moves":["splash"]}], p2: [{"species":"Snorlax","level":50,"ability":"Synchronize","moves":["tackle"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15, 0] },
  ]],
  // Liquid Ooze + drenaje contra sustituto: Giga Drain critico al sub de Snorlax Liquid Ooze dana a Mew (175->151).
  m1g3_liquidooze_sub: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["splash","gigadrain"]}], p2: [{"species":"Snorlax","level":50,"ability":"Liquid Ooze","moves":["substitute","splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"],["p2", "move 2"]], queue: [0, 0, 0] },
  ]],
  // Klutz + Fling: falla sin RNG, sin dano y conserva el objeto (ambos a PS lleno).
  m1g3_klutz_fling: [{ p1: [{"species":"Mew","level":50,"ability":"Klutz","item":"Leftovers","moves":["fling"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
  ]],
  // Klutz + Natural Gift: falla sin RNG y conserva el objeto.
  m1g3_klutz_naturalgift: [{ p1: [{"species":"Mew","level":50,"ability":"Klutz","item":"Salac Berry","moves":["naturalgift"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
  ]],
  // Sheer Force + Fling (Flame Orb): el secundario se anade en onPrepareHit (despues de onModifyMove) ->
  // quema a Mew (117) y el dano no lleva x1.3 de Sheer Force (mismo golpe que sin Sheer Force).
  m1g3_sheerforce_fling_flameorb: [{ p1: [{"species":"Snorlax","level":50,"ability":"Sheer Force","item":"Flame Orb","moves":["fling"]}], p2: [{"species":"Mew","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 0, 0, 0] },
  ]],
  // Liquid Ooze + Leech Seed: el sembrador recibe el dano del drenaje en vez de curarse (a PS lleno: Mew 146).
  m1g3_leechseed_liquidooze: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["leechseed","splash"]}], p2: [{"species":"Snorlax","level":50,"ability":"Liquid Ooze","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0] },
  ]],
  // Liquid Ooze + Leech Seed con Big Root: el dano es el heal base (29), Big Root no lo aumenta (Mew 100->71).
  m1g3_leechseed_liquidooze_bigroot: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","item":"Big Root","moves":["leechseed","splash"]}], p2: [{"species":"Snorlax","level":50,"ability":"Liquid Ooze","moves":["splash"]}] }, [
    { hp: { p1: 100 }, choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0] },
  ]],
  // Liquid Ooze + drenaje con Big Root: Giga Drain no critico (dano 27 -> heal base 14) dana 14 a Mew (100->86).
  m1g3_drain_bigroot_ooze: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","item":"Big Root","moves":["gigadrain"]}], p2: [{"species":"Snorlax","level":50,"ability":"Liquid Ooze","moves":["splash"]}] }, [
    { hp: { p1: 100 }, choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // ---- M1g3 x M1l-f (tercera fusion): Strength Sap/Liquid Ooze/Big Root, Lash Out+ApplyBoosts, Sheer Force,
  // Klutz/Unnerve con robos de objeto, Synchronize vs Curse/Leech Seed, Overcoat vs Sappy Seed, Good as Gold vs
  // estados M1l-f y Core Enforcer/Gastro Acid suprimiendo habilidades L2 (EffAbility).
  // Strength Sap vs Liquid Ooze: Mew 175 -> 45 (dano = Atk de Snorlax 130) y Atk -1.
  m1g3_m1lf_ssap_ooze: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["strengthsap"]}], p2: [{"species":"Snorlax","level":50,"ability":"Liquid Ooze","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0] },
  ]],
  // Strength Sap + Big Root a PS 10: cura 169 (5324/4096 de 130) -> 175 (tope 175); sin Big Root 140.
  m1g3_m1lf_ssap_bigroot: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","item":"Big Root","moves":["strengthsap"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { hp: { p1: 10 }, choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0] },
  ]],
  // Strength Sap vs Clear Amulet con Mew a 100: Atk no baja pero cura 130 -> 175 y el movimiento tiene exito.
  m1g3_m1lf_ssap_clearamulet: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["strengthsap"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","item":"Clear Amulet","moves":["splash"]}] }, [
    { hp: { p1: 100 }, choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0] },
  ]],
  // Strength Sap vs Mirror Armor con Mew a 100: Atk -1 a Mew, Snorlax 0, cura 130 -> 175.
  m1g3_m1lf_ssap_mirrorarmor: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["strengthsap"]}], p2: [{"species":"Snorlax","level":50,"ability":"Mirror Armor","moves":["splash"]}] }, [
    { hp: { p1: 100 }, choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0] },
  ]],
  // Lash Out + Growl con Contrary: Growl sube Atk +1 y Lash Out NO dobla (Mew 175->83).
  m1g3_m1lf_lash_contrary: [{ p1: [{"species":"Snorlax","level":50,"ability":"Contrary","moves":["lashout","splash"]}], p2: [{"species":"Mew","level":50,"ability":"Run Away","moves":["growl","splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 0, 23, 15] },
  ]],
  // Lash Out + Growl con Clear Body: Growl bloqueado, Lash Out no dobla (Mew 175->113).
  m1g3_m1lf_lash_clearbody: [{ p1: [{"species":"Snorlax","level":50,"ability":"Clear Body","moves":["lashout","splash"]}], p2: [{"species":"Mew","level":50,"ability":"Run Away","moves":["growl","splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 0, 23, 15] },
  ]],
  // Lash Out + Growl con Defiant: Atk -1 +2 = +1, Lash Out dobla y debilita a Mew (KO).
  m1g3_m1lf_lash_defiant: [{ p1: [{"species":"Snorlax","level":50,"ability":"Defiant","moves":["lashout","splash"]}], p2: [{"species":"Mew","level":50,"ability":"Run Away","moves":["growl","splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 0, 23, 15] },
  ]],
  // Lash Out + Growl con Simple: Atk -2, Lash Out dobla (Mew 175->113).
  m1g3_m1lf_lash_simple: [{ p1: [{"species":"Snorlax","level":50,"ability":"Simple","moves":["lashout","splash"]}], p2: [{"species":"Mew","level":50,"ability":"Run Away","moves":["growl","splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 0, 23, 15] },
  ]],
  // Lash Out + Growl con Mirror Armor: Growl se refleja (Mew Atk -1), Lash Out no dobla (Mew 175->113).
  m1g3_m1lf_lash_mirrorarmor: [{ p1: [{"species":"Snorlax","level":50,"ability":"Mirror Armor","moves":["lashout","splash"]}], p2: [{"species":"Mew","level":50,"ability":"Run Away","moves":["growl","splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 0, 23, 15] },
  ]],
  // Sheer Force + Thief: sin secundarios, no hay boost x1.3 (Snorlax 235->202) y roba Restos.
  m1g3_m1lf_sheerforce_thief: [{ p1: [{"species":"Mew","level":50,"ability":"Sheer Force","moves":["thief"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","item":"Leftovers","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // Sheer Force + Sappy Seed: no potencia (54) y siembra (residual 29 -> Snorlax 152).
  m1g3_m1lf_sheerforce_sappyseed: [{ p1: [{"species":"Mew","level":50,"ability":"Sheer Force","moves":["sappyseed"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // Sheer Force + Trick: intercambia objetos (Mew Restos <-> Snorlax Cinta Elegida).
  m1g3_m1lf_sheerforce_trick: [{ p1: [{"species":"Mew","level":50,"ability":"Sheer Force","item":"Leftovers","moves":["trick"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","item":"Choice Band","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0] },
  ]],
  // Knock Off vs Klutz: el objeto (Restos) existe para Knock Off -> x1.5 (Snorlax 235->183) y se quita.
  m1g3_m1lf_klutz_knockoff: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["knockoff"]}], p2: [{"species":"Snorlax","level":50,"ability":"Klutz","item":"Leftovers","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // Trick con usuario Klutz: intercambia Restos por Cinta Elegida igualmente.
  m1g3_m1lf_klutz_trick: [{ p1: [{"species":"Mew","level":50,"ability":"Klutz","item":"Leftovers","moves":["trick"]}], p2: [{"species":"Snorlax","level":50,"ability":"Run Away","item":"Choice Band","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0] },
  ]],
  // Pluck vs objetivo Unnerve con Baya Zidra: la roba y la come igualmente (Mew 100->143, Snorlax 202).
  m1g3_m1lf_unnerve_pluck: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["pluck"]}], p2: [{"species":"Snorlax","level":50,"ability":"Unnerve","item":"Sitrus Berry","moves":["splash"]}] }, [
    { hp: { p1: 100 }, choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // Bug Bite vs objetivo Klutz con Baya Zidra: la roba y la come (Mew 100->143, Snorlax 202).
  m1g3_m1lf_klutz_bugbite: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["bugbite"]}], p2: [{"species":"Snorlax","level":50,"ability":"Klutz","item":"Sitrus Berry","moves":["splash"]}] }, [
    { hp: { p1: 100 }, choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // Sappy Seed vs Klutz: siembra igual (54 + residual 29 -> Snorlax 152).
  m1g3_m1lf_klutz_sappyseed: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["sappyseed"]}], p2: [{"species":"Snorlax","level":50,"ability":"Klutz","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // Synchronize vs Curse Fantasma: no hay estado que reflejar; Dragapult 82/163 y Snorlax maldito (177).
  m1g3_m1lf_sync_curse: [{ p1: [{"species":"Dragapult","level":50,"ability":"Run Away","moves":["curse","splash"]}], p2: [{"species":"Snorlax","level":50,"ability":"Synchronize","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
  ]],
  // Synchronize vs Leech Seed: sin estado reflejado; Snorlax sembrado (235-29=206).
  m1g3_m1lf_sync_leechseed: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["leechseed","splash"]}], p2: [{"species":"Snorlax","level":50,"ability":"Synchronize","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0] },
  ]],
  // Sappy Seed vs Overcoat: Overcoat no bloquea Sappy Seed (no es polvo): Snorlax 152 y sembrado.
  m1g3_m1lf_overcoat_sappyseed: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["sappyseed"]}], p2: [{"species":"Snorlax","level":50,"ability":"Overcoat","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // Good as Gold vs Strength Sap: inmune antes de precision (sin RNG), Mew 100 y Snorlax Atk 0.
  m1g3_m1lf_gag_ssap: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["strengthsap"]}], p2: [{"species":"Snorlax","level":50,"ability":"Good as Gold","moves":["splash"]}] }, [
    { hp: { p1: 100 }, choices: [["p1", "move 1"],["p2", "move 1"]], queue: [] },
  ]],
  // Core Enforcer vs Good as Gold (Snorlax ya actuo): T1 gastroacid (225), T2 Growl de Shuckle si baja Atk -1.
  m1g3_m1lf_core_gag: [{ p1: [{"species":"Shuckle","level":50,"ability":"Sturdy","moves":["coreenforcer","growl"]}], p2: [{"species":"Snorlax","level":50,"ability":"Good as Gold","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"],["p2", "move 1"]], queue: [0] },
  ]],
  // Core Enforcer vs Contrary: tras gastroacid Growl baja Atk -1 (Contrary suprimido).
  m1g3_m1lf_core_contrary: [{ p1: [{"species":"Shuckle","level":50,"ability":"Sturdy","moves":["coreenforcer","growl"]}], p2: [{"species":"Snorlax","level":50,"ability":"Contrary","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"],["p2", "move 1"]], queue: [0] },
  ]],
  // Gastro Acid vs Sturdy: T1 gastroacid, T2 Fissure acierta (raw 0) y debilita a Snorlax (sin Sturdy).
  m1g3_m1lf_gastro_sturdy: [{ p1: [{"species":"Mew","level":50,"ability":"Run Away","moves":["gastroacid","fissure"]}], p2: [{"species":"Snorlax","level":50,"ability":"Sturdy","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0] },
    { choices: [["p1", "move 2"],["p2", "move 1"]], queue: [0] },
  ]],
  // Core Enforcer vs Damp: T1 gastroacid (225), T2 Explosion de Shuckle funciona (crit 60 -> Snorlax 165; gana p2).
  m1g3_m1lf_core_damp: [{ p1: [{"species":"Shuckle","level":50,"ability":"Sturdy","moves":["coreenforcer","explosion"]}], p2: [{"species":"Snorlax","level":50,"ability":"Damp","moves":["splash"]}] }, [
    { choices: [["p1", "move 1"],["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 2"],["p2", "move 1"]], queue: [0, 0, 0] },
  ]],
  // ---------------- M1l-e x M1l-d: Sucker/Upper/Focus Punch/Mat Block/pivotes contra BP0/OHKO/Explosion/Stockpile ------
  // Sucker Punch acierta contra Explosion (dañino, prioridad 0) antes de que explote: Snorlax 235 -> 197 y luego
  // Explosion deja Mew a 22; Snorlax cae por selfdestruct y gana p1.
  m1le_sucker_vs_explosion: [{
    p1: [m1j("Mew", ["suckerpunch", "splash"])],
    p2: [m1j("Snorlax", ["explosion", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0, 23, 15] },
  ]],
  // Sucker Punch contra OHKO (Fissure, dañino): acierta (Snorlax 197) y Fissure falla por precision (99).
  m1le_sucker_vs_ohko: [{
    p1: [m1j("Mew", ["suckerpunch", "splash"])],
    p2: [m1j("Snorlax", ["fissure", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 99] },
  ]],
  // Upper Hand contra Explosion (prioridad 0): falla noeffect; Explosion deja Mew a 22 y Snorlax cae.
  m1le_upperhand_vs_explosion: [{
    p1: [m1j("Mew", ["upperhand", "splash"])],
    p2: [m1j("Snorlax", ["explosion", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // Sucker Punch contra Final Gambit (dañino): acierta (197); Final Gambit hace 197 a Mew (Banda Focus -> 1) y Snorlax cae.
  m1le_sucker_vs_finalgambit: [{
    p1: [m1h("Mew", "Focus Sash", ["suckerpunch", "splash"])],
    p2: [m1j("Snorlax", ["finalgambit", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0] },
  ]],
  // Focus Punch vs Explosion (con banca): Explosion golpea (Mew 22), Snorlax cae y Mew pierde el foco (cant Focus
  // Punch, sin PP); no es [notarget] porque beforeMoveCallback va antes.
  m1le_fp_vs_explosion: [{
    p1: [m1h("Mew", "Focus Sash", ["focuspunch", "splash"])],
    p2: [m1j("Snorlax", ["explosion", "splash"]), m1j("Blastoise", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
  ]],
  // Focus Punch vs Explosion de Fantasma (Gengar inmune): no pierde foco; sin objetivo vivo el Focus Punch falla
  // [notarget] (fallido).
  m1le_fp_vs_explosion_ghost: [{
    p1: [m1j("Gengar", ["focuspunch", "splash"])],
    p2: [m1j("Snorlax", ["explosion", "splash"]), m1j("Blastoise", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
  ]],
  // Focus Punch vs Super Fang (daño fijo): Super Fang (acc 0) deja Mew 88 y rompe el foco (cant Focus Punch).
  m1le_fp_vs_superfang: [{
    p1: [m1j("Mew", ["focuspunch", "splash"])],
    p2: [m1j("Snorlax", ["superfang", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0] },
  ]],
  // Mat Block vs Explosion: bloquea el daño (activate Mat Block), pero selfdestruct "always" debilita a Snorlax
  // igualmente (Mew 175; gana p1).
  m1le_matblock_vs_explosion: [{
    p1: [m1j("Mew", ["matblock", "splash"])],
    p2: [m1j("Snorlax", ["explosion", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
  ]],
  // Mat Block vs OHKO (Fissure): bloqueado antes de precision (sin RNG; Mew 175, Snorlax 235).
  m1le_matblock_vs_ohko: [{
    p1: [m1j("Mew", ["matblock", "splash"])],
    p2: [m1j("Snorlax", ["fissure", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
  ]],
  // Mat Block vs Final Gambit (selfdestruct "ifHit"): al bloquearse no es "hit", Snorlax NO cae (235).
  m1le_matblock_vs_finalgambit: [{
    p1: [m1j("Mew", ["matblock", "splash"])],
    p2: [m1j("Snorlax", ["finalgambit", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
  ]],
  // Focus Punch vs Mat Block: bloqueado (NOT_FAIL), sin perder foco y gastando PP.
  m1le_fp_vs_matblock: [{
    p1: [m1j("Mew", ["focuspunch", "splash"])],
    p2: [m1j("Snorlax", ["matblock", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
  ]],
  // Baton Pass + Stockpile: Stockpile es noCopy en Showdown; Pikachu hereda los boosts +1 Def/+1 SpD pero no
  // stockpile, asi que Spit Up falla noeffect.
  m1le_batonpass_stockpile: [{
    p1: [m1j("Mew", ["stockpile", "batonpass"]), m1j("Pikachu", ["spitup", "splash"])],
    p2: [m1j("Snorlax", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 2"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "switch 2"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
  ]],
  // Objeto Metronome vs bloqueo por Mat Block (NOT_FAIL): T1 Tackle 25 (Mew 150), T2 Tackle 30 (boost 4915, Mew
  // 145), T3 Mat Block bloquea (lastTurnMoveSucceeded=false -> contador a 0), T4 Tackle 25 otra vez (Mew 120).
  m1le_metronome_item_vs_matblock: [{
    p1: [m1h("Snorlax", "Metronome", ["tackle", "splash"])],
    p2: [m1j("Mew", ["splash"]), m1j("Mew", ["matblock", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"], ["p2", "switch 2"]], queue: [0, 23, 15] },
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [] },
    { choices: [["p1", "move 1"], ["p2", "move 2"]], queue: [0, 23, 15] },
  ]],
  // Sucker Punch contra Counter (prioridad -5, dañino con flags.protect): acierta (Snorlax 197); Counter devuelve
  // 2x38=76 (Mew 99).
  m1le_sucker_vs_counter: [{
    p1: [m1j("Mew", ["suckerpunch", "splash"])],
    p2: [m1j("Snorlax", ["counter", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0] },
  ]],
  // Upper Hand contra Aqua Jet (+1): acierta (Snorlax 165) y flincha (secundario 100%).
  m1le_upperhand_vs_aquajet: [{
    p1: [m1j("Mew", ["upperhand", "splash"])],
    p2: [m1j("Snorlax", ["aquajet", "splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0] },
  ]],
  // Movimiento con ModifyMove (Magnitude) contra objetivo muerto por Explosion: consume Random(100) del onModifyMove
  // (activate Magnitude 4), gasta PP y falla [notarget] (Snorlax 102 con Banda Focus; Snorlax no cae).
  m1le_magnitude_vs_fainted_target: [{
    p1: [m1h("Snorlax", "Focus Sash", ["magnitude", "splash"])],
    p2: [m1j("Mew", ["explosion", "splash"]), m1j("Blastoise", ["splash"])],
  }, [
    { choices: [["p1", "move 1"], ["p2", "move 1"]], queue: [0, 23, 15, 0] },
  ]],

  // ================================================================ M1g3 x M1m: habilidades L2 en la ruta multi-ranura
  // Rock Slide (spread) con Sheer Force + Life Orb: +1.3 Sheer Force, sin flinch y sin retroceso de Vidafera.
  m1g3_m1m_spread_sheerforce: [{
    p1: [{ level: 50, species: "Mew", ability: "Sheer Force", item: "Life Orb", moves: ["rockslide", "splash"] }, { level: 50, species: "Snorlax", ability: "Run Away", moves: ["splash"] }],
    p2: [{ level: 50, species: "Snorlax", ability: "Run Away", moves: ["splash"] }, { level: 50, species: "Blastoise", ability: "Run Away", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1, move 1"], ["p2", "move 1, move 1"]], queue: [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0] },
  ], { formatid: "gen9doublescustomgame" }],
  // Breaking Swipe (spread de contacto) contra Rough Skin + Rocky Helmet y Weak Armor en dobles.
  m1g3_m1m_spread_contact: [{
    p1: [{ level: 50, species: "Snorlax", ability: "Run Away", moves: ["breakingswipe", "splash"] }, { level: 50, species: "Mew", ability: "Run Away", moves: ["splash"] }],
    p2: [{ level: 50, species: "Snorlax", ability: "Rough Skin", item: "Rocky Helmet", moves: ["splash"] }, { level: 50, species: "Blastoise", ability: "Weak Armor", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1, move 1"], ["p2", "move 1, move 1"]], queue: [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0] },
  ], { formatid: "gen9doublescustomgame" }],
  // Growl (multi-estado) con Defiant en dobles: -1 Atk + Defiant +2 => +1; el aliado baja -1.
  m1g3_m1m_growl_defiant_gag: [{
    p1: [{ level: 50, species: "Mew", ability: "Run Away", moves: ["growl", "splash"] }, { level: 50, species: "Snorlax", ability: "Run Away", moves: ["splash"] }],
    p2: [{ level: 50, species: "Snorlax", ability: "Defiant", moves: ["splash"] }, { level: 50, species: "Magikarp", ability: "Run Away", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1, move 1"], ["p2", "move 1, move 1"]], queue: [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0] },
  ], { formatid: "gen9doublescustomgame" }],
  // Growl (multi-estado) con Flower Veil (Meganium + Bulbasaur): bloquea la bajada de Atk a ambos.
  m1g3_m1m_growl_flowerveil_gag: [{
    p1: [{ level: 50, species: "Mew", ability: "Run Away", moves: ["growl", "splash"] }, { level: 50, species: "Snorlax", ability: "Run Away", moves: ["splash"] }],
    p2: [{ level: 50, species: "Meganium", ability: "Flower Veil", moves: ["splash"] }, { level: 50, species: "Bulbasaur", ability: "Run Away", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1, move 1"], ["p2", "move 1, move 1"]], queue: [0, 0, 0, 0, 0, 0] },
  ], { formatid: "gen9doublescustomgame" }],
  // Explosion (spread) en dobles contra Damp: BeforeMoveChecksMulti cancela antes de la auto-KO.
  m1g3_m1m_damp_explosion: [{
    p1: [{ level: 50, species: "Mew", ability: "Run Away", moves: ["explosion", "splash"] }, { level: 50, species: "Snorlax", ability: "Run Away", moves: ["splash"] }],
    p2: [{ level: 50, species: "Snorlax", ability: "Damp", moves: ["splash"] }, { level: 50, species: "Blastoise", ability: "Run Away", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1, move 1"], ["p2", "move 1, move 1"]], queue: [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0] },
  ], { formatid: "gen9doublescustomgame" }],
  // Stall en dobles: Mew (Vel 100) con Stall actua despues del Snorlax rival (Vel 30) por FractionalPriority -0.1;
  // con la cola de ceros el Rock Slide del Snorlax le hace flinch y no llega a moverse.
  m1g3_m1m_stall_rockslide: [{
    p1: [{ level: 50, species: "Mew", ability: "Stall", moves: ["rockslide", "splash"] }, { level: 50, species: "Snorlax", ability: "Run Away", moves: ["splash"] }],
    p2: [{ level: 50, species: "Snorlax", ability: "Run Away", moves: ["rockslide", "splash"] }, { level: 50, species: "Blastoise", ability: "Run Away", moves: ["splash"] }],
  }, [
    { choices: [["p1", "move 1, move 1"], ["p2", "move 1, move 1"]], queue: [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0] },
  ], { formatid: "gen9doublescustomgame" }],
};

if (require.main === module) {
  const only = process.argv[2];
  const result = {};
  for (const [name, [teams, turns, opts]] of Object.entries(SCENARIOS)) {
    if (only && name !== only) continue;
    result[name] = runScenario(teams, turns, opts);
  }
  console.log(JSON.stringify(result, null, 1));
}
module.exports = { runScenario, SCENARIOS, TEAMS };
