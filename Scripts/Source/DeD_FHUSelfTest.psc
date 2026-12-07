Scriptname DeD_FHUSelfTest
{S457 (module separation): the FHU module's self-test checks (F01-F10), moved from DeD_SelfTest (S367) into the module.
DeD_FHUHost.RunSelfTest calls Run. The harness (Check / Skip / Emitted) stays the Framework's.}

; ---------------------------------------------------------------- FHU classification + the sensation grid
Function Run(DeD_FHUHost h) Global
    Actor p = Game.GetPlayer()
    If !SNBaka_FHUInflationModule.Installed()
        DeD_SelfTest.Skip("F*", "Fill Her Up not installed")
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
    DeD_SelfTest.ClearEmitted()
    ; oral-only fill (FHU's amount excludes oral; DeD's total includes it)
    SNBaka_FHUInflationModule._FireChange(h, p, 0.0, 0.3, 0.0, 0.0, 0.0, 0.0, 0.0, 0.3, False, False)
    DeD_SelfTest.Check("F01.oral", DeD_SelfTest.Emitted("sdb_fhu_inflate", "throat"), "an oral-only fill gets the oral line")
    DeD_SelfTest.Check("F02.facts", DeD_SelfTest.Emitted("sdb_fhu_inflate", "not their choice") && DeD_SelfTest.Emitted("sdb_fhu_inflate", "running high"), "consent + arousal facts appended")
    DeD_SelfTest.ClearEmitted()
    ; digestion: oral down + anal up with Digest Sperm on -> silent
    SNBaka_FHUInflationModule._FireChange(h, p, 1.0, 1.0, 0.0, 0.0, 0.5, 0.8, 0.5, 0.2, True, False)
    DeD_SelfTest.Check("F03.digest", !DeD_SelfTest.Emitted("sdb_fhu_inflate") && !DeD_SelfTest.Emitted("sdb_fhu_deflate_oral"), "digestion is silent")
    ; absorption: vaginal drop inside the absorb window -> silent
    SNBaka_FHUInflationModule._FireChange(h, p, 1.0, 0.6, 1.0, 0.6, 0.0, 0.0, 0.0, 0.0, False, True)
    DeD_SelfTest.Check("F04.absorb", !DeD_SelfTest.Emitted("sdb_fhu_deflate_vaginal"), "absorption is silent")
    ; a full expel to zero (was silent before leg 1)
    SNBaka_FHUInflationModule._FireChange(h, p, 0.6, 0.0, 0.6, 0.0, 0.0, 0.0, 0.0, 0.0, False, False)
    DeD_SelfTest.Check("F05.expel", DeD_SelfTest.Emitted("sdb_fhu_deflate_vaginal"), "a full vaginal expel gets its cue")
    ; anal fill on top of a big vaginal load -> the anal line (the orifice that was filled)
    DeD_SelfTest.ClearEmitted()
    SNBaka_FHUInflationModule._FireChange(h, p, 3.0, 3.5, 3.0, 3.0, 0.0, 0.5, 0.0, 0.0, False, False)
    DeD_SelfTest.Check("F06.orifice", DeD_SelfTest.Emitted("sdb_fhu_inflate", "bowels"), "the cue names the orifice just filled")
    ; size tiers (max = the user's FHU max inflation)
    Float m = SNBaka_FHUInflationModule._FHUMaxInflation()
    DeD_SelfTest.Check("F07.small", SNBaka_FHUInflationModule._FillSize(1, m * 0.1, m * 0.1, m * 0.1) == 1, "10% of max = small")
    DeD_SelfTest.Check("F08.large", SNBaka_FHUInflationModule._FillSize(1, m * 0.6, m * 0.6, m * 0.6) == 3, "60% of max = large")
    DeD_SelfTest.Check("F09.extreme", SNBaka_FHUInflationModule._FillSize(1, m * 0.3, m * 1.2, m * 1.2) == 4, "past max = extreme")
    DeD_SelfTest.Check("F10.line", StringUtil.Find(SNBaka_FHUInflationModule._Line("oral.4", "Testname"), "Testname") == 0, "{name} fills into the editable line")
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
