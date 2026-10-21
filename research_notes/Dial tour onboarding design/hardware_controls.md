# Teaching Physical Controls on Small/Round Screens (M5Stack Dial tour)

Scope: concrete patterns, sequences and timings for teaching TURN / PRESS / HOLD / TAP and spatial layout on a 240x240 round display (120x120 pixel art) with a detented ring and a press button under the screen.

## 1. Smartwatch onboarding (Apple Watch Digital Crown, Galaxy Watch bezel, Pebble buttons, Wear OS rotary)

### Takeaway
Watch makers rarely teach controls with a long standalone tutorial. They teach by making the first real setup steps use the control: Pebble asks you to press Up to confirm pairing, Nest asks you to turn and press to choose a language, and Samsung ends setup with a short bezel tutorial. The Apple and Wear OS platform guidance focuses on two things: every crown or bezel turn gets visible feedback, and there's always a touch alternative. Our Dial tour can do the same: make each lesson's "practice" step an action that does something real.

### Cited Findings
- **Galaxy Watch:** setup ends with "accept the terms and conditions, and complete the tutorial to finish" (step 7). Samsung presents the bezel as giving quick access to features. — [Samsung Galaxy Watch Setup Guide](https://www.samsung.com/in/support/mobile-devices/galaxy-watch-setup-guide/)
- **Galaxy Watch bezel walkthrough (carrier-hosted):** an 8-step interactive sequence. It starts with waking the watch by turning the bezel, then opening Quick settings, scrolling the settings menu with the bezel, and reaching notifications and widgets with the bezel. Each step is one bezel action in a real UI context. — [TELUS: Galaxy Watch, Using the bezel](https://www.telus.com/support/mobile-device/galaxy-watch/4.0.0.0/using-the-bezel)
- **Pebble button roles:** the left button is Back. On the right, Up and Down scroll and the middle button is Select. — [Pebble legacy help (Rebble mirror)](https://pebble-help-legacy.rebble.io/help.getpebble.com/customer/en/portal/articles/1737210-pebble-walkthrough-old-firmware-.html)
- **Pebble pairing:** the first button the user presses is a meaningful one. The phone app says to tap "Pair" and then "press the Up button (the top button on the right-hand side)" on the watch to confirm. The instruction names the button by its position on the case. — [Pebble Android Getting Started (Rebble mirror)](https://pebble-help-legacy.rebble.io/help.getpebble.com/customer/portal/articles/1428366-android---getting-started.html)
- **Pebble power-on:** older firmware said to hold any button 6–10 s. A later doc says to hold Back 3–5 s while charging. Neither source is current official material. — [Pebble legacy help](https://pebble-help-legacy.rebble.io/help.getpebble.com/customer/en/portal/articles/1737210-pebble-walkthrough-old-firmware-.html); [Rebble iOS setup](https://help.rebble.io/setup-ios/)
- **Pebble input model:** button clicks are the primary input, and all Pebble watches share the same button set. — [Rebble developer guide: Buttons](https://developer.rebble.io/developer.pebble.com/guides/events-and-services/buttons/index.html)
- **Apple Watch:** the side button sits below the Digital Crown. Pressing the crown acts as Home, and double-pressing opens the last app. Wrist and crown orientation is chosen during initial setup. This comes from third-party guides; I found no Apple text for the first-run crown tutorial itself. — [SwitchingToMac](https://www.switchingtomac.com/how-to-use-the-apple-watch-digital-crown/); [michael.team setup guide](https://michael.team/applewatchsetup/); [iGeeksBlog left-handed setup](https://www.igeeksblog.com/how-to-setup-apple-watch-for-left-handed-use/)
- **Apple HIG (Digital Crown):**
  - By default the system provides "linear haptic detents — or taps — as people turn the Digital Crown a specific distance". Table views add a detent as each new row scrolls into view.
  - The HIG says to "Provide visual feedback in response to Digital Crown interactions."
  - If the default detents don't match your animation, turn them off.
  - Since watchOS 10 the crown is the primary navigation input, and crown interactions should be backed up with touch-screen equivalents.
  - Source: [Apple HIG: Digital Crown](https://developer.apple.com/design/human-interface-guidelines/digital-crown) (content as surfaced via [search of the .md version](https://developer.apple.com/design/human-interface-guidelines/digital-crown.md))
- **Wear OS rotary:**
  - Input can come from a rotating side button, a physical bezel or a touch bezel, and rotary should be supported for all essential interactions.
  - Users expect scrolling, and apps should give visual feedback as content scrolls: a scroll indicator for vertical scrolling or a page indicator for horizontal paging.
  - `ScalingLazyColumn`, `TransformingLazyColumn` and `Picker` handle rotary by default inside `ScreenScaffold`, and snapping is available via `snapFlingBehavior`.
  - Custom rotary handlers require the component to be focusable. Raw scroll pixels are "likely too sensitive" and should be scaled.
  - Source: [Android Developers: Rotary input with Compose](https://developer.android.com/training/wearables/ui/rotary-input)
- **Wear OS Views:** scroll containers handle rotary only if they have focus, and since API 28 views don't get focus automatically. A "rotary does nothing" bug is therefore a focus bug. — [Android Developers: Rotary input (localized)](https://developer.android.com/training/wearables/ui/rotary-input?hl=ja)

### Inferences
- The shared pattern is to **teach one control with one real consequential action**: pair (Pebble), choose a language (Nest), wake the watch (Samsung). For the Dial, each "practice" step should change something visible, such as turning the ring to actually move a life total in a sandbox, not just show "Good!".
- Name controls by **physical position and verb** ("the top button on the right-hand side"). For the Dial: "TURN the ring" and "PRESS the screen down"; "PRESS" vs "TAP" needs explicit disambiguation because both happen on the screen surface.
- Apple's and Google's emphasis on "visual feedback on every rotary event" supports our animated ring and tick marks reacting live during the TURN lesson.

### Gaps
- I found no primary-source description (Apple video or HIG) of an Apple Watch first-run crown tutorial. Setup appears to teach the crown implicitly, for example by scrolling the passcode or settings screens, but that is unverified.
- No primary source found for the Gear S2's original first-boot bezel tutorial animation or its timings.

## 2. Round-screen UI guidance (safe areas, radial layouts, pointing near the bezel)

### Takeaway
Use percentage-based outer margins: about 5.2% minimum per SAP's Wear OS system, while Google only says "use percentages". Design for the smallest round size first. Because the M5 Dial's ring is the physical edge of the screen, anything pointing at the ring can sit right at the circular edge, but text and targets should stay inside the inscribed safe square.

### Cited Findings
- Google: "Define outer margins as percentages rather than absolute values, so that margins can scale proportionally on round screens and avoid clipping any UI elements." It also says to design small first and that element heights can change non-linearly with font scaling and bold text. — [Wear OS: Screen sizes](https://developer.android.com/design/ui/wear/guides/foundations/screen-sizes)
- Size classes: 192 dp is the smallest round size to design for. The suggested breakpoint is 225 dp, with 192–224 dp as "small round" and 225–240+ dp as "large round". A newer revision lists 204–216 dp. — [Wear OS: Screen sizes](https://developer.android.com/design/ui/wear/guides/foundations/screen-sizes); [Thai-locale M2.5 version](https://developer.android.google.cn/design/ui/wear/guides/m2-5/foundations/screen-sizes?hl=th)
- Google quality tiers: for scrolling views, use percentages for all top, bottom and side margins to avoid clipping. — [Wear OS: Design quality tiers](https://developer.android.com/design/ui/wear/guides/foundations/quality-tiers)
- SAP Fiori for Wear OS: minimum outer margins are 2.5% (rectangular) and 5.2% (round) of the total device size. This is a third-party design system, and the source formatting is ambiguous about which value applies to which shape. — [SAP Fiori for Wear OS: Layout](https://www.sap.com/design-system/fiori-design-android/sap-fiori-for-wear-os/foundation/wear-os-layout)
- Surface Dial: the press-and-hold menu is radial, with room for **seven items**. With eight or more, the user has to rotate into an overflow, which hurts discoverability. Labels must fit inside the central circle of the wheel menu. — [Microsoft Learn: Surface Dial interactions](https://learn.microsoft.com/en-us/windows/apps/design/input/windows-wheel-interactions)
- Surface Dial on-screen: when the Dial is placed on a Surface Studio, the menu wraps around the outside of the device. Apps should give visual feedback that the device was detected and move UI out of the way of the device and the user's hand. This is the closest analogue to pointing at a physical control from the screen. — [Microsoft Learn: Surface Dial interactions](https://learn.microsoft.com/en-us/windows/apps/design/input/windows-wheel-interactions)

### Inferences
- **Converting to our canvas (my math):** 5.2% of 120 px is about 6 px of edge margin. The inscribed square of a 120 px circle is about 85 px per side (120/sqrt(2)), so text blocks wider than ~85 px clip in the corners. Put lesson text in a central band, roughly y 40–80.
- **Pointing at the ring:** the ring surrounds the whole screen, so a ring indicator works best as an **arc or ticks hugging the circular edge** (radius about 54–58 px of 60), with chevrons running in the turn direction. This is the same "wrap around the device" idea as the Surface Dial on-screen menu.
- **Pointing at PRESS:** the press button sits under the screen, so the screen itself is the button. Good cues are a whole-screen "sink" animation, such as a shrinking concentric ring or the content scaling down 1–2 px, plus a finger pushing from the center.
- **Pointing at TAP:** use a small finger contact and a ripple on a specific target. That separates TAP visually from PRESS, which uses the whole screen.
- For spotlight lessons on real screens, dim everything outside a circular spotlight. On a round screen a circular mask reads naturally. Keep the target out of the outer ~6 px band.

### Gaps
- Samsung Tizen wearable UX guidelines for the bezel (the circular "focus" indicator around the edge and the "bezel arc" scroll indicators) were not reached in this pass, so I have no primary citation. The Tizen docs on developer.samsung.com would be the source.
- Google does not publish a single official margin percentage. The 5.2% figure is SAP's.

## 3. Rotary knob UX and hardware-intro games (iDrive/Mazda, Nest, Surface Dial, Playdate crank, Nintendo/Sony)

### Takeaway
The clearest transferable pattern is Playdate's: a **system-standard, corner-anchored, looping "Use the Crank" plus rotating-crank animation**, shown only when the control is needed and not yet in use, and dismissed by simply stopping drawing once the user acts. Nest and the knob-based car systems rely on a strict "turn to highlight, press to choose" grammar. Nintendo and Sony teach new hardware with short videos of real people or with a game designed entirely around the controller.

### Cited Findings
- **Playdate `playdate.ui.crankIndicator`:**
  - It draws "a standard indicator at the lower right corner of the screen that directs the player to use the crank". The lower right is next to where the physical crank is.
  - It cycles between a "Use the Crank" message and a rotating crank animation.
  - Usage: call `:draw([xOffset, yOffset])` every frame, after `sprite.update()`. To hide it, "simply stop calling `:draw()`".
  - `resetAnimation()` restarts the sequence, `.clockwise` (default true) sets the animation direction, and `getBounds()` returns the indicator's rect.
  - The docs suggest you may only want to show it if `playdate.isCrankDocked()` is true.
  - Source: [Inside Playdate SDK](https://sdk.play.date/inside-playdate/)
- **Playdate crank state and API:**
  - `crankDocked()` and `crankUndocked()` callbacks fire on state changes.
  - `getCrankTicks(ticksPerRevolution)` returns +1 or -1 each time the crank crosses a fixed absolute boundary. For example, 6 ticks per revolution means one tick every 60°.
  - `getCrankChange()` returns change and acceleratedChange, and clockwise rotation is positive.
  - Source: [Inside Playdate SDK](https://sdk.play.date/inside-playdate/)
- **Panic's "Designing for Playdate":**
  - Players may not realize a game uses the crank, and the indicator is the standardized nudge.
  - With the crank in use, put the one main button on B, not A, so the right hand cranks and the left thumb presses. Pressing A while cranking can be an uncomfortable reach.
  - Provide d-pad alternatives to the crank, and let one- or two-action games accept several inputs. Their example maps jump to A, B, up and a crank turn.
  - Source: [Designing for Playdate](https://help.play.date/developer/designing-for-playdate/)
- **Nest thermostat:**
  - The one-sentence control grammar is "Turn your thermostat like a dial to highlight different options, and press it like a button to choose one."
  - The first prompt is language, so the user learns turn and press on a low-stakes choice.
  - Pressing opens the Quick View menu.
  - Source: [Google Nest Help: Set up your Nest thermostat](https://support.google.com/googlenest/answer/9266423?hl=en); [Beginner's guide to the Nest thermostat](https://support.google.com/googlenest/answer/9248184?hl=en-GB)
- **Mazda Commander:**
  - Mazda chose a BMW-style knob over a touchscreen. Testing showed drivers drifted out of lane when reaching for a touchscreen.
  - Engineers were blindfolded during development to test reachability, and the armrest was raised for fine finger control.
  - The 2013 HMI describes a commander switch "operable without looking at".
  - Sources: [WardsAuto](https://wardsauto.com/interiors/why-mazda-blindfolding-its-engineers-and-designers); [Mazda technical paper 2013](https://www.mazda.com/contentassets/9530a0c27d224347b74fd2d1b04b781b/files/2013_no007.pdf)
- **Mazda's reversal:** the 2027 CX-5 replaces the commander with a touchscreen. — [Motor1](https://www.motor1.com/news/765492/mazda-defends-button-less-interior/)
- **Rotary vs touch study:** an SAE 2017 paper compared rotary controllers with touchscreens using glance metrics (AttenD). I could read only the abstract, not the findings. — [SAE 2017-01-1386](https://saemobilus.sae.org/papers/still-look-up-remote-rotary-controller-vs-touchscreen-2017-01-1386)
- **Surface Dial grammar:**
  - Press-and-hold has exactly one function, opening the menu. While the menu is open it captures rotate and click.
  - Clicks must be reversible, and binary toggles such as mute are good click actions.
  - Microsoft recommends a single custom tool per app context.
  - Direction convention: clockwise means right, down and "in"; counter-clockwise means left, up and "out".
  - Source: [Microsoft Learn: Surface Dial interactions](https://learn.microsoft.com/en-us/windows/apps/design/input/windows-wheel-interactions)
- **1-2-Switch:**
  - Each minigame opens with a short video of real people performing the action. Feedback during play is mostly audio and HD rumble.
  - Reviewers praised the videos for explaining each concept well.
  - One reviewer noted the grip shown in the video wasn't enforced, because other motions also worked.
  - Sources: [Wikipedia: 1-2-Switch](https://en.wikipedia.org/wiki/1-2-Switch); [Nintendo Life review](https://nintendolife.com/reviews/nintendo-switch/1-2-switch); [GameLuster review](https://gameluster.com/1-2-switch-review/)
- **Wii Sports:** reviewers credit its learnability to a 1:1 mapping ("you swung your arm and the action was replicated by your avatar"), not to tutorial text. — [Destructoid](https://destructoid.com/1-2-switch-is-not-the-next-wii-sports)
- **Astro's Playroom:**
  - The game literally presents itself as a tutorial for DualSense features (adaptive triggers, haptics, microphone).
  - It was co-developed with the DualSense hardware team for nearly two years.
  - Sources: [VGC](https://www.videogameschronicle.com/news/astros-playroom-designer-says-bundled-ps5-game-helped-iterate-dualsense-for-nearly-two-years); [GameSpot review](https://gamespot.com/reviews/astros-playroom-review-ps5/1900-6417605/); [GameRevolution](https://www.gamerevolution.com/features/661631-astros-playroom-sony-ps5-dualsense-solitaire-mega-drive)

### Inferences
- **Playdate-style indicator for the Dial:** use a small looping glyph, for example a ring arc with an arrow alternating with the word "TURN". Draw it only while that input is expected and not yet performed, and stop drawing on the first valid event. Anchor it to the part of the screen nearest the physical control. On the Dial, that means the outer edge for TURN and the center for PRESS and TAP.
- **Two-verb grammar:** like Nest, teach TURN as "highlight or adjust" and PRESS as "choose" first, and introduce HOLD later as a special action. Like the Surface Dial's single-purpose hold, give HOLD one consistent meaning across the app, such as a menu or reset. That makes it much easier to teach.
- **Forgiving acceptance:** accept any clear attempt, the way 1-2-Switch accepted motions other than the one demonstrated. For TURN, accept either direction in the lesson unless direction matters, and say which direction increases life.
- **Direction convention:** clockwise means increase or forward, matching Surface Dial (right/down/in) and Playdate (clockwise is positive).

### Gaps
- No primary-source documentation found for BMW iDrive onboarding or its focus-highlight style. The general convention is a highlighted, outlined tile that moves with each detent, but I have no citation for it.
- Nintendo Labo onboarding wasn't researched (no sources retrieved). Labo is known for animated, step-by-step build instructions, but I have no citation.
- Most Playdate games' own "use the crank" alerts beyond the system indicator were not surveyed.

## 4. Showing where the physical control is, and how long users get to practice

### Takeaway
Primary sources show the cue appearing **next to the physical control** (Playdate puts it in the lower right, beside the crank; the Surface Dial menu wraps around the device) and **looping until the user acts**, rather than running on a fixed timer. Practice is gated on doing the action, sometimes repeated in a short multi-step sequence (Samsung's bezel walkthrough), not on time.

### Cited Findings
- The Playdate crank indicator is anchored at the lower-right corner, on the crank side. It loops (message, then rotating crank) for as long as the game keeps drawing it, and there is no built-in timeout. — [Inside Playdate SDK](https://sdk.play.date/inside-playdate/)
- The Surface Dial on-screen menu is centered on the device's contact point and wraps around the device. Apps should acknowledge visually that the device was detected. — [Microsoft Learn](https://learn.microsoft.com/en-us/windows/apps/design/input/windows-wheel-interactions)
- Pebble's text cue names the button by location: "the top button on the right-hand side". — [Pebble Getting Started (Rebble mirror)](https://pebble-help-legacy.rebble.io/help.getpebble.com/customer/portal/articles/1428366-android---getting-started.html)
- Samsung's bezel walkthrough is eight action-gated steps, each a bezel action in a real screen. — [TELUS](https://www.telus.com/support/mobile-device/galaxy-watch/4.0.0.0/using-the-bezel)
- 1-2-Switch shows a demo video first, then lets players act. — [Wikipedia](https://en.wikipedia.org/wiki/1-2-Switch)

### Inferences
Suggested sequence for each Dial input lesson (my synthesis):
1. **Demo:** show the finger animation once, about 1.5–2 s per loop.
2. **Prompt:** loop the cue until the user acts. Use no hard timeout, but re-emphasize the cue (a pulse or larger animation) after about 5–8 s idle.
3. **Act:** react live to every partial input, such as each detent tick.
4. **Confirm:** show a short success beat of about 0.5–1 s, then advance.

**Repetitions:** require a few repetitions for TURN (for example 3–5 detents, or a target value) so the user feels the detents. A single success is enough for PRESS and TAP.

**Skipping:** always allow skipping. A long hold could do this, but only after HOLD has been taught. Otherwise put a skip on an input the user already knows.

### Gaps
- No primary source gives measured "time to let users practice" or idle-re-prompt timings for any of these products. The numbers above are design judgment, not sourced.

## 5. Feedback for physical input (per-detent confirmation, hold progress, hold durations)

### Takeaway
Give one visual tick per detent, and make the system's "one event per step" granularity match the physical detents. Microsoft and Apple both say to drop haptics for fine or continuous rotation. A long-press threshold is usually about 500 ms, while deliberate hold-to-confirm actions with a visible fill typically last about 1–2 s.

### Cited Findings
- **Surface Dial defaults:** a rotation event fires only every 10°, and each event triggers a haptic pulse. Microsoft recommends disabling haptics when the resolution is below 5°, and for continuous or high-sensitivity tools, because it gets uncomfortable. — [Microsoft Learn](https://learn.microsoft.com/en-us/windows/apps/design/input/windows-wheel-interactions)
- **Apple:** the default linear haptic detents fire after a set rotation distance, and lists fire one per row. Turn the detents off if they don't match the animation, and always give visual feedback for crown input. — [Apple HIG: Digital Crown](https://developer.apple.com/design/human-interface-guidelines/digital-crown.md)
- **Playdate:** `getCrankTicks(n)` is the API for turning continuous rotation into discrete steps, with ticks at fixed absolute positions. — [Inside Playdate SDK](https://sdk.play.date/inside-playdate/)
- **Long-press threshold:** Flutter's `kLongPressTimeout` is 500 ms. — [Flutter API](https://api.flutter.dev/flutter/gestures/kLongPressTimeout-constant.html)
- **Android accessibility:** press-and-hold durations may not exceed 10,000 ms. — [AOSP commit](https://android.googlesource.com/platform/frameworks/base/+/ef02aa431fea%5E%21)
- **Hold-to-confirm in practice:**
  - Motion's component defaults to a 2 s hold. — [Motion: Hold to confirm](https://motion.dev/ui/components/hold-to-confirm)
  - HeroUI's "quick hold" uses 1000 ms with a left-to-right progress fill. — [HeroUI Pro: Progress button](https://heroui.pro/docs/native/components/progress-button)
  - A UX essay cites 1–5 s as typical and argues hold-to-confirm beats confirmation dialogs. — [DEV Community](https://dev.to/tomj/why-holding-buttons-is-superior-to-confirmation-dialogs-in-ux-design-1fic)
- **Rumble and audio as feedback:** 1-2-Switch uses HD rumble and audio as the main feedback during play, with little on-screen UI. — [Wikipedia](https://en.wikipedia.org/wiki/1-2-Switch)

### Inferences
- **Per-detent feedback on the Dial:** the Dial has no haptic motor, but the encoder's mechanical detents already provide the tactile click. Pair every detent with a visual step (tick, number change or 1-frame flash) and optionally a short buzzer click, so the 1:1 mapping is obvious. Don't animate more than one change per detent.
- **HOLD feedback:**
  - Separate the 500 ms "this is a hold, not a press" threshold from the action threshold.
  - Start a radial fill around the circular edge once the hold is detected. On a round screen that is the natural progress shape, and it reuses the ring-edge visual language.
  - Complete the fill at about 1–1.5 s total for normal holds, and about 2 s for destructive ones such as a game reset.
  - If the user releases early, drain the fill back down rather than snapping it to zero, so they see they let go too soon.
- **TAP vs PRESS:**
  - Give TAP a localized ripple at the touch point.
  - Give PRESS a whole-screen depress effect.
  - If HOLD is a press-and-hold of the physical button, show the edge fill over the whole screen, consistent with PRESS.

### Gaps
- Official Android `ViewConfiguration` long-press timeout values and Apple's `UILongPressGestureRecognizer` default (commonly cited as 0.5 s) were not verified in this pass.
- I found no empirical study giving optimal hold-to-confirm duration or fill easing.
- Wear OS official haptic guidance for rotary wasn't found. One third-party Flutter plugin uses an accumulation threshold of 30.0 before a `selectionClick`, which is not Google guidance. — [wear_os_scrollbar](https://pub.dev/documentation/wear_os_scrollbar/0.2.0/)
