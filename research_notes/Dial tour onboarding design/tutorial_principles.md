# Game Tutorial and Onboarding Design Principles (for the M5 Dial guided tour)

Scope: principles and concrete techniques for the Dial tour's four reported problems: (1) it feels too fast, (2) it never teaches the overall screen layout, (3) any input skips the typing text and the "NICE!" card, (4) the tour moves the player between screens, so they never learn navigation. About 20 search/fetch calls. Several primary sources (GDC Vault, Lostgarden, Koster) were unreachable or did not appear in search, so those points are listed under Gaps rather than cited.

## Learn-by-doing vs. telling; gating; introduce-develop-twist-master structure

### Takeaway
The strongest sources agree: teach one mechanic by having the player do it in a safe setting, then build on it. Text-only instruction, and tips memorized upfront, don't improve performance. For the Dial, each step should be an action the player performs on the real UI, introduced, practiced, then varied, rather than a caption they read.

### Cited Findings
- Hayashida (director of Super Mario 3D Land) based his level structure on kishōtenketsu. He teaches one mechanic in a safe setting, then gives "a slightly more complicated scenario," then "something crazy happens that makes you think about it in a way you weren't expecting," then you "demonstrate... mastery." — [Wikipedia: Koichi Hayashida, citing the Gamasutra interview](https://en.wikipedia.org/wiki/Koichi_Hayashida); [Game Developer: "The secret to Mario level design"](https://www.gamedeveloper.com/design/the-secret-to-i-mario-i-level-design)
- In 3D Land, each level is built around one opening concept carried all the way through (2-2 snake panels, 2-4 reversible platforms, 3-4 falling blocks). Hayashida says he only became "a lot more rigorous about enforcing that" with 3D Land. — [80.lv summary of Mark Brown/GMTK](https://80.lv/articles/learning-level-design-with-super-mario/); [Wikipedia](https://en.wikipedia.org/wiki/Koichi_Hayashida)
- NN/g found that deck-of-cards (carousel) tutorials "didn't improve task performance." They "tend to make the interface appear more complicated than it actually is" and strain memory, and NN/g states "we don't recommend deck-of-cards onboarding." — [NN/g, Mobile-App Onboarding: An Analysis of Components and Techniques](https://www.nngroup.com/articles/mobile-app-onboarding/)
- NN/g favors interactive walkthroughs that let users learn by doing in a low-stakes environment. Examples: Temple Run 2 gives timely instructions during actual play, and MindNode uses a practice map with a skip option. — [NN/g onboarding components](https://www.nngroup.com/articles/mobile-app-onboarding/)
- NN/g also says upfront multi-step tutorials that must be memorized before acting should be avoided, and that "learning by doing" is preferred. — [NN/g, Mobile Instructional Overlays](https://www.nngroup.com/articles/mobile-instructional-overlay/)
- Half-Life 2's Ravenholm teaches a rule through a staged scene with no text: a sawblade and a zombie. The GMTK summary says "In just 10 seconds, Valve taught the player that circular saws are great against zombies," in contrast to Dead Space's on-screen text. — [wnhub reprint of GMTK "Half-Life 2's Invisible Tutorial"](https://wnhub.io/news/other/item-11774); [GMTK video transcript page](https://amara.org/v/C3BGB)
- Egoraptor's Sequelitis Mega Man X episode argues for teaching "through gameplay and subtle feedback rather than through obtuse tutorials and on-screen prompts." It includes a running gag of a helper (Roll) interrupting to state the obvious, which he shouts down. — [Destructoid](https://destructoid.com/?p=118378); [TV Tropes: Sequelitis](https://tvtropes.org/pmwiki/pmwiki.php/WebVideo/Sequelitis)
- The MMX intro stage's main job is reportedly to introduce wall-jumping, the series' biggest new mechanic. Note this is an opinion piece. — [Nintendo Life Soapbox](https://nintendolife.com/features/soapbox-mega-man-xs-tutorial-is-the-perfect-intro-to-capcoms-sublime-sub-series)
- Celeste's prologue layers climb and dash onto walk and jump, one at a time. A collapsing bridge forces a leap, then a bird shows the dash input, and quick respawns reinforce the lesson. Each new mechanic arrives with a new environment. — [the-pixels review](https://the-pixels.com/?p=107268); [mechanicsofmagic](https://mechanicsofmagic.com/?p=14811); [Celeste wiki](https://celestegame.fandom.com/wiki/Celeste). Dissent: a RAWG reviewer says some mechanics aren't taught clearly. — [RAWG](https://rawg.io/reviews/300474)
- Game Accessibility Guidelines: don't convey essential information, especially instructions, through text alone. Reinforce it with visuals or speech. — [Game Accessibility Guidelines (full list)](https://gameaccessibilityguidelines.com/?p=3102)

### Inferences
- The current "spotlight + wait for one input" step amounts to hard gating with only an introduce step. Adding a practice beat (e.g. "turn the ring a few more times, watch the number"), plus a twist where the context makes sense (e.g. the same ring on the commander-damage screen), turns each concept into a short Hayashida arc and slows the tour without padding it.
- Soft gating, which waits for the action but accepts reasonable variants and lets the user keep exploring, fits a life counter better than hard gating on one exact input.
- The mascot should demonstrate (animate the ring or point at it) rather than describe, per the HL2/MMX "show, don't tell" findings.

### Gaps
- I couldn't retrieve the original Gamasutra Hayashida interview text or a Sequelitis transcript, so the quotes come from secondary coverage.
- No primary source was found on Portal's test-chamber teaching (Valve dev wiki pages returned only boilerplate). The common claim that each chamber introduces exactly one new element is unverified here.
- I found no source formally defining "soft vs. hard gating" with data.

## Orientation: teaching the screen layout; coach marks, spotlights, overlays

### Takeaway
NN/g recommends one hint per interaction, shown contextually when it becomes relevant. Show it with minimal text and visuals, styled distinctly from real UI. If a screen needs an introduction, use a single visual "here's what this screen is" hint, not a chain of popups. For the Dial, that supports one short orientation beat per screen (a region map), followed by contextual single-target steps.

### Cited Findings
- Limit each overlay to one interaction: "focus on a single interaction" rather than explaining every area of the screen. Many tips at once overloads short-term memory, users "dismiss hints more quickly," and chains of tips make the app seem complicated. — [NN/g, Mobile Instructional Overlays](https://www.nngroup.com/articles/mobile-instructional-overlay/)
- If a screen needs an introduction, a single visual hint modal explaining the screen's purpose beats a series of popups. — [NN/g, Mobile Instructional Overlays](https://www.nngroup.com/articles/mobile-instructional-overlay/)
- Show hints when they are relevant. In NN/g's YouTube Android example, each coach mark appears as the user reaches that section, which also shows where in the workflow a feature belongs. — [NN/g, Mobile Instructional Overlays](https://www.nngroup.com/articles/mobile-instructional-overlay/)
- Make overlays visually distinct from interactive UI. Wimbledon app users didn't realize the overlay wasn't interactive. NN/g suggests a different font or a handwritten feel, and warns against reusing UI styling for coach marks (Ness app). — [NN/g, Mobile Instructional Overlays](https://www.nngroup.com/articles/mobile-instructional-overlay/)
- Highlighting every interaction at once (NOAA Weather) was "highly obtrusive." Coach marks are "often nice-to-have and not need-to-have." Explaining standard, self-explanatory icons is "useless and simply waste[s] users' time." — [NN/g onboarding components](https://www.nngroup.com/articles/mobile-app-onboarding/)
- Contextual help is preferred over upfront tutorials. Surface a feature when it becomes actionable (e.g. show stats after 7 days of logged data). Errors are a "teachable moment." — [NN/g onboarding components](https://www.nngroup.com/articles/mobile-app-onboarding/)
- Users skim or skip instructions, and mobile users even more so. Keep text minimal and pair visuals with ultra-short text. — [NN/g, Mobile Instructional Overlays](https://www.nngroup.com/articles/mobile-instructional-overlay/)
- NN/g's overall stance: skip onboarding where possible, invest in usability, and test without onboarding first. — [NN/g onboarding components](https://www.nngroup.com/articles/mobile-app-onboarding/)

### Inferences
- An orientation beat on the Dial could spotlight regions in sequence with very short labels ("YOUR LIFE" / "OPPONENTS" / "MENU"). Each would be acknowledged by a deliberate press, so the user builds a mental map before any action is asked. To stay within NN/g's "one thing at a time" rule, keep it to about 3 regions per screen, one per beat, rather than a labeled diagram all at once.
- The dimmed spotlight plus mascot bubble already differs visually from the game UI, which satisfies NN/g's distinctness rule. The bubble should never look like a tappable game element unless it is one.
- A 120x120 pixel-art screen sharpens the "minimal text" rule: a 2-4 word label per region is the practical maximum.

### Gaps
- NN/g gives no numeric limit on tips per screen beyond "one at a time."
- I found no source specifically on orientation for round or tiny screens (smartwatch onboarding research would be the next search).

## Pacing and reading: typewriter speed, dwell times, accidental-skip protection

### Takeaway
There is no standard typewriter speed. Engines default to about 20-50 chars/s, and design guidance suggests 30-50 ms/char with extra pauses at punctuation, adjustable. Adults read silently at about 238 wpm (about 4 words/s). Players should advance text at their own pace instead of on timers. The established fixes for accidental skipping: separate "finish line" from "advance/dismiss," add a short post-appearance input lockout, and throttle repeated inputs. GAG cites 0.5 s as an input cooldown value.

### Cited Findings
- Typewriter defaults vary by engine. Godot Dialogue Manager defaults to 0.02 s/char (about 50 cps). GDevelop's auto-typing defaults to 0.05 s between letters (about 20 cps). — [Godot Dialogue Manager docs](https://www.mintlify.com/nathanhoad/godot_dialogue_manager/usage/dialogue-label); [GDevelop auto typing](https://wiki.gdevelop.io/gdevelop5/extensions/auto-typing/)
- One dialogue UI guide recommends 30-50 ms per character (about 20-33 cps), longer pauses after punctuation, and adjustable speed. — [abratabia Dialogue UI](https://www.abratabia.com/game-ui-design/dialogue-ui.php)
- Yarn Spinner's Classic RPG presenter supports per-line speed changes and pauses. Pressing skip speeds the typewriter up until the next stop point instead of jumping past it. — [Yarn Spinner Classic RPG docs](https://docs.yarnspinner.dev/yarn-spinner-for-unity/unity-add-ons/classic-rpg)
- Brysbaert (2019) meta-analysis: adults average 238 wpm silently for English non-fiction (190 studies, 18,573 participants), and 260 wpm for fiction. Most adults fall in 175-300 wpm for non-fiction. Oral reading averages 183 wpm. The common 300 wpm figure is an overestimate. — [Brysbaert 2019, J. Memory & Language (PDF)](https://www.Gwern.net/doc/psychology/linguistics/2019-brysbaert.pdf); [BPS Research Digest](https://www.bps.org.uk/research-digest/most-comprehensive-review-date-finds-average-persons-reading-speed-slower)
- Game Accessibility Guidelines (cognitive) recommend letting players advance text prompts at their own pace, which removes any required reading speed or sustained attention (examples: Zelda: Ocarina of Time, Awakening: The Dreamless Castle). GAG also lists "include an option to adjust the game speed" (Basic, motor) and allowing non-core elements to be skipped. — [Game Accessibility Guidelines](https://gameaccessibilityguidelines.com/?p=3102); [GAG intermediate](https://gameaccessibilityguidelines.com/intermediate/)
- GAG (Advanced, motor) recommends a cool-down period of 0.5 s between inputs. This targets tremor and accidental repeat presses, not dialogue specifically. — [Game Accessibility Guidelines](https://gameaccessibilityguidelines.com/?p=3102)
- Developer anecdote: binding "finish typing" and "advance line" to the same key caused accidental line skips even after remapping. The fix was a dedicated skip action, so skipping is deliberate. — [itch.io dev forum](https://itch.io/post/1615153)
- Player observation (Frogmag): lines after a dialogue choice ignore input for a short window, presumably to prevent accidental skipping. — [speedrun.com Dialogue skip mechanics](https://www.speedrun.com/posts/29o8w)
- Xbox Accessibility Guidelines updates call for the speaker name for text-only dialogue and larger default subtitle text. — [XAG version history](https://learn.microsoft.com/ar-sa/xbox/accessibility/xag-version-history)

### Inferences (worked numbers for the Dial)
- At 238 wpm (about 4 words/s, roughly 20-25 chars/s including spaces), a 6-word bubble takes about 1.5 s to read after it finishes typing. A ~25 cps typewriter roughly matches reading speed, so the user reads along. Above about 40 cps, text appears faster than it's read, which reinforces the "too fast" feeling.
- Suggested input model: (a) the first input during typing completes the line, never advances; (b) ignore input for about 300-500 ms after text completes or a card appears (GAG's 0.5 s is a defensible upper value); (c) only a deliberate button press advances or dismisses, while ring turns and stray touches don't; (d) "NICE!" success cards hold for a minimum dwell (e.g. ~800-1200 ms) before they accept dismissal. That dwell figure is my estimate; no source gave a celebration duration.
- Using the push button as the sole "advance" input matches the "dedicated, intentional skip" fix. The ring and touchscreen stay free for the actions being taught.

### Gaps
- I found no authoritative source (GDC talk or style guide) giving a minimum dwell time for success or celebration feedback, or a standard dialogue lockout duration. The 0.5 s GAG figure is a general motor guideline.
- I found no published default text speeds for specific commercial games (e.g. Pokémon's slow/mid/fast cps), so I can't cite them.

## Progressive disclosure and cognitive load

### Takeaway
One concept per step or card, shown at the moment of relevance, and introduced gradually. Chains of tips and many simultaneous hints raise cognitive load and get dismissed faster.

### Cited Findings
- If cards are used: keep a visible Skip, minimize the number of cards, and cover one concept per card. — [NN/g onboarding components](https://www.nngroup.com/articles/mobile-app-onboarding/)
- Showing many hints at once increases cognitive load, short-term memory fades quickly, and chains of tips make the product seem complicated. — [NN/g, Mobile Instructional Overlays](https://www.nngroup.com/articles/mobile-instructional-overlay/)
- Celeste builds on four core verbs (walk, jump, climb, dash), adding one at a time, and most of the game is completable with those four at a basic level. — [mechanicsofmagic](https://mechanicsofmagic.com/?p=14811)
- 3D Land: one concept per level, carried through the whole level. — [80.lv](https://80.lv/articles/learning-level-design-with-super-mario/)
- Fitplan's onboarding survey showed progress and offered Skip, cited approvingly by NN/g. — [NN/g onboarding components](https://www.nngroup.com/articles/mobile-app-onboarding/)

### Inferences
- For the Dial: group the tour into chapters of 3-5 steps per screen (orient, act, practice, recap). Show a progress cue such as pips on the ring edge. End with a recap or map beat that names the screens and how to move between them, consolidating before the user is released.
- Because short-term memory fades fast (NN/g), a recap beat matters most for navigation, which spans screens and is the hardest thing to hold in mind.

### Gaps
- I found no cited working-memory number (e.g. Cowan's ~4 chunks) in this pass. If wanted, cite Cowan (2001) directly.

## Agency and navigation ownership

### Takeaway
The cited sources consistently favor the player performing the action over being shown or moved. Auto-teleporting between screens is the overlay equivalent of "telling," and it skips the one skill (navigation) the user has to retain.

### Cited Findings
- Interactive walkthroughs (learn by doing) beat passive tutorials, and passive tutorials didn't improve task performance. — [NN/g onboarding components](https://www.nngroup.com/articles/mobile-app-onboarding/)
- Contextual hints that appear as the user reaches a section also communicate where in the workflow a feature lives, which supports navigation learning. — [NN/g, Mobile Instructional Overlays](https://www.nngroup.com/articles/mobile-instructional-overlay/)
- Mega Man / MMX praised for teaching through play and subtle feedback, without hand-holding. — [themmnetwork](https://themmnetwork.com/2011/11/01/sequelitis-takes-on-mega-man-and-mega-man-x/); [Destructoid](https://destructoid.com/?p=118378)

### Inferences
- Replace each "tour moves you to screen X" with a step that spotlights the navigation affordance and waits for the user to use it ("Hold the button to open the menu"). Then confirm arrival ("You're in the menu!"), and later have the user navigate back unprompted as the test or mastery beat.

### Gaps
- Dan Cook's Lostgarden "skill atoms" essay (The Chemistry of Game Design) returned 404, and search didn't find it. The skill-atom loop (action, simulation, feedback, model update) is well known but unverified this session. Likewise, I didn't retrieve Raph Koster's *Theory of Fun* (fun as learning patterns), Schell's *Art of Game Design*, or specific GDC tutorial talks. A report writer should treat these as uncited background.

## Skippability and replay

### Takeaway
Onboarding should be brief, optional, and skippable, with a highly visible Skip. Experts and returning users need a way out and a way back in.

### Cited Findings
- Keep onboarding brief, optional, and limited to what is new or unfamiliar. Deck-of-cards flows need a highly visible Skip. MindNode's practice walkthrough had a skip option. — [NN/g onboarding components](https://www.nngroup.com/articles/mobile-app-onboarding/)
- Feature-specific onboarding fits returning users when genuinely new features ship (Chase's skippable budgeting cards). — [NN/g onboarding components](https://www.nngroup.com/articles/mobile-app-onboarding/)
- GAG: allow non-core gameplay elements to be skipped, via settings or in-game. — [Game Accessibility Guidelines](https://gameaccessibilityguidelines.com/?p=3098)
- Miyamoto reportedly wanted to remove Navi but kept her because returning players who took a break might get lost. That's the tension between re-entry help and annoying experts. — [Wikipedia: Navi](https://en.wikipedia.org/wiki/Navi_(The_Legend_of_Zelda)); [Gameranx](https://gameranx.com/updates/id/518469/article/navi-from-ocarina-of-time-wasnt-perfect-according-to-miyamoto/)

### Inferences
- Offer a skip on the tour's first screen (e.g. long-press = skip tour). Allow per-chapter replay from a menu ("Tour: Life / Commander damage / Menu"), so a returning player can refresh one area without redoing everything.

### Gaps
- I found no data on what share of users skip tutorials.

## Mascot and guide characters

### Takeaway
Guides fail when they interrupt, repeat themselves, or state the obvious (Navi, Roll in Sequelitis). Keep guide lines short, optional where possible, and focused on non-obvious things.

### Cited Findings
- Navi's annoyance came from limited dev time producing simple, repetitive advice. Miyamoto later saw this as a major weakness. — [Wikipedia: Navi](https://en.wikipedia.org/wiki/Navi_(The_Legend_of_Zelda))
- Complaints center on her pausing the game abruptly to deliver info, and on hints about the most obvious details. Much of her info was optional. — [Zelda Universe fan evaluation](https://zeldauniverse.net/features/fair-treatment-of-the-fairy-the-fans-evaluate-navi/); [Retro Dodo](https://retrododo.com/navi-zelda/)
- Designers face "a delicate balancing act between helping new players, and not frustrating more advanced individuals." — [Gameranx](https://gameranx.com/updates/id/518469/article/navi-from-ocarina-of-time-wasnt-perfect-according-to-miyamoto/)
- Sequelitis parodies a helper (Roll) who keeps interrupting with obvious information. — [TV Tropes: Sequelitis](https://tvtropes.org/pmwiki/pmwiki.php/WebVideo/Sequelitis)
- Text-only dialogue should show who is speaking. — [XAG version history](https://learn.microsoft.com/ar-sa/xbox/accessibility/xag-version-history)

### Inferences
- The mascot's bubbles should stay under about 8 words, never explain the self-evident (NN/g's "standard icons" point), and celebrate briefly, which is where personality belongs.

### Gaps
- I found no sourced design analysis of Balatro's Jimbo tutorial or of Clippy's failure in this pass. Claims about Jimbo (short, skippable, personality-forward quips) and Clippy (unsolicited interruption, inability to be dismissed permanently) are background knowledge only.
