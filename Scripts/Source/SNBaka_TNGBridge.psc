Scriptname SNBaka_TNGBridge Hidden
; FHU-RECV: the only DeD script that calls The New Gentleman. Callers check TheNewGentleman.esp first.
; Called by SNBaka_FHUInflationModule only.

; The TNG add-on on this actor; None = none (or TNG could not tell).
Armor Function Addon(Actor ak) Global
    If !ak
        Return None
    EndIf
    Return TNG_PapyrusUtil.GetActorAddon(ak)
EndFunction
