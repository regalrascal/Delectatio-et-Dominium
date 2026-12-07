Scriptname SkyrimNet_BakaSelfTest
{S457 (module separation): Baka's self-test checks (S01-S04, the slavery hand-offs, S371), moved from DeD_SelfTest into
Baka. Baka's quest runs Run on the Framework's "DeD_SelfTest" event for "baka". The harness stays the Framework's.}

; ---------------------------------------------------------------- S371 the slavery hand-offs (quiet: captured, never acted)
Function Run(SkyrimNet_BakaIntegration h) Global
    Actor p = Game.GetPlayer()
    Actor npc = DeD_SelfTest._NearestNPC(p)
    Actor v = npc
    If !v
        v = p
    EndIf
    DeD_SelfTest.ClearEmitted()
    h._DDSellToSlavery(v, p)
    If h.IsSimpleSlaveryInstalled()
        DeD_SelfTest.Check("S02.sell", DeD_SelfTest.Emitted("sslv_entry"), "the sale reaches Simple Slavery's entry (captured)")
    Else
        DeD_SelfTest.Check("S01.sell-absent", !DeD_SelfTest.Emitted("sslv_entry"), "no Simple Slavery: the sale is refused")
    EndIf
    DeD_SelfTest.ClearEmitted()
    If npc
        h._DDEnslave(v, npc)
        If h.IsFollowerSlaveryInstalled()
            DeD_SelfTest.Check("S03.enslave", DeD_SelfTest.Emitted("fsm_enslave"), "taking a slave reaches Follower Slavery (captured)")
        Else
            DeD_SelfTest.Check("S03.enslave-absent", !DeD_SelfTest.Emitted("fsm_enslave"), "no Follower Slavery: taking a slave is refused")
        EndIf
    Else
        DeD_SelfTest.Skip("S03", "no NPC within 1000 units")
    EndIf
    DeD_SelfTest.ClearEmitted()
    h.OnSSLVExit(None, "Freed")
    DeD_SelfTest.Check("S04.exit", DeD_SelfTest.Emitted("ded_sslv_exit", "free again"), "the auction's end reaches the AI (captured)")
    _S462(h)
EndFunction

; ---------------------------------------------------------------- S462: module separation + the 0.6.6 features
; (user: "test the new features and make sure there are no issues created by rearranging the module code")
Function _S462(SkyrimNet_BakaIntegration h) Global
    Actor p = Game.GetPlayer()
    DeD_SelfTest.Check("B01.registry", DeDService.ModuleActive("baka") && DeDService.ModuleHost("baka") == h, "Baka is registered with DeDService and hosts itself -- S462")
    ; B02 the other modules' services exist only while those modules run (Baka reads them, never their scripts)
    Bool fhu = DeDService.HasService("fhu.state") == DeDService.ModuleActive("fhu")
    Bool cum = DeDService.HasService("cum.state") == DeDService.ModuleActive("cum")
    Bool gs = DeDService.HasService("idle.gs") == DeDService.ModuleActive("gs-poses")
    Bool st = !DeDService.HasService("tattoo.picker") || DeDService.ModuleActive("slavetats")
    DeD_SelfTest.Check("B02.services", fhu && cum && gs && st, "services follow their modules: fhu " + DeDService.ModuleActive("fhu") + ", cum " + DeDService.ModuleActive("cum") + ", gs-poses " + DeDService.ModuleActive("gs-poses") + ", slavetats " + DeDService.ModuleActive("slavetats") + " (agree: " + fhu + " " + cum + " " + gs + " " + st + ")")
    ; B03 S458: the creature switches were turned on once in this save
    DeD_SelfTest.Check("B03.creature-seed", StorageUtil.GetIntValue(None, "SNBaka.CreatureDefaults.S458", 0) == 1, "creature defaults seeded once (Creature Escalation " + h.bCreatureEscalation + ", Can Target the Player " + h.bCreatureOnPlayer + ")")
    DeD_SelfTest.Note("B03.cadence", "Mephala every " + StorageUtil.GetFloatValue(None, "SNBaka.MephalaCadence", 60.0) + " s, Molag Bal every " + StorageUtil.GetFloatValue(None, "SNBaka.MolagBalCadence", 60.0) + " s (default 60)")
    ; B04 S458: Baka and DeD Defeat classify people the same way where the skeleton decides
    Actor npc = DeD_SelfTest._NearestNPC(p)
    Actor[] pair = new Actor[2]
    pair[0] = p
    pair[1] = p
    If npc
        pair[1] = npc
    EndIf
    Bool okP = !h._IsCreatureActor(p)
    Bool okN = True
    String nn = "no NPC near"
    If npc
        nn = npc.GetDisplayName()
        okN = DeDService.SkeletonClass(npc) < 0 || h._IsCreatureActor(npc) == !DeDService.IsPerson(npc)
    EndIf
    DeD_SelfTest.Check("B04.classify", okP && okN && !SkyrimNet_BakaIntegration._AnyCreatureIn(pair), "the player and " + nn + " are people to Baka as to DeD Defeat")
    ; B05 / B06 S458: a creature gets a struggle key (its animation, or the animation-free one); the scene lookup is cached
    Actor c = DeD_SelfTest._NearestCreature(p)
    If c
        String cn = c.GetDisplayName()
        String anim = h._CreatureAnimKey(c)
        String k = h._CreatureStruggleKey(c, True, True)
        DeD_SelfTest.Check("B05.creature-key", k != "" || !h._IsCreatureActor(c), cn + ": struggle key '" + k + "' (Baka animation '" + anim + "', creature " + h._IsCreatureActor(c) + ")")
        StorageUtil.UnsetFormValue(c, "SNBaka.SceneCheckFor")
        StorageUtil.UnsetFloatValue(c, "SNBaka.SceneCheckAt")
        StorageUtil.UnsetIntValue(c, "SNBaka.SceneCheck")
        Float t0 = Utility.GetCurrentRealTime()
        Bool has = h._CreatureSceneExists(c, p)
        Float t1 = Utility.GetCurrentRealTime() - t0
        Float at1 = StorageUtil.GetFloatValue(c, "SNBaka.SceneCheckAt", -1.0)
        Bool has2 = h._CreatureSceneExists(c, p)
        DeD_SelfTest.Check("B06.scene-check", has == has2 && at1 == StorageUtil.GetFloatValue(c, "SNBaka.SceneCheckAt", -2.0), cn + " with you: scenes " + has + " (lookup " + t1 + " s, the second answer from the cache)")
        StorageUtil.UnsetFormValue(c, "SNBaka.SceneCheckFor")
        StorageUtil.UnsetFloatValue(c, "SNBaka.SceneCheckAt")
        StorageUtil.UnsetIntValue(c, "SNBaka.SceneCheck")
    Else
        DeD_SelfTest.Skip("B05-B06", "no creature within 2000 units (stand near a dog, a horse or a wolf to run these)")
    EndIf
    ; B07 S460: a second render within 10 s reuses the furniture scan of the cell
    String j1 = SkyrimNet_BakaIntegration.GetNearbyFurnitureActors(p)
    Float rt1 = StorageUtil.GetFloatValue(None, "SNBaka.Furn.RT", -1.0)
    Float t2 = Utility.GetCurrentRealTime()
    String j2 = SkyrimNet_BakaIntegration.GetNearbyFurnitureActors(p)
    Float dt = Utility.GetCurrentRealTime() - t2
    DeD_SelfTest.Check("B07.furn-cache", j1 == j2 && rt1 == StorageUtil.GetFloatValue(None, "SNBaka.Furn.RT", -1.0), "the second furniture render reused the scan (" + dt + " s): " + j2)
EndFunction
