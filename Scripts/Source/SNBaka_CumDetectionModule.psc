Scriptname SNBaka_CumDetectionModule
; REV-96 Task 2: cum-detection module (recordless detection class -- module contract
; point 3, fomod.md section architecture). Extracted BEHAVIOR-PRESERVING from the
; REV-63/65 detection-triggers section of SkyrimNet_BakaIntegration.psc (the §64
; class: every handler signature and sentinel moved verbatim; only the call shape
; changed -- the motherboard's ModEvent handlers forward here, because ModEvents are
; Form-members and a recordless script can never receive a ModEvent dispatch).
; NO foreign types beyond what the moved code already used: SkyrimNet_BakaSL (our own
; SexLab bridge, compile-stubbed in tools\compile\local) and SkyrimNetApi.
;
; REV-117 CUM-V2 STATE LAYER (REV-115 Task 3, unblocked by the §127 re-dogfood):
; DeDService.* state-family writes ride EVERY cum application signal, gated on
; DeD_ServicePresent() (SKSE.GetPluginVersion probe; the wiring is inert without the
; DLL -- no error, no orphan writes, v1 behavior exactly). State family (module
; "cum", keys per service-dll.md §5):
;   cum.present          Bool, actor-keyed     -- TRUE while a cum effect persists
;   cum.last_location    String, actor-keyed   -- location literal (OCum Area domain
;                                                 or SL FX domain mouth/vagina/rectum)
;   cum.last_source      String, actor-keyed   -- "ocum" | "sexlab_pplus" | "sexlab_vanilla" | "sl_proxy"
;   cum.last_applied_rt  Float, actor-keyed    -- Utility.GetCurrentRealTime() at write
; Ambient timer rule (module "cum", rule "ambient"): cadence 60s (REV-122: was 120s --
; the first maintenance/expiry tick must land at 60s; maintenance recast, expiry
; and the ambient cue all ride this ONE clock), predicate class 1 (STATE_BOOL_TRUE)
; on cum.present, failsafe 600s, callback "sdb_cum_ambient_due".
; REV-127: the rule's time base is APPLICATION-ANCHORED -- the scheduler re-anchors
; the rule (age=0, next due=cadence) on the predicate's False->True rising edge, so
; the first ambient cue lands application + 60s (never mid-grid), and missed dues
; are SKIPPED, never drained as catch-up bursts (the 10-18 paired 1s-apart fires).
; The 600s failsafe re-anchors with it (a fresh application always gets its full
; window); if the failsafe DISARMS the rule mid-session, the next _WriteCumState
; re-arms it (AddTimerRule is key-deduped, so this is a no-op while the rule lives).
; Timer events arrive as the standard 4-slot ModEvent shape (EventPump.cpp):
; (eventName, strArg, numArg, sender) -- numArg 1 = expired (failsafe), 0 = due tick.
; VERBATIM-NARRATION GUARDRAIL (REV-117, in every touched cue): event text is written
; for the LLM to narrate VERBATIM -- never summarize, never paraphrase, never fold
; into other narration; the event text IS the narration.
;
;
; REV-122 CUM APPLIANCE AUTHORITY (matrix of record, cum-effects.md REV-122): WE
; apply/maintain the cum visual for the state's duration. Tier routing:
;   OCum present (OStim+OCum or SL+OCum) -> OCum DRIVE: call OCumMaleScript.
;     ApplyCum(target, target, area, 1, 1.0, "", 0) -- the GENERIC entry; the
;     location is a plain String ARGUMENT dispatched to per-area functions
;     (OCumMaleScript.psc L304-345, [035.00002] tree; ThreadID=0 = the
;     out-of-scene path). FINAL 0.b ANSWER: the visual is NOT spell-carried --
;     OCumSpell -> OCumEffect is ONLY a cleanup timer (OnEffectFinish cleans
;     out-of-scene, re-casts in-scene, OCumEffect.psc L7-13); the overlay itself
;     is applied by CumOntoArea -> ReadyOverlay (OCumMaleScript.psc L510-536),
;     so a bare Cast of their spell can NEVER produce a location-correct
;     visual. The drive point is the SCRIPT call, not the spell form. Quest
;     resolution: QUST EDIDs in OCum.esp -- "OCumQuest" carries OCumScript,
;     "OCumMaleQuest" carries OCumMaleScript (esp byte-census 2026-10-17);
;     Quest.GetQuest needs no hardcoded formIDs.
;   SL only (SLACS)  -> SexLab's own combo-spell overlays stand (sslActorLibrary
;     AddCum PPLUS L805 / ClearCum L834; persist-until-dispelled). When OCum is
;     present we REPLACE them (ClearCum first -- replace-not-stack, the
;     double-visual guard; also note SL AddCum re-called on an already-cummed
;     actor ESCALATES the texture tier 1->2, so we never re-AddCum).
;   neither         -> state-only (documented degradation).
;   SL proxy (no location) -> never claims overlay application (proxy rule of
;     record); state-only, no drive call.
; MAINTENANCE: ambient ticks are sender-None FOREVER (Scheduler.cpp L124/L149 --
; EventPump::Emit(rule.callbackEvent, nullptr, ...); rule/ambient ticks are not
; actor-addressed), so the wearer is CACHED at application: DeDService type-4
; "cum.wearer" state row (the native FormID slot) + a StorageUtil form pointer
; (None-keyed; PapyrusUtil cosave-persisted, StorageUtil.psc L80/L115) for the
; sender-None tick to find them. Lifetime N=10min (named constant, all expiry
; sites read it). Expiry (tick clock) and the 600s failsafe BOTH clear the
; visual AND the state (REV-117/120 shipped the failsafe as skip-only). Refresh:
; OCum tier recasts OCumSpell on the wearer each maintenance tick -- their own
; cleanup timer (MCM default 5min, OCumMCMScript L342) is SHORTER than our
; lifetime, and the recast resets its duration so OnEffectFinish never cleans
; before our expiry (their own in-scene re-cast pattern, OCumEffect.psc L12).
; OCum re-entry is INTENDED: our SL-leg drive calls their ApplyCum, which
; re-emits ocum_applied_cum (SendCumAppliedEvents, OCumMaleScript.psc L316) ->
; our handler re-writes state source as "ocum" (the visual IS OCum's now --
; correct tier for maintenance) and the cue double-fire is eaten by the shared
; 15s window.
; D5 STALE-STAMP CLAMP: SNBaka.LastCumCueRT is a GetCurrentRealTime float that
; PERSISTS in the cosave, and GetCurrentRealTime resets each launch -- a stamp
; from a longer-prior session reads as "future", so now - stamp < 15.0 locks
; the shared cum-cue window until the NEW session's clock passes the OLD
; session's stamp (up to hours). Same class as the rev-17 muse-stamp clamp
; (SkyrimNet_AnimationsGS.psc L1021, read-time clamp precedent). REV-122 clamps
; at every OnPlayerLoadGame (motherboard), BEFORE Setup() re-arms anything,
; plus the same-class player-keyed deadline stamps (class sweep, see
; ClampStaleRTStamps). NPC-keyed instances of the class cannot be enumerated
; at load (StorageUtil has no key walk) -- documented degradation, polish note.
;
; State: NONE of its own. All toggles (bEnabled, bCumDetectionEnabled, bSLProxyEnabled,
; iCumCueMode) remain the MOTHERBOARD'S Auto properties (the MCM reads them as
; Main.* -- moving them would be a structural MCM change, explicitly out of scope);
; they are read through the akHost parameter. The shared 15s cum-cue cooldown key
; (SNBaka.LastCumCueRT, None-keyed) is unchanged -- same key, same window, so the
; cooldown still spans the OCum events AND the SL proxy exactly as before.
;
; Logging: every sentinel goes through akHost._Log() -- identical strings, identical
; bDebugLog gating (sentinel parity per §67; the [SNBaka] tag is preserved verbatim
; so existing log greps keep working).

; ---- Presence probe (cached: GetFormFromFile on an ABSENT esp logs a hard Papyrus
; error, not a silent None -- the SNBakaSL.Absent-cache lesson). Absence is cached
; on the None key once. MOVED VERBATIM from the motherboard's _OCumInstalled. ----
Bool Function Installed() Global
    ; S316 fix: the absence used to be cached in StorageUtil on the None key, which rides the
    ; SAVE - a game first run without the mod never detected it after the mod was installed.
    ; The SKSE load-order lookup below is error-free when the plugin is absent, so no cache.
    If Game.GetModByName("OCum.esp") == 255 && Game.GetLightModByName("OCum.esp") == 65535
        Return False
    EndIf
    Return Game.GetFormFromFile(0x000800, "OCum.esp") != None
EndFunction

; ---- REV-122 D5: stale cosave real-time stamp clamp (load-time) ----
; GetCurrentRealTime() resets each launch, but StorageUtil stamps persist in
; the cosave -- a stamp written late in a LONGER prior session reads as
; "future" here, and every `now - stamp < window` check locks until the new
; session's clock passes the old stamp (up to hours). Same class as the rev-17
; muse-stamp clamp (SkyrimNet_AnimationsGS.psc L108-116/L1021 -- the precedent
; clamps at read; REV-122 clamps ONCE at load, BEFORE Setup() re-arms anything,
; which covers every read in the session at a single site). Called from the
; motherboard's OnPlayerLoadGame. CLASS SWEEP (fork Sources, 2026-10-17): the
; None-keyed LastCumCueRT is clamped directly; the same-class PLAYER-keyed
; deadline stamps (SNBaka.AutoGetUpDeadlineRT / SNBaka.DefeatGraceUntilRT /
; SNBaka.LastCreatureAttemptRT / SNBaka.LastHitRT / SNAcheron.FreshDownRT /
; SNAcheron.LastDefeatedRT) are clamped on PlayerRef. NPC-keyed instances of
; the class exist (Acheron/Baka downed flows stamp akVictim/akA1/akA2) but
; StorageUtil has no key walk -- they CANNOT be enumerated at load; their
; stale reads self-heal as the new session's clock advances past the old
; stamp, and the load-time latch resets already clear the owning flows.
; Documented degradation; polish note in cum-effects.md REV-122.
Function ClampStaleRTStamps(DeD_CumHost akHost) Global
    RebasePlayClock()    ; S365 leg 2: the play clock credits nothing for the load gap
    Float nowRT = Utility.GetCurrentRealTime()
    Int clamped = 0
    ; None-keyed shared cum-cue cooldown stamp (the two read sites: _FireCumCue
    ; and HandleSLStageEnd).
    Float stamp = StorageUtil.GetFloatValue(None, "SNBaka.LastCumCueRT", -999.0)
    If stamp > nowRT
        StorageUtil.SetFloatValue(None, "SNBaka.LastCumCueRT", 0.0)
        clamped += 1
        akHost._Log("[SNBaka] cum cue stamp clamped (stale cosave value): " + stamp + " > now=" + nowRT + " (REV-122 D5)")
    EndIf
    ; Player-keyed deadline stamps of the same class (sweep set; see header).
    Actor player = Game.GetPlayer()
    If player
        Int i = 0
        String[] sweep = New String[6]
        sweep[0] = "SNBaka.AutoGetUpDeadlineRT"
        sweep[1] = "SNBaka.DefeatGraceUntilRT"
        sweep[2] = "SNBaka.LastCreatureAttemptRT"
        sweep[3] = "SNBaka.LastHitRT"
        sweep[4] = "SNAcheron.FreshDownRT"
        sweep[5] = "SNAcheron.LastDefeatedRT"
        While i < sweep.Length
            Float pStamp = StorageUtil.GetFloatValue(player, sweep[i], -999.0)
            If pStamp > nowRT
                StorageUtil.SetFloatValue(player, sweep[i], 0.0)
                clamped += 1
                akHost._Log("[SNBaka] stale cosave stamp clamped (stale cosave value): key=" + sweep[i] + " " + pStamp + " > now=" + nowRT + " (REV-122 D5)")
            EndIf
            i += 1
        EndWhile
    EndIf
    If clamped > 0
        akHost._Log("[SNBaka] stale RT stamp clamp: " + clamped + " key(s) clamped at load (REV-122 D5)")
    EndIf
EndFunction

; S365 leg 2 (audit C4, user ruling): the cum lifetime is the user's setting -- minutes, 1-60, default 10
; (key SNBaka.CumLifetimeMin; DeD_MCM "Cum Lasts" + the panel settings row). Measured on the PLAY CLOCK
; (_PlayClock below: real play seconds, saved with the game, so sleeping / waiting / fast travel do not use it
; up and a relaunch does not reset it). Every expiry site reads this one function.
Float Function _CumLifetimeSec() Global
    Float m = StorageUtil.GetFloatValue(None, "SNBaka.CumLifetimeMin", 10.0)
    If m < 1.0
        m = 1.0
    ElseIf m > 60.0
        m = 60.0
    EndIf
    Return m * 60.0
EndFunction

; ---- REV-117: DeDService presence probe + cum.* state family ----
; DLL presence via SKSE.GetPluginVersion (SKSE.psc global native: "get a plugins
; version number, -1 if the plugin is not loaded"; in the island import set).
; REV-120 D1 FIX: the probe string is the plugin's DECLARED name -- "DeDService"
; (SKSEPluginDeclaration .Name, dll-source-ded __DeDServicePlugin.cpp L6), which
; is the name SKSE itself registers and logs (skse64.log: `loading plugin
; "DeDService"` / `plugin DeDService.dll (00000001 DeDService 01000000) loaded
; correctly`). REV-118 shipped "DeDService.dll", which GetPluginVersion can never
; resolve -> the state layer stayed inert both dogfood loads (§130 D1 receipts).
; Never cached: cheap, and a mid-session DLL state change (impossible in
; practice) stays honest. Returns -1 when absent; > 0 requires a real version.
Bool Function DeD_ServicePresent() Global
    Return SKSE.GetPluginVersion("DeDService") > 0
EndFunction

; Registers the cum.* state family + the ambient timer rule (module "cum").
; Idempotent (the DLL treats re-registration as update); called from the
; motherboard's _ArmModules() so it rides every arm/re-arm pass.
Function ArmStateLayer(DeD_CumHost akHost) Global
    If !DeD_ServicePresent()
        akHost._Log("[SNBaka] cum-v2 state layer: DeDService absent -- wiring inert (v1 behavior)")
        Return
    EndIf
    ; value types per DeDService.psc: 0=Int, 1=Float, 2=String, 3=Bool, 4=FormID
    DeDService.RegisterState("cum", "present", 3, True, "false")
    DeDService.RegisterState("cum", "last_location", 2, True, "")
    DeDService.RegisterState("cum", "last_source", 2, True, "")
    DeDService.RegisterState("cum", "last_applied_rt", 1, True, "0.0")
    ; REV-122: expiry clock + wearer cache. cum.expires_rt is the state
    ; lifetime deadline (now + _CumLifetimeSec()); cum.wearer is type 4
    ; (FormID slot, DeDService.psc L8) so the sender-None ambient tick can
    ; address the wearer (Scheduler.cpp L124/L149 -- rule ticks are never
    ; actor-addressed). The StorageUtil form pointer mirrors it for the
    ; sender-None callback leg.
    DeDService.RegisterState("cum", "expires_rt", 1, True, "0.0")
    DeDService.RegisterState("cum", "wearer", 4, True, "")
    ; S365 leg 2: the rule predicate (non-actor-keyed; TRUE while anyone is tracked) + the host pointer for
    ; the panel / NPC-action wipe path (the SNBaka.FHU.Host precedent).
    DeDService.RegisterState("cum", "any", 3, False, "false")
    StorageUtil.SetFormValue(None, "SNBaka.Cum.Host", akHost)
    ; ambient: cadence 60s (REV-122; was 120s -- first maintenance/expiry tick
    ; lands at 60s), class-1 (STATE_BOOL_TRUE on cum.present),
    ; failsafe 600s, callback sdb_cum_ambient_due (4-slot ModEvent shape).
    ; REV-161 4.4: the cadence is MCM-settable (key SNBaka.CumAmbientCadence,
    ; DEFAULT 60s = the historic cadence; read at every arm/re-arm -- the MCM
    ; slider accept re-arms the rule with the new value).
    ; S365 leg 2: Remove + Add (a cosave-restored rule from before leg 2 still carries the cum.present
    ; predicate and the 600 s failsafe; AddTimerRule alone is key-deduped and would keep it).
    _AdoptLegacyWearer()    ; S365 R3
    RearmAmbientRule()
    DeDService.SetStateBool(None, "cum.any", StorageUtil.FormListCount(None, "SNBaka.CumMarked") > 0)
    ; REV-129: get_ded_cum decorator -- MODULE-OWNED per cum-effects.md REV-128
    ; 1.1(a) + the §138 ownership ruling (module-specific state schema = module
    ; logic). Registered at arm so it rides every arm/re-arm pass (idempotent,
    ; same class as AddTimerRule). rc=0 = registered OK (Phase 6a.1 instrument).
    Int rcDedCum = SkyrimNetApi.RegisterDecorator("get_ded_cum", "SNBaka_CumDetectionModule", "GetDedCum")
    akHost._Log("[SNBaka] decorator register: get_ded_cum rc=" + rcDedCum + " (REV-129)")
    ; REV-132b: get_ded_cum_any decorator -- module-owned companion (cum-prompt
    ; -spec.md §3.3): the witness-eligibility read (any tracked actor in the
    ; observer's cell marked) WITHOUT exposing the full state JSON to rule
    ; operators. Same arm-site idempotence as get_ded_cum above.
    Int rcDedCumAny = SkyrimNetApi.RegisterDecorator("get_ded_cum_any", "SNBaka_CumDetectionModule", "GetDedCumAny")
    akHost._Log("[SNBaka] decorator register: get_ded_cum_any rc=" + rcDedCumAny + " (REV-132b)")
    akHost._Log("[SNBaka] cum-v2 state layer armed: cum.* registered + ambient rule (cadence / class-1 on cum.any / failsafe = lifetime + 2 cadences; S365 leg 2)")
EndFunction

; Single write point for every cum application signal (OCum events, P+ listener,
; vanilla keyword reconciliation, SL proxy). asLocation "" = unknown -> state
; records the source but leaves last_location empty.
; REV-122: also (re)arms the lifetime deadline and caches the wearer (type-4
; state row + None-keyed StorageUtil form pointer) for the sender-None ambient
; tick, and re-applies/maintains the visual per the tier matrix (_ApplyCumVisual)
; EXCEPT when asSource == "ocum" -- the OCum legs ADOPT the visual their own
; ApplyCum already applied (drive call only on SL legs; a second call would
; re-stack their overlays). The ocum_applied_cum re-entry from our own drive
; call re-lands here with source "ocum" -- that rewrite is the correct
; maintenance tier, and the shared 15s cue window eats the cue double-fire.
; REV-134d (R2, user-ruled): resolve the appliance lane from the SELECTED decal
; source (motherboard iDecalSource: 0=OCum default, 1=SexLab, 2=P+, 3=SLACS-2+SCO).
; "ocum" -> the OCum drive; anything else -> the SLACS lane. Degradation is honest:
; a selected-but-absent source falls back to the other lane when present, else the
; caller's scene-source tiering (state-only if that fails too). P+ note: AddCum IS
; P+'s native CumFX surface (the sexlab 0050/0550 appliance family), so selections
; 1/2/3 all drive the same SLACS-family lane -- the distinction is the source the
; user declares to apply and track (SLACS-2+SCO renders its replacer textures over
; the same spells when installed).
String Function _SelectedDecalLane(DeD_CumHost akHost, String asSceneSource) Global
    Int sel = 0
    If akHost
        sel = akHost.iDecalSource
    EndIf
    Bool ocumOK = Installed()
    Bool slOK = SkyrimNet_BakaSL.Installed()
    If sel == 0
        If ocumOK
            Return "ocum"
        ElseIf slOK
            Return "slacs"
        EndIf
    Else
        If slOK
            Return "slacs"
        ElseIf ocumOK
            Return "ocum"
        EndIf
    EndIf
    Return asSceneSource
EndFunction

; REV-134d (R3, user-ruled 2026-10-21): the More Cum EXPANSION MAP, verbatim
; intent. "back" in the ruling = OCum's "butt" area (user-confirmed same
; session). Returns a comma-joined area list ("" = no extras for this
; location). The old REV-133c map (throat/mouth -> face+chest; vaginal/anal
; -> thighs) is SUPERSEDED.
String Function _MoreCumExtras(String asLocation) Global
    If asLocation == "rectum" || asLocation == "ass" || asLocation == "anal"
        Return "butt,thighs"
    ElseIf asLocation == "vagina" || asLocation == "pussy"
        Return "belly,thighs"
    ElseIf asLocation == "hands"
        Return "chest"
    ElseIf asLocation == "throat"
        Return "face,mouth,chest"
    ElseIf asLocation == "face"
        Return "throat,mouth,chest"
    EndIf
    Return ""
EndFunction

Function _WriteCumState(DeD_CumHost akHost, Actor akTarget, String asLocation, String asSource, Actor akGiver = None) Global
    If !akTarget || !DeD_ServicePresent()
        Return
    EndIf
    DeDService.SetStateBool(akTarget, "cum.present", True)
    DeDService.SetStateString(akTarget, "cum.last_location", asLocation)
    DeDService.SetStateString(akTarget, "cum.last_source", asSource)
    StorageUtil.SetFormValue(akTarget, "DeD_Cum_LastGiver", akGiver)    ; S521: 3D CumFX compares its landing with the scene's
    ; REV-133 (cum-prompt-spec.md s9, the null contract): the LOCATION SET is
    ; accumulated as a StorageUtil string list (unique append, capped at 6 --
    ; the per-location bio construction's data source; the decorator's
    ; "locations" field reads THIS list and is therefore never null and never
    ; larger than 6 entries). cum.last_location stays the single newest write
    ; (the cue's wording source, unchanged).
    If asLocation != ""
        ; REV-133: unique-append with recency refresh via StringListFind/Remove
        ; (the PapyrusUtil StorageUtil API: Find/Remove, not Get/RemoveAt).
        If StorageUtil.StringListFind(akTarget, "DeD_Cum_Locations", asLocation) >= 0
            StorageUtil.StringListRemove(akTarget, "DeD_Cum_Locations", asLocation, True)
        ElseIf StorageUtil.StringListCount(akTarget, "DeD_Cum_Locations") >= 6
            DeDService.ChartClear(akTarget, "cum", StorageUtil.StringListGet(akTarget, "DeD_Cum_Locations", 0))    ; S520
            StorageUtil.StringListRemoveAt(akTarget, "DeD_Cum_Locations", 0)
        EndIf
        StorageUtil.StringListAdd(akTarget, "DeD_Cum_Locations", asLocation, False)
    EndIf
    Float pcNow = _AdvancePlayClock()    ; S365 leg 2 / R4: stamps are play-clock seconds
    If asLocation != ""
        DeDService.ChartMark(akTarget, "cum", asLocation, akGiver, 1.0, pcNow)    ; S520: the body chart ledger (per part)
    EndIf
    DeDService.SetStateFloat(akTarget, "cum.last_applied_rt", pcNow)
    StorageUtil.SetFloatValue(akTarget, "SNBaka.CumWriteRT", Utility.GetCurrentRealTime())    ; S499: the SL scene-end proxy
    StorageUtil.SetFloatValue(None, "SNBaka.CumAmbCuePC", pcNow)    ; S499b: the next ambient cue one interval after this application
    ; REV-122: expiry + wearer cache. Every application signal REFRESHES the
    ; deadline (latest-write-wins, matching how OCum re-entries extend the
    ; visual), and re-points the cache at the latest wearer.
    Float expiresRT = pcNow + _CumLifetimeSec()
    DeDService.SetStateFloat(akTarget, "cum.expires_rt", expiresRT)
    DeDService.SetStateFormID(akTarget, "cum.wearer", akTarget)
    StorageUtil.SetFormValue(None, "SNBaka.CumWearer", akTarget)
    _Track(akTarget)    ; S365 leg 2 (C3): per-actor tracking
    _HoldSexLabDecal(akTarget)    ; S365 G1: hold from the first moment (P2's SexLabApplyCum listener re-holds)
    _HoldOCumDecal(akTarget)    ; S413: an OCum effect still running from an earlier finish must not end on the new decal
    ; REV-132b: bio-fragment windowing (cum-prompt-spec.md §3.1, the 0171
    ; SADirt_PromptShow precedent): the show window REOPENS immediately on
    ; every application so state updates land in the next bio render without
    ; hygiene-style repetition; the ambient maintenance pass (60s tick)
    ; advances the open/close cadence (~1 min open per ~10 min marked).
    StorageUtil.SetFloatValue(akTarget, "DeD_Cum_PromptShowUntil", pcNow + 60.0)
    StorageUtil.SetFloatValue(akTarget, "DeD_Cum_PromptNextOpenRT", 0.0)
    StorageUtil.SetIntValue(akTarget, "DeD_Cum_PromptShow", 1)
    ; REV-122: visual drive per tier matrix. "ocum" = their ApplyCum already
    ; applied the overlay (adopt); every other source drives/replaces.
    ; REV-133c: the drive is now SCENE-SOURCE-TIERED (see _ApplyCumVisual).
    ; REV-134d (R2): the drive lane is the SELECTED decal source (the dropdown),
    ; resolved once here and shared by the primary drive + the More Cum extras.
    ; Adopt rule: an OCum-scene organic application with OCum selected keeps the
    ; adopt-no-drive behavior (OCum already drew its own overlay); any other
    ; selection drives the chosen appliance (the SLACS lane's replace-not-stack
    ; clears OCum textures first, per the REV-133c symmetric matrix).
    String lane = _SelectedDecalLane(akHost, asSource)
    If lane != "ocum" || asSource != "ocum"
        _ApplyCumVisual(akTarget, asLocation, lane)
    EndIf
    ; REV-133c Task 2.2 (register 24, ruled): MORE CUM -- when enabled, sex
    ; scenes generate cum decals on additional body parts. REV-134d (R3,
    ; user-ruled 2026-10-21): the EXPANSION MAP, verbatim intent --
    ;   anus    -> back + thighs   (OCum "back" == its "butt" area, user-confirmed)
    ;   vaginal -> belly + thighs
    ;   hands   -> chest
    ;   throat  -> face + mouth + chest
    ;   face    -> throat + mouth + chest
    ; SOURCE-AGNOSTIC: extras route through the SELECTED decal source's appliance
    ; (the lane above), regardless of scene source.
    ; PER-SOURCE HONESTY (named, never silently dropped): the OCum appliance
    ; draws every map area natively (OCumMaleScript.psc L323-343); the
    ; SLACS/P+ combo-spell appliance has exactly three flags (vaginal/oral/
    ; anal) -- extras outside those three are VISUAL NO-OPS on that lane
    ; (the state's location set still records them, so the ambient wording
    ; stays honest to what the OCum lane WOULD draw; on the SLACS lane the
    ; extras' own-area words appear only when a combo flag matches).
    ; RE-ENTRY HONESTY: the extra ApplyCum drives re-emit ocum_applied_cum,
    ; whose re-entry rewrites last_location to the extra area and joins it to
    ; DeD_Cum_Locations (decals ARE observable cum areas). No recursion: the
    ; extras are applied via _ApplyCumVisual directly -- the extra drive path
    ; never re-enters _WriteCumState's extras branch.
    If asLocation != "" && akHost && akHost.bMoreCumEnabled
        String extras = _MoreCumExtras(asLocation)
        If extras != ""
            String extraList = ""
            String[] areas = PapyrusUtil.StringSplit(extras, ",")
            Int i = 0
            While i < areas.Length
                If areas[i] != ""
                    _ApplyCumVisual(akTarget, areas[i], lane)
                    _AddLocation(akTarget, areas[i])    ; S365 R1
                    DeDService.ChartMark(akTarget, "cum", areas[i], akGiver, 1.0, pcNow)    ; S520
                    If extraList != ""
                        extraList = extraList + "+"
                    EndIf
                    extraList = extraList + areas[i]
                EndIf
                i += 1
            EndWhile
            akHost._Log("[SNBaka] More Cum: " + asLocation + " -> additional decals (" + extraList + ") via decal source " + akHost.iDecalSource + " (REV-134d)")
        EndIf
    EndIf
    ; REV-127: keep the ambient rule ALIVE across a mid-session failsafe disarm
    ; (600s after the last application the rule disarms itself; a later in-session
    ; application would otherwise run ambient-dead until the next game reload).
    ; AddTimerRule is key-deduped (Scheduler.cpp L66), so this is a no-op while
    ; the rule lives -- the re-arm only lands after a failsafe disarm.
    ; REV-161 4.4: the re-arm reads the MCM cadence key (default 60s).
    ; S365 leg 2 (C2): re-armed on EVERY application, so the failsafe runs from the LAST one.
    RearmAmbientRule()
    Debug.Trace("[SNBaka] cum marked: " + akTarget.GetDisplayName() + " at " + asLocation + " (" + asSource + "), clears in " + (_CumLifetimeSec() as Int) + "s of play (S365 leg 2)")
EndFunction

; ---- CUM DETECTION (OCum / OStim side) ----
; REV-65: handler signatures derived from the senders' ACTUAL ModEvent push
; sequences (statically re-confirmed from the installed trees, per the rev-64 root
; cause of record):
;   ocum_applied_cum (OCumMaleScript.psc L689-695, [035.00002] tree):
;     PushForm(Orgasmer), PushForm(Target), PushFloat(AmountML),
;     PushString(Area), PushString(SceneID)                 -- 5 args
;   ocum_applied_cum_npc_scene (same file, L697-704):
;     Form Orgasmer, Form Target, Int ThreadID, Float AmountML,
;     String Area, String SceneID                           -- 6 args
; The rev-63 4-slot (eventName, strArg, numArg, sender) shape was RETIRED.
; REV-65 bonus (user ruling): the TARGET (second Form push) is now recoverable --
; named-partner cue wording is PRIMARY; the rev-63 unnamed wording is the fallback
; only (Target == None guard).
; REV-96: this is the MOVED BODY of the motherboard's OnOCumApplied event (signature
; verbatim; the motherboard forwards Self + the event args).
Function HandleOCumApplied(DeD_CumHost akHost, Form akOrgasmer, Form akTarget, Float afAmountML, String asArea, String asSceneID) Global
    If !akHost.bEnabled || !akHost.bCumDetectionEnabled || !Installed()
        Return
    EndIf
    Actor orgasmer = akOrgasmer as Actor
    If !orgasmer || orgasmer.IsDead()
        Return
    EndIf
    Actor target = akTarget as Actor
    If _InRedraw(target, asArea)    ; S365 R2: per area -- a real second area of the same climax still lands
        Debug.Trace("[SNBaka] OnOCumApplied: redraw echo for " + target.GetDisplayName() + " -- not a new application (S365 leg 2)")
        Return
    EndIf
    ; REV-65 full-payload sentinel: reception verified at the ARGUMENT level.
    akHost._Log("[SNBaka] OnOCumApplied: orgasmer=" + orgasmer.GetDisplayName() + " target=" + (target as Form) + " amount=" + afAmountML + "ml area=" + asArea + " sceneID=" + asSceneID)
    ; REV-112: the Area string now reaches the fire path (location-variant
    ; dispatch, cum-effects v2 item 2 -- it was dropped here in v1).
    ; REV-126 EVENT-LEVEL SOURCE ENFORCEMENT (ownership ruling of record): the
    ; OCum Orgasmer payload is PER-EVENT (OCumMaleScript.psc L689-695/L697-704,
    ; PushForm(Orgasmer) first, one event per application), and a female
    ; non-futa source does not own our cues OR our state -- her application is
    ; SN-SexLab's lane entirely. Validated BEFORE the state write (REV-117's
    ; write-before-cue order is superseded here: her event writes nothing).
    _WriteCumState(akHost, target, asArea, "ocum", orgasmer)
    _FireCumCue(akHost, orgasmer, target, asArea)
    If _SelectedDecalLane(akHost, "ocum") == "ocum"
        _DrawMissingOCum(target, asArea)    ; S413 (player scenes only: OCum always draws in NPC scenes)
    EndIf
    _HideUnderGooSoon(target)    ; S521c
EndFunction

; REV-65: the npc_scene variant carries ThreadID as a 3rd (Int) push, so it needs its
; own 6-arg handler. Identical gating/cue logic; thread id is logged in the sentinel.
; REV-96: MOVED BODY of the motherboard's OnOCumAppliedNPCScene event.
Function HandleOCumAppliedNPCScene(DeD_CumHost akHost, Form akOrgasmer, Form akTarget, Int aiThreadID, Float afAmountML, String asArea, String asSceneID) Global
    If !akHost.bEnabled || !akHost.bCumDetectionEnabled || !Installed()
        Return
    EndIf
    Actor orgasmer = akOrgasmer as Actor
    If !orgasmer || orgasmer.IsDead()
        Return
    EndIf
    Actor target = akTarget as Actor
    If _InRedraw(target, asArea)    ; S365 R2: per area -- a real second area of the same climax still lands
        Debug.Trace("[SNBaka] OnOCumApplied: redraw echo for " + target.GetDisplayName() + " -- not a new application (S365 leg 2)")
        Return
    EndIf
    akHost._Log("[SNBaka] OnOCumApplied [npc-scene]: orgasmer=" + orgasmer.GetDisplayName() + " target=" + (target as Form) + " thread=" + aiThreadID + " amount=" + afAmountML + "ml area=" + asArea + " sceneID=" + asSceneID)
    ; REV-112: Area reaches the fire path here too (location-variant dispatch).
    ; REV-126: event-level source enforcement BEFORE the state write (same as
    ; the 5-arg handler -- the 6-arg payload is likewise per-event Orgasmer).
    _WriteCumState(akHost, target, asArea, "ocum", orgasmer)
    _FireCumCue(akHost, orgasmer, target, asArea)
    _HideUnderGooSoon(target)    ; S521c
EndFunction

; REV-112: location-variant dispatch (cum-effects v2 item 2, in-script Area
; dispatch per the REV-110 scout shape). One phrase per OCum Area literal --
; the OCumMaleScript.psc ApplyCum dispatch class (L323-343, [035.00002]):
; 11 literals (belly/butt/chest/face/feet/hands/mouth/rectum/thighs/throat/
; vagina). REV-118: phrases are the USER-EDITED WORDING OF RECORD (register
; entry 18 CLOSED at REV-118 -- user edits applied verbatim in the fork
; register copy, provenance: fork docs/pending-approvals.md L442-453,
; 2026-10-16 15:52).
; Returns "" for unknown/empty Area -> the caller falls back to the v1 wording.
; REV-127b (2026-10-18, register entry 18 RE-RULING, user-edited this
; exchange): the 11 literals now carry the RECEIVER's name ({{receiver}} =
; target.GetDisplayName(); akTarget param added -- wording plumbing only);
; the base sentence's "finishing all over {{receiver}}" class is REMOVED
; (receiver naming deferred to the literals); the unified example is the
; ONLY phrasing regardless of source framework (no OCum/SL mentions).
; Discrepancy repairs of record: literal 1's register text carried a stale
; "B" placeholder -- applied as {{receiver}} per the set's own convention;
; literal 3's "(chest if male)" is a user ANNOTATION, implemented as a
; receiver-sex wording selection (breasts/chest), not literal text.
; SL LEG LIMIT (stated): the StageEnd proxy has no Area signal and passes ""
; -- location-agnostic until the v2 state layer exists.
String Function _LocationPhrase(String asArea, Actor akTarget = None) Global
    String t = ""
    If akTarget
        t = akTarget.GetDisplayName()
    EndIf
    If asArea == "belly"
        Return "the cum splatters across " + t + "'s belly in thick ropes"
    ElseIf asArea == "butt"
        Return "the cum pumps across " + t + "'s ass, basting them with thick globules"
    ElseIf asArea == "chest"
        If akTarget && _SexOf(akTarget) == 0
            Return "the cum pumps across " + t + "'s chest, trickling sluggishly down their chest"
        EndIf
        Return "the cum pumps across " + t + "'s chest, trickling sluggishly down their breasts"
    ElseIf asArea == "face"
        Return "the cum shoots across " + t + "'s face in thick ropes"
    ElseIf asArea == "feet"
        Return "the cum gushes over " + t + "'s feet"
    ElseIf asArea == "hands"
        Return "the cum pumps out all over " + t + "'s hands"
    ElseIf asArea == "mouth"
        Return t + "'s mouth floods with jets of hot cum"
    ElseIf asArea == "rectum"
        Return "load after load of cum pumps deep into " + t + "'s ass"
    ElseIf asArea == "thighs"
        Return "the mess settling across " + t + "'s thighs"
    ElseIf asArea == "throat"
        Return "gouts of hot cum pump directly down " + t + "'s throat"
    ElseIf asArea == "vagina"
        Return "hot, thick cum is pumped deep into " + t + "'s pussy"
    EndIf
    Return ""
EndFunction

; REV-126: shared event-level source enforcement (ownership ruling of record:
; our lane = male/futa-source applications; SN-SexLab keeps female-source ones
; entirely -- no cue, no state write, no ambient debt). Validated against the
; EVENT'S OWN payload source (P+ SourceRef / OCum Orgasmer -- both per-event,
; verified against the senders), not the thread's resolved male. Interim
; actor-model rule unchanged from REV-118: male = _SexOf==0 (leveled-safe
; ActorBase->GetSex, motherboard L727); the SL futa signal (_sex==4) stays
; unrecoverable from a plain ActorBase here (futa honesty limit, REV-118).
; Returns True (no log) on a valid source; False with the ownership sentinel
; on a female non-futa source. None sources return False silently (the
; reconciliation leg's honest-skip case -- handled by its own logging).
Bool Function _EventSourceOwnsCum(DeD_CumHost akHost, Actor akSource) Global
    If akSource && _HasSchlong(akSource)    ; S365 G3: futas (TNG / SoS via OStim, P+ override) own cum too
        Return True
    EndIf
    If akSource
        akHost._Log("[SNBaka] female-source event declined (SN-SL lane) (REV-126): source=" + akSource.GetDisplayName())
    EndIf
    Return False
EndFunction

; REV-65: shared outbound leg for both OCum events (was inline in the rev-63 handler).
; Shared 15s cum-cue cooldown (with the SL proxy) -- HJ/FJ scenes loop over multiple
; givers and multi-fire; one narrator cue per 15s. Cooldown behavior is IDENTICAL to
; rev-63 (same key, same window, same write point) -- only the call shape changed.
; REV-96: MOVED VERBATIM from the motherboard's _FireCumCue.
; REV-112: asArea param added (location-variant wording; "" = fallback). The
; v1 dedupe/cooldown is UNTOUCHED; unknown areas and the no-target legs keep
; the v1 wording verbatim.
Function _FireCumCue(DeD_CumHost akHost, Actor orgasmer, Actor target, String asArea = "") Global
    ; REV-118 SOURCE-VALIDATION (register entry 19 note of record, user-edited:
    ; the location wordings "only make sense for male or futa characters
    ; cumming with/in/on a partner"). Interim actor-model rule: the SOURCE of a
    ; cum cue must be male (_SexOf==0, the repo's leveled-safe ActorBase ->
    ; GetSex precedent, motherboard L727). FUTA HONESTY (v1 limit): SexLab's
    ; futa signal (_sex==4) lives inside SL's internal gender model and is not
    ; recoverable from a plain ActorBase GetSex() here; OCum/P+ female sources
    ; are skipped. Futa handling = polish note (cum-effects.md REV-118).
    ; REV-126: BACKSTOP ONLY -- every caller now validates the event's own
    ; source BEFORE its state write (entry-point enforcement), so a decline
    ; here means a path was missed (or the reconciliation leg's honest None).
    ; The sentinel is the REV-126 ownership wording (state: declined events
    ; write nothing upstream).
    If !orgasmer    ; S365 G3: every caller validates its own source (trusted senders / _HasSchlong)
        akHost._Log("[SNBaka] _FireCumCue: female-source event declined (SN-SL lane) (REV-126 backstop)")
        Return
    EndIf
    Float nowRT = Utility.GetCurrentRealTime()
    If nowRT - StorageUtil.GetFloatValue(None, "SNBaka.LastCumCueRT", -999.0) < 15.0
        akHost._Log("[SNBaka] _FireCumCue: cue suppressed (shared 15s cum-cue cooldown)")
        Return
    EndIf
    StorageUtil.SetFloatValue(None, "SNBaka.LastCumCueRT", nowRT)
    String locPhrase = _LocationPhrase(asArea, target)
    If locPhrase
        akHost._Log("[SNBaka] _FireCumCue: location variant area=" + asArea)
    EndIf
    ; REV-127b (register entry 18 re-ruling + unified-only note, user-edited
    ; 2026-10-18): base sentence is "{{giver}} just came," and the literal
    ; carries the receiver; the "finishing all over X" class is REMOVED;
    ; the unified phrasing is the ONLY option regardless of source framework
    ; -- both mode branches produce the identical unified text (the MCM mode
    ; toggle no longer changes cue wording).
    ; S499b: the two mode branches were identical - one wording of record (REV-127b)
    String desc = orgasmer.GetDisplayName() + " just came."
    If target && locPhrase
        desc = orgasmer.GetDisplayName() + " just came, " + locPhrase + "."
    EndIf
    _Emit("sdb_cum_applied", desc, orgasmer, target)
EndFunction

; ---- SEXLAB ORGASM-HOOK PROXY (amendment 2a-ii; verdict of record: PROXY) ----
; SexLab has NO dedicated cum-state API (no event/faction/spell surface; its cum
; overlays are mesh/particle only). sslThreadModel.SendThreadEvent broadcasts
; "Hook<Name>" ModEvents carrying (thread_id, HasPlayer) for the stage/animation
; lifecycle; StageEnd covers stage completions including the orgasm stage. Evidence
; supports the PROXY case: the cue rides "a SexLab scene reached release" and NEVER
; claims overlay application. numArg = thread_id (first numeric push).
; REV-65: signature derived from the sender's ACTUAL pushes (sslThreadModel
; PPLUS V2.18.1, SetupThreadEvent: PushInt(thread_id), PushBool(HasPlayer) -- 2 args).
; REV-96: MOVED BODY of the motherboard's OnSLStageEnd event.
Function HandleSLStageEnd(DeD_CumHost akHost, Int aiThreadID, Bool abHasPlayer) Global
    ; S499 (script load + B1): this ran its whole chain on every stage end of every SexLab thread, and its proxy
    ; fallback announced "<name> just came." on ANY stage end with a male lead (mid-scene, no orgasm). Now: the
    ; keyword reconciliation (vanilla SL; P+ has its own ApplyCumFX listener) runs once per position per thread, and
    ; the proxy fallback moved to the scene end (HandleSLSceneEnd), only when nothing was written in the scene.
    If !akHost.bEnabled || !akHost.bCumDetectionEnabled || !akHost.bSLProxyEnabled || aiThreadID < 0
        Return
    EndIf
    If !SkyrimNet_BakaSL.Installed() || SkyrimNet_BakaSL._PplusDetected() == 1
        Return    ; P+: SexLabApplyCumFX writes the state (HandleSLApplyCumFX); re-writing re-AddCums
    EndIf
    _SLReconcile(akHost, aiThreadID, SkyrimNet_BakaSL.SLThreadPositions(aiThreadID), "stage end")
EndFunction

; S499: the vanilla-SL keyword reconciliation (REV-117 / REV-120 D2 rules kept): the first position carrying a Cum
; keyword that has not been reconciled in this thread gets the state write + the location cue. Returns True on a write.
Bool Function _SLReconcile(DeD_CumHost akHost, Int aiThreadID, Actor[] positions, String asWhen) Global
    If !positions || positions.Length == 0
        Return False
    EndIf
    Int p = 0
    While p < positions.Length
        Actor pos = positions[p]
        If pos && StorageUtil.GetIntValue(pos, "SNBaka.CumSLRecTid", -1) != aiThreadID
            String kloc = _SLKeywordLocation(pos)
            If kloc
                StorageUtil.SetIntValue(pos, "SNBaka.CumSLRecTid", aiThreadID)
                Actor slSrc = _ResolveThreadSource(positions)
                _WriteCumState(akHost, pos, kloc, "sexlab_vanilla", slSrc)
                _FireCumCue(akHost, slSrc, pos, kloc)
                Debug.Trace("[SNBaka] cum SL " + asWhen + ": thread " + aiThreadID + " " + pos.GetDisplayName() + " keyword-reconciled at " + kloc + " (once per thread, S499)")
                Return True
            EndIf
        EndIf
        p += 1
    EndWhile
    Return False
EndFunction

; S499 (B1): SexLab scene end. A last reconciliation pass (vanilla), then the proxy wording only when no position got
; a cum write during the scene (no keyword, no P+ ApplyCumFX, no OCum) and the lead has a schlong.
Function HandleSLSceneEnd(DeD_CumHost akHost, Int aiThreadID) Global
    If !akHost.bEnabled || !akHost.bCumDetectionEnabled || !akHost.bSLProxyEnabled || aiThreadID < 0
        Return
    EndIf
    If !SkyrimNet_BakaSL.Installed()
        Return
    EndIf
    Actor[] positions = SkyrimNet_BakaSL.SLThreadPositions(aiThreadID)
    If !positions || positions.Length == 0
        Return
    EndIf
    Bool wrote = False
    If SkyrimNet_BakaSL._PplusDetected() != 1
        wrote = _SLReconcile(akHost, aiThreadID, positions, "scene end")
    EndIf
    Int i = 0
    While i < positions.Length
        Actor a = positions[i]
        If a
            If _RecentRT(a, "SNBaka.CumWriteRT", 120.0)
                wrote = True
            EndIf
            StorageUtil.UnsetIntValue(a, "SNBaka.CumSLRecTid")
        EndIf
        i += 1
    EndWhile
    Actor lead = positions[0]
    If wrote || !lead || !_HasSchlong(lead)    ; S365 G3
        Debug.Trace("[SNBaka] cum SL scene end: thread " + aiThreadID + " - no proxy cue (written in scene " + wrote + ") (S499)")
        Return
    EndIf
    Float nowRT = Utility.GetCurrentRealTime()
    If nowRT - StorageUtil.GetFloatValue(None, "SNBaka.LastCumCueRT", -999.0) < 15.0
        Return
    EndIf
    StorageUtil.SetFloatValue(None, "SNBaka.LastCumCueRT", nowRT)
    String desc = lead.GetDisplayName() + " just came."    ; wording of record REV-127b
    Debug.Trace("[SNBaka] cum SL scene end: thread " + aiThreadID + " lead " + lead.GetDisplayName() + " -> sdb_cum_applied (SL proxy at scene end, S499)")
    _Emit("sdb_cum_applied", desc, lead, None)
EndFunction

; REV-120 D2: source resolution for the keyword-reconciliation leg (caller
; HandleSLStageEnd). Interim actor-model rule of record: the SOURCE is the
; first male position in the thread (_SexOf==0, the motherboard L727 leveled-
; safe ActorBase -> GetSex precedent). No male position -> None -> the cue is
; skipped honestly inside _FireCumCue (the per-target state write above the
; call still stands); the cue is never misattributed to the wearer/lead.
Actor Function _ResolveThreadSource(Actor[] akPositions) Global
    Int i = 0
    While i < akPositions.Length
        Actor a = akPositions[i]
        If a && _HasSchlong(a)    ; S365 G3
            Return a
        EndIf
        i += 1
    EndWhile
    Return None
EndFunction

; ---- REV-117: SL-SIDE LOCATION SIGNALS (cum-v2 wiring, REV-114 v2-map rows) ----
; Two flavors, both now location-capable (the v1 "location-agnostic SL" note is
; superseded -- REV-113b/REV-114 v2-map of record):
;   P+ (version >= 20000, BakaSL._PplusDetected==1): push-time signal -- the
;     SexLabApplyCumFX ModEvent (sslThreadModel.psc L2234-2238, PPLUS V2.18.1:
;     PushForm(TargetRef), PushForm(SourceRef), PushInt(aiType)). aiType from
;     sslActorLibrary: FX_VAGINAL=0, FX_ANAL=1, FX_ORAL=2. Vanilla 1.66b never
;     sends this event (0 ApplyCumFX hits in its tree -- listener idles there).
;   vanilla SL (base AE): KEYWORD-RECONCILIATION signal -- the AddCum combo
;     spells carry Cum{Vaginal,Oral,Anal}Keyword MagicEffect keywords on the
;     TARGET (readable post-hoc via HasMagicEffectWithKeyword), checked at cue
;     time from the stage-end proxy. Keywords resolve through SexLabFramework
;     .Config (sslSystemConfig) -- present on BOTH flavors (v166b L102-104,
;     PPLUS L2023-2033).
; The stage-end proxy DEMOTES to last-resort fallback: HandleSLStageEnd now
; tries, in order, P+/vanilla reconciliation (location-capable cue + state
; write per-position); the proxy wording fires only when reconciliation yields
; nothing (or is disabled -- bSLProxyEnabled still gates the whole SL leg).

; P+ listener: HandleSLApplyCumFX receives (TargetRef, SourceRef, aiType).
; Gated like every detection handler; idles harmlessly on vanilla SL.
Function HandleSLApplyCumFX(DeD_CumHost akHost, Form akTarget, Form akSource, Int aiType) Global
    If !akHost.bEnabled || !akHost.bCumDetectionEnabled || !SkyrimNet_BakaSL.Installed()
        Return
    EndIf
    If SkyrimNet_BakaSL._PplusDetected() != 1
        Return    ; vanilla never sends it; a stray delivery on vanilla is ignored
    EndIf
    Actor target = akTarget as Actor
    Actor source = akSource as Actor
    If !target || !source
        Return
    EndIf
    String loc = ""
    If aiType == 0
        loc = "vagina"
    ElseIf aiType == 1
        loc = "rectum"
    ElseIf aiType == 2
        loc = "mouth"
    EndIf
    akHost._Log("[SNBaka] OnSLApplyCumFX [P+]: source=" + source.GetDisplayName() + " target=" + target.GetDisplayName() + " aiType=" + aiType + " -> " + loc)
    ; REV-126 EVENT-LEVEL SOURCE ENFORCEMENT: validate the EVENT'S OWN SourceRef
    ; (the ModEvent payload, sslThreadModel.psc L2234-2238 -- not the thread's
    ; resolved male). SL itself only fires ApplyCumFX for male/futa sources
    ; (sslActorAlias.psc L921-923, _sex != 1 && _sex != 4), so this is
    ; defense-in-depth against a stray/foreign delivery -- but a female-source
    ; event is declined here too: cue AND state write (SN-SL lane).
    If !source    ; S365 G3: P+ fires ApplyCumFX only for male / futa sources (sslActorAlias) -- trusted
        Return
    EndIf
    _WriteCumState(akHost, target, loc, "sexlab_pplus", source)
    _FireCumCue(akHost, source, target, loc)
    _HideUnderGooSoon(target)    ; S521c
EndFunction

; Vanilla keyword reconciliation: returns the SL FX-domain location literal for
; akTarget if a Cum keyword effect is present, "" otherwise. Priority V > A > O
; mirrors sslActorLibrary.ApplyCumFX's own dispatch priority.
String Function _SLKeywordLocation(Actor akTarget) Global
    Return SkyrimNet_BakaSL.CumKeywordLocation(akTarget)    ; S420: SexLab's types live in the bridge
EndFunction

; ---- REV-122: CUM APPLIANCE AUTHORITY (visual drive + maintenance) ----
; Tier matrix of record (header + cum-effects.md REV-122). asLocation is our
; FX-domain literal ("vagina"|"rectum"|"mouth"). No drive call when the
; location is unknown or the source is the SL proxy (proxy never claims
; overlay application) -- state-only, documented degradation.
; REV-133c Task 2.1 (ruled): the appliance is tiered BY SCENE SOURCE, not by
; install order. OCum-source scenes (OStim/OCum events) use the OCum appliance;
; SL/P+ scenes use the SL overlay appliance (sl.ActorLib.AddCum combo spells).
; SLACS inventory note (2.2 ruling: resolved by what the decals actually
; draw): SLACS_2_SCO_v079_5 is a TEXTURE REPLACER -- verified present in the
; LoreRim modlist (build-time receipt, rev133c_presence.txt) -- it overrides
; the textures the SAME AddCum combo spells draw, so no runtime detection is
; needed or possible; base SL textures render when it is absent. Replace-
; not-stack is now SYMMETRIC: whichever appliance takes ownership drops the
; other system's visual first (OCum clean when SLACS takes over; SLACS
; ClearCum when OCum takes over). Maintenance re-drives never re-call SLACS
; AddCum (it ESCALATES the texture tier 1->2 on an already-cummed actor).
Function _ApplyCumVisual(Actor akTarget, String asLocation, String asSource) Global
    If !akTarget || !asLocation
        Return    ; state-only degradation (no location -> no overlay claim)
    EndIf
    If DeD3DCumFX.Ready() && DeD3DCumFX.GooCount(akTarget) > 0   ; S510: 3D CumFX's goo is the visual while it shows
        StorageUtil.SetIntValue(akTarget, "DeD_Cum_DecalAfterGoo", 1)
        StorageUtil.SetStringValue(akTarget, "DeD_Cum_DecalAfterGooLoc", asLocation)
        StorageUtil.SetStringValue(akTarget, "DeD_Cum_DecalAfterGooSrc", asSource)
        Debug.Trace("[SNBaka] cum visual: decals held for " + akTarget.GetDisplayName() + " (" + asLocation + ") - 3D CumFX goo shows -- S510")
        Return
    EndIf
    ; ---- OCum lane: OCum-source scenes (and any OCum re-drive) ----
    If asSource == "ocum"
        If Installed()
            If _OCumMale()
                ; OCumMaleScript.psc L303-345 (GPL -- cited, not copied): the
                ; generic entry; Area is a String argument dispatched to
                ; per-area overlay application (CumOntoArea L523-536).
                ; ThreadID=0 = the out-of-scene path. Re-emits ocum_applied_cum
                ; (L316) -> our own handler re-writes state source as "ocum"
                ; and the cue double-fire is eaten by the shared 15s window.
                ; REV-133c: area routed through _LocationNoun (our literals ->
                ; OCum's own nouns; OCum's own nouns pass through unchanged).
                String ocumArea = _OCumArea(asLocation)    ; S365 R9
                If ocumArea == ""
                    ocumArea = asLocation
                EndIf
                _MarkOCumDrive(akTarget, ocumArea)    ; S365 R2
                SNBaka_OCumBridge.ApplyCum(akTarget, ocumArea)
                _DrawMissingOCum(akTarget, ocumArea)    ; S413
                Return
            EndIf
        EndIf
        ; OCum lane degraded (OCum absent or quest unresolvable): fall
        ; through to the SLACS lane below -- documented degradation.
    EndIf
    ; ---- SLACS lane: SL/P+ scenes (the SL overlay appliance) ----
    If SkyrimNet_BakaSL.Installed()
        If SkyrimNet_BakaSL.HasActorLib()
            ; sslActorLibrary PPLUS L805/L834: AddCum(Actor, Vaginal, Oral,
            ; Anal) -- bool flags per area, spells persist-until-dispelled.
            ; REV-133c: throat resolves to the ORAL decal (the SLACS
            ; inventory question -- resolved by what the decals actually
            ; draw: the combo spells have exactly three flags).
            ; REV-134d GUARD: an area outside the three flags (face/belly/
            ; butt/thighs/chest/hands...) is a VISUAL NO-OP here -- and must
            ; ALSO skip the replace-not-stack clear below (a no-op that
            ; strips the OCum visual without drawing anything is NOT an
            ; honest drive). State-only, named, never silently dropped.
            Bool flagVag = asLocation == "vagina"
            Bool flagOral = asLocation == "mouth" || asLocation == "throat"
            Bool flagAnal = asLocation == "rectum" || asLocation == "ass"
            If flagVag || flagOral || flagAnal
                ; Replace-not-stack (symmetric): if OCum textures are on the
                ; wearer (stack case), drop them first -- SLACS becomes the sole
                ; visual authority for SL scenes (REV-133c matrix).
                If Installed() && _ExtraSource() != 1    ; S365 G4: OCum extras share the body with SexLab's decal
                    SNBaka_OCumBridge.Clean(akTarget)
                EndIf
                SkyrimNet_BakaSL.AddCum(akTarget, flagVag, flagOral, flagAnal)
            ElseIf (asLocation == "chest" || asLocation == "hands" || asLocation == "feet") && _SLACSPresent()
                ; S365 leg 2: SLACS draws breast / hand / foot overlays.
                _SLACSAddCum(akTarget, False, False, False, asLocation == "chest", asLocation == "hands", asLocation == "feet")
            Else
                _ApplyExtraDecal(akTarget, asLocation)    ; S365 G4: belly / thighs / butt / face ...
            EndIf
        EndIf
        ; SL present but ActorLib unresolvable: state-only degradation.
        Return
    EndIf
    ; ---- SL absent: OCum fallback appliance (documented degradation) ----
    If Installed()
        If _OCumMale()
            String ocumArea = _OCumArea(asLocation)    ; S365 R9
            If ocumArea == ""
                ocumArea = asLocation
            EndIf
            _MarkOCumDrive(akTarget, ocumArea)    ; S365 R2
            SNBaka_OCumBridge.ApplyCum(akTarget, ocumArea)
            _DrawMissingOCum(akTarget, ocumArea)    ; S413
        EndIf
    EndIf
    ; ---- Neither framework -> state-only (documented degradation) ----
EndFunction

; Tier removal: clears BOTH systems' visuals. Used by expiry and the 600s
; failsafe (the failsafe must not orphan the visual past lifetime).
Function _ClearCumVisual(Actor akTarget) Global
    If !akTarget
        Return
    EndIf
    StorageUtil.SetFloatValue(akTarget, "DeD_Cum_SelfClearRT", Utility.GetCurrentRealTime())    ; S365 echo guard
    StorageUtil.UnsetIntValue(akTarget, "DeD_Cum_DecalAfterGoo")    ; S510
    If DeD3DCumFX.Ready() && DeD3DCumFX.GooCount(akTarget) > 0   ; S510: 3D CumFX's goo goes with DeD's marking
        DeD3DCumFX.Clear(akTarget)
        Debug.Trace("[SNBaka] cum visual: 3D CumFX goo on " + akTarget.GetDisplayName() + " fades with the marking -- S510")
    EndIf
    If _SLACSPresent()
        ; S365 leg 2 (C9): SLACS clears its own overlays only on its Sexlab_ClearCum event.
        Int hc = ModEvent.Create("Sexlab_ClearCum")
        If hc
            ModEvent.PushForm(hc, akTarget)
            ModEvent.Send(hc)
        EndIf
    EndIf
    ; S365 G4: DeD's own SlaveTats cum decals + the OCum-extras flag.
    Int nst = StorageUtil.StringListCount(akTarget, "DeD_Cum_STApplied")
    If nst > 0 && _SlaveTatsPresent()
        Int ist = 0
        While ist < nst
            String[] pst = PapyrusUtil.StringSplit(StorageUtil.StringListGet(akTarget, "DeD_Cum_STApplied", ist), "|")
            If pst.Length == 2
                SlaveTats.simple_remove_tattoo(akTarget, pst[0], pst[1], ist == nst - 1, True)
            EndIf
            ist += 1
        EndWhile
    EndIf
    StorageUtil.StringListClear(akTarget, "DeD_Cum_STApplied")
    StorageUtil.UnsetIntValue(akTarget, "DeD_Cum_OCumDrawn")
    If Installed()
        SNBaka_OCumBridge.Clean(akTarget)
    EndIf
    SkyrimNet_BakaSL.ClearCum(akTarget)    ; no-op without SexLab
EndFunction

; OCum's main quest script answers (S420: OCum's types live in SNBaka_OCumBridge).
Bool Function _OCumMain() Global
    Return Installed() && SNBaka_OCumBridge.MainReady()
EndFunction

; REV-133c Task 2.3, leg 2: BATH-COMPLETION CLEAR (SLACS-2's DnB_CleanActorDirt,
; the 1-Form-push ModEvent from Dirty_BathingQuest.PlayBatheAnimation L140-145
; -- source-verified in SLACS_2_SCO_v079_5\Scripts\Source). The state + visual
; clear TOGETHER; only the WEARER OF RECORD is affected (a bath by anyone else
; touches nothing -- the singular-wearer state model). Registration is
; presence-gated on the motherboard (Game.IsPluginInstalled("SLACS_2_Plus_SCO.esp")).
Function HandleBathClean(DeD_CumHost akHost, Form akBathing) Global
    ; S365 leg 2: any tracked actor, not only the wearer of record.
    HandleBathWash(akHost, akBathing, "Dirt and Blood")
EndFunction

Bool Function _OCumMale() Global
    Return Installed() && SNBaka_OCumBridge.MaleReady()
EndFunction

; Ambient timer handler: sdb_cum_ambient_due, the standard 4-slot ModEvent shape -- numArg 1 = failsafe
; expired, 0 = due tick; sender None (rule ticks are not actor-addressed).
; S365 LEG 2 REWRITE: the tick walks EVERY tracked actor (newest last): dead / no longer marked -> drop;
; swimming / rain / snow -> clear (C6/C7); play-clock expiry -> clear; else maintenance (OCum recast + the
; SexLab P+ hold) and the prompt window. Then one subjectless ambient cue about the most recent marked actor.
; The failsafe (lifetime + 2 cadences after the LAST application) clears everyone left.
Function HandleCumAmbientDue(DeD_CumHost akHost, Float afNumArg, Form akSender) Global
    If !akHost.bEnabled || !akHost.bCumDetectionEnabled || !DeD_ServicePresent()
        Return
    EndIf
    _AdoptLegacyWearer()
    If afNumArg >= 1.0
        Debug.Trace("[SNBaka] sdb_cum_ambient_due: failsafe tick (numArg=" + afNumArg + ") -- clearing every tracked actor (S365 leg 2)")
        _ClearAll("failsafe")
        Return
    EndIf
    Float pc = _AdvancePlayClock()    ; S365 R4
    ; S499: per-pass constants (were re-resolved per actor inside the holds)
    Float cad = _CumTick()
    Spell ocSpell = None
    Bool slHold = False
    If _HoldsDecals()
        If Installed()
            ocSpell = SNBaka_OCumBridge.CumSpell()
        EndIf
        slHold = SkyrimNet_BakaSL.Installed() && SkyrimNet_BakaSL._PplusDetected() == 1
    EndIf
    Actor player = Game.GetPlayer()
    Actor nearW = None
    Int i = StorageUtil.FormListCount(None, "SNBaka.CumMarked")
    While i > 0
        i -= 1
        Actor a = StorageUtil.FormListGet(None, "SNBaka.CumMarked", i) as Actor
        If !a
            StorageUtil.FormListRemoveAt(None, "SNBaka.CumMarked", i)
        ElseIf !DeDService.GetStateBool(a, "cum.present", False) || a.IsDead()
            _ClearActor(a, "dead or no longer marked")
        Else
            Bool loaded = a == player || a.Is3DLoaded()
            String wash = _WashReasonL(a, loaded)
            If wash == "rain" || wash == "snow"
                ; S365 G2: one wet tick may be a doorway or a roof edge -- wait for a second one in a row.
                Int wet = StorageUtil.GetIntValue(a, "DeD_Cum_WetTicks", 0) + 1
                StorageUtil.SetIntValue(a, "DeD_Cum_WetTicks", wet)
                If wet < 2
                    Debug.Trace("[SNBaka] cum: " + a.GetDisplayName() + " in the " + wash + " (tick " + wet + " of 2) (S365 G2)")
                    wash = ""
                EndIf
            Else
                StorageUtil.UnsetIntValue(a, "DeD_Cum_WetTicks")
            EndIf
            If wash != ""
                _ClearActor(a, wash)
            ElseIf pc >= _ExpiresOf(a)
                _ClearActor(a, "timer ran out")
            ElseIf _ExpireParts(a, pc)    ; S520: each part clears alone
                _ClearActor(a, "every part's timer ran out")
            Else
                _MaintainPass(a, pc, cad, ocSpell, slHold)
                _AdvanceWindow(a, pc)
                If !nearW && loaded && (a == player || a.GetDistance(player) <= 4096.0)
                    nearW = a
                EndIf
            EndIf
        EndIf
    EndWhile
    If StorageUtil.FormListCount(None, "SNBaka.CumMarked") == 0
        DeDService.SetStateBool(None, "cum.any", False)
        StorageUtil.UnsetFormValue(None, "SNBaka.CumWearer")
        Return
    EndIf
    ; S499 (B5): only a marked actor near the player is noticed -- no cues about people in other cells.
    If !nearW
        Debug.Trace("[SNBaka] sdb_cum_ambient_due: no marked actor near the player - no ambient cue (S499)")
        Return
    EndIf
    ; S499b: the cue at most once per "Ambient Cue Interval" of play time, counted from the last application or cue
    Float lastCue = StorageUtil.GetFloatValue(None, "SNBaka.CumAmbCuePC", -1.0)
    If lastCue > pc
        lastCue = -1.0
    EndIf
    If lastCue >= 0.0 && pc - lastCue < _CumCadence()
        Debug.Trace("[SNBaka] sdb_cum_ambient_due: tick only - next ambient cue in " + ((_CumCadence() - (pc - lastCue)) as Int) + " s (S499b)")
        Return
    EndIf
    StorageUtil.SetFloatValue(None, "SNBaka.CumAmbCuePC", pc)
    Actor wearer = StorageUtil.GetFormValue(None, "SNBaka.CumWearer", None) as Actor
    If !wearer || wearer != nearW
        If !wearer || !(wearer == player || (wearer.Is3DLoaded() && wearer.GetDistance(player) <= 4096.0))
            wearer = nearW
        EndIf
    EndIf
    ; REV-133 pre-shaped ambient cue (entry 19 prefix + entry-26 pieces), REV-134a: RegisterEvent is the only
    ; emission (P2 trigger-bus class).
    String desc = _AmbientDesc(wearer)
    akHost._Log("[SNBaka] sdb_cum_ambient_due: ambient cue fired (sender=" + akSender + "; " + StorageUtil.FormListCount(None, "SNBaka.CumMarked") + " tracked; S365 leg 2)")
    _Emit("sdb_cum_ambient", desc, None, None)
    ; REV-134f: the MCM-gated follow-up narration (separate event type; plain marker desc).
    If akHost.bCumFollowUpNarration
        akHost._Log("[SNBaka] sdb_cum_ambient_due: follow-up prompt ON -- narration event fired (REV-134f)")
        _Emit("sdb_cum_ambient_narr", "[sdb_cum_ambient_narr] Follow-up narration moment for the ambient cum cue.", wearer, None)    ; S535b: the yaml names them
    EndIf
EndFunction

; ---- REV-133: THE PRE-SHAPED AMBIENT (Task 3.1; entry-26 phrase batch) ----
; Plain-text phrase pieces composed per-fire. Location nouns (the bio
; fragment's s9 table mirrored ONE-WORD-CLASS-SIMPLER for the one-line cue):
; a body-place noun per location key; unknown keys contribute nothing (the
; freshness phrase still lands). Freshness bands = the 0175 matrix of record.
String Function _LocationNoun(String asArea) Global
    If asArea == "belly"
        Return "belly"
    ElseIf asArea == "butt"
        Return "ass"
    ElseIf asArea == "chest"
        Return "chest"
    ElseIf asArea == "face"
        Return "face"
    ElseIf asArea == "feet"
        Return "feet"
    ElseIf asArea == "hands"
        Return "hands"
    ElseIf asArea == "mouth"
        Return "mouth"
    ElseIf asArea == "rectum"
        Return "ass"
    ElseIf asArea == "thighs"
        Return "thighs"
    ElseIf asArea == "throat"
        Return "throat"
    ElseIf asArea == "vagina"
        Return "pussy"
    EndIf
    Return ""
EndFunction

String Function _AmbientDesc(Actor wearer) Global
    String base = "Nearby characters notice that someone is covered in cum from a recent sexual encounter."
    If !wearer
        Return base
    EndIf
    String nm = wearer.GetDisplayName()
    If nm == ""
        Return base
    EndIf
    ; Location pieces: plain-English join over the accumulated set (REV-133;
    ; dedupe by noun so butt/rectum collapse, order = recency).
    String pieces = ""
    Int nLoc = StorageUtil.StringListCount(wearer, "DeD_Cum_Locations")
    Int iLoc = 0
    While iLoc < nLoc
        String noun = _LocationNoun(StorageUtil.StringListGet(wearer, "DeD_Cum_Locations", iLoc))
        If noun != "" && StringUtil.Find(pieces, noun) < 0
            If pieces != ""
                pieces = pieces + ", "
            EndIf
            pieces = pieces + noun
        EndIf
        iLoc += 1
    EndWhile
    ; Freshness band (the 0175 matrix of record; applied_rt==0 = not-yet-set ->
    ; fresh band, the s9 null contract's never-null default).
    Float appliedRT = DeDService.GetStateFloat(wearer, "cum.last_applied_rt", 0.0)
    Int fresh = (_PlayClock() - appliedRT) as Int    ; S365 leg 2: play clock
    If fresh < 0
        fresh = 0
    EndIf
    String freshPhrase = ""
    If fresh < 600
        freshPhrase = "still fresh"
    ElseIf fresh < 3600
        freshPhrase = "dried"
    Else
        freshPhrase = "an old, faded residue"
    EndIf
    ; Composition: entry 19's ruled prefix shape ("Nearby characters notice
    ; that ..."), wearer-named, freshness-banded, location-aware tail.
    String desc = "Nearby characters notice that " + nm + " is covered in cum"
    If pieces != ""
        desc = desc + " on the " + pieces
    EndIf
    desc = desc + " from a recent sexual encounter"
    If freshPhrase == "still fresh"
        desc = desc + ", still fresh"
    ElseIf freshPhrase == "dried"
        desc = desc + ", now dried"
    Else
        desc = desc + ", an old faded residue now"
    EndIf
    desc = desc + "."
    Return desc
EndFunction

; ==================================================================
; S365 LEG 2 (audit C1-C11, rulings of record: docs/specs/module-audit-s365.md section 7)
; ==================================================================
; Per-actor tracking: SNBaka.CumMarked (None-keyed form list, recency order, cap 8 -- the oldest is cleared when
; a 9th is marked). SNBaka.CumWearer stays the most recent marked actor (the ambient cue + panel default).
; The ambient rule's predicate is the non-actor-keyed Bool cum.any (TRUE while the list is non-empty), so stale
; per-actor cum.present rows from older saves can no longer hold the rule on. The rule is re-armed on EVERY
; application (failsafe = lifetime + 2 cadences after the LAST one), so a fresh application always gets its
; full timer (C2). cum.last_applied_rt / cum.expires_rt now hold PLAY-CLOCK seconds (names kept for the cosave).
; Sentinels are unconditional Debug.Trace lines tagged (S365 leg 2).

; S413: the clock's source is DeDService's unpaused play seconds (was Utility.GetCurrentRealTime, which runs on in menus
; and while the game is in the background).
Float Function _PlayNow() Global
    If DeD_ServicePresent()
        Return DeDService.GetPlaySeconds()
    EndIf
    Return Utility.GetCurrentRealTime()
EndFunction

Float Function _PlayClock() Global
    ; S365 R4: read-only (base + this session's play time since the last advance)
    Float now = _PlayNow()
    Float lastRT = StorageUtil.GetFloatValue(None, "DeD.PlayClockRT", -1.0)
    Float base = StorageUtil.GetFloatValue(None, "DeD.PlayClock", 0.0)
    If lastRT >= 0.0 && now > lastRT
        Return base + (now - lastRT)
    EndIf
    Return base
EndFunction

; S365 R4: the only writer (the tick + each application), so the saved base is never more than one cadence old.
Float Function _AdvancePlayClock() Global
    Float pc = _PlayClock()
    StorageUtil.SetFloatValue(None, "DeD.PlayClock", pc)
    StorageUtil.SetFloatValue(None, "DeD.PlayClockRT", _PlayNow())    ; S413
    Return pc
EndFunction

; Load-time: the real-time clock restarted (or a different save loaded) -- credit nothing for the gap.
Function RebasePlayClock() Global
    StorageUtil.SetFloatValue(None, "DeD.PlayClockRT", _PlayNow())    ; S413
EndFunction

; S499b: the ambient CUE interval (the setting "Ambient Cue Interval"; default 240 s, was 60 s - the user: the commenting
; "could be a bit oppressive"). The maintenance tick (washing, expiry, the decal holds) is _CumTick, 60 s, apart from it.
Float Function _CumCadence() Global
    Return StorageUtil.GetFloatValue(None, "SNBaka.CumAmbientCadence", 240.0)
EndFunction

Float Function _CumTick() Global
    Return 60.0
EndFunction

; The one arm site for the ambient rule (ArmStateLayer, every application, the MCM / panel sliders).
Function RearmAmbientRule() Global
    If !DeD_ServicePresent()
        Return
    EndIf
    DeDService.RemoveTimerRule("cum", "ambient")
    DeDService.AddTimerRule("cum", "ambient", _CumTick(), 1, None, "cum.any", _CumLifetimeSec() + 2.0 * _CumTick(), "sdb_cum_ambient_due")
EndFunction

Bool Function _IsTracked(Actor a) Global
    Return a && StorageUtil.FormListFind(None, "SNBaka.CumMarked", a) >= 0
EndFunction

Bool Function _IsMarked(Actor a) Global
    Return _IsTracked(a) && DeDService.GetStateBool(a, "cum.present", False)
EndFunction

Function _Track(Actor a) Global
    StorageUtil.FormListRemove(None, "SNBaka.CumMarked", a, True)
    StorageUtil.FormListAdd(None, "SNBaka.CumMarked", a, False)
    Int guard = 0
    While StorageUtil.FormListCount(None, "SNBaka.CumMarked") > 8 && guard < 16
        Actor old = StorageUtil.FormListGet(None, "SNBaka.CumMarked", 0) as Actor
        If old && old != a
            _ClearActor(old, "evicted (a ninth actor was marked)")
        Else
            StorageUtil.FormListRemoveAt(None, "SNBaka.CumMarked", 0)
        EndIf
        guard += 1
    EndWhile
    DeDService.SetStateBool(None, "cum.any", True)
EndFunction

; One actor's full clear: both visual lanes, the state rows, the prompt-window keys, the location list, the
; tracking entry; the wearer pointer moves to the next most recent actor.
Function _ClearActor(Actor a, String asReason) Global
    If !a
        Return
    EndIf
    _ClearCumVisual(a)
    DeDService.ClearActorState(a, "cum")
    DeDService.ChartClear(a, "cum", "")    ; S520: the body chart ledger
    StorageUtil.UnsetIntValue(a, "DeD_Cum_PromptShow")
    StorageUtil.UnsetFloatValue(a, "DeD_Cum_PromptShowUntil")
    StorageUtil.UnsetFloatValue(a, "DeD_Cum_PromptNextOpenRT")
    StorageUtil.StringListClear(a, "DeD_Cum_Locations")
    StorageUtil.FormListRemove(None, "SNBaka.CumMarked", a, True)
    Int n = StorageUtil.FormListCount(None, "SNBaka.CumMarked")
    If StorageUtil.GetFormValue(None, "SNBaka.CumWearer", None) == (a as Form)
        If n > 0
            StorageUtil.SetFormValue(None, "SNBaka.CumWearer", StorageUtil.FormListGet(None, "SNBaka.CumMarked", n - 1))
        Else
            StorageUtil.UnsetFormValue(None, "SNBaka.CumWearer")
        EndIf
    EndIf
    If n == 0
        DeDService.SetStateBool(None, "cum.any", False)
    EndIf
    Debug.Trace("[SNBaka] cum cleared: " + a.GetDisplayName() + " -- " + asReason + " (visual + state; " + n + " still tracked) (S365 leg 2)")
EndFunction

Function _ClearAll(String asReason) Global
    Int i = StorageUtil.FormListCount(None, "SNBaka.CumMarked")
    While i > 0
        i -= 1
        Actor a = StorageUtil.FormListGet(None, "SNBaka.CumMarked", i) as Actor
        If a
            _ClearActor(a, asReason)
        Else
            StorageUtil.FormListRemoveAt(None, "SNBaka.CumMarked", i)
        EndIf
    EndWhile
    StorageUtil.UnsetFormValue(None, "SNBaka.CumWearer")
    If DeD_ServicePresent()
        DeDService.SetStateBool(None, "cum.any", False)
    EndIf
EndFunction

; Upgrade path (once): a save from before leg 2 has a single wearer pointer and real-time stamps.
Function _AdoptLegacyWearer() Global
    If StorageUtil.GetIntValue(None, "SNBaka.CumS365Adopted", 0) == 1
        Return
    EndIf
    StorageUtil.SetIntValue(None, "SNBaka.CumS365Adopted", 1)
    Actor w = StorageUtil.GetFormValue(None, "SNBaka.CumWearer", None) as Actor
    If w && !w.IsDead() && DeDService.GetStateBool(w, "cum.present", False) && !_IsTracked(w)
        Float pc = _PlayClock()
        DeDService.SetStateFloat(w, "cum.last_applied_rt", pc)
        DeDService.SetStateFloat(w, "cum.expires_rt", pc + _CumLifetimeSec())
        _Track(w)
        Debug.Trace("[SNBaka] cum S365 upgrade: legacy wearer " + w.GetDisplayName() + " adopted into per-actor tracking (S365 leg 2)")
    EndIf
EndFunction

; ---- removal: water and weather ----
; Swimming anywhere; rain or snow (weather classification 2 / 3) on a loaded actor in an exterior cell. S365 G2:
; under a roof outdoors (DeDService.IsUnderRoof, a ray up from the head) stays dry (ruling R2: rain + snow,
; exterior only -- the SLACS rule).
String Function _WashReason(Actor a) Global
    If !a
        Return ""
    EndIf
    Return _WashReasonL(a, a.Is3DLoaded())
EndFunction

; S499: abLoaded passed in by the tick; an actor without 3D can't be swimming or rained on -- no further calls.
String Function _WashReasonL(Actor a, Bool abLoaded) Global
    String tw = StorageUtil.GetStringValue(None, "DeD.Test.Wash", "")    ; S367 self-test override
    If tw != ""
        Return tw
    EndIf
    If !abLoaded
        Return ""
    EndIf
    If a.IsSwimming()
        Return "swimming"
    EndIf
    If !a.IsInInterior() && a.GetSitState() == 0    ; S365 G2: seated = assumed sheltered
        Weather w = Weather.GetCurrentWeather()
        If w
            Int c = w.GetClassification()
            If (c == 2 || c == 3) && DeDService.IsUnderRoof(a)    ; S365 G2: sheltered
                Return ""
            EndIf
            If c == 2
                Return "rain"
            ElseIf c == 3
                Return "snow"
            EndIf
        EndIf
    EndIf
    Return ""
EndFunction

; ---- C1: hold the SexLab P+ decal for DeD's whole timer ----
; P+ (sslActorCumEffect.OnUpdate) removes each applied cum type once (GetCurrentGameRealTime - its
; SexLabLastAppliedTime<type> stamp) > fCumTimer (default 120 s). Refreshing the stamps on every tick keeps it on
; without re-applying (a re-AddCum would escalate the texture tier). Limit: a fCumTimer shorter than the tick
; cadence used to let P+ remove it between ticks; S365 G1: the stamp is written into the FUTURE (now + DeD's remaining
; time), so P+ only removes it fCumTimer after DeD's own expiry -- and DeD clears first.
Function _HoldSexLabDecal(Actor a) Global
    If !a || !_HoldsDecals() || !SkyrimNet_BakaSL.Installed() || SkyrimNet_BakaSL._PplusDetected() != 1    ; S413: the setting
        Return
    EndIf
    Int n = StorageUtil.IntListCount(a, "SexLabAppliedTextureList")
    If n <= 0
        Return
    EndIf
    Float remain = _ExpiresOf(a) - _PlayClock()
    If remain < 0.0
        remain = 0.0
    EndIf
    Float t = SexLabUtil.GetCurrentGameRealTime() + remain    ; S365 G1
    Int i = 0
    While i < n
        StorageUtil.SetFloatValue(a, "SexLabLastAppliedTime" + StorageUtil.IntListGet(a, "SexLabAppliedTextureList", i), t)
        i += 1
    EndWhile
EndFunction

; ---- SLACS (SLACS_2_Plus_SCO): its own overlays, its own ModEvents ----
Bool Function _SLACSPresent() Global
    Return Game.IsPluginInstalled("SLACS_2_Plus_SCO.esp")
EndFunction

; SLACS_Main registers Sexlab_AddCum -> AddCum(Form, Bool vaginal, oral, anal, breast, hand, foot, Actor source).
Function _SLACSAddCum(Actor a, Bool abVag, Bool abOral, Bool abAnal, Bool abBreast, Bool abHand, Bool abFoot) Global
    If !a || !_SLACSPresent()
        Return
    EndIf
    Int h = ModEvent.Create("Sexlab_AddCum")
    If h
        ModEvent.PushForm(h, a)
        ModEvent.PushBool(h, abVag)
        ModEvent.PushBool(h, abOral)
        ModEvent.PushBool(h, abAnal)
        ModEvent.PushBool(h, abBreast)
        ModEvent.PushBool(h, abHand)
        ModEvent.PushBool(h, abFoot)
        ModEvent.PushForm(h, None)
        ModEvent.Send(h)
    EndIf
EndFunction

; Redraw SLACS's overlays for the locations DeD still tracks (after SLACS's own timer cleared them).
Function _SLACSRedraw(Actor a) Global
    Bool v = StorageUtil.StringListFind(a, "DeD_Cum_Locations", "vagina") >= 0
    Bool o = StorageUtil.StringListFind(a, "DeD_Cum_Locations", "mouth") >= 0 || StorageUtil.StringListFind(a, "DeD_Cum_Locations", "throat") >= 0 || StorageUtil.StringListFind(a, "DeD_Cum_Locations", "face") >= 0
    Bool an = StorageUtil.StringListFind(a, "DeD_Cum_Locations", "rectum") >= 0
    Bool b = StorageUtil.StringListFind(a, "DeD_Cum_Locations", "chest") >= 0
    Bool hd = StorageUtil.StringListFind(a, "DeD_Cum_Locations", "hands") >= 0
    Bool f = StorageUtil.StringListFind(a, "DeD_Cum_Locations", "feet") >= 0
    If v || o || an || b || hd || f
        StorageUtil.SetFloatValue(a, "DeD_Cum_RedrawRT", Utility.GetCurrentRealTime())
        _SLACSAddCum(a, v, o, an, b, hd, f)
        Debug.Trace("[SNBaka] cum SLACS redraw: " + a.GetDisplayName() + " (SLACS timer ran out, DeD timer still running) (S365 leg 2)")
    EndIf
EndFunction

; Echo guards (both read real time within one session only; a negative delta = a stale stamp = no guard).
Bool Function _RecentRT(Actor a, String asKey, Float afWindow) Global
    Float d = Utility.GetCurrentRealTime() - StorageUtil.GetFloatValue(a, asKey, -9999.0)
    Return d >= 0.0 && d < afWindow
EndFunction

; ---- C8: other mods' clears ----
; P+ SexLabClearCum(Form actor, Int type): its timer, its swim clean, SkyrimNet-SexLab's clean action, any
; ClearCum caller. Reconcile after the sender settles (SkyrimNet-SexLab clears everything, then re-adds the
; places left) instead of mirroring events one by one.
Function HandleSexLabClearCum(DeD_CumHost akHost, Form akActor, Int aiType) Global
    Actor a = akActor as Actor
    If !a || !akHost.bEnabled || !akHost.bCumDetectionEnabled || !_IsTracked(a)
        Return
    EndIf
    If _RecentRT(a, "DeD_Cum_SelfClearRT", 3.0) || _RecentRT(a, "DeD_Cum_RedrawRT", 3.0)
        Return    ; our own clear / redraw echo
    EndIf
    If StorageUtil.GetIntValue(a, "DeD_Cum_ReconcilePending", 0) == 1
        Return
    EndIf
    StorageUtil.SetIntValue(a, "DeD_Cum_ReconcilePending", 1)
    Utility.Wait(1.5)
    StorageUtil.UnsetIntValue(a, "DeD_Cum_ReconcilePending")
    If !_IsTracked(a)
        Return
    EndIf
    String wash = _WashReason(a)
    If wash != ""
        _ClearActor(a, wash + " (SexLab cleaned it)")
        Return
    EndIf
    If StorageUtil.IntListCount(a, "SexLabAppliedTextureList") <= 0
        _ClearActor(a, "cleaned off by another mod (SexLab clear, type " + aiType + ")")
        Return
    EndIf
    Bool hasV = StorageUtil.IntListFind(a, "SexLabAppliedTextureList", 0) >= 0
    Bool hasA = StorageUtil.IntListFind(a, "SexLabAppliedTextureList", 1) >= 0
    Bool hasO = StorageUtil.IntListFind(a, "SexLabAppliedTextureList", 2) >= 0
    Int i = StorageUtil.StringListCount(a, "DeD_Cum_Locations")
    Int dropped = 0
    While i > 0
        i -= 1
        String loc = StorageUtil.StringListGet(a, "DeD_Cum_Locations", i)
        If (loc == "vagina" && !hasV) || (loc == "rectum" && !hasA) || ((loc == "mouth" || loc == "throat") && !hasO)
            StorageUtil.StringListRemoveAt(a, "DeD_Cum_Locations", i)
            dropped += 1
        EndIf
    EndWhile
    Debug.Trace("[SNBaka] cum reconcile: " + a.GetDisplayName() + " SexLab clear -- " + dropped + " place(s) dropped, SexLab still shows V=" + hasV + " A=" + hasA + " O=" + hasO + " (S365 leg 2)")
EndFunction

; SLACS Sexlab_ClearCum(Form actor): its timer, rain or swim clean (SLACS_CumEffectHandler.OnUpdate).
Function HandleSLACSClearCum(DeD_CumHost akHost, Form akActor) Global
    Actor a = akActor as Actor
    If !a || !akHost.bEnabled || !akHost.bCumDetectionEnabled || !_IsTracked(a)
        Return
    EndIf
    If _RecentRT(a, "DeD_Cum_SelfClearRT", 3.0)
        Return    ; our own clear's echo
    EndIf
    Utility.Wait(0.5)
    If !_IsTracked(a)
        Return
    EndIf
    String wash = _WashReason(a)
    If wash != ""
        _ClearActor(a, wash + " (SLACS cleaned it)")
        Return
    EndIf
    _SLACSRedraw(a)    ; SLACS's own timer: ours still runs (ruling R1)
EndFunction

; Bathing in Skyrim (BiS_WashActorFinish / BiS_CleanActorDirt) and Dirt and Blood (DnB_CleanActorDirt).
Function HandleBathWash(DeD_CumHost akHost, Form akActor, String asSource) Global
    Actor a = akActor as Actor
    If !a || !akHost.bEnabled || !akHost.bCumDetectionEnabled || !_IsTracked(a)
        Return
    EndIf
    _ClearActor(a, "bathed (" + asSource + ")")
EndFunction

; ---- C11: the cloth ----
; DeD_CumCloths.json (SKSE\Plugins\StorageUtilData, PapyrusUtil JSON): stringList "cloths" of "Plugin|0xFormID".
; Defaults when the file is missing or empty: the vanilla Linen Wrap (Skyrim.esm 0x034CD6) and Bathing in
; Skyrim's Wash Rag (mzinWashRag, Bathing in Skyrim.esp 0x00004C).
Int Function _HexToInt(String s) Global
    String digits = "0123456789abcdef"
    Int n = StringUtil.GetLength(s)
    Int i = 0
    If n > 1 && (StringUtil.Substring(s, 0, 2) == "0x")
        i = 2
    EndIf
    Int v = 0
    While i < n
        Int d = StringUtil.Find(digits, StringUtil.GetNthChar(s, i))
        If d < 0
            Return v
        EndIf
        v = v * 16 + (d % 16)
        i += 1
    EndWhile
    Return v
EndFunction

Form Function _ClothFrom(String asPlugin, Int aiFormID) Global
    If asPlugin == "" || !Game.IsPluginInstalled(asPlugin)
        Return None
    EndIf
    Return Game.GetFormFromFile(aiFormID, asPlugin)
EndFunction

Form Function _FindCloth(Actor akHolder) Global
    If !akHolder
        Return None
    EndIf
    Int n = JsonUtil.StringListCount("DeD_CumCloths.json", "cloths")
    Int i = 0
    While i < n
        String[] p = PapyrusUtil.StringSplit(JsonUtil.StringListGet("DeD_CumCloths.json", "cloths", i), "|")
        If p.Length == 2
            Form f = _ClothFrom(_CTrim(p[0]), _HexToInt(_CTrim(p[1])))
            If f && akHolder.GetItemCount(f) > 0
                Return f
            EndIf
        EndIf
        i += 1
    EndWhile
    If n <= 0
        Form lw = _ClothFrom("Skyrim.esm", 0x034CD6)
        If lw && akHolder.GetItemCount(lw) > 0
            Return lw
        EndIf
        Form wr = _ClothFrom("Bathing in Skyrim.esp", 0x00004C)
        If wr && akHolder.GetItemCount(wr) > 0
            Return wr
        EndIf
    EndIf
    Return None
EndFunction

String Function _CTrim(String s) Global
    Int n = StringUtil.GetLength(s)
    Int a = 0
    While a < n && _IsBlank(StringUtil.GetNthChar(s, a))
        a += 1
    EndWhile
    Int b = n
    While b > a && _IsBlank(StringUtil.GetNthChar(s, b - 1))
        b -= 1
    EndWhile
    If b <= a
        Return ""
    EndIf
    Return StringUtil.Substring(s, a, b - a)
EndFunction

Bool Function _IsBlank(String c) Global
    Return c == " " || c == "\t" || c == "\n" || c == StringUtil.AsChar(13)
EndFunction

; SkyrimNet-SexLab sync (ruling R4): their record ends with ours. Their places: mouth / pussy / ass / all.
Function _SyncSNSexLab(Actor a, String asPart) Global
    If !a || !Game.IsPluginInstalled("SkyrimNet_SexLab.esp")
        Return
    EndIf
    String sn = ""
    If asPart == "all"
        sn = "all"
    ElseIf asPart == "vagina"
        sn = "pussy"
    ElseIf asPart == "rectum" || asPart == "butt"
        sn = "ass"
    ElseIf asPart == "mouth" || asPart == "throat"
        sn = "mouth"
    EndIf
    If sn == ""
        Return
    EndIf
    If SkyrimNet_SexLab_Decorators.CumParts(a) == ""
        Return
    EndIf
    String left = SkyrimNet_SexLab_Decorators.CumClear(a, sn)
    Debug.Trace("[SNBaka] cum wipe: SkyrimNet-SexLab record cleared (" + sn + ") for " + a.GetDisplayName() + ", their places left: '" + left + "' (S365 leg 2)")
EndFunction

String Function _WipeStyle(Actor akWiper, Actor akTarget, String asStyle) Global
    String s = _CTrim(asStyle)
    If s == "roughly" || s == "normally" || s == "gently"
        Return s
    EndIf
    If akWiper != akTarget && akWiper.IsHostileToActor(akTarget)
        Return "roughly"
    EndIf
    Return "gently"
EndFunction

; The one wipe routine (the panel tile and the NPC action). Returns "" on success, else the refusal reason.
; asPart: "all" or one marked location (SkyrimNet-SexLab words pussy / ass accepted); unknown -> "all".
String Function WipeCum(Actor akWiper, Actor akTarget, String asPart, String asStyle) Global
    If !akWiper || !akTarget
        Return "no one to wipe"
    EndIf
    If !_IsMarked(akTarget)
        Debug.Trace("[SNBaka] cum wipe REFUSED: " + akTarget.GetDisplayName() + " has no cum on them (S365 leg 2)")
        Return "there is no cum to wipe off"
    EndIf
    Form cloth = _FindCloth(akWiper)
    If !cloth
        Debug.Trace("[SNBaka] cum wipe REFUSED: " + akWiper.GetDisplayName() + " carries no cloth (S365 leg 2)")
        Return "needs a Linen Wrap or a wash rag"
    EndIf
    String part = _CTrim(asPart)
    If part == "pussy"
        part = "vagina"
    ElseIf part == "ass"
        part = "rectum"
    EndIf
    If part == "" || (part != "all" && StorageUtil.StringListFind(akTarget, "DeD_Cum_Locations", part) < 0)
        part = "all"
    EndIf
    If akWiper != akTarget && akWiper != Game.GetPlayer() && akWiper.GetDistance(akTarget) > 150.0
        akWiper.PathToReference(akTarget, 0.6)    ; S365 R10 (latent: returns on arrival or failure)
        If akWiper.GetDistance(akTarget) > 250.0
            Debug.Trace("[SNBaka] cum wipe REFUSED: " + akWiper.GetDisplayName() + " could not reach " + akTarget.GetDisplayName() + " (S365 R10)")
            Return "could not reach " + akTarget.GetDisplayName()
        EndIf
    EndIf
    akWiper.RemoveItem(cloth, 1, True)
    String style = _WipeStyle(akWiper, akTarget, asStyle)
    _PlayWipeAnim(akWiper, akTarget)    ; S365 W1 (the decal clears mid-motion)
    String where = "body"
    If part != "all"
        where = _LocationNoun(part)
        If where == ""
            where = part
        EndIf
        StorageUtil.StringListRemove(akTarget, "DeD_Cum_Locations", part, True)
        DeDService.ChartClear(akTarget, "cum", part)    ; S520
    EndIf
    If part == "all" || StorageUtil.StringListCount(akTarget, "DeD_Cum_Locations") == 0
        _ClearActor(akTarget, "wiped off with a " + cloth.GetName() + " by " + akWiper.GetDisplayName())
    Else
        String lane = _RedrawRemaining(akTarget)
        Debug.Trace("[SNBaka] cum wipe: " + akTarget.GetDisplayName() + " " + part + " wiped, " + StorageUtil.StringListCount(akTarget, "DeD_Cum_Locations") + " place(s) redrawn via lane " + lane + " (S365 leg 2)")
    EndIf
    _SyncSNSexLab(akTarget, part)
    ; Narration (register entry 95, DRAFT -- penned in testing).
    String desc
    If akWiper == akTarget
        desc = akWiper.GetDisplayName() + " " + style + " wipes the cum from their own " + where + " with a " + cloth.GetName() + "."
    Else
        desc = akWiper.GetDisplayName() + " " + style + " wipes the cum from " + akTarget.GetDisplayName() + "'s " + where + " with a " + cloth.GetName() + "."
    EndIf
    Actor listener = akTarget
    If listener == akWiper
        listener = None
    EndIf
    _Emit("sdb_cum_wiped", desc, akWiper, listener)
    _EndWipeAnim(akWiper)
    Debug.Trace("[SNBaka] cum wipe DONE: " + akWiper.GetDisplayName() + " -> " + akTarget.GetDisplayName() + " part=" + part + " style=" + style + " cloth=" + cloth.GetName() + " (S365 leg 2)")
    Return ""
EndFunction

; NPC action eligibility (WipeCum.yaml, via SkyrimNet_BakaIntegration.WipeCum_IsEligible): the speaker carries a
; cloth and either they or the nearby player is marked. Cheap tests first.
Bool Function NpcCanWipe(Actor akNpc) Global
    If StorageUtil.FormListCount(None, "SNBaka.CumMarked") == 0    ; S499: nobody marked
        Return False
    EndIf
    Actor p = Game.GetPlayer()
    If !akNpc || akNpc == p || akNpc.IsDead() || akNpc.IsInCombat()
        Return False
    EndIf
    Bool selfMarked = _IsMarked(akNpc)
    Bool playerNear = _IsMarked(p) && akNpc.GetParentCell() == p.GetParentCell() && akNpc.GetDistance(p) < 1500.0
    If !selfMarked && !playerNear
        Return False
    EndIf
    Return _FindCloth(akNpc) != None
EndFunction

; Redraw echo: our own OCum redraw re-emits ocum_applied_cum -- never re-written as a new application.
Bool Function _InRedraw(Actor a, String asArea) Global
    Return a && _RecentRT(a, "DeD_Cum_RedrawRT." + asArea, 3.0)
EndFunction

; The per-actor maintenance pass: OCum's own cleanup timer (REV-122; S413 held, not re-cast) + the SexLab P+ hold (C1).
Function _Maintain(Actor a) Global
    _HoldOCumDecal(a)
    _HoldSexLabDecal(a)
EndFunction

; Neither OCum nor SexLab can clear one place: clear the visual, then redraw what is left (the wipe and the per-part
; expiry, S520). Returns the lane used.
String Function _RedrawRemaining(Actor akTarget) Global
    _ClearCumVisual(akTarget)
    DeD_CumHost host = StorageUtil.GetFormValue(None, "SNBaka.Cum.Host", None) as DeD_CumHost   ; S457: the Cum host
    String lane = DeDService.GetStateString(akTarget, "cum.last_source", "")
    If host
        lane = _SelectedDecalLane(host, lane)
    EndIf
    StorageUtil.SetFloatValue(akTarget, "DeD_Cum_RedrawRT", Utility.GetCurrentRealTime())
    Int i = 0
    Int n = StorageUtil.StringListCount(akTarget, "DeD_Cum_Locations")
    Bool slacsLane = lane == "slacs" && _SLACSPresent()
    While i < n
        String rl = StorageUtil.StringListGet(akTarget, "DeD_Cum_Locations", i)
        If !(slacsLane && (rl == "chest" || rl == "hands" || rl == "feet"))
            _ApplyCumVisual(akTarget, rl, lane)
        EndIf
        i += 1
    EndWhile
    If slacsLane
        _SLACSRedraw(akTarget)    ; S365 R8
    EndIf
    If n > 0
        DeDService.SetStateString(akTarget, "cum.last_location", StorageUtil.StringListGet(akTarget, "DeD_Cum_Locations", n - 1))
    EndIf
    Return lane
EndFunction

; S520 (user ruling: each part clears alone): the parts marked a full lifetime ago go, the rest are redrawn. The
; ledger (DeDService BodyChart) holds one stamp per part; parts from before S520 have none and go with the actor
; timer as before. Returns True when nothing is left (the caller clears the actor).
Bool Function _ExpireParts(Actor a, Float afPC) Global
    String[] gone = DeDService.ChartExpired(a, "cum", afPC, _CumLifetimeSec())
    If !gone || gone.Length == 0
        Return False
    EndIf
    Int removed = 0
    String names = ""
    Int i = 0
    While i < gone.Length
        DeDService.ChartClear(a, "cum", gone[i])
        If StorageUtil.StringListFind(a, "DeD_Cum_Locations", gone[i]) >= 0
            StorageUtil.StringListRemove(a, "DeD_Cum_Locations", gone[i], True)
            removed += 1
            names += " " + gone[i]
        EndIf
        i += 1
    EndWhile
    If StorageUtil.StringListCount(a, "DeD_Cum_Locations") == 0
        Debug.Trace("[SNBaka] cum part expiry: " + a.GetDisplayName() + " -" + names + " ran out, nothing left (S520)")
        Return True
    EndIf
    If removed > 0
        String lane = _RedrawRemaining(a)
        Debug.Trace("[SNBaka] cum part expiry: " + a.GetDisplayName() + " -" + names + " ran out, " + StorageUtil.StringListCount(a, "DeD_Cum_Locations") + " place(s) redrawn via lane " + lane + " (S520)")
    EndIf
    Return False
EndFunction

; S499: the tick's maintenance with the per-pass values resolved once (ocSpell None = OCum hold off / absent).
Function _MaintainPass(Actor a, Float afPC, Float afCad, Spell ocSpell, Bool abSLHold) Global
    Float remain = _ExpiresOf(a) - afPC
    If remain < 0.0
        remain = 0.0
    EndIf
    If ocSpell && (DeDService.GetStateString(a, "cum.last_source", "") == "ocum" || StorageUtil.GetIntValue(a, "DeD_Cum_OCumDrawn", 0) == 1)
        Int held = DeDService.HoldEffect(a, ocSpell, remain + 2.0 * afCad + 30.0)
        If held != StorageUtil.GetIntValue(a, "DeD_Cum_HeldN", -1)
            StorageUtil.SetIntValue(a, "DeD_Cum_HeldN", held)
            Debug.Trace("[SNBaka] cum hold: " + a.GetDisplayName() + " OCum timer held (" + held + " effect(s)); traced on change only (S499)")
        EndIf
    EndIf
    If abSLHold
        Int n = StorageUtil.IntListCount(a, "SexLabAppliedTextureList")
        If n > 0
            Float tt = SexLabUtil.GetCurrentGameRealTime() + remain    ; S365 G1
            Int k = 0
            While k < n
                StorageUtil.SetFloatValue(a, "SexLabLastAppliedTime" + StorageUtil.IntListGet(a, "SexLabAppliedTextureList", k), tt)
                k += 1
            EndWhile
        EndIf
    EndIf
EndFunction

; S413 settings (both default ON; DeD_MCM + the panel's Cum page):
;   SNBaka.CumHoldDecals  - "Cum Lasts" overrides OCum's and SexLab's own decal timers
;   SNBaka.CumDrawMissing - DeD draws the vaginal / anal decal OCum is set not to draw
Bool Function _HoldsDecals() Global
    Return StorageUtil.GetIntValue(None, "SNBaka.CumHoldDecals", 1) == 1
EndFunction

; OCum removes its decals when its timed effect ends (OCumEffect.OnEffectFinish), and a re-cast ends the running one, so
; the effect is stretched natively past DeD's own expiry. DeD clears first.
Function _HoldOCumDecal(Actor a) Global
    If !a || !_HoldsDecals() || !Installed()
        Return
    EndIf
    If DeDService.GetStateString(a, "cum.last_source", "") != "ocum" && StorageUtil.GetIntValue(a, "DeD_Cum_OCumDrawn", 0) != 1    ; S365 R7
        Return
    EndIf
    Spell sp = SNBaka_OCumBridge.CumSpell()
    If !sp
        Return
    EndIf
    Float remain = _ExpiresOf(a) - _PlayClock()
    If remain < 0.0
        remain = 0.0
    EndIf
    Int held = DeDService.HoldEffect(a, sp, remain + 2.0 * _CumTick() + 30.0)
    Debug.Trace("[SNBaka] cum hold: " + a.GetDisplayName() + " OCum timer held for " + (remain as Int) + "s more (" + held + " effect(s)) (S413)")
EndFunction

; In a player scene OCum draws an inside finish only with its "Enable external overlays for vaginal/anal scenes" on.
; OCum's own "Disable cum decals" is never overridden (CumOntoArea obeys it too).
Function _DrawMissingOCum(Actor a, String asArea) Global
    String area = _OCumArea(asArea)
    If !a || (area != "vagina" && area != "rectum")
        Return
    EndIf
    If !_OCumMain() || !_OCumMale() || SNBaka_OCumBridge.DrawsVagAnal()
        Return    ; OCum drew it itself
    EndIf
    If SNBaka_OCumBridge.DecalsDisabled() || StorageUtil.GetIntValue(None, "SNBaka.CumDrawMissing", 1) != 1
        Debug.Trace("[SNBaka] cum decal: none for " + a.GetDisplayName() + " at " + area + " -- OCum is set not to draw it and DeD does not override (S413)")
        Return
    EndIf
    String tex = "VaginalCreampie" + Utility.RandomInt(1, 3)
    If area == "rectum"
        tex = "Anal" + Utility.RandomInt(1, 4)
    EndIf
    StorageUtil.SetIntValue(a, "DeD_Cum_OCumDrawn", 1)
    Int slot = SNBaka_OCumBridge.DrawBody(a, tex)
    Debug.Trace("[SNBaka] cum decal: drew " + tex + " on " + a.GetDisplayName() + " (body overlay " + slot + ", -1 = no free one), OCum is set not to (S413)")
    _HoldOCumDecal(a)
EndFunction

; REV-132b bio-fragment windowing (~1 min open per ~10 min of marked time), per actor, on the play clock.
Function _AdvanceWindow(Actor a, Float afPC) Global
    Float showUntil = StorageUtil.GetFloatValue(a, "DeD_Cum_PromptShowUntil", 0.0)
    Float nextOpen = StorageUtil.GetFloatValue(a, "DeD_Cum_PromptNextOpenRT", 0.0)
    If afPC < showUntil
        StorageUtil.SetIntValue(a, "DeD_Cum_PromptShow", 1)
    ElseIf nextOpen > 0.0 && afPC >= nextOpen
        StorageUtil.SetFloatValue(a, "DeD_Cum_PromptShowUntil", afPC + 60.0)
        StorageUtil.SetFloatValue(a, "DeD_Cum_PromptNextOpenRT", 0.0)
        StorageUtil.SetIntValue(a, "DeD_Cum_PromptShow", 1)
    Else
        If nextOpen == 0.0
            StorageUtil.SetFloatValue(a, "DeD_Cum_PromptNextOpenRT", afPC + 540.0)
        EndIf
        StorageUtil.SetIntValue(a, "DeD_Cum_PromptShow", 0)
    EndIf
EndFunction

; The marked actor nearest akObserver in their cell (akObserver themself when marked); None when nobody.
; S535b: abOthersOnly = never the observer themself (the bystander read).
Actor Function _NearestMarked(Actor akObserver, Bool abOthersOnly = False) Global
    If !akObserver
        Return None
    EndIf
    If !abOthersOnly && _IsMarked(akObserver)
        Return akObserver
    EndIf
    Cell c = akObserver.GetParentCell()
    If !c
        Return None
    EndIf
    Actor best = None
    Float bestD = -1.0
    Int i = StorageUtil.FormListCount(None, "SNBaka.CumMarked")
    While i > 0
        i -= 1
        Actor a = StorageUtil.FormListGet(None, "SNBaka.CumMarked", i) as Actor
        ; S499: the free state read first; the frame-synced checks only for marked actors
        If a && a != akObserver && DeDService.GetStateBool(a, "cum.present", False) && a.GetParentCell() == c && !a.IsDead()
            Float d = a.GetDistance(akObserver)
            If bestD < 0.0 || d < bestD
                best = a
                bestD = d
            EndIf
        EndIf
    EndWhile
    Return best
EndFunction

; ==================================================================
; S365 pending P1 (G3 / G4 / W1 / the P+ AddCum re-hold)
; ==================================================================

; G3: does this actor have a schlong? Male base sex; OStim's in-scene OStimSchlongifiedFaction (OStim.esp 0x000E9C,
; "supports both SoS and TNG"); OStim's HasSchlong; P+'s effective gender (GenderFaction override == male).
Bool Function _HasSchlong(Actor a) Global
    If !a
        Return False
    EndIf
    If _SexOf(a) == 0
        Return True
    EndIf
    If Game.IsPluginInstalled("OStim.esp")
        Faction sf = Game.GetFormFromFile(0x000E9C, "OStim.esp") as Faction
        If sf && a.IsInFaction(sf)
            Return True
        EndIf
        If OActorUtil.HasSchlong(a)
            Return True
        EndIf
    EndIf
    If SkyrimNet_BakaSL.Installed() && SkyrimNet_BakaSL._PplusDetected() == 1
        If SkyrimNet_BakaSL.Gender(a) == 0
            Return True
        EndIf
    EndIf
    Return False
EndFunction

; R9: DeD place literal -> OCum's own ApplyCum area literal (OCumMaleScript.ApplyCum dispatch).
String Function _OCumArea(String asLocation) Global
    If asLocation == "pussy" || asLocation == "vulva"
        Return "vagina"
    ElseIf asLocation == "ass" || asLocation == "anal"
        Return "rectum"
    ElseIf asLocation == "back"
        Return "butt"
    ElseIf asLocation == "neck"
        Return "chest"
    EndIf
    Return asLocation
EndFunction

; R1: unique-append a place to the actor's location list (recency order, cap 6 -- the _WriteCumState rule).
Function _AddLocation(Actor a, String asLocation) Global
    If !a || asLocation == ""
        Return
    EndIf
    If StorageUtil.StringListFind(a, "DeD_Cum_Locations", asLocation) >= 0
        StorageUtil.StringListRemove(a, "DeD_Cum_Locations", asLocation, True)
    ElseIf StorageUtil.StringListCount(a, "DeD_Cum_Locations") >= 6
        StorageUtil.StringListRemoveAt(a, "DeD_Cum_Locations", 0)
    EndIf
    StorageUtil.StringListAdd(a, "DeD_Cum_Locations", asLocation, False)
EndFunction

; R2: DeD is about to drive OCum on this actor -- the echo of THIS area is ours; the actor is OCum-drawn.
Function _MarkOCumDrive(Actor a, String asArea) Global
    StorageUtil.SetFloatValue(a, "DeD_Cum_RedrawRT." + asArea, Utility.GetCurrentRealTime())
    StorageUtil.SetIntValue(a, "DeD_Cum_OCumDrawn", 1)
EndFunction

; R5: expiry is always last application + the CURRENT lifetime, so a "Cum Lasts" change applies to everyone at once.
Float Function _ExpiresOf(Actor a) Global
    Float applied = DeDService.GetStateFloat(a, "cum.last_applied_rt", 0.0)
    If applied <= 0.0
        Return 0.0
    EndIf
    Return applied + _CumLifetimeSec()
EndFunction

; G4: the extra decal source. Key SNBaka.CumExtraSource: 0 off, 1 OCum, 2 SlaveTats cum pack; unset / -1 = auto
; (OCum when installed, else SlaveTats when installed, else off). Setting UI = pending P4 (DeD_MCM).
Int Function _ExtraSource() Global
    Int k = StorageUtil.GetIntValue(None, "SNBaka.CumExtraSource", -1)
    If k == 1 && !Installed()
        k = -1
    ElseIf k == 2 && !_SlaveTatsPresent()
        k = -1
    EndIf
    If k >= 0
        Return k
    EndIf
    If Installed()
        Return 1
    ElseIf _SlaveTatsPresent()
        Return 2
    EndIf
    Return 0
EndFunction

; SlaveTats pick per place: DeD_CumDecals.json (StorageUtilData, PapyrusUtil JSON: "string" map place ->
; "Section|Name"), else the TSS5062 "sperm" pack defaults. "" = no decal for that place.
String Function _STDecalFor(String asLocation) Global
    String v = JsonUtil.GetStringValue("DeD_CumDecals.json", asLocation, "")
    If v != ""
        Return v
    EndIf
    If asLocation == "belly" || asLocation == "thighs" || asLocation == "vagina"
        Return "Groin sperm|CumVaginal"
    ElseIf asLocation == "butt" || asLocation == "rectum"
        Return "Ass sperm|CumAnal"
    ElseIf asLocation == "chest"
        Return "Chest sperm|CumOral"
    ElseIf asLocation == "face" || asLocation == "mouth" || asLocation == "throat"
        Return "Facial sperm|Facial"
    EndIf
    Return ""
EndFunction

Function _ApplyExtraDecal(Actor akTarget, String asLocation) Global
    Int src = _ExtraSource()
    If src == 1
        If _OCumMale()
            _MarkOCumDrive(akTarget, asLocation)    ; our drive, not a climax (R2)
            SNBaka_OCumBridge.ApplyCum(akTarget, asLocation)
            Debug.Trace("[SNBaka] cum extra decal: " + asLocation + " on " + akTarget.GetDisplayName() + " via OCum (S365 G4)")
            Return
        EndIf
    ElseIf src == 2
        String pick = _STDecalFor(asLocation)
        If pick != "" && StorageUtil.StringListFind(akTarget, "DeD_Cum_STApplied", pick) < 0
            String[] p = PapyrusUtil.StringSplit(pick, "|")
            StorageUtil.SetStringValue(akTarget, "DeD_Cum_STPending", pick)    ; S499: the SlaveTats module skips its own-decal event
            Bool stOk = p.Length == 2 && SlaveTats.simple_add_tattoo(akTarget, p[0], p[1], 0, True, True, 1.0)
            StorageUtil.UnsetStringValue(akTarget, "DeD_Cum_STPending")
            If stOk
                StorageUtil.StringListAdd(akTarget, "DeD_Cum_STApplied", pick, False)
                Debug.Trace("[SNBaka] cum extra decal: " + asLocation + " on " + akTarget.GetDisplayName() + " via SlaveTats " + pick + " (S365 G4)")
                Return
            EndIf
            Debug.Trace("[SNBaka] cum extra decal: SlaveTats " + pick + " not available (pack not installed?) (S365 G4)")
        EndIf
    EndIf
    Debug.Trace("[SNBaka] cum extra decal: " + asLocation + " stays state-only on " + akTarget.GetDisplayName() + " (source " + src + ") (S365 G4)")
EndFunction

; P2 listener body: P+ AddCumFx just wrote its stamp -- re-hold it for a tracked actor.
Function HandleSexLabApplyCum(DeD_CumHost akHost, Form akActor, Int aiType) Global
    Actor a = akActor as Actor
    If a && akHost.bEnabled && akHost.bCumDetectionEnabled && _IsTracked(a)
        _HoldSexLabDecal(a)
    EndIf
EndFunction

; W1: the wipe animation. Self-wipe: Bathing in Skyrim's cloth wash (an FNIS sequence with the wash-rag prop; the
; looping second stage is stopped after one pass). Wiping someone else, or no BiS: vanilla IdleWipeBrow
; (Skyrim.esm 0x0977EC). Skipped in combat, mounted, swimming or seated.
Function _PlayWipeAnim(Actor akWiper, Actor akTarget) Global
    If StorageUtil.GetIntValue(None, "DeD.Test.Quiet", 0) == 1
        Return    ; S367: no animation during the self-test
    EndIf
    If !akWiper || akWiper.IsInCombat() || akWiper.IsOnMount() || akWiper.IsSwimming() || akWiper.GetSitState() != 0
        Return
    EndIf
    StorageUtil.UnsetIntValue(akWiper, "DeD_Cum_WipeAnim")
    If akWiper == akTarget && Game.IsPluginInstalled("Bathing in Skyrim.esp")
        String ev = "mzinBatheA" + Utility.RandomInt(1, 3) + "_S1_Cloth"
        If _SexOf(akWiper) == 0
            ev = "mzinBatheMA" + Utility.RandomInt(1, 3) + "_S1_Cloth"
        EndIf
        Debug.SendAnimationEvent(akWiper, ev)
        StorageUtil.SetIntValue(akWiper, "DeD_Cum_WipeAnim", 1)
        Debug.Trace("[SNBaka] cum wipe anim: " + ev + " on " + akWiper.GetDisplayName() + " (S365 W1)")
        Utility.Wait(4.0)
        Return
    EndIf
    Idle wb = Game.GetFormFromFile(0x0977EC, "Skyrim.esm") as Idle
    If wb && akWiper.PlayIdle(wb)
        Debug.Trace("[SNBaka] cum wipe anim: IdleWipeBrow on " + akWiper.GetDisplayName() + " (S365 W1)")
        Utility.Wait(2.0)
    EndIf
EndFunction

Function _EndWipeAnim(Actor akWiper) Global
    If akWiper && StorageUtil.GetIntValue(akWiper, "DeD_Cum_WipeAnim", 0) == 1
        Utility.Wait(3.0)
        Debug.SendAnimationEvent(akWiper, "IdleForceDefaultState")
        StorageUtil.UnsetIntValue(akWiper, "DeD_Cum_WipeAnim")
    EndIf
EndFunction

; ---- REV-129 / REV-132b decorators; S365 LEG 2: PER ACTOR ----
; get_ded_cum(actor): the subject's own facts when they are marked ("self": true), else the nearest marked actor
; in the subject's cell ("self": false); {"present": false} when nobody. Same fields as before (applied_rt is
; play-clock seconds now; freshness_s / expires_in_s are play-clock deltas). Null contract unchanged.
; S499: once-a-minute sentinel - the cum decorators returned at once (nobody marked).
Function _S499Note() Global
    Float now = Utility.GetCurrentRealTime()
    Float last = StorageUtil.GetFloatValue(None, "SNBaka.Cum.S499Said", -1000.0)
    If last > now || now - last >= 60.0
        StorageUtil.SetFloatValue(None, "SNBaka.Cum.S499Said", now)
        Debug.Trace("[SNBaka] cum decorators: nobody marked - returned before any frame-synced call (S499)")
    EndIf
EndFunction

String Function GetDedCum(Actor akActor) Global
    If StorageUtil.FormListCount(None, "SNBaka.CumMarked") == 0    ; S499: nobody marked - no frame-synced call at all
        _S499Note()
        Return "{\"present\": false}"
    EndIf
    If !DeD_ServicePresent()
        Return "{\"present\": false}"
    EndIf
    Actor wearer = _NearestMarked(akActor)
    If !wearer
        Return "{\"present\": false}"
    EndIf
    Float now = _PlayClock()
    Float expires = _ExpiresOf(wearer)
    If expires > 0.0 && now >= expires
        Return "{\"present\": false}"
    EndIf
    String wearerName = wearer.GetDisplayName()
    If wearerName == ""
        wearerName = "the cum soaked person"
    EndIf
    Bool isSelf = (akActor == wearer)
    String src = DeDService.GetStateString(wearer, "cum.last_source", "")
    Float applied = DeDService.GetStateFloat(wearer, "cum.last_applied_rt", 0.0)
    Int freshness = (now - applied) as Int
    If freshness < 0
        freshness = 0
    EndIf
    Int expiresIn = (expires - now) as Int
    If expiresIn < 0
        expiresIn = 0
    EndIf
    String locArr = "["
    Int nLoc = StorageUtil.StringListCount(wearer, "DeD_Cum_Locations")
    Int iLoc = 0
    While iLoc < nLoc
        If iLoc > 0
            locArr = locArr + ", "
        EndIf
        locArr = locArr + "\"" + StorageUtil.StringListGet(wearer, "DeD_Cum_Locations", iLoc) + "\""
        iLoc += 1
    EndWhile
    locArr = locArr + "]"
    String s = "{\"present\": true, \"wearer_name\": \"" + wearerName + "\", \"self\": " + isSelf
    s += ", \"locations\": " + locArr + ", \"source\": \"" + src + "\""
    s += ", \"applied_rt\": " + applied + ", \"freshness_s\": " + freshness + ", \"expires_in_s\": " + expiresIn + "}"
    Return s
EndFunction

; get_ded_cum_any(observer): {"any": true, "nearest": "<name>"} when someone ELSE in their cell is marked;
; {"any": false} otherwise. S535b: it used to answer with the observer themself, so a marked actor got the bystander
; text and talked of their own body as someone else's.
String Function GetDedCumAny(Actor akObserver) Global
    If StorageUtil.FormListCount(None, "SNBaka.CumMarked") == 0    ; S499
        _S499Note()
        Return "{\"any\": false}"
    EndIf
    If !DeD_ServicePresent()
        Return "{\"any\": false}"
    EndIf
    Actor wearer = _NearestMarked(akObserver, True)
    If !wearer
        Return "{\"any\": false}"
    EndIf
    Float expires = _ExpiresOf(wearer)
    If expires > 0.0 && _PlayClock() >= expires
        Return "{\"any\": false}"
    EndIf
    String nearest = wearer.GetDisplayName()
    If nearest == ""
        nearest = "the cum soaked person"
    EndIf
    If StorageUtil.GetStringValue(akObserver, "DeD.Cum.WitnessLast", "") != nearest    ; one line per change, not per prompt
        StorageUtil.SetStringValue(akObserver, "DeD.Cum.WitnessLast", nearest)
        Debug.Trace("[SNBaka] S535 CUM-WITNESS " + akObserver.GetDisplayName() + " reacts to the cum on " + nearest)
    EndIf
    Return "{\"any\": true, \"nearest\": \"" + nearest + "\"}"
EndFunction

; ---- REV-133c Task 1.2 (ruled 2026-10-20, rider 2.5b): THE AFTERMATH
; ---- RETIREMENT. The scene-end +10s hold chain (REV-129 Option A) is RETIRED
; ---- whole: this HandleSLAnimationEnd receipt + HandleAftermathDue below
; ---- are DELETED, the motherboard's _ArmCumAftermathHold/mux leg/listener
; ---- with them, and sdb_cum_aftermath.yaml removed from the layer. The
; ---- two-moment structure of record STANDS: application cue at climax (the
; ---- fact) + ambient at +60s (the room). Both retirements' reopening notes
; ---- live in cum-effects.md (room-too-quiet findings -> the delayed-ambient
; ---- design conversation).

; ------------------------------------------------------------------
; MAGELIGHT PHASE 3 LEG 2 (S324) - THE CUM MANAGEMENT STATUS PAGE
; ------------------------------------------------------------------
; The Baka DLL (framework) bridges the panel's "cum" module page to PanelMsg here (same bridge as SlaveTats / FHU).
; Main: the subject's cum state from the DeDService state store (cum.present, cum.last_location, cum.last_source,
; cum.last_applied_rt, cum.expires_rt) and the accumulated location list; the tracked wearer can be tapped to view
; them. Settings are served by DeD_MCM ("settingsVia": "mcm"). Read-only. Placeholder text (register). ASCII.
; ------------------------------------------------------------------

String Function _CQ(String s) Global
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

Function PanelMsg(String asKind, String asSection, String asTab, String asPick, String asKey, String asValue, Actor akTarget) Global
    Actor p = Game.GetPlayer()
    Debug.Trace("[SNBaka][CUM][PANEL] " + asKind + " section=" + asSection + " tab=" + asTab + " pick=" + asPick)
    If asKind == "closed"
        StorageUtil.UnsetFormValue(p, "SNBaka.Cum.P.Subject")
        StorageUtil.UnsetStringValue(p, "SNBaka.Cum.P.Note")
        Return
    EndIf
    If asTab != ""
        StorageUtil.SetStringValue(p, "SNBaka.Cum.P.Tab", asTab)
    EndIf
    If asKind == "act" && StringUtil.Find(asPick, "who:") == 0
        StorageUtil.SetFormValue(p, "SNBaka.Cum.P.Subject", StorageUtil.FormListGet(None, "SNBaka.CumMarked", StringUtil.Substring(asPick, 4) as Int))
    ElseIf asKind == "act" && StringUtil.Find(asPick, "wipe:") == 0
        Actor subj = _PanelSubject(akTarget)
        String why = WipeCum(p, subj, StringUtil.Substring(asPick, 5), "")
        If why != ""
            StorageUtil.SetStringValue(p, "SNBaka.Cum.P.Note", "Can't wipe: " + why)
        Else
            StorageUtil.SetStringValue(p, "SNBaka.Cum.P.Note", "Wiped clean")
        EndIf
    EndIf
    If asKind == "req" || asKind == "act"
        DeDService.PanelPush("cum", _PanelStatusJson(akTarget))
    EndIf
EndFunction

String Function _Minutes(Float afSeconds) Global
    Int m = (afSeconds / 60.0) as Int
    If m < 1
        Return "under a minute"
    ElseIf m == 1
        Return "1 minute"
    EndIf
    Return m + " minutes"
EndFunction

Actor Function _PanelSubject(Actor akTarget) Global
    Actor p = Game.GetPlayer()
    Actor subj = StorageUtil.GetFormValue(p, "SNBaka.Cum.P.Subject", None) as Actor
    If !subj
        subj = akTarget
    EndIf
    If !subj
        subj = p
    EndIf
    Return subj
EndFunction

; S520 (body charts leg 1b): the skin chart. DeDService fills the time left per part, the creature colours, the
; givers' cards, the body shape and the hair colour from its ledger; this names the parts and the words (draft text,
; register entry S520). ASCII.
String Function _ChartJson(Actor subj, Float afNow) Global
    String body = "female"
    If subj.GetLeveledActorBase().GetSex() == 0
        body = "male"
    ElseIf _HasSchlong(subj)
        body = "futa"
    EndIf
    String zones = ""
    Int n = StorageUtil.StringListCount(subj, "DeD_Cum_Locations")
    Int i = 0
    While i < n
        String loc = StorageUtil.StringListGet(subj, "DeD_Cum_Locations", i)
        String lab = _ChartLabel(loc, body == "male")
        If lab != ""
            If zones != ""
                zones += ","
            EndIf
            zones += "{\"id\":" + _CQ(loc) + ",\"label\":" + _CQ(lab) + "}"
        EndIf
        i += 1
    EndWhile
    String spec = "{\"kind\":\"skin\",\"body\":\"" + body + "\",\"caption\":\"where it landed, and how long it stays\""
    spec += ",\"now\":" + afNow + ",\"lifetime\":" + _CumLifetimeSec() + ",\"zones\":[" + zones + "]"
    spec += ",\"valueFmt\":\"{m} min left\",\"note1\":\"1 load, {m} min ago\",\"noteN\":\"{n} loads, {m} min ago\""
    spec += ",\"palette\":" + _ChartPalette() + "}"
    Return DeDService.ChartJson(subj, "cum", spec)
EndFunction

; The creature colours (the plan's palette; keys = DeDService's creature classes). Shared with FHU by value.
String Function _ChartPalette() Global
    Return "{\"Dragon\":\"#ff7a1a\",\"Spider\":\"#3d8bff\",\"Troll\":\"#f2d22e\",\"Draugr\":\"#a46bff\",\"Chaurus\":\"#3fd65a\",\"Bear\":\"#e0453a\"}"
EndFunction

; The chart's part names (draft text). "" = a place the figure does not draw (the whole-body "body" mark).
String Function _ChartLabel(String asLoc, Bool abMale) Global
    If asLoc == "vagina"
        If abMale
            Return "Groin"
        EndIf
        Return "Pussy"
    ElseIf asLoc == "butt"
        Return "Ass"
    ElseIf asLoc == "rectum"
        Return "Rear"
    ElseIf asLoc == "face"
        Return "Face"
    ElseIf asLoc == "mouth"
        Return "Mouth"
    ElseIf asLoc == "throat"
        Return "Throat"
    ElseIf asLoc == "chest"
        Return "Chest"
    ElseIf asLoc == "belly"
        Return "Belly"
    ElseIf asLoc == "thighs"
        Return "Thighs"
    ElseIf asLoc == "hands"
        Return "Hands"
    ElseIf asLoc == "feet"
        Return "Feet"
    EndIf
    Return ""
EndFunction

; Status tab: the subject's state + every tracked actor (tap to view). Clean up tab (S365 leg 2, C11): wipe
; tiles for the subject's marked places, dimmed with the reason when the player has no cloth. Placeholder text
; (register entry 95). ASCII.
String Function _PanelStatusJson(Actor akTarget) Global
    Actor p = Game.GetPlayer()
    Actor subj = _PanelSubject(akTarget)
    String tab = StorageUtil.GetStringValue(p, "SNBaka.Cum.P.Tab", "status")
    If tab != "clean"
        tab = "status"
    EndIf
    String name = subj.GetDisplayName()
    If subj == p
        name = "Yourself"
    EndIf
    Bool present = _IsMarked(subj)
    Float now = _PlayClock()
    String chips = "{\"label\":\"No cum\"}"
    String status = "nothing applied right now"
    If present
        chips = "{\"label\":\"Cum present\",\"tone\":\"red\"}"
        Int n = StorageUtil.StringListCount(subj, "DeD_Cum_Locations")
        Int i = 0
        While i < n
            chips += ",{\"label\":" + _CQ(StorageUtil.StringListGet(subj, "DeD_Cum_Locations", i)) + "}"
            i += 1
        EndWhile
        status = "applied " + _Minutes(now - DeDService.GetStateFloat(subj, "cum.last_applied_rt", now)) + " ago"
        Float exp = _ExpiresOf(subj)
        If exp > now
            status += ", clears in " + _Minutes(exp - now)
        EndIf
        String src = DeDService.GetStateString(subj, "cum.last_source", "")
        If src != ""
            status += " (source: " + src + ")"
        EndIf
    EndIf
    String note = StorageUtil.GetStringValue(p, "SNBaka.Cum.P.Note", "")
    If note != ""
        status = note + " - " + status
        StorageUtil.UnsetStringValue(p, "SNBaka.Cum.P.Note")
    EndIf
    String items = ""
    String notice = ""
    If tab == "status"
        Int t = StorageUtil.FormListCount(None, "SNBaka.CumMarked")
        Int j = t
        While j > 0
            j -= 1
            Actor a = StorageUtil.FormListGet(None, "SNBaka.CumMarked", j) as Actor
            If a
                If items != ""
                    items += ","
                EndIf
                items += "{\"id\":\"who:" + j + "\",\"label\":" + _CQ(a.GetDisplayName() + " - clears in " + _Minutes(_ExpiresOf(a) - now)) + ",\"stay\":true"
                If a == subj
                    items += ",\"state\":\"on\""
                EndIf
                items += "}"
            EndIf
        EndWhile
        If items == ""
            notice = "{\"title\":\"No one is tracked\",\"text\":\"No cum effect is being tracked right now.\"}"
        EndIf
    Else
        If !present
            notice = "{\"title\":\"Nothing to wipe\",\"text\":" + _CQ(name + " has no cum on them right now.") + "}"
        Else
            String dim = ""
            If !_FindCloth(p)
                dim = ",\"state\":\"dim\",\"reason\":\"You need a Linen Wrap or a wash rag\""
            EndIf
            items = "{\"id\":\"wipe:all\",\"label\":\"Wipe it all off\"" + dim + "}"
            Int k = 0
            Int nk = StorageUtil.StringListCount(subj, "DeD_Cum_Locations")
            While k < nk
                String loc = StorageUtil.StringListGet(subj, "DeD_Cum_Locations", k)
                String noun = _LocationNoun(loc)
                If noun == ""
                    noun = loc
                EndIf
                items += ",{\"id\":\"wipe:" + loc + "\",\"label\":" + _CQ("Wipe the " + noun) + dim + "}"
                k += 1
            EndWhile
        EndIf
    EndIf
    String out = "{\"module\":\"cum\",\"section\":\"main\",\"tab\":\"" + tab + "\",\"layout\":\"list\",\"tabs\":[{\"id\":\"status\",\"label\":\"Status\"},{\"id\":\"clean\",\"label\":\"Clean up\"}]"
    If present && tab == "status"
        String chart = _ChartJson(subj, now)
        If chart != ""
            out += ",\"chart\":" + chart
        EndIf
    EndIf
    out += ",\"header\":{\"eyebrow\":\"Cum Management\",\"name\":" + _CQ(name) + ",\"status\":" + _CQ(status) + ",\"chips\":[" + chips + "]}"
    out += ",\"items\":[" + items + "]"
    If notice != ""
        out += ",\"notice\":" + notice
    EndIf
    Return out + "}"
EndFunction

; S367: every SkyrimNet cue of this module goes through here. The self-test's quiet mode (DeD.Test.Quiet) captures it
; ("type|text" in DeD.Test.Emitted) instead of sending it, so a test run never reaches the AI.
Function _Emit(String asType, String asDesc, Actor akA, Actor akB) Global
    If StorageUtil.GetIntValue(None, "DeD.Test.Quiet", 0) == 1
        StorageUtil.StringListAdd(None, "DeD.Test.Emitted", asType + "|" + asDesc, True)
        Debug.Trace("[DeD.Test] captured " + asType + ": " + asDesc)
        Return
    EndIf
    SkyrimNetApi.RegisterEvent(asType, asDesc, akA, akB)
EndFunction

; ---- S457 (module separation): local helpers that used to be Baka's / DeD SlaveTats module's ----
Int Function _SexOf(Actor akActor) Global
    If !akActor
        Return -1
    EndIf
    ActorBase bse = akActor.GetLeveledActorBase()
    If !bse
        bse = akActor.GetActorBase()
    EndIf
    If !bse
        Return -1
    EndIf
    Return bse.GetSex()
EndFunction

; The SlaveTats framework itself (SlaveTats.esp, SE or NG) - the cum decals' source 2. A load-order probe: no
; GetFormFromFile, so no Papyrus error when it is absent.
Bool Function _SlaveTatsPresent() Global
    Return Game.GetModByName("SlaveTats.esp") != 255 || Game.GetLightModByName("SlaveTats.esp") != 65535
EndFunction

; S468 (the [REV-239] test: an OStim climax in a climax idle - no sex action in that scene - left no mark on the
; receiver): OCum marks only from the climax scene's own actions. DeD resolves the receiver from that scene, else the
; thread's last sex scene, and when nothing marked them within 3 s marks them itself (state, cue, decal by the lane).
; ---- S510: 3D CumFX (the DeD3DCumFX bridge; spec docs/specs/ded-3dcumfx-bridge.md) ----
; Arm (every load): DeD owns the goo's lifetime unless the user turned that off (SNBaka.CumFXOwnLifetime, default 1);
; actors whose decals were held for goo get them back after a load (3D CumFX drops all goo at a load).
Function CumFXArm(DeD_CumHost akHost, Bool abLoad) Global
    StorageUtil.SetIntValue(None, "DeD.Cum.Has3DCumFX", DeD3DCumFX.Ready() as Int)       ; S521: for the settings row
    StorageUtil.SetIntValue(None, "DeD.Cum.HasOStrands", DeD3DCumFX.HasOStrands() as Int)
    _ClimaxArm(akHost)   ; S521c: before the Ready() gate - OStrands, OCum and Cumshot do not need 3D CumFX
    If !DeD3DCumFX.Ready()
        Debug.Trace("[SNBaka] 3D CumFX bridge: off (" + DeD3DCumFX.Status() + ") -- S510")
        Return
    EndIf
    Bool own = StorageUtil.GetIntValue(None, "SNBaka.CumFXOwnLifetime", 1) == 1
    DeD3DCumFX.SetExternalLifetime(own)
    Debug.Trace("[SNBaka] 3D CumFX bridge: ready; DeD owns the goo's lifetime: " + own + " (load " + abLoad + ") -- S510")
    If !abLoad
        Return
    EndIf
    Int i = StorageUtil.FormListCount(None, "SNBaka.CumMarked")
    While i > 0
        i -= 1
        Actor a = StorageUtil.FormListGet(None, "SNBaka.CumMarked", i) as Actor
        If a && StorageUtil.GetIntValue(a, "DeD_Cum_DecalAfterGoo", 0) == 1
            _CumFXDecalsBack(akHost, a, "the goo went with the load")
        EndIf
    EndWhile
EndFunction

; S521c Climax Visuals (DeD.Cum.ClimaxFX): who shows the cum at a climax; DeD holds the others back.
;   0 3D CumFX + OStrands, 1 3D CumFX only, 2 OStrands only, 3 Legacy: Cumshot in SexLab, OCum in OStim, 4 all but Cumshot
; S534: SexLab Cumshot plays only with 3, never beside the newer mods (it has no OStim side at all). DeD switched off, or the
; chosen mod missing: everything is left on, Cumshot too.
; A choice whose mod is not there leaves everything on, so a climax is never left without its visual.
; OCum: its own "disable cum shots" (put back only if DeD turned it on). Cumshot: its three orgasm registrations.
; OCum's decals and P+'s UseCum stay on: DeD reads their events.
Function _ClimaxArm(DeD_CumHost akHost) Global
    Int fx = StorageUtil.GetIntValue(None, "DeD.Cum.ClimaxFX", 0)
    Bool has3d = DeD3DCumFX.Ready()
    Bool hasOS = DeD3DCumFX.HasOStrands()
    Bool hasOC = Installed()
    Bool hasCS = Game.IsPluginInstalled("CumshotSL.esp")
    Int eff = fx
    If !akHost.bEnabled || !akHost.bCumDetectionEnabled || (fx == 0 && !has3d && !hasOS) || (fx == 1 && !has3d) \
        || (fx == 2 && !hasOS) || (fx == 3 && !hasOC && !hasCS)
        eff = 4
    EndIf
    Bool on3d = eff == 0 || eff == 1 || eff == 4
    Bool onOS = eff == 0 || eff == 2 || eff == 4
    Bool onOld = eff == 3 || eff == 4
    Bool live = akHost.bEnabled && akHost.bCumDetectionEnabled
    Bool onCS = eff == 3 || (eff == 4 && (!live || fx != 4 || (!has3d && !hasOS && !hasOC)))   ; S534
    DeD3DCumFX.SetClimaxShots(on3d)
    DeD3DCumFX.SetOStrandsSemen(onOS)
    If hasOC
        If !onOld && !SNBaka_OCumBridge.ShotsDisabled()
            SNBaka_OCumBridge.SetShotsDisabled(True)
            StorageUtil.SetIntValue(None, "DeD.Cum.OCumShotsHeld", 1)
        ElseIf onOld && StorageUtil.GetIntValue(None, "DeD.Cum.OCumShotsHeld", 0) == 1
            SNBaka_OCumBridge.SetShotsDisabled(False)
            StorageUtil.UnsetIntValue(None, "DeD.Cum.OCumShotsHeld")
        EndIf
    EndIf
    If hasCS
        _CumshotSet(onCS)
    EndIf
    Debug.Trace("[SNBaka] Climax Visuals " + fx + " (in effect " + eff + "): 3D CumFX " + on3d + " (there " + has3d + "), OStrands semen " + onOS + " (there " \
        + hasOS + ", hooked " + DeD3DCumFX.OStrandsReady() + "), OCum shots " + onOld + " (there " + hasOC + "), Cumshot " + onCS + " (there " + hasCS + ") -- S521c")
EndFunction

; SexLab Cumshot (CumshotSL.esp, quest CS2SexLabQuest 0x000800, CS2SexLabScript.Initialize): without these three it starts
; no shot by itself; its clean-up events and its hotkey stay.
Function _CumshotSet(Bool abOn) Global
    Quest q = Game.GetFormFromFile(0x000800, "CumshotSL.esp") as Quest
    If !q
        Debug.Trace("[SNBaka] Climax Visuals: Cumshot's SexLab quest was not found -- S521c")
        Return
    EndIf
    If !abOn
        q.UnregisterForModEvent("SexLabOrgasm")
        q.UnregisterForModEvent("SexLabOrgasmSeparate")
        q.UnregisterForModEvent("HookOrgasmStart")
        StorageUtil.SetIntValue(None, "DeD.Cum.CumshotHeld", 1)
    ElseIf StorageUtil.GetIntValue(None, "DeD.Cum.CumshotHeld", 0) == 1
        q.RegisterForModEvent("SexLabOrgasm", "OrgasmSL")
        q.RegisterForModEvent("SexLabOrgasmSeparate", "OrgasmSLSO")
        q.RegisterForModEvent("HookOrgasmStart", "OrgasmSLAll")
        StorageUtil.UnsetIntValue(None, "DeD.Cum.CumshotHeld")
    EndIf
EndFunction

; A SexLab scene starts: Cumshot registered itself again at this load, maybe after DeD held it back.
Function CumshotReapply() Global
    If StorageUtil.GetIntValue(None, "DeD.Cum.CumshotHeld", 0) == 1
        _CumshotSet(False)
        Debug.Trace("[SNBaka] Climax Visuals: Cumshot held back for this SexLab scene -- S521c")
    EndIf
EndFunction

; S521c: what OCum and SexLab P+ drew themselves goes while 3D CumFX's goo shows on them (DeD's own decals already wait);
; _CumFXDecalsBack redraws every marked part when the goo goes. Not with Climax Visuals on "Everything".
Function _HideUnderGoo(Actor a) Global
    If !a || StorageUtil.GetIntValue(None, "DeD.Cum.ClimaxFX", 0) == 4 || !_IsTracked(a) || !DeD3DCumFX.Ready() || DeD3DCumFX.GooCount(a) <= 0
        Return
    EndIf
    StorageUtil.SetFloatValue(a, "DeD_Cum_RedrawRT", Utility.GetCurrentRealTime())   ; SexLab's clear event is our echo
    StorageUtil.SetIntValue(a, "DeD_Cum_DecalAfterGoo", 1)
    If StorageUtil.GetStringValue(a, "DeD_Cum_DecalAfterGooLoc", "") == ""
        StorageUtil.SetStringValue(a, "DeD_Cum_DecalAfterGooLoc", DeDService.GetStateString(a, "cum.last_location", ""))
    EndIf
    If Installed()
        SNBaka_OCumBridge.Clean(a)
    EndIf
    SkyrimNet_BakaSL.ClearCum(a)   ; no-op without SexLab
    Debug.Trace("[SNBaka] cum visual: OCum / SexLab decals on " + a.GetDisplayName() + " hidden, 3D CumFX goo shows -- S521c")
EndFunction

; The same for a decal drawn onto someone who already has goo (the event comes before the drawing).
Function _HideUnderGooSoon(Actor a) Global
    If a && DeD3DCumFX.Ready() && DeD3DCumFX.GooCount(a) > 0
        Utility.Wait(3.0)
        _HideUnderGoo(a)
    EndIf
EndFunction

Function _CumFXDecalsBack(DeD_CumHost akHost, Actor a, String asWhy) Global
    String loc = StorageUtil.GetStringValue(a, "DeD_Cum_DecalAfterGooLoc", "")
    String src = StorageUtil.GetStringValue(a, "DeD_Cum_DecalAfterGooSrc", "")
    StorageUtil.UnsetIntValue(a, "DeD_Cum_DecalAfterGoo")
    If loc == "" || !DeDService.GetStateBool(a, "cum.present", False)
        Return
    EndIf
    If src == "" || src == "cumfx"
        src = _SelectedDecalLane(akHost, "ocum")
    EndIf
    Debug.Trace("[SNBaka] cum visual: DeD decals take over on " + a.GetDisplayName() + " (" + loc + ", " + src + ") - " + asWhy + " -- S510")
    Int n = StorageUtil.StringListCount(a, "DeD_Cum_Locations")   ; S521c: every marked part, not only the last
    If n <= 0
        _ApplyCumVisual(a, loc, src)
        Return
    EndIf
    String[] parts = StorageUtil.StringListToArray(a, "DeD_Cum_Locations")
    Int i = 0
    While i < parts.Length
        _ApplyCumVisual(a, parts[i], src)
        i += 1
    EndWhile
EndFunction

Function HandleCumFXShot(DeD_CumHost akHost, Form akSender) Global
    StorageUtil.SetFormValue(None, "DeD.CumFX.Shooter", akSender)
    StorageUtil.SetFloatValue(None, "DeD.CumFX.ShotRT", Utility.GetCurrentRealTime())
EndFunction

; Goo landed on someone. S521 (3D CumFX 0.6.0): the bridge says which part (strArg "shot|<giver>|<part>" or
; "other|<giver>|<part>"; giver = a signed FormID). A scene source (OCum, the OStim climax fallback, SexLab) that marked
; them in the last few seconds keeps its mark when it named the same part; when the goo landed elsewhere, the goo is
; what the player sees: an inside mark from the same giver (his tip was out when he came) gives way to the goo's part,
; any other mark stays beside it. Nobody marked them (a facial outside a sex action, the hand spray, the climax
; timer): DeD marks the part and cues as any cum source does.
Function HandleCumFXLanded(DeD_CumHost akHost, Form akSender, String asSrc, Float afAmount) Global
    _CumFXLanded(akHost, akSender, asSrc, afAmount)
    If akHost.bEnabled && akHost.bCumDetectionEnabled
        _HideUnderGoo(akSender as Actor)   ; S521c
    EndIf
EndFunction

Function _CumFXLanded(DeD_CumHost akHost, Form akSender, String asSrc, Float afAmount) Global
    Actor a = akSender as Actor
    If !a || !akHost.bEnabled || !akHost.bCumDetectionEnabled
        Return
    EndIf
    String[] f = StringUtil.Split(asSrc, "|")
    String kind = ""
    Actor giver = None
    String area = ""
    If f.Length > 0
        kind = f[0]
    EndIf
    If f.Length > 1 && f[1] != "0"
        giver = Game.GetFormEx(f[1] as Int) as Actor
    EndIf
    If f.Length > 2
        area = f[2]
    EndIf
    If !giver && kind == "shot" && Utility.GetCurrentRealTime() - StorageUtil.GetFloatValue(None, "DeD.CumFX.ShotRT", -100.0) < 30.0
        giver = StorageUtil.GetFormValue(None, "DeD.CumFX.Shooter", None) as Actor
    EndIf
    If giver == a
        giver = None   ; his own spray fell back on him
    EndIf
    If area == ""
        If kind == "shot" && giver
            area = "face"   ; 3D CumFX turns automatic spurts toward the face ([Aim] Face, its default)
        Else
            area = "chest"
        EndIf
    EndIf
    Utility.Wait(4.0)   ; the scene sources' own marking comes first (the OStim fallback waits 3 s)
    Float pc = _AdvancePlayClock()
    Float last = DeDService.GetStateFloat(a, "cum.last_applied_rt", 0.0)
    If last > 0.0 && pc - last < 12.0
        String sceneLoc = DeDService.GetStateString(a, "cum.last_location", "")
        Actor sceneGiver = StorageUtil.GetFormValue(a, "DeD_Cum_LastGiver", None) as Actor
        StorageUtil.SetIntValue(a, "DeD_Cum_DecalAfterGoo", 1)
        If sceneLoc == area || area == "mouth"
            If StorageUtil.GetStringValue(a, "DeD_Cum_DecalAfterGooLoc", "") == ""
                StorageUtil.SetStringValue(a, "DeD_Cum_DecalAfterGooLoc", sceneLoc)
            EndIf
            Debug.Trace("[SNBaka] 3D CumFX: goo on " + a.GetDisplayName() + " (+" + afAmount as Int + ", " + area + ") - already marked by the scene (" + sceneLoc + ") -- S521")
            Return
        EndIf
        Bool inside = sceneLoc == "vagina" || sceneLoc == "rectum" || sceneLoc == "throat"
        If inside && giver && sceneGiver == giver && area != "vagina" && area != "rectum"
            StorageUtil.StringListRemove(a, "DeD_Cum_Locations", sceneLoc, True)
            DeDService.ChartClear(a, "cum", sceneLoc)
            Debug.Trace("[SNBaka] 3D CumFX: " + giver.GetDisplayName() + " came outside " + a.GetDisplayName() + " - the scene's " + sceneLoc + " gives way to the goo's " + area + " -- S521")
        Else
            Debug.Trace("[SNBaka] 3D CumFX: goo on " + a.GetDisplayName() + " (" + area + ") beside the scene's " + sceneLoc + " -- S521")
        EndIf
        _WriteCumState(akHost, a, area, "cumfx", giver)   ; no second cue: the scene's cue already spoke for this climax
        StorageUtil.SetStringValue(a, "DeD_Cum_DecalAfterGooLoc", area)
        StorageUtil.SetStringValue(a, "DeD_Cum_DecalAfterGooSrc", "cumfx")
        Return
    EndIf
    Debug.Trace("[SNBaka] 3D CumFX: goo on " + a.GetDisplayName() + " (+" + afAmount as Int + ", " + asSrc + ") - marked " + area + " -- S521")
    _WriteCumState(akHost, a, area, "cumfx", giver)
    StorageUtil.SetIntValue(a, "DeD_Cum_DecalAfterGoo", 1)
    StorageUtil.SetStringValue(a, "DeD_Cum_DecalAfterGooLoc", area)
    StorageUtil.SetStringValue(a, "DeD_Cum_DecalAfterGooSrc", "cumfx")
    If giver
        _FireCumCue(akHost, giver, a, area)
    EndIf
EndFunction

; S521: 3D CumFX 0.6.0's mouthful - his spurts went into her mouth (strArg = the giver as a signed FormID, numArg = the
; volume). Marks "mouth" with the giver; cues unless a scene source marked her in the last few seconds. The swallow is
; Fill Her Up's (its host listens for DeD_CumFX_Swallowed); the Cum module keeps the mouth mark until it expires.
Function HandleCumFXMouth(DeD_CumHost akHost, Form akSender, String asGiver, Float afVolume) Global
    Actor a = akSender as Actor
    If !a || !akHost.bEnabled || !akHost.bCumDetectionEnabled
        Return
    EndIf
    Actor giver = None
    If asGiver != "" && asGiver != "0"
        giver = Game.GetFormEx(asGiver as Int) as Actor
    EndIf
    If giver == a
        giver = None
    EndIf
    Utility.Wait(3.0)   ; the scene sources first
    Float pc = _AdvancePlayClock()
    Float last = DeDService.GetStateFloat(a, "cum.last_applied_rt", 0.0)
    Bool marked = last > 0.0 && pc - last < 12.0
    String sceneLoc = DeDService.GetStateString(a, "cum.last_location", "")
    If marked && (sceneLoc == "mouth" || sceneLoc == "throat")
        Debug.Trace("[SNBaka] 3D CumFX: a mouthful for " + a.GetDisplayName() + " - already marked by the scene (" + sceneLoc + ") -- S521")
        Return
    EndIf
    Debug.Trace("[SNBaka] 3D CumFX: a mouthful for " + a.GetDisplayName() + " (" + afVolume + " u3) - marked mouth (scene mark " + marked + ") -- S521")
    _WriteCumState(akHost, a, "mouth", "cumfx", giver)
    If giver && !marked
        _FireCumCue(akHost, giver, a, "mouth")
    EndIf
EndFunction

; S537: 3D CumFX's mouthful moments as SkyrimNet events - she shows it ("show") or swallows it ("swallow").
; The event's first actor is her, the second the giver (strArg, a signed FormID; may be unknown). DRAFT texts
; (pending-approvals 198 / 199); the triggers sdb_cumfx_show / sdb_cumfx_swallow narrate the reaction.
Function HandleCumFXMouthMoment(DeD_CumHost akHost, Form akSender, String asGiver, String asWhat) Global
    Actor a = akSender as Actor
    If !a || !akHost.bEnabled || !akHost.bCumDetectionEnabled
        Debug.Trace("[SNBaka] 3D CumFX " + asWhat + ": no event (no person, or the Cum module is off) -- S537 CUMFX-" + asWhat)
        Return
    EndIf
    Actor giver = None
    If asGiver != "" && asGiver != "0"
        giver = Game.GetFormEx(asGiver as Int) as Actor
    EndIf
    If giver == a
        giver = None
    EndIf
    String desc
    String typ
    If asWhat == "show"
        typ = "sdb_cumfx_show"
        If giver
            desc = a.GetDisplayName() + " opens their mouth to show " + giver.GetDisplayName() + " the cum still held on their tongue."   ; DRAFT (register 198)
        Else
            desc = a.GetDisplayName() + " opens their mouth to show the cum still held on their tongue."   ; DRAFT (register 198)
        EndIf
    Else
        typ = "sdb_cumfx_swallow"
        If giver
            desc = a.GetDisplayName() + " swallows the mouthful of " + giver.GetDisplayName() + "'s cum."   ; DRAFT (register 199)
        Else
            desc = a.GetDisplayName() + " swallows the mouthful of cum."   ; DRAFT (register 199)
        EndIf
    EndIf
    Debug.Trace("[SNBaka] 3D CumFX " + asWhat + ": " + typ + " for " + a.GetDisplayName() + " (giver " + giver + ") -- S537 CUMFX-" + asWhat)
    _Emit(typ, desc, a, giver)
EndFunction

; 3D CumFX's own fading, washing or clearing took the goo (not DeD's): DeD's decals carry the marking's remaining time.
Function HandleCumFXCleared(DeD_CumHost akHost, Form akSender) Global
    Actor a = akSender as Actor
    If !a || StorageUtil.GetIntValue(a, "DeD_Cum_DecalAfterGoo", 0) != 1
        Return
    EndIf
    If Utility.GetCurrentRealTime() - StorageUtil.GetFloatValue(a, "DeD_Cum_SelfClearRT", -100.0) < 5.0
        Return   ; DeD's own clear
    EndIf
    _CumFXDecalsBack(akHost, a, "3D CumFX's goo is gone")
EndFunction

Function HandleOStimOrgasm(DeD_CumHost akHost, String asSceneID, Float afThreadID, Form akSender) Global
    If !akHost.bEnabled || !akHost.bCumDetectionEnabled
        Return
    EndIf
    Actor cummer = akSender as Actor
    Int tid = afThreadID as Int
    Actor[] acts = OThread.GetActors(tid)
    If !cummer || !acts
        Return
    EndIf
    Int ci = acts.Find(cummer)
    If ci < 0 || !OActorUtil.HasSchlong(cummer)
        Return
    EndIf
    String sc = asSceneID
    Int ri = _OStimReceiver(sc, ci)
    If ri < 0
        String sLast = StorageUtil.GetStringValue(None, "DeD.OStim.SexScene." + tid, "")
        If sLast != "" && sLast != sc
            sc = sLast
            ri = _OStimReceiver(sc, ci)
        EndIf
    EndIf
    If ri < 0 || ri >= acts.Length || acts[ri] == cummer || !acts[ri]
        Debug.Trace("[SNBaka] OStim climax: no receiver for " + cummer.GetDisplayName() + " in " + asSceneID + " or the last sex scene -- S468")
        Return
    EndIf
    Actor cummed = acts[ri]
    String area = _OStimReceiverArea(sc, ci)
    Float before = DeDService.GetStateFloat(cummed, "cum.last_applied_rt", 0.0)
    Utility.Wait(3.0)
    If DeDService.GetStateFloat(cummed, "cum.last_applied_rt", 0.0) != before
        Debug.Trace("[SNBaka] OStim climax: " + cummed.GetDisplayName() + " was marked (OCum) - no fallback -- S468")
        Return
    EndIf
    Debug.Trace("[SNBaka] OStim climax FALLBACK: " + cummer.GetDisplayName() + " -> " + cummed.GetDisplayName() + " (" + area + ", scene " + sc + "): nothing marked them -- S468")
    _WriteCumState(akHost, cummed, area, "ocum", cummer)
    _FireCumCue(akHost, cummer, cummed, area)
    _ApplyCumVisual(cummed, area, _SelectedDecalLane(akHost, "ocum"))
EndFunction

; S468: the receiver's index for the cummer at aiIndex (the one with the penis: actor of vaginal / anal sex, target of a
; blowjob / deepthroat; oral wins, as in the Fill module), or -1.
Int Function _OStimReceiver(String asSceneID, Int aiIndex) Global
    Int r = -1
    Int k = OMetadata.FindActionForActor(asSceneID, aiIndex, "vaginalsex")
    If k != -1
        r = OMetadata.GetActionTarget(asSceneID, k)
    EndIf
    k = OMetadata.FindActionForActor(asSceneID, aiIndex, "analsex")
    If k != -1
        r = OMetadata.GetActionTarget(asSceneID, k)
    EndIf
    k = OMetadata.FindActionForTarget(asSceneID, aiIndex, "blowjob")
    If k == -1
        k = OMetadata.FindActionForTarget(asSceneID, aiIndex, "deepthroat")
    EndIf
    If k != -1
        r = OMetadata.GetActionActor(asSceneID, k)
    EndIf
    Return r
EndFunction

String Function _OStimReceiverArea(String asSceneID, Int aiIndex) Global
    If OMetadata.FindActionForTarget(asSceneID, aiIndex, "blowjob") != -1 || OMetadata.FindActionForTarget(asSceneID, aiIndex, "deepthroat") != -1
        Return "mouth"
    ElseIf OMetadata.FindActionForActor(asSceneID, aiIndex, "analsex") != -1
        Return "rectum"
    EndIf
    Return "vagina"
EndFunction

; S468: the thread's last scene with a sex action (OStim's scene change), for a climax in a scene without one (a
; climax idle). StorageUtil DeD.OStim.SexScene.<thread>; cleared at the thread's start. Both the Fill and the Cum
; modules keep it (neither needs the other).
Function RememberSexScene(Int aiThreadID) Global
    String sc = OThread.GetScene(aiThreadID)
    If sc == "" || StorageUtil.GetStringValue(None, "DeD.OStim.SceneSeen." + aiThreadID, "") == sc
        Return    ; S499: this scene was already looked at (FHU and Cum both hear the event)
    EndIf
    StorageUtil.SetStringValue(None, "DeD.OStim.SceneSeen." + aiThreadID, sc)
    Actor[] acts = OThread.GetActors(aiThreadID)
    If !acts
        Return
    EndIf
    Int i = 0
    While i < acts.Length
        If OMetadata.FindActionForActor(sc, i, "vaginalsex") != -1 || OMetadata.FindActionForActor(sc, i, "analsex") != -1 \
            || OMetadata.FindActionForTarget(sc, i, "blowjob") != -1 || OMetadata.FindActionForTarget(sc, i, "deepthroat") != -1
            StorageUtil.SetStringValue(None, "DeD.OStim.SexScene." + aiThreadID, sc)
            Return
        EndIf
        i += 1
    EndWhile
EndFunction

Function ForgetSexScene(Int aiThreadID) Global
    StorageUtil.UnsetStringValue(None, "DeD.OStim.SexScene." + aiThreadID)
    StorageUtil.UnsetStringValue(None, "DeD.OStim.SceneSeen." + aiThreadID)    ; S499
EndFunction
