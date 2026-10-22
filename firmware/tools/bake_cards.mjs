#!/usr/bin/env node
// Bake the demo game's card data from Scryfall into firmware/web/demo/cards.json.
// Run by hand when the script's card list changes: node firmware/tools/bake_cards.mjs
// Visitors never call Scryfall; the page only reads the baked file.
// Scryfall asks for an accurate User-Agent and an Accept header, and /cards/collection
// takes 75 names per call, so the whole pod is one or two requests.
import { writeFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";
import { cardNames, TOKENS } from "../web/demo/script.js";

const demo = join(dirname(fileURLToPath(import.meta.url)), "../web/demo");
const HEADERS = {
  "User-Agent": "LifeDialDemo/1.0 (https://github.com/evan-hoddinott/life-dial; bakes card data at build time)",
  Accept: "application/json",
  "Content-Type": "application/json",
};

const names = cardNames();
const cards = {};
for (let i = 0; i < names.length; i += 75) {
  const identifiers = names.slice(i, i + 75).map((name) => ({ name }));
  const r = await fetch("https://api.scryfall.com/cards/collection", { method: "POST", headers: HEADERS, body: JSON.stringify({ identifiers }) });
  if (!r.ok) throw new Error(`Scryfall ${r.status}: ${await r.text()}`);
  const body = await r.json();
  if (body.not_found?.length) throw new Error(`not found: ${JSON.stringify(body.not_found)}`);
  for (const c of body.data) {
    const face = c.card_faces?.[0] ?? c;
    cards[c.name] = {
      name: c.name,
      cost: face.mana_cost ?? c.mana_cost ?? "",
      cmc: c.cmc,
      type: face.type_line ?? c.type_line,
      oracle: c.oracle_text ?? face.oracle_text ?? "",
      ...(c.power != null && { power: c.power, toughness: c.toughness }),
      colors: c.colors ?? face.colors ?? [],
      identity: c.color_identity,
      ...(c.produced_mana && { produces: c.produced_mana }),
    };
  }
  if (i + 75 < names.length) await new Promise((ok) => setTimeout(ok, 150));  // well under the rate limit
}
for (const [name, token] of Object.entries(TOKENS)) cards[name] = { ...token, token: true };

const sorted = Object.fromEntries(Object.keys(cards).sort().map((k) => [k, cards[k]]));
const out = {
  _note: "Card data courtesy of Scryfall (https://scryfall.com). Baked by firmware/tools/bake_cards.mjs; do not edit by hand.",
  baked: new Date().toISOString().slice(0, 10),
  cards: sorted,
};
writeFileSync(join(demo, "cards.json"), JSON.stringify(out, null, 1) + "\n");
console.log(`baked ${Object.keys(cards).length} cards -> firmware/web/demo/cards.json`);
