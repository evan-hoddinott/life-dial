# Life Dial v2.1: more juice

Builds on [UX_V2.md](UX_V2.md). The sources and what each one contributes:
- **Jan Willem Nijman, "The Art of Screenshake"** (Vlambeer): muzzle flash whose first frame is a circle, impact effect, hit animation, knockback, permanence, camera kick, and "sleep" (pausing the game on a hit).
- **Balatro:** big text popups, a background that reacts to the score, and the end-of-run summary.
- **Throneforge** (MTG app): commander damage is dealt by swiping *from one player to another*, so direction itself explains the action.

## Input change (playtest feedback)
- On the player screen, turning the knob makes **quick life edits** only.
- **HOLD unlocks the buttons:** the number dims, a gold cursor moves along the bottom arc as you turn, PRESS picks, and HOLD again backs out.
- **MULT becomes a red chip in that arc** (×1 / ×5 / ×10). It applies to every counter and to commander damage, and stays visible next to the number whenever it's above ×1.
- Initiative moves into MORE to make room.

## Effects

### E1. Commander arrows
- **Who-hit step:** an animated arrow curves from the attacker's seat to the victim's seat along a 34 px arc inside the seat ring, taking the shorter way around.
  - It's drawn *under* the seats, as 2 px red dots marching toward the victim.
  - An arrowhead at the victim's end follows the arc's direction.
  - It re-aims as you turn to a different attacker.
- **DEAL plays the hit on the overview:**
  1. A muzzle flash (a white circle for one frame) at the attacker.
  2. An orb with a 3-dot trail flies along the arc in 220 ms, easing in.
  3. **Hit-stop:** the screen freezes for 70 ms on impact.
  4. The victim's seat flashes white for one frame and gets **knocked back** 3 px outward, then springs home. The attacker **recoils** 2 px.
  5. The screen gets a **directional kick** along the line of travel, not a random shake.
  6. The sword marker on the attacker's seat stays, as it does now.
- **CMDR MAP** (table menu): every running commander total drawn as an arrow from source seat to victim seat.
  - Color shows danger: gray under 10, orange 10–14, red 15–17, flashing red at 18+.
  - Turn to select a seat. Its incoming arrows light up with their amounts, the rest dim, and the top cap reads `TO P3`.

### E2. Callout stickers (`art/scripts/make_callouts.lua`)
Each one stamps in over the number: the first frame is pure white, then it springs from 8 px above, holds about 0.9 s, and dithers out. Only one shows at a time, queued.

| Sticker | When |
|---|---|
| **OUCH!** | 7 or more damage in one batch, or a commander hit of 7 or more |
| **LETHAL** | a player is eliminated (shown before the defeat splash) |
| **SAVED!** | 7 or more life gained in one batch |
| **CROWN!** | someone takes monarch |
| **NAT 20** | the d20 lands on 20 |
| **OOF!** | the d20 lands on 1 |

### E3. The background reacts
- The swirl runs off an accumulated phase instead of the clock. Damage spikes it to 4× speed, easing back down over 600 ms, the way Balatro's swirl surges while it scores.
- **Heartbeat:** when the player on screen is at 5 life or less, the outer ring of the swirl pulses red twice every 900 ms.

### E4. Death dissolve
When a seat is eliminated, its chip **dissolves** over 700 ms: pixels drop out in a dithered pattern, and each one becomes an orange ember that drifts up. LETHAL stamps in at the same time, and the defeat splash follows.

### E5. Permanence: battle scars
A seat chip shows a crack once it has taken 10 or more commander damage from any one source, and a heavier crack at 15 or more (`art/scripts/make_extras.lua`). It's at-a-glance tension without reading any numbers.

### E6. Run summary
After the victory splash, four Balatro-style cards flip in one at a time (`summary_card`, with the band remapped per card). Turn, tap or press to see the next one.

| Card | Band | Shows |
|---|---|---|
| **BIG HIT** | red | largest single damage batch, and who took it |
| **DEALT** | orange | most commander damage dealt, and by whom |
| **HEALED** | green | most life gained over the game, and who gained it |
| **TIME** | gold | game length, mm:ss |

The stats live in the saved table, so they survive a restart.

## Sources
- [The Art of Screenshake technique list (Univ. Bayreuth, GxD 10 Game Feel)](https://medienwissenschaft.uni-bayreuth.de/wp-content/uploads/GxD-10-Game-Feel.pdf)
- [Making Game "Feel" (infovore)](https://infovore.org/?p=5275)
- [Throneforge – MtG Lifetracker](https://apps.apple.com/ci/app/throneforge-mtg-lifetracker/id6448799979)
- [Moxtopper / MTG life counter apps](https://apps.apple.com/app/id1492579694)
- [Dragon Counter](https://apps.apple.com/app/id1489274043)
