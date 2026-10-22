# Browser Dial: the demo game

A scripted 4-player Commander game plays out on the page around the browser Dial. Each player's cards are mini pixel cards on their side of the table. When a life total changes, that player's glove swoops in, grows into a big rubber-hose cartoon hand, and works the **real** Dial (the wasm firmware) the way a person would. Teysa pops off on turn 5 and drains the table, and the Dial shows the win.

The game is meant to show off the Dial (life edits, commander damage, monarch, black heart, undo, elimination, victory), to be accurate to the real Magic rules, and to be about 2½ minutes long.

Decisions so far (Evan, 2026-10-21):
- 4-player Commander.
- Real cards, drawn in our own pixel art.
- Aristocrats drain pop-off.
- Playback from a WATCH A GAME button, and also as an attract mode when the page is idle.
- The hands drive the real firmware.

**Status (2026-10-22):** the game side is built and plays end to end on the real wasm Dial
(build steps 1 and 2, plus first passes of 4, 6 and 7 with placeholder art). See §6 for what
changed from the plan while building it, and §5 for what's left.

---

## 1. Research

### Rules (Comprehensive Rules, effective 2026-09-25)
| Rule | What it means for the script |
|---|---|
| 903.7 | Everyone starts at 40 life with a 7-card hand. |
| 103.8c | In multiplayer, **nobody skips their first draw**, including the starting player. |
| 103.5c / 800.6 | The first mulligan in multiplayer is free. Everyone keeps in our game, but a free mulligan is an option for flavour. |
| 903.8 | Commander tax: +{2} for each previous cast from the command zone. Teysa's recast costs {4}{W}{B}. |
| 903.9a | A commander that is exiled (Swords) can go to the command zone. |
| 704.6c / 903.10a | 21+ **combat** damage from one commander makes that player lose. Trample damage to the player counts. |
| 725.2 | Monarch draws at their end step. Combat damage to the monarch steals it. |
| 725.4 | If the monarch leaves the game, the active player becomes monarch. |
| 800.4a, 800.4k | A player who leaves takes all their objects with them, and their turns are skipped. |
| 702.11b | Hexproof only stops targeting by opponents. Auras *on* Uril are still fair game. |
| 702.19b, 702.7b | Trample assigns lethal damage to the blocker and the rest to the player. First strike damage comes in its own step. |

Card rulings that matter (Scryfall/Gatherer rulings for Teysa Karlov, 2019-01-25):
- Teysa doubles *any* trigger caused by a creature dying, which covers Zulaport Cutthroat and Pitiless Plunderer.
- "Whenever you sacrifice" triggers are *not* doubled.
- Each doubled instance chooses its own targets.

Every card's Oracle text in this doc was pulled from the Scryfall API on 2026-10-21. The build will bake it into a JSON file (§4.2).

### Licensing
- **WotC Fan Content Policy** (last updated 2017-11-15): fan content must be free (no paywall or sign-up), so donations and ads are fine. It must carry this disclaimer:
  > *Life Dial is unofficial Fan Content permitted under the Fan Content Policy. Not approved/endorsed by Wizards. Portions of the materials used are property of Wizards of the Coast. ©Wizards of the Coast LLC.*
- We can't use WotC logos, and that includes **the mana symbol graphics**. Mini cards are small enough that each pip is a single coloured dot, which sidesteps this entirely. The tour's `{1}` / `{C}` pips should get the same check.
- **No WotC card art** is copied verbatim. All art is ours, drawn in Aseprite.
- **Scryfall data** may be used in free software that adds value. We can't imply Scryfall endorses us or paywall the data. API calls need an accurate `User-Agent` and an `Accept` header, and there's a rate limit (I tripped it at ~20 requests/second; `/cards/collection` takes 75 names per call). We bake the data at build time and never call Scryfall from visitors' browsers. Credit: "Card data courtesy of Scryfall."

### Animation references
- **MTG Arena:**
  - A cast card zooms up big before it resolves.
  - Creatures "pop out" of their card and lunge when they attack.
  - Some abilities make a card glow.
  - Targeting draws an arrow from source to target.
  - The stack is a column on the right.
  - We borrow: cast zoom, lunge, glow on trigger, targeting arrows, and a visible stack for the counter and response moments.
- **Balatro:**
  - The game is LÖVE/Lua and its source is readable (not licensed for reuse).
  - A port of its card hover gives the feel:
    - Idle sway: rotation `sin(t)·0.0018 rad`, position ±0.44 px on out-of-phase sines.
    - Drag tilt clamped to ±0.3 rad, decaying ×0.8 per frame.
    - Hover scale lerps toward 1.05 at weight 0.25.
  - Juice: score count-ups, chip × mult, pop text, the dissolve shader.
  - We already use all of this on the Dial (DESIGN.md "things are never still", the swirl, callout stickers).
- **Rubber hose / Cuphead:**
  - White gloves with **three fingers and a thumb**.
  - Three stitched "darts" on the back of the glove.
  - A cuff, and noodle arms with no elbows.
  - Studio MDHR drew Cuphead "on the ones" at **24 fps**, while movement runs at 60 fps. The pose changes at 24 fps over smooth 60 fps motion, and that mix is what reads as "old cartoon".
  - They left in small imperfections, which for us means a 1-pixel line boil on the big glove.
- **Motion principles** (Disney's 12 applied to UI):
  - Arcs, not straight lines.
  - Anticipation before big moves (kept short).
  - Squash and stretch.
  - Follow-through: fingers lag the palm by a few frames.
  - Ease-out for entrances, ease-in for exits, springs for overshoot.
  - Timing: 100–200 ms for micro moves, 300–600 ms for travel.

---

## 2. The game

### Table
| Seat | Player | Commander (colour identity) | Plan | Dial features it shows |
|---|---|---|---|---|
| 0 | **Uril** | Uril, the Miststalker (RGW): 5/5 hexproof, +2/+2 per Aura | Aura voltron | commander damage, elimination at 21, monarch steal |
| 1 | **Talrand** | Talrand, Sky Summoner (U): drakes from instants and sorceries | Counterspells and flyers | life edits, counter moment |
| 2 | **Marchesa** | Queen Marchesa (RWB): deathtouch, haste, makes you monarch | Monarch politics | monarch, Assassin tokens, the undo moment |
| 3 | **Teysa** | Teysa Karlov (WB): death triggers trigger twice | Aristocrats | black heart drain, commander tax, victory |

The Dial's **Who starts** roulette lands on Uril, and turns go 0 → 1 → 2 → 3.

### Libraries (fixed, top to bottom)

**Uril**
- Opening hand: Forest, Mountain, Plains, Sol Ring, Cultivate, Rancor, Ethereal Armor.
- Draws: R1 Jungle Shrine · R2 Swords to Plowshares · R3 Forest · R4 Boros Charm · R4 end (monarch) All That Glitters · R5 Mountain · R5 end (monarch) Exotic Orchard.

**Talrand**
- Opening hand: Island ×3, Mind Stone, Counterspell, Preordain, Brainstorm.
- Draws: R1 Island · R2 Opt · R3 Fact or Fiction · R4 Island · Preordain draws Island · Opt draws Cyclonic Rift · R5 Swan Song.
- Fact or Fiction reveals Island, Island, Ponder, Mystic Remora, Rhystic Study. Teysa splits Rhystic Study + Mystic Remora from the rest, and Talrand takes that pile.
- Brainstorm draws Island, Island, Sleight of Hand and puts back both Islands.
- **Talrand must never draw instant-speed creature removal or an artifact counter.** Pongify or Arcane Denial would stop the pop-off and make the script wrong. The checker should assert this.

**Marchesa**
- Opening hand: Nomad Outpost, Mountain, Plains, Swamp, Talisman of Conviction, Mortify, Kolaghan's Command.
- Draws: R1 Sacred Foundry · R2 Lightning Greaves · R3 Arcane Signet · R3 end (monarch) Anguished Unmaking · R4 Bitterblossom · R4 end (monarch) Utter End.

**Teysa**
- Opening hand: Swamp, Plains, Godless Shrine, Orzhov Signet, Viscera Seer, Reassembling Skeleton, Zulaport Cutthroat.
- Draws: R1 Swamp · R2 Pitiless Plunderer · R3 Command Tower · R4 Ashnod's Altar · R5 Blood Artist.

### Turn by turn
How to read the Dial column:
- `±n Seat` is a life edit.
- `CMDR` is the commander damage flow.
- `HEART` is the black heart drain.
- `MON` sets the monarch.

| # | Turn | What happens | Dial | Life U/T/M/Ty |
|---|---|---|---|---|
| 0 | setup | Commanders go to the command zone, 7-card hands, everyone keeps. | NEW GAME 4p 40 · WHO STARTS → Uril | 40/40/40/40 |
| 1 | Uril R1 | Forest. Tap it for **Sol Ring**. | | |
| 2 | Talrand R1 | Island. | | |
| 3 | Marchesa R1 | Nomad Outpost (enters tapped). | | |
| 4 | Teysa R1 | Swamp, **Viscera Seer**. | | |
| 5 | Uril R2 | Mountain. **Cultivate** (Forest + Sol Ring) fetches a Plains onto the battlefield tapped and a Forest to hand. | | |
| 6 | Talrand R2 | Island, **Mind Stone**. | | |
| 7 | Marchesa R2 | Mountain, **Talisman of Conviction**. | | |
| 8 | Teysa R2 | **Godless Shrine**, paying 2 life so it enters untapped. **Orzhov Signet**. | −2 Teysa | 40/40/40/38 |
| 9 | Uril R3 | Plains. Casts **Uril** (R Mountain, G Forest, W Plains, 2 from Sol Ring), then **Ethereal Armor** with the other Plains. Uril is 8/8 first strike, summoning sick. | | |
| 10 | Talrand R3 | Island. Casts **Talrand** with 3 Islands + Mind Stone. Tapped out. | | |
| 11 | Marchesa R3 | Plains. Casts **Queen Marchesa** and becomes **monarch**. Haste: attacks the Talrand player for 3. Talrand doesn't block, since deathtouch would kill his commander. Monarch draw at end step. | MON Marchesa · CMDR Talrand ← Marchesa 3 | 40/37/40/38 |
| 12 | Teysa R3 | Plains. Swamp {B} + Plains {W} + Shrine into Signet {W}{B} pays for **Teysa**. | | |
| 13 | Uril R4 | Forest, **Rancor** → Uril is **13/11** first strike, trample. Attacks **Marchesa**, who is tapped from attacking on her turn and can't block. 13 commander damage. **Uril steals monarch.** Holds a Plains open. Monarch draw: All That Glitters. | CMDR Marchesa ← Uril 13 · MON Uril | 40/37/27/38 |
| 14 | Talrand R4 | Island. **Preordain** → Drake. **Opt** → Drake. Holds Island, Island, Mind Stone. | | |
| 15 | Marchesa R4 | Upkeep: an opponent is monarch → 1/1 deathtouch, haste **Assassin**. Swamp. **Mortify** the **Ethereal Armor**: Uril has hexproof but his Aura doesn't. Uril drops to 9/7 trample with no first strike. **Lightning Greaves**, equip {0} to Marchesa (she's now tapped out, which matters next turn). Marchesa and the Assassin attack the Uril player, whose commander is tapped. She **retakes monarch**. *Undo moment:* her glove opens Talrand's seat by mistake, hits −1, taps the rewind chip, then edits Uril. | −1 Talrand → UNDO · CMDR Uril ← Marchesa 3 · −1 Uril · MON Marchesa | 36/37/27/38 |
| 16 | Teysa R4 | Swamp. **Pitiless Plunderer**. End step: Uril casts **Swords to Plowshares** on Teysa with the Plains he held. Teysa's controller gains 2 (her power), and **Teysa goes to the command zone**. | +2 Teysa | 36/37/27/40 |
| 17 | Uril R5 | Mountain. **All That Glitters** → Talrand **Counterspells** it with the Islands held since R4, making a third Drake. Uril (9/7 trample) attacks Marchesa: she and the Assassin are tapped, and she's tapped out, so no Utter End. 13 + 9 = **22 commander damage. Marchesa loses.** Monarch passes to the active player, Uril. | CMDR Marchesa ← Uril 9 → skull · MON Uril | 36/37/✕/40 |
| 18 | Talrand R5 | Island. **Fact or Fiction** → Drake (Teysa splits the piles). **Brainstorm** → Drake. Drakes 1–3 aren't summoning sick, and attack Teysa in the air for 6. One Island left open, holding **Swan Song**. | −6 Teysa | 36/37/✕/34 |
| 19 | Teysa R5 | **The pop-off** (below). | HEART Teysa 5 · +5 Teysa · HEART Teysa 32 → victory | ≤0/≤0/✕/39 |

### The pop-off (Teysa R5)
1. Command Tower. **Zulaport Cutthroat** (Swamp + Plains).
2. **Ashnod's Altar** (Swamp, Shrine, Command Tower). All lands are tapped, and Orzhov Signet is still untapped.
3. Sacrifice **Viscera Seer** to the Altar for {C}{C}. Zulaport: each opponent −1, Teysa +1. Plunderer: a Treasure.
4. Cast **Reassembling Skeleton** from hand with {C} and the Treasure's {B}. One {C} floats.
5. **Loop ×4:**
   1. Sacrifice Skeleton for {C}{C}, which triggers Zulaport and makes a Treasure.
   2. Return Skeleton for {1}{B}, paid with {C} and the Treasure.
   3. Net +{C} per loop, so the pool reaches 5 {C}.
6. Orzhov Signet ({1} from the pool) → {W}{B}. **Recast Teysa for {4}{W}{B}** (tax paid). The camera beat: Teysa returns.
   - Opponents are now Uril 31 and Talrand 32. Teysa is at 39.
7. With Teysa, every Skeleton death **triggers Zulaport twice** (−2 each opponent) and **Plunderer twice** (2 Treasures). Teysa announces 16 loops. Both opponents hit ≤0 on the 16th, and Teysa wins.
   - Talrand's Swan Song can't help. It only counters enchantments, instants and sorceries, and everything here is an artifact, creatures or abilities. Arena-style, the card glows red with "NO TARGET".

On the Dial:
1. HEART 5 is the first five drains, then +5 on Teysa.
2. The infinite: HEART 32 using MULT ×10 (3 clicks) and ×1 (2 clicks), then PRESS. The shockwave kills both, and the Dial plays the victory screen.
3. Teysa's own +32 is skipped, the way real players stop counting once the game is won.

### Checking accuracy
`node docs/demo_game/check_game.mjs` (add `-v` for every event) replays `firmware/web/demo/script.js`
through `engine.js`, the same rules engine the page uses, so the checked game and the shown game
are one file. The engine throws on anything illegal:
- Timing (sorcery speed, one land a turn, turn order skipping players who left).
- Every spell and ability paid from that player's **untapped** sources, colour by colour, including mana held through other players' turns, filters (Signet), Treasures and the floating pool in the pop-off.
- Summoning sickness (haste from Marchesa, the Assassin and Greaves), tapped and flying-aware blockers for every `noBlockers` attack.
- Targets: hexproof (Uril can be enchanted by Uril's player, not by opponents), shroud (Greaves), legal target types.
- Draws match the library, hand size at cleanup (the script has no discards), Cultivate searches, scry/FoF/Brainstorm choices.
- Triggers are the engine's, not the script's: Talrand's Drakes, Marchesa's monarch and Assassin, monarch end-step draws and steals (725.2), Zulaport and Plunderer doubled by Teysa, Rancor returning, commanders going home (903.9a), 704.6c/903.10a losses, 800.4a and 725.4 when a player leaves.

On top of that the checker asserts each beat's `expect` (the life column above, Uril's P/T, commander damage, tax, pool), every card's colour identity and singleton, that a model Dial driven by the `dial` ops agrees with the game after every beat, and that no opponent can afford an instant that answers the pop-off when it starts (Talrand's Cyclonic Rift costs 2 and he has 1 Island; Swan Song has no target).

It passes: Uril 0, Talrand 0, Teysa wins. (The Dial shows Uril at −1: one HEART 32 for both, where the game stops at the drain that kills him. Dead totals aren't compared.)

Evan does a final read as a Commander player.

### Timing (≈ 2:30)
| Section | Time |
|---|---|
| Intro and Who starts | 8 s |
| R1 | 4 × 3 s |
| R2 | 4 × 4 s |
| R3 | ~30 s |
| R4 | ~40 s (the busiest round) |
| R5 | ~35 s |
| Pop-off | ~20 s: the loop speeds up like a Balatro score tally |
| Victory | 5 s |

---

## 3. What it looks like

### Layout
- **Desktop: the Dial is the table.**
  - The Dial stays centred where it is now. The 4 player zones sit around it at the same angles as their Dial seats (overview ring positions), so a glove's path to "its" seat is short and obvious.
  - Each zone has:
    - A face-up mini hand (a fanned row of 7–8 cards).
    - The battlefield (lands in a compact row, nonlands bigger).
    - The command zone (the commander's slot with a tax badge "+2").
    - A name plate in the Dial's seat colour.
- **Stack:** casts zoom to the centre, *above* the Dial, as an Arena-style big card with the real Oracle text, then resolve to the battlefield. Counter and response moments stack slightly offset cards.
- **Phone (portrait):**
  - The Dial sits at the bottom (it's the one you touch).
  - The 4 zones are a 2×2 grid of thin strips above it, showing only commander, battlefield and hand count.
  - Cast zoom overlays the top half.
- **Captions:** a one-line log ticker ("Uril casts Rancor on Uril, the Miststalker"). It's an Arena-style game log, gives screen-reader text, and lets anyone check the plays.

### Cards
- **Mini card:** tiny, about 16×22 px at the page's pixel scale. Detail isn't the goal; you only need to tell cards apart at a glance.
  - Frame colour: W, U, B, R, G, gold for multicolour, grey for artifacts, tan for lands.
  - A 12×8 pixel icon: one bold silhouette per card.
  - Cost pips are **1-pixel coloured dots** along the top edge (W, U, B, R, G, grey for generic).
  - A P/T chip on creatures.
- **Zoom card:** 120×168 (still pixel art, cost as bigger dots), with the name in the pixel font, type line, and Oracle text from the baked JSON. Hovering or tapping any mini card shows it (and pauses playback).
- **Art:** one Aseprite Lua generator in the current pipeline (`art/scripts/make_cards.lua`) for ~45 cards plus tokens (Drake, Assassin, Treasure).
  - Basic lands share one template with 5 palettes.
  - Each icon is a small, original, readable symbol: Sol Ring is our existing Sol, Rancor a claw, Teysa a scale, a Skeleton.
- **Commander icons** reuse the seat colour so cards, plates, gloves and Dial seats all match.

### Card animations (Arena reads + Balatro juice)
| Moment | Animation |
|---|---|
| Draw | Card slides from the library stack, flips, and settles into the hand fan with a spring. |
| Cast | Card lifts from the hand with a wobble, arcs to the stack, and zooms. Cost dots "spend" by tapping lands (lands rotate 90° with a dust puff). |
| Resolve | Zoom card shrinks along an arc onto the battlefield with a squash on landing and a short juice-up (scale 1.15 → 1, rotation jitter). |
| Trigger | Source card glows and bounces. A callout sticker pops ("DRAKE!", "TREASURE", "×2"). An arrow marches to the target. |
| Attack | Creature tilts back (anticipation), lunges along an arc toward the defender's zone, and a damage number flies to the defender. |
| Counter | Counterspell slams onto the spell on the stack: hit-stop, then the countered card cracks and dissolves. |
| Exile / death | Balatro dissolve (Swords on Teysa), or burn and crumble (creatures). The commander floats to the command zone and a "+2" tax badge appears. |
| Monarch | A crown hops between name plates. |
| Elimination | The zone desaturates and the cards fall away. The Dial's skull plays at the same time. |
| Pop-off | Loop counter "LOOP ×1 … ×16" with chip × mult flames. Every pass speeds up. Treasures pile up and Zulaport pulses twice per loop. |

### The gloves
**One glove, one size of art, floating like Rayman's** (Evan, 2026-10-22: the hi-res big glove looked uncanny, and floating hands don't need arms).
- White, three fingers and a thumb, a cuff in the **seat colour**, pixel-drawn at card scale in the Balatro palette with a dark outline.
- It hovers by its owner's zone, about card-sized.
- **Reaching the Dial is a perspective change, not a quality change:** the camera is close and the Dial is tall, so the glove rises toward the camera. The same pixels scale up to about half the Dial across, and its shadow stays down on the table, falling further away (down-right) and spreading as the hand climbs. A press brings the hand back down toward its shadow.

**The swoop** (zone → Dial), about 600 ms:
1. **Anticipation:** a 120 ms dip back and squash.
2. **Travel** along a cubic Bézier arc. Control points push the path outward, so it curves around the Dial instead of cutting across it.
   - Rotation follows the path's tangent.
   - Scale eases up from card size as the glove rises (the same sprite, bigger pixels).
3. **Overshoot and settle** on the target (spring).
4. **Fingers follow through:** finger frames lag the palm by 2–3 frames.
5. The return trip is the same in reverse, but faster (ease-in) and with a little wave.

Position moves at 60 fps. **Pose frames step at 24 fps**, Cuphead-style. (No line boil: at the Dial one art pixel is several screen pixels, so a 1 px boil would read as a wobble.)

**Pose set** (each 4–8 frames):

| Pose | Used for |
|---|---|
| idle bounce | waiting by the zone |
| point | about to tap |
| tap | the finger presses and bends (squash) |
| press | flat palm pushes the bezel bottom |
| grip-turn | thumb and finger pinch the bezel and twist; frames match the Dial's existing grip0..3 detents |
| hold | press, wait, then a wiggle |
| thumbs up | after a good play, and big beside the Dial at victory |
| fist shake | on taking damage |
| wave | goodbye at elimination |

Gloves also do the small table jobs: tapping lands, pushing a card forward to attack, and splitting the Fact or Fiction piles.

---

## 4. How it's built

### 4.1 Pieces
```
firmware/web/demo/
  script.js      the game: seats, libraries, beats (see 4.3), captions
  engine.js      rules-light engine: replays ops, throws on illegal play, emits events, snapshots
  cards.json     baked Scryfall data (name, cost, type, oracle, P/T, colours, identity) + tokens
  driver.js      Dial verbs → firmware inputs, asserted against the state line, with recovery
  table.js       the table: zones, mini cards, stack, cast zoom, juice (DOM, see §6)
  gloves.js      floating sprite gloves: Bézier swoop, rise + table shadow, 24 fps poses, detent-synced grip
  gloves.png/.json  the glove atlas (one row per pose, hotspot per frame), from make_gloves.lua
  player.js      timeline: beats, pause/resume/exit, x2, HUD, pop-off tally, storage snapshot
  demo.css       the table's look
firmware/tools/bake_cards.mjs     Scryfall /cards/collection → cards.json (run by hand)
firmware/tools/demo_headless.mjs  plays the whole demo in headless Chromium; fails on any mismatch
docs/demo_game/check_game.mjs     the rules checker (above)
art/scripts/make_cards.lua, make_gloves.lua → PNG atlas + JSON (both done; build_all.sh copies card_art.* here)
```
The page loads `demo/*` lazily, only when the demo starts. The firmware sources don't change;
the web layer gained `web_reboot` (re-run `setup()` to swap the saved table in and out) and
`web_warp` (the stub's `millis()` runs N× fast while the driver walks out of the Sol tour).

### 4.2 Driving the real Dial
- **Verbs:** `newGame(4, 40)`, `whoStarts()`, `pass()`, `life(seat, n)`, `cmdr(victim, attacker, n)`, `heart(seat, n)`, `monarch(seat)`, `undo()`.
  - Each compiles to the inputs a person would make, using the existing `web_turn` / `web_button` / `web_touch` exports and the seat and chip coordinates the harness already knows.
  - MULT is used for big numbers.
- **After every verb** the driver sends `s` and parses the state line (`life=`, `monarch=`, `alive=`, `turn=`, `screen=`). If the state doesn't match the script, it retries once, then falls back to a silent `serial` fix and logs it. A visitor never sees a wrong total.
- **Glove sync:** the driver emits each input as an event, and the glove animation *waits on it*. The tap lands exactly when the finger touches, and each knob detent fires on a grip-turn frame.
- **Determinism:** `esp_random()` is `Math.random()` in the web build. The press that makes the table also spins the roulette, so the driver swaps `Math.random` for exactly the two draws in that frame (winner `r % n`, extra spin `r % 3`) and the roulette lands on Uril. The firmware stays unmodified.
- **The visitor's own game is safe:** before the demo starts, every `lifedial.*` localStorage key (the NVS table and settings) is snapshotted into `lifedial.web.demo`, the demo boots a fresh table with hints OFF (the harness lesson: first-time tips eat an input), and on exit the keys are restored byte for byte and `web_reboot` reloads them. If the page closes mid-demo, the next load restores the snapshot before the firmware boots.
- **First visits:** the Sol tour starts on its own, so the driver walks out of it with real inputs (press, turn, tap, hold, then HOLD to leave) with the firmware clock warped 6× so its dwells don't take 10 s.
- **Recovery:** a starved frame can turn a press into a hold. If a verb lands somewhere unexpected, the driver backs out to the overview, redoes the verb if it hadn't taken effect, else lets the state check put the totals right (and logs it).

### 4.3 The script format
Beats are plain data, so a tool can check them:
```js
{ turn: "Uril R4", caption: "Rancor makes Uril 13/11 first strike, trample...", do: [
    ["turn", "uril", { draw: "Boros Charm" }],
    ["land", "uril", "Forest#2"],
    ["cast", "uril", "Rancor", { pay: ["Forest#2"], target: "uril:Uril, the Miststalker" }],
    ["attack", "uril", ["Uril, the Miststalker"], "marchesa", { noBlockers: true }],
    ["dial", "uril", "cmdr", 2, 0, 13],
    ["dial", "uril", "monarch", 0],
    ["end", "uril"] ], expect: { life: [40, 37, 27, 38], monarch: 0, pt: { "uril:Uril, the Miststalker": [13, 11] } } }
```
`check_game.mjs` and the page read the same file, so the shown game and the checked game can't drift apart.

### 4.4 Playback rules
- **WATCH A GAME** button in the panel.
- **Attract mode:** starts after 60 s idle on the PLAY card or the overview, only if no game is in progress (all seats at their starting life, nobody out, no tour). It's off when reduced motion is set (`.still`). Any input ends it (no pause chip) and puts the PLAY card back if it was up.
- **Any input** on the Dial, a key, or a click on the table:
  1. Pauses playback.
  2. The gloves wave and leave.
  3. A "RESUME / EXIT DEMO" chip appears.
  - Exiting restores the snapshot.
  - Card hover pauses too, and so does a hidden tab.
- **Reduced motion:** cuts instead of swoops, poses hold one frame, captions stay.
- **Performance:** the table is one Canvas2D at an integer pixel scale and draws only changed regions plus active sprites. Target 60 fps on a mid phone, with the wasm Dial as it is now.

---

## 5. Build order
| Step | What | Done when | Status |
|---|---|---|---|
| 1 | Script as data + checker reads it + card bake | the checker passes on `script.js` | **done** |
| 2 | **Driver** with placeholder cards and glove | the whole game plays on the real Dial and ends on the victory screen; state asserts all green | **done**: `demo_headless.mjs` passes (Dial −1/0/18/39 on victory, 0 fixes), also at 4× CPU throttling |
| 3 | Card art generator + mini/zoom card renderer + hover tooltip | all ~45 cards readable at mini size | **done**: `art/scripts/make_cards.lua` draws all 52 faces (16×22, 1-px cost dots, 12×8 icon, text box with the mana a land/rock makes) and 24×16 zoom art into `card_art.png` + `.json`; table and zoom card use it |
| 4 | Table layout (desktop ring + phone grid) and card animations | every moment in §3 plays | done: draw back-to-face flip + spring settle, cast zoom + arrow, resolve, tap, trigger glow + sticker, attack lunge, counter crack, pixel-block burn dissolve, command zone, crown hop, elimination, Treasure pile, FoF face-up reveal + pile split + chosen-pile flights. Reduced motion skips the three new animations |
| 5 | Gloves: sprites, swoop, poses, 24 fps stepping, line boil | the gloves feel like a cartoon | **done**: `make_gloves.lua` draws 9 poses (46 frames) from one rig at card scale, cuff recoloured per seat on the page. No arms; reaching the Dial scales the same pixels up with a table shadow that drops away. Poses step at 24 fps, pose changes land 2–3 frames after the palm moves, one grip frame per detent. Thumbs up after an attack / the crown / a counter, fist on damage, wave when out or paused, a big thumbs up beside the Dial at victory. Left-side seats are left hands. Dropped: the hi-res big glove, line boil, the clap. **Weight** (2026-10-22): moves follow a mass on a spring (slow start, ~6% overshoot, settle), the palm swings behind the fingertip as a damped pendulum, and Dial contact is a 45 ms hit-stop + squash + a 2 px Dial nudge on taps. The hotspot never moves, so inputs land where they did |
| 6 | Pop-off finale, captions, sound, credits | full run at about 2:30 | tally (LOOP n × DRAIN 2, accelerating, flames), captions + log, credits done; **2:46** headless at 1600×900 (2:39 at 390×844) after the weight and card-animation passes: over the 2:30 budget. Page SFX to do (the Dial's own audio plays) |
| 7 | Attract mode, pause/resume, localStorage snapshot, reduced motion, phone pass, perf | handed to playtesters | all in, first pass; needs a real-phone pass |

Steps 2 and 3 can run in parallel (separate files). Per the usual setup, Codex threads take well-scoped slices (bake script, card generator, driver verbs) and Claude reviews each diff.

## 6. Changes from the plan
Made while building, for Evan to check:
- **No PASS.** The v2 overview is turnless: a press there opens the selected player, and nothing on the Dial tracks turns, so "a press on the overview" can't pass the turn. The script doesn't touch the Dial between turns (the table's TURN badge and round pill carry it). The driver still has a `pass(seat)` verb (turns the overview to that seat) if we want it back.
- **Marchesa deals commander damage.** She is a commander, so her hits go in as CMDR: Talrand ← Marchesa 3 (R3) and Uril ← Marchesa 3 plus −1 for the Assassin (R4). Same life totals, two more commander-damage showcases.
- **Fact or Fiction:** Talrand takes the strong pile (Rhystic Study + Mystic Remora) rather than the lands, which is what a Talrand player would do. It changes nothing downstream.
- **The table is DOM, not Canvas2D.** Cards are elements moved by transform each frame: crisp Oracle text, real hover and screen-reader labels for free, and it holds 60 fps with ~120 cards. Pixel-art card faces will drop in as images.
- **Cards follow the engine by identity.** After each op the table reconciles its cards with the engine's snapshot, so a card that leaves the hand and shows up on the stack is the same element and flies there; animations aren't scripted per card.

## 7. Risks
- **Art volume:** ~45 cards and ~10 glove poses at two scales. Mitigation: a shared card template with icon-only art per card, and gloves first as one master drawing at big scale (mini = downscaled pose subset).
- **Driver drift:** UI changes in the firmware (a moved chip, a new tip) break the coordinates. Mitigation: state asserts on every verb, plus a CI job that runs the demo headless on each build and fails on any mismatch.
- **Rules errors:** Mitigation: the checker, baked Oracle text, and Evan's review. Anything the checker can't model (e.g. "why didn't X block?") goes in the captions.
- **Phone space:** 4 zones + a Dial in portrait is tight. Mitigation: the strip view, with the cast zoom as the main event.

## Sources
- [Comprehensive Rules (2026-09-25)](https://magic.wizards.com/en/rules)
- [Commander format](https://magic.wizards.com/en/formats/commander)
- [Fan Content Policy](https://company.wizards.com/en/legal/fancontentpolicy)
- [Scryfall API docs](https://scryfall.com/docs/api)
- [EDHREC: Reassembling Skeleton + Pitiless Plunderer + Ashnod's Altar](https://edhrec.com/combos/b/1580-2034-4871)
- [Balatro card hover port (Godot Shaders)](https://godotshaders.com/shader/balatro-card-hover/)
- [Balatro source is readable (GameFromScratch)](https://gamefromscratch.com/balatro-made-with-love-love2d-that-is/)
- [MTG Arena Zone: Playing a match](https://mtgazone.com/playing-a-match/)
- [Arena's best animations](https://www.gamersdecide.com/articles/mtg-arena-best-animations)
- [Inverse: Cuphead's cartoon techniques](https://www.inverse.com/article/36647-xbox-one-cuphead-animation)
- [Windows Central: how Cuphead animates](https://windowscentral.com/check-out-how-cuphead-team-makes-its-cool-looking-2d-animations)
- [Proko: drawing cartoon hands](https://www.proko.com/how-to-draw-cartoon-hands-comic-cartoon-and-mickey-mouse/)
- [Noodle arms & gloves](https://samuelbrucemed3005m.blogs.lincoln.ac.uk/2018/02/13/week-3-noodle-arms-gloves)
- [Disney principles in UI animation](https://blog.marvelapp.com/disneys-motion-principles-in-designing-interface-animations/)
