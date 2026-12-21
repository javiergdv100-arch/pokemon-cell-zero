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

function snapshot(p) {
  if (!p) return null;
  return { hp: p.hp, maxhp: p.maxhp, status: p.status || "", boosts: { ...p.boosts } };
}

// teams: {p1:[...], p2:[...]}; turns: [{choices:[["p1","move 1"],["p2","move 1"]], queue:[...]}]
function runScenario(teams, turns) {
  const b = new Battle({ formatid: "gen9customgame" });
  b.setPlayer("p1", { name: "A", team: pack(teams.p1) });
  b.setPlayer("p2", { name: "B", team: pack(teams.p2) });
  if (b.requestState === "teampreview") { b.choose("p1", "team 1"); b.choose("p2", "team 1"); }
  const out = [];
  for (const turn of turns) {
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
    b.log.length = 0;
    for (const [side, choice] of turn.choices) b.choose(side, choice);
    out.push({
      calls,
      queueLeft: queue,
      p1: snapshot(b.p1.active[0]),
      p2: snapshot(b.p2.active[0]),
      events: b.log.filter((l) => l.startsWith("|") && !l.startsWith("|t:") && l !== "|").map((l) => l.replace(/\|p[12]a: /g, "|")).slice(-14),
    });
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
};

if (require.main === module) {
  const only = process.argv[2];
  const result = {};
  for (const [name, [teams, turns]] of Object.entries(SCENARIOS)) {
    if (only && name !== only) continue;
    result[name] = runScenario(teams, turns);
  }
  console.log(JSON.stringify(result, null, 1));
}
module.exports = { runScenario, SCENARIOS, TEAMS };
