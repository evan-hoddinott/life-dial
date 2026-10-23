// The table around the Dial: four zones at the same angles as the Dial's seats, mini cards
// that follow the engine's state, and the juice for each event (docs/DEMO_GAME.md §3).
//
// Cards are DOM elements moved by transform each frame. After every op the table reconciles
// its cards with the engine's snapshot: a card that leaves one zone and shows up in another
// (hand -> stack -> battlefield) is the same element and flies there; new ones come off the
// library (or out of the card that made them); ones that cease to exist dissolve.

import { parseCost } from "./engine.js";

const SEAT_COLORS = [  // firmware SEAT_RAMP 0..3 (palette.lua R, U, G, W): dark, mid, light
  ["#7a1c2a", "#c8323c", "#ff9a7a"], ["#1a4a80", "#2a7fd4", "#a8e4ff"],
  ["#1d5a35", "#2f9a4a", "#c0f08a"], ["#9a5f12", "#e8a020", "#fff2b0"],
];
export const seatColor = (i, shade = 1) => SEAT_COLORS[i][shade];

const sleep = (ms) => new Promise((ok) => setTimeout(ok, ms));
const lerp = (a, b, t) => a + (b - a) * t;
const easeOutBack = (t) => 1 + 2.2 * (t - 1) ** 3 + 1.2 * (t - 1) ** 2;
const ZONE_PICK = ["stack", "reveal", "hand", "command", "graveyard", "exile", "bf"];

export class Table {
  constructor(root, cards, seats, { art, dial, still = false, onHover } = {}) {
    this.root = root;
    this.cards = cards;
    this.art = art;  // card_art.json: where each card's face and zoom art sit in card_art.png
    this.atlas = new Image();
    this.atlas.src = new URL("./card_art.png", import.meta.url);
    root.style.setProperty("--atlas-w", art.size[0]);
    this.seats = seats;
    this.dial = dial;
    this.still = still;
    this.onHover = onHover;
    this.speed = 1;
    this.objs = [];
    this.burns = [];
    this.snap = null;
    this.layer = el("div", "layer");
    // Arrows are drawn in art pixels on a screen-sized canvas the CSS scales up crisply.
    this.pix = el("canvas", "layer pix");
    this.pctx = this.pix.getContext("2d");
    this.arrows = [];
    this.fx = el("div", "layer");
    root.append(this.layer, this.pix, this.fx);
    this.zoomEl = el("div", "zoom");
    this.zoomEl.hidden = true;
    this.hoverEl = el("div", "zoom hover");
    this.hoverEl.hidden = true;
    this.fx.append(this.zoomEl, this.hoverEl);
    this.plates = seats.map((s, i) => {
      const p = el("div", "plate");
      p.style.setProperty("--c2", seatColor(i, 1));
      p.style.setProperty("--c3", seatColor(i, 2));
      p.innerHTML = `<div class="pn"></div><div class="pc"></div><div class="pp"></div>`;
      p.querySelector(".pn").textContent = s.name;
      p.querySelector(".pc").textContent = s.commander;
      p.querySelector(".pp").textContent = s.plan;
      this.layer.append(p);
      return p;
    });
    this.libs = seats.map(() => this.cardEl({ back: true }));
    this.libN = seats.map(() => { const n = el("div", "pile-n"); this.layer.append(n); return n; });
    this.pools = seats.map(() => { const n = el("div", "pile-n pool"); n.style.color = "#ffd24a"; this.layer.append(n); return n; });
    this.crown = pixelCrown();
    this.crown.style.opacity = 0;
    this.fx.append(this.crown);
    this.crownAt = null;
    this.measure();
    this.onResize = () => { this.measure(); if (this.snap) this.place(this.snap); };
    addEventListener("resize", this.onResize);
    this.running = true;
    const tick = (now) => { if (!this.running) return; this.frame(now); requestAnimationFrame(tick); };
    requestAnimationFrame(tick);
  }
  destroy() {
    this.running = false;
    removeEventListener("resize", this.onResize);
    this.root.replaceChildren();
  }
  ms(t) { return this.still ? 0 : t / this.speed; }
  wait(t) { return t ? sleep(this.ms(t)) : Promise.resolve(); }

  // ---------------------------------------------------------------- geometry
  measure() {
    const W = innerWidth, H = innerHeight, d = this.dial.getBoundingClientRect();
    const cx = d.left + d.width / 2, cy = d.top + d.height / 2, R = d.width / 2;
    this.phone = W <= 820;
    let S;
    // Phones: a 2x2 grid of zones between the caption and the Dial.
    const hud = this.root.querySelector(".hud.top");
    // Offset geometry excludes the intro slide, so nameplates stay below the HUD.
    this.top = (hud?.offsetHeight ? hud.offsetTop + hud.offsetHeight : 64) + 24;
    if (this.phone) {
      const cellW = (W - 24) / 2, cellH = (d.top - 10 - this.top) / 2;
      S = Math.max(1, Math.min(2, Math.floor(Math.min(cellW / (16 * 5), cellH / (22 * 3.3)))));
    } else {
      const zoneW = (W - 2 * R * 0.94) / 2 - 24, zoneH = H / 2 - 16;
      S = Math.max(1, Math.min(4, Math.floor(Math.min(zoneW / (16 * 9.5), zoneH / (22 * 4.1)))));
    }
    this.S = S;
    this.cw = 16 * S;
    this.ch = 22 * S;
    this.root.style.setProperty("--S", `${S}px`);
    this.root.classList.toggle("small", S < 3);
    this.geo = { W, H, cx, cy, R, d };
    this.zones = this.seats.map((_, i) => this.zoneBox(i));
    if (!this.zoomEl.hidden) this.fitZoom(this.zoomEl);
    if (this.hovered) this.hover(this.hovered);
  }
  // Seat i sits at -45 + 90i degrees on the Dial: 0 top-right, 1 bottom-right, 2 bottom-left, 3 top-left.
  zoneBox(i) {
    const { W, H, cx, cy, R, d } = this.geo;
    const sx = i === 0 || i === 1 ? 1 : -1, sy = i === 0 || i === 3 ? -1 : 1;
    if (this.phone) {
      const top = this.top, bottom = d.top - 10, mid = (top + bottom) / 2;
      const x0 = sx > 0 ? W / 2 + 4 : 8, x1 = sx > 0 ? W - 8 : W / 2 - 4;
      const y0 = sy < 0 ? top : mid + 3, y1 = sy < 0 ? mid - 3 : bottom;
      return { i, sx, sy, x0, x1, y0, y1, inner: sx > 0 ? x0 : x1, outer: sx > 0 ? x1 : x0, edge: sy < 0 ? y0 : y1, phone: true };
    }
    const inner = cx + sx * (R * 0.94 + 18), outer = sx > 0 ? W - 14 : 14;
    const y0 = sy < 0 ? 12 : cy + 8, y1 = sy < 0 ? cy - 8 : H - 72;
    return { i, sx, sy, x0: Math.min(inner, outer), x1: Math.max(inner, outer), y0, y1, inner, outer, edge: sy < 0 ? y0 : y1 };
  }
  rowY(z, row) {  // row 0 = outermost (hand, plate), 1 = nonlands, 2 = lands
    const { ch } = this;
    const gaps = z.phone ? [0.62, 1.75, 2.85] : [0.62, 1.95, 3.15];
    const span = z.y1 - z.y0, need = ch * (gaps[2] + 0.55);
    const k = need > span ? span / need : 1;
    return z.edge - z.sy * ch * gaps[row] * k;
  }
  // Lays a row of n slots from `from` toward `to`, squeezing the spacing to fit.
  rowXs(n, from, to, step) {
    if (!n) return [];
    const dir = Math.sign(to - from) || 1, room = Math.abs(to - from) - this.cw;
    const s = n > 1 ? Math.min(step, room / (n - 1)) : 0;
    return Array.from({ length: n }, (_, k) => from + dir * (this.cw / 2 + k * Math.max(s, this.cw * 0.12)));
  }
  plateXY(i) {
    const z = this.zones[i];
    if (z.phone) return { x: Math.round((z.x0 + z.x1) / 2), y: this.rowY(z, 0) };
    const pw = 168;
    return { x: z.inner + z.sx * pw / 2, y: this.rowY(z, 0) };
  }
  // Where a glove waits: beside its plate, toward the Dial.
  home(i) {
    const z = this.zones[i], p = this.plateXY(i);
    return { x: z.inner + z.sx * (z.phone ? 4 : 12), y: p.y - z.sy * this.ch * (z.phone ? 0.5 : 0.75) };
  }
  stackXY(k = 0, n = 1) {
    const { cx, d } = this.geo;
    const y = this.phone ? d.top - this.ch * 0.6 : d.top - this.ch * 0.75;
    return { x: cx + (k - (n - 1) / 2) * this.cw * 0.7, y };
  }

  // ---------------------------------------------------------------- cards
  cardEl(o) {
    const e = el("div", "mc art");
    const face = ([x, y]) => (e.style.backgroundPosition = `calc(var(--S) * ${-x}) calc(var(--S) * ${-y})`);
    if (o.back) {
      e.classList.add("back");
      face(this.art.back);
      this.layer.append(e);
      return e;
    }
    const c = this.cards[o.name];
    if (c.token) e.classList.add("tok");
    face(this.art.cards[o.name].face);
    if (c.power != null) e.innerHTML = '<span class="pt"></span>';
    e.setAttribute("aria-label", o.name);
    e.addEventListener("pointerenter", () => this.hover(o));
    e.addEventListener("pointerleave", () => this.hover(null));
    this.layer.append(e);
    return e;
  }
  hover(o) {
    if (o?.back) o = null;
    this.hovered = o;
    if (!o || !o.el?.isConnected) { this.hoverEl.hidden = true; this.onHover?.(false); return; }
    this.fillZoom(this.hoverEl, o.name, o.pt);
    this.hoverEl.hidden = false;
    const r = o.el.getBoundingClientRect(), w = this.hoverEl.offsetWidth, h = this.hoverEl.offsetHeight;
    const x = r.right + 12 + w < innerWidth ? r.right + 12 : r.left - 12 - w;
    this.hoverEl.style.left = `${Math.round(Math.max(6, Math.min(innerWidth - w - 6, x)))}px`;
    this.hoverEl.style.top = `${Math.round(Math.max(6, Math.min(innerHeight - h - 6, r.top + r.height / 2 - h / 2)))}px`;
    this.onHover?.(true);
  }
  fillZoom(z, name, pt) {
    this.fillCard(z, name, pt);
    this.fitZoom(z);
  }
  fillCard(z, name, pt) {
    const c = this.cards[name];
    z.className = `${z.classList.contains("hover") ? "zoom hover" : "zoom"} c-${frameColor(c)}`;
    const f = FRAME_VARS[frameColor(c)];
    z.style.setProperty("--f1", f[0]); z.style.setProperty("--f2", f[1]); z.style.setProperty("--f3", f[2]);
    z.style.setProperty("--pixel-frame", pixelFrame(f[1], "#1a1426"));
    z.style.setProperty("--inner-frame", pixelFrame(f[2], f[0]));
    z.style.setProperty("--oracle-frame", pixelFrame("#f4f0e6", f[0]));
    const cost = parseCost(c.cost);
    const pips = (cost.generic ? `<i>${cost.generic}</i>` : "") + cost.colored.map((p) => `<b class="p-${p}"></b>`).join("");
    const ptText = pt ? `${pt[0]}/${pt[1]}` : c.power != null ? `${c.power}/${c.toughness}` : "";
    z.innerHTML = `<div class="zh"><span class="zn"></span><span class="zc">${pips}</span></div><div class="za"></div>
      <div class="zt"></div><div class="zo"><span class="ztext"></span>${ptText ? `<span class="zpt">${ptText}</span>` : ""}</div>`;
    z.querySelector(".zn").textContent = c.name;
    z.querySelector(".za").append(this.zoomArt(c.name));
    z.querySelector(".zt").textContent = c.type;
    z.querySelector(".ztext").textContent = c.oracle.replace(/\s*\([^)]*\)/g, "");  // reminder text off, like Arena
  }
  // Every big card is the same size: one art scale, one text size, one height (the tallest
  // card's), picked once per screen size. Text sizes are whole device pixels per font pixel
  // (the font's grid is 8 per em), so it stays crisp at any display scaling.
  cardLayout() {
    const dpr = devicePixelRatio || 1, key = `${innerWidth}x${innerHeight}@${dpr}`;
    if (this.layoutFor?.key === key) return this.layoutFor;
    const probe = this.hoverEl.cloneNode(false);
    probe.className = "zoom hover";
    probe.hidden = false;
    Object.assign(probe.style, { visibility: "hidden", left: "0px", top: "0px", height: "" });
    this.fx.append(probe);
    const maxH = Math.floor(innerHeight * (this.phone ? 0.62 : 0.8)), maxW = Math.min(innerWidth - 24, 360);
    const size = (n) => +(8 * n / dpr).toFixed(3);
    // The cards with the most words decide the height; measuring those few is enough.
    const longest = Object.keys(this.art.cards).sort((a, b) => this.textLen(b) - this.textLen(a)).slice(0, 6);
    const measure = (L) => {
      this.applyLayout(probe, L, 0);
      let h = 0;
      for (const name of longest) { this.fillCard(probe, name); h = Math.max(h, probe.offsetHeight); }
      return h;
    };
    const layout = (s, text, name) => ({ s, w: 24 * s + 30, text, lh: text * 1.5, name, type: text });
    let pick = null;
    // Biggest crisp text (whole device pixels per font pixel, 10-14 CSS px), then of the
    // cards that fit, the one shaped most like a real card (5:7). If none fits (a 1x screen
    // only has 8 or 16), 12 px it is.
    const shape = (L) => Math.abs(L.w / L.h - 5 / 7);
    for (let n = Math.floor(14 * dpr / 8); n >= 1 && size(n) >= 10 && !pick; --n) {
      for (let s = 5; 24 * s + 30 <= maxW && s <= 13; ++s) {
        const L = layout(s, size(n), size(n + 1)), h = measure(L);
        if (h <= maxH && (!pick || shape({ ...L, h }) < shape(pick))) pick = { ...L, h };
      }
    }
    if (!pick) {
      for (let s = 5; 24 * s + 30 <= maxW && s <= 13; ++s) {
        const L = layout(s, 12, 16), h = measure(L);
        if (!pick || (h <= maxH ? pick.h > maxH || shape({ ...L, h }) < shape(pick) : h < pick.h)) pick = { ...L, h };
      }
    }
    probe.remove();
    return (this.layoutFor = { key, ...pick });
  }
  textLen(name) { const c = this.cards[name]; return c.oracle.replace(/\s*\([^)]*\)/g, "").length + c.name.length + c.type.length; }
  applyLayout(z, L, h) {
    z.style.setProperty("--art-scale", L.s);
    z.style.setProperty("--oracle-size", `${L.text}px`);
    z.style.setProperty("--oracle-lh", `${L.lh}px`);
    z.style.setProperty("--name-size", `${L.name}px`);
    z.style.setProperty("--type-size", `${L.type}px`);
    z.style.width = `${L.w}px`;
    z.style.height = h ? `${h}px` : "";
  }
  fitZoom(z) {
    const L = this.cardLayout();
    this.applyLayout(z, L, L.h);
    if (!z.classList.contains("hover")) {
      z.style.left = `${Math.round((innerWidth - L.w) / 2)}px`;
      z.style.top = `${Math.max(12, Math.round((innerHeight - L.h) / 2))}px`;
    }
  }
  // The card's art at 24x16, cut from the atlas onto a canvas the CSS scales up crisply.
  zoomArt(name) {
    const [x, y] = this.art.cards[name].art, [w, h] = this.art.art;
    const cv = document.createElement("canvas");
    cv.width = w; cv.height = h;
    const draw = () => cv.getContext("2d").drawImage(this.atlas, x, y, w, h, 0, 0, w, h);
    if (this.atlas.complete) draw(); else this.atlas.addEventListener("load", draw, { once: true });
    return cv;
  }
  async zoom(name, hold, { nope = false } = {}) {
    const z = this.zoomEl;
    this.fillZoom(z, name);
    z.hidden = false;
    if (!this.still) { z.classList.remove("pop", "nope"); void z.offsetWidth; z.classList.add(nope ? "nope" : "pop"); }
    await this.wait(hold);
  }
  unzoom() { this.zoomEl.hidden = true; }

  // ---------------------------------------------------------------- reconcile with the engine
  desired(snap) {
    const out = [];
    for (const s of snap.seats) {
      const z = this.zones[s.i];
      // hand
      const handFrom = z.inner + z.sx * ((z.phone ? 70 : 168) + this.cw * 0.3);
      const handTo = z.outer;
      const hy = this.rowY(z, 0);
      const hxs = this.rowXs(s.hand.length, handFrom, handTo, this.cw * 0.92);
      s.hand.forEach((name, k) => {
        const fan = s.hand.length > 1 ? (k / (s.hand.length - 1) - 0.5) : 0;
        out.push({ seat: s.i, zone: "hand", name, x: hxs[k], y: hy + Math.abs(fan) * this.S * 3 * -z.sy * -1, r: fan * 0.12 * z.sx, s: z.phone ? 0.0001 : 1, z: 20 + k });
      });
      // command zone + piles, between the plate and the hand
      const cmdX = z.outer - z.sx * this.cw * 0.6, cmdY = this.rowY(z, 1);
      s.command.forEach((name) => out.push({ seat: s.i, zone: "command", name, x: cmdX, y: cmdY, r: 0, s: 1, z: 10 }));
      this.slot(s.i, "cmd", cmdX, cmdY, s.command.length ? "" : "CMDR", s.tax);
      const pileY = this.rowY(z, 2), gyX = z.outer - z.sx * this.cw * 0.6, libX = gyX - z.sx * this.cw * 1.2;
      this.pileXY = this.pileXY || [];
      this.pileXY[s.i] = { lib: { x: libX, y: pileY }, gy: { x: gyX, y: pileY } };
      s.graveyard.forEach((name, k) => out.push({ seat: s.i, zone: "graveyard", name, x: gyX + k * 0.6, y: pileY - k * 0.6, r: (k % 3 - 1) * 0.03, s: 0.9, z: 5 + k }));
      s.exile.forEach((name, k) => out.push({ seat: s.i, zone: "exile", name, x: gyX, y: pileY, r: 0.1, s: 0.8, z: 4 + k }));
      // battlefield: nonlands row, lands row; auras and equipment tuck behind what they're on
      const nonlands = s.battlefield.filter((p) => !this.cards[p.name].type.includes("Land") && !p.attachedTo);
      const order = (p) => (this.cards[p.name].type.includes("Creature") ? (p.token ? 1 : 0) : p.token ? 3 : 2);
      nonlands.sort((a, b) => order(a) - order(b) || (a.token && b.token ? a.name.localeCompare(b.name) : 0));
      const lands = s.battlefield.filter((p) => this.cards[p.name].type.includes("Land")).sort((a, b) => a.name.localeCompare(b.name));
      const bfScale = z.phone ? 1 : 1.12, landScale = z.phone ? 0.9 : 0.92;
      // Slots: one per card, but a big pile of the same token shares its third slot.
      const slotOf = [], seen = {};
      let slots = 0;
      for (const p of nonlands) {
        const n = p.token ? (seen[p.name] = (seen[p.name] || 0) + 1) : 1;
        slotOf.push(p.token && n > 3 ? slotOf[slotOf.length - 1] : slots++);
      }
      const nx = this.rowXs(slots, z.inner, z.outer - z.sx * this.cw * 1.3, this.cw * bfScale * 1.12);
      const ny = this.rowY(z, 1);
      const where = {};
      nonlands.forEach((p, k) => {
        const n = p.token ? nonlands.slice(0, k + 1).filter((q) => q.name === p.name).length : 1;
        const extra = Math.max(0, n - 3), total = p.token ? nonlands.filter((q) => q.name === p.name).length : 1;
        const x = nx[slotOf[k]] - z.sx * extra * this.S * 0.4, y = ny - extra * this.S * 0.9;  // the pile grows up, not off the table
        where[p.key] = { x, y };
        out.push({ seat: s.i, zone: "bf", key: p.key, name: p.name, tapped: p.tapped, pt: p.pt, token: p.token,
          count: total > 3 && n === total ? total : 0, x, y, r: p.tapped ? Math.PI / 2 : 0, s: bfScale, z: 40 + k * 2 });
      });
      // Auras and equipment peek out above and behind what they're attached to.
      const stacked = {};
      s.battlefield.filter((p) => p.attachedTo).forEach((p) => {
        const host = where[p.attachedTo] || { x: z.inner, y: ny }, k = (stacked[p.attachedTo] = (stacked[p.attachedTo] || 0) + 1);
        out.push({ seat: s.i, zone: "bf", key: p.key, name: p.name, tapped: p.tapped, x: host.x - z.sx * this.S * 3 * k, y: host.y - this.S * 6 * k,
          r: -0.08 * k * z.sx, s: bfScale * 0.94, z: 39 - k });
      });
      const lx = this.rowXs(lands.length, z.inner, z.outer - z.sx * this.cw * 2.5, this.cw * landScale * 0.78);
      const ly = this.rowY(z, 2);
      lands.forEach((p, k) => out.push({ seat: s.i, zone: "bf", key: p.key, name: p.name, tapped: p.tapped,
        x: lx[k], y: ly, r: p.tapped ? Math.PI / 2 : 0, s: landScale, z: 30 + k }));
    }
    snap.stack.forEach((it, k) => {
      const p = this.stackXY(k, snap.stack.length);
      out.push({ seat: it.seat, zone: "stack", name: it.name, x: p.x + k * this.S * 3, y: p.y + k * this.S * 3, r: (k % 2 ? 0.05 : -0.04), s: 1.2, z: 80 + k });
    });
    if (this.revealing) out.push(...this.revealSlots());
    return out;
  }
  slot(i, kind, x, y, label, tax) {
    this.slots ??= {};
    const id = `${i}:${kind}`;
    let e = this.slots[id];
    if (!e) {
      e = el("div", "mc slot");
      e.innerHTML = `<span class="ab"></span><span class="badge-n" hidden></span>`;
      this.layer.append(e);
      this.slots[id] = e;
    }
    e.querySelector(".ab").textContent = label;
    const b = e.querySelector(".badge-n");
    b.hidden = !tax;
    b.textContent = `+${tax}`;
    e.style.transform = `translate(${Math.round(x)}px, ${Math.round(y)}px)`;
    e.classList.toggle("filled", !label);  // the commander is home: the slot only carries its tax badge, on top
    e.style.zIndex = label ? 1 : 11;
  }
  // Match the engine's zones to the cards on the table. origins: key -> where new tokens come from.
  sync(snap, { origins = {} } = {}) {
    this.snap = snap;
    const want = this.desired(snap);
    const free = new Set(this.objs);
    const take = (pred) => { for (const o of free) if (pred(o)) { free.delete(o); return o; } return null; };
    const placed = [];
    const pending = [];
    for (const d of want) {  // 1: the same permanent / the same card in the same zone
      const o = d.zone === "bf"
        ? take((o) => o.zone === "bf" && o.seat === d.seat && o.key === d.key && o.name === d.name)
        : take((o) => o.zone === d.zone && o.seat === d.seat && o.name === d.name);
      if (o) placed.push([o, d]); else pending.push(d);
    }
    const spawned = [];
    for (const d of pending) {  // 2: the same card from another zone (it moved); 3: a new one
      let o = null;
      for (const zone of ZONE_PICK) if ((o = take((x) => x.zone === zone && x.seat === d.seat && x.name === d.name &&
        (!x.revealTo || x.revealTo === d.zone) && !(x.token && zone !== "bf")))) break;
      if (o) {
        const burn = (o.zone === "bf" && ["graveyard", "exile", "command"].includes(d.zone)) ||
          (o.zone === "stack" && o.el.classList.contains("cracked"));
        if (burn) this.dissolve(o);
        this.flyTo(o, d);
        if (burn && o.tween) { o.tween.t0 += this.ms(600); o.el.style.visibility = "hidden"; }
        o.el.classList.remove("cracked");
        delete o.revealTo;
        placed.push([o, d]); continue;
      }
      o = { name: d.name, seat: d.seat, x: 0, y: 0, r: 0, s: 0.4 };
      o.el = this.cardEl(o);
      const src = (d.token && origins[d.key] && this.find(d.seat, origins[d.key])) || null;
      const from = src ? { x: src.x, y: src.y } : d.zone === "command" || d.zone === "stack" ? this.plateXY(d.seat) : this.pileXY[d.seat].lib;
      Object.assign(o, from, { r: d.zone === "hand" ? -0.2 * this.zones[d.seat].sx : 0 });
      this.objs.push(o);
      this.flyTo(o, d);
      if (d.zone === "hand" && o.tween) {
        this.face(o, true);
        o.tween.draw = true;
        o.tween.s0 = 0.9;
      }
      placed.push([o, d]);
      spawned.push(o);
    }
    for (const [o, d] of placed) {
      const moved = o.zone && (o.zone !== d.zone || o.seat !== d.seat);
      Object.assign(o, { zone: d.zone, seat: d.seat, key: d.key, token: d.token, pt: d.pt, tapped: d.tapped });
      if (!o.tween || !moved) this.target(o, d);
      o.el.style.zIndex = d.z;
      o.el.classList.toggle("out", !!snap.seats[d.seat].lost);
      let badge = o.el.querySelector(".badge-n");
      if (d.count && !badge) { badge = el("span", "badge-n"); o.el.append(badge); }
      if (badge) { badge.hidden = !d.count; badge.textContent = `×${d.count}`; }
      const ptEl = o.el.querySelector(".pt");
      if (ptEl) {
        const c = this.cards[o.name], pt = d.pt || [+c.power, +c.toughness];
        ptEl.textContent = `${pt[0]}/${pt[1]}`;
        ptEl.className = `pt${pt[0] > +c.power ? " up" : pt[0] < +c.power ? " down" : ""}`;
      }
    }
    for (const o of free) this.vanish(o);  // tokens that ceased to exist, cards of players who left
    // piles and plates
    snap.seats.forEach((s, i) => {
      const lib = this.pileXY[i].lib;
      this.libs[i].style.transform = `translate(${Math.round(lib.x)}px, ${Math.round(lib.y)}px)`;
      this.libs[i].style.zIndex = 3;
      this.libs[i].style.opacity = s.lost ? 0.3 : 1;
      this.libN[i].textContent = s.library;
      centerAt(this.libN[i], lib.x, lib.y - this.zones[i].sy * this.ch * 0.62);
      const pool = s.pool !== "empty" ? `POOL ${s.pool.replace(/([WUBRGC])\1+/g, (run, mana) => `${run.length}${mana}`)}` : "";
      const pp = this.plateXY(i);
      this.pools[i].textContent = pool;
      centerAt(this.pools[i], pp.x, pp.y - this.zones[i].sy * (this.phone ? 22 : 50));
      const p = this.plateXY(i), pl = this.plates[i];
      pl.classList.toggle("turn", snap.active === i && !s.lost && snap.winner < 0);
      pl.classList.toggle("out", s.lost);
      pl.classList.toggle("win", snap.winner === i);
      pl.style.setProperty("--pixel-frame", pixelFrame("#1a1426", pl.classList.contains("turn") || pl.classList.contains("win") ? "#ffd24a" : seatColor(i, 1)));
      centerAt(pl, p.x, p.y);
      for (const line of pl.querySelectorAll(".pc, .pp")) {
        const range = document.createRange();
        range.selectNodeContents(line);
        line.style.textIndent = `${Math.max(0, Math.floor((line.clientWidth - range.getBoundingClientRect().width) / 2))}px`;
      }
    });
    this.moveCrown(snap.monarch);
    return spawned;
  }
  place(snap) {
    this.sync(snap);
    for (const o of this.objs) {
      o.tween = null; this.face(o, false); o.el.style.visibility = "";
      Object.assign(o, { x: o.tx, y: o.ty, r: o.tr, s: o.ts });
    }
  }
  find(seat, key) { return this.objs.find((o) => o.zone === "bf" && o.seat === seat && o.key === key); }
  findStack(name) { return [...this.objs].reverse().find((o) => o.zone === "stack" && o.name === name); }
  target(o, d) { o.tx = d.x; o.ty = d.y; o.tr = d.r; o.ts = d.s; }
  flyTo(o, d, ms = 480) {
    this.face(o, false);
    o.el.style.visibility = "";
    this.target(o, d);
    if (this.still) { o.tween = null; Object.assign(o, { x: d.x, y: d.y, r: d.r, s: d.s }); return; }
    const dist = Math.hypot(d.x - o.x, d.y - o.y);
    o.tween = { x0: o.x, y0: o.y, r0: o.r, s0: o.s, t0: performance.now(), dur: this.ms(ms * Math.min(1.3, 0.6 + dist / 900)), lift: Math.min(140, dist * 0.25) };
  }
  vanish(o) {
    if (this.hovered === o) this.hover(null);  // it won't get a pointerleave once it's gone
    this.objs.splice(this.objs.indexOf(o), 1);
    this.dissolve(o);
    o.el.remove();
  }
  face(o, back) {
    if (o.back === back) return;
    o.back = back;
    const [x, y] = back ? this.art.back : this.art.cards[o.name].face;
    o.el.style.backgroundPosition = `calc(var(--S) * ${-x}) calc(var(--S) * ${-y})`;
    o.el.classList.toggle("back", back);
  }
  // Only departing cards get a tiny canvas: 88 two-pixel blocks, repainted at 24 Hz.
  // Keep the original art in each block until its gold -> orange -> red burn edge passes.
  dissolve(o) {
    if (this.still) return;
    const cv = el("canvas", "mc dissolve"), [w, h] = this.art.face;
    cv.width = w; cv.height = h;
    cv.style.transform = o.el.style.transform;
    cv.style.zIndex = o.el.style.zIndex;
    this.layer.append(cv);
    const blocks = [];
    for (let y = 0; y < h; y += 2) for (let x = 0; x < w; x += 2)
      blocks.push({ x, y, start: Math.floor(Math.random() * 11) });
    const burn = { cv, ctx: cv.getContext("2d"), blocks, face: this.art.cards[o.name].face,
      t0: performance.now(), dur: this.ms(600), step: -1 };
    this.burns.push(burn);
    this.burnFrame(burn, 0);
  }
  burnFrame(b, step) {
    if (b.step === step) return;
    b.step = step;
    const { ctx, cv, face: [sx, sy] } = b;
    ctx.clearRect(0, 0, cv.width, cv.height);
    for (const { x, y, start } of b.blocks) {
      const age = step - start - 1;
      if (age < 0) {
        if (this.atlas.complete && this.atlas.naturalWidth) ctx.drawImage(this.atlas, sx + x, sy + y, 2, 2, x, y, 2, 2);
      } else if (age < 3) {
        ctx.fillStyle = ["#ffd24a", "#ff8a3c", "#c8323c"][age];
        ctx.fillRect(x, y, 2, 2);
      }
    }
  }
  // The event carries the intermediate reveal; the engine snapshot already has the result.
  // Temporary reveal objects join normal reconciliation, including repeated card names.
  revealSlots() {
    const { event: e, split } = this.revealing, center = this.stackXY();
    const step = this.cw * 1.12, gap = split ? this.cw * 0.9 : 0;
    const names = split ? e.piles.flat() : e.cards;
    return names.map((name, k) => ({ seat: e.seat, zone: "reveal", name,
      x: center.x + (k - (names.length - 1) / 2) * step + (split ? (k < e.piles[0].length ? -gap / 2 : gap / 2) : 0),
      y: center.y + this.ch * 1.2, r: 0, s: 1, z: 220 + k }));
  }
  async reveal(e) {
    if (this.still) return;
    this.revealing = { event: e, split: false };
    const shown = this.revealSlots().map((d) => {
      const o = { name: d.name, seat: d.seat, zone: "reveal", ...this.pileXY[d.seat].lib, r: 0, s: 0.9 };
      o.el = this.cardEl(o); o.el.style.zIndex = d.z;
      this.objs.push(o); this.flyTo(o, d, 400);
      return o;
    });
    await this.wait(650);
    if (!this.running) return;
    this.revealing.split = true;
    const free = [...shown];
    for (const [k, d] of this.revealSlots().entries()) {
      const i = free.findIndex((o) => o.name === d.name), o = free.splice(i, 1)[0];
      o.revealTo = (k < e.piles[0].length ? 0 : 1) === e.take ? "hand" : "graveyard";
      this.flyTo(o, d, 400);
      o.tween.lift = 0;
      o.tween.steps = true;
    }
    await this.wait(750);
    this.revealing = null;
  }
  frame(now) {
    this.drawArrows(now);
    for (const b of this.burns) this.burnFrame(b, Math.min(14, Math.floor((now - b.t0) / b.dur * 14)));
    this.burns = this.burns.filter((b) => {
      if (now - b.t0 < b.dur) return true;
      b.cv.remove(); return false;
    });
    for (const o of this.objs) {
      let flip = 1;
      if (o.tween) {
        const tw = o.tween;
        if (now < tw.t0) continue;
        o.el.style.visibility = "";
        let t = tw.dur ? Math.min(1, (now - tw.t0) / tw.dur) : 1;
        if (tw.draw || tw.steps) t = Math.floor(t * 16) / 16;
        const e = tw.draw ? (t < 0.8 ? 0.94 * (1 - (1 - t / 0.8) ** 2) : 0.94 + 0.06 * easeOutBack((t - 0.8) / 0.2)) : easeOutBack(t);
        const mx = (tw.x0 + o.tx) / 2, my = (tw.y0 + o.ty) / 2 - tw.lift;  // arcs, not straight lines
        const u = 1 - e;
        o.x = u * u * tw.x0 + 2 * u * e * mx + e * e * o.tx;
        o.y = u * u * tw.y0 + 2 * u * e * my + e * e * o.ty;
        o.r = lerp(tw.r0, o.tr, Math.min(1, t * 1.6));
        o.s = lerp(tw.s0, o.ts, e) * (1 + Math.sin(t * Math.PI) * 0.18);
        if (tw.draw) {
          // Flip halfway through the flight; a hidden phone hand tucks away only at the end.
          this.face(o, t < 0.5);
          flip = t < 0.25 ? 1 : t < 0.5 ? (0.5 - t) * 4 : t < 0.75 ? (t - 0.5) * 4 : 1;
          const settle = Math.max(0, (t - 0.7) / 0.3);
          o.s = lerp(tw.s0, o.ts, easeOutBack(settle));
          if (o.ts > 0.1) o.s *= 1 + Math.sin(settle * Math.PI * 2) * 0.08 * (1 - settle);
          o.s = Math.max(o.ts < 0.1 ? o.ts : 0.1, o.s);
        }
        if (t >= 1) o.tween = null;
      } else {
        const k = this.still ? 1 : 0.22;
        o.x += (o.tx - o.x) * k; o.y += (o.ty - o.y) * k; o.r += (o.tr - o.r) * k; o.s += (o.ts - o.s) * k;
      }
      // Move the original atlas on whole pixels. Quarter turns preserve the
      // tapped state without resampling the art or its DOM text overlays.
      const bob = this.still ? 0 : Math.round(Math.sin(now / 700) * this.S);
      const lunge = o.lunge ? o.lunge(now) : null;
      const x = Math.round(o.x + (lunge?.x || 0)), y = Math.round(o.y + bob + (lunge?.y || 0));
      const quarter = Math.round(o.r / (Math.PI / 2));
      o.el.classList.toggle("pulse", Boolean(o.pop && o.pop(now) > 1.05));
      o.el.style.visibility = o.s < 0.1 || flip < 0.25 ? "hidden" : "";
      const xf = `translate(${x}px, ${y}px) rotate(${quarter * 90}deg)`;
      if (xf !== o.xf) { o.xf = xf; o.el.style.transform = xf; }  // most cards sit still most frames
    }
    if (this.crownAt) {
      const c = this.crownAt, t = c.dur ? Math.min(1, (now - c.t0) / c.dur) : 1, e = easeOutBack(t);
      const x = lerp(c.x0, c.x1, e), y = lerp(c.y0, c.y1, e) - Math.sin(t * Math.PI) * 60 + (this.still ? 0 : Math.sin(now / 400) * 2);
      this.crown.style.transform = `translate(${Math.round(x)}px, ${Math.round(y)}px)`;
    }
  }

  // ---------------------------------------------------------------- juice
  xy(seat, key) {
    if (key === "plate" || key == null) { const p = this.plateXY(seat); return p; }
    const o = this.find(seat, key);
    return o ? { x: o.tx, y: o.ty } : this.plateXY(seat);
  }
  sticker(at, text, color = "var(--red)", rot) {
    const s = el("div", "sticker");
    s.textContent = text;
    if (this.speed > 1) s.style.animationDuration = `${1 / this.speed}s`;
    // Let CSS resolve var() fallbacks before baking the coloured raster frame.
    s.style.color = color;
    this.fx.append(s);
    s.style.setProperty("--pixel-frame", pixelFrame(getComputedStyle(s).color, "#1a1426"));
    s.style.color = "";
    centerAt(s, at.x, at.y);
    setTimeout(() => s.remove(), this.still ? 400 : 1000 / this.speed + 50);
  }
  flyNumber(from, to, text, kind = "dmg", ms = 650) {
    const f = el("div", `fly ${kind}`);
    f.textContent = text;
    this.fx.append(f);
    const mid = { x: (from.x + to.x) / 2, y: Math.min(from.y, to.y) - 60 };
    const transform = (p) => `translate(${Math.round(p.x - f.offsetWidth / 2)}px, ${Math.round(p.y - f.offsetHeight / 2)}px)`;
    const frames = Array.from({ length: 13 }, (_, k) => {
      const t = k / 12, u = 1 - t;
      return { transform: transform({ x: u * u * from.x + 2 * u * t * mid.x + t * t * to.x,
        y: u * u * from.y + 2 * u * t * mid.y + t * t * to.y }), opacity: k === 0 || k === 12 ? 0 : 1,
        offset: t, easing: "steps(1, end)" };
    });
    const anim = f.animate(frames, { duration: this.ms(ms) || 1 });
    anim.onfinish = () => f.remove();
  }
  puff(at, n = 6) {
    if (this.still) return;
    for (let k = 0; k < n; ++k) {
      const p = el("div", "puff");
      const a = (k / n) * 6.28 + Math.random();
      p.style.transform = `translate(${Math.round(at.x)}px, ${Math.round(at.y)}px)`;
      p.style.setProperty("--dx", `${Math.round(Math.cos(a) * 26 / 6) * 6}px`);
      p.style.setProperty("--dy", `${Math.round((Math.sin(a) * 18 - 10) / 6) * 6}px`);
      this.fx.append(p);
      setTimeout(() => p.remove(), 520);
    }
  }
  pop(o, amt = 0.25, ms = 380) {
    if (!o) return;
    const t0 = performance.now(), dur = this.ms(ms) || 1;
    o.pop = (now) => { const t = (now - t0) / dur; if (t >= 1) { o.pop = null; return 1; } return 1 + Math.sin(t * Math.PI) * amt * (1 - t); };
  }
  glow(o, ms = 600) {
    if (!o) return;
    o.el.classList.add("glow");
    setTimeout(() => o.el.classList.remove("glow"), this.ms(ms) + 30);
  }
  lunge(o, to, ms = 520) {
    if (!o) return;
    const t0 = performance.now(), dur = this.ms(ms) || 1;
    const dx = to.x - o.tx, dy = to.y - o.ty, len = Math.hypot(dx, dy) || 1, reach = Math.min(len * 0.45, 170);
    o.lunge = (now) => {
      const t = (now - t0) / dur;
      if (t >= 1) { o.lunge = null; return null; }
      // tilt back (anticipation), lunge along an arc, settle
      const k = t < 0.22 ? -0.18 * Math.sin((t / 0.22) * Math.PI / 2) : Math.sin(((t - 0.22) / 0.78) * Math.PI) * 1;
      return { x: (dx / len) * reach * k, y: (dy / len) * reach * k - Math.abs(k) * 22, r: t < 0.22 ? -0.15 * (t / 0.22) : 0.12 * k };
    };
  }
  // A targeting arrow: a dashed pixel line arcing from -> to that grows out, marches, and goes.
  arrow(from, to, ms = 900, gold = false) {
    this.arrows.push({ from, to, gold, t0: performance.now(), dur: this.ms(ms) });
  }
  drawArrows(now) {
    const S = this.S, c = this.pctx, W = Math.ceil(innerWidth / S), H = Math.ceil(innerHeight / S);
    if (this.pix.width !== W || this.pix.height !== H) {
      this.pix.width = W; this.pix.height = H;
      this.pix.style.width = `${W * S}px`; this.pix.style.height = `${H * S}px`;
    }
    this.arrows = this.arrows.filter((a) => now - a.t0 < a.dur);
    if (!this.arrows.length && !this.pixDirty) return;
    c.clearRect(0, 0, W, H);
    this.pixDirty = this.arrows.length > 0;
    const march = Math.floor(now / (1000 / 12)) % 7;  // dashes step along at 12 fps
    for (const a of this.arrows) {
      const t = (now - a.t0) / a.dur, grow = this.still ? 1 : Math.min(1, t / 0.25);
      const x0 = a.from.x / S, y0 = a.from.y / S, x2 = a.to.x / S, y2 = a.to.y / S;
      const x1 = (x0 + x2) / 2, y1 = Math.min(y0, y2) - 80 / S;
      const pts = [];
      for (let k = 0, n = Math.ceil(Math.hypot(x2 - x0, y2 - y0) * 1.6); k <= n * grow; ++k) {
        const u = k / n, v = 1 - u;
        pts.push([Math.round(v * v * x0 + 2 * v * u * x1 + u * u * x2), Math.round(v * v * y0 + 2 * v * u * y1 + u * u * y2)]);
      }
      const on = pts.filter((_, k) => (k + 7 - march) % 7 < 4);
      if (grow >= 1) {  // the head: a chevron back along the curve's last direction
        const ang = Math.atan2(y2 - y1, x2 - x1);
        for (const side of [-0.6, 0.6]) for (let k = 0; k <= 5; ++k)
          on.push([Math.round(x2 - Math.cos(ang + side) * k), Math.round(y2 - Math.sin(ang + side) * k)]);
      }
      c.fillStyle = "#0d0a14";
      for (const [x, y] of on) c.fillRect(x - 1, y - 1, 3, 3);
      c.fillStyle = a.gold ? "#ffd24a" : "#ff5a4e";
      for (const [x, y] of on) c.fillRect(x, y, 1, 1);
    }
  }
  moveCrown(seat) {
    if (seat == null || seat < 0) { this.crown.style.opacity = 0; this.crownSeat = -1; return; }
    const p = this.plateXY(seat), to = { x: p.x, y: p.y - (this.phone ? 18 : 34) };
    if (this.crownSeat === seat && this.crownAt) { this.crownAt.x1 = to.x; this.crownAt.y1 = to.y; return; }
    const from = this.crownAt ? { x: this.crownAt.x1, y: this.crownAt.y1 } : { x: to.x, y: to.y - 80 };
    this.crownAt = { x0: from.x, y0: from.y, x1: to.x, y1: to.y, t0: performance.now(), dur: this.ms(700) };
    this.crownSeat = seat;
    this.crown.style.opacity = 1;
  }
  async fallAway(seat) {
    for (const o of this.objs.filter((x) => x.seat === seat)) {
      o.tween = null;
      o.ty += 40; o.tr += (Math.random() - 0.5) * 0.8;
    }
    await this.wait(500);
  }
}

// ---------------------------------------------------------------- helpers
function el(tag, cls) { const e = document.createElement(tag); if (cls) e.className = cls; return e; }
function centerAt(e, x, y) {
  e.style.left = `${Math.round(x - e.offsetWidth / 2)}px`;
  e.style.top = `${Math.round(y - e.offsetHeight / 2)}px`;
}
// Same 9-slice raster geometry as the page frame; palette variants are cached.
const pixelFrames = new Map();
function pixelFrame(fill, edge) {
  const key = `${fill}/${edge}`;
  if (pixelFrames.has(key)) return pixelFrames.get(key);
  const cv = document.createElement("canvas");
  cv.width = cv.height = 9;
  const ctx = cv.getContext("2d");
  const outer = [2, 1, 0, 0, 0, 0, 0, 1, 2], inner = [0, 3, 2, 1, 1, 1, 2, 3, 0];
  outer.forEach((x, y) => { ctx.fillStyle = edge; ctx.fillRect(x, y, 9 - x * 2, 1); });
  inner.forEach((x, y) => { if (y && y < 8) { ctx.fillStyle = fill; ctx.fillRect(x, y, 9 - x * 2, 1); } });
  const url = `url("${cv.toDataURL()}")`;
  pixelFrames.set(key, url);
  return url;
}
// The monarch's crown, 17x13 art pixels.
function pixelCrown() {
  const cv = el("canvas", "crown"), c = cv.getContext("2d");
  cv.width = 17; cv.height = 13;
  for (const [fill, d] of [["#1a1426", "M0 3h3v2h2V1h2v2h3V1h2v4h2V3h3v10H0z"], ["#e8a020", "M1 4h1v2h4V2h1v2h3V2h1v4h4V4h1v8H1z"],
    ["#ffd24a", "M1 6h15v2H1z"], ["#ff5a4e", "M4 9h2v2H4zM11 9h2v2h-2z"], ["#4cb8ff", "M7 9h3v2H7z"]]) { c.fillStyle = fill; c.fill(new Path2D(d)); }
  return cv;
}
const FRAME_VARS = {
  W: ["#9a5f12", "#fff2b0", "#f4f0e6"], U: ["#1a4a80", "#2a7fd4", "#a8e4ff"], B: ["#3a1450", "#7a2fa0", "#e2c4f0"],
  R: ["#7a1c2a", "#c8323c", "#ffcab8"], G: ["#1d5a35", "#2f9a4a", "#d4f6b0"], M: ["#9a5f12", "#e8a020", "#fff2b0"],
  A: ["#4a3a5e", "#6e5f80", "#e6e0ea"], L: ["#8a3a0c", "#c08a50", "#ffe6c4"],
};
export function frameColor(c) {
  if (c.type.includes("Land")) return "L";
  if (c.colors.length > 1) return "M";
  if (c.colors.length === 1) return c.colors[0];
  return "A";
}
