# Stellar Blade (Shift Up, 2024 / PC 2025) — combat design notes

Reader's guide to the tags used below:

- **[DEV]** — statement by Shift Up staff (interview, talk, official PlayStation page).
- **[ANALYST]** — interpretation by a reviewer, previewer or independent developer-critic.
- **(snippet)** — the claim comes from a search-result summary of that page; the page itself could not be opened (403 / truncated). Treat as lower confidence and re-check before quoting.
- Everything is paraphrased; wording is mine unless in quotation marks.

Name variants: Kim Hyung-tae = Hyung-Tae Kim (director, Shift Up CEO). Lee Dong-gi = Dong-Gi Lee = "Dong-ki Lee" (technical director / CTO). "Elder Native" in the Inven Global article = Elder Naytiba (final boss). The official PlayStation guide calls the perfect parry a "Perfect Block".

---

## 1. What did Kim Hyung-tae and other Shift Up staff say about combat goals?

### Takeaway
The stated goal is a hybrid: hack-and-slash spectacle on top of a Souls-like core where the player must "read combat" — watch the enemy and answer — rather than attack one-sidedly; offence is meant to open up later as the player's answers (perfect parry, perfect dodge) become reliable. Bosses are named as the most important content, and the team deliberately stopped short of Sekiro-level punishment, adding Story Mode and Action Assist after playtests showed non-Souls players bounced off.

### Cited Findings
- [DEV] Kim wanted to combine the strengths of high-difficulty Souls-likes and hack-and-slash games. He explicitly did not want fights where the player just pours attacks and combos onto the enemy; the game should require "reading combat" (戦闘を読む) — observing enemy movement and responding. Once players adapt, later play lets them interrupt enemy attacks and counter. — [4Gamer interview, Apr 2024 (Japanese)](https://www.4gamer.net/games/594/G059407/20240422048/); same framing in [Game*Spark interview, 24 Apr 2024 (Japanese)](https://www.gamespark.jp/article/2024/04/24/140730.html)
- [DEV] Same idea in the official interview: the team designed the action for everyone to enjoy, but not as a game of aggressive attacking and combos; players should watch enemy movements closely and understand the flow of the fight so they can respond appropriately. (Speaker not labelled in the article; interviewees are Kim and Lee.) — [PlayStation.Blog interview, 8 Apr 2024](https://blog.playstation.com/?p=390767)
- [DEV] Kim/Lee: the aim was combat that is flashier yet tense. NieR: Automata inspired the game, but the combat is deliberately different from NieR's. — [Game Informer cover feature, 26 Mar 2024](https://gameinformer.com/2024/03/26/stellar-blade-feature-angel-from-heaven)
- [DEV] Kim on the core reward: succeeding at consecutive parries lets you deal a huge blow to the enemy (the Balance mechanic); assassination and ranged attacks are situational alternatives. — [Game Informer](https://gameinformer.com/2024/03/26/stellar-blade-feature-angel-from-heaven)
- [DEV] Kim calls bosses the most important content in the game; beating them requires pattern recognition and proactive effort from the player. The team is not trying to make an overly punishing game of the Sekiro-inspired kind. A story-focused mode exists and is still meant to keep battles fun. — [Game Informer](https://gameinformer.com/2024/03/26/stellar-blade-feature-angel-from-heaven)
- [DEV] (snippet) Kim named NieR: Automata, Bayonetta, Sekiro: Shadows Die Twice and Star Wars Jedi: Fallen Order as combat influences; early play is mostly combos, later play adds answers to enemy attacks such as perfect parry and perfect evasion. — [Game8 summary of Kim interview](https://game8.co/articles/latest/stellar-blades-combat-blends-sekiro-jedi-fallen-order-and-bayonetta)
- [DEV] Kim's advice to new players: get used to Just Parry and Just Dodge timing first, because a Just Parry is not only damage prevention — it leads into follow-up attacks and skills. Gear and Exospine then let the player push the style toward speed, aggression or caution. — [4Gamer](https://www.4gamer.net/games/594/G059407/20240422048/); [PlayStation.Blog](https://blog.playstation.com/?p=390767)
- [DEV] Kim: difficulty is set to be challenging to a reasonable extent, and can be changed during play. Action Assist shows the timing for parry/dodge through UI and slows the action at key moments, e.g. while learning a boss's pattern. — [PlayStation.Blog](https://blog.playstation.com/?p=390767)
- [DEV] Lee Dong-gi (CTO), talk "Polishing Time", Console Game Developers Conference, Seoul, 9 Nov 2026: in the October 2022 playtest Souls-like fans were satisfied but general action-RPG players found the game excessively hard. The response was Story Mode (more than stat reductions), Action Assist that visually prompts timing, difficulty switching at any time, and removing the death penalty entirely. — [Inven Global report on the talk](https://www.invenglobal.com/articles/28384/shift-ups-polishing-records-how-a-485-boss-fight-reached-86)
- [DEV] Lee's process principles from the same talk: find the root cause rather than patching the symptom players report; player feedback shows where people get stuck, but the team decides the fix; designers get desensitised to their own game, so trust test data over gut feeling about difficulty; test early, because late findings force band-aid fixes. — [Inven Global](https://www.invenglobal.com/articles/28384/shift-ups-polishing-records-how-a-485-boss-fight-reached-86)
- [DEV] (snippet) Hyung Min Lee (reported as system design lead): the whole studio held a contest to see who could beat the Abaddon boss first; "From that moment, all of us understood how to design the combat". — [GamesRadar](https://www.gamesradar.com/games/action-rpg/the-stellar-blade-dev-team-had-a-competition-to-see-who-could-beat-a-boss-first-from-that-moment-all-of-us-understood-how-to-design-the-combat); retold with the same attribution in [Mein-MMO](https://mein-mmo.de/en/stellar-blade-macht-den-kampf-gut-durch-speedrun,1119601)
- [DEV] Kim: frame rate is one of the most important factors for an action game (60 fps Performance mode is the intended way to play combat). — [PlayStation.Blog](https://blog.playstation.com/?p=390767)

### Inferences
- The design order is "answers first, combos second": the tutorial advice, the Balance reward and the "reading combat" goal all put defensive timing at the root, with combos and skills as what a correct answer buys. That is the Sekiro half; the hack-and-slash half arrives through progression (skills, gear) rather than from the start.
- The Abaddon contest suggests the team tuned the system against one boss duel used as the yardstick, then generalised — a single well-understood boss as the reference fight for the whole combat system.
- Accessibility was added as separate layers (timing prompt, slow-down, no death penalty) rather than by loosening the core rules; the core stayed "read and answer".

### Gaps
- No God of War citation by a developer was found; that comparison comes only from reviewers (e.g. The Loadout).
- Push Square's Feb 2024 interview with Kim and Lee (question on what makes the combat unique) and the GamerBraves interview returned HTTP 403; their answers are not included.
- No NDC / G-Star talk or Unreal Engine developer spotlight specifically on Stellar Blade's combat was found. The only conference material found is Lee's 2026 "Polishing Time" talk, via Inven Global's report.
- Korean-language interviews (Inven, This Is Game) were located but not read in full; they appeared to focus on business and launch topics rather than combat design.

---

## 2. How do the systems interlock, what decision does each create, and what is the reward loop?

### Takeaway
Every defensive success pays into offence through a different channel: perfect parries remove the enemy's Balance and unlock Retribution; perfect dodges and the special-attack answers keep the player close and feed Burst; attacking and parrying feed Beta, which buys guard-breaking and interrupting skills. Sources disagree in detail about which action fills which meter, so treat the exact routing as unverified.

### Cited Findings
- [DEV, official] Block is held; timing it to the moment a blow lands turns it into a Perfect Block, described as much riskier but able to cancel all damage and knock the enemy off balance. Repeated deflections put the enemy in a staggered state. — [PlayStation official combat guide](https://www.playstation.com/en-us/editorial/stellar-blade-beginners-guide-to-combat)
- [DEV, official] When a staggered enemy is open, holding Triangle performs Retribution, a heavy attack that often kills outright. Against shielded enemies the advice is to turn their own attacks against them with Perfect Blocks and then use Retribution. — [PlayStation official combat guide](https://www.playstation.com/en-us/editorial/stellar-blade-beginners-guide-to-combat)
- [DEV, official] Dodge at the last moment becomes a Perfect Dodge: Eve passes through the attack, takes no damage and stays close enough to counter. An ordinary dodge can leave you out of striking range — the stated cost of dodging early. — [PlayStation official combat guide](https://www.playstation.com/en-us/editorial/stellar-blade-beginners-guide-to-combat)
- [DEV, official] Fatal Attacks (big area attacks, grabs) cannot be blocked; they must be dodged or answered with Blink — stick toward the enemy plus dodge as the attack lands — which teleports Eve behind the enemy and sets up a counter. Blink works only against these attacks. — [PlayStation official combat guide](https://www.playstation.com/en-us/editorial/stellar-blade-beginners-guide-to-combat)
- [DEV, official] Beta energy builds during combat and is spent on Beta Skills (hold block + face button), each with its own cost; examples given are unblockable thrusts and wide crowd-control slashes. — [PlayStation official combat guide](https://www.playstation.com/en-us/editorial/stellar-blade-beginners-guide-to-combat)
- [DEV, official] Combos are built from light and heavy inputs; the starting set is eight combos in two families ("Incursion" and "Onslaught") with different timings. Some include a back-step for defence, others a dash to chase a retreating enemy. — [PlayStation official combat guide](https://www.playstation.com/en-us/editorial/stellar-blade-beginners-guide-to-combat)
- [ANALYST] Each perfect parry removes one point from the opponent; when all points are gone the enemy is staggered. Sometimes several perfect parries must be chained in quick succession. (snippet) — [Push Square preview](https://pushsquare.com/features/preview-stellar-blade-is-the-ps5-exclusive-enthusiasts-have-been-praying-for)
- [ANALYST] (snippet) Burst energy builds when the player counters with a Perfect Dodge, Blink or Repulse; Burst skills are bought at camp kiosks. — [Beebom write-up of the official combat reveal](https://beebom.com/stellar-blade-new-combat-moves-playstation-store-spotted)
- [ANALYST] Rhys Wood, TechRadar: Beta and Burst have separate gauges that fill from attacking, perfect parries and perfect dodges, so good defence feeds offence. Mastery is framed as learning enemy movesets and choosing the right combo for the situation — short strings for small enemies, longer strings for breaking shields or crowds. — [TechRadar review, 24 Apr 2024](https://www.techradar.com/gaming/stellar-blade-review)
- [ANALYST] Meter routing is reported inconsistently: (snippet) one review says Beta builds from landing hits and powers shield-breaking skills, Burst from perfect dodges and Blinks — [Stevivor review](https://stevivor.com/reviews/stellar-blade-review/); TechRadar says both gauges fill from all three actions — [TechRadar](https://www.techradar.com/gaming/stellar-blade-review).
- [ANALYST] Kyle Hilliard, Game Informer (from developer demo, not hands-on): every encounter begins with a choice between offence and defence; enemies do not wait; a successful counter leaves the enemy groggy and opens a window for combos or Beta Skills. Success depends on moment-to-moment decisions, not on memorising input strings. — [Game Informer](https://gameinformer.com/2024/03/26/stellar-blade-feature-angel-from-heaven)
- [ANALYST] Aaron Down, The Loadout: Perfect Dodge and Perfect Parry are the foundation; answering a big attack correctly opens the window for a sustained flurry. Blink both avoids lethal hits and repositions Eve into the enemy's blind spot. Beta skills can cancel out moves that cannot be dodged. Each system unlocked adds control over the flow of the fight; he describes a boss that never landed a hit thanks to parries, timed Blinks and Beta cancels. — [The Loadout, 25 Apr 2024](https://www.theloadout.com/stellar-blade/combat)
- [ANALYST] The Loadout: combat feels slow and restrictive early and becomes much more aggressive as skills unlock, while keeping its measured core rhythm — it never becomes pure button-mashing. — [The Loadout](https://www.theloadout.com/stellar-blade/combat)
- [ANALYST] (snippet) Gaming Trend: comparable to Sekiro because the emphasis is on defensive manoeuvres (perfect dodge, perfect parry) rather than attacking. — [Gaming Trend review](https://gamingtrend.com/reviews/stellar-blade-review-a-beautiful-masterpiece/)
- [DEV] Lee Dong-gi's talk confirms a further resource link at boss level: staggering a boss drops ammunition, and ammunition is what answers certain instant-death moves (shooting airborne cores within a time limit). — [Inven Global](https://www.invenglobal.com/articles/28384/shift-ups-polishing-records-how-a-485-boss-fight-reached-86)

### Inferences
- Decision map, assembled from the findings above (interpretation, not a single source):
  - Ordinary attack arriving → parry (progress toward Balance break, stay in place, damage risk if late) or dodge (safe exit, but an early dodge loses position; a late one keeps position and pays Burst).
  - Unblockable attack arriving → the parry habit is the wrong answer; the player must recognise the cue and use the directional answer (Blink toward, Repulse away) or plain dodge. Correct answer = free position behind/away plus meter.
  - Window opened → spend it on a combo (which ender: back-step safety, chase, shield damage) or on Beta (burst damage, shield break, interrupt).
  - Balance gone → Retribution, the guaranteed big hit.
- The loop therefore has three time scales: per-attack (answer correctly), per-exchange (cash the window), per-phase (accumulated parries reach Retribution). Sekiro has the first and third; Stellar Blade adds the meter-spending middle layer from character-action games.
- Shield acts as a gate on the player's damage, and the answers to it are the same defence-first tools (perfect parries, Beta shield-breakers), so shields push the player back to the core loop rather than adding a separate mini-game.
- Stagger → ammo → answer to an instant-death move is a second-order loop: doing the core loop well funds the tool for the boss's gimmick. The playtest failure (see section 4) shows what happens when that funding is too thin.

### Gaps
- No developer statement was found explaining why Beta and Burst are split into two meters, or the intended routing of each. Exact sources of each meter should be checked in-game.
- Repulse (purple cue, stick away + dodge) is not described on the official PlayStation page that was readable; its role here rests on the Beebom snippet, Margaris' colour list and Lee's talk naming Blink and Repulse as the answers to special boss attacks.
- Tachy Mode (transformation) was not covered by any readable design-level source.
- Nothing found from developers on combo enders as deliberate design (only the official description that enders differ: back-step vs dash).

---

## 3. How are telegraphs and colour cues designed so the player reads rather than memorises?

### Takeaway
Shift Up's rule was to signal special attacks inside the world (VFX on the weapon or the boss) with no on-screen UI, and the team reworked those cues four to five times because playtesters did not know when to Blink or Repulse; where a cue still failed on an instant-death move, readability overrode the rule and an explicit marker was added. Critics are split: some praise bosses as reactable, one developer-critic calls the colour codes a "Simon Says" lookup inferior to attacks that explain themselves through their shape.

### Cited Findings
- [DEV] Lee Dong-gi: playtesters did not know when to use Blink or Repulse, the answers to special boss attacks. The team kept its no-on-screen-UI principle and instead reworked the VFX four to five times: first a flash on the blade, then an effect above the boss's head, then adjusted timing, then separated exposure time and order for each cue. — [Inven Global report on "Polishing Time"](https://www.invenglobal.com/articles/28384/shift-ups-polishing-records-how-a-485-boss-fight-reached-86)
- [DEV] Lee: the exception was "Raven Beast" (name as given in the article): a tester died 80 times to its instant-death move before asking the facilitator how to beat it. There readability outranked the no-UI rule and a red circle and exclamation mark were added. Stated principle: clear cues should not break immersion, but explicit UI goes in when players cannot progress without it. — [Inven Global](https://www.invenglobal.com/articles/28384/shift-ups-polishing-records-how-a-485-boss-fight-reached-86)
- [DEV] Reading is the stated intent: players should watch enemy movement and understand the flow rather than overpower (see section 1). Action Assist exists as the opt-in layer that does put the timing on screen and slows the moment. — [PlayStation.Blog](https://blog.playstation.com/?p=390767); [4Gamer](https://www.4gamer.net/games/594/G059407/20240422048/)
- [DEV, official] The colour cues are not required for play: important colours can be changed to be easier to tell apart, and the accessibility notes say players need not rely on colour. — [PlayStation official combat guide](https://www.playstation.com/en-us/editorial/stellar-blade-beginners-guide-to-combat)
- [ANALYST] James Margaris (game developer, Substack "On Video Games"), on the demo: enemy special attacks are colour-coded blue, purple and yellow; he prefers attacks that signal through their visual form, because the colour codes feel like a "Simon Says" lookup. — [Margaris, "Stellar Blade Demo: Control Issues Deep Dive"](https://jmargaris.substack.com/p/stellar-blade-demo-control-issues)
- [ANALYST] Mein-MMO, summarising player praise (not a developer statement): bosses have animations the player can actually react to instead of having to memorise the next move. — [Mein-MMO](https://mein-mmo.de/en/stellar-blade-macht-den-kampf-gut-durch-speedrun,1119601)
- [ANALYST] (snippet) Nintendo Life (Complete Edition review): bosses act as occasional hard skill checks that force the player to learn deeper combat mechanics through repeated attempts. — [Nintendo Life](https://www.nintendolife.com/reviews/nintendo-switch-2/stellar-blade-complete-edition)
- [ANALYST] TechRadar: on Normal the perfect-timing window is fairly slim and stronger attacks need exact countering. (snippet) Previews disagree on the window: Push Square found the initial parry window a little loose, another preview found it stricter than expected. — [TechRadar](https://www.techradar.com/gaming/stellar-blade-review); [Push Square preview](https://pushsquare.com/features/preview-stellar-blade-is-the-ps5-exclusive-enthusiasts-have-been-praying-for)

### Inferences
- Two telegraph layers coexist: (a) ordinary attacks read from animation — wind-up, weapon path, string rhythm; (b) special attacks read from a colour/VFX tag that selects which answer is legal. Layer (b) is a classification signal, not a timing signal: the colour says which button, the animation still says when.
- The iteration history (blade flash → overhead effect → retimed → staggered exposure) implies the hard part was not making the cue visible but making it arrive at the right moment and not overlap other cues. For a duel game: budget iterations for cue timing and ordering, and test with players who were not told the rule.
- The Raven Beast exception gives a usable rule: the more lethal and the less recoverable the attack, the more explicit the cue must be, even at the cost of visual purity.
- Margaris' objection marks the design risk: colour tags are learnable in minutes but shift the skill from reading motion to matching a symbol. A duel that wants "read, don't memorise" should keep the tag set tiny and make the tagged attacks also look different in silhouette.

### Gaps
- No readable source gave a developer's account of attack-string design: delays, feints, rhythm changes inside a string. Reviewer comments on rhythm were generic. No frame-level or string-level analysis from a credible analyst was found.
- The exact colour-to-answer mapping (blue = Blink, purple = Repulse, yellow/red = unblockable) is not confirmed by an official page that could be read; it rests on Margaris' colour list plus guide-level sources not cited here.
- Kotaku's demo preview and combat-tips article, GamesRadar's hands-on (replaying the demo boss 20+ times) and the Push Square review all failed to load (403 / truncated); they likely contain reviewer analysis of cues and rhythm.

---

## 4. Boss design and character: escalation, spacing, pressure/respite, staged climaxes

### Takeaway
Developers state that bosses are the game's most important content and that the system was calibrated on one boss (Abaddon); the best-documented boss lesson is from the final boss, whose low playtest score came not from weak mechanics but from an unfair resource bottleneck around its instant-death move. No credible phase-by-phase design analysis of individual bosses was found — this question is largely a gap.

### Cited Findings
- [DEV] Kim: bosses are the most important content; they demand pattern recognition and proactive effort. — [Game Informer](https://gameinformer.com/2024/03/26/stellar-blade-feature-angel-from-heaven)
- [DEV] (snippet) Hyung Min Lee: an office-wide race to beat Abaddon first was the moment the team understood how to design the combat system. — [GamesRadar](https://www.gamesradar.com/games/action-rpg/the-stellar-blade-dev-team-had-a-competition-to-see-who-could-beat-a-boss-first-from-that-moment-all-of-us-understood-how-to-design-the-combat). [ANALYST] Mein-MMO's reading: the contest let developers feel the fight as ordinary players would, outside a normal test setup. — [Mein-MMO](https://mein-mmo.de/en/stellar-blade-macht-den-kampf-gut-durch-speedrun,1119601)
- [DEV] Lee Dong-gi: the final boss (Elder Naytiba) scored 4.85 for player satisfaction in the May 2023 test and 8.6 in October 2023, above the internal threshold of 8.0; overall combat averaged 8.25. — [Inven Global](https://www.invenglobal.com/articles/28384/shift-ups-polishing-records-how-a-485-boss-fight-reached-86)
- [DEV] Lee: the mechanics of that fight were not unfun; the flaw was ammunition. The instant-death move is answered by shooting airborne cores within a time limit, roughly 10 rounds were needed, staggering the boss returned about 8, and ammunition spent before dying was not restored — so each retry started poorer. Fixes: an ammo supply machine at the rest point before the fight and larger ammo drops on stagger, applied to other bosses with instant-death mechanics too. Stated aim: remove unfair bottlenecks. — [Inven Global](https://www.invenglobal.com/articles/28384/shift-ups-polishing-records-how-a-485-boss-fight-reached-86)
- [DEV] PlayStation.Blog interview: players may need to come back to a boss later; Action Assist slows key moments to help learn a boss's pattern. — [PlayStation.Blog](https://blog.playstation.com/?p=390767)
- [DEV] (snippet) Korean launch coverage: developers acknowledged the demo's Boss Challenge can feel unnatural because the player meets the boss without the gradual build-up; combat is designed to deepen and diversify as the game progresses. — [Daum / launch interview](https://v.daum.net/v/UzPgNo8tVG)
- [ANALYST] The Loadout: bosses are excellent and are where combos, abilities and utilities come together; ordinary Naytiba mainly serve as practice targets. The game asks for isolated one-on-one duels and groups overwhelm quickly. — [The Loadout](https://www.theloadout.com/stellar-blade/combat)
- [ANALYST] TechRadar: bosses need smart skill use and precisely timed evasion; hard but less punishing than Lies of P; boss music (rock and fast electronic tracks) is singled out as matching the fights. — [TechRadar](https://www.techradar.com/gaming/stellar-blade-review)
- [ANALYST] (snippet) Game Rant: bosses are the highlight; there is a difficulty spike in the last couple of boss fights. — [Game Rant review](https://gamerant.com/stellar-blade-review/)
- [ANALYST] (snippet, guide-level) Belial's shield phase requires precisely timed Beta skills to break; Raven and Belial spike on Hard. — [GuruGamer boss list](https://gurugamer.com/pc-console/all-bosses-in-stellar-blade-and-how-to-beat-them-24697)

### Inferences
- A boss gimmick that consumes a resource must be solvable from a cold retry. The final-boss case is a clean rule: if the answer to a lethal move costs X, the fight itself (or the checkpoint) must reliably supply at least X every attempt, otherwise repeated deaths make the fight harder instead of teaching it.
- Satisfaction can be dominated by one bottleneck: 4.85 → 8.6 came from economy and cue fixes without redesigning the moveset. Measure per-boss satisfaction and look for the single blocking moment before touching patterns.
- Instant-death moves with a dedicated answer function as staged climaxes/checks inside the fight (the boss "asks a question" that the ordinary parry loop cannot answer). They are also where readability failures cost most (80 deaths on one move).
- Regular enemies as rehearsal, bosses as exam: reviewers independently describe small enemies as practice and bosses as the place where all systems combine.

### Gaps
- No credible, design-level source was found describing how Abaddon, Gigas, Stalker, Tachy, Raven or Elder Naytiba change behaviour across phases, how they use spacing, or how pressure and respite alternate. Search results were guides and generic review praise. The Inven Global article explicitly does not discuss phases, camera, pacing or pattern variety.
- Nothing citable was found on how Retribution animations, balance-break moments, QTE-style finishers or cinematic cameras are staged at boss climaxes.
- The identity of "Raven Beast" in Lee's talk is not confirmed (Inven Global's wording); it may be a translation of a specific boss name.
- The Abaddon-contest quote is confirmed only through secondary coverage; the GamesRadar article body did not load and the original video was not viewed.

---

## 5. Hit feel: hitstop, camera, sound, slow motion, perfect defence as an event

### Takeaway
Developer statements on feel are about animation priority, frame rate and haptics, not hitstop or camera: Kim says a parry's effect fires on the button press while the visible motion follows slightly later because an instant pose change would not fit the animation style, and haptics were authored with the sound team to hit together with audio. Slow motion and a controller-speaker sound on a perfect parry are reported by reviewers, not explained by developers.

### Cited Findings
- [DEV] Kim: the skill (parry/dodge) activates the moment the button is pressed; the motion is shown afterwards. The team chose not to start the motion instantly because that would not suit the game's animation style. He says the gap cannot be reduced further, that differences may also come from animation chaining or the player's display setup, and that it could be improved if feedback shows a problem. — [4Gamer](https://www.4gamer.net/games/594/G059407/20240422048/); [Automaton summary, 25 Apr 2024](https://automaton-media.com/en/news/stellar-blade-director-explains-games-0-5-second-lag-when-doing-perfect-parries-or-dodging/)
- CONFLICT on the size of that gap: the Japanese originals as read for these notes give about 0.05 seconds — [4Gamer](https://www.4gamer.net/games/594/G059407/20240422048/), [Game*Spark](https://www.gamespark.jp/article/2024/04/24/140730.html) — while English coverage reports about 0.5 seconds — [Automaton](https://automaton-media.com/en/news/stellar-blade-director-explains-games-0-5-second-lag-when-doing-perfect-parries-or-dodging/), [VGC (headline only; page not opened)](https://www.videogameschronicle.com/news/stellar-blade-director-says-half-second-input-lag-when-parrying-and-dodging-is-deliberate). The figure should not be quoted without checking the Japanese text by eye.
- [DEV] (snippet) Kim to GamerBraves: responsiveness and motion quality pulled against each other; the team adjusted motion timing a little and was still improving it. — [GamerBraves interview](https://gamerbraves.com/?p=180276)
- [ANALYST] (snippet) GamesRadar: the day-one patch improved input time for basic attacks and the timing of blocking and parrying, addressing complaints from the review build. — [GamesRadar](https://gamesradar.com/games/action/stellar-blade-keeps-fixing-things-that-bothered-me-when-i-reviewed-it-now-including-input-time-for-basic-attacks-as-well-as-the-timing-of-blocking-and-parrying)
- [DEV] Kim: haptic feedback is built into every part of the game — movement, combat, cutscenes — and was tuned together with the sound and effects teams so vibration lands with music and sound effects. The controller speaker is also used. — [4Gamer](https://www.4gamer.net/games/594/G059407/20240422048/); [Game*Spark](https://www.gamespark.jp/article/2024/04/24/140730.html)
- [DEV] Lee: DualSense features were used to deepen immersion; haptics carry mood in specific scenes. — [PlayStation.Blog](https://blog.playstation.com/?p=390767)
- [DEV] Kim: enemies are the protagonist's closest opponents, so monster design got special effort (3D scans of clay models); their varied moves and the feedback they give are what make fights fun. — [Game*Spark](https://www.gamespark.jp/article/2024/04/24/140730.html)
- [DEV] Kim: frame rate is among the most important factors for an action game. — [PlayStation.Blog](https://blog.playstation.com/?p=390767)
- [ANALYST] (snippet) SI/GLHF review: a perfect parry cancels all damage and slows time slightly so the player can retaliate. — [Sports Illustrated Video Games review](https://videogames.si.com/reviews/stellar-blade-review)
- [ANALYST] (snippet) A successful parry plays a sword sound from the controller speaker by default. — [esports.gg combat overview](https://esports.gg/guides/stellar-blade/stellar-blades-combat-whats-it-like-beta-skill-parry-and-more)
- [ANALYST] (snippet) Hands-on reaction: mastering Blink or the counter after a perfect parry produced a feeling of being able to do anything in the game. — [God is a Geek hands-on](https://www.godisageek.com/2024/03/stellar-blade-ps5-demo-is-as-ott-as-we-hoped-hands-on-impressions)
- [ANALYST] TechRadar: combat is slick and very well animated; boss music is matched to the fights. Game Informer (pre-release): the flashy canned animations look great but do not by themselves show what the player is deciding in the moment. — [TechRadar](https://www.techradar.com/gaming/stellar-blade-review); [Game Informer](https://gameinformer.com/2024/03/26/stellar-blade-feature-angel-from-heaven)

### Inferences
- The important design fact is the split between logic and presentation: the defensive result is decided on the input frame, and the animation is allowed to lag so that poses stay fluid. That keeps the timing test honest while preserving animation quality — but players judge by what they see, so the lag is perceived as input delay (see section 6).
- 0.05 s (three frames at 60 fps) is plausible as an irreducible press-to-pose gap; 0.5 s is not plausible for a parry game that reviewers call tight. The 0.5 figure is probably a transcription or translation error in English coverage — an inference, not a confirmed correction.
- The perfect defence is presented on several channels at once according to reviewers: brief time slow, distinct sound routed to the controller, haptic pulse, then a mechanical payoff (Balance point, meter, counter window). The event is both sensory and economic.

### Gaps
- No developer or serious analyst source was found on hitstop values or philosophy, camera behaviour on parry/Retribution, screen shake, or the slow-motion duration on perfect parry/dodge. Digital Foundry's coverage (performance-focused) was not consulted and no design content from it was found.
- No Game Developer (gamedeveloper.com) article on Stellar Blade's combat feel was found.
- Sound design for combat impacts was not discussed by developers in any readable source; only music direction and haptics/sound synchronisation.

---

## 6. Criticisms: where the combat falls short of Sekiro

### Takeaway
The main criticism is responsiveness: visible motion trails input, buffering is inconsistent and attacks commit the player, so the parry feels less crisp than Sekiro's even though it is arguably more forgiving. Secondary criticisms: dodge is weak relative to parry, colour cues reduce reading to symbol-matching, the Balance meter is shallower than Sekiro's posture, the early game is slow and restrictive, and group fights break the one-on-one design.

### Cited Findings
- [ANALYST] James Margaris (developer): the unresponsive feel has four separate causes — engine-level input lag, animation transitions that trail the actual state change, attacks that fire on button release, and dodge/block inputs deliberately deferred during committed attack frames. The state may already have changed while the picture has not, so it "can feel unresponsive". — [Margaris, Substack](https://jmargaris.substack.com/p/stellar-blade-demo-control-issues)
- [ANALYST] Margaris: input buffering is ad-hoc rather than systemic — attack→attack and dodge→dodge queue, but attack out of dodge or jump after attack can be ignored — which makes players feel inputs were eaten. — [Margaris, Substack](https://jmargaris.substack.com/p/stellar-blade-demo-control-issues)
- [ANALYST] Margaris: the dodge works but is nearly useless in the demo — little invincibility, short travel; parrying is strongly favoured and a mistimed dodge just gets you hit. You cannot dodge during the active part of your own attack. — [Margaris, Substack](https://jmargaris.substack.com/p/stellar-blade-demo-control-issues)
- [ANALYST] Margaris expected something between Sekiro and Granblue Fantasy: Relink and did not get it; he wanted a fighting-game cadence with real defence and combos, and notes this was partly his own mismatched expectation. — [Margaris, Substack](https://jmargaris.substack.com/p/stellar-blade-demo-control-issues)
- [ANALYST] (snippet) GamingBolt comparison: Sekiro's input response is razor-sharp, Stellar Blade has a slight but noticeable lag; because of the looser feel parrying is more forgiving than in Sekiro; Sekiro's posture system is deeper and more nuanced than the Balance meter. — [GamingBolt, Stellar Blade vs Sekiro](https://gamingbolt.com/stellar-blade-vs-sekiro-shadows-die-twice-heres-how-they-are-similar-and-different-to-each-other)
- [DEV response] Kim confirms the visual lag is deliberate (animation style) and says the team would watch feedback; the day-one patch then made basic attack input and block/parry timing more responsive. — [Automaton](https://automaton-media.com/en/news/stellar-blade-director-explains-games-0-5-second-lag-when-doing-perfect-parries-or-dodging/); (snippet) [GamesRadar on the patch](https://gamesradar.com/games/action/stellar-blade-keeps-fixing-things-that-bothered-me-when-i-reviewed-it-now-including-input-time-for-basic-attacks-as-well-as-the-timing-of-blocking-and-parrying)
- [ANALYST] The Loadout: a "mixed bag" — slow and restrictive at the start; long aggro ranges make it hard to isolate one enemy, and groups overwhelm a kit built for duels; grenades and ranged tools do not solve this. — [The Loadout](https://www.theloadout.com/stellar-blade/combat)
- [ANALYST] Margaris: colour-coded specials feel like "Simon Says"; he prefers attacks whose form tells you the answer. — [Margaris, Substack](https://jmargaris.substack.com/p/stellar-blade-demo-control-issues)
- [ANALYST] TechRadar: no control rebinding at launch; (snippet) reviewers also report the parry window as hard to learn at first, eased by a skill/item that widens the window. — [TechRadar](https://www.techradar.com/gaming/stellar-blade-review); [Sports Illustrated Video Games review](https://videogames.si.com/reviews/stellar-blade-review)
- [DEV, self-criticism] Lee: before fixes, special-attack cues were not understood, instant-death moves created unfair retry loops, and the game was too hard for non-Souls players. — [Inven Global](https://www.invenglobal.com/articles/28384/shift-ups-polishing-records-how-a-485-boss-fight-reached-86)

### Inferences
- Lessons for a Sekiro-like duel, drawn from the criticisms:
  - If logic fires on the input frame but the pose lags, add an immediate non-animation confirmation (spark, sound, hitstop) on the same frame; otherwise honest timing still reads as lag.
  - Make buffering one systemic rule (every action can queue every legal follow-up) rather than per-pair exceptions.
  - If parry and dodge coexist, give dodge its own reward and its own necessary cases, or it becomes a trap option. Stellar Blade does this for perfect dodge (position + Burst) and for unblockables, but the plain dodge is judged weak.
  - A count-based balance meter ("N perfect parries → stagger") is easy to read but lacks Sekiro's dynamics (posture recovery tied to health, pressure from attacking). That is the specific sense in which analysts call it shallower.
- The forgiving-but-laggy combination explains split previews: the window is generous, but the visual feedback makes players doubt their timing.

### Gaps
- No measured input-latency or frame-data test from a credible technical outlet (e.g. Digital Foundry) was found; Margaris himself says it is unclear how much is true engine lag versus slow animation transitions.
- Criticism about enemy variety and turn-taking ("wait for the string to end, then punish") was not found in any source that could be read in full; it may exist in the Eurogamer, IGN, PC Gamer or Polygon reviews, which either did not surface or did not load (IGN blocked, PC Gamer body truncated, Push Square and Kotaku 403).
- The GamingBolt comparison is a general-audience feature, not a developer-level analysis; weight accordingly.
