# Changelog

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
