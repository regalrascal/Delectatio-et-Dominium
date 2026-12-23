Scriptname DeD_SlaveTatsHost extends DeD_ModuleHost
{S457 (module separation L3, ruling D1): the SlaveTats module's own host - quest DeD_SlaveTatsHost in DeD_SlaveTats.esp.
Until S457 the module (SNBaka_SlaveTatsModule, Globals) ran on Baka's quest: Baka armed it, ran its ambient cadence,
hosted its LLM actions, its selection ask and its decision. This host does all of that. The executors and gates below
were moved verbatim from SkyrimNet_BakaIntegration (ded-build/s457_slavetats_host.py); they read the same StorageUtil
keys, so they behave the same with or without Baka. Baka's reaction lanes hear these actions through the ModEvent
DeD_ModuleActionFired; Baka's own tattoo tiles reach this host through DeD_ST_Request.}

String Function ModuleID()
    Return "slavetats"
EndFunction

String Function ModuleServices()
    If SNBaka_SlaveTatsModule.Installed()
        Return "tattoo.picker,tattoo.apply"
    EndIf
    Return ""
EndFunction

Actor PlayerRef
Float Property AmbientInterval = 30.0 AutoReadOnly   ; Baka's _ST_AMBIENT_INTERVAL (REV-159)

; "LLM Chooses Tattoo Designs" (was Baka's bTattooSelectAsk; Baka copied its value once - S457 migration)
Bool Property bTattooSelectAsk
    Bool Function Get()
        Return StorageUtil.GetIntValue(None, "DeD.ST.SelectAsk", 1) == 1
    EndFunction
EndProperty

; the selection ask's single pending slot (was Baka's)
Bool   _bTattooAskPending     = False
Float  _fTattooAskSentRT      = 0.0
Actor  _akTattooAskInitiator  = None
Actor  _akTattooAskTarget     = None
String _sTattooAskLane        = ""     ; "llm_action" | "dialogue" | "ownership"
String _sTattooAskHintSection = ""
String _sTattooAskHintName    = ""
Actor  _akTurnVictor          = None   ; DeD Defeat: the victor of the act in flight
Bool   _bDaemonFire           = False  ; Baka's ambient daemon fired this act (its lanes stay quiet, as before)

; ---- arming ----
Function OnModuleArm(Bool abLoad)
    PlayerRef = Game.GetPlayer()
    SNBaka_SlaveTatsModule.Arm()
    _GenderVersion()   ; S544
    RegisterForModEvent("DeD_ST_Request",        "OnDeDSTRequest")
    RegisterForModEvent("DeD_ST_MenuChoice",     "OnDeDSTMenuChoice")
    RegisterForModEvent("DeD_DownedVictorJoin",  "OnDeDVictorJoinST")
    RegisterForModEvent("DeD_DownedVictorAct",   "OnDeDVictorActST")
    RegisterForModEvent("SlaveTats-added",       "OnSlaveTatsAdded")   ; S457 L5 (was DeD_MCM, S386)
    RegisterForSingleUpdate(AmbientInterval)
    Debug.Trace("[DeD_ST] host armed (load " + abLoad + "): SlaveTats " + SNBaka_SlaveTatsModule.Installed() \
        + ", select ask " + bTattooSelectAsk + " -- S457")
EndFunction

; S462 (user: "make sure there are no issues created by rearranging the module code"): the host, its services and the S459
; marks scan. Reads only (the scan cache is refreshed, nothing else changes).
Function RunSelfTest()
    Actor p = Game.GetPlayer()
    DeD_SelfTest.Check("T01.registry", DeDService.ModuleActive("slavetats") && DeDService.ModuleHost("slavetats") == Self, "the SlaveTats module is registered with DeDService and hosts itself -- S462")
    If !SNBaka_SlaveTatsModule.Installed()
        DeD_SelfTest.Check("T02.services", !DeDService.HasService("tattoo.apply"), "SlaveTats is not installed: no tattoo service is offered")
        DeD_SelfTest.Skip("T03-T06", "SlaveTats not installed")
        Return
    EndIf
    DeD_SelfTest.Check("T02.services", DeDService.HasService("tattoo.picker") && DeDService.HasService("tattoo.apply") && DeDService.ServiceHost("tattoo.apply") == Self, "the tattoo services point at this host")
    ; T03 S459: the cell's living adults in one native call
    Actor[] peers = DeDService.STCellPeers(p)
    Int n = 0
    If peers
        n = peers.Length
    EndIf
    Int bad = 0
    Int i = 0
    While i < n
        If peers[i] && (peers[i].IsDead() || peers[i].IsChild())
            bad += 1
        EndIf
        i += 1
    EndWhile
    DeD_SelfTest.Check("T03.peers", n <= 64 && bad == 0, n + " living adult(s) in your cell from one native call (" + bad + " dead or children)")
    ; T04 / T05 S459: get_ded_marks answers, and a second render within 10 s reuses the cell scan
    Actor subj = DeD_SelfTest._NearestNPC(p)
    If !subj
        subj = p
    EndIf
    StorageUtil.UnsetFloatValue(None, "SNBaka.ST.Peer.RT")
    Float t0 = Utility.GetCurrentRealTime()
    String m1 = SNBaka_SlaveTatsModule.GetDedMarks(subj)
    Float t1 = Utility.GetCurrentRealTime() - t0
    Float rt1 = StorageUtil.GetFloatValue(None, "SNBaka.ST.Peer.RT", -1.0)
    t0 = Utility.GetCurrentRealTime()
    String m2 = SNBaka_SlaveTatsModule.GetDedMarks(subj)
    Float t2 = Utility.GetCurrentRealTime() - t0
    DeD_SelfTest.Check("T04.marks", StringUtil.Find(m1, "{\"present\": ") == 0 && m1 == m2, "get_ded_marks on " + subj.GetDisplayName() + " answers: " + StringUtil.Substring(m1, 0, 80))
    DeD_SelfTest.Check("T05.marks-cache", rt1 == StorageUtil.GetFloatValue(None, "SNBaka.ST.Peer.RT", -1.0), "the second render reused the scan, if one was needed (scan stamp " + rt1 + "; first " + t1 + " s, second " + t2 + " s)")
    String a1 = SNBaka_SlaveTatsModule.GetDedMarksAny(p)
    DeD_SelfTest.Check("T06.marks-any", StringUtil.Find(a1, "{") == 0, "get_ded_marks_any answers: " + StringUtil.Substring(a1, 0, 80))
EndFunction

; ---- the ambient exposure pass (was Baka's decoupled 30 s cadence, REV-159) ----
Event OnUpdate()
    ; S499: SlaveTats absent or the module / Observe off -> nothing to do; look again in 120 s instead of 30 s
    ; (a setting switched back on is picked up then, and every load re-arms at 30 s).
    If !PlayerRef || !bEnabled || StorageUtil.GetIntValue(PlayerRef, "SNBaka.ST.Enabled", 1) != 1 || !SNBaka_SlaveTatsModule.Installed()
        RegisterForSingleUpdate(120.0)
        Return
    EndIf
    SNBaka_SlaveTatsModule.KickDueAutoDescribe()    ; S499 (B3): a description ask queued by a prompt render
    If StorageUtil.GetIntValue(PlayerRef, "SNBaka.ST.Observe", 1) == 1
        SNBaka_SlaveTatsModule.AmbientExposurePass()
        RegisterForSingleUpdate(AmbientInterval)
    Else
        RegisterForSingleUpdate(120.0)
    EndIf
EndEvent

; ---- Baka's reaction lanes hear the action (Baka answers when installed; nobody else listens) ----
Function _LaneFan(Actor akInitiator, Actor akTarget, String asAction)
    If !akInitiator || !akTarget || akInitiator == akTarget || _bDaemonFire
        Return
    EndIf
    Int h = ModEvent.Create("DeD_ModuleActionFired")
    If h
        ModEvent.PushForm(h, akInitiator)
        ModEvent.PushForm(h, akTarget)
        ModEvent.PushString(h, asAction)
        ModEvent.Send(h)
    EndIf
EndFunction

; S468: a Director down (DeD.DirectorDown, the Framework's key) takes directed actions only.
Bool Function _DirectorDownRefused(Actor akInitiator, Actor akTarget, String asSite)
    If akTarget && StorageUtil.GetIntValue(akTarget, "DeD.DirectorDown", 0) != 0 && !(akInitiator && DeDService.DirectorDirected(akInitiator))
        Debug.Trace("[DeD_ST] " + asSite + " refused: " + akTarget.GetDisplayName() + " is down by the Director - only directed actions reach them -- S468")
        Return True
    EndIf
    Return False
EndFunction

; S468: a directed action's refusal is named on screen (the user: "a papyrus message to tell which setting caused the
; action to fail").
Function _DirSay(Actor akInitiator, String asWhy)
    If akInitiator && DeDService.DirectorDirected(akInitiator)
        Debug.Notification("Director: " + akInitiator.GetDisplayName() + " can't do that: " + asWhy + ".")
        Debug.Trace("[DeD_ST] directed action REFUSED: " + asWhy + " -- S468")
    EndIf
EndFunction

Bool Function _IsLocked(Actor akActor)
    Return StorageUtil.GetIntValue(akActor, "SNBaka.Locked", 0) == 1
EndFunction

; ---- the menu pick (the Baka DLL still dispatches it to Baka's _ST_MenuChoice, which forwards it here until L4) ----
Event OnDeDSTMenuChoice(String asSlot, String asSection, String asName)
    Debug.Trace("[DeD_ST] menu choice: slot=" + asSlot + " section=" + asSection + " name=" + asName + " -- S457")
    If asSlot == "picker"
        SNBaka_SlaveTatsModule.PickerChoice(asSection, asName)
    Else
        SNBaka_SlaveTatsModule.SetChoice(asSlot, asSection, asName)
    EndIf
EndEvent

; ---- S457 L5: SlaveTats' own event (another mod applied a mark) and SkyrimNet's describe answer, both formerly on DeD_MCM ----
Event OnSlaveTatsAdded(String asSection, String asName, Form akTarget)
    SNBaka_SlaveTatsModule.OnForeignApplied(asSection, asName, akTarget as Actor)
EndEvent

Function OnTattooDescribed(String response, Int success)
    Debug.Trace("[DeD_ST] describe answer (success " + success + ") on the SlaveTats host -- S457 L5")
    SNBaka_SlaveTatsModule.OnAutoDescribed(response, success)
EndFunction

; ---- Baka's own tattoo tiles and lanes (ModEvent DeD_ST_Request: op, caster, victim, reason) ----
Event OnDeDSTRequest(String asOp, Form akCaster, Form akVictim, String asReason)
    Actor c = akCaster as Actor
    Actor v = akVictim as Actor
    Debug.Trace("[DeD_ST] request " + asOp + " (" + asReason + "): " + c + " -> " + v + " -- S457")
    If asOp == "refresh_packs"   ; S457 L5: the MCM's SlaveTats page
        SNBaka_SlaveTatsModule.RefreshPacks()
        Debug.Notification("SlaveTats: pack list refreshed - " + StorageUtil.GetIntValue(Game.GetPlayer(), "SNBaka.ST.SectionCount", 0) + " sections visible.")
        Return
    ElseIf asOp == "open_set_menu"
        SNBaka_SlaveTatsModule.OpenSetMenu()
        Return
    EndIf
    If !v
        Return
    EndIf
    If asOp == "remove_all"
        SNBaka_SlaveTatsModule.RemoveAllFromActor(v, asReason)
    ElseIf asOp == "open_picker"
        SNBaka_SlaveTatsModule.OpenPickerFor(v, c)
    ElseIf asOp == "forced_makeup"
        SNBaka_SlaveTatsModule.ForcedMakeup(c, v)
    ElseIf asOp == "forced_tattoo"
        ForcedTattoo(c, v, asReason == "visible")
    ElseIf asOp == "apply_tattoo"   ; Baka's ambient daemon (downed-family subset)
        _bDaemonFire = asReason == "daemon"
        ApplyTattoo_Execute(c, v)
        _bDaemonFire = False
    EndIf
EndEvent

; The forced tattoo itself (Baka's _ForcedTattoo_Execute keeps its gates and asks for this; DeD Defeat's victor act
; comes here directly). Register entry 28 wording of record (user-approved), moved from Baka unchanged.
Bool Function ForcedTattoo(Actor akCaster, Actor akVictim, Bool abVisible)
    If !akCaster || !akVictim
        Return False
    EndIf
    If SNBaka_SlaveTatsModule.ForcedTattoo(akCaster, akVictim, abVisible)
        SkyrimNetApi.RegisterEvent("sdb_forced_tattoo", \
            akCaster.GetDisplayName() + " forces a tattoo onto the downed " + akVictim.GetDisplayName() + ", marking their skin where everyone can see.", \
            akCaster, akVictim)
        _Log("[DeD_ST] ForcedTattoo: APPLIED -> sdb_forced_tattoo cue fired (entry-28 wording of record) -- S457")
        Return True
    EndIf
    _Log("[DeD_ST] ForcedTattoo: service refused (reason-coded trace above) -- S457")
    Return False
EndFunction

; ---- DeD Defeat's victor acts "tattoo" and "makeup" (S351 / S377 AC4, moved from Baka's OnDeDVictorAct) ----
Event OnDeDVictorJoinST(String asEventName, String asStrArg, Float afNumArg, Form akSender)
    If akSender as Actor
        _akTurnVictor = akSender as Actor
    EndIf
EndEvent

Event OnDeDVictorActST(String asEventName, String asStrArg, Float afNumArg, Form akSender)
    If asStrArg != "tattoo" && asStrArg != "makeup"
        Return
    EndIf
    Actor target = akSender as Actor
    Actor v = _akTurnVictor
    _akTurnVictor = None
    String doneOk = "1"
    String doneWhat = ""
    If !target || !v
        Debug.Trace("[DeD_ST] victor outcome " + asStrArg + " ignored: no target or victor -- S457")
        doneOk = "0"
    ElseIf _ChildBoundaryRefused(v, target, "VictorAct")
        doneOk = "0"
    ElseIf asStrArg == "tattoo"
        StorageUtil.SetStringValue(target, "SNBaka.ST.LastForced", "")
        _LaneFan(v, target, "ForcedTattoo")   ; as Baka's _ForcedTattoo_Execute did
        If _IsDownedAny(target)
            ForcedTattoo(v, target, True)
        EndIf
        doneWhat = StorageUtil.GetStringValue(target, "SNBaka.ST.LastForced", "")
        If doneWhat == ""
            doneOk = "0"
        EndIf
    Else
        Bool ok = SNBaka_SlaveTatsModule.ForcedMakeup(v, target, True)
        doneWhat = StorageUtil.GetStringValue(target, "SNBaka.ST.LastForced", "")
        If !ok
            doneOk = "0"
        EndIf
    EndIf
    If target
        target.SendModEvent("DeD_DownedVictorActDone", asStrArg + "|" + doneOk + "|" + doneWhat)
    EndIf
    Debug.Trace("[DeD_ST] victor outcome done: " + asStrArg + " ok=" + doneOk + " " + doneWhat + " -- S457")
EndEvent

; ============================================================
; The LLM actions (regalrascal.slavetats/actions/*.yaml) and the selection ask - moved verbatim from Baka (S457)
; ============================================================

Function ApplyTattoo_Execute(Actor akInitiator, Actor akTarget)
    Debug.Trace("[DeD_ST] ApplyTattoo_Execute on the SlaveTats host -- S457")
    If _DirectorDownRefused(akInitiator, akTarget, "ApplyTattoo")   ; S468
        Return
    EndIf
    If akTarget == PlayerRef && !_PlayerTargetAdmitted(akInitiator, akTarget, "ApplyTattoo", "tattoo @")   ; S467b: the player's check, before the lane
        Return
    EndIf
    _LaneFan(akInitiator, akTarget, "ApplyTattoo") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)
    If !akTarget || !SNBaka_SlaveTatsModule.Installed()
        Return
    EndIf
    If _DeDEncounterRefused("ApplyTattoo", akInitiator, akTarget)   ; S380 A4: DeD's own "tattoo" outcome decides in a party defeat
        _DirSay(akInitiator, "a DeD Defeat encounter decides for them")
        Return
    EndIf
    ; REV-164 downed-gate (user ruling): the LLM apply lane requires the target
    ; to be downed.
    If !_IsDownedAny(akTarget)
        _Log("[SNBaka] ApplyTattoo REFUSE [notdowned]: " + akTarget.GetDisplayName() + " is not downed -- LLM apply lane gated (REV-164)")
        _DirSay(akInitiator, akTarget.GetDisplayName() + " must be down first (tick Down first, or use Knock Down)")
        Return
    EndIf
    If _ChildBoundaryRefused(akInitiator, akTarget, "ApplyTattoo")
        _DirSay(akInitiator, "a child is involved")
        Return
    EndIf
    ; [REV-178e] event-makeup exclusion (see header): pack-curated pick only.
    ; [REV-178e rider 2] body-compat (male whitelist) pre-screened in the pick.
    ; [REV-178e rider 4 / S250] SELECTION ASK (default ON): instead of picking
    ; locally, the director LLM is shown the target's real curated roster
    ; (CuratedPackText) + scene context and CHOOSES. Params are none here
    ; (llm_action). Fail paths all fail-open (ruling 1: random curated pick,
    ; never a silent no-op). OFF = the rider-2 local pick below verbatim.
    If bTattooSelectAsk
        If _TattooSelectAsk(akInitiator, akTarget, "llm_action", "", "")
            Return    ; dispatched - the callback owns apply/degrade
        EndIf
        _Log("[SNBaka] ApplyTattoo ask DISPATCH-REFUSED - fail-open degrade (ruling 1) -- REV-178e rider 4")
        _TattooAskDegrade(akTarget, "llm_action", "", "")
        Return
    EndIf
    String[] pick = SNBaka_SlaveTatsModule.CuratedLLMPick(akTarget)
    If pick.Length < 2 || pick[0] == "" || pick[1] == ""
        _Log("[SNBaka] ApplyTattoo REFUSE [nopacks/noeligible]: no usable non-event body-compatible pack entry (SkyrimNet Spank + configured degradation sets excluded) -- REV-178e")
        _DirSay(akInitiator, "no installed tattoo fits " + akTarget.GetDisplayName())
        Return
    EndIf
    _Log("[SNBaka] ApplyTattoo APPLY (lane=llm_action, who picked: module curated pick '" + pick[1] + "' (" + pick[0] + ")) on " + akTarget.GetDisplayName() + " -- REV-178e")
    _ApplyOrRetry(akTarget, pick[0], pick[1], -1, "llm_action")   ; S470b
EndFunction

Function RemoveTattoos_Execute(Actor akInitiator, Actor akTarget)
    Debug.Trace("[DeD_ST] RemoveTattoos_Execute on the SlaveTats host -- S457")
    If _DirectorDownRefused(akInitiator, akTarget, "RemoveTattoos")   ; S468
        Return
    EndIf
    If akTarget == PlayerRef && !_PlayerTargetAdmitted(akInitiator, akTarget, "RemoveTattoos", "remove # tattoos")   ; S467b
        Return
    EndIf
    _LaneFan(akInitiator, akTarget, "RemoveTattoos") ; [REV-174f Leg 4.2] neutral fanned lane (LLM/player-initiated; daemon fires suppressed)
    If !akTarget || !SNBaka_SlaveTatsModule.Installed()
        Return
    EndIf
    SNBaka_SlaveTatsModule.RemoveAllFromActor(akTarget, "llm_action")
EndFunction

Function CommandTattoo_Execute(Actor akInitiator, Actor akTarget, String asSection, String asName, String asColor)
    ; S470 (the split; user: "The tattoo split is approved"): the AskTattoo action - the initiator asks the target to wear
    ; the initiator's mark. The player asking an NPC who agrees is AgreeTattoo (AgreeTattoo_Execute) now.
    Debug.Trace("[DeD_ST] CommandTattoo_Execute (the AskTattoo action) on the SlaveTats host -- S470")
    If _DirectorDownRefused(akInitiator, akTarget, "AskTattoo")   ; S468
        Return
    EndIf
    _Log("[SNBaka] AskTattoo ENTER: initiator=" + akInitiator + " target=" + akTarget + " pick=" + asSection + "/" + asName + " color=" + asColor + " -- S470")
    If !akInitiator || !akTarget || !SNBaka_SlaveTatsModule.Installed()
        _Log("[SNBaka] AskTattoo REFUSE [null]: null actor or SlaveTats absent -- REV-156")
        Return
    EndIf
    If akTarget == akInitiator
        If akInitiator != PlayerRef   ; seen 2026-12-06: Ronja accepted the player's ask naming herself as the target
            Debug.Trace("[SNBaka] AskTattoo: " + akInitiator.GetDisplayName() + " named themselves as the target - read as AgreeTattoo -- S470")
            AgreeTattoo_Execute(akInitiator)
        EndIf
        Return
    EndIf
    If _DeDEncounterRefused("AskTattoo", akInitiator, akTarget)   ; S380 A4
        Return
    EndIf
    If _ChildBoundaryRefused(akInitiator, akTarget, "AskTattoo")
        _Log("[SNBaka] AskTattoo REFUSE [child-boundary] -- REV-156")
        Return
    EndIf
    If _IsDownedAny(akTarget)
        _Log("[SNBaka] AskTattoo REFUSE [downed]: " + akTarget.GetDisplayName() + " is downed - the forced lane owns downed targets -- REV-156")
        _DirSay(akInitiator, akTarget.GetDisplayName() + " is down - that is Force Tattoo")
        Return
    EndIf
    Bool askedPlayer = False
    If akTarget == PlayerRef
        ; S470 (user: "If an NPC uses it on the player, then the SL style popup should deploys to ask for approval"): the
        ; Framework's box (Allow / Refuse / Refuse silently) always asks, a direction included - the answer is the
        ; player's. "NPCs May Target You" Off refuses first, unless directed (the Director overrules the setting).
        If DeD_ModuleHost.PlayerTargetPolicy() == 0 && !DeDService.DirectorDirected(akInitiator)
            _Log("[SNBaka] AskTattoo REFUSE [policy-refused]: NPCs May Target You is Off -- S470")
            Return
        EndIf
        If !DeD_ModuleHost.PlayerAsk(akInitiator, "tattoo @", "AskTattoo")
            Debug.Trace("[SNBaka] AskTattoo: the player refused " + akInitiator.GetDisplayName() + "'s tattoo -- S470")
            Return
        EndIf
        Debug.Trace("[SNBaka] AskTattoo: the player allowed " + akInitiator.GetDisplayName() + "'s tattoo - the design is chosen next -- S470")
        askedPlayer = True
    EndIf
    _LaneFan(akInitiator, akTarget, "AskTattoo") ; [REV-174f Leg 4.2] neutral fanned lane; S470: after the player's answer
    If !askedPlayer
        Int iRank = akTarget.GetRelationshipRank(akInitiator)
        Float fConf = akTarget.GetActorValue("Confidence")
        If iRank < 1 && fConf > 1.0
            _Log("[SNBaka] AskTattoo REFUSE [dialogue-gate-refused]: " + akTarget.GetDisplayName() + " is neither submissive toward (rank=" + iRank + ") nor intimidated by (confidence=" + fConf + ") " + akInitiator.GetDisplayName() + " -- REV-156 3.4 gate")
            _DirSay(akInitiator, akTarget.GetDisplayName() + " refuses: not submissive to or cowed by " + akInitiator.GetDisplayName())
            Return
        EndIf
    EndIf
    ; [REV-178e rider 3 / S249] PLAYER-SUGGESTS PANEL ROUTE (user ruling):
    ; when the player is the initiator, the dominance gate passing = the target
    ; "agrees" (submissive or cowed) -- hand the actual design choice to the
    ; PLAYER: open the actor-bound picker (the downed-menu Apply Tattoo flow;
    ; the pick applies via PickerChoice, mode "picker"). NPC-initiated keeps
    ; the auto-apply leg. Degrade: picker unavailable -> fall through to the
    ; LLM-parameter auto-apply below.
    If akInitiator == PlayerRef && SNBaka_SlaveTatsModule.PickerAvailable()
        _Log("[SNBaka] AskTattoo PANEL (lane=dialogue, player-initiated): dominance gate passed by " + akTarget.GetDisplayName() + " - opening actor-bound picker (player picks the design) -- REV-178e rider 3")
        SNBaka_SlaveTatsModule.OpenWillingFor(akTarget, akInitiator)   ; S316: the willing menu (agreement recorded)
        Return
    EndIf
    ; [REV-178e rider 4 / S250] SELECTION ASK on the AUTO-APPLY leg (NPC
    ; commands a design, or player-initiated but the picker was unavailable):
    ; the action's (section, name) params become HINTS surfaced to the
    ; director ask instead of being applied directly; the director picks a
    ; real design from the target's installed curated roster. Degrades keep
    ; the rider-2 shape (ValidatePickCurated on the hints). The
    ; player-initiated PICKER route above is untouched (no LLM in that lane).
    If bTattooSelectAsk
        If _TattooSelectAsk(akInitiator, akTarget, "dialogue", asSection, asName)
            Return    ; dispatched - the callback owns apply/degrade
        EndIf
        _Log("[SNbaka] AskTattoo ask DISPATCH-REFUSED - rider-2 degrade -- REV-178e rider 4")
        _TattooAskDegrade(akTarget, "dialogue", asSection, asName)
        Return
    EndIf
    ; [REV-178e rider 2] curated validation replaces raw ValidatePick: event
    ; sections (SkyrimNet Spank + configured degradation sets) are excluded and
    ; body-compat is pre-screened (curate-before-pick; the choke point remains).
    String[] pick = SNBaka_SlaveTatsModule.ValidatePickCurated(akTarget, asSection, asName)
    If pick.Length < 2 || pick[0] == "" || pick[1] == ""
        _Log("[SNBaka] AskTattoo REFUSE [nopacks/noeligible]: no usable non-event body-compatible pack entry -- REV-178e")
        Return
    EndIf
    Int iColor = -1
    If asColor != ""
        iColor = SNBaka_SlaveTatsModule._HexToInt(asColor)
    EndIf
    _Log("[SNBaka] AskTattoo APPLY (lane=dialogue, who picked: LLM pick " + asSection + "/" + asName + " color=" + asColor + " -> resolved '" + pick[1] + "' (" + pick[0] + ") on " + akTarget.GetDisplayName() + ") -- REV-156")
    _ApplyOrRetry(akTarget, pick[0], pick[1], iColor, "dialogue")   ; S470b
EndFunction

; S470: the Director's Ask to Tattoo (two actors: the Director's own lane calls the executor with the pair only).
Function AskTattoo_Execute(Actor akInitiator, Actor akTarget)
    CommandTattoo_Execute(akInitiator, akTarget, "", "", "")
EndFunction

; S470 AgreeTattoo (S316's shape A, split out of AskTattoo; user: "The tattoo split is approved"): the speaker agrees to be
; tattooed by the player, who asked; the speaker's tattoo menu opens and the player chooses the designs. Their own action
; firing is the consent.
Function AgreeTattoo_Execute(Actor akInitiator)
    Debug.Trace("[DeD_ST] AgreeTattoo_Execute on the SlaveTats host -- S470")
    If !akInitiator || akInitiator == PlayerRef || !SNBaka_SlaveTatsModule.Installed()
        Debug.Trace("[SNBaka] AgreeTattoo REFUSE [null]: no NPC speaker, or SlaveTats absent -- S470")
        Return
    EndIf
    If _DirectorDownRefused(akInitiator, PlayerRef, "AgreeTattoo")
        Return
    EndIf
    If _DeDEncounterRefused("AgreeTattoo", akInitiator, PlayerRef)
        Return
    EndIf
    If _ChildBoundaryRefused(PlayerRef, akInitiator, "AgreeTattoo")
        Debug.Trace("[SNBaka] AgreeTattoo REFUSE [child-boundary] -- S470")
        Return
    EndIf
    If _IsDownedAny(akInitiator)
        Debug.Trace("[SNBaka] AgreeTattoo REFUSE [downed]: " + akInitiator.GetDisplayName() + " is downed - the forced lane owns downed targets -- S470")
        Return
    EndIf
    Float age = Utility.GetCurrentRealTime() - StorageUtil.GetFloatValue(PlayerRef, "SNBaka.ST.AgreedAt", -1000.0)
    If StorageUtil.GetFormValue(PlayerRef, "SNBaka.ST.Agreed") == akInitiator && age >= 0.0 && age < 60.0
        Debug.Trace("[SNBaka] AgreeTattoo: " + akInitiator.GetDisplayName() + " agreed in the last minute (the menu opened then) - not opened twice -- S470")
        Return
    EndIf
    If SNBaka_SlaveTatsModule.PickerAvailable()
        Debug.Trace("[SNBaka] AgreeTattoo AGREED: " + akInitiator.GetDisplayName() + " agrees to the player's tattoo - opening the willing menu -- S470")
        SNBaka_SlaveTatsModule.OpenWillingFor(akInitiator, PlayerRef)
    Else
        Debug.Trace("[SNBaka] AgreeTattoo AGREED but no menu available - nothing applied -- S470")
    EndIf
EndFunction

Function MarkPlayer_Execute(Actor akInitiator, String asSection, String asName, String asColor)
    Debug.Trace("[DeD_ST] MarkPlayer_Execute on the SlaveTats host -- S457")
    _Log("[SNBaka] MarkPlayer ENTER: initiator=" + akInitiator + " pick=" + asSection + "/" + asName + " color=" + asColor + " -- REV-156")
    If !akInitiator || !SNBaka_SlaveTatsModule.Installed()
        _Log("[SNBaka] MarkPlayer REFUSE [null]: null initiator or SlaveTats absent -- REV-156")
        Return
    EndIf
    If _DirectorDownRefused(akInitiator, PlayerRef, "MarkPlayer")   ; S468
        Return
    EndIf
    If _DeDEncounterRefused("MarkPlayer", akInitiator, PlayerRef)   ; S380 A4
        Return
    EndIf
    If !PlayerRef
        _Log("[SNBaka] MarkPlayer REFUSE [null]: PlayerRef unset -- REV-156")
        Return
    EndIf
    If _ChildBoundaryRefused(akInitiator, PlayerRef, "MarkPlayer")
        _Log("[SNBaka] MarkPlayer REFUSE [child-boundary] -- REV-156")
        Return
    EndIf
    If !DeDService.DirectorDirected(akInitiator) && !DeDService.PairAllowed(SNBaka_SlaveTatsModule.PairSetting(), akInitiator, PlayerRef)   ; S544
        Debug.Trace("[DeD_ST] who with whom REFUSED MarkPlayer: " + akInitiator.GetDisplayName() + " -> " + PlayerRef.GetDisplayName() + " (who with whom: " + DeDService.PairWords(SNBaka_SlaveTatsModule.PairSetting()) + ") -- S544")
        Return
    EndIf
    If !_PlayerTargetAdmitted(akInitiator, PlayerRef, "MarkPlayer", "mark @ with a tattoo")   ; S467b the Ask phrase
        _Log("[SNBaka] MarkPlayer REFUSE [policy-refused]: central player-target policy OFF (the L~1452 daemon precedent class) -- REV-156")
        Return
    EndIf
    ; [REV-178e rider 4 / S250] SELECTION ASK on the ownership lane: the
    ; NPC's (section, name) params become HINTS to the director ask; the
    ; director picks a real design from the player's installed curated roster
    ; (event-makeup + body-compat excluded by the packList builder). Degrade
    ; = rider-2 ValidatePickCurated on the hints. OFF = rider-2 below verbatim.
    If bTattooSelectAsk
        If _TattooSelectAsk(akInitiator, PlayerRef, "ownership", asSection, asName)
            Return    ; dispatched - the callback owns apply/degrade
        EndIf
        _Log("[SNbaka] MarkPlayer ask DISPATCH-REFUSED - rider-2 degrade -- REV-178e rider 4")
        _TattooAskDegrade(PlayerRef, "ownership", asSection, asName)
        Return
    EndIf
    ; [REV-178e rider 2] curated validation replaces raw ValidatePick: event
    ; sections excluded + body-compat pre-screened (curate-before-pick).
    String[] pick = SNBaka_SlaveTatsModule.ValidatePickCurated(PlayerRef, asSection, asName, SNBaka_SlaveTatsModule.MethodForLane("ownership"))
    If pick.Length < 2 || pick[0] == "" || pick[1] == ""
        _Log("[SNBaka] MarkPlayer REFUSE [nopacks/noeligible]: no usable non-event body-compatible pack entry -- REV-178e")
        Return
    EndIf
    Int iColor = -1
    If asColor != ""
        iColor = SNBaka_SlaveTatsModule._HexToInt(asColor)
    EndIf
    _Log("[SNBaka] MarkPlayer APPLY (lane=ownership, who picked: NPC LLM pick " + asSection + "/" + asName + " color=" + asColor + " -> resolved '" + pick[1] + "' (" + pick[0] + ") on the player) -- REV-156")
    _ApplyOrRetry(PlayerRef, pick[0], pick[1], iColor, "ownership")   ; S470b
EndFunction

Function ApplyMakeup_Execute(Actor akInitiator, Actor akTarget)
    Debug.Trace("[DeD_ST] ApplyMakeup_Execute on the SlaveTats host -- S457")
    If _DirectorDownRefused(akInitiator, akTarget, "ApplyMakeup")   ; S468
        Return
    EndIf
    If akTarget == PlayerRef && !_PlayerTargetAdmitted(akInitiator, akTarget, "ApplyMakeup", "put makeup on @")   ; S467b
        Return
    EndIf
    _LaneFan(akInitiator, akTarget, "ApplyMakeup")
    If !akInitiator || !akTarget || !SNBaka_SlaveTatsModule.Installed()
        Debug.Trace("[SNBaka] ApplyMakeup REFUSE [null/absent] (S316)")
        Return
    EndIf
    If _DeDEncounterRefused("ApplyMakeup", akInitiator, akTarget)   ; S380 A4
        Return
    EndIf
    If _ChildBoundaryRefused(akInitiator, akTarget, "ApplyMakeup")
        Return
    EndIf
    If _IsDownedAny(akTarget)
        Debug.Trace("[SNBaka] ApplyMakeup REFUSE [downed]: " + akTarget.GetDisplayName() + " (S316)")
        Return
    EndIf
    Bool ok = SNBaka_SlaveTatsModule.WillingMakeup(akTarget)
    Debug.Trace("[SNBaka] ApplyMakeup: " + akInitiator.GetDisplayName() + " -> " + akTarget.GetDisplayName() + " applied=" + ok + " (S316)")
EndFunction

; S470b (the [REV-240] test: SlaveTats refused 'I'm just a submissive bitch with..(thighright)' (Futa Submissive) on
; Karlac, an entry DeD's walk lists; user: "Yes, it should." try another design): a refused design is skipped and up to
; 3 other curated designs for the same lane are tried, each logged. True = a design landed.
Bool Function _ApplyOrRetry(Actor akTarget, String asSection, String asName, Int aiColor, String asLane)
    If SNBaka_SlaveTatsModule.ApplyTattoo(akTarget, asSection, asName, aiColor, True, asLane)
        Return True
    EndIf
    String tried = "|" + asSection + "/" + asName + "|"
    Int fails = 1
    Int draws = 0
    While fails < 4 && draws < 12
        draws += 1
        String[] alt = SNBaka_SlaveTatsModule.CuratedLLMPick(akTarget, SNBaka_SlaveTatsModule.MethodForLane(asLane))
        If alt.Length < 2 || alt[0] == "" || alt[1] == ""
            draws = 12
        ElseIf StringUtil.Find(tried, "|" + alt[0] + "/" + alt[1] + "|") < 0
            tried += alt[0] + "/" + alt[1] + "|"
            Debug.Trace("[SNBaka] tattoo RETRY " + fails + ": SlaveTats refused the last design - trying '" + alt[1] + "' (" + alt[0] + ") on " + akTarget.GetDisplayName() + " -- S470b")
            If SNBaka_SlaveTatsModule.ApplyTattoo(akTarget, alt[0], alt[1], aiColor, True, asLane)
                Debug.Trace("[SNBaka] tattoo RETRY landed '" + alt[1] + "' (" + alt[0] + ") after " + fails + " refusal(s) -- S470b")
                Return True
            EndIf
            fails += 1
        EndIf
    EndWhile
    Debug.Trace("[SNBaka] tattoo RETRY gave up: SlaveTats refused " + fails + " design(s) on " + akTarget.GetDisplayName() + " (lane " + asLane + ") - SlaveTats' pack cache (rebuild it in its MCM) or a full body area are the usual causes -- S470b")
    Return False
EndFunction

Function _TattooAskDegrade(Actor akTarget, String asLane, String asHintSection, String asHintName)
    String[] pick
    If asLane == "llm_action"
        pick = SNBaka_SlaveTatsModule.CuratedLLMPick(akTarget)
    Else
        pick = SNBaka_SlaveTatsModule.ValidatePickCurated(akTarget, asHintSection, asHintName, SNBaka_SlaveTatsModule.MethodForLane(asLane))
    EndIf
    If pick.Length < 2 || pick[0] == "" || pick[1] == ""
        _Log("[SNbaka] tattoo-select degrade REFUSE [nopacks/noeligible] (lane=" + asLane + ") -- REV-178e rider 4")
        Return
    EndIf
    _Log("[SNbaka] tattoo-select DEGRADE APPLY (lane=" + asLane + ", who picked: fallback '" + pick[1] + "' (" + pick[0] + "), color=black 0x000000) on " + akTarget.GetDisplayName() + " -- REV-178e rider 4")
    _ApplyOrRetry(akTarget, pick[0], pick[1], 0x000000, asLane)   ; S470b
EndFunction

Bool Function _TattooSelectAsk(Actor akInitiator, Actor akTarget, String asLane, String asHintSection, String asHintName)
    If !akTarget
        Return False
    EndIf
    Float now = Utility.GetCurrentRealTime()
    If _bTattooAskPending && (now - _fTattooAskSentRT) < 30.0
        _Log("[SNbaka] tattoo-select ask already PENDING (lane=" + _sTattooAskLane + ") - duplicate lane=" + asLane + " degrades immediately -- REV-178e rider 4")
        Return False
    EndIf
    _bTattooAskPending = False    ; stale slot (>=30s, callback lost): reclaim
    String sWhy = "forced onto a downed, helpless character"
    If asLane == "dialogue"
        sWhy = "commanded in conversation on a submissive or cowed character"
    ElseIf asLane == "ownership"
        sWhy = "an NPC asserting ownership by marking the player"
    EndIf
    String sHint = "none"
    If asHintSection != ""
        sHint = asHintSection + " / " + asHintName
    EndIf
    String sSex = "female"
    If akTarget.GetActorBase().GetSex() == 0
        sSex = "male"
    EndIf
    String sWear = SNBaka_SlaveTatsModule.CuratedAppliedText(akTarget)
    If sWear == ""
        sWear = "nothing (this module)"
    EndIf
    String sPack = SNBaka_SlaveTatsModule.CuratedPackText(akTarget, 2400, SNBaka_SlaveTatsModule.MethodForLane(asLane))
    If sPack == ""
        _Log("[SNbaka] tattoo-select ask REFUSED [nopacks]: CuratedPackText empty - nothing to show the director -- REV-178e rider 4")
        Return False
    EndIf
    ; S470 (the [REV-240] test: "Wait, you didn't provide the packList"): every value JSON-escaped - a quote in a tattoo
    ; description broke the whole context, and no variable of the prompt rendered.
    String ctx = "{\"initiatorName\":" + SNBaka_SlaveTatsModule._Q(akInitiator.GetDisplayName()) + ",\"targetName\":" + SNBaka_SlaveTatsModule._Q(akTarget.GetDisplayName()) + ",\"targetSex\":\"" + sSex + "\",\"why\":" + SNBaka_SlaveTatsModule._Q(sWhy) + ",\"hint\":" + SNBaka_SlaveTatsModule._Q(sHint) + ",\"currentlyWearing\":" + SNBaka_SlaveTatsModule._Q(sWear) + ",\"packList\":" + SNBaka_SlaveTatsModule._Q(sPack) + ",\"maxRecentEvents\":20}"
    Debug.Trace("[SNbaka] tattoo-select context escaped (" + StringUtil.GetLength(ctx) + " chars) -- S470")
    _bTattooAskPending = True
    _fTattooAskSentRT = now
    _akTattooAskInitiator = akInitiator
    _akTattooAskTarget = akTarget
    _sTattooAskLane = asLane
    _sTattooAskHintSection = asHintSection
    _sTattooAskHintName = asHintName
    Int sent = SkyrimNetApi.SendCustomPromptToLLM("snbaka_tattoo_select", "", ctx, Self as Quest, "DeD_SlaveTatsHost", "OnTattooSelectResponse")
    _Log("[SNbaka] tattoo-select ASK SENT (lane=" + asLane + ", target=" + akTarget.GetDisplayName() + ", hint=" + sHint + ", packLen=" + StringUtil.GetLength(sPack) + ", sent=" + sent + ") -- REV-178e rider 4")
    If sent != 1
        _bTattooAskPending = False
        _akTattooAskInitiator = None
        _akTattooAskTarget = None
        _sTattooAskLane = ""
        Return False
    EndIf
    Return True
EndFunction

Function OnTattooAskDecision(String answer, String resultJson, Int success)
    Debug.Trace("[SNBaka] S448 OnTattooAskDecision success=" + success + " answer=" + answer)
    SNBaka_SlaveTatsModule.OnAskAnswer(answer, resultJson, success)
EndFunction

Function OnTattooSelectResponse(String response, Int success)
    Actor akTarget = _akTattooAskTarget
    String sLane = _sTattooAskLane
    String sHintS = _sTattooAskHintSection
    String sHintN = _sTattooAskHintName
    _bTattooAskPending = False
    _fTattooAskSentRT = 0.0
    _akTattooAskInitiator = None
    _akTattooAskTarget = None
    _sTattooAskLane = ""
    _sTattooAskHintSection = ""
    _sTattooAskHintName = ""
    If !akTarget
        _Log("[SNbaka] tattoo-select callback DROP: no stashed target -- REV-178e rider 4")
        Return
    EndIf
    ; MOMENT-RECHECK (the gate precedent): the answer took real seconds.
    If akTarget.IsDead()
        _Log("[SNbaka] tattoo-select callback DROP [dead]: " + akTarget.GetDisplayName() + " -- REV-178e rider 4")
        Return
    EndIf
    If _IsLocked(akTarget)
        _Log("[SNbaka] tattoo-select callback DROP [locked]: " + akTarget.GetDisplayName() + " -- REV-178e rider 4")
        Return
    EndIf
    If sLane == "llm_action" && !_IsDownedAny(akTarget)
        _Log("[SNbaka] tattoo-select callback DROP [notdowned]: " + akTarget.GetDisplayName() + " recovered while the ask was in flight -- REV-178e rider 4")
        Return
    EndIf
    If success == 1 && StringUtil.Find(response, "NONE") < 0
        Int sep = StringUtil.Find(response, "|")
        If sep > 0
            String sSec = _TrimSP(StringUtil.Substring(response, 0, sep))
            String sName = _TrimSP(StringUtil.Substring(response, sep + 1, StringUtil.GetLength(response) - sep - 1))
            If sSec != "" && sName != ""
                String[] pick = SNBaka_SlaveTatsModule.ValidatePickCurated(akTarget, sSec, sName, SNBaka_SlaveTatsModule.MethodForLane(sLane))
                If pick.Length >= 2 && pick[0] != "" && pick[1] != ""
                    _Log("[SNbaka] tattoo-select APPLY (lane=" + sLane + ", who picked: director '" + sName + "' (" + sSec + ") -> resolved '" + pick[1] + "' (" + pick[0] + "), color=black 0x000000) on " + akTarget.GetDisplayName() + " -- REV-178e rider 4")
                    _ApplyOrRetry(akTarget, pick[0], pick[1], 0x000000, sLane)   ; S470b
                    Return
                EndIf
            EndIf
        EndIf
    EndIf
    _Log("[SNbaka] tattoo-select callback UNUSABLE (success=" + success + ", answer='" + response + "') - per-lane degrade -- REV-178e rider 4")
    _TattooAskDegrade(akTarget, sLane, sHintS, sHintN)
EndFunction

; ============================================================
; The gates - copied verbatim from Baka (S457); same keys and natives, so the same answers with or without Baka
; ============================================================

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

Bool Function _DeDEncounterRefused(String asAct, Actor akInitiator, Actor akTarget)
    If !akInitiator || akInitiator == PlayerRef
        Return False
    EndIf
    Return _DownedActRefused(asAct, akInitiator, akTarget)
EndFunction

Bool Function _DownedActRefused(String asAct, Actor akInitiator, Actor akTarget)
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

; S544: the version of this module's gender setting in the save (each step runs once, in order). Step 1: with Baka installed
; the module starts where Baka stands (that value decided until now); without Baka nobody could have chosen it: anyone.
Function _GenderVersion()
    If StorageUtil.GetIntValue(None, "SNBaka.ST.GenderVer", 0) >= 1
        Return
    EndIf
    Int pair = 0
    String sFrom = "no Baka"
    If DeDService.PanelModuleInstalled("baka")
        sFrom = "Baka's value"
        If StorageUtil.GetIntValue(None, "SNBaka.GenderVer", 0) >= 1
            pair = StorageUtil.GetIntValue(None, "SNBaka.Pair", 1)
        Else
            Int lvl = StorageUtil.GetIntValue(None, "SNBaka.TargetSexLevel", 1)   ; Baka's own step has not run yet
            pair = 1
            If lvl == 2
                pair = 3
            ElseIf lvl == 3
                pair = 0
            EndIf
        EndIf
    EndIf
    StorageUtil.SetIntValue(None, "SNBaka.ST.Pair", pair)
    StorageUtil.SetIntValue(None, "SNBaka.ST.GenderVer", 1)
    Debug.Trace("[DeD_ST] gender settings 0 -> 1 (" + sFrom + "): who with whom is " + pair + " (" + DeDService.PairWords(pair) + ") -- S544")
EndFunction

Bool Function _PlayerTargetAdmitted(Actor akInitiator, Actor akTarget, String asSite, String asPhrase = "do something to @")
    If !akTarget || akTarget != PlayerRef
        Return True
    EndIf
    If akInitiator == PlayerRef
        Return True
    EndIf
    String sWho = "None"
    If akInitiator
        sWho = akInitiator.GetDisplayName()
    EndIf
    If akInitiator && DeDService.DirectorDirected(akInitiator)   ; S467b: a direction is the user's consent
        _Log("[SNBaka] player-target ADMITTED: directed by the player (site=" + asSite + ", initiator=" + sWho + ") -- S467b")
        Return True
    EndIf
    Int pol = DeD_ModuleHost.PlayerTargetPolicy()
    If pol == 1
        _Log("[SNBaka] player-target ADMITTED: policy ON (site=" + asSite + ", initiator=" + sWho + ") -- REV-144 central gate")
        Return True
    EndIf
    If pol == 2   ; S467b: Ask first, the Framework's check (uniform with Baka)
        Bool ok = DeD_ModuleHost.PlayerConsent(akInitiator, asPhrase, asSite)
        _Log("[SNBaka] player-target policy ASK -> " + ok + " (site=" + asSite + ", initiator=" + sWho + ") -- S467b")
        Return ok
    EndIf
    _Log("[SNBaka] player-target REFUSED: policy OFF (site=" + asSite + ", initiator=" + sWho + ") -- REV-144 central gate")
    Return False
EndFunction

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

Bool Function HasFemaleBody(Actor akActor)
    If !akActor
        Return False
    EndIf
    Return _SexOf(akActor) == 1
EndFunction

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

Bool Function _IsDownedAny(Actor ak) Global
    If !ak
        Return False
    EndIf
    Return StorageUtil.GetIntValue(ak, "SNBaka.OnGround", 0) == 1 \
        || ak.IsBleedingOut() \
        || DeDService.IsDowned(ak)   ; S343 (D-A49): DeD Downed's state (Ronja's in-combat refusal, S337)
EndFunction
