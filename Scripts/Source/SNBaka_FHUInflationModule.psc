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
            ; F1: all four caches, every pass
            StorageUtil.SetFloatValue(None, "SNBaka.FHULast." + sId, cur)
            StorageUtil.SetFloatValue(None, "SNBaka.FHULast.V." + sId, curV)
            StorageUtil.SetFloatValue(None, "SNBaka.FHULast.A." + sId, curA)
            StorageUtil.SetFloatValue(None, "SNBaka.FHULast.O." + sId, curO)
            _CheckCreatureAmbient(akHost, a, cur, curV, curA, curO)
            _CheckAmbientExposeP(akHost, a, cur, sId, fNotice, fHeavy, now, player)   ; REV-154; S499: constants passed in
            _CheckPluggedP(a, cur, curV, curA, sId, fNotice, kPlugV, kPlugA)    ; S365 leg 3 (F12); S499
        EndIf
        i += 1
    EndWhile
    StorageUtil.UnsetFloatValue(None, "SNBaka.FHU.PollBusyRT")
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
    String evType
    String desc
    If orificeD == 1
        evType = "sdb_fhu_deflate_vaginal"
        desc = akActor.GetDisplayName() + " is suddenly hit by an undeniable need to evacuate -- with legs squeezed together, the pressure pours out of them, leaving their womb lighter."
    ElseIf orificeD == 2
        evType = "sdb_fhu_deflate_anal"
        desc = akActor.GetDisplayName() + " can no longer hold it in -- they clench and helplessly let it out of their backside, relief and embarrassment mingling."
    Else
        evType = "sdb_fhu_deflate_oral"
        desc = akActor.GetDisplayName() + " doubles over and brings up what was forced down their throat, eyes watering."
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
    Bool bSchlong = bCreature || _HasSchlong(cummer)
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
    Int iPool = res / 1000
    Int iCummedIndex = res % 1000
    Actor cummed = actors[iCummedIndex]
    If !cummed || cummed == cummer
        Return
    EndIf
    ; receiver gate (FHU's female / male enabled settings; schlong via faction or HasSchlong, never AppearsFemale)
    Bool rSchlong = _HasSchlong(cummed)
    Int iGender = SkyrimNet_BakaSL.Gender(cummed)
    If !SNBaka_FHUBridge.ReceiverEnabled(!rSchlong || iGender == 1)
        Debug.Trace("[SNBaka] OStim climax: receiver " + cummed.GetDisplayName() + " fails the gender/config gate (schlong=" + rSchlong + ", gender=" + iGender + ") -- skip")
        Return
    EndIf
    Float amt = SNBaka_FHUBridge.CumAmount(cummed, cummer)
    If amt <= 0.0 && bSchlong && !bCreature
        ; a futa SexLab counts as female: FHU's formula skips her source unless FF cum is on -- use FHU's own human
        ; formula (race cum amount x cum multiplier, sr_inflateQuest.GetCumAmountForActor L870).
        amt = StorageUtil.GetFloatValue(cummer.GetLeveledActorBase().GetRace(), "sr.inflater.race.cum.amount", 0.75) * SNBaka_FHUBridge.CumMult()
        Debug.Trace("[SNBaka] OStim climax: futa source " + cummer.GetDisplayName() + " -- FHU human formula amount " + amt + " (S365 leg 3)")
    EndIf
    If amt <= 0.0
        Debug.Trace("[SNBaka] OStim climax: amount 0 for " + cummed.GetDisplayName() + " -- skip")
        Return
    EndIf
    ; consent (F7): an aggressive scene at the climax marks the receiver non-consensual
    If OMetadata.HasSceneTag(asSceneID, "aggressive")
        StorageUtil.SetIntValue(None, "SNBaka.FHU.EntryContext." + cummed.GetFormID(), 2)
        StorageUtil.SetFloatValue(None, "SNBaka.FHU.EntryEndRT." + cummed.GetFormID(), 0.0)
    EndIf
    ; F5: the player's FHU cum effects (FHU's SexLab path: modMod(30) + the fhu.playerInflated callback)
    String cb = ""
    If cummed == Game.GetPlayer() && SNBaka_FHUBridge.BeginPlayerEffects()
        StorageUtil.SetFormValue(None, "SNBaka.FHU.PendCummer", cummer)
        StorageUtil.SetIntValue(None, "SNBaka.FHU.PendPool", iPool)
        cb = "DeD_FHUPlayerInflated"
    EndIf
    Debug.Trace("[SNBaka] OStim climax: lane engaged for " + cummed.GetDisplayName() + " by " + cummer.GetDisplayName() + " (scene " + asSceneID + ", pool " + iPool + ", amount " + amt + ")")
    Int iThread = SNBaka_FHUBridge.QueueFill(cummed, iPool, amt, cb)
    If iThread < 0
        Debug.Trace("[SNBaka] OStim climax: inflation slots full, skipping " + cummed.GetDisplayName())
    Else
        _RecordInjector(cummed, cummer, iPool)    ; F4
    EndIf
    SNBaka_FHUBridge.RunQueue()
    akHost.RegisterForSingleUpdate(2.0)    ; S499: FHU writes the amount when Inflate() ends - one coalesced poll, not an immediate one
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
    EndIf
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
    If amt >= fNotice
        Return _InflationFactsJson(akActor, True, amt, _HeavyAtLeast(fNotice), _FHUClock())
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
                Return "{\"present\": false}"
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
        Return _InflationFactsJson(best, False, _Fullness(best), _HeavyAtLeast(fNotice), _FHUClock())
    EndIf
    Return "{\"present\": false}"
EndFunction

Float Function _HeavyAtLeast(Float afNotice) Global
    Float h = _AmbHeavyFloor()
    If h < afNotice
        Return afNotice
    EndIf
    Return h
EndFunction

; get_ded_inflation_any: the witness-eligibility read (the 132b minimal
; class). Any in-band inflated actor in the observer's cell (or the
; observer themself) -> {"any": true, "nearest": "<name>"}; else
; {"any": false}. The speaker/target rule is compliant by construction
; (the observer is always the actor in scope).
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
    If _Fullness(akObserver) >= fNotice
        String selfNm = akObserver.GetDisplayName()
        If selfNm == ""
            selfNm = "the swollen person"
        EndIf
        Return "{\"any\": true, \"nearest\": \"" + selfNm + "\"}"
    EndIf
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
    String tabs = "[{\"id\":\"status\",\"label\":\"Nearby\"},{\"id\":\"vag\",\"label\":\"Vaginal\"},{\"id\":\"anal\",\"label\":\"Anal\"},{\"id\":\"oral\",\"label\":\"Oral\"},{\"id\":\"other\",\"label\":\"Other\"}]"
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
    Return out + "}"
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
    out += ",{\"key\":\"sizemid\",\"type\":\"slider\",\"label\":\"Medium Fill From\",\"value\":" + (StorageUtil.GetFloatValue(None, "SNBaka.FHU.SizeMid", 25.0) as Int) + ",\"min\":5,\"max\":90,\"step\":5,\"unit\":\"%\"}"
    out += ",{\"key\":\"sizelarge\",\"type\":\"slider\",\"label\":\"Large Fill From\",\"value\":" + (StorageUtil.GetFloatValue(None, "SNBaka.FHU.SizeLarge", 50.0) as Int) + ",\"min\":10,\"max\":100,\"step\":5,\"unit\":\"%\"}"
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
            h.Setup()   ; re-arms or disarms the level poll right now (the MCM's call)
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
        ElseIf asKey == "sizemid"
            StorageUtil.SetFloatValue(None, "SNBaka.FHU.SizeMid", asValue as Float)
        ElseIf asKey == "sizelarge"
            StorageUtil.SetFloatValue(None, "SNBaka.FHU.SizeLarge", asValue as Float)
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

; S468: the orifice resolution of HandleOStimOrgasm on one scene: pool bits x 1000 + the receiver's index; -1 = none.
Int Function _ResolveOStimFill(String asSceneID, Int iCummerIndex, Int aiActors) Global
    ; (moved from HandleOStimOrgasm) orifice resolution (the 0.18 chain): the cummer is the actor of vaginalsex / analsex, the target of blowjob /
    ; deepthroat (OStim action files: "the one with the penis").
    Int iVagIndex = OMetadata.FindActionForActor(asSceneID, iCummerIndex, "vaginalsex")
    Int iAnalIndex = OMetadata.FindActionForActor(asSceneID, iCummerIndex, "analsex")
    Int iOralIndex = OMetadata.FindActionForTarget(asSceneID, iCummerIndex, "blowjob")
    If iOralIndex == -1
        iOralIndex = OMetadata.FindActionForTarget(asSceneID, iCummerIndex, "deepthroat")
    EndIf
    Int iPool = 0    ; FHU's pool bits: 1 vaginal, 2 anal, 4 oral
    Int iCummedIndex = -1
    If iVagIndex != -1
        iPool = Math.LogicalOr(iPool, 1)
        iCummedIndex = OMetadata.GetActionTarget(asSceneID, iVagIndex)
    EndIf
    If iAnalIndex != -1
        iPool = Math.LogicalOr(iPool, 2)
        iCummedIndex = OMetadata.GetActionTarget(asSceneID, iAnalIndex)
    EndIf
    If iOralIndex != -1
        iPool = Math.LogicalOr(iPool, 4)
        iCummedIndex = OMetadata.GetActionActor(asSceneID, iOralIndex)
    EndIf
    If iCummedIndex < 0 || iCummedIndex >= aiActors || iPool == 0
        Return -1
    EndIf
    Return iPool * 1000 + iCummedIndex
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
