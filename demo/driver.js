// Works the real (wasm) Dial the way a person would: every verb is the taps, presses and
// knob detents a player makes on the firmware's own screens (main.cpp), and after every
// verb the firmware's state line is checked against what the script says the Dial should
// show. Nothing here writes life totals directly.
//
// host (index.html): turn(n), button(down), touch(down, [x, y]), state() -> "state ..." line,
//   screen() -> Uint16Array of the GC9A01 frame, reboot(), random(fn) to swap Math.random.
// hooks (the gloves): reach(input) is awaited before each input lands, tick(input) on each
//   knob detent, lift(input) after. input = {kind: "tap"|"press"|"hold"|"turn", at, n}.
//   at is in device px (0..239) for taps; "bezel" for press/hold; "grip" for turns.

const LIFE_OPTIONS = [20, 25, 30, 40];
const sleep = (ms) => new Promise((ok) => setTimeout(ok, ms));
const frame = () => new Promise((ok) => requestAnimationFrame(() => ok()));

// Geometry from ui.cpp init(), in device px (the firmware draws at 120 and doubles).
const polar = (deg, r) => [Math.round(60 + Math.cos(deg * Math.PI / 180) * r) * 2, Math.round(60 + Math.sin(deg * Math.PI / 180) * r) * 2];
export const seatPos = (i, n) => polar(-90 + (i + 0.5) * 360 / n, 43);
const handPos = (i) => polar(90 + (i - 3) * 30, 42);
const HAND = { heart: 0, sword: 1, back: 3, mult: 4, crown: 5 };
const REWIND = [120, 62];        // overview undo chip, (60, 31)
const TOUR_FACE = [120, 70];     // tour.cpp FACE_X, FACE_Y

export function parseState(line) {
  const out = {};
  for (const [, k, v] of line.matchAll(/(\w+)=(\S+)/g)) out[k] = v.includes(",") ? v.split(",").map(Number) : isNaN(+v) ? v : +v;
  return out;
}

export class DialError extends Error {}

export class Driver {
  constructor(host, hooks = {}) {
    this.host = host;
    this.hooks = hooks;
    this.silent = false;
    this.paceMs = 60;  // between knob detents
    this.model = null;
    this.log = [];
  }

  // ---------------------------------------------------------------- plumbing
  async state() {
    for (let k = 0; k < 3; ++k) {
      const line = await this.host.state();
      if (line) return (this.last = parseState(line));
      await frame();
    }
    throw new DialError("the Dial isn't answering");
  }
  async until(pred, what, timeout = 2500) {
    const end = performance.now() + timeout;
    for (;;) {
      const s = await this.state();
      if (pred(s)) return s;
      if (performance.now() > end) throw new DialError(`timed out waiting for ${what} (screen=${s.screen})`);
      await sleep(60);
    }
  }
  async screen(name, timeout) { return this.until((s) => s.screen === name, `screen ${name}`, timeout); }
  async input(input, inject) {
    if (!this.silent) await this.hooks.reach?.(input);
    await inject();
    if (!this.silent) await this.hooks.lift?.(input);
  }
  async tap([x, y], label) {
    await this.input({ kind: "tap", at: [x, y], label }, async () => {
      this.host.touch(true, [x, y]);
      await frame(); await frame();
      await sleep(this.warp ? 15 : 60);  // a tap is under 700 ms of firmware time
      this.host.touch(false, [x, y]);
      await frame(); await frame();
    });
  }
  async press(label) {
    await this.input({ kind: "press", at: "bezel", label }, async () => {
      this.host.button(true);
      await sleep(this.warp ? 40 : 90);  // a press is under 700 ms of firmware time, or it's a hold
      this.host.button(false);
      await frame(); await frame();
    });
  }
  async hold(label, ms = 900) {
    await this.input({ kind: "hold", at: "bezel", ms, label }, async () => {
      this.host.button(true);
      await sleep(this.warp ? 180 : ms);
      this.host.button(false);
      await frame(); await frame();
    });
  }
  async turn(n, label) {
    if (!n) return;
    const input = { kind: "turn", at: "grip", n, label };
    await this.input(input, async () => {
      const dir = Math.sign(n);
      for (let k = 0; k < Math.abs(n); ++k) {
        this.host.turn(dir);
        if (!this.silent) this.hooks.tick?.({ ...input, k, dir });
        await frame();
        await sleep(this.silent ? 0 : this.paceMs);
      }
      await frame();
    });
  }
  warn(msg) { this.log.push(msg); console.warn(`[demo] ${msg}`); }

  // ---------------------------------------------------------------- getting a clean Dial
  // A first visit starts in the Sol tour. Walk out of it with real inputs (state says where we are).
  // Its lessons dwell ~2 s each, so the firmware's clock runs 6x while we do it.
  async leaveTour() {
    if ((await this.state()).tour < 0) return;
    this.warp = 12;  // the demo has the screen switched off for this
    this.host.warp(this.warp);
    try { await this.walkOutOfTour(); } finally { this.warp = 0; this.host.warp(1); this.silent = false; }
  }
  async walkOutOfTour() {
    for (let k = 0; k < 80; ++k) {
      const s = await this.state();
      if (s.tour < 0) return;
      this.silent = true;
      if (s.tour <= 3) {  // act 1: press, turn, tap, hold; the taught input counts even while typing
        if (s.tour_done) await sleep(60);
        else if (s.tour === 0) await this.press();
        else if (s.tour === 1) await this.turn(3);
        else if (s.tour === 2) await this.tap(TOUR_FACE);
        else await this.hold();
      } else if (s.tour === 4) {  // INTRO: HOLD skips the rest
        await this.hold();
      } else if (s.tour_leave) {  // "LEAVE THE TOUR?" HOLD
        await this.hold();
      } else if (s.tour_typing) {
        await this.press();
      } else {
        await this.tap([120, 204]);  // the bubble opens the leave prompt (bottom, then top)
        if (!(await this.state()).tour_leave) await this.tap([120, 32]);
      }
      await sleep(120);
    }
    throw new DialError("couldn't leave the tour");
  }

  // ---------------------------------------------------------------- verbs
  // NEW GAME: from the title (a fresh, unstarted table), HOLD resets the player count to 4.
  async newGame(players, life) {
    let s = await this.screen("title");
    await this.hold("NEW GAME");
    s = await this.screen("players");
    await this.turn(players - 4, `${players} PLAYERS`);
    await this.press("NEXT");
    await this.screen("life");
    const cur = this.lifeOption(), want = LIFE_OPTIONS.indexOf(life);
    let d = (want - cur + 4) % 4;
    if (d === 3) d = -1;
    await this.turn(d, `${life} LIFE`);
    if (this.lifeOption() !== want) throw new DialError(`starting life shows option ${this.lifeOption()}, want ${want}`);
    this.model = { players, life: Array(players).fill(life), cmd: Array.from({ length: players }, () => Array(players).fill(0)), monarch: -1 };
  }
  // The selected starting-life pip is the bright one (screenSetupLife: pips at (45 + 10i, 100)).
  lifeOption() {
    const px = this.host.screen();
    const lum = (x, y) => {
      const v = ((px[y * 240 + x] & 0xff) << 8) | (px[y * 240 + x] >> 8);
      return ((v >> 11) & 31) * 2 + ((v >> 5) & 63) + (v & 31) * 2;
    };
    let best = 0, bestLum = -1;
    for (let i = 0; i < 4; ++i) {
      const x = 2 * (45 + 10 * i), l = Math.max(lum(x, 200), lum(x + 1, 200), lum(x, 201), lum(x + 1, 201));
      if (l > bestLum) { bestLum = l; best = i; }
    }
    return best;
  }
  // WHO STARTS: the press that makes the table also spins the roulette, so the winner is
  // picked inside that frame by esp_random() -> Math.random(). Rig just those two calls.
  async whoStarts(seat) {
    const n = this.model.players;
    const queue = [seat / 2 ** 32, 0];  // rWinner = candidates[r % n]; the extra spin length r % 3 = 0
    const restore = this.host.random(() => (queue.length ? queue.shift() : null));
    try { await this.press("WHO STARTS?"); } finally { restore(); }
    await this.screen("starter");
    if (!this.silent) await this.hooks.wait?.({ kind: "roulette", ms: 3600 });
    else await sleep(3600);
    let s = await this.state();
    for (let k = 0; k < 20 && s.screen !== "overview"; ++k) {  // presses before it lands are ignored
      await this.press("GO!");
      await sleep(300);
      s = await this.state();
    }
    if (s.screen !== "overview") throw new DialError("the roulette never finished");
    if (s.sel !== seat) this.warn(`roulette landed on seat ${s.sel}, not ${seat}`);
  }
  // The overview is turnless; passing the turn is the knob showing the next player.
  async pass(seat) {
    const s = await this.overview();
    const n = this.model.players;
    let d = ((seat - s.sel) % n + n) % n;
    if (d > n / 2) d -= n;
    await this.turn(d, "NEXT PLAYER");
  }
  async open(seat) {
    await this.overview();
    await this.tap(seatPos(seat, this.model.players), `SEAT ${seat + 1}`);
    const s = await this.screen("player");
    if (s.sel !== seat) throw new DialError(`opened seat ${s.sel}, wanted ${seat}`);
    return s;
  }
  async back() {
    await this.press("DONE");
    return this.screen("overview");
  }
  async overview() {
    const s = await this.state();
    if (s.screen === "overview" && s.dying < 0 && !s.shot) return s;
    return this.settle();
  }
  // Wait out commander shots, death dissolves, eliminations; stop on the overview or victory.
  async settle() {
    for (let k = 0; k < 200; ++k) {
      const s = await this.state();
      if (s.screen === "victory") return s;
      if (s.screen === "elim") {
        this.onElim?.(s);  // the player greys the seat out on the table now, with the Dial
        if (!this.silent) await this.hooks.wait?.({ kind: "elim", ms: 1600 });
        else await sleep(1600);
        await this.press("OK");
        await sleep(200);
        continue;
      }
      if (s.screen === "overview" && s.dying < 0 && !s.shot) return s;
      await sleep(80);
    }
    throw new DialError("the Dial never settled");
  }
  // Big amounts use the MULT chip: x10 for the tens, back to x1 for the rest.
  async amount(n) {
    const tens = Math.trunc(n / 10);
    if (tens) {
      await this.tap(handPos(HAND.mult), "MULT");
      await this.tap(handPos(HAND.mult), "MULT");
      if ((await this.state()).mult !== 10) throw new DialError("MULT didn't reach x10");
      await this.turn(tens, `x10`);
      await this.tap(handPos(HAND.mult), "MULT");
      if ((await this.state()).mult !== 1) throw new DialError("MULT didn't return to x1");
    }
    await this.turn(n - tens * 10);
  }
  async life(seat, n) {
    await this.open(seat);
    await this.amount(n);
    this.model.batch = this.snapshot();
    this.model.life[seat] += n;
    this.applied = true;
    await this.back();
    await this.check(`life ${seat} ${n}`);
  }
  async undo() {
    const s = await this.overview();
    if (s.toast) await this.tap(REWIND, "UNDO");
    else {  // the rewind chip has gone: the table menu's UNDO does the same
      await this.hold("MENU");
      await this.screen("tmenu");
      await this.tap(polar(126, 42), "UNDO");
    }
    if (this.model.batch) { Object.assign(this.model, this.model.batch); this.model.batch = null; }
    this.applied = true;
    await this.settle();
    await this.check("undo");
  }
  async cmdr(victim, source, n) {
    await this.open(victim);
    await this.tap(handPos(HAND.sword), "COMMANDER");
    let s = await this.screen("cmdr_amount");
    await this.turn(n - s.cmdr_amount, `${n}`);
    s = await this.state();
    if (s.cmdr_amount !== n) throw new DialError(`commander amount ${s.cmdr_amount}, want ${n}`);
    await this.press("NEXT");
    s = await this.screen("cmdr_source");
    if (s.cmdr_source !== source) {
      await this.tap(seatPos(source, this.model.players), `FROM SEAT ${source + 1}`);
      s = await this.state();
      if (s.cmdr_source !== source) throw new DialError(`commander source ${s.cmdr_source}, want ${source}`);
    }
    await this.press("DEAL");
    this.model.batch = this.snapshot();
    this.model.cmd[victim][source] += n;
    this.model.life[victim] -= n;
    this.applied = true;
    await this.settle();
    await this.check(`cmdr ${victim}<-${source} ${n}`);
  }
  // The black heart: tap the focused LIFE chip, charge the knob, PRESS hits every living opponent.
  async heart(source, n) {
    await this.open(source);
    await this.tap(handPos(HAND.heart), "BLACK HEART");
    if (!(await this.state()).burn) throw new DialError("the heart didn't turn black");
    await this.amount(n);
    const s = await this.state();
    if (s.burn_amount !== n) throw new DialError(`heart charged ${s.burn_amount}, want ${n}`);
    this.model.batch = this.snapshot();
    for (let p = 0; p < this.model.players; ++p) if (p !== source && !this.dead(p)) this.model.life[p] -= n;
    this.applied = true;
    await this.press("HIT!");
    await this.settle();
    await this.check(`heart ${source} ${n}`);
  }
  async monarch(seat) {
    if (this.model.monarch === seat) throw new DialError(`seat ${seat} already wears the crown (the chip would take it off)`);
    await this.open(seat);
    await this.tap(handPos(HAND.crown), "CROWN");
    this.model.batch = this.snapshot();
    this.model.monarch = seat;
    this.applied = true;
    await this.back();
    await this.check(`monarch ${seat}`);
  }

  // ---------------------------------------------------------------- the model and asserts
  snapshot() { return JSON.parse(JSON.stringify({ life: this.model.life, cmd: this.model.cmd, monarch: this.model.monarch })); }
  dead(p) { return this.model.life[p] <= 0 || this.model.cmd[p].some((v) => v >= 21); }
  async check(what) {
    for (let attempt = 0; attempt < 2; ++attempt) {
      const s = await this.state();
      const bad = [];
      for (let p = 0; p < this.model.players; ++p) if (s.life[p] !== this.model.life[p]) bad.push(p);
      const crown = s.monarch !== this.model.monarch;
      if (!bad.length && !crown) return;
      if (attempt === 0) { await sleep(250); continue; }  // a total still rolling down
      // Out of step: put it right with silent inputs, and say so in the console.
      this.warn(`after ${what}: Dial life ${s.life.slice(0, this.model.players)} monarch ${s.monarch}, script ${this.model.life} monarch ${this.model.monarch}; fixing`);
      this.silent = true;
      try {
        for (const p of bad) {
          if (s.life[p] <= 0 || this.model.life[p] <= 0) continue;  // dead totals don't matter
          await this.open(p);
          await this.turn(this.model.life[p] - s.life[p]);
          await this.back();
        }
        if (crown && this.model.monarch >= 0) { await this.open(this.model.monarch); await this.tap(handPos(HAND.crown)); await this.back(); }
      } finally { this.silent = false; }
    }
  }

  // Runs one ["dial", glove, verb, ...args] op from the script. If the Dial ends up somewhere
  // unexpected (a starved frame can turn a press into a hold), walk back to the overview, then
  // redo the verb if it hadn't taken effect, or let the state check put the totals right.
  async run(verb, args) {
    for (let attempt = 0; ; ++attempt) {
      this.applied = false;
      try { return await this.verb(verb, args); } catch (err) {
        if (!(err instanceof DialError) || attempt === 2 || verb === "newGame" || verb === "whoStarts") throw err;
        this.warn(`${verb} ${args}: ${err.message}; recovering`);
        this.silent = true;
        try { await this.recover(); } finally { this.silent = false; }
        if (this.applied) { await this.check(`${verb} (recovered)`); return; }
      }
    }
  }
  async recover() {
    for (let k = 0; k < 12; ++k) {
      const s = await this.state();
      if (s.screen === "victory" || (s.screen === "overview" && s.dying < 0 && !s.shot)) return;
      if (s.screen === "elim" || s.screen === "starter" || (s.screen === "overview")) await this.settle();
      else if (s.screen === "player" && !s.pick && !s.burn) await this.press();
      else await this.hold();  // backs out of the hand picker, the heart, commander damage, menus
      await sleep(250);
    }
    throw new DialError("couldn't get the Dial back to the overview");
  }
  async verb(verb, args) {
    switch (verb) {
      case "newGame": return this.newGame(...args);
      case "whoStarts": return this.whoStarts(...args);
      case "pass": return this.pass(...args);
      case "life": return this.life(args[0], args[1]);
      case "cmdr": return this.cmdr(...args);
      case "heart": return this.heart(args[0], args[1]);
      case "monarch": return this.monarch(...args);
      case "undo": return this.undo();
      default: throw new DialError(`unknown Dial verb ${verb}`);
    }
  }
}
