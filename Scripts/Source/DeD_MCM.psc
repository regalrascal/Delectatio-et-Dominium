Scriptname DeD_MCM extends SKI_ConfigBase

; ============================================================================
; DeD_MCM (renamed from SNBaka_MCM at REV-107) — REV-76 REPLACEMENT MCM quest
; ("Delectatio et Dominium").
;
; Lineage: the direct successor of SkyrimNet_BakaIntegration_MCM (the v7 MCM).
; The old quest was neutered at REV-76 (script detached, record kept; its
; cached save-instance was pathological beyond version dispatch — see
; PROJECT_STATE §75/§76). This quest is a FRESH formID (QUST 04000D99): an
; existing save spins up a fresh instance and registers fresh.
;
; CANARY RULE (user ruling, REV-76 — standing for every MCM-touching build):
;   - versioned marker key  SNBaka.MCMDeD.vN  (written once, first registration)
;   - load-time self-check sentinel: ONE greppable "[SNBaka] MCM canary" line
;     at first registration AND at every OnGameReload delivery (which doubles
;     as the SKI_PlayerLoadGameAlias delivery probe — the exact event the old
;     quest never received).
;   - every MCM-touching revision's dogfood includes the EXISTING-SAVE RENDER
;     GATE (old save: all pages render, all sections present).
;
; CLEAN BASELINE (user ruling): version restarts at 1; post-replacement
; updates flow through GetVersion -> OnVersionUpdate on this baseline. The
; old quest's v5/v6/v7 migration markers are NOT re-run here (the saves that
; crossed those revs carry the markers already; they are probes, not data).
;
; Settings: zero migration (REV-76 Task-1 audit) — all player state lives in
; StorageUtil (SNBaka.*, SNBaka.ST.*, SNAcheron.*, player-keyed) or as
; properties on the surviving MAIN quest (04000D62). Known pre-existing skew
; (fEscapeGraceDuration dual-write, old script L793) carried unchanged.
; ============================================================================

; ============================================================================
; REV-106 SEVERANCE (user ruling of record 2026-10-1X, "Boundary S4a" - the SHAPE
; OF RECORD): the MCM quest is the FRAMEWORK's config surface - every module hangs
; its pages on it presence-gated; Baka's settings become module pages like any
; other; the eventual PHYSICAL host is a DeD Framework esp (S4b, esp session -
; this session is script-only, no esp bytes, scriptname/EDID unchanged; the rename
; rides S4b). Task 1.1: the MCM stops using the compiled `Main` property (the esp
; VMAD auto-fill link is what kept the MCM hostage to the motherboard quest) and
; resolves the motherboard AT RUNTIME via GetFormFromFile(0xD62, Baka esp) + cast
; - the same resolution pattern as SkyrimNet_BakaIntegration.GetMain (that script,
; L1207) and SkyrimNet_BakaInteg_SpankPartner (L13). Absent motherboard = None =
; the Baka pages don't build (§74 precedent); the MCM itself lives on. Setting
; storage is UNCHANGED (§73/§75 discipline: no new migration; the resolver hands
; back the exact same quest instance the compiled link used to).
; NOTE (physical reachability, recorded §112): today the MCM quest record and the
; motherboard quest record are co-homed in SkyrimNet_BakaIntegration.esp, so the
; absent-motherboard state is not physically reachable until S4b moves the MCM
; quest record to the framework esp. This machinery is the logical re-home; the
; S4b gate activates it.
; ============================================================================

; ============================================================================
; REV-107 S4b (the PHYSICAL re-home): the MCM quest record MOVED from
; SkyrimNet_BakaIntegration.esp (QUST 04000D99) to the NEW DeD_Framework.esp
; (fresh formID 02000800, masters Skyrim+Update ONLY). Scriptname + EDID renamed
; SNBaka_MCM -> DeD_MCM; the esp VMAD re-binds the renamed script with ZERO
; compiled properties (the S4a resolver is the only motherboard link now; the
; old VMAD's stale `main` property binding is not carried over).
; IDENTITY BOUNDARY (byte-verified this rev): ModName "Delectatio et Dominium",
; all StorageUtil keys (SNBaka.*, SNBaka.ST.*, SNAcheron.*), all "[SNBaka] *"
; log markers, and every GetFormFromFile literal are UNCHANGED — the rename
; touches the script FILE only, exactly like the LoadAlias-era lesson.
; Existing-save expectation: the old 04000D99 cosave instance is orphaned on
; first load after the move (dead cached MCM config instance, KNOWN-BENIGN per
; the REV-76 replacement history; settings live in StorageUtil per §75) —
; one-session cosmetic cost; the new quest instance registers fresh.
; ============================================================================

; ============================================================================
; REV-109 MCM RESTRUCTURE (user ruling 2026-10-1X, era roadmap item 7 + the
; REV-88 planner ticket of record - the productization restructure):
;   - framework-level configurables gather under a NEW "Settings" page (first
;     page): master enable (Enable Mod, moved from General), the global action
;     cooldown (moved from General), the stuck-state reset (moved from
;     General's Maintenance section), the debug log (moved from Scenes & FX),
;     plus the title header + tagline (first-page rider, REV-76 convention).
;   - the five Baka pages fold under a "Baka Interactions" section: SkyUI
;     SKI_ConfigBase Pages[] is a FLAT left-pane list with NO sub-page
;     nesting, so the section is realized as prefixed sibling pages
;     ("Baka - General" / "Baka - Timing" / "Baka - Resist" / "Baka - Spank"
;     / "Baka - Scenes & FX"), grouped contiguously - the §81 precedent
;     (separate expandable pages, not one long page); choice FLAGGED for the
;     user gate (Task 2.1).
;   - module pages UNCHANGED in position/content (Lap Sitting / Cum Effects /
;     Fill Her Up / Acheron / SlaveTats / GS Poses).
;   - NO NEW OPTIONS (no-stubbing rule): what does not exist today (clean
;     uninstall, stop-all beyond the panic reset, framework-native settings)
;     is the REV-109 gap list (era doc; polish pool), not built here.
;   - RIDERS (user ruling 2026-10-1X): the full-surface ASCII sweep (receipt:
;     0 non-ASCII in every runtime string literal, swept comment-stripped
;     this rev) + the display-length audit (labels >40 chars / values >30
;     chars = findings; fixes per class (a) shorten / (b) label-vs-info split;
;     every reworded string -> §7 register, bulk entry).
; ============================================================================

; ============================================================================
; REV-109c MCM RESTRUCTURE PASS 3 (user ruling 2026-10-1X): the "Baka
; Interactions" page is ONE page whose body STACKS the six family sections
; (General / Timing / Resist / Spank / Scenes & FX / Lap Sitting - the
; user's own wording), each preceded by a section-header row:
;   - SUPERSESSION BANNER (not silent deletion): REV-109b's in-page
;     section-NAVIGATION model - the _biSection state, the index render,
;     the "Open" rows, the "<< Back" rows, the nav OIDs + the
;     CurrentPage-guarded handler chain - is REMOVED by this pass per the
;     user's ruling. Register entry 17a ("Open"/"<< Back" drafts) is VOIDED
;     with it: the strings it gated no longer exist.
;   - PAGE HEADER: the REV-76 title + tagline rider (carried from the
;     Settings header pair).
;   - SECTION HEADERS: the REV-80 house pattern - spacer + header row
;     (the "Auto-Apply Sets" exemplar, SlaveTats page).
;   - CENSUS (Task 1.3): every REV-109 option present EXACTLY ONCE in the
;     stacked body, zero lost, zero duplicated (before == after enforced;
;     receipt in the build record).
;   - ASCII sweep (Task 1.5): the new surfaces are the page/section header
;     rows + spacers; the six section names are the user's own list
;     (register 17b, cited not gated).
; ============================================================================

SkyrimNet_BakaIntegration Main    ; REV-106: plain member variable, NOT a compiled
                                  ; Auto property - resolved at runtime below. All
                                  ; consumer sites are unchanged (same name, same
                                  ; members); only the BINDING changed.

Bool _gsFound = False             ; REV-106: cached GS esp presence (a found state
                                  ; is permanent for a save's lifetime; an absent
                                  ; esp re-probes at the next _BuildPages - the
                                  ; GetFormFromFile-on-absent-esp hard-error rule
                                  ; cited at SNBaka_CumDetectionModule L22).

; REV-106 Task 1.1 - the motherboard resolution, presence-gated, sentinel-once:
; when found, the result is cached for the session (plugins can't change mid-run),
; so the "found" sentinel logs ONCE; when absent, _ResolveMain re-probes at every
; OnGameReload, so the "absent" sentinel logs ONCE PER LOAD (the REV-105
; busy-service probe's once-per-load discipline; grep
; "[SNBaka] MCM motherboard resolution" in Papyrus.0.log).
SkyrimNet_BakaIntegration Function _ResolveMain()
    If Main != None
        Return Main
    EndIf
    Main = Game.GetFormFromFile(0xD62, "SkyrimNet_BakaIntegration.esp") as SkyrimNet_BakaIntegration
    If Main != None
        Debug.Trace("[SNBaka] MCM motherboard resolution (REV-106 S4a): found - module pages build")
    Else
        Debug.Trace("[SNBaka] MCM motherboard resolution (REV-106 S4a): ABSENT - Baka module pages not built (framework MCM carries on)")
    EndIf
    Return Main
EndFunction

; REV-106 Task 1.3 - GS Poses presence gate (the leaked one: the page previously
; rendered unconditionally and wrote GSAnim.GenderPolicy even with the GS esp
; absent - a dead page per the §74 class). Same probe the motherboard's module-arm
; uses (SkyrimNet_BakaIntegration L9068: GetFormFromFile(0xD61, GS esp)). Log-only
; sentinel; no player-facing text.
Bool Function _GSInstalled()
    If _gsFound
        Return True
    EndIf
    If DeDService.PanelModuleInstalled("gs-poses")   ; S457 L7: the descriptor registry (gs-poses.json requires the GS esp)
        _gsFound = True
        Debug.Trace("[SNBaka] MCM GS-poses probe (REV-106 S4a): present")
        Return True
    EndIf
    Debug.Trace("[SNBaka] MCM GS-poses probe (REV-106 S4a): absent - GS Poses page not built")
    Return False
EndFunction


Int _enabledOID = -1
Int _panicOID = -1
Int _clothesPanicOID = -1   ; S498
; S319 (user, S318): the DeD keys live in the MCM (Magelight cannot run DeD's routing from a key).
Int _dedOpenKeyOID = -1
Int _dedSpankKeyOID = -1
Int _dedOpenUnbindOID = -1   ; S331: "Unbind" rows under each DeD key (user ask, REV-196 test)
Int _dedSpankUnbindOID = -1
Int _dedPoseRingKeyOID = -1      ; S438: the Pose ring key (GS Poses installed only)
Int _dedPoseRingUnbindOID = -1
Int _dedBakaWheelKeyOID = -1     ; S487: the Baka interaction wheel key (Baka installed only)
Int _dedBakaWheelUnbindOID = -1
Int _dedDirectorKeyOID = -1      ; S467: the Director key (opens the panel on the Director)
Int _dedDirectorUnbindOID = -1
Int _lapSitOID = -1
Int _playerTargetOID = -1
Int _femaleOnlyOID = -1
; REV-145 (baka-daemon.md REV-144 SS-B/SS-D): the ambient daemon controls.
; REV-146a (user ruling: Prisma ONLY): _mephalaOID/_molagBalOID RETIRE -
; the MCM toggles are GONE; the Prisma footer buttons (numeric 900/901)
; are the only mode surface. _ambientSexOID = the three-level target-sex
; dropdown (ruling (c), the SS-C fold).
Int _mephalaOID = -1
Int _molagBalOID = -1
Int _ambientSexOID = -1      ; S544: the Who with whom row now
Int _gsMenPosesOID = -1      ; S544
Int _stPairOID = -1          ; S544
Int _stPlayerTargetOID = -1  ; S544: only without Baka
Int _compPairsOID = -1   ; S522
Int _downActsOID = -1   ; S528
Int _execGateOID = -1      ; REV-93 Task 1: ported from the DEAD v7 script (REV-92 built it there by
                      ; mistake — SkyrimNet_BakaIntegration_MCM is the neutered pre-REV-76 quest;
                      ; THIS quest is the live MCM). Levels: 0 Unlimited / 1 Companions ask /
                      ; 2 Always ask; key SNBaka.ExecuteGateLevel (player-keyed StorageUtil).
                      ; REV-94 Task 2.2: DEFAULT = 0 (Unlimited) USER-CONFIRMED 2026-10-11
                      ; (literal default in _ExecGateLevel below and in _ExecuteGateLevel on
                      ; the integration side: GetIntValue(..., 0) both).
Int _animatedTearsOID = -1
Int _slHoldOID = -1   ; S470 the SexLab start hold (DeD.SLHold.On, None-keyed, default on)
Int _hugDurOID = -1
Int _molestDurOID = -1
Int _kissDurOID = -1
Int _touchDurOID = -1
Int _stageDurOID = -1
Int _cooldownOID = -1
Int _resistEnabledOID = -1
Int _resistDifficultyOID = -1
Int _npcEscapeChanceOID = -1
Int _npcStageTimeOID = -1
Int _escalationWindowOID = -1
Int _escalationDifficultyOID = -1
Int _struggleModeOID = -1    ; S453: the struggle game (StorageUtil SNBaka.StruggleMode)
Int _struggleLevelOID = -1   ; S453: level scaling percent (StorageUtil SNBaka.StruggleLevelScale)
Int _qteKeysOID = -1        ; REV-109 length audit (class (b) split): the QTE-keys
                            ; text option gains an OID purely to carry its detail
                            ; in InfoText (label short, detail in the info).
Int _spankPlayerOID = -1
Int _spankMaleOID = -1
Int _spankFurnitureOID = -1
Int _spankTatIntensityOID = -1
Int _spankHealFactorOID = -1
Int _sexBackendOID = -1
Int _sceneHandoffOID = -1   ; S333
Int _expressionsOID = -1
Int _exprIntensityOID = -1
Int _creatureEscOID = -1
Int _creatureOnPCOID = -1
Int _creatureCombatOID = -1
Int _creatureFollowerHitOID = -1
Int _creatureSceneOID = -1
Int _llmGateOID = -1
Int _tattooAskOID = -1    ; [REV-178e rider 4 / S250] LLM tattoo selection kill-switch row
Int _bakaCaseCueOID = -1  ; [REV-179 Leg 2] SNBaka.CaseInCue compose-time toggle row
Int _notifyOID = -1
Int _debugLogOID = -1
; S516 (the user: the release test kit replaces every earlier test run, buttons included): these four stay declared only
; so saves made with them load quietly; nothing sets or reads them.
Int _selfTestOID = -1
Int _downedTestOID = -1
Bool _downedTestNext = False
Bool _gsLoadCheckNext = False   ; S465: the GS load-alias check, 5 s after a load
Bool _selfTestNext = False
Int _creatureVictimSexOID = -1
Int _creatureBackendOID = -1
Int _creatureSuccessOID = -1
Int _creatureHitChanceOID = -1
Int _humanOnHitOID = -1
Int _humanHitChanceOID = -1
Int _escapeGraceOID = -1
Int _creatureStruggleDurOID = -1
Int _creatureGraceOID = -1
Int _creatureGroupSizeOID = -1
Int _sellSlaveryOID = -1
Int _followerSlaveryOID = -1
Int _slaveryDistOID = -1
Int _sellDestOID = -1      ; S456: Where they sell you (both auctions installed)
Int _enslaveDestOID = -1   ; S456: Where companions go (FSM + Slave Auction installed)
Int _fsmKnowOID = -1       ; S456 B5: FSM slaves know
Int _fsmBioOID = -1        ; S456 B5: Update their bios
Int _tiedHoursOID = -1
; REV-63 detection + inflation triggers (own pages since REV-80: Cum Effects / Fill Her Up)
Int _cumDetectOID = -1
Int _decalOID = -1     ; REV-134d: Decal Source Selection dropdown (retires the _slProxyOID toggle)
Int _cumExtraOID = -1  ; S365 P4: Extra Decal Source (places the main source cannot draw)
Int _fhuAwareOID = -1
; REV-153: Follow-up Prompt on the Fill Her Up page (the REV-134f pattern
; applied to FHU; label/tooltip DRAFT per the user's exchange shape -- "a
; similar format to the cum detection prompt + optional direct narration
; trigger", register-cited, entry 33) -- the MCM gate for the optional
; inflation-cue direct narration (motherboard property bFHUInflateNarration,
; default OFF; the gated sdb_fhu_inflate_narr event type + its yaml carry the
; register entry-33 guidance DRAFT).
Int _fhuNarrOID = -1
; REV-154: FHU ambient bystander cues on the Fill Her Up page (the planner's
; 30%/60% expose bands, the cum-ambient pattern applied to FHU; the 153/134f
; Follow-up Prompt pattern for the narration second surface): the
; "Ambient Narration" toggle (motherboard bFHUAmbientNarration, DEFAULT OFF;
; gated sdb_fhu_ambient_narr event type + its yaml carry the register
; entry-34 guidance DRAFT) + the two band-floor sliders (percents of FHU
; maxInflation; planner defaults 30/60; label/tooltip DRAFTs, register
; entry 34 -- the C5 ruling: planner values = defaults, MCM = the user valve).
Int _fhuAmbNarrOID = -1
Int _fhuNoticeOID = -1
Int _fhuHeavyOID = -1
; REV-161 4.4: the FHU ambient cadence slider (key SNBaka.FHUAmbientCadence,
; default 60s = the REV-154 historic cadence; label = register DRAFT).
Int _fhuAmbCadOID = -1
; REV-159 5.1/5.2 (user-ruled at the dogfood): the Baka-side mode-narration
; toggles + cadence sliders on the Baka Interactions page (Ambient Modes
; section). Narration toggles = motherboard properties bMephalaModeNarration
; / bMolagBalModeNarration (DEFAULT OFF; the gated second surface for daemon
; mode-action executions, 134f pattern; labels/tooltips = register entry 37
; DRAFTs). Cadence sliders = StorageUtil keys SNBaka.MephalaCadence /
; SNBaka.MolagBalCadence (15s-240s; defaults 45/15, read live at every arm +
; tick -- no re-arm needed).
; [REV-174 D3 LEG 4] _mephNarrOID/_molagNarrOID REMOVED with the motherboard
; narration properties (the reaction lanes + their per-lane toggles are the surface)
Int _mephCadOID   = -1
Int _molagCadOID  = -1
; REV-167 t3 (entry 44, §3.4/§5-2.5): the selection surfaces. Baka
; Interactions gains the Molag's Madness + Banded Actions toggles
; (the Madness/Banded keys RETIRED at REV-174; any stored value is inert),
; the four Baka-mode subject/target dropdowns (SNBaka.MephalaSubject/
; Target, SNBaka.MolagBalSubject/Target, DEFAULT 0 = Random = shipped
; behavior), and the Target Link Weight slider (SNBaka.TargetLinkWeight
; float, DEFAULT 70). GS Poses gains the four GS-mode dropdowns
; (GSAnim.SanguineSubject/Target, GSAnim.SheogorathSubject/Target) and
; the Sheogorath Selection toggle (GSAnim.SheoSelection, DEFAULT ON =
; Perverse Fit -- the runtime default already holds). Labels + tooltips
; are register entry 44 DRAFTs (the user's pen). [REV-174 A3/D1] the
; Madness + Banded toggle OIDs are RETIRED with the toggles.
Int _mephSubOID      = -1
Int _mephTgtOID      = -1
Int _molagSubOID     = -1
Int _molagTgtOID     = -1
; [REV-178 L3] the per-mode Selection Method dropdown OIDs (above the pools)
Int _mephMethodOID   = -1
Int _molagMethodOID  = -1
Int _sangMethodOID   = -1
Int _sheoMethodOID   = -1
; [REV-174a A36c] _linkWtOID RETIRED with the Target Link Weight slider (RP is
; prompt-side now, A36a; the two-tier weighted draws retired with it). The
; member stays declared per the REV-146a never-bound (-1) no-op convention.
Int _linkWtOID       = -1
; [REV-174a A34b] per-module player-target toggles: Baka's "NPCs May Target
; You" stays on its page (REV-145 home); GS gains "Player can be targeted"
; on the GS Poses page (GSAnim.PlayerTargetable, the exact key the roster
; gate + _PoseVibe guard read). [REV-174a D4] Settings-page Debug
; Notifications (shared GSAnim.DebugNotify key, default OFF).
Int _gsPlayerTgtOID  = -1
Int _gsCaseCueOID    = -1    ; [REV-179 Leg 2] GSAnim.CaseInCue compose-time toggle row
Int _gsDebugNotifyOID = -1
Int _sangSubOID      = -1
Int _sangTgtOID      = -1
Int _sheoSubOID      = -1
Int _sheoTgtOID      = -1
Int _sheoSelOID      = -1
; REV-159 5.1/5.2/5.3 -> [REV-174e Leg 4]: the Sanguine + Sheogorath
; mode-narration toggles REMOVED (2026-10-31 user ruling, decoupled from cadence;
; keys GSAnim.SanguineModeNarr/GSAnim.SheogorathModeNarr orphaned, no migration; the
; fanned-out lane toggles are the sole narration gate); the cadence sliders
; (GSAnim.NudgeInterval of record 137f / GSAnim.T3Interval, 15s-240s), and
; the three per-route pose-narration toggles (DEFAULT ON, current behavior
; preserved; TITLES USER-AUTHORED per the 137f rider, register-cited:
; "Sanguine Pose Narration" / "Emergent Pose Narration" / "Player Initiated
; Pose Narration"; tooltips = register entry 37 DRAFTs with the lean
; "narration cue" resolution).
; [REV-174e Leg 4] _sangNarrOID/_sheoNarrOID REMOVED with the Mode Narration
;   toggles (keys orphaned, no migration; Reaction Lanes = sole gate surface)
Int _sangCadOID       = -1
Int _sheoCadOID       = -1
; [REV-174d Leg 3.2] _poseNarrSangOID RETIRED with the "Sanguine Pose Narration" toggle
;   (REV-174a D3 lanes-only; key GSAnim.PoseNarrSanguine orphaned, no migration).
Int _poseNarrEmOID    = -1
Int _poseNarrPlOID    = -1
; [REV-178b Leg 2.3] the pose reaction-lane toggles (GS Poses page).
Int _gsPoseLaneNarrOID     = -1
Int _gsPoseLaneThoughtOID  = -1
Int _gsPoseLanePSpeechOID  = -1
Int _gsPoseLanePThoughtOID = -1
Int _gsPoseLaneIntOID = -1   ; S331
; [REV-174 D3 A15] REACTION-LANE toggles -- the master + 8 Baka lane
; properties (Baka Interactions page) + the GS master/lane StorageUtil keys
; (GS Poses page). ALL ON by default (R-LANE-DEFAULTS; A15). Labels/tooltips
; are register DRAFTs at the user's pen.
Int _reactArbOID          = -1
Int _mephLaneNarrOID      = -1
Int _mephLaneThoughtOID   = -1
Int _mephLanePSpeechOID   = -1
Int _mephLanePThoughtOID  = -1
Int _molagLaneNarrOID     = -1
Int _molagLaneThoughtOID  = -1
Int _molagLanePSpeechOID  = -1
Int _molagLanePThoughtOID = -1
; [REV-174f Leg 4.4] Baka ACTION lanes (neutral fanned set; None-keyed
; SNBaka.Action.Lane_* StorageUtil keys, defaults narr/pspeech/pthought ON,
; thought OFF per the A15 mirror; register DRAFT).
Int _bakaActLaneNarrOID    = -1
Int _bakaActLaneThoughtOID = -1
Int _bakaActLanePSpeechOID = -1
Int _bakaActLanePThoughtOID = -1
Int _bakaActLaneIntOID = -1   ; S331
Int _gsReactArbOID        = -1
Int _gsSangLaneNarrOID    = -1
Int _gsSangLaneThoughtOID = -1
Int _gsSangLanePSpeechOID = -1
Int _gsSangLanePThoughtOID = -1
Int _gsSheoLaneNarrOID    = -1
Int _gsSheoLaneThoughtOID = -1
Int _gsSheoLanePSpeechOID = -1
Int _gsSheoLanePThoughtOID = -1

; REV-134c: More Cum (register 24, ruled at REV-133c but mis-built into the RETIRED
; v7 script -- the §148 wrong-script root cause) is finally built HERE, in the live
; script. Default OFF (user ruling, REV-134c; motherboard property bMoreCumEnabled
; flipped to False in the same rev).
Int _moreCumOID = -1
; REV-134f: Follow-up Prompt (user-ruled dogfood 2026-10-21, name + tooltip
; verbatim) -- the MCM gate for the optional ambient-cue direct narration
; (motherboard property bCumFollowUpNarration, default OFF; the gated
; sdb_cum_ambient_narr event type + its yaml carry the register entry-22 text).
Int _cumFollowUpOID = -1
; REV-161 4.4: the cum ambient cadence slider (key SNBaka.CumAmbientCadence,
; default 60s = the REV-122 historic cadence; the accept re-arms the rule live).
Int _cumAmbCadOID = -1
Int _cumLifeOID = -1    ; S365 leg 2: Cum Lasts (minutes, SNBaka.CumLifetimeMin)
Int _cumHoldOID = -1    ; S413: SNBaka.CumHoldDecals (register draft)
Int _cumDrawOID = -1    ; S413: SNBaka.CumDrawMissing (register draft)
; S354 (DeD Downed A5b): the REV-68 Acheron Bridge settings are gone with the bridge (S353).
; acheron-stale-pacify-sweep spec (REV-186 production) — the manual release valve for stuck pacified
; actors: the spec's cadenced sweep was scrapped by user ruling (upstream fix owns prevention), so
; this button is the retained safety net for actors stuck by any route outside the fixed pipeline.
Int _achPacifyReleaseOID = -1
Int _achPrepareOID = -1   ; S342 (D-A58): "Prepare to Remove Acheron"
; REV-72 "SlaveTats Degradation Sets" section (own "SlaveTats" page since REV-79) — SNBaka_SlaveTatsModule state
; (SNBaka.ST.* StorageUtil keys, player-keyed). Set section/name values are picked from the
; PrismaUI SlaveTats menu (SNSlaveTats_Menu view) rather than typed here; the MCM exposes
; the event toggles + Refresh + status, presence-gated like the other plugin sections.
Int _stEnabledOID
Int _stSpankOID
Int _stDefeatOID
Int _stEscalOID
Int _stRefreshOID
Int _stStatusOID
Int _stPickOID
; REV-74 Task 4 — color / release / observation additions (SNBaka.ST.* keys, module defaults).
Int _stDefaultColorOID
Int _stRemoveOnReleaseOID
Int _stObserveOID
; REV-156 — ambient exposure pass surfaces (the daemon-tick consumer of
; ResolveVisibility; the REV-74 Observe toggle is FOLDED to it as master
; gate). Register entry 35 DRAFTs (labels/tooltips at the user's pen).
Int _stAmbientPctOID     ; "Ambient Exposure Chance" (SNBaka.ST.AmbientPct, default 35)
Int _stAmbientNarrOID    ; "Tattoo Ambient Narration" (SNBaka.ST.AmbientNarr, DEFAULT OFF)
Int _stAmbFloorOID       ; REV-161 4.4: "Tattoo Ambient Cue Interval" (SNBaka.ST.AmbientFloor, DEFAULT 600s)
; REV-85 Phase B — GS Poses top-level page: the gender policy mode selector
; (GSAnim.GenderPolicy StorageUtil int on None; 0 = female-only default).
Int _gsGenderPolicyOID = -1
Int _stIntroOID = -1        ; REV-109 length audit (class (b) split): the ST intro
                            ; text option - short label, full sentence in InfoText.
Int _gsIntroOID = -1        ; REV-109 length audit (class (b) split): the GS Poses
                            ; intro text option - same shape.
; REV-109c: the REV-109b in-page navigation state + nav OIDs (_biSection,
; _biBackOID, _biNav*OID) are REMOVED with the navigation model per the
; pass-3 ruling (supersession banner at the file header). The stacked body
; renders every section unconditionally - no section state, no nav OIDs.

Event OnConfigInit()
    ModName = "Delectatio et Dominium"
    _ResolveMain()   ; REV-106 S4a: runtime motherboard resolution BEFORE the page build
    _BuildPages()
    ; REV-76 canary — first-registration sentinel (one-time, per-player): versioned
    ; marker + the one greppable line. Grep "[SNBaka] MCM canary" in Papyrus.0.log.
    StorageUtil.SetIntValue(Game.GetPlayer(), "SNBaka.MCMDeD.v1", 1)
    _RegisterDeDKeys()
    _DomPush()   ; S478
    _RegisterReviveEvent()   ; S363 (DeD Downed revive R2): a new game gets it too
    Debug.Trace("[SNBaka] MCM canary: Delectatio et Dominium registered (v" + GetVersion() + ", pages=" + Pages.Length + " [incl Acheron + SlaveTats], Main=" + Main + ")")
EndEvent

; SkyUI MCM quests DO reliably receive OnGameReload on every load — unlike a bare Quest, whose
; OnPlayerLoadGame never fires. So we use it to re-run the main quest's Setup() on every load, which
; re-asserts the decorator + mod-event registrations (RegisterForModEvent does NOT survive save/load).
; This is what makes the creature hand-off and the AEL/menu events work after a reload.
Event OnGameReload()
    Parent.OnGameReload()
    _ResolveMain()   ; REV-106 S4a: re-probe per load while the motherboard is absent
                     ; (once-per-load sentinel; a found result is cached, never re-probed)
    ; REV-76 canary — load-time self-check sentinel (doubles as the alias-delivery
    ; probe: this event is dispatched via SKI_PlayerLoadGameAlias, the exact event
    ; the OLD quest's instance never received on the Hadrian save; grep
    ; "[SNBaka] MCM canary reload").
    Debug.Trace("[SNBaka] MCM canary reload: OnGameReload delivered, Main=" + Main)
    _AcheronHandover()   ; S342 (D-A58): Acheron's toggle -> DeDService, the spec 14 cleanup, the switched-off handover
    If Main
        Main.Setup()
    EndIf
    _RegisterDeDKeys()
    _DomPush()   ; S478
    _RegisterReviveEvent()   ; S363 (DeD Downed revive R2)
    _VictorWatchClear("a load")   ; S389: an encounter is not saved, its watchers' holds would be
    _VictorCalmClear("a load")    ; S391: nor is the victors' calm
    ; S386 (audit B1): GS Poses' muse toggle is session-scoped, and the alias meant to reset it at a load never binds
    ; (its script sits on the quest, not the alias, in SkyrimNet_AnimationsGS.esp). This event does arrive on every
    ; load, and the flag is a plain StorageUtil key, so the reset lives here; no GS script is referenced.
    Debug.Trace("[DeD] reload: GS muse flag " + StorageUtil.GetIntValue(None, "GSAnim.Muse", 0) + " at the load -- S386")
    If StorageUtil.GetIntValue(None, "GSAnim.Muse", 0) == 1
        StorageUtil.SetIntValue(None, "GSAnim.Muse", 0)
        Debug.Trace("[DeD] reload: GS muse reset to off (session-scoped) -- S386")
    EndIf
    ; S465: GS Poses registers from its load alias; on a save whose alias never filled, restart that quest (OnUpdate).
    If Game.GetModByName("SkyrimNet_AnimationsGS.esp") != 255
        _gsLoadCheckNext = True
        RegisterForSingleUpdate(5.0)
    EndIf
EndEvent

; S363 (DeD Downed revive, user rules R1-R6): DeDDowned.dll sends DeD_ReviveApproach (sender = the companion) when a
; companion breaks off to get the downed player back up. The walk is the engine's own PathToReference (a latent call);
; DeDDowned.dll watches the distance and does the kneel and the potion / spell once the companion is beside the player.
Function _RegisterReviveEvent()
    RegisterForModEvent("DeD_ReviveApproach", "OnDeDReviveApproach")
    RegisterForModEvent("DeD_ThiefShow", "OnDeDThiefShow")         ; S363 K4 / D-K6
    RegisterForModEvent("DeD_ThiefRelease", "OnDeDThiefRelease")   ; S363 K4
    RegisterForModEvent("DeD_VictorWatch", "OnDeDVictorWatch")     ; S389: the victors stay and watch
    RegisterForModEvent("DeD_VictorCalm", "OnDeDVictorCalm")       ; S391: the victors are calmed for the encounter
EndFunction

; S392: DeDDowned.dll no longer calms the victors (an unaggressive enemy reads as no enemy, and calmed enemies did not
; fight back - S363 J3); the handler and the load-time clear stay so a save made with [REV-209] gets its aggression back.
; S391: DeDDowned.dll sends DeD_VictorCalm "on" for every victor of a party defeat (Aggression 0: they start no fight of
; their own - a rabbit, a captive, a passer-by - but still defend themselves), "off" when the encounter and the "after"
; are over, and "clear" (sender = the player) for everyone. The old value is kept in DeD.CalmAgg on the actor and the
; list in DeD.VictorCalm, so a save made mid-encounter is put right at the next load.
Function _VictorCalmRelease(Actor akWho)
    If !akWho || !StorageUtil.HasFloatValue(akWho, "DeD.CalmAgg")
        Return
    EndIf
    Float old = StorageUtil.GetFloatValue(akWho, "DeD.CalmAgg", 0.0)
    akWho.SetActorValue("Aggression", old)
    StorageUtil.UnsetFloatValue(akWho, "DeD.CalmAgg")
    If !akWho.IsDead()
        akWho.EvaluatePackage()
    EndIf
    Debug.Trace("[DeD_MCM] victor calm: " + akWho.GetDisplayName() + " aggression back to " + old + " -- S391")
EndFunction

Function _VictorCalmClear(String asWhy)
    Actor p = Game.GetPlayer()
    Int n = StorageUtil.FormListCount(p, "DeD.VictorCalm")
    If n <= 0
        Return
    EndIf
    Int i = 0
    While i < n
        _VictorCalmRelease(StorageUtil.FormListGet(p, "DeD.VictorCalm", i) as Actor)
        i += 1
    EndWhile
    StorageUtil.FormListClear(p, "DeD.VictorCalm")
    Debug.Trace("[DeD_MCM] victor calm: " + n + " victor(s) released (" + asWhy + ") -- S391")
EndFunction

Event OnDeDVictorCalm(String asEventName, String asStrArg, Float afNumArg, Form akSender)
    Actor p = Game.GetPlayer()
    If asStrArg == "clear"
        _VictorCalmClear("asked")
        Return
    EndIf
    Actor c = akSender as Actor
    If !c || c == p
        Return
    EndIf
    If asStrArg == "off"
        _VictorCalmRelease(c)
        StorageUtil.FormListRemove(p, "DeD.VictorCalm", c, True)
        Return
    EndIf
    If asStrArg == "on" && !c.IsDead()
        If !StorageUtil.HasFloatValue(c, "DeD.CalmAgg")
            StorageUtil.SetFloatValue(c, "DeD.CalmAgg", c.GetActorValue("Aggression"))
        EndIf
        StorageUtil.FormListAdd(p, "DeD.VictorCalm", c, False)
        c.SetActorValue("Aggression", 0.0)
        c.StopCombatAlarm()
        Debug.Trace("[DeD_MCM] victor calm: " + c.GetDisplayName() + " unaggressive (was " + StorageUtil.GetFloatValue(c, "DeD.CalmAgg", 0.0) + ") -- S391")
    EndIf
EndEvent

; S389 (user: "the bandits that beat us all went back about their business leaving us where we lay. They should stay
; nearby looking at us, ready to approach when it's their turn"): DeDDowned.dll sends DeD_VictorWatch for everyone who
; beat the party and waits - "walk" (come to the player), "hold" (stand still and watch), "off" (released: their turn, a
; fight, the end), and "clear" (sender = the player: everyone). The stand is DeD_DownedHoldPackage (DeD_Framework.esp
; 0x807, a DoNothing package) as a PapyrusUtil override; the look is SetLookAt. Package overrides are saved, so the
; watchers are listed in DeD.VictorWatch and released at every load (an encounter is not saved).
Package Function _VictorWatchPackage()
    If !Game.IsPluginInstalled("DeD_Framework.esp")
        Return None
    EndIf
    Return Game.GetFormFromFile(0x807, "DeD_Framework.esp") as Package
EndFunction

Function _VictorWatchRelease(Actor akWho, Package akHold)
    If !akWho
        Return
    EndIf
    If akHold
        ActorUtil.RemovePackageOverride(akWho, akHold)
    EndIf
    akWho.ClearLookAt()
    akWho.ClearKeepOffsetFromActor()   ; S405: the ring place ends with the watch
    If !akWho.IsDead()
        akWho.EvaluatePackage()
    EndIf
EndFunction

Function _VictorWatchClear(String asWhy)
    Actor p = Game.GetPlayer()
    Int n = StorageUtil.FormListCount(p, "DeD.VictorWatch")
    If n <= 0
        Return
    EndIf
    Package hold = _VictorWatchPackage()
    Int i = 0
    While i < n
        _VictorWatchRelease(StorageUtil.FormListGet(p, "DeD.VictorWatch", i) as Actor, hold)
        i += 1
    EndWhile
    StorageUtil.FormListClear(p, "DeD.VictorWatch")
    Debug.Trace("[DeD_MCM] victor watch: " + n + " watcher(s) released (" + asWhy + ") -- S389")
EndFunction

Event OnDeDVictorWatch(String asEventName, String asStrArg, Float afNumArg, Form akSender)
    Actor p = Game.GetPlayer()
    If asStrArg == "clear"
        _VictorWatchClear("asked")
        Return
    EndIf
    Actor c = akSender as Actor
    If !c || c == p
        Return
    EndIf
    ; S398: "walk|<FormID>" / "hold|<FormID>" - whom to watch: the player, or a downed companion
    String what = asStrArg
    Actor focus = p
    Int bar = StringUtil.Find(asStrArg, "|")
    If bar > 0
        what = StringUtil.Substring(asStrArg, 0, bar)
        Actor f = Game.GetForm(StringUtil.Substring(asStrArg, bar + 1) as Int) as Actor
        If f && !f.IsDead()
            focus = f
        EndIf
    EndIf
    Package hold = _VictorWatchPackage()
    If what == "off"
        _VictorWatchRelease(c, hold)
        StorageUtil.FormListRemove(p, "DeD.VictorWatch", c, True)
        Debug.Trace("[DeD_MCM] victor watch: " + c.GetDisplayName() + " released -- S389")
        Return
    EndIf
    If c.IsDead()
        Return
    EndIf
    StorageUtil.FormListAdd(p, "DeD.VictorWatch", c, False)
    c.SetLookAt(focus)
    If what == "hold"
        If hold
            ActorUtil.AddPackageOverride(c, hold, 31, 1)
            c.EvaluatePackage()
        EndIf
        Debug.Trace("[DeD_MCM] victor watch: " + c.GetDisplayName() + " stands and watches " + focus.GetDisplayName() + " (package " + hold + ") -- S389 / S398")
    ElseIf what == "ring"
        ; S405: "ring|<focus FormID>|<x>|<y>|<facing>" - a place on a ring around the one they watch (offsets in the
        ; focus's own frame), kept by the engine as the focus moves; they stand (DoNothing hold) and never walk up to it
        String[] parts = PapyrusUtil.StringSplit(asStrArg, "|")
        If parts.Length >= 5
            ; S504 walk, then settle: while walking only the keep-offset steers them (no stand-still hold fighting it);
            ; "settle" below hands them to the hold once they are there
            If hold
                ActorUtil.RemovePackageOverride(c, hold)
            EndIf
            c.KeepOffsetFromActor(focus, parts[2] as Float, parts[3] as Float, 0.0, 0.0, 0.0, parts[4] as Float, 250.0, 120.0)
            c.EvaluatePackage()
            Debug.Trace("[DeD_MCM] victor watch: " + c.GetDisplayName() + " walks to a place by " + focus.GetDisplayName() + " (" + parts[2] + ", " + parts[3] + ") -- S405 / S504")
        Else
            Debug.Trace("[DeD_MCM] victor watch: bad ring argument " + asStrArg + " -- S405")
        EndIf
    ElseIf what == "settle"
        ; S504: at the place (or near the ring, or out of time): the keep-offset ends and the stand-still hold alone
        ; keeps them; they turn to the one they watch once
        c.ClearKeepOffsetFromActor()
        If hold
            ActorUtil.AddPackageOverride(c, hold, 31, 1)
        EndIf
        c.EvaluatePackage()
        Float turn = c.GetHeadingAngle(focus)
        If turn > 30.0 || turn < -30.0
            c.SetAngle(0.0, 0.0, c.GetAngleZ() + turn)
        EndIf
        c.SetLookAt(focus)
        Debug.Trace("[DeD_MCM] victor watch: " + c.GetDisplayName() + " settles by " + focus.GetDisplayName() + " (turned " + turn + ") -- S504")
    ElseIf what == "walk"
        If hold
            ActorUtil.RemovePackageOverride(c, hold)
        EndIf
        Debug.Trace("[DeD_MCM] victor watch: " + c.GetDisplayName() + " walks to " + focus.GetDisplayName() + " -- S389 / S398")
        Bool arrived = c.PathToReference(focus, 0.6)
        Debug.Trace("[DeD_MCM] victor watch: " + c.GetDisplayName() + " PathToReference returned " + arrived + " -- S389")
    EndIf
EndEvent

; S386 (the 0.6.2 feedback: "Can we detect when other mods apply tattoos through Slavetats and bring up the custom
; description box when they do (if that setting is active)?"): SlaveTats sends SlaveTats-added (section, name, actor)
; for every mark it activates. The SlaveTats module sorts out its own applies and preview try-ons.
; S457 L5: the SlaveTats module's host (DeD_SlaveTatsHost) listens for it now.

; S363 (DeD Downed K4 / D-K6): DeDDowned.dll holds each robber in an alias of DeD_DownedThieves (DeD_Framework.esp
; 0x806, aliases Thief0..3; objective i targets alias i) so the thief is persistent. These two events show the
; objective (the map marker) once the player comes to, and complete / hide it and clear the alias when it is over.
Quest Function _ThiefQuest()
    Return Game.GetFormFromFile(0x806, "DeD_Framework.esp") as Quest
EndFunction

Event OnDeDThiefShow(String asEventName, String asStrArg, Float afNumArg, Form akSender)
    Quest q = _ThiefQuest()
    Int slot = afNumArg as Int
    If !q || slot < 0 || slot > 3
        Debug.Trace("[DeD_MCM] thief show: no DeD_DownedThieves quest or bad slot " + slot + " -- S363")
        Return
    EndIf
    If !q.IsRunning()
        q.Start()
    EndIf
    q.SetObjectiveCompleted(slot, False)
    q.SetObjectiveFailed(slot, False)   ; S363 E13: a slot reused after a failed recovery
    q.SetObjectiveDisplayed(slot, True)
    q.SetActive(True)
    Debug.Trace("[DeD_MCM] thief show: objective " + slot + " displayed for " + akSender + " -- S363")
EndEvent

Event OnDeDThiefRelease(String asEventName, String asStrArg, Float afNumArg, Form akSender)
    Quest q = _ThiefQuest()
    Int slot = afNumArg as Int
    If !q || slot < 0 || slot > 3
        Debug.Trace("[DeD_MCM] thief release: no DeD_DownedThieves quest or bad slot " + slot + " -- S363")
        Return
    EndIf
    If asStrArg == "done"
        q.SetObjectiveCompleted(slot, True)
    ElseIf asStrArg == "failed"   ; S363 E13: the oldest hold made room for a new thief - the recovery failed
        q.SetObjectiveFailed(slot, True)
    Else
        q.SetObjectiveDisplayed(slot, False)
    EndIf
    ReferenceAlias ra = q.GetAlias(slot) as ReferenceAlias
    If ra && asStrArg != "failed"   ; S363 E13: on "failed" DeDDowned.dll has already forced the new thief into this alias
        ra.Clear()
    EndIf
    Debug.Trace("[DeD_MCM] thief release: objective " + slot + " " + asStrArg + ", alias cleared -- S363")
EndEvent

Event OnDeDReviveApproach(String asEventName, String asStrArg, Float afNumArg, Form akSender)
    Actor c = akSender as Actor
    Actor p = Game.GetPlayer()
    If !c || c.IsDead() || c == p
        Return
    EndIf
    ; S405: a FormID in the argument - a victor walking to a beaten fellow to help them up
    ObjectReference dest = p
    If asStrArg != "" && asStrArg != "player"
        Actor t = Game.GetForm(asStrArg as Int) as Actor
        If !t || t.IsDead()
            Debug.Trace("[DeD_MCM] revive approach: no living target " + asStrArg + " -- S405")
            Return
        EndIf
        dest = t
    EndIf
    Debug.Trace("[DeD_MCM] revive approach: " + c.GetDisplayName() + " paths to " + (dest as Actor).GetDisplayName() + " -- S363 / S405")
    Bool arrived = c.PathToReference(dest, 1.0)
    Debug.Trace("[DeD_MCM] revive approach: " + c.GetDisplayName() + " PathToReference returned " + arrived + " -- S363")
EndEvent

; ============================================================================
; S319 - THE DeD KEYS (user ruling S318: assignable in the MCM, which keeps the
; DeD version number and the key assignments while the rest moves to Magelight).
; Both unbound by default (D-P3). Keys are StorageUtil ints on the None key:
;   DeD.Key.Open   "Open DeD" - exactly what casting DeD Interact does (DeDService
;                  routing; without the panel, Baka's PowerPressed like the old power)
;   DeD.Key.Spank  "Spank (in a scene)" - only during a sex scene: one partner is
;                  spanked at once, more than one opens the "Spank who?" choice
; ============================================================================
String Function DeDVersionText()
    Return "0.7.5"   ; S576: 0.7.5 = 0.7.4 + S576 (SkyrimNet 1.5.1). S575: 0.7.4 = 0.7.3 + S575 (relationships). S574: 0.7.3 = 0.7.2 + S574 (script calls, the creature turn). S545: 0.7.2 = S520-S545. S519c: 0.7.1 = S499-S519 (Defeat fixes and creature turns, Dirty Talk fixes, Paired Align by Hedgeborn (Shin)). 0.7.0 = S472-S498 + DeD Dirty Talk released. S471: 0.6.7 = S451-S470 (who with whom, VR, the button mash, Slave Auction, the modules, Director Mode, the creature defeat, lingering harm, the SexLab start hold, Ask / Agree to tattoo) (REV-243); S450: 0.6.6 = S448 (the defeat-mod safety-lock override, covert Drug Food, Ask to tattoo, the preview redraw, tattoo by force on bound arms) (REV-226); S436: 0.6.5 = S420 bridge scripts, S432 tie up + child check, S434 GS cue text, S435 spank tap/ring, S436 Enslave [DOM] (REV-218); S411: 0.6.4 = S405 + S407 to S409 (REV-216); S387: 0.6.3 = the audit fixes and the 0.6.2 feedback sections S380-S386 (REV-206); S378: 0.6.2 = the DeD Downed hardening S372-S378, the defeat history, the menu speed (REV-205); S363: 0.6.1 = the DeD Downed hardening + the S365 Cum v2 / FHU / SlaveTats fixes (REV-204); 0.6.0 = REV-201
EndFunction

; S331: the Unbind row is greyed out while its key is unbound.
Int Function _UnbindFlag(String asKey)
    If StorageUtil.GetIntValue(None, asKey, -1) > 0
        Return OPTION_FLAG_NONE
    EndIf
    Return OPTION_FLAG_DISABLED
EndFunction

; S457 (ruling D3): the one writer of the DeD keys, for the MCM's key maps and the panel's Hotkeys rows alike.
; -1 = unbound. The Open / Spank keys are registered here; GS reads its ring key when told (SNAnimGS_RingConfig).
Function _SetDeDKey(String asStore, Int aiCode, String asWhy)
    If aiCode <= 0
        aiCode = -1
    EndIf
    StorageUtil.SetIntValue(None, asStore, aiCode)
    If asStore == "DeD.Key.PoseRing"
        SendModEvent("SNAnimGS_RingConfig")
    ElseIf asStore == "DeD.Key.BakaWheel"   ; S487: the Baka DLL reads its wheel key on this event
        SendModEvent("SNBaka_WheelConfig")
    Else
        _RegisterDeDKeys()
    EndIf
    Debug.Trace("[DeD_MCM] " + asStore + " = " + aiCode + " (" + asWhy + ") -- S457 D3")
EndFunction

; S457 D3: the panel row id -> its StorageUtil key ("" = not a DeD key row).
String Function _PanelKeyStore(String k)
    If k == "key.open"
        Return "DeD.Key.Open"
    ElseIf k == "key.spank"
        Return "DeD.Key.Spank"
    ElseIf k == "key.posering"
        Return "DeD.Key.PoseRing"
    ElseIf k == "key.director"   ; S467
        Return "DeD.Key.Director"
    ElseIf k == "key.bakawheel"   ; S487
        Return "DeD.Key.BakaWheel"
    EndIf
    Return ""
EndFunction

; S457 D3: True when another DeD key already uses this code.
Bool Function _DeDKeyTaken(String asStore, Int aiCode)
    If aiCode <= 0
        Return False
    EndIf
    String[] all = new String[5]
    all[0] = "DeD.Key.Open"
    all[1] = "DeD.Key.Spank"
    all[2] = "DeD.Key.PoseRing"
    all[3] = "DeD.Key.Director"   ; S467
    all[4] = "DeD.Key.BakaWheel"  ; S487
    Int i = 0
    While i < 5
        If all[i] != asStore && StorageUtil.GetIntValue(None, all[i], -1) == aiCode
            Return True
        EndIf
        i += 1
    EndWhile
    Return False
EndFunction

Function _RegisterDeDKeys()
    UnregisterForAllKeys()
    Int kOpen = StorageUtil.GetIntValue(None, "DeD.Key.Open", -1)
    Int kSpank = StorageUtil.GetIntValue(None, "DeD.Key.Spank", -1)
    Int kDirector = StorageUtil.GetIntValue(None, "DeD.Key.Director", -1)   ; S467
    If kOpen > 0
        RegisterForKey(kOpen)
    EndIf
    If kSpank > 0
        RegisterForKey(kSpank)
    EndIf
    If kDirector > 0
        RegisterForKey(kDirector)
    EndIf
    ; S476 (the user): SexLab locks powers in a scene, so the DeD power cannot be cast there; the power button itself is
    ; watched instead (keyboard and gamepad), and only acts while the player is in a sex scene.
    Int kShout = Input.GetMappedKey("Shout")
    Int kShoutPad = Input.GetMappedKey("Shout", 2)
    If kShout > 0
        RegisterForKey(kShout)
    EndIf
    If kShoutPad > 0
        RegisterForKey(kShoutPad)
    EndIf
    Debug.Trace("[DeDService][PANEL] DeD keys registered: open=" + kOpen + " spank=" + kSpank + " director=" + kDirector + " power=" + kShout + "/" + kShoutPad + " -- S476")
EndFunction

Event OnKeyDown(Int keyCode)
    If Utility.IsInMenuMode() || UI.IsTextInputEnabled()
        Return
    EndIf
    Actor p = Game.GetPlayer()
    If keyCode == StorageUtil.GetIntValue(None, "DeD.Key.Open", -1)
        Debug.Trace("[DeDService][PANEL] Open DeD key pressed")
        If Main && Main.IsInSexAnimation(p)   ; S474: in a scene, tap = the DeD menu, hold = the spank ring (Baka)
            Debug.Trace("[DeDService][PANEL] Open DeD key in a scene -> Baka (tap menu / hold ring) -- S474")
            Main.MenuKeyInScene(keyCode)
            Return
        EndIf
        If !DeDService.OpenPanel(p)
            If Main
                Debug.Trace("[DeDService][PANEL] Open DeD key: no panel - Baka's power routing instead")
                Actor tgt = None
                If !Main.IsInSexAnimation(p)
                    tgt = DeDService.PanelTarget()   ; S457 L5: the framework's own crosshair / nearest pick
                EndIf
                Main.PowerPressed(p, tgt)
            EndIf
        EndIf
    ElseIf keyCode == StorageUtil.GetIntValue(None, "DeD.Key.Director", -1)   ; S467: the panel, straight on the Director
        If StorageUtil.GetIntValue(None, "DeD.fw.Director", 1) != 1
            Debug.Trace("[DeDService][PANEL] Director key pressed - Director Mode is off -- S467")
            Debug.Notification("Director Mode is off (DeD menu > Settings > Director).")
        Else
            Bool opened = DeDService.OpenPanelAtMode("framework", "", "director", DeDService.PanelTarget())
            Debug.Trace("[DeDService][PANEL] Director key pressed - open " + opened + " -- S467")
        EndIf
    ElseIf keyCode == StorageUtil.GetIntValue(None, "DeD.Key.Spank", -1)
        Debug.Trace("[SNBaka] Spank key pressed")
        If Main
            Main.SpankKeyDown(keyCode)   ; S418: tap = next partner, hold = the spank ring
        EndIf
    ElseIf keyCode == Input.GetMappedKey("Shout") || keyCode == Input.GetMappedKey("Shout", 2)
        ; S476: the power button in a sex scene works as the Open DeD key there (tap = the menu, hold = the spank ring)
        If Main && Main.IsInSexAnimation(p)
            Debug.Trace("[DeDService][PANEL] power button in a scene -> Baka (tap menu / hold ring) -- S476")
            Main.MenuKeyInScene(keyCode)
        EndIf
    EndIf
EndEvent

; ============================================================================
; VERSION — REV-76 CLEAN BASELINE (user ruling): this quest is a fresh
; replacement (QUST 04000D99), so the version restarts at 1. An existing save
; has no cached state for THIS quest's formID — everything OnConfigInit builds
; is fresh, so no v-bump is needed for the replacement itself. Future content
; changes to pages/options bump this number (the canonical path from here;
; the SkyUI version-field lesson documented at length in the old script's
; header applies unchanged).
; The old quest's v1..v7 lineage (REV-68 Acheron consolidation, REV-72
; SlaveTats section, REV-74 color/release/observation) is history — see
; PROJECT_STATE §75/§76. Migration markers are NOT re-run: zero migration
; was the audit's ruling (Task 1), and old markers stay as dogfood probes.
; ============================================================================
Int Function GetVersion()
    ; REV-79: FIRST canonical bump on the REV-76 clean baseline (v1 -> v2) —
    ; the MCM restructure is user-visible (Acheron + SlaveTats promote to
    ; top-level pages), which is exactly what this machinery exists for.
    ; REV-80: SECOND canonical bump (v2 -> v3) — the Plugins page DISSOLVES:
    ; each integration becomes its own top-level page (user ruling); the
    ; SlaveTats page's set-assignment section is retitled "Auto-Apply Sets"
    ; (configuration-vs-picker clarity, §7-approved copy).
    ; REV-85: THIRD canonical bump (v3 -> v4) — the "GS Poses" top-level page
    ; joins (gender policy home, posing-gender.md §2b; page-count 10 -> 11).
    ; REV-93: FOURTH canonical bump (v4 -> v5) — the Execute-gate option
    ; (REV-92, mis-built in the DEAD v7 script) is ported into THIS live
    ; script's General page (dogfood-failure fix; wrong-script defect).
    ; REV-106: FIFTH canonical bump (v5 -> v6) — S4a severance: the MCM becomes the
    ; framework's config surface; pages go presence-gated (motherboard resolution for
    ; the 8 Baka pages, GS esp probe for GS Poses). Page STRUCTURE is now combo-
    ; dependent, so every pre-severance save crosses this bump once and rebuilds.
    ; REV-107: SIXTH canonical bump (v6 -> v7) — S4b physical re-home: the quest
    ; record moves to DeD_Framework.esp (02000800) and the script/EDID rename to
    ; DeD_MCM. No page/OID change; the bump exists for the fresh-instance canary
    ; (every existing save spins the moved quest's fresh instance and crosses it).
    ; REV-109: SEVENTH canonical bump (v7 -> v8) — the productization MCM
    ; restructure: a new first "Settings" page; the five Baka pages renamed into
    ; the "Baka - " section prefix; page-count 11 -> 12 (Main+GS combo). Page
    ; STRUCTURE changed, so every existing save crosses this bump once and
    ; rebuilds (the four-saga rule; the v2 canary lesson applies - rebuild
    ; before the canary trace).
    ; REV-109b: EIGHTH canonical bump (v8 -> v9) - the Option A restructure
    ; fix: the five "Baka - " prefix pages + the Lap Sitting page fold into
    ; ONE "Baka Interactions" page hosting six in-page sections; page-count
    ; 12 -> 7 (Main+GS combo). Page STRUCTURE changed, so every existing
    ; save crosses this bump once and rebuilds (the four-saga rule; rebuild
    ; before the canary trace, the v2 lesson standing).
    ; REV-109c: NINTH canonical bump (v9 -> v10) - restructure pass 3: the
    ; section NAVIGATION model is removed; the six sections STACK in the one
    ; page body under section headers. Page COUNT is unchanged (7/6), but
    ; the page BODY structure changed, so every existing save crosses this
    ; bump once and rebuilds (the four-saga rule; v2 lesson standing).
    ; REV-134c: TENTH canonical bump (v10 -> v11) - the More Cum toggle joins
    ; the Cum Effects page (register 24, ruled; mis-built into the retired
    ; v7 script at REV-133c, §148 root cause) and every Cum-page option
    ; gains a plain-language description row. New option on an existing
    ; page + visible body change: every existing save crosses this bump
    ; once and rebuilds. No data migration (motherboard property only,
    ; default flipped to OFF by user ruling).
    ; REV-134d: ELEVENTH canonical bump (v11 -> v12) - THE MCM REDESIGN
    ; (user-ruled R2): "Cum Cues" renamed to "Cum Cues Module Toggle"; the
    ; "SexLab Climax Proxy Share" toggle RETIRED (replaced by the
    ; "Decal Source Selection" cycling menu option, presence-gated); the
    ; REV-134c static subtext rows REMOVED in favor of info-text tooltips.
    ; Visible body change on an existing page: every existing save crosses
    ; this bump once and rebuilds (the four-saga rule; v2 lesson standing).
    ; KEY MIGRATION (flagged, default-fresh per the user's OCum-default
    ; ruling): bSLProxyEnabled is NOT migrated to iDecalSource -- the
    ; dropdown starts at 0/OCum on every save.
    ; REV-145: TWELFTH canonical bump (v12 -> v13) - THE BAKA-DAEMON SESSION:
    ; the Ambient Modes section (Mephala Mode / Molag Bal Mode toggles) joins
    ; the Baka Interactions page; "NPCs May Target You" (the REV-144 central
    ; player-target policy, entry-30a DRAFT label) replaces "Player Can Be
    ; Target"; "Ambient Target Policy" (the three-level target-sex dropdown,
    ; ruling (c)) replaces "Target Sex"; the fold-in rows ("Player Can Be
    ; Spanked", "Allow Male Targets", "Victim Sex Allowed") are REMOVED (the
    ; motherboard properties stay declared). Visible body change on existing
    ; pages: every existing save crosses this bump once and rebuilds (the
    ; four-saga rule; v2 lesson standing).
    ; REV-153: FOURTEENTH canonical bump (v14 -> v15) - the Follow-up Prompt
    ; toggle joins the Fill Her Up page (the 134f Follow-up Prompt pattern
    ; applied to FHU; label + tooltip are register entry-33 DRAFTs at the
    ; user's pen). New option on an existing page + visible body change:
    ; every existing save crosses this bump once and rebuilds (the four-saga
    ; rule; v2 lesson standing). No data migration (motherboard property
    ; only, default OFF).
    ; REV-154: FIFTEENTH canonical bump (v15 -> v16) - the FHU ambient
    ; bystander surfaces join the Fill Her Up page (the "Ambient Narration"
    ; toggle + the Noticeable/Heavy band sliders; labels + tooltips are
    ; register entry-34 DRAFTs at the user's pen). New options on an existing
    ; page + visible body change: every existing save crosses this bump once
    ; and rebuilds (the four-saga rule; v2 lesson standing). No data
    ; migration (motherboard properties only; narration defaults OFF, bands
    ; default to the planner values 30/60).
    ; REV-159: SEVENTEENTH canonical bump (v16 -> v17) - THE POLISH SESSION
    ; (dogfood fixes + build-out): (3.2b) the FHU awareness toggle RETITLED
    ; "Module Toggle - Fill Her Up Awareness" with its three-row subtext
    ; retired to a SetInfoText tooltip (user-provided verbatim); (3.2c) the
    ; duplicate "Bedroom drama for SkyrimNet" tagline REMOVED from the Baka
    ; Interactions page; (5.1) the Mephala/Molag Bal Mode Narration toggles +
    ; (5.2) the Mephala/Molag Bal cadence sliders join the Baka Interactions
    ; page; (5.1/5.2/5.3) the GS Poses page gains the Sanguine/Sheogorath
    ; narration toggles + cadence sliders + the three USER-AUTHORED pose-
    ; narration toggles. Visible body change on existing pages: every existing
    ; save crosses this bump once and rebuilds (the four-saga rule; v2 lesson
    ; standing). No data migration (new keys all default to their historic
    ; behavior; narration toggles default OFF, pose-narration toggles default
    ; ON).
    ; REV-161: EIGHTEENTH canonical bump (v17 -> v18) - the ambient cadence
    ; sliders (one per module page, the 159 slider pattern; labels = register
    ; DRAFTs at the user's pen; defaults unchanged): Fill Her Up page gains
    ; the FHU Ambient Cue Interval slider (key SNBaka.FHUAmbientCadence,
    ; default 60s, read live at every pass -- no re-arm needed); Cum Effects
    ; page gains the Cum Ambient Cue Interval slider (key
    ; SNBaka.CumAmbientCadence, default 60s; the accept re-arms the DeDService
    ; ambient timer rule live); SlaveTats page gains the Tattoo Ambient Cue
    ; Interval slider (existing key SNBaka.ST.AmbientFloor, default 600s,
    ; already read live by AmbientExposurePass). Visible body change on three
    ; existing pages: every existing save crosses this bump once and rebuilds
    ; (the four-saga rule; v2 lesson standing). No data migration (all keys
    ; default to their historic behavior).
    ; REV-174: TWENTIETH canonical bump (v19 -> v20) -- the Madness +
    ; Banded Actions toggles RETIRED; Molag Bal Subject's DEFAULT flips
    ; to Bio Led (value 3, MolagBal-only this build). No data migration:
    ; stored keys read live; absent keys take the new defaults.
    ; REV-174a: TWENTY-FIRST canonical bump (v20 -> v21) -- the selection
    ; rework (A35 parity): uniform vocabularies both modules (subject
    ; Random/Companions Only/Arousal Based; target + Bio Led/Wide, minus
    ; "Companions & Player"); GS gains "Player can be targeted"; Settings
    ; gains Debug Notifications; the Target Link Weight slider RETIRED
    ;; (A36c). DATA MIGRATION runs (unlike v20): stored selection values
    ;; are remapped once (_SelVocabMigrate3) because their meanings
    ;; changed -- silent re-meaning is a doctrine violation.
    ; REV-174a A46 (closeout): TWENTY-SECOND canonical bump (v21 -> v22) --
    ; the "Wide" target option is RETIRED pre-ship (never user-facing;
    ; dropdown shrinks 7 -> 6, values renumber). _SelVocabMigrate4 remaps
    ; stored v21-space values (3 Wide -> 0 Random per A46; 4/5/6 -> 3/4/5).
    ; REV-178: TWENTY-THIRD canonical bump (v22 -> v23) -- the narrative-
    ; selection surface: per-mode Selection Method dropdown above the
    ; Subject/Target POOLS; Bio Led + Relationship Priority target options
    ; RETIRED (OR1 funeral) and Arousal Based subject option RETIRED (OR6 --
    ; arousal is a pack fact); cadence defaults 60s all modes (R9 -- default
    ; change only, stored values untouched). DATA MIGRATION runs:
    ; _SelVocabMigrate5 remaps stored pool values into the v23 space BEFORE
    ; the rebuild (silent re-meaning is a doctrine violation).
    ; REV-178b: TWENTY-FOURTH canonical bump (v23 -> v24) -- the menu
    ; restructure + selection-spread instruction + GS pose reaction lanes:
    ; GS page "Pose Narration" renamed "General Pose Reactions" (toggles
    ; relabeled "...Pose Reactions"); NEW "Reaction Lanes" pose section
    ; (arbitration master moved up + 4 new GSAnim.PoseLane_* toggles);
    ; "Reaction Lanes (GS)" renamed "Mode Reaction Lanes"; Baka page "Action
    ; Reaction Lanes" renamed "Reaction Lanes" + moved up (no "Action"
    ; prefix), mode section renamed "Mode Reaction Lanes". No data migration
    ; (new keys take A15-mirror defaults; renamed rows reuse their keys --
    ; one lineage, no orphans).
    ; [REV-179] v25 (render-seam + CASE compose-time toggle): canary marker -
    ; pages rebuilt FIRST (the v2 lesson, standing). No data migration (new
    ; keys GSAnim.CaseInCue / SNBaka.CaseInCue default; no rows renamed).
    ; [REV-184 D3] TWENTY-SIXTH canonical bump (v25 -> v26): "Baka
    ; Interactions" SPLITS into two pages -- page 1 keeps the head sections
    ; (General/Ambient Modes/Mode Selection/Reaction Lanes/Mode Reaction
    ; Lanes/Capture, ~60 rows), page 2 "Baka Escalation & Struggle" takes the
    ; tail (Timing/Resist/Spank/Scenes & FX/Humanoids/Lap Sitting, ~49 rows).
    ; The 64-column SkyUI ceiling orphaned the tail rows (S262 D3 census: 45
    ; rows invisible). KEYS UNCHANGED -- OIDs are position-free, handlers
    ; unchanged, nothing orphaned; only the Pages[] array grows. Also carries
    ; the D4 retirements (thought rows gone) + pspeech default flips.
    ; S353 (A5a): v27 - the Acheron Bridge is retired; the Acheron page shows only while Acheron is installed.
    ; S457: v28 - the Settings page is the Framework's and builds without Baka (the Open DeD and Pose ring keys
    ; were unreachable on a GS-without-Baka install).
    ; S457: v29 - module separation: the Cum / Fill Her Up pages follow their own plugins; their settings live in
    ; StorageUtil keys the module hosts read; the Framework rows and the self-test work without Baka.
    Return 29
EndFunction

Event OnVersionUpdate(Int aVersion)
    ; REV-76 clean baseline: no migration blocks. Future bumps append their
    ; markers here (versioned SNBaka.MCMDeD.vN per the canary rule).
    ; REV-79 v2 (restructure): canary marker + the module-facing MCM marker
    ; lineage (SNBaka.ST.MCMv7 -> MCMv8, REV-74's convention continued).
    StorageUtil.SetIntValue(Game.GetPlayer(), "SNBaka.MCMDeD.v2", 1)
    StorageUtil.SetIntValue(Game.GetPlayer(), "SNBaka.ST.MCMv8", 1)
    ; REV-80 v3 (Plugins dissolved): canary marker + MCM marker lineage
    ; continued (MCMv8 -> MCMv9). Pages rebuilt FIRST so the canary reports
    ; the NEW page count (the v2 canary traced before _BuildPages and printed
    ; the stale cached count on existing saves — flaw noted at dogfood).
    StorageUtil.SetIntValue(Game.GetPlayer(), "SNBaka.MCMDeD.v3", 1)
    StorageUtil.SetIntValue(Game.GetPlayer(), "SNBaka.ST.MCMv9", 1)
    ; REV-85 v4 (GS Poses page): canary marker — pages rebuilt FIRST so the
    ; canary reports the NEW page count (the v2 lesson, applied by convention).
    StorageUtil.SetIntValue(Game.GetPlayer(), "SNBaka.MCMDeD.v4", 1)
    ; REV-93 v5 (Execute-gate option ported from the dead v7 script into the
    ; live General page): canary marker — pages rebuilt FIRST (the v2 lesson).
    StorageUtil.SetIntValue(Game.GetPlayer(), "SNBaka.MCMDeD.v5", 1)
    ; REV-106 v6 (S4a severance): canary marker — pages rebuilt FIRST (the v2
    ; lesson; the rebuild now resolves the motherboard + probes GS so the canary
    ; reports the new combo-dependent page set).
    StorageUtil.SetIntValue(Game.GetPlayer(), "SNBaka.MCMDeD.v6", 1)
    ; REV-107 v7 (S4b physical re-home): canary marker — record now lives in
    ; DeD_Framework.esp; ModName/keys/markers unchanged (identity boundary).
    StorageUtil.SetIntValue(Game.GetPlayer(), "SNBaka.MCMDeD.v7", 1)
    ; REV-109 v8 (productization MCM restructure): canary marker — pages rebuilt
    ; FIRST so the canary reports the NEW page count (the v2 lesson, standing).
    StorageUtil.SetIntValue(Game.GetPlayer(), "SNBaka.MCMDeD.v8", 1)
    ; REV-109b v9 (Option A restructure fix): canary marker - the six Baka
    ; family pages fold into the single "Baka Interactions" section page;
    ; the Pages rebuild below reports the 7/6-page shape (v2 lesson, standing).
    StorageUtil.SetIntValue(Game.GetPlayer(), "SNBaka.MCMDeD.v9", 1)
    ; REV-109c v10 (restructure pass 3): canary marker - the navigation model
    ; is removed; the six Baka family sections stack under section headers in
    ; the one page body; the Pages rebuild below reports the unchanged
    ; 7/6-page shape (v2 lesson, standing).
    StorageUtil.SetIntValue(Game.GetPlayer(), "SNBaka.MCMDeD.v10", 1)
    ; REV-134c v11 (More Cum + Cum-page descriptions): canary marker - pages
    ; rebuilt FIRST (the v2 lesson, standing). Marker SNBaka.MCMDeD.v11; the
    ; retired v7 script's SNBaka.MCMv8 marker (REV-133c) is NOT re-run here:
    ; that marker belonged to the wrong-lineage receipt (§148) and is history.
    StorageUtil.SetIntValue(Game.GetPlayer(), "SNBaka.MCMDeD.v11", 1)
    ; REV-134d v12 (the MCM redesign): canary marker - pages rebuilt FIRST
    ; (the v2 lesson, standing). Marker SNBaka.MCMDeD.v12.
    StorageUtil.SetIntValue(Game.GetPlayer(), "SNBaka.MCMDeD.v12", 1)
    ; REV-145 v13 (baka-daemon session): canary marker - pages rebuilt FIRST
    ; (the v2 lesson, standing). Marker SNBaka.MCMDeD.v13.
    StorageUtil.SetIntValue(Game.GetPlayer(), "SNBaka.MCMDeD.v13", 1)
    ; REV-146a v14 (dogfood fix pass): canary marker - pages rebuilt FIRST
    ; (the v2 lesson, standing). Marker SNBaka.MCMDeD.v14. The Mephala/Molag
    ; Bal MCM toggles are REMOVED (user ruling: Prisma panel ONLY); the target-
    ; sex dropdown + NPCs May Target You stay (settings, not mode controls).
    StorageUtil.SetIntValue(Game.GetPlayer(), "SNBaka.MCMDeD.v14", 1)
    ; REV-153 v15 (FHU Follow-up Prompt): canary marker - pages rebuilt FIRST
    ; (the v2 lesson, standing). Marker SNBaka.MCMDeD.v15.
    StorageUtil.SetIntValue(Game.GetPlayer(), "SNBaka.MCMDeD.v15", 1)
    ; REV-154 v16 (FHU ambient bystander cues): canary marker - pages rebuilt
    ; FIRST (the v2 lesson, standing). Marker SNBaka.MCMDeD.v16.
    StorageUtil.SetIntValue(Game.GetPlayer(), "SNBaka.MCMDeD.v16", 1)
    ; REV-159 v17 (the polish session): canary marker - pages rebuilt FIRST
    ; (the v2 lesson, standing). Marker SNBaka.MCMDeD.v17. FHU awareness
    ; retitle + tooltip; Baka tagline removal; the Baka page mode-narration +
    ; cadence rows; the GS Poses page build-out (narration toggles, cadence
    ; sliders, the three user-authored pose-narration toggles).
    StorageUtil.SetIntValue(Game.GetPlayer(), "SNBaka.MCMDeD.v17", 1)
    ; REV-161 v18 (ambient cadence sliders): canary marker - pages rebuilt FIRST
    ; (the v2 lesson, standing). Marker SNBaka.MCMDeD.v18.
    StorageUtil.SetIntValue(Game.GetPlayer(), "SNBaka.MCMDeD.v18", 1)
    ; REV-167 v19 (entry 44, the Ambient Modes selection surfaces): canary
    ; marker - pages rebuilt FIRST (the v2 lesson, standing). Marker
    ; SNBaka.MCMDeD.v19.
    StorageUtil.SetIntValue(Game.GetPlayer(), "SNBaka.MCMDeD.v19", 1)
    ; REV-174a v21 (the selection rework, A35): canary marker - pages rebuilt
    ; FIRST (the v2 lesson, standing). Marker SNBaka.MCMDeD.v21. The vocab
    ; MIGRATION runs BEFORE the rebuild (stored meanings changed).
    StorageUtil.SetIntValue(Game.GetPlayer(), "SNBaka.MCMDeD.v21", 1)
    _SelVocabMigrate3()
    ; REV-174a A46 v22 (Wide retirement): canary marker - the MIGRATION runs
    ; BEFORE the rebuild (the v21 lesson, standing). Marker SNBaka.MCMDeD.v22.
    StorageUtil.SetIntValue(Game.GetPlayer(), "SNBaka.MCMDeD.v22", 1)
    _SelVocabMigrate4()
    ; REV-178 v23 (the narrative-selection surface): canary marker - the
    StorageUtil.SetIntValue(Game.GetPlayer(), "SNBaka.MCMDeD.v25", 1)
    ; [REV-184 D3/D4] v26 (0.4.1 hotfix tranche 2): canary marker - pages
    ; rebuilt FIRST (the v2 lesson, standing). The Baka page SPLIT (page 2
    ; "Baka Escalation & Struggle", keys unchanged) + the npc-thought lane
    ;; MCM rows RETIRED (orphaned SNBaka.Action.Lane_thought /
    ;; GSAnim.<Mode>Lane_thought keys harmless in old saves) + pspeech lane
    ;; defaults OFF (existing saves keep saved values; fresh installs OFF).
    ; Marker SNBaka.MCMDeD.v26.
    StorageUtil.SetIntValue(Game.GetPlayer(), "SNBaka.MCMDeD.v26", 1)
    _BuildPages()
    Debug.Trace("[SNBaka] MCM canary: v26 OnVersionUpdate (REV-184 0.4.1 hotfix: Baka page split - Escalation & Struggle page 2, thought rows retired, pspeech defaults OFF; pages: " + Pages.Length + ", Main=" + Main + ")")
    ; MIGRATION runs BEFORE the rebuild (the v21 lesson, standing). Marker
    ; SNBaka.MCMDeD.v23.
    StorageUtil.SetIntValue(Game.GetPlayer(), "SNBaka.MCMDeD.v23", 1)
    _SelVocabMigrate5()
    ; REV-178b v24 (menu restructure + pose lanes + spread instruction):
    ; canary marker - pages rebuilt FIRST (the v2 lesson, standing). No data
    ; migration (new keys default; renamed rows reuse keys). Marker
    ; SNBaka.MCMDeD.v24.
    StorageUtil.SetIntValue(Game.GetPlayer(), "SNBaka.MCMDeD.v24", 1)
    ; REV-179 v25 (render-seam fixes + the CASE compose-time toggles): canary
    ; marker - pages rebuilt FIRST (the v2 lesson, standing). No data migration
    ; (new keys GSAnim.CaseInCue / SNBaka.CaseInCue default ON; no rows
    ; renamed). Marker SNBaka.MCMDeD.v25.
    StorageUtil.SetIntValue(Game.GetPlayer(), "SNBaka.MCMDeD.v25", 1)
    _BuildPages()
    Debug.Trace("[SNBaka] MCM canary: v25 OnVersionUpdate (REV-179: render-seam yaml closer strip + GSAnim.CaseInCue / SNBaka.CaseInCue compose-time toggles, default ON; pages: " + Pages.Length + ", Main=" + Main + ")")
    ; S353 (DeD Downed A5a) v27: the Acheron Bridge is retired; pages rebuilt (the Acheron page only while
    ; Acheron is installed). No data migration. Marker SNBaka.MCMDeD.v27.
    StorageUtil.SetIntValue(Game.GetPlayer(), "SNBaka.MCMDeD.v27", 1)
    _BuildPages()
    Debug.Trace("[SNBaka] MCM canary: v27 OnVersionUpdate (S353 A5a: bridge retired; pages: " + Pages.Length + ") -- S353")
    ; S457 v28: the Settings page builds without Baka. No data migration. Marker SNBaka.MCMDeD.v28.
    StorageUtil.SetIntValue(Game.GetPlayer(), "SNBaka.MCMDeD.v28", 1)
    _BuildPages()
    Debug.Trace("[DeD_MCM] MCM v28 OnVersionUpdate: the Settings page is the Framework's (pages: " + Pages.Length + ", Main=" + Main + ") -- S457")
    ; S457 v29: module separation. The settings migration is Baka's (SkyrimNet_BakaIntegration._S457MigrateModuleSettings).
    StorageUtil.SetIntValue(Game.GetPlayer(), "SNBaka.MCMDeD.v29", 1)
    _BuildPages()
    Debug.Trace("[DeD_MCM] MCM v29 OnVersionUpdate: module pages follow their plugins (pages: " + Pages.Length + ") -- S457")
EndEvent

; ============================================================================
; REV-79 MCM RESTRUCTURE (user ruling, §80 Task 4 item 5): each plugin
; INTEGRATION gets its own top-level page — one integration, one page. The
; two integration-scale sections left "Plugins" ("Acheron", "SlaveTats"); the
; three toggle-scale detection sections stay grouped there (Lap Sitting /
; Cum Detection / FHU Inflation — promoting each would be three near-empty
; pages; judgment call recorded in the REV-79 gate report). Every integration
; page greys out with "(mod not installed)" at PAGE level when the underlying
; mod is absent (the existing per-section presence gates, extended).
;
; REV-80 POLISH RIDER (user rulings, §81): the Plugins page is DISSOLVED —
; "one integration, one page" is now total: Lap Sitting / Cum Effects /
; Fill Her Up each promote to their own top-level page (expandable later;
; the REV-79 near-empty-pages judgment is superseded by the user ruling).
; No residual Plugins page remains. Absent states stay page-level grey-outs
; "(mod not installed)". The SlaveTats page's set-assignment section is
; retitled "Auto-Apply Sets" (it configures which set fires automatically
; per event; the in-game picker always offers the full range — §7 copy).
; ============================================================================

Function _BuildPages()
    ; REV-80: 10 pages — the Plugins page is dissolved; every integration is
    ; a top-level left-pane page (one integration, one page, expandable later).
    ; REV-85: 11 pages — "GS Poses" joins as a top-level page (gender policy
    ; home, posing-gender.md §2b ruling: MCM-page home, page-count bump).
    ; REV-106 S4a: the page set is PRESENCE-GATED (the framework-MCM ruling):
    ;   - the 8 Baka module pages build ONLY when the motherboard resolves;
    ;   - GS Poses builds ONLY when the GS esp is present (Task 1.3 — the page
    ;     previously leaked: it rendered unconditionally with the GS esp absent,
    ;     a dead page writing unread keys);
    ;   - Acheron + SlaveTats are ALWAYS present (framework pages: they carry
    ;     no motherboard dependency — see the de-Mained consumer sites).
    ; Both-installed users see the IDENTICAL 11-page set as [REV-105], ORDER
    ; preserved (the Pages array is positional). Combo table recorded §112.
    _ResolveMain()
    ; S457 (module separation): each page on its own presence - Baka's two pages with Baka, Cum Effects / Fill Her Up
    ; with their module's own plugin (DeD_Cum.esp / DeD_FHU.esp; a load-order probe, so the list does not depend on
    ; when the module hosts register), GS Poses with the GS plugin. Order unchanged.
    String[] p = Utility.CreateStringArray(8)
    Int n = 0
    p[n] = "Settings"
    n += 1
    If Main
        p[n] = "Baka Interactions"
        p[n + 1] = "Baka Escalation & Struggle"
        n += 2
    EndIf
    If _PluginUp("DeD_Cum.esp")
        p[n] = "Cum Effects"
        n += 1
    EndIf
    If _PluginUp("DeD_FHU.esp")
        p[n] = "Fill Her Up"
        n += 1
    EndIf
    If Game.IsPluginInstalled("Acheron.esm")   ; S353 (A5a): the Acheron page only while Acheron is installed
        p[n] = "Acheron"
        n += 1
    EndIf
    p[n] = "SlaveTats"
    n += 1
    If _GSInstalled()
        p[n] = "GS Poses"
        n += 1
    EndIf
    Pages = Utility.CreateStringArray(n)
    Int k = 0
    While k < n
        Pages[k] = p[k]
        k += 1
    EndWhile
    Debug.Trace("[DeD_MCM] pages built: " + n + " (Baka " + (Main != None) + ", cum " + _PluginUp("DeD_Cum.esp") \
        + ", fhu " + _PluginUp("DeD_FHU.esp") + ", GS " + _GSInstalled() + ") -- S457")
EndFunction

String[] Function _WithoutPage(String[] akPages, String asPage)
    Int n = 0
    Int i = 0
    While i < akPages.Length
        If akPages[i] != asPage
            n += 1
        EndIf
        i += 1
    EndWhile
    String[] out = Utility.CreateStringArray(n)
    Int j = 0
    i = 0
    While i < akPages.Length
        If akPages[i] != asPage
            out[j] = akPages[i]
            j += 1
        EndIf
        i += 1
    EndWhile
    Return out
EndFunction

Event OnPageReset(String page)
    _achPacifyReleaseOID = -1   ; S354 (A5b): stale Acheron-page ids never match another page's options
    _achPrepareOID = -1
    ; REV-106 S4a (count amended REV-109b): the module pages (Baka
    ; Interactions incl. Lap Sitting, Cum Effects, Fill Her Up) carry a motherboard presence rider —
    ; when the motherboard is absent they are never in Pages[] (see _BuildPages);
    ; this belt-and-suspenders guard makes the render bodies unreachable even if a
    ; stale cached Pages array ever named one (defensive only — no behavior delta
    ; in any combo reachable today; activates with the S4b quest-record move).
    If page == "Settings"
        ; REV-109 MCM RESTRUCTURE (era roadmap item 7): the framework-level
        ; configurables page. Ships with WHAT EXISTS TODAY (the no-stubbing
        ; rule): master enable, the global action cooldown, the stuck-state
        ; reset, the debug log - all MOVED existing options (handler blocks
        ; unchanged; OIDs are position-free). The title header + tagline ride
        ; the FIRST page (the REV-76 rider, carried from General).
        ; GAP LIST (registered, era doc REV-109 section - polish pool, NOT
        ; built here): clean-uninstall; stop-all beyond the panic reset;
        ; framework-native (non-motherboard) settings.
        SetCursorFillMode(TOP_TO_BOTTOM)
        AddHeaderOption("Delectatio et Dominium")
        AddTextOption("Bedroom drama for SkyrimNet", "", OPTION_FLAG_DISABLED)
        AddTextOption("Version", DeDVersionText(), OPTION_FLAG_DISABLED)
        AddEmptyOption()
        AddHeaderOption("Keys")
        _dedOpenKeyOID  = AddKeyMapOption("Open DeD",           StorageUtil.GetIntValue(None, "DeD.Key.Open", -1),  OPTION_FLAG_WITH_UNMAP)
        _dedOpenUnbindOID = AddTextOption("", "Unbind", _UnbindFlag("DeD.Key.Open"))
        _dedSpankKeyOID = -1   ; S457: the Spank key is Baka's - offered with Baka only
        _dedSpankUnbindOID = -1
        If Main
            _dedSpankKeyOID = AddKeyMapOption("Spank (in a scene)", StorageUtil.GetIntValue(None, "DeD.Key.Spank", -1), OPTION_FLAG_WITH_UNMAP)
            _dedSpankUnbindOID = AddTextOption("", "Unbind", _UnbindFlag("DeD.Key.Spank"))
        EndIf
        ; S438: the Pose ring key - read by SNAnimGS_UI.dll itself (no Papyrus key handler), so only offered with GS Poses.
        _dedPoseRingKeyOID = -1
        _dedPoseRingUnbindOID = -1
        If Game.GetModByName("SkyrimNet_AnimationsGS.esp") != 255
            _dedPoseRingKeyOID = AddKeyMapOption("Pose ring", StorageUtil.GetIntValue(None, "DeD.Key.PoseRing", -1), OPTION_FLAG_WITH_UNMAP)
            _dedPoseRingUnbindOID = AddTextOption("", "Unbind", _UnbindFlag("DeD.Key.PoseRing"))
        EndIf
        ; S487: the Baka interaction wheel key - read by the Baka DLL itself (SNBaka_WheelConfig), so only offered with Baka.
        ; Text: DRAFT (register 165).
        _dedBakaWheelKeyOID = -1
        _dedBakaWheelUnbindOID = -1
        If Main
            _dedBakaWheelKeyOID = AddKeyMapOption("Interaction wheel", StorageUtil.GetIntValue(None, "DeD.Key.BakaWheel", -1), OPTION_FLAG_WITH_UNMAP)
            _dedBakaWheelUnbindOID = AddTextOption("", "Unbind", _UnbindFlag("DeD.Key.BakaWheel"))
        EndIf
        ; S467 (user: "Director mode should have an assignable hotkey in the main Settings tab"). Text: DRAFT.
        _dedDirectorKeyOID = AddKeyMapOption("Director", StorageUtil.GetIntValue(None, "DeD.Key.Director", -1), OPTION_FLAG_WITH_UNMAP)
        _dedDirectorUnbindOID = AddTextOption("", "Unbind", _UnbindFlag("DeD.Key.Director"))
        AddEmptyOption()
        ; S457 (module separation): the Framework block builds without Baka. Enable Mod and Debug Logging are the
        ; framework keys every module reads (DeD.fw.*); the cooldown and the panic reset are Baka's state.
        AddHeaderOption("Framework")
        _enabledOID        = AddToggleOption("Enable Mod",            _S457B("DeD.fw.enabled", 1))
        _cooldownOID       = -1
        If Main
            _cooldownOID   = AddSliderOption("AI Action Cooldown",    Main.fNPCGlobalCooldown, "{0}s")
        EndIf
        _debugLogOID       = AddToggleOption("Enable Debug Logging",   _S457B("DeD.fw.debuglog", 1))
        ; [REV-174a D4] Debug Notifications: the SHARED fire-receipt gate both
        ; modules read (GSAnim.DebugNotify, None-keyed, DEFAULT OFF -- additive;
        ; hotkey activation feedback stays ungated in the GS module itself).
        _gsDebugNotifyOID  = AddToggleOption("Debug Notifications",    StorageUtil.GetIntValue(None, "GSAnim.DebugNotify", 0) == 1)
        AddEmptyOption()
        AddHeaderOption("Maintenance")
        Debug.Trace("[DeD] Maintenance page: no test runs in this build (the release test kit is a separate test-only mod) -- S516")
        _panicOID = -1
        _clothesPanicOID = -1
        If Main
            ; Panic button: force-clears every hold Baka (or a stale Acheron pacify) could have left on
            ; any loaded actor -- for actors stuck non-aggressive/untargetable after something went wrong.
            ; Leaves genuinely downed/defeated actors alone (HelpUp / the get-up key is their way out).
            _panicOID = AddTextOption("EMERGENCY: reset stuck actor states", "RUN")
            _clothesPanicOID = AddTextOption("EMERGENCY: return my clothes", "RUN")   ; S498
        EndIf
    ElseIf page == "Baka Interactions" && Main
        ; REV-109c (user ruling, MCM restructure pass 3, 2026-10-1X): ONE page,
        ; the six family sections STACKED in the body - NO navigation, NO state
        ; machine (REV-109b's _biSection model is REMOVED per the ruling;
        ; supersession banner at the file header). Page header = the REV-76
        ; title + tagline rider (the Settings header pair); each section rides
        ; the REV-80 section-header pattern - spacer row + header row (the
        ; "Auto-Apply Sets" exemplar, SlaveTats page). Section bodies are the
        ; REV-109/109b bodies MOVED VERBATIM (+ de-indent only; Lap Sitting
        ; folds in per the user's list): census before == after, zero options
        ; lost, zero duplicated; handlers UNCHANGED - OIDs are position-free,
        ; so every option's load/save path is identical (1.4: layout + the
        ; fold + the version machinery ONLY; any settings semantics delta =
        ; STOP). Presence gating UNCHANGED: the page rides the motherboard
        ; gate (Pages[] build); the Lap Sitting toggle keeps its own grey-out.
        SetCursorFillMode(TOP_TO_BOTTOM)
        AddHeaderOption("Baka Interactions")
        ; REV-159 3.2(c) (user-ruled): the duplicate "Bedroom drama for SkyrimNet"
        ; tagline REMOVED here (it stays on the first page's Delectatio et
        ; Dominium header pair, its home of record); AddEmptyOption kept so the
        ; row layout is unchanged.
        AddEmptyOption()
        ; ---- General (the former "Baka - General" body, moved verbatim) ----
        AddHeaderOption("General")
        ; REV-145: the REV-144 fold-ins surface here. "NPCs May Target You" =
        ; the central player-target policy (SNBaka.PlayerTargetPolicy, player-
        ; keyed, default OFF) -- label/tooltip = pending-approvals entry 30a
        ; DRAFT, register-cited. "Ambient Target Policy" = the three-level
        ; target-sex dropdown (ruling (c)); the retired "Player Can Be Target" /
        ; "Target Sex" / "Allow Male Targets" / "Victim Sex Allowed" rows fold
        ; under these two (properties stay declared for save-member compatibility).
        _playerTargetOID   = AddMenuOption("NPCs May Target You", _PlayerTargetLevelName(_PlayerTargetLevel()))   ; S467 Ask level
        _ambientSexOID     = AddMenuOption("Who with whom", DeDService.PairName(Main._Pair()))   ; S544 (text DRAFT)
        _compPairsOID      = AddMenuOption("Companions on Companions", _compPairNames()[_compPairLevel()])   ; S522 (text DRAFT, register 188)
        _downActsOID       = AddMenuOption("Acts on the Downed", _downActsNames()[_downActsLevel()])   ; S528 (text DRAFT, register 190)
        _animatedTearsOID  = AddToggleOption("Animated Tears",        Main.bAnimatedTearsEnabled)
        _slHoldOID         = AddToggleOption("Hold SexLab Starts", StorageUtil.GetIntValue(None, "DeD.SLHold.On", 1) == 1)   ; S470 draft (register 149)
        AddEmptyOption()
        ; ---- Ambient Modes (REV-145) -> REV-146a: the two mode TOGGLES are
        ; REMOVED (user ruling: the Prisma footer buttons are the ONLY mode
        ; surface); the target-sex dropdown + player-target policy above STAY
        ; (settings, not mode controls). The mode FLAGS themselves live on
        ; StorageUtil and are untouched - existing saves keep their modes.
        ; REV-159 5.1/5.2 (user-ruled at the dogfood): the mode-NARRATION
        ; toggles + the mode cadence sliders join here (settings, not mode
        ; controls -- the mode on/off surface stays Prisma-only). Labels +
        ; tooltips are register entry 37 DRAFTs (134f naming pattern); the
        ; cadence keys are read live at every arm + tick (no re-arm needed).
        AddEmptyOption()
        AddHeaderOption("Ambient Modes")
        ; [REV-174 D3 LEG 4] the two Mode Narration toggles REMOVED with the
        ; motherboard properties (reaction lanes are the live surface).
        _mephCadOID   = AddSliderOption("Mephala Tick Interval",  StorageUtil.GetFloatValue(None, "SNBaka.MephalaCadence", 60.0), "{0}s")
        _molagCadOID  = AddSliderOption("Molag Bal Tick Interval", StorageUtil.GetFloatValue(None, "SNBaka.MolagBalCadence", 60.0), "{0}s")
        ; [REV-179 Leg 2] the CASE compose-time toggle (ruling of record (c),
        ; 178d dogfood): SNBaka.CaseInCue, None-keyed, DEFAULT ON, read fresh
        ; per fire by _DaemonComposeDesc. Label + tooltip = register DRAFT.
        _bakaCaseCueOID = AddToggleOption("Reasoning Line in Cues", StorageUtil.GetIntValue(None, "SNBaka.CaseInCue", 1) == 1)
        ; REV-167 t3 (entry 44, §3.4/§15.8): the per-mode Selection block --
        ; both new toggles (DEFAULT OFF) + both Baka modes' subject/target
        ; dropdowns + the Target Link Weight slider. Labels/tooltips are
        ; register entry 44 DRAFTs. Defaults: Random/Random = shipped
        ; behavior on upgrade (§15.9); weight 70.
        ; [REV-174a A34b/D2] the REV-174a selection rework: subject menus are the
        ; uniform 3-option list (Random / Companions Only / Arousal Based --
        ; Bio Led MOVED to Target Selection; RP + the two-tier weighted draws +
        ; the Target Link Weight slider RETIRED per A36a/A36c); target menus are
        ; the uniform 7-option list. Molag Bal Subject default 3 (Bio Led,
        ; REV-174) flips to 0 (Random) -- Bio Led is target-side now.
        AddEmptyOption()
        AddHeaderOption("Mode Selection")
        ; [REV-174 A3] Madness + Banded toggles RETIRED from this page.
        ; [REV-178 L3] the narrative-selection surface: Selection Method ABOVE
        ; the Subject/Target POOLS (v23 vocab space, _SelVocabMigrate5 remaps
        ; stored values; keys reused -- one lineage, no orphans). Defaults per
        ; R1: Method = Narrative (1) for Mephala/Molag Bal; pools Everyone.
        _mephMethodOID   = AddMenuOption("Mephala Selection Method", _selMethodName(StorageUtil.GetIntValue(None, "SNBaka.MephalaSelectionMethod", 1)))
        _mephSubOID      = AddMenuOption("Mephala Subject Pool", _selSubjectName(StorageUtil.GetIntValue(None, "SNBaka.MephalaSubject", 0)))
        _mephTgtOID      = AddMenuOption("Mephala Target Pool", _selTargetName(StorageUtil.GetIntValue(None, "SNBaka.MephalaTarget", 0)))
        _molagMethodOID  = AddMenuOption("Molag Bal Selection Method", _selMethodName(StorageUtil.GetIntValue(None, "SNBaka.MolagBalSelectionMethod", 1)))
        _molagSubOID     = AddMenuOption("Molag Bal Subject Pool", _selSubjectName(StorageUtil.GetIntValue(None, "SNBaka.MolagBalSubject", 0)))
        _molagTgtOID     = AddMenuOption("Molag Bal Target Pool", _selTargetName(StorageUtil.GetIntValue(None, "SNBaka.MolagBalTarget", 0)))
        ; [REV-174a A36c] the Target Link Weight slider row REMOVED (RP is
        ; prompt-side now; no mechanical two-tier draws remain to weight).
        ; [REV-174 D3 A15] REACTION LANES (Baka modes): master + 8 lanes, ALL
        ; ON by default (motherboard properties, read FRESH per fire).
        AddEmptyOption()
        ; [REV-178b Leg 2.2] BAKA PAGE MIRROR of the GS structure: the neutral
        ;   action-lane section MOVES UP (renamed "Reaction Lanes", no "Action"
        ;   prefix; funeral for the "Action Reaction Lanes" header) and the
        ;   mode-lane section follows it renamed "Mode Reaction Lanes" (funeral
        ;   for the plain "Reaction Lanes" header as the MODE section's name).
        ;   Same visual order as GS: general/action-class lanes above mode
        ;   lanes. Labels register DRAFT at the user's pen.
        AddHeaderOption("Reaction Lanes")
        _reactArbOID          = AddToggleOption("LLM Reaction Arbitration", Main.bReactArbitration)
        ; [REV-174f Leg 4.4] ACTION LANES (neutral fanned set; fires on
        ; LLM/player-initiated interactions ONLY -- daemon/mode fires keep the
        ; mode-branded lanes below; defaults mirror A15).
        _bakaActLaneNarrOID     = AddToggleOption("Narration Lane", StorageUtil.GetIntValue(None, "SNBaka.Action.Lane_narr", 1) == 1)
        ; [REV-184 D4] the Thought Lane row is RETIRED (npc-thought "gone, not off").
        _bakaActLanePSpeechOID  = AddToggleOption("Speech Reaction Lane", StorageUtil.GetIntValue(None, "SNBaka.Action.Lane_pspeech", 0) == 1)
        _bakaActLanePThoughtOID = AddToggleOption("Private Thought Lane", StorageUtil.GetIntValue(None, "SNBaka.Action.Lane_pthought", 1) == 1)
        _bakaActLaneIntOID      = AddToggleOption("Reaction Lanes Interrupt", StorageUtil.GetIntValue(None, "SNBaka.Action.LaneInterrupt", 0) == 1)   ; S331
        AddEmptyOption()
        AddHeaderOption("Mode Reaction Lanes")
        _mephLaneNarrOID      = AddToggleOption("Mephala Narration Lane", Main.bMephalaLaneNarr)
        ; [REV-184 D4] Mephala Thought row RETIRED (npc-thought lane "gone").
        _mephLanePSpeechOID   = AddToggleOption("Mephala Speech Reaction Lane", Main.bMephalaLanePSpeech)
        _mephLanePThoughtOID  = AddToggleOption("Mephala Private Thought Lane", Main.bMephalaLanePThought)
        _molagLaneNarrOID     = AddToggleOption("Molag Bal Narration Lane", Main.bMolagBalLaneNarr)
        ; [REV-184 D4] Molag Bal Thought row RETIRED (npc-thought lane "gone").
        _molagLanePSpeechOID  = AddToggleOption("Molag Bal Speech Reaction Lane", Main.bMolagBalLanePSpeech)
        _molagLanePThoughtOID = AddToggleOption("Molag Bal Private Thought Lane", Main.bMolagBalLanePThought)
        ; [REV-178b Leg 2.2] the bottom-stuck "Action Reaction Lanes" section
        ;   RETIRED (moved up + renamed above; funeral for the header + the four
        ;   "Action"-prefixed toggle labels).
        AddEmptyOption()
        AddHeaderOption("Capture")
        ; OFF removes the Sell-to-Slavery action entirely (not offered to the LLM). Detection first:
        ; with Simple Slavery Plus Plus absent the toggle renders greyed-out and inert instead of
        ; pretending the feature exists -- same plugin-presence pattern Ostim_interactions uses for
        ; Stage Flow (detect the actual .esp, gate the UI on it).
        If Main.IsSimpleSlaveryInstalled() || Main.IsSlaveAuctionInstalled()   ; S456: either auction
            _sellSlaveryOID = AddToggleOption("Allow Sell to Slavery",  Main.bSellToSlavery)
        Else
            _sellSlaveryOID = AddToggleOption("Allow Sell to Slavery (not installed)", False, OPTION_FLAG_DISABLED)
        EndIf
        _sellDestOID = -1
        If Main.IsSimpleSlaveryInstalled() && Main.IsSlaveAuctionInstalled()   ; S456 (R-SA1): only with both
            _sellDestOID = AddMenuOption("Where they sell you", _SellDestNames()[_pClamp(StorageUtil.GetIntValue(None, "SNBaka.SellDest", 0), 2, 0)])
        EndIf
        ; Same presence-gated pattern for the FOLLOWER slavery action (Follower Slavery Mod). Its
        ; readiness flag only flips after the player clicks Install in FSM's own MCM.
        If Main.IsFollowerSlaveryInstalled() || Main.IsSlaveAuctionReadyForOne()   ; S456: or the Slave Auction
            _followerSlaveryOID = AddToggleOption("Allow Follower Enslavement", Main.bFollowerSlavery)
        Else
            _followerSlaveryOID = AddToggleOption("Follower Enslavement (not installed)", False, OPTION_FLAG_DISABLED)
        EndIf
        _enslaveDestOID = -1
        If Main.IsFollowerSlaveryInstalled() && Main.IsSlaveAuctionReadyForOne()   ; S456: only with both
            _enslaveDestOID = AddMenuOption("Where companions go", _EnslaveDestNames()[_pClamp(StorageUtil.GetIntValue(None, "SNBaka.EnslaveDest", 0), 2, 0)])
        EndIf
        _fsmKnowOID = -1
        _fsmBioOID = -1
        If Main.IsFollowerSlaveryInstalled()   ; S456 B5
            _fsmKnowOID = AddToggleOption("FSM slaves know", StorageUtil.GetIntValue(None, "SNBaka.FSMKnow", 1) == 1)
            _fsmBioOID = AddToggleOption("Update their bios", StorageUtil.GetIntValue(None, "SNBaka.FSMBio", 1) == 1)
        EndIf
        _slaveryDistOID = AddSliderOption("Player Distance to Allow It", Main.fSlaveryPlayerDistance, "{0}")
        _tiedHoursOID   = AddSliderOption("Tied Prisoner Duration",      Main.fTiedHours, "{0} h")
        ; REV-109: the Maintenance section (panic reset) moved to Settings
        ; (framework-level, per the restructure); the Execute-gate stays here -
        ; it is capture behavior, not framework state.
        _execGateOID = AddMenuOption("Execution Action Use", _execGateName(_ExecGateLevel()))
        ; [REV-184 D3] the TAIL sections (Timing / Resist / Spank / Scenes & FX /
        ; Humanoids / Lap Sitting) MOVED to the new page 2 "Baka Escalation &
        ; Struggle" -- the 64-column SkyUI ceiling orphaned them here (S262
        ; census: 45 invisible rows). Keys/OIDs/handlers unchanged (position-free).
    ElseIf page == "Baka Escalation & Struggle" && Main
        ; [REV-184 D3] page 2 of the Baka split: the escalation/struggle tail.
        ; Same body as before the split (moved verbatim); every key unchanged.
        SetCursorFillMode(TOP_TO_BOTTOM)
        AddHeaderOption("Baka Escalation & Struggle")
        AddEmptyOption()
        ; ---- Timing (the former "Baka - Timing" body, moved verbatim) ----
        AddHeaderOption("Timing")
        AddEmptyOption()
        AddHeaderOption("Animation Durations")
        _hugDurOID    = AddSliderOption("Hug Loop Duration",         Main.fHugLoopDuration,    "{0}s")
        _molestDurOID = AddSliderOption("Molest Loop Duration",      Main.fMolestLoopDuration, "{0}s")
        _kissDurOID   = AddSliderOption("Kiss Duration (per stage)", Main.fKissLoopDuration,   "{0}s")
        _touchDurOID  = AddSliderOption("Touch Duration",            Main.fTouchLoopDuration,  "{0}s")
        _stageDurOID  = AddSliderOption("Sequence Stage Duration",   Main.fSequenceStageTimer, "{0}s")
        ; ---- Resist (the former "Baka - Resist" body, moved verbatim) ----
        AddHeaderOption("Resist")
        AddEmptyOption()
        AddHeaderOption("Struggle QTE")
        _resistEnabledOID        = AddToggleOption("Enable Resist Minigame",    Main.bResistEnabled)
        _resistDifficultyOID     = AddSliderOption("Escape Difficulty",          Main.fResistDifficulty,    "{0}%")
        _qteKeysOID = AddTextOption("QTE Keys", "Flash Games - Struggling QTE", OPTION_FLAG_DISABLED)
        _struggleModeOID = AddMenuOption("Struggle Game", _struggleModeName(_StruggleModeIndex()))   ; S453
        _struggleLevelOID = AddSliderOption("Level Scaling", StorageUtil.GetFloatValue(None, "SNBaka.StruggleLevelScale", 100.0), "{0}%")
        AddEmptyOption()
        AddHeaderOption("NPC-vs-NPC Struggle (no QTE, auto-rolled)")
        _npcEscapeChanceOID = AddSliderOption("Victim Escape Chance", Main.fNPCEscapeChance, "{0}%")
        _npcStageTimeOID    = AddSliderOption("Stage Duration",       Main.fNPCStageTime,    "{0}s")
        _escapeGraceOID     = AddSliderOption("Post-Escape Grace",    Main.fEscapeGraceDuration, "{0}s")
        AddEmptyOption()
        AddHeaderOption("Defeat window (fallback only)")
        _escalationWindowOID     = AddSliderOption("Escalation Window",  Main.fEscalationWindow,    "{0}s")
        _escalationDifficultyOID = AddSliderOption("Escalation QTE",     Main.fEscalationDifficulty, "{0}%")
        ; ---- Spank (the former "Baka - Spank" body, moved verbatim) ----
        AddHeaderOption("Spank")
        AddEmptyOption()
        AddHeaderOption("Behaviour")
        ; REV-145 fold-in: "Player Can Be Spanked" (retired at REV-144 -- the
        ; central player-target policy owns it, surfaced as "NPCs May Target
        ; You" in General) and "Allow Male Targets" (folds under the Ambient
        ; Target Policy dropdown, SS-C) are REMOVED as MCM rows; the motherboard
        ; properties stay declared for save-member/VMAD compatibility.
        _spankFurnitureOID = AddToggleOption("Furniture Reactions",    Main.bSpankFurnitureTriggers)
        AddEmptyOption()
        AddHeaderOption("Tattoo Marks")
        _spankTatIntensityOID = AddSliderOption("Spanks Per Stage", Main.SpankTatIntensity as Float, "{0}")
        _spankHealFactorOID   = AddSliderOption("Hours Per Stage",  Main.SpankHealFactor as Float,   "{0} hr")
        ; ---- Scenes & FX (the former "Baka - Scenes & FX" body, moved verbatim) ----
        AddHeaderOption("Scenes & FX")
        AddEmptyOption()
        AddHeaderOption("Sex Framework")
        _sexBackendOID    = AddMenuOption("Scene Framework", _backendName(Main.iSexBackend))
        _sceneHandoffOID  = AddToggleOption("Hand Off Scene Setup", StorageUtil.GetIntValue(None, "SNBaka.SceneHandoff", 1) == 1)   ; S333
        AddEmptyOption()
        AddHeaderOption("Expressions")
        _expressionsOID   = AddToggleOption("Facial Expressions",  Main.bExpressionsEnabled)
        _exprIntensityOID = AddSliderOption("Expression Intensity", Main.fExpressionIntensity, "{2}")
        AddHeaderOption("Creatures (opt-in)")
        _creatureEscOID       = AddToggleOption("Enable Creature Escalation", Main.bCreatureEscalation)
        _creatureVictimSexOID = AddMenuOption("Creatures may go for", _whoNames()[_gInt("SNBaka.CreatureVictims", 2, 0)])   ; S544 (text DRAFT)
        _creatureOnPCOID      = AddToggleOption("Can Target the Player",      Main.bCreatureOnPlayer)
        _creatureCombatOID    = AddToggleOption("Allow Mid-Combat",           Main.bCreatureCombatAllowed)
        _creatureFollowerHitOID = AddToggleOption("Escalate on Hit Mid-Combat (followers + player)", Main.bCreatureEscalateFollowersOnHit)
        _creatureSceneOID     = AddToggleOption("Escalate to Sex After Win", Main.bCreatureSceneAllowed)
        _llmGateOID           = AddToggleOption("LLM Decides Escalations",   Main.bLLMGateEscalation)
        _tattooAskOID         = AddToggleOption("LLM Chooses Tattoo Designs", _S457B("DeD.ST.SelectAsk", 1))    ; REV-178e rider 4 / S250
        _notifyOID            = AddToggleOption("Show Corner Notifications", Main.bShowNotifications)
        ; REV-109: "Enable Debug Logging" moved to the Settings page (framework-level).
        ; REV-145 fold-in: "Victim Sex Allowed" (iCreatureVictimSex) folds under the
        ; Ambient Target Policy dropdown (SS-C: same level mapping) -- row REMOVED;
        ; the property stays declared for save-member compatibility.
        _creatureBackendOID   = AddMenuOption("Creature Framework",  _backendName(Main.iCreatureBackend))
        _creatureSuccessOID   = AddSliderOption("NPC Success Chance", Main.iCreatureSuccessPct as Float, "{0}%")
        _creatureHitChanceOID = AddSliderOption("Chance to Struggle on Hit", Main.iCreatureHitEngageChance as Float, "{0}%")
        _creatureStruggleDurOID = AddSliderOption("Struggle Duration", Main.fCreatureStruggleDuration, "{1}s")
        _creatureGraceOID     = AddSliderOption("Post-Defeat Grace",   Main.fPostDefeatGraceDuration, "{0}s")
        _creatureGroupSizeOID = AddSliderOption("Max Group Size",      Main.iCreatureGroupMaxSize as Float, "{0}")
        AddHeaderOption("Humanoids (mid-combat)")
        _humanOnHitOID       = AddToggleOption("Escalate on Hit Mid-Combat (followers + player)", Main.bHumanEscalateOnHit)
        _humanHitChanceOID   = AddSliderOption("Chance to Struggle on Hit", Main.iHumanHitEngageChance as Float, "{0}%")
        ; ---- Lap Sitting (the former top-level page, folded in per the user's list) ----
        AddHeaderOption("Lap Sitting")
        AddEmptyOption()
        AddHeaderOption("Immersive Lap Sitting")
        If Main.IsLapSitInstalled()
            _lapSitOID = AddToggleOption("Enable Lap Sitting Actions", Main.bLapSitEnabled)
        Else
            _lapSitOID = AddToggleOption("Lap Sitting Actions (not installed)", False, OPTION_FLAG_DISABLED)
        EndIf
    ElseIf page == "Cum Effects"   ; S457: the Cum module's page (its plugin gates it in _BuildPages)
        ; REV-80: promoted from the dissolved Plugins page (one integration,
        ; one page). REV-63 detection toggles, presence-gated as before.
        ; REV-134c: More Cum (register 24) finally built HERE (the live MCM)
        ; instead of the retired v7 script (§148 wrong-script root cause);
        ; default OFF (user ruling). Also REV-134c: every option gains a
        ; plain-language description (user ruling: the names were too vague).
        ; SkyUI has no tooltips, so each description is a disabled
        ; AddTextOption static row directly under its toggle.
        SetCursorFillMode(TOP_TO_BOTTOM)
        AddHeaderOption("Cum Detection (OCum / SexLab)")
        If _CumOn()
            ; REV-134d (R2, user-ruled 2026-10-21, names verbatim): the Cum-page
            ; redesign -- "Cum Cues Module Toggle" (renamed from "Cum Cues (OCum +
            ; SexLab climax proxy)"); the "SexLab Climax Proxy Share" toggle is
            ; RETIRED and replaced by the "Decal Source Selection" dropdown (a
            ; cycling menu option over the supported decal sources,
            ; presence-gated: absent sources are not offered); "More Cum" keeps
            ; its name. Descriptions are TOOLTIPS (SetInfoText on highlight, the
            ; REV-134c "SkyUI has no tooltips" finding superseded -- the info-text
            ; surface the script already uses everywhere else), NOT subtext rows:
            ; the REV-134c static AddTextOption description rows are REMOVED per
            ; the user's ruling ("remove subtext description once tooltip
            ; replacement is made").
            _cumDetectOID = AddToggleOption("Cum Cues Module Toggle", _S457B("DeD.Cum.Detection", 1))
            If _S457B("DeD.Cum.Detection", 1)
                _decalOID = AddMenuOption("Decal Source Selection", _decalSourceLabel())
                _cumExtraOID = AddMenuOption("Extra Decal Source", _cumExtraLabel())
            Else
                _decalOID = AddMenuOption("Decal Source Selection", _decalSourceLabel(), OPTION_FLAG_DISABLED)
                _cumExtraOID = AddMenuOption("Extra Decal Source", _cumExtraLabel(), OPTION_FLAG_DISABLED)
            EndIf
            If _S457B("DeD.Cum.Detection", 1)
                _moreCumOID = AddToggleOption("More Cum", _S457B("DeD.Cum.MoreCum", 0))
                ; REV-134f: Follow-up Prompt -- same gating posture as More Cum
                ; (user-ruled name verbatim; tooltip text is the user's verbatim
                ; ruling, delivered as SetInfoText on highlight per REV-134d R2).
                _cumFollowUpOID = AddToggleOption("Follow-up Prompt", _S457B("DeD.Cum.FollowUp", 0))
                ; REV-161 4.4: the ambient cadence slider (label = register DRAFT;
                ; key SNBaka.CumAmbientCadence, default 60s = the historic cadence).
                _cumAmbCadOID = AddSliderOption("Ambient Cue Interval", StorageUtil.GetFloatValue(None, "SNBaka.CumAmbientCadence", 240.0), "{0}s")
                _cumLifeOID = AddSliderOption("Cum Lasts", StorageUtil.GetFloatValue(None, "SNBaka.CumLifetimeMin", 10.0), "{0} min")
                _cumHoldOID = AddToggleOption("Cum Lasts Overrides Decal Timers", StorageUtil.GetIntValue(None, "SNBaka.CumHoldDecals", 1) == 1)
                _cumDrawOID = AddToggleOption("Draw Decals OCum Skips", StorageUtil.GetIntValue(None, "SNBaka.CumDrawMissing", 1) == 1)
            Else
                _moreCumOID = AddToggleOption("More Cum", _S457B("DeD.Cum.MoreCum", 0), OPTION_FLAG_DISABLED)
                _cumFollowUpOID = AddToggleOption("Follow-up Prompt", _S457B("DeD.Cum.FollowUp", 0), OPTION_FLAG_DISABLED)
                _cumAmbCadOID = AddSliderOption("Ambient Cue Interval", StorageUtil.GetFloatValue(None, "SNBaka.CumAmbientCadence", 240.0), "{0}s", OPTION_FLAG_DISABLED)
                _cumLifeOID = AddSliderOption("Cum Lasts", StorageUtil.GetFloatValue(None, "SNBaka.CumLifetimeMin", 10.0), "{0} min", OPTION_FLAG_DISABLED)
                _cumHoldOID = AddToggleOption("Cum Lasts Overrides Decal Timers", StorageUtil.GetIntValue(None, "SNBaka.CumHoldDecals", 1) == 1, OPTION_FLAG_DISABLED)
                _cumDrawOID = AddToggleOption("Draw Decals OCum Skips", StorageUtil.GetIntValue(None, "SNBaka.CumDrawMissing", 1) == 1, OPTION_FLAG_DISABLED)
            EndIf
        Else
            _cumDetectOID = AddToggleOption("Cum Cues (OCum not installed)", False, OPTION_FLAG_DISABLED)
            _decalOID     = -1
            _cumExtraOID  = -1
            _moreCumOID   = -1
            _cumFollowUpOID = -1
            _cumAmbCadOID   = -1
            _cumLifeOID     = -1
            _cumHoldOID     = -1
            _cumDrawOID     = -1
        EndIf
    ElseIf page == "Fill Her Up"   ; S457: the FHU module's page (its plugin gates it in _BuildPages)
        ; REV-80: promoted from the dissolved Plugins page (one integration,
        ; one page). Presence-greyed at page level when the mod is absent.
        ; REV-134c: description row added (user ruling: vague names).
        SetCursorFillMode(TOP_TO_BOTTOM)
        AddHeaderOption("FHU Inflation Awareness")
        If _FHUOn()
            ; REV-159 3.2(b) (USER-PROVIDED verbatim): title "Inflation Level
            ; Cues (Fill Her Up)" -> "Module Toggle - Fill Her Up Awareness";
            ; the three-row subtext RETIRED in favor of the tooltip delivered
            ; as SetInfoText on highlight (the SetInfoText pattern, the
            ; REV-134d R2 precedent): "Enable/disable cues and reactions for
            ; Fill Her Up Baka" (user-quoted).
            _fhuAwareOID = AddToggleOption("Module Toggle - Fill Her Up Awareness", _S457B("DeD.FHU.Enabled", 1))
            ; REV-153: Follow-up Prompt -- same gating posture as the Cum
            ; Effects page's 134f toggle (greyed when the cue module is off;
            ; label DRAFT per the exchange shape, tooltip on highlight).
            If _S457B("DeD.FHU.Enabled", 1)
                _fhuNarrOID = AddToggleOption("Follow-up Prompt", _S457B("DeD.FHU.InflateNarration", 0))
            Else
                _fhuNarrOID = AddToggleOption("Follow-up Prompt", _S457B("DeD.FHU.InflateNarration", 0), OPTION_FLAG_DISABLED)
            EndIf
            ; REV-154: the ambient bystander surfaces -- same gating posture as
            ; the Follow-up Prompt toggle (greyed when the cue module is off;
            ; labels/tooltips = register entry-34 DRAFTs, the user's pen).
            Int iAmbFlags = OPTION_FLAG_DISABLED * ((!_S457B("DeD.FHU.Enabled", 1)) as Int)
            _fhuAmbNarrOID = AddToggleOption("Ambient Narration", _S457B("DeD.FHU.AmbientNarration", 1), iAmbFlags)
            _fhuNoticeOID = AddSliderOption("Noticeable Band", _S457I("DeD.FHU.NoticeBand", 30) as Float, "{0}%", iAmbFlags)
            _fhuHeavyOID = AddSliderOption("Heavy Band", _S457I("DeD.FHU.HeavyBand", 60) as Float, "{0}%", iAmbFlags)
            ; REV-161 4.4: the ambient cadence slider (label = register DRAFT;
            ; key SNBaka.FHUAmbientCadence, default 60s = the REV-154 historic
            ; cadence, read live at every pass -- no re-arm needed).
            _fhuAmbCadOID = AddSliderOption("Ambient Cue Interval", StorageUtil.GetFloatValue(None, "SNBaka.FHUAmbientCadence", 300.0), "{0}s", iAmbFlags)
        Else
            _fhuAwareOID = AddToggleOption("Module Toggle - Fill Her Up Awareness (not installed)", False, OPTION_FLAG_DISABLED)
            _fhuNarrOID = -1
            _fhuAmbNarrOID = -1
            _fhuNoticeOID = -1
            _fhuHeavyOID = -1
            _fhuAmbCadOID = -1
        EndIf

    ElseIf page == "Acheron"
        ; S353 (DeD Downed A5a): the Acheron Bridge is retired. This page shows only while Acheron is installed
        ; (spec D-A58: keep Acheron switched off, or prepare to remove it). Texts: placeholders (register 83).
        SetCursorFillMode(TOP_TO_BOTTOM)
        AddHeaderOption("Acheron")
        If Acheron.IsProcessingDisabled()
            AddTextOption("Acheron is switched off", "DeD Defeat in charge", OPTION_FLAG_DISABLED)
        Else
            AddTextOption("Acheron is switched on", "DeD Defeat waits", OPTION_FLAG_DISABLED)
        EndIf
        _achPacifyReleaseOID = AddTextOption("Release Stuck Pacified (all)", "Release")
        _achPrepareOID = AddTextOption("Prepare to Remove Acheron", "Run")   ; S342 placeholder (register 75)
    ElseIf page == "SlaveTats"
        ; REV-79 restructure: the SlaveTats degradation-set section promoted from the
        ; Plugins page to its own page (one integration, one page — the page the picker
        ; walkthrough is re-baselined against). Absent state page-level like Acheron's.
        ; REV-80 §7 copy fix: the set-assignment block is titled WHAT IT IS — "Auto-Apply
        ; Sets" configures which set each EVENT fires automatically (spank / defeat /
        ; escalation); the actual set choice happens in the in-game Tattoo Menu picker,
        ; which always offers the full range regardless of what is configured here.
        ; Presence-greyed at page level when SlaveTats is absent.
        SetCursorFillMode(TOP_TO_BOTTOM)
        AddHeaderOption("SlaveTats Degradation Sets")
        Actor _stP = Game.GetPlayer()
        If !_stP
            _stP = Game.GetPlayer()
        EndIf
        If _PluginUp("SlaveTats.esp") && DeDService.ModuleActive("slavetats")   ; S457 L5: the registry, not the module's script
            _stEnabledOID = AddToggleOption("Module Enabled",               StorageUtil.GetIntValue(_stP,  "SNBaka.ST.Enabled",           1) == 1)
            ; Tattoo T1 / leg 5: the auto-apply slot sets (D-T1, D-T2), the set picker and the manual
            ; Refresh are retired - packs rescan on every game load and per-pack choices live in the
            ; combined DeD menu's Settings.
            _stPairOID    = AddMenuOption("Who with whom", DeDService.PairName(SNBaka_SlaveTatsModule.PairSetting()))   ; S544 (text DRAFT)
            If SNBaka_SlaveTatsModule.PlayerTargetRow() >= 0
                _stPlayerTargetOID = AddMenuOption("NPCs May Target You", _PlayerTargetLevelName(_PlayerTargetLevel()))
            Else
                _stPlayerTargetOID = -1
            EndIf
            _stIntroOID   = -1
            _stSpankOID   = -1
            _stDefeatOID  = -1
            _stEscalOID   = -1
            _stRefreshOID = -1
            _stPickOID    = -1
            AddEmptyOption()
            AddHeaderOption("Packs & Marks")
            _stStatusOID  = AddTextOption("Sections Available",             StorageUtil.GetIntValue(_stP, "SNBaka.ST.SectionCount", 0) + " sections")
            ; REV-74 Task 4: module-wide default color (picker per-set colors override),
            ; removal-on-release, and the ambient observation pass toggle.
            _stDefaultColorOID   = AddTextOption("Default Mark Color",     _ST_ColorLabel(StorageUtil.GetIntValue(_stP, "SNBaka.ST.DefaultColor", 0)))
            _stRemoveOnReleaseOID = AddToggleOption("Remove Marks On Release", StorageUtil.GetIntValue(_stP, "SNBaka.ST.RemoveOnRelease", 1) == 1)
            _stObserveOID         = AddToggleOption("Ambient Observation Cues", StorageUtil.GetIntValue(_stP, "SNBaka.ST.Observe", 1) == 1)
            _stAmbientPctOID      = AddSliderOption("Ambient Exposure Chance", StorageUtil.GetIntValue(_stP, "SNBaka.ST.AmbientPct", 35) as Float, "{0}%")
            _stAmbientNarrOID     = AddToggleOption("Tattoo Ambient Narration", StorageUtil.GetIntValue(_stP, "SNBaka.ST.AmbientNarr", 0) == 1)
            ; REV-161 4.4: the ambient interval slider (label = register DRAFT;
            ; existing key SNBaka.ST.AmbientFloor, default 600s, already read
            ; live by AmbientExposurePass -- no module change needed).
            _stAmbFloorOID        = AddSliderOption("Ambient Cue Interval", StorageUtil.GetFloatValue(_stP, "SNBaka.ST.AmbientFloor", 600.0), "{0}s")
        Else
            _stEnabledOID = AddToggleOption("Module Enabled (not installed)", False, OPTION_FLAG_DISABLED)
            _stPairOID = -1
            _stPlayerTargetOID = -1
            _stSpankOID   = -1
            _stDefeatOID  = -1
            _stEscalOID   = -1
            _stRefreshOID = -1
            _stStatusOID  = -1
            _stPickOID    = -1
            _stDefaultColorOID    = -1
            _stRemoveOnReleaseOID = -1
            _stObserveOID         = -1
            _stAmbientPctOID      = -1
            _stAmbientNarrOID     = -1
            _stAmbFloorOID        = -1
        EndIf
    ElseIf page == "GS Poses"
        ; REV-85 Phase B: the gender policy home (posing-gender.md §2b). One menu
        ; option, three modes; the GS script reads the key on every gate (no nudge
        ; needed — every check is a fresh StorageUtil read). Mode names mirror the
        ; policy vocabulary of record.
        ; REV-159 5.1/5.2/5.3 (user-ruled at the dogfood): the page build-out --
        ; the Sanguine + Sheogorath mode-narration toggles (DEFAULT OFF) and
        ; cadence sliders (15s-240s, writing the arbiters' live cadence keys),
        ; plus the three per-route pose-narration toggles (TITLES USER-AUTHORED
        ; per the 137f rider, register-cite; DEFAULT ON -- current behavior
        ; preserved). Tooltips = register entry 37 DRAFTs ("narration cue" lean).
        SetCursorFillMode(TOP_TO_BOTTOM)
        AddHeaderOption("Who may be posed")
        _gsGenderPolicyOID = AddMenuOption("Who may be posed", _whoNames()[_gInt("GSAnim.Who", 2, 1)])   ; S544 (text DRAFT)
        _gsMenPosesOID     = AddMenuOption("Poses for men", _menPosesNames()[_gInt("GSAnim.MenPoses", 1, 0)])
        AddEmptyOption()
        ; [REV-178b Leg 2.1] section renamed "Pose Narration" -> "General Pose
        ;   Reactions" (retiring the "Narration" phrasing; register DRAFT label);
        ;   toggles relabeled "...Pose Reactions" (keys unchanged, one lineage).
        AddHeaderOption("General Pose Reactions")
        ; [REV-174d Leg 3.2] "Sanguine Pose Narration" toggle RETIRED (REV-174a D3 lanes-only;
        ;   key GSAnim.PoseNarrSanguine orphaned, no migration). Emergent/Player UNCHANGED.
        _poseNarrEmOID   = AddToggleOption("Emergent Pose Reactions", StorageUtil.GetIntValue(None, "GSAnim.PoseNarrEmergent", 1) == 1)
        _poseNarrPlOID   = AddToggleOption("Player Initiated Pose Reactions", StorageUtil.GetIntValue(None, "GSAnim.PoseNarrPlayer", 1) == 1)
        ; [REV-178b Leg 2.3] POSE REACTION LANES (new surface -- the 174f Baka
        ;   action-lane shape mirrored GS-side): four fanned lanes on emergent +
        ;   player-initiated pose fires (gsanim_pose_lane_*); keys
        ;   GSAnim.PoseLane_{narr|thought|pspeech|pthought}, defaults mirror A15
        ;   (narr/pspeech/pthought ON, thought OFF). Labels register DRAFT.
        AddEmptyOption()
        AddHeaderOption("Reaction Lanes")
        _gsReactArbOID         = AddToggleOption("LLM Reaction Arbitration", StorageUtil.GetIntValue(None, "GSAnim.ReactArbitration", 1) == 1)
        _gsPoseLaneNarrOID     = AddToggleOption("Pose Narration Lane", StorageUtil.GetIntValue(None, "GSAnim.PoseLane_narr", 1) == 1)
        ; [REV-184 D4] Pose Thought row RETIRED (npc-thought lane "gone"); pspeech default OFF.
        _gsPoseLanePSpeechOID  = AddToggleOption("Pose Speech Reaction Lane", StorageUtil.GetIntValue(None, "GSAnim.PoseLane_pspeech", 0) == 1)
        _gsPoseLanePThoughtOID = AddToggleOption("Pose Private Thought Lane", StorageUtil.GetIntValue(None, "GSAnim.PoseLane_pthought", 1) == 1)
        _gsPoseLaneIntOID      = AddToggleOption("Pose Reactions Interrupt", StorageUtil.GetIntValue(None, "GSAnim.PoseLaneInterrupt", 0) == 1)   ; S331
        AddEmptyOption()
        AddHeaderOption("Mode Cadence")
        ; [REV-174e Leg 4] the two Mode Narration rows REMOVED (user ruling
        ;   2026-10-31; keys orphaned, no migration; the Reaction Lanes section
        ;   is the sole narration gate surface).
        _sangCadOID  = AddSliderOption("Sanguine Tick Interval", StorageUtil.GetFloatValue(None, "GSAnim.NudgeInterval", 60.0), "{0}s")
        _sheoCadOID  = AddSliderOption("Sheogorath Tick Interval", StorageUtil.GetFloatValue(None, "GSAnim.T3Interval", 60.0), "{0}s")
        ; REV-167 t3 (entry 44, §3.4/§15.8): the GS modes' per-mode Selection
        ; block -- Sanguine + Sheogorath subject/target dropdowns (GSAnim.*
        ; keys, DEFAULT 0 = Random = shipped behavior) + the Sheogorath
        ; Selection toggle (§7.4: DEFAULT ON = Perverse Fit -- the runtime
        ; default 1 already holds; this is the MCM surface only).
        AddEmptyOption()
        AddHeaderOption("Mode Selection")
        ; [REV-178 L3] the narrative-selection surface on the GS page too:
        ; Method ABOVE the pools; R1 default Sheogorath = Random (0) -- the
        ; only mode not defaulting to Narrative. Keys reused post-migrate5.
        _sangMethodOID = AddMenuOption("Sanguine Selection Method", _selMethodName(StorageUtil.GetIntValue(None, "GSAnim.SanguineSelectionMethod", 1)))
        _sangSubOID  = AddMenuOption("Sanguine Subject Pool", _selSubjectName(StorageUtil.GetIntValue(None, "GSAnim.SanguineSubject", 0)))
        _sangTgtOID  = AddMenuOption("Sanguine Target Pool", _selTargetName(StorageUtil.GetIntValue(None, "GSAnim.SanguineTarget", 0)))
        _sheoMethodOID = AddMenuOption("Sheogorath Selection Method", _selMethodName(StorageUtil.GetIntValue(None, "GSAnim.SheogorathSelectionMethod", 0)))
        _sheoSubOID  = AddMenuOption("Sheogorath Subject Pool", _selSubjectName(StorageUtil.GetIntValue(None, "GSAnim.SheogorathSubject", 0)))
        _sheoTgtOID  = AddMenuOption("Sheogorath Target Pool", _selTargetName(StorageUtil.GetIntValue(None, "GSAnim.SheogorathTarget", 0)))
        _sheoSelOID  = AddToggleOption("Sheogorath Selection", StorageUtil.GetIntValue(None, "GSAnim.SheoSelection", 1) == 1)
        ; [REV-174a A34b] GS's player-target toggle (the exact None-keyed
        ; GSAnim.PlayerTargetable key the roster gate + _PoseVibe guard read;
        ; DEFAULT OFF; label DRAFT at the user's pen).
        _gsPlayerTgtOID = AddToggleOption("Player can be targeted", StorageUtil.GetIntValue(None, "GSAnim.PlayerTargetable", 0) == 1)
        ; [REV-174 D3 A15] REACTION LANES (GS modes): 8 mode lanes, ALL
        ; ON by default (GSAnim.* keys, None-keyed, read FRESH per fire).
        ; [REV-178b Leg 2.1] header renamed "Reaction Lanes (GS)" ->
        ;   "Mode Reaction Lanes" (disambiguation vs the pose Reaction Lanes
        ;   section above; funeral for the old header). The arbitration master
        ;   row MOVED UP to the pose lane section (one master, shown once).
        AddEmptyOption()
        AddHeaderOption("Mode Reaction Lanes")
        _gsSangLaneNarrOID     = AddToggleOption("Sanguine Narration Lane", StorageUtil.GetIntValue(None, "GSAnim.SanguineLane_narr", 1) == 1)
        ; [REV-184 D4] Sanguine/Sheogorath Thought rows RETIRED (npc-thought "gone"); pspeech defaults OFF.
        _gsSangLanePSpeechOID  = AddToggleOption("Sanguine Speech Reaction Lane", StorageUtil.GetIntValue(None, "GSAnim.SanguineLane_pspeech", 0) == 1)
        _gsSangLanePThoughtOID = AddToggleOption("Sanguine Private Thought Lane", StorageUtil.GetIntValue(None, "GSAnim.SanguineLane_pthought", 1) == 1)
        _gsSheoLaneNarrOID     = AddToggleOption("Sheogorath Narration Lane", StorageUtil.GetIntValue(None, "GSAnim.SheogorathLane_narr", 1) == 1)
        _gsSheoLanePSpeechOID  = AddToggleOption("Sheogorath Speech Reaction Lane", StorageUtil.GetIntValue(None, "GSAnim.SheogorathLane_pspeech", 0) == 1)
        _gsSheoLanePThoughtOID = AddToggleOption("Sheogorath Private Thought Lane", StorageUtil.GetIntValue(None, "GSAnim.SheogorathLane_pthought", 1) == 1)
        ; [REV-179 Leg 2] the CASE compose-time toggle (ruling of record (c),
        ; 178d dogfood): GSAnim.CaseInCue, None-keyed, DEFAULT ON, read fresh
        ; per fire by _GSComposeDesc. Label + tooltip = register DRAFT.
        AddEmptyOption()
        AddHeaderOption("Cue Shape")
        _gsCaseCueOID = AddToggleOption("Reasoning Line in Cues", StorageUtil.GetIntValue(None, "GSAnim.CaseInCue", 1) == 1)
    EndIf
EndEvent

Event OnOptionSelect(Int option)
    If option == _dedDirectorUnbindOID && _dedDirectorUnbindOID != -1   ; S467
        _SetDeDKey("DeD.Key.Director", -1, "MCM unbind")
        SetKeyMapOptionValue(_dedDirectorKeyOID, -1)
        SetOptionFlags(option, OPTION_FLAG_DISABLED)
        Return
    EndIf
    If option == _dedBakaWheelUnbindOID && _dedBakaWheelUnbindOID != -1   ; S487
        _SetDeDKey("DeD.Key.BakaWheel", -1, "MCM unbind")
        SetKeyMapOptionValue(_dedBakaWheelKeyOID, -1)
        SetOptionFlags(option, OPTION_FLAG_DISABLED)
        Return
    EndIf
    If option == _dedPoseRingUnbindOID && _dedPoseRingUnbindOID != -1   ; S438
        _SetDeDKey("DeD.Key.PoseRing", -1, "MCM unbind")   ; S457 D3
        SetKeyMapOptionValue(_dedPoseRingKeyOID, -1)
        SetOptionFlags(option, OPTION_FLAG_DISABLED)
        Return
    EndIf
    If option == _dedOpenUnbindOID || option == _dedSpankUnbindOID   ; S331
        String uKey = "DeD.Key.Open"
        Int uOID = _dedOpenKeyOID
        If option == _dedSpankUnbindOID
            uKey = "DeD.Key.Spank"
            uOID = _dedSpankKeyOID
        EndIf
        _SetDeDKey(uKey, -1, "MCM unbind")   ; S457 D3
        SetKeyMapOptionValue(uOID, -1)
        SetOptionFlags(option, OPTION_FLAG_DISABLED)
        Return
    EndIf
    If option == _enabledOID
        _S457Set("DeD.fw.enabled", 1 - _S457I("DeD.fw.enabled", 1), "fw|enabled")
        SetToggleOptionValue(_enabledOID, _S457B("DeD.fw.enabled", 1))
    ElseIf option == _panicOID
        Int stuck = Main.PanicReset()
        Debug.Notification("Baka: emergency reset done - " + stuck + " actor(s) had a stuck state.")
    ElseIf option == _clothesPanicOID && _clothesPanicOID >= 0   ; S498
        Int nBack = Main.ClothesPanicReturn()
        Debug.Notification("Baka: " + nBack + " item(s) returned from the holding chest.")
    ElseIf option == _lapSitOID
        Main.bLapSitEnabled = !Main.bLapSitEnabled
        SetToggleOptionValue(_lapSitOID, Main.bLapSitEnabled)
        If Main.bLapSitEnabled
            Debug.Notification("Lap Sitting actions enabled (returns to the action menu after a reload).")
        Else
            SkyrimNetApi.UnregisterAction("SitOnLap")
            Debug.Notification("Lap Sitting actions disabled and removed from the action menu.")
        EndIf
    ElseIf option == _cumDetectOID
        _S457Set("DeD.Cum.Detection", 1 - _S457I("DeD.Cum.Detection", 1), "cum|detection")
        SetToggleOptionValue(_cumDetectOID, _S457B("DeD.Cum.Detection", 1))
        SetOptionFlags(_decalOID, OPTION_FLAG_DISABLED * ((!_S457B("DeD.Cum.Detection", 1)) as Int))
        SetOptionFlags(_moreCumOID, OPTION_FLAG_DISABLED * ((!_S457B("DeD.Cum.Detection", 1)) as Int))
        SetOptionFlags(_cumFollowUpOID, OPTION_FLAG_DISABLED * ((!_S457B("DeD.Cum.Detection", 1)) as Int))
        If _S457B("DeD.Cum.Detection", 1)
            Debug.Notification("Cum cues enabled.")
        Else
            Debug.Notification("Cum cues disabled.")
        EndIf
    ElseIf option == _cumHoldOID    ; S413
        StorageUtil.SetIntValue(None, "SNBaka.CumHoldDecals", 1 - StorageUtil.GetIntValue(None, "SNBaka.CumHoldDecals", 1))
        SetToggleOptionValue(_cumHoldOID, StorageUtil.GetIntValue(None, "SNBaka.CumHoldDecals", 1) == 1)
    ElseIf option == _cumDrawOID    ; S413
        StorageUtil.SetIntValue(None, "SNBaka.CumDrawMissing", 1 - StorageUtil.GetIntValue(None, "SNBaka.CumDrawMissing", 1))
        SetToggleOptionValue(_cumDrawOID, StorageUtil.GetIntValue(None, "SNBaka.CumDrawMissing", 1) == 1)
    ElseIf option == _moreCumOID
        ; REV-134c (register 24, ruled at REV-133c; built into the live MCM here
        ; -- the §148 wrong-script fix). Default is OFF (motherboard property
        ; flipped with this rev); the extras router (SNBaka_CumDetectionModule
        ; L302) reads the property live, no re-arm needed.
        _S457Set("DeD.Cum.MoreCum", 1 - _S457I("DeD.Cum.MoreCum", 0), "cum|morecum")
        SetToggleOptionValue(_moreCumOID, _S457B("DeD.Cum.MoreCum", 0))
        If _S457B("DeD.Cum.MoreCum", 0)
            Debug.Notification("More Cum enabled: finishes will apply extra decals on additional body parts.")
        Else
            Debug.Notification("More Cum disabled.")
        EndIf
    ElseIf option == _cumFollowUpOID
        ; REV-134f (user-ruled 2026-10-21): optional direct narration for the
        ; ambient cum cue. Read live at every ambient tick -- no re-arm needed;
        ; OFF removes the narration line entirely (cue stays, per the REV-134d
        ; cue-only anatomy verdict which is this property's default).
        _S457Set("DeD.Cum.FollowUp", 1 - _S457I("DeD.Cum.FollowUp", 0), "cum|followup")
        SetToggleOptionValue(_cumFollowUpOID, _S457B("DeD.Cum.FollowUp", 0))
        If _S457B("DeD.Cum.FollowUp", 0)
            Debug.Notification("Follow-up Prompt enabled: ambient cum cues also produce a direct narration line.")
        Else
            Debug.Notification("Follow-up Prompt disabled.")
        EndIf
    ElseIf option == _fhuAwareOID
        _S457Set("DeD.FHU.Enabled", 1 - _S457I("DeD.FHU.Enabled", 1), "fhu|enabled")
        SetToggleOptionValue(_fhuAwareOID, _S457B("DeD.FHU.Enabled", 1))
        ; REV-153: keep the Follow-up Prompt toggle's flag in step with the
        ; cue module toggle (the 134f SetOptionFlags posture).
        SetOptionFlags(_fhuNarrOID, OPTION_FLAG_DISABLED * ((!_S457B("DeD.FHU.Enabled", 1)) as Int))
        ; REV-154: the ambient surfaces grey in step with the cue module toggle
        ; (the 134f SetOptionFlags posture, extended to the narr toggle + both
        ; band sliders).
        Int iAmbFlags = OPTION_FLAG_DISABLED * ((!_S457B("DeD.FHU.Enabled", 1)) as Int)
        SetOptionFlags(_fhuAmbNarrOID, iAmbFlags)
        SetOptionFlags(_fhuNoticeOID, iAmbFlags)
        SetOptionFlags(_fhuHeavyOID, iAmbFlags)
        ; S457: the DeD_ModuleSettings event re-arms or disarms the FHU host's level poll (DeD_FHUHost.Setup)
    ElseIf option == _fhuNarrOID
        ; REV-153 (user-ruled 2026-10-24, the 134f Follow-up Prompt pattern
        ; applied to FHU): optional direct narration for the inflation cue.
        ; Read live at every inflate fire -- no re-arm needed; OFF removes the
        ; narration event entirely (the cue stays, per the 134f cue-only
        ; anatomy verdict which is this property's default).
        _S457Set("DeD.FHU.InflateNarration", 1 - _S457I("DeD.FHU.InflateNarration", 0), "fhu|narration")
        SetToggleOptionValue(_fhuNarrOID, _S457B("DeD.FHU.InflateNarration", 0))
        If _S457B("DeD.FHU.InflateNarration", 0)
            Debug.Notification("Follow-up Prompt enabled: inflation cues also produce a direct narration line.")
        Else
            Debug.Notification("Follow-up Prompt disabled.")
        EndIf
    ElseIf option == _fhuAmbNarrOID
        ; REV-154 (the 153/134f pattern, applied to the AMBIENT bystander cue):
        ; optional direct narration, read live at every ambient fire -- no
        ; re-arm needed; OFF removes the narration event entirely (the
        ; ambient cue stays, per the 134d cue-only anatomy verdict which is
        ; this property's default). Notification text = register entry-34 DRAFT.
        _S457Set("DeD.FHU.AmbientNarration", 1 - _S457I("DeD.FHU.AmbientNarration", 1), "fhu|ambient")
        SetToggleOptionValue(_fhuAmbNarrOID, _S457B("DeD.FHU.AmbientNarration", 1))
        If _S457B("DeD.FHU.AmbientNarration", 1)
            Debug.Notification("Ambient Narration enabled: ambient bystander cues also produce a direct narration line.")
        Else
            Debug.Notification("Ambient Narration disabled.")
        EndIf
    ElseIf option == _achPrepareOID && _achPrepareOID != -1   ; S342 (D-A58): the removal path's first step
        Int freed = _ReleaseAllAcheron("prepare to remove")
        StorageUtil.SetIntValue(Game.GetPlayer(), "SNAcheron.Enabled", 0)
        Debug.MessageBox("Acheron let go of " + freed + " person(s). Save now, then turn off Acheron in your mod manager.")   ; S353: no bridge any more
    ElseIf option == _achPacifyReleaseOID && _achPacifyReleaseOID != -1
        ; REV-186 production release valve (acheron-stale-pacify-sweep spec; probe buttons retired):
        ; release every loaded stuck-signature pacified actor via Acheron.ReleaseActor. Acheron's
        ; own recovery/rescue paths are untouched; legitimately downed/scene-owned actors are
        ; filtered out inside the bridge call (see _ReleaseAllStuckPacified). Crosshair targeting
        ; is impossible while the MCM is open, so it targets ALL stuck actors at once.
        ; S353 (A5a): the bridge is retired; DeD_MCM releases Acheron's holds itself.
        Int released = _ReleaseAllAcheron("button")
        If released == 0
            Debug.Notification("Acheron: no stuck pacified people to release.")
        Else
            Debug.Notification("Acheron: released " + released + " stuck pacified person(s).")
        EndIf
    ElseIf option == _stEnabledOID
        _ST_Toggle("SNBaka.ST.Enabled", _stEnabledOID, 1)
    ElseIf option == _stSpankOID
        _ST_Toggle("SNBaka.ST.ApplyOnSpank", _stSpankOID, 1)
    ElseIf option == _stDefeatOID
        _ST_Toggle("SNBaka.ST.ApplyOnDefeat", _stDefeatOID, 1)
    ElseIf option == _stEscalOID
        _ST_Toggle("SNBaka.ST.ApplyOnEscalation", _stEscalOID, 0)
    ElseIf option == _stRefreshOID
        _STRequest("refresh_packs")   ; S457 L5
        Actor stP1 = Game.GetPlayer()
        If !stP1
            stP1 = Game.GetPlayer()
        EndIf
        SetTextOptionValue(_stStatusOID, StorageUtil.GetIntValue(stP1, "SNBaka.ST.SectionCount", 0) + " sections")
        Debug.Notification("SlaveTats: pack list refreshed - " + StorageUtil.GetIntValue(stP1, "SNBaka.ST.SectionCount", 0) + " sections visible.")
    ElseIf option == _stPickOID
        ; REV-72 dogfood fix: the set picker had no in-game entry point (OpenSetMenu was
        ; dead code). Close the MCM first — PrismaUI modal needs the game input focus.
        _STRequest("open_set_menu")   ; S457 L5
    ElseIf option == _stDefaultColorOID
        ; REV-74: cycle Default -> Black -> Red -> Crimson -> Dark Red -> Blue -> Green
        ; -> Purple -> Pink -> Default. Stored as the 0xRRGGBB int the module reads
        ; (SNBaka.ST.DefaultColor; 0 = pack default / no recolor).
        Actor stP2 = Game.GetPlayer()
        If !stP2
            stP2 = Game.GetPlayer()
        EndIf
        Int[] palette = _ST_ColorPalette()
        Int cur = StorageUtil.GetIntValue(stP2, "SNBaka.ST.DefaultColor", 0)
        Int nxt = 0
        Int ci = palette.Find(cur)
        If ci < 0 || ci >= palette.Length - 1
            nxt = palette[0]
        Else
            nxt = palette[ci + 1]
        EndIf
        StorageUtil.SetIntValue(stP2, "SNBaka.ST.DefaultColor", nxt)
        SetTextOptionValue(_stDefaultColorOID, _ST_ColorLabel(nxt))
    ElseIf option == _stRemoveOnReleaseOID
        _ST_Toggle("SNBaka.ST.RemoveOnRelease", _stRemoveOnReleaseOID, 1)
    ElseIf option == _stObserveOID
        _ST_Toggle("SNBaka.ST.Observe", _stObserveOID, 1)
    ElseIf option == _stAmbientNarrOID
        _ST_Toggle("SNBaka.ST.AmbientNarr", _stAmbientNarrOID, 0)
    ElseIf option == _animatedTearsOID
        Main.bAnimatedTearsEnabled = !Main.bAnimatedTearsEnabled
        SetToggleOptionValue(_animatedTearsOID, Main.bAnimatedTearsEnabled)
        ; If just enabled and spell not yet resolved, try now
        If Main.bAnimatedTearsEnabled && !Main.TearSpell
            Main.TearSpell = Game.GetFormFromFile(0x000802, "EmoTears4NPCs.esp") as Spell
        EndIf
    ; [REV-174a A34b] GS's player-target toggle (GSAnim.PlayerTargetable,
    ; None-keyed, default OFF -- the exact key the GS roster gate + _PoseVibe
    ; guard + lane backstop read; read live, no re-arm needed).
    ElseIf option == _gsPlayerTgtOID
        Int gv = 1 - StorageUtil.GetIntValue(None, "GSAnim.PlayerTargetable", 0)
        StorageUtil.SetIntValue(None, "GSAnim.PlayerTargetable", gv)
        SetToggleOptionValue(_gsPlayerTgtOID, gv == 1)
    ; [REV-174a D4] Debug Notifications (shared GSAnim.DebugNotify gate; the
    ; fire-receipt wrapper in both modules reads it live).
    ElseIf option == _gsDebugNotifyOID
        Int dv = 1 - StorageUtil.GetIntValue(None, "GSAnim.DebugNotify", 0)
        StorageUtil.SetIntValue(None, "GSAnim.DebugNotify", dv)
        SetToggleOptionValue(_gsDebugNotifyOID, dv == 1)
    ; REV-146a: _mephalaOID/_molagBalOID handlers REMOVED (user ruling:
    ; Prisma panel is the only mode surface -- the motherboard toggles live
    ; in SkyrimNet_BakaIntegration, unchanged). Their OID members retire as
    ; never-bound (-1) no-ops.
    ; [REV-174 D3 LEG 4] the mode-narration toggle handlers REMOVED with the
    ; properties (reaction lanes are the live surface).
    ; REV-159 5.1/5.3: the GS-side StorageUtil-keyed toggles (the _ST_Toggle
    ; helper pattern, None-keyed GSAnim.* keys).
    ; [REV-174e Leg 4] the mode-narration toggle handlers REMOVED with the
    ;   rows (keys GSAnim.SanguineModeNarr/GSAnim.SheogorathModeNarr orphaned,
    ;   no migration).
    ; REV-159 5.3: the three per-route pose-narration toggles (TITLES
    ; USER-AUTHORED, 137f rider; DEFAULT ON -- current behavior preserved).
    ; [REV-174d Leg 3.2] "Sanguine Pose Narration" tooltip RETIRED with the toggle
    ;   (REV-174a D3 lanes-only; key GSAnim.PoseNarrSanguine orphaned, no migration).
    ElseIf option == _poseNarrEmOID
        _GS_Toggle("GSAnim.PoseNarrEmergent", _poseNarrEmOID, 1)
    ElseIf option == _poseNarrPlOID
        _GS_Toggle("GSAnim.PoseNarrPlayer", _poseNarrPlOID, 1)
    ; [REV-178b Leg 2.3] the pose reaction-lane toggles (GSAnim.PoseLane_*,
    ; None-keyed, default mirrors A15; register DRAFT tooltips).
    ElseIf option == _gsPoseLaneNarrOID
        _GS_Toggle("GSAnim.PoseLane_narr", _gsPoseLaneNarrOID, 1)
    ; [REV-184 D4] PoseLane thought handler RETIRED with the row (npc-thought "gone").
    ElseIf option == _gsPoseLanePSpeechOID
        _GS_Toggle("GSAnim.PoseLane_pspeech", _gsPoseLanePSpeechOID, 0)
    ElseIf option == _gsPoseLanePThoughtOID
        _GS_Toggle("GSAnim.PoseLane_pthought", _gsPoseLanePThoughtOID, 1)
    ElseIf option == _gsPoseLaneIntOID   ; S331
        _GS_Toggle("GSAnim.PoseLaneInterrupt", _gsPoseLaneIntOID, 0)
    ; [REV-179 Leg 2] the CASE compose-time toggles (GSAnim.CaseInCue /
    ; SNBaka.CaseInCue, None-keyed, DEFAULT ON; plain desc everywhere
    ; downstream when OFF -- the composers read the key fresh per fire).
    ElseIf option == _bakaCaseCueOID
        _GS_Toggle("SNBaka.CaseInCue", _bakaCaseCueOID, 1)
    ElseIf option == _slHoldOID
        _GS_Toggle("DeD.SLHold.On", _slHoldOID, 1)
        Debug.Trace("[DeD_MCM] Hold SexLab Starts = " + StorageUtil.GetIntValue(None, "DeD.SLHold.On", 1) + " -- S470")
    ElseIf option == _gsCaseCueOID
        _GS_Toggle("GSAnim.CaseInCue", _gsCaseCueOID, 1)
    ; REV-167 t3 (entry 44, §3.4): the selection toggles.
    ; [REV-174 A3] Madness + Banded handlers RETIRED with the toggles.
    ElseIf option == _sheoSelOID
        _GS_Toggle("GSAnim.SheoSelection", _sheoSelOID, 1)
        If StorageUtil.GetIntValue(None, "GSAnim.SheoSelection", 1) == 1
            Debug.Notification("Sheogorath Selection: Perverse Fit.")
        Else
            Debug.Notification("Sheogorath Selection: Random.")
        EndIf
    ; [REV-174 D3 A15] reaction-lane toggles. Baka modes: motherboard
    ; properties (read FRESH per fire, no re-arm needed). GS modes: the
    ; _GS_Toggle helper (None-keyed GSAnim.* keys, default 1 = ON).
    ElseIf option == _reactArbOID
        Main.bReactArbitration = !Main.bReactArbitration
        SetToggleOptionValue(_reactArbOID, Main.bReactArbitration)
    ElseIf option == _mephLaneNarrOID
        Main.bMephalaLaneNarr = !Main.bMephalaLaneNarr
        SetToggleOptionValue(_mephLaneNarrOID, Main.bMephalaLaneNarr)
    ; [REV-184 D4] Mephala/Molag Bal thought handlers RETIRED with the rows.
    ElseIf option == _mephLanePSpeechOID
        Main.bMephalaLanePSpeech = !Main.bMephalaLanePSpeech
        SetToggleOptionValue(_mephLanePSpeechOID, Main.bMephalaLanePSpeech)
    ElseIf option == _mephLanePThoughtOID
        Main.bMephalaLanePThought = !Main.bMephalaLanePThought
        SetToggleOptionValue(_mephLanePThoughtOID, Main.bMephalaLanePThought)
    ElseIf option == _molagLaneNarrOID
        Main.bMolagBalLaneNarr = !Main.bMolagBalLaneNarr
        SetToggleOptionValue(_molagLaneNarrOID, Main.bMolagBalLaneNarr)
    ElseIf option == _molagLanePSpeechOID
        Main.bMolagBalLanePSpeech = !Main.bMolagBalLanePSpeech
        SetToggleOptionValue(_molagLanePSpeechOID, Main.bMolagBalLanePSpeech)
    ElseIf option == _molagLanePThoughtOID
        Main.bMolagBalLanePThought = !Main.bMolagBalLanePThought
        SetToggleOptionValue(_molagLanePThoughtOID, Main.bMolagBalLanePThought)
    ElseIf option == _gsReactArbOID
        _GS_Toggle("GSAnim.ReactArbitration", _gsReactArbOID, 1)
    ElseIf option == _gsSangLaneNarrOID
        _GS_Toggle("GSAnim.SanguineLane_narr", _gsSangLaneNarrOID, 1)
    ; [REV-184 D4] Sanguine thought handler RETIRED with the row.
    ElseIf option == _gsSangLanePSpeechOID
        _GS_Toggle("GSAnim.SanguineLane_pspeech", _gsSangLanePSpeechOID, 0)
    ElseIf option == _gsSangLanePThoughtOID
        _GS_Toggle("GSAnim.SanguineLane_pthought", _gsSangLanePThoughtOID, 1)
    ElseIf option == _gsSheoLaneNarrOID
        _GS_Toggle("GSAnim.SheogorathLane_narr", _gsSheoLaneNarrOID, 1)
    ; [REV-184 D4] Sheogorath thought handler RETIRED with the row.
    ElseIf option == _gsSheoLanePSpeechOID
        _GS_Toggle("GSAnim.SheogorathLane_pspeech", _gsSheoLanePSpeechOID, 0)
    ElseIf option == _gsSheoLanePThoughtOID
        _GS_Toggle("GSAnim.SheogorathLane_pthought", _gsSheoLanePThoughtOID, 1)
    ; [REV-174f Leg 4.4; REV-184 D4 thought RETIRED + pspeech default OFF]
    ElseIf option == _bakaActLaneNarrOID
        _GS_Toggle("SNBaka.Action.Lane_narr", _bakaActLaneNarrOID, 1)
    ElseIf option == _bakaActLanePSpeechOID
        _GS_Toggle("SNBaka.Action.Lane_pspeech", _bakaActLanePSpeechOID, 0)
    ElseIf option == _bakaActLanePThoughtOID
        _GS_Toggle("SNBaka.Action.Lane_pthought", _bakaActLanePThoughtOID, 1)
    ElseIf option == _bakaActLaneIntOID   ; S331
        _GS_Toggle("SNBaka.Action.LaneInterrupt", _bakaActLaneIntOID, 0)
    ElseIf option == _sellSlaveryOID
        Main.bSellToSlavery = !Main.bSellToSlavery
        SetToggleOptionValue(_sellSlaveryOID, Main.bSellToSlavery)
        If Main.bSellToSlavery
            ; YAML re-registers it on the next game load; can't cleanly re-add it mid-session.
            Debug.Notification("Sell to Slavery re-enabled (returns to the action menu after a reload).")
        Else
            ; Remove it from the LLM action menu entirely, right now.
            SkyrimNetApi.UnregisterAction("SellToSlavery")
            Debug.Notification("Sell to Slavery disabled and removed from the action menu.")
        EndIf
    ElseIf option == _fsmKnowOID && _fsmKnowOID >= 0   ; S456 B5
        Bool kn = StorageUtil.GetIntValue(None, "SNBaka.FSMKnow", 1) == 0
        StorageUtil.SetIntValue(None, "SNBaka.FSMKnow", kn as Int)
        SetToggleOptionValue(_fsmKnowOID, kn)
    ElseIf option == _fsmBioOID && _fsmBioOID >= 0   ; S456 B5
        Bool bi = StorageUtil.GetIntValue(None, "SNBaka.FSMBio", 1) == 0
        StorageUtil.SetIntValue(None, "SNBaka.FSMBio", bi as Int)
        SetToggleOptionValue(_fsmBioOID, bi)
    ElseIf option == _followerSlaveryOID
        Main.bFollowerSlavery = !Main.bFollowerSlavery
        SetToggleOptionValue(_followerSlaveryOID, Main.bFollowerSlavery)
        If Main.bFollowerSlavery
            Debug.Notification("Follower Enslavement enabled (returns to the action menu after a reload).")
        Else
            SkyrimNetApi.UnregisterAction("EnslaveFollower")
            Debug.Notification("Follower Enslavement disabled and removed from the action menu.")
        EndIf
    ElseIf option == _resistEnabledOID
        Main.bResistEnabled = !Main.bResistEnabled
        SetToggleOptionValue(_resistEnabledOID, Main.bResistEnabled)
    ; REV-145: the _spankPlayerOID/_spankMaleOID legs are RETIRED with their rows
    ; (REV-144 policy + the SS-C fold); nothing else touches those properties.
    ElseIf option == _spankFurnitureOID
        Main.bSpankFurnitureTriggers = !Main.bSpankFurnitureTriggers
        SetToggleOptionValue(_spankFurnitureOID, Main.bSpankFurnitureTriggers)
    ElseIf option == _sceneHandoffOID   ; S333
        _GS_Toggle("SNBaka.SceneHandoff", _sceneHandoffOID, 1)
    ElseIf option == _expressionsOID
        Main.bExpressionsEnabled = !Main.bExpressionsEnabled
        SetToggleOptionValue(_expressionsOID, Main.bExpressionsEnabled)
    ElseIf option == _creatureEscOID
        Main.bCreatureEscalation = !Main.bCreatureEscalation
        SetToggleOptionValue(_creatureEscOID, Main.bCreatureEscalation)
    ElseIf option == _creatureOnPCOID
        Main.bCreatureOnPlayer = !Main.bCreatureOnPlayer
        SetToggleOptionValue(_creatureOnPCOID, Main.bCreatureOnPlayer)
    ElseIf option == _creatureCombatOID
        Main.bCreatureCombatAllowed = !Main.bCreatureCombatAllowed
        SetToggleOptionValue(_creatureCombatOID, Main.bCreatureCombatAllowed)
    ElseIf option == _creatureFollowerHitOID
        Main.bCreatureEscalateFollowersOnHit = !Main.bCreatureEscalateFollowersOnHit
        SetToggleOptionValue(_creatureFollowerHitOID, Main.bCreatureEscalateFollowersOnHit)
    ElseIf option == _creatureSceneOID
        Main.bCreatureSceneAllowed = !Main.bCreatureSceneAllowed
        SetToggleOptionValue(_creatureSceneOID, Main.bCreatureSceneAllowed)
    ElseIf option == _llmGateOID
        Main.bLLMGateEscalation = !Main.bLLMGateEscalation
        SetToggleOptionValue(_llmGateOID, Main.bLLMGateEscalation)
    ElseIf option == _tattooAskOID    ; REV-178e rider 4 / S250
        _S457Set("DeD.ST.SelectAsk", 1 - _S457I("DeD.ST.SelectAsk", 1), "slavetats|selectask")   ; S457: the SlaveTats host reads it
        SetToggleOptionValue(_tattooAskOID, _S457B("DeD.ST.SelectAsk", 1))
    ElseIf option == _notifyOID
        Main.bShowNotifications = !Main.bShowNotifications
        SetToggleOptionValue(_notifyOID, Main.bShowNotifications)
    ElseIf option == _debugLogOID
        _S457Set("DeD.fw.debuglog", 1 - _S457I("DeD.fw.debuglog", 1), "fw|debuglog")
        SetToggleOptionValue(_debugLogOID, _S457B("DeD.fw.debuglog", 1))
    ElseIf option == _humanOnHitOID
        Main.bHumanEscalateOnHit = !Main.bHumanEscalateOnHit
        SetToggleOptionValue(_humanOnHitOID, Main.bHumanEscalateOnHit)
    EndIf
    ; REV-109c: the REV-109b section-navigation handler chain is REMOVED with
    ; the navigation model (supersession banner at the file header). The
    ; stacked body has no nav OIDs; the handlers above are the full set.
EndEvent

; REV-68 — get-up key rebinding for the consolidated bridge section. Writes the same
; SNAcheron.GetUpKey StorageUtil key the bridge's own MCM used (identical defaults/handling;
; the bridge quest reads it every tick, so no nudge is needed for a keybind).
Event OnOptionKeyMapChange(Int option, Int keyCode, String conflictControl, String conflictName)
    If option == _dedDirectorKeyOID && _dedDirectorKeyOID != -1   ; S467
        _SetDeDKey("DeD.Key.Director", keyCode, "MCM")
        SetKeyMapOptionValue(option, keyCode)
        SetOptionFlags(_dedDirectorUnbindOID, _UnbindFlag("DeD.Key.Director"))
        Return
    EndIf
    If option == _dedBakaWheelKeyOID && _dedBakaWheelKeyOID != -1   ; S487: the Baka DLL reads the key on this event
        _SetDeDKey("DeD.Key.BakaWheel", keyCode, "MCM")
        SetKeyMapOptionValue(option, keyCode)
        SetOptionFlags(_dedBakaWheelUnbindOID, _UnbindFlag("DeD.Key.BakaWheel"))
        Return
    EndIf
    If option == _dedPoseRingKeyOID && _dedPoseRingKeyOID != -1   ; S438: the GS DLL reads the key on this event
        _SetDeDKey("DeD.Key.PoseRing", keyCode, "MCM")   ; S457 D3: the one writer
        SetKeyMapOptionValue(option, keyCode)
        SetOptionFlags(_dedPoseRingUnbindOID, _UnbindFlag("DeD.Key.PoseRing"))
        Return
    EndIf
    If option == _dedOpenKeyOID || option == _dedSpankKeyOID
        ; S319: -1 = unmapped (OPTION_FLAG_WITH_UNMAP); re-register at once.
        If option == _dedOpenKeyOID
            _SetDeDKey("DeD.Key.Open", keyCode, "MCM")
        Else
            _SetDeDKey("DeD.Key.Spank", keyCode, "MCM")
        EndIf
        SetKeyMapOptionValue(option, keyCode)
        If option == _dedOpenKeyOID   ; S331: the Unbind row follows the key
            SetOptionFlags(_dedOpenUnbindOID, _UnbindFlag("DeD.Key.Open"))
        Else
            SetOptionFlags(_dedSpankUnbindOID, _UnbindFlag("DeD.Key.Spank"))
        EndIf
        Return
    EndIf
EndEvent

; ============================================================================
; REV-134d (R2, user-ruled 2026-10-21): THE DECAL SOURCE DROPDOWN.
; The "SexLab Climax Proxy Share" boolean toggle is RETIRED; this cycling menu
; option lists the supported cum decal sources, PRESENCE-GATED (absent sources
; are not offered): 0=OCum (default, user-ruled), 1=SexLab, 2=P+, 3=SLACS 2 + SCO.
; The user's label texts verbatim. The module's routing maps to the selection
; (SNBaka_CumDetectionModule._SelectedDecalLane -- the boolean's "ask OCum to
; decal SL scenes" logic is selection 0's behavior, remapped; the old toggle's
; DETECTION gate bSLProxyEnabled stays dormant on the motherboard, save-persisted).
; ============================================================================
Bool Function _decalSourceAvailable(Int i)
    If i == 0
        Return _CumOn()
    ElseIf i == 1
        Return SkyrimNet_BakaSL.Installed()
    ElseIf i == 2
        Return SkyrimNet_BakaSL._PplusDetected() == 1
    ElseIf i == 3
        Return Game.IsPluginInstalled("SLACS_2_Plus_SCO.esp")
    EndIf
    Return False
EndFunction

String Function _decalSourceName(Int i)
    If i == 1
        Return "SexLab"
    ElseIf i == 2
        Return "P+"
    ElseIf i == 3
        Return "SLACS 2 + SCO"
    EndIf
    Return "OCum"
EndFunction

; The available list (presence-gated): parallel value/name arrays; the
; ACCEPTED menu index maps back through the value array.
String[] Function _decalSourceNames()
    String[] a = new String[4]
    Int n = 0
    Int i = 0
    While i < 4
        If _decalSourceAvailable(i)
            a[n] = _decalSourceName(i)
            n += 1
        EndIf
        i += 1
    EndWhile
    ; REV-134d: Papyrus array sizes must be compile-time constants (no
    ; runtime-resize helper on the import path) -- the trim uses
    ; constant-size branches.
    Return _TrimDecalNames(a, n)
EndFunction

String[] Function _TrimDecalNames(String[] a, Int n)
    If n <= 0
        String[] z = new String[1]
        z[0] = ""
        Return z
    ElseIf n == 1
        String[] o1 = new String[1]
        o1[0] = a[0]
        Return o1
    ElseIf n == 2
        String[] o2 = new String[2]
        o2[0] = a[0]
        o2[1] = a[1]
        Return o2
    ElseIf n == 3
        String[] o3 = new String[3]
        o3[0] = a[0]
        o3[1] = a[1]
        o3[2] = a[2]
        Return o3
    EndIf
    String[] o4 = new String[4]
    o4[0] = a[0]
    o4[1] = a[1]
    o4[2] = a[2]
    o4[3] = a[3]
    Return o4
EndFunction

Int[] Function _decalSourceValues()
    Int[] a = new Int[4]
    Int n = 0
    Int i = 0
    While i < 4
        If _decalSourceAvailable(i)
            a[n] = i
            n += 1
        EndIf
        i += 1
    EndWhile
    ; REV-134d: same constant-size rule -- branch trim (the caller guards
    ; on vals.Length).
    Return _TrimDecalValues(a, n)
EndFunction

Int[] Function _TrimDecalValues(Int[] a, Int n)
    If n <= 0
        Int[] z = new Int[1]
        z[0] = 0
        Return z
    ElseIf n == 1
        Int[] o1 = new Int[1]
        o1[0] = a[0]
        Return o1
    ElseIf n == 2
        Int[] o2 = new Int[2]
        o2[0] = a[0]
        o2[1] = a[1]
        Return o2
    ElseIf n == 3
        Int[] o3 = new Int[3]
        o3[0] = a[0]
        o3[1] = a[1]
        o3[2] = a[2]
        Return o3
    EndIf
    Int[] o4 = new Int[4]
    o4[0] = a[0]
    o4[1] = a[1]
    o4[2] = a[2]
    o4[3] = a[3]
    Return o4
EndFunction

; The CURRENT value's display label: the selection verbatim when the source
; is present; the FIRST AVAILABLE source otherwise (a stale/present-absent
; selection degrades on display -- named, and the module's lane resolution
; performs the same degradation at drive time).
String Function _decalSourceLabel()
    Int sel = 0
    If Main
        sel = _S457I("DeD.Cum.DecalSource", 0)
    EndIf
    If _decalSourceAvailable(sel)
        Return _decalSourceName(sel)
    EndIf
    Int[] vals = _decalSourceValues()
    If vals.Length > 0
        Return _decalSourceName(vals[0])
    EndIf
    Return _decalSourceName(sel)
EndFunction

Int Function _decalSourceMenuIndex(Int source)
    Int[] vals = _decalSourceValues()
    Int i = 0
    While i < vals.Length
        If vals[i] == source
            Return i
        EndIf
        i += 1
    EndWhile
    Return 0
EndFunction

Event OnOptionMenuOpen(Int option)
    If option == _cumExtraOID
        ; S365 P4: Extra Decal Source (index 0 Auto, 1 Off, 2 OCum, 3 SlaveTats -> key -1 / 0 / 1 / 2)
        String[] xs = New String[4]
        xs[0] = "Auto"
        xs[1] = "Off"
        xs[2] = "OCum"
        xs[3] = "SlaveTats"
        SetMenuDialogOptions(xs)
        SetMenuDialogStartIndex(StorageUtil.GetIntValue(None, "SNBaka.CumExtraSource", -1) + 1)
        SetMenuDialogDefaultIndex(0)
    ElseIf option == _decalOID
        ; REV-134d: the Decal Source Selection dropdown -- available sources
        ; only (presence-gated); start at the current selection's position;
        ; default = the first available source (0/OCum when present,
        ; user-ruled).
        SetMenuDialogOptions(_decalSourceNames())
        Int sel = 0
        If Main
            sel = _S457I("DeD.Cum.DecalSource", 0)
        EndIf
        SetMenuDialogStartIndex(_decalSourceMenuIndex(sel))
        SetMenuDialogDefaultIndex(0)
    ElseIf option == _sexBackendOID
        SetMenuDialogOptions(_backendNames())
        SetMenuDialogStartIndex(Main.iSexBackend)
        SetMenuDialogDefaultIndex(0)
    ElseIf option == _struggleModeOID   ; S453
        SetMenuDialogOptions(_struggleModeNames())
        SetMenuDialogStartIndex(_StruggleModeIndex())
        SetMenuDialogDefaultIndex(0)
    ElseIf option == _creatureBackendOID
        SetMenuDialogOptions(_backendNames())
        SetMenuDialogStartIndex(Main.iCreatureBackend)
        SetMenuDialogDefaultIndex(0)
    ; REV-145: the _creatureVictimSexOID/_femaleOnlyOID legs are RETIRED with
    ; their rows (the SS-C fold); the _ambientSexOID dropdown replaces them.
    ElseIf option == _playerTargetOID   ; S467 Ask level: Off / Ask first / On
        SetMenuDialogOptions(_PlayerTargetLevelNames())
        SetMenuDialogStartIndex(_PlayerTargetLevel())
        SetMenuDialogDefaultIndex(0)
    ElseIf option == _ambientSexOID
        SetMenuDialogOptions(_pairNames())
        SetMenuDialogStartIndex(Main._Pair())
        SetMenuDialogDefaultIndex(1)
    ElseIf option == _creatureVictimSexOID && option != -1   ; S544
        SetMenuDialogOptions(_whoNames())
        SetMenuDialogStartIndex(_gInt("SNBaka.CreatureVictims", 2, 0))
        SetMenuDialogDefaultIndex(0)
    ElseIf option == _stPairOID && option != -1
        SetMenuDialogOptions(_pairNames())
        SetMenuDialogStartIndex(SNBaka_SlaveTatsModule.PairSetting())
        SetMenuDialogDefaultIndex(0)
    ElseIf option == _stPlayerTargetOID && option != -1
        SetMenuDialogOptions(_PlayerTargetLevelNames())
        SetMenuDialogStartIndex(_PlayerTargetLevel())
        SetMenuDialogDefaultIndex(0)
    ElseIf option == _downActsOID   ; S528
        SetMenuDialogOptions(_downActsNames())
        SetMenuDialogStartIndex(_downActsLevel())
        SetMenuDialogDefaultIndex(1)
    ElseIf option == _compPairsOID   ; S522
        SetMenuDialogOptions(_compPairNames())
        SetMenuDialogStartIndex(_compPairLevel())
        SetMenuDialogDefaultIndex(0)
    ElseIf option == _gsGenderPolicyOID
        SetMenuDialogOptions(_whoNames())
        SetMenuDialogStartIndex(_gInt("GSAnim.Who", 2, 1))
        SetMenuDialogDefaultIndex(1)
    ElseIf option == _gsMenPosesOID && option != -1   ; S544
        SetMenuDialogOptions(_menPosesNames())
        SetMenuDialogStartIndex(_gInt("GSAnim.MenPoses", 1, 0))
        SetMenuDialogDefaultIndex(0)
    ; [REV-178 L3] the selection dropdowns: Method above the Subject/Target
    ; POOLS (v23 vocab; defaults per R1 -- Method default differs per mode,
    ; so each OID reads its own key/default).
    ElseIf option == _mephMethodOID || option == _molagMethodOID || option == _sangMethodOID || option == _sheoMethodOID
        SetMenuDialogOptions(_selMethodNames())
        If option == _mephMethodOID
            SetMenuDialogStartIndex(StorageUtil.GetIntValue(None, "SNBaka.MephalaSelectionMethod", 1))
            SetMenuDialogDefaultIndex(1)
        ElseIf option == _molagMethodOID
            SetMenuDialogStartIndex(StorageUtil.GetIntValue(None, "SNBaka.MolagBalSelectionMethod", 1))
            SetMenuDialogDefaultIndex(1)
        ElseIf option == _sangMethodOID
            SetMenuDialogStartIndex(StorageUtil.GetIntValue(None, "GSAnim.SanguineSelectionMethod", 1))
            SetMenuDialogDefaultIndex(1)
        Else
            SetMenuDialogStartIndex(StorageUtil.GetIntValue(None, "GSAnim.SheogorathSelectionMethod", 0))
            SetMenuDialogDefaultIndex(0)
        EndIf
    ElseIf option == _mephSubOID || option == _molagSubOID
        SetMenuDialogOptions(_selSubjectNames())
        If option == _mephSubOID
            SetMenuDialogStartIndex(StorageUtil.GetIntValue(None, "SNBaka.MephalaSubject", 0))
        Else
            SetMenuDialogStartIndex(StorageUtil.GetIntValue(None, "SNBaka.MolagBalSubject", 0))
        EndIf
        SetMenuDialogDefaultIndex(0)
    ElseIf option == _sangSubOID || option == _sheoSubOID
        SetMenuDialogOptions(_selSubjectNames())
        If option == _sangSubOID
            SetMenuDialogStartIndex(StorageUtil.GetIntValue(None, "GSAnim.SanguineSubject", 0))
        Else
            SetMenuDialogStartIndex(StorageUtil.GetIntValue(None, "GSAnim.SheogorathSubject", 0))
        EndIf
        SetMenuDialogDefaultIndex(0)
    ElseIf option == _mephTgtOID || option == _molagTgtOID || option == _sangTgtOID || option == _sheoTgtOID
        SetMenuDialogOptions(_selTargetNames())
        If option == _mephTgtOID
            SetMenuDialogStartIndex(StorageUtil.GetIntValue(None, "SNBaka.MephalaTarget", 0))
        ElseIf option == _molagTgtOID
            SetMenuDialogStartIndex(StorageUtil.GetIntValue(None, "SNBaka.MolagBalTarget", 0))
        ElseIf option == _sangTgtOID
            SetMenuDialogStartIndex(StorageUtil.GetIntValue(None, "GSAnim.SanguineTarget", 0))
        Else
            SetMenuDialogStartIndex(StorageUtil.GetIntValue(None, "GSAnim.SheogorathTarget", 0))
        EndIf
        SetMenuDialogDefaultIndex(0)
    ElseIf option == _execGateOID
        SetMenuDialogOptions(_execGateNames())
        SetMenuDialogStartIndex(_ExecGateLevel())
        SetMenuDialogDefaultIndex(0)
    ElseIf option == _sellDestOID && _sellDestOID >= 0   ; S456
        SetMenuDialogOptions(_SellDestNames())
        SetMenuDialogStartIndex(_pClamp(StorageUtil.GetIntValue(None, "SNBaka.SellDest", 0), 2, 0))
        SetMenuDialogDefaultIndex(0)
    ElseIf option == _enslaveDestOID && _enslaveDestOID >= 0   ; S456
        SetMenuDialogOptions(_EnslaveDestNames())
        SetMenuDialogStartIndex(_pClamp(StorageUtil.GetIntValue(None, "SNBaka.EnslaveDest", 0), 2, 0))
        SetMenuDialogDefaultIndex(0)
    EndIf
EndEvent

Event OnOptionMenuAccept(Int option, Int index)
    If option == _cumExtraOID
        If index >= 0 && index <= 3
            StorageUtil.SetIntValue(None, "SNBaka.CumExtraSource", index - 1)
            SetMenuOptionValue(_cumExtraOID, _cumExtraLabel())
            Debug.Trace("[SNBaka] MCM: cum extra decal source = " + (index - 1) + " (S365 P4)")
        EndIf
    ElseIf option == _decalOID
        ; REV-134d: map the accepted menu index back through the available-
        ; values array (absent sources were never offered, so the index is
        ; always in range); write the motherboard property (save-persisted,
        ; default-fresh -- no old-toggle migration); the module's routing
        ; reads it live (no re-arm needed).
        Int[] vals = _decalSourceValues()
        If index >= 0 && index < vals.Length
            _S457Set("DeD.Cum.DecalSource", vals[index], "cum|decalsource")
            SetMenuOptionValue(_decalOID, _decalSourceName(_S457I("DeD.Cum.DecalSource", 0)))
            Debug.Notification("Decal source set - " + _decalSourceName(_S457I("DeD.Cum.DecalSource", 0)))
        EndIf
    ElseIf option == _sexBackendOID
        Main.iSexBackend = index
        StorageUtil.SetIntValue(None, "SNBaka.SexBackend", index)   ; S534: for Dirty Talk's Automatic
        SetMenuOptionValue(_sexBackendOID, _backendName(index))
    ElseIf option == _struggleModeOID   ; S453
        If index >= 0 && index <= 4
            _StruggleModeSet(index, "MCM")
            SetMenuOptionValue(_struggleModeOID, _struggleModeName(index))
        EndIf
    ElseIf option == _creatureBackendOID
        Main.iCreatureBackend = index
        SetMenuOptionValue(_creatureBackendOID, _backendName(index))
    ; REV-145: the _creatureVictimSexOID/_femaleOnlyOID legs are RETIRED with
    ; their rows (the SS-C fold); the _ambientSexOID dropdown replaces them.
    ElseIf option == _playerTargetOID   ; S467 Ask level
        _SetPlayerTargetLevel(index)
        SetMenuOptionValue(_playerTargetOID, _PlayerTargetLevelName(_PlayerTargetLevel()))
    ElseIf option == _ambientSexOID
        If index >= 0   ; S544: -1 = the list was closed without a choice
            _gSet("bi.pair", "SNBaka.Pair", index, 14, 1)
            SetMenuOptionValue(_ambientSexOID, DeDService.PairName(Main._Pair()))
        EndIf
    ElseIf option == _creatureVictimSexOID && option != -1   ; S544
        If index >= 0
            _gSet("cr.victims", "SNBaka.CreatureVictims", index, 2, 0)
            SetMenuOptionValue(_creatureVictimSexOID, _whoNames()[_gInt("SNBaka.CreatureVictims", 2, 0)])
        EndIf
    ElseIf option == _stPairOID && option != -1
        If index >= 0
            _gSet("st.pair", "SNBaka.ST.Pair", index, 14, 0)
            SetMenuOptionValue(_stPairOID, DeDService.PairName(SNBaka_SlaveTatsModule.PairSetting()))
        EndIf
    ElseIf option == _stPlayerTargetOID && option != -1
        If index >= 0
            _SetPlayerTargetLevel(index)
            SetMenuOptionValue(_stPlayerTargetOID, _PlayerTargetLevelName(_PlayerTargetLevel()))
        EndIf
    ElseIf option == _downActsOID   ; S528
        _SetDownActsLevel(index)
        SetMenuOptionValue(_downActsOID, _downActsNames()[_downActsLevel()])
    ElseIf option == _compPairsOID   ; S522
        _SetCompPairLevel(index)
        SetMenuOptionValue(_compPairsOID, _compPairNames()[_compPairLevel()])
    ElseIf option == _gsGenderPolicyOID
        If index >= 0   ; S544: the GS gates read both keys fresh on every check, so this is live
            _gSet("gs.who", "GSAnim.Who", index, 2, 1)
            SetMenuOptionValue(_gsGenderPolicyOID, _whoNames()[_gInt("GSAnim.Who", 2, 1)])
        EndIf
    ElseIf option == _gsMenPosesOID && option != -1   ; S544
        If index >= 0
            _gSet("gs.menposes", "GSAnim.MenPoses", index, 1, 0)
            SetMenuOptionValue(_gsMenPosesOID, _menPosesNames()[_gInt("GSAnim.MenPoses", 1, 0)])
        EndIf
    ; [REV-178 L3] the twelve selection writes (Method + the Subject/Target
    ; POOLS; method clamped 0-1, subject 0-2, target 0-3); every key is read
    ; live at every draw. A Target Pool = "Player Only" (1) AUTO-ACTIVATES
    ; that module's player-target toggle (Baka: SNBaka.PlayerTargetPolicy
    ; player-keyed; GS: GSAnim.PlayerTargetable None-keyed) -- named
    ; notification, never silent.
    ElseIf option == _mephMethodOID
        If index < 0 || index > 1
            index = 1
        EndIf
        StorageUtil.SetIntValue(None, "SNBaka.MephalaSelectionMethod", index)
        SetMenuOptionValue(_mephMethodOID, _selMethodName(index))
        Debug.Notification("Mephala selection method set - " + _selMethodName(index))
    ElseIf option == _mephSubOID
        If index < 0 || index > 2
            index = 0
        EndIf
        StorageUtil.SetIntValue(None, "SNBaka.MephalaSubject", index)
        SetMenuOptionValue(_mephSubOID, _selSubjectName(index))
        Debug.Notification("Mephala subject pool set - " + _selSubjectName(index))
    ElseIf option == _mephTgtOID
        If index < 0 || index > 3
            index = 0
        EndIf
        StorageUtil.SetIntValue(None, "SNBaka.MephalaTarget", index)
        SetMenuOptionValue(_mephTgtOID, _selTargetName(index))
        Debug.Notification("Mephala target pool set - " + _selTargetName(index))
        If index == 1 && _PlayerTargetLevel() == 0   ; S467: Ask first stays Ask first
            StorageUtil.SetIntValue(Game.GetPlayer(), "SNBaka.PlayerTargetPolicy", 1)
            SetMenuOptionValue(_playerTargetOID, _PlayerTargetLevelName(_PlayerTargetLevel()))
            Debug.Notification("Player targeting enabled (NPCs May Target You)")
        EndIf
    ElseIf option == _molagMethodOID
        If index < 0 || index > 1
            index = 1
        EndIf
        StorageUtil.SetIntValue(None, "SNBaka.MolagBalSelectionMethod", index)
        SetMenuOptionValue(_molagMethodOID, _selMethodName(index))
        Debug.Notification("Molag Bal selection method set - " + _selMethodName(index))
    ElseIf option == _molagSubOID
        If index < 0 || index > 2
            index = 0
        EndIf
        StorageUtil.SetIntValue(None, "SNBaka.MolagBalSubject", index)
        SetMenuOptionValue(_molagSubOID, _selSubjectName(index))
        Debug.Notification("Molag Bal subject pool set - " + _selSubjectName(index))
    ElseIf option == _molagTgtOID
        If index < 0 || index > 3
            index = 0
        EndIf
        StorageUtil.SetIntValue(None, "SNBaka.MolagBalTarget", index)
        SetMenuOptionValue(_molagTgtOID, _selTargetName(index))
        Debug.Notification("Molag Bal target pool set - " + _selTargetName(index))
        If index == 1 && _PlayerTargetLevel() == 0   ; S467: Ask first stays Ask first
            StorageUtil.SetIntValue(Game.GetPlayer(), "SNBaka.PlayerTargetPolicy", 1)
            SetMenuOptionValue(_playerTargetOID, _PlayerTargetLevelName(_PlayerTargetLevel()))
            Debug.Notification("Player targeting enabled (NPCs May Target You)")
        EndIf
    ElseIf option == _sangMethodOID
        If index < 0 || index > 1
            index = 1
        EndIf
        StorageUtil.SetIntValue(None, "GSAnim.SanguineSelectionMethod", index)
        SetMenuOptionValue(_sangMethodOID, _selMethodName(index))
        Debug.Notification("Sanguine selection method set - " + _selMethodName(index))
    ElseIf option == _sangSubOID
        If index < 0 || index > 2
            index = 0
        EndIf
        StorageUtil.SetIntValue(None, "GSAnim.SanguineSubject", index)
        SetMenuOptionValue(_sangSubOID, _selSubjectName(index))
        Debug.Notification("Sanguine subject pool set - " + _selSubjectName(index))
    ElseIf option == _sangTgtOID
        If index < 0 || index > 3
            index = 0
        EndIf
        StorageUtil.SetIntValue(None, "GSAnim.SanguineTarget", index)
        SetMenuOptionValue(_sangTgtOID, _selTargetName(index))
        Debug.Notification("Sanguine target pool set - " + _selTargetName(index))
        If index == 1
            StorageUtil.SetIntValue(None, "GSAnim.PlayerTargetable", 1)
            SetToggleOptionValue(_gsPlayerTgtOID, True)
            Debug.Notification("Player targeting enabled (Player can be targeted)")
        EndIf
    ElseIf option == _sheoMethodOID
        If index < 0 || index > 1
            index = 0
        EndIf
        StorageUtil.SetIntValue(None, "GSAnim.SheogorathSelectionMethod", index)
        SetMenuOptionValue(_sheoMethodOID, _selMethodName(index))
        Debug.Notification("Sheogorath selection method set - " + _selMethodName(index))
    ElseIf option == _sheoSubOID
        If index < 0 || index > 2
            index = 0
        EndIf
        StorageUtil.SetIntValue(None, "GSAnim.SheogorathSubject", index)
        SetMenuOptionValue(_sheoSubOID, _selSubjectName(index))
        Debug.Notification("Sheogorath subject pool set - " + _selSubjectName(index))
    ElseIf option == _sheoTgtOID
        If index < 0 || index > 3
            index = 0
        EndIf
        StorageUtil.SetIntValue(None, "GSAnim.SheogorathTarget", index)
        SetMenuOptionValue(_sheoTgtOID, _selTargetName(index))
        Debug.Notification("Sheogorath target pool set - " + _selTargetName(index))
        If index == 1
            StorageUtil.SetIntValue(None, "GSAnim.PlayerTargetable", 1)
            SetToggleOptionValue(_gsPlayerTgtOID, True)
            Debug.Notification("Player targeting enabled (Player can be targeted)")
        EndIf
    ElseIf option == _execGateOID
        ; REV-93 Task 1 (port): player-keyed StorageUtil write (same pattern as the
        ; SNAcheron.* options; no CK property link). Execute_Execute re-reads it on
        ; every fire.
        _SetExecGateLevel(index)
        SetMenuOptionValue(_execGateOID, _execGateName(index))
    ElseIf option == _sellDestOID && _sellDestOID >= 0   ; S456
        index = _pClamp(index, 2, 0)
        StorageUtil.SetIntValue(None, "SNBaka.SellDest", index)
        SetMenuOptionValue(_sellDestOID, _SellDestNames()[index])
    ElseIf option == _enslaveDestOID && _enslaveDestOID >= 0   ; S456
        index = _pClamp(index, 2, 0)
        StorageUtil.SetIntValue(None, "SNBaka.EnslaveDest", index)
        SetMenuOptionValue(_enslaveDestOID, _EnslaveDestNames()[index])
    EndIf
EndEvent

; S456 (R-SA1): the destination names (drafts, register 142). Index = the stored value.
String[] Function _SellDestNames()
    String[] a = new String[3]
    a[0] = "Slave Auction"
    a[1] = "Simple Slavery++"
    a[2] = "Either, at random"
    Return a
EndFunction

String[] Function _EnslaveDestNames()
    String[] a = new String[3]
    a[0] = "Slave Auction"
    a[1] = "Follower Slavery Mod"
    a[2] = "Either, at random"
    Return a
EndFunction

; REV-93 Task 1 (port of the REV-92 block) - Execute-gate level names (user-ruled
; 2026-10-10; ASCII-only per the runtime-string ASCII rider).
String[] Function _execGateNames()
    String[] a = new String[3]
    a[0] = "Unlimited"
    a[1] = "Companions ask"
    a[2] = "Always ask"
    Return a
EndFunction

String Function _execGateName(Int i)
    If i == 1
        Return "Companions ask"
    ElseIf i == 2
        Return "Always ask"
    EndIf
    Return "Unlimited"
EndFunction

Int Function _ExecGateLevel()
    Actor p = Game.GetPlayer()
    If !p
        p = Game.GetPlayer()
    EndIf
    If !StorageUtil.HasIntValue(p, "SNBaka.ExecuteGateLevel")   ; S519g (the user): never set = Always ask
        Return 2
    EndIf
    Return StorageUtil.GetIntValue(p, "SNBaka.ExecuteGateLevel", 2)
EndFunction

Function _SetExecGateLevel(Int i)
    Actor p = Game.GetPlayer()
    If !p
        p = Game.GetPlayer()
    EndIf
    StorageUtil.SetIntValue(p, "SNBaka.ExecuteGateLevel", i)
    SendModEvent("DeD_ExecGateMirror", "baka", i as Float)   ; S519g: DeD Defeat's copy follows
    Debug.Trace("[DeD_MCM] Execution Action Use set to " + i + " -> sent to DeD Defeat's copy -- S519g")
EndFunction

; ============================================================================
; REV-145: the ambient-target-policy dropdown labels (ruling (c); labels
; USER-AUTHORED, register-cited: baka-daemon.md REV-144 SS-C map verbatim) and
; the 30a policy read for the toggle's displayed state.
; ============================================================================
; S528 "Acts on the Downed" (SNBaka.DownActsMax, 0 = no limit; text DRAFT, register 190)
String[] Function _downActsNames()
    String[] a = new String[5]
    a[0] = "1"
    a[1] = "2"
    a[2] = "3"
    a[3] = "5"
    a[4] = "No limit"
    Return a
EndFunction

Int Function _downActsLevel()
    Int n = StorageUtil.GetIntValue(None, "SNBaka.DownActsMax", 2)
    If n <= 0
        Return 4
    ElseIf n >= 5
        Return 3
    EndIf
    Return n - 1
EndFunction

Function _SetDownActsLevel(Int aiLevel)
    Int n = _pClamp(aiLevel, 4, 1) + 1
    If n == 4
        n = 5
    ElseIf n == 5
        n = 0
    EndIf
    StorageUtil.SetIntValue(None, "SNBaka.DownActsMax", n)
    Debug.Trace("[DeD_MCM] Acts on the Downed = " + _downActsNames()[_downActsLevel()] + " -- S528")
EndFunction

; S522 "Companions on Companions" (SNBaka.CompanionPairs; text DRAFT, register 188)
String[] Function _compPairNames()
    String[] a = new String[3]
    a[0] = "Allowed"
    a[1] = "Affection only"
    a[2] = "Never"
    Return a
EndFunction

Int Function _compPairLevel()
    Return _pClamp(StorageUtil.GetIntValue(None, "SNBaka.CompanionPairs", 0), 2, 0)
EndFunction

Function _SetCompPairLevel(Int aiLevel)
    StorageUtil.SetIntValue(None, "SNBaka.CompanionPairs", _pClamp(aiLevel, 2, 0))
    Debug.Trace("[DeD_MCM] Companions on Companions = " + _compPairNames()[_compPairLevel()] + " -- S522")
EndFunction

; S544: the gender filter's rows. Who with whom = one pairing number, 0-14 (DeDPairing.h has the table); the MCM lists the names.
String[] Function _pairNames()
    String[] a = new String[15]
    Int i = 0
    While i < 15
        a[i] = DeDService.PairName(i)
        i += 1
    EndWhile
    Return a
EndFunction

String[] Function _whoNames()
    String[] a = new String[3]
    a[0] = "Anyone"
    a[1] = "Women"
    a[2] = "Men"
    Return a
EndFunction

String[] Function _menPosesNames()
    String[] a = new String[2]
    a[0] = "Curated"
    a[1] = "All poses"
    Return a
EndFunction

; A module's own gender value; every change is traced (old and new).
Int Function _gInt(String asName, Int aiMax, Int aiDef)
    Return _pClamp(StorageUtil.GetIntValue(None, asName, aiDef), aiMax, aiDef)
EndFunction

Function _gSet(String asKey, String asName, Int aiValue, Int aiMax, Int aiDef)
    Int v = _pClamp(aiValue, aiMax, aiDef)
    Debug.Trace("[DeD] gender: " + asKey + " " + _gInt(asName, aiMax, aiDef) + " -> " + v + " -- S544")
    StorageUtil.SetIntValue(None, asName, v)
EndFunction

; The page's three linked lines (Both / Men / Women) over one number.
String Function _pPair(String asKey, String asLabel, Int aiValue, String asDesc = "")
    String o = "{\"key\":\"" + asKey + "\",\"type\":\"pair\",\"label\":" + _pQ(asLabel) + ",\"value\":\"" + aiValue + "\""
    If asDesc != ""
        o += ",\"desc\":" + _pQ(asDesc)
    EndIf
    Return o + "}"
EndFunction

; S467 Ask level: the row's three places - 0 Off, 1 Ask first, 2 On - over SNBaka.PlayerTargetPolicy 0 / 2 / 1.
Int Function _PlayerTargetLevel()
    Int v = StorageUtil.GetIntValue(Game.GetPlayer(), "SNBaka.PlayerTargetPolicy", 0)
    If v == 2
        Return 1
    ElseIf v == 1
        Return 2
    EndIf
    Return 0
EndFunction

Function _SetPlayerTargetLevel(Int aiLevel)
    Int v = 0
    If aiLevel == 1
        v = 2
    ElseIf aiLevel == 2
        v = 1
    EndIf
    StorageUtil.SetIntValue(Game.GetPlayer(), "SNBaka.PlayerTargetPolicy", v)
    Debug.Trace("[DeD_MCM] NPCs May Target You = " + _PlayerTargetLevelName(aiLevel) + " (policy " + v + ") -- S467")
EndFunction

String[] Function _PlayerTargetLevelNames()
    String[] n = new String[3]
    n[0] = "Off"
    n[1] = "Ask first"
    n[2] = "On"
    Return n
EndFunction

String Function _PlayerTargetLevelName(Int aiLevel)
    Return _PlayerTargetLevelNames()[_pClamp(aiLevel, 2, 0)]
EndFunction

; Entry-30a DRAFT label read: the central player-target policy's live state.
Bool Function _PlayerTargetPolicyOn()
    Actor p = Game.GetPlayer()
    If !p
        Return False
    EndIf
    Return StorageUtil.GetIntValue(p, "SNBaka.PlayerTargetPolicy", 0) == 1
EndFunction

String[] Function _targetSexNames()
    String[] a = new String[3]
    a[0] = "Both"
    a[1] = "Female only"
    a[2] = "Male only"
    Return a
EndFunction

String Function _targetSexName(Int i)
    If i == 1
        Return "Female only"
    ElseIf i == 2
        Return "Male only"
    EndIf
    Return "Both"
EndFunction

; Creature victim sex uses the SAME scheme as the general Target Sex: 0 = Both, 1 = Female, 2 = Male.
; (No "None" option — that only ever disabled the whole feature and was the reason creatures never
;  escalated by default.)
String[] Function _victimSexNames()
    Return _targetSexNames()
EndFunction

String Function _victimSexName(Int i)
    Return _targetSexName(i)
EndFunction

; S453: the struggle game (SNBaka.StruggleMode)
String[] Function _struggleModeNames()
    String[] a = new String[5]
    a[0] = "Auto"
    a[1] = "Flash game"
    a[2] = "Button mash"
    a[3] = "Off"   ; S529
    a[4] = "Lazy Escape"   ; S530
    Return a
EndFunction

String Function _struggleModeName(Int i)
    String[] a = _struggleModeNames()
    If i < 0 || i >= a.Length
        i = 0
    EndIf
    Return a[i]
EndFunction

Int Function _StruggleModeIndex()
    Int m = StorageUtil.GetIntValue(None, "SNBaka.StruggleMode", 0)
    If m < 0 || m > 4
        m = 0
    EndIf
    Return m
EndFunction

; S529: Off also hides the bound bar of DeD Defeat (its own switch there; DeDDowned.dll listens)
Function _StruggleModeSet(Int aiMode, String asFrom)
    StorageUtil.SetIntValue(None, "SNBaka.StruggleMode", aiMode)
    If aiMode == 3
        Game.GetPlayer().SendModEvent("DeD_StruggleGame", "off", 0.0)
    ElseIf aiMode == 4   ; S530
        Game.GetPlayer().SendModEvent("DeD_StruggleGame", "lazy", 0.0)
    EndIf
    Debug.Trace("[SNBaka] " + asFrom + ": struggle game = " + aiMode + " (3 = off, 4 = Lazy Escape; the bound bar follows both) -- S453 / S529 / S530")
EndFunction

String[] Function _backendNames()
    String[] a = new String[3]
    a[0] = "Auto"
    a[1] = "SexLab"
    a[2] = "OStim"
    Return a
EndFunction

; [REV-174a A35] the UNIFORM selection vocabularies (both modules -- the
; parity table of record, REV-174a_A35_PARITY.md).
; Subject: 0 Random / 1 Companions Only / 2 Arousal Based (NEW; legacy 2 RP
; and 3 Bio Led retired subject-side -- RP/Bio Led are target-side now).
; Target: 0 Random / 1 Bio Led (NEW -- moved from Baka subject, A36/D2) /
; 2 Relationship Priority / 3 Player Only / 4 Companions Only /
; 5 Non-Companion NPCs Only ("Companions & Player" RETIRED per A34d -- the
; per-module player-target toggle governs the player everywhere).
; [REV-174a A46] "Wide" (v21 slot 3) RETIRED pre-ship: it did not fit the
; built mechanisms nor the composed desc templates (every template ends
; subject -> action -> TARGET), and every action is already for the room via
; the direct-narration lane (audience nearby_npcs). No shipped text to retire.
String[] Function _selSubjectNames()
    ; [REV-178 L3] subject vocabulary reworked: the SUBJECT POOL (OR6: no
    ; arousal-qualified pool anywhere -- arousal rides the pack as a fact).
    ; 0 Everyone / 1 Companions Only / 2 Non-Companion NPCs Only.
    String[] s = New String[3]
    s[0] = "Everyone"
    s[1] = "Companions Only"
    s[2] = "Non-Companion NPCs Only"
    Return s
EndFunction

String[] Function _selTargetNames()
    ; [REV-178 L3] target vocabulary reworked (the TARGET POOL): Bio Led +
    ; Relationship Priority RETIRED as options (OR1 funeral: RP subsumed --
    ; relationship glosses ride every pack; Bio Led = the Narrative target
    ; behavior, needs no option). OR6: NO High Arousal anywhere.
    ; 0 Everyone / 1 Player Only / 2 Companions Only / 3 Non-Companion NPCs Only.
    String[] s = New String[4]
    s[0] = "Everyone"
    s[1] = "Player Only"
    s[2] = "Companions Only"
    s[3] = "Non-Companion NPCs Only"
    Return s
EndFunction

String[] Function _selMethodNames()
    ; [REV-178 L3] the SELECTION METHOD dropdown (sits ABOVE the pools; R1
    ; defaults: Narrative for all modes except Sheogorath = Random).
    ; 0 Random / 1 Narrative Selection.
    String[] s = New String[2]
    s[0] = "Random"
    s[1] = "Narrative Selection"
    Return s
EndFunction

String Function _selSubjectName(Int i)
    If i == 1
        Return "Companions Only"
    ElseIf i == 2
        Return "Non-Companion NPCs Only"
    EndIf
    Return "Everyone"
EndFunction

String Function _selTargetName(Int i)
    If i == 1
        Return "Player Only"
    ElseIf i == 2
        Return "Companions Only"
    ElseIf i == 3
        Return "Non-Companion NPCs Only"
    EndIf
    Return "Everyone"
EndFunction

String Function _selMethodName(Int i)
    If i == 1
        Return "Narrative Selection"
    EndIf
    Return "Random"
EndFunction

; [REV-178 L3 migration] one-time pool-space remap (marker
; SNBaka.MCMDeD.selvocab5, None-keyed; run BEFORE _BuildPages on the v23
; bump): the v22 vocabularies re-mean into the REV-178 pool space --
; silent re-meaning is a doctrine violation, so stored values are
; translated, named, once. Subject: 2 (Arousal Based) -> 0 Everyone
; (arousal is a pack fact now, never a pool filter -- OR6; sentinel'd).
; Target: 1 Bio Led -> 0 Everyone (the Narrative target behavior; OR1
; funeral), 2 RP -> 0 Everyone (retired, glosses ride the pack), 
; 3 Player Only -> 1, 4 Companions Only -> 2, 5 Non-Companion -> 3.
Function _SelVocabMigrate5()
    If StorageUtil.GetIntValue(None, "SNBaka.MCMDeD.selvocab5", 0) == 1
        Return
    EndIf
    StorageUtil.SetIntValue(None, "SNBaka.MCMDeD.selvocab5", 1)
    String[] sKeys = new String[4]
    sKeys[0] = "SNBaka.MephalaSubject"
    sKeys[1] = "SNBaka.MolagBalSubject"
    sKeys[2] = "GSAnim.SanguineSubject"
    sKeys[3] = "GSAnim.SheogorathSubject"
    Int i = 0
    While i < 4
        Int v = StorageUtil.GetIntValue(None, sKeys[i], 0)
        If v == 2
            StorageUtil.SetIntValue(None, sKeys[i], 0)
            Debug.Trace("[SNBaka] selection vocab migration: subject key " + sKeys[i] + " 2 (Arousal Based) -> 0 (Everyone; arousal is a pack fact under OR6, never a pool filter) -- REV-178")
        EndIf
        i += 1
    EndWhile
    String[] tKeys = new String[4]
    tKeys[0] = "SNBaka.MephalaTarget"
    tKeys[1] = "SNBaka.MolagBalTarget"
    tKeys[2] = "GSAnim.SanguineTarget"
    tKeys[3] = "GSAnim.SheogorathTarget"
    Int[] tMap = new Int[6]
    tMap[0] = 0
    tMap[1] = 0
    tMap[2] = 0
    tMap[3] = 1
    tMap[4] = 2
    tMap[5] = 3
    i = 0
    While i < 4
        Int v2 = StorageUtil.GetIntValue(None, tKeys[i], 0)
        If v2 > 0
            Int nV = tMap[v2]
            StorageUtil.SetIntValue(None, tKeys[i], nV)
            Debug.Trace("[SNBaka] selection vocab migration: target key " + tKeys[i] + " " + v2 + " -> " + nV + " (pool space rework; Bio Led/RP retired per OR1, Player Only renumbered to 1) -- REV-178")
        EndIf
        i += 1
    EndWhile
EndFunction

; [REV-174a A35 migration] one-time vocab remap (marker SNBaka.MCMDeD.selvocab3,
; None-keyed; run BEFORE _BuildPages on the v21 bump): the stored values' MEANINGS
; changed, and silent re-meaning is a doctrine violation -- so legacy values are
; translated, named, once. Subject 2 (RP) / 3 (Bio Led) -> 0 Random (their new
; home is Target Selection; sentinel'd, the user re-picks). Target: 1->2, 2->4,
; 3->5, 4->5, 5->6.
Function _SelVocabMigrate3()
    If StorageUtil.GetIntValue(None, "SNBaka.MCMDeD.selvocab3", 0) == 1
        Return
    EndIf
    StorageUtil.SetIntValue(None, "SNBaka.MCMDeD.selvocab3", 1)
    String[] sKeys = new String[4]
    sKeys[0] = "SNBaka.MephalaSubject"
    sKeys[1] = "SNBaka.MolagBalSubject"
    sKeys[2] = "GSAnim.SanguineSubject"
    sKeys[3] = "GSAnim.SheogorathSubject"
    Int i = 0
    While i < 4
        Int v = StorageUtil.GetIntValue(None, sKeys[i], 0)
        If v == 2 || v == 3
            StorageUtil.SetIntValue(None, sKeys[i], 0)
            Debug.Trace("[SNBaka] selection vocab migration: subject key " + sKeys[i] + " " + v + " -> 0 (Random; RP/Bio Led are target-side options now) -- REV-174a A35")
        EndIf
        i += 1
    EndWhile
    String[] tKeys = new String[4]
    tKeys[0] = "SNBaka.MephalaTarget"
    tKeys[1] = "SNBaka.MolagBalTarget"
    tKeys[2] = "GSAnim.SanguineTarget"
    tKeys[3] = "GSAnim.SheogorathTarget"
    Int[] tMap = new Int[6]
    tMap[0] = 0
    tMap[1] = 2
    tMap[2] = 4
    tMap[3] = 5
    tMap[4] = 5
    tMap[5] = 6
    i = 0
    While i < 4
        Int v2 = StorageUtil.GetIntValue(None, tKeys[i], 0)
        If v2 > 0
            Int nV = tMap[v2]
            StorageUtil.SetIntValue(None, tKeys[i], nV)
            Debug.Trace("[SNBaka] selection vocab migration: target key " + tKeys[i] + " " + v2 + " -> " + nV + " -- REV-174a A35")
        EndIf
        i += 1
    EndWhile
EndFunction

; [REV-174a A46 migration] one-time Wide-retirement remap (marker
; SNBaka.MCMDeD.selvocab4, None-keyed; run BEFORE _BuildPages on the v22
; bump): the v21 7-slot target values are re-read into the 6-slot space --
; 3 (Wide) -> 0 Random (A46 ruling: the option is withdrawn; a saved Wide
; becomes the shipped Random draw, sentinel'd), 4 -> 3, 5 -> 4, 6 -> 5.
; 0/1/2 are unchanged. Runs after selvocab3, so any legacy save passes both
; remaps in order on the same bump.
Function _SelVocabMigrate4()
    If StorageUtil.GetIntValue(None, "SNBaka.MCMDeD.selvocab4", 0) == 1
        Return
    EndIf
    StorageUtil.SetIntValue(None, "SNBaka.MCMDeD.selvocab4", 1)
    String[] tKeys = new String[4]
    tKeys[0] = "SNBaka.MephalaTarget"
    tKeys[1] = "SNBaka.MolagBalTarget"
    tKeys[2] = "GSAnim.SanguineTarget"
    tKeys[3] = "GSAnim.SheogorathTarget"
    Int[] tMap = new Int[7]
    tMap[0] = 0
    tMap[1] = 1
    tMap[2] = 2
    tMap[3] = 0
    tMap[4] = 3
    tMap[5] = 4
    tMap[6] = 5
    Int i = 0
    While i < 4
        Int v = StorageUtil.GetIntValue(None, tKeys[i], 0)
        If v > 2
            Int nV = tMap[v]
            StorageUtil.SetIntValue(None, tKeys[i], nV)
            Debug.Trace("[SNBaka] selection vocab migration (A46 Wide retirement): target key " + tKeys[i] + " " + v + " -> " + nV + " (3=Wide->Random per A46; 4/5/6 renumbered) -- REV-174a")
        EndIf
        i += 1
    EndWhile
EndFunction

String Function _backendName(Int i)
    If i == 1
        Return "SexLab"
    ElseIf i == 2
        Return "OStim"
    EndIf
    Return "Auto"
EndFunction

Event OnOptionSliderOpen(Int option)
    If option == _hugDurOID
        SetSliderDialogStartValue(Main.fHugLoopDuration)
        SetSliderDialogDefaultValue(8.0)
        SetSliderDialogRange(2.0, 30.0)
        SetSliderDialogInterval(1.0)
    ElseIf option == _molestDurOID
        SetSliderDialogStartValue(Main.fMolestLoopDuration)
        SetSliderDialogDefaultValue(8.0)
        SetSliderDialogRange(2.0, 30.0)
        SetSliderDialogInterval(1.0)
    ElseIf option == _kissDurOID
        SetSliderDialogStartValue(Main.fKissLoopDuration)
        SetSliderDialogDefaultValue(6.0)
        SetSliderDialogRange(2.0, 20.0)
        SetSliderDialogInterval(1.0)
    ElseIf option == _touchDurOID
        SetSliderDialogStartValue(Main.fTouchLoopDuration)
        SetSliderDialogDefaultValue(6.0)
        SetSliderDialogRange(2.0, 20.0)
        SetSliderDialogInterval(1.0)
    ElseIf option == _stageDurOID
        SetSliderDialogStartValue(Main.fSequenceStageTimer)
        SetSliderDialogDefaultValue(4.0)
        SetSliderDialogRange(1.0, 15.0)
        SetSliderDialogInterval(0.5)
    ElseIf option == _cooldownOID
        SetSliderDialogStartValue(Main.fNPCGlobalCooldown)
        SetSliderDialogDefaultValue(20.0)   ; S522: the script's own default
        SetSliderDialogRange(0.0, 120.0)
        SetSliderDialogInterval(5.0)
    ElseIf option == _stAmbientPctOID
        ; REV-156: user-ruled default 35 -- the chance each daemon-tick
        ; ambient exposure pass fires a visible-tattoo reaction cue.
        SetSliderDialogStartValue(StorageUtil.GetIntValue(Game.GetPlayer(), "SNBaka.ST.AmbientPct", 35) as Float)
        SetSliderDialogDefaultValue(35.0)
        SetSliderDialogRange(0.0, 100.0)
        SetSliderDialogInterval(5.0)
    ElseIf option == _fhuNoticeOID
        ; REV-154: planner default 30 -- the percent-of-max floor for ambient
        ; bystander reactions (curious stares / suggestive comments).
        SetSliderDialogStartValue(_S457I("DeD.FHU.NoticeBand", 30) as Float)
        SetSliderDialogDefaultValue(60.0)
        SetSliderDialogRange(5.0, 95.0)
        SetSliderDialogInterval(5.0)
    ElseIf option == _fhuHeavyOID
        ; REV-154: planner default 60 -- the percent-of-max escalation floor
        ; (scandalized whispers).
        SetSliderDialogStartValue(_S457I("DeD.FHU.HeavyBand", 60) as Float)
        SetSliderDialogDefaultValue(60.0)
        SetSliderDialogRange(10.0, 100.0)
        SetSliderDialogInterval(5.0)
    ; REV-159 5.2: the four mode-cadence sliders (user-ruled range 15s-240s;
    ; defaults = each arbiter's historic cadence).
    ElseIf option == _mephCadOID
        SetSliderDialogStartValue(StorageUtil.GetFloatValue(None, "SNBaka.MephalaCadence", 60.0))
        SetSliderDialogDefaultValue(60.0)   ; S458: every Daedric mode defaults to 60 s (user)
        SetSliderDialogRange(15.0, 240.0)
        SetSliderDialogInterval(5.0)
    ElseIf option == _molagCadOID
        SetSliderDialogStartValue(StorageUtil.GetFloatValue(None, "SNBaka.MolagBalCadence", 60.0))
        SetSliderDialogDefaultValue(60.0)   ; S458: every Daedric mode defaults to 60 s (user)
        SetSliderDialogRange(15.0, 240.0)
        SetSliderDialogInterval(5.0)
    ElseIf option == _sangCadOID
        SetSliderDialogStartValue(StorageUtil.GetFloatValue(None, "GSAnim.NudgeInterval", 60.0))
        SetSliderDialogDefaultValue(60.0)   ; S458: every Daedric mode defaults to 60 s (user)
        SetSliderDialogRange(15.0, 240.0)
        SetSliderDialogInterval(5.0)
    ElseIf option == _sheoCadOID
        SetSliderDialogStartValue(StorageUtil.GetFloatValue(None, "GSAnim.T3Interval", 60.0))
        SetSliderDialogDefaultValue(60.0)   ; S458: every Daedric mode defaults to 60 s (user)
        SetSliderDialogRange(15.0, 240.0)
        SetSliderDialogInterval(5.0)
    ; REV-161 4.4: the three ambient cadence sliders (15s-240s for the two
    ; 60s-cadence modules; 60s-1800s for the tattoo observation floor; defaults
    ; = each module's historic cadence -- defaults unchanged).
    ElseIf option == _fhuAmbCadOID
        SetSliderDialogStartValue(StorageUtil.GetFloatValue(None, "SNBaka.FHUAmbientCadence", 300.0))
        SetSliderDialogDefaultValue(300.0)    ; S499b (was 60, range 15-240)
        SetSliderDialogRange(60.0, 900.0)
        SetSliderDialogInterval(15.0)
    ElseIf option == _cumAmbCadOID
        SetSliderDialogStartValue(StorageUtil.GetFloatValue(None, "SNBaka.CumAmbientCadence", 240.0))
        SetSliderDialogDefaultValue(240.0)    ; S499b (was 60, range 15-240)
        SetSliderDialogRange(60.0, 600.0)
        SetSliderDialogInterval(15.0)
    ElseIf option == _cumLifeOID
        SetSliderDialogStartValue(StorageUtil.GetFloatValue(None, "SNBaka.CumLifetimeMin", 10.0))
        SetSliderDialogDefaultValue(10.0)
        SetSliderDialogRange(1.0, 60.0)
        SetSliderDialogInterval(1.0)
    ElseIf option == _stAmbFloorOID
        SetSliderDialogStartValue(StorageUtil.GetFloatValue(Game.GetPlayer(), "SNBaka.ST.AmbientFloor", 600.0))
        SetSliderDialogDefaultValue(600.0)
        SetSliderDialogRange(60.0, 1800.0)
        SetSliderDialogInterval(30.0)
    ElseIf option == _struggleLevelOID   ; S453
        SetSliderDialogStartValue(StorageUtil.GetFloatValue(None, "SNBaka.StruggleLevelScale", 100.0))
        SetSliderDialogDefaultValue(100.0)
        SetSliderDialogRange(0.0, 200.0)
        SetSliderDialogInterval(10.0)
    ElseIf option == _resistDifficultyOID
        SetSliderDialogStartValue(Main.fResistDifficulty)
        SetSliderDialogDefaultValue(70.0)
        SetSliderDialogRange(10.0, 95.0)
        SetSliderDialogInterval(5.0)
    ElseIf option == _npcEscapeChanceOID
        SetSliderDialogStartValue(Main.fNPCEscapeChance)
        SetSliderDialogDefaultValue(35.0)
        SetSliderDialogRange(0.0, 100.0)
        SetSliderDialogInterval(5.0)
    ElseIf option == _npcStageTimeOID
        SetSliderDialogStartValue(Main.fNPCStageTime)
        SetSliderDialogDefaultValue(5.0)
        SetSliderDialogRange(1.0, 15.0)
        SetSliderDialogInterval(0.5)
    ElseIf option == _escapeGraceOID
        SetSliderDialogStartValue(Main.fEscapeGraceDuration)
        SetSliderDialogDefaultValue(4.0)
        SetSliderDialogRange(0.0, 30.0)
        SetSliderDialogInterval(1.0)
    ElseIf option == _slaveryDistOID
        SetSliderDialogStartValue(Main.fSlaveryPlayerDistance)
        SetSliderDialogDefaultValue(1500.0)
        SetSliderDialogRange(500.0, 6000.0)
        SetSliderDialogInterval(100.0)
    ElseIf option == _tiedHoursOID
        SetSliderDialogStartValue(Main.fTiedHours)
        SetSliderDialogDefaultValue(12.0)
        SetSliderDialogRange(1.0, 72.0)
        SetSliderDialogInterval(1.0)
    ElseIf option == _escalationWindowOID
        SetSliderDialogStartValue(Main.fEscalationWindow)
        SetSliderDialogDefaultValue(20.0)
        SetSliderDialogRange(5.0, 60.0)
        SetSliderDialogInterval(5.0)
    ElseIf option == _escalationDifficultyOID
        SetSliderDialogStartValue(Main.fEscalationDifficulty)
        SetSliderDialogDefaultValue(70.0)
        SetSliderDialogRange(10.0, 95.0)
        SetSliderDialogInterval(5.0)
    ElseIf option == _spankTatIntensityOID
        SetSliderDialogStartValue(Main.SpankTatIntensity as Float)
        SetSliderDialogDefaultValue(2.0)
        SetSliderDialogRange(1.0, 10.0)
        SetSliderDialogInterval(1.0)
    ElseIf option == _spankHealFactorOID
        SetSliderDialogStartValue(Main.SpankHealFactor as Float)
        SetSliderDialogDefaultValue(2.0)
        SetSliderDialogRange(1.0, 10.0)
        SetSliderDialogInterval(1.0)
    ElseIf option == _exprIntensityOID
        SetSliderDialogStartValue(Main.fExpressionIntensity)
        SetSliderDialogDefaultValue(0.5)
        SetSliderDialogRange(0.0, 1.0)
        SetSliderDialogInterval(0.05)
    ElseIf option == _creatureSuccessOID
        SetSliderDialogStartValue(Main.iCreatureSuccessPct as Float)
        SetSliderDialogDefaultValue(50.0)
        SetSliderDialogRange(0.0, 100.0)
        SetSliderDialogInterval(5.0)
    ElseIf option == _creatureHitChanceOID
        SetSliderDialogStartValue(Main.iCreatureHitEngageChance as Float)
        SetSliderDialogDefaultValue(25.0)
        SetSliderDialogRange(0.0, 100.0)
        SetSliderDialogInterval(5.0)
    ElseIf option == _creatureStruggleDurOID
        SetSliderDialogStartValue(Main.fCreatureStruggleDuration)
        SetSliderDialogDefaultValue(20.0)
        SetSliderDialogRange(5.0, 40.0)
        SetSliderDialogInterval(1.0)
    ElseIf option == _creatureGraceOID
        SetSliderDialogStartValue(Main.fPostDefeatGraceDuration)
        SetSliderDialogDefaultValue(100.0)
        SetSliderDialogRange(0.0, 300.0)
        SetSliderDialogInterval(10.0)
    ElseIf option == _creatureGroupSizeOID
        SetSliderDialogStartValue(Main.iCreatureGroupMaxSize as Float)
        SetSliderDialogDefaultValue(3.0)
        SetSliderDialogRange(1.0, 3.0)
        SetSliderDialogInterval(1.0)
    ElseIf option == _humanHitChanceOID
        SetSliderDialogStartValue(Main.iHumanHitEngageChance as Float)
        SetSliderDialogDefaultValue(25.0)
        SetSliderDialogRange(0.0, 100.0)
        SetSliderDialogInterval(5.0)
    ; [REV-174a A36c] the Target Link Weight slider legs REMOVED with the row
    ; (RP is prompt-side; no mechanical two-tier draws remain to weight).
    EndIf
EndEvent

Event OnOptionSliderAccept(Int option, Float value)
    If option == _hugDurOID
        Main.fHugLoopDuration = value
        SetSliderOptionValue(_hugDurOID, value, "{0}s")
    ElseIf option == _molestDurOID
        Main.fMolestLoopDuration = value
        SetSliderOptionValue(_molestDurOID, value, "{0}s")
    ElseIf option == _kissDurOID
        Main.fKissLoopDuration = value
        SetSliderOptionValue(_kissDurOID, value, "{0}s")
    ElseIf option == _touchDurOID
        Main.fTouchLoopDuration = value
        SetSliderOptionValue(_touchDurOID, value, "{0}s")
    ElseIf option == _stageDurOID
        Main.fSequenceStageTimer = value
        SetSliderOptionValue(_stageDurOID, value, "{0}s")
    ElseIf option == _cooldownOID
        Main.fNPCGlobalCooldown = value
        SetSliderOptionValue(_cooldownOID, value, "{0}s")
    ElseIf option == _fhuNoticeOID
        ; REV-154: read live at every poll tick -- no re-arm needed.
        _S457Set("DeD.FHU.NoticeBand", value as Int, "fhu|noticeband")
        SetSliderOptionValue(_fhuNoticeOID, value, "{0}%")
    ElseIf option == _stAmbientPctOID
        ; REV-156: read live at every daemon tick -- no re-arm needed.
        StorageUtil.SetIntValue(Game.GetPlayer(), "SNBaka.ST.AmbientPct", value as Int)
        SetSliderOptionValue(_stAmbientPctOID, value, "{0}%")
    ElseIf option == _fhuHeavyOID
        _S457Set("DeD.FHU.HeavyBand", value as Int, "fhu|heavyband")
        SetSliderOptionValue(_fhuHeavyOID, value, "{0}%")
    ; REV-159 5.2: the cadence keys are read live at every daemon arm/tick and
    ; every muse/T3 gate (no re-arm needed).
    ElseIf option == _mephCadOID
        StorageUtil.SetFloatValue(None, "SNBaka.MephalaCadence", value)
        SetSliderOptionValue(_mephCadOID, value, "{0}s")
    ElseIf option == _molagCadOID
        StorageUtil.SetFloatValue(None, "SNBaka.MolagBalCadence", value)
        SetSliderOptionValue(_molagCadOID, value, "{0}s")
    ElseIf option == _sangCadOID
        StorageUtil.SetFloatValue(None, "GSAnim.NudgeInterval", value)
        SetSliderOptionValue(_sangCadOID, value, "{0}s")
    ElseIf option == _sheoCadOID
        StorageUtil.SetFloatValue(None, "GSAnim.T3Interval", value)
        SetSliderOptionValue(_sheoCadOID, value, "{0}s")
    ; [REV-174a A36c] the link-weight accept leg REMOVED with the slider.
    ; REV-161 4.4: the three ambient cadence writes. FHU + Tattoo keys are
    ; read live at every pass (no re-arm needed); the Cum rule is re-armed
    ; live (RemoveTimerRule + AddTimerRule with the new cadence, the same
    ; key-deduped idempotent shape the module's own re-arm uses) -- guarded
    ; so an absent/off module never gets spuriously armed from the MCM.
    ElseIf option == _fhuAmbCadOID
        StorageUtil.SetFloatValue(None, "SNBaka.FHUAmbientCadence", value)
        SetSliderOptionValue(_fhuAmbCadOID, value, "{0}s")
    ElseIf option == _cumAmbCadOID
        StorageUtil.SetFloatValue(None, "SNBaka.CumAmbientCadence", value)
        If _CumOn() && _S457B("DeD.Cum.Detection", 1)
            _S457Notify("cum|cadence")    ; S365 leg 2: the module's one arm site
            Debug.Trace("[SNBaka] MCM: cum ambient rule re-armed at " + value + "s cadence (REV-161 4.4)")
        EndIf
        SetSliderOptionValue(_cumAmbCadOID, value, "{0}s")
    ElseIf option == _cumLifeOID
        StorageUtil.SetFloatValue(None, "SNBaka.CumLifetimeMin", value)
        If _CumOn() && _S457B("DeD.Cum.Detection", 1)
            _S457Notify("cum|cadence")
        EndIf
        Debug.Trace("[SNBaka] MCM: cum lasts " + value + " min (S365 leg 2)")
        SetSliderOptionValue(_cumLifeOID, value, "{0} min")
    ElseIf option == _stAmbFloorOID
        StorageUtil.SetFloatValue(Game.GetPlayer(), "SNBaka.ST.AmbientFloor", value)
        SetSliderOptionValue(_stAmbFloorOID, value, "{0}s")
    ElseIf option == _struggleLevelOID   ; S453
        StorageUtil.SetFloatValue(None, "SNBaka.StruggleLevelScale", value)
        SetSliderOptionValue(_struggleLevelOID, value, "{0}%")
        Debug.Trace("[SNBaka] MCM: struggle level scaling = " + value + "% -- S453")
    ElseIf option == _resistDifficultyOID
        Main.fResistDifficulty = value
        SetSliderOptionValue(_resistDifficultyOID, value, "{0}%")
    ElseIf option == _npcEscapeChanceOID
        Main.fNPCEscapeChance = value
        SetSliderOptionValue(_npcEscapeChanceOID, value, "{0}%")
    ElseIf option == _npcStageTimeOID
        Main.fNPCStageTime = value
        SetSliderOptionValue(_npcStageTimeOID, value, "{0}s")
    ElseIf option == _escapeGraceOID
        Main.fEscapeGraceDuration = value
        ; StorageUtil mirror: the Acheron bridge applies the same grace after its get-up key QTE win,
        ; and (no hard script reference between the mods, by design) reads this shared key instead.
        StorageUtil.SetFloatValue(Game.GetPlayer(), "SNBaka.EscapeGraceDuration", value)
        SetSliderOptionValue(_escapeGraceOID, value, "{0}s")
    ElseIf option == _slaveryDistOID
        Main.fSlaveryPlayerDistance = value
        SetSliderOptionValue(_slaveryDistOID, value, "{0}")
    ElseIf option == _tiedHoursOID
        Main.fTiedHours = value
        SetSliderOptionValue(_tiedHoursOID, value, "{0} h")
    ElseIf option == _escalationWindowOID
        Main.fEscalationWindow = value
        SetSliderOptionValue(_escalationWindowOID, value, "{0}s")
    ElseIf option == _escalationDifficultyOID
        Main.fEscalationDifficulty = value
        SetSliderOptionValue(_escalationDifficultyOID, value, "{0}%")
    ElseIf option == _spankTatIntensityOID
        Main.SpankTatIntensity = value as Int
        SetSliderOptionValue(_spankTatIntensityOID, value, "{0}")
    ElseIf option == _spankHealFactorOID
        Main.SpankHealFactor = value as Int
        Main.ApplyFadeSettings()
        SetSliderOptionValue(_spankHealFactorOID, value, "{0} hr")
    ElseIf option == _exprIntensityOID
        Main.fExpressionIntensity = value
        SetSliderOptionValue(_exprIntensityOID, value, "{2}")
    ElseIf option == _creatureSuccessOID
        Main.iCreatureSuccessPct = value as Int
        SetSliderOptionValue(_creatureSuccessOID, value, "{0}%")
    ElseIf option == _creatureHitChanceOID
        Main.iCreatureHitEngageChance = value as Int
        SetSliderOptionValue(_creatureHitChanceOID, value, "{0}%")
    ElseIf option == _humanHitChanceOID
        Main.iHumanHitEngageChance = value as Int
        SetSliderOptionValue(_humanHitChanceOID, value, "{0}%")
    ElseIf option == _creatureStruggleDurOID
        Main.fCreatureStruggleDuration = value
        SetSliderOptionValue(_creatureStruggleDurOID, value, "{1}s")
    ElseIf option == _creatureGraceOID
        Main.fPostDefeatGraceDuration = value
        SetSliderOptionValue(_creatureGraceOID, value, "{0}s")
    ElseIf option == _creatureGroupSizeOID
        Main.iCreatureGroupMaxSize = value as Int
        SetSliderOptionValue(_creatureGroupSizeOID, value, "{0}")
    EndIf
EndEvent

Event OnOptionHighlight(Int option)
    If option == _dedOpenKeyOID
        SetInfoText("Opens the DeD menu, the same as casting DeD Interact. Unbound by default.")
        Return
    ElseIf option == _dedSpankKeyOID
        SetInfoText("During a sex scene: spanks your partner (or asks who, with more than one partner). Unbound by default.")
        Return
    ElseIf option == _dedPoseRingKeyOID && _dedPoseRingKeyOID != -1   ; S438
        SetInfoText("Opens the pose ring: pick who, then what kind, then which one. Press the key again to confirm the slice under the cursor; the centre or Escape goes back. Unbound by default.")
        Return
    ElseIf option == _dedBakaWheelKeyOID && _dedBakaWheelKeyOID != -1   ; S487 (draft, register 165)
        SetInfoText("Opens the interaction wheel on whoever you are looking at: pick what kind, then which one. Press the key again to confirm the slice under the cursor; the centre or Escape goes back. Unbound by default.")
        Return
    ElseIf option == _dedDirectorKeyOID && _dedDirectorKeyOID != -1   ; S467 (draft)
        SetInfoText("Opens the DeD menu straight on the Director: pick an action, who does it, who it is done to, and why. Unbound by default.")
        Return
    ElseIf option == _dedOpenUnbindOID || option == _dedSpankUnbindOID || option == _dedPoseRingUnbindOID || option == _dedDirectorUnbindOID || option == _dedBakaWheelUnbindOID   ; S331 placeholder text
        SetInfoText("Clears the key above, so nothing is bound to it.")
        Return
    EndIf
    ; REV-134d (R2, user-ruled 2026-10-21, texts VERBATIM): the Cum-page
    ; descriptions are now TOOLTIPS (SetInfoText, shown on highlight), not
    ; subtext rows (the REV-134c static rows are removed per the ruling).
    If option == _cumDetectOID
        SetInfoText("Enable/disable the SkyrimNet cum detection cues created by this module.")
    ElseIf option == _decalOID
        SetInfoText("Pick the cum decal source for this module to apply and track.")
    ElseIf option == _cumHoldOID    ; S413 drafts
        SetInfoText("Keeps cum decals on for as long as Cum Lasts says, instead of OCum's and SexLab's own timers. Off: their timers decide when the decals go.")
    ElseIf option == _cumDrawOID
        SetInfoText("When OCum is set not to show vaginal and anal finishes on the body, DeD draws them with OCum's decals. Off: OCum's setting decides.")
    ElseIf option == _moreCumOID
        SetInfoText("Adds additional location friendly cum decals on orgasm events.")
    ElseIf option == _cumFollowUpOID
        ; REV-134f: the user's tooltip text, verbatim.
        SetInfoText("Additional direct narration for cum application events")
    ElseIf option == _fhuNarrOID
        ; REV-153: tooltip DRAFT per the user's exchange shape ("a similar
        ; format to the cum detection prompt + optional direct narration
        ; trigger") -- register entry 33, the user's pen.
        SetInfoText("Additional direct narration for inflation cues")
    ElseIf option == _fhuAmbNarrOID
        ; REV-154: tooltip DRAFT (register entry 34, the user's pen).
        SetInfoText("Additional direct narration for ambient bystander cues")
    ElseIf option == _fhuNoticeOID
        ; REV-154: tooltip DRAFT (register entry 34, the user's pen).
        SetInfoText("Bystander reactions start once inflation passes this percent of Fill Her Up's maximum (default 30%).")
    ElseIf option == _fhuHeavyOID
        ; REV-154: tooltip DRAFT (register entry 34, the user's pen).
        SetInfoText("Reactions escalate to scandalized whispers above this percent (default 60%).")
    ElseIf option == _fhuAwareOID
        ; REV-159 3.2(b) (USER-PROVIDED verbatim): the retired three-row subtext
        ; delivered as the tooltip on highlight (SetInfoText pattern).
        SetInfoText("Enable/disable cues and reactions for Fill Her Up Baka")
    ; REV-159 5.1/5.2/5.3: the new mode-narration + cadence + pose-narration
    ; tooltip DRAFTS (register entry 37, the user's pen; the 134f naming
    ; pattern; the pose-narration tooltips use the lean "narration cue"
    ; resolution of the user's {{prompt/trigger}} placeholders).
    ; [REV-174 D3 LEG 4] the mode-narration tooltips REMOVED with the toggles.
    ElseIf option == _mephCadOID
        SetInfoText("Seconds between Mephala Mode action opportunities (default 60s).")
    ElseIf option == _molagCadOID
        SetInfoText("Seconds between Molag Bal Mode action opportunities (default 60s).")
    ; [REV-179 Leg 2] tooltip DRAFT at the user's pen (register Entry 56).
    ElseIf option == _bakaCaseCueOID
        SetInfoText("When on (default), mode action cues end with the model's one-line why-now motive and the witness closing line. Turn off for plain cues: just who did what to whom -- no reasoning line and no closer, in cues and narration alike.")
    ; [REV-179 rider] the Entry-55 item-4 DRAFT GAP closed (SetInfoText owed at
    ; the user's pen since 178e; text DRAFT register Entry 56).
    ElseIf option == _tattooAskOID
        SetInfoText("When on (default), tattoo actions have the model choose the actual design from the packs installed for that body -- a second look at the scene, recent dialogue, and the full list of options. When off, the action's suggested pack and name are validated against your installed packs instead (curated pick, no second look).")
    ; [REV-174e Leg 4] the mode-narration highlight stubs REMOVED with the rows.
    ElseIf option == _sangCadOID
        SetInfoText("Seconds between Sanguine Mode pose opportunities (default 60s).")
    ElseIf option == _sheoCadOID
        SetInfoText("Seconds between Sheogorath Mode pose opportunities (default 60s).")
    ; [REV-179 Leg 2] tooltip DRAFT at the user's pen (register Entry 56).
    ElseIf option == _gsCaseCueOID
        SetInfoText("When on (default), pose and mode cues end with the model's one-line why-now motive and the witness closing line. Turn off for plain cues: just who did what to whom -- no reasoning line and no closer, in cues and narration alike.")
    ; [REV-174d Leg 3.2] "Sanguine Pose Narration" handler RETIRED with the toggle
    ;   (REV-174a D3 lanes-only; key GSAnim.PoseNarrSanguine orphaned, no migration).
    ; [REV-178b Leg 2.1] tooltip DRAFTs for the relabeled pose-reaction toggles
    ;   and the new pose lanes (register DRAFT batch at the user's pen).
    ElseIf option == _poseNarrEmOID
        SetInfoText("Send the reaction cues when autonomous or emergent forces pose an NPC (default on).")
    ElseIf option == _poseNarrPlOID
        SetInfoText("Send the reaction cues when you pose an NPC or gesture for them to stop (default on).")
    ElseIf option == _gsPoseLaneNarrOID
        SetInfoText("Fanned narration reaction lane on emergent and player-initiated pose fires (rotates, never the same lane twice in a row; default on).")
    ElseIf option == _gsPoseLanePSpeechOID || option == _gsPoseLanePThoughtOID
        SetInfoText("Fanned player-speech or player-private-thought reaction lane on emergent and player-initiated pose fires (speech defaults off, private thought on).")
    ; [REV-178 L3] the pool-surface tooltips (register DRAFT batch -- the
    ; user's pen owns final wording; §8.1 class discipline).
    ; [REV-174a A35 -> REV-174d Leg 1] the selection-surface tooltip; Bio Led +
    ;   Relationship Priority now carry the USER-RULED final sentences (dogfood items
    ;   5/6, verify-then-apply: the A35 draft was live on disk, corrected text applied).
    ; [REV-174 A3] Madness + Banded tooltips RETIRED with the toggles.
    ; [REV-174a A36c] the link-weight tooltip RETIRED with the slider.
    ; [REV-178] Bio Led + Relationship Priority option tooltips RETIRED with
    ;   the options (OR1 funeral; Bio Led's ruled tooltip text retires WITH the
    ;   option -- it described a targeting mode that no longer exists).
    ElseIf option == _mephMethodOID || option == _molagMethodOID || option == _sangMethodOID || option == _sheoMethodOID
        SetInfoText("Narrative Selection: the AI reads the scene and each candidate's facts (bio, relationship with you, arousal, mood) and picks the subject that makes the best story. Random: pure chance. (Default: Narrative; Sheogorath defaults to Random.)")
    ElseIf option == _mephSubOID || option == _molagSubOID || option == _sangSubOID || option == _sheoSubOID
        SetInfoText("Choose who can initiate this mode's actions: anyone eligible (default), your companions only, or non-companion NPCs only. The player is never picked as the initiator.")
    ElseIf option == _mephTgtOID || option == _molagTgtOID || option == _sangTgtOID || option == _sheoTgtOID
        SetInfoText("Choose who this mode's actions can happen to: anyone eligible (default), you only (needs this module's player-targeting toggle on, auto-enabled), your companions only, or non-companion NPCs only.")
    ElseIf option == _gsPlayerTgtOID
        SetInfoText("Allow this module's modes to target you (default off). Choosing Player Only under a Target Selection above turns this on automatically.")
    ElseIf option == _gsDebugNotifyOID
        SetInfoText("Show a corner notification when this framework's mode/pose reaction lanes fire (default off; a debugging aid).")
    ElseIf option == _sheoSelOID
        SetInfoText("When on (default), Sheogorath picks perversely fitting poses via the AI. When off, poses are drawn by pure random chance.")
    ; [REV-174 D3 A15] reaction-lane tooltip DRAFTS (register, the user's pen).
    ElseIf option == _reactArbOID || option == _gsReactArbOID
        SetInfoText("When on (default), the AI's REACT pick decides which reaction lanes fire per event; a missing or invalid pick fails open (all enabled lanes). When off, all enabled lanes always fire.")
    ElseIf option == _mephLaneNarrOID || option == _molagLaneNarrOID || option == _gsSangLaneNarrOID || option == _gsSheoLaneNarrOID
        SetInfoText("The narration reaction lane: a visible narration event asking nearby characters to witness and react (default on).")
    ElseIf option == _bakaActLaneNarrOID
        SetInfoText("[DRAFT] The action narration lane: on LLM- or player-initiated interactions, a visible narration event asking nearby characters to witness and react (default on). Daemon/mode fires use the mode-branded lanes instead.")
    ; [REV-184 D4] the public/THOUGHT tooltip block RETIRED with the npc-thought lane ("gone, not off").
    ElseIf option == _mephLanePSpeechOID || option == _molagLanePSpeechOID || option == _gsSangLanePSpeechOID || option == _gsSheoLanePSpeechOID
        SetInfoText("The speech reaction lane: nearby characters may comment out loud (default off).")
    ElseIf option == _bakaActLanePSpeechOID
        SetInfoText("[DRAFT] The action speech lane: nearby characters may comment out loud on LLM- or player-initiated interactions (default off). Daemon/mode fires use the mode-branded lanes instead.")
    ElseIf option == _mephLanePThoughtOID || option == _molagLanePThoughtOID || option == _gsSangLanePThoughtOID || option == _gsSheoLanePThoughtOID
        SetInfoText("The private thought reaction lane: a private inner thought for nearby characters, spoken to no one (default on).")
    ElseIf option == _bakaActLaneIntOID || option == _gsPoseLaneIntOID   ; S331 placeholder
        SetInfoText("When on, the reaction lanes may cut into dialogue or narration that is already playing. Off by default.")
    ElseIf option == _bakaActLanePThoughtOID
        SetInfoText("[DRAFT] The action private-thought lane: inner-thought reactions to LLM- or player-initiated interactions (default on). Daemon/mode fires use the mode-branded lanes instead.")
    ElseIf option == _enabledOID
        SetInfoText("Master switch for all Baka motion interactions.")
    ElseIf option == _slHoldOID   ; S470 draft (register 149)
        SetInfoText("When on (default), for 15 seconds after a Baka action starts, its two actors cannot choose a SkyrimNet_SexLab sex start (or its punish, comfort or undress actions), so a reaction to the action does not open a SexLab request in the middle of it. Turn off if it causes problems. Needs SkyrimNet_SexLab; does nothing without it.")
    ElseIf option == _animatedTearsOID
        SetInfoText("Apply animated 3D tears to female victims during aggressive scenes. Requires Emotional Tears Effect SE (EmoTears4NPCs.esp). Has no effect if that mod is not installed.")
    ElseIf option == _playerTargetOID
        ; REV-150 4.4 (register entry 30a CLOSED at this build): the user's
        ; 2026-10-24 edit pass REMOVED the saves-migration sentence ("Existing
        ; saves started with their old spank-target setting." - Cline's draft,
        ; never the user's; shipped at REV-145 while the entry was open). The
        ; remaining tooltip text is the WORDING OF RECORD (PROJECT_STATE
        ; 170.1 correction; this line is the 30a source-debt payment).
        SetInfoText("When on, NPCs and creatures may choose you as the target of their autonomous actions (the Baka module's single central gate; your own initiations are never blocked). When off, nothing targets you unless you start it. Ask first: they may choose you, and a box asks you before each action starts - Allow, Refuse (you say no, and they hear it), or Refuse silently.")   ; S467: the Ask sentence DRAFT
    ElseIf option == _ambientSexOID
        SetInfoText("Who may start something with whom, by sex: actions people start themselves and the two modes. What you do yourself, what the Director is told, and downs from DeD Defeat are not limited. Actions made for one body keep their own rule.")   ; S544 (DRAFT)
    ElseIf option == _creatureVictimSexOID && option != -1
        SetInfoText("Whom creatures may go for, by the victim's sex.")
    ElseIf option == _gsGenderPolicyOID && option != -1
        SetInfoText("Who the AI and the modes may pose. The poses you pick yourself are never limited.")
    ElseIf option == _gsMenPosesOID && option != -1
        SetInfoText("What men may be posed in by the AI and the modes: curated is the neutral set, all poses opens the whole library. Counts only while men may be posed.")
    ElseIf option == _stPairOID && option != -1
        SetInfoText("Who may mark you with a tattoo by their own choice, by sex. What you do yourself is never limited.")
    ElseIf option == _stPlayerTargetOID && option != -1
        SetInfoText("Whether people may choose to mark you. Off: never unless you start it. Ask first: a box asks you each time. On: they decide.")
    ; REV-146a: the _mephalaOID/_molagBalOID info texts REMOVED with their
    ; toggles (Prisma-only ruling; unbound OIDs never reach this handler).
    ElseIf option == _cooldownOID
        SetInfoText("Minimum real seconds between actions NPCs start on their own. Default 20s.")   ; S522 (DRAFT, register 188)
    ElseIf option == _downActsOID
        SetInfoText("How often the AI may lay hands on the same downed person by its own choice before it has to decide their fate: pins, chokes, gropes, kisses, inspections. Scenes have the same limit, counted apart. Default 2. The AI Action Cooldown applies between them. What you do or direct, Baka's modes and DeD Defeat's encounters are not affected.")
    ElseIf option == _compPairsOID
        SetInfoText("What companions may do to each other on their own (the AI and Baka's modes). Affection only: hugs, kisses and sitting on laps. Never: nothing. What you start or direct, Dirty Talk approaches, helping up and Execute are not affected.")
    ElseIf option == _execGateOID
        SetInfoText("REV-93: how the Execute action may be used. Unlimited = no gate. Companions ask / Always ask = the confirm dialog appears (companion-initiated only, or every time). Player hotkey Execute bypasses this gate. Default: Always ask. Also on DeD Defeat's settings page (the same setting).")
    ElseIf option == _hugDurOID
        SetInfoText("How long BackHug and FrontHug loop phases last.")
    ElseIf option == _molestDurOID
        SetInfoText("How long BackHugMolest loop phase lasts.")
    ElseIf option == _kissDurOID
        SetInfoText("Time held on each stage of kiss animations.")
    ElseIf option == _touchDurOID
        SetInfoText("Duration of single-shot touch animations.")
    ElseIf option == _stageDurOID
        SetInfoText("Seconds per stage in multi-stage sequences (Struggle, ChokeHug, Drunk, etc.).")
    ElseIf option == _resistEnabledOID
        SetInfoText("When enabled, the Flash Games QTE overlay appears during forced animations. Player can fight back using the configured keys.")
    ElseIf option == _resistDifficultyOID
        SetInfoText("How easy it is to escape the main QTE. 70 = default. Higher = easier. Lower = harder.")
    ElseIf option == _struggleModeOID   ; S453 (draft, register 141)
        SetInfoText("Which struggle game you play when someone grabs you or you grab someone. Auto (default): the button mash when you play on a gamepad or in VR, the flash game on keyboard and mouse. Button mash: alternate LT and RT (A and D on the keyboard, the triggers in VR) to break the chain before time runs out. Lazy Escape: the same chain with a single button, one press for each of its four breaks. Off: no bar at all, chance decides. The bound bar of DeD Defeat follows Lazy Escape and Off.")
    ElseIf option == _struggleLevelOID
        SetInfoText("How much a level gap changes a struggle. A stronger opponent makes yours harder (a harder flash game; more presses and a steady pull in the button mash) and an NPC victim's escape less likely; a weaker one makes it easier. 0 = off. Default 100%.")
    ElseIf option == _npcEscapeChanceOID
        SetInfoText("NPC-vs-NPC struggles (no player involved, no QTE): the victim's % chance to break free, auto-rolled. Lower = the attacker wins more often. Default 35%.")
    ElseIf option == _npcStageTimeOID
        SetInfoText("NPC-vs-NPC struggles: how long each animation stage holds before advancing to the next. Default 5s.")
    ElseIf option == _escapeGraceOID
        SetInfoText("Mercy window: at every exit from a struggle or sex scene (won QTE, NPC escape, get-up key, or the scene simply ending), the victim stays untouchable for this many seconds instead of being spawn-killed the frame protection drops. They can still fight and move during it. 0 disables. Default 4s.")
    ElseIf option == _escalationWindowOID
        SetInfoText("FALLBACK ONLY (used when Acheron is not installed): seconds the attacker has to escalate after a QTE defeat. With Acheron, the downed state is owned by the Acheron bridge instead.")
    ElseIf option == _escalationDifficultyOID
        SetInfoText("Difficulty of the second QTE (choke hold) in the fallback defeat window. Same scale as Escape Difficulty.")
    ; REV-145: the _spankPlayerOID/_spankMaleOID highlight legs are RETIRED with
    ; their rows (REV-144 policy + the SS-C fold).
    ElseIf option == _spankFurnitureOID
        SetInfoText("Enable special reactions when the target is using furniture (alchemy lab, forge, etc).")
    ElseIf option == _spankTatIntensityOID
        SetInfoText("How many spanks are needed to advance one mark stage. At 2: 2 spanks = light marks, 4 = medium, 6 = heavy. Men never receive marks.")
    ElseIf option == _spankHealFactorOID
        SetInfoText("In-game hours for each mark stage to heal away. At 2: full marks heal in about 8 in-game hours.")
    ElseIf option == _sellSlaveryOID
        SetInfoText("ON offers the Sell-to-Slavery action (Simple Slavery Plus Plus hand-off; no-ops without SS++). Targets the DEFEATED PLAYER only. OFF removes it from the LLM's menu entirely.")
    ElseIf option == _sellDestOID && _sellDestOID >= 0   ; S456 drafts (register 142)
        SetInfoText("Where a sale of you goes, here and in DeD Defeat. Slave Auction takes you and the companions near you; Simple Slavery++ takes only you.")
    ElseIf option == _enslaveDestOID && _enslaveDestOID >= 0
        SetInfoText("Where a companion taken as a slave goes. Slave Auction: you stay free and can go to the hall to bid for them. Follower Slavery Mod: they get a new master.")
    ElseIf option == _fsmKnowOID && _fsmKnowOID >= 0
        SetInfoText("When a companion is enslaved, sold on or freed through the Follower Slavery Mod, the slave and the owner hear of it, and the slave speaks to you the first time you meet again.")
    ElseIf option == _fsmBioOID && _fsmBioOID >= 0
        SetInfoText("Also asks SkyrimNet to update the slave's and the owner's bios after each change (SkyrimNet's own bio writer; one AI call each).")
    ElseIf option == _followerSlaveryOID
        SetInfoText("ON lets NPCs enslave a DOWNED FOLLOWER via the Follower Slavery Mod - only while the player is downed too or farther than the distance slider. Never targets the player (that's Sell to Slavery). PERMANENT until freed through FSM; default OFF.")
    ElseIf option == _slaveryDistOID
        SetInfoText("Follower Enslavement only fires if the player is at least this far from the downed follower (or downed themselves) - close enough to intervene means it never happens. Default 1500 (~21m).")
    ElseIf option == _tiedHoursOID
        SetInfoText("How many GAME hours a tied prisoner stays bound on the ground. While tied they cannot get up on their own - only Help Up (which cuts them loose) or the bindings lapsing frees them. Default 12 h.")
    ElseIf option == _sexBackendOID
        SetInfoText("Which framework plays escalation sex scenes: Auto (SexLab if present, else OStim), or force one. Neither is required; without one, escalation just narrates.")
    ElseIf option == _sceneHandoffOID   ; S333 placeholder
        SetInfoText("When on (default), scenes go to SkyrimNet-SexLab Integration or OStimNet when installed: they pick the animation, may let you choose it, and run the scene. Off: DeD picks the animation itself.")
    ElseIf option == _expressionsOID
        SetInfoText("Apply facial expressions (fear, pain, etc.) to actors during scenes. Requires MfgFix.")
    ElseIf option == _exprIntensityOID
        SetInfoText("Strength of the facial expressions, 0.0-1.0. Default 0.5.")
    ElseIf option == _creatureEscOID
        SetInfoText("Master switch for creatures forcing themselves on downed/losing humans. On by default: creatures act only when you have scenes installed for them.")
    ElseIf option == _creatureOnPCOID
        SetInfoText("Allow creatures to target the PLAYER (not just NPCs). Requires Creature Escalation to be on.")
    ElseIf option == _creatureCombatOID
        SetInfoText("Allow a creature to STRUGGLE a victim down mid-combat. The creature's sex scene itself still waits until combat is fully over.")
    ElseIf option == _creatureFollowerHitOID
        SetInfoText("A creature's own melee hit on a follower or the player can attempt the struggle directly, mid-combat, without waiting for them to go down first. Player also needs 'Can Target the Player' on. Requires Allow Mid-Combat and Creature Escalation too.")
    ElseIf option == _creatureSceneOID
        SetInfoText("ON: a creature winning its struggle claims the victim in a sex scene (needs matching animations installed). OFF: struggles still happen - read as a beast mauling its prey - but a win just leaves the victim downed; no scene ever starts.")
    ElseIf option == _llmGateOID
        SetInfoText("Before a creature claims a DOWNED victim, ask the SkyrimNet LLM a yes/no ('should this escalation happen right now?'). NO backs that victim off ~30s; any LLM error counts as YES. On-hit mid-combat grapples are not gated (an LLM round-trip is too slow for live melee).")
    ElseIf option == _notifyOID
        SetInfoText("Show this mod's top-left corner messages ('X collapses...', 'What will you do to...', etc.). Turn OFF for a clean HUD - narration, dialogue and log traces are unaffected.")
    ElseIf option == _debugLogOID
        SetInfoText("Write this mod's detailed traces to the Papyrus log. Keep ON while testing/reporting issues (the log is how problems get diagnosed); turn OFF for less script-engine load during normal play.")
    ; REV-145: the _creatureVictimSexOID highlight leg is RETIRED with its row
    ; (the SS-C fold under Ambient Target Policy).
    ElseIf option == _creatureBackendOID
        SetInfoText("Which framework plays creature sex scenes (Auto / SexLab / OStim).")
    ElseIf option == _creatureSuccessOID
        SetInfoText("Chance a creature's struggle succeeds against an NPC, whether or not they're already downed. Default 50%.")
    ElseIf option == _creatureHitChanceOID
        SetInfoText("Chance that a creature's melee hit on a follower attempts the struggle at all (see 'Escalate on Followers Mid-Combat'). Lower this if it triggers too often. Default 25%.")
    ElseIf option == _creatureStruggleDurOID
        SetInfoText("How long the mid-combat struggle animation holds before the outcome is decided. Default 20s.")
    ElseIf option == _creatureGraceOID
        SetInfoText("After a victim loses a struggle, how many seconds creatures leave them alone before reconsidering them - ends early if real combat resumes. Default 100s.")
    ElseIf option == _creatureGroupSizeOID
        SetInfoText("Once a scene is actually starting, look for up to this many creatures of the same kind nearby to join in (2v1/3v1). 1 = always solo. Decided fresh each time, after the outcome is known.")
    ElseIf option == _humanOnHitOID
        SetInfoText("A hostile HUMANOID's melee hit on a follower or the player can attempt a Struggle right there, mid-combat - the humanoid counterpart of the creature option above. Uses the normal Struggle rules on top (QTE for the player, sex filter, 'Player Can Be Target', locks). Default OFF.")
    ElseIf option == _humanHitChanceOID
        SetInfoText("Chance that a hostile humanoid's melee hit attempts the Struggle at all (shares the same 3s per-victim cooldown as the creature version). Lower this if it triggers too often. Default 25%.")
    ElseIf option == _achPrepareOID && _achPrepareOID != -1
        SetInfoText("Before removing Acheron from a running playthrough: gets everyone Acheron has down back up and ends every Acheron pacify. Then save and remove Acheron; DeD Defeat takes over.")
    ElseIf option == _achPacifyReleaseOID && _achPacifyReleaseOID != -1
        SetInfoText("Emergency valve: release every loaded pacified actor that matches the stuck signature (not defeated/bleeding out/dead, not in an active scene, no scene keys set) from Acheron's Pacified list via Acheron.ReleaseActor, and gets everyone Acheron has down back up. See the Papyrus log for who was released.")
    ElseIf option == _stEnabledOID
        SetInfoText("Master switch for the SlaveTats degradation-set module. When off, no event applies any set. The spank-heat marks Baka itself applies are separate and unaffected.")
    ElseIf option == _stSpankOID
        SetInfoText("Apply your chosen degradation set alongside Baka's own spank-heat marks when an actor is spanked. Choose the set in the SlaveTats menu (MCM -> Plugins -> Refresh, then in-game SlaveTats menu). Default ON once a set is chosen.")
    ElseIf option == _stDefeatOID
        SetInfoText("Apply your chosen degradation set when an actor is downed/defeated. Default ON once a set is chosen.")
    ElseIf option == _stEscalOID
        SetInfoText("Apply your chosen degradation set at the escalation handoff (the moment a scene starts). Default OFF. Needs a set chosen in the SlaveTats menu.")
    ElseIf option == _stRefreshOID
        SetInfoText("Rebuild the SlaveTats pack cache from disk. Use after enabling or disabling a tattoo pack in MO2 (MO2 closed, or enabled before launching). Picks up newly visible packs without a game restart.")
    ElseIf option == _stPickOID
        SetInfoText("Open the in-game SlaveTats set picker (choose which degradation set each event applies: spank / defeat / escalation).")
    ElseIf option == _stStatusOID
        SetInfoText("Number of tattoo sections SlaveTats discovered in the last Refresh. Sets are picked in the SlaveTats menu, not typed here.")
    ElseIf option == _stDefaultColorOID
        SetInfoText("Module-wide default color for applied marks (0xRRGGBB). Used when a path doesn't specify a color (LLM actions, event hooks without a per-channel color). The picker's per-pick and per-slot colors override it. 'Pack Default' = no recolor. Click to cycle.")
    ElseIf option == _stRemoveOnReleaseOID
        SetInfoText("Strip the module's degradation marks when a captive is genuinely released (the Release action). Only marks THIS module applied - Baka's own spank heat marks are untouched. Default ON.")
    ElseIf option == _stObserveOID
        ; REV-156: re-pointed to the daemon-tick ambient exposure pass (the
        ; v1 ~4h heartbeat pass is retired). Register entry 35 DRAFT.
        SetInfoText("Master gate for ambient tattoo reaction cues: while a Baka daemon mode is on, every daemon tick rolls a chance for nearby personas to notice any VISIBLE tattoo - covered marks are not reacted to, marks applied by any means are. Default ON.")
    ElseIf option == _stAmbientPctOID
        ; REV-156. Register entry 35 DRAFT.
        SetInfoText("Chance each daemon-tick ambient pass fires a visible-tattoo reaction cue when someone nearby has an exposed mark (default 35%). Failing rolls are silent.")
    ElseIf option == _stAmbientNarrOID
        ; REV-156: the Follow-up Prompt pattern (134f/153/154) applied to the
        ; tattoo ambient cue - the gated second surface. DEFAULT OFF. Register
        ; entry 35 DRAFT.
        SetInfoText("Additional direct narration for ambient tattoo reaction cues (a second prompt surface on top of the mandatory cue). Default OFF.")
    ElseIf option == _qteKeysOID
        ; REV-109 length audit (class (b) split): the WASD / d-pad detail moved
        ; here from the (over-length) value string.
        SetInfoText("Struggle QTE keys: WASD / d-pad. Not configured here - set them in the 'Flash Games' mod's Struggling QTE section.")
    ElseIf option == _stIntroOID
        ; REV-109 length audit (class (b) split): the full sentence moved here
        ; from the (over-length) label.
        SetInfoText("Sets are chosen in the in-game Tattoo Menu; this section only decides WHICH events fire them automatically.")
    EndIf
EndEvent

; REV-74 — default-color palette shared by the MCM cycle and the picker swatches.
Int[] Function _ST_ColorPalette()
    Int[] palette = new Int[9]
    palette[0] = 0x000000      ; sentinel 0 = pack default (stored key value 0)
    palette[1] = 0x1a1a1a      ; Black
    palette[2] = 0x8b1a1a      ; Red
    palette[3] = 0xb01030      ; Crimson
    palette[4] = 0x550a0a      ; Dark Red
    palette[5] = 0x1a1a8b      ; Blue
    palette[6] = 0x1a6b1a      ; Green
    palette[7] = 0x5a1a8b      ; Purple
    palette[8] = 0xc05a8b      ; Pink
    Return palette
EndFunction

String Function _ST_ColorLabel(Int aiColor)
    If aiColor == 0
        Return "Pack Default"
    ElseIf aiColor == 0x1a1a1a
        Return "Black"
    ElseIf aiColor == 0x8b1a1a
        Return "Red"
    ElseIf aiColor == 0xb01030
        Return "Crimson"
    ElseIf aiColor == 0x550a0a
        Return "Dark Red"
    ElseIf aiColor == 0x1a1a8b
        Return "Blue"
    ElseIf aiColor == 0x1a6b1a
        Return "Green"
    ElseIf aiColor == 0x5a1a8b
        Return "Purple"
    ElseIf aiColor == 0xc05a8b
        Return "Pink"
    EndIf
    Return "Custom (0x" + _HexOf(aiColor) + ")"
EndFunction

; REV-72 SlaveTats toggle helper — flips a player-keyed SNBaka.ST.* int between 1 and 0.
Function _ST_Toggle(String asKey, Int aiOID, Int aiDefault)
    Actor p = Game.GetPlayer()
    If !p
        p = Game.GetPlayer()
    EndIf
    Int v = 1 - StorageUtil.GetIntValue(p, asKey, aiDefault)
    StorageUtil.SetIntValue(p, asKey, v)
    SetToggleOptionValue(aiOID, v == 1)
EndFunction

; REV-159 5.1/5.3: GS toggle helper — flips a None-keyed GSAnim.* int between
; 1 and 0 (the _ST_Toggle pattern, None-keyed).
Function _GS_Toggle(String asKey, Int aiOID, Int aiDefault)
    Int v = 1 - StorageUtil.GetIntValue(None, asKey, aiDefault)
    StorageUtil.SetIntValue(None, asKey, v)
    SetToggleOptionValue(aiOID, v == 1)
EndFunction

; REV-159: "enabled"/"disabled" for the GS narration notifications.
String Function _OnOff(Int aiV)
    If aiV == 1
        Return "enabled"
    EndIf
    Return "disabled"
EndFunction

; ============================================================================
; MAGELIGHT PHASE 3 LEG 1 (S323) - THE PANEL'S SETTINGS, SERVED FROM HERE
; ============================================================================
; DeDService routes the combined panel's Settings requests and writes for every module whose descriptor says
; "settingsVia": "mcm" (baka, gs-poses, cum) to PanelSettingsMsg below. Rows read and write the SAME properties /
; StorageUtil keys, with the SAME ranges, defaults and side effects as this MCM's own rows (the handlers above), so
; the panel and the MCM never disagree and Phase 3 is a move, not a migration. Labels and descriptions are the MCM's
; own (already-registered) text. Answers go back through DeDService.PanelPush / PanelSettingResult; the true / false
; words built here can come back Papyrus-cased and are repaired by DeDService (S321).
; kind "req" -> push the module's groups; kind "set" -> apply key = value (raw JSON) and confirm.
; ============================================================================

String Function _pB(Bool b)
    If b
        Return "true"
    EndIf
    Return "false"
EndFunction

String Function _pQ(String s)
    String o = ""
    If StringUtil.Find(s, "\"") < 0 && StringUtil.Find(s, "\\") < 0
        o = s
    Else
        Int n = StringUtil.GetLength(s)
        Int i = 0
        While i < n
            String c = StringUtil.GetNthChar(s, i)
            If c == "\"" || c == "\\"
                o += "\\"
            EndIf
            o += c
            i += 1
        EndWhile
    EndIf
    Return "\"" + o + "\""
EndFunction

String Function _pT(String asKey, String asLabel, Bool abVal, String asDesc = "")
    String o = "{\"key\":\"" + asKey + "\",\"type\":\"toggle\",\"label\":" + _pQ(asLabel) + ",\"value\":" + _pB(abVal)
    If asDesc != ""
        o += ",\"desc\":" + _pQ(asDesc)
    EndIf
    Return o + "}"
EndFunction

String Function _pS(String asKey, String asLabel, Float afVal, Float afMin, Float afMax, Float afStep, String asUnit, String asDesc = "")
    String o = "{\"key\":\"" + asKey + "\",\"type\":\"slider\",\"label\":" + _pQ(asLabel) + ",\"value\":" + afVal + ",\"min\":" + afMin + ",\"max\":" + afMax + ",\"step\":" + afStep
    If asUnit != ""
        o += ",\"unit\":" + _pQ(asUnit)
    EndIf
    If asDesc != ""
        o += ",\"desc\":" + _pQ(asDesc)
    EndIf
    Return o + "}"
EndFunction

; A choice row: option values are the menu indexes as strings ("0", "1", ...).
String Function _pC(String asKey, String asLabel, Int aiIndex, String[] akNames, String asDesc = "")
    String opts = ""
    Int i = 0
    While i < akNames.Length
        If i > 0
            opts += ","
        EndIf
        opts += "{\"value\":\"" + i + "\",\"label\":" + _pQ(akNames[i]) + "}"
        i += 1
    EndWhile
    String o = "{\"key\":\"" + asKey + "\",\"type\":\"choice\",\"label\":" + _pQ(asLabel) + ",\"value\":\"" + aiIndex + "\",\"options\":[" + opts + "]"
    If asDesc != ""
        o += ",\"desc\":" + _pQ(asDesc)
    EndIf
    Return o + "}"
EndFunction

String Function _pX(String asKey, String asLabel, String asValue, String asDesc = "")
    String o = "{\"key\":\"" + asKey + "\",\"type\":\"text\",\"label\":" + _pQ(asLabel) + ",\"value\":" + _pQ(asValue)
    If asDesc != ""
        o += ",\"desc\":" + _pQ(asDesc)
    EndIf
    Return o + "}"
EndFunction

; S457 D3: a keybind row (value = the DirectX scan code, -1 = unbound).
String Function _pK(String asKey, String asLabel, Int aiCode, String asDesc = "")
    String o = "{\"key\":\"" + asKey + "\",\"type\":\"keybind\",\"label\":" + _pQ(asLabel) + ",\"value\":" + aiCode
    If asDesc != ""
        o += ",\"desc\":" + _pQ(asDesc)
    EndIf
    Return o + "}"
EndFunction

; S457 Director: an editable text row (the panel's field + Save).
String Function _pIn(String asKey, String asLabel, String asValue, String asDesc = "")
    String o = "{\"key\":\"" + asKey + "\",\"type\":\"input\",\"label\":" + _pQ(asLabel) + ",\"value\":" + _pQ(asValue)
    If asDesc != ""
        o += ",\"desc\":" + _pQ(asDesc)
    EndIf
    Return o + "}"
EndFunction

; S457 Director: a preset as plain text (no quotes or backslashes; they would arrive JSON-escaped).
String Function _PlainText(String asText)
    String o = ""
    Int n = StringUtil.GetLength(asText)
    Int i = 0
    While i < n
        String c = StringUtil.GetNthChar(asText, i)
        If c != "\"" && c != "\\"
            o += c
        EndIf
        i += 1
    EndWhile
    Return o
EndFunction

; S498b: clamp a slider value.
Float Function _pClampF(Float afV, Float afMax, Float afMin)
    If afV > afMax
        Return afMax
    ElseIf afV < afMin
        Return afMin
    EndIf
    Return afV
EndFunction

String Function _pBtn(String asKey, String asLabel, String asButton, String asDesc = "")
    String o = "{\"key\":\"" + asKey + "\",\"type\":\"button\",\"label\":" + _pQ(asLabel) + ",\"value\":" + _pQ(asButton)
    If asDesc != ""
        o += ",\"desc\":" + _pQ(asDesc)
    EndIf
    Return o + "}"
EndFunction

; One group. abFold = collapsible and starts folded.
String Function _pG(String asGroup, String asRows, Bool abFold = True)
    String o = "{\"group\":" + _pQ(asGroup)
    If abFold
        o += ",\"collapsible\":true,\"collapsed\":true"
    EndIf
    Return o + ",\"settings\":[" + asRows + "]}"
EndFunction

; S329: SkyrimNet's answer to ded_tattoo_describe was hosted here until S457 L5; the SlaveTats host takes it now.

Function PanelSettingsMsg(String asKind, String asModule, String asKey, String asValue)
    Debug.Trace("[DeDService][PANEL] MCM settings " + asKind + " module=" + asModule + " key=" + asKey + " value=" + asValue)
    If asKind == "set"
        String v = asValue
        If StringUtil.GetNthChar(v, 0) == "\""
            v = StringUtil.Substring(v, 1, StringUtil.GetLength(v) - 2)
        EndIf
        Bool ok = _PanelApply(asKey, v)
        String val = asValue
        If val == ""
            val = "null"
        EndIf
        If StringUtil.Find(asKey, "fw.panic") == 0
            val = "\"RUN\""
        EndIf
        If _PanelKeyStore(asKey) != ""   ; S457 D3: the stored key either way (a refusal shows the old one again)
            val = StorageUtil.GetIntValue(None, _PanelKeyStore(asKey), -1)
        EndIf
        DeDService.PanelSettingResult(asModule, "{\"key\":\"" + asKey + "\",\"value\":" + val + ",\"ok\":" + _pB(ok) + "}")
        Return
    EndIf
    String groups = ""
    If asModule == "framework"
        groups = _PanelFrameworkGroups()   ; S328: the rail-foot Settings (global DeD rows)
    ElseIf asModule == "baka"
        groups = _PanelBakaGroups()
    ElseIf asModule == "gs-poses"
        groups = _PanelGSGroups()
    ElseIf asModule == "cum"
        groups = _PanelCumGroups()
    EndIf
    DeDService.PanelPush(asModule, "{\"module\":\"" + asModule + "\",\"section\":\"settings\",\"settings\":[" + groups + "]}")
EndFunction

String Function _PanelBakaGroups()
    If !Main
        Return _pG("Baka Interactions", _pX("none", "Not available", "the Baka quest is not loaded"), False)
    EndIf
    String g = ""
    String r = ""

    r = _pC("bi.playertarget", "NPCs May Target You", _PlayerTargetLevel(), _PlayerTargetLevelNames(), "When on, NPCs and creatures may choose you as the target of their autonomous actions (the Baka module's single central gate; your own initiations are never blocked). When off, nothing targets you unless you start it. Ask first: they may choose you, and a box asks you before each action starts - Allow, Refuse (you say no, and they hear it), or Refuse silently.")   ; S467 Ask level
    r += "," + _pPair("bi.pair", "Who with whom", Main._Pair(), "Who may start something with whom, by sex: actions people start themselves and the two modes. What you do yourself, what the Director is told, and downs from DeD Defeat are not limited. Actions made for one body keep their own rule.")   ; S544
    r += "," + _pC("bi.companionpairs", "Companions on Companions", _compPairLevel(), _compPairNames(), "What companions may do to each other on their own (the AI and Baka's modes). Affection only: hugs, kisses and sitting on laps. Never: nothing. What you start or direct, Dirty Talk approaches, helping up and Execute are not affected.")   ; S522
    r += "," + _pC("bi.downacts", "Acts on the Downed", _downActsLevel(), _downActsNames(), "How often the AI may lay hands on the same downed person by its own choice before it has to decide their fate: pins, chokes, gropes, kisses, inspections. Scenes have the same limit, counted apart. Default 2. The AI Action Cooldown applies between them. What you do or direct, Baka's modes and DeD Defeat's encounters are not affected.")   ; S528
    r += "," + _pT("bi.tears", "Animated Tears", Main.bAnimatedTearsEnabled, "Apply animated 3D tears to female victims during aggressive scenes. Requires Emotional Tears Effect SE (EmoTears4NPCs.esp). Has no effect if that mod is not installed.")
    r += "," + _pT("bi.slhold", "Hold SexLab Starts", StorageUtil.GetIntValue(None, "DeD.SLHold.On", 1) == 1, "When on (default), for 15 seconds after a Baka action starts, its two actors cannot choose a SkyrimNet_SexLab sex start (or its punish, comfort or undress actions), so a reaction to the action does not open a SexLab request in the middle of it. Turn off if it causes problems. Needs SkyrimNet_SexLab; does nothing without it.")   ; S470 draft (register 149)
    g = _pG("General", r, False)

    r = _pS("bi.mephcad", "Mephala Tick Interval", StorageUtil.GetFloatValue(None, "SNBaka.MephalaCadence", 60.0), 15.0, 240.0, 5.0, "s", "Seconds between Mephala Mode action opportunities (default 60s).")
    r += "," + _pS("bi.molagcad", "Molag Bal Tick Interval", StorageUtil.GetFloatValue(None, "SNBaka.MolagBalCadence", 60.0), 15.0, 240.0, 5.0, "s", "Seconds between Molag Bal Mode action opportunities (default 60s).")
    r += "," + _pT("bi.casecue", "Reasoning Line in Cues", StorageUtil.GetIntValue(None, "SNBaka.CaseInCue", 1) == 1, "When on (default), mode action cues end with the model's one-line why-now motive and the witness closing line. Turn off for plain cues: just who did what to whom -- no reasoning line and no closer, in cues and narration alike.")
    g += "," + _pG("Ambient Modes", r)

    String mDesc = "Narrative Selection: the AI reads the scene and each candidate's facts (bio, relationship with you, arousal, mood) and picks the subject that makes the best story. Random: pure chance. (Default: Narrative; Sheogorath defaults to Random.)"
    String sDesc = "Choose who can initiate this mode's actions: anyone eligible (default), your companions only, or non-companion NPCs only. The player is never picked as the initiator."
    String tDesc = "Choose who this mode's actions can happen to: anyone eligible (default), you only (needs this module's player-targeting toggle on, auto-enabled), your companions only, or non-companion NPCs only."
    r = _pC("bi.mephmethod", "Mephala Selection Method", StorageUtil.GetIntValue(None, "SNBaka.MephalaSelectionMethod", 1), _selMethodNames(), mDesc)
    r += "," + _pC("bi.mephsub", "Mephala Subject Pool", StorageUtil.GetIntValue(None, "SNBaka.MephalaSubject", 0), _selSubjectNames(), sDesc)
    r += "," + _pC("bi.mephtgt", "Mephala Target Pool", StorageUtil.GetIntValue(None, "SNBaka.MephalaTarget", 0), _selTargetNames(), tDesc)
    r += "," + _pC("bi.molagmethod", "Molag Bal Selection Method", StorageUtil.GetIntValue(None, "SNBaka.MolagBalSelectionMethod", 1), _selMethodNames(), mDesc)
    r += "," + _pC("bi.molagsub", "Molag Bal Subject Pool", StorageUtil.GetIntValue(None, "SNBaka.MolagBalSubject", 0), _selSubjectNames(), sDesc)
    r += "," + _pC("bi.molagtgt", "Molag Bal Target Pool", StorageUtil.GetIntValue(None, "SNBaka.MolagBalTarget", 0), _selTargetNames(), tDesc)
    g += "," + _pG("Mode Selection", r)

    r = _pT("bi.reactarb", "LLM Reaction Arbitration", Main.bReactArbitration, "When on (default), the AI's REACT pick decides which reaction lanes fire per event; a missing or invalid pick fails open (all enabled lanes). When off, all enabled lanes always fire.")
    r += "," + _pT("bi.lanenarr", "Narration Lane", StorageUtil.GetIntValue(None, "SNBaka.Action.Lane_narr", 1) == 1)
    r += "," + _pT("bi.lanespeech", "Speech Reaction Lane", StorageUtil.GetIntValue(None, "SNBaka.Action.Lane_pspeech", 0) == 1)
    r += "," + _pT("bi.lanethought", "Private Thought Lane", StorageUtil.GetIntValue(None, "SNBaka.Action.Lane_pthought", 1) == 1)
    r += "," + _pT("bi.laneint", "Reaction Lanes Interrupt", StorageUtil.GetIntValue(None, "SNBaka.Action.LaneInterrupt", 0) == 1, "When on, the reaction lanes may cut into dialogue or narration that is already playing. Off by default.")   ; S331
    g += "," + _pG("Reaction Lanes", r)

    String lnD = "The narration reaction lane: a visible narration event asking nearby characters to witness and react (default on)."
    String lsD = "The speech reaction lane: nearby characters may comment out loud (default off)."
    String ltD = "The private thought reaction lane: a private inner thought for nearby characters, spoken to no one (default on)."
    r = _pT("bi.mephnarr", "Mephala Narration Lane", Main.bMephalaLaneNarr, lnD)
    r += "," + _pT("bi.mephspeech", "Mephala Speech Reaction Lane", Main.bMephalaLanePSpeech, lsD)
    r += "," + _pT("bi.mephthought", "Mephala Private Thought Lane", Main.bMephalaLanePThought, ltD)
    r += "," + _pT("bi.molagnarr", "Molag Bal Narration Lane", Main.bMolagBalLaneNarr, lnD)
    r += "," + _pT("bi.molagspeech", "Molag Bal Speech Reaction Lane", Main.bMolagBalLanePSpeech, lsD)
    r += "," + _pT("bi.molagthought", "Molag Bal Private Thought Lane", Main.bMolagBalLanePThought, ltD)
    g += "," + _pG("Mode Reaction Lanes", r)

    r = ""
    If Main.IsSimpleSlaveryInstalled() || Main.IsSlaveAuctionInstalled()   ; S456: either auction
        r = _pT("bi.sell", "Allow Sell to Slavery", Main.bSellToSlavery, "ON offers the Sell-to-Slavery action (Simple Slavery Plus Plus hand-off; no-ops without SS++). Targets the DEFEATED PLAYER only. OFF removes it from the LLM's menu entirely.")
    Else
        r = _pX("bi.sell", "Allow Sell to Slavery", "not installed")
    EndIf
    If Main.IsSimpleSlaveryInstalled() && Main.IsSlaveAuctionInstalled()   ; S456 (R-SA1), drafts (register 142)
        r += "," + _pC("bi.selldest", "Where they sell you", _pClamp(StorageUtil.GetIntValue(None, "SNBaka.SellDest", 0), 2, 0), _SellDestNames(), "Where a sale of you goes, here and in DeD Defeat. Slave Auction takes you and the companions near you; Simple Slavery++ takes only you.")
    EndIf
    If Main.IsFollowerSlaveryInstalled() || Main.IsSlaveAuctionReadyForOne()   ; S456: or the Slave Auction
        r += "," + _pT("bi.follower", "Allow Follower Enslavement", Main.bFollowerSlavery, "ON lets NPCs enslave a DOWNED FOLLOWER via the Follower Slavery Mod - only while the player is downed too or farther than the distance slider. Never targets the player (that's Sell to Slavery). PERMANENT until freed through FSM; default OFF.")
    Else
        r += "," + _pX("bi.follower", "Follower Enslavement", "not installed")
    EndIf
    If Main.IsFollowerSlaveryInstalled() && Main.IsSlaveAuctionReadyForOne()   ; S456, drafts (register 142)
        r += "," + _pC("bi.enslavedest", "Where companions go", _pClamp(StorageUtil.GetIntValue(None, "SNBaka.EnslaveDest", 0), 2, 0), _EnslaveDestNames(), "Where a companion taken as a slave goes. Slave Auction: you stay free and can go to the hall to bid for them. Follower Slavery Mod: they get a new master.")
    EndIf
    If Main.IsFollowerSlaveryInstalled()   ; S456 B5, drafts (register 142)
        r += "," + _pT("bi.fsmknow", "FSM slaves know", StorageUtil.GetIntValue(None, "SNBaka.FSMKnow", 1) == 1, "When a companion is enslaved, sold on or freed through the Follower Slavery Mod, the slave and the owner hear of it, and the slave speaks to you the first time you meet again.")
        r += "," + _pT("bi.fsmbio", "Update their bios", StorageUtil.GetIntValue(None, "SNBaka.FSMBio", 1) == 1, "Also asks SkyrimNet to update the slave's and the owner's bios after each change (SkyrimNet's own bio writer; one AI call each).")
    EndIf
    r += "," + _pS("bi.slavedist", "Player Distance to Allow It", Main.fSlaveryPlayerDistance, 500.0, 6000.0, 100.0, "", "Follower Enslavement only fires if the player is at least this far from the downed follower (or downed themselves) - close enough to intervene means it never happens. Default 1500 (~21m).")
    r += "," + _pS("bi.tiedhours", "Tied Prisoner Duration", Main.fTiedHours, 1.0, 72.0, 1.0, " h", "How many GAME hours a tied prisoner stays bound on the ground. While tied they cannot get up on their own - only Help Up (which cuts them loose) or the bindings lapsing frees them. Default 12 h.")
    r += "," + _pC("bi.execgate", "Execution Action Use", _ExecGateLevel(), _execGateNames(), "REV-93: how the Execute action may be used. Unlimited = no gate. Companions ask / Always ask = the confirm dialog appears (companion-initiated only, or every time). Player hotkey Execute bypasses this gate. Default: Always ask. Also on DeD Defeat's settings page (the same setting).")
    g += "," + _pG("Capture", r)

    ; S498b: the stripped-clothes hold (draft text, register 174)
    r = _pS("bi.clothesmin", "Shortest Hold", StorageUtil.GetFloatValue(None, "SNBaka.Clothes.MinSec", 30.0), 0.0, 300.0, 5.0, "s", "How long someone who strips you keeps your clothes before they may give them back (their Allow to dress).")
    r += "," + _pS("bi.clothesmax", "Longest Hold", StorageUtil.GetFloatValue(None, "SNBaka.Clothes.MaxMin", 5.0), 1.0, 60.0, 1.0, " min", "After this long, stripped clothes come back on their own: yours to your pack, an NPC's onto them.")
    r += "," + _pT("bi.clothesplayer", "Your Strips Follow the Same Rules", StorageUtil.GetIntValue(None, "SNBaka.Clothes.PlayerStripsTimed", 0) == 1, "Off (default): someone you strip stays stripped until you give their clothes back (Allow to Dress). On: they also get them back when the down ends, or after the longest hold.")
    g += "," + _pG("Stripped Clothes", r)

    r = _pS("es.hug", "Hug Loop Duration", Main.fHugLoopDuration, 2.0, 30.0, 1.0, "s", "How long BackHug and FrontHug loop phases last.")
    r += "," + _pS("es.molest", "Molest Loop Duration", Main.fMolestLoopDuration, 2.0, 30.0, 1.0, "s", "How long BackHugMolest loop phase lasts.")
    r += "," + _pS("es.kiss", "Kiss Duration (per stage)", Main.fKissLoopDuration, 2.0, 20.0, 1.0, "s", "Time held on each stage of kiss animations.")
    r += "," + _pS("es.touch", "Touch Duration", Main.fTouchLoopDuration, 2.0, 20.0, 1.0, "s", "Duration of single-shot touch animations.")
    r += "," + _pS("es.stage", "Sequence Stage Duration", Main.fSequenceStageTimer, 1.0, 15.0, 0.5, "s", "Seconds per stage in multi-stage sequences (Struggle, ChokeHug, Drunk, etc.).")
    g += "," + _pG("Animation Durations", r)

    r = _pT("es.resist", "Enable Resist Minigame", Main.bResistEnabled, "When enabled, the Flash Games QTE overlay appears during forced animations. Player can fight back using the configured keys.")
    r += "," + _pS("es.resistdiff", "Escape Difficulty", Main.fResistDifficulty, 10.0, 95.0, 5.0, "%", "How easy it is to escape the main QTE. 70 = default. Higher = easier. Lower = harder.")
    r += "," + _pC("es.struggle", "Struggle Game", _StruggleModeIndex(), _struggleModeNames(), "Which struggle game you play when someone grabs you or you grab someone. Auto (default): the button mash when you play on a gamepad or in VR, the flash game on keyboard and mouse. Button mash: alternate LT and RT (A and D on the keyboard, the triggers in VR) to break the chain before time runs out. Lazy Escape: the same chain with a single button, one press for each of its four breaks. Off: no bar at all, chance decides. The bound bar of DeD Defeat follows Lazy Escape and Off.")   ; S453
    r += "," + _pS("es.levelscale", "Level Scaling", StorageUtil.GetFloatValue(None, "SNBaka.StruggleLevelScale", 100.0), 0.0, 200.0, 10.0, "%", "How much a level gap changes a struggle. A stronger opponent makes yours harder (a harder flash game; more presses and a steady pull in the button mash) and an NPC victim's escape less likely; a weaker one makes it easier. 0 = off. Default 100%.")
    r += "," + _pX("es.qtekeys", "QTE Keys", "Flash Games - Struggling QTE", "Struggle QTE keys: WASD / d-pad. Not configured here - set them in the 'Flash Games' mod's Struggling QTE section.")
    g += "," + _pG("Struggle QTE", r)

    r = _pS("es.npcescape", "Victim Escape Chance", Main.fNPCEscapeChance, 0.0, 100.0, 5.0, "%", "NPC-vs-NPC struggles (no player involved, no QTE): the victim's % chance to break free, auto-rolled. Lower = the attacker wins more often. Default 35%.")
    r += "," + _pS("es.npcstage", "Stage Duration", Main.fNPCStageTime, 1.0, 15.0, 0.5, "s", "NPC-vs-NPC struggles: how long each animation stage holds before advancing to the next. Default 5s.")
    r += "," + _pS("es.grace", "Post-Escape Grace", Main.fEscapeGraceDuration, 0.0, 30.0, 1.0, "s", "Mercy window: at every exit from a struggle or sex scene (won QTE, NPC escape, get-up key, or the scene simply ending), the victim stays untouchable for this many seconds instead of being spawn-killed the frame protection drops. They can still fight and move during it. 0 disables. Default 4s.")
    g += "," + _pG("NPC-vs-NPC Struggle (no QTE, auto-rolled)", r)

    r = _pS("es.escwindow", "Escalation Window", Main.fEscalationWindow, 5.0, 60.0, 5.0, "s", "FALLBACK ONLY (used when Acheron is not installed): seconds the attacker has to escalate after a QTE defeat. With Acheron, the downed state is owned by the Acheron bridge instead.")
    r += "," + _pS("es.escdiff", "Escalation QTE", Main.fEscalationDifficulty, 10.0, 95.0, 5.0, "%", "Difficulty of the second QTE (choke hold) in the fallback defeat window. Same scale as Escape Difficulty.")
    g += "," + _pG("Defeat window (fallback only)", r)

    r = _pT("es.furniture", "Furniture Reactions", Main.bSpankFurnitureTriggers, "Enable special reactions when the target is using furniture (alchemy lab, forge, etc).")
    r += "," + _pS("es.spanks", "Spanks Per Stage", Main.SpankTatIntensity as Float, 1.0, 10.0, 1.0, "", "How many spanks are needed to advance one mark stage. At 2: 2 spanks = light marks, 4 = medium, 6 = heavy. Men never receive marks.")
    r += "," + _pS("es.heal", "Hours Per Stage", Main.SpankHealFactor as Float, 1.0, 10.0, 1.0, " hr", "In-game hours for each mark stage to heal away. At 2: full marks heal in about 8 in-game hours.")
    g += "," + _pG("Spank", r)

    r = _pC("es.backend", "Scene Framework", Main.iSexBackend, _backendNames(), "Which framework plays escalation sex scenes: Auto (SexLab if present, else OStim), or force one. Neither is required; without one, escalation just narrates.")
    r += "," + _pT("es.handoff", "Hand Off Scene Setup", StorageUtil.GetIntValue(None, "SNBaka.SceneHandoff", 1) == 1, "When on (default), scenes go to SkyrimNet-SexLab Integration or OStimNet when installed: they pick the animation, may let you choose it, and run the scene. Off: DeD picks the animation itself.")   ; S333
    r += "," + _pT("es.expr", "Facial Expressions", Main.bExpressionsEnabled, "Apply facial expressions (fear, pain, etc.) to actors during scenes. Requires MfgFix.")
    r += "," + _pS("es.exprint", "Expression Intensity", Main.fExpressionIntensity, 0.0, 1.0, 0.05, "", "Strength of the facial expressions, 0.0-1.0. Default 0.5.")
    g += "," + _pG("Scenes & FX", r)

    r = _pT("cr.enable", "Enable Creature Escalation", Main.bCreatureEscalation, "Master switch for creatures forcing themselves on downed/losing humans. On by default: creatures act only when you have scenes installed for them.")
    r += "," + _pC("cr.victims", "Creatures may go for", _gInt("SNBaka.CreatureVictims", 2, 0), _whoNames(), "Whom creatures may go for, by the victim's sex.")   ; S544
    r += "," + _pT("cr.onpc", "Can Target the Player", Main.bCreatureOnPlayer, "Allow creatures to target the PLAYER (not just NPCs). Requires Creature Escalation to be on.")
    r += "," + _pT("cr.combat", "Allow Mid-Combat", Main.bCreatureCombatAllowed, "Allow a creature to STRUGGLE a victim down mid-combat. The creature's sex scene itself still waits until combat is fully over.")
    r += "," + _pT("cr.onhit", "Escalate on Hit Mid-Combat (followers + player)", Main.bCreatureEscalateFollowersOnHit, "A creature's own melee hit on a follower or the player can attempt the struggle directly, mid-combat, without waiting for them to go down first. Player also needs 'Can Target the Player' on. Requires Allow Mid-Combat and Creature Escalation too.")
    r += "," + _pT("cr.scene", "Escalate to Sex After Win", Main.bCreatureSceneAllowed, "ON: a creature winning its struggle claims the victim in a sex scene (needs matching animations installed). OFF: struggles still happen - read as a beast mauling its prey - but a win just leaves the victim downed; no scene ever starts.")
    r += "," + _pT("cr.llmgate", "LLM Decides Escalations", Main.bLLMGateEscalation, "Before a creature claims a DOWNED victim, ask the SkyrimNet LLM a yes/no ('should this escalation happen right now?'). NO backs that victim off ~30s; any LLM error counts as YES. On-hit mid-combat grapples are not gated (an LLM round-trip is too slow for live melee).")
    r += "," + _pT("cr.tattooask", "LLM Chooses Tattoo Designs", _S457B("DeD.ST.SelectAsk", 1), "When on (default), tattoo actions have the model choose the actual design from the packs installed for that body -- a second look at the scene, recent dialogue, and the full list of options. When off, the action's suggested pack and name are validated against your installed packs instead (curated pick, no second look).")
    r += "," + _pT("cr.notify", "Show Corner Notifications", Main.bShowNotifications, "Show this mod's top-left corner messages ('X collapses...', 'What will you do to...', etc.). Turn OFF for a clean HUD - narration, dialogue and log traces are unaffected.")
    r += "," + _pC("cr.backend", "Creature Framework", Main.iCreatureBackend, _backendNames(), "Which framework plays creature sex scenes (Auto / SexLab / OStim).")
    r += "," + _pS("cr.success", "NPC Success Chance", Main.iCreatureSuccessPct as Float, 0.0, 100.0, 5.0, "%", "Chance a creature's struggle succeeds against an NPC, whether or not they're already downed. Default 50%.")
    r += "," + _pS("cr.hitchance", "Chance to Struggle on Hit", Main.iCreatureHitEngageChance as Float, 0.0, 100.0, 5.0, "%", "Chance that a creature's melee hit on a follower attempts the struggle at all (see 'Escalate on Followers Mid-Combat'). Lower this if it triggers too often. Default 25%.")
    r += "," + _pS("cr.struggle", "Struggle Duration", Main.fCreatureStruggleDuration, 5.0, 40.0, 1.0, "s", "How long the mid-combat struggle animation holds before the outcome is decided. Default 20s.")
    r += "," + _pS("cr.grace", "Post-Defeat Grace", Main.fPostDefeatGraceDuration, 0.0, 300.0, 10.0, "s", "After a victim loses a struggle, how many seconds creatures leave them alone before reconsidering them - ends early if real combat resumes. Default 100s.")
    r += "," + _pS("cr.group", "Max Group Size", Main.iCreatureGroupMaxSize as Float, 1.0, 3.0, 1.0, "", "Once a scene is actually starting, look for up to this many creatures of the same kind nearby to join in (2v1/3v1). 1 = always solo. Decided fresh each time, after the outcome is known.")
    g += "," + _pG("Creatures (opt-in)", r)

    r = _pT("hu.onhit", "Escalate on Hit Mid-Combat (followers + player)", Main.bHumanEscalateOnHit, "A hostile HUMANOID's melee hit on a follower or the player can attempt a Struggle right there, mid-combat - the humanoid counterpart of the creature option above. Uses the normal Struggle rules on top (QTE for the player, sex filter, 'Player Can Be Target', locks). Default OFF.")
    r += "," + _pS("hu.hitchance", "Chance to Struggle on Hit", Main.iHumanHitEngageChance as Float, 0.0, 100.0, 5.0, "%", "Chance that a hostile humanoid's melee hit attempts the Struggle at all (shares the same 3s per-victim cooldown as the creature version). Lower this if it triggers too often. Default 25%.")
    g += "," + _pG("Humanoids (mid-combat)", r)

    If Main.IsLapSitInstalled()
        r = _pT("ls.enable", "Enable Lap Sitting Actions", Main.bLapSitEnabled)
    Else
        r = _pX("ls.enable", "Lap Sitting Actions", "not installed")
    EndIf
    g += "," + _pG("Immersive Lap Sitting", r)
    Return g
EndFunction

String Function _PanelGSGroups()
    String g = ""
    String r = ""
    r = _pC("gs.who", "Who may be posed", _gInt("GSAnim.Who", 2, 1), _whoNames(), "Who the AI and the modes may pose. The poses you pick yourself are never limited.")   ; S544
    r += "," + _pC("gs.menposes", "Poses for men", _gInt("GSAnim.MenPoses", 1, 0), _menPosesNames(), "What men may be posed in by the AI and the modes: curated is the neutral set, all poses opens the whole library. Counts only while men may be posed.")
    g = _pG("Who may be posed", r, False)
    r = _pT("gs.narrem", "Emergent Pose Reactions", StorageUtil.GetIntValue(None, "GSAnim.PoseNarrEmergent", 1) == 1)
    r += "," + _pT("gs.narrpl", "Player Initiated Pose Reactions", StorageUtil.GetIntValue(None, "GSAnim.PoseNarrPlayer", 1) == 1)
    g += "," + _pG("General Pose Reactions", r, False)
    r = _pT("gs.reactarb", "LLM Reaction Arbitration", StorageUtil.GetIntValue(None, "GSAnim.ReactArbitration", 1) == 1, "When on (default), the AI's REACT pick decides which reaction lanes fire per event; a missing or invalid pick fails open (all enabled lanes). When off, all enabled lanes always fire.")
    r += "," + _pT("gs.lanenarr", "Pose Narration Lane", StorageUtil.GetIntValue(None, "GSAnim.PoseLane_narr", 1) == 1)
    r += "," + _pT("gs.lanespeech", "Pose Speech Reaction Lane", StorageUtil.GetIntValue(None, "GSAnim.PoseLane_pspeech", 0) == 1)
    r += "," + _pT("gs.lanethought", "Pose Private Thought Lane", StorageUtil.GetIntValue(None, "GSAnim.PoseLane_pthought", 1) == 1)
    r += "," + _pT("gs.laneint", "Pose Reactions Interrupt", StorageUtil.GetIntValue(None, "GSAnim.PoseLaneInterrupt", 0) == 1, "When on, the reaction lanes may cut into dialogue or narration that is already playing. Off by default.")   ; S331
    g += "," + _pG("Reaction Lanes", r)
    r = _pS("gs.sangcad", "Sanguine Tick Interval", StorageUtil.GetFloatValue(None, "GSAnim.NudgeInterval", 60.0), 15.0, 240.0, 5.0, "s", "Seconds between Sanguine Mode pose opportunities (default 60s).")
    r += "," + _pS("gs.sheocad", "Sheogorath Tick Interval", StorageUtil.GetFloatValue(None, "GSAnim.T3Interval", 60.0), 15.0, 240.0, 5.0, "s", "Seconds between Sheogorath Mode pose opportunities (default 60s).")
    g += "," + _pG("Mode Cadence", r)
    String mDesc = "Narrative Selection: the AI reads the scene and each candidate's facts (bio, relationship with you, arousal, mood) and picks the subject that makes the best story. Random: pure chance. (Default: Narrative; Sheogorath defaults to Random.)"
    String sDesc = "Choose who can initiate this mode's actions: anyone eligible (default), your companions only, or non-companion NPCs only. The player is never picked as the initiator."
    String tDesc = "Choose who this mode's actions can happen to: anyone eligible (default), you only (needs this module's player-targeting toggle on, auto-enabled), your companions only, or non-companion NPCs only."
    r = _pC("gs.sangmethod", "Sanguine Selection Method", StorageUtil.GetIntValue(None, "GSAnim.SanguineSelectionMethod", 1), _selMethodNames(), mDesc)
    r += "," + _pC("gs.sangsub", "Sanguine Subject Pool", StorageUtil.GetIntValue(None, "GSAnim.SanguineSubject", 0), _selSubjectNames(), sDesc)
    r += "," + _pC("gs.sangtgt", "Sanguine Target Pool", StorageUtil.GetIntValue(None, "GSAnim.SanguineTarget", 0), _selTargetNames(), tDesc)
    r += "," + _pC("gs.sheomethod", "Sheogorath Selection Method", StorageUtil.GetIntValue(None, "GSAnim.SheogorathSelectionMethod", 0), _selMethodNames(), mDesc)
    r += "," + _pC("gs.sheosub", "Sheogorath Subject Pool", StorageUtil.GetIntValue(None, "GSAnim.SheogorathSubject", 0), _selSubjectNames(), sDesc)
    r += "," + _pC("gs.sheotgt", "Sheogorath Target Pool", StorageUtil.GetIntValue(None, "GSAnim.SheogorathTarget", 0), _selTargetNames(), tDesc)
    r += "," + _pT("gs.sheosel", "Sheogorath Selection", StorageUtil.GetIntValue(None, "GSAnim.SheoSelection", 1) == 1)
    r += "," + _pT("gs.playertgt", "Player can be targeted", StorageUtil.GetIntValue(None, "GSAnim.PlayerTargetable", 0) == 1)
    g += "," + _pG("Mode Selection", r)
    String lnD = "The narration reaction lane: a visible narration event asking nearby characters to witness and react (default on)."
    String lsD = "The speech reaction lane: nearby characters may comment out loud (default off)."
    String ltD = "The private thought reaction lane: a private inner thought for nearby characters, spoken to no one (default on)."
    r = _pT("gs.sangnarr", "Sanguine Narration Lane", StorageUtil.GetIntValue(None, "GSAnim.SanguineLane_narr", 1) == 1, lnD)
    r += "," + _pT("gs.sangspeech", "Sanguine Speech Reaction Lane", StorageUtil.GetIntValue(None, "GSAnim.SanguineLane_pspeech", 0) == 1, lsD)
    r += "," + _pT("gs.sangthought", "Sanguine Private Thought Lane", StorageUtil.GetIntValue(None, "GSAnim.SanguineLane_pthought", 1) == 1, ltD)
    r += "," + _pT("gs.sheonarr", "Sheogorath Narration Lane", StorageUtil.GetIntValue(None, "GSAnim.SheogorathLane_narr", 1) == 1, lnD)
    r += "," + _pT("gs.sheospeech", "Sheogorath Speech Reaction Lane", StorageUtil.GetIntValue(None, "GSAnim.SheogorathLane_pspeech", 0) == 1, lsD)
    r += "," + _pT("gs.sheothought", "Sheogorath Private Thought Lane", StorageUtil.GetIntValue(None, "GSAnim.SheogorathLane_pthought", 1) == 1, ltD)
    g += "," + _pG("Mode Reaction Lanes", r)
    r = _pT("gs.casecue", "Reasoning Line in Cues", StorageUtil.GetIntValue(None, "GSAnim.CaseInCue", 1) == 1)
    g += "," + _pG("Cue Shape", r)
    Return g
EndFunction

String Function _PanelCumGroups()
    If !_CumOn()
        Return _pG("Cum Detection (OCum / SexLab)", _pX("none", "Cum Cues", "OCum not installed"), False)
    EndIf
    String r = _pT("cum.enable", "Cum Cues Module Toggle", _S457B("DeD.Cum.Detection", 1), "Enable/disable the SkyrimNet cum detection cues created by this module.")
    r += "," + _pC("cum.decal", "Decal Source Selection", _decalSourceMenuIndex(_S457I("DeD.Cum.DecalSource", 0)), _decalSourceNames(), "Pick the cum decal source for this module to apply and track.")
    r += "," + _pC("cum.extra", "Extra Decal Source", StorageUtil.GetIntValue(None, "SNBaka.CumExtraSource", -1) + 1, _cumExtraNames(), "Draws the places the main decal source cannot (belly, thighs, butt, face) from a second source.")
    If StorageUtil.GetIntValue(None, "DeD.Cum.Has3DCumFX", 0) == 1 || StorageUtil.GetIntValue(None, "DeD.Cum.HasOStrands", 0) == 1   ; S521 (text DRAFT, register 186)
        r += "," + _pC("cum.climaxfx", "Climax Visuals", _pClamp(_S457I("DeD.Cum.ClimaxFX", 0), 4, 0), _climaxFXNames(), "Which mods show the cum when someone climaxes. DeD holds the others back. Legacy: SexLab Cumshot in SexLab scenes, on its own, and OCum in OStim scenes. All But Cumshot: everything else you have, together.")
    EndIf
    r += "," + _pT("cum.more", "More Cum", _S457B("DeD.Cum.MoreCum", 0), "Adds additional location friendly cum decals on orgasm events.")
    r += "," + _pT("cum.followup", "Follow-up Prompt", _S457B("DeD.Cum.FollowUp", 0), "Additional direct narration for cum application events")
    r += "," + _pS("cum.ambcad", "Ambient Cue Interval", StorageUtil.GetFloatValue(None, "SNBaka.CumAmbientCadence", 240.0), 60.0, 600.0, 15.0, "s")
    r += "," + _pS("cum.life", "Cum Lasts", StorageUtil.GetFloatValue(None, "SNBaka.CumLifetimeMin", 10.0), 1.0, 60.0, 1.0, " min")
    r += "," + _pT("cum.hold", "Cum Lasts Overrides Decal Timers", StorageUtil.GetIntValue(None, "SNBaka.CumHoldDecals", 1) == 1, "Keeps cum decals on for as long as Cum Lasts says, instead of OCum's and SexLab's own timers. Off: their timers decide when the decals go.")
    r += "," + _pT("cum.draw", "Draw Decals OCum Skips", StorageUtil.GetIntValue(None, "SNBaka.CumDrawMissing", 1) == 1, "When OCum is set not to show vaginal and anal finishes on the body, DeD draws them with OCum's decals. Off: OCum's setting decides.")
    Return _pG("Cum Detection (OCum / SexLab)", r, False)
EndFunction

; Apply one panel write with the MCM handler's own semantics. v is the bare value: "true" / "false" / number / index.
Bool Function _PanelApply(String k, String v)
    Bool b = v == "true"
    Float f = v as Float
    Int i = v as Int
    ; ---- S478 dominance ----
    If StringUtil.Find(k, "dom.") == 0
        String dk = StringUtil.Substring(k, 4)
        Float dv = f
        If v == "true"
            dv = 1.0
        ElseIf v == "false"
            dv = 0.0
        EndIf
        If dv < 0.0
            dv = 0.0
        EndIf
        StorageUtil.SetFloatValue(None, "DeD.fw.Dom." + dk, dv)
        DeDService.DomSetting(dk, dv)
        Debug.Trace("[DeD_MCM] dominance " + dk + " = " + dv + " (panel) -- S478")
        Return True
    EndIf
    ; ---- S457 Director Mode: the switch, the thought lead, the six presets ----
    If k == "fw.director"
        StorageUtil.SetIntValue(None, "DeD.fw.Director", b as Int)
        Debug.Trace("[DeD_MCM] Director " + b + " (panel) -- S457 Director")
        Return True
    ElseIf k == "fw.dirlead"
        If f < 0.0
            f = 0.0
        ElseIf f > 5.0
            f = 5.0
        EndIf
        StorageUtil.SetFloatValue(None, "DeD.fw.DirectorLead", f)
        Return True
    ElseIf StringUtil.Find(k, "fw.dirpreset") == 0
        Int n = StringUtil.Substring(k, 12) as Int
        If n < 1 || n > 6
            Return False
        EndIf
        StorageUtil.SetStringValue(None, "DeD.fw.DirectorPreset" + n, _PlainText(v))
        Return True
    EndIf
    ; ---- S457 D3: the DeD keys (one writer with the MCM) ----
    String keyStore = _PanelKeyStore(k)
    If keyStore != ""
        If _DeDKeyTaken(keyStore, i)
            Debug.Trace("[DeD_MCM] panel key " + k + " = " + i + " refused: another DeD key uses it -- S457 D3")
            Return False
        EndIf
        _SetDeDKey(keyStore, i, "panel")
        Return True
    EndIf
    ; ---- GS Poses (StorageUtil, None key) ----
    If StringUtil.Find(k, "gs.") == 0
        If k == "gs.who"   ; S544
            _gSet(k, "GSAnim.Who", i, 2, 1)
        ElseIf k == "gs.menposes"
            _gSet(k, "GSAnim.MenPoses", i, 1, 0)
        ElseIf k == "gs.narrem"
            StorageUtil.SetIntValue(None, "GSAnim.PoseNarrEmergent", b as Int)
        ElseIf k == "gs.narrpl"
            StorageUtil.SetIntValue(None, "GSAnim.PoseNarrPlayer", b as Int)
        ElseIf k == "gs.reactarb"
            StorageUtil.SetIntValue(None, "GSAnim.ReactArbitration", b as Int)
        ElseIf k == "gs.lanenarr"
            StorageUtil.SetIntValue(None, "GSAnim.PoseLane_narr", b as Int)
        ElseIf k == "gs.lanespeech"
            StorageUtil.SetIntValue(None, "GSAnim.PoseLane_pspeech", b as Int)
        ElseIf k == "gs.lanethought"
            StorageUtil.SetIntValue(None, "GSAnim.PoseLane_pthought", b as Int)
        ElseIf k == "gs.laneint"   ; S331
            StorageUtil.SetIntValue(None, "GSAnim.PoseLaneInterrupt", b as Int)
        ElseIf k == "gs.sangcad"
            StorageUtil.SetFloatValue(None, "GSAnim.NudgeInterval", f)
        ElseIf k == "gs.sheocad"
            StorageUtil.SetFloatValue(None, "GSAnim.T3Interval", f)
        ElseIf k == "gs.sangmethod"
            StorageUtil.SetIntValue(None, "GSAnim.SanguineSelectionMethod", _pClamp(i, 1, 1))
        ElseIf k == "gs.sheomethod"
            StorageUtil.SetIntValue(None, "GSAnim.SheogorathSelectionMethod", _pClamp(i, 1, 0))
        ElseIf k == "gs.sangsub"
            StorageUtil.SetIntValue(None, "GSAnim.SanguineSubject", _pClamp(i, 2, 0))
        ElseIf k == "gs.sheosub"
            StorageUtil.SetIntValue(None, "GSAnim.SheogorathSubject", _pClamp(i, 2, 0))
        ElseIf k == "gs.sangtgt"
            StorageUtil.SetIntValue(None, "GSAnim.SanguineTarget", _pClamp(i, 3, 0))
        ElseIf k == "gs.sheotgt"
            StorageUtil.SetIntValue(None, "GSAnim.SheogorathTarget", _pClamp(i, 3, 0))
        ElseIf k == "gs.sheosel"
            StorageUtil.SetIntValue(None, "GSAnim.SheoSelection", b as Int)
        ElseIf k == "gs.playertgt"
            StorageUtil.SetIntValue(None, "GSAnim.PlayerTargetable", b as Int)
        ElseIf k == "gs.sangnarr"
            StorageUtil.SetIntValue(None, "GSAnim.SanguineLane_narr", b as Int)
        ElseIf k == "gs.sangspeech"
            StorageUtil.SetIntValue(None, "GSAnim.SanguineLane_pspeech", b as Int)
        ElseIf k == "gs.sangthought"
            StorageUtil.SetIntValue(None, "GSAnim.SanguineLane_pthought", b as Int)
        ElseIf k == "gs.sheonarr"
            StorageUtil.SetIntValue(None, "GSAnim.SheogorathLane_narr", b as Int)
        ElseIf k == "gs.sheospeech"
            StorageUtil.SetIntValue(None, "GSAnim.SheogorathLane_pspeech", b as Int)
        ElseIf k == "gs.sheothought"
            StorageUtil.SetIntValue(None, "GSAnim.SheogorathLane_pthought", b as Int)
        ElseIf k == "gs.casecue"
            StorageUtil.SetIntValue(None, "GSAnim.CaseInCue", b as Int)
        Else
            Return False
        EndIf
        Return True
    EndIf
    ; S457: the framework switches and the Cum settings are not Baka's - they apply without it
    If k == "fw.enabled" || k == "fw.debuglog" || k == "fw.debugnotify" || k == "fw.gender" || k == "fw.futa" || StringUtil.Find(k, "cum.") == 0
        Return _PanelApplyModules(k, v, b, f, i)
    EndIf
    If !Main
        Return False
    EndIf
    ; ---- Framework (Settings page) ----
    If k == "fw.cooldown"
        Main.fNPCGlobalCooldown = f
    ElseIf k == "fw.panic"
        Int stuck = Main.PanicReset()
        Debug.Notification("Baka: emergency reset done - " + stuck + " actor(s) had a stuck state.")
    ElseIf k == "fw.panicclothes"   ; S498
        Int nBack = Main.ClothesPanicReturn()
        Debug.Notification("Baka: " + nBack + " item(s) returned from the holding chest.")
    ; ---- Baka Interactions ----
    ElseIf k == "bi.playertarget"   ; S467 Ask level: the row is a choice now (0 Off, 1 Ask first, 2 On)
        _SetPlayerTargetLevel(_pClamp(i, 2, 0))
    ElseIf k == "bi.pair"   ; S544
        _gSet(k, "SNBaka.Pair", i, 14, 1)
    ElseIf k == "cr.victims"
        _gSet(k, "SNBaka.CreatureVictims", i, 2, 0)
    ElseIf k == "bi.downacts"   ; S528
        _SetDownActsLevel(i)
    ElseIf k == "bi.companionpairs"   ; S522
        _SetCompPairLevel(i)
    ElseIf k == "bi.tears"
        Main.bAnimatedTearsEnabled = b
        If b && !Main.TearSpell
            Main.TearSpell = Game.GetFormFromFile(0x000802, "EmoTears4NPCs.esp") as Spell
        EndIf
    ElseIf k == "bi.mephcad"
        StorageUtil.SetFloatValue(None, "SNBaka.MephalaCadence", f)
    ElseIf k == "bi.molagcad"
        StorageUtil.SetFloatValue(None, "SNBaka.MolagBalCadence", f)
    ElseIf k == "bi.casecue"
        StorageUtil.SetIntValue(None, "SNBaka.CaseInCue", b as Int)
    ElseIf k == "bi.clothesmin"   ; S498b
        StorageUtil.SetFloatValue(None, "SNBaka.Clothes.MinSec", _pClampF(f, 300.0, 0.0))
        Debug.Trace("[DeD_MCM] clothes shortest hold = " + _pClampF(f, 300.0, 0.0) + " s (panel) -- S498b")
    ElseIf k == "bi.clothesmax"
        StorageUtil.SetFloatValue(None, "SNBaka.Clothes.MaxMin", _pClampF(f, 60.0, 1.0))
        Debug.Trace("[DeD_MCM] clothes longest hold = " + _pClampF(f, 60.0, 1.0) + " min (panel) -- S498b")
    ElseIf k == "bi.clothesplayer"
        StorageUtil.SetIntValue(None, "SNBaka.Clothes.PlayerStripsTimed", b as Int)
        Debug.Trace("[DeD_MCM] your strips follow the same rules = " + (b as Int) + " (panel) -- S498b")
    ElseIf k == "bi.slhold"
        StorageUtil.SetIntValue(None, "DeD.SLHold.On", b as Int)
        Debug.Trace("[DeD_MCM] Hold SexLab Starts = " + (b as Int) + " (panel) -- S470")
    ElseIf k == "bi.mephmethod"
        StorageUtil.SetIntValue(None, "SNBaka.MephalaSelectionMethod", _pClamp(i, 1, 1))
    ElseIf k == "bi.molagmethod"
        StorageUtil.SetIntValue(None, "SNBaka.MolagBalSelectionMethod", _pClamp(i, 1, 1))
    ElseIf k == "bi.mephsub"
        StorageUtil.SetIntValue(None, "SNBaka.MephalaSubject", _pClamp(i, 2, 0))
    ElseIf k == "bi.molagsub"
        StorageUtil.SetIntValue(None, "SNBaka.MolagBalSubject", _pClamp(i, 2, 0))
    ElseIf k == "bi.mephtgt" || k == "bi.molagtgt"
        i = _pClamp(i, 3, 0)
        If k == "bi.mephtgt"
            StorageUtil.SetIntValue(None, "SNBaka.MephalaTarget", i)
        Else
            StorageUtil.SetIntValue(None, "SNBaka.MolagBalTarget", i)
        EndIf
        If i == 1 && _PlayerTargetLevel() == 0   ; S467: Ask first stays Ask first
            ; "you only" needs player targeting on (the MCM handler's auto-enable)
            StorageUtil.SetIntValue(Game.GetPlayer(), "SNBaka.PlayerTargetPolicy", 1)
            Debug.Notification("Player targeting enabled (NPCs May Target You)")
        EndIf
    ElseIf k == "bi.reactarb"
        Main.bReactArbitration = b
    ElseIf k == "bi.lanenarr"
        StorageUtil.SetIntValue(None, "SNBaka.Action.Lane_narr", b as Int)
    ElseIf k == "bi.lanespeech"
        StorageUtil.SetIntValue(None, "SNBaka.Action.Lane_pspeech", b as Int)
    ElseIf k == "bi.lanethought"
        StorageUtil.SetIntValue(None, "SNBaka.Action.Lane_pthought", b as Int)
    ElseIf k == "bi.laneint"   ; S331
        StorageUtil.SetIntValue(None, "SNBaka.Action.LaneInterrupt", b as Int)
    ElseIf k == "bi.mephnarr"
        Main.bMephalaLaneNarr = b
    ElseIf k == "bi.mephspeech"
        Main.bMephalaLanePSpeech = b
    ElseIf k == "bi.mephthought"
        Main.bMephalaLanePThought = b
    ElseIf k == "bi.molagnarr"
        Main.bMolagBalLaneNarr = b
    ElseIf k == "bi.molagspeech"
        Main.bMolagBalLanePSpeech = b
    ElseIf k == "bi.molagthought"
        Main.bMolagBalLanePThought = b
    ElseIf k == "bi.sell"
        Main.bSellToSlavery = b
        If !b
            SkyrimNetApi.UnregisterAction("SellToSlavery")
        EndIf
    ElseIf k == "bi.follower"
        Main.bFollowerSlavery = b
        If !b
            SkyrimNetApi.UnregisterAction("EnslaveFollower")
        EndIf
    ElseIf k == "bi.slavedist"
        Main.fSlaveryPlayerDistance = f
    ElseIf k == "bi.tiedhours"
        Main.fTiedHours = f
    ElseIf k == "bi.execgate"
        _SetExecGateLevel(i)
    ElseIf k == "bi.selldest"   ; S456
        StorageUtil.SetIntValue(None, "SNBaka.SellDest", _pClamp(i, 2, 0))
    ElseIf k == "bi.enslavedest"   ; S456
        StorageUtil.SetIntValue(None, "SNBaka.EnslaveDest", _pClamp(i, 2, 0))
    ElseIf k == "bi.fsmknow"   ; S456 B5
        StorageUtil.SetIntValue(None, "SNBaka.FSMKnow", b as Int)
    ElseIf k == "bi.fsmbio"
        StorageUtil.SetIntValue(None, "SNBaka.FSMBio", b as Int)
    ; ---- Escalation & Struggle ----
    ElseIf k == "es.hug"
        Main.fHugLoopDuration = f
    ElseIf k == "es.molest"
        Main.fMolestLoopDuration = f
    ElseIf k == "es.kiss"
        Main.fKissLoopDuration = f
    ElseIf k == "es.touch"
        Main.fTouchLoopDuration = f
    ElseIf k == "es.stage"
        Main.fSequenceStageTimer = f
    ElseIf k == "es.resist"
        Main.bResistEnabled = b
    ElseIf k == "es.resistdiff"
        Main.fResistDifficulty = f
    ElseIf k == "es.struggle"   ; S453
        If i >= 0 && i <= 4
            _StruggleModeSet(i, "panel")
        EndIf
    ElseIf k == "es.levelscale"
        StorageUtil.SetFloatValue(None, "SNBaka.StruggleLevelScale", f)
        Debug.Trace("[SNBaka] panel: struggle level scaling = " + f + "% -- S453")
    ElseIf k == "es.npcescape"
        Main.fNPCEscapeChance = f
    ElseIf k == "es.npcstage"
        Main.fNPCStageTime = f
    ElseIf k == "es.grace"
        Main.fEscapeGraceDuration = f
        StorageUtil.SetFloatValue(Game.GetPlayer(), "SNBaka.EscapeGraceDuration", f)
    ElseIf k == "es.escwindow"
        Main.fEscalationWindow = f
    ElseIf k == "es.escdiff"
        Main.fEscalationDifficulty = f
    ElseIf k == "es.furniture"
        Main.bSpankFurnitureTriggers = b
    ElseIf k == "es.spanks"
        Main.SpankTatIntensity = f as Int
    ElseIf k == "es.heal"
        Main.SpankHealFactor = f as Int
        Main.ApplyFadeSettings()
    ElseIf k == "es.backend"
        Main.iSexBackend = i
        StorageUtil.SetIntValue(None, "SNBaka.SexBackend", i)   ; S534
    ElseIf k == "es.handoff"   ; S333
        StorageUtil.SetIntValue(None, "SNBaka.SceneHandoff", b as Int)
    ElseIf k == "es.expr"
        Main.bExpressionsEnabled = b
    ElseIf k == "es.exprint"
        Main.fExpressionIntensity = f
    ElseIf k == "cr.enable"
        Main.bCreatureEscalation = b
    ElseIf k == "cr.onpc"
        Main.bCreatureOnPlayer = b
    ElseIf k == "cr.combat"
        Main.bCreatureCombatAllowed = b
    ElseIf k == "cr.onhit"
        Main.bCreatureEscalateFollowersOnHit = b
    ElseIf k == "cr.scene"
        Main.bCreatureSceneAllowed = b
    ElseIf k == "cr.llmgate"
        Main.bLLMGateEscalation = b
    ElseIf k == "cr.tattooask"
        _S457Set("DeD.ST.SelectAsk", (b) as Int, "slavetats|selectask")
    ElseIf k == "cr.notify"
        Main.bShowNotifications = b
    ElseIf k == "cr.backend"
        Main.iCreatureBackend = i
    ElseIf k == "cr.success"
        Main.iCreatureSuccessPct = f as Int
    ElseIf k == "cr.hitchance"
        Main.iCreatureHitEngageChance = f as Int
    ElseIf k == "cr.struggle"
        Main.fCreatureStruggleDuration = f
    ElseIf k == "cr.grace"
        Main.fPostDefeatGraceDuration = f
    ElseIf k == "cr.group"
        Main.iCreatureGroupMaxSize = f as Int
    ElseIf k == "hu.onhit"
        Main.bHumanEscalateOnHit = b
    ElseIf k == "hu.hitchance"
        Main.iHumanHitEngageChance = f as Int
    ElseIf k == "ls.enable"
        Main.bLapSitEnabled = b
        If !b
            SkyrimNetApi.UnregisterAction("SitOnLap")
        EndIf
    Else
        Return False
    EndIf
    Return True
EndFunction

; The MCM menu handlers' clamp: an out-of-range index falls back to the row's default.
; S365 P4: the Extra Decal Source label (key SNBaka.CumExtraSource: -1 auto, 0 off, 1 OCum, 2 SlaveTats).
String Function _cumExtraLabel()
    Int k = StorageUtil.GetIntValue(None, "SNBaka.CumExtraSource", -1)
    If k == 0
        Return "Off"
    ElseIf k == 1
        Return "OCum"
    ElseIf k == 2
        Return "SlaveTats"
    EndIf
    Return "Auto"
EndFunction

String[] Function _cumExtraNames()
    String[] xs = New String[4]
    xs[0] = "Auto"
    xs[1] = "Off"
    xs[2] = "OCum"
    xs[3] = "SlaveTats"
    Return xs
EndFunction

; S521 Climax Visuals (text DRAFT, register 186): DeD.Cum.ClimaxFX 0 - 4 (S521c).
String[] Function _climaxFXNames()
    String[] xs = New String[5]
    xs[0] = "3D CumFX + OStrands"
    xs[1] = "3D CumFX Only"
    xs[2] = "OStrands Only"
    xs[3] = "Legacy: Cumshot (SexLab)"   ; S534 (the user: "leave it as a legacy option for only sexlab, and only on it's own")
    xs[4] = "All But Cumshot"
    Return xs
EndFunction

Int Function _pClamp(Int aiIndex, Int aiMax, Int aiDefault)
    If aiIndex < 0 || aiIndex > aiMax
        Return aiDefault
    EndIf
    Return aiIndex
EndFunction

; S328 (D-T7): the global DeD settings - the rail-foot Settings shows only these (plus the panel's own Look & Keys).
; Same rows, keys and side effects as the MCM Settings page's Framework + Maintenance sections.
String Function _PanelFrameworkGroups()
    ; S457 (module separation): the framework switches without Baka; the cooldown and the panic reset with it.
    String r = ""
    r = _pT("fw.enabled", "Enable Mod", _S457B("DeD.fw.enabled", 1), "Master switch for all Baka motion interactions.")
    If Main
        r += "," + _pS("fw.cooldown", "AI Action Cooldown", Main.fNPCGlobalCooldown, 0.0, 120.0, 5.0, "s", "Minimum real seconds between actions NPCs start on their own. Default 20s.")
    EndIf
    r += "," + _pT("fw.debuglog", "Enable Debug Logging", _S457B("DeD.fw.debuglog", 1), "Write this mod's detailed traces to the Papyrus log. Keep ON while testing/reporting issues (the log is how problems get diagnosed); turn OFF for less script-engine load during normal play.")
    r += "," + _pT("fw.debugnotify", "Debug Notifications", StorageUtil.GetIntValue(None, "GSAnim.DebugNotify", 0) == 1, "Show a corner notification when this framework's mode/pose reaction lanes fire (default off; a debugging aid).")
    If Main
        r += "," + _pBtn("fw.panic", "EMERGENCY: reset stuck actor states", "RUN")
        r += "," + _pBtn("fw.panicclothes", "EMERGENCY: return my clothes", "RUN")   ; S498
    EndIf
    ; S457 D3: the DeD keys (the same keys as the MCM's Settings > Keys). Text: DRAFT (register 144).
    String k = _pK("key.open", "Open DeD", StorageUtil.GetIntValue(None, "DeD.Key.Open", -1), "Opens the DeD menu on whoever you are looking at, like casting DeD Interact. In a sex scene: tap for the menu, hold for the spank ring.")
    If Main
        k += "," + _pK("key.spank", "Spank (in a scene)", StorageUtil.GetIntValue(None, "DeD.Key.Spank", -1), "During a sex scene: tap to spank the next partner, hold for the spank ring.")
    EndIf
    If Main   ; S487 (draft, register 165)
        k += "," + _pK("key.bakawheel", "Interaction wheel", StorageUtil.GetIntValue(None, "DeD.Key.BakaWheel", -1), "Opens the Baka interaction wheel on whoever you are looking at.")
    EndIf
    If _GSInstalled()
        k += "," + _pK("key.posering", "Pose ring", StorageUtil.GetIntValue(None, "DeD.Key.PoseRing", -1), "Hold to open the GS Poses ring.")
    EndIf
    k += "," + _pK("key.director", "Director", StorageUtil.GetIntValue(None, "DeD.Key.Director", -1), "Opens the DeD menu straight on the Director.")   ; S467 (draft)
    ; S457 Director Mode (DeDService reads these keys on each Director open). Text: DRAFT (register 143).
    String d = _pT("fw.director", "Director", StorageUtil.GetIntValue(None, "DeD.fw.Director", 1) == 1, "Show the Director button: pick an action, who does it, who it is done to, and why.")
    d += "," + _pS("fw.dirlead", "Thought lead", StorageUtil.GetFloatValue(None, "DeD.fw.DirectorLead", 1.5), 0.0, 5.0, 0.5, " s", "How long the Director waits after giving the subject their thought before the action starts.")
    Int p = 1
    While p <= 6
        String pd = ""
        If p == 1
            pd = "Short intentions you can pick without typing (VR)."
        EndIf
        d += "," + _pIn("fw.dirpreset" + p, "Intention preset " + p, StorageUtil.GetStringValue(None, "DeD.fw.DirectorPreset" + p, ""), pd)
        p += 1
    EndWhile
    ; S519f My settings (DeDService MySettings.cpp answers both rows; text: DRAFT, register 185)
    String ms = _pBtn("fw.myset.apply", "Apply my settings", "APPLY", "Every setting you change on this Settings page, in any module, is also kept outside your saves, in SKSE\\Plugins\\DeD_MySettings.ini (with MO2: in the overwrite folder). A new game, or a save that never had them, gets them once, shortly after it loads. This applies them to this game now.")
    ms += "," + _pBtn("fw.myset.forget", "Forget my settings", "FORGET", "Empties that file. This game keeps its settings; new games start from DeD's own defaults again.")
    ; S544: the global gender filter. The page draws it (Gender.tsx): the three lines, Apply to all modules, one line per module.
    String[] fu = new String[3]
    fu[0] = "Women"
    fu[1] = "Men"
    fu[2] = "Either"
    String gn = "{\"key\":\"fw.gender\",\"type\":\"gender\",\"label\":\"Who with whom\",\"value\":\"" + DeDService.GenderGet("choice", -1) + "\"}"
    gn += "," + _pC("fw.futa", "Futa characters count as", _pClamp(DeDService.GenderGet("futa", 0), 2, 0), fu, "How every gender setting reads a woman with a penis. A gender you set in SexLab counts first.")
    Return _pG("Who with whom", gn, False) + "," + _pG("Framework", r, False) + "," + _pG("My settings", ms, False) + "," + _pG("Hotkeys", k, False) + "," + _pG("Director", d, False) + "," + _pG("Dominance", _DomRows(), True)
EndFunction

; ---- S478: dominance (docs/specs/ded-dominance-spec.md section 6; wording draft, pending-approvals 156) ----
; key, StorageUtil name, DeDService setting, default, max (0 = a toggle)
String[] Function _DomKeys()
    String[] a = new String[10]
    a[0] = "on"
    a[1] = "traits"
    a[2] = "stronger"
    a[3] = "rank"
    a[4] = "level"
    a[5] = "combat"
    a[6] = "gender"
    a[7] = "temper"
    a[8] = "orc"
    a[9] = "creature"
    Return a
EndFunction

Float Function _DomDefault(String asKey)
    If asKey == "on" || asKey == "traits" || asKey == "temper"
        Return 1.0
    ElseIf asKey == "stronger" || asKey == "combat" || asKey == "creature"
        Return 10.0
    ElseIf asKey == "rank"
        Return 20.0
    ElseIf asKey == "level"
        Return 25.0
    ElseIf asKey == "gender"
        Return 6.0
    ElseIf asKey == "orc"
        Return 8.0
    EndIf
    Return 0.0
EndFunction

Float Function _DomGet(String asKey)
    Return StorageUtil.GetFloatValue(None, "DeD.fw.Dom." + asKey, _DomDefault(asKey))
EndFunction

Function _DomPush()
    String[] a = _DomKeys()
    Int n = 0
    While n < a.Length
        DeDService.DomSetting(a[n], _DomGet(a[n]))
        n += 1
    EndWhile
    Debug.Trace("[DeD_MCM] dominance settings pushed to DeDService (on=" + _DomGet("on") + ") -- S478")
EndFunction

String Function _DomRows()
    String d = _pT("dom.on", "Use the dominance score", _DomGet("on") >= 0.5, "Work out who feels stronger than whom from rank, level, fighting style, traits and the moment. Off: the AI judges it from the bios alone.")
    d += "," + _pT("dom.traits", "Traits decide", _DomGet("traits") >= 0.5, "A Dominant character always leads, a Submissive one always yields, whatever the score says.")
    d += "," + _pS("dom.stronger", "Stronger by", _DomGet("stronger"), 0.0, 40.0, 1.0, "", "How far ahead one must be to feel stronger.")
    d += "," + _pS("dom.rank", "Rank", _DomGet("rank"), 0.0, 40.0, 1.0, "", "Points for a ruler; court, leaders, guards and slaves get their share.")
    d += "," + _pS("dom.level", "Level", _DomGet("level"), 0.0, 50.0, 1.0, "", "Points at level 50, rising past it.")
    d += "," + _pS("dom.combat", "Fighting style", _DomGet("combat"), 0.0, 20.0, 1.0, "", "Points for a warrior; rangers, mages and thieves get less.")
    d += "," + _pS("dom.gender", "Men", _DomGet("gender"), 0.0, 20.0, 1.0, "", "Points for being a man.")
    d += "," + _pS("dom.orc", "Orcs", _DomGet("orc"), 0.0, 20.0, 1.0, "", "Points for being an Orc.")
    d += "," + _pS("dom.creature", "Large creatures", _DomGet("creature"), 0.0, 30.0, 1.0, "", "Points for a large creature.")
    d += "," + _pT("dom.temper", "Confidence and aggression", _DomGet("temper") >= 0.5, "A bold or aggressive character feels a little stronger.")
    Return d
EndFunction

; S340 (DeD Downed A3b leg 3, spec section 14): the first reload with the DeD Downed module armed (so Acheron is gone)
; clears every SNAcheron.* StorageUtil key the old bridge left on any actor, and the player's ghost flag the bridge
; could leave set; DeDDowned.dll has already restored the player's controls. Once per save (DeDService flag).
Function _DownedMigrate()
    If !DeDService.IsDownedModuleActive() || DeDService.IsDownedMigrated()
        Return
    EndIf
    Int n = StorageUtil.ClearAllPrefix("SNAcheron.")
    Game.GetPlayer().SetGhost(False)
    DeDService.SetDownedMigrated()
    Debug.Trace("[DeDDowned] MIGRATE: Acheron bridge state cleared - " + n + " SNAcheron.* key(s) removed, player ghost off -- S340")
EndFunction

; S342 (DeD Downed A4 leg 1, spec D-A58): Acheron may stay installed but switched off (its own MCM "Enabled"), or be
; removed. Each reload: report Acheron's toggle to DeDService (DeD Downed acts only while it is off), run the one-shot
; cleanup of saves that ran the bridge (spec 14), and while Acheron is installed but off, release whatever Acheron
; still holds (its cosave re-applies pacifies on every load) and keep the old bridge switched off.
Function _AcheronHandover()
    Bool installed = Game.IsPluginInstalled("Acheron.esm")
    Bool processing = False
    If installed
        processing = !Acheron.IsProcessingDisabled()
        DeDService.SetAcheronProcessing(processing)
    EndIf
    _DownedMigrate()
    If !installed || processing || !DeDService.IsDownedModuleActive()
        Debug.Trace("[DeDDowned] HANDOVER: Acheron installed=" + installed + " processing=" + processing + " DeD Downed active=" + DeDService.IsDownedModuleActive() + " -- S342")
        Return
    EndIf
    Int n = _ReleaseAllAcheron("Acheron switched off")
    StorageUtil.SetIntValue(Game.GetPlayer(), "SNAcheron.Enabled", 0)
    Debug.Trace("[DeDDowned] HANDOVER: Acheron is installed but switched off - DeD Downed active, " + n + " Acheron hold(s) released, bridge off -- S342")
EndFunction

; Everyone Acheron has defeated gets up (rescued + released); every Acheron pacify ends. Returns how many actors.
Int Function _ReleaseAllAcheron(String asWhy)
    Int n = 0
    Actor[] downed = Acheron.GetDefeated(False)
    Int i = 0
    While i < downed.Length
        If downed[i]
            Acheron.RescueActor(downed[i], True)
            Acheron.ReleaseActor(downed[i])
            n += 1
        EndIf
        i += 1
    EndWhile
    Actor[] calm = Acheron.GetPacified(False)
    i = 0
    While i < calm.Length
        If calm[i]
            Acheron.ReleaseActor(calm[i])
            n += 1
        EndIf
        i += 1
    EndWhile
    Debug.Trace("[DeDDowned] ACHERON-RELEASE (" + asWhy + "): " + downed.Length + " defeated rescued, " + calm.Length + " pacified released -- S342")
    Return n
EndFunction

; S465: the GS load-alias check after a load (S516: the self-test and Downed test starts are gone).
Event OnUpdate()
    If _gsLoadCheckNext    ; S465: GS Poses did not register at this load -> its load alias never ran; restart its quest
        _gsLoadCheckNext = False
        If DeDService.ModuleActive("gs-poses")
            Debug.Trace("[DeD] reload: gs-poses registered at the load -- S465")
        Else
            Quest q = Game.GetFormFromFile(0xD64, "SkyrimNet_AnimationsGS.esp") as Quest
            If q
                q.Stop()
                Utility.Wait(0.5)
                Bool ok = q.Start()
                Debug.Trace("[DeD] reload: gs-poses not registered 5 s after the load - GS load-alias quest restarted, start=" + ok + " -- S465")
            Else
                Debug.Trace("[DeD] reload: gs-poses not registered and no GS load-alias quest found -- S465")
            EndIf
        EndIf
    EndIf
    If StorageUtil.GetIntValue(None, "DeD.Test.Quiet", 0) == 1   ; S516: a quiet flag left by an old Downed test run is cleared
        StorageUtil.UnsetIntValue(None, "DeD.Test.Quiet")
        StorageUtil.StringListClear(None, "DeD.Test.Emitted")
        Debug.Trace("[DeD] a quiet flag left by an old test run was cleared -- S516")
    EndIf
EndEvent

; S457 (module separation): the panel rows that are not Baka's - the framework switches and the Cum module's settings.
Bool Function _PanelApplyModules(String k, String v, Bool b, Float f, Int i)
    If k == "fw.enabled"
        _S457Set("DeD.fw.enabled", (b) as Int, "fw|enabled")
    ElseIf k == "fw.debuglog"
        _S457Set("DeD.fw.debuglog", (b) as Int, "fw|debuglog")
    ElseIf k == "fw.gender"   ; S544: only the choice is kept here; the page writes each module's own setting, no module reads this
        Debug.Trace("[DeD] gender: the choice for every module " + DeDService.GenderGet("choice", -1) + " -> " + i + " (" + DeDService.PairWords(_pClamp(i, 14, 0)) + ") -- S544")
        DeDService.GenderSet("choice", _pClamp(i, 14, -1))
    ElseIf k == "fw.futa"
        Debug.Trace("[DeD] gender: futa characters count as " + DeDService.GenderGet("futa", 0) + " -> " + i + " (0 women, 1 men, 2 either) -- S544")
        DeDService.GenderSet("futa", _pClamp(i, 2, 0))
    ElseIf k == "fw.debugnotify"
        StorageUtil.SetIntValue(None, "GSAnim.DebugNotify", b as Int)
    ElseIf k == "cum.enable"
        _S457Set("DeD.Cum.Detection", (b) as Int, "cum|detection")
    ElseIf k == "cum.decal"
        Int[] vals = _decalSourceValues()
        If i < 0 || i >= vals.Length
            Return False
        EndIf
        _S457Set("DeD.Cum.DecalSource", vals[i], "cum|decalsource")
    ElseIf k == "cum.extra"
        If i < 0 || i > 3
            Return False
        EndIf
        StorageUtil.SetIntValue(None, "SNBaka.CumExtraSource", i - 1)
    ElseIf k == "cum.climaxfx"    ; S521: the Cum host re-arms the 3D CumFX bridge (CumFXArm)
        If i < 0 || i > 4
            Return False
        EndIf
        _S457Set("DeD.Cum.ClimaxFX", i, "cum|climaxfx")
    ElseIf k == "cum.more"
        _S457Set("DeD.Cum.MoreCum", (b) as Int, "cum|morecum")
    ElseIf k == "cum.hold"    ; S413
        StorageUtil.SetIntValue(None, "SNBaka.CumHoldDecals", b as Int)
    ElseIf k == "cum.draw"
        StorageUtil.SetIntValue(None, "SNBaka.CumDrawMissing", b as Int)
    ElseIf k == "cum.followup"
        _S457Set("DeD.Cum.FollowUp", (b) as Int, "cum|followup")
    ElseIf k == "cum.ambcad"
        StorageUtil.SetFloatValue(None, "SNBaka.CumAmbientCadence", f)
        If _CumOn() && _S457B("DeD.Cum.Detection", 1)
            _S457Notify("cum|cadence")    ; S365 leg 2
        EndIf
    ElseIf k == "cum.life"
        StorageUtil.SetFloatValue(None, "SNBaka.CumLifetimeMin", f)
        If _CumOn() && _S457B("DeD.Cum.Detection", 1)
            _S457Notify("cum|cadence")
        EndIf
    Else
        Return False
    EndIf
    Return True
EndFunction

; ============================================================================
; S457 (module separation): module settings in StorageUtil (None key). The Cum / FHU hosts and Baka read these keys;
; a change sends DeD_ModuleSettings "<module>|<key>" so the host re-arms what depends on it.
; ============================================================================
Bool Function _S457B(String asKey, Int aiDefault)
    Return StorageUtil.GetIntValue(None, asKey, aiDefault) == 1
EndFunction

Int Function _S457I(String asKey, Int aiDefault)
    Return StorageUtil.GetIntValue(None, asKey, aiDefault)
EndFunction

Function _S457Set(String asKey, Int aiValue, String asNote)
    StorageUtil.SetIntValue(None, asKey, aiValue)
    Debug.Trace("[DeD_MCM] module setting " + asKey + " = " + aiValue + " (" + asNote + ") -- S457")
    _S457Notify(asNote)
EndFunction

Function _S457Notify(String asArg)
    Int h = ModEvent.Create("DeD_ModuleSettings")
    If h
        ModEvent.PushString(h, "DeD_ModuleSettings")   ; S465: the handlers take (eventName, arg, num, sender); push all four
        ModEvent.PushString(h, asArg)
        ModEvent.PushFloat(h, 0.0)
        ModEvent.PushForm(h, Self)
        ModEvent.Send(h)
        Debug.Trace("[DeD_MCM] module settings event sent (" + asArg + ", 4 arguments) -- S465")
    EndIf
EndFunction

; A plugin in the load order (full or light); no GetFormFromFile, so no Papyrus error when it is absent.
; S457 L5: the SlaveTats module's page asks its host through a ModEvent (DeD_SlaveTatsHost.OnDeDSTRequest).
Function _STRequest(String asOp)
    Debug.Trace("[DeD_MCM] SlaveTats request " + asOp + " -> the module host -- S457 L5")
    Int h = ModEvent.Create("DeD_ST_Request")
    If h
        ModEvent.PushString(h, asOp)
        ModEvent.PushForm(h, None)
        ModEvent.PushForm(h, None)
        ModEvent.PushString(h, "mcm")
        ModEvent.Send(h)
    EndIf
EndFunction

; 0xRRGGBB as six lower-case hex digits (was SNBaka_SlaveTatsModule._IntToHex).
String Function _HexOf(Int aiColor)
    String hex = ""
    Int v = aiColor
    If v < 0
        v = 0
    EndIf
    Int divisor = 1048576
    While divisor > 0
        hex += StringUtil.GetNthChar("0123456789abcdef", (v / divisor) % 16)
        divisor = divisor / 16
    EndWhile
    Return hex
EndFunction

Bool Function _PluginUp(String asName)
    Return Game.GetModByName(asName) != 255 || Game.GetLightModByName(asName) != 65535
EndFunction

; The Cum page's old gate (OCum installed), now with the Cum module's own plugin.
Bool Function _CumOn()
    Return _PluginUp("DeD_Cum.esp") && _PluginUp("OCum.esp")
EndFunction

; The Fill Her Up page's old gate (FHU installed), now with the FHU module's own plugin.
Bool Function _FHUOn()
    Return _PluginUp("DeD_FHU.esp") && _PluginUp("sr_FillHerUp.esp")
EndFunction
