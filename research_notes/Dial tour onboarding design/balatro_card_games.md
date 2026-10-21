# Onboarding and UI-information techniques: Balatro and exemplary card/roguelike games

Source note: the most detailed Balatro facts below come from the game's own Lua code and English localization file, read from public GitHub mirrors of the shipped v1.0.x files (an unofficial extraction, not an official LocalThunk release). Where I cite "Balatro source", it means:
- Tutorial step script: [state_events.lua (tutorial_controller / tutorial_part)](https://github.com/balatro-src/balatro-src-reverse-engineering/blob/asset-main/functions/state_events.lua)
- Step presenter: [common_events.lua (tutorial_info, card_eval_status_text)](https://github.com/balatro-src/balatro-src-reverse-engineering/blob/asset-main/functions/common_events.lua)
- Jimbo character: [card_character.lua](https://github.com/balatro-src/balatro-src-reverse-engineering/blob/asset-main/card_character.lua)
- Button gating and advance: [button_callbacks.lua](https://github.com/balatro-src/balatro-src-reverse-engineering/blob/asset-main/functions/button_callbacks.lua), [engine/ui.lua](https://github.com/balatro-src/balatro-src-reverse-engineering/blob/asset-main/engine/ui.lua), [game.lua](https://github.com/balatro-src/balatro-src-reverse-engineering/blob/asset-main/game.lua)
- Juice: [engine/moveable.lua](https://github.com/balatro-src/balatro-src-reverse-engineering/blob/asset-main/engine/moveable.lua); palette and settings: [globals.lua](https://github.com/balatro-src/balatro-src-reverse-engineering/blob/asset-main/globals.lua)
- Dialogue text: [localization/en-us.lua (misc.tutorial)](https://github.com/woctezuma/balatro-tracker/blob/main/localization/en-us.lua)

I paraphrase the code's behavior rather than copying it. Numbers such as delays are the literal constants in that code. Version drift between that mirror and the current release is possible.

## Balatro: how the first-run Jimbo tutorial works

### Takeaway
Balatro's tutorial isn't one long front-loaded tour. It's about 30 short Jimbo bubbles split into 6 sections, and each section fires only when the player first reaches the matching screen (blind select, first hand, shop, second blind select, second hand). Most bubbles are click-to-continue "Next" steps that explain one highlighted region at a time. Only about 1 in 3 bubbles waits for a real action, and those are always the one button being taught. The HUD gets taught in context, a region at a time, right before the player needs it.

### Cited Findings

**Architecture (verified from source)**
- The tutorial is driven by a state controller that watches the game state. It plays a named "part" the first time each condition is met, then saves progress (`completed_parts` and `hold_parts`) so it resumes across sessions. The parts, in play order, are `small_blind` (blind select screen), `first_hand` / `first_hand_2` / `first_hand_3` / `first_hand_4` (first round, each gated on the previous one being finished), `shop_1` (first shop), `big_blind` (second visit to blind select, `G.GAME.round > 0`), and `second_hand` (next round). The tutorial is marked complete once `second_hand` finishes. — [Balatro source: state_events.lua](https://github.com/balatro-src/balatro-src-reverse-engineering/blob/asset-main/functions/state_events.lua)
- The first run is rigged. The tutorial forces the first shop to contain a Joker ("Joker", +4 Mult) and The Empress tarot, forces the voucher (Grabber), and forces the tags offered for skipping blinds (Handy, Garbage). — [Balatro source: button_callbacks.lua start_tutorial](https://github.com/balatro-src/balatro-src-reverse-engineering/blob/asset-main/functions/button_callbacks.lua)
- Blind skipping is disabled at first, so the player must play the Small Blind. Skip buttons unlock after the first blind is cleared. The tutorial run also differs slightly from the "TUTORIAL" seed. — [TASVideos submission #9478 (tutorial speedrun notes)](https://tasvideos.org/9478S)
- The shop's tag container is hidden until the shop tutorial part is done, so features are withheld until they've been taught. — [Balatro source: button_callbacks.lua](https://github.com/balatro-src/balatro-src-reverse-engineering/blob/asset-main/functions/button_callbacks.lua)

**Exact step sequence (verified: step keys and highlights from source, text from en-us.lua; text paraphrased)**

Section 1, blind select (`small_blind`):
1. `sb_1`: Jimbo introduces himself and says he's here to teach. Centered on screen, no highlight. Next button.
2. `sb_2`: your goal is to earn Chips to defeat the enemy Blind. Centered. Next.
3. `sb_3`: this is a Small Blind that needs only 300 chips. Highlights the Small Blind's name and description. Next.
4. `sb_4`: select the Small Blind to start. Highlights the whole Small Blind panel. No Next button. It waits for the `select_blind` button, and cursor focus snaps to that button.

Section 2, first hand (`first_hand` to `first_hand_4`):
5. `fh_1`: you earn chips by playing poker hands. Centered. Next.
6. `fh_2`: each hand earns base Chips multiplied by Mult. Highlights the hand/score text area. Next.
7. `fh_3`: you can see your poker hands in Run Info, plus other info about the run. Highlights the Run Info button. No Next. It waits until the player actually opens Run Info (`run_info`), and focus snaps there.
8. `fh_4`: cards also earn Chips, hover to see (touch builds say press and hold). Highlights the hand and Run Info. Next. Focus snaps to the first card.
9. `fh_5`: select up to 5 cards and press Play Hand. Highlights the hand and the Play button. Waits for `play_cards_from_highlighted`.
10. `fh_6`: you can Discard up to 5 cards to make stronger hands, try it. Highlights the hand and the Discard button. Waits for `discard_cards_from_highlighted`.
11. `fh_7`: careful, Hands and Discards per round are limited. Highlights the hands/discards counter cluster. Next.
12. `fh_8`: earn 300 chips before running out of Hands, good luck. Highlights the hands/discards cluster, the money/chips row, and the blind panel together. Next.

Section 3, first shop (`shop_1`), 12 steps:
13. `s_1`: "Nicely done!", with a pun on being flush with cash, so now you can shop. Highlights the shop sign and the money display. Next.
14. `s_2`: try buying this Devil (the joker). Highlights the specific shop card. Waits for `buy_from_shop`.
15–17. `s_3`/`s_4`/`s_5`: there are many Jokers, each does something different; this one adds +4 Mult; you can carry only 5. Highlights shift from the bought joker to the whole joker row. Next on each.
18. `s_6`: buy the other card. Waits for `buy_from_shop`.
19–20. `s_7`/`s_8`: this Tarot is a consumable that enhances cards, hold on to it; you can carry 2 consumables. Highlights the consumable, then the consumable slots. Next.
21–22. `s_9`/`s_10`: Vouchers passively upgrade the run and restock after the Boss Blind. Highlights the voucher slot. Next.
23. `s_11`: check out the Booster Packs. Highlights the boosters. Next.
24. `s_12`: move on to the next round. Highlights only the Next Round button. Waits for `toggle_shop`.

Section 4, second blind select (`big_blind`):
25–28. `bb_1` to `bb_4`: Big Blind pays cash; or skip it for a Tag; watch the Boss Blind's ability; beating it raises the Ante. Highlights walk left to right across the Big Blind, its tag, the Boss Blind, and the Ante counter. Next on each.
29. `bb_5`: beat Ante 8 to win, now choose your path. Highlights the whole blind select plus the Ante. Waits for `select_blind`.

Section 5, second hand (`second_hand`):
30. `sh_1`: you can rearrange cards, and Jokers trigger left to right. Highlights the joker row. Next.
31–32. (only if The Empress was kept) `sh_2`: remember to USE consumables. Then `sh_3`: select up to 2 cards and press USE on the Tarot. Waits for `use_card`.

All of the above is from [Balatro source: state_events.lua](https://github.com/balatro-src/balatro-src-reverse-engineering/blob/asset-main/functions/state_events.lua) and the [en-us.lua tutorial strings](https://github.com/woctezuma/balatro-tracker/blob/main/localization/en-us.lua).

**How a single step is presented (verified from source)**
- A semi-transparent slate overlay (RGB about 0.32/0.36/0.41) fades in. Its alpha eases to 0.6 over about 0.4 s, so the board stays visible but dimmed rather than blacked out. — [Balatro source: common_events.lua tutorial_info](https://github.com/balatro-src/balatro-src-reverse-engineering/blob/asset-main/functions/common_events.lua)
- Highlighted elements, plus Jimbo and his bubble, are redrawn on top of the overlay, so several regions can be lit at once (for example, `fh_8` lights three HUD regions together). — [Balatro source: game.lua draw](https://github.com/balatro-src/balatro-src-reverse-engineering/blob/asset-main/game.lua)
- A "Skip >" button sits in the top right of the overlay for the whole time. It skips the current section, not the whole tutorial. — [Balatro source: common_events.lua / button_callbacks.lua skip_tutorial_section](https://github.com/balatro-src/balatro-src-reverse-engineering/blob/asset-main/functions/button_callbacks.lua)
- Each step waits 0.3 s before appearing. Jimbo is a joker card that materializes with a particle burst (red, blue and orange particles) and then moves to a per-step anchor point. Sometimes he sits screen-center, sometimes beside the hand or under the HUD, so he physically travels to the thing being discussed. — [Balatro source: common_events.lua](https://github.com/balatro-src/balatro-src-reverse-engineering/blob/asset-main/functions/common_events.lua), [card_character.lua](https://github.com/balatro-src/balatro-src-reverse-engineering/blob/asset-main/card_character.lua)
- The speech bubble is a white rounded box with a grey border and drop shadow. All of its text appears at once, about 0.1 s after the step starts (there's no typewriter). Key nouns are color-coded inline: Chips blue, Mult red, money gold, important terms orange "attention". — [Balatro source: UI_definitions.lua speech_bubble](https://github.com/balatro-src/balatro-src-reverse-engineering/blob/asset-main/functions/UI_definitions.lua), [en-us.lua](https://github.com/woctezuma/balatro-tracker/blob/main/localization/en-us.lua)
- "Talking": Jimbo plays `2 × (number of text lines) + 1` gibberish voice blips, one every 0.13 s. Each blip is a random one of 11 voice samples (never the same twice in a row), pitched randomly from 1.0 to 1.2×, and each makes the Jimbo card do a "juice_up" wobble. A 3-line bubble therefore talks for about 7 × 0.13 ≈ 0.9 s. — [Balatro source: card_character.lua say_stuff](https://github.com/balatro-src/balatro-src-reverse-engineering/blob/asset-main/card_character.lua)
- Advancing: by default a "Next" button is attached under Jimbo, and clicking it removes the bubble and moves to the next step. On "action" steps (`no_button`), the step names one specific UI button (`button_listen`). When the player clicks that real button, the tutorial advances and the button's normal function runs too, so the action does what it says. — [Balatro source: button_callbacks.lua tut_next](https://github.com/balatro-src/balatro-src-reverse-engineering/blob/asset-main/functions/button_callbacks.lua), [engine/ui.lua UIElement:click](https://github.com/balatro-src/balatro-src-reverse-engineering/blob/asset-main/engine/ui.lua)
- Controller focus: for action steps, the controller cursor auto-snaps to the target (blind button, card, Run Info), but only once Jimbo has finished talking. The Next button gets focus as soon as it appears. — [Balatro source: common_events.lua](https://github.com/balatro-src/balatro-src-reverse-engineering/blob/asset-main/functions/common_events.lua)
- Input gating: UI elements under the overlay are flagged `under_overlay`, and their clicks are ignored. Highlighted elements are drawn above it. — [Balatro source: game.lua / engine/ui.lua](https://github.com/balatro-src/balatro-src-reverse-engineering/blob/asset-main/engine/ui.lua). (How strictly this blocks every non-highlighted control is my reading of the code, not something I tested.)

**Tooltips / Run Info (on-demand teaching)**
- Step `fh_3` forces the player to open Run Info once, and Jimbo frames it as the place to see your poker hands and run info. So the on-demand reference screen is taught as a habit, not just mentioned. — [Balatro source](https://github.com/balatro-src/balatro-src-reverse-engineering/blob/asset-main/functions/state_events.lua), [en-us.lua](https://github.com/woctezuma/balatro-tracker/blob/main/localization/en-us.lua)
- Hover (desktop) or press-and-hold (touch) tooltips are taught at `fh_4` ("hover over to see!"), with separate touch strings for the mobile ports. Touch versions also swap "press" for drag-to-BUY / drag-to-USE gestures. — [en-us.lua](https://github.com/woctezuma/balatro-tracker/blob/main/localization/en-us.lua)

**Designer comments (LocalThunk)**
- LocalThunk described Balatro's broader signposting as an "extended low-calorie tutorial". For example, the Amber Acorn boss's lesson about card order comes "way too early" for players to fully retain, but it lands later as "a fun epiphany". The Four Fingers joker in the demo was a "huge teachable moment", "the first moment people really understood Balatro's hook". The demo used the Doubles deck to push players toward an unfamiliar mechanic. — [Game Developer: Balatro creator unveils a few slick signposting strategies](https://gamedeveloper.com/design/balatro-creator-unveils-a-few-slick-signposting-strategies)
- LocalThunk credited iteration with the community through the Steam demos for shaping the final game. — [Rogueliker interview](https://rogueliker.com/balatro-interview/), via search summary

**Player and critic reception**
- One article argues the tutorial "doesn't do the best job of setting you up" for success: it covers the barebones of how to play, not how to play well, and onboarding felt "a bit too abrupt". — [Now that Balatro's on mobile, here are some tips (mirror)](https://rss.boorghani.com/?p=237209)
- A review scored it 8.8 but said its learning curve held it back, and that the early hours can briefly bewilder newcomers working out how jokers interact with poker. — [GameGeeker Balatro page (aggregated review)](https://gamegeeker.com/games/balatro?market=US), via search summary; low-to-medium reliability
- Steam players report that there's no menu option to replay the tutorial, and community advice to use the "TUTORIAL" seed is mixed. — [Steam discussion](https://steamcommunity.com/app/2379780/discussions/0/4408543518583045930)
- There's a "Skip Tutorial" debug flag (`F_SKIP_TUTORIAL`) in the code, and a `start_tutorial` function resets tutorial progress. — [Balatro source: globals.lua](https://github.com/balatro-src/balatro-src-reverse-engineering/blob/asset-main/globals.lua), [button_callbacks.lua](https://github.com/balatro-src/balatro-src-reverse-engineering/blob/asset-main/functions/button_callbacks.lua)

### Inferences
- Balatro's pacing is "read, read, read, do". Each section opens with 2–3 click-through explanation bubbles and closes with one gated action on the thing just explained. Your current tour does "do" on every step with no "read" beats, which is probably why it feels fast and doesn't teach layout. The fix is to add non-gated Next steps that just point at a region.
- Highlights are cumulative and composite. The last bubble of a section (`fh_8`, `bb_5`) re-lights every region just taught at once, as a summary of the layout. That's a cheap "here's everything together" recap you could copy on the Dial.
- Jimbo physically moves to where the lesson is, so the mascot's position is part of the pointing. On a 120×120 round screen, Sol could slide to the bezel edge nearest the highlighted zone.
- The teaching is spread over the first two rounds and the first shop, about 30 bubbles total, and never more than about 12 at once. A Commander life counter could split its tour similarly: setup or player-count bits first, life-change basics at first use, commander damage the first time it's opened.
- Balatro never shows a "NICE!" interstitial between steps. Its praise is in-line (`s_1` opens with "Nicely done!") and comes after a meaningful milestone (winning the first blind), not after every input.
- The 0.3 s pre-step delay, roughly 1 s of babble, and wobble per blip give each bubble a felt "beat" even though the text appears instantly.

### Gaps
- I didn't find a LocalThunk interview that discusses the Jimbo tutorial itself (as opposed to signposting jokers). The Game Developer piece is the closest.
- Reddit r/balatro threads on the tutorial weren't reachable through search, so community sentiment comes from one article, one review aggregator and Steam.
- I didn't confirm whether later patches (1.0.1o, mobile or console ports) changed tutorial timing. The touch strings show at least wording changes for mobile.
- How the overlay alpha is set: the fade constant is clear, but I didn't measure the exact rendered dim level.

## Balatro's juice and feel

### Takeaway
Balatro's feel comes from a small set of reusable primitives applied everywhere. There's a decaying squash-and-wobble ("juice_up"), a popup above each card showing its contribution, an audio pitch that rises across one scoring sequence, a small screen jiggle per hit, and a strictly sequential event queue that keeps each beat at roughly 0.8 s at 1× speed. That makes cause and effect readable one event at a time. A high-saturation palette with a fixed color meaning for each stat (blue chips, red mult, gold money, orange attention) keeps it legible at low resolution.

### Cited Findings
- **juice_up primitive (verified):** default amount 0.4, lasting 0.4 s. The object instantly squashes to `1 − 0.6×amount` scale (about 76% at the default), then oscillates in scale (a sine at 50.8 rad/s, about 8 Hz, with a cubic decay) and in rotation (40.8 rad/s with a quadratic decay, and a random rotation direction). It's disabled entirely when the "reduced motion" setting is on. — [Balatro source: engine/moveable.lua](https://github.com/balatro-src/balatro-src-reverse-engineering/blob/asset-main/engine/moveable.lua)
- **Score popups (verified):** each scoring event (a card's +chips, a joker's +mult or ×mult, money) waits a base 0.65 s × 1.25 ≈ 0.81 s, shows a floating label above the card held for (delay − 0.2) s, plays a sound, juices the card (amount 0.6, rotation 0.1), and adds 0.7 to a global room "jiggle", a small screen shake. — [Balatro source: common_events.lua card_eval_status_text](https://github.com/balatro-src/balatro-src-reverse-engineering/blob/asset-main/functions/common_events.lua)
- **Rising pitch (verified):** that sound plays at pitch `0.8 + percent × 0.2`. `percent` climbs across a scoring sequence: for cards in hand it's based on position (index i out of the hand size), and for jokers it starts at 0.3 and rises by 0.08 per triggering joker. So later triggers sound higher, which builds anticipation. — [Balatro source: common_events.lua](https://github.com/balatro-src/balatro-src-reverse-engineering/blob/asset-main/functions/common_events.lua), [state_events.lua](https://github.com/balatro-src/balatro-src-reverse-engineering/blob/asset-main/functions/state_events.lua)
- **Sound vocabulary (verified):** there are distinct samples for chips (`chips1`/`chips2`), additive mult (`multhit1`), multiplicative mult (`multhit2`), foil (`foil2`), and debuff (`cancel`, shown in red). The ear learns the stat type before the eye reads it. — [Balatro source: common_events.lua](https://github.com/balatro-src/balatro-src-reverse-engineering/blob/asset-main/functions/common_events.lua)
- **Hand total readout:** the hand-text Mult box juices on update. The total score text scales down for large numbers (capped at 0.8 scale) so huge scores still fit. — [Balatro source: common_events.lua update_hand_text](https://github.com/balatro-src/balatro-src-reverse-engineering/blob/asset-main/functions/common_events.lua), [button_callbacks.lua chip_UI_set](https://github.com/balatro-src/balatro-src-reverse-engineering/blob/asset-main/functions/button_callbacks.lua)
- **Settings defaults (verified):** game speed (`GAMESPEED`) defaults to 1, screenshake defaults to on, and CRT effect intensity defaults to 70. — [Balatro source: globals.lua](https://github.com/balatro-src/balatro-src-reverse-engineering/blob/asset-main/globals.lua). The TAS notes confirm players can raise game speed in settings. — [TASVideos](https://tasvideos.org/9478S)
- **Shaders (verified file contents):** the CRT post-process shader exposes distortion, feather, noise, bloom, CRT intensity, glitch intensity and scanline parameters, and reacts to mouse position and hover. The background shader is a swirling "spin" field driven by three colors, contrast, spin amount and spin time. — [CRT.fs](https://github.com/balatro-src/balatro-src-reverse-engineering/blob/asset-main/resources/shaders/CRT.fs), [background.fs](https://github.com/balatro-src/balatro-src-reverse-engineering/blob/asset-main/resources/shaders/background.fs)
- **Palette (verified hex values):** Chips/Blue #009DFF, Mult/Red #FE5F55, Money #F3B958, Gold #EAC058, attention/filter orange #FF9A00, Orange #FDA200, Green #4BC292, Purple #8867A5, UI "black" #374244, lighter black #4F6367, plus white. — [Balatro source: globals.lua](https://github.com/balatro-src/balatro-src-reverse-engineering/blob/asset-main/globals.lua)
- Third-party analysis describes chip counts rolling like slot reels, screen shake scaling with score size, and each joker trigger shown one at a time to teach which combinations matter. The same analysis says rising notes run in a C-D-E-F-G sequence; that detail doesn't match the source's continuous pitch formula, so treat it as illustrative. — [Blake Crosley: Balatro design guide](https://blakecrosley.com/guides/design/balatro)
- Reviewers credit the CRT filter, lo-fi pixel art and music for the moody atmosphere. — [GameGeeker review](https://gamegeeker.com/games/balatro?market=US), via search summary

### Inferences
- "Slowing down for important moments" in Balatro mostly means serialization. Every effect waits its turn in the queue (about 0.8 s per beat at 1×), so a big hand automatically takes longer and feels bigger. Pitch rise and jiggle buildup add escalation without any special-case "slow-mo" code.
- For the Dial, a cheap juice kit could include a squash to about 76% with an ~8 Hz decaying wobble over 0.4 s (on Sol each time a bubble line "speaks", and on the life total each time it changes), a rising-pitch tick per bezel detent within one burst, and a fixed color per stat. On a buzzer or tiny speaker, the pitch formula `0.8 + 0.2×progress` maps directly to frequency.
- A reduced-motion flag and a speed setting are first-class settings in Balatro. A tour with adjustable pacing is cheap to add if every delay is multiplied by one speed factor.

### Gaps
- I didn't find LocalThunk's own statements on juice or game feel. Interviews found focus on origins (Big 2, Luck Be a Landlord) and theme. — [Rogueliker](https://rogueliker.com/balatro-interview/)
- I didn't measure the exact chip-counter roll speed or the background color-shift-on-hand-type timing in the source.

## Other exemplary games

### Takeaway
The strongest examples teach through constrained, scripted real play rather than explanation. Hearthstone rigs the deck and blocks wrong moves, Snap fixes the opening hand and orders card unlocks to teach synergies, Inscryption has the opponent explain the rules in-world, and Into the Breach and Slay the Spire make the information visible on the board (telegraphed intent) so less needs explaining. Text conventions (A to advance, a speed setting) give the player control over pacing.

### Cited Findings
**Hearthstone**
- The current tutorial is 3 scripted missions as Jaina. Rexxar teaches minions, spells, attacking and Attack/Health, with cards costing 0 mana. Garrosh adds mana, the hero power, Battlecry and Enrage. The Lich King teaches board control, buffs, Freeze and big spells, and a Flamestrike is always available. The deck order and coin flip are fixed, there are no mulligans, and the first mission starts with an empty hand. — [Hearthstone Wiki: Tutorial](https://hearthstone.wiki.gg/wiki/Tutorial)
- Board guidance: red arrows point at the correct action or target, tooltips appear as mechanics come up, and Jaina comments in-character when you try to overspend mana. Taunt minions get a special highlight. In mission 1, hovering a minion enlarges its Attack/Health icons. — [Hearthstone Wiki: Tutorial](https://hearthstone.wiki.gg/wiki/Tutorial)
- Gating: nearly all actions follow a scripted order, and you can't end the turn while mana or attacks remain ("Not yet!" messages). Friendly targeting is blocked, concede and emotes are disabled, the missions can't be lost, and each ends on a set turn. — [Hearthstone Wiki: Tutorial](https://hearthstone.wiki.gg/wiki/Tutorial)
- Pacing: a "Mission Progress" screen between bosses recaps the last lesson. The tutorial was cut from 6 bosses to 3 in Oct 2023, became skippable in Nov 2022, and became replayable in Feb 2023. — [Hearthstone Wiki: Tutorial](https://hearthstone.wiki.gg/wiki/Tutorial)
- After the tutorial: new players get a separate matchmaking pool for early sessions (Ben Brode, 2017). Brode also said the intro missions play well "up through Illidan" and then don't. Modes and classes are later unlocked through the Apprentice Track, and the Tavern Guide quests teach core systems. — [TouchArcade (search summary; page returned 403)](https://toucharcade.com/2017/01/05/ben-brode-talks-hearthstone-new-player-experience), [Hearthstone Wiki: New player experience](https://hearthstone.wiki.gg/wiki/New_player_experience)

**Marvel Snap**
- New players complained about having no playable card on turn 1. Instead of adding a mulligan, Second Dinner made Quicksilver always appear in the opening hand, and the complaints stopped. — [Mobilegamer.biz (GDC talk by Kent-Erik Hagman)](https://mobilegamer.biz/second-dinner-reveals-the-secrets-of-marvel-snaps-onboarding-and-card-design/)
- Card unlock order teaches synergies implicitly. Ongoing cards (Iron Man, Punisher) come before Spectrum, and the on-reveal path (Ironheart, Wolfsbane, White Tiger) leads to Odin. The stated principle is to teach strategy through progression rather than explicit guidance. — [Mobilegamer.biz](https://mobilegamer.biz/second-dinner-reveals-the-secrets-of-marvel-snaps-onboarding-and-card-design/)
- Matches run about 3 minutes with simultaneous turns and 12-card decks, aimed at approachability (Ben Brode). — [PC Gamer](https://www.pcgamer.com/marvel-snap-is-the-first-game-from-former-hearthstone-director-ben-brodes-new-studio)

**Slay the Spire**
- Each enemy shows an intent icon overhead: an attack shows damage and hit count, a shield means block, and separate icons mark buffs and debuffs. — [Roy Tang, Slay the Spire notes](https://roytang.net/2019/02/slay-the-spire/)
- In Slay the Spire 2, multiple intents sit side by side instead of stacking, and numbers appear only when relevant. — [Untapped STS2 guide](https://sts2.untapped.gg/guides/how-to-read-enemy-intent)
- Mega Crit's GDC 2019 talk was about metrics-driven balance, not the tutorial. — [Game Developer](https://www.gamedeveloper.com/design/learn-i-slay-the-spire-i-s-metrics-driven-approach-to-game-balancing-at-gdc-2019)

**Into the Breach**
- All enemy attacks are telegraphed, which turns each turn into a puzzle (Justin Ma, Road to the IGF). Players report that hovering a button previews the exact resolution order. — [Game Developer: Road to the IGF](https://gamedeveloper.com/game-platforms/road-to-the-igf-subset-games-i-into-the-breach-i-), [Giant Bomb user review](https://giantbomb.com/user-reviews/uid/8831/into-the-breach-a-gem-of-constrained-design)
- Matthew Davis gave a GDC 2019 design postmortem. Its contents weren't retrievable. — [GDC Vault](https://gdcvault.com/play/1025772/-Into-the-Breach-Design)

**Inscryption**
- Leshy is both opponent and teacher, explaining rules in-world at the cabin table. Reviewers note that he's an unreliable narrator, that the game "throws you into the deep end", and that his instructions double as dread (for example, ordering you to fetch a candlestick after a loss). — [TechRaptor review](https://techraptor.net/gaming/reviews/inscryption-review), [Fangoria](https://www.fangoria.com/goreplay-inscryption-brings-eerie-folk-horror-to-the-card-battler-genre/), via search summaries

**Pokémon / Nintendo dialogue**
- Text speed is a setting with three levels: Slow, Normal (called "Medium"/"mid" before Gen VI), and Fast. Fast is the default in Legends: Arceus. — [Bulbapedia: Options](https://bulbapedia.bulbagarden.net/wiki/Options)

### Inferences
- Shared pattern for teaching zones: (1) light one zone, (2) name it in one short sentence with the key noun color-coded, (3) let the player look (Next) or make them touch it (gated action), (4) at the end of a section, light all the zones together as a recap (Balatro `fh_8`/`bb_5`, Hearthstone's Mission Progress screen). Rigged content (Balatro's forced shop, Hearthstone's fixed deck, Snap's Quicksilver) guarantees the taught action is available and succeeds.
- "Show, don't explain" is the other half. Into the Breach and Slay the Spire put the information on the board persistently, so the tutorial only has to introduce each symbol once. For a life counter, persistent tiny labels or icons per zone (life, poison, commander damage) reduce how much the tour has to say.
- Snap and Balatro both spread teaching across later play (unlock order, "low-calorie" signposting). A first-run tour doesn't have to cover everything if later features introduce themselves the first time they're touched.

### Gaps
- I didn't find primary sources (GDC recordings) for the Hearthstone new-player-experience talk, Snap's first-match script, Slay the Spire's tutorial or tips screens, or the Into the Breach postmortem contents.
- Nintendo's "A to advance" prompt (the blinking arrow or triangle at the end of a text box) is a well-known convention, but I found no citable source for its specifics, so this is unverified.
- I found no source analyzing Inscryption's onboarding from a design standpoint, only reviews.
- I didn't verify Game Maker's Toolkit coverage of these tutorials.
