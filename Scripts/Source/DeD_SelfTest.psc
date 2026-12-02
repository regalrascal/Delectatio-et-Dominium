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

; Push the play clock forward (simulated play time).
Function AdvanceClock(Float afSec) Global
    SNBaka_CumDetectionModule._AdvancePlayClock()
    StorageUtil.SetFloatValue(None, "DeD.PlayClock", StorageUtil.GetFloatValue(None, "DeD.PlayClock", 0.0) + afSec)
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

Function Run(SkyrimNet_BakaIntegration akHost) Global
    Actor p = Game.GetPlayer()
    JsonUtil.ClearAll("DeD_SelfTest.json")
    JsonUtil.SetStringValue("DeD_SelfTest.json", "started", Utility.GetCurrentRealTime() + "")
    StorageUtil.UnsetIntValue(None, "DeD.Test.N.PASS")
    StorageUtil.UnsetIntValue(None, "DeD.Test.N.FAIL")
    StorageUtil.UnsetIntValue(None, "DeD.Test.N.SKIP")
    If !akHost
        Debug.MessageBox("DeD self-test: the Baka motherboard is not running - nothing to test.")
        Return
    EndIf
    Debug.Notification("DeD self-test running - please wait (about a minute).")
    ; ---- save what we touch ----
    Float savedClock = StorageUtil.GetFloatValue(None, "DeD.PlayClock", 0.0)
    Float savedLife = StorageUtil.GetFloatValue(None, "SNBaka.CumLifetimeMin", 10.0)
    Bool hadLifeKey = StorageUtil.HasFloatValue(None, "SNBaka.CumLifetimeMin")
    Bool savedCumOn = akHost.bCumDetectionEnabled
    Bool savedMore = akHost.bMoreCumEnabled
    Int savedHold = StorageUtil.GetIntValue(None, "SNBaka.CumHoldDecals", 1)    ; S413
    StorageUtil.SetIntValue(None, "SNBaka.CumHoldDecals", 1)
    StorageUtil.SetIntValue(None, "DeD.Test.Quiet", 1)
    ClearEmitted()
    akHost.bCumDetectionEnabled = True
    akHost.bMoreCumEnabled = False
    Actor npc = _NearestNPC(p)
    ; start clean
    SNBaka_CumDetectionModule._ClearActor(p, "self-test start")
    If npc
        SNBaka_CumDetectionModule._ClearActor(npc, "self-test start")
    EndIf

    _RunCum(akHost, p, npc)
    _RunWipe(akHost, p, npc)
    _RunFHU(akHost, p)
    _RunSlavery(akHost, p, npc)    ; S371

    ; ---- restore ----
    SNBaka_CumDetectionModule._ClearActor(p, "self-test end")
    If npc
        SNBaka_CumDetectionModule._ClearActor(npc, "self-test end")
    EndIf
    StorageUtil.UnsetStringValue(None, "DeD.Test.Wash")
    StorageUtil.SetFloatValue(None, "DeD.PlayClock", savedClock)
    SNBaka_CumDetectionModule.RebasePlayClock()    ; S413
    StorageUtil.SetIntValue(None, "SNBaka.CumHoldDecals", savedHold)
    If hadLifeKey
        StorageUtil.SetFloatValue(None, "SNBaka.CumLifetimeMin", savedLife)
    Else
        StorageUtil.UnsetFloatValue(None, "SNBaka.CumLifetimeMin")
    EndIf
    akHost.bCumDetectionEnabled = savedCumOn
    akHost.bMoreCumEnabled = savedMore
    SNBaka_CumDetectionModule.RearmAmbientRule()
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

; ---------------------------------------------------------------- the cum state machine
Function _RunCum(SkyrimNet_BakaIntegration h, Actor p, Actor npc) Global
    StorageUtil.SetFloatValue(None, "SNBaka.CumLifetimeMin", 10.0)
    SNBaka_CumDetectionModule._WriteCumState(h, p, "vagina", "sexlab_pplus")
    Check("C01.mark", SNBaka_CumDetectionModule._IsMarked(p), "player marked by a synthetic application")
    Check("C02.location", StorageUtil.StringListFind(p, "DeD_Cum_Locations", "vagina") >= 0, "location recorded")
    Check("C03.any", DeDService.GetStateBool(None, "cum.any", False), "rule predicate cum.any is TRUE")
    Check("C18.any-case", DeDService.GetStateBool(None, "CUM.ANY", False), "state keys ignore upper and lower case (S413)")
    Float play0 = DeDService.GetPlaySeconds()
    Utility.Wait(3.0)
    Check("C19.play-clock", DeDService.GetPlaySeconds() > play0, "the play clock runs while the game does (S413)")
    Float applied = DeDService.GetStateFloat(p, "cum.last_applied_rt", 0.0)
    Check("C04.expiry", Math.Abs(SNBaka_CumDetectionModule._ExpiresOf(p) - (applied + 600.0)) < 1.0, "expiry = applied + 10 min")
    StorageUtil.SetFloatValue(None, "SNBaka.CumLifetimeMin", 1.0)
    Check("C05.lasts-live", Math.Abs(SNBaka_CumDetectionModule._ExpiresOf(p) - (applied + 60.0)) < 1.0, "a Cum Lasts change applies to marked actors at once")
    ; expiry by the play clock
    AdvanceClock(61.0)
    SNBaka_CumDetectionModule.HandleCumAmbientDue(h, 0.0, None)
    Check("C06.expires", !SNBaka_CumDetectionModule._IsTracked(p), "cleared after 61 s of play at Cum Lasts = 1 min")
    ; a re-application restarts the timer
    SNBaka_CumDetectionModule._WriteCumState(h, p, "mouth", "sexlab_pplus")
    AdvanceClock(40.0)
    SNBaka_CumDetectionModule._WriteCumState(h, p, "mouth", "sexlab_pplus")
    AdvanceClock(40.0)
    SNBaka_CumDetectionModule.HandleCumAmbientDue(h, 0.0, None)
    Check("C07.reapply", SNBaka_CumDetectionModule._IsMarked(p), "still marked 80 s after the first, 40 s after the second application")
    Check("C08.ambient", Emitted("sdb_cum_ambient", p.GetDisplayName()), "the ambient cue names the wearer (captured, not sent)")
    ; two actors at once
    If npc
        SNBaka_CumDetectionModule._WriteCumState(h, npc, "face", "ocum")
        Check("C09.two", SNBaka_CumDetectionModule._IsTracked(p) && SNBaka_CumDetectionModule._IsTracked(npc), "player and " + npc.GetDisplayName() + " tracked together")
        Check("C10.deco-self", StringUtil.Find(SNBaka_CumDetectionModule.GetDedCum(npc), "\"self\": true") >= 0, "get_ded_cum on the NPC reports self")
        Check("C11.deco-any", StringUtil.Find(SNBaka_CumDetectionModule.GetDedCumAny(npc), "\"any\": true") >= 0, "get_ded_cum_any is TRUE")
        SNBaka_CumDetectionModule._ClearActor(npc, "self-test")
    Else
        Skip("C09-C11", "no NPC within 1000 units")
    EndIf
    ; water and weather (the test override stands in for the real thing)
    StorageUtil.SetFloatValue(None, "SNBaka.CumLifetimeMin", 10.0)
    StorageUtil.SetStringValue(None, "DeD.Test.Wash", "rain")
    SNBaka_CumDetectionModule.HandleCumAmbientDue(h, 0.0, None)
    Check("C12.rain-1", SNBaka_CumDetectionModule._IsMarked(p), "one rainy tick keeps it (doorway rule)")
    SNBaka_CumDetectionModule.HandleCumAmbientDue(h, 0.0, None)
    Check("C13.rain-2", !SNBaka_CumDetectionModule._IsTracked(p), "two rainy ticks in a row clear it")
    SNBaka_CumDetectionModule._WriteCumState(h, p, "mouth", "sexlab_pplus")
    StorageUtil.SetStringValue(None, "DeD.Test.Wash", "swimming")
    SNBaka_CumDetectionModule.HandleCumAmbientDue(h, 0.0, None)
    Check("C14.swim", !SNBaka_CumDetectionModule._IsTracked(p), "swimming clears it on the next tick")
    StorageUtil.UnsetStringValue(None, "DeD.Test.Wash")
    ; Bathing in Skyrim
    If Game.IsPluginInstalled("Bathing in Skyrim.esp")
        SNBaka_CumDetectionModule._WriteCumState(h, p, "vagina", "sexlab_pplus")
        Int bh = ModEvent.Create("BiS_WashActorFinish")
        ModEvent.PushForm(bh, p)
        ModEvent.PushForm(bh, None)
        ModEvent.PushBool(bh, True)
        ModEvent.Send(bh)
        Utility.Wait(1.5)
        Check("C15.bath", !SNBaka_CumDetectionModule._IsTracked(p), "a Bathing in Skyrim wash event clears it")
    Else
        Skip("C15.bath", "Bathing in Skyrim not installed")
    EndIf
    ; another mod's SexLab clear: keep what SexLab still shows
    If SkyrimNet_BakaSL.Installed() && SkyrimNet_BakaSL._PplusDetected() == 1
        SNBaka_CumDetectionModule._WriteCumState(h, p, "vagina", "sexlab_pplus")
        SNBaka_CumDetectionModule._WriteCumState(h, p, "rectum", "sexlab_pplus")
        Utility.Wait(3.5)    ; past our own clear's echo guard
        StorageUtil.IntListClear(p, "SexLabAppliedTextureList")
        StorageUtil.IntListAdd(p, "SexLabAppliedTextureList", 0, False)    ; SexLab still shows the vaginal decal only
        Int ch = ModEvent.Create("SexLabClearCum")
        ModEvent.PushForm(ch, p)
        ModEvent.PushInt(ch, 1)
        ModEvent.Send(ch)
        Utility.Wait(2.5)
        Check("C16.reconcile", StorageUtil.StringListFind(p, "DeD_Cum_Locations", "vagina") >= 0 && StorageUtil.StringListFind(p, "DeD_Cum_Locations", "rectum") < 0, "a partial SexLab clean keeps vagina, drops rectum")
        Float held = StorageUtil.GetFloatValue(p, "SexLabLastAppliedTime0", 0.0)
        Check("C17.hold", held > SexLabUtil.GetCurrentGameRealTime() + 60.0, "the SexLab decal stamp is held into the future (" + held + ")")
        SNBaka_CumDetectionModule._ClearActor(p, "self-test")
    Else
        Skip("C16-C17", "SexLab P+ not running")
    EndIf
EndFunction

; ---------------------------------------------------------------- the cloth wipe + the NPC action
Function _RunWipe(SkyrimNet_BakaIntegration h, Actor p, Actor npc) Global
    Form wrap = Game.GetFormFromFile(0x034CD6, "Skyrim.esm")
    If !wrap
        Skip("W*", "Linen Wrap not found")
        Return
    EndIf
    SNBaka_CumDetectionModule._WriteCumState(h, p, "vagina", "sexlab_pplus")
    If p.GetItemCount(wrap) == 0 && !SNBaka_CumDetectionModule._FindCloth(p)
        Check("W01.no-cloth", SNBaka_CumDetectionModule.WipeCum(p, p, "all", "") != "", "refused without a cloth")
    Else
        Skip("W01.no-cloth", "you carry a cloth already (not touched)")
    EndIf
    p.AddItem(wrap, 2, True)
    Int before = p.GetItemCount(wrap)
    SNBaka_CumDetectionModule._WriteCumState(h, p, "mouth", "sexlab_pplus")
    ClearEmitted()
    String r1 = SNBaka_CumDetectionModule.WipeCum(p, p, "mouth", "")
    Check("W02.part", r1 == "" && StorageUtil.StringListFind(p, "DeD_Cum_Locations", "mouth") < 0 && SNBaka_CumDetectionModule._IsMarked(p), "wiping the mouth keeps the rest")
    Check("W03.used", p.GetItemCount(wrap) == before - 1, "one Linen Wrap used")
    Check("W04.event", Emitted("sdb_cum_wiped", "wipes the cum"), "the wipe narration event (captured)")
    String r2 = SNBaka_CumDetectionModule.WipeCum(p, p, "all", "")
    Check("W05.all", r2 == "" && !SNBaka_CumDetectionModule._IsTracked(p), "wiping it all off clears the player")
    ; SkyrimNet-SexLab sync
    If Game.IsPluginInstalled("SkyrimNet_SexLab.esp") && p.GetItemCount(wrap) > 0
        SNBaka_CumDetectionModule._WriteCumState(h, p, "vagina", "sexlab_pplus")
        SkyrimNet_SexLab_Decorators.RecordCum(p, False, True, False)
        Check("W06.snsl-before", SkyrimNet_SexLab_Decorators.CumParts(p) != "", "SkyrimNet-SexLab records cum")
        SNBaka_CumDetectionModule.WipeCum(p, p, "all", "")
        Check("W07.snsl-after", SkyrimNet_SexLab_Decorators.CumParts(p) == "", "DeD's wipe cleared SkyrimNet-SexLab's record too")
    Else
        Skip("W06-W07", "SkyrimNet-SexLab not installed (or no wrap left)")
    EndIf
    ; leave the player with what they had
    Int extra = p.GetItemCount(wrap) - (before - 2)
    If extra > 0
        p.RemoveItem(wrap, extra, True)
    EndIf
    ; the NPC action's eligibility
    If npc
        npc.AddItem(wrap, 1, True)
        SNBaka_CumDetectionModule._WriteCumState(h, p, "vagina", "sexlab_pplus")
        Bool near = npc.GetDistance(p) < 1500.0 && npc.GetParentCell() == p.GetParentCell()
        If near
            Check("W08.npc-yes", h.WipeCum_IsEligible(npc), npc.GetDisplayName() + " with a wrap may wipe the marked player")
        Else
            Skip("W08.npc-yes", npc.GetDisplayName() + " is not in reach")
        EndIf
        SNBaka_CumDetectionModule._ClearActor(p, "self-test")
        Check("W09.npc-no", !h.WipeCum_IsEligible(npc), "not offered once nobody is marked")
        npc.RemoveItem(wrap, 1, True)
    Else
        Skip("W08-W09", "no NPC within 1000 units")
    EndIf
EndFunction

; ---------------------------------------------------------------- FHU classification + the sensation grid
Function _RunFHU(SkyrimNet_BakaIntegration h, Actor p) Global
    If !SNBaka_FHUInflationModule.Installed()
        Skip("F*", "Fill Her Up not installed")
        Return
    EndIf
    String sId = p.GetFormID()
    Int ctx0 = StorageUtil.GetIntValue(None, "SNBaka.FHU.EntryContext." + sId, -9)
    Int tier0 = StorageUtil.GetIntValue(None, "SNBaka.FHU.EntryTier." + sId, -9)
    Float end0 = StorageUtil.GetFloatValue(None, "SNBaka.FHU.EntryEndRT." + sId, -9.0)
    Bool narr0 = h.bFHUInflateNarration
    h.bFHUInflateNarration = False
    StorageUtil.SetIntValue(None, "SNBaka.FHU.EntryContext." + sId, 2)
    StorageUtil.SetIntValue(None, "SNBaka.FHU.EntryTier." + sId, 3)
    StorageUtil.SetFloatValue(None, "SNBaka.FHU.EntryEndRT." + sId, 0.0)
    ClearEmitted()
    ; oral-only fill (FHU's amount excludes oral; DeD's total includes it)
    SNBaka_FHUInflationModule._FireChange(h, p, 0.0, 0.3, 0.0, 0.0, 0.0, 0.0, 0.0, 0.3, False, False)
    Check("F01.oral", Emitted("sdb_fhu_inflate", "throat"), "an oral-only fill gets the oral line")
    Check("F02.facts", Emitted("sdb_fhu_inflate", "not their choice") && Emitted("sdb_fhu_inflate", "running high"), "consent + arousal facts appended")
    ClearEmitted()
    ; digestion: oral down + anal up with Digest Sperm on -> silent
    SNBaka_FHUInflationModule._FireChange(h, p, 1.0, 1.0, 0.0, 0.0, 0.5, 0.8, 0.5, 0.2, True, False)
    Check("F03.digest", !Emitted("sdb_fhu_inflate") && !Emitted("sdb_fhu_deflate_oral"), "digestion is silent")
    ; absorption: vaginal drop inside the absorb window -> silent
    SNBaka_FHUInflationModule._FireChange(h, p, 1.0, 0.6, 1.0, 0.6, 0.0, 0.0, 0.0, 0.0, False, True)
    Check("F04.absorb", !Emitted("sdb_fhu_deflate_vaginal"), "absorption is silent")
    ; a full expel to zero (was silent before leg 1)
    SNBaka_FHUInflationModule._FireChange(h, p, 0.6, 0.0, 0.6, 0.0, 0.0, 0.0, 0.0, 0.0, False, False)
    Check("F05.expel", Emitted("sdb_fhu_deflate_vaginal"), "a full vaginal expel gets its cue")
    ; anal fill on top of a big vaginal load -> the anal line (the orifice that was filled)
    ClearEmitted()
    SNBaka_FHUInflationModule._FireChange(h, p, 3.0, 3.5, 3.0, 3.0, 0.0, 0.5, 0.0, 0.0, False, False)
    Check("F06.orifice", Emitted("sdb_fhu_inflate", "bowels"), "the cue names the orifice just filled")
    ; size tiers (max = the user's FHU max inflation)
    Float m = SNBaka_FHUInflationModule._FHUMaxInflation()
    Check("F07.small", SNBaka_FHUInflationModule._FillSize(1, m * 0.1, m * 0.1, m * 0.1) == 1, "10% of max = small")
    Check("F08.large", SNBaka_FHUInflationModule._FillSize(1, m * 0.6, m * 0.6, m * 0.6) == 3, "60% of max = large")
    Check("F09.extreme", SNBaka_FHUInflationModule._FillSize(1, m * 0.3, m * 1.2, m * 1.2) == 4, "past max = extreme")
    Check("F10.line", StringUtil.Find(SNBaka_FHUInflationModule._Line("oral.4", "Testname"), "Testname") == 0, "{name} fills into the editable line")
    ; restore
    h.bFHUInflateNarration = narr0
    If ctx0 == -9
        StorageUtil.UnsetIntValue(None, "SNBaka.FHU.EntryContext." + sId)
    Else
        StorageUtil.SetIntValue(None, "SNBaka.FHU.EntryContext." + sId, ctx0)
    EndIf
    If tier0 == -9
        StorageUtil.UnsetIntValue(None, "SNBaka.FHU.EntryTier." + sId)
    Else
        StorageUtil.SetIntValue(None, "SNBaka.FHU.EntryTier." + sId, tier0)
    EndIf
    If end0 == -9.0
        StorageUtil.UnsetFloatValue(None, "SNBaka.FHU.EntryEndRT." + sId)
    Else
        StorageUtil.SetFloatValue(None, "SNBaka.FHU.EntryEndRT." + sId, end0)
    EndIf
EndFunction

; ---------------------------------------------------------------- S371 the slavery hand-offs (quiet: captured, never acted)
Function _RunSlavery(SkyrimNet_BakaIntegration h, Actor p, Actor npc) Global
    Actor v = npc
    If !v
        v = p
    EndIf
    ClearEmitted()
    h._DDSellToSlavery(v, p)
    If h.IsSimpleSlaveryInstalled()
        Check("S02.sell", Emitted("sslv_entry"), "the sale reaches Simple Slavery's entry (captured)")
    Else
        Check("S01.sell-absent", !Emitted("sslv_entry"), "no Simple Slavery: the sale is refused")
    EndIf
    ClearEmitted()
    If npc
        h._DDEnslave(v, npc)
        If h.IsFollowerSlaveryInstalled()
            Check("S03.enslave", Emitted("fsm_enslave"), "taking a slave reaches Follower Slavery (captured)")
        Else
            Check("S03.enslave-absent", !Emitted("fsm_enslave"), "no Follower Slavery: taking a slave is refused")
        EndIf
    Else
        Skip("S03", "no NPC within 1000 units")
    EndIf
    ClearEmitted()
    h.OnSSLVExit(None, "Freed")
    Check("S04.exit", Emitted("ded_sslv_exit", "free again"), "the auction's end reaches the AI (captured)")
EndFunction
