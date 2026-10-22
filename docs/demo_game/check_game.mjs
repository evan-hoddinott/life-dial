#!/usr/bin/env node
// Replays the demo game (firmware/web/demo/script.js) through the rules engine and a model
// of the Dial, and fails on anything wrong. Run after any change to the script:
//   node docs/demo_game/check_game.mjs        (-v prints every event)
//
// Checks: every op is legal (engine.js throws: timing, mana from untapped sources, summoning
// sickness, blockers, targets, hand size, library order), each beat's `expect`, every card's
// colour identity, that the model Dial agrees with the game after every beat, and that no
// opponent can afford to interact with the pop-off.
import { readFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";
import * as script from "../../firmware/web/demo/script.js";
import { Game } from "../../firmware/web/demo/engine.js";

const root = join(dirname(fileURLToPath(import.meta.url)), "../..");
const { cards } = JSON.parse(readFileSync(join(root, "firmware/web/demo/cards.json"), "utf8"));
const verbose = process.argv.includes("-v");
let failures = 0;
const fail = (msg) => { console.log(`  ✗ ${msg}`); ++failures; };

// ---------------------------------------------------------------- the model Dial
// Mirrors what the firmware does with each verb (main.cpp): life edits, two-step
// commander damage (also off life), the black heart (every living opponent), the
// monarch chip (a toggle: tapping it on the holder takes the crown off), batch undo.
class DialModel {
  constructor() { this.players = 0; this.history = []; }
  dead(p) { return this.life[p] <= 0 || this.cmd[p].some((v) => v >= 21); }
  save() { this.history.push(JSON.stringify({ life: this.life, cmd: this.cmd, monarch: this.monarch })); }
  apply([verb, ...a]) {
    switch (verb) {
      case "newGame": this.players = a[0]; this.life = Array(a[0]).fill(a[1]); this.cmd = this.life.map(() => Array(a[0]).fill(0)); this.monarch = -1; this.history = []; break;
      case "whoStarts": case "pass": break;
      case "life": this.save(); this.life[a[0]] += a[1]; break;
      case "cmdr": { const [victim, source, n] = a; this.save(); this.cmd[victim][source] += n; this.life[victim] -= n; break; }
      case "heart": { const [source, n] = a; this.save(); for (let p = 0; p < this.players; ++p) if (p !== source && !this.dead(p)) this.life[p] -= n; break; }
      case "monarch":
        if (this.monarch === a[0]) throw new Error(`MON ${a[0]} would take the crown OFF (the chip toggles)`);
        this.save(); this.monarch = a[0]; break;
      case "undo": Object.assign(this, JSON.parse(this.history.pop())); break;
      default: throw new Error(`unknown Dial verb ${verb}`);
    }
  }
}

// ---------------------------------------------------------------- colour identity
for (const s of script.SEATS) {
  const identity = new Set(cards[s.commander].identity);
  for (const c of new Set([...s.hand, ...s.library]))
    if (!cards[c].identity.every((x) => identity.has(x))) fail(`${c} is outside ${s.commander}'s colour identity`);
  const deck = [s.commander, ...s.hand, ...s.library].filter((c) => !cards[c].type.startsWith("Basic Land"));
  for (const c of new Set(deck)) if (deck.filter((x) => x === c).length > 1) fail(`${s.name} has two ${c} (singleton)`);
}

// Interaction that could stop an artifact-and-creature combo, by Oracle text.
const interacts = (name) => {
  const c = cards[name], t = c.oracle.toLowerCase();
  if (!c.type.includes("Instant") && !/\bflash\b/.test(t)) return false;
  return /counter target (spell|artifact|creature|noncreature|activated|triggered)/.test(t) ||
    /(destroy|exile|return) (target|all|each) (creature|artifact|nonland permanent|permanent)/.test(t);
};
const affordable = (game, seat, name) => {
  const untapped = game.seats[seat].battlefield.filter((p) => !p.tapped && /Land|Sol Ring|Mind Stone|Signet|Talisman/.test(cards[p.name].type + p.name));
  const mana = untapped.reduce((n, p) => n + (p.name === "Sol Ring" ? 2 : 1), 0);
  return mana >= cards[name].cmc;
};

// ---------------------------------------------------------------- replay
const game = new Game(script, cards);
const dial = new DialModel();
const sameLife = (seat, skips) => skips.includes(`life:${seat}`) || dial.life[seat] === game.seats[seat].life ||
  (dial.dead(seat) && game.seats[seat].lost);  // a dead player's exact total doesn't matter
for (const [b, beat] of script.BEATS.entries()) {
  console.log(`${String(b).padStart(2)} ${beat.turn.padEnd(12)} ${beat.caption}`);
  if (beat.popoff === "infinite") {
    for (const s of game.opponents(game.seats[3]))
      for (const c of s.hand) if (interacts(c) && affordable(game, s.i, c)) fail(`${s.name} can answer the pop-off with ${c}`);
  }
  for (const op of beat.do) {
    try {
      if (op[0] === "dial") dial.apply(op.slice(2));
      const events = game.apply(op);
      if (verbose) for (const e of events) console.log("      ", JSON.stringify(e));
    } catch (err) { fail(`${JSON.stringify(op)}: ${err.message}`); }
  }
  // Talrand never draws anything that could stop the pop-off.
  for (const c of game.seats[1].hand) if (interacts(c) && !["Counterspell", "Swan Song", "Cyclonic Rift"].includes(c)) fail(`Talrand holds ${c}`);
  // The Dial and the game agree after every beat.
  if (dial.players) {
    const skips = beat.dialSkips || [];
    for (const s of game.seats) {
      if (!sameLife(s.i, skips)) fail(`Dial says ${s.name} is at ${dial.life[s.i]}, the game says ${s.life}`);
      if (dial.dead(s.i) !== s.lost) fail(`Dial says ${s.name} is ${dial.dead(s.i) ? "dead" : "alive"}`);
      for (const [src, n] of Object.entries(s.cmdr)) if (dial.cmd[s.i][src] !== n) fail(`Dial has ${dial.cmd[s.i][src]} commander damage on ${s.name} from seat ${src}, the game ${n}`);
    }
    if (!skips.includes("monarch") && dial.monarch !== game.monarch) fail(`Dial monarch is seat ${dial.monarch}, the game's is ${game.monarch}`);
  }
  const x = beat.expect || {};
  if (x.life) x.life.forEach((v, i) => game.seats[i].life !== v && fail(`${game.seats[i].name} life ${game.seats[i].life}, expected ${v}`));
  if ("monarch" in x && game.monarch !== x.monarch) fail(`monarch is seat ${game.monarch}, expected ${x.monarch}`);
  for (const [ref, want] of Object.entries(x.pt || {})) {
    const [seat, key] = ref.split(":");
    try {
      const got = game.pt(game.perm(seat, key));
      if (got.join() !== want.join()) fail(`${key} is ${got.join("/")}, expected ${want.join("/")}`);
      else console.log(`      ${key} ${got.join("/")} ${[...game.keywords(game.perm(seat, key))].filter((k) => k !== "hexproof").join(", ")}`);
    } catch (err) { fail(err.message); }
  }
  for (const [v, src, n] of x.cmdr || []) if ((game.seats[v].cmdr[src] || 0) !== n) fail(`commander damage ${game.seats[v].cmdr[src]} on seat ${v} from ${src}, expected ${n}`);
  if (x.lost) { const lost = game.seats.filter((s) => s.lost).map((s) => s.i); if (lost.join() !== x.lost.join()) fail(`lost ${lost}, expected ${x.lost}`); }
  if ("winner" in x && game.winner !== x.winner) fail(`winner ${game.winner}, expected ${x.winner}`);
  for (const [id, tax] of Object.entries(x.tax || {})) if (2 * game.seat(id).casts !== tax) fail(`${id} tax ${2 * game.seat(id).casts}, expected ${tax}`);
  for (const [id, n] of Object.entries(x.pool || {})) if (game.seat(id).pool.length !== n) fail(`${id} pool ${game.poolText(game.seat(id))}, expected ${n} mana`);
  console.log(`      life ${game.seats.map((s) => (s.lost ? "✕" : "") + s.life).join(" / ")}  ·  monarch ${game.monarch < 0 ? "-" : game.seats[game.monarch].name}` +
    `  ·  dial ${dial.players ? dial.life.join(" / ") : "-"}`);
}

if (game.winner !== 3) fail(`the game should end with Teysa winning (winner ${game.winner})`);
console.log(failures ? `\n${failures} problem(s)` : `\nOK: ${game.seats.map((s) => `${s.name} ${s.life}`).join(", ")}; ${game.seats[game.winner]?.name} wins`);
process.exit(failures ? 1 : 0);
