# Sekiro: Shadows Die Twice — combat design principles (why the sword fights feel like duels)

Legend used in every finding:
- **[DEV]** = statement by FromSoftware staff (Miyazaki, Kitao) as reported by the linked outlet. All are via interpreter/translation; treat wording as paraphrase.
- **[OFFICIAL]** = publisher documentation (Activision support page), not an interview.
- **[ANALYST]** = interpretation by a critic or outside designer, not FromSoftware.
- **(snippet)** = I only saw the search-result excerpt, the page itself could not be fetched (paywall/403/truncated). Lower confidence; verify before quoting.

All text below is paraphrase unless explicitly in quotation marks.

## 1. Developer intent: what FromSoftware said the combat is for

### Takeaway
Miyazaki framed the combat around two keywords — intensity (the continuous steel-on-steel clash that holds tension) and dynamism (repositioning by jump and grapple) — with the deathblow as the reward that ends a clash, and resurrection added to protect tempo so that fights could be made deadlier, not easier. Developers spoke about posture by name far less than analysts do; most direct posture explanation comes from official documentation and critics.

### Cited Findings
- [DEV] Miyazaki named two design keywords for the combat system: intensity and dynamism. Intensity comes from katana clashing against katana — a constant clang-clang-clang between player and foe that sustains tension. Dynamism comes from repositioning via jumping and the grapple. — [Game Informer, Aug 2018](https://gameinformer.com/interview/2018/08/21/hidetaka-miyazaki-on-sekiro-shadows-die-twice)
- [DEV] Miyazaki called the violence of swords clashing one of the key aspects of battle, alongside vertical, dynamic movement. — [PlayStation Blog, Jul 2018](https://blog.playstation.com/2018/07/13/interview-miyazaki-on-the-limbs-and-lore-of-sekiro-shadows-die-twice/)
- [DEV] Miyazaki (4Gamer, translated by Siliconera): "kengeki" (sword-clash) combat requires a different playstyle from Dark Souls — you first have to clash blades fiercely with the enemy, and inside that exchange find the opening to strike the body. He hopes players enjoy the process of learning this approach and gradually improving; he attributed demo difficulty to unfamiliarity rather than to the design. — [Siliconera](https://www.siliconera.com/fromsoftware-president-talks-about-how-sekiro-differs-from-dark-souls/)
- [DEV] Deathblow intent: Miyazaki described the shinobi as merging offence and defence, the deathblow as tied to creating a momentary weakness in the opponent, and as "a treat or reward for the player at the end of that struggle." He called it an evolution of earlier ideas, partly from Tenchu; it can also start from stealth. — [Game Informer, Jan 2019](https://gameinformer.com/2019/01/25/hidetaka-miyazaki-on-the-inspirations-behind-sekiro-avoiding-stagnation-and-the)
- [DEV] FromSoftware (unnamed, relayed via Critical Hit) described Shinobi Deathblows as dealing a huge amount of damage all at once. — [PCGamesN](https://www.pcgamesn.com/sekiro-shadows-die-twice/sekiro-shadows-die-twice-posture)
- [DEV] "Anything goes" shinobi philosophy: a ninja, unlike a samurai, may use dishonourable tactics (stealth, blinding, tools, attacks from above). Miyazaki said this opens design options, and that the game is built so players who think and play smart can progress even without top execution skill. — [PlayStation Blog](https://blog.playstation.com/2018/07/13/interview-miyazaki-on-the-limbs-and-lore-of-sekiro-shadows-die-twice/); [Game Informer, Aug 2018](https://gameinformer.com/interview/2018/08/21/hidetaka-miyazaki-on-sekiro-shadows-die-twice)
- [DEV] Miyazaki (4Gamer via Siliconera): the tactic that fits a given enemy/situation is tuned to be even more effective than usual — players are meant to pick the right tool (grapple, stealth, prosthetic) per encounter rather than rely on one approach. — [Siliconera](https://www.siliconera.com/fromsoftware-president-talks-about-how-sekiro-differs-from-dark-souls/)
- [DEV] Verticality: the studio always designed stages with verticality in mind; the grapple removes the one-way ladder/stairs constraint and lets the ninja move freely in 3D, which Miyazaki called a relief for the team. — [PlayStation Blog](https://blog.playstation.com/2018/07/13/interview-miyazaki-on-the-limbs-and-lore-of-sekiro-shadows-die-twice/); [Game Informer, Aug 2018](https://gameinformer.com/interview/2018/08/21/hidetaka-miyazaki-on-sekiro-shadows-die-twice)
- [DEV] Resurrection: the ninja is fragile, so fights are risky; during development the team died so often that it spoiled flow, tension and tempo. Resurrection was introduced to keep the fear of death while fixing the rhythm between encounters. It is explicitly not meant to make the game easier — it lets the designers push combat to where the player can die at any moment, and difficulty is balanced around it. — [PlayStation Blog](https://blog.playstation.com/2018/07/13/interview-miyazaki-on-the-limbs-and-lore-of-sekiro-shadows-die-twice/); [Game Informer, Aug 2018](https://gameinformer.com/interview/2018/08/21/hidetaka-miyazaki-on-sekiro-shadows-die-twice)
- [DEV] Miyazaki (EDGE, relayed by Game Informer): he wants players to feel constantly at death's door; encounters are tuned to produce unease, and resurrection exists so players are not numbed to death by repetition. — [Game Informer, Jul 2018](https://www.gameinformer.com/2018/07/20/sekiro-shadows-die-twice-director-wants-players-to-constantly-feel-near-death)
- [DEV] Kitao: because the protagonist is fixed (no build archetypes to balance for), bosses can be tuned around the shinobi's full toolkit; the aim is that players use their whole arsenal. — [Game Informer, Jan 2019](https://gameinformer.com/2019/01/14/sekiro-shadows-die-twices-new-combat-options-means-bosses-are-a-little-different)

### Inferences
- The stated order of events is clash first, opening second, deathblow as reward. The health bar is not the developer's headline; the exchange is. A duel-like fight should make the exchange itself (not the damage number) the thing the player is reading.
- "Fixed protagonist" is a precondition for duel-quality bosses: every boss move can assume the exact answers the player has.
- Resurrection is a tempo tool that buys the designer permission for lethal attacks. Without some equivalent (fast retry, second chance), lethality costs pacing.

### Gaps
- I found no interview in which Miyazaki explains the posture meter's rules himself (why it is shared, why vitality affects recovery). The Red Bull interview reportedly contains a line about slowing posture recovery by reducing vitality, but the page would not load, so the speaker is unverified — [Red Bull](https://www.redbull.com/us-en/sekiro-shadows-die-twice-interview) (snippet).
- An Entertainment Weekly interview (Mar 2019) reportedly contrasts posture / sustained clashing with Souls-style dodge-and-distance; the only URL returned was a dead mirror, so it is not cited as a finding.
- A GamingBolt summary says lead designer Masaru Yamamura told Game Informer that the team rethought its systems to build deflect/katana combat and that tuning each battle stayed a struggle — [GamingBolt](https://gamingbolt.com/sekiro-shadows-die-twice-dev-talks-about-how-combat-differs-from-dark-souls-and-the-challenges-of-developing-it) (snippet, not read).
- No Famitsu/4Gamer full translation, GDC talk or Noclip documentary on Sekiro combat was found.

## 2. Posture as a shared resource: tension on both sides, aggression rewarded, two routes to a kill

### Takeaway
Posture is one meter with the same rules for both fighters: every landed attack (blocked or not) and every deflect pushes the opponent toward a break, and it drains only when pressure stops. Vitality is not a second, separate win condition — lowering it slows posture recovery, so chip damage is the investment that makes the posture kill reachable.

### Cited Findings
- [OFFICIAL] Landing attacks raises the opponent's posture whether or not they are blocked; unblocked hits also damage vitality. Attacking and deflecting are the two main ways to break posture. Some enemies need several deflections in a row before a counter is possible. — [Activision support: game mechanics](https://support.activision.com/sekiro/articles/sekiro-shadows-die-twice-game-mechanics)
- [OFFICIAL] Posture recovery speed is tied to vitality: the lower the vitality, the slower posture recovers. For enemies with fast recovery, the documented approach is to reduce vitality first, then break posture. — [Activision support](https://support.activision.com/sekiro/articles/sekiro-shadows-die-twice-game-mechanics)
- [OFFICIAL] Deathblow becomes available after a posture break (or on an unaware enemy), is signalled by a red marker on the body, and has a limited window. Tougher enemies need several deathblows, shown as markers over the vitality bar. — [Activision support](https://support.activision.com/sekiro/articles/sekiro-shadows-die-twice-game-mechanics)
- [ANALYST] Bycer: every character, player included, has a posture bar that fills on blocking and drains out of combat pressure; a full bar on an enemy allows a deathblow regardless of remaining health, a full bar on the player means a stun. He estimates enemy posture drain starts slowing around three-quarters health and nearly stops below half (his estimate, not official). Winning by posture break rather than health depletion is the sign of playing as intended. — [Game Developer](https://www.gamedeveloper.com/design/how-i-broke-sekiro-shadows-die-twice)
- [ANALYST] Mozel: passive play lets enemies recover posture, reckless attacking gets punished; the player's own posture is part of the balance, so one must alternate offence and defence. He compares it to martial arts — aggression works only when controlled. — [SUPERJUMP](https://www.superjumpmagazine.com/the-art-and-science-of-sekiros-combat/)
- [ANALYST] Mozel: deflect timing is generous and a mistimed deflect degrades into an ordinary guard instead of a whiff — the failure state of the core verb is soft (posture cost), not hard (damage). — [SUPERJUMP](https://www.superjumpmagazine.com/the-art-and-science-of-sekiros-combat/)
- [ANALYST] Game Informer's hands-on with Lady Butterfly: she takes only minimal vitality damage, so attrition does not work — the player has to keep pressure on her posture, and backing off is the riskier choice. — [Game Informer, Jan 2019](https://gameinformer.com/2019/01/14/sekiro-shadows-die-twices-new-combat-options-means-bosses-are-a-little-different)
- [ANALYST] (snippet) bit-tech: posture replaces the stamina bar, and bosses regain posture quickly, so chip-and-wait does not work. — [bit-tech review](https://bit-tech.net/reviews/sekiro-shadows-die-twice-review/1/)
- [ANALYST, community wiki] (snippet) The vitality-slows-recovery rule also applies to the player, and the player's posture recovers faster while holding guard — the reverse of Souls stamina, which recovers slower behind a shield. — [Fextralife](https://sekiroshadowsdietwice.wiki.fextralife.com/Stats)
- [DEV] (snippet) Miyazaki later said Sekiro's posture system shaped Elden Ring's stance mechanic. — [GamesRadar](https://www.gamesradar.com/how-sekiro-influenced-elden-ring-according-to-hidetaka-miyazaki)

### Inferences
- The meter is a tug-of-war, not a countdown: it moves the right way only while the player stays in the exchange. That is what converts "aggression" from a playstyle into a rule.
- Vitality and posture interact one way: vitality damage is a multiplier on posture progress (slower recovery), and a posture break ignores remaining vitality. So even small clean hits feel meaningful, and the fight can end suddenly from a high health bar — which is what a duel should feel like.
- Guard-recovers-posture means standing your ground is the recovery action. Retreat is not rewarded by the system; holding the line is.
- Soft failure on deflect (falls back to block, costs posture) lets the designer demand many deflects per string without the fight becoming a one-mistake fail test. The posture bar is the accumulated record of sloppy answers.

### Gaps
- No developer statement found on why recovery was tied to vitality, or on the guard-recovery rule; the latter is sourced only to a community wiki snippet.
- Exact thresholds are analyst/community estimates and deliberately left out as secondary.

## 3. Combat as dialogue / rhythm: how the enemy answers the player and how the player knows whose turn it is

### Takeaway
The best evidence comes from combat designer Jason de Heras's breakdown of Genichiro: the boss has a readable reply rule (after the player's second blocked hit he almost always answers — deflect-and-counter or evade), reuses a small move set in new contexts, and behaves more predictably the more the player presses. Perilous attacks turn the rhythm into a question with one right answer per type.

### Cited Findings
- [ANALYST, professional combat designer] De Heras: the player's aggression determines predictability. Steady pressure plus well-timed deflects keeps Genichiro on a familiar pattern; passive or evasive play makes him draw on a wider, harder set of "neutral" attacks (trickier movement/timing, plus an unblockable grab used only from neutral). — [de Heras thread](https://threadreaderapp.com/scrolly/1473521387478208513)
- [ANALYST] De Heras: after blocking the player's second consecutive attack, Genichiro nearly always takes a counter action — at high health either a deflect followed by a quick slash, or an evade out of reach. The fixed timing of the reply lets the player anticipate it; the choice between replies stops mindless mashing. — [de Heras thread](https://threadreaderapp.com/scrolly/1473521387478208513)
- [ANALYST] De Heras: the counter-slash is faster than the player's first attack, so swinging right after being deflected carries a moderate risk — enough to create hesitation, which is the intended mental state. — [de Heras thread](https://threadreaderapp.com/scrolly/1473521387478208513)
- [ANALYST] De Heras: early on the evade never leads into an attack, so the player can safely study his defensive options; once he has lost health he chains attacks out of the same evade, turning a known animation into a tell. — [de Heras thread](https://threadreaderapp.com/scrolly/1473521387478208513)
- [ANALYST] De Heras: mistimed deflects (i.e. blocks) disrupt his rhythm — he resets or uses moves rarely seen against an aggressive player; some cancel his follow-up and open a Mikiri punish. — [de Heras thread](https://threadreaderapp.com/scrolly/1473521387478208513)
- [ANALYST] De Heras: attack reuse — the same unblockable thrust appears as a string ender and, at lower health, as a block counter. Reusing moves in new contexts keeps the fight fresh without raising the player's mental load (and limits production scope). — [de Heras thread](https://threadreaderapp.com/scrolly/1473521387478208513)
- [ANALYST] De Heras: branches — after losing some health, his leap can end in one of two finishers that need different answers, forcing a read rather than a memorised response. — [de Heras thread](https://threadreaderapp.com/scrolly/1473521387478208513)
- [ANALYST] Mozel: the design is deterministic — every enemy move is telegraphed and has a specific counter (jump the sweep, deflect the long string, etc.); learning the right answer wins most fights. Enemies also block and deflect often, so the player cannot win on offence alone. When the player answers well, the fight has an audible rhythm of steel on steel. — [SUPERJUMP](https://www.superjumpmagazine.com/the-art-and-science-of-sekiros-combat/)
- [ANALYST] Bycer: unblockable (perilous) attacks force the correct defensive move; staying close and reacting, rather than hit-and-run, makes humanoid enemies repeat combos and skip their most punishing moves. Player attack animations cannot be cancelled, so over-committing gets hit mid-swing. — [Game Developer](https://www.gamedeveloper.com/design/how-i-broke-sekiro-shadows-die-twice)
- [ANALYST] De Heras on the Guardian Ape (the non-duel contrast case): two attacks start from similar poses, one unblockable and one deflectable, so the player must read the pose; the Ape's dodge is itself a fast attack, punishing mashing; an outlier hyper-aggressive combo becomes more frequent later specifically to break the established rhythm. — [de Heras Guardian Ape thread](https://threadreaderapp.com/scrolly/1390914204148801537)
- [ANALYST] (snippet) Game Rant: with audio and animation at the forefront, exchanging blows reads as a simple dance, and the game plays like a high-stakes rhythm game. — [Game Rant](https://gamerant.com/sekiro-combat-rhythm-games-similar-style-approach/)

### Inferences
- "Whose turn is it" is communicated by three signals found in these sources: (1) the enemy's deflect of the player's attack — a distinct reply after a predictable count — means the turn is about to change; (2) string enders and reused finishers mark the end of the enemy's turn; (3) the perilous warning marks a question that guard cannot answer. No UI turn indicator exists; turn ownership is carried by animation and sound.
- The count-then-reply rule (reply after the Nth blocked hit) is what makes the fight a conversation: the player's own attack string has a known length before the enemy speaks. Varying the reply (counter vs evade) keeps it from being a script.
- Predictability is a reward for correct play: pressing well narrows the boss's move set; passivity widens it into the nastier moves. This is how the game punishes turtling and retreating without an explicit penalty.
- Difficulty is added by recontextualising known moves (new branch off an old string, attack out of an old evade), not by adding many new animations. Cheap to build and readable under pressure.

### Gaps
- No developer statement found on enemy deflect logic, perilous attack design, or the Mikiri/jump/dodge triangle. Official documentation fetched does not cover perilous attacks at all.
- No Game Maker's Toolkit transcript or write-up specific to Sekiro's turn structure was found; Polygon/Eurogamer/Kotaku design features could not be fetched.

## 4. Boss design and character: phases, punishment, spacing

### Takeaway
Developers said bosses are built around each character's own traits, some as full-arena mobility fights and others as pure one-on-one duels, and that a fight should not stay the same from start to finish. Analysts show that phases change behaviour by adding branches and replies to known moves, and that each boss teaches one lesson.

### Cited Findings
- [DEV] Miyazaki: boss fights are built to suit each boss's characteristics and unique traits; some use the whole arena and fast movement, others are one-on-one duels using every tool. If every boss could be handled by grapple or stealth it would become monotonous. — [Game Informer, Jan 2019 interview](https://gameinformer.com/2019/01/25/hidetaka-miyazaki-on-the-inspirations-behind-sekiro-avoiding-stagnation-and-the); [Game Informer, bosses feature](https://gameinformer.com/2019/01/14/sekiro-shadows-die-twices-new-combat-options-means-bosses-are-a-little-different)
- [DEV] Miyazaki: bosses change mid-fight — the player will not see the same fight from start to finish; tempo shifts or new elements appear. — [Game Informer, bosses feature](https://gameinformer.com/2019/01/14/sekiro-shadows-die-twices-new-combat-options-means-bosses-are-a-little-different)
- [DEV] Miyazaki: traversal options allow much more dynamic movement inside the arena for both player and boss, replacing the older pattern of circling a huge boss and hitting its ankles. — [Game Informer, bosses feature](https://gameinformer.com/2019/01/14/sekiro-shadows-die-twices-new-combat-options-means-bosses-are-a-little-different)
- [DEV] Miyazaki: each boss has its own weakness and it is up to the player to find it; he expected more variety of bosses and of strategies. — [Game Informer, Aug 2018](https://gameinformer.com/interview/2018/08/21/hidetaka-miyazaki-on-sekiro-shadows-die-twice)
- [DEV] Character source for Lady Butterfly: Miyazaki cited Yamada Futaro's old ninja stories and Basilisk as inspiration for the strong, elderly ninja archetype. — [Game Informer, Jan 2019 interview](https://gameinformer.com/2019/01/25/hidetaka-miyazaki-on-the-inspirations-behind-sekiro-avoiding-stagnation-and-the)
- [ANALYST] Game Informer on Lady Butterfly: small and agile, long-reach kunai, hops on wires, has a throw that cannot be countered; her second half adds illusions the player must dispel with a specific item. The fight is about pressure, not attrition. — [Game Informer, bosses feature](https://gameinformer.com/2019/01/14/sekiro-shadows-die-twices-new-combat-options-means-bosses-are-a-little-different)
- [ANALYST] De Heras on Genichiro's escalation: difficulty rises linearly so mastery is preserved while curveballs are added. Health thresholds unlock new behaviour on old moves (attack out of evade, thrust as a block counter, two-way branch off the leap). The final phase always opens with the same far-leaping attack that has a known hard counter — a guaranteed punish for the player that also makes the boss feel threatening. Two genuinely new attacks are added, and deflecting the last hit of a phase-one flurry now branches into an unblockable thrust that did not exist before. — [de Heras thread](https://threadreaderapp.com/scrolly/1473521387478208513)
- [ANALYST] De Heras: there is no checkpoint between phases, so new final-phase moves are usually learned by dying and replaying the earlier phases — which is why earlier phases must stay masterable. — [de Heras thread](https://threadreaderapp.com/scrolly/1473521387478208513)
- [ANALYST] Mozel: bosses either recombine techniques already encountered or teach one specific lesson (the mounted warrior teaches that deflection can be the strongest attack; Lady Butterfly teaches side-dodge counters); Genichiro is a rhythmic test demanding a precise reaction to each move. — [SUPERJUMP](https://www.superjumpmagazine.com/the-art-and-science-of-sekiros-combat/)
- [ANALYST] Bycer: the posture/reactive design works best on humanoid bosses; non-humanoid ones (he singles out the Demon of Hatred) fit it poorly — erratic movement, posture not the focus, camera trouble. — [Game Developer](https://www.gamedeveloper.com/design/how-i-broke-sekiro-shadows-die-twice)
- [ANALYST] De Heras on personality through move design: the Guardian Ape's unorthodox, animal attacks read as unpredictable compared with the humanoids around it; its attacks set each other up (a push-back attack creates the space for a harder-to-dodge ranged one), and after being staggered it escapes and answers with an unblockable — escalation built into the reply. — [de Heras Guardian Ape thread](https://threadreaderapp.com/scrolly/1390914204148801537)
- [ANALYST] (snippet) PC Gamer: Genichiro's second form adds lightning the player can dodge or turn back; the author argues the player's whole learning arc would not hold together without this fight, and that his tracking punishes players who stick to the Souls dodge formula. — [PC Gamer](https://pcgamer.com/sekiros-genichiro-ashina-boss-fight-is-a-miraculous-teaching-moment)
- [ANALYST] (snippet) AV Club: the Isshin finale is a four-part battle that draws on every lesson the game has taught. — [AV Club](https://www.avclub.com/boss-rush-sekiro-final-boss)

### Inferences
- Character comes from the move set's logic, not from more moves: what the boss does when pressed, when left alone, when the player backs off, and when deflected. Genichiro reads as a trained swordsman because he answers pressure with a counter after a fixed count; the Ape reads as an animal because it breaks rhythm and uses armour instead of replies.
- Phase change = new edges in the same graph. A phase that adds a branch to a known string or an attack out of a known evade changes behaviour without adding reading load; a guaranteed-punishable phase opener gives the player an anchor at the scariest moment.
- Punishing turtling, retreating and attrition is done systemically (posture recovers when unpressed, vitality damage is minimal on some bosses, neutral attacks are nastier than counter attacks) rather than by scripted "anti-heal" moves — at least as far as these sources document.
- Spacing behaviour documented here: evade out of reach as a defensive reply; far-leaping gap closers as openers; ranged options (kunai, thrown projectile, lightning) for when the player disengages.

### Gaps
- I found no reliable design analysis of Owl, Isshin phase-by-phase, or of bosses specifically punishing healing (heal-punish reactions are widely discussed by players but I found no citable developer or serious analyst source). A search returned only guides and rankings.
- The PC Gamer Genichiro article, PC Gamer "subversion of Dark Souls" article, AV Club Isshin article and Kotaku Guardian Ape article could not be read in full (truncated or 403); only snippets are reported.
- No developer statement found on boss AI rules (reply counts, aggression-dependent move selection); those are de Heras's observations from play, with his percentages being his own estimates.

## 5. Climactic moments: posture break, deathblow, lightning reversal

### Takeaway
The developers positioned the deathblow as the payoff of the clash, and the system makes it a discrete, signalled, time-limited event that ignores remaining health. I found little serious writing on the audiovisual staging itself; the staging principles below are mostly inference from mechanical facts.

### Cited Findings
- [DEV] Miyazaki: the deathblow follows from creating a momentary weakness in the opponent and is the player's reward at the end of the struggle of the sword clash. — [Game Informer, Jan 2019 interview](https://gameinformer.com/2019/01/25/hidetaka-miyazaki-on-the-inspirations-behind-sekiro-avoiding-stagnation-and-the)
- [OFFICIAL] The deathblow is announced by a red marker on the opponent's body, must be executed within a limited window, and tougher enemies show the number of deathblows required as markers above the vitality bar. — [Activision support](https://support.activision.com/sekiro/articles/sekiro-shadows-die-twice-game-mechanics)
- [ANALYST] Bycer: a full posture bar allows the finishing deathblow regardless of how much health remains. — [Game Developer](https://www.gamedeveloper.com/design/how-i-broke-sekiro-shadows-die-twice)
- [ANALYST] De Heras: the Guardian Ape's final phase requires several deflects in a row to topple it, with a long preparation window before the last one, designed to pull the player out of rhythm; since there is no checkpoint, that deflect is performed under maximum pressure. — [de Heras Guardian Ape thread](https://threadreaderapp.com/scrolly/1390914204148801537)
- [ANALYST] De Heras: Genichiro's final phase always starts with a hard-counterable leaping attack — a scripted dramatic beat that hands the player a guaranteed big moment. — [de Heras thread](https://threadreaderapp.com/scrolly/1473521387478208513)
- [ANALYST] (snippet) PC Gamer: in Genichiro's last form the lightning can be either avoided or returned; the reversal is a taught mechanic within that fight. — [PC Gamer](https://pcgamer.com/sekiros-genichiro-ashina-boss-fight-is-a-miraculous-teaching-moment)
- [ANALYST] (snippet) WhatCulture: Isshin's final phase adds a lightning attack that the player can exploit, so the most dangerous-looking phase contains its own biggest opening. — [WhatCulture](https://whatculture.com/gaming/20-boss-fights-that-actually-get-easier?page=17)
- [ANALYST] (snippet) GameSpot review: the frustration of repeated failure is outweighed by the exhilaration of finally breaking through. — [GameSpot](https://www.gamespot.com/reviews/sekiro-shadows-die-twice-review-in-progress/1900-6417107/)

### Inferences
- The kill is a state change, not the last tick of a bar: the deathblow markers are the real "lives" of a boss, each one a clear chapter end. The player always knows how many climaxes remain.
- The posture break creates a pause — a short window where the fight stops and the player takes an action. That hand-off of control (enemy staggers, marker appears, player presses) is what makes it an event the player performs rather than watches.
- Lightning reversal follows the same template as Mikiri: the boss's most frightening attack is also the player's largest opening, provided the player answers with a non-default verb (jump to receive, then attack to return). Peak threat and peak reward are placed on the same move.
- Designers deliberately insert a longer wind-up before the decisive deflect to break the player's rhythm; the climax is made harder by silence, not by speed.

### Gaps
- No source found (developer or serious analyst) on deathblow presentation specifics: camera, hit-stop, sound, the on-screen kanji, or blood staging. One targeted search returned only mechanics pages. This should be studied from footage rather than from text.
- No developer statement found on lightning reversal's design intent.

## 6. Death loop: why dying teaches and how the game tells the player what went wrong

### Takeaway
Developers wanted death to stay frightening but not to break tempo; analysts argue the teaching works because moves are deterministic and telegraphed, each failure maps to one wrong answer, and early phases stay stable enough to be mastered on replay.

### Cited Findings
- [DEV] Miyazaki: frequent deaths were spoiling flow, tension and tempo; resurrection keeps the fear of death while improving rhythm between encounters, and carries its own restrictions and penalties. — [Game Informer, Aug 2018](https://gameinformer.com/interview/2018/08/21/hidetaka-miyazaki-on-sekiro-shadows-die-twice)
- [DEV] Miyazaki: resurrection also gives tactical uses of death — e.g. getting up after enemies have turned away. — [Game Informer, Aug 2018](https://gameinformer.com/interview/2018/08/21/hidetaka-miyazaki-on-sekiro-shadows-die-twice); [PlayStation Blog](https://blog.playstation.com/2018/07/13/interview-miyazaki-on-the-limbs-and-lore-of-sekiro-shadows-die-twice/)
- [DEV] Miyazaki: the corpse run was dropped because the studio does not want to repeat itself; death should still be feared as before, through a new kind of penalty; resurrection ties into story themes of death and rebirth. — [Game Informer, Jan 2019 interview](https://gameinformer.com/2019/01/25/hidetaka-miyazaki-on-the-inspirations-behind-sekiro-avoiding-stagnation-and-the)
- [DEV] Miyazaki (4Gamer via Siliconera): he wants players to enjoy the process of learning the game's particular approach and slowly getting better. — [Siliconera](https://www.siliconera.com/fromsoftware-president-talks-about-how-sekiro-differs-from-dark-souls/)
- [ANALYST] Mozel: failure is designed to be corrected by repetition because every move has a telegraph and a hard counter; most mini-bosses can kill in about two hits, so mistakes are unambiguous. An in-world undying sparring partner lets players drill single patterns and reinforces that each death should teach something. — [SUPERJUMP](https://www.superjumpmagazine.com/the-art-and-science-of-sekiros-combat/)
- [ANALYST] De Heras: with no mid-fight checkpoints, new late-phase moves are learned by dying, and the player replays earlier phases each time — so the earlier phases' predictability under pressure is what converts repetition into visible mastery. — [de Heras thread](https://threadreaderapp.com/scrolly/1473521387478208513)
- [ANALYST] De Heras: bosses are solved as a puzzle testing both technical and cognitive skill — learning when to attack, when to deflect, when to evade — from patterns and pose cues, not from explicit instruction. — [de Heras Guardian Ape thread](https://threadreaderapp.com/scrolly/1390914204148801537)
- [ANALYST] Bycer (criticism): the game wants to be played one way; this focus is both its strength and a limit on variety compared with Souls. Prosthetic tools are under-explained and their consumable cost leads to hoarding. — [Game Developer](https://www.gamedeveloper.com/design/how-i-broke-sekiro-shadows-die-twice)

### Inferences
- Dying teaches when three things hold, all present in the sources: (1) the killing move was telegraphed and has exactly one correct answer; (2) the wrong answer the player gave is visible (blocked a thrust, jumped a grab); (3) the retry is fast and the already-learned part of the fight is stable, so progress is measurable as "I now get to phase two without damage".
- The posture bar is itself feedback on quality of play: a player who blocks instead of deflecting sees their own bar fill without taking damage — the game says "late" before it says "dead".
- Resurrection gives a second attempt at the same moment that killed the player, which is the tightest possible practice loop for one mistake.

### Gaps
- No developer statement found on how the game is meant to communicate the specific mistake (perilous symbol, sound cues, death screen); the feedback analysis is analyst interpretation and inference.
- Hanbei/training-dummy intent is reported only through Mozel's reading, not a developer quote.
- Sources that argue the opposite (that the game under-teaches) were limited to Bycer's critique of prosthetic tools; broader accessibility/difficulty debate was out of scope.
