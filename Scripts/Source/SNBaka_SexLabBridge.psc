Scriptname SNBaka_SexLabBridge Hidden
; S420: the only DeD script that names SexLab's types (SexLabFramework, ssl*).
; Types of OPTIONAL mods may be named only in scripts like this one: when the mod is missing, the engine can refuse the
; WHOLE script that names its type (S419, tester logs). Callers check the mod's presence WITHOUT its types first and
; only then call in here. One mod per bridge. Gate: ded-build/pex_outside_types.py.
; Called by SkyrimNet_BakaSL only, and only with SexLab.esm in the load order.

SexLabFramework Function _SL() Global
    Return Game.GetFormFromFile(0x000D62, "SexLab.esm") as SexLabFramework
EndFunction

Bool Function Ready() Global
    Return _SL() != None
EndFunction

Faction Function AnimFaction() Global
    SexLabFramework sl = _SL()
    If sl
        Return sl.AnimatingFaction
    EndIf
    Return None
EndFunction

; SexLab's version, 0 = not readable.
Int Function Version() Global
    SexLabFramework sl = _SL()
    If sl
        Return sl.GetVersion()
    EndIf
    Return 0
EndFunction

; SexLab's gender, -1 = not readable.
Int Function Gender(Actor ak) Global
    SexLabFramework sl = _SL()
    If sl && ak
        Return sl.GetGender(ak)
    EndIf
    Return -1
EndFunction

Bool Function ClearForced(Actor ak) Global
    SexLabFramework sl = _SL()
    If !sl
        Return False
    EndIf
    sl.ClearForcedSex(ak)
    Return True
EndFunction

Actor[] Function Positions(Int tid) Global
    SexLabFramework sl = _SL()
    If !sl || tid < 0
        Return None
    EndIf
    sslThreadController tc = sl.GetController(tid)
    If !tc || !tc.Positions
        Return None
    EndIf
    Return tc.Positions
EndFunction

Int Function ThreadOf(Actor ak) Global
    SexLabFramework sl = _SL()
    If !sl || !ak
        Return -1
    EndIf
    Return sl.FindActorController(ak)
EndFunction

; The victim of an aggressive thread, None otherwise.
Actor Function AggressiveVictim(Int tid) Global
    SexLabFramework sl = _SL()
    If !sl || tid < 0
        Return None
    EndIf
    sslThreadController tc = sl.GetController(tid)
    If tc && tc.IsAggressive
        Return tc.VictimRef
    EndIf
    Return None
EndFunction

; Ends the thread at once; the actors it had (read BEFORE the end, the controller may empty on stop).
Actor[] Function EndThread(Int tid) Global
    SexLabFramework sl = _SL()
    If !sl || tid < 0
        Return None
    EndIf
    sslThreadController tc = sl.GetController(tid)
    If !tc
        Return None
    EndIf
    Actor[] sceneActors = tc.Positions
    tc.EndAnimation(true)
    Return sceneActors
EndFunction

Form[] Function StripActor(Actor akActor, Bool abAnimate) Global
    SexLabFramework sl = _SL()
    If !sl
        Return None
    EndIf
    ; VictimRef = akActor: the downed target IS the strip victim, so SexLab's
    ; GetStripForms picks the victim strip set (aggressor set would respect
    ; "keep underwear" style config on the wrong side).
    Return sl.ActorLib.StripActor(akActor, akActor, abAnimate, False)
EndFunction

Function UnstripActor(Actor akActor, Form[] akStripped) Global
    SexLabFramework sl = _SL()
    If sl && akStripped
        sl.ActorLib.UnstripActor(akActor, akStripped, False)
    EndIf
EndFunction

Bool Function HasActorLib() Global
    SexLabFramework sl = _SL()
    Return sl && sl.ActorLib
EndFunction

Function AddCum(Actor ak, Bool abVaginal, Bool abOral, Bool abAnal) Global
    SexLabFramework sl = _SL()
    If sl && sl.ActorLib
        sl.ActorLib.AddCum(ak, abVaginal, abOral, abAnal)
    EndIf
EndFunction

Function ClearCum(Actor ak) Global
    SexLabFramework sl = _SL()
    If sl && sl.ActorLib
        sl.ActorLib.ClearCum(ak)
    EndIf
EndFunction

; SexLab's cum keyword on ak as DeD's place word, "" = none. Vaginal > anal > oral, as sslActorLibrary.ApplyCumFX.
String Function CumKeywordLocation(Actor ak) Global
    SexLabFramework sl = _SL()
    If !sl || !sl.Config || !ak
        Return ""
    EndIf
    If sl.Config.CumVaginalKeyword && ak.HasMagicEffectWithKeyword(sl.Config.CumVaginalKeyword)
        Return "vagina"
    EndIf
    If sl.Config.CumAnalKeyword && ak.HasMagicEffectWithKeyword(sl.Config.CumAnalKeyword)
        Return "rectum"
    EndIf
    If sl.Config.CumOralKeyword && ak.HasMagicEffectWithKeyword(sl.Config.CumOralKeyword)
        Return "mouth"
    EndIf
    Return ""
EndFunction

; Starts a SexLab scene with the position/intensity tag filter. Returns the thread id, or -1 if
; SexLab isn't installed. (Tag-match logic moved verbatim from the old main-script _ResolveSexAnims.)
Int Function StartScene(Actor[] akActors, Actor akVictim, Actor akAggressor, String position, String intensity) Global
    SexLabFramework sl = _SL()
    If !sl
        Return -1
    EndIf
    String intTags = SkyrimNet_BakaSL._IntensityTags(intensity)
    sslBaseAnimation[] anims
    ; GetAnimationsByTags only ever searches HUMAN animation slots — confirmed by reading
    ; SexLabFramework.psc itself: it's a thin wrapper around AnimSlots.GetByTags, and never touches
    ; CreatureSlots. For a creature pair it silently returns nothing usable, so SexLab falls back to
    ; picking blind and frequently fails to start at all. GetCreatureAnimationsByActorsTags is the
    ; public, documented creature-aware equivalent (same official pattern SexLabFramework's own
    ; QuickStart() uses internally to decide between the two).
    If _AnyCreatureIn(akActors)   ; S457 L7: a local copy (was Baka's)
        If intTags != ""
            anims = sl.GetCreatureAnimationsByActorsTags(akActors.Length, akActors, intTags, SkyrimNet_BakaSL._ExcludeTags(position, intensity), False)
            If !(anims && anims.Length > 0)
                anims = sl.GetCreatureAnimationsByActorsTags(akActors.Length, akActors, intTags, SkyrimNet_BakaSL._ExcludeTags("", intensity), False)
            EndIf
        EndIf
        If !(anims && anims.Length > 0)
            anims = sl.GetCreatureAnimationsByActors(akActors.Length, akActors)
        EndIf
    ElseIf intTags != ""
        anims = sl.GetAnimationsByTags(2, intTags, SkyrimNet_BakaSL._ExcludeTags(position, intensity), False)
        If !(anims && anims.Length > 0)
            anims = sl.GetAnimationsByTags(2, intTags, SkyrimNet_BakaSL._ExcludeTags("", intensity), False)
        EndIf
    ElseIf position != ""
        anims = sl.GetAnimationsByTags(2, position, "", False)
    EndIf
    ; anims may be None/empty here -> SexLab picks from everything.
    ; [L2 — docs\MALE_VICTIM_L2_TREATASSEX.md] Male-victim TreatAsSex at the handoff: B0 (evidence
    ; §8.9) proved the M+M pairing dies at SexLab's compatibility layer (64 aggressive-family scenes
    ; initialized, [0,0,0] compatible) because every receiving position in those packs is F-tagged.
    ; Treating a male victim as female for SexLab MATCHING turns every F-tagged receiving position
    ; into a strict match — broad cross-pack qualification by construction, human AND creature paths
    ; (both funnel through here). Gate is _SexOf(akVictim) != 1 (the leveled-safe port), so female
    ; victims never enter the branch: the female path is behaviorally byte-identical. The override is
    ; PERSISTENT (a GenderFaction rank, not scene-scoped) — the flag below tracks it and
    ; ClearVictimOverride (called by the main script at both scene-end hooks) rolls it back. The
    ; accepted visual tradeoff (female-authored skeletons on male frames) is on record; jank feeds
    ; the M2M tag-curation ledger item, not a rollback.
    Bool l2Applied = False
    If akVictim && _SexOf(akVictim) != 1   ; S457 L7: a local copy (was Baka's)
        ; [L2c — P+ runtime fence] unknown (0) or ruled-out (2) → override OFF (fail-safe default).
        ; OStim never reaches this code (the caller's backend selector routes BakaSL.StartScene only
        ; at backend==1), so the version fence is the only guard needed here. If a future path adds
        ; another BakaSL.StartScene call site, this gate must travel with it.
        If SkyrimNet_BakaSL._PplusDetected() != 1
            Debug.Trace("[SNBakaSL] L2 override SKIPPED (base SexLab — override inert): " + akVictim.GetDisplayName() + " — TreatAsFemale is a P+ member; StartSex proceeds on the real-sex pool")
        Else
            If StorageUtil.GetIntValue(akVictim, "SNBakaSL.L2Override", 0) == 1
                Debug.Trace("[SNBakaSL] L2 PREVIOUS-OVERRIDE-UNROLLED (MISSED rollback): " + akVictim.GetDisplayName() + " still carries the TreatAsFemale flag from an earlier scene — rolling forward")
            EndIf
            sl.TreatAsFemale(akVictim)
            StorageUtil.SetIntValue(akVictim, "SNBakaSL.L2Override", 1)
            l2Applied = True
            Debug.Trace("[SNBakaSL] L2 override APPLIED: TreatAsFemale(" + akVictim.GetDisplayName() + ") before StartSex — male victim at the escalation handoff")
        EndIf
    ElseIf akVictim
        Debug.Trace("[SNBakaSL] L2 override SKIPPED: " + akVictim.GetDisplayName() + " is female — no override needed")
    Else
        Debug.Trace("[SNBakaSL] L2 override SKIPPED: no victim in this scene")
    EndIf
    Int tid = sl.StartSex(akActors, anims, akVictim, akAggressor, True, "")
    If l2Applied && tid < 0
        ; Scene never started — roll the persistent override back immediately, or it leaks past the
        ; scene-scoped contract into everything SexLab checks afterwards.
        sl.ClearForcedSex(akVictim)
        StorageUtil.SetIntValue(akVictim, "SNBakaSL.L2Override", 0)
        Debug.Trace("[SNBakaSL] L2 rollback EXECUTED (start-failed): ClearForcedSex(" + akVictim.GetDisplayName() + ") tid=" + tid)
    EndIf
    Return tid
EndFunction

; S457 L7 (module separation): Baka's two pure helpers, copied verbatim so this Framework bridge calls no module script.
; S458 creature: does SexLab have a creature scene for these actors? (the lookup StartScene falls back to)
Bool Function HasCreatureScene(Actor[] akActors) Global
    SexLabFramework sl = _SL()
    If !sl
        Return False
    EndIf
    sslBaseAnimation[] anims = sl.GetCreatureAnimationsByActors(akActors.Length, akActors)
    Return anims && anims.Length > 0
EndFunction

Bool Function _AnyCreatureIn(Actor[] akActors) Global
    Keyword kwNPC = Game.GetFormFromFile(0x00013794, "Skyrim.esm") as Keyword
    If !kwNPC
        Return False
    EndIf
    Int i = 0
    While i < akActors.Length
        If akActors[i]
            Int sk = DeDService.SkeletonClass(akActors[i])   ; S458 creature: the skeleton rule first
            If sk == 0 || (sk < 0 && !akActors[i].HasKeyword(kwNPC))
                Return True
            EndIf
        EndIf
        i += 1
    EndWhile
    Return False
EndFunction
Int Function _SexOf(Actor akActor) Global
    If !akActor
        Return -1
    EndIf
    ActorBase bse = akActor.GetLeveledActorBase()
    If !bse
        ; Non-leveled actors (uniques, the player) can return None here -- fall back to the editor
        ; base, which for them IS the real record.
        bse = akActor.GetActorBase()
    EndIf
    If !bse
        Return -1
    EndIf
    Return bse.GetSex()
EndFunction
