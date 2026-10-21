# Life Dial — design

> v2 interaction redesign (turnless overview, two-step commander damage,
> button prompts): see [docs/UX_V2.md](docs/UX_V2.md).
> v2.2 (black heart "each opponent", undo shortcut, per-visit MULT, auto-dim):
> see [docs/UX_V2_2.md](docs/UX_V2_2.md).

One M5Stack Dial sits in the middle of the table and tracks a whole pod of
**2–8 players**. The round screen is the table: each player owns a *seat* on
the ring, pointing at where they sit.

## Why it should feel like Balatro

What Balatro gets right, and what we take from it:

| Balatro | On the Dial |
|---|---|
| **Layered feedback.** Every scoring event fires motion + number + particles + sound + color at once. | Every knob click pops the number, flashes it red/green, bursts particles, shakes the screen and plays a note. |
| **Escalation.** Bigger moments get bigger reactions: shake scales with score, flames on huge hands. | Shake grows with the size of the current batch. A swing of 7+ in one batch sets the number **on fire** and drops a bass hit. |
| **Pitch ladder.** Each chip/mult trigger plays the next note up, so a long combo *sounds* like it's building. | Consecutive clicks in one direction climb a pentatonic scale. Spinning the knob plays a run. |
| **Color as language.** Blue chips, red mult, gold money; values read without labels. | Red = damage, green = life gain/poison, gold = monarch/turn/wins, plus one color per seat used everywhere for that player. |
| **Things are never still.** Cards idle-sway, the background swirls, everything springs. | Swirl background, idle bob on numbers and seats, spring-overshoot on selection. |
| **Committed CRT fiction.** Scanlines, vignette and glow everywhere, never toggled per screen. | Every other device row is drawn dimmer (scanlines), with a dithered vignette and bezel on every screen. |
| **Anticipation.** Watching the score climb before you know if you cleared the blind. | The who-goes-first roulette decelerates around the seats; dice tumble before landing; big damage rolls down instead of jumping. |
| **Simple core, depth on top.** Poker hands anyone knows; jokers add depth. | Knob = life, tap = choose, press = next turn. Everything else is one tap away. |

## Flow

```
Title ─press─▶ Players (2–8) ─▶ Starting life (20/25/30/40) ─▶ Who starts? (roulette) ─▶ Arena
```

### Arena (main screen)
- The **ring** shows every seat as a colored disc with that player's life.
  Dead players show a skull; the monarch/initiative holder wears a marker.
- The **center** shows the *selected* player big, in their seat color, over a
  swirl in their color.
- **Knob**: change the selected player's life.
- **Tap a seat**: select that player.
- **Press**: pass the turn to the next living player (turn marker moves, the
  selection follows, and the round counter ticks).
- **Press + turn** (*mult*): every click counts ×5 (or ×10, in settings), with
  a red ×N chip on the number, Balatro's mult. Works on every counter.
- **Tap the center**: that player's menu.
- **Hold**: table menu.

### Player menu (ring of icons, turn or tap to choose)
Poison · Commander damage · Energy · Experience · Rad · Monarch · Initiative ·
City's blessing · Back

- **Commander damage**: the ring shows the opponents; tap who's hitting you,
  turn the knob for the amount. It also comes off life, as the rules say.
- **Monarch / Initiative** are unique: taking one moves it from whoever had it.

### Table menu
Dice · Coin · Who starts · Day/Night · Undo · Settings · New game · Back

### Settings
Music · Volume · Speaker (buzzer / Unit Synth) · Mult step (×5/×10) ·
Brightness · CRT lines · Auto-turn · Knob direction · Reset (press twice)

- **Dice**: ring of d4 d6 d8 d10 d12 d20 d100. Tap a die, turn the knob for
  how many (1–6), tap the center or press to roll. Shows the total and each die.
  A natural max or a natural 1 gets the crit treatment.

### Automatic moments
- **Elimination** at 0 life, 10 poison, or 21 commander damage from one
  source: skull splash in that player's color. Undo brings them back.
- **Victory** when one player is left standing: rays and a fanfare in the
  winner's color.

## Undo and persistence
Changes within 1.5 s form one *batch* (shown as a floating "+3"/"-7"), and
undo rewinds a whole batch. The table is saved to flash after every batch,
so a reset or dead battery doesn't lose the game.

## Hardware notes
- 240×240 round GC9A01. We render at 120×120 indexed (47-color palette) and
  scale 2× with scanlines, pushed by DMA at ~45–50 fps.
- Rotary encoder: 4 counts per detent. Button on G42. FT3267 touch polled
  directly (M5's driver drops drags).
- Piezo on G3, driven by the S3's sigma-delta modulator from a 20 kHz timer:
  three soft sine voices with envelopes, so effects layer over music.
- Optional **M5Stack Unit Synth** (SAM2695 General MIDI + 1 W speaker) on Grove
  Port B: MIDI out on G2 at 31250 baud. Electric piano, bass, drums, and
  instrument-matched effects. Select it under Settings → Speaker.
- Future: several Dials could sync over ESP-NOW (each player has their own), as
  SoulDial does. The state model (one table, seats) is already shaped for it.
