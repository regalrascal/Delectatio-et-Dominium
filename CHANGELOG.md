# Changelog

## v0.7.5

A bug-fix release. **If your game crashes when a scene starts on 0.7.2, please update.** This version is made for SkyrimNet 1.4.2.
It also contains the hotfixes 0.7.3 and 0.7.4, so you can go straight from 0.7.2.

**Upgrading:** run the installer again and choose **Replace**. Saves and settings carry over.

---

### Crash fixes

- **Fixed: a crash when a scene started,** with Dirty Talk installed. It came from asking OStimNet for something that only OStimNet
  2.11 has. DeD now checks first and does without it, so **older OStimNet versions work again** (2.3 and later). The same check
  covers SexLab and every other mod Dirty Talk talks to.
- **Fixed: a crash with the development builds of SexLab P+ 2.19.1,** which renamed some functions. P+ 2.18, 2.19 and those builds
  are all supported. On 2.18, Fill Her Up now also reads from the scene itself who gets filled in a group.

### DeD Defeat

- **Fixed: creature scenes that ended the moment they began** (OStim). The creature is calmed for its scene, and creatures waiting
  for their turn hold back too. If a scene still cannot run, the encounter moves on at once.
- **Fixed: holding Jump to break free did nothing while a follower's turn was running.** The scene stops first, then you and your
  followers get up. Creatures that were calm for it stay calm a few seconds longer.
- **Fixed: nobody could step in when only creatures had beaten you.** Someone who attacks one of them, or draws a weapon on them
  nearby, now interrupts the encounter, and the creatures turn on them at once.
- **Fixed: someone tied up while down went back to lying down after a second.** They stay in the tied pose until they are untied.

### Relationships (Dirty Talk)

- **Fixed: dozens of family members who do not exist.** Some mods carry ready-made grown-up children that are tied to your
  character from the start, and Dirty Talk listed them all. Your family from the game or from mods is now listed only when that
  person is really in your world.
- **New: hide a relationship.** Click one marked **Game** and choose **Hide this relationship**. It leaves the list and is no
  longer used in scenes. **Hidden by you**, at the end of the list, brings it back.

### Poses and Sheogorath Mode

- **Fixed: most of the AI's pose choices in Sheogorath Mode were replaced by a random one.** All 19 kinds of pose it can choose now
  work.
- **Fixed: characters could mistake a pose or an exercise for a performance.** The text the AI gets now says what the person does.

### SkyrimNet 1.5.1

- **DeD loads on the 1.5.1 test version, but it is not converted to it yet.** Characters there rarely choose DeD's actions by
  themselves. Stay on 1.4.2 for now; a full update for 1.5.1 is planned.

Thank you to everyone who sent logs and crash reports.

## v0.7.2

This release fixes a crash that came in with 0.7.1, so please update if you run that version. It also brings one place to
choose **who may do what to whom**, **guided tours** of the DeD menu, support for **3D CumFX**, **body charts**, and a Fill
Her Up that fills only the people who should be filled. Dirty Talk asks before anyone is taken by force and knows who used to
be together.

**Upgrading:** run the installer again and choose **Replace**. Saves carry over. Your gender settings are carried over once;
have a look at the new **Who with whom** afterwards (see below, a few things about it changed).

---

### The 0.7.1 crash

- **Fixed: a crash when two people were in a paired Baka animation.** It could strike in any grab, struggle, kiss or
  defeat, seemingly at random. The part of DeD that keeps the two actors from pushing each other read the wrong data.
- **Staying on 0.7.1 for now?** Set `bPairCollisionFilter=0` in `SKSE\Plugins\SNBaka_Debug.ini`. 0.7.2 does not need this.

Thank you to everyone who shared logs and crash reports. Many of the fixes below started there.

### Who with whom (new)

- **One choice for every module.** **Settings > Who with whom:** choose with whom men may, and with whom women may, then
  **Apply to all modules**. Baka Interactions, GS Poses, SlaveTats, DeD Defeat and Dirty Talk all follow.
- **Each module can still differ.** Every module has its own row, and the last change wins. If you changed a module yourself,
  DeD asks whether to reset or keep it. What you do yourself is never limited.
- **Futa characters count as** Women (default), Men or Either.
- **What changed from 0.7.1:**
  - A gender you set in SexLab now counts in every module.
  - Baka's setting now also holds for actions the AI picks.
  - **Creatures may go for** is a visible setting now and starts at Anyone.
- **Men as targets:** spanking a man was always refused, whatever you had set. It follows your setting now, and a notice tells
  you when an action is refused because of it.

### The DeD menu

- **Guided tours.** A short tour is offered the first time you open the menu, and each module has its own. Nothing happens in
  the game while a tour runs. Take one any time with the **Tour** button at the bottom right.
- **Start pages.** Every module opens on a page of cards, one for each thing it can do.
- **Body charts** for Cum and Fill Her Up: see on a figure where someone is marked, and how full they are and where.

### Cum: 3D CumFX and OStrands

- **3D CumFX 0.6.0** (optional): DeD knows where its cum lands and keeps it for as long as **Cum Lasts** says. The people
  around notice when someone shows a mouthful or swallows it, and with Fill Her Up a swallow counts toward a full stomach.
- **Climax Visuals** (new setting, Cum): several mods can each draw their own climax, which doubled the effect. Pick which one
  shows and DeD holds the others back: 3D CumFX + OStrands (default), 3D CumFX Only, OStrands Only, Legacy: Cumshot (SexLab), or
  All But Cumshot. If the mod you picked is not installed, nothing is held back.
- Only 3D CumFX **0.6.0** and OStrands **0.8.0** are supported. With another version DeD leaves that mod alone.

### Fill Her Up

- **Only receivers are filled.** In group scenes on SexLab P+, Fill Her Up filled everyone except the one who climaxed. Now
  only those who take it are, men and futa characters included (**Fill Only Receivers**, on). On classic SexLab, Fill Her Up
  still decides.
- **Letting it out.** The new **Expel** page lets you choose who, how much and how. The body chart has an **Evacuate** button
  under every filled organ.
- **People may do it too:** let it out when it is too much, or press someone's belly. **AI Evacuation** sets how far they may
  go: Off, Their own only, or Also pressing others (default).
- **They know their own belly.** People know how full they are, where, and what a creature left, and no longer talk about their
  own belly as if it were someone else's.
- **Up-to-date amounts:** what the AI reads follows the belly as it empties. A stomach emptying is told as it happens.

### Dirty Talk

**Taking by force**
- **The AI is asked first.** Before anyone is seized, the AI weighs who they are and what the two are to each other. A no means
  an ordinary approach at most.
- **Never by force:** four new settings protect **friends**, **allies**, **partners** and **family**. All are on.
- **Not in the middle of a conversation:** nobody grabs you within two minutes of talking with you.
- The Dominant kink alone no longer makes someone "stronger".
- As before, NPCs taking someone by force is off until you switch it on.

**Relationships**
- **Exes:** Ex-husband, Ex-wife and Ex-lover tags, set by you or on their own after a divorce in MARAS, a broken game marriage
  or a relationship gone cold.
- **Your own tags always win,** also over MARAS.
- **Bios are heard:** when a bio says a couple has split up, or how a character feels about having a baby, the cue card follows it
  (**Check bios for breakups and baby wishes**, on; needs SkyrimNet's decision model).
- **Lovers Ledger** (optional): the cue card says whether two people have been together before, and how long ago.

**Approaches**
- **In their own manner:** a shy character approaches differently from a bold one, judged from the bio and Sexual Behavior.
- **Automatic** framework choice now follows Baka's Scene Framework.
- On OStim, an approach that asks for a doggy or boobjob scene now gets one, if you have one installed.

### DeD Defeat and struggles

- **Lazy Escape** (new, **Struggle Game**): one button, one press for each of the four breaks in the chain. For anyone who does not
  enjoy, or cannot do, the button mash.
- **Struggle Game: Off** now also removes the bar while you are tied up. **Bound bar** sets that on its own: Tap in turn (default),
  Lazy Escape or Off.
- **The knots loosen in a free camera too,** by themselves.
- **The menu's "Downed now" page** says how long you have been down, how loose the knots are and whose turns are left.

### Baka Interactions

- **Acts on the Downed** (new, default 2): how often the AI may lay hands on the same downed person before it has to decide
  what becomes of them. No more endless pinning and choking.
- **Investigate and Inspect** place the two people more closely, also when they differ in height, and nobody is resized midway.
- **Paired Align is off by default for now.** It made people and their weapons flicker in some paired animations. DeD's own
  placement stays on. To switch it back on, set `bPairedAlign=1` in `SKSE\Plugins\SNBaka_Debug.ini`.

### Fixed bugs

**Everywhere**
- **Instructions leaking into the story:** many event texts told the AI what to do, and some of that could turn up in what
  characters said. They now only say what happened.
- **People mistaken for creatures:** on some body setups, someone with a creature word in their name (such as "Axe-Bearer") was
  treated as an animal.
- **People reacting to themselves** as if they were a bystander looking at someone else's belly, cum or tattoos.
- **Small talk no longer gets in the way.** Someone in an approach, a pose, a scene or a defeat could be pulled away by a passing
  chat with another NPC, and just walk off. DeD now stops that chat while it is using them. Companions caught in a stalled
  town conversation are also freed when they join you and after each load. Quest scenes are left alone, and so is all chatter
  while DeD is not using the person.
- **Dominance settings that did nothing:** the on/off switch and the points for combat skill, gender, orcs and large creatures
  never took effect.

**DeD Defeat**
- **Defeats that froze:** in some setups the game stopped updating the player, and every timer of the defeat stopped too. A
  second clock takes over.
- **Victors spinning on the spot** when something was in their way.
- **The bound bar ignored key presses** on some setups.
- **Downed people stumbling and falling again** while someone dealt with them.
- **Two companions moving onto the same beaten enemy** at once.

**OStim**
- **The wrong person in the lead:** a forced scene could put the victim on top. DeD now picks the scene and the places itself, with
  any OStimNet version.
- **Creature scenes with several creatures** did not start.

**Baka Interactions**
- **The AI could not choose what to do** after a defeat without DeD Defeat, because it was offered actions that did not fit.
- **Both people read the victim's description** of what had just happened between them.
- **Actions told but never done:** some refused actions were still described to the AI.

### Known limits / not yet tested
- **Built, but not yet fully tested in game:** Dirty Talk's new questions before taking someone by force, the ex tags, what it reads
  from bios, spanking men, and stopping small talk during poses, Baka scenes and defeats (in approaches it is tested). Reports are especially welcome.
- **Creature scenes on OStim** may start without the creature moving when a SexLab creature pack overwrites OCreatures' animations.
  That is a load order matter; DeD cannot fix it.
- **Aroused creature parts** can appear late or not at all. They come from Creature Framework, not from DeD.
- **Fill Her Up's expel animation** can still be skipped when someone is sitting, mounted, fighting or in a scene. It comes out
  either way.
- **The wording** of new settings and pages is still being tuned.
- **Removing DeD from a save?** First set **Climax Visuals** to **Legacy: Cumshot (SexLab)**, so OCum gets its own effect back.

**Bug reports:** please attach `DeDDowned.log`, `DeDService.log` and `DeDDirtyTalk.log` (in `Documents\My Games\Skyrim
Special Edition\SKSE\`), `DeD3DCumFXBridge.log` for anything 3D CumFX, `SkyrimNet_BakaIntegration.log` for paired animations,
`Papyrus.0.log`, SkyrimNet's logs, and the crash log if the game crashed.

## v0.7.1

A patch release on top of 0.7.0. Most of it comes from your beta reports: party defeats that stalled, companions left
lying out of sight, the wrong person on top, scenes started by other mods in the middle of a defeat, and a menu that could
freeze the game. Women who force men now lead the scene. It also brings **Paired Align**: Baka's paired
animations now line up better, so hands and lips meet more often. And **My settings**: the settings you change now follow you to new
games.

**Upgrading:** run the installer again and choose **Replace**. Saves carry over. My settings starts empty: it keeps the
settings you change from now on, so change (or re-set) the ones you always want once, and every new game gets them.

---

### My settings (new)

- **Your settings follow you to new games.** Every setting you change on the DeD menu's Settings page, in any module
  (Dirty Talk and its approaches, Defeat, Baka, Cum, Fill Her Up, SlaveTats, GS Poses and the core settings), is also kept
  outside your saves, in `SKSE\Plugins\DeD_MySettings.ini` (with MO2, in your overwrite folder). A new game, or a save
  that never had them, gets them once, shortly after it loads.
- **Settings > Framework > My settings:** **Apply my settings** puts them on the game you are playing now; **Forget my
  settings** empties the file (the game you are in keeps its settings).
- The file is plain text: one section per module, one setting per line. Delete a line to stop keeping that setting.
  Settings changed in the SkyUI MCM are not kept; use the DeD menu's Settings page.

### Paired Align (new, in Baka Interactions)

- **Paired animations line up.** Kisses, hugs, arm holds, gropes and the defeat struggle / chokedown now place the two
  actors so hands, arms and lips meet more closely, with less grabbing air or sinking into each other.
- **The defeat struggle and chokedown** stay pinned together from the struggle into the chokedown, start in step even when
  the victim was still in the bleedout pose, and are re-placed if they drift.
- **Gropes and fondles** reach for the right place on the body (breasts, butt, belly) with a small lean and arm reach.
- **Already use Shin's standalone Paired Align (CSPairedAlign.dll)?** DeD's copy stands down while it is loaded, so the two
  never fight.
- It is switched in `SKSE\Plugins\SNBaka_Debug.ini` (`bPairedAlign`, on; the alignment log is off).

**Credit:** Paired Align is Shin's work (released as "CS - Paired Align" by Hedgeborn), merged into the Baka DLL from the source he
shared, and Shin led the charge on the alignment improvements in this release. Thank you, Shin.

### DeD Defeat (DeD Downed)

**Encounters**
- **Companions are gathered.** At the start of a party defeat, downed companions lying far off (up to well past the
  encounter radius) are laid near you, spaced apart, facing you, so the victors gather around the whole party. A companion
  who goes down after the encounter started is gathered too.
- **Victors keep their eyes on the party.** The watching victors walk to a place in the ring and then settle and face the
  action, instead of turning on the spot. Creature victors now keep a place in the ring until their turn, so they no
  longer wander off.
- **No outside scenes during a defeat.** For the whole encounter, the victors and their victims are held from other
  SkyrimNet-SexLab scenes (no extra scenes between turns, no style switch mid-assault). Released when the encounter ends,
  the down ends, or you load.
- **The right roles.** A forced scene asks for an aggressive animation first, with the victim in the receiving place. If
  SexLab P+ seats a male victim the wrong way round, DeD swaps the slots once and reminds the AI who the attacker is.
- **Creature victors take turns.** Wolves and other creatures that beat the party are now victors in the encounter like
  people: each gets one turn (its struggle, where it has one, and a scene), then the encounter ends with the usual fade.
- **A creature scene check that finds more.** Before a creature's turn, DeD also asks SexLab P+'s own scene lookup, so
  installs with gender-inclusive creature packs are no longer refused.
- **A drawn weapon interrupts.** Someone hostile to the victors who walks up with a weapon drawn now counts as a third
  party, even before a blow lands, and victors are no longer calmed by Baka's ally protection while they guard you.
- **Push off downed targets.** Enemies stop attacking someone who is already down sooner and turn to whoever is still up.
- **A safe place on the same map.** When the party is moved after a defeat, places on a separate map (such as Highreach)
  are skipped, and DeD looks further for a real one.
- **Downed bystanders stay down.** An enemy of the victors who is downed close to an encounter no longer gets up and joins
  in halfway; their time on the ground waits until it ends.

**Settings**
- **Named people only** (new, "Downed instead of killed", off by default): only named people are downed; generic
  bandits, guards and creatures die as in the plain game. You and your companions are always downed.
- **Tie up** now starts at **Never** unless Simple Slavery++, Follower Slavery Mod or Slave Auction is installed. A level
  you set yourself is kept.

### Women taking men (female aggressors)

Before 0.7.1, a woman forcing a man got the same animations as a man forcing a woman, often with her in the receiving
place. Now she leads:
- **Female-dominant animations first.** When a woman forces a man, DeD asks for cowgirl, reverse cowgirl, femdom and
  facesitting animations first, and falls back to the usual search only if none are installed. This covers SexLab, OStim
  and the SkyrimNet-SexLab hand-off (oral asks for facesitting). The OStimNet hand-off already seated her as the dominant
  partner.
- **Cowgirl before "femdom".** Some animation packs tag doggy scenes "femdom" with the woman underneath, so DeD asks for
  cowgirl first and "femdom" only when no cowgirl is installed. The direct SexLab search keeps doggy and missionary out of
  the female-dominant set.
- **He stays a man.** On SexLab P+, a male victim is no longer treated as female when a woman takes him, so the pair is
  not cast as two women.
- **The forced-scene rules leave her alone.** The forced hand-off's "aggressive animation first" rule does not apply to a
  woman taking a man; she keeps the cowgirl-first order.
- **She stays on top.** In a defeat encounter, if SexLab still seats her in the receiving place, DeD checks the seating at
  the scene start and the AI is reminded who the attacker is.

### Baka Interactions and the DeD menu
- **The downed menu and the Sexual tab leave out what cannot work** on the target: Investigate / Inspect only on women
  (those animations are female-only), no Choke Down / Tie Up on someone tied, no Untie on someone who is not.
- **The menu says why it will not open.** When the person you aim the DeD power at is busy, a message names who has them
  ("<name> is busy with <name>."), or says they are in a scene or dead.
- **Executions ask first by default.** Execution Action Use now starts at Always ask: an execution chosen by the AI
  (a companion finishing off a beaten enemy, among others) asks you first. Your own Execute from the menu is never asked.
  The setting is on both the Baka Interactions and the DeD Defeat settings pages, and changing one changes the other.
- **The one you are dealing with is yours.** For 20 seconds after you open the DeD menu on a downed person, no NPC starts
  an action on them, so a companion no longer gets there first while you choose.
- **AI Action Cooldown counts real seconds.** It ran on game time, so 20 seconds passed in about one. NPCs now act less
  often at the same setting, on you as well; lower the slider for the old pace. Your own actions, the Director, Dirty Talk
  approaches, Sanguine and Sheogorath Mode and anything done to someone who is down are not held back.
- **Companions on Companions (new setting):** what your companions may do to each other on their own - Allowed (default),
  Affection only (hugs, kisses, sitting on laps) or Never.

### DeD Dirty Talk
- **Approaches wait for the voice.** The reply pop-up opens after the approacher has spoken, not before.
- **The pop-up waits for you.** While the journal, console, a text box or a message box is open, the approach pop-up waits
  (its answer clock paused) and opens once you are done.
- **No approaches at the wrong time.** Nobody starts an approach on someone downed, tied, bleeding out, fighting, swimming,
  asleep or in a quest scene, nor while you are in DeD Defeat's hands, sneaking or have a weapon out, or while a fight or
  defeat is going on nearby. A running approach stops if a defeat or quest scene takes either of the pair.
- **More varied openers.** Approach gestures are shuffled and recent ones go last; some gestures now ask for a matching
  scene (doggy, boobjob).
- **MARAS** (only with MARAS installed): Dirty Talk reads MARAS's relationships - spouses, partners and lovers appear on
  the card and the Relationships tab (read-only), cheating follows MARAS's own rules, open relationships are not cheating,
  and a partner who is forced is never counted as cheating. Catching your partner opens a pop-up (**Allow it and watch** /
  **Leave it to the moment**). Settings in the new **Dirty Talk: MARAS** group. Lovers are now only made from consensual
  scenes (all installs).
- **MARAS with SexLab P+ 2.19:** that P+ version no longer has the function MARAS uses to see who is with whom, so MARAS
  never noticed an affair in a SexLab scene. Dirty Talk now tells MARAS itself, only when that function is missing.
  Forced scenes are not reported as affairs.

### Performance (Cum, Fill Her Up, SlaveTats)
- **Expels are noticed at once.** With Fill Her Up installed, people react the moment an expel starts, instead of up to
  20 seconds after it ends. Absorbed or digested cum still causes no reaction.
- **Lighter on scripts.** The Cum, Fill Her Up and SlaveTats checks behind the AI's prompts now skip their work when nobody
  is marked, inflated or tattooed, and the timers do less per pass.
- **Fewer status remarks by default:** the ambient cum cue now comes at most every 4 minutes (was 1) and the inflation cue
  every 5 (was 1); both are sliders. Saves that already set a value keep it. A SexLab scene no longer announces "just
  came" at every stage end.

### Fixed bugs

**The DeD menu**
- **The menu screen could open twice and freeze the game.** One cast of the DeD power could open the menu screen twice at
  the same moment; when the second open was refused, the screen stayed up with your controls locked. It now opens once
  and stays usable.
- **Menu actions that did nothing** (Investigate / Inspect on a man, Untie on someone not tied) are no longer offered.

**Baka Interactions**
- **The AI was told about actions that never happened:** a refused spank, flirt, slap, pin or choke was described to the AI
  before DeD checked whether it was allowed.

**OStim-only installs**
- **Dirty Talk "did not answer":** without SexLab, the Dirty Talk pages stopped answering after the Sexual behavior tab
  (it asked SexLab for an orientation that was never coming). Dirty Talk no longer asks SexLab when SexLab is not
  installed.
- **A woman forcing a man on OStim** got a male-dominant forced scene with her as the dominant partner. She now gets
  female-dominant scenes first (see Women taking men).

**DeD Defeat**
- **NPCs stuck downed forever:** an NPC whose recovery was missed (unloaded at the wrong moment) now gets up.
- **Inspect / Investigate on a beaten enemy** no longer leaves them lying with Strip and Enslave gone: the down is handed
  back to DeD Defeat.
- **Execute** no longer tells the AI someone was killed when the kill was refused (party defeats).
- **Scenes broke into the bleedout fall:** a downed companion taken into a scene is held at 5% health, so the scene no
  longer starts with a stumble and a fall.
- **The woman in the receiving place:** a female victor forcing a man was seated underneath (a doggy scene tagged
  "femdom").
- **Creature turns refused for men:** the check before a creature's turn missed scenes that gender-inclusive creature
  packs allow, so creatures never turned on a male party member.
- **Frozen encounter timers** with creature-only victors (their old wait) are gone.
- **A beaten enemy stumbled while a companion acted on them:** DeD Defeat kept putting them back into their downed pose
  during the companion's animation. It now leaves them alone until the animation ends.
- **An executed enemy came back to life:** when an execution landed while your Inspect was starting, Inspect stood the
  dead body up again. Every downed action now checks the target once more just before it plays and is cancelled if they
  died or someone else is executing them, and nothing tries to stand up the dead.

**Dirty Talk**
- **The reply pop-up opened before the approacher spoke.** It now waits for the voice.
- **The pop-up opened over the journal, console or a text box.** It now waits (its clock paused) until you are done.

**Cum, Fill Her Up, SlaveTats**
- **"Just came" at every SexLab stage:** the cue now comes once, at the scene's end.
- **NPCs did not see the player's tattoos and marks.** They do now.
- **Fill Her Up facts** sometimes described another actor; each actor now gets their own.
- **Ambient remarks about people far away:** the cum and inflation cues now hold while that person is away from you.
- **Changing a Fill Her Up setting reset its clock.** It is kept now.
- **A tattoo description could be asked of the AI while a prompt was being built,** slowing the reply; it is now asked on
  the next background pass.

### Known limits / not yet tested
- **Built, but not yet tested in game:** My settings, the AI cooldown in real seconds, Companions on Companions, downed
  bystanders staying down, and the wider creature scene check. Reports on these are especially welcome.
- **Paired Align is not perfect yet.** Investigate and Inspect can still miss by a hand's width or two, pairs of different heights
  more so, and the two actors can still push each other a little. Both are being worked on for the next version.
- **MARAS may not react by itself** when your partner catches you in a SexLab scene, even though the affair is now recorded.
  Dirty Talk's own pop-up is separate from this.
- **Fill Her Up's expel animation does not always play.** Fill Her Up skips it when the character is fighting, mounted,
  sitting, in a scene or held by another animation mod. DeD's reaction comes either way.
- **Fill Her Up's push key with its expel animations switched off** is still noticed late (up to 20 seconds).
- **The man-on-man slot swap** works on SexLab P+ only, and SkyrimNet-SexLab's narration may still describe the original
  seating.
- **Another bleedout mod** (Crawling Bleedout and similar) can pull downed actors out of DeD's pose; turn it off with
  DeD Defeat.
- **Waiting (T) while downed** can stall an encounter; let it play out.
- **The wording** of new settings and pop-ups is still being tuned.

**Bug reports:** please attach `DeDDowned.log`, `DeDService.log` and `DeDDirtyTalk.log` (in `Documents\My Games\Skyrim
Special Edition\SKSE\`), `SkyrimNet_BakaIntegration.log` for anything Paired Align, `Papyrus.0.log`, and SkyrimNet's logs.

## v0.7.0 — Talk Dirty to Me (beta)

**DeD Dirty Talk is here.** SkyrimNet characters now have something to say in sex scenes, and a reason to start one:
everyone in or watching a scene gets a short cue card (who the others are to them, their kinks, how aroused they are),
quiet scenes fill with talk, and aroused characters can walk up to someone and make a pass. You can too. Also new: stripped
clothes are held until they are given back, a Baka interaction wheel, a DeD-styled popup for every DeD question, and an
optional VR camera fix.

**This is a beta release for community testing,** ahead of the Plugin Hub release: something fun for the weekend, and a
chance to hear what works and what does not. Dirty Talk has been tested in pieces for weeks, but this is its first wide
test, and some of it is new since the last test round. Feedback and bug reports are very welcome; see the end for which
logs to send.

**Upgrading:** run the installer again and choose **Replace**. Tick **DeD Dirty Talk** to get the new module. VR players
without a camera spin fix can tick the new **VR camera fix** option. Saves carry over.


### DeD Dirty Talk (new module)

**Where everything lives:** open the DeD menu on a character (your DeD menu key, or the DeD power) and pick **Dirty Talk**
in the module list. It has seven tabs: **Cue card**, **Kinks**, **Sexual behavior**, **Relationships**, **Reactions**,
**Custom** and **Approach**. Its settings are under the menu's Settings, in the Dirty Talk groups. Every group but the first starts
folded; click a group's name to open it. In a scene, a tap of the DeD menu key opens the menu on your scene partner, so the
Cue card tab shows their real card.

**Adults only.** Nothing in Dirty Talk ever applies to a child: no kinks, no card, no approach, no turn in a scene. If a
child is in a running scene, nobody gets a card.

#### What characters know: the cue card

- **The cue card** is a short block in each speaker's prompt while they are in or watching a scene. It says who is there,
  what each of them is to the speaker, what is going on that matters to them, their kinks, their arousal, and facts from
  the other DeD modules. Characters use it to colour their lines; they are told not to quote it.
- **See it yourself:** the **Cue card** tab shows the card as the AI gets it. With no scene running, it builds a sample card
  as if the character were in a scene now: pick **In the scene** or **Watching**, and who with.
- **Elements** are the things in a scene a character reacts to: Familial, Animal, Rape, Cheating, Being cheated on,
  Submissive, Ovulation, Rough, Bound, Group, Watched, Cum, Anal, Public risk, Oral, Toys, Feet and Dunmer, plus a Lovers
  guideline. Each is worked out for each speaker: the same scene can be "Cheating" for one person and "Being cheated on" for
  the spouse watching it. Victims and onlookers get a shorter card.
- **Reactions by arousal and kink:** each element suggests a way to react, by how aroused the character is (not yet,
  slightly, fully) and whether they have the matching kink. Someone with the Incest kink reacts to a family scene very
  differently from someone without it.
- **One thing on their mind:** with **Draw a focus element** on (on by default), each of a character's lines puts one
  element first, drawn by its weight. A drawn element rests for a few lines, so smaller ones get a turn. An element that
  fulfils one of their kinks counts double in that draw.
- **Kinks always reach the card.** A kink the scene fulfils is written out in full right after the focus, and every other
  kink they have is named too. Only the first place changes from line to line.
- **A quiet background line:** their orientation and Sexual Behavior traits ("drawn to men; playful"), as a base for how
  the rest reads, never the focus (setting **Orientation and traits on the card**, on).
- **Arousal** comes from OSL Aroused or SL Aroused NG, whichever you have. In OStim scenes it follows OStim's own
  excitement. The thresholds are **Slightly aroused from** (34) and **Fully aroused from** (67).
- **Facts from other DeD modules** (setting **Facts from other DeD modules**, on): cum, inflation, defeat, restraints,
  spanking and tattoos are named on the card when those modules are installed.
- **What the card says:** **Guide reactions** (the default: suggested reactions) or **Facts only** (who is who, what is
  going on, kinks and arousal; the AI decides how they react).
- **Keep everyday acts quiet** (on): Anal, Oral, Toys, Feet and Dunmer stay off the card of someone without that kink while
  something weightier is going on.
- **Elements (importance, 0 = off):** a slider per element. Set one to 0 to remove it from every card.
- **Reactions tab:** every suggested reaction is a text you can change. Pick a group, edit a line, **Save**. **Reset all of
  these to default** puts a group back. Your edits apply to every save.

#### Kinks

- **The Kinks tab** lists the character's own kinks with a badge for where each came from (Random, Manual, SA, Custom).
  Hover a kink for its description. **Add a kink** opens the rest; picking one of their kinks asks before removing it.
- **40 kinks:** the SeverActions set plus Consensual non-consent, Breeding, both cuckold kinks and Voyeurism. SeverActions'
  Age Play is left out. Dominant and Submissive are on the Sexual behavior tab.
- **Random kinks:** adults you talk with get kinks at random, once (setting **Random kinks**, on; **Random kinks per person,
  up to** 2, range 0-4). The chance of each kink is in the folded group **Kink chances (0 = never)**.
- **With SeverActions:** a kink you set is also written to the character's SeverActions bio (**Write kinks to SeverActions
  bios**, on), and kinks set in SeverActions show up here. **Random kinks into SeverActions bios** (on) does the same for
  random ones; turn it off to keep random kinks on the cue card only.
- **Without SeverActions:** **Add kinks to character bios** (off) has DeD add a kinks section to the bio itself, during
  scenes only.

#### Sexual behavior

- **The Sexual behavior tab** sits next to Kinks and matches SeverActions' Sexual Behavior tab: who someone is drawn to, and
  how they are in bed. These are not kinks.
- **Orientation:** Straight, Gay / Lesbian, Bisexual or Asexual. Pick **Orientation** to change it. Everyone is Straight
  unless you, SeverActions (its Homosexual trait) or SexLab's sexuality say otherwise. Gay / Lesbian is written to
  SeverActions as its Homosexual trait; Bisexual and Asexual are DeD's own entries in its Sexual Behavior tab.
- **Traits:** SeverActions' Sexual Behavior traits, such as Playful, Romantic, Shy, Gentle, Switch, Devoted, Depraved,
  Dominant and Submissive, plus **Celibate** (a vow, not a lack of interest). **Add a trait** opens the rest.
- **At random:** adults you talk with get up to 2 traits at random, once (**Random Sexual Behavior traits**, on;
  SeverActions' own traits come first). **Random orientations** is **off**; on, it uses Straight 80, Bisexual 12, Gay /
  Lesbian 6 and Asexual 2 (each a slider). SexLab's own gay or bisexual is kept.
- **Approaches:** an NPC approaches by their orientation (setting **Who NPCs approach**: **By orientation** / Anything goes);
  an asexual or celibate NPC starts none. The orientation of the one approached is never a barrier, though it may colour
  their answer.

#### Relationships

- **The Relationships tab** lists who the character is to whom. **Add a relationship**: pick the other person, then the
  tag. The other person gets the counterpart tag at once (a Father gets a Son or Daughter, a Rapist a Rape victim).
- **Tags:** Friend, Ally, Lover, Husband, Wife, Enemy, Nemesis, Arch-nemesis, Leader, Great-leader, Disciple, Devoted
  disciple, Rapist, Rape victim, and the family tags (parents, children, siblings, uncles and aunts, nephews and nieces,
  step-family, cousins, grandparents and grandchildren).
- **The game's own ties** are read too (setting **Read the game's relationships**, on): family and romance only. A tag you
  set hides the game's tie of the same kind for that pair. With more than 8 ties the list groups them by type.
- **Pick a tag** to see its bio line, edit it, reset it, or **Remove this tag** (both sides go).
- **Bio lines during scenes only** (setting **Relationships in character bios during scenes**, on): while two people with a
  tag are in or watching a scene, both bios carry a line about it, under "Personal Ties". Outside scenes the bio is left
  alone, so everyday talk is not cluttered. Edit the default line for each tag under Reactions, in **Relationship texts
  (bio)**.
- **Animals** can only hold a relationship if they have a name of their own, like a horse you named.

#### Tags that write themselves

- **Rapist / Rape victim:** when a scene with a victim ends, each aggressor gets the Rapist tag toward the victim, and the
  victim the Rape victim tag (setting **Tag rapists by themselves**, on).
- **Lover:** two people who keep having consensual scenes together become Lovers (setting **Tag lovers by themselves**, on).
  **Lovers after this many scenes** is 5: they become Lovers at the 6th scene.
- Only scenes that ran 20 seconds or more count. These tags show the badge "Auto". **If you remove an Auto tag, it is never
  written again** for that pair.

#### Custom kinks and elements

- **The Custom tab** lets you make your own. **New kink**: a name, a description and three cues. **New element**: a name, an
  importance, six reactions (the no-kink row and the kink row, by arousal), the kink that picks the kink row, and one to
  three conditions that must all hold (for example the scene's words, the partner's race, a relationship, a DeD state, how
  many people, being watched, the place). Each condition can be turned around with "not".
- Custom kinks appear in the Kinks tab with the badge "Custom", and in SeverActions' kinks tab when it is installed.
- **Your own items are saved for every save.** You can also share them as packs: JSON files in
  `Data/SKSE/Plugins/DeD/DirtyTalk/`. Pack items are read-only; **Copy to my own** makes an editable copy.
- Text with an age word is refused ("Not saved: Dirty Talk is for adults only.").

#### Talk in scenes

- **Fill the silences** (on): when nobody has spoken for a few seconds in a scene, someone there or watching speaks up. It
  never talks over another line. **Silence before someone speaks (s)** is 3.
- **Who speaks:** the people in the scene first, by turns. Onlookers with a stake (a cheated-on spouse, family, an enemy)
  come next; **Onlookers speak every Nth line (0 = never)** is 4. In a crowded room, not everybody says something.
- **Your turn:** with **The LLM speaks for the player in scenes** off (the default), the talk pauses briefly for you to speak
  or type. On, the AI writes your character's lines and you take turns with the others.
- **One last line when a scene ends** (on): after an orgasm, the one who came last says one more thing.
- **Scene phases** (on): scenes move through an opening, a build and a peak, read from the scene itself: in SexLab, its
  first, middle and climax or last stages; in OStim, arousal and the first position change. A phase holds a few seconds
  before it changes, so stepping back and forth between stages does not throw it. An orgasm mid-scene is reacted to; the
  talk does not treat the scene as over until it ends.
- **Narrate the scene:** **Off** (default), **Woven into lines** or **Narrator turns** (a narrator describes the scene every
  few turns; **Narrate every Nth turn** is 6).

**Taking over the scene's talk.** OStimNet and SkyrimNet SexLab narrate scenes too, and the more they talk, the less room
Dirty Talk has. These settings in **Talk in scenes** let Dirty Talk run the talk instead. They use the other mod's own
switch, act only during scenes Dirty Talk runs, and put your setting back afterwards.
- **Mute OStimNet's comments in scenes** (off): Dirty Talk decides who speaks. With **React to scene events** (on), someone
  reacts as the scene starts, when the position changes and when someone comes, so you lose nothing OStimNet used to say.
- **Pause SexLab narration's silence nudge in scenes** (off): SkyrimNet SexLab's silence seconds are set to 0 while the scene
  runs and restored when it ends.
- **Dirty Talk leads the scene's talk** (off): SkyrimNet's own queued follow-up lines are cleared so Dirty Talk's rotation
  decides who speaks next (an answer to you is kept).
- **Steer SkyrimNet's choice of speaker** (on): tells SkyrimNet that the people in the scene are the main voices.

#### Approaches

Approaches are **off by default**. Turn on **Approaches** in the **Approaches** settings group. Approaches need SkyrimNet's
decision model to be set up.

**What happens.** Every 15 seconds Dirty Talk looks for someone aroused enough (**Arousal needed to approach**, 60) within
20 m of you. It scores the pairs: a romance tie, family with the Incest kink, friends, a tattoo or cum on the target all
count. Enemies, a Rapist / Rape victim tie and family without the Incest kink never pair. The AI then decides whether this
person really does this, here, now. If yes:
1. **The walk-over:** they walk to the one they want, and the narrator describes it (**Narrate the walk-over**, on). If they
   stop getting closer, they are moved in front of them once. Once there, anything said or narrated on the way finishes
   before the opening move. NPCs stand still once together; you are never held.
2. **The opening move:** a line in their own words, with a gesture to match when Baka or GS Poses are installed: a sexy
   dance, a pose, an explicit gesture, a hug, a flirt, a grope, a spank.
3. **The answer:** the one approached says yes or no in their own voice. If you are the one approached, just answer in chat
   or by voice (**Your time to answer (s)**, 8). Say nothing and they ask once more. Or turn on **Answer with a popup**:
   **Accept the attentions**, **Reject the imprudent advance** or **Reject silently** (no words, it just ends).
4. **A yes:** some foreplay (a kiss, a hug, a grope, a dance), then the scene starts through SkyrimNet SexLab or OStimNet when
   installed, otherwise SexLab or OStim directly (**Approach scenes use**: Automatic (SexLab first), SexLab or OStim). A
   blowjob or riding gesture, or an Oral, Anal or Breeding kink, picks the kind of scene. If you are in it, a popup offers
   that scene or the usual scene popup.
5. **A no:** they take it in their own way, or try once more another way (**Tries before taking no for an answer**, 2). With
   **Forced actions after a no** on, an NPC may force a Baka action instead (Baka's own settings still apply). Someone who
   turned another down stays cool toward them for a while.

**Approaching someone yourself.** Open Dirty Talk on them, tab **Approach**, **Approach them myself** (you must be within
6 m), then close the menu. Popups lead you through it:
- **How do you approach them?** **Take them by force...** (see below), **Words only**, or one of the opening moves you can use (Baka and GS Poses ones). You get the
  moves of your own sex; **Every opener for you** (group **Approaches: methods**) lists them all.
- **Seduction** (**Seduction when you approach**, on): after your opening move you and they talk for a few lines each
  (**Seduction lines each**, 3), then they decide. **How hard to win over** (Always yes / Easy / **Maybe** / Hard to get /
  Never) is a suggestion to the one deciding, not a rule.
- **They say yes:** **Straight to it**, or pick the foreplay.
- **They say no:** **Accept the refusal**, **Try again, another way**, or **Force it:** one of the forced actions. At the last
  refusal you can still pick **Force the issue (struggle)** (an NPC target, with Baka installed): win and they go into Baka's
  downed state; lose and they shake you off ("<name> is not interested and shakes you off.") and answer you in their own
  words.
- **The LLM speaks for you when you approach** (on) writes your character's lines; turn it off to speak for yourself. **The
  LLM speaks for you when approached** (off) does the same when you are the one approached.

**Other ways to start one.** On the **Approach** tab, **Have them approach me now** sends that character to you. The Director
has an **Approach** action under **Dirty Talk**: pick who approaches whom, NPCs included. Approaches you order skip the
cooldowns and the arousal check, but the bond rules still apply. If an order is refused because someone is already in an
approach, the message says who; **Reset all approaches** on the **Approach** tab stops every approach and undoes its
effects, so you can start again. Your own order also replaces an NPC's approach on you.

**Taking someone by force.** A rougher variant, for you and, if you allow it, for NPCs.
- **You:** the opener popup starts with **Take them by force...** (an NPC target, Baka installed). Pick how: Struggle, Choke hold,
  Grope from behind, Forced kiss, or Drugged food. Win, and Baka's escalate window follows (its downed choices). If they
  break free, they react in their own way and stay wary of you for a while. A forced kiss or grope they do not escape leads
  to a rough scene. Someone with the Consensual non-consent or Submissive kink reacts in kind, and sheds no tears.
- **NPCs:** **NPCs may take someone by force** is **off by default** (group **Approaches: by force**). On, a very aroused
  character (**Arousal needed to take someone by force**, 85) who has the Dominant kink or feels stronger than someone may
  grab them instead of flirting. **Where it may happen**: Never in public / **Where no guard is near** / Anywhere. Drugged
  food is only used where food is at hand (an inn, a hall, a home). Who "feels stronger" comes from DeD's new dominance
  score (see the Framework section).
- **When you are the target,** Baka's own setting for actions on you decides; Dirty Talk shows the same setting as **Baka
  actions on you (Baka's setting)**, and changing it there changes it in Baka too. On **Ask**, a popup says "<name> grabs
  for you!": **Struggle**, **Submit** or **Shove them off**.
- **Wary afterwards (min)** (60): after breaking free, the target stays wary and the same two wait this long. **Witnesses step
  in** and **Guards treat it as assault** (a bounty for you; a guard confronts an NPC) are both off by default.

**Who with whom, and how often.**
- **NPCs may approach you:** Off / Ask first (a popup before they walk over) / **On**.
- **Who with whom:** Anything goes / Opposite sex only / Same sex only / Only women are approached / Only men approach.
- **Approaches: who** has ticks for who can approach and who can be approached (companions, other NPCs, men, women). By
  default companions and NPCs may approach **you**; NPC-to-NPC approaches are off until you tick "Who can be approached:
  companions" or "other NPCs". **Onlookers react** (on) lets people nearby notice one NPC making a pass at another.
- NPCs also follow GS Poses' and Baka's own who-does-what settings. You can use every move.
- **Cooldowns** (real time): **Between approaches (min)** 5, **Same approacher again after (min)** 30, **Same pair again
  after (min)** 10. **Approaches at once** is 1 (up to 3).
- **Approaches: methods** has a toggle for every move Baka and GS Poses offer, so you can switch single ones off.

**Keeping the approach on track** (all on by default):
- **Approaches with you take the conversation:** the talk going on stops and other people's follow-up lines are dropped, so
  the approach plays out. NPC-to-NPC approaches are never affected.
- **No other scenes during approaches:** the two people cannot be pulled into another SkyrimNet SexLab scene until the
  approach starts its own.
- **Quiet other modules during approaches:** Baka's and GS Poses' own reactions hold back; the two people talk about what
  happens instead.
- Walk away from an NPC's advance and it counts as a no. A save made mid-approach lets the held NPCs go at the next load.

#### Popups

- **Every Dirty Talk choice** opens on a DeD-styled popup page (the same look as the DeD menu). Arrows and Enter, or the
  number keys, pick; Escape backs out. Long lists scroll. The game's own message box is only used if the page cannot open.
- **Stuck controls after a load:** if a save loads with the menu, activate and camera keys dead (older test builds could
  leave them so after a save made during a popup), Dirty Talk turns them back on 30 seconds after the load and says so:
  "DeD: your controls were stuck after the load and have been restored."

#### Requirements and other mods

- **Needs:** DeD's core install, SkyrimNet, and SexLab or OStim. Approaches need SkyrimNet's decision model.
- **Works with, if installed** (none of them is required):
  - **OSL Aroused** or **SL Aroused NG:** arousal on the card and for approaches. Without one, every card says "barely
    aroused" and NPCs never become aroused enough to approach on their own (ordered approaches still work).
  - **SeverActions:** kinks and Sexual Behavior traits in character bios, both ways.
  - **SexLab P+:** its sexuality counts as a character's orientation unless one is set.
  - **SkyrimNet SexLab** and **OStimNet:** approach scenes start through them; the take-over settings mute or pause their
    narration during scenes.
  - **Baka Interactions:** hugs, kisses, gropes, spanks and the forced actions for approaches; Force the issue; taking
    someone by force.
  - **GS Poses:** dances, poses and explicit gestures for approaches.
  - **The other DeD modules** (Cum, FHU Inflation, DeD Defeat, SlaveTats, Baka): their states show on the card as facts.
  - **Fertility Mode:** the Ovulation element.
- **No other DeD module needs Dirty Talk, and Dirty Talk needs none of them.** Without Baka or GS Poses, approaches are words
  only.
- **Dirty Talk on** (the first settings group) switches the whole module off and on. Your kinks and tags are kept.

#### Getting started with Dirty Talk

1. Run the installer and tick **DeD Dirty Talk**.
2. Load a save. Open the DeD menu on a companion and pick **Dirty Talk**. The **Relationships** tab already shows the game's
   family and romance ties. Add one of your own if you like.
3. Look at the **Cue card** tab: with no scene running it shows a sample card. Give them a kink in **Kinks** and watch the
   sample change.
4. Start a scene with them, with someone else nearby. Let it go quiet and listen: someone will speak up. Tap the DeD menu
   key during the scene to see the real card.
5. For approaches, start with **Approach them myself** on the **Approach** tab, or **Have them approach me now**. When you
   like how they play, turn on **Approaches** in the settings and let them happen by themselves.
6. If OStimNet or SkyrimNet SexLab talk over everything, try **Mute OStimNet's comments in scenes** or **Pause SexLab
   narration's silence nudge in scenes**.


### Baka Interactions

**Stripped clothes are held (new)**
- When someone strips **you**, your clothes go into a holding chest, out of your reach, held by the one who stripped you.
  You can no longer just put them back on. Devious Devices items and items marked "no strip" are never taken.
- You get them back in your pack when:
  - the one holding them gives them back. They have a new action, **Allow to dress**, which they can use once the shortest
    hold has passed. Ask them for your clothes; the AI decides whether they agree.
  - your DeD Defeat down ends,
  - the longest hold has passed, or
  - you press **EMERGENCY: return my clothes** (in the MCM's Settings page, or the DeD menu's Settings, Framework group). Use
    it if nothing else gives them back.
  A note says "Your clothes are back in your pack." when they return.
- When **you** strip someone, they stay stripped until you give their clothes back: **Allow to dress** on the downed menu's
  Down tab while they are down, or on the **Affection** tab of the DeD menu once they are up. Turn on **Your Strips Follow
  the Same Rules** if you want them to get their clothes back when their down ends, or after the longest hold, as NPCs'
  strips do.
- When an NPC strips another NPC, the victim gets their clothes back when the down ends, or after the longest hold.
- Settings, in the DeD menu under Baka Interactions > **Stripped Clothes**: **Shortest Hold** (0-300 seconds, 30 by
  default), **Longest Hold** (1-60 minutes, 5 by default), **Your Strips Follow the Same Rules** (off by default).

**The interaction wheel (new)**
- A wheel for Baka actions, like the GS Poses pose ring. It has no key until you set one: **Interaction wheel** in the MCM
  (Settings > Keys), or in the DeD menu under Settings > **Hotkeys**.
- Look at someone and press the key. First pick **What kind?** (Affection, Forced or Sexual, the same tabs as the menu's
  Interact page), then **Which one?**. Press the key again or click to confirm the slice under the cursor. The centre or
  Escape goes back.
- A pick runs exactly as if you chose it from the DeD menu, with all of Baka's usual checks.
- When the wheel does not fit, the key opens the usual DeD menu instead: nobody in front of you, you are in a sex scene, or
  the target is dead, bleeding out, a creature, in a scene, fighting you, or downed or tied up.

**Tied victims**
- **Take Them:** when a downed victim is tied, the downed menu offers **Take Them**, which goes straight to the scene with no
  choke first. **Choke Down** is greyed out with "They are tied - use Take Them".
- You can now act on a victim another aggressor tied, once that aggressor is idle. An aggressor can also tie up its own
  downed victim (this was refused before).

**The DeD menu in a sex scene**
- Tap the **Open DeD** key during a sex scene: the DeD menu opens, paused, on the partner you are looking at (or the first
  partner). Settings can be changed there.
- Hold the same key: the spank ring opens. Release on a name to spank them.
- The power button (your Shout key) does the same in a sex scene, because SexLab locks powers during scenes. Outside a scene
  it works as before.
- The DeD power in a sex scene now opens the DeD menu as well (in 0.6.7 it opened the spank ring). The spank key itself is
  unchanged: tap for the next partner, hold for the ring.

**Mephala and Molag Bal modes:** hover the mode buttons at the foot of the DeD menu for a short description of each mode.

### GS Poses
- The pose ring has a new look: sapphire and silver, with an ornate frame. It works as before.
- Sanguine Mode (Muse) and Sheogorath Mode (T3): hover their buttons at the foot of the DeD menu for a short description.
- GS poses can be opening moves in Dirty Talk approaches.

### SlaveTats
- A tied captive counts as bound: you can tattoo them without their agreement.

### DeD Defeat
- **"Where do you come to?"** (when Defeat is set to ask) now shows on the new DeD choice card: **Where I fell** or
  **Somewhere safer**. Escape picks Somewhere safer.
- The end of a down gives back clothes that were taken from you (see Baka Interactions).

### Cum and FHU Inflation
- No changes of their own; their states now show on Dirty Talk's cue card.

### The Framework and the DeD menu

**The DeD choice card (new)**
- DeD's questions no longer use the game's small message box, which cut long options off. They open a card styled like the
  DeD menu: its fonts and colours, long labels wrap, and the text grows with your screen size. The game pauses while it is
  open.
- It is used for the **Ask first** question ("<name> wants to ..." **Allow** / **Refuse** / **Refuse silently**) and DeD
  Defeat's "Where do you come to?"; Dirty Talk's popups use the same look.
- Keys: Up / Down (or W / S), Home / End, Enter or Space to pick, 1-9 to pick directly. Escape picks the last button (for Ask
  first, Refuse silently).
- If the DeD menu is open at that moment, or Magelight is missing, the game's message box shows as before.

**The wheels:** all three wheels share a new ornate frame: the GS pose ring in sapphire and silver, the Baka interaction
wheel and the spank ring in dark red and antique gold.

**Settings**
- A setting whose choices have long names now puts its buttons under its text, so the text no longer runs under them.
- **Dominance** (Settings, folded): DeD can work out who feels stronger than whom from rank, level, fighting style, traits
  and the moment. Turn **Use the dominance score** off to let the AI judge from the bios alone. The other rows set how much
  each part counts. For now only Dirty Talk uses it (who may take someone by force).

### VR
- **VR camera fix (new installer option):** paired animations pin your body in place, and in VR that can make the camera
  spin. **VR camera fix (VRSceneBridge, by UniteK)** locks your view to your body during those scenes. Skyrim VR only: leave
  it off in flat Skyrim, and leave it off if you already use a camera spin fix. It needs Skyrim VR 1.4.15, SKSEVR and VRIK,
  and it stays out of SexLab and OStim scenes. F8 switches it off if something goes wrong; F7 toggles the head tilt. It is
  GPL-3.0; its source is in the archive under `fomod/vr`.

### Fixes
- **Stripped clothes:** a stripped player could dress again at once, and a later strip then refused with "already
  stripped".
- **Tied victims:** your actions on a victim another aggressor had tied were refused; an aggressor could not tie its own
  downed victim.
- **The power button in a sex scene** did nothing (SexLab locks powers in scenes). It now opens the DeD menu.
- **Settings text** no longer runs under its buttons on rows with long choices.
- **Popups** no longer cut long options off (the new choice card).

### Known limits / not yet tested
- **Taking someone by force is new and untested.** For now an NPC who takes someone by force decides with the ordinary
  approach prompt, and the lines are the ordinary ones; its own words (a menacing narrator, the target's reaction, the
  onlookers' alarm) come next. **Submit** goes straight to the scene. A guard who sees an NPC do it only confronts them in
  words.
- **Force the issue**, the stripped-clothes hold and the VR camera fix have not been tested in game yet.
- **New since the last test round, not yet tested:** the Sexual behavior tab and its random traits, approaches by
  orientation, the card's kink changes, phases from SexLab stages, Reset all approaches and the walk-over changes.
- **The facts from other DeD modules** (tied, on the ground, spanked, cum marks, inflation) never reached the card in earlier
  test builds. That is fixed in this build but not yet tested in game.
- **SexLab scenes** have had less testing of the talk than OStim scenes. Scene-event reactions (start, position change,
  orgasm) are OStim only; in SexLab scenes SkyrimNet SexLab keeps voicing those itself.
- **With several narrating mods,** Dirty Talk gets fewer turns unless you turn on the take-over settings.
- **"No other scenes during approaches"** stops the two people from starting a SkyrimNet SexLab scene themselves, but not a
  third person starting one with them, and it does not cover OStimNet.
- **Woven narration:** some voices may read the narration's asterisks aloud.
- **SkyrimNet with the Prisma UI host** has not been checked with the turn pauses.
- **Kinks written to SeverActions** stay in the SeverActions bio (they are meant to). A kink that SeverActions applies on
  every save, or by faction, comes back after you remove it here.
- **A custom kink you delete** stays on characters until the next game start.
- **The wording** of new menus, popups and prompts is still being tuned during testing.

### Upgrading
- Run the installer again and choose **Replace**.
- **DeD Dirty Talk** is a new installer option. It needs no other DeD module, and none needs it.
- New installer group **VR** with one option, **VR camera fix (VRSceneBridge, by UniteK)**. Off by default; tick it only on
  Skyrim VR without another camera spin fix.
- No new plugins. SkyrimNet_BakaIntegration.esp gains one record (the clothes holding chest).
- Saves carry over.

### Credits
- **UniteK** for VRSceneBridge, the VR camera fix, shipped unchanged with its GPL-3.0 source.
- **unitek1** for the partial VR integration (DeD Defeat on Skyrim VR and the VR load-crash fix).
- **The StruggleLab authors** for the button-mash struggle and its HUD, used with their permission (MIT).

**Bug reports:** please attach `DeDDirtyTalk.log` and `DeDService.log` (in `Documents\My Games\Skyrim Special
Edition\SKSE\`), `DeDDowned.log`, `Papyrus.0.log`, and SkyrimNet's logs for anything Dirty Talk.

## v0.6.7 — Director's Cut

Tell anyone nearby what to do, and they do it: Director Mode puts the scene in your hands. DeD is also cut into cleaner
modules, DeD Defeat learns who may do what to whom, VR players can be defeated too, and a long list of fixes keeps the
script engine calm.
**Upgrading:** run the installer again and choose **Replace**. There is a new installer option (**Cum**) and three new small
plugins (**DeD_Cum.esp**, **DeD_FHU.esp**, **DeD_SlaveTats.esp**, ESL-flagged, installed with their modules): make sure they
are enabled in your plugin list. Saves carry over; a module arms itself on the first load.

**Director Mode**
- **Direct any action:** open the DeD menu's **Director** (the button at the foot of the menu, or its own key in the MCM's DeD
  keys) and pick an action, who does it, to whom, and why. The one who acts gets the thought behind it, then does it. Baka
  Interactions, GS Poses and SlaveTats actions are listed, sorted into categories.
- **The Director overrules settings** where it can (distance, combat, the target-sex filter, cooldowns, "NPCs May Target
  You": your direction is the consent). When something still stops an action, a message names it, for example "Director: Ronja
  can't do that: someone is busy with another Baka action."
- **Knock down first:** an action that needs a downed target can knock the target down first (on by default), and **Knock
  Down** puts anyone on the ground for a short while. Only directed actions reach someone knocked down this way.
  **Include downed actions** shows the actions for downed targets.
- **Ask to Tattoo** (SlaveTats) is a Director action too.

**Asking first**
- **"NPCs May Target You" has a middle level, Ask first:** NPCs may choose you, and a box asks you before each action starts:
  **Allow**, **Refuse** (you say no, and they hear it) or **Refuse silently**. Every module uses the same box.
- **Ask to tattoo and Agree to tattoo** (SlaveTats) are now two separate actions. Someone who asks to tattoo you gets the box
  first, every time; someone you ask agrees in their own words, and their tattoo menu opens. Someone you ask from the menu no
  longer opens it twice.
- **No SexLab requests in the middle of an action:** for 15 seconds after a Baka action starts, the two people in it can't pick
  a SkyrimNet-SexLab Integration sex start (or its punish, comfort or undress actions) as a reaction. Setting **Hold SexLab
  Starts** (Baka Interactions > General, on by default); turn it off if it gets in the way.

**DeD Defeat**
- **Who with whom:** new settings decide, by sex, who may do what to whom after a fight: those who beat you to you and your
  companions, your companions to beaten enemies, and anyone to a beaten enemy, for each kind of act (such as sex, groping,
  tying up or selling). What you do yourself is never limited.
- **VR:** DeD Defeat now runs on Skyrim VR 1.4.15 (thanks to **unitek1** for the port; not yet tested in-house, reports
  welcome).
- **The button mash:** a struggle can be a button mash instead of the flash game (LT / RT on a gamepad, A / D on the
  keyboard), automatic when you play with a gamepad. Setting **Struggle Game**. From **StruggleLab**, with its authors'
  permission (MIT).
- **Level scaling:** struggles are easier against a weaker opponent and harder against a stronger one (setting **Level
  Scaling**, 0-200 %).
- **SkyrimNet Slave Auction:** a sale can take you, or a beaten companion, to the slave auction when that mod is installed
  (settings **Where they sell you** and **Where companions go**). Follower Slavery Mod sales are known to the people involved
  (triggers, and optional bio updates).
- **Creatures:** creatures that beat you may start scenes when creature scenes are installed (on by default); with no
  struggle animation for that creature, the struggle runs without one. The wait after a creature defeat counts only quiet time.
- **Lingering harm never kills after a down:** poisons, damage over time from spells and enchantments, and harmful foods can no
  longer kill you or your companions once the fight has ended in a down.

**Everything else**
- **The DeD power in a sex scene** opens the spank ring: click a partner to spank them; click the middle or press Escape to
  cancel.
- **OStim:** a finish fills and marks even when the last animation was a climax idle; DeD's self-test no longer makes
  OStimNet narrate a climax at the start of the next scene.
- **Tattoos chosen by the AI** work again (the list of designs never reached it), and when SlaveTats refuses a design, up to
  three others are tried.
- **A kiss with you in first person** switches to third person; the camera stays yours.
- **Hotkeys from the DeD menu:** the menu's Settings have a Hotkeys group (the menu, spank, pose ring and Director keys).
- **Every Daedric mode** (Sanguine, Sheogorath, Mephala, Molag Bal) now defaults to one action opportunity every 60 seconds.
  Saves keep a slider you moved.
- **Script engine load:** the tattoo marks lookup, the nearby furniture lookup and the state reads no longer pile up in the
  script engine ("VM overstressed" reports). GS Poses' calm can no longer get stuck on someone.
- **Cleaner modules:** Cum, FHU Inflation and SlaveTats each run from their own plugin and install and uninstall on their own;
  nothing requires another module.
- **The in-game self-test** (MCM) checks more of the framework and every installed module.

Please send `DeDDowned.log`, `DeDService.log` and `Papyrus.0.log` with any bug report.

## v0.6.6 — Consent and Constraint

Ask before you ink, or don't need to: tattoos by request or by restraint, a drugged meal nobody sees coming, and a way past DeD
Defeat's lock when another defeat mod is only installed, not running.
**Upgrading:** run the installer again and choose **Replace**. No new installer options; nothing to redo in a save.

- **Ask to tattoo** (SlaveTats): open the DeD menu on someone who has not agreed to be tattooed and the Tattoo tab offers
  **Ask to tattoo**. They decide for themselves, from who they are and how they feel about you; a refusal is remembered the next
  time you ask. A yes opens their tattoo menu at once. This uses SkyrimNet's decision model; without one set up, the question is
  put to them in conversation and they can still agree there.
- **The tattoo menu opens by itself** when someone agrees to be tattooed (asked from the menu or in conversation), on their own
  Tattoo tab.
- **Tattoo by force on bound arms** (SlaveTats): someone whose arms are restrained (a Devious Devices armbinder, yoke, straitjacket
  and the like, or tied up by DeD) cannot stop you, so you can tattoo them without asking. The menu shows "forced: arms bound", and
  those nearby react to how the mark got there. Thanks to the user who suggested it.
- **The tattoo preview on others** shows them undressed from the start (it showed their clothes until Undress was switched off and
  on again).
- **Drug Food is covert** (Baka Interactions): nobody hears that the food was drugged, the person who eats it included. They only see
  someone share a bite to eat, and then that person suddenly feels woozy and is losing control of their body.
- **DeD Defeat and other defeat mods:** with SexLab Defeat, ODefeat or Naked Defeat installed, DeD Defeat still locks itself off,
  because two defeat mods running at once break each other. If that mod is installed but switched off in its own menu, DeD Defeat's
  settings (Downed instead of killed) now offer an override for it (for example **"Override: ignore SexLab Defeat"**), shown only
  while that mod is installed. Turn it on only
  when the other mod is really off: with both active, things will break.

Please send `DeDDowned.log`, `DeDService.log` and `Papyrus.0.log` with any bug report.

## v0.6.5 — Strings Attached

Ropes that matter in DeD Defeat (struggle free, or face more turns and a sale), new rings for spanking and posing, a hand-off to
Diary of Mine, and optional mods that no longer take whole scripts down with them when they are missing.
**Upgrading:** run the installer again and choose **Replace**. No new installer options; nothing to redo in a save.

- **Missing optional mods no longer break whole scripts.** Without SexLab, an arousal mod, OCum or Fill Her Up, parts of Cum v2, Fill
  Her Up v2 and Baka Interactions could stop working altogether. Each optional mod is now handled in a small script of its own, so only
  that mod's features go missing. If you saw "Decorator 'get_ded_encounter_role' not found" without an arousal mod installed, please try
  again and send `Papyrus.0.log` if it is still there.
- **Spanking in scenes with more than two people** (Baka Interactions): the spank key now works in any scene.
  - **Tap** spanks the next partner in turn.
  - **Hold** opens a ring of everyone's names around the screen centre: move toward a name and let go, or click it. "You" has
    someone spank you. The middle, Escape or a click outside cancels.
  - The "Spank who?" menu from the DeD power picks people again (it did nothing before in some scenes).
- **The pose ring** (GS Poses): a new key in the DeD MCM (Keys, **Pose ring**, unbound by default; **Unbind** clears it). Press it
  to pick who (the person under your crosshair first, you, or someone nearby), then the kind of pose, then the pose itself; press the
  key again to confirm. The centre or Escape goes back. The game pauses while the ring is open. Poses your gender settings would refuse
  are greyed out.
- **GS Poses:** the text SkyrimNet gets for a pose now describes what the character does, without framing it as "a pose held for
  show". A dance reads as a dance, a slump on the ground can read as exhaustion. The stop lines are shorter and fit the kind of pose.
- **DeD Defeat - Tie up with a way out:**
  - **"Tie up"** (What victors may do, default Rarely) is a real outcome now: the victor binds the person hand and foot.
  - Tied yourself, you cannot move or fight. **Tap your strafe keys in turn** (A and D by default, or the left stick) to work the
    knots loose: the two keys show on screen and light up in the rhythm, with a bar for how loose the knots are. A victor who
    catches you at it may taunt you, pull the knots tight again, or take you again.
  - **Bound means more to come.** When the victors are through with you and you are still tied, they take extra turns with you
    and your companions: one each, at least three and at most six in all, from the usual outcomes.
  - **A sale starts with ropes.** A victor who means to sell you ("Sell into slavery") or take a companion as a slave ties them up
    first and says so. The encounter goes on meanwhile, and you have **Time before a sale** (default 2 minutes) to get loose: the
    time left shows on screen under the knots. Get loose in time and the sale is off; otherwise you, or your companion, are taken.
  - **Left bound:** after their last turn, if you are still tied and nobody sold you, everything fades after **Left bound**
    (default 3 minutes) unless you get loose first.
  - **Loose while a victor is near:** they may tie you again, once; otherwise the fight starts again. The knots give by themselves
    after **Longest time bound** (default 4 game hours).
  - **Never** turns it off completely and frees anyone tied at once. **"Tying up is spoken"** (Spoken lines) switches the victor's
    lines.
- **No children in encounters.** DeD Defeat and Baka Interactions never pick a child as a victor, target or scene partner, at any step.
- **Estrus brood** (Baka Interactions): Estrus Chaurus brood and hatchlings are never put into Baka's scenes, struggles or escalations.
  For now this includes grown pets too, until DeD's own Estrus support arrives.
- **Diary of Mine** (optional, new): with DOM installed and DeD Defeat on, the downed menu offers **"Enslave [DOM]"** for a beaten
  enemy. DeD lets go of them and hands them to DOM's own capture, so what happens next is DOM's: usually a slave copy of the person,
  managed in DOM. Not offered for followers, essential or protected people, or anyone DOM already owns. If DOM cannot take them, they
  stay down. DeD also keeps out of DOM's way: it lets go of anyone DOM's own "Abduct" takes, does not catch DOM's killing blows, and leaves
  DOM's slaves out of its defeats (never downed by DeD, never a victor). **This was built without DOM in our test game. Please report how it goes** (DeD's
  `DeDDowned.log` and DOM's own logs).
- **The Downed test** (DeD MCM) no longer counts time the game stood paused, so a pause mid-test does not fail a step.

## v0.6.4 — Keeping Time

A fix release for 0.6.3. **Upgrading:** run the installer again and choose **Replace**, not Merge. Baka's actions now install with
the Baka Interactions option, and a merge would leave old copies behind.

- **"Decorator 'get_ded_encounter_role' not found":** DeDService.dll now registers it when the game starts, before any save
  loads. It no longer depends on Baka's plugin, and a newly met NPC gets an answer at once. Without the Baka Interactions
  option, SkyrimNet is no longer offered Baka actions that cannot run. If you still see the message on 0.6.4, please send
  `SkyrimNet.log`, `DeDService.log` and `Papyrus.0.log`.
- **Timers count play time only.** Cum v2, Fill Her Up v2 and DeD's background timers no longer run on while a menu
  pauses the game or while it stands still in the background.
- **Cum v2:**
  - Its regular upkeep could fail to run at all (a mismatch of upper and lower case); fixed.
  - **"Cum Lasts Overrides Decal Timers"** (on by default): decals stay for as long as Cum Lasts says, whatever the timers of
    OCum and SexLab P+ say. Off: their timers decide.
  - **"Draw Decals OCum Skips"** (on by default): when OCum is set not to show vaginal and anal finishes on the body, DeD
    draws them with OCum's decals. Off: OCum's setting decides. If OCum's cum decals are switched off
    altogether, DeD draws none.
- **Spank marks fade** (Baka Interactions): each character has their own clock in game time, so waiting and sleeping count in
  full and loading a save no longer holds it up. The redness goes down every half game hour until the mark comes off: about
  8 hours for a heavy spanking with the default Hours Per Stage, up to 12 if it goes on. Marks an older DeD version left on
  for good fade too, once the character is near; tattoos applied any other way are not touched. Tears use the same clock.
- **Fill Her Up v2:**
  - A fill text that starts with the character's name no longer repeats itself hundreds of times in SkyrimNet's prompts. The
    same replace bug is fixed in Baka Interactions and GS Poses.
  - In OStim scenes the fill cue comes 8 seconds later, so OStimNet's clean-up after a climax does not delete it.
- **DeD Defeat:**
  - A companion who goes down during an encounter joins it: held, a possible target, and brought along at the end.
  - Waiting winners keep their distance in a ring instead of walking into a running scene.
  - New setting **"Fellows help their own up"** (What victors may do, default Sometimes): a waiting winner may help one of
    their own beaten side back up. The one helped up stays and watches too.

## v0.6.3 — Back on Your Feet

DeD Downed is renamed **DeD Defeat** in everything you see (the files and your saves keep working as before).

- **Persistent pacification fixed.** Baka made every scene's attacker an ally of its victim and a DeD defeat never undid
  it, so enemies stayed peaceful toward you and your companions for good. With DeD Defeat active, scenes no longer make
  that link (a Baka capture still does, until Release, Help Up or Panic Reset); without it, the link is recorded and
  undone when the down ends. A companion's leftover scene hold (unseen, unwilling to fight) now ends with her down. Saves
  already affected are cleaned up at every load (bandits who stood down and joined you after a Help Up are kept).
- **Free camera while down** (on by default): TFC and photo modes open while you are down; you stay down and the
  encounter goes on. **"DeD turns the camera"** (off by default): DeD's own camera turning, now optional; Cinemacam's
  camera is borrowed only with it on, and never during your scenes.
- **Hold Jump to break free** (on by default): Jump held 10 seconds while down gets you and your downed companions up
  (half health after a defeat; a Baka down keeps your health) and ends the encounter. Not during scenes or struggles.
- **Panic Reset** ends a running encounter outright: no up-and-down stumbling, no fade, no move.
- **The end of a defeat:** you stay down through the linger and the fade (no more getting attacked a second before it);
  the fade waits for any scene you or a companion is in; a paused game no longer runs the encounter's clocks.
- **The winners** stay close and watch - mostly you, some your downed companions. A third party now has to actually
  strike a winner to interrupt, and the party never gets up among living winners; the most winners in an encounter is a
  setting (default 6); sell and enslave always come last.
- **Quicker encounter scenes** (x2 by default) through SkyrimNet SexLab's enjoyment, only while the scene runs; a scene
  you are in keeps your own pace unless "Quicker scenes with you in them" is on.
- **Baka downs** keep the health you had; a hostile's blow during one turns it into a defeat.
- **Other defeat mods:** with SexLab Defeat, ODefeat or Naked Defeat installed, DeD Defeat catches no killing blows and
  shows a message when you go down.
- **Fixes:** the Wounded penalty can no longer kill you at the get-up; the mouse look's up / down; the robbery report as a
  scrolling list; "Where you come to" after a defeat (where you fell, asked, or somewhere safer).

## v0.6.2 — Who Did This?

- **While downed.** The crawl works (DeD drives the vanilla bleedout locomotion from your input, with wall and ground
  checks). The camera turns from the first frame of a down; third person while down, the first-person graph and
  controls restored after defeats and respawns. A re-down right after a get-up waits for the get-up (no stand-fall
  loop); a re-pose loop is capped and holds the actor in place.
- **The encounter.** A robbery is folded into the robber's own turn; a turn ends 6 s after Baka reports the outcome
  done; a quiet turn gets one gloat line (new trigger `ded_downed_gloat`, switch "speak.gloat"). Encounter tattoos and
  makeup prefer the face and body, and the line names the design. "Companions as targets" (default 30%) sets the least
  share of the target roll for downed companions; a target already taken is weighted down. "Companions win a struggle"
  (default 15%) sets a downed non-player victim's chance to break free of a winner's grapple (Baka's general NPC escape
  chance is unchanged elsewhere).
- **Defeat ownership.** A defeat's kind is decided once: a party defeat (a lethal blow, a surrender), a Baka down (no
  fight going on: no encounter, Baka's options; a hostile's blow upgrades it) or another mod's down. The encounter holds
  its roster: a stand-up DeD did not make puts the party back down. Brawls (the brawl quest, or unarmed and not hostile)
  are left to the game.
- **Enemies.** Actors that attack through their aggression without faction hostility (slaver-mod bandits) count as
  enemies: in the fight check, the Baka-down upgrade and a third party's takeover.
- **Third parties.** Someone fighting the winners interrupts the encounter: the winners break off, the party stays
  down for the hold time. Hostile newcomers who win take over as the winners; friendly ones rescue the party (up, hurt).
  A robber who dies in the interruption gives the goods back.
- **Companions.** The encounter waits while a companion still fights (to 6000 units); at a down the enemies on that
  person are handed to a companion still up. A downed companion's own potion is refused; one you give heals visibly
  and 30% health gets them up. After a won fight, "Companions act on beaten enemies" (one decision per companion) may
  have them act on and loot downed enemies.
- **The defeat history.** The DeD menu's DeD Downed section has a "Defeats" tab: the last 20 defeats (kept in the save):
  when, where, who beat you, who went down with you, each thing done (robbery with the gold and items, threats, strip,
  tattoo / makeup with the design and area, execute, sell, enslave, the struggle, the scene, the walk-away) and how it
  ended.
- **The Downed test.** DeD's MCM "Run Downed test": 17 automatic steps (about three minutes, quiet), the result in a
  message box and `SKSE/DeDDowned_Test.txt`.
- **The DeD menu.** The target pick skips disabled, deleted and unloaded actors; a target the power can't use opens
  your own menu instead of nothing; the power's open path checks each fact once (faster with a target); the SexLab
  scene check caches its faction. The menu no longer stays on "Gathering..." after Magelight reloads the hidden page.
  Pets and follower creatures never block the power.
- **Fixes.** Panic Reset also clears DeD Downed's holds and restraints. A Baka interaction's reply no longer releases
  a DeD encounter's captive. A potion equipped on a bleeding-out actor now applies.

## v0.6.1 — Staying Down

- **DeD Downed hardening.** The downed stay in the bleedout pose for the whole encounter (the engine's own bleedout
  state holds the pose; no stand-and-fall loop, no companions back up mid-fight, no deaths a second after a down).
  Enemies stop attacking the downed party. Death alternatives (Respawn) are handed back cleanly.
- **The struggle.** With Baka Interactions, a victim's first scene in an encounter comes after a struggle (QTE for the
  player) and a chokedown. Winning keeps you down and blocks that enemy's escalations (scene, strip, tattoo, makeup,
  execute); robbery and threats stay, and every other enemy still takes its turn before the fade.
- **Decisions.** "Least chance for each outcome" (default 20%; not applied to leaving); arousal (OSL Aroused / SexLab
  Aroused) raises the scene chance. Guards never rob and arrest instead of the fade. Creatures can down you and may pick
  a companion. Special places: stay alive and nobody moves, or regular death.
- **Spoken lines.** The winners speak (SkyrimNet direct narration) on the struggle, its result, robbery, threats,
  strip, tattoo, makeup and execute; a companion speaks on waking, or the player has a thought. Each has a switch in the
  new collapsible "Spoken lines" settings section.
- **Robbery.** A report on waking (the DeD menu's Robbed page, or once out of combat if the encounter ends without the
  fade); a thief quest with map markers (up to four; the oldest is released and fails); thieves keep the goods.
- **The "after".** A linger before the fade, one continuous image-space blackout with 3 s of black, a slow wake-up;
  the party wakes away from the victors in the same worldspace; victors leave to a camp of their kind, a bandit camp or
  a dungeon. The camera and controls are restored after the fade.
- **Companions.** Held down until the fade; a potion from the downed menu; DeD supersedes Press E to Heal Followers
  during downs and offers the same without it; a companion walks over to revive you.
- **Cum v2.** Per-actor tracking (up to 8), Cum Lasts (1-60 min of play), the SexLab decal held for the whole timer,
  removal by swimming, rain / snow (not under a roof or seated), Bathing in Skyrim, SexLab / SLACS / SkyrimNet-SexLab
  cleans; the Clean up tab and cloth wipe with animation; the NPC WipeCum action; an Extra Decal Source (OCum or a
  SlaveTats cum pack); futa sources through OStim (TNG / SoS). Fixed: DeD-drawn OCum decals on the vagina, rectum and
  butt never appeared.
- **Fill Her Up.** Per-orifice tracking, oral counted toward fullness, silent digestion and absorption, FHU's own
  maximum inflation.
- **SlaveTats.** Bathing in Skyrim dirt and cum-pack decals are not treated as tattoos.
- **Fixes.** The DeD menu opens reliably under Papyrus load.
- **Known issue.** Crawling while downed does not move you yet (the engine ignores movement in the bleedout state).

## v0.6.0 — Beaten, Not Dead

DeD Downed replaces Acheron. Includes everything from 0.5.0, which was never released on its own.

- **DeD Downed (new module).** A lethal blow can down the player, companions or anyone else instead of killing them.
  When you lose, each nearby enemy decides what to do with you and your downed companions — rob, threaten, a scene
  (alone or as a group), strip, tattoo, paint, or leave — weighted by your Never-to-Very-often setting per outcome,
  one action each or until they lose interest. Then the "after": a fade, time passes, you come to nearby, optionally
  Wounded until you sleep (an active effect). Help Up costs a health potion in a fight; real heals get anyone up;
  Execute plays a kill move for your weapon. Beaten enemies can be talked into standing down. Restraints (Devious
  Devices or listed keywords) keep a captive restrained; Baka's Tie Up holds them down for its hours. An aggressive
  scene on a beaten enemy resets their down.
- **Companions.** They fight on and may heal you back into the fight; after a win they help you up, or — if you allow
  it — decide for themselves (never an execution). Or they surrender with you.
- **The Acheron Bridge is retired.** Its plugin, scripts and content pack are gone. Acheron can stay installed but
  switched off, or be removed after the MCM's Prepare to Remove Acheron.
- **Fixes.** The leftover Acheron pacify that left people unable to fight is gone with the bridge; the MCM's Acheron
  page only shows while Acheron is installed.

## v0.5.0 — The DeD Menu (not released separately)

- **Magelight UI replaces PrismaUI.** Every menu runs on Magelight UI 1.9.0+.
- **One combined DeD menu.** The DeD Interact power (or the Open DeD key) opens one menu with a section per installed
  module, each with its own Settings tab; a status page for the cum module.
- **Tattoos and makeup.** Pick, queue and apply marks on yourself, a downed captive or a willing NPC; live preview with
  Phantasm; your own descriptions or automatic ones read from the texture, so the AI knows what a mark shows; makeup
  actions and reactions; installed packs found automatically.
- **Scenes.** Hand Off Scene Setup sends scenes through SkyrimNet-SexLab Integration or OStimNet; richer scene-start
  narration; the Spank (in a scene) key spanks your scene partner.
- **Fixes (since 0.4.2).** Mods installed after the first load are now detected; AI tattoo and display actions match
  SkyrimNet's current action format; Devious Devices NG no longer leaves you "stuck stripped" after redressing.

## v0.4.0 — the community-hardened release

Everything v0.3.0-alpha carried, made to work right — the daedric-modes overhaul, a downed-state reliability patch, and a full author's-pen text pass.

- **The daedric-modes overhaul.** Sanguine, Sheogorath, Mephala, and Molag Bal each
  decide in their own voice. Every daemon decision is two-stage: the model weighs the
  room first, then picks subject, target, and act together — with a one-line motive
  ("why this subject, this target, right now"). Subjects and targets are cast from
  live pools (recent picks stay sticky, conversation partners get priority, proximity
  matters), with a Narrative / Random selection-method choice per mode in the MCM.
- **Reaction lanes.** Each daemon moment can land four ways at once: as in-scene
  narration, as the thoughts of nearby NPCs, as words aimed at you, or as your own
  thoughts — each lane on its own MCM toggle, Baka modes and pose modes alike.
- **Narratively robust.** Off-menu action paraphrases now always resolve to a legal
  action instead of silently doing nothing, and the daemon cadences re-arm in seconds
  after refusals and misses — no more silent dead air between moments. Arousal-keyed
  disposition prompts became suggestion sets the model picks from, not mechanical
  tiers.
- **The Acheron downed-state patch.** A community-reported soft-lock, closed: downed
  NPCs who aren't part of an active escalation now get up on their own about a minute
  after the fight ends; Help Up is always available as the release valve; if Acheron
  prematurely rescues someone twice, the third rescue is accepted; witness reactions
  collapse to one short post-combat window. A panic-reset control and a README
  troubleshooting guide ship with it.
- **Fixed: pose actions were silently failing.** Every LLM-driven pose action now
  fires as intended, and refusals leave named traces.
- **Community performance fold.** Four findings from a community source-read, all
  folded: no more deadline spin while combat blocks the daemon, no debug-string
  builds on hot paths with logging off, the FHU poll guard audited, and the tattoo
  observation walk yields frames on large pools.
- **Pose cues, re-penned.** Every pose cue reads as in-story prose — a solo line when
  no one is watching, a with-an-audience line when someone is — and stop lines read
  naturally ("…no longer holds the pose").
- **EmoTears fully optional.** Baka Interactions no longer carries EmoTears4NPCs as a
  hidden master: the load-order constraint is gone, and existing saves are safe.
- **The author's-pen text pass.** Trigger and action descriptions across the whole
  package re-voiced by hand, plus typo fixes throughout.
- **New optional decal source.** SLACS 2 + SCO (Cum Overlays) — an additional
  supported cum overlay decal, picked from the MCM's Decal Source dropdown when
  present.

Safe to install over v0.3.0-alpha (no save-format changes). One-time MCM note: the
GS-mode reaction-lane toggles reset to defaults once on this version (a settings-key
rename) — re-toggle them to taste if you had changed them.

## v0.3.0-alpha — the first full release (alpha state)

The full feature arc since v0.1.0: every module shipped — in an honest alpha state: tested in-house where possible, and looking to the community for testing, feedback, and shared logs to help diagnose issues.

- **The background-daemon era (Baka Interactions).** A background daemon (Mephala / Molag Bal modes) for the
  interaction core: Mephala and Molag Bal modes let dominant NPCs escalate on their
  own initiative, on cadences you set in the MCM (tick-interval sliders, 15–240 s),
  with seeded in-character thoughts — the same pattern as the pose daemon (Sanguine Mode).
- **GS Poses: one-pass pose picking.** The Sanguine Mode consideration prompt now reads a live
  pose catalog (per-category move lists with content descriptions) and answers with
  both the pose and the exact move in one pass. The old separate pose-picker decision
  step is retired. New Sanguine / Sheogorath narration modes (toggles + tick-interval
  sliders, default off), pose narration routes, and the pose gender policy dropdown
  (female-only / curated / all-poses).
- **Cum v2 — the full system.** Applied-cum awareness rebuilt: appliance-authority
  tracking (who or what applied it — creatures included), a decal-source selection
  dropdown, ambient follow-up cues on a configurable interval, per-source firing
  modes, and LLM disposition prompts for the aftermath — how each character deals
  with (or deals with having) the cum on them. Backed by the new service DLL's
  state store, so it survives save/load cleanly.
- **FHU v2 — the full system.** Fill Her Up inflation fully narrated: swelling on
  level-up, release on level-down, creature fills, read live from FHU's per-actor
  state; ambient inflation narration on by default (first cue fires the moment a
  band is entered, then on its own interval slider), and an OStim climax driver so
  OStim scenes drive their own inflation fills without any SexLab bridge.
- **SlaveTats v2.** Force Tattoo LLM lanes: a downed-gated Apply action and a Command
  action for "mark them / brand them" intent; ambient exposure rolls narrating who
  notices the marks a character is wearing; an in-game set-picker menu; ambient cue
  interval slider.
- **The prompt layer.** DeD now ships its own character-bio and context prompt
  fragments (cum, FHU, tattoos, spank state, nearby context) plus final-instruction
  disposition prompts, so the LLM always knows what the modules have done to (and
  around) each character.
- **The Acheron cue cap.** Downed-consequence cues are capped — one at the down
  moment and two in the following minute, then a per-character quiet gate — so a
  downed victim is narrated, not narrated at.
- **The story-voice pass.** Every narration cue, ambient text, and mode-narration
  prompt re-voiced from LLM-instruction language into in-story narration: cues
  describe what happens as it happens, and the model reacts as the character would.
- **The independence audit.** Every module is presence-gated and independently
  removable; FOMOD module toggles install or remove each module's files, the
  framework-carried content layers stay installed but inert, and nothing breaks in
  any combination.
- **Safety and polish.** An absolute child boundary (no module action of any kind
  ever targets an engine-marked child); category descriptions fixed so the LLM
  routes requests to the action that can serve them; the Execute action ships
  experimental behind a configurable ask-first gate; creature-struggle fixes and the
  Execute mention phrasing folded from Oldcustard's PR #2, with thanks.
- **Removed:** the vestigial `SNBaka_Pose` category — all pose actions render under
  the unified `SNGS_Pose` category.

## v0.1.0 — initial public version

Initial public version — the mod in active development. All features shipped
through this state are included; every module is pending its polish-and-
expansion pass.

What's in this state:

- **Baka Interactions** — paired NSFW interactions through the Interact power
  (affectionate, forced, and sexual actions), an escalation system with
  resistance/struggle/submit, capture, slavery, creature escalation, an
  execute-on-downed lane (EXPERIMENTAL), and a full MCM.
- **GS Poses** — solo posing: a PrismaUI pose-grid selector and LLM-driven
  contextual NPC posing (the Muse), sharing one flat pose category with
  Baka Interactions.
- **Cum** — SkyrimNet triggers when cum is applied (OCum ModEvent path and a
  SexLab end-of-scene proxy), with unified and per-source firing modes.
- **FHU** — Fill Her Up (Baka Edition) inflation level cues, keyed to its
  inflation ModEvents.
- **SlaveTats** — LLM-driven application of SlaveTats tattoo sets (spank
  marks, tears, and related sets) with NPC/player reactions.
- **Acheron Bridge** — downed-consequence SkyrimNet triggers bridged to
  Acheron's consequence system.

Every module above is functional but pending polish; versions will increment
as milestones ship.
