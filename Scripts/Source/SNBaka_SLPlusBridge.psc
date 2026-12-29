Scriptname SNBaka_SLPlusBridge Hidden
; FHU-RECV (the Fill Her Up receivers lane): the only DeD script that calls what ONLY SexLab P+ has - its contact data
; (sslThreadModel.GetInteractionFlagsImpl), its registry (SexLabRegistry: sex, slots, scene / stage / position tags)
; and the playing scene and stage. Kept apart from SNBaka_SexLabBridge so that base SexLab never loads a script
; naming P+-only members. Callers check SexLab P+ first (SkyrimNet_BakaSL._PplusDetected() == 1), then call in here.
; Called by SNBaka_FHUInflationModule only. Gate: ded-build/pex_outside_types.py.

SexLabFramework Function _SL() Global
    Return Game.GetFormFromFile(0x000D62, "SexLab.esm") as SexLabFramework
EndFunction

sslThreadController Function _TC(Int tid) Global
    SexLabFramework sl = _SL()
    If !sl || tid < 0
        Return None
    EndIf
    Return sl.GetController(tid)
EndFunction

String Function Scene(Int tid) Global
    sslThreadController tc = _TC(tid)
    If tc
        Return tc.GetActiveScene()
    EndIf
    Return ""
EndFunction

String Function Stage(Int tid) Global
    sslThreadController tc = _TC(tid)
    If tc
        Return tc.GetActiveStage()
    EndIf
    Return ""
EndFunction

; P+'s sex: 0 male, 1 female, 2 futa, 3 creature male, 4 creature female; -1 = not readable.
Int Function Sex(Actor ak) Global
    If !ak || !_SL()
        Return -1
    EndIf
    Return SexLabRegistry.GetSex(ak, False)
EndFunction

; The slot's allowed sexes (bits 0x1 male, 0x2 female, 0x4 futa, 0x8 creature male, 0x10 creature female); 0 = unknown.
Int Function SlotSex(String asScene, Int n) Global
    If asScene == ""
        Return 0
    EndIf
    Return SexLabRegistry.GetPositionSex(asScene, n)
EndFunction

Bool Function SceneTag(String asScene, String asTag) Global
    If asScene == ""
        Return False
    EndIf
    String[] t = SexLabRegistry.GetSceneTags(asScene)   ; S577: the list, in every P+ since 2.18 (IsSceneTag and its siblings are gone after 2.19.0)
    Return t && t.Find(asTag) >= 0
EndFunction

Bool Function StageTag(String asScene, String asStage, String asTag) Global
    If asScene == "" || asStage == ""
        Return False
    EndIf
    String[] t = SexLabRegistry.GetStageTags(asScene, asStage)
    Return t && t.Find(asTag) >= 0
EndFunction

; The contact data of the pair, from the giver's side. -1 = no contact data in this thread (P+ registered no
; collision, or this version has no such call). Else bits: 1 aVaginal (the giver's penis in the partner's vagina),
; 2 aAnal, 4 pDeepthroat (the partner deep-throats the giver), 8 pOral (the partner licks or sucks the giver's genital),
; 16 aFacial (the giver's climaxing genital is in front of the partner's face).
Int Function ContactMask(Int tid, Actor akGiver, Actor akPartner) Global
    sslThreadController tc = _TC(tid)
    If !tc || !akGiver || !akPartner || !tc.IsCollisionRegistered()
        Return -1
    EndIf
    If _SL().GetVersion() < 34799616   ; S574: 2.19.0. Up to 2.18 P+ names the same contacts another way (2.19 dropped those calls)
        Return _ContactMask218(tc as SexLabThread, akGiver, akPartner)
    EndIf
    Bool[] f = tc.GetInteractionFlagsImpl(akGiver, akPartner)
    If !f || f.Length < 27
        Return -1
    EndIf
    Int m = 0
    If f[23]
        m += 1
    EndIf
    If f[25]
        m += 2
    EndIf
    If f[20]
        m += 4
    EndIf
    If f[18]
        m += 8
    EndIf
    If f[13]
        m += 16
    EndIf
    Return m
EndFunction

; S574: the same bits from SexLab P+ 2.18 and older. Its rule: the first actor is the one who takes the act, the second the one
; who gives it (1 vaginal, 2 anal, 3 oral, 5 deep in the throat, 11 the face in front of the penis).
Int Function _ContactMask218(SexLabThread th, Actor akGiver, Actor akPartner) Global
    If !th
        Return -1
    EndIf
    Int m = 0
    If th.HasInteractionType(1, akPartner, akGiver)
        m += 1
    EndIf
    If th.HasInteractionType(2, akPartner, akGiver)
        m += 2
    EndIf
    If th.HasInteractionType(5, akPartner, akGiver)
        m += 4
    EndIf
    If th.HasInteractionType(3, akPartner, akGiver)
        m += 8
    EndIf
    If th.HasInteractionType(11, akPartner, akGiver)
        m += 16
    EndIf
    Debug.Trace("[SNBaka][FHU] contact by P+ 2.18's calls: " + m + " -- S574")
    Return m
EndFunction

; Hentairim-style position tags of slot n in this stage. Bits: receives 1 vaginal (SVP FVP SCG FCG), 2 anal (SAP FAP SAC FAC),
; 3 both (SDP FDP), 4 blowjob (SBJ FBJ); gives 16 vaginal (SDV FDV), 32 anal (SDA FDA), 64 is sucked (SMF FMF). 0 = none.
Int Function PositionTags(String asScene, String asStage, Int n) Global
    If asScene == "" || asStage == ""
        Return 0
    EndIf
    String[] t = SexLabRegistry.GetPositionTags(asScene, asStage, n)
    If !t || t.Length == 0
        Return 0
    EndIf
    Int m = 0
    If _PT(t, "SVP", "FVP") || _PT(t, "SCG", "FCG")
        m = Math.LogicalOr(m, 1)
    EndIf
    If _PT(t, "SAP", "FAP") || _PT(t, "SAC", "FAC")
        m = Math.LogicalOr(m, 2)
    EndIf
    If _PT(t, "SDP", "FDP")
        m = Math.LogicalOr(m, 3)
    EndIf
    If _PT(t, "SBJ", "FBJ")
        m = Math.LogicalOr(m, 4)
    EndIf
    If _PT(t, "SDV", "FDV")
        m = Math.LogicalOr(m, 16)
    EndIf
    If _PT(t, "SDA", "FDA")
        m = Math.LogicalOr(m, 32)
    EndIf
    If _PT(t, "SMF", "FMF")
        m = Math.LogicalOr(m, 64)
    EndIf
    Debug.Trace("[SNBaka][FHU] position tags of slot " + n + ": " + m + " of " + t.Length + " tags -- S577")
    Return m
EndFunction

Bool Function _PT(String[] t, String a, String b) Global
    Return t.Find(a) >= 0 || t.Find(b) >= 0
EndFunction
