; REV-24 Task 2 (user ruling: OPTION A, ReferenceAlias load reset — replaces the rev-21 4a
; stamp heuristic): a tiny load-reset alias. Attached (via the modified SkyrimNet_AnimationsGS.esp,
; quest SNAnimGS_LoadAlias, player ReferenceAlias — the exact skynet_PlayerAlias production pattern
; from SkyrimNet.esp quest 0x802) so it receives OnPlayerLoadGame, which Quest scripts do NOT
; (proven twice: GS OnUpdate heuristic + Baka's own dead OnPlayerLoadGame at BakaIntegration.psc:379).
; The muse toggle is SESSION-SCOPED by standing ruling; this makes the flag agree with the stateless
; grid button at EVERY load by construction — no clock inference, no staleness window.
; Doubles as the rev-24 2a probe: the unconditional boot sentinel below proves the alias fires.
Scriptname SkyrimNet_AnimGS_LoadAlias extends ReferenceAlias

; S465: until S465 this script never bound (the esp listed it as a quest script; S464). The load work runs on every load
; (OnPlayerLoadGame) and when the alias starts (OnInit: a new game, or DeD_MCM's restart of the quest on a save whose alias
; never filled).
Event OnPlayerLoadGame()
    _LoadHook("load")
EndEvent

Event OnInit()
    _LoadHook("alias start")
EndEvent

Function _LoadHook(String asWhy)
    Debug.Trace("[SNAnimGS] load alias: " + asWhy + " -- S465")
    SkyrimNet_AnimationsGS gs = Game.GetFormFromFile(0xD61, "SkyrimNet_AnimationsGS.esp") as SkyrimNet_AnimationsGS
    If gs
        gs.RegisterWithFramework(asWhy)   ; S457 L7
        gs.SweepPoseCalm(asWhy)           ; S458 calm guard: a calm whose pose is gone is released
        gs.KickPoseSweep()                ; S458 calm guard: listed posers still time out
    EndIf
    If StorageUtil.GetIntValue(None, "GSAnim.Muse", 0) == 1
        StorageUtil.SetIntValue(None, "GSAnim.Muse", 0)
        Debug.Trace("[SNAnimGS] muse session scope: reset to OFF (" + asWhy + ", alias) - the toggle is session-scoped (rev-24 Option A)")
    EndIf
EndFunction
