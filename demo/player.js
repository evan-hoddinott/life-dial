// Plays the demo game: runs script.js beat by beat through the engine (cards on the table)
// and the driver (gloves on the real Dial), with pause / resume / exit, captions and the
// Balatro-style pop-off tally. index.html imports this on WATCH A GAME or attract mode.

import * as script from "./script.js";
import { Game } from "./engine.js";
import { Driver } from "./driver.js";
import { Table, seatColor } from "./table.js";
import { Gloves } from "./gloves.js";

const SNAPSHOT_KEY = "lifedial.web.demo";  // the visitor's own table while the demo has the Dial
const sleep = (ms) => new Promise((ok) => setTimeout(ok, ms));
const frame = () => new Promise((ok) => requestAnimationFrame(() => ok()));
class Exit extends Error {}
// The whole show runs at this tempo (x1 on the chip). Below 1 is slower: the page's tweens,
// the gloves and the knob pace all stretch; the firmware's own animations stay real time.
const TEMPO = 0.6;

// How long (real ms) to hold after a beat so its caption can be read before the next one
// replaces it. speed is the chip: 1, or 2 when the visitor wants it quicker. shown is how long
// the caption has been up; only half of it counts, since eyes were on the hands and cards.
function readHold(caption, speed, shown) {
  const sums = /\d+\s*[+=×]\s*\d+/.test(caption) ? 600 : 0;  // "13 + 9 = 22" takes a moment
  const need = 500 + caption.length * 55 + sums;              // ~18 characters a second
  return Math.min(2500, Math.max(700, need - shown / 2)) / speed;
}

// ---------------------------------------------------------------- the visitor's game is safe
// Every lifedial.* key except the page's own lifedial.web.* ones belongs to the firmware.
const firmwareKeys = () => Object.keys(localStorage).filter((k) => k.startsWith("lifedial.") && !k.startsWith("lifedial.web."));
function snapshotStorage() {
  const snap = Object.fromEntries(firmwareKeys().map((k) => [k, localStorage.getItem(k)]));
  localStorage.setItem(SNAPSHOT_KEY, JSON.stringify(snap));
  return snap;
}
export function restoreStorage() {
  let snap = null;
  try { snap = JSON.parse(localStorage.getItem(SNAPSHOT_KEY)); } catch {}
  if (!snap) return false;
  for (const k of firmwareKeys()) localStorage.removeItem(k);
  for (const [k, v] of Object.entries(snap)) localStorage.setItem(k, v);
  localStorage.removeItem(SNAPSHOT_KEY);
  return true;
}
// Settings for the demo: the visitor's sound and screen, but no hints (a first-time tip eats an
// input), music off, knob the normal way round, MULT x1. game.h Settings, 11 bytes.
function demoSettings() {
  let b = [4, 0, 2, 1, 1, 2, 0, 0, 0, 0, 0];
  const hex = localStorage.getItem("lifedial.settings");
  if (hex && hex.length === 22 && parseInt(hex.slice(0, 2), 16) === 4) b = hex.match(/../g).map((h) => parseInt(h, 16));
  b[1] = 0; b[4] = 1; b[6] = 0; b[8] = 1; b[9] = 0xff; b[10] = 2;
  return b.map((v) => v.toString(16).padStart(2, "0")).join("");
}

// ---------------------------------------------------------------- captions
const NAMES = script.SEATS.map((s) => s.name[0] + s.name.slice(1).toLowerCase());
function logLine(e) {
  const who = NAMES[e.seat];
  switch (e.type) {
    case "cast": return `${who} casts ${e.card}${e.target ? ` on ${e.target.split(":")[1]}` : ""}${e.tax ? ` (+${e.tax} tax)` : ""}`;
    case "land": return `${who} plays ${e.name}${e.tapped ? " (tapped)" : ""}`;
    case "draw": return `${who} draws`;
    case "attack": return `${who} attacks ${NAMES[e.defender]} with ${e.keys.join(", ")}${e.declined ? ` · ${e.declined}` : ""}`;
    case "countered": return `${e.card} is countered`;
    case "token": return `${who} gets a ${e.name}`;
    case "monarch": return `${who} is the monarch (${e.why})`;
    case "lose": return `${who} is out (${e.why})`;
    case "win": return `${who} wins!`;
    case "leave": return e.to === "command" ? `${e.name} goes to the command zone` : null;
    case "reveal": return `Fact or Fiction: ${NAMES[e.splitter]} splits the piles, ${who} takes ${e.piles[e.take].join(", ")}`;
    default: return null;
  }
}

export class Demo {
  constructor(host, { attract = false } = {}) {
    this.host = host;
    this.attract = attract;
    this.still = document.documentElement.classList.contains("still");
    this.paused = false;
    this.holds = new Set();
    this.exiting = false;
    this.speed = 1;
    this.timing = [];
    this.pendingOut = new Set();  // seats the engine has out but the Dial hasn't killed yet
  }

  // ---------------------------------------------------------------- setup and teardown
  async start() {
    const html = document.documentElement;
    const [cards, art] = await Promise.all(["./cards.json", "./card_art.json"].map(async (f) => (await fetch(new URL(f, import.meta.url))).json()));
    this.cards = cards.cards;
    this.root = document.createElement("div");
    this.root.id = "demo";
    this.root.className = "intro";
    this.under = document.createElement("div");  // glove shadows: on the table, under the Dial and cards
    this.under.id = "demo-under";
    document.body.append(this.under, this.root);
    this.hud();

    // The opening. The Dial's screen switches off and the Dial eases down to its table size;
    // in the dark, the driver takes it over (remembers the visitor's game, walks out of the
    // tour, starts clean). Then the table comes up around the Dial, the gloves float in, and
    // the screen switches back on.
    // Anything that goes wrong, setup included, ends in teardown: the visitor's game comes back
    // and the screen switches back on.
    try {
      this.driver = new Driver(this.host);
      const dark = this.host.power(false, 420);
      html.classList.add("demo-on");
      snapshotStorage();
      await dark;
      await this.driver.leaveTour();
      localStorage.setItem("lifedial.settings", demoSettings());
      localStorage.removeItem("lifedial.table");
      this.host.reboot();
      await this.driver.screen("title");
      await sleep(this.still ? 0 : 250);  // the Dial has finished resizing

      this.table = new Table(this.root, this.cards, script.SEATS, { art, dial: this.host.dial, still: this.still,
        onHover: (on) => (on ? this.holds.add("hover") : this.holds.delete("hover")) });
      this.gloves = new Gloves(this.root, this.table, this.host.dial, { still: this.still, under: this.under });
      await this.gloves.ready;
      document.fonts?.ready.then(() => this.table.onResize());
      this.game = new Game(script, this.cards);
      const dealt = this.game.snapshot();  // hands come off the libraries once the Dial says NEW GAME
      this.table.sync({ ...dealt, seats: dealt.seats.map((s) => ({ ...s, hand: [] })) });
      this.applySpeed(1);
      await this.opening();
      this.onVis = () => { if (document.hidden) this.pause(); };
      document.addEventListener("visibilitychange", this.onVis);
      await this.run();
      await this.finale();
    } catch (err) {
      if (!(err instanceof Exit)) { console.error("[demo]", err); this.say(`The demo hit a snag: ${err.message}`); await sleep(2500); }
    }
    await this.teardown();
  }
  async teardown() {
    document.removeEventListener("visibilitychange", this.onVis);
    this.table?.destroy();
    this.gloves?.destroy();
    this.root.remove();
    this.under?.remove();
    document.documentElement.classList.remove("demo-on");
    this.host.power(true, 0);
    restoreStorage();
    this.host.reboot();
    this.host.done?.(this);
  }
  // Called by the page on any input to the Dial, a key, or a click on the table.
  interrupt() {
    if (this.attract) return this.exit();
    if (!this.paused) this.pause();
  }
  exit() { this.exiting = true; this.paused = false; this.holds.clear(); this.wake?.(); }
  pause() {
    if (this.paused || this.exiting) return;
    this.paused = true;
    this.ctl.pause.textContent = "PLAY";
    this.banner("PAUSED", "Everything on the Dial is the real firmware. Have a poke, or carry on.", [["RESUME", () => this.resume()], ["EXIT DEMO", () => this.exit()]]);
    for (const g of this.gloves?.g || []) if (g.out) this.gloves.wave(g.i).then(() => this.gloves.swoopOut(g.i));
  }
  resume() {
    this.paused = false;
    this.ctl.pause.textContent = "PAUSE";
    this.bannerEl?.remove();
    this.wake?.();
  }
  // Every beat and op waits here: paused, hovering a card, or exiting.
  async gate() {
    while (this.paused || this.holds.size) {
      if (this.exiting) break;
      await new Promise((ok) => { this.wake = ok; setTimeout(ok, 200); });
    }
    if (this.exiting) throw new Exit();
  }

  // The table rises out of the dark in a ripple from the Dial outward, the gloves float in from
  // the edges of the screen and wave, the Dial's screen switches on, and the HUD drops in.
  async opening() {
    const t = this.table, c = this.gloves.center(), still = this.still;
    if (!still) {
      for (const e of t.layer.children) {
        const r = e.getBoundingClientRect();
        const d = Math.hypot(r.left + r.width / 2 - c.x, r.top + r.height / 2 - c.y);
        e.style.animationDelay = `${Math.round(d * 0.9)}ms`;
        e.classList.add("rise");
      }
      for (const g of this.gloves.g) {  // off the edge of the screen, past their seats
        const h = t.home(g.i), dx = h.x - c.x, dy = h.y - c.y, k = Math.max(innerWidth, innerHeight) / Math.hypot(dx, dy);
        Object.assign(g, { x: c.x + dx * k, y: c.y + dy * k, px: c.x + dx * k, py: c.y + dy * k });
      }
    }
    this.root.classList.add("lit");  // the table's own fade up (demo.css)
    await this.table.wait(700);
    await Promise.all(this.gloves.g.map(async (g) => {
      await this.table.wait(g.i * 140);
      const h = t.home(g.i);
      await this.gloves.move(g, { ...h, rot: this.gloves.homeRot(g.i) }, 900);
      this.gloves.thud(g, 0.12);
    }));
    for (const g of this.gloves.g) this.gloves.wave(g.i);
    await this.table.wait(500);
    await this.host.power(true, 650);
    for (const e of t.layer.children) { e.classList.remove("rise"); e.style.animationDelay = ""; }
    this.root.classList.remove("intro");
    await this.table.wait(400);
  }

  // ---------------------------------------------------------------- HUD
  hud() {
    const top = document.createElement("div");
    top.className = "hud top";
    top.innerHTML = `<div class="round"></div><div class="caption" aria-live="polite"></div><div class="log" aria-live="off"></div>`;
    const ctl = document.createElement("div");
    ctl.className = "hud ctl";
    ctl.innerHTML = `<button class="chip act" data-k="pause">PAUSE</button><button class="chip act" data-k="speed">x1</button><button class="chip exit" data-k="exit">EXIT</button>`;
    const credit = document.createElement("div");
    credit.className = "hud credit";
    credit.textContent = "Life Dial is unofficial Fan Content permitted under the Fan Content Policy. Not approved/endorsed by Wizards. " +
      "Portions of the materials used are property of Wizards of the Coast. ©Wizards of the Coast LLC. Card data courtesy of Scryfall.";
    const loop = document.createElement("div");
    loop.className = "loop";
    loop.hidden = true;
    loop.innerHTML = `<span class="chip">LOOP 0</span><span class="x">×</span><span class="mult">DRAIN 1</span>`;
    this.root.append(top, ctl, credit, loop);
    this.roundEl = top.querySelector(".round");
    this.captionEl = top.querySelector(".caption");
    this.logEl = top.querySelector(".log");
    this.loopEl = loop;
    this.ctl = Object.fromEntries([...ctl.children].map((b) => [b.dataset.k, b]));
    this.ctl.pause.onclick = () => (this.paused ? this.resume() : this.pause());
    this.ctl.speed.onclick = () => {
      this.speed = this.speed === 1 ? 2 : 1;
      this.ctl.speed.textContent = `x${this.speed}`;
      this.applySpeed(1);
    };
    this.ctl.exit.onclick = () => this.exit();
    for (const b of ctl.children) b.addEventListener("click", (e) => e.currentTarget.blur());
  }
  applySpeed(tempo) {
    const s = this.speed * tempo * TEMPO;
    if (this.table) this.table.speed = s;
    if (this.gloves) this.gloves.speed = s;
    if (this.driver) this.driver.paceMs = Math.max(25, 60 / s);
    this.tempo = s;
  }
  say(text) {
    this.captionEl.textContent = text;
    if (!this.still) { this.captionEl.classList.remove("new"); void this.captionEl.offsetWidth; this.captionEl.classList.add("new"); }
  }
  banner(title, text, buttons) {
    this.bannerEl?.remove();
    const b = document.createElement("div");
    b.className = "panel banner";
    b.innerHTML = `<h2></h2><p></p><div class="buttons"></div>`;
    b.querySelector("h2").textContent = title;
    b.querySelector("p").textContent = text;
    for (const [label, fn] of buttons) {
      const btn = document.createElement("button");
      btn.className = "btn";
      btn.textContent = label;
      btn.onclick = (e) => { e.currentTarget.blur(); fn(); };
      b.querySelector(".buttons").append(btn);
    }
    this.root.append(b);
    this.bannerEl = b;
  }

  // ---------------------------------------------------------------- the timeline
  async run() {
    let glove = -1;
    for (const [b, beat] of script.BEATS.entries()) {
      await this.gate();
      const t0 = performance.now();
      const [who, round] = beat.turn.split(" ");
      this.roundEl.textContent = round ? `ROUND ${round.slice(1)} · ${who.toUpperCase()}` : "NEW GAME";
      this.roundEl.style.color = round ? seatColor(script.SEATS.findIndex((s) => s.name === who.toUpperCase()), 2) : "";
      this.say(beat.caption);
      for (const [k, op] of beat.do.entries()) {
        await this.gate();
        if (op[0] === "dial") {
          const seat = script.SEATS.findIndex((s) => s.id === op[1]);
          if (glove >= 0 && glove !== seat) this.gloves.swoopOut(glove);  // heads home while the next one comes in
          glove = seat;
          this.driver.hooks = this.gloves.hooks(seat);
          this.driver.onElim = () => this.showOut();
          await this.driver.run(op[2], op.slice(3).filter((a) => typeof a !== "object"));
          this.showOut();  // anyone the Dial took out without an elimination screen (the win)
          const next = beat.do[k + 1];
          if (!next || next[0] !== "dial" || next[1] !== op[1]) { this.gloves.swoopOut(seat); glove = -1; }
          if (op[2] === "newGame") this.table.sync(this.masked(this.game.snapshot()));
        } else if (op[0] === "loop") {
          await this.loop(op[1], op[2], beat.popoff === "infinite");
        } else {
          await this.play(op);
        }
      }
      await this.table.wait(beat.turn === "Setup" ? 300 : 450);
      await this.read(beat, performance.now() - t0);
      this.timing.push([b, beat.turn, Math.round(performance.now() - t0)]);
    }
    console.debug("[demo] beat times (ms)", this.timing, "total", this.timing.reduce((n, t) => n + t[2], 0));
  }
  // One op through the engine, then its events on the table.
  async play(op, { quick = false } = {}) {
    const before = this.game.events.length;
    this.game.apply(op);
    const events = this.game.events.slice(before);
    const t = this.table;
    const snap = this.game.snapshot();
    const origins = {};
    for (const e of events) if (e.type === "token" && e.source) origins[e.key] = e.source;
    const lines = events.map(logLine).filter(Boolean);
    if (lines.length && !quick) this.logEl.textContent = lines.at(-1);
    // Casts first go up on the stack (and zoom), then the rest of the state lands.
    const casts = events.filter((e) => e.type === "cast");
    for (const e of casts) {
      const obj = t.objs.find((o) => o.seat === e.seat && o.name === e.card && (o.zone === "hand" || o.zone === "command"));
      for (const tap of events.filter((x) => x.type === "tap" && x.seat === e.seat)) {
        const land = t.find(tap.seat, tap.key);
        if (land) { land.tr = Math.PI / 2; t.puff({ x: land.tx, y: land.ty }, 4); }
      }
      if (obj) { obj.zone = "stack"; t.flyTo(obj, { ...t.stackXY(), r: -0.04, s: 1.25 }, 380); obj.el.style.zIndex = 90; }
      await t.wait(quick ? 150 : 300);
      if (e.target) {
        const [seat, key] = e.target.split(":");
        const to = seat === "stack" ? t.findStack(key) : t.find(script.SEATS.findIndex((s) => s.id === seat), key);
        if (to) t.arrow(t.stackXY(), { x: to.tx, y: to.ty }, quick ? 500 : 1100, seat !== "stack");
      }
      if (!quick) await t.zoom(e.card, this.still ? 0 : 1050);
      const counter = events.find((x) => x.type === "countered");
      if (counter) {
        const victim = t.findStack(counter.card);
        if (victim) { victim.el.classList.add("cracked"); t.pop(victim, 0.3); }
        t.sticker(t.stackXY(), "COUNTERED!", "var(--blue)");
        await t.wait(700);
      }
      t.unzoom();
    }
    // Triggers glow and call out; the trigger's stickers land on what made them.
    for (const e of events) {
      if (e.type === "trigger") {
        const src = t.find(e.seat, e.key);
        t.glow(src, 500); t.pop(src, 0.22);
        if (!quick) t.sticker(src ? { x: src.tx, y: src.ty - t.ch * 0.6 } : t.plateXY(e.seat), e.label, e.label.startsWith("DRAIN") ? "var(--red)" : e.label.startsWith("TREASURE") ? "var(--gold)" : "var(--blue)");
      }
      if (e.type === "attack") {
        const to = t.plateXY(e.defender);
        for (const k of e.keys) t.lunge(t.find(e.seat, k), to);
        await t.wait(260);
      }
      if (e.type === "damage") t.flyNumber(t.xy(e.seat, e.key), t.plateXY(e.to), `-${e.amount}`, "dmg");
      if (e.type === "countered") continue;
    }
    // Life changes fly at the plates, summed per seat so a drain reads as one number.
    const deltas = {};
    for (const e of events) if (e.type === "life" && !events.some((d) => d.type === "damage" && d.to === e.seat)) deltas[e.seat] = (deltas[e.seat] || 0) + e.delta;
    for (const [seat, d] of Object.entries(deltas)) {
      const p = t.plateXY(+seat);
      t.flyNumber({ x: p.x, y: p.y - 70 }, p, `${d > 0 ? "+" : ""}${d}`, d > 0 ? "heal" : "dmg", quick ? 380 : 650);
    }
    for (const e of events) if (e.type === "reveal") await t.reveal(e);
    for (const e of events) if (e.type === "lose") this.pendingOut.add(e.seat);
    t.sync(this.masked(snap), { origins });
    for (const e of events) {
      if (e.type === "monarch" && !quick) t.sticker({ x: t.plateXY(e.seat).x, y: t.plateXY(e.seat).y + 30 }, "LONG LIVE THE MONARCH", "var(--gold)");
      if (e.type === "leave" && e.to === "command") t.sticker(t.plateXY(e.seat), "TO THE COMMAND ZONE", "var(--violet, #7a2fa0)");
      if (e.type === "mana") t.sticker(t.xy(e.seat, e.key), "+{C}{C}", "var(--mid)");
    }
    // The gloves react at home: a wave goodbye when a player is out, and outside the pop-off's
    // fast passes a thumbs up for a good play (an attack, the crown, a counter), a fist on damage.
    const hurt = new Set(), proud = new Set();
    for (const e of events) {
      if (e.type === "lose") continue;  // showOut() waves, when the Dial says so
      else if (e.type === "damage") hurt.add(e.to);
      else if (e.type === "life" && e.delta < 0) hurt.add(e.seat);
      else if (e.type === "attack" || e.type === "monarch") proud.add(e.seat);
      else if (e.type === "countered") proud.add(e.by);
    }
    if (!quick) {
      for (const s of hurt) if (!this.game.seats[s].lost) this.gloves.fistShake(s);
      for (const s of proud) if (!hurt.has(s)) this.gloves.thumbsUp(s);
    }
    const busy = events.some((e) => ["draw", "land", "cast", "attack", "token", "search", "reveal", "lose", "turn"].includes(e.type));
    await t.wait(quick ? 140 : busy ? 400 : 140);
  }
  // The engine knows a player is out the moment the damage resolves, but the Dial only does
  // once a glove has entered it. The table keeps them in until the Dial's elimination screen.
  masked(snap) {
    if (!this.pendingOut.size) return snap;
    return { ...snap, seats: snap.seats.map((s) => (this.pendingOut.has(s.i) ? { ...s, lost: false } : s)) };
  }
  showOut() {
    if (!this.pendingOut.size) return;
    const out = [...this.pendingOut];
    this.pendingOut.clear();
    this.table.sync(this.game.snapshot());
    for (const s of out) {
      this.table.sticker(this.table.plateXY(s), "OUT!", "var(--red)", -10);
      this.gloves.wave(s);
    }
  }
  // After a beat's ops, hold so the caption can be read before the next one replaces it.
  async read(beat, shown) {
    await sleep(this.still ? 0 : readHold(beat.caption, this.speed, shown));
  }
  // The pop-off: each pass speeds up like a Balatro score tally.
  async loop(n, ops, infinite) {
    const el = this.loopEl, chip = el.querySelector(".chip"), mult = el.querySelector(".mult");
    el.hidden = false;
    for (let k = 0; k < n && this.game.winner < 0; ++k) {
      await this.gate();
      const tempo = infinite ? Math.min(6, 1 / Math.max(0.16, 0.82 ** k)) : 1;
      this.applySpeed(tempo);
      this.game.emit("loop", { n: k + 1, of: n });
      chip.textContent = `LOOP ${k + 1}`;
      mult.textContent = infinite ? "DRAIN 2" : "DRAIN 1";
      for (const c of [chip, mult]) { c.classList.remove("tick"); void c.offsetWidth; c.classList.add("tick"); }
      el.classList.toggle("burn", infinite && k >= 6);
      for (const op of ops) if (this.game.winner < 0) await this.play(op, { quick: k > 0 || infinite });
    }
    this.applySpeed(1);
    await this.table.wait(400);
    el.hidden = true;
  }
  async finale() {
    const w = this.game.winner;
    if (w < 0) return;
    this.showOut();
    this.gloves.cheer(w);
    await this.table.wait(1500);
    const name = NAMES[w];
    if (this.attract) { await sleep(6000); return; }
    await new Promise((done) => {
      this.banner(`${name.toUpperCase()} WINS!`, "Every total, crown and commander hit you saw was the real Dial firmware, worked by hand.",
        [["WATCH AGAIN", () => { this.again = true; done(); }], ["PLAY IT YOURSELF", () => done()]]);
      this.wake = () => { if (this.exiting) done(); };
    });
  }
}
