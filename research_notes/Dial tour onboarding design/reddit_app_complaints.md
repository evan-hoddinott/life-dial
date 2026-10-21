# What Commander players dislike about life counters

Research date: October 21, 2026.

Players in this Reddit sample most often struggle with hidden controls, commander-damage entry, and setup. A counter can have the right features and still be difficult to explain to the rest of the table. Lifetap receives substantial praise for commander tracking, but its less visible gestures also generate questions. CounterSpell illustrates the tension between extensive features and easy shared use. Several complaints are historical: later replies describe fixes or new features. These findings describe reported experiences, not tests of current app versions.

## Scope and evidence limits

The search covered r/EDH, r/magicTCG, r/mtg, r/CompetitiveEDH and r/custommagic, with additional relevant threads from r/CasualMTG. Searches for app communities did not establish a useful dedicated subreddit for the requested apps. No relevant r/custommagic phone-counter discussion surfaced. That is a search gap, not evidence that none exists.

Researchers attempted direct Reddit retrieval using old.reddit.com search JSON and thread URLs with `.json`. Those attempts were blocked, inaccessible or returned cache misses; a command-line attempt returned HTTP 000. Four unique ordinary Reddit HTML threads were retrieved across the team: `ejihsc`, `ejijrk`, `18cum3f` and `16csc2k`. All other evidence below comes from search-indexed Reddit posts or comment excerpts, which can omit context. No current app installation, battery measurement or feature test was performed.

Each table row identifies a thread by its Reddit ID, linked subreddit and publication year. Later comments are identified when relevant. These tables also serve as the source registry. “User” means a commenter or player reporting their own experience; “developer” means an app author describing a product, motivation or proposed fix. A developer's promise does not establish that a fix shipped. Favorable comparisons do not establish that another app lacks the praised feature.

## Requested apps

### Lifetap

| Source | Concrete complaints or requests | What people praise; corrections and context |
|---|---|---|
| [gexkd4 · r/EDH · 2020](https://www.reddit.com/r/EDH/comments/gexkd4/) | Users could increase or reset commander/poison counters but could not decrement them: an accidental ninth poison counter required resetting and entering eight again. Android rotation broke the interface. Users requested partner tracking, distinct initial player colors, guidance for hold-to-change-by-ten and two-finger dismissal, and clearer temporary-change/monarch feedback. A **2024** follow-up reports the hide-status-bar setting failing after reopening. | Users liked the commander-damage grid, counter coverage, stored mana and ten-point changes. Developer acknowledged rotation and partner limitations and reported releasing color customization in May 2020. The later decrement instructions below qualify the original complaint. |
| [gxva6i · r/magicTCG · 2020](https://www.reddit.com/r/magicTCG/comments/gxva6i/) | Holding to adjust life could overshoot from ten to twenty, requiring correction. An old-iPad user reported delayed repeated taps while acknowledging the device might explain it. Switching from a single-player card background to multiplayer excessively zoomed the art. Requests included saved player settings and artwork search by artist. | Commenters described the app as intuitive and their favorite counter. These are historical reports, including a hardware-qualified performance complaint. |
| [1mkup1w · r/EDH · 2025](https://www.reddit.com/r/EDH/comments/1mkup1w/) | A user could not find tutorials or understand commander-damage entry and its effect on life. Part of the confusion concerned game rules, so this supports an onboarding problem rather than incorrect rules implementation. | Replies explain automatic life subtraction and holding the commander-damage number to reveal a minus control. This is counterevidence to treating the 2020 inability to decrement as current. |
| [16avbiq · r/magicTCG · 2023](https://www.reddit.com/r/magicTCG/comments/16avbiq/) | A commenter preferred a new web counter's automatic different player colors because Lifetap required manual color setup. | The same commenter found Lifetap more intuitive than that alternative. |
| [16csc2k · r/EDH · 2023](https://www.reddit.com/r/EDH/comments/16csc2k/) | A user found accidental zero-life elimination difficult to reverse. Another could not find partner commander tax. | Replies say automatic elimination can be disabled and restoring life after elimination had been fixed; another explains holding a player in the commander tracker to enable partners and the second tax counter. Keep these answers attached to the complaints. |
| [11e8uu1 · r/mtg · 2023](https://www.reddit.com/r/mtg/comments/11e8uu1/) | No attributable Lifetap negative in the retrieved text. | Users recommend its counters and persistence; one reopened it after three days and found the previous life totals retained. |
| [1eptwf1 · r/EDH · 2024](https://www.reddit.com/r/EDH/comments/1eptwf1/) | No app-specific negative established. General dislike of tracking commander damage is not a Lifetap defect. | Users describe selecting portraits to record commander damage and having life reduced automatically. One discusses tracking a stolen commander by its owner. |
| [1em1r3n · r/EDH · 2024](https://www.reddit.com/r/EDH/comments/1em1r3n/) | No concrete Lifetap negative established. | Several users recommend it after trying alternatives; one says it tracks everything they need. |

### Lotus, native app

| Source | Concrete complaints or requests | What people praise; corrections and context |
|---|---|---|
| [zet0x8 · r/EDH · 2022](https://www.reddit.com/r/EDH/comments/zet0x8/) | A Lotus user named missing commander-damage tracking as its downside and used dice instead. | They liked its simplicity and roadmap. This limitation predates the 2024 update discussion. |
| [11e8uu1 · r/mtg · 2023](https://www.reddit.com/r/mtg/comments/11e8uu1/) | A player reported losing the active game after several hours in the background. When another user suggested history, the player said it allowed viewing the game but not resuming it. | The dissatisfied player still preferred Lotus's design; another said it worked well for their group. |
| [1epm8xr · r/magicTCG · 2024, later follow-up](https://www.reddit.com/r/magicTCG/comments/1epm8xr/) | Existing Lotus users welcomed finally gaining commander tracking. One wanted clearer life-up/down regions because friends needed repeated attempts, and found the icon that cycles counter types confusing. Later comments could not find direct numeric life setting or the former game timer after an update. | Users liked the clean appearance and customization. The developer announced the native update on August 30, 2024. An inability to find a control does not establish permanent feature removal. |
| [1em1r3n · r/EDH · 2024](https://www.reddit.com/r/EDH/comments/1em1r3n/) | No specific Lotus negative established. | A user and friend liked it, especially on an iPad with more players. |

### Lotus-related browser successor, lifecounter.app

These browser reports must not be relabeled as native Lotus defects.

| Source | Concrete complaints or requests | What people praise; corrections and context |
|---|---|---|
| [1epm8xr · r/magicTCG · 2024, later follow-up](https://www.reddit.com/r/magicTCG/comments/1epm8xr/) | Users had to extend screen timeout; commander input on the opposite side appeared upside down to the person entering it; swiping on plus/minus regions changed life instead of opening the intended view because the swipe target was the central number. A user requested life history. | Users liked intuitive commander tracking and the draggable monarch. Developer reported adding history and acknowledged that reloading after restart needed connectivity. The connectivity limitation is developer-confirmed, not an independently reported user failure. |
| [1erf5w4 · r/EDH · 2024](https://www.reddit.com/r/EDH/comments/1erf5w4/) | A user did not recognize the gray line as a swipe affordance and suggested an arrow. Other users thought the icon resembled Carbon/TCGplayer and the interface resembled Moxtopper; these are resemblance opinions, not established copying. | An existing native Lotus user said they had switched years earlier and loved it. That praise concerns Lotus, not proof of the browser version's reliability. |

### MTG Companion, official Wizards app

| Source | Concrete complaints or requests | What people praise; corrections and context |
|---|---|---|
| [199n0ft · r/mtg · 2024](https://www.reddit.com/r/mtg/comments/199n0ft/) | A Commander player developing an alternative complained about loading delay, home-screen and format-selection steps, scrolling to commander damage, tiny similar opponent icons, and short swipes failing. Extra counters felt unnecessary for their pod. | They valued event participation. This is a competitor-author's first-person account, retained as context but excluded from the strict frequency ranking. Their preferred starting life for a two-player format is not a finding about Commander rules. [199n0fw · 2024](https://www.reddit.com/r/mtg/comments/199n0fw/) duplicates the same opening account and is not counted again. |
| [18cum3f · r/CompetitiveEDH · 2023](https://www.reddit.com/r/CompetitiveEDH/comments/18cum3f/) | Users criticized the UI, absent life history, power use and wrong commander-damage icons. | Another user said Companion worked for tracking totals, while personally managing all totals rather than placing the phone centrally. These are reported impressions, including unmeasured battery consumption. |
| [hya2cy · r/magicTCG · 2020](https://www.reddit.com/r/magicTCG/comments/hya2cy/) | An iPhone/TestFlight user said the screen slept after several minutes, forcing repeated unlocks to change life. | They liked the concept and called the counter neat. Their separate tournament-results-history complaint is not a life-change-history complaint. |
| [16csc2k · r/EDH · 2023](https://www.reddit.com/r/EDH/comments/16csc2k/) | A hypothetical objection about tapping through a large life gain was answered with a reminder that shortcuts exist; it is not counted as an observed input defect. | Users called it sufficient and convenient because they already needed it for events. |
| [11e8uu1 · r/mtg · 2023](https://www.reddit.com/r/mtg/comments/11e8uu1/) | No specific Companion negative established. | A user praised counter coverage, automatic life subtraction for commander damage, leaving/resuming games, free access and store-event usefulness. |
| [15wdzah · r/mtg · 2023](https://www.reddit.com/r/mtg/comments/15wdzah/) | No specific Companion negative established. | Recommendation highlights commander damage, infect and game customization. |
| [1fpbex9 · r/magicTCG · 2024](https://www.reddit.com/r/magicTCG/comments/1fpbex9/) | An unspecific negative judgment provides no concrete pain point to count. | Users liked having pairings and life tracking together; a Commander player liked seeing everyone's totals at a glance. |
| [1bynjas · r/EDH · 2024](https://www.reddit.com/r/EDH/comments/1bynjas/) | No specific Companion negative established. | A user recommended the Wizards app for tracking commander damage. |
| [1i0oqlu · r/magicTCG · 2025](https://www.reddit.com/r/magicTCG/comments/1i0oqlu/) | A commenter disliked added Commander features and changing life buttons from vertical to horizontal. | Their Commander participation is not established. This shows a conflicting audience preference and is excluded from the Commander complaint ranking. |

The [2019 indie “MTG Companion App” thread, cfznfq](https://www.reddit.com/r/magicTCG/comments/cfznfq/) concerns a different developer's prototype. Its complaints are not assigned to official Companion.

### CounterSpell

| Source | Concrete complaints or requests | What people praise; corrections and context |
|---|---|---|
| [c6yr33 · r/EDH · 2019](https://www.reddit.com/r/EDH/comments/c6yr33/) | A user thought it too complicated to introduce to strangers at a store. A paying iOS user could not find commander images; developer confirmed Android-only availability then. “Damage taken by” confused a user about attribution. Another could not remove players or select a saved subset without deleting saved people. | Users liked dice, coin flips, commander damage and tax; one learned most features in roughly five minutes. Developer confirmed subset selection had been removed. The author's manifesto about problems in other counters is excluded from counts. |
| [c89mqx · r/magicTCG · 2019](https://www.reddit.com/r/magicTCG/comments/c89mqx/) | Independent commenters found it overwhelming and requested longer player names for deck names and finishing positions/winners in history. | A user liked custom names and history and thought it suited one person tracking everyone. This crosspost has distinct commenter feedback; the duplicated announcement is not counted as another complaint. |
| [ejihsc · r/EDH · 2020](https://www.reddit.com/r/EDH/comments/ejihsc/) | Simple mode displayed commander damage but could not enter it. A user described mode changes and phone rotation requiring over five taps. A remote player wanted a single-player view with incoming commander damage. Another reported a donation failing to unlock Pro despite refresh and reinstall. | An Android user said they loved the app. Developer promised damage entry in simple mode; current implementation was not checked. |
| [ejijrk · r/magicTCG · 2020](https://www.reddit.com/r/magicTCG/comments/ejijrk/) | Users found gestures frustrating to explain around a table. A user wanted commander lifelink/infect preferences retained through game resets and reset only when changing commanders. | A user found commander-image changes quick and easy. Developer agreed to an optional persistence setting. |
| [m3fyic · r/magicTCG · 2021](https://www.reddit.com/r/magicTCG/comments/m3fyic/) | Developer said teaching the growing feature set was difficult; this is developer context, not an independent complaint. | A user was impressed by specialized functions absent from other counters they had seen. |

### Dragon Counter

| Source | Concrete complaints or requests | What people praise; corrections and context |
|---|---|---|
| [ewigvv · r/CasualMTG · 2020](https://www.reddit.com/r/CasualMTG/comments/ewigvv/) | A launch user immediately missed commander-damage tracking. | Developer promised it; the February announcements below describe its addition. Launch descriptions of history, dark mode and six players are developer claims. |
| [f6h53m · r/magicTCG · 2020](https://www.reddit.com/r/magicTCG/comments/f6h53m/) | A user could not find poison or other counters and wanted visible plus/minus controls when assigning damage. | The user praised dark mode. Developer said additional counters were planned. |
| [f6gxj7 · r/CasualMTG · 2020](https://www.reddit.com/r/CasualMTG/comments/f6gxj7/) | Muted commander-damage numbers looked like an inactive window and were hard to read; chart contrast depended on the background/number combination. | The same commenter called it elegant. Developer agreed to improve contrast. |
| [f6gt8c · r/mtg · 2020](https://www.reddit.com/r/mtg/comments/f6gt8c/) | A user requested editable player names instead of tags. | A commenter bought it to support development but had not yet tried it in games. Developer promised names in the next update. |
| [fi42og · r/magicTCG · 2020](https://www.reddit.com/r/magicTCG/comments/fi42og/) | A user could not find an efficient way to add hundreds of life; swiping was the fastest method they found but still inadequate. | Commenters liked the app and multi-opponent commander tracking. Single-player mode and expanded counter capacity were developer-announced features. |
| [16csc2k · r/EDH · 2023](https://www.reddit.com/r/EDH/comments/16csc2k/) | No Dragon-specific negative established. | A user said their group used Dragon Counter and it worked well. |

### Carbon

| Source | Concrete complaints or requests | What people praise; corrections and context |
|---|---|---|
| [ejijrk · r/magicTCG · 2020](https://www.reddit.com/r/magicTCG/comments/ejijrk/) | A commenter said invisible plus/minus controls were problematic. | They still found Carbon easier to explain than CounterSpell's gestures. |
| [wfw0bd · r/EDH · 2022](https://www.reddit.com/r/EDH/comments/wfw0bd/) | A user struggled to separate commander damage by opponent. | A reply explained swiping down to add counters and described also using counters for commander power. This supports discoverability trouble, not proven absence of tracking. |
| [18cum3f · r/CompetitiveEDH · 2023](https://www.reddit.com/r/CompetitiveEDH/comments/18cum3f/) | Users accidentally opened extra counters and did not know how to return; small finger movements caused taps not to register. OP reported Android maintenance/availability trouble and needing an external APK. | Despite those problems, OP had not found an alternative they preferred. |
| [1apgd85 · r/EDH · 2024](https://www.reddit.com/r/EDH/comments/1apgd85/) | A long-time user changed phones and could not find Carbon in the store. | Replies distinguish Android absence from continued Apple availability. Users valued quick, simple operation; one preferred it even after moving to Lifetap. |
| [gexkd4 · r/EDH · 2020](https://www.reddit.com/r/EDH/comments/gexkd4/) | No additional Carbon defect established by the comparison. | A user preferred Carbon aesthetically while favoring Lifetap's commander-damage handling. |
| [16csc2k · r/EDH · 2023](https://www.reddit.com/r/EDH/comments/16csc2k/) | No additional specific negative established. | A user said Carbon had been their favorite for years. |

### LifeTotal: identity uncertainty limits attribution

The excerpts do not reliably identify every app called LifeTotal/Lifetotal. Treat the following as praise attached to the name used in the thread, not a verified unified feature list for one product. They are excluded from complaint-frequency counts.

| Source | Concrete complaints or requests | Praise and identity limit |
|---|---|---|
| [199n0ft · r/mtg · 2024](https://www.reddit.com/r/mtg/comments/199n0ft/) | The alternative-app author preferred avoiding swipes. This is a design preference, not a demonstrated LifeTotal malfunction. | A commenter called LifeTotal user-friendly and described swiping up for poison and commander damage. Exact publisher was not established. |
| [mli4og · r/mtg · 2021](https://www.reddit.com/r/mtg/comments/mli4og/) | No concrete negative established. | A commenter preferred LifeTotal's font/interface to a proposed app and suggested it as a benchmark. |
| [nv4sv8 · r/EDH · 2021](https://www.reddit.com/r/EDH/comments/nv4sv8/) | No concrete LifeTotal negative established. | A commenter valued its running life-change display, which alternatives they tried lacked. Exact product identity remains uncertain. |

### Moxfield's life counter, Spark, Life Counter Pro and Arena-style counters

| Requested name | Result of this search |
|---|---|
| Moxfield's life counter | No attributable Reddit feedback about a Moxfield-owned phone life counter was found. The [2024 school-project discussion, 1cm6naz](https://www.reddit.com/r/mtg/comments/1cm6naz/), mentions Moxfield for decks and separately discusses learning counter controls. It cannot establish a Moxfield-counter defect. The [2025 tools discussion, 1obrpek](https://www.reddit.com/r/magicTCG/comments/1obrpek/), likewise separates deckbuilders from life counters. |
| Spark | Exact-name searches did not establish an attributable Reddit discussion. The name also surfaced more than one product identity, so no complaints or praise are assigned. |
| Life Counter Pro | Searches for “Life Counter Pro,” “MTG Life Counter Pro” and “LifeCounter Pro” did not produce useful attributable Reddit evidence. No finding about quality follows from that gap. |
| Arena-style counters | The phrase did not resolve to an identifiable phone app with Reddit feedback. Digital MTG Arena issues and unrelated games were excluded. |

## Other apps with relevant player feedback

| App and source | Concrete complaints or requests | What people praise; caveats |
|---|---|---|
| LifeElk · [geht4y · r/EDH · 2020](https://www.reddit.com/r/EDH/comments/geht4y/) | Bottom advertising made it unacceptable to one user, who requested paid removal. Another could not find the release in Google Play; an iPhone user requested iOS. | Users liked its design; a 2022 follow-up said the family loved it. |
| LifeElk · [ykisva · r/magicTCG · 2022](https://www.reddit.com/r/magicTCG/comments/ykisva/) | No independent complaint counted. | Developer announced iOS and an ad-removal option. This qualifies the older availability/ads reports without proving any current configuration. |
| LifeElk · [152xo61 · r/mtg · 2023](https://www.reddit.com/r/mtg/comments/152xo61/) | No app-specific criticism established. | A user recommended commander damage, poison, energy, dice/coin tools and six-player display. |
| EDH Shieldmate · [e03qjo · r/EDH · 2019](https://www.reddit.com/r/EDH/comments/e03qjo/) | A user called setup rough; an iOS user could not find it, and replies identified Android-only availability then. | Users liked counter coverage, names/backgrounds, dice/timer, color-identity backgrounds and absence of ads at that time. |
| EDH Shieldmate · [sxah8c · r/EDH · 2022](https://www.reddit.com/r/EDH/comments/sxah8c/) | OP found navigation difficult for occasional users and the interface cluttered. | The same player praised customization and counter variety. |
| EDH Shieldmate · [1kh6w1f · r/mtg · 2025](https://www.reddit.com/r/mtg/comments/1kh6w1f/) | A new user could not identify a bottom icon; replies identified the Commander 2013 symbol, presumably for commander damage. OP subsequently preferred Lifetap's cleaner interface. | OP initially called Shieldmate versatile. |
| EDH Shieldmate · [hs1bvj · r/EDH · 2020](https://www.reddit.com/r/EDH/comments/hs1bvj/) | No specific negative established. | A user liked blessing, monarch, poison, tax and dice on the main screen. |
| Lifelinker · [nv4sv8 · r/EDH · 2021](https://www.reddit.com/r/EDH/comments/nv4sv8/) | Large life gains took too long while holding plus, prompting a switch to CounterSpell. | OP otherwise liked Lifelinker and also praised Lifetap. |
| Lifelinker and Gauntlet · [fqmj52 · r/EDH · 2020](https://www.reddit.com/r/EDH/comments/fqmj52/) | One user said Lifelinker consumed too much battery, with Carbon described as easier on power. Another said Gauntlet's commander/player counters needed work and preferred Shieldmate for those. | Lifelinker otherwise worked well; Gauntlet's saved deck/player win rates appealed. A Talisman Magic Life Counter user liked the running life-change amount. |
| Magic Life Commander, Lifelinker and MTG Familiar · [ny9h8e · r/magicTCG · 2021](https://www.reddit.com/r/magicTCG/comments/ny9h8e/) | OP liked Magic Life Commander's per-opponent tracking but disliked damage not remaining visible. They could not find Lifelinker's commander damage and asked whether payment was required. | Familiar was recommended for visible commander damage; Shieldmate was called robust and reliable. Reports of Shieldmate's price were not uniformly complaints. |
| Lifelinker and Commander Tracker · [e03qjo · r/EDH · 2019](https://www.reddit.com/r/EDH/comments/e03qjo/) | Paid Lifelinker commander/infect features were mentioned, mostly favorably; not counted as a pricing complaint. Commander Tracker's four-player damage versus six-player life capacity was described, without an explicit complaint. | Lifelinker was praised for readability and phone/tablet use. Commander Tracker was praised for quick setup and center-table readability. |
| Playgroup.gg · [142ms7r · r/EDH · 2023](https://www.reddit.com/r/EDH/comments/142ms7r/) | An iOS user said account creation moved controls to the top and made the app unusable. An Android user saw a blank screen except for a Discord button. | Developer said a corrected release was being built; the fix was not independently verified. |
| Playgroup.gg · [16csc2k · r/EDH · 2023](https://www.reddit.com/r/EDH/comments/16csc2k/) | A user abandoned it after two or three weeks because login and damage entry were fiddly. | They liked its statistics but returned to Lifetap with a manual spreadsheet. |
| The Gathering Score · [1rmtd5w · r/CompetitiveEDH · 2026](https://www.reddit.com/r/CompetitiveEDH/comments/1rmtd5w/) | A user requested a full-screen damage submenu and buttons instead of a slow scrolling list. | They liked the playgroup feature and appearance. Developer accepted feedback; the developer's report that earlier icons confused people is not an additional independent complaint. |
| The Gathering Score · [1s4l65g · r/CompetitiveEDH · 2026](https://www.reddit.com/r/CompetitiveEDH/comments/1s4l65g/) | A commenter requested iOS; developer said it was not yet available. | Another commenter recommended the app. |
| Counter · [1sjbv7k · r/mtg · 2026](https://www.reddit.com/r/mtg/comments/1sjbv7k/) | An independent tester requested a one-tap first-run Commander/1v1 preset; another requested iOS, which the developer said was unavailable then. | A tester praised customization and free, ad-free access. Developer concerns about OLED burn-in and an older unnamed counter are not counted as user complaints about Counter. |
| MTG Dark Life Counter and MTG Familiar · [zet0x8 · r/EDH · 2022](https://www.reddit.com/r/EDH/comments/zet0x8/) | A recipient of recommendations expected to need time to learn Shieldmate and Dark Life Counter. This expectation is not counted as a tested defect. | Dark Life Counter was praised for board-token/counter support and many players. Familiar's local card/rules lookup was praised alongside its tracker/dice tools. |

## Top ten pain points in this sample

The ranking counts **distinct threads containing at least one independent user's explicit negative experience or feature request**. It is a frequency summary of this purposively searched corpus, not a representative survey, market-share adjustment or measure of current defect rates. One thread can enter multiple categories, but multiple comments or apps in the same category contribute only one count. The `199n0ft`/`199n0fw` duplicate and competitor-author motivation are excluded; independent comments on developer announcement threads are included. Separate crossposts with different user feedback count separately. No repeated author complaint is intentionally counted twice.

The exact ID lists below make the coding auditable against the linked source tables. Historical complaints count even when later addressed. Categories group the user's task or failure mode, not a claim that every included app has the same bug. Ties are ordered alphabetically by category name.

| Rank | Pain point and operational definition | Distinct threads | Exact thread IDs |
|---|---|---:|---|
| 1 | **UI discoverability and navigation:** unclear gestures/icons/wording, excessive mode changes, learning difficulty or fiddly damage entry. Excludes setup preferences alone. | 17 | `gexkd4`, `1mkup1w`, `1epm8xr`, `1erf5w4`, `c6yr33`, `c89mqx`, `ejihsc`, `ejijrk`, `f6h53m`, `wfw0bd`, `18cum3f`, `16csc2k`, `e03qjo`, `sxah8c`, `1kh6w1f`, `1rmtd5w`, `ny9h8e` |
| 2 | **Commander-damage tracking:** missing tracking/partners, unclear attribution, entry difficulty, wrong icons or poor damage visibility. | 13 | `gexkd4`, `zet0x8`, `1epm8xr`, `c6yr33`, `ejihsc`, `ewigvv`, `f6gxj7`, `wfw0bd`, `18cum3f`, `ny9h8e`, `fqmj52`, `1mkup1w`, `16csc2k` |
| 3 | **Player profiles and game setup:** names, colors, saved players/settings, initial presets or login friction. | 10 | `gexkd4`, `gxva6i`, `16avbiq`, `c6yr33`, `c89mqx`, `ejijrk`, `f6gt8c`, `e03qjo`, `16csc2k`, `1sjbv7k` |
| 4 | **Layout, rotation and readability:** orientation, contrast, visible damage, cropped artwork, unusable control positioning or unsuitable shared/single-player presentation. | 8 | `gexkd4`, `gxva6i`, `1epm8xr`, `ejihsc`, `f6gxj7`, `142ms7r`, `1rmtd5w`, `ny9h8e` |
| 5 | **Platform availability and parity:** missing store availability, unavailable iOS version or platform-exclusive feature. | 7 | `c6yr33`, `18cum3f`, `1apgd85`, `geht4y`, `e03qjo`, `1s4l65g`, `1sjbv7k` |
| 6 | **History and correction:** missing history/result records, difficult decrement/undo or recovery after an overshoot/elimination. Includes requests for records, without treating every record request as an undo request. | 6 | `gexkd4`, `gxva6i`, `1epm8xr`, `c89mqx`, `18cum3f`, `16csc2k` |
| 7 | **Accidental or unreliable touch input:** unintended counter values, overshooting holds, gesture conflicts or missed taps. | 5 | `gexkd4`, `gxva6i`, `1epm8xr`, `18cum3f`, `16csc2k` |
| 8 | **Persistence and runtime reliability:** lost games/settings, delayed input, blank/unusable screens or failed purchase restoration. This is a broad technical-failure category, separate from preferences about what to save. | 5 | `11e8uu1`, `gexkd4`, `gxva6i`, `ejihsc`, `142ms7r` |
| 9 | **Battery and screen sleep:** reported power consumption or interruptions caused by the display sleeping. These are related phone-operation concerns, not measured battery results. | 4 | `1epm8xr`, `hya2cy`, `fqmj52`, `18cum3f` |
| 10 | **Large-number entry:** slow hundreds-of-life adjustments or inability to find direct numeric setting. | 3 | `fi42og`, `nv4sv8`, `1epm8xr` |

Advertising has **one explicit negative/request thread**, LifeElk's `geht4y` (2020), below the top-ten threshold. A missing-secondary-counter request appears in Dragon Counter's `f6h53m` (2020), and a missing-game-timer report in Lotus's `1epm8xr` (2024 follow-up). These narrower topics should remain visible even though they do not outrank the categories above. Monetization references that merely describe a price, praise an inexpensive upgrade, or ask whether a feature is paid are not treated as objections to ads or pricing.

The clearest product lesson is that shared-table operation needs visible controls and straightforward recovery. More counters can be useful to the owner while confusing occasional users. The strongest positive reports reward automatic commander-to-life adjustment, readable totals, preserved games and quick changes. The evidence does not support declaring one app universally best, or treating an old launch-thread complaint as an unresolved current defect.
