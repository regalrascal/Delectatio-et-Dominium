Scriptname SkyrimNet_BakaSL
; SexLab facade. S420: NO SexLab type is named here any more. The old header said this script "just no-ops" without
; SexLab; two tester logs showed the engine refusing the whole script instead. The types and the calls on them live in
; SNBaka_SexLabBridge, and every call into it stands behind _Plugin().

; SexLab.esm in the load order. Game.GetFormFromFile on an absent plugin logs an error on every call (polled every
; ~0.2 s in several loops), the SKSE load-order lookup does not. No cache: one cached in the save never saw SexLab
; installed later (S316).
Bool Function _Plugin() Global
    Return Game.GetModByName("SexLab.esm") != 255 || Game.GetLightModByName("SexLab.esm") != 65535
EndFunction

Bool Function Installed() Global
    Return _Plugin() && SNBaka_SexLabBridge.Ready()
EndFunction

Faction Function AnimFaction() Global
    If _Plugin()
        Return SNBaka_SexLabBridge.AnimFaction()
    EndIf
    Return None
EndFunction

; SexLab's gender (0 = male), -1 = no SexLab.
Int Function Gender(Actor ak) Global
    If _Plugin()
        Return SNBaka_SexLabBridge.Gender(ak)
    EndIf
    Return -1
EndFunction

; FHU-RECV: SexLab's version (for the receivers lane's log), 0 = no SexLab.
Int Function SexLabVersion() Global
    If _Plugin()
        Return SNBaka_SexLabBridge.Version()
    EndIf
    Return 0
EndFunction

; FHU-RECV: SexLab's gender faction, None = no SexLab.
Faction Function GenderFaction() Global
    If _Plugin()
        Return SNBaka_SexLabBridge.GenderFaction()
    EndIf
    Return None
EndFunction

Bool Function HasActorLib() Global
    Return _Plugin() && SNBaka_SexLabBridge.HasActorLib()
EndFunction

Function AddCum(Actor ak, Bool abVaginal, Bool abOral, Bool abAnal) Global
    If _Plugin()
        SNBaka_SexLabBridge.AddCum(ak, abVaginal, abOral, abAnal)
    EndIf
EndFunction

Function ClearCum(Actor ak) Global
    If _Plugin()
        SNBaka_SexLabBridge.ClearCum(ak)
    EndIf
EndFunction

String Function CumKeywordLocation(Actor ak) Global
    If _Plugin()
        Return SNBaka_SexLabBridge.CumKeywordLocation(ak)
    EndIf
    Return ""
EndFunction

; The victim of an aggressive SexLab thread, None otherwise.
Actor Function AggressiveVictim(Int tid) Global
    If _Plugin()
        Return SNBaka_SexLabBridge.AggressiveVictim(tid)
    EndIf
    Return None
EndFunction

; [L2c — P+ runtime fence, GATE 2 approved 09-15] TreatAsFemale/ClearForcedSex are P+ members
; (absent on base SexLab AE). 3-state, StorageUtil-cached on the None key (same pattern as the
; SNBakaSL.Absent absence cache): 0 = unknown (fail-safe: override OFF), 1 = P+ confirmed,
; 2 = ruled out (base SexLab). The version is read ONCE, lazily at the first escalation handoff —
; never at main-script Setup — because a pre-init GetVersion() could misread and cache "base
; SexLab" permanently on a P+ install; by the first handoff the framework quest is in play, so
; the answer is safe to cache. GetVersion is signature-true on BOTH installed frameworks (base
; AE v166b L27-29, P+ 2.18.1 L22-25); base reads 16600, P+ 21801 — the >= 20000 threshold
; separates them. One read per process, not per handoff.
Int Function _PplusDetected() Global
    Int cached = StorageUtil.GetIntValue(None, "SNBakaSL.PplusDetected", 0)
    If cached != 0
        Return cached
    EndIf
    If !Installed()
        Return 0    ; SexLab absent — stays unknown (fail-safe off); callers only reach this with SexLab in play
    EndIf
    Int v = SNBaka_SexLabBridge.Version()
    If v >= 20000
        StorageUtil.SetIntValue(None, "SNBakaSL.PplusDetected", 1)
        Debug.Trace("[SNBakaSL] P+ CONFIRMED at first handoff: SexLab version " + v + " — L2 override enabled")
        Return 1
    EndIf
    StorageUtil.SetIntValue(None, "SNBakaSL.PplusDetected", 2)
    Debug.Trace("[SNBakaSL] P+ RULED OUT at first handoff: SexLab version " + v + " (base SexLab) — L2 override fenced off")
    Return 2
EndFunction

String Function _IntensityTags(String intensity) Global
    If intensity == "aggressive"
        Return "Aggressive,Rough,Forced,Rape,Hardcore,Dom,Domination,Defeat,Brutal,Forsaken,Bound,Spanking,Violent,Painful"
    ElseIf intensity == "loving"
        Return "Loving,Hugging,Kissing,Caressing,Cuddle,Tender,Romantic,Sensual,Passionate,Gentle"
    EndIf
    Return ""
EndFunction

String Function _ExcludeTags(String position, String intensity) Global
    String ex = ""
    If intensity == "aggressive"
        ex = "Loving,Hugging,Caressing,Cuddle,Tender,Romantic,Sensual,Gentle,Foreplay"
    ElseIf intensity == "loving"
        ex = "Aggressive,Rough,Forced,Rape,Hardcore,Dom,Domination,Defeat,Brutal,Violent,Painful"
    EndIf
    String posEx = ""
    If position == "vaginal"
        posEx = "Anal,Oral"
    ElseIf position == "anal"
        posEx = "Vaginal,Oral"
    ElseIf position == "oral"
        posEx = "Vaginal,Anal"
    EndIf
    If ex != "" && posEx != ""
        Return ex + "," + posEx
    ElseIf posEx != ""
        Return posEx
    EndIf
    Return ex
EndFunction

; Starts a SexLab scene with the position/intensity tag filter. Returns the thread id, or -1 if SexLab isn't
; installed. Body in SNBaka_SexLabBridge since S420.
Int Function StartScene(Actor[] akActors, Actor akVictim, Actor akAggressor, String position, String intensity) Global
    If !_Plugin()
        Return -1
    EndIf
    Return SNBaka_SexLabBridge.StartScene(akActors, akVictim, akAggressor, position, intensity)
EndFunction

; [L2] Scene-end rollback for the TreatAsFemale override applied in StartScene. Called by
; SkyrimNet_BakaIntegration at BOTH scene-end hooks (the human _EscalationCleanup wait-loop and
; the creature-escalation wait-loop). Flag-gated: female scenes never set SNBakaSL.L2Override, so
; this returns without touching anything on them (female path byte-identical). Idempotent and
; belt-and-braces: a MISSED rollback here is self-healing — the next StartScene on the same victim
; traces PREVIOUS-OVERRIDE-UNROLLED and rolls forward.
; S458 creature: does SexLab have a creature scene for these actors? False without SexLab.
Bool Function HasCreatureScene(Actor[] akActors) Global
    If !_Plugin()
        Return False
    EndIf
    Return SNBaka_SexLabBridge.HasCreatureScene(akActors)
EndFunction

Function ClearVictimOverride(Actor akVictim) Global
    If !akVictim
        Debug.Trace("[SNBakaSL] L2 rollback SKIPPED: no actor at the scene-end hook")
        Return
    EndIf
    If StorageUtil.GetIntValue(akVictim, "SNBakaSL.L2Override", 0) != 1
        Return    ; no override pending (female scene, or already rolled back) — nothing to do
    EndIf
    If _Plugin() && SNBaka_SexLabBridge.ClearForced(akVictim)
        StorageUtil.SetIntValue(akVictim, "SNBakaSL.L2Override", 0)
        Debug.Trace("[SNBakaSL] L2 rollback EXECUTED (scene-end): ClearForcedSex(" + akVictim.GetDisplayName() + ") — override reverted, SexLab sees the actor's real sex again")
    Else
        Debug.Trace("[SNBakaSL] L2 rollback MISSED: SexLab absent — ClearForcedSex(" + akVictim.GetDisplayName() + ") impossible, flag persists (self-heals at next handoff)")
    EndIf
EndFunction

; [REV-187 / Spec ddng-force-strip-guard v1.2, Component 2.5 — upstream pre-clear]
; Clear DDNG's stale per-actor strip bookkeeping at DeD's own pipeline exits, BEFORE it can
; strand into the cosave (the ISSUE-6 bug class: the state survives save/load and re-strips
; every redressed actor ~1s after each equip via DeviousDevices.dll+55D5).
; DDNG presence-gated (honest degradation, zero behavior change when absent): plugin version
; probe ("DeviousDevices"), cached on the None key (the SNBakaSL.Absent absence-cache pattern):
; 0 = unknown, 1 = present, 2 = absent-confirmed (skip every call after).
; The ONLY state mutation anywhere: zadNativeFunctions.SetActorStripped(akActor, false) —
; and ONLY when DD's own queries PROVE staleness: IsActorStripped(actor) == true AND
; GetDevices(actor).Length == 0 (zero worn devices). Constraint of record (user 2026-11-17):
; devices present -> NEVER clear, NEVER interfere — log-and-defer, DD owns the actor.
; Never touches the strip path: DeD strips via SexLab (StripActor above), not via DD state.
; Idempotent and safe to repeat; call sites are belt-and-braces (redress / teardown / StopScene).
Bool Function ClearStaleDDStrip(Actor akActor) Global
    If !akActor
        Return False
    EndIf
    ; DDNG presence fence (cached; 2 = absent-confirmed, no-op forever after)
    Int ddState = StorageUtil.GetIntValue(None, "SNBakaSL.DDPresent", 0)
    If ddState == 2
        Return False
    EndIf
    If SKSE.GetPluginVersion("DeviousDevices") <= 0
        StorageUtil.SetIntValue(None, "SNBakaSL.DDPresent", 2)
        Debug.Trace("[SNBakaSL] DDFix: DeviousDevices plugin absent — stale-strip pre-clear permanently inert on this load")
        Return False
    EndIf
    If ddState != 1
        StorageUtil.SetIntValue(None, "SNBakaSL.DDPresent", 1)
    EndIf
    ; zadNativeFunctions is a Hidden global-native script (PapyrusUtil/StorageUtil pattern):
    ; called by NAME, never via form resolve. The natives bind at load when DeviousDevices.dll
    ; registers them — which the version probe above already confirmed.
    ; Read-only probe first — never mutate on an actor carrying any device
    Armor[] devices = zadNativeFunctions.GetDevices(akActor)
    If devices && devices.Length > 0
        Debug.Trace("[SNBakaSL] DDFix: devices present (" + devices.Length + ") on " + akActor.GetDisplayName() + " — deferring to DD (never clear)")
        Return False
    EndIf
    If !zadNativeFunctions.IsActorStripped(akActor)
        Return False    ; clean actor — silent (no log spam from the teardown sweep)
    EndIf
    zadNativeFunctions.SetActorStripped(akActor, False)
    Debug.Trace("[SNBakaSL] DDFix: cleared stale DD strip state on " + akActor.GetDisplayName() + " (zero devices, IsActorStripped was true)")
    Return True
EndFunction

; [REV-187 / Component 4] Arm the redress window for one actor (game-time stamp, actor-keyed).
; Called at the Component 2.5 sweep sites — the DLL guard's strip-cycle callback only acts
; inside this window (fDDGuardWindow, default 10s), so a DD unequip long after any redress is
; log-only, never acted on. Idempotent; re-arming just re-stamps.
Function NoteDDRedress(Actor akActor) Global
    If !akActor
        Return
    EndIf
    StorageUtil.SetFloatValue(akActor, "SNBaka.DDGuardRedressAt", Utility.GetCurrentGameTime())
    ; [REV-187 / Component 4] single-slot retry budget resets with each redress window
    StorageUtil.UnsetIntValue(akActor, "SNBaka.DDGuardRetriedForm")
EndFunction

; Force-end a running scene immediately (Quickly=true skips the normal fade/orgasm wind-down) --
; used when real combat resumes around an animating actor and the scene has to stop right now rather
; than wait for it to end on its own.
Function StopScene(Int tid) Global
    If !_Plugin() || tid < 0
        Return
    EndIf
    Actor[] sceneActors = SNBaka_SexLabBridge.EndThread(tid)
    ; [REV-187 / Spec ddng-force-strip-guard v1.2, Component 2.5 call site (c)] The quick-stop
    ; path skips SexLab's normal orgasm/wind-down stage, so any DDNG hook that would have run
    ; at animation-end is skipped: the path most likely to strand DD's per-actor strip
    ; bookkeeping into the cosave (ISSUE-6). Sweep every scene actor immediately after the stop.
    If sceneActors
        Int i = 0
        While i < sceneActors.Length
            ClearStaleDDStrip(sceneActors[i])
            NoteDDRedress(sceneActors[i])
            i += 1
        EndWhile
    EndIf
EndFunction

; [REV-63 2a-ii] Thread positions for SkyrimNet_BakaDetection's SexLab
; orgasm-hook proxy: HookStageEnd delivers the thread id; this resolves the
; controller's actor list through the same cached-bridge pattern as everything
; above (SexLab absent -> empty array, caller no-ops). sslThreadController
; .Positions is signature-true to the installed P+ source; the compile stub
; (tools/compile/local/sslThreadController.psc) was extended to match.
; [S331] The actors in akActor's SexLab scene (the thread roster), None when akActor is in no
; scene or SexLab is absent. The spank key used a cell scan only, which missed a partner who
; is not listed in the player's cell (REV-196 dogfood: Ronja in thread 0, "found 0 NPC(s)").
Actor[] Function SceneActorsOf(Actor akActor) Global
    If !akActor || !_Plugin()
        Return None
    EndIf
    Return SLThreadPositions(SNBaka_SexLabBridge.ThreadOf(akActor))
EndFunction

; S518: the DeD encounter slot check - one SexLab permutation step for akActor (False without SexLab or when not allowed)
Bool Function SwapSlots(Int tid, Actor akActor) Global
    If tid < 0 || !_Plugin()
        Return False
    EndIf
    Return SNBaka_SexLabBridge.SwapSlots(tid, akActor)
EndFunction

Actor[] Function SLThreadPositions(Int tid) Global
    If tid < 0 || !_Plugin()
        Return None
    EndIf
    Return SNBaka_SexLabBridge.Positions(tid)
EndFunction

; [REV-144 Strip] Downed-menu "Strip" (baka-module.md REV-134e + REV-136 rulings
; (iii)/(i)(a)): SexLab StripActor is the PRIMARY undress (tracked re-equip
; context, worn-slot aware, animate), UnstripActor the restore re-equip. Both
; signatures are signature-true to the installed P+ source (sslActorLibrary.psc
; L125 / L144); the compile stubs (tools/compile/local/sslActorLibrary.psc in
; BOTH stub trees) were extended to match. SexLab absent -> None / no-op, and the
; caller takes the vanilla per-slot fallback (presence-gated, honest degradation).
Form[] Function StripActor(Actor akActor, Bool abAnimate) Global
    If !_Plugin()
        Return None
    EndIf
    Return SNBaka_SexLabBridge.StripActor(akActor, abAnimate)
EndFunction

Function UnstripActor(Actor akActor, Form[] akStripped) Global
    If _Plugin() && akStripped
        SNBaka_SexLabBridge.UnstripActor(akActor, akStripped)
    EndIf
EndFunction
