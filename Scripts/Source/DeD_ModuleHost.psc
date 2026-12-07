Scriptname DeD_ModuleHost extends Quest
{S457 (module separation L2/L3, rulings D1/D5): the Framework's base for a module's host quest. A module ships its own
ESL plugin with one start-game-enabled quest whose script extends this one, plus a PlayerRef alias carrying
DeD_ModuleLoadAlias. The host arms on OnInit and on every load (the alias's OnPlayerLoadGame; mod-event registrations
do not survive a load), registers with DeDService's registry, and runs the module's own OnModuleArm. Nothing here
knows a module.}

; ---- the module overrides these ----
String Function ModuleID()
    Return ""
EndFunction

String Function ModuleServices()   ; comma list for DeDService.RegisterModule
    Return ""
EndFunction

Function OnModuleArm(Bool abLoad)   ; register events, decorators, rules; abLoad = False on the first OnInit
EndFunction

Function RunSelfTest()   ; the module's own self-test checks (DeD_SelfTest.Check / Skip); the Framework runs one module at a time
    DeD_SelfTest.Skip(ModuleID() + ".*", "this module has no self-test")
EndFunction

Function OnSettingsChanged(String asKey)   ; DeD_MCM / the panel changed one of this module's settings
EndFunction

; ---- the Framework settings every module reads (StorageUtil, None-keyed; DeD_MCM and the panel write them) ----
; DeD.fw.enabled  master switch (default on)   DeD.fw.debuglog  detailed Papyrus traces (default on, as Baka's was)
Bool Property bEnabled
    Bool Function Get()
        Return StorageUtil.GetIntValue(None, "DeD.fw.enabled", 1) == 1
    EndFunction
EndProperty

Bool Property bDebugLog
    Bool Function Get()
        Return StorageUtil.GetIntValue(None, "DeD.fw.debuglog", 1) == 1
    EndFunction
EndProperty

Function _Log(String msg)
    If StorageUtil.GetIntValue(None, "DeD.fw.debuglog", 1) == 1
        Debug.Trace(msg)
    EndIf
EndFunction

; ---- arming ----
Event OnInit()
    _ArmHost(False)
EndEvent

Function OnModuleLoad()   ; DeD_ModuleLoadAlias, every load
    _ArmHost(True)
EndFunction

Function _ArmHost(Bool abLoad)
    String id = ModuleID()
    If id == ""
        Debug.Trace("[DeD] module host " + Self + " has no ModuleID -- not armed -- S457")
        Return
    EndIf
    Bool ok = DeDService.RegisterModule(id, Self, ModuleServices())
    Debug.Trace("[DeD] module host '" + id + "' arming (load " + abLoad + ", registry " + ok + ") -- S457")
    RegisterForModEvent("DeD_SelfTest", "OnDeDSelfTest")
    RegisterForModEvent("DeD_ModuleSettings", "OnDeDModuleSettings")
    OnModuleArm(abLoad)
EndFunction

; DeD_SelfTest.Run sends "DeD_SelfTest" with a module id and waits for DeD.Test.Done.<id>.
Event OnDeDSelfTest(String asEventName, String asModuleID, Float afNum, Form akSender)
    If asModuleID != ModuleID()
        Return
    EndIf
    Debug.Trace("[DeD.Test] module '" + asModuleID + "' self-test start -- S457")
    RunSelfTest()
    StorageUtil.SetIntValue(None, "DeD.Test.Done." + asModuleID, 1)
EndEvent

; DeD_MCM and the panel send "DeD_ModuleSettings" (strArg "<module id>|<key>") after changing a module's setting.
Event OnDeDModuleSettings(String asEventName, String asArg, Float afNum, Form akSender)
    Int bar = StringUtil.Find(asArg, "|")
    String id = asArg
    String k = ""
    If bar >= 0
        id = StringUtil.Substring(asArg, 0, bar)
        k = StringUtil.Substring(asArg, bar + 1)
    EndIf
    If id == ModuleID()
        Debug.Trace("[DeD] module '" + id + "' settings changed (" + k + ") -- S465")
        OnSettingsChanged(k)
    EndIf
EndEvent

; ============================================================
; S467b - the player's consent, one check for every module (user: "for the player, it should work similarly to the SL
; style check (unless you're defeated/baka downed, or arm-bound and helpless to refuse). It would be nice if all the
; checks were uniform"). Global: a module calls DeD_ModuleHost.PlayerConsent(...) from its own player-target gate.
; The policy key keeps its old name (SNBaka.PlayerTargetPolicy on the player; DeD_MCM writes it): 0 Off, 1 On, 2 Ask
; first. Texts DRAFT (register 146). StorageUtil None-keyed state: DeD.Consent.*.
; ============================================================
Int Function PlayerTargetPolicy() Global
    Return StorageUtil.GetIntValue(Game.GetPlayer(), "SNBaka.PlayerTargetPolicy", 0)
EndFunction

; Downed (DeD Downed, Baka's on-ground, bleed-out) or arms bound (DeD's restraint, the heavy-bondage keywords).
Bool Function PlayerHelpless() Global
    Actor p = Game.GetPlayer()
    If !p
        Return False
    EndIf
    If p.IsBleedingOut() || DeDService.IsDowned(p) || StorageUtil.GetIntValue(p, "SNBaka.OnGround", 0) == 1
        Return True
    EndIf
    If DeDService.IsRestrained(p)
        Return True
    EndIf
    String[] kws = new String[7]
    kws[0] = "zad_DeviousHeavyBondage"
    kws[1] = "zad_DeviousArmbinder"
    kws[2] = "zad_DeviousArmbinderElbow"
    kws[3] = "zad_DeviousYoke"
    kws[4] = "zad_DeviousYokeBB"
    kws[5] = "zad_DeviousStraitJacket"
    kws[6] = "zad_DeviousPetSuit"
    Int i = 0
    While i < kws.Length
        Keyword k = Keyword.GetKeyword(kws[i])
        If k && p.WornHasKeyword(k)
            Return True
        EndIf
        i += 1
    EndWhile
    Return False
EndFunction

; "@" = the player (you / the name), "#" = the player's (your / the name's).
String Function ConsentFill(String asText, String asObj, String asPoss) Global
    String r = ""
    Int n = StringUtil.GetLength(asText)
    Int i = 0
    While i < n
        String c = StringUtil.GetNthChar(asText, i)
        If c == "@"
            r += asObj
        ElseIf c == "#"
            r += asPoss
        Else
            r += c
        EndIf
        i += 1
    EndWhile
    Return r
EndFunction

; A fresh Allow for this NPC (the last 15 s).
Bool Function PlayerConsentAllowed(Actor akInitiator) Global
    If !akInitiator || StorageUtil.GetFormValue(None, "DeD.Consent.Who") != akInitiator
        Return False
    EndIf
    Float age = Utility.GetCurrentRealTime() - StorageUtil.GetFloatValue(None, "DeD.Consent.At", -100.0)
    Return StorageUtil.GetIntValue(None, "DeD.Consent.Answer", -1) == 0 && age >= 0.0 && age <= 15.0
EndFunction

; Ask first: may akInitiator do asPhrase (with "@" / "#") to the player? True = go ahead.
Bool Function PlayerConsent(Actor akInitiator, String asPhrase, String asSite) Global
    Actor p = Game.GetPlayer()
    String sWho = "Something"
    If akInitiator
        sWho = akInitiator.GetDisplayName()
    EndIf
    If akInitiator && DeDService.DirectorDirected(akInitiator)
        Debug.Trace("[DeD] player consent ADMITTED: directed by the player (site=" + asSite + ", initiator=" + sWho + ") -- S467b")
        Return True
    EndIf
    If PlayerHelpless()
        Debug.Trace("[DeD] player consent ADMITTED without asking: the player is helpless - downed or bound (site=" + asSite + ", initiator=" + sWho + ") -- S467b")
        Return True
    EndIf
    Return _ConsentBox(akInitiator, asPhrase, asSite, False)
EndFunction

; S470: the box with no admission without asking (no direction, no helpless player, no earlier answer standing): an action
; that is itself a request to the player (SlaveTats' AskTattoo) always asks. True = Allow.
Bool Function PlayerAsk(Actor akInitiator, String asPhrase, String asSite) Global
    Debug.Trace("[DeD] player ask: the box always asks (site=" + asSite + ") -- S470")
    Return _ConsentBox(akInitiator, asPhrase, asSite, True)
EndFunction

Bool Function _ConsentBox(Actor akInitiator, String asPhrase, String asSite, Bool abFresh) Global
    Actor p = Game.GetPlayer()
    String sWho = "Something"
    If akInitiator
        sWho = akInitiator.GetDisplayName()
    EndIf
    Float now = Utility.GetCurrentRealTime()
    Form who = StorageUtil.GetFormValue(None, "DeD.Consent.Who")
    Float busyAt = StorageUtil.GetFloatValue(None, "DeD.Consent.BusyAt", -1000.0)
    Bool busy = StorageUtil.GetIntValue(None, "DeD.Consent.Busy", 0) == 1 && now >= busyAt && now - busyAt < 150.0
    If busy && who == akInitiator
        Int w = 0
        While StorageUtil.GetIntValue(None, "DeD.Consent.Busy", 0) == 1 && w < 600
            Utility.WaitMenuMode(0.25)
            w += 1
        EndWhile
        now = Utility.GetCurrentRealTime()
    ElseIf busy
        Debug.Trace("[DeD] player consent REFUSED: another ask is open (site=" + asSite + ", initiator=" + sWho + ") -- S467b")
        Return False
    EndIf
    Float age = now - StorageUtil.GetFloatValue(None, "DeD.Consent.At", -100.0)
    Int last = StorageUtil.GetIntValue(None, "DeD.Consent.Answer", -1)
    If !abFresh && StorageUtil.GetFormValue(None, "DeD.Consent.Who") == akInitiator && last >= 0 && age >= 0.0 && age <= 15.0
        Debug.Trace("[DeD] player consent: the answer " + last + " of " + (age as Int) + " s ago stands (site=" + asSite + ", initiator=" + sWho + ") -- S467b")
        Return last == 0
    EndIf
    Int seq = StorageUtil.GetIntValue(None, "DeD.Consent.Seq", 0) + 1
    StorageUtil.SetIntValue(None, "DeD.Consent.Seq", seq)
    String tag = "ded.consent." + seq
    StorageUtil.SetIntValue(None, "DeD.Consent.Busy", 1)
    StorageUtil.SetFloatValue(None, "DeD.Consent.BusyAt", now)
    StorageUtil.SetFormValue(None, "DeD.Consent.Who", akInitiator)
    StorageUtil.SetIntValue(None, "DeD.Consent.Answer", -1)
    String body = sWho + " wants to " + ConsentFill(asPhrase, "you", "your") + "."
    Bool shown = DeDService.AskChoice(tag, body, "Allow|Refuse|Refuse silently")
    Debug.Trace("[DeD] player consent ASK: " + tag + " shown=" + shown + " (site=" + asSite + ", initiator=" + sWho + ") -- S467b")
    Int ans = -9
    Int t = 0
    While shown && ans == -9 && t < 480
        Utility.WaitMenuMode(0.25)
        ans = DeDService.AskAnswer(tag)
        t += 1
    EndWhile
    If ans < 0 || ans > 2
        Debug.Trace("[DeD] player consent: " + tag + " no answer (" + ans + ") - refused silently -- S467b")
        ans = 2
    EndIf
    StorageUtil.SetIntValue(None, "DeD.Consent.Answer", ans)
    StorageUtil.SetFloatValue(None, "DeD.Consent.At", Utility.GetCurrentRealTime())
    StorageUtil.SetIntValue(None, "DeD.Consent.Busy", 0)
    String verdict = "ADMITTED"
    If ans == 1
        verdict = "REFUSED (spoken)"
    ElseIf ans == 2
        verdict = "REFUSED (silent)"
    EndIf
    Debug.Trace("[DeD] player consent " + verdict + ": the player answered " + ans + " (site=" + asSite + ", initiator=" + sWho + ") -- S467b")
    If ans == 1 && akInitiator && p
        String pn = p.GetDisplayName()
        String said = pn + " refused to let " + sWho + " " + ConsentFill(asPhrase, pn, pn + "'s") + "."
        SkyrimNetApi.DirectNarration(said, p, akInitiator)
        Debug.Trace("[DeD] player consent: the spoken refusal narrated: " + said + " -- S467b")
    EndIf
    Return ans == 0
EndFunction
