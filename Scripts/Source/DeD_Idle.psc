Scriptname DeD_Idle Hidden
; S457 L7 (module separation): the idle-interrupt helpers, moved verbatim from SkyrimNet_AnimationsGS (_IdleClass /
; _ExitIdle, REV-135..137). They read only the actor's own state, so they are the Framework's: GS Poses and Baka both
; call them here and neither needs the other's script. Log tags unchanged ([SNAnimGS] idle-svc ...). ASCII only.

Int Function IdleClass(Actor ak) Global
    If !ak
        Return 0
    EndIf
    If ak.GetSleepState() != 0
        Return -1
    EndIf
    If ak.IsBleedingOut()
        Return -2
    EndIf
    If StorageUtil.GetIntValue(ak, "SNBaka.OnGround", 0) == 1
        Return -2
    EndIf
    If DeDService.IsDowned(ak)
        Return -2
    EndIf
    If ak.IsOnMount()
        Return -3
    EndIf
    If ak.IsSwimming()
        Return -4
    EndIf
    If ak.IsSneaking()
        Return -5
    EndIf
    ; REV-137 (user ruling, 2026-10-22 session): the dialogue guard is REMOVED
    ; -- no dialogue class in the taxonomy at all. HONEST LIMIT, updated to
    ; record the ruling: the REV-136 vanilla-Dialogue-Menu discriminator
    ; (UI.IsMenuOpen) was ruled out by the user -- poses are to be tested
    ; UNGUARDED against dialogue; guards removed pending live testing. The
    ; old -6 mid-dialogue class is retired; scripted/quest idles have no
    ; direct Papyrus native and are covered only by the fire-time
    ; scene/combat guard in _IdleFirePath (surfaced in the REV-135 gate
    ; report; unchanged by this removal).
    If ak.GetSitState() != 0
        Return 1
    EndIf
    If ak.GetFurnitureReference()
        Return 2
    EndIf
    Return 0
EndFunction

Bool Function ExitIdle(Actor ak, Int iClass) Global
    If !ak || (iClass != 1 && iClass != 2)
        Return False
    EndIf
    ak.SetDontMove(True)   ; REV-137a: stand-window hold -- blocks walk-away, not the stand
    ; REV-137b: the DontMove span WIDENED -- held through CONFIRM and the fire handoff
    ; (the [REV-138] dogfood evidence: 8/8 BACKSTOP re-anchors were class 2 -- the
    ; sandbox package walked freshly-standed actors to a nearby idle marker inside
    ; the confirm->recheck->fire window the moment DontMove cleared; sub-poll re-sits
    ; produced the exit-FAILED refusals). Released ONLY by the no-fire legs
    ; (_ReleaseIdleHold) and the pose-end machinery (_StopActorPose clears both
    ; restraints) -- a fired pose never strands the hold.
    Debug.SendAnimationEvent(ak, "IdleForceDefaultState")
    Float fStart = Utility.GetCurrentRealTime()
    While (Utility.GetCurrentRealTime() - fStart) < 4.0
        If ak.GetSitState() == 0
            ; REV-137b: NO SetDontMove(False) here -- the hold persists through fire
            If ak.GetFurnitureReference()
                Debug.Trace("[SNAnimGS] idle-svc exit confirmed: SitState clear, furniture-ref PERSISTED (named discriminator): " + ak.GetDisplayName() + " class=" + iClass)
            Else
                Debug.Trace("[SNAnimGS] idle-svc exit confirmed: both anchors clear: " + ak.GetDisplayName() + " class=" + iClass)
            EndIf
            Debug.Trace("[SNAnimGS] idle-svc exit confirmed: hold spans through fire handoff (REV-137b): " + ak.GetDisplayName() + " class=" + iClass)
            Return True
        EndIf
        Utility.Wait(0.1)   ; REV-137b: 0.25 -> 0.1 poll (sub-0.25s stand/resit races defeated the [REV-138] poll)
    EndWhile
    ; FAIL at 4.0s -- NAME the persisted anchor (the REV-137a hypothesis-pair discriminator)
    String sWhich = "sitstate"
    If ak.GetSitState() == 0
        sWhich = "furniture-ref (sitstate clear)"
    ElseIf ak.GetFurnitureReference()
        sWhich = "sitstate AND furniture-ref"
    EndIf
    ak.SetDontMove(False)
    Debug.Trace("[SNAnimGS] idle-svc exit FAILED after 4.0s: " + ak.GetDisplayName() + " class=" + iClass + " -- persisted: " + sWhich)
    Return False
EndFunction
