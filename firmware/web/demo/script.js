// The demo game: a scripted 4-player Commander pod (docs/DEMO_GAME.md §2).
// Plain data, so engine.js can replay and check it (docs/demo_game/check_game.mjs)
// and the page can play the same file. Nothing here is decided at runtime.
//
// A beat is one moment on screen: a caption and a list of ops.
//   ["turn", seat, {draw}]            untap, upkeep triggers, draw (asserts the card drawn)
//   ["land", seat, card, {shock}]     play a land; "enters tapped" lands come in tapped
//   ["cast", seat, card, {pay, target, from, wait, ...choices}]
//                                     pay = sources tapped, in order (filters take from what came before);
//                                     resolves at once unless wait (a response, then ["resolve"] if it survives)
//   ["activate", seat, card, {pay, sac}]   Ashnod's Altar, Reassembling Skeleton
//   ["equip", seat, equipment, creature]
//   ["attack", seat, [creatures], defender, {noBlockers | declined: why}]
//   ["end", seat]                     end step (monarch draws), pool empties
//   ["loop", n, [ops]]                repeat ops n times (the pop-off)
//   ["dial", glove, verb, ...args]    a glove works the real Dial (driver.js); the checker
//                                     replays these on a model Dial and compares it to the game.
//                                     The Dial's overview is turnless, so nobody touches it to pass.
// Cards are named per seat; a second copy on the battlefield is "Forest#2".
// Seats are 0..3 in Dial order: Uril, Talrand, Marchesa, Teysa.

export const SEATS = [
  {
    id: "uril", name: "URIL", commander: "Uril, the Miststalker", plan: "Aura voltron",
    hand: ["Forest", "Mountain", "Plains", "Sol Ring", "Cultivate", "Rancor", "Ethereal Armor"],
    // Cultivate searches from the bottom up, so the fixed draws above it stay put.
    library: ["Jungle Shrine", "Swords to Plowshares", "Forest", "Boros Charm", "All That Glitters", "Mountain",
      "Exotic Orchard", "Plains", "Forest"],
  },
  {
    id: "talrand", name: "TALRAND", commander: "Talrand, Sky Summoner", plan: "Counterspells and flyers",
    hand: ["Island", "Island", "Island", "Mind Stone", "Counterspell", "Preordain", "Brainstorm"],
    // Never instant-speed creature removal or an artifact counter: the checker asserts it.
    library: ["Island", "Opt", "Fact or Fiction", "Island", "Island", "Cyclonic Rift", "Swan Song", "Island",
      "Island", "Ponder", "Mystic Remora", "Rhystic Study", "Island", "Island", "Sleight of Hand"],
  },
  {
    id: "marchesa", name: "MARCHESA", commander: "Queen Marchesa", plan: "Monarch politics",
    hand: ["Nomad Outpost", "Mountain", "Plains", "Swamp", "Talisman of Conviction", "Mortify", "Kolaghan's Command"],
    library: ["Sacred Foundry", "Lightning Greaves", "Arcane Signet", "Anguished Unmaking", "Bitterblossom",
      "Utter End", "Swamp"],
  },
  {
    id: "teysa", name: "TEYSA", commander: "Teysa Karlov", plan: "Aristocrats",
    hand: ["Swamp", "Plains", "Godless Shrine", "Orzhov Signet", "Viscera Seer", "Reassembling Skeleton",
      "Zulaport Cutthroat"],
    library: ["Swamp", "Pitiless Plunderer", "Command Tower", "Ashnod's Altar", "Blood Artist", "Swamp"],
  },
];

// Tokens aren't looked up on Scryfall; their text comes from the cards that make them.
export const TOKENS = {
  Drake: { name: "Drake", cost: "", cmc: 0, type: "Token Creature — Drake", oracle: "Flying", power: "2", toughness: "2", colors: ["U"], identity: ["U"] },
  Assassin: { name: "Assassin", cost: "", cmc: 0, type: "Token Creature — Assassin", oracle: "Deathtouch, haste", power: "1", toughness: "1", colors: ["B"], identity: ["B"] },
  Treasure: { name: "Treasure", cost: "", cmc: 0, type: "Token Artifact — Treasure", oracle: "{T}, Sacrifice this token: Add one mana of any color.", colors: [], identity: [] },
};

// Ops in the pop-off loops, written once.
const SKELETON_NO_TEYSA = [
  ["activate", "teysa", "Ashnod's Altar", { sac: "Reassembling Skeleton" }],
  ["activate", "teysa", "Reassembling Skeleton", { pay: ["Treasure"] }],
];

export const BEATS = [
  // ---------------------------------------------------------------- setup
  { turn: "Setup", caption: "Four commanders, forty life each. Shuffle up!", do: [
    ["dial", "uril", "newGame", 4, 40],
  ] },
  { turn: "Setup", caption: "Who starts? The Dial spins the roulette...", do: [
    ["dial", "uril", "whoStarts", 0],
  ] },

  // ---------------------------------------------------------------- round 1
  { turn: "Uril R1", caption: "Uril plays a Forest and taps it for Sol Ring", do: [
    ["turn", "uril", { draw: "Jungle Shrine" }],
    ["land", "uril", "Forest"],
    ["cast", "uril", "Sol Ring", { pay: ["Forest"] }],
    ["end", "uril"],
  ] },
  { turn: "Talrand R1", caption: "Talrand plays an Island", do: [
    ["turn", "talrand", { draw: "Island" }],
    ["land", "talrand", "Island"],
    ["end", "talrand"],
  ] },
  { turn: "Marchesa R1", caption: "Marchesa plays Nomad Outpost (it enters tapped)", do: [
    ["turn", "marchesa", { draw: "Sacred Foundry" }],
    ["land", "marchesa", "Nomad Outpost"],
    ["end", "marchesa"],
  ] },
  { turn: "Teysa R1", caption: "Teysa plays a Swamp and casts Viscera Seer", do: [
    ["turn", "teysa", { draw: "Swamp" }],
    ["land", "teysa", "Swamp"],
    ["cast", "teysa", "Viscera Seer", { pay: ["Swamp"] }],
    ["end", "teysa"],
  ] },

  // ---------------------------------------------------------------- round 2
  { turn: "Uril R2", caption: "Uril casts Cultivate: a Plains onto the battlefield, a Forest to hand", do: [
    ["turn", "uril", { draw: "Swords to Plowshares" }],
    ["land", "uril", "Mountain"],
    ["cast", "uril", "Cultivate", { pay: ["Forest", "Sol Ring"], search: ["Plains", "Forest"], battlefield: "Plains" }],
    ["end", "uril"],
  ] },
  { turn: "Talrand R2", caption: "Talrand plays an Island and casts Mind Stone", do: [
    ["turn", "talrand", { draw: "Opt" }],
    ["land", "talrand", "Island"],
    ["cast", "talrand", "Mind Stone", { pay: ["Island", "Island#2"] }],
    ["end", "talrand"],
  ] },
  { turn: "Marchesa R2", caption: "Marchesa plays a Mountain and casts Talisman of Conviction", do: [
    ["turn", "marchesa", { draw: "Lightning Greaves" }],
    ["land", "marchesa", "Mountain"],
    ["cast", "marchesa", "Talisman of Conviction", { pay: ["Nomad Outpost", "Mountain"] }],
    ["end", "marchesa"],
  ] },
  { turn: "Teysa R2", caption: "Teysa pays 2 life so Godless Shrine enters untapped, then casts Orzhov Signet", do: [
    ["turn", "teysa", { draw: "Pitiless Plunderer" }],
    ["land", "teysa", "Godless Shrine", { shock: true }],
    ["dial", "teysa", "life", 3, -2],
    ["cast", "teysa", "Orzhov Signet", { pay: ["Swamp", "Godless Shrine"] }],
    ["end", "teysa"],
  ], expect: { life: [40, 40, 40, 38] } },

  // ---------------------------------------------------------------- round 3
  { turn: "Uril R3", caption: "Uril casts Uril, the Miststalker, then Ethereal Armor on him: 8/8 first strike", do: [
    ["turn", "uril", { draw: "Forest" }],
    ["land", "uril", "Plains#2"],
    ["cast", "uril", "Uril, the Miststalker", { from: "command", pay: ["Mountain", "Forest", "Plains", "Sol Ring"] }],
    ["cast", "uril", "Ethereal Armor", { pay: ["Plains#2"], target: "uril:Uril, the Miststalker" }],
    ["end", "uril"],
  ], expect: { pt: { "uril:Uril, the Miststalker": [8, 8] } } },
  { turn: "Talrand R3", caption: "Talrand casts Talrand, Sky Summoner and taps out", do: [
    ["turn", "talrand", { draw: "Fact or Fiction" }],
    ["land", "talrand", "Island#3"],
    ["cast", "talrand", "Talrand, Sky Summoner", { from: "command", pay: ["Island", "Island#2", "Island#3", "Mind Stone"] }],
    ["end", "talrand"],
  ] },
  { turn: "Marchesa R3", caption: "Queen Marchesa makes her the monarch, and swings at Talrand with haste", do: [
    ["turn", "marchesa", { draw: "Arcane Signet" }],
    ["land", "marchesa", "Plains"],
    ["cast", "marchesa", "Queen Marchesa", { from: "command", pay: ["Nomad Outpost", "Mountain", "Plains", "Talisman of Conviction"] }],
    ["dial", "marchesa", "monarch", 2],
    ["attack", "marchesa", ["Queen Marchesa"], "talrand", { declined: "Talrand won't block: deathtouch would kill his commander" }],
    ["dial", "marchesa", "cmdr", 1, 2, 3],
    ["end", "marchesa"],
  ], expect: { life: [40, 37, 40, 38], monarch: 2 } },
  { turn: "Teysa R3", caption: "Swamp, Plains and Shrine through Signet pay for Teysa Karlov", do: [
    ["turn", "teysa", { draw: "Command Tower" }],
    ["land", "teysa", "Plains"],
    ["cast", "teysa", "Teysa Karlov", { from: "command", pay: ["Swamp", "Plains", "Godless Shrine", "Orzhov Signet"] }],
    ["end", "teysa"],
  ] },

  // ---------------------------------------------------------------- round 4
  { turn: "Uril R4", caption: "Rancor makes Uril 13/11 first strike, trample. Marchesa is still tapped...", do: [
    ["turn", "uril", { draw: "Boros Charm" }],
    ["land", "uril", "Forest#2"],
    ["cast", "uril", "Rancor", { pay: ["Forest#2"], target: "uril:Uril, the Miststalker" }],
    ["attack", "uril", ["Uril, the Miststalker"], "marchesa", { noBlockers: true }],
    ["dial", "uril", "cmdr", 2, 0, 13],
    ["dial", "uril", "monarch", 0],
    ["end", "uril"],
  ], expect: { life: [40, 37, 27, 38], monarch: 0, pt: { "uril:Uril, the Miststalker": [13, 11] }, cmdr: [[2, 0, 13]] } },
  { turn: "Talrand R4", caption: "Preordain and Opt: two spells, two Drakes. Talrand holds up Counterspell", do: [
    ["turn", "talrand", { draw: "Island" }],
    ["land", "talrand", "Island#4"],
    ["cast", "talrand", "Preordain", { pay: ["Island"], scry: { top: ["Island", "Cyclonic Rift"], bottom: [] } }],
    ["cast", "talrand", "Opt", { pay: ["Island#2"], scry: { top: ["Cyclonic Rift"], bottom: [] } }],
    ["end", "talrand"],
  ] },
  { turn: "Marchesa R4", caption: "An Assassin for Marchesa. Mortify hits the Armor, not hexproof Uril", do: [
    ["turn", "marchesa", { draw: "Bitterblossom" }],
    ["land", "marchesa", "Swamp"],
    ["cast", "marchesa", "Mortify", { pay: ["Plains", "Swamp", "Mountain"], target: "uril:Ethereal Armor" }],
    ["cast", "marchesa", "Lightning Greaves", { pay: ["Nomad Outpost", "Talisman of Conviction"] }],
    ["equip", "marchesa", "Lightning Greaves", "Queen Marchesa"],
  ], expect: { pt: { "uril:Uril, the Miststalker": [9, 7] } } },
  { turn: "Marchesa R4", caption: "Marchesa and the Assassin hit Uril for 4. The crown goes back to Marchesa", do: [
    ["attack", "marchesa", ["Queen Marchesa", "Assassin"], "uril", { noBlockers: true }],
    // The undo moment: wrong seat, rewind, right seat.
    ["dial", "marchesa", "life", 1, -1, { mistake: true }],
    ["dial", "marchesa", "undo"],
    ["dial", "marchesa", "cmdr", 0, 2, 3],
    ["dial", "marchesa", "life", 0, -1],
    ["dial", "marchesa", "monarch", 2],
    ["end", "marchesa"],
  ], expect: { life: [36, 37, 27, 38], monarch: 2 } },
  { turn: "Teysa R4", caption: "Pitiless Plunderer. At end of turn, Uril Swords Teysa: she goes home", do: [
    ["turn", "teysa", { draw: "Ashnod's Altar" }],
    ["land", "teysa", "Swamp#2"],
    ["cast", "teysa", "Pitiless Plunderer", { pay: ["Swamp", "Godless Shrine", "Plains", "Swamp#2"] }],
    ["end", "teysa", { respond: [["cast", "uril", "Swords to Plowshares", { pay: ["Plains"], target: "teysa:Teysa Karlov" }]] }],
    ["dial", "teysa", "life", 3, 2],
  ], expect: { life: [36, 37, 27, 40], tax: { teysa: 2 } } },

  // ---------------------------------------------------------------- round 5
  { turn: "Uril R5", caption: "All That Glitters? Counterspell! Talrand gets a third Drake", do: [
    ["turn", "uril", { draw: "Mountain" }],
    ["land", "uril", "Mountain#2"],
    ["cast", "uril", "All That Glitters", { pay: ["Plains", "Sol Ring"], target: "uril:Uril, the Miststalker", wait: true }],
    ["cast", "talrand", "Counterspell", { pay: ["Island#3", "Island#4"], target: "stack:All That Glitters" }],
  ] },
  { turn: "Uril R5", caption: "Uril swings at tapped-out Marchesa: 13 + 9 = 22 commander damage!", do: [
    ["attack", "uril", ["Uril, the Miststalker"], "marchesa", { noBlockers: true }],
    ["dial", "uril", "cmdr", 2, 0, 9],
    ["dial", "uril", "monarch", 0],
    ["end", "uril"],
  ], expect: { life: [36, 37, 18, 40], lost: [2], monarch: 0, cmdr: [[2, 0, 22]] } },
  { turn: "Talrand R5", caption: "Fact or Fiction and Brainstorm: Drakes four and five", do: [
    ["turn", "talrand", { draw: "Swan Song" }],
    ["land", "talrand", "Island#5"],
    ["cast", "talrand", "Fact or Fiction", { pay: ["Island", "Island#2", "Island#3", "Mind Stone"],
      piles: [["Rhystic Study", "Mystic Remora"], ["Island", "Island", "Ponder"]], take: 0, splitter: "teysa" }],
    ["cast", "talrand", "Brainstorm", { pay: ["Island#4"], putBack: ["Island", "Island"] }],
  ] },
  { turn: "Talrand R5", caption: "Three Drakes fly at Teysa for 6. One Island stays up for Swan Song", do: [
    ["attack", "talrand", ["Drake", "Drake#2", "Drake#3"], "teysa", { noBlockers: true }],
    ["dial", "talrand", "life", 3, -6],
    ["end", "talrand"],
  ], expect: { life: [36, 37, 18, 34] } },

  // ---------------------------------------------------------------- the pop-off
  { turn: "Teysa R5", caption: "Zulaport Cutthroat and Ashnod's Altar. Teysa's lands are all tapped", do: [
    ["turn", "teysa", { draw: "Blood Artist" }],
    ["land", "teysa", "Command Tower"],
    ["cast", "teysa", "Zulaport Cutthroat", { pay: ["Swamp", "Plains"] }],
    ["cast", "teysa", "Ashnod's Altar", { pay: ["Swamp#2", "Godless Shrine", "Command Tower"] }],
  ] },
  { turn: "Teysa R5", caption: "Sac the Seer: drain 1, a Treasure. Skeleton comes back for {1}{B}, again and again", popoff: "warmup", do: [
    ["activate", "teysa", "Ashnod's Altar", { sac: "Viscera Seer" }],
    ["cast", "teysa", "Reassembling Skeleton", { pay: ["Treasure"] }],
    ["loop", 4, SKELETON_NO_TEYSA],
    ["dial", "teysa", "heart", 3, 5],
    ["dial", "teysa", "life", 3, 5],
  ], expect: { life: [31, 32, 18, 39], pool: { teysa: 5 } } },
  { turn: "Teysa R5", caption: "Five floating mana and the Signet: Teysa comes back, tax and all", do: [
    ["cast", "teysa", "Teysa Karlov", { from: "command", pay: ["Orzhov Signet"] }],
  ], expect: { pool: { teysa: 0 } } },
  { turn: "Teysa R5", caption: "Now every death triggers twice. Swan Song has no target. Loop it!", popoff: "infinite", do: [
    ["loop", 16, SKELETON_NO_TEYSA],
    ["dial", "teysa", "heart", 3, 32, { victory: true }],
  ], expect: { lost: [0, 1, 2], winner: 3 },
    // Real players stop counting once the game is over: the winner's life, and the crown
    // that 725.4 hands Teysa when monarch Uril leaves.
    dialSkips: ["life:3", "monarch"] },
];

// Every card name the script can show, for bake_cards.mjs.
export function cardNames() {
  const names = new Set();
  for (const s of SEATS) for (const c of [s.commander, ...s.hand, ...s.library]) names.add(c);
  return [...names].filter((n) => !(n in TOKENS)).sort();
}
