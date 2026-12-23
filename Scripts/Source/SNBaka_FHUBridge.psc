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

; S535: the game hours FHU holds a load before it starts rolling the hourly expel; -1 = it never expels by itself.
Float Function HoldHours() Global
    sr_inflateQuest srq = _Q()
    If !srq || !srq.config || (srq.sr_OnEventNoDeflation && srq.sr_OnEventNoDeflation.GetValue() == 1.0)
        Return -1.0
    EndIf
    Return srq.config.minInflationTime as Float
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

; FHU-RECV: DeD's ONLY call of FHU's QueueActor (fills and expels). FHU's thread SetUp, which runs inside QueueActor,
; keeps "vaginal" only when SexLab's GetGender says 1; a futa (rank 2 in SexLab's gender faction) - or a female body that
; SexLab holds as anything else - would get her womb's fill or expel moved to the bowels. For that one call the rank
; goes to 1 and straight back (also when FHU has no free slot). Not TreatAsSex: that tells other mods her sex changed.
; Only with the vaginal pool, only for a female body or one held as futa. A plain man keeps FHU's own rule.
Int Function QueueJob(Actor akActor, Bool abInflate, Int aiPool, Float afAmount, Float afTime, String asCallback, Int aiAnimate) Global
    sr_inflateQuest srq = _Q()
    If !srq || !akActor
        Return -1
    EndIf
    Faction gf = None
    Int oldRank = -99
    If Math.LogicalAnd(aiPool, 1) != 0
        gf = SkyrimNet_BakaSL.GenderFaction()
        If gf && akActor.IsInFaction(gf)
            Int r = akActor.GetFactionRank(gf)
            If r != 1 && (r == 2 || akActor.GetLeveledActorBase().GetSex() == 1)
                oldRank = r
                akActor.SetFactionRank(gf, 1)
            EndIf
        EndIf
    EndIf
    Int slot = srq.QueueActor(akActor, abInflate, aiPool, afAmount, afTime, asCallback, aiAnimate)
    If oldRank != -99
        akActor.SetFactionRank(gf, oldRank)
        String job = "expel"
        If abInflate
            job = "fill"
        EndIf
        Debug.Trace("[SNBaka] FHU-RECV organ: " + akActor.GetDisplayName() + " vaginal kept, SexLab rank " + oldRank + " -> 1 -> " + akActor.GetFactionRank(gf) + " for FHU's call (" + job + ", pool " + aiPool + ", slot " + slot + ")")
    EndIf
    Return slot
EndFunction

; Queues a fill; the slot, below 0 = none free.
Int Function QueueFill(Actor akCummed, Int aiPool, Float afAmount, String asCallback) Global
    Return QueueJob(akCummed, True, aiPool, afAmount, 3.0, asCallback, 0)
EndFunction

; S520 (body charts leg 1b, the panel's Evacuate): FHU's own deflate thread for one pool (1 vaginal, 2 anal,
; 4 oral) -- the leak, the drip, the morphs and its events, for the player and NPCs alike. Slot index, -1 = none free.
Int Function QueueExpel(Actor akActor, Int aiPool, Float afAmount, Float afTime) Global
    Return QueueJob(akActor, False, aiPool, afAmount, afTime, "", 1)
EndFunction

; FHU-RECV: FHU's own SexLab climax events (its maintenance registers them at each load, sr_inflateQuest L383-385).
; Held: DeD fills SexLab P+ climaxes itself (only those who receive). Released: FHU decides again - only when FHU itself
; is enabled, as its maintenance would. Through FHU's own script type, so the registration is FHU's own.
Bool Function HoldSLClimax(Bool abHold) Global
    sr_inflateQuest srq = _Q()
    If !srq
        Return False
    EndIf
    If abHold
        srq.UnregisterForModEvent("SexLabOrgasmSeparate")
        srq.UnregisterForModEvent("HookOrgasmStart")
    ElseIf srq.config && srq.config.enabled
        srq.RegisterForModEvent("HookOrgasmStart", "Orgasm")
        srq.RegisterForModEvent("SexLabOrgasmSeparate", "OrgasmSeparate")
    EndIf
    Return True
EndFunction

; FHU's own "enabled" switch.
Bool Function FHUEnabled() Global
    sr_inflateQuest srq = _Q()
    Return srq && srq.config && srq.config.enabled
EndFunction

; FHU's race cum amount x its multiplier (its human formula, GetCumAmountForActor L870), for a giver FHU counts as 0.
Float Function HumanAmount(Actor akGiver) Global
    Return StorageUtil.GetFloatValue(akGiver.GetLeveledActorBase().GetRace(), "sr.inflater.race.cum.amount", 0.75) * CumMult()
EndFunction

; The one-time repair kit and the receivers lane: FHU's own reset of one person (belly, pools, lists; no animation).
Function ResetActor(Actor ak) Global
    sr_inflateQuest srq = _Q()
    If srq && ak
        srq.ResetActor(ak)
    EndIf
EndFunction

; FHU-EVAC: FHU's own plug reading (Devious Devices plugs and SexLab Aroused plugs and beads; FHU needs DD for it):
; 1 vaginal, 2 anal, 3 both (or anal on a man), 0 / -1 none.
Int Function PlugState(Actor akActor) Global
    sr_inflateQuest srq = _Q()
    If !srq || !akActor
        Return -1
    EndIf
    Return srq.isPlugged(akActor)
EndFunction

; FHU-EVAC: FHU's own gag reading: 0 none, 1 a gag that permits oral, 2 gagged.
Int Function GagState(Actor akActor) Global
    sr_inflateQuest srq = _Q()
    If !srq || !akActor
        Return 0
    EndIf
    Return srq.isGagged(akActor)
EndFunction

; S520: FHU is animating this actor already (a natural expel or a fill) -- the panel's evacuation does not interrupt it.
Bool Function IsAnimating(Actor akActor) Global
    sr_inflateQuest srq = _Q()
    Return srq && srq.inflaterAnimatingFaction && akActor.IsInFaction(srq.inflaterAnimatingFaction)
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
