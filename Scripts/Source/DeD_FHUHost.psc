Scriptname DeD_FHUHost extends DeD_ModuleHost
{S457 (module separation L3, ruling D1): the FHU module's own host - quest DeD_FHUHost in DeD_FHU.esp. Until S457 the
FHU logic (SNBaka_FHUInflationModule, Globals) ran on Baka's quest: Baka registered its events, ran its level poll in
Baka's OnUpdate and held its settings. Now this host does all three. Settings live in StorageUtil (the properties
below read and write it, so the module code and the panel setter work unchanged; Baka migrated its old values once).}

; ---- identity ----
String Function ModuleID()
    Return "fhu"
EndFunction

String Function ModuleServices()
    Return "fhu.state"
EndFunction

Float Property PollInterval = 20.0 AutoReadOnly   ; real seconds; S499b: 20 (was 10) - FHU's start signal and the OStim climax still poll 2 s after

; ---- settings (StorageUtil, None-keyed) ----
Bool Property bFHUInflationEnabled
    Bool Function Get()
        Return StorageUtil.GetIntValue(None, "DeD.FHU.Enabled", 1) == 1
    EndFunction
    Function Set(Bool v)
        StorageUtil.SetIntValue(None, "DeD.FHU.Enabled", v as Int)
    EndFunction
EndProperty

Bool Property bFHUInflateNarration
    Bool Function Get()
        Return StorageUtil.GetIntValue(None, "DeD.FHU.InflateNarration", 0) == 1
    EndFunction
    Function Set(Bool v)
        StorageUtil.SetIntValue(None, "DeD.FHU.InflateNarration", v as Int)
    EndFunction
EndProperty

Bool Property bFHUAmbientNarration
    Bool Function Get()
        Return StorageUtil.GetIntValue(None, "DeD.FHU.AmbientNarration", 1) == 1
    EndFunction
    Function Set(Bool v)
        StorageUtil.SetIntValue(None, "DeD.FHU.AmbientNarration", v as Int)
    EndFunction
EndProperty

Int Property iFHUAmbientNoticeBand
    Int Function Get()
        Return StorageUtil.GetIntValue(None, "DeD.FHU.NoticeBand", 30)
    EndFunction
    Function Set(Int v)
        StorageUtil.SetIntValue(None, "DeD.FHU.NoticeBand", v)
    EndFunction
EndProperty

Int Property iFHUAmbientHeavyBand
    Int Function Get()
        Return StorageUtil.GetIntValue(None, "DeD.FHU.HeavyBand", 60)
    EndFunction
    Function Set(Int v)
        StorageUtil.SetIntValue(None, "DeD.FHU.HeavyBand", v)
    EndFunction
EndProperty

; ---- arming ----
Function OnModuleArm(Bool abLoad)
    RegisterForModEvent("sr.inflater.start",     "OnFHUStartSignal")
    RegisterForModEvent("sr.inflater.absorb",    "OnFHUAbsorbSignal")
    RegisterForModEvent("DeD_FHUPlayerInflated", "OnDeDFHUPlayerInflated")
    RegisterForModEvent("DeD_FHUJob",            "OnFHUJob")          ; S523: what FHU's started jobs are (instant expels)
    RegisterForModEvent("DeD_FHUAbsorbJob",      "OnFHUAbsorbJob")
    RegisterForModEvent("DeD_FHULeak",           "OnFHULeak")         ; S523: FHU gave someone a leak item
    RegisterForModEvent("DeD_BellyNoNative",     "OnBellyNoNative")   ; S545
    SNBaka_FHUInflationModule.ArmExpelWatch(Self)
    RegisterForModEvent("HookAnimationStart",    "OnSLAnimationStart")
    RegisterForModEvent("HookAnimationEnd",      "OnSLAnimationEnd")
    RegisterForModEvent("SexlabOrgasmSeparate",  "OnSLClimaxFHU")     ; FHU-RECV: P+'s per-person climax (used only while held)
    If Game.IsPluginInstalled("OStim.esp")
        RegisterForModEvent("ostim_actor_orgasm", "OnOStimActorOrgasm")
        RegisterForModEvent("ostim_thread_start", "OnOStimThreadStartFHU")
        RegisterForModEvent("ostim_thread_end",   "OnOStimThreadEndFHU")
        RegisterForModEvent("ostim_thread_scenechanged", "OnOStimSceneChangedFHU")   ; S468: the last sex scene
        RegisterForModEvent("SNBaka_FHUCueLater", "OnFHUCueLater")   ; S408: the fill cue after OStimNet's climax line
    EndIf
    ; S521: 3D CumFX 0.6.0's mouthful and swallow (sent by the Cum module's bridge DLL; nothing arrives without it)
    RegisterForModEvent("DeD_CumFX_Mouth",     "OnCumFXMouthFHU")
    RegisterForModEvent("DeD_CumFX_Swallowed", "OnCumFXSwallowedFHU")
    SNBaka_FHUInflationModule.ArmDecorators(Self)
    _SetupPoll(False)
    SNBaka_FHUInflationModule.ReceiversApply(Self, "module armed (load " + abLoad + ")")    ; FHU-RECV
    SNBaka_FHUInflationModule.EvacReset()    ; FHU-EVAC: no expel queued before this load survives it
    Debug.Trace("[DeD_FHU] host armed (load " + abLoad + "): awareness " + bFHUInflationEnabled + ", FHU " \
        + SNBaka_FHUInflationModule.Installed() + " -- S457")
EndFunction

; S545: SkyrimNet took no native get_ded_belly
Event OnBellyNoNative(String asEvent, String asArg, Float afArg, Form akSender)
    UnregisterForModEvent("DeD_BellyNoNative")    ; once per load
    SNBaka_FHUInflationModule.BellyNoNative()
EndEvent

; The level poll (was Baka's _FHUStartPoll / _FHUStopPoll + its OnUpdate leg). Name kept: the panel setter calls h.Setup().
Function Setup()
    _SetupPoll(True)    ; S499 (B6): a settings change keeps the FHU clock (the arm / load pass rebases it)
    SNBaka_FHUInflationModule.ReceiversApply(Self, "settings changed")    ; FHU-RECV: hold, or release when off
EndFunction

Function _SetupPoll(Bool abKeepClock)
    If bEnabled && bFHUInflationEnabled && SNBaka_FHUInflationModule.Installed()
        SNBaka_FHUInflationModule.PollLevels(Self, True, abKeepClock)   ; seed pass: records current amounts, fires no cue
        RegisterForSingleUpdate(PollInterval)
        _Log("[DeD_FHU] level poll armed (" + PollInterval + "s) -- S457")
    Else
        UnregisterForUpdate()
        _Log("[DeD_FHU] level poll off -- S457")
    EndIf
EndFunction

Event OnUpdate()
    If !(bEnabled && bFHUInflationEnabled && SNBaka_FHUInflationModule.Installed())
        Return
    EndIf
    SNBaka_FHUInflationModule.PollLevels(Self)
    _PublishFacts()
    RegisterForSingleUpdate(SNBaka_FHUInflationModule.NextPoll(PollInterval))    ; S545: every 3 s while something comes out
    SNBaka_FHUInflationModule.RunEvacWaiting()    ; FHU-EVAC: expels that waited for a scene's end
EndEvent

; ---- FHU-EVAC leg 2: the SkyrimNet actions of the FHU pack (actions/LetItOut.yaml, actions/PressBelly.yaml) ----
Bool Function LetItOut_IsEligible(Actor akActor)
    Return bEnabled && bFHUInflationEnabled && SNBaka_FHUInflationModule.LetItOutEligible(akActor)
EndFunction

Function LetItOut_Execute(Actor akSpeaker, String asWhere, String asMuch)
    If !bEnabled || !bFHUInflationEnabled
        Return
    EndIf
    SNBaka_FHUInflationModule.LetItOutRun(akSpeaker, asWhere, asMuch)
EndFunction

Bool Function PressBelly_IsEligible(Actor akActor)
    Return bEnabled && bFHUInflationEnabled && SNBaka_FHUInflationModule.PressBellyEligible(akActor)
EndFunction

Function PressBelly_Execute(Actor akSpeaker, Actor akTarget, String asHow)
    If !bEnabled || !bFHUInflationEnabled
        Return
    EndIf
    SNBaka_FHUInflationModule.PressBellyRun(akSpeaker, akTarget, asHow)
EndFunction

; S457: other modules read an actor's inflation facts from StorageUtil "DeD.FHU.Facts" (string, on the actor), not by
; calling this module (Baka's daemon context did). Refreshed every poll for FHU's tracked actors.
Function _PublishFacts()
    Form fhq = Game.GetFormFromFile(0x000D63, "sr_FillHerUp.esp")
    If !fhq
        Return
    EndIf
    Int i = StorageUtil.FormListCount(Self, "DeD.FHU.FactsActors")
    While i > 0
        i -= 1
        Form f = StorageUtil.FormListGet(Self, "DeD.FHU.FactsActors", i)
        If !f || StorageUtil.FormListFind(fhq, "sr.inflater.Actors", f) < 0
            If f
                StorageUtil.UnsetStringValue(f, "DeD.FHU.Facts")
            EndIf
            StorageUtil.FormListRemoveAt(Self, "DeD.FHU.FactsActors", i)
        EndIf
    EndWhile
    Int n = StorageUtil.FormListCount(fhq, "sr.inflater.Actors")
    ; S499 (B4 + load): the actor's own facts, the floors and the clock once per pass (was the whole bio decorator
    ; per actor, with its nearest-other walk; a below-band actor got someone else's facts)
    Float fNotice = SNBaka_FHUInflationModule._AmbNoticeFloor()
    Float fHeavy = SNBaka_FHUInflationModule._HeavyAtLeast(fNotice)
    Float now = SNBaka_FHUInflationModule._FHUClock()
    Int k = 0
    While k < n
        Actor a = StorageUtil.FormListGet(fhq, "sr.inflater.Actors", k) as Actor
        If a
            String facts = SNBaka_FHUInflationModule.OwnFacts(a, fNotice, fHeavy, now)
            If facts == ""
                StorageUtil.UnsetStringValue(a, "DeD.FHU.Facts")
            Else
                StorageUtil.SetStringValue(a, "DeD.FHU.Facts", facts)
                StorageUtil.FormListAdd(Self, "DeD.FHU.FactsActors", a, False)
            EndIf
        EndIf
        k += 1
    EndWhile
EndFunction

Function RunSelfTest()
    DeD_FHUSelfTest.Run(Self)
EndFunction

Function OnSettingsChanged(String asKey)
    Setup()
EndFunction

; Baka's _DaemonArousalTier, without Baka: 1 low / 2 mid / 3 high (OSL Aroused, else SexLab Aroused through the
; Framework's arousal bridge; unknown -> 1).
Int Function _DaemonArousalTier(Actor ak)
    Int arousal = -1
    If SKSE.GetPluginVersion("OSLAroused") > 0
        arousal = OSLArousedNative.GetArousalNoSideEffects(ak) as Int
    ElseIf Quest.GetQuest("sla_Framework")
        arousal = SNBaka_ArousalBridge.SLArousal(ak)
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

; ---- events (Baka's forwarding handlers, moved) ----
Event OnFHUStartSignal()
    SNBaka_FHUInflationModule.HandleFHUStartSignal(Self)
EndEvent

Event OnFHUCueLater(String asType, String asDesc, Form akForm)
    SNBaka_FHUInflationModule.HandleFHUCueLater(Self, asType, asDesc, akForm)
EndEvent

Event OnFHUJob(String eventName, String strArg, Float numArg, Form sender)   ; S523
    SNBaka_FHUInflationModule.HandleFHUJob(Self, sender as Actor, numArg as Int)
EndEvent

Event OnFHUAbsorbJob(String eventName, String strArg, Float numArg, Form sender)   ; S523
    SNBaka_FHUInflationModule.HandleFHUAbsorbJob(sender as Actor)
EndEvent

Event OnFHULeak(String eventName, String strArg, Float numArg, Form sender)   ; S523
    SNBaka_FHUInflationModule.ExpelNow(Self, sender as Actor, numArg as Int, "leak item")
EndEvent

Event OnFHUAbsorbSignal()
    SNBaka_FHUInflationModule.HandleFHUAbsorbSignal(Self)
EndEvent

Event OnSLAnimationStart(Int aiThreadID, Bool abHasPlayer)
    SNBaka_FHUInflationModule.HandleSceneStartSL(Self, aiThreadID)
EndEvent

Event OnSLClimaxFHU(Form akActor, Int aiThread)    ; FHU-RECV
    SNBaka_FHUInflationModule.HandleSLClimax(Self, akActor, aiThread)
EndEvent

Event OnSLAnimationEnd(Int aiThreadID, Bool abHasPlayer)
    SNBaka_FHUInflationModule.HandleSceneEndSL(Self, aiThreadID)
EndEvent

Event OnOStimActorOrgasm(String eventName, String SceneID, Float OrgasmThreadID, Form OrgasmedActor)
    SNBaka_FHUInflationModule.HandleOStimOrgasm(Self, eventName, SceneID, OrgasmThreadID, OrgasmedActor)
EndEvent

Event OnOStimThreadStartFHU(String eventName, String strArg, Float afThreadID, Form akSender)
    SNBaka_FHUInflationModule.ForgetSexScene(afThreadID as Int)   ; S468
    SNBaka_FHUInflationModule.HandleOStimThreadStart(Self, afThreadID as Int)
EndEvent

Event OnOStimSceneChangedFHU(String eventName, String strArg, Float afThreadID, Form akSender)   ; S468
    If !bEnabled || !bFHUInflationEnabled    ; S499
        Return
    EndIf
    SNBaka_FHUInflationModule.RememberSexScene(afThreadID as Int)
EndEvent

Event OnOStimThreadEndFHU(String eventName, String asJson, Float afThreadID, Form akSender)
    SNBaka_FHUInflationModule.HandleOStimThreadEnd(Self, afThreadID as Int)
EndEvent

Event OnCumFXMouthFHU(String eventName, String strArg, Float numArg, Form sender)   ; S521
    SNBaka_FHUInflationModule.HandleCumFXMouth(Self, sender)
EndEvent

Event OnCumFXSwallowedFHU(String eventName, String strArg, Float numArg, Form sender)   ; S521
    SNBaka_FHUInflationModule.HandleCumFXSwallowed(Self, sender, strArg)
EndEvent

Event OnDeDFHUPlayerInflated(Form akActor, Float afVag, Float afAn, Float afOr)
    SNBaka_FHUInflationModule.HandleFHUPlayerInflated(Self, akActor, afVag, afAn, afOr)
EndEvent
