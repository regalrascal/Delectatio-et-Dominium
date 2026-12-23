Scriptname SNBaka_FHUInflationModule
; REV-96 Task 2: FHU-inflation module (recordless detection class -- module contract
; point 3, fomod.md section architecture). Extracted BEHAVIOR-PRESERVING from the
; REV-63/65 detection-triggers section of SkyrimNet_BakaIntegration.psc (the ?64
; class: signatures and sentinels moved verbatim; only the call shape changed).
; The FHU HEARTBEAT SELF-HEAL pattern (REV-65: the poll arms from Setup() AND the
; OnUpdateGameTime heartbeat because the MCM reload chain was stale at save-load) is
; PRESERVED IN FULL: the arming points (Setup + heartbeat), the idempotent arming
; guard, and the multiplexed real-time tick all remain on the motherboard -- a
; recordless script cannot own an OnUpdate chain. This module owns the poll BODY and
; the cue logic only.
;
; REV-149 (FHU v2 session 1) ADDS, per the REV-136 rulings + the mid-REV-149 user
; rulings (hook choice + orifice-aware inflate):
;   (a) ENTRY-AROUSAL CAPTURE: HandleSceneStartSL stashes per-actor arousal tier at
;       SL scene start (HookAnimationStart, user-ruled capture point; the REV-82
;       chain via the motherboard's _DaemonArousalTier) + consent context (thread
;       IsAggressive / VictimRef), cleared at scene end (HookAnimationEnd). The
;       INSTANT inflate cue's arousal branch reads the STASHED tier, never the live
;       post-collapse read.
;   (b) CONSENT-CONTEXT PRIMARY: the inflate cue branches on the stashed consent
;       context FIRST (1 consensual / 2 non-consensual / absent = agnostic per the
;       sec.81 1c precedent), arousal tier secondary.
;   (c) DEFLATE/AMBIENT KEEP THE LIVE READ: no capture machinery on those paths;
;       wording treats the post-collapse state as the state.
;   (d) CREATURE-CUM AMBIENT CUE: poll-tick ambient (one shot per inflation
;       episode, sentinel'd skips for human/unsupported injectors) when the
;       inflation source resolves to a non-human creature; {{creature}} resolves to
;       the race EDITOR ID via the injector formlists + MiscUtil.GetRaceEditorID
;       (pre-check 3.2 verdict: a real race name, not just a race class); canned
;       one-liners per creature class keyed to the FHU per-race cum-effect
;       FormLists (the enumeration source), generic fallback for the rest.
;       Template fixed fields USER-QUOTED (REV-136 ruling (d)), register-cited;
;       canned lines are sec.7 DRAFTs (rev-149, approval pending).
;   (e) PER-ORIFICE DEFLATE: sdb_fhu_deflate_vaginal / _anal / _oral fired per the
;       three-literal discriminator (which sr.inflater.cum.* float dropped); the
;       generic sdb_fhu_deflate is RETIRED with them (retire-and-replace).
;   NEW (mid-REV-149 user ruling): the INSTANT inflate cue is ORIFICE-AWARE -- the
;       wording branches on the dominant cum.* delta at inflate time.
;
;   HONEST PREMISE CORRECTION (REV-149 pre-check 3.3, evidence-cited): the v1
;   PollLevels walked ONLY sr.inflater.amount; the three per-orifice floats were
;   never read. This revision EXTENDS the poll with per-orifice caches
;   (SNBaka.FHULast.V/.A/.O.<formid>) -- the discriminator is sound, the "v1 poll
;   walks them already" premise was false.
;
;   OStim parity (mid-REV-149 user ruling): [REV-184 D1 CORRECTION] the
;   OStim capture driver IS NOW BUILT -- HandleOStimOrgasm (armed on the
;   motherboard via RegisterForModEvent("ostim_actor_orgasm"), presence-gated
;   on OStim.esp) drives fills OStim-side with the 0.18 bridge's own metadata
;   chain, and the REV-155 double-fire guard stands down when the bridge owns
;   the lane (srq.ocummale present). SL-present behavior is UNTOUCHED by
;   design (additive): the SexLab hooks stay byte-current; the driver only
;   arms the OStim listener. DUAL-SOURCE CENSUS (REV-184 Leg 1.1): both
;   community sources carry the SAME plugin name (sr_FillHerUp.esp) ->
;   mutually exclusive in MO2; PRIMARY = "SL FHU Baka Ostim 0.18" bridge
;   (masters match the installed-profile surface: Skyrim/DG/DB/SLAroused/
;   OStim/OCum; hotfix overlay, 7 pex, least new surface, matches this
;   module's 0x000D63 detection + the REV-155 guard contract). FALLBACK =
;   "Fill Her Up - OStim Edition v0.4.1" (Lirael Atelier/BaboFactory standalone
;   edition, masters Skyrim/DG/DB ONLY, own sr_FHUOStim.pex shim, full ~130-
;   pex dist incl. meshes/sounds) -- redundant as a DeD source (same form
;   0x000D63 satisfies Installed()), viable only if the bridge misbehaves.
;   The MO2 install of either source is the USER's choice (the runbook step
;   documents 0.18 as the OStim-only enabler; it replaces base FHU 2.11's
;   esp by name).
;
;   REV-154 (FHU v2 final lane) ADDS: the AMBIENT BYSTANDER REACTION CUE (the
;   planner's 30%/60% expose bands, the cum-ambient REV-122/127/133c/134a/134f
;   pattern applied to FHU; the user's 2026-10-24 shape: prompt-directed cue to
;   the reacting actor + MCM-gated direct narration follow-up):
;   (a) while an actor's inflation amount sits at/above the NOTICEABLE band
;       (default 30% of FHU maxInflation -- the MCM slider is the user valve
;       per the C5 ruling; FHU's own percentage math is amount/maxInflation*100,
;       sr_inflateQuest L3394, maxInflationDefault 6.0 = sr_inflateConfig L60),
;       a per-actor ambient reaction cue fires every 60s real time: ONE
;       RegisterEvent("sdb_fhu_ambient", desc, akActor, None) -- the cum-ambient
;       entry-19 subjectless/gamemaster shape ("Nearby characters notice ..."),
;       P2 trigger-bus semantics per the REV-134a restore (RegisterEvent IS the
;       load-bearing emission; NO cue yaml -- same as sdb_cum_ambient).
;   (b) wording branches by BAND (noticeable = curious stares / suggestive
;       comments; heavy = scandalized whispers -- the planner rows) and by
;       SOURCE (creature-sourced reads the creature class; human-sourced reads
;       generic; indeterminate source SKIPS cleanly, sentinel'd). Band + source
;       wordings are sec.7 DRAFTs (rev-154, register entry 34).
;   (c) LIFECYCLE: anchor at first band crossing -- the first ambient fires AT
;       BAND ENTRY (REV-164 first-fire acceleration; the instant cue owns the fresh-inflation
;       moment; no catch-up per the REV-127 rule); keys clear when the amount
;       drops below the noticeable band (deflate / the module's clear paths);
;       a 7200s-RT failsafe-class lifetime guard exhausts the episode so a
;       stuck state cannot fire forever.
;   (d) MCM-GATED NARRATION FOLLOW-UP (the second surface, the 153/134f
;       pattern): bFHUAmbientNarration (Fill Her Up MCM "Ambient Narration",
;       DEFAULT OFF) gates sdb_fhu_ambient_narr -- the yaml
;       sdb_fhu_ambient_narr.yaml (eventType-only, direct_narration, guidance
;       = sec.7 DRAFT, register entry 34) matches that event type ONLY.
;
; State: NONE of its own beyond StorageUtil (all keys None-keyed with the actor
; formid embedded, same convention as the v1 FHULast cache). The
; bFHUInflationEnabled toggle remains the motherboard's Auto property (read
; through akHost). Keys:
;   SNBaka.FHULast.<formid>          amount cache (v1, unchanged)
;   SNBaka.FHULast.V/A/O.<formid>    per-orifice cum caches (REV-149)
;   SNBaka.FHU.EntryTier.<formid>    captured arousal tier 1/2/3 (absent = no capture)
;   SNBaka.FHU.EntryContext.<formid> 1 consensual / 2 non-consensual (absent = agnostic)
;   SNBaka.FHUCreatureFired.<formid> creature-ambient episode flag
;   SNBaka.FHU.AmbNext.<formid>    ambient-expose next-fire RT stamp (0/absent = not anchored)
;   SNBaka.FHU.AmbStart.<formid>   ambient-expose episode start RT (lifetime guard)
;   SNBaka.FHU.AmbDone.<formid>    ambient-expose failsafe-exhausted flag (REV-154)
;
; Logging: every sentinel goes through akHost._Log() -- identical strings, identical
; bDebugLog gating (sentinel parity per sec.67; the [SNBaka] tag preserved
; verbatim). RegisterEvent desc strings are ASCII (REV-146a rider) and
; sec.7-DRAFT-flagged.

; ---- Presence probe (cached; absence cached on the None key once -- the
; SNBakaSL.Absent-cache lesson). MOVED VERBATIM from the motherboard's _FHUInstalled.
; sr_inflateQuest QUST 0x000D63 in sr_FillHerUp.esp (formID parsed from the plugin
; binary; identical in BOTH installed variants -- the base hotfix esp and the
; "SL FHU Baka Ostim 0.18" patch esp). ----
Bool Function Installed() Global
    ; S316 fix: the absence used to be cached in StorageUtil on the None key, which rides the
    ; SAVE - a game first run without the mod never detected it after the mod was installed.
    ; The SKSE load-order lookup below is error-free when the plugin is absent, so no cache.
    If Game.GetModByName("sr_FillHerUp.esp") == 255 && Game.GetLightModByName("sr_FillHerUp.esp") == 65535
        Return False
    EndIf
    Return Game.GetFormFromFile(0x000D63, "sr_FillHerUp.esp") != None
EndFunction

; ---- FHU INFLATION AWARENESS (Task 3b: fallback poll design) ----
; What FHU's external stack actually exposes (as-read): sr_InfEventManager's
; broadcast system exists to register REFERENCE-ALIAS event scripts -- joining needs
; esp records in sr_FillHerUp.esp, which is out of the Papyrus-only scope, so the
; formal handshake is NOT joined (flagged, not improvised).
; FHU's ModEvents carry no per-actor level payload (sr.inflater.start/.absorb are
; parameterless broadcasts; fhu.playerInflated / fhu.playerCumUpdate are player-only).
; The per-actor level surface is StorageUtil:
;   sr.inflater.amount (float, per actor) -- the level scale behind the 10 stage armors
;   sr.inflater.cum.vaginal/.anal/.oral (floats, per actor) -- per-orifice loads
;   sr.inflater.injector / .analinjector (formlists, per inflated actor) -- who injected
;   sr.inflater.Actors (formlist, keyed on the sr_inflateQuest form 0x000D63)
; Level changes forward as sdb_fhu_inflate (increase) / per-orifice deflate types
; (decrease, REV-149). sr.inflater.start is used ONLY as an immediate-poll nudge.
;
; REV-96: MOVED BODY of the motherboard's OnFHUStartSignal event (zero-arg handler --
; sr.inflater.start is a parameterless broadcast; the rev-63 4-slot shape is retired).
Function HandleFHUStartSignal(DeD_FHUHost akHost) Global
    If akHost.bEnabled && akHost.bFHUInflationEnabled && Installed()
        akHost._Log("[SNBaka] OnFHUStartSignal: sr.inflater.start received -- level poll in 2 s (S499: coalesced)")
        akHost.RegisterForSingleUpdate(2.0)    ; S499: replaces the pending 10 s update; a burst of signals = one poll
        _ReadJobs("DeD_FHUJob")    ; S523: an expel among them is cued now
    EndIf
EndFunction

; ---- REV-149 (a)/(b): ENTRY CAPTURE at SL scene start ----
; Armed on the motherboard as OnSLAnimationStart (HookAnimationStart -- user-ruled
; capture point mid-REV-149: fires once at true scene start; payload 2-push
; PushInt(thread_id), PushBool(HasPlayer), same shape as the proven HookStageEnd).
; Capture-only: this module NEVER drives FHU inflation.
Function HandleSceneStartSL(DeD_FHUHost akHost, Int aiThreadID) Global
    If !(akHost.bEnabled && akHost.bFHUInflationEnabled && Installed())
        Return
    EndIf
    If !SkyrimNet_BakaSL.Installed()
        akHost._Log("[SNBaka] FHU entry-capture: SexLab accessor None -- no capture for thread " + aiThreadID)
        Return
    EndIf
    Actor[] acts = SkyrimNet_BakaSL.SLThreadPositions(aiThreadID)    ; S420: SexLab's types live in the bridge
    If !acts
        akHost._Log("[SNBaka] FHU entry-capture: no controller for thread " + aiThreadID + " -- no capture")
        Return
    EndIf
    ReceiversApply(akHost, "SexLab scene " + aiThreadID + " starts")    ; FHU-RECV: FHU registered again at this load
    Actor victim = SkyrimNet_BakaSL.AggressiveVictim(aiThreadID)
    Int i = 0
    While i < acts.Length
        Actor a = acts[i]
        If a
            Int tier = akHost._DaemonArousalTier(a)
            Int ctx = 1
            If victim && a == victim
                ctx = 2
            EndIf
            String sCtx = "consensual"
            If ctx == 2
                sCtx = "non-consensual"
            EndIf
            StorageUtil.SetIntValue(None, "SNBaka.FHU.EntryTier." + a.GetFormID(), tier)
            StorageUtil.SetIntValue(None, "SNBaka.FHU.EntryContext." + a.GetFormID(), ctx)
            StorageUtil.SetFloatValue(None, "SNBaka.FHU.EntryEndRT." + a.GetFormID(), 0.0)
            StorageUtil.SetIntValue(a, "SNBaka.FHU.InSL", 1)    ; S521: FHU fills SexLab scenes itself at the end
            akHost._Log("[SNBaka] FHU entry-capture: " + a.GetDisplayName() + " arousal tier " + tier + " context " + sCtx + " (thread " + aiThreadID + ")")
        EndIf
        i += 1
    EndWhile
EndFunction

; ---- REV-149 (a): CAPTURE CLEARED at SL scene end ----
; Armed as OnSLAnimationEnd (HookAnimationEnd -- the capture/clear bracket ruling).
Function HandleSceneEndSL(DeD_FHUHost akHost, Int aiThreadID) Global
    If !(akHost.bEnabled && akHost.bFHUInflationEnabled && Installed())
        Return
    EndIf
    Actor[] acts = SkyrimNet_BakaSL.SLThreadPositions(aiThreadID)    ; S420
    If !acts
        Return
    EndIf
    Int i = 0
    While i < acts.Length
        Actor a = acts[i]
        If a
            ; S365 leg 3: kept 60 s after the end (_EntryValid) -- the inflate cue lands up to a poll later.
            StorageUtil.SetFloatValue(None, "SNBaka.FHU.EntryEndRT." + a.GetFormID(), _FHUNow())
            StorageUtil.UnsetIntValue(a, "SNBaka.FHU.InSL")    ; S521
            akHost._Log("[SNBaka] FHU entry-capture cleared at scene end: " + a.GetDisplayName() + " (thread " + aiThreadID + ")")
        EndIf
        i += 1
    EndWhile
EndFunction

; REV-96: MOVED VERBATIM from the motherboard's _PollFHULevels (called by the
; motherboard's multiplexed OnUpdate tick and the seed pass in its _FHUStartPoll).
; REV-149: body EXTENDED -- per-orifice caches + the creature-ambient pass ride
; the same 10s poll (no new timer class; accept-the-mechanic per ruling (c)).
; REV-159 (dogfood 2.1 fix, RELEASE-BLOCKING): the installed FHU Baka Edition
; 2.11 writes sr.inflater.amount ONE-SHOT at Inflate() end -- the FormListAdd
; and the amount write land together, between two poll ticks (verified in the
; 2.11 sources: sr_inflateThread.Inflate tail, FormListAdd + SetFloatValue
; adjacent). The v1 semantics treated an actor's FIRST sighting as baseline-
; only (last == -1 -> record, no fire) -- correct when the poll could watch
; the amount climb tick by tick, but under the one-shot write contract the
; poll only ever sees the FINAL amount on first sight, so every FIRST
; inflation of an actor was silently swallowed (the dogfood: cue chain dead,
; SL + OStim both, no log errors). Fix: on LIVE polls (not the arm-time seed
; pass, abSeedPass=True) a first-sighting with cur > 0 fires the inflate cue
; with last = 0 -- the full jump is the event. Re-inflations of already-
; baselined actors and deflates (progressive writes) are unchanged. The
; arm-time seed pass keeps baseline-only semantics so a stale inflated actor
; never fires a boot cue.
Function PollLevels(DeD_FHUHost akHost, Bool abSeedPass = False, Bool abKeepClock = False) Global
    ; S365 leg 1 (audit F1/F2/F3): the poll now tracks the TOTAL load (FHU's amount = vaginal + anal, plus oral --
    ; FHU's own belly morph is amount + oral on one scale, sr_inflateQuest.ApplyBellyMorphs), writes the three
    ; per-orifice caches EVERY pass (F1: they were never written, so the orifice word and every full deflate were
    ; wrong), and passes FHU's digestion / absorption state so those quiet changes never read as fills or expels.
    Form fhq = Game.GetFormFromFile(0x000D63, "sr_FillHerUp.esp")
    If !fhq
        StorageUtil.UnsetFormValue(None, "DeD.FHU.Quest")
        Return
    EndIf
    StorageUtil.SetFormValue(None, "DeD.FHU.Quest", fhq)    ; S499: the decorators' cached quest form
    ; S499: one pass at a time (the timer, the start signal and the climax used to run passes side by side, and two
    ; could fire the same cue); a stamp older than 30 s or from an earlier session is ignored.
    Float busyRT = Utility.GetCurrentRealTime()
    Float busy = StorageUtil.GetFloatValue(None, "SNBaka.FHU.PollBusyRT", -1000.0)
    If busy <= busyRT && busyRT - busy < 30.0
        Debug.Trace("[SNBaka] FHU poll: a pass is already running - this one skipped (S499)")
        Return
    EndIf
    StorageUtil.SetFloatValue(None, "SNBaka.FHU.PollBusyRT", busyRT)
    Bool digestOn = SNBaka_FHUBridge.OralDigestOn()    ; S420: FHU's types live in the bridge
    Float sinceAbsorb = _FHUNow() - StorageUtil.GetFloatValue(None, "SNBaka.FHU.AbsorbRT", -9999.0)
    Bool absorbWin = sinceAbsorb >= 0.0 && sinceAbsorb < 30.0
    _AdvanceFHUClock(abSeedPass && !abKeepClock)    ; S365 leg 3 (F10); S499 (B6): a settings change keeps the clock
    Int n = StorageUtil.FormListCount(fhq, "sr.inflater.Actors")
    ; S499: per-pass constants (were re-read per actor: max inflation 3x, the floors through the host, the clock)
    Float maxInfl = _FHUMaxInflation()
    StorageUtil.SetFloatValue(None, "DeD.FHU.MaxInfl", maxInfl)
    StorageUtil.SetFloatValue(None, "DeD.FHU.OralMax", _FHUOralMax())    ; S535: for the bio's own-body facts
    StorageUtil.SetFloatValue(None, "DeD.FHU.HoldHours", SNBaka_FHUBridge.HoldHours())
    StorageUtil.SetIntValue(None, "DeD.FHU.OralDigest", digestOn as Int)
    Float fNotice = maxInfl * (StorageUtil.GetIntValue(None, "DeD.FHU.NoticeBand", 30) as Float) / 100.0
    Float fHeavy = maxInfl * (StorageUtil.GetIntValue(None, "DeD.FHU.HeavyBand", 60) as Float) / 100.0
    If fHeavy < fNotice
        fHeavy = fNotice
    EndIf
    Float now = _FHUClock()
    Keyword kPlugV = None
    Keyword kPlugA = None
    If n > 0
        kPlugV = Keyword.GetKeyword("zad_DeviousPlugVaginal")
        kPlugA = Keyword.GetKeyword("zad_DeviousPlugAnal")
    EndIf
    Actor player = Game.GetPlayer()
    Bool purge = abSeedPass && StorageUtil.GetIntValue(None, "SNBaka.FHU.S365Clock", 0) == 0
    If purge
        StorageUtil.SetIntValue(None, "SNBaka.FHU.S365Clock", 1)
    EndIf
    player.SendModEvent("DeD_BellyPass", "begin")    ; S545: DeDService keeps what everyone carries (get_ded_belly)
    Int i = 0
    While i < n
        Actor a = StorageUtil.FormListGet(fhq, "sr.inflater.Actors", i) as Actor
        If a && purge
            StorageUtil.UnsetFloatValue(None, "SNBaka.FHU.AmbNext." + a.GetFormID())
            StorageUtil.UnsetFloatValue(None, "SNBaka.FHU.AmbStart." + a.GetFormID())
            StorageUtil.UnsetIntValue(None, "SNBaka.FHU.AmbDone." + a.GetFormID())
        EndIf
        If a
            Float curV = StorageUtil.GetFloatValue(a, "sr.inflater.cum.vaginal", 0.0)
            Float curA = StorageUtil.GetFloatValue(a, "sr.inflater.cum.anal", 0.0)
            Float curO = StorageUtil.GetFloatValue(a, "sr.inflater.cum.oral", 0.0)
            Float cur = _Fullness(a)
            String sId = a.GetFormID()
            Float last = StorageUtil.GetFloatValue(None, "SNBaka.FHULast." + sId, -1.0)
            Float lastV = StorageUtil.GetFloatValue(None, "SNBaka.FHULast.V." + sId, -1.0)
            Float lastA = StorageUtil.GetFloatValue(None, "SNBaka.FHULast.A." + sId, -1.0)
            Float lastO = StorageUtil.GetFloatValue(None, "SNBaka.FHULast.O." + sId, -1.0)
            If last < 0.0
                If !abSeedPass && cur > 0.0
                    ; REV-159 first sighting on a LIVE poll (FHU's one-shot write): the full 0 -> cur jump is the event.
                    _FireChange(akHost, a, 0.0, cur, 0.0, curV, 0.0, curA, 0.0, curO, digestOn, absorbWin)
                    akHost._Log("[SNBaka] FHU first-sighting fire (REV-159): " + a.GetDisplayName() + " total 0.0 -> " + cur + " (S365: total = amount + oral)")
                EndIf
            ElseIf lastV < 0.0
                ; S365 upgrade path: a save from before leg 1 has the total cache but no per-orifice baseline --
                ; re-baseline silently once (no cue can be attributed honestly).
                akHost._Log("[SNBaka] FHU S365 re-baseline: " + a.GetDisplayName() + " per-orifice caches seeded (V " + curV + " A " + curA + " O " + curO + "), no cue")
            ElseIf Math.Abs(curV - lastV) > 0.001 || Math.Abs(curA - lastA) > 0.001 || Math.Abs(curO - lastO) > 0.001 || Math.Abs(cur - last) > 0.001
                _FireChange(akHost, a, last, cur, lastV, curV, lastA, curA, lastO, curO, digestOn, absorbWin)
            EndIf
            If lastV >= 0.0 || last < 0.0
                _ChartTrack(a, lastV, curV, lastA, curA, lastO, curO)    ; S520: the body chart ledger
            EndIf
            ; F1: all four caches, every pass
            StorageUtil.SetFloatValue(None, "SNBaka.FHULast." + sId, cur)
            StorageUtil.SetFloatValue(None, "SNBaka.FHULast.V." + sId, curV)
            StorageUtil.SetFloatValue(None, "SNBaka.FHULast.A." + sId, curA)
            StorageUtil.SetFloatValue(None, "SNBaka.FHULast.O." + sId, curO)
            BellyPush(a)    ; S545: after the ledger, before any cue about them below
            _CheckCreatureAmbient(akHost, a, cur, curV, curA, curO)
            _CheckAmbientExposeP(akHost, a, cur, sId, fNotice, fHeavy, now, player)   ; REV-154; S499: constants passed in
            _CheckPluggedP(a, cur, curV, curA, sId, fNotice, kPlugV, kPlugA)    ; S365 leg 3 (F12); S499
        EndIf
        i += 1
    EndWhile
    player.SendModEvent("DeD_BellyPass", "end")    ; S545: whoever this pass did not name carries nothing
    StorageUtil.UnsetFloatValue(None, "SNBaka.FHU.PollBusyRT")
EndFunction

; S545 ([S538b] run: 41 s after her stomach was empty Sigrid was told the old numbers and said so): SkyrimNet answers a
; Papyrus decorator with the value it last got. So each person's state goes to DeDService when it changes, and the
; prompt reads it there (native decorator get_ded_belly, always the present state).
Function BellyPush(Actor akActor) Global
    If akActor
        akActor.SendModEvent("DeD_BellyFacts", _OwnBodyJson(akActor, _Fullness(akActor), _AmbNoticeFloor()))
    EndIf
EndFunction

; S545: FHU writes the new amounts when an expel ENDS and sends nothing then: look every 3 s for the minute after a start.
Float Function NextPoll(Float afNormal) Global
    Float since = _FHUNow() - StorageUtil.GetFloatValue(None, "SNBaka.FHU.ExpelAnyRT", -9999.0)
    If since >= 0.0 && since < 60.0 && afNormal > 3.0
        Return 3.0
    EndIf
    Return afNormal
EndFunction

; S545: SkyrimNet without native decorators: 0176_ded_fhu.prompt still calls get_ded_belly; empty = use the script's facts.
String Function BellyUnknown(Actor akActor) Global
    Return ""
EndFunction

Function BellyNoNative() Global
    Int rc = SkyrimNetApi.RegisterDecorator("get_ded_belly", "SNBaka_FHUInflationModule", "BellyUnknown")
    Debug.Trace("[SNBaka][FHU] S545 get_ded_belly is not native here: an empty one registered, rc=" + rc)
EndFunction

; S365 leg 1 (F2): the load DeD reasons about = FHU's amount (vaginal + anal) + oral, the same sum FHU's belly
; morph shows (sr_inflateQuest.ApplyBellyMorphs: GetInflation + GetOralCum on one scale).
Float Function _Fullness(Actor akActor) Global
    If !akActor
        Return 0.0
    EndIf
    Return StorageUtil.GetFloatValue(akActor, "sr.inflater.amount", 0.0) + StorageUtil.GetFloatValue(akActor, "sr.inflater.cum.oral", 0.0)
EndFunction

; S365 leg 1 (F3): FHU's absorb broadcast (sr_inflateQuest.AbsorptionQueued, sent right before its absorb threads
; run). Vaginal / anal drops within 30 s of it are quiet absorption, not an expel.
Function HandleFHUAbsorbSignal(DeD_FHUHost akHost) Global
    If akHost.bEnabled && akHost.bFHUInflationEnabled && Installed()
        StorageUtil.SetFloatValue(None, "SNBaka.FHU.AbsorbRT", _FHUNow())
        _ReadJobs("DeD_FHUAbsorbJob")    ; S523: who absorbs - never an expel
        akHost._Log("[SNBaka] FHU absorb signal: sr.inflater.absorb received -- drops in the next 30s are absorption (S365 F3)")
    EndIf
EndFunction

; REV-149 cue logic; S365 leg 1 REWRITE of the classification (F1/F2/F3). Per orifice: a rise is a fill, a drop
; an expel, EXCEPT (a) Digest Sperm on (FHU global sr_OnEventAbsorbSpermOral = 1): an oral drop is digestion and an
; anal rise in the same poll is the digestion transfer (DigestOral moves oral into the anal pool) -- both silent;
; (b) inside the absorb window: vaginal / anal drops are absorption -- silent. Any remaining fill wins over drops
; (the instant cue, orifice = the largest fill); else the largest drop is the expel cue. Wording rule 3b-ii stands.
Function _FireChange(DeD_FHUHost akHost, Actor akActor, Float afLast, Float afCur, \
        Float afLastV, Float afCurV, Float afLastA, Float afCurA, Float afLastO, Float afCurO, \
        Bool abDigestOn = False, Bool abAbsorbWin = False) Global
    String sId = akActor.GetFormID()
    Float dV = afCurV - afLastV
    Float dA = afCurA - afLastA
    Float dO = afCurO - afLastO
    Float fillV = 0.0
    Float fillA = 0.0
    Float fillO = 0.0
    Float dropV = 0.0
    Float dropA = 0.0
    Float dropO = 0.0
    If dV > 0.001
        fillV = dV
    ElseIf dV < -0.001
        dropV = 0.0 - dV
    EndIf
    If dA > 0.001
        fillA = dA
    ElseIf dA < -0.001
        dropA = 0.0 - dA
    EndIf
    If dO > 0.001
        fillO = dO
    ElseIf dO < -0.001
        dropO = 0.0 - dO
    EndIf
    If abDigestOn && dropO > 0.0
        If fillA > 0.0
            akHost._Log("[SNBaka] _FireFHUChange: " + akActor.GetDisplayName() + " digestion transfer oral -" + dropO + " anal +" + fillA + " -- silent (S365 F2)")
            fillA = 0.0
        Else
            akHost._Log("[SNBaka] _FireFHUChange: " + akActor.GetDisplayName() + " oral digestion -" + dropO + " -- silent (S365 F2)")
        EndIf
        dropO = 0.0
    EndIf
    If abAbsorbWin && (dropV > 0.0 || dropA > 0.0)
        akHost._Log("[SNBaka] _FireFHUChange: " + akActor.GetDisplayName() + " absorption vaginal -" + dropV + " anal -" + dropA + " -- silent (S365 F3)")
        dropV = 0.0
        dropA = 0.0
    EndIf
    If dropV > 0.0 && _ExpelCued(akActor, 1, dropV)    ; S523: cued when it started
        dropV = 0.0
    EndIf
    If dropA > 0.0 && _ExpelCued(akActor, 2, dropA)
        dropA = 0.0
    EndIf
    If dropO > 0.0 && _ExpelCued(akActor, 3, dropO)
        dropO = 0.0
    EndIf
    If fillV > 0.0 || fillA > 0.0 || fillO > 0.0
        ; ---- INSTANT INFLATE: orifice = the largest fill ----
        Int orifice = 1
        If fillA > fillV && fillA >= fillO
            orifice = 2
        ElseIf fillO > fillV && fillO > fillA
            orifice = 3
        EndIf
        String sOrifice = "vaginal"
        If orifice == 2
            sOrifice = "anal"
        ElseIf orifice == 3
            sOrifice = "oral"
        EndIf
        ; S365 leg 3 (spec 7.4 / 7.5): the sensation grid -- what the body feels, never how to feel about it.
        Bool entryOk = _EntryValid(sId)
        Int ctx = 0
        Int tier = 0
        If entryOk
            ctx = StorageUtil.GetIntValue(None, "SNBaka.FHU.EntryContext." + sId, 0)
            tier = StorageUtil.GetIntValue(None, "SNBaka.FHU.EntryTier." + sId, 0)
        EndIf
        String sCtx = "agnostic"
        Float fillThis = fillV
        Float curThis = afCurV
        If orifice == 2
            fillThis = fillA
            curThis = afCurA
        ElseIf orifice == 3
            fillThis = fillO
            curThis = afCurO
        EndIf
        Int size = _FillSize(orifice, fillThis, curThis, afCur - afCurO)
        ; S367: every line is the player's text when edited (FHU panel, Reactions tabs), else the default.
        String nm = akActor.GetDisplayName()
        String desc = _Line(_OrificeKey(orifice) + "." + size, nm)
        If tier >= 1 && tier <= 3
            desc = _Join(desc, _Line("fact.ar" + tier, nm))
        EndIf
        If ctx == 2
            sCtx = "non-consensual"
            desc = _Join(desc, _Line("fact.nocon", nm))
        ElseIf ctx == 1
            sCtx = "consensual"
            desc = _Join(desc, _Line("fact.con", nm))
        EndIf
        Debug.Trace("[SNBaka] FHU sensation: orifice " + orifice + " size " + size + " context " + sCtx + " tier " + tier + " textlen " + StringUtil.GetLength(desc) + " (S365 leg 3, S407 name fix)")
        akHost._Log("[SNBaka] _FireFHUChange: " + akActor.GetDisplayName() + " total " + afLast + " -> " + afCur + " (fill V " + fillV + " A " + fillA + " O " + fillO + ") -> sdb_fhu_inflate orifice " + sOrifice + " context " + sCtx + " arousal tier " + tier)
        _EmitFill("sdb_fhu_inflate", desc, akActor)
        ; REV-153: the MCM-gated follow-up narration (separate event type; plain marker desc).
        If akHost.bFHUInflateNarration
            akHost._Log("[SNBaka] FHU inflate: follow-up prompt ON -- narration event fired (REV-153)")
            _EmitFill("sdb_fhu_inflate_narr", "[sdb_fhu_inflate_narr] Follow-up narration moment for the inflation cue.", akActor)
        Else
            akHost._Log("[SNBaka] FHU inflate: follow-up prompt OFF -- narration skipped (REV-153)")
        EndIf
        Return
    EndIf
    If dropV <= 0.0 && dropA <= 0.0 && dropO <= 0.0
        akHost._Log("[SNBaka] _FireFHUChange: " + akActor.GetDisplayName() + " total " + afLast + " -> " + afCur + " -- quiet change (digestion/absorption), no cue (S365)")
        Return
    EndIf
    ; ---- DEFLATE: orifice = the largest drop (REV-149 per-orifice split) ----
    Int orificeD = 1
    If dropA > dropV && dropA >= dropO
        orificeD = 2
    ElseIf dropO > dropV && dropO > dropA
        orificeD = 3
    EndIf
    akHost._Log("[SNBaka] _FireFHUChange: " + akActor.GetDisplayName() + " total " + afLast + " -> " + afCur + " (drop V " + dropV + " A " + dropA + " O " + dropO + ") -> expel cue, orifice " + orificeD)
    _ExpelCue(akActor, orificeD)
EndFunction

; The expel cue of one orifice (1 vaginal, 2 anal, 3 oral): the REV-149 events and texts, one place (S523).
Function _ExpelCue(Actor akActor, Int orificeD) Global
    ; FHU-EVAC: a request of DeD's left a note (why, by whom) for this organ: read once, 60 s.
    String why = ""
    Actor by = None
    If _FHUNow() - StorageUtil.GetFloatValue(akActor, "SNBaka.FHU.ExpelWhyRT." + orificeD, -9999.0) < 60.0
        why = StorageUtil.GetStringValue(akActor, "SNBaka.FHU.ExpelWhy." + orificeD, "")
        by = StorageUtil.GetFormValue(akActor, "SNBaka.FHU.ExpelBy." + orificeD, None) as Actor
    EndIf
    _ExpelNoteClear(akActor, orificeD)
    If orificeD == 3
        ; S545: the stomach has its own words, whoever set it off, and they tell it while it happens (the cue fires at the start)
        String oral = akActor.GetDisplayName() + " doubles over, retching, and heaves up a stomachful of cum in thick mouthfuls. It is still coming."
        If why == "own"
            oral = akActor.GetDisplayName() + " stops holding it down. " + oral
        ElseIf why == "pressed" && by
            oral = by.GetDisplayName() + " presses on " + akActor.GetDisplayName() + "'s swollen belly. " + oral
        EndIf
        Debug.Trace("[SNBaka][FHU] S545 ORAL-CUE: " + akActor.GetDisplayName() + " (why '" + why + "') -> sdb_fhu_deflate_oral")
        If why == "pressed" && by
            _Emit("sdb_fhu_deflate_oral", oral, akActor, by)
        Else
            _Emit("sdb_fhu_deflate_oral", oral, akActor, None)
        EndIf
        Return
    EndIf
    If why == "own"
        Debug.Trace("[SNBaka][FHU] FHU-EVAC cue: " + akActor.GetDisplayName() + " let it out themselves (orifice " + orificeD + ") -> sdb_fhu_expel_own")
        _Emit("sdb_fhu_expel_own", akActor.GetDisplayName() + " stops holding it in and pushes: the cum inside them runs out, and their belly goes down.", akActor, None)
        Return
    ElseIf why == "pressed" && by
        Debug.Trace("[SNBaka][FHU] FHU-EVAC cue: " + by.GetDisplayName() + " pressed " + akActor.GetDisplayName() + "'s belly (orifice " + orificeD + ") -> sdb_fhu_expel_pressed")
        _Emit("sdb_fhu_expel_pressed", by.GetDisplayName() + " presses on " + akActor.GetDisplayName() + "'s swollen belly until the cum runs out of them.", akActor, by)
        Return
    EndIf
    String evType
    String desc
    If orificeD == 1
        evType = "sdb_fhu_deflate_vaginal"
        desc = akActor.GetDisplayName() + " is suddenly hit by an undeniable need to evacuate -- with legs squeezed together, the pressure pours out of them, leaving their womb lighter."
    Else
        evType = "sdb_fhu_deflate_anal"
        desc = akActor.GetDisplayName() + " can no longer hold it in -- they clench and helplessly let it out of their backside, relief and embarrassment mingling."
    EndIf
    _Emit(evType, desc, akActor, None)
EndFunction

; ---- S523: INSTANT EXPELS ----
; FHU writes the amounts only when an expel ENDS, and our poll comes up to 20 s after that. So the cue now fires when
; the expel STARTS, and the drop the poll finds later is the same expel - silent. Two signals, both events, no new poll:
; (a) FHU's start signal: every expel FHU runs itself (timed, burst, pumps, quests; any creature's, in combat, with
;     its animations off) is a job on one of its alias threads by then; DeDService reads what each job is.
; (b) a leak item created on an actor: the player's own push (the expel key) sends no start signal.
; Digestion runs outside the jobs; absorption has its own signal and jobs, and is never an expel.
Function ArmExpelWatch(DeD_FHUHost akHost) Global
    If !Installed() || SKSE.GetPluginVersion("DeDService") <= 0
        Return
    EndIf
    Int[] ids = New Int[12]
    ids[0] = 0x003318     ; vaginal: plain, beast, rotten, green
    ids[1] = 0x0E1D1C
    ids[2] = 0x0E1D1D
    ids[3] = 0x0E6E1F
    ids[4] = 0x003319     ; anal: plain, beast, rotten, green
    ids[5] = 0x0E6E24
    ids[6] = 0x0E6E25
    ids[7] = 0x0E6E21
    ids[8] = 0x132D49     ; oral: plain, beast, rotten, green
    ids[9] = 0x14C253
    ids[10] = 0x14C255
    ids[11] = 0x14C254
    Int found = 0
    Int i = 0
    While i < 12
        Form f = Game.GetFormFromFile(ids[i], "sr_FillHerUp.esp")
        If f
            DeDService.WatchItemGiven(f, "DeD_FHULeak", (i / 4 + 1) as Float)
            found += 1
        EndIf
        i += 1
    EndWhile
    Debug.Trace("[SNBaka][FHU] expel watch armed: " + found + " of 12 leak items -- S523")
EndFunction

; The jobs on FHU's threads now, each one sent back as asEvent (sender = the actor, numArg = the bits).
Function _ReadJobs(String asEvent) Global
    If SKSE.GetPluginVersion("DeDService") > 0
        DeDService.AliasJobs(Game.GetFormFromFile(0x000D63, "sr_FillHerUp.esp") as Quest, "sr_inflateThread", "inf,isVaginal,isAnal,isOral", asEvent)
    EndIf
EndFunction

Function HandleFHUAbsorbJob(Actor akActor) Global
    If akActor
        StorageUtil.SetFloatValue(None, "SNBaka.FHU.AbsJobRT." + akActor.GetFormID(), _FHUNow())
    EndIf
EndFunction

; aiBits: 1 = a fill, 2 vaginal, 4 anal, 8 oral (FHU's own order when more than one is set: vaginal, anal, oral).
Function HandleFHUJob(DeD_FHUHost akHost, Actor akActor, Int aiBits) Global
    If !akActor || Math.LogicalAnd(aiBits, 1) != 0
        Return    ; a fill: the poll 2 s from now cues it, with its amount
    EndIf
    Float sinceAbs = _FHUNow() - StorageUtil.GetFloatValue(None, "SNBaka.FHU.AbsJobRT." + akActor.GetFormID(), -9999.0)
    If sinceAbs >= 0.0 && sinceAbs < 20.0
        Return    ; an absorb job still on its thread
    EndIf
    Int orifice = 2
    If Math.LogicalAnd(aiBits, 2) != 0
        orifice = 1
    ElseIf Math.LogicalAnd(aiBits, 4) == 0 && Math.LogicalAnd(aiBits, 8) != 0
        orifice = 3
    EndIf
    ExpelNow(akHost, akActor, orifice, "FHU job")
EndFunction

Function ExpelNow(DeD_FHUHost akHost, Actor akActor, Int aiOrifice, String asFrom) Global
    If !akActor || aiOrifice < 1 || aiOrifice > 3 || !akHost.bEnabled || !akHost.bFHUInflationEnabled || !Installed()
        Return
    EndIf
    String sKey = "sr.inflater.cum.vaginal"
    If aiOrifice == 2
        sKey = "sr.inflater.cum.anal"
    ElseIf aiOrifice == 3
        sKey = "sr.inflater.cum.oral"
    EndIf
    If StorageUtil.GetFloatValue(akActor, sKey, 0.0) <= 0.0
        Debug.Trace("[SNBaka][FHU] expel signal (" + asFrom + "): " + akActor.GetDisplayName() + " orifice " + aiOrifice + " holds nothing - no cue -- S523")
        Return
    EndIf
    String sId = aiOrifice + "." + akActor.GetFormID()
    Float now = _FHUNow()
    Float since = now - StorageUtil.GetFloatValue(None, "SNBaka.FHU.ExpelRT." + sId, -9999.0)
    StorageUtil.SetFloatValue(None, "SNBaka.FHU.ExpelPend." + sId, now)    ; the poll's drop of this orifice is this expel
    If since >= 0.0 && since < 30.0
        Return    ; the same expel's second signal, or the key pushed again at once
    EndIf
    StorageUtil.SetFloatValue(None, "SNBaka.FHU.ExpelRT." + sId, now)
    StorageUtil.SetFloatValue(None, "SNBaka.FHU.ExpelAnyRT", now)
    BellyPush(akActor)    ; S545: "it is coming out now" is known before anyone speaks of it
    akHost.RegisterForSingleUpdate(3.0)    ; S545: FHU writes the new amount only when the expel ends (see NextPoll)
    Debug.Trace("[SNBaka][FHU] expel starts (" + asFrom + "): " + akActor.GetDisplayName() + " orifice " + aiOrifice + " -> the cue now, not at the next poll -- S523")
    _ExpelCue(akActor, aiOrifice)
EndFunction

; The poll found a drop of this orifice: True = its expel was cued when it started (read once, 120 s).
Bool Function _ExpelCued(Actor akActor, Int aiOrifice, Float afDrop) Global
    String k = "SNBaka.FHU.ExpelPend." + aiOrifice + "." + akActor.GetFormID()
    Float since = _FHUNow() - StorageUtil.GetFloatValue(None, k, -9999.0)
    StorageUtil.UnsetFloatValue(None, k)
    If since < 0.0 || since > 120.0
        Return False
    EndIf
    Debug.Trace("[SNBaka][FHU] expel done: " + akActor.GetDisplayName() + " orifice " + aiOrifice + " -" + afDrop + ", cued " + since + " s ago - silent -- S523")
    Return True
EndFunction

; ---- REV-149 (d): CREATURE-CUM AMBIENT CUE ----
; Poll-tick ambient, one shot per inflation episode (flag set on the first
; evaluation of a non-zero episode, cleared when amount returns to zero). SKIP
; human/unsupported (silent to the cue stream, sentinel'd). {{creature}}
; resolves to the race EDITOR ID via the injector formlists +
; MiscUtil.GetRaceEditorID (pre-check 3.2 verdict: a real race name, not just a
; race class; the editor ID ships as-is -- a pretty-name pass is sec.7 polish,
; gap named). The canned line keys on the FHU per-race cum-effect FormLists'
; creature classes (Dragon/Spider/Troll/Draugr/Chaurus/Bear --
; sr_inflateConfig L1769-1789) with a generic fallback for the remaining
; creature races (the ~38 CREATURERACE_CUM_AMOUNT classes without effect lists
; -- gaps named in the register); the container word keys on the dominant
; cum.* type (womb/bowels/stomach per the user-quoted template). Template
; fixed fields are USER-QUOTED (REV-136 ruling (d)): register-cited, no
; approval loop on them; the canned lines are sec.7 DRAFTs (rev-149).
Function _CheckCreatureAmbient(DeD_FHUHost akHost, Actor akActor, Float afCur, Float afCurV, Float afCurA, Float afCurO) Global
    String kFlag = "SNBaka.FHUCreatureFired." + akActor.GetFormID()
    If afCur <= 0.001
        If StorageUtil.GetIntValue(None, kFlag, 0) != 0
            StorageUtil.UnsetIntValue(None, kFlag)
            akHost._Log("[SNBaka] FHU creature ambient: episode ended for " + akActor.GetDisplayName() + " -- flag cleared")
        EndIf
        Return
    EndIf
    If StorageUtil.GetIntValue(None, kFlag, 0) != 0
        Return
    EndIf
    StorageUtil.SetIntValue(None, kFlag, 1)
    Actor inj = _Injector(akActor)    ; S365 leg 3: + the OStim lists and DeD's oral list
    If !inj
        akHost._Log("[SNBaka] FHU creature ambient: no injector recorded for " + akActor.GetDisplayName() + " -- skip (unsupported)")
        Return
    EndIf
    Race r = inj.GetLeveledActorBase().GetRace()
    If !r
        akHost._Log("[SNBaka] FHU creature ambient: injector " + inj.GetDisplayName() + " has no race -- skip (unsupported)")
        Return
    EndIf
    If StorageUtil.FormListCount(r, "sr.inflater.race.cum.effects") > 0
        akHost._Log("[SNBaka] FHU creature ambient: injector " + inj.GetDisplayName() + " is humanoid -- skip (human)")
        Return
    EndIf
    String sRace = MiscUtil.GetRaceEditorID(r)
    If sRace == ""
        akHost._Log("[SNBaka] FHU creature ambient: injector race editor ID unresolved -- skip (unsupported)")
        Return
    EndIf
    String sContainer = "belly"
    If afCurV >= afCurA && afCurV >= afCurO && afCurV > 0.0
        sContainer = "womb"
    ElseIf afCurA >= afCurO && afCurA > 0.0
        sContainer = "bowels"
    ElseIf afCurO > 0.0
        sContainer = "stomach"
    EndIf
    String desc = akActor.GetDisplayName() + " feels the " + sRace + " cum sloshing around in their " + sContainer + ". They feel " + _CreatureClassLine(sRace) + "."
    akHost._Log("[SNBaka] FHU creature ambient: firing sdb_fhu_creature_cum for " + akActor.GetDisplayName() + " (injector race " + sRace + ", container " + sContainer + ")")
    _Emit("sdb_fhu_creature_cum", desc, akActor, None)
EndFunction

; REV-149: canned-description map (sec.7 DRAFT, rev-149, approval pending);
; class patterns mirror FHU's own GetRaceIndex approach (sr_inflateQuest L935+
; substring matching) against the creature classes that carry
; CREATURERACE_CUM_EFFECTS entries (the FormList enumeration source,
; sr_inflateConfig L1769-1789). Generic fallback covers the remaining creature
; races (wolves/horses/etc. -- CREATURERACE_CUM_AMOUNT classes without effect
; lists); those gaps are named in the register.
String Function _CreatureClassLine(String asRace) Global
    If StringUtil.Find(asRace, "Dragon") >= 0 || StringUtil.Find(asRace, "Alduin") >= 0
        Return "a searing, immense heat spread deep inside them"
    ElseIf StringUtil.Find(asRace, "Spider") >= 0
        Return "a thick, clinging weight shift inside them with every step"
    ElseIf StringUtil.Find(asRace, "Troll") >= 0
        Return "a heavy, musky fullness that will not settle"
    ElseIf StringUtil.Find(asRace, "Draugr") >= 0 || StringUtil.Find(asRace, "AshSpawn") >= 0
        Return "a cold, grave-dank heaviness deep in their core"
    ElseIf StringUtil.Find(asRace, "Chaurus") >= 0
        Return "a slick, tingling residue that numbs as it sits"
    ElseIf StringUtil.Find(asRace, "Bear") >= 0
        Return "a dense, animal warmth packed tight inside them"
    EndIf
    Return "a strange, foreign warmth shifting inside them"
EndFunction

; ---- REV-154: FHU AMBIENT BYSTANDER REACTION CUE (the planner's 30%/60% expose
; bands; the cum-ambient pattern applied to FHU). Poll-tick ambient: the 10s RT
; level poll (motherboard _RT_POLL_INTERVAL 10.0) walks every inflated actor
; already -- the per-actor next-fire RT stamp rides it (the ObservationPass
; per-actor-cooldown pattern, REV-74 rider; NOT a DeDService timer rule: FHU
; has no DeDService state family and no compiled sr_* reference is possible --
; fork Scripts\Source carries zero sr_*.psc stubs). Cadence 60s RT per actor,
; anchored at FIRST band crossing (first ambient fires AT band entry as of the
; REV-164 first-fire acceleration; the instant cue owns the fresh-inflation
; moment; no catch-up per REV-127).
; Band floors = PERCENT of FHU maxInflation via the MCM sliders (C5 ruling:
; planner values 30/60 are the defaults, the MCM is the user valve). Band +
; source wordings are sec.7 DRAFTs (rev-154, register entry 34). All
; RegisterEvent descs ASCII (REV-146a rider).
Float Function _FHUMaxInflation() Global
    ; S365 leg 1 (F9): the user's own FHU max inflation (sr_inflateConfig.maxInflation, stub-declared); 6.0 =
    ; FHU's default (maxInflationDefault) when the quest / config is unreadable.
    If Installed()
        Float m = SNBaka_FHUBridge.MaxInflation()
        If m > 0.0
            Return m
        EndIf
    EndIf
    Return 6.0
EndFunction

Function _CheckAmbientExpose(DeD_FHUHost akHost, Actor akActor, Float afCur) Global
    Float fNotice = _AmbNoticeFloor()
    Float fHeavy = _AmbHeavyFloor()
    If fHeavy < fNotice
        fHeavy = fNotice    ; clamp: the heavy band can never sit below noticeable
    EndIf
    _CheckAmbientExposeP(akHost, akActor, afCur, akActor.GetFormID(), fNotice, fHeavy, _FHUClock(), Game.GetPlayer())
EndFunction

; S499: the poll's form (the floors, the clock, the FormID and the player resolved once per pass).
Function _CheckAmbientExposeP(DeD_FHUHost akHost, Actor akActor, Float afCur, String sId, Float fNotice, Float fHeavy, Float now, Actor akPlayer) Global
    String kNext  = "SNBaka.FHU.AmbNext." + sId
    String kStart = "SNBaka.FHU.AmbStart." + sId
    String kDone  = "SNBaka.FHU.AmbDone." + sId
    If afCur < fNotice
        ; Lifecycle end: state cleared below the band (deflate / module clear
        ; paths) -- drop every episode key so the next episode re-anchors fresh.
        If StorageUtil.GetFloatValue(None, kNext, 0.0) != 0.0 || StorageUtil.GetIntValue(None, kDone, 0) != 0
            StorageUtil.UnsetFloatValue(None, kNext)
            StorageUtil.UnsetFloatValue(None, kStart)
            StorageUtil.UnsetIntValue(None, kDone)
            akHost._Log("[SNBaka] FHU ambient expose: " + akActor.GetDisplayName() + " dropped below the noticeable band -- episode keys cleared (REV-154)")
        EndIf
        Return
    EndIf
    If StorageUtil.GetIntValue(None, kDone, 0) != 0
        Return    ; failsafe-exhausted episode: silent until the state clears
    EndIf
    Float nextAt = StorageUtil.GetFloatValue(None, kNext, 0.0)
    If nextAt == 0.0
        ; Band entry: anchor the episode. REV-164 (Issue #4, user ruling --
        ; first-fire acceleration): the FIRST ambient fires AT BAND ENTRY, not
        ; one cadence later -- the +60s dead-air dies; the instant inflate cue
        ; still owns the fresh-moment narrative, and the cadence paces every
        ; LATER fire. A re-crossing never catches up on missed ticks (REV-127
        ; rule, unchanged).
        StorageUtil.SetFloatValue(None, kStart, now)
        StorageUtil.SetFloatValue(None, kNext, now)
        akHost._Log("[SNBaka] FHU ambient expose: band entered for " + akActor.GetDisplayName() + " (amount " + afCur + " >= noticeable " + fNotice + ") -- first ambient fires NOW (REV-164 acceleration; cadence key REV-161 paces later fires)")
        ; Fall through: nextAt == now, so the cadence check below admits the
        ; immediate first fire.
    EndIf
    If now < nextAt
        Return
    EndIf
    ; Failsafe-class lifetime guard (the REV-122 600s class, scaled to a
    ; state that can persist): 7200s RT of continuous firing exhausts the
    ; episode -- a stuck state cannot fire forever.
    If now - StorageUtil.GetFloatValue(None, kStart, now) > 7200.0
        StorageUtil.SetIntValue(None, kDone, 1)
        StorageUtil.UnsetFloatValue(None, kNext)
        akHost._Log("[SNBaka] FHU ambient expose: lifetime guard tripped for " + akActor.GetDisplayName() + " (episode past 7200s RT) -- ambient exhausted until the state clears (REV-154)")
        Return
    EndIf
    ; S499 (B5): nobody notices a belly in another cell -- an actor away from the player waits (the cue fires when
    ; they are back near; no catch-up of missed ticks).
    If akActor != akPlayer && !(akActor.Is3DLoaded() && akActor.GetDistance(akPlayer) <= 4096.0)
        If StorageUtil.GetIntValue(None, "SNBaka.FHU.AmbFar." + sId, 0) == 0
            StorageUtil.SetIntValue(None, "SNBaka.FHU.AmbFar." + sId, 1)
            Debug.Trace("[SNBaka] FHU ambient expose: " + akActor.GetDisplayName() + " is not near the player - ambient held until they are (S499)")
        EndIf
        Return
    EndIf
    StorageUtil.UnsetIntValue(None, "SNBaka.FHU.AmbFar." + sId)
    _AmbientFire(akHost, akActor, afCur, fHeavy, now, kNext)
EndFunction

; REV-154: the per-fire composition + emission (band x source), split out of
; _CheckAmbientExpose for readability. Subjectless entry-19 shape; the actor
; args bind to the inflated actor so the reaction lands in nearby NPCs'
; conversation (P2 trigger-bus semantics per the REV-134a restore --
; RegisterEvent is the load-bearing emission, NO cue yaml, same as
; sdb_cum_ambient).
Function _AmbientFire(DeD_FHUHost akHost, Actor akActor, Float afCur, Float afHeavyFloor, Float afNow, String asNextKey) Global
    ; Source resolution (the REV-149 creature-ambient resolver, reused):
    ; 0 indeterminate / 1 human / 2 creature. Indeterminate SKIPS cleanly.
    ; REV-161 4.4: MCM cadence key (read live per fire). S499b: default 300 s (was 60 s; the user: "a bit oppressive").
    Float fCad = StorageUtil.GetFloatValue(None, "SNBaka.FHUAmbientCadence", 300.0)
    Int iSource = 0
    Actor inj = _Injector(akActor)    ; S365 leg 3: + the OStim lists and DeD's oral list
    If !inj
        akHost._Log("[SNBaka] FHU ambient expose: no injector recorded for " + akActor.GetDisplayName() + " -- skip (source indeterminate, REV-154)")
    Else
        Race r = inj.GetLeveledActorBase().GetRace()
        If !r
            akHost._Log("[SNBaka] FHU ambient expose: injector " + inj.GetDisplayName() + " has no race -- skip (source indeterminate, REV-154)")
        ElseIf StorageUtil.FormListCount(r, "sr.inflater.race.cum.effects") > 0
            iSource = 1    ; humanoid injector (the REV-149 humanoid test)
        Else
            iSource = 2    ; creature injector reads the creature class
        EndIf
    EndIf
    If iSource == 0
        StorageUtil.SetFloatValue(None, asNextKey, afNow + fCad)
        Return
    EndIf
    ; Cue composition: band x source (sec.7 DRAFTs, register entry 34).
    ; REV-157 SLIM (ruling (b), register entry 36): the ambient cue drops to
    ; NUDGE-CLASS wording -- the standing facts (band, freshness, the
    ; self/other split) now live in the get_ded_inflation bio fragment
    ; (0176_ded_fhu.prompt) and the moment-of-impact specifics stay in the
    ; APPLICATION events (sdb_fhu_inflate/_narr, per ruling (a), untouched).
    ; Band x source branches kept (the reader still needs the register of
    ; what kind of exposure this is), the directive phrasing removed.
    Bool bHeavy = afCur >= afHeavyFloor
    String sBand = "noticeable"
    String sSrc = "human"
    If bHeavy
        sBand = "heavy"
    EndIf
    String desc
    If iSource == 2
        sSrc = "creature"
        If bHeavy
            desc = "Passersby cannot help stealing glances at " + akActor.GetDisplayName() + "'s hugely swollen belly; murmurs follow them."
        Else
            desc = "A few passersby glance at " + akActor.GetDisplayName() + "'s swollen belly and trade quiet murmurs."
        EndIf
    Else
        If bHeavy
            desc = "Heads turn as " + akActor.GetDisplayName() + " passes; the hugely swollen belly draws every eye."
        Else
            desc = "A few passersby steal glances at " + akActor.GetDisplayName() + "'s noticeably swollen belly."
        EndIf
    EndIf
    akHost._Log("[SNBaka] FHU ambient expose: firing sdb_fhu_ambient for " + akActor.GetDisplayName() + " (amount " + afCur + ", band " + sBand + ", source " + sSrc + ")")
    _Emit("sdb_fhu_ambient", desc, akActor, None)
    StorageUtil.SetFloatValue(None, asNextKey, afNow + fCad)
    ; REV-154 (the 153/134f Follow-up Prompt pattern): the direct narration is
    ; a SEPARATE, MCM-gated surface -- sdb_fhu_ambient_narr.yaml matches the
    ; sdb_fhu_ambient_narr event type ONLY (guidance = sec.7 DRAFT, register
    ; entry 34). The gated event's own desc is a plain marker (the rendered
    ; text lives in the yaml); no template variables per the D8/sec.137 rule.
    If akHost.bFHUAmbientNarration
        akHost._Log("[SNBaka] FHU ambient expose: ambient narration ON -- narration event fired (REV-154)")
        _Emit("sdb_fhu_ambient_narr", "[sdb_fhu_ambient_narr] Follow-up narration moment for the ambient bystander cue.", akActor, None)
    Else
        akHost._Log("[SNBaka] FHU ambient expose: ambient narration OFF -- narration skipped (REV-154)")
    EndIf
EndFunction

; ---- FHU INFLATION AWARENESS (Task 3b: fallback poll design) ----
; [REV-149] The v1 comment block + the REV-96-moved HandleFHUStartSignal /
; PollLevels / _FireChange bodies that lived HERE are RETIRED -- the REV-149
; rewrites (chunks 1-4, above) supersede them. History: sr_InfEventManager's
; broadcast system exists to register REFERENCE-ALIAS event scripts (esp records
; in sr_FillHerUp.esp -- out of Papyrus-only scope; flagged, not improvised);
; FHU's ModEvents carry no per-actor payload (sr.inflater.start/.absorb are
; parameterless; fhu.playerInflated / fhu.playerCumUpdate are player-only); the
; per-actor surface is StorageUtil (sr.inflater.amount + REV-149's per-orifice
; cum.vaginal/.anal/.oral reads). Deflation detection stays poll-delta based
; (the SpermOut ability path exposes no event); sr.inflater.start is used ONLY
; as an immediate-poll nudge (now via HandleFHUStartSignal, above).

; (the SpermOut ability path exposes no event); sr.inflater.start is used ONLY
; as an immediate-poll nudge (now via HandleFHUStartSignal, above).

; ---- REV-155: OSTIM CLIMAX DRIVER (self-owned inflation fills) ----
; The planner's final FHU v2 lane: OStim scenes had NO inflation driver in the
; enabled profile (the SL FHU Baka OStim 0.18 bridge is DISABLED in the active
; Ultra profile; the enabled FHU 2.11 Beta registers SexLab hooks only,
; sr_inflateQuest L383-385), so OStim-driven sex never filled FHU. This driver
; REPLICATES the 0.18 bridge's OStim orgasm logic (patch sr_inflateQuest.psc
; L557-678, reference copy: [NoDelete] SL FHU Baka Ostim 0.18 -- the patch is
; DEMOTED TO REFERENCE-ONLY; this module replaces it wholesale) with the two
; user-ruled deviations:
;   (a) GENDER RESOLUTION: OActorUtil.HasSchlong + SexLab GetGender (PPLUS
;       2.18.1 SexLabFramework.psc L1092) -- NEVER AppearsFemale (absent from
;       the installed PPLUS; the patch's own gender call would not compile
;       against this runtime).
;   (b) DOUBLE-FIRE GUARD: if the 0.18 patch esp is ever re-enabled, its
;       sr_inflateQuest fills ocummale (an OCumMaleScript property that exists
;       ONLY in the patch quest script; the 2.11 quest has no such property and
;       its esp leaves it None) -- ocummale != None means the patch owns the
;       OStim lane and this driver STANDS DOWN (noted once per session, no
;       per-event spam).
; Payload (OStim "ostim_actor_orgasm" broadcast): eventName, SceneID:String,
; ThreadID:Float, OrgasmedActor:Form (the orgasming actor = the cum SOURCE).
; Resolution chain: OThread.GetActors(ThreadID) -> MaleCount/CreatureCount via
; HasSchlong / !HasKeyword(ActorTypeNPC) -> orifice indices via
; OMetadata.FindActionForActor("vaginalsex"/"analsex") +
; FindActionForTarget("blowjob"/"deepthroat") -> receiver via
; GetActionTarget/GetActionActor -> pool mask via the quest's
; VAGINAL/ANAL/ORAL consts -> QueueActor(...) + InflateQueued() on the quest
; (2.11 Beta signatures, L2041/L2081), then the immediate PollLevels nudge
; (the sr.inflater.start convention).
; State: NONE beyond StorageUtil counters (None-keyed session fills +
; per-actor receipt):
;   SNBaka.FHU.OStimFills                session fill count (driver liveness)
;   SNBaka.FHU.OStimActorFills.<formid>  per-actor fill count (cum receiver)
;   SNBaka.FHU.OStimGuardNoted           double-fire guard session sentinel
; Armed presence-gated on the motherboard (OStim.esp installed; absent esp =
; event never sent = listener idle, the 0171 convention).
Function HandleOStimOrgasm(DeD_FHUHost akHost, String asEventName, String asSceneID, Float afThreadID, Form akSender) Global
    ; S365 leg 3 REWRITE (audit F4-F7, spec 7.2 / 7.3 / 7.5). Amount + time = FHU's own SexLab separate-orgasm path.
    If !(akHost.bEnabled && akHost.bFHUInflationEnabled && Installed())
        Return
    EndIf
    If StorageUtil.GetIntValue(None, "SNBaka.FHU.OStimDrive", 1) != 1
        Debug.Trace("[SNBaka] OStim climax: DeD's OStim drive is OFF (panel setting) -- skip (S365 leg 3)")
        Return
    EndIf
    If !SNBaka_FHUBridge.Ready()
        Return
    EndIf
    Actor cummer = akSender as Actor
    If !cummer
        Return
    EndIf
    Int tid = afThreadID as Int
    Actor[] actors = OThread.GetActors(tid)
    If !actors || actors.Length == 0
        Debug.Trace("[SNBaka] OStim climax: empty actor list for thread " + tid + " -- skip")
        Return
    EndIf
    Int iCummerIndex = actors.Find(cummer)
    If iCummerIndex < 0
        Return
    EndIf
    ; Pull-out guard (spec 7.2 layer 1): OStim's "the one who is cumming" external actions mean the load lands outside.
    String ext = _ExternalClimax(asSceneID, iCummerIndex)
    If ext != ""
        Debug.Trace("[SNBaka] OStim climax: " + cummer.GetDisplayName() + " finished outside (" + ext + " in " + asSceneID + ") -- no fill (S365 leg 3 pull-out guard)")
        Return
    EndIf
    Bool bCreature = SNBaka_FHUBridge.IsCreature(cummer)
    Bool bSchlong = bCreature || _HasPenis(cummer, True)    ; FHU-RECV: the penis test (TNG first; OStim's reading last)
    If !bSchlong && !SNBaka_FHUBridge.FFCumAllowed()
        Debug.Trace("[SNBaka] OStim climax: " + cummer.GetDisplayName() + " has no schlong and FHU's female-female cum is off -- no fill (S365 leg 3)")
        Return
    EndIf
    ; S468: the climax scene first, then the thread's last sex scene (a climax idle carries no sex action).
    Int res = _ResolveOStimFill(asSceneID, iCummerIndex, actors.Length)
    If res < 0
        String sLast = StorageUtil.GetStringValue(None, "DeD.OStim.SexScene." + tid, "")
        If sLast != "" && sLast != asSceneID
            res = _ResolveOStimFill(sLast, iCummerIndex, actors.Length)
            If res >= 0
                Debug.Trace("[SNBaka] OStim climax: no sex action in " + asSceneID + " - the last sex scene " + sLast + " decides the fill -- S468")
            EndIf
        EndIf
    EndIf
    If res < 0
        Debug.Trace("[SNBaka] OStim climax: " + cummer.GetDisplayName() + " -- no penetration / oral action in " + asSceneID + ", no fill")
        Return
    EndIf
    ; FHU-RECV: one receiver per organ (a futa in one partner while another sucks her fills each in their own organ).
    ; The organs of one receiver go in one call: FHU runs one job per person.
    Int[] idx = new Int[3]
    idx[0] = (res % 32) - 1
    idx[1] = ((res / 32) % 32) - 1
    idx[2] = (res / 1024) - 1
    Bool aggr = OMetadata.HasSceneTag(asSceneID, "aggressive")
    Int k = 0
    While k < 3
        Int ri = idx[k]
        If ri >= 0 && ri < actors.Length && actors[ri] && actors[ri] != cummer
            Int iPool = 0
            Int j = 0
            While j < 3
                If idx[j] == ri
                    iPool += Math.LeftShift(1, j)
                    If j > k
                        idx[j] = -1
                    EndIf
                EndIf
                j += 1
            EndWhile
            Debug.Trace("[SNBaka] FHU-RECV climax: " + cummer.GetDisplayName() + " thread " + tid + ", " + asSceneID + ": " + actors[ri].GetDisplayName() + " receives " + _OrganName(iPool) + " (by OStim action)")
            _DriveFill(akHost, cummer, actors[ri], iPool, "OStim", aggr)
        EndIf
        k += 1
    EndWhile
EndFunction

; ---- FHU-RECV: the fill both lanes share (OStim and the SexLab P+ receivers lane) ----
; FHU's receiver switch (a plain man follows "Male Inflation", everyone else "Female Inflation"), the amount (FHU's own;
; FHU's human formula for a giver it counts as 0), the consent mark, the player's cum effects, then FHU's job once FHU is
; free with them (a second fill within FHU's running job would be dropped without a word). The slot, -1 = no fill.
Int Function _DriveFill(DeD_FHUHost akHost, Actor akGiver, Actor akRecv, Int aiPool, String asLane, Bool abAggressive) Global
    String head = "[SNBaka] FHU-RECV climax: " + akGiver.GetDisplayName() + ": " + akRecv.GetDisplayName()
    If SNBaka_FHUBridge.IsCreature(akRecv)
        Debug.Trace(head + " is a creature - no fill (" + asLane + ")")
        Return -1
    EndIf
    Bool man = _PlainMan(akRecv)
    If !SNBaka_FHUBridge.ReceiverEnabled(!man)
        Debug.Trace(head + " fails FHU's receiver switch (plain man " + (man as Int) + ") - no fill (" + asLane + ")")
        Return -1
    EndIf
    Float amt = SNBaka_FHUBridge.CumAmount(akRecv, akGiver)
    If amt <= 0.0 && !SNBaka_FHUBridge.IsCreature(akGiver) && _HasPenis(akGiver, False)
        ; a futa SexLab counts as female: FHU's formula skips her unless FF cum is on -- FHU's own human formula
        amt = SNBaka_FHUBridge.HumanAmount(akGiver)
        Debug.Trace("[SNBaka] FHU-RECV climax: futa source " + akGiver.GetDisplayName() + " - FHU human formula amount " + amt + " (" + asLane + ")")
    EndIf
    If amt <= 0.0
        Debug.Trace(head + " - amount 0, no fill (" + asLane + ")")
        Return -1
    EndIf
    If abAggressive
        StorageUtil.SetIntValue(None, "SNBaka.FHU.EntryContext." + akRecv.GetFormID(), 2)
        StorageUtil.SetFloatValue(None, "SNBaka.FHU.EntryEndRT." + akRecv.GetFormID(), 0.0)
    EndIf
    If !_WaitFHUFree(akRecv, 30.0)
        Debug.Trace(head + " - fill given up: FHU still busy with them after 30 s (" + asLane + ")")
        Return -1
    EndIf
    ; F5: the player's FHU cum effects (FHU's SexLab path: modMod(30) + the fhu.playerInflated callback)
    String cb = ""
    If akRecv == Game.GetPlayer() && SNBaka_FHUBridge.BeginPlayerEffects()
        StorageUtil.SetFormValue(None, "SNBaka.FHU.PendCummer", akGiver)
        StorageUtil.SetIntValue(None, "SNBaka.FHU.PendPool", aiPool)
        cb = "DeD_FHUPlayerInflated"
    EndIf
    Int iThread = SNBaka_FHUBridge.QueueFill(akRecv, aiPool, amt, cb)
    Debug.Trace(head + " - FHU fill " + _OrganName(aiPool) + " amount " + amt + ", slot " + iThread + " (" + asLane + ")")
    If iThread >= 0
        _RecordInjector(akRecv, akGiver, aiPool)    ; F4
    EndIf
    SNBaka_FHUBridge.RunQueue()
    akHost.RegisterForSingleUpdate(2.0)    ; S499: FHU writes the amount when Inflate() ends - one coalesced poll
    Return iThread
EndFunction

String Function _OrganName(Int aiPool) Global
    String s = ""
    If Math.LogicalAnd(aiPool, 1) != 0
        s = "vaginal"
    EndIf
    If Math.LogicalAnd(aiPool, 2) != 0
        If s != ""
            s += "+"
        EndIf
        s += "anal"
    EndIf
    If Math.LogicalAnd(aiPool, 4) != 0
        If s != ""
            s += "+"
        EndIf
        s += "oral"
    EndIf
    Return s
EndFunction

; FHU-RECV 4.4: a plain man - a male body that SexLab holds neither as female nor as futa. Only he follows FHU's
; "Male Inflation", and only his "vaginal" becomes anal (FHU's own rule). A female body is never changed.
Bool Function _PlainMan(Actor a) Global
    If !a || a.GetLeveledActorBase().GetSex() != 0
        Return False
    EndIf
    Int g = SkyrimNet_BakaSL.Gender(a)
    Return g != 1 && g != 2
EndFunction

; FHU-RECV 4.3: who has a penis - one test, in this order. Decides only whether a climax can fill; never who receives.
; 1 a creature or a male body; 2 SkyrimNet-SexLab's gender pick (male / intersex yes, female no); 3 a TNG add-on: yes
; only with TNG's own keyword TNG_SkinWithPenis (the rest is pubic hair); 4 no add-on: SexLab P+ says male / futa, or
; OStim says so; 5 no. A strap-on never counts.
Bool Function _HasPenis(Actor a, Bool abLog) Global
    If !a
        Return False
    EndIf
    Bool yes = False
    String by = "none"
    Int pick = StorageUtil.GetIntValue(a, "SkyrimNet_SexLab_ChosenSex", -1)
    If SNBaka_FHUBridge.IsCreature(a)
        yes = True
        by = "creature"
    ElseIf a.GetLeveledActorBase().GetSex() == 0
        yes = True
        by = "male body"
    ElseIf pick == 0 || pick == 2
        yes = True
        by = "gender pick"
    ElseIf pick == 1
        by = "gender pick"
    Else
        Armor add = None
        If Game.IsPluginInstalled("TheNewGentleman.esp")
            add = SNBaka_TNGBridge.Addon(a)
        EndIf
        If add
            Keyword kw = Game.GetFormFromFile(0x000FF7, "TheNewGentleman.esp") as Keyword
            yes = kw && add.HasKeyword(kw)
            by = "TNG add-on " + add.GetName()
        Else
            Int sx = -1
            If SkyrimNet_BakaSL.Installed() && SkyrimNet_BakaSL._PplusDetected() == 1
                sx = SNBaka_SLPlusBridge.Sex(a)
            EndIf
            If sx == 0 || sx == 2
                yes = True
                by = "SexLab"
            ElseIf Game.IsPluginInstalled("OStim.esp") && _HasSchlong(a)
                yes = True
                by = "OStim"
            EndIf
        EndIf
    EndIf
    If abLog
        Debug.Trace("[SNBaka] FHU-RECV body: " + a.GetDisplayName() + " penis " + (yes as Int) + " by " + by + ", SexLab rank " + SkyrimNet_BakaSL.Gender(a))
    EndIf
    Return yes
EndFunction

; ---- FHU-RECV: the SexLab P+ receivers lane ----
; With "Fill Only Receivers" on and SexLab P+ present, DeD holds FHU's own SexLab climax events (FHU fills everyone in
; the scene but the one who climaxes) and fills only those who take the load: P+'s contact data first, then the
; stage's position tags, then the slots. Held again at each SexLab scene start (FHU registers at every load).
Function ReceiversApply(DeD_FHUHost akHost, String asWhy) Global
    Bool want = akHost && akHost.bEnabled && akHost.bFHUInflationEnabled && Installed() && SNBaka_FHUBridge.Ready() \
        && StorageUtil.GetIntValue(None, "SNBaka.FHU.OnlyReceivers", 1) == 1 \
        && SkyrimNet_BakaSL.Installed() && SkyrimNet_BakaSL._PplusDetected() == 1
    If want
        If SNBaka_FHUBridge.HoldSLClimax(True)
            StorageUtil.SetIntValue(None, "DeD.FHU.RecvHeld", 1)
            Debug.Trace("[SNBaka] FHU-RECV lane: FHU's SexLab climax events held by DeD (P+ " + SkyrimNet_BakaSL.SexLabVersion() + ") - " + asWhy)
        EndIf
    ElseIf StorageUtil.GetIntValue(None, "DeD.FHU.RecvHeld", 0) == 1
        StorageUtil.UnsetIntValue(None, "DeD.FHU.RecvHeld")
        SNBaka_FHUBridge.HoldSLClimax(False)
        Debug.Trace("[SNBaka] FHU-RECV lane: FHU's SexLab climax events released (" + asWhy + "; FHU enabled " + (SNBaka_FHUBridge.FHUEnabled() as Int) + ")")
    EndIf
EndFunction

; A stage tag that says the load lands outside: nobody is filled.
String Function _SLOutside(String asScene, String asStage) Global
    String[] tags = new String[6]
    tags[0] = "Facial"
    tags[1] = "Bukkake"
    tags[2] = "CumOnBody"
    tags[3] = "CumOutside"
    tags[4] = "PullOut"
    tags[5] = "Outside"
    Int i = 0
    While i < tags.Length
        If SNBaka_SLPlusBridge.StageTag(asScene, asStage, tags[i])
            Return tags[i]
        EndIf
        i += 1
    EndWhile
    Return ""
EndFunction

; P+'s per-person climax (sslActorAlias L919 "SexlabOrgasmSeparate", sent in all its climax modes). Only while held.
Function HandleSLClimax(DeD_FHUHost akHost, Form akSender, Int aiTid) Global
    Actor giver = akSender as Actor
    If !giver || !(akHost.bEnabled && akHost.bFHUInflationEnabled && Installed()) || !SNBaka_FHUBridge.Ready()
        Return
    EndIf
    If StorageUtil.GetIntValue(None, "DeD.FHU.RecvHeld", 0) != 1
        Return    ; not held: FHU decides, as before
    EndIf
    Actor[] acts = SkyrimNet_BakaSL.SLThreadPositions(aiTid)
    If !acts
        Return
    EndIf
    Int gi = acts.Find(giver)
    If gi < 0
        Return
    EndIf
    String sc = SNBaka_SLPlusBridge.Scene(aiTid)
    String st = SNBaka_SLPlusBridge.Stage(aiTid)
    String head = "[SNBaka] FHU-RECV climax: " + giver.GetDisplayName()
    Bool gCreature = SNBaka_FHUBridge.IsCreature(giver)
    If !_HasPenis(giver, True) && !SNBaka_FHUBridge.FFCumAllowed()
        Debug.Trace(head + " finished outside or no receiver - no fill (no penis; thread " + aiTid + ", " + sc + ")")
        Return
    EndIf
    String outTag = _SLOutside(sc, st)
    If outTag != ""
        Debug.Trace(head + " finished outside or no receiver - no fill (stage tag " + outTag + "; thread " + aiTid + ", " + sc + " / " + st + ")")
        Return
    EndIf
    Int n = acts.Length
    Int[] pool = Utility.CreateIntArray(n, 0)
    String how = "contact"
    ; pOral also means licking: from a man or a creature it is a mouth on a penis; from a futa only with a blowjob tag.
    Bool oralOK = gCreature || giver.GetLeveledActorBase().GetSex() == 0 || SNBaka_SLPlusBridge.StageTag(sc, st, "Blowjob") \
        || SNBaka_SLPlusBridge.SceneTag(sc, "Blowjob")
    ; 1 contact data for each pair (who); the receiver's stage tag names the organ when it has one
    Bool seen = False
    Int i = 0
    While i < n
        If i != gi && acts[i]
            Int m = SNBaka_SLPlusBridge.ContactMask(aiTid, giver, acts[i])
            If m >= 0
                seen = True
                Int rt = SNBaka_SLPlusBridge.PositionTags(sc, st, i)
                Int p = Math.LogicalAnd(m, 3)
                If Math.LogicalAnd(m, 4) != 0 || (Math.LogicalAnd(m, 8) != 0 && (oralOK || Math.LogicalAnd(rt, 4) != 0))
                    p = Math.LogicalOr(p, 4)
                EndIf
                If p != 0 && Math.LogicalAnd(rt, 7) != 0
                    p = Math.LogicalAnd(rt, 7)
                EndIf
                pool[i] = p
            EndIf
        EndIf
        i += 1
    EndWhile
    ; 2 no contact data: the stage's position tags (the giver's names the organ, the receiver's must match it; in a
    ; scene of two a giver without a tag takes the other's)
    If !seen
        how = "stage tag"
        Int gt = SNBaka_SLPlusBridge.PositionTags(sc, st, gi)
        Int gives = 0
        If Math.LogicalAnd(gt, 16) != 0
            gives += 1
        EndIf
        If Math.LogicalAnd(gt, 32) != 0
            gives += 2
        EndIf
        If Math.LogicalAnd(gt, 64) != 0
            gives += 4
        EndIf
        If gives == 0 && n == 2
            gives = 7
        EndIf
        seen = gt != 0
        i = 0
        While i < n
            If i != gi && acts[i]
                Int rt2 = SNBaka_SLPlusBridge.PositionTags(sc, st, i)
                If rt2 != 0
                    seen = True
                EndIf
                pool[i] = Math.LogicalAnd(Math.LogicalAnd(rt2, 7), gives)
            EndIf
            i += 1
        EndWhile
    EndIf
    ; 3 no data at all: the slots (never the sex of who stands in them); the organ from the scene tags
    If !seen
        how = "slot"
        Int organ = 0
        If SNBaka_SLPlusBridge.SceneTag(sc, "Vaginal")
            organ = 1
        ElseIf SNBaka_SLPlusBridge.SceneTag(sc, "Anal")
            organ = 2
        ElseIf SNBaka_SLPlusBridge.SceneTag(sc, "Oral") || SNBaka_SLPlusBridge.SceneTag(sc, "Blowjob")
            organ = 4
        EndIf
        Int gs = SNBaka_SLPlusBridge.SlotSex(sc, gi)
        Int recv = -1
        If organ == 0
            recv = -1
        ElseIf gs == 0 || gs == 4
            how = "position 0"
            If gi != 0
                recv = 0
            EndIf
        ElseIf Math.LogicalAnd(gs, 18) == 0
            ; the giver stands in a giver's slot (a man's or a male creature's, no woman's): the first woman's slot receives,
            ; position 0 first when it is one
            i = 0
            While i < n && recv < 0
                If i != gi && Math.LogicalAnd(SNBaka_SLPlusBridge.SlotSex(sc, i), 18) != 0
                    recv = i
                EndIf
                i += 1
            EndWhile
            If recv < 0 && gi != 0
                how = "position 0"
                recv = 0
            EndIf
        EndIf
        If recv >= 0
            pool[recv] = organ
        EndIf
    EndIf
    Bool aggr = SkyrimNet_BakaSL.AggressiveVictim(aiTid) != None
    Int filled = 0
    i = 0
    While i < n
        If i != gi && acts[i]
            If pool[i] != 0
                Debug.Trace(head + " thread " + aiTid + ", " + sc + ": " + acts[i].GetDisplayName() + " receives " + _OrganName(pool[i]) + " (by " + how + ")")
                If _DriveFill(akHost, giver, acts[i], pool[i], "SexLab", aggr && acts[i] == SkyrimNet_BakaSL.AggressiveVictim(aiTid)) >= 0
                    filled += 1
                EndIf
            Else
                Debug.Trace(head + ": " + acts[i].GetDisplayName() + " does not receive - no fill (" + how + ")")
            EndIf
        EndIf
        i += 1
    EndWhile
    If filled == 0
        Debug.Trace(head + " finished outside or no receiver - no fill (thread " + aiTid + ", " + sc + " / " + st + ", by " + how + ")")
    EndIf
EndFunction

; S520 (body charts leg 1b): each pool that rose is marked in DeDService's chart ledger with its newest injector
; (FHU's lists, DeD's oral list); a pool that emptied is cleared. Zones: womb = vaginal, colon = anal, stomach = oral.
Function _ChartTrack(Actor a, Float lastV, Float curV, Float lastA, Float curA, Float lastO, Float curO) Global
    _ChartPool(a, "womb", "sr.inflater.injector", lastV, curV)
    _ChartPool(a, "colon", "sr.inflater.analinjector", lastA, curA)
    _ChartPool(a, "stomach", "SNBaka.FHU.OralInjector", lastO, curO)
EndFunction

Function _ChartPool(Actor a, String asZone, String asKey, Float afLast, Float afCur) Global
    If afLast < 0.0
        afLast = 0.0
    EndIf
    If afCur > afLast + 0.001
        Actor src = None
        Int n = StorageUtil.FormListCount(a, asKey)
        If n > 0
            src = StorageUtil.FormListGet(a, asKey, n - 1) as Actor
        EndIf
        DeDService.ChartMark(a, "fhu", asZone, src, afCur - afLast, DeDService.GetPlaySeconds())
    ElseIf afCur <= 0.001 && afLast > 0.001
        DeDService.ChartClear(a, "fhu", asZone)
    EndIf
EndFunction

; F4: who filled whom (FHU's FHUSexlabEnd writes these for SexLab scenes only). Vaginal -> sr.inflater.injector,
; anal -> sr.inflater.analinjector (FHU's own lists, newest last, 4 kept like FHU); oral -> DeD's own list.
Function _RecordInjector(Actor akCummed, Actor akCummer, Int aiPool) Global
    If Math.LogicalAnd(aiPool, 1)
        _PushInjector(akCummed, "sr.inflater.injector", akCummer)
    EndIf
    If Math.LogicalAnd(aiPool, 2)
        _PushInjector(akCummed, "sr.inflater.analinjector", akCummer)
    EndIf
    If Math.LogicalAnd(aiPool, 4)
        _PushInjector(akCummed, "SNBaka.FHU.OralInjector", akCummer)
        StorageUtil.SetFloatValue(akCummed, "SNBaka.FHU.OralFillRT", Utility.GetCurrentRealTime())    ; S521
    EndIf
EndFunction

; ---- S521: 3D CumFX 0.6.0's mouthful and swallow (the Cum module's bridge DLL sends both) ----
; Her mouth took his spurts: remember her oral level now, so the swallow can tell whether a scene lane already filled
; her stomach from this load.
Function HandleCumFXMouth(DeD_FHUHost akHost, Form akSender) Global
    Actor a = akSender as Actor
    If !a
        Return
    EndIf
    StorageUtil.SetFloatValue(a, "SNBaka.FHU.MouthO0", StorageUtil.GetFloatValue(a, "sr.inflater.cum.oral", 0.0))
    StorageUtil.SetFloatValue(a, "SNBaka.FHU.MouthRT", Utility.GetCurrentRealTime())
EndFunction

; She swallowed it: FHU's oral pool, once per load. Not when a scene lane fills it (DeD's OStim drive filled her mouth
; in the last 90 s, her oral level rose since the mouthful, or she is in a SexLab scene - FHU fills those at the end).
Function HandleCumFXSwallowed(DeD_FHUHost akHost, Form akSender, String asGiver) Global
    Actor a = akSender as Actor
    If !a || !(akHost.bEnabled && akHost.bFHUInflationEnabled && Installed()) || !SNBaka_FHUBridge.Ready()
        Return
    EndIf
    Actor giver = None
    If asGiver != "" && asGiver != "0"
        giver = Game.GetFormEx(asGiver as Int) as Actor
    EndIf
    If !giver || giver == a
        Debug.Trace("[SNBaka] 3D CumFX swallow: " + a.GetDisplayName() + " - no giver known, no fill -- S521")
        Return
    EndIf
    Utility.Wait(4.0)   ; a scene lane's fill lands first
    Float now = Utility.GetCurrentRealTime()
    Float curO = StorageUtil.GetFloatValue(a, "sr.inflater.cum.oral", 0.0)
    Float o0 = curO
    If now - StorageUtil.GetFloatValue(a, "SNBaka.FHU.MouthRT", -1000.0) < 180.0
        o0 = StorageUtil.GetFloatValue(a, "SNBaka.FHU.MouthO0", curO)
    EndIf
    String why = ""
    If now - StorageUtil.GetFloatValue(a, "SNBaka.FHU.OralFillRT", -1000.0) < 90.0
        why = "DeD's OStim drive filled her mouth"
    ElseIf curO > o0 + 0.001
        why = "her oral level rose since the mouthful (" + o0 + " -> " + curO + ")"
    ElseIf StorageUtil.GetIntValue(a, "SNBaka.FHU.InSL", 0) == 1
        why = "she is in a SexLab scene (FHU fills it at the end)"
    EndIf
    If why != ""
        Debug.Trace("[SNBaka] 3D CumFX swallow: " + a.GetDisplayName() + " from " + giver.GetDisplayName() + " - no fill: " + why + " -- S521")
        Return
    EndIf
    If !SNBaka_FHUBridge.ReceiverEnabled(!_PlainMan(a))    ; FHU-RECV 4.4: only a plain man follows "Male Inflation"
        Debug.Trace("[SNBaka] 3D CumFX swallow: " + a.GetDisplayName() + " fails FHU's receiver gate -- S521")
        Return
    EndIf
    If !_WaitFHUFree(a, 60.0)    ; S521b
        Debug.Trace("[SNBaka] 3D CumFX swallow: " + a.GetDisplayName() + " - no fill: FHU still busy with them after 60 s -- S521b")
        Return
    EndIf
    Float amt = SNBaka_FHUBridge.CumAmount(a, giver)
    If amt <= 0.0
        amt = StorageUtil.GetFloatValue(giver.GetLeveledActorBase().GetRace(), "sr.inflater.race.cum.amount", 0.75) * SNBaka_FHUBridge.CumMult()
    EndIf
    String cb = ""
    If a == Game.GetPlayer() && SNBaka_FHUBridge.BeginPlayerEffects()
        StorageUtil.SetFormValue(None, "SNBaka.FHU.PendCummer", giver)
        StorageUtil.SetIntValue(None, "SNBaka.FHU.PendPool", 4)
        cb = "DeD_FHUPlayerInflated"
    EndIf
    Int iThread = SNBaka_FHUBridge.QueueFill(a, 4, amt, cb)
    Debug.Trace("[SNBaka] 3D CumFX swallow: " + a.GetDisplayName() + " swallowed " + giver.GetDisplayName() + "'s load - FHU oral fill " + amt + " (slot " + iThread + ") -- S521")
    If iThread >= 0
        _RecordInjector(a, giver, 4)
    EndIf
    SNBaka_FHUBridge.RunQueue()
    akHost.RegisterForSingleUpdate(2.0)
EndFunction

Function _PushInjector(Actor akCummed, String asKey, Actor akCummer) Global
    StorageUtil.FormListRemove(akCummed, asKey, akCummer, True)
    StorageUtil.FormListAdd(akCummed, asKey, akCummer, False)
    While StorageUtil.FormListCount(akCummed, asKey) > 4
        StorageUtil.FormListRemoveAt(akCummed, asKey, 0)
    EndWhile
EndFunction

; The newest recorded source of akActor's load (vaginal, then anal, then oral); None when none.
Actor Function _Injector(Actor akActor) Global
    Int n = StorageUtil.FormListCount(akActor, "sr.inflater.injector")
    If n > 0
        Return StorageUtil.FormListGet(akActor, "sr.inflater.injector", n - 1) as Actor
    EndIf
    n = StorageUtil.FormListCount(akActor, "sr.inflater.analinjector")
    If n > 0
        Return StorageUtil.FormListGet(akActor, "sr.inflater.analinjector", n - 1) as Actor
    EndIf
    n = StorageUtil.FormListCount(akActor, "SNBaka.FHU.OralInjector")
    If n > 0
        Return StorageUtil.FormListGet(akActor, "SNBaka.FHU.OralInjector", n - 1) as Actor
    EndIf
    Return None
EndFunction

; Schlong: OStim's in-scene OStimSchlongifiedFaction (OStim.esp 0x000E9C, "supports both SoS and TNG") or HasSchlong.
Bool Function _HasSchlong(Actor a) Global
    If !a
        Return False
    EndIf
    Faction sf = Game.GetFormFromFile(0x000E9C, "OStim.esp") as Faction
    If sf && a.IsInFaction(sf)
        Return True
    EndIf
    Return OActorUtil.HasSchlong(a)
EndFunction

; Pull-out guard: the external climax action the cummer performs in this scene, or "".
String Function _ExternalClimax(String asSceneID, Int aiIndex) Global
    If OMetadata.FindActionForActor(asSceneID, aiIndex, "cumonvulva") != -1
        Return "cumonvulva"
    ElseIf OMetadata.FindActionForActor(asSceneID, aiIndex, "cumonbutt") != -1
        Return "cumonbutt"
    ElseIf OMetadata.FindActionForActor(asSceneID, aiIndex, "cumonchest") != -1
        Return "cumonchest"
    ElseIf OMetadata.FindActionForActor(asSceneID, aiIndex, "facial") != -1
        Return "facial"
    EndIf
    Return ""
EndFunction

; F7: OStim thread start -- capture each actor's arousal tier (pre-scene, the REV-149 rule) and consent (the OStim
; "aggressive" scene tag: schlong-less actors in it are non-consensual). The actor list is kept for the thread end.
Function HandleOStimThreadStart(DeD_FHUHost akHost, Int aiThreadID) Global
    If !(akHost.bEnabled && akHost.bFHUInflationEnabled && Installed())
        Return
    EndIf
    Actor[] acts = OThread.GetActors(aiThreadID)
    If !acts || acts.Length == 0
        Return
    EndIf
    Bool aggr = OMetadata.HasSceneTag(OThread.GetScene(aiThreadID), "aggressive")
    String k = "SNBaka.FHU.OThread." + aiThreadID
    StorageUtil.FormListClear(None, k)
    Int i = 0
    While i < acts.Length
        Actor a = acts[i]
        If a
            StorageUtil.FormListAdd(None, k, a, False)
            Int ctx = 1
            If aggr && !_HasSchlong(a)
                ctx = 2
            EndIf
            StorageUtil.SetIntValue(None, "SNBaka.FHU.EntryTier." + a.GetFormID(), akHost._DaemonArousalTier(a))
            StorageUtil.SetIntValue(None, "SNBaka.FHU.EntryContext." + a.GetFormID(), ctx)
            StorageUtil.SetFloatValue(None, "SNBaka.FHU.EntryEndRT." + a.GetFormID(), 0.0)
        EndIf
        i += 1
    EndWhile
    Debug.Trace("[SNBaka] FHU OStim entry-capture: thread " + aiThreadID + ", " + acts.Length + " actors, aggressive=" + aggr + " (S365 leg 3)")
EndFunction

; Thread end: FHU's own scene-end oral-overflow resolution (FHUSexlabEnd's last step) + the context keeps 60 s.
Function HandleOStimThreadEnd(DeD_FHUHost akHost, Int aiThreadID) Global
    String k = "SNBaka.FHU.OThread." + aiThreadID
    Int n = StorageUtil.FormListCount(None, k)
    If n <= 0
        Return
    EndIf
    Bool bFHU = Installed() && SNBaka_FHUBridge.Ready()
    Float now = _FHUNow()
    Int i = 0
    While i < n
        Actor a = StorageUtil.FormListGet(None, k, i) as Actor
        If a
            If bFHU && StorageUtil.GetFloatValue(a, "sr.inflater.oraloverflow", 0.0) > 0.0
                SNBaka_FHUBridge.OralOverflow(a)
                Debug.Trace("[SNBaka] FHU OStim thread end: oral overflow resolved for " + a.GetDisplayName() + " (S365 leg 3)")
            EndIf
            StorageUtil.SetFloatValue(None, "SNBaka.FHU.EntryEndRT." + a.GetFormID(), now)
        EndIf
        i += 1
    EndWhile
    StorageUtil.FormListClear(None, k)
EndFunction

; F5: FHU's inflation thread sends the callback (Form actor, Float startVag, Float startAn, Float startOral) when the
; player's fill finishes -- FHU's PlayerInflationDone, for the OStim source.
Function HandleFHUPlayerInflated(DeD_FHUHost akHost, Form akActor, Float afVag, Float afAn, Float afOr) Global
    If (akActor as Actor) != Game.GetPlayer()
        Return
    EndIf
    Actor src = StorageUtil.GetFormValue(None, "SNBaka.FHU.PendCummer", None) as Actor
    Int pool = StorageUtil.GetIntValue(None, "SNBaka.FHU.PendPool", 0)
    StorageUtil.UnsetFormValue(None, "SNBaka.FHU.PendCummer")
    StorageUtil.UnsetIntValue(None, "SNBaka.FHU.PendPool")
    If !src || pool == 0 || !Installed() || !SNBaka_FHUBridge.Ready()
        Return
    EndIf
    SNBaka_FHUBridge.PlayerEffects(src, pool, afVag, afAn, afOr)
    Debug.Trace("[SNBaka] FHU OStim: player cum effects applied for source " + src.GetDisplayName() + " pool " + pool + " (S365 leg 3)")
EndFunction

; F8 / spec 7.4 + 7.5: the felt sensation per orifice (1 vaginal, 2 anal, 3 oral) x size (1 small .. 4 extreme).
; Sensation only -- never how to feel about it. Register DRAFT (entry 100), penned in testing.
String Function _Sensation(Int aiOrifice, Int aiSize) Global
    If aiOrifice == 3
        If aiSize == 1
            Return "the warm cum sliding down their throat into their belly"
        ElseIf aiSize == 2
            Return "their stomach turning heavy with swallowed cum"
        ElseIf aiSize == 3
            Return "their belly bulging with swallowed cum, the taste thick in their throat"
        EndIf
        Return "sick, their belly bulging with cum, barely able to keep it down"
    ElseIf aiOrifice == 2
        If aiSize == 1
            Return "a warm fullness settling deep in their bowels"
        ElseIf aiSize == 2
            Return "their bowels packed heavy with cum"
        ElseIf aiSize == 3
            Return "their belly bloated with the cum packed into their bowels"
        EndIf
        Return "their bowels cramping, painfully packed with cum"
    EndIf
    If aiSize == 1
        Return "warmth spreading deep in their womb"
    ElseIf aiSize == 2
        Return "their womb swelling heavy and full with cum"
    ElseIf aiSize == 3
        Return "their womb stretched full, the belly rounding with cum"
    EndIf
    Return "their womb stretched taut and aching, painfully overfull with cum"
EndFunction

; The size of this fill: % of the pool's max (oral: FHU's oral max) against the panel thresholds; past max = extreme.
Int Function _FillSize(Int aiOrifice, Float afFill, Float afCurOrifice, Float afCurAmount) Global
    Float m = _FHUMaxInflation()
    Float cur = afCurAmount    ; vaginal + anal share FHU's main pool
    If aiOrifice == 3
        m = _FHUOralMax()
        cur = afCurOrifice
    EndIf
    If cur > m
        Return 4
    EndIf
    Float pct = afFill / m * 100.0
    If pct > StorageUtil.GetFloatValue(None, "SNBaka.FHU.SizeLarge", 50.0)
        Return 3
    ElseIf pct > StorageUtil.GetFloatValue(None, "SNBaka.FHU.SizeMid", 25.0)
        Return 2
    EndIf
    Return 1
EndFunction

Float Function _FHUOralMax() Global
    If Installed()
        Float m = SNBaka_FHUBridge.OralMax()
        If m > 0.0
            Return m
        EndIf
    EndIf
    Return 2.0
EndFunction

; Entry context / tier are valid while the scene runs and for 60 s after it ends (the inflate cue lands up to a
; poll after the climax -- the old scene-end clear raced it and lost the context).
Bool Function _EntryValid(String asId) Global
    Float endRT = StorageUtil.GetFloatValue(None, "SNBaka.FHU.EntryEndRT." + asId, 0.0)
    If endRT <= 0.0
        Return True
    EndIf
    Float d = _FHUNow() - endRT
    Return d >= 0.0 && d < 60.0
EndFunction

; S414: the time source for the FHU clock and its 30 s / 60 s windows: DeDService's unpaused play seconds (was
; GetCurrentRealTime, which runs on in menus and while the game is in the background).
Float Function _FHUNow() Global
    If SKSE.GetPluginVersion("DeDService") > 0
        Return DeDService.GetPlaySeconds()
    EndIf
    Return Utility.GetCurrentRealTime()
EndFunction

; F10: a save-stable FHU clock (play seconds, keys DeD.FHUClock / DeD.FHUClockRT). The 10 s poll is the only writer;
; the seed pass (arm / load) rebases. Readers (decorators) are read-only.
Float Function _FHUClock() Global
    Float now = _FHUNow()
    Float lastRT = StorageUtil.GetFloatValue(None, "DeD.FHUClockRT", -1.0)
    Float base = StorageUtil.GetFloatValue(None, "DeD.FHUClock", 0.0)
    If lastRT >= 0.0 && now > lastRT
        Return base + (now - lastRT)
    EndIf
    Return base
EndFunction

Function _AdvanceFHUClock(Bool abRebase) Global
    If !abRebase
        StorageUtil.SetFloatValue(None, "DeD.FHUClock", _FHUClock())
    EndIf
    StorageUtil.SetFloatValue(None, "DeD.FHUClockRT", _FHUNow())
    If abRebase
        Debug.Trace("[SNBaka] FHU clock rebased: " + (StorageUtil.GetFloatValue(None, "DeD.FHUClock", 0.0) as Int) + "s kept, counting play time from " + (StorageUtil.GetFloatValue(None, "DeD.FHUClockRT", 0.0) as Int) + "s (S414)")
    EndIf
EndFunction

; F12: a DD plug holds an inflated orifice shut -- one cue per episode (register DRAFT, entry 100).
Function _CheckPlugged(Actor akActor, Float afCur, Float afCurV, Float afCurA) Global
    _CheckPluggedP(akActor, afCur, afCurV, afCurA, akActor.GetFormID(), _AmbNoticeFloor(), Keyword.GetKeyword("zad_DeviousPlugVaginal"), Keyword.GetKeyword("zad_DeviousPlugAnal"))
EndFunction

; S499: the poll's form. Devious Devices absent (no keywords) = nothing to check; the worn check re-runs only when
; the load changed (was every 10 s for every in-band actor without a plug).
Function _CheckPluggedP(Actor akActor, Float afCur, Float afCurV, Float afCurA, String sId, Float afNotice, Keyword kv, Keyword ka) Global
    String kF = "SNBaka.FHU.PlugCued." + sId
    If afCur < afNotice
        StorageUtil.UnsetIntValue(None, kF)
        StorageUtil.UnsetFloatValue(None, "SNBaka.FHU.PlugChk." + sId)
        Return
    EndIf
    If (!kv && !ka) || StorageUtil.GetIntValue(None, kF, 0) == 1
        Return
    EndIf
    If Math.Abs(StorageUtil.GetFloatValue(None, "SNBaka.FHU.PlugChk." + sId, -1.0) - afCur) < 0.001
        Return
    EndIf
    StorageUtil.SetFloatValue(None, "SNBaka.FHU.PlugChk." + sId, afCur)
    String where = ""
    If kv && afCurV > 0.001 && akActor.WornHasKeyword(kv)
        where = "womb"
    ElseIf ka && afCurA > 0.001 && akActor.WornHasKeyword(ka)
        where = "bowels"
    EndIf
    If where == ""
        Return
    EndIf
    StorageUtil.SetIntValue(None, kF, 1)
    String desc = _Line("plug." + where, akActor.GetDisplayName())    ; S367: editable
    If desc == ""
        Return
    EndIf
    Debug.Trace("[SNBaka] FHU plugged: " + akActor.GetDisplayName() + " (" + where + ") -> sdb_fhu_plugged (S365 leg 3)")
    _Emit("sdb_fhu_plugged", desc, akActor, None)
EndFunction
;   SNBaka.FHU.OStimActorFills.<formid>  per-actor fill count (cum receiver)
;   SNBaka.FHU.OStimGuardNoted           double-fire guard session sentinel
; Armed presence-gated on the motherboard (OStim.esp installed; absent esp =
; event never sent = listener idle, the 0171 convention).

; ------------------------------------------------------------------
; REV-157 - PROMPT-LAYER EXTENSION (the cum-v2 mold applied to FHU)
; ------------------------------------------------------------------
; Two module-owned decorators (registered at arm - the REV-129/132b
; class; the motherboard calls ArmDecorators every arm pass):
;   get_ded_inflation(actor)      bio-lane FACTS (the 0175 mold): the
;                                 self/other split, band (noticeable /
;                                 heavy), freshness_s, and the 0171-class
;                                 window flag prompt_show (opens ~60s per
;                                 600s of banded time; fresh inflation is
;                                 always inside an open window).
;   get_ded_inflation_any(actor)  disposition-lane eligibility (the 132b
;                                 minimal any/nearest class).
; NULL CONTRACT (the REV-133 discipline): every absent-framework state
; returns well-formed JSON - FHU absent, quest form unresolved, no
; inflated actors, nothing in band, or an empty cell all read as
; {"present": false} / {"any": false}; band floors default 30/60 when the
; host pointer is unavailable; freshness reads 0; prompt_show reads 1
; only inside an open window; no read can surface null. Documented
; in-code per the 3.5 mandate.
; ------------------------------------------------------------------
Function ArmDecorators(DeD_FHUHost akHost) Global
    Int rcFacts = SkyrimNetApi.RegisterDecorator("get_ded_inflation", "SNBaka_FHUInflationModule", "GetDedInflation")
    Int rcAny = SkyrimNetApi.RegisterDecorator("get_ded_inflation_any", "SNBaka_FHUInflationModule", "GetDedInflationAny")
    ; host pointer cache (the SNBaka.CumWearer form-pointer precedent) so
    ; the decorators can read the MCM band sliders without an argument
    If akHost
        StorageUtil.SetFormValue(None, "SNBaka.FHU.Host", akHost)
    EndIf
    If akHost
        akHost._Log("[SNBaka] decorator register: get_ded_inflation rc=" + rcFacts + " get_ded_inflation_any rc=" + rcAny + " (REV-157)")
    Else
        Debug.Trace("[SNBaka] FHU decorator register: get_ded_inflation rc=" + rcFacts + " get_ded_inflation_any rc=" + rcAny + " (REV-157, no host)")
    EndIf
EndFunction

; Band floors as absolute amounts (MCM percent x maxInflation; defaults
; 30/60 when the host pointer is unavailable - the null contract).
; S499: the band keys straight from StorageUtil (DeD_FHUHost's properties read the same keys) and FHU's max
; inflation as the 10 s poll last read it -- no cross-script or FHU quest reads per prompt.
Float Function _AmbNoticeFloor() Global
    Return _MaxInflCached() * (StorageUtil.GetIntValue(None, "DeD.FHU.NoticeBand", 30) as Float) / 100.0
EndFunction

Float Function _AmbHeavyFloor() Global
    Return _MaxInflCached() * (StorageUtil.GetIntValue(None, "DeD.FHU.HeavyBand", 60) as Float) / 100.0
EndFunction

Float Function _MaxInflCached() Global
    Float m = StorageUtil.GetFloatValue(None, "DeD.FHU.MaxInfl", 0.0)
    If m > 0.0
        Return m
    EndIf
    m = _FHUMaxInflation()
    StorageUtil.SetFloatValue(None, "DeD.FHU.MaxInfl", m)
    Return m
EndFunction

; S499: FHU's quest form as the poll last resolved it (the decorators' list key); resolved here only when unset.
Form Function _FHUQuest() Global
    Form q = StorageUtil.GetFormValue(None, "DeD.FHU.Quest", None)
    If q
        Return q
    EndIf
    If !Installed()
        Return None
    EndIf
    q = Game.GetFormFromFile(0x000D63, "sr_FillHerUp.esp")
    If q
        StorageUtil.SetFormValue(None, "DeD.FHU.Quest", q)
    EndIf
    Return q
EndFunction

; S499 (B4): the facts the 10 s poll publishes for Baka's narrator -- the actor's OWN state only (it used to run the
; bio decorator, which describes the nearest OTHER inflated actor for someone below the band).
String Function OwnFacts(Actor akActor, Float afNotice, Float afHeavy, Float afNow) Global
    If !akActor
        Return ""
    EndIf
    Float amt = _Fullness(akActor)
    If amt < afNotice
        Return ""
    EndIf
    Return _InflationFactsJson(akActor, True, amt, afHeavy, afNow)
EndFunction

; Shared facts-JSON composer. NULL CONTRACT: name falls back to a plain
; noun; freshness clamps >= 0 (clock-reset safe); prompt_show = 1 when
; the episode has not anchored yet (the 10s poll anchors within one tick),
; otherwise the 0171 window - open 60s of every 600s of banded time.
String Function _InflationFactsJson(Actor akInflated, Bool abSelf, Float afAmount, Float afHeavyFloor, Float afNow) Global
    String nm = akInflated.GetDisplayName()
    If nm == ""
        nm = "the swollen person"
    EndIf
    String sBand = "noticeable"
    If afAmount >= afHeavyFloor
        sBand = "heavy"
    EndIf
    Float startRT = StorageUtil.GetFloatValue(None, "SNBaka.FHU.AmbStart." + akInflated.GetFormID(), 0.0)
    Int fr = (afNow - startRT) as Int
    If fr < 0
        fr = 0
    EndIf
    Int show = 1
    If startRT > 0.0
        show = 0
        If (((afNow - startRT) as Int) % 600) < 60
            show = 1
        EndIf
    EndIf
    String s = "{\"present\": true, \"self\": " + abSelf + ", \"name\": \"" + nm + "\""
    s += ", \"band\": \"" + sBand + "\", \"freshness_s\": " + fr + ", \"prompt_show\": " + show + "}"
    Return s
EndFunction

; get_ded_inflation: bio-lane facts for the subject (self branch when the
; subject is in band; otherwise the nearest in-band inflated actor in the
; subject's cell). FHU absent / nothing in band -> {"present": false}.
; S461: one trace a minute at most - how long FHU's inflated list is when the inflation decorators walk it.
Function _S461Note(Int n) Global
    Float now = Utility.GetCurrentRealTime()
    Float last = StorageUtil.GetFloatValue(None, "SNBaka.FHU.S461Said", -1000.0)
    If last > now || now - last >= 60.0
        StorageUtil.SetFloatValue(None, "SNBaka.FHU.S461Said", now)
        Debug.Trace("[SNBaka] inflation decorators: " + n + " on FHU's list, list and fullness read first (S461 / S499)")
    EndIf
EndFunction

String Function GetDedInflation(Actor akActor) Global
    ; S499: the cached quest form + the list count first (was Installed + GetFormFromFile + the floors + the clock
    ; before anything was known); the observer's cell is read only once an in-band candidate turns up.
    Form fhq = _FHUQuest()
    If !fhq || !akActor
        Return "{\"present\": false}"
    EndIf
    Int n = StorageUtil.FormListCount(fhq, "sr.inflater.Actors")
    _S461Note(n)
    If n == 0
        Return "{\"present\": false}"
    EndIf
    Float fNotice = _AmbNoticeFloor()
    Float amt = _Fullness(akActor)
    String own = _OwnBodyJson(akActor, amt, fNotice)    ; S535: what they carry themselves, always (no window)
    If amt >= fNotice
        Return _WithOwn(_InflationFactsJson(akActor, True, amt, _HeavyAtLeast(fNotice), _FHUClock()), own)
    EndIf
    Cell here = None
    Bool hereRead = False
    Int i = 0
    Actor best = None
    Float bestDist = -1.0
    While i < n
        Actor a = StorageUtil.FormListGet(fhq, "sr.inflater.Actors", i) as Actor
        ; S461: the free fullness read first; the frame-synced checks only for actors full enough
        If a && a != akActor && _Fullness(a) >= fNotice
            If !hereRead
                hereRead = True
                here = akActor.GetParentCell()
            EndIf
            If !here
                Return _WithOwn("{\"present\": false}", own)
            EndIf
            If a.GetParentCell() == here && !a.IsDead()
                Float d = a.GetDistance(akActor)
                If bestDist < 0.0 || d < bestDist
                    best = a
                    bestDist = d
                EndIf
            EndIf
        EndIf
        i += 1
    EndWhile
    If best
        Return _WithOwn(_InflationFactsJson(best, False, _Fullness(best), _HeavyAtLeast(fNotice), _FHUClock()), own)
    EndIf
    Return _WithOwn("{\"present\": false}", own)
EndFunction

; S535 (user request): the subject's own body for 0176_ded_fhu.prompt, in every prompt of theirs (the old text showed one
; minute in ten). asBase is a closed JSON object; asOwn goes in as its "own" field.
String Function _WithOwn(String asBase, String asOwn) Global
    If asOwn == ""
        Return asBase
    EndIf
    Return StringUtil.Substring(asBase, 0, StringUtil.GetLength(asBase) - 1) + ", \"own\": " + asOwn + "}"
EndFunction

; {"level": 1-4, "pct": n, "organs": [...], "sealed": 0/1}: level 1 = felt but not showing, 2 = the noticeable band,
; 3 = heavy, 4 = past FHU's max. "" when they carry less than 5% anywhere.
String Function _OwnBodyJson(Actor akActor, Float afAmt, Float afNotice) Global
    If afAmt <= 0.001
        Return ""
    EndIf
    Float maxI = _MaxInflCached()
    Float maxO = StorageUtil.GetFloatValue(None, "DeD.FHU.OralMax", 2.0)
    If maxI <= 0.0 || maxO <= 0.0
        Return ""
    EndIf
    String organs = _OwnOrgan(akActor, "womb", 1, "vaginal", "sr.inflater.injector", maxI)
    String more = _OwnOrgan(akActor, "colon", 2, "anal", "sr.inflater.analinjector", maxI)
    If organs != "" && more != ""
        organs += ", "
    EndIf
    organs += more
    more = _OwnOrgan(akActor, "stomach", 3, "oral", "SNBaka.FHU.OralInjector", maxO)
    If organs != "" && more != ""
        organs += ", "
    EndIf
    organs += more
    If organs == ""
        Return ""
    EndIf
    Int level = 1
    If afAmt > maxI
        level = 4
    ElseIf afAmt >= _HeavyAtLeast(afNotice)
        level = 3
    ElseIf afAmt >= afNotice
        level = 2
    EndIf
    String own = "{\"level\": " + level + ", \"pct\": " + ((afAmt / maxI * 100.0) as Int) + ", \"organs\": [" + organs + "]}"
    If StorageUtil.GetStringValue(akActor, "DeD.FHU.OwnLast", "") != own    ; one line per change, not per prompt
        StorageUtil.SetStringValue(akActor, "DeD.FHU.OwnLast", own)
        Debug.Trace("[SNBaka] S535 OWN-BODY " + akActor.GetDisplayName() + " is told: " + own)
    EndIf
    Return own
EndFunction

; One organ: size 1 a little / 2 half full / 3 nearly full / 4 overfull; from = the creatures that left some; hold =
; 0 quiet, 1 the urge is coming, 2 it is coming out now, 3 the urge is there but a plug keeps it in.
String Function _OwnOrgan(Actor akActor, String asZone, Int aiOrifice, String asPool, String asInjKey, Float afMax) Global
    Float pct = StorageUtil.GetFloatValue(akActor, "sr.inflater.cum." + asPool, 0.0) / afMax * 100.0
    If pct < 5.0
        Return ""
    EndIf
    Int size = 1
    If pct > 100.0
        size = 4
    ElseIf pct >= 75.0
        size = 3
    ElseIf pct >= 30.0
        size = 2
    EndIf
    String from = DeDService.ChartSources(akActor, "fhu", asZone)
    If from == ""    ; filled before the ledger existed: FHU's newest injector
        from = "{\"names\": \"\", \"mixed\": 0}"
        Int n = StorageUtil.FormListCount(akActor, asInjKey)
        If n > 0
            Actor inj = StorageUtil.FormListGet(akActor, asInjKey, n - 1) as Actor
            If inj && SNBaka_FHUBridge.IsCreature(inj)
                from = "{\"names\": \"" + inj.GetRace().GetName() + "\", \"mixed\": 0}"
            EndIf
        EndIf
    EndIf
    Return "{\"id\": \"" + asZone + "\", \"size\": " + size + ", \"from\": " + from + ", \"hold\": " + _HoldState(akActor, aiOrifice, asPool) + "}"
EndFunction

; FHU's own rule (sr_inflateQuest, the hourly OnUpdateGameTime): a pool held for config.minInflationTime game hours since
; its last fill is rolled every hour, 33% + the fill% (90% at most). So the urge starts one hour before the first roll.
Int Function _HoldState(Actor akActor, Int aiOrifice, String asPool) Global
    ; S545: from the expel's start until the poll finds its drop (was: 20 s flat, longer or shorter than the expel itself)
    Float since = _FHUNow() - StorageUtil.GetFloatValue(None, "SNBaka.FHU.ExpelPend." + aiOrifice + "." + akActor.GetFormID(), -9999.0)
    If since >= 0.0 && since < 45.0
        Return 2    ; S523's signal: this orifice is expelling
    EndIf
    Bool due = False
    Float hold = StorageUtil.GetFloatValue(None, "DeD.FHU.HoldHours", -1.0)
    Float last = StorageUtil.GetFloatValue(akActor, "sr.inflater.time." + asPool, 0.0)
    If hold >= 0.0 && last > 0.0 && !(aiOrifice == 3 && StorageUtil.GetIntValue(None, "DeD.FHU.OralDigest", 0) == 1)
        due = (Utility.GetCurrentGameTime() - last) * 24.0 >= hold - 1.0
    EndIf
    If !due    ; or the player queued it on the panel (bits 1 vaginal, 2 anal, 4 oral)
        Int bit = aiOrifice
        If aiOrifice == 3
            bit = 4
        EndIf
        due = Math.LogicalAnd(StorageUtil.GetIntValue(akActor, "SNBaka.FHU.EvacQ", 0), bit) != 0
    EndIf
    If !due
        Return 0
    EndIf
    Keyword plug = None
    If aiOrifice == 1
        plug = Keyword.GetKeyword("zad_DeviousPlugVaginal")
    ElseIf aiOrifice == 2
        plug = Keyword.GetKeyword("zad_DeviousPlugAnal")
    EndIf
    If plug && akActor.WornHasKeyword(plug)
        Return 3
    EndIf
    Return 1
EndFunction

Float Function _HeavyAtLeast(Float afNotice) Global
    Float h = _AmbHeavyFloor()
    If h < afNotice
        Return afNotice
    EndIf
    Return h
EndFunction

; get_ded_inflation_any: the witness-eligibility read (the 132b minimal
; class). Any OTHER in-band inflated actor in the observer's cell ->
; {"any": true, "nearest": "<name>"}; else {"any": false}.
; S535: it used to answer with the observer themself, so a swollen actor got the
; witness text about "the swollen belly" and talked of their own as someone else's.
String Function GetDedInflationAny(Actor akObserver) Global
    Form fhq = _FHUQuest()    ; S499: as GetDedInflation
    If !fhq || !akObserver
        Return "{\"any\": false}"
    EndIf
    Int n = StorageUtil.FormListCount(fhq, "sr.inflater.Actors")
    _S461Note(n)
    If n == 0
        Return "{\"any\": false}"
    EndIf
    Float fNotice = _AmbNoticeFloor()
    Cell here = None
    Bool hereRead = False
    Int i = 0
    Actor best = None
    Float bestDist = -1.0
    While i < n
        Actor a = StorageUtil.FormListGet(fhq, "sr.inflater.Actors", i) as Actor
        ; S461: the free fullness read first; the frame-synced checks only for actors full enough
        If a && a != akObserver && _Fullness(a) >= fNotice
            If !hereRead
                hereRead = True
                here = akObserver.GetParentCell()
            EndIf
            If !here
                Return "{\"any\": false}"
            EndIf
            If a.GetParentCell() == here && !a.IsDead()
                Float d = a.GetDistance(akObserver)
                If bestDist < 0.0 || d < bestDist
                    best = a
                    bestDist = d
                EndIf
            EndIf
        EndIf
        i += 1
    EndWhile
    If !best
        Return "{\"any\": false}"
    EndIf
    String nearest = best.GetDisplayName()
    If nearest == ""
        nearest = "the swollen person"
    EndIf
    If StorageUtil.GetStringValue(akObserver, "DeD.FHU.WitnessLast", "") != nearest
        StorageUtil.SetStringValue(akObserver, "DeD.FHU.WitnessLast", nearest)
        Debug.Trace("[SNBaka] S535 WITNESS " + akObserver.GetDisplayName() + " reacts to the belly of " + nearest)
    EndIf
    Return "{\"any\": true, \"nearest\": \"" + nearest + "\"}"
EndFunction

; ------------------------------------------------------------------
; S316 THE FILL HER UP SECTION OF THE COMBINED DeD PANEL
; ------------------------------------------------------------------
; The Baka DLL (framework) bridges the panel's "fhu" module to PanelMsg here (same shape as the
; SlaveTats section). Main: inflation status of the subject (the panel's target, else the player, or
; whoever was tapped in the "Inflated nearby" list). Settings: the MCM "Fill Her Up" page's rows.
; Display text is placeholder (register entry 60). ASCII.
; ------------------------------------------------------------------

DeD_FHUHost Function _PanelHost() Global   ; S457: the FHU module's own host (was Baka's quest)
    Return DeDService.ModuleHost("fhu") as DeD_FHUHost
EndFunction

String Function _PQ(String s) Global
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

String Function _PB(Bool b) Global
    If b
        Return "true"
    EndIf
    Return "false"
EndFunction

Function PanelMsg(String asKind, String asSection, String asTab, String asPick, String asKey, String asValue, Actor akTarget) Global
    Actor p = Game.GetPlayer()
    Debug.Trace("[SNBaka][FHU][PANEL] " + asKind + " section=" + asSection + " pick=" + asPick + " key=" + asKey)
    If asKind == "closed"
        StorageUtil.UnsetFormValue(p, "SNBaka.FHU.P.Subject")
        _RunEvacQueue()    ; S520: the queued evacuations run once the menu is closed
        Return
    EndIf
    If asKind == "set"
        _PanelSetting(asKey, asValue)
        Return
    EndIf
    If asKind == "req" && asSection == "settings"
        DeDService.PanelPush("fhu", _PanelSettingsJson())
        Return
    EndIf
    If asTab != ""
        StorageUtil.SetStringValue(p, "SNBaka.FHU.P.Tab", asTab)    ; S367: the Reactions tabs
    EndIf
    If asKind == "act" && StringUtil.Find(asPick, "evac:") == 0
        _ToggleEvac(_ChartSubject(akTarget), StringUtil.Substring(asPick, 5))
    EndIf
    If asKind == "act" && asPick == "evshare"    ; FHU-EVAC: all of it -> half -> a little -> all of it
        Float sh = StorageUtil.GetFloatValue(p, "SNBaka.FHU.P.Share", 1.0)
        If sh > 0.9
            sh = 0.5
        ElseIf sh > 0.3
            sh = 0.25
        Else
            sh = 1.0
        EndIf
        StorageUtil.SetFloatValue(p, "SNBaka.FHU.P.Share", sh)
    ElseIf asKind == "act" && asPick == "evhow"
        If StorageUtil.GetStringValue(p, "SNBaka.FHU.P.How", "") == "press"
            StorageUtil.UnsetStringValue(p, "SNBaka.FHU.P.How")
        Else
            StorageUtil.SetStringValue(p, "SNBaka.FHU.P.How", "press")
        EndIf
    EndIf
    If asKind == "act" && StringUtil.Find(asPick, "who:") == 0
        Form fhq = Game.GetFormFromFile(0x000D63, "sr_FillHerUp.esp")
        If fhq
            StorageUtil.SetFormValue(p, "SNBaka.FHU.P.Subject", StorageUtil.FormListGet(fhq, "sr.inflater.Actors", StringUtil.Substring(asPick, 4) as Int))
        EndIf
    EndIf
    DeDService.PanelPush("fhu", _PanelMainJson(akTarget))
EndFunction

; ------------------------------------------------------------------
; S367 - editable reaction lines (the Reactions tabs). Player text from DeDService.ModText("fhu", key) (saved by the
; Baka DLL bridge, Data/SKSE/Plugins/DeD/ModuleTexts.json), else the default below. {name} = the character's name;
; a line of just "-" is left out. Defaults are drafts (register entry 100).
; ------------------------------------------------------------------
String Function _OrificeKey(Int aiOrifice) Global
    If aiOrifice == 2
        Return "anal"
    ElseIf aiOrifice == 3
        Return "oral"
    EndIf
    Return "vag"
EndFunction

String Function _DefaultLine(String asKey) Global
    If asKey == "fact.ar3"
        Return "Their arousal is running high."
    ElseIf asKey == "fact.ar2"
        Return "Their arousal is moderate."
    ElseIf asKey == "fact.ar1"
        Return "Their arousal is low."
    ElseIf asKey == "fact.nocon"
        Return "It was not their choice."
    ElseIf asKey == "fact.con"
        Return "It was consensual."
    ElseIf asKey == "plug.womb"
        Return "{name}'s plug keeps the cum sealed inside their womb; the pressure has nowhere to go."
    ElseIf asKey == "plug.bowels"
        Return "{name}'s plug keeps the cum sealed inside their bowels; the pressure has nowhere to go."
    EndIf
    Int dot = StringUtil.Find(asKey, ".")
    If dot > 0
        String o = StringUtil.Substring(asKey, 0, dot)
        Int sz = StringUtil.Substring(asKey, dot + 1) as Int
        Int oi = 1
        If o == "anal"
            oi = 2
        ElseIf o == "oral"
            oi = 3
        EndIf
        If sz >= 1 && sz <= 4
            Return "{name} feels " + _Sensation(oi, sz) + "."
        EndIf
    EndIf
    Return ""
EndFunction

String Function _RawLine(String asKey) Global
    String v = DeDService.ModText("fhu", asKey)
    If v != ""
        Return v
    EndIf
    Return _DefaultLine(asKey)
EndFunction

; The resolved line with {name} filled in; "" when the player set it to "-".
String Function _Line(String asKey, String asName) Global
    String v = _RawLine(asKey)
    If v == "-"
        Return ""
    EndIf
    Int at = StringUtil.Find(v, "{name}")
    Int guard = 0
    While at >= 0 && guard < 8
        ; S407: Substring(v, 0, 0) is the WHOLE string (length 0 = to the end), so no head part at position 0.
        String head = ""
        If at > 0
            head = StringUtil.Substring(v, 0, at)
        EndIf
        v = head + asName + StringUtil.Substring(v, at + 6)
        at = StringUtil.Find(v, "{name}")
        guard += 1
    EndWhile
    Return v
EndFunction

String Function _Join(String a, String b) Global
    If a == ""
        Return b
    ElseIf b == ""
        Return a
    EndIf
    Return a + " " + b
EndFunction

; One edit row per key (+ a Default tile when edited). Edit rows render above the tiles in the panel.
String Function _EditRow(String asKey, String asLabel) Global
    String cust = DeDService.ModText("fhu", asKey)
    String lbl = asLabel
    String val = _DefaultLine(asKey)
    If cust != ""
        lbl = asLabel + " - edited"
        val = cust
    EndIf
    Return "{\"id\":" + _PQ("text|" + asKey) + ",\"input\":true,\"label\":" + _PQ(lbl) + ",\"value\":" + _PQ(val) + ",\"placeholder\":" + _PQ(_DefaultLine(asKey)) + ",\"button\":\"Save\",\"stay\":true}"
EndFunction

String Function _ResetTile(String asKey, String asLabel) Global
    If DeDService.ModText("fhu", asKey) == ""
        Return ""
    EndIf
    Return ",{\"id\":" + _PQ("textreset|" + asKey) + ",\"label\":" + _PQ("Default: " + asLabel) + ",\"stay\":true}"
EndFunction

String Function _ReactionItems(String asTab) Global
    String rows = ""
    String tiles = ""
    If asTab == "other"
        String[] k = New String[7]
        String[] l = New String[7]
        k[0] = "fact.ar3"
        l[0] = "Arousal high"
        k[1] = "fact.ar2"
        l[1] = "Arousal moderate"
        k[2] = "fact.ar1"
        l[2] = "Arousal low"
        k[3] = "fact.nocon"
        l[3] = "Not their choice"
        k[4] = "fact.con"
        l[4] = "Consensual"
        k[5] = "plug.womb"
        l[5] = "Plugged (womb)"
        k[6] = "plug.bowels"
        l[6] = "Plugged (bowels)"
        Int i = 0
        While i < k.Length
            If rows != ""
                rows += ","
            EndIf
            rows += _EditRow(k[i], l[i])
            tiles += _ResetTile(k[i], l[i])
            i += 1
        EndWhile
        Return rows + tiles + ",{\"id\":\"textresetall|fact.\",\"label\":\"Reset the facts\",\"stay\":true},{\"id\":\"textresetall|plug.\",\"label\":\"Reset the plug lines\",\"stay\":true}"
    EndIf
    String o = "vag"
    String ol = "vaginal"
    If asTab == "anal"
        o = "anal"
        ol = "anal"
    ElseIf asTab == "oral"
        o = "oral"
        ol = "oral"
    EndIf
    Int mid = StorageUtil.GetFloatValue(None, "SNBaka.FHU.SizeMid", 25.0) as Int
    Int lg = StorageUtil.GetFloatValue(None, "SNBaka.FHU.SizeLarge", 50.0) as Int
    String[] lab = New String[4]
    lab[0] = "Small fill (up to " + mid + "%)"
    lab[1] = "Medium fill (" + mid + "-" + lg + "%)"
    lab[2] = "Large fill (over " + lg + "%)"
    lab[3] = "Extreme (past full)"
    Int s2 = 1
    While s2 <= 4
        If rows != ""
            rows += ","
        EndIf
        rows += _EditRow(o + "." + s2, lab[s2 - 1])
        tiles += _ResetTile(o + "." + s2, lab[s2 - 1])
        s2 += 1
    EndWhile
    Return rows + tiles + ",{\"id\":" + _PQ("textresetall|" + o + ".") + ",\"label\":" + _PQ("Reset all " + ol) + ",\"stay\":true}"
EndFunction

String Function _Pct(Float afAmount) Global
    Return ((afAmount / _FHUMaxInflation() * 100.0) as Int) + "%"
EndFunction

String Function _PanelMainJson(Actor akTarget) Global
    Actor p = Game.GetPlayer()
    If !Installed()
        Return "{\"module\":\"fhu\",\"section\":\"main\",\"items\":[],\"notice\":{\"title\":\"Fill Her Up is not installed\",\"text\":\"Nothing to show.\"}}"
    EndIf
    Actor subj = StorageUtil.GetFormValue(p, "SNBaka.FHU.P.Subject", None) as Actor
    If !subj
        subj = akTarget
    EndIf
    If !subj
        subj = p
    EndIf
    String name = subj.GetDisplayName()
    If subj == p
        name = "Yourself"
    EndIf
    Float amt = _Fullness(subj)
    String chips = "{\"label\":" + _PQ("Belly " + _Pct(amt)) + ",\"tone\":\"red\"}"
    chips += ",{\"label\":" + _PQ("Vaginal " + _Pct(StorageUtil.GetFloatValue(subj, "sr.inflater.cum.vaginal", 0.0))) + "}"
    chips += ",{\"label\":" + _PQ("Anal " + _Pct(StorageUtil.GetFloatValue(subj, "sr.inflater.cum.anal", 0.0))) + "}"
    chips += ",{\"label\":" + _PQ("Oral " + _Pct(StorageUtil.GetFloatValue(subj, "sr.inflater.cum.oral", 0.0))) + "}"
    String items = ""
    Form fhq = Game.GetFormFromFile(0x000D63, "sr_FillHerUp.esp")
    If fhq
        Int n = StorageUtil.FormListCount(fhq, "sr.inflater.Actors")
        Int i = 0
        While i < n
            Actor a = StorageUtil.FormListGet(fhq, "sr.inflater.Actors", i) as Actor
            If a && !a.IsDead() && _Fullness(a) > 0.0
                If items != ""
                    items += ","
                EndIf
                items += "{\"id\":\"who:" + i + "\",\"label\":" + _PQ(a.GetDisplayName() + " - " + _Pct(_Fullness(a))) + ",\"stay\":true"
                If a == subj
                    items += ",\"state\":\"on\""
                EndIf
                items += "}"
            EndIf
            i += 1
        EndWhile
    EndIf
    ; S367: the Reactions tabs (Vaginal / Anal / Oral / Other lines) -- editable lines, saved by the Baka DLL bridge.
    String tab = StorageUtil.GetStringValue(p, "SNBaka.FHU.P.Tab", "status")
    String tabs = "[{\"id\":\"status\",\"label\":\"Nearby\"},{\"id\":\"vag\",\"label\":\"Vaginal\"},{\"id\":\"anal\",\"label\":\"Anal\"},{\"id\":\"oral\",\"label\":\"Oral\"},{\"id\":\"other\",\"label\":\"Other\"},{\"id\":\"expel\",\"label\":\"Expel\"}]"
    If tab == "expel"
        Return _ExpelPageJson(subj, name, chips, items, tabs, amt)    ; FHU-EVAC leg 1
    EndIf
    If tab == "vag" || tab == "anal" || tab == "oral" || tab == "other"
        String rout = "{\"module\":\"fhu\",\"section\":\"main\",\"tab\":" + _PQ(tab) + ",\"layout\":\"list\",\"tabs\":" + tabs
        rout += ",\"header\":{\"eyebrow\":\"Fill Her Up - reactions\",\"name\":\"What they feel\",\"status\":\"Whole sentences. {name} becomes the character's name; a line of just - is left out.\"}"
        rout += ",\"items\":[" + _ReactionItems(tab) + "]"
        Return rout + "}"
    EndIf
    String out = "{\"module\":\"fhu\",\"section\":\"main\",\"tab\":\"status\",\"layout\":\"list\",\"tabs\":" + tabs
    out += ",\"header\":{\"eyebrow\":\"Fill Her Up\",\"name\":" + _PQ(name) + ",\"chips\":[" + chips + "]}"
    out += ",\"items\":[" + items + "]"
    If items == ""
        out += ",\"notice\":{\"title\":\"No one is inflated\",\"text\":\"Nobody nearby carries a load right now.\"}"
    EndIf
    If amt > 0.0
        String chart = _ChartJson(subj)
        If chart != ""
            out += ",\"chart\":" + chart
        EndIf
    EndIf
    Return out + "}"
EndFunction

; FHU-EVAC leg 1: the Expel page. Who (the Nearby list), what comes out (the chart's own pick ids evac:vag / anal / oral,
; so one queue), how much and how (footer), Close and do it. Every organ that holds something is listed, under the line
; too (Q1 recommended). Draft text: register entry 201.
String Function _ExpelPageJson(Actor subj, String asName, String asChips, String asWho, String asTabs, Float afAmt) Global
    Actor p = Game.GetPlayer()
    Int queued = StorageUtil.GetIntValue(subj, "SNBaka.FHU.EvacQ", 0)
    Bool inScene = _InSexSceneFHU(subj)
    String rows = ""
    Int b = 1
    While b <= 4
        If !(b == 1 && _PlainMan(subj)) && StorageUtil.GetFloatValue(subj, _EvacKey(b), 0.0) > 0.001
            String pid = "evac:vag"
            String lbl = "Womb"
            Float mx = _FHUMaxInflation()
            If b == 2
                pid = "evac:anal"
                lbl = "Bowels"
            ElseIf b == 4
                pid = "evac:oral"
                lbl = "Stomach"
                If SNBaka_FHUBridge.OralMax() > 0.0
                    mx = SNBaka_FHUBridge.OralMax()
                EndIf
            EndIf
            Int pct = 0
            If mx > 0.0
                pct = (StorageUtil.GetFloatValue(subj, _EvacKey(b), 0.0) / mx * 100.0) as Int
            EndIf
            lbl += " - " + pct + "%"
            String block = _EvacBlock(subj, b)
            If rows != ""
                rows += ","
            EndIf
            rows += "{\"id\":\"" + pid + "\",\"label\":" + _PQ(lbl) + ",\"stay\":true"
            If block != ""
                rows += ",\"state\":\"dim\",\"reason\":" + _PQ(block)
            ElseIf Math.LogicalAnd(queued, b) != 0
                rows += ",\"state\":\"on\""
                If inScene
                    rows += ",\"reason\":\"After the scene\""
                EndIf
            ElseIf inScene
                rows += ",\"reason\":\"After the scene\""
            EndIf
            rows += "}"
        EndIf
        b *= 2
    EndWhile
    String all = rows
    If asWho != ""
        If all != ""
            all += ","
        EndIf
        all += asWho
    EndIf
    Float share = StorageUtil.GetFloatValue(p, "SNBaka.FHU.P.Share", 1.0)
    String much = "How much: all of it"
    If share < 0.3
        much = "How much: a little"
    ElseIf share < 0.9
        much = "How much: half"
    EndIf
    String footer = "{\"id\":\"evshare\",\"kind\":\"button\",\"label\":" + _PQ(much) + ",\"stay\":true}"
    If subj != p
        String how = "How: by itself"
        If StorageUtil.GetStringValue(p, "SNBaka.FHU.P.How", "") == "press"
            how = "How: you press their belly"
        EndIf
        footer += ",{\"id\":\"evhow\",\"kind\":\"button\",\"label\":" + _PQ(how) + ",\"stay\":true}"
    EndIf
    footer += ",{\"id\":\"evgo\",\"kind\":\"button\",\"label\":\"Close and do it\"}"
    String out = "{\"module\":\"fhu\",\"section\":\"main\",\"tab\":\"expel\",\"layout\":\"list\",\"tabs\":" + asTabs
    out += ",\"header\":{\"eyebrow\":\"Fill Her Up - expel\",\"name\":" + _PQ(asName) + ",\"chips\":[" + asChips + "]}"
    out += ",\"items\":[" + all + "]"
    If all == ""
        out += ",\"notice\":{\"title\":\"No one is filled\",\"text\":\"Nobody nearby holds anything.\"}"
    Else
        out += ",\"footer\":[" + footer + "]"
    EndIf
    If afAmt > 0.0
        String chart = _ChartJson(subj)
        If chart != ""
            out += ",\"chart\":" + chart
        EndIf
    EndIf
    Return out + "}"
EndFunction

; S520 (body charts leg 1b): the organs chart. Levels from FHU's pools (vaginal / anal on FHU's max inflation, oral
; on its oral max); DeDService adds the creature colours, the givers' cards and the body shape. An organ past the
; evacuate line offers Evacuate (queued, run on menu close). S537b: every organ that holds something offers it. Draft text (register entry S520). ASCII.
String Function _ChartJson(Actor subj) Global
    Float maxI = _FHUMaxInflation()
    Float maxO = SNBaka_FHUBridge.OralMax()
    If maxI <= 0.0
        Return ""
    EndIf
    If maxO <= 0.0
        maxO = maxI
    EndIf
    Bool male = subj.GetLeveledActorBase().GetSex() == 0
    String body = "female"
    If male
        body = "male"
    EndIf
    Float line = StorageUtil.GetFloatValue(None, "SNBaka.FHU.EvacLine", 50.0) / 100.0
    Int queued = StorageUtil.GetIntValue(subj, "SNBaka.FHU.EvacQ", 0)
    Debug.Trace("[SNBaka][FHU] S537b CHART-EVAC: " + subj.GetDisplayName() + " - Evacuate under every organ that holds something")
    String zones = _ChartZone("stomach", "Stomach", StorageUtil.GetFloatValue(subj, "sr.inflater.cum.oral", 0.0) / maxO, line, "oral", Math.LogicalAnd(queued, 4) != 0)
    If !male
        zones += "," + _ChartZone("womb", "Womb", StorageUtil.GetFloatValue(subj, "sr.inflater.cum.vaginal", 0.0) / maxI, line, "vag", Math.LogicalAnd(queued, 1) != 0)
    EndIf
    zones += "," + _ChartZone("colon", "Colon", StorageUtil.GetFloatValue(subj, "sr.inflater.cum.anal", 0.0) / maxI, line, "anal", Math.LogicalAnd(queued, 2) != 0)
    Float swell = _Fullness(subj) / maxI
    If swell > 1.0
        swell = 1.0
    EndIf
    String spec = "{\"kind\":\"organs\",\"body\":\"" + body + "\",\"caption\":\"how full, and where it went\",\"swell\":" + swell
    spec += ",\"now\":" + DeDService.GetPlaySeconds() + ",\"zones\":[" + zones + "]"
    spec += ",\"note1\":\"{zones}, {m} min ago\",\"noteN\":\"{n} loads - {zones}, last {m} min ago\""
    spec += ",\"palette\":{\"Dragon\":\"#ff7a1a\",\"Spider\":\"#3d8bff\",\"Troll\":\"#f2d22e\",\"Draugr\":\"#a46bff\",\"Chaurus\":\"#3fd65a\",\"Bear\":\"#e0453a\"}}"
    Return DeDService.ChartJson(subj, "fhu", spec)
EndFunction

String Function _ChartZone(String asId, String asLabel, Float afLevel, Float afLine, String asPool, Bool abQueued) Global
    If afLevel < 0.0
        afLevel = 0.0
    ElseIf afLevel > 1.0
        afLevel = 1.0
    EndIf
    String z = "{\"id\":\"" + asId + "\",\"label\":\"" + asLabel + "\",\"level\":" + afLevel + ",\"line\":" + afLine
    If abQueued
        z += ",\"action\":{\"id\":\"evac:" + asPool + "\",\"label\":\"Evacuate\",\"on\":true,\"tip\":\"Queued: on closing the menu\"}"
    ElseIf afLevel > 0.0    ; S537b (the user: a button under each fill tag): any organ that holds something, not only past the line
        z += ",\"action\":{\"id\":\"evac:" + asPool + "\",\"label\":\"Evacuate\"}"
    EndIf
    Return z + "}"
EndFunction

Actor Function _ChartSubject(Actor akTarget) Global
    Actor p = Game.GetPlayer()
    Actor subj = StorageUtil.GetFormValue(p, "SNBaka.FHU.P.Subject", None) as Actor
    If !subj
        subj = akTarget
    EndIf
    If !subj
        subj = p
    EndIf
    Return subj
EndFunction

Int Function _EvacBit(String asPool) Global
    If asPool == "vag"
        Return 1
    ElseIf asPool == "anal"
        Return 2
    ElseIf asPool == "oral"
        Return 4
    EndIf
    Return 0
EndFunction

; A second press takes the evacuation back off the queue. FHU-EVAC: the chart's button and the Expel page's rows are the
; same pick ids, so one queue; an organ that cannot run is not queued (the reason is logged, the page shows it).
Function _ToggleEvac(Actor subj, String asPool) Global
    Int bit = _EvacBit(asPool)
    If !subj || bit == 0
        Return
    EndIf
    Int q = StorageUtil.GetIntValue(subj, "SNBaka.FHU.EvacQ", 0)
    If Math.LogicalAnd(q, bit) != 0
        q -= bit
    Else
        String block = _EvacBlock(subj, bit)
        If block != ""
            Debug.Trace("[SNBaka][FHU] FHU-EVAC request: " + subj.GetDisplayName() + " " + asPool + " not queued - " + block)
            Return
        EndIf
        q += bit
        StorageUtil.UnsetStringValue(subj, "SNBaka.FHU.EvacWhy")    ; the menu's: share and how come from the page when it runs
    EndIf
    If q == 0
        StorageUtil.UnsetIntValue(subj, "SNBaka.FHU.EvacQ")
        StorageUtil.FormListRemove(None, "SNBaka.FHU.EvacQ", subj, True)
    Else
        StorageUtil.SetIntValue(subj, "SNBaka.FHU.EvacQ", q)
        StorageUtil.FormListAdd(None, "SNBaka.FHU.EvacQ", subj, False)
    EndIf
    Debug.Trace("[SNBaka][FHU] evacuate " + asPool + " for " + subj.GetDisplayName() + ": queue mask now " + q + " (S520)")
EndFunction

; S521b: True once FHU runs no job on the actor. FHU drops a job for someone it is animating, and S523 cues an expel
; when its job starts - so a dropped one would be told as if it happened, and would silence the next real one.
Bool Function _WaitFHUFree(Actor a, Float afMax) Global
    Float waited = 0.0
    While SNBaka_FHUBridge.IsAnimating(a)
        If waited >= afMax
            Return False
        EndIf
        Utility.Wait(1.0)
        waited += 1.0
    EndWhile
    Return True
EndFunction

; ---- FHU-EVAC (evacuation legs 1 and 2, docs/specs/fhu-evacuation-design.md): one request for everything ----
; The chart's Evacuate, the Expel page, LetItOut and PressBelly all queue here (SNBaka.FHU.EvacQ: the organ bits per
; person; 1 womb, 2 bowels, 4 stomach). The queue runs when the menu closes, or at once for the actions. Someone in a sex
; scene waits for its end (10 min at most; the poll looks every 20 s). Downed or bound: FHU's quiet way (no animation, no
; hold, so nobody stands up). Each organ waits until FHU is free with them. FHU's call goes through QueueJob (the futa
; wrap). asWhy only picks the cue: own (they let it out), pressed (akBy pressed their belly), menu (the page's "by itself"
; for someone else). Draft texts: register entries 201 - 203.
String Function _EvacKey(Int aiBit) Global
    If aiBit == 1
        Return "sr.inflater.cum.vaginal"
    ElseIf aiBit == 2
        Return "sr.inflater.cum.anal"
    EndIf
    Return "sr.inflater.cum.oral"
EndFunction

; "" = this organ may run now or after the scene; else why not (shown on the page, logged).
String Function _EvacBlock(Actor a, Int aiBit) Global
    If !a
        Return "Empty"
    EndIf
    If aiBit == 1 && _PlainMan(a)
        Return "Empty"    ; a plain man has no womb
    EndIf
    If StorageUtil.GetFloatValue(a, _EvacKey(aiBit), 0.0) <= 0.001
        Return "Empty"
    EndIf
    If a.IsInCombat()
        Return "Not in a fight"
    EndIf
    If aiBit == 4
        If SNBaka_FHUBridge.GagState(a) == 2
            Return "Gagged"
        EndIf
    Else
        Int plug = SNBaka_FHUBridge.PlugState(a)
        If plug == 3 || plug == aiBit
            Return "Plugged"
        EndIf
    EndIf
    Return ""
EndFunction

Bool Function _InSexSceneFHU(Actor a) Global
    If !a
        Return False
    EndIf
    Faction slFac = SkyrimNet_BakaSL.AnimFaction()
    If slFac && a.GetFactionRank(slFac) >= 0
        Return True
    EndIf
    If Game.GetModByName("OStim.esp") != 255
        Faction osFac = Game.GetFormFromFile(0x000ECA, "OStim.esp") as Faction
        If osFac && a.GetFactionRank(osFac) >= 0
            Return True
        EndIf
    EndIf
    Return False
EndFunction

Bool Function _EvacQuiet(Actor a) Global
    Return a.IsBleedingOut() || DeDService.IsDowned(a) || DeDService.IsRestrained(a) || StorageUtil.GetIntValue(a, "SNBaka.OnGround", 0) == 1
EndFunction

; The one request. aiOrgans: bits 1 womb, 2 bowels, 4 stomach. afShare: 0.25 / 0.5 / 1.0 of what each organ holds when
; it runs. "" = queued; else the reason nothing was queued.
String Function RequestExpel(Actor akWho, Int aiOrgans, Float afShare, String asWhy, Actor akBy, Bool abRunNow) Global
    If !akWho || !Installed() || !SNBaka_FHUBridge.Ready()
        Debug.Trace("[SNBaka][FHU] FHU-EVAC request refused: Fill Her Up not ready")
        Return "Fill Her Up is not ready"
    EndIf
    Int ok = 0
    String why = ""
    Int b = 1
    While b <= 4
        If Math.LogicalAnd(aiOrgans, b) != 0
            String r = _EvacBlock(akWho, b)
            If r == ""
                ok += b
            Else
                why = r
            EndIf
        EndIf
        b *= 2
    EndWhile
    String sBy = "-"
    If akBy
        sBy = akBy.GetDisplayName()
    EndIf
    If ok == 0
        If why == ""
            why = "Empty"
        EndIf
        Debug.Trace("[SNBaka][FHU] FHU-EVAC request refused: " + akWho.GetDisplayName() + " organs " + aiOrgans + " - " + why + " (why " + asWhy + ", by " + sBy + ")")
        Return why
    EndIf
    StorageUtil.SetIntValue(akWho, "SNBaka.FHU.EvacQ", Math.LogicalOr(StorageUtil.GetIntValue(akWho, "SNBaka.FHU.EvacQ", 0), ok))
    StorageUtil.FormListAdd(None, "SNBaka.FHU.EvacQ", akWho, False)
    StorageUtil.SetFloatValue(akWho, "SNBaka.FHU.EvacShare", afShare)
    StorageUtil.SetStringValue(akWho, "SNBaka.FHU.EvacWhy", asWhy)
    StorageUtil.SetFormValue(akWho, "SNBaka.FHU.EvacBy", akBy)
    Debug.Trace("[SNBaka][FHU] FHU-EVAC request: " + akWho.GetDisplayName() + " organs " + ok + " of " + aiOrgans + ", share " + afShare + ", why " + asWhy + ", by " + sBy + ", run now " + abRunNow)
    If abRunNow
        _RunEvacQueue()
    EndIf
    Return ""
EndFunction

; Runs once the panel closes (and at once for the actions).
Function _RunEvacQueue() Global
    Int n = StorageUtil.FormListCount(None, "SNBaka.FHU.EvacQ")
    If n == 0
        Return
    EndIf
    Form[] qs = StorageUtil.FormListToArray(None, "SNBaka.FHU.EvacQ")
    StorageUtil.FormListClear(None, "SNBaka.FHU.EvacQ")
    If !SNBaka_FHUBridge.Ready()
        Debug.Trace("[SNBaka][FHU] evacuate: FHU not ready - " + n + " queued dropped (S520)")
        Int k = 0
        While k < qs.Length
            If qs[k]
                _EvacForget(qs[k] as Actor)
            EndIf
            k += 1
        EndWhile
        Return
    EndIf
    Int i = 0
    While i < qs.Length
        Actor a = qs[i] as Actor
        If a
            If a.IsDead() || StorageUtil.GetIntValue(a, "SNBaka.FHU.EvacQ", 0) == 0
                _EvacForget(a)
            ElseIf _InSexSceneFHU(a)
                If StorageUtil.GetFloatValue(a, "SNBaka.FHU.EvacUntil", 0.0) <= 0.0
                    StorageUtil.SetFloatValue(a, "SNBaka.FHU.EvacUntil", _FHUNow() + 600.0)
                    If StorageUtil.GetStringValue(a, "SNBaka.FHU.EvacWhy", "") == ""
                        Debug.Notification(a.GetDisplayName() + " has to wait: the scene comes first.")
                    EndIf
                EndIf
                StorageUtil.FormListAdd(None, "SNBaka.FHU.EvacWait", a, False)
                Debug.Trace("[SNBaka][FHU] FHU-EVAC: " + a.GetDisplayName() + " is in a sex scene - waits for its end (10 min at most)")
            Else
                _EvacRun(a)
            EndIf
        EndIf
        i += 1
    EndWhile
EndFunction

; The poll (every 20 s): whoever waited for a scene's end runs now; after 10 minutes the wait is given up.
Function RunEvacWaiting() Global
    Int n = StorageUtil.FormListCount(None, "SNBaka.FHU.EvacWait")
    If n == 0
        Return
    EndIf
    Form[] ws = StorageUtil.FormListToArray(None, "SNBaka.FHU.EvacWait")
    Int i = 0
    While i < ws.Length
        Actor a = ws[i] as Actor
        If !a || a.IsDead()
            StorageUtil.FormListRemove(None, "SNBaka.FHU.EvacWait", ws[i], True)
            _EvacForget(a)
        ElseIf !_InSexSceneFHU(a)
            StorageUtil.FormListRemove(None, "SNBaka.FHU.EvacWait", a, True)
            Debug.Trace("[SNBaka][FHU] FHU-EVAC: " + a.GetDisplayName() + "'s scene is over - the expel runs now")
            _EvacRun(a)
        ElseIf _FHUNow() > StorageUtil.GetFloatValue(a, "SNBaka.FHU.EvacUntil", 0.0)
            StorageUtil.FormListRemove(None, "SNBaka.FHU.EvacWait", a, True)
            Debug.Trace("[SNBaka][FHU] FHU-EVAC: " + a.GetDisplayName() + " still in a scene after 10 min - the expel is given up")
            _EvacForget(a)
        EndIf
        i += 1
    EndWhile
EndFunction

; A new game or a load: nothing queued before survives (the design's "emptied on load").
Function EvacReset() Global
    Form[] qs = StorageUtil.FormListToArray(None, "SNBaka.FHU.EvacQ")
    Int i = 0
    While qs && i < qs.Length
        _EvacForget(qs[i] as Actor)
        i += 1
    EndWhile
    qs = StorageUtil.FormListToArray(None, "SNBaka.FHU.EvacWait")
    i = 0
    While qs && i < qs.Length
        _EvacForget(qs[i] as Actor)
        i += 1
    EndWhile
    StorageUtil.FormListClear(None, "SNBaka.FHU.EvacQ")
    StorageUtil.FormListClear(None, "SNBaka.FHU.EvacWait")
EndFunction

Function _EvacForget(Actor a) Global
    If !a
        Return
    EndIf
    StorageUtil.UnsetIntValue(a, "SNBaka.FHU.EvacQ")
    StorageUtil.UnsetFloatValue(a, "SNBaka.FHU.EvacShare")
    StorageUtil.UnsetStringValue(a, "SNBaka.FHU.EvacWhy")
    StorageUtil.UnsetFormValue(a, "SNBaka.FHU.EvacBy")
    StorageUtil.UnsetFloatValue(a, "SNBaka.FHU.EvacUntil")
EndFunction

; One person's queued organs, womb, bowels, stomach, one after the other. The situation is read again here.
Function _EvacRun(Actor a) Global
    Int q = StorageUtil.GetIntValue(a, "SNBaka.FHU.EvacQ", 0)
    String why = StorageUtil.GetStringValue(a, "SNBaka.FHU.EvacWhy", "")
    Float share = StorageUtil.GetFloatValue(a, "SNBaka.FHU.EvacShare", 1.0)
    Actor by = StorageUtil.GetFormValue(a, "SNBaka.FHU.EvacBy", None) as Actor
    Bool fromMenu = why == ""
    If fromMenu
        ; the menu's request: how much and how from the Expel page (the chart's button uses the same)
        Actor p = Game.GetPlayer()
        share = StorageUtil.GetFloatValue(p, "SNBaka.FHU.P.Share", 1.0)
        why = "menu"
        If a == p
            why = "own"
        ElseIf StorageUtil.GetStringValue(p, "SNBaka.FHU.P.How", "") == "press"
            why = "pressed"
            by = p
        EndIf
    EndIf
    _EvacForget(a)
    If share <= 0.0 || share > 1.0
        share = 1.0
    EndIf
    Int animate = 1
    If _EvacQuiet(a)
        animate = -1
    EndIf
    ; S538 (deep dive: FHU plays its leak idle only when the person is in no scene, not sitting, not mounted, not in combat;
    ; companions stood in stalled NPC small talk, so every follower leak since 12/18 was refused and showed nothing).
    ; DeDService stops a companion's ambient small-talk scene (never a story, guild, DLC or main quest scene). If FHU would
    ; still refuse the idle, the leak runs silent so its drip shows instead of nothing.
    Int verdict = 0
    If a != Game.GetPlayer()
        verdict = DeDService.FreeForDeD(a, "FHU evacuation")
        If verdict == 1
            Utility.Wait(0.5)
        EndIf
    EndIf
    Bool sceneNow = a.GetCurrentScene() != None
    Int sit = a.GetSitState()
    Bool fight = a.IsInCombat()
    Bool loaded = a.Is3DLoaded()
    If animate == 1 && (sceneNow || sit != 0 || fight || a.IsOnMount())
        animate = -1
    EndIf
    Debug.Trace("[SNBaka][FHU] S538 EVAC-STATE: " + a.GetDisplayName() + " scene " + sceneNow + " (verdict " + verdict + "), sit " + sit + ", combat " + fight + ", 3D " + loaded + " -> animate " + animate)
    Bool first = True
    Int b = 1
    While b <= 4
        If Math.LogicalAnd(q, b) != 0
            Int orifice = 1
            If b == 2
                orifice = 2
            ElseIf b == 4
                orifice = 3
            EndIf
            String block = _EvacBlock(a, b)
            If block != ""
                Debug.Trace("[SNBaka][FHU] FHU-EVAC: " + a.GetDisplayName() + " pool " + b + " not run - " + block)
                If fromMenu && block == "Plugged"
                    Debug.Notification("Nothing came out: " + a.GetDisplayName() + " is plugged.")
                EndIf
            Else
                If !first
                    Utility.Wait(3.0)    ; the job before this one has started by then
                EndIf
                If !_WaitFHUFree(a, 60.0)    ; FHU runs one job per person and drops a second
                    Debug.Trace("[SNBaka][FHU] FHU-EVAC: " + a.GetDisplayName() + " pool " + b + " not run - FHU still busy with them after 60 s")
                Else
                    Float cur = StorageUtil.GetFloatValue(a, _EvacKey(b), 0.0)
                    Float amount = cur * share
                    If share >= 0.999
                        amount = cur
                    EndIf
                    If amount > 0.001
                        _ExpelNote(a, orifice, why, by)
                        Int slot = SNBaka_FHUBridge.QueueJob(a, False, b, amount, 6.0, "", animate)
                        SNBaka_FHUBridge.RunQueue()
                        If slot < 0
                            _ExpelNoteClear(a, orifice)
                            StorageUtil.UnsetFloatValue(None, "SNBaka.FHU.ExpelPend." + orifice + "." + a.GetFormID())
                            Debug.Trace("[SNBaka][FHU] FHU-EVAC: " + a.GetDisplayName() + " pool " + b + " not run - no free FHU slot")
                        Else
                            first = False
                            Debug.Trace("[SNBaka][FHU] FHU-EVAC: " + a.GetDisplayName() + " pool " + b + " amount " + amount + " of " + cur + " (why " + why + ", animate " + animate + ") -> FHU deflate slot " + slot)
                        EndIf
                    EndIf
                EndIf
            EndIf
        EndIf
        b *= 2
    EndWhile
EndFunction

Function _ExpelNote(Actor a, Int aiOrifice, String asWhy, Actor akBy) Global
    StorageUtil.SetStringValue(a, "SNBaka.FHU.ExpelWhy." + aiOrifice, asWhy)
    StorageUtil.SetFormValue(a, "SNBaka.FHU.ExpelBy." + aiOrifice, akBy)
    StorageUtil.SetFloatValue(a, "SNBaka.FHU.ExpelWhyRT." + aiOrifice, _FHUNow())
EndFunction

Function _ExpelNoteClear(Actor a, Int aiOrifice) Global
    StorageUtil.UnsetStringValue(a, "SNBaka.FHU.ExpelWhy." + aiOrifice)
    StorageUtil.UnsetFormValue(a, "SNBaka.FHU.ExpelBy." + aiOrifice)
    StorageUtil.UnsetFloatValue(a, "SNBaka.FHU.ExpelWhyRT." + aiOrifice)
EndFunction

; ---- FHU-EVAC leg 2: the SkyrimNet actions LetItOut and PressBelly (run on DeD_FHUHost) ----
; An organ past "Evacuate From" (the chart's line) that may run: its bits, 0 = none. aiAllowed limits the organs.
Int Function _EvacUrgent(Actor a, Int aiAllowed) Global
    Float maxI = _FHUMaxInflation()
    Float maxO = SNBaka_FHUBridge.OralMax()
    If maxI <= 0.0
        Return 0
    EndIf
    If maxO <= 0.0
        maxO = maxI
    EndIf
    Float line = StorageUtil.GetFloatValue(None, "SNBaka.FHU.EvacLine", 50.0) / 100.0
    Int m = 0
    Int b = 1
    While b <= 4
        If Math.LogicalAnd(aiAllowed, b) != 0
            Float mx = maxI
            If b == 4
                mx = maxO
            EndIf
            If StorageUtil.GetFloatValue(a, _EvacKey(b), 0.0) / mx >= line && _EvacBlock(a, b) == ""
                m += b
            EndIf
        EndIf
        b *= 2
    EndWhile
    Return m
EndFunction

Bool Function _AnyFilled() Global
    Form fhq = Game.GetFormFromFile(0x000D63, "sr_FillHerUp.esp")
    Return fhq && StorageUtil.FormListCount(fhq, "sr.inflater.Actors") > 0
EndFunction

Bool Function _CanAct(Actor a) Global
    Return a && !a.IsDead() && !a.IsChild() && !a.IsInCombat() && !_InSexSceneFHU(a) && !SNBaka_FHUBridge.IsCreature(a)
EndFunction

; AI Evacuation: 0 Off, 1 Their own only, 2 Also pressing others (default, Q2 recommended).
Int Function AIEvacMode() Global
    Return StorageUtil.GetIntValue(None, "SNBaka.FHU.AIEvac", 2)
EndFunction

Bool Function LetItOutEligible(Actor akActor) Global
    If !Installed() || !_AnyFilled()    ; the free check first: this runs often
        Return False
    EndIf
    If AIEvacMode() == 0 || !akActor || akActor == Game.GetPlayer() || !_CanAct(akActor)
        Return False
    EndIf
    If _FHUNow() < StorageUtil.GetFloatValue(akActor, "SNBaka.FHU.EvacNext", 0.0) || SNBaka_FHUBridge.IsAnimating(akActor)
        Return False
    EndIf
    Return _EvacUrgent(akActor, 7) != 0
EndFunction

Int Function _WhereBits(String asWhere) Global
    String w = _ETrim(asWhere)
    If w == "womb" || w == "vagina" || w == "vaginal" || w == "pussy"
        Return 1
    ElseIf w == "bowels" || w == "anal" || w == "ass" || w == "butt"
        Return 2
    ElseIf w == "stomach" || w == "mouth" || w == "oral" || w == "throat"
        Return 4
    EndIf
    Return 7
EndFunction

Float Function _MuchShare(String asMuch) Global
    String m = _ETrim(asMuch)
    If m == "a little" || m == "little" || m == "some"
        Return 0.25
    ElseIf m == "half"
        Return 0.5
    EndIf
    Return 1.0
EndFunction

; Trims spaces (rule 9: LLM text is trimmed before an exact match).
String Function _ETrim(String s) Global
    Int n = StringUtil.GetLength(s)
    Int a = 0
    While a < n && (StringUtil.GetNthChar(s, a) == " " || StringUtil.GetNthChar(s, a) == "\"")
        a += 1
    EndWhile
    Int z = n - 1
    While z >= a && (StringUtil.GetNthChar(s, z) == " " || StringUtil.GetNthChar(s, z) == "\"" || StringUtil.GetNthChar(s, z) == ".")
        z -= 1
    EndWhile
    If z < a
        Return ""
    EndIf
    Return StringUtil.Substring(s, a, z - a + 1)
EndFunction

Function LetItOutRun(Actor akSpeaker, String asWhere, String asMuch) Global
    If !LetItOutEligible(akSpeaker)
        Debug.Trace("[SNBaka][FHU] FHU-EVAC LetItOut REFUSE [not eligible]: " + akSpeaker)
        Return
    EndIf
    Int want = _WhereBits(asWhere)
    Int organs = _EvacUrgent(akSpeaker, want)
    If organs == 0
        organs = _EvacUrgent(akSpeaker, 7)    ; asked for an organ that is not urgent: the urgent ones
    EndIf
    StorageUtil.SetFloatValue(akSpeaker, "SNBaka.FHU.EvacNext", _FHUNow() + StorageUtil.GetFloatValue(None, "SNBaka.FHU.EvacWait", 120.0))
    String r = RequestExpel(akSpeaker, organs, _MuchShare(asMuch), "own", None, True)
    Debug.Trace("[SNBaka][FHU] FHU-EVAC LetItOut: " + akSpeaker.GetDisplayName() + " where '" + asWhere + "' much '" + asMuch + "' -> organs " + organs + " result '" + r + "'")
EndFunction

; Someone near akActor (about 3 steps) whose womb or bowels are past the line, not the player unless asked, the per-target wait over.
Actor Function _PressCandidate(Actor akActor, Actor akWanted) Global
    Form fhq = Game.GetFormFromFile(0x000D63, "sr_FillHerUp.esp")
    If !fhq
        Return None
    EndIf
    Int n = StorageUtil.FormListCount(fhq, "sr.inflater.Actors")
    Int i = 0
    While i < n
        Actor t = StorageUtil.FormListGet(fhq, "sr.inflater.Actors", i) as Actor
        If t && t != akActor && (!akWanted || t == akWanted) && t.Is3DLoaded() && akActor.GetDistance(t) <= 300.0 \
            && !t.IsDead() && !t.IsChild() && !SNBaka_FHUBridge.IsCreature(t) && !t.IsInCombat() && !_InSexSceneFHU(t) \
            && _FHUNow() >= StorageUtil.GetFloatValue(t, "SNBaka.FHU.PressNext", 0.0) && _EvacUrgent(t, 3) != 0
            Return t
        EndIf
        i += 1
    EndWhile
    Return None
EndFunction

Bool Function PressBellyEligible(Actor akActor) Global
    If !Installed() || !_AnyFilled()    ; the free check first
        Return False
    EndIf
    If AIEvacMode() != 2 || !akActor || akActor == Game.GetPlayer() || !_CanAct(akActor) || _EvacQuiet(akActor)
        Return False
    EndIf
    Actor t = _PressCandidate(akActor, None)
    If !t
        Return False
    EndIf
    If t == Game.GetPlayer() && DeD_ModuleHost.PlayerTargetPolicy() == 0 && !DeD_ModuleHost.PlayerHelpless()
        Return _PressCandidateNotPlayer(akActor)
    EndIf
    Return True
EndFunction

Bool Function _PressCandidateNotPlayer(Actor akActor) Global
    Form fhq = Game.GetFormFromFile(0x000D63, "sr_FillHerUp.esp")
    Int n = StorageUtil.FormListCount(fhq, "sr.inflater.Actors")
    Int i = 0
    While i < n
        Actor t = StorageUtil.FormListGet(fhq, "sr.inflater.Actors", i) as Actor
        If t && t != Game.GetPlayer() && _PressCandidate(akActor, t) == t
            Return True
        EndIf
        i += 1
    EndWhile
    Return False
EndFunction

Function PressBellyRun(Actor akSpeaker, Actor akTarget, String asHow) Global
    If !PressBellyEligible(akSpeaker) || !akTarget
        Debug.Trace("[SNBaka][FHU] FHU-EVAC PressBelly REFUSE [not eligible]: " + akSpeaker + " on " + akTarget)
        Return
    EndIf
    If _PressCandidate(akSpeaker, akTarget) != akTarget
        Debug.Trace("[SNBaka][FHU] FHU-EVAC PressBelly REFUSE [target not near, not filled past the line, or waiting]: " + akSpeaker.GetDisplayName() + " on " + akTarget.GetDisplayName())
        Return
    EndIf
    Actor p = Game.GetPlayer()
    If akTarget == p
        Bool ok = DeDService.DirectorDirected(akSpeaker) || DeD_ModuleHost.PlayerHelpless()
        If !ok
            Int pol = DeD_ModuleHost.PlayerTargetPolicy()
            If pol == 1
                ok = True
            ElseIf pol == 2
                ok = DeD_ModuleHost.PlayerConsent(akSpeaker, "press on # swollen belly", "fhu.pressbelly")
            EndIf
        EndIf
        If !ok
            Debug.Trace("[SNBaka][FHU] FHU-EVAC PressBelly REFUSE [player consent]: " + akSpeaker.GetDisplayName())
            Return
        EndIf
    EndIf
    Float share = 0.5
    If _ETrim(asHow) == "firmly"
        share = 1.0
    EndIf
    StorageUtil.SetFloatValue(akTarget, "SNBaka.FHU.PressNext", _FHUNow() + 300.0)
    akSpeaker.SetLookAt(akTarget, False)    ; the short gesture of the first version: they turn to the one they press
    String r = RequestExpel(akTarget, _EvacUrgent(akTarget, 3), share, "pressed", akSpeaker, True)
    akSpeaker.ClearLookAt()
    Debug.Trace("[SNBaka][FHU] FHU-EVAC PressBelly: " + akSpeaker.GetDisplayName() + " presses " + akTarget.GetDisplayName() + " " + asHow + " -> result '" + r + "'")
EndFunction

String Function _PanelSettingsJson() Global
    DeD_FHUHost h = _PanelHost()
    If !h
        Return "{\"module\":\"fhu\",\"section\":\"settings\",\"settings\":[]}"
    EndIf
    String out = "{\"module\":\"fhu\",\"section\":\"settings\",\"settings\":[{\"group\":\"Fill Her Up Awareness\",\"settings\":["
    out += "{\"key\":\"aware\",\"type\":\"toggle\",\"label\":\"Module Toggle - Fill Her Up Awareness\",\"desc\":\"Enable/disable cues and reactions for Fill Her Up Baka\",\"value\":" + _PB(h.bFHUInflationEnabled) + "}"
    out += ",{\"key\":\"narr\",\"type\":\"toggle\",\"label\":\"Follow-up Prompt\",\"value\":" + _PB(h.bFHUInflateNarration) + "}"
    out += ",{\"key\":\"ambnarr\",\"type\":\"toggle\",\"label\":\"Ambient Narration\",\"value\":" + _PB(h.bFHUAmbientNarration) + "}"
    out += ",{\"key\":\"notice\",\"type\":\"slider\",\"label\":\"Noticeable Band\",\"value\":" + h.iFHUAmbientNoticeBand + ",\"min\":5,\"max\":95,\"step\":5,\"unit\":\"%\"}"
    out += ",{\"key\":\"heavy\",\"type\":\"slider\",\"label\":\"Heavy Band\",\"value\":" + h.iFHUAmbientHeavyBand + ",\"min\":10,\"max\":100,\"step\":5,\"unit\":\"%\"}"
    out += ",{\"key\":\"ostimdrive\",\"type\":\"toggle\",\"label\":\"DeD Drives FHU From OStim\",\"desc\":\"OStim climaxes fill FHU through DeD (turn off if another bridge already does it)\",\"value\":" + _PB(StorageUtil.GetIntValue(None, "SNBaka.FHU.OStimDrive", 1) == 1) + "}"
    ; FHU-RECV (ruling 5: on by default). Help text DRAFT, register entry 200.
    out += ",{\"key\":\"onlyrecv\",\"type\":\"toggle\",\"label\":\"Fill Only Receivers\",\"desc\":\"In SexLab P+ scenes only those who take the load are filled (off = Fill Her Up decides)\",\"value\":" + _PB(StorageUtil.GetIntValue(None, "SNBaka.FHU.OnlyReceivers", 1) == 1) + "}"
    out += ",{\"key\":\"sizemid\",\"type\":\"slider\",\"label\":\"Medium Fill From\",\"value\":" + (StorageUtil.GetFloatValue(None, "SNBaka.FHU.SizeMid", 25.0) as Int) + ",\"min\":5,\"max\":90,\"step\":5,\"unit\":\"%\"}"
    out += ",{\"key\":\"sizelarge\",\"type\":\"slider\",\"label\":\"Large Fill From\",\"value\":" + (StorageUtil.GetFloatValue(None, "SNBaka.FHU.SizeLarge", 50.0) as Int) + ",\"min\":10,\"max\":100,\"step\":5,\"unit\":\"%\"}"
    out += ",{\"key\":\"evacline\",\"type\":\"slider\",\"label\":\"Evacuate From\",\"desc\":\"From how full an organ is urgent: people may let it out by themselves\",\"value\":" + (StorageUtil.GetFloatValue(None, "SNBaka.FHU.EvacLine", 50.0) as Int) + ",\"min\":10,\"max\":100,\"step\":5,\"unit\":\"%\"}"
    ; FHU-EVAC leg 2 (Q2: default "Also pressing others"). Draft text: register entry 203.
    out += ",{\"key\":\"aievac\",\"type\":\"choice\",\"label\":\"AI Evacuation\",\"desc\":\"What people may do by themselves. Their own only: let it out when it is too much. Also pressing others: help someone, or make them.\",\"value\":\"" + AIEvacMode() + "\",\"options\":[{\"value\":\"0\",\"label\":\"Off\"},{\"value\":\"1\",\"label\":\"Their own only\"},{\"value\":\"2\",\"label\":\"Also pressing others\"}]}"
    out += ",{\"key\":\"evacwait\",\"type\":\"slider\",\"label\":\"Wait Between\",\"desc\":\"How long someone waits before letting it out again on their own.\",\"value\":" + (StorageUtil.GetFloatValue(None, "SNBaka.FHU.EvacWait", 120.0) as Int) + ",\"min\":30,\"max\":600,\"step\":30,\"unit\":\"s\"}"
    out += ",{\"key\":\"cadence\",\"type\":\"slider\",\"label\":\"Ambient Cue Interval\",\"value\":" + (StorageUtil.GetFloatValue(None, "SNBaka.FHUAmbientCadence", 300.0) as Int) + ",\"min\":60,\"max\":900,\"step\":15,\"unit\":\"s\"}"
    out += "]}]}"
    Return out
EndFunction

; asValue is the raw JSON value from the page: true / false / 35. Same writes as the MCM page.
Function _PanelSetting(String asKey, String asValue) Global
    DeD_FHUHost h = _PanelHost()
    Bool ok = h != None
    If ok
        If asKey == "aware"
            h.bFHUInflationEnabled = asValue == "true"
            h.Setup()   ; re-arms or disarms the level poll right now (the MCM's call); FHU-RECV: holds or releases
        ElseIf asKey == "narr"
            h.bFHUInflateNarration = asValue == "true"
        ElseIf asKey == "ambnarr"
            h.bFHUAmbientNarration = asValue == "true"
        ElseIf asKey == "notice"
            h.iFHUAmbientNoticeBand = asValue as Int
        ElseIf asKey == "heavy"
            h.iFHUAmbientHeavyBand = asValue as Int
        ElseIf asKey == "cadence"
            StorageUtil.SetFloatValue(None, "SNBaka.FHUAmbientCadence", asValue as Float)
        ElseIf asKey == "ostimdrive"
            StorageUtil.SetIntValue(None, "SNBaka.FHU.OStimDrive", (asValue == "true") as Int)
        ElseIf asKey == "onlyrecv"
            StorageUtil.SetIntValue(None, "SNBaka.FHU.OnlyReceivers", (asValue == "true") as Int)    ; FHU-RECV
            ReceiversApply(h, "Fill Only Receivers set to " + asValue)
        ElseIf asKey == "sizemid"
            StorageUtil.SetFloatValue(None, "SNBaka.FHU.SizeMid", asValue as Float)
        ElseIf asKey == "sizelarge"
            StorageUtil.SetFloatValue(None, "SNBaka.FHU.SizeLarge", asValue as Float)
        ElseIf asKey == "evacline"
            StorageUtil.SetFloatValue(None, "SNBaka.FHU.EvacLine", asValue as Float)    ; S520
        ElseIf asKey == "aievac"
            String aiv = _ETrim(asValue)    ; a choice comes as "1" (quotes trimmed)
            StorageUtil.SetIntValue(None, "SNBaka.FHU.AIEvac", aiv as Int)    ; FHU-EVAC
        ElseIf asKey == "evacwait"
            StorageUtil.SetFloatValue(None, "SNBaka.FHU.EvacWait", asValue as Float)    ; FHU-EVAC
        Else
            ok = False
        EndIf
    EndIf
    String val = asValue
    If val == ""
        val = "null"
    EndIf
    Debug.Trace("[SNBaka][FHU][PANEL] setting " + asKey + " = " + asValue + " ok=" + ok)
    DeDService.PanelSettingResult("fhu", "{\"key\":" + _PQ(asKey) + ",\"value\":" + val + ",\"ok\":" + _PB(ok) + "}")
EndFunction

; S367: every SkyrimNet cue of this module goes through here. The self-test's quiet mode (DeD.Test.Quiet) captures it
; ("type|text" in DeD.Test.Emitted) instead of sending it, so a test run never reaches the AI.
; S408 (user ruling): OStimNet purges all dialogue about 2-3 s after a climax, then voices its own climax line, so a fill
; cue sent at once was dropped. In an OStim scene the cue goes out FillCueDelay() later, from the host's mod event handler
; (a wait in here would hold the level poll before its caches are written, and the next poll would fire the cue again).
Float Function FillCueDelay() Global
    Return 8.0
EndFunction

Function _EmitFill(String asType, String asDesc, Actor akA) Global
    Faction of = None
    If Game.IsPluginInstalled("OStim.esp")
        of = Game.GetFormFromFile(0x000ECA, "OStim.esp") as Faction
    EndIf
    If of && akA && akA.IsInFaction(of)
        Int h = ModEvent.Create("SNBaka_FHUCueLater")
        If h
            ModEvent.PushString(h, asType)
            ModEvent.PushString(h, asDesc)
            ModEvent.PushForm(h, akA)
            If ModEvent.Send(h)
                Debug.Trace("[SNBaka] FHU cue " + asType + " for " + akA.GetDisplayName() + ": in an OStim scene, sent in " + FillCueDelay() + " s (S408)")
                Return
            EndIf
        EndIf
        Debug.Trace("[SNBaka] FHU cue " + asType + ": the delay event could not be sent, sending the cue now (S408)")
    EndIf
    _Emit(asType, asDesc, akA, None)
EndFunction

; Runs on the host's mod event stack.
Function HandleFHUCueLater(DeD_FHUHost akHost, String asType, String asDesc, Form akForm) Global
    Actor a = akForm as Actor
    If !a
        Return
    EndIf
    Utility.Wait(FillCueDelay())
    If !akHost.bEnabled || !akHost.bFHUInflationEnabled || a.IsDead() || !a.Is3DLoaded()
        Debug.Trace("[SNBaka] FHU cue " + asType + " dropped after the wait: switched off, dead or not loaded (S408)")
        Return
    EndIf
    Debug.Trace("[SNBaka] FHU cue " + asType + " for " + a.GetDisplayName() + " sent after the wait (S408)")
    _Emit(asType, asDesc, a, None)
EndFunction

Function _Emit(String asType, String asDesc, Actor akA, Actor akB) Global
    If StorageUtil.GetIntValue(None, "DeD.Test.Quiet", 0) == 1
        StorageUtil.StringListAdd(None, "DeD.Test.Emitted", asType + "|" + asDesc, True)
        Debug.Trace("[DeD.Test] captured " + asType + ": " + asDesc)
        Return
    EndIf
    SkyrimNetApi.RegisterEvent(asType, asDesc, akA, akB)
EndFunction

; S468: the orifice resolution of HandleOStimOrgasm on one scene. FHU-RECV: one receiver per organ - the code is
; (vaginal receiver + 1) + (anal receiver + 1) x 32 + (oral receiver + 1) x 1024, a 0 part = none; -1 = none at all.
Int Function _ResolveOStimFill(String asSceneID, Int iCummerIndex, Int aiActors) Global
    ; (moved from HandleOStimOrgasm) orifice resolution (the 0.18 chain): the cummer is the actor of vaginalsex / analsex, the target of blowjob /
    ; deepthroat (OStim action files: "the one with the penis").
    Int iVagIndex = OMetadata.FindActionForActor(asSceneID, iCummerIndex, "vaginalsex")
    Int iAnalIndex = OMetadata.FindActionForActor(asSceneID, iCummerIndex, "analsex")
    Int iOralIndex = OMetadata.FindActionForTarget(asSceneID, iCummerIndex, "blowjob")
    If iOralIndex == -1
        iOralIndex = OMetadata.FindActionForTarget(asSceneID, iCummerIndex, "deepthroat")
    EndIf
    Int v = -1
    Int a = -1
    Int o = -1
    If iVagIndex != -1
        v = OMetadata.GetActionTarget(asSceneID, iVagIndex)
    EndIf
    If iAnalIndex != -1
        a = OMetadata.GetActionTarget(asSceneID, iAnalIndex)
    EndIf
    If iOralIndex != -1
        o = OMetadata.GetActionActor(asSceneID, iOralIndex)
    EndIf
    If v >= aiActors || v > 30 || v == iCummerIndex
        v = -1
    EndIf
    If a >= aiActors || a > 30 || a == iCummerIndex
        a = -1
    EndIf
    If o >= aiActors || o > 30 || o == iCummerIndex
        o = -1
    EndIf
    If v < 0 && a < 0 && o < 0
        Return -1
    EndIf
    Return (v + 1) + (a + 1) * 32 + (o + 1) * 1024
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
