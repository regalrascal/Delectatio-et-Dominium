Scriptname SNBaka_FHUBridge Hidden
; S420: the only DeD script that names Fill Her Up's types (sr_inflate*).
; Types of OPTIONAL mods may be named only in scripts like this one: when the mod is missing, the engine can refuse the
; WHOLE script that names its type (S419, tester logs). Callers check the mod's presence WITHOUT its types first and
; only then call in here. One mod per bridge. Gate: ded-build/pex_outside_types.py.
; Called by SNBaka_FHUInflationModule only, and only with sr_FillHerUp.esp in the load order.

sr_inflateQuest Function _Q() Global
    Return Game.GetFormFromFile(0x000D63, "sr_FillHerUp.esp") as sr_inflateQuest
EndFunction

Bool Function Ready() Global
    Return _Q() != None
EndFunction

; FHU's own max inflation settings, 0.0 = not readable.
Float Function MaxInflation() Global
    sr_inflateQuest srq = _Q()
    If srq && srq.config
        Return srq.config.maxInflation
    EndIf
    Return 0.0
EndFunction

Float Function OralMax() Global
    sr_inflateQuest srq = _Q()
    If srq && srq.config
        Return srq.config.OralmaxInflation
    EndIf
    Return 0.0
EndFunction

Bool Function OralDigestOn() Global
    sr_inflateQuest srq = _Q()
    If srq && srq.sr_OnEventAbsorbSpermOral
        Return srq.sr_OnEventAbsorbSpermOral.GetValue() == 1.0
    EndIf
    Return False
EndFunction

; FHU's keyword says ak is a creature.
Bool Function IsCreature(Actor ak) Global
    sr_inflateQuest srq = _Q()
    Return srq && srq.ActorTypeNPC && !ak.HasKeyword(srq.ActorTypeNPC)
EndFunction

Bool Function FFCumAllowed() Global
    sr_inflateQuest srq = _Q()
    Return srq && srq.IsFFCumAllowed()
EndFunction

; FHU's female / male inflation setting.
Bool Function ReceiverEnabled(Bool abFemale) Global
    sr_inflateQuest srq = _Q()
    If !srq || !srq.config
        Return False
    EndIf
    If abFemale
        Return srq.config.femaleEnabled
    EndIf
    Return srq.config.maleEnabled
EndFunction

Float Function CumAmount(Actor akCummed, Actor akCummer) Global
    sr_inflateQuest srq = _Q()
    If !srq
        Return 0.0
    EndIf
    Actor[] cumSource = New Actor[1]
    cumSource[0] = akCummer
    Return srq.GetCumAmountForActor(akCummed, cumSource)
EndFunction

Float Function CumMult() Global
    sr_inflateQuest srq = _Q()
    If srq
        Return srq.cumMult
    EndIf
    Return 1.0
EndFunction

; FHU's cum effects are on: raises FHU's dialogue modifier like its SexLab path (modMod 30) and says True.
Bool Function BeginPlayerEffects() Global
    sr_inflateQuest srq = _Q()
    If !srq || !srq.sr_CumEffectsEnabled || srq.sr_CumEffectsEnabled.GetValueInt() <= 0
        Return False
    EndIf
    If srq.dialogue
        srq.dialogue.modMod(30)
    EndIf
    Return True
EndFunction

; Queues a fill; the slot, below 0 = none free.
Int Function QueueFill(Actor akCummed, Int aiPool, Float afAmount, String asCallback) Global
    sr_inflateQuest srq = _Q()
    If !srq
        Return -1
    EndIf
    Return srq.QueueActor(akCummed, True, aiPool, afAmount, 3.0, asCallback)
EndFunction

Function RunQueue() Global
    sr_inflateQuest srq = _Q()
    If srq
        srq.InflateQueued()
    EndIf
EndFunction

Function OralOverflow(Actor ak) Global
    sr_inflateQuest srq = _Q()
    If srq
        srq.HandleOralOverflow(ak)
    EndIf
EndFunction

; FHU's player cum effects for the source's race.
Function PlayerEffects(Actor akSource, Int aiPool, Float afVag, Float afAn, Float afOr) Global
    sr_inflateQuest srq = _Q()
    If !srq
        Return
    EndIf
    If srq.ActorTypeNPC && akSource.HasKeyword(srq.ActorTypeNPC)
        srq.ApplyCumEffect(akSource.GetLeveledActorBase().GetRace(), aiPool, afVag, afAn, afOr)
    Else
        Int idx = srq.GetCreatureRaceint(akSource)
        If idx >= 0 && srq.sr_CreatureRaceList
            srq.ApplyCreatureCumEffect(srq.sr_CreatureRaceList.GetAt(idx) as Race, aiPool, afVag, afAn, afOr)
        EndIf
    EndIf
EndFunction
