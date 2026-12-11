Scriptname SkyrimNet_BakaIntegration extends Quest

; ============================================================
; Settings — wired via MCM or CK defaults
; ============================================================
Bool  Property bEnabled              = True  Auto
Bool  Property bPlayerCanBeTarget    = True  Auto
; iTargetSex restricts which target sex ALL actions allow: 0 = both/any, 1 = female only, 2 = male only.
; Anatomically-specific actions (breasts, privates) are always female-only regardless of this.
Int   Property iTargetSex            = 0 Auto
Float Property fHugLoopDuration      = 8.0   Auto
Float Property fMolestLoopDuration   = 8.0   Auto
Float Property fKissLoopDuration     = 6.0   Auto
Float Property fTouchLoopDuration    = 6.0   Auto
Float Property fSequenceStageTimer   = 4.0   Auto
Float Property fSoloPoseDuration     = 30.0  Auto  ; how long an LLM-driven solo pose (SNBaka_Pose) holds
Int   Property iDrinkBlackoutChance  = 30    Auto  ; % chance PoseDrink ends in a passed-out-drunk blackout
Float Property fPlayerCooldown       = 0.5   Auto  ; cooldown after player-initiated actions
Float Property fNPCCooldown          = 8.0   Auto  ; per-NPC cooldown after NPC-initiated actions (was 20)
; After any NPC-initiated action completes, all further NPC actions are blocked for this
; long. Prevents the AI from chaining multiple NPCs in rapid succession.
Float Property fNPCGlobalCooldown    = 20.0  Auto  ; global anti-spam (was 60 — blocked interactions too much)
; Maximum distance (Skyrim units) between initiator and target for an animation to start.
; ~150 = conversation range, ~300 = same small room, ~600 = large hall.
; This value applies when the PLAYER is involved (crosshair-range targeting).
Float Property fMaxInteractionDistance = 500.0 Auto
; NPC-vs-NPC reach. Much larger than the player gate: two NPCs can drift apart between the LLM
; deciding to act and the action actually firing, so a tight gate makes ~half of them fail.
Float Property fNPCInteractionDistance = 1000.0 Auto
; When False, only the player can trigger Escalate. True (default) allows NPCs to chain
; a defeat into escalation. The 60s global cooldown (fNPCGlobalCooldown) is the primary
; spam guard — set this False only if you want to disable NPC escalation entirely.
Bool  Property bNPCCanEscalate       = True  Auto

; ╔══════════════════════════════════════════════════════════════════════════╗
; ║  POSITIONING TUNING — every paired-animation spacing offset is HERE.       ║
; ║  Edit these to change how far apart the two actors stand in each scene.    ║
; ║  (Also editable on the quest's script in the Creation Kit — no recompile.) ║
; ╠══════════════════════════════════════════════════════════════════════════╣
; ║  HOW TO READ A VALUE                                                       ║
; ║    • Units  : Skyrim units (~1.4 cm each), measured along the victim's     ║
; ║               facing direction.                                            ║
; ║    • Sign   : +value = partner placed IN FRONT,  -value = placed BEHIND.   ║
; ║    • Size   : bigger magnitude = farther apart;  0 = co-located (let the   ║
; ║               animation position them — best for Babo paired anims).       ║
; ╠══════════════════════════════════════════════════════════════════════════╣
; ║  NAME SUFFIX = which actor is the player (separate so one never affects    ║
; ║  another):                                                                 ║
; ║    _NPC   = NPC on NPC            _PC    = player involved (either role)    ║
; ║    _PCAtk = player is attacker    _PCVic = player is the victim            ║
; ╠══════════════════════════════════════════════════════════════════════════╣
; ║  WHICH ACTION EACH GROUP DRIVES                                            ║
; ║    fStruggleSep_*  Struggle grapple   (victim stands ahead of attacker)    ║
; ║    fBackHugSep_*   Back-hug molest    (attacker stands behind victim)      ║
; ║    fEscalDist_*    Choke escalation   (attacker over the downed victim)    ║
; ║    fFondleSep_*    Fondle privates    (attacker behind, victim facing away)║
; ║    fChokeHugSep_*  Back choke / hug   (attacker directly behind victim)    ║
; ╚══════════════════════════════════════════════════════════════════════════╝
; NOTE (2026-06-10 model change): every paired anim now uses _SetupPair — the attacker is the
; origin (0,0,0), the NPC attacker teleports onto the victim, and the VICTIM is placed at
; xLocal=RIGHT(+)/LEFT(-), yLocal=FRONT(+)/BACK(-). Most anims are CO-LOCATED (0,0) and the Babo
; clip self-separates; tune any of them straight off the "[Baka] ... victim vs attacker(0,0,0)" log.
; Struggle (PlayPairedSequence) — victim sits FRONT-LEFT of the attacker.
Float Property fStruggleSep_NPC   = 20.0  Auto  ; NPC vs NPC      — how far in FRONT of the attacker
Float Property fStruggleSep_PCAtk = 20.0  Auto  ; player attacker — how far in FRONT
Float Property fStruggleSep_PCVic = 20.0  Auto  ; player victim   — how far in FRONT
Float Property fStruggleLeft      = -15.0 Auto  ; all cases — how far to the attacker's LEFT (negative = left)
; Back-hug molest (PlayPairedLoopAnim) — how far BEHIND (negative) the attacker stands.
Float Property fBackHugSep_NPC    = -50.0 Auto  ; NPC vs NPC (targets ~50 dist)
Float Property fBackHugSep_PC     = -50.0 Auto  ; player involved (now -50)
; Choke escalation (_DoEscalation MoveTo) — attacker's gap in front of the victim.
Float Property fEscalDist_NPC     = 0.0   Auto  ; NPC victim — co-located; the Babo defeat anim
                                                ; spaces the pair itself (5 double-spaced -> too far)
Float Property fEscalDist_PCVic   = 4.0   Auto  ; player victim (A1 placed 4 units in front)
; Fondle privates (PlayPairedSimpleAnim) — attacker directly BEHIND the victim, same facing
; (victim's back to the attacker). More-negative = further behind.
Float Property fFondleSep_NPC     = -40.0 Auto  ; NPC vs NPC (was -20 — read weird/too close)
Float Property fFondleSep_PC      = -20.0 Auto  ; player involved (unchanged)
; Choke-hug / back choke (PlayPairedSequence) — attacker stands BEHIND the victim, one directly
; behind the other (no lateral shift). More-negative = victim further ahead (avoids clipping).
Float Property fChokeHugSep_NPC   = -8.0  Auto  ; NPC vs NPC (0 -> -8: victim was clipping in)
Float Property fChokeHugSep_PCVic = -15.0 Auto  ; player victim — push the attacker further back
; Forced kiss (PlayPairedLoopAnim, face-to-face) — 0 = the anim's own spacing; negative pulls the
; pair closer (the SLAP kiss anim leaves a person-width gap).
Float Property fForcedKissSep_NPC = 0.0   Auto  ; NPC vs NPC      (X axis = front-to-back gap)
Float Property fForcedKissSep_PC  = 10.0  Auto  ; player involved (X axis ~15cm gap, face-to-face; flip sign if back-to-back)
; Base Flirt (Babo_Flirt paired) — the anim leaves the partner too far back; pull them forward
; along the X axis (front-to-back for this anim family) so the victim lines up with the arm.
Float Property fFlirtSep_NPC       = -20.0 Auto  ; NPC vs NPC      (flip sign if it goes the wrong way)
Float Property fFlirtSep_PC        = 0.0   Auto  ; player involved (0 = the spacing that already worked; tune if needed)
; DEBUG: position tuning — on-screen offsets + final coords per scene. OFF by default now that
; spacing is mostly dialed in; flip True (or tick in the CK) when you need to retune positions.
Bool  Property bDebugPositions    = True  Auto
; DEBUG: action/power logging — a concise on-screen line + a detailed log line for each action
; (interaction name, aggressor, target) and each interact-power press (target, or "no target on
; crosshair"). Left ON so you can see what's firing; untick to silence.
Bool  Property bDebugLog          = True  Auto

; === Resist minigame (powered by Flash Games - Struggling QTE) ===
Bool  Property bResistEnabled    = True Auto
; Escape difficulty 0–100. Higher = easier for victim to escape. Default 70.
; Keys are configured in AEL's own Settings.json (WASD / gamepad d-pad by default).
; NOTE: this is the PLAYER's QTE difficulty only. NPC-vs-NPC fights auto-resolve with
; fNPCEscapeChance below (kept separate so tuning one never changes the other).
Float Property fResistDifficulty    = 70.0 Auto
; NPC-vs-NPC struggle: the victim's % chance to break free (no QTE — it's auto-rolled).
; Lower = the attacker wins more often (which leads into the overpower/escalation content).
Float Property fNPCEscapeChance     = 35.0 Auto
; The MERCY window: a few extra seconds of untouchability (ghost held) whenever a victim exits the
; protected interaction pipeline -- a won struggle (player QTE, NPC escape roll, the bridge's get-up
; key) or the end of a sex scene -- so nobody gets spawn-killed the exact frame the protection drops.
; Confirmed from testing: the ghost used to drop the instant cleanup ran, and a third falmer attacked
; the player literally that moment. 0 disables.
Float Property fEscapeGraceDuration = 2.0 Auto
; NPC-vs-NPC forced anims: how long each stage is held before advancing. The fight plays its
; shared middle stages at this rate, then the deciding stage (attacker-victor or break-free).
Float Property fNPCStageTime        = 5.0 Auto
; Seconds of animation to play before the QTE overlay appears. Lets the start
; animation finish and the actors settle before the minigame is shown.
Float Property fQTEStartDelay       = 4.0  Auto
; Escalation window and QTE difficulty after QTE defeat
Float Property fEscalationWindow     = 20.0 Auto  ; how long the downed victim waits for escalate before recovering
Float Property fDownedSilenceSec     = 25.0 Auto  ; REV-17 Task 2: silence-watch length for an ABANDONED delegated hold (20-30s band)
Float Property fEscalationDifficulty = 70.0 Auto
; SexLab is now reached ONLY through the SkyrimNet_BakaSL bridge (global funcs), so this script holds
; no SexLab script types and the mod loads/runs without SexLab installed.
; Which sex framework to drive escalation scenes: 0 = auto (SexLab if installed, else OStim),
; 1 = SexLab, 2 = OStim.  Set in MCM.  SexLab is resolved at runtime so SexLab.esm need not be a master.
Int Property iSexBackend = 0 Auto
; ── Creature escalation (OPT-IN bestiality content — every toggle defaults OFF/restrictive) ──
Bool Property bCreatureEscalation  = True Auto   ; master switch: creatures may escalate on humans
Bool Property bCreatureOnPlayer    = True Auto   ; allow creatures to escalate on the PLAYER
; Struggle vs escalate split (explicit spec): the STRUGGLE (pin/QTE — "a wolf mauling a person")
; can be enabled on its own; the sex SCENE that follows a creature win is the separate, kinkier
; step. OFF = a creature win just leaves the victim downed, no scene ever starts.
Bool Property bCreatureSceneAllowed = True Auto
; Ask SkyrimNet's LLM a one-word YES/NO before a downed-victim creature escalation commits (the
; proximity pipeline only — on-hit mid-combat grapples stay instant, an LLM round-trip is too slow
; for a live melee exchange). Fail-open on any LLM error. See snbaka_escalation_gate.prompt.
Bool Property bLLMGateEscalation   = False Auto
; [REV-178e rider 4 / S250] LLM tattoo-selection ask: ON (default, A/B
; dogfood) = the auto-apply tattoo lanes (downed ApplyTattoo, NPC-initiated
; CommandTattoo, MarkPlayer) fire a snbaka_tattoo_select ask so the director
; picks a real design from the target's installed non-event body-compat
; packs; OFF = rider-2 behavior exactly (local pick/validate, no ask). The
; player-initiated CommandTattoo picker lane (rider 3) is never LLM'd.
; Applies are always color 0x000000 (user ruling 3).
Bool Property bTattooSelectAsk    = True Auto
; Corner-message master switch: all player-facing Debug.Notification messages route through _Notify,
; so turning this off gives a clean HUD. Papyrus log traces are unaffected.
Bool Property bShowNotifications   = True Auto
Bool Property bCreatureCombatAllowed = True Auto ; True = also mid-combat; False = only once the victim is downed
; A creature's own melee hit on a follower can attempt escalation directly, without waiting for the
; follower to go down first (see HitEventSink.cpp / OnCreatureHitFollower below). AND-gated with
; bCreatureCombatAllowed above (both must be on) plus the existing master switch/sex filter that
; _DoCreatureEscalation already enforces -- turn any one of them off and this simply never fires.
Bool Property bCreatureEscalateFollowersOnHit = False Auto
; A hit landing doesn't mean the creature actually TRIES -- confirmed feedback from testing: with no
; gate here, almost every melee hit guaranteed a struggle attempt, which gets old fast. Rolled once per
; hit (after the 3s per-victim throttle already in OnCreatureHitFollower), independent of the outcome
; roll below (iCreatureSuccessPct decides who WINS an attempt that's already happening; this decides
; whether the creature even bothers this time).
Int  Property iCreatureHitEngageChance = 25 Auto
; ===== Humanoid mid-combat escalation (on-hit) =====
; Same idea as the creature pair above, for HUMANOID aggressors: an enemy human who just landed a melee
; hit on a follower/the player can attempt a Struggle right there mid-combat. Routed through the same
; native hit event and the same per-victim throttle as the creature path; dispatches to the ordinary
; Struggle action (QTE for the player, timed roll for NPCs), so every existing Struggle gate (master
; switch, sex filter, player-target permission, locks) still applies on top of these two.
Bool Property bHumanEscalateOnHit = False Auto  ; opt-in, default OFF like the creature version
Int  Property iHumanHitEngageChance = 25 Auto   ; chance per (throttled) hit that the humanoid bothers
Int  Property iCreatureVictimSex   = 0     Auto  ; allowed victim sex (same scheme as iTargetSex): 0=both, 1=female, 2=male
Bool Property bSellToSlavery       = True  Auto  ; allow the Sell-to-Slavery action (no-ops unless Simple Slavery Plus Plus is installed)
; NPCs may enslave a DOWNED FOLLOWER via Follower Slavery Mod — deliberately separate from
; bSellToSlavery (that one auctions the PLAYER via SS++); the two actions have disjoint targets so
; the LLM can't confuse them. Default OFF: it permanently removes a follower from the party.
Bool  Property bFollowerSlavery       = False  Auto
Float Property fSlaveryPlayerDistance = 1500.0 Auto  ; player must be at least this far (or downed too) for EnslaveFollower to fire
; ===== Plugin: Immersive Lap Sitting (less dialogue) =====
; Soft integration (autodetected, MCM > Lap Sitting page): lets the LLM have a speaker settle onto the lap of
; a currently-SEATED actor (player or NPC) by driving that mod's own quest/spell machinery.
Bool Property bLapSitEnabled = True Auto
; TIED prisoners: a tied victim stays down in the captured pose for this many GAME hours — the
; auto-get-up timer is suspended for the duration, so interrogations get all the time they need.
; They cannot get up unless helped (HelpUp unties + lifts) or the binding lapses on its own.
Float Property fTiedHours             = 12.0   Auto
Int  Property iCreatureBackend     = 0     Auto  ; creature sex backend: 0=auto, 1=SexLab, 2=OStim
Int  Property iCreatureSuccessPct  = 50    Auto  ; NPC-victim escape chance, both while not yet downed AND already downed
; How long a not-yet-downed NPC struggle holds the shared pose before rolling the outcome -- confirmed
; feedback from testing: the old 2-stage x1.5s (3s total) read as far too quick to be a real struggle.
; Not used for the player (real interactive QTE) or an already-downed victim (a quick roll, no drawn-out
; struggle to hold a pose through).
Float Property fCreatureStruggleDuration = 12.0 Auto
; A struggle LOSS (victim defeated, by a creature or a human) starts this grace window on the victim:
; no new passive creature attempt (on-hit roll or the downed-victim scan) will pick them again until it
; expires, UNLESS they end up back in real combat first (a live combat target ends the grace early) --
; confirmed feedback: back-to-back struggles on the same victim the instant one ends "grows old fast."
Float Property fPostDefeatGraceDuration = 100.0 Auto
; Nobody gets pulled into a struggle for this many seconds after a genuinely fresh down (see
; SNAcheron.FreshDownRT) -- lets the bleedout/collapse animation actually settle first. Confirmed real
; bug from testing: engaging too early can break the down animation and leave the victim stuck
; perpetually "downing" instead of settling into a normal held/bleedout state.
Float Property fFreshDownGraceDuration = 3.0 Auto
; Once a victim is confirmed down and the scene is actually about to start, look for up to this many
; OTHER creatures of the SAME type nearby to join in (a 2v1/3v1 group scene) -- computed only at that
; point, never earlier, so a struggle that fails or a combat-not-clear outcome never wastes the scan.
; 1 = current single-creature behavior; 3 is the practical ceiling most animation packs support.
Int Property iCreatureGroupMaxSize = 3 Auto
; ===== Spank system =====
Bool  Property bPlayerCanBeSpanked     = True Auto
Bool  Property bSpankFurnitureTriggers = True Auto
Bool  Property bSpankMaleTargets       = False Auto
Float Property fSpankCooldown          = 0.5  Auto
Float Property fSpankCooldownSex       = 0.3  Auto
Int   Property SpankTatIntensity       = 2    Auto
Int   Property SpankHealFactor         = 2    Auto
Float Property SpankTatFadeRate        = 2.0  Auto Hidden
Float Property _lastSpankFadeTime      = 0.0  Auto Hidden
Sound Property SpankImpactSound        Auto
Sound Property SpankBreastSlapSound    Auto
Sound Property SpankFaceSlapSound      Auto
Sound Property SpankMoanSound          Auto
Spell Property SpankPartnerPower       Auto
Spell Property ButtReactionSpell       Auto
Spell Property BreastReactionSpell     Auto
Spell Property TearSpell               Auto
Bool  Property bAnimatedTearsEnabled   = True  Auto
Bool  Property bExpressionsEnabled      = True  Auto  ; master toggle for facial expressions
Float Property fExpressionIntensity     = 0.50  Auto  ; 0.0-1.0 scale on all expression morphs (lower = subtler)
Bool  Property bMatchHeight             = True  Auto  ; height-match paired-anim actors (DOM ScaleActorToOther) so tall/short pairs align
; ===== REV-63: detection + inflation triggers (cum detection / FHU inflation) =====
; Soft-optional guards: OCum / SL proxy / FHU each carry a toggle; all presence-gated
; (listeners idle with the source mod absent -- no error spam; see the DETECTION
; TRIGGERS section near the tail for the full design notes).
Bool  Property bCumDetectionEnabled = True Auto  ; master: OCum + SL-proxy cum cues (sdb_cum_applied)
Bool  Property bSLProxyEnabled      = True Auto  ; SexLab orgasm-hook proxy share of the cum cue
; REV-133c Task 2.2 (register 24, ruled text): "When enabled, sex scenes will
; generate cum decals on additional body parts." Throat finishes also apply
; face+chest; vaginal/anal finishes also apply thighs. Driven in
; SNBaka_CumDetectionModule._WriteCumState (per-scene-source appliance).
Bool  Property bMoreCumEnabled     = False Auto  ; More Cum: additional cum decals on additional body parts (REV-134c: default flipped to OFF by user ruling; was True at REV-133c)
; REV-134f (user-ruled dogfood 2026-10-21): Follow-up Prompt -- the OPTIONAL
; direct narration for the ambient cum cue. OFF by default (the REV-134d
; cue-only anatomy verdict stays the default); ON restores the register
; entry-22 narration as a gated second surface via the sdb_cum_ambient_narr
; event type (SNBaka_CumDetectionModule.HandleCumAmbientDue emits it only
; when this is ON; the yaml sdb_cum_ambient_narr.yaml matches that event type
; ONLY, so cue and narration are fully separable surfaces).
Bool  Property bCumFollowUpNarration = False Auto
; REV-134d (R2, user-ruled 2026-10-21): Decal Source Selection -- which cum decal
; source this module applies and tracks. 0=OCum (default, user-ruled), 1=SexLab,
; 2=P+, 3=SLACS-2+SCO. Retires the bSLProxyEnabled MCM toggle (that property stays,
; dormant, for save compatibility -- its detection gate keeps its last value; the
; UI surface is gone). KEY MIGRATION (flagged, default-fresh): a fresh selection
; starts at 0/OCum on every save; the old toggle's state is NOT migrated.
Int   Property iDecalSource        = 0    Auto
Bool  Property bFHUInflationEnabled = True Auto  ; FHU inflation level awareness (sdb_fhu_inflate/deflate)
; REV-153 (Follow-up Prompt pattern, REV-134f precedent applied to FHU;
; user-ruled 2026-10-24): optional direct narration for the inflation cue as a
; gated second surface via the sdb_fhu_inflate_narr event type
; (SNBaka_FHUInflationModule._FireChange emits it immediately after the
; sdb_fhu_inflate cue only when this is ON; the yaml sdb_fhu_inflate_narr.yaml
; matches that event type ONLY, so cue and narration are fully separable).
; Default OFF = cue-only, per the 134f anatomy verdict.
Bool  Property bFHUInflateNarration = False Auto
; REV-154 (FHU ambient bystander reaction cue -- the planner's 30%/60% expose
; bands, the cum-ambient pattern applied to FHU; the user's 2026-10-24 shape):
; bFHUAmbientNarration = the gated direct-narration second surface for the
; AMBIENT cue (Fill Her Up MCM "Ambient Narration"; the yaml
; sdb_fhu_ambient_narr.yaml matches the sdb_fhu_ambient_narr event type ONLY,
; so ambient cue and narration are fully separable -- the 153/134f pattern).
; REV-164 (Issue #4, user ruling): DEFAULT FLIPPED OFF -> ON (the 163 dogfood
; ran ambient-narration dark because nobody had found the toggle; defaults now
; match the intended out-of-box experience). A user who turned it off in the
; MCM keeps their off (the key is read live per fire).
; iFHUAmbientNoticeBand / iFHUAmbientHeavyBand = the band floor percents of
; FHU maxInflation (planner defaults 30/60; the MCM sliders are the user valve
; per the C5 ruling). The ambient cue itself (sdb_fhu_ambient) rides the
; 10s level poll with a per-actor 60s cadence, anchored at first band
; crossing, no catch-up, 7200s-RT lifetime guard (module detail in
; SNBaka_FHUInflationModule._CheckAmbientExpose). REV-164: the FIRST ambient
; now fires AT BAND ENTRY (first-fire acceleration, module-side).
Bool  Property bFHUAmbientNarration = True Auto
Int   Property iFHUAmbientNoticeBand = 30 Auto
Int   Property iFHUAmbientHeavyBand  = 60 Auto
; [REV-174 D3 LEG 4 RETIREMENT 2026-10-30] bMephalaModeNarration /
; bMolagBalModeNarration REMOVED with _DaemonModeNarration -- the reaction
; lanes (per-lane toggles + bReactArbitration master) are the live surface.
; ============================================================================
; [REV-174 D3 LEG 3 / A15] REACTION LANES + REACT ARBITRATION MCM surface.
; ALL FOUR lanes ON by default (user ruling of record 2026-10-30, A15 --
; supersedes every earlier player-lanes-OFF posture). Per-lane toggles per
; mode (narr / thought / pspeech / pthought, design doc 4.2/4.6); the master
; bReactArbitration toggle is the "LLM decides reactions" switch (6.2: OFF =
; manual mode -- every enabled lane fires; ON = the answer's REACT: field
; arbitrates, fail-open on missing/invalid). Labels/tooltips = register
; DRAFTs (entry-class 4.6; the user's pen at the sitting). The Sanguine /
; Sheogorath lane toggles live GS-side as GSAnim.* StorageUtil keys (the
; established GS MCM pattern); these motherboard properties cover Mephala +
; MolagBal only.
; ============================================================================
Bool  Property bReactArbitration   = True Auto
Bool  Property bMephalaLaneNarr    = True Auto
Bool  Property bMephalaLaneThought = False Auto   ; [REV-174a D2e OFF; REV-184 D4 RETIRED -- never read again (save-member only)]
Bool  Property bMephalaLanePSpeech = False Auto   ; [REV-184 D4] pspeech default OFF (the ruling flips the DEFAULT; existing saves keep saved values)
Bool  Property bMephalaLanePThought = True Auto
Bool  Property bMolagBalLaneNarr    = True Auto
Bool  Property bMolagBalLaneThought = False Auto   ; [REV-174a D2e OFF; REV-184 D4 RETIRED -- never read again (save-member only)]
Bool  Property bMolagBalLanePSpeech = False Auto   ; [REV-184 D4] pspeech default OFF
Bool  Property bMolagBalLanePThought = True Auto
; Per-source vs unified cum-cue shaping (amendment 2b): 0 = unified (framework-neutral,
; default -- the proposal awaiting §7 ruling), 1 = per-source wording.
Int   Property iCumCueMode          = 0    Auto

; === Sounds (assign in CK to Baka sound descriptors) ===
Sound Property PanicSoundF  Auto
Sound Property SmackSound   Auto

; === Sex framework soft deps (assign factions in CK, leave None if unused) ===
Faction Property SexLabAnimatingFaction Auto
Faction Property OStimExcitementFaction Auto

; A condition-free "do nothing" AI package, force-applied to scene NPCs so their AI
; can't re-evaluate and yank them out of the held animation (SexLab's LockActor trick).
; Assign in CK to a package with NO conditions (e.g. duplicate SexLab's DoNothing and
; delete its faction condition).  If left None, _HoldActorAI is a safe no-op.
Package Property SNBakaDoNothing Auto

; === Player powers (assign in CK) ===
Spell Property EscalatePower Auto
Spell Property InteractPower  Auto

; Escalation (forced sex) is the ONLY combat-gated action: it won't start while any actor within this
; radius of the victim is still in combat. MCM-tunable.
Float Property fCombatOverRadius = 3000.0 Auto

; OPTIONAL robust combat-stop. Assign in CK to a Calm-archetype spell (high magnitude, long
; duration) in the Baka ESP. When set, pacify casts it on the captor's side so combat truly ends
; instead of relying on aggression-0 alone. Left as None -> we fall back to the aggression/rank path.
Spell Property SNBakaCalm Auto

; === Interact menu messages (assign in CK to SNBaka_InteractMenu* records) ===
Message Property InteractMenuMain         Auto
Message Property InteractMenuAffectionate Auto
Message Property InteractMenuAggressive   Auto
Message Property InteractMenuAggPhysical  Auto
Message Property InteractMenuAggSexual    Auto

; === Sex-spank menus (create in CK, assign here) ===
; SNBaka_SexSpankWho:    5 buttons — "Person 1" | "Person 2" | "Person 3" | "You" | "Cancel"
; SNBaka_SexSpankByWhom: 5 buttons — "Person 1" | "Person 2" | "Person 3" | "Yourself" | "Cancel"
; Button indices are fixed; the notification shown just before the menu maps numbers to names.
Message Property SexSpankWhoMenu    Auto
Message Property SexSpankByWhomMenu Auto

; === Internal ===
Actor Property PlayerRef    Auto Hidden
Form  Property XMarkerBase  Auto Hidden

; === AEL QTE state (never saved — safe to reset on load) ===
Bool _bAELStruggleComplete  = False
Bool _bAELVictimEscaped     = False
Bool _bCooldownActive       = False
; Set by Play* helpers when a QTE completes with the attacker winning (victim dominated).
; Cleared by LockBoth at the start of every new animation.
Bool _bQTEDefeated          = False
Bool _bDTPlayerOK           = False   ; S494c (the user, F1): the player said yes to a Dirty Talk approach: its call passes the player-target gate
Bool _bDTCall               = False   ; S494c: an approach method runs: a refused IsEligible is reported back as "failed"
Bool _bDTRefused            = False
Bool _bDTNoTears            = False   ; S494k: the approach's target has CNC / Submissive: no tears or sad face
Bool _bDTSeize              = False   ; S494g (AG-1, spec 8.9): an aggressive approach's seize: a win goes on to Baka's escalate (the ground window)
String _sDTTicket            = ""      ; S494g: the seize's ticket, answered as soon as the outcome is known (before the window)
Bool _bDTAnswered           = False
Bool _bDTForceIssue         = False   ; S494e: the player forced the issue after the last no: the struggle ends the usual Baka way
String _sDTAct              = ""      ; S494d: the action the approach call claimed (its first eligibility check); others running meanwhile are not covered
Bool _bDTApproachRun        = False   ; S485 (DT-6b): a struggle / choke / drug run for a Dirty Talk approach (D-DT48)
String _sDTOutcome          = ""      ; S485: its outcome for Dirty Talk (won / escaped)
; In-combat "grapple takedown" (interact power, aggressive-menu path): True for the duration of a
; paired animation the PLAYER started against a target they're still actively fighting. Consumed by
; _SetupPair (skip ghosting the player) and _ShouldAbort (abort if the player takes a fresh hit).
; Set right after LockBoth succeeds in the relevant *_Execute function; always reset in _CleanupPair,
; the single guaranteed choke point every paired interaction ends at.
Bool  _bMidCombatGrappleActive = False
Float _fMidCombatHitBaselineRT = 0.0
; Timestamp of the last time the PLAYER took a physical hit, stamped unconditionally (before any MCM
; gate) at the top of OnCreatureHitFollower -- the existing native hit pipeline already fires that
; event synchronously on every such hit, so this needed no new native plumbing. Compared against
; _fMidCombatHitBaselineRT by _ShouldAbort to detect "a NEW hit landed since this grapple started".
Float _fLastPlayerHitRT        = 0.0
; Optional Babo down-pose anim event for the NEXT NPC defeat (e.g. "BaboFaintF" after a choke).
; Read + cleared by _Bleedout. Empty => default Babo_DefeatTraumaLie.
String _sDownPose           = ""
String _sDirWhy             = ""   ; S468: why the last IsEligible refused (named to the Director)
; Set by Escalate_Execute during the ground window to signal _DefeatGroundWindow.
Bool _bEscalateRequested    = False
; Set by Release_Execute during the ground window to free the victim early without escalating.
Bool _bReleaseRequested     = False
; --- Escalate lock-race retry window (docs/LOCKRACE_FIX_DESIGN.md, variant (c), user-approved) ---
; The 03:38:25 specimen: the forced-choice Escalate call landed while the initiator was still
; SNBaka.Locked from the preceding struggle/QTE; _CleanupPair cleared the lock the SAME SECOND,
; but the call had already read InitLocked=1 and silently dropped -- the model was never told
; its decision failed. Same disease class as the bleedout settle wait in _DispatchDownedAction
; (state-landing lag eating a legitimate call), so same cure: a bounded inline settle window,
; then a FRESH full-gate revalidation. Single-entry by construction (the window IS the entry);
; a second drop while a window is active is superseded (logged with who/why, silent). Absolute
; revalidation: the retry fires only if _EscalateValidate returns "" at fire time -- permanent
; gate failure is the slipped-cue path, never a retry loop.
Bool  _bEscalateRetryActive  = False
; Named constants (retune by edit if the re-test suggests different values -- no MCM surface
; for a race-window patch):
Float fEscalateRetryWindowSec = 10.0    ; cap: the specimen cleared in <1s; two full QTE cycles fit inside 10s
Float fEscalateRetryPollSec   = 0.5     ; poll cadence, same as the bleedout settle wait
; Debounce so the "escalate or back down" decision cue isn't fired twice for one action (e.g. by both
; _RecoveryPeriod and UnlockBoth). Real-time seconds of the last baka_opportunity we fired.
Float _fLastOpportunityRT   = 0.0
; Downed-victim menu requests, polled by _DefeatGroundWindow's wait loop:
;   _iDownedReplay 1 = Investigate, 2 = Inspect — play the inspection anim, then re-down + reset timer.
;   _bStandBack = the player chose "Stand Back" — exit the window into the normal stand-up/recover path.
Int  _iDownedReplay         = 0
Bool _bStandBack            = False
; Set by LLM-driven aggressive actions (inspect/escalate/etc.) when they act on a DOWNED victim, so
; the _DefeatGroundWindow loop resets its countdown — the victim stays protected/down while the
; aggressor keeps interacting, and only recovers once interactions STOP.
Bool _bResetDownWindow      = False
; True when player is A2 (victim) for the current QTE — determines how afNumArg maps to escape.
Bool _bPlayerIsVictim       = False
; --- LLM escalation gate (bLLMGateEscalation) transient state: one ask in flight at a time ---
Bool  _bGatePending  = False
Float _fGateSentRT   = 0.0
Actor _gateCreature  = None
Actor _gateVictim    = None
; --- [REV-178e rider 4 / S250] tattoo-selection ask transient state: one ask
; in flight at a time (the escalation-gate precedent), 30s expiry on a stale
; pending slot, duplicate lanes degrade immediately instead of queueing ---
Bool   _bTattooAskPending     = False
Float  _fTattooAskSentRT      = 0.0
Actor  _akTattooAskInitiator  = None
Actor  _akTattooAskTarget     = None
String _sTattooAskLane        = ""     ; "llm_action" | "dialogue" | "ownership"
String _sTattooAskHintSection = ""
String _sTattooAskHintName    = ""

; Corner-message wrapper — every player-facing Debug.Notification in this script routes through here
; so the MCM "Show Notifications" toggle can silence the lot for a clean HUD. Traces are unaffected.
Function _Notify(String msg)
    If bShowNotifications
        Debug.Notification(msg)
    EndIf
EndFunction

; Trace wrapper — every Debug.Trace in this script routes through here, gated on the bDebugLog MCM
; toggle. The string concatenation at each call site still runs (Papyrus evaluates arguments first),
; but the synchronized log-file WRITE — the expensive part on a starved VM — is skipped when off.
; Keep it ON while actively debugging/stabilizing; turn OFF for clean high-performance play.
Function _Log(String msg)
    If bDebugLog
        Debug.Trace(msg)
    EndIf
EndFunction
; Set by DrugFood_Execute before calling _DefeatGroundWindow so _DoEscalation
; can trigger an unconscious-victim SexLab scene instead of a generic rape scene.
; Cleared by _DoEscalation after the scene is started.
Bool _bDruggedEscalation    = False
; Game time of the last completed NPC-initiated action.  Compared against
; fNPCGlobalCooldown in IsEligible to throttle AI-driven action frequency.
Float _fLastNPCActionTime   = 0.0
; Per-action extra Z nudge for the PLAYER's pin-marker (on top of the global -2 vehicle-lift fix).
; Set by an Execute fn before PlayPairedSequence when a specific anim seats the player too high/low,
; then reset to 0. Negative = lower the player.
Float _fPlayerZAdjust       = 0.0
; Tracked for periodic tear re-application inside _WaitOrAbort.
Actor _TearVictim           = None

; PrismaUI async menu state — set before showing the HTML panel,
; read back in OnSNBakaMenuChoice when the player picks an option.
Actor _pendingTarget   = None
Actor _pendingCaster   = None
Actor _pendingSexCaster = None
Actor _pendingSexNPC0  = None
Actor _pendingSexNPC1  = None
Actor _pendingSexNPC2  = None

; ============================================================
; Init
; ============================================================
Bool _bFreshBoot = False  ; REV-144 4.2: True only when OnInit (a new game, or this module's
                          ; first boot inside an ongoing save) started this instance -- NOT set
                          ; when a save restores the script and Setup() runs via the MCM reload
                          ; chain. Drives the player-target policy migration seed.

Event OnInit()
    _bFreshBoot = True    ; REV-144 4.2: fresh-boot marker (see _SeedPlayerTargetPolicy)
    PlayerRef   = Game.GetPlayer()
    XMarkerBase = Game.GetFormFromFile(0x0E, "Skyrim.esm")
    Setup()
EndEvent

Event OnPlayerLoadGame()
    PlayerRef      = Game.GetPlayer()
    XMarkerBase    = Game.GetFormFromFile(0x0E, "Skyrim.esm")
    _bAELStruggleComplete = False
    _bAELVictimEscaped    = False
    _bCooldownActive      = False
    _bQTEDefeated         = False
    _bEscalateRequested   = False
    _bReleaseRequested    = False
    _bPlayerIsVictim      = False
    _bDruggedEscalation   = False
    _fLastNPCActionTime   = 0.0
    ; REV-123: the D5 clamp call that lived HERE (OnPlayerLoadGame) is DEAD CODE on
    ; this quest -- this script extends Quest and the quest's OnPlayerLoadGame never
    ; fires (this repo's own receipts: L8992/L9229 comments; the 10-17 session proves
    ; it -- no clamp sentinel at the 01:59:31 load while the stale cosave stamp
    ; suppressed the 02:05:45 P+ cue). The clamp now runs from Setup() -- the proven
    ; load path (OnInit + the MCM OnGameReload chain, "MCM canary reload" sentinel).
    ; Any in-progress animation is gone after a load — always safe to clear player locks.
    If PlayerRef
        StorageUtil.SetIntValue(PlayerRef, "SNBaka.Locked",        0)
        StorageUtil.SetIntValue(PlayerRef, "SNBaka.StopRequested", 0)
        StorageUtil.SetIntValue(PlayerRef, "SNBaka.OnGround",      0)
        Game.EnablePlayerControls()
    EndIf
    Setup()
EndEvent

Function Setup()
    StorageUtil.ClearIntValuePrefix("SNBaka.DDScenePacify")   ; S343: DeDService drops scene pacify on load too
    If PlayerRef && StorageUtil.FormListCount(PlayerRef, "SNBaka.ClothesHeld") > 0   ; S498: the clothes hold survives a load
        _bStripHoldActive = True
        _ArmRealtimeTimer()
        Debug.Trace("[SNBaka] clothes hold: " + StorageUtil.FormListCount(PlayerRef, "SNBaka.ClothesHeld") + " kind(s) still held after the load - the watch is running -- S498")
    EndIf
    ; REV-123: the D5 stale-cosave-stamp clamp moved HERE from the quest's
    ; OnPlayerLoadGame (dead site -- a Quest script never receives that event;
    ; see the REV-123 receipts: no clamp sentinel at the 10-17 01:59:31 load
    ; while the stale LastCumCueRT stamp suppressed the 02:05:45 P+ cue).
    ; Setup() is the PROVEN load path (OnInit + SkyrimNet_BakaIntegration_MCM's
    ; OnGameReload on every single load -- see L418's own receipt comment), and
    ; the clamp must run BEFORE anything arms so no arming path can consume a
    ; stale stamp. Boot (new game) is a no-op pass: stamps are fresh.
    _S457MigrateModuleSettings()   ; S457: the cum stale-stamp clamp runs on the Cum host now (DeD_CumHost.OnModuleArm)
    ; REV-144 4.2: player-target policy migration seed (the bPlayerCanBeSpanked fold-in).
    ; One-shot; see _SeedPlayerTargetPolicy for the continuity-vs-default decision.
    _SeedPlayerTargetPolicy()
    _SeedTargetSexLevel()
    _SeedCreatureDefaults()   ; S458 creature
    _slHoldLoop = False
    _SLHoldSweep(True, "load")   ; S470: a SexLab start hold never outlives a load
    _DaemonArm()   ; REV-145: re-arm the ambient daemon tick from save-persisted mode flags (idempotent when both off)
    ; Confirmed real bug from testing: THIS is the actual primary re-registration path (called from
    ; SkyrimNet_BakaIntegration_MCM's OnGameReload on every single load -- see that script's own comment;
    ; the OnUpdateGameTime heartbeat in this quest is only a secondary backup), yet it never refreshed
    ; PlayerRef before calling _RegisterModEvents(), which only sets SNBaka.Present behind an "If
    ; PlayerRef" guard. If PlayerRef was stale/None at this exact point, the flag silently never got set
    ; -- Acheron's own creature-handoff check reads that flag and skips every roll forever, even though
    ; Baka was actually alive and listening (its own SNBaka_TryCreatureOnDowned handler fired fine).
    If !PlayerRef
        PlayerRef = Game.GetPlayer()
    EndIf
    ; REV-24 1a: clear stale PendingScene latches BEFORE anything re-registers — every
    ; surviving latch at this point is prior-session residue (the owning VM thread is gone).
    _SweepStaleSceneLatches()
    UnregisterForAllModEvents()
    _RegisterDecorators()
    ; Acheron-downed handoff (creature pounce) + AEL/menu events. Re-asserted from OnUpdateGameTime too,
    ; as a backup in case this path is ever skipped.
    _RegisterModEvents()
    ; REV-68 (Phase B, §67 module contract): module lifecycle arm pass — runs right
    ; after the forwarding-event surface so every module is armed/handshaken on the
    ; same paths that re-assert the listeners (Setup + heartbeat, both idempotent).
    _ArmModules()
    ; S457: the FHU level poll runs on the FHU host (DeD_FHUHost.Setup), not here.
    ; Re-read SNBaka_Offsets.ini so edits to the offsets file apply on game load (no restart needed).
    SNBakaUI.ReloadOffsets()
    ; Persist the "Sell to Slavery disabled" choice across loads: the YAML re-registers the action every
    ; game load, so if the player has it switched off we pull it back out of the action menu here. (The
    ; exec also no-ops when off, so it's functionally disabled regardless of registration timing.)
    If !bSellToSlavery
        SkyrimNetApi.UnregisterAction("SellToSlavery")
    EndIf
    If !bFollowerSlavery || (!IsFollowerSlaveryInstalled() && !IsSlaveAuctionReadyForOne())   ; S456: or the Slave Auction
        SkyrimNetApi.UnregisterAction("EnslaveFollower")
    EndIf
    _Log("[SNBaka] Setup: SexLab installed=" + SkyrimNet_BakaSL.Installed())
    Debug.Trace("[SNBaka] Setup: main script alive; bridges SexLab=" + SkyrimNet_BakaSL.Installed() + " SL-Aroused=" + (Quest.GetQuest("sla_Framework") != None) + " cum module=" + DeDService.ModuleActive("cum") + " fhu module=" + DeDService.ModuleActive("fhu") + " -- S457")
    ; Spank system
    SpankTatFadeRate = SpankHealFactor as Float
    If SpankTatFadeRate < 0.1
        SpankTatFadeRate = 0.1
    EndIf
    RegisterForSingleUpdateGameTime(0.5)    ; S417: was SpankTatFadeRate, so each load put the first pass 2 hours off
    If fSpankCooldownSex <= 0.0 || fSpankCooldownSex > 5.0
        fSpankCooldownSex = 1.0
    EndIf
    ; Force-resolve all properties every Setup() call.
    ; This clears zombie references left by ESL FormID compaction — zombie forms are
    ; non-None in Papyrus so a plain !Property guard would miss them.
    Spell  _sp
    Message _m
    If !EscalatePower
        EscalatePower = Game.GetFormFromFile(0x000D69, "SkyrimNet_BakaIntegration.esp") as Spell
    EndIf
    _sp = Game.GetFormFromFile(0x00080E, "SkyrimNet_BakaIntegration.esp") as Spell
    If _sp
        InteractPower = _sp
    EndIf
    _m = Game.GetFormFromFile(0x00080A, "SkyrimNet_BakaIntegration.esp") as Message
    If _m
        InteractMenuMain = _m
    EndIf
    _m = Game.GetFormFromFile(0x00080B, "SkyrimNet_BakaIntegration.esp") as Message
    If _m
        InteractMenuAffectionate = _m
    EndIf
    _m = Game.GetFormFromFile(0x00080C, "SkyrimNet_BakaIntegration.esp") as Message
    If _m
        InteractMenuAggressive = _m
    EndIf
    _m = Game.GetFormFromFile(0x000803, "SkyrimNet_BakaIntegration.esp") as Message
    If _m
        InteractMenuAggPhysical = _m
    EndIf
    _m = Game.GetFormFromFile(0x000804, "SkyrimNet_BakaIntegration.esp") as Message
    If _m
        InteractMenuAggSexual = _m
    EndIf
    _Log("[SNBaka] Setup: InteractMenuMain=" + InteractMenuMain + " InteractPower=" + InteractPower)

    ; Emotional Tears Effect SE — optional soft dependency, no master needed.
    ; Resolved at runtime; no-ops silently if EmoTears4NPCs.esp is not installed.
    If bAnimatedTearsEnabled
        ; STABLE: keep whatever valid spell is already set (from the CK property or a
        ; previous good load).  ONLY re-resolve when it has been lost (None) — that
        ; recovers the saved-None left by an older build, without ever clobbering a
        ; working value.  This is why tears kept breaking: prior code re-resolved
        ; (and sometimes nulled) the spell every single load.
        ; zzNPCTearsTestApplySelf = local 0x000802 in EmoTears4NPCs.esp (CK 03000802).
        If !TearSpell
            TearSpell = Game.GetFormFromFile(0x000802, "EmoTears4NPCs.esp") as Spell
        EndIf
        _Log("[SNBaka] Setup: TearSpell using=" + TearSpell)
    Else
        TearSpell = None
        _Log("[SNBaka] Setup: TearSpell cleared (disabled)")
    EndIf

    ; EscalatePower is no longer added to the player — Interact_ShowMenu handles escalation
    ; automatically when the target is on the ground (SNBaka.OnGround=1). The spell record
    ; is kept in the ESP so existing saves aren't broken, but it is no longer granted.
    ; Magelight Phase 2 leg 6: with the combined panel available the one DeD power replaces this one
    ; (DeDService grants it and removes this power on every load); granted only without the panel.
    If InteractPower && !PlayerRef.HasSpell(InteractPower) && !DeDService.PanelAvailable()
        PlayerRef.AddSpell(InteractPower)
    EndIf

    ; Sell-to-Slavery availability, resolved at every load (Setup runs per-load via the MCM's
    ; OnGameReload): the YAML re-registers the action on load, so pull it back OUT of the LLM's menu
    ; whenever it can't actually work -- Simple Slavery++ missing, or the user's MCM toggle off (the
    ; toggle's own handler already does this live; this covers the re-registration on the NEXT load).
    ; Execute() carries the same plugin check as a belt-and-suspenders for direct calls.
    If !IsSimpleSlaveryInstalled() && !IsSlaveAuctionInstalled()   ; S456: either auction
        SkyrimNetApi.UnregisterAction("SellToSlavery")
        _Log("[SNBaka] Setup: no auction mod (Simple Slavery++ / Slave Auction) installed - SellToSlavery action unregistered")
    ElseIf !bSellToSlavery
        SkyrimNetApi.UnregisterAction("SellToSlavery")
        _Log("[SNBaka] Setup: bSellToSlavery is OFF — SellToSlavery action unregistered")
    EndIf
    ; Same gate for the FOLLOWER slavery action (Follower Slavery Mod) — unregistered when the mod
    ; isn't ready or the toggle is off, so the LLM never even sees it. Keeping the two slavery
    ; actions' availability independent is what stops wrong-target calls breaking roleplay.
    If !IsFollowerSlaveryInstalled() && !IsSlaveAuctionReadyForOne()   ; S456: or the Slave Auction
        SkyrimNetApi.UnregisterAction("EnslaveFollower")
        _Log("[SNBaka] Setup: neither Follower Slavery Mod nor Slave Auction ready - EnslaveFollower action unregistered")
    ElseIf !bFollowerSlavery
        SkyrimNetApi.UnregisterAction("EnslaveFollower")
        _Log("[SNBaka] Setup: bFollowerSlavery is OFF — EnslaveFollower action unregistered")
    EndIf
    ; Same gate for the Immersive Lap Sitting plugin action (MCM > Lap Sitting).
    If !IsLapSitInstalled()
        SkyrimNetApi.UnregisterAction("SitOnLap")
        _Log("[SNBaka] Setup: Lap Sitting.esp not installed — SitOnLap action unregistered")
    ElseIf !bLapSitEnabled
        SkyrimNetApi.UnregisterAction("SitOnLap")
        _Log("[SNBaka] Setup: bLapSitEnabled is OFF — SitOnLap action unregistered")
    EndIf
EndFunction

; Plugin-presence probe for Immersive Lap Sitting (less dialogue) — same GetFormFromFile pattern as
; the SS++ probe below. 0x80A = its own HSF_LapSitQuest record, read directly from the plugin binary.
; Shared by Setup(), LapSit_Execute and the MCM.
Bool Function IsLapSitInstalled()
    Return Game.GetFormFromFile(0x00080A, "Lap Sitting.esp") != None
EndFunction

; Plugin-presence probe for Simple Slavery Plus Plus -- GetFormFromFile is the only detection primitive
; this compile environment's Game.psc has (no SKSE GetModByName here), and it's the same pattern this
; file already uses for EmoTears4NPCs. 0x00492E = SS++'s own main QUST record, read directly from the
; plugin binary (not guessed). Returns None (with a harmless engine log line) when the esp is absent.
; Shared by Setup(), SellToSlavery_Execute, and the MCM (via the Main property).
Bool Function IsSimpleSlaveryInstalled()
    Return Game.GetFormFromFile(0x00492E, "SimpleSlavery.esp") != None
EndFunction

; Follower Slavery Mod readiness probe — FSM's own documented gate: this global StorageUtil flag is
; set only once the player has opened FSM's MCM and clicked Install (before that its quests aren't
; running and its enslave queue isn't listening). Shared by Setup(), EnslaveFollower_Execute and the MCM.
Bool Function IsFollowerSlaveryInstalled()
    Return StorageUtil.GetIntValue(None, "fsm_bIsMCMInstalled", 0) == 1
EndFunction

; S456 (docs/specs/ded-slave-auction-and-fsm-awareness-spec.md): SkyrimNet Slave Auction (nightlantern-mods), by file and
; form id only - its captive faction 0x817, read from the plugin. No type of its, no requirement.
Bool Function IsSlaveAuctionInstalled()
    Return Game.GetFormFromFile(0x000817, "skyrimnet_SlaveAuction.esp") != None
EndFunction

; S456: one named companion on sale without the player needs its API level 2 (older versions would take the player)
Bool Function IsSlaveAuctionReadyForOne()
    Return IsSlaveAuctionInstalled() && StorageUtil.GetIntValue(None, "skyrimnet_SlaveAuction_ApiLevel", 0) >= 2
EndFunction

; S456 (ruling R-SA1: "give priority to Taka's mod if it's installed"): where a sale of the player goes - "sa" (Slave
; Auction), "sslv" (Simple Slavery++) or "" (neither). Both installed: the user's pick, SNBaka.SellDest (0 Slave Auction,
; the default; 1 Simple Slavery++; 2 either, at random). Shared by DeD Defeat's sale and the free SellToSlavery action.
String Function _SellDestination()
    Bool sa = IsSlaveAuctionInstalled()
    Bool ss = IsSimpleSlaveryInstalled()
    If sa && ss
        Int pick = StorageUtil.GetIntValue(None, "SNBaka.SellDest", 0)
        If pick == 1
            Return "sslv"
        ElseIf pick == 2
            If Utility.RandomInt(0, 1) == 0
                Return "sa"
            EndIf
            Return "sslv"
        EndIf
        Return "sa"
    ElseIf sa
        Return "sa"
    ElseIf ss
        Return "sslv"
    EndIf
    Return ""
EndFunction

; S456: where a companion taken as a slave goes - "sa" (Slave Auction, that companion only), "fsm" (Follower Slavery
; Mod) or "". Both: SNBaka.EnslaveDest (0 Slave Auction, the default; 1 Follower Slavery Mod; 2 either, at random).
String Function _EnslaveDestination()
    Bool sa = IsSlaveAuctionReadyForOne()
    Bool fs = IsFollowerSlaveryInstalled()
    If sa && fs
        Int pick = StorageUtil.GetIntValue(None, "SNBaka.EnslaveDest", 0)
        If pick == 1
            Return "fsm"
        ElseIf pick == 2
            If Utility.RandomInt(0, 1) == 0
                Return "sa"
            EndIf
            Return "fsm"
        EndIf
        Return "sa"
    ElseIf sa
        Return "sa"
    ElseIf fs
        Return "fsm"
    EndIf
    Return ""
EndFunction

; Plugin-presence probe for the Acheron bridge (REV-68 MCM "Downed State" section) —
; reads the bridge's own quest form (SNAcheron_Quest 0x800) exactly like the liveness
; probes in _DelegateDownToAcheron and _RegisterModEvents. Returns None (with a harmless
; engine log line) when the bridge esp is absent. Shared by the Acheron MCM page and
; _ArmModules' nudge path.
Bool Function IsAcheronBridgeInstalled()
    Return _AcheronBridgePresent()
EndFunction

; ============================================================
; Guards
; ============================================================
; ============================================================
; REV-146a — THE CHILD BOUNDARY (user ruling, SAFETY PRIORITY)
; ============================================================
; No Baka-module action of ANY kind may touch an NPC the engine marks
; as a child. Engine-true check of record: Actor.IsChild() — vanilla
; Papyrus native ("Is this actor a child?", installed Actor.psc L355,
; D:\Steam\...\Data\Source\Scripts\Actor.psc). NO heuristics: no name
; lists, no height checks, no race-keyword guesses — the native flag
; alone. Applied at every entry point: IsEligible (which re-gates the
; daemon fire recheck and every paired executor), both daemon pools,
; strip/restore, downed dispatch, spank/slap, escalation, and the
; creature lanes. ASCII throughout.
Bool Function _ChildBoundaryRefused(Actor akA1, Actor akA2, String asSite)
    If (akA1 && akA1.IsChild()) || (akA2 && akA2.IsChild())
        String sWho = "actor"
        If akA1 && akA1.IsChild()
            sWho = akA1.GetDisplayName()
        ElseIf akA2
            sWho = akA2.GetDisplayName()
        EndIf
        _Log("[SNBaka] child-boundary REFUSE [" + asSite + "]: " + sWho + " is engine-marked child - no module action (REV-146a)")
        Return True
    EndIf
    Return False
EndFunction

; abAllowMidCombat: relaxes ONLY the attacker-in-combat gate below -- used by the on-hit humanoid
; escalation path (see Struggle_Execute's abFromHit), where the attacker being in combat is the whole
; premise. Every other gate (enabled, dead, downed initiator, creatures, distance, player-target
; permission, sex filter) still applies unconditionally.
; S467 (S466: a directed hug was refused by the player-target policy, and the AI's picks overruled the direction): the
; Director's marks (DeDService). The directed action passes the consent gate; while a direction holds (30 s), nothing
; else of Baka's starts on its pair from anyone else, nor on either of them with someone else.
; S494c: the eligibility check, wrapped so a Dirty Talk approach call learns of a refusal (the action never played)
Bool Function IsEligible(Actor akA1, Actor akA2, Bool abAllowMidCombat = False, String asAction = "")
    If _bDTCall && _sDTAct == ""   ; S494d: the method's own check comes first; claim its action name
        _sDTAct = asAction
        If _sDTAct == ""
            _sDTAct = "-"
        EndIf
    EndIf
    Bool ok = _IsEligibleDT(akA1, akA2, abAllowMidCombat, asAction)
    If !ok && _bDTCall
        If asAction == _sDTAct || (asAction == "" && _sDTAct == "-")
            _bDTRefused = True
        Else
            Debug.Trace("[SNBaka][DT] approach call: a refusal of " + asAction + " (another action, not the approach's " + _sDTAct + ") is not counted -- S494d")
        EndIf
    EndIf
    Return ok
EndFunction

Bool Function _IsEligibleDT(Actor akA1, Actor akA2, Bool abAllowMidCombat = False, String asAction = "")
    Bool dir = akA1 && DeDService.DirectorDirected(akA1)
    If !dir && (_DirectorDowned(akA1) || _DirectorDowned(akA2))   ; S468: a Director down takes directed actions only
        _Log("[SNBaka] IsEligible: blocked - a Director down: only directed actions reach them -- S468")
        Return False
    EndIf
    If !dir && DeDService.DirectorHolds(akA1, akA2)
        String h1 = "None"
        String h2 = "None"
        If akA1
            h1 = akA1.GetDisplayName()
        EndIf
        If akA2
            h2 = akA2.GetDisplayName()
        EndIf
        _Log("[SNBaka] IsEligible: blocked - Director hold (" + h1 + " -> " + h2 + "): a directed action is playing -- S467")
        Return False
    EndIf
    _sDirWhy = ""
    Bool ok = _IsEligibleCore(akA1, akA2, abAllowMidCombat, dir, asAction)
    If dir
        _Log("[SNBaka] IsEligible: directed action (" + akA1.GetDisplayName() + ") admitted=" + ok + " -- S467")
        If !ok   ; S468: name what refused it (the user: "a papyrus message to tell which setting caused the action to fail")
            String why = _sDirWhy
            If why == ""
                why = "something refused it (see the Papyrus log)"
            EndIf
            Debug.Notification("Director: " + akA1.GetDisplayName() + " can't do that: " + why + ".")
            _Log("[SNBaka] IsEligible: directed action REFUSED: " + why + " -- S468")
        EndIf
    EndIf
    Return ok
EndFunction

; S468: the actor is down by the Director (DeD.DirectorDown, the Framework's key): only directed actions reach them.
Bool Function _DirectorDowned(Actor ak)
    Return ak && StorageUtil.GetIntValue(ak, "DeD.DirectorDown", 0) != 0
EndFunction

; S468: a directed action is not refused for the target's body (the user: "I don't think just refusing because of body
; type ... is the answer"). Traced; False = no direction, the check stands.
Bool Function _DirectorBodyOverride(Actor akInitiator, Actor akTarget)
    If akInitiator && DeDService.DirectorDirected(akInitiator)
        Debug.Trace("[SNBaka] body check OVERRULED by the Director: " + akTarget.GetDisplayName() + " -- S468")
        Return True
    EndIf
    Return False
EndFunction

Bool Function _IsEligibleCore(Actor akA1, Actor akA2, Bool abAllowMidCombat, Bool abDirected, String asAction = "")
    If !bEnabled
        _Log("[SNBaka] IsEligible: blocked — master switch off")
        _sDirWhy = "Baka Interactions is switched off (the MCM master switch)"
        Return False
    EndIf
    If !akA1 || !akA2
        _Log("[SNBaka] IsEligible: blocked — null actor")
        _sDirWhy = "someone is missing"
        Return False
    EndIf
    ; REV-146a child boundary: FIRST substantive gate (safety priority) — no
    ; module action of any kind on an engine-marked child, at any site.
    If _ChildBoundaryRefused(akA1, akA2, "IsEligible")
        _sDirWhy = "a child is involved"
        Return False
    EndIf
    If _DeDEncounterRefused("IsEligible", akA1, akA2)   ; S380 A4
        _sDirWhy = "a DeD Defeat encounter decides for them"
        Return False
    EndIf
    If akA1.IsDead() || akA2.IsDead()
        _Log("[SNBaka] IsEligible: blocked — actor dead (" + akA1.GetDisplayName() + " -> " + akA2.GetDisplayName() + ")")
        _sDirWhy = "someone is dead"
        Return False
    EndIf
    ; A downed/defeated actor can only be acted ON (akA2), never act themselves (akA1).
    If _IsDownedAny(akA1)
        _Log("[SNBaka] IsEligible: blocked — initiator is downed, can only be acted ON (" + akA1.GetDisplayName() + ")")
        _sDirWhy = akA1.GetDisplayName() + " is downed"
        Return False
    EndIf
    ; Creatures (Draugr, Falmer, Giant, wolves, etc.) get ONLY CreatureEscalate — never the human action
    ; set (Struggle, ChokeHug, Escalate, HelpUp, etc.), which plays human Babo animations and narrates them
    ; as a person. CreatureEscalate_Execute has its own separate gate and never calls IsEligible, so this
    ; doesn't affect it. BOTH tests are required: _IsCreatureActor alone let falmers/giants/draugr
    ; through (Bethesda tags those races ActorTypeNPC, the same keyword humans carry — confirmed
    ; report: falmers and giants picking Inspect and other humanoid animations their skeletons can't
    ; play). _CreatureAnimKey matches by actual race and isn't fooled by the keyword.
    If _IsCreatureActor(akA1) || _IsCreatureActor(akA2) || _CreatureAnimKey(akA1) != "" || _CreatureAnimKey(akA2) != ""
        _Log("[SNBaka] IsEligible: blocked — creature-skeleton actor in a humanoid action (" + akA1.GetDisplayName() + " -> " + akA2.GetDisplayName() + ")")
        _sDirWhy = "Baka actions need two human characters"
        Return False
    EndIf
    ; An actor mid SEX SCENE (OStim/SexLab — ours OR another mod's; SNBaka.Locked only covers ours)
    ; is never a valid paired-animation participant — yanking them out of a running thread breaks
    ; both systems (explicit spec).
    If IsInSexAnimation(akA1) || IsInSexAnimation(akA2)
        _Log("[SNBaka] IsEligible: blocked — an actor is mid sex scene (" + akA1.GetDisplayName() + " -> " + akA2.GetDisplayName() + ")")
        _sDirWhy = "someone is in a sex scene"
        Return False
    EndIf
    ; Pending-scene latch (rev-22): an escalation is mid-dispatch for this pair — the
    ; wizard is open or the thread is still in setup, so IsInSexAnimation reads False
    ; for both even though they are committed to a scene. This is the guard that
    ; refuses the would-be interleave the 09-17 session raced through.
    If _IsScenePending(akA1) || _IsScenePending(akA2)
        _Log("[SNBaka] IsEligible: blocked — scene latch held, pair already escalating (" + akA1.GetDisplayName() + " -> " + akA2.GetDisplayName() + ")")
        _sDirWhy = "a scene is already starting for them"
        Return False
    EndIf
    ; Player-involved uses the crosshair-range gate; NPC-vs-NPC gets the larger reach.
    ; REV-146a Task 7 (manual out-of-range pairs): a PLAYER-initiated pair may
    ; now come from up to the walk ceiling (fApproachWalkCeiling) away -- the
    ; approach window walks the NPC into snap range before setup, with the
    ; teleport as the bounded fallback. NPC-vs-NPC reach is unchanged.
    Float maxDist = fMaxInteractionDistance
    If akA1 != PlayerRef && akA2 != PlayerRef
        maxDist = fNPCInteractionDistance
    ElseIf akA1 == PlayerRef && fApproachWalkCeiling > maxDist
        maxDist = fApproachWalkCeiling
    EndIf
    If maxDist > 0.0 && akA1.GetDistance(akA2) > maxDist
        If abDirected
            _Log("[SNBaka] IsEligible: OVERRULED by the Director: too far apart (" + akA1.GetDisplayName() + " -> " + akA2.GetDisplayName() + ") -- S468")
        Else
            _Log("[SNBaka] IsEligible: blocked — distance " + akA1.GetDistance(akA2) + " > " + maxDist)
            Return False
        EndIf
    EndIf
    ; Attacker-in-combat normally blocks an action — EXCEPT against a downed/bleeding-out victim. That
    ; is the defeat case: the fight may still be live around them, but the target is already beaten and
    ; helpless, so choke/pin/grope/escalate/etc. are valid. LockBoth then Calms the attacker out of
    ; combat so the held anim plays, and _ShouldAbort re-breaks it only if the attacker is actually hit.
    If akA1.IsInCombat() && !_IsDownedAny(akA2) && !abAllowMidCombat
        If abDirected
            _Log("[SNBaka] IsEligible: OVERRULED by the Director: in combat (" + akA1.GetDisplayName() + " -> " + akA2.GetDisplayName() + ") -- S468")
        Else
            _Log("[SNBaka] IsEligible: blocked — attacker in combat, target not downed (" + akA1.GetDisplayName() + " -> " + akA2.GetDisplayName() + ")")
            Return False
        EndIf
    EndIf
    ; REV-144 4.2: central player-target admission (rev-55a blanket). The retired
    ; bPlayerCanBeTarget property FOLDED IN here -- one policy, StorageUtil class
    ; SNBaka.PlayerTargetPolicy (player-keyed, default OFF), consulted for every
    ; NPC-initiated player-target site. Player-own initiations (akA1 == player)
    ; pass ungated (the Execute pattern). Gates only akA2 == player, never akA1.
    If !_PlayerTargetAdmitted(akA1, akA2, "IsEligible", abDirected, asAction)   ; S467: a direction is the user's consent
        _sDirWhy = "the NPCs May Target You setting"
        Return False
    EndIf
    ; Content-preference filter (what the LLM/an NPC should be allowed to pick), not a technical
    ; constraint -- only gates a non-player initiator, same as bNPCCanEscalate/_DoEscalation. The
    ; player targeting whoever they want, via any action, is their own deliberate choice.
    If akA1 != PlayerRef && !_TargetSexAllowed(akA2)
        If abDirected
            _Log("[SNBaka] IsEligible: OVERRULED by the Director: the target-sex filter (" + akA1.GetDisplayName() + " -> " + akA2.GetDisplayName() + ") -- S468")
        Else
            _Log("[SNBaka] IsEligible: blocked — target sex not allowed by content filter (" + akA1.GetDisplayName() + " -> " + akA2.GetDisplayName() + ")")
            Return False
        EndIf
    EndIf
    If IsActorLocked(akA1) || IsActorLocked(akA2)
        _Log("[SNBaka] IsEligible: blocked — actor locked/busy (" + akA1.GetDisplayName() + " locked=" + IsActorLocked(akA1) + ", " + akA2.GetDisplayName() + " locked=" + IsActorLocked(akA2) + ")")
        _sDirWhy = "someone is busy with another Baka action"
        Return False
    EndIf
    If _bCooldownActive && akA1 == PlayerRef
        If abDirected
            _Log("[SNBaka] IsEligible: OVERRULED by the Director: the player cooldown (" + akA1.GetDisplayName() + " -> " + akA2.GetDisplayName() + ") -- S468")
        Else
            _Log("[SNBaka] IsEligible: blocked — player action cooldown active")
            Return False
        EndIf
    EndIf
    If akA1 != PlayerRef
        Float now = Utility.GetCurrentGameTime()
        ; Per-initiator cooldown — same NPC can't act again too soon.
        Float lastTime = StorageUtil.GetFloatValue(akA1, "SNBaka.LastActionTime", 0.0)
        If now - lastTime < (fNPCCooldown / 86400.0)
            If abDirected
                _Log("[SNBaka] IsEligible: OVERRULED by the Director: the per-NPC cooldown (" + akA1.GetDisplayName() + " -> " + akA2.GetDisplayName() + ") -- S468")
            Else
                _Log("[SNBaka] IsEligible: blocked — initiator per-NPC cooldown (" + akA1.GetDisplayName() + ")")
                Return False
            EndIf
        EndIf
        ; Global NPC cooldown — blocks all NPC actions for fNPCGlobalCooldown seconds
        ; after any NPC-initiated action. Prevents AI from chaining multiple actors.
        If now - _fLastNPCActionTime < (fNPCGlobalCooldown / 86400.0)
            If abDirected
                _Log("[SNBaka] IsEligible: OVERRULED by the Director: the global NPC cooldown (" + akA1.GetDisplayName() + " -> " + akA2.GetDisplayName() + ") -- S468")
            Else
                _Log("[SNBaka] IsEligible: blocked — global NPC cooldown")
                Return False
            EndIf
        EndIf
    EndIf
    If IsInSexAnimation(akA1) || IsInSexAnimation(akA2)
        _Log("[SNBaka] IsEligible: blocked — late re-check: mid sex scene (" + akA1.GetDisplayName() + " -> " + akA2.GetDisplayName() + ")")
        _sDirWhy = "someone is in a sex scene"
        Return False
    EndIf
    ; Pending-scene latch (rev-22) — see the main guard above. Belt-and-braces second
    ; site, same as the doubled IsInSexAnimation check.
    If _IsScenePending(akA1) || _IsScenePending(akA2)
        _Log("[SNBaka] IsEligible: blocked — late re-check: scene latch held (" + akA1.GetDisplayName() + " -> " + akA2.GetDisplayName() + ")")
        _sDirWhy = "a scene is already starting for them"
        Return False
    EndIf
    Return True
EndFunction

; S378 (user: the menu was slow to open): IsEligible's gates for the DeD power's menu open, each fact read once.
; Only Interact_ShowMenu(abFromPower) calls it, after PowerPressed refused a caster / target mid-scene and a
; creature target and Interact_ShowMenu routed a downed target and checked the locks: the scene, the target's
; creature test and the target's downed test are not asked again, the player caster skips the child / dead tests
; (never true while casting), the late re-checks are left to the actions (each _Execute runs IsEligible).
Bool Function _MenuOpenEligible(Actor akCaster, Actor akTarget)
    If !bEnabled
        Debug.Trace("[SNBaka] menu open gate: blocked - master switch off -- S378")
        Return False
    EndIf
    If !akCaster || !akTarget
        Return False
    EndIf
    Bool casterIsPlayer = akCaster == PlayerRef
    If akTarget.IsChild() || (!casterIsPlayer && akCaster.IsChild())   ; REV-146a child boundary, first
        Debug.Trace("[SNBaka] child-boundary REFUSE [menu open]: engine-marked child - no module action (REV-146a) -- S378")
        Return False
    EndIf
    If akTarget.IsDead() || (!casterIsPlayer && akCaster.IsDead())
        Debug.Trace("[SNBaka] menu open gate: blocked - actor dead -- S378")
        Return False
    EndIf
    If _IsDownedAny(akCaster)
        Debug.Trace("[SNBaka] menu open gate: blocked - the caster is downed -- S378")
        Return False
    EndIf
    If _IsCreatureActor(akCaster)   ; a transformed player (werewolf, vampire lord): no human actions
        Debug.Trace("[SNBaka] menu open gate: blocked - the caster has a creature skeleton -- S378")
        Return False
    EndIf
    If _IsScenePending(akCaster) || _IsScenePending(akTarget)
        Debug.Trace("[SNBaka] menu open gate: blocked - scene latch held -- S378")
        Return False
    EndIf
    Float maxDist = fMaxInteractionDistance
    If !casterIsPlayer
        maxDist = fNPCInteractionDistance
    ElseIf fApproachWalkCeiling > maxDist
        maxDist = fApproachWalkCeiling
    EndIf
    If maxDist > 0.0
        Float dist = akCaster.GetDistance(akTarget)
        If dist > maxDist
            Debug.Trace("[SNBaka] menu open gate: blocked - distance " + dist + " > " + maxDist + " -- S378")
            Return False
        EndIf
    EndIf
    If akCaster.IsInCombat()   ; the target is not downed here (Interact_ShowMenu routed that already)
        Debug.Trace("[SNBaka] menu open gate: blocked - the caster is in combat, the target not downed -- S378")
        Return False
    EndIf
    If !_PlayerTargetAdmitted(akCaster, akTarget, "menu open")
        Return False
    EndIf
    If !casterIsPlayer && !_TargetSexAllowed(akTarget)
        Debug.Trace("[SNBaka] menu open gate: blocked - target sex not allowed by content filter -- S378")
        Return False
    EndIf
    If _bCooldownActive && casterIsPlayer
        Debug.Trace("[SNBaka] menu open gate: blocked - player action cooldown active -- S378")
        Return False
    EndIf
    If !casterIsPlayer
        Float now = Utility.GetCurrentGameTime()
        If now - StorageUtil.GetFloatValue(akCaster, "SNBaka.LastActionTime", 0.0) < (fNPCCooldown / 86400.0) \
                || now - _fLastNPCActionTime < (fNPCGlobalCooldown / 86400.0)
            Debug.Trace("[SNBaka] menu open gate: blocked - NPC cooldown -- S378")
            Return False
        EndIf
    EndIf
    Return True
EndFunction

; ---------------------------------------------------------------------------------------------
; Sex lookup that works on LEVELED actors.
;
; Actor.GetActorBase() returns the EDITOR base object. For the generic leveled NPCs that make up
; most of the world (bandits, forsworn, vampires, most guards) that editor base is a TEMPLATE
; SHELL -- e.g. dunPOILvlBanditMissileAggro1536 (07F89F:Skyrim.esm) -- which carries a Template
; (TPLT) pointing at a leveled character list plus TemplateFlags including Traits. Because sex
; lives in the Traits flag, the shell's own ACBS sex field is an unused placeholder that reads
; MALE, and its Race field is likewise junk (FoxRace on that record). The real sex only exists on
; the game-generated base created when the leveled list resolves at spawn time.
;
; Actor.GetLeveledActorBase() (SKSE) returns exactly that generated base. Per SKSE's own Actor.psc:
;   "Obtains a leveled actor's 'fake' base (the one generated by the game when the actor is
;    leveled. This differs from GetActorBase which will return the editor base object)"
;
; Symptom of getting this wrong: a visibly female bandit reads as male, so every anatomically
; gated action hits a bare Return -- no animation, no log, no notification. Unique named NPCs
; (no template) work fine, which makes the failure look intermittent rather than systematic.
;
; Returns 0 male, 1 female, -1 unknown/none.
Int Function _SexOf(Actor akActor) Global
    If !akActor
        Return -1
    EndIf
    ActorBase bse = akActor.GetLeveledActorBase()
    If !bse
        ; Non-leveled actors (uniques, the player) can return None here -- fall back to the editor
        ; base, which for them IS the real record.
        bse = akActor.GetActorBase()
    EndIf
    If !bse
        Return -1
    EndIf
    Return bse.GetSex()
EndFunction

; Returns True if the actor has a female body (sex == 1).
; Used to gate anatomically-specific actions at the function level.
Bool Function HasFemaleBody(Actor akActor)
    If !akActor
        Return False
    EndIf
    Return _SexOf(akActor) == 1
EndFunction

; iTargetSex gate, shared by IsEligible (the ~24 "initiate an interaction" actions) AND Escalate_Execute
; directly — Escalate doesn't call IsEligible (it acts on an already-downed victim, not a fresh
; interaction, so the distance/combat/cooldown checks don't apply), so without this call it was NOT
; sex-gated at all: iTargetSex had zero effect on who Escalate could target, regardless of the setting.
; HelpUp/Release deliberately do NOT call this — recovering or releasing a downed victim should never be
; blocked by target sex.
; REV-145 3.3 (ruling (c), the baka-daemon.md REV-144 SS-C gate map): the three-level
; target-sex dropdown FOLDS this gate under SNBaka.TargetSexLevel. The retired
; iTargetSex property stays declared for save-member/VMAD compatibility but no
; longer gates anything; existing saves seed the level once from it
; (_SeedTargetSexLevel, the REV-144 bPlayerCanBeSpanked fold-in precedent).
;   Level 1 "Only female targets"                 -> female targets only (the old iTargetSex=1)
;   Level 2 "Male and female targets, male aggr." -> any target, MALE aggressors only
;   Level 3 "Anything goes"                       -> any target, any aggressor
Bool Function _TargetSexAllowed(Actor akTarget)
    If _TargetSexLevel() == 1 && !HasFemaleBody(akTarget)
        Return False
    EndIf
    Return True
EndFunction

; REV-145 3.3: the level of record (StorageUtil on None, save-persisted).
; Unknown/clamped values read as 1 -- never a silent behavior change on an
; unread value (the 6a discipline; conservative default = female-only).
Int Function _TargetSexLevel()
    Int iLevel = StorageUtil.GetIntValue(None, "SNBaka.TargetSexLevel", 1)
    If iLevel < 1 || iLevel > 3
        Return 1
    EndIf
    Return iLevel
EndFunction

; REV-145 3.3 one-shot seed from the retired keys (guarded, logged; the REV-144
; fold-in precedent). Existing saves: iTargetSex 1 -> L1 (female-only, behavior-
; preserving); 0 or 2 -> L3 (both/male-only target admission preserved; no level
; covers male-only targets, the closest target-admission-preserving level is L3).
; Fresh boots: L1 (female-only, the conservative reading -- same default class
; as the PlayerTargetPolicy DEFAULT OFF ruling).
; S458 creature (Misc Dev, user: "Let's make creature downed and baka action on by default and able to target the player. If
; they don't want the animal scenes they likely wouldn't have them installed"; ruling: existing saves switched on once):
; Creature Escalation and Can Target the Player on, once per save - after that the player's menu choice sticks.
Function _SeedCreatureDefaults()
    If StorageUtil.GetIntValue(None, "SNBaka.CreatureDefaults.S458", 0) == 1
        Return
    EndIf
    StorageUtil.SetIntValue(None, "SNBaka.CreatureDefaults.S458", 1)
    Debug.Trace("[SNBaka] creature defaults: Creature Escalation " + bCreatureEscalation + " -> True, Can Target the Player " + bCreatureOnPlayer + " -> True (once per save) -- S458 creature")
    bCreatureEscalation = True
    bCreatureOnPlayer = True
EndFunction

Function _SeedTargetSexLevel()
    If StorageUtil.GetIntValue(None, "SNBaka.TargetSexLevel.Seeded", 0) == 1
        Return
    EndIf
    Int v = 1
    If !_bFreshBoot && iTargetSex != 1
        v = 3
    EndIf
    StorageUtil.SetIntValue(None, "SNBaka.TargetSexLevel", v)
    StorageUtil.SetIntValue(None, "SNBaka.TargetSexLevel.Seeded", 1)
    If _bFreshBoot
        _Log("[SNBaka] target-sex level SEEDED: L" + v + " (fresh boot -- female-only default, REV-145)")
    Else
        _Log("[SNBaka] target-sex level SEEDED: L" + v + " (existing save -- seeded from retired iTargetSex=" + iTargetSex + ", REV-145)")
    EndIf
EndFunction

; REV-145 3.3: LEVEL-2 AGGRESSOR-SEX HELPER (the REV-144 SS-C surfaced conflict:
; level-2's male-aggressor constraint had no aggressor-side sex check). First
; consumer = the daemon's pair selection; the escalation funnel sites adopt it
; as they are touched. Level 1: no aggressor constraint (targets are female-only
; at the target gate). Level 2: the initiator must be male. Level 3: no
; constraint. Reason-coded sentinel on the refuse leg only (the admit is the
; common path; the SS-C receipt rides the daemon pair log).
Bool Function _AggressorSexAllowed(Actor akInitiator, String asSite)
    If _TargetSexLevel() != 2
        Return True
    EndIf
    If _SexOf(akInitiator) == 0
        Return True
    EndIf
    _Log("[SNBaka] aggressor-sex REFUSED: L2 requires male aggressors (site=" + asSite + ", initiator=" + akInitiator.GetDisplayName() + ") -- REV-145")
    Return False
EndFunction

; ============================================================
; REV-144 4.2 — CENTRAL PLAYER-TARGET POLICY (rev-55a required deliverable)
; ============================================================
; User ruling: ONE central admission function, blanket across the ENTIRE Baka
; module (fresh interactions, the escalation funnel, spank/slap lanes, every
; creature lane, and -- at the daemon build -- both ambient modes: Mephala and
; Molag-Bal consult this same policy at candidate selection). StorageUtil class
; SNBaka.PlayerTargetPolicy, PLAYER-KEYED, DEFAULT OFF (0 = refuse NPC-initiated
; player-targeting). MCM-controlled -- the toggle builds with the baka-daemon MCM
; session; its label/tooltip is a pending-approvals DRAFT (gated, §7).
;
; MIGRATION (the bPlayerCanBeSpanked fold-in; DECIDED + SURFACED at REV-144):
; RETIRED AT REV-159 (dogfood 2.5 verdict). The v1 continuity read seeded the
; policy from the retired spank property's save value -- but that property's
; compile-time default is TRUE, so a save that NEVER WROTE the property reads
; TRUE and is indistinguishable from a save that deliberately set it TRUE
; (dogfood receipt: "[SNBaka] player-target policy SEEDED: ON (1) (existing
; save -- seeded from retired bPlayerCanBeSpanked=TRUE, REV-144)" while the
; user's old spank setting was OFF). The inheritance claim is also retired
; from the MCM tooltip (register entry 30a already dropped the sentence; the
; seed now matches the tooltip's promise). The corrected rule: the policy
; seeds OFF in BOTH branches (fresh boot AND existing save); a one-shot v2
; correction pass (Seeded2 key) resets the wrongly-inherited ON values that
; the v1 seed produced, then never runs again. The retired properties
; (bPlayerCanBeSpanked / bPlayerCanBeTarget) stay declared for save-member +
; esp-VMAD compatibility; they no longer gate anything and are no longer read.
Int Function _PlayerTargetPolicy()
    Return StorageUtil.GetIntValue(PlayerRef, "SNBaka.PlayerTargetPolicy", 0)
EndFunction

Function _SeedPlayerTargetPolicy()
    If !PlayerRef
        Return
    EndIf
    If StorageUtil.GetIntValue(PlayerRef, "SNBaka.PlayerTargetPolicy.Seeded2", 0) == 1
        Return
    EndIf
    Int iPrior  = StorageUtil.GetIntValue(PlayerRef, "SNBaka.PlayerTargetPolicy", 0)
    Int iV1Ran  = StorageUtil.GetIntValue(PlayerRef, "SNBaka.PlayerTargetPolicy.Seeded", 0)
    If iV1Ran == 1 && iPrior == 1
        ; the v1 unreliable-inheritance seed produced this ON value -- correct
        ; it to the ruled default (the user's authority: the boot value is OFF).
        _Log("[SNBaka] player-target policy CORRECTED: ON (1) -> OFF (0) (the REV-144 continuity seed inherited from retired bPlayerCanBeSpanked, whose TRUE default cannot distinguish set-TRUE from never-written -- inheritance retired, DEFAULT OFF, REV-159)")
    ElseIf iV1Ran == 0
        _Log("[SNBaka] player-target policy SEEDED: OFF (0) (DEFAULT OFF, no inheritance -- REV-159)")
    Else
        _Log("[SNBaka] player-target policy seed v2 pass: already OFF (0) -- no change (REV-159)")
    EndIf
    StorageUtil.SetIntValue(PlayerRef, "SNBaka.PlayerTargetPolicy", 0)
    StorageUtil.SetIntValue(PlayerRef, "SNBaka.PlayerTargetPolicy.Seeded", 1)
    StorageUtil.SetIntValue(PlayerRef, "SNBaka.PlayerTargetPolicy.Seeded2", 1)
EndFunction

; The central admission check. Returns True = this action MAY target the player.
; Unconditional passes: target is not the player; PLAYER-OWN action (initiator ==
; PlayerRef -- the Execute pattern: buttons/power/crosshair initiations stay
; ungated, the user's deliberate choice is never second-guessed). Otherwise the
; central policy is consulted, with a per-site reason code on the §5 sentinel
; (unconditional trace on BOTH admit and refuse).
; Consumers: IsEligible (paired executors), the daemon scan sites
; (mode.scan / mode.downed), and since REV-156 the NPC-on-player tattoo
; action lane (site "MarkPlayer", MarkPlayer_Execute — the action-lane
; consumer per the 3.5 pre-check; the player's own dialogue-commanded
; application stays ungated per the Execute pattern).
Bool Function _PlayerTargetAdmitted(Actor akInitiator, Actor akTarget, String asSite, Bool abDirected = False, String asAction = "")
    If !akTarget || akTarget != PlayerRef
        Return True
    EndIf
    If akInitiator == PlayerRef
        Return True
    EndIf
    If _bDTPlayerOK && _sDTAct != "" && (asAction == _sDTAct || (asAction == "" && _sDTAct == "-"))   ; S494d: only the approach's own action
        _Log("[SNBaka] player-target ADMITTED: the player said yes to a Dirty Talk approach (site=" + asSite + ", action=" + asAction + ") -- S494c")
        Return True
    EndIf
    String sWho = "None"
    If akInitiator
        sWho = akInitiator.GetDisplayName()
    EndIf
    If abDirected
        _Log("[SNBaka] player-target ADMITTED: directed by the player (site=" + asSite + ", initiator=" + sWho + ") -- S467")
        Return True
    EndIf
    If _PlayerTargetPolicy() == 1
        _Log("[SNBaka] player-target ADMITTED: policy ON (site=" + asSite + ", initiator=" + sWho + ") -- REV-144 central gate")
        Return True
    EndIf
    If _PlayerTargetPolicy() == 2
        If _AskCandidateSite(asSite)
            _Log("[SNBaka] player-target ADMITTED: policy ASK, a candidate site - the ask comes when the action starts (site=" + asSite + ", initiator=" + sWho + ") -- S467")
            Return True
        EndIf
        Return _PlayerTargetAsk(akInitiator, asSite, asAction)
    EndIf
    _Log("[SNBaka] player-target REFUSED: policy OFF (site=" + asSite + ", initiator=" + sWho + ") -- REV-144 central gate")
    Return False
EndFunction

; ============================================================
; S467 - the "Ask" player-target level (SNBaka.PlayerTargetPolicy 2). User: "one more setting level for baka action
; that allows player targeting, but asks with a popup before executing the action ... different deny types
; (silent/spoken refusal) like SL actions do". The box is DeDService.AskChoice (the game's own message box); its answer
; arrived as "DeD_Ask" (S467b: the ask is the Framework's, DeD_ModuleHost.PlayerConsent). Texts DRAFT (register 146).
; ============================================================
; S467b: the ask itself is the Framework's (DeD_ModuleHost.PlayerConsent), shared with every module.

; The sites that only pick candidates: under Ask the player stays in the pool; the action's own gate asks.
Bool Function _AskCandidateSite(String asSite)
    If StringUtil.Find(asSite, ".scan") >= 0 || StringUtil.Find(asSite, ".downed") >= 0
        Return True
    EndIf
    If StringUtil.Find(asSite, "lane.roster") == 0 || StringUtil.Find(asSite, "twostage.") == 0
        Return True
    EndIf
    Return asSite == "FindCreatureVictim" || asSite == "menu open"
EndFunction

; The box text: what the NPC wants to do. "@" = the target (you / the player's name), "#" = the target's (your / name's).
String Function _AskPhrase(String asAction, String asSite)
    String a = asAction
    If a == ""
        a = asSite
    EndIf
    If a == "BackHug"
        Return "hug @ from behind"
    ElseIf a == "BackHugMolest"   ; S467 Ask level
        Return "hug @ from behind and grope @"
    ElseIf a == "FrontHug"
        Return "hug @"
    ElseIf a == "ArmHold"
        Return "take hold of # arm"
    ElseIf a == "KissLove"
        Return "kiss @"
    ElseIf a == "ForcedKiss"
        Return "steal a kiss from @"
    ElseIf a == "TouchBreasts"
        Return "touch # breasts"
    ElseIf a == "SuckBreasts"
        Return "suck # breasts"
    ElseIf a == "ExaminePrivates"
        Return "examine # privates"
    ElseIf a == "PlayPrivates"
        Return "play with # privates"
    ElseIf a == "FondlePussy"
        Return "fondle @ between the legs"
    ElseIf a == "OralOnTarget"
        Return "go down on @"
    ElseIf a == "WombHit"
        Return "strike @ in the belly"
    ElseIf a == "Flirt"
        Return "flirt with @"
    ElseIf a == "FlirtFace"
        Return "admire # face up close"
    ElseIf a == "FlirtBreast"
        Return "run a hand across # chest"
    ElseIf a == "FlirtPussy"
        Return "brush a hand between # legs"
    ElseIf a == "CapturedInspect"
        Return "inspect @"
    ElseIf a == "Investigate"
        Return "search @"
    ElseIf a == "Subdue"
        Return "subdue @"
    ElseIf a == "Struggle"
        Return "wrestle with @"
    ElseIf a == "ChokeHug" || a == "ChokeHelpless"
        Return "choke @"
    ElseIf a == "PinHelpless"
        Return "pin @ down"
    ElseIf a == "DrugFood"
        Return "drug @"
    ElseIf a == "DrunkExploit"
        Return "take advantage of @"
    ElseIf a == "ShowingOffBody"
        Return "show off for @"
    ElseIf a == "Spanking" || a == "SpankTarget"
        Return "spank @"
    ElseIf a == "SlapFace"
        Return "slap @"
    ElseIf a == "EscalateFunnel" || a == "EscalateValidate" || a == "Escalate" || a == "CreatureEscalate"
        Return "have sex with @"
    ElseIf a == "CreatureOnDowned" || a == "CreatureHitFollower"
        Return "have its way with @"
    EndIf
    Return "do something to @"
EndFunction

; The reaction-lane fan on the player: policy ON, or Ask with a fresh Allow for this NPC (S467b: the Framework's).
Bool Function _PlayerTargetFanOK(Actor akInitiator)
    Int pol = _PlayerTargetPolicy()
    If pol == 1
        Return True
    EndIf
    Return pol == 2 && (DeD_ModuleHost.PlayerConsentAllowed(akInitiator) || DeD_ModuleHost.PlayerHelpless())
EndFunction

Bool Function _PlayerTargetAsk(Actor akInitiator, String asSite, String asAction)
    If asAction == "HelpUp" || asAction == "Release" || asAction == "CallOff"
        _Log("[SNBaka] player-target ADMITTED: policy ASK, " + asAction + " ends something - no ask -- S467")
        Return True
    EndIf
    Bool ok = DeD_ModuleHost.PlayerConsent(akInitiator, _AskPhrase(asAction, asSite), asSite)
    _Log("[SNBaka] player-target policy ASK -> " + ok + " (site=" + asSite + ", action=" + asAction + ") -- S467b")
    Return ok
EndFunction

; ============================================================
; REV-145 — THE BAKA AMBIENT DAEMON (Mephala Mode / Molag Bal Mode)
; ============================================================
; Spec of record: baka-daemon.md REV-144 SS-A..SS-D + the REV-134e design pass
; (planner text verbatim). ONE daemon, two vocabularies (the module boundary
; respected): Baka = SECOND CONSUMER of the GS service class -- the arbiter/
; scan/floor patterns are copied shape, never merged scripts.
;   StorageUtil class SNBaka (on None, save-persisted, the GSAnim.Muse pattern):
;     SNBaka.MephalaMode   1 = ambient thought-seeding mode ON (45s tick since REV-146a, 60s per-actor)
;     SNBaka.MolagBalMode  1 = ambient overdrive ON (15s tick, 30s per-actor, no LLM, no thoughts)
;   Mode names = USER-AUTHORED, register-cited (17b precedent; entry 30/REV-134e (e)).
; Session-scoped by StorageUtil save-persistence exactly like GSAnim.Muse (the
; GS toggle-scope precedent -- SURFACED: same behavior, flags persist in saves).
; TIMER ANCHOR: the scan clock re-stamps at tick time (the GS interval-clock
; pattern); the per-actor action clock stamps at ACTION START (137f generalized
; at REV-144 SS-B(f)) -- SNBaka.DaemonLast, GAME-time, per-actor.
; Molag-Bal preempts Mephala when both ON (the GS overdrive-preempts-muse
; arbiter precedent). Multi-actor: Molag-Bal permitted (137f precedent,
; per-actor bookkeeping, no single-flight gate); Mephala ONE pending action
; at a time.

Actor[] _daemonPool
Actor[] _daemonDownedPool           ; REV-146a Task 8: downed actors stay POOL-ELIGIBLE as targets
Int _iDaemonDownedCount   = 0      ; REV-146a Task 8: valid entries in _daemonDownedPool
; [REV-174 D3 LEG 4] the Mephala pending-pair state (_akMephalaInitiator/
; _akMephalaTarget/_iMephalaBand/_bMephalaPending) REMOVED with
; _DaemonMuseAsk; single-in-flight lives on _bLanePending.

; REV-145 3.6: the two mode toggles (Prisma footer buttons + MCM both route here).
; Names/notifications USER-AUTHORED (register-cited); ASCII throughout.
Function _MephalaToggle()
    Int v = 1 - StorageUtil.GetIntValue(None, "SNBaka.MephalaMode", 0)
    StorageUtil.SetIntValue(None, "SNBaka.MephalaMode", v)
    If v == 1
        ; REV-169 leg 6 (user ruling 2026-10-28: all four DeD modes expire at
        ; 3600s -- the "forgot-it-is-on" residue guard): Mephala had NO
        ; auto-expire (manual toggle only). Stamp the 1h guard; the tick checks it.
        StorageUtil.SetFloatValue(None, "SNBaka.MephalaExpireAt", Utility.GetCurrentRealTime() + 3600.0)
        Debug.Notification("Mephala Mode - on. The web of whispers stirs.")   ; REV-174a D5 " - " sweep
        _Log("[SNBaka] daemon mode ON: Mephala (45s/60s) -- REV-146a cadence")
    Else
        _bLanePending = False
        _akLaneSubject = None
        _sLaneMode = ""
        StorageUtil.SetFloatValue(None, "SNBaka.MephalaExpireAt", 0.0)
        Debug.Notification("Mephala Mode - off.")   ; REV-174a D5 " - " sweep
        _Log("[SNBaka] daemon mode OFF: Mephala -- REV-145")
    EndIf
    _DaemonArm()
    _PushModeStates()
EndFunction

Function _MolagBalToggle()
    Int v = 1 - StorageUtil.GetIntValue(None, "SNBaka.MolagBalMode", 0)
    StorageUtil.SetIntValue(None, "SNBaka.MolagBalMode", v)
    If v == 1
        ; REV-169 leg 6: the 1h guard, same as Mephala above.
        StorageUtil.SetFloatValue(None, "SNBaka.MolagBalExpireAt", Utility.GetCurrentRealTime() + 3600.0)
        Debug.Notification("Molag Bal Mode - on. The ball begins.")   ; REV-174a D5 " - " sweep
        _Log("[SNBaka] daemon mode ON: Molag Bal (15s/30s, no thoughts) -- REV-145")
    Else
        StorageUtil.SetFloatValue(None, "SNBaka.MolagBalExpireAt", 0.0)
        Debug.Notification("Molag Bal Mode - off.")   ; REV-174a D5 " - " sweep
        _Log("[SNBaka] daemon mode OFF: Molag Bal -- REV-145")
    EndIf
    _DaemonArm()
    _PushModeStates()
EndFunction

; REV-147 Feature B: push the live mode-button ON/OFF highlight to the open panel.
; Papyrus is the arbiter (the flags above); the DLL relays the payload to JS. Called
; at panel open and after every toggle, so the footer buttons always mirror the flags.
Function _PushModeStates()
    Int iMeph  = StorageUtil.GetIntValue(None, "SNBaka.MephalaMode", 0)
    Int iMolag = StorageUtil.GetIntValue(None, "SNBaka.MolagBalMode", 0)
    SNBakaUI.SetModeStates(iMeph == 1, iMolag == 1)
    _Log("[SNBaka][PANEL] mode states pushed: Mephala=" + iMeph + " MolagBal=" + iMolag)
EndFunction

; REV-147 Feature B: the footer mode buttons (numeric 900/901) now arrive on their own
; DLL dispatch that KEEPS THE PANEL OPEN (the bridge intercepts the ids before the
; modal unfocus/hide path -- the REV-146a JS design intent "both modes toggled in one
; visit" is now actually true bridge-side). Papyrus arbitrates exactly as before; the
; toggles push the new highlight state back through _PushModeStates.
Function _MenuModeButton(Int aiWhich)
    If aiWhich == 900
        _Log("[SNBaka][PANEL] mode button 900 (Mephala) - panel stays open")
        _MephalaToggle()
    ElseIf aiWhich == 901
        _Log("[SNBaka][PANEL] mode button 901 (Molag Bal) - panel stays open")
        _MolagBalToggle()
    Else
        _Log("[SNBaka][PANEL] mode button: unknown id " + aiWhich + " - ignored")
    EndIf
EndFunction

; Arm/disarm the shared tick: Molag-Bal cadence (15s) preempts Mephala (30s)
; when both ON (the GS arbiter ElseIf discipline). Both off = disarmed (the
; multiplexer drops the daemon leg; zero cost, same as GS flags-off idle).
Function _DaemonArm()
    Int iMolag = StorageUtil.GetIntValue(None, "SNBaka.MolagBalMode", 0)
    Int iMeph  = StorageUtil.GetIntValue(None, "SNBaka.MephalaMode", 0)
    If iMolag == 1
        _fBakaDaemonNextRT = Utility.GetCurrentRealTime() + StorageUtil.GetFloatValue(None, "SNBaka.MolagBalCadence", 60.0)
    ElseIf iMeph == 1
        _fBakaDaemonNextRT = Utility.GetCurrentRealTime() + StorageUtil.GetFloatValue(None, "SNBaka.MephalaCadence", 60.0)
    Else
        _fBakaDaemonNextRT = 0.0
    EndIf
    _ArmRealtimeTimer()
EndFunction

; The tick (receipt standard: EVERY leg sentinel'd, ASCII, unconditional -- the
; 137f precedent template). Combat suspend: player in combat = early return,
; scan clock NOT re-stamped (resumes cleanly at cadence; the GS MuseTick
; pattern, ruling rev-9 (b)). 1h expiry guard since REV-169 leg 6 (SNBaka.MephalaExpireAt / MolagBalExpireAt, checked in _DaemonTick);
; so the GS expiry clock-pause leg has no equivalent here -- SURFACED, not
; silently dropped.
Function _DaemonTick()
    ; REV-167c 2.2 (community performance fold, the lazy-string shape): the
    ; tick-opportunity concatenation (two StorageUtil reads + _TargetSexLevel()
    ; + the string build) ran every cadence BEFORE the bDebugLog check --
    ; Papyrus evaluates arguments first, so the construction cost was paid
    ; even with logging off. Construction now gated behind the flag; the
    ; trace string itself is unchanged.
    If bDebugLog
        _Log("[SNBaka] daemon tick opportunity (Mephala=" + StorageUtil.GetIntValue(None, "SNBaka.MephalaMode", 0) + " MolagBal=" + StorageUtil.GetIntValue(None, "SNBaka.MolagBalMode", 0) + ", level L" + _TargetSexLevel() + ") -- REV-145")
    EndIf
    If PlayerRef.IsInCombat()
        ; REV-167c 2.1 (community performance fold, by-concept): the
        ; overdue-deadline re-request loop. This early Return left
        ; _fBakaDaemonNextRT in the past (overdue); _ArmRealtimeTimer clamps
        ; registration to RegisterForSingleUpdate(0.1) when the next deadline
        ; is <= now -- so every 0.1s OnUpdate re-fires _DaemonTick, which hits
        ; this same combat early-return, forever: the spin loop (the finder's
        ; "repeated 0.1-second update requests" headline). Fix per their
        ; shape: advance the deadline by 5s on the blocked leg -- an idle
        ; re-check cadence during combat, never a spin. DIVERGENCE FROM
        ; REV-145 NAMED: the old receipt said "clock unspent -- resumes
        ; cleanly at cadence"; the +5s advances ARE spent, so post-combat the
        ; next tick lands within <=5s of combat end (a bounded, receipted
        ; drift from the instant-resume intent -- not silently dropped).
        _fBakaDaemonNextRT = _fBakaDaemonNextRT + 5.0
        _Log("[SNBaka] daemon suspend-player-combat: tick skipped, deadline +5s (idle re-check, no spin) -- REV-167c 2.1")
        Return
    EndIf
    Int iMolag = StorageUtil.GetIntValue(None, "SNBaka.MolagBalMode", 0)
    Int iMeph  = StorageUtil.GetIntValue(None, "SNBaka.MephalaMode", 0)
    ; REV-169 leg 6 (user ruling 2026-10-28): the 1h "forgot-it-is-on" guard.
    ; Mephala/Molag Bal had NO auto-expire (manual toggles only). The tick is
    ; the guard point: expired = call the user's own toggle (reuses the shipped
    ; OFF notification verbatim -- no new user-facing string), sentinel first.
    ; Molag-Bal checked first (it preempts); each leg Returns -- the disarmed
    ; re-arm inside the toggle sets the next deadline correctly.
    Float fNowRT = Utility.GetCurrentRealTime()
    Float fExpMolag = StorageUtil.GetFloatValue(None, "SNBaka.MolagBalExpireAt", 0.0)
    Float fExpMeph  = StorageUtil.GetFloatValue(None, "SNBaka.MephalaExpireAt", 0.0)
    If iMolag == 1 && fExpMolag > 0.0 && fNowRT >= fExpMolag
        _Log("[SNBaka] daemon mode auto-expire (1h guard): Molag Bal -- REV-169")
        _MolagBalToggle()
        Return
    EndIf
    If iMeph == 1 && fExpMeph > 0.0 && fNowRT >= fExpMeph
        _Log("[SNBaka] daemon mode auto-expire (1h guard): Mephala -- REV-169")
        _MephalaToggle()
        Return
    EndIf
    Int iMode = 0   ; 2 = Molag-Bal (preempts), 1 = Mephala
    If iMolag == 1
        iMode = 2
    ElseIf iMeph == 1
        iMode = 1
    EndIf
    If iMode == 0
        _fBakaDaemonNextRT = 0.0
        _Log("[SNBaka] daemon refuse: both modes off at tick -- disarmed")
        Return
    EndIf
    ; [REV-178d Leg 1] the tick-entry re-stamp is REMOVED (S244 verdict,
    ; 2026-11-04: armed-at-tick = every pending-blocked tick burned a full
    ; cadence slot of pure waiting -- the 65s-ask starvation case, 4-5 lost
    ; Molag slots per in-flight answer). A cadence slot is consumed only when
    ; an ask actually DISPATCHES (_DaemonTwoStageAsk arms there now); ticks
    ; that dispatch nothing fall to the 5s idle re-arm at the tail of this
    ; tick. Cadence keys unchanged (SNBaka.MolagBalCadence 15s /
    ; SNBaka.MephalaCadence 45s defaults, MCM sliders per REV-159 5.2).
    ; REV-159 (dogfood 2.2): the tattoo ambient exposure roll is DECOUPLED from
    ; the daemon tick -- it now rides its own multiplexer cadence
    ; (_STAmbientStart, 30s) so the observed-cue rolls with the modes OFF
    ; (the dogfood finding: modes-off = silence). Roll chance + cooldown are
    ; unchanged (module-owned). This call site is RETIRED; banner per the
    ; ruleset. The v1 heartbeat ObservationPass remains RETIRED (REV-156).
    ; SNBaka_SlaveTatsModule.AmbientExposurePass()   ; RETIRED at REV-159
    If _bLanePending
        ; [REV-178a Leg 7] AGE-STAMP RECLAIM: a pending ask older than 30s
        ; real-time is a lost callback (wedge), never a live ask -- named
        ; sentinel (mode + actor), reclaim, let the tick proceed.
        If Utility.GetCurrentRealTime() - _fLanePendingStamp > 30.0
            String sRe = _sLaneMode
            If _akLaneSubject
                sRe = sRe + ", actor=" + _akLaneSubject.GetDisplayName()
            EndIf
            _Log("[SNBaka] pending-gate RECLAIM (>30s real-time, " + sRe + ") -- REV-178a Leg 7")
            _bLanePending = False
            _akLaneSubject = None
            _sLaneMode = ""
        Else
            _Log("[SNBaka] daemon refuse: busy (two-stage ask pending) -- one pending ask at a time -- REV-174 D3")
            Return
        EndIf
    EndIf
    _DaemonAttempt(iMode)
    ; [REV-178d Leg 1] IDLE-DEADLINE GUARD: with arming moved to the dispatch
    ; site, a tick that dispatched nothing leaves the deadline in the past;
    ; the multiplexer would clamp registration to 0.1s and spin (the
    ; REV-167c 2.1 class). Advance by a 5s idle re-check instead -- bounded,
    ; sentinel'd, and pending-blocked ticks cost 5s, never a cadence slot.
    If _fBakaDaemonNextRT > 0.0 && _fBakaDaemonNextRT <= Utility.GetCurrentRealTime()
        _fBakaDaemonNextRT = Utility.GetCurrentRealTime() + 5.0
        _Log("[SNBaka] daemon idle re-arm (+5s, no ask dispatched this tick) -- REV-178d Leg 1")
    EndIf
EndFunction

; REV-145 3.2: THE CANDIDATE POOL (paired-action _DaemonScan; the GS service-class
; pattern, Baka-side filters). Radius 2500 (fDaemonRadius precedent), loaded/alive/
; not-combat, plus the Baka busy guards (SNBaka.Locked, downed, mid sex scene,
; creature skeleton). Seated/idle candidates are ADMITTED as candidates when the
; REV-135/136/137 idle-interrupt service is present (the REV-87/88/89 seated-
; candidate question resolved interrupt-then-fire per the 2026-10-20 ruling (d)):
; class 1/2 (furniture sit / idle-marker hold) enter the pool and are exited at
; fire time; essential classes (-1 sleep, -2 downed, -3 mounted, -4 swimming,
; -5 sneaking) never enter. Without the GS esp there is no class read and no
; interrupt: seated candidates are refused reason-coded (the old exclusion, now
; named instead of silent -- the REV-90 rider class).
; REV-146a Task 2: the child boundary gates the POOL itself (belt-and-braces
; with IsEligible's own gate; the pool refuse is named).
; REV-146a Task 8 (user ruling: downed follow-up "should happen sometimes"):
; DOWNED actors are NO LONGER pool-refused — they enter the separate
; _daemonDownedPool and stay eligible as TARGETS with a downed-family action
; subset at fire time (_DaemonDownedAction below). Downed actors still never
; INITIATE (IsEligible's downed-initiator gate). Children are refused at BOTH
; pools (Task 2). Executor class per ruling: forced/intimate/strip/tattoo;
; NEVER Execute; player-target policy + target-sex gates unchanged (they run
; at target selection AND the fire-time IsEligible recheck).
Int Function _DaemonScan()
    If !_daemonPool || _daemonPool.Length < 64
        _daemonPool = New Actor[64]
    EndIf
    If !_daemonDownedPool || _daemonDownedPool.Length < 32
        _daemonDownedPool = New Actor[32]
    EndIf
    Int n = 0
    Int nd = 0
    Bool bGSPresent = _GSPresent()
    Actor[] akAll = PO3_SKSEFunctions.GetActorsByProcessingLevel(0)
    Int i = 0
    While i < akAll.Length && (n < 64 || nd < 32)
        Actor ak = akAll[i]
        If !ak || ak == PlayerRef || ak.IsDead() || ak.IsInCombat() || ak.GetDistance(PlayerRef) > 2500.0
            ; walk-neutral: never-candidates, no sentinel (the pool census logs n)
        ElseIf ak.IsChild()
            ; REV-146a Task 2: the child boundary gates the pool itself.
            _Log("[SNBaka] daemon pool refuse: child-boundary (" + ak.GetDisplayName() + ") -- REV-146a")
        ElseIf _IsCreatureActor(ak)
            _Log("[SNBaka] daemon pool refuse: creature-skeleton (" + ak.GetDisplayName() + ") -- REV-145")
        ElseIf IsInSexAnimation(ak) || StorageUtil.GetIntValue(ak, "SNBaka.Locked", 0) == 1
            _Log("[SNBaka] daemon pool refuse: busy (in-scene/locked) (" + ak.GetDisplayName() + ") -- REV-145")
        ElseIf _IsDownedAny(ak)
            ; REV-146a Task 8: downed actors are DOWNED-POOL candidates (targets
            ; only; the downed-family subset draws at fire). Named admission.
            _daemonDownedPool[nd] = ak
            nd += 1
            _Log("[SNBaka] daemon downed-pool admit: " + ak.GetDisplayName() + " (downed target candidate) -- REV-146a")
        ElseIf StorageUtil.GetStringValue(ak, "GSAnim.Pose", "") != ""
            _Log("[SNBaka] daemon pool refuse: busy (GS pose active) (" + ak.GetDisplayName() + ") -- REV-145")
        ElseIf !bGSPresent && ak.GetSitState() != 0
            _Log("[SNBaka] daemon pool refuse: busy (seated, no idle-svc) (" + ak.GetDisplayName() + ") -- REV-145")
        ElseIf bGSPresent && DeD_Idle.IdleClass(ak) < 0   ; S457 L7: the Framework's idle helper
            _Log("[SNBaka] daemon pool refuse: busy (essential idle class) (" + ak.GetDisplayName() + ") -- REV-145")
        Else
            _daemonPool[n] = ak
            n += 1
        EndIf
        i += 1
    EndWhile
    _iDaemonDownedCount = nd
    _Log("[SNBaka] daemon pool census: standing=" + n + " downed=" + nd + " -- REV-146a")
    Return n
EndFunction

; REV-146a Task 8: the DOWNED-FAMILY ACTION SUBSET (user ruling: forced/
; intimate/strip/tattoo executor class; NEVER Execute). Drawn only when the
; selected target is downed. Player-target policy + target-sex gates run at
; target selection and the fire-time IsEligible recheck (unchanged).
;   ForcedKiss, BackHugMolest, TouchBreasts, SuckBreasts, FondlePussy,
;   OralOnTarget, CapturedInspect, Strip, ApplyTattoo
String[] Function _DaemonDownedActionPool()
    String[] d = New String[9]
    d[0] = "ForcedKiss"
    d[1] = "BackHugMolest"
    d[2] = "TouchBreasts"
    d[3] = "SuckBreasts"
    d[4] = "FondlePussy"
    d[5] = "OralOnTarget"
    d[6] = "CapturedInspect"
    d[7] = "Strip"
    d[8] = "ApplyTattoo"
    Return d
EndFunction

; REV-145 3.4: arousal band on the INITIATOR (the REV-82 tiering chain read:
; band -> action-class subset). Same framework reads as GetDedArousal; no
; framework = tier 1 (mild -- never a silent extremity unlock).
Int Function _DaemonArousalTier(Actor ak)
    Int arousal = -1
    If SKSE.GetPluginVersion("OSLAroused") > 0
        arousal = OSLArousedNative.GetArousalNoSideEffects(ak) as Int
    Else
        If Quest.GetQuest("sla_Framework")    ; S420: untyped check, the type lives in the bridge
            arousal = SNBaka_ArousalBridge.SLArousal(ak)
        EndIf
    EndIf
    If arousal < 0
        Return 1
    EndIf
    If arousal >= 75
        Return 3
    ElseIf arousal <= 25
        Return 1
    EndIf
    Return 2
EndFunction

; ============================================================================
; REV-167 TRANCHE 3 (entry 44) -- THE UNIFIED SELECTION LADDER (consolidated
; spec "Ambient Modes -- Unified Selection Architecture" 3.1/3.3; rulings
; R-1..R-6). Defaults preserve R-1 (targeted Molag) + R-3 (unbanded default):
; both toggles read live, default OFF, keys on None (global).
; ============================================================================

; [REV-174 A3] RETIRED: the Madness toggle read. The R-2 dice-torrent shape is
; gone with randomization (A1); extremity is now the mode's default character.
; [REV-174 D1] Madness now also removed from the MCM surface entirely (user
; ruling 2026-10-30: redundant beside the dropdown's random options).

; [REV-174 A3] RETIRED: the Banded Actions toggle read. The lockout ladder's
; purpose died with the trust-the-LLM arc (banding retired, Molag
; de-randomized, idles re-admitted); the full pool ships premise-steered.

; R-5 (helper, inlined in _DaemonOptionsPool): WombHit leaves Mephala's options
; set ENTIRELY (not banded out -- absent, in every tier/toggle state). Band-3
; membership unchanged; mode membership is Molag-only. Papyrus array `New`
; sizes must be literals, so the strip is the band-3 set's fixed 29 -> 28 copy
; (the ONLY pool carrying WombHit -- verified against the band table above).

; 3.1/3.2: THE OPTIONS RENDER -- one tier read per consideration (the caller
; reads once, passes it; the same read feeds the pack context AND the ladder,
; no double reads). Banded OFF = base band 3 = the full set (R-3); Banded ON =
; base band = the initiator's tier (bands below LOCKED OUT -- lockout, not
; unlock). The mode filter then applies (R-5). Receipts: tier x lockout per
; consideration (8's "ladder receipts" gate) + the render's action count (8's
; "options completeness" gate).
String[] Function _DaemonOptionsPool(String asMode, Actor akInitiator, Int aiTier)
    ; [REV-174 A3] Banded RETIRED: base band is ALWAYS 3 (the full set,
    ; premise-steered -- the R-3 default made permanent). The tier rides as
    ; context only (the pack's arousalBand field).
    Int iBase = 3
    _Log("[SNBaka] ladder receipt: mode=" + asMode + " initiator=" + akInitiator.GetDisplayName() + " tier=" + aiTier + " banded=RETIRED -> full set offered (tier rides as context) -- REV-174 A3")
    String[] pool = _DaemonActionPool(iBase)
    If asMode == "Mephala"
        If pool.Length == 29
            ; the band-3 full set: strip WombHit (fixed 29 -> 28 copy)
            String[] m28 = New String[28]
            Int mi = 0
            Int mx = 0
            While mi < 29
                If pool[mi] != "WombHit"
                    m28[mx] = pool[mi]
                    mx += 1
                EndIf
                mi += 1
            EndWhile
            pool = m28
        EndIf
        _Log("[SNBaka] wombhit mode-scope: WombHit absent from Mephala's options render (R-5, every state) -- REV-167 t3")
    EndIf
    _Log("[SNBaka] options render: mode=" + asMode + " count=" + pool.Length + " -- REV-167 t3")
    Return pool
EndFunction

; ----------------------------------------------------------------------------
; REV-167 t3 2.4 -- THE 15.5 LOCK AUDIT (both trees, receipts):
;  * ADMISSION EXCLUSION (Baka): _DaemonScan refuses SNBaka.Locked=1,
;    in-scene, and GSAnim.Pose!="" actors at BOTH pools (the subject walk and
;    the target walk draw only from _daemonPool/_daemonDownedPool, which
;    exclude them) -- no mid-action actor can be selected on either side.
;  * ADMISSION EXCLUSION (GS): the GS-side candidate gates refuse posed actors
;    (the GSAnim.Pose check) and the seed/fire guards re-run _IsBusyElsewhere,
;    which consumes SNBaka.Locked + SNBaka.OnGround + SNAcheron.Held +
;    bleedout + foreign sex scenes + combat + furniture.
;  * FIRE-TIME RECHECK (Baka): OnBakaMuseConsideration + OnMolagConsideration
;    both re-verify SNBaka.Locked on BOTH actors between answer and dispatch
;    (the named "ongoing-action lock" sentinel) -- the race window is closed.
;  * FIRE-TIME RECHECK (GS): OnMuseConsideration (seed) + OnSheoConsideration
;    (fire) re-run _IsBusyElsewhere on the pending actor (named sentinels).
;  * BUSY-FLAG SET/CLEAR: SNBaka.Locked is set on every Baka action start and
;    cleared on every end path (the shipped busy flag the audit consumes; no
;    new state added); GSAnim.Pose is set at pose fire and cleared at pose end
;    (the 3s sweep backstops). The lock CONSUMES these flags -- this audit is
;    the receipt the spec asked for.
;  * MADNESS MULTI-PENDING (enumerated): the torrent is single-SLOT as built
;    (one _bMolagPending pair in flight at a time); its multi-actor character
;    is the dice casting ACROSS ticks at the 15s-class cadence, and the 15.5
;    lock serializes every in-flight pair so nothing stacks -- the 15.7
;    mitigation, load-bearing exactly as specced for Companions Only + 15s.
; ----------------------------------------------------------------------------

; REV-145 3.4: the ACTION -> CLASS -> EXTREMITY-BAND table of record (ruling (a):
; ALL module actions in the pool; Mephala subsets by band, Molag-Bal draws the
; full set; asset-guards stay UNCONDITIONAL in the executors (rev-55b) -- the
; pool never pre-clears them).
;   Band 1 (mild / social-affection):  Flirt, FlirtFace, FlirtBreast, FlirtPussy,
;     BackHug, FrontHug, KissLove, ArmHold, ShowingOffBody
;   Band 2 (mid / intimate-touch, tier 2+): ForcedKiss, TouchBreasts, SuckBreasts,
;     ExaminePrivates, PlayPrivates, FondlePussy, Spanking, DrunkExploit,
;     DrugFood, OralOnTarget, Investigate, CapturedInspect, Strip
;   Band 3 (aggressive/overpower, tier 3 only): Struggle, ChokeHug, ChokeHelpless,
;     WombHit, PinHelpless, Subdue, BackHugMolest
; STRUGGLE-CHAIN (ruling): forced/choke/wombhit-class REQUIRE the struggle first
; (see _DaemonIsStruggleChain). Strip is in the pool from day one (REV-144 6.x
; build, SS-B(a)); the player-side downed-menu tile stays its manual surface.
String[] Function _DaemonActionPool(Int aiBand)
    If aiBand < 1
        aiBand = 1
    ElseIf aiBand > 3
        aiBand = 3
    EndIf
    If aiBand == 1
        String[] pool1 = New String[9]
        pool1[0] = "Flirt"
        pool1[1] = "FlirtFace"
        pool1[2] = "FlirtBreast"
        pool1[3] = "FlirtPussy"
        pool1[4] = "BackHug"
        pool1[5] = "FrontHug"
        pool1[6] = "KissLove"
        pool1[7] = "ArmHold"
        pool1[8] = "ShowingOffBody"
        Return pool1
    ElseIf aiBand == 2
        String[] pool2 = New String[22]
        pool2[0] = "Flirt"
        pool2[1] = "FlirtFace"
        pool2[2] = "FlirtBreast"
        pool2[3] = "FlirtPussy"
        pool2[4] = "BackHug"
        pool2[5] = "FrontHug"
        pool2[6] = "KissLove"
        pool2[7] = "ArmHold"
        pool2[8] = "ShowingOffBody"
        pool2[9]  = "ForcedKiss"
        pool2[10] = "TouchBreasts"
        pool2[11] = "SuckBreasts"
        pool2[12] = "ExaminePrivates"
        pool2[13] = "PlayPrivates"
        pool2[14] = "FondlePussy"
        pool2[15] = "Spanking"
        pool2[16] = "DrunkExploit"
        pool2[17] = "DrugFood"
        pool2[18] = "OralOnTarget"
        pool2[19] = "Investigate"
        pool2[20] = "CapturedInspect"
        pool2[21] = "Strip"
        Return pool2
    EndIf
    String[] pool3 = New String[29]
    pool3[0] = "Flirt"
    pool3[1] = "FlirtFace"
    pool3[2] = "FlirtBreast"
    pool3[3] = "FlirtPussy"
    pool3[4] = "BackHug"
    pool3[5] = "FrontHug"
    pool3[6] = "KissLove"
    pool3[7] = "ArmHold"
    pool3[8] = "ShowingOffBody"
    pool3[9]  = "ForcedKiss"
    pool3[10] = "TouchBreasts"
    pool3[11] = "SuckBreasts"
    pool3[12] = "ExaminePrivates"
    pool3[13] = "PlayPrivates"
    pool3[14] = "FondlePussy"
    pool3[15] = "Spanking"
    pool3[16] = "DrunkExploit"
    pool3[17] = "DrugFood"
    pool3[18] = "OralOnTarget"
    pool3[19] = "Investigate"
    pool3[20] = "CapturedInspect"
    pool3[21] = "Strip"
    pool3[22] = "Struggle"
    pool3[23] = "ChokeHug"
    pool3[24] = "ChokeHelpless"
    pool3[25] = "WombHit"
    pool3[26] = "PinHelpless"
    pool3[27] = "Subdue"
    pool3[28] = "BackHugMolest"
    Return pool3
EndFunction

; REV-145 3.4: the struggle-chain class (ruling: forced/choke/wombhit-class
; REQUIRE the struggle first -- the ambient seeds the INTENTION, the actor
; initiates, the follow-up rides the outcome through the existing struggle/
; escalation machinery (Struggle_Execute's _DefeatGroundWindow -> baka_escalate
; funnel, and _CueDecisionIfDowned's ground-window keep-alive).
Bool Function _DaemonIsStruggleChain(String sAction)
    Return sAction == "ChokeHug" || sAction == "ChokeHelpless" || sAction == "WombHit" \
        || sAction == "PinHelpless" || sAction == "Subdue" || sAction == "ForcedKiss" \
        || sAction == "BackHugMolest"
EndFunction

; REV-145 3.7: the drunk/tavern variant (planner: "struggle action picks should
; do the drunk struggle action when in taverns or if the target is drunk").
; Tavern-class read: the player's current location carries LocTypeInn.
Bool Function _DaemonIsTavernClass()
    If !PlayerRef || !PlayerRef.GetCurrentLocation()
        Return False
    EndIf
    Return PlayerRef.GetCurrentLocation().HasKeyword(Keyword.GetKeyword("LocTypeInn"))
EndFunction

; REV-145 3.7: drunk-target read. The tree has NO dedicated drunk-state query
; (SURFACED -- the REV-134e "Baka drunk-state queries" pointer was design-
; inferred, not site-verified; not a spec-vs-tree conflict: the variant is fully
; deliverable on tree-true signals); the two signals used: the PoseDrink
; blackout stamp (written at the blackout site, cleared at its recovery leg) and
; the LastAnim=="DrunkExploit" trace (a just-exploited impaired victim).
Bool Function _DaemonIsDrunkTarget(Actor akTarget)
    If !akTarget
        Return False
    EndIf
    If StorageUtil.GetIntValue(akTarget, "SNBaka.DrunkBlackout", 0) == 1
        Return True
    EndIf
    Return StorageUtil.GetStringValue(akTarget, "SNBaka.LastAnim", "") == "DrunkExploit"
EndFunction

; ============================================================================
; REV-167 t3 (entry 44, §5/2.3): THE SELECTION MODES (subject + target, per
; Baka mode). Dropdown keys SNBaka.<Mode>Subject / SNBaka.<Mode>Target
; (None-keyed StorageUtil ints; 0 = the shipped Random draw = byte-equivalent
; behavior -- no filter, no weighting). The Target Link Weight slider key is
; [REV-174a A35] the UNIFORM selection vocabularies (parity table of record,
; REV-174a_A35_PARITY.md; both modules).
; Subject: 0 Random / 1 Companions Only / 2 Arousal Based (NEW -- weighted
; toward the most aroused candidates, tier A = arousal >= 50, ratio 70%).
; Target: 0 Random / 1 Bio Led / 2 Relationship Priority / 3 Player
; Only / 4 Companions Only / 5 Non-Companion NPCs Only. Bio Led + RP are
; PROMPT-SIDE steering (A36a: facts in, trust the LLM -- the pack carries a
; targetSteer field; the roster is NOT filtered). [REV-174a A46] the "Wide"
; option (v21 slot 3; roster cap 10->20) is RETIRED pre-ship -- never a
; user-facing surface, no shipped text; the cap is the standing 10.
; [REV-174a A36c] the mechanical two-tier bio-link draws
; + the Target Link Weight slider are RETIRED (the SNBaka.BioNames cache was
; cold since REV-173 Path A -- the no-op D2 named); the stored
; SNBaka.TargetLinkWeight key is no longer read.
; Every non-Random draw is receipted; empty pool = skip tick, never
; fall-through (§15.12).
; ============================================================================
Int Function _SelectionSubject(String asMode)
    Int v = StorageUtil.GetIntValue(None, "SNBaka." + asMode + "Subject", 0)
    ; [REV-174a A35] clamp 0-2 (legacy 2 RP / 3 Bio Led retired subject-side;
    ; the MCM v21 migration remaps stored values, out-of-range clamps Random).
    If v < 0 || v > 2
        Return 0
    EndIf
    Return v
EndFunction

Int Function _SelectionTarget(String asMode)
    Int v = StorageUtil.GetIntValue(None, "SNBaka." + asMode + "Target", 0)
    ; [REV-178 L3] clamp 0-3 (the v23 POOL space: Everyone/Player Only/
    ; Companions/Non-Companions; the MCM v23 migration _SelVocabMigrate5
    ; remaps stored values, out-of-range clamps Everyone).
    If v < 0 || v > 3
        Return 0
    EndIf
    Return v
EndFunction

; ============================================================================
; [REV-178 L4] NARRATIVE SELECTION -- the shared pool service (Baka side;
; the GS tree carries the mirror). §6.1: sticky 5 + conversation-priority
; (vanilla IsInDialogue()/GetDialogueTarget() pair-priority, §22 ruling),
; proximity fill, churn recompute, player = TARGET-pool constant only
; (OR2 -- never a subject). SA guard + getters per §6.2/§22.
; ============================================================================
Actor[] _akNarrSubPool
Int     _iNarrSubPoolN = 0
Actor   _akNarrLastSubj = None
Actor   _akNarrLastTgt = None
Int     _iNarrSAResolved = 0
Bool    _bNarrSAPresent = False

Bool Function _NarrSAPresent()
    If _iNarrSAResolved == 0
        _iNarrSAResolved = 1
        _bNarrSAPresent = SKSE.GetPluginVersion("SeverActionsNative") > 0
        If _bNarrSAPresent
            Debug.Trace("[SNBaka] SA presence guard: SeverActions PRESENT (first-call sentinel) -- REV-178 L4")
        Else
            Debug.Trace("[SNBaka] SA presence guard: SeverActions absent -- SA fields skipped every pack (V5 receipts live here) -- REV-178 L4")
        EndIf
    EndIf
    Return _bNarrSAPresent
EndFunction

; [REV-178 L4] SA candidate fragment (saManaged/saMood/saPlayerRapport,
; OR3; SA numbers as STRINGS per the §6.5 example).
String Function _NarrSAFieldsJson(Actor akC)
    If !akC || !_NarrSAPresent()
        Return ""
    EndIf
    Float fMood = SeverActionsNative.Native_GetMood(akC)
    Float fRap = SeverActionsNative.Native_GetRapport(akC)
    Bool bManaged = !(fMood == 50.0 && fRap == 0.0)
    Return "\"saManaged\":" + bManaged as Int \
         + ",\"saMood\":\"" + (fMood as Int) + "\"" \
         + ",\"saPlayerRapport\":\"" + (fRap as Int) + "\""
EndFunction

; [REV-178 L4] does akC pass the mode's SUBJECT POOL filter?
; v23 space: 0 Everyone / 1 Companions Only / 2 Non-Companion NPCs Only.
Bool Function _NarrSubjectPoolAdmits(Actor akC, Int aiPool)
    If !akC || akC == PlayerRef
        Return False
    EndIf
    If aiPool == 1
        Return _SelectionIsCompanion(akC)
    ElseIf aiPool == 2
        Return !_SelectionIsCompanion(akC)
    EndIf
    Return True
EndFunction

Function _NarrStickyRemember(Actor akSubj, Actor akTgt)
    _akNarrLastSubj = akSubj
    _akNarrLastTgt = akTgt
EndFunction

Bool Function _NarrSubPoolHas(Actor akC)
    Int j = 0
    While j < _iNarrSubPoolN
        If _akNarrSubPool[j] == akC
            Return True
        EndIf
        j += 1
    EndWhile
    Return False
EndFunction

; [REV-178 L4] the SUBJECT POOL build: sticky first, dialogue-priority
; pair-next, proximity fill to 5; churn recompute (full recomposition only
; below 3 valid -- §6.1.6, no rotation quota). Anchor = the tick's subject.
Function _NarrSubjectPoolBuild(Actor akAnchor, Int aiPoolN, Int aiSubjectPoolSetting)
    If !_akNarrSubPool || _akNarrSubPool.Length < 5
        _akNarrSubPool = New Actor[5]
    EndIf
    Int iStillValid = 0
    Int i = 0
    While i < _iNarrSubPoolN
        Actor akM = _akNarrSubPool[i]
        If akM && !akM.IsDead() && akAnchor.GetDistance(akM) <= 2500.0 \
           && _NarrSubjectPoolAdmits(akM, aiSubjectPoolSetting)
            iStillValid += 1
        EndIf
        i += 1
    EndWhile
    If iStillValid >= 3
        Return
    EndIf
    _iNarrSubPoolN = 0
    If _akNarrLastSubj && !_akNarrLastSubj.IsDead() && _akNarrLastSubj != PlayerRef \
       && akAnchor.GetDistance(_akNarrLastSubj) <= 2500.0 \
       && _NarrSubjectPoolAdmits(_akNarrLastSubj, aiSubjectPoolSetting)
        _akNarrSubPool[_iNarrSubPoolN] = _akNarrLastSubj
        _iNarrSubPoolN += 1
    EndIf
    If _akNarrLastTgt && _akNarrLastTgt != _akNarrLastSubj && !_akNarrLastTgt.IsDead() \
       && _akNarrLastTgt != PlayerRef \
       && akAnchor.GetDistance(_akNarrLastTgt) <= 2500.0 \
       && _NarrSubjectPoolAdmits(_akNarrLastTgt, aiSubjectPoolSetting)
        _akNarrSubPool[_iNarrSubPoolN] = _akNarrLastTgt
        _iNarrSubPoolN += 1
    EndIf
    i = 0
    While i < aiPoolN && _iNarrSubPoolN < 5
        Actor akT = _daemonPool[i]
        If akT && akT != akAnchor && _NarrSubjectPoolAdmits(akT, aiSubjectPoolSetting) \
           && akT.GetDialogueTarget() != None && !_NarrSubPoolHas(akT) && !akT.IsDead() \
           && akAnchor.GetDistance(akT) <= 2500.0
            _akNarrSubPool[_iNarrSubPoolN] = akT
            _iNarrSubPoolN += 1
            Actor akP = akT.GetDialogueTarget()
            If akP && akP != akAnchor && akP != PlayerRef && !akP.IsDead() \
               && _iNarrSubPoolN < 5 \
               && akAnchor.GetDistance(akP) <= 2500.0 \
               && _NarrSubjectPoolAdmits(akP, aiSubjectPoolSetting) && !_NarrSubPoolHas(akP)
                _akNarrSubPool[_iNarrSubPoolN] = akP
                _iNarrSubPoolN += 1
            EndIf
        EndIf
        i += 1
    EndWhile
    i = 0
    While i < aiPoolN && _iNarrSubPoolN < 5
        Actor akT = _daemonPool[i]
        If akT && akT != akAnchor && !akT.IsDead() \
           && akAnchor.GetDistance(akT) <= 2500.0 \
           && _NarrSubjectPoolAdmits(akT, aiSubjectPoolSetting) && !_NarrSubPoolHas(akT)
            _akNarrSubPool[_iNarrSubPoolN] = akT
            _iNarrSubPoolN += 1
        EndIf
        i += 1
    EndWhile
    If _iNarrSubPoolN > 0
        Debug.Trace("[SNBaka] narrative subject pool built: n=" + _iNarrSubPoolN + " (sticky+dialogue+proximity) -- REV-178 L4")
    EndIf
EndFunction

; [REV-178 L4] the subjectPool[] JSON (§6.5): name/uuid/sex/state/
; arousalBand/arousalRaw + inflation marker (FHU module, when installed)
; + SA fields under guard. CUM markers OMITTED + debug note -- the cum
; state layer (SNBaka_CumDetectionModule) exposes no read accessor
; in-tree (_WriteCumState is write-only); §6.2: markers absent = omit,
; never an error. Adversarial names ride _JsonEsc.
String Function _NarrSubjectPoolJson()
    String s = ""
    Int i = 0
    While i < _iNarrSubPoolN
        Actor akC = _akNarrSubPool[i]
        If akC
            If i > 0
                s = s + ","
            EndIf
            String sSex = "male"
            If _SexOf(akC) == 1
                sSex = "female"
            EndIf
            Int iTier = _DaemonArousalTier(akC)
            s = s + "{\"name\":\"" + _JsonEsc(akC.GetDisplayName()) + "\"" \
                + ",\"uuid\":" + _UuidJsonLiteralCtx(akC) \
                + ",\"sex\":\"" + sSex + "\"" \
                + ",\"state\":\"" + _JsonEsc(_DaemonLaneStateLine(akC)) + "\"" \
                + ",\"arousalBand\":\"" + _DaemonArousalBandRaw(akC, iTier) + "\""
            Int iRaw = _DaemonArousalRawOf(akC)
            If iRaw >= 0
                s = s + ",\"arousalRaw\":" + iRaw
            EndIf
            If DeDService.HasService("fhu.state")   ; S457: the FHU module publishes DeD.FHU.Facts on each actor it tracks
                String sInfl = StorageUtil.GetStringValue(akC, "DeD.FHU.Facts", "")
                If sInfl != ""
                    s = s + ",\"inflation\":\"" + _JsonEsc(sInfl) + "\""
                EndIf
            EndIf
            String sSA = _NarrSAFieldsJson(akC)
            If sSA != ""
                s = s + "," + sSA
            EndIf
            s = s + "}"
        EndIf
        i += 1
    EndWhile
    Debug.Trace("[SNBaka] subjectPool composed: cum markers omitted (no in-tree read accessor -- §6.2 omit note) -- REV-178 L4")
    Return s
EndFunction

; [REV-178 L4] numeric arousal (the A17 raw half). -1 = unknown.
Int Function _DaemonArousalRawOf(Actor akC)
    If !akC
        Return -1
    EndIf
    If SKSE.GetPluginVersion("OSLAroused") > 0
        Return OSLArousedNative.GetArousalNoSideEffects(akC) as Int
    EndIf
    If Quest.GetQuest("sla_Framework")    ; S420
        Return SNBaka_ArousalBridge.SLArousal(akC)
    EndIf
    Return -1
EndFunction

; [REV-178 L4] the player field (§6.5): TARGET-pool constant only (OR2);
; present when the Baka player-target policy admits the player.
String Function _NarrPlayerField()
    If _PlayerTargetPolicy() == 0   ; S467: Ask (2) keeps the player in the pool
        Return ""
    EndIf
    Return "{\"name\":\"" + _JsonEsc(PlayerRef.GetDisplayName()) + "\"" \
         + ",\"uuid\":" + _UuidJsonLiteralCtx(PlayerRef) + "}"
EndFunction

; [REV-178 L4/V6] the cadence band: read at dispatch; < 30s = "lean".
String Function _NarrCadenceBand(String asMode)
    Float fInt = StorageUtil.GetFloatValue(None, "SNBaka." + asMode + "Cadence", 60.0)
    If fInt < 30.0
        Return "lean"
    EndIf
    Return "full"
EndFunction

; [REV-178 L4] the selection-method word (v23 key; R1 default Narrative).
String Function _NarrSelectionMethodWord(String asMode)
    If StorageUtil.GetIntValue(None, "SNBaka." + asMode + "SelectionMethod", 1) == 1
        Return "narrative"
    EndIf
    Return "random"
EndFunction

; [REV-178 L6/§7.3] SUBJECT resolution + validation: on subject-pool and
; lane-roster union (§7.3.1); Subject Pool filter (§7.3.2); the PLAYER is
; NEVER a valid SUBJECT (OR2 belt). Invalid -> None (caller degrades).
Actor Function _NarrResolveSubject(String asMode, String sName)
    If sName == ""
        Return None
    EndIf
    Int iS = _SelectionSubject(asMode)
    Int i = 0
    While i < _iNarrSubPoolN
        Actor akC = _akNarrSubPool[i]
        If akC && akC.GetDisplayName() == sName
            Return akC
        EndIf
        i += 1
    EndWhile
    Int r = 0
    While r < _iLaneRosterN
        Actor akR = _akLaneRoster[r]
        If akR && akR.GetDisplayName() == sName
            If akR == PlayerRef
                Debug.Trace("[SNBaka] narrative SUBJECT '" + sName + "' = PLAYER -- refused (OR2) -- REV-178 L6")
                Return None
            EndIf
            If !_NarrSubjectPoolAdmits(akR, iS)
                Debug.Trace("[SNBaka] narrative SUBJECT '" + sName + "' fails the Subject Pool filter -- named drop (§7.3.2) -- REV-178 L6")
                Return None
            EndIf
            Return akR
        EndIf
        r += 1
    EndWhile
    ; [REV-178a Leg 2] case-folded rung (exact first above; NOTHING else).
    String sLowS = _AsciiILower(sName)
    i = 0
    While i < _iNarrSubPoolN
        If _akNarrSubPool[i] && _AsciiILower(_akNarrSubPool[i].GetDisplayName()) == sLowS
            Return _akNarrSubPool[i]
        EndIf
        i += 1
    EndWhile
    r = 0
    While r < _iLaneRosterN
        Actor akF = _akLaneRoster[r]
        If akF && _AsciiILower(akF.GetDisplayName()) == sLowS
            If akF == PlayerRef
                Debug.Trace("[SNBaka] narrative SUBJECT '" + sName + "' = PLAYER -- refused (OR2) -- REV-178 L6")
                Return None
            EndIf
            If !_NarrSubjectPoolAdmits(akF, iS)
                Debug.Trace("[SNBaka] narrative SUBJECT '" + sName + "' fails the Subject Pool filter -- named drop (§7.3.2) -- REV-178 L6")
                Return None
            EndIf
            Return akF
        EndIf
        r += 1
    EndWhile
    If _AsciiILower(PlayerRef.GetDisplayName()) == sLowS
        Debug.Trace("[SNBaka] narrative SUBJECT '" + sName + "' = PLAYER -- refused (OR2) -- REV-178 L6")
        Return None
    EndIf
    _i178aSubjectSkips += 1
    Debug.Trace("[SNBaka] unresolvable-subject: '" + sName + "' (skip-tally=" + _i178aSubjectSkips + ") -- degrade to mechanical pick (§7.2) -- REV-178a Leg 2")
    Return None
EndFunction

; [REV-178 L4/§6.5] the composition-level parse receipt (structural lint;
; devkit-side parse receipts at dogfood via request bodies). Mirrors the
; GS _GSJsonLintOK.
Bool Function _JsonLintOK(String asJson, String asComposer)
    Int iDepthB = 0
    Int iDepthK = 0
    Int iQuotes = 0
    Int i = 0
    Int iLen = StringUtil.GetLength(asJson)
    While i < iLen
        String ch = StringUtil.GetNthChar(asJson, i)
        If ch == "\""
            iQuotes += 1
        ElseIf ch == "{"
            iDepthB += 1
        ElseIf ch == "}"
            iDepthB -= 1
        ElseIf ch == "["
            iDepthK += 1
        ElseIf ch == "]"
            iDepthK -= 1
        EndIf
        i += 1
    EndWhile
    Bool bOK = iDepthB == 0 && iDepthK == 0 && (iQuotes % 2) == 0
    If !bOK
        Debug.Trace("[SNBaka] JSON LINT FAIL (composer " + asComposer + "): braces " + iDepthB + " brackets " + iDepthK + " quotes " + iQuotes + " -- REV-178 L4 parse receipt")
    Else
        Debug.Trace("[SNBaka] JSON lint PASS (composer " + asComposer + ", " + iLen + " chars) -- REV-178 L4 parse receipt")
    EndIf
    Return bOK
EndFunction




; [REV-174a A36c] _LinkWeightPct RETIRED with the slider (kept compiled as a
; 70.0 constant return -- the arousal draw's fixed ratio; no MCM surface).
Float Function _LinkWeightPct()
    Return 70.0
EndFunction

String Function _SubjectSelName(Int aiV)
    If aiV == 1
        Return "Companions Only"
    ElseIf aiV == 2
        Return "Arousal Based"   ; [REV-174a A35] user wording of record
    EndIf
    Return "Random"
EndFunction

String Function _TargetSelName(Int aiV)
    If aiV == 1
        Return "Bio Led"
    ElseIf aiV == 2
        Return "Relationship Priority"
    ElseIf aiV == 3
        Return "Player Only"
    ElseIf aiV == 4
        Return "Companions Only"
    ElseIf aiV == 5
        Return "Non-Companion NPCs Only"
    EndIf
    Return "Random"
EndFunction

; The companion pool (§5/2.3): IsPlayerTeammate is the exact check this file
; already uses for followers (the FollowerSlavery gate, formerly L6555) --
; the cited precedent, consumed via the shipped _ExecuteIsCompanion.
Bool Function _SelectionIsCompanion(Actor ak)
    Return _ExecuteIsCompanion(ak)
EndFunction

; Subject Tier A: the candidate is bio-linked (either direction) to ANY other
; standing-pool actor -- the room pool. Tier B = the unlinked strangers.
Bool Function _SelectionSubjectTierA(Actor akCandidate, Int aiN)
    Int j = 0
    While j < aiN
        Actor akOther = _daemonPool[j]
        If akOther && akOther != akCandidate
            If _BioLinkedTo(akCandidate, akOther) || _BioLinkedTo(akOther, akCandidate)
                Return True
            EndIf
        EndIf
        j += 1
    EndWhile
    Return False
EndFunction

; Target Tier A: the pool actor is bio-linked (either direction -- beloveds
; and rivals both) to the SELECTED SUBJECT.
Bool Function _SelectionTargetTierA(Actor akSubject, Actor akCandidate)
    If !akSubject || !akCandidate
        Return False
    EndIf
    Return _BioLinkedTo(akSubject, akCandidate) || _BioLinkedTo(akCandidate, akSubject)
EndFunction

; SUBJECT RESOLUTION (non-Random only): collect the gate-admitted candidates
; (the SAME gates the shipped walk applies -- per-actor cooldown floor +
; aggressor-sex), then the companion filter or the two-tier weighted draw at
; the Link Weight ratio. Empty pool = skip tick + sentinel, never
; fall-through (§15.12).
Actor Function _ResolveSubjectSelection(String asMode, Int aiSel, Int aiN, Float afFloorDays)
    Actor[] akCand = New Actor[64]
    Int[] iTier = New Int[64]
    Int nC = 0
    Int nA = 0
    Int i = 0
    While i < aiN
        Actor akC = _daemonPool[i]
        If akC
            If Utility.GetCurrentGameTime() - StorageUtil.GetFloatValue(akC, "SNBaka.DaemonLast", 0.0) < afFloorDays
                _Log("[SNBaka] daemon floor skip: " + akC.GetDisplayName() + " (per-actor cooldown, mode=" + asMode + ") -- REV-145")
            ElseIf !_AggressorSexAllowed(akC, asMode + ".scan")
                ; aggressor-sex refused (sentinel inside the helper)
            ElseIf aiSel == 1 && !_SelectionIsCompanion(akC)
                ; companions-only filter: ambient strangers never initiate
                ; (the census receipt below names the count, not per-actor noise)
            Else
                ; [REV-174a A35] Arousal Based (subject 2): tier A = arousal
                ; >= 50 (the _DaemonArousalRaw read; the old bio-link tier is
                ; RETIRED -- A36c).
                If aiSel == 2 && _DaemonArousalRaw(akC) >= 50
                    iTier[nC] = 1
                    nA += 1
                Else
                    iTier[nC] = 0
                EndIf
                akCand[nC] = akC
                nC += 1
            EndIf
        EndIf
        i += 1
    EndWhile
    _Log("[SNBaka] selection subject census: mode=" + asMode + " setting=" + _SubjectSelName(aiSel) + " eligible=" + nC + " tierA=" + nA + " -- REV-167 t3")
    If nC == 0
        _Log("[SNBaka] selection refuse: subject pool EMPTY (mode=" + asMode + ", setting=" + _SubjectSelName(aiSel) + ") -- skip tick, never fall through -- REV-167 t3")
        Return None
    EndIf
    Int iPick = Utility.RandomInt(0, nC - 1)
    If aiSel == 2
        ; [REV-174a A35] Arousal Based: 70% of draws from the aroused tier
        ; (fixed ratio -- the slider is retired, A36c); degrades receipted.
        Float w = _LinkWeightPct()
        Bool bWantA = Utility.RandomFloat(0.0, 100.0) <= w
        If bWantA && nA == 0
            bWantA = False
            _Log("[SNBaka] subject draw degrade: tier A EMPTY this tick (no bio-linked candidate) -- falling to tier B, weight=" + w + "% -- REV-167 t3")
        ElseIf !bWantA && nA == nC
            bWantA = True
            _Log("[SNBaka] subject draw degrade: tier B EMPTY this tick (every candidate bio-linked) -- falling to tier A, weight=" + w + "% -- REV-167 t3")
        EndIf
        Int iSteps = 0
        While iSteps < nC && ((bWantA && iTier[iPick] != 1) || (!bWantA && iTier[iPick] != 0))
            iPick = (iPick + 1) % nC
            iSteps += 1
        EndWhile
        String sTier = "B (unlinked stranger)"
        If bWantA
            sTier = "A (bio-linked to someone present)"
        EndIf
        _Log("[SNBaka] subject draw: mode=" + asMode + " tier=" + sTier + " linkweight=" + w + "% -- REV-167 t3")
    EndIf
    _Log("[SNBaka] selection subject drawn: " + akCand[iPick].GetDisplayName() + " (mode=" + asMode + ", setting=" + _SubjectSelName(aiSel) + ") -- REV-167 t3")
    Return akCand[iPick]
EndFunction

; TARGET RESOLUTION (non-Random only): the candidate set = standing pool +
; player + downed pool, each admitting through the SAME gates the shipped
; target legs apply (reach, target-sex level, the central player-target
; policy, the child boundary), then the population filter or the two-tier
; subject-link weighting. Downed members carry their kind so the fire-time
; downed-family subset machinery sees them (REV-146a Task 8 class).
Actor[] _selTargetCand = None
Int[] _selTargetTier = None
Int[] _selTargetKind = None
Int _iSelTargetCount = 0

Int Function _SelTargetAdd(Actor akT, Int aiKind, Int aiTier)
    _selTargetCand[_iSelTargetCount] = akT
    _selTargetKind[_iSelTargetCount] = aiKind
    _selTargetTier[_iSelTargetCount] = aiTier
    _iSelTargetCount += 1
    Return _iSelTargetCount
EndFunction

; [REV-174a A35] aiSel 3/4/5 population filters (Player Only / Companions
; Only / Non-Companion NPCs Only); 1/2 (Bio Led / RP) skip this pass
; (prompt-side); compacts in place and returns the surviving count.
Int Function _SelTargetFilter(Int aiSel)
    Int m = 0
    Int i = 0
    While i < _iSelTargetCount
        Bool bKeep = True
        If aiSel == 3
            bKeep = (_selTargetKind[i] == 2)
        ElseIf aiSel == 4
            bKeep = (_selTargetKind[i] != 2) && _SelectionIsCompanion(_selTargetCand[i])
        ElseIf aiSel == 5
            bKeep = (_selTargetKind[i] != 2) && !_SelectionIsCompanion(_selTargetCand[i])
        EndIf
        If bKeep
            _selTargetCand[m] = _selTargetCand[i]
            _selTargetKind[m] = _selTargetKind[i]
            _selTargetTier[m] = _selTargetTier[i]
            m += 1
        EndIf
        i += 1
    EndWhile
    Return m
EndFunction

; The weighted target draw: compacts to the drawn tier (slot 0 = the pick)
; and returns 1, or -1 for an EMPTY pool. The tier roll and its degradations
; are receipted.
Int Function _SelTargetWeightDraw(String asMode, Int aiNA)
    Float w = _LinkWeightPct()
    Bool bWantA = Utility.RandomFloat(0.0, 100.0) <= w
    If bWantA && aiNA == 0
        bWantA = False
        _Log("[SNBaka] target draw degrade: tier A EMPTY this tick (no bio-linked candidate) -- falling to tier B, weight=" + w + "% -- REV-167 t3")
    ElseIf !bWantA && aiNA == _iSelTargetCount
        bWantA = True
        _Log("[SNBaka] target draw degrade: tier B EMPTY this tick (every candidate bio-linked) -- falling to tier A, weight=" + w + "% -- REV-167 t3")
    EndIf
    Int i = 0
    While i < _iSelTargetCount
        If (bWantA && _selTargetTier[i] == 1) || (!bWantA && _selTargetTier[i] == 0)
            _selTargetCand[0] = _selTargetCand[i]
            _selTargetTier[0] = _selTargetTier[i]
            _selTargetKind[0] = _selTargetKind[i]
            String sTier = "B (unlinked)"
            If bWantA
                sTier = "A (bio-linked to the subject)"
            EndIf
            _Log("[SNBaka] target draw: mode=" + asMode + " tier=" + sTier + " linkweight=" + w + "% -- REV-167 t3")
            Return 1
        EndIf
        i += 1
    EndWhile
    _Log("[SNBaka] selection refuse: target pool EMPTY after the tier draw (mode=" + asMode + ") -- REV-167 t3")
    Return -1
EndFunction

Actor Function _ResolveTargetSelection(String asMode, Int aiSel, Actor akInitiator, Int aiN)
    _selTargetCand = New Actor[128]
    _selTargetTier = New Int[128]
    _selTargetKind = New Int[128]
    _iSelTargetCount = 0
    Int i = 0
    While i < aiN
        Actor akT = _daemonPool[i]
        If akT && akT != akInitiator && akInitiator.GetDistance(akT) <= fNPCInteractionDistance
            If !_TargetSexAllowed(akT)
                _Log("[SNBaka] daemon refuse: target-sex-refused (" + akT.GetDisplayName() + ", level L" + _TargetSexLevel() + ", mode=" + asMode + ") -- REV-145")
            ElseIf !_PlayerTargetAdmitted(akInitiator, akT, asMode + ".scan")
                ; policy-refused (sentinel inside the central gate)
            ElseIf _ChildBoundaryRefused(akInitiator, akT, asMode + ".scan")
                ; child-boundary (sentinel inside the helper)
            Else
                _SelTargetAdd(akT, 0, 0)
            EndIf
        EndIf
        i += 1
    EndWhile
    ; the player (the shipped fallback leg's gates, the same class)
    If akInitiator.GetDistance(PlayerRef) <= fNPCInteractionDistance
        If _TargetSexAllowed(PlayerRef) && _PlayerTargetAdmitted(akInitiator, PlayerRef, asMode + ".scan")
            _SelTargetAdd(PlayerRef, 2, 0)
        EndIf
    EndIf
    ; the downed pool (targets only; the downed-family subset draws at fire)
    If _iDaemonDownedCount > 0
        Int k = 0
        While k < _iDaemonDownedCount
            Actor akD = _daemonDownedPool[k]
            If akD && akD != akInitiator && akInitiator.GetDistance(akD) <= fNPCInteractionDistance
                If !_TargetSexAllowed(akD)
                    _Log("[SNBaka] daemon refuse: target-sex-refused (downed " + akD.GetDisplayName() + ", level L" + _TargetSexLevel() + ", mode=" + asMode + ") -- REV-146a")
                ElseIf !_PlayerTargetAdmitted(akInitiator, akD, asMode + ".downed")
                    ; policy-refused (sentinel inside the central gate)
                ElseIf _ChildBoundaryRefused(akInitiator, akD, asMode + ".downed")
                    ; child-boundary (sentinel inside the helper)
                Else
                    _SelTargetAdd(akD, 1, 0)
                EndIf
            EndIf
            k += 1
        EndWhile
    EndIf
    ; [REV-174a A35/A36] Bio Led (1) and Relationship Priority (2) are
    ; PROMPT-SIDE: NO mechanical filter or weighted draw here (the old
    ; two-tier bio-link draw -- legacy aiSel == 1 -- is RETIRED with the
    ; cold BioNames cache, A36c; the pack's targetSteer field does the
    ; steering). [REV-174a A46] Wide is RETIRED; the cap is the standing 10.
    ; They fall through to the uniform draw below with the full admitted pool.
    _iSelTargetCount = _SelTargetFilter(aiSel)
    _Log("[SNBaka] selection target census: mode=" + asMode + " setting=" + _TargetSelName(aiSel) + " pool=" + _iSelTargetCount + " -- REV-167 t3")
    If _iSelTargetCount == 0
        _Log("[SNBaka] selection refuse: target pool EMPTY (mode=" + asMode + ", setting=" + _TargetSelName(aiSel) + "; Player Only needs NPCs May Target You on) -- skip tick, never fall through -- REV-167 t3")
        Return None
    EndIf
    Int iPick = Utility.RandomInt(0, _iSelTargetCount - 1)
    If _selTargetKind[iPick] == 1
        _Log("[SNBaka] daemon downed-target selected: " + akInitiator.GetDisplayName() + " -> " + _selTargetCand[iPick].GetDisplayName() + " (mode=" + asMode + ", downed-family subset at fire) -- REV-146a")
    EndIf
    String sKind = ""
    If _selTargetKind[iPick] == 2
        sKind = " (the player)"
    EndIf
    _Log("[SNBaka] selection target drawn: " + akInitiator.GetDisplayName() + " -> " + _selTargetCand[iPick].GetDisplayName() + sKind + " (mode=" + asMode + ", setting=" + _TargetSelName(aiSel) + ") -- REV-167 t3")
    Return _selTargetCand[iPick]
EndFunction

; REV-145 3.2/3.4: ONE attempt = scan -> initiator -> target -> select -> fire.
; Every refusal NAMED (toggle/pool-empty/policy-refused/target-sex-refused/
; aggressor-sex-refused/busy/anim-reject). Player-target consults the ONE central
; gate (rev-55a blanket; site codes mephala.scan / molagbal.scan).
Function _DaemonAttempt(Int aiMode)
    String sMode = "Mephala"
    If aiMode == 2
        sMode = "MolagBal"
    EndIf
    Int n = _DaemonScan()
    If n < 2
        _Log("[SNBaka] daemon refuse: pool-empty (n=" + n + ", mode=" + sMode + ") -- REV-145")
        Return
    EndIf
    ; REV-167 t3 2.3 (§5/2.3): the SELECTION-MODE READS. The subject/target
    ; dropdowns are consumed by BOTH Baka modes' DEFAULT paths (Mephala and
    ; targeted Molag, R-1). [REV-174 D1] the Madness bypass is RETIRED with the
    ; toggle (A1/A3); the dropdowns now always steer. Subject value 3 (Bio Led,
    ; MolagBal only this build) routes the Bio Led roster ask below.
    Int iSubSel = 0
    Int iTgtSel = 0
    iSubSel = _SelectionSubject(sMode)
    iTgtSel = _SelectionTarget(sMode)
    ; [REV-174a A46] the Wide roster-cap branch (10 -> 20 for target 3) is
    ; RETIRED with the option -- the cap is the standing 10, set once here.
    _iLaneRosterCap = 10
    _Log("[SNBaka] selection read: mode=" + sMode + " subject=" + iSubSel + " (" + _SubjectSelName(iSubSel) + ") target=" + iTgtSel + " (" + _TargetSelName(iTgtSel) + ") -- REV-174a A35")
    ; [REV-174 D3 LEG 3] The D1 Bio Led branch (MolagBal, subject dropdown
    ; value 3) is SUPERSEDED by the universal two-stage below -- value 3 now
    ; falls through the generic subject resolution (one-lineage supersession;
    ; the _DaemonMolagBioLedAsk family is dead code pending the leg-4
    ; retirement sweep + D4 MCM relabel).
    _Log("[SNBaka] daemon shape: TWO-STAGE (subject + roster consideration, de-randomized) -- REV-174 D3")
    ; initiator: random-walk first-eligible (the GS muse walk pattern); the
    ; walk is the SHIPPED Random path (subject=Random; [REV-174] the Madness
    ; bypass is retired); every other subject setting routes through the
    ; resolution helper.
    Float fFloor = 60.0
    If aiMode == 2
        fFloor = 30.0
    EndIf
    Float fFloorDays = fFloor / (24.0 * 60.0 * 60.0)
    Actor akInitiator = None
    If iSubSel == 0
    Int i = Utility.RandomInt(0, n - 1)
    Int steps = 0
    While steps < n && !akInitiator
        Actor akC = _daemonPool[i]
        If Utility.GetCurrentGameTime() - StorageUtil.GetFloatValue(akC, "SNBaka.DaemonLast", 0.0) < fFloorDays
            _Log("[SNBaka] daemon floor skip: " + akC.GetDisplayName() + " (per-actor cooldown, mode=" + sMode + ") -- REV-145")
        ElseIf !_AggressorSexAllowed(akC, sMode + ".scan")
            ; aggressor-sex refused (sentinel inside the helper); walk continues
        Else
            akInitiator = akC
        EndIf
        If !akInitiator
            i = (i + 1) % n
            steps += 1
        EndIf
    EndWhile
    If !akInitiator
        _Log("[SNBaka] daemon refuse: pool-empty (no initiator past floor/gates, n=" + n + ", mode=" + sMode + ") -- REV-145")
        Return
    EndIf
    Else
        akInitiator = _ResolveSubjectSelection(sMode, iSubSel, n, fFloorDays)
        If !akInitiator
            Return   ; skip tick + sentinel inside the resolver (§15.12)
        EndIf
    EndIf
    ; [REV-174 D3 LEG 3] TWO-STAGE (3.5: BOTH Baka modes): the subject is the
    ; resolved candidate; the TARGET resolves at answer time from the roster
    ; (3.2/3.4). The pre-picked target walks below are DEAD on this path
    ; (leg-4 retirement sweep); the roster re-applies every gate per candidate.
    Int nRoster = _DaemonLaneRosterBuild(akInitiator, n)
    If nRoster <= 0
        _Log("[SNBaka] daemon two-stage refuse: roster EMPTY (subject " + akInitiator.GetDisplayName() + ", mode=" + sMode + ", pool n=" + n + ") -- skip tick, never fall through -- REV-174 D3")
        Return
    EndIf
    _Log("[SNBaka] daemon two-stage roster census: subject=" + akInitiator.GetDisplayName() + " mode=" + sMode + " roster=" + nRoster + " of pool=" + n + " -- REV-174 D3")
    _DaemonTwoStageAsk(sMode, akInitiator, nRoster)
    Return
    ; [REV-174 D3 LEG 4 RETIREMENT 2026-10-30] the pre-picked-pair tail
    ; (target walks + the aiMode==2 _DaemonMolagPick/_DaemonMuseAsk split)
    ; REMOVED -- unreachable since the two-stage early Return above.
    ; Absence proof: rev174d3_leg4_absence.ps1.
EndFunction

; REV-145 3.5: MOLAG-BAL PICK -- random from the FULL pool (ruling (a): all
; actions, no arousal gating, no thoughts, no LLM call).
; REV-146a Task 8 (user ruling: downed follow-up "should happen sometimes"):
; when the selected target is DOWNED, the random draw admits the downed-family
; subset at a SURFACED probability of 35% (the recommended 30-40% band's
; midpoint; surfaced here + in the gate report + baka-daemon.md as-built).
; The remaining 65% draws the normal full pool exactly as before. Receipt
; sentinel carries the surfaced number on every downed-target draw.
Float _fDaemonDownedPct = 0.35   ; REV-146a Task 8: surfaced Molag downed-draw probability
; REV-167 (entry 44, §7.3) ROLL-THEN-CONSIDER pending pair: the dice pre-select
; ONE candidate pair per tick exactly as shipped (_DaemonAttempt, all gates);
; then a SINGLE consideration call contextualizes the pick per fire. The pair
; is held through the async answer (the _bMephalaPending pattern), every gate
; re-verified at fire time; a refused/failed/off-pool answer degrades to the
; shipped dice draw with a named sentinel -- never a silent fall-through (§15.12).
; [REV-174 D1] the pending-pair state now lives with _DaemonMolagPick below
; (Madness member retired with the toggle; Bio Led member added).

; [REV-174 A1] DE-RANDOMIZED DEGRADE: the dice fire is RETIRED (no random
; picks, ruling of record 2026-10-30). Every refuse/off-pool/prompt-miss leg
; is now a NAMED DROP -- skip tick, sentinel, never a random fire. The
; downed-draw probability (_fDaemonDownedPct) is retained above as a record
; of the REV-146a as-built; it has no live consumer under REV-174.
; [REV-174 D3 LEG 4] _DaemonMolagDrop REMOVED -- its named-drop calls all
; lived on the retired lineages; the two-stage answer owns its own drops.

; [REV-174 D3 LEG 4 RETIREMENT 2026-10-30] the Bio Led family REMOVED
; (_DaemonMolagBioLedAsk, _DaemonBioLedPack, _MolagBioNearestTarget,
; _akMolagBioRoster/_iMolagBioRosterN/_iMolagBioPoolN) -- superseded by
; the universal two-stage (subject dropdown value 3 falls through the
; generic subject resolution). Absence proof: rev174d3_leg4_absence.ps1.

; ============================================================================
; [REV-174 D3 LEG 3] TWO-STAGE SELECTION (design doc 3.1/3.2) + REACTION
; LANES (4/6). Supersedes the D1 interim Bio Led roster-ask above (one-lineage,
; pre-release, clean) and the pre-picked-pair asks; the old _DaemonMolagPick /
; _DaemonMolagBioLedAsk / _DaemonMuseAsk paths are dead code pending the leg-4
; retirement sweep (absence proofs there).
; ============================================================================

Int   _iLaneRosterCap  = 10      ; 3.2: named build constant, NOT an MCM surface
                                 ; [REV-174a A46] fixed at 10 (the Wide 20-per-fire
                                 ; inflation retired with the option)
Actor[] _akLaneRoster  = None    ; the in-flight target roster (proximity order)
Int   _iLaneRosterN    = 0
Bool  _bLanePending    = False   ; single-in-flight (the retired REV-145 Mephala-pending pattern's discipline)
Float _fLanePendingStamp = 0.0   ; [REV-178a Leg 7] ask-time stamp (>30s real-time = lost callback -> reclaim)
Int _i178aTargetSkips = 0   ; [REV-178a Leg 2] unresolvable-target skip tally (runbook metric)
Int _i178aSubjectSkips = 0   ; [REV-178a Leg 2] unresolvable-subject skip tally (runbook metric)
Actor _akLaneSubject   = None
String _sLaneMode      = ""
; [REV-174 D3 4.5] REACT pass-through: the unified answer sets these JUST
; before _DaemonDispatchAction so the dispatch-side lane fan-out (which also
; serves the random legs, all-enabled) can arbitrate on the LLM's REACT pick.
String _sLaneReact     = ""
Bool   _bLaneLLM       = False   ; True = this fire carries an LLM REACT pick
String _sLaneDescPass  = ""      ; desc pre-composed by the LLM path (4.5.5)

; [REV-174 D3 / A17] raw arousal read (mirrors _DaemonArousalTier's chain;
; -1 = no framework read). A17: the subject block renders band + RAW VALUE
; side by side -- the band reads fast, the value disambiguates band edges.
Int Function _DaemonArousalRaw(Actor ak)
    Int arousal = -1
    If SKSE.GetPluginVersion("OSLAroused") > 0
        arousal = OSLArousedNative.GetArousalNoSideEffects(ak) as Int
    Else
        If Quest.GetQuest("sla_Framework")    ; S420: untyped check, the type lives in the bridge
            arousal = SNBaka_ArousalBridge.SLArousal(ak)
        EndIf
    EndIf
    Return arousal
EndFunction

; [REV-174 D3 / A17] band word for a tier (1/2/3 -> mild/warm/burning; the
; 3.3 prompt legend words). FACTS ONLY (A17b) -- no disposition steering.
String Function _DaemonArousalBandWord(Int aiTier)
    If aiTier == 3
        Return "burning"
    ElseIf aiTier == 2
        Return "warm"
    EndIf
    Return "mild"
EndFunction

; [REV-174 D3 / A17] the A17 side-by-side subject-arousal render value:
; "warm (band 2), 58". Unknown raw degrades to the bare band form (never a
; silent empty render -- the S199/S200 lesson).
String Function _DaemonArousalBandRaw(Actor ak, Int aiTier)
    Int iRaw = _DaemonArousalRaw(ak)
    If iRaw < 0
        Return _DaemonArousalBandWord(aiTier) + " (band " + aiTier + ")"
    EndIf
    Return _DaemonArousalBandWord(aiTier) + " (band " + aiTier + "), " + iRaw
EndFunction

; [REV-174 D3] relationship-rank gloss to the SUBJECT (3.2: "where the
; existing gloss machinery supplies one" -- GetRelationshipRank is the only
; in-tree gloss source). Register DRAFT (facts-only wording; the user's pen).
; Empty when no meaningful rank.
String Function _DaemonRelGloss(Actor akSubject, Actor akC)
    Int iRank = akC.GetRelationshipRank(akSubject)
    If iRank >= 4
        Return "lover of " + akSubject.GetDisplayName()
    ElseIf iRank == 3
        Return "holds " + akSubject.GetDisplayName() + " dear"
    ElseIf iRank == 2
        Return "a friend of " + akSubject.GetDisplayName()
    ElseIf iRank == 1
        Return "a passing acquaintance of " + akSubject.GetDisplayName()
    EndIf
    Return ""
EndFunction

; [REV-174 D3 / A17] the roster entry STATE line -- one-line facts (arousal
; band + raw per A17's roster-consistency flag, downed, drunk). The roster
; reports; the library constrains (3.2: downed targets stay eligible).
String Function _DaemonLaneStateLine(Actor akC)
    Int iTier = _DaemonArousalTier(akC)
    String s = "arousal " + _DaemonArousalBandRaw(akC, iTier)
    If _IsDownedAny(akC)
        s = s + "; downed"
    EndIf
    If _DaemonIsDrunkTarget(akC)
        s = s + "; drunk"
    EndIf
    Return s
EndFunction

; [REV-174 D3] proximity-ordered insertion into the roster (nearest first --
; the 3.2 narrative frame: "who is within this person's reach").
Function _LaneRosterInsert(Actor akSubject, Actor akC)
    Float fD = akSubject.GetDistance(akC)
    Int k = _iLaneRosterN
    While k > 0 && akSubject.GetDistance(_akLaneRoster[k - 1]) > fD
        _akLaneRoster[k] = _akLaneRoster[k - 1]
        k -= 1
    EndWhile
    _akLaneRoster[k] = akC
    _iLaneRosterN += 1
EndFunction

; [REV-174 D3 3.2] THE TARGET ROSTER: potential targets for THIS subject,
; proximity-to-subject order, cap 10. Gates: target-sex level, central
; player-target policy, child boundary, NPC reach from the SUBJECT; downed
; targets admitted + flagged (the roster reports, the library constrains);
; the subject themself excluded; the player admitted via the central policy
; gates only. Returns the roster count (0 = skip tick, sentinel'd by caller).
Int Function _DaemonLaneRosterBuild(Actor akSubject, Int aiPoolN)
    If !_akLaneRoster || _akLaneRoster.Length < _iLaneRosterCap
        _akLaneRoster = New Actor[20]   ; [REV-174a A46] buffer stays 20; the cap is
                                        ; the standing 10 (Wide retired)
    EndIf
    _iLaneRosterN = 0
    Int i = 0
    While i < aiPoolN && _iLaneRosterN < _iLaneRosterCap
        Actor akT = _daemonPool[i]
        If akT && akT != akSubject && akSubject.GetDistance(akT) <= fNPCInteractionDistance
            If _TargetSexAllowed(akT) && _PlayerTargetAdmitted(akSubject, akT, "lane.roster") && !_ChildBoundaryRefused(akSubject, akT, "lane.roster")
                _LaneRosterInsert(akSubject, akT)
            EndIf
        EndIf
        i += 1
    EndWhile
    Int d = 0
    While d < _iDaemonDownedCount && _iLaneRosterN < _iLaneRosterCap
        Actor akD = _daemonDownedPool[d]
        If akD && akD != akSubject && akSubject.GetDistance(akD) <= fNPCInteractionDistance
            Bool bDup = False
            Int q = 0
            While q < _iLaneRosterN && !bDup
                If _akLaneRoster[q] == akD
                    bDup = True
                EndIf
                q += 1
            EndWhile
            If !bDup && _TargetSexAllowed(akD) && _PlayerTargetAdmitted(akSubject, akD, "lane.roster.downed") && !_ChildBoundaryRefused(akSubject, akD, "lane.roster.downed")
                _LaneRosterInsert(akSubject, akD)
            EndIf
        EndIf
        d += 1
    EndWhile
    If _iLaneRosterN < _iLaneRosterCap
        If _TargetSexAllowed(PlayerRef) && _PlayerTargetAdmitted(akSubject, PlayerRef, "lane.roster") && akSubject.GetDistance(PlayerRef) <= fNPCInteractionDistance
            _LaneRosterInsert(akSubject, PlayerRef)
        EndIf
    EndIf
    Return _iLaneRosterN
EndFunction

; [REV-174 D3] the candidates[] JSON -- one entry per roster slot, keys
; matching the consideration prompts' {{ c.* }} placeholders exactly (the
; A16 pack-template contract: name/sex/uuid/state/relationshipGloss; the
; summary bio renders IN-TEMPLATE from c.uuid via render_character_profile).
String Function _DaemonLaneRosterJson()
    String s = ""
    Int i = 0
    While i < _iLaneRosterN
        Actor akC = _akLaneRoster[i]
        If akC
            If i > 0
                s = s + ","
            EndIf
            String sSex = "male"
            If _SexOf(akC) == 1
                sSex = "female"
            EndIf
            s = s + "{\"name\":\"" + _JsonEsc(akC.GetDisplayName()) + "\",\"sex\":\"" + sSex \
                + "\",\"uuid\":" + _UuidJsonLiteralCtx(akC) \
                + ",\"state\":\"" + _JsonEsc(_DaemonLaneStateLine(akC)) + "\"" \
                + ",\"relationshipGloss\":\"" + _JsonEsc(_DaemonRelGloss(_akLaneSubject, akC)) + "\"}"
        EndIf
        i += 1
    EndWhile
    Return s
EndFunction

; [REV-174 D3 3.1/3.3 / A16/A17] THE TWO-STAGE PACK: subject block (name/
; sex/UUID/band+raw arousal -- A17) + the moment (location/tavern/timeOfDay/
; targetSexLevel/playerTargetPolicy) + candidates[] + actionLibrary. The
; prompt renders the subject's FULL bio and each candidate's SUMMARY bio
; in-template from the UUIDs (Path A). Every field the templates reference is
; supplied here -- the A16 shipped-bytes contract receipt asserts this offline.
; JSON string values are JSON-escaped via _JsonEsc (names/glosses can carry
; quotes); the escape helper is shared with the lane composer below.
String Function _JsonEsc(String asIn)
    String s = _StrReplace(asIn, "\\", "\\\\")
    s = _StrReplace(s, "\"", "\\\"")
    Return s
EndFunction

; manual str-replace (SKSE StringUtil has NO Replace; Find+Substring loop).
String Function _StrReplace(String asIn, String asFind, String asWith)
    If asFind == "" || asIn == ""
        Return asIn
    EndIf
    String s = asIn
    Int iPos = StringUtil.Find(s, asFind)
    While iPos != -1
        ; S407: Substring(s, 0, 0) is the WHOLE string (length 0 = to the end), so no head part at position 0.
        String sHead = ""
        If iPos > 0
            sHead = StringUtil.Substring(s, 0, iPos)
        Else
            Debug.Trace("[SNBaka] _StrReplace: match at position 0 (S407)")
        EndIf
        s = sHead + asWith + StringUtil.Substring(s, iPos + StringUtil.GetLength(asFind))
        iPos = StringUtil.Find(s, asFind, iPos + StringUtil.GetLength(asWith))
    EndWhile
    Return s
EndFunction

String Function _DaemonTwoStagePack(Actor akSubject, Int aiRosterN, String asMode)
    String sSex = "unknown"
    Int iSex = _SexOf(akSubject)
    If iSex == 0
        sSex = "male"
    ElseIf iSex == 1
        sSex = "female"
    EndIf
    String sLoc = "unknown"
    If PlayerRef.GetCurrentLocation()
        sLoc = PlayerRef.GetCurrentLocation().GetName()
    EndIf
    String sPolicy = "NPCs may not target the player"
    If _PlayerTargetPolicy() == 1
        sPolicy = "NPCs may target the player"
    ElseIf _PlayerTargetPolicy() == 2   ; S467
        sPolicy = "NPCs may target the player, who is asked first"
    EndIf
    String sTavern = "no"
    If _DaemonIsTavernClass()
        sTavern = "yes"
    EndIf
    Int iHour = (Utility.GetCurrentGameTime() * 24.0) as Int % 24
    String sTod = "midday"
    If iHour < 5 || iHour >= 21
        sTod = "deep night"
    ElseIf iHour < 8
        sTod = "early morning"
    ElseIf iHour >= 17
        sTod = "evening"
    EndIf
    ; the action library: the mode pool (band-3 full set, premise-steered;
    ; WombHit stays mode-stripped per R-5) + the downed-family subset
    ; appended when ANY roster entry is downed (3.2: the roster reports,
    ; the library constrains).
    String sLib = ""
    String[] pool = _DaemonOptionsPool(asMode, akSubject, 3)
    Int a = 0
    While a < pool.Length
        If a > 0
            sLib = sLib + ", "
        EndIf
        sLib = sLib + pool[a]
        a += 1
    EndWhile
    Bool bAnyDowned = False
    Int r = 0
    While r < aiRosterN && !bAnyDowned
        If _akLaneRoster[r] && _IsDownedAny(_akLaneRoster[r])
            bAnyDowned = True
        EndIf
        r += 1
    EndWhile
    If bAnyDowned
        String[] dpool = _DaemonDownedActionPool()
        Int d2 = 0
        While d2 < dpool.Length
            sLib = sLib + ", " + dpool[d2]
            d2 += 1
        EndWhile
    EndIf
    Int iTier = _DaemonArousalTier(akSubject)
    ; [REV-174a A36] the CONDITIONAL PROMPT SECTION (target-side steering,
    ; DRAFT wording at the user's pen): Bio Led (1) / Relationship Priority
    ; (2) add a targetSteer field to the pack -- facts in, trust the LLM;
    ; the roster itself is NEVER filtered for these (A36a doctrine).
    ; [REV-174a A43/A46 GUARD OF RECORD] targetSteer renders ONLY on the
    ; single-target modes (sel 1/2); with Wide retired no other value can
    ; carry it -- Random and the population filters emit no steer.
    String sSteer = ""
    Int iTgt = _SelectionTarget(asMode)
    If iTgt == 1
        sSteer = "bio-led: read the subject's own Relationships in their bio and favor a target they already know - an existing relationship suits this moment"
    ElseIf iTgt == 2
        sSteer = "relationship-priority: favor someone from the subject's own Relationships, and let WHY steer the pick - a disliked rival suits a hostile act, an intimate friend a warm one"
    EndIf
    ; [REV-178a Leg 1.2, user ruling 2026-11-06] the v23 target space has no
    ; Bio Led/RP values, so the steer fell through EMPTY while the prompt
    ; still guards {{ targetSteer }} -- bind the PLAYER-TARGET RULE SIGN
    ; (mirror of playerTargetPolicy, Mephala-construction; scoped to the rule
    ; sign: it does not and must not resolve relationship naming).
    If sSteer == ""
        sSteer = sPolicy
    EndIf
    String sSteerJson = ""
    If sSteer != ""
        sSteerJson = ",\"targetSteer\":\"" + _JsonEsc(sSteer) + "\""
    EndIf
    ; [REV-174c T2 Leg 1 / dogfood items 12+13] GS-SHAPE PARITY (the tranche-1
    ; first-silent-link differential: the working GS pack vs the never-bound
    ; Baka pack): (a) the LEGACY npc* KEYS return (npcName/npcUUID/npcSex --
    ; the working GS pack carries BOTH vocabularies; if the engine's pack->
    ; context binding is keyed/gated on the legacy vocabulary, this rebinds it)
    ; + maxRecentEvents; (b) SEQUENTIAL ACCUMULATION per REV-167e D.1a -- the
    ; GS 10-27 trace proved single giant Return expressions can drop runtime
    ; pairs (Papyrus temp-overflow class); this builder WAS one giant Return;
    ; (c) DEFENSIVE ESCAPES: actionLibrary is _JsonEsc'd (the action-pool join
    ; is the widest free-text surface -- a runtime quote/backslash anywhere in
    ; it would invalidate the pack JSON and silently drop the whole context,
    ; the exact observed symptom). Roster escapes (name/state/gloss) ride the
    ; candidates[] builder.
    String s = "{\"npcName\":\"" + _JsonEsc(akSubject.GetDisplayName()) \
        + "\",\"npcUUID\":" + _UuidJsonLiteralCtx(akSubject) \
        + ",\"npcSex\":\"" + sSex + "\""
    s = s + ",\"subjectName\":\"" + _JsonEsc(akSubject.GetDisplayName()) \
        + "\",\"subjectSex\":\"" + sSex + "\""
    s = s + ",\"subjectUUID\":" + _UuidJsonLiteralCtx(akSubject)
    s = s + ",\"subjectArousalBand\":\"" + _DaemonArousalBandRaw(akSubject, iTier) + "\""
    s = s + ",\"candidates\":[" + _DaemonLaneRosterJson() + "]"
    s = s + ",\"location\":\"" + _JsonEsc(sLoc) + "\",\"tavern\":\"" + sTavern + "\""
    s = s + ",\"timeOfDay\":\"" + sTod + "\",\"targetSexLevel\":\"" + _TargetSexLevel() + "\""
    s = s + ",\"playerTargetPolicy\":\"" + sPolicy + "\"" + sSteerJson
    s = s + ",\"actionLibrary\":\"" + _JsonEsc(sLib) + "\",\"maxRecentEvents\":12}"
    ; [REV-178 L4] THE §6.5 ADDITIVE GROWTH: subjectPool (sticky-5 +
    ; dialogue-priority + proximity), player (TARGET-pool constant only,
    ; OR2), cadenceBand (V6: read at dispatch), selectionMethod. Existing
    ; fields byte-stable above; the steer stays per A36/A43 (v23 target
    ; space has no Bio Led/RP values, so sSteerJson is empty in practice --
    ; kept for the transition window).
    _NarrSubjectPoolBuild(akSubject, aiRosterN, _SelectionSubject(asMode))
    s = StringUtil.Substring(s, 0, StringUtil.GetLength(s) - 1)   ; drop the closing brace
    s = s + ",\"subjectPool\":[" + _NarrSubjectPoolJson() + "]"
    String sPlayerF = _NarrPlayerField()
    If sPlayerF != ""
        s = s + ",\"player\":" + sPlayerF
    EndIf
    s = s + ",\"cadenceBand\":\"" + _NarrCadenceBand(asMode) + "\""
    s = s + ",\"selectionMethod\":\"" + _NarrSelectionMethodWord(asMode) + "\""
    s = s + "}"
    ; [REV-178 L4/§6.5] the composition-level parse receipt (structural
    ; lint on the FINAL string; devkit-side parse receipts at dogfood).
    _JsonLintOK(s, "_DaemonTwoStagePack")
    Return s
EndFunction

; [REV-174 D3 3.1/3.4] THE ASK: one consideration per tick on the subject +
; roster; the answer's TARGET: resolves the pair at fire time. Callbacks stay
; OnBakaMuseConsideration / OnMolagConsideration (both now share the unified
; two-stage answer path). Returns False on dispatch refusal (named drop
; sentinel, skip tick -- A1 de-randomized, no fallbacks).
Bool Function _DaemonTwoStageAsk(String asMode, Actor akSubject, Int aiRosterN)
    _bLanePending = True
    _fLanePendingStamp = Utility.GetCurrentRealTime()   ; [REV-178a Leg 7]
    _akLaneSubject = akSubject
    _sLaneMode = asMode
    String sPrompt = "snbaka_mephala_consideration"
    String sCb = "OnBakaMuseConsideration"
    If asMode == "MolagBal"
        sPrompt = "snbaka_molagbal_consideration"
        sCb = "OnMolagConsideration"
    EndIf
    String sPack = _DaemonTwoStagePack(akSubject, aiRosterN, asMode)
    Int sent = SkyrimNetApi.SendCustomPromptToLLM(sPrompt, "", sPack, Self as Quest, "SkyrimNet_BakaIntegration", sCb)
    ; [REV-178d Leg 1] ARM-AT-DISPATCH: the cadence slot is consumed HERE,
    ; when an ask actually leaves. A refused dispatch (rc != 1, an API-level
    ; failure, not an answer) arms nothing -- the tick's 5s idle re-arm
    ; retries instead. Refused/empty ANSWERS re-arm normally: the attempt
    ; cost its interval at dispatch (S244 ruling 1.3).
    If sent == 1
        If asMode == "MolagBal"
            _fBakaDaemonNextRT = Utility.GetCurrentRealTime() + StorageUtil.GetFloatValue(None, "SNBaka.MolagBalCadence", 60.0)
        Else
            _fBakaDaemonNextRT = Utility.GetCurrentRealTime() + StorageUtil.GetFloatValue(None, "SNBaka.MephalaCadence", 60.0)
        EndIf
        _Log("[SNBaka] daemon cadence armed at dispatch (" + asMode + ", next in " + (_fBakaDaemonNextRT - Utility.GetCurrentRealTime()) + "s) -- REV-178d Leg 1")
    EndIf
    If sent != 1
        _bLanePending = False
        _akLaneSubject = None
        _sLaneMode = ""
        _iLaneRosterN = 0
        _Log("[SNBaka] daemon two-stage dispatch refused (rc=" + sent + ", " + sPrompt + ") -- named drop, skip tick -- REV-174 D3")
        Return False
    EndIf
    Return True
EndFunction

; [REV-178d Leg 2] BOUNDARY TRUNCATION (S244 Leg 3.1, the _GSTruncateCase
; mirror): overflow cuts at the LAST SENTENCE TERMINATOR (. ! ?) inside the
; window; else the LAST SPACE; only a window with neither (one uninterrupted
; token) falls to the hard cut. Never mid-word. Receipt'd per cut.
String Function _DaemonTruncateCase(String asCase, Int aiMax)
    If StringUtil.GetLength(asCase) <= aiMax
        Return asCase
    EndIf
    Int iCut = -1
    Int iSpace = -1
    Int i = aiMax - 1
    While i >= 0
        String c = StringUtil.GetNthChar(asCase, i)
        If iCut == -1 && (c == "." || c == "!" || c == "?")
            iCut = i + 1
        EndIf
        If iSpace == -1 && c == " "
            iSpace = i
        EndIf
        If iCut != -1
            i = -1
        Else
            i -= 1
        EndIf
    EndWhile
    String sOut = ""
    If iCut > 0
        sOut = StringUtil.Substring(asCase, 0, iCut)
    ElseIf iSpace > 0
        sOut = StringUtil.Substring(asCase, 0, iSpace)
    Else
        sOut = StringUtil.Substring(asCase, 0, aiMax)
    EndIf
    _Log("[SNBaka] CASE boundary truncation: " + StringUtil.GetLength(asCase) + " -> " + StringUtil.GetLength(sOut) + " chars (cut mode " + iCut + "/" + iSpace + ") -- REV-178d Leg 2")
    Return sOut
EndFunction

; ============================================================================
; [REV-174 D3 4.3] THE DESC COMPOSITION ENGINE -- Papyrus pragmatic split
; (design doc 5.2's expected fallback; no DevKit/DeDService native surface on
; this machine -- the native-composition discovery leg stays flagged for the
; DLL session). Verb phrases = desc-sentence-templates.md sec.5a/5b rows
; VERBATIM (the user-edited source of record; fixes + the four per-mode
; variants applied). A missing verb = named content gap sentinel + the
; `<Subject> <action label> <Target>.` degradation for THAT fire only (4.3).
; ============================================================================
String Function _DaemonVerbPhrase(String asAction, String asMode)
    ; per-mode variants first (sec.5b -- one phrase cannot serve all four)
    If asMode == "MolagBal"
        If asAction == "FlirtFace"
            Return "lifted the chin of"
        ElseIf asAction == "FrontHug"
            Return "drew in and held in a hard, owning embrace with"
        ElseIf asAction == "KissLove"
            Return "pressed a claiming kiss onto the lips of"
        EndIf
    ElseIf asMode == "Mephala"
        If asAction == "ForcedKiss"
            Return "stole a kiss that was never offered from"
        EndIf
    EndIf
    ; the base map (sec.5a fixes applied verbatim)
    If asAction == "Flirt"
        Return "let a deliberate flirtation slip toward"
    ElseIf asAction == "FlirtFace"
        Return "leaned in to admire the face of"
    ElseIf asAction == "FlirtBreast"
        Return "let their gaze and fingers drift across the chest of"
    ElseIf asAction == "FlirtPussy"
        Return "brushed a bold hand between the legs of"
    ElseIf asAction == "BackHug"
        Return "came up behind and wrapped both arms around"
    ElseIf asAction == "FrontHug"
        Return "drew into a close, holding embrace with"
    ElseIf asAction == "KissLove"
        Return "pressed a lingering kiss on the lips of"
    ElseIf asAction == "ArmHold"
        Return "took firm hold of the arm of"
    ElseIf asAction == "ShowingOffBody"
        Return "put their body shamelessly on display for"
    ElseIf asAction == "TouchBreasts"
        Return "reached out and cupped the breasts of"
    ElseIf asAction == "SuckBreasts"
        Return "lowered their mouth to the bared chest of"
    ElseIf asAction == "ExaminePrivates"
        Return "made a slow show of examining the bareness of"
    ElseIf asAction == "PlayPrivates"
        Return "toyed freely and openly with the privates of"
    ElseIf asAction == "FondlePussy"
        Return "lasciviously fondled the most private of places on"
    ElseIf asAction == "Spanking"
        Return "dealt a stinging slap to the backside of"
    ElseIf asAction == "DrunkExploit"
        Return "took shameless advantage of the drunken state of"
    ElseIf asAction == "DrugFood"
        Return "shared something to eat with"   ; S448 covert: nobody learns of the drug
    ElseIf asAction == "OralOnTarget"
        Return "on their knees, set to giving oral pleasure to"
    ElseIf asAction == "Investigate"
        Return "performed a searching, lingering inspection of"
    ElseIf asAction == "CapturedInspect"
        Return "held in place and inspected every inch of"
    ElseIf asAction == "Strip"
        Return "stripped the clothes from"
    ElseIf asAction == "Struggle"
        Return "groped and grappled bodily with"
    ElseIf asAction == "ChokeHug"
        Return "closed around in a crushing embrace, squeezing the breath out of"
    ElseIf asAction == "ChokeHelpless"
        Return "closed their hands on the helpless throat of"
    ElseIf asAction == "WombHit"
        Return "drove a rough blow into the lower abdomen of"
    ElseIf asAction == "PinHelpless"
        Return "pinned the helpless body of"
    ElseIf asAction == "Subdue"
        Return "broke the resistance of and forced submission from"
    ElseIf asAction == "BackHugMolest"
        Return "came up behind, wrapped close, and roamed the body of"
    ElseIf asAction == "ApplyTattoo"
        Return "inked a fresh tattoo onto the bare skin of"
    ; [REV-174f Leg 4.1 -- NEUTRAL ACTION SET] base-map additions so the neutral
    ; fanned lanes (and any random leg that fires these) compose instead of
    ; degrading. Neutral register; NO daedric allusion (5a/5b class, DRAFT).
    ElseIf asAction == "ForcedKiss"
        Return "kissed without asking, taking it from"
    ElseIf asAction == "SpankTarget"
        Return "landed a hard slap on the backside of"
    ElseIf asAction == "SlapFace"
        Return "cracked an open hand across the face of"
    ElseIf asAction == "BreastSlap"
        Return "slapped the bared breast of"
    ElseIf asAction == "SexSpank"
        Return "dealt a mid-act spank to the backside of"
    ElseIf asAction == "ForcedTattoo"
        Return "held down and inked a tattoo onto the skin of"
    ElseIf asAction == "RemoveTattoos"
        Return "removed the tattoos from the skin of"
    ElseIf asAction == "AskTattoo"   ; S470 the split
        Return "asked to ink a mark onto the skin of"
    ElseIf asAction == "CommandTattoo"
        Return "directed a fresh marking onto the skin of"
    ElseIf asAction == "TieUp"
        Return "bound the hands of"
    ElseIf asAction == "Untie"
        Return "unbound the hands of"
    ElseIf asAction == "Release"
        Return "released the hold on"
    ElseIf asAction == "HelpUp"
        Return "offered a helping hand to"
    ElseIf asAction == "LapSit"
        Return "settled into the lap of"
    ElseIf asAction == "Capture"
        Return "seized and carried off"
    ElseIf asAction == "SellToSlavery"
        Return "sold the freedom of"
    ElseIf asAction == "EnslaveFollower"
        Return "forced the collar of servitude onto"
    ElseIf asAction == "Execute"
        Return "ended the life of"
    ElseIf asAction == "Escalate"
        Return "took by force the body of"
    ElseIf asAction == "InterruptScene"
        Return "interrupted, stepping in on"
    ElseIf asAction == "CallOff"
        Return "called off the attack on"
    ElseIf asAction == "CreatureEscalate"
        Return "closed in on the helpless body of"
    ElseIf asAction == "StripRestore"
        Return "handed the clothes back to"
    ElseIf asAction == "Express"
        Return "let an unguarded expression slip in front of"
    EndIf
    Return ""   ; the named-gap degradation path (4.3)
EndFunction

; [REV-174 D3 4.3] the composed DESC sentence -- subject name -> semantic
; middle -> target name, per-mode frame sentences (4.3 DRAFT register class;
; names are composed text, NEVER template variables -- R-D8/sec.137). ASCII.
; [REV-178c Leg 3] THE REASONING LINE (Baka mirror of the GS _GSComposeDesc
; rider): the two-stage consideration answer's CASE sentence composes into
; the fire-time cue desc. Desc shape becomes "<S> <phrase> <T> -- <CASE
; sentence>" (S434c: the trailing "Those nearby see and react..." closer retired)
; (the user's line of record rides verbatim after the CASE; composed shape
; is engine-facing text derived from model output + the user's sentence --
; register DRAFT at the pen). Narrative path ONLY: the neutral Action lane,
; random legs, and mechanical fallbacks call this composer WITHOUT asCase
; (the reasoning line is never fabricated). ASCII " -- " separator by rule.
; Cap of record: 240 chars HARD CUT on the CASE fragment (matches the GS
; composer cap; no ellipsis). Sentinel: one log line per with-case fire (the
; adoption tally metric).
String Function _DaemonComposeDesc(String asMode, Actor akInitiator, Actor akTarget, String asAction, String asCase = "")
    String sS = akInitiator.GetDisplayName()
    String sT = akTarget.GetDisplayName()
    String sPhrase = _DaemonVerbPhrase(asAction, asMode)
    String sBase = ""
    If sPhrase == ""
        _Log("[SNBaka] desc content GAP: no verb phrase for action '" + asAction + "' (" + asMode + ") -- degrading to label form for THIS fire (standing gap list item) -- REV-174 D3 4.3")
        sBase = sS + " " + asAction + " " + sT + "."
    ElseIf asMode == "Action"
        ; [REV-174f Leg 4.1] the NEUTRAL frame -- no daedric allusion, no mode
        ; framing: "<Subject> <verb phrase> <Target>." (5a class, DRAFT).
        sBase = sS + " " + sPhrase + " " + sT + "."
    ElseIf asMode == "MolagBal"
        sBase = sS + " took what this moment offered and " + sPhrase + " " + sT + "."
    ElseIf asMode == "Sanguine"
        sBase = sS + " gave themselves over to the revel and " + sPhrase + " " + sT + "."
    ElseIf asMode == "Sheogorath"
        sBase = sS + ", on a whim, " + sPhrase + " " + sT + "."
    Else
        sBase = sS + " gave in to their secretly held desires and " + sPhrase + " " + sT + "."
    EndIf
    If asCase == ""
        Return sBase
    EndIf
    ; [REV-179 Leg 2] CASE COMPOSE-TIME TOGGLE (ruling of record (c), 178d
    ; dogfood; Baka mirror of the GS GSAnim.CaseInCue gate): SNBaka.CaseInCue,
    ; None-keyed StorageUtil, DEFAULT ON (1). OFF = plain desc everywhere
    ; downstream -- base sentence ONLY (no CASE fragment, no closing sentence,
    ; no per-lane logic); read fresh per fire.
    If StorageUtil.GetIntValue(None, "SNBaka.CaseInCue", 1) != 1
        _Log("[SNBaka] CASE cue append OFF (plain desc, case len=" + StringUtil.GetLength(asCase) + ") -- REV-179 Leg 2")
        Return sBase
    EndIf
    asCase = _DaemonTrimSpaces(asCase)
    ; [REV-178d Leg 2] S244 Leg 3.1 (Baka mirror): boundary truncation --
    ; last sentence terminator, else last space, NEVER mid-word.
    asCase = _DaemonTruncateCase(asCase, 240)
    If StringUtil.GetLength(asCase) > 0
        String c = StringUtil.GetNthChar(asCase, StringUtil.GetLength(asCase) - 1)
        If c != "." && c != "!" && c != "?"
            asCase = asCase + "."
        EndIf
    EndIf
    String sHead = sBase
    If StringUtil.GetLength(sHead) > 0 && StringUtil.GetNthChar(sHead, StringUtil.GetLength(sHead) - 1) == "."
        sHead = StringUtil.Substring(sHead, 0, StringUtil.GetLength(sHead) - 1)
    EndIf
    _Log("[SNBaka] reasoning line appended (case len=" + StringUtil.GetLength(asCase) + ") -- with-CASE desc -- REV-178c Leg 3")
    ; [S434c] the generic closer ("Those nearby see and react to what they've
    ; just witnessed.") is retired, as on the GS side: the cue ends on the reasoning line.
    Debug.Trace("[SNBaka] with-CASE cue composed without closer -- S434c")
    Return sHead + " -- " + asCase
EndFunction

; ============================================================================
; [REV-174 D3 4/6] REACTION LANES + REACT ARBITRATION (the emission pass,
; 4.5 steps 2-5; fire-side, all modes incl. random legs). Lane bitmask:
; 1=narr 2=thought 4=pspeech 8=pthought. All four lanes ON by default (A15).
; ============================================================================

; [REV-174 D3 4.6] the enabled lane set, read FRESH per fire (no caching) --
; Baka modes read the motherboard properties; GS modes read GSAnim.* keys.
Int Function _LaneEnabledSet(String asMode)
    If asMode == "Action"
        ; [REV-174f Leg 4.4] the NEW mode-agnostic keys (SNBaka.Action.Lane_*),
        ; read FRESH per fire. Defaults mirror A15: narr/pspeech/pthought ON,
        ; thought OFF. MCM toggles live on the Baka Interactions page (DRAFT).
        Int m = 0
        If StorageUtil.GetIntValue(None, "SNBaka.Action.Lane_narr", 1) == 1
            m = m + 1
        EndIf
        ; [REV-184 Leg 4 -- D4] the THOUGHT bit is RETIRED ("gone, not off",
        ; user ruling of record): bit 2 can never be set here, so the retired
        ; lane can never fire, rotate, or be picked -- no dangling consumers.
        If StorageUtil.GetIntValue(None, "SNBaka.Action.Lane_pspeech", 0) == 1
            m = m + 4
        EndIf
        If StorageUtil.GetIntValue(None, "SNBaka.Action.Lane_pthought", 1) == 1
            m = m + 8
        EndIf
        Return m
    ElseIf asMode == "Mephala"
        Int m = 0
        If bMephalaLaneNarr
            m = m + 1
        EndIf
        ; [REV-184 Leg 4 -- D4] thought bit RETIRED (never read again); PSpeech
        ; DEFAULT flips OFF (property re-see below) -- PThought keeps its ON
        ; default (the ruling retires npc-thought only).
        If bMephalaLanePSpeech
            m = m + 4
        EndIf
        If bMephalaLanePThought
            m = m + 8
        EndIf
        Return m
    ElseIf asMode == "MolagBal"
        Int m = 0
        If bMolagBalLaneNarr
            m = m + 1
        EndIf
        If bMolagBalLanePSpeech
            m = m + 4
        EndIf
        If bMolagBalLanePThought
            m = m + 8
        EndIf
        Return m
    ElseIf asMode == "Sanguine" || asMode == "Sheogorath"
        String sPfx = "GSAnim.SanguineLane_"
        If asMode == "Sheogorath"
            sPfx = "GSAnim.SheogorathLane_"
        EndIf
        Int m = 0
        If StorageUtil.GetIntValue(None, sPfx + "narr", 1) == 1
            m = m + 1
        EndIf
        ; [REV-184 Leg 4 -- D4] Sanguine/Sheogorath thought bit RETIRED; pspeech
        ; + pthought DEFAULTS flip OFF (fresh installs; existing saves keep their
        ; saved values -- the migration note of record).
        If StorageUtil.GetIntValue(None, sPfx + "pspeech", 0) == 1
            m = m + 4
        EndIf
        If StorageUtil.GetIntValue(None, sPfx + "pthought", 1) == 1
            m = m + 8
        EndIf
        Return m
    EndIf
    Return 1
EndFunction

; [REV-174g A37] per-mode last-fired-lane state for the NO-REPEAT ROTATION
; (the lane BIT last fired per mode: 1=narr 2=thought 4=pspeech 8=pthought;
; 0 = none yet). Script-local member state; rotation never repeats the same
; lane back-to-back within a mode while another lane is enabled.
Int _iLastLaneMephala = 0
Int _iLastLaneMolagBal = 0
Int _iLastLaneSanguine = 0
Int _iLastLaneSheogorath = 0
Int _iLastLaneAction = 0

Int Function _LaneLastGet(String asMode)
    If asMode == "MolagBal"
        Return _iLastLaneMolagBal
    ElseIf asMode == "Sanguine"
        Return _iLastLaneSanguine
    ElseIf asMode == "Sheogorath"
        Return _iLastLaneSheogorath
    ElseIf asMode == "Action"
        Return _iLastLaneAction
    EndIf
    Return _iLastLaneMephala
EndFunction

Function _LaneLastSet(String asMode, Int iLane)
    If asMode == "MolagBal"
        _iLastLaneMolagBal = iLane
    ElseIf asMode == "Sanguine"
        _iLastLaneSanguine = iLane
    ElseIf asMode == "Sheogorath"
        _iLastLaneSheogorath = iLane
    ElseIf asMode == "Action"
        _iLastLaneAction = iLane
    Else
        _iLastLaneMephala = iLane
    EndIf
EndFunction

; [REV-174 D3 6.1] the REACT: field parse -- whitespace-normalized,
; case-insensitive (rev-22 rider), comma/plus separated keywords from the
; A13c four-lane set: narr, pspeech, pthought, thought, all, none.
; Returns the picked lane bitmask (0 = the none pick -- a legitimate pick,
; distinct from -1), or -1 for unparseable/empty/contradictory (fail-open).
; NOTE: Papyrus has no bitwise ops -- the mask is additive with disjoint
; powers of two; Bool params are by-value so the none pick is the 0 return.
Int Function _ReactParseLanes(String asReact)
    If asReact == ""
        Return -1
    EndIf
    String s = _DaemonTrimSpaces(asReact)
    s = _LowerAscii(s)
    s = _StrReplace(s, "+", ",")
    String[] toks = StringUtil.Split(s, ",")
    Int mask = 0
    Bool bAnyTok = False
    Bool bAll = False
    Bool bNone = False
    Int i = 0
    While i < toks.Length
        String t = _DaemonTrimSpaces(toks[i])
        If t != ""
            bAnyTok = True
            If t == "all"
                bAll = True
            ElseIf t == "none"
                bNone = True
            ElseIf t == "narr"
                mask = mask + 1
            ElseIf t == "thought"
                ; [REV-184 D4] the npc-thought lane is RETIRED ("gone, not
                ; off"): the keyword parses but contributes NO lane (bit 2
                ; can never be set again). A pick naming it intersects the
                ; enabled set empty -> rotation among the survivors.
                mask = mask + 0
            ElseIf t == "pspeech"
                mask = mask + 4
            ElseIf t == "pthought"
                mask = mask + 8
            Else
                Return -1   ; unknown keyword = unparseable -> fail-open (6.2)
            EndIf
        EndIf
        i += 1
    EndWhile
    If !bAnyTok
        Return -1
    EndIf
    ; [REV-184 D4] the ALL mask drops the retired thought bit: 15 -> 13
    ; (narr 1 + pspeech 4 + pthought 8; bit 2 gone with the lane).
    If bAll
        mask = 13
    EndIf
    If bNone && mask == 0
        Return 0
    EndIf
    If bNone && mask != 0
        Return -1   ; 'none' mixed with lane keywords = contradictory -> fail-open
    EndIf
    Return mask
EndFunction

; ASCII lowercase (Papyrus's StringUtil has no ToLower; letters only).
String Function _LowerAscii(String asIn)
    String s = ""
    Int i = 0
    Int len = StringUtil.GetLength(asIn)
    While i < len
        String c = StringUtil.GetNthChar(asIn, i)
        Int code = StringUtil.AsOrd(c)
        If code >= 65 && code <= 90
            c = StringUtil.AsChar(code + 32)
        EndIf
        s = s + c
        i += 1
    EndWhile
    Return s
EndFunction

; [REV-174f Leg 4.2] THE NEUTRAL FANNED ACTION LANES -- LLM- and player-initiated
; fires ONLY. Daemon/mode-initiated interactions NEVER fan here: the daemon
; dispatch sets SNBaka.DaemonFire around its executor chain and this helper
; no-ops under it, so NO single fire ever double-fans (receipt of record). Uses
; the SAME arbitration/cap machinery via _DaemonLaneFire("Action") with
; abRandomLeg=True (no LLM REACT in the loop on menu/hotkey/LLM fires ->
; all-enabled fan-out, the random-leg rule). Desc = neutral frame composed by
; _DaemonComposeDesc("Action"). Re-entrancy/funnel dedup: same pair inside 2s =
; one fan per fire (executor chains like Spanking -> SpankTarget).
Int _iActFanInit = 0
Int _iActFanTgt = 0
Float _fActFanAt = 0.0

; S470 (the [REV-240] test: SexLab requests during Baka actions; user: "I want it to only last 15s, and from the action
; start, not the end. I want it to be a setting too, default on"): SkyrimNet_SexLab offers its sex, punish, comfort,
; express and dress / undress entry actions only to a speaker without the StorageUtil int
; "skyrimnet_sexlab_scene_actor_lock" (its own eligibility rule; 0.37.10 no longer writes the key itself). For 15 s from a
; Baka action's start both actors carry it, so a reaction line cannot open a SexLab request mid-action. DeD clears only the
; keys it set (the list DeD.SLHold.Actors), all of them on load and when the setting goes off.
Bool _slHoldLoop = False

Function _SLStartHold(Actor akA, Actor akB, String asAction)
    If StorageUtil.GetIntValue(None, "DeD.SLHold.On", 1) != 1
        Return
    EndIf
    If Game.GetModByName("SkyrimNet_SexLab.esp") == 255
        Return
    EndIf
    Float untilRT = Utility.GetCurrentRealTime() + 15.0
    _SLHoldOne(akA, untilRT)
    _SLHoldOne(akB, untilRT)
    Debug.Trace("[SNBaka] SexLab start hold: " + asAction + " (" + akA.GetDisplayName() + " / " + akB.GetDisplayName() + ") - no SexLab request for 15 s -- S470")
    If !_slHoldLoop
        _slHoldLoop = True
        RegisterForModEvent("DeD_SLHoldTick", "OnSLHoldTick")
        SendModEvent("DeD_SLHoldTick")
    EndIf
EndFunction

Function _SLHoldOne(Actor ak, Float afUntil)
    If !ak
        Return
    EndIf
    Bool ours = StorageUtil.FormListFind(None, "DeD.SLHold.Actors", ak) >= 0
    If !ours && StorageUtil.HasIntValue(ak, "skyrimnet_sexlab_scene_actor_lock")
        Debug.Trace("[SNBaka] SexLab start hold: " + ak.GetDisplayName() + " already carries the key (not DeD's) - left alone -- S470")
        Return
    EndIf
    StorageUtil.SetIntValue(ak, "skyrimnet_sexlab_scene_actor_lock", 1)
    StorageUtil.SetFloatValue(ak, "DeD.SLHold.Until", afUntil)
    If !ours
        StorageUtil.FormListAdd(None, "DeD.SLHold.Actors", ak, False)
    EndIf
EndFunction

; Releases the holds that ran out (abAll: every hold DeD set; on load and when the setting is off).
Function _SLHoldSweep(Bool abAll, String asWhy)
    Float now = Utility.GetCurrentRealTime()
    Bool off = StorageUtil.GetIntValue(None, "DeD.SLHold.On", 1) != 1
    Int i = StorageUtil.FormListCount(None, "DeD.SLHold.Actors") - 1
    While i >= 0
        Form f = StorageUtil.FormListGet(None, "DeD.SLHold.Actors", i)
        If !f || abAll || off || now >= StorageUtil.GetFloatValue(f, "DeD.SLHold.Until", 0.0)
            If f
                StorageUtil.UnsetIntValue(f, "skyrimnet_sexlab_scene_actor_lock")
                StorageUtil.UnsetFloatValue(f, "DeD.SLHold.Until")
                Debug.Trace("[SNBaka] SexLab start hold released: " + (f as Actor).GetDisplayName() + " (" + asWhy + ") -- S470")
            EndIf
            StorageUtil.FormListRemoveAt(None, "DeD.SLHold.Actors", i)
        EndIf
        i -= 1
    EndWhile
EndFunction

Event OnSLHoldTick(String asEventName, String asArg, Float afNum, Form akSender)
    Int guard = 0
    While StorageUtil.FormListCount(None, "DeD.SLHold.Actors") > 0 && guard < 900
        Utility.Wait(1.0)
        _SLHoldSweep(False, "15 s")
        guard += 1
    EndWhile
    _slHoldLoop = False
EndEvent

; S470 (user, on the kiss camera: "it should be in third person, absolutely, but no shake or spin. Let the user control
; their own camera."): a kiss with the player starts in third person; DeD moves the camera no further.
Function _KissThirdPerson(Actor akA, Actor akB, String asAction)
    If (akA == PlayerRef || akB == PlayerRef) && Game.GetCameraState() == 0
        Game.ForceThirdPerson()
        Debug.Trace("[SNBaka] " + asAction + ": the player was in first person - third person for the kiss -- S470")
    EndIf
EndFunction

Function _ActionLaneFire(Actor akInitiator, Actor akTarget, String asAction)
    If !akInitiator || !akTarget || akInitiator == akTarget
        Return
    EndIf
    _SLStartHold(akInitiator, akTarget, asAction)   ; S470: before any fan skip - every action that starts
    If _DTQuiet(akInitiator) || _DTQuiet(akTarget)
        Debug.Trace("[SNBaka][DT] action-lane fan held back during a Dirty Talk approach: " + asAction + " -- S486")
        Return
    EndIf
    ; S467: an action about to be refused, or held by a direction, is not narrated. S467b (user: "I don't want to turn
    ; off reactions for director mode actions ... The target reacting to the action is fine, and wanted"): a directed
    ; action fans as any other; the 15 s hold keeps other actions off the pair while it plays.
    Bool dirFan = DeDService.DirectorDirected(akInitiator)
    If dirFan
        Debug.Trace("[SNBaka] action-lane fan: " + asAction + " is a directed action - reactions fire -- S467b")
    EndIf
    If !dirFan && akTarget == PlayerRef && akInitiator != PlayerRef && !_PlayerTargetFanOK(akInitiator)   ; S468: not for a direction
        Debug.Trace("[SNBaka] action-lane fan SKIPPED: " + asAction + " on the player - the player-target policy refuses it, or has not asked yet -- S467")
        Return
    EndIf
    If DeDService.DirectorHolds(akInitiator, akTarget)
        Debug.Trace("[SNBaka] action-lane fan SKIPPED: " + asAction + " - a Director hold -- S467")
        Return
    EndIf
    If StorageUtil.GetIntValue(None, "SNBaka.DaemonFire", 0) == 1
        Debug.Trace("[SNBaka] action-lane fan SUPPRESSED (daemon/mode fire -- mode-branded lanes exclusively): " + asAction)
        Return
    EndIf
    Float fNow = Utility.GetCurrentRealTime()
    If _iActFanInit == akInitiator.GetFormID() && _iActFanTgt == akTarget.GetFormID() \
        && (fNow - _fActFanAt) < 2.0
        Debug.Trace("[SNBaka] action-lane fan DEDUP (executor funnel, same fire): " + asAction)
        Return
    EndIf
    _iActFanInit = akInitiator.GetFormID()
    _iActFanTgt = akTarget.GetFormID()
    _fActFanAt = fNow
    String sDesc = _DaemonComposeDesc("Action", akInitiator, akTarget, asAction)
    _Log("[SNBaka] neutral action-lane fan: " + asAction + " (" + akInitiator.GetDisplayName() + " -> " + akTarget.GetDisplayName() + ") -- REV-174f Leg 4")
    _DaemonLaneFire("Action", akInitiator, akTarget, sDesc, "", True)
EndFunction

; [REV-174 D3 4.5/6.2 -> REV-174g -> REV-174i -> REV-174j] THE ARBITRATION +
; FAN-OUT: read the enabled set FRESH; the GENERAL cue fires unconditionally
; first (REV-174g fact-cue floor); then AT MOST ONE fanned lane per fire.
; REV-174i A37-v4 (user ruling 2026-11-01 v4) RESTORES LLM ARBITRATION: with
; the master bReactArbitration toggle ON (MCM "LLM Reaction Arbitration",
; default True) the answer's REACT: field picks the lane (intersected with
; enabled). REV-174j A37-v5 (user ruling 2026-11-01 v5, ONE-FANNED-LANE
; CAP): the pick is trimmed to EXACTLY ONE fanned lane -- general cue + one
; fanned lane MAX, never 3 rendered triggers (non-narr preferred on
; multi-lane picks; a lone narr pick still fires the fanned narr lane); the
; NO-REPEAT rotation of REV-174g is demoted to GUARD + FALLBACK (random
; legs, toggle OFF, invalid/off-enabled picks, and exact-mask repeats of the
; last fire). A single-lane enabled set fires 100% in every mode (no-repeat
; sidestepped -- user edge-case ruling).
; Desc identical across the general cue and the fired lane; events registered
; in the SAME tick (4.5.5).
Function _DaemonLaneFire(String asMode, Actor akInitiator, Actor akTarget, String asDesc, String asReact, Bool abRandomLeg)
    String sPfx = "sdb_mephala_mode_"
    If asMode == "MolagBal"
        sPfx = "sdb_molagbal_mode_"
    ElseIf asMode == "Sanguine"
        sPfx = "gsanim_sanguine_mode_"
    ElseIf asMode == "Sheogorath"
        sPfx = "gsanim_sheogorath_mode_"
    ElseIf asMode == "Action"
        ; [REV-174f Leg 4.3] the NEUTRAL fanned set (no mode branding)
        sPfx = "sdb_baka_action_lane_"
    EndIf
    ; [REV-174g Leg 3, user ruling 2026-11-01 v3 -- FACT-CUE FLOOR] the
    ; GENERAL narration cue: registered UNCONDITIONALLY on every action/mode
    ; fire (outside the REACT mask and every lane toggle, BEFORE the
    ; no-lanes early return below) with the full composed desc. The yaml
    ; (sdb_baka_action_general.yaml: prob 1 / cd 0 / prio 5 / interrupt
    ; false) renders it politely every time -- the narration floor that
    ; survives any arbitration outcome.
    ; [REV-178a Leg 6 -- S238 Leg 0 SUPERSEDE, user ruling 2026-11-06] the
    ; general direct-narration cue now registers AFTER arbitration: a
    ; narr-class lane pick SUPPRESSES the general (sentinel below); a non-narr
    ; pick rides alongside it; all lanes off / none fired = the general alone.
    ; The REV-174g "unconditional floor" is superseded for narr fires only.
    Int iEnabled = _LaneEnabledSet(asMode)
    If iEnabled == 0
        SkyrimNetApi.RegisterEvent("sdb_baka_action_general", asDesc, akInitiator, None)
        _Log("[SNBaka] general cue FIRED ALONE (no lanes enabled): sdb_baka_action_general (" + asMode + ", " + akInitiator.GetDisplayName() + ") -- REV-178a Leg 6")
        _Log("[SNBaka] lane fan-out: NO LANES ENABLED (" + asMode + ") -- desc persists to the GM log + the general cue only -- REV-174 D3 6.2 / REV-174g")
        Return
    EndIf
    ; [REV-174i A37-v4, user ruling 2026-11-01 v4] LLM ARBITRATION RESTORED,
    ; NO-REPEAT DEMOTED TO GUARD: the answer's REACT: field arbitrates again
    ; when the master bReactArbitration toggle is ON (MCM "LLM Reaction
    ; Arbitration", default True) -- the 174g v3 ruling had demoted the pick
    ; to evidence-only after the 174f dogfood showed the model mimicking
    ; rendered pthought cues 53 consecutive fires; the user re-ruled for the
    ; LLM pick. The NO-REPEAT rotation survives as FALLBACK + GUARD:
    ; (a) random legs / toggle OFF / missing/invalid/off-enabled REACT ->
    ; rotation (one lane per action stands, the 174g floor); (b) a pick that
    ; exact-masks the last-fired fire rotates instead (never the same lane
    ; twice in a row while another is enabled); (c) SINGLE-LANE ENABLED SET:
    ; fires 100%, no-repeat SIDESTEPPED, arbitration on or off (the 6.2 rule,
    ; user edge-case ruling 2026-11-01 v4). The general cue above is the
    ; unconditional narration floor. (d) [REV-174j A37-v5, user ruling
    ; 2026-11-01 v5] ONE-FANNED-LANE CAP: the pick is trimmed to EXACTLY ONE
    ; fanned lane -- the general cue already narrates, so narr + one other
    ; (3 rendered triggers) is NOT allowed; non-narr preferred on multi-lane
    ; picks, a lone narr pick still fires the fanned narr lane.
    Int iLastLane = _LaneLastGet(asMode)
    Int iFire = 0
    Int iEnabledCount = 0
    Int vCnt = 1
    While vCnt <= 8
        If (iEnabled / vCnt) % 2 == 1
            iEnabledCount += 1
        EndIf
        vCnt = vCnt * 2
    EndWhile
    If iEnabledCount == 1
        iFire = iEnabled
        _Log("[SNBaka] lane arbitration: exactly ONE lane enabled (" + asMode + ") -- fires 100%, no-repeat SIDESTEPPED -- REV-174i A37")
    ElseIf bReactArbitration && !abRandomLeg
        Int iPicked = _ReactParseLanes(asReact)
        If iPicked == -1
            _Log("[SNBaka] lane arbitration: REACT missing/invalid ('" + asReact + "') -- ROTATION FALLBACK -- REV-174i A37")
        ElseIf iPicked == 0
            _Log("[SNBaka] lane arbitration: REACT none pick -- no lanes fire (hollow-action watch item) -- REV-174i A37")
            SkyrimNetApi.RegisterEvent("sdb_baka_action_general", asDesc, akInitiator, None)
            _Log("[SNBaka] general cue FIRED ALONE (no lane fired): sdb_baka_action_general (" + asMode + ") -- REV-178a Leg 6")
            Return
        Else
            Int vI = 1
            While vI <= 8
                If (iPicked / vI) % 2 == 1 && (iEnabled / vI) % 2 == 1
                    iFire = iFire + vI
                EndIf
                vI = vI * 2
            EndWhile
            If iFire == 0
                _Log("[SNBaka] lane arbitration: intersection EMPTY (picked lanes all disabled) -- ROTATION FALLBACK -- REV-174i A37")
            Else
                ; [REV-174j A37-v5, user ruling 2026-11-01 v5] ONE-FANNED-LANE
                ; CAP: the general cue already narrates unconditionally; the
                ; pick is trimmed to EXACTLY ONE fanned lane (never 3 rendered
                ; triggers). A non-narr lane is preferred when the model names
                ; several; a lone narr pick still fires the fanned narr lane.
                Int iCapped = 0
                Int vC = 2
                While vC <= 8 && iCapped == 0
                    If (iFire / vC) % 2 == 1
                        iCapped = vC
                    EndIf
                    vC = vC * 2
                EndWhile
                If iCapped == 0 && (iFire % 2) == 1
                    iCapped = 1
                EndIf
                If iCapped != iFire
                    _Log("[SNBaka] lane arbitration: CAP-TRIM (ONE fanned lane only; fire " + iFire + " -> " + iCapped + ") -- REV-174j A37")
                    iFire = iCapped
                EndIf
                If iFire == iLastLane
                    _Log("[SNBaka] lane arbitration: NO-REPEAT guard (pick repeats last fire " + iLastLane + ") -- ROTATION FALLBACK -- REV-174i A37")
                    iFire = 0
                Else
                    _Log("[SNBaka] lane arbitration: REACT '" + asReact + "' picked=" + iPicked + " enabled=" + iEnabled + " -> fire=" + iFire + " -- REV-174i A37")
                EndIf
            EndIf
        EndIf
    ElseIf abRandomLeg
        _Log("[SNBaka] lane arbitration: random leg (no LLM in the loop) -- ROTATION FALLBACK -- REV-174g A37 / REV-174i")
    Else
        _Log("[SNBaka] lane arbitration: LLM arbitration OFF (manual) -- ROTATION FALLBACK -- REV-174g A37 / REV-174i")
    EndIf
    If iFire == 0
        ; [REV-174g A37] the NO-REPEAT ROTATION (fallback master since
        ; REV-174i): the first enabled lane after this mode's last-fired
        ; lane, circular, never the same lane twice in a row while another
        ; is available.
        Int vRot = 1
        If iLastLane == 2
            vRot = 4
        ElseIf iLastLane == 4
            vRot = 8
        ElseIf iLastLane == 8
            vRot = 1
        EndIf
        Int iGuard = 0
        While iGuard < 4 && iFire == 0
            If vRot != iLastLane && (iEnabled / vRot) % 2 == 1
                iFire = vRot
            EndIf
            vRot = vRot * 2
            If vRot > 8
                vRot = 1
            EndIf
            iGuard += 1
        EndWhile
        If iFire == 0
            ; single-lane set (or only the last lane enabled) -- the
            ; last-fired lane fires; a single enabled lane fires 100% (the
            ; 6.2 rule, preserved).
            iFire = iLastLane
            _Log("[SNBaka] lane arbitration: rotation collapsed to the last-fired lane (" + asMode + ", single-lane set) -- REV-174g A37")
        EndIf
        If iFire == 0
            iFire = 1   ; belt-and-braces (unreachable: iEnabled != 0 above)
        EndIf
        _Log("[SNBaka] lane arbitration: ONE-LANE ROTATION (REV-174g A37): mode=" + asMode + " enabled=" + iEnabled + " last=" + iLastLane + " -> fire=" + iFire)
    EndIf
    _LaneLastSet(asMode, iFire)
    ; [REV-178a Leg 6] the supersede adjudication (S238 Leg 0): narr-class
    ; pick suppresses the general; non-narr rides alongside.
    If (iFire % 2) == 1
        _Log("[SNBaka] general suppressed -- narr lane (" + asMode + ") -- REV-178a Leg 6")
    Else
        SkyrimNetApi.RegisterEvent("sdb_baka_action_general", asDesc, akInitiator, None)
        _Log("[SNBaka] general cue FIRED alongside non-narr lane: sdb_baka_action_general (" + asMode + ", " + akInitiator.GetDisplayName() + ") -- REV-178a Leg 6")
    EndIf
    ; [REV-174a A38a/A38b] the FIRE RECEIPT: none existed on the REV-174
    ; two-stage path (the old notification did not survive the rebuild --
    ; build-fresh, not gating-surviving-code; audit receipt 2026-10-30: zero
    ; _Notify calls on _DaemonLaneFire/_DaemonLaneAnswer fire legs). Now built
    ; ONCE per fire (not per lane), gated by the GLOBAL Debug Notifications
    ; toggle (Settings page, GSAnim.DebugNotify shared key, DEFAULT OFF).
    String sModeLine = asMode
    If asMode == "MolagBal"
        sModeLine = "Molag Bal"
    ElseIf asMode == "Sheogorath"
        sModeLine = "Sheogorath"
    ElseIf asMode == "Action"
        sModeLine = "Action lane"
    EndIf
    If StorageUtil.GetIntValue(None, "GSAnim.DebugNotify", 0) == 1
        String sFireLine = sModeLine + " Mode - " + akInitiator.GetDisplayName()
        If akTarget
            sFireLine = sFireLine + " -> " + akTarget.GetDisplayName()
        EndIf
        Debug.Notification(sFireLine)
    EndIf
    ; the fan-out -- same tick, desc identical across lanes (4.5.5); exactly
    ; ONE lane per fire (REV-174i LLM arbitration+cap, REV-174g rotation
    ; fallback -- both single-fire by construction)
    Int v = 1
    While v <= 8
        If (iFire / v) % 2 == 1
            String sLane = "narr"
            If v == 2
                sLane = "thought"
            ElseIf v == 4
                sLane = "pspeech"
            ElseIf v == 8
                sLane = "pthought"
            EndIf
            ; [REV-174a D1b] PLAYER-LANE BINDING: pspeech/pthought bind the
            ; PLAYER as the event's target actor (DevKit pairs player-voiced
            ; response types with player-bound events; the prior None binding
            ; left the event NPC-attached and the renderer never surfaced it).
            ; [S331] the action lanes no longer interrupt by default (user ruling, REV-196 test);
            ; "Reaction Lanes Interrupt" on = the interrupting copy of the trigger (<lane>_int).
            If asMode == "Action" && v != 2 && StorageUtil.GetIntValue(None, "SNBaka.Action.LaneInterrupt", 0) == 1
                sLane = sLane + "_int"
                _Log("[SNBaka] lane interrupt ON: " + sPfx + sLane + " -- S331")
            EndIf
            If v == 4 || v == 8
                SkyrimNetApi.RegisterEvent(sPfx + sLane, asDesc, akInitiator, Game.GetPlayer())
            Else
                SkyrimNetApi.RegisterEvent(sPfx + sLane, asDesc, akInitiator, None)
            EndIf
            _Log("[SNBaka] lane FIRED: " + sPfx + sLane + " (" + asMode + ", " + akInitiator.GetDisplayName() + " -> " + akTarget.GetDisplayName() + ") -- REV-174 D3")
        EndIf
        v = v * 2
    EndWhile
EndFunction

; [REV-174 D3 3.4] THE UNIFIED TWO-STAGE ANSWER PATH -- one lineage serving
; both Baka modes (Mephala/MolagBal) and, via the same contract, the GS
; callbacks pass through their own shims. Seed-time gates re-run at fire
; time (the OnBakaMuseConsideration standard); every refusal a NAMED drop
; (A1 de-randomized -- no dice, no silent fallback).
Function _DaemonLaneAnswer(String response, Int success)
    String sMode = _sLaneMode
    Actor akSubject = _akLaneSubject
    _bLanePending = False
    _akLaneSubject = None
    _sLaneMode = ""
    If success != 1 || response == ""
        _Log("[SNBaka] daemon two-stage answer: prompt-miss success=" + success + " (" + sMode + ") -- named drop, skip tick -- REV-174 D3 3.4")
        _iLaneRosterN = 0
        Return
    EndIf
    If StringUtil.Find(response, "REFUSE:") >= 0
        _Log("[SNBaka] daemon two-stage answer: LLM REFUSE ('" + _MolagParseLine(response, "REFUSE:") + "') -- named drop -- REV-174 D3 3.4")
        _iLaneRosterN = 0
        Return
    EndIf
    If StringUtil.Find(response, "MISS") >= 0
        _Log("[SNBaka] daemon two-stage answer: LLM MISS -- named drop, skip tick -- REV-174 D3 3.4")
        _iLaneRosterN = 0
        Return
    EndIf
    If !akSubject
        _Log("[SNBaka] daemon two-stage answer: subject vanished -- named drop -- REV-174 D3 3.4")
        _iLaneRosterN = 0
        Return
    EndIf
    ; [REV-178 L5/L6] the narrative contract lines: SUBJECT (validated,
    ; may override the mechanical subject when the mode runs Narrative) +
    ; CASE (log-only, R10 phase 1; OR4: missing = accept + sentinel).
    String sSubjNarr = _MolagParseLine(response, "SUBJECT:")
    String sCaseNarr = _MolagParseLine(response, "CASE:")
    If sCaseNarr == ""
        _Log("[SNBaka] narrative answer CASE missing -- pick accepted (OR4 accept+sentinel) -- REV-178 L6")
    Else
        _Log("[SNBaka] narrative CASE: " + sCaseNarr + " -- REV-178")
    EndIf
    If sSubjNarr != "" && _NarrSelectionMethodWord(sMode) == "narrative"
        Actor akNarr = _NarrResolveSubject(sMode, sSubjNarr)
        If akNarr && !akNarr.IsDead() && !akNarr.IsInCombat()
            _Log("[SNBaka] narrative SUBJECT override: '" + sSubjNarr + "' replaces mechanical pick " + akSubject.GetDisplayName() + " -- REV-178 L6")
            akSubject = akNarr
        ElseIf akNarr
            _Log("[SNBaka] narrative SUBJECT '" + sSubjNarr + "' resolved but guard-failed at fire time -- degrading to mechanical pick (§7.2) -- REV-178 L6")
        Else
            _Log("[SNBaka] narrative SUBJECT invalid -- degrading to mechanical pick (§7.2) -- REV-178 L6")
        EndIf
    EndIf
    ; [REV-178 L4] stickiness (§6.1.4): recorded after the pair resolves
    ; below (subject + target) at the fire site.
    ; ---- STAGE 2a: TARGET resolve -- exact-name roster match at fire time
    String sTgt = _MolagParseLine(response, "TARGET:")
    Actor akTarget = None
    Int r = 0
    While r < _iLaneRosterN && !akTarget
        If _akLaneRoster[r] && _akLaneRoster[r].GetDisplayName() == sTgt
            akTarget = _akLaneRoster[r]
        EndIf
        r += 1
    EndWhile
    ; [REV-178a Leg 2] CASE-FOLDED PASS ONLY (user ruling 2026-11-06): exact
    ; first (the loop above), then ONE folded roster re-walk. NOTHING else --
    ; no gloss, no role, no relationship inference script-side, ever.
    If !akTarget && sTgt != ""
        String sLowT = _AsciiILower(sTgt)
        r = 0
        While r < _iLaneRosterN && !akTarget
            If _akLaneRoster[r] && _AsciiILower(_akLaneRoster[r].GetDisplayName()) == sLowT
                akTarget = _akLaneRoster[r]
                _Log("[SNBaka] daemon two-stage answer: TARGET '" + sTgt + "' resolved by CASE-FOLD -> " + akTarget.GetDisplayName() + " -- REV-178a Leg 2")
            EndIf
            r += 1
        EndWhile
    EndIf
    String sTgtRes = "OFF-ROSTER"
    If akTarget
        sTgtRes = akTarget.GetDisplayName()
    EndIf
    _Log("[SNBaka] daemon two-stage answer: TARGET '" + sTgt + "' -> " + sTgtRes + " (roster n=" + _iLaneRosterN + ") -- REV-174 D3 3.4")
    If !akTarget
        ; [REV-178a Leg 2] UNRESOLVABLE = skip-with-receipt (a paired action
        ; cannot fire targetless in these modes; the skip tally is a
        ; first-class runbook metric). NEVER a guess, never silent.
        _i178aTargetSkips += 1
        _Log("[SNBaka] unresolvable-target: '" + sTgt + "' (skip-tally=" + _i178aTargetSkips + ") -- skip, no dice, no gloss -- REV-178a Leg 2")
        _iLaneRosterN = 0
        Return
    EndIf
    _iLaneRosterN = 0
    ; [REV-178 L4] stickiness (§6.1.4): the resolved pair is next tick's
    ; sticky pair (recorded once the pair passes the fire-time gates).
    _NarrStickyRemember(akSubject, akTarget)
    ; ---- fire-time gate re-run (subject level: standard guard set)
    If PlayerRef.IsInCombat()
        _Log("[SNBaka] daemon suspend-player-combat: two-stage pick dropped at fire time (" + sMode + ") -- REV-174 D3")
        Return
    EndIf
    If akSubject.IsDead() || akSubject.IsInCombat() || akTarget.IsDead() || akTarget.IsInCombat()
        _Log("[SNBaka] daemon refuse: busy (combat/death at fire time, " + akSubject.GetDisplayName() + " -> " + akTarget.GetDisplayName() + ") -- REV-174 D3 3.4")
        Return
    EndIf
    If StorageUtil.GetIntValue(akSubject, "SNBaka.Locked", 0) == 1 || StorageUtil.GetIntValue(akTarget, "SNBaka.Locked", 0) == 1
        _Log("[SNBaka] daemon refuse: ongoing-action lock (locked at fire time, " + akSubject.GetDisplayName() + " -> " + akTarget.GetDisplayName() + ") -- REV-174 D3 3.4")
        Return
    EndIf
    If !_TargetSexAllowed(akTarget) || !_PlayerTargetAdmitted(akSubject, akTarget, "twostage." + sMode) || _ChildBoundaryRefused(akSubject, akTarget, "twostage." + sMode)
        _Log("[SNBaka] daemon refuse: gate refused at fire time (" + akSubject.GetDisplayName() + " -> " + akTarget.GetDisplayName() + ", " + sMode + ") -- REV-174 D3 3.4")
        Return
    EndIf
    ; ---- STAGE 2b: ACTION resolve -- exact allowlist (fire-time pool + downed)
    String sAction = _MolagParseLine(response, "ACTION:")
    Int iTierFire = _DaemonArousalTier(akSubject)
    String[] pool = _DaemonOptionsPool(sMode, akSubject, iTierFire)
    Bool bInPool = False
    Int a = 0
    While a < pool.Length && !bInPool
        If pool[a] == sAction
            bInPool = True
        EndIf
        a += 1
    EndWhile
    If !bInPool && _IsDownedAny(akTarget)
        String[] dpool = _DaemonDownedActionPool()
        Int d = 0
        While d < dpool.Length && !bInPool
            If dpool[d] == sAction
                bInPool = True
            EndIf
            d += 1
        EndWhile
    EndIf
    ; [REV-178a Leg 4] ACTION CANONICALIZATION (the 0/11 killer; user ruling
    ; 2026-11-06): exact allowlist first (unchanged above), then ONE
    ; case-folded pass, then a containment rung (the folded answer containing
    ; a folded pool entry of >= 6 chars). Every mapping sentinels
    ; ("ACTION '<answer>' -> <id>"); below both rungs = today's degrade
    ; (named drop). POSE/CLIP untouched -- exact picks still fire exact.
    If !bInPool && sAction != ""
        String sLowA = _AsciiILower(sAction)
        a = 0
        While a < pool.Length && !bInPool
            If _AsciiILower(pool[a]) == sLowA
                _Log("[SNBaka] ACTION '" + sAction + "' -> '" + pool[a] + "' (case-fold) -- REV-178a Leg 4")
                sAction = pool[a]
                bInPool = True
            EndIf
            a += 1
        EndWhile
        If !bInPool
            a = 0
            While a < pool.Length && !bInPool
                String sLowP = _AsciiILower(pool[a])
                If StringUtil.GetLength(sLowP) >= 6 && StringUtil.Find(sLowA, sLowP) >= 0
                    _Log("[SNBaka] ACTION '" + sAction + "' -> '" + pool[a] + "' (fuzzy containment) -- REV-178a Leg 4")
                    sAction = pool[a]
                    bInPool = True
                EndIf
                a += 1
            EndWhile
        EndIf
    EndIf
    ; [REV-178c-hotfix Leg 1, user ruling 2026-11-0X -- the Mephala/Molag
    ; 0-fire killer; S242 Leg 4 verdict] ONE-RUNG DEGRADE below both mapping
    ; rungs: an off-pool paraphrase that no mapping clears degrades to a
    ; POOL-LEGAL random draw (the GS dice-draw precedent, D-5/4.3 family),
    ; sentinel'd -- the fire happens, the LLM narrative intent survives as
    ; the REACT/CASE lines, and the paraphrase ledger stays countable.
    ; EMPTY answers (contract-legal MISS) keep today's named drop.
    If !bInPool && sAction != ""
        Int iDraw = Utility.RandomInt(0, pool.Length - 1)
        _Log("[SNBaka] ACTION '" + sAction + "' -> '" + pool[iDraw] + "' (one-rung degrade, pool draw " + (iDraw + 1) + "/" + pool.Length + ") -- REV-178c-hotfix Leg 1")
        sAction = pool[iDraw]
        bInPool = True
    EndIf
    If !bInPool || sAction == ""
        _Log("[SNBaka] daemon two-stage answer: off-pool action '" + sAction + "' (" + sMode + ", tier re-read=" + iTierFire + ") -- named drop -- REV-174 D3 3.4")
        Return
    EndIf
    ; ---- the fire: dispatch (the dispatch-side fan-out carries the REACT)
    String sReact = _MolagParseLine(response, "REACT:")
    _bLaneLLM = True
    _sLaneReact = sReact
    String sDesc = _DaemonComposeDesc(sMode, akSubject, akTarget, sAction, sCaseNarr) ; [REV-178c Leg 3] with-CASE desc (the reasoning line rides the cue)
    _sLaneDescPass = sDesc   ; composed ONCE, identical across lanes (4.5.5)
    _Log("[SNBaka] daemon two-stage FIRE: " + sAction + " (" + akSubject.GetDisplayName() + " -> " + akTarget.GetDisplayName() + ", " + sMode + ", REACT='" + sReact + "') -- REV-174 D3 3.4")
    _DaemonDispatchAction(akSubject, akTarget, sAction, sMode)
EndFunction

; [REV-174 D3 LEG 4 RETIREMENT 2026-10-30] _DaemonMolagPick + the
; _bMolagPending/_bMolagPendingBioLed/_akMolagInitiator/_akMolagTarget
; pair state REMOVED -- superseded by _DaemonTwoStageAsk/_bLanePending.
; Absence proof: rev174d3_leg4_absence.ps1.

; REV-167 (entry 44, §7.3) the consideration callback. Output contract: the
; action name ALONE (the §7.3 prompt). Armed -> answered -> dispatched (or
; refused with reason) chain sentinel'd end to end; every seed-time gate
; re-verified (the OnBakaMuseConsideration standard), plus the §15.5
; ongoing-action lock leg on BOTH actors (SNBaka.Locked -- the shipped busy
; flag, set on every action path, cleared on every end path).
; [REV-174 D1] line parser for the AGGRESSOR/ACTION contract lines.
String Function _MolagParseLine(String asResp, String asKey)
    Int k = StringUtil.Find(asResp, asKey)
    If k < 0
        Return ""
    EndIf
    String s = StringUtil.Substring(asResp, k + StringUtil.GetLength(asKey))
    Int e = StringUtil.Find(s, "\n")
    If e >= 0
        s = StringUtil.Substring(s, 0, e)
    EndIf
    Return _DaemonTrimSpaces(s)
EndFunction

; [REV-174 D3 LEG 4] _MolagBioNearestTarget REMOVED with the Bio Led family.

Function OnMolagConsideration(String response, Int success)
    ; [REV-174 D3 3.4] the unified two-stage answer router -- the two-stage
    ; ask shares this callback; one lineage, both modes.
    If _bLanePending
        _DaemonLaneAnswer(response, success)
        Return
    EndIf
    ; [REV-174 D3 LEG 4] the pre-picked-pair + Bio Led lineages are RETIRED
    ; (_DaemonMolagPick / _DaemonMolagBioLedAsk removed) -- no ask arms this
    ; callback outside _bLanePending; a stray answer is a NAMED DROP.
    _Log("[SNBaka] daemon MolagBal answer dropped: no pending lineage (stale ask) -- REV-174 D3 leg 4")
EndFunction

; [REV-174 D3 LEG 4 RETIREMENT 2026-10-30] _DaemonMuseAsk REMOVED (the
; pre-picked-pair Mephala ask) -- superseded by _DaemonTwoStageAsk (both
; Baka modes, one lineage). Absence proof: rev174d3_leg4_absence.ps1.

; [REV-174 D3 LEG 4 RETIREMENT 2026-10-30] _DaemonPackContext REMOVED --
; the pre-picked-pair context pack; the two-stage pack is
; _DaemonTwoStagePack (both modes). Only retiring callers remained.
; Absence proof: rev174d3_leg4_absence.ps1.
; REV-167e D.1b: hex -> DECIMAL string math for the 64-bit entity UUID
; (mirror of SkyrimNet_AnimationsGS._UuidDecimal). uuid_mappings.uuid is a
; 64-bit INTEGER and the render contract matches the decimal digits (JSON
; number); Papyrus Int is 32-bit, so pure string arithmetic. Returns "" on
; any non-hex input -- callers fall back to the 167d quoted-hex form.
String Function _UuidDecimal(String asHex)
    If asHex == ""
        Return ""
    EndIf
    Int n = StringUtil.GetLength(asHex)
    String sHex = ""
    Int i = 0
    Bool bLead = True
    While i < n
        String c = StringUtil.GetNthChar(asHex, i)
        If bLead && c == "0"
            ; skip leading zeros
        Else
            bLead = False
            sHex = sHex + c
        EndIf
        i += 1
    EndWhile
    If sHex == ""
        Return "0"
    EndIf
    String sDec = "0"
    i = 0
    n = StringUtil.GetLength(sHex)
    While i < n
        Int dv = _HexDigitVal(StringUtil.GetNthChar(sHex, i))
        If dv < 0
            Return ""
        EndIf
        sDec = _DecMulAdd(sDec, 16, dv)
        i += 1
    EndWhile
    Return sDec
EndFunction

Int Function _HexDigitVal(String asChar)
    Int k = StringUtil.Find("0123456789ABCDEF", asChar)
    If k >= 0
        Return k
    EndIf
    k = StringUtil.Find("0123456789abcdef", asChar)
    If k >= 0
        Return k
    EndIf
    Return -1
EndFunction

String Function _DecMulAdd(String asDec, Int aiMul, Int aiAdd)
    Int i = StringUtil.GetLength(asDec) - 1
    String sOut = ""
    Int iCarry = aiAdd
    While i >= 0
        Int d = _HexDigitVal(StringUtil.GetNthChar(asDec, i))
        Int v = d * aiMul + iCarry
        sOut = StringUtil.GetNthChar("0123456789", v % 10) + sOut
        iCarry = v / 10
        i -= 1
    EndWhile
    While iCarry > 0
        sOut = StringUtil.GetNthChar("0123456789", iCarry % 10) + sOut
        iCarry = iCarry / 10
    EndWhile
    Return sOut
EndFunction

; ---- REV-170 Leg 4: the Actor Context consumer rung ----
; DeDService presence cache (one SKSE.GetPluginVersion probe, the [REV-169]
; C5 posture: no new knob). The Actor Context natives are called ONLY when the
; DeDService plugin is loaded; absent -> every rung falls to the [REV-169]
; MISS tail verbatim (the ladder tail never changes).
Int _iDeDServiceCtx = -1
Bool Function _bDeDServiceCtx()
    If _iDeDServiceCtx < 0
        If SKSE.GetPluginVersion("DeDService") > 0
            _iDeDServiceCtx = 1
        Else
            _iDeDServiceCtx = 0
            _Log("[SNBaka] actor-context DeDService absent -> [REV-169] tails only -- REV-170")
        EndIf
    EndIf
    Return _iDeDServiceCtx == 1
EndFunction

; REV-170 Leg 4: the uuidForm fact is the FIRST rung of the UUID ladder.
; DeDService.GetActorContext(ak, "uuidForm") HIT returns
; {"value":"<dec>,0xHEX","source":"native:uuid",...}; the decimal prefix is
; the ready JSON literal (the same contract as _UuidDecimal: bare, unquoted,
; the DB 64-bit INTEGER form). MISS tail = the [REV-169] path VERBATIM
; (GetEntityUUID + _UuidDecimal + quoted-hex fallback); "" = no uuid at all.
; Sentinels fire on every HIT and every MISS-tail per actor -- the
; duplicate-resolve watch (leg 4b) is countable from the log alone.
String Function _UuidJsonLiteralCtx(Actor akActor)
    If akActor && _bDeDServiceCtx()
        String sCtx = DeDService.GetActorContext(akActor, "uuidForm")
        If sCtx != ""
            Int iV = StringUtil.Find(sCtx, "\"value\":\"")
            If iV >= 0
                Int iS = iV + 9
                Int iE = StringUtil.Find(sCtx, ",", iS)
                If iE < 0 || iE <= iS
                    iE = StringUtil.Find(sCtx, "\"", iS)
                EndIf
                If iE > iS
                    _Log("[SNBaka] actor-context uuidForm HIT (" + akActor.GetDisplayName() + ") -- REV-170")
                    Return StringUtil.Substring(sCtx, iS, iE - iS)
                EndIf
            EndIf
        EndIf
        _Log("[SNBaka] actor-context uuidForm MISS -> [REV-169] tail (" + akActor.GetDisplayName() + ") -- REV-170")
    EndIf
    String sUuid = SkyrimNetApi.GetEntityUUID(akActor)
    If sUuid == ""
        Return ""
    EndIf
    String sVal = _UuidDecimal(sUuid)
    If sVal == ""
        sVal = "\"" + sUuid + "\""
    EndIf
    Return sVal
EndFunction

; REV-145 3.5: the SendCustomPromptToLLM callback (the OnMuseConsideration
; template; guards RE-CHECKED at seed time -- the moment between ask and answer
; can change everything; a failed guard is a dropped pick, never a fire).
; Output contract: "ACTION: <name> | THOUGHT: <one-sentence grounded thought>",
; "REFUSE: <reason>", or "MISS".
Function OnBakaMuseConsideration(String response, Int success)
    ; [REV-174 D3 3.4] the unified two-stage answer router (see OnMolagConsideration)
    If _bLanePending
        _DaemonLaneAnswer(response, success)
        Return
    EndIf
    ; [REV-174 D3 LEG 4] the pre-picked-pair lineage (_DaemonMuseAsk) is
    ; RETIRED -- no ask arms this callback outside _bLanePending; a stray
    ; answer (stale dispatch across a save/reload) is a NAMED DROP.
    _Log("[SNBaka] daemon Mephala answer dropped: no pending lineage (stale ask) -- REV-174 D3 leg 4")
EndFunction

; Leading/trailing space trim (the REV-21 trailing-space lesson; Papyrus has no Trim()).
String Function _DaemonTrimSpaces(String s)
    While StringUtil.GetLength(s) > 0 && StringUtil.GetNthChar(s, 0) == " "
        s = StringUtil.Substring(s, 1, StringUtil.GetLength(s) - 1)
    EndWhile
    While StringUtil.GetLength(s) > 0 && StringUtil.GetNthChar(s, StringUtil.GetLength(s) - 1) == " "
        s = StringUtil.Substring(s, 0, StringUtil.GetLength(s) - 1)
    EndWhile
    Return s
EndFunction

; [REV-174 D3 LEG 4 RETIREMENT 2026-10-30] _DaemonModeNarration REMOVED --
; superseded by the four-lane fan-out (REV-174 D3 4.1/4.5; the narr-lane
; RegisterEvent descs are the composed sentence, yamls sdb_*_mode_narr*).
; The bMephalaModeNarration / bMolagBalModeNarration properties and their
; MCM toggles retired with it (the lane masters + per-lane toggles are the
; live surface). Absence proof: rev174d3_leg4_absence.ps1.

; REV-145 3.2/3.4: THE DISPATCH. Idle-interrupt exit first (class-aware exit ->
; recheck -> the action's own hold machinery, Baka _HoldActorAI order per
; SS161 R.2; the REV-136 2.2 hold acquired at exit-issue), then IsEligible
; recheck, then the per-actor ACTION-START stamp (137f anchor), then the
; executor. Struggle-chain: the ambient seeds the INTENTION (GenerateNPCThought
; names the intent), the actor initiates via Struggle_Execute, the follow-up
; rides the outcome (the existing _DefeatGroundWindow / baka_escalate funnel).
; Drunk/tavern variant: a struggle-class pick becomes DrunkExploit when in a
; tavern-class location OR the target is drunk (planner verbatim).
Function _DaemonDispatchAction(Actor akInitiator, Actor akTarget, String sAction, String asMode)
    If !akInitiator || !akTarget
        Return
    EndIf
    ; [REV-174 D3 4.5] snapshot + CLEAR the lane pass-through state up front:
    ; if any refusal below aborts the fire, the LLM REACT/desc never leaks
    ; into the next (random-leg) fire.
    String sReactPass = _sLaneReact
    Bool bLLMPass = _bLaneLLM
    String sDescPass = _sLaneDescPass
    _sLaneReact = ""
    _bLaneLLM = False
    _sLaneDescPass = ""
    ; [REV-174f Leg 4.2 -- FIRE-PATH GATING] mark this fire DAEMON-side for the
    ; duration: every executor hooked below no-ops its NEUTRAL fan
    ; (_ActionLaneFire) so a daemon/mode fire never double-fans (mode-branded
    ; lanes are the ONLY fan on daemon fires -- receipt of record). Cleared at
    ; every exit of this function.
    StorageUtil.SetIntValue(None, "SNBaka.DaemonFire", 1)
    ; idle-interrupt: seated/marker-held initiators exit first (REV-135/136/137
    ; service via the GS module-neutral globals; the GS presence probe gates).
    Bool bGSPresent = _GSPresent()
    If bGSPresent
        Int iIdle = DeD_Idle.IdleClass(akInitiator)   ; S457 L7
        If iIdle == 1 || iIdle == 2
            _Log("[SNBaka] daemon idle-svc exit: " + akInitiator.GetDisplayName() + " class=" + iIdle + " (interrupt-then-fire, ruling (d)) -- REV-145")
            If !DeD_Idle.ExitIdle(akInitiator, iIdle)
                _Log("[SNBaka] daemon refuse: busy (idle exit FAILED, " + akInitiator.GetDisplayName() + " class=" + iIdle + ") -- REV-145")
                StorageUtil.UnsetIntValue(None, "SNBaka.DaemonFire")
                Return
            EndIf
        EndIf
    EndIf
    ; the eligibility recheck (rev-20 revalidation precedent): everything can
    ; have changed between selection and fire
    If !IsEligible(akInitiator, akTarget, False, sAction)   ; S467 the action, for the Ask box
        _Log("[SNBaka] daemon refuse: anim-reject (IsEligible failed at fire, " + akInitiator.GetDisplayName() + " -> " + akTarget.GetDisplayName() + ", action " + sAction + ") -- REV-145")
        StorageUtil.UnsetIntValue(None, "SNBaka.DaemonFire")
        Return
    EndIf
    ; 137f TIMER ANCHOR: the per-actor action clock starts when the ACTION fires
    StorageUtil.SetFloatValue(akInitiator, "SNBaka.DaemonLast", Utility.GetCurrentGameTime())
    ; [REV-174 D3 4.1/4.5] the REV-159 _DaemonModeNarration trigger is
    ; SUPERSEDED by the four-lane fan-out (the narr-lane RegisterEvent DESCs
    ; are the composed sentence; the intro drafts live yaml-side). The call is
    ; retired HERE (dead-code sweep at leg 4). Random legs fan out all-enabled
    ; (no LLM in the loop); the two-stage pass passes its REACT through
    ; _sLaneReact/_bLaneLLM/_sLaneDescPass (single-in-flight, same-tick).
    String sDescF = sDescPass
    If sDescF == ""
        sDescF = _DaemonComposeDesc(asMode, akInitiator, akTarget, sAction)
    EndIf
    _DaemonLaneFire(asMode, akInitiator, akTarget, sDescF, sReactPass, !bLLMPass)
    ; struggle-chain: seed the INTENTION, fire the struggle (or its drunk
    ; variant), the follow-up rides the outcome
    If _DaemonIsStruggleChain(sAction)
        Bool bDrunkVariant = _DaemonIsTavernClass() || _DaemonIsDrunkTarget(akTarget)
        If bDrunkVariant
            _Log("[SNBaka] daemon fire: " + sAction + " -> drunk variant (DrunkExploit; tavern=" + _DaemonIsTavernClass() + " drunk=" + _DaemonIsDrunkTarget(akTarget) + ") -- " + akInitiator.GetDisplayName() + " -> " + akTarget.GetDisplayName() + " -- REV-145")
            DrunkExploit_Execute(akInitiator, akTarget)
        Else
            _Log("[SNBaka] daemon fire: " + sAction + " -> struggle-chain (intention seeded, actor initiates, follow-up rides the outcome) -- " + akInitiator.GetDisplayName() + " -> " + akTarget.GetDisplayName() + " -- REV-145")
            Struggle_Execute(akInitiator, akTarget)
        EndIf
        StorageUtil.UnsetIntValue(None, "SNBaka.DaemonFire")
        Return
    EndIf
    _Log("[SNBaka] daemon fire: " + sAction + " (" + asMode + ") -- " + akInitiator.GetDisplayName() + " -> " + akTarget.GetDisplayName() + " -- REV-145")
    If sAction == "Flirt"
        Flirt_Execute(akInitiator, akTarget)
    ElseIf sAction == "FlirtFace"
        FlirtFace_Execute(akInitiator, akTarget)
    ElseIf sAction == "FlirtBreast"
        FlirtBreast_Execute(akInitiator, akTarget)
    ElseIf sAction == "FlirtPussy"
        FlirtPussy_Execute(akInitiator, akTarget)
    ElseIf sAction == "BackHug"
        BackHug_Execute(akInitiator, akTarget)
    ElseIf sAction == "FrontHug"
        FrontHug_Execute(akInitiator, akTarget)
    ElseIf sAction == "KissLove"
        KissLove_Execute(akInitiator, akTarget)
    ElseIf sAction == "ArmHold"
        ArmHold_Execute(akInitiator, akTarget)
    ElseIf sAction == "ShowingOffBody"
        ShowingOffBody_Execute(akInitiator, akTarget)
    ElseIf sAction == "TouchBreasts"
        TouchBreasts_Execute(akInitiator, akTarget)
    ElseIf sAction == "SuckBreasts"
        SuckBreasts_Execute(akInitiator, akTarget)
    ElseIf sAction == "ExaminePrivates"
        ExaminePrivates_Execute(akInitiator, akTarget)
    ElseIf sAction == "PlayPrivates"
        PlayPrivates_Execute(akInitiator, akTarget)
    ElseIf sAction == "FondlePussy"
        FondlePussy_Execute(akInitiator, akTarget)
    ElseIf sAction == "Spanking"
        Spanking_Execute(akInitiator, akTarget)
    ElseIf sAction == "DrunkExploit"
        DrunkExploit_Execute(akInitiator, akTarget)
    ElseIf sAction == "DrugFood"
        DrugFood_Execute(akInitiator, akTarget)
    ElseIf sAction == "OralOnTarget"
        OralOnTarget_Execute(akInitiator, akTarget)
    ElseIf sAction == "Investigate"
        Investigate_Execute(akInitiator, akTarget)
    ElseIf sAction == "CapturedInspect"
        CapturedInspect_Execute(akInitiator, akTarget)
    ElseIf sAction == "Strip"
        _Strip_Execute(akInitiator, akTarget)
    ElseIf sAction == "ForcedTattoo"
        ; REV-150 4.3: forced-tattoo joins the daemon dispatch (downed-family
        ; subset). The AI-AGGRESSOR lane is gated by the Execute-gate 3-level
        ; consent class (SNBaka.ForcedTattooGateLevel, default 0 = Unlimited;
        ; the player's own downed-menu tile choice 12 is NEVER gated - the
        ; Execute pattern). The "ask" tier of the class is refuse/deferred this
        ; session: the popup needs a DLL confirm-mode surface (JS/CSS-only stop
        ; condition) - surfaced gap, queued to a DLL session.
        If !_ForcedTattooGateCheck(akInitiator, akTarget)
            StorageUtil.UnsetIntValue(None, "SNBaka.DaemonFire")
            Return
        EndIf
        _Log("[SNBaka] daemon fire: ForcedTattoo (downed-family subset) -- " + akInitiator.GetDisplayName() + " -> " + akTarget.GetDisplayName() + " -- REV-150")
        _ForcedTattoo_Execute(akInitiator, akTarget)
    ElseIf sAction == "ApplyTattoo"
        ; REV-146a Task 8: tattoo executor class joins the daemon dispatch
        ; (downed-family subset; the executor is presence-gated on SlaveTats).
        _Log("[SNBaka] daemon fire: ApplyTattoo (downed-family subset) -- " + akInitiator.GetDisplayName() + " -> " + akTarget.GetDisplayName() + " -- REV-146a")
        _STRequest("apply_tattoo", akInitiator, akTarget, "daemon")   ; S457: the executor is the SlaveTats host's
    ElseIf sAction == "Struggle"
        If _DaemonIsTavernClass() || _DaemonIsDrunkTarget(akTarget)
            _Log("[SNBaka] daemon fire: Struggle -> drunk variant (DrunkExploit; tavern/drunk) -- " + akInitiator.GetDisplayName() + " -> " + akTarget.GetDisplayName() + " -- REV-145")
            DrunkExploit_Execute(akInitiator, akTarget)
        Else
            Struggle_Execute(akInitiator, akTarget)
        EndIf
    Else
        _Log("[SNBaka] daemon refuse: anim-reject (unknown action '" + sAction + "') -- REV-145")
    EndIf
    StorageUtil.UnsetIntValue(None, "SNBaka.DaemonFire")
EndFunction

; Same technique AcheronIntegration already uses to tell creatures (Draugr, Falmer, Giant, wolves,
; trolls, etc.) apart from humanoid actors: the ActorTypeNPC keyword is on every human/humanoid race,
; not on creature races. Cached like _OStimSceneFaction below — resolved once, reused after. If the
; keyword somehow fails to resolve, fail OPEN (treat as humanoid) so a lookup hiccup can't silently
; disable every human action instead of just skipping the (rarer) creature-exclusion check.
Keyword _kwActorTypeNPC
Bool Function _IsCreatureActor(Actor ak)
    If !ak
        Return False
    EndIf
    ; Race-name match first — Falmer and Draugr are creature-behaving races that Bethesda still tags
    ; with ActorTypeNPC (the same keyword every human uses), so the keyword check below alone
    ; misclassifies them as humanoid. That let them slip through IsEligible into human-only actions
    ; (Struggle, ChokeHug, Escalate, HelpUp, Capture — anything gated by IsEligible or this function
    ; directly) using human Babo animations their skeleton can't actually play. Any actor _CreatureAnimKey
    ; recognizes is unambiguously a creature for our purposes, whatever keyword it happens to carry.
    ; S458 creature: the skeleton decides where it is certain (DeD Defeat's rule): the human / beast skeleton is a person (Miraak,
    ; Magink's humanoid Draugr), the giant skeleton a creature (Inigo's IniGiantRace)
    Int sk = DeDService.SkeletonClass(ak)
    If sk >= 0
        Return sk == 0
    EndIf
    If _CreatureAnimKey(ak) != ""
        Return True
    EndIf
    If !_kwActorTypeNPC
        _kwActorTypeNPC = Game.GetFormFromFile(0x00013794, "Skyrim.esm") as Keyword
    EndIf
    If !_kwActorTypeNPC
        Return False
    EndIf
    Return !ak.HasKeyword(_kwActorTypeNPC)
EndFunction

; OStim "in a scene" faction = OStimActorCountFaction (OStim.esp 0xECA), resolved at runtime so OStim
; stays optional (no master).  This is membership in an active OStim thread — NOT OStimExcitementFaction
; (that's arousal, lingers outside scenes, and was never assigned since OStim isn't a master).
Faction _ostimFac
Faction _slAnimFac   ; S378 (menu speed): the SexLab bridge's animating faction, resolved once (was 4 engine calls per check)
; S381 AE10 (a tester's log: 456 "File OStim.esp does not exist" errors in one session - one per check on a list
; without OStim): looked up once per load, and only when the plugin is installed. _RegisterModEvents clears the flags.
Bool _ostimTried
Bool _tearsTried
Faction Function _OStimSceneFaction()
    If !_ostimFac && !_ostimTried
        _ostimTried = True
        If Game.IsPluginInstalled("OStim.esp")
            _ostimFac = Game.GetFormFromFile(0x000ECA, "OStim.esp") as Faction
        EndIf
        Debug.Trace("[SNBaka] OStim scene faction looked up once: " + _ostimFac + " -- S381 AE10")
    EndIf
    Return _ostimFac
EndFunction

Bool Function IsInSexAnimation(Actor akActor)
    If SexLabAnimatingFaction && akActor.GetFactionRank(SexLabAnimatingFaction) >= 0
        Return True
    EndIf
    Faction osFac = _OStimSceneFaction()
    If osFac && akActor.GetFactionRank(osFac) >= 0
        Return True
    EndIf
    ; Fallback: neither faction assigned in CK — get SexLab's animating faction via the bridge.
    ; S378 (menu speed): resolved once and kept (SexLab's faction is a fixed form); skipped when it is the
    ; property's faction, already read above. Absent SexLab: looked up again each time, as before.
    If !_slAnimFac
        _slAnimFac = SkyrimNet_BakaSL.AnimFaction()
    EndIf
    If _slAnimFac && _slAnimFac != SexLabAnimatingFaction && akActor.GetFactionRank(_slAnimFac) >= 0
        Return True
    EndIf
    Return False
EndFunction

; ============================================================
; Pending-scene latch (rev-22) — closes the check-to-act race between the
; escalation decision and SexLab's thread reaching AnimationStart (~16s window
; observed 09-17: run 3's Struggle passed IsEligible while run 2's PrismaUI
; wizard was pending; IsInSexAnimation reads False until the thread adds both
; actors to the SexLab faction). The latch marks the pair busy from
; wizard-open/scene-start until _EscalationCleanup confirms the scene has
; ended. All escalation exits (cancel, automatic, wizard paths, hard-cap
; fallthrough, invalid-actor abort) run through _EscalationCleanup, so the
; release cannot be stranded.
; ============================================================
Function _SetSceneLatch(Actor akA1, Actor akA2)
    StorageUtil.SetIntValue(akA1, "SNBaka.PendingScene", 1)
    StorageUtil.SetIntValue(akA2, "SNBaka.PendingScene", 1)
    ; REV-24 1a: registry for the startup sweep — the latch ints persist in the cosave but
    ; the escalation VM thread that owns them does NOT survive a save-load (proven 09-17:
    ; a quit during the pinned 15-min poll left SNBaka.PendingScene stranded on both actors
    ; with no code path left to clear it). Every set is registered here so _SweepStaleSceneLatches
    ; can enumerate and clear stale residue at boot/load. FormList on Self (the quest) persists too.
    StorageUtil.FormListAdd(Self, "SNBaka.LatchReg", akA1, False)
    StorageUtil.FormListAdd(Self, "SNBaka.LatchReg", akA2, False)
    _Log("[SNBaka] scene latch: SET — " + akA1.GetDisplayName() + " <-> " + akA2.GetDisplayName() + " (escalation pending; closes the IsInSexAnimation gap until the thread spins up)")
EndFunction

Function _ClearSceneLatch(Actor akA1, Actor akA2)
    If akA1
        StorageUtil.UnsetIntValue(akA1, "SNBaka.PendingScene")
        StorageUtil.FormListRemove(Self, "SNBaka.LatchReg", akA1)
    EndIf
    If akA2
        StorageUtil.UnsetIntValue(akA2, "SNBaka.PendingScene")
        StorageUtil.FormListRemove(Self, "SNBaka.LatchReg", akA2)
    EndIf
    _Log("[SNBaka] scene latch: RELEASED — " + akA1.GetDisplayName() + " <-> " + akA2.GetDisplayName())
EndFunction

; REV-24 Task 1a (user-approved rev-24 scope): startup sweep of stale scene latches.
; Runs from Setup() — the proven load path for this quest (MCM OnGameReload calls it on
; every single load; OnInit covers the cold boot). At that moment ANY surviving
; SNBaka.PendingScene is definitionally stale: the escalation VM thread that would have
; released it does not survive a save-load (the 09-17 stranding mechanism). Follows the
; clamp-pattern lineage (stamp clamps, session-scope reset): a persisted residue read at
; session scope is cleared with an unconditional SENTINEL, never a silent mutation.
; One deliberate exception: an actor who is LIVE in a sex animation right now is skipped —
; that is a save loaded mid-scene (the thread is gone but the scene is real); the race the
; latch guards still applies until the scene ends, and clearing it would reopen the
; check-to-act window mid-scene. Rare, and self-resolving at the scene's end (the actors
; leave the animating faction and any later load sweeps it).
Function _SweepStaleSceneLatches()
    Int i = StorageUtil.FormListCount(Self, "SNBaka.LatchReg") - 1
    While i >= 0
        Actor ak = StorageUtil.FormListGet(Self, "SNBaka.LatchReg", i) as Actor
        If ak && StorageUtil.GetIntValue(ak, "SNBaka.PendingScene", 0) == 1
            If IsInSexAnimation(ak)
                _Log("[SNBaka] scene latch sweep: KEEP — " + ak.GetDisplayName() + " is live in a sex animation (save loaded mid-scene); latch stays until the scene ends")
            Else
                StorageUtil.UnsetIntValue(ak, "SNBaka.PendingScene")
                _Log("[SNBaka] scene latch sweep: CLEARED stale latch on " + ak.GetDisplayName() + " (escalation thread did not survive the load — residue from a prior session)")
            EndIf
        EndIf
        StorageUtil.FormListRemoveAt(Self, "SNBaka.LatchReg", i)
        i -= 1
    EndWhile
    ; REV-25 Task 1b gap fix (found in the 09-18 log read): the registry only contains latches
    ; SET after rev-24 — a stranded latch from a PRE-rev-24 save (the 09-17 quit-during-pinned-
    ; wait pair) has no registry entry, so the pass above is structurally blind to it (Papyrus
    ; cannot enumerate StorageUtil key owners). Legacy pass: scan loaded actors directly —
    ; the same PO3 scan the GS daemon uses. Same KEEP rule (a live scene is real). Limitation
    ; (accepted): only LOADED actors are reachable at sweep time; an unloaded stranded pair
    ; sweeps on a later load once its cell loads. The 09-18 session printed zero sweep lines
    ; while a pre-registry latch plausibly sat in the save lineage — this pass closes that.
    Actor[] akAll = PO3_SKSEFunctions.GetActorsByProcessingLevel(0)
    Int j = 0
    While j < akAll.Length
        Actor la = akAll[j]
        If la && la != PlayerRef && StorageUtil.GetIntValue(la, "SNBaka.PendingScene", 0) == 1
            If IsInSexAnimation(la)
                _Log("[SNBaka] scene latch sweep: KEEP — " + la.GetDisplayName() + " is live in a sex animation (save loaded mid-scene); latch stays until the scene ends")
            Else
                StorageUtil.UnsetIntValue(la, "SNBaka.PendingScene")
                _Log("[SNBaka] scene latch sweep: CLEARED legacy latch on " + la.GetDisplayName() + " (pre-rev-24 stranding — no registry entry; swept by full scan)")
            EndIf
        EndIf
        j += 1
    EndWhile
EndFunction

Bool Function _IsScenePending(Actor akActor)
    Return akActor && StorageUtil.GetIntValue(akActor, "SNBaka.PendingScene", 0) == 1
EndFunction

; ============================================================
; Actor locking — prevents double-triggering on busy actors
; ============================================================
Bool Function IsActorLocked(Actor akActor)
    Return StorageUtil.GetIntValue(akActor, "SNBaka.Locked", 0) == 1
EndFunction

; True if akA1/akA2 are the exact aggressor+victim pair of a currently-open Baka ground window — i.e.
; the SAME aggressor who owns this victim's window trying a follow-up action (PinHelpless, GropeHelpless,
; etc.) on them. The victim is deliberately kept locked for the whole window (see _UnlockAttackerOnly's
; own comment: "the victim remains locked during the ground window") to stop unrelated third parties
; grabbing them mid-window — but that same lock was silently blocking the window's OWN aggressor from
; ever using those actions on their own victim, since LockBoth refused unconditionally. This carve-out
; only ever matches the specific pair that opened the window, so a third party still gets refused.
Bool Function _IsGroundWindowOwner(Actor akA1, Actor akA2)
    If (StorageUtil.GetFormValue(akA2, "SNBaka.GroundWindowAggressor") as Actor) == akA1
        Return True
    EndIf
    If (StorageUtil.GetFormValue(akA1, "SNBaka.GroundWindowAggressor") as Actor) == akA2
        Return True
    EndIf
    Return False
EndFunction

; S472: the player acting on a TIED victim whose only lock is another aggressor's ground window: that aggressor is
; between actions (not locked) and no scene runs on the victim. The window's lock keeps third parties off a beaten
; victim; a prisoner the player holds bound is the player's to use (user: "make all downed actions available after
; tie-up when the player does it").
Bool Function _PlayerTiedCarveOut(Actor akA1, Actor akA2)
    If akA1 != PlayerRef || !akA2 || IsActorLocked(akA1) || StorageUtil.GetIntValue(akA2, "SNBaka.Tied", 0) != 1 || IsInSexAnimation(akA2)
        Return False
    EndIf
    Actor owner = StorageUtil.GetFormValue(akA2, "SNBaka.GroundWindowAggressor") as Actor
    Return owner && owner != akA1 && !IsActorLocked(owner)
EndFunction

Bool Function LockBoth(Actor akA1, Actor akA2)
    Bool alreadyLocked = IsActorLocked(akA1) || IsActorLocked(akA2)
    Bool windowOwner    = alreadyLocked && _IsGroundWindowOwner(akA1, akA2)
    If alreadyLocked && !windowOwner && _PlayerTiedCarveOut(akA1, akA2)
        windowOwner = True
        Debug.Trace("[SNBaka] LockBoth: the player acts on the tied " + akA2.GetDisplayName() + " (another's ground window, idle) -- S472")
    EndIf
    If alreadyLocked && !windowOwner
        _Log("[SNBaka] LockBoth: refused — " + akA1 + "/" + akA2 + " already locked (A1=" + IsActorLocked(akA1) + " A2=" + IsActorLocked(akA2) + "), not the ground-window owner pair")
        If DeDService.DirectorDirected(akA1)   ; S468
            Debug.Notification("Director: " + akA1.GetDisplayName() + " can't do that: someone is busy with another Baka action.")
            _Log("[SNBaka] LockBoth: directed action REFUSED: busy -- S468")
        EndIf
        Return False
    EndIf
    If windowOwner
        _Log("[SNBaka] LockBoth: ground-window-owner carve-out used for " + akA1 + " -> " + akA2)
    EndIf
    StorageUtil.SetIntValue(akA1, "SNBaka.Locked", 1)
    StorageUtil.SetIntValue(akA2, "SNBaka.Locked", 1)
    _bQTEDefeated      = False
    _bAELVictimEscaped = False
    ; Locking onto a DOWNED actor = an interaction with them. Reset _bResetDownWindow so Baka's own
    ; ground window (when it's the one holding them) keeps them down while the aggressor keeps engaging.
    ; Acheron's hold is unaffected by this — it tracks presence independently (_AnyLiveActorNear), not
    ; a Baka interaction timestamp.
    _MarkDownInteractionIfDowned(akA1)
    _MarkDownInteractionIfDowned(akA2)
    ; If we're locking mid-fight (a defeat/escalation while combat is still live), drop the participants
    ; out of combat NOW so the held anim can play — otherwise _ShouldAbort sees the attacker already
    ; IsInCombat and breaks the scene on the very first poll. We use ONLY the Calm spell here (it self-
    ; expires and breaks the instant the actor is actually hit), so there's no permanent aggression flag
    ; to leak and no restore to manage: after this, _ShouldAbort trips only on a genuine hit. Gated on
    ; IsInCombat so every out-of-combat interaction behaves exactly as before.
    If akA1.IsInCombat() || (akA2 && akA2.IsInCombat())
        _CalmForAnim(akA1, akA2)
    EndIf
    Return True
EndFunction

; Calm-spell-only combat drop for an in-combat defeat anim (see LockBoth). No-op without the spell or
; out of combat. Skips the player (controlled by DisablePlayerControls, not calm).
Function _CalmForAnim(Actor akA1, Actor akA2)
    If !SNBakaCalm
        Return
    EndIf
    If akA1 && akA1 != PlayerRef && akA1.IsInCombat()
        akA1.StopCombat()
        SNBakaCalm.Cast(akA1, akA1)
    EndIf
    If akA2 && akA2 != PlayerRef && akA2.IsInCombat()
        akA2.StopCombat()
        SNBakaCalm.Cast(akA2, akA2)
    EndIf
    ; Let StopCombat + Calm settle so the first _ShouldAbort poll doesn't catch a stale combat flag.
    Utility.Wait(0.3)
EndFunction

Function _MarkDownInteractionIfDowned(Actor ak)
    If ak && _IsDownedAny(ak)
        _bResetDownWindow = True
        _Log("[SNBaka] _MarkDownInteractionIfDowned: " + ak + " is downed — _bResetDownWindow=True")
    EndIf
EndFunction

Function UnlockBoth(Actor akA1, Actor akA2)
    StorageUtil.SetIntValue(akA1, "SNBaka.Locked",        0)
    StorageUtil.SetIntValue(akA2, "SNBaka.Locked",        0)
    StorageUtil.SetIntValue(akA1, "SNBaka.StopRequested", 0)
    StorageUtil.SetIntValue(akA2, "SNBaka.StopRequested", 0)
    If akA1 == PlayerRef || akA2 == PlayerRef
        Game.EnablePlayerControls()
    EndIf
    _StartCooldown(akA1)
    ; After an INTERMEDIATE action (grope/choke/pin/fondle/kiss) the victim is still downed — re-prompt
    ; the aggressor with the escalate-or-back-down decision, mirroring Baka's own post-takedown window.
    ; RESOLVING actions (Escalate/Capture/HelpUp/Release/SellToSlavery) clear the down state before they
    ; unlock, so this gate (victim still downed) skips them automatically and won't loop a resolution.
    _CueDecisionIfDowned(akA1, akA2)
EndFunction

; Fire the "escalate / help / release" decision cue when, after an action, the VICTIM is still downed —
; i.e. the aggressor did something that didn't resolve the encounter. Debounced so it can't double-fire
; with _RecoveryPeriod, and it pushes the down window so the victim stays put for the decision. Fires
; regardless of who owns the hold (Baka window or Acheron): this is the IMMEDIATE per-action nudge,
; separate from Acheron's slower ~20s ambient "still down" reminder — the two serve different moments
; (right after an action vs. nothing has happened in a while) and both are wanted.
; abResetWindow: True (default) for a REAL interaction (via UnlockBoth) — the aggressor just acted on
; the victim, so keep them down for the decision. False for a PASSIVE periodic reminder (the
; _DefeatGroundWindow "don't go silent" re-cue) — nobody actually did anything, so this must NOT reset
; the recovery clock, or "nobody's around -> recover after fEscalationWindow" could never fire; only
; the 240s hard cap would ever save a truly abandoned victim. Found this the hard way: the periodic
; re-cue was unconditionally resetting the window every ~15s regardless of presence.
Function _CueDecisionIfDowned(Actor akInitiator, Actor akVictim, Bool abResetWindow = True)
    If !akVictim || !akInitiator || akVictim == akInitiator
        Return
    EndIf
    If !_IsDownedAny(akVictim)
        Return
    EndIf
    Float now = Utility.GetCurrentRealTime()
    If now - _fLastOpportunityRT < 5.0
        _Log("[SNBaka] _CueDecisionIfDowned: skipped — debounced (" + (now - _fLastOpportunityRT) + "s since last, need 5.0s), abResetWindow=" + abResetWindow + " still applied" )
        If abResetWindow
            _bResetDownWindow = True   ; the window-keep-alive effect still applies even when the cue itself is debounced
        EndIf
        Return
    EndIf
    _fLastOpportunityRT = now
    If abResetWindow
        _bResetDownWindow = True   ; keep them down for the decision — Baka's own ground window keys off this
    EndIf
    _Log("[SNBaka] _CueDecisionIfDowned: firing baka_opportunity for " + akInitiator + " -> " + akVictim + " (abResetWindow=" + abResetWindow + ")")
    ; REV-146a Task 11 (finding 16283: the opportunity rendered in the
    ; PLAYER'S conversation; user ruling: the player is NEVER the opportunity
    ; audience -- their manual path is the lesser power). The originator arg
    ; routes through _OpportunityAudience (below): an NPC initiator binds as
    ; before; a PLAYER initiator re-binds to the nearest eligible adult NPC
    ; witness (or the event is refused sentinel'd when none is around --
    ; "take advantage of it" is what the lesser power is for).
    ; Bare fact only (no action list) — this "content" arg is SkyrimNet's own narrator/history line,
    ; separate from whatever the baka_opportunity.yaml trigger renders for the same eventType. The YAML's
    ; content already names Escalate/HelpUp/Release plus the talk/demand framing; repeating it here just
    ; produced two different-looking lines for the same moment (confirmed via a screenshot of doubled text).
    Actor akAudience = _OpportunityAudience(akInitiator, akVictim)
    If akAudience
        SkyrimNetApi.RegisterEvent("baka_opportunity", \
            akVictim.GetDisplayName() + " is still down in front of " + akInitiator.GetDisplayName() + ".", \
            akAudience, akVictim)
    EndIf
EndFunction

; REV-146a Task 11 - the baka_opportunity audience router. D8 conversation-
; binding anatomy of record: the RegisterEvent actor args bind WHICH
; conversations the event renders in, and the trigger yaml's audience field
; (baka_opportunity.yaml: "nearby_npcs") filters WHO responds. Finding 16283's
; render reached the player's conversation because the PLAYER was one of the
; bound args (initiator); the fix binds an NPC conversation instead when the
; initiator is the player. Children are never picked as the witness (Task 2).
Actor Function _OpportunityAudience(Actor akInitiator, Actor akVictim)
    If akInitiator && akInitiator != PlayerRef
        Return akInitiator
    EndIf
    Actor akWitness = None
    Float bestDist = 600.0   ; conversation range (the ~600 = same large-hall class)
    Actor[] akAll = PO3_SKSEFunctions.GetActorsByProcessingLevel(0)
    Int i = 0
    While i < akAll.Length
        Actor ak = akAll[i]
        If ak && ak != PlayerRef && ak != akVictim && !ak.IsDead() && !ak.IsInCombat() \
           && !ak.IsChild() && !IsActorLocked(ak) && !IsInSexAnimation(ak)
            Float d = ak.GetDistance(akVictim)
            If d < bestDist
                akWitness = ak
                bestDist = d
            EndIf
        EndIf
        i += 1
    EndWhile
    If akWitness
        _Log("[SNBaka] opportunity audience routed: player-initiator re-bound to NPC witness " + akWitness.GetDisplayName() + " (player never the opportunity audience) -- REV-146a")
        Return akWitness
    EndIf
    _Log("[SNBaka] opportunity audience REFUSE [no-witness]: player-initiator with no eligible NPC nearby - event suppressed (the lesser power is the player's path) -- REV-146a")
    Return None
EndFunction

Function _StartCooldown(Actor akInitiator = None)
    If akInitiator && akInitiator == PlayerRef
        _bCooldownActive = True
        _fCooldownExpiresAtRT = Utility.GetCurrentRealTime() + fPlayerCooldown
        _ArmRealtimeTimer()
    ElseIf akInitiator
        Float now = Utility.GetCurrentGameTime()
        StorageUtil.SetFloatValue(akInitiator, "SNBaka.LastActionTime", now)
        _fLastNPCActionTime = now
    EndIf
EndFunction

; REV-63: the quest's single real-time update slot is now SHARED between the
; player action-cooldown and the FHU inflation level poll. RegisterForSingleUpdate
; REPLACES a pending timer, so two independent chains on one script would silently
; starve each other (the poll re-arming every 10s would eat a pending cooldown and
; vice versa — a regression risk on the guarded struggle pipeline). Instead both
; call sites go through this multiplexer: it fires OnUpdate soon enough for the
; EARLIEST pending consumer, and OnUpdate re-arms only while something is pending.
; Cooldown logic itself is unchanged (same expiry duration, same _bCooldownActive
; handling); only the timer mechanics differ.
; REV-133c Task 1.2 (ruled, rider 2.5b): the aftermath hold chain is RETIRED
; whole (decl/mux leg/fire leg/_ArmCumAftermathHold + the OnSLAnimationEnd
; listener + the RegisterForModEvent arm + sdb_cum_aftermath.yaml). The
; two-moment structure of record STANDS: application cue at climax + ambient
; at +60s; nothing else fires.
Float _fCooldownExpiresAtRT = 0.0   ; 0 = no cooldown pending
Float _fBakaDaemonNextRT   = 0.0   ; REV-145: 0 = daemon tick not armed (both ambient modes off)
Float _fStripHoldNextRT    = 0.0   ; REV-146a Task 9: strip re-equip block watch (0.5s cadence since REV-162, ruling 4.1-b)

; REV-159 F-3 (S181 finding): cached presence probes for the GS + Acheron esps.
; The uncached GetFormFromFile sites logged a hard Papyrus error once per
; arm-pass/dispatch/delegate on the absent esp (log noise only; the
; cached-absence pattern applied uniformly). esp load state cannot change
; within a session, so first read wins and is cached in both directions.
Bool _bGSPresentCached      = False
Bool _bGSPresentResolved    = False
Bool _bAcheronPresentCached    = False
Bool _bAcheronPresentResolved  = False

Bool Function _GSPresent()
    ; S457 L7: GS Poses' idle service in DeDService's module registry (not GS's esp). Uncached: GS registers on its load.
    Bool up = DeDService.HasService("idle.gs")
    If !_bGSPresentResolved || up != _bGSPresentCached
        _bGSPresentResolved = True
        _bGSPresentCached   = up
        _Log("[SNBaka] GS Poses idle service (registry) present=" + up + " -- S457 L7")
    EndIf
    Return up
EndFunction

Bool Function _AcheronBridgePresent()
    ; S354 (DeD Downed A5b): the Acheron Bridge is retired (S353); never present. Kept for callers.
    Return False
EndFunction


Function _ArmRealtimeTimer()
    Float now  = Utility.GetCurrentRealTime()
    Float next = 999999.0
    If _bCooldownActive && _fCooldownExpiresAtRT > now && _fCooldownExpiresAtRT < next
        next = _fCooldownExpiresAtRT
    EndIf
    If _fBakaDaemonNextRT > 0.0 && _fBakaDaemonNextRT < next
        next = _fBakaDaemonNextRT
    EndIf
    ; REV-146a Task 9: the strip re-equip block watch arms on the multiplexer
    ; whenever a tracked strip queue exists (0.5s cadence since REV-162, ruling
    ; 4.1-b: the engine re-dress window closes before the pop renders -- the
    ; defense wins invisibly).
    If _bStripHoldActive
        If _fStripHoldNextRT <= now + 0.05
            _fStripHoldNextRT = now + 0.5
        EndIf
        If _fStripHoldNextRT < next
            next = _fStripHoldNextRT
        EndIf
    EndIf
    If next < 999998.0
        If next <= now
            RegisterForSingleUpdate(0.1)
        Else
            RegisterForSingleUpdate(next - now)
        EndIf
    EndIf
EndFunction

Event OnUpdate()
    ; REV-63 multiplexed real-time tick: cooldown expiry (S457: the FHU level poll moved to the FHU host).
    Float now = Utility.GetCurrentRealTime()
    If _bCooldownActive && _fCooldownExpiresAtRT > 0.0 && now >= _fCooldownExpiresAtRT
        _bCooldownActive = False
        _fCooldownExpiresAtRT = 0.0
    EndIf
    ; REV-145 3.1: the Baka ambient daemon tick (Mephala 45s since REV-146a / Molag-Bal 15s cadences,
    ; the GS arbiter pattern; combat-suspend inside the tick, stamp unspent). The tick
    ; re-stamps its own next-fire (the ACTION START anchor is separate -- per-actor
    ; SNBaka.DaemonLast stamps written at FIRE, per 137f generalized at REV-144).
    If _fBakaDaemonNextRT > 0.0 && now >= _fBakaDaemonNextRT
        _DaemonTick()
    EndIf
    ; REV-159 (dogfood 2.2): the DECOUPLED SlaveTats ambient exposure pass. The
    ; roll used to ride _DaemonTick (both modes off = never called = the
    ; observed-cue never fired -- the dogfood finding). Dispatch-side silent
    ; gates (module master + observe keys, player-keyed like the module's own
    ; reads) keep the pass from logging every 30s when observation is off; the
    ; module's internal gates/receipts are unchanged. Sentinel per ruleset 5.
    ; S457: the SlaveTats ambient exposure pass runs on the SlaveTats host (DeD_SlaveTatsHost.OnUpdate)
    ; REV-146a Task 9: the strip re-equip block watch leg (reverts engine-side
    ; re-equips of tracked queue items while any queue lives; 0.5s cadence
    ; since REV-162, ruling 4.1-b).
    If _bStripHoldActive && _fStripHoldNextRT > 0.0 && now >= _fStripHoldNextRT
        _fStripHoldNextRT = now + 0.5
        _StripHoldWatch()
    EndIf
    _ArmRealtimeTimer()
EndEvent

; REV-159 (dogfood 2.2): start the DECOUPLED SlaveTats ambient exposure cadence.
; Idempotent/self-heal posture: called from Setup()
; (primary) and the OnUpdateGameTime heartbeat (self-heal); a stale save
; residue next-time farther out than one interval is treated as not armed
; (real time resets every game launch).
; S457: _STAmbientStart moved to the SlaveTats host (its own 30 s update).

; Console/MCM safety valve: clears player locks and cooldown when an animation
; gets stuck and leaves the player unable to trigger new actions.
; Usage: CGF "SkyrimNet_BakaIntegration.EmergencyReset" 0
Function EmergencyReset()
    If PlayerRef
        StorageUtil.SetIntValue(PlayerRef, "SNBaka.Locked",        0)
        StorageUtil.SetIntValue(PlayerRef, "SNBaka.StopRequested", 0)
        StorageUtil.SetIntValue(PlayerRef, "SNBaka.OnGround",      0)
    EndIf
    _bCooldownActive      = False
    _bQTEDefeated         = False
    _bEscalateRequested   = False
    _bReleaseRequested    = False
    _bAELStruggleComplete = False
    _bAELVictimEscaped    = False
    _bPlayerIsVictim      = False
    _bDruggedEscalation   = False
    _fLastNPCActionTime   = 0.0
    ; Undo any leftover height-match scaling (e.g. an NPC stuck resized after a bad exit).
    _RestoreAllScaledActors()
    PlayerRef.SetDontMove(False)   ; safety: release any leftover player pin
    UnregisterForAllModEvents()
    RegisterForModEvent("AEL_GameEnd", "OnAELGameEnd")
    Game.EnablePlayerControls()
EndFunction

; Signal any ongoing animation involving akTarget to stop cleanly.
; Safe to call even if the actor is not currently in an animation.
Function RequestStop(Actor akTarget)
    If akTarget
        StorageUtil.SetIntValue(akTarget, "SNBaka.StopRequested", 1)
    EndIf
EndFunction

Bool Function _StopRequested(Actor akA1, Actor akA2)
    Return StorageUtil.GetIntValue(akA1, "SNBaka.StopRequested", 0) == 1 \
        || StorageUtil.GetIntValue(akA2, "SNBaka.StopRequested", 0) == 1
EndFunction

; ============================================================
; Sounds
; ============================================================
Function PlayPanicSound(Actor akTarget)
    If PanicSoundF && akTarget && HasFemaleBody(akTarget)
        PanicSoundF.Play(akTarget)
    EndIf
EndFunction

Function PlaySmackSound(Actor akTarget)
    If SmackSound && akTarget
        SmackSound.Play(akTarget)
    EndIf
EndFunction

; ============================================================
; Animation state tracking / SkyrimNet decorator
; ============================================================
Function RecordAnimation(Actor akActor, String animTag, String partnerName)
    If !akActor
        Return
    EndIf
    StorageUtil.SetStringValue(akActor, "SNBaka.LastAnim",    animTag)
    StorageUtil.SetStringValue(akActor, "SNBaka.LastPartner", partnerName)
EndFunction

; Global — called by SkyrimNet to decorate actor context.
; Must be Global because SkyrimNet calls it by name reflection.
SkyrimNet_BakaIntegration Function GetMain() Global
    Return Game.GetFormFromFile(0x000D62, "SkyrimNet_BakaIntegration.esp") as SkyrimNet_BakaIntegration
EndFunction

String Function GetBakaState(Actor akActor) Global
    If !akActor
        Return "{}"
    EndIf
    Bool   locked   = StorageUtil.GetIntValue(akActor,    "SNBaka.Locked",      0) == 1
    ; Downed = our own defeat OR any external bleedout (Surrender, combat defeat) OR the Acheron bridge
    ; holding them down. The Acheron case is CRUCIAL: when the integration owns the down we clear
    ; SNBaka.OnGround, so without this the decorator would report the held victim as NOT downed and the
    ; LLM would never surface Escalate/HelpUp/etc. This is how the LLM learns a held actor is helpless.
    Bool   downed   = _IsDownedAny(akActor)
    String lastAnim    = StorageUtil.GetStringValue(akActor, "SNBaka.LastAnim",    "")
    String lastPartner = StorageUtil.GetStringValue(akActor, "SNBaka.LastPartner", "")
    String lockedStr   = "false"
    String groundStr   = "false"
    If locked
        lockedStr = "true"
    EndIf
    If downed
        groundStr = "true"
    EndIf
    String json = "{"
    json += "\"in_baka_animation\":"      + lockedStr   + ","
    json += "\"on_ground\":"              + groundStr   + ","
    json += "\"downed_and_vulnerable\":"  + groundStr   + ","
    json += "\"last_baka_animation\":\""  + lastAnim    + "\","
    json += "\"last_baka_partner\":\""    + lastPartner + "\""
    json += "}"
    Return json
EndFunction

; Global — simple bool decorator: is this actor currently in a Baka animation?
; Returns "true" / "false" string for SkyrimNet decorator injection.
String Function IsInBakaAnimation(Actor akActor) Global
    If !akActor
        Return "false"
    EndIf
    If StorageUtil.GetIntValue(akActor, "SNBaka.Locked", 0) == 1
        Return "true"
    EndIf
    Return "false"
EndFunction

; ============================================================
; Resist minigame
;
; Key registration and polling are split:
;   _PollResist  — self-contained wait loop used by PlayPairedLoopAnim
;                  and PlayPairedSimpleAnim. Registers the key, polls,
;                  and cleans up. Returns True if the player escaped.
;
;   PlayPairedSequence inlines its own polling so it can interleave
;   animation stage events between ticks without a nested Wait.
;
; Both paths write to the same _iResistPresses / _bResistActive
; instance variables. OnKeyDown increments _iResistPresses while
; _bResistActive is True.
; ============================================================
; Fired by AEL MakeGame() when the flash minigame ends.
; afNumArg > 0 = player won. _bPlayerIsVictim determines what "player won" means.
Event OnAELGameEnd(string asEventName, string asStringArg, float afNumArg, form akSender)
    Bool playerWon = afNumArg > 0
    If _bPlayerIsVictim
        _bAELVictimEscaped = playerWon
    Else
        _bAELVictimEscaped = !playerWon
    EndIf
    _bAELStruggleComplete = True
    _Log("[SNBaka] OnAELGameEnd: afNumArg=" + afNumArg + " playerIsVictim=" + _bPlayerIsVictim + " victimEscaped=" + _bAELVictimEscaped)
    SPE_Interface.CloseCustomMenu()
EndEvent

; Handles the resist window for one animation segment.
; NPC-NPC (or bResistEnabled off, or AEL not installed): waits out duration.
; Player involved: launches AEL QTE via MakeAnimation, polls until done or duration expires.
;
; akA2 = victim (plays sResistA2), akA1 = aggressor (plays sResistA1).
; Returns True if the victim escaped. Sets _bQTEDefeated = True when attacker wins.
; sHoldA1/sHoldA2 = the anim each actor should be holding during the QTE — re-asserted on a tick so a
; PC-NPC actor can't drift off / stop animating mid-minigame (was the "NPC freezes during PC-NPC" bug).
Bool Function _PollResist(Actor akA1, Actor akA2, Float duration, \
        String sResistA1 = "Babo_DefeatResist_A1_S1", \
        String sResistA2 = "Babo_DefeatResist_A2_S1", \
        String sHoldA1 = "", String sHoldA2 = "")
    Bool a1IsPlayer = (akA1 == PlayerRef)
    Bool a2IsPlayer = (akA2 == PlayerRef)
    If (!a1IsPlayer && !a2IsPlayer) || !bResistEnabled
        Return _HoldAnim(akA1, akA2, sHoldA1, sHoldA2, duration)
    EndIf

    ; Let the animation play for fQTEStartDelay seconds before the QTE overlay appears.
    ; Subtract from duration so total animation time stays constant.
    ; In-combat grapple takedown: fQTEStartDelay exists to give AEL Struggle's OWN overlay time to
    ; open cleanly after the PrismaUI menu closes -- dead weight for the (confirmed live: far more
    ; common) case where AEL isn't installed at all, and directly at odds with "a decisive mid-fight
    ; takedown" reading as fast. Use a much shorter fixed delay for this specific transient mode
    ; instead of the tunable global default, which stays untouched for every other action.
    Float qteStartDelay = fQTEStartDelay
    If _bMidCombatGrappleActive
        qteStartDelay = 0.3
    EndIf
    If qteStartDelay > 0.0
        Float delay = qteStartDelay
        If delay >= duration - 1.0
            delay = duration - 1.0  ; always leave at least 1s for the QTE
        EndIf
        If delay > 0.0
            _Log("[SNBaka] _PollResist: pre-QTE delay " + delay + "s")
            If _HoldAnim(akA1, akA2, sHoldA1, sHoldA2, delay)
                Return False
            EndIf
            duration = duration - delay
        EndIf
    EndIf

    _Log("[SNBaka] _PollResist: starting QTE. A1=" + akA1.GetDisplayName() + " A2=" + akA2.GetDisplayName() + " diff=" + fResistDifficulty + " window=" + duration + "s")
    _bAELStruggleComplete = False
    _bAELVictimEscaped    = False
    _bPlayerIsVictim      = a2IsPlayer
    RegisterForModEvent("AEL_GameEnd", "OnAELGameEnd")

    Int sgame = _StartPlayerStruggle(akA1, akA2, "_PollResist")   ; S453: the flash game or the button mash
    Bool ael_ok = sgame > 0
    _Log("[SNBaka] _PollResist: struggle game " + sgame + " (1 flash, 2 button mash)")
    If !ael_ok
        _Log("[SNBaka] _PollResist: MakeGame failed — timed wait")
        UnregisterForModEvent("AEL_GameEnd")
        ; No QTE addon installed: _HoldAnim just runs the timed hold. It returns True only if
        ; something ABORTED it (death/combat break/distance/stop-request) -- that's neither a win
        ; nor an escape, so leave _bQTEDefeated alone, same as an interrupted real QTE would. If it
        ; ran the full duration uninterrupted, the attacker held them the whole time -- that's a
        ; genuine defeat and _bQTEDefeated must say so, or every caller's "did the victim actually
        ; get overpowered" check silently stays False forever without the addon installed (the
        ; victim always reads as having resisted, regardless of what actually happened).
        Bool timedAborted = _HoldAnim(akA1, akA2, sHoldA1, sHoldA2, duration)
        If !timedAborted
            _bQTEDefeated = True
        EndIf
        Return False   ; never "escaped" via this fallback -- no real QTE ran, so no win condition
    EndIf

    ; Real-clock elapsed, not a naive tick counter -- see _WaitOrAbort's comment. Confirmed live: this
    ; exact loop logged window=2.2s but ran 9 real seconds under concurrent VM load.
    ;
    ; While the AEL Flash minigame is running, IT owns the pacing -- `duration` (the anim-hold time)
    ; is deliberately NOT the cap here. Confirmed live regression after the real-clock fix: a 4s
    ; window force-closed the still-running minigame mid-game ("QTE stopped abruptly in half of it").
    ; Pre-fix, VM lag stretched the tick-counted window enough that the game always got to finish --
    ; that accident was the only thing making it work. The +30s is purely a hang-safety net for the
    ; case where AEL never fires GameEnd at all.
    Float startRT  = Utility.GetCurrentRealTime()
    Float qteCap   = duration + 30.0
    Float tick     = 0.1
    Float sinceRe  = 0.0
    While (Utility.GetCurrentRealTime() - startRT) < qteCap && !_bAELStruggleComplete && !_ShouldAbort(akA1, akA2)
        Utility.Wait(tick)
        sinceRe += tick
        If sgame == 2 && _PollMash("_PollResist") && !_bAELStruggleComplete
            qteCap = 0.0   ; S453: cancelled - leave the loop, unresolved
        EndIf
        ; Re-assert the held pose ~every 2s so the actors don't drift off-anim during the QTE.
        If sinceRe >= 2.0
            sinceRe = 0.0
            If sHoldA1 != ""
                Debug.SendAnimationEvent(akA1, sHoldA1)
            EndIf
            If sHoldA2 != ""
                Debug.SendAnimationEvent(akA2, sHoldA2)
            EndIf
        EndIf
    EndWhile
    ; If the Flash QTE is still running (poll timed out), force-close the menu so
    ; the player is not left stuck. Wait briefly in case the close triggers AEL_GameEnd.
    If sgame == 2
        _EndMash("_PollResist")
    ElseIf !_bAELStruggleComplete
        SPE_Interface.CloseCustomMenu()
        Utility.Wait(0.3)
    EndIf
    UnregisterForModEvent("AEL_GameEnd")

    Bool victimEscaped = _bAELStruggleComplete && _bAELVictimEscaped
    _Log("[SNBaka] _PollResist: complete=" + _bAELStruggleComplete + " escaped=" + victimEscaped)
    If _bAELStruggleComplete && !victimEscaped
        _bQTEDefeated = True
    EndIf
    Return victimEscaped
EndFunction

; ============================================================
; Core animation helpers
;
; All-All design:
;   A1 always receives the "M" / "A01" / "A1" role animation (initiator).
;   A2 always receives the "F" / "A02" / "A2" role animation (target).
;   The M/F suffix in Baka's naming is ROLE-based, not sex-based.
;   Any gender combination works for the base animations.
;
;   Anatomically-specific actions (breasts, privates) gate on
;   HasFemaleBody(akA2) inside their Execute functions, NOT here.
;
; Positioning formula (Baka FNIS local-space → world):
;   worldX = refX + (yLocal * Sin(angZ)) + (xLocal * Cos(angZ))
;   worldY = refY + (yLocal * Cos(angZ)) - (xLocal * Sin(angZ))
;   a1AngZ = angZ + rotOffset  (0 = same dir as A2, 180 = facing A2)
; ============================================================

; Returns True if the animation should be cut short.
Bool Function _ShouldAbort(Actor akA1, Actor akA2)
    ; NO per-tick protection re-assert here anymore — under the park design the victim is either
    ; Acheron-DEFEATED (native protection, nothing to re-assert) or keep-pacified, and the sweep +
    ; pacify + traces every poll measurably clogged the starved Nolvus Papyrus VM (confirmed report:
    ; "many seconds between the teleport and the struggle beginning"). Protection is applied once at
    ; each transition (_SetupPair / scene start); that's where it belongs now.
    ; A2 entering combat is expected (victim wants to fight back) — do not abort for that.
    ; Only abort if either actor dies/disabled, attacker enters combat,
    ; actors are too far apart (cell leave / teleport), or stop requested.
    If akA1.IsDead() || akA2.IsDead()
        _Log("[SNBaka] _ShouldAbort: dead actor — breaking scene")
        Return True
    EndIf
    If akA1.IsDisabled() || akA2.IsDisabled()
        _Log("[SNBaka] _ShouldAbort: disabled actor — breaking scene")
        Return True
    EndIf
    If akA1.IsInCombat()
        ; Combat state alone is NOT enough to break the animation anymore -- confirmed from testing:
        ; a faction ally attacking the pair's own victim (second falmer vs the player mid-struggle)
        ; flips the pacified aggressor's IsInCombat via the faction alarm, which aborted every struggle
        ; ~3s in, three times in one session, without anything ever touching the aggressor itself.
        ; Only a live fight against someone OTHER than this pair's own victim counts -- that's what a
        ; real hit on the aggressor produces (its combat target switches to whoever hit it), which
        ; preserves the "a hit to the aggressor stops the aggression" rule this check exists for.
        Actor a1t = akA1.GetCombatTarget()
        If a1t && a1t != akA2 && !a1t.IsDead() && !a1t.IsDisabled() && !_IsDownedAny(a1t)
            _Log("[SNBaka] _ShouldAbort: " + akA1.GetDisplayName() + " in combat against " + a1t.GetDisplayName() + " — breaking scene")
            Return True
        EndIf
        ; else: alarm-only combat state (target is the pair's own victim, downed, dead, or nobody) —
        ; not an interruption, the struggle continues.
    EndIf
    If akA1.GetDistance(akA2) > 1500.0
        _Log("[SNBaka] _ShouldAbort: actors too far apart — breaking scene")
        Return True
    EndIf
    ; In-combat grapple takedown: the player is deliberately NOT ghosted for this mode (see
    ; _SetupPair), so a third party's hit actually lands -- abort the instant it does. Can't reuse
    ; the akA1.GetCombatTarget() check above for this: the player doesn't run AI combat packages the
    ; way an NPC does, so GetCombatTarget() isn't a reliable "who's fighting the player" signal
    ; (confirmed elsewhere in this file, see OnCreatureHitFollower's own aggressor-resolution
    ; comments) -- the native hit-event timestamp is the real signal here.
    If _bMidCombatGrappleActive && _fLastPlayerHitRT > _fMidCombatHitBaselineRT
        _Log("[SNBaka] _ShouldAbort: player was hit mid-grapple — breaking scene")
        Return True
    EndIf
    Return _StopRequested(akA1, akA2)
EndFunction

; Waits duration seconds in tick-sized steps.
; Returns True if aborted early due to combat or death.
; Measures against the REAL clock, not a naive tick counter -- confirmed live (Subdue QTE log,
; window=2.2s actually ran 9 real seconds): under heavy concurrent Papyrus VM load (this modlist's
; SkyrimNet eligibility-check spam alone logged dozens of calls during one QTE), a single
; Utility.Wait(tick) routinely takes several times longer than its nominal tick value in real time.
; Counting "elapsed += tick" assumes each Wait call actually took `tick` seconds, so every caller's
; requested duration silently balloons under load. GetCurrentRealTime() makes the loop exit at the
; REAL time the caller asked for regardless of how throttled each individual Wait call was.
Bool Function _WaitOrAbort(Actor akA1, Actor akA2, Float duration, Float tick = 0.5)
    Float startRT = Utility.GetCurrentRealTime()
    While (Utility.GetCurrentRealTime() - startRT) < duration
        Utility.Wait(tick)
        If _ShouldAbort(akA1, akA2)
            Return True
        EndIf
    EndWhile
    Return False
EndFunction

; Holds both actors FROZEN on the given pose for `duration`: waits in ticks and RE-SENDS the pose
; anim every tick, so a one-shot/short Babo clip that ends — or an idle/OAR replacer — can't make
; them drift into another animation mid-scene. Re-sending the event an actor is already looping is a
; no-op, but it snaps a drifted actor straight back. Returns True if the scene aborted.
Bool Function _HoldAnim(Actor akA1, Actor akA2, String animA1, String animA2, Float duration, Float tick = 2.0)
    Float elapsed = 0.0
    While elapsed < duration
        ; (Re-)assert the pose at the start of every tick, then wait. Sending an event an actor is
        ; already in is a no-op; sending it to a drifted actor snaps them back onto the scene anim.
        If animA1 != ""
            Debug.SendAnimationEvent(akA1, animA1)
        EndIf
        If animA2 != ""
            Debug.SendAnimationEvent(akA2, animA2)
        EndIf
        ; Clamp the final step to land EXACTLY on duration (no overshoot — that was the extra ~2s hold).
        Float step = tick
        If elapsed + step > duration
            step = duration - elapsed
        EndIf
        If _WaitOrAbort(akA1, akA2, step)
            Return True
        EndIf
        elapsed += step
    EndWhile
    Return False
EndFunction

; True if the aggressor who owns this ground window is still within `radius` of the victim. Drives the
; presence-based hold in _DefeatGroundWindow: while they're around, the victim stays down; they only
; recover once the aggressor has truly left.
; Pure Yamete Redux style: GetDistance() against the ONE known reference (SNBaka.GroundWindowAggressor,
; set right before the wait loop starts — the only caller of this function), no scanning for unknowns.
; An unrelated bystander who isn't the tracked aggressor is an accepted blind spot of going this simple
; — matches Acheron's _NearbyThreat, same trade-off on both sides.
Bool Function _AnyActorNear(Actor akVictim, Float radius)
    If !akVictim
        Return False
    EndIf
    Actor aggressor = StorageUtil.GetFormValue(akVictim, "SNBaka.GroundWindowAggressor") as Actor
    ; A DOWNED aggressor doesn't count as "still here" — they can't threaten or witness anything.
    If !aggressor || aggressor == akVictim || aggressor.IsDead() || aggressor.IsDisabled() || _IsDownedAny(aggressor)
        Return False
    EndIf
    Return akVictim.GetDistance(aggressor) < radius
EndFunction

; True if a fight is still going on near the victim — the victim themselves, or any actor within
; `radius`, is in combat. Gates escalation (the only combat-gated step): no forced sex until this is
; false. Cell sweep covers the usual same-cell/nearby combatants.
Bool Function _CombatNear(Actor akCenter, Float radius)
    If !akCenter
        Return False
    EndIf
    If _HasLiveCombatTarget(akCenter)
        Return True
    EndIf
    Cell c = akCenter.GetParentCell()
    If c
        Int n = c.GetNumRefs(62)   ; 62 = kCharacter
        Int i = 0
        While i < n
            Actor a = c.GetNthRef(i, 62) as Actor
            If a && a != akCenter && !a.IsDead() && _HasLiveCombatTarget(a) && akCenter.GetDistance(a) < radius
                Return True
            EndIf
            i += 1
        EndWhile
    EndIf
    Return False
EndFunction

; IsInCombat() alone is known to linger stale with no live target (confirmed repeatedly in this file —
; see the creature-escalation "succeed but combatNear stuck true, scene never starts, QTE anim just
; re-plays on every retry" bug this was written to fix). A genuine ongoing fight has an actual live
; target; a stale flag with nothing to point at doesn't. Deliberately NOT a blanket StopCombat here —
; that would also pull the actor out of a fight with someone else entirely unrelated to this check.
Bool Function _HasLiveCombatTarget(Actor a) Global
    If !a.IsInCombat()
        Return False
    EndIf
    Actor target = a.GetCombatTarget()
    ; A DOWNED combat target doesn't count as a live fight -- confirmed real deadlock from testing:
    ; a falmer whose only remaining "combat target" was an already-downed victim kept reading as
    ; "still actively fighting someone else" on every single engagement attempt, blocking escalation
    ; on every downed victim around it indefinitely (combat state never resolves against a target
    ; that's helpless/ghosted and can neither die nor fight back).
    Return target && !target.IsDead() && !target.IsDisabled() && !_IsDownedAny(target)
EndFunction

; Called the instant a struggle resolves with the victim defeated (creature OR human attacker) --
; starts the post-defeat grace window (fPostDefeatGraceDuration) so passive creature paths leave this
; specific victim alone for a while instead of re-picking them the moment they're vulnerable again.
Function _StampDefeatGrace(Actor akVictim)
    If !akVictim
        Return
    EndIf
    StorageUtil.SetFloatValue(akVictim, "SNBaka.DefeatGraceUntilRT", Utility.GetCurrentRealTime() + fPostDefeatGraceDuration)
EndFunction

; True while akVictim is still within their post-defeat grace window AND hasn't already been dragged
; back into a real fight -- a live combat target means "some of them attacked somebody", which ends the
; grace early by design (see the property comment on fPostDefeatGraceDuration).
Bool Function _InDefeatGrace(Actor akVictim)
    If !akVictim || _HasLiveCombatTarget(akVictim)
        Return False
    EndIf
    ; [REV-161 PR#2 fold (1)] relaunch clamp: a pre-relaunch stamp never expires on its own.
    Float graceUntil = StorageUtil.GetFloatValue(akVictim, "SNBaka.DefeatGraceUntilRT", 0.0)
    If _RTStampStale(graceUntil, Utility.GetCurrentRealTime())
        Return False
    EndIf
    Return Utility.GetCurrentRealTime() < graceUntil
EndFunction

; Delegate a down to Acheron if it's installed. No plugin probe needed: DefeatActor takes (IsDefeated
; becomes true) when Acheron is present, and is a harmless no-op when it isn't — so a false return means
; "Acheron absent, use Baka's own fallback window". Returns True if Acheron took ownership of the down.
; Ask the SkyrimNet Acheron INTEGRATION to defeat + hold this actor. We do NOT call Acheron ourselves —
; the integration owns downing (it defeats via Acheron, marks the hold, and fires the cue), exactly like
; a combat defeat flows through it. Returns True if the integration is present (so we skip Baka's own
; window); False when it isn't installed, so the caller runs Baka's fallback _DefeatGroundWindow.
Bool Function _DelegateDownToAcheron(Actor akVictim)
    If !akVictim || !PlayerRef
        Return False
    EndIf
    If _DDActive()   ; S343 (D-A49): DeD Downed owns the down (pose, timers, Recovering), not the Acheron bridge
        Actor ddAgg = StorageUtil.GetFormValue(akVictim, "SNBaka.GroundWindowAggressor") as Actor
        Bool ddOk = DeDService.DownActor(akVictim, ddAgg, "baka")
        Debug.Trace("[SNBaka][DOWNED] down handed to DeD Downed: " + akVictim.GetDisplayName() + " ok=" + ddOk + " -- S343")
        Return ddOk
    EndIf
    ; S354 (DeD Downed A5b): the Acheron Bridge is retired; without DeD Downed the caller runs Baka's own window.
    Return False
EndFunction

; Single source of truth for "is this actor currently downed", covering all three ways a victim can
; be helpless: our own ground window (SNBaka.OnGround), a vanilla bleedout, OR a PURE Acheron hold
; (SNAcheron.Held) with neither of the other two flags set — e.g. a victim delegated to Acheron via
; _DelegateDownToAcheron never gets SNBaka.OnGround, and Acheron.DefeatActor does not reliably flip
; the vanilla IsBleedingOut() state either. Every action that gates on "is the target downed" (Escalate,
; Release, HelpUp, Capture, CreatureEscalate) must use this — a bare OnGround/IsBleedingOut check silently
; rejects a target the acheron_downed/acheron_opportunity cues just told the LLM to act on.
; Global (no instance state used) so GetBakaState — itself Global, called by reflection from SkyrimNet —
; can share this exact same check instead of carrying its own copy.
Bool Function _IsDownedAny(Actor ak) Global
    If !ak
        Return False
    EndIf
    Return StorageUtil.GetIntValue(ak, "SNBaka.OnGround", 0) == 1 \
        || ak.IsBleedingOut() \
        || DeDService.IsDowned(ak)   ; S343 (D-A49): DeD Downed's state (Ronja's in-combat refusal, S337)
EndFunction

; ===== S343 (DeD Downed A4 leg 2, spec D-A49): the downed-state layer =====
; With the DeD Downed module active (DeDService.IsDownedModuleActive), DeDService owns downs, scene pacify and recovery;
; otherwise the Acheron path of 0.5.x is unchanged. Baka's scene pacify is an on / off flag per actor
; (SNBaka.DDScenePacify, cleared every load), so repeated protects can never stack DeDService's ref count and leave
; someone pacified for good (the Ronja class of bug).
Bool Function _DDActive() Global
    Return DeDService.IsDownedModuleActive()
EndFunction

Function _ScenePacifyOn(Actor ak)
    If !ak
        Return
    EndIf
    If _DDActive()
        If StorageUtil.GetIntValue(ak, "SNBaka.DDScenePacify", 0) != 1
            StorageUtil.SetIntValue(ak, "SNBaka.DDScenePacify", 1)
            DeDService.ScenePacifyBegin(ak)
            Debug.Trace("[SNBaka][DOWNED] scene pacify ON: " + ak.GetDisplayName() + " -- S343")
        EndIf
    EndIf   ; S354 (A5b): no Acheron fallback
EndFunction

Function _ScenePacifyOff(Actor ak)
    If !ak
        Return
    EndIf
    If _DDActive()
        If StorageUtil.GetIntValue(ak, "SNBaka.DDScenePacify", 0) == 1
            StorageUtil.UnsetIntValue(ak, "SNBaka.DDScenePacify")
            DeDService.ScenePacifyEnd(ak)
            Debug.Trace("[SNBaka][DOWNED] scene pacify OFF: " + ak.GetDisplayName() + " -- S343")
        EndIf
    EndIf   ; S354 (A5b): no Acheron fallback
EndFunction

; Clears an external Acheron hold (bleedout AND/OR our own SNAcheron.Held flag) so a resolving action
; (HelpUp/Release/Capture/SellToSlavery/CreatureEscalate) can take the victim over cleanly. Safe to call
; on an actor Acheron never held (no-op). Deliberately NOT called by the human Escalate path — the calm/
; pacify hold must persist THROUGH the sex scene; _EscalationCleanup re-delegates back to Acheron after.
; abFullRescue=False skips Acheron's own RescueActor call (the dramatic "saved" event/stat-reset) and
; only clears the pacify hold via ReleaseActor -- used by Stand Back, which should let the victim get
; up locally without Acheron treating it as a full rescue (that's what "help up" is for).
Function _ClearAcheronHold(Actor ak, Bool abFullRescue = True, Bool abKeepPacified = False)
    If !ak
        Return
    EndIf
    If _DDActive() && DeDService.GetDownedPhase(ak) == 1   ; S343: DeD Downed takes the recovery
        ; S359 (spec 19.1): the player and companions are simply up again (no "too hurt to fight", no "after" fade);
        ; beaten NPCs go to Recovering (up, pacified).
        Bool party = ak == PlayerRef || ak.IsPlayerTeammate()
        DeDService.RecoverActor(ak, party)
        Debug.Trace("[SNBaka][DOWNED] recover via DeD Downed: " + ak.GetDisplayName() + " -> " + party + " (True = back to normal, False = Recovering) -- S359")
        Return
    EndIf
    If ak.IsBleedingOut()   ; S359: the bridge's SNAcheron.Held flag is gone
        ; S354 (DeD Downed A5b): no Acheron rescue any more (the bridge is retired); a vanilla-bleeding or
        ; legacy-held actor is stood up here (the old "Acheron no longer tracks them" branch).
        If ak != PlayerRef
            ak.RestoreActorValue("Health", 1000.0)   ; a bleedout-threshold HP level would re-drop them instantly
        EndIf
        Debug.SendAnimationEvent(ak, "BleedoutStop")
        Debug.SendAnimationEvent(ak, "IdleForceDefaultState")
        _Log("[SNBaka] _ClearAcheronHold: cleared Acheron hold on " + ak.GetDisplayName() + " (abFullRescue=" + abFullRescue + " keepPacified=" + abKeepPacified + ")")
    EndIf
EndFunction

; The victim WON the struggle/QTE — they overpowered the attacker and are NOT downed. Clear any downed
; state and, if they were being held by Acheron (e.g. they struggled up from a prior down), ask the
; integration to RELEASE them so they leave Acheron and recover. They are fit to keep fighting — no calm,
; no pacify, no further handling.
Function _OnVictimWon(Actor akWinner, Actor akLoser)
    If !akWinner
        Return
    EndIf
    StorageUtil.SetIntValue(akWinner,    "SNBaka.Locked",   0)
    StorageUtil.SetIntValue(akWinner,    "SNBaka.OnGround", 0)
    StorageUtil.SetStringValue(akWinner, "SNBaka.DownPose", "")
    StorageUtil.SetIntValue(akWinner,    "SNBaka.Captive",  0)
    If StorageUtil.GetIntValue(akWinner, "SNBaka.DDEncStruggle", 0) == 1
        ; S363 V1 (user ruling S1; test 13: the S343 release stood the player up mid-encounter, ended it with no fade and
        ; restarted the fight): in a DeD Downed encounter the winner STAYS DOWN - DeDDowned blocks that victor's
        ; escalations and the encounter goes on to its fade.
        Debug.Trace("[SNBaka][DOWNED] struggle won: " + akWinner.GetDisplayName() + " stays down (DeD encounter, S1) -- S363 V1")
    ElseIf _DDActive() && DeDService.GetDownedPhase(akWinner) != 0   ; S343: the winner is free at once
        DeDService.ReleaseActor(akWinner)
        Debug.Trace("[SNBaka][DOWNED] struggle won: " + akWinner.GetDisplayName() + " released by DeD Downed -- S343")
    EndIf
EndFunction

; Suppress an NPC's AI for the duration of a scene — this is how SexLab keeps actors
; from breaking out of a held pose (LockActor → AddPackageOverride DoNothing).  We were
; missing this: SetRestrained/SetDontMove stop walking but NOT package re-evaluation, so
; the NPC's AI reverted its animation after a few seconds.  Force a condition-free
; DoNothing package at high priority; remove it at cleanup.  Player is skipped (it uses
; DisablePlayerControls instead).  No-op if SNBakaDoNothing isn't assigned yet.
Function _HoldActorAI(Actor akActor, Bool hold)
    If !akActor || akActor == PlayerRef
        Return
    EndIf
    If !SNBakaDoNothing
        ; Loud on purpose: if this fires, the CK property isn't set and the SexLab-style
        ; hold can't work — explains an NPC dropping its pose.
        _Log("[SNBaka] _HoldActorAI: SNBakaDoNothing package is NONE — AI NOT suppressed for " + akActor.GetDisplayName() + " (set the property in CK)")
        Return
    EndIf
    If hold
        ActorUtil.AddPackageOverride(akActor, SNBakaDoNothing, 100, 1)
    Else
        ActorUtil.RemovePackageOverride(akActor, SNBakaDoNothing)
    EndIf
    akActor.EvaluatePackage()
    _Log("[SNBaka] _HoldActorAI: " + akActor.GetDisplayName() + " hold=" + hold + " (DoNothing override)")
EndFunction

; Pacify an NPC for the duration of an interaction so it can't enter/initiate combat (which
; broke the scene mid-animation). Sets Aggression 0 + stops combat; stores the original once
; (guarded by the SNBaka.Pacified flag so double-calls during the active anim AND the down
; window don't lose it). Never touches the player.
Function _PacifyActor(Actor ak, Bool on, Bool abRecordFallback = False)
    If !ak || ak == PlayerRef
        Return
    EndIf
    If on
        ; [REV-161 PR#2 fold (2) - Oldcustard credit, by-concept] CLAIM-BEFORE-READ
        ; + CROSS-TREE ORIGINAL REUSE: check the GS-side flag BEFORE storing an
        ; original. If the GS tree already holds the pacify, its stored original
        ; (shared key SNBaka.OrigAggr) is the true pre-pacify aggression --
        ; storing a fresh one here would capture the already-zeroed value and
        ; the release would restore 0 (pacify perpetuated). We still track our
        ; own on/off pairing, but never touch the original while GS holds.
        If StorageUtil.GetIntValue(ak, "SNBaka.Pacified", 0) == 0 && StorageUtil.GetIntValue(ak, "GSAnim.Pacified", 0) == 0
            StorageUtil.SetFloatValue(ak, "SNBaka.OrigAggr", ak.GetActorValue("Aggression"))
            StorageUtil.SetIntValue(ak, "SNBaka.Pacified", 1)
            StorageUtil.SetIntValue(ak, "SNBaka.PacInCombat", ak.IsInCombat() as Int)   ; S381 AE6
        ElseIf StorageUtil.GetIntValue(ak, "SNBaka.Pacified", 0) == 0
            StorageUtil.SetIntValue(ak, "SNBaka.Pacified", 1)   ; GS owns the original; we ride it
        EndIf
        ak.SetActorValue("Aggression", 0.0)
        ak.StopCombatAlarm()
        ak.StopCombat()
        ; Robust combat-stop (Surrender's trick): a Calm-archetype spell reliably drops the actor out
        ; of combat where aggression-0 alone can be re-triggered by faction hostility. No-op if unset.
        If SNBakaCalm
            SNBakaCalm.Cast(ak, ak)
        EndIf
        _Log("[SNBaka] _PacifyActor: calmed " + ak.GetDisplayName() + " (aggr->0, StopCombat, Calm cast; wasInCombat now=" + ak.IsInCombat() + ")")
    ElseIf StorageUtil.GetIntValue(ak, "SNBaka.Pacified", 0) == 1
        ; [REV-161 PR#2 fold (2)] release only when the LAST pacify owner goes:
        ; the GS tree still holding means the aggression restore belongs to ITS
        ; release, not ours.
        If StorageUtil.GetIntValue(ak, "GSAnim.Pacified", 0) == 0
            ; S381 AE6 (a tester's log: "restored wolf (aggr back to 0.000000)" three times - the original had been
            ; saved while already zeroed, so the wolf stayed docile for good): a saved 0 on an actor that was fighting
            ; when it was calmed (or on any actor at a panic reset) gives way to the aggression in its own record,
            ; unless DeD's stand-down holds it at 0 on purpose
            Float orig = StorageUtil.GetFloatValue(ak, "SNBaka.OrigAggr", 1.0)
            If orig <= 0.0 && (abRecordFallback || StorageUtil.GetIntValue(ak, "SNBaka.PacInCombat", 0) == 1) && !DeDService.IsNonViolent(ak)
                Int rec = DeDService.GetRecordAggression(ak)
                If rec > 0
                    Debug.Trace("[SNBaka] _PacifyActor: " + ak.GetDisplayName() + " had a saved aggression of 0 - its record's " + rec + " is restored instead -- S381 AE6")
                    orig = rec as Float
                    StorageUtil.SetFloatValue(ak, "SNBaka.OrigAggr", orig)
                EndIf
            EndIf
            ak.SetActorValue("Aggression", orig)
        EndIf
        StorageUtil.SetIntValue(ak, "SNBaka.Pacified", 0)
        StorageUtil.UnsetIntValue(ak, "SNBaka.PacInCombat")
        ; The Calm EFFECT cast on pacify does NOT end with the aggression restore — with any real
        ; duration it kept "liberated" aggressors becalmed and passive long after the struggle
        ; (confirmed: the giant Joylie broke free from attacked nobody). Dispel it explicitly.
        If SNBakaCalm
            ak.DispelSpell(SNBakaCalm)
        EndIf
        _Log("[SNBaka] _PacifyActor: restored " + ak.GetDisplayName() + " (aggr back to " + StorageUtil.GetFloatValue(ak, "SNBaka.OrigAggr", 1.0) + ", Calm dispelled)")
    EndIf
EndFunction

; Two-way "combat drops the victim" protection, with one critical exception: NEVER Acheron-pacify the
; PLAYER. Acheron's pacify on the player is native lockdown we can't partially undo from Papyrus, and
; it shipped a locked/stiff camera during struggles the build it was introduced (confirmed report).
; The player gets the stale-lock sweep only: hits whiff on ghost, and the struggle tick (_ShouldAbort)
; plus the scene wait loop re-clear any re-acquired lock every second.
Function _ProtectVictimTargeting(Actor akVictim)
    If akVictim == PlayerRef
        ; Surrender and SL Defeat both protect a fallen PLAYER the same way (confirmed by reading
        ; their sources): the Calm-archetype state goes ON THE VICTIM — combat AI treats a calmed
        ; actor as an invalid target and drops them, per-victim, without touching anyone else's
        ; fights. Magic-effect archetypes only drive AI, so the player's camera/controls are
        ; untouched — unlike Acheron's native player pacify (locked camera). Re-cast every tick by
        ; the struggle/scene polls, so duration doesn't matter.
        If SNBakaCalm
            SNBakaCalm.Cast(PlayerRef, PlayerRef)
            PlayerRef.StopCombatAlarm()
            _Log("[SNBaka] _ProtectVictimTargeting: Calm state cast on the player-victim (SL Defeat pattern)")
        Else
            _Log("[SNBaka] _ProtectVictimTargeting: WARNING — SNBakaCalm spell property is EMPTY, player-victim has no drop-target protection")
        EndIf
    Else
        _ScenePacifyOn(akVictim)   ; S343: DeD Downed scene pacify, or Acheron's PacifyActor (0.5.x)
    EndIf
    _ClearStaleCombatLocks(akVictim)
EndFunction

; Acheron's pacify/defeat blocks NEW target acquisition but does NOT make attackers drop an
; already-locked combat target (confirmed live: giants kept swinging at an Acheron-defeated player;
; "after StopCombat(): IsInCombat()=TRUE" — the victim's own flag can't clear while others hold locks
; on them; the ATTACKERS' locks are what this clears). Only actors whose current combat target IS the
; victim are touched — an intercessor fighting the AGGRESSOR keeps its fight untouched.
Function _ClearStaleCombatLocks(Actor akVictim)
    Actor[] loaded = PO3_SKSEFunctions.GetActorsByProcessingLevel(0)
    Int i = 0
    While i < loaded.Length
        Actor atk = loaded[i]
        If atk && atk != akVictim && atk != PlayerRef && !atk.IsDead() && atk.GetCombatTarget() == akVictim
            atk.StopCombat()
            atk.EvaluatePackage()
            _Log("[SNBaka] _ClearStaleCombatLocks: " + atk.GetDisplayName() + " was still locked onto " + akVictim.GetDisplayName() + " — combat stopped")
        EndIf
        i += 1
    EndWhile
EndFunction

; End every "lover"-rank (4) anti-re-aggro link between this victim and any loaded CREATURE — our
; escalations always use rank 4 with a supported creature, so this signature can't hit a real spouse.
; Runs on every genuine liberation: repairs the CURRENT pair even if the caller lost track of it, and
; self-heals stale links baked into saves by builds that never reverted them (confirmed symptom: a
; giant that had previously beaten Joylie would never attack her again).
; ===== S397: ally links (relationship rank 4) =====
; Baka makes a captor or a scene's attacker an ally of its victim so neither re-opens the fight. Testers' persistent
; pacification was these links never being undone after a DeD defeat. Every link is now recorded with the rank before
; (StorageUtil on the "from" actor, key SNBaka.AllyPrior.<to FormID>; the list SNBaka.AllyLinks on the "to" actor) and
; undone when the victim's down ends (DeD_Recovered), on Baka's Release / Help Up, and on Panic Reset.
Bool Function _DeDOwnsDown(Actor ak)
    If !ak || !_DDActive()
        Return False
    EndIf
    String k = DeDService.GetDownKind(ak)
    Return k == "party" || k == "enemy" || k == "bystander" || DeDService.GetEncounterRole(ak) != ""
EndFunction

Function _AllyLink(Actor akFrom, Actor akTo)
    If !akFrom || !akTo || akFrom == akTo || akFrom == PlayerRef
        Return
    EndIf
    Int prior = akFrom.GetRelationshipRank(akTo)
    If prior != 4
        String k = "SNBaka.AllyPrior." + akTo.GetFormID()
        If !StorageUtil.HasIntValue(akFrom, k)
            StorageUtil.SetIntValue(akFrom, k, prior)
        EndIf
        StorageUtil.FormListAdd(akTo, "SNBaka.AllyLinks", akFrom, False)
    EndIf
    akFrom.SetRelationshipRank(akTo, 4)
    Debug.Trace("[SNBaka] ally link: " + akFrom.GetDisplayName() + " -> " + akTo.GetDisplayName() + " (rank before " + prior + ") -- S397")
EndFunction

Function _AllyUndo(Actor akTo, String asWhy)
    If !akTo
        Return
    EndIf
    Int n = StorageUtil.FormListCount(akTo, "SNBaka.AllyLinks")
    If n <= 0
        Return
    EndIf
    Int undone = 0
    Int i = 0
    While i < n
        Actor a = StorageUtil.FormListGet(akTo, "SNBaka.AllyLinks", i) as Actor
        If a
            String k = "SNBaka.AllyPrior." + akTo.GetFormID()
            Int prior = StorageUtil.GetIntValue(a, k, 0)
            If a.GetRelationshipRank(akTo) == 4
                a.SetRelationshipRank(akTo, prior)
                undone += 1
            EndIf
            StorageUtil.UnsetIntValue(a, k)
            ; the link back (an NPC victim made an ally of its attacker)
            String kb = "SNBaka.AllyPrior." + a.GetFormID()
            If akTo != PlayerRef && StorageUtil.HasIntValue(akTo, kb)
                If akTo.GetRelationshipRank(a) == 4
                    akTo.SetRelationshipRank(a, StorageUtil.GetIntValue(akTo, kb, 0))
                EndIf
                StorageUtil.UnsetIntValue(akTo, kb)
                StorageUtil.FormListRemove(a, "SNBaka.AllyLinks", akTo, True)
            EndIf
            If !a.IsDead()
                a.EvaluatePackage()
            EndIf
        EndIf
        i += 1
    EndWhile
    StorageUtil.FormListClear(akTo, "SNBaka.AllyLinks")
    Debug.Trace("[SNBaka] ally links undone for " + akTo.GetDisplayName() + ": " + undone + " of " + n + " (" + asWhy + ") -- S397")
EndFunction

; S397 (user ruling 2: saves already affected; "the one exception I'd make is for any bandits that have made the decision
; to join you after a help-up"): an actor near the player who is an ally of the player (rank 4) while its faction is the
; player's enemy cannot be a spouse or a friend - it is a link Baka left before S397. It goes back to rank 0. Never: one
; who stood down after a help-up (DeDService's non-violent mark), a teammate, the captor of a current Baka captivity.
Function _AllySweepStale(String asWhy)
    If StorageUtil.GetIntValue(PlayerRef, "SNBaka.CaptureHeld", 0) == 1 || (StorageUtil.GetIntValue(PlayerRef, "SNBaka.Captive", 0) == 1 && _IsDownedAny(PlayerRef))
        Return   ; a running captivity keeps its links (S399: a capture stands the player up - still running)
    EndIf
    ; S453 (PR #4, unitek1): PapyrusUtil VR's ScanCellNPCs crashes the game - on VR, the high-process actors, filtered
    ; to the living ones in the player's cell within the same distance
    Bool vr = DeDService.IsVR()
    Actor[] near
    If vr
        near = PO3_SKSEFunctions.GetActorsByProcessingLevel(0)
        Debug.Trace("[SNBaka] _AllySweepStale: VR - " + near.Length + " high-process actor(s) instead of the cell scan -- S453")
    Else
        near = MiscUtil.ScanCellNPCs(PlayerRef, 8000.0, None, True)
    EndIf
    Int fixed = 0
    Int i = 0
    While i < near.Length
        Actor a = near[i]
        If vr && a && (a.IsDead() || a.GetParentCell() != PlayerRef.GetParentCell() || a.GetDistance(PlayerRef) > 8000.0)
            a = None
        EndIf
        If a && a != PlayerRef && a.GetRelationshipRank(PlayerRef) == 4 && a.GetFactionReaction(PlayerRef) == 1 && !a.IsPlayerTeammate()
            Bool joined = _DDActive() && DeDService.IsNonViolent(a)
            If !joined
                a.SetRelationshipRank(PlayerRef, 0)
                StorageUtil.UnsetIntValue(a, "SNBaka.AllyPrior." + PlayerRef.GetFormID())
                StorageUtil.FormListRemove(PlayerRef, "SNBaka.AllyLinks", a, True)
                a.EvaluatePackage()
                fixed += 1
                Debug.Trace("[SNBaka] stale ally link reset: " + a.GetDisplayName() + " is your enemy by faction, rank 4 -> 0 (" + asWhy + ") -- S397")
            EndIf
        EndIf
        i += 1
    EndWhile
    Debug.Trace("[SNBaka] stale ally sweep (" + asWhy + "): " + near.Length + " near, " + fixed + " reset -- S397")
EndFunction

Function _ClearAggressorBonds(Actor akVictim)
    _AllyUndo(akVictim, "bonds cleared")   ; S397
    Actor[] loaded = PO3_SKSEFunctions.GetActorsByProcessingLevel(0)
    Int i = 0
    While i < loaded.Length
        Actor a = loaded[i]
        If a && a != akVictim && a != PlayerRef && !a.IsDead() && a.GetRelationshipRank(akVictim) == 4
            Bool isCreatureLink = _CreatureAnimKey(a) != ""
            ; _PacifyNearbyHostiles (Capture_Execute) ALSO stamps rank 4 on every nearby HUMANOID
            ; hostile to keep a captor's whole camp from re-opening fire -- but nothing ever reverted
            ; that for non-creatures, only this creature-only sweep. Confirmed root cause of "enemies/
            ; followers revive but never re-engage that one actor again": every bandit who was ever
            ; nearby during a capture stayed permanently "allied" (rank 4) to the victim. Can't just
            ; widen the creature check to every actor -- rank 4 is vanilla's "Lover"/spouse rank too,
            ; and blindly clearing it on a humanoid risks breaking a real marriage. SNBaka.Pacified==1
            ; is the safe tell instead: _PacifyNearbyHostiles only ever pacifies actors who were
            ; HOSTILE to the victim at the time, and a genuine spouse is never hostile to their own
            ; spouse, so a real Lover-rank humanoid could never end up flagged pacified this way.
            Bool isStaleHumanoidAllyLink = !isCreatureLink && StorageUtil.GetIntValue(a, "SNBaka.Pacified", 0) == 1
            If isCreatureLink || isStaleHumanoidAllyLink
                a.SetRelationshipRank(akVictim, 0)
                If akVictim != PlayerRef
                    akVictim.SetRelationshipRank(a, 0)
                EndIf
                _Log("[SNBaka] _ClearAggressorBonds: cleared lover-rank link " + a.GetDisplayName() + " <-> " + akVictim.GetDisplayName())
            EndIf
            If isStaleHumanoidAllyLink
                ; _PacifyNearbyHostiles pacifies the captor's WHOLE nearby group, but only the one
                ; tracked aggressor ever got un-pacified on release -- every other swept bystander
                ; stayed calmed/aggression-0 forever. Release them too, now that the rank-4 tell above
                ; has identified them as one of that sweep.
                _PacifyActor(a, False)
                a.EvaluatePackage()
            EndIf
        EndIf
        ; Stray-Calm sweep (same loop, essentially free): an actor still carrying our Calm effect
        ; while NOT flagged pacified is a leftover from an interrupted cycle — reported as actors
        ; "calmed even when they should not be anymore". Dispels only OUR spell; no-op otherwise.
        If a && a != PlayerRef && SNBakaCalm && StorageUtil.GetIntValue(a, "SNBaka.Pacified", 0) == 0
            a.DispelSpell(SNBakaCalm)
        EndIf
        i += 1
    EndWhile
EndFunction

; Aggression + Calm-dispel alone doesn't reliably make the AI resume a fight on its own once our own
; suppression lifts -- confirmed for the mid-combat grapple's own release-on-break path (see
; Subdue_Execute), where nothing but an explicit StartCombat got a freshly-freed hostile target to
; actually re-engage. Same gap applies anywhere else Baka un-suppresses a pair: if they're STILL
; genuinely hostile to each other per the game's own faction/relationship state (not because of
; anything WE were holding, which is already cleared by the time this runs), force it explicitly
; instead of hoping the engine notices on its own. No-op for any pair that was never actually
; hostile — a normal social Struggle/Intimate partner correctly does nothing here.
Function _RestoreHostility(Actor akA, Actor akB)
    If !akA || !akB || akA.IsDead() || akB.IsDead()
        Return
    EndIf
    If akA.IsHostileToActor(akB)
        akA.StartCombat(akB)
    EndIf
    If akB.IsHostileToActor(akA)
        akB.StartCombat(akA)
    EndIf
EndFunction

; Pacify EVERYONE near the victim who is hostile to them (the captor's whole group), so a capture
; isn't instantly broken by other bandits in the camp re-opening fire. Reversible (each gets the
; standard SNBaka.Pacified flag, so a future release restores their aggression).
Function _PacifyNearbyHostiles(Actor akVictim, Float radius = 3000.0)
    If !akVictim
        Return
    EndIf
    Cell c = akVictim.GetParentCell()
    If !c
        Return
    EndIf
    Int total = c.GetNumRefs(62)
    Int i = 0
    Int pacified = 0
    While i < total
        Actor a = c.GetNthRef(i, 62) as Actor
        If a && a != akVictim && a != PlayerRef && !a.IsDead() && a.GetDistance(akVictim) < radius
            ; We do NOT try to identify "the captor's faction" — in a multi-faction brawl (bandits +
            ; Stormcloaks + whoever) that's unknowable. Instead we stand down everyone HOSTILE TO THE
            ; CAPTIVE: those are the only ones who threaten them. Anyone fighting a different enemy
            ; (other factions brawling each other) is left alone to keep fighting. IsHostileToActor is
            ; the precise test; "currently swinging at the captive" (GetCombatTarget) catches anyone
            ; attacking them for non-faction reasons (crime/assault). We deliberately do NOT calm on
            ; bare IsInCombat — that would silence unrelated factions fighting each other.
            If a.IsHostileToActor(akVictim) || a.GetCombatTarget() == akVictim
                _PacifyActor(a, True)
                a.StopCombat()
                a.StopCombatAlarm()
                _AllyLink(a, akVictim)   ; ally-level so they don't re-aggro the prisoner (S397: recorded, undone at the end)
                a.EvaluatePackage()
                pacified += 1
            EndIf
        EndIf
        i += 1
    EndWhile
    _Log("[SNBaka] _PacifyNearbyHostiles: pacified " + pacified + " hostile(s) near " + akVictim.GetDisplayName())
EndFunction

; Keeps the victim downed for duration seconds after a violent action.
; Fires baka_opportunity so nearby NPCs (and SkyrimNet) can react and escalate.
; Recovery is skipped if combat starts or a stop is requested.
Function _RecoveryPeriod(Actor akVictim, Actor akWitness, Float duration)
    If !akVictim || akVictim.IsDead() || akVictim.IsInCombat()
        _Log("[SNBaka] _RecoveryPeriod: skipped for " + akVictim.GetDisplayName() + " (dead=" + akVictim.IsDead() + " inCombat=" + akVictim.IsInCombat() + ")")
        Return
    EndIf
    Bool victimIsPlayer = (akVictim == PlayerRef)
    _Log("[SNBaka] _RecoveryPeriod: victim=" + akVictim.GetDisplayName() + " isPlayer=" + victimIsPlayer + " duration=" + duration)
    If victimIsPlayer
        Game.DisablePlayerControls(True, True, False, False, True, False, False, False)
        ; (No SetDontMove on the player — it locked the camera. The NPC is ghosted so it can't
        ; shove the player, and the player isn't ghosted so they won't fall; no pin needed.)
    EndIf
    StorageUtil.SetStringValue(akVictim, "SNBaka.DownPose", "")   ; fresh down -> re-roll the pose
    _Bleedout(akVictim, akWitness)
    Utility.Wait(0.5)
    If !victimIsPlayer
        akVictim.SetRestrained(True)
        akVictim.SetDontMove(True)
        _Log("[SNBaka] _RecoveryPeriod: Restrained+DontMove set on NPC")
    EndIf
    Utility.Wait(0.3)
    If !victimIsPlayer
        ; REV-146a Task 11: the passive down-cue routes through the same
        ; audience router (the player is never the opportunity audience).
        Actor akOppAudience = _OpportunityAudience(akWitness, akVictim)
        If akOppAudience
            SkyrimNetApi.RegisterEvent("baka_opportunity", \
                akVictim.GetDisplayName() + " is helpless on the ground.", \
                akOppAudience, akVictim)
        EndIf
    EndIf
    ; Victim is in bleedout so IsDead()=True — _WaitOrAbort would abort on tick 1.
    ; Per design, the bleedout is the ONE thing that PERSISTS through combat: the downed
    ; loser stays helpless on the ground for the full window even if a fight breaks out
    ; around them (unlike the paired anim, which combat breaks).  So: plain timed wait,
    ; no combat early-exit.
    ; Real-clock elapsed, not a naive tick counter -- see _WaitOrAbort's comment. Without this, a
    ; "10 second" recovery hold (this is the path a player-as-victim struggle falls into when there's
    ; no real QTE contest to resolve it) could balloon under VM load the same way the QTE loops did.
    Float recStartRT = Utility.GetCurrentRealTime()
    Float recTick    = 0.5
    Float recDur     = duration - 0.5
    Float recHold    = 0.0
    While (Utility.GetCurrentRealTime() - recStartRT) < recDur
        Utility.Wait(recTick)
        recHold += recTick
        If recHold >= 3.0
            recHold = 0.0
            String rdp = StorageUtil.GetStringValue(akVictim, "SNBaka.DownPose", "")
            If rdp != "" && !victimIsPlayer
                Debug.SendAnimationEvent(akVictim, rdp)   ; hold the cached down pose
            EndIf
        EndIf
    EndWhile
    akVictim.SetRestrained(False)
    akVictim.SetDontMove(False)
    _Recover(akVictim)
    If victimIsPlayer
        Game.EnablePlayerControls()
        Debug.SendAnimationEvent(akVictim, "IdleForceDefaultState")
        _Log("[SNBaka] _RecoveryPeriod: player controls re-enabled")
    EndIf
    _Log("[SNBaka] _RecoveryPeriod: done for " + akVictim.GetDisplayName())
EndFunction

; Puts akVictim into the defeat down-pose. PURE ANIMATION — no Kill(), no vanilla bleedout,
; no Acheron, no HP manipulation, for EITHER player or NPC.
;
; The victim is held in place by the caller: DisablePlayerControls for the player (camera stays
; free — looking is left enabled), or SetRestrained+SetDontMove+pacify for NPCs. The Babo down
; idle is a cyclic 'b' animation, so it loops and holds the pose until _Recover stands them up
; with IdleForceDefaultState. With no AI/agency on the victim, escalation can still run on them.
; Weighted-random downed pose, for variety when no caller set _sDownPose. All options read as a
; collapse on the ground so they fit the pinned/restrained down state. KnockOut is a sequence whose
; Start transitions into a looping knocked-out pose; FaintF is female-only. Add Panting/Surrender to
; the pools if they read as ground poses in-game. (Outcome-specific poses: set _sDownPose before the
; ground window to force one — e.g. a brutal KO -> "BaboDefeatKnockOutStart".)
String Function _PickDownPose(Actor akVictim)
    Bool female = akVictim && _SexOf(akVictim) == 1
    ; Wire the pose to WHY they went down (their last Baka action). Unmapped motives -> random variety.
    ; (Choke already forces BaboFaintF via _sDownPose, which overrides this entirely.)
    String motive = StorageUtil.GetStringValue(akVictim, "SNBaka.LastAnim", "")
    If motive == "Struggle" || motive == "BackHugMolest" || motive == "ChokeHug"
        If female && motive == "ChokeHug"
            Return "BaboFaintF"               ; choked out -> faint
        EndIf
        Return "Babo_DefeatTraumaLie"         ; overpowered/grappled -> limp on the ground (STATIC: re-asserts cleanly, unlike the KnockOut sequence which restarts every re-assert and looks like it "rotates")
    ElseIf motive == "DrunkExploit" || motive == "DrugFood"
        Return "Babo_DefeatTraumaLie"         ; drunk/drugged -> limp on the ground
    EndIf
    Int r = Utility.RandomInt(1, 100)
    ; NOTE: only STATIC ground idles here. BaboDefeatKnockOutStart is a SEQUENCE — re-asserting it
    ; every few seconds restarts the sequence, which looks like the pose "rotating"/never settling.
    If female   ; female pool
        If r <= 40
            Return "BaboFaintF"
        EndIf
        Return "Babo_DefeatTraumaLie"
    EndIf
    ; male / other pool
    Return "Babo_DefeatTraumaLie"
EndFunction

Function _Bleedout(Actor akVictim, Actor akWitness)
    _Log("[SNBaka] _Bleedout: victim=" + akVictim.GetDisplayName() + " isPlayer=" + (akVictim == PlayerRef))
    ; Clear any looping paired animation still playing on the victim first.
    ; Without this, BaboBackHugMolestLoopF / Struggle loops etc. block the KnockDown event.
    Debug.SendAnimationEvent(akVictim, "IdleForceDefaultState")
    Utility.Wait(0.2)
    ; Same Babo down idle for BOTH player and NPC.
    String downAnim = _sDownPose
    If downAnim == ""
        ; Roll the random pose ONCE per down and cache it on the actor, so it can't visibly change
        ; if _Bleedout runs again (re-assert, or an Investigate/Inspect re-down) — it sticks for the
        ; whole downed state. The cache is cleared at the start of a fresh down (see below).
        downAnim = StorageUtil.GetStringValue(akVictim, "SNBaka.DownPose", "")
        If downAnim == ""
            downAnim = _PickDownPose(akVictim)   ; weighted variety; _sDownPose still overrides
        EndIf
    EndIf
    StorageUtil.SetStringValue(akVictim, "SNBaka.DownPose", downAnim)
    Debug.SendAnimationEvent(akVictim, downAnim)
    _Log("[SNBaka] _Bleedout: down pose = " + downAnim + " on " + akVictim.GetDisplayName())
    _sDownPose = ""
    _Log("[SNBaka] _Bleedout: bleedout triggered on " + akVictim.GetDisplayName())
    If bExpressionsEnabled
        _ApplyMoodExpression(akVictim, "pained")
    EndIf
EndFunction

; Recovers akVictim from the defeat down-pose placed by _Bleedout.
; Stands both player and NPC up with IdleForceDefaultState (no vanilla BleedoutStop, no Acheron).
; Only restores HP on an Essential NPC that was ever killed into bleedout (legacy guard).
; Caller must EnablePlayerControls after this for the player.
; Matching "stand up" transition for a known down pose, or "" if the pose is unrecognized/empty — the
; latter happens for a PURE Acheron-native combat defeat (no Baka QTE ever ran, so SNBaka.DownPose was
; never set), which is common and not an error. Global so Acheron's own _Recover can reuse the same
; mapping without a hard script reference (StorageUtil key only).
String Function _GetUpAnimFor(String downPose) Global
    If downPose == "Babo_DefeatTraumaLie"
        Return "Babo_DefeatTraumaStand"
    EndIf
    Return ""
EndFunction

; Borrowed from the Surrender mod's own proven technique (DBSurrenderActive.psc): while an actor is in
; OUR downed state, force them Essential — but ONLY if they weren't already Essential or Protected, and
; track that WE were the ones who did it, so recovery only ever undoes our own change, never someone
; else's existing protection. Confirmed real gap otherwise: nothing currently stops a downed/pinned
; victim from just dying to a stray follow-up hit while helpless, since restraining them (SetRestrained/
; SetDontMove) does nothing about incoming damage.
Function _ForceEssentialForDown(Actor ak, Bool abForce)
    If !ak
        Return
    EndIf
    ActorBase bse = ak.GetActorBase()
    If !bse
        Return
    EndIf
    If abForce
        ; NO forced protection anymore -- explicit spec change: a downed actor lives or dies by their
        ; own BASE flags. Base Essential/Protected keep their vanilla immunities; everyone else can be
        ; finished off while down by accumulated damage from anything (stray hits, fire, an NPC that
        ; keeps swinging), and a single PLAYER hit executes them outright (see OnPlayerHitActor).
        ; "It's life." The call sites are kept as the single policy point in case this changes again.
    Else
        If StorageUtil.GetIntValue(ak, "SNBaka.ProtectForcedByUs", 0) == 1
            bse.SetProtected(False)
            StorageUtil.SetIntValue(ak, "SNBaka.ProtectForcedByUs", 0)
            _Log("[SNBaka] _ForceEssentialForDown: restored non-Protected on " + ak.GetDisplayName())
        EndIf
        ; Backward-compat restores for state left by earlier builds of this guard: the brief
        ; Essential-forcing version, and the Ghost the bridge used to apply at down-time (the Ghost
        ; leak was a confirmed bug: permanently invulnerable player, unresolvable enemy combat).
        If StorageUtil.GetIntValue(ak, "SNBaka.EssentialForcedByUs", 0) == 1
            bse.SetEssential(False)
            StorageUtil.SetIntValue(ak, "SNBaka.EssentialForcedByUs", 0)
            _Log("[SNBaka] _ForceEssentialForDown: restored non-Essential on " + ak.GetDisplayName() + " (legacy build residue)")
        EndIf
        If StorageUtil.GetIntValue(ak, "SNAcheron.GhostForcedByUs", 0) == 1
            ak.SetGhost(False)
            StorageUtil.SetIntValue(ak, "SNAcheron.GhostForcedByUs", 0)
            _Log("[SNBaka] _ForceEssentialForDown: cleared legacy down-state Ghost on " + ak.GetDisplayName())
        EndIf
    EndIf
EndFunction

Function _Recover(Actor akVictim, Bool abFullRescue = True)
    _Log("[SNBaka] _Recover: victim=" + akVictim.GetDisplayName() + " isPlayer=" + (akVictim == PlayerRef))
    ; Force Essential FIRST, unconditionally, before checking/restoring health below. Every entry point
    ; we control (our own ground window, _CueDowned, RunConsequence) already forces this the moment
    ; something goes down — but _DispatchDownedAction's "external" branch (Stand Back / HelpUp / Escalate
    ; on a victim downed by something else entirely — SeverActions, vanilla combat, a mod with no Baka
    ; involvement) reaches this same function WITHOUT ever having forced it, on the assumption the actor
    ; was already protected somehow. A generic recruited follower usually isn't Essential by default, so
    ; that assumption killed one (confirmed: acting on a bleeding-out, non-Essential follower here left
    ; her with no safety net at all). _ForceEssentialForDown no-ops if already Essential/Protected, so
    ; this is safe to call unconditionally regardless of which path got here.
    _ForceEssentialForDown(akVictim, True)
    ; Restore health FIRST, while still Essential (ours or their own) — only THEN clear our forced flag.
    ; Reversing this order would mean an actor we made Essential, sitting at ~0 health from being down,
    ; could actually die the instant we un-flag them, before ever getting the health restored below.
    If akVictim.IsEssential() && akVictim.IsDead()
        ; (NPC only) restore HP if an Essential NPC was ever killed into bleedout.
        akVictim.RestoreActorValue("Health", 1000.0)
        Utility.Wait(0.1)
    EndIf
    _ForceEssentialForDown(akVictim, False)
    ; Play a stand-up transition first — IdleForceDefaultState alone just snaps the animation graph to
    ; idle with no visible transition, which is what made every recovery look instant/wrong. Use the
    ; exact matching clip when we know the down pose (Babo_DefeatTraumaLie -> ...Stand); otherwise fall
    ; back to "staggerStart" (the same generic get-up-with-a-stagger event already used by the "Stand
    ; Back" outcome elsewhere in this file) rather than nothing at all — this covers a pure Acheron-
    ; native combat defeat, where SNBaka.DownPose was never set because no Baka QTE ever ran. Still send
    ; IdleForceDefaultState afterward regardless, as the final safety net guaranteeing a clean state even
    ; if the transition doesn't fully resolve on its own.
    String downPose  = StorageUtil.GetStringValue(akVictim, "SNBaka.DownPose", "")
    String getUpAnim = _GetUpAnimFor(downPose)
    If getUpAnim == ""
        getUpAnim = "staggerStart"
    EndIf
    Debug.SendAnimationEvent(akVictim, getUpAnim)
    Utility.Wait(1.0)
    _Log("[SNBaka] _Recover: played get-up transition " + getUpAnim + " for down pose '" + downPose + "'")
    StorageUtil.SetStringValue(akVictim, "SNBaka.DownPose", "")
    ; Stand back up — same for player and NPC now (no vanilla BleedoutStop, no Acheron).
    Debug.SendAnimationEvent(akVictim, "IdleForceDefaultState")
    _Log("[SNBaka] _Recover: stand-up sent to " + akVictim.GetDisplayName())
    If bExpressionsEnabled
        _ClearExpression(akVictim)
    EndIf
    ; This is the ONLY stand-up path that didn't also clear Acheron's hold flag — every other
    ; resolution (Escalate, HelpUp, Release, SellToSlavery) does. Without this, an Acheron-initiated
    ; combat defeat that resolves via passive window-timeout (nobody escalated/helped in time)
    ; left SNAcheron.Held stuck at 1 forever: the victim visibly stands up, but every downed-state
    ; check (_IsDownedAny, eligibility, etc.) kept reading them as still down, since the bridge's
    ; own polling loop is what would normally clear it on an existing save it may never run again.
    _ClearAcheronHold(akVictim, abFullRescue)
EndFunction

Function _StartTears(Actor akVictim)
    If _bDTNoTears && _bDTApproachRun   ; S494k
        Debug.Trace("[SNBaka][DT] tears skipped: the approach's target has CNC / Submissive -- S494k")
        Return
    EndIf
    If !bAnimatedTearsEnabled || !akVictim
        _Log("[SNBaka] _StartTears: GATED — enabled=" + bAnimatedTearsEnabled + " victim=" + akVictim)
        Return
    EndIf
    ; Setup() does NOT run on every load (its OnPlayerLoadGame doesn't fire on a Quest
    ; script), so TearSpell can be None here.  Resolve it LAZILY, where it's actually
    ; used, with the CONFIRMED-correct id 0x802 = zzNPCTearsTestApplySelf in
    ; EmoTears4NPCs.esp.  (The old wrong 0x322E was a visual-frame effect, not a spell.)
    If !TearSpell && !_tearsTried   ; S381 AE10: once per load, only when the plugin is installed
        _tearsTried = True
        If Game.IsPluginInstalled("EmoTears4NPCs.esp")
            TearSpell = Game.GetFormFromFile(0x000802, "EmoTears4NPCs.esp") as Spell
        EndIf
        _Log("[SNBaka] _StartTears: lazy-resolved TearSpell=" + TearSpell)
    EndIf
    If !TearSpell || _SexOf(akVictim) != 1
        _Log("[SNBaka] _StartTears: GATED — TearSpell=" + TearSpell + " female=" + (_SexOf(akVictim) == 1) + " for " + akVictim.GetDisplayName())
        Return
    EndIf
    ; The EmoTears apply spell TOGGLES the tear ability, and _StartTears is called
    ; ~23 times across a scene — casting it an even number of times toggles tears
    ; back OFF ("works sometimes").  So cast ONLY when tears aren't already on, and
    ; cast one-arg exactly like the proven ExtraActions implementation.
    ; (No GetFormFromFile here — that wrong-ID lookup is what kept nulling the spell.)
    Int tearsOn = StorageUtil.GetIntValue(akVictim, "SNBaka.TearsOn", 0)
    If tearsOn == 0
        _TearVictim = akVictim
        TearSpell.Cast(akVictim)
        StorageUtil.SetIntValue(akVictim, "SNBaka.TearsOn", 1)
        _Log("[SNBaka] _StartTears: CAST tears on " + akVictim.GetDisplayName())
    Else
        _Log("[SNBaka] _StartTears: SKIPPED " + akVictim.GetDisplayName() + " — SNBaka.TearsOn already 1 (stuck flag? prior scene didn't _StopTears)")
    EndIf
    ; Out-of-sex crying shows a sad face; during sex the afraid/pained/angry cycle owns the face.
    If bExpressionsEnabled && !IsInSexAnimation(akVictim)
        _ApplyMoodExpression(akVictim, "sad")
    EndIf
EndFunction

Function _StopTears(Actor akVictim)
    If _TearVictim == akVictim
        _TearVictim = None
    EndIf
    ; Toggle the tears back off if we turned them on, so each scene starts clean.
    If akVictim && TearSpell && StorageUtil.GetIntValue(akVictim, "SNBaka.TearsOn", 0) == 1
        TearSpell.Cast(akVictim)
        StorageUtil.SetIntValue(akVictim, "SNBaka.TearsOn", 0)
    EndIf
    If bExpressionsEnabled && akVictim
        _ClearExpression(akVictim)
    EndIf
EndFunction

; Affectionate interactions must never show a partner still crying from an earlier forced/sex
; scene. Wipe BOTH tear systems on each actor: the EmoTears spell + expression (_StopTears) AND
; the durable SlaveTats face overlay (zero the heat so the fade timer can't re-apply, then
; ClearFaceMarks). Female-only guards inside the callees make this a no-op on males.
Function _ClearTearsForAffection(Actor akA, Actor akB)
    _ClearActorTears(akA)
    _ClearActorTears(akB)
EndFunction

Function _ClearActorTears(Actor ak)
    If !ak
        Return
    EndIf
    _StopTears(ak)
    StorageUtil.SetIntValue(ak, "SkyrimNetSDB.TearHeat", 0)
    ClearFaceMarks(ak)
EndFunction

; Second tears method — the one that actually survives a SexLab scene.
; _StartTears uses the EmoTears apply-spell, an MFG/animated facial effect that
; SexLab's per-stage expression system resets mid-scene (why tears "don't show"
; during sex).  A SlaveTats Face overlay is a NiOverride SKIN TEXTURE, not an MFG
; morph, so it rides on top of whatever expression SexLab forces and stays visible
; for the whole scene.  Reuses the existing face-mark assets + fade/cleanup
; (SpankedActors formlist, SpankTatFadeRate), and floors TearHeat at one intensity
; step so the streak is visible even with no prior spanks.
Function _ApplySexTears(Actor akVictim)
    If _bDTNoTears && _bDTApproachRun   ; S494k
        Return
    EndIf
    If !bAnimatedTearsEnabled || !akVictim || _SexOf(akVictim) != 1
        Return
    EndIf
    Int heat = StorageUtil.GetIntValue(akVictim, "SkyrimNetSDB.TearHeat", 0)
    If heat < SpankTatIntensity
        heat = SpankTatIntensity
        StorageUtil.SetIntValue(akVictim, "SkyrimNetSDB.TearHeat", heat)
    EndIf
    StorageUtil.SetFloatValue(akVictim, "DeD.Spank.TearT", Utility.GetCurrentGameTime())    ; S417
    UpdateFaceMarks(akVictim, heat)
    StorageUtil.FormListAdd(Self, "SkyrimNetSDB.SpankedActors", akVictim, False)
    _Log("[SNBaka] _ApplySexTears: SlaveTats tear overlay (heat=" + heat + ") on " + akVictim.GetDisplayName())
    ; NOTE: facial expressions during sex are left to SexLab's own per-stage expression system —
    ; we don't fight it.  Only the tear OVERLAY (above) is ours during sex.
EndFunction

; ===================== Facial expressions =====================
; Morph presets baked from "Additional Expressions Project" (PoserHotKeys FaceData), applied through
; MfgFix's MfgConsoleFunc.  Modes: 0=phoneme, 1=modifier, 2=expression(id,strength), -1=reset phon/mod.
; ResetPhonemeModifier does NOT clear the expression channel, so _ClearExpression also zeroes expression.
; Moods: happy, angry, afraid, sad, pained, surprised, confused.
; Apply one MFG value scaled by fExpressionIntensity (0.0-1.0).  Keeps the AEP proportions but
; dials the whole face down so it isn't maxed/exaggerated.  Clamped to 0-100.
Function _mfgX(Actor akActor, Int mode, Int id, Int base)
    Float s = fExpressionIntensity
    If s < 0.0
        s = 0.0
    ElseIf s > 1.0
        s = 1.0
    EndIf
    Int v = (base * s) as Int
    MfgConsoleFunc.SetPhonemeModifier(akActor, mode, id, v)
EndFunction

Function _ApplyMoodExpression(Actor akActor, String mood)
    If !akActor
        Return
    EndIf
    If _bDTNoTears && _bDTApproachRun && (mood == "Sad" || mood == "Fear")   ; S494k
        Debug.Trace("[SNBaka][DT] " + mood + " face skipped: the approach's target has CNC / Submissive -- S494k")
        Return
    EndIf
    ; MFG face-morph expressions only work on humanoid face rigs — creatures (wolves, trolls, spiders,
    ; etc.) don't have MFG-compatible faces at all. Fixed here rather than only in Express_Execute since
    ; this is called directly from several narrative beats too (_Bleedout, Struggle_Execute) that could
    ; target a downed/struggling creature victim.
    If _IsCreatureActor(akActor)
        Return
    EndIf
    MfgConsoleFunc.ResetPhonemeModifier(akActor)
    If mood == "happy"
        _mfgX(akActor, 2, 2, 40)
        _mfgX(akActor, 1, 3, 50)
    ElseIf mood == "angry"
        _mfgX(akActor, 2, 0, 100)
        _mfgX(akActor, 1, 5, 50)
        _mfgX(akActor, 1, 6, 40)
    ElseIf mood == "afraid"
        _mfgX(akActor, 2, 1, 100)
        _mfgX(akActor, 0, 6, 100)
        _mfgX(akActor, 0, 7, 100)
        _mfgX(akActor, 0, 14, 70)
    ElseIf mood == "sad"
        _mfgX(akActor, 2, 11, 100)
        _mfgX(akActor, 0, 2, 50)
        _mfgX(akActor, 0, 3, 30)
        _mfgX(akActor, 0, 4, 50)
        _mfgX(akActor, 0, 5, 50)
        _mfgX(akActor, 0, 8, 90)
    ElseIf mood == "pained"
        _mfgX(akActor, 2, 8, 100)
        _mfgX(akActor, 0, 0, 50)
        _mfgX(akActor, 0, 1, 50)
        _mfgX(akActor, 0, 2, 100)
        _mfgX(akActor, 0, 3, 100)
        _mfgX(akActor, 0, 4, 100)
        _mfgX(akActor, 0, 5, 100)
        _mfgX(akActor, 0, 15, 60)
        _mfgX(akActor, 1, 0, 70)
        _mfgX(akActor, 1, 1, 70)
    ElseIf mood == "surprised"
        _mfgX(akActor, 2, 4, 100)
        _mfgX(akActor, 0, 14, 100)
        _mfgX(akActor, 0, 15, 50)
    ElseIf mood == "confused"
        _mfgX(akActor, 2, 5, 100)
    Else
        _Log("[SNBaka] _ApplyMoodExpression: unknown mood '" + mood + "'")
        Return
    EndIf
    _Log("[SNBaka] _ApplyMoodExpression: " + mood + " on " + akActor.GetDisplayName() + " (intensity " + fExpressionIntensity + ")")
EndFunction

Function _ClearExpression(Actor akActor)
    If !akActor
        Return
    EndIf
    MfgConsoleFunc.ResetPhonemeModifier(akActor)   ; clears phonemes + modifiers
    MfgConsoleFunc.SetPhonemeModifier(akActor, 2, 0, 0)  ; expression channel off
EndFunction

; LLM-triggered: apply a mood, hold ~6s, then clear.  A per-actor sequence counter means a newer
; expression (or a fresh trigger) won't be wiped early by an older hold's timer.
Function _HoldMoodExpression(Actor akActor, String mood)
    If !bExpressionsEnabled || !akActor
        Return
    EndIf
    _ApplyMoodExpression(akActor, mood)
    Int seq = StorageUtil.GetIntValue(akActor, "SNBaka.ExprSeq", 0) + 1
    StorageUtil.SetIntValue(akActor, "SNBaka.ExprSeq", seq)
    Utility.Wait(6.0)
    If StorageUtil.GetIntValue(akActor, "SNBaka.ExprSeq", 0) == seq
        _ClearExpression(akActor)
    EndIf
EndFunction

; --- SkyrimNet expression action (speaker emotes; target is ignored) ---
; Single parameterized action replacing the old one-yaml-per-mood set (happy/angry/afraid/sad/
; pained/surprised/confused). _ApplyMoodExpression silently no-ops on an unrecognized mood string.
Function Express_Execute(Actor akInitiator, Actor akTarget, String mood)
    _ActionLaneFire(akInitiator, akTarget, "Express") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)
    _Log("[SNBakaACT] Express ENTER mood=" + mood)
    ; Same class of gap fixed in _PlaySoloHold: a bare facial expression is otherwise LLM-invisible --
    ; nothing ever told SkyrimNet this happened. Solo (matches the doc comment: "target is ignored").
    If akInitiator && bExpressionsEnabled
        SkyrimNetApi.RegisterEvent("baka_pose", \
            akInitiator.GetDisplayName() + "'s face shows " + mood + ".", akInitiator, None)
    EndIf
    _HoldMoodExpression(akInitiator, mood)
EndFunction


; --- PlayPairedLoopAnim ---
; Start → Loop → Cleanup. A1 is the initiator, A2 is the target.
;
; sResistA1/A2 : animation played on A1/A2 during the resist window.
;   Defaults to the generic Babo_DefeatResist struggle loop.
;   Pass action-specific resist anims (e.g. SLAPForcedKiss01_A1_Resist)
;   when the animation set has its own resist pair.
; sStopA1/A2   : animation played when the player successfully escapes.
;   Defaults to Babo_DefeatResist_A1/A2_S2 (the break-free animation).
Function PlayPairedLoopAnim(Actor akA1, Actor akA2, \
        Float xLocal, Float yLocal, Float rotOffset, \
        String startA1, String startA2, \
        String loopA1,  String loopA2, \
        Float startWait, Float loopDur, \
        Bool bResistable = False, \
        String sResistA1 = "Babo_DefeatResist_A1_S1", \
        String sResistA2 = "Babo_DefeatResist_A2_S1", \
        String sStopA1   = "Babo_DefeatResist_A1_S2", \
        String sStopA2   = "Babo_DefeatResist_A2_S2", \
        Actor akImpactActor = None, \
        Bool bDisableCollision = True, \
        Bool bRefreshLoop = False)

    Bool a1IsPlayer = (akA1 == PlayerRef)
    Bool a2IsPlayer = (akA2 == PlayerRef)

    If a1IsPlayer || a2IsPlayer
        Game.DisablePlayerControls(True, True, False, False, True, False, False, False)
        ; (No SetDontMove on the player — it locked the camera. The NPC is ghosted so it can't
        ; shove the player, and the player isn't ghosted so they won't fall; no pin needed.)
    EndIf

    ObjectReference marker1 = None
    ObjectReference marker2 = None
    If XMarkerBase
        marker1 = akA2.PlaceAtMe(XMarkerBase, 1, False, False)
        marker2 = akA2.PlaceAtMe(XMarkerBase, 1, False, False)
    EndIf

    ; New model: attacker is the origin, NPC attacker teleports onto the victim, victim placed at the
    ; (xLocal=R/L, yLocal=F/B, rotOffset) offset; player never teleported; hard AI stop + pin. See _SetupPair.
    ; sFn = the start-anim name; it is ALSO the SNBaka_Offsets.ini key for this anim's offsets.
    _SetupPair(akA1, akA2, xLocal, yLocal, rotOffset, bDisableCollision, marker1, marker2, startA1)
    Debug.SendAnimationEvent(akA1, startA1)
    Debug.SendAnimationEvent(akA2, startA2)
    Bool aborted = _WaitOrAbort(akA1, akA2, startWait, 0.25)

    If !aborted && akImpactActor != None
        PlaySmackSound(akImpactActor)
    EndIf

    If !aborted
        If loopA1 != ""
            Debug.SendAnimationEvent(akA1, loopA1)
        EndIf
        If loopA2 != ""
            Debug.SendAnimationEvent(akA2, loopA2)
        EndIf

        ; The pose to RE-ASSERT during waits/QTE so an actor that drifts off snaps back: the loop anim
        ; if there is one, else the START anim. Grab-hold (BackHugMolest) passes EMPTY loops — it's a
        ; FNIS sequence that auto-chains from its START, so we must re-assert the START (re-sending the
        ; loop event kicks it out). Without this, grab-hold had nothing to re-assert and the NPC froze.
        String holdA1 = loopA1
        If holdA1 == ""
            holdA1 = startA1
        EndIf
        String holdA2 = loopA2
        If holdA2 == ""
            holdA2 = startA2
        EndIf

        If bResistable && bResistEnabled && (a1IsPlayer || a2IsPlayer)
            SkyrimNetApi.RegisterEvent("baka_resist_start", \
                akA2.GetDisplayName() + " struggles to break free from " + akA1.GetDisplayName() + ".", \
                akA1, akA2)

            Bool escaped = _PollResist(akA1, akA2, loopDur, sResistA1, sResistA2, holdA1, holdA2)
            _Log("[SNBaka] LoopAnim: _PollResist done. escaped=" + escaped + " _bQTEDefeated=" + _bQTEDefeated)
            If escaped && _bDTSeize && _bDTApproachRun && !_bDTAnswered   ; S494k (the user's test: Saadia escaped a grab, the approach went on)
                Debug.Trace("[SNBaka][DT] approach seize escaped inside the method (LoopAnim) -> escaped -- S494k")
                _DTAnswerNow(akA1, "escaped")
            EndIf

            If escaped
                Debug.SendAnimationEvent(akA1, sStopA1)
                Debug.SendAnimationEvent(akA2, sStopA2)
                SkyrimNetApi.RegisterEvent("baka_resist_success", \
                    akA2.GetDisplayName() + " breaks free from " + akA1.GetDisplayName() + ".", \
                    akA1, akA2)
                _OnVictimWon(akA2, akA1)
                Utility.Wait(1.5)
            ElseIf !_bQTEDefeated && !_ShouldAbort(akA1, akA2)
                _WaitOrAbort(akA1, akA2, loopDur * 0.4)
            EndIf
        ElseIf bResistable
            ; NPC-vs-NPC resistable loop (e.g. BackHugMolest): play the loop out, THEN resolve like
            ; the staged scenes — so it never just ends with no finish. Victim escapes -> break-free
            ; anim; attacker wins -> flag defeat so the caller runs the ground/escalation window.
            _bAELVictimEscaped = (Utility.RandomFloat(0.0, 99.9) < _ScaledEscapeChance(akA1, akA2, fNPCEscapeChance))   ; S453
            _HoldAnim(akA1, akA2, holdA1, holdA2, loopDur)
            If !_ShouldAbort(akA1, akA2)
                If _bAELVictimEscaped
                    Debug.SendAnimationEvent(akA1, sStopA1)
                    Debug.SendAnimationEvent(akA2, sStopA2)
                    _WaitOrAbort(akA1, akA2, 1.5)
                Else
                    _bQTEDefeated = True   ; caller's If _bQTEDefeated -> DefeatGroundWindow
                EndIf
            EndIf
        Else
            ; Non-resistable: FREEZE both actors on the pose for the full duration — re-asserted each
            ; tick so a short/one-shot clip or an idle replacer can't drop them out. (Re-assert is now
            ; the default; the bRefreshLoop flag is kept only for call-site compatibility.)
            _HoldAnim(akA1, akA2, holdA1, holdA2, loopDur)
        EndIf
    EndIf

    _CleanupPair(akA1, akA2, marker1, marker2, a1IsPlayer || a2IsPlayer, _bQTEDefeated)
EndFunction

; --- PlayPairedSimpleAnim ---
; Single animation with no explicit loop event. Duration is the total hold time.
; If bResistable, substitutes Babo_DefeatResist_A1/A2_S1 for the resist window.
; On escape → S2 cleanup. On fail → plays original anim for remaining time.
Function PlayPairedSimpleAnim(Actor akA1, Actor akA2, \
        Float xLocal, Float yLocal, Float rotOffset, \
        String animA1, String animA2, Float duration, \
        Bool bResistable = False, \
        Bool bDisableCollision = True, \
        Bool abMoanAtMid = False)

    Bool a1IsPlayer = (akA1 == PlayerRef)
    Bool a2IsPlayer = (akA2 == PlayerRef)

    If a1IsPlayer || a2IsPlayer
        Game.DisablePlayerControls(True, True, False, False, True, False, False, False)
        ; (No SetDontMove on the player — it locked the camera. The NPC is ghosted so it can't
        ; shove the player, and the player isn't ghosted so they won't fall; no pin needed.)
    EndIf

    ObjectReference marker1 = None
    ObjectReference marker2 = None
    If XMarkerBase
        marker1 = akA2.PlaceAtMe(XMarkerBase, 1, False, False)
        marker2 = akA2.PlaceAtMe(XMarkerBase, 1, False, False)
    EndIf

    ; New attacker-anchored placement + hard AI stop + pin (see _SetupPair). animA1 = the SNBaka_Offsets.ini key.
    _SetupPair(akA1, akA2, xLocal, yLocal, rotOffset, bDisableCollision, marker1, marker2, animA1)
    Debug.SendAnimationEvent(akA1, animA1)
    Debug.SendAnimationEvent(akA2, animA2)

    If bResistable && bResistEnabled && (a1IsPlayer || a2IsPlayer)
        SkyrimNetApi.RegisterEvent("baka_resist_start", \
            akA2.GetDisplayName() + " struggles to break free from " + akA1.GetDisplayName() + ".", \
            akA1, akA2)

        Bool escaped = _PollResist(akA1, akA2, duration, "Babo_DefeatResist_A1_S1", "Babo_DefeatResist_A2_S1", animA1, animA2)
        _Log("[SNBaka] SimpleAnim: _PollResist done. escaped=" + escaped + " _bQTEDefeated=" + _bQTEDefeated)
        If escaped && _bDTSeize && _bDTApproachRun && !_bDTAnswered   ; S494k (the user's test: Saadia escaped a grab, the approach went on)
            Debug.Trace("[SNBaka][DT] approach seize escaped inside the method (SimpleAnim) -> escaped -- S494k")
            _DTAnswerNow(akA1, "escaped")
        EndIf

        If escaped
            Debug.SendAnimationEvent(akA1, "Babo_DefeatResist_A1_S2")
            Debug.SendAnimationEvent(akA2, "Babo_DefeatResist_A2_S2")
            SkyrimNetApi.RegisterEvent("baka_resist_success", \
                akA2.GetDisplayName() + " breaks free from " + akA1.GetDisplayName() + ".", \
                akA1, akA2)
            _OnVictimWon(akA2, akA1)
            Utility.Wait(1.0)
        ElseIf !_bQTEDefeated && !_ShouldAbort(akA1, akA2)
            _WaitOrAbort(akA1, akA2, duration * 0.5)
        EndIf
    ElseIf abMoanAtMid
        ; Play the moan ~halfway through (near the Babo impact); freeze the pose either side.
        Float half = duration * 0.5
        If !_HoldAnim(akA1, akA2, animA1, animA2, half)
            _PlaySpankMoanOnly(akA2)
            _HoldAnim(akA1, akA2, animA1, animA2, duration - half)
        EndIf
    ElseIf bResistable
        ; The resistable branch above is skipped whenever bResistEnabled is off (or neither actor is
        ; the player) -- confirmed live gap: Subdue used this path with bResistEnabled off and just
        ; held the pose, leaving _bQTEDefeated/_bAELVictimEscaped BOTH False forever, so no caller's
        ; win/lose check ever fired either way. PlayPairedSequence's own no-QTE fallback already
        ; resolves a winner via fNPCEscapeChance instead of leaving it ambiguous -- mirror that here.
        If !_HoldAnim(akA1, akA2, animA1, animA2, duration)
            If Utility.RandomFloat(0.0, 99.9) < _ScaledEscapeChance(akA1, akA2, fNPCEscapeChance)   ; S453
                ; Set the escape flag too (PlayPairedSequence's fallback already does) -- without it
                ; the caller's outcome branch reads this break-free as "attacker won" and runs
                ; _RecoveryPeriod on the escapee, and the escape tail below never releases them.
                _bAELVictimEscaped = True
                Debug.SendAnimationEvent(akA1, "Babo_DefeatResist_A1_S2")
                Debug.SendAnimationEvent(akA2, "Babo_DefeatResist_A2_S2")
                SkyrimNetApi.RegisterEvent("baka_resist_success", \
                    akA2.GetDisplayName() + " breaks free from " + akA1.GetDisplayName() + ".", \
                    akA1, akA2)
                _OnVictimWon(akA2, akA1)
            Else
                _bQTEDefeated = True
            EndIf
        EndIf
    Else
        ; Freeze both actors on the pose for the whole duration (re-asserted each tick).
        _HoldAnim(akA1, akA2, animA1, animA2, duration)
    EndIf

    ; _CleanupPair clears _bMidCombatGrappleActive -- capture it first for the escape tail below.
    Bool simpleWasMidCombat = _bMidCombatGrappleActive
    _CleanupPair(akA1, akA2, marker1, marker2, a1IsPlayer || a2IsPlayer, _bQTEDefeated)
    ; MISSING ESCAPE TAIL (confirmed live: "actor stuck non-aggressive and nothing targeted her") --
    ; PlayPairedSequence ends a victim escape with _PostEscapeGrace, the ONE place the Acheron
    ; native two-way pacify _SetupPair put on an NPC victim (keyword-backed state only Acheron's own
    ; API can remove) is released for a winner. This runner never did, so every simple-anim escapee
    ; (Subdue) kept "ignoring & ignored by combat" FOREVER. Mid-combat grapple: skip the mercy
    ; window (an escaped enemy resumes the fight immediately, no 5s untouchable beat) but the pacify
    ; still must end -- release it directly.
    If _bAELVictimEscaped
        If simpleWasMidCombat
            _ReleaseAcheronPacify(akA2)
        Else
            _PostEscapeGrace(akA2)
        EndIf
    EndIf
EndFunction

; --- PlayPairedSequence ---
; Multi-stage: animsA1[i] / animsA2[i] in order, each held stageTimer seconds.
;
; If bResistable and player is A2:
;   A2 holds Babo_DefeatResist_A2_S1 throughout (the struggle loop).
;   A1 still advances through each stage animation normally.
;   Player can escape at any point during any stage.
;   This allows the NPC to visually escalate while the player fights back.
; Confirmed in live testing: a completely unrelated mod (SkyrimNet_PairedAnimations) can have the
; player's OWN follower "ExecuteTarget" (a scripted kill-move) the player mid-struggle, because that
; mod's eligibility check never considers allegiance at all — any actor is "eligible" against any
; target. We can't fix another mod's code from here, but AddPackageOverride's priority-100 hold already
; blocks every OTHER package/AI-driven behavior from being assigned to an actor while it's active — so
; forcing that same hold onto nearby teammates for the duration of OUR OWN scenes should keep them from
; being hijacked into a kill-scene package by anything else, regardless of what that other mod's
; eligibility logic does or doesn't check.
; akAggressor: the OTHER member of THIS pair (the attacker/creature) — excluded from the sweep below
; (it's handled separately by _SetupPair), never touched otherwise.
; Every OTHER nearby actor (any NPC or creature, ally or hostile, human or beast) is held off combat
; for the duration -- a "cloak of calm" so the pair is effectively ignored by anyone not actually
; involved, without literally turning them invisible. The player is the sole exception: never held,
; always free to interject or be interjected upon. Any hit that DOES land despite this (the player,
; or anything that slips past) still aborts the struggle/scene as normal -- this only stops OTHER
; actors from choosing to start something, it doesn't make the pair invulnerable.
; [REV-161 PR#2 fold (6) - Oldcustard credit, by-concept] THREATS-ONLY MODE:
; abFull=True (the default, the historic behavior) freezes every bystander in
; range; abFull=False holds ONLY actors actually hostile to the pair -- the
; full freeze stopped unrelated NPCs mid-life across the loaded area in
; NPC-grapples and creature struggles. Threaded threats-only through the
; struggle/QTE hold sites; release calls are unaffected (releasing a
; never-held actor is a no-op).
; [REV-177 item 3 - Oldcustard credit, issue #2: targeted-threat hold]
; True only for an actor that is an actual threat TO THE VICTIM (akCenter):
; locked onto them, or hostile with no current target (lock just cleared).
; Player teammates are never threats here -- the old fold's "hostile to the
; aggressor" half matched EVERY follower fighting the aggressor (the abFull=False
; fold diverged from the PR's intent: whole-party DoNothing freeze on every
; NPC-only grab). A teammate flag alone is unreliable (SeverActions-managed
; followers), so the combat-target test carries the decision instead.
Bool Function _IsTargetedThreat(Actor a, Actor akCenter)
    If a.IsPlayerTeammate()
        Return False
    EndIf
    Actor tgt = a.GetCombatTarget()
    Return tgt == akCenter || (!tgt && a.IsHostileToActor(akCenter))   ; locked on, or lock just cleared
EndFunction

Function _ProtectNearbyAllies(Actor akCenter, Actor akAggressor, Bool abHold, Bool abFull = True)
    If !akCenter
        Return
    EndIf
    ; LOADED-AREA enumeration (po3), same fix as the creature/companion scans: the old single-cell
    ; sweep + single-closest supplement missed everything registered in a linked cell — confirmed
    ; live yet again with giants aggroing straight through a "protected" QTE from the next cell over.
    ; Hold is radius-capped so a whole loaded exterior doesn't get frozen; RELEASE is uncapped so a
    ; held actor can never be stranded in DoNothing by positional drift (releasing a never-held actor
    ; is a no-op).
    Actor[] loaded = PO3_SKSEFunctions.GetActorsByProcessingLevel(0)
    Int held = 0
    Int i = 0
    While i < loaded.Length
        Actor a = loaded[i]
        If a && a != akCenter && a != akAggressor && a != PlayerRef && !a.IsDead() && (!abHold || a.GetDistance(akCenter) <= 3000.0) && (!abHold || abFull || _IsTargetedThreat(a, akCenter))
            _HoldActorAI(a, abHold)
            ; Deliberately NO calm/pacify on bystanders — a cloak here stopped UNRELATED fights nearby
            ; (correct objection from testing). The victim-side calm in _ProtectVictimTargeting is what
            ; makes attackers drop the pair (SL Defeat / Surrender pattern: the calm goes ON the fallen
            ; actor, and combat AI treats a calmed actor as an invalid target). Once an attacker loses
            ; its only target and exits combat, THIS hold is what keeps it from wandering back in
            ; (package overrides can't grip an actor still in combat — combat AI outranks packages).
            If abHold
                held += 1
                ; (No per-actor trace — a den's worth of Debug.Trace lines per hold, each recomputing
                ; hostility/distance just for the log, was real VM load on an already-starved setup.
                ; The summary below says how many; _PacifyActor still traces the transitions.)
            EndIf
        EndIf
        i += 1
    EndWhile
    If abHold
        _Log("[SNBaka] _ProtectNearbyAllies: " + held + " actor(s) held+calmed around " + akCenter.GetDisplayName())
    Else
        _Log("[SNBaka] _ProtectNearbyAllies: released holds/calms around " + akCenter.GetDisplayName())
    EndIf
EndFunction

; ============================================================
; S453: the struggle game and level scaling
;   SNBaka.StruggleMode (global int): 0 Auto (the button mash on a gamepad or VR, else the flash game), 1 the flash game,
;   2 the button mash (DeDService's native game: alternate LT / RT, or A / D; the Shattered Chains HUD by the
;   StruggleLab author, used with their permission). SNBaka.StruggleLevelScale (global float, percent, 0 = off,
;   default 100): how much a level gap moves the struggle - the curve is StruggleLab's (a gap of 50 levels = full).
; ============================================================
Int _iMashToken = 0

; the level gap that works against the side the player plays (or, NPC on NPC, against the victim): positive = a stronger
; opponent. The player holding someone: the victim's level minus the player's; otherwise the attacker's minus the victim's.
Int Function _StruggleLevelDelta(Actor akA1, Actor akA2)
    If !akA1 || !akA2
        Return 0
    EndIf
    Int l1 = akA1.GetLevel()
    Int l2 = akA2.GetLevel()
    If l1 <= 0 || l2 <= 0
        Return 0
    EndIf
    If akA1 == PlayerRef
        Return l2 - l1
    EndIf
    Return l1 - l2
EndFunction

Float Function _StruggleLevelStrength()
    Float sc = StorageUtil.GetFloatValue(None, "SNBaka.StruggleLevelScale", 100.0)
    If sc < 0.0
        sc = 0.0
    ElseIf sc > 200.0
        sc = 200.0
    EndIf
    Return sc / 100.0
EndFunction

; StruggleLab's curve: 0 at no gap, 1 at a gap of 50 levels, about half at 10
Float Function _StruggleCurve(Int aiDelta)
    If aiDelta <= 0
        Return 0.0
    EndIf
    Float x = aiDelta as Float
    Float p = (x / (x + 15.0)) * (1.0 + 15.0 / 50.0)
    If p > 1.0
        p = 1.0
    EndIf
    Return p
EndFunction

; the flash game's difficulty (higher = easier): a stronger opponent pulls it toward 25, a weaker one adds half a point
; per level (to 95 at most). A setting already at or below 25 is never made harder.
Float Function _ScaledFlashDifficulty(Actor akA1, Actor akA2, Float afBase)
    Float st = _StruggleLevelStrength()
    Int d = _StruggleLevelDelta(akA1, akA2)
    Float out = afBase
    If st > 0.0 && d > 0 && afBase > 25.0
        Float p = _StruggleCurve(d) * st
        If p > 1.0
            p = 1.0
        EndIf
        out = afBase - (afBase - 25.0) * p
    ElseIf st > 0.0 && d < 0
        out = afBase + (-d) * 0.5 * st
        If out > 95.0
            out = 95.0
        EndIf
        If out < afBase
            out = afBase
        EndIf
    EndIf
    Debug.Trace("[SNBaka] struggle level scaling (flash game): gap " + d + ", strength " + st + ", difficulty " + afBase + " -> " + out + " -- S453")
    Return out
EndFunction

; an NPC victim's escape chance: a stronger attacker cuts it by up to three quarters, a weaker one adds half a point per
; level (to 95 at most)
Float Function _ScaledEscapeChance(Actor akA1, Actor akA2, Float afChance)
    Float st = _StruggleLevelStrength()
    Int d = _StruggleLevelDelta(akA1, akA2)
    Float out = afChance
    If st > 0.0 && d > 0
        Float p = _StruggleCurve(d) * st
        If p > 1.0
            p = 1.0
        EndIf
        out = afChance * (1.0 - 0.75 * p)
    ElseIf st > 0.0 && d < 0 && afChance < 95.0
        out = afChance + (-d) * 0.5 * st
        If out > 95.0
            out = 95.0
        EndIf
    EndIf
    Debug.Trace("[SNBaka] struggle level scaling (NPC roll): " + akA2.GetDisplayName() + " vs " + akA1.GetDisplayName() + ", gap " + d + ", chance " + afChance + " -> " + out + " -- S453")
    Return out
EndFunction

; the player's struggle: 2 = the button mash started (_iMashToken), 1 = the flash game started (AEL_GameEnd follows),
; 0 = neither (the caller's timed fallback)
Int Function _StartPlayerStruggle(Actor akA1, Actor akA2, String asWho)
    _iMashToken = 0
    Int mode = StorageUtil.GetIntValue(None, "SNBaka.StruggleMode", 0)
    Bool mash = mode == 2 || (mode == 0 && DeDService.MashPreferred())
    Debug.Trace("[SNBaka] " + asWho + ": struggle game mode=" + mode + " pad/VR=" + DeDService.MashPreferred() + " -> " + mash + " -- S453")
    If mash
        Int basePresses = Math.Floor(24.0 - fResistDifficulty * 0.15 + 0.5)
        Int tok = DeDService.MashStart(basePresses, 20.0, _StruggleLevelDelta(akA1, akA2), _StruggleLevelStrength())
        Debug.Trace("[SNBaka] " + asWho + ": button mash start base=" + basePresses + " gap=" + _StruggleLevelDelta(akA1, akA2) + " token=" + tok + " -- S453")
        If tok > 0
            _iMashToken = tok
            Return 2
        EndIf
        Debug.Trace("[SNBaka] " + asWho + ": the button mash is unavailable (" + tok + ") - the flash game instead -- S453")
    EndIf
    If AELStruggle.MakeGame(_ScaledFlashDifficulty(akA1, akA2, fResistDifficulty))
        Return 1
    EndIf
    Return 0
EndFunction

; one poll of the button mash: True once it ended (sets _bAELStruggleComplete / _bAELVictimEscaped like OnAELGameEnd).
; A cancelled or failed game leaves the struggle unresolved, the same as a flash game that never reports.
Bool Function _PollMash(String asWho)
    If _iMashToken <= 0
        Return False
    EndIf
    Int r = DeDService.MashPoll(_iMashToken)
    If r == 0
        Return False
    EndIf
    Debug.Trace("[SNBaka] " + asWho + ": button mash result " + r + " (1 won, 2 time ran out, 3 cancelled) playerIsVictim=" + _bPlayerIsVictim + " -- S453")
    _iMashToken = 0
    If r == 1 || r == 2
        Bool playerWon = r == 1
        If _bPlayerIsVictim
            _bAELVictimEscaped = playerWon
        Else
            _bAELVictimEscaped = !playerWon
        EndIf
        _bAELStruggleComplete = True
    EndIf
    Return True
EndFunction

; after a struggle loop: a button mash still running (an abort, the wait cap) is called off
Function _EndMash(String asWho)
    If _iMashToken > 0
        Debug.Trace("[SNBaka] " + asWho + ": button mash called off -- S453")
        DeDService.MashCancel(_iMashToken)
        _iMashToken = 0
    EndIf
EndFunction

; S378: the victim's chance to break free in an NPC-vs-NPC roll - a DeD Downed encounter struggle sets its own on the
; victim (SNBaka.DDEscapeChance, DeD Downed's struggle.npcwin); everything else keeps the general chance
Float Function _EscapeChanceFor(Actor akVictim, Float afDefault)
    If akVictim && StorageUtil.HasFloatValue(akVictim, "SNBaka.DDEscapeChance")
        Float c = StorageUtil.GetFloatValue(akVictim, "SNBaka.DDEscapeChance", afDefault)
        Debug.Trace("[SNBaka] struggle roll: " + akVictim.GetDisplayName() + " at " + c + "% (DeD Downed, was " + afDefault + "%) -- S378")
        Return c
    EndIf
    Return afDefault
EndFunction

Function PlayPairedSequence(Actor akA1, Actor akA2, \
        Float xLocal, Float yLocal, Float rotOffset, \
        String[] animsA1, String[] animsA2, Float stageTimer, \
        Bool bResistable = False, \
        Bool bDisableCollision = True, \
        Float afA1Stage0Rot = 0.0)

    Bool a1IsPlayer = (akA1 == PlayerRef)
    Bool a2IsPlayer = (akA2 == PlayerRef)

    If a1IsPlayer || a2IsPlayer
        Game.DisablePlayerControls(True, True, False, False, True, False, False, False)
        ; (No SetDontMove on the player — it locked the camera. The NPC is ghosted so it can't
        ; shove the player, and the player isn't ghosted so they won't fall; no pin needed.)
    EndIf
    ; Not gated on player involvement — a nearby teammate can be hijacked into attacking whoever's
    ; downed regardless of whether the player is one of the two actors in THIS pairing.
    _ProtectNearbyAllies(akA2, akA1, True, False)
    ; Reset the escape flag unconditionally, not just inside the resistable branch below -- a
    ; NON-resistable sequence used to leave whatever value the PREVIOUS struggle set, and the
    ; post-escape grace at the bottom of this function keys off it.
    _bAELVictimEscaped = False

    ; In-combat grapple takedown: fSequenceStageTimer (4.0s default) times how long EACH of a
    ; multi-stage sequence's stages holds -- fine pacing for a leisurely non-combat struggle, but a
    ; 5-stage sequence at the default pays up to 20s of sequential holds with no way for the fallback
    ; (no-AEL-addon) path to resolve any faster, confirmed live as "takes far too long" for a mode
    ; whose whole point is a fast, decisive mid-fight takedown. Every stageTimer use below reads this
    ; local instead of the raw parameter; untouched for every other (non-mid-combat) caller.
    Float effStageTimer = stageTimer
    If _bMidCombatGrappleActive
        effStageTimer = 1.0
    EndIf

    ObjectReference marker1 = None
    ObjectReference marker2 = None
    If XMarkerBase
        marker1 = akA2.PlaceAtMe(XMarkerBase, 1, False, False)
        marker2 = akA2.PlaceAtMe(XMarkerBase, 1, False, False)
    EndIf

    ; New attacker-anchored placement + hard AI stop + pin (see _SetupPair). animsA1[0] = the SNBaka_Offsets.ini key.
    _SetupPair(akA1, akA2, xLocal, yLocal, rotOffset, bDisableCollision, marker1, marker2, animsA1[0])
    If bResistable && bResistEnabled && (a1IsPlayer || a2IsPlayer)
        SkyrimNetApi.RegisterEvent("baka_resist_start", \
            akA2.GetDisplayName() + " struggles to break free from " + akA1.GetDisplayName() + ".", \
            akA1, akA2)

        _bAELStruggleComplete = False
        _bAELVictimEscaped    = False
        _bPlayerIsVictim      = a2IsPlayer
        RegisterForModEvent("AEL_GameEnd", "OnAELGameEnd")

        ; Both actors start at stage 0. A1 and A2 advance in sync while QTE runs.
        Debug.SendAnimationEvent(akA1, animsA1[0])
        Debug.SendAnimationEvent(akA2, animsA2[0])

        Bool escaped = False
        Bool aborted = False

        ; fQTEStartDelay: lets stage 0 settle visually and — critically — gives Skyrim's
        ; UI time to finish closing the Interact message box. SPE_Interface.OpenCustomMenu
        ; (used inside MakeGame) returns False if called while the UI is still transitioning
        ; after Message.Show(), which is why Struggle/ChokeHug showed no QTE overlay. Same
        ; mid-combat-grapple override as _PollResist -- see that function's own comment.
        Float effQTEStartDelay = fQTEStartDelay
        If _bMidCombatGrappleActive
            effQTEStartDelay = 0.3
        EndIf
        If effQTEStartDelay > 0.0
            aborted = _WaitOrAbort(akA1, akA2, effQTEStartDelay)
        EndIf

        Bool ael_ok = False
        Int sgame = 0
        If !aborted
            _Log("[SNBaka] PlayPairedSequence: starting QTE. A1=" + akA1.GetDisplayName() + " A2=" + akA2.GetDisplayName())
            sgame = _StartPlayerStruggle(akA1, akA2, "PlayPairedSequence")   ; S453: the flash game or the button mash
            ael_ok = sgame > 0
            _Log("[SNBaka] PlayPairedSequence: struggle game " + sgame + " (1 flash, 2 button mash)")
        EndIf

        If ael_ok
            Float stageElapsed = 0.0
            Float sinceRe = 0.0
            Float tick = 0.1
            ; +40 not +10: while the AEL minigame runs it owns the pacing (see _PollResist's
            ; identical fix) -- the stage-time budget alone cut the still-running Flash game off
            ; mid-QTE once the real-clock fix made this cap actually accurate.
            Float maxWait = effStageTimer * animsA1.Length + 40.0
            Int stageIdx = 0
            ; Hold stage 0 for the ENTIRE QTE — no longer advances stages on stageTimer while the
            ; struggle is still undecided. That used to let the visible pose drift completely out of
            ; sync with the actual QTE outcome (the animation could already be 2-3 stages further along
            ; than what the minigame had actually resolved). Stages now only ever advance AFTER the QTE
            ; completes, branching into the win/lose resolution below — the same pattern the timed
            ; (non-QTE) fallback further down already uses for NPC-vs-NPC.
            ; Real-clock elapsed, not a naive tick counter -- see _WaitOrAbort's comment (confirmed
            ; live: an identical loop in _PollResist logged a 2.2s window that actually ran 9s under
            ; concurrent VM load).
            Float startRT = Utility.GetCurrentRealTime()
            While !_bAELStruggleComplete && !aborted && (Utility.GetCurrentRealTime() - startRT) < maxWait
                Utility.Wait(tick)
                stageElapsed += tick
                sinceRe      += tick
                If _ShouldAbort(akA1, akA2)
                    aborted = True
                EndIf
                If !aborted && sgame == 2 && _PollMash("PlayPairedSequence") && !_bAELStruggleComplete
                    maxWait = 0.0   ; S453: cancelled - leave the loop, unresolved
                EndIf
                If !aborted && sinceRe >= 2.0
                    ; Re-assert stage 0 ~every 2s so PC-NPC actors can't drift/freeze mid-QTE.
                    sinceRe = 0.0
                    Debug.SendAnimationEvent(akA1, animsA1[stageIdx])
                    Debug.SendAnimationEvent(akA2, animsA2[stageIdx])
                EndIf
            EndWhile
            ; If poll timed out while Flash QTE is still open, force-close the menu.
            If sgame == 2
                _EndMash("PlayPairedSequence")
            ElseIf !_bAELStruggleComplete
                SPE_Interface.CloseCustomMenu()
                Utility.Wait(0.3)
            EndIf
            escaped = _bAELStruggleComplete && _bAELVictimEscaped
            _Log("[SNBaka] PlayPairedSequence: QTE done. complete=" + _bAELStruggleComplete + " escaped=" + escaped)
            If escaped && _bDTSeize && _bDTApproachRun && !_bDTAnswered   ; S494k (the user's test: Saadia escaped a grab, the approach went on)
                Debug.Trace("[SNBaka][DT] approach seize escaped inside the method (PlayPairedSequence) -> escaped -- S494k")
                _DTAnswerNow(akA1, "escaped")
            EndIf
            If _bAELStruggleComplete && !escaped
                _bQTEDefeated = True
                ; Finish remaining time in the current stage first.
                Float stageRemain = effStageTimer - stageElapsed
                If stageRemain > 0.05 && !_ShouldAbort(akA1, akA2)
                    _WaitOrAbort(akA1, akA2, stageRemain)
                EndIf
                Int lastIdx = animsA1.Length - 1
                Int starIdx = lastIdx - 1
                If starIdx > 0 && stageIdx < starIdx && !_ShouldAbort(akA1, akA2)
                    stageIdx = starIdx
                    Debug.SendAnimationEvent(akA1, animsA1[stageIdx])
                    Debug.SendAnimationEvent(akA2, animsA2[stageIdx])
                    _WaitOrAbort(akA1, akA2, effStageTimer)
                EndIf
            EndIf
        Else
            ; Timed sequence. Random outcome only when NEITHER actor is the player —
            ; player-involved cases rely on the QTE; if MakeGame failed, play all stages
            ; with no forced outcome (interaction just ends cleanly).
            Bool npcEscaped = bResistable && !aborted && !a1IsPlayer && !a2IsPlayer \
                && (Utility.RandomFloat(0.0, 99.9) < _ScaledEscapeChance(akA1, akA2, _EscapeChanceFor(akA2, fResistDifficulty)))   ; S378, S453
            Int stagesPlay = animsA1.Length
            If npcEscaped && animsA1.Length > 1
                stagesPlay = animsA1.Length / 2 + 1  ; roughly first half before break-free
            EndIf
            Int fi = 0
            While fi < stagesPlay && !aborted
                Debug.SendAnimationEvent(akA1, animsA1[fi])
                Debug.SendAnimationEvent(akA2, animsA2[fi])
                If _WaitOrAbort(akA1, akA2, effStageTimer)
                    aborted = True
                EndIf
                fi += 1
            EndWhile
            If !aborted
                If npcEscaped
                    _Log("[SNBaka] PlayPairedSequence: NPC random — victim escapes")
                    _bAELVictimEscaped = True
                    Debug.SendAnimationEvent(akA1, "Babo_DefeatResist_A1_S2")
                    Debug.SendAnimationEvent(akA2, "Babo_DefeatResist_A2_S2")
                    Utility.Wait(1.5)
                ElseIf bResistable
                    _Log("[SNBaka] PlayPairedSequence: NPC random — attacker wins")
                    _bQTEDefeated = True
                EndIf
            EndIf
        EndIf

        UnregisterForModEvent("AEL_GameEnd")

        If escaped
            ; Play the anim's OWN final stage (its break-free), then free the actors quickly — 1.5s is
            ; enough for the break-free to read; 3.5 left them frozen ~2s too long after it ended.
            Int li2 = animsA1.Length - 1
            Debug.SendAnimationEvent(akA1, animsA1[li2])
            Debug.SendAnimationEvent(akA2, animsA2[li2])
            SkyrimNetApi.RegisterEvent("baka_resist_success", \
                akA2.GetDisplayName() + " breaks free from " + akA1.GetDisplayName() + ".", \
                akA1, akA2)
            _OnVictimWon(akA2, akA1)
            _WaitOrAbort(akA1, akA2, 1.5)
        EndIf
    Else
        ; Normal sequence — NPC-NPC (no QTE).
        If !bResistable
            ; Non-resistable paired sequence: just play every stage straight through.
            Float a1BaseAng = akA1.GetAngleZ()   ; base facing from _SetupPair, for the optional stage-0 flip
            Int i = 0
            While i < animsA1.Length && !_ShouldAbort(akA1, akA2)
                ; Some clips author stage 0 with the ATTACKER turned (Investigation): force akA1
                ; +afA1Stage0Rot on stage 0 only, restore base facing from stage 1 onward.
                If afA1Stage0Rot != 0.0
                    If i == 0
                        akA1.SetAngle(0.0, 0.0, a1BaseAng + afA1Stage0Rot)
                    ElseIf i == 1
                        akA1.SetAngle(0.0, 0.0, a1BaseAng)
                    EndIf
                    _HoldPinned(akA1)
                EndIf
                ; Freeze the actors on this stage for its whole duration (re-asserted each tick).
                _HoldAnim(akA1, akA2, animsA1[i], animsA2[i], effStageTimer)
                i += 1
            EndWhile
        Else
            ; FORCED anim rule (Struggle, ChokeHug, any resistable staged anim). The clip has
            ; several stages: the LAST is the victim breaking free, the LAST-MINUS-ONE is the
            ; attacker's victory pose. Play the shared middle stages (everything before the
            ; deciding stage) at fNPCStageTime each, then show the deciding stage:
            ;   attacker win -> last-minus-one (victor),   victim win -> last (break-free).
            Bool npcEscaped = (Utility.RandomFloat(0.0, 99.9) < _ScaledEscapeChance(akA1, akA2, _EscapeChanceFor(akA2, fNPCEscapeChance)))   ; S378, S453
            Int lastIdx = animsA1.Length - 1
            Int penult  = lastIdx - 1
            If penult < 0
                penult = 0
            EndIf
            ; Shared middle stages 0 .. penult-1 (stop before the deciding stage).
            Int i = 0
            While i < penult && !_ShouldAbort(akA1, akA2)
                _HoldAnim(akA1, akA2, animsA1[i], animsA2[i], fNPCStageTime)
                i += 1
            EndWhile
            ; [REV-161 PR#2 fold (7) - Oldcustard credit, by-concept] INTERRUPTED
            ; STRUGGLE = VICTIM FREED: an abort before the deciding stage used to
            ; leave BOTH outcome flags unset, and every reader defaulted to
            ; attacker-win (the interruption miscued as an overpowered defeat).
            ; An aborted grip means the victim got away.
            If _ShouldAbort(akA1, akA2)
                _bAELVictimEscaped = True
                _Log("[SNBaka] PlayPairedSequence: NPC-resistable struggle aborted mid-sequence -- victim-freed (REV-161 PR#2 fold 7)")
            EndIf
            If !_ShouldAbort(akA1, akA2)
                If npcEscaped && animsA1.Length > 1
                    ; Victim wins: skip the victor stage, play the break-free LAST stage directly.
                    _HoldAnim(akA1, akA2, animsA1[lastIdx], animsA2[lastIdx], fNPCStageTime)
                    _bAELVictimEscaped = True
                    SkyrimNetApi.RegisterEvent("baka_resist_success", \
                        akA2.GetDisplayName() + " breaks free from " + akA1.GetDisplayName() + ".", \
                        akA1, akA2)
                    _OnVictimWon(akA2, akA1)
                Else
                    ; Attacker wins: play the LAST-MINUS-ONE (victor) stage, then flag defeat.
                    _HoldAnim(akA1, akA2, animsA1[penult], animsA2[penult], fNPCStageTime)
                    _bQTEDefeated = True   ; -> DefeatGroundWindow / escalation
                EndIf
            EndIf
        EndIf
    EndIf

    _ProtectNearbyAllies(akA2, akA1, False)
    ; _CleanupPair clears _bMidCombatGrappleActive -- capture it first for the escape tail below.
    Bool seqWasMidCombat = _bMidCombatGrappleActive
    _CleanupPair(akA1, akA2, marker1, marker2, a1IsPlayer || a2IsPlayer, _bQTEDefeated)
    ; The victim WON -- keep them untouchable a while longer (see _PostEscapeGrace). Must run AFTER
    ; _CleanupPair, whose unconditional SetGhost(False) would wipe it. Mid-combat grapple: no mercy
    ; window (the escaped enemy resumes the fight immediately), but the Acheron pacify from
    ; _SetupPair still must end -- release it directly.
    If _bAELVictimEscaped
        If seqWasMidCombat
            _ReleaseAcheronPacify(akA2)
        Else
            _PostEscapeGrace(akA2)
        EndIf
    EndIf
EndFunction

; --- _CleanupPair ---
; Resets both actors: removes vehicles, restrained/ghost flags,
; re-enables player controls if involved, evaluates packages,
; and deletes position markers.
; bSkipA2Reset: when True, omits IdleForceDefaultState and EvaluatePackage on A2.
; Pass True when A2 is about to enter bleedout — keeps them in their final pose
; until KnockDown fires so they never briefly "stand up" before collapsing.
; ---- Keep-alive pin (DOM Snap) --------------------------------------------------------
; A near-zero, very-slow TranslateTo holds the actor at its current spot + facing for ~100s,
; so animation root-motion or a shove can't drift it off its fixed marker. Each actor is
; pinned to its OWN marker (we can't share one — our Baka Motion anims are authored for an
; offset layout, not co-origin), so neither can push the other. StopTranslation in
; _CleanupPair / _EscalationCleanup ends the hold. Never the player (never force-move them).
Function _HoldPinned(Actor ak)
    If ak && ak != PlayerRef
        ak.TranslateTo(ak.GetPositionX(), ak.GetPositionY(), ak.GetPositionZ(), \
                       0.0, 0.0, ak.GetAngleZ() + 0.01, 500.0, 0.0001)
    EndIf
EndFunction

; ---- Height-matching (DOM ScaleActorToOther) ------------------------------------------
; Paired anims align best when both actors are the same height. We scale the NON-player
; actor to its partner's scale for the duration, storing the original so _CleanupPair /
; _EscalationCleanup can restore it. Tracked in the SNBaka.ScaledActors formlist so the
; game-time heartbeat can sweep up any actor left resized by a save-mid-animation reload.
; Never scales the player. Only acts on a meaningful (>2%) difference.
Function _MatchPairHeight(Actor akA1, Actor akA2)
    If !bMatchHeight
        Return
    EndIf
    Actor scaleMe = None
    Actor refActor = None
    If akA1 != PlayerRef
        scaleMe  = akA1
        refActor = akA2
    ElseIf akA2 != PlayerRef
        scaleMe  = akA2
        refActor = akA1
    EndIf
    If !scaleMe || !refActor
        Return
    EndIf
    ; Only scale when both actors are fully loaded — SetScale on an unloaded actor can fault.
    If !scaleMe.Is3DLoaded() || !refActor.Is3DLoaded()
        Return
    EndIf
    ; If a previous run left this actor scaled (unclean exit), restore before re-measuring.
    _RestoreActorScale(scaleMe)
    Float cur = scaleMe.GetScale()
    Float ref = refActor.GetScale()
    If ref <= 0.0 || cur <= 0.0
        Return
    EndIf
    Float ratio = ref / cur
    If ratio > 1.02 || ratio < 0.98
        StorageUtil.SetFloatValue(scaleMe, "SNBaka.OrigScale", cur)
        StorageUtil.FormListAdd(Self, "SNBaka.ScaledActors", scaleMe, False)
        scaleMe.SetScale(ref)
        _Log("[SNBaka] HeightMatch: " + scaleMe.GetDisplayName() + " " + cur + " -> " + ref)
    EndIf
EndFunction

Function _RestoreActorScale(Actor akActor)
    If !akActor
        Return
    EndIf
    Float orig = StorageUtil.GetFloatValue(akActor, "SNBaka.OrigScale", 0.0)
    If orig > 0.0
        akActor.SetScale(orig)
        StorageUtil.SetFloatValue(akActor, "SNBaka.OrigScale", 0.0)   ; mark restored
    EndIf
EndFunction

; Bulk-restore every actor flagged as height-matched and empty the tracking list.
; Wired into EmergencyReset as a manual recovery valve (CGF "...EmergencyReset" 0) in
; case a save made mid-animation left an NPC resized. Not run periodically so it can
; never un-scale an actor that is mid-animation right now.
Function _RestoreAllScaledActors()
    Int i = StorageUtil.FormListCount(Self, "SNBaka.ScaledActors")
    While i > 0
        i -= 1
        Actor a = StorageUtil.FormListGet(Self, "SNBaka.ScaledActors", i) as Actor
        If a
            _RestoreActorScale(a)
        EndIf
        StorageUtil.FormListRemoveAt(Self, "SNBaka.ScaledActors", i)
    EndWhile
EndFunction

Function _CleanupPair(Actor akA1, Actor akA2, \
        ObjectReference marker1, ObjectReference marker2, Bool hadPlayer, Bool bSkipA2Reset = False)
    _Log("[SNBaka] CleanupPair: A1=" + akA1.GetDisplayName() + " A2=" + akA2.GetDisplayName() + " hadPlayer=" + hadPlayer)
    ; Single guaranteed choke point every paired interaction ends at -- reset the in-combat grapple
    ; mode flag here unconditionally, regardless of which exit path got us here (win/lose/abort).
    _bMidCombatGrappleActive = False
    akA1.SetVehicle(None)
    akA2.SetVehicle(None)
    ; Reset the pose FIRST, while STILL ghosted/restrained/pacified/AI-held -- confirmed real bug from
    ; testing (a creature "fell and got stuck" mid-combat, not tied to timing since a prior scene): the
    ; OLD order restored vulnerability (Ghost/AI/aggression/movement) BEFORE sending IdleForceDefaultState,
    ; leaving a window where the actor could get hit and staggered while still visually mid-struggle-pose.
    ; A stagger outranks a plain idle-force event and nothing ever re-sent it once the stagger cleared,
    ; so it just stuck there. A direct SendAnimationEvent isn't gated by the AI package, so it still
    ; reaches the behavior graph with DoNothing/pacify/ghost all still active -- nothing can interrupt it.
    Debug.SendAnimationEvent(akA1, "IdleForceDefaultState")
    If !bSkipA2Reset
        Debug.SendAnimationEvent(akA2, "IdleForceDefaultState")
    EndIf
    Utility.Wait(0.3)
    akA1.EvaluatePackage()
    If !bSkipA2Reset
        akA2.EvaluatePackage()
    EndIf
    ; Only NOW restore vulnerability/AI/aggression -- the pose is already clean, so nothing they get hit
    ; with from this point on can interrupt a reset that's already finished.
    akA1.SetGhost(False)
    akA2.SetGhost(False)
    ; These unconditional SetGhost(False) calls also wipe the DOWN-state ghost the Acheron bridge
    ; applies (its _ForceEssentialForDown), whose bookkeeping flag lives on the actor -- clear the flag
    ; to match, or a victim re-downed right after this paired animation can never be re-ghosted (the
    ; force function sees the stale flag==1 and skips SetGhost, leaving them hittable while helpless).
    ; Confirmed as the most plausible chain behind a follower dying while downed: struggle ends ->
    ; un-ghosted here with stale flag -> redown never re-ghosts -> stray hit lands for real.
    StorageUtil.SetIntValue(akA1, "SNAcheron.GhostForcedByUs", 0)
    StorageUtil.SetIntValue(akA2, "SNAcheron.GhostForcedByUs", 0)
    ; Restore collision (teammate flag) and remove the DoNothing AI override.
    SNBakaUI.SetNoCollision(akA1, False)
    SNBakaUI.SetNoCollision(akA2, False)
    _HoldActorAI(akA1, False)
    _HoldActorAI(akA2, False)
    ; Restore any height-match scaling applied for this pair.
    _RestoreActorScale(akA1)
    _RestoreActorScale(akA2)
    ; Un-pacify (restore original aggression) both.
    _PacifyActor(akA1, False)
    _PacifyActor(akA2, False)
    ; Deliberately NO Acheron.ReleaseActor here. Releasing the victim's two-way pacify at pair-cleanup
    ; opened a real window (confirmed live, 15:40 session): QTE lost -> cleanup released the player ->
    ; all three falmers re-targeted them during the struggle->scene transition -> the scene CTD guard
    ; refused the scene. The victim's untargetable state must survive every internal transition
    ; (downed -> struggle -> scene -> re-down); it ends ONLY at the genuine exits: _PostEscapeGrace
    ; (escape/scene end, which releases after the mercy window) or recovery via _ClearAcheronHold.
    akA1.StopTranslation()
    akA2.StopTranslation()
    akA1.SetRestrained(False)
    akA1.SetDontMove(False)
    akA2.SetRestrained(False)
    akA2.SetDontMove(False)
    If hadPlayer
        Game.ForceThirdPerson()
        PlayerRef.SetDontMove(False)   ; release the player pin (we pinned instead of ghosting)
        PlayerRef.SetRestrained(False)
        ; OStim sets this for player scenes; a scene that got force-stopped mid-thread (or refused)
        ; strands it, and nothing else clears it — the reported "can't attack + camera off" combo.
        Game.SetPlayerAIDriven(False)
    EndIf
    Game.EnablePlayerControls()
    _Log("[SNBaka] CleanupPair: player controls re-enabled (bSkipA2Reset=" + bSkipA2Reset + ")")

    _StopTears(akA2)

    ; Reset the hard auto-get-up ceiling to the full duration for whichever of the pair is STILL down
    ; once this paired animation ends -- being actively engaged with (win or lose, Struggle/ChokeHug/
    ; Inspect/Escalate/CreatureEscalate, all of them route through here) means the clock isn't why
    ; they're still down, so it shouldn't get to expire out from under them mid-scene. Single, central
    ; hook: every paired interaction in this file ends at _CleanupPair, so nothing needs its own
    ; special-cased reset call. _IsDownedAny, not a bare OnGround check -- an Acheron-held victim has
    ; SNAcheron.Held=1 with OnGround=0, and the OnGround-only version of this check silently skipped
    ; exactly the actors the reset exists for.
    ;
    ; LIMBO FIX (confirmed live bug): everything above this point -- ghost, pacify, restrain, AI-hold,
    ; player-control-enable, pose reset to IdleForceDefaultState -- runs UNCONDITIONALLY for whichever
    ; side ISN'T covered by bSkipA2Reset, even when that actor was already downed independent of THIS
    ; action's own outcome (e.g. WombHit downs a victim, then Kiss is run on the same still-downed
    ; victim -- Kiss never sets bSkipA2Reset, so cleanup strips every downed protection and nothing
    ; ever re-applies them). Left alone, the victim reads as downed (OnGround/Held still 1) yet is
    ; fully free to move -- a dead-end state nothing can recover from. !bSkipA2Reset here means "the
    ; caller is NOT about to run its own fresh-defeat setup right after this returns" (that path,
    ; _DefeatGroundWindow, already reapplies everything itself a few lines later) -- so only re-glue
    ; protections back on for a still-downed actor when nothing else is about to do it.
    If _IsDownedAny(akA1)
        If !bSkipA2Reset
            _ReassertDownedProtection(akA1)
        EndIf
    EndIf
    If _IsDownedAny(akA2)
        If !bSkipA2Reset
            _ReassertDownedProtection(akA2)
        EndIf
    EndIf
    ; Both actually up (not left down for some other reason) and not about to be immediately
    ; re-suppressed by a fresh defeat setup a few lines later in the caller (bSkipA2Reset) -- see
    ; _RestoreHostility's own comment for why this needs to be explicit rather than assumed.
    If !bSkipA2Reset && !_IsDownedAny(akA1) && !_IsDownedAny(akA2)
        _RestoreHostility(akA1, akA2)
    EndIf

    If marker1
        marker1.Delete()
    EndIf
    If marker2
        marker2.Delete()
    EndIf
EndFunction

; Re-glues an already-downed actor's protections back on after _CleanupPair stripped them for a
; paired action that wasn't itself a fresh defeat (see the LIMBO FIX comment above). Same setup
; _DefeatGroundWindow uses for a brand-new down, just without restarting its window/timer/narration
; -- the ground window this actor is already in keeps running untouched.
Function _ReassertDownedProtection(Actor ak)
    If ak == PlayerRef
        Game.DisablePlayerControls(True, True, False, False, True, False, False, False)
    Else
        ak.SetRestrained(True)
        ak.SetDontMove(True)
        _PacifyActor(ak, True)
        _HoldActorAI(ak, True)
    EndIf
    _ForceEssentialForDown(ak, True)
    String dp = StorageUtil.GetStringValue(ak, "SNBaka.DownPose", "")
    If dp != ""
        Debug.SendAnimationEvent(ak, dp)
    EndIf
EndFunction

; [REV-161 PR#2 fold (1) - Oldcustard credit: fix/creature-struggle-bugs, by-concept]
; [REV-177 item 1 - Oldcustard credit, issue #2: threshold re-based 1.0 -> 600.0]
; RT-STAMP RELAUNCH GUARD: Utility.GetCurrentRealTime() RESETS at every game
; launch, but StorageUtil stamps persist across sessions -- a backoff/deadline
; stamp written last session reads as "far future" after relaunch and NEVER
; expires (the creature backoff + defeat grace went permanent after every
; game restart). Readers clamp: a stamp that sits in the future of the current
; session clock is pre-relaunch and counts as long-expired.
; THRESHOLD ENUMERATION OF RECORD (REV-177): the deliberate future-dated
; writes read through THIS guard are DefeatGraceUntilRT (now + up to 300 --
; fPostDefeatGraceDuration slider 0..300, default 100) and
; LastCreatureAttemptRT (now + 300 no-scene backoff / now + 27 LLM-gate NO).
; Max deliberate horizon = 300s, so a 600s threshold clears every active
; stamp with margin while still catching pre-relaunch leftovers (typically
; thousands of seconds ahead; anything under 600 simply expires on its own).
; NOT read through this guard (out of threshold scope, verified REV-177):
; SNBaka.AutoGetUpDeadlineRT (now + 60..3600, compared directly, not via
; _RTStampStale) and the GS module's own stamps (OverdriveExpire/MuseDebugEnd
; have their own readers). Had any _RTStampStale-guarded write exceeded 600,
; the build would have STOPPED for re-ruling per the instruction set.
Bool Function _RTStampStale(Float afStamp, Float afNow)
    Return afStamp > afNow + 600.0
EndFunction

; The MERCY window: hold (or re-apply) the victim's ghost for fEscapeGraceDuration seconds at every
; exit from the protected interaction pipeline -- a won struggle OR the end of a sex scene -- so
; nobody gets spawn-killed the exact frame the protection drops (confirmed from testing: a third
; falmer attacked the player the second their won struggle finished). Deliberately BLOCKING -- the
; calling thread is this encounter's own worker, and holding it here also keeps whatever locks/
; cooldowns/re-downs follow from firing until the mercy ends. Ghost blocks incoming hits only; the
; victim can still fight, flee, or loot during the window.
Function _PostEscapeGrace(Actor akWinner)
    If !akWinner
        Return
    EndIf
    If fEscapeGraceDuration <= 0.0
        akWinner.SetGhost(False)   ; callers rely on this function ending the ghost either way
        _ReleaseAcheronPacify(akWinner)
        Return
    EndIf
    akWinner.SetGhost(True)
    _Log("[SNBaka] _PostEscapeGrace: " + akWinner.GetDisplayName() + " untouchable for " + fEscapeGraceDuration + "s of mercy")
    Utility.Wait(fEscapeGraceDuration)
    akWinner.SetGhost(False)
    ; [REV-161 PR#2 fold (5) - Oldcustard credit, by-concept] FREED-VICTIM
    ; MOVEMENT PERSISTENCE: _ReassertDownedProtection can re-apply the movement
    ; trio (SetRestrained/SetDontMove/_HoldActorAI) to an actor Acheron still
    ; holds; an escape that walks free through here used to lift only the
    ; ghost + pacify, leaving the freed victim rubber-pinned in place. Lift the
    ; trio for NPC winners (the player never gets SetDontMove -- camera lock --
    ; and the 2441 sweep covers its leftovers).
    If akWinner != PlayerRef
        akWinner.SetRestrained(False)
        akWinner.SetDontMove(False)
        _HoldActorAI(akWinner, False)
    EndIf
    ; This is the ONE place the struggle/scene-scoped two-way pacify (_SetupPair / the scene paths)
    ; ends for a victim who walks free — after the mercy window, never mid-transition. A victim who is
    ; re-downed instead never comes through here un-defeated, so their pacify carries straight into
    ; Acheron's own defeat state with no targetable gap (the "3 falmers re-targeted the player between
    ; struggle and scene" report). Recovery paths end it via _ClearAcheronHold instead.
    _ReleaseAcheronPacify(akWinner)
    _Log("[SNBaka] _PostEscapeGrace: ended for " + akWinner.GetDisplayName())
EndFunction

; Release Acheron's two-way pacify, but never strip it from an actor Acheron currently holds
; DEFEATED (a defeated actor is always pacified — that protection belongs to the down state).
Function _ReleaseAcheronPacify(Actor ak)
    If ak && _DDActive()   ; S343: only Baka's scene pacify; a DeD Downed / Recovering state is left alone
        _ScenePacifyOff(ak)
        Return
    EndIf
EndFunction

; Clears only akA1's lock/stop flags without starting the cooldown timer.
; Used after a QTE defeat so the attacker is free to trigger Escalate_Execute
; while the victim remains locked during the ground window.
Function _UnlockAttackerOnly(Actor akA1)
    StorageUtil.SetIntValue(akA1, "SNBaka.Locked",        0)
    StorageUtil.SetIntValue(akA1, "SNBaka.StopRequested", 0)
EndFunction

; ── REV-17 Task 2: downed-state silence early-exit for the ABANDONED delegated hold ──
; The 09-14 recorded ruling ("a defeated player must stay down until the get-up key, help,
; or a won QTE — no unsanctioned self-recovery") left a hole its authors didn't see: an
; ABANDONED hold. When nobody escalates, nobody helps, and the aggressor has simply walked
; away, the victim lingers in the Acheron hold indefinitely (09-15: player downed 3m42s+,
; unresolved at session end). The ruling survives for the ACTIVE cases — get-up key, help
; actions, won QTEs, and any hold a follow-up could still use — but the ABANDONED case now
; resolves through the sanctioned recovery chain once silence holds for fDownedSilenceSec:
;   (a) the aggressor has disengaged (dead, or farther than fCombatOverRadius — the same
;       radius the stand-down gate below uses);
;   (b) nothing is pending — no SexLab/OStim thread on the victim, no follow-up lock
;       (SNBaka.Locked), not still queued for the Acheron bridge;
;   (c) no combat near the victim (any nearby fighting keeps the hold — _WaitOrAbort
;       suspends recovery while combat runs, and recovering mid-fight would stand the
;       player up into a live brawl).
; Bounded: single fixed watch, hard-capped at 240s like the fallback window — it resets on
; every condition failure and never fires under an active follow-up. Runs only on the
; delegated path; the fallback window already recovers on its own timer.
Function _AbandonedHoldWatch(Actor akAggressor, Actor akVictim)
    If !akVictim
        Return
    EndIf
    _Log("[SNBaka] silence watch armed for " + akVictim.GetDisplayName() + " (" + fDownedSilenceSec + "s)")
    Float silence  = 0.0
    Float total    = 0.0
    ; REV-61 1b — observed-downed state: the "no longer downed (sanctioned exit)" stand-down
    ; is only valid if this watch actually SAW the victim downed first. The 09-30 Frabbi
    ; incident stood down 1s after arming because a dead delegation never set any downed flag
    ; — absence-of-flags was misread as a sanctioned exit and the abandoned-hold recovery
    ; never ran (victim stuck in the struggle-lost anim). Without observed-downed-before,
    ; absence is AMBIGUOUS: keep watching and let the expiry paths below decide.
    Bool bObservedDowned = False
    While silence < fDownedSilenceSec && total < 240.0
        Utility.Wait(1.0)
        total += 1.0
        If akVictim.IsDead()
            _Log("[SNBaka] silence watch: " + akVictim.GetDisplayName() + " died — watch standing down")
            Return
        EndIf
        If !_IsDownedAny(akVictim)
            If bObservedDowned
                _Log("[SNBaka] silence watch: " + akVictim.GetDisplayName() + " no longer downed (resolved by a sanctioned exit) — watch standing down")
                Return
            EndIf
            ; Never observed downed — absence is ambiguous (possible dead delegation). Keep watching.
        Else
            bObservedDowned = True
        EndIf
        If IsInSexAnimation(akVictim)
            _Log("[SNBaka] silence watch: scene took over " + akVictim.GetDisplayName() + " — standing down WITHOUT recovery")
            Return
        EndIf
        If StorageUtil.GetIntValue(akVictim, "SNBaka.Locked", 0) == 1
            _Log("[SNBaka] silence watch: " + akVictim.GetDisplayName() + " locked by a follow-up action — standing down (that action owns resolution)")
            Return
        EndIf
        If akVictim.IsInCombat() \
                || (akAggressor && !akAggressor.IsDead() && akAggressor.GetDistance(akVictim) <= fCombatOverRadius)
            silence = 0.0
        Else
            silence += 1.0
        EndIf
    EndWhile
    If silence < fDownedSilenceSec
        If bObservedDowned
            _Log("[SNBaka] silence watch: capped after " + total + "s without " + fDownedSilenceSec + "s of straight silence — standing down WITHOUT recovery, hold persists")
        Else
            ; REV-61 1b: the watch ran its full course WITHOUT ever seeing the victim downed —
            ; that is the dead-delegation signature (09-30 Frabbi class). Do NOT stand down
            ; silently: log it and fire the recovery chain (safe no-op on a clean state).
            _Log("[SNBaka] silence watch: EXPIRED without observed downed state — possible dead delegation; actor: " + akVictim.GetDisplayName() + " — firing recovery chain")
            Debug.SendAnimationEvent(akVictim, "IdleForceDefaultState")
            _ForceRecover(akVictim)
        EndIf
        Return
    EndIf
    ; Unconditional reason-coded sentinel (2c): the next session's log confirms the fix
    ; from one grep — victim named, plus the three condition states. REV-61 1b: the reason
    ; string now distinguishes a genuine silence-timeout from one where the victim was
    ; never observed downed at all (dead-delegation class).
    String sReason = "silence-timeout (" + fDownedSilenceSec + "s)"
    If !bObservedDowned
        sReason = "silence-timeout WITHOUT observed downed state — possible dead delegation"
    EndIf
    _Log("[SNBaka] silence watch FIRED for " + akVictim.GetDisplayName() + " — reason: " + sReason + " | aggressor-disengaged=true combat-near=" + akVictim.IsInCombat() \
        + " locked=" + StorageUtil.GetIntValue(akVictim, "SNBaka.Locked", 0) \
        + " sexthread=" + IsInSexAnimation(akVictim) \
        + " | firing recovery chain")
    ; REV-17 Task 4 rider: stop any stale victim-side struggle loop before recovering.
    ; _CleanupPair skips the victim's IdleForceDefaultState when bSkipA2Reset=True (the
    ; defeat paths pass it), so the paired struggle loop's victim half is never stopped on
    ; this path (09-15: the player's half lingered ~15s until a jump interrupted it). This
    ; is the exact stop call _Bleedout already uses to clear looping paired anims — a
    ; harmless no-op on a clean graph, stops a stale loop in place.
    Debug.SendAnimationEvent(akVictim, "IdleForceDefaultState")
    ; Sanctioned recovery chain — HelpUp's own (HelpUp → _ForceRecover): get-up transition
    ; first, then the Acheron hold clear + essential-HP guard underneath it.
    _ForceRecover(akVictim)
EndFunction

; Called after a QTE defeat. Victim drops to the ground for fEscalationWindow
; seconds. During that window the attacker is free; if Escalate_Execute fires,
; _DoEscalation runs. Otherwise the victim is released and a cooldown starts.
Function _DefeatGroundWindow(Actor akA1, Actor akA2)
    _Log("[SNBaka] _DefeatGroundWindow: attacker=" + akA1.GetDisplayName() + " victim=" + akA2.GetDisplayName() + " window=" + fEscalationWindow)
    If !akA2 || akA2.IsDead()
        _Log("[SNBaka] _DefeatGroundWindow: victim already dead/None — aborting")
        StorageUtil.SetIntValue(akA2, "SNBaka.Locked",        0)
        StorageUtil.SetIntValue(akA2, "SNBaka.StopRequested", 0)
        _StartCooldown(akA1)
        Return
    EndIf

    ; DELEGATE to Acheron when present: it OWNS the downed state (hold + calm + recover + "X is downed"
    ; cues), so we just hand the victim over and step out. The acheron_downed cue then drives the next
    ; action (Rescue / Escalate-when-clear / etc.). This now includes the PLAYER -- explicit spec: a
    ; defeated player must stay down until the get-up key, help, or a won QTE, exactly like a combat
    ; defeat; the old player-only local window below auto-released them after fEscalationWindow, which
    ; is an unsanctioned self-recovery. The fallback window below only runs when Acheron is absent
    ; (Baka standalone), where the timed release is BY DESIGN the only recovery system there is.
    If _DelegateDownToAcheron(akA2)
        _UnlockAttackerOnly(akA1)
        StorageUtil.SetIntValue(akA2, "SNBaka.Locked",        0)
        StorageUtil.SetIntValue(akA2, "SNBaka.OnGround",      0)
        StorageUtil.SetStringValue(akA2, "SNBaka.DownPose",   "")
        StorageUtil.SetFormValue(akA2, "SNBaka.GroundWindowAggressor", None)
        ; REV-17 Task 3: delegated victims never received the downed DECISION event — this
        ; branch returns below, before the fallback window's baka_defeat registration
        ; (the two RegisterEvent calls further down), so on Acheron-held victims the
        ; Escalate / HelpUp / Release trio was only ever reachable through Acheron's own
        ; (much sparser) acheron_downed cue — the LLM had no Baka-side prompt inviting a
        ; disposition at all (09-15 session: victim downed 3m42s, unresolved at session
        ; end). Register our decision cue here, adapted to the delegated state (down and
        ; helpless, not PINNED — Acheron owns the hold; the fallback text's "pinned" framing
        ; would be false). Double-registration guard is structural: this branch and the
        ; fallback window are mutually exclusive arms of this same If — a non-delegated
        ; victim keeps the fallback registration only, a delegated one gets this one only.
        If akA2 == PlayerRef && _DDActive()
            ; S359: DeD Downed's encounter owns a downed player (the winners decide there); no second decision cue
            Debug.Trace("[SNBaka][DOWNED] player down handed to DeD Downed: no baka_defeat cue, the encounter decides -- S359")
        Else
        SkyrimNetApi.RegisterEvent("baka_defeat", \
            akA2.GetDisplayName() + " is beaten down and helpless at " + akA1.GetDisplayName() + "'s feet. " + \
            akA1.GetDisplayName() + " can talk to them — interrogate, threaten, mock, demand their surrender " + \
            "or belongings — but the choice is on them right now, and it lands through action " + \
            "— exactly ONE of: Escalate (force them into sex; use the Escalate action — never StartNewSex), " + \
            "HelpUp (show mercy, stand them up), or Release (step back, let the moment pass). " + \
            "The decision lands through the action itself. " + akA2.GetDisplayName() + " reacts. One beat.", \
            akA1, akA2)
        _Log("[SNBaka] _DefeatGroundWindow: baka_defeat registered for delegated victim " + akA2.GetDisplayName() + " (aggressor " + akA1.GetDisplayName() + ")")
        EndIf
        _StartCooldown(akA1)
        ; REV-17 Task 2: this branch previously returned straight into Acheron's hold with
        ; no bounded exit of its own — the 09-15 session's abandoned hold. Run the silence
        ; watch here: it resolves the delegated hold through the sanctioned recovery chain
        ; when the aggressor has disengaged and no action claimed the victim.
        If !_DDActive()   ; S359: DeD Downed's own timers end its downs (the silence watch was for Acheron's abandoned holds)
            _AbandonedHoldWatch(akA1, akA2)
        EndIf
        _Log("[SNBaka] _DefeatGroundWindow: down delegated for " + akA2.GetDisplayName() + " -- S359")
        Return
    EndIf

    Bool a2IsPlayer = (akA2 == PlayerRef)
    _Log("[SNBaka] _DefeatGroundWindow: victim isPlayer=" + a2IsPlayer)
    If a2IsPlayer
        Game.DisablePlayerControls(True, True, False, False, True, False, False, False)
        ; (No SetDontMove on the player — it locked the camera. The NPC is ghosted so it can't
        ; shove the player, and the player isn't ghosted so they won't fall; no pin needed.)
    EndIf
    ; Clear every downed-menu request flag BEFORE OnGround=1 (OnGround=1 is when the downed
    ; menu becomes openable). Any pick made from here on survives into the wait loop — this
    ; fixes the menu choice sometimes doing nothing because the old post-settle reset flushed
    ; a quick pick made during the ~1.5s settle.
    _bEscalateRequested = False
    _bReleaseRequested  = False
    _iDownedReplay      = 0
    _bStandBack         = False
    _bResetDownWindow   = False
    StorageUtil.SetIntValue(akA2, "SNBaka.InspectCount", 0)   ; fresh down -> reset the inspect-loop guard
    StorageUtil.SetStringValue(akA2, "SNBaka.DownPose", "")   ; fresh down -> re-roll the pose (then it sticks)
    ; Set OnGround=1 immediately so Interact_ShowMenu's downed-menu shortcut can detect
    ; the downed victim as soon as the attacker's lock is released (before _Bleedout).
    StorageUtil.SetIntValue(akA2, "SNBaka.OnGround", 1)
    ; Records WHO owns this window, so LockBoth can let THIS SAME aggressor's follow-up actions
    ; (PinHelpless/GropeHelpless/etc. — see LockBoth) through despite the victim being locked for the
    ; window's duration, instead of silently bouncing off IsActorLocked like every other caller.
    StorageUtil.SetFormValue(akA2, "SNBaka.GroundWindowAggressor", akA1)
    _ForceEssentialForDown(akA2, True)
    _Log("[SNBaka] _DefeatGroundWindow: OnGround=1 (early — downed menu ready)")
    _Bleedout(akA2, akA1)
    _Log("[SNBaka] _DefeatGroundWindow: bleedout on " + akA2.GetDisplayName())
    _StartTears(akA2)
    Utility.Wait(0.5)
    If !a2IsPlayer
        akA2.SetRestrained(True)
        akA2.SetDontMove(True)
        ; The reworked down pose is a plain idle (not vanilla bleedout), so the NPC could
        ; re-enter/initiate combat and break the scene. Pacify (Aggression 0) + stop combat +
        ; DoNothing AI for the duration; original aggression restored on release.
        _PacifyActor(akA2, True)
        _HoldActorAI(akA2, True)
        _Log("[SNBaka] _DefeatGroundWindow: Restrained+DontMove+pacified on NPC victim")
    EndIf
    If _bDruggedEscalation
        _Notify(akA2.GetDisplayName() + " collapses, unconscious.")
    ElseIf akA1 == PlayerRef
        ; Player is the one standing over the defeated NPC — the decision is theirs.
        _Notify("What will you do to " + akA2.GetDisplayName() + "?")
    ElseIf akA2 == PlayerRef
        ; NPC is standing over the player.
        _Notify(akA1.GetDisplayName() + " stands over you. What will they do?")
    Else
        ; NPC over NPC — the player is just witnessing.
        _Notify(akA1.GetDisplayName() + " stands over " + akA2.GetDisplayName() + ".")
    EndIf

    ; 1-second settle: lets the down pose stabilise and flushes any stale Escalate_Execute
    ; calls that may have arrived before the window opened.
    Utility.Wait(1.0)
    ; (Flags were already cleared at the top, before OnGround=1 — do NOT clear them again here,
    ; or a downed-menu pick made during this settle would be lost.)
    _Log("[SNBaka] _DefeatGroundWindow: escalate window open (" + fEscalationWindow + "s)")
    ; Tattoo T1 (D-T1): the automatic defeat tattoo is retired - tattoos come only from chosen lanes.
    Debug.Trace("[SNBaka.ST] hook retired (D-T1): no automatic tattoo on defeat")
    If _bDruggedEscalation
        ; S448 covert: no "drugged by" - whatever came over them is all anyone knows.
        Debug.Trace("[SNBaka] DrugFood S448 covert: ground-window event without the drug")
        SkyrimNetApi.RegisterEvent("baka_defeat", \
            akA2.GetDisplayName() + " has collapsed, senseless - whatever came over them took their legs and their wits. " + \
            "They are completely unaware of what is happening and cannot resist in any way. " + \
            "Roleplay them as limp, unresponsive, breathing slowly. " + \
            akA1.GetDisplayName() + " must now decide what to do with the helpless " + akA2.GetDisplayName() + ".", \
            akA1, akA2)
    Else
        ; This is the LOCKED ground window: the victim is pinned, so aggressive acts like grope/choke/
        ; struggle (which call LockBoth) would silently fail here — don't offer them. Escalate and HelpUp
        ; both work (HelpUp calls _ForceRecover directly, no lock needed), same as Release.
        SkyrimNetApi.RegisterEvent("baka_defeat", \
            akA2.GetDisplayName() + " is beaten down and pinned, helpless at " + akA1.GetDisplayName() + "'s feet. " + \
            akA1.GetDisplayName() + " can talk to them — interrogate, threaten, mock, demand their surrender " + \
            "or belongings — but the choice is on them right now, and it lands through action " + \
            "— exactly ONE of: Escalate (force them into sex; use the Escalate action — never StartNewSex), " + \
            "HelpUp (show mercy, stand them up), or Release (step back, let the moment pass). " + \
            "The decision lands through the action itself. " + akA2.GetDisplayName() + " reacts. One beat.", \
            akA1, akA2)
    EndIf

    Float elapsed = 0.0
    Float tick    = 0.2
    Float sinceHold = 0.0
    Float sinceCue  = 0.0
    Bool escalated = False
    Bool sceneTookOver = False
    Bool agedOut = False
    ; Presence-based hold below resets `elapsed` while anyone's nearby, so an untied victim in this
    ; Acheron-absent fallback (this whole block only runs when Acheron didn't pick them up — see the
    ; delegate-and-return above) could stay down indefinitely in practice: the player who just defeated
    ; them is almost always within 700 units of their own victim. Confirmed live report: "downed actors
    ; cannot move or get up again" with Acheron not installed. startDownRT + fEscalationWindow is a hard
    ; ceiling on top of the presence-reset countdown -- still real-clock (not a naive tick count, same
    ; reasoning as _WaitOrAbort) so it isn't itself inflated by VM load. Tied victims are excluded:
    ; TieUp_Execute is its own explicit, opt-in "keep them down" mechanic with its own duration.
    Float startDownRT = Utility.GetCurrentRealTime()
    ; LATENCY (confirmed live: "why does it sometimes take so long from power press to execution on a
    ; downed target"): menu/LLM picks used to be consumed at the TAIL of each tick, behind a full po3
    ; loaded-actor presence scan that ran EVERY 0.2s tick. Under a congested VM each "0.2s" tick
    ; really takes 0.5-2s of work, so a click waited out the whole heavy tick body -- sometimes
    ; several real seconds -- just to be NOTICED. Two fixes: picks are consumed FIRST each tick, and
    ; the expensive presence scan runs on its own ~1.5s cadence (it guards a 20-second countdown; 5Hz
    ; bought nothing but VM load).
    Float sinceScan = 99.0   ; force a scan on the first tick
    While elapsed < fEscalationWindow && !escalated && !sceneTookOver && !_bReleaseRequested && !_bStandBack && !agedOut
        Utility.Wait(tick)
        elapsed += tick
        sinceHold += tick
        sinceCue  += tick
        sinceScan += tick
        If _bResetDownWindow
            ; An aggressor just interacted with the downed victim (LLM inspect/etc.) — keep them down
            ; and protected.
            _bResetDownWindow = False
            elapsed = 0.0
            _Log("[SNBaka] _DefeatGroundWindow: down timer reset by interaction")
        EndIf
        If _bEscalateRequested
            _bEscalateRequested = False
            ; _DoEscalation itself also gates on this (every escalation path funnels through it), but by
            ; the time it runs here the victim has ALREADY been unconditionally _Recover()'d a few lines
            ; below (stood up) regardless of what _DoEscalation decides — so its own "victim stays down"
            ; comment was being silently broken: a combat-blocked escalate stood the victim up with no
            ; way to retry (Escalate_Execute requires OnGround, which _Recover just cleared). Confirmed
            ; from a live log: Escalate accepted -> _Recover -> _DoEscalation blocked (combat near) ->
            ; retry a few seconds later rejected with "target not downed". Check here, BEFORE recovering,
            ; so a blocked escalate leaves the victim down and the window still running, exactly like the
            ; request was never made — same as _DoEscalation's other two callers, which never recover
            ; the victim ahead of time and simply hit the same gate the moment they call it.
            If _CombatNear(akA2, fCombatOverRadius)
                _Log("[SNBaka] _DefeatGroundWindow: escalate requested but combat still near — victim stays down, window keeps running")
                SkyrimNetApi.RegisterEvent("baka_escalate", \
                    akA1.GetDisplayName() + " stands over the beaten " + akA2.GetDisplayName() + " — but the fight is not over yet. Finish it first, then they can be taken.", \
                    akA1, akA2)
            Else
                escalated = True
                _Log("[SNBaka] _DefeatGroundWindow: escalate requested at t=" + elapsed)
            EndIf
        ElseIf _iDownedReplay > 0
            ; Downed-menu Investigate/Inspect: play the inspection anim through (no QTE),
            ; re-down the victim, and reset the window timer so they stay defeated.
            Int replayWhich = _iDownedReplay
            _iDownedReplay = 0
            _Log("[SNBaka] _DefeatGroundWindow: downed replay " + replayWhich + " at t=" + elapsed)
            _DownedReplay(akA1, akA2, replayWhich)
            ; Only NPC victims get the window timer reset here. The PLAYER isn't reset by the replay
            ; itself, but an aggressor close enough to inspect them is also close enough to trip the
            ; _AnyActorNear check above on the very same tick, which resets elapsed anyway — so this
            ; doesn't leave the player any less protected, it just avoids a redundant reset.
            If !a2IsPlayer
                elapsed = 0.0
                _Log("[SNBaka] _DefeatGroundWindow: replay done — window timer reset, NPC victim still down")
            Else
                _Log("[SNBaka] _DefeatGroundWindow: replay done — PLAYER victim")
            EndIf
        EndIf
        If sinceScan >= 1.5
            sinceScan = 0.0
            ; A sex scene has taken the victim — started by Baka's Escalate OR by ANOTHER mod (OStimNet /
            ; SexLab) that we don't drive. Stop managing them immediately so we never recover or re-pose
            ; them mid-scene (that yanks the body out of the running animation).
            If IsInSexAnimation(akA2)
                sceneTookOver = True
            EndIf
            ; PRESENCE-BASED HOLD (same model as Downed_SkyrimNet — same ~10m/700-unit radius): while ANY
            ; actor is near the victim, keep them down — reset the recover countdown (elapsed). They only
            ; stand up once the area has cleared for fEscalationWindow seconds, or via Escalate / Release /
            ; HelpUp. This is what stops an attacker "backing up" and the victim popping up mid-sequence.
            If !sceneTookOver && _AnyActorNear(akA2, 700.0)
                elapsed = 0.0
            EndIf
        EndIf
        If !sceneTookOver && StorageUtil.GetIntValue(akA2, "SNBaka.Tied", 0) != 1 \
                && (Utility.GetCurrentRealTime() - startDownRT) >= fEscalationWindow
            agedOut = True
            _Log("[SNBaka] _DefeatGroundWindow: aged out after " + fEscalationWindow + "s (Acheron absent, not tied) — recovering regardless of nearby presence")
        EndIf
        If sinceHold >= 3.0 && !sceneTookOver
            ; Re-assert the SAME cached down pose so the engine/AI can't reclaim the actor and
            ; visibly swap the pose. Static pose -> safe to re-assert for the player too (it's only
            ; an anim event, not SetDontMove, so it won't lock the camera). NEVER re-pose once a sex
            ; scene has taken over, or the down pose fights the running sex animation.
            sinceHold = 0.0
            String dp = StorageUtil.GetStringValue(akA2, "SNBaka.DownPose", "")
            If dp != ""
                Debug.SendAnimationEvent(akA2, dp)
            EndIf
        EndIf
        ; Nothing decided yet — the initial baka_defeat cue fired once and the attacker may just sit on
        ; it (an LLM turn can easily miss a one-shot cue). Re-cue every ~15s so "the attacker overpowered
        ; them and just stands there" doesn't go silent — same idea as Acheron's periodic reminder, kept
        ; here too since this window runs standalone (no Acheron involved).
        If sinceCue >= 15.0 && !sceneTookOver
            sinceCue = 0.0
            _CueDecisionIfDowned(akA1, akA2, False)   ; passive reminder — do NOT reset the recovery clock
        EndIf
    EndWhile

    If sceneTookOver
        ; A sex scene (Baka or another mod, e.g. OStimNet) owns the victim now. Do NOT _Recover or send a
        ; stand-up — that pulls them out of the running animation. Just drop our down flags and let the
        ; scene recover them when it ends.
        StorageUtil.SetIntValue(akA2, "SNBaka.OnGround",      0)
        StorageUtil.SetStringValue(akA2, "SNBaka.DownPose",   "")
        StorageUtil.SetIntValue(akA2, "SNBaka.StopRequested", 0)
        StorageUtil.SetIntValue(akA2, "SNBaka.Locked",        0)
        StorageUtil.SetFormValue(akA2, "SNBaka.GroundWindowAggressor", None)
        If !a2IsPlayer
            _HoldActorAI(akA2, False)
        EndIf
        _bEscalateRequested = False
        _bReleaseRequested  = False
        _bStandBack         = False
        _Log("[SNBaka] _DefeatGroundWindow: a sex scene took over -> standing down WITHOUT recovery")
        _StartCooldown(akA1)
        Return
    EndIf

    Bool standBack = _bStandBack
    _bStandBack    = False
    Bool released = _bReleaseRequested
    If released
        _Log("[SNBaka] _DefeatGroundWindow: release requested at t=" + elapsed + " — freeing victim early")
    EndIf
    _bEscalateRequested = False
    _bReleaseRequested  = False

    If escalated
        _Notify(akA1.GetDisplayName() + " makes their move.")
    ElseIf standBack
        _Notify(akA1.GetDisplayName() + " stands back; " + akA2.GetDisplayName() + " staggers to their feet.")
    ElseIf released
        _Notify(akA1.GetDisplayName() + " steps back and lets you go.")
    Else
        _Notify(akA1.GetDisplayName() + " backs away.")
    EndIf
    StorageUtil.SetIntValue(akA2, "SNBaka.OnGround", 0)
    StorageUtil.SetFormValue(akA2, "SNBaka.GroundWindowAggressor", None)
    akA2.SetRestrained(False)
    akA2.SetDontMove(False)
    If !a2IsPlayer
        _PacifyActor(akA2, False)
        _HoldActorAI(akA2, False)
    EndIf
    _Log("[SNBaka] _DefeatGroundWindow: OnGround=0. escalated=" + escalated)

    If standBack
        ; Stand Back: a visible stagger as they scramble up, then the normal recover/stand.
        Debug.SendAnimationEvent(akA2, "staggerStart")
        Utility.Wait(0.3)
    EndIf
    _Recover(akA2)
    ; Only stand the player up if we are NOT about to chain into escalation.
    ; If escalated, _DoEscalation will handle controls and positioning directly.
    If a2IsPlayer && !escalated
        Game.EnablePlayerControls()
        Debug.SendAnimationEvent(akA2, "IdleForceDefaultState")
        _Log("[SNBaka] _DefeatGroundWindow: player controls re-enabled")
    EndIf

    If escalated
        _Log("[SNBaka] _DefeatGroundWindow: escalating to _DoEscalation")
        _DoEscalation(akA1, akA2)
    Else
        _Log("[SNBaka] _DefeatGroundWindow: window expired without escalation")
        StorageUtil.SetIntValue(akA2, "SNBaka.Locked",        0)
        StorageUtil.SetIntValue(akA2, "SNBaka.StopRequested", 0)
        _CueOutcome("baka_forced", \
            akA2.GetDisplayName() + " was left defeated on the ground by " + akA1.GetDisplayName() + ", and slowly recovers.", \
            akA1, akA2)
        If akA1 == PlayerRef || akA2 == PlayerRef
            Game.EnablePlayerControls()
        EndIf
        ; See _RestoreHostility's own comment: restoring aggression alone doesn't reliably make a
        ; genuinely hostile pair resume fighting once they're both back up.
        _RestoreHostility(akA1, akA2)
        _StartCooldown(akA1)
    EndIf
EndFunction

; ── Sex-scene backend dispatch ───────────────────────────────────────────────
; iSexBackend: 0 = auto (SexLab if present, else OStim), 1 = SexLab, 2 = OStim.
; SexLab is resolved at runtime (GetFormFromFile in Setup) so SexLab.esm need NOT be a master.
; OStim runs a normal scene (OThread.QuickStart); it has no built-in aggressive system and we
; don't need one — the aggressive framing is narrative (RegisterEvent narration + expressions).
Int Function _ResolveSexBackend(Int aiPref = -1)
    Int b = aiPref
    If b < 0
        b = iSexBackend       ; -1 = use the normal-sex backend setting
    EndIf
    Bool hasSL = SkyrimNet_BakaSL.Installed()
    If b == 0
        If hasSL
            b = 1
        Else
            b = 2
        EndIf
    EndIf
    If b == 1 && !hasSL
        _Log("[SNBaka] _ResolveSexBackend: SexLab selected but not installed — falling back to OStim")
        b = 2
    EndIf
    Return b
EndFunction

; Starts a 2-actor scene on the configured framework and applies the tear overlay to the victim.
; ── SexLab tag matching ──────────────────────────────────────────────────────
; SexLab packs tag their anims very differently (Leito / Anubis / Billyy / ZaZ / FunnyBizness /
; Nibbles all use different words). Filtering on ONE canonical tag (e.g. "Aggressive") with
; requireAll often returns NOTHING, so the scene fails or picks at random. Instead we OR a wide
; synonym set per selection, suppress the opposite tone + the non-chosen positions, and fall back
; broader if needed — so a fitting scene is almost always found.
;   position  = "vaginal" / "anal" / "oral" / ""   intensity = "aggressive" / "loving" / ""
; (SexLab tag-matching + anim resolution moved to the SkyrimNet_BakaSL bridge — see StartScene there.)

; Callers pass a position + intensity selector; we build the OR tag filter (above). OStim ignores
; tags and picks its own scene.
Int Function _StartSexScene(Actor[] akActors, Actor akVictim, Actor akAggressor, String position, String intensity, Int aiBackend = -1)
    Int chi = 0   ; S432: the last gate, for every lane - every actor, not only the first two, is checked (REV-146a)
    While chi < akActors.Length
        If _ChildBoundaryRefused(akActors[chi], None, "StartSexScene")
            Return -1
        EndIf
        chi += 1
    EndWhile
    Int bi = 0   ; S431: the last gate, for every lane - no scene with Estrus brood in it
    While bi < akActors.Length
        If _BroodRefused(akActors[bi], "StartSexScene")
            Return -1
        EndIf
        bi += 1
    EndWhile
    Int backend = _ResolveSexBackend(aiBackend)
    Int tid = -1
    ; S349 (DeD Downed D-A53): an aggressive scene on a downed / too-hurt-to-fight enemy (never the player or a
    ; companion, spec 19.1) restarts their down when it ends; DeDDowned.dll watches the scene.
    If intensity == "aggressive" && akVictim && akVictim != PlayerRef && !akVictim.IsPlayerTeammate() && _DDActive()
        If DeDService.GetDownedPhase(akVictim) > 0
            akVictim.SendModEvent("DeD_DownedAssault", "baka", 0.0)
            Debug.Trace("[SNBaka][DOWNED] assault marked on " + akVictim.GetDisplayName() + " (D-A53) -- S349")
            If akAggressor == PlayerRef   ; S384: the optional bounty, decided by DeD Downed
                akVictim.SendModEvent("DeD_DownedPlayerAssault", "scene", 0.0)
            EndIf
        EndIf
    EndIf
    ; FINAL combat gate, at the single choke point every scene start funnels through: if the PLAYER is
    ; among the actors and any combat is still live on or near them, REFUSE to start -- OStim CTDs
    ; (confirmed repeatedly) when its thread spins up while the player is in combat, and every earlier
    ; gate leaves a prep window where a fight can re-flare after the check. Over-blocking is the safe
    ; direction here: a refused scene falls through to each caller's existing no-scene handling (their
    ; wait loops see no animation and re-down the victim), and the retry pipeline gets another shot
    ; once things settle. IsInCombat() alone can be a stale alarm flag, but for a CTD guard a false
    ; positive just means "try again later" -- acceptable.
    Int gi = 0
    While gi < akActors.Length
        ; _CombatNear only — deliberately NOT PlayerRef.IsInCombat(): the player's own combat flag
        ; reflects OTHERS holding them in a combat list and lingers long after every attacker has been
        ; AI-held/lock-cleared ("after StopCombat(): IsInCombat()=TRUE" in the log). Gating on it
        ; refused every post-QTE scene — the reported escalate/refuse/re-down loop. Real combatants
        ; actively fighting near the player (the actual OStim hazard) is what _CombatNear measures.
        If akActors[gi] == PlayerRef && _CombatNear(PlayerRef, fCombatOverRadius)
            _Log("[SNBaka] _StartSexScene: REFUSED — player is in the scene with combat still live (CTD guard)")
            Return -1
        EndIf
        gi += 1
    EndWhile
    ; A defeat/aggressive scene runs far longer than the down/grab anims, so a calm cast earlier in the
    ; encounter may have lapsed — re-cast it for a fresh full duration so combat can't re-ignite under the
    ; scene. ONLY for participants who are actually IN COMBAT: a peaceful/consensual scene (e.g. two NPCs
    ; in a tavern) has no fight to suppress, so we don't needlessly Calm them.
    If SNBakaCalm
        Int ci = 0
        While ci < akActors.Length
            If akActors[ci] && akActors[ci] != PlayerRef && akActors[ci].IsInCombat()
                SNBakaCalm.Cast(akActors[ci], akActors[ci])
            EndIf
            ci += 1
        EndWhile
    EndIf
    ; [S333] SCENE HAND-OFF (user ruling: default on, MCM / panel "Hand Off Scene Setup"): SkyrimNet-SexLab
    ; Integration or OStimNet pick the animation (and may let the player pick it) and run the scene; DeD keeps
    ; its own start as the fallback (setting off, plugin absent, creature scene, plugin refused).
    Int ho = _HandOffScene(akActors, akVictim, akAggressor, position, intensity, backend, aiBackend)
    If ho == HANDOFF_SL_PENDING
        If akVictim
            _ApplySexTears(akVictim)
            StorageUtil.SetIntValue(akVictim, "SNBaka.SceneTid", -1)      ; no stale id from an earlier scene
            StorageUtil.SetIntValue(akVictim, "SNBaka.SceneBackend", 1)   ; the thread id arrives with SexLab's AnimationStart
        EndIf
        Return HANDOFF_SL_PENDING
    ElseIf ho >= 0
        If akVictim
            _ApplySexTears(akVictim)
            StorageUtil.SetIntValue(akVictim, "SNBaka.SceneTid", ho)
            StorageUtil.SetIntValue(akVictim, "SNBaka.SceneBackend", 2)
        EndIf
        Return ho
    EndIf
    If backend == 1
        tid = SkyrimNet_BakaSL.StartScene(akActors, akVictim, akAggressor, position, intensity)
        _Log("[SNBaka] _StartSexScene: SexLab tid=" + tid + " pos='" + position + "' int='" + intensity + "'")
    ElseIf backend == 2
        ; OStim. Instead of relying on OStim's default pick, we ask OStim's library for a scene that
        ; fits these actors and pin it as the starting animation. For aggressive escalation that pulls
        ; the forced/choke BakaFactory "Babo" scenes; the SAME query resolves CREATURE scenes when the
        ; actor array is [creature, victim]. Aggressor = dominant so OStim assigns roles correctly.
        Int bid = OThreadBuilder.Create(akActors)
        If bid < 0
            _Log("[SNBaka] _StartSexScene: OStim Create failed (invalid actor)")
            Return -1
        EndIf
        OThreadBuilder.NoFurniture(bid)
        If akAggressor && intensity == "aggressive"
            Actor[] doms = new Actor[1]
            doms[0] = akAggressor
            OThreadBuilder.SetDominantActors(bid, doms)
        EndIf
        String sceneId = _PickOStimScene(akActors, intensity)
        If sceneId == ""
            ; CREATURE scenes only start when we can PIN a matching animation — OStim's default pick
            ; can't resolve creature combos, so an empty pick means "no animation installed for this
            ; pairing" (confirmed live: giant scenes started with scene='' and died instantly, burning
            ; the whole prep cycle and exposing the AlignMenu null-thread crash). Refuse instead; the
            ; caller's no-scene unwind re-downs the victim and resets the creature cleanly. Human
            ; scenes keep OStim's default pick.
            Int ci = 0
            While ci < akActors.Length
                If akActors[ci] && _CreatureAnimKey(akActors[ci]) != ""
                    _Log("[SNBaka] _StartSexScene: REFUSED — no OStim animation found for this creature combination (an animation pack covering it, e.g. Billyy's, is not installed)")
                    OThreadBuilder.Cancel(bid)
                    Return -1
                EndIf
                ci += 1
            EndWhile
        Else
            OThreadBuilder.SetStartingAnimation(bid, sceneId)
        EndIf
        String meta = position
        If intensity != ""
            If meta != ""
                meta += ","
            EndIf
            meta += intensity
        EndIf
        If meta != ""
            OThreadBuilder.SetMetadataCSV(bid, meta)
        EndIf
        tid = OThreadBuilder.Start(bid)
        If tid < 0
            OThreadBuilder.Cancel(bid)        ; start failed — free the builder id so it isn't leaked
        EndIf
        _Log("[SNBaka] _StartSexScene: OStim tid=" + tid + " scene='" + sceneId + "' pos='" + position + "' int='" + intensity + "'")
    Else
        _Log("[SNBaka] _StartSexScene: no sex framework available — scene skipped.")
    EndIf
    If tid >= 0 && akVictim
        _ApplySexTears(akVictim)
        ; Stashed so a later hit/combat check (see the scene-wait loops in _EscalationCleanup and
        ; _DoCreatureEscalation) can force-stop THIS specific running scene without needing every
        ; caller to thread tid/backend through as extra parameters.
        StorageUtil.SetIntValue(akVictim, "SNBaka.SceneTid", tid)
        StorageUtil.SetIntValue(akVictim, "SNBaka.SceneBackend", backend)
    EndIf
    Return tid
EndFunction

; A hit on either animating actor (accidental or not) must stop the scene right now, not just wait for
; it to end -- OStim in particular crashes (confirmed via CrashLoggerSSE, null actor alignment inside
; OStim's AlignMenu) if combat resettles while its own thread is still running. Reads the tid/backend
; _StartSexScene stashed on the victim; no-op if none is running.
; ==================== [S333] SCENE HAND-OFF ====================
; Returned by _StartSexScene when SkyrimNet-SexLab Integration took the scene: it starts later (its own
; Yes/No and scene picker may come first), so there is no thread id yet. Callers only test < 0.
Int Property HANDOFF_SL_PENDING = 100000 AutoReadOnly

; The shared "who runs the player's scenes" switch both plugins read (SkyrimNet_SexLab.esp GLOB 0x808:
; 0 = SexLab, 1 = OStim; OStimNet refuses player scenes while it is 0). -1 = not installed.
Int Function _PlayerSceneOwner()
    If !Game.IsPluginInstalled("SkyrimNet_SexLab.esp")
        Return -1
    EndIf
    GlobalVariable g = Game.GetFormFromFile(0x808, "SkyrimNet_SexLab.esp") as GlobalVariable
    If !g
        Return -1
    EndIf
    Return g.GetValueInt()
EndFunction

; -1 = not handed off (DeD starts the scene itself); HANDOFF_SL_PENDING = SkyrimNet-SexLab took it;
; >= 0 = OStimNet started this thread.
Int Function _HandOffScene(Actor[] akActors, Actor akVictim, Actor akAggressor, String position, String intensity, Int aiBackend, Int aiPref)
    If StorageUtil.GetIntValue(None, "SNBaka.SceneHandoff", 1) != 1
        Return -1
    EndIf
    Bool hasPlayer = False
    Int i = 0
    While i < akActors.Length
        If akActors[i] && _CreatureAnimKey(akActors[i]) != ""
            _Log("[SNBaka] scene hand-off: creature scene - DeD starts it itself -- S333")
            Return -1
        EndIf
        If akActors[i] == PlayerRef
            hasPlayer = True
        EndIf
        i += 1
    EndWhile
    Bool hasSLInt = Game.IsPluginInstalled("SkyrimNet_SexLab.esp") && SkyrimNet_BakaSL.Installed()
    Bool hasOSNet = Game.IsPluginInstalled("TT_OStimNet.esp") && Game.IsPluginInstalled("OStim.esp")
    Int b = aiBackend
    ; Scene Framework on Auto: a player scene follows the plugins' shared switch.
    If hasPlayer && aiPref < 0 && iSexBackend == 0
        Int owner = _PlayerSceneOwner()
        If owner == 0 && hasSLInt
            b = 1
        ElseIf owner == 1 && hasOSNet
            b = 2
        EndIf
    EndIf
    Actor agg = akAggressor
    If !agg
        agg = akActors[0]
    EndIf
    Actor other = None
    i = 0
    While i < akActors.Length && !other
        If akActors[i] && akActors[i] != agg
            other = akActors[i]
        EndIf
        i += 1
    EndWhile
    If b == 1 && hasSLInt
        Return _HandOffSexLab(akActors, akVictim, agg, other, position, intensity)
    ElseIf b == 2 && hasOSNet
        Return _HandOffOStimNet(akActors, akVictim, agg, position, intensity)
    EndIf
    _Log("[SNBaka] scene hand-off: no plugin for backend " + b + " (SkyrimNet-SexLab=" + hasSLInt + ", OStimNet=" + hasOSNet + ") - DeD starts it itself -- S333")
    Return -1
EndFunction

; SkyrimNet-SexLab Integration: its own ModEvent (SkyrimNet_SexLab_Actions.StartScene_Event's payload).
Int Function _HandOffSexLab(Actor[] akActors, Actor akVictim, Actor akAgg, Actor akOther, String position, String intensity)
    String tags = ""
    If position != ""
        tags = SkyrimNet_SexLab_AnimDb.AnimDb_ResolveTags(position, akActors.Length)
        If tags == ""
            _Log("[SNBaka] scene hand-off: SkyrimNet-SexLab has no animation for '" + position + "' with " + akActors.Length + " actors - DeD starts it itself -- S333")
            Return -1
        EndIf
    EndIf
    String style = "normally"
    If intensity == "aggressive"
        style = "forcefully"
    ElseIf intensity == "loving"
        style = "gently"
    EndIf
    String intent = "sexual activities"
    If akVictim
        intent = "sexual assault"
    EndIf
    Actor third = None
    If akActors.Length > 2
        Int i = 0
        While i < akActors.Length && !third
            If akActors[i] && akActors[i] != akAgg && akActors[i] != akOther
                third = akActors[i]
            EndIf
            i += 1
        EndWhile
    EndIf
    ; speaker = the one acting; position 1 = the speaker gives (its "fucking" direction); a victim speaker takes 0.
    Int speakerPos = 1
    If akVictim && akVictim == akAgg
        speakerPos = 0
    EndIf
    Int h = ModEvent.Create("SkyrimNet_SexLab_Action_Start")
    If !h
        Return -1
    EndIf
    ModEvent.PushString(h, intent)
    ModEvent.PushForm(h, akAgg)
    ModEvent.PushForm(h, akOther)
    ModEvent.PushForm(h, akVictim)
    ModEvent.PushString(h, style)
    ModEvent.PushString(h, tags)
    ModEvent.PushInt(h, speakerPos)
    ModEvent.PushString(h, "")
    ModEvent.PushString(h, "")
    ModEvent.PushForm(h, third)
    ModEvent.Send(h)
    Float now = Utility.GetCurrentRealTime()
    Int k = 0
    While k < akActors.Length
        If akActors[k]
            StorageUtil.SetFloatValue(akActors[k], "SNBaka.HandoffAt", now)
        EndIf
        k += 1
    EndWhile
    _Log("[SNBaka] scene hand-off: SkyrimNet-SexLab Integration intent='" + intent + "' style='" + style + "' tags='" + tags + "' speaker=" + akAgg.GetDisplayName() + " victim=" + _NameOr(akVictim) + " -- S333")
    Return HANDOFF_SL_PENDING
EndFunction

; OStimNet: its global start (scene search by intent / action, thread claimed so OStimNet runs it).
Int Function _HandOffOStimNet(Actor[] akActors, Actor akVictim, Actor akAgg, String position, String intensity)
    String intent = "lustful"
    If akVictim
        intent = "dom"
        If intensity == "aggressive"
            intent = "aggressive"
        EndIf
    ElseIf intensity == "loving"
        intent = "romantic"
    ElseIf intensity == "aggressive"
        intent = "dom"
    EndIf
    String act = ""
    If position == "vaginal"
        act = "vaginalsex"
    ElseIf position == "anal"
        act = "analsex"
    ElseIf position == "oral"
        act = "blowjob"
        If akAgg.GetActorBase().GetSex() == 1
            act = "cunnilingus"
        EndIf
    EndIf
    ; S347: with a victim, every other actor is dominant (the encounter's group scenes); without, the aggressor alone
    Actor[] dom
    Actor[] subs
    If akVictim
        dom = PapyrusUtil.ActorArray(akActors.Length - 1)
        subs = PapyrusUtil.ActorArray(1)
        subs[0] = akVictim
        Int dn = 0
        Int di = 0
        While di < akActors.Length && dn < dom.Length
            If akActors[di] && akActors[di] != akVictim
                dom[dn] = akActors[di]
                dn += 1
            EndIf
            di += 1
        EndWhile
    Else
        dom = PapyrusUtil.ActorArray(1)
        dom[0] = akAgg
        subs = PapyrusUtil.ActorArray(akActors.Length - 1)
        Int n = 0
        Int i = 0
        While i < akActors.Length && n < subs.Length
            If akActors[i] && akActors[i] != akAgg
                subs[n] = akActors[i]
                n += 1
            EndIf
            i += 1
        EndWhile
    EndIf
    Int tid = TTON_OStimIntegration.StartOstimSex(dom, subs, act, "", intent)
    _Log("[SNBaka] scene hand-off: OStimNet intent='" + intent + "' action='" + act + "' -> tid=" + tid + " -- S333")
    If tid < 0
        _Log("[SNBaka] scene hand-off: OStimNet could not start it - DeD starts it itself -- S333")
        Return -1
    EndIf
    Return tid
EndFunction

String Function _NameOr(Actor akActor)
    If akActor
        Return akActor.GetDisplayName()
    EndIf
    Return "none"
EndFunction

; SexLab AnimationStart: a scene SkyrimNet-SexLab started for a DeD hand-off gives its thread id to DeD's
; force-stop record (the victim's SNBaka.SceneTid), as DeD's own start does.
Function _HandOffClaimThread(Int aiThreadID)
    Actor[] pos = SkyrimNet_BakaSL.SLThreadPositions(aiThreadID)
    If !pos
        Return
    EndIf
    Float now = Utility.GetCurrentRealTime()
    Int i = 0
    While i < pos.Length
        Actor a = pos[i]
        If a
            Float at = StorageUtil.GetFloatValue(a, "SNBaka.HandoffAt", -1.0)
            If at >= 0.0
                StorageUtil.UnsetFloatValue(a, "SNBaka.HandoffAt")
                If now - at < 600.0 && StorageUtil.GetIntValue(a, "SNBaka.SceneBackend", 0) == 1
                    StorageUtil.SetIntValue(a, "SNBaka.SceneTid", aiThreadID)
                    _Log("[SNBaka] scene hand-off: SkyrimNet-SexLab started thread " + aiThreadID + " for " + a.GetDisplayName() + " -- S333")
                EndIf
            EndIf
        EndIf
        i += 1
    EndWhile
EndFunction

Function _StopSexScene(Actor akVictim)
    If !akVictim
        Return
    EndIf
    Int tid = StorageUtil.GetIntValue(akVictim, "SNBaka.SceneTid", -1)
    If tid < 0
        Return
    EndIf
    Int backend = StorageUtil.GetIntValue(akVictim, "SNBaka.SceneBackend", 0)
    _Log("[SNBaka] _StopSexScene: force-stopping tid=" + tid + " backend=" + backend + " for " + akVictim.GetDisplayName())
    If backend == 1
        SkyrimNet_BakaSL.StopScene(tid)
    ElseIf backend == 2
        OThread.Stop(tid)
    EndIf
    StorageUtil.SetIntValue(akVictim, "SNBaka.SceneTid", -1)
EndFunction

; Ask OStim's library for a scene that fits these actors. For aggressive escalation we first try
; forced/aggressive-tagged scenes (this is what pulls in the BakaFactory Babo "ChokeRape/Conquering/
; ThreateningMMF" scenes); we then fall back to any valid scene. Returns "" to mean "let OStim pick /
; no specific match".
String Function _PickOStimScene(Actor[] akActors, String intensity)
    String s = ""
    If _AnyCreatureIn(akActors)
        ; Creature packs are tagged by species, not "forced/aggressive/rape" like human packs — the
        ; human tag query below silently finds nothing for a creature pair. Superload is OStim's
        ; broader, untagged-friendly lookup; same technique Yamete Redux uses for its own creature
        ; scenes. No positive tag requirement — creature packs are sparse enough that adding one on
        ; top risks finding nothing at all, so just exclude the obviously-wrong "idle" scenes.
        s = OLibrary.GetRandomSceneSuperloadCSV(akActors, SceneTagBlacklist = "idle")
    ElseIf intensity == "aggressive"
        s = OLibrary.GetRandomSceneWithAnySceneTagCSV(akActors, "forced,aggressive,rape,choke,rough,dirty")
    EndIf
    If s == ""
        s = OLibrary.GetRandomScene(akActors)
    EndIf
    Return s
EndFunction

; Shared by both sex backends: does this actor array include a creature? Both _PickOStimScene (below)
; and SkyrimNet_BakaSL.StartScene (a separate script, hence Global + self-contained keyword lookup
; rather than reusing the instance-cached _kwActorTypeNPC/_IsCreatureActor) need this to route to the
; creature-aware animation lookup instead of the human one, which silently returns nothing usable for
; a creature actor.
Bool Function _AnyCreatureIn(Actor[] akActors) Global
    Keyword kwNPC = Game.GetFormFromFile(0x00013794, "Skyrim.esm") as Keyword
    If !kwNPC
        Return False
    EndIf
    Int i = 0
    While i < akActors.Length
        If akActors[i]
            Int sk = DeDService.SkeletonClass(akActors[i])   ; S458 creature: the skeleton rule first
            If sk == 0 || (sk < 0 && !akActors[i].HasKeyword(kwNPC))
                Return True
            EndIf
        EndIf
        i += 1
    EndWhile
    Return False
EndFunction

; Plays the strangle animation on the downed victim, then starts an aggressive scene.
; No second QTE — escalation goes directly to the configured sex framework.
Function _DoEscalation(Actor akA1, Actor akA2)
    ; REV-146a Task 2: child boundary - the shared human-escalation gate.
    If _ChildBoundaryRefused(akA1, akA2, "DoEscalation")
        Return
    EndIf
    ; Every HUMAN escalation path funnels here -- Escalate_Execute's "ours" branch (via the ground
    ; window's own loop), its "external" branch, and _DispatchDownedAction's external branch (the
    ; PrismaUI downed-menu AND AcheronNG's native Hunter's Pride menu both call that) -- so this one
    ; function is the actual shared gate for all of them. (Creature escalation does NOT go through
    ; here -- _DoCreatureEscalation calls _StartSexScene directly.)
    If _IsCreatureActor(akA1) || _IsCreatureActor(akA2)
        _Log("[SNBaka] _DoEscalation: blocked — creature actor")
        Return
    EndIf
    ; REV-144 4.2: central player-target admission -- this funnel carries EVERY human
    ; escalation lane (Escalate_Execute's ours/external branches + _DispatchDownedAction's
    ; external branch), so the policy is consulted once here and the downed-player case
    ; (which bypasses IsEligible by design) is finally gated by it. Player-own escalations
    ; pass ungated (the Execute pattern).
    If !_PlayerTargetAdmitted(akA1, akA2, "EscalateFunnel")
        Return
    EndIf
    ; _TargetSexAllowed is a content-PREFERENCE filter (what should the LLM/an NPC be allowed to pick),
    ; not a technical constraint -- so, same precedent as bNPCCanEscalate below, it only gates a
    ; non-player initiator. The player pressing Hunter's Pride (or the PrismaUI menu) on a specific
    ; target, including a male one with iTargetSex set to female-only, is their own deliberate choice
    ; and shouldn't be second-guessed here.
    ; S451: not on a down DeD Defeat governs - its who with whom has decided (user: Baka's policy for pure Baka only)
    If akA1 != PlayerRef && !_DeDDefeatDown(akA2) && !_TargetSexAllowed(akA2)
        _Log("[SNBaka] _DoEscalation: blocked — target sex not allowed by MCM")
        Return
    EndIf
    ; ESCALATION IS THE ONLY COMBAT-GATED STEP. Forced sex (the OStim scene) is unstable mid-combat, so
    ; we NEVER start it while a fight is still going on near the victim. The victim stays down; the LLM is
    ; told to finish the fight first, and can escalate once it's over.
    If _CombatNear(akA2, fCombatOverRadius)
        _Log("[SNBaka] _DoEscalation: blocked — combat still ongoing nearby; deferring sex")
        SkyrimNetApi.RegisterEvent("baka_escalate", \
            akA1.GetDisplayName() + " stands over the beaten " + akA2.GetDisplayName() + " — but the fight is not over yet. Finish it first, then they can be taken.", \
            akA1, akA2)
        Return
    EndIf
    _Log("[SNBaka] _DoEscalation: A1=" + akA1.GetDisplayName() + " A2=" + akA2.GetDisplayName())
    ; Tattoo T1 (D-T1): the automatic escalation tattoo is retired - tattoos come only from chosen lanes.
    Debug.Trace("[SNBaka.ST] hook retired (D-T1): no automatic tattoo on escalation")
    ; Lock BOTH — not just the attacker. The victim must be Locked too, or (when the victim is the
    ; player) Downed_SkyrimNet keeps running its hold/recovery/creature-retry THROUGH the sex scene and
    ; fires the down pose into it, breaking the animation.
    StorageUtil.SetIntValue(akA1, "SNBaka.Locked", 1)
    StorageUtil.SetIntValue(akA2, "SNBaka.Locked", 1)

    Bool a1IsPlayer = (akA1 == PlayerRef)
    Bool a2IsPlayer = (akA2 == PlayerRef)

    If a1IsPlayer || a2IsPlayer
        Game.DisablePlayerControls(True, True, False, False, True, False, False, False)
        ; (No SetDontMove on the player — it locked the camera. The NPC is ghosted so it can't
        ; shove the player, and the player isn't ghosted so they won't fall; no pin needed.)
    EndIf

    akA1.StopCombat()
    akA1.StopCombatAlarm()
    akA2.StopCombat()
    akA2.StopCombatAlarm()

    ; Recover A2 from bleedout before positioning — SetAngle has no effect while
    ; the bleedout animation controls the actor's root bone.
    _Recover(akA2)
    Utility.Wait(0.3)

    ; Disable NPC↔player collision (teammate flag) + suppress AI (DoNothing package) so
    ; the choke pose holds.  Restored in _EscalationCleanup.
    SNBakaUI.SetNoCollision(akA1, True)
    SNBakaUI.SetNoCollision(akA2, True)
    _HoldActorAI(akA1, True)
    _HoldActorAI(akA2, True)
    ; Pacify both NPCs so the victim can't draw a weapon / fight back mid-animation. Restored in cleanup.
    _PacifyActor(akA1, True)
    _PacifyActor(akA2, True)
    ; Same two-way protection _SetupPair gives its victims — this inline setup predates that upgrade:
    ; _PacifyActor only stops the VICTIM fighting; Acheron's pacify stops everyone else TARGETING them
    ; ("ignoring & ignored"). Ends via _PostEscapeGrace or a real recovery, same lifecycle as everywhere.
    _ProtectVictimTargeting(akA2)
    ; Height-matching via Actor.SetScale was REMOVED — it caused runaway scaling (refActor's
    ; scale was never restored, so actors snowballed bigger) and a CTD scare, for marginal gain.
    ; Offsets are what looks best. If revisited, use a controlled NiOverride node-scale, not SetScale.

    ; A1 starts ~5 units in front of A2 (very close — 14 read too far apart).  z-offset 0
    ; places A1 at A2's EXACT Z so they're at the same height on stairs/slopes.
    Float angZ = akA2.GetAngleZ()
    ; Escalation is VICTIM-anchored (the victim is DOWNED in place), so this is the one case where the
    ; offset positions the ATTACKER relative to the (downed) victim. Tunable via SNBaka_Offsets.ini key
    ; "Escalation": x=right/left, y=front/back, z=up/down of the attacker vs the victim, rot=attacker
    ; facing (180 = facing the victim). Defaults fall back to fEscalDist_* / 180 so no .ini = old behavior.
    Float defDist = fEscalDist_NPC
    If akA2 == PlayerRef
        defDist = fEscalDist_PCVic
    EndIf
    Float ox   = SNBakaUI.GetOffset("Escalation", "x", 0.0)
    Float oy   = SNBakaUI.GetOffset("Escalation", "y", defDist)
    Float oz   = SNBakaUI.GetOffset("Escalation", "z", 0.0)
    Float orot = SNBakaUI.GetOffset("Escalation", "rot", 180.0)
    Float offX = (oy * Math.Sin(angZ)) + (ox * Math.Cos(angZ))
    Float offY = (oy * Math.Cos(angZ)) - (ox * Math.Sin(angZ))

    akA1.MoveTo(akA2, offX, offY, 0.0, False)
    Utility.Wait(0.1)
    ; Snap A1 to A2's Z (+ z offset), in case the navmesh nudged it off on a slope.
    akA1.SetPosition(akA1.GetPositionX(), akA1.GetPositionY(), akA2.GetPositionZ() + oz)
    akA1.SetAngle(0.0, 0.0, angZ + orot)
    akA2.SetAngle(0.0, 0.0, angZ)
    _Log("[SNBaka] _DoEscalation: A1 snapped to (" + akA1.GetPositionX() + "," + akA1.GetPositionY() + ") angle=" + (angZ + orot))
    _LogPair("Escalation", akA1, akA2, ox, oy, orot, angZ + orot)

    ; Roles: A1 (attacker) plays A2_S1 (crouching straddler), A2 (victim) plays A1_S1 (downed).
    ; S472: a TIED victim needs no choke - bound hands do not fight it off; straight on to the scene.
    If StorageUtil.GetIntValue(akA2, "SNBaka.Tied", 0) == 1
        Debug.Trace("[SNBaka] _DoEscalation: " + akA2.GetDisplayName() + " is tied - no choke, straight to the scene -- S472")
        _StartTears(akA2)
    Else
        Debug.SendAnimationEvent(akA1, "Babo_DefeatResist_A2_S1")
        Debug.SendAnimationEvent(akA2, "Babo_DefeatResist_A1_S1")
        _StartTears(akA2)
        _WaitOrAbort(akA1, akA2, 8.0)
    EndIf

    ; Transition directly to SexLab aggressive scene.
    Debug.SendAnimationEvent(akA1, "IdleForceDefaultState")
    Debug.SendAnimationEvent(akA2, "IdleForceDefaultState")
    Utility.Wait(0.5)

    _StartTears(akA2)

    _Log("[SNBaka] _DoEscalation: SexLab installed=" + SkyrimNet_BakaSL.Installed() + " drugged=" + _bDruggedEscalation)

    ; Pending-scene latch (rev-22): from here until _EscalationCleanup confirms scene
    ; end, this pair is busy even though IsInSexAnimation still reads False (wizard
    ; open / thread in setup). Both dispatch paths below run through a cleanup that
    ; releases it.
    _SetSceneLatch(akA1, akA2)

    ; ── Player involved: open our PrismaUI encounter wizard (async).  The scene
    ; is started in _StartSexLabScene when the player finishes; cleanup happens
    ; there too.  No SkyrimNet_SexLab dependency. ─────────────────────────────
    If (a1IsPlayer || a2IsPlayer) && SNBakaUI.IsAvailable()
        _Log("[SNBaka] _DoEscalation: opening Magelight encounter wizard")
        ; The Interact menu pauses correctly because it opens from normal gameplay.
        ; Here the player is still under DisablePlayerControls from the choke, which
        ; stops PrismaUI's menu-pause from engaging.  Return control to a clean state
        ; first; the wizard's pauseGame=true then freezes everything during the picks.
        Game.EnablePlayerControls()
        SNBakaUI.ShowEncounterMenu(akA1, akA2)
        Return
    EndIf

    ; ── Automatic path (NPC-NPC, or no PrismaUI): aggressive scene ────────────
    Actor[] sexActors = new Actor[2]
    sexActors[0] = akA1
    sexActors[1] = akA2
    ; Escalation is always a non-consensual overpower -> aggressive tone, any position.
    Int sceneTid = _StartSexScene(sexActors, akA2, akA1, "", "aggressive")
    If sceneTid < 0
        _Log("[SNBaka] _DoEscalation: WARNING — scene failed to start (tid=" + sceneTid + "); narrating anyway, cleanup will run immediately (IsInSexAnimation will read false)")
    EndIf
    String npcNarr = akA1.GetDisplayName() + " overpowers " + akA2.GetDisplayName() + "."
    If _bDruggedEscalation
        npcNarr = akA1.GetDisplayName() + " takes advantage of the unconscious " + akA2.GetDisplayName() + ". " + \
            akA2.GetDisplayName() + " is unaware of what is being done to them — roleplay them as completely passive, limp, unresponsive."
        _bDruggedEscalation = False
    EndIf
    ; NPC-NPC scene: tell the LLM and show the player what's happening to whom.
    SkyrimNetApi.RegisterEvent("baka_sexlab_trigger", npcNarr, akA1, akA2)
    _Notify(npcNarr)
    _EscalationCleanup(akA1, akA2)
EndFunction

; Restores controls / locks / cooldown after an escalation.  Shared by the
; automatic path above and the async PrismaUI path in _StartSexLabScene.
Function _EscalationCleanup(Actor akA1, Actor akA2)
    ; This used to run immediately when the sex scene STARTED (called right after _StartSexScene, not
    ; after it ends) — meaning IdleForceDefaultState/EvaluatePackage/SetRestrained(False) fired on BOTH
    ; actors, and SNBaka.Locked was cleared, WHILE SexLab/OStim was actively mid-animation. Clearing the
    ; lock is what mattered most: it's the one signal that makes Acheron's poll defer, so clearing it
    ; early let Acheron start trying to manage/recover the same actor SexLab/OStim was still animating —
    ; two systems fighting over one actor mid-scene, a classic crash vector. Wait for the scene to
    ; actually be over (poll the same faction check IsEligible/etc. already use) before touching anything.
    _Log("[SNBaka] _EscalationCleanup: waiting for scene to end. A1=" + akA1.GetDisplayName() + " A2=" + akA2.GetDisplayName())
    ; Same nearby-teammate protection as PlayPairedSequence's own struggle phase, extended through the
    ; actual sex scene too — a downed/occupied actor is vulnerable to being "executed" by an unrelated
    ; mod's own AI-driven action for this whole window, not just during the preceding struggle.
    _ProtectNearbyAllies(akA2, akA1, True, False)
    ; The VICTIM is untouchable for the scene's whole duration, same rule as the struggle phase
    ; (_SetupPair now ghosts both participants): the aggressor's own faction allies won't kill its
    ; prey — a stray ally hit whiffs instead of staggering the animation or feeding OStim a combat
    ; transition mid-thread. The AGGRESSOR stays hittable on purpose: a genuine hit on IT (a rescuer
    ; interceding) is exactly what's allowed to break the scene, per the abort rule below.
    akA2.SetGhost(True)
    ; Ghost stops hits LANDING; Acheron's pacify makes combat IGNORE her outright (same mechanism its
    ; own defeat state uses — "the others stop attacking downed characters"), so attackers drop her as
    ; a target instead of whiffing at her for the whole scene. Scene-scoped: released after the loop.
    _ProtectVictimTargeting(akA2)
    Utility.Wait(2.0)   ; grace period: SexLab/OStim need a moment to add the actors to the scene faction
    ; [S333] a scene handed to SkyrimNet-SexLab starts after its Yes/No and scene picker: wait for it (up to
    ; 90 s) before the end-watch below, else the pair would be released while the player is still choosing.
    Int hw = 0
    While hw < 90 && !IsInSexAnimation(akA2) && StorageUtil.GetFloatValue(akA2, "SNBaka.HandoffAt", -1.0) >= 0.0
        Utility.Wait(1.0)
        hw += 1
    EndWhile
    If hw > 0
        _Log("[SNBaka] _EscalationCleanup: waited " + hw + "s for the handed-off scene to start (in scene=" + IsInSexAnimation(akA2) + ") -- S333")
    EndIf
    StorageUtil.UnsetFloatValue(akA2, "SNBaka.HandoffAt")
    Int waited = 0
    Bool sceneCut = False
    ; Force-stop the scene only when a REAL fight reaches the aggressor -- OStim crashes (confirmed
    ; CrashLoggerSSE, null actor alignment inside OStim's AlignMenu) if combat resettles while its own
    ; thread is running. Same refined rule as _ShouldAbort: combat STATE alone (the aggressor's faction
    ; alarm reacting to its ally attacking this very victim) doesn't count; only a live, non-downed
    ; combat target OTHER than the scene's own victim does -- that's what a genuine interceding hit
    ; produces (the aggressor's target switches to whoever hit it). The victim side isn't checked at
    ; all anymore: they're ghosted above, nothing can land on them.
    While IsInSexAnimation(akA2) && waited < 900 && !sceneCut   ; 15min hard cap (audit: a stuck faction flag pinned a VM thread for up to an hour)
        Actor a1t = akA1.GetCombatTarget()
        If akA1.IsInCombat() && a1t && a1t != akA2 && !a1t.IsDead() && !a1t.IsDisabled() && !_IsDownedAny(a1t)
            _Log("[SNBaka] _EscalationCleanup: " + akA1.GetDisplayName() + " is in a real fight against " + a1t.GetDisplayName() + " mid-scene — force-stopping")
            _StopSexScene(akA2)
            sceneCut = True
        Else
            Utility.Wait(1.0)
            waited += 1
        EndIf
    EndWhile
    _ProtectNearbyAllies(akA2, akA1, False)
    If akA2
        ; Scene over: hold the ghost a few MERCY seconds more before dropping it (no spawn-kills the
        ; frame the protection ends), THEN release the scene-scoped pacify.
        _PostEscapeGrace(akA2)
        _ScenePacifyOff(akA2)   ; S343: end the scene-scoped pacify (DeD Downed, or Acheron's ReleaseActor in 0.5.x)
    EndIf
    If waited >= 900
        _Log("[SNBaka] _EscalationCleanup: WARNING — hit the 15min hard cap still IsInSexAnimation=true; proceeding anyway (stuck scene faction?)")
    Else
        _Log("[SNBaka] _EscalationCleanup: scene ended after " + waited + "s — proceeding with cleanup")
    EndIf
    ; [L2 — docs\MALE_VICTIM_L2_TREATASSEX.md] Scene-end rollback of the TreatAsFemale override
    ; SkyrimNet_BakaSL.StartScene may have applied to the victim at handoff. Flag-gated inside
    ; (SNBakaSL.L2Override): a no-op on female scenes — the female path is byte-identical. Placed
    ; BEFORE the invalid-actor guard so the override never outlives the scene even if the rest of
    ; the cleanup aborts; the guard's early-exit below therefore cannot strand it.
    SkyrimNet_BakaSL.ClearVictimOverride(akA2)
    ; Pending-scene latch (rev-22): scene over (or fell through) — release the pair.
    ; Placed BEFORE the invalid-actor guard so the latch never outlives the
    ; escalation even if the rest of the cleanup aborts (_ClearSceneLatch tolerates
    ; None/disabled actors itself).
    _ClearSceneLatch(akA1, akA2)
    ; Defensive: a long wait is exactly where an actor could go invalid (unloaded, killed, deleted) out
    ; from under us. Every call below assumes both are live; without this guard a None here would throw
    ; the same "call X on a None object" error on every single line for the rest of the function.
    If !akA1 || !akA2 || akA1.IsDisabled() || akA2.IsDisabled()
        _Log("[SNBaka] _EscalationCleanup: ABORTING — an actor went invalid while waiting for the scene to end (A1=" + akA1 + " A2=" + akA2 + ")")
        Return
    EndIf
    ; Restore collision (teammate flag). Cosmetic — order doesn't matter for these two.
    SNBakaUI.SetNoCollision(akA1, False)
    SNBakaUI.SetNoCollision(akA2, False)
    ; Restore any height-match scaling applied for this pair. Also cosmetic.
    _RestoreActorScale(akA1)
    _RestoreActorScale(akA2)
    ; Establish the "don't re-fight this person" relationship BEFORE anything below gives the attacker
    ; back the means to act on hostility (AI control, aggression). Confirmed bug: this used to run AFTER
    ; _HoldActorAI(akA1, False) and _PacifyActor(akA1, False) — a real timing window where the attacker's
    ; AI could re-evaluate combat with its normal aggression already restored and nothing yet telling it
    ; the player/victim was an ally, so it went straight back into combat seconds after the scene ended
    ; (confirmed in logs — Combat_pace, a third-party combat-AI mod, showed the attacker actively pacing
    ; through the entire window right after cleanup). The attacker returns to normal; the DEFEATED victim
    ; stays SUBDUED — "at the attacker's mercy": aggression is NOT restored and they're allied to the
    ; captor so neither re-aggros, until Release or HelpUp frees them.
    ; S397 (user ruling: "I see no need for it to happen in DeD encounters, and it's already causing problems ... Keep it
    ; for pure baka downs with the fix"): a victim DeD Defeat holds (a party defeat, a beaten enemy or bystander, or anyone
    ; on a DeD encounter) gets no ally link - DeD holds everyone itself. A pure Baka down keeps it, recorded so it is undone.
    ; S400 (user: "Yes, skip them"): with DeD Defeat active no scene makes an ally link at all - the victim stays down, so
    ; DeD keeps them unseen and absorbs every blow, and the aggressor bond calms the attacker until the down ends. Without
    ; DeD Defeat the link is still Baka's only guard and is kept (recorded, undone at the end).
    Bool dedDown = _DDActive()
    If dedDown
        Debug.Trace("[SNBaka][DOWNED] no ally link for " + akA1.GetDisplayName() + " -> " + akA2.GetDisplayName() + ": DeD Defeat holds the down -- S400")
    Else
        _AllyLink(akA1, akA2)
    EndIf
    ; SNBaka.Captive used to be set only in this NPC-only branch (SetRelationshipRank on an NPC's OWN
    ; faction/AI disposition is what actually needs the != PlayerRef guard -- the player has no AI to
    ; read it). That bundled the tracking flag in with it by accident: SNBaka.Captive is a plain
    ; narrative/state flag, "is this actor currently a subdued captive", which applies exactly the same
    ; whether the victim is the player or an NPC -- and Acheron's OnActorRescued now depends on it being
    ; accurate for BOTH. Confirmed bug: the player never got flagged, so the premature-AcheronNG-rescue
    ; fix silently didn't apply to the exact player scenario it was built for.
    StorageUtil.SetIntValue(akA2, "SNBaka.Captive", 1)
    If akA2 != PlayerRef && !dedDown
        _AllyLink(akA2, akA1)   ; S397
    EndIf
    _Log("[SNBaka] _EscalationCleanup: relationship rank set (ally) BEFORE releasing AI/aggression — " + akA1 + " <-> " + akA2)
    ; Give the attacker back its AI package (so it resumes normal behavior instead of standing frozen),
    ; but NOT its aggression yet — confirmed in live testing that relationship rank alone isn't reliably
    ; enough to stop the attacker re-engaging (its underlying faction disposition can still read as
    ; hostile). The victim goes right back to being tracked as downed below, so the attacker stays
    ; pacified for exactly as long as the victim stays subdued — _ForceRecover/Acheron's own _Recover
    ; un-pacify the tracked SNBaka.GroundWindowAggressor when the victim is actually freed (HelpUp,
    ; Release, get-up QTE win, or the nobody-around timeout), not here.
    _HoldActorAI(akA1, False)
    _HoldActorAI(akA2, False)
    If akA2 == PlayerRef
        _PacifyActor(akA2, False)
    EndIf
    _Log("[SNBaka] _EscalationCleanup: AI released for " + akA1 + " — aggression stays held until the victim is actually freed")
    If akA1 == PlayerRef || akA2 == PlayerRef
        Game.EnablePlayerControls()
    EndIf
    akA1.SetRestrained(False)
    akA1.SetDontMove(False)
    akA2.SetRestrained(False)
    akA2.SetDontMove(False)
    StorageUtil.SetIntValue(akA1, "SNBaka.Locked",        0)
    StorageUtil.SetIntValue(akA2, "SNBaka.Locked",        0)
    StorageUtil.SetIntValue(akA1, "SNBaka.StopRequested", 0)
    StorageUtil.SetIntValue(akA2, "SNBaka.StopRequested", 0)
    ; Guarantee neither actor is left stuck in a down pose / ground flag after the scene ends.
    StorageUtil.SetIntValue(akA1, "SNBaka.OnGround", 0)
    StorageUtil.SetIntValue(akA2, "SNBaka.OnGround", 0)
    StorageUtil.SetStringValue(akA1, "SNBaka.DownPose", "")
    StorageUtil.SetStringValue(akA2, "SNBaka.DownPose", "")
    Debug.SendAnimationEvent(akA1, "IdleForceDefaultState")
    Debug.SendAnimationEvent(akA2, "IdleForceDefaultState")
    akA1.EvaluatePackage()
    akA2.EvaluatePackage()
    ; RE-DOWN after a defeat-sex scene: the victim (player or NPC) is still a defeated captive, so hand
    ; them back to Acheron (it re-holds + keeps them out of combat, freed only via HelpUp/Release or the
    ; bridge's nobody-around timeout). If Acheron isn't present this no-ops and the pre-existing subdue
    ; state stands. Previously skipped for the player, which is why the PC fully recovered right after sex.
    ; Re-track akA1 as the aggressor for this renewed down cycle — combat was stopped above, so a fresh
    ; GetCombatTarget() capture on Acheron's side would find nothing; set it directly instead, same as
    ; _DefeatGroundWindow does for an initial down. This is also what lets _ForceRecover/_Recover find
    ; akA1 again to finally un-pacify it once the victim is actually freed.
    StorageUtil.SetFormValue(akA2, "SNBaka.GroundWindowAggressor", akA1)
    ; Clean graph reset BEFORE the re-down (same fix as the creature path): OStim's post-scene reset
    ; is async and expression addons fight the skeleton right now — a collapse launched from a dirty
    ; graph intermittently fails to play ("did not animate correctly after the scene").
    Debug.SendAnimationEvent(akA2, "IdleForceDefaultState")
    Utility.Wait(0.5)
    _DelegateDownToAcheron(akA2)
    ; POSE ENFORCEMENT, same as the creature path: force the vanilla bleedout once the async defeat
    ; lands — post-scene graphs regularly eat the native collapse, leaving the victim standing frozen.
    If akA2 != PlayerRef
        Utility.Wait(1.5)
        If !akA2.IsDead()
            ; Respect a stored down pose (TIED victims return to the captured pose, not bleedout).
            String rdPose2 = StorageUtil.GetStringValue(akA2, "SNBaka.DownPose", "")
            If rdPose2 == ""
                rdPose2 = "BleedoutStart"
            EndIf
            Debug.SendAnimationEvent(akA2, rdPose2)
            _Log("[SNBaka] post-scene re-down: pose '" + rdPose2 + "' enforced on " + akA2.GetDisplayName())
        EndIf
    EndIf
    ; Immediate "still down" nudge — same one every other intermediate action gets via UnlockBoth.
    ; Without this, coming back from a sex scene left the LLM waiting on Acheron's own up-to-30s poll
    ; to find out the victim is still down. _CueDecisionIfDowned already no-ops if the victim ISN'T
    ; down (HelpUp/Release already cleared it), so this only fires when there's actually a reason to.
    _CueDecisionIfDowned(akA1, akA2)
    _StartCooldown(akA1)
EndFunction

; Called by SkyrimNet_BakaIntegration.dll when the player finishes the encounter wizard.
; The DLL splits the player's picks into these strings (or role="cancel").
; akAggressor/akVictim are the escalation pair (one is the player).
Function _StartSexLabScene(String role, String intensity, String flavor, String actType, Actor akAggressor, Actor akVictim)
    _Log("[SNBaka] _StartSexLabScene: role=" + role + " intensity=" + intensity + " flavor=" + flavor + " act=" + actType)
    Bool wasDrugged = _bDruggedEscalation
    _bDruggedEscalation = False

    ; ── Cancel: the aggressor changed their mind ─────────────────────────────
    If role == "cancel" || role == ""
        SkyrimNetApi.RegisterEvent("baka_release", \
            akAggressor.GetDisplayName() + " looms over " + akVictim.GetDisplayName() + \
            ", then stops — deciding against it and stepping back.", \
            akAggressor, akVictim)
        _EscalationCleanup(akAggressor, akVictim)
        Return
    EndIf

    ; ── Resolve roles relative to the player ─────────────────────────────────
    Actor npc = akAggressor
    If akAggressor == PlayerRef
        npc = akVictim
    EndIf
    Actor agg = PlayerRef
    Actor vic = npc
    Bool consensual = False
    If role == "they_take_me"
        agg = npc
        vic = PlayerRef
    ElseIf role == "together"
        agg = akAggressor
        vic = None
        consensual = True
    EndIf

    ; ── Normalize the action's act-type + intensity into our SexLab selectors ──
    String sexPos = ""
    If actType == "vaginal"
        sexPos = "vaginal"
    ElseIf actType == "anal" || actType == "painal"
        sexPos = "anal"
    ElseIf actType == "oral"
        sexPos = "oral"
    EndIf
    String sexInt = ""
    If intensity == "rough" || intensity == "brutal"
        sexInt = "aggressive"
    ElseIf intensity == "loving"
        sexInt = "loving"
    EndIf

    ; ── Start the scene (dispatched to the configured framework) ──────────────
    Actor[] sexActors = new Actor[2]
    If consensual
        sexActors[0] = akAggressor
        sexActors[1] = akVictim
    Else
        sexActors[0] = agg
        sexActors[1] = vic
    EndIf
    _StartSexScene(sexActors, vic, agg, sexPos, sexInt)

    ; ── Compose the roleplay narrative for SkyrimNet ─────────────────────────
    String aggName = agg.GetDisplayName()
    String vicName = akVictim.GetDisplayName()
    If !consensual
        vicName = vic.GetDisplayName()
    ElseIf agg == akVictim
        vicName = akAggressor.GetDisplayName()
    EndIf

    ; Present-continuous: the scene is UNFOLDING NOW with these parameters (not a
    ; past/finished statement), so the LLM roleplays it as it happens.
    ; [S333] user ruling: the scene-start line stays (also when a plugin runs the scene) and carries every
    ; choice made in the encounter wizard: who takes whom, how, the circumstance and the act, plus how the
    ; moment came about. SkyrimNet blends it with the plugin's own lines. LLM-facing; DRAFT at the user's pen.
    ; Runtime strings ASCII (the old drugged line carried an em dash).
    String setup = ""
    If consensual
        If intensity == "loving"
            setup = aggName + " and " + vicName + " give in to each other, slow and tender."
        ElseIf intensity == "rough" || intensity == "brutal"
            setup = aggName + " and " + vicName + " give in to each other, hungry and rough."
        Else
            setup = aggName + " and " + vicName + " give in to each other."
        EndIf
    ElseIf flavor == "drugged" || wasDrugged
        setup = vicName + " lies senseless, at " + aggName + "'s mercy."   ; S448 covert
    ElseIf vic == PlayerRef
        setup = aggName + " has overpowered " + vicName + " and pinned them down."
    Else
        setup = aggName + " has " + vicName + " pinned down and overpowered."
    EndIf

    String verb = " is now having sex with "
    If consensual
        If intensity == "loving"
            verb = " is now tenderly making love to "
        ElseIf intensity == "brutal"
            verb = " is now having wild, brutal sex with "
        ElseIf intensity == "rough"
            verb = " is now having rough, eager sex with "
        EndIf
    Else
        If intensity == "brutal"
            verb = " is now violently raping "
        ElseIf intensity == "rough"
            verb = " is now roughly forcing themselves on "
        ElseIf intensity == "loving"
            verb = " is now taking, with a cruel tenderness, "
        Else
            verb = " is now forcing themselves on "
        EndIf
    EndIf

    String typePhrase = ""
    If actType == "anal"
        typePhrase = ", taking them anally"
    ElseIf actType == "painal"
        typePhrase = ", taking them anally, roughly and painfully"
    ElseIf actType == "oral"
        If consensual
            typePhrase = ", " + vicName + " pleasuring them with their mouth"
        Else
            typePhrase = ", forcing " + vicName + " to use their mouth"
        EndIf
    ElseIf actType == "vaginal"
        typePhrase = ", taking them vaginally"
    EndIf

    String flavorPhrase = ""
    If flavor == "drugged" || wasDrugged
        flavorPhrase = ". " + vicName + " is senseless and unaware - roleplay them as limp and unresponsive"   ; S448 covert
    ElseIf flavor == "blackmail"
        If consensual
            flavorPhrase = ", a bargain struck under blackmail hanging over them"
        Else
            flavorPhrase = ", coercing them through blackmail"
        EndIf
    ElseIf flavor == "power"
        If consensual
            flavorPhrase = ", the difference in their power over each other part of the thrill"
        Else
            flavorPhrase = ", abusing a position of power over them"
        EndIf
    ElseIf flavor == "degrading"
        flavorPhrase = ", degrading and humiliating them"
    ElseIf flavor == "gagged"
        flavorPhrase = ", a hand clamped over their mouth to keep them quiet"
    ElseIf flavor == "threatening"
        flavorPhrase = ", threatening them throughout"
    EndIf

    String narrative = setup + " " + aggName + verb + vicName + typePhrase + flavorPhrase + "."
    _Log("[SNBaka] scene narration (role=" + role + " intensity=" + intensity + " flavor=" + flavor + " act=" + actType + "): " + narrative + " -- S333")
    SkyrimNetApi.RegisterEvent("baka_sexlab_trigger", narrative, agg, akVictim)
    _Notify(narrative)

    _EscalationCleanup(akAggressor, akVictim)
EndFunction

; ============================================================
; Action execute functions — called by SkyrimNet YAML actions
;
; All-All notes:
;   • M/F-named and A01/A02-named animations are role-based.
;     Any initiator gender / target gender combination works.
;   • Actions marked [FEMALE TARGET REQUIRED] gate on HasFemaleBody(akTarget)
;     and return silently if the target has a male body.
;     This is an engine-level gate — bFemaleTargetOnly does not control it.
;
; bResistable = True on all panic actions.
; ============================================================

; ╔══════════════════════════════════════════════════════════════════════════╗
; ║  SCENE CUES TO SKYRIMNET — how every action tells the LLM what's going on. ║
; ║  Two cues per scene so the LLM both REACTS live and REMEMBERS it:          ║
; ║   _CueOngoing : a short-lived event that sits in the live SCENE CONTEXT    ║
; ║      for the scene's length, so the victim + nearby NPCs can react WHILE   ║
; ║      it happens. Phrase it present-tense, name who does what to whom, and   ║
; ║      (for forced acts) say the victim is held/helpless so the reaction      ║
; ║      lands. Keyed per-aggressor so it refreshes, not stacks.               ║
; ║   _CueOutcome : ONE persistent event for memory/history, past-tense, with  ║
; ║      the final result. Replaces the old deflating "X lets go" lines.       ║
; ║  sType is the tag the Director keys reactions off:                         ║
; ║   "baka_forced"  = non-consensual (fear/anger expected)                    ║
; ║   "baka_intimate"= consensual (warm/playful expected)                      ║
; ║  Always originator = aggressor, target = victim.                          ║
; ╚══════════════════════════════════════════════════════════════════════════╝
; Roleplay direction appended to every live scene cue: restate WHO is doing it to WHOM, and describe
; each actor's likely emotional state so the LLM voices whichever one it's generating correctly (the
; victim reacts, the aggressor stays in character). Reads in their NAMES so it's unambiguous.
String Function _RoleplayHint(String sType, Actor akAtk, Actor akVic)
    String a = akAtk.GetDisplayName()
    String v = akVic.GetDisplayName()
    If sType == "baka_forced"
        Return " " + a + " is the aggressor forcing this on " + v + ", who is held and cannot get away. " \
            + v + " would likely be anxious, panicking, frightened, angry, or pleading — whatever fits " + v \
            + "'s personality and this moment; " + a + " is in control and acting with intent."
    ElseIf sType == "baka_intimate"
        Return " " + a + " is being affectionate toward " + v + ". " + v + " might respond shyly, warmly, with surprise, flustered, or playfully — depending on how close the two of them are."
    EndIf
    Return ""
EndFunction

Function _CueOngoing(String sType, String sDesc, Actor akAtk, Actor akVic, Float afSeconds = 25.0)
    If _DTQuiet(akAtk) || _DTQuiet(akVic)
        Debug.Trace("[SNBaka][DT] ongoing cue held back during a Dirty Talk approach: " + sType + " -- S486")
        Return
    EndIf
    If akAtk && akVic
        SkyrimNetApi.RegisterShortLivedEvent("baka_scene_" + akAtk.GetFormID(), \
            sType, sDesc + _RoleplayHint(sType, akAtk, akVic), "", (afSeconds * 1000.0) as Int, akAtk, akVic)
        If bDebugLog
            ; RecordAnimation (called just before this) stored the formal interaction name on the aggressor.
            String act = StorageUtil.GetStringValue(akAtk, "SNBaka.LastAnim", "?")
            _Notify("[Baka] " + act + ": " + akAtk.GetDisplayName() + " -> " + akVic.GetDisplayName())
            _Log("[SNBaka][ACTION] interaction=" + act + " type=" + sType \
                + " aggressor=" + akAtk.GetDisplayName() + " target=" + akVic.GetDisplayName() + " | " + sDesc)
        EndIf
    EndIf
EndFunction

Function _CueOutcome(String sType, String sSummary, Actor akAtk, Actor akVic)
    If _DTQuiet(akAtk) || _DTQuiet(akVic)
        Debug.Trace("[SNBaka][DT] outcome cue held back during a Dirty Talk approach: " + sType + " -- S486")
        Return
    EndIf
    If akAtk && akVic
        SkyrimNetApi.RegisterEvent(sType, sSummary, akAtk, akVic)
    EndIf
EndFunction

; Resolves a resistable scene to ONE short outcome line: who won. The attacker-win path runs the
; defeat window (its own cue), so this is mostly the victim-escaped case. Third person, no detail —
; the live cue already said what was happening; here we only state the result.
Function _CueResistOutcome(String sType, Actor akAtk, Actor akVic)
    If !akAtk || !akVic
        Return
    EndIf
    String s
    If _bAELVictimEscaped
        s = akVic.GetDisplayName() + " broke free. It is over."
    Else
        s = akAtk.GetDisplayName() + " overpowered " + akVic.GetDisplayName() + ". It is over."
    EndIf
    _CueOutcome(sType, s, akAtk, akVic)
EndFunction

; Prints where a paired scene actually placed the actors (on-screen + log), so positioning can be
; reported precisely. Gated by bDebugPositions. asAnim = the playing event; afX/afY = requested offsets.
; Clear paired-anim position log. Reports the VICTIM's offset relative to the ATTACKER, with the
; attacker as the origin (0,0,0) facing forward: L/R (left-right), F/B (front-back), U (up), and the
; straight-line distance — plus the offset we ASKED for. This is the only positional log you need to
; tune from: e.g. "R12 F40 U-3 dist 42" = victim is 12 right, 40 in front, 3 below the attacker.
Function _LogPair(String sFn, Actor akAtk, Actor akVic, Float wantX, Float wantY, Float rotOffset, Float aAng)
    If !bDebugPositions || !akAtk || !akVic
        Return
    EndIf
    Float wdx = akVic.GetPositionX() - akAtk.GetPositionX()
    Float wdy = akVic.GetPositionY() - akAtk.GetPositionY()
    Int   dz  = (akVic.GetPositionZ() - akAtk.GetPositionZ()) as Int
    ; rotate the world delta back into the attacker's local frame
    Float lr  = (wdx * Math.Cos(aAng)) - (wdy * Math.Sin(aAng))   ; +right / -left
    Float fb  = (wdx * Math.Sin(aAng)) + (wdy * Math.Cos(aAng))   ; +front / -back
    Int   dist = akAtk.GetDistance(akVic) as Int
    String sLR = "R"
    If lr < 0.0
        sLR = "L"
    EndIf
    String sFB = "F"
    If fb < 0.0
        sFB = "B"
    EndIf
    String msg = sFn + ": victim vs attacker(0,0,0) = " \
        + sLR + (Math.Abs(lr) as Int) + " " + sFB + (Math.Abs(fb) as Int) + " U" + dz \
        + "  dist=" + dist + " rot=" + (rotOffset as Int) \
        + "  [asked R/L=" + (wantX as Int) + " F/B=" + (wantY as Int) + "]"
    ; File log only -- the on-screen _Notify version outlived its usefulness (positions are tuned
    ; now, and the corner message fired on every single paired anim).
    _Log("[SNBaka][POS] " + msg + "  aAng=" + (aAng as Int) \
        + "  ATK=" + akAtk.GetDisplayName() + "  VIC=" + akVic.GetDisplayName())
EndFunction

; REV-146a Task 7 — THE APPROACH WINDOW (user ruling 2026-10-23: "walk, not
; teleport; timeout safety; teleport as backup"). Pair-action positioning
; gains the SitOnLap-precedent pattern BEFORE _SetupPair's snap: the NPC
; actor PATHS toward its partner when out of snap range, arrival is polled,
; and a bounded ~8s real-time budget expires into the EXISTING teleport
; (unchanged fallback of record). The player is never walked (never moved
; by us at all, same rule as _SetupPair). Sentinels per leg: walk issued /
; arrived / timeout->teleport fallback.
Float fApproachSnapDist   = 300.0   ; inside this, the snap teleport is invisible (a step, not a jump)
Float fApproachWalkRadius = 150.0   ; PathToReference stop radius
Float fApproachTimeout    = 8.0     ; real-time budget before the teleport fallback
Float fApproachWalkCeiling = 2000.0 ; REV-146a Task 7: manual (player-initiated) pairs admitted from this far
Function _ApproachWindow(Actor akAtk, Actor akVic, String sFn)
    If !akAtk || !akVic || akAtk == PlayerRef || akVic == PlayerRef
        Return
    EndIf
    Float dist = akAtk.GetDistance(akVic)
    If dist <= fApproachSnapDist
        Return   ; already in snap range -- nothing to walk
    EndIf
    _Log("[SNBaka] walk-approach issued: " + akAtk.GetDisplayName() + " -> " + akVic.GetDisplayName() + " (dist=" + dist as Int + ", timeout=" + fApproachTimeout as Int + "s) [" + sFn + "] -- REV-146a")
    Bool bIssued = akAtk.PathToReference(akVic, fApproachWalkRadius)
    If !bIssued
        _Log("[SNBaka] walk-approach issue FAILED (PathToReference false) -> teleport fallback [" + sFn + "] -- REV-146a")
        Return
    EndIf
    Float deadline = Utility.GetCurrentRealTime() + fApproachTimeout
    Bool bArrived = False
    Bool bAbort = False
    While Utility.GetCurrentRealTime() < deadline && !bArrived && !bAbort
        Utility.Wait(0.25)
        If akAtk.GetDistance(akVic) <= fApproachSnapDist
            bArrived = True
        ElseIf akAtk.IsInCombat() || akVic.IsInCombat() || akAtk.IsDead() || akVic.IsDead()
            bAbort = True   ; safety: any interruption hands straight to the fallback
        EndIf
    EndWhile
    akAtk.PathToReference(akAtk, 10.0)   ; cancel any residual path (self-target = stop)
    If bArrived
        _Log("[SNBaka] walk-approach arrived: " + akAtk.GetDisplayName() + " (dist=" + akAtk.GetDistance(akVic) as Int + ") [" + sFn + "] -- REV-146a")
    Else
        _Log("[SNBaka] walk-approach timeout/interrupt (" + fApproachTimeout as Int + "s) -> teleport fallback [" + sFn + "] -- REV-146a")
    EndIf
EndFunction

; ── Shared paired-anim setup ──────────────────────────────────────────────────────────────────
; ONE model for every paired animation:
;   * The ATTACKER (akAtk) is the origin (0,0,0). An NPC attacker is TELEPORTED onto the victim, so
;     the scene always happens where the victim was standing.
;   * The VICTIM (akVic) is then placed relative to the attacker:
;         xLocal = victim RIGHT(+) / LEFT(-)      yLocal = victim FRONT(+) / BACK(-)
;         rotOffset = victim facing minus attacker facing (180 = facing each other)
;   * The PLAYER is NEVER teleported: as the attacker they stay put and the victim comes to them; as
;     the victim they stay put and the attacker is placed so the victim still lands at the offset.
;   * Hard AI stop: DoNothing package + pacify + restrain + SetDontMove + ghost + vehicle-pin, so no
;     other mod / idle replacer can animate them until the scene ends (undone in _CleanupPair).
; mk1/mk2 are pre-placed XMarkers used to vehicle-pin the attacker/victim. sFn = label for the log.
Function _SetupPair(Actor akAtk, Actor akVic, Float xLocal, Float yLocal, Float rotOffset, \
        Bool bDisableCollision, ObjectReference mk1, ObjectReference mk2, String sFn)
    ; REV-146a Task 7: the approach window runs BEFORE the hard AI stop -- an
    ; NPC actor out of snap range WALKS to its partner first (bounded ~8s real-
    ; time, arrival polled), and the unchanged MoveTo snap below is then a short
    ; final step, not a cross-room jump; on timeout/failure the snap is also
    ; the teleport fallback of record. Applies to daemon pairs and any manual
    ; pair that reaches setup (the player is never walked, never moved).
    _ApproachWindow(akAtk, akVic, sFn)
    Bool atkPlayer = (akAtk == PlayerRef)
    Bool vicPlayer = (akVic == PlayerRef)

    akAtk.StopCombat()
    akAtk.StopCombatAlarm()
    akVic.StopCombat()
    akVic.StopCombatAlarm()
    akAtk.StopTranslation()
    akVic.StopTranslation()
    If !atkPlayer
        akAtk.SetVehicle(None)
    EndIf
    If !vicPlayer
        akVic.SetVehicle(None)
    EndIf
    akAtk.EvaluatePackage()
    akVic.EvaluatePackage()
    Utility.Wait(0.1)

    ; HARD AI STOP first, so nothing else drives them while we position. Fixed order, in order:
    ; calm (StopCombat above + pacify here) -> shrink/remove collision -> ghost + AI-hold + restrain/
    ; DontMove -> THEN reposition -> THEN animate (caller starts the anim after this returns). Ghost/
    ; Restrained/DontMove used to be applied AFTER the MoveTo/SetPosition block below, which left a
    ; ~0.2-0.4s window where a freshly-teleported actor was neither ghosted nor movement-locked yet --
    ; exactly the kind of window where residual AI/physics could nudge them before the pose locks in.
    SNBakaUI.SetNoCollision(akAtk, True)
    SNBakaUI.SetNoCollision(akVic, True)
    _HoldActorAI(akAtk, True)
    _HoldActorAI(akVic, True)
    _PacifyActor(akAtk, True)
    _PacifyActor(akVic, True)
    ; _PacifyActor is ONE-WAY: the actor itself stops fighting, but nothing above stops OTHERS from
    ; still TARGETING the victim mid-struggle (ghost only makes their hits whiff — they keep swinging,
    ; confirmed report). Acheron's native pacify is the two-way state the ground phase already enjoys
    ; ("ignoring & ignored by combat" — enemies drop them as a target entirely), and it's list-based
    ; native state, not a spell that wears off, so one call holds until released in _CleanupPair.
    ; VICTIM only: the AGGRESSOR must stay targetable so a genuinely hostile intercessor can still
    ; break the struggle by hitting IT (same rule as the scene paths). The player variant clears
    ; stale locks instead of pacifying — see _ProtectVictimTargeting.
    _ProtectVictimTargeting(akVic)
    If bDisableCollision
        ; BOTH actors, player included -- the player-victim exception here left them the one attackable
        ; participant in any struggle: confirmed from testing, a second falmer attacked the player
        ; mid-struggle and the hit/stagger broke the animation, three times in one session. Explicit
        ; spec: nobody attacks the victim of an aggression in progress. (The old "player isn't ghosted
        ; so they won't fall" concern predates SetNoCollision being applied unconditionally above --
        ; ghost only gates combat hit processing, not world collision, so there's nothing to fall
        ; through.) _CleanupPair already un-ghosts both actors unconditionally on every exit path.
        ;
        ; EXCEPTION: the in-combat grapple takedown deliberately leaves the player vulnerable -- the
        ; whole point is a real risk/reward mid-fight, not another safe struggle. The TARGET still
        ; always gets ghosted (they're the one being grappled into submission); only the player's own
        ; ghost is skipped, and only for this specific mode.
        If !(_bMidCombatGrappleActive && atkPlayer)
            akAtk.SetGhost(True)
        EndIf
        akVic.SetGhost(True)
    EndIf
    ; Re-stamp the mid-combat hit baseline HERE, not just once back in Subdue/ChokeHug_Execute's own
    ; entry. The caller's stamp happens right after LockBoth, before the target is actually ghosted --
    ; LockBoth's own _CalmForAnim wait plus this function's setup take roughly a real second combined,
    ; during which the target (not yet ghosted) can still land one last swing. That swing then tripped
    ; _ShouldAbort's hit-check the instant the QTE poll started, so the grapple "broke" almost the
    ; moment it began, essentially every time. The target is genuinely locked down as of this line, so
    ; only a hit landing from THIS point on (a real mid-grapple interruption) should count.
    If _bMidCombatGrappleActive && atkPlayer
        _fMidCombatHitBaselineRT = _fLastPlayerHitRT
    EndIf
    If !atkPlayer
        akAtk.SetRestrained(True)
        akAtk.SetDontMove(True)
    EndIf
    If !vicPlayer
        akVic.SetRestrained(True)
        akVic.SetDontMove(True)
    EndIf

    ; --- editable offsets (SNBaka_Offsets.ini, key = sFn). Missing file/key falls back to the passed
    ; defaults, so no .ini == co-located + the action's own facing. x=R/L, y=F/B, z=up/down, rot=facing. ---
    Float ox   = SNBakaUI.GetOffset(sFn, "x",   xLocal)
    Float oy   = SNBakaUI.GetOffset(sFn, "y",   yLocal)
    Float oz   = SNBakaUI.GetOffset(sFn, "z",   0.0)
    Float orot = SNBakaUI.GetOffset(sFn, "rot", rotOffset)
    ; NPC -> PLAYER (player is the victim) can need different alignment than player -> NPC. Prefer a
    ; direction-specific "<sFn>_pcvic" key, falling back to the plain key's value above when it's not
    ; in the .ini — so existing tuning keeps working until a _pcvic override is added.
    If vicPlayer
        String kvic = sFn + "_pcvic"
        ox   = SNBakaUI.GetOffset(kvic, "x",   ox)
        oy   = SNBakaUI.GetOffset(kvic, "y",   oy)
        oz   = SNBakaUI.GetOffset(kvic, "z",   oz)
        orot = SNBakaUI.GetOffset(kvic, "rot", orot)
    EndIf
    ; PLAYER -> NPC (player is the attacker) never had the same per-direction override the victim
    ; case got above — it silently fell back to the plain/NPC-vs-NPC key. Player anchor geometry
    ; (vehicle marker, camera pivot) isn't identical to an NPC attacker's, so give it the same
    ; "<sFn>_pcatk" override lever, symmetric with _pcvic.
    If atkPlayer
        String katk = sFn + "_pcatk"
        ox   = SNBakaUI.GetOffset(katk, "x",   ox)
        oy   = SNBakaUI.GetOffset(katk, "y",   oy)
        oz   = SNBakaUI.GetOffset(katk, "z",   oz)
        orot = SNBakaUI.GetOffset(katk, "rot", orot)
    EndIf

    ; --- anchor on the ATTACKER ---
    Float aAng
    If atkPlayer
        aAng = akAtk.GetAngleZ()                       ; player attacker stays put
    ElseIf !vicPlayer
        akAtk.MoveTo(akVic)                            ; NPC attacker teleports ONTO the victim
        Utility.Wait(0.2)
        aAng = akAtk.GetAngleZ()
    Else
        aAng = akVic.GetAngleZ() - orot                ; player victim: keep the player's facing
    EndIf
    Float vAng = aAng + orot
    Float wdx  = (ox * Math.Cos(aAng)) + (oy * Math.Sin(aAng))
    Float wdy  = (oy * Math.Cos(aAng)) - (ox * Math.Sin(aAng))

    If vicPlayer
        ; never move the player — place the ATTACKER at (victim - offset) so victim ends at +offset.
        ; z: victim is +oz above the attacker, so the attacker sits oz BELOW the (fixed) player.
        akAtk.MoveTo(akVic, -wdx, -wdy, 0.0, False)
        Utility.Wait(0.2)                              ; let havok settle before the final snap
        ; Re-anchor off the PLAYER'S current position (not the just-settled attacker): if the
        ; attacker drifted during the settle wait, re-applying its own (drifted) X/Y here — as a
        ; prior version did — baked that drift in permanently once frozen below. Recomputing from
        ; the fixed player + offset guarantees an exact placement regardless of drift.
        akAtk.SetPosition(akVic.GetPositionX() - wdx, akVic.GetPositionY() - wdy, akVic.GetPositionZ() - oz)
        akAtk.SetAngle(0.0, 0.0, aAng)
    Else
        akAtk.SetAngle(0.0, 0.0, aAng)
        akVic.MoveTo(akAtk, wdx, wdy, 0.0, False)       ; victim to attacker + offset
        Utility.Wait(0.2)                              ; let havok settle before the final snap
        ; Re-anchor off the ATTACKER'S settled position (read fresh, not cached before the wait):
        ; either actor can drift a little during the settle, and the old code only re-snapped Z,
        ; leaving X/Y wherever havok left them — that's the "offset looks off" misalignment.
        akVic.SetPosition(akAtk.GetPositionX() + wdx, akAtk.GetPositionY() + wdy, akAtk.GetPositionZ() + oz)
        akVic.SetAngle(0.0, 0.0, vAng)
    EndIf

    ; --- vehicle-pin BOTH (ghost/restrain/DontMove already applied above, before repositioning) ---
    If mk1
        mk1.MoveTo(akAtk)
        If atkPlayer
            mk1.SetPosition(mk1.GetPositionX(), mk1.GetPositionY(), mk1.GetPositionZ() - 2.0 + _fPlayerZAdjust)
        EndIf
        akAtk.SetVehicle(mk1)
    EndIf
    If mk2
        mk2.MoveTo(akVic)
        If vicPlayer
            mk2.SetPosition(mk2.GetPositionX(), mk2.GetPositionY(), mk2.GetPositionZ() - 2.0 + _fPlayerZAdjust)
        EndIf
        akVic.SetVehicle(mk2)
    EndIf
    If (akAtk == PlayerRef || akVic == PlayerRef) && DeDService.IsVR()   ; S498: the VR camera spin comes from this pin
        Int vrsb = SKSE.GetPluginVersion("VRSceneBridge")
        If vrsb > 0
            Debug.Trace("[SNBaka] pair setup on VR: the player is pinned; VRSceneBridge is loaded (version " + vrsb + ") and holds the camera -- S498")
        Else
            Debug.Trace("[SNBaka] pair setup on VR: the player is pinned; VRSceneBridge is not loaded - the camera may spin unless another fix runs -- S498")
        EndIf
    EndIf
    _HoldPinned(akAtk)
    _HoldPinned(akVic)
    _LogPair(sFn, akAtk, akVic, ox, oy, orot, aAng)
EndFunction

; --- BackHug ---
; Role anims: A1=BaboBackHugStartM/LoopM, A2=BaboBackHugStartF/LoopF
; Works on any gender combination.
Function BackHug_Execute(Actor akInitiator, Actor akTarget)
    _Log("[SNBakaACT] BackHug ENTER")
    If !IsEligible(akInitiator, akTarget, False, "BackHug")   ; S467 the action, for the Ask box
        Return
    EndIf
    _ActionLaneFire(akInitiator, akTarget, "BackHug") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)   ; S467: after the gate
    If !LockBoth(akInitiator, akTarget)
        Return
    EndIf
    RecordAnimation(akInitiator, "BackHug", akTarget.GetDisplayName())
    RecordAnimation(akTarget,    "BackHug", akInitiator.GetDisplayName())
    _CueOngoing("baka_intimate", \
        akInitiator.GetDisplayName() + " holds " + akTarget.GetDisplayName() + " from behind.", \
        akInitiator, akTarget)

    _ClearTearsForAffection(akInitiator, akTarget)
    PlayPairedLoopAnim(akInitiator, akTarget, \
        0.0, 0.0, 0.0, \
        "BaboBackHugStartM",    "BaboBackHugStartF", \
        "BaboBackHugLoopM",     "BaboBackHugLoopF", \
        2.0, fHugLoopDuration)

    _CueOutcome("baka_intimate", \
        akInitiator.GetDisplayName() + " held " + akTarget.GetDisplayName() + " from behind.", \
        akInitiator, akTarget)
    UnlockBoth(akInitiator, akTarget)
EndFunction

; --- BackHugMolest --- [bResistable]
; A1=BaboBackHugMolestStartM/LoopM, A2=BaboBackHugMolestStartF/LoopF
; Works on any gender combination.
Function BackHugMolest_Execute(Actor akInitiator, Actor akTarget)
    _Log("[SNBakaACT] BackHugMolest ENTER")
    If !IsEligible(akInitiator, akTarget, False, "BackHugMolest")   ; S467 the action, for the Ask box
        Return
    EndIf
    _ActionLaneFire(akInitiator, akTarget, "BackHugMolest") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)   ; S467: after the gate
    If !LockBoth(akInitiator, akTarget)
        Return
    EndIf
    RecordAnimation(akInitiator, "BackHugMolest", akTarget.GetDisplayName())
    RecordAnimation(akTarget,    "BackHugMolest", akInitiator.GetDisplayName())
    ; REV-150 4.4: register entry 31 reworded line of record (user's 2026-10-24 pen)
    _CueOngoing("baka_forced", \
        akInitiator.GetDisplayName() + " wrapped " + akTarget.GetDisplayName() + " from behind and helped themselves - roaming hands, no invitation offered.", \
        akInitiator, akTarget)
    PlayPanicSound(akTarget)
    _StartTears(akTarget)

    ; xLocal 4 nudges the attacker laterally; yLocal -55 (behind) is tuned for NPC-NPC. NPC-PC
    ; reads too close, so push the attacker ~8 further back whenever the player is involved.
    Float yMolest = fBackHugSep_NPC        ; see POSITIONING TUNING block at top
    If akInitiator == PlayerRef || akTarget == PlayerRef
        yMolest = fBackHugSep_PC
    EndIf
    ; NOTE: BaboBackHugMolest is authored as a FNIS *sequence* (s -a Start + cyclic Loop), not
    ; basic anims like Struggle/ChokeHug. A FNIS sequence is triggered by the START event ONLY —
    ; FNIS auto-chains to the looping continuation. Sending the Loop event ourselves yanked the
    ; actor out of the running sequence (back to default) — which is why it failed every time.
    ; So pass empty loop names: only Start fires, and the cyclic Loop plays on its own.
    PlayPairedLoopAnim(akInitiator, akTarget, \
        0.0, 0.0, 0.0, \
        "BaboBackHugMolestStartM",  "BaboBackHugMolestStartF", \
        "", "", \
        2.5, fMolestLoopDuration, True)

    ; Respect the QTE: only down the victim if they were actually defeated.  If they
    ; broke free (or weren't pinned), release them — no ground window.
    If _bQTEDefeated
        _bQTEDefeated = False
        _UnlockAttackerOnly(akInitiator)
        _DefeatGroundWindow(akInitiator, akTarget)
    Else
        _CueResistOutcome("baka_forced", akInitiator, akTarget)
        UnlockBoth(akInitiator, akTarget)
    EndIf
EndFunction

; --- FrontHug ---
; A1=BaboFrontHugStartM/LoopM, A2=BaboFrontHugStartF/LoopF
; Works on any gender combination.
Function FrontHug_Execute(Actor akInitiator, Actor akTarget)
    _Log("[SNBakaACT] FrontHug ENTER")
    If !IsEligible(akInitiator, akTarget, False, "FrontHug")   ; S467 the action, for the Ask box
        Return
    EndIf
    _ActionLaneFire(akInitiator, akTarget, "FrontHug") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)   ; S467: after the gate
    If !LockBoth(akInitiator, akTarget)
        Return
    EndIf
    RecordAnimation(akInitiator, "FrontHug", akTarget.GetDisplayName())
    RecordAnimation(akTarget,    "FrontHug", akInitiator.GetDisplayName())
    _CueOngoing("baka_intimate", \
        akInitiator.GetDisplayName() + " embraces " + akTarget.GetDisplayName() + ".", \
        akInitiator, akTarget)

    _ClearTearsForAffection(akInitiator, akTarget)
    PlayPairedLoopAnim(akInitiator, akTarget, \
        0.0, 0.0, 180.0, \
        "BaboFrontHugStartM",   "BaboFrontHugStartF", \
        "BaboFrontHugLoopM",    "BaboFrontHugLoopF", \
        2.0, fHugLoopDuration)

    _CueOutcome("baka_intimate", \
        akInitiator.GetDisplayName() + " and " + akTarget.GetDisplayName() + " shared a close embrace.", \
        akInitiator, akTarget)
    UnlockBoth(akInitiator, akTarget)
EndFunction

; --- ArmHold ---
; Affectionate: the initiator takes the target by the arm and holds them close. Gendered M/F
; parts like the hugs (M = initiator, F = target). Single loopable clip — no separate start/loop.
Function ArmHold_Execute(Actor akInitiator, Actor akTarget)
    _Log("[SNBakaACT] ArmHold ENTER")
    If !IsEligible(akInitiator, akTarget, False, "ArmHold")   ; S467 the action, for the Ask box
        Return
    EndIf
    _ActionLaneFire(akInitiator, akTarget, "ArmHold") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)   ; S467: after the gate
    If !LockBoth(akInitiator, akTarget)
        Return
    EndIf
    RecordAnimation(akInitiator, "ArmHold", akTarget.GetDisplayName())
    RecordAnimation(akTarget,    "ArmHold", akInitiator.GetDisplayName())
    _CueOngoing("baka_intimate", \
        akInitiator.GetDisplayName() + " takes " + akTarget.GetDisplayName() + " gently by the arm and holds them close.", \
        akInitiator, akTarget)
    _ClearTearsForAffection(akInitiator, akTarget)
    PlayPairedSimpleAnim(akInitiator, akTarget, \
        0.0, 0.0, 0.0, \
        "BaboHoldArmM", "BaboHoldArmF", \
        fHugLoopDuration)
    _CueOutcome("baka_intimate", \
        akInitiator.GetDisplayName() + " held " + akTarget.GetDisplayName() + " close by the arm.", \
        akInitiator, akTarget)
    UnlockBoth(akInitiator, akTarget)
EndFunction

; --- KissLove ---
; A1=BaboKissLoveS01/S02_A1, A2=BaboKissLoveS01/S02_A2
; Works on any gender combination.
Function KissLove_Execute(Actor akInitiator, Actor akTarget)
    _Log("[SNBakaACT] KissLove ENTER")
    If !IsEligible(akInitiator, akTarget, False, "KissLove")   ; S467 the action, for the Ask box
        Return
    EndIf
    _ActionLaneFire(akInitiator, akTarget, "KissLove") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)   ; S467: after the gate
    If !LockBoth(akInitiator, akTarget)
        Return
    EndIf
    _KissThirdPerson(akInitiator, akTarget, "KissLove")   ; S470
    RecordAnimation(akInitiator, "KissLove", akTarget.GetDisplayName())
    RecordAnimation(akTarget,    "KissLove", akInitiator.GetDisplayName())
    _CueOngoing("baka_intimate", \
        akInitiator.GetDisplayName() + " kisses " + akTarget.GetDisplayName() + " tenderly.", \
        akInitiator, akTarget)

    String[] a1 = new String[2]
    String[] a2 = new String[2]
    ; A1 animations = female role. Swap when male initiator kisses female target.
    Bool kissSwap = (_SexOf(akInitiator) == 0) && (_SexOf(akTarget) == 1)
    If kissSwap
        a1[0] = "BaboKissLoveS01_A2"
        a1[1] = "BaboKissLoveS02_A2"
        a2[0] = "BaboKissLoveS01_A1"
        a2[1] = "BaboKissLoveS02_A1"
    Else
        a1[0] = "BaboKissLoveS01_A1"
        a1[1] = "BaboKissLoveS02_A1"
        a2[0] = "BaboKissLoveS01_A2"
        a2[1] = "BaboKissLoveS02_A2"
    EndIf

    _ClearTearsForAffection(akInitiator, akTarget)
    PlayPairedSequence(akInitiator, akTarget, 0.0, 0.0, 180.0, a1, a2, fKissLoopDuration)

    _CueOutcome("baka_intimate", \
        akInitiator.GetDisplayName() + " and " + akTarget.GetDisplayName() + " shared a kiss.", \
        akInitiator, akTarget)
    UnlockBoth(akInitiator, akTarget)
EndFunction

; --- ForcedKiss --- [bResistable]
; Uses action-specific resist/stop anims: SLAPForcedKiss01_A1/A2_Resist and _Stop.
; Works on any gender combination.
Function ForcedKiss_Execute(Actor akInitiator, Actor akTarget)
    _Log("[SNBakaACT] ForcedKiss ENTER")
    If !IsEligible(akInitiator, akTarget, False, "ForcedKiss")   ; S467 the action, for the Ask box
        Return
    EndIf
    _ActionLaneFire(akInitiator, akTarget, "ForcedKiss") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)   ; S467: after the gate
    If !LockBoth(akInitiator, akTarget)
        Return
    EndIf
    _KissThirdPerson(akInitiator, akTarget, "ForcedKiss")   ; S470
    RecordAnimation(akInitiator, "ForcedKiss", akTarget.GetDisplayName())
    RecordAnimation(akTarget,    "ForcedKiss", akInitiator.GetDisplayName())
    ; REV-150 4.4: register entry 31 reworded line of record (user's 2026-10-24 pen)
    _CueOngoing("baka_forced", \
        akInitiator.GetDisplayName() + " pressed their lips to " + akTarget.GetDisplayName() + "'s mouth mid-word - the kiss taken, not offered.", \
        akInitiator, akTarget)
    PlayPanicSound(akTarget)
    _StartTears(akTarget)

    ; A2_* = aggressor role, A1_* = passive/victim role (SLAP convention).
    ; Initiator is always the aggressor — always plays A2_*. No QTE.
    ; Face-to-face, very close (kiss).
    Float xKiss = fForcedKissSep_NPC
    If akInitiator == PlayerRef || akTarget == PlayerRef
        xKiss = fForcedKissSep_PC
    EndIf
    ; X axis = front-to-back gap for this SLAP kiss anim (its Y reads as lateral, which put them
    ; side-by-side). Keep yLocal 0 so they stay one directly in front of the other.
    ; bRefreshLoop=True: the SLAP kiss loop exits after one cycle, so re-fire it on a tick to keep
    ; the victim in the pose for the full duration (defaults spelled out to reach the trailing flag).
    PlayPairedLoopAnim(akInitiator, akTarget, \
        0.0, 0.0, 180.0, \
        "SLAPForcedKiss01_A2_S01",    "SLAPForcedKiss01_A1_S01", \
        "SLAPForcedKiss01_A2_Loop",   "SLAPForcedKiss01_A1_Loop", \
        2.0, fKissLoopDuration, \
        False, \
        "Babo_DefeatResist_A1_S1", "Babo_DefeatResist_A2_S1", \
        "Babo_DefeatResist_A1_S2", "Babo_DefeatResist_A2_S2", \
        None, True, True)

    _CueOutcome("baka_forced", \
        akInitiator.GetDisplayName() + " forced a kiss on " + akTarget.GetDisplayName() + " against their will.", \
        akInitiator, akTarget)
    UnlockBoth(akInitiator, akTarget)
EndFunction

; --- TouchBreasts --- [FEMALE TARGET REQUIRED]
; A1=Babo_TouchingBreasts_A01, A2=Babo_TouchingBreasts_A02
Function TouchBreasts_Execute(Actor akInitiator, Actor akTarget)
    _Log("[SNBakaACT] TouchBreasts ENTER")
    If !IsEligible(akInitiator, akTarget, False, "TouchBreasts")   ; S467 the action, for the Ask box
        Return
    EndIf
    _ActionLaneFire(akInitiator, akTarget, "TouchBreasts") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)   ; S467: after the gate
    If !HasFemaleBody(akTarget) && !_DirectorBodyOverride(akInitiator, akTarget)   ; S468
        Return
    EndIf
    If !LockBoth(akInitiator, akTarget)
        Return
    EndIf
    RecordAnimation(akInitiator, "TouchBreasts", akTarget.GetDisplayName())
    RecordAnimation(akTarget,    "TouchBreasts", akInitiator.GetDisplayName())
    _CueOngoing("baka_forced", \
        akInitiator.GetDisplayName() + " gropes " + akTarget.GetDisplayName() + "'s breasts; " + akTarget.GetDisplayName() + " struggles.", \
        akInitiator, akTarget)

    _StartTears(akTarget)
    PlayPairedSimpleAnim(akInitiator, akTarget, \
        0.0, 0.0, 180.0, \
        "Babo_TouchingBreasts_A02", "Babo_TouchingBreasts_A01", \
        fTouchLoopDuration)

    _CueOutcome("baka_forced", \
        akInitiator.GetDisplayName() + " groped " + akTarget.GetDisplayName() + "'s breasts.", \
        akInitiator, akTarget)
    UnlockBoth(akInitiator, akTarget)
EndFunction

; --- SuckBreasts --- [FEMALE TARGET REQUIRED]
; A1=Babo_SuckingBreasts_A01, A2=Babo_SuckingBreasts_A02
Function SuckBreasts_Execute(Actor akInitiator, Actor akTarget)
    _Log("[SNBakaACT] SuckBreasts ENTER")
    If !IsEligible(akInitiator, akTarget, False, "SuckBreasts")   ; S467 the action, for the Ask box
        Return
    EndIf
    _ActionLaneFire(akInitiator, akTarget, "SuckBreasts") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)   ; S467: after the gate
    If !HasFemaleBody(akTarget) && !_DirectorBodyOverride(akInitiator, akTarget)   ; S468
        Return
    EndIf
    If !LockBoth(akInitiator, akTarget)
        Return
    EndIf
    RecordAnimation(akInitiator, "SuckBreasts", akTarget.GetDisplayName())
    RecordAnimation(akTarget,    "SuckBreasts", akInitiator.GetDisplayName())
    ; REV-150 4.4: register entry 31 reworded line of record (user's 2026-10-24 pen)
    _CueOngoing("baka_forced", \
        akInitiator.GetDisplayName() + " bent to " + akTarget.GetDisplayName() + "'s chest, licking and suck at their breasts.", \
        akInitiator, akTarget)

    _StartTears(akTarget)
    PlayPairedSimpleAnim(akInitiator, akTarget, \
        0.0, 0.0, 180.0, \
        "Babo_SuckingBreasts_A02", "Babo_SuckingBreasts_A01", \
        fTouchLoopDuration)

    _CueOutcome("baka_forced", \
        akInitiator.GetDisplayName() + " forced their mouth on " + akTarget.GetDisplayName() + "'s breasts.", \
        akInitiator, akTarget)
    UnlockBoth(akInitiator, akTarget)
EndFunction

; --- ExaminePrivates --- [FEMALE TARGET REQUIRED] [bResistable]
; A1=BaboExaminePussyA1, A2=BaboExaminePussyA2
Function ExaminePrivates_Execute(Actor akInitiator, Actor akTarget)
    _Log("[SNBakaACT] ExaminePrivates ENTER")
    If !IsEligible(akInitiator, akTarget, False, "ExaminePrivates")   ; S467 the action, for the Ask box
        Return
    EndIf
    _ActionLaneFire(akInitiator, akTarget, "ExaminePrivates") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)   ; S467: after the gate
    If !HasFemaleBody(akTarget) && !_DirectorBodyOverride(akInitiator, akTarget)   ; S468
        Return
    EndIf
    If !LockBoth(akInitiator, akTarget)
        Return
    EndIf
    RecordAnimation(akInitiator, "ExaminePrivates", akTarget.GetDisplayName())
    RecordAnimation(akTarget,    "ExaminePrivates", akInitiator.GetDisplayName())
    _CueOngoing("baka_forced", \
        akInitiator.GetDisplayName() + " forces " + akTarget.GetDisplayName() + " open and examines them; " + akTarget.GetDisplayName() + " struggles.", \
        akInitiator, akTarget)
    PlayPanicSound(akTarget)
    _StartTears(akTarget)

    PlayPairedSimpleAnim(akInitiator, akTarget, \
        0.0, 0.0, 180.0, \
        "BaboExaminePussyA2", "BaboExaminePussyA1", \
        fTouchLoopDuration)

    If _bQTEDefeated
        _Log("[SNBaka] Execute: QTE defeated — calling DefeatGroundWindow. attacker=" + akInitiator.GetDisplayName() + " victim=" + akTarget.GetDisplayName())
        _bQTEDefeated = False
        _UnlockAttackerOnly(akInitiator)
        _DefeatGroundWindow(akInitiator, akTarget)
    Else
        _CueResistOutcome("baka_forced", akInitiator, akTarget)
        UnlockBoth(akInitiator, akTarget)
    EndIf
EndFunction

; --- PlayPrivates --- [FEMALE TARGET REQUIRED] [bResistable]
; A1=BaboPlayingPussyA1, A2=BaboPlayingPussyA2
Function PlayPrivates_Execute(Actor akInitiator, Actor akTarget)
    _Log("[SNBakaACT] PlayPrivates ENTER")
    If !IsEligible(akInitiator, akTarget, False, "PlayPrivates")   ; S467 the action, for the Ask box
        Return
    EndIf
    _ActionLaneFire(akInitiator, akTarget, "PlayPrivates") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)   ; S467: after the gate
    If !HasFemaleBody(akTarget) && !_DirectorBodyOverride(akInitiator, akTarget)   ; S468
        Return
    EndIf
    If !LockBoth(akInitiator, akTarget)
        Return
    EndIf
    RecordAnimation(akInitiator, "PlayPrivates", akTarget.GetDisplayName())
    RecordAnimation(akTarget,    "PlayPrivates", akInitiator.GetDisplayName())
    _CueOngoing("baka_forced", \
        akInitiator.GetDisplayName() + " gropes " + akTarget.GetDisplayName() + " between the legs; " + akTarget.GetDisplayName() + " struggles.", \
        akInitiator, akTarget)
    PlayPanicSound(akTarget)
    _StartTears(akTarget)

    ; No QTE — Play Privates just plays the loop, then releases (no knockdown).
    PlayPairedSimpleAnim(akInitiator, akTarget, \
        0.0, 0.0, 180.0, \
        "BaboPlayingPussyA2", "BaboPlayingPussyA1", \
        fTouchLoopDuration, False)
    _CueResistOutcome("baka_forced", akInitiator, akTarget)
    UnlockBoth(akInitiator, akTarget)
EndFunction

; --- OralOnTarget --- [FEMALE TARGET REQUIRED]
; A1=BaboSuckingPussyA01, A2=BaboSuckingPussyA02
Function OralOnTarget_Execute(Actor akInitiator, Actor akTarget)
    _Log("[SNBakaACT] OralOnTarget ENTER")
    If !IsEligible(akInitiator, akTarget, False, "OralOnTarget")   ; S467 the action, for the Ask box
        Return
    EndIf
    _ActionLaneFire(akInitiator, akTarget, "OralOnTarget") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)   ; S467: after the gate
    If !HasFemaleBody(akTarget) && !_DirectorBodyOverride(akInitiator, akTarget)   ; S468
        Return
    EndIf
    If !LockBoth(akInitiator, akTarget)
        Return
    EndIf
    RecordAnimation(akInitiator, "OralOnTarget", akTarget.GetDisplayName())
    RecordAnimation(akTarget,    "OralOnTarget", akInitiator.GetDisplayName())
    ; REV-150 4.4: register entry 31 reworded line of record (user's 2026-10-24 pen)
    _CueOngoing("baka_forced", \
        akInitiator.GetDisplayName() + " dropped to their knees for " + akTarget.GetDisplayName() + " - sucking at their privates.", \
        akInitiator, akTarget)

    _StartTears(akTarget)
    PlayPairedSimpleAnim(akInitiator, akTarget, \
        0.0, 0.0, 180.0, \
        "BaboSuckingPussyA02", "BaboSuckingPussyA01", \
        fTouchLoopDuration)

    _CueOutcome("baka_forced", \
        akInitiator.GetDisplayName() + " forced oral on " + akTarget.GetDisplayName() + ".", \
        akInitiator, akTarget)
    UnlockBoth(akInitiator, akTarget)
EndFunction

; --- Spanking ---
; A1=BaboSpankingM, A2=BaboSpankingF
; Works on any gender combination.
Function Spanking_Execute(Actor akInitiator, Actor akTarget)
    _ActionLaneFire(akInitiator, akTarget, "Spanking") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)
    _Log("[SNBakaACT] Spanking ENTER")
    If IsInSexAnimation(akInitiator) || IsInSexAnimation(akTarget)
        SpankTarget_Execute(akInitiator, akTarget, True)
        Return
    EndIf
    If !IsEligible(akInitiator, akTarget, False, "Spanking")   ; S467 the action, for the Ask box
        Return
    EndIf
    If !LockBoth(akInitiator, akTarget)
        Return
    EndIf
    RecordAnimation(akInitiator, "Spanking", akTarget.GetDisplayName())
    RecordAnimation(akTarget,    "Spanking", akInitiator.GetDisplayName())
    _CueOngoing("baka_forced", \
        akInitiator.GetDisplayName() + " spanks " + akTarget.GetDisplayName() + ".", \
        akInitiator, akTarget)
    ; No slap here — the Babo spanking anim plays its own impact, so ours would
    ; double it.  abMoanAtMid=True plays the MOAN ~halfway through (near the impact).
    PlayPairedSimpleAnim(akInitiator, akTarget, \
        0.0, 0.0, 0.0, \
        "BaboSpankingM", "BaboSpankingF", \
        1.0, False, False, True)

    ApplySpankMark(akTarget)
    ApplyFaceMarks(akTarget)
    _StartTears(akTarget)
    ; Every DIRECT spank path (SpankTarget/SlapFace/SlapBreast) records this, but the paired-anim
    ; path never did -- confirmed live: get_spank_state kept reporting has_been_spanked=False (with
    ; the mark overlay applied!) minutes after two of these spanks, so the decorator's "was just
    ; spanked, sting is immediate, reaction unresolved" prompt block -- the dedicated signal that
    ; makes the LLM actually react to a spank -- never activated for menu/LLM spanks.
    RecordSpank(akTarget, akInitiator.GetDisplayName())

    _CueOutcome("baka_forced", \
        akInitiator.GetDisplayName() + " spanked " + akTarget.GetDisplayName() + ".", \
        akInitiator, akTarget)
    UnlockBoth(akInitiator, akTarget)
EndFunction

; --- WombHit --- [bResistable]
; A1=BaboWombHitM (single shot), A2=BaboWombHit (start) + BaboWombHitLoop
; Works on any gender combination.
Function WombHit_Execute(Actor akInitiator, Actor akTarget)
    _Log("[SNBakaACT] WombHit ENTER")
    If !IsEligible(akInitiator, akTarget, False, "WombHit")   ; S467 the action, for the Ask box
        Return
    EndIf
    _ActionLaneFire(akInitiator, akTarget, "WombHit") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)   ; S467: after the gate
    If !LockBoth(akInitiator, akTarget)
        Return
    EndIf
    RecordAnimation(akInitiator, "WombHit", akTarget.GetDisplayName())
    RecordAnimation(akTarget,    "WombHit", akInitiator.GetDisplayName())
    ; REV-150 4.4: register entry 31 reworded line of record (user's 2026-10-24 pen)
    _CueOngoing("baka_forced", \
        akInitiator.GetDisplayName() + " drove a low, punishing blow into " + akTarget.GetDisplayName() + "'s lower belly - they double over in pain.", \
        akInitiator, akTarget)
    _StartTears(akTarget)
    ; _bQTEDefeated=True so _CleanupPair (inside PlayPairedLoopAnim) skips standing the victim
    ; back up — otherwise the womb-hit victim won't stay down for _DefeatGroundWindow/_Bleedout.
    _bQTEDefeated = True
    ; Sound plays at impact moment (when loop phase starts), not before wind-up.
    PlayPairedLoopAnim(akInitiator, akTarget, \
        0.0, 0.0, 180.0, \
        "BaboWombHitM", "BaboWombHit", \
        "BaboWombHitM", "BaboWombHitLoop", \
        1.0, 0.5, False, \
        "Babo_DefeatResist_A1_S1", "Babo_DefeatResist_A2_S1", \
        "Babo_DefeatResist_A1_S2", "Babo_DefeatResist_A2_S2", \
        akTarget)

    _bQTEDefeated = False
    _UnlockAttackerOnly(akInitiator)
    _DefeatGroundWindow(akInitiator, akTarget)
EndFunction

; --- Flirt ---
; A1=Babo_Flirt_A02/A02D (performer — the one flirting), A2=Babo_Flirt_A01 (observer)
; Works on any gender combination.
Function Flirt_Execute(Actor akInitiator, Actor akTarget)
    _Log("[SNBakaACT] Flirt ENTER")
    If !IsEligible(akInitiator, akTarget, False, "Flirt")   ; S467 the action, for the Ask box
        Return
    EndIf
    _ActionLaneFire(akInitiator, akTarget, "Flirt") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)   ; S467: after the gate
    If !LockBoth(akInitiator, akTarget)
        Return
    EndIf
    RecordAnimation(akInitiator, "Flirt", akTarget.GetDisplayName())
    RecordAnimation(akTarget,    "Flirt", akInitiator.GetDisplayName())
    _ClearTearsForAffection(akInitiator, akTarget)
    _CueOngoing("baka_intimate", \
        akInitiator.GetDisplayName() + " flirts with " + akTarget.GetDisplayName() + ".", \
        akInitiator, akTarget)

    String[] a1 = new String[2]
    String[] a2 = new String[2]
    a1[0] = "Babo_Flirt_A02D"
    a1[1] = "Babo_Flirt_A02"
    a2[0] = "Babo_Flirt_A01"
    a2[1] = "Babo_Flirt_A01"

    ; X axis = front-to-back for this anim family (its baked root rotation makes marker-X read as
    ; forward). Negative pulls the flirted partner up to match the performer's arm. The player path
    ; (anchorOnPlayer) already looked right, so it keeps its own value (fFlirtSep_PC, default 0).
    Float xFlirt = fFlirtSep_NPC
    If akInitiator == PlayerRef || akTarget == PlayerRef
        xFlirt = fFlirtSep_PC
    EndIf
    PlayPairedSequence(akInitiator, akTarget, 0.0, 0.0, 0.0, a1, a2, fTouchLoopDuration)
    ; Mark that this actor flirted — unlocks the flirt escalations (face/breast/pussy) for a while.
    StorageUtil.SetFloatValue(akInitiator, "SNBaka.LastFlirt", Utility.GetCurrentGameTime())

    _CueOutcome("baka_intimate", \
        akInitiator.GetDisplayName() + " flirted with " + akTarget.GetDisplayName() + ".", \
        akInitiator, akTarget)
    UnlockBoth(akInitiator, akTarget)
EndFunction

; ── Flirt escalations ────────────────────────────────────────────────────────
; Unlocked only AFTER a base Flirt (gated by the baka_flirted decorator on the speaker).
; The speaker is the active toucher (A01); the target is touched (A02); face-to-face (rot 180).
String Function GetFlirted(Actor akActor)
    If !akActor
        Return "false"
    EndIf
    Float last = StorageUtil.GetFloatValue(akActor, "SNBaka.LastFlirt", 0.0)
    ; ~2 game-hours window so the escalation stays available through the conversation.
    If last > 0.0 && (Utility.GetCurrentGameTime() - last) < 0.0833
        Return "true"
    EndIf
    Return "false"
EndFunction

Function _FlirtEscalate(Actor akInitiator, Actor akTarget, String animA1, String animA2, String what, Float rotOffset = 180.0)
    If !IsEligible(akInitiator, akTarget, False, StringUtil.Substring(animA1, 5, StringUtil.GetLength(animA1) - 9))   ; S467 the action, for the Ask box
        Return
    EndIf
    If !LockBoth(akInitiator, akTarget)
        Return
    EndIf
    RecordAnimation(akInitiator, "Flirt", akTarget.GetDisplayName())
    _CueOngoing("baka_intimate", \
        akInitiator.GetDisplayName() + " " + what + " " + akTarget.GetDisplayName() + ".", \
        akInitiator, akTarget)
    _ClearTearsForAffection(akInitiator, akTarget)
    ; animA1 is played by the INITIATOR (the toucher); pass the toucher-role anim there.
    PlayPairedSimpleAnim(akInitiator, akTarget, 0.0, 0.0, rotOffset, animA1, animA2, fTouchLoopDuration)
    ; Keep the escalation window alive so the chain can continue.
    StorageUtil.SetFloatValue(akInitiator, "SNBaka.LastFlirt", Utility.GetCurrentGameTime())
    _CueOutcome("baka_intimate", \
        akInitiator.GetDisplayName() + " and " + akTarget.GetDisplayName() + " shared a charged, intimate moment.", \
        akInitiator, akTarget)
    UnlockBoth(akInitiator, akTarget)
EndFunction

; Initiator plays the _A02 (toucher) role; target plays _A01. Caress = face-to-face (rot 180);
; tease breasts/below = same direction (rot 0), with the initiator behind for "below".
Function FlirtFace_Execute(Actor akInitiator, Actor akTarget)
    _ActionLaneFire(akInitiator, akTarget, "FlirtFace") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)
    _Log("[SNBakaACT] FlirtFace ENTER")
    _FlirtEscalate(akInitiator, akTarget, "Babo_FlirtFace_A02", "Babo_FlirtFace_A01", "tenderly caresses the face of", 180.0)
EndFunction

Function FlirtBreast_Execute(Actor akInitiator, Actor akTarget)
    _ActionLaneFire(akInitiator, akTarget, "FlirtBreast") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)
    _Log("[SNBakaACT] FlirtBreast ENTER")
    _FlirtEscalate(akInitiator, akTarget, "Babo_FlirtBreast_A02", "Babo_FlirtBreast_A01", "playfully fondles the breasts of", 0.0)
EndFunction

Function FlirtPussy_Execute(Actor akInitiator, Actor akTarget)
    _ActionLaneFire(akInitiator, akTarget, "FlirtPussy") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)
    _Log("[SNBakaACT] FlirtPussy ENTER")
    _FlirtEscalate(akInitiator, akTarget, "Babo_FlirtPussy_A02", "Babo_FlirtPussy_A01", "slips a hand between the legs of", 0.0)
EndFunction

; Stops the LLM from looping "inspect" forever on a downed victim. Returns False if the inspect
; should be SKIPPED (already inspected enough this down) — and nudges the aggressor to do something
; else. When it proceeds on a downed victim it bumps the count AND keeps their down-timer alive
; (so they stay protected while real interactions happen).
Bool Function _InspectGuard(Actor akInitiator, Actor akTarget)
    If !_IsDownedAny(akTarget)
        Return True
    EndIf
    Int ic = StorageUtil.GetIntValue(akTarget, "SNBaka.InspectCount", 0)
    If ic >= 2
        SkyrimNetApi.RegisterEvent("baka_forced", \
            akInitiator.GetDisplayName() + " has already looked " + akTarget.GetDisplayName() + " over thoroughly — there is nothing more to learn from inspecting again. Time to escalate, take what is wanted, or move on.", \
            akInitiator, akTarget)
        _Log("[SNBaka] _InspectGuard: inspect loop capped on " + akTarget.GetDisplayName())
        Return False
    EndIf
    StorageUtil.SetIntValue(akTarget, "SNBaka.InspectCount", ic + 1)
    _bResetDownWindow = True
    Return True
EndFunction

; --- CapturedInspect --- [FEMALE TARGET REQUIRED] [bResistable]
; Sequence includes CapturedBoob and CapturedPussy stages — requires female A2.
Function CapturedInspect_Execute(Actor akInitiator, Actor akTarget)
    _Log("[SNBakaACT] CapturedInspect ENTER")
    If !IsEligible(akInitiator, akTarget, False, "CapturedInspect")   ; S467 the action, for the Ask box
        Return
    EndIf
    _ActionLaneFire(akInitiator, akTarget, "CapturedInspect") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)   ; S467: after the gate
    If !HasFemaleBody(akTarget) && !_DirectorBodyOverride(akInitiator, akTarget)   ; S468
        Return
    EndIf
    If !_InspectGuard(akInitiator, akTarget)
        Return
    EndIf
    If !LockBoth(akInitiator, akTarget)
        Return
    EndIf
    RecordAnimation(akInitiator, "CapturedInspect", akTarget.GetDisplayName())
    RecordAnimation(akTarget,    "CapturedInspect", akInitiator.GetDisplayName())
    _CueOngoing("baka_forced", \
        akInitiator.GetDisplayName() + " inspects captured " + akTarget.GetDisplayName() + "'s body; " + akTarget.GetDisplayName() + " struggles.", \
        akInitiator, akTarget)
    PlayPanicSound(akTarget)
    _StartTears(akTarget)

    String[] a1 = new String[3]
    String[] a2 = new String[3]
    a1[0] = "Babo_Captured_A2"
    a1[1] = "Babo_CapturedBoob_A2"
    a1[2] = "Babo_CapturedPussy_A2"
    a2[0] = "Babo_Captured_A1"
    a2[1] = "Babo_CapturedBoob_A1"
    a2[2] = "Babo_CapturedPussy_A1"

    ; No QTE and no knockdown from the menu — play the sequence through, then release.
    ; (The downed-victim re-down version is _DownedReplay, used by the second menu.)
    PlayPairedSequence(akInitiator, akTarget, 0.0, 0.0, 180.0, a1, a2, fSequenceStageTimer, False)
    _CueResistOutcome("baka_forced", akInitiator, akTarget)
    UnlockBoth(akInitiator, akTarget)
EndFunction

; --- Investigate --- [FEMALE TARGET REQUIRED] [bResistable]
; Thorough 3-stage inspection — requires female A2.
Function Investigate_Execute(Actor akInitiator, Actor akTarget)
    _Log("[SNBakaACT] Investigate ENTER")
    If !IsEligible(akInitiator, akTarget, False, "Investigate")   ; S467 the action, for the Ask box
        Return
    EndIf
    _ActionLaneFire(akInitiator, akTarget, "Investigate") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)   ; S467: after the gate
    If !HasFemaleBody(akTarget) && !_DirectorBodyOverride(akInitiator, akTarget)   ; S468
        Return
    EndIf
    If !_InspectGuard(akInitiator, akTarget)
        Return
    EndIf
    If !LockBoth(akInitiator, akTarget)
        Return
    EndIf
    RecordAnimation(akInitiator, "Investigate", akTarget.GetDisplayName())
    RecordAnimation(akTarget,    "Investigate", akInitiator.GetDisplayName())
    _CueOngoing("baka_forced", \
        akInitiator.GetDisplayName() + " inspects " + akTarget.GetDisplayName() + "'s body; " + akTarget.GetDisplayName() + " struggles.", \
        akInitiator, akTarget)
    PlayPanicSound(akTarget)
    _StartTears(akTarget)

    String[] a1 = new String[3]
    String[] a2 = new String[3]
    a1[0] = "Babo_Investigation_S01_A02"
    a1[1] = "Babo_Investigation_S02_A02"
    a1[2] = "Babo_Investigation_S03_A02"
    a2[0] = "Babo_Investigation_S01_A01"
    a2[1] = "Babo_Investigation_S02_A01"
    a2[2] = "Babo_Investigation_S03_A01"

    ; No QTE and no knockdown from the menu — play the sequence through, then release.
    ; (The downed-victim re-down version is _DownedReplay, used by the second menu.)
    ; Investigation stage 0 is authored with the aggressor turned 180; force only akA1 flipped
    ; on stage 0 (afA1Stage0Rot=180), restored from stage 1 on. Stages 2-3 already look right.
    PlayPairedSequence(akInitiator, akTarget, 0.0, 0.0, 180.0, a1, a2, fSequenceStageTimer, False, True, 180.0)
    _CueResistOutcome("baka_forced", akInitiator, akTarget)
    UnlockBoth(akInitiator, akTarget)
EndFunction

; SkyrimNet's PapyrusQuestAction dispatch validates parameterMapping count against the TARGET
; function's own parameter count -- Papyrus default values (abFromHit below) don't exempt a trailing
; parameter from that check the way a direct Papyrus-to-Papyrus call would. Confirmed live error:
; "Parameter mapping count (2) doesn't match function parameter count (3) for action 'PinHelpless'"
; -- both down_pin.yaml (PinHelpless) and struggle.yaml (Struggle) declare only 2 mapped parameters
; against Struggle_Execute's 3, silently failing to dispatch for every LLM/NPC-initiated call. Two-
; parameter wrapper gives both YAML actions an exact signature match instead.
Function PinHelpless_Execute(Actor akInitiator, Actor akTarget)
    _ActionLaneFire(akInitiator, akTarget, "PinHelpless") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)
    Struggle_Execute(akInitiator, akTarget, False)
EndFunction

; --- Subdue --- [bResistable] -- in-combat grapple takedown menu only, not LLM/YAML-facing.
; Same "Babo_DefeatResist_A1_S1"/"A2_S1" crouching-straddler/pinned-down pose _DoEscalation already
; uses to force a DOWNED victim onto the ground before a scene -- reused here as the takedown itself,
; made resistable (the target isn't already beaten in this context, so they get a real chance to
; fight it off). One static hold via PlayPairedSimpleAnim, not a 5-stage sequence -- both faster on
; its own merits and immune to PlayPairedSequence's per-stage pacing entirely.
Function Subdue_Execute(Actor akInitiator, Actor akTarget, Bool abFromHit = False)
    _Log("[SNBakaACT] Subdue ENTER")
    If !IsEligible(akInitiator, akTarget, abFromHit, "Subdue")   ; S467 the action, for the Ask box
        Return
    EndIf
    _ActionLaneFire(akInitiator, akTarget, "Subdue") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)   ; S467: after the gate
    If !LockBoth(akInitiator, akTarget)
        Return
    EndIf
    ; Cache locally: _CleanupPair (run inside PlayPairedSimpleAnim, below) already clears
    ; _bMidCombatGrappleActive before control returns here, so the module var can't be trusted
    ; for the post-anim outcome branch — only this local snapshot can.
    Bool wasMidCombat = False
    If abFromHit && akInitiator == PlayerRef
        _bMidCombatGrappleActive = True
        _fMidCombatHitBaselineRT = _fLastPlayerHitRT
        wasMidCombat = True
    EndIf
    RecordAnimation(akInitiator, "Subdue", akTarget.GetDisplayName())
    RecordAnimation(akTarget,    "Subdue", akInitiator.GetDisplayName())
    ; REV-150 4.4: register entry 31 reworded line of record (user's 2026-10-24 pen)
    _CueOngoing("baka_forced", \
        akInitiator.GetDisplayName() + " pinned " + akTarget.GetDisplayName() + " flat and kept them there - not allowing them to rise.", \
        akInitiator, akTarget)
    _StartTears(akTarget)
    If bExpressionsEnabled
        _ApplyMoodExpression(akTarget, "afraid")
    EndIf

    ; A decisive mid-fight takedown reads as fast, not a leisurely molest hold — fMolestLoopDuration
    ; (8s, tuned for the non-combat context) stays untouched for every other caller. 2.5 (2.2s of
    ; actual AEL window after the 0.3s pre-QTE delay) was cut too far: confirmed live, the AEL Flash
    ; QTE never once completed in that window -- every attempt timed out before the overlay could
    ; register a result (compare Choke Behind's PlayPairedSequence maxWait, ~15s, never touched).
    ; 5.0 (4.7s of real QTE window) still lands far under the original 8s while giving AEL room to
    ; actually resolve a genuine win or loss instead of always timing out to "escaped".
    Float subdueDuration = fMolestLoopDuration
    If wasMidCombat
        subdueDuration = 5.0
    EndIf

    ; rotOffset=0 (not 180): per _SetupPair's own convention ("0 = same dir as A2, 180 = facing A2"),
    ; this is a from-behind/on-top takedown pose, not a face-to-face one. The 180 default previously
    ; here was copied blind from _DoEscalation's OWN inline positioning math, which anchors off the
    ; VICTIM (already downed, stationary) — a different coordinate convention than _SetupPair's
    ; attacker-anchored one used here. Confirmed wrong live (victim faced 180 off).
    PlayPairedSimpleAnim(akInitiator, akTarget, \
        0.0, 0.0, 0.0, \
        "Babo_DefeatResist_A2_S1", "Babo_DefeatResist_A1_S1", \
        subdueDuration, True)

    If _bQTEDefeated
        _Log("[SNBaka] Subdue: QTE defeated — calling DefeatGroundWindow. attacker=" + akInitiator.GetDisplayName() + " victim=" + akTarget.GetDisplayName())
        _bQTEDefeated = False
        _UnlockAttackerOnly(akInitiator)
        _DefeatGroundWindow(akInitiator, akTarget)
    Else
        If wasMidCombat
            ; The target broke free of a live grapple attempt — not a "loser recovering from a struggle"
            ; (_RecoveryPeriod would shove them into ANOTHER ~10s restrained/bleedout hold, reading as
            ; "calm"/helpless). Dispel the Calm LockBoth/_SetupPair applied and force them straight back
            ; into combat — a hostile target that resisted should still be fighting, not standing dazed.
            _Log("[SNBaka] Subdue outcome: mid-combat grapple broken — releasing " + akTarget.GetDisplayName() + " back to combat (not a defeat)")
            If SNBakaCalm
                akTarget.DispelSpell(SNBakaCalm)
            EndIf
            akTarget.StartCombat(akInitiator)
        ElseIf !_bAELVictimEscaped
            _Log("[SNBaka] Subdue outcome: attacker won the exchange (not a fresh QTE-defeat) — _RecoveryPeriod on " + akTarget)
            _RecoveryPeriod(akTarget, akInitiator, 10.0)
        ElseIf _IsDownedAny(akTarget)
            _Log("[SNBaka] Subdue outcome: victim escaped AND was already downed — _ForceRecover on " + akTarget)
            _ForceRecover(akTarget)
        Else
            _Log("[SNBaka] Subdue outcome: victim escaped, was not downed to begin with — no recovery action needed")
        EndIf
        _CueResistOutcome("baka_forced", akInitiator, akTarget)
        If bExpressionsEnabled
            _ClearExpression(akTarget)
        EndIf
        UnlockBoth(akInitiator, akTarget)
    EndIf
EndFunction

; --- Struggle --- [bResistable]
; 5-stage grapple. Works on any gender combination.
; abFromHit: set ONLY by the on-hit mid-combat path (OnCreatureHitFollower's humanoid branch) --
; relaxes IsEligible's attacker-in-combat gate for exactly that call, since a struggle triggered BY a
; combat hit is mid-combat by definition. YAML invocations go through PinHelpless_Execute above
; instead (SkyrimNet's own dispatcher needs an exact parameter-count match, see that function).
Function Struggle_Execute(Actor akInitiator, Actor akTarget, Bool abFromHit = False)
    _Log("[SNBakaACT] Struggle ENTER")
    If !IsEligible(akInitiator, akTarget, abFromHit, "Struggle")   ; S467 the action, for the Ask box
        Return
    EndIf
    _ActionLaneFire(akInitiator, akTarget, "Struggle") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)   ; S467: after the gate
    ; S384 (user ruling: an optional bounty when the player forces a struggle on a downed bystander): DeD Downed decides
    If akInitiator == PlayerRef && akTarget != PlayerRef && !akTarget.IsPlayerTeammate() && _DDActive()
        If DeDService.GetDownedPhase(akTarget) > 0
            akTarget.SendModEvent("DeD_DownedPlayerAssault", "struggle", 0.0)
            Debug.Trace("[SNBaka][DOWNED] the player's struggle on the downed " + akTarget.GetDisplayName() + " told to DeD Downed -- S384")
        EndIf
    EndIf
    If !LockBoth(akInitiator, akTarget)
        Return
    EndIf
    ; In-combat grapple takedown (interact power's Grapple menu, NOT the reactive on-hit pipeline
    ; where an NPC/creature aggressor is the one passing abFromHit=True): only the player initiating
    ; while abFromHit is set means this specific call is that path. Drives _SetupPair's ghost
    ; exemption and _ShouldAbort's new hit-abort check for the duration of this one animation.
    If abFromHit && akInitiator == PlayerRef
        _bMidCombatGrappleActive = True
        _fMidCombatHitBaselineRT = _fLastPlayerHitRT
    EndIf
    RecordAnimation(akInitiator, "Struggle", akTarget.GetDisplayName())
    RecordAnimation(akTarget,    "Struggle", akInitiator.GetDisplayName())
    ; REV-150 4.4: register entry 31 reworded line of record (user's 2026-10-24 pen)
    _CueOngoing("baka_forced", \
        akInitiator.GetDisplayName() + " grappled " + akTarget.GetDisplayName() + " into a struggle - the stronger will decides the terms.", \
        akInitiator, akTarget)
    _StartTears(akTarget)
    If bExpressionsEnabled
        _ApplyMoodExpression(akTarget, "afraid")
    EndIf

    String[] a1 = new String[5]
    String[] a2 = new String[5]
    a1[0] = "Babo_Struggle_S01_A02"
    a1[1] = "Babo_Struggle_S02_A02"
    a1[2] = "Babo_Struggle_S03_A02"
    a1[3] = "Babo_Struggle_S04_A02"
    a1[4] = "Babo_Struggle_S05_A02"
    a2[0] = "Babo_Struggle_S01_A01"
    a2[1] = "Babo_Struggle_S02_A01"
    a2[2] = "Babo_Struggle_S03_A01"
    a2[3] = "Babo_Struggle_S04_A01"
    a2[4] = "Babo_Struggle_S05_A01"

    ; New convention: the victim sits FRONT-LEFT of the attacker. fStruggleSep_* = how far in FRONT
    ; (yLocal +), fStruggleLeft = how far to the LEFT (xLocal -). Co-located is 0,0; tune from the
    ; "[Baka] Sequence ...: victim vs attacker(0,0,0) = L.. F.." log line.
    Float yFront = fStruggleSep_NPC
    If akInitiator == PlayerRef            ; player is the attacker
        yFront = fStruggleSep_PCAtk
    ElseIf akTarget == PlayerRef           ; player is the victim
        yFront = fStruggleSep_PCVic
    EndIf
    PlayPairedSequence(akInitiator, akTarget, fStruggleLeft, yFront, 0.0, a1, a2, fSequenceStageTimer, True)

    If _bDTApproachRun && _bDTForceIssue   ; S494e (the user): the forced issue ends the usual way (a win -> the downed state)
        If _bQTEDefeated || !_bAELVictimEscaped
            _sDTOutcome = "won"
        Else
            _sDTOutcome = "escaped"
            Debug.Notification(akTarget.GetDisplayName() + " is not interested and shakes you off.")
        EndIf
        Debug.Trace("[SNBaka][DT] approach forced issue: " + _sDTOutcome + " (" + akTarget.GetDisplayName() + "), the usual struggle ending -- S494e")
    ElseIf _bDTApproachRun   ; S485 (DT-6b, D-DT48): in an approach the struggle leads only to the scene; Dirty Talk starts it
        _DTStruggleOutcome(akInitiator, akTarget)
        Return
    EndIf
    If _bQTEDefeated
        _Log("[SNBaka] Execute: QTE defeated — calling DefeatGroundWindow. attacker=" + akInitiator.GetDisplayName() + " victim=" + akTarget.GetDisplayName())
        _bQTEDefeated = False
        _UnlockAttackerOnly(akInitiator)
        _DefeatGroundWindow(akInitiator, akTarget)
    Else
        If !_bAELVictimEscaped
            _Log("[SNBaka] struggle outcome: attacker won the exchange (not a fresh QTE-defeat) — _RecoveryPeriod on " + akTarget)
            _RecoveryPeriod(akTarget, akInitiator, 10.0)
        ElseIf _IsDownedAny(akTarget)
            ; Three ways up, full stop: HelpUp, nobody around, or winning the QTE. This is #3 — the
            ; victim beat a PinHelpless/ChokeHelpless attempt made against them while already downed, so
            ; they're up, period. _ForceRecover clears the hold AND stands them up; _CleanupPair (already
            ; run by PlayPairedSequence) separately restores the attacker's normal aggression/AI, which is
            ; correct here since the victim is genuinely no longer downed — the fight can resume for real.
            _Log("[SNBaka] struggle outcome: victim escaped AND was already downed — _ForceRecover (condition #3) on " + akTarget)
            _ForceRecover(akTarget)
        Else
            _Log("[SNBaka] struggle outcome: victim escaped, was not downed to begin with — no recovery action needed")
        EndIf
        _CueResistOutcome("baka_forced", akInitiator, akTarget)
        If bExpressionsEnabled
            _ClearExpression(akTarget)
        EndIf
        UnlockBoth(akInitiator, akTarget)
    EndIf
EndFunction

; SkyrimNet's dispatcher needs an exact parameterMapping-count match against the target function --
; adding abFromHit to ChokeHug_Execute (for the in-combat grapple menu) would otherwise silently
; break both choke_hug.yaml (ChokeHug) and down_choke.yaml (ChokeHelpless), the same class of bug
; already fixed once this session for PinHelpless/Struggle (see that wrapper's own comment). Both
; YAMLs now point here instead.
Function ChokeHelpless_Execute(Actor akInitiator, Actor akTarget)
    _ActionLaneFire(akInitiator, akTarget, "ChokeHelpless") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)
    ChokeHug_Execute(akInitiator, akTarget, False)
EndFunction

; --- ChokeHug --- [bResistable]
; 5-stage chokehold. Works on any gender combination.
Function ChokeHug_Execute(Actor akInitiator, Actor akTarget, Bool abFromHit = False)
    _Log("[SNBakaACT] ChokeHug ENTER")
    If !IsEligible(akInitiator, akTarget, abFromHit, "ChokeHug")   ; S467 the action, for the Ask box
        Return
    EndIf
    _ActionLaneFire(akInitiator, akTarget, "ChokeHug") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)   ; S467: after the gate
    If !LockBoth(akInitiator, akTarget)
        Return
    EndIf
    ; In-combat grapple takedown (see Struggle_Execute's identical comment) -- only the player
    ; initiating with abFromHit set means this specific call is the mid-combat menu path.
    ; Cached locally: _CleanupPair (run inside PlayPairedSequence, below) already clears
    ; _bMidCombatGrappleActive before control returns here.
    Bool wasMidCombat = False
    If abFromHit && akInitiator == PlayerRef
        _bMidCombatGrappleActive = True
        _fMidCombatHitBaselineRT = _fLastPlayerHitRT
        wasMidCombat = True
    EndIf
    RecordAnimation(akInitiator, "ChokeHug", akTarget.GetDisplayName())
    RecordAnimation(akTarget,    "ChokeHug", akInitiator.GetDisplayName())
    ; REV-150 4.4: register entry 31 reworded line of record (user's 2026-10-24 pen)
    _CueOngoing("baka_forced", \
        akInitiator.GetDisplayName() + " caught " + akTarget.GetDisplayName() + " in a choke-held embrace - possessively holing them much too tightly for comfort.", \
        akInitiator, akTarget)
    PlayPanicSound(akTarget)
    _StartTears(akTarget)
    If bExpressionsEnabled
        _ApplyMoodExpression(akTarget, "pained")
    EndIf

    String[] a1 = new String[5]
    String[] a2 = new String[5]
    a1[0] = "Babo_ChokeHug_S01_A02"
    a1[1] = "Babo_ChokeHug_S02_A02"
    a1[2] = "Babo_ChokeHug_S03_A02"
    a1[3] = "Babo_ChokeHug_S04_A02"
    a1[4] = "Babo_ChokeHug_S05_A02"
    a2[0] = "Babo_ChokeHug_S01_A01"
    a2[1] = "Babo_ChokeHug_S02_A01"
    a2[2] = "Babo_ChokeHug_S03_A01"
    a2[3] = "Babo_ChokeHug_S04_A01"
    a2[4] = "Babo_ChokeHug_S05_A01"

    ; ChokeHug action ONLY (not the escalate-defeat choke in _DoEscalation). xLocal=0 (no lateral
    ; shift — that put the attacker off to the side); the choke anim seats the attacker directly
    ; behind the victim. NPC-NPC self-seats ~15 apart (offset 0); when the player is the victim it
    ; reads too close, so push the attacker further back. See POSITIONING TUNING block at top.
    Float yChoke = fChokeHugSep_NPC
    If akTarget == PlayerRef
        yChoke = fChokeHugSep_PCVic
    EndIf
    PlayPairedSequence(akInitiator, akTarget, 0.0, 0.0, 0.0, a1, a2, fSequenceStageTimer, True)

    If _bDTApproachRun   ; S485 (DT-6b, D-DT48): in an approach the struggle leads only to the scene; Dirty Talk starts it
        _DTStruggleOutcome(akInitiator, akTarget)
        Return
    EndIf
    If _bQTEDefeated
        _Log("[SNBaka] Execute: QTE defeated — calling DefeatGroundWindow. attacker=" + akInitiator.GetDisplayName() + " victim=" + akTarget.GetDisplayName())
        _bQTEDefeated = False
        _UnlockAttackerOnly(akInitiator)
        ; Choke knocks the victim out — female victims faint (BaboFaintF). No male faint anim exists,
        ; so males fall through to the default trauma down-pose.
        If _SexOf(akTarget) == 1
            _sDownPose = "BaboFaintF"
        EndIf
        _DefeatGroundWindow(akInitiator, akTarget)
    Else
        If wasMidCombat
            ; See Subdue_Execute's identical branch: a broken-free grapple target must go straight
            ; back to combat, not into _RecoveryPeriod's ~10s restrained/bleedout "recovering" hold
            ; (which reads as calm/helpless, not liberated).
            _Log("[SNBaka] ChokeHug outcome: mid-combat grapple broken — releasing " + akTarget.GetDisplayName() + " back to combat (not a defeat)")
            If SNBakaCalm
                akTarget.DispelSpell(SNBakaCalm)
            EndIf
            akTarget.StartCombat(akInitiator)
        ElseIf !_bAELVictimEscaped
            _Log("[SNBaka] struggle outcome: attacker won the exchange (not a fresh QTE-defeat) — _RecoveryPeriod on " + akTarget)
            _RecoveryPeriod(akTarget, akInitiator, 10.0)
        ElseIf _IsDownedAny(akTarget)
            ; Three ways up, full stop: HelpUp, nobody around, or winning the QTE. This is #3 — the
            ; victim beat a PinHelpless/ChokeHelpless attempt made against them while already downed, so
            ; they're up, period. _ForceRecover clears the hold AND stands them up; _CleanupPair (already
            ; run by PlayPairedSequence) separately restores the attacker's normal aggression/AI, which is
            ; correct here since the victim is genuinely no longer downed — the fight can resume for real.
            _Log("[SNBaka] struggle outcome: victim escaped AND was already downed — _ForceRecover (condition #3) on " + akTarget)
            _ForceRecover(akTarget)
        Else
            _Log("[SNBaka] struggle outcome: victim escaped, was not downed to begin with — no recovery action needed")
        EndIf
        _CueResistOutcome("baka_forced", akInitiator, akTarget)
        If bExpressionsEnabled
            _ClearExpression(akTarget)
        EndIf
        UnlockBoth(akInitiator, akTarget)
    EndIf
EndFunction

; --- DrunkExploit --- [bResistable]
; 5-stage. S05 = liberation (star pattern). Attacker behind victim, same facing direction.
; Works on any gender combination.
Function DrunkExploit_Execute(Actor akInitiator, Actor akTarget)
    _Log("[SNBakaACT] DrunkExploit ENTER")
    If !IsEligible(akInitiator, akTarget, False, "DrunkExploit")   ; S467 the action, for the Ask box
        Return
    EndIf
    _ActionLaneFire(akInitiator, akTarget, "DrunkExploit") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)   ; S467: after the gate
    If !LockBoth(akInitiator, akTarget)
        Return
    EndIf
    RecordAnimation(akInitiator, "DrunkExploit", akTarget.GetDisplayName())
    RecordAnimation(akTarget,    "DrunkExploit", akInitiator.GetDisplayName())
    _CueOngoing("baka_forced", \
        akInitiator.GetDisplayName() + " gropes " + akTarget.GetDisplayName() + ", drunk and defenseless.", \
        akInitiator, akTarget)

    String[] a1 = new String[5]
    String[] a2 = new String[5]
    a1[0] = "Babo_Drunk_S01_A02"
    a1[1] = "Babo_Drunk_S02_A02"
    a1[2] = "Babo_Drunk_S03_A02"
    a1[3] = "Babo_Drunk_S04_A02"
    a1[4] = "Babo_Drunk_S05_A02"
    a2[0] = "Babo_Drunk_S01_A01"
    a2[1] = "Babo_Drunk_S02_A01"
    a2[2] = "Babo_Drunk_S03_A01"
    a2[3] = "Babo_Drunk_S04_A01"
    a2[4] = "Babo_Drunk_S05_A01"

    ; Resistable (bResistable=True): the final Drunk stage is the victim shaking off the stupor
    ; and breaking away. Attacker wins -> victim collapses (DefeatGroundWindow). Victim "escapes"
    ; -> break-free stage plays and they recover. Player path = QTE; NPC-NPC = random outcome.
    ; Player-as-attacker sits ~1 unit too high in this anim — drop the player's pin-marker 1 more.
    If akInitiator == PlayerRef
        _fPlayerZAdjust = -1.0
    EndIf
    PlayPairedSequence(akInitiator, akTarget, 0.0, 0.0, 0.0, a1, a2, fSequenceStageTimer, True)   ; co-located base; tune from the [Baka] log
    _fPlayerZAdjust = 0.0
    If _bQTEDefeated
        _bQTEDefeated = False
        _UnlockAttackerOnly(akInitiator)
        _DefeatGroundWindow(akInitiator, akTarget)
    Else
        If !_bAELVictimEscaped
            _RecoveryPeriod(akTarget, akInitiator, 8.0)
        EndIf
        _CueResistOutcome("baka_forced", akInitiator, akTarget)
        UnlockBoth(akInitiator, akTarget)   ; <-- was missing: left the power soft-locked on a drunk-exploit escape
    EndIf
EndFunction

; --- DrugFood ---
; A1=Babo_DruggedFoodConsumptionM (the one administering the drugged food),
; A2=Babo_DruggedFoodConsumptionF (the one consuming it).
; No QTE — the drug does the work. Victim collapses into a full ground window identical
; to a QTE defeat, giving the initiator the escalation window with unconscious-victim
; context passed to SkyrimNet and SexLab.
; Works on any gender combination.
Function DrugFood_Execute(Actor akInitiator, Actor akTarget)
    ; S448 covert: no action-lane fan (bystanders would hear of the drug); the meal cue below is all they get.
    _Log("[SNBakaACT] DrugFood ENTER")
    Debug.Trace("[SNBaka] DrugFood S448 covert: no action-lane fan, meal cue only, woozy event after the meal")
    If !IsEligible(akInitiator, akTarget, False, "DrugFood")   ; S467 the action, for the Ask box
        Return
    EndIf
    If !LockBoth(akInitiator, akTarget)
        Return
    EndIf
    ; S448 covert: the decorator (last_baka_animation) and the live cue say a shared meal, nothing more.
    RecordAnimation(akInitiator, "SharedFood", akTarget.GetDisplayName())
    RecordAnimation(akTarget,    "SharedFood", akInitiator.GetDisplayName())
    _CueOngoing("baka_meal", \
        akInitiator.GetDisplayName() + " offers " + akTarget.GetDisplayName() + " something to eat.", \
        akInitiator, akTarget)

    ; _bQTEDefeated=True so _CleanupPair skips standing the victim up + re-evaluating their
    ; AI — without it the AI recovers and the bleedout never sticks (the reported bug).
    _bQTEDefeated = True
    PlayPairedSimpleAnim(akInitiator, akTarget, \
        0.0, 0.0, 0.0, \
        "Babo_DruggedFoodConsumptionM", "Babo_DruggedFoodConsumptionF", \
        fMolestLoopDuration)
    _bQTEDefeated = False

    ; Animation done — victim collapses unconscious. No QTE; the drug does the work.
    ; Set flag so _DefeatGroundWindow and _DoEscalation use unconscious-victim context.
    _Log("[SNBaka] DrugFood_Execute: animation complete — collapsing victim into ground window (drugged)")
    ; S448 covert: what everyone sees is the target going woozy; only an NPC poisoner is told, privately, that it worked.
    SkyrimNetApi.RegisterEvent("baka_woozy", \
        akTarget.GetDisplayName() + " suddenly feels woozy - the room tilts, their limbs grow heavy and they are losing control of their body.", \
        akTarget, akInitiator)
    If akInitiator != PlayerRef
        SkyrimNetApi.GenerateNPCThought(akInitiator, \
            "What you slipped into " + akTarget.GetDisplayName() + "'s food is taking hold. Nobody else knows.")
    EndIf
    Debug.Trace("[SNBaka] DrugFood S448 covert: woozy event registered (" + akTarget.GetDisplayName() + ")")
    If _bDTApproachRun && _bDTSeize   ; S494g (D-DT132): a seize's drugged meal goes on to the escalate window
        _sDTOutcome = "won"
        _DTAnswerNow(akInitiator, "won")
        Debug.Trace("[SNBaka][DT] approach seize won (drugged): " + akTarget.GetDisplayName() + " goes to the escalate window -- S494g")
    ElseIf _bDTApproachRun   ; S485 (DT-6b, D-DT48): in an approach the drugged meal leads only to the scene
        _sDTOutcome = "won"
        UnlockBoth(akInitiator, akTarget)
        Debug.Trace("[SNBaka][DT] approach drug outcome: won, no defeat window -- S485")
        Return
    EndIf
    _bDruggedEscalation = True
    _UnlockAttackerOnly(akInitiator)
    _DefeatGroundWindow(akInitiator, akTarget)
EndFunction

; --- ShowingOffBody ---  [REV-84 UI label: "Ogle Body"; YAML name/id unchanged]
; OBSERVED BEHAVIOR (dogfood-verified REV-84): the INITIATOR ogles; the TARGET poses
; ostentatiously and the beat ends with a slap. Anim names are doubly role-inverted
; (Babo A1/A2 naming vs. who performs): the initiator (first arg) plays
; BaboShowingOffBodyA2 = the OGLER; the target (second arg) plays BaboShowingOffBodyA1
; = the POSER. Do not "fix" the pairing — it renders correctly as shipped.
; No body-sex gate — Baka uses role-based A1/A2 naming so any character can perform
; either side.
; (HasFemaleBody on the player is unreliable with RaceMenu presets — male base, female appearance.)
Function ShowingOffBody_Execute(Actor akInitiator, Actor akTarget)
    _Log("[SNBakaACT] ShowingOffBody ENTER")
    If !IsEligible(akInitiator, akTarget, False, "ShowingOffBody")   ; S467 the action, for the Ask box
        Return
    EndIf
    _ActionLaneFire(akInitiator, akTarget, "ShowingOffBody") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)   ; S467: after the gate
    If !LockBoth(akInitiator, akTarget)
        Return
    EndIf
    RecordAnimation(akInitiator, "ShowingOffBody", akTarget.GetDisplayName())
    RecordAnimation(akTarget,    "ShowingOffBody", akInitiator.GetDisplayName())
    _CueOngoing("baka_intimate", \
        akInitiator.GetDisplayName() + " ogles " + akTarget.GetDisplayName() + " while they pose ostentatiously.", \
        akInitiator, akTarget)

    _ClearTearsForAffection(akInitiator, akTarget)
    PlayPairedSimpleAnim(akInitiator, akTarget, \
        0.0, 0.0, 180.0, \
        "BaboShowingOffBodyA2", "BaboShowingOffBodyA1", \
        fMolestLoopDuration)

    _CueOutcome("baka_intimate", \
        akInitiator.GetDisplayName() + " ogled " + akTarget.GetDisplayName() + "'s ostentatious posing; it ended with a slap.", \
        akInitiator, akTarget)
    UnlockBoth(akInitiator, akTarget)
EndFunction

; --- FondlePussy --- [FEMALE TARGET REQUIRED]
; A1=BaboPlayingPussyA2, A2=BaboPlayingPussyA1 (inverted naming).
; Non-resistable variant — used for consensual or subdued contexts.
; Use PlayPrivates_Execute for the resistable version.
Function FondlePussy_Execute(Actor akInitiator, Actor akTarget)
    _Log("[SNBakaACT] FondlePussy ENTER")
    If !IsEligible(akInitiator, akTarget, False, "FondlePussy")   ; S467 the action, for the Ask box
        Return
    EndIf
    _ActionLaneFire(akInitiator, akTarget, "FondlePussy") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)   ; S467: after the gate
    If !HasFemaleBody(akTarget) && !_DirectorBodyOverride(akInitiator, akTarget)   ; S468
        Return
    EndIf
    If !LockBoth(akInitiator, akTarget)
        Return
    EndIf
    RecordAnimation(akInitiator, "FondlePussy", akTarget.GetDisplayName())
    RecordAnimation(akTarget,    "FondlePussy", akInitiator.GetDisplayName())
    ; REV-150 4.4: register entry 31 reworded line of record (user's 2026-10-24 pen)
    _CueOngoing("baka_forced", \
        akInitiator.GetDisplayName() + "'s hand reached between " + akTarget.GetDisplayName() + "'s legs, fondling their privates.", \
        akInitiator, akTarget)
    _StartTears(akTarget)

    ; Attacker directly behind the victim, in line (no lateral shift, same facing -> victim's
    ; back to the attacker). See POSITIONING TUNING block at top.
    Float yFondle = fFondleSep_NPC
    If akInitiator == PlayerRef || akTarget == PlayerRef
        yFondle = fFondleSep_PC
    EndIf
    PlayPairedSimpleAnim(akInitiator, akTarget, \
        0.0, 0.0, 180.0, \
        "BaboPlayingPussyA2", "BaboPlayingPussyA1", \
        fTouchLoopDuration)

    _CueOutcome("baka_forced", \
        akInitiator.GetDisplayName() + " fondled " + akTarget.GetDisplayName() + " between the legs.", \
        akInitiator, akTarget)
    UnlockBoth(akInitiator, akTarget)
EndFunction

; --- InterruptScene ---
; A guard, bystander, or player forces an ongoing Baka scene to stop.
; akTarget is any actor currently in an active animation (victim or initiator).
; If they are not in a scene, does nothing.
Function InterruptScene_Execute(Actor akIntervenor, Actor akTarget)
    _ActionLaneFire(akIntervenor, akTarget, "InterruptScene") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)
    _Log("[SNBakaACT] InterruptScene ENTER")
    If !akIntervenor || !akTarget
        Return
    EndIf
    If !IsActorLocked(akTarget)
        Return
    EndIf
    RequestStop(akTarget)
    SkyrimNetApi.RegisterEvent("baka_intervention", \
        akIntervenor.GetDisplayName() + " forces the scene involving " + akTarget.GetDisplayName() + " to stop.", \
        akIntervenor, akTarget)
EndFunction

; --- CallOff ---
; The scene initiator voluntarily ends their own ongoing animation.
; akInitiator must currently be locked (in an active animation).
Function CallOff_Execute(Actor akInitiator, Actor akTarget)
    _ActionLaneFire(akInitiator, akTarget, "CallOff") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)
    _Log("[SNBakaACT] CallOff ENTER")
    If !akInitiator
        Return
    EndIf
    If !IsActorLocked(akInitiator)
        Return
    EndIf
    RequestStop(akInitiator)
    SkyrimNetApi.RegisterEvent("baka_calloff", \
        akInitiator.GetDisplayName() + " calls off the interaction with " + akTarget.GetDisplayName() + ".", \
        akInitiator, akTarget)
EndFunction

; --- Interact ---
; Called by SNBaka_InteractPower when player casts on an NPC.
; Two-level native message box — four top-level categories, each with a submenu.
; All button indices follow CK Message record button order (0-based, Cancel is last).
;
;   InteractMenuMain         : 0=Affectionate  1=Aggressive  2=Sexual  3=Devious  4=Cancel
;   InteractMenuAffectionate : 0=Back Hug  1=Front Hug  2=Kiss  3=Flirt  4=Cancel
;   InteractMenuAggressive   : 0=Grab Hold  1=Struggle  2=Choke  3=Womb Hit  4=Cancel
;   InteractMenuAggPhysical  : [Sexual submenu]   0=Forced Kiss  1=Spank  2=Touch Breasts  3=Examine  4=Cancel
;   InteractMenuAggSexual    : [Devious submenu]  0=Ogle Body  1=Drunk Exploit  2=Drug Food  3=Fondle  4=Cancel
;
;   CK records to update (button text only — FormIDs unchanged):
;     SNBaka_InteractMenuMain:       was 3 buttons, now 5: Affectionate/Aggressive/Sexual/Devious/Cancel
;     SNBaka_InteractMenuAggressive: was Physical/Sexual/Cancel, now: Grab Hold/Struggle/Choke/Womb Hit/Cancel
;     SNBaka_InteractMenuAggPhysical: relabel to Sexual actions: Forced Kiss/Spank/Touch Breasts/Examine/Cancel
;     SNBaka_InteractMenuAggSexual:   relabel to Devious actions: Ogle Body/Drunk Exploit/Drug Food/Fondle/Cancel
;     SNBaka_InteractMenuAffectionate: NO CHANGE
; REV-147 Feature A: the no-target panel open. The interact power with nobody on
; the crosshair routes here (the REV-61 blocked sentinel becomes the panel-open
; path - user ruling). The bridge re-resolves the crosshair itself; when it also
; finds nobody it opens the panel with the "no target selected" overlay: all
; target-actions greyed, the two ambient-mode footer buttons live, their state
; pushed right after. Every target-action pick from a null-target session is
; refused with the reason-coded sentinel in _DispatchInteractAction.
Function Interact_NoTargetPanel(Actor akCaster)
    _Log("[SNBaka][PANEL] no-target panel open (REV-147)")
    SNBakaUI.ShowInteractMenu(akCaster, None)
    _PushModeStates()   ; REV-147 Feature B: initial button state at panel open
EndFunction

; Magelight Phase 2 leg 3: the power press, routed by Baka, for the combined DeD panel's claim path
; (the Baka DLL calls this when the baka.json "claim" rule hands it the DeD power press). It mirrors
; SkyrimNet_BakaInteractEffect.OnEffectStart (that power retires in leg 6): same checks, same order: caster in a scene -> spank menu; target in a scene or locked by someone else -> refuse;
; supported creature -> creature escalation; no target -> no-target panel; else Interact_ShowMenu
; (which routes downed / grapple / interact itself).
Function PowerPressed(Actor akCaster, Actor akTarget)
    If !akCaster
        Debug.Trace("[SNBaka][PANEL] PowerPressed: no caster - ignored")
        Return
    EndIf
    String tName = "none"
    If akTarget
        tName = akTarget.GetDisplayName()
    EndIf
    Debug.Trace("[SNBaka][PANEL] PowerPressed: caster=" + akCaster.GetDisplayName() + " target=" + tName)
    If IsInSexAnimation(akCaster)
        ; S474 (the user): in a scene the DeD power and the menu key's tap open the DeD menu again (paused: settings, the
        ; real cue cards); the spank ring is the menu key's hold (MenuKeyInScene) or the spank key. S469's click ring retired.
        If akCaster == PlayerRef && Utility.GetCurrentRealTime() - _menuKeyAt < 2.0
            Debug.Trace("[SNBaka][PANEL] PowerPressed in a scene: the button press already opened it -- S476")
            Return
        EndIf
        If akCaster == PlayerRef && _OpenMenuInScene()
            Return
        EndIf
        Debug.Trace("[SNBaka][PANEL] PowerPressed -> spank menu (caster in a scene)")
        SexSpank_ShowMenu(akCaster)
        Return
    EndIf
    ; HARD GUARD: never touch an actor already mid-interaction (any mod's scene, or our lock held by
    ; someone else); the ground-window owner keeps access to their own downed victim.
    If akTarget && IsInSexAnimation(akTarget)
        Debug.Trace("[SNBaka][PANEL] PowerPressed -> refused, target is mid-scene")
        Return
    EndIf
    If akTarget && IsActorLocked(akTarget) && !_IsGroundWindowOwner(akCaster, akTarget)
        Debug.Trace("[SNBaka][PANEL] PowerPressed -> refused, target is locked by someone else")
        Return
    EndIf
    If !akTarget
        Debug.Trace("[SNBaka][PANEL] PowerPressed -> no-target panel")
        Interact_NoTargetPanel(akCaster)
        Return
    EndIf
    ; S378 (user: the menu was slow to open): each engine call here waits for a frame, and the open path asked the
    ; same questions up to four times (about 50 calls, 1.2 s). The target's creature facts are read once: only a
    ; creature (a creature key, or no ActorTypeNPC keyword) is offered creature escalation.
    String tKey = _CreatureAnimKey(akTarget)
    If !_kwActorTypeNPC
        _kwActorTypeNPC = Game.GetFormFromFile(0x00013794, "Skyrim.esm") as Keyword
    EndIf
    Bool tCreature = tKey != "" || (_kwActorTypeNPC && !akTarget.HasKeyword(_kwActorTypeNPC))
    If tCreature && TryCreatureEscalateFromPower(akTarget)
        Debug.Trace("[SNBaka][PANEL] PowerPressed -> creature escalation")
        Return
    EndIf
    If tCreature   ; S369 Y6: a creature the power does not escalate -> your own menu
        Debug.Trace("[SNBaka][PANEL] PowerPressed -> no-target panel (creature target " + tName + ") -- S369 Y6")
        Interact_NoTargetPanel(akCaster)
        Return
    EndIf
    Interact_ShowMenu(akTarget, akCaster, True)
EndFunction

; S378: abFromPower = PowerPressed already refused a caster / target mid-scene and a creature target; the open then
; runs the lean gate (_MenuOpenEligible: every IsEligible gate, each fact read once, no late re-checks - every
; action's _Execute runs the full IsEligible itself), and a refused target opens the no-target panel instead of
; nothing.
Function Interact_ShowMenu(Actor akTarget, Actor akCaster, Bool abFromPower = False)
    If !akTarget || !akCaster
        _Log("[SNBaka] interact menu: blocked — null target/caster")
        Return
    EndIf

    ; REV-147 Feature A: the no-target panel open lives in Interact_NoTargetPanel
    ; (below) - the user ruling that a power press with nobody on the crosshair opens
    ; the panel instead of doing nothing. The REV-61 blocked sentinel path in
    ; SkyrimNet_BakaInteractEffect routes there. This function keeps its null guard:
    ; it requires a real target; the null-target session is the separate entry point.

    ; If the target is downed — either by US (SNBaka.OnGround, from a QTE defeat/drug), by an external
    ; mod/cause (any bleedout, e.g. Surrender), or held purely by Acheron (SNAcheron.Held) — open the
    ; downed-victim menu instead of the normal interact menu. This must come before the IsActorLocked
    ; guard below.
    ; Always attempt the real menu now, unconditionally — this used to gate on SNBakaUI.IsAvailable()
    ; here in Papyrus first, silently auto-escalating instead whenever that read false even briefly
    ; (e.g. right after a save load, before the view finished recreating). ShowDownedMenu already does
    ; its own IsAvailable()+CreateMenuView() recovery internally on the C++ side — that retry never got
    ; a chance to run when the Papyrus-side pre-check alone decided to skip straight to auto-escalate.
    ; PrismaUI is a hard requirement for this mod now, so there's no real vanilla-fallback case left to
    ; preserve here.
    If _IsDownedAny(akTarget)
        _Log("[SNBaka] interact menu: " + akTarget.GetDisplayName() + " is downed (_IsDownedAny) — routing to downed menu")
        _pendingCaster = akCaster
        _pendingTarget = akTarget
        SNBakaUI.SetDownedTied(StorageUtil.GetIntValue(akTarget, "SNBaka.Tied", 0) == 1)   ; S472: Take Them / Choke Down greyed
        SNBakaUI.ShowDownedMenu(akCaster, akTarget)
        _PushModeStates()   ; REV-147 Feature B: initial button state at panel open
        Return
    EndIf

    If IsActorLocked(akCaster) || IsActorLocked(akTarget)
        _Log("[SNBaka] interact blocked: already in an interaction.")
        Return
    EndIf
    If _bCooldownActive
        _Log("[SNBaka] interact blocked: still on cooldown.")
        Return
    EndIf

    ; Target is hostile and actively fighting the caster: open the small, curated in-combat "Grapple"
    ; menu instead of the normal one. Must come BEFORE the IsEligible check below -- IsEligible's own
    ; combat gate would otherwise silently reject a mid-fight target right here before this branch
    ; ever got a look. Creatures are explicitly excluded -- they keep their own separate
    ; CreatureEscalate pipeline, same creature-guard pattern IsEligible itself uses. No further
    ; eligibility pre-check here, matching the downed branch above: the real enforcement (distance,
    ; sex-scene, locks, cooldown) happens inside whichever *_Execute function the menu dispatches to,
    ; same as it always does.
    If akTarget.IsHostileToActor(akCaster) && akTarget.IsInCombat() \
            && (abFromPower || (!_IsCreatureActor(akTarget) && _CreatureAnimKey(akTarget) == ""))
        _Log("[SNBaka] interact menu: " + akTarget.GetDisplayName() + " hostile+in-combat — routing to grapple menu")
        _pendingCaster = akCaster
        _pendingTarget = akTarget
        SNBakaUI.ShowMidCombatMenu(akCaster, akTarget)
        _PushModeStates()   ; REV-147 Feature B: initial button state at panel open
        Return
    EndIf

    If abFromPower
        If !_MenuOpenEligible(akCaster, akTarget)
            Debug.Trace("[SNBaka][PANEL] interact menu: target refused (gate logged above; target=" + akTarget.GetDisplayName() + ") - the no-target panel instead -- S378")
            Interact_NoTargetPanel(akCaster)
            Return
        EndIf
    ElseIf !IsEligible(akCaster, akTarget)
        _Log("[SNBaka] interact menu: blocked — IsEligible refused (gate logged above; target=" + akTarget.GetDisplayName() + ")")
        Return
    EndIf

    ; ── PrismaUI path (async) ────────────────────────────────────────────────
    If SNBakaUI.IsAvailable()
        _pendingTarget = akTarget
        _pendingCaster = akCaster
        ; Actors are passed into the DLL and handed straight back on dispatch,
        ; so _pending* is only a fallback — the menu being open (unpaused) can no
        ; longer leave us with the wrong actors.
        _Log("[SNBaka] interact menu: opening Magelight interact menu (" + akCaster.GetDisplayName() + " -> " + akTarget.GetDisplayName() + ")")
        SNBakaUI.ShowInteractMenu(akCaster, akTarget)
        _PushModeStates()   ; REV-147 Feature B: initial button state at panel open
        Return  ; result arrives via _DispatchInteractActionWithActors
    EndIf

    ; ── Vanilla fallback (synchronous) ───────────────────────────────────────
    _Log("[SNBaka] interact menu: Magelight UI unavailable — falling back to vanilla Message menus")
    ; Resolve menus fresh each call — VMAD properties may be zombie refs after ESL compaction.
    Message _mmMain    = Game.GetFormFromFile(0x00080A, "SkyrimNet_BakaIntegration.esp") as Message
    Message _mmAff     = Game.GetFormFromFile(0x00080B, "SkyrimNet_BakaIntegration.esp") as Message
    Message _mmAgg     = Game.GetFormFromFile(0x00080C, "SkyrimNet_BakaIntegration.esp") as Message
    Message _mmAggPhys = Game.GetFormFromFile(0x000803, "SkyrimNet_BakaIntegration.esp") as Message
    Message _mmAggSex  = Game.GetFormFromFile(0x000804, "SkyrimNet_BakaIntegration.esp") as Message
    If !_mmMain
        _Log("[SNBaka] ERROR: InteractMenuMain not found at 0x00080A - ESL FormID mismatch?")
        Return
    EndIf

    Int choice = _mmMain.Show()

    ; 0 = Affectionate
    If choice == 0 && _mmAff
        Int sub = _mmAff.Show()
        If sub == 0
            BackHug_Execute(akCaster, akTarget)
        ElseIf sub == 1
            FrontHug_Execute(akCaster, akTarget)
        ElseIf sub == 2
            KissLove_Execute(akCaster, akTarget)
        ElseIf sub == 3
            Flirt_Execute(akCaster, akTarget)
        EndIf

    ; 1 = Aggressive
    ElseIf choice == 1 && _mmAgg
        Int sub = _mmAgg.Show()
        If sub == 0
            BackHugMolest_Execute(akCaster, akTarget)
        ElseIf sub == 1
            Struggle_Execute(akCaster, akTarget)
        ElseIf sub == 2
            ChokeHug_Execute(akCaster, akTarget)
        ElseIf sub == 3
            WombHit_Execute(akCaster, akTarget)
        EndIf

    ; 2 = Sexual (uses InteractMenuAggPhysical record — relabelled in CK)
    ElseIf choice == 2 && _mmAggPhys
        Int sub = _mmAggPhys.Show()
        If sub == 0
            ForcedKiss_Execute(akCaster, akTarget)
        ElseIf sub == 1
            Spanking_Execute(akCaster, akTarget)
        ElseIf sub == 2
            TouchBreasts_Execute(akCaster, akTarget)
        ElseIf sub == 3
            ExaminePrivates_Execute(akCaster, akTarget)
        EndIf

    ; 3 = Devious (uses InteractMenuAggSexual record — relabelled in CK)
    ElseIf choice == 3 && _mmAggSex
        Int sub = _mmAggSex.Show()
        If sub == 0
            ShowingOffBody_Execute(akCaster, akTarget)
        ElseIf sub == 1
            DrunkExploit_Execute(akCaster, akTarget)
        ElseIf sub == 2
            DrugFood_Execute(akCaster, akTarget)
        ElseIf sub == 3
            FondlePussy_Execute(akCaster, akTarget)
        EndIf
    EndIf
EndFunction


; ── PrismaUI async dispatch ──────────────────────────────────────────────────

Event OnSNBakaMenuChoice(String eventName, String strArg, Float numArg, Form sender)
    Int choice = numArg as Int
    If strArg == "execconfirm"
        ; REV-92 Task 2.3: Execute-gate popup answer (DLL ExecuteConfirm mode -> normal-path
        ; SendEvent). 0 = accept, -1 = decline/timeout/moot close.
        _ExecuteGateAnswer(choice == 0, "popup")
    ElseIf strArg == "sexspank"
        _DispatchSexSpankAction(choice)
    ElseIf strArg == "mephalatoggle"
        ; REV-145 3.6: the SNBaka_Menu footer mode button (GS footer-button
        ; pattern -> SNBaka.* keys; Papyrus arbitrates).
        _MephalaToggle()
    ElseIf strArg == "molagbaltoggle"
        _MolagBalToggle()
    Else
        _DispatchInteractAction(choice)
    EndIf
EndEvent

; Called by SkyrimNet_BakaIntegration.dll with the actors captured when the menu opened.
; Sets _pending* and runs the normal dispatch synchronously — no open-menu gap
; for the values to be clobbered in.
Function _DispatchInteractActionWithActors(Int choice, Actor cst, Actor tgt)
    _pendingCaster = cst
    _pendingTarget = tgt
    _DispatchInteractAction(choice)
EndFunction

Function _DispatchInteractAction(Int choice)
    Actor tgt = _pendingTarget
    Actor cst = _pendingCaster
    _pendingTarget = None
    _pendingCaster = None
    ; REV-147 2.3: the reserved mode ids route FIRST, unconditionally - a no-target
    ; panel session keeps the footer mode buttons live, so 900/901 must not fall
    ; through the null-target refusal below. (The live path is the DLL's own
    ; keep-open _MenuModeButton dispatch; this ordering is the defense-in-depth
    ; leg, unchanged for the MCM routing precedent.)
    If choice == 900
        _MephalaToggle()
        Return
    ElseIf choice == 901
        _MolagBalToggle()
        Return
    EndIf
    If choice < 0
        Return
    EndIf
    ; REV-147 2.3: every target-action choice from a null-target session refuses
    ; with a reason-coded sentinel (the user ruling: such a panel is ambient-only -
    ; the JS grey-out makes this unreachable by pointer events, so reaching here
    ; means a keyboard/bypass path; the refusal is explicit and logged).
    If !tgt
        _Log("[SNBaka][PANEL] REFUSED - no target selected (choice=" + choice + ") - REV-147 no-target session")
        Return
    EndIf
    If !cst
        _Log("[SNBaka][PANEL] REFUSED - no caster (choice=" + choice + ")")
        Return
    EndIf
    If choice == 0
        BackHug_Execute(cst, tgt)
    ElseIf choice == 1
        FrontHug_Execute(cst, tgt)
    ElseIf choice == 2
        KissLove_Execute(cst, tgt)
    ElseIf choice == 3
        Flirt_Execute(cst, tgt)
    ElseIf choice == 4
        BackHugMolest_Execute(cst, tgt)
    ElseIf choice == 5
        Struggle_Execute(cst, tgt)
    ElseIf choice == 6
        ChokeHug_Execute(cst, tgt)
    ElseIf choice == 7
        WombHit_Execute(cst, tgt)
    ElseIf choice == 8
        ForcedKiss_Execute(cst, tgt)
    ElseIf choice == 9
        Spanking_Execute(cst, tgt)
    ElseIf choice == 10
        TouchBreasts_Execute(cst, tgt)
    ElseIf choice == 11
        ExaminePrivates_Execute(cst, tgt)
    ElseIf choice == 12
        ShowingOffBody_Execute(cst, tgt)
    ElseIf choice == 13
        DrunkExploit_Execute(cst, tgt)
    ElseIf choice == 14
        DrugFood_Execute(cst, tgt)
    ElseIf choice == 15
        FondlePussy_Execute(cst, tgt)
    ; --- new player-accessible NPC actions (no QTE) ---
    ElseIf choice == 16
        FlirtFace_Execute(cst, tgt)        ; Caress Face
    ElseIf choice == 17
        FlirtBreast_Execute(cst, tgt)      ; Tease Breasts
    ElseIf choice == 18
        FlirtPussy_Execute(cst, tgt)       ; Tease Below
    ElseIf choice == 19
        SuckBreasts_Execute(cst, tgt)      ; Suck Breasts
    ElseIf choice == 20
        OralOnTarget_Execute(cst, tgt)     ; Suck Privates
    ElseIf choice == 21
        PlayPrivates_Execute(cst, tgt)     ; Play Privates
    ElseIf choice == 22
        Investigate_Execute(cst, tgt)      ; Investigate
    ElseIf choice == 23
        CapturedInspect_Execute(cst, tgt)  ; Inspect (captured)
    ElseIf choice == 24
        ArmHold_Execute(cst, tgt)          ; Arm Hold (affectionate)
    ElseIf choice == 25
        Debug.Trace("[SNBaka] Allow to dress from the interaction menu: " + tgt.GetDisplayName() + " (held strip items: " + StorageUtil.FormListCount(tgt, "SNBaka.StripQueue") + ") -- S498c")
        _StripRestore_Execute(cst, tgt)    ; S498c: Allow to dress once the victim is up
    ElseIf choice == 25
        LapSitPlayer_Execute(cst, tgt)     ; Sit on Lap (plugin: Immersive Lap Sitting; validates + notifies)
    EndIf
EndFunction

Function _DispatchSexSpankAction(Int choice)
    Actor caster = _pendingSexCaster
    Actor npc0   = _pendingSexNPC0
    Actor npc1   = _pendingSexNPC1
    Actor npc2   = _pendingSexNPC2
    _pendingSexCaster = None
    _pendingSexNPC0 = None
    _pendingSexNPC1 = None
    _pendingSexNPC2 = None
    If choice < 0 || !caster
        Return
    EndIf
    ; REV-146a 4.2: Prisma mode buttons (900/901) also arrive here when the
    ; sex-spank panel is open -- same routing as the interact dispatcher.
    If choice == 900
        _MephalaToggle()
        Return
    ElseIf choice == 901
        _MolagBalToggle()
        Return
    EndIf
    If choice == 0 && npc0
        _SexSpank_Execute(caster, npc0)
    ElseIf choice == 1 && npc1
        _SexSpank_Execute(caster, npc1)
    ElseIf choice == 2 && npc2
        _SexSpank_Execute(caster, npc2)
    ElseIf choice == 10 && npc0
        _SexSpank_Execute(npc0, PlayerRef)
    ElseIf choice == 11 && npc1
        _SexSpank_Execute(npc1, PlayerRef)
    ElseIf choice == 12 && npc2
        _SexSpank_Execute(npc2, PlayerRef)
    ElseIf choice == 13
        _SexSpank_Execute(PlayerRef, PlayerRef)
    EndIf
EndFunction

; [REV-177b item 7 / R-177b — Oldcustard shape (issue #2 item 7, credit
; Oldcustard)]: spared enemies used to re-engage the instant recovery stood them
; up. DECIDE the spare BEFORE recovery (was the victim an enemy of the initiator
; or the player?), then immediately AFTER recovery force them to stand down:
; Aggression 0 + Confidence 0 + StopCombatAlarm + StopCombat +
; _ClearStaleCombatLocks. User framing of record: too injured to flee, forced to
; face you — stays present as scene material. NO wait-for-standup anywhere on
; these synchronous paths (the victims are already recovered when these run).
; FUTURE ITEM, deliberately NOT built here: wary-enemy ~10-min optional hostility
; restore (original Aggression/Confidence on a timestamp, narrated as strength
; returning) — revisit after this easy fix lands.
Bool Function _SpareEnemyDecided(Actor akInitiator, Actor akVictim)
    If !akVictim
        Return False
    EndIf
    Bool enemy = False
    If akInitiator && akInitiator != akVictim
        enemy = akVictim.IsHostileToActor(akInitiator)
    EndIf
    If !enemy && PlayerRef
        enemy = akVictim.IsHostileToActor(PlayerRef)
    EndIf
    _Log("[SNBaka] spare-enemy decision (R-177b): " + akVictim.GetDisplayName() + " hostile=" + enemy)
    Return enemy
EndFunction

Function _SparePacifyEnemy(Actor akVictim)
    If !akVictim || akVictim == PlayerRef
        Return
    EndIf
    akVictim.SetActorValue("Aggression", 0.0)
    akVictim.SetActorValue("Confidence", 0.0)
    akVictim.StopCombatAlarm()
    akVictim.StopCombat()
    _ClearStaleCombatLocks(akVictim)
    _Log("[SNBaka] spare-enemy pacify applied (R-177b): " + akVictim.GetDisplayName() + " Aggression/Confidence 0, combat stopped, stale locks cleared")
EndFunction

; --- Release ---
; Called during the ground window to free the downed victim immediately without escalating.
; The attacker steps back — the moment passes. Works for both NPC and player initiators.
Function Release_Execute(Actor akInitiator, Actor akTarget)
    _ActionLaneFire(akInitiator, akTarget, "Release") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)
    _Log("[SNBakaACT] Release ENTER")
    If !akTarget || !akInitiator
        Return
    EndIf
    If _IsCreatureActor(akInitiator) || _IsCreatureActor(akTarget)
        _Log("[SNBaka] Release_Execute: blocked — creature actor (use CreatureEscalate)")
        Return
    EndIf
    If _IsDownedAny(akInitiator)
        _Log("[SNBaka] Release_Execute: blocked — initiator is downed")
        Return
    EndIf
    Bool ours = StorageUtil.GetIntValue(akTarget, "SNBaka.OnGround", 0) == 1
    Bool external = !ours && _IsDownedAny(akTarget)
    If !ours && !external
        Return
    EndIf
    _bReleaseRequested = True
    _Log("[SNBaka] Release_Execute: " + akInitiator.GetDisplayName() + " releases " + akTarget.GetDisplayName())
    ; REV-74 Task 4 — removal-on-release (MCM "Remove Marks On Release", default ON): strip the
    ; module's degradation marks when a captive is genuinely freed. Service-delegated, one line,
    ; absence-safe (module no-ops without SlaveTats / without marks applied).
    If StorageUtil.GetIntValue(Game.GetPlayer(), "SNBaka.ST.RemoveOnRelease", 1) == 1
        _STRequest("remove_all", akInitiator, akTarget, "release")   ; S457: the SlaveTats host
    EndIf
    ; If they were defeated by something other than our ground window (Acheron combat bleedout), free
    ; them directly — the ground-window flag alone won't be read by anyone.
    ; [REV-177b item 7 / R-177b] spare decision BEFORE recovery; enemy victims are
    ; stood down immediately after (Oldcustard shape) — no wait-for-standup.
    Bool spareEnemy = _SpareEnemyDecided(akInitiator, akTarget)
    If external
        _ForceRecover(akTarget)
        If spareEnemy
            _SparePacifyEnemy(akTarget)
        EndIf
    EndIf
    SkyrimNetApi.RegisterEvent("baka_release", \
        akInitiator.GetDisplayName() + " steps back, letting " + akTarget.GetDisplayName() + " go free.", \
        akInitiator, akTarget)
EndFunction

; Idempotent "get this actor off the ground NOW", callable from ANY state — our ground window, an
; external Acheron/other bleedout, or a stuck leftover after a scene. Safe to call repeatedly. This
; is the single reliable recovery path; everything that frees a downed actor should funnel here.
; abFullRescue=False (Stand Back only) skips Acheron's own dramatic RescueActor call -- see
; _ClearAcheronHold. Every other caller keeps the default (True), unchanged.
; ===== S374 (DeD Downed spec 27): who owns a down =====
; A DeD party defeat (the player or a companion beaten in a fight) is decided by DeD Downed's own encounter, in ONE
; decision round. Its actors (victors, the held party, a third party) get no downed actions from SkyrimNet (the
; eligibility rule below hides the group), and SkyrimNet's downed actions refuse a target in a party defeat. Enemy downs,
; Baka downs and every menu / other category are untouched: the entries below are used ONLY by the downed group's
; YAMLs; menus and internal callers keep calling the executors directly.
String Function GetDeDEncounterRole(Actor akActor) Global
    If !akActor
        Return ""
    EndIf
    Return DeDService.GetEncounterRole(akActor)
EndFunction

; S380 A3: a SkyrimNet decorator must return String (the Int return logged "Result variable ... was not a string" and
; the decorator came back empty). The downed group's rule now reads get_ded_encounter_role with is_empty; this stays
; registered for anything that still asks for it.
String Function GetDeDEncounterMember(Actor akActor) Global
    If akActor && DeDService.GetEncounterRole(akActor) != ""
        Return "1"
    EndIf
    Return "0"
EndFunction

; S380 A4 (audit; user log 17:44: a DeD encounter's victors fired Baka's Execute on the player four times and Struggle
; once from their own SkyrimNet replies - stopped only by "never the player" and the player-target policy; a downed
; companion had neither guard): an action an NPC starts is refused when that NPC is on a DeD party defeat's roster, or
; its target lies in a party defeat. DeD's own outcomes do not come this way (OnDeDVictorAct / OnDeDVictorTurn call
; the internal executors); the player's own menu picks are never refused here.
Bool Function _DeDEncounterRefused(String asAct, Actor akInitiator, Actor akTarget)
    If !akInitiator || akInitiator == PlayerRef
        Return False
    EndIf
    Return _DownedActRefused(asAct, akInitiator, akTarget)
EndFunction

Bool Function _DownedActRefused(String asAct, Actor akInitiator, Actor akTarget)
    Bool dir = akInitiator && DeDService.DirectorDirected(akInitiator)
    If !dir && _DirectorDowned(akTarget)   ; S468: a Director down takes directed actions only
        Debug.Trace("[SNBaka] " + asAct + " refused: " + akTarget.GetDisplayName() + " is down by the Director - only directed actions reach them -- S468")
        Return True
    EndIf
    If dir && akTarget && (DeDService.GetDownKind(akTarget) == "party" || DeDService.GetEncounterRole(akInitiator) != "")
        Debug.Notification("Director: " + akInitiator.GetDisplayName() + " can't do that: a DeD Defeat encounter decides for them.")
    EndIf
    If akTarget && DeDService.GetDownKind(akTarget) == "party"
        Debug.Trace("[SNBaka] " + asAct + " refused: " + akTarget.GetDisplayName() + " is in a party defeat - DeD decides -- S374 (27)")
        Return True
    EndIf
    If akInitiator && DeDService.GetEncounterRole(akInitiator) != ""
        Debug.Trace("[SNBaka] " + asAct + " refused: " + akInitiator.GetDisplayName() + " is on a DeD party defeat's roster -- S374 (27)")
        Return True
    EndIf
    Return False
EndFunction

; S451 (user: "every encounter lane getting a gender setting option ... applied across all defeat types (NPC-NPC, ...)"):
; an NPC's downed action on someone beaten in a fight follows DeD Defeat's who with whom. The action is not offered to an
; NPC the settings allow no one (the get_ded_pair_* decorators); this refuses the rest - a target the model picked that the
; settings do not allow. Never the player's own acts; only downs DeD Defeat governs ("enemy", "bystander"; "party" is
; refused above). Without DeD Defeat DefeatPairAllowed is always True.
Bool Function _DefeatPairRefused(String asAct, String asLane, Actor akInitiator, Actor akTarget)
    If !akInitiator || !akTarget || akInitiator == PlayerRef
        Return False
    EndIf
    String k = DeDService.GetDownKind(akTarget)
    If k != "enemy" && k != "bystander"
        Return False
    EndIf
    If DeDService.DefeatPairAllowed(asLane, akInitiator, akTarget)
        Return False
    EndIf
    Debug.Trace("[SNBaka] " + asAct + " refused: DeD Defeat's who with whom (" + asLane + ") does not allow " + akInitiator.GetDisplayName() + " -> " + akTarget.GetDisplayName() + " -- S451")
    Return True
EndFunction

; S451 (user: Baka's policy "only works on baka interactions and pure baka downs as it did before the defeat module was
; added"): a down DeD Defeat governs (beaten in a fight) is left to DeD Defeat's who with whom, not the Ambient Target Policy
Bool Function _DeDDefeatDown(Actor akTarget)
    If !akTarget
        Return False
    EndIf
    String k = DeDService.GetDownKind(akTarget)
    Return k == "party" || k == "enemy" || k == "bystander"
EndFunction

; S451: the Papyrus decorators get_ded_pair_sex / _harass / _tie / _trade, registered only when DeDService.dll could not
; register them itself. "" = the actor may do it to someone; "refused" = DeD Defeat's settings allow them no one.
String Function _DeDPairLane(Actor akActor, String asLane) Global
    If akActor && !DeDService.DefeatLaneOpen(akActor, asLane)
        Return "refused"
    EndIf
    Return ""
EndFunction

String Function GetDeDPairSex(Actor akActor) Global
    Return _DeDPairLane(akActor, "sex")
EndFunction

String Function GetDeDPairHarass(Actor akActor) Global
    Return _DeDPairLane(akActor, "harass")
EndFunction

String Function GetDeDPairTie(Actor akActor) Global
    Return _DeDPairLane(akActor, "tie")
EndFunction

String Function GetDeDPairTrade(Actor akActor) Global
    Return _DeDPairLane(akActor, "trade")
EndFunction

Function DownedAct_Capture(Actor akCaptor, Actor akVictim)
    If !_DownedActRefused("Capture", akCaptor, akVictim) && !_DefeatPairRefused("Capture", "tie", akCaptor, akVictim)   ; S451
        Capture_Execute(akCaptor, akVictim)
    EndIf
EndFunction

Function DownedAct_CapturedInspect(Actor akInitiator, Actor akTarget)
    If !_DownedActRefused("CapturedInspect", akInitiator, akTarget)
        CapturedInspect_Execute(akInitiator, akTarget)
    EndIf
EndFunction

Function DownedAct_ChokeHelpless(Actor akInitiator, Actor akTarget)
    If !_DownedActRefused("ChokeHelpless", akInitiator, akTarget) && !_DefeatPairRefused("ChokeHelpless", "harass", akInitiator, akTarget)   ; S451
        ChokeHelpless_Execute(akInitiator, akTarget)
    EndIf
EndFunction

Function DownedAct_EnslaveFollower(Actor akCaptor, Actor akFollower)
    If !_DownedActRefused("EnslaveFollower", akCaptor, akFollower) && !_DefeatPairRefused("EnslaveFollower", "trade", akCaptor, akFollower)   ; S451
        EnslaveFollower_Execute(akCaptor, akFollower)
    EndIf
EndFunction

Function DownedAct_Escalate(Actor akInitiator, Actor akTarget)
    If !_DownedActRefused("Escalate", akInitiator, akTarget) && !_DefeatPairRefused("Escalate", "sex", akInitiator, akTarget)   ; S451
        Escalate_Execute(akInitiator, akTarget)
    EndIf
EndFunction

Function DownedAct_FeelBreasts(Actor akInitiator, Actor akTarget)
    If !_DownedActRefused("FeelBreasts", akInitiator, akTarget) && !_DefeatPairRefused("FeelBreasts", "harass", akInitiator, akTarget)   ; S451
        TouchBreasts_Execute(akInitiator, akTarget)
    EndIf
EndFunction

Function DownedAct_FeelPrivates(Actor akInitiator, Actor akTarget)
    If !_DownedActRefused("FeelPrivates", akInitiator, akTarget) && !_DefeatPairRefused("FeelPrivates", "harass", akInitiator, akTarget)   ; S451
        FondlePussy_Execute(akInitiator, akTarget)
    EndIf
EndFunction

Function DownedAct_GropeHelpless(Actor akInitiator, Actor akTarget)
    If !_DownedActRefused("GropeHelpless", akInitiator, akTarget) && !_DefeatPairRefused("GropeHelpless", "harass", akInitiator, akTarget)   ; S451
        BackHugMolest_Execute(akInitiator, akTarget)
    EndIf
EndFunction

Function DownedAct_Harass(Actor akInitiator, Actor akTarget)
    If !_DownedActRefused("Harass", akInitiator, akTarget) && !_DefeatPairRefused("Harass", "harass", akInitiator, akTarget)   ; S451
        Investigate_Execute(akInitiator, akTarget)
    EndIf
EndFunction

Function DownedAct_HelpUp(Actor akInitiator, Actor akTarget)
    If !_DownedActRefused("HelpUp", akInitiator, akTarget)
        HelpUp_Execute(akInitiator, akTarget)
    EndIf
EndFunction

Function DownedAct_KissHelpless(Actor akInitiator, Actor akTarget)
    If !_DownedActRefused("KissHelpless", akInitiator, akTarget) && !_DefeatPairRefused("KissHelpless", "harass", akInitiator, akTarget)   ; S451
        ForcedKiss_Execute(akInitiator, akTarget)
    EndIf
EndFunction

Function DownedAct_PinHelpless(Actor akInitiator, Actor akTarget)
    If !_DownedActRefused("PinHelpless", akInitiator, akTarget) && !_DefeatPairRefused("PinHelpless", "harass", akInitiator, akTarget)   ; S451
        PinHelpless_Execute(akInitiator, akTarget)
    EndIf
EndFunction

Function DownedAct_Release(Actor akInitiator, Actor akTarget)
    If !_DownedActRefused("Release", akInitiator, akTarget)
        Release_Execute(akInitiator, akTarget)
    EndIf
EndFunction

Function DownedAct_SellToSlavery(Actor akSeller, Actor akVictim)
    If !_DownedActRefused("SellToSlavery", akSeller, akVictim) && !_DefeatPairRefused("SellToSlavery", "trade", akSeller, akVictim)   ; S451
        SellToSlavery_Execute(akSeller, akVictim)
    EndIf
EndFunction

Function DownedAct_TieUp(Actor akBinder, Actor akTarget)
    If !_DownedActRefused("TieUp", akBinder, akTarget) && !_DefeatPairRefused("TieUp", "tie", akBinder, akTarget)   ; S451
        TieUp_Execute(akBinder, akTarget)
    EndIf
EndFunction

Function DownedAct_Untie(Actor akCutter, Actor akTarget)
    If !_DownedActRefused("Untie", akCutter, akTarget)
        Untie_Execute(akCutter, akTarget)
    EndIf
EndFunction

Function _ForceRecover(Actor akActor, Bool abFullRescue = True)
    If !akActor
        Return
    EndIf
    If DeDService.GetEncounterRole(akActor) == "party"   ; S374 AA1 / spec 27: a party defeat holds them - DeD stands them up
        Debug.Trace("[SNBaka] _ForceRecover refused: " + akActor.GetDisplayName() + " is held by a DeD party defeat -- S374")
        Return
    EndIf
    Bool isPlayer = (akActor == PlayerRef)
    _Log("[SNBaka] _ForceRecover ENTER: " + akActor.GetDisplayName() + " isPlayer=" + isPlayer + " abFullRescue=" + abFullRescue)
    ; If our ground window is currently running, make it exit cleanly instead of fighting us.
    _bReleaseRequested = True
    _bStandBack        = False
    StorageUtil.SetIntValue(akActor,    "SNBaka.OnGround",      0)
    StorageUtil.SetStringValue(akActor, "SNBaka.DownPose",      "")
    StorageUtil.SetIntValue(akActor,    "SNBaka.Locked",        0)
    StorageUtil.SetIntValue(akActor,    "SNBaka.StopRequested", 0)
    ; Being helped up IS the untie — a tied prisoner's one recovery path besides the tie lapsing.
    If StorageUtil.GetIntValue(akActor, "SNBaka.Tied", 0) == 1 && _DDActive()   ; S349: the DeDService restraint too
        DeDService.SetRestrained(akActor, False, "baka_tie")
    EndIf
    StorageUtil.SetIntValue(akActor,    "SNBaka.Tied",          0)
    StorageUtil.SetFloatValue(akActor,  "SNBaka.TiedUntilGT",   0.0)
    ; This used to be left set — only _OnVictimWon (a genuine struggle-escape) ever cleared it, so
    ; Release/HelpUp/Stand Back (everything routing through here) never actually ended the "captive"
    ; relationship this flag represents. Harmless on its own, but it's about to become load-bearing:
    ; Acheron's OnActorRescued checks this exact flag to tell "we legitimately freed them" apart from
    ; "AcheronNG's own defeat-duration timer rescued them out from under an intended captivity" — if
    ; this stayed 1 through a real release, that check couldn't tell the two apart.
    StorageUtil.SetIntValue(akActor,    "SNBaka.Captive",       0)
    StorageUtil.UnsetIntValue(akActor, "SNBaka.CaptureHeld")   ; S399: Release / Help Up end the captivity
    ; The victim is actually being freed now — this is where the tracked aggressor (held pacified since
    ; _EscalationCleanup, if a scene happened) finally gets its aggression back, not immediately after
    ; the scene ends. Read it before clearing the reference.
    Actor trackedThreat = StorageUtil.GetFormValue(akActor, "SNBaka.GroundWindowAggressor") as Actor
    If trackedThreat
        _PacifyActor(trackedThreat, False)
        ; End the "lover"-rank anti-re-aggro link from the escalation that downed them (humanoid
        ; aggressors too — the creature-wide sweep below only covers supported creatures).
        trackedThreat.SetRelationshipRank(akActor, 0)
        If akActor != PlayerRef
            akActor.SetRelationshipRank(trackedThreat, 0)
        EndIf
    EndIf
    ; Also sweep stale creature links from past cycles (never reverted by older builds — confirmed:
    ; a giant that had previously beaten this victim would never attack them again).
    _ClearAggressorBonds(akActor)
    StorageUtil.SetFormValue(akActor,   "SNBaka.GroundWindowAggressor", None)
    akActor.SetRestrained(False)
    akActor.SetDontMove(False)
    If !isPlayer
        _PacifyActor(akActor, False)
        _HoldActorAI(akActor, False)
    EndIf
    ; Acheron's own RescueActor (inside _ClearAcheronHold) pops a bled-out actor upright natively,
    ; the instant it's called -- no animation, just "up". Calling it HERE, before _Recover gets a
    ; chance to play its own get-up transition, left nothing down to visibly transition out of: the
    ; actor was already standing by the time our SendAnimationEvent fired. Confirmed real bug from
    ; testing: HelpUp on the player looked like they "just became up" with no stand-up animation at
    ; all. _Recover already clears the Acheron hold itself, in the right order (animate first, then
    ; clear) -- let it do that instead of racing it here. Only the abFullRescue flag needs threading
    ; through so Stand Back's "skip the dramatic rescue" intent still reaches it.
    If _IsDownedAny(akActor)
        _Recover(akActor, abFullRescue)   ; get-up transition first, THEN Acheron hold clear + essential-HP guard
    Else
        ; Already standing — e.g. the bridge's cross-script control-restore handoff fires this AFTER
        ; its own recovery ritual finished. Re-running the get-up staggered the player repeatedly and
        ; raced a second queued RescueActor (confirmed report: "after using the KEY to stand, I
        ; staggered several times and cannot attack"). Skip the ritual; everything below is the
        ; idempotent sanitize half, which is the only part the handoff needs.
        _Log("[SNBaka] _ForceRecover: " + akActor.GetDisplayName() + " is already up — sanitize only, skipping the get-up ritual")
    EndIf
    ; See _RestoreHostility's own comment: restoring aggression alone doesn't reliably make a
    ; genuinely hostile pair resume fighting once they're both back up. trackedThreat is the one
    ; actor we actually know was adversarial here (whoever downed akActor in the first place).
    _RestoreHostility(trackedThreat, akActor)
    ; Stale Acheron pacify release for NPCs too -- this existed only for the player below, so an NPC
    ; who "got up" through here could keep the native keyword-backed "ignoring & ignored by combat"
    ; state forever (confirmed live report: stuck non-aggressive AND untargetable, with nothing in
    ; Papyrus able to remove the keyword). _ReleaseAcheronPacify already refuses to touch an actor
    ; Acheron currently holds genuinely DEFEATED, so a legit down state is never stripped here.
    If !isPlayer
        _ReleaseAcheronPacify(akActor)
    EndIf
    If isPlayer
        Game.EnablePlayerControls()
        ; OStim sets this for player scenes and a force-stopped/refused scene can strand it — nothing
        ; else in either mod ever cleared it. Confirmed symptom pair: can't attack + sluggish camera
        ; after recovery. Idempotent when already clean.
        Game.SetPlayerAIDriven(False)
        ; S354 (A5b): the old Acheron pacify strip is gone with the bridge (DeD_MCM releases Acheron's holds).
    EndIf
    akActor.EvaluatePackage()
    _Log("[SNBaka] _ForceRecover: stood up " + akActor.GetDisplayName() + " (player=" + isPlayer + ")")
EndFunction

; EMERGENCY panic button (MCM > General > Maintenance), for when a liberation path went wrong and
; left an actor stuck -- non-aggressive, untargetable, frozen, ghosted, whatever. Sweeps every
; loaded actor and force-clears every hold Baka could have left: pacify/aggression, our Calm spell,
; the DoNothing AI override, restrain/DontMove/ghost/vehicle-pin/collision, lock flags, and any
; stale Acheron native pacify (the keyword-backed "ignoring & ignored by combat" state ONLY
; Acheron's own ReleaseActor can remove -- no Papyrus keyword-stripping exists, which is why stuck
; actors looked irreversible from the console). Deliberately does NOT touch an actor Acheron
; currently holds DEFEATED: that state is legitimate and owned by the down pipeline -- HelpUp or
; the get-up key is the correct way out of it, not this. Returns how many actors had a stuck state.
Int Function PanicReset()
    StorageUtil.ClearIntValuePrefix("SNBaka.CaptureHeld")   ; S399: Panic Reset ends captures too - their links go with the releases
    If _DDActive()   ; S343: DeD Downed's downs, Recovering and scene pacifies end too
        Actor[] ddAll = DeDService.GetPacifiedActors()
        Int ddI = 0
        While ddI < ddAll.Length
            DeDService.PanicRelease(ddAll[ddI])   ; S369 Y5: the restraint too (ReleaseActor kept it: stuck pacified)
            ddI += 1
        EndWhile
        DeDService.PanicRelease(PlayerRef)        ; S369 Y5: the player always, listed or not
        StorageUtil.ClearIntValuePrefix("SNBaka.DDScenePacify")
        Debug.Trace("[SNBaka][DOWNED] emergency reset: " + ddAll.Length + " DeD Downed state(s) released -- S343")
    EndIf
    _Log("[SNBaka] PanicReset: EMERGENCY sweep requested from MCM")
    ; Pop any stuck ground-window loop on its next tick, and drop any half-open transient mode.
    _bReleaseRequested       = True
    _bMidCombatGrappleActive = False
    ; Immersive Lap Sitting plugin: SitOnLap's own function can die mid-flight (confirmed live --
    ; the Papyrus stack for the whole attempt went silent right after the forced chair Activate, no
    ; error, no verdict logged, while the rest of the game kept running normally) before it ever
    ; reaches its own alias-clearing rollback. Since "one lap-sit at a time" is enforced purely by
    ; checking whether these three aliases are still filled, a death like that leaves every future
    ; attempt silently refused as "already in progress" forever. Clear them here unconditionally --
    ; harmless no-op if nothing was stuck, since ForceRefTo'ing None-filled aliases is a no-op too.
    If IsLapSitInstalled()
        Quest lapQuestReset = Game.GetFormFromFile(0x00080A, "Lap Sitting.esp") as Quest
        If lapQuestReset
            ReferenceAlias lapA0 = lapQuestReset.GetAlias(0) as ReferenceAlias
            ReferenceAlias lapA1 = lapQuestReset.GetAlias(1) as ReferenceAlias
            ReferenceAlias lapA2 = lapQuestReset.GetAlias(2) as ReferenceAlias
            ObjectReference staleChair = lapA2.GetReference()
            If lapA0
                lapA0.Clear()
            EndIf
            If lapA1
                lapA1.Clear()
            EndIf
            If lapA2
                lapA2.Clear()
            EndIf
            If staleChair
                staleChair.Disable()
                staleChair.Delete()
                _Log("[SNBaka] PanicReset: cleared a stale Lap Sitting chair/aliases")
            EndIf
        EndIf
    EndIf
    Actor[] loaded = PO3_SKSEFunctions.GetActorsByProcessingLevel(0)
    Int cleaned = 0
    Int i = 0
    While i < loaded.Length
        Actor a = loaded[i]
        If a && a != PlayerRef && !a.IsDead()
            Bool wasStuck = StorageUtil.GetIntValue(a, "SNBaka.Locked",   0) == 1 \
                || StorageUtil.GetIntValue(a, "SNBaka.Pacified", 0) == 1
            _PacifyActor(a, False, True)       ; restores original aggression (no-op if never pacified); S381 AE6: a saved 0 -> the record's
            If SNBakaCalm
                a.DispelSpell(SNBakaCalm)
            EndIf
            _HoldActorAI(a, False)
            SNBakaUI.SetNoCollision(a, False)
            _RestoreActorScale(a)
            a.SetGhost(False)
            a.SetRestrained(False)
            a.SetDontMove(False)
            a.SetVehicle(None)
            StorageUtil.SetIntValue(a, "SNBaka.Locked",        0)
            StorageUtil.SetIntValue(a, "SNBaka.StopRequested", 0)
            ; (SNBaka.OnGround/DownPose/Tied are deliberately left alone -- a genuinely downed actor
            ; is recovered by the released ground window / HelpUp, not blind-flag-wiped from here.)
            ; Pose rescue: an actor can be stuck in the defeat/bleedout ANIMATION with every flag
            ; already clean (the redown-vs-queued-rescue race, see _ClearAcheronHold) -- flag sweeps
            ; alone can't see or fix that, and HelpUp refuses ("target not downed"). Force the graph
            ; back to default for anyone NOT genuinely downed; no-op on actors standing normally.
            If !_IsDownedAny(a)
                Debug.SendAnimationEvent(a, "BleedoutStop")
                Debug.SendAnimationEvent(a, "IdleForceDefaultState")
            EndIf
            a.EvaluatePackage()
            If wasStuck
                cleaned += 1
            EndIf
        EndIf
        i += 1
    EndWhile
    ; The player, explicitly (same treatment, plus controls/camera).
    If SNBakaCalm
        PlayerRef.DispelSpell(SNBakaCalm)
    EndIf
    SNBakaUI.SetNoCollision(PlayerRef, False)
    PlayerRef.SetGhost(False)
    PlayerRef.SetRestrained(False)
    PlayerRef.SetDontMove(False)
    PlayerRef.SetVehicle(None)
    StorageUtil.SetIntValue(PlayerRef, "SNBaka.Locked",        0)
    StorageUtil.SetIntValue(PlayerRef, "SNBaka.StopRequested", 0)
    Game.EnablePlayerControls()
    Game.SetPlayerAIDriven(False)
    ; S369 W1: DeD Downed restores the camera (a bleedout / free / stuck camera state, the camera target) and every
    ; control flag natively; Papyrus cannot reach the camera state.
    PlayerRef.SendModEvent("DeD_RestoreControls", "panic reset")
    Debug.Trace("[SNBaka] PanicReset: camera + controls restore asked of DeD Downed -- S369 W1")
    ; Same pose rescue the NPC sweep gets -- the redown-vs-rescue race can leave the PLAYER visually
    ; collapsed with clean flags too. No-op when standing normally.
    If !_IsDownedAny(PlayerRef)
        Debug.SendAnimationEvent(PlayerRef, "BleedoutStop")
        Debug.SendAnimationEvent(PlayerRef, "IdleForceDefaultState")
    EndIf
    _Log("[SNBaka] PanicReset: done -- " + cleaned + " actor(s) had a stuck state")
    Return cleaned
EndFunction

; --- Help Up ---
; An NPC (or the player) helps a downed actor back to their feet. Unlike Release (which only works
; inside our brief ground window), this works whenever the target reads as downed — our OnGround
; OR an external Acheron bleedout — so it ALSO rescues a player who got stuck on the ground after a
; scene. The helper briefly crouches over the victim ("check downed") before lifting them.
Function HelpUp_Execute(Actor akInitiator, Actor akTarget)
    _ActionLaneFire(akInitiator, akTarget, "HelpUp") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)
    _Log("[SNBakaACT] HelpUp ENTER")
    If !akInitiator || !akTarget
        Return
    EndIf
    If _IsCreatureActor(akInitiator) || _IsCreatureActor(akTarget)
        _Log("[SNBaka] HelpUp_Execute: blocked — creature actor (use CreatureEscalate)")
        Return
    EndIf
    If _IsDownedAny(akInitiator)
        _Log("[SNBaka] HelpUp_Execute: blocked — initiator is downed")
        Return
    EndIf
    Bool helpUpPierce = False   ; [REV-181 fix 1] gate-pierce receipt flag (function-level: Papyrus block scoping)
    If !_IsDownedAny(akTarget)
        ; Two confirmed races land a HelpUp on a victim who is "down" to the eye but not to _IsDownedAny:
        ; (a) native bleedout whose Acheron defeat/adoption hasn't finished landing yet, and (b) a
        ; creature pin in progress — the grab temporarily rescues the victim out of Acheron to animate,
        ; so mid-pin she reads as recovered (10:52:50 log: LLM HelpUp during Joylie's falmer pin no-oped).
        ; The helper's intent is unambiguous, so wait out the transition and help once she's back down.
        Float settle = 0.0
        While settle < 15.0 && !_IsDownedAny(akTarget) && (IsActorLocked(akTarget) || akTarget.IsBleedingOut()) && !akTarget.IsDead()
            Utility.Wait(0.5)
            settle += 0.5
        EndWhile
        If !_IsDownedAny(akTarget)
            ; [REV-181 Leg 2 — FIX 1, HELUP FULL CIRCUMVENTION] The always-available release
            ; valve (user ruling of record, S255): if Acheron still tracks the target as
            ; DEFEATED, the helper's intent pierces the downed gate regardless of whether our
            ; local flags agree — the orphan-defeat class (Acheron defeated, but Held/adoption
            ; never landed on our side) used to no-op here, leaving an actor no local recovery
            ; path could unlock. The initiator requirement above is unchanged (a standing NPC
            ; or the player — the designed lanes), and this circumvention is HELUP ONLY: every
            ; other action's gates stand exactly as they were.
            _Log("[SNBaka] HelpUp_Execute: target not downed (waited " + settle + "s) — nothing to do")   ; S354: no Acheron pierce
            Return
        Else
            _Log("[SNBaka] HelpUp_Execute: down state landed after " + settle + "s — proceeding")
        EndIf
    EndIf
    ; S384: the player helps someone outside the party up - DeD Downed hears it before the lift (an enemy stays unable
    ; to fight and the help counts toward their stand-down; a bystander is simply up)
    If akInitiator == PlayerRef && akTarget != PlayerRef && !akTarget.IsPlayerTeammate() && _DDActive()
        akTarget.SendModEvent("DeD_DownedHelped", "player", 0.0)
        Debug.Trace("[SNBaka][DOWNED] help-up by the player told to DeD Downed: " + akTarget.GetDisplayName() + " -- S384")
    EndIf
    If akInitiator == PlayerRef && PlayerRef.IsInCombat() && _DDActive()   ; S344 (D-A46 / D-A50): healing in a fight
        ; S363 (user ruling, after LoreRim's Press E to Heal Followers): the potion goes to the downed person, who drinks
        ; it; its heal plays out and DeDDowned.dll stands them up once their health passes 30%. A weak potion leaves them
        ; down for another try. No lift here.
        Int healUsed = DeDService.GiveHelpUpHealing(PlayerRef, akTarget)
        If healUsed == 0
            Debug.Notification("You need a health potion to help someone up in a fight, or heal them with a spell.")
            Debug.Trace("[SNBaka][DOWNED] Help Up refused in combat: no healing -- S344")
            Return
        EndIf
        Debug.Notification("You give " + DeDService.GetHelpUpHealingName() + " to " + akTarget.GetDisplayName() + ".")
        Debug.Trace("[SNBaka][DOWNED] Help Up in combat: " + DeDService.GetHelpUpHealingName() + " given to " + akTarget.GetDisplayName() + " - the heal plays out, up at 30% health -- S363")
        Return
    EndIf
    _Log("[SNBaka] HelpUp_Execute: " + akInitiator.GetDisplayName() + " helps up " + akTarget.GetDisplayName())
    SkyrimNetApi.RegisterEvent("baka_release", \
        akInitiator.GetDisplayName() + " crouches beside " + akTarget.GetDisplayName() + " and pulls them back to their feet. " + \
        akTarget.GetDisplayName() + " is up again now — shaken and worse for wear, but no longer down.", \
        akInitiator, akTarget)
    _ClearActorTears(akTarget)
    ; Brief "check downed" before lifting. NPCs get Babo_Kneel (the same pose PoseKneel uses) — it's a
    ; custom third-person-only pose, so never sent to the player. The player instead gets the vanilla
    ; IdleTake (pick-up-object idle, has proper first-person data, already used elsewhere on the player
    ; for the same "reach down" beat) — no explicit reset after, it's a self-resetting vanilla idle.
    If akInitiator == PlayerRef
        ; No combat gate for the player: helping someone up mid-fight is a deliberate button press,
        ; and skipping the beat here is exactly what read as "I did no action" in testing. Sheathe
        ; first — the graph rejects idle events while a weapon is drawn (same fix as Tie/Untie).
        akInitiator.SheatheWeapon()
        Utility.Wait(0.8)
        Game.ForceThirdPerson()   ; idles are invisible in first person
        Debug.SendAnimationEvent(akInitiator, "IdleTake")
        Utility.Wait(2.0)
        ; NOT self-resetting after all -- confirmed live: the player's upper body stayed stuck in the
        ; take pose afterward. Same explicit reset the NPC branch always had.
        Debug.SendAnimationEvent(akInitiator, "IdleForceDefaultState")
    ElseIf !akInitiator.IsInCombat()
        Debug.SendAnimationEvent(akInitiator, "Babo_Kneel")
        Utility.Wait(2.0)
        Debug.SendAnimationEvent(akInitiator, "IdleForceDefaultState")
    EndIf
    ; [REV-177b item 7 / R-177b] spare decision BEFORE recovery; enemy victims are
    ; stood down immediately after (Oldcustard shape) — no wait-for-standup.
    Bool spareEnemy = _SpareEnemyDecided(akInitiator, akTarget)
    _ForceRecover(akTarget)
    ; [REV-181 Leg 2 item 2 — FIX 1] THE FULL FUNERAL, the SAME shared helper every bridge-side
    ; recovery path runs (one helper, both paths — the bridge global _AcheronHoldFuneral).
    ; Clearing the complete hold-state table (deadline, re-down arm, cue clocks, soft keys)
    ; means nothing on the Acheron-bridge side can re-hold or re-down this actor after a
    ; deliberate HelpUp. First deliberate Baka->bridge global call: both scripts ship in the
    ; same package, the function is Global + StorageUtil-only (no quest-instance dependency),
    ; and the presence gate keeps it a no-op when the Acheron integration is absent.
    If spareEnemy
        _SparePacifyEnemy(akTarget)
    EndIf
    ; Help Up is a deliberate caring act — Calm the target so they don't immediately re-enter combat
    ; the moment they're back on their feet (same Calm-archetype pattern used elsewhere in this file,
    ; e.g. _CalmForAnim/_PacifyActor). No-op if SNBakaCalm was never assigned, or target isn't fighting.
    If SNBakaCalm && akTarget.IsInCombat()
        akTarget.StopCombat()
        SNBakaCalm.Cast(akTarget, akTarget)
        _Log("[SNBaka] HelpUp_Execute: cast SNBakaCalm on " + akTarget.GetDisplayName())
    EndIf
EndFunction

; REV-90 (roadmap item 3 / INDEX row 14): EXECUTE — the LLM-facing killing blow on a downed
; victim. A pure delegation to _DispatchDownedAction's choice-5 leg (the same guaranteed-
; alternative execute the interact menu offers): no gate-stack rewrite, the dispatch's own
; ours/external bookkeeping + release-then-Kill sequence runs unmodified. The downed recheck
; lives HERE (LLM decisions are a snapshot; the state can change before this runs) — same
; settle-wait pattern as HelpUp_Execute for the two late-landing races. Target-down is
; deliberately NOT an eligibilityRules decorator — same ruling as HelpUp (helpup.yaml): the
; executor is the enforcement point. §5 sentinels: the _Log lines below fire unconditionally.
Function Execute_Execute(Actor akInitiator, Actor akTarget)
    _ActionLaneFire(akInitiator, akTarget, "Execute") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)
    _Log("[SNBakaACT] Execute ENTER")
    If !akInitiator || !akTarget
        Return
    EndIf
    If _DeDEncounterRefused("Execute", akInitiator, akTarget)   ; S380 A4: DeD's own "execute" outcome decides in a party defeat
        Return
    EndIf
    If _IsCreatureActor(akInitiator) || _IsCreatureActor(akTarget)
        _Log("[SNBaka] Execute_Execute: blocked — creature actor (use CreatureEscalate)")
        Return
    EndIf
    ; [REV-177b item 8 / R-177c — Oldcustard issue #2 item 8] TIED self-execution
    ; guard: self-execution is otherwise a deliberate, legal, rare choice (defeat
    ; over capture — "takes their own life rather than be taken"), but a TIED
    ; actor physically cannot (bound hands don't swing the blade). Allowed except
    ; when tied. (akInitiator == akTarget is the self-variant; other-execute by a
    ; tied prisoner stays blocked by the downed checks below as before.)
    If akInitiator == akTarget && StorageUtil.GetIntValue(akInitiator, "SNBaka.Tied", 0) == 1
        _Log("[SNBakaEXEC] Execute refused: self-execution while TIED — bound prisoners cannot take their own life (R-177c)")
        Return
    EndIf
    If _IsDownedAny(akInitiator)
        ; REV-94 Task 1.1 (user-approved 2026-10-11; scoping of record: LENIENT
        ; initiator, STRICT target): an Acheron-DEFEATED initiator is pacified,
        ; not helpless - when the ONLY "downed" signal is the Acheron hold (no
        ; local SNBaka.OnGround window, no vanilla bleedout), the initiator may
        ; execute (the REV-93 J'zargo dogfood block, class (ii)). A genuinely
        ; locally-downed initiator (OnGround/bleedout) stays blocked. Presence-
        ; gated like _DelegateDownToAcheron (bridge quest 0x800 probe): inert
        ; without Acheron, per the planner's without-Acheron requirement.
        ; _IsDownedAny itself is UNTOUCHED - this is a widening, not a removal.
        _Log("[SNBaka] Execute_Execute: blocked — initiator is downed")   ; S354: no Acheron widening
        Return
    EndIf
    If akTarget == PlayerRef
        ; Never the player — the player's defeat IS the death alternative (choice-5 rule).
        _Log("[SNBaka] Execute_Execute: blocked — the player is never the execute target")
        Return
    EndIf
    ; REV-100 fix (a): SCENE-ACTIVE GUARD — the REV-99 incident (2026-10-09 19:36:58,
    ; PROJECT_STATE §105) proved this lane inherited NONE of IsEligible's IsInSexAnimation
    ; class (psc L628/L694; ~20 other lanes carry it). BOTH frameworks, ONE refusal
    ; semantics: IsInSexAnimation reads SexLab AnimatingFaction + the OStim scene faction
    ; (OStimActorCountFaction) + the BakaSL bridge fallback, ours OR another mod's scene.
    ; Either actor mid-scene is the crash hazard — the incident kill fired on a target
    ; bound inside SexLab thread 0 and the session died one second later.
    If IsInSexAnimation(akInitiator) || IsInSexAnimation(akTarget)
        _Log("[SNBakaEXEC] Execute refused: scene active — initiator or target is mid SexLab/OStim scene (refusing before settle)")
        _ExecuteSceneRefuse(akInitiator, akTarget)
        Return
    EndIf
    If !_IsDownedAny(akTarget)
        ; Same two late-landing races as HelpUp_Execute: native bleedout not yet adopted by
        ; the Acheron bridge, or a creature pin temporarily rescuing the victim out of Acheron.
        Float settle = 0.0
        While settle < 15.0 && !_IsDownedAny(akTarget) && (IsActorLocked(akTarget) || akTarget.IsBleedingOut()) && !akTarget.IsDead()
            Utility.Wait(0.5)
            settle += 0.5
        EndWhile
        If !_IsDownedAny(akTarget)
            _Log("[SNBaka] Execute_Execute: target not downed (waited " + settle + "s) — refusing")
            Return
        EndIf
        _Log("[SNBaka] Execute_Execute: down state landed after " + settle + "s — proceeding")
    EndIf
    ; REV-92 Task 2.2: execution gate - MCM "Execution Action Use" levels checked BEFORE the
    ; dispatch (the LLM path's only entry point; the player's own downed-menu choice-5 leg is
    ; never gated). All refusal narration + sentinels fire inside _ExecuteGateCheck.
    If !_ExecuteGateCheck(akInitiator, akTarget)
        Return
    EndIf
    If _IsDownedAny(akTarget)
        _Log("[SNBaka] Execute_Execute: " + akInitiator.GetDisplayName() + " executes " + akTarget.GetDisplayName() + " - delegating to dispatch choice 5")
        _DispatchDownedAction(5, akInitiator, akTarget)
    Else
        _Log("[SNBaka] Execute_Execute: target not downed after settle - refusing")
    EndIf
EndFunction

; REV-92 Task 2.2/2.3 - EXECUTION GATE (state + helpers). The gate runs INSIDE Execute_Execute
; for every LLM-originated fire, before the dispatch. Levels (MCM "Execution Action Use", key
; SNBaka.ExecuteGateLevel, default 0 = Unlimited): level 2 refuses ALL LLM fires outright;
; level 1 refuses NON-companion fires outright and asks the player (popup) for companion fires -
; INCLUDING commanded companions (user ruling 2026-10-10: an order is intent, consent is the
; player's). The player's own downed-menu choice-5 leg is NEVER gated (it already IS the
; player's decision).
Int _execGatePending = 0          ; 0 = idle, 1 = popup open, 2 = answered-accept, -1 = answered-deny
Actor _execGateInitiator = None
Actor _execGateTarget = None

; Sync/async determination of record (REV-92 Task 2.3a): the framework CANNOT hold a YAML
; action result open - the fire is a one-way Papyrus call from SkyrimNet's pipeline with no
; return channel the executor could block on. Designed as PAUSE-AND-WAIT instead (rev-77/78
; menu precedent): the popup Focus()-pauses the world, the executor polls for the answer with
; a hard 30s timeout -> deny-on-timeout is the fallback shape; never a hang. MOOT (target
; recovered/died) auto-closes as moot.
Bool Function _ExecuteGateCheck(Actor akInitiator, Actor akTarget)
    Int level = _ExecuteGateLevel()
    If level == 0
        Return True    ; Level 1 (Unlimited): no check.
    EndIf
    Bool isCompanion = _ExecuteIsCompanion(akInitiator)
    If level == 2
        _Log("[SNBaka] Execute_Execute: gate level 3 (Always ask) - asking player")
    ElseIf isCompanion
        _Log("[SNBaka] Execute_Execute: gate level 2 (Companions ask) - companion fire, asking player (commanded companions included, user ruling)")
    Else
        _Log("[SNBaka] Execute_Execute: gate level 2 - non-companion fire refused (reason=Companions Ask, non-companion)")
        _ExecuteGateRefuse(akInitiator, akTarget, "not one of the player's companions - the kill is not theirs to take")
        Return False
    EndIf
    If _execGatePending != 0
        _Log("[SNBaka] Execute_Execute: gate popup already open - refusing re-entrant fire")
        Return False
    EndIf
    _execGatePending = 1
    _execGateInitiator = akInitiator
    _execGateTarget = akTarget
    _Log("[SNBakaEXEC] Execute gate: POPUP-OPEN - " + akInitiator.GetDisplayName() + " vs " + akTarget.GetDisplayName())
    If SNBakaUI.IsAvailable()
        SNBakaUI.ShowExecuteConfirm(akInitiator, akTarget)
    Else
        _Log("[SNBaka] Execute_Execute: SNBakaUI unavailable - popup impossible, denying")
        _ExecuteGateAnswer(False, "popup unavailable")
        Return False
    EndIf
    ; Bounded wait: answer arrives via OnSNBakaMenuChoice ("execconfirm"); moot when the target
    ; recovers or dies; 30s timeout -> deny. The world is paused by the popup Focus(), so the
    ; poll costs nothing; the wait is always bounded - never a hang.
    String reason = "the player declined"
    Float waited = 0.0
    While _execGatePending == 1 && waited < 30.0
        Utility.Wait(0.25)
        waited += 0.25
        If _execGateTarget && (_execGateTarget.IsDead() || !_IsDownedAny(_execGateTarget))
            _Log("[SNBakaEXEC] Execute gate: MOOT - target recovered or died while waiting")
            _ExecuteGateAnswer(False, "moot")
            reason = "the moment passed - the victim is no longer helpless"
        EndIf
    EndWhile
    If _execGatePending == 1
        _Log("[SNBakaEXEC] Execute gate: TIMEOUT after " + waited + "s - denying (deny-on-timeout)")
        _ExecuteGateAnswer(False, "timeout")
        reason = "the player did not answer in time"
    EndIf
    Bool accepted = (_execGatePending == 2)
    _execGatePending = 0
    _execGateInitiator = None
    _execGateTarget = None
    If accepted
        _Log("[SNBakaEXEC] Execute gate: ACCEPT - proceeding")
    Else
        _ExecuteGateRefuse(akInitiator, akTarget, reason)
    EndIf
    Return accepted
EndFunction

; Popup answer path: DLL ExecuteConfirm mode falls through OnJSChoice's normal path as
; SNBaka_MenuChoice strArg="execconfirm", numArg 0 = accept / -1 = decline (also the DLL's
; timeout/moot auto-close token). Sentinel prefix [SNBakaEXEC].
Function _ExecuteGateAnswer(Bool abAccept, String asSource)
    If _execGatePending != 1
        Return    ; already answered or abandoned - spurious close is a no-op
    EndIf
    If abAccept
        _execGatePending = 2
        _Log("[SNBakaEXEC] Execute gate: ACCEPT (" + asSource + ")")
    Else
        _execGatePending = -1
        _Log("[SNBakaEXEC] Execute gate: DENY (" + asSource + ")")
    EndIf
EndFunction

; Refusal narration (decline/timeout/moot/non-companion): registered as a SkyrimNet event so
; the LLM sees the attempt failed and never claims the kill landed. Same cue shape as
; baka_release/baka_capture.
Function _ExecuteGateRefuse(Actor akInitiator, Actor akTarget, String asWhy)
    _Log("[SNBakaEXEC] Execute gate REFUSE - " + akInitiator.GetDisplayName() + " -> " + akTarget.GetDisplayName() + " (" + asWhy + ")")
    SkyrimNetApi.RegisterEvent("baka_execute_refused", \
        akInitiator.GetDisplayName() + " moves to finish " + akTarget.GetDisplayName() + " - but the killing blow does not land. " + asWhy + ". " + \
        "The moment passes without a death; keep roleplaying accordingly (do not claim the kill happened).", \
        akInitiator, akTarget)
EndFunction

; REV-100 fix (a): scene-active refusal narration (register entry 12a - user-edited
; wording of record, REV-101): same baka_execute_refused cue shape as _ExecuteGateRefuse
; so the LLM never claims a kill that was refused because either actor was mid
; SexLab/OStim scene. ASCII-only per the v8 checklist rider.
Function _ExecuteSceneRefuse(Actor akInitiator, Actor akTarget)
    _Log("[SNBakaEXEC] Execute refused: scene active - " + akInitiator.GetDisplayName() + " holds off from finishing " + akTarget.GetDisplayName() + " mid-scene")
    SkyrimNetApi.RegisterEvent("baka_execute_refused", \
        akInitiator.GetDisplayName() + " holds off - killing someone mid-act would end the fun, and the moment doesn't call for it. " + \
        "The killing blow does not land; keep roleplaying accordingly (do not claim the kill happened).", \
        akInitiator, akTarget)
EndFunction

Int Function _ExecuteGateLevel()
    Actor p = PlayerRef
    If !p
        p = Game.GetPlayer()
    EndIf
    Return StorageUtil.GetIntValue(p, "SNBaka.ExecuteGateLevel", 0)
EndFunction

Bool Function _ExecuteIsCompanion(Actor akActor)
    ; Companion = the player's teammate. IsPlayerTeammate() is the exact check this file already
    ; uses for followers (the FollowerSlavery gate, formerly L6555).
    If !akActor
        Return False
    EndIf
    If akActor == PlayerRef
        Return True
    EndIf
    Return akActor.IsPlayerTeammate()
EndFunction

; --- Capture ---
; The captor takes a DOWNED victim prisoner instead of killing/looting/leaving. This RESOLVES the
; encounter: the captor stops fighting (so combat does NOT resume), the victim is brought out of the
; down/bleedout state, and a captive relationship is recorded for SkyrimNet to roleplay (captor =
; master, victim = prisoner/slave). Works for both a Baka ground-window down AND an Acheron bleedout.
Function Capture_Execute(Actor akCaptor, Actor akVictim)
    _ActionLaneFire(akCaptor, akVictim, "Capture") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)
    _Log("[SNBakaACT] Capture ENTER")
    If !akCaptor || !akVictim
        Return
    EndIf
    If _IsCreatureActor(akCaptor) || _IsCreatureActor(akVictim)
        _Log("[SNBaka] Capture: blocked — creature actor")
        Return
    EndIf
    If _IsDownedAny(akCaptor)
        _Log("[SNBaka] Capture: blocked — captor is downed")
        Return
    EndIf
    If !_IsDownedAny(akVictim)
        _Log("[SNBaka] Capture: target not downed — ignored")
        Return
    EndIf
    ; NPC-vs-NPC is now supported: the Calm spell + "stand down everyone hostile to the CAPTIVE"
    ; detection works regardless of who the captor is, so we no longer gate this to the player.
    _Log("[SNBaka] Capture: " + akCaptor.GetDisplayName() + " captures " + akVictim.GetDisplayName())
    Bool isPlayer = (akVictim == PlayerRef)

    ; ---- PLAYER hybrid: a brief HELD-CAPTIVE beat on the ground first, THEN freed as captive. ----
    ; The player stays down (bleedout/Acheron hold, untouched) while the captor claims them out loud —
    ; "you've been taken" — then we pull them up and hand off to the ally-faction captive state below.
    If isPlayer
        _bResetDownWindow = True
        SkyrimNetApi.RegisterEvent("baka_capture", \
            akCaptor.GetDisplayName() + " pins the beaten " + akVictim.GetDisplayName() + " down and claims them as a prisoner — the fight is over. " + \
            "Have " + akCaptor.GetDisplayName() + " SAY something RIGHT NOW while " + akVictim.GetDisplayName() + " is still held helpless on the ground — assert ownership, threaten, gloat, or give an order.", \
            akCaptor, akVictim)
        Utility.Wait(6.0)   ; the captive beat — player remains downed/held
    EndIf

    ; ---- Free the victim out of the down/bleedout state (player AFTER the beat; NPCs immediately). ----
    _bReleaseRequested = True                                  ; ends any running Baka ground window
    StorageUtil.SetIntValue(akVictim, "SNBaka.OnGround", 0)
    StorageUtil.SetStringValue(akVictim, "SNBaka.DownPose", "")
    _ClearAcheronHold(akVictim)   ; clear Acheron defeat/hold -> Downed_SkyrimNet + the bridge stand down

    ; VISUAL: the captor SEIZES the victim by the arm (reusing the arm-hold paired animation) — for the
    ; player this reads as being hauled up and led away; for NPCs it's the grab/lead-away.
    If LockBoth(akCaptor, akVictim)
        PlayPairedSimpleAnim(akCaptor, akVictim, 0.0, 0.0, 0.0, "BaboHoldArmM", "BaboHoldArmF", 4.0)
        UnlockBoth(akCaptor, akVictim)
    EndIf

    ; End the fight LAST, so the pacify isn't undone by the animation above. Captor + whole nearby
    ; group go ALLY rank so faction hostility can't re-open the fight on the new prisoner.
    ; S399: a capture is a lasting captivity - its links stay until Release / Help Up / Panic Reset, never undone by the
    ; end of the down the capture itself brings about (DeD_Recovered)
    StorageUtil.SetIntValue(akVictim, "SNBaka.CaptureHeld", 1)
    _PacifyActor(akCaptor, True)
    akCaptor.StopCombat()
    akCaptor.StopCombatAlarm()
    _AllyLink(akCaptor, akVictim)   ; S397
    akCaptor.EvaluatePackage()
    _PacifyNearbyHostiles(akVictim, 3000.0)
    If !isPlayer
        _PacifyActor(akVictim, True)
        _AllyLink(akVictim, akCaptor)   ; S397
    EndIf
    If isPlayer
        Game.EnablePlayerControls()
    EndIf

    ; Captive state + the final "now you're my captive" cue (the held beat already prompted the claim).
    StorageUtil.SetIntValue(akVictim, "SNBaka.Captive", 1)
    If isPlayer
        SkyrimNetApi.RegisterEvent("baka_capture", \
            akCaptor.GetDisplayName() + " hauls " + akVictim.GetDisplayName() + " up by the arm — now " + akCaptor.GetDisplayName() + "'s captive, no longer enemies. Keep roleplaying as captor and prisoner.", \
            akCaptor, akVictim)
    Else
        SkyrimNetApi.RegisterEvent("baka_capture", \
            akCaptor.GetDisplayName() + " seizes " + akVictim.GetDisplayName() + " by the arm and claims them as a prisoner — the fight is over, they are no longer enemies. " + \
            akVictim.GetDisplayName() + " is now " + akCaptor.GetDisplayName() + "'s captive. " + \
            "Have " + akCaptor.GetDisplayName() + " SAY something to their new captive right now — assert ownership, threaten, gloat, or give an order — then keep roleplaying as captor/master.", \
            akCaptor, akVictim)
    EndIf
EndFunction

; --- Sell to Slavery ---
; The captor hauls the defeated PLAYER off to a slave auction, handing them to Simple Slavery Plus
; Plus (the "SSLV Entry" mod event). OPTIONAL: no-ops cleanly if Simple Slavery isn't installed or the
; MCM toggle is off. NPC victims just get a narrative beat (Simple Slavery only auctions the player).
Function SellToSlavery_Execute(Actor akSeller, Actor akVictim)
    _ActionLaneFire(akSeller, akVictim, "SellToSlavery") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)
    _Log("[SNBakaACT] SellToSlavery ENTER")
    If !akSeller || !akVictim
        Return
    EndIf
    ; Real plugin-presence check (same pattern Ostim_interactions uses for Stage Flow) -- the "SSLV
    ; Entry" mod event no-ops harmlessly without SS++, but everything BEFORE it (clearing the defeat
    ; state, re-enabling player controls, the capture narration) very much doesn't: without the actual
    ; auction to hand off to, this action just silently freed the victim.
    String dest = _SellDestination()   ; S456 (R-SA1): Slave Auction first when installed
    If dest == ""
        _Log("[SNBaka] SellToSlavery: blocked - no auction mod (Simple Slavery++ / Slave Auction) installed")
        Return
    EndIf
    If _IsCreatureActor(akSeller) || _IsCreatureActor(akVictim)
        _Log("[SNBaka] SellToSlavery: blocked — creature actor")
        Return
    EndIf
    If _IsDownedAny(akSeller)
        _Log("[SNBaka] SellToSlavery: blocked — seller is downed")
        Return
    EndIf
    ; Every other SNBaka_Downed sibling (HelpUp, Capture, ...) checks the target is actually downed
    ; before doing anything -- this one didn't, so nothing stopped it firing on a fully healthy,
    ; standing victim (the player included) and sending them straight to auction with no precondition.
    If !_IsDownedAny(akVictim)
        _Log("[SNBaka] SellToSlavery: blocked — victim not downed")
        Return
    EndIf
    If akVictim != PlayerRef
        ; Simple Slavery auctions the player only — narrate the rest.
        SkyrimNetApi.RegisterEvent("baka_capture", \
            akSeller.GetDisplayName() + " hauls the defeated " + akVictim.GetDisplayName() + " away to be sold into slavery.", \
            akSeller, akVictim)
        Return
    EndIf
    If !bSellToSlavery
        _Log("[SNBaka] SellToSlavery: disabled in MCM — skipped")
        Return
    EndIf
    If dest == "sa"   ; S456: ask the Slave Auction first; it lets go only on its yes
        Debug.Trace("[SNBaka][SLAVEAUCTION] free SellToSlavery -> Slave Auction -- S456")
        _SlaveAuctionHandOff(akSeller, akVictim, 0)
        Return
    EndIf
    ; Clean the defeat state before the hand-off so the player isn't bleeding out/Acheron-held at the
    ; auction. _bReleaseRequested only helps if a _DefeatGroundWindow loop happens to be actively
    ; polling it right now (e.g. victim came from a plain vanilla bleedout or a standalone Acheron
    ; hold, neither of which has one running) -- UnlockBoth explicitly clears SNBaka.Locked on both
    ; actors regardless, the same guarantee Capture_Execute gets from its own LockBoth/UnlockBoth
    ; cycle. Without it, a player sent to auction from one of those states would stay SNBaka.Locked=1
    ; forever, locked out of every Baka interaction after returning from the auction.
    _ClearAcheronHold(akVictim)
    _bReleaseRequested = True
    StorageUtil.SetIntValue(akVictim, "SNBaka.OnGround", 0)
    UnlockBoth(akSeller, akVictim)
    SkyrimNetApi.RegisterEvent("baka_capture", \
        akSeller.GetDisplayName() + " drags " + akVictim.GetDisplayName() + " off to be sold at a slave auction.", \
        akSeller, akVictim)
    Utility.Wait(1.0)
    ; Hand off to Simple Slavery Plus Plus via its "SSLV Entry" mod event. If SS++ isn't installed,
    ; nothing is listening and this is a harmless no-op (so it's a soft dependency).
    SendModEvent("SSLV Entry")
    _Log("[SNBaka] SellToSlavery: sent SSLV Entry")
EndFunction

; --- EnslaveFollower ---
; An NPC hauls the player's DOWNED follower off into slavery via the Follower Slavery Mod (FSM).
; Deliberately narrow so the LLM can never confuse it with SellToSlavery (which auctions the PLAYER
; via Simple Slavery++): the captor must be a living, non-creature NPC; the target must be a downed
; player-TEAMMATE (never the player); and the player must be either downed themselves or farther
; than fSlaveryPlayerDistance — you only lose a follower you couldn't defend.
Function EnslaveFollower_Execute(Actor akCaptor, Actor akFollower)
    _ActionLaneFire(akCaptor, akFollower, "EnslaveFollower") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)
    _Log("[SNBakaACT] EnslaveFollower ENTER")
    If !bEnabled || !bFollowerSlavery || !akCaptor || !akFollower
        Return
    EndIf
    _EnslaveFollowerCore(akCaptor, akFollower)
EndFunction

; S371: the hand-off itself, shared by the free action (above, behind its MCM toggle) and DeD Downed's "enslave"
; victor outcome (its own selection-chance level, ruling R-SL6).
Bool Function _EnslaveFollowerCore(Actor akCaptor, Actor akFollower)
    If !bEnabled || !akCaptor || !akFollower
        Return False
    EndIf
    String dest = _EnslaveDestination()   ; S456 (R-SA1 / R-SA2): Slave Auction first when installed
    If dest == ""
        _Log("[SNBaka] EnslaveFollower: blocked - neither Follower Slavery Mod (open its MCM and Install) nor Slave Auction ready")
        StorageUtil.SetStringValue(PlayerRef, "SNBaka.SaleWhy", "no slavery mod ready")
        Return False
    EndIf
    If akFollower == PlayerRef || akCaptor == PlayerRef
        _Log("[SNBaka] EnslaveFollower: blocked — player involved (SellToSlavery is the player path)")
        Return False
    EndIf
    If _IsCreatureActor(akCaptor) || _CreatureAnimKey(akCaptor) != "" || akCaptor.IsDead() || _IsDownedAny(akCaptor)
        _Log("[SNBaka] EnslaveFollower: blocked — captor is a creature, dead, or downed")
        Return False
    EndIf
    If !akFollower.IsPlayerTeammate()
        _Log("[SNBaka] EnslaveFollower: blocked — " + akFollower.GetDisplayName() + " is not a follower of the player")
        Return False
    EndIf
    If !_IsDownedAny(akFollower)
        _Log("[SNBaka] EnslaveFollower: blocked — follower is not downed")
        Return False
    EndIf
    If IsActorLocked(akFollower) || IsInSexAnimation(akFollower)
        _Log("[SNBaka] EnslaveFollower: blocked — follower is mid-interaction/scene")
        Return False
    EndIf
    If !_IsDownedAny(PlayerRef) && PlayerRef.GetDistance(akFollower) < fSlaveryPlayerDistance
        _Log("[SNBaka] EnslaveFollower: blocked — player is up and close enough to intervene (" + PlayerRef.GetDistance(akFollower) + " < " + fSlaveryPlayerDistance + ")")
        Return False
    EndIf
    _Log("[SNBaka] EnslaveFollower: " + akCaptor.GetDisplayName() + " enslaves the downed " + akFollower.GetDisplayName() + " (to " + dest + ")")
    ; Visual cue: the captor kneels over the follower, binding them for the road (captor is always
    ; an NPC here, so the third-person-only Babo_Kneel is safe — same beat HelpUp/TieUp use).
    Debug.SendAnimationEvent(akCaptor, "Babo_Kneel")
    Utility.Wait(2.0)
    Debug.SendAnimationEvent(akCaptor, "IdleForceDefaultState")
    If dest == "sa"   ; S456: the Slave Auction, that companion only (num 2); the player stays free and may go to bid
        If !_SlaveAuctionHandOff(akCaptor, akFollower, 2)
            Return False
        EndIf
        SkyrimNetApi.RegisterEvent("baka_enslaved", \
            akCaptor.GetDisplayName() + " binds the beaten " + akFollower.GetDisplayName() + " and hauls them off to be sold at a slave auction - they are no longer part of the player's party.", \
            akCaptor, akFollower)
        _Notify(akFollower.GetDisplayName() + " has been taken to the slave auction!")
        Return True
    EndIf
    StorageUtil.SetIntValue(akFollower, "DeD_FSM_OwnSale", 1)   ; S456 B3: baka_enslaved tells it; the watch adds the bio step only
    ; Clean OUR entire state off the follower first (Acheron hold, locks, pacify, bonds, ghost) —
    ; FSM force-moves and re-manages them from here on; two systems must never co-own the actor.
    _ForceRecover(akFollower)
    ; Narrate BEFORE the handoff so the LLM knows exactly what happened, to whom, by whom.
    SkyrimNetApi.RegisterEvent("baka_enslaved", \
        akCaptor.GetDisplayName() + " binds the beaten " + akFollower.GetDisplayName() + " and drags them away into slavery — they are no longer part of the player's party.", \
        akCaptor, akFollower)
    _Notify(akFollower.GetDisplayName() + " has been taken into slavery!")
    ; FSM's documented external API (fsm_utilityscript.psc): offer the captor as the master, with
    ; fallback allowed so FSM picks a valid one if the captor doesn't qualify as a master.
    Int hEnslave = ModEvent.Create("fsm_enslavefollower")
    If hEnslave
        ModEvent.PushForm(hEnslave, akFollower)
        ModEvent.PushForm(hEnslave, akCaptor)
        ModEvent.PushString(hEnslave, "")
        ModEvent.PushBool(hEnslave, True)
        ModEvent.Send(hEnslave)
        _Log("[SNBaka] EnslaveFollower: fsm_enslavefollower sent (follower=" + akFollower.GetDisplayName() + " master=" + akCaptor.GetDisplayName() + ", fallback allowed)")
    Else
        _Log("[SNBaka] EnslaveFollower: ERROR — ModEvent.Create failed, FSM handoff not sent")
        Return False
    EndIf
    SendModEvent("SNBaka_FSMLookSoon")   ; S456 B2: look 5 s and 20 s later (FSM may pick another master)
    Return True
EndFunction

; --- SitOnLap (plugin: Immersive Lap Sitting) ---
; The speaker settles onto the lap of a currently-SEATED actor (player or NPC), by driving that
; mod's own machinery exactly the way its "sit on my lap" dialogue fragment does (read from its
; compiled TIF): fill quest alias 0 (LapSitNPC) with the sitter, self-cast HSF_LapSitSpell on the
; lap OWNER (whose position the invisible chair is aligned to), start its hold-still scene. The
; mod's own chair script handles the entire lifecycle from there, including cleanup when the
; player walks away. Soft dependency -- every form is resolved per-call via GetFormFromFile, and
; Setup()/the MCM keep the action out of the LLM's menu when the esp is absent or the toggle off.
; LLM-facing entry (YAML lap_sit.yaml — exact 2-param arity match for SkyrimNet's dispatcher).
; Player-as-sitter is blocked on this path; the interact menu's own entry goes through
; LapSitPlayer_Execute below instead.
Function LapSit_Execute(Actor akSitter, Actor akSeated)
    _ActionLaneFire(akSitter, akSeated, "LapSit") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)
    _DoLapSit(akSitter, akSeated, False)
EndFunction

; Interact-menu entry (menu id 25, "Sit on Lap"): the PLAYER sits on the seated target's lap.
; Menu path notifies on failure -- a clicked button that silently does nothing reads as broken.
Function LapSitPlayer_Execute(Actor akCaster, Actor akTarget)
    _ActionLaneFire(akCaster, akTarget, "LapSit") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)
    If akCaster != PlayerRef
        Return
    EndIf
    _DoLapSit(PlayerRef, akTarget, True)
EndFunction

Function _DoLapSit(Actor akSitter, Actor akSeated, Bool abPlayerSitter)
    _Log("[SNBakaACT] SitOnLap ENTER (playerSitter=" + abPlayerSitter + ")")
    If !bEnabled || !bLapSitEnabled || !akSitter || !akSeated || akSitter == akSeated
        If abPlayerSitter && !bLapSitEnabled
            _Notify("Lap Sitting is disabled in the Baka MCM (Lap Sitting page).")
        EndIf
        Return
    EndIf
    If akSitter == PlayerRef && !abPlayerSitter
        ; The LLM never drives the player onto a lap -- the player does that themselves via the
        ; interact menu (LapSitPlayer_Execute) or the mod's own dialogue.
        _Log("[SNBaka] SitOnLap: blocked — player as sitter on the LLM path")
        Return
    EndIf
    Quest lapQuest = Game.GetFormFromFile(0x00080A, "Lap Sitting.esp") as Quest
    Spell lapSpell = Game.GetFormFromFile(0x000802, "Lap Sitting.esp") as Spell
    Scene lapScene = Game.GetFormFromFile(0x00080F, "Lap Sitting.esp") as Scene
    If !lapQuest || !lapSpell
        _Log("[SNBaka] SitOnLap: blocked — Lap Sitting.esp not installed")
        If abPlayerSitter
            _Notify("Sit on Lap requires the Immersive Lap Sitting mod.")
        EndIf
        Return
    EndIf
    If _IsCreatureActor(akSitter) || _CreatureAnimKey(akSitter) != "" || _IsCreatureActor(akSeated) || _CreatureAnimKey(akSeated) != ""
        _Log("[SNBaka] SitOnLap: blocked — creature actor")
        Return
    EndIf
    If akSitter.IsInCombat() || akSeated.IsInCombat()
        _Log("[SNBaka] SitOnLap: blocked — combat")
        Return
    EndIf
    If akSeated.GetSitState() != 3
        _Log("[SNBaka] SitOnLap: blocked — " + akSeated.GetDisplayName() + " is not actually seated (sitState=" + akSeated.GetSitState() + ")")
        If abPlayerSitter
            _Notify(akSeated.GetDisplayName() + " is not sitting on anything.")
        EndIf
        Return
    EndIf
    If akSitter.GetSitState() != 0
        _Log("[SNBaka] SitOnLap: blocked — sitter is themselves sitting/transitioning")
        Return
    EndIf
    If akSitter.GetDistance(akSeated) > 600.0
        _Log("[SNBaka] SitOnLap: blocked — too far apart (" + akSitter.GetDistance(akSeated) + ")")
        Return
    EndIf
    If _IsDownedAny(akSitter) || _IsDownedAny(akSeated) || IsActorLocked(akSitter) || IsActorLocked(akSeated) \
            || IsInSexAnimation(akSitter) || IsInSexAnimation(akSeated)
        _Log("[SNBaka] SitOnLap: blocked — an actor is downed/locked/mid-scene")
        Return
    EndIf
    ; ONE lap-sit at a time, globally -- the mod has a single alias + chair flow. Either alias
    ; occupied (its NPC-on-lap alias 0 OR its player-sits alias 1) means a sit is already running.
    ReferenceAlias sitterAlias = lapQuest.GetAlias(0) as ReferenceAlias   ; LapSitNPC
    ReferenceAlias lapOwnerAlias = lapQuest.GetAlias(1) as ReferenceAlias ; SitonLapNPC (the mod's player-sits flow)
    If !sitterAlias
        _Log("[SNBaka] SitOnLap: blocked — could not resolve the LapSitNPC alias")
        Return
    EndIf
    If sitterAlias.GetReference() != None || (lapOwnerAlias && lapOwnerAlias.GetReference() != None)
        _Log("[SNBaka] SitOnLap: blocked — a lap-sit is already in progress (mod supports one at a time)")
        If abPlayerSitter
            _Notify("Someone is already sitting on a lap - one at a time.")
        EndIf
        Return
    EndIf
    ; A start-game-enabled quest can still be found stopped (mod added mid-save, or its RunOnce flag
    ; after a stop) -- ForceRefTo on a stopped quest silently no-ops, which reads as "did nothing".
    If !lapQuest.IsRunning()
        lapQuest.Start()
        Utility.Wait(0.2)
        _Log("[SNBaka] SitOnLap: HSF_LapSitQuest was not running — Start() called (running now=" + lapQuest.IsRunning() + ")")
    EndIf
    _Log("[SNBaka] SitOnLap: " + akSitter.GetDisplayName() + " sits on " + akSeated.GetDisplayName() + "'s lap (playerSitter=" + abPlayerSitter + ")")

    ; EXACT replication of the mod's two flows, from its DECOMPILED sources (Champollion) -- the
    ; string-level reverse-engineering had the two flows INVERTED, which is why every earlier attempt
    ; failed. Ground truth:
    ;   * Alias 0 (LapSitNPC)   = the NPC whose lap the PLAYER sits on (flow 805, spell/MGEF). The
    ;     DoNothing scene (0x80F) holds THIS actor still.
    ;   * Alias 1 (SitonLapNPC) = the NPC who sits on the SEATED PLAYER's lap (flow 807) -- driven by
    ;     an AI PACKAGE attached to the alias (HSF_SitonLapPkg -> sits in the LapChair alias), never
    ;     by Activate.
    ;   * Alias 2 (LapChair)    = the placed invisible chair (the package's sit target).
    ; The chair script (on the FURN base) owns cleanup for every placed instance: once the player is
    ; >100 units away it clears all three aliases and deletes itself.
    Furniture chairBase = Game.GetFormFromFile(0x000803, "Lap Sitting.esp") as Furniture
    If !chairBase
        _Log("[SNBaka] SitOnLap: could not resolve the NPCChair furniture — aborting")
        Return
    EndIf
    ReferenceAlias chairAlias = lapQuest.GetAlias(2) as ReferenceAlias   ; LapChair
    ObjectReference chair = akSeated.PlaceAtMe(chairBase)
    If !chair
        _Log("[SNBaka] SitOnLap: PlaceAtMe returned None — aborting")
        Return
    EndIf
    Float ownerZ = akSeated.GetAngleZ()
    Float ownerY = akSeated.GetAngleY()

    If abPlayerSitter
        ; Flow 805 replica (player sits on the seated NPC's lap), minus the spell wrapper -- its
        ; magic effect's entire body is this placement + Activate, and skipping the cast avoids the
        ; casting-animation problems Spell.Cast caused from script. Constants verbatim from the MGEF.
        chair.MoveTo(akSeated, 40.0 * Math.Sin(ownerZ + 27.0), 40.0 * Math.Cos(ownerZ + 27.0), 0.0, True)
        chair.SetAngle(0.0, ownerY, ownerZ - 50.0)
        chair.SetPosition(chair.GetPositionX(), chair.GetPositionY(), chair.GetPositionZ() + 5.0)
        If sitterAlias
            sitterAlias.ForceRefTo(akSeated)   ; alias 0: the lap owner, held by the DoNothing scene
        EndIf
        Utility.Wait(0.2)
        chair.Activate(akSitter)
        If lapScene
            lapScene.Start()                   ; holds the owner NPC still while the player sits
        EndIf
    Else
        ; Flow 807 replica (NPC sits on the seated owner's lap). Constants verbatim from the TIF.
        ; No Activate -- filling alias 1 hands the NPC to the mod's own sit package.
        If chairAlias
            chairAlias.ForceRefTo(chair)       ; must be filled BEFORE the sitter alias (package target)
        EndIf
        chair.MoveTo(akSeated, 35.0 * Math.Sin(ownerZ + 44.0), 35.0 * Math.Cos(ownerZ + 44.0), 0.0, True)
        chair.SetAngle(0.0, ownerY, ownerZ - 75.0)
        chair.SetPosition(chair.GetPositionX(), chair.GetPositionY(), chair.GetPositionZ() + 6.0)
        If lapOwnerAlias
            lapOwnerAlias.ForceRefTo(akSitter) ; alias 1 (SitonLapNPC): the package-driven sitter
        EndIf
        akSitter.EvaluatePackage()             ; kick the sit package immediately
        _Log("[SNBaka] SitOnLap: chair placed at " + chair.GetPositionX() + "," + chair.GetPositionY() + "," + chair.GetPositionZ() \
            + "  sitterAliasTook=" + (lapOwnerAlias && lapOwnerAlias.GetReference() == akSitter) \
            + "  chairAliasTook=" + (chairAlias && chairAlias.GetReference() == chair))
        ; NPC-NPC only: the mod's flow assumes a player owner (who holds still by themselves) --
        ; an NPC owner needs the same scene hold flow 805 gives, or their AI may stand them up.
        If akSeated != PlayerRef
            If sitterAlias
                sitterAlias.ForceRefTo(akSeated)
            EndIf
            If lapScene
                lapScene.Start()
            EndIf
        EndIf
    EndIf

    ; Verify the sitter actually engages the chair. Package-driven sitters WALK there, so allow a
    ; real approach window; sitState leaves 0 as soon as the furniture grabs them. FOLLOWER
    ; LIMITATION (suspected live with Ashe, a custom-framework follower): a follower's own
    ; high-priority follow package can outrank the mod's alias sit package, leaving the sitter
    ; standing forever -- so if the package hasn't engaged them after a few seconds, force the sit
    ; with a direct chair Activate (reliable for NPCs on an ACCESSIBLE chair -- the one earlier
    ; Activate failure was a mis-placed overlapping chair, not the mechanism).
    ; Real-clock elapsed, NOT a naive tick counter -- same class of bug already found and fixed
    ; elsewhere this session (_WaitOrAbort, _PollResist, _RecoveryPeriod): under VM load a
    ; Utility.Wait(0.5) can genuinely take several times longer than 0.5 real seconds, so counting
    ; "sitWait += 0.5" per iteration silently let this loop's real duration balloon far past its
    ; nominal 12s cap -- plausibly for minutes, which is long enough to explain a Papyrus call that
    ; never returns and, if SkyrimNet's action dispatcher processes one call at a time, would
    ; silence every OTHER actor's actions behind it too (confirmed live: nothing executed for
    ; anyone for 6+ minutes after one SitOnLap call).
    Float sitCap = 3.0
    If !abPlayerSitter
        sitCap = 12.0
    EndIf
    Bool forcedSit = False
    Float sitStartRT = Utility.GetCurrentRealTime()
    While (Utility.GetCurrentRealTime() - sitStartRT) < sitCap && akSitter.GetSitState() == 0
        Utility.Wait(0.5)
        If !abPlayerSitter && !forcedSit && (Utility.GetCurrentRealTime() - sitStartRT) >= 3.0
            forcedSit = True
            ; Confirmed live: a direct chair Activate() ALONE still wasn't enough for a follower --
            ; her framework's own AI kept reasserting and cancelling the sit transition before it
            ; could stick, same as the alias package losing to it. _HoldActorAI is the SAME priority-
            ; 100 DoNothing override every other paired interaction in this file already uses to
            ; strip exactly this kind of AI interference -- apply it now (not from the start, so the
            ; mod's own package gets its normal first shot without us fighting it) to give the forced
            ; Activate a real, uncontested chance to land.
            _Log("[SNBaka] SitOnLap: package hasn't engaged the sitter after 3s (follower package priority?) — holding their AI and forcing the sit via chair Activate")
            _HoldActorAI(akSitter, True)
            chair.Activate(akSitter)
        EndIf
    EndWhile
    If akSitter.GetSitState() == 0
        _Log("[SNBaka] SitOnLap: sitter never engaged the chair after " + sitCap + "s — rolling back")
        If forcedSit
            _HoldActorAI(akSitter, False)
        EndIf
        If chairAlias
            chairAlias.Clear()
        EndIf
        If lapOwnerAlias
            lapOwnerAlias.Clear()
        EndIf
        If sitterAlias
            sitterAlias.Clear()
        EndIf
        If lapScene && lapScene.IsPlaying()
            lapScene.Stop()
        EndIf
        chair.Disable()
        chair.Delete()
        If abPlayerSitter
            _Notify("Couldn't sit - try standing right in front of " + akSeated.GetDisplayName() + " and using it again.")
        EndIf
        Return
    EndIf
    ; Sit confirmed -- release the AI hold now that the furniture state itself is holding them (the
    ; contested moment was the transition INTO the sit, not staying in it). Leaving the DoNothing
    ; override on would also block the mod's own chair script from ever getting a package tick to
    ; notice the player walking away and clean up.
    If forcedSit
        _HoldActorAI(akSitter, False)
    EndIf
    _Log("[SNBaka] SitOnLap: sitter engaged the chair (sitState=" + akSitter.GetSitState() + ") — mod's chair script owns cleanup from here")

    _CueOutcome("baka_intimate", \
        akSitter.GetDisplayName() + " settles onto " + akSeated.GetDisplayName() + "'s lap, making themselves comfortable there.", \
        akSitter, akSeated)
EndFunction

; --- TieUp / Untie ---
; A TIED victim is a downed actor held in the captured pose whose auto-get-up timer is suspended for
; fTiedHours GAME hours (the bridge's tick honors SNBaka.Tied/TiedUntilGT): they cannot get up unless
; helped (HelpUp unties and lifts them) or until the binding lapses, at which point they fall back to
; a NORMAL down with a fresh timer. Built for keeping prisoners around to interrogate.
Function TieUp_Execute(Actor akBinder, Actor akTarget)
    _ActionLaneFire(akBinder, akTarget, "TieUp") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)
    _Log("[SNBakaACT] TieUp ENTER")
    If !bEnabled || !akBinder || !akTarget
        Return
    EndIf
    If akTarget == PlayerRef
        _Log("[SNBaka] TieUp: blocked — never the player (their downed state already has its own rules)")
        Return
    EndIf
    If _IsCreatureActor(akBinder) || _CreatureAnimKey(akBinder) != "" || _IsCreatureActor(akTarget) || _CreatureAnimKey(akTarget) != ""
        _Log("[SNBaka] TieUp: blocked — creature involved")
        Return
    EndIf
    If _IsDownedAny(akBinder) || akBinder.IsDead() || akTarget.IsDead()
        _Log("[SNBaka] TieUp: blocked — binder downed/dead or target dead")
        Return
    EndIf
    If !_IsDownedAny(akTarget)
        _Log("[SNBaka] TieUp: blocked — target is not downed")
        Return
    EndIf
    ; S472: the window's own aggressor may tie its victim (the same carve-out LockBoth gives its follow-ups)
    If IsInSexAnimation(akTarget) || (IsActorLocked(akTarget) && !_IsGroundWindowOwner(akBinder, akTarget))
        _Log("[SNBaka] TieUp: blocked — target mid-interaction/scene")
        Return
    EndIf
    If IsActorLocked(akTarget)
        Debug.Trace("[SNBaka] TieUp: " + akBinder.GetDisplayName() + " ties its own ground-window victim " + akTarget.GetDisplayName() + " -- S472")
    EndIf
    If StorageUtil.GetIntValue(akTarget, "SNBaka.Tied", 0) == 1
        _Log("[SNBaka] TieUp: already tied")
        Return
    EndIf
    ; The binder crouches over them while tying the knots — same proven anim pair HelpUp uses:
    ; IdleTake for the PLAYER (vanilla pick-up idle, has first-person data), Babo_Kneel for NPCs
    ; (custom third-person-only kneel, never sent to the player). SHEATHE FIRST — the animation
    ; graph silently rejects idle events while a weapon is drawn, which is exactly the reported
    ; "no animation played" (a beat right after combat almost always has weapons out).
    akBinder.SheatheWeapon()
    Utility.Wait(0.8)
    If akBinder == PlayerRef
        Game.ForceThirdPerson()   ; idles are invisible in first person — the other "no animation" case
        Debug.SendAnimationEvent(akBinder, "IdleTake")
        Utility.Wait(2.0)
        Debug.SendAnimationEvent(akBinder, "IdleForceDefaultState")   ; IdleTake doesn't reliably self-reset (see HelpUp)
    Else
        Debug.SendAnimationEvent(akBinder, "Babo_Kneel")
        Utility.Wait(2.0)
        Debug.SendAnimationEvent(akBinder, "IdleForceDefaultState")
    EndIf
    ; TIED POSE: Babo's captured pose, full stop. The ZaZ pose pool was REMOVED after a confirmed
    ; T-pose — a mod folder being present doesn't mean its animations were built into the behavior
    ; graphs, and an unbuilt event T-poses the actor. Rule going forward: only base-game events and
    ; the Baka Motion Data Pack (a hard requirement, always built) are ever sent. The pose is stored
    ; as the actor's down pose so every restore path re-asserts it.
    String tiedPose = "Babo_Captured_A1"
    StorageUtil.SetIntValue(akTarget, "SNBaka.Tied", 1)
    StorageUtil.SetFloatValue(akTarget, "SNBaka.TiedUntilGT", Utility.GetCurrentGameTime() + (fTiedHours / 24.0))
    If _DDActive()   ; S349 (spec 8): a DeDService restraint; the downed timer is held while tied, the tie ends by its time
        DeDService.RestrainFor(akTarget, fTiedHours, "baka_tie")
        Debug.Trace("[SNBaka][DOWNED] tie -> DeDService restraint baka_tie, " + fTiedHours + " game h -- S349")
    EndIf
    StorageUtil.SetStringValue(akTarget, "SNBaka.DownPose", tiedPose)
    Debug.SendAnimationEvent(akTarget, tiedPose)
    SkyrimNetApi.RegisterEvent("baka_tied", \
        akBinder.GetDisplayName() + " binds the beaten " + akTarget.GetDisplayName() + " hand and foot — tied on the ground, going nowhere until someone cuts them loose.", \
        akBinder, akTarget)
    _Notify(akTarget.GetDisplayName() + " has been tied up.")
    _Log("[SNBaka] TieUp: " + akTarget.GetDisplayName() + " tied for " + fTiedHours + " game hours")
EndFunction

Function Untie_Execute(Actor akCutter, Actor akTarget)
    _ActionLaneFire(akCutter, akTarget, "Untie") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)
    _Log("[SNBakaACT] Untie ENTER")
    If !bEnabled || !akCutter || !akTarget
        Return
    EndIf
    If StorageUtil.GetIntValue(akTarget, "SNBaka.Tied", 0) != 1
        _Log("[SNBaka] Untie: target is not tied — nothing to cut")
        Return
    EndIf
    If _IsDownedAny(akCutter) || akCutter.IsDead()
        _Log("[SNBaka] Untie: blocked — cutter downed/dead")
        Return
    EndIf
    ; Same crouch beat as TieUp/HelpUp — kneeling over them, cutting the bindings. Sheathe first:
    ; the graph rejects idle events with a weapon drawn (the reported "untie has no animation").
    akCutter.SheatheWeapon()
    Utility.Wait(0.8)
    If akCutter == PlayerRef
        Game.ForceThirdPerson()   ; idles are invisible in first person
        Debug.SendAnimationEvent(akCutter, "IdleTake")
        Utility.Wait(2.0)
        Debug.SendAnimationEvent(akCutter, "IdleForceDefaultState")   ; IdleTake doesn't reliably self-reset (see HelpUp)
    Else
        Debug.SendAnimationEvent(akCutter, "Babo_Kneel")
        Utility.Wait(2.0)
        Debug.SendAnimationEvent(akCutter, "IdleForceDefaultState")
    EndIf
    StorageUtil.SetIntValue(akTarget, "SNBaka.Tied", 0)
    StorageUtil.SetFloatValue(akTarget, "SNBaka.TiedUntilGT", 0.0)
    StorageUtil.SetStringValue(akTarget, "SNBaka.DownPose", "")
    If _DDActive()   ; S349: the restraint ends; a fresh full downed timer (as below)
        DeDService.SetRestrained(akTarget, False, "baka_tie")
        DeDService.ResetDowned(akTarget, "untied")
        Debug.Trace("[SNBaka][DOWNED] untie -> DeDService restraint off, fresh down -- S349")
    EndIf
    ; Untied is NOT freed — they drop back to a NORMAL down: fresh full timer, normal recovery rules.
    Debug.SendAnimationEvent(akTarget, "BleedoutStart")
    SkyrimNetApi.RegisterEvent("baka_untied", \
        akCutter.GetDisplayName() + " cuts " + akTarget.GetDisplayName() + " loose — still beaten and down, but no longer bound.", \
        akCutter, akTarget)
    _Log("[SNBaka] Untie: " + akTarget.GetDisplayName() + " untied (still downed, fresh timer)")
EndFunction

; --- Escalate ---
; Entry for BOTH the LLM action path (DLL action execution) AND the PrismaUI downed-menu's
; choice 0 (line ~6649 dispatch) -- both land here and both are covered by the retry window.
; AcheronNG's native Hunter's Pride menu calls _DoEscalation directly and is NOT covered.
; akTarget must be on the ground (SNBaka.OnGround = 1) or externally downed (Acheron).
; akInitiator must be free (not locked). Sets _bEscalateRequested so
; _DefeatGroundWindow proceeds to _DoEscalation.
; v2.0.10 lock-race fix (docs/LOCKRACE_FIX_DESIGN.md, variant (c)): the initiator-locked
; block no longer silently drops the call -- it enters _EscalateRetryWindow (bounded
; settle, one fresh full-gate revalidation, slipped cue on expiry/permanent failure).
Function Escalate_Execute(Actor akInitiator, Actor akTarget)
    _ActionLaneFire(akInitiator, akTarget, "Escalate") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)
    _Log("[SNBakaACT] Escalate ENTER")
    ; REV-146a Task 2: child boundary - escalation entry point.
    If _ChildBoundaryRefused(akInitiator, akTarget, "Escalate")
        Return
    EndIf
    _Log("[SNBaka] Escalate_Execute: initiator=" + akInitiator.GetDisplayName() + " target=" + akTarget.GetDisplayName() + " OnGround=" + StorageUtil.GetIntValue(akTarget, "SNBaka.OnGround", 0) + " InitLocked=" + StorageUtil.GetIntValue(akInitiator, "SNBaka.Locked", 0) + " bNPCCanEscalate=" + bNPCCanEscalate)
    String blockReason = _EscalateValidate(akInitiator, akTarget)
    If blockReason == "initiator locked"
        If _bEscalateRetryActive
            ; Supersede (single-entry policy): an earlier dropped call already owns the retry
            ; window. Record WHO was superseded and WHY the window was still live, so a wild
            ; supersede tells its story in the log without a new investigation.
            _Log("[SNBaka] EscalateRetry: superseded — initiator=" + akInitiator.GetDisplayName() + " target=" + akTarget.GetDisplayName() + " — dropped again while an earlier dropped call's window was still active (single-entry policy; this call is not queued)")
            Return
        EndIf
        _Log("[SNBaka] Escalate_Execute: blocked — initiator locked (entering retry window)")
        _EscalateRetryWindow(akInitiator, akTarget)
        Return
    ElseIf blockReason != ""
        Return
    EndIf
    _EscalateAccept(akInitiator, akTarget)
EndFunction

; The full Escalate gate chain, extracted so the retry window revalidates with the EXACT
; same code (absolute revalidation -- zero stale-state assumptions; the same standard as
; the T3 floor's self-guard discipline). Returns "" when every gate passes, otherwise the
; block reason. Trace strings are identical to the pre-refactor blocks so standing
; forensic greps keep working. The initiator-locked case returns WITHOUT tracing here --
; its handling IS the retry logic, and the caller (dispatcher / retry fire path) narrates.
String Function _EscalateValidate(Actor akInitiator, Actor akTarget)
    If !akTarget || !akInitiator
        _Log("[SNBaka] Escalate_Execute: blocked — None actor")
        Return "none actor"
    EndIf
    If _IsCreatureActor(akInitiator) || _IsCreatureActor(akTarget)
        _Log("[SNBaka] Escalate_Execute: blocked — creature actor (use CreatureEscalate instead)")
        Return "creature actor"
    EndIf
    ; REV-144 4.2: central player-target admission rides the shared Escalate gate chain so
    ; the retry window revalidates it identically (absolute revalidation discipline).
    If !_PlayerTargetAdmitted(akInitiator, akTarget, "EscalateValidate")
        Return "player-target policy off"
    EndIf
    ; Content-preference filter, not a technical constraint -- same precedent as bNPCCanEscalate below,
    ; only gates a non-player initiator. The player targeting whoever they want is their own choice.
    ; S451: not on a down DeD Defeat governs - its who with whom has decided (user: Baka's policy for pure Baka only)
    If akInitiator != PlayerRef && !_DeDDefeatDown(akTarget) && !_TargetSexAllowed(akTarget)
        _Log("[SNBaka] Escalate_Execute: blocked — target sex not allowed by MCM (iTargetSex=" + iTargetSex + ")")
        Return "target sex not allowed"
    EndIf
    Bool ours = StorageUtil.GetIntValue(akTarget, "SNBaka.OnGround", 0) == 1
    Bool external = !ours && _IsDownedAny(akTarget)
    If !ours && !external
        _Log("[SNBaka] Escalate_Execute: blocked — target not downed")
        Return "target not downed"
    EndIf
    If StorageUtil.GetIntValue(akInitiator, "SNBaka.Locked", 0) == 1
        Return "initiator locked"
    EndIf
    If _IsDownedAny(akInitiator)
        _Log("[SNBaka] Escalate_Execute: blocked — initiator is downed")
        Return "initiator downed"
    EndIf
    If akInitiator != PlayerRef && !bNPCCanEscalate
        _Log("[SNBaka] Escalate_Execute: blocked — NPC escalation disabled (bNPCCanEscalate=False)")
        Return "npc escalation disabled"
    EndIf
    Return ""
EndFunction

; Post-gate body, extracted so the original call and the retry's fire path run the
; IDENTICAL accept sequence (tears, the baka_escalate event, ours/external dispatch).
; ours is recomputed here -- by design: the accept path re-reads the ground state fresh
; rather than trusting anything the validation pass saw.
Function _EscalateAccept(Actor akInitiator, Actor akTarget)
    Bool ours = StorageUtil.GetIntValue(akTarget, "SNBaka.OnGround", 0) == 1
    _StartTears(akTarget)
    SkyrimNetApi.RegisterEvent("baka_escalate", \
        akInitiator.GetDisplayName() + " moves in on the helpless " + akTarget.GetDisplayName() + ".", \
        akInitiator, akTarget)
    If ours
        _Log("[SNBaka] Escalate_Execute: accepted — signalling the ground window")
        _bEscalateRequested = True       ; our ground window picks this up
    Else
        _Log("[SNBaka] Escalate_Execute: accepted — external down, escalating directly")
        _DoEscalation(akInitiator, akTarget)   ; no window of ours -> run it now
    EndIf
EndFunction

; The settle window itself (inline, house style -- cf. the bleedout settle wait in
; _DispatchDownedAction, added for the same disease class). Utility.Wait yields this
; stack, so _CleanupPair (the lock clearer, running on the QTE-resolution stack)
; proceeds fine while we wait -- no self-deadlock. On lock clear: ONE fresh full-gate
; validation via _EscalateValidate; pass -> _EscalateAccept (no recursion, no second
; window); relock-at-fire / permanent block / initiator death / cap expiry ->
; _EscalateSlippedCue. Single-shot: the wait never restarts once the lock has been
; seen clear (a re-acquired lock at fire time counts as expiry, per the design doc).
Function _EscalateRetryWindow(Actor akInitiator, Actor akTarget)
    _bEscalateRetryActive = True
    Float startRT = Utility.GetCurrentRealTime()
    _Log("[SNBaka] EscalateRetry: queued — initiator=" + akInitiator.GetDisplayName() + " target=" + akTarget.GetDisplayName() + " window=" + fEscalateRetryWindowSec + "s")
    String verdict = ""
    Bool lockSeenClear = False
    Bool done = False
    While !done && (Utility.GetCurrentRealTime() - startRT) < fEscalateRetryWindowSec
        If !akInitiator || akInitiator.IsDead()
            verdict = "initiator dead"
            done = True
        ElseIf !lockSeenClear
            If StorageUtil.GetIntValue(akInitiator, "SNBaka.Locked", 0) == 0
                lockSeenClear = True
            Else
                Utility.Wait(fEscalateRetryPollSec)
            EndIf
        Else
            ; Lock has cleared -- validate ONCE, fresh, every gate.
            String reblock = _EscalateValidate(akInitiator, akTarget)
            If reblock == ""
                verdict = "accepted"
            ElseIf reblock == "initiator locked"
                verdict = "relocked during fire"    ; single-shot: the wait never restarts
            Else
                verdict = "blocked at fire: " + reblock
            EndIf
            done = True
        EndIf
    EndWhile
    _bEscalateRetryActive = False
    Float waited = Utility.GetCurrentRealTime() - startRT
    If verdict == "accepted"
        _Log("[SNBaka] EscalateRetry: fired -> accepted after " + waited + "s")
        _EscalateAccept(akInitiator, akTarget)
    ElseIf verdict == ""
        _Log("[SNBaka] EscalateRetry: expired — still locked after " + waited + "s (window cap)")
        _EscalateSlippedCue(akInitiator, akTarget, "expired")
    Else
        _Log("[SNBaka] EscalateRetry: " + verdict + " (" + waited + "s)")
        _EscalateSlippedCue(akInitiator, akTarget, verdict)
    EndIf
EndFunction

; The surface-the-failure half of variant (c). Rides the EXISTING event channel the
; model demonstrably reads and obeys (the same SkyrimNetApi.RegisterEvent path as
; baka_escalate / baka_opportunity / acheron_downed) -- no new notification plumbing.
; ROLEPLAY-FRAMED, interruption not error: the model gets a beat to play (frustration,
; a redirected threat), never an instruction. Wording is the user-approved draft text
; (batch-1 conventions). NOTE: the paired trigger YAML (baka_escalate_slipped.yaml)
; MUST stay probability: 1.0 -- a probabilistic gate on the failure cue would
; reintroduce the silent drop in the notification path (the bug being fixed, wearing
; a different hat). The retry-window-expiry condition is the cue's only gate.
Function _EscalateSlippedCue(Actor akInitiator, Actor akTarget, String why)
    If !akInitiator || !akTarget
        Return
    EndIf
    _Log("[SNBaka] EscalateRetry: slipped cue — initiator=" + akInitiator.GetDisplayName() + " target=" + akTarget.GetDisplayName() + " why=" + why)
    SkyrimNetApi.RegisterEvent("baka_escalate_slipped", \
        akInitiator.GetDisplayName() + " moves in — and the moment slips away. A heartbeat too slow, and the opening is gone; whatever " + akInitiator.GetDisplayName() + " meant to do has not happened.", \
        akInitiator, akTarget)
EndFunction

; --- In-combat "Grapple" menu dispatch ---
; Called by the DLL (MenuMode::MidCombat) when the player picks an option from the small curated
; menu shown by pressing the power on a target who's hostile and actively fighting them. Local id
; space, no relation to the normal interact menu's ids (this dispatcher never sees those). abFromHit=
; True on every branch relaxes IsEligible's attacker-in-combat gate for exactly this call (each
; *_Execute function stamps _bMidCombatGrappleActive when it sees this combination of flag + player
; initiator -- see Struggle_Execute's own comment, the pattern every one of these mirrors).
; Struggle was dropped after live feedback: too slow (5-stage PlayPairedSequence) and visually wrong
; for "defeat an aggressor to the ground" -- replaced by Subdue, which reuses the exact
; crouching-straddler/pinned-down pose _DoEscalation already uses for taking a victim to the ground,
; just made resistable.
; choice: 0 = Subdue, 1 = Choke Behind
Function _DispatchMidCombatAction(Int choice, Actor akCaster, Actor akTarget)
    _Log("[SNBaka] _DispatchMidCombatAction: choice=" + choice + " caster=" + akCaster + " target=" + akTarget)
    If !akCaster || !akTarget
        Return
    EndIf
    If choice == 0
        Subdue_Execute(akCaster, akTarget, True)
    ElseIf choice == 1
        ChokeHug_Execute(akCaster, akTarget, True)
    EndIf
EndFunction

; --- REV-72 SlaveTats set-picker dispatch ---
; Called by the DLL (SlaveTats menu mode) when the player picks a degradation set in the
; SNSlaveTats_Menu PrismaUI view. asSlot = "spank"/"defeat"/"escalation"; empty section/name
; clears the slot. Thin dispatcher only — all state lives in SNBaka_SlaveTatsModule.
Function _ST_MenuChoice(String asSlot, String asSection, String asName)
    _Log("[SNBaka] _ST_MenuChoice: slot=" + asSlot + " section=" + asSection + " name=" + asName)
    ; REV-74 Task 3 — the picker's name subfields ride here untouched (name|loc|color); the
    ; module owns the parsing. Slot "picker" routes the pick to the actor-bound picker flow
    ; (downed-menu Apply Tattoo), not the MCM set-slot flow.
    ; S457: the pick belongs to the SlaveTats module's host; the Baka DLL still delivers it here until the menu moves to
    ; DeDService (L4).
    Int hST = ModEvent.Create("DeD_ST_MenuChoice")
    If hST
        ModEvent.PushString(hST, asSlot)
        ModEvent.PushString(hST, asSection)
        ModEvent.PushString(hST, asName)
        ModEvent.Send(hST)
    EndIf
EndFunction

; --- REV-72 SlaveTats LLM actions (external YAML: apply_tattoo / remove_tattoos) ---
; Thin executors — the module owns all state/gating. RemoveTattoos strips everything
; the MODULE applied (never Baka's own "SkyrimNet Spank" heat marks). REV-74: bookkeeping
; and the sdb_tattoo_applied/removed event fires now live INSIDE the module
; (single-entry rule — these thin calls no longer duplicate the bookkeeping here).
;
; REV-164 (Issue #3, user ruling + why-trace verdict): the LLM apply lane gains the
; DOWNED-GATE (target must be downed; the standing-NPC lane is CommandTattoo per
; REV-156 4.5), and is DECOUPLED from the MCM spank-set requirement. WHY-TRACE: the
; retired Force Tattoo tile's executor (SNBaka_SlaveTatsModule.ForcedTattoo) refuses
; [noset] when neither Defeat nor Spank set is configured (module L716-718), and this
; executor's own SpankSet read was the same configured-set coupling as a SILENT no-op —
; the invisible refuser behind the tile failures (and behind any LLM apply attempt
; with no set configured). Per the 156 spec the lane selects from the TARGET's
; available set; the spank-set requirement scopes to the spank-HOOK path only.
;
; [REV-178e] user ruling (SUPERSEDES the REV-164 configured-spank-set preference):
; the spank set is EVENT MAKEUP — the spank-hook lane's escalating redness — and an
; agent-initiated "brand them with a tattoo" resolving to a slightly-red bum is a
; narration/visual mismatch. The configured-set preference is removed outright:
; pick order is now module curated pick from the target's available packs with
; EVENT SECTIONS EXCLUDED (Baka's hardcoded "SkyrimNet Spank" + the three MCM
; degradation-set slots, CuratedLLMPick) -> reason-coded refuse [nopacks]/
; [noeligible] when nothing non-event exists.
; S457: ApplyTattoo_Execute moved to the SlaveTats module's host (DeD_SlaveTatsHost).

; S457: RemoveTattoos_Execute moved to the SlaveTats module's host (DeD_SlaveTatsHost).

; --- [REV-156 4.5] DIALOGUE-INITIATED APPLICATION (planner: "apply a
; tattoo to an NPC who you have a dominant relationship with... they
; would need to feel intimidated and/or submissive toward you") ---
; STANDING-NPC lane (NOT the downed tile — _ForcedTattoo owns downed).
; Gates, reason-coded (receipt standard 4.8): [null] / [child-boundary]
; / [downed] / [dialogue-gate-refused] — the 3.4 implementable observable:
; relationship rank toward the initiator >= 1 ("submissive toward you")
; OR Confidence AV <= 1 ("intimidated"; 0=cowardly, 1=cautious) — both
; vanilla-cheap natives (rank precedent L~2996 rank==4; AV precedent
; L~2916 Aggression read). Body-compat rides the module's ApplyTattoo
; choke point ([male-not-curated], the REV-150.1 class) — the 3.4-class
; guard. The LLM picks section/name/color from the target's available
; set (the pack cache); invalid picks fall back in-cache
; (ValidatePickCurated since REV-178e rider 2: event-makeup sections
; excluded + body-compat pre-screened at the pick). Player-initiated via
; dialogue = the player
; commands it — NOT gated by the player-target policy (the Execute
; pattern). Cue: sdb_tattoo_applied fires from the module on EVERY
; application path (the REV-82 design). Mode = "dialogue".
; S457: CommandTattoo_Execute moved to the SlaveTats module's host (DeD_SlaveTatsHost).

; --- [REV-156 4.6] NPC-ON-PLAYER APPLICATION (the planner ownership/
; humiliation row: "if the NPC feels like humiliating or marking
; ownership of the player") ---
; Target = the PLAYER, always. The central player-target policy IS the
; gate (blanket MCM, DEFAULT OFF — site "MarkPlayer"; the consumer list
; extended per the 3.5 pre-check). Child boundary N/A on the player
; target (kept belt-and-braces on the initiator). Body-compat rides the
; ApplyTattoo choke point (the 3.4-class guard). The LLM picks
; location/color/name filtered by ITS arousal/mood/character — the
; selection guidance rides the action yaml description (register entry
; 35 DRAFT); the executor validates the pick in-cache. Cue:
; sdb_tattoo_applied fires ON THE PLAYER from the module (witness
; reactions already key on the wearer's state). Mode = "ownership".
; S457: MarkPlayer_Execute moved to the SlaveTats module's host (DeD_SlaveTatsHost).

; --- [REV-178e rider 4 / S250] THE TATTOO SELECTION ASK ---------------------
; One SendCustomPromptToLLM round-trip (the snbaka_escalation_gate precedent,
; ~L12900; the muse two-stage precedent ~L2728): the director LLM sees the
; scene (Situation + recent events) + the target's REAL curated roster
; (CuratedPackText: names-only compact, rider-2 curation rides in) and picks
; the design. The answer is STILL LLM output: ValidatePickCurated re-checks
; it in-cache (the belt stays), the moment is re-checked in the callback
; (dead/downed-change/lock - the gate precedent), and every fail path
; degrades per-lane instead of refusing (rulings 1/3/4). Color is NEVER the
; LLM's: applies on these lanes are the BLACK constant 0x000000 (ruling 3).
; One pending slot, 30s expiry, duplicates degrade immediately.
; ----------------------------------------------------------------------------

; Per-lane degrade (ruling 1: llm_action FAILS OPEN RANDOM via CuratedLLMPick;
; dialogue/ownership keep the rider-2 named-hint shape via ValidatePickCurated;
; [nopacks]/[noeligible] still refuses - nothing installed IS nothing).
; S457: _TattooAskDegrade moved to the SlaveTats module's host (DeD_SlaveTatsHost).

; Dispatch. Returns True when the ask is in flight (caller Returns; the
; callback owns the lane); False when it could not be sent (caller degrades
; inline). Duplicates (pending slot live) degrade the NEW lane immediately -
; no queueing (the gate precedent).
; S457: _TattooSelectAsk moved to the SlaveTats module's host (DeD_SlaveTatsHost).

; Trim ASCII spaces from both ends (the answer-parse helper).
String Function _TrimSP(String asS)
    Int a = 0
    Int b = StringUtil.GetLength(asS) - 1
    While a <= b && StringUtil.GetNthChar(asS, a) == " "
        a += 1
    EndWhile
    While b >= a && StringUtil.GetNthChar(asS, b) == " "
        b -= 1
    EndWhile
    If b < a
        Return ""
    EndIf
    Return StringUtil.Substring(asS, a, b - a + 1)
EndFunction

; The callback (the escalation-gate OnEscalationGateResponse shape). Parses
; "SECTION | NAME" / "NONE", re-validates via ValidatePickCurated (the belt
; stays), moment-rechecks, applies BLACK (ruling 3). Every fail path
; degrades per-lane; a junk-bearing name simply misses the cache and takes
; ValidatePickCurated's in-section wearable degrade (never a silent no-op).
; S448: the decision model's answer to "Ask to tattoo" (SNBaka_SlaveTatsModule._AskToTattoo).
; S457: OnTattooAskDecision moved to the SlaveTats module's host (DeD_SlaveTatsHost).

; S457: OnTattooSelectResponse moved to the SlaveTats module's host (DeD_SlaveTatsHost).

; --- Downed-victim menu dispatch ---
; [REV-144 Strip] ============================================================
; The Strip action (baka-module.md REV-134e spec; rulings (i)(a) own-inventory,
; (ii)(b) stays-off + "All to Dress" restore tile, (iii) SexLab-primary undress,
; all ruled REV-136). Gear is NEVER removed from the actor: SexLab StripActor
; keeps it in the victim's own inventory (tracked re-equip context); the vanilla
; fallback unequips per worn slot (inventory stays theirs either way). OUR OWN
; queue (StorageUtil FormList "SNBaka.StripQueue" keyed on the victim) is the
; ONLY thing the restore tile touches -- it never equips anything we did not
; take off ourselves, so SeverActions' outfit lock / re-dress can't be fought:
; when SeverActions holds a lock on the victim (SeverOutfit_LockActive) our
; restore STAYS OUT entirely and says why (reason-coded). SeverActions itself
; treats a full lock-strip as a bulk event and yields (SA SeverActions_Outfit.psc
; L1462-1479 "Bulk strip detected... Yielding"), so the strip side coexists too.
; Player-clicked, UNGATED (player-initiated, the Execute pattern); the downed
; gate in _DispatchDownedAction is the only day-one gate.
; ============================================================================

; --- [REV-150 4.3] Forced-tattoo action (slavetats.md REV-134e 6.3) ---------
; Downed-menu tile (choice 12, beside Strip 10 / Allow to Dress 11) + the
; gated AI-aggressor daemon lane. The cue is CUE-ONLY (the REV-134d anatomy:
; RegisterEvent desc only, NO response.content YAML) with register entry
; 28's USER-APPROVED wording of record, actor names interpolated at fire
; time (the D8/137 lesson). Body-compatibility gate = REV-150.1 FLIP of the
; 3.4 verdict: male-class victims no longer refuse-all; they ride the
; module's curation screen (pack sections carry NO body/race metadata -
; probed read-only, anal.json + Femboy.json field sets cited - so the
; whitelist is wording-based: Gay - */Femboy sections auto-whitelist,
; everything else passes the female-anatomy keyword denylist).
; Composes with Strip: post-strip skin is the exposed canvas.

Function _ForcedTattoo_Execute(Actor akCaster, Actor akVictim, Bool abVisible = False)
    _ActionLaneFire(akCaster, akVictim, "ForcedTattoo") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)
    _Log("[SNBaka] ForcedTattoo: caster=" + akCaster + " victim=" + akVictim)
    If !akCaster || !akVictim
        _Log("[SNBaka] ForcedTattoo REFUSE [null]: null actor leg")
        Return
    EndIf
    ; Child boundary (the REV-146a Task 2 class - gates every module action).
    If _ChildBoundaryRefused(akCaster, akVictim, "ForcedTattoo")
        Return
    EndIf
    ; Body-compatibility gate — REV-150.1 FLIP: the [malebody] refuse-all
    ; (REV-150 3.4 verdict) is RETIRED. Male-class victims now ride the
    ; module's curation screen (Gay - */Femboy auto-whitelist + the
    ; female-anatomy keyword denylist on section+name), applied at the
    ; ApplyTattoo choke point for EVERY module avenue. The service layer
    ; falls a non-curated configured set back to a curated pick, and
    ; refuses [male-none-curated] when nothing curated is installed.
    If !HasFemaleBody(akVictim)
        _Log("[SNBaka] ForcedTattoo: male-class victim " + akVictim.GetDisplayName() + " - proceeding via the REV-150.1 curated whitelist (module gates/refuses at apply)")
    EndIf
    ; Downed re-check: the daemon lane arrives here WITHOUT the dispatch's
    ; downed gate, so the executor enforces its own (the Execute recheck
    ; precedent); the player tile already passed the dispatch's gate.
    If !_IsDownedAny(akVictim)
        _Log("[SNBaka] ForcedTattoo REFUSE [notdowned]: " + akVictim.GetDisplayName() + " is not downed (executor recheck)")
        Return
    EndIf
    ; S457: the SlaveTats module's host applies it and fires the entry-28 cue (DeD_SlaveTatsHost.ForcedTattoo)
    String sVis = ""
    If abVisible
        sVis = "visible"
    EndIf
    _STRequest("forced_tattoo", akCaster, akVictim, sVis)
EndFunction

; [REV-150 4.3] The Execute-gate 3-level MCM consent class as the ruling
; template for AI-AGGRESSOR forced-inking (SNBaka.ForcedTattooGateLevel,
; player-keyed, default 0):
;   0 = Unlimited - every daemon fire proceeds.
;   1 = Companions-only (the "Companions ask" class): non-companion fires
;       refused; companion fires PROCEED without the popup (the ask-tier
;       needs a DLL confirm-mode - the JS/CSS-only stop condition; interim
;       lenient reading FLAGGED here + at the gate report).
;   2 = Always-refuse (the "Always ask" class): ALL daemon fires refused.
; The player's own downed-menu tile NEVER passes through this gate.
; Refusals are §5 trace sentinels only - refusal NARRATION would be new
; section-7 text (STOP condition: new cue wording = register draft).
Bool Function _ForcedTattooGateCheck(Actor akInitiator, Actor akTarget)
    Int level = StorageUtil.GetIntValue(PlayerRef, "SNBaka.ForcedTattooGateLevel", 0)
    If level <= 0
        Return True
    EndIf
    If level >= 2
        _Log("[SNBaka] ForcedTattoo gate REFUSE [alwayson]: level 2 - AI forced-inking refused (" + akInitiator.GetDisplayName() + " -> " + akTarget.GetDisplayName() + ")")
        Return False
    EndIf
    If !_ExecuteIsCompanion(akInitiator)
        _Log("[SNBaka] ForcedTattoo gate REFUSE [noncompanion]: level 1 - non-companion AI fire refused (" + akInitiator.GetDisplayName() + " -> " + akTarget.GetDisplayName() + ")")
        Return False
    EndIf
    _Log("[SNBaka] ForcedTattoo gate: level 1 companion fire PROCEEDS without popup (ask-tier = DLL surface, surfaced gap - REV-150)")
    Return True
EndFunction

Function _Strip_Execute(Actor akCaster, Actor akVictim)
    _ActionLaneFire(akCaster, akVictim, "Strip") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)
    _Log("[SNBaka] Strip: caster=" + akCaster + " victim=" + akVictim)
    If !akCaster || !akVictim
        _Log("[SNBaka] Strip REFUSE [null]: null actor leg")
        Return
    EndIf
    ; REV-146a Task 2: child boundary (engine-true IsChild) - no module action.
    If _ChildBoundaryRefused(akCaster, akVictim, "Strip")
        Return
    EndIf
    ; S498: "already stripped" only while the clothes are really held (the player) or still off (NPCs); a list left
    ; behind by someone who dressed again is cleared, so the strip can run again.
    If akVictim == PlayerRef && StorageUtil.FormListCount(PlayerRef, "SNBaka.ClothesHeld") > 0
        Actor holder = StorageUtil.GetFormValue(PlayerRef, "SNBaka.ClothesHolder") as Actor
        String holderName = "someone"
        If holder
            holderName = holder.GetDisplayName()
        EndIf
        _Log("[SNBaka] Strip REFUSE [already]: the player's clothes are already held by " + holderName + " -- S498")
        _Notify(akVictim.GetDisplayName() + " is already stripped - use Allow to Dress first.")
        Return
    EndIf
    If StorageUtil.FormListCount(akVictim, "SNBaka.StripQueue") > 0
        If akVictim != PlayerRef && _StripQueueStillOff(akVictim)
            _Log("[SNBaka] Strip REFUSE [already]: " + akVictim.GetDisplayName() + " already stripped by us - Allow to Dress first")
            _Notify(akVictim.GetDisplayName() + " is already stripped - use Allow to Dress first.")
            Return
        EndIf
        StorageUtil.FormListClear(akVictim, "SNBaka.StripQueue")
        StorageUtil.UnsetFloatValue(akVictim, "SNBaka.StripRT")
        _Log("[SNBaka] Strip: a stale strip list on " + akVictim.GetDisplayName() + " cleared (dressed again) - stripping anew -- S498")
    EndIf
    Int nTaken = 0
    If SkyrimNet_BakaSL.Installed()
        ; (iii) PRIMARY: SexLab StripActor -- tracked re-equip context, worn-slot
        ; aware, animate. Gear lands in the victim's OWN inventory (ruling (i)(a)).
        Form[] akStripped = SkyrimNet_BakaSL.StripActor(akVictim, True)
        Int i = 0
        While akStripped && i < akStripped.Length
            If akStripped[i]
                StorageUtil.FormListAdd(akVictim, "SNBaka.StripQueue", akStripped[i], False)
                nTaken += 1
            EndIf
            i += 1
        EndWhile
        _Log("[SNBaka] Strip: SexLab StripActor took " + nTaken + " item(s)")
    Else
        ; (iii) FALLBACK (presence-gated, honest degradation): vanilla per-slot
        ; unequip over the 32 armor slots (30-61). NO SexLab re-equip context --
        ; restore is our own FormList queue only. Weapons untouched (no SexLab).
        Int k = 0
        While k < 32
            Int iMask = Math.LeftShift(1, k)
            Form akWorn = akVictim.GetWornForm(iMask)
            If akWorn
                StorageUtil.FormListAdd(akVictim, "SNBaka.StripQueue", akWorn, False)
                akVictim.UnequipItem(akWorn)
                nTaken += 1
            EndIf
            k += 1
        EndWhile
        _Log("[SNBaka] Strip: vanilla fallback unequip took " + nTaken + " item(s) (no SexLab restore context)")
    EndIf
    If nTaken == 0
        _Log("[SNBaka] Strip REFUSE [bare]: " + akVictim.GetDisplayName() + " has nothing strippable")
        _Notify(akVictim.GetDisplayName() + " has nothing left to strip.")
        Return
    EndIf
    ; (ii)(b): restore stays OFF here -- nothing re-equips until the All to Dress
    ; tile (id 11) is clicked. Cue-only event per the REV-134d applied pattern
    ; (RegisterEvent desc only, NO response.content yaml); entry-27 wording of
    ; record, actor names interpolated at fire time (D8/137 lesson).
    String sDesc = akCaster.GetDisplayName() + " strips the downed " + akVictim.GetDisplayName() + " of their clothes and armor, leaving them exposed and helpless on the ground."
    SkyrimNetApi.RegisterEvent("sdb_stripped", sDesc, akCaster, akVictim)
    _Log("[SNBaka] Strip: APPLIED " + nTaken + " item(s) -> sdb_stripped cue fired")
    If akVictim == PlayerRef
        ClothesTake(akCaster, _ClothesMinSetting(), _ClothesMaxSetting(), False)   ; S498: the stripper keeps them; the watch times the hold
    Else
        StorageUtil.SetFloatValue(akVictim, "SNBaka.StripRT", Utility.GetCurrentRealTime())   ; S498: the longest-hold release
        StorageUtil.SetFormValue(akVictim, "SNBaka.StripBy", akCaster)   ; S498b: the player's strips wait for the player
        If akCaster == PlayerRef && !_StripTimed(akVictim)
            Debug.Trace("[SNBaka] strip: " + akVictim.GetDisplayName() + " stays stripped until you give the clothes back (Allow to Dress) -- S498b")
        EndIf
    EndIf
    ; REV-146a Task 9.3: the RE-EQUIP BLOCK WINDOW (the 9.1 verdict: the re-equip
    ; is engine-side AI outfit re-evaluation, traceless in Papyrus/native logs).
    ; Keyed to OUR tracked queue: every 0.5s (the OnUpdate multiplexer; REV-162
    ; ruling 4.1-b) the watch
    ; re-unequips any queued item the engine put back on, sentinel'd, until the
    ; queue is cleared by Allow to Dress (id 11) or the victim's down-window
    ; ends. SeverActions' lock semantics are respected READ-ONLY (a locked
    ; victim is skipped entirely - their system owns re-dress).
    _bStripHoldActive = True
    _ArmRealtimeTimer()
    _Log("[SNBaka] strip-hold armed: " + akVictim.GetDisplayName() + " (re-equip block window, queue=" + nTaken + "; 0.5s watch since REV-162 4.1-b) -- REV-146a")
EndFunction

; REV-146a Task 9 - THE STRIP RE-EQUIP BLOCK WATCH (multiplexer leg, 0.5s cadence since REV-162 4.1-b).
; 9.1 VERDICT (dogfood Papyrus.0.log 10-23 13:22:51-55, Vorstag): our Strip
; fired at 13:22:51-52 (SexLab StripActorImpl took 3 items); NO Papyrus or DLL
; line re-equipped the items (Papyrus.0.log lines 6364-6534 hold zero equip
; traces; SeverActionsNative.log empty for the window) - the re-equip is
; ENGINE-SIDE AI outfit re-evaluation, the same force the ecosystem defends
; against (9.2 study): SexLab keeps actors stripped by holding the stripped
; set inside the scene thread's lifecycle (sslActorLibrary.psc L125-128 +
; UnstripActor L144-156; restore happens when the THREAD ends, never before);
; SeverActions yields to bulk strips under its lock (SA SeverActions_Outfit.psc
; L1462-1479) and owns re-dress while SeverOutfit_LockActive=1; Devious
; Devices slot-locks keep devices on by re-locking slots on every removal
; attempt. OUR mechanism (the queue-keyed block window): while our tracked
; SNBaka.StripQueue on a victim is non-empty, any engine re-equip of a QUEUED
; item is reverted (unequipped again) with a receipt sentinel - the same
; keep-stripped guarantee, held by OUR queue instead of a scene thread.
; SeverActions victims are SKIPPED entirely (their lock, their rules - the
; 6.0 pre-check, read-only). The watch disarms itself when no queues remain.
Bool _bStripHoldActive = False   ; REV-146a Task 9: at least one tracked strip queue exists
Function _StripHoldWatch()
    Actor[] akHeld = PO3_SKSEFunctions.GetActorsByProcessingLevel(0)
    Int i = 0
    Int nHeld = 0
    While i < akHeld.Length
        Actor akV = akHeld[i]
        If akV && akV != PlayerRef && StorageUtil.FormListCount(akV, "SNBaka.StripQueue") > 0
            If StorageUtil.GetIntValue(akV, "SeverOutfit_LockActive", 0) == 1
                ; their lock, their rules - never fight a SeverActions lock
            Else
                Float nowS = Utility.GetCurrentRealTime()
                Float atS = StorageUtil.GetFloatValue(akV, "SNBaka.StripRT", -1.0)
                If atS < 0.0 || atS > nowS
                    StorageUtil.SetFloatValue(akV, "SNBaka.StripRT", nowS)   ; S498: no stamp yet, or one from an earlier session
                    atS = nowS
                EndIf
                If _StripTimed(akV) && nowS - atS >= _ClothesMaxSetting()
                    _StripRestoreQueue(akV, "the longest hold passed")   ; S498 (S498b: setting; never the player's strips by default)
                Else
                    Form[] akQ = StorageUtil.FormListToArray(akV, "SNBaka.StripQueue")
                    Int q = 0
                    While q < akQ.Length
                        If akQ[q] && akV.IsEquipped(akQ[q])
                            akV.UnequipItem(akQ[q])
                            _Log("[SNBaka] strip-hold re-unequip: " + akV.GetDisplayName() + " re-equipped " + akQ[q].GetName() + " (engine re-equip reverted, queue held) -- REV-146a")
                        EndIf
                        q += 1
                    EndWhile
                    nHeld += 1
                EndIf
            EndIf
        EndIf
        i += 1
    EndWhile
    If _ClothesHoldTick()   ; S498: the player's clothes hold keeps the watch running
        nHeld += 1
    EndIf
    If nHeld == 0 && _bStripHoldActive
        _bStripHoldActive = False
        _Log("[SNBaka] strip-hold disarmed: no tracked strip queues remain -- REV-146a")
    EndIf
EndFunction

; Called by the DLL (SNBaka_MenuChoice "downed" mode) when the player picks an option from
; the menu shown by pressing the power on a downed victim. Runs on its own stack; the actual
; work for Investigate/Inspect/Stand Back is handed to the running _DefeatGroundWindow loop
; via flags so the victim stays owned by one place. choice:
;   0 = Escalate (straight to the choke/sex escalation, as before)
;   1 = Investigate    2 = Inspect (play the anim through, no QTE, then re-down + reset timer)
;   3 = Stand Back     (exit the window: stagger -> stand up -> regain control)
;  <0 = cancel (victim stays downed; window keeps running)
; S436 (docs/specs/ded-dom-handoff-spec.md v0.2, A): why a downed person can't be handed to Diary of Mine ("" = they can).
; DOM is looked up by file and form id only - no DOM type here. DeDDowned.dll checks again before it lets go.
String Function _DOMRefusal(Actor akVictim)
    If !akVictim || akVictim == PlayerRef || akVictim.IsDead()
        Return "dead or the player"
    EndIf
    If akVictim.IsPlayerTeammate() || akVictim.IsEssential() || akVictim.GetActorBase().IsProtected()
        Return "a follower, essential or protected"
    EndIf
    If akVictim.IsChild() || !akVictim.HasKeyword(Game.GetForm(0x00013794) as Keyword)
        Return "a child or not a person"
    EndIf
    Int[] ids = new Int[4]
    ids[0] = 0x1598FF   ; DOMBeingCaptured
    ids[1] = 0x58FC50   ; DOMActorFaction
    ids[2] = 0x56C505   ; DOMPlayerSlaveFaction
    ids[3] = 0x8FBDBA   ; DOMActorExcludedFaction
    Int i = 0
    While i < 4
        Faction f = Game.GetFormFromFile(ids[i], "DiaryOfMine.esm") as Faction
        If f && akVictim.IsInFaction(f)
            Return "already DOM's or excluded in DOM"
        EndIf
        i += 1
    EndWhile
    Return ""
EndFunction

Function _DispatchDownedAction(Int choice, Actor akCaster, Actor akVictim)
    _Log("[SNBaka] _DispatchDownedAction: choice=" + choice + " caster=" + akCaster + " victim=" + akVictim)
    If !akCaster || !akVictim
        Return
    EndIf
    ; REV-146a Task 2: child boundary gates EVERY downed-menu dispatch (all
    ; tiles: Down-tab, Strip/restore, and the +100 paired tabs).
    If _ChildBoundaryRefused(akCaster, akVictim, "DownedDispatch")
        Return
    EndIf
    ; REV-146a 4.2: Prisma mode buttons (numeric ids 900/901) arrive on the
    ; downed dispatcher too -- handle them BEFORE the +100 paired-tab reroute
    ; (900-100=800 would otherwise collide in the interact dispatcher).
    If choice == 900
        _MephalaToggle()
        Return
    ElseIf choice == 901
        _MolagBalToggle()
        Return
    ElseIf choice == 12   ; S344 (DeD Downed A4 leg 3, D-A47): Talk with the downed actor
        If akCaster == PlayerRef && _DDActive()
            DeDService.AllowDownedTalk(akVictim)
            akVictim.Activate(PlayerRef)
            Debug.Trace("[SNBaka][DOWNED] Talk: dialogue with the downed " + akVictim.GetDisplayName() + " -- S344")
        EndIf
        Return
    EndIf
    ; MERGED MENU: the downed-victim panel now also shows every regular paired-animation tab
    ; alongside the Down-only actions (see PrismaUI's snbaka_open_downed) -- "from any downed actor
    ; we can do any action." Those regular picks arrive offset by +100 so they can never collide
    ; with the Down tab's own 0-7 ids; route them straight to the normal interact dispatcher and
    ; skip all the ground-window bookkeeping below entirely (that's Down-tab-only territory). No
    ; extra eligibility gate needed here -- LockBoth's own ground-window-owner carve-out already
    ; lets this same aggressor act on their own downed/pinned victim.
    If choice >= 100
        _DispatchInteractActionWithActors(choice - 100, akCaster, akVictim)
        Return
    EndIf
    Bool ours = StorageUtil.GetIntValue(akVictim, "SNBaka.OnGround", 0) == 1
    Bool external = !ours && _IsDownedAny(akVictim)
    If !ours && !external && akVictim.IsBleedingOut()
        ; The power's menu opens on native BLEEDOUT, but the Acheron defeat + our adoption net lag it
        ; by several seconds (confirmed live: HelpUp dispatched at 11:13:09 was ignored as "no longer
        ; downed" while the bridge only adopted the defeat at 11:13:14 — the player's help did nothing).
        ; Bridge that gap: the player is pointing at someone visibly on the ground, so wait for the
        ; down state to actually land before judging whether they're downed.
        Float settle = 0.0
        While settle < 8.0 && !_IsDownedAny(akVictim) && akVictim.IsBleedingOut() && !akVictim.IsDead()
            Utility.Wait(0.5)
            settle += 0.5
        EndWhile
        ours = StorageUtil.GetIntValue(akVictim, "SNBaka.OnGround", 0) == 1
        external = !ours && _IsDownedAny(akVictim)
        _Log("[SNBaka] _DispatchDownedAction: bleedout settle wait " + settle + "s -> ours=" + ours + " external=" + external)
    EndIf
    If !ours && !external
        If choice == 4
            ; HelpUp owns its own settle logic (mid-pin lock gap, late-landing bleedout) and re-checks
            ; everything itself — let it decide instead of silently eating the player's click here.
            HelpUp_Execute(akCaster, akVictim)
            Return
        EndIf
        _Log("[SNBaka] _DispatchDownedAction: victim no longer downed — ignoring")
        Return
    EndIf
    If choice == 5
        ; EXECUTE — a deliberate killing blow on the downed victim, the guaranteed alternative to the
        ; hit-based execution (which depends on hit events surviving Acheron's hooks). Same rules:
        ; essential/protected actors survive Actor.Kill; our claim is released first so nothing
        ; fights the corpse. Never the player (their defeat IS the death alternative).
        If akVictim == PlayerRef || akVictim.IsDead()
            Return
        EndIf
        ; REV-100 fix (a): SCENE-ACTIVE GUARD at the convergence point — choice-5 serves BOTH
        ; the LLM lane (Execute_Execute delegates here) and the player's own downed-menu click,
        ; so the REV-99 hazard is guarded here too, not just upstream. Same one-refusal-semantics
        ; check as Execute_Execute: either actor mid SexLab/OStim scene refuses the kill.
        If IsInSexAnimation(akCaster) || IsInSexAnimation(akVictim)
            _Log("[SNBakaEXEC] Execute refused: scene active — " + akCaster.GetDisplayName() + " / " + akVictim.GetDisplayName() + " mid SexLab/OStim scene (choice-5 convergence guard)")
            _ExecuteSceneRefuse(akCaster, akVictim)
            Return
        EndIf
        _Log("[SNBaka] _DispatchDownedAction: EXECUTE — " + akCaster.GetDisplayName() + " finishes " + akVictim.GetDisplayName())
        ; Visual cue: the executor swings their equipped weapon at the body before it dies —
        ; attackStart drives a real attack animation for player and NPC alike; if the graph
        ; rejects it in some stance, the kill still lands, just without the flourish.
        ; S344 (DeD Downed A4 leg 3, spec 10): the vanilla kill move on a target on the ground that fits the weapon
        Bool kmPlayed = False
        If akCaster == PlayerRef && _DDActive()
            Idle km = DeDService.DownedKillMove(akCaster)
            If km
                kmPlayed = akCaster.PlayIdleWithTarget(km, akVictim)
                Debug.Trace("[SNBaka][DOWNED] Execute: kill move " + km + " played=" + kmPlayed + " on " + akVictim.GetDisplayName() + " -- S344")
            EndIf
        EndIf
        If kmPlayed
            Utility.Wait(3.0)
        Else
            Debug.SendAnimationEvent(akCaster, "attackStart")
            Utility.Wait(0.6)
        EndIf
        ; REV-100 fix (b): KILL-TIME RECHECK — the 0.6s flourish wait above is a real race
        ; window (the REV-99 incident chain: fire -> flourish -> state changed underneath).
        ; Rev-20 recheck precedent, extended: re-validate BOTH actor refs and every state
        ; assumption IMMEDIATELY before Actor.Kill. Each refusal reason gets its own §5
        ; sentinel; the success narration is registered only AFTER the recheck passes so
        ; a refused kill never narrates as landed.
        If !akCaster || !akVictim
            _Log("[SNBakaEXEC] Execute refused: kill-time recheck — actor reference lost (initiator or target invalid)")
            Return
        EndIf
        If akVictim == PlayerRef
            _Log("[SNBakaEXEC] Execute refused: kill-time recheck — target is the player")
            Return
        EndIf
        If akVictim.IsDead() && !kmPlayed   ; S344: a kill move kills by itself
            _Log("[SNBakaEXEC] Execute refused: kill-time recheck — target already dead")
            Return
        EndIf
        If IsInSexAnimation(akCaster) || IsInSexAnimation(akVictim)
            _Log("[SNBakaEXEC] Execute refused: kill-time recheck — scene went active during the flourish window (refused: scene active)")
            _ExecuteSceneRefuse(akCaster, akVictim)
            Return
        EndIf
        If !_IsDownedAny(akVictim) && !kmPlayed   ; S344: the kill move's death ends the down
            _Log("[SNBakaEXEC] Execute refused: kill-time recheck — target no longer downed")
            _ExecuteGateRefuse(akCaster, akVictim, "the moment passed - the victim is no longer helpless")
            Return
        EndIf
        ; [REV-177b item 8 / R-177c] self-variant narration: a self-execution reads
        ; "takes their own life rather than be taken" (defeat over capture), not
        ; "finishes the helpless X" (which would require a second actor).
        If akCaster == akVictim
            SkyrimNetApi.RegisterEvent("baka_execution", \
                akVictim.GetDisplayName() + " takes their own life rather than be taken.", \
                akCaster, akVictim)
        Else
            SkyrimNetApi.RegisterEvent("baka_execution", \
                akCaster.GetDisplayName() + " finishes the helpless " + akVictim.GetDisplayName() + " with a deliberate killing blow.", \
                akCaster, akVictim)
        EndIf
        StorageUtil.SetIntValue(akVictim, "SNBaka.OnGround", 0)
        ; [REV-161 fix 2.1] Post-execution lock release: a downed victim stays
        ; SNBaka.Locked=1 for the entire ground window (SNBakaInteractEffect
        ; exception). The kill closes that window for good, but the lock was
        ; never cleared here -- it lingered on the corpse and, worse, survived
        ; essential-blocked kills (Actor.Kill refused, victim alive but locked
        ; with no ground window left to clear it), leaving the downed panel
        ; dead until the power was re-toggled. Clear it with the rest of the
        ; window state, unconditionally, dead or alive.
        StorageUtil.SetIntValue(akVictim, "SNBaka.Locked", 0)
        akVictim.Kill(akCaster)
        Utility.Wait(0.5)
        _Log("[SNBaka] _DispatchDownedAction: post-execute IsDead=" + akVictim.IsDead() + " (False = an essential flag blocked it)")
        Return
    ElseIf choice == 6
        TieUp_Execute(akCaster, akVictim)
        Return
    ElseIf choice == 15
        ; S472 (user: "enable the immediate scene start for the player too when a defeated enemy is tied"): Take Them - a tied
        ; victim goes straight to the scene; no choke, no struggle (_DoEscalation skips the choke for a tied victim).
        If StorageUtil.GetIntValue(akVictim, "SNBaka.Tied", 0) != 1
            Debug.Trace("[SNBaka][DOWNED] Take Them refused: " + akVictim.GetDisplayName() + " is not tied -- S472")
            Return
        EndIf
        Debug.Trace("[SNBaka][DOWNED] Take Them: " + akCaster.GetDisplayName() + " takes the tied " + akVictim.GetDisplayName() + " -- S472")
        Escalate_Execute(akCaster, akVictim)
        Return
    ElseIf choice == 7
        Untie_Execute(akCaster, akVictim)
        Return
    ElseIf choice == 14
        ; S436: "Enslave [DOM]" - the player's pick only. DeD Defeat (DeDDowned.dll) lets go and hands them to Diary of Mine;
        ; Baka's own ground state goes as for Execute. Nothing of DOM's is stored or followed up here.
        If akCaster != PlayerRef || !_DDActive()
            Debug.Trace("[SNBaka][DOWNED] Enslave [DOM] refused: not the player's pick or DeD Defeat inactive -- S436")
            Return
        EndIf
        String why = _DOMRefusal(akVictim)
        If why == "" && (IsInSexAnimation(akCaster) || IsInSexAnimation(akVictim))
            why = "a scene is running"
        EndIf
        If why != ""
            Debug.Trace("[SNBaka][DOWNED] Enslave [DOM] refused for " + akVictim.GetDisplayName() + ": " + why + " -- S436")
            Debug.Notification(akVictim.GetDisplayName() + " can't be taken.")   ; draft (register 131)
            Return
        EndIf
        StorageUtil.SetIntValue(akVictim, "SNBaka.OnGround", 0)
        StorageUtil.SetIntValue(akVictim, "SNBaka.Locked", 0)
        akVictim.SendModEvent("DeD_DOMEnslave", "player", 0.0)
        Debug.Trace("[SNBaka][DOWNED] Enslave [DOM]: " + akVictim.GetDisplayName() + " handed to DeD Defeat for Diary of Mine -- S436")
        Return
    ElseIf choice == 8
        ; REV-74 rider 1 — "Apply Tattoo" button on the downed menu. Unconditional affordance
        ; (ruling ②B, recorded as ARCHITECTURE): the DLL-built button list is host surface and
        ; stays module-ignorant; absence-handling is the SERVICE's job. The call below is a pure
        ; service delegation — zero tattoo logic lives in this quest (presence-gated via the
        ; service registry; the module no-ops gracefully when SlaveTats itself is absent).
        _STRequest("open_picker", akCaster, akVictim, "downedmenu")   ; S457: the SlaveTats host
        Return
    ElseIf choice == 9
        ; REV-74 rider 1 — "Remove Tattoos" on the downed menu, same service-delegation contract.
        _STRequest("remove_all", akCaster, akVictim, "downedmenu")   ; S457: the SlaveTats host
        Return
    ElseIf choice == 13
        ; S316 makeup lanes: "Force Makeup" (Down tab; the tile shows only with SlaveTats installed).
        Debug.Trace("[SNBaka] _DispatchDownedAction: Force Makeup on " + akVictim.GetDisplayName())
        _STRequest("forced_makeup", akCaster, akVictim, "downedmenu")   ; S457: the SlaveTats host
        Return
    ElseIf choice == 10
        ; [REV-144 Strip] Down-tab "Strip" tile (baka-module.md REV-134e + REV-136 rulings
        ; (i)(a)/(ii)(b)/(iii)). Player-clicked, UNGATED (player-initiated, the Execute pattern):
        ; the downed-gate above is the only day-one gate. Runs for BOTH ours/external lanes
        ; (top-level Return, same shape as choices 6-9).
        _Strip_Execute(akCaster, akVictim)
        Return
    ElseIf choice == 11
        ; [REV-144 Strip] "All to Dress" restore tile (ruling (ii)(b): restore is OFF by default
        ; after a strip; only this tile activates it; restores ONLY our tracked queue).
        _StripRestore_Execute(akCaster, akVictim)
        Return
    ; REV-164 (Issue #3, user ruling): the "Force Tattoo" tile (choice 12) is
    ; RETIRED from the downed panel + this dispatcher -- the LLM lane
    ; (ApplyTattoo, now downed-gated + decoupled per the why-trace verdict)
    ; and the gated AI-aggressor daemon lane (_ForcedTattoo_Execute via
    ; _ForcedTattooGateCheck) cover both remaining surfaces; the tile was the
    ; silent-[noset] failure surface. ids 8 (Apply Tattoo picker), 9 (Remove
    ; Tattoos), 10/11 (Strip/restore) are untouched; id 12 is now dead space
    ; below the +100 offset.
    ElseIf choice == 3 && StorageUtil.GetIntValue(akVictim, "SNBaka.Tied", 0) == 1
        ; Stand Back must not quietly free a TIED prisoner — the bindings are the point.
        _Log("[SNBaka] _DispatchDownedAction: Stand Back refused — " + akVictim.GetDisplayName() + " is TIED (untie them first)")
        _Notify(akVictim.GetDisplayName() + " is tied - cut them loose first.")
        Return
    EndIf
    If ours
        ; OUR ground window owns this victim — signal it via flags (it polls them).
        If choice == 0
            Escalate_Execute(akCaster, akVictim)
        ElseIf choice == 1
            _iDownedReplay = 1
        ElseIf choice == 2
            _iDownedReplay = 2
        ElseIf choice == 3
            _bStandBack = True
        ElseIf choice == 4
            HelpUp_Execute(akCaster, akVictim)   ; _ForceRecover sets _bReleaseRequested, same exit path as Stand Back
        Else
            _Log("[SNBaka] _DispatchDownedAction: cancel — victim stays downed")
        EndIf
    Else
        ; Downed by an external mod/cause (e.g. Surrender, or Acheron) — no window of ours is running, so
        ; run the action directly with the caster as the actor. (Same functions the window would have called.)
        _Log("[SNBaka] _DispatchDownedAction: external down — running choice " + choice + " directly")
        If choice == 0
            _DoEscalation(akCaster, akVictim)            ; choke-down -> sex
        ElseIf choice == 1
            _DownedReplay(akCaster, akVictim, 1)         ; investigate
        ElseIf choice == 2
            _DownedReplay(akCaster, akVictim, 2)         ; inspect
        ElseIf choice == 3
            ; Was a silent no-op here — "leaving victim to the other mod" never actually freed them,
            ; since nothing was listening for that comment. Recover them locally, but abFullRescue=False:
            ; Stand Back is "we step back and let them get up," not "we rescued them" — the earlier fix
            ; called the same full-rescue path as Help Up, which made Stand Back visibly/mechanically
            ; indistinguishable from it (Acheron's own RescueActor "saved" treatment firing either way).
            ; [REV-177b item 7 / R-177b] spare decision BEFORE recovery; enemy victims are
            ; stood down immediately after (Oldcustard shape) — no wait-for-standup.
            Bool spareEnemy = _SpareEnemyDecided(akCaster, akVictim)
            _ForceRecover(akVictim, False)
            If spareEnemy
                _SparePacifyEnemy(akVictim)
            EndIf
            _Log("[SNBaka] _DispatchDownedAction: external stand-back — recovered directly (no Acheron rescue)")
        ElseIf choice == 4
            HelpUp_Execute(akCaster, akVictim)
        Else
            _Log("[SNBaka] _DispatchDownedAction: external cancel — victim stays downed")
        EndIf
    EndIf
EndFunction

; [REV-144 Strip] "All to Dress" (id 11) -- the ONLY restore surface (ruling
; (ii)(b): stays off after strip until this tile). Restores ONLY our tracked
; queue; when SexLab is present its UnstripActor handles the re-equip (silently,
; worn-slot aware); the vanilla fallback is a plain EquipItem loop. Never touches
; SeverActions' locks or re-dress: presence-gated out (reason-coded) whenever
; SeverOutfit_LockActive says the victim's outfit is under their lock system.

Function _StripRestore_Execute(Actor akCaster, Actor akVictim)
    _ActionLaneFire(akCaster, akVictim, "StripRestore") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)
    _Log("[SNBaka] Allow to Dress: caster=" + akCaster + " victim=" + akVictim)
    If !akCaster || !akVictim
        _Log("[SNBaka] All to Dress REFUSE [null]: null actor leg")
        Return
    EndIf
    ; REV-146a Task 2: child boundary - no module action on children, restore
    ; included (the tile would hand a child actor's outfit back; same boundary).
    If _ChildBoundaryRefused(akCaster, akVictim, "StripRestore")
        Return
    EndIf
    Int nQueued = StorageUtil.FormListCount(akVictim, "SNBaka.StripQueue")
    If nQueued == 0
        _Log("[SNBaka] All to Dress REFUSE [bare]: no tracked strip queue on " + akVictim.GetDisplayName())
        _Notify("No strip in progress on " + akVictim.GetDisplayName() + ".")
        Return
    EndIf
    ; Presence-gate: their lock, their rules -- we never fight a SeverActions lock.
    If StorageUtil.GetIntValue(akVictim, "SeverOutfit_LockActive", 0) == 1
        _Log("[SNBaka] All to Dress REFUSE [severlock]: " + akVictim.GetDisplayName() + " is under a SeverActions outfit lock - their re-dress owns it")
        _Notify(akVictim.GetDisplayName() + " is under a SeverActions outfit lock - their system owns re-dressing.")
        Return
    EndIf
    _StripRestoreQueue(akVictim, "Allow to Dress")   ; S498: the restore itself is shared with the time / recovery release
EndFunction

; S498: put an NPC victim's tracked strip list back on them (SexLab UnstripActor, else equip) and clear the list.
; A SeverActions outfit lock owns their re-dress: the list is dropped without equipping.
Function _StripRestoreQueue(Actor akVictim, String asWhy)
    If !akVictim || StorageUtil.FormListCount(akVictim, "SNBaka.StripQueue") == 0
        Return
    EndIf
    If StorageUtil.GetIntValue(akVictim, "SeverOutfit_LockActive", 0) == 1
        StorageUtil.FormListClear(akVictim, "SNBaka.StripQueue")
        StorageUtil.UnsetFloatValue(akVictim, "SNBaka.StripRT")
        _Log("[SNBaka] strip list dropped on " + akVictim.GetDisplayName() + " (" + asWhy + "): a SeverActions outfit lock owns their re-dress -- S498")
        Return
    EndIf
    ; [REV-187 / Spec ddng-force-strip-guard v1.2, Component 2.5 call site (a)] DDNG's armor-update
    ; hook re-strips redressed actors ~1s after each equip when its per-actor "stripped" bookkeeping
    ; went stale (ISSUE-6: survives save/load into the cosave). Clear it BEFORE the re-equip equips
    ; fire, so DD's hook is not primed to strip the restored items right back off. No-op + zero log
    ; when DDNG is absent, when the actor is clean, or when any device is worn (constraint of record).
    SkyrimNet_BakaSL.ClearStaleDDStrip(akVictim)
    SkyrimNet_BakaSL.NoteDDRedress(akVictim)
    Form[] akRestore = StorageUtil.FormListToArray(akVictim, "SNBaka.StripQueue")
    Int i = 0
    Int nRestored = 0
    If SkyrimNet_BakaSL.Installed()
        ; Primary: SexLab UnstripActor over our queue (signature-true to installed
        ; P+ source L144); still only OUR tracked forms -- never a foreign set.
        SkyrimNet_BakaSL.UnstripActor(akVictim, akRestore)
        While akRestore && i < akRestore.Length
            If akRestore[i] && akVictim.IsEquipped(akRestore[i])
                nRestored += 1
            EndIf
            i += 1
        EndWhile
        _Log("[SNBaka] All to Dress: SexLab UnstripActor restored " + nRestored + "/" + akRestore.Length)
    Else
        ; Vanilla fallback: equip what we tracked, skip anything no longer present.
        While akRestore && i < akRestore.Length
            If akRestore[i] && akVictim.GetItemCount(akRestore[i]) > 0 && !akVictim.IsEquipped(akRestore[i])
                akVictim.EquipItem(akRestore[i], True)
                nRestored += 1
            EndIf
            i += 1
        EndWhile
        _Log("[SNBaka] All to Dress: vanilla re-equip restored " + nRestored + "/" + akRestore.Length)
    EndIf
    StorageUtil.FormListClear(akVictim, "SNBaka.StripQueue")
    StorageUtil.UnsetFloatValue(akVictim, "SNBaka.StripRT")
    StorageUtil.UnsetFormValue(akVictim, "SNBaka.StripBy")
    _Log("[SNBaka] All to Dress: APPLIED " + nRestored + "/" + akRestore.Length + " back on " + akVictim.GetDisplayName() + " (queue cleared; " + asWhy + ") -- S498")
EndFunction


; ============================================================================
; S498: THE PLAYER'S CLOTHES HOLD. A strip of the player moves the stripped gear out of their inventory into a
; holding chest (SNBaka_ClothesHold, placed at run time in WIDeadBodyCleanupCell), held "by" the stripper. It comes
; back to the player's INVENTORY (never equipped) when: the holder's AllowDress action runs (after the minimum),
; the down ends (DeD_Recovered; unless a caller asked to keep it past that), the maximum passes, or the player uses
; the settings button "EMERGENCY: return my clothes" (empties the whole chest). Devious Devices and SexLab NoStrip
; items are never taken. Captivity Quests may call ClothesTake / ClothesReturn with their own times.
; Keys on the player: SNBaka.ClothesHeld (forms) / .ClothesHeldN (counts) / .ClothesHolder / .ClothesTakenRT /
; .ClothesMinSec / .ClothesMaxSec / .ClothesKeep. On None: SNBaka.ClothesChest.
; ============================================================================

ObjectReference Function _ClothesChest()
    ObjectReference c = StorageUtil.GetFormValue(None, "SNBaka.ClothesChest") as ObjectReference
    If c
        Return c
    EndIf
    Form base = Game.GetFormFromFile(0x000DA6, "SkyrimNet_BakaIntegration.esp")
    If !base
        Debug.Trace("[SNBaka] clothes hold: the chest record (SkyrimNet_BakaIntegration.esp 0xDA6) is missing - nothing is taken -- S498")
        Return None
    EndIf
    ObjectReference marker = Game.GetFormFromFile(0x1037F2, "Skyrim.esm") as ObjectReference   ; the XMarker in WIDeadBodyCleanupCell
    If marker
        c = marker.PlaceAtMe(base, 1, True, False)
    EndIf
    If !c
        c = PlayerRef.PlaceAtMe(base, 1, True, True)   ; fallback: at the player, disabled
    EndIf
    If c
        StorageUtil.SetFormValue(None, "SNBaka.ClothesChest", c)
        Debug.Trace("[SNBaka] clothes hold: chest placed " + c + " (at the holding-cell marker: " + (marker != None) + ") -- S498")
    EndIf
    Return c
EndFunction

Bool Function _ClothesTakeable(Form f)
    If !f
        Return False
    EndIf
    Keyword k = Keyword.GetKeyword("zad_Lockable")
    If k && f.HasKeyword(k)
        Return False
    EndIf
    k = Keyword.GetKeyword("zad_InventoryDevice")
    If k && f.HasKeyword(k)
        Return False
    EndIf
    k = Keyword.GetKeyword("SexLabNoStrip")
    If k && f.HasKeyword(k)
        Return False
    EndIf
    Return True
EndFunction

; Take the player's gear into the holding chest, held by akHolder. Takes the player's tracked strip list when there is
; one (what a strip just took off), else what they wear in the 32 armor slots. Returns the number of item kinds held.
Int Function ClothesTake(Actor akHolder, Float afMinSec = 30.0, Float afMaxSec = 300.0, Bool abKeepPastRecovery = False)
    ObjectReference chest = _ClothesChest()
    If !chest || !PlayerRef
        Return 0
    EndIf
    Form[] src = StorageUtil.FormListToArray(PlayerRef, "SNBaka.StripQueue")
    If !src || src.Length == 0
        src = New Form[32]
        Int k = 0
        While k < 32
            src[k] = PlayerRef.GetWornForm(Math.LeftShift(1, k))
            k += 1
        EndWhile
    EndIf
    Int kinds = 0
    Int i = 0
    While i < src.Length
        Form f = src[i]
        If f && _ClothesTakeable(f) && StorageUtil.FormListFind(PlayerRef, "SNBaka.ClothesHeld", f) < 0
            Int n = PlayerRef.GetItemCount(f)
            If n > 0
                PlayerRef.RemoveItem(f, n, True, chest)
                StorageUtil.FormListAdd(PlayerRef, "SNBaka.ClothesHeld", f, True)
                StorageUtil.IntListAdd(PlayerRef, "SNBaka.ClothesHeldN", n, True)
                kinds += 1
            EndIf
        EndIf
        i += 1
    EndWhile
    StorageUtil.FormListClear(PlayerRef, "SNBaka.StripQueue")   ; the chest holds them now, not the player's inventory
    If StorageUtil.FormListCount(PlayerRef, "SNBaka.ClothesHeld") == 0
        Debug.Trace("[SNBaka] clothes hold: nothing to take from the player -- S498")
        Return 0
    EndIf
    StorageUtil.SetFormValue(PlayerRef, "SNBaka.ClothesHolder", akHolder)
    StorageUtil.SetFloatValue(PlayerRef, "SNBaka.ClothesTakenRT", Utility.GetCurrentRealTime())
    StorageUtil.SetFloatValue(PlayerRef, "SNBaka.ClothesMinSec", afMinSec)
    StorageUtil.SetFloatValue(PlayerRef, "SNBaka.ClothesMaxSec", afMaxSec)
    StorageUtil.SetIntValue(PlayerRef, "SNBaka.ClothesKeep", abKeepPastRecovery as Int)
    _bStripHoldActive = True
    _ArmRealtimeTimer()
    String holderName = "nobody"
    If akHolder
        holderName = akHolder.GetDisplayName()
    EndIf
    Debug.Trace("[SNBaka] clothes hold: " + kinds + " kind(s) taken into the chest, held by " + holderName + " (min " + afMinSec + " s, max " + afMaxSec + " s, keep past recovery " + abKeepPastRecovery + ") -- S498")
    Return kinds
EndFunction

; Give everything held back to the player's inventory. Returns the number of item kinds returned.
Int Function ClothesReturn(String asWhy)
    Int n = StorageUtil.FormListCount(PlayerRef, "SNBaka.ClothesHeld")
    If n == 0
        Return 0
    EndIf
    ObjectReference chest = _ClothesChest()
    Int back = 0
    Int i = 0
    While i < n
        Form f = StorageUtil.FormListGet(PlayerRef, "SNBaka.ClothesHeld", i)
        Int cnt = StorageUtil.IntListGet(PlayerRef, "SNBaka.ClothesHeldN", i)
        If f && chest
            Int have = chest.GetItemCount(f)
            If cnt > have
                cnt = have
            EndIf
            If cnt > 0
                chest.RemoveItem(f, cnt, True, PlayerRef)
                back += 1
            EndIf
        EndIf
        i += 1
    EndWhile
    _ClothesClearKeys()
    Debug.Trace("[SNBaka] clothes hold: " + back + "/" + n + " kind(s) back in the player's inventory (" + asWhy + ") -- S498")
    If back > 0
        Debug.Notification("Your clothes are back in your pack.")
    EndIf
    Return back
EndFunction

Function _ClothesClearKeys()
    StorageUtil.FormListClear(PlayerRef, "SNBaka.ClothesHeld")
    StorageUtil.IntListClear(PlayerRef, "SNBaka.ClothesHeldN")
    StorageUtil.UnsetFormValue(PlayerRef, "SNBaka.ClothesHolder")
    StorageUtil.UnsetFloatValue(PlayerRef, "SNBaka.ClothesTakenRT")
    StorageUtil.UnsetFloatValue(PlayerRef, "SNBaka.ClothesMinSec")
    StorageUtil.UnsetFloatValue(PlayerRef, "SNBaka.ClothesMaxSec")
    StorageUtil.UnsetIntValue(PlayerRef, "SNBaka.ClothesKeep")
EndFunction

; The settings button: everything in the holding chest goes to the player, whatever the bookkeeping says.
Int Function ClothesPanicReturn()
    ObjectReference chest = StorageUtil.GetFormValue(None, "SNBaka.ClothesChest") as ObjectReference
    Int n = 0
    If chest
        n = chest.GetNumItems()
        If n > 0
            chest.RemoveAllItems(PlayerRef, False, True)
        EndIf
    EndIf
    _ClothesClearKeys()
    Debug.Trace("[SNBaka] clothes hold: EMERGENCY return - " + n + " kind(s) moved from the chest " + chest + " to the player -- S498")
    Return n
EndFunction

; The watch's leg (0.5 s): True while a hold lives. The maximum ends it; real time from an earlier game session restarts
; the clock (a load starts the minimum and the maximum again).
Bool Function _ClothesHoldTick()
    If !PlayerRef || StorageUtil.FormListCount(PlayerRef, "SNBaka.ClothesHeld") == 0
        Return False
    EndIf
    Float now = Utility.GetCurrentRealTime()
    Float taken = StorageUtil.GetFloatValue(PlayerRef, "SNBaka.ClothesTakenRT", -1.0)
    If taken < 0.0 || taken > now
        StorageUtil.SetFloatValue(PlayerRef, "SNBaka.ClothesTakenRT", now)
        Debug.Trace("[SNBaka] clothes hold: the clock restarted (a new game session) -- S498")
        Return True
    EndIf
    Float maxS = StorageUtil.GetFloatValue(PlayerRef, "SNBaka.ClothesMaxSec", 300.0)
    If maxS > 0.0 && now - taken >= maxS
        ClothesReturn("the hold's " + (maxS as Int) + " s are up")
        Return False
    EndIf
    Return True
EndFunction

; Decorator get_ded_clothes_hold(actor): "" when this actor holds the player's clothes and may give them back now (the
; minimum has passed); "no" otherwise. The AllowDress action is offered only on "".
String Function GetDedClothesHold(Actor akActor) Global
    Actor p = Game.GetPlayer()
    If !akActor || !p || StorageUtil.FormListCount(p, "SNBaka.ClothesHeld") == 0
        Return "no"
    EndIf
    If (StorageUtil.GetFormValue(p, "SNBaka.ClothesHolder") as Actor) != akActor
        Return "no"
    EndIf
    Float now = Utility.GetCurrentRealTime()
    Float taken = StorageUtil.GetFloatValue(p, "SNBaka.ClothesTakenRT", -1.0)
    If taken < 0.0 || taken > now || now - taken < StorageUtil.GetFloatValue(p, "SNBaka.ClothesMinSec", 30.0)
        Return "no"
    EndIf
    Return ""
EndFunction

; The AllowDress action (the holder gives the clothes back).
Function ClothesAllowDress_Execute(Actor akHolder)
    If GetDedClothesHold(akHolder) != ""
        Debug.Trace("[SNBaka] AllowDress REFUSE: " + akHolder + " does not hold the player's clothes, or the minimum has not passed -- S498")
        Return
    EndIf
    _ActionLaneFire(akHolder, PlayerRef, "AllowDress")
    Int back = ClothesReturn("AllowDress by " + akHolder.GetDisplayName())
    If back > 0
        SkyrimNetApi.RegisterEvent("sdb_clothes_returned", akHolder.GetDisplayName() + " gives " + PlayerRef.GetDisplayName() + " their clothes back.", akHolder, PlayerRef)
    EndIf
EndFunction

; S498b: the hold settings (DeD menu > Baka Interactions > Stripped clothes).
Float Function _ClothesMinSetting()
    Return StorageUtil.GetFloatValue(None, "SNBaka.Clothes.MinSec", 30.0)
EndFunction

Float Function _ClothesMaxSetting()
    Return StorageUtil.GetFloatValue(None, "SNBaka.Clothes.MaxMin", 5.0) * 60.0
EndFunction

; S498b: True when an NPC victim's strip ends on its own (the end of the down, the longest hold). Someone the player
; stripped waits for the player's Allow to Dress, unless "Your strips follow the same rules" is on.
Bool Function _StripTimed(Actor akVictim)
    If (StorageUtil.GetFormValue(akVictim, "SNBaka.StripBy") as Actor) != PlayerRef
        Return True
    EndIf
    Return StorageUtil.GetIntValue(None, "SNBaka.Clothes.PlayerStripsTimed", 0) == 1
EndFunction

; S498: an NPC victim's strip list counts as "still off" while any listed item is not worn.
Bool Function _StripQueueStillOff(Actor akVictim)
    Form[] q = StorageUtil.FormListToArray(akVictim, "SNBaka.StripQueue")
    Int i = 0
    While q && i < q.Length
        If q[i] && !akVictim.IsEquipped(q[i])
            Return True
        EndIf
        i += 1
    EndWhile
    Return False
EndFunction

; --- Downed replay (Investigate / Inspect on an already-downed victim) ---
; Plays the inspection sequence to completion with NO QTE, then drops the victim back to the
; ground. Called from inside _DefeatGroundWindow's wait loop; the loop resets its timer after.
; which: 1 = Investigate (Babo_Investigation), 2 = Inspect (Babo_Captured).
Function _DownedReplay(Actor akA1, Actor akA2, Int which)
    _Log("[SNBaka] _DownedReplay: A1=" + akA1.GetDisplayName() + " A2=" + akA2.GetDisplayName() + " which=" + which)
    If !akA1 || !akA2 || akA2.IsDead()
        Return
    EndIf
    ; Investigate_Execute/CapturedInspect_Execute (the direct-call entry points for these same two
    ; actions) both check HasFemaleBody before doing anything -- this replay path, reached from the
    ; downed-menu's Investigate/Inspect picks (both the "ours" ground-window loop and the "external"/
    ; Hunter's Pride dispatch), had no such check at all, so it would happily play CapturedBoob/
    ; CapturedPussy female-specific animation stages on a male victim.
    ; Same creature-skeleton guard as IsEligible: a falmer/giant aggressor reaching this replay
    ; (via the downed menu or Hunter's Pride) would play humanoid inspection anims it can't skeleton.
    If _IsCreatureActor(akA1) || _CreatureAnimKey(akA1) != ""
        _Log("[SNBaka] _DownedReplay: blocked — creature-skeleton initiator " + akA1.GetDisplayName() + " (humanoid anims only)")
        Return
    EndIf
    If !HasFemaleBody(akA2)
        _Log("[SNBaka] _DownedReplay: blocked — target is not female")
        Return
    EndIf

    String[] a1 = new String[3]
    String[] a2 = new String[3]
    String what = "investigates "
    Float s0rot = 0.0   ; Investigation flips the aggressor on stage 0 (see PlayPairedSequence)
    If which == 2
        a1[0] = "Babo_Captured_A2"
        a1[1] = "Babo_CapturedBoob_A2"
        a1[2] = "Babo_CapturedPussy_A2"
        a2[0] = "Babo_Captured_A1"
        a2[1] = "Babo_CapturedBoob_A1"
        a2[2] = "Babo_CapturedPussy_A1"
        what = "inspects the captured "
        RecordAnimation(akA1, "CapturedInspect", akA2.GetDisplayName())
    Else
        a1[0] = "Babo_Investigation_S01_A02"
        a1[1] = "Babo_Investigation_S02_A02"
        a1[2] = "Babo_Investigation_S03_A02"
        a2[0] = "Babo_Investigation_S01_A01"
        a2[1] = "Babo_Investigation_S02_A01"
        a2[2] = "Babo_Investigation_S03_A01"
        RecordAnimation(akA1, "Investigate", akA2.GetDisplayName())
        s0rot = 180.0
    EndIf

    _CueOngoing("baka_forced", \
        akA1.GetDisplayName() + " " + what + "the helpless " + akA2.GetDisplayName() + "'s body as they lie defeated.", \
        akA1, akA2)
    PlayPanicSound(akA2)
    _StartTears(akA2)

    ; Re-lock the (currently free) attacker; the victim is still owned by the ground window.
    StorageUtil.SetIntValue(akA1, "SNBaka.Locked", 1)
    ; Bring the victim up out of bleedout + clear the ground-hold flags so _SetupPair (inside
    ; PlayPairedSequence) can position and drive their skeleton cleanly.
    akA2.SetRestrained(False)
    akA2.SetDontMove(False)
    _Recover(akA2)
    Utility.Wait(0.3)

    ; Full inspection sequence, NO QTE — it runs every stage through, then _CleanupPair resets.
    PlayPairedSequence(akA1, akA2, 0.0, 0.0, 180.0, a1, a2, fSequenceStageTimer, False, True, s0rot)

    ; Drop the victim straight back down; the ground window resets its timer on return.
    _Bleedout(akA2, akA1)
    Utility.Wait(0.3)
    If akA2 != PlayerRef
        akA2.SetRestrained(True)
        akA2.SetDontMove(True)
        _PacifyActor(akA2, True)
        _HoldActorAI(akA2, True)
    EndIf
    ; Free the attacker again so they stand back over the downed victim.
    _UnlockAttackerOnly(akA1)
    _Log("[SNBaka] _DownedReplay: complete — victim re-downed")
EndFunction

; ============================================================
; CREATURE ESCALATION (opt-in; bestiality content — gated behind bCreatureEscalation, default OFF)
; ============================================================
; Maps a live creature to its Baka paired-QTE animation base by RACE NAME (best-effort, no SexLab/
; OStim needed to identify or play — those are only the optional sex backend). dog == wolf (canine).
; Returns "" for unsupported races. Order matters: more specific names first (Werewolf before Wolf,
; Chaurus Hunter/Reaper before Chaurus, Dwarven Spider before Spider, Giant after Spider).
String Function _CreatureAnimKey(Actor akCreature)
    If !akCreature
        Return ""
    EndIf
    ; S458 creature: a race on the game's human / beast skeleton is never a creature, whatever its name (Vigilant's human
    ; Draugr boss) - the rule DeD Defeat uses too (DeDService.SkeletonClass)
    If DeDService.SkeletonClass(akCreature) == 1
        Return ""
    EndIf
    ; Race EditorID first — tied to the actual skeleton, so a renamed/reskinned creature (e.g. a mod's
    ; "Sewer Troll" that's still TrollRace underneath) matches correctly even though its display name
    ; has nothing to do with "troll". Display name stays in the same check as a fallback, for the
    ; reverse case: a wholly custom race whose EditorID doesn't mention a supported type but whose
    ; display name does.
    String n = MiscUtil.GetActorRaceEditorID(akCreature) + "|" + akCreature.GetDisplayName()   ; "TrollRace|Frost Troll"...
    If n == "|"
        Return ""
    EndIf
    If StringUtil.Find(n, "Werewolf") >= 0
        Return "Babo_WerewolfQTE"
    ElseIf StringUtil.Find(n, "Wolf") >= 0 || StringUtil.Find(n, "Dog") >= 0 || StringUtil.Find(n, "Husky") >= 0 || StringUtil.Find(n, "Fox") >= 0 || StringUtil.Find(n, "Hound") >= 0
        ; "Hound": Death Hounds (DLC1DeathHoundRace) run on the canine skeleton, whose Baka Motion
        ; animation list registers the Wolf QTE events -- they were undetected before despite the
        ; animations genuinely supporting them (neither "Wolf" nor "Dog" appears in their race/name).
        Return "Babo_WolfQTE"
    ElseIf StringUtil.Find(n, "Chaurus Hunter") >= 0 || StringUtil.Find(n, "ChaurusHunter") >= 0
        ; Every no-space variant below mirrors the race EditorID convention ("ChaurusHunterRace",
        ; "DwarvenSpiderRace", "DLC2AshHopperRace"...) -- the spaced form only matches the display
        ; name, so a RENAMED creature of these types silently fell through to a more generic match
        ; (or none): a renamed Dwarven Spider hit the plain "Spider" branch and got sent animation
        ; events its skeleton doesn't even have, which plays nothing on the creature at all.
        Return "Babo_ChaurusHunterQTE"
    ElseIf StringUtil.Find(n, "Chaurus Reaper") >= 0 || StringUtil.Find(n, "ChaurusReaper") >= 0
        Return "Babo_ChaurusReaperQTE"
    ElseIf StringUtil.Find(n, "Chaurus") >= 0
        Return "Babo_ChaurusQTE"
    ElseIf StringUtil.Find(n, "Dwarven Spider") >= 0 || StringUtil.Find(n, "DwarvenSpider") >= 0
        Return "Babo_DwarvenSpiderQTE"
    ElseIf StringUtil.Find(n, "Centurion") >= 0
        Return "Babo_DwarvenCenturionQTE"
    ElseIf StringUtil.Find(n, "Spider") >= 0
        ; The Baka Motion pack ships three distinct frostbite-spider QTE sets on the same skeleton --
        ; route the giant and large variants to their own clips instead of always using the base one.
        ; Checked INSIDE the spider branch so "Giant Frostbite Spider" can never leak into the plain
        ; "Giant" (humanoid giant) branch below regardless of check order.
        If StringUtil.Find(n, "Giant") >= 0
            Return "Babo_GiantSpiderQTE"
        ElseIf StringUtil.Find(n, "Large") >= 0
            Return "Babo_LSpiderQTE"
        EndIf
        Return "Babo_SpiderQTE"
    ElseIf StringUtil.Find(n, "Sabre") >= 0
        Return "Babo_SabrecatQTE"
    ElseIf StringUtil.Find(n, "Troll") >= 0
        Return "Babo_TrollQTE"
    ElseIf StringUtil.Find(n, "Bear") >= 0
        Return "Babo_BearQTE"
    ElseIf StringUtil.Find(n, "Falmer") >= 0
        Return "Babo_FalmerQTE"
    ElseIf StringUtil.Find(n, "Draugr") >= 0
        Return "Babo_DraugrQTE"
    ElseIf StringUtil.Find(n, "Skeever") >= 0
        Return "Babo_SkeeverQTE"
    ElseIf StringUtil.Find(n, "Riekling") >= 0
        Return "Babo_RieklingQTE"
    ElseIf StringUtil.Find(n, "Netch") >= 0
        Return "Babo_NetchQTE"
    ElseIf StringUtil.Find(n, "Gargoyle") >= 0
        Return "Babo_GargoyleQTE"
    ElseIf StringUtil.Find(n, "Boar") >= 0
        Return "Babo_BoarQTE"
    ElseIf StringUtil.Find(n, "Ash Hopper") >= 0 || StringUtil.Find(n, "AshHopper") >= 0
        Return "Babo_AshHopperQTE"
    ElseIf StringUtil.Find(n, "Giant") >= 0
        Return "Babo_GiantQTE"
    EndIf
    Return ""
EndFunction

; SkyrimNet entry: the LLM (or the player's power) invokes this with the creature + the victim in
; either order. We sort out which is the creature and escalate. Creatures are ESCALATE-ONLY.
Function CreatureEscalate_Execute(Actor akInitiator, Actor akTarget)
    _ActionLaneFire(akInitiator, akTarget, "CreatureEscalate") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)
    _Log("[SNBakaACT] CreatureEscalate ENTER")
    If !bCreatureEscalation || !akInitiator || !akTarget
        Return
    EndIf
    ; REV-146a Task 2: child boundary - creature lane (a child victim is
    ; never a valid creature-escalation target).
    If _ChildBoundaryRefused(akInitiator, akTarget, "CreatureEscalate")
        Return
    EndIf
    Actor creature = akInitiator
    Actor victim   = akTarget
    ; [REV-177b / R-177d] NoAnim fallback accepted at entry (NPC-only enforced inside
    ; _DoCreatureEscalation via _CreatureStruggleKey's victim check).
    If _CreatureStruggleKey(creature, True) == ""
        If _CreatureStruggleKey(akTarget, True) != ""
            creature = akTarget
            victim   = akInitiator
        Else
            _Log("[SNBaka] CreatureEscalate: neither actor is a supported creature")
            Return
        EndIf
    EndIf
    _DoCreatureEscalation(creature, victim)
EndFunction

; Extended NOT-YET-DOWNED NPC struggle: PlayPairedSequence's own "just play every stage straight
; through" branch (bResistable=False) was only ever ~3s (2 stages x 1.5s) with zero connection to the
; outcome rolled afterward -- confirmed feedback from testing: reads as far too quick to be a real
; struggle, and a non-player victim never got a distinct win/lose animation at all. This holds the
; shared struggle pose (stage 0) for fCreatureStruggleDuration seconds FIRST, THEN rolls, THEN — only
; if the victim actually wins — plays the clip's own stage 1 ("break free") briefly before releasing.
; A creature win has no separate victory stage to show for a 2-stage clip, so it just stays on the
; struggle pose, which flows straight into _StartSexScene right after this returns.
; Bypasses PlayPairedSequence entirely (rather than adding a 3rd branch to it) so human-vs-human
; Struggle, which shares that function, is untouched. Reuses the exact same setup/protection/cleanup
; calls PlayPairedSequence itself uses (_SetupPair already does StopCombat + Ghost + Pacify + AI-hold +
; Restrained on both actors, which is the same "ignore outside combat" protection any other paired
; scene gets — nothing extra needed there for the longer hold).
; Returns True if the victim escaped.
Bool Function _PlayCreatureStruggleNPC(Actor akCreature, Actor akVictim, String[] animsA1, String[] animsA2)
    ObjectReference marker1 = None
    ObjectReference marker2 = None
    If XMarkerBase
        marker1 = akVictim.PlaceAtMe(XMarkerBase, 1, False, False)
        marker2 = akVictim.PlaceAtMe(XMarkerBase, 1, False, False)
    EndIf
    _ProtectNearbyAllies(akVictim, akCreature, True, False)
    _SetupPair(akCreature, akVictim, 0.0, 0.0, 0.0, True, marker1, marker2, animsA1[0])

    Bool aborted = _HoldAnim(akCreature, akVictim, animsA1[0], animsA2[0], fCreatureStruggleDuration)

    ; Same rule as the top-level comment on _DoCreatureEscalation: a hit/death/distance-break mid-hold
    ; frees the victim and resumes the fight, same as it always has -- treat that as an escape rather
    ; than rolling for an outcome the interruption already decided.
    Bool escaped = True
    If aborted
        _Log("[SNBaka] _PlayCreatureStruggleNPC: aborted mid-struggle (hit/death/distance) -- counts as escaped")
    Else
        escaped = Utility.RandomInt(1, 100) > iCreatureSuccessPct
        _Log("[SNBaka] _PlayCreatureStruggleNPC: struggle held " + fCreatureStruggleDuration + "s, escaped=" + escaped)
        If escaped
            Debug.SendAnimationEvent(akCreature, animsA1[1])
            Debug.SendAnimationEvent(akVictim, animsA2[1])
            Utility.Wait(1.5)
        EndIf
    EndIf

    _ProtectNearbyAllies(akVictim, akCreature, False)
    _CleanupPair(akCreature, akVictim, marker1, marker2, False, False)
    ; Same post-escape grace the player QTE path gets (see PlayPairedSequence) -- an NPC victim who
    ; broke free was equally getting instantly re-hit the moment the cleanup un-ghosted her.
    If escaped
        _PostEscapeGrace(akVictim)
    EndIf
    Return escaped
EndFunction

; [REV-177b / R-177d — Oldcustard issue #2 feature, credit Oldcustard]
; NoAnim_<creature> placeholder registry for SCENE-ONLY creatures: races with
; OStim scenes but no dedicated struggle clip (Dwarven Sphere: 27 scenes, zero
; struggle anims — the motivating report). The placeholder key lets the
; escalation pipeline run its normal gates while the struggle itself is ANIMLESS
; (see _PlayCreatureStruggleAnimless). NPC VICTIMS ONLY — every caller passes
; abAllowNoAnim=False when the victim is the player, so the placeholder never
; widens the player lane.
; RETIREMENT LEDGER (first customer of the retirement-checklist rider, register
; entry 49.4): each placeholder below RETIRES when a dedicated struggle animation
; lands for that creature — remove the entry here, verify _PlayCreatureStruggleAnimless
; no longer fires for the race (§5 sentinel), and receipt the funeral in the rev's
; PROJECT_STATE section. First entry: NoAnim_Sphere (Dwarven Sphere). Expansion
; may never come; the ledger is cheap intent.
String Function _CreatureNoAnimKey(Actor akCreature)
    If !akCreature
        Return ""
    EndIf
    String n = MiscUtil.GetActorRaceEditorID(akCreature) + "|" + akCreature.GetDisplayName()
    If n == "|"
        Return ""
    EndIf
    ; Dwarven Sphere (DwarvenSphereRace) — Centurions are explicitly excluded (they
    ; have their own real QTE key in _CreatureAnimKey; match order there catches them).
    If (StringUtil.Find(n, "Sphere") >= 0) && (StringUtil.Find(n, "Centurion") < 0)
        Return "NoAnim_Sphere"
    EndIf
    Return ""
EndFunction

; S431 (user: "Fix it now"): Estrus Unified's brood (hatchlings, the young, pets) is never a creature for Baka's
; scenes, at any age, wild or following. Its stages are named "Baby Chaurus" etc., so the race / name match above took
; them in, and a pet on the passive stance is no teammate. Estrus marks its brood in StorageUtil; the base name catches
; a hatchling Estrus has not marked yet. Grown chaurus followers get their own lane with DeD Brood (ded-brood-spec 6.2).
; No Estrus type is named here (S420). The trace is always on (hard rule 8).
Bool Function _BroodRefused(Actor ak, String asSite)
    If !ak || ak == PlayerRef
        Return False
    EndIf
    Bool brood = StorageUtil.GetIntValue(ak, "ECU.offspring.registered", 0) == 1 || StorageUtil.GetIntValue(ak, "ECU.companion.registered", 0) == 1
    If !brood
        ActorBase ab = ak.GetLeveledActorBase()
        brood = ab && StringUtil.Find(ab.GetName(), "Hatchling") >= 0
    EndIf
    If brood
        Debug.Trace("[SNBaka] brood REFUSED [" + asSite + "]: " + ak.GetDisplayName() + " is Estrus brood or a hatchling - no creature scene -- S431")
    EndIf
    Return brood
EndFunction

; Unified struggle eligibility key: the real anim key when one exists; the NoAnim
; placeholder when the creature is scene-only AND animless struggle is allowed for
; this victim (NPC victims only, enforced by every caller via abAllowNoAnim).
String Function _CreatureStruggleKey(Actor akCreature, Bool abAllowNoAnim, Bool abAnyCreature = False)
    If _BroodRefused(akCreature, "CreatureStruggleKey")   ; S431
        Return ""
    EndIf
    String k = _CreatureAnimKey(akCreature)
    If k == "" && abAllowNoAnim
        k = _CreatureNoAnimKey(akCreature)
        ; S458 creature: in the downed lane every creature without a Baka struggle animation gets the animation-free
        ; struggle (its callers then ask for a scene the pair can use)
        If k == "" && abAnyCreature && akCreature != PlayerRef && _IsCreatureActor(akCreature)
            k = "NoAnim_Creature"
        EndIf
    EndIf
    Return k
EndFunction

; S458 creature: may this creature act on this downed victim? Its Baka struggle animation; or, without one, a scene the active
; framework has for the pair while the creature is in the fight (it downed the victim, or is hostile to them). "" = no.
String Function _DownedCreatureKey(Actor akCreature, Actor akVictim, Actor akThreat)
    String k = _CreatureStruggleKey(akCreature, True, True)
    If k == "" || StringUtil.Find(k, "NoAnim_") != 0
        Return k
    EndIf
    If akCreature != akThreat && !akCreature.IsHostileToActor(akVictim)
        Return ""
    EndIf
    If !_CreatureSceneExists(akCreature, akVictim)
        Return ""
    EndIf
    Return k
EndFunction

; S458 creature: does the creature framework have a scene for this creature and victim? The same lookups that start the scenes
; (SexLab's creature animation search, OStim's scene search). An answer for a pair is kept 60 s. True when it cannot tell.
Bool Function _CreatureSceneExists(Actor akCreature, Actor akVictim)
    If !akCreature || !akVictim
        Return False
    EndIf
    Float now = Utility.GetCurrentRealTime()
    Float at = StorageUtil.GetFloatValue(akCreature, "SNBaka.SceneCheckAt", -999.0)
    If StorageUtil.GetFormValue(akCreature, "SNBaka.SceneCheckFor") == akVictim && at <= now && now - at < 60.0
        Return StorageUtil.GetIntValue(akCreature, "SNBaka.SceneCheck", 1) == 1
    EndIf
    Actor[] pair = new Actor[2]
    pair[0] = akCreature
    pair[1] = akVictim
    Int backend = _ResolveSexBackend(iCreatureBackend)
    Bool has = True
    String via = "no known framework - assumed"
    If backend == 1
        has = SkyrimNet_BakaSL.HasCreatureScene(pair)
        via = "SexLab"
    ElseIf backend == 2
        has = OLibrary.GetRandomSceneSuperloadCSV(pair, SceneTagBlacklist = "idle") != "" || OLibrary.GetRandomScene(pair) != ""
        via = "OStim"
    EndIf
    StorageUtil.SetFormValue(akCreature, "SNBaka.SceneCheckFor", akVictim)
    StorageUtil.SetFloatValue(akCreature, "SNBaka.SceneCheckAt", now)
    StorageUtil.SetIntValue(akCreature, "SNBaka.SceneCheck", has as Int)
    Debug.Trace("[SNBaka] creature scene check (" + via + "): " + akCreature.GetDisplayName() + " with " + akVictim.GetDisplayName() + " -> " + has + " -- S458 creature")
    Return has
EndFunction

; S458 creature (user: "those that don't either play an empty QTE struggle with no animation, or just go straight to a scene"):
; the empty struggle for the player - the creature is calmed and held where it stands, the player stays down, the struggle
; game runs with no animation (with the struggle game off: the hold, then iCreatureSuccessPct). True = the creature won.
Bool Function _PlayerStruggleAnimless(Actor akCreature, Actor akVictim)
    Debug.Trace("[SNBaka] creature struggle without animation: " + akCreature.GetDisplayName() + " holds " + akVictim.GetDisplayName() + " down (struggle game " + bResistEnabled + ") -- S458 creature")
    _PacifyActor(akCreature, True)
    _HoldActorAI(akCreature, True)
    Bool won = False
    If bResistEnabled
        _bQTEDefeated = False
        Bool escaped = _PollResist(akCreature, akVictim, fCreatureStruggleDuration, "", "", "", "")
        won = _bQTEDefeated && !escaped
        _bQTEDefeated = False
    ElseIf !_WaitOrAbort(akCreature, akVictim, fCreatureStruggleDuration)
        won = Utility.RandomInt(1, 100) <= iCreatureSuccessPct
    EndIf
    _HoldActorAI(akCreature, False)
    _PacifyActor(akCreature, False)
    If !won
        _PostEscapeGrace(akVictim)
    EndIf
    Debug.Trace("[SNBaka] creature struggle without animation: " + akCreature.GetDisplayName() + " won " + won + " -- S458 creature")
    Return won
EndFunction

; [REV-177b / R-177d] ANIMLESS struggle: GENERIC fallback for scene-only
; creatures (NoAnim_<creature> placeholders). Same hold/duration/abort/roll rules
; as _PlayCreatureStruggleNPC, but NO _SetupPair repositioning and NO animation
; events — nobody teleports, no markers spawn; the creature is pacified + AI-held
; where it stands over the victim for fCreatureStruggleDuration, then the SAME
; escape roll (iCreatureSuccessPct) decides. Aborts (creature death, victim death,
; pair separated > 600 units — no anim events exist to signal the mid-hold breaks
; _HoldAnim relies on) count as escapes, same rule as the paired path. NPC
; VICTIMS ONLY (callers enforce). No group companions in this lane
; (_FindGroupCompanions matches on the real key only) — recorded honestly in S216.
Bool Function _PlayCreatureStruggleAnimless(Actor akCreature, Actor akVictim)
    _Log("[SNBaka] _PlayCreatureStruggleAnimless: " + akCreature.GetDisplayName() + " holds " + akVictim.GetDisplayName() + " in place (NoAnim fallback, R-177d)")
    _ProtectNearbyAllies(akVictim, akCreature, True, False)
    _PacifyActor(akCreature, True)
    _HoldActorAI(akCreature, True)
    Bool aborted = False
    Float held = 0.0
    While held < fCreatureStruggleDuration && !aborted
        Utility.Wait(0.5)
        held += 0.5
        If !akCreature || akCreature.IsDead() || !akVictim || akVictim.IsDead() || akCreature.GetDistance(akVictim) > 600.0
            aborted = True
        EndIf
    EndWhile
    Bool escaped = True
    If aborted
        _Log("[SNBaka] _PlayCreatureStruggleAnimless: aborted mid-hold (death/distance) -- counts as escaped")
    Else
        escaped = Utility.RandomInt(1, 100) > iCreatureSuccessPct
        _Log("[SNBaka] _PlayCreatureStruggleAnimless: struggle held " + fCreatureStruggleDuration + "s, escaped=" + escaped)
    EndIf
    _HoldActorAI(akCreature, False)
    _ProtectNearbyAllies(akVictim, akCreature, False, False)
    If escaped
        _PostEscapeGrace(akVictim)
    EndIf
    Return escaped
EndFunction

; Group escalation (2v1/3v1): finds up to (iCreatureGroupMaxSize - 1) OTHER actors of the SAME
; creature type as akAnchor, near akVictim, to join the scene. akAnchor works as the anchor whether it
; just WON its own 1v1 struggle or was simply the single candidate _TryCreatureEscalateOnDowned found
; for a victim already downed by plain combat (no struggle happened) -- either way, this only asks
; "who else of its kind is nearby to join", which is the same question regardless of how the anchor
; itself got here.
; One scan (not separate "try 3, try 2, try 1" passes) collecting whatever's available and capping at
; the max -- functionally the same "biggest available group, gracefully smaller if not" result without
; wastefully re-scanning per size tier. Plus a single cross-cell supplement (same FindClosestActorFromRef
; technique used everywhere else this blind spot shows up) if the same-cell sweep didn't fill both
; slots -- confirmed in testing that group scenes never formed at all, always landing on the same-cell-
; only limitation this function originally shipped with (dungeon dens are almost always split across
; linked cells, same as every other search in this file that had to learn this the hard way).
; Papyrus array sizes must be compile-time literals (no "new Actor[count]") -- always returns a fixed
; 2-slot array, unused slots left None, instead of a dynamically-sized result. Callers check each slot.
Actor[] Function _FindGroupCompanions(Actor akAnchor, Actor akVictim)
    Actor[] slots = new Actor[2]
    Int wanted = iCreatureGroupMaxSize - 1
    If wanted <= 0 || !akAnchor || !akVictim
        Return slots
    EndIf
    String animKey = _CreatureAnimKey(akAnchor)
    Int count = 0
    ; LOADED-AREA enumeration (po3 Papyrus Extender), same as _TryCreatureEscalateOnDowned's scan and
    ; for the same confirmed reason: cell sweeps miss packmates registered in linked cells, which is
    ; why every group scene came out 1v1. Every same-type creature logs its rejection reason so the
    ; log always explains why a group did or didn't form.
    If animKey != ""
        Actor[] loaded = PO3_SKSEFunctions.GetActorsByProcessingLevel(0)
        Int n = loaded.Length
        Int i = 0
        While i < n && count < wanted && count < 2
            Actor a = loaded[i]
            If a && a != akAnchor && a != akVictim && a != slots[0] && !a.IsDead() && _CreatureAnimKey(a) == animKey
                ; !_HasLiveCombatTarget: same rule the ANCHOR gets ("don't pull it out of a real
                ; fight"); a target that's downed/dead doesn't count as a real fight anymore.
                If _BroodRefused(a, "FindGroupCompanions")   ; S431
                    ; traced there
                ElseIf IsActorLocked(a)
                    _Log("[SNBaka] _FindGroupCompanions: skipping " + a.GetDisplayName() + " — locked (mid-interaction)")
                ElseIf _IsDownedAny(a)
                    _Log("[SNBaka] _FindGroupCompanions: skipping " + a.GetDisplayName() + " — downed")
                ElseIf _HasLiveCombatTarget(a)
                    _Log("[SNBaka] _FindGroupCompanions: skipping " + a.GetDisplayName() + " — still fighting " + a.GetCombatTarget().GetDisplayName())
                ElseIf a.GetDistance(akVictim) > 1500.0
                    _Log("[SNBaka] _FindGroupCompanions: skipping " + a.GetDisplayName() + " — too far (" + a.GetDistance(akVictim) + ")")
                Else
                    slots[count] = a
                    _Log("[SNBaka] _FindGroupCompanions: found companion " + a.GetDisplayName())
                    count += 1
                EndIf
            EndIf
            i += 1
        EndWhile
    EndIf
    _Log("[SNBaka] _FindGroupCompanions: " + count + " companion(s) found (wanted " + wanted + ", key=" + animKey + ")")
    Return slots
EndFunction

; Setup/teardown for a GROUP companion (not the anchor -- that already gets the full _SetupPair
; treatment). Same ghost/restrained/dontmove/AI-hold profile so it can't wander off, get hurt, or
; interfere, but no positioning: OStim/SexLab's own scene engine places every actor once handed a
; scene ID that actually supports this many participants.
Function _PrepGroupCompanion(Actor a, Bool abPrep)
    If !a
        Return
    EndIf
    If abPrep
        a.StopCombat()
        a.StopCombatAlarm()
        SNBakaUI.SetNoCollision(a, True)
        a.SetGhost(True)
        _HoldActorAI(a, True)
        a.SetRestrained(True)
        a.SetDontMove(True)
        _Log("[SNBaka] _PrepGroupCompanion: prepped " + a.GetDisplayName())
    Else
        a.SetRestrained(False)
        a.SetDontMove(False)
        a.SetGhost(False)
        SNBakaUI.SetNoCollision(a, False)
        _HoldActorAI(a, False)
        a.EvaluatePackage()
        _Log("[SNBaka] _PrepGroupCompanion: released " + a.GetDisplayName())
    EndIf
EndFunction

; The engine: play the creature-matched paired anim, decide the outcome, then start the creature sex
; scene on the chosen backend. PC victim -> QTE; NPC -> iCreatureSuccessPct roll either way (downed or not).
; A hit puts an actor back in combat, which aborts the paired anim (existing _ShouldAbort) AND blocks
; the scene below — so getting hit frees the victim and resumes the fight.
Function _DoCreatureEscalation(Actor akCreature, Actor akVictim, Bool abDeD = False)
    _Log("[SNBaka] _DoCreatureEscalation ENTER: creature=" + akCreature + " victim=" + akVictim)
    If !bCreatureEscalation || !akCreature || !akVictim
        _Log("[SNBaka] CreatureEscalate: blocked — escOff/none (esc=" + bCreatureEscalation + ")")
        Return
    EndIf
    ; REV-146a Task 2: child boundary - creature lane.
    If _ChildBoundaryRefused(akCreature, akVictim, "DoCreatureEscalation")
        Return
    EndIf
    If _BroodRefused(akVictim, "DoCreatureEscalation victim")   ; S431: nor is brood ever the target
        Return
    EndIf
    ; REV-144 4.2: central player-target policy consulted ALONGSIDE the creature-specific
    ; bCreatureOnPlayer toggle (AND -- the toggle stays live; the policy blankets the module).
    If akVictim == PlayerRef && (!bCreatureOnPlayer || (!abDeD && !_PlayerTargetAdmitted(akCreature, akVictim, "CreatureEscalate")))   ; S458 creature: DeD's lane skips the policy
        _Log("[SNBaka] CreatureEscalate: blocked — player victim, bCreatureOnPlayer OFF or REV-144 policy OFF")
        Return
    EndIf
    Bool vFemale = _SexOf(akVictim) == 1
    ; iCreatureVictimSex: 0 = Both (allow all), 1 = Female only, 2 = Male only (same scheme as iTargetSex).
    If (iCreatureVictimSex == 1 && !vFemale) || (iCreatureVictimSex == 2 && vFemale)
        _Log("[SNBaka] CreatureEscalate: blocked — victim sex not allowed by MCM (iCreatureVictimSex=" + iCreatureVictimSex + " victimFemale=" + vFemale + ")")
        Return
    EndIf
    ; S458 creature: on a downed victim (the player too) every creature without a Baka struggle animation has the
    ; animation-free struggle - when a scene exists for the pair (below)
    Bool vDown = _IsDownedAny(akVictim)
    String base = _CreatureStruggleKey(akCreature, akVictim != PlayerRef || vDown, vDown)
    Bool noAnim = base != "" && _CreatureAnimKey(akCreature) == ""
    If base == ""
        _Log("[SNBaka] CreatureEscalate: blocked — no creature anim key (and no NoAnim fallback, or player victim) for " + akCreature.GetDisplayName())
        Return
    EndIf
    If noAnim && !_CreatureSceneExists(akCreature, akVictim)
        Debug.Trace("[SNBaka] CreatureEscalate: " + akCreature.GetDisplayName() + " has no struggle animation and no scene with " + akVictim.GetDisplayName() + " - it does not act -- S458 creature")
        Return
    EndIf
    ; Mid-sex-scene actors are untouchable for paired animations — OStim/SexLab threads from ANY mod
    ; (our own Locked flag only marks ours). Same explicit spec as IsEligible's twin check.
    If IsInSexAnimation(akVictim) || IsInSexAnimation(akCreature)
        _Log("[SNBaka] CreatureEscalate: blocked — a participant is mid sex scene (" + akCreature.GetDisplayName() + " -> " + akVictim.GetDisplayName() + ")")
        Return
    EndIf
    Bool downed = _IsDownedAny(akVictim)
    If !downed && !bCreatureCombatAllowed
        _Log("[SNBaka] CreatureEscalate: blocked — victim not downed and mid-combat escalation disabled")
        Return
    EndIf
    If IsActorLocked(akCreature) || IsActorLocked(akVictim)
        _Log("[SNBaka] CreatureEscalate: blocked — actor already locked (creature=" + IsActorLocked(akCreature) + " victim=" + IsActorLocked(akVictim) + ")")
        Return
    EndIf
    If !LockBoth(akCreature, akVictim)
        _Log("[SNBaka] CreatureEscalate: blocked — LockBoth failed")
        Return
    EndIf
    ; Only now, with the pairing actually committed (every rejection gate above already passed), clear
    ; the Acheron hold/OnGround so the creature anim can position the victim properly. Used to happen in
    ; the CALLER (_TryCreatureEscalateOnDowned) before any of these gates ran, which meant a candidate
    ; rejected by one of them (wrong sex, no anim key, already locked, etc.) still had their downed state
    ; silently wiped for nothing — neither still tracked as down nor actually recovered/stood up.
    ; USER-SPEC (the OSimpleDefeat pattern, extended to struggles): a downed victim is NOT lifted out
    ; of Acheron for the pin/QTE — they stay defeated straight through grab -> struggle -> scene ->
    ; re-down, one unbroken protection. Acheron's defeat is the one state that never leaked; every
    ; rescue-to-animate variant opened the exact window enemies kept aggroing through. Acheron lifts
    ; ONLY when the victim genuinely stands — QTE win / HelpUp / the get-up key — each already wrapped
    ; in the mercy grace (fEscapeGraceDuration) against spawn-kills. The paired anim events drive the
    ; graph over the down pose directly; not-downed victims (mid-combat grapples) are unaffected.
    _ProtectVictimTargeting(akVictim)
    StorageUtil.SetIntValue(akVictim, "SNBaka.OnGround", 0)
    _Log("[SNBaka] CreatureEscalate(" + akVictim.GetDisplayName() + "): locked + starting anim, base=" + base + " downed=" + downed)
    RecordAnimation(akVictim, "CreatureEscalate", akCreature.GetDisplayName())
    _CueOngoing("baka_forced", \
        akCreature.GetDisplayName() + " pins " + akVictim.GetDisplayName() + " down and forces itself on them.", \
        akCreature, akVictim)
    PlayPanicSound(akVictim)
    _StartTears(akVictim)

    ; 2-stage pair: creature plays the _A02 events, the human victim plays _A01. Co-located base
    ; (offset key = a1[0]); tune per creature in SNBaka_Offsets.ini since sizes differ.
    String[] a1 = new String[2]
    String[] a2 = new String[2]
    a1[0] = base + "_S01_A02"
    a1[1] = base + "_S02_A02"
    a2[0] = base + "_S01_A01"
    a2[1] = base + "_S02_A01"

    Bool succeed = False
    If akVictim == PlayerRef
        ; FREEZE BYSTANDERS for the whole QTE, not just the scene prep afterwards. The player victim
        ; isn't Acheron-pacified (native player lockdown — camera), so the OTHER giants re-aggroed the
        ; instant the rescue freed them and kept the combat flag live through the QTE — which then made
        ; the scene gate refuse, re-down, re-escalate: the reported infinite loop. Holding every nearby
        ; actor's AI is what actually eliminates combat toward the pair; the scene path re-holds
        ; idempotently, and every exit (scene end, no-scene, refusal) releases.
        _ProtectNearbyAllies(akVictim, akCreature, True, False)
        ; Real interactive QTE -- unchanged.
        _bQTEDefeated = False
        ; A dedicated, shorter stage timer here (not fSequenceStageTimer) — that 4.0s default is tuned
        ; for the 5-stage human Struggle sequence, where finishing out the current stage after a QTE
        ; resolves is a small fraction of the whole. This creature sequence only has 2 stages, so the
        ; same 4.0s trailing wait after the outcome is already known is most of the sequence's total
        ; length — confirmed in testing as a visible "still animating" hang after the QTE clearly ended.
        If noAnim
            succeed = _PlayerStruggleAnimless(akCreature, akVictim)   ; S458 creature: the struggle game, no animation
        Else
            PlayPairedSequence(akCreature, akVictim, 0.0, 0.0, 0.0, a1, a2, 1.5, True)
            succeed = _bQTEDefeated             ; creature won the QTE
            _bQTEDefeated = False
        EndIf
        If succeed
            ; USER-SPEC redesign (every hand-rolled protection kept losing to combat AI): the instant
            ; the QTE is lost, hand the victim STRAIGHT to Acheron — its native defeat is the one
            ; state that provably stops all targeting ("downed victims are never attacked"). The
            ; entire scene prep below now runs with the victim safely parked down; they're rescued
            ; back out at the last possible moment, directly into the scene.
            StorageUtil.SetFormValue(akVictim, "SNBaka.GroundWindowAggressor", akCreature)
            _DelegateDownToAcheron(akVictim)
            _Log("[SNBaka] CreatureEscalate(" + akVictim.GetDisplayName() + "): QTE lost — victim parked in Acheron for the prep window")
        EndIf
    Else
        ; NPC victim, downed or mid-combat: a REAL drawn-out struggle either way — _PlayCreatureStruggleNPC
        ; holds the pin pose fCreatureStruggleDuration seconds (MCM-tunable), THEN rolls
        ; iCreatureSuccessPct, THEN plays the break-free stage only on an actual escape. The
        ; already-downed case used to skip this for an instant roll + one ~1.5s stage — explicit
        ; feedback: "gets decided within seconds", hold the struggle 10-20s like the mid-combat case
        ; before deciding. Same roll odds as the old quick path (escaped = roll > pct ≡ succeed = roll <= pct).
        Bool escaped
        If noAnim
            ; [REV-177b / R-177d] scene-only creature: animless hold (no repositioning).
            escaped = _PlayCreatureStruggleAnimless(akCreature, akVictim)
        Else
            escaped = _PlayCreatureStruggleNPC(akCreature, akVictim, a1, a2)
        EndIf
        ; A TIED victim cannot break free — bound hands don't win struggles. The pin plays out the
        ; same, but the outcome is always a claim (this was the one path that could "suddenly free"
        ; a tied prisoner: winning an escape roll they physically shouldn't be able to attempt).
        If escaped && StorageUtil.GetIntValue(akVictim, "SNBaka.Tied", 0) == 1
            _Log("[SNBaka] CreatureEscalate(" + akVictim.GetDisplayName() + "): escape roll won but victim is TIED — bound victims cannot break free, treating as claimed")
            escaped = False
        EndIf
        succeed = !escaped
    EndIf

    ; Establish the anti-re-aggro relationship (same fix as the bandit re-aggro bug) as soon as we know
    ; the outcome, regardless of whether a scene actually starts right away.
    If succeed
        ; Re-calm the WINNER in the same beat — _CleanupPair (inside the paired sequence that just
        ; ended) restored its aggression, and the scene path's own re-pacify is seconds away. That gap
        ; is exactly when "the giant that escalated on me attacked me while going to OStim" (confirmed
        ; report). Idempotent with the scene path's later call; every no-scene exit re-downs the victim
        ; with GroundWindowAggressor tracked, so recovery restores the creature's aggression properly.
        _PacifyActor(akCreature, True)
        If _DDActive()   ; S400: DeD Defeat holds the down - no ally link (the creature is calmed by the bond above)
            Debug.Trace("[SNBaka][DOWNED] no ally link for " + akCreature.GetDisplayName() + " -> " + akVictim.GetDisplayName() + ": DeD Defeat holds the down -- S400")
        Else
            _AllyLink(akCreature, akVictim)   ; S397
            If akVictim != PlayerRef
                _AllyLink(akVictim, akCreature)
            EndIf
        EndIf
        _StampDefeatGrace(akVictim)
        Utility.Wait(0.3)
    EndIf

    ; CRE-3: the creature STRUGGLE (above) can bring a victim down mid-combat, but the creature SEX only
    ; waits for the fight to clear when the victim is the PLAYER (same gate as human Escalate) -- the
    ; player has their own agency in an ongoing fight, so starting a scene on them mid-chaos is the one
    ; case actually worth holding off on. An NPC victim (e.g. Joylie) gets claimed the instant the
    ; creature wins, exactly like the falmer case that already worked this way -- explicit call: don't
    ; leave her tracked-down-and-waiting through however long the rest of the fight takes just because
    ; OTHER combatants are still swinging at each other nearby. If the scene starts into active combat
    ; and something hits either participant, the existing mid-scene abort (_HasLiveCombatTarget below)
    ; already force-stops it cleanly -- that's the accepted tradeoff for not waiting.
    If succeed && akVictim == PlayerRef
        ; Victim is parked in Acheron (QTE-loss delegate above) — give the pack a beat to natively
        ; disengage from the downed body BEFORE judging whether combat blocks the scene. Trimmed from
        ; 3.0s: post-QTE pacing read as "very long to decide next steps" (confirmed feedback), and the
        ; park means a slightly-early judgment just re-tries rather than exposing anyone.
        Utility.Wait(1.5)
    EndIf
    Bool combatGateBlocks = akVictim == PlayerRef && _CombatNear(akVictim, fCombatOverRadius)
    _Log("[SNBaka] CreatureEscalate(" + akVictim.GetDisplayName() + "): outcome succeed=" + succeed + " combatGateBlocks=" + combatGateBlocks + " sceneAllowed=" + bCreatureSceneAllowed)
    If succeed && !combatGateBlocks && bCreatureSceneAllowed
        ; PlayPairedSequence's own cleanup (CleanupPair) already un-pacified the creature and gave its
        ; aggression back the moment the struggle ended -- only re-pacify it (which is what actually
        ; calls StopCombat, only on the creature) NOW, immediately before actually claiming the victim
        ; for a scene, not the instant the struggle resolved. Confirmed real bug from testing ("draugr
        ; stuck" mid-fight, generalizes to every creature type since this code path is shared): pacifying
        ; unconditionally on any win left the creature frozen -- unable to fight ANYONE, not just the
        ; victim -- for however long it took the victim's OWN recovery cycle to happen to un-pacify it
        ; as a side effect, whenever the fight wasn't actually over yet (the "NO scene" branch below).
        ; That could be a long, open-ended wait in an active multi-enemy fight. _ForceRecover/Acheron's
        ; _Recover un-pacify whatever's tracked as SNBaka.GroundWindowAggressor on real recovery, so this
        ; still gets undone properly once the scene (and thus the victim's hold) actually ends.
        _PacifyActor(akCreature, True)
        ; FREEZE BYSTANDERS FIRST, before anything else on the scene path -- this used to run only
        ; AFTER _StartSexScene returned, which left the whole prep window (group scan, companion prep,
        ; OStim thread spin-up) open for a nearby enemy to re-aggro and hit the victim. Confirmed real
        ; CRASH from testing: a second falmer re-aggroed the player exactly in that window, re-downing
        ; them WHILE OStim was starting its thread -- OStim is unstable with a player actor entering
        ; combat mid-start. Holding every nearby actor's AI before the prep even begins closes the
        ; window at its source.
        _ProtectNearbyAllies(akVictim, akCreature, True, False)
        ; Group size decided HERE, only once we know we actually need a scene -- a struggle that fails
        ; or a combat-not-clear outcome above never wastes this scan. Papyrus array sizes must be
        ; compile-time literals, so build one of exactly three fixed shapes instead of a dynamic size.
        Actor[] companions = _FindGroupCompanions(akCreature, akVictim)
        Actor comp1 = companions[0]
        Actor comp2 = companions[1]
        If comp1
            _PrepGroupCompanion(comp1, True)
        EndIf
        If comp2
            _PrepGroupCompanion(comp2, True)
        EndIf
        ; LAST-MOMENT re-check, after the prep and with bystanders held: did combat re-flare on the
        ; victim during the gap between the outcome trace above and here? The AI-hold above can't stop
        ; a hit that already landed mid-prep (or an actor outside the hold's reach), and starting the
        ; OStim thread anyway in that state is the confirmed crash. Bail to the same "leave them
        ; downed" outcome the combat-gate branch below already uses -- the retry pipeline picks the
        ; victim up again once things settle.
        If _HasLiveCombatTarget(akVictim) || (akVictim == PlayerRef && _CombatNear(akVictim, fCombatOverRadius))
            _Log("[SNBaka] CreatureEscalate(" + akVictim.GetDisplayName() + "): combat re-flared during scene prep — aborting scene start, leaving victim downed")
            _ProtectNearbyAllies(akVictim, akCreature, False)
            If comp1
                _PrepGroupCompanion(comp1, False)
            EndIf
            If comp2
                _PrepGroupCompanion(comp2, False)
            EndIf
            StorageUtil.SetFormValue(akVictim, "SNBaka.GroundWindowAggressor", akCreature)
            _DelegateDownToAcheron(akVictim)
            UnlockBoth(akCreature, akVictim)
            Return
        EndIf
        Actor[] sexActors
        If comp1 && comp2
            sexActors = new Actor[4]
            sexActors[2] = comp1
            sexActors[3] = comp2
        ElseIf comp1
            sexActors = new Actor[3]
            sexActors[2] = comp1
        Else
            sexActors = new Actor[2]
        EndIf
        sexActors[0] = akCreature
        sexActors[1] = akVictim
        ; GROUP-SIZE FALLBACK (explicit spec: "first 3 creatures, if not found 2, then 1"): animation
        ; packs often ship PAIR scenes for a creature type but nothing bigger — confirmed live with
        ; rieklings: the 4-actor pick found nothing, the scene was refused, and the retry pipeline
        ; re-grabbed the same victims every ~20s forever. Shrink until a scene exists.
        ; [REV-161 PR#2 fold (3) - Oldcustard credit, by-concept] GROUP-FALLBACK
        ; BACKEND GATE: resolve the backend first -- the raw iCreatureBackend == 2
        ; test never ran the shrink on the default 0 (auto -> OStim), so the
        ; 4->3->2 fallback + the permanent-gap backoff were dead code on auto.
        If _ResolveSexBackend(iCreatureBackend) == 2
            String pickTest = _PickOStimScene(sexActors, "aggressive")
            While pickTest == "" && sexActors.Length > 2
                Actor droppedComp
                If sexActors.Length == 4
                    droppedComp = comp2
                    comp2 = None
                    sexActors = new Actor[3]
                    sexActors[2] = comp1
                Else
                    droppedComp = comp1
                    comp1 = None
                    sexActors = new Actor[2]
                EndIf
                sexActors[0] = akCreature
                sexActors[1] = akVictim
                If droppedComp
                    _PrepGroupCompanion(droppedComp, False)
                EndIf
                _Log("[SNBaka] CreatureEscalate(" + akVictim.GetDisplayName() + "): no animation at that group size — retrying with " + sexActors.Length + " actors")
                pickTest = _PickOStimScene(sexActors, "aggressive")
            EndWhile
            If pickTest == ""
                ; Not even a PAIR animation exists for this creature type — a permanent content gap.
                ; Unwind like the refused-scene branch AND back this victim's pipeline off hard, or the
                ; grab->refuse->re-down loop hammers them every throttle window (the riekling report).
                _Log("[SNBaka] CreatureEscalate(" + akVictim.GetDisplayName() + "): NO OStim animation exists even for a pair with " + akCreature.GetDisplayName() + " — unwinding, 5-minute creature backoff for this victim")
                StorageUtil.SetFloatValue(akVictim, "SNBaka.LastCreatureAttemptRT", Utility.GetCurrentRealTime() + 300.0)
                _ProtectNearbyAllies(akVictim, akCreature, False)
                If comp1
                    _PrepGroupCompanion(comp1, False)
                EndIf
                Debug.SendAnimationEvent(akCreature, "staggerStart")
                Utility.Wait(0.3)
                Debug.SendAnimationEvent(akCreature, "IdleForceDefaultState")
                akCreature.EvaluatePackage()
                akVictim.SetGhost(False)
                StorageUtil.SetFormValue(akVictim, "SNBaka.GroundWindowAggressor", akCreature)
                _DelegateDownToAcheron(akVictim)
                UnlockBoth(akCreature, akVictim)
                Return
            EndIf
        EndIf
        ; The VICTIM is untouchable for the scene's whole duration, same rule as the struggle phase
        ; (_SetupPair) and the human scene path (_EscalationCleanup): the aggressor's own faction
        ; allies won't kill its prey — a stray ally hit whiffs instead of staggering the animation or
        ; feeding OStim a combat transition mid-thread. The CREATURE stays hittable on purpose: a
        ; genuine hit on IT (a rescuer interceding) is what's allowed to break the scene below.
        akVictim.SetGhost(True)
        ; Ghost stops the hits LANDING, but attackers still kept swinging at her for the whole scene
        ; (confirmed report). Acheron's pacify makes combat IGNORE her outright ("ignoring & ignored
        ; by combat" per its API) — they drop her as a target instead of whiffing forever. Scene-scoped:
        ; released right after the wait loop; the post-scene re-down (DefeatActor) re-pacifies her
        ; through Acheron's own defeat state anyway.
        _ProtectVictimTargeting(akVictim)
        ; PLAYER scenes: let the animation graph + control restore from the paired QTE finish settling
        ; before OStim builds its player thread. Confirmed CTD (11:15:03 crash log): OStim's AlignMenu
        ; dereferenced a null thread during scene start exactly 1s after CleanupPair re-enabled player
        ; controls — an OStim-internal race we can only starve, not fix. The final combat CTD guard
        ; inside _StartSexScene runs AFTER this wait, so nothing sneaks past it during the pause.
        If akVictim == PlayerRef
            Utility.Wait(1.0)   ; trimmed from 2.0 — the park makes scene-start state far more stable than the AlignMenu-crash era
        EndIf
        ; The PLAYER stays Acheron-defeated straight through the scene (OSimpleDefeat pattern —
        ; confirmed working live: 'BillyyGiantStandingService-4' ran with victimStillDowned=TRUE).
        ; A defeated NPC is a different story: OStim REJECTS them at thread start (confirmed live:
        ; Joylie's thread got 'actors array was None' and died within the same second — the giant
        ; just walked off). NPCs get the KEEP-PACIFIED rescue instead: the defeat ends, Acheron's
        ; pacify carries over seamlessly (RescueActor abRelease=false), zero targetable gap.
        If akVictim != PlayerRef && _IsDownedAny(akVictim)
            _ClearAcheronHold(akVictim, True, True)
            Utility.Wait(0.3)
        EndIf
        ; The SCENE ACTORS themselves get Acheron's two-way pacify for the scene's duration —
        ; "aggressors mid-animation must be pacified against ANYONE" (confirmed report: the giant on
        ; Claudia acquired the freshly-liberated Joylie as a combat target mid-scene, which tripped
        ; the abort rule and killed the animation). Ignoring & ignored: they can't acquire targets and
        ; nobody targets them. Released right after the wait loop. Known trade-off, per explicit
        ; direction: intercession-by-hit won't break a creature scene anymore (a pacified creature
        ; never re-targets its attacker, so the abort rule can't see the fight).
        _ScenePacifyOn(akCreature)   ; S343: through the downed-state layer
        If comp1
            _ScenePacifyOn(comp1)
        EndIf
        If comp2
            _ScenePacifyOn(comp2)
        EndIf
        _Log("[SNBaka] CreatureEscalate(" + akVictim.GetDisplayName() + "): STARTING creature sex scene (backend=" + iCreatureBackend + ", group size=" + sexActors.Length + ", victimStillDowned=" + _IsDownedAny(akVictim) + ")")
        ; Narrative parity for NPC victims (confirmed feedback: "for other npcs, llm do not get as many
        ; cues as with the player... sometimes it's a bit lost"): the LLM heard the pin start but NOT
        ; that the claim actually proceeded to a scene. Same eventType the pin cue used. Sent only once
        ; the scene has really started (below) -- sent before, a refused scene still told the LLM it
        ; happened. [REV-177 item 5 - Oldcustard credit, issue #2 / GS Poses fork PR fa1fcdb shape:
        ; truth standard of record -- no event before the fact.]
        Int stid = _StartSexScene(sexActors, akVictim, akCreature, "", "aggressive", iCreatureBackend)
        If stid < 0
            ; Scene never started (CTD-guard refusal or OStim failure). This return value used to be
            ; ignored: we fell into the wait loop for a scene that didn't exist and left the creature
            ; looping its pin animation FOREVER (confirmed 15:40:44 log — "REFUSED" then "entering wait
            ; loop"). Unwind like the combat-re-flare bail above, plus the explicit creature pose
            ; liberation the escape branch uses (IdleForceDefaultState alone doesn't reliably break a
            ; creature out of a paired pose). The victim stays Acheron-pacified into the re-down, so
            ; there's no targetable gap; ghost comes off because downed = vanilla mortality by design.
            _Log("[SNBaka] CreatureEscalate(" + akVictim.GetDisplayName() + "): scene never started (tid=" + stid + ") — unwinding, victim re-downed, creature pose reset")
            _ProtectNearbyAllies(akVictim, akCreature, False)
            If comp1
                _PrepGroupCompanion(comp1, False)
            EndIf
            If comp2
                _PrepGroupCompanion(comp2, False)
            EndIf
            Debug.SendAnimationEvent(akCreature, "staggerStart")
            Utility.Wait(0.3)
            Debug.SendAnimationEvent(akCreature, "IdleForceDefaultState")
            akCreature.EvaluatePackage()
            akVictim.SetGhost(False)
            StorageUtil.SetFormValue(akVictim, "SNBaka.GroundWindowAggressor", akCreature)
            _DelegateDownToAcheron(akVictim)
            UnlockBoth(akCreature, akVictim)
            Return
        EndIf
        ; [REV-177 item 5 - Oldcustard credit: the claims event now fires AFTER the
        ; refuse-guard above -- only a scene that actually started gets narrated.]
        SkyrimNetApi.RegisterEvent("baka_forced", \
            akCreature.GetDisplayName() + " overpowers the helpless " + akVictim.GetDisplayName() + " completely and claims them right there on the ground.", \
            akCreature, akVictim)
        _Log("[SNBaka] CreatureEscalate(" + akVictim.GetDisplayName() + "): _StartSexScene returned, entering wait loop")
        ; Wait for the scene to actually END before touching anything — this used to fall straight
        ; through to UnlockBoth the instant the scene was merely KICKED OFF, releasing the lock while
        ; OStim/SexLab was still mid-animation (the same "two systems fighting over one actor mid-scene"
        ; hazard _EscalationCleanup's own wait exists to avoid, on the human Escalate path).
        Utility.Wait(2.0)
        Int waited = 0
        Bool sceneCut = False
        ; Force-stop only when a REAL fight reaches the creature -- same refined rule as _ShouldAbort
        ; and the human scene path: combat STATE alone (its own faction alarm reacting to an ally
        ; attacking this very victim) doesn't count; only a live, non-downed combat target OTHER than
        ; the scene's own victim does -- that's what a genuine interceding hit produces (the creature's
        ; target switches to whoever hit it). A falmer does not kill another falmer's prey; an
        ; adventurer attacking the falmer very much still breaks the scene. The victim side isn't
        ; checked at all: they're ghosted above, nothing can land on them.
        While IsInSexAnimation(akVictim) && waited < 900 && !sceneCut   ; 15min hard cap, same as the human path
            Actor crT = akCreature.GetCombatTarget()
            If akCreature.IsInCombat() && crT && crT != akVictim && !crT.IsDead() && !crT.IsDisabled() && !_IsDownedAny(crT)
                _Log("[SNBaka] CreatureEscalate: " + akCreature.GetDisplayName() + " is in a real fight against " + crT.GetDisplayName() + " mid-scene — force-stopping")
                _StopSexScene(akVictim)
                sceneCut = True
            Else
                Utility.Wait(1.0)
                waited += 1
            EndIf
        EndWhile
        ; [L2 — docs\MALE_VICTIM_L2_TREATASSEX.md] Scene-end rollback, creature path: the creature
        ; escalation funnels through the same SkyrimNet_BakaSL.StartScene choke point, so the same
        ; TreatAsFemale override may be pending on akVictim here. Same flag-gated no-op on female
        ; scenes; same self-healing if a rollback is ever missed.
        SkyrimNet_BakaSL.ClearVictimOverride(akVictim)
        _ProtectNearbyAllies(akVictim, akCreature, False)
        ; End the scene-scoped two-way pacify on the scene actors (mirrors the PacifyActor calls at
        ; scene start). The aggressor's ONE-WAY pacify (_PacifyActor: aggression 0) stays until the
        ; victim's recovery un-pacifies the tracked threat, same as always.
        _ScenePacifyOff(akCreature)   ; S343: through the downed-state layer
        If comp1
            _ScenePacifyOff(comp1)
        EndIf
        If comp2
            _ScenePacifyOff(comp2)
        EndIf
        ; Scene over: hold the ghost a few MERCY seconds more before dropping it (no spawn-kills the
        ; frame the protection ends), THEN release the scene-scoped pacify. The downed state that
        ; follows has no protection of its own by design -- vanilla mortality.
        _PostEscapeGrace(akVictim)   ; also ends the scene-scoped pacify; the re-down below re-pacifies via DefeatActor
        If comp1
            _PrepGroupCompanion(comp1, False)
        EndIf
        If comp2
            _PrepGroupCompanion(comp2, False)
        EndIf
        ; RE-DOWN after the creature scene, same as the human Escalate flow's _EscalationCleanup —
        ; missing here entirely before, which is why a victim just stood back up the moment a creature
        ; scene ended, with the creature possibly still standing right there and nothing checking for it.
        ; Re-track the creature as the aggressor for the renewed down cycle (GetCombatTarget() would find
        ; nothing, combat's long since stopped).
        If akVictim && !akVictim.IsDisabled()
            ; Clean graph reset BEFORE the re-down — OStim's own post-scene reset is async, and the
            ; expression addons fight the skeleton at this exact moment (OSED's broken node cleanup,
            ; see the error storm in the log). DefeatActor's collapse starting from a dirty graph is
            ; the intermittent "did not animate correctly after the scene" (frozen/odd pose instead
            ; of a collapse). Reset first, give the graph a beat, THEN hand them down.
            Debug.SendAnimationEvent(akVictim, "IdleForceDefaultState")
            Utility.Wait(0.5)
            StorageUtil.SetFormValue(akVictim, "SNBaka.GroundWindowAggressor", akCreature)
            _DelegateDownToAcheron(akVictim)
            ; POSE ENFORCEMENT: the delegate is async, and a graph fresh out of OStim regularly eats
            ; the native collapse — "defeated but just standing there, not moving" (confirmed report,
            ; still occurring after the pre-delegate reset alone). Give the defeat a beat to land,
            ; then force the vanilla bleedout pose; redundant when the native collapse took.
            If akVictim != PlayerRef
                Utility.Wait(1.5)
                If !akVictim.IsDead()
                    ; Respect a stored down pose (a TIED victim goes back into the captured pose,
                    ; not generic bleedout) — falls back to vanilla bleedout when none is stored.
                    String rdPose = StorageUtil.GetStringValue(akVictim, "SNBaka.DownPose", "")
                    If rdPose == ""
                        rdPose = "BleedoutStart"
                    EndIf
                    Debug.SendAnimationEvent(akVictim, rdPose)
                    _Log("[SNBaka] post-scene re-down: pose '" + rdPose + "' enforced on " + akVictim.GetDisplayName())
                EndIf
            EndIf
        EndIf
    Else
        _Log("[SNBaka] CreatureEscalate(" + akVictim.GetDisplayName() + "): NO scene — succeed/combat gate failed (see outcome line above)")
        _ProtectNearbyAllies(akVictim, akCreature, False)   ; QTE-phase bystander hold ends here on the no-scene path
        ; Struggle WON but the fight's still on: leave her DOWNED (Acheron) so a beast can finish once
        ; combat ends, instead of starting sex mid-combat. If she escaped (not succeed), normal outcome.
        ; Applies to the player too now — skipping it there was the exact bug that let a struggled-down
        ; PC just stand back up mid-combat instead of staying tracked as downed.
        If succeed
            StorageUtil.SetFormValue(akVictim, "SNBaka.GroundWindowAggressor", akCreature)
            _DelegateDownToAcheron(akVictim)
        Else
            ; Victim BROKE FREE — winning the struggle is a genuine LIBERATION for everyone (updated
            ; spec: "Joylie won and she should have been liberated from all states and be free to
            ; attack back, and the giant should aggro her again after a few seconds"). Lift Acheron,
            ; end the one-way pacify, clear the tracked aggressor; the mercy ghost (_PostEscapeGrace,
            ; already run inside the struggle/QTE helper) covers the first seconds, then hostility
            ; resumes naturally — the aggressor's aggression came back in _CleanupPair, so the fight
            ; is back on shortly after the grace.
            If downed && _IsDownedAny(akVictim)
                _ClearAcheronHold(akVictim)
            EndIf
            ; [REV-177 item 2 - Oldcustard credit, issue #2 / GS Poses fork PR f0698a3
            ; (fold-regression class: the piece was in the PR but lost in the fold)]
            ; A DOWNED victim's struggle cleanup ran _ReassertDownedProtection (still
            ; Acheron-held at that point) -- restrain + DontMove + AI hold. Release them
            ; like _ForceRecover does, or the freed victim plays her walk cycle stuck in
            ; place forever (confirmed: Jordis/Mjoll after escaping downed chaurus
            ; struggles; DontMove persists in the save). ALREADY-BROKEN SAVES keep the
            ; frozen state (no migration by design) -- the MCM panic button remains the
            ; documented workaround for saves already carrying the stuck flag.
            If akVictim != PlayerRef
                akVictim.SetRestrained(False)
                akVictim.SetDontMove(False)
                _HoldActorAI(akVictim, False)
            EndIf
            _PacifyActor(akVictim, False)
            ; Revert every "lover"-rank anti-re-aggro link touching this victim — the current pair's
            ; AND stale ones left by past cycles (they were never reverted anywhere, so past victims
            ; stayed permanently non-hostile to their aggressors: part of why the liberated Joylie
            ; stood there doing nothing, and why the giant she broke free from attacked nobody).
            _ClearAggressorBonds(akVictim)
            StorageUtil.SetFormValue(akVictim, "SNBaka.GroundWindowAggressor", None)
            akVictim.EvaluatePackage()
            ; Narrative parity: without this the LLM never learned an NPC broke free — it last heard
            ; "X pins Y down" and then silence (the "it's a bit lost" report). baka_release is the
            ; existing freed-victim eventType (HelpUp/Release use it).
            SkyrimNetApi.RegisterEvent("baka_release", \
                akVictim.GetDisplayName() + " breaks free of " + akCreature.GetDisplayName() + "'s grip and struggles back to their feet — shaken, but free and ready to fight.", \
                akVictim, akCreature)
            ; [REV-177 item 6 (minor) - Oldcustard credit, GS Poses fork PR fa1fcdb
            ; shape: escape-cue overwrite.] The live "pins ... cannot get away" scene
            ; cue (same per-aggressor ID, 25s TTL) stays live after baka_release
            ; otherwise -- for ~10s the LLM sees both. Overwrite the SAME event ID
            ; with a short break-free cue so there is no dual-cue window.
            SkyrimNetApi.RegisterShortLivedEvent("baka_scene_" + akCreature.GetFormID(), "baka_release", \
                akVictim.GetDisplayName() + " has broken free of " + akCreature.GetDisplayName() + " and is no longer held.", \
                "", 10000, akVictim, akCreature)
            _Log("[SNBaka] CreatureEscalate(" + akVictim.GetDisplayName() + "): victim broke free — fully liberated, fight may resume after the grace window")
            ; Creature LOST the struggle (victim broke free) -- explicitly make sure it's actually back
            ; on its feet and free to act, rather than just trusting PlayPairedSequence's own _CleanupPair
            ; reset to have fully taken. Belt-and-suspenders for the exact "falmer fell and got stuck"
            ; symptom reported in testing: it's the aggressor here, nothing else in this whole flow ever
            ; checks on IT specifically once it's lost, unlike the victim (who gets _DelegateDownToAcheron/
            ; Acheron's own recovery loop either way).
            ; A short beat first, per explicit feedback: firing this the SAME instant the victim's own
            ; concurrent _CleanupPair is still resolving (both threads unwind right on top of each other)
            ; is exactly the kind of race a stray stagger from still-active nearby combat can land in.
            ; Let things settle for a beat before re-asserting the pose (trimmed from 3.0s — "after
            ; winning ending, it's too long, 2 seconds are plenty" — combined with the mercy grace
            ; this keeps the whole win exit around the requested 2s).
            Utility.Wait(1.0)
            _HoldActorAI(akCreature, False)
            ; IdleForceDefaultState alone still left some creatures visibly stuck in the paired
            ; sequence's final frame (confirmed still happening in testing) -- staggerStart is the
            ; same trick _DefeatGroundWindow already relies on to force a real animation-state
            ; transition out of a held pose (see its "Stand Back" branch above), so borrow it here
            ; too instead of trusting the idle reset alone to break the graph out of it.
            Debug.SendAnimationEvent(akCreature, "staggerStart")
            Utility.Wait(0.3)
            Debug.SendAnimationEvent(akCreature, "IdleForceDefaultState")
            akCreature.EvaluatePackage()
            _Log("[SNBaka] CreatureEscalate(" + akVictim.GetDisplayName() + "): " + akCreature.GetDisplayName() + " lost the struggle -- explicit liberation (stagger + AI released, pose reset)")
        EndIf
        ; [REV-161 PR#2 fold (4) - Oldcustard credit, by-concept] ESCAPE NOT
        ; OVERPOWERED: the overpowered cue used to fire unconditionally after
        ; the If/Else, so a victim who BROKE FREE also got "X overpowered Y" --
        ; the escape branch already emits baka_release. Gate the overpowered
        ; beat on the creature actually winning the struggle.
        If succeed
            _CueResistOutcome("baka_forced", akCreature, akVictim)
        EndIf
    EndIf
    UnlockBoth(akCreature, akVictim)
EndFunction

; Player trigger: aim the interact power at a BEAST and it escalates on the nearest valid victim.
; Returns True if akCreature was a supported creature (i.e. we handled the power press), so the
; effect script knows to stop and not fall through to the normal interact menu.
Bool Function TryCreatureEscalateFromPower(Actor akCreature)
    ; [REV-177b / R-177d] NoAnim fallback accepted here; NPC-victim-only is enforced
    ; inside _DoCreatureEscalation (player victims with a placeholder key are refused there).
    If !bCreatureEscalation || !akCreature || _CreatureStruggleKey(akCreature, True) == ""
        Return False
    EndIf
    ; S369 Y6 (user: "No valid victim near Beggar." whenever the DeD menu was opened - a pet creature at the player's
    ; heels was the target): a follower / pet creature is never routed to creature escalation by the power, and with no
    ; victim near the power falls through to the menu instead of a dead end.
    If akCreature.IsPlayerTeammate()
        Debug.Trace("[SNBaka][PANEL] power on " + akCreature.GetDisplayName() + ": a follower / pet creature - the menu, not creature escalation -- S369 Y6")
        Return False
    EndIf
    Actor victim = _FindCreatureVictim(akCreature)
    If !victim
        Debug.Trace("[SNBaka][PANEL] power on " + akCreature.GetDisplayName() + ": no valid victim near - the menu instead -- S369 Y6")
        Return False
    EndIf
    _DoCreatureEscalation(akCreature, victim)
    Return True
EndFunction

; Mod-event hook from Downed SkyrimNet (Acheron path): the player just went down in combat — give a
; nearby beast the chance to pounce, since creatures have no LLM brain to choose CreatureEscalate.
; Queued (AcheronIntegration/Downed_SkyrimNet FormListAdd the fresh victim to SNBaka.CreaturePounceQueue
; before sending this event) rather than hardcoded to PlayerRef, so an NPC victim gets the same chance
; for a nearby beast to pounce that the player does — same queue-drain pattern as OnDownRequest.
Event OnTryCreatureOnDowned(String eventName, String strArg, Float numArg, Form sender)
    _Log("[SNBaka] OnTryCreatureOnDowned fired (bCreatureEscalation=" + bCreatureEscalation + " bCreatureOnPlayer=" + bCreatureOnPlayer + " strArg=" + strArg + ")")
    Int cnt = StorageUtil.FormListCount(PlayerRef, "SNBaka.CreaturePounceQueue")
    Int i = 0
    While i < cnt
        Actor v = StorageUtil.FormListGet(PlayerRef, "SNBaka.CreaturePounceQueue", i) as Actor
        If v
            _TryCreatureEscalateOnDowned(v, strArg == "ded")   ; S458 creature: DeD Defeat's offer
            StorageUtil.FormListRemove(PlayerRef, "SNBaka.CreaturePetOK", v, True)   ; S386: the permission is for this try only
        EndIf
        i += 1
    EndWhile
    StorageUtil.FormListClear(PlayerRef, "SNBaka.CreaturePounceQueue")
EndEvent

; Passive creature initiator: a human is DOWN — if the creature opt-in is on, a supported creature is
; nearby, and the chance roll passes, it takes the opportunity. Clears an Acheron bleedout first so the
; paired creature animation positions correctly.
; Combat-gated up front now (see _CombatNear check below) -- confirmed in testing that letting the
; struggle happen mid-combat and only gating the SEX portion on _CombatNear (in _DoCreatureEscalation)
; wasn't just a pacing issue: starting the OStim scene right as combat state is still settling crashed
; the game inside OStim's own AlignMenu code (null actor alignment). Waiting for combat to actually clear
; before even attempting the struggle gives the engine breathing room before OStim's thread is touched.
; The retry mechanisms already in place (Baka's own re-trigger, Acheron's periodic re-roll) mean this
; just quietly waits and tries again later instead of failing outright.
Function _TryCreatureEscalateOnDowned(Actor akVictim, Bool abDeD = False)
    _Log("[SNBaka] _TryCreatureEscalateOnDowned ENTER: victim=" + akVictim + " escOn=" + bCreatureEscalation + " onPlayer=" + bCreatureOnPlayer + " ded=" + abDeD)
    If !bCreatureEscalation
        _Log("[SNBaka] creature: master switch (bCreatureEscalation) is OFF — enable it in the MCM")
        Return
    EndIf
    If !akVictim || akVictim.IsDead() || IsActorLocked(akVictim)
        _Log("[SNBaka] creature: victim none/dead/locked (locked=" + IsActorLocked(akVictim) + ")")
        Return
    EndIf
    ; REV-146a Task 2: child boundary - creature on-downed lane.
    If _ChildBoundaryRefused(None, akVictim, "CreatureOnDowned")
        Return
    EndIf
    ; SNBaka.Locked (checked above) covers scenes WE started, but a victim can be in an OStim/SexLab
    ; scene some other mod started (never Locked by us) -- explicit spec: a downed actor mid-scene is
    ; never a pounce candidate, whoever owns the scene.
    If IsInSexAnimation(akVictim)
        _Log("[SNBaka] creature: victim is in a sex scene — never a pounce candidate mid-scene")
        Return
    EndIf
    ; REV-144 4.2: central player-target policy blankets the creature pounce lane too;
    ; the aggressor is not resolved at this scan stage, so the initiator slot is None
    ; (any NPC/creature source -- the function only exempts the player as initiator).
    ; S458 creature (ruling: "Defeat lane skips it"): DeD Defeat's own offer does not ask "NPCs May Target You" - a human
    ; victor does not need it either. Can Target the Player still decides.
    If akVictim == PlayerRef && (!bCreatureOnPlayer || (!abDeD && !_PlayerTargetAdmitted(None, akVictim, "CreatureOnDowned")))
        _Log("[SNBaka] creature: player victim but bCreatureOnPlayer is OFF (or REV-144 policy OFF)")
        Return
    EndIf
    If abDeD && akVictim == PlayerRef
        Debug.Trace("[SNBaka] creature: DeD Defeat's offer on the player - NPCs May Target You is not asked -- S458 creature")
    EndIf
    If !_IsDownedAny(akVictim)
        _Log("[SNBaka] creature: victim not downed (OnGround=" + StorageUtil.GetIntValue(akVictim, "SNBaka.OnGround", 0) + " bleeding=" + akVictim.IsBleedingOut() + " acheronHeld=" + StorageUtil.GetIntValue(akVictim, "SNAcheron.Held", 0) + ")")
        Return
    EndIf
    ; Confirmed real bug from testing: a struggle grabbing someone WHILE they're still mid down-transition
    ; (the bleedout/collapse animation hasn't settled) can break the animation state and leave them stuck
    ; perpetually "downing". SNAcheron.FreshDownRT is the shared stamp Acheron's own _CueDowned/
    ; Downed_SkyrimNet.RunConsequence set at the exact moment of a genuinely fresh down (0.0 default if
    ; Acheron isn't installed or this is a pure Baka-native down, which trivially passes this check).
    Float sinceFreshDown = Utility.GetCurrentRealTime() - StorageUtil.GetFloatValue(akVictim, "SNBaka.FreshDownRT", 0.0)   ; S359: stamped on DeD_Downed
    If sinceFreshDown < fFreshDownGraceDuration
        _Log("[SNBaka] creature: blocked — " + akVictim.GetDisplayName() + " only " + sinceFreshDown + "s since fresh down, need " + fFreshDownGraceDuration + "s to settle first")
        Return
    EndIf
    ; NOTE: deliberately NOT checking _InDefeatGrace here. That grace window exists to stop a fresh
    ; mid-combat on-hit spam from chaining a second struggle onto the first with zero breathing room
    ; (see OnCreatureHitFollower) -- it is NOT meant to also block the separate, explicitly-requested
    ; "once on the ground, still fair game to nearby proximity actors" behavior this function provides.
    ; Confirmed in testing: applying it here silently ate every downed re-consideration attempt for
    ; the whole 100s window right after a fresh takedown, exactly when a downed victim should still be
    ; up for grabs.
    ; Only the VICTIM's own live combat state gates the struggle attempt now -- an unrelated fight
    ; happening elsewhere in the cell used to block this outright (_CombatNear scanned the whole cell
    ; out to 3000 units), which meant a creature standing right next to an already-downed, defenseless
    ; victim could never even consider her while allies were still busy with a DIFFERENT enemy nearby.
    ; The actual OStim-mid-combat crash this was guarding against is a SCENE-START hazard, not a
    ; struggle hazard -- that gate still exists further down (see the _CombatNear call before
    ; _StartSexScene). The chosen candidate's own combat state is re-checked once "best" is found below.
    If _HasLiveCombatTarget(akVictim)
        _Log("[SNBaka] creature: blocked — " + akVictim.GetDisplayName() + " still has a live combat target, waiting for it to clear before even attempting")
        Return
    EndIf
    ; A beat between attempts — confirmed in testing that a "succeed but combat still near" outcome
    ; re-downs the victim, which immediately re-fires this same event with zero delay, chaining a second
    ; full struggle QTE onto the first with no breathing room at all. This throttles ANY re-entry
    ; (initial pounce, the "loop" re-check, or this kind of immediate re-trigger) to once per few seconds.
    Float now = Utility.GetCurrentRealTime()
    Float lastAttempt = StorageUtil.GetFloatValue(akVictim, "SNBaka.LastCreatureAttemptRT", 0.0)
    If _RTStampStale(lastAttempt, now)      ; [REV-161 PR#2 fold (1)] pre-relaunch stamp = expired
        lastAttempt = 0.0
    EndIf
    If (now - lastAttempt) < 3.0
        _Log("[SNBaka] creature: skipped — only " + (now - lastAttempt) + "s since last attempt, need 3.0s")
        Return
    EndIf
    StorageUtil.SetFloatValue(akVictim, "SNBaka.LastCreatureAttemptRT", now)
    Actor best        = None
    Float bestDist    = 1500.0
    ; S386 (user ruling): one of the party's own creatures may take this chance only on an enemy of the party and with
    ; DeD Downed's "Your creatures act on beaten enemies" on - DeD Downed lists such victims in SNBaka.CreaturePetOK.
    ; Never on the player or a follower, never on a bystander.
    Bool petOK = akVictim != PlayerRef && !akVictim.IsPlayerTeammate() && StorageUtil.FormListFind(PlayerRef, "SNBaka.CreaturePetOK", akVictim) >= 0
    Debug.Trace("[SNBaka] creature: the party's own creatures " + petOK + " for " + akVictim.GetDisplayName() + " (True = allowed) -- S386")
    ; Fast path, Yamete Redux style: whoever/whatever downed this victim is already a known reference
    ; (SNBaka.GroundWindowAggressor, set at down-time) — check it directly with GetDistance() before
    ; falling back to the cell sweep below for a DIFFERENT creature that merely wandered up afterward.
    ; Used to lead with Game.FindClosestActorFromRef for cross-cell reach, but that proved unreliable
    ; in testing (same false negative that hit _AnyActorNear).
    Actor threat = StorageUtil.GetFormValue(akVictim, "SNBaka.GroundWindowAggressor") as Actor
    ; Distance check added here — this used to accept the tracked reference unconditionally regardless
    ; of how far away it actually was, letting a creature that had wandered far off still win the "best"
    ; slot (nothing else would beat its huge bestDist unless something closer also happened to be found).
    If threat && threat != akVictim && !threat.IsDead() && !_IsDownedAny(threat) && akVictim.GetDistance(threat) < bestDist
        _Log("[SNBaka] tracked threat: '" + threat.GetDisplayName() + "' key='" + _CreatureAnimKey(threat) + "' locked=" + IsActorLocked(threat) + " dist=" + akVictim.GetDistance(threat))
        ; Check _CreatureAnimKey FIRST, not _IsCreatureActor — Falmer and Draugr are creature-behaving
        ; races that Bethesda still tags with the ActorTypeNPC keyword (the same one every human uses),
        ; so _IsCreatureActor(falmer) reads False. _CreatureAnimKey matches by actual race name and isn't
        ; fooled by that; a race-name match here means it's a supported creature no matter what keyword
        ; it carries.
        If _DownedCreatureKey(threat, akVictim, threat) != ""   ; S458 creature
            If threat != PlayerRef && !IsActorLocked(threat) && (petOK || !threat.IsPlayerTeammate())
                best     = threat
                bestDist = akVictim.GetDistance(threat)
            EndIf
        EndIf
        ; A tracked HUMANOID here is deliberately NOT a blocker anymore -- see the witness-rule removal
        ; note on the sweep below.
    EndIf
    ; LOADED-AREA enumeration (po3 Papyrus Extender), not a single-cell sweep: dens and camps span
    ; linked cells, and the victim's own parent cell repeatedly turned up empty of creatures standing
    ; right next to them (confirmed 16:03 session: every player-victim scan logged "no supported
    ; creature near Claudia" while a falmer stood in grabbing range — it was registered in a different
    ; cell, and only Joylie's tracked-aggressor fast path ever found it). Processing level 0 = every
    ; AI-active actor currently loaded, no cell dependence. The old single-closest-actor cross-cell
    ; supplement is gone with it — it only ever sampled ONE actor, usually the other downed follower.
    Actor[] loaded = PO3_SKSEFunctions.GetActorsByProcessingLevel(0)
    Int total = loaded.Length
    Int i = 0
    While i < total
        Actor a = loaded[i]
        If a && a != akVictim && a != PlayerRef && !a.IsDead()
            String ck = _DownedCreatureKey(a, akVictim, threat)   ; S458 creature
            If ck != ""
                ; Log every nearby beast we recognise, so we can see what's around when testing.
                _Log("[SNBaka] nearby creature: '" + a.GetDisplayName() + "' key=" + ck + " inCombat=" + a.IsInCombat() + " locked=" + IsActorLocked(a) + " dist=" + a.GetDistance(akVictim))
                If !IsActorLocked(a) && a.GetDistance(akVictim) < bestDist && (petOK || !a.IsPlayerTeammate())
                    bestDist = a.GetDistance(akVictim)
                    best = a
                EndIf
            EndIf
            ; The humanoid-WITNESS rule that used to live here (any live, non-downed humanoid within
            ; 1500u blocked the attempt entirely) stays REMOVED per explicit spec — the MCM engagement
            ; chance is the only frequency throttle.
        EndIf
        i += 1
    EndWhile
    If !best
        _Log("[SNBaka] _TryCreatureEscalateOnDowned: no supported creature near " + akVictim.GetDisplayName())
        Return
    EndIf
    ; The candidate itself might still be genuinely mid-fight with someone else even though the victim
    ; (checked above) isn't -- don't pull it out of a real fight to do this.
    If _HasLiveCombatTarget(best)
        _Log("[SNBaka] _TryCreatureEscalateOnDowned: found " + best.GetDisplayName() + " but it's still actively fighting someone else")
        Return
    EndIf
    ; No success roll here anymore -- iCreatureSuccessPct is _DoCreatureEscalation's OWN roll (used for
    ; both the not-yet-downed struggle AND, now, the already-downed claim). Rolling a SEPARATE "does the
    ; creature even bother" gate here would double up with that AND with Acheron's own
    ; fCreatureEngageChance roll (the actual, correct throttle on how often this pipeline gets a shot at
    ; all) -- confirmed in testing as a victim left downed for a long time
    ; with nearby creatures repeatedly declining her purely on this redundant coin flip. A creature that
    ; actually finds and commits to an already-downed victim now always takes her, same as the guaranteed
    ; branch _DoCreatureEscalation already has for this exact case.
    ; The downed/hold state is cleared inside _DoCreatureEscalation itself, only once every one of its
    ; own gates (sex restriction, anim key, lock race, etc.) has actually passed — see its comment.
    ; LLM ESCALATION GATE (MCM opt-in): instead of committing automatically, describe the moment to
    ; SkyrimNet and let the LLM answer YES/NO from context (pacing, who's present, what just happened).
    ; Async: stash the pair, fire the prompt, continue in OnEscalationGateResponse. Fail-OPEN — an LLM
    ; outage or template failure behaves like the gate is off; it's advisory, not a kill-switch.
    If bLLMGateEscalation && abDeD
        Debug.Trace("[SNBaka] creature: DeD Defeat's offer skips the AI yes/no gate (" + best.GetDisplayName() + " -> " + akVictim.GetDisplayName() + ") -- S458 creature")
    EndIf
    If bLLMGateEscalation && !abDeD
        Float nowG = Utility.GetCurrentRealTime()
        If _bGatePending && (nowG - _fGateSentRT) < 30.0
            _Log("[SNBaka] _TryCreatureEscalateOnDowned: LLM gate already pending — skipping duplicate ask")
            Return
        EndIf
        _bGatePending = True
        _fGateSentRT  = nowG
        _gateCreature = best
        _gateVictim   = akVictim
        String ctx = "{\"creatureName\":\"" + best.GetDisplayName() + "\",\"victimName\":\"" + akVictim.GetDisplayName() + "\",\"maxRecentEvents\":20}"
        Int sent = SkyrimNetApi.SendCustomPromptToLLM("snbaka_escalation_gate", "", ctx, Self as Quest, "SkyrimNet_BakaIntegration", "OnEscalationGateResponse")
        _Log("[SNBaka] _TryCreatureEscalateOnDowned: LLM gate asked (" + best.GetDisplayName() + " -> " + akVictim.GetDisplayName() + "), sent=" + sent)
        If sent != 1
            _bGatePending = False
            _DoCreatureEscalation(best, akVictim)   ; couldn't even queue the ask — fail open
        EndIf
        Return
    EndIf
    _Log("[SNBaka] _TryCreatureEscalateOnDowned: " + best.GetDisplayName() + " attempts downed " + akVictim.GetDisplayName())
    _DoCreatureEscalation(best, akVictim, abDeD)
EndFunction

; SendCustomPromptToLLM callback for the escalation gate (snbaka_escalation_gate.prompt asks for a
; single-word YES/NO). success 1 = real answer; 0 = render/network failure, which fails OPEN.
Function OnEscalationGateResponse(String response, Int success)
    Actor c = _gateCreature
    Actor v = _gateVictim
    _gateCreature = None
    _gateVictim   = None
    _bGatePending = False
    If !c || !v
        Return
    EndIf
    Bool allow = True
    If success == 1
        allow = StringUtil.Find(response, "YES") >= 0 || StringUtil.Find(response, "Yes") >= 0 || StringUtil.Find(response, "yes") >= 0
        _Log("[SNBaka] OnEscalationGateResponse: LLM said '" + response + "' -> allow=" + allow)
    Else
        _Log("[SNBaka] OnEscalationGateResponse: gate errored ('" + response + "') — failing OPEN")
    EndIf
    If !allow
        ; A NO backs this victim's pipeline off ~30s (vs the usual 3s retry) so the same question isn't
        ; peppered at the LLM every engagement roll. Stamping the last-attempt clock into the future
        ; extends the existing throttle without a new key.
        StorageUtil.SetFloatValue(v, "SNBaka.LastCreatureAttemptRT", Utility.GetCurrentRealTime() + 27.0)
        Return
    EndIf
    ; The answer took real seconds — re-validate the moment before committing.
    If v.IsDead() || c.IsDead() || !_IsDownedAny(v) || IsActorLocked(c) || IsActorLocked(v)
        _Log("[SNBaka] OnEscalationGateResponse: situation changed while the LLM was thinking — dropping")
        Return
    EndIf
    _DoCreatureEscalation(c, v)
EndFunction

; Native hit-event hook (HitEventSink.cpp): a creature just landed a melee hit on a player-teammate
; (follower) OR the player themselves. Unlike _TryCreatureEscalateOnDowned, this fires straight off
; the hit -- no need for the victim to be downed first, which is the whole point (mid-combat
; escalation). Aggressor resolution differs by victim: a follower has real AI combat targeting, so
; GetCombatTarget() is reliable; the player doesn't necessarily, so SNBakaUI.GetLastHitAggressor asks
; the native side for the actual hit-event cause instead (cached at the exact moment it fired).
; AND-gated: bCreatureEscalateFollowersOnHit AND bCreatureCombatAllowed here, plus bCreatureOnPlayer
; when the victim is the player, then _DoCreatureEscalation's own master switch/sex filter/lock checks
; -- every one of them has to agree, turn any single one off and this never fires. The 3s throttle is
; shared with _TryCreatureEscalateOnDowned's own (same victim, same purpose: don't chain a second full
; struggle onto the first with zero breathing room).
Event OnCreatureHitFollower(string eventName, string strArg, float numArg, Form sender)
    _Log("[SNBaka] OnCreatureHitFollower ENTER: sender=" + sender + " followerToggle=" + bCreatureEscalateFollowersOnHit + " combatAllowed=" + bCreatureCombatAllowed)
    ; Unconditional, ahead of every gate below: this native event already fires synchronously on
    ; every physical hit landing on the player, regardless of whether the creature/on-hit-escalation
    ; feature itself is even enabled. Reused as the zero-lag "player was just struck" signal the
    ; in-combat grapple takedown's abort check (_ShouldAbort) depends on -- must stamp even when the
    ; rest of this handler is about to bail on an MCM toggle below.
    If sender as Actor == PlayerRef
        _fLastPlayerHitRT = Utility.GetCurrentRealTime()
    EndIf
    ; S385: someone outside the party arrives here only when DeD Downed's "Creatures grapple others mid-fight" is on
    ; (the Baka DLL's hit sink checks it); the followers' own toggle does not gate them
    Actor hit0 = sender as Actor
    Bool outsider = hit0 && hit0 != PlayerRef && !hit0.IsPlayerTeammate()
    If (!outsider && !bCreatureEscalateFollowersOnHit) || !bCreatureCombatAllowed
        _Log("[SNBaka] OnCreatureHitFollower: blocked — bCreatureEscalateFollowersOnHit or bCreatureCombatAllowed is off in MCM")
        Return
    EndIf
    If outsider
        Debug.Trace("[SNBaka] OnCreatureHitFollower: " + hit0.GetDisplayName() + " is outside the party - creature attackers only (creature.npcfight) -- S385")
    EndIf
    Actor victim = sender as Actor
    If !victim
        _Log("[SNBaka] OnCreatureHitFollower: blocked — sender wasn't an Actor")
        Return
    EndIf
    If victim.IsDead() || IsActorLocked(victim)
        _Log("[SNBaka] OnCreatureHitFollower: blocked — victim=" + victim.GetDisplayName() + " dead=" + victim.IsDead() + " locked=" + IsActorLocked(victim))
        Return
    EndIf
    If IsInSexAnimation(victim)
        _Log("[SNBaka] OnCreatureHitFollower: blocked — " + victim.GetDisplayName() + " is mid sex scene (any framework/any mod)")
        Return
    EndIf
    Bool victimIsPlayer = (victim == PlayerRef)
    ; REV-144 4.2: central policy consulted alongside the creature toggle; the aggressor
    ; is resolved later in this handler, so the initiator slot is None at this check.
    If victimIsPlayer && (!bCreatureOnPlayer || !_PlayerTargetAdmitted(None, victim, "CreatureHitFollower"))
        _Log("[SNBaka] OnCreatureHitFollower: blocked — player victim, bCreatureOnPlayer OFF or REV-144 policy OFF")
        Return
    EndIf
    If _InDefeatGrace(victim)
        _Log("[SNBaka] OnCreatureHitFollower: blocked — " + victim.GetDisplayName() + " is still in their post-defeat grace window")
        Return
    EndIf
    ; S381 AE2 (a tester's log: a struggle started on the blow that downed the player re-downed them as a Baka down, and
    ; one on the companion who fought on calmed the bandits - both times DeD's encounter never ran): while the player
    ; lies in a DeD party defeat, DeD decides what happens to the party
    If _DDActive() && DeDService.GetDownKind(PlayerRef) == "party"
        Debug.Trace("[SNBaka] OnCreatureHitFollower: blocked - the player lies in a party defeat, DeD decides (" + victim.GetDisplayName() + ") -- S381 AE2")
        Return
    EndIf
    ; GetCombatTarget() first for a follower (usually right, no native round-trip needed) but fall back
    ; to the native hit-cache either way -- confirmed in testing that a follower JUST released from a
    ; struggle/pairing can read a stale/empty GetCombatTarget() for a beat even though a fresh hit just
    ; landed (StopCombat()-heavy cleanup a moment earlier hadn't been re-acquired by AI yet). The native
    ; cache is ground truth from the actual hit event regardless of victim type.
    Actor aggressor = None
    ; S388 A4: someone outside the party is usually fighting a person (you) while the creature bites them - their combat
    ; target named the wrong attacker and the handler stopped with "no supported creature". For an outsider the last
    ; physical attacker (the hit that brought us here) comes first.
    If outsider
        aggressor = SNBakaUI.GetLastHitAggressor(victim)
        Debug.Trace("[SNBaka] OnCreatureHitFollower: outsider " + victim.GetDisplayName() + " - last attacker " + aggressor + " -- S388 A4")
    EndIf
    If !aggressor && !victimIsPlayer
        aggressor = victim.GetCombatTarget()
    EndIf
    If !aggressor
        aggressor = SNBakaUI.GetLastHitAggressor(victim)
    EndIf
    If !aggressor
        _Log("[SNBaka] OnCreatureHitFollower: blocked — could not resolve an aggressor for " + victim.GetDisplayName())
        Return
    EndIf
    If aggressor.IsDead()
        _Log("[SNBaka] OnCreatureHitFollower: blocked — aggressor=" + aggressor.GetDisplayName() + " is dead")
        Return
    EndIf
    ; Which pipeline handles this aggressor? A supported creature takes the creature path below; a
    ; HUMANOID takes the human on-hit path (own MCM toggle/chance, dispatches to the ordinary Struggle
    ; action); an unsupported creature type (horker, rabbit...) takes neither.
    String aggKey = _CreatureStruggleKey(aggressor, victim != PlayerRef)
    Bool humanPath = False
    If aggKey == "" && outsider   ; S385: never a humanoid's struggle on someone outside the party from this handler
        Debug.Trace("[SNBaka] OnCreatureHitFollower: blocked - " + aggressor.GetDisplayName() + " is no supported creature, and " + victim.GetDisplayName() + " is outside the party -- S385")
        Return
    EndIf
    If aggKey == ""
        If !bHumanEscalateOnHit || _IsCreatureActor(aggressor)
            _Log("[SNBaka] OnCreatureHitFollower: blocked — aggressor=" + aggressor.GetDisplayName() + " not a supported creature (humanOnHit=" + bHumanEscalateOnHit + " isCreature=" + _IsCreatureActor(aggressor) + ")")
            Return
        EndIf
        If _IsDownedAny(aggressor) || IsActorLocked(aggressor)
            _Log("[SNBaka] OnCreatureHitFollower: blocked — humanoid aggressor " + aggressor.GetDisplayName() + " is downed/locked")
            Return
        EndIf
        ; Friendly-fire guard, humanoid path only -- the native hit sink fires for ANY non-player
        ; aggressor, and the log shows followers landing stray hits on each other mid-melee (Joylie
        ; showing up as "aggressor" against Claudia). A creature reaching this handler is essentially
        ; always a real enemy; a humanoid needs the actual hostility check or allies would grapple
        ; each other off accidental hits.
        If !aggressor.IsHostileToActor(victim)
            _Log("[SNBaka] OnCreatureHitFollower: blocked — humanoid " + aggressor.GetDisplayName() + " is not hostile to " + victim.GetDisplayName() + " (stray/friendly hit)")
            Return
        EndIf
        humanPath = True
    EndIf
    ; Player + OStim-buggy-combat carve-out: OStim can crash if combat resettles while its own thread
    ; is running (confirmed via CrashLoggerSSE earlier), so for the player specifically, when OStim
    ; would be the resolved backend, don't even ATTEMPT the struggle while combat is still live for
    ; them -- wait for it to clear first. NPCs, and player+SexLab, keep the existing behavior: the
    ; struggle can start mid-combat, only the SCENE itself waits for combat to clear (_CombatNear
    ; before _StartSexScene). Creature-path only: a human struggle never chains straight into a scene
    ; (a lost struggle ends in the ground window; the scene needs a separate, already combat-gated
    ; Escalate), so there's no OStim thread at risk on that path.
    If !humanPath && victimIsPlayer && _ResolveSexBackend(iCreatureBackend) == 2 && _HasLiveCombatTarget(victim)
        _Log("[SNBaka] OnCreatureHitFollower: blocked — player + OStim backend, waiting for combat to clear first")
        Return
    EndIf
    ; Shared per-victim throttle across BOTH paths (same key), so a creature and a human can't chain
    ; grabs on the same victim back-to-back.
    Float now = Utility.GetCurrentRealTime()
    Float lastAttempt = StorageUtil.GetFloatValue(victim, "SNBaka.LastCreatureAttemptRT", 0.0)
    If _RTStampStale(lastAttempt, now)      ; [REV-161 PR#2 fold (1)] pre-relaunch stamp = expired
        lastAttempt = 0.0
    EndIf
    If (now - lastAttempt) < 3.0
        _Log("[SNBaka] OnCreatureHitFollower: blocked — only " + (now - lastAttempt) + "s since last attempt on " + victim.GetDisplayName() + ", need 3.0s")
        Return
    EndIf
    StorageUtil.SetFloatValue(victim, "SNBaka.LastCreatureAttemptRT", now)
    Int need = iCreatureHitEngageChance
    If humanPath
        need = iHumanHitEngageChance
    EndIf
    Int roll = Utility.RandomInt(1, 100)
    If roll > need
        _Log("[SNBaka] OnCreatureHitFollower: skipped by chance roll — rolled " + roll + ", need <= " + need + " (humanPath=" + humanPath + ")")
        Return
    EndIf
    If humanPath
        _Log("[SNBaka] OnCreatureHitFollower: humanoid " + aggressor.GetDisplayName() + " hit " + victim.GetDisplayName() + " -- attempting mid-combat Struggle (rolled " + roll + ")")
        ; The ordinary Struggle action: QTE for a player victim, timed roll for NPCs, ground window on
        ; a loss -- every existing Struggle gate (IsEligible: master switch, sex filter, player-target
        ; permission, locks) still applies and traces its own rejection if it blocks. abFromHit=True
        ; relaxes only IsEligible's attacker-in-combat gate, which would otherwise reject every on-hit
        ; attempt by definition (the attacker just landed a combat hit).
        Struggle_Execute(aggressor, victim, True)
    Else
        _Log("[SNBaka] OnCreatureHitFollower: " + aggressor.GetDisplayName() + " hit " + victim.GetDisplayName() + " -- attempting mid-combat escalation (rolled " + roll + ")")
        _DoCreatureEscalation(aggressor, victim)
    EndIf
EndEvent

; Nearest valid human near the creature: not a creature, alive, victim-sex allowed, player only if
; permitted, and (when combat escalation is off) already downed/bleeding out.
Actor Function _FindCreatureVictim(Actor akCreature)
    Cell c = akCreature.GetParentCell()
    If !c
        Return None
    EndIf
    Bool needDowned = !bCreatureCombatAllowed
    Actor best     = None
    Float bestDist = 99999.0
    Int total = c.GetNumRefs(62)
    Int i = 0
    While i < total
        Actor a = c.GetNthRef(i, 62) as Actor
        If a && a != akCreature && !a.IsDead() && _CreatureAnimKey(a) == ""
            Bool ok = True
            ; REV-144 4.2: the candidate scan consults the central policy alongside the
            ; creature toggle (the policy blankets every player-target admission site).
            If a == PlayerRef && (!bCreatureOnPlayer || !_PlayerTargetAdmitted(akCreature, a, "FindCreatureVictim"))
                ok = False
            EndIf
            If ok
                Bool female = _SexOf(a) == 1
                ; 0 = Both, 1 = Female only, 2 = Male only (same scheme as iTargetSex).
                If (iCreatureVictimSex == 1 && !female) || (iCreatureVictimSex == 2 && female)
                    ok = False
                EndIf
            EndIf
            If ok && needDowned
                If !_IsDownedAny(a)
                    ok = False
                EndIf
            EndIf
            If ok
                Float d = akCreature.GetDistance(a)
                If d < bestDist
                    bestDist = d
                    best = a
                EndIf
            EndIf
        EndIf
        i += 1
    EndWhile
    Return best
EndFunction

; ============================================================
; SOLO POSES (SNBaka_Pose) — single-actor, LLM-driven idle / gesture / submission
; ============================================================
; Play one anim event on an NPC and hold it (re-asserted each tick) for fSoloPoseDuration, ending
; early on combat or death. Mirrors the paired-hold approach but for a single actor, no positioning.
; bLockMove = SetDontMove (for kneel/grovel a bump shouldn't break). Never the player.
; cueDesc: confirmed live gap -- EVERY solo pose (Kneel/Dogeza/Meditate/.../Aroused/Drink/Food, 14 of
; the 15 total pose variants) funnels through this one function, and it never told SkyrimNet/the LLM
; anything -- pure animation, no narration, ever. An LLM only knows what it's told; a silent pose is
; invisible to it. Fixed once here instead of in each of the ~15 callers. "" (default) skips the cue
; for any future caller that genuinely wants a silent hold.
Function _PlaySoloHold(Actor ak, String animEvent, Bool bLockMove = False, String cueDesc = "")
    If !ak || ak == PlayerRef || ak.IsDead() || ak.IsInCombat()
        Return
    EndIf
    If cueDesc != ""
        SkyrimNetApi.RegisterEvent("baka_pose", cueDesc, ak, None)
    EndIf
    _HoldActorAI(ak, True)
    _PacifyActor(ak, True)
    ak.SetRestrained(True)
    If bLockMove
        ak.SetDontMove(True)
    EndIf
    Debug.SendAnimationEvent(ak, "IdleForceDefaultState")
    Utility.Wait(0.15)
    Float elapsed = 0.0
    Float tick    = 2.0
    Bool aborted  = False
    While elapsed < fSoloPoseDuration && !aborted
        Debug.SendAnimationEvent(ak, animEvent)              ; re-assert so nothing drifts them off it
        Float step = tick
        If elapsed + step > fSoloPoseDuration
            step = fSoloPoseDuration - elapsed
        EndIf
        ; _WaitOrAbort polls _ShouldAbort every 0.5s: death, disabled, combat (attacked), teleport, stop.
        aborted = _WaitOrAbort(ak, ak, step)
        elapsed += step
    EndWhile
    ; Cleanup ALWAYS runs (incl. on abort/death) so the actor is never left restrained/pacified/ghosted.
    ak.SetRestrained(False)
    If bLockMove
        ak.SetDontMove(False)
    EndIf
    _PacifyActor(ak, False)
    _HoldActorAI(ak, False)
    Debug.SendAnimationEvent(ak, "IdleForceDefaultState")
    ak.EvaluatePackage()
EndFunction

; --- SkyrimNet pose actions ---
; Split from the old single-YAML "Pose(poseName)" dispatcher into one action per pose (matching
; AnimationsGS's own per-pose YAML structure) so each can carry its OWN eligibilityRules instead of
; all 15 being forced to share one block -- e.g. gating Aroused behind an arousal check without
; touching Meditate. Each YAML's executionFunctionName points directly at one of these.
Function PoseKneel_Execute(Actor akInitiator)
    _Log("[SNBakaACT] PoseKneel ENTER")
    RecordAnimation(akInitiator, "PoseKneel", "")
    _PlaySoloHold(akInitiator, "Babo_Kneel", True, akInitiator.GetDisplayName() + " kneels.")
EndFunction

Function PoseDogeza_Execute(Actor akInitiator)
    _Log("[SNBakaACT] PoseDogeza ENTER")
    RecordAnimation(akInitiator, "PoseDogeza", "")
    _PlaySoloHold(akInitiator, "Babo_Dogeja", True, akInitiator.GetDisplayName() + " drops into a full grovelling bow, forehead to the floor.")
EndFunction

Function PoseMeditate_Execute(Actor akInitiator)
    _Log("[SNBakaACT] PoseMeditate ENTER")
    RecordAnimation(akInitiator, "PoseMeditate", "")
    _PlaySoloHold(akInitiator, "BaboMeditate", False, akInitiator.GetDisplayName() + " settles into a quiet, meditative pose.")
EndFunction

Function PoseCrouch_Execute(Actor akInitiator)
    _Log("[SNBakaACT] PoseCrouch ENTER")
    RecordAnimation(akInitiator, "PoseCrouch", "")
    _PlaySoloHold(akInitiator, "BaboCrouchM", False, akInitiator.GetDisplayName() + " crouches low.")
EndFunction

Function PoseSleep_Execute(Actor akInitiator)
    _Log("[SNBakaACT] PoseSleep ENTER")
    RecordAnimation(akInitiator, "PoseSleep", "")
    _PlaySoloHold(akInitiator, "BaboSleeponBedRoll", True, akInitiator.GetDisplayName() + " beds down to sleep.")
EndFunction

Function PoseScratchHead_Execute(Actor akInitiator)
    _Log("[SNBakaACT] PoseScratchHead ENTER")
    RecordAnimation(akInitiator, "PoseScratchHead", "")
    _PlaySoloHold(akInitiator, "BaboIdleScratchingHead", False, akInitiator.GetDisplayName() + " scratches at their head, looking unsure.")
EndFunction

Function PoseBraceArm_Execute(Actor akInitiator)
    _Log("[SNBakaACT] PoseBraceArm ENTER")
    RecordAnimation(akInitiator, "PoseBraceArm", "")
    _PlaySoloHold(akInitiator, "BaboIdleHoldon", False, akInitiator.GetDisplayName() + " braces an arm, tense and uneasy.")
EndFunction

Function PoseHandOnFace_Execute(Actor akInitiator)
    _Log("[SNBakaACT] PoseHandOnFace ENTER")
    RecordAnimation(akInitiator, "PoseHandOnFace", "")
    _PlaySoloHold(akInitiator, "BaboHandonFace", False, akInitiator.GetDisplayName() + " brings a hand to their face, overwhelmed.")
EndFunction

Function PoseHandOnChin_Execute(Actor akInitiator)
    _Log("[SNBakaACT] PoseHandOnChin ENTER")
    RecordAnimation(akInitiator, "PoseHandOnChin", "")
    _PlaySoloHold(akInitiator, "BaboHandonChin", False, akInitiator.GetDisplayName() + " rests a hand on their chin, thinking it over.")
EndFunction

Function PoseDrool_Execute(Actor akInitiator)
    _Log("[SNBakaACT] PoseDrool ENTER")
    RecordAnimation(akInitiator, "PoseDrool", "")
    _PlaySoloHold(akInitiator, "BaboDroolingFace", False, akInitiator.GetDisplayName() + " stares off, slack-jawed and dazed.")
EndFunction

Function PoseAutograph_Execute(Actor akInitiator)
    _Log("[SNBakaACT] PoseAutograph ENTER")
    RecordAnimation(akInitiator, "PoseAutograph", "")
    _PlaySoloHold(akInitiator, "BaboAutograph", False, akInitiator.GetDisplayName() + " mimes signing an autograph.")
EndFunction

Function PosePickpocket_Execute(Actor akInitiator)
    _Log("[SNBakaACT] PosePickpocket ENTER")
    RecordAnimation(akInitiator, "PosePickpocket", "")
    _PlaySoloHold(akInitiator, "BaboExPocketPullout", False, akInitiator.GetDisplayName() + " slips a hand toward a pocket or pouch.")
EndFunction

; Arousal idle — gendered clip (male/female variants), random of two.
Function PoseAroused_Execute(Actor akInitiator)
    _Log("[SNBakaACT] PoseAroused ENTER")
    RecordAnimation(akInitiator, "PoseAroused", "")
    String ev
    If _SexOf(akInitiator) == 1   ; female
        If Utility.RandomInt(1, 2) == 1
            ev = "BaboArousedFemale01"
        Else
            ev = "BaboArousedFemale02"
        EndIf
    Else
        If Utility.RandomInt(1, 2) == 1
            ev = "BaboArousedMale01"
        Else
            ev = "BaboArousedMale02"
        EndIf
    EndIf
    _PlaySoloHold(akInitiator, ev, False, akInitiator.GetDisplayName() + " shifts restlessly, visibly aroused.")
EndFunction

; Drink (female): normally just a drinking idle, but with iDrinkBlackoutChance% she drinks herself
; into a stupor and slumps unconscious — pacified + held, and a baka_opportunity cue invites a nearby
; malicious NPC's DrunkExploit / the player's power. (Blackout is a Start->Loop sequence, so it is sent
; ONCE and held without re-asserting — _PlaySoloHold's per-tick re-assert would restart the intro.)
Function PoseDrink_Execute(Actor akInitiator)
    _Log("[SNBakaACT] PoseDrink ENTER")
    If !akInitiator || akInitiator == PlayerRef || (!HasFemaleBody(akInitiator) && !_DirectorBodyOverride(akInitiator, akInitiator))   ; S468
        If akInitiator == PlayerRef && DeDService.DirectorDirected(akInitiator)
            Debug.Notification("Director: the Drink pose can't play on the player character.")
        EndIf
        Return
    EndIf
    RecordAnimation(akInitiator, "PoseDrink", "")
    If Utility.RandomInt(1, 100) <= iDrinkBlackoutChance
        SkyrimNetApi.RegisterEvent("baka_opportunity", \
            akInitiator.GetDisplayName() + " has drunk herself into a stupor and slumped down — helpless, defenseless and unaware.", \
            akInitiator, None)
        _HoldActorAI(akInitiator, True)
        _PacifyActor(akInitiator, True)
        akInitiator.SetRestrained(True)
        akInitiator.SetDontMove(True)
        Debug.SendAnimationEvent(akInitiator, "IdleForceDefaultState")
        Utility.Wait(0.15)
        ; REV-145 3.7: the drunk-state stamp of record (write at the blackout site,
        ; clear at the recovery leg below) -- the daemon drunk read rides this key.
        StorageUtil.SetIntValue(akInitiator, "SNBaka.DrunkBlackout", 1)
        Debug.SendAnimationEvent(akInitiator, "BaboDrinkBlackOut")   ; Start -> BlackOutLoop; held, not re-asserted
        _WaitOrAbort(akInitiator, akInitiator, fSoloPoseDuration)
        akInitiator.SetRestrained(False)
        akInitiator.SetDontMove(False)
        _PacifyActor(akInitiator, False)
        _HoldActorAI(akInitiator, False)
        Debug.SendAnimationEvent(akInitiator, "IdleForceDefaultState")
        StorageUtil.SetIntValue(akInitiator, "SNBaka.DrunkBlackout", 0)   ; REV-145 3.7: recovery leg clears the stamp
        akInitiator.EvaluatePackage()
    Else
        _PlaySoloHold(akInitiator, "BaboDrinkNormal", False, akInitiator.GetDisplayName() + " takes a drink.")
    EndIf
EndFunction

; Food (female): a reaction idle — eats anyway, or recoils in disgust (random). Pure flavor.
Function PoseFood_Execute(Actor akInitiator)
    _Log("[SNBakaACT] PoseFood ENTER")
    If !akInitiator || (!HasFemaleBody(akInitiator) && !_DirectorBodyOverride(akInitiator, akInitiator))   ; S468
        Return
    EndIf
    RecordAnimation(akInitiator, "PoseFood", "")
    String ev = "Babo_FoodEatAnyway"
    String desc = akInitiator.GetDisplayName() + " eats what's put in front of them despite themselves."
    If Utility.RandomInt(1, 2) == 2
        ev = "Babo_FoodDisgusting"
        desc = akInitiator.GetDisplayName() + " recoils from the food in disgust."
    EndIf
    _PlaySoloHold(akInitiator, ev, False, desc)
EndFunction

; ============================================================
; SPANK SYSTEM (merged from SkyrimNet_SlapDaButt)
; ============================================================

; ---- Tat fade timer ----
; Decorators live in SkyrimNet's runtime memory and are NOT saved with the game, so they
; must be re-asserted on every load. The quest's OnPlayerLoadGame never fires (Quest scripts
; don't receive it), so we re-register here from the persistent game-time heartbeat below as
; well as on first init. RegisterDecorator is idempotent, so re-calling is harmless.
; Mod-event listeners (RegisterForModEvent) do NOT persist across save/load and Setup()'s
; OnPlayerLoadGame doesn't fire on a Quest — so, like the decorators, they must be re-asserted from the
; persistent game-time self-heal (OnUpdateGameTime). Without this the creature hand-off (and AEL/menu
; events) silently stop working after the first reload. Idempotent, so re-calling is harmless.
Function _RegisterModEvents()
    _ostimTried = False   ; S381 AE10: the optional lookups run once more after each load
    _tearsTried = False
    RegisterForModEvent("DeD_DownedBounty",           "OnDeDBounty")       ; S384: the optional assault bounty
    RegisterForModEvent("DeD_DT_ApproachMethod",      "OnDTApproachMethod")       ; S485 (DT-6b): Dirty Talk's approach methods
    RegisterForModEvent("DeD_DT_ApproachMethodsAsk",  "OnDTApproachMethodsAsk")
    _DTRegisterMethods()
    RegisterForModEvent("DeD_SLHoldTick",             "OnSLHoldTick")      ; S470: the SexLab start hold's release
    RegisterForModEvent("DeD_Recovered",              "OnDeDRecovered")    ; S381 AE6: DeD ended a down
    RegisterForModEvent("DeD_Recovering",             "OnDeDRecovered")
    RegisterForModEvent("AEL_GameEnd",                "OnAELGameEnd")
    RegisterForModEvent("SNBaka_MenuChoice",          "OnSNBakaMenuChoice")
    RegisterForModEvent("SNBaka_TryCreatureOnDowned", "OnTryCreatureOnDowned")
    RegisterForModEvent("SNBaka_CreatureHitFollower", "OnCreatureHitFollower")
    RegisterForModEvent("SNBaka_DefeatedExecuted",       "OnDefeatedExecuted")
    RegisterForModEvent("DeD_Downed",                    "OnDeDDownedStamp")   ; S359: the creature fresh-down grace
    ; Mirrors SNAcheron.Present (set by the Acheron bridge) — lets Acheron's standalone install detect
    ; whether we're actually here to answer SNBaka_TryCreatureOnDowned before it bothers waiting on us.
    If PlayerRef
        StorageUtil.SetIntValue(PlayerRef, "SNBaka.Present", 1)
        _Log("[SNBaka] _RegisterModEvents: SNBaka.Present set to 1 on " + PlayerRef + " (readback=" + StorageUtil.GetIntValue(PlayerRef, "SNBaka.Present", -99) + ")")
    Else
        _Log("[SNBaka] _RegisterModEvents: PlayerRef is None -- SNBaka.Present NOT set this call")
    EndIf
    ; REV-63 detection + inflation triggers (see the DETECTION TRIGGERS section
    ; near the tail of this file). Registered unconditionally; every handler is
    ; presence- and toggle-gated, and registering for an event nobody sends is
    ; harmless (OCum/FHU/SexLab all optional — listeners idle, no error spam).
    ; S457: the cum and FHU events are registered by their own module hosts (DeD_CumHost / DeD_FHUHost). Baka keeps
    ; HookStageEnd and HookAnimationStart/End for its own strip sweep, hand-off claim and pacing.
    RegisterForModEvent("HookStageEnd",               "OnSLStageEnd")
    ; S457: the Framework's module surfaces (DeD_SelfTest.Run drives "baka" through this; DeD_MCM's framework switches)
    RegisterForModEvent("DeD_SelfTest",               "OnDeDSelfTest")
    RegisterForModEvent("DeD_ModuleSettings",         "OnDeDModuleSettings")
    RegisterForModEvent("DeD_ModuleActionFired",      "OnDeDModuleActionFired")   ; S457: a module's action -> the reaction lanes
    ; [REV-187 / Component 4] the DeDService.dll guard sink's strip-cycle callback
    RegisterForModEvent("dd_guard_strip",             "OnDDGuardStrip")
    ; REV-133c: HookAnimationEnd arm RETIRED (aftermath rider 2.5b).
    ; REV-149: HookAnimationStart + HookAnimationEnd RE-ARMED for the FHU v2
    ; entry-capture bracket (capture at AnimationStart, stash clear at
    ; AnimationEnd -- user-ruled mid-REV-149; distinct purpose from the retired
    ; aftermath arm, whose handler name is NOT reused).
    RegisterForModEvent("HookAnimationStart",         "OnSLAnimationStart")
    ; S347 (DeD Downed A4 leg 4b, spec 19.2): the encounter coordinator's turns
    RegisterForModEvent("DeD_DownedVictorJoin",       "OnDeDVictorJoin")
    RegisterForModEvent("DeD_DownedVictorTurn",       "OnDeDVictorTurn")
    _DeDPaceClear("a load", False)   ; S395: the engine keeps none of it across a load; the list goes too
    _AllySweepStale("a load")        ; S397
    ; S349 (DeD Downed A4 leg 4d, spec 8): a tie that ends in DeDService (its time, Free from restraints) unties here
    RegisterForModEvent("DeD_RestraintChanged",       "OnDeDRestraintChanged")
    ; S351 (DeD Downed spec 20): Baka's outcomes chosen by a victor (strip, tattoo, makeup, execute)
    RegisterForModEvent("DeD_DownedVictorAct",        "OnDeDVictorAct")
    ; S456: the Slave Auction's answer; the calm's end; FSM's freed event and the watch's own looks; the bio thread
    RegisterForModEvent("skyrimnet_SlaveAuction_CaptureResult", "OnSACaptureResult")
    RegisterForModEvent("SNBaka_SACalmEnd",           "OnSACalmEnd")
    RegisterForModEvent("fsm_SlaveFreed",             "OnFSMSlaveFreed")
    RegisterForModEvent("SNBaka_FSMLookSoon",         "OnFSMLookSoon")
    RegisterForModEvent("SNBaka_FSMBio",              "OnFSMBio")
    ; S374 (DeD Downed AA6 / 27.6): a third party interrupts an encounter (its scene stops); a companion acts on a
    ; beaten enemy
    RegisterForModEvent("DeD_EncounterInterrupted",   "OnDeDEncounterInterrupted")
    RegisterForModEvent("DeD_CompanionSpoils",        "OnDeDCompanionSpoils")
    ; S371: how a Simple Slavery auction ended (SSLV_MainScr.AuctionExit: PushForm(self), PushString(outcome))
    If Game.IsPluginInstalled("SimpleSlavery.esp")
        RegisterForModEvent("SSLV Exit",              "OnSSLVExit")
    EndIf
    RegisterForModEvent("HookAnimationEnd",           "OnSLAnimationEnd")
    _Log("[SNBaka] _RegisterModEvents: armed (the cum and FHU events live on their module hosts -- S457)")
EndFunction

; ============================================================
; MODULE LIFECYCLE SURFACE (REV-68, Phase B — §67 module contract of record)
; ============================================================
; The motherboard owns the arm/disarm/handshake sequence for the unified
; integration's modules. Under the Option-B amendment (fomod.md contract
; section): BakaSL is a recordless module and gets its handshake here (it
; registers nothing); the Acheron bridge KEEPS its quest Form + own esp (its raw
; down/release listeners at bridge L91-92 are a recorded deviation) and receives
; a presence-gated EnsureAlive() nudge — the bridge's own documented no-op when
; already ticking; GS Poses self-registers only its own INTERNAL events (not
; foreign events), so it gets a log-only presence probe. Armed from Setup()
; right after _RegisterModEvents() and re-asserted from the OnUpdateGameTime
; heartbeat — the same self-heal cadence that keeps the listeners alive across
; loads. Idempotent: safe to call as often as the listeners re-register.
Function _ArmModules()
    _Log("[SNBaka] module-arm: SexLab handshake — installed=" + SkyrimNet_BakaSL.Installed())
    ; REV-98b Amendment 3 (Option C, user-ruled 2026-10-12): presence and manager are DIFFERENT
    ; questions at DIFFERENT forms. Presence = the esp's 0x800 Downed worker quest resolving
    ; (un-cast probe via IsAcheronBridgeInstalled(), unchanged — 0x800 binds the Acheron
    ; consequence YAMLs and stays exactly as-is). Manager = the esp-attached manager script
    ; on QUST 0x801 (second script entry, 0 props, DNAM 11 start-game-enabled; attached since
    ; the REV-62 fold). REV-96's "manager has no esp host form" finding is WITHDRAWN
    ; (objectFormat-2 decode error; enumeration receipts in PROJECT_STATE §104); the old
    ; 0x800 cast here was a wrong-form cast — effectively a no-op. Retargeted to 0x801,
    ; EnsureAlive() is functional (the bridge's documented idempotent no-op when ticking).
    _Log("[SNBaka] module-arm: Acheron bridge retired (S353); DeD Downed owns downs when installed -- S354")
    _Log("[SNBaka] module-arm: GS Poses presence=" + _GSPresent())
    ; S457: the SlaveTats module arms on its own host (DeD_SlaveTatsHost)
    ; REV-74 rider 1 — motherboard service registry (first service: tattoo.picker). Hosts
    ; (this quest, the downed menu) presence-probe the registry and CALL the service; the
    ; module owns all logic. Entry-point services are presence-gated; hosts never contain
    ; guest logic (module-contract clause, recorded in fomod.md at ship).
    _RegisterService("tattoo.picker", DeDService.HasService("tattoo.picker"))   ; S457: the SlaveTats host registers it
    ; REV-103 S3: the pose.baka-half advertisement — the GS psc's T2 loops probe this
    ; before touching the 15 Baka-hosted pose actions (the 27-name dispatch guard).
    ; Present = unconditional True: the motherboard quest hosting this code IS the Baka
    ; half. Re-asserted every arm pass (Setup + heartbeat), same as every registry entry.
    _RegisterService("pose.baka-half", True)
    ; REV-105 S2: the busy-state advertisement — GS's _IsBusyElsewhere probes this
    ; before consulting the SNBaka.Locked/OnGround keys (era doc 5.2 S2: the key
    ; names stay the wire format — zero save migration; a contract over the existing
    ; soft reads, not a new interface). Present = unconditional True for the same
    ; reason as the pose entry: the motherboard hosting this code IS the Baka half
    ; that writes those keys. Re-asserted every arm pass (Setup + heartbeat).
    _RegisterService("busy.baka-half", True)
    ; S457 (module separation, ruling D5): Baka in DeDService's module registry. The cum state layer and the FHU
    ; decorators arm on their own module hosts now. The SNBaka.Svc keys above stay one release for older readers.
    Bool regOK = DeDService.RegisterModule("baka", Self, "pose.baka-half,busy.baka-half")
    Debug.Trace("[SNBaka] module registry: baka registered=" + regOK + " -- S457")
    _Log("[SNBaka] module-arm: arm pass complete")
EndFunction

; --- REV-74 rider 1: minimal service registry (register / probe / call) -------------------
; Contract-shaped and deliberately tiny — this is the mechanism, not a framework: a service
; id maps to a presence flag on this quest's StorageUtil namespace. The CALL leg stays a
; direct Papyrus call at the host site (the module's Globals); the registry answers only
; "is this service present right now?" so hosts never embed guest knowledge. Re-registered
; on every _ArmModules pass (Setup + heartbeat self-heal) — presence is never stale.
Function _RegisterService(String asServiceId, Bool abPresent)
    StorageUtil.SetIntValue(Self, "SNBaka.Svc." + asServiceId, abPresent as Int)
    _Log("[SNBaka] service-registry: '" + asServiceId + "' present=" + abPresent)
EndFunction

Bool Function _ProbeService(String asServiceId)
    Return StorageUtil.GetIntValue(Self, "SNBaka.Svc." + asServiceId, 0) == 1
EndFunction

; Disarm counterpart (REV-68), reserved by the module contract so later modules
; never grow ad-hoc teardown elsewhere. Advisory-only at this rev: no Phase-B
; module requires hard teardown (the bridge's registrations live and die with
; its own quest Form; BakaSL holds none). NOT wired into Setup()/heartbeat —
; call sites arrive with the first module that actually needs teardown (e.g. the
; MCM panic path in a later phase).
Function _DisarmModules()
    _Log("[SNBaka] module-disarm: advisory only at REV-68 (no module requires hard teardown)")
EndFunction

; Native hit sink (HitEventSink.cpp): a PHYSICAL hit landed on an Acheron-DEFEATED non-player actor.
; Vanilla-mortality spec for the helpless — a deliberate strike on a defeated body kills it. The kill
; is applied HERE (not natively) so the remaining protections still count: essential/protected actors
; survive (Actor.Kill respects the essential flag), and anyone locked in one of our interactions or a
; sex scene is exempt (their ghost normally stops the hit ever registering; belt and suspenders).
Event OnDefeatedExecuted(String eventName, String strArg, Float numArg, Form sender)
    Actor victim = sender as Actor
    If !victim || victim.IsDead() || victim == PlayerRef
        Return
    EndIf
    If IsActorLocked(victim) || IsInSexAnimation(victim)
        Return
    EndIf
    ; S386 (user ruling: "only baka downs should be seen as executions if DeD Downed isn't installed. Vanilla bleedouts
    ; should be left alone"): the hit sink forwards any weapon hit on a bleeding-out actor; only Baka's own ground
    ; window is an execution here. (With DeD Downed active the sink does not forward at all - DeD decides the blow.)
    If StorageUtil.GetIntValue(victim, "SNBaka.OnGround", 0) != 1
        Debug.Trace("[SNBaka] OnDefeatedExecuted: " + victim.GetDisplayName() + " is in a bleedout that is not Baka's - left alone -- S386")
        Return
    EndIf
    _Log("[SNBaka] OnDefeatedExecuted: " + victim.GetDisplayName() + " takes a killing blow while defeated")
    SkyrimNetApi.RegisterEvent("baka_execution", \
        victim.GetDisplayName() + " is struck while lying defeated on the ground — the blow is final.", \
        None, victim)
    victim.Kill(None)
    Utility.Wait(0.5)
    _Log("[SNBaka] OnDefeatedExecuted: post-kill IsDead=" + victim.IsDead() + " (False here = something blocks Kill, e.g. an essential flag)")
EndEvent


; REMOVED: the OnHunterPrideChoice listener for Acheron Integration's custom "Hunter's Pride" options
; (Escalate/Investigate/Inspect/Stand Back/Help Up added to Acheron's own native E/activate menu) —
; that registration was removed on the Acheron side after it was traced as the likely cause of
; Acheron's own native activate-menu (Heal/Loot/Kill/Vampire Feed) going completely unresponsive once
; this integration was installed. Fully redundant anyway: every one of those five actions, plus more
; (Execute, Tie Up, Untie), is already reachable through Baka's own interact-power menu.

Function _RegisterDecorators()
    ; Phase 6a.1 instrument: unconditional raw return-code trace per decorator (rc = 0 registered
    ; OK; nonzero = the DLL refused the registration). Deliberately NOT behind the bDebugLog MCM
    ; gate -- this is the diagnostic that settles 6b's decorator verdict, and a gated instrument
    ; can go dark exactly when the flag is off. Registration is idempotent and re-asserted on the
    ; heartbeat, so traces repeat at that cadence; the FIRST line after launch/load is the verdict
    ; line. Retire or re-gate after the 6a session.
    Int rc = SkyrimNetApi.RegisterDecorator("get_baka_state",              "SkyrimNet_BakaIntegration", "GetBakaState")
    Debug.Trace("[SNBaka] decorator register: get_baka_state rc=" + rc)
    ; S374 (DeD Downed spec 27): a DeD party defeat's roster - the downed-action group is hidden from its actors
    ; S409: DeDService.dll registers it at data load (before any game, no esp needed, no empty first answer); this stays
    ; only for a SkyrimNet too old for that. Registering it here as well could put the slower Papyrus one in its place.
    If DeDService.IsRoleDecoratorNative()
        Debug.Trace("[SNBaka] decorator get_ded_encounter_role: registered by DeDService.dll -- S409")
    Else
        rc = SkyrimNetApi.RegisterDecorator("get_ded_encounter_role",      "SkyrimNet_BakaIntegration", "GetDeDEncounterRole")
        Debug.Trace("[SNBaka] decorator register: get_ded_encounter_role rc=" + rc + " -- S374")
    EndIf
    ; S451: DeD Defeat's who with whom for the downed actions - DeDService.dll registers these at data load when it can
    If DeDService.IsPairDecoratorNative()
        Debug.Trace("[SNBaka] decorators get_ded_pair_*: registered by DeDService.dll -- S451")
    Else
        rc = SkyrimNetApi.RegisterDecorator("get_ded_pair_sex",    "SkyrimNet_BakaIntegration", "GetDeDPairSex")
        Int rc2 = SkyrimNetApi.RegisterDecorator("get_ded_pair_harass", "SkyrimNet_BakaIntegration", "GetDeDPairHarass")
        Int rc3 = SkyrimNetApi.RegisterDecorator("get_ded_pair_tie",    "SkyrimNet_BakaIntegration", "GetDeDPairTie")
        Int rc4 = SkyrimNetApi.RegisterDecorator("get_ded_pair_trade",  "SkyrimNet_BakaIntegration", "GetDeDPairTrade")
        Debug.Trace("[SNBaka] decorator register: get_ded_pair_sex/harass/tie/trade rc=" + rc + "/" + rc2 + "/" + rc3 + "/" + rc4 + " -- S451")
    EndIf
    rc = SkyrimNetApi.RegisterDecorator("get_ded_encounter_member",    "SkyrimNet_BakaIntegration", "GetDeDEncounterMember")
    Debug.Trace("[SNBaka] decorator register: get_ded_encounter_member rc=" + rc + " -- S374")
    rc = SkyrimNetApi.RegisterDecorator("is_in_baka_animation",        "SkyrimNet_BakaIntegration", "IsInBakaAnimation")
    Debug.Trace("[SNBaka] decorator register: is_in_baka_animation rc=" + rc)
    rc = SkyrimNetApi.RegisterDecorator("get_spank_state",             "SkyrimNet_BakaIntegration", "GetSpankState")
    Debug.Trace("[SNBaka] decorator register: get_spank_state rc=" + rc)
    rc = SkyrimNetApi.RegisterDecorator("get_ded_clothes_hold",        "SkyrimNet_BakaIntegration", "GetDedClothesHold")   ; S498
    Debug.Trace("[SNBaka] decorator register: get_ded_clothes_hold rc=" + rc + " -- S498")
    rc = SkyrimNetApi.RegisterDecorator("get_nearby_furniture_actors", "SkyrimNet_BakaIntegration", "GetNearbyFurnitureActors")
    Debug.Trace("[SNBaka] decorator register: get_nearby_furniture_actors rc=" + rc)
    ; REV-129: get_ded_arousal -- FRAMEWORK-CLASS, MOTHERBOARD-owned (the §82/§138
    ; ownership rule's first live application: the arousal chain is shared
    ; substrate, not cum-specific). Same rc-instrument class as above.
    rc = SkyrimNetApi.RegisterDecorator("get_ded_arousal", "SkyrimNet_BakaIntegration", "GetDedArousal")
    Debug.Trace("[SNBaka] decorator register: get_ded_arousal rc=" + rc + " (REV-129)")
    ; REV-167 §5.3 (register entry 44, spec: mode-personality-enrichment.md):
    ; get_severactions_mood -- motherboard-owned, presence-gated, READ-ONLY
    ; (the 144 compatibility doctrine: we never write their state). Same
    ; rc-instrument class as above.
    rc = SkyrimNetApi.RegisterDecorator("get_severactions_mood", "SkyrimNet_BakaIntegration", "GetSeverActionsMood")
    Debug.Trace("[SNBaka] decorator register: get_severactions_mood rc=" + rc + " (REV-167)")
    ; baka_flirted decorator removed — the flirt escalations self-gate via their descriptions now.
    ; (GetFlirted is kept below, unused, so any stale SkyrimNet registration still resolves cleanly.)
EndFunction

Event OnUpdateGameTime()
    _Log("[SNBaka] OnUpdateGameTime ENTER: PlayerRef=" + PlayerRef + " gameTime=" + Utility.GetCurrentGameTime())
    UnregisterForUpdateGameTime()
    ; PlayerRef must be refreshed BEFORE _RegisterModEvents() -- confirmed bug from testing:
    ; _RegisterModEvents() only sets SNBaka.Present behind an "If PlayerRef" guard, but doesn't
    ; check RegisterForModEvent's listeners (which don't need PlayerRef at all). If PlayerRef had
    ; gone stale/None across a reload, the listeners kept registering fine every heartbeat while
    ; the Present flag silently never got set again -- Acheron's own creature-handoff check reads
    ; that flag and would skip every roll forever, even though Baka was actually alive and
    ; listening (its own SNBaka_TryCreatureOnDowned handler could still fire directly).
    If !PlayerRef
        PlayerRef = Game.GetPlayer()
    EndIf
    ; Re-assert decorators AND mod-event listeners after a save load (neither persists; Setup doesn't
    ; run on reload). This is what keeps the creature hand-off (and AEL/menu events) alive across loads.
    _RegisterDecorators()
    _RegisterModEvents()
    ; REV-68 (Phase B): module lifecycle re-assert — same self-heal cadence as the
    ; listeners above (handshakes re-log; EnsureAlive is a no-op when the bridge is
    ; already ticking).
    _ArmModules()
    ; REV-156 RETIREMENT BANNER: the v1 SlaveTats ambient observation
    ; pass (REV-74 rider 3 — ObservationPass, heartbeat-dispatched,
    ; player-only ~4h cadence) is RETIRED. Superseded by the daemon-tick
    ; AMBIENT EXPOSURE PASS (SNBaka_SlaveTatsModule.AmbientExposurePass,
    ; hooked in _DaemonTick, both modes; visibility-gated; the MCM
    ; "Ambient Observation Cues" toggle folded to it). Records:
    ; slavetats.md REV-156 + PROJECT_STATE section 178.
    _SpankFadePass()    ; S417: every heartbeat; each actor has their own clock
    _FSMWatchLook("heartbeat")   ; S456 B2
    ; Heartbeat slowed 5x (audit finding: this was one of two perpetual self-renewing update chains,
    ; re-running 6 RegisterForModEvent calls every ~18s real-time forever). OnPlayerLoadGame/Setup
    ; cover the normal re-registration cases; this is only the belt-and-suspenders fallback.
    _Log("[SNBaka] OnUpdateGameTime: reached tail, re-arming for +0.5 game-hours")
    RegisterForSingleUpdateGameTime(0.5)
EndEvent

; Called by MCM when HealFactor changes — restarts the fade timer at the new rate.
Function ApplyFadeSettings()
    SpankTatFadeRate = SpankHealFactor as Float
    If SpankTatFadeRate < 0.1
        SpankTatFadeRate = 0.1
    EndIf
    UnregisterForUpdateGameTime()
    RegisterForSingleUpdateGameTime(0.5)    ; S417
EndFunction

; ---- Main spank dispatch ----
Function SpankTarget_Execute(Actor akSpanker, Actor akTarget, Bool akForceButt = False)
    _ActionLaneFire(akSpanker, akTarget, "SpankTarget") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)
    _Log("[SNBakaACT] SpankTarget ENTER")
    _Log("[SNBaka] SpankTarget_Execute: spanker=" + akSpanker.GetDisplayName() + " target=" + akTarget.GetDisplayName())
    If !bEnabled || !akSpanker || !akTarget || akTarget.IsDead() || akSpanker.IsDead()
        _Log("[SNBaka] SpankTarget: disabled or dead actor.")
        Return
    EndIf
    ; REV-146a Task 2: child boundary - spank lane entry point.
    If _ChildBoundaryRefused(akSpanker, akTarget, "SpankTarget")
        Return
    EndIf
    ; REV-144 4.2: bPlayerCanBeSpanked FOLDS INTO the central player-target policy --
    ; the spank-scoped gate is retired as an admission gate (existing saves seeded from
    ; its old value; see _SeedPlayerTargetPolicy). Player-own spanks pass ungated.
    If !_PlayerTargetAdmitted(akSpanker, akTarget, "SpankTarget", False, "SpankTarget")
        Return
    EndIf
    If !bSpankMaleTargets && _SexOf(akTarget) == 0
        _Log("[SNBaka] SpankTarget: target is male — toggle 'Allow Male Targets' in MCM.")
        Return
    EndIf
    Float lastSpank = StorageUtil.GetFloatValue(None, "SkyrimNetSDB.LastSpankTime", 0.0)
    Float nowTime   = Utility.GetCurrentGameTime()
    Bool duringSex  = IsInSexAnimation(akTarget) || IsInSexAnimation(akSpanker)
    Float cooldown  = fSpankCooldown
    If duringSex
        cooldown = fSpankCooldownSex
    EndIf
    If nowTime - lastSpank < (cooldown / 86400.0)
        _Log("[SNBaka] SpankTarget: cooldown active (" + (nowTime - lastSpank) * 86400.0 + "s < " + cooldown + "s)")
        Return
    EndIf
    _Log("[SNBaka] SpankTarget: proceeding — duringSex=" + duringSex)
    StorageUtil.SetFloatValue(None, "SkyrimNetSDB.LastSpankTime", nowTime)
    If !duringSex
        If LockBoth(akSpanker, akTarget)
            ; Babo anim plays its own impact slap — suppress ours; moan at mid-anim.
            PlayPairedSimpleAnim(akSpanker, akTarget, \
                0.0, 0.0, 0.0, \
                "BaboSpankingM", "BaboSpankingF", \
                0.3, False, False, True)   ; was 1.0 — trimmed the post-slap hold (~1s too long)
            ApplyButtReaction(akTarget)
            UnlockBoth(akSpanker, akTarget)
        Else
            ; No paired anim (couldn't lock) — our slap IS the only sound here.
            _DoSpank(akSpanker, akTarget, SpankImpactSound, True)
            ApplyButtReaction(akTarget)
        EndIf
    Else
        ; During sex there's no Babo paired anim, so play our slap+moan directly.
        _PlaySpankSound(akTarget, SpankImpactSound)
    EndIf
    ApplySpankMark(akTarget)
    ApplyFaceMarks(akTarget)
    _StartTears(akTarget)
    RecordSpank(akTarget, akSpanker.GetDisplayName())
    Bool atFurniture = bSpankFurnitureTriggers && akTarget.GetFurnitureReference() != None
    String desc
    If atFurniture
        desc = akSpanker.GetDisplayName() + " slapped " + akTarget.GetDisplayName() + "'s ass while they were bent over."
    Else
        desc = akSpanker.GetDisplayName() + " spanked " + akTarget.GetDisplayName() + "."
    EndIf
    SkyrimNetApi.RegisterEvent("sdb_spanked", desc, akSpanker, akTarget)
EndFunction

Function SlapFace_Execute(Actor akSlapper, Actor akTarget)
    _ActionLaneFire(akSlapper, akTarget, "SlapFace") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)
    _Log("[SNBakaACT] SlapFace ENTER")
    _Log("[SNBaka] SlapFace_Execute: slapper=" + akSlapper.GetDisplayName() + " target=" + akTarget.GetDisplayName())
    If !bEnabled || !akSlapper || !akTarget || akTarget.IsDead() || akSlapper.IsDead()
        _Log("[SNBaka] SlapFace_Execute: early exit — bEnabled=" + bEnabled + " dead/None check")
        Return
    EndIf
    ; REV-146a Task 2: child boundary - slap lane entry point.
    If _ChildBoundaryRefused(akSlapper, akTarget, "SlapFace")
        Return
    EndIf
    ; REV-144 4.2: bPlayerCanBeSpanked FOLDS INTO the central player-target policy
    ; (same fold-in as SpankTarget above). Player-own slaps pass ungated.
    If !_PlayerTargetAdmitted(akSlapper, akTarget, "SlapFace", False, "SlapFace")
        Return
    EndIf
    Float lastSpank = StorageUtil.GetFloatValue(None, "SkyrimNetSDB.LastSpankTime", 0.0)
    Float nowTime   = Utility.GetCurrentGameTime()
    Bool duringSex  = IsInSexAnimation(akTarget) || IsInSexAnimation(akSlapper)
    Float cooldown  = fSpankCooldown
    If duringSex
        cooldown = fSpankCooldownSex
    EndIf
    If nowTime - lastSpank < (cooldown / 86400.0)
        Return
    EndIf
    StorageUtil.SetFloatValue(None, "SkyrimNetSDB.LastSpankTime", nowTime)
    If !duringSex
        _DoSpank(akSlapper, akTarget, SpankFaceSlapSound, False)
    Else
        PlaySmackSound(akTarget)
    EndIf
    ApplyFaceMarks(akTarget)
    _StartTears(akTarget)
    RecordSpank(akTarget, akSlapper.GetDisplayName())
    String desc = akSlapper.GetDisplayName() + " slapped " + akTarget.GetDisplayName() + " across the face."
    SkyrimNetApi.RegisterEvent("sdb_slapped", desc, akSlapper, akTarget)
EndFunction

Function BreastSlap_Execute(Actor akSpanker, Actor akTarget)
    _ActionLaneFire(akSpanker, akTarget, "BreastSlap") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)
    _Log("[SNBakaACT] BreastSlap ENTER")
    If !bEnabled || !akSpanker || !akTarget || akTarget.IsDead() || akSpanker.IsDead()
        Return
    EndIf
    ; Breast slap targets NPCs only — never the player.
    If akTarget == PlayerRef
        _Log("[SNBaka] BreastSlap_Execute: player-as-target is not allowed.")
        Return
    EndIf
    If _SexOf(akTarget) != 1
        Return
    EndIf
    Float lastSpank = StorageUtil.GetFloatValue(None, "SkyrimNetSDB.LastSpankTime", 0.0)
    Float nowTime   = Utility.GetCurrentGameTime()
    Bool duringSex  = IsInSexAnimation(akTarget) || IsInSexAnimation(akSpanker)
    Float cooldown  = fSpankCooldown
    If duringSex
        cooldown = fSpankCooldownSex
    EndIf
    If nowTime - lastSpank < (cooldown / 86400.0)
        Return
    EndIf
    StorageUtil.SetFloatValue(None, "SkyrimNetSDB.LastSpankTime", nowTime)
    If !duringSex
        _DoSpank(akSpanker, akTarget, SpankBreastSlapSound, False)
        ApplyBreastReaction(akTarget)
    Else
        PlaySmackSound(akTarget)
        If _SexOf(akTarget) == 1 && SpankMoanSound
            ; 0.5s so the smack finishes first (shared output model steals the voice otherwise).
            Utility.Wait(0.5)
            SpankMoanSound.Play(akTarget)
        EndIf
    EndIf
    ApplyBreastMark(akTarget)
    ApplyFaceMarks(akTarget)
    _StartTears(akTarget)
    RecordSpank(akTarget, akSpanker.GetDisplayName())
    String desc = akSpanker.GetDisplayName() + " slapped " + akTarget.GetDisplayName() + " across the chest."
    SkyrimNetApi.RegisterEvent("sdb_spanked", desc, akSpanker, akTarget)
EndFunction

; ---- Animation dispatch ----
Function _DoSpank(Actor akSpanker, Actor akTarget, Sound akImpact = None, Bool bForwardReact = True)
    Bool atFurniture = akTarget.GetFurnitureReference() != None
    If bForwardReact && akSpanker == PlayerRef
        Debug.SendAnimationEvent(akSpanker, "SMplayerslaps")
    Else
        Debug.SendAnimationEvent(akSpanker, "IdleTake")
    EndIf
    Utility.Wait(0.15)
    _PlaySpankSound(akTarget, akImpact)
    If akTarget == PlayerRef
        If _SexOf(akTarget) == 1
            If bForwardReact
                Debug.SendAnimationEvent(akTarget, "Sta_slap_forward")
            Else
                Debug.SendAnimationEvent(akTarget, "Sta_slap_backward")
            EndIf
        ElseIf !atFurniture
            Debug.SendAnimationEvent(akTarget, "staggerStart")
        EndIf
    ElseIf !atFurniture
        Debug.SendAnimationEvent(akTarget, "staggerStart")
    EndIf
    Utility.Wait(0.4)
    Debug.SendAnimationEvent(akSpanker, "idleforcedefaultstate")
EndFunction

Function _PlaySpankSound(Actor akTarget, Sound akImpact = None)
    Sound impact = akImpact
    If !impact
        impact = SpankImpactSound
    EndIf

    ; Diagnostics: is the target the one we expect, loaded, and near the camera?
    Bool  loaded = akTarget.Is3DLoaded()
    Float dist   = akTarget.GetDistance(PlayerRef)
    _Log("[SNBaka] _PlaySpankSound: target=" + akTarget.GetDisplayName() + \
        " 3DLoaded=" + loaded + " distToPlayer=" + dist + \
        " impactForm=" + impact + " moanForm=" + SpankMoanSound)

    ; Force the instance to FULL volume after Play — this is what the proven-loud
    ; SkyrimNet_SlapDaButt does (Sound.SetInstanceVolume(handle, 1.0)) and it's how
    ; it stays audible DURING sex: SexLab ducks the SFX category, but pinning this
    ; instance to 1.0 overrides the duck for our slap/moan.  Guard handle > 0.
    ; (Earlier I removed this entirely, and once wrongly used 0.5 — half volume.)
    If impact
        Int handle = impact.Play(akTarget)
        If handle > 0
            Sound.SetInstanceVolume(handle, 1.0)
        EndIf
        _Log("[SNBaka] _PlaySpankSound: impact handle=" + handle)
    Else
        _Log("[SNBaka] _PlaySpankSound: SpankImpactSound is NONE")
    EndIf

    Bool isFemale = _SexOf(akTarget) == 1
    If isFemale && SpankMoanSound
        Utility.Wait(0.1)
        Int moan = SpankMoanSound.Play(akTarget)
        If moan > 0
            Sound.SetInstanceVolume(moan, 1.0)
        EndIf
        _Log("[SNBaka] _PlaySpankSound: moan handle=" + moan)
    ElseIf !isFemale
        _Log("[SNBaka] _PlaySpankSound: no moan — target not female")
    ElseIf !SpankMoanSound
        _Log("[SNBaka] _PlaySpankSound: no moan — SpankMoanSound is NONE")
    EndIf
EndFunction

; Moan only — no impact slap.  Used for the OUT-OF-SEX paired spank, where the
; Babo spanking animation plays its OWN impact slap ~1.5 s in.  Playing our slap
; too made a double sound, so out of sex we suppress our slap and call this right
; after the paired anim returns (~when the Babo impact lands) for just the moan.
Function _PlaySpankMoanOnly(Actor akTarget)
    If !akTarget || _SexOf(akTarget) != 1 || !SpankMoanSound
        Return
    EndIf
    Int moan = SpankMoanSound.Play(akTarget)
    If moan > 0
        Sound.SetInstanceVolume(moan, 1.0)
    EndIf
    _Log("[SNBaka] _PlaySpankMoanOnly: target=" + akTarget.GetDisplayName() + " moan handle=" + moan)
EndFunction

; ---- Reaction spells ----
Function ApplyButtReaction(Actor akTarget)
    If !ButtReactionSpell || !akTarget || _SexOf(akTarget) != 1
        Return
    EndIf
    If akTarget.IsInCombat() || akTarget.IsDead()
        Return
    EndIf
    akTarget.RemoveSpell(ButtReactionSpell)
    akTarget.AddSpell(ButtReactionSpell, False)
EndFunction

Function ApplyBreastReaction(Actor akTarget)
    If !BreastReactionSpell || !akTarget || _SexOf(akTarget) != 1
        Return
    EndIf
    If akTarget.IsInCombat() || akTarget.IsDead()
        Return
    EndIf
    akTarget.RemoveSpell(BreastReactionSpell)
    akTarget.AddSpell(BreastReactionSpell, False)
EndFunction

; ---- Tattoo system ----
; S417: spank marks fade per actor on in-game time. Kinds: "Ass", "Breast", "Old" (a mark the retired SlaveTats hook left).
; Keys (actor, "DeD.Spank.<kind>."): H hours left at T, T game time (days), P hours at full strength, S / N / C the
; tattoo shown (section, name, color), A the strength shown (-1 = adding it failed, the next pass tries again).
; SkyrimNetSDB.SpankHeat stays the number others read (the bio decorator and others).
Float Function _SpankHoursPer()
    Int per = SpankTatIntensity
    If per < 1
        per = 1
    EndIf
    Return (SpankHealFactor as Float) / per
EndFunction

Float Function _SpankHoursLeft(Actor a, String asKind)
    Float h = StorageUtil.GetFloatValue(a, "DeD.Spank." + asKind + ".H", 0.0)
    Float gone = (Utility.GetCurrentGameTime() - StorageUtil.GetFloatValue(a, "DeD.Spank." + asKind + ".T", 0.0)) * 24.0
    If gone > 0.0
        h -= gone
    EndIf
    If h < 0.0
        h = 0.0
    EndIf
    Return h
EndFunction

Function _SpankSetHours(Actor a, String asKind, Float afHours)
    StorageUtil.SetFloatValue(a, "DeD.Spank." + asKind + ".H", afHours)
    StorageUtil.SetFloatValue(a, "DeD.Spank." + asKind + ".T", Utility.GetCurrentGameTime())
EndFunction

; One more spank: its share of a stage up to four stages, then an eighth of a stage each, up to six stages of time.
Float Function _SpankAddHours(Actor a, String asKind)
    Float per = _SpankHoursPer()
    Float full = SpankHealFactor * 4.0
    Float h = _SpankHoursLeft(a, asKind)
    Float room = full - h
    If room >= per
        h += per
    ElseIf room > 0.0
        h = full + (1.0 - room / per) * SpankHealFactor * 0.125
    Else
        h += SpankHealFactor * 0.125
    EndIf
    If h > full * 1.5
        h = full * 1.5
    EndIf
    _SpankSetHours(a, asKind, h)
    Return h
EndFunction

Int Function _SpankHeatFromHours(Float afHours)
    If afHours <= 0.0
        Return 0
    EndIf
    Int heat = Math.Ceiling(afHours / _SpankHoursPer() - 0.05)
    If heat > SpankTatIntensity * 4
        heat = SpankTatIntensity * 4
    EndIf
    Return heat
EndFunction

Function _SpankForget(Actor a, String asKind)
    String k = "DeD.Spank." + asKind + "."
    StorageUtil.UnsetFloatValue(a, k + "H")
    StorageUtil.UnsetFloatValue(a, k + "T")
    StorageUtil.UnsetFloatValue(a, k + "P")
    StorageUtil.UnsetFloatValue(a, k + "A")
    StorageUtil.UnsetStringValue(a, k + "S")
    StorageUtil.UnsetStringValue(a, k + "N")
    StorageUtil.UnsetIntValue(a, k + "C")
EndFunction

; Shows the mark at a strength: SlaveTats has no "change alpha", so the mark comes off and goes on again in one sync.
; abFresh False = a fade pass: a mark that is no longer worn was taken off by someone else and is not brought back.
Function _SpankShow(Actor a, String asKind, String asSection, String asName, Int aiColor, Float afAlpha, Bool abFresh)
    String k = "DeD.Spank." + asKind + "."
    String oldName = StorageUtil.GetStringValue(a, k + "N", "")
    String oldSec = StorageUtil.GetStringValue(a, k + "S", "")
    Float oldA = StorageUtil.GetFloatValue(a, k + "A", 0.0)
    If oldName == asName && oldSec == asSection && oldA >= 0.0 && Math.abs(oldA - afAlpha) < 0.02
        Return
    EndIf
    If oldName != "" && (oldName != asName || oldSec != asSection)
        SlaveTats.simple_remove_tattoo(a, oldSec, oldName, False, True)
    EndIf
    Bool worn = SlaveTats.simple_remove_tattoo(a, asSection, asName, False, True)
    If !worn && !abFresh && oldA >= 0.0
        Debug.Trace("[SNBaka] spank fade: " + asName + " is no longer on " + a.GetDisplayName() + ", dropped (S417)")
        _SpankForget(a, asKind)
        Return
    EndIf
    If asKind != "Old" && StorageUtil.GetStringValue(a, "DeD.Spank.Old.N", "") == asName && StorageUtil.GetStringValue(a, "DeD.Spank.Old.S", "") == asSection
        _SpankForget(a, "Old")    ; the same tattoo: this kind owns it now
    EndIf
    Bool ok = SlaveTats.simple_add_tattoo(a, asSection, asName, aiColor, True, True, afAlpha)
    StorageUtil.SetStringValue(a, k + "S", asSection)
    StorageUtil.SetStringValue(a, k + "N", asName)
    StorageUtil.SetIntValue(a, k + "C", aiColor)
    If ok
        StorageUtil.SetFloatValue(a, k + "A", afAlpha)
    Else
        StorageUtil.SetFloatValue(a, k + "A", -1.0)
    EndIf
    Debug.Trace("[SNBaka] spank mark: " + asName + " on " + a.GetDisplayName() + " at " + ((afAlpha * 100.0) as Int) + "%, " + _SpankHoursLeft(a, asKind) + " h left, shown=" + ok + " (S417)")
EndFunction

; Takes a mark off for good. The invisible re-add blanks the overlay on SlaveTats builds that leave the texture behind;
; it is removed again, because a tattoo left on at 0% blocks the next one of the same name.
Function _SpankTakeOff(Actor a, String asSection, String asName)
    If SlaveTats.simple_remove_tattoo(a, asSection, asName, True, True)
        SlaveTats.simple_add_tattoo(a, asSection, asName, 0, True, True, 0.0)
        SlaveTats.simple_remove_tattoo(a, asSection, asName, True, True)
    EndIf
EndFunction

; Marks made before S417 move over to the new keys.
Function _SpankMigrate(Actor a)
    Int stage = StorageUtil.GetIntValue(a, "SkyrimNetSDB.AssTatStage", 0)
    Int heat = StorageUtil.GetIntValue(a, "SkyrimNetSDB.SpankHeat", 0)
    If stage > 0 || (heat > 0 && !StorageUtil.HasFloatValue(a, "DeD.Spank.Ass.T"))
        Float h = heat * _SpankHoursPer()
        _SpankSetHours(a, "Ass", h)
        If stage > 0
            If h <= 0.0
                h = SpankHealFactor as Float
                _SpankSetHours(a, "Ass", h)
            EndIf
            StorageUtil.SetFloatValue(a, "DeD.Spank.Ass.P", h)
            StorageUtil.SetFloatValue(a, "DeD.Spank.Ass.A", 1.0)
            StorageUtil.SetStringValue(a, "DeD.Spank.Ass.S", "SkyrimNet Spank")
            StorageUtil.SetStringValue(a, "DeD.Spank.Ass.N", GetAssTatNameForStage(stage))
        EndIf
        StorageUtil.UnsetIntValue(a, "SkyrimNetSDB.AssTatStage")
        Debug.Trace("[SNBaka] spank fade: " + a.GetDisplayName() + " moved to the new clock, stage " + stage + ", " + h + " h (S417)")
    EndIf
    If StorageUtil.GetIntValue(a, "SkyrimNetSDB.HasBreastTat", 0) > 0
        Float b = SpankHealFactor * 2.0
        _SpankSetHours(a, "Breast", b)
        StorageUtil.SetFloatValue(a, "DeD.Spank.Breast.P", b)
        StorageUtil.SetFloatValue(a, "DeD.Spank.Breast.A", 1.0)
        StorageUtil.SetStringValue(a, "DeD.Spank.Breast.S", "SkyrimNet Spank")
        StorageUtil.SetStringValue(a, "DeD.Spank.Breast.N", "spank_breasts")
        StorageUtil.UnsetIntValue(a, "SkyrimNetSDB.HasBreastTat")
    EndIf
EndFunction

; The SlaveTats module's retired spank hook (D-T2) left marks nothing ever removed (its applied list, mode "spank").
; They join the fade at full time. Tattoos applied any other way are not touched.
Function _SpankAdoptOld(Actor a)
    If !a || StorageUtil.StringListCount(a, "SNBaka.ST.Applied") <= 0 || _SexOf(a) != 1
        Return
    EndIf
    Int i = StorageUtil.StringListCount(a, "SNBaka.ST.Applied")
    While i > 0
        i -= 1
        String[] p = StringUtil.Split(StorageUtil.StringListGet(a, "SNBaka.ST.Applied", i), "|")
        If p.Length >= 4 && p[3] == "spank"
            If p[0] == StorageUtil.GetStringValue(a, "DeD.Spank.Ass.S", "") && p[1] == StorageUtil.GetStringValue(a, "DeD.Spank.Ass.N", "")
                StorageUtil.StringListRemoveAt(a, "SNBaka.ST.Applied", i)
            ElseIf StorageUtil.GetStringValue(a, "DeD.Spank.Old.N", "") == ""
                Float full = SpankHealFactor * 4.0
                _SpankSetHours(a, "Old", full)
                StorageUtil.SetFloatValue(a, "DeD.Spank.Old.P", full)
                StorageUtil.SetFloatValue(a, "DeD.Spank.Old.A", 1.0)
                StorageUtil.SetStringValue(a, "DeD.Spank.Old.S", p[0])
                StorageUtil.SetStringValue(a, "DeD.Spank.Old.N", p[1])
                StorageUtil.SetIntValue(a, "DeD.Spank.Old.C", p[2] as Int)
                StorageUtil.StringListRemoveAt(a, "SNBaka.ST.Applied", i)
                StorageUtil.FormListAdd(Self, "SkyrimNetSDB.SpankedActors", a, False)
                Debug.Trace("[SNBaka] spank fade: old hook mark '" + p[1] + "' (" + p[0] + ") on " + a.GetDisplayName() + " now fades over " + full + " h (S417)")
            EndIf
        EndIf
    EndWhile
EndFunction

Function ApplySpankMark(Actor akTarget)
    If !akTarget || _SexOf(akTarget) != 1
        Return
    EndIf
    _SpankMigrate(akTarget)
    _SpankAdoptOld(akTarget)
    Float h = _SpankAddHours(akTarget, "Ass")
    Int heat = _SpankHeatFromHours(h)
    StorageUtil.SetIntValue(akTarget, "SkyrimNetSDB.SpankHeat", heat)
    Int stage = GetHeatStage(heat, SpankTatIntensity)
    String worn = StorageUtil.GetStringValue(akTarget, "DeD.Spank.Ass.N", "")
    If stage > 0
        StorageUtil.SetFloatValue(akTarget, "DeD.Spank.Ass.P", h)
        _SpankShow(akTarget, "Ass", "SkyrimNet Spank", GetAssTatNameForStage(stage), 0, 1.0, True)
    ElseIf worn != ""
        _SpankShow(akTarget, "Ass", "SkyrimNet Spank", worn, 0, _SpankAlpha(akTarget, "Ass", h), True)
    EndIf
    StorageUtil.FormListAdd(Self, "SkyrimNetSDB.SpankedActors", akTarget, False)
    Debug.Trace("[SNBaka] spank: " + akTarget.GetDisplayName() + " heat " + heat + ", stage " + stage + ", " + h + " h to fade (S417)")
EndFunction

Float Function _SpankAlpha(Actor a, String asKind, Float afHours)
    Float peak = StorageUtil.GetFloatValue(a, "DeD.Spank." + asKind + ".P", 0.0)
    If peak <= 0.0 || afHours >= peak
        Return 1.0
    EndIf
    Return afHours / peak
EndFunction

Function ApplyBreastMark(Actor akTarget)
    ; REV-184 D5: breast spanks always draw "SkyrimNet Spank" / "spank_breasts", never a user-picked set.
    If !akTarget || _SexOf(akTarget) != 1
        Return
    EndIf
    _SpankMigrate(akTarget)
    Float h = _SpankAddHours(akTarget, "Breast")
    If h < SpankHealFactor as Float    ; S417: the first slap already shows, so it lasts one stage
        h = SpankHealFactor as Float
        _SpankSetHours(akTarget, "Breast", h)
    EndIf
    StorageUtil.SetFloatValue(akTarget, "DeD.Spank.Breast.P", h)
    _SpankShow(akTarget, "Breast", "SkyrimNet Spank", "spank_breasts", 0, 1.0, True)
    StorageUtil.FormListAdd(Self, "SkyrimNetSDB.SpankedActors", akTarget, False)
EndFunction

Function ApplyFaceMarks(Actor akTarget)
    If !akTarget || _SexOf(akTarget) != 1
        Return
    EndIf
    Int maxTear  = SpankTatIntensity * 4
    Int tearHeat = StorageUtil.GetIntValue(akTarget, "SkyrimNetSDB.TearHeat", 0) + 1
    If tearHeat > maxTear
        tearHeat = maxTear
    EndIf
    StorageUtil.SetIntValue(akTarget, "SkyrimNetSDB.TearHeat", tearHeat)
    StorageUtil.SetFloatValue(akTarget, "DeD.Spank.TearT", Utility.GetCurrentGameTime())    ; S417
    UpdateFaceMarks(akTarget, tearHeat)
    StorageUtil.FormListAdd(Self, "SkyrimNetSDB.SpankedActors", akTarget, False)
EndFunction

Function UpdateFaceMarks(Actor akTarget, Int tearHeat)
    If !akTarget || _SexOf(akTarget) != 1
        Return
    EndIf
    ClearFaceMarks(akTarget)
    If tearHeat >= SpankTatIntensity * 3
        SlaveTats.simple_add_tattoo(akTarget, "SkyrimNet Spank", "tears3", 0, True, False, 1.0)
        SlaveTats.simple_add_tattoo(akTarget, "SkyrimNet Spank", "sob2",   0, True, False, 1.0)
        SlaveTats.simple_add_tattoo(akTarget, "SkyrimNet Spank", "drool1", 0, True, True,  1.0)
    ElseIf tearHeat >= SpankTatIntensity * 2
        SlaveTats.simple_add_tattoo(akTarget, "SkyrimNet Spank", "tears2", 0, True, False, 1.0)
        SlaveTats.simple_add_tattoo(akTarget, "SkyrimNet Spank", "sob1",   0, True, True,  1.0)
    ElseIf tearHeat >= SpankTatIntensity
        SlaveTats.simple_add_tattoo(akTarget, "SkyrimNet Spank", "tears1", 0, True, True, 1.0)
    Else
        SlaveTats.simple_add_tattoo(akTarget, "SkyrimNet Spank", "tears1", 0, True, True, 0.0)
        SlaveTats.simple_remove_tattoo(akTarget, "SkyrimNet Spank", "tears1", True, True)    ; S417: free the slot
    EndIf
EndFunction

Function ClearFaceMarks(Actor akTarget)
    If !akTarget || _SexOf(akTarget) != 1
        Return
    EndIf
    SlaveTats.simple_remove_tattoo(akTarget, "SkyrimNet Spank", "tears1", True, False)
    SlaveTats.simple_remove_tattoo(akTarget, "SkyrimNet Spank", "tears2", True, False)
    SlaveTats.simple_remove_tattoo(akTarget, "SkyrimNet Spank", "tears3", True, False)
    SlaveTats.simple_remove_tattoo(akTarget, "SkyrimNet Spank", "sob1",   True, False)
    SlaveTats.simple_remove_tattoo(akTarget, "SkyrimNet Spank", "sob2",   True, False)
    SlaveTats.simple_remove_tattoo(akTarget, "SkyrimNet Spank", "drool1", True, False)
EndFunction

Function FadeActorTats(Actor akTarget)
    If !akTarget || _SexOf(akTarget) != 1
        Return
    EndIf
    _SpankMigrate(akTarget)
    _FadeTears(akTarget)
    _FadeSpankKind(akTarget, "Ass")
    _FadeSpankKind(akTarget, "Breast")
    _FadeSpankKind(akTarget, "Old")
    StorageUtil.SetIntValue(akTarget, "SkyrimNetSDB.SpankHeat", _SpankHeatFromHours(_SpankHoursLeft(akTarget, "Ass")))
EndFunction

; S417: the skin is only touched while the actor is loaded (SlaveTats needs the body); the hours run on regardless.
Function _FadeSpankKind(Actor a, String asKind)
    String k = "DeD.Spank." + asKind + "."
    Float h = _SpankHoursLeft(a, asKind)
    String nm = StorageUtil.GetStringValue(a, k + "N", "")
    If nm == ""
        If h <= 0.0
            _SpankForget(a, asKind)
        EndIf
        Return
    EndIf
    If !a.Is3DLoaded()
        Return
    EndIf
    String sec = StorageUtil.GetStringValue(a, k + "S", "")
    If h <= 0.0
        _SpankTakeOff(a, sec, nm)
        _SpankForget(a, asKind)
        Debug.Trace("[SNBaka] spank fade: " + nm + " gone from " + a.GetDisplayName() + " (S417)")
    Else
        _SpankShow(a, asKind, sec, nm, StorageUtil.GetIntValue(a, k + "C", 0), _SpankAlpha(a, asKind, h), False)
    EndIf
EndFunction

; Tears keep their pace (one step per Hours Per Stage), counted per actor from the last time they cried.
Function _FadeTears(Actor a)
    Int heat = StorageUtil.GetIntValue(a, "SkyrimNetSDB.TearHeat", 0)
    If heat <= 0
        Return
    EndIf
    Float now = Utility.GetCurrentGameTime()
    Float since = StorageUtil.GetFloatValue(a, "DeD.Spank.TearT", 0.0)
    If since <= 0.0 || since > now
        StorageUtil.SetFloatValue(a, "DeD.Spank.TearT", now)
        Return
    EndIf
    Float stepDays = SpankHealFactor / 24.0
    Int steps = Math.Floor((now - since) / stepDays)
    If steps <= 0 || !a.Is3DLoaded()
        Return
    EndIf
    heat -= steps * SpankTatIntensity
    If heat < 0
        heat = 0
    EndIf
    StorageUtil.SetIntValue(a, "SkyrimNetSDB.TearHeat", heat)
    StorageUtil.SetFloatValue(a, "DeD.Spank.TearT", since + steps * stepDays)
    UpdateFaceMarks(a, heat)
    Debug.Trace("[SNBaka] tear fade: " + a.GetDisplayName() + " down " + steps + " step(s), tear heat " + heat + " (S417)")
EndFunction

Bool Function _SpankFadeDone(Actor a)
    If StorageUtil.GetIntValue(a, "SkyrimNetSDB.TearHeat", 0) > 0 || StorageUtil.GetIntValue(a, "SkyrimNetSDB.SpankHeat", 0) > 0
        Return False
    EndIf
    Return StorageUtil.GetStringValue(a, "DeD.Spank.Ass.N", "") == "" && StorageUtil.GetStringValue(a, "DeD.Spank.Breast.N", "") == "" && StorageUtil.GetStringValue(a, "DeD.Spank.Old.N", "") == ""
EndFunction

Function _SpankFadePass()
    ; marks of the retired hook on whoever is around
    _SpankAdoptOld(PlayerRef)
    Actor[] loaded = PO3_SKSEFunctions.GetActorsByProcessingLevel(0)
    Int i = 0
    While i < loaded.Length
        _SpankAdoptOld(loaded[i])
        i += 1
    EndWhile
    i = StorageUtil.FormListCount(Self, "SkyrimNetSDB.SpankedActors")
    Int n = i
    While i > 0
        i -= 1
        Actor a = StorageUtil.FormListGet(Self, "SkyrimNetSDB.SpankedActors", i) as Actor
        If a
            FadeActorTats(a)
        EndIf
        If !a || _SexOf(a) != 1 || _SpankFadeDone(a)
            StorageUtil.FormListRemoveAt(Self, "SkyrimNetSDB.SpankedActors", i)
        EndIf
    EndWhile
    If n > 0
        Debug.Trace("[SNBaka] spank fade pass: " + n + " actor(s), " + StorageUtil.FormListCount(Self, "SkyrimNetSDB.SpankedActors") + " still marked (S417)")
    EndIf
EndFunction

; ---- Tracking ----
Function RecordSpank(Actor akTarget, String spankerName)
    If !akTarget
        Return
    EndIf
    Int count = StorageUtil.GetIntValue(akTarget, "SkyrimNetSDB.SpankCount", 0) + 1
    StorageUtil.SetIntValue(akTarget,    "SkyrimNetSDB.SpankCount",    count)
    StorageUtil.SetFloatValue(akTarget,  "SkyrimNetSDB.LastSpankTime", Utility.GetCurrentGameTime())
    StorageUtil.SetStringValue(akTarget, "SkyrimNetSDB.LastSpanker",   spankerName)
EndFunction

; ---- Sex / actor helpers ----
Actor Function FindSexPartner(Actor akCaster)
    ; Use cell iteration — does not depend on SexLab thread API.
    ; Finds the nearest actor in the same cell that is in a sex animation.
    If !akCaster
        Return None
    EndIf
    Cell c = akCaster.GetParentCell()
    If !c
        Return None
    EndIf
    Actor nearest = None
    Float nearestDist = 99999.0
    Int count = c.GetNumRefs(62)
    Int i = 0
    While i < count
        Actor candidate = c.GetNthRef(i, 62) as Actor
        If candidate && candidate != akCaster && !candidate.IsDead()
            If IsInSexAnimation(candidate)
                Float d = akCaster.GetDistance(candidate)
                If d < 400.0 && d < nearestDist
                    nearestDist = d
                    nearest = candidate
                EndIf
            EndIf
        EndIf
        i += 1
    EndWhile
    _Log("[SNBaka] FindSexPartner: result=" + nearest)
    Return nearest
EndFunction

; ============================================================
; Sex spank — menu-driven partner selection during sex scenes
; ============================================================

; Fills result[0..2] with up to 3 non-player actors currently in a sex animation
; in the same cell as akCaster. result must be a pre-allocated Actor[3].
; Checks SexLab AnimatingFaction AND OStim ExcitementFaction so the menu
; is populated regardless of which sex framework is running the scene.
Function _GetSexSceneNPCs(Actor akCaster, Actor[] result)
    ; OStim SA fast path: OThread already tracks exactly who's in the scene (the thread roster), so
    ; ask it directly instead of scanning the cell and checking faction membership — no guessing, no
    ; radius, no false negatives. Falls through to the scan below for SexLab scenes (no thread concept)
    ; or if OStim isn't installed / the caster isn't currently in a thread.
    Faction osStimFaction = _OStimSceneFaction()
    If osStimFaction
        Int threadID = OActor.GetThreadID(akCaster)
        If threadID >= 0
            Actor[] threadActors = OThread.GetActors(threadID)
            Int slot = 0
            Int t = 0
            While t < threadActors.Length && slot < result.Length
                Actor candidate = threadActors[t]
                If candidate && candidate != PlayerRef && candidate != akCaster && !candidate.IsDead()
                    result[slot] = candidate
                    slot += 1
                EndIf
                t += 1
            EndWhile
            If slot > 0
                _Log("[SNBaka] _GetSexSceneNPCs: found " + slot + " NPC(s) via OStim thread " + threadID)
                Return
            EndIf
        EndIf
    EndIf

    ; [S331] SexLab thread roster first (same idea as the OStim path above): the cell scan below
    ; missed a partner not listed in the caster's cell (REV-196 dogfood, Ronja). Scan stays as fallback.
    Actor[] slActors = SkyrimNet_BakaSL.SceneActorsOf(akCaster)
    If slActors
        Int sSlot = 0
        Int s = 0
        While s < slActors.Length && sSlot < result.Length
            Actor sCand = slActors[s]
            If sCand && sCand != PlayerRef && sCand != akCaster && !sCand.IsDead()
                result[sSlot] = sCand
                sSlot += 1
            EndIf
            s += 1
        EndWhile
        If sSlot > 0
            _Log("[SNBaka] _GetSexSceneNPCs: found " + sSlot + " NPC(s) via SexLab thread roster -- S331")
            Return
        EndIf
    EndIf

    ; Resolve SexLab faction
    Faction slFaction = SexLabAnimatingFaction
    If !slFaction
        slFaction = SkyrimNet_BakaSL.AnimFaction()
    EndIf

    ; Need at least one faction to detect anything
    If !slFaction && !osStimFaction
        _Log("[SNBaka] _GetSexSceneNPCs: no sex faction resolved (no SexLab faction and OStim not installed)")
        Return
    EndIf

    Cell c = akCaster.GetParentCell()
    If !c
        Return
    EndIf

    Int slot  = 0
    Int total = c.GetNumRefs(62)
    Int i     = 0
    While i < total && slot < result.Length
        Actor candidate = c.GetNthRef(i, 62) as Actor
        If candidate && candidate != PlayerRef && !candidate.IsDead()
            Bool inScene = False
            If slFaction && candidate.GetFactionRank(slFaction) >= 0
                inScene = True
            EndIf
            If !inScene && osStimFaction && candidate.GetFactionRank(osStimFaction) >= 0
                inScene = True
            EndIf
            If inScene
                result[slot] = candidate
                slot += 1
            EndIf
        EndIf
        i += 1
    EndWhile
    _Log("[SNBaka] _GetSexSceneNPCs: found " + slot + " NPC(s) in scene")
EndFunction

; Applies a full sex-safe spank: impact + moan + tats + face marks + tears.
; akSpanker may be None (self-spank). No paired animation — safe inside sex scenes.
Function _SexSpank_Execute(Actor akSpanker, Actor akTarget)
    _ActionLaneFire(akSpanker, akTarget, "SexSpank") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)
    _Log("[SNBakaACT] _SexSpank ENTER")
    If !akTarget
        Return
    EndIf
    _PlaySpankSound(akTarget, SpankImpactSound)
    ApplySpankMark(akTarget)
    ApplyFaceMarks(akTarget)
    _StartTears(akTarget)
    String spankerName = "You"
    If akSpanker
        spankerName = akSpanker.GetDisplayName()
    EndIf
    Actor actor1 = akTarget
    If akSpanker
        actor1 = akSpanker
    EndIf
    SkyrimNetApi.RegisterEvent("baka_sex_spank", \
        spankerName + " spanks " + akTarget.GetDisplayName() + " during sex.", \
        actor1, akTarget)
    StorageUtil.SetFloatValue(None, "SkyrimNetSDB.LastSpankTime", Utility.GetCurrentGameTime())
EndFunction

; Secondary menu: who spanks the player?
Function _SexSpank_ShowByWhom(Actor[] sceneNPCs, Int npcCount)
    String info = "Spanked by: "
    If sceneNPCs[0]
        info += "1=" + sceneNPCs[0].GetDisplayName() + "  "
    EndIf
    If sceneNPCs[1]
        info += "2=" + sceneNPCs[1].GetDisplayName() + "  "
    EndIf
    If sceneNPCs[2]
        info += "3=" + sceneNPCs[2].GetDisplayName() + "  "
    EndIf
    info += "4=Yourself"
    _Notify(info)
    If !SexSpankByWhomMenu
        _SexSpank_Execute(None, PlayerRef)
        Return
    EndIf
    Int choice = SexSpankByWhomMenu.Show()
    If choice == 4
        Return  ; Cancel
    EndIf
    If choice == 3
        _SexSpank_Execute(None, PlayerRef)
        Return
    EndIf
    If choice < npcCount && sceneNPCs[choice]
        _SexSpank_Execute(sceneNPCs[choice], PlayerRef)
    EndIf
EndFunction

; Primary menu shown when the interact power fires during a sex scene.
; Collects all scene participants, shows a notification mapping numbers → names,
; then shows a menu (Person 1 / Person 2 / Person 3 / You / Cancel).
; Selecting "You" opens a second menu for who does the spanking.
Function SexSpank_ShowMenu(Actor akCaster)
    ; Cooldown check
    Float nowTime = Utility.GetCurrentGameTime()
    Float lastSpank = StorageUtil.GetFloatValue(None, "SkyrimNetSDB.LastSpankTime", 0.0)
    If nowTime - lastSpank < (fSpankCooldownSex / 86400.0)
        Return
    EndIf

    ; Collect NPCs in the sex scene
    Actor[] sceneNPCs = new Actor[3]
    _GetSexSceneNPCs(akCaster, sceneNPCs)

    ; Is the player also in the sex animation? Use the SAME both-framework check the power used to
    ; get here (SexLab AND OStim) — the old SexLab-only check made this False in OStim scenes.
    Bool playerInScene = IsInSexAnimation(PlayerRef)

    ; Count valid NPCs
    Int npcCount = 0
    If sceneNPCs[0]
        npcCount += 1
    EndIf
    If sceneNPCs[1]
        npcCount += 1
    EndIf
    If sceneNPCs[2]
        npcCount += 1
    EndIf

    If npcCount == 0 && !playerInScene
        Return
    EndIf

    ; ── PrismaUI path (async) ─────────────────────────────────────────────────
    If SNBakaUI.IsAvailable()
        _pendingSexCaster = akCaster
        _pendingSexNPC0   = sceneNPCs[0]
        _pendingSexNPC1   = sceneNPCs[1]
        _pendingSexNPC2   = sceneNPCs[2]
        _pendingTarget    = None  ; signals _DispatchSexSpankAction not interact

        ; Build JSON: {"names":["Lydia","Serana"],"playerInScene":true}
        String json = "{\"names\":["
        Bool first = True
        If sceneNPCs[0]
            json += "\"" + sceneNPCs[0].GetDisplayName() + "\""
            first = False
        EndIf
        If sceneNPCs[1]
            If !first
                json += ","
            EndIf
            json += "\"" + sceneNPCs[1].GetDisplayName() + "\""
            first = False
        EndIf
        If sceneNPCs[2]
            If !first
                json += ","
            EndIf
            json += "\"" + sceneNPCs[2].GetDisplayName() + "\""
        EndIf
        If playerInScene
            json += "],\"playerInScene\":true"
        Else
            json += "],\"playerInScene\":false"
        EndIf
        ; S418: the actors' ids (same order as the names) and the caster: the DLL runs _SexSpank_Execute on them
        ; directly. The old route (SendEvent -> _pendingSex*) never reached Papyrus in a three-person scene.
        String ids = ""
        Int k = 0
        While k < 3
            If sceneNPCs[k]
                If ids != ""
                    ids += ","
                EndIf
                ids += sceneNPCs[k].GetFormID()
            EndIf
            k += 1
        EndWhile
        json += ",\"ids\":[" + ids + "],\"caster\":[" + akCaster.GetFormID() + "]}"
        Debug.Trace("[SNBaka][SPANK] spank menu: " + npcCount + " partner(s), ids [" + ids + "] (S418)")
        SNBakaUI.ShowSexSpankMenu(json)
        _PushModeStates()   ; REV-147 Feature B: initial button state at panel open
        Return  ; result arrives via OnSNBakaMenuChoice
    EndIf

    ; ── Vanilla fallback ──────────────────────────────────────────────────────
    If !SexSpankWhoMenu
        Actor sexTarget = FindSexPartner(akCaster)
        If sexTarget && sexTarget != akCaster
            _SexSpank_Execute(akCaster, sexTarget)
        EndIf
        Return
    EndIf

    String info = "Spank: "
    If sceneNPCs[0]
        info += "1=" + sceneNPCs[0].GetDisplayName() + "  "
    EndIf
    If sceneNPCs[1]
        info += "2=" + sceneNPCs[1].GetDisplayName() + "  "
    EndIf
    If sceneNPCs[2]
        info += "3=" + sceneNPCs[2].GetDisplayName() + "  "
    EndIf
    If playerInScene
        info += "4=You"
    EndIf
    _Notify(info)

    Int choice = SexSpankWhoMenu.Show()

    If choice == 4
        Return
    EndIf
    If choice == 3
        If playerInScene
            _SexSpank_ShowByWhom(sceneNPCs, npcCount)
        EndIf
        Return
    EndIf
    If choice < npcCount && sceneNPCs[choice]
        _SexSpank_Execute(akCaster, sceneNPCs[choice])
    EndIf
EndFunction

; ---- LLM action callbacks (called from YAML via quest instance) ----
Function SpankButt_Action(Actor akInitiator, Actor akTarget)
    If akTarget && !_DeDEncounterRefused("SpankButt", akInitiator, akTarget)   ; S380 A4
        SpankTarget_Execute(akInitiator, akTarget, True)
    EndIf
EndFunction

Function SpankBreast_Action(Actor akInitiator, Actor akTarget)
    If akTarget && !_DeDEncounterRefused("SlapBreast", akInitiator, akTarget)   ; S380 A4
        BreastSlap_Execute(akInitiator, akTarget)
    EndIf
EndFunction

Function SlapFace_Action(Actor akInitiator, Actor akTarget)
    If akTarget && !_DeDEncounterRefused("SlapFace", akInitiator, akTarget)   ; S380 A4
        SlapFace_Execute(akInitiator, akTarget)
    EndIf
EndFunction

; ---- Decorators (Global) ----
String Function GetSpankState(Actor akActor) Global
    If !akActor
        Return "{}"
    EndIf
    Int    count       = StorageUtil.GetIntValue(akActor,   "SkyrimNetSDB.SpankCount",    0)
    Float  lastTime    = StorageUtil.GetFloatValue(akActor,  "SkyrimNetSDB.LastSpankTime", 0.0)
    String lastSpanker = StorageUtil.GetStringValue(akActor, "SkyrimNetSDB.LastSpanker",   "")
    String recency = "none"
    If lastTime > 0.0
        Float hoursSince = (Utility.GetCurrentGameTime() - lastTime) * 24.0
        If hoursSince < 0.5
            recency = "just now"
        ElseIf hoursSince < 2.0
            recency = "very recent"
        ElseIf hoursSince < 8.0
            recency = "recent"
        ElseIf hoursSince < 24.0
            recency = "hours ago"
        Else
            recency = "distant"
        EndIf
    EndIf
    Int heat = StorageUtil.GetIntValue(akActor, "SkyrimNetSDB.SpankHeat", 0)
    SkyrimNet_BakaIntegration q = SkyrimNet_BakaIntegration.GetMain()
    Int factor = 2
    If q
        factor = q.SpankTatIntensity
    EndIf
    String markLevel = "none"
    If heat >= factor * 3
        markLevel = "heavy"
    ElseIf heat >= factor * 2
        markLevel = "medium"
    ElseIf heat >= factor
        markLevel = "light"
    EndIf
    String json = "{"
    json += "\"has_been_spanked\":"     + (count > 0)   + ","
    json += "\"spank_count\":"          + count          + ","
    json += "\"last_spanker\":\""       + lastSpanker    + "\","
    json += "\"recency\":\""            + recency        + "\","
    json += "\"mark_level\":\""         + markLevel      + "\","
    json += "\"available_during_sex\":true"
    json += "}"
    Return json
EndFunction

; S460: one scan of the player's cell serves every render there for 10 s real time; one scan at a time (a call that finds one
; running uses the last result); the actors come from one native call (SNBakaUI.CraftingTemptationActors). Keys on None:
; SNBaka.Furn.Cell / .RT / .Busy, lists SNBaka.Furn.Actors / .Names / .Female.
Function _FurnScan(Actor akPlayer) Global
    Cell c = akPlayer.GetParentCell()
    If !c
        StorageUtil.FormListClear(None, "SNBaka.Furn.Actors")
        StorageUtil.StringListClear(None, "SNBaka.Furn.Names")
        StorageUtil.IntListClear(None, "SNBaka.Furn.Female")
        Return
    EndIf
    Float now = Utility.GetCurrentRealTime()
    Float at = StorageUtil.GetFloatValue(None, "SNBaka.Furn.RT", -1000.0)
    If at > now
        at = -1000.0    ; a stamp from an earlier game session
    EndIf
    If StorageUtil.GetFormValue(None, "SNBaka.Furn.Cell") == c && now - at < 10.0
        Return
    EndIf
    Float busy = StorageUtil.GetFloatValue(None, "SNBaka.Furn.Busy", -1000.0)
    If busy <= now && now - busy < 30.0
        Debug.Trace("[SNBaka] furniture scan already running - this call uses the last result (S460)")
        Return
    EndIf
    StorageUtil.SetFloatValue(None, "SNBaka.Furn.Busy", now)
    Actor[] found = SNBakaUI.CraftingTemptationActors(akPlayer)
    Int n = 0
    If found
        n = found.Length
    EndIf
    StorageUtil.FormListClear(None, "SNBaka.Furn.Actors")
    StorageUtil.StringListClear(None, "SNBaka.Furn.Names")
    StorageUtil.IntListClear(None, "SNBaka.Furn.Female")
    Int i = 0
    While i < n
        Actor a = found[i]
        If a
            StorageUtil.FormListAdd(None, "SNBaka.Furn.Actors", a, True)
            StorageUtil.StringListAdd(None, "SNBaka.Furn.Names", a.GetDisplayName(), True)
            StorageUtil.IntListAdd(None, "SNBaka.Furn.Female", (_SexOf(a) == 1) as Int, True)
        EndIf
        i += 1
    EndWhile
    StorageUtil.SetFormValue(None, "SNBaka.Furn.Cell", c)
    Float done = Utility.GetCurrentRealTime()
    StorageUtil.SetFloatValue(None, "SNBaka.Furn.RT", done)
    StorageUtil.SetFloatValue(None, "SNBaka.Furn.Busy", -1000.0)
    Debug.Trace("[SNBaka] furniture scan: " + n + " at crafting furniture, " + (done - now) + " s (S460)")
EndFunction

String Function GetNearbyFurnitureActors(Actor akActor) Global
    Actor akPlayer = Game.GetPlayer()
    If !akPlayer
        Return "[]"
    EndIf
    _FurnScan(akPlayer)
    String result = "["
    Bool first = True
    Int count = StorageUtil.FormListCount(None, "SNBaka.Furn.Actors")
    Int i = 0
    While i < count
        Actor target = StorageUtil.FormListGet(None, "SNBaka.Furn.Actors", i) as Actor
        ; Include the player (so a crafting player is a valid spank target); only exclude
        ; the speaker NPC.  Only alchemy labs / enchanting tables (the native's filter).
        If target && target != akActor
            Bool isFemale  = StorageUtil.IntListGet(None, "SNBaka.Furn.Female", i) == 1
            Bool tempting  = isFemale
            String sexStr  = "male"
            If isFemale
                sexStr = "female"
            EndIf
            String poseStr = "standing at an alchemy lab or enchanting table"
            If tempting
                ; Female bent over an alchemy lab / enchanting table - hips raised,
                ; backside presented. Strongly nudges the LLM toward spank_butt.
                poseStr = "bent over an alchemy lab or enchanting table, hips raised and backside presented - a near-irresistible invitation to be spanked"
            EndIf
            If !first
                result += ","
            EndIf
            result += "{\"name\":\"" + StorageUtil.StringListGet(None, "SNBaka.Furn.Names", i) + "\",\"sex\":\"" + sexStr + "\",\"state\":\"" + poseStr + "\""
            If tempting
                result += ",\"spank_temptation\":\"very_high\""
            EndIf
            result += "}"
            first = False
        EndIf
        i += 1
    EndWhile
    result += "]"
    Return result
EndFunction

; ---- Heat/stage helpers (Global) ----
Int Function GetHeatStage(Int heat, Int factor = 2) Global
    If factor <= 0
        Return 0
    EndIf
    If heat >= factor * 4
        Return 4
    ElseIf heat >= factor * 3
        Return 3
    ElseIf heat >= factor * 2
        Return 2
    ElseIf heat >= factor
        Return 1
    EndIf
    Return 0
EndFunction

String Function GetAssTatNameForStage(Int stage) Global
    If stage == 1
        Return "spank03"
    ElseIf stage == 2
        Return "spank01"
    ElseIf stage == 3
        Return "spank02"
    ElseIf stage == 4
        Return "spank_ass"
    EndIf
    Return ""
EndFunction

; ============================================================
; REV-63: DETECTION TRIGGERS (cum detection + FHU inflation)
; ============================================================
; PATTERN SOURCE (Task 1): the sdb_spanked/sdb_slapped path -- our own action
; scripts build a desc string and call SkyrimNetApi.RegisterEvent(eventType,
; desc, originator, target); the YAML trigger keys on eventType only. Here the
; SOURCE is a third-party ModEvent instead of our own code, so the inbound leg
; is RegisterForModEvent handlers (armed in _RegisterModEvents, re-armed from
; Setup()/OnUpdateGameTime like every other listener -- mod-event registrations
; do NOT survive save/load) and the outbound leg is the same RegisterEvent call.
;
; DEVIATION FLAGGED (Papyrus-only scope): the original build plan placed these in
; a NEW quest script (SkyrimNet_BakaDetection.psc) -- but a new script needs a
; new quest record in the esp to ever instantiate, which violates the
; no-esp-change rule. So the listeners live HERE, on the already-running main
; quest, per the spank-system precedent (folded into this same script). A
; future FOMOD module split is preserved by the docs/features/ membership map.
;
; DUAL-FRAMEWORK POSTURE (amendment 3b-ii): FHU awareness reads FHU's OWN state
; (StorageUtil sr.inflater.* keys) and does not care which framework fed FHU.
; FHU cues never assert WHY a level changed -- only WHAT the state shows.
; Cum cues: unified wording (iCumCueMode=0, default) never names a framework.

; S457 (module separation): the cum presence wrappers and the OCum forwarders moved to the Cum module's host
; (DeD_CumHost); the FHU wrapper to the FHU host. DeD_MCM asks DeDService's registry instead.

; ---- SEXLAB ORGASM-HOOK PROXY (amendment 2a-ii; verdict of record: PROXY) ----
; SexLab has NO dedicated cum-state API (no event/faction/spell surface; its
; cum overlays are mesh/particle only). sslThreadModel.SendThreadEvent
; (L2256-2273) broadcasts "Hook<Name>" ModEvents carrying (thread_id, HasPlayer)
; for the stage/animation lifecycle; StageEnd covers stage completions
; including the orgasm stage. Evidence supports the PROXY case: the cue rides
; "a SexLab scene reached release" and NEVER claims overlay application.
; numArg = thread_id (first numeric push, sslThreadModel L2266-2270).
; REV-65: signature derived from the sender's ACTUAL pushes (sslThreadModel
; PPLUS V2.18.1, SetupThreadEvent L2261-2268: PushInt(thread_id),
; PushBool(HasPlayer) -- 2 args). The rev-63 4-slot shape is retired.
; REV-133c Task 1.2 (ruled): the OnSLAnimationEnd listener is RETIRED with
; the whole aftermath chain (rider 2.5b; the motherboard recompile is the
; declared, receipted scope -- clean removal beats archaeology-dust).
Event OnSLStageEnd(Int aiThreadID, Bool abHasPlayer)
    ; S457: the cum leg of this event runs on the Cum host (DeD_CumHost.OnSLStageEnd); Baka keeps its strip sweep.
    ; [REV-187 / Spec ddng-force-strip-guard v1.2, Component 2.5 call site (b)] Scene teardown:
    ; sweep EVERY scene actor, victim and aggressor alike — DeD's strip session is "self-victim"
    ; (VictimRef == akActor in SkyrimNet_BakaSL.StripActor), so the strip can stick on either and
    ; the victim/aggressor distinction is unreliable. Idempotent; silent on clean/absent cases.
    Actor[] sceneActors = SkyrimNet_BakaSL.SLThreadPositions(aiThreadID)
    If sceneActors
        Int i = 0
        While i < sceneActors.Length
            SkyrimNet_BakaSL.ClearStaleDDStrip(sceneActors[i])
            SkyrimNet_BakaSL.NoteDDRedress(sceneActors[i])
            i += 1
        EndWhile
    EndIf
EndEvent

; [REV-187 / Spec ddng-force-strip-guard v1.2, Component 4 — Papyrus hit handler]
; The DeDService.dll guard sink attributes a DD-initiated armor UNEQUIP (stack walk) and emits
; "dd_guard_strip" (sender = the actor, strArg = the armor form's hex FormID). This handler is
; the spec's bounded, single-retry strip-cycle guard:
;   1. Within fDDGuardWindow (default 10s, real seconds vs the NoteDDRedress game-time stamp)
;      of the last redress AND zero DD devices on the actor (GetDevices().Length == 0) ->
;      re-equip the stripped item ONCE, log it.
;   2. One retry per redress per form (single-slot budget, cleared at each NoteDDRedress re-arm);
;      a second DD strip of the same form aborts the guard and defers to DD (no equip/unequip
;      war against DD's hook).
;   3. Preconditions fail (window expired / budget spent / devices present): log-only, human
;      reviews. Never suppress a DD action on a device-wearing actor (the constraint of
;      record, 2026-11-17).
Event OnDDGuardStrip(String asEventName, String asStrArg, Float afNumArg, Form akSender)
    Actor akActor = akSender as Actor
    If !akActor
        Return
    EndIf
    Armor[] devices = zadNativeFunctions.GetDevices(akActor)
    If devices && devices.Length > 0
        _Log("[SNBaka] DDGuard: devices present (" + devices.Length + ") on " + akActor.GetDisplayName() + " - deferred to DD, no retry (constraint of record)")
        Return
    EndIf
    Float fRedressAt = StorageUtil.GetFloatValue(akActor, "SNBaka.DDGuardRedressAt", -1.0)
    Float fWindow = StorageUtil.GetFloatValue(None, "SNBaka.DDGuardWindow", 10.0) / 86400.0 ; real seconds -> game-time days
    If fRedressAt < 0.0 || (Utility.GetCurrentGameTime() - fRedressAt) > fWindow
        _Log("[SNBaka] DDGuard: window expired (or never armed) on " + akActor.GetDisplayName() + " - log-only, no retry")
        Return
    EndIf
    Int iForm = _HexToInt(asStrArg)
    Form akStripped = Game.GetForm(iForm)
    If !akStripped || akActor.GetItemCount(akStripped) <= 0
        _Log("[SNBaka] DDGuard: stripped form " + asStrArg + " not resolvable/in inventory on " + akActor.GetDisplayName() + " - log-only")
        Return
    EndIf
    If StorageUtil.GetIntValue(akActor, "SNBaka.DDGuardRetriedForm", 0) == iForm
        _Log("[SNBaka] DDGuard: second DD strip of " + asStrArg + " on " + akActor.GetDisplayName() + " - budget spent, deferring to DD (no equip war)")
        Return
    EndIf
    akActor.EquipItem(akStripped, True)
    StorageUtil.SetIntValue(akActor, "SNBaka.DDGuardRetriedForm", iForm)
    _Log("[SNBaka] DDGuard: DD force-stripped " + akStripped.GetName() + " (" + asStrArg + ") off " + akActor.GetDisplayName() + " within the redress window - re-equipped ONCE (single retry)")
EndEvent

; [REV-187] hex FormID string -> int (the DLL strArg is "{:08X}"); handles an optional 0x
; prefix and mixed case. Pure Papyrus, no plugin dependency.
Int Function _HexToInt(String asHex) Global
    String s = asHex
    If StringUtil.GetNthChar(s, 0) == "0" && (StringUtil.GetNthChar(s, 1) == "x" || StringUtil.GetNthChar(s, 1) == "X")
        s = StringUtil.Substring(s, 2, 0)
    EndIf
    Int v = 0
    Int i = 0
    Int n = StringUtil.GetLength(s)
    While i < n
        v = v * 16 + _HexDigit(StringUtil.GetNthChar(s, i))
        i += 1
    EndWhile
    Return v
EndFunction

Int Function _HexDigit(String c) Global
    If c == "0"
        Return 0
    ElseIf c == "1"
        Return 1
    ElseIf c == "2"
        Return 2
    ElseIf c == "3"
        Return 3
    ElseIf c == "4"
        Return 4
    ElseIf c == "5"
        Return 5
    ElseIf c == "6"
        Return 6
    ElseIf c == "7"
        Return 7
    ElseIf c == "8"
        Return 8
    ElseIf c == "9"
        Return 9
    ElseIf c == "a" || c == "A"
        Return 10
    ElseIf c == "b" || c == "B"
        Return 11
    ElseIf c == "c" || c == "C"
        Return 12
    ElseIf c == "d" || c == "D"
        Return 13
    ElseIf c == "e" || c == "E"
        Return 14
    ElseIf c == "f" || c == "F"
        Return 15
    EndIf
    Return 0
EndFunction

; ---- REV-149: FHU v2 ENTRY-AROUSAL CAPTURE bracket (user rulings a/b + the
; mid-REV-149 hook-choice ruling) ----
; HookAnimationStart / HookAnimationEnd: SexLab non-blocking hook ModEvents
; (SexLabFramework.psc doc block L163-164, PPLUS V2.18.1), same 2-push payload
; as the proven HookStageEnd binding (sslThreadModel SetupThreadEvent:
; PushInt(thread_id), PushBool(HasPlayer)). CAPTURE-ONLY: these handlers never
; drive FHU inflation (the OStim parity ruling -- capture-only, no fill-driving).
; S347 (DeD Downed A4 leg 4b, spec 19.2): DeDDowned.dll runs the encounter after the player goes down; each turn arrives
; as DeD_DownedVictorJoin per victor (sender = the victor) and then DeD_DownedVictorTurn (sender = the downed target,
; strArg "sex|<count>"). The scene goes through _StartSexScene, so the scene hand-off (SkyrimNet-SexLab Integration /
; OStimNet) and its settings apply; DeDDowned.dll watches the target's scene to end the turn.
; S349 (DeD Downed A4 leg 4d, spec 8): Baka Tie Up is a DeDService restraint (source baka_tie) while DeD Downed is
; active; when it ends there (its game time ran out, or the DeD Downed page's Free from restraints) the tie ends here.
; S359: a fresh DeD Downed down (any reason) - creature escalation waits fFreshDownGraceDuration so the collapse can settle
; (the grace once read the Acheron bridge's SNAcheron.FreshDownRT stamp).
; S381 AE6 (a tester's log: a creature that won an escalation was calmed at 19:26:53, the player stood up on DeD's timer
; at 19:32:32, and the creature stayed calmed until the panic button at 19:44:12 - "they act like besties"): the winner
; of a struggle / escalation keeps aggression 0, the Calm spell and relationship rank 4 with its victim
; (SNBaka.GroundWindowAggressor) until the victim is freed. Only _ForceRecover (Baka's own Help Up / Release) lifted
; that. DeD Downed's own ends of a down (its timer, the fade, a heal, a rescue) now lift it too.
; S384 (user ruling 6, a setting, default off): DeD Downed asks for an assault bounty when the player forced a struggle or
; a scene on a downed person who was not their enemy. The amount comes in the string argument.
Event OnDeDBounty(String asEventName, String asStrArg, Float afNumArg, Form akSender)
    Actor v = akSender as Actor
    Int gold = asStrArg as Int
    If !v || gold <= 0
        Return
    EndIf
    Faction cf = v.GetCrimeFaction()
    If cf
        cf.ModCrimeGold(gold, True)
        Debug.Trace("[SNBaka][DOWNED] assault bounty: " + gold + " gold with " + cf + " for " + v.GetDisplayName() + " -- S384")
    Else
        Debug.Trace("[SNBaka][DOWNED] assault bounty: " + v.GetDisplayName() + " has no crime faction - none added -- S384")
    EndIf
EndEvent

Event OnDeDRecovered(String asEventName, String asStrArg, Float afNumArg, Form akSender)
    Actor a = akSender as Actor
    If a && asEventName == "DeD_Recovered"   ; S397: the down is over - its ally links and Baka's scene-hold flag go
        If StorageUtil.GetIntValue(a, "SNBaka.DDScenePacify", 0) == 1
            StorageUtil.UnsetIntValue(a, "SNBaka.DDScenePacify")
            Debug.Trace("[SNBaka][DOWNED] scene-hold flag cleared with the down: " + a.GetDisplayName() + " -- S397")
        EndIf
        If StorageUtil.GetIntValue(a, "SNBaka.CaptureHeld", 0) == 1 && asStrArg != "panic"   ; S399: a capture keeps its links
            Debug.Trace("[SNBaka][DOWNED] " + a.GetDisplayName() + " is a captive - the capture's links stay until Release or Help Up -- S399")
        Else
            _AllyUndo(a, "the down ended (" + asStrArg + ")")
            StorageUtil.UnsetIntValue(a, "SNBaka.CaptureHeld")
            StorageUtil.SetIntValue(a, "SNBaka.Captive", 0)   ; S399: the scene's "subdued captive" ends with the down
        EndIf
        If a == PlayerRef
            _AllySweepStale("you are up")
        EndIf
    EndIf
    If a == PlayerRef && asEventName == "DeD_Recovered"
        _DeDPaceClear("the down is over", False)   ; S395
    EndIf
    If a
        ; S386: an interrupted DeD encounter struggle could leave its two markers behind.
        ; S388 A5: only on the final recovery (DeD_Recovered) of someone no running encounter holds - inside an encounter
        ; a companion is stood up and put back down, and that fired this in the middle of a struggle.
        If StorageUtil.GetIntValue(a, "SNBaka.DDEncStruggle", 0) == 1 || StorageUtil.HasFloatValue(a, "SNBaka.DDEscapeChance")
            String encRole = DeDService.GetEncounterRole(a)
            If asEventName == "DeD_Recovered" && encRole == ""
                StorageUtil.UnsetIntValue(a, "SNBaka.DDEncStruggle")
                StorageUtil.UnsetFloatValue(a, "SNBaka.DDEscapeChance")
                Debug.Trace("[SNBaka][DOWNED] leftover encounter-struggle markers cleared on " + a.GetDisplayName() + " (" + asEventName + ") -- S386")
            Else
                Debug.Trace("[SNBaka][DOWNED] encounter-struggle markers kept on " + a.GetDisplayName() + " (" + asEventName + ", encounter role '" + encRole + "') -- S388 A5")
            EndIf
        EndIf
        _ReleaseAggressorBond(a, asEventName + " " + asStrArg)
        If asEventName == "DeD_Recovered"   ; S498: the down is over - stripped clothes come back
            If a == PlayerRef
                If StorageUtil.FormListCount(PlayerRef, "SNBaka.ClothesHeld") > 0 && StorageUtil.GetIntValue(PlayerRef, "SNBaka.ClothesKeep", 0) == 0
                    ClothesReturn("the down is over")
                EndIf
            ElseIf StorageUtil.FormListCount(a, "SNBaka.StripQueue") > 0
                If _StripTimed(a)
                    _StripRestoreQueue(a, "the down is over")
                Else
                    Debug.Trace("[SNBaka] the down is over for " + a.GetDisplayName() + ": stripped by you, they stay stripped until you give the clothes back -- S498b")
                EndIf
            EndIf
        EndIf
    EndIf
EndEvent

Function _ReleaseAggressorBond(Actor akVictim, String asWhy)
    If !(StorageUtil.GetFormValue(akVictim, "SNBaka.GroundWindowAggressor") as Actor)
        Return
    EndIf
    ; Baka's own flow on the victim (a struggle, a scene) finishes first
    Int waited = 0
    While (IsActorLocked(akVictim) || IsInSexAnimation(akVictim)) && waited < 180
        Utility.Wait(1.0)
        waited += 1
    EndWhile
    Utility.Wait(1.0)   ; S388 B2: the engine can report the old bleedout for a moment after the recovery
    If _IsDownedAny(akVictim)
        Debug.Trace("[SNBaka] aggressor bond stays: " + akVictim.GetDisplayName() + " is down again (" + asWhy + ") -- S381 AE6")
        Return
    EndIf
    Actor threat = StorageUtil.GetFormValue(akVictim, "SNBaka.GroundWindowAggressor") as Actor
    If !threat
        Return   ; Baka's own recovery lifted it meanwhile
    EndIf
    _PacifyActor(threat, False)
    If threat.GetRelationshipRank(akVictim) == 4
        threat.SetRelationshipRank(akVictim, 0)
        If akVictim != PlayerRef
            akVictim.SetRelationshipRank(threat, 0)
        EndIf
    EndIf
    _ClearAggressorBonds(akVictim)
    StorageUtil.SetFormValue(akVictim, "SNBaka.GroundWindowAggressor", None)
    If !threat.IsDead()
        threat.EvaluatePackage()
    EndIf
    Debug.Trace("[SNBaka] aggressor bond lifted: " + threat.GetDisplayName() + " is free of " + akVictim.GetDisplayName() + " (" + asWhy + ", waited " + waited + " s) -- S381 AE6")
EndFunction

Event OnDeDDownedStamp(String asEventName, String asStrArg, Float afNumArg, Form akSender)
    Actor a = akSender as Actor
    If a
        StorageUtil.SetFloatValue(a, "SNBaka.FreshDownRT", Utility.GetCurrentRealTime())
    EndIf
EndEvent

Event OnDeDRestraintChanged(String asEventName, String asStrArg, Float afNumArg, Form akSender)
    Actor a = akSender as Actor
    If !a || StringUtil.Find(asStrArg, "off:") != 0 || StringUtil.Find(asStrArg, "baka_tie") < 0
        Return
    EndIf
    If StorageUtil.GetIntValue(a, "SNBaka.Tied", 0) == 1
        StorageUtil.SetIntValue(a, "SNBaka.Tied", 0)
        StorageUtil.SetFloatValue(a, "SNBaka.TiedUntilGT", 0.0)
        StorageUtil.SetStringValue(a, "SNBaka.DownPose", "")
        If DeDService.IsDowned(a)
            Debug.SendAnimationEvent(a, "BleedoutStart")
        EndIf
        Debug.Trace("[SNBaka][DOWNED] tie on " + a.GetDisplayName() + " ended by DeDService (" + asStrArg + ") -- S349")
    EndIf
EndEvent

; S351 (DeD Downed spec 20, D-A65): a victor's outcome owned by Baka. DeDDowned.dll sends DeD_DownedVictorJoin
; (sender = the victor) and then DeD_DownedVictorAct (sender = the downed target, strArg = the outcome key).
; S374 AA6: the encounter was interrupted by a third party - the running turn's scene (if any) stops; the victim stays
; down (DeD Downed holds them)
Event OnDeDEncounterInterrupted(String asEventName, String asStrArg, Float afNumArg, Form akSender)
    Actor target = akSender as Actor
    If !target
        Return
    EndIf
    Debug.Trace("[SNBaka][DOWNED] encounter interrupted during " + asStrArg + " on " + target.GetDisplayName() + " - the scene stops -- S374 AA6")
    _StopSexScene(target)
EndEvent

; S374 27.6: a companion acts on a beaten enemy (DeD Downed's companion decision). DeDDowned.dll sends
; DeD_DownedVictorJoin for the companion first (the same list a victor's outcome uses), then this with the outcome.
Event OnDeDCompanionSpoils(String asEventName, String asStrArg, Float afNumArg, Form akSender)
    Actor e = akSender as Actor
    String act = asStrArg
    Actor c = None
    If StorageUtil.FormListCount(PlayerRef, "SNBaka.DDTurnVictors") > 0
        c = StorageUtil.FormListGet(PlayerRef, "SNBaka.DDTurnVictors", 0) as Actor
    EndIf
    StorageUtil.FormListClear(PlayerRef, "SNBaka.DDTurnVictors")
    If !e
        Return
    EndIf
    If !c
        Debug.Trace("[SNBaka][DOWNED] companion spoils " + act + ": no companion -- S374 27.6")
        Return
    EndIf
    Debug.Trace("[SNBaka][DOWNED] companion spoils: " + c.GetDisplayName() + " -> " + act + " on " + e.GetDisplayName() + " -- S374 27.6")
    If act == "sex"
        Escalate_Execute(c, e)
    ElseIf act == "harass"
        Investigate_Execute(c, e)
    ElseIf act == "tie"
        TieUp_Execute(c, e)
    ElseIf act == "strip"
        _Strip_Execute(c, e)
    ElseIf act == "execute"
        Idle km = DeDService.DownedKillMove(c)
        If km
            c.PlayIdleWithTarget(km, e)
            Utility.Wait(3.0)
        EndIf
        If !e.IsDead()
            e.Kill(c)
        EndIf
    EndIf
EndEvent

; S432 "Tie up" as a victor's outcome. A companion: the existing tie (TieUp_Execute). The player: the tying itself plays
; here; the bonds, the pose and the way out are DeDDowned.dll's, which sets DeDService's restraint "baka_tie" when it hears
; that this is done. SNBaka.Tied lets Baka's Untie work on the player (it ends with the restraint, OnDeDRestraintChanged).
Bool Function _DDTieUp(Actor akVictor, Actor akTarget)
    If _ChildBoundaryRefused(akVictor, akTarget, "DeDTieUp") || _IsCreatureActor(akVictor) || akVictor.IsDead()
        Debug.Trace("[SNBaka][DOWNED] tie refused: " + akVictor.GetDisplayName() + " on " + akTarget.GetDisplayName() + " -- S432")
        Return False
    EndIf
    If akTarget != PlayerRef
        TieUp_Execute(akVictor, akTarget)
        Return StorageUtil.GetIntValue(akTarget, "SNBaka.Tied", 0) == 1
    EndIf
    ; the watchers stand 380-470 units off: walk over first, 5 s at most
    akVictor.SheatheWeapon()
    Int w = 0
    If akVictor.GetDistance(akTarget) > 160.0
        akVictor.PathToReference(akTarget, 1.0)
        While w < 10 && akVictor.GetDistance(akTarget) > 160.0 && !akVictor.IsDead()
            Utility.Wait(0.5)
            w += 1
        EndWhile
    Else
        Utility.Wait(0.8)
    EndIf
    Debug.SendAnimationEvent(akVictor, "Babo_Kneel")
    Utility.Wait(2.0)
    Debug.SendAnimationEvent(akVictor, "IdleForceDefaultState")
    If akVictor.IsDead() || !DeDService.IsDowned(akTarget)
        Debug.Trace("[SNBaka][DOWNED] tie broken off: the victor is dead or you are up -- S432")
        Return False
    EndIf
    StorageUtil.SetIntValue(akTarget, "SNBaka.Tied", 1)
    SkyrimNetApi.RegisterEvent("baka_tied", akVictor.GetDisplayName() + " binds the beaten " + akTarget.GetDisplayName() + " hand and foot.", akVictor, akTarget)
    Debug.Trace("[SNBaka][DOWNED] tie done: " + akVictor.GetDisplayName() + " bound " + akTarget.GetDisplayName() + " -- S432")
    Return True
EndFunction

Event OnDeDVictorAct(String asEventName, String asStrArg, Float afNumArg, Form akSender)
    Actor target = akSender as Actor
    Actor v = None
    If StorageUtil.FormListCount(PlayerRef, "SNBaka.DDTurnVictors") > 0
        v = StorageUtil.FormListGet(PlayerRef, "SNBaka.DDTurnVictors", 0) as Actor
    EndIf
    StorageUtil.FormListClear(PlayerRef, "SNBaka.DDTurnVictors")
    If !target || !v
        Debug.Trace("[SNBaka][DOWNED] victor outcome " + asStrArg + " ignored: no target or victor -- S351")
        Return
    EndIf
    Debug.Trace("[SNBaka][DOWNED] victor outcome: " + v.GetDisplayName() + " -> " + asStrArg + " on " + target.GetDisplayName() + " -- S351")
    ; S377 AC4 (b) + the defeat history: DeDDowned.dll hears when the outcome is done ("action|ok|detail") - the turn then
    ; ends 6 s later instead of running its whole clock; a tattoo / makeup reports what was applied and where (AC4d: an
    ; encounter's ink and paint prefer the face or body)
    String doneOk = "1"
    String doneWhat = ""
    If asStrArg == "strip"
        _Strip_Execute(v, target)
    ElseIf asStrArg == "tattoo" || asStrArg == "makeup"
        ; S457: the SlaveTats module's host answers these acts itself (DeD_SlaveTatsHost.OnDeDVictorActST)
        If DeDService.ModuleActive("slavetats")
            Debug.Trace("[SNBaka][DOWNED] victor outcome " + asStrArg + ": the SlaveTats host answers -- S457")
            Return
        EndIf
        doneOk = "0"
    ElseIf asStrArg == "tie"    ; S432
        If !_DDTieUp(v, target)
            doneOk = "0"
        EndIf
    ElseIf asStrArg == "sell"    ; S371 (slavery hand-offs spec 7.2)
        StorageUtil.SetStringValue(PlayerRef, "SNBaka.SaleWhy", "")
        If !_DDSellToSlavery(v, target)   ; S456 R-SA3: no buyer - DeD Defeat keeps the encounter going
            doneOk = "0"
            doneWhat = StorageUtil.GetStringValue(PlayerRef, "SNBaka.SaleWhy", "")
        EndIf
    ElseIf asStrArg == "enslave"    ; S371
        StorageUtil.SetStringValue(PlayerRef, "SNBaka.SaleWhy", "")
        If !_DDEnslave(v, target)   ; S456
            doneOk = "0"
            doneWhat = StorageUtil.GetStringValue(PlayerRef, "SNBaka.SaleWhy", "")
        EndIf
    ElseIf asStrArg == "execute"
        ; the user allowed it (level above Never, default Never): the player too (spec 20.1); not Execute_Execute,
        ; which never targets the player and asks its own confirmation
        Idle km = DeDService.DownedKillMove(v)
        If km
            v.PlayIdleWithTarget(km, target)
            Utility.Wait(3.0)
        EndIf
        If !target.IsDead()
            target.Kill(v)
        EndIf
        Debug.Trace("[SNBaka][DOWNED] victor execute: kill move=" + (km != None) + " dead=" + target.IsDead() + " -- S351")
    Else
        Debug.Trace("[SNBaka][DOWNED] victor outcome " + asStrArg + " unknown -- S351")
        doneOk = "0"
    EndIf
    target.SendModEvent("DeD_DownedVictorActDone", asStrArg + "|" + doneOk + "|" + doneWhat)
    Debug.Trace("[SNBaka][DOWNED] victor outcome done: " + asStrArg + " ok=" + doneOk + " " + doneWhat + " -- S377 AC4")
EndEvent

Event OnDeDVictorJoin(String asEventName, String asStrArg, Float afNumArg, Form akSender)
    Actor v = akSender as Actor
    If v
        StorageUtil.FormListAdd(PlayerRef, "SNBaka.DDTurnVictors", v, False)
    EndIf
EndEvent

Event OnDeDVictorTurn(String asEventName, String asStrArg, Float afNumArg, Form akSender)
    Actor target = akSender as Actor
    Int n = StorageUtil.FormListCount(PlayerRef, "SNBaka.DDTurnVictors")
    If !target || n <= 0
        StorageUtil.FormListClear(PlayerRef, "SNBaka.DDTurnVictors")
        Debug.Trace("[SNBaka][DOWNED] encounter turn ignored: no target or no victors -- S347")
        Return
    EndIf
    Actor[] actors = PapyrusUtil.ActorArray(n + 1)
    actors[0] = target
    String names = ""
    Int i = 0
    While i < n
        actors[i + 1] = StorageUtil.FormListGet(PlayerRef, "SNBaka.DDTurnVictors", i) as Actor
        If actors[i + 1]
            If names != ""
                names += " and "
            EndIf
            names += actors[i + 1].GetDisplayName()
        EndIf
        i += 1
    EndWhile
    StorageUtil.FormListClear(PlayerRef, "SNBaka.DDTurnVictors")
    ; S395: "kind|n|chance|pace" - the scene pace DeD Downed asks for this turn (encounter.scenepace, 1 = none). A new
    ; turn first takes back any pace an earlier turn's scene still holds.
    _DeDPaceClear("a new turn", False)
    Float pace = 1.0
    String[] pp = StringUtil.Split(asStrArg, "|")
    If pp.Length >= 4
        pace = pp[3] as Float
    EndIf
    StorageUtil.SetFloatValue(PlayerRef, "SNBaka.DDScenePace", pace)
    ; S363 (DeD Downed flow, user rulings R1-R3): "struggle|n" = this victim's first scene this encounter - the struggle
    ; and the chokedown come first; "sex|n" = straight to the scene
    If StringUtil.Find(asStrArg, "struggle") == 0 && actors[1]
        ; S378: "struggle|n|chance" - DeD Downed's struggle.npcwin, the victim's chance to break free (not the player)
        Float escape = -1.0
        String[] parts = StringUtil.Split(asStrArg, "|")
        If parts.Length >= 3
            escape = parts[2] as Float
        EndIf
        _DeDEncounterStruggle(actors, target, names, escape)
        Return
    EndIf
    _DeDEncounterScene(actors, target, names)
EndEvent

; S363 (DeD Downed flow): the victors' aggressive scene on the downed victim (the S347 turn, now shared)
Function _DeDEncounterScene(Actor[] akActors, Actor akTarget, String asNames)
    Int ci = 0   ; S432
    While ci < akActors.Length
        If _ChildBoundaryRefused(akActors[ci], akTarget, "DeDEncounterScene")
            Debug.Trace("[SNBaka][DOWNED] encounter scene: child boundary - no scene -- S432")
            Return
        EndIf
        ci += 1
    EndWhile
    Int tid = _StartSexScene(akActors, akTarget, akActors[1], "", "aggressive")
    Debug.Trace("[SNBaka][DOWNED] encounter turn: " + asNames + " with " + akTarget.GetDisplayName() + " -> scene " + tid + " -- S347 / S363")
    If tid >= 0
        SkyrimNetApi.RegisterEvent("baka_sexlab_trigger", asNames + " take the beaten " + akTarget.GetDisplayName() + " where they lie.", akActors[1], akTarget)
        _DeDPaceScene(akActors)   ; S395
    EndIf
EndFunction

; S395 (user: "Speed up scenes"; "Just make sure the setting doesn't stick afterward if it clashes with player
; settings"): SkyrimNet SexLab paces a scene by its actors' enjoyment. For an encounter scene DeD adds a rate modifier
; under its own source name "ded_encounter" (SkyrimNet_SexLab_OrgasmEngine.SetRateModifier) on each actor once the
; engine runs the scene - the integration's own settings are never touched, and the modifier is taken off again when the
; scene ends (HookAnimationEnd), when the next turn starts, when DeD ends the down, and at every load.
Function _DeDPaceScene(Actor[] akActors)
    Float pace = StorageUtil.GetFloatValue(PlayerRef, "SNBaka.DDScenePace", 1.0)
    If pace <= 1.01 || !Game.IsPluginInstalled("SkyrimNet_SexLab.esp")
        Return
    EndIf
    Int waited = 0
    While waited < 20 && akActors[0] && !SkyrimNet_SexLab_OrgasmEngine.IsManaged(akActors[0])
        Utility.Wait(1.0)
        waited += 1
    EndWhile
    Int i = 0
    Int n = 0
    While i < akActors.Length
        Actor a = akActors[i]
        If a && !a.IsDead() && SkyrimNet_SexLab_OrgasmEngine.IsManaged(a)
            SkyrimNet_SexLab_OrgasmEngine.SetRateModifier(a, "ded_encounter", pace)
            StorageUtil.FormListAdd(PlayerRef, "SNBaka.DDPaced", a, False)
            n += 1
        EndIf
        i += 1
    EndWhile
    Debug.Trace("[SNBaka][DOWNED] scene pace x" + pace + " on " + n + " actor(s) (ded_encounter, until the scene ends) -- S395")
EndFunction

Function _DeDPaceClear(String asWhy, Bool abOnlyIdle)
    Int n = StorageUtil.FormListCount(PlayerRef, "SNBaka.DDPaced")
    If n <= 0 || !Game.IsPluginInstalled("SkyrimNet_SexLab.esp")
        Return
    EndIf
    Int cleared = 0
    Int i = n - 1
    While i >= 0
        Actor a = StorageUtil.FormListGet(PlayerRef, "SNBaka.DDPaced", i) as Actor
        If !a || !abOnlyIdle || !IsInSexAnimation(a)
            If a
                SkyrimNet_SexLab_OrgasmEngine.ClearRateModifier(a, "ded_encounter")
            EndIf
            StorageUtil.FormListRemoveAt(PlayerRef, "SNBaka.DDPaced", i)
            cleared += 1
        EndIf
        i -= 1
    EndWhile
    If cleared > 0
        Debug.Trace("[SNBaka][DOWNED] scene pace taken off " + cleared + " actor(s) (" + asWhy + ") -- S395")
    EndIf
EndFunction

; S363 (DeD Downed flow, user rulings R1-R3): exactly one Baka struggle and chokedown before a victim's first scene in a
; DeD encounter. The struggle is Baka's 5-stage grapple with the victim's QTE (the player plays it when the player is
; the victim, R2). A victim who wins breaks free; otherwise the chokedown (Baka's strangle pair, as _DoEscalation)
; and then the aggressive scene with every victor of the turn. DeDDowned.dll is told the result (DeD_DownedStruggle,
; sender = the victim: won / escaped / direct). Not _DoEscalation itself: that opens the Magelight encounter wizard for
; a player victim and runs _Recover (a get-up) first.
Function _DeDEncounterStruggle(Actor[] akActors, Actor akTarget, String asNames, Float afEscape = -1.0)
    Actor victor = akActors[1]
    Debug.Trace("[SNBaka][DOWNED] encounter struggle: " + victor.GetDisplayName() + " grapples " + akTarget.GetDisplayName() + " -- S363")
    Int ci = 0   ; S432: a child boundary refusal ends the turn here - it used to share the "no lock" way to the scene
    While ci < akActors.Length
        If _ChildBoundaryRefused(akActors[ci], akTarget, "DeDEncounterStruggle")
            Debug.Trace("[SNBaka][DOWNED] encounter struggle: child boundary - no struggle and no scene -- S432")
            Return
        EndIf
        ci += 1
    EndWhile
    If !LockBoth(victor, akTarget)
        Debug.Trace("[SNBaka][DOWNED] encounter struggle: no lock - straight to the scene -- S363")
        akTarget.SendModEvent("DeD_DownedStruggle", "direct")
        _DeDEncounterScene(akActors, akTarget, asNames)
        Return
    EndIf
    RecordAnimation(victor, "Struggle", akTarget.GetDisplayName())
    RecordAnimation(akTarget, "Struggle", victor.GetDisplayName())
    _CueOngoing("baka_forced", victor.GetDisplayName() + " grapples the beaten " + akTarget.GetDisplayName() + " - the stronger will decides the terms.", victor, akTarget)
    _StartTears(akTarget)
    If bExpressionsEnabled
        _ApplyMoodExpression(akTarget, "afraid")
    EndIf
    String[] a1 = new String[5]
    String[] a2 = new String[5]
    a1[0] = "Babo_Struggle_S01_A02"
    a1[1] = "Babo_Struggle_S02_A02"
    a1[2] = "Babo_Struggle_S03_A02"
    a1[3] = "Babo_Struggle_S04_A02"
    a1[4] = "Babo_Struggle_S05_A02"
    a2[0] = "Babo_Struggle_S01_A01"
    a2[1] = "Babo_Struggle_S02_A01"
    a2[2] = "Babo_Struggle_S03_A01"
    a2[3] = "Babo_Struggle_S04_A01"
    a2[4] = "Babo_Struggle_S05_A01"
    Float yFront = fStruggleSep_NPC
    If akTarget == PlayerRef
        yFront = fStruggleSep_PCVic
    EndIf
    StorageUtil.SetIntValue(akTarget, "SNBaka.DDEncStruggle", 1)   ; S363 V1: a win keeps them down (_OnVictimWon)
    ; S378 (user: "influence how likely it is for defeated characters to win struggles (not the player)"): DeD Downed's
    ; chance for this victim replaces the general NPC escape chance in this struggle's roll; the player plays the QTE
    If afEscape >= 0.0 && akTarget != PlayerRef
        StorageUtil.SetFloatValue(akTarget, "SNBaka.DDEscapeChance", afEscape)
        Debug.Trace("[SNBaka][DOWNED] encounter struggle: " + akTarget.GetDisplayName() + " breaks free at " + afEscape + "% (DeD Downed) -- S378")
    EndIf
    PlayPairedSequence(victor, akTarget, fStruggleLeft, yFront, 0.0, a1, a2, fSequenceStageTimer, True)
    StorageUtil.UnsetIntValue(akTarget, "SNBaka.DDEncStruggle")
    StorageUtil.UnsetFloatValue(akTarget, "SNBaka.DDEscapeChance")
    _bQTEDefeated = False
    If _bAELVictimEscaped
        Debug.Trace("[SNBaka][DOWNED] encounter struggle: " + akTarget.GetDisplayName() + " broke free -- S363")
        _CueResistOutcome("baka_forced", victor, akTarget)
        If bExpressionsEnabled
            _ClearExpression(akTarget)
        EndIf
        UnlockBoth(victor, akTarget)
        akTarget.SendModEvent("DeD_DownedStruggle", "escaped")
        Return
    EndIf
    akTarget.SendModEvent("DeD_DownedStruggle", "won")
    ; the chokedown: Baka's strangle pair over the beaten victim (the _DoEscalation placement and animations)
    Float angZ = akTarget.GetAngleZ()
    Float defDist = fEscalDist_NPC
    If akTarget == PlayerRef
        defDist = fEscalDist_PCVic
    EndIf
    Float ox   = SNBakaUI.GetOffset("Escalation", "x", 0.0)
    Float oy   = SNBakaUI.GetOffset("Escalation", "y", defDist)
    Float oz   = SNBakaUI.GetOffset("Escalation", "z", 0.0)
    Float orot = SNBakaUI.GetOffset("Escalation", "rot", 180.0)
    Float offX = (oy * Math.Sin(angZ)) + (ox * Math.Cos(angZ))
    Float offY = (oy * Math.Cos(angZ)) - (ox * Math.Sin(angZ))
    victor.MoveTo(akTarget, offX, offY, 0.0, False)
    Utility.Wait(0.1)
    victor.SetPosition(victor.GetPositionX(), victor.GetPositionY(), akTarget.GetPositionZ() + oz)
    victor.SetAngle(0.0, 0.0, angZ + orot)
    akTarget.SetAngle(0.0, 0.0, angZ)
    Debug.SendAnimationEvent(victor, "Babo_DefeatResist_A2_S1")
    Debug.SendAnimationEvent(akTarget, "Babo_DefeatResist_A1_S1")
    _StartTears(akTarget)
    SkyrimNetApi.RegisterEvent("baka_escalate", victor.GetDisplayName() + " pins the beaten " + akTarget.GetDisplayName() + " by the throat and chokes the last fight out of them.", victor, akTarget)
    _WaitOrAbort(victor, akTarget, 8.0)
    Debug.SendAnimationEvent(victor, "IdleForceDefaultState")
    Debug.SendAnimationEvent(akTarget, "IdleForceDefaultState")
    Utility.Wait(0.5)
    UnlockBoth(victor, akTarget)
    Debug.Trace("[SNBaka][DOWNED] encounter struggle: chokedown done - the scene -- S363")
    _DeDEncounterScene(akActors, akTarget, asNames)
EndFunction

Event OnSLAnimationStart(Int aiThreadID, Bool abHasPlayer)
    _HandOffClaimThread(aiThreadID)   ; S333 (S457: the FHU entry capture runs on the FHU host)
EndEvent

Event OnSLAnimationEnd(Int aiThreadID, Bool abHasPlayer)   ; S457: the FHU leg runs on the FHU host
    If StorageUtil.FormListCount(PlayerRef, "SNBaka.DDPaced") > 0   ; S395
        Utility.Wait(1.0)
        _DeDPaceClear("the scene ended", True)
    EndIf
EndEvent

; ---- REV-129: get_ded_arousal DECORATOR (FRAMEWORK-CLASS, motherboard-owned; ----
; the §82/§138 ownership rule's FIRST LIVE APPLICATION). Reads the WITNESS
; (the passed actor = the reacting NPC's own arousal), NOT the wearer. Chain:
; OSL Aroused Reborn (side-effect-free read) -> SL Aroused NG -> none.
; Tier matrix (planner-ratified 3-band, cum-effects.md REV-128 1.1(b)):
; 0 = no framework (neutral silence), 1 = LOW (<= 25), 2 = MID, 3 = HIGH (>= 75).
String Function GetDedArousal(Actor akActor) Global
    Int arousal = -1
    String fw = "none"
    If SKSE.GetPluginVersion("OSLAroused") > 0
        arousal = OSLArousedNative.GetArousalNoSideEffects(akActor) as Int
        fw = "reborn"
    Else
        If Quest.GetQuest("sla_Framework")    ; S420
            arousal = SNBaka_ArousalBridge.SLArousal(akActor)
            fw = "sl_aroused_ng"
        EndIf
    EndIf
    If arousal < 0
        Return "{\"arousal\": 0, \"tier\": 0, \"framework\": \"none\"}"
    EndIf
    Int tier = 2
    If arousal >= 75
        tier = 3
    ElseIf arousal <= 25
        tier = 1
    EndIf
    Return "{\"arousal\": " + arousal + ", \"tier\": " + tier + ", \"framework\": \"" + fw + "\"}"
EndFunction

; ---- REV-167 §5.3: get_severactions_mood DECORATOR (register entry 44; ----
; motherboard-owned, presence-gated, READ-ONLY). Reads SeverActions' mood
; native (SeverActionsNative.psc 4.5.0: Native_GetMood, "50.0 when unset",
; range -100..100); DeD supplies the tokenization (we gloss the number
; into a story-voice mood word -- never their tokens, never written back;
; the 144 compatibility doctrine). Null contract: plugin absent OR the
; unset sentinel (exactly 50.0) -> {"present": false} and the prompt
; template omits the block entirely; never "unknown".
String Function GetSeverActionsMood(Actor akActor) Global
    If !akActor
        Return "{\"present\": false}"
    EndIf
    If SKSE.GetPluginVersion("SeverActionsNative") <= 0 && SKSE.GetPluginVersion("SeverActionsNative") <= 0
        Return "{\"present\": false}"
    EndIf
    Float fMood = SeverActionsNative.Native_GetMood(akActor)
    If fMood == 50.0
        ; their documented unset sentinel -- presence-gated out
        Return "{\"present\": false}"
    EndIf
    String sMood = "neutral"
    If fMood <= -60.0
        sMood = "furious"
    ElseIf fMood <= -20.0
        sMood = "hostile"
    ElseIf fMood < 20.0
        sMood = "sullen"
    ElseIf fMood < 80.0
        sMood = "content"
    Else
        sMood = "joyful"
    EndIf
    Return "{\"present\": true, \"mood\": \"" + sMood + "\"}"
EndFunction


; REV-173 Path A (user ruling): the relationship-sync string-arg render is
; RETIRED -- same typed-binding finding as the probe (RenderTemplate binds
; STRING; selector requires number; the harvest NEVER functioned in any
; shipped build -- 100% degrade to Random + sentinel since birth, so this
; retirement changes no lived behavior). The relationship context reaches
; the LLM through the consideration prompts' in-template
; render_character_profile("full", initiatorUUID) renders (pack-sourced,
; number-typed at parse; the Relationships section rides the full render).
; The store's "relationships" lane retires with it (Path A store scope:
; vitals/uuidForm/gloss); snbaka_actorctx_relationships.prompt and
; snbaka_relationship_sync.prompt are deleted (one-lineage).
; _BioLinkedTo keeps its degrade-to-Random shape below. The Relationship
; Priority option is thus INERT pending a planner-ruled rehome (flagged
; for the user's pen at the REV-173 report).
String Function _DaemonRelationshipNameSet(Actor akActor)
    ; REV-173: retired -- see banner above. Empty set = the caller's
    ; documented degrade-to-Random path (unchanged lived behavior).
    Return ""
EndFunction


; REV-167 §15.4: the link test -- does the SUBJECT's bio name-set name the
; other actor (Tier A vs Tier B for the two-tier draw). Case-insensitive
; token match over the "|"-delimited set; compound entries ("Farkas and
; Vilkas") match as the FULL entry only -- documented behavior, not a
; heuristic. Empty/degraded set -> False (caller degrades to Random).
Bool Function _BioLinkedTo(Actor akSubject, Actor akOther)
    If !akSubject || !akOther
        Return False
    EndIf
    String sSet = _DaemonRelationshipNameSet(akSubject)
    If sSet == ""
        Return False
    EndIf
    String sName = _AsciiILower(akOther.GetDisplayName())
    If sName == ""
        Return False
    EndIf
    Int iPos = 0
    Int iLen = StringUtil.GetLength(sSet)
    While iPos < iLen
        Int iBar = StringUtil.Find(sSet, "|", iPos)
        If iBar < 0
            iBar = iLen
        EndIf
        If iBar > iPos
            If _AsciiILower(StringUtil.Substring(sSet, iPos, iBar - iPos)) == sName
                Return True
            EndIf
        EndIf
        iPos = iBar + 1
    EndWhile
    Return False
EndFunction

; REV-167 helper: ASCII case fold (StringUtil has no case fold; both sides
; pass through the same fold so equality is well-formed).
String Function _AsciiILower(String sText) Global
    Int i = 0
    Int iLen = StringUtil.GetLength(sText)
    String sOut = ""
    While i < iLen
        Int iCh = StringUtil.AsOrd(StringUtil.GetNthChar(sText, i))
        If iCh >= 65 && iCh <= 90    ; A-Z
            iCh += 32
        EndIf
        sOut = sOut + StringUtil.AsChar(iCh)
        i += 1
    EndWhile
    Return sOut
EndFunction

; S457 (module separation): the cum and FHU event forwarders and the WipeCum action moved to the module hosts
; (DeD_CumHost, DeD_FHUHost); WipeCum's yaml lives in the Cum module's own pack.

; --- S316 makeup lanes: ApplyMakeup (external YAML actions/ApplyMakeup.yaml; placeholder text, register entry 60) ---
; The speaker makes up a willing target (an NPC, or the player). Never on a downed target (the
; Force Makeup tile owns those). Thin executor; the module owns the pick (Voluntary makeup packs).
; S457: ApplyMakeup_Execute moved to the SlaveTats module's host (DeD_SlaveTatsHost).

; --- S319: the MCM "Spank (in a scene)" key ---
; Only during a sex scene the player is in: one scene partner is spanked at once (the same
; _SexSpank_Execute the spank menu's pick runs, cooldown included); with more than one partner
; the spank menu opens ("Spank who?"). Outside a scene: nothing (trace only).
; S418: the spank key in a scene. Tap: the next partner in turn (the order restarts when the partners change).
; Hold (0.35 s): the spank ring - move the mouse toward a name and release the key, or click a name; "You" = a
; partner spanks you. The DeD power keeps the full "Spank who?" menu. aiKey <= 0: tap only.
Bool _spankKeyBusy = False

Function SpankKeyPressed()
    SpankKeyDown(-1)
EndFunction

; S469 (user: the spank menu "didn't work while in a SL scene" ... "the spank ring would be a good solution"): the DeD power
; in a scene opens the spank ring in click mode (no held key: a click on a name spanks; the middle, outside or Escape
; cancels). True = handled (opened, or refused for the cooldown / a press in progress); False = open the menu instead.
Bool Function _SpankRingFromPower()
    If _spankKeyBusy
        Debug.Trace("[SNBaka][RING] power: a spank press is still being handled - ignored -- S469")
        Return True
    EndIf
    Float nowTime = Utility.GetCurrentGameTime()
    If nowTime - StorageUtil.GetFloatValue(None, "SkyrimNetSDB.LastSpankTime", 0.0) < (fSpankCooldownSex / 86400.0)
        Debug.Trace("[SNBaka][RING] power: spank on cooldown -- S469")
        Return True
    EndIf
    Actor[] sceneNPCs = new Actor[8]
    _GetSexSceneNPCs(PlayerRef, sceneNPCs)
    String ids = ""
    Int n = 0
    While n < 8 && sceneNPCs[n]
        If n > 0
            ids += ","
        EndIf
        ids += sceneNPCs[n].GetFormID()
        n += 1
    EndWhile
    If n == 0
        Debug.Trace("[SNBaka][RING] power: no scene partner - the spank menu instead -- S469")
        Return False
    EndIf
    If SNBakaUI.ShowSpankRing("{\"ids\":[" + ids + "],\"you\":true,\"click\":true}")
        Debug.Trace("[SNBaka][RING] power: the spank ring opened in click mode (" + n + " partner(s)) -- S469")
        Return True
    EndIf
    Debug.Trace("[SNBaka][RING] power: the ring did not open - the spank menu instead -- S469")
    Return False
EndFunction

; S474 (the user): "put the DeD menu back on the menu key for a momentary press during a scene. A held press can still
; bring up the spank wheel." The Open DeD key in a scene comes here (DeD_MCM): tap (released within 0.35 s) = the DeD menu,
; hold = the spank ring (release on a name spanks, as the spank key's hold).
Float _menuKeyAt = -10.0   ; S476: when a menu key / the power button was last pressed in a scene (real time)

Function MenuKeyInScene(Int aiKey)
    _menuKeyAt = Utility.GetCurrentRealTime()
    If _spankKeyBusy
        Debug.Trace("[SNBaka][RING] menu key: a spank press is still being handled - ignored -- S474")
        Return
    EndIf
    Bool hold = False
    If aiKey > 0
        Utility.Wait(0.35)
        hold = Input.IsKeyPressed(aiKey)
    EndIf
    Debug.Trace("[SNBaka][RING] menu key in a scene: hold " + hold + " -- S474")
    If hold
        _SpankPress(aiKey, True)
    ElseIf !_OpenMenuInScene()
        SexSpank_ShowMenu(PlayerRef)
    EndIf
EndFunction

; S474: the DeD menu during a scene, on the scene partner the player looks at, else the first one (their real cue card
; shows on Dirty Talk's Cue Card tab). False = no panel (the caller falls back).
Bool Function _OpenMenuInScene()
    Actor[] sceneNPCs = new Actor[8]
    _GetSexSceneNPCs(PlayerRef, sceneNPCs)
    Actor tgt = sceneNPCs[0]
    Actor look = Game.GetCurrentCrosshairRef() as Actor
    If look
        Int i = 0
        While i < 8 && sceneNPCs[i]
            If sceneNPCs[i] == look
                tgt = look
            EndIf
            i += 1
        EndWhile
    EndIf
    String tName = "nobody"
    If tgt
        tName = tgt.GetDisplayName()
    EndIf
    Bool ok = SNBakaUI.OpenPanelInScene(tgt)
    Debug.Trace("[SNBaka][PANEL] the DeD menu in a scene on " + tName + ": " + ok + " -- S474")
    Return ok
EndFunction

Function SpankKeyDown(Int aiKey)
    _SpankPress(aiKey, False)
EndFunction

; abHeld (S474): the caller already saw the key held (the menu key's hold): open the ring at once, no tap fallback.
Function _SpankPress(Int aiKey, Bool abHeld)
    If _spankKeyBusy
        Debug.Trace("[SNBaka][RING] Spank key: a press is still being handled - ignored (S418)")
        Return
    EndIf
    If !IsInSexAnimation(PlayerRef)
        Debug.Trace("[SNBaka] Spank key: not in a sex scene - ignored")
        Return
    EndIf
    Float nowTime = Utility.GetCurrentGameTime()
    If nowTime - StorageUtil.GetFloatValue(None, "SkyrimNetSDB.LastSpankTime", 0.0) < (fSpankCooldownSex / 86400.0)
        Debug.Trace("[SNBaka] Spank key: on cooldown")
        Return
    EndIf
    Actor[] sceneNPCs = new Actor[8]
    _GetSexSceneNPCs(PlayerRef, sceneNPCs)
    Int n = 0
    While n < 8 && sceneNPCs[n]
        n += 1
    EndWhile
    If n == 0
        Debug.Trace("[SNBaka] Spank key: no scene partner found")
        Return
    EndIf
    _spankKeyBusy = True
    Bool hold = abHeld
    If aiKey > 0 && !abHeld
        Utility.Wait(0.35)
        hold = Input.IsKeyPressed(aiKey)
    EndIf
    Debug.Trace("[SNBaka][RING] Spank key: " + n + " partner(s), hold " + hold + " (S418)")
    If hold
        String ids = ""
        Int i = 0
        While i < n
            If i > 0
                ids += ","
            EndIf
            ids += sceneNPCs[i].GetFormID()
            i += 1
        EndWhile
        If SNBakaUI.ShowSpankRing("{\"ids\":[" + ids + "],\"you\":true}")
            ; Poll the key. If it reads up at once, the game is not seeing keys while the ring has focus: the ring
            ; then waits for its own key-up, a click or Escape.
            Utility.WaitMenuMode(0.1)
            If !Input.IsKeyPressed(aiKey) && SNBakaUI.IsSpankRingOpen()
                Debug.Trace("[SNBaka][RING] key reads up right after the ring opened - the ring handles the release (S418)")
            Else
                Float waited = 0.1
                While SNBakaUI.IsSpankRingOpen() && Input.IsKeyPressed(aiKey) && waited < 10.0
                    Utility.WaitMenuMode(0.05)
                    waited += 0.05
                EndWhile
                If SNBakaUI.IsSpankRingOpen()
                    Debug.Trace("[SNBaka][RING] key released after " + waited + " s - committing (S418)")
                    SNBakaUI.SpankRingRelease()
                EndIf
            EndIf
        ElseIf abHeld
            Debug.Trace("[SNBaka][RING] the ring did not open (menu key hold) - nothing spanked -- S474")
        Else
            Debug.Trace("[SNBaka][RING] the ring did not open - spanking the next partner instead (S418)")
            hold = False
        EndIf
    EndIf
    If !hold
        _SpankNextPartner(sceneNPCs, n)
    EndIf
    _spankKeyBusy = False
EndFunction

Function _SpankNextPartner(Actor[] akNPCs, Int aiCount)
    String sig = ""
    Int i = 0
    While i < aiCount
        sig += akNPCs[i].GetFormID() + ";"
        i += 1
    EndWhile
    Int idx = 0
    If StorageUtil.GetStringValue(None, "DeD.Spank.TurnSig", "") == sig
        idx = StorageUtil.GetIntValue(None, "DeD.Spank.TurnIdx", 0) % aiCount
    EndIf
    StorageUtil.SetStringValue(None, "DeD.Spank.TurnSig", sig)
    StorageUtil.SetIntValue(None, "DeD.Spank.TurnIdx", idx + 1)
    Debug.Trace("[SNBaka][RING] Spank key tap: partner " + (idx + 1) + " of " + aiCount + ", " + akNPCs[idx].GetDisplayName() + " (S418)")
    _SexSpank_Execute(PlayerRef, akNPCs[idx])
EndFunction

; ==================================================================================================================
; S371 - SLAVERY HAND-OFFS from DeD Downed victor outcomes (docs/specs/ded-downed-slavery-handoff-spec.md v0.2).
; "sell": the downed player goes to Simple Slavery Plus Plus. "enslave": a downed companion goes to Follower Slavery.
; How often a victor picks each is the DeD Downed page's level settings; the free LLM actions keep their MCM toggles.
; ==================================================================================================================
Bool Function _DDQuiet()
    Return StorageUtil.GetIntValue(None, "DeD.Test.Quiet", 0) == 1    ; the self-test captures instead of acting
EndFunction

Function _DDEmit(String asType, String asDesc, Actor akA, Actor akB)
    If _DDQuiet()
        StorageUtil.StringListAdd(None, "DeD.Test.Emitted", asType + "|" + asDesc, True)
        Debug.Trace("[DeD.Test] captured " + asType + ": " + asDesc)
        Return
    EndIf
    SkyrimNetApi.RegisterEvent(asType, asDesc, akA, akB)
EndFunction

; S-SL1: release DeD's hold on the player (DeD Downed then ends the encounter without its "after") and on every
; still-downed companion (R-SL3: Follower Slavery's own SS++ hook takes them when installed), fade, then
; Simple Slavery's own entry event - the sequence of its Death Alternative integration.
Bool Function _DDSellToSlavery(Actor akVictor, Actor akTarget)
    If !akVictor || akTarget != PlayerRef
        Debug.Trace("[SNBaka][DOWNED] sell REFUSED: only the player can be sold (" + akTarget + ") -- S371")
        StorageUtil.SetStringValue(PlayerRef, "SNBaka.SaleWhy", "not the player")
        Return False
    EndIf
    String dest = _SellDestination()   ; S456 (R-SA1)
    If !bEnabled || dest == ""
        Debug.Trace("[SNBaka][DOWNED] sell REFUSED: no auction mod installed (or DeD off) -- S456")
        StorageUtil.SetStringValue(PlayerRef, "SNBaka.SaleWhy", "no auction installed")
        Return False
    EndIf
    If _DDQuiet()
        _DDEmit("sslv_entry", akVictor.GetDisplayName() + " sells " + akTarget.GetDisplayName() + " (" + dest + ")", akVictor, akTarget)
        Return True
    EndIf
    If dest == "sa"
        Debug.Trace("[SNBaka][DOWNED] sell: " + akVictor.GetDisplayName() + " sells the player at the Slave Auction -- S456")
        Return _SlaveAuctionHandOff(akVictor, PlayerRef, 0)
    EndIf
    Debug.Trace("[SNBaka][DOWNED] sell: " + akVictor.GetDisplayName() + " sells the player into slavery -- S371")
    _DDEmit("baka_capture", akVictor.GetDisplayName() + " drags " + akTarget.GetDisplayName() + " off to be sold at a slave auction.", akVictor, akTarget)
    _ClearAcheronHold(PlayerRef)    ; -> DeDService.RecoverActor(player, True)
    _bReleaseRequested = True
    StorageUtil.SetIntValue(PlayerRef, "SNBaka.OnGround", 0)
    UnlockBoth(akVictor, PlayerRef)
    Actor[] downed = DeDService.GetDownedActors()
    Int i = 0
    While i < downed.Length
        Actor c = downed[i]
        If c && c != PlayerRef && c.IsPlayerTeammate()
            DeDService.RecoverActor(c, True)
            Debug.Trace("[SNBaka][DOWNED] sell: companion " + c.GetDisplayName() + " released (Follower Slavery decides, R-SL3) -- S371")
        EndIf
        i += 1
    EndWhile
    Game.FadeOutGame(True, True, 0.1, 10.0)
    Utility.Wait(2.0)
    SendModEvent("SSLV Entry")
    Debug.Trace("[SNBaka][DOWNED] sell: SSLV Entry sent -- S371")
    Return True
EndFunction

Bool Function _DDEnslave(Actor akVictor, Actor akTarget)
    If !akVictor || !akTarget || akTarget == PlayerRef
        Debug.Trace("[SNBaka][DOWNED] enslave REFUSED: no victor / target, or the player -- S371")
        StorageUtil.SetStringValue(PlayerRef, "SNBaka.SaleWhy", "no victor or target")
        Return False
    EndIf
    String dest = _EnslaveDestination()
    If dest == ""
        Debug.Trace("[SNBaka][DOWNED] enslave REFUSED: neither Follower Slavery Mod nor Slave Auction ready -- S456")
        StorageUtil.SetStringValue(PlayerRef, "SNBaka.SaleWhy", "no slavery mod ready")
        Return False
    EndIf
    If _DDQuiet()
        _DDEmit("fsm_enslave", akVictor.GetDisplayName() + " takes " + akTarget.GetDisplayName() + " (" + dest + ")", akVictor, akTarget)
        Return True
    EndIf
    Debug.Trace("[SNBaka][DOWNED] enslave: " + akVictor.GetDisplayName() + " takes " + akTarget.GetDisplayName() + " -- S371")
    Return _EnslaveFollowerCore(akVictor, akTarget)
EndFunction

; ---- S456 Spec A2: the Slave Auction hand-off. Ask first, let go only on its yes (inside its own 1.5 s fade).
; aiNum 0 = the player and the followers near them (how the auction works); 2 = akWho only (the player stays free).
String _saAnswer = ""

Bool Function _SlaveAuctionHandOff(Actor akBy, Actor akWho, Int aiNum)
    If !akBy || !akWho
        Return False
    EndIf
    If !IsSlaveAuctionInstalled() || (aiNum == 2 && !IsSlaveAuctionReadyForOne())
        StorageUtil.SetStringValue(PlayerRef, "SNBaka.SaleWhy", "Slave Auction not ready")
        Debug.Trace("[SNBaka][SLAVEAUCTION] SA off: not installed, or too old to take one companion -- S456")
        Return False
    EndIf
    String reason = "beaten in battle by " + akBy.GetDisplayName() + ", bound, and hauled to the auction"   ; draft (register 142)
    StorageUtil.FormListClear(Self, "skyrimnet_SlaveAuction_RequestedLots")
    If aiNum == 2
        StorageUtil.FormListAdd(Self, "skyrimnet_SlaveAuction_RequestedLots", akWho)
    EndIf
    RegisterForModEvent("skyrimnet_SlaveAuction_CaptureResult", "OnSACaptureResult")
    _saAnswer = ""
    Debug.Trace("[SNBaka][SLAVEAUCTION] SA ask: num=" + aiNum + " " + akWho.GetDisplayName() + " by " + akBy.GetDisplayName() + " -- S456")
    SendModEvent("skyrimnet_SlaveAuction_Capture", reason, aiNum as Float)
    Float t0 = Utility.GetCurrentRealTime()
    While _saAnswer == "" && Utility.GetCurrentRealTime() - t0 < 5.0
        Utility.Wait(0.1)
    EndWhile
    String ans = _saAnswer
    If ans == ""
        ans = "no answer"
    EndIf
    Debug.Trace("[SNBaka][SLAVEAUCTION] SA answer " + ans + " after " + (Utility.GetCurrentRealTime() - t0) + " s -- S456")
    If ans != "accepted"
        StorageUtil.FormListClear(Self, "skyrimnet_SlaveAuction_RequestedLots")
        StorageUtil.SetStringValue(PlayerRef, "SNBaka.SaleWhy", "Slave Auction: " + ans)
        _Notify(akBy.GetDisplayName() + " finds no buyer tonight.")   ; draft (register 142)
        Debug.Trace("[SNBaka][SLAVEAUCTION] SA off: " + ans + " - nothing was let go, the encounter goes on -- S456")
        Return False
    EndIf
    If aiNum == 0
        _ClearAcheronHold(PlayerRef)    ; -> DeDService.RecoverActor(player, True)
        _bReleaseRequested = True
        StorageUtil.SetIntValue(PlayerRef, "SNBaka.OnGround", 0)
        StorageUtil.SetIntValue(PlayerRef, "SNBaka.Tied", 0)
        UnlockBoth(akBy, PlayerRef)
        Debug.Trace("[SNBaka][SLAVEAUCTION] SA released " + PlayerRef.GetDisplayName() + " -- S456")
        Actor[] downed = DeDService.GetDownedActors()
        Int i = 0
        While i < downed.Length
            Actor c = downed[i]
            If c && c != PlayerRef && c.IsPlayerTeammate()   ; the auction takes every follower near the player
                StorageUtil.SetIntValue(c, "SNBaka.Tied", 0)
                _ForceRecover(c)
                Debug.Trace("[SNBaka][SLAVEAUCTION] SA released " + c.GetDisplayName() + " -- S456")
            EndIf
            i += 1
        EndWhile
        _SACalm()
    Else
        StorageUtil.SetIntValue(akWho, "SNBaka.Tied", 0)
        _ForceRecover(akWho)
        Debug.Trace("[SNBaka][SLAVEAUCTION] SA released " + akWho.GetDisplayName() + " -- S456")
    EndIf
    Return True
EndFunction

Event OnSACaptureResult(String asResult, String asReason, Form akRequester)
    If akRequester == Self
        _saAnswer = asResult
    EndIf
EndEvent

; The auction does not calm the enemies left behind: aggression 0 + StopCombat on those hostile to the player, put back
; 30 s later (OnSACalmEnd).
Function _SACalm()
    Actor[] near = MiscUtil.ScanCellNPCs(PlayerRef, 4096.0, None, True)
    Int calmed = 0
    Int i = 0
    While i < near.Length
        Actor a = near[i]
        If a && a != PlayerRef && !a.IsPlayerTeammate() && !a.IsDead() && (a.IsHostileToActor(PlayerRef) || a.IsInCombat())
            If !StorageUtil.FormListHas(Self, "SNBaka.SACalmed", a)
                StorageUtil.SetFloatValue(a, "SNBaka.SACalmAggr", a.GetActorValue("Aggression"))
                StorageUtil.FormListAdd(Self, "SNBaka.SACalmed", a)
            EndIf
            a.SetActorValue("Aggression", 0.0)
            a.StopCombat()
            calmed += 1
        EndIf
        i += 1
    EndWhile
    PlayerRef.StopCombatAlarm()
    Debug.Trace("[SNBaka][SLAVEAUCTION] SA calmed " + calmed + " victor(s) for 30 s -- S456")
    SendModEvent("SNBaka_SACalmEnd")
EndFunction

Event OnSACalmEnd(String asEventName, String asStrArg, Float afNumArg, Form akSender)
    Utility.Wait(30.0)
    Int n = StorageUtil.FormListCount(Self, "SNBaka.SACalmed")
    Int i = 0
    While i < n
        Actor a = StorageUtil.FormListGet(Self, "SNBaka.SACalmed", i) as Actor
        If a
            a.SetActorValue("Aggression", StorageUtil.GetFloatValue(a, "SNBaka.SACalmAggr", 1.0))
            StorageUtil.UnsetFloatValue(a, "SNBaka.SACalmAggr")
        EndIf
        i += 1
    EndWhile
    StorageUtil.FormListClear(Self, "SNBaka.SACalmed")
    Debug.Trace("[SNBaka][SLAVEAUCTION] SA calm over: " + n + " put back -- S456")
EndEvent

; ---- S456 Spec B: FSM sales that the companion and the owner know about. FSM sends no event when someone is enslaved or
; sold on; it writes PapyrusUtil storage. The watch compares fsm_MyMaster with DeD's own record (DeD_FSM_Master) on every
; follower FSM knows (fsm_knownfollowers on the player). FSM is named only by storage keys and event names.
Function _FSMWatchLook(String asWhy)
    If !IsFollowerSlaveryInstalled() || StorageUtil.GetIntValue(None, "SNBaka.FSMKnow", 1) == 0 || !PlayerRef
        Return
    EndIf
    Int n = StorageUtil.FormListCount(PlayerRef, "fsm_knownfollowers")
    Int i = 0
    While i < n
        Actor sl = StorageUtil.FormListGet(PlayerRef, "fsm_knownfollowers", i) as Actor
        If sl && !sl.IsDead()
            _FSMWatchOne(sl, asWhy)
        EndIf
        i += 1
    EndWhile
EndFunction

Function _FSMWatchOne(Actor sl, String asWhy)
    Actor m = StorageUtil.GetFormValue(sl, "fsm_MyMaster") as Actor
    Actor rec = StorageUtil.GetFormValue(sl, "DeD_FSM_Master") as Actor
    String sn = sl.GetDisplayName()
    String pn = PlayerRef.GetDisplayName()
    If m != rec
        If m && !rec
            If StorageUtil.GetIntValue(sl, "DeD_FSM_OwnSale", 0) == 1
                Debug.Trace("[SNBaka][FSM] watch (" + asWhy + "): " + sn + " enslaved to " + m.GetDisplayName() + " - DeD's own sale, baka_enslaved told it -- S456")
            Else
                SkyrimNetApi.RegisterEvent("ded_fsm_enslaved", sn + ", once a companion of " + pn + ", now belongs to " + m.GetDisplayName() + " as a slave.", m, sl)   ; draft (register 142)
                Debug.Trace("[SNBaka][FSM] watch (" + asWhy + "): " + sn + " enslaved to " + m.GetDisplayName() + " -> ded_fsm_enslaved -- S456")
            EndIf
        ElseIf m && rec
            SkyrimNetApi.RegisterEvent("ded_fsm_sold_on", rec.GetDisplayName() + " has sold " + sn + " to " + m.GetDisplayName() + ".", m, sl)   ; draft (register 142)
            Debug.Trace("[SNBaka][FSM] watch (" + asWhy + "): " + sn + " sold on " + rec.GetDisplayName() + " -> " + m.GetDisplayName() + " -> ded_fsm_sold_on -- S456")
        ElseIf rec
            SkyrimNetApi.RegisterEvent("ded_fsm_freed", sn + " is no longer " + rec.GetDisplayName() + "'s slave.", rec, sl)   ; draft (register 142)
            Debug.Trace("[SNBaka][FSM] watch (" + asWhy + "): " + sn + " freed from " + rec.GetDisplayName() + " -> ded_fsm_freed -- S456")
        EndIf
        StorageUtil.UnsetIntValue(sl, "DeD_FSM_OwnSale")
        If m
            StorageUtil.SetFormValue(sl, "DeD_FSM_Master", m)
            StorageUtil.SetStringValue(sl, "DeD_FSM_MasterName", m.GetDisplayName())
            StorageUtil.SetStringValue(m, "DeD_FSM_SlaveName", sn)
            StorageUtil.SetIntValue(sl, "DeD_FSM_Told", 0)
            _FSMBioLater(sl, m)
        Else
            StorageUtil.UnsetFormValue(sl, "DeD_FSM_Master")
            StorageUtil.UnsetStringValue(sl, "DeD_FSM_MasterName")
            If rec
                StorageUtil.UnsetStringValue(rec, "DeD_FSM_SlaveName")
            EndIf
            _FSMBioLater(sl, rec)
        EndIf
    EndIf
    ; B3 "first seen again": the slave, loaded near the player, has not been told since the change
    If m && StorageUtil.GetIntValue(sl, "DeD_FSM_Told", 0) == 0 && sl.Is3DLoaded() && sl.GetDistance(PlayerRef) < 2048.0
        StorageUtil.SetIntValue(sl, "DeD_FSM_Told", 1)
        SkyrimNetApi.DirectNarration(sn + " is " + m.GetDisplayName() + "'s slave now, and both of them know it; " + sn + " sees " + pn + " again for the first time since being sold.", sl, PlayerRef)   ; draft (register 142)
        Debug.Trace("[SNBaka][FSM] first seen again: " + sn + " (" + m.GetDisplayName() + "'s slave) -- S456")
    EndIf
EndFunction

Event OnFSMSlaveFreed(Form akFollower, Form akMaster, Bool abStolen, Bool abRecruited)
    Actor sl = akFollower as Actor
    Actor m = akMaster as Actor
    If !sl || !IsFollowerSlaveryInstalled() || StorageUtil.GetIntValue(None, "SNBaka.FSMKnow", 1) == 0
        Return
    EndIf
    If abStolen   ; stolen goes to a new master: the watch tells it as sold on
        Debug.Trace("[SNBaka][FSM] fsm_SlaveFreed: " + sl.GetDisplayName() + " stolen - the watch looks -- S456")
        SendModEvent("SNBaka_FSMLookSoon")
        Return
    EndIf
    String desc = sl.GetDisplayName() + " is no longer a slave."
    If m
        desc = sl.GetDisplayName() + " is no longer " + m.GetDisplayName() + "'s slave."
    EndIf
    If abRecruited
        desc += " " + sl.GetDisplayName() + " is back with " + PlayerRef.GetDisplayName() + "."
    EndIf
    SkyrimNetApi.RegisterEvent("ded_fsm_freed", desc, m, sl)   ; draft (register 142)
    StorageUtil.UnsetFormValue(sl, "DeD_FSM_Master")
    StorageUtil.UnsetStringValue(sl, "DeD_FSM_MasterName")
    StorageUtil.UnsetIntValue(sl, "DeD_FSM_OwnSale")
    If m
        StorageUtil.UnsetStringValue(m, "DeD_FSM_SlaveName")
    EndIf
    Debug.Trace("[SNBaka][FSM] fsm_SlaveFreed: " + sl.GetDisplayName() + " recruited=" + abRecruited + " -> ded_fsm_freed -- S456")
    _FSMBioLater(sl, m)
EndEvent

Event OnFSMLookSoon(String asEventName, String asStrArg, Float afNumArg, Form akSender)
    Utility.Wait(5.0)
    _FSMWatchLook("5 s after a sale")
    Utility.Wait(15.0)
    _FSMWatchLook("20 s after a sale")
EndEvent

; B4: SkyrimNet's own dynamic bio writer, no DeD prompt. On its own thread (one LLM call per actor).
Function _FSMBioLater(Actor akSlave, Actor akMaster)
    If StorageUtil.GetIntValue(None, "SNBaka.FSMBio", 1) == 0
        Return
    EndIf
    If akSlave
        StorageUtil.FormListAdd(Self, "SNBaka.FSMBioQ", akSlave, False)
    EndIf
    If akMaster
        StorageUtil.FormListAdd(Self, "SNBaka.FSMBioQ", akMaster, False)
    EndIf
    SendModEvent("SNBaka_FSMBio")
EndFunction

Event OnFSMBio(String asEventName, String asStrArg, Float afNumArg, Form akSender)
    Utility.Wait(3.0)   ; the event first
    While StorageUtil.FormListCount(Self, "SNBaka.FSMBioQ") > 0
        Actor a = StorageUtil.FormListPluck(Self, "SNBaka.FSMBioQ", 0, None) as Actor
        If a
            String r = SkyrimNetApi.UpdateActorDynamicBio(a)
            Debug.Trace("[SNBaka][FSM] bio update " + a.GetDisplayName() + ": '" + r + "' -- S456")
        EndIf
    EndWhile
EndEvent

; How the auction ended (R-SL5). Drafts (register entry 103).
Event OnSSLVExit(Form akSender, String asOutcome)
    String o = _TrimSP(asOutcome)   ; S457: Baka's own trim (was the Cum module's)
    String desc = PlayerRef.GetDisplayName() + "'s time at the slave auction is over."
    If o == "Freed"
        desc = PlayerRef.GetDisplayName() + " is free again after the slave auction."
    ElseIf o == "SD" || o == "SLUTS"
        desc = PlayerRef.GetDisplayName() + " was sold at the slave auction and now has a new owner."
    EndIf
    Debug.Trace("[SNBaka] SSLV Exit: outcome '" + asOutcome + "' -> ded_sslv_exit -- S371")
    _DDEmit("ded_sslv_exit", desc, PlayerRef, None)
    SendModEvent("SNBaka_FSMLookSoon")   ; S456 B2: FSM's SS++ hook may have taken the followers
EndEvent

; ============================================================
; S457 (module separation L2/L3): the module settings leave this quest
; ============================================================
; The cum, FHU and framework settings were properties of this quest. The Cum and FHU modules run on their own hosts now
; and read StorageUtil keys (None-keyed) that DeD_MCM and the panel write. Once per save, the values this quest held
; are copied into those keys (a key already set wins). Baka's bEnabled / bDebugLog follow the framework keys.
Function _S457MigrateModuleSettings()
    If StorageUtil.GetIntValue(None, "DeD.Migrated.S457", 0) == 0
        _S457Seed("DeD.fw.enabled", bEnabled as Int)
        _S457Seed("DeD.ST.SelectAsk", bTattooSelectAsk as Int)
        _S457Seed("DeD.fw.debuglog", bDebugLog as Int)
        _S457Seed("DeD.Cum.Detection", bCumDetectionEnabled as Int)
        _S457Seed("DeD.Cum.SLProxy", bSLProxyEnabled as Int)
        _S457Seed("DeD.Cum.MoreCum", bMoreCumEnabled as Int)
        _S457Seed("DeD.Cum.FollowUp", bCumFollowUpNarration as Int)
        _S457Seed("DeD.Cum.DecalSource", iDecalSource)
        _S457Seed("DeD.Cum.CueMode", iCumCueMode)
        _S457Seed("DeD.FHU.Enabled", bFHUInflationEnabled as Int)
        _S457Seed("DeD.FHU.InflateNarration", bFHUInflateNarration as Int)
        _S457Seed("DeD.FHU.AmbientNarration", bFHUAmbientNarration as Int)
        _S457Seed("DeD.FHU.NoticeBand", iFHUAmbientNoticeBand)
        _S457Seed("DeD.FHU.HeavyBand", iFHUAmbientHeavyBand)
        StorageUtil.SetIntValue(None, "DeD.Migrated.S457", 1)
        Debug.Trace("[SNBaka] S457 settings migration: cum/FHU/framework values copied to the DeD.* keys -- S457")
        _S457SendSettings("cum|migrated")
        _S457SendSettings("fhu|migrated")
    EndIf
    _S457SyncFramework()
EndFunction

Function _S457Seed(String asKey, Int aiValue)
    If !StorageUtil.HasIntValue(None, asKey)
        StorageUtil.SetIntValue(None, asKey, aiValue)
    EndIf
EndFunction

Function _S457SendSettings(String asArg)
    Int h = ModEvent.Create("DeD_ModuleSettings")
    If h
        ModEvent.PushString(h, "DeD_ModuleSettings")   ; S465: the handlers take (eventName, arg, num, sender); push all four
        ModEvent.PushString(h, asArg)
        ModEvent.PushFloat(h, 0.0)
        ModEvent.PushForm(h, Self)
        ModEvent.Send(h)
        Debug.Trace("[SNBaka] module settings event sent (" + asArg + ", 4 arguments) -- S465")
    EndIf
EndFunction

Function _S457SyncFramework()
    bEnabled = StorageUtil.GetIntValue(None, "DeD.fw.enabled", 1) == 1
    bDebugLog = StorageUtil.GetIntValue(None, "DeD.fw.debuglog", 1) == 1
EndFunction

; DeD_SelfTest.Run sends "DeD_SelfTest" with each registered module id and waits for DeD.Test.Done.<id>.
Event OnDeDSelfTest(String asEventName, String asModuleID, Float afNum, Form akSender)
    If asModuleID != "baka"
        Return
    EndIf
    Debug.Trace("[DeD.Test] module 'baka' self-test start -- S457")
    SkyrimNet_BakaSelfTest.Run(Self)
    StorageUtil.SetIntValue(None, "DeD.Test.Done.baka", 1)
EndEvent

; DeD_MCM / the panel: "fw|<key>" after a framework switch changed (Baka mirrors them into its own properties).
Event OnDeDModuleSettings(String asEventName, String asArg, Float afNum, Form akSender)
    If StringUtil.Find(asArg, "fw|") == 0
        _S457SyncFramework()
        Debug.Trace("[SNBaka] framework settings (" + asArg + "): enabled=" + bEnabled + " debuglog=" + bDebugLog + " -- S457")
    EndIf
EndEvent

; S457: another module's LLM action fired (DeD_SlaveTatsHost's tattoo / makeup actions) - Baka's reaction lanes hear it,
; as they did when those executors ran on this quest.
Event OnDeDModuleActionFired(Form akInitiator, Form akTarget, String asAction)
    _ActionLaneFire(akInitiator as Actor, akTarget as Actor, asAction)
EndEvent

; S457: Baka's own tattoo tiles and lanes ask the SlaveTats module's host (ops: remove_all, open_picker, forced_makeup,
; forced_tattoo). Nobody answers when the SlaveTats module is not installed.
Function _STRequest(String asOp, Actor akCaster, Actor akVictim, String asReason)
    If !DeDService.ModuleActive("slavetats")
        Debug.Trace("[SNBaka] tattoo request " + asOp + " dropped: the SlaveTats module is not running -- S457")
        Return
    EndIf
    Int h = ModEvent.Create("DeD_ST_Request")
    If h
        ModEvent.PushString(h, asOp)
        ModEvent.PushForm(h, akCaster)
        ModEvent.PushForm(h, akVictim)
        ModEvent.PushString(h, asReason)
        ModEvent.Send(h)
    EndIf
    Debug.Trace("[SNBaka] tattoo request " + asOp + " (" + asReason + ") sent to the SlaveTats host -- S457")
EndFunction

; S468 (user: "offer the option to place the target in a downed state first so that they actually work. These downs should
; only be temporary like a baka down, and not result in any non-directed encounter actions or a fadeout. A flat option to
; down a/your character should be available for director mode"): the Director's down. Baka's down pose and on-ground state;
; no lock, no ground window, no DeD Downed, no fade. Only directed actions reach the actor (DeD.DirectorDown, the
; Framework's key, read by every module); up again after 30 s once nothing plays on them (at most 5 min). Someone standing
; them up, tying or capturing them, or another down system taking them ends the Director's hold without a second stand-up.
Function DirectorDown_Execute(Actor akVictim)
    If !akVictim || akVictim.IsDead()
        Return
    EndIf
    String nm = akVictim.GetDisplayName()
    If _IsDownedAny(akVictim)
        Debug.Trace("[SNBaka] Director down: " + nm + " is already down -- S468")
        Return
    EndIf
    If IsInSexAnimation(akVictim) || IsActorLocked(akVictim) || _IsScenePending(akVictim)
        Debug.Notification("Director: " + nm + " can't be knocked down: busy with another action.")
        Debug.Trace("[SNBaka] Director down REFUSED: " + nm + " is busy -- S468")
        Return
    EndIf
    Int token = StorageUtil.GetIntValue(None, "DeD.DirectorDownSeq", 0) + 1
    StorageUtil.SetIntValue(None, "DeD.DirectorDownSeq", token)
    StorageUtil.SetIntValue(akVictim, "DeD.DirectorDown", token)
    Bool isPlayer = akVictim == PlayerRef
    Debug.Trace("[SNBaka] Director down: " + nm + " (player=" + isPlayer + ", token " + token + ") -- S468")
    If isPlayer
        Game.DisablePlayerControls(True, True, False, False, True, False, False, False)
    EndIf
    StorageUtil.SetStringValue(akVictim, "SNBaka.DownPose", "")
    StorageUtil.SetIntValue(akVictim, "SNBaka.OnGround", 1)
    _ForceEssentialForDown(akVictim, True)
    _Bleedout(akVictim, None)
    Utility.Wait(0.5)
    If !isPlayer
        akVictim.SetRestrained(True)
        akVictim.SetDontMove(True)
        _PacifyActor(akVictim, True)
        _HoldActorAI(akVictim, True)
    EndIf
    DeDService.PanelSetFlag(akVictim, "baka", "downed", True)
    Float t0 = Utility.GetCurrentRealTime()
    While True
        Utility.Wait(2.0)
        Float el = Utility.GetCurrentRealTime() - t0
        If StorageUtil.GetIntValue(akVictim, "DeD.DirectorDown", 0) != token
            Debug.Trace("[SNBaka] Director down: " + nm + " - a newer down holds them -- S468")
            Return
        EndIf
        If akVictim.IsDead() || StorageUtil.GetIntValue(akVictim, "SNBaka.OnGround", 0) != 1 || StorageUtil.GetIntValue(akVictim, "SNBaka.Tied", 0) == 1 \
            || StorageUtil.GetIntValue(akVictim, "SNBaka.Captive", 0) == 1 || DeDService.IsDowned(akVictim)
            StorageUtil.UnsetIntValue(akVictim, "DeD.DirectorDown")
            If StorageUtil.GetIntValue(akVictim, "SNBaka.OnGround", 0) != 1
                DeDService.PanelSetFlag(akVictim, "baka", "downed", False)
            EndIf
            Debug.Trace("[SNBaka] Director down ENDED: " + nm + " was stood up, tied, captured or taken by another down -- S468")
            Return
        EndIf
        If el >= 300.0 || (el >= 30.0 && !IsActorLocked(akVictim) && !IsInSexAnimation(akVictim) && !_IsScenePending(akVictim))
            StorageUtil.UnsetIntValue(akVictim, "DeD.DirectorDown")
            DeDService.PanelSetFlag(akVictim, "baka", "downed", False)
            Debug.Trace("[SNBaka] Director down ENDED: " + nm + " gets up after " + (el as Int) + " s -- S468")
            _ForceRecover(akVictim)
            Return
        EndIf
    EndWhile
EndFunction

; ==================== S485 (DT-6b, spec 8.4): Dirty Talk's approach methods ====================
; Dirty Talk offers only the methods registered here; it sends DeD_DT_ApproachMethod (sender = the approacher,
; "ticket|owner|id|tag|target id|forced"), Baka runs it and answers DeD_DT_ApproachMethodDone ("ticket|result":
; done / won / escaped / scene_started / failed). Neither module requires the other (rule 13): without Dirty Talk
; nobody sends, without Baka nobody answers. Baka's own eligibility and settings still apply (IsEligible).
Function _DTRegisterMethods()
    SendModEvent("DeD_DT_ApproachMethodReg", "FrontHug|baka|opener|F|||Front hug|pulls them into a close, lingering embrace", 0.0)
    SendModEvent("DeD_DT_ApproachMethodReg", "FlirtFace|baka|opener|F|||Caress face|tenderly caresses their face", 0.0)
    SendModEvent("DeD_DT_ApproachMethodReg", "Struggle|baka|opener|FM|d||Struggle|grabs them and wrestles them into a struggle", 0.0)
    SendModEvent("DeD_DT_ApproachMethodReg", "Flirt|baka|opener|M|t||Flirt|flirts with them and gets them to show themself off", 0.0)
    SendModEvent("DeD_DT_ApproachMethodReg", "ShowOffBody|baka|opener|M|t||Ogle body|looks them over openly while they show off their body", 0.0)
    SendModEvent("DeD_DT_ApproachMethodReg", "FlirtBreast|baka|opener|M|f||Fondle breasts (flirt)|playfully fondles their breasts", 0.0)
    SendModEvent("DeD_DT_ApproachMethodReg", "FlirtPussy|baka|opener|M|f||Hand between the legs (flirt)|slips a hand between their legs", 0.0)
    SendModEvent("DeD_DT_ApproachMethodReg", "TouchBreasts|baka|opener|M|f||Touch breasts|puts their hands on their breasts", 0.0)
    SendModEvent("DeD_DT_ApproachMethodReg", "SuckBreasts|baka|opener|M|f||Suck breasts|takes their breast in their mouth", 0.0)
    SendModEvent("DeD_DT_ApproachMethodReg", "ExaminePrivates|baka|opener|M|||Examine privates|looks closely at their privates", 0.0)
    SendModEvent("DeD_DT_ApproachMethodReg", "PlayPrivates|baka|opener|M|||Play with privates|plays with their privates", 0.0)
    SendModEvent("DeD_DT_ApproachMethodReg", "FondlePrivates|baka|opener|M|f||Fondle privates|fondles them between the legs", 0.0)
    SendModEvent("DeD_DT_ApproachMethodReg", "BackHugMolest|baka|opener|M|||Grope from behind|hugs them from behind and gropes them", 0.0)
    SendModEvent("DeD_DT_ApproachMethodReg", "SpankButt|baka|opener|M|||Spank|spanks their butt", 0.0)
    SendModEvent("DeD_DT_ApproachMethodReg", "KissLove|baka|opener|F|||Steal a kiss|leans in and steals a kiss", 0.0)   ; S493e (the user): a wider pool
    SendModEvent("DeD_DT_ApproachMethodReg", "BackHug|baka|opener|F|||Back hug|slips up behind them and wraps their arms around them", 0.0)
    SendModEvent("DeD_DT_ApproachMethodReg", "FrontHug|baka|yes|FM|||Front hug|pulls them into a close embrace", 0.0)
    SendModEvent("DeD_DT_ApproachMethodReg", "BackHug|baka|yes|FM|||Back hug|wraps their arms around them from behind", 0.0)
    SendModEvent("DeD_DT_ApproachMethodReg", "KissLove|baka|yes|FM|||Kiss|kisses them deeply", 0.0)
    SendModEvent("DeD_DT_ApproachMethodReg", "OralOnTarget|baka|yes|FM||oral|Oral on them|goes down on them", 0.0)
    SendModEvent("DeD_DT_ApproachMethodReg", "FlirtFace|baka|yes|F|||Caress face|cups their face and caresses it", 0.0)   ; S493e (the user): a wider foreplay pool
    SendModEvent("DeD_DT_ApproachMethodReg", "TouchBreasts|baka|yes|M|f||Touch breasts|runs their hands over their breasts", 0.0)
    SendModEvent("DeD_DT_ApproachMethodReg", "SuckBreasts|baka|yes|M|f||Suck breasts|takes their breast in their mouth", 0.0)
    SendModEvent("DeD_DT_ApproachMethodReg", "FondlePrivates|baka|yes|M|f||Fondle privates|fondles them between the legs", 0.0)
    SendModEvent("DeD_DT_ApproachMethodReg", "PlayPrivates|baka|yes|M|||Play with privates|plays with their privates", 0.0)
    SendModEvent("DeD_DT_ApproachMethodReg", "BackHugMolest|baka|yes|M|||Grope from behind|holds them from behind and lets their hands roam", 0.0)
    SendModEvent("DeD_DT_ApproachMethodReg", "SpankButt|baka|yes|M|||Spank|gives their butt a playful spank", 0.0)
    SendModEvent("DeD_DT_ApproachMethodReg", "ForcedKiss|baka|forced|FM|||Forced kiss|forces a kiss on them", 0.0)
    SendModEvent("DeD_DT_ApproachMethodReg", "BackHugMolest|baka|forced|FM|||Grope from behind|grabs them from behind and gropes them", 0.0)
    SendModEvent("DeD_DT_ApproachMethodReg", "Struggle|baka|forced|FM|||Struggle|grabs them and wrestles them down", 0.0)
    SendModEvent("DeD_DT_ApproachMethodReg", "ChokeHug|baka|forced|FM|||Choke hold|gets an arm around their throat", 0.0)
    SendModEvent("DeD_DT_ApproachMethodReg", "DrugFood|baka|forced|FM|||Drugged food|slips something into their food", 0.0)
    SendModEvent("DeD_DT_ApproachMethodReg", "FlirtPussy|baka|forced|FM|f||Hand between the legs (flirt)|shoves a hand between their legs", 0.0)
    SendModEvent("DeD_DT_ApproachMethodReg", "PlayPrivates|baka|forced|FM|||Play with privates|plays with their privates without asking", 0.0)
    SendModEvent("DeD_DT_ApproachMethodReg", "FondlePrivates|baka|forced|FM|f||Fondle privates|gropes them between the legs", 0.0)
    SendModEvent("DeD_DT_ApproachMethodReg", "SlapFace|baka|forced|FM|||Slap face|slaps their face", 0.0)
    SendModEvent("DeD_DT_ApproachMethodReg", "SlapBreast|baka|forced|FM|f||Slap breasts|slaps their breasts", 0.0)
    SendModEvent("DeD_DT_ApproachMethodReg", "WombHit|baka|forced|FM|f||Belly punch|punches them in the belly", 0.0)
    SendModEvent("DeD_DT_ApproachMethodReg", "scene|baka|scene|FM|||Scene hand-off|-", 0.0)
    Debug.Trace("[SNBaka][DT] approach methods registered with Dirty Talk (30) -- S485")
EndFunction

Event OnDTApproachMethodsAsk(String asEventName, String asStr, Float afNum, Form akSender)
    _DTRegisterMethods()
EndEvent

; S486 (D-DT99): a Dirty Talk approach method is running on this actor with appr.quiet on: our own cues hold back
Bool Function _DTQuiet(Actor ak)
    Return ak && StorageUtil.GetFloatValue(ak, "DeD.DT.QuietUntil", 0.0) > Utility.GetCurrentGameTime()
EndFunction

Function _DTQuietMark(Actor akA, Actor akT, Bool abOn)
    Float until = 0.0
    If abOn
        until = Utility.GetCurrentGameTime() + 0.05
    EndIf
    If akA
        StorageUtil.SetFloatValue(akA, "DeD.DT.QuietUntil", until)
    EndIf
    If akT
        StorageUtil.SetFloatValue(akT, "DeD.DT.QuietUntil", until)
    EndIf
EndFunction

Event OnDTApproachMethod(String asEventName, String asStr, Float afNum, Form akSender)
    String[] f = StringUtil.Split(asStr, "|")
    If f.Length < 6 || f[1] != "baka"
        Return
    EndIf
    Actor akA = akSender as Actor
    Actor akT = Game.GetFormEx(f[4] as Int) as Actor
    String sId = f[2]
    String res = "failed"
    If akA && akT && akA != akT
        Debug.Trace("[SNBaka][DT] approach method " + sId + ": " + akA.GetDisplayName() + " -> " + akT.GetDisplayName() + " (tag " + f[3] + ", forced " + f[5] + ") -- S485")
        Bool bQuiet = f.Length >= 7 && f[6] == "1"
        If bQuiet && sId != "scene"
            _DTQuietMark(akA, akT, True)
            Debug.Trace("[SNBaka][DT] approach method " + sId + ": Baka's own cues held back (appr.quiet) -- S486")
        EndIf
        res = "done"
        _bDTPlayerOK = f.Length >= 8 && f[7] == "1" && akT == PlayerRef   ; S494c (F1)
        _sDTAct = ""
        _bDTCall = True
        _bDTRefused = False
        _bDTSeize = f.Length >= 9 && f[8] == "1"   ; S494g (AG-1)
        _bDTNoTears = f.Length >= 10 && f[9] == "1"   ; S494k
        If _bDTNoTears
            Debug.Trace("[SNBaka][DT] approach " + sId + ": the target has CNC / Submissive - no tears or sad face -- S494k")
        EndIf
        _sDTTicket = f[0]
        _bDTAnswered = False
        If _bDTSeize
            Debug.Trace("[SNBaka][DT] approach seize " + sId + ": " + akA.GetDisplayName() + " -> " + akT.GetDisplayName() + " (a win goes on to the escalate window) -- S494g")
        EndIf
        If sId == "scene"
            res = _DTScene(akA, akT, f[3], f[5] == "1")
        ElseIf sId == "ForceIssue"   ; S494e (the user): the player's struggle after the last no; a win -> Baka's downed state
            _sDTOutcome = ""
            _bDTApproachRun = True
            _bDTForceIssue = True
            Debug.Trace("[SNBaka][DT] approach: the player forces the issue on " + akT.GetDisplayName() + " (struggle, the usual ending) -- S494e")
            Struggle_Execute(akA, akT)
            _bDTForceIssue = False
            _bDTApproachRun = False
            res = _sDTOutcome
            If res == ""
                res = "failed"
            EndIf
        ElseIf sId == "Struggle" || sId == "ChokeHug" || sId == "DrugFood"
            _sDTOutcome = ""
            _bDTApproachRun = True
            If sId == "Struggle"
                Struggle_Execute(akA, akT)
            ElseIf sId == "ChokeHug"
                ChokeHug_Execute(akA, akT)
            Else
                DrugFood_Execute(akA, akT)
            EndIf
            _bDTApproachRun = False
            res = _sDTOutcome
            If res == ""
                res = "failed"
            EndIf
        ElseIf sId == "FrontHug"
            FrontHug_Execute(akA, akT)
        ElseIf sId == "BackHug"
            BackHug_Execute(akA, akT)
        ElseIf sId == "KissLove"
            KissLove_Execute(akA, akT)
        ElseIf sId == "OralOnTarget"
            OralOnTarget_Execute(akA, akT)
        ElseIf sId == "ForcedKiss"
            ForcedKiss_Execute(akA, akT)
        ElseIf sId == "Flirt"
            Flirt_Execute(akA, akT)
        ElseIf sId == "ShowOffBody"
            ShowingOffBody_Execute(akA, akT)
        ElseIf sId == "FlirtFace" || sId == "FlirtBreast" || sId == "FlirtPussy"
            StorageUtil.SetFloatValue(akA, "SNBaka.LastFlirt", Utility.GetCurrentGameTime())   ; D-DT46: the approach counts as the flirt
            If sId == "FlirtFace"
                FlirtFace_Execute(akA, akT)
            ElseIf sId == "FlirtBreast"
                FlirtBreast_Execute(akA, akT)
            Else
                FlirtPussy_Execute(akA, akT)
            EndIf
        ElseIf sId == "TouchBreasts"
            TouchBreasts_Execute(akA, akT)
        ElseIf sId == "SuckBreasts"
            SuckBreasts_Execute(akA, akT)
        ElseIf sId == "ExaminePrivates"
            ExaminePrivates_Execute(akA, akT)
        ElseIf sId == "PlayPrivates"
            PlayPrivates_Execute(akA, akT)
        ElseIf sId == "FondlePrivates"
            FondlePussy_Execute(akA, akT)
        ElseIf sId == "BackHugMolest"
            BackHugMolest_Execute(akA, akT)
        ElseIf sId == "SpankButt"
            Spanking_Execute(akA, akT)
        ElseIf sId == "SlapFace"
            SlapFace_Execute(akA, akT)
        ElseIf sId == "SlapBreast"
            BreastSlap_Execute(akA, akT)
        ElseIf sId == "WombHit"
            WombHit_Execute(akA, akT)
        Else
            res = "failed"
        EndIf
        If _bDTRefused && res == "done"
            res = "failed"
            Debug.Trace("[SNBaka][DT] approach method " + sId + ": Baka refused it (eligibility), reported as failed -- S494c")
        EndIf
        _bDTCall = False
        _bDTRefused = False
        _bDTPlayerOK = False
        _sDTAct = ""
        _bDTSeize = False
        _bDTNoTears = False   ; S494k
    EndIf
    _DTQuietMark(akA, akT, False)
    If _bDTAnswered   ; S494g: the seize was answered before Baka's window
        _bDTAnswered = False
        Debug.Trace("[SNBaka][DT] approach method " + sId + " -> " + res + " (answered early) -- S494g")
        Return
    EndIf
    Debug.Trace("[SNBaka][DT] approach method " + sId + " -> " + res + " -- S485")
    If akA
        akA.SendModEvent("DeD_DT_ApproachMethodDone", f[0] + "|" + res, 0.0)
    Else
        SendModEvent("DeD_DT_ApproachMethodDone", f[0] + "|" + res, 0.0)
    EndIf
EndEvent

; The struggle / choke outcome in an approach: no defeat window, no recovery hold; Dirty Talk starts the scene on a win.
; S494g (AG-1): a seize's outcome goes to Dirty Talk at once (Baka's ground window can run for a while after it)
Function _DTAnswerNow(Actor akA, String asRes)
    _bDTAnswered = True
    If akA
        akA.SendModEvent("DeD_DT_ApproachMethodDone", _sDTTicket + "|" + asRes, 0.0)
    Else
        SendModEvent("DeD_DT_ApproachMethodDone", _sDTTicket + "|" + asRes, 0.0)
    EndIf
EndFunction

Function _DTStruggleOutcome(Actor akA, Actor akT)
    If _bQTEDefeated || !_bAELVictimEscaped
        _sDTOutcome = "won"
    Else
        _sDTOutcome = "escaped"
        _CueResistOutcome("baka_forced", akA, akT)
    EndIf
    If _bDTSeize && _sDTOutcome == "won"   ; S494g (D-DT132): the seize won: Baka's escalate window, as after a lost struggle QTE
        _bQTEDefeated = False
        _DTAnswerNow(akA, "won")
        Debug.Trace("[SNBaka][DT] approach seize won: " + akT.GetDisplayName() + " goes to the escalate window -- S494g")
        _UnlockAttackerOnly(akA)
        _DefeatGroundWindow(akA, akT)
        Return
    EndIf
    _bQTEDefeated = False
    If bExpressionsEnabled
        _ClearExpression(akT)
    EndIf
    UnlockBoth(akA, akT)
    Debug.Trace("[SNBaka][DT] approach struggle outcome: " + _sDTOutcome + " (" + akA.GetDisplayName() + " -> " + akT.GetDisplayName() + "), no defeat window -- S485")
EndFunction

; D-DT30: the scene after an accepted approach (or a won struggle) through Baka's own hand-off.
String Function _DTScene(Actor akA, Actor akT, String asTag, Bool abForced)
    Actor[] acts = new Actor[2]
    acts[0] = akA
    acts[1] = akT
    String pos = ""
    If asTag == "oral" || asTag == "anal" || asTag == "vaginal" || asTag == "cowgirl"
        pos = asTag   ; S494c (F6): cowgirl asked for as itself; no match -> the hand-off starts it itself
    EndIf
    Actor vic = None
    String intensity = ""
    If abForced
        vic = akT
        intensity = "aggressive"
    EndIf
    Int tid = _StartSexScene(acts, vic, akA, pos, intensity)
    Debug.Trace("[SNBaka][DT] approach scene " + akA.GetDisplayName() + " + " + akT.GetDisplayName() + " pos='" + pos + "' int='" + intensity + "' tid=" + tid + " -- S485")
    If tid >= 0
        Return "scene_started"
    EndIf
    Return "failed"
EndFunction
