Scriptname DeD3DCumFX Hidden
{S510, re-ported to 3D CumFX 0.6.0 in S521: the DeD bridge for 3D CumFX (DeD3DCumFXBridge.dll, spec
docs/specs/ded-3dcumfx-bridge.md). Every function is safe to call with the bridge or 3D CumFX absent: Ready() is False
and the rest do nothing. Mod events it sends (giver = a FormID as a signed decimal Int string, "0" = unknown):
DeD_CumFX_Shot (sender = the shooter), DeD_CumFX_Landed (sender = the receiver, strArg "shot|<giver>|<part>" or
"other|<giver>|<part>", numArg = goo added; part = face, mouth, chest, belly, vagina, rectum, butt, thighs, feet, hands
or "" when unknown), DeD_CumFX_Mouth (sender = the receiver, strArg "<giver>", numArg = the volume that went in),
DeD_CumFX_Swallowed (sender = the receiver, strArg "<giver>"), DeD_CumFX_Cleared (sender = the person whose goo is all
gone).}

; True when 3D CumFX 0.6.0 is loaded and the bridge hooked it.
Bool Function Ready() Global Native
; Why the bridge is or is not ready (for the log / the panel).
String Function Status() Global Native
; How much goo 3D CumFX shows on akActor now (0 = none).
Int Function GooCount(Actor akActor) Global Native
; Fades akActor's goo (3D CumFX's own per-person fade). False when they have none or the bridge is off.
Bool Function Clear(Actor akActor) Global Native
; Fades everyone's goo.
Function ClearAll() Global Native
; True: DeD decides when goo goes (3D CumFX's own fading and washing held off). False: 3D CumFX's own settings.
Function SetExternalLifetime(Bool abOn) Global Native
; False: 3D CumFX's climax shots (OStim / SexLab climaxes, its climax timer) are not started (DeD's Climax Visuals
; "OStrands only"). Its hand spray is not touched.
Function SetClimaxShots(Bool abOn) Global Native
; False: OStrands 0.8.0 starts no semen at a climax (S521c). Its strands, drips and own settings are not touched.
Function SetOStrandsSemen(Bool abOn) Global Native
; True when OStrands 0.8.0 is loaded and its semen can be held back.
Bool Function OStrandsReady() Global Native
; True when OStrands (0_OStrands.dll) is loaded.
Bool Function HasOStrands() Global Native
