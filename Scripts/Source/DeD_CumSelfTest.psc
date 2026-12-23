Scriptname DeD_CumSelfTest
{S457 (module separation): the Cum module's self-test checks (C01-C19, W01-W09), moved from DeD_SelfTest (S367) into
the module. DeD_SelfTest.Run (the Framework) sends DeD_SelfTest "cum"; DeD_CumHost.RunSelfTest calls Run here. The
harness (Check / Skip / Emitted) stays the Framework's.}

Function Run(DeD_CumHost h) Global
    Actor p = Game.GetPlayer()
    Actor npc = DeD_SelfTest._NearestNPC(p)
    ; ---- save what we touch ----
    Float savedClock = StorageUtil.GetFloatValue(None, "DeD.PlayClock", 0.0)
    Float savedLife = StorageUtil.GetFloatValue(None, "SNBaka.CumLifetimeMin", 10.0)
    Bool hadLifeKey = StorageUtil.HasFloatValue(None, "SNBaka.CumLifetimeMin")
    Int savedCumOn = StorageUtil.GetIntValue(None, "DeD.Cum.Detection", 1)
    Int savedMore = StorageUtil.GetIntValue(None, "DeD.Cum.MoreCum", 0)
    Int savedHold = StorageUtil.GetIntValue(None, "SNBaka.CumHoldDecals", 1)    ; S413
    StorageUtil.SetIntValue(None, "SNBaka.CumHoldDecals", 1)
    StorageUtil.SetIntValue(None, "DeD.Cum.Detection", 1)
    StorageUtil.SetIntValue(None, "DeD.Cum.MoreCum", 0)
    DeD_SelfTest.ClearEmitted()
    SNBaka_CumDetectionModule._ClearActor(p, "self-test start")
    If npc
        SNBaka_CumDetectionModule._ClearActor(npc, "self-test start")
    EndIf

    _RunCum(h, p, npc)
    _RunWipe(h, p, npc)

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
    StorageUtil.SetIntValue(None, "DeD.Cum.Detection", savedCumOn)
    StorageUtil.SetIntValue(None, "DeD.Cum.MoreCum", savedMore)
    SNBaka_CumDetectionModule.RearmAmbientRule()
    Debug.Trace("[DeD.Test] cum module checks done -- S457")
EndFunction

; Push the play clock forward (simulated play time).
Function AdvanceClock(Float afSec) Global
    SNBaka_CumDetectionModule._AdvancePlayClock()
    StorageUtil.SetFloatValue(None, "DeD.PlayClock", StorageUtil.GetFloatValue(None, "DeD.PlayClock", 0.0) + afSec)
EndFunction

; ---------------------------------------------------------------- the cum state machine
Function _RunCum(DeD_CumHost h, Actor p, Actor npc) Global
    StorageUtil.SetFloatValue(None, "SNBaka.CumLifetimeMin", 10.0)
    SNBaka_CumDetectionModule._WriteCumState(h, p, "vagina", "sexlab_pplus")
    DeD_SelfTest.Check("C01.mark", SNBaka_CumDetectionModule._IsMarked(p), "player marked by a synthetic application")
    DeD_SelfTest.Check("C02.location", StorageUtil.StringListFind(p, "DeD_Cum_Locations", "vagina") >= 0, "location recorded")
    DeD_SelfTest.Check("C03.any", DeDService.GetStateBool(None, "cum.any", False), "rule predicate cum.any is TRUE")
    DeD_SelfTest.Check("C18.any-case", DeDService.GetStateBool(None, "CUM.ANY", False), "state keys ignore upper and lower case (S413)")
    Float play0 = DeDService.GetPlaySeconds()
    Utility.Wait(3.0)
    DeD_SelfTest.Check("C19.play-clock", DeDService.GetPlaySeconds() > play0, "the play clock runs while the game does (S413)")
    Float applied = DeDService.GetStateFloat(p, "cum.last_applied_rt", 0.0)
    DeD_SelfTest.Check("C04.expiry", Math.Abs(SNBaka_CumDetectionModule._ExpiresOf(p) - (applied + 600.0)) < 1.0, "expiry = applied + 10 min")
    StorageUtil.SetFloatValue(None, "SNBaka.CumLifetimeMin", 1.0)
    DeD_SelfTest.Check("C05.lasts-live", Math.Abs(SNBaka_CumDetectionModule._ExpiresOf(p) - (applied + 60.0)) < 1.0, "a Cum Lasts change applies to marked actors at once")
    ; expiry by the play clock
    AdvanceClock(61.0)
    SNBaka_CumDetectionModule.HandleCumAmbientDue(h, 0.0, None)
    DeD_SelfTest.Check("C06.expires", !SNBaka_CumDetectionModule._IsTracked(p), "cleared after 61 s of play at Cum Lasts = 1 min")
    ; a re-application restarts the timer
    SNBaka_CumDetectionModule._WriteCumState(h, p, "mouth", "sexlab_pplus")
    AdvanceClock(40.0)
    SNBaka_CumDetectionModule._WriteCumState(h, p, "mouth", "sexlab_pplus")
    AdvanceClock(40.0)
    SNBaka_CumDetectionModule.HandleCumAmbientDue(h, 0.0, None)
    DeD_SelfTest.Check("C07.reapply", SNBaka_CumDetectionModule._IsMarked(p), "still marked 80 s after the first, 40 s after the second application")
    DeD_SelfTest.Check("C08.ambient", DeD_SelfTest.Emitted("sdb_cum_ambient", p.GetDisplayName()), "the ambient cue names the wearer (captured, not sent)")
    ; two actors at once
    If npc
        SNBaka_CumDetectionModule._WriteCumState(h, npc, "face", "ocum")
        DeD_SelfTest.Check("C09.two", SNBaka_CumDetectionModule._IsTracked(p) && SNBaka_CumDetectionModule._IsTracked(npc), "player and " + npc.GetDisplayName() + " tracked together")
        DeD_SelfTest.Check("C10.deco-self", StringUtil.Find(SNBaka_CumDetectionModule.GetDedCum(npc), "\"self\": true") >= 0, "get_ded_cum on the NPC reports self")
        ; S535b: player and NPC are both marked here: each must be told of the other, never of themselves
        Bool both = p.GetParentCell() == npc.GetParentCell()
        String anyN = SNBaka_CumDetectionModule.GetDedCumAny(npc)
        DeD_SelfTest.Check("C11.deco-any", !both || StringUtil.Find(anyN, "\"any\": true") >= 0, "get_ded_cum_any is TRUE beside another marked actor")
        DeD_SelfTest.Check("C11b.not-self", StringUtil.Find(anyN, "\"" + npc.GetDisplayName() + "\"") < 0, "a marked actor is never their own bystander")
        SNBaka_CumDetectionModule._ClearActor(npc, "self-test")
    Else
        DeD_SelfTest.Skip("C09-C11", "no NPC within 1000 units")
    EndIf
    ; water and weather (the test override stands in for the real thing)
    StorageUtil.SetFloatValue(None, "SNBaka.CumLifetimeMin", 10.0)
    StorageUtil.SetStringValue(None, "DeD.Test.Wash", "rain")
    SNBaka_CumDetectionModule.HandleCumAmbientDue(h, 0.0, None)
    DeD_SelfTest.Check("C12.rain-1", SNBaka_CumDetectionModule._IsMarked(p), "one rainy tick keeps it (doorway rule)")
    SNBaka_CumDetectionModule.HandleCumAmbientDue(h, 0.0, None)
    DeD_SelfTest.Check("C13.rain-2", !SNBaka_CumDetectionModule._IsTracked(p), "two rainy ticks in a row clear it")
    SNBaka_CumDetectionModule._WriteCumState(h, p, "mouth", "sexlab_pplus")
    StorageUtil.SetStringValue(None, "DeD.Test.Wash", "swimming")
    SNBaka_CumDetectionModule.HandleCumAmbientDue(h, 0.0, None)
    DeD_SelfTest.Check("C14.swim", !SNBaka_CumDetectionModule._IsTracked(p), "swimming clears it on the next tick")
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
        DeD_SelfTest.Check("C15.bath", !SNBaka_CumDetectionModule._IsTracked(p), "a Bathing in Skyrim wash event clears it")
    Else
        DeD_SelfTest.Skip("C15.bath", "Bathing in Skyrim not installed")
    EndIf
    ; another mod's SexLab clear: keep what SexLab still shows
    If SkyrimNet_BakaSL.Installed() && SkyrimNet_BakaSL._PplusDetected() == 1
        ; S467 (S466 C17): P+ fills its applied-texture list BEFORE DeD hears the application, so the hold has a stamp to
        ; hold; the test now does the same (it filled the list after the writes, and C17 read an unheld 0).
        StorageUtil.IntListClear(p, "SexLabAppliedTextureList")
        StorageUtil.IntListAdd(p, "SexLabAppliedTextureList", 0, False)
        StorageUtil.IntListAdd(p, "SexLabAppliedTextureList", 2, False)
        SNBaka_CumDetectionModule._WriteCumState(h, p, "vagina", "sexlab_pplus")
        SNBaka_CumDetectionModule._WriteCumState(h, p, "rectum", "sexlab_pplus")
        Utility.Wait(3.5)    ; past our own clear's echo guard
        StorageUtil.IntListClear(p, "SexLabAppliedTextureList")
        StorageUtil.IntListAdd(p, "SexLabAppliedTextureList", 0, False)    ; SexLab still shows the vaginal decal only (-- S467)
        Int ch = ModEvent.Create("SexLabClearCum")
        ModEvent.PushForm(ch, p)
        ModEvent.PushInt(ch, 1)
        ModEvent.Send(ch)
        Utility.Wait(2.5)
        DeD_SelfTest.Check("C16.reconcile", StorageUtil.StringListFind(p, "DeD_Cum_Locations", "vagina") >= 0 && StorageUtil.StringListFind(p, "DeD_Cum_Locations", "rectum") < 0, "a partial SexLab clean keeps vagina, drops rectum")
        Float held = StorageUtil.GetFloatValue(p, "SexLabLastAppliedTime0", 0.0)
        DeD_SelfTest.Check("C17.hold", held > SexLabUtil.GetCurrentGameRealTime() + 60.0, "the SexLab decal stamp is held into the future (" + held + ")")
        SNBaka_CumDetectionModule._ClearActor(p, "self-test")
    Else
        DeD_SelfTest.Skip("C16-C17", "SexLab P+ not running")
    EndIf
EndFunction

; ---------------------------------------------------------------- the cloth wipe + the NPC action
Function _RunWipe(DeD_CumHost h, Actor p, Actor npc) Global
    Form wrap = Game.GetFormFromFile(0x034CD6, "Skyrim.esm")
    If !wrap
        DeD_SelfTest.Skip("W*", "Linen Wrap not found")
        Return
    EndIf
    SNBaka_CumDetectionModule._WriteCumState(h, p, "vagina", "sexlab_pplus")
    If p.GetItemCount(wrap) == 0 && !SNBaka_CumDetectionModule._FindCloth(p)
        DeD_SelfTest.Check("W01.no-cloth", SNBaka_CumDetectionModule.WipeCum(p, p, "all", "") != "", "refused without a cloth")
    Else
        DeD_SelfTest.Skip("W01.no-cloth", "you carry a cloth already (not touched)")
    EndIf
    p.AddItem(wrap, 2, True)
    Int before = p.GetItemCount(wrap)
    SNBaka_CumDetectionModule._WriteCumState(h, p, "mouth", "sexlab_pplus")
    DeD_SelfTest.ClearEmitted()
    String r1 = SNBaka_CumDetectionModule.WipeCum(p, p, "mouth", "")
    DeD_SelfTest.Check("W02.part", r1 == "" && StorageUtil.StringListFind(p, "DeD_Cum_Locations", "mouth") < 0 && SNBaka_CumDetectionModule._IsMarked(p), "wiping the mouth keeps the rest")
    DeD_SelfTest.Check("W03.used", p.GetItemCount(wrap) == before - 1, "one Linen Wrap used")
    DeD_SelfTest.Check("W04.event", DeD_SelfTest.Emitted("sdb_cum_wiped", "wipes the cum"), "the wipe narration event (captured)")
    String r2 = SNBaka_CumDetectionModule.WipeCum(p, p, "all", "")
    DeD_SelfTest.Check("W05.all", r2 == "" && !SNBaka_CumDetectionModule._IsTracked(p), "wiping it all off clears the player")
    ; SkyrimNet-SexLab sync
    If Game.IsPluginInstalled("SkyrimNet_SexLab.esp") && p.GetItemCount(wrap) > 0
        SNBaka_CumDetectionModule._WriteCumState(h, p, "vagina", "sexlab_pplus")
        SkyrimNet_SexLab_Decorators.RecordCum(p, False, True, False)
        DeD_SelfTest.Check("W06.snsl-before", SkyrimNet_SexLab_Decorators.CumParts(p) != "", "SkyrimNet-SexLab records cum")
        SNBaka_CumDetectionModule.WipeCum(p, p, "all", "")
        DeD_SelfTest.Check("W07.snsl-after", SkyrimNet_SexLab_Decorators.CumParts(p) == "", "DeD's wipe cleared SkyrimNet-SexLab's record too")
    Else
        DeD_SelfTest.Skip("W06-W07", "SkyrimNet-SexLab not installed (or no wrap left)")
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
            DeD_SelfTest.Check("W08.npc-yes", h.WipeCum_IsEligible(npc), npc.GetDisplayName() + " with a wrap may wipe the marked player")
        Else
            DeD_SelfTest.Skip("W08.npc-yes", npc.GetDisplayName() + " is not in reach")
        EndIf
        SNBaka_CumDetectionModule._ClearActor(p, "self-test")
        DeD_SelfTest.Check("W09.npc-no", !h.WipeCum_IsEligible(npc), "not offered once nobody is marked")
        npc.RemoveItem(wrap, 1, True)
    Else
        DeD_SelfTest.Skip("W08-W09", "no NPC within 1000 units")
    EndIf
EndFunction
