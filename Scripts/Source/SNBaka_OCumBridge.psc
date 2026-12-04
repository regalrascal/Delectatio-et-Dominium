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

; OCum's generic entry, out of any scene (ThreadID 0).
Function ApplyCum(Actor ak, String asArea) Global
    OCumMaleScript male = Quest.GetQuest("OCumMaleQuest") as OCumMaleScript
    If male
        male.ApplyCum(ak, ak, asArea, 1, 1.0, "", 0)
    EndIf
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

; A body overlay; its slot, -1 = no free one.
Int Function DrawBody(Actor ak, String asTexture) Global
    OCumMaleScript male = Quest.GetQuest("OCumMaleQuest") as OCumMaleScript
    If male
        Return male.CumOntoArea(ak, asTexture, "Body")
    EndIf
    Return -1
EndFunction
