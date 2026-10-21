# MTG Commander Life Counter UX and Onboarding (apps and dedicated devices)

Research date: 2026-10-21. Scope: how existing counters lay out Commander info, teach hidden features, and what confuses users, to inform the M5Stack Dial guided tour.

Method note: Reddit (reddit.com and the redlib mirrors I tried) could not be reached from this research environment. Community sentiment below comes from App Store reviews, developer replies, a Draftsim roundup (updated Aug 2026), a TappedOut forum thread, and manufacturer docs. Treat "what users complain about" as partial.

## How do the major apps onboard (coach marks, tutorials, or none)?

### Takeaway
Most popular apps have no first-run tutorial and drop the user straight into a game, so their hidden gestures (swipe or long-press for commander damage and counters) are learned by accident or through help screens. Exceptions are Counterspell (interactive tutorial) and Lotus (in-app Help with short animated demos). Reviewers penalize apps whose gestures or menus are hidden.

### Cited Findings
- **Lifetap** (free, 4.9/5 from 2.2K ratings): launches straight into a game, with settings for font size, auto-hiding the menu, and a webcam mode. It supports 2 to 6 players plus a one-player mode that still tracks incoming commander damage. Draftsim praises its customization. — [Draftsim](https://draftsim.com/best-mtg-life-counter-app/); [App Store](https://apps.apple.com/app/id1508241754)
- Lifetap's store listing says it tracks commander damage "in a unique, intuitive way" but doesn't explain how. Its release notes add "Commander damage auto-detects partner commanders" (1.3.2) and an option to stop commander damage from reducing life (1.1.10). Undo (long-press) is mentioned only for timers (1.2.15). The listing mentions no tutorial. — [App Store](https://apps.apple.com/app/id1508241754)
- Lifetap complaint: life totals "will continuously decrease when you swipe down for notifications." The phone's system swipe gesture collides with the swipe-to-change-life gesture. — [App Store review](https://apps.apple.com/app/id1508241754)
- **Lotus** (4.6/5, about 10K ratings): you swipe a player card sideways to open commander damage and swipe up or down for customization, such as kill or unkill. Partners, commander tax, up to 10 players, and per-card "player card direction" (up, down, left, right) are supported. Version notes say the in-app Help button shows short animated demos, and help videos can be searched in Settings. — [App Store](https://apps.apple.com/app/id1498057193); [lifecounter.app](https://lifecounter.app)
- Lotus complaint (2024): a reviewer found commander damage hard to reach, "going all the way around the tracker options to add commander damage." The developer replied that a dedicated tracker now opens with a sideways swipe. This shows a gesture-only feature going undiscovered. — [App Store](https://apps.apple.com/app/id1498057193)
- **Counterspell** (open source, EDH-focused): it has an interactive tutorial, a history tab, and tracking of who attacked whom, commander casts, and infect. Draftsim calls the interaction "clunky" and says life totals are hard to read at a glance with so much on screen. — [Draftsim](https://draftsim.com/best-mtg-life-counter-app/); [AppFollow listing](https://apps.appfollow.io/ios/counterspell/1459235508?country=us)
- **LifeTotal (Talisman Games):** it launches directly into a game, with settings hidden behind an "M" in the center of the screen and other counters reached by swiping up on the life total. The Draftsim author disliked the UI and found the hidden menu and swipe gesture hard to learn. — [Draftsim](https://draftsim.com/best-mtg-life-counter-app/)
- **Carbon:** you tap above or below the number to change life. Draftsim says the controls are intuitive enough that most players learn them right away. — [Draftsim](https://draftsim.com/best-mtg-life-counter-app/)
- **Dragon Counter:** you drag a finger up or down on the total to change it, and a long press opens commander damage and other counters. The listing advertises "no complicated setup, just put your phone in the middle of your table." — [Draftsim](https://draftsim.com/best-mtg-life-counter-app/); [BlueStacks listing](https://www.bluestacks.com/campaign/com.dragonmtg.DragonCount/en)
- **Mythic Tools** (Draftsim's "Best Overall"): it has clear icons, a rules link one tap away, selectable layouts for different table shapes, and drag-and-drop monarch. The onboarding flow isn't documented. One review mentions load time after picking a player layout. — [Draftsim](https://draftsim.com/best-mtg-life-counter-app/); [App Store](https://apps.apple.com/app/id1669698500)
- **Playgroup.gg:** it shows a visual cue on the turn tracker, an upkeep reminder, and post-game prompts for win type and who removed whom. Draftsim found it dark and hard to read, and possibly too feature-heavy for players who only want numbers. — [Draftsim](https://draftsim.com/best-mtg-life-counter-app/)
- **Companion (official Wizards app):** it supports up to 6 players with presets by format and is used to submit store event results. I found no onboarding details. — [Draftsim](https://draftsim.com/best-mtg-life-counter-app/)
- **Life Trinket (web):** the layout (one player per edge, or 2v2) is set at game start and can't be changed mid-game. It needs no account and the game survives a browser close. — [Draftsim](https://draftsim.com/best-mtg-life-counter-app/)
- **Spark** (new 2026 iOS app): it advertises commander damage "per attacker, per defender" and a Combat Mode where damage "rolls up automatically." It doesn't mention a tutorial and has no reviews yet. — [App Store](https://apps.apple.com/app/id6767509424)

### Inferences
- The norm is no tutorial plus gesture-based hidden features. The main failure mode reviewers report is not finding a feature at all (Lotus commander damage, LifeTotal menu). A short tour that shows where commander damage lives would address the most common discoverability gap.
- Apps praised as intuitive (Carbon, Lifetap) put core life changes on plain taps on the number. The deeper features are where teaching is needed.
- The best teaching pattern I found is Lotus's: short animated demos, on demand from Help. That suggests making the Dial tour replayable from the menu, not only shown on first boot.

### Gaps
- I couldn't find concrete onboarding details for Moxfield's life counter, Archidekt, EDHREC, an app called "Life Counter Pro", or Arena-style counters. Searches returned no Moxfield life counter documentation, and "lifecounter.app" turned out to be Lotus.
- I found no app-store review text for the official Companion app.

## How do physical and dedicated devices explain their controls?

### Takeaway
The closest analog to the Dial is the Soul Dial, a commercial machined-aluminium device with a round touchscreen and a click-dial. It teaches a five-verb control vocabulary (Turn, Tap, Hold, Drag, Back), runs a first-boot setup wizard that can be rerun, and shows an undo pill after every change. Open-source ESP32 round-screen counters document their controls only in the README and have no on-device tutorial.

### Cited Findings
- **Soul Dial** marketing summarizes the controls as "Turn the dial for fast life changes, then use touch for deeper controls." It tracks life, commander damage by source and target (including lifelink), poison, Monarch, and Day/Night. It also has undo with an action log, Solo and "Arena" (whole pod) layouts, saved player names, commanders, and colours, plus dice, coin, random starter, and timers. — [souldial.net](https://souldial.net/)
- Soul Dial tutorial: a first-boot wizard sets language, default game type, theme, device name, optional Wi-Fi, registration, and updates, and can be rerun from Settings → Device → Setup Wizard. The controls are taught as gestures: Turn changes a total or scrolls, Tap selects, Hold opens more options, Drag in Arena "from one player to another to attack", and Back is a bar at the bottom or the left edge. — [Soul Dial tutorial](https://souldial.net/pages/welcome-to-soul-dial)
- Soul Dial commander damage: you either drag from the attacker to the defender in Arena, or tap Cmdr Dmg, choose the target and source, and turn the dial. Knockout defaults are 21 commander damage and 10 poison, configurable under House Rules. — [Soul Dial tutorial](https://souldial.net/pages/welcome-to-soul-dial)
- Soul Dial undo: "A small undo pill appears after each change," and rapid changes are grouped so one tap undoes a whole burst. — [Soul Dial tutorial](https://souldial.net/pages/welcome-to-soul-dial)
- Soul Dial multi-device sync covers up to 6 dials with no Wi-Fi, a host and join lobby code, View Only mode, and "Protect Owned" seats. Prices start around $105 (AUD store, inconsistent sale labels). I found no evidence it was crowdfunded. — [souldial.net](https://souldial.net/); [Soul Dial tutorial](https://souldial.net/pages/welcome-to-soul-dial)
- **dnasty0525/mtg-life-counter** (open-source ESP32, 240×240 round touch, optional rotary encoder):
  - Rotary input: turning adjusts the selected player, shown by a ring highlight. A click cycles the selection, and a long-press opens dice or goes back.
  - Touch: you tap +/- on screen and long-press a life total to open a detail view with a stepper for each opponent's commander damage. Commander damage also reduces life.
  - Counters: commander damage, poison, and energy must first be enabled as switches in the menu. Poison and energy show a badge when nonzero.
  - Onboarding: there is no on-device tutorial, and the README is the only documentation. The 3-player layout uses horizontal bands rather than wedges.
  — [GitHub](https://github.com/dnasty0525/mtg-life-counter)
- Nano56/MTGLifeTracker is a brainstorm-stage DIY project comparing an ESP32 touchscreen, a central display with buttons, and a multi-display tower. It plans per-player commander damage with lethal at 21. — [GitHub](https://github.com/Nano56/MTGLifeTracker)
- **Analog dials:**
  - Nerd Gear LifeTrax is a 0-99 dial. It comes in the Commander Essentials Kit, which funded on Kickstarter in under 25 minutes and also tracks commander damage and cast count.
  - Fanattik makes a metal spinning dial (up to 40).
  - Gamegenic makes a double counter (0-99).
  - LITKO publishes a guide to analog dials.
  — [Nerd Gear kit](https://nerdgear.gg/products/commander-essentials-kit); [LifeTrax](https://www.nerdgear.gg/products/mtg-life-counter); [Card Kingdom (Fanattik)](https://www.cardkingdom.com/mtg-supplies/fanattik-magic-the-gathering-metal-life-counter); [Evike (Gamegenic)](https://www.evike.com/products/132564/Gamegenic-x-Magic-The-Gathering-Lorwyn-Eclipsed-Double-Life-Counter-Model-Design-D/); [LITKO guide](https://litko.net/pages/mtg-life-counter-guide)
- **Spindowns:** the Magic Tournament Rules ban spindown life counters as random dice because their clustered numbers make rolls easier to manipulate. They are fine as life trackers and in casual play. — [Magic Judges blog, MTR 3.9](https://blogs.magicjudges.org/rules/mtr3-9/)
- A review roundup notes that a smartwatch counter suits 1v1 but is limited for commander damage in larger pods. That points to small screens struggling with per-source tracking. — [Matchpunk](https://www.matchpunk.com/best-magic-the-gathering-mtg-digital-life-counter-tracker-free-app-online/)

### Inferences
- The Soul Dial's verb vocabulary (Turn, Tap, Hold, Drag, Back) maps closely onto the Dial's ring, touch, and button. A tour that introduces one verb at a time and reuses the same words in later hints matches the strongest competitor.
- The "undo pill after each change" with grouped bursts is a good model for teaching undo. Undo is shown at the moment it becomes relevant (after a change), rather than being explained up front.
- Commander damage on round devices is always one level deeper than life: a detail view, hold, or drag. The tour must explicitly teach the path to it.

### Gaps
- I found no Kickstarter "knob" electronic counter beyond the Soul Dial. Search didn't surface any "Arcane Signet" or "LifeTap hardware" device, and those may not exist as products.
- I couldn't find YouTube reviews of the Soul Dial or independent user reviews of its usability.

## Which features do users most often miss or find confusing?

### Takeaway
The documented pain points are discoverability of commander damage (hidden behind gestures), tracking damage per source across several opponents, accidental input (system swipes, fumbling into other players' areas), and needing history or undo to settle disputes. New Commander players are also confused about what commander damage is and how it relates to life.

### Cited Findings
- **Commander damage hard to find:** the Lotus reviewer had to go "all the way around the tracker options." — [App Store](https://apps.apple.com/app/id1498057193)
- **Commander damage missing or not assignable:** reviews of "Life Counter for Magic MTG" complain it can't assign commander damage, and the developer promised a fix. — [Search summary of App Store listing](https://apps.apple.com/app/id1447990952)
- **Only one sub-counter at a time:** a Mutility user can't track commander damage from several players at once. Per-source tracking is the core requirement. — [Search summary of Mutility listing](https://apps.apple.com/app/id741336884)
- **Conceptual confusion:** a new EDH player asked why commander damage exists and found tracking a separate total from each opponent's commander alongside life "clunky." Answers explain it is a separate 21-damage threshold per commander, from combat damage. Common tools are a paper column, one die per opponent, or an app. Commenters said it rarely decides multiplayer games outside voltron. — [TappedOut](https://tappedout.net/mtg-forum/commander/commander-damage-vs-life-total)
- **Does commander damage also lower life?** Apps differ. Lifetap and the ESP32 project subtract it from life automatically, and Lifetap added a toggle to disable that. — [App Store](https://apps.apple.com/app/id1508241754); [GitHub](https://github.com/dnasty0525/mtg-life-counter)
- **Partners:** Lifetap had to add partner auto-detection (1.3.2). Lotus, MTG Mate, and ManaTrack advertise partner support as a selling point. Partners need two commander-damage tallies per opponent. — [Lifetap](https://apps.apple.com/app/id1508241754); [MTG Mate](https://apps.apple.com/app/id1530259213); [ManaTrack](https://apps.apple.com/es/app/id6746368709)
- **Lifelink and infect with commander damage:** Counterspell and Playgroup let you flag lifelink or infect on a commander hit, and Soul Dial includes lifelink. These are edge cases where players expect automation. — [Counterspell listing](https://www.bluestacks.com/campaign/com.mvsidereusart.counterspell/en); [Draftsim](https://draftsim.com/best-mtg-life-counter-app/); [souldial.net](https://souldial.net/)
- **Disputes and undo:** Mutility's history log was praised for settling disputes. Counterspell markets a log showing when each change was made, what type, and how much. MTG Match and Countica also advertise logs. — [Mutility summary](https://apps.apple.com/app/id741336884); [Counterspell](https://www.bluestacks.com/campaign/com.mvsidereusart.counterspell/en); [MTG Match](https://apps.apple.com/us/app/id488536505)
- **Accidental input:** Draftsim's criteria say players should be able to change their totals "without fumbling into others' fingers or accidentally changing their total." Lifetap's system-swipe bug is a concrete example. — [Draftsim](https://draftsim.com/best-mtg-life-counter-app/); [App Store](https://apps.apple.com/app/id1508241754)
- **Large amounts:** I found no review that specifically complains about adjusting by large amounts. Apps offer drag or swipe acceleration (Dragon Counter) and auto roll-up of combat damage (Spark). The Soul Dial relies on turning the dial for "fast life changes." — [BlueStacks Dragon Counter](https://www.bluestacks.com/campaign/com.dragonmtg.DragonCount/en); [Spark](https://apps.apple.com/app/id6767509424); [souldial.net](https://souldial.net/)

### Inferences
- Priority order for tour coverage, based on frequency of mentions:
  1. Where commander damage lives and that it is per source.
  2. Undo, since mistakes are inevitable at a shared device.
  3. Hitting several opponents at once. No app documents a single "hit every opponent" action, so the Dial's heart tool is novel and needs explicit teaching.
  4. Multipliers for big swings.
  5. Partners, briefly.
- The tour should state one rule line about commander damage: 21 from one commander, and it also lowers life. Some players don't know the rule, and apps differ on auto-subtracting.

### Gaps
- I couldn't retrieve Reddit r/EDH or r/magicTCG threads, so I can't quantify community complaints. The above is drawn from app reviews and one forum.
- I found no data on how often players miss undo specifically, or on confusion over "drain each opponent" (multi-target) actions in apps.

## What layout conventions do 4-player Commander counters use?

### Takeaway
The dominant convention for a shared screen is one tile per seat, each rotated to face its player ("tiles flip per seat position"). Layouts are chosen at game start for table shape, with per-player colour or art backgrounds and support for up to 6 players. Round devices place players "around the dial", with a highlight ring for the selected player.

### Cited Findings
- Spark: "Tiles flip per seat position so everyone reads their life upright," with adaptive layouts for 2 to 6 players. — [App Store](https://apps.apple.com/app/id6767509424)
- Lotus: per-card "Player card direction" (face up, down, left, or right) for 2 to 10 players, a horizontal or vertical tap-area option, and Cast to TV where "every life total faces the right way." — [App Store](https://apps.apple.com/app/id1498057193); [lifecounter.app](https://lifecounter.app)
- Mythic Tools lets you choose display layouts for different table shapes and player orientations. Lifetap lets you change the board layout and can randomize seating. — [Draftsim](https://draftsim.com/best-mtg-life-counter-app/); [search summary](https://apps.apple.com/app/id1508241754)
- Life Trinket offers one player per edge or 2v2, fixed at game start. LifeTotal and Dragon Counter can't change layout, and Draftsim counts that against them. — [Draftsim](https://draftsim.com/best-mtg-life-counter-app/)
- LifeTotal (iOS) markets a "two-way screen setup, ideal for playing at tables." — [App Store](https://apps.apple.com/us/app/-/id827735026)
- ESP32 round counter: three or four players are arranged "around the dial," the selected player gets a ring highlight, and the 2-player mode doesn't rotate the top number. — [GitHub](https://github.com/dnasty0525/mtg-life-counter)
- Soul Dial has a Solo layout (one player, big number) and an Arena layout (whole pod, hold the center for the menu, drag between players to attack), with saved player colours. — [Soul Dial tutorial](https://souldial.net/pages/welcome-to-soul-dial)
- Personalization is a common selling point: MTG art backgrounds and player profiles (Lifetap), and custom backgrounds (Lotus). — [Lifetap](https://apps.apple.com/app/id1508241754); [Lotus](https://apps.apple.com/app/id1498057193)

### Inferences
- The Dial's chips around the circle plus a per-player detail screen mirror the Soul Dial's Arena and Solo split and the ESP32 project. That is a validated pattern.
- On a 120×120 round screen, rotating each chip's text toward its seat may hurt legibility. Colour per player is the stronger seat identifier, and the tour should establish "your colour = your chip."
- Drag from attacker to defender (Soul Dial) is the most direct commander damage metaphor seen. The Dial's sword tool is a sequential equivalent (pick the source, then turn), and the tour should frame it as "who hit you."

### Gaps
- I found no source on whether players prefer seat-rotated text versus colour-only identification on small round screens.

## Notes on table context (quick sessions, passing around, mid-game use) and tutorial length

### Takeaway
Counters are used in the middle of a shared table, often launched mid-setup. Leading products optimize for "no complicated setup" and instant play, keep setup wizards skippable, and push deeper teaching to on-demand help. That argues for a very short first tour plus contextual or replayable hints.

### Cited Findings
- Dragon Counter: "no complicated setup, just put your phone in the middle of your table and start playing!" — [BlueStacks listing](https://www.bluestacks.com/campaign/com.dragonmtg.DragonCount/en)
- Lifetap and LifeTotal launch straight into a game, and LifeTotal hides global features in a collapsible center bar. — [Draftsim](https://draftsim.com/best-mtg-life-counter-app/); [App Store](https://apps.apple.com/us/app/-/id827735026)
- Soul Dial's first-boot wizard lets you skip Wi-Fi and registration, since "everything you need for a game works without Wi-Fi," and it can be rerun later. It offers View Only and "Protect Owned" seats for multi-person handling. — [Soul Dial tutorial](https://souldial.net/pages/welcome-to-soul-dial)
- Lotus's help consists of short animated demos opened on demand, not a forced flow. — [App Store](https://apps.apple.com/app/id1498057193)
- Shared-device concerns: fumbling into others' fingers and accidental changes (Draftsim criteria), and system gestures changing life (Lifetap review). — [Draftsim](https://draftsim.com/best-mtg-life-counter-app/); [App Store](https://apps.apple.com/app/id1508241754)
- Games persist across app close and restart in ManaTrack, Life Trinket, and Lotus. This matters because devices get set down or sleep mid-game. — [ManaTrack](https://apps.apple.com/es/app/id6746368709); [Draftsim](https://draftsim.com/best-mtg-life-counter-app/); [Lotus](https://apps.apple.com/app/id1498057193)

### Inferences
- The first-run tour should fit inside pre-game shuffling, which I estimate at well under a minute. That means covering ring = life, tap a chip = that player, and press = back, then letting the game start.
- Commander damage, the heart (each opponent), multipliers, and undo are better taught as just-in-time hints the first time a player opens a player screen, or through a replayable "Tour" item in the menu.
- Because the device is passed around, hints should be addressed to "whoever is holding it," not to a fixed owner. Tour progress should survive sleep and resume.

### Gaps
- I found no measured data, from any app, on tutorial completion or skip rates or an ideal tutorial length for tabletop companion apps.
