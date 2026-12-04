Scriptname SNBaka_ArousalBridge Hidden
; S420: the only DeD script that names SexLab Aroused's type (slaFrameworkScr).
; Types of OPTIONAL mods may be named only in scripts like this one: when the mod is missing, the engine can refuse the
; WHOLE script that names its type (S419, tester logs). Callers check the mod's presence WITHOUT its types first and
; only then call in here. One mod per bridge. Gate: ded-build/pex_outside_types.py.
; Call only when Quest.GetQuest("sla_Framework") is not None.

; The actor's arousal, -1 = unknown.
Int Function SLArousal(Actor ak) Global
    slaFrameworkScr sla = Quest.GetQuest("sla_Framework") as slaFrameworkScr
    If !sla || !ak
        Return -1
    EndIf
    Return sla.GetActorArousal(ak)
EndFunction
