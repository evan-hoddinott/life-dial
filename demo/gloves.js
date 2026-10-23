// Floating cartoon gloves that work the Dial (docs/DEMO_GAME.md §3 "The gloves"), Rayman
// style: no arms. One per seat: it hovers by its zone, swoops to the Dial on a Bézier arc that
// curves around it, and its fingertip lands exactly where the driver's input lands.
//
// The camera is close and the Dial is tall, so reaching it means rising toward the camera:
// the same card-sized pixel art scales up (a perspective change, not more detail) and its
// shadow stays down on the table, falling further away and spreading as the hand climbs.
//
// The art is gloves.png + gloves.json from art/scripts/make_gloves.lua: a pose set drawn
// pointing along +x, each frame with a hotspot (the fingertip, the pinch, or a fixed point for
// gestures). The hotspot sits on the element's origin, so wherever the motion puts a glove,
// that's where its finger is. Motion runs at 60 fps; pose frames step at 24 fps (Cuphead's
// "ones"), and pose changes land 2-3 frames after the palm moves (follow-through).
//
// The hands are heavy. Moves follow a mass on a spring (slow to get going, a small overshoot,
// a settle), the palm swings behind the fingertip like a pendulum when the hand speeds up or
// slows down, and contact with the Dial lands with a hit-stop, a squash and a nudge of the
// Dial. All of that bends the art around its hotspot, so the fingertip stays where the input lands.

const L = 168, SCREEN0 = 24;  // the page Dial is 168 logical px; the 240 px screen starts at 24
const GRIP_R = 79, PRESS_Y = 84 + 69;
const STEP = 1000 / 24, BACKING = 4;  // pose clock; canvas px per glove unit (smooth when rotated)
const clamp01 = (v) => Math.max(0, Math.min(1, v));
const sleep = (ms) => new Promise((ok) => setTimeout(ok, ms));
// A mass on a spring chasing an eased target: barely moves for the first fifth, overshoots ~6%,
// settles. Tabulated once; the leftover is folded in so it ends exactly on 1.
const heavyEase = ({ travel = 0.62, w = 15, zeta = 0.45 } = {}) => {
  const N = 240, tab = new Float32Array(N + 1), io = (u) => (u < 0.5 ? 4 * u ** 3 : 1 - (-2 * u + 2) ** 3 / 2);
  let x = 0, v = 0;
  for (let k = 0; k <= N; ++k) {
    tab[k] = x;
    v += (w * w * (io(Math.min(1, k / N / travel)) - x) - 2 * zeta * w * v) / N;
    x += v / N;
  }
  const miss = 1 - tab[N];
  return (t) => { const f = clamp01(t) * N, k = Math.min(N - 1, f | 0); return tab[k] + (tab[k + 1] - tab[k]) * (f - k) + miss * t ** 3; };
};
const heavy = heavyEase(), settle = heavyEase({ travel: 0.45, w: 17, zeta: 0.55 });
const easeIn = (t) => t * t * t;  // lifting off: the weight has to get going
const easeInOut = (t) => (t < 0.5 ? 2 * t * t : 1 - (-2 * t + 2) ** 2 / 2);
const angDiff = (a, b) => { let d = (b - a) % (2 * Math.PI); if (d > Math.PI) d -= 2 * Math.PI; if (d < -Math.PI) d += 2 * Math.PI; return d; };

// The atlas once per page, with the cuff (drawn in the R ramp) recoloured per seat.
let sheets = null;
function loadSheets() {
  sheets ??= (async () => {
    const meta = await (await fetch(new URL("./gloves.json", import.meta.url))).json();
    const img = new Image();
    img.src = new URL("./gloves.png", import.meta.url);
    await img.decode();
    const seats = meta.seats.map((ramp) => {
      const c = document.createElement("canvas");
      c.width = img.width; c.height = img.height;
      const x = c.getContext("2d");
      x.drawImage(img, 0, 0);
      const d = x.getImageData(0, 0, c.width, c.height), px = d.data;
      const rgb = (h) => [1, 3, 5].map((k) => parseInt(h.slice(k, k + 2), 16));
      const from = meta.cuff.map(rgb), to = ramp.map(rgb);
      for (let k = 0; k < px.length; k += 4) {
        if (!px[k + 3]) continue;
        const m = from.findIndex((f) => f[0] === px[k] && f[1] === px[k + 1] && f[2] === px[k + 2]);
        if (m >= 0) [px[k], px[k + 1], px[k + 2]] = to[m];
      }
      x.putImageData(d, 0, 0);
      return c;
    });
    return { meta, seats };
  })();
  return sheets;
}

export class Gloves {
  // under: a layer beneath the Dial and the cards, for the shadows (they fall on the table only).
  constructor(root, table, dial, { still = false, under = root } = {}) {
    this.table = table;
    this.dialEl = dial;
    this.still = still;
    this.speed = 1;
    const layer = (cls, parent) => {
      const e = document.createElement("div");
      e.className = cls;
      const cv = document.createElement("canvas");
      e.append(cv);
      parent.append(e);
      return { el: e, cv, ctx: cv.getContext("2d") };
    };
    this.g = table.seats.map((_, i) => {
      const shadow = layer("glove-shadow", under), hand = layer("glove", root);
      const h = table.home(i);
      return { i, hand, shadow, x: h.x, y: h.y, rot: this.homeRot(i), sc: this.mini(), dip: 0, dipShown: 0,
        out: false, theta: null, anim: null,
        vx: 0, vy: 0, ax: 0, ay: 0, px: h.x, py: h.y, swing: 0, swingV: 0, give: 0, giveV: 0, stopUntil: 0, mirror: table.zones[i].sx < 0 ? -1 : 1, lag: 2 + (i % 2),
        pose: "idle", f: 0, fs: 0, queue: [], drawn: "", gripK: 0, gesture: 0 };
    });
    this.sheet = null;
    this.ready = loadSheets().then((s) => { this.sheet = s; }, (err) => console.warn("[demo] glove art didn't load", err));
    this.clock = 0;
    this.stepN = 0;
    this.running = true;
    let last = performance.now();
    const tick = (now) => {
      if (!this.running) return;
      this.clock += (now - last) * this.speed;
      last = now;
      this.frame(now);
      requestAnimationFrame(tick);
    };
    requestAnimationFrame(tick);
  }
  destroy() { this.running = false; }
  ms(t) { return this.still ? 0 : t / this.speed; }

  // ---------------------------------------------------------------- geometry
  // The Dial's box, read once per frame: reading it between the per-glove style writes
  // would force a style recalc for every glove.
  rect() { return (this.box ??= this.dialEl.getBoundingClientRect()); }
  logical(lx, ly) { const r = this.rect(); return { x: r.left + (lx / L) * r.width, y: r.top + (ly / L) * r.height }; }
  device([dx, dy]) { return this.logical(SCREEN0 + (dx + 0.5) / 2, SCREEN0 + (dy + 0.5) / 2); }
  center() { const r = this.rect(); return { x: r.left + r.width / 2, y: r.top + r.height / 2 }; }
  // px per glove unit (3 units per art pixel). At home the glove's pixels are the cards' pixels;
  // up at the Dial it's about half the Dial across.
  mini() { return (this.table.cw * 1.25) / 60; }
  big() { return this.rect().width / 130; }
  // 0 = hovering at the table, 1 = up at the top of the Dial
  height(g) { const m = this.mini(); return clamp01((g.sc - m) / (this.big() - m)); }
  homeRot(i) { const z = this.table.zones[i]; return Math.atan2(-z.sy, -z.sx) + Math.PI; }  // pointing at the Dial
  seatAngle(i) { return ((-45 + 90 * i) * Math.PI) / 180; }

  // ---------------------------------------------------------------- poses
  // Ask for a pose. It shows `lag` 24 fps frames later (the fingers follow the palm), unless
  // now. at: hold that frame instead of playing.
  setPose(g, pose, { at = null, now = false } = {}) {
    const req = { pose, at, due: this.stepN + (now || this.still ? 0 : g.lag) };
    g.queue = g.queue.filter((q) => q.due < req.due);
    g.queue.push(req);
    if (req.due <= this.stepN) this.applyPose(g);
  }
  applyPose(g) {
    while (g.queue.length && g.queue[0].due <= this.stepN) {
      const { pose, at } = g.queue.shift();
      const p = this.sheet?.meta.poses[pose];
      g.pose = pose;
      g.hold = at != null;
      // reduced motion: no stepping, so show the pose's key frame (a one-shot's last)
      g.f = at ?? (this.still && p && p.loop == null ? p.n - 1 : 0);
      g.fs = p?.steps ?? 1;
    }
  }
  step(g) {
    this.applyPose(g);
    const p = this.sheet?.meta.poses[g.pose];
    if (!p || g.hold || this.still || --g.fs > 0) return;
    g.fs = p.steps;
    if (g.f < p.n - 1) g.f++;
    else if (p.loop != null) g.f = p.loop;
  }
  // Draw the current frame into the glove's canvas and a dark copy into its shadow's,
  // only when it changes. Units: 1 glove unit = 1 CSS px before the element's scale.
  paint(g) {
    const s = this.sheet;
    if (!s) return;
    const key = `${g.pose} ${g.f}`;
    if (key === g.drawn) return;
    const { cell } = s.meta, u = cell.scale, pose = s.meta.poses[g.pose], hot = pose.hot[g.f];
    for (const [k, l] of [["hand", g.hand], ["shadow", g.shadow]]) {
      if (!g.drawn) {
        l.cv.width = cell.w * u * BACKING;
        l.cv.height = cell.h * u * BACKING;
        l.cv.style.width = `${cell.w * u}px`;
        l.cv.style.height = `${cell.h * u}px`;
      }
      l.cv.style.left = `${-hot[0] * u}px`;
      l.cv.style.top = `${-hot[1] * u}px`;
      const x = l.ctx;
      x.imageSmoothingEnabled = false;
      x.globalCompositeOperation = "source-over";
      x.clearRect(0, 0, l.cv.width, l.cv.height);
      x.drawImage(s.seats[g.i], g.f * cell.w, pose.y, cell.w, cell.h, 0, 0, l.cv.width, l.cv.height);
      if (k === "shadow") { x.globalCompositeOperation = "source-in"; x.fillStyle = "#0d0a14"; x.fillRect(0, 0, l.cv.width, l.cv.height); }
    }
    g.drawn = key;
  }

  // ---------------------------------------------------------------- motion
  // Tween one glove to {x, y, rot, sc}. path: "arc" curves around the Dial (the swoop).
  move(g, to, ms, { path = "line", ease = heavy } = {}) {
    const from = { x: g.x, y: g.y, rot: g.rot, sc: g.sc };
    const dur = this.ms(ms);
    const c = this.center();
    let c1, c2;
    if (path === "arc") {  // control points pushed outward from the Dial centre
      const push = (p, k) => { const dx = p.x - c.x, dy = p.y - c.y, d = Math.hypot(dx, dy) || 1; return { x: p.x + (dx / d) * k, y: p.y + (dy / d) * k }; };
      const k = this.rect().width * 0.45;
      c1 = push({ x: from.x + (to.x - from.x) * 0.3, y: from.y + (to.y - from.y) * 0.3 }, k);
      c2 = push({ x: from.x + (to.x - from.x) * 0.7, y: from.y + (to.y - from.y) * 0.7 }, k);
    }
    const dRot = angDiff(from.rot, to.rot ?? from.rot);
    g.anim?.done();  // a new move takes over; whoever awaited the old one carries on
    return new Promise((done) => {
      if (!dur) { Object.assign(g, to); g.anim = null; done(); return; }
      g.anim = { t0: performance.now(), dur, step: (t) => {
        const e = ease(t), u = 1 - e;
        if (c1) {
          const b = (a0, a1, a2, a3) => u * u * u * a0 + 3 * u * u * e * a1 + 3 * u * e * e * a2 + e * e * e * a3;
          g.x = b(from.x, c1.x, c2.x, to.x);
          g.y = b(from.y, c1.y, c2.y, to.y);
        } else if (to.x != null) { g.x = from.x + (to.x - from.x) * e; g.y = from.y + (to.y - from.y) * e; }
        g.rot = from.rot + dRot * Math.min(1, e);
        if (to.sc != null) g.sc = from.sc + (to.sc - from.sc) * Math.min(1, t * 1.4);
      }, done };
    });
  }
  async swoopIn(i) {
    const g = this.g[i];
    if (g.out) return;
    g.out = true;
    g.theta = null;
    const id = ++g.gesture;
    this.setPose(g, "idle");
    // anticipation: a short dip back toward the table
    const back = { x: g.x - Math.cos(g.rot) * 22, y: g.y - Math.sin(g.rot) * 22, sc: this.mini() * 0.82 };
    await this.move(g, back, 130, { ease: easeInOut });
    if (g.gesture !== id) return;  // sent home mid wind-up: don't climb back up over the swoop out
    const c = this.center(), a = this.seatAngle(i), r = this.rect().width * 0.36;
    await this.move(g, { x: c.x + Math.cos(a) * r, y: c.y + Math.sin(a) * r, rot: a + Math.PI, sc: this.big() }, 450, { path: "arc" });
  }
  async swoopOut(i) {
    const g = this.g[i];
    if (!g.out) return;
    g.out = false;
    g.gesture++;
    this.setPose(g, "wave", { now: true });  // a little wave on the way home
    const h = this.table.home(i);
    await this.move(g, { ...h, rot: this.homeRot(i), sc: this.mini() }, 340, { path: "arc", ease: (t) => t * t * (2.2 * t - 1.2) });
    if (g.out) return;
    this.thud(g, 0.16);
    this.setPose(g, "idle");
  }
  // A gesture: stand the hand up, play the pose, then go back to what it was doing. The
  // driver always wins: a swoop or a reach cancels it.
  async gesture(i, pose, ms, { force = false } = {}) {
    const g = this.g[i];
    if (!force && (g.out || g.anim)) return;
    const id = ++g.gesture, r0 = g.rot;
    await this.move(g, { rot: -Math.PI / 2 }, 220, { ease: settle });
    if (g.gesture !== id) return;
    this.setPose(g, pose, { now: true });
    await sleep(ms / this.speed);
    if (g.gesture !== id) return;
    this.setPose(g, "idle");
    await this.move(g, { rot: r0 }, 160, { ease: easeInOut });
  }
  thumbsUp(i) { return this.gesture(i, "thumbs", 900); }
  fistShake(i) { return this.gesture(i, "fist", 800); }
  wave(i) { return this.gesture(i, "wave", 650, { force: true }); }
  // Victory: the winner's glove rises up beside the Dial and gives it a big thumbs up.
  async cheer(i) {
    const g = this.g[i];
    if (g.out) return;
    g.out = true;
    const id = ++g.gesture;
    // upright, the hand hangs below its hotspot: lift it so it stands clear of the bezel
    const c = this.center(), a = this.seatAngle(i), w = this.rect().width;
    this.setPose(g, "idle");
    await this.move(g, { x: c.x + Math.cos(a) * w * 0.74, y: c.y + Math.sin(a) * w * 0.74 - w * 0.16, rot: -Math.PI / 2, sc: this.big() }, 520, { path: "arc" });
    if (g.gesture !== id) return;
    this.setPose(g, "thumbs", { now: true });
    await sleep(2600 / this.speed);
    if (g.gesture === id) await this.swoopOut(i);
  }
  // Push in along the pointing direction and land on the Dial: a hit-stop (everything holds for
  // a beat), then the hand squashes and the Dial gives a little. Returns the lift-off.
  async press(g, depth = 7, ms = 90, { nudge = 0 } = {}) {
    const dx = Math.cos(g.rot) * depth, dy = Math.sin(g.rot) * depth;
    const base = { x: g.x, y: g.y };
    g.dip = 1;  // down onto the Dial: closer to its shadow
    await this.move(g, { x: base.x + dx, y: base.y + dy }, ms, { ease: easeIn });
    this.thud(g, 0.18, 45);
    if (nudge && !this.still) this.nudgeDial(nudge);
    await sleep(this.ms(45));
    return async () => {
      g.dip = 0;
      if (nudge) this.nudgeDial(0);
      await this.move(g, base, ms * 1.3, { ease: (t) => 1 - (1 - t) ** 2 * (1 + 0.6 * t) });
    };
  }
  // Squash the hand along its pointing axis and let it wobble back; stop = hit-stop ms first.
  thud(g, amt, stop = 0) {
    if (this.still) return;
    g.give = amt;
    g.giveV = 0;
    g.stopUntil = performance.now() + stop;
  }
  // A screen tap doesn't sink the Dial the way the button does (index.html's .down), so the
  // finger shoves it a couple of pixels itself.
  nudgeDial(px) {
    if (this.dialEl.classList.contains("down")) return;
    if (px) this.dialEl.style.setProperty("--sink", `${px}px`);
    else this.dialEl.style.removeProperty("--sink");
  }
  frame(now) {
    this.box = null;
    const steps = Math.floor(this.clock / STEP) - this.stepN;
    for (let k = 0; k < Math.min(steps, 4); ++k) { this.stepN++; for (const g of this.g) this.step(g); }
    this.stepN += Math.max(0, steps - 4);
    const w = this.rect().width;
    for (const g of this.g) {
      if (g.anim) {
        const t = Math.min(1, (now - g.anim.t0) / g.anim.dur);
        g.anim.step(t);
        if (t >= 1) { const d = g.anim.done; g.anim = null; d(); }
      }
      // Nothing should leave a glove big at the Dial unless it's working it; if a move got
      // cut off, send it home.
      if (!g.out && !g.anim && g.sc > this.mini() * 1.3) { g.out = true; this.swoopOut(g.i); }
      this.paint(g);
      this.weigh(g, now);
      // hovering at home: a slow, heavy bob, stepped at 24 fps like the poses
      const bob = !g.out && !g.anim && !this.still ? Math.sin(Math.floor(now / STEP) / 9 + g.i) * 1.5 : 0;
      // squash: the give from a landing, stretched a touch along the pointing axis at speed
      const sq = -g.give + Math.min(0.1, Math.hypot(g.vx, g.vy) * 0.05);
      const sx = g.sc * (1 + sq), sy = g.sc * (1 - sq * 0.7) * g.mirror;
      const xf = (x, y, a, kx, ky) => `translate(${x.toFixed(1)}px, ${y.toFixed(1)}px) rotate(${a.toFixed(3)}rad) scale(${kx.toFixed(3)}, ${ky.toFixed(3)})`;
      g.hand.el.style.transform = xf(g.x, g.y + bob, g.rot + g.swing, sx, sy);
      // The shadow on the table: the higher the hand, the further it falls (light from the
      // top left) and the bigger and fainter it gets, though it grows slower than the hand.
      g.dipShown += (g.dip - g.dipShown) * (this.still ? 1 : 0.35);
      const h = Math.max(0, this.height(g) - 0.22 * g.dipShown), m = this.mini();
      const off = 7 - bob + h * w * 0.5, ssc = m + (g.sc - m) * 0.62;
      g.shadow.el.style.transform = xf(g.x + off * 0.8, g.y + off * 0.6, g.rot + g.swing, ssc * (1 + sq), ssc * (1 - sq * 0.7) * g.mirror);
      g.shadow.el.style.opacity = (0.62 - 0.17 * h).toFixed(2);
    }
  }

  // The weight. The fingertip (the hotspot) goes exactly where the motion says; the palm behind
  // it is a damped pendulum, so when the tip speeds up or brakes sideways the palm lags and
  // swings. give is a stiff spring for the squash after a landing, held still during a hit-stop.
  weigh(g, now) {
    const dt = Math.min(50, now - (g.t ?? now)) || 0;
    g.t = now;
    if (this.still || !dt) { g.swing = g.give = 0; g.px = g.x; g.py = g.y; return; }
    const vx = (g.x - g.px) / dt, vy = (g.y - g.py) / dt;
    g.px = g.x; g.py = g.y;
    if (Math.hypot(vx, vy) > 8) { g.vx = g.vy = g.ax = g.ay = 0; return; }  // a jump (resize), not motion
    g.ax += ((vx - g.vx) / dt - g.ax) * 0.15;  // frame-to-frame acceleration is noisy
    g.ay += ((vy - g.vy) / dt - g.ay) * 0.15;
    g.vx += (vx - g.vx) * 0.5;
    g.vy += (vy - g.vy) * 0.5;
    // the palm sits behind the tip; acceleration across that line swings it the other way
    const rx = -Math.cos(g.rot), ry = -Math.sin(g.rot);
    const pull = 0.28 * Math.tanh((g.ax * ry - g.ay * rx) * 80);
    for (let left = dt; left > 0; left -= 8) {  // substeps keep the springs stable on a slow frame
      const h = Math.min(8, left);
      g.swingV += (2.6e-4 * (pull - g.swing) - 0.018 * g.swingV) * h;  // ~390 ms period, damped (zeta 0.55)
      g.swing += g.swingV * h;
      if (now >= g.stopUntil) {
        g.giveV += (-2e-3 * g.give - 0.026 * g.giveV) * h;
        g.give += g.giveV * h;
      }
    }
  }

  // ---------------------------------------------------------------- driver hooks
  // The driver awaits reach() before each input lands and lift() after; tick() on each detent.
  hooks(i) {
    const g = this.g[i];
    let release = null;
    // Done with the Dial for now (the Dial is animating, or the driver is waiting on it): go
    // home rather than hover there. The next input brings the hand back.
    const idle = (ms) => {
      clearTimeout(g.idle);
      g.idle = setTimeout(() => { if (g.out && !g.anim && !release) this.swoopOut(i); }, this.ms(ms));
    };
    return {
      reach: async (input) => {
        clearTimeout(g.idle);
        if (!g.out) await this.swoopIn(i);
        g.gesture++;
        const sc = this.big();
        if (input.kind === "tap") {
          // In from outside the ring, pointing at the centre: the hand covers bezel, not screen.
          const t = this.device(input.at), c = this.center();
          const off = Math.hypot(t.x - c.x, t.y - c.y) > this.rect().width * 0.08;
          const from = off ? c : this.table.plateXY(i);
          const rot = Math.atan2(t.y - from.y, t.x - from.x) + (off ? Math.PI : 0);
          if (g.pose !== "point") this.setPose(g, "point");
          await this.move(g, { x: t.x - Math.cos(rot) * 10, y: t.y - Math.sin(rot) * 10, rot, sc }, 210);
          this.setPose(g, "tap");
          release = await this.press(g, 10, 70, { nudge: 2 });
        } else if (input.kind === "press" || input.kind === "hold") {
          // flat palm on the bezel's bottom edge
          const t = this.logical(84, PRESS_Y + 4);
          g.theta = null;
          this.setPose(g, "press", { at: 0 });
          await this.move(g, { x: t.x, y: t.y + 12, rot: -Math.PI / 2, sc }, 220);
          this.setPose(g, input.kind);
          release = await this.press(g, 12, 80);
          if (input.kind === "hold") this.holdWiggle(g, input.ms);
        } else if (input.kind === "turn") {
          // thumb and finger pinch the knurl; one grip frame per detent
          if (g.theta == null) g.theta = this.seatAngle(i);
          this.setPose(g, "grip", { at: ((g.gripK % 4) + 4) % 4 });
          await this.move(g, this.gripPoint(g.theta, sc), 210);
        }
      },
      tick: ({ dir }) => {
        g.theta += (dir * 15 * Math.PI) / 180;  // one knurl block per detent, as the page bezel draws it
        g.gripK += dir;
        this.setPose(g, "grip", { at: ((g.gripK % 4) + 4) % 4, now: true });
        this.move(g, this.gripPoint(g.theta, this.big()), 70, { ease: (t) => t ** 2.5 });  // strain, then it gives
        this.thud(g, 0.05);
      },
      lift: async (input) => {
        if (release) { await release(); release = null; }
        if (input?.kind === "tap") this.setPose(g, "point", { at: 3 });
        else if (input?.kind === "press" || input?.kind === "hold") this.setPose(g, "press", { at: 3 });  // the rebound
        idle(600);
      },
      wait: async ({ ms }) => {
        clearTimeout(g.idle);
        if (g.out) this.swoopOut(i);
        await sleep(ms);
      },
    };
  }
  gripPoint(theta, sc) {
    const c = this.center(), r = (this.rect().width / L) * GRIP_R;
    return { x: c.x + Math.cos(theta) * r, y: c.y + Math.sin(theta) * r, rot: theta + Math.PI, sc };
  }
  holdWiggle(g, ms) {
    if (this.still) return;
    const t0 = performance.now(), base = g.rot;
    const id = setInterval(() => {
      const t = performance.now() - t0;
      if (t > ms) { clearInterval(id); g.rot = base; return; }
      g.rot = base + Math.sin(t / 50) * 0.03 * Math.min(1, t / 300);
    }, 16);
  }
}
