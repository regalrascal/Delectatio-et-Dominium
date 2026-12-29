Scriptname DeD_OStimStart Hidden
; S534 (module separation): the one place that starts an OStim scene between PEOPLE with the roles in the right places.
; Moved from SkyrimNet_BakaIntegration (S529: _OStimOrder / _OStimVictimOnTop / _OStimPickRoles / _OStimStartRoles), so Baka
; and Dirty Talk both start through it and neither needs the other. It decides HOW a scene starts, never WHETHER: no check
; here for children, a fight, Estrus brood or a running scene - the caller has made them. Creature scenes stay in Baka.
; ASCII only.

; Two people. akActing is the one forcing when abForced, akOther then the victim. asPosition: "", "vaginal", "anal", "oral",
; "cowgirl", "doggy", "boobjob". OStim's thread id (0 is a valid id), or -1: nothing started.
Int Function StartPair(Actor akActing, Actor akOther, Bool abForced, String asPosition) Global
    If !akActing || !akOther || akActing == akOther || !Game.IsPluginInstalled("OStim.esp")
        Debug.Trace("[DeD] OStim start refused: someone is missing, or OStim is not installed -- S534")
        Return -1
    EndIf
    Actor[] pair = new Actor[2]
    pair[0] = akActing
    pair[1] = akOther
    Actor[] lead = new Actor[1]
    lead[0] = akActing
    Actor[] other = new Actor[1]
    other[0] = akOther
    Actor vic = None
    String intensity = ""
    String claim = ""
    Bool femdom = False
    If abForced
        vic = akOther
        intensity = "aggressive"
        femdom = _Sex(akActing) == 1 && _Sex(akOther) == 0
    EndIf
    If Game.IsPluginInstalled("TT_OStimNet.esp")
        claim = "lustful"
        If abForced
            claim = "aggressive"
        EndIf
    EndIf
    Return Start(pair, vic, akActing, asPosition, intensity, femdom, claim, lead, other)
EndFunction

; The whole start (S529). asClaim != "": the thread is claimed for OStimNet. OStim's thread id, or -1.
Int Function Start(Actor[] akActors, Actor akVictim, Actor akActing, String asPosition, String asIntensity, Bool abFemDom, String asClaim, Actor[] akDom, Actor[] akSubs) Global
    Actor[] ranked = Order(akActors, akVictim, akActing)
    Int vi = -1
    If akVictim
        vi = ranked.Find(akVictim)
    EndIf
    String sceneId = Pick(ranked, vi, asPosition, asIntensity, abFemDom)
    Int bid = OThreadBuilder.Create(ranked)
    If bid < 0
        Debug.Trace("[SNBaka] OStim start: OStim Create failed (invalid actor) -- S529")
        Return -1
    EndIf
    OThreadBuilder.NoFurniture(bid)
    If sceneId != ""
        OThreadBuilder.SetStartingAnimation(bid, sceneId)
    EndIf
    If akActing && akActing != akVictim && asIntensity == "aggressive"   ; as before S529: the one forcing is OStim's dominant
        Actor[] lead = new Actor[1]
        lead[0] = akActing
        OThreadBuilder.SetDominantActors(bid, lead)
    EndIf
    String meta = asPosition
    If asIntensity != ""
        If meta != ""
            meta += ","
        EndIf
        meta += asIntensity
    EndIf
    If meta != ""
        OThreadBuilder.SetMetadataCSV(bid, meta)
    EndIf
    Int token = 0
    If asClaim != ""
        ; as OStimNet does for its own scenes between NPCs: its scene evaluation moves them on, not OStim's auto mode
        If ranked.Find(Game.GetPlayer()) < 0 && SkyrimNetApi.GetConfigBool("Plugin_OStimNet", "tton.gameMaster.scheduledEvalNpcThreads", True)
            OThreadBuilder.NoAutoMode(bid)
        EndIf
        token = OStimNet.ClaimThread(asClaim, True, akDom, akSubs)
    EndIf
    Int fighting = 0   ; S574: OStim ends a scene with anyone in combat in it - the log says whether that was so
    Int fi = 0
    While fi < ranked.Length
        If ranked[fi] && ranked[fi].IsInCombat()
            fighting += 1
        EndIf
        fi += 1
    EndWhile
    Debug.Trace("[SNBaka] OStim start: combat at start: " + fighting + " of " + ranked.Length + " -- S574")
    Int tid = OThreadBuilder.Start(bid)
    If asClaim != ""
        OStimNet.ConfirmThread(token, tid)
    EndIf
    If tid < 0
        OThreadBuilder.Cancel(bid)
    EndIf
    Debug.Trace("[SNBaka] OStim start: tid=" + tid + " scene='" + sceneId + "' first=" + _Name(ranked[0]) + " acting=" + _Name(akActing) + " victim=" + _Name(akVictim) + \
        " slot " + vi + " pos='" + asPosition + "' int='" + asIntensity + "' OStimNet claim='" + asClaim + "' token=" + token + " -- S529 / S534")
    Return tid
EndFunction

; S529: the actors in the order OStim's animations are made for: whoever has a penis first, the victim last within each group.
; Same-sex pairs: the one acting first. (OStim's own Sort obeys a menu setting that can swap a pair, so it is not used.)
Actor[] Function Order(Actor[] akActors, Actor akVictim, Actor akActing) Global
    Actor[] inOrder = PapyrusUtil.ActorArray(akActors.Length)
    Actor[] ranked = PapyrusUtil.ActorArray(akActors.Length)
    Int n = 0
    If akActing && akActing != akVictim && akActors.Find(akActing) >= 0
        inOrder[n] = akActing
        n += 1
    EndIf
    Int i = 0
    While i < akActors.Length
        If akActors[i] && akActors[i] != akVictim && inOrder.Find(akActors[i]) < 0
            inOrder[n] = akActors[i]
            n += 1
        EndIf
        i += 1
    EndWhile
    If akVictim && akActors.Find(akVictim) >= 0
        inOrder[n] = akVictim
        n += 1
    EndIf
    Int m = 0
    Int pass = 0
    While pass < 2
        i = 0
        While i < n
            If OActorUtil.HasSchlong(inOrder[i]) == (pass == 0)
                ranked[m] = inOrder[i]
                m += 1
            EndIf
            i += 1
        EndWhile
        pass += 1
    EndWhile
    Return ranked
EndFunction

; S529: does this animation put the one being forced on top? S534: "cowboy" - two men, the second one rides.
Bool Function VictimOnTop(String asScene, Int aiVictim) Global
    Return OMetadata.HasActorTag(asScene, aiVictim, "ontop") || OMetadata.FindActionForActor(asScene, aiVictim, "mounting") >= 0 || \
        OMetadata.HasSceneTag(asScene, "cowgirl") || OMetadata.HasSceneTag(asScene, "reversecowgirl") || \
        OMetadata.HasSceneTag(asScene, "facesitting") || OMetadata.HasSceneTag(asScene, "femdom") || OMetadata.HasSceneTag(asScene, "cowboy")
EndFunction

; An animation for these roles. A forced scene never has the victim on top; a woman forcing a man gets one she leads (S503).
; The wish is loosened step by step:
; vaginal, anal, oral (S529): forced + the position, forced, the position, any sex
; cowgirl, doggy, boobjob (S534): the request itself comes before any other forced scene, then the nearest act
String Function Pick(Actor[] akRanked, Int aiVictim, String asPosition, String asIntensity, Bool abFemDom) Global
    String skipTags = "idle,intro,transition,undressing,cuddling"
    String forcedTags = "forced,aggressive,rape,choke,rough,dirty"
    String anySex = "vaginalsex,analsex,blowjob,cunnilingus,lickingvagina,handjob,boobjob,tribbing"
    Bool man0 = OActorUtil.HasSchlong(akRanked[0])
    Bool man1 = akRanked.Length > 1 && OActorUtil.HasSchlong(akRanked[1])
    Bool guard = aiVictim >= 0 && !abFemDom
    String act = ""       ; the action asked for
    String wantTags = ""  ; the scene tags asked for
    String near = ""      ; the nearest act when the request has no scene
    Bool isNew = False
    If asPosition == "vaginal"
        act = "vaginalsex"
    ElseIf asPosition == "anal"
        act = "analsex"
    ElseIf asPosition == "oral"
        act = "blowjob,deepthroat"
        If !man0
            act = "cunnilingus,lickingvagina"
        EndIf
    ElseIf asPosition == "cowgirl"
        isNew = True
        act = "vaginalsex,analsex"
        wantTags = "cowgirl,reversecowgirl"
        near = "vaginalsex"
        If man0 && man1
            wantTags = "cowboy"
            near = "analsex"
        ElseIf !man0
            near = "tribbing"
        EndIf
        If guard
            Debug.Trace("[SNBaka] OStim pick: 'cowgirl' withheld, the victim would be on top -- S534")
            act = ""
            wantTags = ""
        EndIf
    ElseIf asPosition == "doggy"
        isNew = True
        act = "vaginalsex,analsex"
        wantTags = "doggystyle,doggy"
        near = "vaginalsex"
        If man0 && man1
            near = "analsex"
        ElseIf !man0
            near = ""
        EndIf
    ElseIf asPosition == "boobjob"
        isNew = True
        act = "boobjob"
        near = "blowjob,deepthroat"
        If !man0
            near = ""
        EndIf
    EndIf
    If guard
        skipTags += ",cowgirl,reversecowgirl,facesitting,femdom,cowboy"
    EndIf
    Bool forcedOn = asIntensity == "aggressive" && !abFemDom
    Int dropped = 0
    Int step = 0
    While step < 7
        String tags = ""
        String acts = ""
        String by = ""
        If step == 0   ; a woman forcing a man: a scene she leads
            If abFemDom
                by = "her leading"
                tags = "femdom,cowgirl,reversecowgirl,facesitting"
                acts = anySex
            EndIf
        ElseIf step == 1
            If forcedOn && act != "" && wantTags == ""
                by = "request, forced"
                tags = forcedTags
                acts = act
            EndIf
        ElseIf step == 2
            If forcedOn && !isNew
                by = "forced"
                tags = forcedTags
                acts = anySex
            EndIf
        ElseIf step == 3
            If act != ""
                by = "request"
                tags = wantTags
                acts = act
            EndIf
        ElseIf step == 4
            If near != ""
                by = "nearest"
                acts = near
            EndIf
        ElseIf step == 5
            If forcedOn && isNew
                by = "forced"
                tags = forcedTags
                acts = anySex
            EndIf
        Else
            by = "any"
            acts = anySex
        EndIf
        If by != ""
            Int tries = 0
            While tries < 5
                String s = OLibrary.GetRandomSceneSuperloadCSV(akRanked, AnySceneTag = tags, SceneTagBlacklist = skipTags, AnyActionType = acts)
                If s == ""
                    tries = 5
                ElseIf !guard || !VictimOnTop(s, aiVictim)
                    Debug.Trace("[SNBaka] OStim pick: '" + s + "' at step " + step + " by " + by + " (asked '" + asPosition + "', victim slot " + aiVictim + ", female dominant " + abFemDom + ", dropped " + dropped + ") -- S529 / S534")
                    Return s
                Else
                    dropped += 1
                EndIf
                tries += 1
            EndWhile
        EndIf
        step += 1
    EndWhile
    String last = OLibrary.GetRandomScene(akRanked)
    Debug.Trace("[SNBaka] OStim pick: nothing fits the roles, any scene: '" + last + "' (asked '" + asPosition + "', dropped " + dropped + ") -- S529 / S534")
    Return last
EndFunction

Int Function _Sex(Actor akActor) Global
    ActorBase b = akActor.GetLeveledActorBase()
    If !b
        b = akActor.GetActorBase()
    EndIf
    If !b
        Return -1
    EndIf
    Return b.GetSex()
EndFunction

String Function _Name(Actor akActor) Global
    If akActor
        Return akActor.GetDisplayName()
    EndIf
    Return "none"
EndFunction
