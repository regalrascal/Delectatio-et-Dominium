Scriptname DeD_SelfTest
; ==================================================================================================================
; S367 - the DeD in-game self-test (the user: "an automated event and probe sequence to test everything ... and save
; me multiple short playtests"). Run from the MCM: Settings > Maintenance > "Run self-test" (it starts 2 s after the
; menu closes). Drives the Cum v2 / wipe / FHU logic with SYNTHETIC events on the player (and the nearest NPC when one
; is within 1000 units) and checks the results.
;   - QUIET: while it runs, every SkyrimNet cue the modules would send is captured instead (DeD.Test.Quiet), so the
;     AI hears nothing; the captured events are checked too.
;   - CLEAN: every state it touches is restored (cum state, the play clock, Cum Lasts, the items it handed out).
;   - RESULTS: one line per check in the Papyrus log ("[DeD.Test] PASS|FAIL|SKIP <id> <detail>"), the same lines in
;     Data/SKSE/Plugins/StorageUtilData/DeD_SelfTest.json (MO2: the overwrite folder), and a summary box at the end.
; What it cannot drive (real scenes, real water / weather, the visuals, the panel UI, the animations) is listed in
; the summary as the short manual list.
; ==================================================================================================================

Int Function _Pass(String asId, String asDetail) Global
    _Log("PASS", asId, asDetail)
    Return 1
EndFunction

Function _Log(String asWhat, String asId, String asDetail) Global
    String line = asWhat + " " + asId + " " + asDetail
    Debug.Trace("[DeD.Test] " + line)
    JsonUtil.StringListAdd("DeD_SelfTest.json", "results", line, True)
    StorageUtil.AdjustIntValue(None, "DeD.Test.N." + asWhat, 1)
EndFunction

Function Check(String asId, Bool abOk, String asDetail) Global
    If abOk
        _Log("PASS", asId, asDetail)
    Else
        _Log("FAIL", asId, asDetail)
    EndIf
EndFunction

Function Skip(String asId, String asWhy) Global
    _Log("SKIP", asId, asWhy)
EndFunction

; S462: a fact for the reader, neither a pass nor a fail (current settings, what the test found to work with).
Function Note(String asId, String asDetail) Global
    _Log("NOTE", asId, asDetail)
EndFunction

; Captured cue events (the modules' _Emit in quiet mode): "type|text".
Bool Function Emitted(String asType, String asContains = "") Global
    Int n = StorageUtil.StringListCount(None, "DeD.Test.Emitted")
    Int i = 0
    While i < n
        String e = StorageUtil.StringListGet(None, "DeD.Test.Emitted", i)
        If StringUtil.Find(e, asType + "|") == 0 && (asContains == "" || StringUtil.Find(e, asContains) >= 0)
            Return True
        EndIf
        i += 1
    EndWhile
    Return False
EndFunction

Function ClearEmitted() Global
    StorageUtil.StringListClear(None, "DeD.Test.Emitted")
EndFunction

Actor Function _NearestNPC(Actor akPlayer) Global
    Actor[] all = PO3_SKSEFunctions.GetActorsByProcessingLevel(0)
    Actor best = None
    Float bestD = 1000.0
    Int i = 0
    While i < all.Length
        Actor a = all[i]
        If a && a != akPlayer && !a.IsDead() && !a.IsChild() && a.HasKeyword(Keyword.GetKeyword("ActorTypeNPC")) && a.GetDistance(akPlayer) < bestD
            best = a
            bestD = a.GetDistance(akPlayer)
        EndIf
        i += 1
    EndWhile
    Return best
EndFunction

; S462: the nearest living actor without the ActorTypeNPC keyword (a wolf, a dog, a horse...) within 2000 units.
Actor Function _NearestCreature(Actor akPlayer) Global
    Actor[] all = PO3_SKSEFunctions.GetActorsByProcessingLevel(0)
    Actor best = None
    Float bestD = 2000.0
    Keyword npcKw = Keyword.GetKeyword("ActorTypeNPC")
    Int i = 0
    While i < all.Length
        Actor a = all[i]
        If a && a != akPlayer && !a.IsDead() && !a.HasKeyword(npcKw) && a.GetDistance(akPlayer) < bestD
            best = a
            bestD = a.GetDistance(akPlayer)
        EndIf
        i += 1
    EndWhile
    Return best
EndFunction

; S462 (user: "make sure there are no issues created by rearranging the module code"): the motherboard's own checks, before
; the modules run theirs. DeDService only - no module named. The registry is cleared before every load, so R01 proves each
; module host re-armed after this load; a module answering the self-test event proves its event registrations survived it.
Function _Motherboard(String[] ids) Global
    Actor p = Game.GetPlayer()
    Debug.Trace("[DeD.Test] framework checks start -- S462")
    String names = ""
    String bad = ""
    Int i = 0
    While i < ids.Length
        names += ids[i] + " "
        If !DeDService.ModuleActive(ids[i]) || !DeDService.ModuleHost(ids[i])
            bad += ids[i] + " "
        EndIf
        i += 1
    EndWhile
    Check("R01.registry", bad == "", ids.Length + " module(s) registered this load: " + names + "(inactive or hostless: " + bad + ")")
    Check("R02.enabled", StorageUtil.GetIntValue(None, "DeD.fw.enabled", 1) == 1, "the DeD master switch is on")
    ; R03 the skeleton rule (S458): the natives answer and IsPerson follows SkeletonClass where the skeleton decides
    Int sk = DeDService.SkeletonClass(p)
    Check("R03.skel-player", DeDService.IsPerson(p) && sk != 0, "the player counts as a person (skeleton class " + sk + ")")
    Actor npc = _NearestNPC(p)
    If npc
        Int skn = DeDService.SkeletonClass(npc)
        Check("R03.skel-npc", DeDService.IsPerson(npc) == (skn != 0), npc.GetDisplayName() + ": person " + DeDService.IsPerson(npc) + " (skeleton class " + skn + ")")
    Else
        Skip("R03.skel-npc", "no NPC within 1000 units")
    EndIf
    Actor c = _NearestCreature(p)
    If c
        Int skc = DeDService.SkeletonClass(c)
        Bool want = skc == 1
        If skc < 0
            want = False   ; no ActorTypeNPC keyword (how _NearestCreature picked it)
        EndIf
        Check("R03.skel-creature", DeDService.IsPerson(c) == want, c.GetDisplayName() + ": person " + DeDService.IsPerson(c) + " (skeleton class " + skc + ")")
    Else
        Skip("R03.skel-creature", "no creature within 2000 units")
    EndIf
    ; R04 S461: the state natives return at once; the actor natives still wait a frame
    Float t0 = Utility.GetCurrentRealTime()
    Int k = 0
    While k < 30
        DeDService.GetStateInt(None, "fw.selftest.probe", 0)
        k += 1
    EndWhile
    Float tState = Utility.GetCurrentRealTime() - t0
    t0 = Utility.GetCurrentRealTime()
    k = 0
    While k < 30
        DeDService.IsDowned(p)
        k += 1
    EndWhile
    Float tActor = Utility.GetCurrentRealTime() - t0
    Check("R04.state-nowait", tState < 0.05 || tState < tActor * 0.5, "30 state reads took " + tState + " s, 30 frame-synced reads " + tActor + " s (S461)")
    ; R05 the DeD keys (S457 D3): no two share a key
    Int ko = StorageUtil.GetIntValue(None, "DeD.Key.Open", -1)
    Int ks = StorageUtil.GetIntValue(None, "DeD.Key.Spank", -1)
    Int kr = StorageUtil.GetIntValue(None, "DeD.Key.PoseRing", -1)
    Int kd = StorageUtil.GetIntValue(None, "DeD.Key.Director", -1)   ; S467
    Bool clash = (ko > 0 && (ko == ks || ko == kr || ko == kd)) || (ks > 0 && (ks == kr || ks == kd)) || (kr > 0 && kr == kd)
    Check("R05.keys", !clash, "Open DeD " + ko + ", Spank " + ks + ", Pose ring " + kr + ", Director " + kd + " (-1 = unbound): no two share a key -- S467")
    ; R06 the downed service
    If DeDService.IsDownedModuleActive()
        Check("R06.downed", !DeDService.IsDowned(p), "DeD Downed is armed and the player is not downed")
    Else
        Skip("R06.downed", "DeD Downed is not armed this load")
    EndIf
    Debug.Trace("[DeD.Test] framework checks done -- S462")
EndFunction

; S457 (module separation): the Framework runs each registered module's own checks, one module at a time - it sends
; "DeD_SelfTest" with the module id and waits for DeD.Test.Done.<id> (each host's DeD_ModuleHost.OnDeDSelfTest; Baka's
; quest for "baka"). The checks live in the modules (DeD_CumSelfTest, DeD_FHUSelfTest, SkyrimNet_BakaSelfTest); this
; script keeps the harness and names no module.
Function Run() Global
    JsonUtil.ClearAll("DeD_SelfTest.json")
    JsonUtil.SetStringValue("DeD_SelfTest.json", "started", Utility.GetCurrentRealTime() + "")
    StorageUtil.UnsetIntValue(None, "DeD.Test.N.PASS")
    StorageUtil.UnsetIntValue(None, "DeD.Test.N.FAIL")
    StorageUtil.UnsetIntValue(None, "DeD.Test.N.SKIP")
    StorageUtil.UnsetIntValue(None, "DeD.Test.N.NOTE")
    String[] ids = DeDService.ModuleIDs()
    Debug.Trace("[DeD.Test] modules registered: " + ids.Length + " -- S457")
    If ids.Length == 0
        Debug.MessageBox("DeD self-test: no DeD module is running - nothing to test.")
        Return
    EndIf
    Debug.Notification("DeD self-test running - please wait (about a minute).")
    StorageUtil.SetIntValue(None, "DeD.Test.Quiet", 1)
    ClearEmitted()
    _Motherboard(ids)   ; S462
    Int m = 0
    While m < ids.Length
        String id = ids[m]
        StorageUtil.SetIntValue(None, "DeD.Test.Done." + id, 0)
        Int h = ModEvent.Create("DeD_SelfTest")
        ModEvent.PushString(h, "DeD_SelfTest")   ; S465: the handlers take (eventName, id, num, sender); push all four
        ModEvent.PushString(h, id)
        ModEvent.PushFloat(h, 0.0)
        ModEvent.PushForm(h, None)
        ModEvent.Send(h)
        Debug.Trace("[DeD.Test] self-test event sent to '" + id + "' (4 arguments) -- S465")
        Float waited = 0.0
        While StorageUtil.GetIntValue(None, "DeD.Test.Done." + id, 0) == 0 && waited < 120.0
            Utility.Wait(0.5)
            waited += 0.5
        EndWhile
        If StorageUtil.GetIntValue(None, "DeD.Test.Done." + id, 0) == 0
            _Log("FAIL", id + ".timeout", "the module did not finish its checks within 120 s")
        Else
            Debug.Trace("[DeD.Test] module '" + id + "' done after " + waited + " s -- S457")
        EndIf
        StorageUtil.UnsetIntValue(None, "DeD.Test.Done." + id)
        ClearEmitted()
        m += 1
    EndWhile
    StorageUtil.UnsetIntValue(None, "DeD.Test.Quiet")
    ClearEmitted()

    Int np = StorageUtil.GetIntValue(None, "DeD.Test.N.PASS")
    Int nf = StorageUtil.GetIntValue(None, "DeD.Test.N.FAIL")
    Int ns = StorageUtil.GetIntValue(None, "DeD.Test.N.SKIP")
    JsonUtil.SetStringValue("DeD_SelfTest.json", "summary", np + " passed, " + nf + " failed, " + ns + " skipped")
    JsonUtil.Save("DeD_SelfTest.json")
    Debug.Trace("[DeD.Test] DONE " + np + " passed, " + nf + " failed, " + ns + " skipped")
    Debug.MessageBox("DeD self-test: " + np + " passed, " + nf + " failed, " + ns + " skipped.\n\nDetails: the Papyrus log ([DeD.Test] lines) and SKSE/Plugins/StorageUtilData/DeD_SelfTest.json (MO2 overwrite).\n\nStill by hand: one OStim climax (inside + a pull-out), one SexLab climax (decal still on at minute 9), a real swim, rain under a roof, a Bathing in Skyrim wash, the panel Clean up + Reactions tabs, the wipe animations.")
EndFunction
