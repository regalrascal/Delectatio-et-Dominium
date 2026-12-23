Scriptname SNBaka_OCumBridge Hidden
; S420: the only DeD script that names OCum's types (OCumScript, OCumMaleScript).
; Types of OPTIONAL mods may be named only in scripts like this one: when the mod is missing, the engine can refuse the
; WHOLE script that names its type (S419, tester logs). Callers check the mod's presence WITHOUT its types first and
; only then call in here. One mod per bridge. Gate: ded-build/pex_outside_types.py.
; Called by SNBaka_CumDetectionModule only, and only with OCum.esp in the load order.
; Quest EDIDs byte-confirmed in OCum.esp.

Bool Function MaleReady() Global
    Return (Quest.GetQuest("OCumMaleQuest") as OCumMaleScript) != None
EndFunction

Bool Function MainReady() Global
    Return (Quest.GetQuest("OCumQuest") as OCumScript) != None
EndFunction

; Out of any scene (ThreadID 0). S468: the area's own function, not OCum's generic ApplyCum - that one also sends OCum's
; "cum applied" events, which OStimNet narrates as a climax at the next scene start (the [REV-239] test: a scene opened
; on eleven phantom climaxes from the self-test's drives). Same overlay and mesh, no event. Areas as OCum's ApplyCum.
Function ApplyCum(Actor ak, String asArea) Global
    OCumMaleScript male = Quest.GetQuest("OCumMaleQuest") as OCumMaleScript
    If !male || !ak
        Return
    EndIf
    If asArea == "belly"
        male.ApplyCumBelly(ak, 1, 0)
    ElseIf asArea == "butt"
        male.ApplyCumButt(ak, 1, 0)
    ElseIf asArea == "chest"
        male.ApplyCumBoob(ak, 1, 0)
    ElseIf asArea == "face"
        male.ApplyCumFacial(ak, 1, 0)
    ElseIf asArea == "feet"
        male.ApplyCumFeet(ak, 1, 0)
    ElseIf asArea == "hands"
        male.ApplyCumHands(ak, 0)
    ElseIf asArea == "mouth"
        male.ApplyCumMouth(ak, 1, 0)
    ElseIf asArea == "rectum"
        male.ApplyCumAnal(ak, 0)
    ElseIf asArea == "thighs"
        male.ApplyCumThighs(ak, 0)
    ElseIf asArea == "throat"
        male.ApplyCumThroat(ak, 1, 0)
    ElseIf asArea == "vagina"
        male.ApplyCumVaginal(ak, 1, 0)
    Else
        Debug.Trace("[SNBaka.OCum] drive: no OCum area '" + asArea + "' -- S468")
        Return
    EndIf
    Debug.Trace("[SNBaka.OCum] drive " + asArea + " on " + ak.GetDisplayName() + " (the area's own function, no OCum event) -- S468")
EndFunction

Function Clean(Actor ak) Global
    OCumScript main = Quest.GetQuest("OCumQuest") as OCumScript
    If main
        main.CleanCumTexturesFromActor(ak)
    EndIf
EndFunction

Spell Function CumSpell() Global
    OCumMaleScript male = Quest.GetQuest("OCumMaleQuest") as OCumMaleScript
    If male && male.OCumSpell
        Return male.OCumSpell
    EndIf
    OCumScript main = Quest.GetQuest("OCumQuest") as OCumScript
    If main
        Return main.OCumSpell
    EndIf
    Return None
EndFunction

; OCum's "external overlays for vaginal/anal scenes" / "disable cum decals" settings.
Bool Function DrawsVagAnal() Global
    OCumScript main = Quest.GetQuest("OCumQuest") as OCumScript
    Return main && main.enableVagAnOverlays
EndFunction

Bool Function DecalsDisabled() Global
    OCumScript main = Quest.GetQuest("OCumQuest") as OCumScript
    Return main && main.disableCumDecal
EndFunction

; S521c: OCum's own "disable cum shots" switch. It stops only the flying shot; decals, amounts and events go on.
Bool Function ShotsDisabled() Global
    OCumScript main = Quest.GetQuest("OCumQuest") as OCumScript
    Return main && main.disableCumshot
EndFunction

Function SetShotsDisabled(Bool abOff) Global
    OCumScript main = Quest.GetQuest("OCumQuest") as OCumScript
    If main
        main.disableCumshot = abOff
    EndIf
EndFunction

; A body overlay; its slot, -1 = no free one.
Int Function DrawBody(Actor ak, String asTexture) Global
    OCumMaleScript male = Quest.GetQuest("OCumMaleQuest") as OCumMaleScript
    If male
        Return male.CumOntoArea(ak, asTexture, "Body")
    EndIf
    Return -1
EndFunction
