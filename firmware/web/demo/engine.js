// A rules-light Magic engine for the demo pod: just enough of the Comprehensive Rules
// to replay script.js honestly. It throws on anything the script gets wrong (an
// unpayable spell, a summoning-sick attacker, an illegal target, a draw that doesn't
// match the library) and emits events for the table to animate.
//
// Mana: sources in a cast's `pay` list are tapped in order into a pool of single mana,
// each with the colours it could be; the cost is matched against the pool and
// anything left floats until the step ends (the pop-off lives on that).

const COLORS = "WUBRG";

// Mana abilities by card name. A string is one mana of any listed colour; an array is several.
const MANA = {
  Plains: "W", Island: "U", Swamp: "B", Mountain: "R", Forest: "G",
  "Nomad Outpost": "RWB", "Godless Shrine": "WB", "Sacred Foundry": "RW", "Jungle Shrine": "RGW",
  "Exotic Orchard": COLORS, "Command Tower": "identity", "Arcane Signet": "identity",
  "Sol Ring": ["C", "C"], "Mind Stone": "C",
  "Talisman of Conviction": "CRW",  // coloured mana from it deals 1 damage to you
  "Orzhov Signet": { converts: ["W", "B"] },  // {1}, {T}: Add {W}{B}
  Treasure: { sacrifice: COLORS },
};
const ENTERS_TAPPED = new Set(["Nomad Outpost", "Jungle Shrine"]);
const SHOCK = new Set(["Godless Shrine", "Sacred Foundry"]);

export function parseCost(cost) {
  const out = { generic: 0, colored: [] };
  for (const [, sym] of cost.matchAll(/\{([^}]+)\}/g)) {
    if (/^\d+$/.test(sym)) out.generic += +sym;
    else out.colored.push(sym);
  }
  return out;
}
export const costText = (c) => (c.generic ? `{${c.generic}}` : "") + c.colored.map((s) => `{${s}}`).join("") || "{0}";

class RulesError extends Error {}

export class Game {
  constructor(script, cards) {
    this.cards = cards;
    this.turnIndex = 0;
    this.active = -1;
    this.phase = "setup";
    this.stack = [];
    this.monarch = -1;
    this.nextId = 1;
    this.events = [];
    this.winner = -1;
    this.seats = script.SEATS.map((s, i) => ({
      i, id: s.id, name: s.name, commander: s.commander,
      life: 40, hand: [...s.hand], library: [...s.library], battlefield: [], graveyard: [], exile: [],
      command: [s.commander], casts: 0, lost: false, pool: [], landPlayed: false, turnStart: 0,
      cmdr: {},  // commander damage taken, by attacking seat
    }));
    for (const s of this.seats) for (const c of [s.commander, ...s.hand, ...s.library]) this.card(c);
  }

  // ---------------------------------------------------------------- lookups
  card(name) {
    const c = this.cards[name];
    if (!c) throw new RulesError(`no card data for ${name}`);
    return c;
  }
  seat(ref) {
    const s = typeof ref === "number" ? this.seats[ref] : this.seats.find((x) => x.id === ref);
    if (!s) throw new RulesError(`no seat ${ref}`);
    return s;
  }
  is(name, type) { return this.card(name).type.includes(type); }
  opponents(s) { return this.seats.filter((o) => o !== s && !o.lost); }
  perm(seat, key) {
    const s = this.seat(seat);
    const exact = s.battlefield.find((p) => p.key === key);
    if (exact) return exact;
    throw new RulesError(`${s.name} has no ${key} on the battlefield (has ${s.battlefield.map((p) => p.key).join(", ")})`);
  }
  // "teysa:Teysa Karlov" -> permanent, "stack:All That Glitters" -> stack item
  target(ref) {
    const [where, key] = ref.split(":");
    if (where === "stack") {
      const item = [...this.stack].reverse().find((x) => x.name === key);
      if (!item) throw new RulesError(`${key} is not on the stack`);
      return item;
    }
    return this.perm(where, key);
  }
  keyFor(s, name) {
    let k = name, n = 2;
    while (s.battlefield.some((p) => p.key === k)) k = `${name}#${n++}`;
    return k;
  }
  emit(type, data = {}) { const e = { type, ...data }; this.events.push(e); return e; }

  // ---------------------------------------------------------------- characteristics
  // Layer-free P/T for the handful of effects in this pod.
  pt(p) {
    const c = this.card(p.name);
    let power = +c.power, toughness = +c.toughness;
    const owner = this.seats[p.controller];
    const enchantments = owner.battlefield.filter((q) => this.is(q.name, "Enchantment")).length;
    for (const a of this.attached(p)) {
      if (this.is(a.name, "Aura") && p.name === "Uril, the Miststalker") { power += 2; toughness += 2; }
      if (a.name === "Ethereal Armor") { power += enchantments; toughness += enchantments; }
      if (a.name === "Rancor") power += 2;
    }
    return [power, toughness];
  }
  attached(p) { return this.seats.flatMap((s) => s.battlefield).filter((q) => q.attachedTo === p.id); }
  keywords(p) {
    const k = new Set();
    const text = this.card(p.name).oracle.toLowerCase();
    for (const w of ["flying", "first strike", "trample", "deathtouch", "haste", "hexproof", "reach", "vigilance"])
      if (new RegExp(`(^|\\n|, )${w}($|\\n|,| \\()`).test(text)) k.add(w);
    if (p.token && p.name === "Drake") k.add("flying");
    if (p.token && p.name === "Assassin") { k.add("deathtouch"); k.add("haste"); }
    for (const a of this.attached(p)) {
      if (a.name === "Ethereal Armor") k.add("first strike");
      if (a.name === "Rancor") k.add("trample");
      if (a.name === "Lightning Greaves") { k.add("haste"); k.add("shroud"); }
    }
    return k;
  }
  sick(p) { return p.enteredAt >= this.seats[p.controller].turnStart && !this.keywords(p).has("haste"); }
  creatures(s) { return s.battlefield.filter((p) => this.is(p.name, "Creature")); }

  // ---------------------------------------------------------------- zones
  enter(s, name, { tapped = false, token = false, owner = s.i } = {}) {
    const p = { id: this.nextId++, key: this.keyFor(s, name), name, controller: s.i, owner, tapped, token,
      enteredAt: this.turnIndex, attachedTo: null, commander: name === this.seats[owner].commander };
    s.battlefield.push(p);
    return p;
  }
  createToken(s, name, source) {
    const p = this.enter(s, name, { token: true });
    this.emit("token", { seat: s.i, key: p.key, name, source });
    return p;
  }
  take(list, name, where) {
    const i = list.indexOf(name);
    if (i < 0) throw new RulesError(`${name} is not in ${where} (${list.join(", ")})`);
    list.splice(i, 1);
    return name;
  }
  draw(s, expect) {
    if (!s.library.length) throw new RulesError(`${s.name} draws from an empty library`);
    const name = s.library.shift();
    if (expect && expect !== name) throw new RulesError(`${s.name} should draw ${expect} but the library has ${name}`);
    s.hand.push(name);
    this.emit("draw", { seat: s.i, card: name });
    return name;
  }
  // A permanent leaves the battlefield. to: "graveyard" | "exile" | "hand".
  leave(p, to, why) {
    const s = this.seats[p.controller], owner = this.seats[p.owner];
    if (!s.battlefield.includes(p)) return;
    s.battlefield.splice(s.battlefield.indexOf(p), 1);
    let zone = to;
    if (p.token) zone = "gone";
    else if (p.commander && (to === "graveyard" || to === "exile")) zone = "command";  // 903.9a: owner sends it home
    else if (p.name === "Rancor" && to === "graveyard") zone = "hand";
    if (zone === "command") owner.command.push(p.name);
    else if (zone === "hand") owner.hand.push(p.name);
    else if (zone !== "gone") owner[zone].push(p.name);
    this.emit("leave", { seat: s.i, key: p.key, name: p.name, to: zone, why });
    for (const a of this.attached(p)) {
      if (this.is(a.name, "Aura")) this.leave(a, "graveyard", "its creature left");
      else a.attachedTo = null;
    }
    if (to === "graveyard" && this.is(p.name, "Creature")) this.dies(p, s);
  }
  // Death triggers, doubled by Teysa Karlov (her ruling: any trigger caused by a creature dying).
  dies(p, s) {
    const times = s.battlefield.some((q) => q.name === "Teysa Karlov") ? 2 : 1;
    for (const q of [...s.battlefield, p]) {
      if (q.name === "Zulaport Cutthroat" && (q === p || s.battlefield.includes(q))) {
        for (let n = 0; n < times && this.winner < 0; ++n) {
          this.emit("trigger", { seat: s.i, key: q.key, label: times > 1 ? `DRAIN ×${n + 1}` : "DRAIN" });
          for (const o of this.opponents(s)) this.loseLife(o, 1, q.key);
          this.gainLife(s, 1, q.key);
          this.stateBased();  // each trigger resolves on its own, with state-based actions between
        }
      }
      if (q.name === "Pitiless Plunderer" && q !== p) {
        for (let n = 0; n < times && this.winner < 0; ++n) {
          this.emit("trigger", { seat: s.i, key: q.key, label: times > 1 ? `TREASURE ×${n + 1}` : "TREASURE" });
          this.createToken(s, "Treasure", q.key);
        }
      }
    }
  }
  loseLife(s, n, source) { s.life -= n; this.emit("life", { seat: s.i, delta: -n, life: s.life, source }); }
  gainLife(s, n, source) { s.life += n; this.emit("life", { seat: s.i, delta: n, life: s.life, source }); }
  setMonarch(i, why) {
    if (this.monarch === i) return;
    this.monarch = i;
    this.emit("monarch", { seat: i, why });
  }

  // ---------------------------------------------------------------- mana
  produce(s, key) {
    const p = this.perm(s.i, key);
    const ability = MANA[p.name];
    if (!ability) throw new RulesError(`${key} has no mana ability`);
    const identity = this.card(s.commander).identity.join("") || "C";
    if (ability.sacrifice) {
      this.emit("tap", { seat: s.i, key: p.key, sacrifice: true });
      this.leave(p, "graveyard", "sacrificed for mana");
      s.pool.push({ opts: ability.sacrifice, src: key });
      return;
    }
    if (p.tapped) throw new RulesError(`${s.name}'s ${key} is already tapped`);
    if (ability.converts) {
      if (!s.pool.length) throw new RulesError(`${key} needs {1} to filter and the pool is empty`);
      // Spend the least flexible mana in the pool on the {1}.
      s.pool.splice(this.cheapest(s.pool), 1);
      p.tapped = true;
      this.emit("tap", { seat: s.i, key: p.key });
      for (const c of ability.converts) s.pool.push({ opts: c, src: key });
      return;
    }
    p.tapped = true;
    this.emit("tap", { seat: s.i, key: p.key });
    for (const opts of Array.isArray(ability) ? ability : [ability])
      s.pool.push({ opts: opts === "identity" ? identity : opts, src: key, talisman: p.name === "Talisman of Conviction" });
  }
  // Index of the least flexible mana in the pool (spent first for generic costs).
  cheapest(pool, skip = new Set()) {
    let best = -1;
    pool.forEach((m, i) => { if (!skip.has(i) && (best < 0 || m.opts.length < pool[best].opts.length)) best = i; });
    return best;
  }
  payFromPool(s, cost, what) {
    const pool = s.pool;
    // Coloured symbols first, by backtracking over the pool; generic takes the rest.
    const assign = (k, used) => {
      if (k === cost.colored.length) return used;
      for (let i = 0; i < pool.length; ++i) {
        if (used.has(i) || !pool[i].opts.includes(cost.colored[k])) continue;
        const r = assign(k + 1, new Set([...used, i]));
        if (r) return r;
      }
      return null;
    };
    const used = assign(0, new Set());
    if (!used) throw new RulesError(`${s.name} can't pay ${costText(cost)} for ${what}: pool ${this.poolText(s)}`);
    for (const i of used) if (pool[i].talisman) this.loseLife(s, 1, "Talisman of Conviction");  // coloured, so it hurts
    for (let n = 0; n < cost.generic; ++n) {
      const i = this.cheapest(pool, used);
      if (i < 0) throw new RulesError(`${s.name} is short {${cost.generic - n}} for ${what}: pool ${this.poolText(s)}`);
      used.add(i);
    }
    s.pool = pool.filter((_, i) => !used.has(i));
  }
  poolText(s) { return s.pool.map((m) => m.opts.length > 1 ? `(${m.opts})` : m.opts).join("") || "empty"; }
  pay(s, cost, payList = [], what) {
    for (const key of payList) {
      if (key === "Treasure" || /^Treasure#\d+$/.test(key)) {
        const t = s.battlefield.find((p) => p.name === "Treasure");
        if (!t) throw new RulesError(`${s.name} has no Treasure`);
        this.produce(s, t.key);
      } else this.produce(s, key);
    }
    this.payFromPool(s, cost, what);
  }
  emptyPool(s) { s.pool = []; }

  // ---------------------------------------------------------------- timing
  checkSorcerySpeed(s, what) {
    if (this.active !== s.i || this.phase !== "main" || this.stack.length)
      throw new RulesError(`${s.name} can only ${what} in their own main phase with an empty stack`);
  }
  checkTarget(s, target, kind) {
    if (target.zone === "stack") return;
    const k = this.keywords(target);
    if (k.has("shroud")) throw new RulesError(`${target.key} has shroud`);
    if (k.has("hexproof") && target.controller !== s.i) throw new RulesError(`${target.key} has hexproof from ${s.name}`);
    if (kind && !kind.some((t) => this.is(target.name, t))) throw new RulesError(`${target.key} isn't a ${kind.join(" or ")}`);
  }

  // ---------------------------------------------------------------- ops
  apply(op) {
    const start = this.events.length;
    const [verb, ...args] = op;
    if (this.winner >= 0 && verb !== "dial") throw new RulesError(`the game is over (${verb})`);
    switch (verb) {
      case "turn": this.turn(...args); break;
      case "land": this.land(...args); break;
      case "cast": this.cast(...args); break;
      case "resolve": this.resolve(); break;
      case "activate": this.activate(...args); break;
      case "equip": this.equip(...args); break;
      case "attack": this.attack(...args); break;
      case "end": this.end(...args); break;
      case "loop": {
        const [n, ops] = args;
        for (let k = 0; k < n; ++k) {
          if (this.winner >= 0) break;
          this.emit("loop", { n: k + 1, of: n });
          for (const o of ops) if (this.winner < 0) this.apply(o);
        }
        break;
      }
      case "dial": break;  // the Dial is driver.js's business
      default: throw new RulesError(`unknown op ${verb}`);
    }
    if (verb !== "loop") this.stateBased();
    return this.events.slice(start);
  }

  turn(id, { draw } = {}) {
    const s = this.seat(id);
    if (this.stack.length) throw new RulesError("a turn starts with spells on the stack");
    const expected = this.active < 0 ? 0 : this.nextAlive(this.active);
    if (s.i !== expected) throw new RulesError(`it's ${this.seats[expected].name}'s turn, not ${s.name}'s`);
    for (const o of this.seats) this.emptyPool(o);
    this.turnIndex += 1;
    this.active = s.i;
    s.turnStart = this.turnIndex;
    s.landPlayed = false;
    this.emit("turn", { seat: s.i, turn: this.turnIndex });
    for (const p of s.battlefield) if (p.tapped) { p.tapped = false; this.emit("untap", { seat: s.i, key: p.key }); }
    this.phase = "upkeep";
    if (s.battlefield.some((p) => p.name === "Queen Marchesa") && this.monarch >= 0 && this.monarch !== s.i) {
      this.emit("trigger", { seat: s.i, key: "Queen Marchesa", label: "ASSASSIN" });
      this.createToken(s, "Assassin", "Queen Marchesa");
    }
    this.phase = "draw";
    this.draw(s, draw);  // 103.8c: nobody skips the first draw in multiplayer
    this.phase = "main";
  }
  nextAlive(from) {
    for (let k = 1; k <= this.seats.length; ++k) {
      const s = this.seats[(from + k) % this.seats.length];
      if (!s.lost) return s.i;
    }
    return from;
  }

  land(id, key, { shock = false } = {}) {
    const s = this.seat(id);
    const name = key.replace(/#\d+$/, "");
    this.checkSorcerySpeed(s, "play a land");
    if (s.landPlayed) throw new RulesError(`${s.name} already played a land this turn`);
    if (!this.is(name, "Land")) throw new RulesError(`${name} isn't a land`);
    this.take(s.hand, name, `${s.name}'s hand`);
    if (shock && !SHOCK.has(name)) throw new RulesError(`${name} isn't a shock land`);
    const tapped = ENTERS_TAPPED.has(name) || (SHOCK.has(name) && !shock);
    const p = this.enter(s, name, { tapped });
    if (key !== name && p.key !== key) throw new RulesError(`expected ${key}, got ${p.key}`);
    s.landPlayed = true;
    this.emit("land", { seat: s.i, key: p.key, name, tapped });
    if (shock) this.loseLife(s, 2, name);
  }

  cast(id, name, opts = {}) {
    const s = this.seat(id);
    const card = this.card(name);
    const instant = card.type.includes("Instant") || /\bFlash\b/.test(card.oracle);
    if (!instant) this.checkSorcerySpeed(s, `cast ${name}`);
    const from = opts.from || "hand";
    if (from === "command") {
      if (name !== s.commander) throw new RulesError(`${name} isn't ${s.name}'s commander`);
      this.take(s.command, name, "the command zone");
    } else this.take(s.hand, name, `${s.name}'s hand`);
    const cost = parseCost(card.cost);
    const tax = from === "command" ? 2 * s.casts : 0;  // 903.8
    cost.generic += tax;
    if (from === "command") s.casts += 1;
    let target = null;
    if (opts.target) {
      target = this.target(opts.target);
      const kinds = { "Swords to Plowshares": ["Creature"], Mortify: ["Creature", "Enchantment"], Counterspell: null };
      this.checkTarget(s, target, kinds[name] ?? (this.is(name, "Aura") ? ["Creature"] : null));
    }
    this.emit("cast", { seat: s.i, card: name, from, cost: costText(cost), tax, target: opts.target, pay: opts.pay || [] });
    this.pay(s, cost, opts.pay, name);
    this.emit("paid", { seat: s.i, card: name, pool: this.poolText(s) });
    const item = { zone: "stack", name, seat: s.i, opts, target, id: this.nextId++ };
    this.stack.push(item);
    // Talrand, Sky Summoner: whenever you cast an instant or sorcery spell, create a 2/2 Drake.
    if (/Instant|Sorcery/.test(card.type))
      for (const t of s.battlefield.filter((p) => p.name === "Talrand, Sky Summoner")) {
        this.emit("trigger", { seat: s.i, key: t.key, label: "DRAKE!" });
        this.createToken(s, "Drake", t.key);
      }
    if (!opts.wait) this.resolve();
  }

  resolve() {
    const item = this.stack.pop();
    if (!item) throw new RulesError("nothing on the stack to resolve");
    const s = this.seats[item.seat];
    const { name, opts, target } = item;
    const card = this.card(name);
    if (target && target.zone !== "stack" && !this.seats[target.controller].battlefield.includes(target)) {
      s.graveyard.push(name);
      this.emit("fizzle", { seat: s.i, card: name });
      return;
    }
    this.emit("resolve", { seat: s.i, card: name });
    if (/Creature|Artifact|Enchantment|Planeswalker/.test(card.type) && !card.type.includes("Instant")) {
      const p = this.enter(s, name);
      if (target) p.attachedTo = target.id;
      this.emit("enter", { seat: s.i, key: p.key, name, attachedTo: target?.key });
      if (name === "Queen Marchesa") this.setMonarch(s.i, "Queen Marchesa");
      return;
    }
    switch (name) {
      case "Cultivate": {
        const [a, b] = opts.search;
        for (const land of [a, b]) {
          if (!this.card(land).type.startsWith("Basic Land")) throw new RulesError(`Cultivate can't find ${land}`);
          const i = s.library.lastIndexOf(land);
          if (i < 0) throw new RulesError(`no ${land} left in ${s.name}'s library`);
          s.library.splice(i, 1);
        }
        const toBattlefield = opts.battlefield, toHand = toBattlefield === a ? b : a;
        const p = this.enter(s, toBattlefield, { tapped: true });
        this.emit("search", { seat: s.i, card: toBattlefield, to: "battlefield", key: p.key });
        s.hand.push(toHand);
        this.emit("search", { seat: s.i, card: toHand, to: "hand" });
        break;
      }
      case "Swords to Plowshares": {
        const [power] = this.pt(target);
        const owner = this.seats[target.controller];
        this.leave(target, "exile", "Swords to Plowshares");
        this.gainLife(owner, power, name);
        break;
      }
      case "Mortify": this.leave(target, "graveyard", "Mortify"); break;
      case "Counterspell": {
        this.stack.splice(this.stack.indexOf(target), 1);
        this.seats[target.seat].graveyard.push(target.name);
        this.emit("countered", { seat: target.seat, card: target.name, by: s.i });
        break;
      }
      case "Preordain": case "Opt": {
        const n = name === "Preordain" ? 2 : 1;
        const seen = s.library.slice(0, n), { top, bottom } = opts.scry;
        if ([...top, ...bottom].sort().join() !== [...seen].sort().join())
          throw new RulesError(`${name} sees ${seen.join(", ")}, not ${[...top, ...bottom].join(", ")}`);
        s.library.splice(0, n, ...top);
        s.library.push(...bottom);
        this.emit("scry", { seat: s.i, top, bottom });
        this.draw(s);
        break;
      }
      case "Brainstorm":
        for (let n = 0; n < 3; ++n) this.draw(s);
        for (const c of [...opts.putBack].reverse()) { this.take(s.hand, c, `${s.name}'s hand`); s.library.unshift(c); }
        this.emit("putBack", { seat: s.i, cards: opts.putBack });
        break;
      case "Fact or Fiction": {
        const seen = s.library.splice(0, 5);
        if (opts.piles.flat().sort().join() !== [...seen].sort().join())
          throw new RulesError(`Fact or Fiction reveals ${seen.join(", ")}, not ${opts.piles.flat().join(", ")}`);
        this.emit("reveal", { seat: s.i, cards: seen, piles: opts.piles, take: opts.take, splitter: this.seat(opts.splitter).i });
        s.hand.push(...opts.piles[opts.take]);
        s.graveyard.push(...opts.piles[1 - opts.take]);
        break;
      }
      default: throw new RulesError(`no resolution for ${name}`);
    }
    s.graveyard.push(name);
  }

  activate(id, name, opts = {}) {
    const s = this.seat(id);
    if (name === "Ashnod's Altar") {
      this.perm(s.i, name);
      const victim = this.perm(s.i, opts.sac);
      if (!this.is(victim.name, "Creature")) throw new RulesError(`${opts.sac} isn't a creature`);
      // A mana ability: the mana is there at once, the death triggers come after.
      this.emit("activate", { seat: s.i, key: name, sac: victim.key });
      s.pool.push({ opts: "C", src: name }, { opts: "C", src: name });
      this.emit("mana", { seat: s.i, key: name, mana: "CC", pool: this.poolText(s) });
      this.leave(victim, "graveyard", "sacrificed to Ashnod's Altar");
      return;
    }
    if (name === "Reassembling Skeleton") {
      this.take(s.graveyard, name, `${s.name}'s graveyard`);
      this.emit("activate", { seat: s.i, key: name, from: "graveyard" });
      this.pay(s, parseCost("{1}{B}"), opts.pay, name);
      const p = this.enter(s, name, { tapped: true });
      this.emit("enter", { seat: s.i, key: p.key, name, from: "graveyard", pool: this.poolText(s) });
      return;
    }
    throw new RulesError(`no activated ability modelled for ${name}`);
  }

  equip(id, key, creatureKey) {
    const s = this.seat(id);
    this.checkSorcerySpeed(s, "equip");
    const eq = this.perm(s.i, key), c = this.perm(s.i, creatureKey);
    if (eq.name !== "Lightning Greaves") throw new RulesError(`no equip cost modelled for ${key}`);
    eq.attachedTo = c.id;  // Equip {0}
    this.emit("equip", { seat: s.i, key: eq.key, to: c.key });
  }

  canBlock(blocker, attacker) {
    if (blocker.tapped || !this.is(blocker.name, "Creature")) return false;
    const a = this.keywords(attacker), b = this.keywords(blocker);
    return !a.has("flying") || b.has("flying") || b.has("reach");
  }
  attack(id, keys, defenderId, opts = {}) {
    const s = this.seat(id), d = this.seat(defenderId);
    this.checkSorcerySpeed(s, "attack");
    if (d.lost || d === s) throw new RulesError(`${s.name} can't attack ${d.name}`);
    for (const o of this.seats) this.emptyPool(o);
    const attackers = keys.map((k) => this.perm(s.i, k));
    for (const a of attackers) {
      if (!this.is(a.name, "Creature")) throw new RulesError(`${a.key} isn't a creature`);
      if (a.tapped) throw new RulesError(`${a.key} is tapped and can't attack`);
      if (this.sick(a)) throw new RulesError(`${a.key} is summoning sick`);
    }
    const blockers = this.creatures(d).filter((b) => attackers.some((a) => this.canBlock(b, a)));
    if (opts.noBlockers && blockers.length)
      throw new RulesError(`${d.name} could block with ${blockers.map((b) => b.key).join(", ")}`);
    if (!opts.noBlockers && !opts.declined) throw new RulesError("say why there are no blocks (noBlockers or declined)");
    this.phase = "combat";
    for (const a of attackers) if (!this.keywords(a).has("vigilance")) a.tapped = true;
    this.emit("attack", { seat: s.i, keys, defender: d.i, declined: opts.declined });
    let tookDamage = false;
    const step = (first) => {
      for (const a of attackers) {
        if (this.keywords(a).has("first strike") !== first || !s.battlefield.includes(a)) continue;
        const [power] = this.pt(a);
        if (power <= 0) continue;
        this.emit("damage", { seat: s.i, key: a.key, to: d.i, amount: power, firstStrike: first, commander: a.commander });
        this.loseLife(d, power, a.key);
        if (a.commander) d.cmdr[a.owner] = (d.cmdr[a.owner] || 0) + power;
        tookDamage = true;
      }
    };
    step(true);
    step(false);
    // 725.2: combat damage to the monarch makes the attacker's controller the monarch.
    if (tookDamage && this.monarch === d.i) this.setMonarch(s.i, "combat damage to the monarch");
    this.phase = "main";
  }

  end(id, { respond = [] } = {}) {
    const s = this.seat(id);
    if (this.active !== s.i) throw new RulesError(`${s.name} ends a turn that isn't theirs`);
    if (this.stack.length) throw new RulesError("the end step starts with spells on the stack");
    for (const o of this.seats) this.emptyPool(o);
    this.phase = "end";
    this.emit("end", { seat: s.i });
    if (this.monarch === s.i) { this.emit("trigger", { seat: s.i, key: "monarch", label: "MONARCH" }); this.draw(s); }  // 725.2
    for (const op of respond) this.apply(op);
    for (const o of this.seats) this.emptyPool(o);
    if (s.hand.length > 7) throw new RulesError(`${s.name} ends with ${s.hand.length} cards (the script has no discards)`);
    this.phase = "cleanup";
  }

  // 704.5a, 704.6c / 903.10a, 800.4a, 725.4
  stateBased() {
    const losers = this.seats.filter((s) => !s.lost && (s.life <= 0 || Object.values(s.cmdr).some((v) => v >= 21)));
    for (const s of losers) {
      s.lost = true;
      const why = s.life <= 0 ? "life" : "commander damage";
      this.emit("lose", { seat: s.i, why });
      for (const o of this.seats)
        for (const p of [...o.battlefield]) if (p.owner === s.i) this.leave(p, "gone", `${s.name} left the game`);
      this.stack = this.stack.filter((x) => x.seat !== s.i);
      if (this.monarch === s.i) { this.monarch = -1; this.setMonarch(this.active, "the monarch left the game"); }
    }
    const alive = this.seats.filter((s) => !s.lost);
    if (alive.length === 1 && this.winner < 0) {
      this.winner = alive[0].i;
      this.emit("win", { seat: this.winner });
    }
  }

  // ---------------------------------------------------------------- snapshot for the table
  snapshot() {
    return {
      active: this.active, monarch: this.monarch, winner: this.winner, turn: this.turnIndex,
      stack: this.stack.map((x) => ({ name: x.name, seat: x.seat })),
      seats: this.seats.map((s) => ({
        i: s.i, id: s.id, name: s.name, life: s.life, lost: s.lost, commander: s.commander,
        hand: [...s.hand], library: s.library.length, graveyard: [...s.graveyard], exile: [...s.exile],
        command: [...s.command], tax: 2 * s.casts, cmdr: { ...s.cmdr }, pool: this.poolText(s),
        battlefield: s.battlefield.map((p) => ({ key: p.key, name: p.name, tapped: p.tapped, token: p.token,
          attachedTo: p.attachedTo && this.seats.flatMap((o) => o.battlefield).find((q) => q.id === p.attachedTo)?.key,
          pt: this.is(p.name, "Creature") ? this.pt(p) : null, sick: this.is(p.name, "Creature") && this.sick(p) })),
      })),
    };
  }
}
export { RulesError };
