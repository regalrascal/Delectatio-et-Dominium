Scriptname DeD_CumHost extends DeD_ModuleHost
{S457 (module separation L3, rulings D1/D2): the Cum module's own host - quest DeD_CumHost in DeD_Cum.esp. Until S457 the
Cum logic (SNBaka_CumDetectionModule, Globals) ran on Baka's quest: Baka registered its events, owned the WipeCum
action and held its settings. Now the module stands alone: this host registers the cum events, owns WipeCum, and reads
its settings from StorageUtil (DeD_MCM and the panel write them; Baka migrated its old values once).}

; ---- identity ----
String Function ModuleID()
    Return "cum"
EndFunction

String Function ModuleServices()
    Return "cum.state,cum.wipe"
EndFunction

; ---- settings (StorageUtil, None-keyed). Same names as Baka's old properties, so the module code reads them unchanged.
Bool Property bCumDetectionEnabled
    Bool Function Get()
        Return StorageUtil.GetIntValue(None, "DeD.Cum.Detection", 1) == 1
    EndFunction
EndProperty

Bool Property bSLProxyEnabled
    Bool Function Get()
        Return StorageUtil.GetIntValue(None, "DeD.Cum.SLProxy", 1) == 1
    EndFunction
EndProperty

Bool Property bMoreCumEnabled
    Bool Function Get()
        Return StorageUtil.GetIntValue(None, "DeD.Cum.MoreCum", 0) == 1
    EndFunction
EndProperty

Bool Property bCumFollowUpNarration
    Bool Function Get()
        Return StorageUtil.GetIntValue(None, "DeD.Cum.FollowUp", 0) == 1
    EndFunction
EndProperty

Int Property iDecalSource
    Int Function Get()
        Return StorageUtil.GetIntValue(None, "DeD.Cum.DecalSource", 0)
    EndFunction
EndProperty

Int Property iCumCueMode
    Int Function Get()
        Return StorageUtil.GetIntValue(None, "DeD.Cum.CueMode", 0)
    EndFunction
EndProperty

; ---- arming (OnInit and every load) ----
Function OnModuleArm(Bool abLoad)
    SNBaka_CumDetectionModule.ClampStaleRTStamps(Self)
    RegisterForModEvent("ocum_applied_cum",           "OnOCumApplied")
    RegisterForModEvent("ocum_applied_cum_npc_scene", "OnOCumAppliedNPCScene")
    RegisterForModEvent("HookStageEnd",               "OnSLStageEnd")
    RegisterForModEvent("HookAnimationEnd",           "OnSLAnimationEndCum")   ; S499: the SL proxy cue at scene end
    RegisterForModEvent("SexLabApplyCumFX",           "OnSLApplyCumFX")
    RegisterForModEvent("sdb_cum_ambient_due",        "OnCumAmbientDue")
    RegisterForModEvent("SexLabClearCum",             "OnSexLabClearCum")
    RegisterForModEvent("Sexlab_ClearCum",            "OnSLACSClearCum")
    RegisterForModEvent("SexLabApplyCum",             "OnSexLabApplyCum")
    If Game.IsPluginInstalled("OStim.esp")   ; S468: the climax fallback and the last sex scene
        RegisterForModEvent("ostim_actor_orgasm",        "OnOStimOrgasmCum")
        RegisterForModEvent("ostim_thread_start",        "OnOStimThreadStartCum")
        RegisterForModEvent("ostim_thread_scenechanged", "OnOStimSceneChangedCum")
    EndIf
    If Game.IsPluginInstalled("Bathing in Skyrim.esp")
        RegisterForModEvent("BiS_WashActorFinish",    "OnBiSWashFinish")
        RegisterForModEvent("BiS_CleanActorDirt",     "OnBiSCleanDirt")
    EndIf
    If Game.IsPluginInstalled("SLACS_2_Plus_SCO.esp")
        RegisterForModEvent("DnB_CleanActorDirt",     "OnDnBCleanActorDirt")
    EndIf
    SNBaka_CumDetectionModule.ArmStateLayer(Self)
    If Game.IsPluginInstalled("CumshotSL.esp")   ; S521c: Cumshot registers itself again at every load
        RegisterForModEvent("HookAnimationStart", "OnSLAnimationStartCum")
    EndIf
    If DeD3DCumFX.Ready()   ; S510: the 3D CumFX bridge
        RegisterForModEvent("DeD_CumFX_Shot",    "OnCumFXShot")
        RegisterForModEvent("DeD_CumFX_Landed",  "OnCumFXLanded")
        RegisterForModEvent("DeD_CumFX_Cleared", "OnCumFXCleared")
        RegisterForModEvent("DeD_CumFX_Mouth",   "OnCumFXMouth")   ; S521 (3D CumFX 0.6.0)
        RegisterForModEvent("DeD_CumFX_Shown",     "OnCumFXShown")       ; S537
        RegisterForModEvent("DeD_CumFX_Swallowed", "OnCumFXSwallowedCum") ; S537 (Fill Her Up's host listens too)
    EndIf
    SNBaka_CumDetectionModule.CumFXArm(Self, abLoad)
    Debug.Trace("[DeD_Cum] host armed (load " + abLoad + "): detection " + bCumDetectionEnabled + ", SL proxy " + bSLProxyEnabled \
        + ", OCum " + SNBaka_CumDetectionModule.Installed() + " -- S457")
EndFunction

Event OnSLAnimationStartCum(Int aiThreadID, Bool abHasPlayer)   ; S521c
    SNBaka_CumDetectionModule.CumshotReapply()
EndEvent

Event OnCumFXShot(String eventName, String strArg, Float numArg, Form sender)   ; S510
    SNBaka_CumDetectionModule.HandleCumFXShot(Self, sender)
EndEvent

Event OnCumFXLanded(String eventName, String strArg, Float numArg, Form sender)   ; S510
    SNBaka_CumDetectionModule.HandleCumFXLanded(Self, sender, strArg, numArg)
EndEvent

Event OnCumFXCleared(String eventName, String strArg, Float numArg, Form sender)   ; S510
    SNBaka_CumDetectionModule.HandleCumFXCleared(Self, sender)
EndEvent

Event OnCumFXMouth(String eventName, String strArg, Float numArg, Form sender)   ; S521
    SNBaka_CumDetectionModule.HandleCumFXMouth(Self, sender, strArg, numArg)
EndEvent

Event OnCumFXShown(String eventName, String strArg, Float numArg, Form sender)   ; S537
    SNBaka_CumDetectionModule.HandleCumFXMouthMoment(Self, sender, strArg, "show")
EndEvent

Event OnCumFXSwallowedCum(String eventName, String strArg, Float numArg, Form sender)   ; S537
    SNBaka_CumDetectionModule.HandleCumFXMouthMoment(Self, sender, strArg, "swallow")
EndEvent

Function RunSelfTest()
    DeD_CumSelfTest.Run(Self)
EndFunction

Function OnSettingsChanged(String asKey)   ; the old MCM path called RearmAmbientRule after a cum setting changed
    SNBaka_CumDetectionModule.RearmAmbientRule()
    If asKey == "climaxfx"   ; S521: Climax Visuals
        SNBaka_CumDetectionModule.CumFXArm(Self, False)
    EndIf
    Debug.Trace("[DeD_Cum] settings changed (" + asKey + "): ambient rule re-armed -- S457")
EndFunction

; ---- events (the bodies are the module's; Baka's forwarding handlers moved here) ----
Event OnOStimOrgasmCum(String eventName, String asSceneID, Float afThreadID, Form akSender)   ; S468
    SNBaka_CumDetectionModule.HandleOStimOrgasm(Self, asSceneID, afThreadID, akSender)
EndEvent

Event OnOStimThreadStartCum(String eventName, String strArg, Float afThreadID, Form akSender)   ; S468
    SNBaka_CumDetectionModule.ForgetSexScene(afThreadID as Int)
EndEvent

Event OnOStimSceneChangedCum(String eventName, String strArg, Float afThreadID, Form akSender)   ; S468
    If !bEnabled || !bCumDetectionEnabled    ; S499
        Return
    EndIf
    SNBaka_CumDetectionModule.RememberSexScene(afThreadID as Int)
EndEvent

Event OnOCumApplied(Form akOrgasmer, Form akTarget, Float afAmountML, String asArea, String asSceneID)
    SNBaka_CumDetectionModule.HandleOCumApplied(Self, akOrgasmer, akTarget, afAmountML, asArea, asSceneID)
EndEvent

Event OnOCumAppliedNPCScene(Form akOrgasmer, Form akTarget, Int aiThreadID, Float afAmountML, String asArea, String asSceneID)
    SNBaka_CumDetectionModule.HandleOCumAppliedNPCScene(Self, akOrgasmer, akTarget, aiThreadID, afAmountML, asArea, asSceneID)
EndEvent

Event OnSLStageEnd(Int aiThreadID, Bool abHasPlayer)
    SNBaka_CumDetectionModule.HandleSLStageEnd(Self, aiThreadID, abHasPlayer)
EndEvent

Event OnSLAnimationEndCum(Int aiThreadID, Bool abHasPlayer)   ; S499
    SNBaka_CumDetectionModule.HandleSLSceneEnd(Self, aiThreadID)
EndEvent

Event OnSLApplyCumFX(Form akTarget, Form akSource, Int aiType)
    SNBaka_CumDetectionModule.HandleSLApplyCumFX(Self, akTarget, akSource, aiType)
EndEvent

Event OnCumAmbientDue(String eventName, String strArg, Float numArg, Form sender)
    SNBaka_CumDetectionModule.HandleCumAmbientDue(Self, numArg, sender)
EndEvent

Event OnDnBCleanActorDirt(Form akActor)
    SNBaka_CumDetectionModule.HandleBathClean(Self, akActor)
EndEvent

Event OnSexLabClearCum(Form akActor, Int aiType)
    SNBaka_CumDetectionModule.HandleSexLabClearCum(Self, akActor, aiType)
EndEvent

Event OnSexLabApplyCum(Form akActor, Int aiType)
    SNBaka_CumDetectionModule.HandleSexLabApplyCum(Self, akActor, aiType)
EndEvent

Event OnSLACSClearCum(Form akActor)
    SNBaka_CumDetectionModule.HandleSLACSClearCum(Self, akActor)
EndEvent

Event OnBiSWashFinish(Form akActor, Form akWashProp, Bool abFullClean)
    SNBaka_CumDetectionModule.HandleBathWash(Self, akActor, "Bathing in Skyrim wash")
EndEvent

Event OnBiSCleanDirt(Form akActor, Float afTimeToClean, Float afInterval, Bool abUsedSoap)
    SNBaka_CumDetectionModule.HandleBathWash(Self, akActor, "Bathing in Skyrim clean")
EndEvent

; ---- the WipeCum action (regalrascal.cum/actions/wipecum.yaml; moved from Baka's quest, S365 leg 2 logic) ----
Bool Function WipeCum_IsEligible(Actor akActor)
    If !bEnabled || !bCumDetectionEnabled || !akActor
        Return False
    EndIf
    If StorageUtil.FormListCount(None, "SNBaka.CumMarked") == 0    ; S499: nobody marked - before the frame-synced checks
        Return False
    EndIf
    If _IsDowned(akActor) || _InSexScene(akActor) || DeDService.IsRestrained(akActor)
        Return False
    EndIf
    Return SNBaka_CumDetectionModule.NpcCanWipe(akActor)
EndFunction

Function WipeCum_Execute(Actor akSpeaker, String asTarget, String asPart, String asStyle)
    If !akSpeaker || !WipeCum_IsEligible(akSpeaker)
        Debug.Trace("[DeD_Cum] WipeCum REFUSE [not eligible]: " + akSpeaker + " -- S457")
        Return
    EndIf
    Actor player = Game.GetPlayer()
    String tgt = SNBaka_CumDetectionModule._CTrim(asTarget)
    Actor t = akSpeaker
    If tgt == "player" || tgt == "you" || tgt == player.GetDisplayName()
        t = player
    ElseIf !SNBaka_CumDetectionModule._IsMarked(akSpeaker) && SNBaka_CumDetectionModule._IsMarked(player)
        t = player    ; "self" asked but only the player is marked
    EndIf
    If t == player && akSpeaker.GetDistance(player) > 1500.0
        Debug.Trace("[DeD_Cum] WipeCum REFUSE [player out of reach]: " + akSpeaker.GetDisplayName() + " -- S457")
        Return
    EndIf
    String why = SNBaka_CumDetectionModule.WipeCum(akSpeaker, t, asPart, asStyle)
    Debug.Trace("[DeD_Cum] WipeCum_Execute: " + akSpeaker.GetDisplayName() + " -> " + t.GetDisplayName() + " part='" + asPart \
        + "' result='" + why + "' -- S457")
EndFunction

; ---- local helpers (Baka's _IsDownedAny / IsInSexAnimation, without Baka) ----
Bool Function _IsDowned(Actor ak) Global
    If !ak
        Return False
    EndIf
    Return StorageUtil.GetIntValue(ak, "SNBaka.OnGround", 0) == 1 || ak.IsBleedingOut() || DeDService.IsDowned(ak)
EndFunction

Bool Function _InSexScene(Actor ak) Global
    If !ak
        Return False
    EndIf
    Faction slFac = SkyrimNet_BakaSL.AnimFaction()
    If slFac && ak.GetFactionRank(slFac) >= 0
        Return True
    EndIf
    If Game.GetModByName("OStim.esp") != 255
        Faction osFac = Game.GetFormFromFile(0x000ECA, "OStim.esp") as Faction
        If osFac && ak.GetFactionRank(osFac) >= 0
            Return True
        EndIf
    EndIf
    Return False
EndFunction
